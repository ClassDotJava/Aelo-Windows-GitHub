/** Creator Mode presentation; all world edits use native tools. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatormode.h"
#include "llrpbuildtools.h"
#include "../rpmodemanager/llrpmodemanager.h"
#include "llaelobuildtools.h"
#include "llaelooriginmotion.h"
#include "llaeloflycam.h"
#include "llaelophotostudio.h"
#include "llaurexarp.h"
#include "llaurexarlv.h"
#include "llaurexacomponents.h"
#include "llaurexathemepalette.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "lldraghandle.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "lllineeditor.h"
#include "llmenugl.h"
#include "llmodaldialog.h"
#include "llnotificationsutil.h"
#include "llpanel.h"
#include "llrphudlayout.h"
#include "llrptopbar.h"
#include "llscrolllistctrl.h"
#include "llselectmgr.h"
#include "llstartup.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "lltexteditor.h"
#include "lltoolmgr.h"
#include "lltooltip.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llviewermenu.h"
#include "llviewerwindow.h"
#include <algorithm>
#include <array>
#include <memory>
#include <limits>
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
        const auto& tokens=AurexaThemePalette::current();
        const auto alpha=getDrawContext().mAlpha;
        AurexaProfileDraw::rounded(getLocalRect(),8.f,tokens.surface%alpha,tokens.surface%alpha);
        LLPanel::draw();
    }
};
static_assert(!std::is_same_v<CreatorSurface::Params,LLPanel::Params>);
LLDefaultChildRegistry::Register<CreatorSurface> creatorSurface("rp_creator_surface");
class CreatorToolButton final:public LLButton
{
public:
    struct Params:public LLInitParam::Block<Params,LLButton::Params>{};
    explicit CreatorToolButton(const Params& params):LLButton(params){}
    bool handleToolTip(S32, S32, MASK)override
    {
        if(!gSavedSettings.getBOOL("BasicUITooltips"))return true;
        const auto message=getToolTip();
        if(message.empty())return false;
        LLToolTipMgr::instance().show(LLToolTip::Params().message(message)
            .sticky_rect(calcScreenRect()).delay_time(.2f)
            .visible_time_near(std::numeric_limits<F32>::max())
            .visible_time_over(std::numeric_limits<F32>::max()).visible_time_far(0.f));
        return true;
    }
};
struct Tool { const char* id; const char* label; const char* glyph; };
constexpr std::array tools{
    Tool{"select", "Select", "Command_Build_Icon"},
    Tool{"move", "Move", "Command_Move_Icon"},
    Tool{"rotate", "Rotate", "Command_Build_Icon"},
    Tool{"scale", "Scale", "Command_Build_Icon"},
    Tool{"surface", "Place on surface", "Command_Build_Icon"},
    Tool{"face", "Select face", "Inv_Texture"},
    Tool{"link", "Link", "Command_Build_Icon"},
    Tool{"texture", "Texture", "Inv_Texture"},
    Tool{"material", "Material", "Inv_Material"},
    Tool{"script", "Content and scripts", "Inv_Script"},
    Tool{"mesh", "Bulk mesh upload", "Inv_Mesh"},
    Tool{"upload", "Upload image", "Inv_Texture"},
    Tool{"rig", "Rig Preview", "Command_Appearance_Icon"},
    Tool{"packaging", "Packaging", "Command_Inventory_Icon"}};
constexpr std::array<const char*, 5> presets{"Builder", "Texturer", "Mesh and Clothing", "Scripter", "Product Photography"};
RPModeManager::Snapshot previous;
bool running = false, changing = false, restorePending = false;
bool targetRoleplay = false;
bool disposePending = false;
bool savedStudio = true, leaveAfterRebuild = false, restoreCameraAfterRebuild = true;
// Rebuild at idle, never while a callback in the old editor is on the stack.
int pendingClassic = -1;
LLHandle<LLContextMenu> quickMenu;
LLUUID contextObject, contextRegion;
S32 contextFace = -1, contextX = 0, contextY = 0;
LLRect inspectorRect;
std::string statusText;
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

class Workspace final : public LLFloater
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
    void layout();
    void selectionChanged();
    void refreshCommands();
    bool dirtyNote() const { return mNoteDirty; }
    void saveNote();
    void setPreset(const std::string& value);
    void resetAccount()
    {
        mNoteObject.setNull();mNoteDirty=false;mLoadingNote=true;
        getChild<LLTextEditor>("project_note")->setText(LLStringExplicit(""));mLoadingNote=false;
    }
    void setStatus(const std::string& text) { getChild<LLTextBox>("status")->setText(text); }
private:
    bool mBuilt = false, mNoteDirty = false, mLoadingNote = false;
    LLUUID mNoteObject;
    std::array<LLButton*, tools.size()> mTools{};
};

Workspace* workspace() { return LLFloaterReg::findTypedInstance<Workspace>("aelo_creator_mode"); }

void disposeWorkspace()
{
    LLFloaterReg::destroyInstance("aelo_creator_setup");
    LLFloaterReg::destroyInstance("aelo_creator_mode");
    if(auto* menu=quickMenu.get())delete menu;
    quickMenu.markDead();contextSelection.clear();statusText.clear();disposePending=false;
}

bool Workspace::postBuild()
{
    setMouseOpaque(false); setCanDrag(false); setCanResize(false); setCanMinimize(false);
    setFocusStealsFrontmost(false);
    if (auto* drag = getDragHandle()) drag->setVisible(false);
    auto* choices = getChild<LLComboBox>("preset");
    for (const auto* name : presets) choices->add(name, LLSD(name));
    choices->setCommitCallback([this](LLUICtrl* control, const LLSD&) { setPreset(control->getValue().asString()); });
    getChild<LLButton>("mode")->setClickedCallback([](LLUICtrl*, const LLSD&) { RPCreatorMode::toggle(); });
    getChild<LLButton>("classic")->setClickedCallback([](LLUICtrl*, const LLSD&) { RPCreatorMode::classic(); });
    getChild<LLButton>("creator_inspector")->setClickedCallback([](LLUICtrl*,const LLSD&){RPCreatorMode::classic(false);});
    getChild<LLButton>("find_command")->setClickedCallback([](LLUICtrl*,const LLSD&){RPCreatorMode::action("find");});
    getChild<LLButton>("notifications")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("notification_well_window");});
    getChild<LLButton>("notes")->setClickedCallback([this](LLUICtrl*,const LLSD&){getChild<LLPanel>("notes_panel")->setVisible(true);});
    getChild<LLButton>("close_commands")->setClickedCallback([this](LLUICtrl*,const LLSD&){getChild<LLPanel>("command_panel")->setVisible(false);});
    getChild<LLButton>("close_notes")->setClickedCallback([this](LLUICtrl*,const LLSD&){getChild<LLPanel>("notes_panel")->setVisible(false);});
    getChild<LLButton>("setup")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aelo_creator_setup"); });
    getChild<LLButton>("undo")->setClickedCallback([](LLUICtrl*, const LLSD&) { RPCreatorMode::action("undo"); });
    getChild<LLButton>("redo")->setClickedCallback([](LLUICtrl*, const LLSD&) { RPCreatorMode::action("redo"); });
    getChild<LLButton>("save_layout")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        auto data = settings();
        const auto area = getRect();
        const auto key = std::to_string(area.getWidth()) + "x" + std::to_string(area.getHeight());
        const auto preset = getChild<LLComboBox>("preset")->getValue().asString();
        if(data["layouts"].size()>=64&&!data["layouts"].has(key)){RPCreatorMode::notify("The local work-area layout limit is 64.");return;}
        auto& layout = data["layouts"][key][preset];
        if (const auto* build = editor(false))
        {
            layout["width"] = build->getRect().getWidth();
            layout["height"] = build->getRect().getHeight();
        }
        layout["compact"] = getChild<LLCheckBoxCtrl>("compact")->get();
        data["schema"] = 1; saveSettings(data);
        RPCreatorMode::notify("Workspace layout saved locally for this work area.");
    });
    getChild<LLCheckBoxCtrl>("compact")->setCommitCallback([this](LLUICtrl*, const LLSD&) { layout(); });
    getChild<LLButton>("save_note")->setClickedCallback([this](LLUICtrl*, const LLSD&) { saveNote(); });
    getChild<LLTextEditor>("project_note")->setKeystrokeCallback([this](LLTextEditor*) { if (!mLoadingNote) mNoteDirty = true; });
    getChild<LLLineEditor>("command_query")->setKeystrokeCallback([this](LLLineEditor*, void*) { refreshCommands(); }, nullptr);
    auto* commands = getChild<LLScrollListCtrl>("commands");
    commands->setDoubleClickCallback([this]() {
        if (auto* row = getChild<LLScrollListCtrl>("commands")->getFirstSelected())
            RPCreatorMode::action(row->getValue().asString());
    });
    getChild<LLButton>("run_command")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (auto* row = getChild<LLScrollListCtrl>("commands")->getFirstSelected())
            RPCreatorMode::action(row->getValue().asString());
    });
    for (size_t i = 0; i < tools.size(); ++i)
    {
        CreatorToolButton::Params params;
        params.name(std::string("creator_") + tools[i].id);
        params.label(""); params.tool_tip(tools[i].label);
        params.image_overlay(LLUI::getUIImage(tools[i].glyph));
        auto* button = LLUICtrlFactory::create<CreatorToolButton>(params);
        button->setClickedCallback([i](LLUICtrl*, const LLSD&) { RPCreatorMode::action(tools[i].id); });
        getChild<LLPanel>("dock")->addChild(button); mTools[i] = button;
    }
    mBuilt = true; refreshCommands(); layout(); return true;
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
    const S32 gap = 8, inset = 12;
    const bool compact = getChild<LLCheckBoxCtrl>("compact")->get();
    const auto layoutKey=std::to_string(width)+"x"+std::to_string(height);
    const auto preset=getChild<LLComboBox>("preset")->getValue().asString();
    const auto saved=settings()["layouts"][layoutKey][preset];
    auto fit = RPHudLayout::creatorWorkspace(width, height, compact,saved["width"].asInteger(),static_cast<S32>(mTools.size()));
    if(saved["height"].isInteger())fit.inspector.bottom=llmax(100,fit.inspector.top-llmax(470,saved["height"].asInteger()));
    const auto place = [](LLView* view, const RPHudLayout::Bounds& box) { view->setShape(LLRect(box.left, box.top, box.right, box.bottom)); };
    place(getChild<LLPanel>("top"), fit.header);
    place(getChild<LLPanel>("dock"), fit.dock);
    place(getChild<LLPanel>("bottom"), fit.status);
    // Header uses a wrapping second row on narrow logical work areas.
    const S32 headerWidth = fit.header.width();
    getChild<LLButton>("mode")->setShape(LLRect(8, fit.header.height()-8, 110, fit.header.height()-40));
    getChild<LLComboBox>("preset")->setShape(LLRect(118, fit.header.height()-8, llmin(338, headerWidth-8), fit.header.height()-40));
    getChild<LLButton>("classic")->setShape(LLRect(llmax(8,headerWidth-208), 38, llmax(100,headerWidth-108), 8));
    getChild<LLButton>("setup")->setShape(LLRect(llmax(108,headerWidth-100), 38, headerWidth-8, 8));
    const bool wide=headerWidth>=1160;
    for(const auto* name:{"notes","creator_inspector"})getChild<LLButton>(name)->setVisible(wide);
    getChild<LLButton>("find_command")->setShape(wide?LLRect(346,38,470,8):LLRect(8,38,132,8));
    getChild<LLButton>("notifications")->setShape(wide?LLRect(710,38,834,8):LLRect(140,38,264,8));
    getChild<LLTextBox>("selection")->setShape(LLRect(fit.dock.right+16,fit.header.bottom-12,llmax(fit.dock.right+32,fit.inspector.left-16),fit.header.bottom-38));
    const S32 size = fit.button;
    for (size_t i = 0; i < mTools.size(); ++i)
    {
        const S32 row = static_cast<S32>(i) / fit.columns, column = static_cast<S32>(i) % fit.columns;
        const S32 top = fit.dock.height() - gap - row*(size+gap);
        mTools[i]->setShape(LLRect(gap+column*(size+gap),top,gap+column*(size+gap)+size,top-size));
    }
    const S32 bottomWidth = fit.status.width();
    const S32 buttonTop = fit.status.height()-8;
    const auto box = [buttonTop](S32 left,S32 span) { return LLRect(left,buttonTop,left+span,buttonTop-28); };
    getChild<LLCheckBoxCtrl>("snap")->setShape(box(8,68));
    getChild<LLButton>("undo")->setShape(box(80,64));
    getChild<LLButton>("redo")->setShape(box(152,64));
    getChild<LLCheckBoxCtrl>("compact")->setShape(box(224,100));
    getChild<LLButton>("save_layout")->setShape(box(llmax(8,bottomWidth-124),116));
    getChild<LLTextBox>("status")->setShape(LLRect(8,buttonTop-36,llmax(80,bottomWidth-8),8));
    const S32 paletteWidth = llmin(420,llmax(220,width-2*inset));
    const S32 paletteLeft = llmax(inset, (width-paletteWidth)/2);
    getChild<LLPanel>("command_panel")->setShape(LLRect(paletteLeft,height-120,paletteLeft+paletteWidth,llmax(130,height-490)));
    if (!fit.inspector.width()) return;
    localRectToScreen(LLRect(fit.inspector.left,fit.inspector.top,fit.inspector.right,fit.inspector.bottom), &inspectorRect);
    if (gFloaterView) gFloaterView->screenRectToLocal(inspectorRect,&inspectorRect);
    if (auto* build = editor(false); build && build->creatorInspector()) build->setShape(inspectorRect);
}

void Workspace::refreshCommands()
{
    auto* list = getChild<LLScrollListCtrl>("commands"); list->deleteAllItems();
    std::string query = getChild<LLLineEditor>("command_query")->getText(); LLStringUtil::toLower(query);
    const auto add = [&](const std::string& id,const std::string& label) {
        std::string text=label;LLStringUtil::toLower(text);if(!query.empty()&&text.find(query)==std::string::npos)return;
        LLSD row;row["value"]=id;row["columns"][0]["column"]="label";row["columns"][0]["value"]=label;list->addElement(row);
    };
    for (const auto& tool:tools) add(tool.id,tool.label);
    for (const auto* name:presets) add(std::string("preset:")+name,std::string("Workspace: ")+name);
    for (const auto* name:{"position","permissions","features","content","find","notes","undo","redo","classic","creator_inspector"}) add(name,name);
}

void Workspace::setPreset(const std::string& value)
{
    if (std::find(presets.begin(),presets.end(),value)==presets.end()) return;
    auto data=settings();data["preset"]=value;saveSettings(data);
    getChild<LLComboBox>("preset")->setValue(value);
    const auto area=getRect();
    const auto key=std::to_string(area.getWidth())+"x"+std::to_string(area.getHeight());
    const auto saved=data["layouts"][key][value];
    if (saved.has("compact")) getChild<LLCheckBoxCtrl>("compact")->set(saved["compact"].asBoolean());
    layout();
    if(value=="Texturer") RPCreatorMode::action("face");
    else if(value=="Mesh and Clothing") RPCreatorMode::action("rig");
    else if(value=="Scripter") RPCreatorMode::action("content");
    else if(value=="Product Photography") RPCreatorMode::action("photo");
    else RPCreatorMode::action("position");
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
    const auto* node=selection->getFirstRootNode();
    auto* object=selection->getFirstObject();
    const LLUUID id=object?object->getID():LLUUID::null;
    // A selection change never discards an unsaved note for the previous object.
    if(id!=mNoteObject&&!mNoteDirty)
    {
        mNoteObject=id;mLoadingNote=true;
        getChild<LLTextEditor>("project_note")->setText(settings()["notes"][id.asString()].asString());
        mLoadingNote=false;
    }
    getChild<LLTextBox>("selection")->setText(node?node->mName:"Select an object to inspect it");
    getChild<LLButton>("save_note")->setEnabled(mNoteObject.notNull());
    getChild<LLTextEditor>("project_note")->setEnabled(mNoteObject.notNull());
    getChild<LLButton>("undo")->setEnabled(LLSelectMgr::instance().canUndo());
    getChild<LLButton>("redo")->setEnabled(LLSelectMgr::instance().canRedo());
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
    statusText=text;if(auto* ui=workspace())ui->setStatus(text);
}
LLRect RPCreatorMode::inspectorBounds(){return running?inspectorRect:LLRect();}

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
    running=true;AurexaRP::setCreatorPaused(true);
    RPTopBar::selectToolProfile("Build");
    auto* ui=LLFloaterReg::showTypedInstance<Workspace>("aelo_creator_mode");
    if(!ui){running=false;AurexaRP::setCreatorPaused(false);previous.restore(false);changing=false;return;}
    ui->setShape(gFloaterView?gFloaterView->getLocalRect():gViewerWindow->getWindowRectScaled());
    // Only hide the needs HUD. Conversations, notifications and unsaved editors remain available.
    LLFloaterReg::hideInstance("aurexa_rp_hud");
    selectionConnection=LLSelectMgr::instance().mUpdateSignal.connect([](){if(auto* current=workspace())current->selectionChanged();});
    ui->selectionChanged();
    const auto preset=settings()["preset"].asString();
    ui->setPreset(preset.empty()?"Builder":preset);
    if(!savedStudio)classic(false);
    if(!settings()["setup_complete"].asBoolean())LLFloaterReg::showInstance("aelo_creator_setup");
    notify("Creator Mode · Your theme and normal edit permissions are unchanged.");
    changing=false;
}

void RPCreatorMode::leave(bool restoreCamera)
{
    if(!running||changing)return;
    if(AeloPhoto::cameraMode())
    {LLNotificationsUtil::add("GenericAlert",LLSD().with("MESSAGE","Finish Photo Studio before leaving Creator Mode. Your current photo and creator workspaces will stay open."));return;}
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
    if(auto* menu=quickMenu.get())menu->setVisible(false);
    if(auto* build=editor(false)){build->setCreatorInspector(false);build->setVisible(false);}
    LLFloaterReg::hideInstance("aelo_creator_setup");
    LLFloaterReg::hideInstance("aelo_creator_mode");
    running=false;AurexaRP::setCreatorPaused(false);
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
    pendingClassic=useClassic?1:0;
}

void RPCreatorMode::update()
{
    if(disposePending){if(!running)disposeWorkspace();else disposePending=false;}
    if(running&&!previous.sameSession()){shutdown();return;}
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
        }
        notify(useClassic?"Classic Edit is active. Choose Creator inspector to return.":"Creator inspector restored.");
        if(leaveAfterRebuild){leaveAfterRebuild=false;changing=false;leave(restoreCameraAfterRebuild);return;}
    }
    if(!running)return;
    if(!gSavedSettings.getBOOL("AeloCreatorModeEnabled")){if(!AeloPhoto::cameraMode())leave(false);return;}
    auto* ui=workspace();if(!ui)return;
    const bool visible=available()&&!gAgentCamera.cameraMouselook()&&!AeloPhoto::cameraMode()&&gViewerWindow->getUIVisibility();
    ui->setVisible(visible);
    if(auto* build=editor(false);build&&build->creatorInspector())build->setVisible(visible);
    if(!visible){if(auto* menu=quickMenu.get())menu->setVisible(false);contextObject.setNull();return;}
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
    selectionConnection.disconnect();running=false;changing=false;restorePending=false;targetRoleplay=false;pendingClassic=-1;
    leaveAfterRebuild=false;
    previous.clear();AurexaRP::setCreatorPaused(false);
    if(auto* menu=quickMenu.get())menu->setVisible(false);
    contextObject.setNull();inspectorRect=LLRect();
    disposeWorkspace();
}

bool RPCreatorMode::keyDown(KEY key,MASK mask,bool repeated)
{
    // An unmodified typing key never consults creator settings or allocates.
    if(mask==MASK_NONE)return false;
    if(LLModalDialog::activeCount()||gFocusMgr.getMouseCapture())return false;
    const KEY shortcut=static_cast<KEY>(llclamp(gSavedSettings.getS32("AeloCreatorModeKey"),S32('A'),S32('Z')));
    const MASK modifiers=static_cast<MASK>(gSavedSettings.getU32("AeloCreatorModeModifiers"));
    if(key==shortcut&&mask==modifiers){if(!repeated)toggle();return true;}
    if(!running)return false;
    if(key=='K'&&mask==(MASK_CONTROL|MASK_ALT)){if(!repeated)action("find");return true;}
    if(key=='T'&&mask==(MASK_CONTROL|MASK_ALT)){if(!repeated)action("texture");return true;}
    return false;
}

void RPCreatorMode::action(const std::string& id)
{
    if(!running||!available())return;
    if(id=="classic"){classic();return;}
    if(id=="creator_inspector"){classic(false);return;}
    if(id=="find")
    {
        if(auto* ui=workspace())
        {ui->getChild<LLPanel>("command_panel")->setVisible(true);ui->refreshCommands();ui->getChild<LLLineEditor>("command_query")->setFocus(true);}
        return;
    }
    if(id=="notes"){if(auto* ui=workspace())ui->getChild<LLPanel>("notes_panel")->setVisible(true);return;}
    if(id.starts_with("preset:")){if(auto* ui=workspace())ui->setPreset(id.substr(7));return;}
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
    if(id=="upload"){native("File.UploadImage",LLSD(),"File.EnableUpload");return;}
    if(id=="mesh"){LLFloaterReg::showInstance("aurexa_creator",LLSD("mesh"));return;}
    if(id=="rig"){LLFloaterReg::showInstance("aurexa_creator",LLSD("rig_preview"));return;}
    if(id=="packaging"){LLFloaterReg::showInstance("aurexa_creator",LLSD("packaging"));return;}
    if(id=="photo"){LLFloaterReg::showInstance("aelo_photo_studio");return;}
    if(id=="surface"){LLFloaterReg::showInstance("aelo_surface_placement");return;}
    if(auto* build=editor())build->creatorAction(id);
}

bool RPCreatorMode::showContext(const LLPickInfo& pick)
{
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
                if(auto* build=editor())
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
    add("Edit inspector","select");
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
