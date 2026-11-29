// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelosurfaceplacement.h"
#include "llaurexarlv.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llrender2dutils.h"
#include "llagent.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "lldrawable.h"
#include "llface.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llrender.h"
#include "llselectmgr.h"
#include "llspinctrl.h"
#include "llstartup.h"
#include "llsurface.h"
#include "lltextbox.h"
#include "lltool.h"
#include "lltoolmgr.h"
#include "llviewercontrol.h"
#include "llviewerdisplay.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "pipeline.h"
#include <array>
#include <cmath>
#include <limits>
#include <set>

namespace AeloSurfacePlacement
{
namespace
{
struct State
{
    LLUUID object, region, agent, session;
    LLVector3d original, candidate, hit;
    LLQuaternion rotation, candidateRotation;
    LLVector3 normal{0.f,0.f,1.f}, minimum, maximum;
    std::vector<LLVector3> corners;
    std::vector<LLUUID> parts;
    struct Transform{LLVector3 position,scale;LLQuaternion rotation;};
    std::vector<Transform> transforms;
    bool armed=false, preview=false, captured=false;
    std::string message="Select one modifiable world object, then choose Preview surface.";
} state;

LLViewerObject* object()
{
    auto* value=gObjectList.findObject(state.object);
    if(!value||value->isDead()||value->isAvatar()||value->isAttachment()||value->getRootEdit()!=value||
       !value->permModify()||!value->permMove()||!gAgent.getRegion()||value->getRegion()!=gAgent.getRegion()||
       state.region!=gAgent.getRegion()->getRegionID()||state.agent!=gAgent.getID()||
       state.session!=gAgent.getSessionID()||AurexaRLV::blocked("edit")||gDisconnected||
       gSavedSettings.getBOOL("EditLinkedParts")||LLSelectMgr::instance().getTEMode())return nullptr;
    auto selection=LLSelectMgr::instance().getSelection();
    if(selection->isEmpty())return nullptr;
    for(auto it=selection->begin();it!=selection->end();++it)
        if(!(*it)->getObject()||(*it)->getObject()->getRootEdit()!=value)return nullptr;
    if((value->getPositionGlobal()-state.original).length()>.005)return nullptr;
    for(std::size_t i=0;i<state.parts.size();++i)
    {
        auto* part=gObjectList.findObject(state.parts[i]);const auto& saved=state.transforms[i];
        if(!part||part->isDead()||part->getRootEdit()!=value||
           (part->getPositionRegion()-saved.position).lengthSquared()>.000025f||
           (part->getScale()-saved.scale).lengthSquared()>.000001f)return nullptr;
        F32 rotationDot=0.f;for(S32 axis=0;axis<4;++axis)rotationDot+=part->getRotationRegion().mQ[axis]*saved.rotation.mQ[axis];
        if(std::abs(rotationDot)<.99999f)return nullptr;
    }
    F32 dot=0.f;for(S32 i=0;i<4;++i)dot+=value->getRotationRegion().mQ[i]*state.rotation.mQ[i];
    return std::abs(dot)>.99999f?value:nullptr;
}

bool capture()
{
    state.preview=state.armed=state.captured=false;state.corners.clear();state.parts.clear();state.transforms.clear();
    auto* first=LLSelectMgr::instance().getSelection()->getFirstRootObject();
    if(!first||!gAgent.getRegion())return false;
    state.object=first->getID();state.region=gAgent.getRegion()->getRegionID();
    state.agent=gAgent.getID();state.session=gAgent.getSessionID();
    state.original=first->getPositionGlobal();state.rotation=first->getRotationRegion();
    if(!object())return false;
    std::vector<LLViewerObject*> pending{first};std::set<LLUUID> seen;
    state.minimum.set(std::numeric_limits<F32>::max(),std::numeric_limits<F32>::max(),std::numeric_limits<F32>::max());
    state.maximum=-state.minimum;
    const auto origin=first->getRenderPosition();
    while(!pending.empty())
    {
        auto* part=pending.back();pending.pop_back();
        if(!part||part->isDead()||!seen.insert(part->getID()).second)continue;
        if(seen.size()>256){state.message="This linkset is too large for a placement preview.";return false;}
        state.parts.push_back(part->getID());
        state.transforms.push_back({part->getPositionRegion(),part->getScale(),part->getRotationRegion()});
        const auto box=part->getBoundingBoxAgent();
        const auto lo=box.getMinLocal(),hi=box.getMaxLocal();
        for(S32 i=0;i<8;++i)
        {
            LLVector3 point((i&1)?hi.mV[0]:lo.mV[0],(i&2)?hi.mV[1]:lo.mV[1],(i&4)?hi.mV[2]:lo.mV[2]);
            point=(box.localToAgent(point)-origin)*~state.rotation;
            if(!point.isFinite())return false;
            state.corners.push_back(point);
            for(S32 a=0;a<3;++a){state.minimum.mV[a]=llmin(state.minimum.mV[a],point.mV[a]);state.maximum.mV[a]=llmax(state.maximum.mV[a],point.mV[a]);}
        }
        for(const auto& child:part->getChildren())pending.push_back(child.get());
    }
    state.captured=!state.corners.empty();return state.captured;
}

void solve()
{
    auto* ui=LLFloaterReg::findInstance("aelo_surface_placement");
    if(!ui||!state.preview||!object())return;
    const auto face=ui->getChild<LLComboBox>("contact_face")->getValue().asString();
    LLVector3 axis=face=="back"?LLVector3(1.f,0.f,0.f):face=="side"?LLVector3(0.f,1.f,0.f):LLVector3(0.f,0.f,1.f);
    LLQuaternion align;align.shortestArc(axis*state.rotation,state.normal);
    const F32 angle=F32(ui->getChild<LLSpinCtrl>("turn")->getValue().asReal())*DEG_TO_RAD;
    state.candidateRotation=state.rotation*align*LLQuaternion(angle,state.normal);
    F32 minimum=std::numeric_limits<F32>::max();
    for(const auto& point:state.corners)minimum=llmin(minimum,(point*state.candidateRotation)*state.normal);
    LLVector3 point=gAgent.getPosAgentFromGlobal(state.hit);
    const F32 grid=F32(ui->getChild<LLSpinCtrl>("grid")->getValue().asReal());
    if(grid>=.001f)
    {
        LLVector3 tangent=state.normal%LLVector3(0.f,0.f,1.f);
        if(tangent.lengthSquared()<.01f)tangent=LLVector3(1.f,0.f,0.f);
        tangent.normalize();LLVector3 across=state.normal%tangent;across.normalize();
        for(const auto& basis:{tangent,across}){const F32 distance=point*basis;point+=basis*(std::round(distance/grid)*grid-distance);}
    }
    const F32 gap=F32(ui->getChild<LLSpinCtrl>("gap")->getValue().asReal());
    point+=state.normal*(gap-minimum);state.candidate=gAgent.getPosGlobalFromAgent(point);
    if(!state.candidate.isFinite()||(state.candidate-state.original).length()>64.)
    {state.preview=false;state.message="Choose a surface within 64 metres of the selected object.";}
    else if(!gAgent.getRegion()->pointInRegionGlobal(state.candidate))
    {state.preview=false;state.message="Keep the placement inside the current region.";}
}

std::string selectedName()
{
    auto selection=LLSelectMgr::instance().getSelection();
    if(selection->isEmpty())return {};
    auto* node=selection->getFirstRootNode(nullptr,true);
    return node&&!node->mName.empty()?node->mName:std::string("Selected object");
}
// Empty when the selection can be placed.
std::string selectionProblem()
{
    auto& manager=LLSelectMgr::instance();
    auto selection=manager.getSelection();
    if(AurexaRLV::blocked("edit"))return "Editing is blocked by RLV right now.";
    if(selection->isEmpty())return "Select an object in Edit, then come back here.";
    if(gSavedSettings.getBOOL("EditLinkedParts"))return "Edit linked is on, so only one part would move.";
    if(manager.getTEMode())return "Select face is on, so only a face is selected.";
    if(selection->getRootObjectCount()>1)return "Select just one object or linkset.";
    auto* first=selection->getFirstRootObject();
    if(!first)return "Select an object in Edit, then come back here.";
    if(first->isAttachment()||first->isAvatar())return "Worn attachments can't be placed on surfaces.";
    if(!first->permModify()||!first->permMove())return "You don't have permission to move this object.";
    if(first->getRegion()!=gAgent.getRegion())return "Stand in the same region as the object.";
    return {};
}

class SurfaceTool final:public LLTool
{
public:
    SurfaceTool():LLTool("aelo_surface_placement"){}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(mask&MASK_ALT)return LLTool::handleMouseDown(x,y,mask);
        if(!state.armed||!object()){cancel();return true;}
        auto pick=gViewerWindow->pickImmediate(x,y,false,false,false,true);
        pick.getSurfaceInfo();auto target=pick.getObject();
        if(!pick.isValid()||pick.mPickHUD||(target&&(target->isAvatar()||target->isAttachment()||target->getRootEdit()->getID()==state.object)))
        {state.message="Click a different world surface or the ground.";return true;}
        if(pick.mPickType==LLPickInfo::PICK_LAND)
        {
            auto* region=gAgent.getRegion();
            if(!region||!region->pointInRegionGlobal(pick.mPosGlobal))
            {state.message="Choose ground inside the current region.";return true;}
            // The generic camera pick offsets terrain upward and has no face
            // normal. Resolve the actual terrain contact, including slopes.
            auto& land=region->getLand();
            pick.mPosGlobal.mdV[2]=land.resolveHeightGlobal(pick.mPosGlobal);
            pick.mNormal=land.resolveNormalGlobal(pick.mPosGlobal);
        }
        if(!pick.mPosGlobal.isFinite()||!pick.mNormal.isFinite()||pick.mNormal.lengthSquared()<.1f)
        {state.message="This surface has no usable normal. Choose another surface.";return true;}
        state.hit=pick.mPosGlobal;state.normal=pick.mNormal;state.normal.normalize();
        state.preview=true;state.armed=false;solve();
        LLToolMgr::instance().clearTransientTool();
        if(state.preview)state.message="Ghost preview only. Adjust the contact face, rotation, gap or grid, then Apply placement.";
        return true;
    }
    bool handleRightMouseDown(S32,S32,MASK) override {cancel();return true;}
    bool handleKey(KEY key,MASK) override {if(key!=KEY_ESCAPE)return false;cancel();return true;}
    void handleDeselect() override {state.armed=false;}
};
LLPointer<SurfaceTool> tool;

void apply()
{
    auto* value=object();
    if(!value||!state.preview){cancel();state.message="Selection, permissions or object position changed. Preview the surface again.";return;}
    solve();if(!state.preview)return;
    auto& manager=LLSelectMgr::instance();manager.saveSelectedObjectTransform(SELECT_ACTION_TYPE_MOVE);
    value->setRotation(state.candidateRotation);
    value->setPositionGlobal(state.candidate);
    manager.sendMultipleUpdate(UPD_POSITION|UPD_ROTATION);
    state.preview=state.captured=false;state.message="Placement sent using normal edit permissions. Native Undo is available from Edit Studio.";
}
}

void cancel()
{
    state.armed=state.preview=state.captured=false;state.corners.clear();state.parts.clear();state.transforms.clear();
    if(tool.notNull()&&LLToolMgr::instance().getCurrentTool()==tool.get())LLToolMgr::instance().clearTransientTool();
    state.message="Placement preview cancelled. The world object was not moved.";
}

bool Floater::postBuild()
{
    setBackgroundVisible(false);
    getChild<LLButton>("fix_linked")->setClickedCallback([](LLUICtrl*,const LLSD&)
    {
        gSavedSettings.setBOOL("EditLinkedParts",false);
        LLSelectMgr::getInstance()->promoteSelectionToRoot();
        state.message="Edit linked is off. The whole object will move.";
    });
    getChild<LLButton>("fix_face")->setClickedCallback([](LLUICtrl*,const LLSD&)
    {
        LLSelectMgr::getInstance()->setTEMode(false);
        state.message="Select face is off. The whole object is selected.";
    });
    const std::array<const char*,3> faces{"bottom","back","side"};
    for(S32 i=0;i<3;++i)
        getChild<LLButton>("face_"+std::to_string(i))->setClickedCallback([this,face=faces[i]](LLUICtrl*,const LLSD&)
        { getChild<LLComboBox>("contact_face")->setValue(LLSD(face)); solve(); });
    for(const auto& [name,step]:std::array<std::pair<const char*,F32>,4>{{{"turn_m90",-90.f},{"turn_m15",-15.f},{"turn_p15",15.f},{"turn_p90",90.f}}})
        getChild<LLButton>(name)->setClickedCallback([this,step=step](LLUICtrl*,const LLSD&)
        {
            auto* turn=getChild<LLSpinCtrl>("turn");
            F32 value=F32(turn->getValue().asReal())+step;
            while(value>180.f)value-=360.f;
            while(value<-180.f)value+=360.f;
            turn->setValue(value);
            solve();
        });
    getChild<LLButton>("preview")->setClickedCallback([](LLUICtrl*,const LLSD&)
    {
        if(!capture()){state.message="Select exactly one modifiable, movable world object or linkset first.";return;}
        if(tool.isNull())tool=new SurfaceTool;
        state.armed=true;state.message="Click the surface the object should rest against. Right-click or Esc cancels.";
        LLToolMgr::instance().setTransientTool(tool.get());gFocusMgr.setKeyboardFocus(nullptr);
    });
    getChild<LLButton>("apply")->setClickedCallback([](LLUICtrl*,const LLSD&){apply();});
    getChild<LLButton>("cancel")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(state.armed||state.preview)cancel();else closeFloater();});
    for(const auto* name:{"gap","turn","grid","contact_face"})getChild<LLUICtrl>(name)->setCommitCallback([](LLUICtrl*,const LLSD&){solve();});
    return true;
}
void Floater::draw()
{
    if((state.armed||state.preview)&&!object()){cancel();state.message="Selection or region changed. Choose the object and preview again.";}
    const auto c=AeloRPDraw::colors();
    const S32 W=getRect().getWidth(),H=getRect().getHeight();
    const auto problem=selectionProblem();
    const bool linked=gSavedSettings.getBOOL("EditLinkedParts"),faceMode=LLSelectMgr::instance().getTEMode();
    getChild<LLView>("fix_linked")->setVisible(linked);
    getChild<LLView>("fix_face")->setVisible(faceMode);
    getChild<LLButton>("preview")->setEnabled(problem.empty()||state.armed);
    getChild<LLButton>("apply")->setEnabled(state.preview&&!state.armed);
    for(const auto* name:{"face_0","face_1","face_2","turn_m90","turn_m15","turn_p15","turn_p90","turn","gap","grid"})
        getChildView(name)->setEnabled(state.preview);
    getChild<LLTextBox>("status")->setText(state.message);
    if(auto* close=findChild<LLButton>("llfloater_close_btn")){const LLRect box(W-40,H-12,W-12,H-40);if(close->getRect()!=box)close->setShape(box);}
    // Card and chrome under the controls.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face=c.surface,rim=c.rim;face.mV[VALPHA]=.98f;rim.mV[VALPHA]=1.f;
        AurexaProfileDraw::rounded(getLocalRect(),14.f,rim,rim);
        LLRect inner=getLocalRect();inner.stretch(-1);
        AurexaProfileDraw::rounded(inner,13.f,face,face);
    }
    gl_rect_2d(1,H-52,W-1,H-53,c.text%.08f);
    const LLRect objectCard(12,H-64,W-12,H-(linked||faceMode?146:120));
    AeloRPDraw::card(objectCard,problem.empty(),12.f);
    LLFloater::draw();

    // Header
    AeloRPDraw::icon("path:3,20 21,20|7,20 7,9 17,9 17,20|9,9 9,6 15,6 15,9",LLRect(16,H-16,36,H-36),c.text);
    AeloRPDraw::text("Place on a surface",44,H-26,c.text,true,240,0,false);
    if(auto* close=findChild<LLButton>("llfloater_close_btn");close&&close->getVisible())
    {
        const auto& b=close->getRect();
        if(AeloRPDraw::hovered(this,close))AurexaProfileDraw::rounded(b,8.f,c.text%.1f,c.text%.1f);
        AeloRPDraw::icon("close",LLRect(b.getCenterX()-8,b.getCenterY()+8,b.getCenterX()+8,b.getCenterY()-8),c.text,2.f);
    }
    // 1 · Your object
    {
        const S32 x=objectCard.mLeft+12;
        AeloRPDraw::text("1 \xC2\xB7 YOUR OBJECT",x,objectCard.mTop-16,c.muted,true,300);
        const auto name=selectedName();
        AeloRPDraw::text(name.empty()?std::string("Nothing selected"):name,x,objectCard.mTop-36,c.text,true,objectCard.getWidth()-24,0,false);
        const bool ok=problem.empty();
        const LLColor4 dot=ok?c.bar:c.warn;
        AurexaProfileDraw::ellipse(LLRect(x,objectCard.mTop-48,x+8,objectCard.mTop-56),dot);
        AeloRPDraw::text(ok?std::string("Ready to place"):problem,x+14,objectCard.mTop-52,ok?c.muted:c.warn,false,objectCard.getWidth()-38);
        if(linked)AeloRPDraw::outlined(this,getChild<LLButton>("fix_linked"),"Turn off Edit linked");
        if(faceMode)AeloRPDraw::outlined(this,getChild<LLButton>("fix_face"),"Turn off Select face");
    }
    // 2 · Pick a surface
    {
        auto* preview=getChild<LLButton>("preview");
        AeloRPDraw::text("2 \xC2\xB7 PICK A SURFACE",12,preview->getRect().mTop+10,c.muted,true,300);
        const std::string label=state.armed?"Click a floor or wall\xE2\x80\xA6  (Esc cancels)":state.preview?"Pick a different surface":"Pick a surface";
        if(preview->getEnabled()&&!state.preview)AeloRPDraw::primary(this,preview,label);
        else AeloRPDraw::outlined(this,preview,label);
    }
    // 3 · Adjust
    {
        const auto& first=getChild<LLButton>("face_0")->getRect();
        AeloRPDraw::text("3 \xC2\xB7 ADJUST",12,first.mTop+14,c.muted,true,300);
        const auto face=getChild<LLComboBox>("contact_face")->getValue().asString();
        const std::array<std::pair<const char*,const char*>,3> faces{{{"face_0","Bottom"},{"face_1","Back"},{"face_2","Side"}}};
        const std::array<const char*,3> keys{"bottom","back","side"};
        for(std::size_t i=0;i<faces.size();++i)
        {
            auto* chip=getChild<LLButton>(faces[i].first);
            const auto& b=chip->getRect();
            const bool on=face==keys[i];
            const F32 alpha=state.preview?1.f:.45f;
            if(on)AurexaProfileDraw::rounded(b,15.f,c.text%alpha,c.text%alpha);
            else{const LLColor4 line=c.text%(.16f*alpha);AurexaProfileDraw::rounded(b,15.f,line,line);LLRect hole(b);hole.stretch(-1);AurexaProfileDraw::rounded(hole,14.f,c.surface,c.surface);}
            AeloRPDraw::text(faces[i].second,b.getCenterX(),b.getCenterY(),on?c.surface:c.muted%alpha,on,b.getWidth(),1);
        }
        const auto row=[&](const char* label,const char* control,const char* hint)
        {
            const auto& b=getChildView(control)->getRect();
            AeloRPDraw::text(label,12,b.getCenterY()+(hint?7:0),state.preview?c.text:c.muted,false,60);
            if(hint)AeloRPDraw::text(hint,12,b.getCenterY()-9,c.muted,false,140);
        };
        row("Turn","turn",nullptr);
        row("Gap","gap","metres off the surface");
        row("Grid","grid","0 is off");
        for(const auto& [name,label]:std::array<std::pair<const char*,const char*>,4>{{{"turn_m90","-90"},{"turn_m15","-15"},{"turn_p15","+15"},{"turn_p90","+90"}}})
        {
            auto* button=getChild<LLButton>(name);
            AeloRPDraw::outlined(this,button,label);
        }
    }
    AeloRPDraw::outlined(this,getChild<LLButton>("cancel"),state.armed||state.preview?"Cancel":"Close");
    auto* apply=getChild<LLButton>("apply");
    if(apply->getEnabled())AeloRPDraw::primary(this,apply,"Apply placement");
    else AeloRPDraw::outlined(this,apply,"Apply placement");
}
void Floater::onClose(bool quitting){cancel();LLFloater::onClose(quitting);}

void render()
{
    if(!state.preview||!object()||LLPipeline::sReflectionRender||LLPipeline::sShadowRender||LLPipeline::sRenderingHUDs)return;
    LLGLDepthTest depth(GL_TRUE,GL_FALSE);LLGLEnable blend(GL_BLEND);
    auto* previous=LLGLSLShader::sCurBoundShaderPtr;gGL.flush();gUIProgram.bind();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    const auto destination=gAgent.getPosAgentFromGlobal(state.candidate),origin=gAgent.getPosAgentFromGlobal(state.original);
    gGL.pushMatrix();gGL.translatef(destination.mV[0],destination.mV[1],destination.mV[2]);
    LLMatrix4 delta(~state.rotation*state.candidateRotation);gGL.multMatrix((F32*)delta.mMatrix);
    gGL.translatef(-origin.mV[0],-origin.mV[1],-origin.mV[2]);
    S32 faces=0;
    for(const auto& id:state.parts)if(auto* part=gObjectList.findObject(id);part&&part->mDrawable)
        for(S32 i=0;i<part->mDrawable->getNumFaces()&&faces<2048;++i,++faces)
            if(auto* face=part->mDrawable->getFace(i))face->renderSelected(LLViewerTexture::sNullImagep,LLColor4(.2f,.8f,1.f,.32f));
    gGL.popMatrix();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    std::array<LLVector3,8> corners;
    for(S32 i=0;i<8;++i)corners[i]=destination+LLVector3((i&1)?state.maximum.mV[0]:state.minimum.mV[0],(i&2)?state.maximum.mV[1]:state.minimum.mV[1],(i&4)?state.maximum.mV[2]:state.minimum.mV[2])*state.candidateRotation;
    gGL.color4f(.3f,.9f,1.f,.9f);gGL.begin(LLRender::LINES);
    for(S32 i=0;i<8;++i)for(S32 bit=1;bit<=4;bit*=2)if(!(i&bit)){gGL.vertex3fv(corners[i].mV);gGL.vertex3fv(corners[i|bit].mV);}
    gGL.end();gGL.flush();if(previous)previous->bind();else gUIProgram.unbind();
}
}
