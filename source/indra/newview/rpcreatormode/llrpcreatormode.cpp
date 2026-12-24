/** Creator Mode presentation; all world edits use native tools. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatormode.h"
#include "llrpbuildtools.h"
#include "llrpcreatorpanel.h"
#include "llrpcreatorphotos.h"
#include "llrpcreatorrack.h"
#include "llrpcreatorstage.h"
#include "llrpcreatorupload.h"
#include "../rpmodemanager/llrpmodemanager.h"
#include "llaelobuildtools.h"
#include "llaeloflycam.h"
#include "llaelophotostudio.h"
#include "llaurexarp.h"
#include "llaurexarlv.h"
#include "llaurexacomponents.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "lldraghandle.h"
#include "llfloatermodelpreview.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "lllineeditor.h"
#include "llmenugl.h"
#include "llmodaldialog.h"
#include "llnotificationsutil.h"
#include "llpanel.h"
#include "llrphudlayout.h"
#include "llrptopbar.h"
#include "llselectmgr.h"
#include "llstartup.h"
#include "lltexteditor.h"
#include "lltoolcomp.h"
#include "lltoolmgr.h"
#include "lltoolpie.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llviewermenu.h"
#include "llviewerwindow.h"
#include <algorithm>
#include <array>
#include <sstream>
#include <string_view>
#include <type_traits>

namespace
{
class CreatorSurface final:public LLPanel
{
public:
    // XUI registers tags by Params type. Reusing LLPanel::Params for another
    // tag triggers LLUICtrlFactory's duplicate-registration crash at startup.
    struct Params:public LLInitParam::Block<Params,LLPanel::Params>{};
    explicit CreatorSurface(const Params& params):LLPanel(params){setBackgroundVisible(false);}
    void draw()override
    {
        RPCreatorDraw::glass(getLocalRect());
        LLPanel::draw();
    }
};
static_assert(!std::is_same_v<CreatorSurface::Params,LLPanel::Params>);
LLDefaultChildRegistry::Register<CreatorSurface> creatorSurface("rp_creator_surface");
constexpr std::array<const char*, 5> presets{"Builder", "Texturer", "Mesh and Clothing", "Scripter", "Product Photography"};
RPModeManager::Snapshot previous;
bool running = false, changing = false, restorePending = false;
// The simple inspector is the default; "All settings" opens the complete editor.
bool fullEditor = false, fullAfterRebuild = false;
bool targetRoleplay = false;
bool disposePending = false;
bool savedStudio = true, leaveAfterRebuild = false, restoreCameraAfterRebuild = true;
// Rebuild at idle, never while a callback in the old editor is on the stack.
int pendingClassic = -1;
LLHandle<LLContextMenu> quickMenu;
LLUUID contextObject, contextRegion;
S32 contextFace = -1, contextX = 0, contextY = 0;
LLRect inspectorRect;
std::string contextSelection;
boost::signals2::scoped_connection selectionConnection;

LLSD settings() { return gSavedPerAccountSettings.getLLSD("AeloCreatorModeData"); }
void saveSettings(const LLSD& value) { gSavedPerAccountSettings.setLLSD("AeloCreatorModeData", value); }

std::string selectionKey()
{
    std::vector<LLUUID> ids;
    auto selection=LLSelectMgr::instance().getSelection();
    if(selection->getObjectCount()>1000)return {};
    for(auto it=selection->begin();it!=selection->end();++it)
        if(auto* object=(*it)->getObject())ids.push_back(object->getID());
    std::sort(ids.begin(),ids.end());
    std::string result=gAgent.getRegion()?gAgent.getRegion()->getRegionID().asString():std::string{};
    result+=gSavedSettings.getBOOL("EditLinkedParts")?"/parts":"/roots";
    result+=LLSelectMgr::instance().getTEMode()?"/faces":"/objects";
    for(const auto& id:ids)result+="/"+id.asString();
    return result;
}

// Native handlers re-evaluate permission/RLV/capability state at dispatch.
bool native(const char* function, const LLSD& value = LLSD(), const char* enable = nullptr)
{
    if (LLModalDialog::activeCount() || gFocusMgr.getMouseCapture()) return false;
    if((std::string_view(function)=="Object.Edit"||std::string_view(function)=="Tools.Link"||std::string_view(function)=="Tools.Unlink")&&AurexaRLV::blocked("edit"))
    {RPCreatorMode::notify("Editing is restricted by RLV.");return false;}
    if (enable)
    {
        const auto* test = LLUICtrl::EnableCallbackRegistry::getValue(enable);
        if (!test || !(*test)(gMenuHolder, value))
        { RPCreatorMode::notify("This action is unavailable for this selection, permissions, or current restrictions."); return false; }
    }
    const auto* callback = LLUICtrl::CommitCallbackRegistry::getValue(function);
    if (!callback) return false;
    (*callback)(gMenuHolder, value);
    return true;
}

LLAeloBuildTools* editor(bool show = true)
{
    if (show)
    {
        // Native Object.Edit handles parcel/selection/RLV rules and tool changes.
        if(LLSelectMgr::instance().getSelection()->getObjectCount()==0)
        {if(AurexaRLV::blocked("edit")||!native("Tools.SelectTool",LLSD("edit")))return nullptr;}
        else if (!native("Object.Edit", LLSD(), "EnableEdit")) return nullptr;
    }
    auto* result = RPBuildTools::current();
    if (!result && show) result = LLFloaterReg::getTypedInstance<LLAeloBuildTools>("build");
    if(result&&show){result->updatePopup(LLCoordGL(),gKeyboard?gKeyboard->currentMask(true):MASK_NONE);result->dirty();}
    if (result && running && show)
    {
        RPBuildTools::inspect(*result,inspectorRect);
    }
    return result;
}

bool contextValid()
{
    auto* object = gObjectList.findObject(contextObject);
    if (!object || object->isDead() || !gAgent.getRegion() || contextRegion != gAgent.getRegion()->getRegionID()) return false;
    auto selected = LLSelectMgr::instance().getSelection();
    return selected->findNode(object) != nullptr && !contextSelection.empty() && contextSelection==selectionKey();
}

class Workspace final : public LLFloater, public LLRPCreatorScreen
{
public:
    explicit Workspace(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void reshape(S32 width, S32 height, bool fromParent = true) override;
    void onClose(bool quitting) override { if (!quitting && running && !changing) RPCreatorMode::leave(); }
    bool handleMouseDown(S32 x, S32 y, MASK mask) override
    {
        // An empty workspace area is the world, including Alt-camera gestures.
        return LLPanel::handleMouseDown(x, y, mask);
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override { return LLPanel::handleRightMouseDown(x,y,mask); }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override { return LLPanel::handleScrollWheel(x,y,clicks); }

    const RPHudLayout::CreatorLayout& areas() const override { return mAreas; }
    bool full() const override { return fullEditor; }
    void setFull(bool on) override;
    const std::string& hand() const override { return mHand; }
    void setHand(const std::string& id) override;
    LLRPCreatorPanel& panel() override { return *mPanel; }
    void adopt();
    void layout();
    void selectionChanged();
    void holdTool();
    void letGo() { mHold = nullptr; }
    void setPreset(const std::string& value);
    void showNotes() { getChild<LLPanel>("notes_panel")->setVisible(true); getChild<LLTextEditor>("project_note")->setFocus(true); }
    void say(const std::string& text) { mStage->say(text); }
    bool dirtyNote() const { return mNoteDirty; }
    void saveNote();
    void resetAccount()
    {
        mNoteObject.setNull();mNoteDirty=false;mLoadingNote=true;
        getChild<LLTextEditor>("project_note")->setText(LLStringExplicit(""));mLoadingNote=false;
    }
private:
    bool mBuilt = false, mNoteDirty = false, mLoadingNote = false;
    LLUUID mNoteObject;
    std::string mHand;
    LLObjectSelectionHandle mHold; // keeps what you picked while no tool window is open
    RPHudLayout::CreatorLayout mAreas{};
    LLRPCreatorStage* mStage = nullptr;
    LLRPCreatorPanel* mPanel = nullptr;
};

Workspace* workspace() { return LLFloaterReg::findTypedInstance<Workspace>("aelo_creator_mode"); }

void disposeWorkspace()
{
    LLFloaterReg::destroyInstance("aelo_creator_setup");
    LLFloaterReg::destroyInstance("aelo_creator_mode");
    if(auto* menu=quickMenu.get())delete menu;
    quickMenu.markDead();contextSelection.clear();LLRPCreatorRack::instance().close();RPCreatorSky::restore();RPCreatorFlat::restore();disposePending=false;
}

bool Workspace::postBuild()
{
    setMouseOpaque(false); setCanDrag(false); setCanResize(false); setCanMinimize(false);
    setFocusStealsFrontmost(false);
    if (auto* drag = getDragHandle()) drag->setVisible(false);
    // The stage is behind everything else and lets the world have empty clicks.
    mStage = new LLRPCreatorStage(*this);
    addChild(mStage);
    mPanel = new LLRPCreatorPanel();
    mPanel->build();
    addChild(mPanel);
    sendChildToFront(getChild<LLPanel>("notes_panel"));
    getChild<LLButton>("close_notes")->setClickedCallback([this](LLUICtrl*,const LLSD&){getChild<LLPanel>("notes_panel")->setVisible(false);});
    getChild<LLButton>("save_note")->setClickedCallback([this](LLUICtrl*, const LLSD&) { saveNote(); });
    getChild<LLTextEditor>("project_note")->setKeystrokeCallback([this](LLTextEditor*) { if (!mLoadingNote) mNoteDirty = true; });
    mBuilt = true; layout(); return true;
}

void Workspace::reshape(S32 width, S32 height, bool fromParent)
{
    LLFloater::reshape(width, height, fromParent);
    if (mBuilt) layout();
}

void Workspace::layout()
{
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    if (width < 200 || height < 220) return;
    mAreas = RPHudLayout::creatorWorkspace(width, height, fullEditor);
    const LLRect side(mAreas.panel.left, mAreas.panel.top, mAreas.panel.right, mAreas.panel.bottom);
    mStage->setShape(getLocalRect());
    // The complete editor takes the panel's place, so only one of them is ever there.
    mPanel->setVisible(!fullEditor);
    if (fullEditor) LLRPCreatorRack::instance().unpeek();
    if (!fullEditor) mPanel->setShape(side);
    auto* notes = getChild<LLPanel>("notes_panel");
    const S32 edge = side.mLeft - 14, high = height - 16;
    notes->setShape(LLRect(edge - notes->getRect().getWidth(), high, edge, high - notes->getRect().getHeight()));
    localRectToScreen(side, &inspectorRect);
    if (gFloaterView) gFloaterView->screenRectToLocal(inspectorRect,&inspectorRect);
    if (auto* build = editor(false); build && fullEditor && build->creatorInspector()) build->setShape(inspectorRect);
}

// The plain pointer picks things with a click. The viewer's own handles appear
// only while you move things by hand.
void Workspace::holdTool()
{
    if (fullEditor || !gBasicToolset) return;
    LLTool* tool = LLToolPie::getInstance();
    if (!mHand.empty() && !AurexaRLV::blocked("edit"))
        tool = mHand == "rotate" ? static_cast<LLTool*>(LLToolCompRotate::getInstance())
            : mHand == "scale" ? static_cast<LLTool*>(LLToolCompScale::getInstance()) : static_cast<LLTool*>(LLToolCompTranslate::getInstance());
    LLToolMgr::getInstance()->setCurrentToolset(gBasicToolset);
    gBasicToolset->selectTool(tool);
}

void Workspace::setHand(const std::string& id)
{
    if (!id.empty() && AurexaRLV::blocked("edit")) { RPCreatorMode::notify("Editing is restricted by RLV."); return; }
    if (fullEditor) setFull(false);
    mHand = id;
    holdTool();
}

void Workspace::setFull(bool on)
{
    if (on == fullEditor)
    {
        if (on) editor();
        return;
    }
    if (on && AurexaRLV::blocked("edit")) { RPCreatorMode::notify("Editing is restricted by RLV."); return; }
    gFocusMgr.setKeyboardFocus(nullptr);
    fullEditor = on;
    if (on) mHand.clear();
    layout();
    if (on)
    {
        if (editor()) return;
        fullEditor = false;
        layout();
        return;
    }
    if (auto* build = editor(false)) build->setVisible(false);
    holdTool();
}

// The edit window is already open with the tool you picked: give it its place.
void Workspace::adopt()
{
    auto* build = editor(false);
    if (!build || fullEditor) return;
    if (AurexaRLV::blocked("edit")) { build->setVisible(false); return; }
    fullEditor = true;
    layout();
    build->updatePopup(LLCoordGL(), gKeyboard ? gKeyboard->currentMask(true) : MASK_NONE);
    build->dirty();
    RPBuildTools::inspect(*build, inspectorRect);
}

void Workspace::setPreset(const std::string& value)
{
    if (std::find(presets.begin(),presets.end(),value)==presets.end()) return;
    auto data=settings();data["start"]=value;saveSettings(data);
    if(value=="Builder")mPanel->showWall();else mPanel->show(LLRPCreatorPanel::Tab::Textures);
}

void Workspace::saveNote()
{
    if(mNoteObject.isNull())return;
    auto data=settings();auto& notes=data["notes"];
    if(notes.size()>=500&&!notes.has(mNoteObject.asString())){RPCreatorMode::notify("Local project limit reached (500 objects).");return;}
    const auto text=getChild<LLTextEditor>("project_note")->getText().substr(0,8192);
    if(text.empty())notes.erase(mNoteObject.asString());else notes[mNoteObject.asString()]=text;
    saveSettings(data);mNoteDirty=false;selectionChanged();RPCreatorMode::notify("Project note saved locally.");
}

void Workspace::selectionChanged()
{
    auto selection=LLSelectMgr::instance().getSelection();
    auto* object=selection->getFirstObject();
    const LLUUID id=object?object->getID():LLUUID::null;
    // A selection change never discards an unsaved note for the previous object.
    if(id!=mNoteObject&&!mNoteDirty)
    {
        mNoteObject=id;mLoadingNote=true;
        getChild<LLTextEditor>("project_note")->setText(settings()["notes"][id.asString()].asString());
        mLoadingNote=false;
    }
    mHold=selection;
    getChild<LLButton>("save_note")->setEnabled(mNoteObject.notNull());
    getChild<LLTextEditor>("project_note")->setEnabled(mNoteObject.notNull());
}

class Setup final:public LLFloater
{
public:
    explicit Setup(const LLSD& key):LLFloater(key){}
    bool postBuild()override
    {
        getChild<LLButton>("start")->setClickedCallback([this](LLUICtrl*,const LLSD&){finish(false);});
        getChild<LLButton>("skip")->setClickedCallback([this](LLUICtrl*,const LLSD&){finish(true);});
        return true;
    }
    void finish(bool skip)
    {
        auto data=settings();data["setup_complete"]=true;
        std::string preset="Builder";
        for(const auto* kind:{"clothing","builds","mesh","textures","scripts","everything"})
            data["interests"][kind]=getChild<LLCheckBoxCtrl>(kind)->get();
        if(!skip)
        {
            if(data["interests"]["clothing"].asBoolean()||data["interests"]["mesh"].asBoolean())preset="Mesh and Clothing";
            else if(data["interests"]["textures"].asBoolean())preset="Texturer";
            else if(data["interests"]["scripts"].asBoolean())preset="Scripter";
        }
        saveSettings(data);closeFloater();if(auto* ui=workspace())ui->setPreset(preset);
    }
};
}

bool RPCreatorMode::active(){return running;}
bool RPCreatorMode::transitionPending(){return changing||restorePending||pendingClassic>=0;}
bool RPCreatorMode::available()
{
    return LLStartUp::getStartupState()>=STATE_STARTED && gAgent.getID().notNull() && gAgent.getRegion()
        && gAgent.getTeleportState()==LLAgent::TELEPORT_NONE;
}
void RPCreatorMode::notify(const std::string& text)
{
    if(auto* ui=workspace())ui->say(text);
}
LLRect RPCreatorMode::inspectorBounds(){return running?inspectorRect:LLRect();}
bool RPCreatorMode::simpleInspector(){return running&&!fullEditor;}

void RPCreatorMode::toggle()
{
    if(changing||LLModalDialog::activeCount()||gFocusMgr.getMouseCapture())return;
    if(running){leave();return;}
    if(!available()||gAgentCamera.cameraMouselook())return;
    if(AeloPhoto::cameraMode())
    {LLNotificationsUtil::add("GenericAlert",LLSD().with("MESSAGE","Finish Photo Studio before switching to Creator Mode. Your photo workspace is still open."));return;}
    changing=true;
    previous.capture();
    if(AeloFlycam::active())AeloFlycam::stop(false);
    savedStudio=gSavedSettings.getBOOL("AeloScrollableBuildTools");
    gSavedSettings.setBOOL("AeloCreatorModeEnabled",true);
    running=true;fullEditor=false;AurexaRP::setCreatorPaused(true);
    if(auto* build=editor(false))build->setVisible(false);
    RPTopBar::selectToolProfile("Build");
    auto* ui=LLFloaterReg::showTypedInstance<Workspace>("aelo_creator_mode");
    if(!ui){running=false;AurexaRP::setCreatorPaused(false);previous.restore(false);changing=false;return;}
    ui->setShape(gFloaterView?gFloaterView->getLocalRect():gViewerWindow->getWindowRectScaled());
    // Only hide the needs HUD. Conversations, notifications and unsaved editors remain available.
    LLFloaterReg::hideInstance("aurexa_rp_hud");
    selectionConnection=LLSelectMgr::instance().mUpdateSignal.connect([](){if(auto* current=workspace())current->selectionChanged();});
    ui->selectionChanged();
    const auto preset=settings()["start"].asString();
    LLRPCreatorRack::instance().open();
    ui->setPreset(preset.empty()?"Mesh and Clothing":preset);
    ui->setHand("");
    // The complete editor behind "All settings" is Edit Studio.
    if(!savedStudio){fullAfterRebuild=false;pendingClassic=0;}
    changing=false;
}

void RPCreatorMode::leave(bool restoreCamera)
{
    if(!running||changing)return;
    if(AeloPhoto::cameraMode())
    {LLNotificationsUtil::add("GenericAlert",LLSD().with("MESSAGE","Finish Photo Studio before leaving Creator Mode. Your current photo and creator workspaces will stay open."));return;}
    if(restoreCamera)LLRPCreatorPhotos::instance().stop();
    // Copies on their way would lose their place, so the first try only says so. A second one means it.
    static F64 toldAt=-100.;
    if(const F64 now=LLTimer::getElapsedSeconds();restoreCamera&&LLRPCreatorRack::instance().busy()&&now-toldAt>8.)
    {toldAt=now;targetRoleplay=false;notify("Still working. Leave again to stop now. What is missing can be made later.");return;}
    if(auto* ui=workspace();ui&&ui->dirtyNote())
    {
        if(restorePending)return;
        restorePending=true;
        LLNotificationsUtil::add("GenericAlertYesCancel",LLSD().with("MESSAGE","Save your local project note and leave Creator Mode? Cancel keeps this workspace open."),LLSD(),
            [restoreCamera](const LLSD& notification,const LLSD& response){
                restorePending=false;
                if(LLNotificationsUtil::getSelectedOption(notification,response)==0)
                {if(auto* current=workspace()){current->saveNote();if(current->dirtyNote())return false;}RPCreatorMode::leave(restoreCamera);}
                else {targetRoleplay=false;gSavedSettings.setBOOL("AeloCreatorModeEnabled",true);}
                return false;
            });
        return;
    }
    if(gSavedSettings.getBOOL("AeloScrollableBuildTools")!=savedStudio)
    {
        leaveAfterRebuild=true;restoreCameraAfterRebuild=restoreCamera;
        pendingClassic=savedStudio?0:1;changing=true;return;
    }
    pendingClassic=-1;
    changing=true;selectionConnection.disconnect();
    if(auto* ui=workspace())ui->letGo();
    LLRPCreatorRack::instance().close();RPCreatorSky::restore();RPCreatorFlat::restore();
    if(auto* menu=quickMenu.get())menu->setVisible(false);
    if(auto* build=editor(false)){build->setCreatorInspector(false);build->setVisible(false);}
    LLFloaterReg::hideInstance("aelo_creator_setup");
    LLFloaterReg::hideInstance("aelo_creator_mode");
    running=false;fullEditor=false;AurexaRP::setCreatorPaused(false);
    previous.restore(restoreCamera);
    if(AurexaRP::active())LLFloaterReg::showInstance("aurexa_rp_hud");
    inspectorRect=LLRect();contextObject.setNull();changing=false;disposePending=true;
    if(targetRoleplay){targetRoleplay=false;AurexaRP::setEnabled(true);}
}

void RPCreatorMode::roleplay()
{
    if(!running){AurexaRP::setEnabled(!AurexaRP::enabled());return;}
    targetRoleplay=true;leave();
}

void RPCreatorMode::classic(bool useClassic)
{
    if(LLModalDialog::activeCount()||gFocusMgr.getMouseCapture())return;
    if(auto* field=dynamic_cast<LLLineEditor*>(gFocusMgr.getKeyboardFocus()))field->onCommit();
    gFocusMgr.setKeyboardFocus(nullptr);
    pendingClassic=useClassic?1:0;fullAfterRebuild=!useClassic;
}

void RPCreatorMode::update()
{
    if(disposePending){if(!running)disposeWorkspace();else disposePending=false;}
    if(running&&!previous.sameSession()){shutdown();return;}
    // What you paid for arrives and is told, with this workspace open or not.
    LLRPCreatorUpload::instance().refresh();
    if(pendingClassic>=0)
    {
        if(gFocusMgr.getMouseCapture()||LLModalDialog::activeCount()||AeloPhoto::cameraMode())return;
        const bool useClassic=pendingClassic!=0;pendingClassic=-1;
        LLRect before;
        LLHandle<LLFloater> old;
        if(auto* build=LLFloaterReg::findInstance("build")){before=build->getRect();old=build->getHandle();}
        gSavedSettings.setBOOL("AeloScrollableBuildTools",!useClassic);
        LLFloaterReg::destroyInstance("build");
        if(auto* build=LLFloaterReg::showTypedInstance<LLAeloBuildTools>("build"))
        {
            if(running)previous.replaceWindow(old,*build);
            if(!before.isEmpty())build->setShape(before);
            build->setCreatorInspector(running&&!useClassic);
            if(auto* ui=workspace();ui&&running)
            {
                fullEditor=!useClassic&&fullAfterRebuild&&!leaveAfterRebuild;
                ui->layout();
                if(!useClassic&&!fullEditor){build->setVisible(false);ui->holdTool();}
                if(useClassic)notify("Classic Edit is open in its own window.");
            }
        }
        if(leaveAfterRebuild){leaveAfterRebuild=false;changing=false;leave(restoreCameraAfterRebuild);return;}
    }
    if(!running)return;
    if(!gSavedSettings.getBOOL("AeloCreatorModeEnabled")){if(!AeloPhoto::cameraMode())leave(false);return;}
    RPCreatorFlat::keep();
    auto* ui=workspace();if(!ui)return;
    const bool visible=available()&&!gAgentCamera.cameraMouselook()&&!AeloPhoto::cameraMode()&&gViewerWindow->getUIVisibility();
    ui->setVisible(visible);
    if(auto* build=editor(false))
    {
        // Edit in a menu opens the complete editor, so give it its place here.
        if(visible&&!fullEditor&&build->getVisible()&&gSavedSettings.getBOOL("AeloScrollableBuildTools"))ui->adopt();
        else if(fullEditor&&build->creatorInspector())build->setVisible(visible);
    }
    LLRPCreatorRack::instance().refresh();
    if(visible)LLRPCreatorPhotos::instance().refresh();
    if(!visible){LLRPCreatorPhotos::instance().stop();LLRPCreatorRack::instance().unpeek();if(auto* menu=quickMenu.get())menu->setVisible(false);contextObject.setNull();return;}
    const LLRect area=gFloaterView?gFloaterView->getLocalRect():gViewerWindow->getWindowRectScaled();
    if(ui->getRect()!=area)ui->setShape(area);
}

void RPCreatorMode::shutdown()
{
    if(running)
    {
        if(previous.sameSession())if(auto* ui=workspace();ui&&ui->dirtyNote())ui->saveNote();
        if(auto* ui=workspace()){ui->resetAccount();ui->setVisible(false);}
        if(auto* build=editor(false)){build->setCreatorInspector(false);build->setVisible(false);}
        gSavedSettings.setBOOL("AeloScrollableBuildTools",savedStudio);
    }
    LLRPCreatorRack::instance().close();LLRPCreatorUpload::instance().clear();RPCreatorSky::restore();RPCreatorFlat::restore();
    selectionConnection.disconnect();running=false;fullEditor=false;changing=false;restorePending=false;targetRoleplay=false;pendingClassic=-1;
    leaveAfterRebuild=false;fullAfterRebuild=false;
    previous.clear();AurexaRP::setCreatorPaused(false);
    if(auto* menu=quickMenu.get())menu->setVisible(false);
    contextObject.setNull();inspectorRect=LLRect();
    disposeWorkspace();
}

bool RPCreatorMode::keyDown(KEY key,MASK mask,bool repeated)
{
    if(key==KEY_ESCAPE&&mask==MASK_NONE&&running&&LLRPCreatorPhotos::instance().busy()){LLRPCreatorPhotos::instance().stop();return true;}
    // An unmodified typing key never consults creator settings or allocates.
    if(mask==MASK_NONE)return false;
    if(LLModalDialog::activeCount()||gFocusMgr.getMouseCapture())return false;
    const KEY shortcut=static_cast<KEY>(llclamp(gSavedSettings.getS32("AeloCreatorModeKey"),S32('A'),S32('Z')));
    const MASK modifiers=static_cast<MASK>(gSavedSettings.getU32("AeloCreatorModeModifiers"));
    if(key==shortcut&&mask==modifiers){if(!repeated)toggle();return true;}
    if(!running)return false;
    if(key=='K'&&mask==(MASK_CONTROL|MASK_ALT)){if(!repeated)action("find");return true;}
    // Undo what the panel did, unless you are typing.
    if(key=='Z'&&mask==MASK_CONTROL&&!gFocusMgr.getKeyboardFocus()&&LLRPCreatorRack::instance().canUndo())
    {if(!repeated)LLRPCreatorRack::instance().undo();return true;}
    if(key=='T'&&mask==(MASK_CONTROL|MASK_ALT)){if(!repeated)action("texture");return true;}
    return false;
}

void RPCreatorMode::action(const std::string& id)
{
    if(!running||!available())return;
    if(id!="find"&&id!="notes")LLRPCreatorPhotos::instance().stop(); // every other tool needs the world the way it is
    if(id=="classic"){classic();return;}
    auto* ui=workspace();if(!ui)return;
    if(id=="creator_inspector")
    {
        if(gSavedSettings.getBOOL("AeloScrollableBuildTools"))ui->setFull(true);else classic(false);
        return;
    }
    if(id=="find")
    {
        ui->setFull(false);
        auto& panel=ui->panel();
        panel.show(panel.open()==LLRPCreatorPanel::Open::Tools?LLRPCreatorPanel::Open::None:LLRPCreatorPanel::Open::Tools);
        return;
    }
    if(id=="notes"){ui->showNotes();return;}
    if(id=="setup"){LLFloaterReg::showInstance("aelo_creator_setup");return;}
    if(id=="wells"){LLFloaterReg::showInstance("notification_well_window");return;}
    if(id.starts_with("preset:")){ui->setPreset(id.substr(7));return;}
    if(!fullEditor&&(id=="move"||id=="rotate"||id=="scale")){ui->setHand(id);return;}
    if(id=="away"){native("Object.Take",LLSD(),"Object.VisibleTake");return;}
    if(id=="create"){if(!AurexaRLV::blocked("edit")){if(native("Tools.SelectTool",LLSD("create"))&&gSavedSettings.getBOOL("AeloScrollableBuildTools"))ui->adopt();}else notify("Editing is restricted by RLV.");return;}
    if(id=="undo"||id=="redo")
    {
        auto& manager=LLSelectMgr::instance();
        if(id=="undo"&&manager.canUndo())manager.undo();
        else if(id=="redo"&&manager.canRedo())manager.redo();
        else notify("No native undo is available for this edit. Uploads and script side effects are not reversible.");
        return;
    }
    if(id=="link"||id=="unlink")
    {
        if(id=="unlink"&&LLSelectMgr::instance().getSelection()->getObjectCount()>1)
        {
            const auto selection=selectionKey();
            LLNotificationsUtil::add("GenericAlertYesCancel",LLSD().with("MESSAGE","Unlink the selected objects? This changes their linksets."),LLSD(),
                [selection](const LLSD& notification,const LLSD& response){
                    if(running&&!selection.empty()&&selection==selectionKey()&&LLNotificationsUtil::getSelectedOption(notification,response)==0)
                        native("Tools.Unlink",LLSD(),"Tools.EnableUnlink");
                    return false;
                });
        }
        else native(id=="link"?"Tools.Link":"Tools.Unlink",LLSD(),id=="link"?"Tools.EnableLink":"Tools.EnableUnlink");
        return;
    }
    if(id=="upload"){ui->setFull(false);ui->panel().show(LLRPCreatorPanel::Open::Upload);return;}
    if(id=="mesh"){LLFloaterModelPreview::showModelPreview();return;}
    if(id=="rig"){LLFloaterReg::showInstance("aurexa_creator",LLSD("rig_preview"));return;}
    if(id=="packaging"){LLFloaterReg::showInstance("aurexa_creator",LLSD("packaging"));return;}
    if(id=="photo"){LLFloaterReg::showInstance("aelo_photo_studio");return;}
    if(id=="surface"){LLFloaterReg::showInstance("aelo_surface_placement");return;}
    ui->setFull(true);
    if(fullEditor)if(auto* build=editor(false))build->creatorAction(id);
}

bool RPCreatorMode::drop(const std::string& files,bool commit)
{
    auto* ui=running&&available()?workspace():nullptr;
    if(!ui||!ui->getVisible()||LLModalDialog::activeCount())return false;
    std::vector<std::string> list;
    std::string line;
    std::istringstream lines(files);
    while(std::getline(lines,line)&&list.size()<200)
        if(!line.empty()&&line!="aelo-files-v1"&&line.find('\0')==std::string::npos)list.push_back(line);
    if(list.empty())return false;
    auto& uploads=LLRPCreatorUpload::instance();
    if(!commit){uploads.hover(S32(list.size()));return true;}
    ui->setFull(false);
    ui->panel().show(LLRPCreatorPanel::Open::Upload);
    uploads.add(list);
    return true;
}

bool RPCreatorMode::showContext(const LLPickInfo& pick)
{
    if(running&&LLRPCreatorPhotos::instance().busy())return true; // the meshes are hidden or having their picture taken
    if(!running||!gSavedSettings.getBOOL("AeloCreatorQuickActions")||!available()||LLModalDialog::activeCount()
        ||(pick.mKeyMask&(MASK_ALT|MASK_SHIFT))||!LLMenuGL::sMenuContainer)return false;
    auto object=pick.getObject();
    if(!object||object->isAvatar()||(object->isAttachment()&&!object->permYouOwner()))return false;
    contextObject=object->getID();contextFace=pick.mObjectFace;contextRegion=gAgent.getRegion()->getRegionID();
    contextSelection=selectionKey();
    if(gMenuHolder)gMenuHolder->setObjectSelection(LLSelectMgr::instance().getSelection());
    contextX=pick.mMousePt.mX;contextY=pick.mMousePt.mY;
    auto* menu=quickMenu.get();
    if(!menu)
    {
        LLContextMenu::Params params;params.name("creator_quick_actions");
        menu=LLUICtrlFactory::create<LLContextMenu>(params);LLMenuGL::sMenuContainer->addChild(menu);quickMenu=menu->getHandle();
    }
    menu->deleteAllChildren();
    const auto add=[menu](const std::string& label,const std::string& id,bool editing=true){
        LLMenuItemCallGL::Params params;params.name(id);params.label(label);
        auto* item=LLUICtrlFactory::create<LLMenuItemCallGL>(params);
        const auto* allowed=LLUICtrl::EnableCallbackRegistry::getValue("EnableEdit");
        item->setEnabled(!editing||(allowed&&(*allowed)(gMenuHolder,LLSD())));
        item->setEnableCallback([editing,id](LLUICtrl*,const LLSD&){
            if(!running)return false;
            if(!editing)return true;
            if(AurexaRLV::blocked("edit"))return false;
            const char* enable=id=="link"?"Tools.EnableLink":id=="unlink"?"Tools.EnableUnlink":"EnableEdit";
            const auto* check=LLUICtrl::EnableCallbackRegistry::getValue(enable);
            return check&&(*check)(gMenuHolder,LLSD());
        });
        item->setToolTip(LLStringExplicit("Uses normal viewer permissions. Hold Shift for the Classic object menu."));
        item->setClickCallback([id](LLUICtrl*,const LLSD&){
            if(!contextValid()){RPCreatorMode::notify("The clicked object or selection changed. Right-click it again.");return;}
            if(id=="more") {if(gMenuObject)gMenuObject->show(contextX,contextY);return;}
            if(id=="texture_face"||id=="texture_all")
            {
                auto* ui=workspace();if(!ui)return;
                ui->setFull(true);
                if(auto* build=fullEditor?editor(false):nullptr)
                {
                    if(id=="texture_face")build->creatorFace(contextFace);else build->creatorAllFaces();
                    build->creatorAction("texture");
                }
                return;
            }
            RPCreatorMode::action(id);
        });
        menu->addChild(item);
    };
    add("All settings","select");
    if(contextFace>=0){add("Texture this face","texture_face");add("Texture all faces","texture_all");}
    else add("Texture","texture");
    add("Material and color","material");add("Size and position","position");
    add("Preview placement on a surface","surface");
    add("Link selection","link");add("Unlink selection","unlink");
    add("Content and scripts","content");add("More / Classic menu","more",false);
    menu->show(contextX,contextY);return true;
}

void RPCreatorMode::registerUI()
{
    LLFloaterReg::add("aelo_creator_mode","floater_rp_creator_mode.xml",&LLFloaterReg::build<Workspace>);
    LLFloaterReg::add("aelo_creator_setup","floater_rp_creator_setup.xml",&LLFloaterReg::build<Setup>);
    auto& commits=LLUICtrl::CommitCallbackRegistry::currentRegistrar();
    commits.add("RPCreatorMode.Toggle",[](LLUICtrl*,const LLSD&){toggle();});
    commits.add("RPCreatorMode.Action",[](LLUICtrl*,const LLSD& value){action(value.asString());});
    auto& enables=LLUICtrl::EnableCallbackRegistry::currentRegistrar();
    enables.add("RPCreatorMode.Active",[](LLUICtrl*,const LLSD&){return active();});
    enables.add("RPCreatorMode.Available",[](LLUICtrl*,const LLSD&){return available();});
}
