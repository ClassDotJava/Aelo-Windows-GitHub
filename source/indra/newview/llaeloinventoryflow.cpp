/** The inventory. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloinventoryflow.h"
#include "llaeloappearance.h"
#include "llaeloarrivals.h"
#include "llaelofloaterredirect.h"
#include "llaelohaloicons.h"
#include "llaeloinventoryfandraw.h"
#include "llaeloinventoryframe.h"
#include "llaeloinventoryorder.h"
#include "llaeloitemdraw.h"
#include "llaelomotion.h"
#include "llaelopaymath.h" // grouped()
#include "llaelophotovault.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llaurexaglass.h"
#include "llaurexaprofiledraw.h"
#include "llavatarnamecache.h"
#include "llcallingcard.h"
#include "llclipboard.h"
#include "llenvironment.h"
#include "llfloateraurexarp.h" // AeloRPDraw: theme colours and drawing
#include "llfloateravatarpicker.h"
#include "llfloaterimcontainer.h"
#include "llfloatermarketplacelistings.h" // LLMultiItemProperties
#include "llfloaterreg.h"
#include "llfloatersidepanelcontainer.h"
#include "llaurexainventoryactivate.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llgesturemgr.h"
#include "llfolderviewmodelinventory.h"
#include "llgiveinventory.h"
#include "llimview.h"
#include "llinventorybridge.h"
#include "llinventoryfunctions.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llinventorypanel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llmarketplacefunctions.h"
#include "llmenugl.h"
#include "llnotificationsutil.h"
#include "llpanelmaininventory.h"
#include "llpreview.h" // LLMultiPreview
#include "llrender2dutils.h"
#include "llrootview.h"
#include "llsidepanelinventory.h"
#include "lltooldraganddrop.h"
#include "lltooltip.h"
#include "lltrans.h"
#include "llui.h"
#include "lluictrlfactory.h"
#include "llviewerassettype.h"
#include "llviewerattachmenu.h"
#include "llviewercontrol.h"
#include "llviewerfoldertype.h"
#include "llviewerinventory.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include <algorithm>
#include <array>
#include <tuple>
#include "lldirpicker.h" // brings in the Windows headers, so it comes last

bool contains_nocopy_items(const LLUUID& id); // llinventoryfunctions.cpp

namespace
{
constexpr S32 rowHeight = 28, treeTall = 28, wideFrom = 700, indent = 16, pad = 12, maxFound = 5000;
constexpr S32 studioWideFrom = 560, cardsHeight = 380;
bool studioTheme() { return AurexaGlass::standard() && (AeloStandard::studio() || AeloStandard::desktop()); }

LLRect addressField(const LLRect& row)
{
    const S32 center = row.mTop - 25;
    return LLRect(row.mLeft, center + 16, row.mRight, center - 16);
}

// Use the smaller native font atlas for Finder captions, never scaled text.
// Hold the font for a single paint pass so DPI changes are picked up.
struct FinderCaptions
{
    const LLFontGL* font = nullptr;
    explicit FinderCaptions(bool finder)
    {
        if (finder && !AeloAppearance::tokens.increaseContrast)
            font = LLFontGL::getFont(LLFontDescriptor("SansSerif", "LSmall", LLFontGL::BOLD));
    }
    S32 width(const std::string& label) const
    {
        return font ? font->getWidth(label) : AeloRPDraw::textWidth(label, true);
    }
    void draw(const std::string& label, S32 x, S32 y, LLColor4 ink, S32 room, bool right = false) const
    {
        if (room <= 0 || label.empty()) return;
        if (!font) { AeloRPDraw::text(label, x, y, ink, true, room, right ? 2 : 0); return; }
        font->renderUTF8(label, 0, F32(x), F32(y), ink, right ? LLFontGL::RIGHT : LLFontGL::LEFT,
            LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, room, nullptr, true);
    }
};

// Use a luminous wash for Finder's current folder. Keep solid selection
// when extra contrast is requested and the short marker on Windows.
void desktopSelection(const LLRect& box, bool chosen, bool hot)
{
    if (!chosen && !hot) return;
    const auto& t = AeloStandard::look;
    const bool mac = AeloStandard::mac(t);
    if (mac && !AeloAppearance::tokens.increaseContrast)
    {
        const auto fill = AurexaProfileDraw::mix(t.surface, t.accent, chosen ? .24f : .055f);
        const F32 tint = !AeloStandard::macGlass(t) ? 1.f : chosen ? .70f : .32f;
        AeloRPDraw::rounded(box, 6.f, fill % tint, fill % tint);
        return;
    }
    const auto face = chosen ? (mac ? t.accent : t.soft) : t.hover;
    AeloRPDraw::rounded(box, mac ? 7.f : 4.f, face, face);
    if (chosen && !mac)
    {
        const S32 y = box.getCenterY(), half = llmin(10, box.getHeight() / 2 - 4);
        AeloRPDraw::rounded(LLRect(box.mLeft, y + half, box.mLeft + 3, y - half), 1.5f, t.accent, t.accent);
    }
}
constexpr const char* plusIcon = "path:12,5 12,19|5,12 19,12";
constexpr const char* dotsIcon = "path:c5.5,12,1.2|c12,12,1.2|c18.5,12,1.2";
constexpr const char* crossIcon = "path:6,6 18,18|18,6 6,18";
constexpr const char* trashIcon = "path:5,7 19,7|9.5,7 10,4.5 14,4.5 14.5,7|6.5,7 7.5,20 16.5,20 17.5,7|10.2,10.5 10.4,16.5|13.8,10.5 13.6,16.5";
constexpr const char* foldIcon = "path:7,4 12,9 17,4|7,20 12,15 17,20";
constexpr const char* cardsIcon = "path:4,4 10,4 10,10 4,10 4,4|14,4 20,4 20,10 14,10 14,4|4,14 10,14 10,20 4,20 4,14|14,14 20,14 20,20 14,20 14,14";
constexpr const char* listIcon = "path:4,6 20,6|4,12 20,12|4,18 20,18";
constexpr const char* tickIcon = "path:5,12.5 10,17 19,7.5";
constexpr const char* undoIcon = "path:9,6 4,11 9,16|4,11 15,11 18.5,12.5 20,15.5 18.5,18.5 15,20 11,20";

constexpr const char* windowIcon = "path:10,5 5,5 5,19 19,19 19,14|13.5,4.5 19.5,4.5 19.5,10.5|19.5,4.5 11.5,12.5";
constexpr const char* windowName = "aelo_inventory_window"; // the extra windows
LLHandle<LLFloater> lastUsed; // the inventory window worked in last

enum Look { Plain, Quiet, Accent };

// Measure headers and rows from the same right edge. At narrow sizes keep
// the name and permissions and give up the date first.
struct ItemColumns
{
    S32 kind = 0, date = 0;
    ItemColumns(S32 width, bool studio)
    {
        if (width >= (studio ? 340 : 380)) kind = studio && width < 520 ? 74 : 92;
        if (width >= (studio ? 442 : 520)) date = 100;
    }
};

namespace Isoline = AeloNativePremium::Isoline;
namespace Sky = AeloNativePremium::Meridian;
namespace Sidekick = AeloNativePremium::Sidekick;

// System categories keep their artwork even when their display names are
// localized. Resident folders (including Hair) use their unmodified names.
bool paintAtelierFolder(const LLViewerInventoryCategory* category, S32 x, S32 cy, S32 width, F32 alpha)
{
    if (!category || !AeloAtelier::active) return false;
    std::string_view name = category->getName();
    switch (category->getPreferredType())
    {
        case LLFolderType::FT_ANIMATION: name = "Animations"; break;
        case LLFolderType::FT_BODYPART:  name = "Body Parts"; break;
        case LLFolderType::FT_CLOTHING:  name = "Clothing"; break;
        case LLFolderType::FT_LANDMARK:  name = "Landmarks"; break;
        case LLFolderType::FT_OBJECT:    name = "Objects"; break;
        default: break;
    }
    return AeloNativePremium::Atelier::folder(name,
        AeloNativePremium::Atelier::rect(x + width / 2, cy, width, ll_round(width * (26.f / 30.f))), alpha);
}

void paintAtelierControl(const AeloAtelier::Profile& theme, const LLRect& box, bool selected, bool hot, F32 alpha)
{
    using Surface = AeloNativePremium::Surface;
    const auto role = selected ? Surface::UtilitySelected : hot ? Surface::UtilityHover : Surface::Utility;
    AeloNativePremium::Atelier::draw(theme, role, box, alpha, hot ? 1.f : 0.f);
}

const Isoline::Paper* inventoryPaper()
{
    const auto style = AurexaGlass::premiumStyle();
    if (!AeloNativePremium::isSignature(style)) return nullptr;
    static const Isoline::Paper white(false), dark(true), sidekick = Sidekick::paper();
    static const auto tracePage = AeloNativePremium::TraceStyle::paper();
    if (AeloNativePremium::isTrace(style)) return &tracePage;
    if (AeloNativePremium::isSidekick(style)) return &sidekick;
    if (AeloNativePremium::isMeridian(style) || AeloNativePremium::customFinish(style))
    {
        static Isoline::Paper current(false);
        current = Isoline::paper(style);
        return &current;
    }
    return style == "isoline_dark" ? &dark : &white;
}

// Use the same paper and ink for the list, transient menus and row controls.
// Only the active window's paint pass resolves the theme, never individual rows.
AeloRPDraw::Colors inventoryColors(const Isoline::Paper* paper)
{
    if (!paper) return AeloRPDraw::colors();
    AeloRPDraw::Colors c{};
    c.surface = paper->raised;
    c.text = c.accent = paper->ink;
    if (paper->meridian) c.accent = Sky::palette().accent;
    if (paper->sidekick) c.accent = Sidekick::cobalt();
    if (paper->signatureFinish()) c.accent = AeloNativePremium::SignatureFinish::accent(*paper);
    if (paper->trace) c.accent = AeloNativePremium::TraceStyle::accent();
    c.on = paper->face;
    c.muted = paper->muted;
    c.rim = paper->rule;
    return c;
}

const LLUUID root() { return gInventory.getRootFolderID(); }
LLUUID system(LLFolderType::EType type) { return gInventory.findCategoryUUIDForType(type); }
bool within(const LLUUID& id, const LLUUID& folder)
{
    return folder.notNull() && (id == folder || gInventory.isObjectDescendentOf(id, folder));
}
// A link stands for the thing it points to.
LLUUID real(const LLUUID& id) { return gInventory.getLinkedItemID(id); }
bool mine(const LLUUID& id) { return within(id, root()); }

// Items remembered from the last login are only summaries until they are asked
// for, and nothing can be dropped anywhere before that.
void loadFully(const uuid_vec_t& ids)
{
    auto& fetch = LLInventoryModelBackgroundFetch::instance();
    for (const auto& id : ids)
        for (const auto& each : {id, real(id)})
            if (const auto* item = gInventory.getItem(each); item && !item->isFinished()) fetch.start(each, false);
}

bool binned(const LLUUID& id) { return id != system(LLFolderType::FT_TRASH) && within(id, system(LLFolderType::FT_TRASH)); }

bool wearable(LLAssetType::EType type)
{
    return type == LLAssetType::AT_CLOTHING || type == LLAssetType::AT_BODYPART || type == LLAssetType::AT_OBJECT;
}

// What you may do with an item: copy, modify, transfer. A link answers for
// the thing it points to.
std::array<bool, 3> allowed(const LLViewerInventoryItem* item)
{
    const auto& p = item->getPermissions();
    return {p.allowCopyBy(gAgentID), p.allowModifyBy(gAgentID), p.allowOperationBy(PERM_TRANSFER, gAgentID)};
}
std::string rights(const LLViewerInventoryItem* item)
{
    static const char* const yes[] = {"Copy", "Modify", "Transfer"};
    static const char* const no[] = {"No copy", "No modify", "No transfer"};
    const auto may = allowed(item);
    std::string text;
    for (size_t i = 0; i < may.size(); ++i) text += (i ? " \xC2\xB7 " : "") + std::string(may[i] ? yes[i] : no[i]);
    return text;
}

std::vector<std::pair<LLUUID, std::string>> trail(const LLUUID& id)
{
    std::vector<std::pair<LLUUID, std::string>> up;
    const auto* object = gInventory.getObject(id);
    for (LLUUID at = object ? object->getParentUUID() : LLUUID::null; at.notNull() && at != root() && up.size() < 24;)
    {
        const auto* folder = gInventory.getCategory(at);
        if (!folder) break;
        up.emplace_back(at, folder->getName());
        at = folder->getParentUUID();
    }
    std::reverse(up.begin(), up.end());
    return up;
}

std::string pathOf(const LLUUID& id)
{
    std::string text;
    for (const auto& [folder, name] : trail(id)) text += (text.empty() ? "" : " / ") + name;
    return text;
}

bool movable(const LLUUID& id)
{
    if (!mine(id) || id == root() || within(id, system(LLFolderType::FT_CURRENT_OUTFIT)) ||
        within(id, system(LLFolderType::FT_MARKETPLACE_LISTINGS))) return false;
    const auto* folder = gInventory.getCategory(id);
    return !folder || !LLFolderType::lookupIsProtectedType(folder->getPreferredType());
}

// Folders that take anything. Outfits, the bin and Marketplace have their own rules.
bool takesThings(const LLUUID& folder)
{
    const auto* category = gInventory.getCategory(folder);
    if (!category || !mine(folder) || category->getPreferredType() == LLFolderType::FT_OUTFIT) return false;
    for (const auto type : {LLFolderType::FT_TRASH, LLFolderType::FT_CURRENT_OUTFIT, LLFolderType::FT_MY_OUTFITS,
             LLFolderType::FT_MARKETPLACE_LISTINGS, LLFolderType::FT_INBOX})
        if (within(folder, system(type))) return false;
    return true;
}

bool canRename(const LLUUID& id)
{
    if (!mine(id) || binned(id)) return false;
    if (gInventory.getCategory(id)) return get_is_category_renameable(&gInventory, id);
    const auto* item = gInventory.getItem(id);
    return item && !item->getIsLinkType() && item->getPermissions().allowModifyBy(gAgentID);
}

bool canBin(const LLUUID& id)
{
    if (!movable(id) || binned(id)) return false;
    if (gInventory.getCategory(id))
        return get_is_category_removable(&gInventory, id) && get_is_category_and_children_removable(&gInventory, id, true);
    return get_is_item_removable(&gInventory, id, true);
}

// Favorites with nothing typed: its folders open in place, as in the main
// list. Kept here, because ten other files read the window's header.
template <class View> bool opensInPlace(View view, bool searching) { return view == View::Favorites && !searching; }

// What has just been made from an inventory window (a folder, a script, a
// notecard...). On New and Favorites the window picks it out where it is,
// instead of leaving for All to show it.
namespace { std::set<LLUUID> madeHere; }
// Where each window last drew its trash can, so things can be dropped on it.
namespace { std::map<const void*, LLRect> trashSpots; }

// A menu line whose option is on starts with this, and is drawn with a tick.
constexpr char tickMark = '\x01';
std::string ticked(const char* label, bool on) { return on ? tickMark + std::string(label) : std::string(label); }

// When the newest thing inside each folder arrived, for sorting folders newest
// first. Read with the list of everything: one date per entry while reading.
std::unordered_map<LLUUID, S64> folderLatest;
std::vector<S64> latestNext;

AeloInventoryOrder::Options sorting()
{
    static LLCachedControl<bool> newest(gSavedSettings, "AeloInventoryNewest", false);
    static LLCachedControl<bool> byName(gSavedSettings, "AeloInventoryFoldersByName", false);
    static LLCachedControl<bool> standard(gSavedSettings, "AeloInventoryStandardTop", true);
    AeloInventoryOrder::Options how;
    how.newest = newest();
    how.foldersByName = byName();
    how.standardTop = standard();
    return how;
}

AeloInventoryOrder::Kind kindOf(const LLViewerInventoryCategory* folder)
{
    const auto type = folder->getPreferredType();
    if (type == LLFolderType::FT_INBOX) return AeloInventoryOrder::Kind::Received;
    if (type == LLFolderType::FT_TRASH) return AeloInventoryOrder::Kind::Bin;
    if (type == LLFolderType::FT_LOST_AND_FOUND) return AeloInventoryOrder::Kind::Lost;
    return LLFolderType::lookupIsProtectedType(type) ? AeloInventoryOrder::Kind::Standard : AeloInventoryOrder::Kind::Plain;
}

// Folders in the order the sorting options ask for. first: the top level of the
// whole inventory, where the standard folders, the bin and lost things are.
void sortFolders(std::vector<const LLViewerInventoryCategory*>& list, bool first)
{
    const auto how = sorting();
    const bool dated = how.newest && !how.foldersByName;
    struct Key { const LLViewerInventoryCategory* folder; AeloInventoryOrder::Folder as; };
    std::vector<Key> keys;
    keys.reserve(list.size());
    for (const auto* folder : list)
    {
        AeloInventoryOrder::Folder as;
        as.kind = kindOf(folder);
        if (dated)
        {
            const auto found = folderLatest.find(folder->getUUID());
            if (found != folderLatest.end()) as.latest = found->second;
        }
        keys.push_back({folder, as});
    }
    std::sort(keys.begin(), keys.end(), [&](const Key& a, const Key& b)
    {
        const int order = AeloInventoryOrder::order(a.as, b.as, first, how);
        return order ? order < 0 : LLStringUtil::compareDict(a.folder->getName(), b.folder->getName()) < 0;
    });
    for (size_t i = 0; i < keys.size(); ++i) list[i] = keys[i].folder;
}

// Things by name, or with the newest first.
void sortItems(std::vector<const LLViewerInventoryItem*>& list)
{
    static LLCachedControl<bool> newest(gSavedSettings, "AeloInventoryNewest", false);
    std::sort(list.begin(), list.end(), [&](const auto* a, const auto* b)
    {
        if (newest)
        {
            const auto when = std::max<S64>(a->getCreationDate(), AeloArrivals::when(a->getUUID())), then = std::max<S64>(b->getCreationDate(), AeloArrivals::when(b->getUUID()));
            if (when != then) return when > then;
        }
        return LLStringUtil::compareDict(a->getName(), b->getName()) < 0;
    });
}

// The folders in a folder, in the order the sorting options ask for. What
// people sent you comes first in the whole inventory, and the bin comes last.
std::vector<const LLViewerInventoryCategory*> foldersIn(const LLUUID& folder, bool first)
{
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(folder, folders, items);
    std::vector<const LLViewerInventoryCategory*> list;
    if (folders)
        for (const auto& child : *folders)
            if (child && !(first && child->getPreferredType() == LLFolderType::FT_INBOX && child->getDescendentCount() == 0)) list.push_back(child.get());
    sortFolders(list, first);
    return list;
}

// The things in a folder, by name or with the newest first.
std::vector<const LLViewerInventoryItem*> itemsIn(const LLUUID& folder)
{
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(folder, folders, items);
    std::vector<const LLViewerInventoryItem*> list;
    if (items) for (const auto& child : *items) if (child) list.push_back(child.get());
    sortItems(list);
    return list;
}

std::string dateOf(const LLViewerInventoryItem* item)
{
    const S64 when = item->getCreationDate();
    return when > 0 ? LLDate(F64(when)).toHTTPDateString("%d %b %Y") : std::string();
}

// Puts each thing in the folder named with it.
std::function<void()> putBack(std::vector<std::pair<LLUUID, LLUUID>> moved)
{
    return [moved = std::move(moved)]
    {
        for (const auto& [id, to] : moved)
        {
            if (!gInventory.getCategory(to)) continue;
            if (auto* category = gInventory.getCategory(id)) gInventory.changeCategoryParent(category, to, false);
            else if (auto* item = gInventory.getItem(id)) gInventory.changeItemParent(item, to, false);
        }
        gInventory.notifyObservers();
    };
}

uuid_vec_t wornIn(const LLUUID& id)
{
    uuid_vec_t found;
    if (gInventory.getCategory(id))
    {
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t items;
        gInventory.collectDescendents(id, folders, items, false);
        for (const auto& item : items) if (item && !item->getIsLinkType() && get_is_item_worn(item)) found.push_back(item->getUUID());
    }
    else if (const auto* item = gInventory.getItem(id); item && !item->getIsLinkType() && get_is_item_worn(item)) found.push_back(id);
    return found;
}

uuid_vec_t worn()
{
    uuid_vec_t ids;
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(LLAppearanceMgr::instance().getCOF(), folders, items);
    if (items)
        for (const auto& item : *items)
            if (item && item->getActualType() == LLAssetType::AT_LINK && gInventory.getItem(item->getLinkedUUID()))
                ids.push_back(item->getLinkedUUID());
    return ids;
}
}

#include "llaeloinventoryfan.inc"

AeloRPDraw::Colors AeloPhotoVault::colors()
{
    auto c = AeloRPDraw::colors();
    if (const auto* paper = inventoryPaper())
    {
        // Signature windows can have their own palette, independent of the HUD.
        const auto ink = inventoryColors(paper);
        c.surface = ink.surface;
        c.text = ink.text;
        c.muted = ink.muted;
        c.rim = ink.rim;
        c.accent = ink.accent;
        c.on = ink.on;
        c.light = AeloAppearance::luminance(c.surface) > AeloAppearance::luminance(c.text);
        c.side = c.surface;
        c.raised = paper->face;
        c.track = c.text % .14f;
        c.hover = AurexaProfileDraw::mix(c.surface, c.text, c.light ? .085f : .13f);
        c.soft = AurexaProfileDraw::mix(c.surface, c.accent, c.light ? .11f : .16f);
    }
    // The gallery uses accent for both small links and filled controls.
    c.text = AeloAppearance::readable(c.text, c.surface, 4.5f);
    c.muted = AeloAppearance::readable(c.muted, c.surface, 4.5f);
    c.accent = AeloAppearance::readable(c.accent, c.surface, 4.5f);
    c.on = AeloAppearance::readable(c.on, c.accent, 4.5f);
    return c;
}

LLFloaterAeloInventoryFlow::LLFloaterAeloInventoryFlow(const LLSD& key) : LLAeloScrollFloater(key), mWatch(this)
{
    // An extra window is opened with the folder it shows.
    if (key.isUUID() && gInventory.getCategory(key.asUUID())) mHome = key.asUUID();
    gInventory.addObserver(&mWatch);
}

LLFloaterAeloInventoryFlow::~LLFloaterAeloInventoryFlow()
{
    if (auto* menu = mFull.get()) menu->die();
    gInventory.removeObserver(&mWatch);
    trashSpots.erase(this);
}

void LLFloaterAeloInventoryFlow::Watch::changed(U32 mask)
{
    if (mask == LLInventoryObserver::NONE) return;
    owner->mDirty = shared().stale = true;
}

bool LLFloaterAeloInventoryFlow::postBuild()
{
    mSearch = getChild<LLLineEditor>("search");
    mSearch->setKeystrokeCallback([](LLLineEditor* editor, void* data)
    {
        static_cast<LLFloaterAeloInventoryFlow*>(data)->setQuery(editor->getText());
    }, this);
    mAnswer = getChild<LLLineEditor>("answer");
    mAnswer->setCommitOnFocusLost(false);
    mAnswer->setKeystrokeCallback([](LLLineEditor* editor, void* data)
    {
        auto* self = static_cast<LLFloaterAeloInventoryFlow*>(data);
        self->mAskText = editor->getText();
        self->findPlaces();
    }, this);
    mAnswer->setCommitCallback([this](LLUICtrl*, const LLSD&) { answer(); });
    mBarHeight.snap(60.f);
    nameWindow();
    return true;
}

// An extra window carries the name of its folder, also after that is renamed.
void LLFloaterAeloInventoryFlow::nameWindow()
{
    const auto* folder = mHome.notNull() ? gInventory.getCategory(mHome) : nullptr;
    if (!folder || folder->getName() == mNamed) return;
    mNamed = folder->getName();
    setTitle(mNamed);
    mSearch->setLabel("Search in " + mNamed);
}

LLUUID LLFloaterAeloInventoryFlow::home() const { return mHome.notNull() ? mHome : root(); }

LLFloaterAeloInventoryFlow::Shared& LLFloaterAeloInventoryFlow::shared()
{
    static Shared all;
    return all;
}

void LLFloaterAeloInventoryFlow::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mDirty = shared().stale = true;
    lastUsed = getHandle();
    if (auto* folder = mHome.notNull() ? gInventory.getCategory(mHome) : nullptr) folder->fetch();
    mMenu.clear();
    auto& fetch = LLInventoryModelBackgroundFetch::instance();
    if (!fetch.isEverythingFetched() && !fetch.folderFetchActive()) fetch.start();
    if (key.isMap())
    {
        if (key["photo_vault"].asBoolean())
        {
            setView(View::Photos);
            return;
        }
        // "Show in inventory" after unpacking: straight to what just arrived.
        if (key["view"].asString() == "new") setView(View::New);
        if (key.has("search"))
        {
            setView(View::All);
            mSearch->setText(key["search"].asString());
            setQuery(key["search"].asString());
        }
        for (const char* name : {"id", "folder", "select"})
            if (key.has(name) && key[name].asUUID().notNull()) mPending = key[name].asUUID();
    }
    if (mPending.isNull() && !mSearch->hasFocus()) setFocus(true);
}

// ---------------------------------------------------------------- ways in

bool LLFloaterAeloInventoryFlow::onScreen()
{
    const auto* window = LLFloaterReg::findTypedInstance<LLFloaterAeloInventoryFlow>("aelo_inventory_flow");
    return window && window->isInVisibleChain() && !window->isMinimized();
}

// A folder in a window of its own, beside the one it was opened from. Asking
// again for the same folder brings its window to the front.
void LLFloaterAeloInventoryFlow::openWindow(const LLUUID& folder, const LLFloater* beside)
{
    LLSD key;
    if (folder.notNull() && folder != root() && gInventory.getCategory(folder)) key = folder;
    else
    {
        LLUUID own;
        own.generate();
        key["window"] = own;
    }
    const bool fresh = LLFloaterReg::findInstance(windowName, key) == nullptr;
    auto* window = LLFloaterReg::getInstance(windowName, key);
    if (!window) return;
    if (!beside) beside = LLFloaterReg::findInstance("aelo_inventory_flow");
    if (fresh && beside && beside->isInVisibleChain() && !beside->isMinimized())
    {
        const LLRect space = gFloaterView->getSnapRect(), from = beside->getRect();
        const S32 width = window->getRect().getWidth(), height = window->getRect().getHeight();
        S32 left = from.mRight + 10, top = from.mTop;
        if (left + width > space.mRight) left = from.mLeft - 10 - width;
        if (left < space.mLeft) { left = from.mLeft + 32; top -= 32; }
        // A second one from the same place steps down, so each title can be reached.
        for (S32 tries = 0; tries < 12; ++tries)
        {
            bool taken = false;
            for (const auto* other : LLFloaterReg::getFloaterList(windowName))
                taken = taken || (other != window && other->getVisible() && std::abs(other->getRect().mLeft - left) < 16 && std::abs(other->getRect().mTop - top) < 16);
            if (!taken) break;
            left += 32;
            top -= 32;
        }
        window->setShape(LLRect(left, top, left + width, top - height), true);
        gFloaterView->adjustToFitScreen(window, false);
    }
    if (window->isMinimized()) window->setMinimized(false);
    LLFloaterReg::showInstance(windowName, key, true);
}

void LLFloaterAeloInventoryFlow::giveTo(const LLUUID& person, const std::string& name)
{
    LLFloaterReg::showInstance("aelo_inventory_flow");
    if (auto* window = LLFloaterReg::findTypedInstance<LLFloaterAeloInventoryFlow>("aelo_inventory_flow"))
    {
        if (window->mView == View::Photos) window->setView(View::All);
        window->mAsk = Ask::None;
        window->mSaid.clear();
        window->mGiveTo = person;
        window->mGiveName = name;
    }
}

void LLFloaterAeloInventoryFlow::reveal(const LLUUID& id, bool open)
{
    // Something in the folder window you're working in is shown right there.
    if (auto* window = dynamic_cast<LLFloaterAeloInventoryFlow*>(lastUsed.get()); window && window->mHome.notNull() &&
        window->isInVisibleChain() && !window->isMinimized() && id != window->mHome && within(id, window->mHome))
    {
        if (!open && window->mView == View::Photos) return;
        window->mPending = id;
        window->mDirty = true;
        return;
    }
    revealInMain(id, open);
}

void LLFloaterAeloInventoryFlow::revealInMain(const LLUUID& id, bool open)
{
    if (open && !onScreen()) LLFloaterReg::showInstance("aelo_inventory_flow");
    auto* window = LLFloaterReg::findTypedInstance<LLFloaterAeloInventoryFlow>("aelo_inventory_flow");
    if (!window || !window->isInVisibleChain() || id.isNull()) return;
    // Passive selections from the hidden classic inventory should not interrupt a preview.
    if (!open && window->mView == View::Photos) return;
    if (open && window->isMinimized()) window->setMinimized(false);
    if (open) window->setVisibleAndFrontmost(true);
    // Shown on the next frame, when a thing that has just arrived is there too.
    window->mPending = id;
    window->mDirty = true;
}

uuid_vec_t LLFloaterAeloInventoryFlow::chosen()
{
    // The window worked in last is asked first, then the others.
    std::vector<const LLFloater*> windows{lastUsed.get(), LLFloaterReg::findInstance("aelo_inventory_flow")};
    for (const auto* other : LLFloaterReg::getFloaterList(windowName)) windows.push_back(other);
    for (const auto* each : windows)
    {
        const auto* window = dynamic_cast<const LLFloaterAeloInventoryFlow*>(each);
        if (!window || !window->isInVisibleChain() || window->mView == View::Photos) continue;
        if (!window->mChosen.empty()) return uuid_vec_t(window->mChosen.begin(), window->mChosen.end());
        if (window->mCurrent.notNull()) return {window->mCurrent};
    }
    return {};
}

LLInventoryPanel* LLFloaterAeloInventoryFlow::rules()
{
    auto* side = LLFloaterSidePanelContainer::getPanel<LLSidepanelInventory>("inventory");
    auto* main = side ? side->getMainInventoryPanel() : nullptr;
    return main ? main->getAllItemsPanel() : nullptr;
}

LLFolderBridge* LLFloaterAeloInventoryFlow::bridge(const LLUUID& folder)
{
    auto* panel = rules();
    if (!panel || !panel->getRootFolder() || !gInventory.getCategory(folder)) return nullptr;
    // Kept for good: a question about a drop answers to it later, perhaps after
    // the window has gone.
    static auto& bridges = *new std::map<LLUUID, LLPointer<LLFolderBridge>>;
    auto& made = bridges[folder];
    if (made.isNull()) made = new LLFolderBridge(panel, panel->getRootFolder(), folder);
    return made.get();
}

// ---------------------------------------------------------------- the list

// All inventory windows read one list of everything, a little each frame.
void LLFloaterAeloInventoryFlow::readMore(F64 now)
{
    auto& all = shared();
    if (const U32 frame = LLFrameTimer::getFrameCount(); all.frame != frame)
    {
        all.frame = frame;
        readAll(now);
    }
    if (mSeen == all.serial) return;
    mSeen = all.serial;
    const auto at = all.index.at.find(mHome);
    mHomeAt = at == all.index.at.end() ? -1 : at->second;
    const auto here = [&](const std::vector<int>& from, uuid_vec_t& to)
    {
        to.clear();
        for (const int i : from) if (inHome(i)) to.push_back(all.index.ids[size_t(i)]);
    };
    here(all.index.fresh, mFresh);
    here(all.index.favorites, mFavorites);
    // The order of folders can hang on what was just read, and on a sorting option that changed.
    mDirty = true;
}

bool LLFloaterAeloInventoryFlow::inHome(int index) const
{
    if (mHome.isNull()) return true;
    const auto& entries = shared().index.entries;
    if (mHomeAt < 0) return false;
    for (int at = entries[size_t(index)].parent; at >= 0; at = entries[size_t(at)].parent) if (at == mHomeAt) return true;
    return false;
}

// What the words find in this window, best first.
uuid_vec_t LLFloaterAeloInventoryFlow::matches() const
{
    uuid_vec_t found;
    if (mWords.empty()) return found;
    if (mHome.notNull() && mHomeAt < 0)
    {
        // The Library and the bin are not in the list of everything.
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t items;
        gInventory.collectDescendents(mHome, folders, items, LLInventoryModel::INCLUDE_TRASH);
        const U32 every = (1u << mWords.size()) - 1u;
        std::vector<const LLInventoryObject*> list;
        const auto keep = [&](const auto& from)
        {
            const size_t first = list.size();
            for (const auto& each : from)
                if (each && AeloInventoryList::matched(utf8str_tolower(each->getName()), mWords) == every) list.push_back(each.get());
            std::sort(list.begin() + std::ptrdiff_t(first), list.end(), [](const auto* a, const auto* b) { return LLStringUtil::compareDict(a->getName(), b->getName()) < 0; });
        };
        keep(folders);
        keep(items);
        for (const auto* each : list) if (found.size() < size_t(maxFound)) found.push_back(each->getUUID());
        return found;
    }
    const auto& index = shared().index;
    for (const int i : AeloInventoryList::search(index.entries, mWords, mHome.isNull() ? size_t(maxFound) : index.entries.size()))
    {
        if (found.size() >= size_t(maxFound)) break;
        if (inHome(i)) found.push_back(index.ids[size_t(i)]);
    }
    return found;
}

void LLFloaterAeloInventoryFlow::readAll(F64 now)
{
    auto& all = shared();
    Index& next = all.next;
    // A sorting option changed, here or in Preferences: every inventory window lists again.
    static bool watching = false;
    if (!watching)
    {
        watching = true;
        for (const char* name : {"AeloInventoryNewest", "AeloInventoryFoldersByName", "AeloInventoryStandardTop"})
            if (auto control = gSavedSettings.getControl(name); control.notNull())
                control->getSignal()->connect([](LLControlVariable*, const LLSD&, const LLSD&) { ++shared().serial; });
    }
    if (!all.reading)
    {
        if (all.arrivals != AeloArrivals::serial()) all.stale = true;
        if (!all.stale || now < all.nextRead || root().isNull()) return;
        all.stale = false;
        all.reading = true;
        all.arrivals = AeloArrivals::serial();
        next = Index();
        latestNext.clear();
        next.waiting.emplace_back(root(), -1);
    }
    const LLUUID trash = system(LLFolderType::FT_TRASH), outfit = system(LLFolderType::FT_CURRENT_OUTFIT);
    LLTimer timer;
    while (!next.waiting.empty())
    {
        const auto [folder, at] = next.waiting.back();
        next.waiting.pop_back();
        LLInventoryModel::cat_array_t* folders = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        gInventory.getDirectDescendentsOf(folder, folders, items);
        std::vector<std::pair<std::string, const LLInventoryObject*>> children;
        const auto sorted = [&children]
        {
            std::sort(children.begin(), children.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        };
        if (items)
            for (const auto& item : *items)
                if (item && !item->getIsLinkType()) children.emplace_back(utf8str_tolower(item->getName()), item.get());
        sorted();
        for (auto& [low, object] : children)
        {
            const int index = int(next.entries.size());
            const auto* item = static_cast<const LLViewerInventoryItem*>(object);
            if (AeloArrivals::when(item->getUUID()) > 0) next.fresh.push_back(index);
            if (item->getIsFavorite()) next.favorites.push_back(index);
            next.at[object->getUUID()] = index;
            next.ids.push_back(object->getUUID());
            next.entries.push_back({at, std::move(low), false});
            latestNext.push_back(std::max<S64>(item->getCreationDate(), AeloArrivals::when(item->getUUID())));
        }
        children.clear();
        if (folders)
            for (const auto& child : *folders)
                if (child && child->getUUID() != trash && child->getUUID() != outfit)
                    children.emplace_back(utf8str_tolower(child->getName()), child.get());
        sorted();
        for (auto& [low, object] : children)
        {
            const int index = int(next.entries.size());
            if (static_cast<const LLViewerInventoryCategory*>(object)->getIsFavorite()) next.favorites.push_back(index);
            next.at[object->getUUID()] = index;
            next.ids.push_back(object->getUUID());
            next.entries.push_back({at, std::move(low), true});
            latestNext.push_back(0);
            next.waiting.emplace_back(object->getUUID(), index);
        }
        if (timer.getElapsedTimeF32() > .0015f) return; // the rest next frame
    }
    next.sizes = AeloInventoryList::sizes(next.entries);
    // Parents always come first, so going backwards hands each date up to every folder around it.
    folderLatest.clear();
    if (latestNext.size() == next.entries.size())
        for (size_t i = next.entries.size(); i-- > 0;)
        {
            const auto& entry = next.entries[i];
            if (entry.folder) folderLatest[next.ids[i]] = latestNext[i];
            if (entry.parent >= 0) latestNext[size_t(entry.parent)] = std::max(latestNext[size_t(entry.parent)], latestNext[i]);
        }
    latestNext.clear();
    std::sort(next.fresh.begin(), next.fresh.end(), [&next](int a, int b)
    {
        const auto when = AeloArrivals::when(next.ids[size_t(a)]), then = AeloArrivals::when(next.ids[size_t(b)]);
        return when != then ? when > then : a < b;
    });
    all.index = std::move(next);
    next = Index();
    all.reading = false;
    all.ready = true;
    all.nextRead = now + 2.;
    ++all.serial;
}

void LLFloaterAeloInventoryFlow::addChildren(const LLUUID& folder, S32 depth)
{
    for (const auto* child : foldersIn(folder, depth == 0 && folder == home()))
    {
        // While browsing, folders are cards that you go into.
        const bool open = !browsing() && mOpen.count(child->getUUID()) != 0;
        mRows.push_back({child->getUUID(), folder, depth, true, open});
        if (open && depth < 60) addChildren(child->getUUID(), depth + 1);
    }
    for (const auto* child : itemsIn(folder)) mRows.push_back({child->getUUID(), folder, depth, false, false});
}

// The list of folders at the side. It opens and closes with the same folders
// as the plain list, so switching between them keeps your place.
void LLFloaterAeloInventoryFlow::addTree(const LLUUID& folder, S32 depth)
{
    for (const auto* child : foldersIn(folder, folder == home()))
    {
        const bool open = mOpen.count(child->getUUID()) != 0;
        mTree.push_back({child->getUUID(), folder, depth, true, open});
        if (open && depth < 60) addTree(child->getUUID(), depth + 1);
    }
}

// What you have on or what is new, in the folders it lives in. Only folders
// that lead to one of those things are listed, and they start open. Worn
// things go by name; new ones put the folder with the latest arrival first.
void LLFloaterAeloInventoryFlow::addGrouped()
{
    mGroupedIn.clear();
    mGroupedShown = 0;
    const bool fresh = mView == View::New;
    struct Branch { uuid_vec_t folders, items; }; // both in the order they were found
    std::map<LLUUID, Branch> tree;
    const LLUUID top = home(), library = gInventory.getLibraryRootFolderID();
    const U32 every = (1u << mWords.size()) - 1u;
    std::set<LLUUID> seen;
    for (const auto& id : fresh ? mFresh : worn())
    {
        if (!seen.insert(id).second) continue;
        const auto* item = gInventory.getItem(id);
        if (!item || (mHome.notNull() && !within(id, mHome)) || AeloInventoryList::matched(utf8str_tolower(item->getName()), mWords) != every) continue;
        ++mGroupedShown;
        tree[item->getParentUUID()].items.push_back(id);
        LLUUID at = item->getParentUUID();
        for (S32 step = 0; at.notNull() && at != top && step < 60; ++step)
        {
            const auto* folder = gInventory.getCategory(at);
            if (!folder) break;
            const bool first = ++mGroupedIn[at] == 1;
            const LLUUID up = at == library ? top : folder->getParentUUID().isNull() ? top : folder->getParentUUID();
            if (first) tree[up].folders.push_back(at);
            at = up;
        }
    }
    const auto byName = [](const LLUUID& a, const LLUUID& b)
    {
        const auto *one = gInventory.getObject(a), *two = gInventory.getObject(b);
        const S32 order = LLStringUtil::compareDict(one ? one->getName() : std::string(), two ? two->getName() : std::string());
        return order ? order < 0 : a < b;
    };
    const std::function<void(const LLUUID&, S32)> add = [&](const LLUUID& folder, S32 depth)
    {
        const auto branch = tree.find(folder);
        if (branch == tree.end() || depth > 60) return;
        auto& [folders, items] = branch->second;
        if (!fresh)
        {
            std::sort(folders.begin(), folders.end(), byName);
            std::sort(items.begin(), items.end(), byName);
        }
        for (const auto& id : folders)
        {
            // Searching opens everything, so no match can hide in a closed folder.
            const bool open = !mWords.empty() || shut().count(id) == 0;
            mRows.push_back({id, folder, depth, true, open});
            if (open) add(id, depth + 1);
        }
        for (const auto& id : items) mRows.push_back({id, folder, depth, false, false});
    };
    add(top, 0);
}

void LLFloaterAeloInventoryFlow::rebuild(F64 now)
{
    mDirty = false;
    mNextRows = now + .12;
    mRows.clear();
    mTree.clear();
    for (auto& [id, card] : mCards) card.read = false;
    if (root().isNull()) return;
    if (mPlace.notNull() && (!gInventory.getCategory(mPlace) || (mHome.notNull() && !within(mPlace, mHome)))) mPlace.setNull();
    if (mWide)
    {
        mTree.push_back({home(), LLUUID::null, 0, true, true});
        addTree(home(), 1);
        if (const LLUUID library = gInventory.getLibraryRootFolderID(); mHome.isNull() && library.notNull() && gInventory.getCategory(library))
        {
            const bool open = mOpen.count(library) != 0;
            mTree.push_back({library, LLUUID::null, 0, true, open});
            if (open) addTree(library, 1);
        }
    }
    if (grouped()) addGrouped();
    else if (browsing()) addChildren(here(), 0);
    else if (!flat())
    {
        addChildren(home(), 0);
        if (const LLUUID library = gInventory.getLibraryRootFolderID(); mHome.isNull() && library.notNull() && gInventory.getCategory(library))
        {
            const bool open = mOpen.count(library) != 0;
            mRows.push_back({library, LLUUID::null, 0, true, open});
            if (open) addChildren(library, 1);
        }
    }
    else if (opensInPlace(mView, !mWords.empty()))
    {
        // Favorites: folders first, then things, both in the order the sorting
        // options ask for. A folder opens right here, like in the main list.
        std::vector<const LLViewerInventoryCategory*> folders;
        std::vector<const LLViewerInventoryItem*> things;
        for (const auto& id : mFavorites)
        {
            if (const auto* folder = gInventory.getCategory(id)) folders.push_back(folder);
            else if (const auto* item = gInventory.getItem(id)) things.push_back(item);
        }
        sortFolders(folders, true);
        sortItems(things);
        for (const auto* folder : folders)
        {
            const bool open = mOpen.count(folder->getUUID()) != 0;
            mRows.push_back({folder->getUUID(), folder->getParentUUID(), 0, true, open});
            if (open) addChildren(folder->getUUID(), 1);
        }
        for (const auto* item : things) mRows.push_back({item->getUUID(), item->getParentUUID(), 0, false, false});
    }
    else
    {
        uuid_vec_t found = matches();
        if (mView != View::All)
        {
            if (mWords.empty()) found = mFavorites;
            else
            {
                const std::set<LLUUID> keep(found.begin(), found.end());
                found.clear();
                for (const auto& id : mFavorites) if (keep.count(id)) found.push_back(id);
            }
        }
        for (const auto& id : found)
            if (const auto* object = gInventory.getObject(id))
                mRows.push_back({id, object->getParentUUID(), 0, gInventory.getCategory(id) != nullptr, false});
    }
    // Things that have gone cannot stay chosen.
    for (auto it = mChosen.begin(); it != mChosen.end();) it = gInventory.getObject(*it) ? std::next(it) : mChosen.erase(it);
    arrange();
}

void LLFloaterAeloInventoryFlow::arrange()
{
    S32 folders = 0;
    if (browsing()) while (folders < S32(mRows.size()) && mRows[size_t(folders)].folder) ++folders;
    mLayout.arrange(browsing(), folders, S32(mRows.size()), F32(mList.getWidth()));
    if (mStudio && browsing()) mLayout.rowTall = mFolderPaint && AeloStandard::mac() ? 28.f : 30.f;
}

LLRect LLFloaterAeloInventoryFlow::boxOf(S32 index) const
{
    const auto box = mLayout.at(index);
    const S32 top = mList.mTop + ll_round(mScroll.value) - ll_round(box.top);
    return LLRect(mList.mLeft + ll_round(box.left), top, mList.mLeft + ll_round(box.right), top - ll_round(box.bottom - box.top));
}

S32 LLFloaterAeloInventoryFlow::find(const LLUUID& id) const
{
    for (size_t i = 0; i < mRows.size(); ++i) if (mRows[i].id == id) return S32(i);
    return -1;
}

void LLFloaterAeloInventoryFlow::show(const LLUUID& id)
{
    if (!gInventory.getObject(id)) return;
    // Outside this window's folder: the main window shows it.
    if (mHome.notNull() && !within(id, mHome)) { revealInMain(id, true); return; }
    // Made here, on New or Favorites: the tab stays. It is picked out in the
    // list when it is there, and otherwise you are told where it went.
    if (madeHere.erase(id) && (mView == View::New || mView == View::Favorites))
    {
        mCurrent = mAnchor = id;
        mChosen.clear();
        // Favorite folders open where they are: open the ones it is inside.
        if (opensInPlace(mView, !mWords.empty()))
            for (const auto& [folder, name] : trail(id))
                if (mOpen.insert(folder).second)
                    if (auto* category = gInventory.getCategory(folder)) category->fetch();
        rebuild(LLFrameTimer::getElapsedSeconds());
        if (const S32 index = find(id); index >= 0)
            mScrollTarget = llmax(0.f, mLayout.at(index).top - F32(mList.getHeight() / 3));
        else if (const auto* made = gInventory.getObject(id))
            if (const auto* parent = gInventory.getCategory(made->getParentUUID()))
                said(made->getName() + " is in " + parent->getName());
        return;
    }
    setView(View::All);
    if (!mQuery.empty()) { mSearch->setText(std::string()); mQuery.clear(); }
    mWords.clear();
    if (mWide)
    {
        const LLUUID parent = gInventory.getObject(id)->getParentUUID();
        enter(id != home() && parent.notNull() ? parent : home());
    }
    for (const auto& [folder, name] : trail(id))
        if (mOpen.insert(folder).second)
            if (auto* category = gInventory.getCategory(folder)) category->fetch();
    if (within(id, gInventory.getLibraryRootFolderID())) mOpen.insert(gInventory.getLibraryRootFolderID());
    mCurrent = mAnchor = id;
    mChosen.clear();
    rebuild(LLFrameTimer::getElapsedSeconds());
    if (const S32 index = find(id); index >= 0)
        mScrollTarget = llmax(0.f, mLayout.at(index).top - F32(mList.getHeight() / 3));
}

void LLFloaterAeloInventoryFlow::setQuery(const std::string& text)
{
    mQuery = text;
    mWords = AeloInventoryList::words(utf8str_tolower(text));
    mScrollTarget = 0.f;
    mScroll.snap(0.f);
    mMenu.clear();
    mDirty = true;
    mNextRows = 0.;
}

void LLFloaterAeloInventoryFlow::setView(View view)
{
    // A local gallery is separate from inventory queries, selection and drop
    // targets. Leave the previous search and folder intact for the return trip.
    if (view == View::Photos)
    {
        if (!mPhotos)
        {
            mPhotos = AeloPhotoVault::createPanel(AeloInventoryFrame::content(getLocalRect(), getHeaderHeight()));
            if (!mPhotos) return;
            addChild(mPhotos);
        }
        if (mView != view) mBeforePhotos = mView;
        mView = view;
        mAsk = Ask::None;
        mGiveTo.setNull();
        mPending.setNull();
        mPressed.setNull();
        mHovered.setNull();
        mDrop.setNull();
        mMenu.clear();
        mHits.clear();
        mCrumbs.clear();
        clearScrollBars();
        mList.set(0, 0, 0, 0);
        mTreeBox.set(0, 0, 0, 0);
        mSearch->setVisible(false);
        mAnswer->setVisible(false);
        mPhotos->setVisible(true);
        mPhotos->setFocus(true);
        return;
    }
    const bool resume = mView == View::Photos && view == mBeforePhotos;
    if (mView == View::Photos)
    {
        mPhotos->setFocus(false);
        mPhotos->setVisible(false);
        mSearch->setVisible(true);
        mHits.clear();
        setFocus(true);
    }
    if (mView != view) mFade.snap(0.f);
    mView = view;
    if (!resume)
    {
        mScrollTarget = 0.f;
        mScroll.snap(0.f);
    }
    mDirty = true;
    mNextRows = 0.;
}

// Goes into a folder while browsing. `following` a drag keeps what is chosen.
void LLFloaterAeloInventoryFlow::enter(const LLUUID& folder, bool following)
{
    if (!gInventory.getCategory(folder)) return;
    mScrollTarget = 0.f;
    const LLUUID before = here();
    if (folder == before && browsing()) return;
    mPlace = folder == home() ? LLUUID::null : folder;
    mView = View::All;
    if (!mQuery.empty()) { mSearch->setText(std::string()); mQuery.clear(); }
    mWords.clear();
    for (const auto& [up, name] : trail(folder)) mOpen.insert(up);
    if (auto* category = gInventory.getCategory(folder)) category->fetch();
    // Going up leaves you on the folder you came out of.
    const auto* came = gInventory.getCategory(before);
    mCurrent = mAnchor = came && before != folder && came->getParentUUID() == folder ? before : LLUUID::null;
    if (!following) mChosen.clear();
    mMenu.clear();
    mScroll.snap(0.f);
    mFade.snap(0.f);
    mTreeShow = true;
    mDirty = true;
    mNextRows = 0.;
    ++folderOpenSerial;
}

// Cards or the plain list. Cards need room, so a small window grows for them.
void LLFloaterAeloInventoryFlow::switchCards()
{
    const bool on = !mWide;
    gSavedSettings.setBOOL("AeloInventoryCards", on);
    mDirty = true;
    mNextRows = 0.;
    if (!on) return;
    const LLRect content = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight());
    const S32 needed = studioTheme() ? studioWideFrom : wideFrom;
    if (content.getWidth() >= needed && content.getHeight() >= cardsHeight) return;
    LLRect box(getRect());
    const LLRect space = gFloaterView->getSnapRect();
    if (content.getWidth() < needed)
        box.mRight = box.mLeft + llmin(space.getWidth(), box.getWidth() + needed - content.getWidth());
    if (content.getHeight() < cardsHeight)
        box.mBottom = box.mTop - llmin(space.getHeight(), box.getHeight() + cardsHeight - content.getHeight());
    setShape(box, true);
    gFloaterView->adjustToFitScreen(this, false);
}

void LLFloaterAeloInventoryFlow::closeFolders()
{
    mScrollTarget = 0.f;
    mDirty = true;
    if (grouped())
    {
        shut().clear();
        for (const auto& group : mGroupedIn) shut().insert(group.first);
        return;
    }
    mOpen.clear();
    if (flat() && !opensInPlace(mView, !mWords.empty()))
    {
        mSearch->setText(std::string());
        setQuery({});
        mView = View::All;
    }
}

void LLFloaterAeloInventoryFlow::toggle(const LLUUID& folder)
{
    // In Favorites a folder opens where it stands. A search result still leads to its place.
    const bool inPlace = opensInPlace(mView, !mWords.empty());
    if (mWide && !grouped() && !inPlace) { enter(folder); return; }
    if (flat() && !inPlace) { show(folder); return; }
    mCurrent = mAnchor = folder;
    if (grouped())
    {
        // These folders start open, so only the closed ones are remembered.
        if (shut().erase(folder) == 0) shut().insert(folder);
        else { ++folderOpenSerial; mReveal[folder].snap(0.f); }
        mDirty = true;
        mNextRows = 0.;
        return;
    }
    if (mOpen.erase(folder) == 0)
    {
        mOpen.insert(folder);
        ++folderOpenSerial;
        if (auto* category = gInventory.getCategory(folder)) category->fetch();
        mReveal[folder].snap(0.f);
    }
    mDirty = true;
    mNextRows = 0.;
}

void LLFloaterAeloInventoryFlow::step(S32 by)
{
    if (mRows.empty()) return;
    const S32 index = llclamp(find(mCurrent) + by, 0, S32(mRows.size()) - 1);
    mCurrent = mAnchor = mRows[size_t(index)].id;
    loadFully({mCurrent});
    mScrollTarget = mLayout.reveal(mScrollTarget, index, F32(mList.getHeight()));
}

void LLFloaterAeloInventoryFlow::mark(const LLUUID& id)
{
    if (mChosen.erase(id) == 0) mChosen.insert(id);
    mCurrent = mAnchor = id;
    mSaid.clear();
}

void LLFloaterAeloInventoryFlow::press(const LLUUID& id, MASK mask)
{
    const S32 index = find(id);
    if (index < 0) return;
    if (mask & MASK_CONTROL) { mark(id); return; }
    if (mask & MASK_SHIFT)
        if (const S32 from = find(mAnchor); from >= 0)
        {
            const auto [first, last] = AeloInventoryList::span(from, index);
            for (S32 i = first; i <= last; ++i) mChosen.insert(mRows[size_t(i)].id);
            mCurrent = id;
            loadFully(acting(id));
            return;
        }
    mChosen.clear();
    mSaid.clear();
    if (mRows[size_t(index)].folder) toggle(id);
    else mCurrent = mAnchor = id;
}

uuid_vec_t LLFloaterAeloInventoryFlow::acting(const LLUUID& id) const
{
    if (mChosen.count(id)) return uuid_vec_t(mChosen.begin(), mChosen.end());
    return {id};
}

std::string LLFloaterAeloInventoryFlow::naming(const uuid_vec_t& ids) const
{
    if (ids.size() == 1)
        if (const auto* object = gInventory.getObject(ids.front())) return object->getName();
    return AeloPayNote::grouped(S32(ids.size())) + " things";
}

void LLFloaterAeloInventoryFlow::said(const std::string& text, std::function<void()> undo)
{
    mSaid = text;
    mUndo = std::move(undo);
    mSaidUntil = LLFrameTimer::getElapsedSeconds() + (mUndo ? 10. : 5.);
    mAsk = Ask::None;
    mChosen.clear();
    mDirty = true;
}

// ---------------------------------------------------------------- doing things

// Something is held over a folder, or let go there. The folder's own rules
// decide. What really moved can be put back with Undo.
bool LLFloaterAeloInventoryFlow::offer(const LLUUID& folder, MASK mask, bool drop, EDragAndDropType type, void* cargo, EAcceptance* accept, std::string& tip)
{
    auto* rulebook = bridge(folder);
    if (!rulebook) return false;
    const LLUUID id = drop && type != DAD_PERSON && cargo ? static_cast<LLInventoryObject*>(cargo)->getUUID() : LLUUID::null;
    const auto* object = id.notNull() ? gInventory.getObject(id) : nullptr;
    const LLUUID from = object ? object->getParentUUID() : LLUUID::null;
    if (!rulebook->dragOrDrop(mask, drop, type, cargo, tip)) return false;
    *accept = ACCEPT_YES_MULTI;
    if (from.notNull() && from != folder)
        if (const auto* now = gInventory.getObject(id); now && now->getParentUUID() == folder) moved(id, from, folder);
    if (drop) mDirty = true;
    return true;
}

// Several things let go together arrive one by one, and are undone together.
void LLFloaterAeloInventoryFlow::moved(const LLUUID& id, const LLUUID& from, const LLUUID& folder)
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (folder != mMovedTo || now - mMovedAt > .5) mMoved.clear();
    mMovedTo = folder;
    mMovedAt = now;
    mMoved.emplace_back(id, from);
    const auto* target = gInventory.getCategory(folder);
    const auto undo = putBack(mMoved);
    const std::string where = folder == root() || !target ? std::string("All folders") : target->getName();
    said((mMoved.size() == 1 ? naming({id}) : AeloPayNote::grouped(S32(mMoved.size())) + " things") + " moved to " + where, undo);
}

// Undo for clothes: whatever was on at this moment goes back on.
std::function<void()> LLFloaterAeloInventoryFlow::wornNow() const
{
    return [before = worn()]
    {
        const auto now = worn();
        const std::set<LLUUID> then(before.begin(), before.end()), here(now.begin(), now.end());
        uuid_vec_t off, on;
        for (const auto& id : now)
            if (const auto* item = gInventory.getItem(id); item && !then.count(id) && item->getType() != LLAssetType::AT_BODYPART) off.push_back(id);
        for (const auto& id : before) if (!here.count(id) && gInventory.getItem(id)) on.push_back(id);
        if (!off.empty()) LLAppearanceMgr::instance().removeItemsFromAvatar(off);
        if (!on.empty()) LLAppearanceMgr::instance().wearItemsOnAvatar(on, true, false);
    };
}

std::string LLFloaterAeloInventoryFlow::verb(const LLUUID& id) const
{
    const auto* item = gInventory.getItem(id);
    if (!item) return {};
    const auto type = item->getType();
    if (wearable(type)) return get_is_item_worn(item) ? (type == LLAssetType::AT_BODYPART ? "" : "Take off") : "Wear";
    switch (type)
    {
        case LLAssetType::AT_LANDMARK: return "Teleport";
        case LLAssetType::AT_NOTECARD: return "Read";
        case LLAssetType::AT_TEXTURE: return "View";
        case LLAssetType::AT_GESTURE: return "Play";
        default: return "Open";
    }
}

void LLFloaterAeloInventoryFlow::act(const LLUUID& id)
{
    const auto* item = gInventory.getItem(id);
    if (!item) return;
    const auto what = verb(id);
    if (binned(id)) return;
    if (what == "Wear") wear({id}, true);
    else if (what == "Take off") takeOff({id});
    else if (what == "Teleport")
    {
        gAgent.teleportViaLandmark(item->getAssetUUID());
        said("Teleporting to " + item->getName());
    }
    else if (what == "Play")
    {
        auto& gestures = LLGestureMgr::instance();
        if (!gestures.isGestureActive(real(id))) gestures.activateGesture(real(id));
        gestures.playGesture(real(id));
        said("Playing " + item->getName());
    }
    else if (!what.empty()) LLInvFVBridgeAction::doAction(item->getType(), id, &gInventory);
}

// A double-click. Preferences say what it does for each kind of thing.
void LLFloaterAeloInventoryFlow::activate(const LLUUID& id, MASK mask)
{
    const auto* item = gInventory.getItem(id);
    if ((mask & MASK_CONTROL) || binned(id)) return;
    if (item && mask == MASK_NONE && wearable(item->getType()) && get_is_item_worn(item) && RPInventory::activationWears(id, mask))
    {
        // It is already on, so it comes off. A body part is only ever replaced.
        if (item->getType() != LLAssetType::AT_BODYPART) takeOff({id});
        return;
    }
    if (RPInventory::activateItem(id, mask, acting(id))) return;
    static LLCachedControl<U32> folders(gSavedSettings, "MultiModeDoubleClickFolder", 0);
    if (item) act(id);
    else if (mask == MASK_NONE && folders == 1)
    {
        toggle(id); // back to how it was before the first click
        openWindow(id, this);
    }
}

void LLFloaterAeloInventoryFlow::wear(const uuid_vec_t& ids, bool replace)
{
    const auto undo = wornNow();
    uuid_vec_t items;
    S32 folders = 0;
    for (const auto& id : ids)
    {
        if (auto* folder = gInventory.getCategory(id))
        {
            LLAppearanceMgr::instance().wearInventoryCategory(folder, false, !replace || folders > 0);
            ++folders;
        }
        else if (const auto* item = gInventory.getItem(id); item && wearable(item->getType()) && !get_is_item_worn(item)) items.push_back(real(id));
    }
    if (items.size() == 1 && replace) LLAppearanceMgr::instance().wearItemOnAvatar(items.front(), true, true);
    else if (!items.empty()) LLAppearanceMgr::instance().wearItemsOnAvatar(items, true, false);
    if (items.empty() && folders == 0) said(naming(ids) + " can't be worn");
    else said(naming(ids) + (replace ? " is going on" : " added to what you're wearing"), undo);
}

void LLFloaterAeloInventoryFlow::takeOff(const uuid_vec_t& ids)
{
    const auto undo = wornNow();
    uuid_vec_t items;
    for (const auto& id : ids)
    {
        if (gInventory.getCategory(id)) LLAppearanceMgr::instance().takeOffOutfit(id);
        else items.push_back(real(id));
    }
    if (!items.empty()) LLAppearanceMgr::instance().removeItemsFromAvatar(items);
    said(naming(ids) + " is off", undo);
}

void LLFloaterAeloInventoryFlow::bin(const uuid_vec_t& ids)
{
    if (std::any_of(ids.begin(), ids.end(), [](const LLUUID& id) { return depth_nesting_in_marketplace(id) >= 0; }))
    {
        askMarket(ids, true, [ids](auto& self)
        {
            S32 count = 0;
            for (const auto& id : ids)
                if (auto* rulebook = rulesFor(id); rulebook && rulebook->isItemRemovable()) { gInventory.removeObject(id); ++count; }
            gInventory.notifyObservers();
            self.said(count > 0 ? AeloPayNote::grouped(count) + (count == 1 ? " thing" : " things") + " put in the trash" : self.naming(ids) + " can't go in the trash");
        });
        return;
    }
    uuid_vec_t forever, wearing;
    std::vector<std::pair<LLUUID, LLUUID>> gone; // what, and where it was
    for (const auto& id : ids)
    {
        const auto* object = gInventory.getObject(id);
        if (!object) continue;
        if (binned(id)) forever.push_back(id);
        else if (canBin(id)) gone.emplace_back(id, object->getParentUUID());
        else if (movable(id) && !wornIn(id).empty()) wearing.push_back(id);
    }
    if (!forever.empty() && gone.empty())
    {
        LLNotificationsUtil::add("PurgeSelectedItems", LLSD().with("COUNT", S32(forever.size())), LLSD(),
            [forever](const LLSD& notice, const LLSD& response)
            {
                if (LLNotificationsUtil::getSelectedOption(notice, response) != 0) return false;
                for (const auto& id : forever) if (binned(id)) remove_inventory_object(id, nullptr);
                gInventory.notifyObservers();
                return false;
            });
        return;
    }
    if (!wearing.empty()) binWorn(wearing);
    if (gone.empty())
    {
        if (wearing.empty()) said(naming(ids) + " can't go in the trash");
        return;
    }
    const std::string name = gone.size() == 1 ? naming({gone.front().first}) : naming(uuid_vec_t(gone.size()));
    for (const auto& [id, parent] : gone) gInventory.removeObject(id);
    gInventory.notifyObservers();
    const size_t kept = ids.size() - gone.size();
    said(name + " put in the trash" + (kept > 0 ? ". " + AeloPayNote::grouped(S32(kept)) + " had to stay" : ""), [gone]
    {
        for (const auto& [id, parent] : gone)
        {
            if (!gInventory.getCategory(parent)) continue;
            if (auto* folder = gInventory.getCategory(id)) gInventory.changeCategoryParent(folder, parent, false);
            else if (auto* item = gInventory.getItem(id)) gInventory.changeItemParent(item, parent, false);
        }
        gInventory.notifyObservers();
    });
}

// Things you're wearing come off first, then go in the bin.
void LLFloaterAeloInventoryFlow::binWorn(const uuid_vec_t& ids)
{
    uuid_vec_t off;
    for (const auto& id : ids)
        for (const auto& thing : wornIn(id))
        {
            if (gInventory.getItem(thing)->getType() == LLAssetType::AT_BODYPART) { LLNotificationsUtil::add("CantDeleteRequiredClothing"); return; }
            off.push_back(thing);
        }
    const auto handle = getDerivedHandle<LLFloaterAeloInventoryFlow>();
    LLNotificationsUtil::add("DeleteWornItems", LLSD(), LLSD(), [ids, off, handle](const LLSD& notice, const LLSD& response)
    {
        if (LLNotificationsUtil::getSelectedOption(notice, response) != 0) return false;
        LLAppearanceMgr::instance().removeItemsFromAvatar(off, [ids, handle]
        {
            for (const auto& id : ids) if (gInventory.getObject(id)) gInventory.removeObject(id);
            gInventory.notifyObservers();
            if (auto* self = handle.get()) self->said(self->naming(ids) + " taken off and put in the trash");
        });
        return false;
    });
}

void LLFloaterAeloInventoryFlow::move(const uuid_vec_t& ids, const LLUUID& folder)
{
    const auto* target = gInventory.getCategory(folder);
    if (!target || !takesThings(folder)) return;
    std::vector<std::pair<LLUUID, LLUUID>> moved;
    for (const auto& id : ids)
    {
        const auto* object = gInventory.getObject(id);
        if (!object || !movable(id) || object->getParentUUID() == folder || within(folder, id)) continue;
        moved.emplace_back(id, object->getParentUUID());
    }
    auto there = moved;
    for (auto& [id, to] : there) to = folder;
    putBack(there)();
    mRecent.erase(std::remove(mRecent.begin(), mRecent.end(), folder), mRecent.end());
    mRecent.insert(mRecent.begin(), folder);
    if (mRecent.size() > 4) mRecent.resize(4);
    const auto undo = putBack(moved);
    if (moved.empty()) { said(naming(ids) + " can't be moved there"); return; }
    said((moved.size() == 1 ? naming({moved.front().first}) : AeloPayNote::grouped(S32(moved.size())) + " things") + " moved to " + target->getName(), undo);
}

void LLFloaterAeloInventoryFlow::give(const uuid_vec_t& ids, const LLUUID& person, const std::string& name)
{
    S32 given = 0;
    for (const auto& id : ids)
    {
        if (const auto* folder = gInventory.getCategory(id)) given += LLGiveInventory::doGiveInventoryCategory(person, folder) ? 1 : 0;
        else if (const auto* item = gInventory.getItem(id)) given += LLGiveInventory::doGiveInventoryItem(person, item) ? 1 : 0;
    }
    const auto what = naming(ids);
    if (given > 0) said(what + " offered to " + name);
    else { mAsk = Ask::None; mChosen.clear(); } // the viewer has asked or explained already
}

void LLFloaterAeloInventoryFlow::rename(const LLUUID& id, const std::string& name)
{
    const auto* object = gInventory.getObject(id);
    if (!object || name.empty() || name == object->getName() || !canRename(id)) return;
    const std::string before = object->getName();
    const auto apply = [](const LLUUID& what, const std::string& to)
    {
        if (gInventory.getCategory(what)) { rename_category(&gInventory, what, to); return; }
        if (!gInventory.getItem(what)) return;
        LLSD updates;
        updates["name"] = to;
        update_inventory_item(what, updates, nullptr);
    };
    apply(id, name);
    said("Renamed to " + name, [id, before, apply] { apply(id, before); });
}

void LLFloaterAeloInventoryFlow::copy(const uuid_vec_t& ids, bool cut)
{
    auto& clipboard = LLClipboard::instance();
    clipboard.reset();
    clipboard.setCutMode(cut);
    uuid_vec_t taken;
    for (const auto& id : ids)
        if ((!cut || movable(id) || depth_nesting_in_marketplace(id) > 0) && clipboard.addToClipboard(id)) taken.push_back(id);
    said(taken.empty() ? naming(ids) + " can't be moved" : naming(taken) + (cut ? " ready to move. Paste it in a folder" : " copied"));
}

// ---------------------------------------------------------------- questions

void LLFloaterAeloInventoryFlow::ask(Ask what, const uuid_vec_t& ids)
{
    mAsk = what;
    mAskIds = ids;
    mAskText.clear();
    mMenu.clear();
    mSaid.clear();
    if (what == Ask::Rename)
        if (const auto* object = gInventory.getObject(ids.front())) mAskText = object->getName();
    mAnswer->setText(mAskText);
    mAnswer->setLabel(what == Ask::Move ? "Move " + naming(ids) + " to which folder?" : what == Ask::Give ? "Share " + naming(ids) + " with who?" :
        what == Ask::Rename ? std::string("New name") : std::string("Name the new folder"));
    findPlaces();
    mAnswer->setVisible(true);
    mAnswer->setFocus(true);
    mAnswer->selectAll();
}

void LLFloaterAeloInventoryFlow::answer()
{
    const auto what = mAsk;
    std::string text = mAnswer->getText();
    LLStringUtil::trim(text);
    if (what == Ask::Move || what == Ask::Give)
    {
        // Enter takes the first one only when you have typed who or where.
        if (!text.empty() && !mPlaces.empty()) { const auto go = mPlaces.front().go; go(); }
        return;
    }
    mAsk = Ask::None;
    setFocus(true);
    if (text.empty() || mAskIds.empty()) return;
    if (what == Ask::Rename) rename(mAskIds.front(), text);
    if (what == Ask::NewFolder)
    {
        const auto handle = getDerivedHandle<LLFloaterAeloInventoryFlow>();
        gInventory.createNewCategory(mAskIds.front(), LLFolderType::FT_NONE, text, [handle](const LLUUID& made)
        {
            gInventory.notifyObservers();
            if (auto* self = handle.get()) { madeHere.insert(made); self->mPending = made; self->mDirty = true; }
        });
        said(text + " made");
    }
}

void LLFloaterAeloInventoryFlow::findPlaces()
{
    mPlaces.clear();
    const auto words = AeloInventoryList::words(utf8str_tolower(mAskText));
    if (mAsk == Ask::Give)
    {
        LLAvatarTracker::buddy_map_t friends;
        LLAvatarTracker::instance().copyBuddyList(friends);
        std::vector<std::pair<bool, std::pair<std::string, LLUUID>>> people;
        for (const auto& [id, relation] : friends)
        {
            LLAvatarName name;
            if (!LLAvatarNameCache::get(id, &name)) continue;
            if (AeloInventoryList::matched(utf8str_tolower(name.getCompleteName()), words) != (1u << words.size()) - 1u) continue;
            people.push_back({!(relation && relation->isOnline()), {name.getDisplayName(), id}});
        }
        std::sort(people.begin(), people.end());
        for (const auto& [away, person] : people)
        {
            if (mPlaces.size() >= 4) break;
            mPlaces.push_back({person.first, away ? "" : "Online", [this, person = person] { give(uuid_vec_t(mAskIds), person.second, person.first); }});
        }
        mPlaces.push_back({"Someone else\xE2\x80\xA6", "Find a person", [this]
        {
            const auto handle = getDerivedHandle<LLFloaterAeloInventoryFlow>();
            LLFloaterAvatarPicker::show([handle, ids = mAskIds](const uuid_vec_t& people, const std::vector<LLAvatarName>& names)
            {
                auto* self = handle.get();
                if (self && !people.empty() && !names.empty()) self->give(ids, people.front(), names.front().getDisplayName());
            }, false, true, true, getName());
        }});
    }
    if (mAsk == Ask::Move)
    {
        const auto add = [this](const LLUUID& id)
        {
            if (mPlaces.size() >= 5 || !takesThings(id)) return;
            for (const auto& moving : mAskIds) if (within(id, moving)) return;
            mPlaces.push_back({gInventory.getCategory(id)->getName(), pathOf(id), [this, id] { move(uuid_vec_t(mAskIds), id); }});
        };
        if (words.empty())
        {
            for (const auto& id : mRecent) add(id);
            for (const auto type : {LLFolderType::FT_CLOTHING, LLFolderType::FT_OBJECT, LLFolderType::FT_BODYPART, LLFolderType::FT_LANDMARK, LLFolderType::FT_NOTECARD})
                if (const LLUUID id = system(type); std::find(mRecent.begin(), mRecent.end(), id) == mRecent.end()) add(id);
        }
        else
            for (const int i : AeloInventoryList::search(shared().index.entries, words, 400))
                if (shared().index.entries[size_t(i)].folder) add(shared().index.ids[size_t(i)]);
    }
}

// ---------------------------------------------------------------- menus

void LLFloaterAeloInventoryFlow::openMenu(std::vector<Choice> choices, S32 x, S32 y)
{
    constexpr S32 width = 214, line = 26;
    const LLRect body = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight());
    const S32 height = S32(choices.size()) * line + 10;
    const S32 left = llclamp(x, body.mLeft + 6, llmax(body.mLeft + 6, body.mRight - width - 6));
    const S32 top = llclamp(y, llmin(body.mTop - 6, body.mBottom + height + 6), body.mTop - 6);
    mMenu = std::move(choices);
    mMenuBox.set(left, top, left + width, top - height);
    mMenuFade.snap(AeloMotion::reduced() ? 1.f : 0.f);
}

void LLFloaterAeloInventoryFlow::openNewMenu(const LLUUID& into, S32 x, S32 y)
{
    // A folder window makes new things in its folder.
    const LLUUID folder = into.notNull() ? into : browsing() && mPlace.notNull() && takesThings(mPlace) ? mPlace : mHome;
    if (mHome.notNull() && !takesThings(folder)) return;
    const LLUUID inside = folder.notNull() ? folder : root();
    std::vector<Choice> menu{{"New folder", [this, inside] { ask(Ask::NewFolder, {inside}); }}};
    const auto add = [&menu, folder](const char* label, const char* type, bool line = false)
    {
        menu.push_back({label, [folder, type]
        {
            menu_create_inventory_item(nullptr, folder, LLSD(type));
        }, line});
    };
    add("New notecard", "notecard", true);
    add("New script", "lsl");
    add("New gesture", "gesture");
    add("New material", "material");
    const auto kinds = [this, folder, x, y](std::vector<std::pair<const char*, const char*>> all)
    {
        std::vector<Choice> choices;
        const auto handle = getDerivedHandle<LLFloaterAeloInventoryFlow>();
        for (const auto& [label, type] : all)
            choices.push_back({label, [folder, type = type, handle]
            {
                menu_create_inventory_item(nullptr, folder, LLSD(type), LLUUID::null, [handle](const LLUUID& made)
                {
                    if (auto* self = handle.get()) { madeHere.insert(made); self->mPending = made; self->mDirty = true; }
                });
            }});
        openMenu(std::move(choices), x, y);
    };
    menu.push_back({"New clothing\xE2\x80\xA6", [kinds] { kinds({{"Shirt", "shirt"}, {"Trousers", "pants"}, {"Shoes", "shoes"}, {"Socks", "socks"},
        {"Jacket", "jacket"}, {"Skirt", "skirt"}, {"Gloves", "gloves"}, {"Undershirt", "undershirt"}, {"Underpants", "underpants"},
        {"Alpha mask", "alpha"}, {"Tattoo", "tattoo"}, {"Universal", "universal"}, {"Physics", "physics"}}); }, true});
    menu.push_back({"New body part\xE2\x80\xA6", [kinds] { kinds({{"Shape", "shape"}, {"Skin", "skin"}, {"Hair", "hair"}, {"Eyes", "eyes"}}); }});
    menu.push_back({"New sky or water\xE2\x80\xA6", [kinds] { kinds({{"Sky", "sky"}, {"Water", "water"}, {"Day cycle", "daycycle"}}); }});
    openMenu(std::move(menu), x, y);
}

void LLFloaterAeloInventoryFlow::sortNewestFirst(bool newest)
{
    gSavedSettings.setBOOL("AeloInventoryNewest", newest);
    mDirty = true;
    mNextRows = 0.;
}

void LLFloaterAeloInventoryFlow::openWindowMenu(S32 x, S32 y)
{
    // The sorting options. One that is on shows a tick, and each takes effect at once.
    const auto how = sorting();
    const auto flip = [this](const char* setting)
    {
        gSavedSettings.setBOOL(setting, !gSavedSettings.getBOOL(setting));
        mDirty = true;
        mNextRows = 0.;
    };
    std::vector<Choice> menu;
    menu.push_back({ticked("Sort by name", !how.newest), [this] { sortNewestFirst(false); }});
    menu.push_back({ticked("Sort newest first", how.newest), [this] { sortNewestFirst(true); }});
    menu.push_back({ticked("Standard folders on top", how.standardTop), [flip] { flip("AeloInventoryStandardTop"); }});
    menu.push_back({ticked("Keep folders by name", how.foldersByName), [flip] { flip("AeloInventoryFoldersByName"); }});
    const bool letters = gSavedSettings.getBOOL("AeloInventoryRights");
    menu.push_back({letters ? "Hide permissions (C M T)" : "Show permissions (C M T)", [letters]
    {
        gSavedSettings.setBOOL("AeloInventoryRights", !letters);
    }, true});
    menu.push_back({mWide ? "Show as a plain list" : "Show folders as cards", [this] { switchCards(); }, true});
    const bool along = gSavedSettings.getBOOL("AeloInventoryFollow");
    if (mWide) menu.push_back({along ? "Stay here while I drag" : "Follow my drag", [along] { gSavedSettings.setBOOL("AeloInventoryFollow", !along); }});
    menu.push_back({"Close all folders", [this] { mOpen.clear(); mDirty = true; mScrollTarget = 0.f; }});
    menu.push_back({"New inventory window", [this] { openWindow(LLUUID::null, this); }, true});
    if (mHome.notNull()) menu.push_back({"Show this folder in Inventory", [id = mHome] { revealInMain(id, true); }});
    if (!mFresh.empty()) menu.push_back({"Clear New", [] { AeloArrivals::clear(); }});
    menu.push_back({"Tidy up loose things", [] { LLFloaterReg::showInstance("aelo_inventory_sort"); }, true});
    menu.push_back({"Wearable favorites window", [] { LLFloaterReg::showInstance("aelo_wear_favorites"); }});
    menu.push_back({"Empty the trash", [] { gInventory.emptyFolderType("ConfirmEmptyTrash", LLFolderType::FT_TRASH); }});
    menu.push_back({"Outfits", [] { LLFloaterReg::showInstance("appearance"); }, true});
    menu.push_back({"Marketplace listings", [] { LLFloaterReg::showInstance("marketplace_listings"); }});
    openMenu(std::move(menu), x, y);
}

// The full list of things an inventory can do: menu_inventory.xml, with the
// entries chosen by the same rules for every kind of thing.
void LLFloaterAeloInventoryFlow::openItemMenu(const LLUUID& id, S32 x, S32 y)
{
    const auto* object = gInventory.getObject(id);
    if (!object || !LLMenuGL::sMenuContainer) return;
    if (auto* old = mFull.get()) { old->setVisible(false); old->die(); }
    mMenu.clear();
    const auto ids = acting(id);
    const bool one = ids.size() == 1;
    const bool folder = gInventory.getCategory(id) != nullptr;
    const LLUUID into = folder ? id : object->getParentUUID(); // new things, uploads and pastes
    const auto handle = getDerivedHandle<LLFloaterAeloInventoryFlow>();
    const auto with = [handle](std::function<void(LLFloaterAeloInventoryFlow&, const std::string&)> go)
    {
        return [handle, go = std::move(go)](LLUICtrl*, const LLSD& what)
        {
            if (auto* self = handle.get()) go(*self, what.asString());
        };
    };

    LLUICtrl::CommitCallbackRegistry::ScopedRegistrar commit;
    LLUICtrl::EnableCallbackRegistry::ScopedRegistrar enable;
    commit.add("Inventory.DoToSelected", with([ids, id](auto& self, const std::string& what) { self.choose(ids, id, what); }));
    commit.add("Inventory.Share", with([ids](auto& self, const std::string&) { self.ask(Ask::Give, ids); }));
    commit.add("Inventory.DoCreate", with([into](auto& self, const std::string& type) { self.create(into, type); }));
    commit.add("Inventory.AttachObject", with([ids](auto& self, const std::string& point)
    {
        const auto undo = self.wornNow();
        LLViewerAttachMenu::attachObjects(ids, point);
        self.said(self.naming(ids) + " is going on", undo);
    }));
    commit.add("Inventory.BeginIMSession", with([ids](auto& self, const std::string&) { self.talk(ids); }));
    commit.add("Inventory.OpenNewFolderWindow", with([id](auto& self, const std::string&) { openWindow(id, &self); }));
    commit.add("Inventory.EmptyTrash", [](LLUICtrl*, const LLSD&) { gInventory.emptyFolderType("ConfirmEmptyTrash", LLFolderType::FT_TRASH); });
    commit.add("Inventory.EmptyLostAndFound", [](LLUICtrl*, const LLSD&) { gInventory.emptyFolderType("ConfirmEmptyLostAndFound", LLFolderType::FT_LOST_AND_FOUND); });
    commit.add("Inventory.FileUploadLocation", [into](LLUICtrl*, const LLSD& what) { LLInventoryAction::fileUploadLocation(into, what.asString()); });
    enable.add("Inventory.FileUploadLocation.Check", [into](LLUICtrl*, const LLSD& what) { return LLInventoryAction::isFileUploadLocation(into, what.asString()); });
    enable.add("Inventory.EnvironmentEnabled", [](LLUICtrl*, const LLSD&) { return LLEnvironment::instance().isInventoryEnabled(); });
    enable.add("Inventory.MaterialsEnabled", [](LLUICtrl*, const LLSD&) { return !gAgent.getRegionCapability("UpdateMaterialAgentInventory").empty() &&
        !gAgent.getRegionCapability("UpdateMaterialTaskInventory").empty(); });

    auto* menu = LLUICtrlFactory::getInstance()->createFromFile<LLMenuGL>("menu_inventory.xml", LLMenuGL::sMenuContainer,
        LLMenuHolderGL::child_registry_t::instance());
    if (!menu) return;
    mFull = menu->getHandle();
    for (auto* entry : *menu->getChildList())
    {
        entry->setVisible(false);
        entry->pushVisible(true);
        entry->setEnabled(true);
    }
    // The thing under the mouse comes first, and each other one narrows the list.
    uuid_vec_t ordered{id};
    for (const auto& each : ids) if (each != id) ordered.push_back(each);
    U32 flags = FIRST_SELECTED_ITEM;
    S32 known = 0;
    for (const auto& each : ordered)
        if (auto* rulebook = rulesFor(each))
        {
            rulebook->buildContextMenu(*menu, flags | (one ? 0 : ITEM_IN_MULTI_SELECTION));
            flags = 0;
            ++known;
        }
    if (known == 0) { menu->die(); return; }

    const auto entry = [menu](const char* name, bool shown, const char* label = nullptr)
    {
        auto* item = menu->findChild<LLMenuItemGL>(name);
        if (!item) return;
        item->setVisible(shown);
        if (shown) item->setEnabled(true);
        if (label) item->setLabel(std::string(label));
    };
    const auto off = [menu](const char* name) { if (auto* item = menu->findChild<LLMenuItemGL>(name)) item->setEnabled(false); };
    if (!one)
    {
        uuid_vec_t wearables;
        for (const auto& each : ids) if (gInventory.getItem(each)) wearables.push_back(each);
        if (wearables.size() == ids.size() && !LLAppearanceMgr::instance().canAddWearables(ids, false))
            for (const char* name : {"Wearable And Object Wear", "Wearable Add", "Attach To", "Attach To HUD"}) off(name);
        if (!is_only_items_selected(ids) && !is_only_cats_selected(ids)) off("New folder from selected");
    }
    // What this inventory does that the old list could not.
    const LLUUID inside = object->getParentUUID();
    const bool away = flat() || grouped();
    entry("Show in Main Panel", one && !binned(id) && (away || mHome.notNull()), away ? "Show in its folder" : "Show in the main window");
    entry("Aelo Folder Window", one && !folder && !binned(id) && inside.notNull() && inside != root() && inside != mHome);
    bool moves = !ids.empty();
    for (const auto& each : ids) moves = moves && movable(each) && !binned(each);
    entry("Aelo Move", moves);

    menu->updateParent(LLMenuGL::sMenuContainer);
    LLMenuGL::showPopup(this, menu, x, y);
}

// The rules for one thing: what it can do and how that is done. Kept for good,
// as a question asked by one of them can be answered much later.
LLInvFVBridge* LLFloaterAeloInventoryFlow::rulesFor(const LLUUID& id)
{
    if (gInventory.getCategory(id)) return bridge(id);
    const auto* item = gInventory.getItem(id);
    auto* panel = rules();
    auto* view = panel ? panel->getRootFolder() : nullptr;
    if (!item || !view) return nullptr;
    using Kind = std::tuple<LLUUID, S32, S32>; // a broken link can turn into a working one
    static auto& made = *new std::map<Kind, LLPointer<LLInvFVBridge>>;
    auto& rulebook = made[Kind(id, S32(item->getType()), S32(item->getActualType()))];
    if (rulebook.isNull())
        rulebook = LLInvFVBridge::createBridge(item->getType(), item->getActualType(), item->getInventoryType(), panel,
            static_cast<LLFolderViewModelInventory*>(view->getFolderViewModel()), view, id, item->getFlags());
    return rulebook.get();
}

// Listings on the Marketplace are asked about first, and their state is read
// again after a change.
void LLFloaterAeloInventoryFlow::askMarket(const uuid_vec_t& ids, bool removes, std::function<void(LLFloaterAeloInventoryFlow&)> go)
{
    auto& market = LLMarketplaceData::instance();
    const LLUUID listings = gInventory.getMarketplaceListingsUUID();
    std::set<LLUUID> touched;
    const char* question = nullptr;
    for (const auto& id : ids)
    {
        const auto* object = gInventory.getObject(id);
        if (!object || listings.isNull() || depth_nesting_in_marketplace(id) < 0) continue;
        touched.insert(id);
        touched.insert(object->getParentUUID());
        if (question) continue;
        if (market.isInActiveFolder(id) || market.isListedAndActive(id))
            question = removes && (market.isListed(id) || market.isVersionFolder(id)) ? "ConfirmMerchantUnlist" : "ConfirmMerchantActiveChange";
        else if (removes && market.isListed(id)) question = "ConfirmListingCutOrDelete";
    }
    touched.erase(listings);
    const auto handle = getDerivedHandle<LLFloaterAeloInventoryFlow>();
    const auto act = [handle, go, touched]
    {
        if (auto* self = handle.get()) go(*self);
        for (const auto& folder : touched) update_marketplace_category(folder);
    };
    if (!question) { act(); return; }
    LLNotificationsUtil::add(question, LLSD(), LLSD(), [act](const LLSD& notice, const LLSD& response)
    {
        if (LLNotificationsUtil::getSelectedOption(notice, response) == 0) act();
        return false;
    });
}

// One entry of the full menu.
void LLFloaterAeloInventoryFlow::choose(const uuid_vec_t& picked, const LLUUID& id, const std::string& what)
{
    uuid_vec_t ids; // some may have gone while the menu was open
    for (const auto& each : picked) if (gInventory.getObject(each)) ids.push_back(each);
    const auto* object = gInventory.getObject(id);
    if (ids.empty() || !object) return;
    const bool one = ids.size() == 1;
    const LLUUID into = gInventory.getCategory(id) ? id : object->getParentUUID();
    const auto each = [ids](const std::string& action)
    {
        for (const auto& one : ids) if (auto* rulebook = rulesFor(one)) rulebook->performAction(&gInventory, action);
    };

    if (what == "wear") wear(ids, true);
    else if (what == "wear_add") wear(ids, false);
    else if (what == "detach" || what == "take_off" || what == "removefromoutfit") takeOff(ids);
    else if (what == "replaceoutfit" || what == "addtooutfit")
    {
        const auto undo = wornNow();
        bool replace = what == "replaceoutfit";
        for (const auto& folder : ids)
            if (auto* rulebook = rulesFor(folder)) { rulebook->performAction(&gInventory, replace ? "replaceoutfit" : "addtooutfit"); replace = false; }
        said(naming(ids) + (what == "replaceoutfit" ? " is going on" : " added to what you're wearing"), undo);
    }
    else if (what == "delete") bin(ids);
    else if (what == "purge") bin(ids);
    else if (what == "restore") { each(what); said(naming(ids) + " is back"); }
    else if (what == "rename") askMarket({id}, false, [id](auto& self) { if (canRename(id)) self.ask(Ask::Rename, {id}); });
    else if (what == "cut") askMarket(ids, true, [ids](auto& self) { self.copy(ids, true); });
    else if (what == "copy") copy(ids, false);
    else if (what == "paste" || what == "paste_link")
    {
        if (auto* folder = bridge(into)) what == "paste" ? folder->pasteFromClipboard() : folder->pasteLinkFromClipboard();
        mDirty = true;
    }
    else if (what == "aelo_move") ask(Ask::Move, ids);
    else if (what == "aelo_folder_window") openWindow(object->getParentUUID(), this);
    else if (what == "show_in_main_panel") { if (flat() || grouped()) show(id); else revealInMain(id, true); }
    else if (what == "goto")
    {
        const LLUUID original = real(id);
        if (binned(original)) revealInMain(original, true); else show(original);
    }
    else if (what == "add_to_favorites" || what == "remove_from_favorites")
    {
        const bool on = what == "add_to_favorites";
        for (const auto& thing : ids) set_favorite(thing, on);
        said(naming(ids) + (on ? (one ? " is a favorite" : " are favorites") : (one ? " is no longer a favorite" : " are no longer favorites")),
            [ids, on] { for (const auto& thing : ids) set_favorite(thing, !on); });
    }
    else if (what == "thumbnail")
    {
        LLSD all;
        for (const auto& thing : ids) all.append(thing);
        LLFloaterReg::showInstance("change_item_thumbnail", all);
    }
    else if (what == "replace_links")
    {
        LLSD from;
        if (one && object->getType() != LLAssetType::AT_CATEGORY && object->getActualType() != LLAssetType::AT_LINK_FOLDER) from = id;
        LLFloaterReg::showInstance("linkreplace", from);
    }
    else if (what == "new_folder_from_selected")
    {
        for (const auto& thing : ids)
            if (gInventory.getObject(thing)->getParentUUID() != object->getParentUUID()) { LLNotificationsUtil::add("SameFolderRequired"); return; }
        LLNotificationsUtil::add("CreateSubfolder", LLSD().with("DESC", LLTrans::getString("New Folder")), LLSD(),
            [ids](const LLSD& notice, const LLSD& response)
            {
                if (LLNotificationsUtil::getSelectedOption(notice, response) != 0) return false;
                std::string name = response["message"].asString();
                LLInventoryObject::correctInventoryName(name);
                move_items_to_new_subfolder(ids, name.empty() ? LLTrans::getString("New Folder") : name);
                return false;
            });
    }
    else if (what == "ungroup_folder_items") { if (one) ungroup_folder_items(id); }
    else if (what == "copy_uuid" || what == "copy_folder_uuid") { each(what); said("ID copied"); }
    else if (what == "open" || what == "properties")
    {
        if (what == "open")
            for (const auto& thing : ids)
                if (depth_nesting_in_marketplace(thing) >= 0 && get_can_item_be_worn(thing)) { LLNotificationsUtil::add("AlertMerchantListingCannotWear"); return; }
        askMarket(what == "open" ? uuid_vec_t() : ids, false, [ids, what, each](auto&)
        {
            // Several open as tabs of one window.
            LLMultiFloater* tabs = nullptr;
            if (ids.size() > 1)
            {
                bool together = true;
                if (what == "open")
                    for (const auto& thing : ids) if (auto* rulebook = rulesFor(thing); !rulebook || !rulebook->isMultiPreviewAllowed()) together = false;
                if (together && what == "open") tabs = new LLMultiPreview();
                else if (together) tabs = new LLMultiItemProperties("item_properties");
            }
            if (tabs) { gFloaterView->addChild(tabs); LLFloater::setFloaterHost(tabs); }
            each(what);
            LLFloater::setFloaterHost(nullptr);
            if (tabs) tabs->openFloater(LLSD());
        });
    }
    else if (what == "save_selected_as")
    {
        (new LLDirPickerThread([ids](const std::vector<std::string>& places, const std::string&)
        {
            if (places.empty()) return;
            gSavedSettings.setString("TextureSaveLocation", places.front());
            auto* tabs = new LLMultiPreview();
            gFloaterView->addChild(tabs);
            LLFloater::setFloaterHost(tabs);
            std::map<std::string, S32> used; // two pictures of one name get a number
            for (const auto& id : ids)
            {
                auto* picture = dynamic_cast<LLTextureBridge*>(rulesFor(id));
                if (!picture) continue;
                const std::string name = picture->getName();
                if (const S32 times = used[name]++; times > 0) picture->setFileName(name + llformat("_%.3d", times));
                picture->performAction(&gInventory, "save_selected_as");
            }
            LLFloater::setFloaterHost(nullptr);
            tabs->openFloater(LLSD());
        }, std::string()))->getFile();
    }
    else if (what == "copy_to_marketplace_listings" && contains_nocopy_items(id))
    {
        LLNotificationsUtil::add("ConfirmCopyToMarketplace", LLSD(), LLSD(), [each](const LLSD& notice, const LLSD& response)
        {
            const S32 option = LLNotificationsUtil::getSelectedOption(notice, response);
            if (option == 0) each("copy_or_move_to_marketplace_listings");
            else if (option == 1) each("copy_to_marketplace_listings");
            return false;
        });
    }
    else each(what); // everything only that kind of thing can do
}

void LLFloaterAeloInventoryFlow::create(const LLUUID& folder, const std::string& type)
{
    if (type == "category") { ask(Ask::NewFolder, {folder}); return; }
    const auto handle = getDerivedHandle<LLFloaterAeloInventoryFlow>();
    menu_create_inventory_item(nullptr, folder, LLSD(type), LLUUID::null, [handle](const LLUUID& made)
    {
        gInventory.notifyObservers();
        if (auto* self = handle.get()) { madeHere.insert(made); self->mPending = made; self->mDirty = true; }
    });
}

// One conversation with the friends whose cards are chosen and who are online.
void LLFloaterAeloInventoryFlow::talk(const uuid_vec_t& ids)
{
    std::string title;
    uuid_vec_t people;
    const auto add = [&people](const LLUUID& person)
    {
        if (LLAvatarTracker::instance().isBuddyOnline(person) && std::find(people.begin(), people.end(), person) == people.end()) people.push_back(person);
    };
    for (const auto& id : ids)
    {
        if (const auto* folder = gInventory.getCategory(id))
        {
            title = folder->getName();
            LLUniqueBuddyCollector cards;
            LLInventoryModel::cat_array_t folders;
            LLInventoryModel::item_array_t items;
            gInventory.collectDescendentsIf(id, folders, items, LLInventoryModel::EXCLUDE_TRASH, cards);
            for (const auto& card : items) add(card->getCreatorUUID());
        }
        else if (const auto* card = gInventory.getItem(id); card && card->getInventoryType() == LLInventoryType::IT_CALLINGCARD) add(card->getCreatorUUID());
    }
    if (people.empty()) { said("None of them are online right now"); return; }
    if (title.empty()) title = LLTrans::getString("conference-title");
    const LLUUID session = gIMMgr->addSession(title, IM_SESSION_CONFERENCE_START, people.front(), people);
    if (session.notNull()) LLFloaterIMContainer::getInstance()->showConversation(session);
}

// ---------------------------------------------------------------- drawing

void LLFloaterAeloInventoryFlow::button(const LLRect& box, const std::string& label, S32 look, std::function<void()> click,
    const std::string& tip, F32 alpha)
{
    const auto c = inventoryColors(mIsoline);
    const bool over = mMenu.empty() && box.pointInRect(mMouseX, mMouseY);
    if (const auto* theme = AeloAtelier::active)
    {
        if (look != Plain || over) paintAtelierControl(*theme, box, look == Accent, over, alpha);
    }
    else if (mIsoline && (mIsoline->signatureFinish()))
        AeloNativePremium::SignatureFinish::button(*mIsoline,box,look==Accent,false,0.f,over?1.f:0.f,alpha,look!=Plain);
    else if (mIsoline && mIsoline->trace)
        AeloNativePremium::TraceStyle::button(box, look == Accent, false, 0.f, over ? 1.f : 0.f, alpha, look != Plain);
    else if (mIsoline && mIsoline->sidekick)
        Sidekick::button(box, look == Accent, false, 0.f, over ? 1.f : 0.f, alpha, look != Plain);
    else if (mIsoline)
    {
        const auto& p = *mIsoline;
        const auto face = look == Accent ? AurexaProfileDraw::mix(p.ink, p.face, over ? .14f : 0.f) :
            over ? p.rule : look == Quiet ? p.face : p.raised;
        Isoline::plate(box, box.getHeight() * .5f, (look == Accent ? face : over ? p.muted : p.rule) % alpha, face % alpha);
    }
    else if (mStudio)
    {
        const auto& style = AeloStandard::look;
        const auto face = look == Accent ? (over ? AurexaProfileDraw::mix(style.accent, style.onAccent, .08f) : style.accent)
                                         : over ? style.hover : style.raised;
        if (mFolderPaint && AeloStandard::mac(style) && (look != Plain || over))
        {
            LLRect control(box);
            if (control.getHeight() >= 30)
            {
                // Keep a generous click area around the compact toolbar keys.
                control.mTop = box.getCenterY() + 13;
                control.mBottom = box.getCenterY() - 13;
            }
            if (look == Accent)
            {
                const auto glow = AurexaProfileDraw::mix(face, style.ink, .05f);
                AeloRPDraw::rounded(control, 7.f, face % alpha, glow % alpha);
            }
            else
            {
                const F32 tint = !AeloStandard::macGlass(style) ? 1.f : over ? .56f : .30f;
                const auto edge = style.ink % (.14f * alpha);
                AeloRPDraw::rounded(control, 7.f, edge, edge);
                AeloRPDraw::rounded(AeloInventoryFan::inset(control, 1), 6.f,
                    LLColor4::white % (alpha * tint), style.surface % (alpha * tint));
            }
        }
        else if (mFolderPaint && look == Quiet)
        {
            const F32 radius = 4.f;
            AeloRPDraw::rounded(box, radius, style.line % alpha, style.rim % alpha);
            const auto fill = over ? style.hover : style.surface;
            AeloRPDraw::rounded(AeloInventoryFan::inset(box, 1), radius - 1.f,
                (over ? fill : LLColor4::white) % alpha, fill % alpha);
        }
        else if (look != Plain || over)
            AeloRPDraw::rounded(box, mFolderPaint && AeloStandard::win() ? 4.f : 7.f, face % alpha, face % alpha);
    }
    else
    {
        const LLColor4 face = look == Accent ? (over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent) :
            look == Quiet ? AurexaProfileDraw::mix(c.surface, c.text, over ? .24f : .14f) : c.text % (over ? .1f : 0.f);
        if (look != Plain || over) AeloRPDraw::rounded(box, 7.f, face % alpha, face % alpha);
    }
    const auto onAccent = AeloAtelier::active ? AeloAppearance::rgb(AeloAtelier::active->onPrimary) :
        mStudio ? AeloStandard::look.onAccent : c.on;
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), (look == Accent ? onAccent : c.text) % alpha, look == Accent,
        box.getWidth() - 8, 1);
    mHits.push_back({box, std::move(click), tip});
}

void LLFloaterAeloInventoryFlow::glyph(const LLRect& box, const std::string& icon, std::function<void()> click, const std::string& tip,
    F32 alpha, bool quiet)
{
    const auto c = inventoryColors(mIsoline);
    const bool over = mMenu.empty() && box.pointInRect(mMouseX, mMouseY);
    if (over || !quiet)
    {
        if (const auto* theme = AeloAtelier::active)
            paintAtelierControl(*theme, box, false, over, alpha);
        else if (mIsoline)
            Isoline::plate(box, box.getHeight() * .5f, (over ? c.muted : c.rim) % alpha, (over ? c.rim : c.surface) % alpha);
        else if (mFolderPaint && AeloStandard::macGlass())
        {
            const auto light = LLColor4::white % ((over ? .36f : .16f) * alpha);
            AeloRPDraw::rounded(AeloInventoryFan::inset(box, 2), 7.f, light, light);
        }
        else
        {
            const LLColor4 face = AurexaProfileDraw::mix(c.surface, c.text, over ? .24f : .1f) % alpha;
            AeloRPDraw::rounded(box, 7.f, face, face);
        }
    }
    const bool finder = mFolderPaint && AeloStandard::mac();
    const S32 half = llmin(finder ? 8 : 9, box.getHeight() / 2 - 4);
    AeloRPDraw::icon(icon, LLRect(box.getCenterX() - half, box.getCenterY() + half, box.getCenterX() + half, box.getCenterY() - half),
        c.text % ((mIsoline || over || finder ? 1.f : .78f) * alpha), finder ? 1.9f : 2.f);
    mHits.push_back({box, std::move(click), tip});
}

void LLFloaterAeloInventoryFlow::drawRow(const Row& row, const LLRect& box, S32 rowIndex, F32 alpha)
{
    auto c = inventoryColors(mIsoline);
    auto* object = gInventory.getObject(row.id);
    if (!object) return;
    const auto* item = row.folder ? nullptr : gInventory.getItem(row.id);
    const bool ticked = mChosen.count(row.id) != 0, current = row.id == mCurrent, over = row.id == mHovered;
    const bool on = item && get_is_item_worn(item), dropping = row.id == mDrop;
    const auto& linkInk = mFolderPaint && AeloStandard::macGlass() ? AeloStandard::look.link : c.accent;
    const S32 y = box.getCenterY();
    if (mIsoline && (dropping || current || ticked || over))
    {
        const auto& p = *mIsoline;
        if (dropping || current || ticked) c.muted = p.ink;
        const auto face = (dropping ? p.rule : ticked || current ?
            AurexaProfileDraw::mix(p.raised, p.ink, .095f) : p.face) % alpha;
        LLRect rowBox(box);
        rowBox.mBottom += 1;
        if (p.meridian)
        {
            const auto glaze = AurexaProfileDraw::mix(p.raised,c.accent,dropping?.20f:current||ticked?.12f:.065f)%alpha;
            Isoline::plate(rowBox,11.f,dropping?c.accent%alpha:glaze,glaze);
            if (current || ticked) Sky::star(rowBox.mLeft+3.f,F32(y),3.4f,c.accent%alpha);
        }
        else if (p.sidekick)
            Isoline::row(rowBox, p, over || dropping ? 1.f : 0.f, dropping || current || ticked ? 1.f : 0.f, alpha);
        else Isoline::plate(rowBox, 7.f, dropping || current ? p.muted % alpha : face, face);
    }
    else if (mFolderPaint)
    {
        const auto& t = AeloStandard::look;
        const bool finder = AeloStandard::mac(t);
        const bool stripe = finder && (rowIndex - mLayout.cards) % 2 != 0;
        if (dropping || current || ticked || over || stripe)
        {
            const auto tone = dropping ? AurexaProfileDraw::mix(t.soft, t.accent, .14f) :
                current || ticked ? t.soft : over ? t.raised : t.ink % .035f;
            LLRect line(box);
            line.mBottom += 1;
            const F32 tint = finder && AeloStandard::macGlass(t) ?
                (dropping ? .85f : current || ticked ? .7f : over ? .36f : 1.f) : 1.f;
            AeloRPDraw::rounded(line, finder ? 6.f : 4.f, tone % (tint * alpha), tone % (tint * alpha));
        }
    }
    else if (dropping) AeloRPDraw::rounded(box, 7.f, c.accent % .34f, c.accent % .34f);
    else if (ticked || current) AeloRPDraw::rounded(box, 7.f, c.accent % (.17f * alpha), c.accent % (.17f * alpha));
    else if (over) AeloRPDraw::rounded(box, 7.f, c.text % (.07f * alpha), c.text % (.07f * alpha));

    if (row.folder && (current || ticked) && !dropping && AeloInventoryFrame::exposureSheet())
        AeloInventoryFrame::pencilBox(box, alpha);

    // The tick box appears under the pointer, and on every row while choosing.
    const LLRect tick(box.mLeft + 5, y + 7, box.mLeft + 19, y - 7);
    if (over || !mChosen.empty())
    {
        const LLColor4 edge = ticked ? c.accent : c.muted % (.8f * alpha);
        AeloRPDraw::rounded(tick, 4.f, edge, edge);
        if (!ticked)
        {
            LLRect hole(tick);
            hole.stretch(-1);
            AeloRPDraw::rounded(hole, 3.f, c.surface, c.surface);
        }
        else AeloRPDraw::icon(tickIcon, tick, c.on, 3.f);
        mHits.push_back({LLRect(box.mLeft, box.mTop, box.mLeft + 24, box.mBottom), [this, id = row.id] { mark(id); }, {}});
    }
    S32 x = box.mLeft + 24;
    // Keep the title and actions apart even in a very deep folder tree.
    const S32 depth = mIsoline || mStudio ? llmin(row.depth, llmax(0, box.getWidth() - 348) / indent) : row.depth;
    for (S32 i = 0; i < depth; ++i, x += indent) gl_rect_2d(x + 7, box.mTop, x + 8, box.mBottom, c.text % (.1f * alpha));
    const bool level = (flat() && !opensInPlace(mView, !mWords.empty())) || browsing(); // nothing opens in place
    if (row.folder && !level)
        AeloRPDraw::icon(row.open ? "path:6,9 12,15 18,9" : "path:9,6 15,12 9,18", LLRect(x, y + 7, x + 14, y - 7), c.muted % alpha, 2.4f);
    x += level ? 2 : 16;
    if (!row.folder || !AeloAtelier::active || !paintAtelierFolder(gInventory.getCategory(row.id), x - 2, y, 24, alpha))
    {
        const auto picture = item ? AeloItemDraw::pictureOf(item) : row.open ? AeloItemIcons::Picture::FolderOpen : AeloItemIcons::Picture::Folder;
        AeloItemDraw::draw(picture, LLRect(x - 1, y + 10, x + 19, y - 10), c.surface, alpha, mFolderPaint);
    }
    x += 26;

    // The buttons, right to left. They replace the note on the right.
    S32 right = box.mRight - 6;
    const bool open = (over || (current && mHovered.isNull())) && mChosen.empty() && mMenu.empty();
    // What you may do with it, in the same place on every row: a letter is
    // faint and struck out when that is not allowed.
    static LLCachedControl<bool> showRights(gSavedSettings, "AeloInventoryRights", true);
    if (item && showRights && box.getWidth() >= (open ? 400 : 300)) // the buttons need the room in a narrow window
    {
        static const char* const letters[] = {"C", "M", "T"};
        const auto may = allowed(item);
        for (S32 i = 0; i < 3; ++i)
        {
            const S32 middle = right - 33 + i * 14;
            const LLColor4 ink = may[size_t(i)] ? AurexaProfileDraw::mix(c.muted, c.text, .55f) % alpha : c.muted % (.5f * alpha);
            AeloRPDraw::text(letters[i], middle, y, ink, may[size_t(i)], 20, 1);
            if (!may[size_t(i)]) gl_rect_2d(middle - 6, y + 1, middle + 6, y, c.muted % (.9f * alpha));
        }
        right -= 48;
    }
    // Its date, while there is room for it.
    const ItemColumns columns(box.getWidth(), mStudio);
    if (item && !open && browsing() && columns.date)
    {
        AeloRPDraw::text(dateOf(item), right - 2, y, c.muted % alpha, false, columns.date - 8, 2);
        right -= columns.date;
    }
    // What it is, in a word, under each other on every row.
    if (item && !open && columns.kind)
    {
        AeloRPDraw::text(AeloItemIcons::faces[size_t(AeloItemDraw::pictureOf(item))].word, right - 2, y, c.muted % alpha, false, columns.kind - 8, 2);
        right -= columns.kind;
    }
    const F32 shown = open ? alpha * (over ? llclamp(mHoverFade.value, 0.f, 1.f) : 1.f) : 0.f;
    if (open)
    {
        const bool trashed = binned(row.id);
        const LLUUID id = row.id;
        const auto put = [&](const std::string& label, S32 look, std::function<void()> click, const std::string& tip)
        {
            const S32 width = AeloRPDraw::textWidth(label, look == Accent) + 20;
            button(LLRect(right - width, y + 12, right, y - 12), label, look, std::move(click), tip, shown);
            right -= width + 4;
        };
        glyph(LLRect(right - 26, y + 12, right, y - 12), dotsIcon, [this, id, r = right] { openItemMenu(id, r - 214, mMouseY - 10); }, "More", shown);
        right -= 30;
        if (trashed)
        {
            put("Put back", Accent, [this, id] { choose({id}, id, "restore"); }, "Out of the trash, back where it was");
            put("Delete", Quiet, [this, id] { choose({id}, id, "purge"); }, "Delete it for good");
        }
        if (!trashed && item)
        {
            if (const auto what = verb(id); !what.empty())
                put(what, Quiet, [this, id] { act(id); }, what == "Wear" ? "Put it on and take off what it replaces" : "");
            if (wearable(item->getType()) && !on) put("Add", Accent, [this, id] { wear({id}, false); }, "Put it on with what you're wearing");
        }
        else if (!trashed && row.folder && id != system(LLFolderType::FT_TRASH) && id != gInventory.getLibraryRootFolderID() &&
            !LLFolderType::lookupIsProtectedType(gInventory.getCategory(id)->getPreferredType()))
            put("Add all", Accent, [this, id] { wear({id}, false); }, "Put on everything in this folder");
        if (row.folder)
        {
            glyph(LLRect(right - 26, y + 12, right, y - 12), windowIcon, [this, id] { openWindow(id, this); }, "Show in new window", shown);
            right -= 30;
        }
        if (flat() || grouped())
        {
            glyph(LLRect(right - 26, y + 12, right, y - 12), "path:3,7 9.5,7 11.5,9.5 21,9.5 21,19.5 3,19.5 3,7", [this, id] { show(id); }, "Show in its folder", shown);
            right -= 30;
        }
    }
    else
    {
        std::string note;
        if (flat() && row.depth == 0) note = on ? std::string("Wearing") : pathOf(row.id);
        else if (row.folder)
        {
            const auto& index = shared().index;
            const auto at = index.at.find(row.id);
            const auto here = mGroupedIn.find(row.id);
            const S32 inside = grouped() ? (here != mGroupedIn.end() ? here->second : 0) : at != index.at.end() ? index.sizes[size_t(at->second)] : gInventory.getCategory(row.id)->getDescendentCount();
            if (inside > 0) note = AeloPayNote::grouped(inside);
        }
        else if (on) note = mView == View::Wearing ? "" : "Wearing";
        else if (mView != View::New && item && AeloArrivals::when(item->getUUID()) > 0) note = "New";
        else if (item && item->getIsLinkType()) note = "Link";
        if (!note.empty())
        {
            S32 width = llmin(box.getWidth() * 45 / 100, AeloRPDraw::textWidth(note, false) + 4);
            if (mStudio) width = llclamp(width, 0, llmax(0, right - x - 76));
            if (!mStudio || width > 12)
            {
                const S32 end = mStudio && on ? llmin(right - 2, x + AeloRPDraw::textWidth(object->getName(), true) + width + 6) : right - 2;
                AeloRPDraw::text(note, end, y, (on || note == "New" ? linkInk : c.muted) % alpha, false, width, 2);
                right -= width + 10;
            }
        }
    }
    const S32 room = llmax(20, right - x - 6);
    const std::string& name = object->getName();
    const bool bold = row.folder || on;
    const LLColor4 ink = c.text % alpha;
    const std::string low = mWords.empty() ? std::string() : utf8str_tolower(name);
    const auto [at, length] = low.size() == name.size() ? AeloInventoryList::highlight(low, mWords) : std::pair<size_t, size_t>{0, 0};
    if (length == 0) { AeloRPDraw::text(name, x, y, ink, bold, room); return; }
    // The part you typed, in the theme's colour.
    S32 left = x;
    const std::string parts[] = {name.substr(0, at), name.substr(at, length), name.substr(at + length)};
    for (S32 i = 0; i < 3; ++i)
    {
        const S32 width = AeloRPDraw::textWidth(parts[i], i == 1 || bold);
        if (left - x >= room) break;
        if (mIsoline && i == 1)
            gl_rect_2d(left, y - 8, llmin(x + room, left + width), y - 10, LLColor4(.96f, .32f, .14f, alpha));
        AeloRPDraw::text(parts[i], left, y, i == 1 ? linkInk % alpha : ink, i == 1 || bold, room - (left - x));
        left += width;
    }
}

AeloInventoryFan::Look LLFloaterAeloInventoryFlow::look() const
{
    AeloInventoryFan::Look look;
    look.paper = mIsoline;
    look.c = inventoryColors(mIsoline);
    look.folders = mFolderPaint;
    return look;
}

// A folder you can go into, with two of its things peeking out.
void LLFloaterAeloInventoryFlow::drawCard(const Row& row, const LLRect& box, F32 alpha)
{
    const auto* folder = gInventory.getCategory(row.id);
    if (!folder) return;
    const bool over = row.id == mHovered, ticked = mChosen.count(row.id) != 0, held = row.id == mDrop || Fan::opened(this, row.id);
    auto& card = mCards[row.id];
    AeloMotion::step(card.lift, over || held ? 1.f : 0.f, AeloMotion::gentle);
    AeloMotion::step(card.open, held ? 1.f : 0.f, AeloMotion::gentle);
    if (!card.read)
    {
        // Things with a picture come first, and folders inside are looked into.
        card.read = true;
        card.peeks.clear();
        uuid_vec_t plain, visit{row.id};
        for (size_t at = 0; at < visit.size() && card.peeks.size() < 2; ++at)
        {
            LLInventoryModel::cat_array_t* folders = nullptr;
            LLInventoryModel::item_array_t* items = nullptr;
            gInventory.getDirectDescendentsOf(visit[at], folders, items);
            if (items)
                for (const auto& item : *items)
                {
                    if (!item) continue;
                    if (card.peeks.size() >= 2) break;
                    if (item->getThumbnailUUID().notNull()) card.peeks.push_back(item->getUUID());
                    else if (plain.size() < 2) plain.push_back(item->getUUID());
                }
            if (folders) for (const auto& each : *folders) if (each && visit.size() < 4) visit.push_back(each->getUUID());
        }
        for (const auto& id : plain) if (card.peeks.size() < 2) card.peeks.push_back(id);
    }
    std::array<AeloInventoryFan::Peek, 2> peeks;
    S32 shown = 0;
    for (const auto& id : card.peeks)
        if (const auto* item = gInventory.getItem(id))
        {
            peeks[size_t(shown)].kind = AeloItemDraw::pictureOf(item);
            peeks[size_t(shown++)].picture = Fan::thumbnail(item->getThumbnailUUID());
        }
    const auto at = shared().index.at.find(row.id);
    const S32 inside = at != shared().index.at.end() ? shared().index.sizes[size_t(at->second)] : llmax(0, folder->getDescendentCount());
    AeloInventoryFan::folderCard(look(), box, folder->getName(), inside ? AeloPayNote::grouped(inside) + (inside == 1 ? " item" : " items") : std::string("Empty"),
        peeks, shown, card.lift.value, card.open.value, ticked || row.id == mCurrent, alpha * (Fan::carrying(row.id) ? .4f : 1.f), Isoline::phase(true));
    if (!mMenu.empty() || (!over && mChosen.empty())) return;
    const auto c = inventoryColors(mIsoline);
    const LLRect tick(box.mLeft + 9, box.mTop - 9, box.mLeft + 25, box.mTop - 25);
    AeloRPDraw::rounded(tick, 5.f, ticked ? c.accent : c.muted, ticked ? c.accent : c.muted);
    if (ticked) AeloRPDraw::icon(tickIcon, tick, c.on, 3.f);
    else AeloRPDraw::rounded(AeloInventoryFan::inset(tick, 1), 4.f, c.surface, c.surface);
    mHits.push_back({LLRect(box.mLeft, box.mTop, box.mLeft + 32, box.mTop - 32), [this, id = row.id] { mark(id); }, "Choose"});
    if (over && mChosen.empty())
        glyph(LLRect(box.mRight - 36, box.mTop - 7, box.mRight - 8, box.mTop - 31), dotsIcon, [this, id = row.id, r = box.mRight] { openItemMenu(id, r - 214, mMouseY - 10); }, "More", alpha);
}

// Every folder, with how much is inside. Click one to go there, or its arrow
// to look further without going.
void LLFloaterAeloInventoryFlow::drawTree(const LLRect& area)
{
    mTreeBox = area;
    if (area.getHeight() < treeTall) return;
    const auto c = inventoryColors(mIsoline);
    const auto style = look();
    const bool finder = mFolderPaint && AeloStandard::mac();
    const FinderCaptions captions(finder);
    const S32 tall = S32(mTree.size()) * treeTall, view = area.getHeight();
    if (mTreeShow && !mTree.empty() && !mDirty)
    {
        mTreeShow = false;
        for (size_t i = 0; i < mTree.size(); ++i)
            if (mTree[i].id == here()) mTreeTarget = AeloInventoryList::reveal(mTreeTarget, S32(i), treeTall, view);
    }
    mTreeTarget = llclamp(mTreeTarget, 0.f, F32(llmax(0, tall - view)));
    if (isScrolling()) mTreeScroll.snap(mTreeTarget);
    else AeloMotion::step(mTreeScroll, mTreeTarget, AeloMotion::snappy);
    const S32 scroll = ll_round(mTreeScroll.value);
    const LLUUID over = mMenu.empty() && !gFocusMgr.childHasMouseCapture(this) ? treeAt(mMouseX, mMouseY) : LLUUID::null;
    {
        LLLocalClipRect clip(area);
        for (size_t i = size_t(llmax(0, scroll / treeTall)); i < mTree.size(); ++i)
        {
            const auto& row = mTree[i];
            const S32 top = area.mTop + scroll - S32(i) * treeTall;
            if (top < area.mBottom) break;
            const auto* folder = gInventory.getCategory(row.id);
            if (!folder) continue;
            const LLRect box(area.mLeft + 7, top, area.mRight - 10, top - treeTall + 2);
            const bool on = browsing() && row.id == here() && (!finder || mPlace.notNull());
            const bool aimed = row.id == mDrop || Fan::opened(this, row.id);
            const bool chosen = on || row.id == mDrop;
            const bool hot = !chosen && (row.id == over || aimed);
            if (mFolderPaint) desktopSelection(box, chosen, hot);
            else AeloInventoryFan::highlight(style, box, hot ? 1.f : 0.f, chosen ? 1.f : 0.f, 1.f);
            const bool reversed = finder && chosen && AeloAppearance::tokens.increaseContrast;
            const auto ink = reversed ? AeloStandard::look.onAccent : c.text;
            const auto detail = reversed ? ink : c.muted;
            const S32 y = box.getCenterY();
            const S32 step = mStudio ? 10 : 13;
            const S32 levels = mStudio ? llclamp((box.getWidth() - 117) / step, 0, 9) : 9;
            const S32 level = mStudio ? llmax(0, row.depth - 1) : row.depth;
            S32 x = box.mLeft + 6 + llmin(level, levels) * step;
            LLInventoryModel::cat_array_t* folders = nullptr;
            LLInventoryModel::item_array_t* items = nullptr;
            gInventory.getDirectDescendentsOf(row.id, folders, items);
            if (i > 0 && folders && !folders->empty())
            {
                AeloRPDraw::icon(row.open ? "path:6,9 12,15 18,9" : "path:9,6 15,12 9,18", LLRect(x, y + 6, x + 12, y - 6),
                    detail, finder ? 2.f : 2.4f);
                LLRect arrow(x - 5, box.mTop, x + 15, box.mBottom);
                arrow.intersectWith(area);
                mHits.push_back({arrow, [this, id = row.id]
                {
                    if (mOpen.erase(id) == 0)
                    {
                        mOpen.insert(id);
                        ++folderOpenSerial;
                        if (auto* category = gInventory.getCategory(id)) category->fetch();
                    }
                    mDirty = true;
                    mNextRows = 0.;
                }, {}});
            }
            x += i > 0 ? 16 : 2;
            if (!paintAtelierFolder(folder, x - 2, y, 22, 1.f))
                AeloItemDraw::draw(row.open ? AeloItemIcons::Picture::FolderOpen : AeloItemIcons::Picture::Folder,
                    LLRect(x, y + 9, x + 18, y - 9), reversed ? AeloStandard::look.accent : c.surface, 1.f, mFolderPaint);
            x += 25;
            const auto at = shared().index.at.find(row.id);
            const S32 inside = at != shared().index.at.end() ? shared().index.sizes[size_t(at->second)] : 0;
            const std::string number = inside > 0 ? AeloPayNote::grouped(inside) : std::string();
            const S32 measured = number.empty() ? 0 : (finder ? captions.width(number) : AeloRPDraw::textWidth(number, false)) + 8;
            const S32 digits = mStudio && box.mRight - 8 - measured - x < 44 ? 0 : measured;
            AeloRPDraw::text(i == 0 ? (mHome.isNull() ? std::string("All folders") : mNamed) : folder->getName(), x, y, ink, on || i == 0, llmax(20, box.mRight - 8 - digits - x));
            if (digits && finder) captions.draw(number, box.mRight - 8, y, detail, digits, true);
            else if (digits) AeloRPDraw::text(number, box.mRight - 8, y, detail, false, digits, 2);
        }
    }
    scrollBar(LLRect(area.mLeft, area.mTop - 2, area.mRight, area.mBottom + 2), area.mRight - 6, tall - view, mTreeTarget, c.text, &mTreeScroll);
}

void LLFloaterAeloInventoryFlow::drawBar(const LLRect& bar)
{
    const auto c = inventoryColors(mIsoline);
    if (mIsoline || mStudio) gl_rect_2d(bar.mLeft, bar.mTop, bar.mRight, bar.mTop - 1, c.rim);
    else AeloRPDraw::ground(this, bar, c.text % .045f);
    const S32 left = bar.mLeft + pad;
    S32 right = bar.mRight - pad;
    LLLocalClipRect clip(bar);
    trashSpots.erase(this);
    if (mAsk != Ask::None)
    {
        const LLRect field(left, bar.mTop - 10, right - 78, bar.mTop - 44);
        if (mAnswer->getRect() != field) mAnswer->setShape(field);
        button(LLRect(right - 70, bar.mTop - 10, right, bar.mTop - 44), "Cancel", Plain, [this] { mAsk = Ask::None; setFocus(true); });
        S32 top = bar.mTop - 50;
        for (const auto& place : mPlaces)
        {
            const LLRect box(left, top, right, top - 28);
            if (box.pointInRect(mMouseX, mMouseY)) AeloRPDraw::rounded(box, 7.f, c.text % .08f, c.text % .08f);
            const S32 width = llmin(box.getWidth() * 6 / 10, AeloRPDraw::textWidth(place.name, true) + 4);
            AeloRPDraw::text(place.name, box.mLeft + 10, box.getCenterY(), c.text, true, width);
            AeloRPDraw::text(place.under, box.mLeft + 20 + width, box.getCenterY(), c.muted, false, box.getWidth() - width - 30);
            mHits.push_back({box, place.go, {}});
            top -= 28;
        }
        if (mPlaces.empty() && (mAsk == Ask::Move || mAsk == Ask::Give))
            AeloRPDraw::text(mAsk == Ask::Give ? "No friend by that name" : "No folder by that name", left + 10, top - 14, c.muted, false, 300);
        return;
    }
    const S32 y = bar.getCenterY();
    // The trash can, in the corner whenever the bar is not busy with a
    // question. Deleted things wait in it: click it to look inside or to
    // empty it, and drop things on it to delete them.
    if (mGiveTo.isNull() && mChosen.empty() && mView != View::Photos)
    {
        const LLUUID trash = system(LLFolderType::FT_TRASH);
        LLInventoryModel::cat_array_t* folders = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        if (trash.notNull()) gInventory.getDirectDescendentsOf(trash, folders, items);
        const S32 inside = S32((folders ? folders->size() : 0) + (items ? items->size() : 0));
        const std::string number = inside ? AeloPayNote::grouped(inside) : std::string();
        const S32 digits = number.empty() ? 0 : AeloRPDraw::textWidth(number, false) + 8;
        const LLRect box(right - 34 - digits, y + 17, right, y - 17);
        if (trash.notNull() && mDrop == trash) AeloRPDraw::rounded(box, 8.f, c.accent % .24f, c.accent % .24f);
        glyph(LLRect(box.mLeft, box.mTop, box.mLeft + 34, box.mBottom), trashIcon, [this, trash, inside, box]
        {
            std::vector<Choice> menu;
            menu.push_back({"Look in the trash", [this, trash]
            {
                show(trash);
                if (const S32 index = find(trash); index >= 0 && !mRows[size_t(index)].open) toggle(trash);
            }});
            if (inside) menu.push_back({"Empty the trash", [] { gInventory.emptyFolderType("ConfirmEmptyTrash", LLFolderType::FT_TRASH); }, true});
            openMenu(std::move(menu), box.mRight - 214, box.mTop + 72);
        }, inside ? number + (inside == 1 ? " deleted thing." : " deleted things.") + " Drop things here to delete them." :
            std::string("The trash is empty. Drop things here to delete them."), 1.f, true);
        if (digits) AeloRPDraw::text(number, box.mLeft + 32, y, c.muted, false, digits);
        trashSpots[this] = box;
        right = box.mLeft - 8;
    }
    if (Fan::carryingFrom(this))
    {
        AeloRPDraw::text("Let go on a folder to drop it there, or on the trash to delete it. Esc cancels.", left, y, c.text, false, right - left, 0, false);
        return;
    }
    if (mGiveTo.notNull())
    {
        const uuid_vec_t ids = !mChosen.empty() ? uuid_vec_t(mChosen.begin(), mChosen.end()) :
            gInventory.getObject(mCurrent) ? uuid_vec_t{mCurrent} : uuid_vec_t{};
        S32 x = right;
        button(LLRect(x - 74, y + 17, x, y - 17), "Cancel", Plain, [this] { mGiveTo.setNull(); });
        x -= 80;
        if (!ids.empty())
        {
            button(LLRect(x - 74, y + 17, x, y - 17), "Give", Accent, [this, ids]
            {
                const LLUUID person = mGiveTo;
                mGiveTo.setNull();
                give(ids, person, mGiveName);
            });
            x -= 84;
        }
        AeloRPDraw::text(ids.empty() ? "Choose something for " + mGiveName : "Give " + naming(ids) + " to " + mGiveName + "?",
            left, y, c.text, true, llmax(10, x - left), 0, false);
        return;
    }
    if (!mChosen.empty())
    {
        const uuid_vec_t ids(mChosen.begin(), mChosen.end());
        S32 x = right;
        const auto put = [&](const std::string& label, S32 look, std::function<void()> click)
        {
            const S32 width = AeloRPDraw::textWidth(label, look == Accent) + (mStudio && bar.getWidth() < 425 ? 14 : 24);
            button(LLRect(x - width, y + 17, x, y - 17), label, look, std::move(click));
            x -= width + 4;
        };
        glyph(LLRect(x - 34, y + 17, x, y - 17), crossIcon, [this] { mChosen.clear(); }, "Clear selection", 1.f, true);
        x -= 38;
        put("Trash", Plain, [this, ids] { bin(ids); });
        put("Give", Plain, [this, ids] { ask(Ask::Give, ids); });
        put("Move to", Plain, [this, ids] { ask(Ask::Move, ids); });
        put("Add all", Accent, [this, ids] { wear(ids, false); });
        if (!mStudio || x - left >= 22)
            AeloRPDraw::text(AeloPayNote::grouped(S32(ids.size())) + (mStudio && x - left < 80 ? "" : " selected"),
                left, y, c.text, true, llmax(10, x - left), 0, false);
        return;
    }
    if (!mSaid.empty())
    {
        S32 room = right - left;
        if (mUndo)
        {
            const LLRect box(right - 84, y + 17, right, y - 17);
            button(box, "    Undo", Quiet, [this]
            {
                const auto undo = std::move(mUndo);
                mUndo = nullptr;
                mSaid.clear();
                undo();
                mDirty = true;
            });
            AeloRPDraw::icon(undoIcon, LLRect(box.mLeft + 12, y + 8, box.mLeft + 28, y - 8), c.text, 2.f);
            room -= 94;
        }
        AeloRPDraw::text(mSaid, left, y, c.text, false, room, 0, false);
        return;
    }
    // About the row under the pointer, or the current one.
    const LLUUID id = mHovered.notNull() ? mHovered : mCurrent;
    const auto* object = gInventory.getObject(id);
    if (!object)
    {
        if (mIsoline)
        {
            const bool whole = mHome.isNull() && gInventory.isInventoryUsable();
            const std::string heading = whole ? AeloPayNote::grouped(gInventory.getItemCount()) + " items" :
                mHome.notNull() ? mNamed : "Inventory";
            const LLRect mark(left, y + 17, left + 34, y - 17);
            if (mIsoline->meridian) Sky::dial(mark,Sky::seconds());
            else if (mIsoline->sidekick || mIsoline->trace || mIsoline->signatureFinish()) AeloRPDraw::icon(AeloIcons::Icon::Package, mark, c.accent);
            else if (mList.mLeft <= 2) Isoline::mark(mark, c.text, Isoline::phase(true));
            else AeloRPDraw::icon(AeloIcons::Icon::Build, LLRect(left + 5, y + 12, left + 29, y - 12), c.text);
            AeloRPDraw::text(heading, left + 44, y + 9, c.text, true, right - left - 44);
            AeloRPDraw::text("Select an item to see its details", left + 44, y - 9, c.muted, false, right - left - 44);
            return;
        }
        if (mStudio && gSavedSettings.getBOOL("AeloInventoryFan"))
            AeloRPDraw::text("Hold an item over a folder to open it.", left, y, c.muted, false, right - left);
        else AeloRPDraw::text("Point at something to see its buttons. Drag it onto yourself or into the world.", left, y, c.muted, false, right - left);
        return;
    }
    const LLRect tile(left, y + 20, left + 40, y - 20);
    AeloRPDraw::rounded(tile, 8.f, c.accent % .16f, c.accent % .16f);
    const auto* item = gInventory.getItem(id);
    LLViewerFetchedTexture* picture = nullptr;
    if (object->getThumbnailUUID().notNull())
    {
        picture = LLViewerTextureManager::getFetchedTexture(object->getThumbnailUUID(), FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
        if (picture) picture->addTextureStats(256.f * 256.f);
    }
    if (picture && picture->hasGLTexture()) AeloRPDraw::rounded(tile, 8.f, LLColor4::white, LLColor4::white, picture);
    else
    {
        LLRect picture(tile);
        picture.stretch(-4);
        AeloItemDraw::draw(item ? AeloItemDraw::pictureOf(item) : AeloItemIcons::Picture::Folder, picture, c.surface, 1.f, mFolderPaint);
    }
    AeloRPDraw::text(object->getName(), tile.mRight + 10, y + 10, c.text, true, right - tile.mRight - 10, 0, false);
    std::string line;
    if (item)
    {
        line = AeloItemIcons::faces[size_t(AeloItemDraw::pictureOf(item))].word;
        LLAvatarName maker;
        if (LLAvatarNameCache::get(item->getCreatorUUID(), &maker)) line += " by " + maker.getDisplayName();
        line += "  \xC2\xB7  " + rights(item);
        if (const auto path = pathOf(id); !path.empty() && !flat()) line += "  \xC2\xB7  in " + path;
    }
    else if (const auto at = shared().index.at.find(id); at != shared().index.at.end())
    {
        const S32 inside = shared().index.sizes[size_t(at->second)];
        line = AeloPayNote::grouped(inside) + (inside == 1 ? " thing inside" : " things inside");
    }
    AeloRPDraw::text(line, tile.mRight + 10, y - 10, c.muted, false, right - tile.mRight - 10);
}

void LLFloaterAeloInventoryFlow::drawMenu()
{
    if (mMenu.empty()) return;
    const auto c = inventoryColors(mIsoline);
    AeloMotion::step(mMenuFade, 1.f, AeloMotion::snappy);
    const F32 shown = llclamp(mMenuFade.value, 0.f, 1.f);
    LLRect box(mMenuBox);
    box.translate(0, ll_round((1.f - shown) * 6.f));
    for (S32 i = 4; i > 0; --i)
    {
        LLRect shade(box);
        shade.stretch(i * 2);
        shade.translate(0, -3);
        AeloRPDraw::rounded(shade, 10.f + F32(i * 2), LLColor4(0.f, 0.f, 0.f, .07f * shown), LLColor4(0.f, 0.f, 0.f, .07f * shown));
    }
    AeloRPDraw::rounded(box, 10.f, c.rim % shown, c.rim % shown);
    LLRect face(box);
    face.stretch(-1);
    const LLColor4 paper = mIsoline ? mIsoline->face : AurexaProfileDraw::mix(c.surface, c.text, c.light ? 0.f : .06f);
    AeloRPDraw::rounded(face, 9.f, paper % shown, paper % shown);
    S32 top = box.mTop - 5;
    for (const auto& choice : mMenu)
    {
        const LLRect line(box.mLeft + 5, top, box.mRight - 5, top - 26);
        if (choice.line) gl_rect_2d(line.mLeft + 6, top, line.mRight - 6, top - 1, c.text % (.1f * shown));
        if (line.pointInRect(mMouseX, mMouseY)) AeloRPDraw::rounded(line, 6.f, c.accent % (.2f * shown), c.accent % (.2f * shown));
        const bool on = !choice.label.empty() && choice.label[0] == tickMark;
        AeloRPDraw::text(on ? choice.label.substr(1) : choice.label, line.mLeft + 10, line.getCenterY(), c.text % shown, false,
            line.getWidth() - (on ? 44 : 20));
        if (on)
            AeloRPDraw::icon(tickIcon, LLRect(line.mRight - 26, line.getCenterY() + 7, line.mRight - 12, line.getCenterY() - 7), c.accent % shown, 2.4f);
        top -= 26;
    }
}

// A larger picture for things that have one, once the pointer rests there.
void LLFloaterAeloInventoryFlow::drawPicture()
{
    const auto* object = mHovered.notNull() && mMenu.empty() ? gInventory.getObject(mHovered) : nullptr;
    if (!object || object->getThumbnailUUID().isNull() || LLFrameTimer::getElapsedSeconds() - mHoverSince < .5) return;
    auto* picture = LLViewerTextureManager::getFetchedTexture(object->getThumbnailUUID(), FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
    if (!picture || !picture->hasGLTexture()) return;
    const auto c = inventoryColors(mIsoline);
    constexpr S32 size = 168;
    const S32 left = llclamp(mMouseX + 18, mList.mLeft + 6, llmax(mList.mLeft + 6, mList.mRight - size - 130));
    const S32 top = mMouseY - 22 - size > mList.mBottom ? mMouseY - 22 : mMouseY + 22 + size;
    LLRect card(left, top, left + size, top - size);
    AeloRPDraw::rounded(card, 12.f, c.rim, c.rim);
    card.stretch(-2);
    AeloRPDraw::rounded(card, 10.f, LLColor4::white, LLColor4::white, picture);
}

// Keep every view reachable in compact windows. Counts move into tooltips
// before we shorten any labels. Large item counts never push Photos off-screen.
void LLFloaterAeloInventoryFlow::drawListViews(const LLRect& area, S32 wearing, S32 tidy)
{
    using Icon = AeloIcons::Icon;
    const auto c = inventoryColors(mIsoline);
    const S32 span = area.getWidth() - 2 * pad - (tidy ? tidy + 6 : 0);
    struct Tab { View view; const char* label; const char* compact; Icon icon; S32 count; };
    const std::array<Tab, 5> tabs = {{
        {View::All, "All", "All", Icon::Package, 0},
        {View::New, "New", "New", Icon::Clock, S32(mFresh.size())},
        {View::Wearing, "Wearing", "Worn", Icon::Outfit, wearing},
        {View::Favorites, "Favorites", "Stars", Icon::Star, S32(mFavorites.size())},
        {View::Photos, "Photos", "Photos", Icon::Image, 0}
    }};
    S32 full = -4, titles = -4;
    for (const auto& tab : tabs)
    {
        const S32 width = AeloRPDraw::textWidth(tab.label, true) + 26;
        titles += width;
        full += width + (tab.count ? AeloRPDraw::textWidth(AeloPayNote::grouped(tab.count), false) + 6 : 0);
    }
    const S32 step = span / S32(tabs.size());
    S32 x = area.mLeft + pad;
    for (const auto& tab : tabs)
    {
        const std::string number = tab.count ? AeloPayNote::grouped(tab.count) : std::string();
        const bool selected = mView == tab.view;
        const char* label = titles <= span ? tab.label : tab.compact;
        const S32 first = AeloRPDraw::textWidth(label, true);
        const S32 digits = full <= span && tab.count ? AeloRPDraw::textWidth(number, false) + 6 : 0;
        const S32 width = titles <= span ? first + digits + 22 : step - 3;
        const LLRect box(x, area.mTop, x + width, area.mBottom);
        const bool hot = box.pointInRect(mMouseX, mMouseY);
        const auto* theme = AeloAtelier::active;
        const auto ink = theme && selected ? AeloAppearance::rgb(theme->onPrimary) : c.text;
        if (theme && (selected || hot))
            paintAtelierControl(*theme, box, selected, hot, 1.f);
        else if (selected || hot)
        {
            const LLColor4 face = selected ? c.accent % .2f : c.text % .08f;
            AeloRPDraw::rounded(box, 8.f, face, face);
        }
        const S32 y = box.getCenterY();
        if (first + 4 > width)
        {
            const S32 center = box.getCenterX();
            AeloRPDraw::icon(tab.icon, LLRect(center - 9, y + 9, center + 9, y - 9), ink);
        }
        else
        {
            AeloRPDraw::text(label, box.getCenterX() - digits / 2, y, ink, selected, width - digits - 2, 1);
            if (digits) AeloRPDraw::text(number, x + first + 17, y, theme && selected ? ink : c.muted, false, digits);
        }
        const std::string tip = tab.view == View::Photos ? "Photo Vault on this device" :
            std::string(tab.label) + (number.empty() ? "" : "  " + number);
        mHits.push_back({box, [this, view = tab.view] { setView(view); }, tip});
        x += width + (titles <= span ? 4 : 3);
    }
    const S32 right = area.mRight - pad;
    if (tidy) button(LLRect(right - tidy, area.mTop, right, area.mBottom), "Tidy up", Plain,
        [] { LLFloaterReg::showInstance("aelo_inventory_sort"); }, "File loose things into folders");
}

// The full window has Overview's Library rail. Smaller windows keep every
// view accessible in a single strip and retain counts in the tooltips.
void LLFloaterAeloInventoryFlow::drawIsolineViews(const LLRect& area, bool sidebar, S32 wearing, S32 tidy)
{
    using Icon = AeloIcons::Icon;
    const auto& p = *mIsoline;
    const S32 left = area.mLeft + (sidebar ? 9 : pad);
    const S32 right = area.mRight - (sidebar ? 10 : pad);
    const S32 span = right - left - (!sidebar && tidy ? tidy + 8 : 0);
    const S32 total = mHome.isNull() && gInventory.isInventoryUsable() ? gInventory.getItemCount() : 0;
    if (sidebar)
    {
        gl_rect_2d(area.mRight - 1, area.mTop, area.mRight, area.mBottom, p.rule);
        const S32 y = area.mTop - 27;
        const LLRect badge(left + 4, y + 13, left + 30, y - 13);
        if (p.signatureFinish()) AeloRPDraw::icon(Icon::Package, badge, AeloNativePremium::SignatureFinish::accent(p));
        else if (p.trace) AeloRPDraw::icon(Icon::Package, badge, AeloNativePremium::TraceStyle::accent());
        else if (p.sidekick) AeloRPDraw::icon(Icon::Package, badge, Sidekick::cobalt());
        else Isoline::mark(badge, p.ink, Isoline::phase(true));
        AeloRPDraw::text(mHome.isNull() ? "LIBRARY" : "IN THIS FOLDER", left + 39, y, p.muted, true, span - 40);
    }

    struct Filter { View view; Icon icon; const char* label; S32 count; };
    const std::array<Filter, 5> filters = {{
        {View::All, Icon::Build, "All", total},
        {View::New, Icon::Clock, "New", S32(mFresh.size())},
        {View::Wearing, Icon::Outfit, "Wearing", wearing},
        {View::Favorites, Icon::Star, "Favorites", S32(mFavorites.size())},
        {View::Photos, Icon::Image, "Photos", 0}
    }};
    const S32 step = span / S32(filters.size());
    // Meridian keeps the whole width for folder names. The stations
    // sit on one engraved transit line, with a travelling light on each arc.
    if (p.meridian)
    {
        const auto& sky = Sky::palette();
        const F32 t = Sky::seconds();
        const S32 cy=area.getCenterY();
        const S32 inset=step>=134?12:2;
        for (S32 i=0;i<S32(filters.size());++i)
        {
            const auto& station=filters[i];
            const S32 cx=left+i*step+step/2;
            const LLRect stationBox(left+i*step+inset,area.mTop-1,left+(i+1)*step-inset,area.mBottom+1);
            if (stationBox.getWidth()<4) continue;
            const bool chosen=mView==station.view;
            const bool over=mMenu.empty() && stationBox.pointInRect(mMouseX,mMouseY);
            const auto fill=chosen?sky.accent:over?sky.face:sky.raised;
            const auto ink=chosen?sky.face:sky.ink;
            Isoline::plate(stationBox,stationBox.getHeight()*.5f,chosen||over?sky.accent:sky.rule,fill);
            const std::string number=station.count>0?AeloPayNote::grouped(station.count):std::string();
            const S32 words=AeloRPDraw::textWidth(station.label,true);
            const S32 digits=number.empty()?0:AeloRPDraw::textWidth(number,false)+8;
            const S32 space=stationBox.getWidth()-12;
            const bool symbol=space>=words+25 || space<words;
            const bool showName=space>=words;
            const bool showCount=digits>0 && space>=words+digits+25;
            S32 x=cx-((showName?words:0)+(symbol?(showName?25:18):0)+(showCount?digits:0))/2;
            if (symbol)
            {
                AeloRPDraw::icon(station.icon,LLRect(x,cy+9,x+18,cy-9),chosen?ink:sky.accent);
                x+=25;
            }
            if (showName) AeloRPDraw::text(station.label,x,cy,ink,chosen,words+1);
            if (showCount) AeloRPDraw::text(number,x+words+8,cy,chosen?ink:sky.muted,false,digits-6);
            if (i>0 && inset==12)
            {
                const F32 knot=F32(left+i*step), level=F32(cy);
                Sky::stroke(knot-inset,level,knot+inset,level,sky.rule);
                Sky::star(knot+4.f*std::sin(t*.98f-1.4f*i),level,3.6f,sky.accent);
            }
            const std::string tip=station.view==View::Photos?"Photo Vault on this device":std::string(station.label)+(number.empty()?std::string():"  "+number);
            mHits.push_back({stationBox,[this,view=station.view]{ setView(view); },tip});
        }
        if (tidy) button(LLRect(right-tidy,cy+16,right,cy-16),"Tidy up",Plain,
            [] { LLFloaterReg::showInstance("aelo_inventory_sort"); },"File loose things into folders");
        return;
    }
    const bool withIcons = sidebar || std::all_of(filters.begin(), filters.end(), [step](const Filter& f)
        { return AeloRPDraw::textWidth(f.label, true) + 40 <= step - 3; });
    for (S32 i = 0; i < S32(filters.size()); ++i)
    {
        const auto& filter = filters[i];
        const S32 top = area.mTop - (sidebar ? 54 + 40 * i : 0);
        const LLRect box(sidebar ? left : left + step * i, top,
            sidebar ? right : left + step * (i + 1) - 3, top - (sidebar ? 38 : 32));
        const bool selected = mView == filter.view;
        const bool hot = mMenu.empty() && box.pointInRect(mMouseX, mMouseY);
        if (p.sidekick)
            Sidekick::button(box, selected, false, 0.f, hot ? 1.f : 0.f, 1.f, false);
        else if (selected || hot)
        {
            const auto& color = selected ? p.ink : p.raised;
            AeloRPDraw::rounded(box, sidebar ? 7.f : 16.f, color, color);
        }
        const auto& ink = selected ? p.face : p.ink;
        const std::string number = filter.count > 0 ? AeloPayNote::grouped(filter.count) : std::string();
        const S32 y = box.getCenterY();
        const S32 words = AeloRPDraw::textWidth(filter.label, true);
        const S32 digits = number.empty() ? 0 : AeloRPDraw::textWidth(number, false) + 7;
        const bool withNumber = digits && words + digits + (sidebar ? 52 : withIcons ? 40 : 14) <= box.getWidth();
        const S32 length = words + (withIcons ? 24 : 0) + (withNumber ? digits : 0);
        const bool iconOnly = !sidebar && words + 6 > box.getWidth();
        S32 x = sidebar ? left + 10 : iconOnly ? box.getCenterX() - 9 : box.getCenterX() - llmin(length, box.getWidth() - 8) / 2;
        if (withIcons || iconOnly)
        {
            AeloRPDraw::icon(filter.icon, LLRect(x, y + 9, x + 18, y - 9), ink);
            x += sidebar ? 30 : 24;
        }
        const S32 end = sidebar ? right - 10 : box.getCenterX() + length / 2;
        if (withNumber) AeloRPDraw::text(number, end, y, selected ? p.face : p.muted, false, digits, 2);
        if (!iconOnly) AeloRPDraw::text(filter.label, x, y, ink, selected, llmin(box.mRight - 4, end - (withNumber ? digits : 0)) - x + 1);
        const std::string tip = filter.view == View::Photos ? "Photo Vault on this device" :
            std::string(filter.label) + (number.empty() ? std::string() : "  " + number);
        mHits.push_back({box, [this, view = filter.view] { setView(view); }, tip});
    }
    if (tidy)
    {
        const S32 y = sidebar ? area.mBottom + 30 : area.getCenterY();
        if (sidebar) gl_rect_2d(area.mLeft, area.mBottom + 60, area.mRight, area.mBottom + 59, p.rule);
        button(LLRect(sidebar ? left : right - tidy, y + 16, right, y - 16), "Tidy up", Plain,
            [] { LLFloaterReg::showInstance("aelo_inventory_sort"); }, "File loose things into folders");
    }
}

// Keep the views available when the search is long. The folder list gets
// its own scrolling region, while the path stays beside the actions it affects.
LLRect LLFloaterAeloInventoryFlow::drawStudioHeader(LLRect& body, S32 wearing, S32 tidy)
{
    using Icon = AeloIcons::Icon;
    const auto& theme = AeloStandard::look;
    const bool desktop = mFolderPaint != nullptr, finder = desktop && AeloStandard::mac(theme);
    const bool glass = finder && AeloStandard::macGlass(theme);
    const auto rule = glass ? theme.ink % .14f : theme.line;
    const FinderCaptions captions(finder);
    // A wide desktop window puts the views, tree and utilities together
    // in one sidebar. In list mode the same actions fit the slim rail.
    const bool pane = desktop && mWide;
    const S32 railWidth = pane ? llclamp(body.getWidth() * 27 / 100, 184, 252) : 52;
    const LLRect views(body.mLeft, body.mTop, body.mLeft + railWidth, body.mBottom);
    body.mLeft = views.mRight;
    if (desktop) AeloStandard::sidebar(views, 1.f);
    else AeloRPDraw::ground(this, views, theme.side % (theme.glass ? .24f : .72f));
    if (!glass) gl_rect_2d(views.mRight - 1, views.mTop, views.mRight, views.mBottom, rule); // Glass floats there instead.
    struct Tab { View id; Icon icon; const char* title; const char* tip; S32 count; };
    const Tab tabs[] = {
        {View::All, finder ? Icon::Home : Icon::Package, "All", "All items", 0},
        {View::New, Icon::Clock, "New", "New items", S32(mFresh.size())},
        {View::Wearing, Icon::Outfit, "Worn", "Wearing", wearing},
        {View::Favorites, Icon::Star, "Stars", "Favorites", S32(mFavorites.size())},
        {View::Photos, Icon::Image, "Photos", "Photos", 0}
    };
    const S32 cx = views.getCenterX();
    const bool photos = mView == View::Photos;
    const S32 step = pane ? (finder ? 28 : 29) : llclamp((views.getHeight() - 130) / 5, 46, 50);
    S32 top = views.mTop - (pane ? (photos ? 35 : 75) : 8);
    if (pane && finder) captions.draw("Library", views.mLeft + 16, top + 13, theme.muted, railWidth - 25);
    else if (pane) AeloRPDraw::text("Quick access", views.mLeft + 15, top + 13, theme.muted, true, railWidth - 25);
    const bool inFolder = finder && browsing() && mPlace.notNull();
    for (const auto& tab : tabs)
    {
        const LLRect box = pane ? LLRect(views.mLeft + 7, top, views.mRight - 8, top - (finder ? 26 : 27)) :
                                  LLRect(views.mLeft + 3, top, views.mRight - 4, top - step + 4);
        const bool chosen = mView == tab.id && !inFolder, hot = mMenu.empty() && box.pointInRect(mMouseX, mMouseY);
        if (desktop) desktopSelection(box, chosen, hot);
        else if (chosen || hot)
        {
            const auto face = chosen ? theme.raised : theme.hover;
            AeloRPDraw::rounded(box, 8.f, face, face);
        }
        const bool reversed = finder && chosen && AeloAppearance::tokens.increaseContrast;
        const auto ink = reversed ? theme.onAccent : chosen || hot || pane ? theme.ink : theme.muted;
        const auto symbol = finder && !reversed ? (glass ? theme.link : theme.accent) : ink;
        const auto count = tab.count ? "  " + AeloPayNote::grouped(tab.count) : std::string();
        if (pane)
        {
            const S32 y = box.getCenterY(), start = box.mLeft + (finder ? 32 : 35);
            const S32 measured = count.empty() ? 0 : finder ? captions.width(count) : AeloRPDraw::textWidth(count, false);
            const S32 digits = box.getWidth() >= 130 + measured ? measured : 0;
            if (finder) AeloRPDraw::icon(tab.icon, LLRect(box.mLeft + 9, y + 8, box.mLeft + 25, y - 8), symbol, 1.9f);
            else AeloRPDraw::icon(tab.icon, LLRect(box.mLeft + 9, y + 9, box.mLeft + 27, y - 9), symbol);
            AeloRPDraw::text(tab.tip, start, y, ink, chosen, box.mRight - 8 - digits - start);
            if (digits && finder) captions.draw(count, box.mRight - 8, y, chosen ? ink : theme.muted, digits, true);
            else if (digits) AeloRPDraw::text(count, box.mRight - 8, y, chosen ? ink : theme.muted, false, digits, 2);
        }
        else if (AeloRPDraw::textWidth(tab.title, chosen) <= box.getWidth() - 1)
        {
            AeloRPDraw::icon(tab.icon, LLRect(cx - 9, top - 5, cx + 9, top - 23), symbol);
            AeloRPDraw::text(tab.title, cx, top - 34, ink, chosen, box.getWidth() - 1, 1);
        }
        else
        {
            const S32 y = box.getCenterY();
            AeloRPDraw::icon(tab.icon, LLRect(cx - 11, y + 11, cx + 11, y - 11), symbol);
        }
        mHits.push_back({box, [this, view = tab.id, inFolder]
        {
            if (inFolder && view == View::All) enter(home());
            else setView(view);
        }, tab.id == View::Photos ? "Photo Vault on this device" : tab.tip + count});
        top -= step;
    }
    if (photos) return LLRect();
    const S32 bottom = views.mBottom + 10;
    const auto tool = [&](S32 position)
    {
        const S32 x = pane ? cx + position * (railWidth / 3) : cx;
        const S32 y = bottom + (pane ? 13 : 17 + (1 - position) * 37);
        return LLRect(x - 17, y + 17, x + 17, y - 17);
    };
    if (pane && finder)
    {
        const S32 middle = tool(0).getCenterY();
        for (const S32 offset : {-railWidth / 6, railWidth / 6})
            gl_rect_2d(cx + offset, middle + 7, cx + offset + 1, middle - 7, rule);
    }
    glyph(tool(-1), foldIcon, [this] { closeFolders(); },
        "Close all folders", 1.f, true);
    glyph(tool(0), mWide ? listIcon : cardsIcon,
        [this] { switchCards(); }, mWide ? "Show as a plain list" : "Show folders as cards", 1.f, true);
    glyph(tool(1), dotsIcon,
        [this, x = views.mRight, bottom] { openWindowMenu(x, bottom + 34); }, "Sorting, trash and more", 1.f, true);

    const S32 y = body.mTop - 25;
    S32 end = body.mRight - pad;
    if (mHome.isNull() || takesThings(mHome))
    {
        const S32 width = AeloRPDraw::textWidth("New", true) + 24;
        button(LLRect(end - width, y + 15, end, y - 15), "New", Accent,
            [this, end, y] { openNewMenu(LLUUID::null, end - 214, y - 19); }, "Make something new");
        end -= width + 8;
    }
    if (tidy)
    {
        button(LLRect(end - tidy, y + 15, end, y - 15), "Tidy up", Quiet,
            [] { LLFloaterReg::showInstance("aelo_inventory_sort"); }, "File loose things into folders");
        end -= tidy + 8;
    }

    const S32 fieldHalf = finder ? 14 : 16;
    LLRect field(body.mLeft + pad, y + fieldHalf, end, y - fieldHalf);
    if (pane)
    {
        field.mLeft = views.mLeft + pad;
        field.mRight = views.mRight - pad;
        if (finder) captions.draw("Folders", views.mLeft + 16, top - 19, theme.muted, railWidth - 25);
        else
        {
            gl_rect_2d(views.mLeft + pad, top - 4, views.mRight - pad, top - 5, rule);
            AeloRPDraw::text("Folders", views.mLeft + 15, top - 19, theme.muted, true, railWidth - 25);
        }
        gl_rect_2d(views.mLeft, bottom + 36, views.mRight, bottom + 35, rule);
        drawTree(LLRect(views.mLeft, top - 32, views.mRight - 1, bottom + 39));
    }
    else if (mWide)
    {
        const S32 width = llclamp(body.getWidth() * 24 / 100, 166, 246);
        const LLRect folders(body.mLeft, body.mTop, body.mLeft + width, body.mBottom);
        body.mLeft = folders.mRight;
        AeloRPDraw::ground(this, folders, theme.ink % .018f);
        gl_rect_2d(folders.mRight - 1, folders.mTop, folders.mRight, folders.mBottom, theme.line);
        field.mRight = folders.mRight - pad;
        AeloRPDraw::text("Folders", field.mLeft + 2, y - 35, theme.muted, false, field.getWidth());
        drawTree(LLRect(folders.mLeft, y - 48, folders.mRight - 1, folders.mBottom + 8));
    }
    else mTreeBox.set(0, 0, 0, 0);
    if (mSearch->getRect() != field) mSearch->setShape(field);
    if (!mQuery.empty())
        mHits.push_back({LLRect(field.mRight - 40, field.mTop, field.mRight, field.mBottom),
            [this] { mSearch->setText(std::string()); setQuery({}); mSearch->setFocus(true); }, "Clear search"});
    const S32 edge = y - (mWide ? 24 : 49);
    gl_rect_2d(body.mLeft, edge + 1, body.mRight, edge, rule);
    const LLRect path(body.mLeft + (pane && !finder ? 8 : 0), mWide ? body.mTop : edge + 30, mWide ? end : body.mRight, edge);
    if (pane && !finder)
    {
        const LLRect address = addressField(path);
        AeloRPDraw::rounded(address, 5.f, theme.line, theme.line);
        AeloRPDraw::rounded(AeloInventoryFan::inset(address, 1), 4.f, LLColor4::white, LLColor4::white);
    }
    return path;
}

void LLFloaterAeloInventoryFlow::draw()
{
    clearScrollBars();
    // Its folder has been deleted for good.
    if (mHome.notNull() && !gInventory.getCategory(mHome)) { closeFloater(); return; }
    if (mPending.notNull() && gInventory.getObject(mPending))
    {
        const LLUUID id = mPending;
        mPending.setNull();
        show(id);
    }
    LLFloater::draw();
    if (isMinimized() || mView == View::Photos) return;
    // Above the two fields.
    if ((mIsoline || mStudio) && mSearch->getVisible())
    {
        const auto& field = mSearch->getRect();
        const S32 y = field.getCenterY();
        const auto c = inventoryColors(mIsoline);
        AeloRPDraw::icon(AeloIcons::Icon::Search, LLRect(field.mLeft + 10, y + 8, field.mLeft + 26, y - 8), c.muted);
        if (!mQuery.empty())
        {
            const LLRect clear(field.mRight - 34, y + 14, field.mRight - 6, y - 14);
            const bool hot = mMenu.empty() && clear.pointInRect(mMouseX, mMouseY);
            if (hot) AeloRPDraw::rounded(clear, 14.f, c.rim, c.rim);
            AeloRPDraw::icon(AeloIcons::Icon::Close, LLRect(field.mRight - 28, y + 8, field.mRight - 12, y - 8), c.text);
        }
    }
    drawPicture();
    drawMenu();
}

LLRect LLFloaterAeloInventoryFlow::drawHeader(LLRect& body, S32 wearing, S32 tidy)
{
    const auto c = inventoryColors(mIsoline);
    const bool sidebar = mIsoline && !mIsoline->meridian && body.getWidth() >= 680 && body.getHeight() >= 320;
    // Wide windows list the folders there as well, under the views if those are there.
    const LLRect rail(body.mLeft, body.mTop, body.mLeft + (mWide ? llclamp(body.getWidth() * 27 / 100, 206, 264) : 176), body.mBottom);
    if (sidebar || (mWide && mView != View::Photos)) body.mLeft = rail.mRight;
    if (mView == View::Photos)
    {
        const S32 top = body.mTop - 8;
        if (mIsoline) drawIsolineViews(sidebar ? rail : LLRect(body.mLeft, top, body.mRight, top - 32), sidebar, wearing, 0);
        else drawListViews(LLRect(body.mLeft, top, body.mRight, top - 28), wearing, 0);
        if (!sidebar) body.mTop = top - 36;
        return LLRect();
    }
    // Search, and the three things you do to the whole list.
    S32 top = body.mTop - 10, x = body.mRight - pad;
    const auto tool = [&](const std::string& icon, std::function<void()> click, const std::string& tip)
    {
        glyph(LLRect(x - 34, top, x, top - 34), icon, std::move(click), tip);
        x -= 40;
    };
    tool(dotsIcon, [this, r = x, t = top] { openWindowMenu(r - 214, t - 38); }, "Sorting, trash and more");
    tool(foldIcon, [this] { closeFolders(); }, "Close all folders");
    tool(mWide ? listIcon : cardsIcon, [this] { switchCards(); }, mWide ? "Show as a plain list" : "Show folders as cards");
    if (mHome.isNull() || takesThings(mHome)) tool(plusIcon, [this, r = x, t = top] { openNewMenu(LLUUID::null, r - 214, t - 38); }, "Make something new");
    const LLRect field(body.mLeft + pad, top, x, top - 34);
    if (mSearch->getRect() != field) mSearch->setShape(field);
    if (mIsoline && !mQuery.empty())
        mHits.push_back({LLRect(x - 40, top, x, top - 34), [this] { mSearch->setText(std::string()); setQuery({}); mSearch->setFocus(true); }, "Clear search"});
    else if (!mQuery.empty())
        glyph(LLRect(x - 40, top - 5, x - 10, top - 29), crossIcon, [this] { mSearch->setText(std::string()); setQuery({}); mSearch->setFocus(true); }, "Clear search", 1.f, true);
    top -= 42;

    // What to look at, with how many there are.
    if (mIsoline)
    {
        drawIsolineViews(sidebar ? rail : LLRect(body.mLeft, top, body.mRight, top - 32), sidebar, wearing, tidy);
        top -= sidebar ? 2 : 42;
    }
    else
    {
        drawListViews(LLRect(body.mLeft, top, body.mRight, top - 28), wearing, tidy);
        top -= 34;
    }

    if (mWide)
    {
        if (!mIsoline) AeloRPDraw::ground(this, rail, c.text % .035f);
        if (!sidebar) gl_rect_2d(rail.mRight - 1, rail.mTop, rail.mRight, rail.mBottom, mIsoline ? c.rim : c.text % .1f);
        drawTree(LLRect(rail.mLeft, rail.mTop - (sidebar ? 258 : 10), rail.mRight - 1, rail.mBottom + (sidebar && tidy ? 62 : 8)));
    }
    else mTreeBox.set(0, 0, 0, 0);

    // Where you are.
    const LLRect path(body.mLeft, top, body.mRight, top - (mIsoline ? 34 : 26));
    if (mIsoline)
    {
        gl_rect_2d(path.mLeft, top, path.mRight, top - 1, c.rim);
        gl_rect_2d(path.mLeft, path.mBottom + 1, path.mRight, path.mBottom, c.rim);
    }
    else gl_rect_2d(path, c.text % .045f);
    return path;
}

void LLFloaterAeloInventoryFlow::drawFloaterContent()
{
    if(const auto* art=AeloAtelier::active; art && hasArtworkHeader() && mHome.isNull() && gInventory.isInventoryUsable())
    {
        const S32 x=art->id=="blush_index"?27:19;
        const auto total=AeloPayNote::grouped(gInventory.getItemCount());
        const bool mono=art->id=="noir_studio" || art->id=="archive" || art->id=="afterimage" || art->id=="titanium";
        AeloRPDraw::text(total+(mono?" ITEMS":" items"),x,getLocalRect().mTop-73,
            AeloAppearance::rgb(art->ink)%.84f,false,getLocalRect().getWidth()/2-x);
    }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    static LLCachedControl<bool> cards(gSavedSettings, "AeloInventoryCards", true);
    const LLRect whole = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight());
    const bool studio = studioTheme() && whole.getWidth() >= 400 && whole.getHeight() >= 360;
    if (const bool wide = cards() && whole.getWidth() >= (studio ? studioWideFrom : wideFrom) && whole.getHeight() >= cardsHeight; wide != mWide)
    {
        mWide = wide;
        mScrollTarget = 0.f;
        mScroll.snap(0.f);
        mDirty = mTreeShow = true;
        mNextRows = 0.;
    }
    if (mView != View::Photos)
    {
        readMore(now);
        if (mDirty && now >= mNextRows) { nameWindow(); rebuild(now); }
    }
    if (!mSaid.empty() && now > mSaidUntil) { mSaid.clear(); mUndo = nullptr; }
    for (auto it = mReveal.begin(); it != mReveal.end();)
    {
        AeloMotion::step(it->second, 1.f, AeloMotion::gentle);
        it = it->second.settled(1.f) ? mReveal.erase(it) : std::next(it);
    }
    const auto* paper = inventoryPaper();
    const bool isoline = paper != nullptr;
    if (isoline != (mIsoline != nullptr) || studio != mStudio)
        mSearch->setTextPadding(isoline || studio ? 33 : 10, 34);
    if (studio != mStudio && mHome.isNull())
        mSearch->setLabel(LLStringExplicit(studio ? "Search" : "Search, any words in any order"));
    mStudio = studio;
    mFolderPaint = AeloItemDraw::desktopFolders();
    mIsoline = paper;
    const auto c = inventoryColors(mIsoline);
    LLRect body(whole);
    if (mIsoline) body.stretch(mIsoline->meridian ? -5 : -1);
    LLUI::getInstance()->getMousePositionLocal(this, &mMouseX, &mMouseY);
    mHits.clear();
    mCrumbs.clear();
    if (!LLToolDragAndDrop::getInstance()->hasMouseCapture()) mDrop.setNull();

    // Tidying is for the whole inventory, so folder windows leave it out.
    const S32 tidy = mHome.notNull() ? 0 : AeloRPDraw::textWidth("Tidy up", false) + 22;
    const auto on = worn();
    const S32 wearing = mHome.isNull() ? S32(on.size()) : S32(std::count_if(on.begin(), on.end(), [this](const LLUUID& id) { return within(id, mHome); }));
    const LLRect path = mStudio ? drawStudioHeader(body, wearing, tidy) : drawHeader(body, wearing, tidy);
    if (mView == View::Photos)
    {
        // LLFloater paints child panels next. Keep the gallery clear of both
        // the native resize handles and the illustrated frame at every size.
        const LLRect area(body.mLeft + 6, body.mTop - 2, body.mRight - 6, body.mBottom + 8);
        if (mPhotos->getRect() != area) mPhotos->setShape(area);
        return;
    }
    // Use the entire header row to position the list, but keep drag and
    // click targets inside the painted address field.
    const LLRect crumbs = mStudio && mWide && mFolderPaint && AeloStandard::win() ? addressField(path) : path;
    const S32 first = llclamp(S32(mScroll.value) / rowHeight, 0, llmax(0, S32(mRows.size()) - 1));
    S32 x = path.mLeft + pad - 6;
    const auto crumb = [&](const std::string& name, std::function<void()> go, bool last, const LLUUID& at = LLUUID::null)
    {
        const bool active = (mIsoline || mStudio) && last;
        const S32 width = llmin(active ? path.mRight - x - 8 : 180, AeloRPDraw::textWidth(name, active) + 12);
        if (width < 12 || x + width > path.mRight - ((mIsoline || mStudio) && !last ? 80 : 8)) return;
        const LLRect box(x, crumbs.mTop - 2, x + width, crumbs.mBottom + 2);
        const bool over = box.pointInRect(mMouseX, mMouseY);
        const LLColor4 wash = at.notNull() && at == mDrop ? c.accent % .3f : c.text % (over ? .08f : 0.f);
        if (wash.mV[VALPHA] > 0.f) AeloRPDraw::rounded(box, 6.f, wash, wash);
        AeloRPDraw::text(name, box.mLeft + 6, box.getCenterY(), active || over ? c.text : c.muted, active, width - 8);
        if (go) mHits.push_back({box, std::move(go), {}});
        if (at.notNull()) mCrumbs.emplace_back(box, at);
        x += width;
        if ((mIsoline || mFolderPaint) && !last)
        {
            const S32 y = crumbs.getCenterY();
            AeloRPDraw::icon(AeloIcons::Icon::Forward, LLRect(x, y + 7, x + 14, y - 7), c.muted);
            x += 14;
        }
        else if (!last) { AeloRPDraw::text("/", x + 3, path.getCenterY(), c.muted % .6f, false, 10); x += 10; }
    };
    if (flat() || grouped())
    {
        const S32 count = grouped() ? mGroupedShown : S32(mRows.size());
        std::string text = mView == View::Wearing && mWords.empty() ? AeloPayNote::grouped(count) + (count == 1 ? " thing on" : " things on") : mView == View::New && mWords.empty() ? AeloPayNote::grouped(count) + (count == 1 ? " new thing" : " new things") : AeloPayNote::grouped(count) + (count >= maxFound ? " or more" : "") + (mWords.empty() ? (count == 1 ? " thing" : " things") : (count == 1 ? " match" : " matches"));
        if (!shared().ready && mView != View::Wearing) text = "Getting your things ready\xE2\x80\xA6";
        else if (!LLInventoryModelBackgroundFetch::instance().isEverythingFetched()) text += ", still loading more";
        crumb(text, [this] { mScrollTarget = 0.f; }, true);
    }
    else if (browsing())
    {
        auto up = mPlace.notNull() ? trail(mPlace) : std::vector<std::pair<LLUUID, std::string>>();
        if (const auto at = std::find_if(up.begin(), up.end(), [this](const auto& step) { return step.first == mHome; }); at != up.end()) up.erase(up.begin(), at + 1);
        if (const auto* folder = mPlace.notNull() ? gInventory.getCategory(mPlace) : nullptr) up.emplace_back(mPlace, folder->getName());
        crumb(mHome.isNull() ? std::string("All folders") : mNamed, [this] { enter(home()); }, up.empty(), home());
        for (size_t i = 0; i < up.size(); ++i)
            crumb(up[i].second, [this, id = up[i].first] { enter(id); }, i + 1 == up.size(), up[i].first);
    }
    else
    {
        auto up = mRows.empty() ? std::vector<std::pair<LLUUID, std::string>>() : trail(mRows[size_t(first)].id);
        // In a folder window the way starts at that folder.
        if (const auto at = std::find_if(up.begin(), up.end(), [this](const auto& step) { return step.first == mHome; }); at != up.end()) up.erase(up.begin(), at + 1);
        crumb(mHome.isNull() ? std::string("All folders") : mNamed, [this] { mScrollTarget = 0.f; }, up.empty());
        for (size_t i = 0; i < up.size(); ++i)
            crumb(up[i].second, [this, id = up[i].first]
            {
                mCurrent = id;
                if (const S32 index = find(id); index >= 0) mScrollTarget = F32(index * rowHeight);
            }, i + 1 == up.size(), up[i].first);
    }

    // The bar at the bottom grows when it asks something.
    const F32 wanted = mAsk == Ask::None ? 60.f : mAsk == Ask::Move || mAsk == Ask::Give ? 60.f + 28.f * F32(llmax(1, S32(mPlaces.size()))) : 54.f;
    AeloMotion::step(mBarHeight, wanted, AeloMotion::gentle);
    if (mAnswer->getVisible() != (mAsk != Ask::None)) mAnswer->setVisible(mAsk != Ask::None);
    const LLRect bar(body.mLeft, body.mBottom + ll_round(mBarHeight.value), body.mRight, body.mBottom);

    // The list: only rows on screen are drawn.
    const bool table = mStudio && browsing() && !mRows.empty() && !mRows.front().folder;
    const bool finder = mStudio && mFolderPaint && AeloStandard::mac();
    const S32 listTop = path.mBottom - (table ? 26 : 0);
    if (table)
    {
        const S32 left = body.mLeft + 16, y = path.mBottom - 18;
        AeloRPDraw::text("Items", left, y, c.text, true, 80);
        AeloRPDraw::text(AeloPayNote::grouped(S32(mRows.size())), left + AeloRPDraw::textWidth("Items", true) + 8, y, c.muted, false, 75);
    }
    mList.set(body.mLeft, listTop, body.mRight, bar.mTop);
    if (mIsoline && !mList.isEmpty())
    {
        if (mIsoline->sidekick) Isoline::plate(mList, 12.f, c.rim, c.surface);
        else if (mIsoline->meridian) AurexaProfileDraw::rounded(mList,11.f,c.surface,mIsoline->face);
        else gl_rect_2d(mList, c.surface);
    }
    arrange();
    const S32 tall = ll_round(mLayout.tall()), view = mList.getHeight();
    mScrollTarget = llclamp(mScrollTarget, 0.f, F32(llmax(0, tall - view)));
    if (isScrolling()) mScroll.snap(mScrollTarget);
    else AeloMotion::step(mScroll, mScrollTarget, AeloMotion::snappy);
    const LLUUID before = mHovered;
    mHovered.setNull();
    const S32 scroll = ll_round(mScroll.value);
    const bool inside = mMenu.empty() && mList.pointInRect(mMouseX, mMouseY) && !isScrolling() && gFocusMgr.childHasMouseCapture(this) == false;
    if (inside) mHovered = rowAt(mMouseX, mMouseY);
    if (mHovered != before) { mHoverFade.snap(0.f); mHoverSince = now; }
    AeloMotion::step(mHoverFade, 1.f, AeloMotion::snappy);
    {
        LLLocalClipRect clip(mList);
        const size_t mark = mHits.size();
        // Another folder or view fades in as it rises a little.
        AeloMotion::step(mFade, 1.f, AeloMotion::gentle);
        const F32 fade = llclamp(mFade.value, 0.f, 1.f);
        const S32 rise = ll_round((fade - 1.f) * 10.f);
        const auto headed = [&](const char* name, S32 count, F32 down)
        {
            const S32 y = mList.mTop + scroll - ll_round(down) - 16 + rise, left = mList.mLeft + 16;
            AeloRPDraw::text(name, left, y, c.text % fade, true, 120);
            AeloRPDraw::text(AeloPayNote::grouped(count), left + AeloRPDraw::textWidth(name, true) + 8, y, c.muted % fade, false, 60);
            return y;
        };
        if (browsing())
        {
            if (mLayout.cards) headed("Folders", mLayout.cards, 4.f);
            if (mLayout.count > mLayout.cards)
            {
                const S32 y = table ? mList.mTop + scroll - 20 + rise :
                    headed("Items", mLayout.count - mLayout.cards, mLayout.itemsHeading());
                const S32 wide = mList.getWidth() - 18;
                const ItemColumns columns(wide, mStudio);
                const FinderCaptions captions(finder);
                static LLCachedControl<bool> newestFirst(gSavedSettings, "AeloInventoryNewest", false);
                const bool newest = finder && newestFirst();
                const auto rule = finder && AeloStandard::macGlass() ? c.text % .16f : c.rim;
                const auto sortKey = [&](const LLRect& hit, bool byDate)
                {
                    if (mMenu.empty() && hit.pointInRect(mMouseX, mMouseY))
                        AeloRPDraw::rounded(hit, 5.f, LLColor4::white % (.18f * fade), LLColor4::white % (.18f * fade));
                    if (newest == byDate)
                    {
                        const S32 arrow = hit.mRight - 16;
                        AeloRPDraw::icon(byDate ? "path:5,9 12,16 19,9" : "path:5,15 12,8 19,15",
                            LLRect(arrow, y + 6, arrow + 12, y - 6), c.text % fade, 2.2f);
                    }
                    mHits.push_back({hit, [this, byDate] { sortNewestFirst(byDate); },
                        byDate ? "Sort newest first" : "Sort by name"});
                };
                if (table)
                {
                    if (!finder) AeloRPDraw::text("Name", mList.mLeft + 58, y, c.muted % fade, false, 95);
                    gl_rect_2d(mList.mLeft + 14, y - 13, mList.mRight - 14, y - 14, rule % fade);
                }
                S32 right = mList.mRight - 18;
                static LLCachedControl<bool> letters(gSavedSettings, "AeloInventoryRights", true);
                const auto column = [&](const char* name, S32 take, bool date = false)
                {
                    if (finder)
                    {
                        if (date) sortKey(LLRect(right - take + 2, y + 11, right, y - 11), true);
                        const S32 gap = date && newest ? 19 : 3;
                        captions.draw(name, right - gap, y, c.muted % fade, take - gap - 4, true);
                        gl_rect_2d(right - take, y + 6, right - take + 1, y - 6, rule % fade);
                    }
                    else AeloRPDraw::text(name, right - 2, y, c.muted % (.85f * fade), false, take, 2);
                    right -= take;
                };
                if (letters && wide >= 300) column("Rights", 48);
                if (columns.date) column(mFolderPaint ? "Date added" : mStudio ? "Got it" : "Date", columns.date, true);
                if (columns.kind) column(mFolderPaint && AeloStandard::win() ? "Type" : "Kind", columns.kind);
                if (finder && table)
                {
                    sortKey(LLRect(mList.mLeft + 14, y + 11, right - 2, y - 11), false);
                    captions.draw("Name", mList.mLeft + 58, y, c.muted % fade, right - mList.mLeft - 80);
                }
            }
        }
        for (S32 i = 0; i < mLayout.cards; ++i)
        {
            LLRect box = boxOf(i);
            box.translate(0, rise);
            if (box.mBottom > mList.mTop) continue;
            if (box.mTop < mList.mBottom) break;
            drawCard(mRows[size_t(i)], box, fade);
        }
        for (S32 i = mLayout.first(F32(scroll)); i < S32(mRows.size()); ++i)
        {
            const LLRect at = boxOf(i);
            const S32 rowTop = at.mTop;
            if (rowTop < mList.mBottom) break;
            const auto& row = mRows[size_t(i)];
            F32 alpha = 1.f;
            if (const auto it = mReveal.find(row.parent); it != mReveal.end()) alpha = llclamp(it->second.value, 0.f, 1.f);
            const S32 lift = ll_round((1.f - alpha) * 8.f) + rise;
            if (Fan::carrying(row.id)) alpha *= .4f; // it is in your hand
            drawRow(row, LLRect(at.mLeft, rowTop + lift, at.mRight, at.mBottom + lift), i, alpha * fade);
        }
        for (size_t i = mark; i < mHits.size(); ++i) mHits[i].box.intersectWith(mList);
        if (mRows.empty())
        {
            const char* nothing = !mWords.empty() ? "Nothing matches that. Try fewer words, like just the maker or the colour." :
                mView == View::Favorites ? "No favorites yet. Open More on anything to add it." : mView == View::New ? "Nothing new right now. What you unpack, buy or are given shows up here for a while." :
                browsing() && gInventory.isInventoryUsable() ? "Nothing in here yet. Drag something onto this folder to fill it." :
                !gInventory.isInventoryUsable() ? "Getting your things ready\xE2\x80\xA6" : "Nothing here right now.";
            AeloRPDraw::text(nothing, mList.getCenterX(), mList.getCenterY(), c.muted, false, mList.getWidth() - 40, 1);
        }
    }
    const LLRect track(mList.mLeft, mList.mTop - 4, mList.mRight, mList.mBottom + 4);
    scrollBar(track, mList.mRight - 6, tall - view, mScrollTarget, c.text, &mScroll);
    drawBar(bar);
}

// ---------------------------------------------------------------- pointer and keys

LLUUID LLFloaterAeloInventoryFlow::rowAt(S32 x, S32 y) const
{
    if (!mList.pointInRect(x, y)) return LLUUID::null;
    const S32 index = mLayout.under(F32(x - mList.mLeft), F32(mList.mTop + ll_round(mScroll.value) - y));
    return index >= 0 && index < S32(mRows.size()) ? mRows[size_t(index)].id : LLUUID::null;
}

LLUUID LLFloaterAeloInventoryFlow::treeAt(S32 x, S32 y) const
{
    if (!mWide || !mTreeBox.pointInRect(x, y) || x >= mTreeBox.mRight - 10) return LLUUID::null;
    const S32 index = (mTreeBox.mTop + ll_round(mTreeScroll.value) - y) / treeTall;
    return index >= 0 && index < S32(mTree.size()) ? mTree[size_t(index)].id : LLUUID::null;
}

bool LLFloaterAeloInventoryFlow::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    lastUsed = getHandle();
    if (!mMenu.empty())
    {
        std::function<void()> go;
        if (mMenuBox.pointInRect(x, y))
        {
            const S32 index = (mMenuBox.mTop - 5 - y) / 26;
            if (index >= 0 && index < S32(mMenu.size())) go = mMenu[size_t(index)].go;
        }
        mMenu.clear();
        if (go) { go(); return true; }
        if (mMenuBox.pointInRect(x, y)) return true;
    }
    if ((mSearch->getVisible() && mSearch->getRect().pointInRect(x, y) && !(!mQuery.empty() && x > mSearch->getRect().mRight - 40)) ||
        (mAnswer->getVisible() && mAnswer->getRect().pointInRect(x, y))) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            bringToFront(x, y);
            setFocus(true);
            if (click) click();
            return true;
        }
    // Asked for here, not taken from the last frame: clicks can come faster than frames.
    const LLUUID side = treeAt(x, y);
    if (const LLUUID under = side.notNull() ? side : rowAt(x, y); under.notNull())
    {
        bringToFront(x, y);
        setFocus(true);
        mFromTree = side.notNull();
        // It opens or is chosen when let go, so it can also be dragged.
        mPressed = under;
        loadFully({under});
        mPressX = x;
        mPressY = y;
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    if (mList.pointInRect(x, y)) { bringToFront(x, y); setFocus(true); mChosen.clear(); return true; }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloInventoryFlow::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleMouseUp(x, y, mask);
    if (hasMouseCapture())
    {
        const LLUUID id = mPressed;
        mPressed.setNull();
        gFocusMgr.setMouseCapture(nullptr);
        if (id.notNull() && mFromTree) enter(id);
        else if (id.notNull()) press(id, mask);
        return true;
    }
    return LLFloater::handleMouseUp(x, y, mask);
}

bool LLFloaterAeloInventoryFlow::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleDoubleClick(x, y, mask);
    for (const auto& hit : mHits) if (hit.box.pointInRect(x, y)) return handleMouseDown(x, y, mask);
    if (!mMenu.empty()) return handleMouseDown(x, y, mask);
    if (const LLUUID id = rowAt(x, y); id.notNull()) { activate(id, mask); return true; }
    return LLFloater::handleDoubleClick(x, y, mask);
}

bool LLFloaterAeloInventoryFlow::handleRightMouseDown(S32 x, S32 y, MASK mask)
{
    const LLUUID side = isMinimized() ? LLUUID::null : treeAt(x, y);
    if (isMinimized() || (!mList.pointInRect(x, y) && side.isNull())) return LLFloater::handleRightMouseDown(x, y, mask);
    lastUsed = getHandle();
    bringToFront(x, y);
    setFocus(true);
    mMenu.clear();
    const LLUUID id = side.notNull() ? side : rowAt(x, y);
    if (id.isNull() || id == home()) { openNewMenu(LLUUID::null, x, y); return true; }
    if (!mChosen.count(id)) mChosen.clear();
    mCurrent = mAnchor = id;
    loadFully(acting(id));
    openItemMenu(id, x, y);
    return true;
}

void LLFloaterAeloInventoryFlow::onMouseCaptureLost()
{
    mPressed.setNull();
    LLAeloScrollFloater::onMouseCaptureLost();
}

bool LLFloaterAeloInventoryFlow::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    if (mPressed.notNull() && hasMouseCapture())
    {
        if (llmax(std::abs(x - mPressX), std::abs(y - mPressY)) <= 5) return true;
        // The first folder of all stays where it is.
        if (mPressed == home() || mPressed == gInventory.getLibraryRootFolderID()) return true;
        std::vector<EDragAndDropType> types;
        uuid_vec_t ids;
        for (const auto& id : mFromTree ? uuid_vec_t{mPressed} : acting(mPressed))
        {
            const auto* object = gInventory.getObject(id);
            if (!object) continue;
            types.push_back(LLViewerAssetType::lookupDragAndDropType(object->getActualType()));
            ids.push_back(id);
        }
        const bool library = within(mPressed, gInventory.getLibraryRootFolderID());
        mPressed.setNull();
        gFocusMgr.setMouseCapture(nullptr);
        loadFully(ids);
        if (!ids.empty())
        {
            LLToolDragAndDrop::getInstance()->beginMultiDrag(types, ids, library ? LLToolDragAndDrop::SOURCE_LIBRARY : LLToolDragAndDrop::SOURCE_AGENT);
            if (auto* fan = Fan::get()) fan->carry(this, ids);
        }
        return true;
    }
    if (!isMinimized())
    {
        bool hand = !mMenu.empty() && mMenuBox.pointInRect(x, y);
        if (mMenu.empty()) for (const auto& hit : mHits) hand = hand || hit.box.pointInRect(x, y);
        hand = hand || (mMenu.empty() && treeAt(x, y).notNull());
        if (hand) { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
    }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloInventoryFlow::handleToolTip(S32 x, S32 y, MASK mask)
{
    if (mMenu.empty())
        for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
            if (!it->tip.empty() && it->box.pointInRect(x, y)) { LLToolTipMgr::instance().show(it->tip); return true; }
    return LLFloater::handleToolTip(x, y, mask);
}

bool LLFloaterAeloInventoryFlow::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (mView == View::Photos) return LLFloater::handleScrollWheel(x, y, clicks);
    if (isScrolling()) return true;
    mMenu.clear();
    if (mWide && mTreeBox.pointInRect(x, y)) { mTreeTarget = llmax(0.f, mTreeTarget + F32(clicks * treeTall * 3)); return true; }
    mScrollTarget = llmax(0.f, mScrollTarget + F32(clicks * rowHeight * 3));
    return true;
}

bool LLFloaterAeloInventoryFlow::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type, void* cargo_data,
    EAcceptance* accept, std::string& tooltip_msg)
{
    *accept = ACCEPT_NO;
    if (isMinimized() || mView == View::Photos) { mDrop.setNull(); return true; }
    LLUUID folder, rest; // where it would go, and the folder that fans open
    LLRect from;
    const LLUUID side = treeAt(x, y);
    const auto spot = trashSpots.find(this);
    if (spot != trashSpots.end() && spot->second.pointInRect(x, y)) folder = system(LLFolderType::FT_TRASH); // on the trash can: deleted
    else if (side.notNull())
    {
        folder = rest = side;
        const S32 scroll = mTreeBox.mTop + ll_round(mTreeScroll.value), top = scroll - (scroll - y) / treeTall * treeTall;
        from.set(mTreeBox.mLeft, top, mTreeBox.mRight, top - treeTall);
        if (y > mTreeBox.mTop - 24) mTreeTarget -= 7.f;
        if (y < mTreeBox.mBottom + 24) mTreeTarget += 7.f;
        if (side == home()) rest.setNull(); // all of it is listed already
    }
    else if (mList.pointInRect(x, y))
    {
        // Near an edge the list moves along.
        if (y > mList.mTop - 26) mScrollTarget -= 9.f;
        if (y < mList.mBottom + 26) mScrollTarget += 9.f;
        folder = browsing() ? here() : home();
        if (const S32 index = find(rowAt(x, y)); index >= 0)
        {
            const auto& row = mRows[size_t(index)];
            folder = row.folder ? row.id : row.parent;
            if (row.folder)
            {
                rest = row.id;
                from = boxOf(index);
                // Beside the card, or beside the window for a row across it.
                if (index < mLayout.cards) { from.mTop -= 34; from.mLeft += 10; from.mRight -= 10; }
                else { from.mLeft = 0; from.mRight = getRect().getWidth(); }
            }
        }
    }
    else
        for (const auto& [box, id] : mCrumbs) if (box.pointInRect(x, y)) folder = id;
    if (!drop) Fan::over(this, rest, from, side.notNull());
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (folder != mDrop) { mDrop = folder; mDropSince = now; }
    // Without the panels, resting on a closed folder opens it in the list.
    static LLCachedControl<bool> fans(gSavedSettings, "AeloInventoryFan", true);
    if (!fans() && !drop && rest.notNull() && side.isNull() && !mWide && !flat() && now - mDropSince > .8)
    {
        mDropSince = now;
        if (const S32 index = find(rest); index >= 0 && !mRows[size_t(index)].open) toggle(rest);
    }
    if (folder.notNull()) offer(folder, mask, drop, cargo_type, cargo_data, accept, tooltip_msg);
    if (drop) { mDrop.setNull(); mDirty = true; }
    return true;
}

// Just start typing to search; nothing has to be clicked first.
bool LLFloaterAeloInventoryFlow::handleUnicodeCharHere(llwchar letter)
{
    if (letter <= 32 || letter == 127 || mSearch->hasFocus() || mAnswer->hasFocus() || !mSearch->getVisible() || !mMenu.empty() || mAsk != Ask::None)
        return LLFloater::handleUnicodeCharHere(letter);
    mSearch->setFocus(true);
    if (letter == '/') { mSearch->selectAll(); return true; }
    const std::string text = wstring_to_utf8str(LLWString(1, letter));
    mSearch->setText(text);
    mSearch->setCursorToEnd();
    setQuery(text);
    return true;
}

bool LLFloaterAeloInventoryFlow::handleKeyHere(KEY key, MASK mask)
{
    if (mView == View::Photos)
    {
        if (key == KEY_ESCAPE && mask == MASK_NONE) { setView(mBeforePhotos); return true; }
        return LLFloater::handleKeyHere(key, mask);
    }
    if (isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    if (key == KEY_ESCAPE && mask == MASK_NONE)
    {
        if (!mMenu.empty()) { mMenu.clear(); return true; }
        if (mAsk != Ask::None) { mAsk = Ask::None; setFocus(true); return true; }
        if (mGiveTo.notNull()) { mGiveTo.setNull(); return true; }
        if (!mChosen.empty()) { mChosen.clear(); return true; }
        if (!mQuery.empty()) { mSearch->setText(std::string()); setQuery({}); setFocus(true); return true; }
        return LLFloater::handleKeyHere(key, mask);
    }
    if (mask == MASK_CONTROL && key == 'F') { mSearch->setFocus(true); mSearch->selectAll(); return true; }
    if (mAnswer->hasFocus()) return LLFloater::handleKeyHere(key, mask);
    if (mSearch->hasFocus())
    {
        if (key != KEY_DOWN || mask != MASK_NONE) return LLFloater::handleKeyHere(key, mask);
        setFocus(true);
        mCurrent.setNull();
        step(1);
        return true;
    }
    const LLUUID id = mCurrent;
    const S32 index = find(id);
    const auto ids = !mChosen.empty() ? uuid_vec_t(mChosen.begin(), mChosen.end()) : index >= 0 ? uuid_vec_t{id} : uuid_vec_t{};
    if (mask == MASK_CONTROL && key == 'A')
    {
        // With nothing chosen yet, everything on the first level.
        const LLUUID in = index >= 0 ? mRows[size_t(index)].parent : mRows.empty() ? LLUUID::null : mRows.front().parent;
        for (const auto& row : mRows) if (row.parent == in || flat()) mChosen.insert(row.id);
        return true;
    }
    if (mask == MASK_CONTROL && !ids.empty())
    {
        if (key == 'C') { copy(ids, false); return true; }
        if (key == 'X') { copy(ids, true); return true; }
        if (key == 'V')
        {
            const auto* object = gInventory.getObject(id);
            if (auto* rulebook = object ? bridge(gInventory.getCategory(id) ? id : object->getParentUUID()) : nullptr; rulebook && rulebook->isClipboardPasteable())
                rulebook->pasteFromClipboard();
            return true;
        }
    }
    if (mask == MASK_CONTROL && key == KEY_RETURN && index >= 0 && mRows[size_t(index)].folder) { openWindow(id, this); return true; }
    if (mask != MASK_NONE) return LLFloater::handleKeyHere(key, mask);
    const S32 page = llmax(1, mList.getHeight() / rowHeight - 1);
    switch (key)
    {
        case KEY_DOWN: step(mLayout.next(index, 1) - index); return true;
        case KEY_UP: step(mLayout.next(index, -1) - index); return true;
        case KEY_BACKSPACE:
            if (!browsing()) break;
            if (const auto* folder = mPlace.notNull() ? gInventory.getCategory(mPlace) : nullptr)
                enter(folder->getParentUUID().notNull() ? folder->getParentUUID() : home());
            return true;
        case KEY_PAGE_DOWN: step(page); return true;
        case KEY_PAGE_UP: step(-page); return true;
        case KEY_HOME: step(-S32(mRows.size())); return true;
        case KEY_END: step(S32(mRows.size())); return true;
        default: break;
    }
    if (index < 0) return LLFloater::handleKeyHere(key, mask);
    const Row row = mRows[size_t(index)];
    switch (key)
    {
        case KEY_RIGHT:
            if (index < mLayout.cards) { step(1); return true; }
            if (row.folder && !row.open) toggle(id);
            return true;
        case KEY_LEFT:
            if (index < mLayout.cards) { step(-1); return true; }
            if (row.folder && row.open) toggle(id);
            else if (const S32 up = find(row.parent); up >= 0) step(up - index);
            return true;
        case KEY_RETURN:
            if (row.folder) toggle(id);
            else act(id);
            return true;
        case ' ': mark(id); return true;
        case KEY_DELETE: bin(ids); return true;
        case KEY_F2:
            if (canRename(id)) ask(Ask::Rename, {id});
            return true;
        default: return LLFloater::handleKeyHere(key, mask);
    }
}
