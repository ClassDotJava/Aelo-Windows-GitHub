/** Local tools and owner-curated reminders. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelophotostudio.h"
#include "llaurexatools.h"
#include "llaelorpbuild.h"
#include "llaelodollhouse.h"
#include "llaurexatoolspolicy.h"
#include "llaeloframepolicy.h"
#include "llaurexapose.h"
#include "llagent.h"
#include "llvoavatarself.h"
#include "llviewerobjectlist.h"
#include "lldrawable.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "llviewercontrol.h"
#include "llviewercamera.h"
#include "llagentcamera.h"
#include "llbbox.h"
#include "llworld.h"
#include "llavatarnamecache.h"
#include "llavataractions.h"
#include "llnotificationsutil.h"
#include "llselectmgr.h"
#include "llviewermenu.h"
#include "llviewerwindow.h"
#include "lltool.h"
#include "lltoolmgr.h"
#include "llbutton.h"
#include "lllineeditor.h"
#include "lltabcontainer.h"
#include "llviewertexturelist.h"
#include "llslurl.h"
#include "llcombobox.h"
#include "llspinctrl.h"
#include "llscrolllistctrl.h"
#include "lltextbox.h"
#include "llcheckboxctrl.h"
#include "lljoint.h"
#include "llcoros.h"
#include "llcorehttputil.h"
#include "llurlaction.h"
#include "llsdutil_math.h"
#include "lldate.h"
#include "llframetimer.h"
#include "llrender.h"
#include "llviewershadermgr.h"
#include "pipeline.h"
#include <array>
#include <set>
#include <map>
#include <unordered_set>
#include <utility>
namespace {
LLUUID account,region;std::set<LLUUID> previous;bool baseline=false;F64 nextPeople=0.,nextEvents=0.;
std::map<LLUUID,F64> pendingArrivals;
std::vector<LLSD> rows(const LLSD& data){return std::vector<LLSD>(data.beginArray(),data.endArray());}
LLSD calendar;std::string eventStatus="Refresh the catalog, or add your own private event.";bool fetching=false;unsigned generation=0,catalogRevision=0;
struct Grid {bool valid=false;LLUUID region;LLVector3d lo,hi;};Grid grid;
std::unordered_set<LLUUID> visibility;S32 scan=0; // what is hidden now, and where the walk through the objects stands
bool sweepAll=false;U32 hidingKind=0; // what is hidden changed as a whole: every object is looked at in one go
// Parcel only: the parcel you stand on as a grid of 4 m squares, so asking about
// an object is one array read instead of a walk through the regions.
struct ParcelMap{
 static constexpr S32 edge=64; // a region is 256 m across
 const LLViewerRegion* region=nullptr; // only compared, never used
 std::array<U8,edge*edge> cell{};
 bool fresh=false;F64 next=0.;
 // True when the squares are not what they were.
 bool refresh(){
  const LLViewerRegion* here=gAgent.getRegion();
  std::array<U8,edge*edge> squares{};
  if(here){
   const LLVector3d origin=here->getOriginGlobal();
   const auto* parcels=LLViewerParcelMgr::getInstance();
   for(S32 row=0;row<edge;++row)for(S32 column=0;column<edge;++column)
    squares[row*edge+column]=parcels->inAgentParcel(origin+LLVector3d(column*4.+2.,row*4.+2.,0.))?1:0;
  }
  const bool changed=!fresh||here!=region||squares!=cell;
  region=here;cell=squares;fresh=true;
  return changed;
 }
 bool holds(const LLViewerObject* root)const{
  if(root->getRegion()!=region)return false;
  const LLVector3 at=root->getPositionRegion();
  if(at.mV[VX]<0.f||at.mV[VY]<0.f)return false;
  const S32 column=S32(at.mV[VX]*.25f),row=S32(at.mV[VY]*.25f);
  return column<edge&&row<edge&&cell[row*edge+column];
 }
};
ParcelMap parcelMap;
void toast(const std::string& text){LLSD args;args["MESSAGE"]=text;LLNotificationsUtil::add("AurexaToolsNotice",args);}
uuid_vec_t people(){uuid_vec_t ids,result;std::vector<LLVector3d> positions;LLWorld::getInstance()->getAvatars(&ids,&positions);auto* r=gAgent.getRegion();if(!r)return result;
 for(size_t i=0;i<ids.size()&&i<positions.size();++i){const auto p=r->getPosRegionFromGlobal(positions[i]);if(ids[i]!=gAgent.getID()&&p.mV[VX]>=0.f&&p.mV[VY]>=0.f&&p.mV[VX]<r->getWidth()&&p.mV[VY]<r->getWidth())result.push_back(ids[i]);}return result;}
uuid_vec_t selectedIDs(LLScrollListCtrl* list){uuid_vec_t ids;for(auto* row:list->getAllSelected())ids.push_back(row->getValue().asUUID());return ids;}
std::string name(const LLUUID& id)
{
    LLAvatarName cached;
    if (!LLAvatarNameCache::get(id, &cached)) return {};
    auto display = cached.getDisplayName();
    return AeloFramePolicy::containsID(display) ? std::string{} : display;
}
void showArrival(const LLUUID& id, F64 now)
{
    const auto display = name(id); // On a miss, the shared name cache queues the existing async lookup.
    if (!display.empty()) toast(display + " appeared in this region.");
    else if (pendingArrivals.size() < 16) pendingArrivals.emplace(id, now + 5.);
    else toast("Someone appeared in this region.");
}
void fetchEvents(){
 if(fetching||!gAgent.getRegion())return;std::string base=gSavedSettings.getString("AurexaShopURL");if(base.empty())base="https://shop.aeloviewer.com";while(!base.empty()&&base.back()=='/')base.pop_back();
 if(base.compare(0,8,"https://")!=0){eventStatus="Set a valid HTTPS shop address, then Refresh.";return;}
 fetching=true;const unsigned token=generation;const LLUUID user=gAgent.getID();eventStatus="Loading events...";
 LLCoros::instance().launch("AurexaEvents",[base,token,user](){auto adapter=std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AurexaEvents",LLCore::HttpRequest::DEFAULT_POLICY_ID);auto http=std::make_shared<LLCore::HttpRequest>();auto options=std::make_shared<LLCore::HttpOptions>();options->setTimeout(15);options->setSSLVerifyPeer(true);options->setSSLVerifyHost(true);
 LLSD out=adapter->getJsonAndSuspend(http,base+"/events",options);if(token!=generation||user!=gAgent.getID())return;fetching=false;
 auto status=LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(out[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
 if(status&&int(status.getType())==200&&out["events"].isArray()&&out["events"].size()<=300){calendar=out["events"];++catalogRevision;eventStatus=calendar.size()?"Catalog updated. Set your own dates below.":"The catalog is empty. You can still add a private event.";}else eventStatus="Calendar unavailable. Update the shop server or try again.";
 });
}
class GridTool final:public LLTool {
 bool dragging=false;LLVector3d first;Grid before;
public:GridTool():LLTool("AurexaDecoratorBox"){}
 bool handleMouseDown(S32 x,S32 y,MASK) override{LLVector3d seen;if(!AurexaTools::visiblePointUnderMouse(x,y,seen))return true;before=grid;first=seen;dragging=true;setMouseCapture(true);return true;}
 bool handleHover(S32 x,S32 y,MASK) override{if(!dragging)return true;LLVector3d end;if(gViewerWindow->mousePointOnPlaneGlobal(end,x,y,first,LLVector3::z_axis)){
 grid.lo=first;grid.hi=end;for(S32 i=0;i<2;++i){grid.lo.mdV[i]=llmin(first.mdV[i],end.mdV[i]);grid.hi.mdV[i]=llmax(first.mdV[i],end.mdV[i]);}grid.hi.mdV[VZ]=grid.lo.mdV[VZ]+3.;grid.valid=(grid.hi-grid.lo).length()<128.&&grid.hi.mdV[0]-grid.lo.mdV[0]>.05&&grid.hi.mdV[1]-grid.lo.mdV[1]>.05;if(gAgent.getRegion())grid.region=gAgent.getRegion()->getRegionID();}return true;}
 bool handleMouseUp(S32 x,S32 y,MASK mask) override{handleHover(x,y,mask);dragging=false;setMouseCapture(false);LLToolMgr::getInstance()->clearTransientTool();return true;}
 bool handleRightMouseDown(S32,S32,MASK) override{if(dragging)grid=before;dragging=false;setMouseCapture(false);LLToolMgr::getInstance()->clearTransientTool();return true;}
 bool handleKey(KEY key,MASK) override{if(key!=KEY_ESCAPE)return false;if(dragging)grid=before;dragging=false;setMouseCapture(false);LLToolMgr::getInstance()->clearTransientTool();return true;}
 void handleDeselect() override{if(dragging)grid=before;dragging=false;setMouseCapture(false);}
};
struct JointRestore {LLQuaternion rotation;U32 serial;};std::map<std::string,JointRestore> restored;
std::vector<std::string> joints(const std::string& group){if(group=="eyes")return {"mEyeLeft","mEyeRight","mFaceEyeAltLeft","mFaceEyeAltRight"};if(group=="neck")return {"mNeck"};return {"mAnkleLeft","mAnkleRight"};}
}
namespace{
// Prims wholly above the grid's top, over the grid, are roof: hide them while
// decorating so the room below is in view.
bool gridRoofHidden(LLViewerObject* object){
 if(!grid.valid||!object||object->isAvatar()||object->isAttachment()||!AurexaTools::gridActive())return false;
 static LLCachedControl<bool> roofOff(gSavedSettings,"AeloDecorRoofOff",true);if(!roofOff)return false;
 const auto at=object->getPositionGlobal();constexpr F64 margin=1.;
 if(at.mdV[VX]<grid.lo.mdV[VX]-margin||at.mdV[VX]>grid.hi.mdV[VX]+margin||at.mdV[VY]<grid.lo.mdV[VY]-margin||at.mdV[VY]>grid.hi.mdV[VY]+margin)return false;
 const LLBBox box=object->getBoundingBoxAgent();const auto lo=box.getMinLocal(),hi=box.getMaxLocal();F32 low=F32_MAX;
 for(int c=0;c<8;++c)low=llmin(low,box.localToAgent(LLVector3(c&1?hi.mV[VX]:lo.mV[VX],c&2?hi.mV[VY]:lo.mV[VY],c&4?hi.mV[VZ]:lo.mV[VZ])).mV[VZ]);
 return low>gAgent.getPosAgentFromGlobal(grid.hi).mV[VZ];
}
}
namespace{
// Looking straight down at the grid, as when drawing Roleplay rooms. The roof
// above the grid's top is cut away while this view is on.
bool topView=false;LLAgentCamera::PhotoView topSaved;LLUUID topRegion;
// Without a grid it looks down at the room you stand in, cut open above this floor.
bool topFree=false;F64 topFloor=0.;
F64 freeCut(){return llclamp(F64(gSavedSettings.getF32("AeloDecorCut")),1.5,8.);}
}
bool AurexaTools::gridTopView(){return topView;}
bool AurexaTools::visiblePointUnderMouse(S32 x,S32 y,LLVector3d& point){
 if(!gViewerWindow||!LLViewerCamera::instanceExists()||!gAgent.getRegion())return false;
 const auto* camera=LLViewerCamera::getInstance();
 LLVector3 direction=gViewerWindow->mouseDirectionGlobal(x,y);direction.normVec();
 const LLVector3 origin=camera->getOrigin();
 // Start at the near clip: anything closer is cut away and not on screen.
 F32 from=camera->getNear()+.02f;
 for(int tries=0;tries<8;++tries){
  const LLVector3 a=origin+direction*from,b=origin+direction*(from+256.f);
  LLVector4a start,end,hit;start.load3(a.mV);end.load3(b.mV);
  auto* object=gPipeline.lineSegmentIntersectInWorld(start,end,false,false,true,false,nullptr,nullptr,nullptr,&hit);
  if(!object)break;
  const LLVector3 at(hit.getF32ptr());
  if(object->isAvatar()||object->isAttachment()||AurexaTools::hideObject(object)){from=(at-origin).length()+.05f;continue;}
  point=gAgent.getPosGlobalFromAgent(at);return true;
 }
 // Nothing built there: the ground, if it is in front of the cut.
 LLVector3d land;
 if(gViewerWindow->mousePointOnLandGlobal(x,y,&land,true)&&(gAgent.getPosAgentFromGlobal(land)-origin).length()>camera->getNear()){point=land;return true;}
 return false;
}
bool AurexaTools::gridBox(LLVector3d& lo,LLVector3d& hi){
 if(!grid.valid||!gAgent.getRegion()||grid.region!=gAgent.getRegion()->getRegionID())return false;
 lo=grid.lo;hi=grid.hi;return true;
}
void AurexaTools::beginGridDraw(){
 static LLPointer<GridTool> tool=new GridTool;
 LLToolMgr::getInstance()->setTransientTool(tool);
 gSavedSettings.setBOOL("AurexaDecoratorSnap",true);
}
bool AurexaTools::gridDrawing(){
 auto* current=LLToolMgr::getInstance()->getCurrentTool();
 return current&&current->getName()=="AurexaDecoratorBox";
}
void AurexaTools::clearGrid(){setGridTopView(false);grid.valid=false;}
void AurexaTools::setGridHeight(F64 metres){if(grid.valid)grid.hi.mdV[VZ]=grid.lo.mdV[VZ]+llclamp(metres,.1,64.);}
void AurexaTools::setGridTopView(bool on){
 if(on==topView)return;
 if(!on){
  topView=false;
  if(gAgent.getRegion()&&gAgent.getRegion()->getRegionID()==topRegion&&!gAgentCamera.cameraMouselook())gAgentCamera.restorePhotoView(topSaved);
  return;
 }
 if(!gAgent.getRegion()||gAgentCamera.cameraMouselook())return;
 topSaved=gAgentCamera.capturePhotoView();topRegion=gAgent.getRegion()->getRegionID();topView=true;topFree=!gridActive();
 LLVector3d focus;F64 height;
 if(topFree){
  // One button, no grid needed: down at the floor under your feet.
  focus=gAgent.getPositionGlobal();
  if(isAgentAvatarValid())focus.mdV[VZ]=gAgent.getPosGlobalFromAgent(gAgentAvatarp->getPositionAgent()).mdV[VZ]-gAgentAvatarp->getPelvisToFoot();
  topFloor=focus.mdV[VZ];height=freeCut()+14.;
 }else{
  focus=(grid.lo+grid.hi)*.5;focus.mdV[VZ]=grid.lo.mdV[VZ];
  const F64 extent=llmax(grid.hi.mdV[VX]-grid.lo.mdV[VX],grid.hi.mdV[VY]-grid.lo.mdV[VY]);
  // High enough to see the whole box; a small offset keeps north up on screen.
  height=(grid.hi.mdV[VZ]-grid.lo.mdV[VZ])+llclamp(extent*1.1,8.,90.);
 }
 gAgentCamera.setFocusOnAvatar(false,false,false);
 gAgentCamera.setCameraPosAndFocusGlobal(focus+LLVector3d(0.,-.6,height),focus,LLUUID::null);
}
F32 AurexaTools::cutawayNear(F32 standard){
 F64 cut=0.;
 if(AeloRPBuild::active())cut=AeloRPBuild::cutGlobalZ();
 else if(topView&&topFree&&gSavedSettings.getBOOL("AeloDecorRoofOff"))cut=topFloor+freeCut();
 else if(gridActive()&&gSavedSettings.getBOOL("AeloDecorRoofOff"))cut=grid.hi.mdV[VZ];
 else return standard;
 if(!LLViewerCamera::instanceExists())return standard;
 // Only while looking (nearly) straight down: a near plane is flat to the
 // view, so at a slant it would cut walls instead of the roof.
 const F32 down=-LLViewerCamera::getInstance()->getAtAxis().mV[VZ];
 if(down<.9f)return standard;
 const F64 above=gAgentCamera.getCameraPositionGlobal().mdV[VZ]-cut;
 if(above<.3)return standard;
 return llclamp(F32(above/down)-.05f,standard,llmax(standard,LLViewerCamera::getInstance()->getFar()*.5f));
}
namespace{
bool parcelOnly(){static LLCachedControl<bool> only(gSavedSettings,"AurexaParcelIsolation",false);return only;}
// Which of the views that hide things are on. Almost always none: then no object has to be looked at.
U32 hidingNow(){return (AeloPhoto::isolatingSubjects()?1u:0u)|(AeloRPBuild::active()?2u:0u)|(parcelOnly()?4u:0u)|(AurexaTools::gridActive()?8u:0u);}
}
// Asked for every object in view, every frame: keep the usual answer cheap.
// Dollhouse is not here, it slices on the graphics card (llaelodollhousecut.h).
bool AurexaTools::hideObject(LLViewerObject* object){
 if(AeloPhoto::isolatingSubjects())return AeloPhoto::hideObject(object);
 if(AeloRPBuild::active()&&AeloRPBuild::roofHidden(object))return true; // Roleplay build mode: roof off
 if(gridRoofHidden(object))return true; // Decoration grid: roof off over the grid
 if(!parcelOnly()||!object||!gAgent.getRegion()||object->isAvatar()||object->isAttachment())return false;
 auto* root=object->getRootEdit();if(!root)return false;
 // The squares are drawn in update(); until then (the switch was only just flipped) ask the long way.
 return parcelMap.fresh?!parcelMap.holds(root):!LLViewerParcelMgr::getInstance()->inAgentParcel(root->getPositionGlobal());
}
bool AurexaTools::gridActive(){static LLCachedControl<bool> snapping(gSavedSettings,"AurexaDecoratorSnap",false);return grid.valid&&snapping&&gAgent.getRegion()&&grid.region==gAgent.getRegion()->getRegionID();}
LLVector3d AurexaTools::snap(const LLVector3d& p,MASK mask){
 if((mask&MASK_SHIFT)||!gridActive())return p;
 for(S32 i=0;i<3;++i)if(p.mdV[i]<grid.lo.mdV[i]||p.mdV[i]>grid.hi.mdV[i])return p;
 LLVector3d out=p;const F32 spacing=gSavedSettings.getF32("AurexaDecoratorSpacing");for(S32 i=0;i<3;++i)out.mdV[i]=llclamp(AurexaToolsPolicy::snap(p.mdV[i],grid.lo.mdV[i],spacing),grid.lo.mdV[i],grid.hi.mdV[i]);return out;
}
void AurexaTools::renderGrid(){
 if(!gridActive()||LLPipeline::sReflectionRender||LLPipeline::sShadowRender||LLPipeline::sRenderingHUDs)return;
 LLGLDepthTest depth(GL_TRUE,GL_FALSE);LLGLDisable blend(GL_BLEND);gGL.flush();gUIProgram.bind();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
 const auto lo=gAgent.getPosAgentFromGlobal(grid.lo),hi=gAgent.getPosAgentFromGlobal(grid.hi);const F32 baseStep=llmax(.01f,gSavedSettings.getF32("AurexaDecoratorSpacing"));const F32 extent=llmax(hi.mV[0]-lo.mV[0],hi.mV[1]-lo.mV[1]);const F32 step=baseStep*llmax(1.f,ceilf(extent/baseStep/128.f));
 gGL.color4f(.35f,.85f,1.f,1.f);gGL.begin(LLRender::LINES);
 auto line=[](F32 a,F32 b,F32 c,F32 d,F32 e,F32 f){gGL.vertex3f(a,b,c);gGL.vertex3f(d,e,f);};
 for(S32 i=0;i<=128;++i){F32 x=lo.mV[0]+F32(i)*step,y=lo.mV[1]+F32(i)*step;if(x<=hi.mV[0])line(x,lo.mV[1],lo.mV[2]+.01f,x,hi.mV[1],lo.mV[2]+.01f);if(y<=hi.mV[1])line(lo.mV[0],y,lo.mV[2]+.01f,hi.mV[0],y,lo.mV[2]+.01f);}
 for(S32 z=0;z<2;++z){const F32 h=z?hi.mV[2]:lo.mV[2];line(lo.mV[0],lo.mV[1],h,hi.mV[0],lo.mV[1],h);line(lo.mV[0],hi.mV[1],h,hi.mV[0],hi.mV[1],h);line(lo.mV[0],lo.mV[1],h,lo.mV[0],hi.mV[1],h);line(hi.mV[0],lo.mV[1],h,hi.mV[0],hi.mV[1],h);}
 for(S32 i=0;i<4;++i){F32 x=(i&1)?hi.mV[0]:lo.mV[0],y=(i&2)?hi.mV[1]:lo.mV[1];line(x,y,lo.mV[2],x,y,hi.mV[2]);}gGL.end();gGL.flush();gUIProgram.unbind();
}
void AurexaTools::beforeAvatar(LLVOAvatar& av){if(!av.isSelf())return;for(const auto& e:restored)if(av.getSkeletonSerialNum()==e.second.serial)if(auto* j=av.getJoint(e.first))j->setRotation(e.second.rotation);restored.clear();}
bool AurexaTools::afterAvatar(LLVOAvatar& av){
 if(!av.isSelf()||AurexaPose::isTarget(av))return false;const LLSD values=gSavedPerAccountSettings.getLLSD("AurexaJointFixes");bool applied=false;
 for(const auto* group:{"eyes","neck","ankles"})if(values[group]["enabled"].asBoolean()){
 const LLSD v=values[group];LLQuaternion q;q.setEulerAngles(llclamp(F32(v["x"].asReal()),-180.f,180.f)*DEG_TO_RAD,llclamp(F32(v["y"].asReal()),-180.f,180.f)*DEG_TO_RAD,llclamp(F32(v["z"].asReal()),-180.f,180.f)*DEG_TO_RAD);
 for(const auto& n:joints(group))if(auto* j=av.getJoint(n)){restored[n]={j->getRotation(),av.getSkeletonSerialNum()};j->setRotation(v["lock"].asBoolean()?q:j->getRotation()*q);applied=true;}}
 return applied;
}
void AurexaTools::update(){
 AeloRPBuild::update();
 AeloDollhouse::update();
 // Walking off takes the camera back behind you. Top view is over then, with nothing left to put back.
 if(topView&&gAgentCamera.getFocusOnAvatar())topView=false;
 if(topView&&(gAgentCamera.cameraMouselook()||!gAgent.getRegion()||gAgent.getRegion()->getRegionID()!=topRegion))setGridTopView(false);
 // The grid was switched off while looking down: the view stays, cut above the same floor.
 else if(topView&&!topFree&&!gridActive()){topFree=true;topFloor=grid.lo.mdV[VZ];}
 if(!gAgent.getRegion()){pendingArrivals.clear();return;}const F64 now=LLFrameTimer::getTotalSeconds();
 if(account!=gAgent.getID()){account=gAgent.getID();region.setNull();previous.clear();pendingArrivals.clear();baseline=false;calendar=LLSD::emptyArray();++catalogRevision;nextPeople=nextEvents=0.;++generation;fetching=false;restored.clear();visibility.clear();}
 if(region!=gAgent.getRegion()->getRegionID()){region=gAgent.getRegion()->getRegionID();previous.clear();pendingArrivals.clear();baseline=false;grid.valid=false;nextPeople=0.;}
 // Until everything that was hidden is back too.
 // Parcel only: the squares are drawn again four times a second, so walking onto another parcel is noticed at once.
 const U32 kind=hidingNow();
 if(!(kind&4u))parcelMap.fresh=false;
 else if(!parcelMap.fresh||now>=parcelMap.next){parcelMap.next=now+.25;if(parcelMap.refresh())sweepAll=true;}
 if(kind!=hidingKind){hidingKind=kind;sweepAll=true;}
 if(kind||!visibility.empty()){
  const S32 count=gObjectList.getNumObjects();
  // The whole picture changed (the switch, another parcel): every object in one go, so it all goes or comes back
  // together. Otherwise a slow walk is enough to catch the few things that move across the line.
  const S32 budget=std::exchange(sweepAll,false)?count:llmin(count,llmax(256,count/16));
  for(S32 n=0;n<budget;++n){
   if(scan>=count)scan=0;auto* o=gObjectList.getObject(scan++);if(!o||o->isDead()||!o->mDrawable)continue;
   const bool hide=hideObject(o),before=visibility.count(o->getID())!=0;
   if(hide==before)continue;
   // Its group is put together again without it (or with it). Nothing of the object itself is made again,
   // and a group is redone once however many of its objects changed.
   o->dirtySpatialGroup();
   if(hide)visibility.insert(o->getID());else visibility.erase(o->getID());
  }
 }
 if(now>=nextPeople){nextPeople=now+2.;auto ids=people();std::set<LLUUID> current(ids.begin(),ids.end());
 if(baseline&&gSavedSettings.getBOOL("AurexaRegionArrivals")){
  for(auto it=pendingArrivals.begin();it!=pendingArrivals.end();){
   if(!current.count(it->first)){it=pendingArrivals.erase(it);continue;}
   const auto display=name(it->first);
   if(display.empty()&&now<it->second){++it;continue;}
   toast((display.empty()?"Someone":display)+" appeared in this region.");
   it=pendingArrivals.erase(it);
  }
  S32 notices=0;for(const auto& id:current)if(!previous.count(id)){if(++notices<=5)showArrival(id,now);}if(notices>5)toast(std::to_string(notices-5)+" more avatars appeared in this region.");
 }else pendingArrivals.clear();
 previous=std::move(current);baseline=true;
 for(auto it=visibility.begin();it!=visibility.end();)if(!gObjectList.findObject(*it))it=visibility.erase(it);else ++it;
 }
 if(now>=nextEvents){nextEvents=now+60.;const LLSD followed=gSavedPerAccountSettings.getLLSD("AurexaEventSubscriptions");if(followed.size()>0)fetchEvents();LLSD notified=gSavedPerAccountSettings.getLLSD("AurexaEventNotified");const F64 wall=LLDate::now().secondsSinceEpoch();
 const LLSD personal=gSavedPerAccountSettings.getLLSD("AurexaPersonalEvents");
 std::vector<LLSD> scheduled;for(auto i=personal.beginMap();i!=personal.endMap();++i)scheduled.push_back(i->second);
 for(const auto& event:rows(calendar))if(!personal.has(event["id"].asString()))scheduled.push_back(event);
 for(const auto& event:scheduled){
 const auto id=event["id"].asString();if(!followed.has(id))continue;for(const auto* stage:{"booths","setup","opens"}){if(std::string(stage)!="opens"&&followed[id].asString()!="creator")continue;const F64 when=event[stage].asReal();const std::string key=id+stage+event[stage].asString();if(!notified.has(key)&&AurexaToolsPolicy::reminder(wall,when,(event.has("lead")?event["lead"].asInteger():gSavedSettings.getS32("AurexaEventLeadMinutes")))){toast(event["name"].asString()+" — "+stage+" at "+LLDate(when).asString());notified[key]=wall;}}}
 LLSD clean=LLSD::emptyMap();for(auto i=notified.beginMap();i!=notified.endMap();++i)if(wall-i->second.asReal()<30.*86400.)clean[i->first]=i->second;gSavedPerAccountSettings.setLLSD("AurexaEventNotified",clean);}
}
void LLFloaterAurexaTools::notice(const std::string& s){getChild<LLTextBox>("status")->setText(s);}
void LLFloaterAurexaTools::refreshPeople(){auto* list=getChild<LLScrollListCtrl>("people");const auto selection=selectedIDs(list);list->deleteAllItems();for(const auto& id:people()){LLSD row;row["value"]=id;row["columns"][0]["column"]="name";const auto display=name(id);row["columns"][0]["value"]=display.empty()?"Loading name…":display;list->addElement(row);}list->selectMultiple(selection);}
void LLFloaterAurexaTools::refreshEvents(){
 mRefreshing=true;mCatalogSeen=catalogRevision;
 auto* list=getChild<LLScrollListCtrl>("events");list->deleteAllItems();
 const LLSD personal=gSavedPerAccountSettings.getLLSD("AurexaPersonalEvents");
 std::vector<LLSD> entries;std::set<std::string> seen;
 if(getChild<LLComboBox>("event_filter")->getValue().asString()!="mine")for(const auto& e:rows(calendar)){entries.push_back(e);seen.insert(e["id"].asString());}
 for(auto i=personal.beginMap();i!=personal.endMap();++i)if(!seen.count(i->first))entries.push_back(i->second);
 for(const auto& e:entries){const auto id=e["id"].asString();const bool mine=personal.has(id);const LLSD v=mine?personal[id]:e;
 LLSD row;row["value"]=id;row["columns"][0]["column"]="name";row["columns"][0]["value"]=(mine?std::string("★ "):std::string())+v["name"].asString();row["columns"][1]["column"]="time";row["columns"][1]["value"]=mine?LLDate(v["opens"].asReal()).asString().substr(0,16):std::string("Set your dates");list->addElement(row);}
 if(!mEventID.empty())list->setSelectedByValue(LLSD(mEventID),true);
 getChild<LLTextBox>("event_status")->setText(eventStatus);mRefreshing=false;
}
void LLFloaterAurexaTools::loadEventIcon(){
 mIcon=nullptr;if(mIconID.size()!=64||mIconID.find_first_not_of("0123456789abcdef")!=std::string::npos)return;
 std::string base=gSavedSettings.getString("AurexaShopURL");if(base.empty())base="https://shop.aeloviewer.com";
 while(!base.empty()&&base.back()=='/')base.pop_back();if(base.compare(0,8,"https://")!=0)return;
 const std::string url=base+"/assets/"+mIconID+".png";auto* texture=LLViewerTextureManager::getFetchedTextureFromUrl(url,FTT_DEFAULT,false,LLGLTexture::BOOST_UI);mIcon=new LLUIImage(url,LLPointer<LLTexture>(texture));
}
void LLFloaterAurexaTools::editEvent(){
 if(mRefreshing)return;mEventID=getChild<LLScrollListCtrl>("events")->getSelectedValue().asString();const LLSD personal=gSavedPerAccountSettings.getLLSD("AurexaPersonalEvents");LLSD v;
 if(personal.has(mEventID))v=personal[mEventID];else for(const auto& e:rows(calendar))if(e["id"].asString()==mEventID){v=e;break;}
 getChild<LLLineEditor>("event_name")->setValue(v["name"]);getChild<LLLineEditor>("event_url")->setValue(v["location"]);
 getChild<LLComboBox>("event_role")->setValue(v.has("role")?v["role"]:LLSD("shopper"));getChild<LLSpinCtrl>("event_timezone")->setValue(v.has("timezone")?v["timezone"]:LLSD(0));getChild<LLSpinCtrl>("lead")->setValue(v.has("lead")?v["lead"]:LLSD(15));
 for(const auto* stage:{"opens","ends","booths","setup"}){std::string date;if(v[stage].asReal()>0.){date=LLDate(v[stage].asReal()+v["timezone"].asReal()*3600.).asString().substr(0,16);if(date.size()>10)date[10]=' ';}getChild<LLLineEditor>(std::string("date_")+stage)->setValue(LLSD(date));}mIconID=v["icon"].asString();loadEventIcon();
}
void LLFloaterAurexaTools::saveEvent(){
 LLSD v;std::string title=getChild<LLLineEditor>("event_name")->getValue().asString();LLStringUtil::trim(title);if(title.empty()){notice("Enter an event name first.");return;}
 const std::string url=getChild<LLLineEditor>("event_url")->getValue().asString();if(!url.empty()&&url.rfind("secondlife://",0)!=0&&url.rfind("https://maps.secondlife.com/secondlife/",0)!=0){notice("Use a Second Life location link, or Use current location.");return;}
 const F64 offset=getChild<LLSpinCtrl>("event_timezone")->getValue().asReal();
 for(const auto* stage:{"opens","ends","booths","setup"}){std::string date=getChild<LLLineEditor>(std::string("date_")+stage)->getValue().asString();LLStringUtil::trim(date);v[stage]=0.;if(date.empty())continue;
 if(date.size()!=16||date[4]!='-'||date[7]!='-'||date[10]!=' '||date[13]!=':'){notice("Use YYYY-MM-DD HH:MM for dates, for example 2026-12-20 18:00.");return;}
 date[10]='T';LLDate parsed;if(!parsed.fromString(date+":00Z")||parsed.asString().substr(0,16)!=date){notice("That date is not valid. Check the month, day and time.");return;}v[stage]=parsed.secondsSinceEpoch()-offset*3600.;}
 if(v["opens"].asReal()<=0.){notice("Set an opening date to schedule your reminder.");return;}if(v["ends"].asReal()>0.&&v["ends"].asReal()<=v["opens"].asReal()){notice("Closing must be after opening.");return;}
 for(const auto* stage:{"booths","setup"})if(v[stage].asReal()>v["opens"].asReal()){notice("Booth payment and setup deadlines must be on or before opening.");return;}
 LLSD personal=gSavedPerAccountSettings.getLLSD("AurexaPersonalEvents");if(!personal.has(mEventID)&&personal.size()>=300){notice("Your schedule is full. Remove an old event first.");return;}if(mEventID.empty()){LLUUID id;id.generate();mEventID=id.asString();}
 v["id"]=mEventID;v["name"]=title;v["location"]=url;v["icon"]=mIconID;v["timezone"]=offset;v["lead"]=getChild<LLSpinCtrl>("lead")->getValue();v["role"]=getChild<LLComboBox>("event_role")->getValue();personal[mEventID]=v;gSavedPerAccountSettings.setLLSD("AurexaPersonalEvents",personal);LLSD followed=gSavedPerAccountSettings.getLLSD("AurexaEventSubscriptions");followed[mEventID]=v["role"];gSavedPerAccountSettings.setLLSD("AurexaEventSubscriptions",followed);nextEvents=0.;refreshEvents();notice("Saved privately for this avatar. Reminders appear while you are signed in.");
}
void LLFloaterAurexaTools::refreshJoints(){const LLSD all=gSavedPerAccountSettings.getLLSD("AurexaJointFixes"),v=all[getChild<LLComboBox>("joint_group")->getValue().asString()];for(const auto* key:{"enabled","lock","x","y","z"})getChild<LLUICtrl>(std::string("joint_")+key)->setValue(v[key]);}
void LLFloaterAurexaTools::setJoint(){LLSD all=gSavedPerAccountSettings.getLLSD("AurexaJointFixes");auto& v=all[getChild<LLComboBox>("joint_group")->getValue().asString()];for(const auto* key:{"enabled","lock","x","y","z"})v[key]=getChild<LLUICtrl>(std::string("joint_")+key)->getValue();gSavedPerAccountSettings.setLLSD("AurexaJointFixes",all);}
bool LLFloaterAurexaTools::postBuild(){
 getChild<LLButton>("refresh_people")->setClickedCallback([this](LLUICtrl*,const LLSD&){refreshPeople();});
 getChild<LLButton>("teleport")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto ids=selectedIDs(getChild<LLScrollListCtrl>("people"));if(ids.empty()||ids.size()>20){notice("Select 1–20 people. Each receives a normal teleport offer.");return;}LLAvatarActions::offerTeleport(ids);});
 getChild<LLButton>("conference")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto ids=selectedIDs(getChild<LLScrollListCtrl>("people"));if(ids.empty()||ids.size()>20){notice("Select 1–20 people for a group conversation.");return;}LLAvatarActions::startConference(ids);});
 getChild<LLButton>("draw_grid")->setClickedCallback([this](LLUICtrl*,const LLSD&){static LLPointer<GridTool> tool=new GridTool;LLToolMgr::getInstance()->setTransientTool(tool);gSavedSettings.setBOOL("AurexaDecoratorSnap",true);notice("Drag on a floor to draw your local grid box. Right-click cancels. Shift bypasses snapping while moving.");});
 getChild<LLButton>("clear_grid")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaTools::setGridTopView(false);grid.valid=false;});
 if(auto* above=findChild<LLButton>("look_above"))above->setClickedCallback([this](LLUICtrl*,const LLSD&){
  if(!AurexaTools::gridTopView()&&!AurexaTools::gridActive()){notice("Draw a grid box first, then look at it from above.");return;}
  AurexaTools::setGridTopView(!AurexaTools::gridTopView());});
 getChild<LLButton>("grid_height")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(grid.valid)grid.hi.mdV[VZ]=grid.lo.mdV[VZ]+getChild<LLSpinCtrl>("height")->getValue().asReal();});
 getChild<LLButton>("return_selected")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(LLSelectMgr::getInstance()->getSelection()->isEmpty()){notice("Select objects in-world first. Return uses normal permissions and confirmation.");return;}handle_object_return();});
 getChild<LLButton>("reset_skeleton")->setClickedCallback([](LLUICtrl*,const LLSD&){if(isAgentAvatarValid()){AurexaPose::stop();gAgentAvatarp->resetSkeleton(true);}});
 getChild<LLComboBox>("joint_group")->setCommitCallback([this](LLUICtrl*,const LLSD&){refreshJoints();});for(const auto* key:{"enabled","lock","x","y","z"})getChild<LLUICtrl>(std::string("joint_")+key)->setCommitCallback([this](LLUICtrl*,const LLSD&){setJoint();});
 getChild<LLButton>("joint_reset")->setClickedCallback([this](LLUICtrl*,const LLSD&){LLSD all=gSavedPerAccountSettings.getLLSD("AurexaJointFixes");all.erase(getChild<LLComboBox>("joint_group")->getValue().asString());gSavedPerAccountSettings.setLLSD("AurexaJointFixes",all);refreshJoints();});
 getChild<LLButton>("refresh_events")->setClickedCallback([](LLUICtrl*,const LLSD&){fetchEvents();});
 getChild<LLScrollListCtrl>("events")->setCommitCallback([this](LLUICtrl*,const LLSD&){editEvent();});
 getChild<LLComboBox>("event_filter")->setCommitCallback([this](LLUICtrl*,const LLSD&){refreshEvents();});
 getChild<LLButton>("new_event")->setClickedCallback([this](LLUICtrl*,const LLSD&){mRefreshing=true;getChild<LLScrollListCtrl>("events")->deselectAllItems();mRefreshing=false;editEvent();notice("Name your private event, enter dates, then Save & follow.");});
 getChild<LLButton>("current_location")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(gAgent.getRegion())getChild<LLLineEditor>("event_url")->setValue(LLSD(LLSLURL(gAgent.getRegion()->getName(),gAgent.getPositionAgent()).getSLURLString()));});
 getChild<LLButton>("follow_event")->setClickedCallback([this](LLUICtrl*,const LLSD&){saveEvent();});
 getChild<LLButton>("unfollow_event")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(mEventID.empty())return;LLSD data=gSavedPerAccountSettings.getLLSD("AurexaEventSubscriptions");data.erase(mEventID);gSavedPerAccountSettings.setLLSD("AurexaEventSubscriptions",data);data=gSavedPerAccountSettings.getLLSD("AurexaPersonalEvents");data.erase(mEventID);gSavedPerAccountSettings.setLLSD("AurexaPersonalEvents",data);refreshEvents();notice("Removed from your schedule. The owner's catalog is unchanged.");});
 getChild<LLButton>("event_location")->setClickedCallback([this](LLUICtrl*,const LLSD&){const std::string url=getChild<LLLineEditor>("event_url")->getValue().asString();if(url.rfind("secondlife://",0)==0||url.rfind("https://maps.secondlife.com/secondlife/",0)==0)LLUrlAction::executeSLURL(url);else notice("Add a Second Life location first.");});
 auto* tabs=getChild<LLTabContainer>("tabs");const std::string section=getName()=="aurexa_avatar_tools"?"avatar":getName()=="aurexa_decorate"?"decorate":"events_tab";
 for(const auto* panel:{"region","avatar","decorate","events_tab"})tabs->setTabVisibility(tabs->getPanelByName(panel),section==panel);tabs->selectTabByName(section);return true;
}
void LLFloaterAurexaTools::onOpen(const LLSD&){if(mAccount!=gAgent.getID()){mAccount=gAgent.getID();mEventID.clear();mIconID.clear();mIcon=nullptr;}getChild<LLComboBox>("joint_group")->setValue(LLSD("eyes"));refreshJoints();if(getName()=="aurexa_tools"){getChild<LLComboBox>("event_filter")->setValue(LLSD("discover"));fetchEvents();refreshEvents();if(mEventID.empty())editEvent();}if(gFloaterView)gFloaterView->adjustToFitScreen(this,false);}
void LLFloaterAurexaTools::draw(){if(auto* above=findChild<LLButton>("look_above")){const std::string label=AurexaTools::gridTopView()?"Back to normal view":"Look from above";if(above->getLabelSelected()!=label){above->setLabel(label);above->setLabelSelected(label);}above->setEnabled(AurexaTools::gridTopView()||AurexaTools::gridActive());}const F64 now=LLFrameTimer::getTotalSeconds();if(now>=mNext){mNext=now+3.;if(getName()=="aurexa_tools"){if(mCatalogSeen!=catalogRevision)refreshEvents();getChild<LLTextBox>("event_status")->setText(eventStatus);}}LLFloater::draw();if(mIcon&&getName()=="aurexa_tools"){auto* slot=getChild<LLView>("event_icon");LLRect rect;slot->localRectToOtherView(slot->getLocalRect(),&rect,this);mIcon->draw(rect,LLColor4::white%getDrawContext().mAlpha);}}
