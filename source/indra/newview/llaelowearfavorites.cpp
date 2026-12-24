// Wearable favorites: a small window you can leave open. Everything starred in
// your inventory is in it, one double click from being worn.
#include "llviewerprecompiledheaders.h"
#include "llaelowearfavorites.h"
#include "llaelowearfavoritespolicy.h"
#include "llaeloinventoryflow.h"
#include "llappearancemgr.h"
#include "llbutton.h"
#include "llfiltereditor.h"
#include "llframetimer.h"
#include "llgesturemgr.h"
#include "llinventorybridge.h"
#include "llinventoryfunctions.h"
#include "llinventoryicon.h"
#include "llinventorymodel.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llviewercontrol.h"
#include "llviewerfoldertype.h"
#include "llviewerinventory.h"
#include <algorithm>
#include <vector>

namespace
{
using AeloWearFavorites::Entry;
using AeloWearFavorites::Kind;

struct Row
{
    LLUUID id;
    Entry entry;
    std::string icon;
};

Kind kindOf(LLAssetType::EType type)
{
    switch (type)
    {
        case LLAssetType::AT_CLOTHING: return Kind::Clothing;
        case LLAssetType::AT_BODYPART: return Kind::BodyPart;
        case LLAssetType::AT_OBJECT: return Kind::Attachment;
        case LLAssetType::AT_GESTURE: return Kind::Gesture;
        default: return Kind::Other;
    }
}

// A folder counts as worn when something right inside it is on you. Only what
// is right inside is looked at: a starred folder can hold a whole wardrobe.
bool wornInside(const LLUUID& folder)
{
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(folder, folders, items);
    if (!items) return false;
    for (const auto& item : *items)
    {
        if (item && AeloWearFavorites::wears(kindOf(item->getType())) && get_is_item_worn(item.get())) return true;
    }
    return false;
}

// One starred thing as the list shows it; false when it is gone.
bool read(const LLUUID& id, Row& row)
{
    row.id = id;
    if (const auto* folder = gInventory.getCategory(id))
    {
        row.entry = {folder->getName(), Kind::Folder, wornInside(id)};
        row.icon = LLViewerFolderType::lookupIconName(folder->getPreferredType(), false);
        return true;
    }
    const auto* item = gInventory.getItem(id);
    if (!item) return false;
    const Kind kind = kindOf(item->getType());
    const bool on = kind == Kind::Gesture ? LLGestureMgr::instance().isGestureActive(item->getLinkedUUID())
                                          : AeloWearFavorites::wears(kind) && get_is_item_worn(item);
    row.entry = {item->getName(), kind, on};
    row.icon = LLInventoryIcon::getIconName(item->getType(), item->getInventoryType(), item->getFlags(), false);
    return true;
}

uuid_vec_t starred()
{
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    LLFavoritesCollector stars;
    gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, stars);
    uuid_vec_t found;
    found.reserve(folders.size() + items.size());
    for (const auto& folder : folders) if (folder) found.push_back(folder->getUUID());
    for (const auto& item : items) if (item) found.push_back(item->getUUID());
    return found;
}
}

LLFloaterAeloWearFavorites::LLFloaterAeloWearFavorites(const LLSD& key) : LLFloater(key) {}

LLFloaterAeloWearFavorites::~LLFloaterAeloWearFavorites()
{
    gInventory.removeObserver(this);
}

bool LLFloaterAeloWearFavorites::postBuild()
{
    mList = getChild<LLScrollListCtrl>("favorites");
    mFilter = getChild<LLFilterEditor>("filter");
    mWear = getChild<LLButton>("wear");
    mFind = getChild<LLButton>("find");
    mUnstar = getChild<LLButton>("unstar");
    mList->setCommentText("Nothing here yet. Star something in your inventory and it shows up here.");
    mList->setCommitCallback([this](LLUICtrl*, const LLSD&) { buttons(); });
    mList->setDoubleClickCallback([this] { act(picked()); });
    mFilter->setCommitCallback([this](LLUICtrl*, const LLSD&) { mLookAt = 0.; });
    getChild<LLUICtrl>("only_wear")->setCommitCallback([this](LLUICtrl*, const LLSD&) { mLookAt = 0.; });
    mWear->setClickedCallback([this](LLUICtrl*, const LLSD&) { act(picked()); });
    mFind->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const uuid_vec_t ids = picked();
        if (!ids.empty()) LLFloaterAeloInventoryFlow::reveal(ids.front());
    });
    mUnstar->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        for (const auto& id : picked()) set_favorite(id, false);
        mDirty = true;
        mReadAt = 0.;
    });
    gInventory.addObserver(this);
    buttons();
    return true;
}

void LLFloaterAeloWearFavorites::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mDirty = true;
    mReadAt = 0.;
}

void LLFloaterAeloWearFavorites::changed(U32)
{
    mDirty = true;
}

uuid_vec_t LLFloaterAeloWearFavorites::picked() const
{
    uuid_vec_t ids;
    if (mList) for (const auto* line : mList->getAllSelected()) if (line) ids.push_back(line->getUUID());
    return ids;
}

void LLFloaterAeloWearFavorites::draw()
{
    const F64 now = LLFrameTimer::getElapsedSeconds().value();
    if (mDirty && now >= mReadAt)
    {
        // Walking the whole inventory is the costly part, so it waits for a
        // change, and for a breath between changes while things still arrive.
        mStarred = starred();
        mDirty = false;
        mReadAt = now + 1.5;
        mLookAt = 0.;
    }
    if (now >= mLookAt)
    {
        fill();
        mLookAt = now + 0.7;
    }
    LLFloater::draw();
}

void LLFloaterAeloWearFavorites::fill()
{
    const std::string typed = mFilter->getText();
    const bool onlyWear = gSavedSettings.getBOOL("AeloWearFavoritesOnlyWear");
    std::vector<Row> rows;
    rows.reserve(mStarred.size());
    for (const auto& id : mStarred)
    {
        Row row;
        if (!read(id, row)) continue;
        if (onlyWear && !AeloWearFavorites::wears(row.entry.kind)) continue;
        if (!AeloWearFavorites::matches(row.entry.name, typed)) continue;
        rows.push_back(row);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return AeloWearFavorites::before(a.entry, b.entry); });

    std::string shown;
    for (const auto& row : rows) shown += row.id.asString() + (row.entry.worn ? "+" : "-") + row.entry.name + "\n";
    if (shown != mShown)
    {
        mShown = shown;
        const uuid_vec_t kept = picked();
        const S32 scrolled = mList->getScrollPos();
        mList->deleteAllItems();
        for (const auto& row : rows)
        {
            LLSD line;
            line["id"] = row.id;
            line["columns"][0]["column"] = "icon";
            line["columns"][0]["type"] = "icon";
            line["columns"][0]["value"] = row.icon;
            line["columns"][1]["column"] = "name";
            line["columns"][1]["value"] = row.entry.name;
            line["columns"][2]["column"] = "state";
            line["columns"][2]["value"] = std::string(AeloWearFavorites::state(row.entry));
            mList->addElement(line);
        }
        if (!kept.empty()) mList->selectMultiple(kept);
        mList->setScrollPos(scrolled);
        setTitle(mStarred.empty() ? std::string("Wearable favorites") : llformat("Wearable favorites (%d)", S32(rows.size())));
    }
    buttons();
}

void LLFloaterAeloWearFavorites::buttons()
{
    std::vector<Entry> chosen;
    for (const auto& id : picked())
    {
        Row row;
        if (read(id, row)) chosen.push_back(row.entry);
    }
    const std::string what = AeloWearFavorites::verb(chosen);
    mWear->setLabel(LLStringExplicit(what.empty() ? "Wear" : what));
    mWear->setEnabled(!what.empty());
    mFind->setEnabled(chosen.size() == 1);
    mUnstar->setEnabled(!chosen.empty());
}

void LLFloaterAeloWearFavorites::act(const uuid_vec_t& ids)
{
    std::vector<Row> rows;
    std::vector<Entry> chosen;
    for (const auto& id : ids)
    {
        Row row;
        if (!read(id, row)) continue;
        rows.push_back(row);
        chosen.push_back(row.entry);
    }
    // One thing is done to everything picked, the one the button names.
    const std::string what = AeloWearFavorites::verb(chosen);
    if (what.empty()) return;
    auto& looks = LLAppearanceMgr::instance();
    auto& gestures = LLGestureMgr::instance();
    uuid_vec_t items;
    S32 opened = 0;
    for (const auto& row : rows)
    {
        if (what != AeloWearFavorites::verb(row.entry)) continue;
        const LLUUID real = gInventory.getLinkedItemID(row.id);
        if (row.entry.kind == Kind::Folder)
        {
            // Added to what you have on: nothing else is taken off.
            if (what == "Wear") looks.wearInventoryCategory(gInventory.getCategory(row.id), false, true);
            else looks.takeOffOutfit(row.id);
        }
        else if (what == "Wear" || what == "Take off") items.push_back(real);
        else if (what == "Turn on") gestures.activateGesture(real);
        else if (what == "Turn off") gestures.deactivateGesture(real);
        else if (opened++ < 6) // a slip of the hand should not open fifty windows
        {
            if (const auto* item = gInventory.getItem(row.id)) LLInvFVBridgeAction::doAction(item->getType(), row.id, &gInventory);
        }
    }
    if (!items.empty())
    {
        if (what == "Wear") looks.wearItemsOnAvatar(items, true, false);
        else looks.removeItemsFromAvatar(items);
    }
    mLookAt = 0.;
}
