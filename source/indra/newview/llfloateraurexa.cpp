/** Aelo Inventory workspace. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llfloateraurexa.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llfloateraurexarpinventory.h"
#include "llrptopbar.h"
#include "llsidepanelinventory.h"
#include "llpanelmaininventory.h"
#include "llinventorypanel.h"
#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llinventoryfunctions.h"
#include "llinventoryfilter.h"
#include "llinventorybridge.h"
#include <iterator>
#include "llappearancemgr.h"
#include "llfolderview.h"
#include "llfolderviewmodelinventory.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llfiltereditor.h"
#include "llfloaterreg.h"
#include "lllineeditor.h"
#include "llrender2dutils.h"
#include "lltextbox.h"
#include "lltabcontainer.h"
#include "llframetimer.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"

// The redesign's Inventory: one header row (title, search, New, close), places
// to look on the left instead of a folder tree, filter chips, the item list,
// and actions for what is selected along the bottom.
namespace
{
struct Place { const char* name; const char* title; };
constexpr Place views[] = {{"view_all", "All items"}, {"view_recent", "Recent"}, {"view_wearing", "Wearing"},
    {"view_favorites", "Favorites"}, {"view_received", "Received"}};
constexpr Place folders[] = {{"folder_clothing", "Clothing"}, {"folder_bodyparts", "Body parts"},
    {"folder_objects", "Objects"}, {"folder_landmarks", "Landmarks"}, {"folder_animations", "Animations"},
    {"folder_outfits", "Outfits"}};
constexpr Place chips[] = {{"chip_all", "Everything"}, {"chip_clothing", "Clothing"}, {"chip_objects", "Objects"},
    {"chip_textures", "Textures"}, {"chip_scripts", "Scripts"}};
constexpr S32 headerHeight = 52, sidebarWidth = 222, footerHeight = 56;

U64 chipTypes(S32 chip)
{
    const auto bit = [](LLInventoryType::EType type) { return 1ULL << U64(type); };
    switch (chip)
    {
        case 1: return bit(LLInventoryType::IT_WEARABLE);
        case 2: return bit(LLInventoryType::IT_OBJECT) | bit(LLInventoryType::IT_ATTACHMENT);
        case 3: return bit(LLInventoryType::IT_TEXTURE) | bit(LLInventoryType::IT_SNAPSHOT);
        case 4: return bit(LLInventoryType::IT_LSL);
        default: return 0xffffffffffffffffULL;
    }
}

std::string withCommas(S32 value)
{
    std::string digits = std::to_string(llmax(0, value)), out;
    for (size_t i = 0; i < digits.size(); ++i)
    {
        if (i && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return out;
}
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
    const auto clear = [](LLButton* button) { button->setLabel(LLStringUtil::null); };
    for (const auto& place : views) clear(getChild<LLButton>(place.name));
    for (const auto& place : folders) clear(getChild<LLButton>(place.name));
    for (const auto& place : chips) clear(getChild<LLButton>(place.name));
    for (const auto* name : {"chip_sort", "inv_new", "inv_sort", "act_details", "act_second", "act_primary"}) clear(getChild<LLButton>(name));
    getChild<LLButton>("inv_sort")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aelo_inventory_sort"); });

    getChild<LLButton>("view_all")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        mPendingInbox=false;mPendingOpen=LLSD();mView="view_all";
        auto* main = mInventory->getMainInventoryPanel();
        if (main->isSingleFolderMode()) main->toggleViewMode();
        main->selectAllItemsPanel();
        main->resetFilters();
        main->getChild<LLFilterEditor>("inventory search editor")->setText(std::string());
        getChild<LLLineEditor>("inv_search")->setText(std::string());
        mChip = 0;
    });
    const std::pair<const char*, const char*> tabs[] = {{"view_recent", "Recent Items"}, {"view_wearing", "Worn Items"},
        {"view_favorites", "Favorites"}};
    for (const auto& [name, tab] : tabs)
        getChild<LLButton>(name)->setClickedCallback([this, name = std::string(name), tab = std::string(tab)](LLUICtrl*, const LLSD&)
        {
            mPendingInbox=false;mView=name;
            auto* main = mInventory->getMainInventoryPanel();
            if (main->isSingleFolderMode()) main->toggleViewMode();
            main->getChild<LLTabContainer>("inventory filter tabs")->selectTabByName(tab);
        });
    getChild<LLButton>("view_received")->setClickedCallback([this](LLUICtrl*,const LLSD&)
    {
        mPendingOpen=LLSD();mPendingInbox=true;mNextReady=0.;mView="view_received";mInventory->openInbox();
    });
    const std::pair<const char*, LLFolderType::EType> locations[] = {
        {"folder_clothing", LLFolderType::FT_CLOTHING}, {"folder_bodyparts", LLFolderType::FT_BODYPART},
        {"folder_objects", LLFolderType::FT_OBJECT}, {"folder_landmarks", LLFolderType::FT_LANDMARK},
        {"folder_animations", LLFolderType::FT_ANIMATION}, {"folder_outfits", LLFolderType::FT_MY_OUTFITS}};
    for (const auto& location : locations)
        getChild<LLButton>(location.first)->setClickedCallback([this, name = std::string(location.first), type=location.second](LLUICtrl*, const LLSD&) {
            mView = name;
            showFolder(gInventory.findCategoryUUIDForType(type));
        });
    for (S32 i = 0; i < S32(std::size(chips)); ++i)
        getChild<LLButton>(chips[i].name)->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            mChip = i;
            if (auto* panel = mInventory->getActivePanel()) panel->setFilterTypes(chipTypes(i));
        });
    getChild<LLButton>("chip_sort")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        auto* panel = mInventory->getActivePanel();
        if (!panel) return;
        panel->setSortOrder(panel->getSortOrder() ^ LLInventoryFilter::SO_DATE);
    });
    getChild<LLLineEditor>("inv_search")->setKeystrokeCallback([](LLLineEditor* editor, void* data)
    {
        auto* self = static_cast<LLFloaterAurexa*>(data);
        auto* main = self->mInventory ? self->mInventory->getMainInventoryPanel() : nullptr;
        if (!main) return;
        const std::string text = editor->getText();
        if (main->isSingleFolderMode() && !text.empty()) main->toggleViewMode();
        main->getChild<LLFilterEditor>("inventory search editor")->setText(text);
        main->onFilterEdit(text);
    }, this);
    getChild<LLButton>("inv_new")->setClickedCallback([this](LLUICtrl* control, const LLSD&)
    {
        if (auto* main = mInventory->getMainInventoryPanel()) main->showAddMenu(control);
    });
    getChild<LLButton>("act_details")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mSelectedItem.notNull()) LLFloaterReg::showInstance("item_properties", LLSD().with("id", mSelectedItem));
    });
    getChild<LLButton>("act_second")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mSelectedItem.notNull() && get_is_item_worn(mSelectedItem))
            LLAppearanceMgr::instance().removeItemFromAvatar(mSelectedItem);
    });
    getChild<LLButton>("act_primary")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mSelectedItem.isNull()) return;
        if (mSelectedWearable) LLAppearanceMgr::instance().wearItemOnAvatar(mSelectedItem, true, false);
        else LLInvFVBridgeAction::doAction(mSelectedItem, &gInventory);
    });
    // Native rows are built incrementally on idle and updated by the existing
    // inventory observer. No second all-items index, card pool or metadata scan.
    return true;
}

void LLFloaterAurexa::reshape(S32 width, S32 height, bool called_from_parent)
{
    LLFloaterSidePanelContainer::reshape(width, height, called_from_parent);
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
        getChild<LLLineEditor>("inv_search")->setText(key["search"].asString());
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

// Places every control for the current size; the inner inventory panel loses
// its own search row and tabs, which the header, sidebar and chips replace.
void LLFloaterAurexa::layoutRedesign()
{
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    const auto place = [this](const char* name, const LLRect& rect)
    {
        auto* view = getChildView(name);
        if (view->getRect() != rect) view->setShape(rect);
    };
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(width - 44, height - 10, width - 12, height - 42);
        if (close->getRect() != box) close->setShape(box);
    }
    const S32 searchWidth = llclamp(width - sidebarWidth - 280, 220, 520);
    const S32 searchLeft = llmax(120, (width - searchWidth) / 2);
    place("inv_search", LLRect(searchLeft, height - 9, searchLeft + searchWidth, height - 43));
    place("inv_new", LLRect(width - 44 - 12 - 64, height - 10, width - 44 - 12, height - 42));
    place("inv_sort", LLRect(width - 44 - 12 - 64 - 8 - 72, height - 10, width - 44 - 12 - 64 - 8, height - 42));
    place("open_wardrobe_vault", LLRect(width - 44 - 12 - 64 - 8 - 200, height - 10, width - 44 - 12 - 64 - 8, height - 42));
    S32 y = height - headerHeight - 12;
    for (const auto& item : views)
    {
        place(item.name, LLRect(12, y, sidebarWidth - 12, y - 34));
        y -= 36;
    }
    y -= 30; // "FOLDERS" heading
    mFoldersHeadingY = y + 14;
    for (const auto& item : folders)
    {
        place(item.name, LLRect(12, y, sidebarWidth - 12, y - 34));
        y -= 36;
    }
    place("load_status", LLRect(24, llmin(y - 8, 120), sidebarWidth - 16, 16));
    S32 x = sidebarWidth + 16;
    const S32 chipTop = height - headerHeight - 12;
    for (const auto& chip : chips)
    {
        const S32 w = AeloRPDraw::textWidth(chip.title, false) + 26;
        place(chip.name, LLRect(x, chipTop, x + w, chipTop - 28));
        x += w + 8;
    }
    const S32 sortWidth = AeloRPDraw::textWidth("Sort: Name", false) + 26;
    place("chip_sort", LLRect(width - 16 - sortWidth, chipTop, width - 16, chipTop - 28));
    // The list sits under a NAME / TYPE / ITEMS heading row.
    place("main_panel", LLRect(sidebarWidth + 8, chipTop - 68, width - 8, footerHeight + 4));
    mListHeadingY = chipTop - 54;
    // Actions for the selection, right aligned in the footer.
    S32 right = width - 16;
    for (const auto* name : {"act_primary", "act_second", "act_details"})
    {
        const S32 w = name == std::string("act_details") ? 84 : 96;
        place(name, LLRect(right - w, footerHeight - 12, right, footerHeight - 44));
        right -= w + 8;
    }

    if (!mInventory) return;
    auto* main = mInventory->getMainInventoryPanel();
    if (!main) return;
    for (const auto* name : {"top_stack", "ItemcountText"})
        if (auto* view = main->findChildView(name, true)) view->setVisible(false);
    if (auto* tabs = main->findChild<LLTabContainer>("inventory filter tabs")) tabs->setTabsHidden(true);
    // Rows drawn as the redesign's list: rounded rows, Worn tag, Type and Items.
    if (auto* panel = mInventory->getActivePanel(); panel && panel->getRootFolder())
        LLFolderViewItem::setAeloColumns(panel->getRootFolder(), true);
    const S32 innerHeight = main->getRect().getHeight();
    for (const auto* name : {"default_inventory_panel", "combination_view_inventory"})
        if (auto* view = main->findChildView(name, false))
        {
            const LLRect full(view->getRect().mLeft, innerHeight, view->getRect().mRight, 0);
            if (view->getRect() != full) view->setShape(full);
        }

    // What is selected, for the footer.
    mSelectedItem.setNull();
    mSelectedCount = 0;
    mSelectedWearable = false;
    mSelectedName.clear();
    if (auto* panel = mInventory->getActivePanel(); panel && panel->getRootFolder())
    {
        const auto& selection = panel->getRootFolder()->getSelectionList();
        mSelectedCount = S32(selection.size());
        if (selection.size() == 1)
            if (auto* model = dynamic_cast<LLFolderViewModelItemInventory*>((*selection.begin())->getViewModelItem()))
            {
                mSelectedItem = model->getUUID();
                mSelectedName = model->getDisplayName();
                if (const auto* item = gInventory.getItem(mSelectedItem))
                {
                    const auto type = item->getType();
                    mSelectedWearable = type == LLAssetType::AT_CLOTHING || type == LLAssetType::AT_BODYPART ||
                        type == LLAssetType::AT_OBJECT;
                }
                else mSelectedItem.setNull(); // a folder: no item actions
            }
    }
    const bool item = mSelectedItem.notNull();
    const bool worn = item && get_is_item_worn(mSelectedItem);
    getChildView("act_details")->setVisible(item);
    getChildView("act_second")->setVisible(item && worn);
    getChildView("act_primary")->setVisible(item && !(worn && mSelectedWearable));
}

void LLFloaterAurexa::paintRedesign()
{
    const auto c = AeloRPDraw::colors();
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    AeloRPDraw::text("Inventory", 20, height - 26, c.text, true, 140, 0, false);
    gl_rect_2d(0, height - headerHeight, width, height - headerHeight - 1, c.text % .08f);
    gl_rect_2d(sidebarWidth, height - headerHeight, sidebarWidth + 1, 0, c.text % .08f);
    gl_rect_2d(sidebarWidth, footerHeight, width, footerHeight - 1, c.text % .08f);

    // Search field adornments.
    auto* search = getChild<LLLineEditor>("inv_search");
    const auto field = search->getRect();
    AeloRPDraw::icon("search", LLRect(field.mLeft + 10, field.getCenterY() + 8, field.mLeft + 26, field.getCenterY() - 8), c.muted);
    if (search->getText().empty() && !search->hasFocus())
        AeloRPDraw::text("Search " + withCommas(gInventory.getItemCount()) + " items", field.mLeft + 34, field.getCenterY(),
            c.muted, false, field.getWidth() - 44, 0, false);
    AeloRPDraw::outlined(this, getChild<LLButton>("inv_new"), "New");
    AeloRPDraw::outlined(this, getChild<LLButton>("inv_sort"), "Sort");

    // Places to look.
    const auto inbox = gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX);
    S32 received = 0;
    if (inbox.notNull())
    {
        LLInventoryModel::cat_array_t* cats = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        gInventory.getDirectDescendentsOf(inbox, cats, items);
        received = (cats ? S32(cats->size()) : 0) + (items ? S32(items->size()) : 0);
    }
    const auto sideButton = [&](const Place& place)
    {
        auto* button = getChild<LLButton>(place.name);
        const bool on = mView == place.name;
        AeloRPDraw::wash(this, button, on, 8.f);
        const auto& box = button->getRect();
        AeloRPDraw::text(place.title, box.mLeft + 10, box.getCenterY(), on ? c.text : c.muted, on, box.getWidth() - 60, 0, false);
        if (place.name == std::string("view_received") && received > 0)
        {
            const std::string count = withCommas(received);
            const S32 w = AeloRPDraw::textWidth(count, false) + 14;
            const LLRect badge(box.mRight - 8 - w, box.getCenterY() + 9, box.mRight - 8, box.getCenterY() - 9);
            AurexaProfileDraw::rounded(badge, 9.f, c.accent, c.accent);
            AeloRPDraw::text(count, badge.getCenterX(), badge.getCenterY(), LLColor4::white, false, w, 1);
        }
    };
    for (const auto& place : views) sideButton(place);
    AeloRPDraw::text("FOLDERS", 22, mFoldersHeadingY, c.muted, true, 160);
    for (const auto& place : folders) sideButton(place);

    // Filter chips.
    const auto chip = [&](LLButton* button, const std::string& label, bool on)
    {
        const auto& box = button->getRect();
        const bool hover = AeloRPDraw::hovered(this, button);
        const LLColor4 rim = c.text % .14f;
        AurexaProfileDraw::rounded(box, 14.f, rim, rim);
        LLRect face(box);
        face.stretch(-1);
        const LLColor4 fill = AurexaProfileDraw::mix(c.surface, c.text, on ? .10f : hover ? .05f : 0.f);
        AurexaProfileDraw::rounded(face, 13.f, fill, fill);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), on ? c.text : c.muted, false, box.getWidth() - 8, 1);
    };
    for (S32 i = 0; i < S32(std::size(chips)); ++i) chip(getChild<LLButton>(chips[i].name), chips[i].title, mChip == i);
    const auto* panel = mInventory ? mInventory->getActivePanel() : nullptr;
    const bool byDate = panel && (panel->getSortOrder() & LLInventoryFilter::SO_DATE);
    chip(getChild<LLButton>("chip_sort"), byDate ? "Sort: Date" : "Sort: Name", false);

    // Column headings over the list, lined up with the rows' columns.
    {
        const auto list = getChild<LLView>("main_panel")->getRect();
        const S32 typeLeft = list.mRight - 4 - 16 - 200; // row edge, scrollbar, Type column
        AeloRPDraw::text("NAME", list.mLeft + 28, mListHeadingY, c.muted, true, 120);
        if (typeLeft > list.mLeft + 200)
        {
            AeloRPDraw::text("TYPE", typeLeft, mListHeadingY, c.muted, true, 100);
            AeloRPDraw::text("ITEMS", list.mRight - 4 - 16 - 12, mListHeadingY, c.muted, true, 60, 2);
        }
    }

    // Footer: what is selected and what you can do with it.
    std::string summary = mSelectedCount == 0 ? std::string("Select something to wear, open or see its details.") :
        mSelectedCount == 1 ? "1 item selected \xC2\xB7 " + mSelectedName :
        std::to_string(mSelectedCount) + " items selected \xC2\xB7 right-click for more";
    const auto& details = getChild<LLButton>("act_details")->getRect();
    const S32 summaryRight = mSelectedItem.notNull() ? details.mLeft - 12 : width - 16;
    AeloRPDraw::text(summary, sidebarWidth + 16, footerHeight / 2, c.muted, false, summaryRight - sidebarWidth - 16);
    AeloRPDraw::outlined(this, getChild<LLButton>("act_details"), "Details");
    AeloRPDraw::outlined(this, getChild<LLButton>("act_second"), "Take off");
    AeloRPDraw::primary(this, getChild<LLButton>("act_primary"), mSelectedWearable ? "Wear" : "Open");
}

void LLFloaterAurexa::draw(){
 auto* vault = getChild<LLButton>("open_wardrobe_vault");
 const bool show_vault_switch = !RPTopBar::enabled() && LLFloaterAurexaRPInventory::available();
 if (vault->getVisible() != show_vault_switch) vault->setVisible(show_vault_switch);
 const F64 now=LLFrameTimer::getTotalSeconds();
 if(mInventory && now>=mNextReady && (mAwaitingInventory||mPendingInbox)){
  mNextReady=now+.5;
  if(gInventory.isInventoryUsable()){
   if(mAwaitingInventory){mInventory->initInventoryViews();mAwaitingInventory=false;applyOpenRequest();}
   if(mPendingInbox){const auto inbox=gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX);if(inbox.notNull()){
    LLInventoryModelBackgroundFetch::instance().start(inbox);mInventory->openInbox();mPendingInbox=false;
   }}
  }
  getChild<LLTextBox>("load_status")->setText(mAwaitingInventory?std::string("Loading inventory… Your folders will appear automatically."):mPendingInbox?std::string("Waiting for Marketplace deliveries…"):std::string());
 }
 // Minimized, only the title bar shows: the custom layout and painting would
 // otherwise bring back the footer buttons at their full-size places.
 if(isMinimized()){LLFloaterSidePanelContainer::draw();return;}
 layoutRedesign();
 LLFloaterSidePanelContainer::draw();
 paintRedesign();
}
