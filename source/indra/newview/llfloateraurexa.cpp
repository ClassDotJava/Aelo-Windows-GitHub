/** Aelo Inventory workspace. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llfloateraurexa.h"
#include "llfloateraurexarpinventory.h"
#include "llrptopbar.h"
#include "llsidepanelinventory.h"
#include "llpanelmaininventory.h"
#include "llinventorypanel.h"
#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llfolderview.h"
#include "llfolderviewmodelinventory.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "llfiltereditor.h"
#include "llfloaterreg.h"
#include "lltextbox.h"
#include "lltabcontainer.h"
#include "llframetimer.h"
#include "llviewercontrol.h"

namespace
{
const std::pair<const char*, const char*> QUICK_LOCATIONS[] = {
    {"all_folders", "All folders"}, {"clothing", "Clothing"}, {"objects", "Objects"},
    {"textures", "Textures"}, {"animations", "Animations"}, {"landmarks", "Places"},
    {"trash", "Trash"}, {"received", "Received items"}, {"outfits", "Outfits & wearing"},
    {"guide", "How to use inventory"}
};
}

LLFloaterAurexa::LLFloaterAurexa(const LLSD& key) : LLFloaterSidePanelContainer(key) {}
bool LLFloaterAurexa::postBuild()
{
    if (!LLFloaterSidePanelContainer::postBuild()) return false;
    mInventory = findChild<LLSidepanelInventory>("main_panel");
    if (!mInventory) return false;
    auto* vault = getChild<LLButton>("open_wardrobe_vault");
    vault->setVisible(!RPTopBar::enabled() && LLFloaterAurexaRPInventory::available());
    vault->setClickedCallback([this](LLUICtrl*,const LLSD&)
    {
        LLFloaterAurexaRPInventory::showFromClassic(*this);
    });
    getChild<LLButton>("all_folders")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        mPendingInbox=false;mPendingOpen=LLSD();
        auto* main = mInventory->getMainInventoryPanel();
        if (main->isSingleFolderMode()) main->toggleViewMode();
        main->selectAllItemsPanel();
        main->resetFilters();
        main->getChild<LLFilterEditor>("inventory search editor")->setText(std::string());
    });
    const std::pair<const char*, LLFolderType::EType> locations[] = {
        {"clothing", LLFolderType::FT_CLOTHING}, {"objects", LLFolderType::FT_OBJECT},
        {"textures", LLFolderType::FT_TEXTURE}, {"animations", LLFolderType::FT_ANIMATION},
        {"landmarks", LLFolderType::FT_LANDMARK}, {"trash", LLFolderType::FT_TRASH}};
    for (const auto& location : locations)
        getChild<LLButton>(location.first)->setClickedCallback([this, type=location.second](LLUICtrl*, const LLSD&) {
            showFolder(gInventory.findCategoryUUIDForType(type));
        });
    getChild<LLButton>("outfits")->setClickedCallback([](LLUICtrl*,const LLSD&) { LLFloaterReg::showInstance("appearance"); });
    getChild<LLButton>("received")->setClickedCallback([this](LLUICtrl*,const LLSD&){mPendingOpen=LLSD();mPendingInbox=true;mNextReady=0.;mInventory->openInbox();});
    getChild<LLButton>("guide")->setClickedCallback([this](LLUICtrl*,const LLSD&) {
        if (mIsCompact) mShowCompactGuide = !mShowCompactGuide;
        else mShowGuide = !mShowGuide;
        if (mCompactLayouts) layoutInventory();
        else getChild<LLTextBox>("instructions")->setVisible(mShowGuide);
    });
    auto* quick = getChild<LLComboBox>("quick_locations");
    for (const auto& [name, label] : QUICK_LOCATIONS) quick->add(label, LLSD(name));
    quick->setCommitCallback([this, quick](LLUICtrl*, const LLSD& value)
    {
        const std::string action = value.asString();
        quick->setCurrentByIndex(0);
        if (!action.empty()) getChild<LLButton>(action)->onCommit();
    });
    mCompactLayouts = gSavedSettings.getBOOL("AurexaCompactWindows");
    if (mCompactLayouts)
    {
        setResizeLimits(460, 420);
        reshape(960, 660);
    }
    // Native rows are built incrementally on idle and updated by the existing
    // inventory observer. No second all-items index, card pool or metadata scan.
    return true;
}

void LLFloaterAurexa::reshape(S32 width, S32 height, bool called_from_parent)
{
    LLFloaterSidePanelContainer::reshape(width, height, called_from_parent);
    if (mCompactLayouts) layoutInventory();
}

void LLFloaterAurexa::layoutInventory()
{
    const S32 width = getRect().getWidth();
    const S32 height = getRect().getHeight();
    const bool compact = width < 820 || height < 645;
    mIsCompact = compact;
    const bool show_guide = compact ? mShowCompactGuide : mShowGuide;
    const S32 header = llmax(35, getHeaderHeight() + 5);
    auto place = [this, height](const char* name, S32 x, S32 y, S32 w, S32 h)
    {
        LLRect rect;
        rect.setLeftTopAndSize(x, height - y, llmax(1, w), llmax(1, h));
        getChild<LLView>(name)->setShape(rect);
    };
    for (const auto* name : {"heading", "subtitle", "sidebar_surface", "browse_label", "load_status"})
        getChild<LLView>(name)->setVisible(!compact);
    for (const auto& location : QUICK_LOCATIONS)
        getChild<LLButton>(location.first)->setVisible(!compact);
    getChild<LLComboBox>("quick_locations")->setVisible(compact);
    getChild<LLTextBox>("instructions")->setVisible(show_guide);

    const S32 inset = compact ? 12 : 24;
    const S32 body_left = compact ? inset : 220;
    const S32 body_top = compact ? header + 40 : 122;
    const S32 footer = show_guide ? (compact ? 64 : 58) : 12;
    place("main_panel", body_left, body_top, width - body_left - inset, height - body_top - footer);
    place("instructions", inset, height - footer + 4, width - 2 * inset, footer - 10);
    place("open_wardrobe_vault", width - inset - 210, compact ? header : 44, 210, 30);
    const bool show_vault_switch = !RPTopBar::enabled() && LLFloaterAurexaRPInventory::available();
    place("quick_locations", inset, header, width - 2 * inset - (show_vault_switch ? 220 : 0), 30);
    if (!compact)
    {
        place("heading", 24, 44, width - 280, 30);
        place("sidebar_surface", 20, body_top, 184, height - body_top - footer);
        place("load_status", 32, 548, 160, llmin(92, height - footer - 554));
    }
}
void LLFloaterAurexa::showFolder(const LLUUID& id)
{
    if (!mInventory || id.isNull()) return;
    mPendingInbox=false;
    if(!gInventory.isInventoryUsable()){mPendingOpen["folder"]=id;mAwaitingInventory=true;mNextReady=0.;return;}
    if(!gInventory.getCategory(id))return;
    auto* main = mInventory->getMainInventoryPanel();
    if (!main) return;
    main->initSingleFolderRoot(id);
    main->selectAllItemsPanel();
    main->resetFilters();
    main->getChild<LLFilterEditor>("inventory search editor")->setText(std::string());
    if (!main->isSingleFolderMode()) main->toggleViewMode();
    main->setViewMode(LLPanelMainInventory::MODE_LIST);
    main->setSingleFolderViewRoot(id);
}
void LLFloaterAurexa::onOpen(const LLSD& key)
{
    LLFloaterSidePanelContainer::onOpen(key);
    getChild<LLButton>("open_wardrobe_vault")->setVisible(!RPTopBar::enabled() && LLFloaterAurexaRPInventory::available());
    if (mInventory) mInventory->onOpen(key);
    if (gFloaterView) gFloaterView->adjustToFitScreen(this, false);
    mAwaitingInventory=true;mNextReady=0.;
    mPendingOpen=key;
    if(gInventory.isInventoryUsable())applyOpenRequest();
}
void LLFloaterAurexa::applyOpenRequest(){
    const LLSD key=mPendingOpen;mPendingOpen=LLSD();
    if(key.has("folder"))showFolder(key["folder"].asUUID());
    if(key.has("search")&&mInventory){
        auto* main=mInventory->getMainInventoryPanel();if(!main)return;
        if(main->isSingleFolderMode())main->toggleViewMode();main->selectAllItemsPanel();
        main->getChild<LLFilterEditor>("inventory search editor")->setText(key["search"].asString());main->onFilterEdit(key["search"].asString());
    }
}

std::vector<LLUUID> LLFloaterAurexa::creatorSelection() const
{
    std::vector<LLUUID> result;
    auto* panel = mInventory ? mInventory->getActivePanel() : nullptr;
    if (panel && panel->getRootFolder())
        for (auto* item : panel->getRootFolder()->getSelectionList())
            if (auto* model = dynamic_cast<LLFolderViewModelItemInventory*>(item->getViewModelItem()))
                result.push_back(model->getUUID());
    return result;
}

void LLFloaterAurexa::draw(){
 auto* vault = getChild<LLButton>("open_wardrobe_vault");
 const bool show_vault_switch = !RPTopBar::enabled() && LLFloaterAurexaRPInventory::available();
 if (vault->getVisible() != show_vault_switch)
 {
     vault->setVisible(show_vault_switch);
     if (mCompactLayouts) layoutInventory();
 }
 const F64 now=LLFrameTimer::getTotalSeconds();
 if(mInventory && now>=mNextReady && (mAwaitingInventory||mPendingInbox)){
  mNextReady=now+.5;
  if(gInventory.isInventoryUsable()){
   if(mAwaitingInventory){mInventory->initInventoryViews();mAwaitingInventory=false;applyOpenRequest();}
   if(mPendingInbox){const auto inbox=gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX);if(inbox.notNull()){
    LLInventoryModelBackgroundFetch::instance().start(inbox);mInventory->openInbox();mPendingInbox=false;
   }}
  }
  getChild<LLTextBox>("load_status")->setText(mAwaitingInventory?std::string("Loading inventory… Your folders will appear automatically."):mPendingInbox?std::string("Waiting for Marketplace deliveries…"):std::string("Ready. Right-click an item for Add, Wear, Detach and more."));
 }
 LLFloaterSidePanelContainer::draw();
}
