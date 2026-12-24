/** Aelo Inventory workspace. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llfloateraurexa.h"
#include "llaeloinventoryframe.h"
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
#include <optional>
#include "llappearancemgr.h"
#include "llfolderview.h"
#include "llfolderviewmodelinventory.h"
#include "llaurexaprofiledraw.h"
#include "llaurexaglass.h"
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

// Inventory draws its own labels after the native buttons. Painted key stock
// can be much lighter than the window it sits on (or darker in Deep Current).
struct InventoryControlMaterial
{
    LLColor4 face, ink;
};

std::optional<InventoryControlMaterial> inventoryControlMaterial(const std::string& id)
{
    using AeloAppearance::rgb;
    if (const auto* profile = AeloReference::find(id))
        return InventoryControlMaterial{rgb(profile->keyFace), rgb(profile->keyInk)};
    if (id == "pixel_blush")
        return InventoryControlMaterial{rgb(AeloPixelBlush::cream), rgb(AeloPixelBlush::ink)};
    if (id == "contact_sheet")
        return InventoryControlMaterial{rgb(0xF2E8D4), rgb(0x211D1A)};
    if (AeloCrafted::theme(id) != AeloCrafted::Theme::None)
        return InventoryControlMaterial{rgb(0xEFE3CF), rgb(AeloCrafted::keyInk)};
    return std::nullopt;
}

enum class InventoryLabel { Sidebar, Action, PrimaryAction };

void paintInventoryControl(const LLView* root, LLButton* button, const InventoryControlMaterial& material,
    const std::string& label, InventoryLabel kind, bool selected = false, S32 badgeWidth = 0)
{
    if (!button->getVisible()) return;
    const LLRect& box = button->getRect();
    const bool enabled = button->isInEnabledChain();
    const bool hover = enabled && AeloRPDraw::hovered(root, button);
    const bool pressed = hover && button->hasMouseCapture();
    const bool focus = enabled && button->hasFocus();
    if (kind == InventoryLabel::Sidebar && AeloInventoryFrame::exposureSheet())
    {
        const auto tint = pressed ? .105f : hover ? .075f : selected ? .04f : 0.f;
        const auto paper = AurexaProfileDraw::mix(material.face, AeloAppearance::rgb(0x354F91), tint);
        const auto ink = enabled || AeloAppearance::tokens.increaseContrast ? material.ink :
                         AurexaProfileDraw::mix(material.ink, material.face, .20f);
        LLRect well(box);
        well.stretch(-2);
        AurexaProfileDraw::rounded(well, 2.f, paper, paper);
        if (selected) AeloInventoryFrame::pencilBox(box, 1.f);
        else gl_line_2d(box.mLeft + 8, box.mBottom, box.mRight - 8, box.mBottom, ink % .19f);
        if (focus) gl_rect_2d(box, ink, false);
        AeloRPDraw::text(label, box.mLeft + 16, box.getCenterY(), ink, selected,
                         box.getWidth() - 27 - badgeWidth, 0, false);
        return;
    }
    using Surface = AeloNativePremium::Surface;
    const Surface role = pressed ? Surface::UtilityPressed : selected ? Surface::UtilitySelected :
        hover ? Surface::UtilityHover : Surface::Utility;
    AurexaGlass::nativeSurface(role, box, 1.f, hover ? 1.f : 0.f);

    const bool highContrast = AeloAppearance::tokens.increaseContrast;
    const F32 opacity = highContrast ? 1.f : .84f;
    const F32 tint = pressed ? .12f : selected ? .08f : hover ? .04f : 0.f;
    const LLColor4 face = AurexaProfileDraw::mix(material.face, material.ink, tint);
    const LLColor4 preferred = enabled ? material.ink : AurexaProfileDraw::mix(material.ink, face, .32f);
    // Bound the contrast even where source artwork beneath the wash is pure
    // black or white, including its brightest animated highlight.
    const auto& backdrop = AeloAppearance::luminance(material.ink) < AeloAppearance::luminance(face)
        ? LLColor4::black : LLColor4::white;
    const LLColor4 worstFace = AurexaProfileDraw::mix(backdrop, face, opacity);
    // Leave a little headroom for the final 8-bit framebuffer conversion.
    const LLColor4 ink = AeloAppearance::readable(preferred, worstFace, highContrast ? 7.1f : 4.6f);
    LLRect well(box);
    well.stretch(-5);
    const LLColor4 wash = face % opacity;
    AurexaProfileDraw::rounded(well, 3.f, wash, wash);
    if (focus) gl_rect_2d(well, ink, false);
    const bool leftAligned = kind == InventoryLabel::Sidebar;
    if (selected && leftAligned)
        gl_rect_2d(well.mLeft + 3, well.getCenterY() + 6, well.mLeft + 6, well.getCenterY() - 6, ink);
    const S32 x = leftAligned ? box.mLeft + 16 : box.getCenterX();
    const S32 labelWidth = leftAligned ? box.getWidth() - 27 - badgeWidth : box.getWidth() - 16;
    AeloRPDraw::text(label, x, box.getCenterY(), ink, selected || kind == InventoryLabel::PrimaryAction,
        labelWidth, leftAligned ? 0 : 1, !leftAligned);
}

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
    const LLRect body = AeloInventoryFrame::body(getLocalRect(), getHeaderHeight());
    const S32 width = body.getWidth(), height = body.getHeight();
    const auto place = [this, &body](const char* name, LLRect rect)
    {
        rect.translate(body.mLeft, body.mBottom);
        auto* view = getChildView(name);
        if (view->getRect() != rect) view->setShape(rect);
    };
    const bool themedFrame = AeloInventoryFrame::nativeTitle();
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && !themedFrame)
    {
        const LLRect box(width - 44, height - 10, width - 12, height - 42);
        if (close->getRect() != box) close->setShape(box);
    }
    // Minimize stands beside the close button, never under it.
    auto* minimize = themedFrame ? nullptr : findChild<LLButton>("llfloater_minimize_btn", false);
    const bool minimizes = minimize && minimize->getVisible();
    if (minimizes)
    {
        const LLRect box(width - 80, height - 10, width - 48, height - 42);
        if (minimize->getRect() != box) minimize->setShape(box);
    }
    const S32 toolsTop = height;
    S32 toolsRight = width - (themedFrame ? 12 : minimizes ? 92 : 56);
    const auto placeAction = [&](const char* name, S32 buttonWidth)
    {
        place(name, LLRect(toolsRight - buttonWidth, toolsTop - 10, toolsRight, toolsTop - 42));
        toolsRight -= buttonWidth + 8;
    };
    placeAction("inv_new", 64);
    placeAction("inv_sort", 72);
    if (getChildView("open_wardrobe_vault")->getVisible())
        placeAction("open_wardrobe_vault", 144);

    const S32 searchStart = themedFrame ? 12 : 20 + llmin(140, AeloRPDraw::textWidth(getTitle(), true, false)) + 12;
    const S32 searchEnd = toolsRight - 4;
    const S32 searchWidth = llmin(llclamp(width - sidebarWidth - 280, 220, 520), searchEnd - searchStart);
    const S32 searchLeft = llclamp((width - searchWidth) / 2, searchStart, searchEnd - searchWidth);
    place("inv_search", LLRect(searchLeft, toolsTop - 9, searchLeft + searchWidth, toolsTop - 43));
    S32 y = height - headerHeight - 12;
    // Keep every destination and two lines of status inside the illustrated
    // body, including when a tall title rail is active at minimum window height.
    constexpr S32 headingGap = 30;
    constexpr S32 statusSpace = 44;
    constexpr S32 sideRows = S32(std::size(views) + std::size(folders));
    const S32 rowPitch = llclamp((y - headingGap - statusSpace) / sideRows, 25, 36);
    const auto placeSideRow = [&](const Place& item)
    {
        place(item.name, LLRect(12, y, sidebarWidth - 12, y - rowPitch + 2));
        y -= rowPitch;
    };
    for (const auto& item : views)
        placeSideRow(item);
    y -= headingGap;
    mFoldersHeadingY = body.mBottom + y + 14;
    for (const auto& item : folders)
        placeSideRow(item);
    place("load_status", LLRect(24, llmin(y - 6, 120), sidebarWidth - 16, 8));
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
    mListHeadingY = body.mBottom + chipTop - 54;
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
    const auto material = inventoryControlMaterial(AurexaGlass::premiumStyle());
    const auto action = [&](const char* name, const std::string& label, bool primary = false)
    {
        auto* button = getChild<LLButton>(name);
        if (material)
            paintInventoryControl(this, button, *material, label, primary ? InventoryLabel::PrimaryAction : InventoryLabel::Action);
        else if (primary)
            AeloRPDraw::primary(this, button, label);
        else
            AeloRPDraw::outlined(this, button, label);
    };
    const LLRect body = AeloInventoryFrame::body(getLocalRect(), getHeaderHeight());
    const S32 divider = body.mLeft + sidebarWidth;
    const S32 toolsBottom = body.mTop - headerHeight, footerTop = body.mBottom + footerHeight;
    if (!AeloInventoryFrame::nativeTitle())
        AeloRPDraw::text(getTitle(), 20, body.mTop - 26, c.text, true, 140, 0, false);
    gl_rect_2d(body.mLeft, toolsBottom, body.mRight, toolsBottom - 1, c.text % .08f);
    gl_rect_2d(divider, toolsBottom, divider + 1, body.mBottom, c.text % .08f);
    gl_rect_2d(divider, footerTop, body.mRight, footerTop - 1, c.text % .08f);

    // Search field adornments.
    auto* search = getChild<LLLineEditor>("inv_search");
    const auto field = search->getRect();
    AeloRPDraw::icon("search", LLRect(field.mLeft + 10, field.getCenterY() + 8, field.mLeft + 26, field.getCenterY() - 8), c.muted);
    if (search->getText().empty() && !search->hasFocus())
        AeloRPDraw::text("Search " + withCommas(gInventory.getItemCount()) + " items", field.mLeft + 34, field.getCenterY(),
            c.muted, false, field.getWidth() - 44, 0, false);
    action("inv_new", "New");
    action("inv_sort", "Sort");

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
        const auto& box = button->getRect();
        const bool hasCount = received > 0 && std::string_view(place.name) == "view_received";
        const std::string count = hasCount ? withCommas(received) : std::string();
        const S32 w = hasCount ? AeloRPDraw::textWidth(count, false) + 14 : 0;
        if (material)
            paintInventoryControl(this, button, *material, place.title, InventoryLabel::Sidebar, on, w);
        else
        {
            AeloRPDraw::wash(this, button, on, 8.f);
            AeloRPDraw::text(place.title, box.mLeft + 10, box.getCenterY(), on ? c.text : c.muted, on, box.getWidth() - 60, 0, false);
        }
        if (hasCount)
        {
            const LLRect badge(box.mRight - 8 - w, box.getCenterY() + 9, box.mRight - 8, box.getCenterY() - 9);
            AeloRPDraw::rounded(badge, 9.f, c.accent, c.accent);
            const LLColor4 badgeInk = material ? AeloAppearance::readable(LLColor4::white, c.accent, 4.6f) : c.on;
            AeloRPDraw::text(count, badge.getCenterX(), badge.getCenterY(), badgeInk, false, w, 1);
        }
    };
    for (const auto& place : views) sideButton(place);
    AeloRPDraw::text("FOLDERS", body.mLeft + 22, mFoldersHeadingY, c.muted, true, 160);
    for (const auto& place : folders) sideButton(place);

    // Filter chips.
    const auto chip = [&](LLButton* button, const std::string& label, bool on)
    {
        const auto& box = button->getRect();
        const bool hover = AeloRPDraw::hovered(this, button);
        const LLColor4 rim = c.text % .14f;
        AeloRPDraw::rounded(box, 14.f, rim, rim);
        LLRect face(box);
        face.stretch(-1);
        const LLColor4 fill = AurexaProfileDraw::mix(c.surface, c.text, on ? .10f : hover ? .05f : 0.f);
        AeloRPDraw::rounded(face, 13.f, fill, fill);
        LLColor4 ink = on ? c.text : c.muted;
        if (material)
        {
            ink = AeloAppearance::readable(ink, fill, AeloAppearance::tokens.increaseContrast ? 7.1f : 4.6f);
            if (button->hasFocus()) gl_rect_2d(face, ink, false);
        }
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), ink, false, box.getWidth() - 8, 1);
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
    const S32 summaryRight = mSelectedItem.notNull() ? details.mLeft - 12 : body.mRight - 16;
    AeloRPDraw::text(summary, divider + 16, body.mBottom + footerHeight / 2, c.muted, false, summaryRight - divider - 16);
    action("act_details", "Details");
    action("act_second", "Take off");
    action("act_primary", mSelectedWearable ? "Wear" : "Open", true);
}

void LLFloaterAurexa::draw(){
 AeloInventoryFrame::syncTitle(getDragHandle(), getTitle(), isMinimized());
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
 LLFloaterSidePanelContainer::draw();
 paintRedesign();
}
