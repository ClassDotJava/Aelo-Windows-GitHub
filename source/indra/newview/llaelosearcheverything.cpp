/** Halo: Search everything. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelosearcheverything.h"
#include "llaelomotion.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llcallingcard.h"
#include "llfloateraelosettings.h"
#include "llfloateraurexarp.h" // AeloRPDraw: theme colours and drawing
#include "llfloaterreg.h"
#include "llinventorybridge.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "llrptoolcatalog.h"
#include "llteleporthistory.h"
#include "llui.h"
#include "llviewerinventory.h"

namespace
{
constexpr S32 rowHeight = 46, perGroup = 6;
const char* const groupTitles[] = {"PLACES", "INVENTORY", "PEOPLE", "TOOLS", "SETTINGS"};
const char* const chipLabels[] = {"Places", "Inventory", "People", "Tools", "Settings"};

std::string lower(std::string text)
{
    LLStringUtil::toLower(text);
    return text;
}
bool contains(const std::string& text, const std::string& wanted) { return lower(text).find(wanted) != std::string::npos; }
}

void LLFloaterAeloSearchEverything::show()
{
    LLFloaterReg::showInstance("aelo_search_everything", LLSD(), true);
}

bool LLFloaterAeloSearchEverything::postBuild()
{
    mQuery = getChild<LLLineEditor>("query");
    // Enter in the box acts on the chosen result.
    mQuery->setCommitOnFocusLost(false);
    mQuery->setCommitCallback([this](LLUICtrl*, const LLSD&) { run(size_t(llmax(0, mSelected))); });
    return true;
}

void LLFloaterAeloSearchEverything::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mOpen.spring.snap(0.f);
    mOpen.show(true);
    mSelected = 0;
    mScroll = 0;
    mLastQuery = "\x01";
    if (mQuery)
    {
        mQuery->selectAll();
        mQuery->setFocus(true);
    }
}

void LLFloaterAeloSearchEverything::search()
{
    mResults.clear();
    const std::string wanted = lower(mQuery ? mQuery->getText() : std::string());
    const auto want = [this](Kind kind) { return mFilter < 0 || mFilter == S32(kind); };
    const size_t cap = mFilter < 0 ? perGroup : 40;

    // Places: landmarks first, then where you have been this session.
    if (want(Kind::Place))
    {
        size_t added = 0;
        if (wanted.size() >= 2)
        {
            LLInventoryModel::cat_array_t folders;
            LLInventoryModel::item_array_t items;
            LLIsType landmarks(LLAssetType::AT_LANDMARK);
            gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, landmarks);
            for (const auto& item : items)
            {
                if (added >= cap) break;
                if (!item || !contains(item->getName(), wanted)) continue;
                const LLUUID asset = item->getAssetUUID();
                mResults.push_back({Kind::Place, item->getName(), "Landmark", "Teleport", [asset] { gAgent.teleportViaLandmark(asset); }});
                ++added;
            }
        }
        const auto& history = LLTeleportHistory::getInstance()->getItems();
        for (S32 i = S32(history.size()) - 1; i >= 0 && added < cap; --i)
        {
            const auto& place = history[size_t(i)];
            if (place.mTitle.empty() || (!wanted.empty() && !contains(place.mTitle, wanted))) continue;
            mResults.push_back({Kind::Place, place.mTitle, "Where you have been", "Teleport", [i] { LLTeleportHistory::getInstance()->goToItem(i); }});
            ++added;
        }
        if (!wanted.empty())
            mResults.push_back({Kind::Place, "Go to a place named \xE2\x80\x9C" + (mQuery ? mQuery->getText() : std::string()) + "\xE2\x80\x9D",
                "Region names, coordinates and links", "Open", [] { LLFloaterReg::showInstance("aelo_go_to"); }});
    }
    if (wanted.size() < 2)
    {
        // Before typing: a few handy tools to start from.
        if (want(Kind::Tool))
            for (const char* id : {"aelo_outfits", "aelo_inventory_flow", "aelo_photo_studio", "aelo_settings"})
                for (const auto& tool : RPToolCatalog::tools)
                    if (tool.floater && std::string(tool.floater) == id)
                    {
                        const std::string floater = tool.floater;
                        mResults.push_back({Kind::Tool, tool.title, "Tool", "Open", [floater] { LLFloaterReg::showInstance(floater); }});
                        break;
                    }
        return;
    }
    // Inventory: wear what can be worn, open the rest.
    if (want(Kind::Inventory))
    {
        struct Named final : public LLInventoryCollectFunctor
        {
            std::string wanted;
            size_t found = 0, cap = 0;
            bool operator()(LLInventoryCategory*, LLInventoryItem* item) override
            {
                if (!item || found >= cap || item->getType() == LLAssetType::AT_LANDMARK) return false;
                if (!contains(item->getName(), wanted)) return false;
                ++found;
                return true;
            }
        } named;
        named.wanted = wanted;
        named.cap = cap;
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t items;
        gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, named);
        for (const auto& item : items)
        {
            if (!item) continue;
            const LLUUID id = item->getUUID();
            const auto type = item->getType();
            const bool worn = get_is_item_worn(id);
            const bool wearable = type == LLAssetType::AT_CLOTHING || type == LLAssetType::AT_BODYPART || type == LLAssetType::AT_OBJECT;
            const char* readable = LLAssetType::lookupHumanReadable(type);
            mResults.push_back({Kind::Inventory, item->getName(), readable ? readable : "Item",
                wearable ? (worn ? "Take off" : "Wear") : "Open", [id, type, wearable, worn]
                {
                    if (!wearable) LLInvFVBridgeAction::doAction(type, id, &gInventory);
                    else if (worn) LLAppearanceMgr::instance().removeItemFromAvatar(id);
                    else LLAppearanceMgr::instance().wearItemOnAvatar(id, true, false);
                }});
        }
    }
    // People: your friends, by display or user name.
    if (want(Kind::Person))
    {
        LLCollectAllBuddies buddies;
        LLAvatarTracker::instance().applyFunctor(buddies);
        size_t added = 0;
        for (const auto* list : {&buddies.mOnline, &buddies.mOffline})
            for (const auto& [id, legacy] : *list)
            {
                if (added >= cap) break;
                LLAvatarName name;
                const bool known = LLAvatarNameCache::get(id, &name);
                const std::string display = known ? name.getDisplayName() : legacy;
                if (!contains(display, wanted) && !contains(legacy, wanted)) continue;
                const LLUUID person = id;
                mResults.push_back({Kind::Person, display, list == &buddies.mOnline ? "Friend \xC2\xB7 online" : "Friend",
                    "Chat", [person] { LLAvatarActions::startIM(person); }});
                ++added;
            }
    }
    // Tools, by name or keyword.
    if (want(Kind::Tool))
    {
        size_t added = 0;
        for (const auto& tool : RPToolCatalog::tools)
        {
            if (added >= cap) break;
            if (!tool.floater) continue;
            if (!contains(tool.title, wanted) && !(tool.keywords && contains(tool.keywords, wanted))) continue;
            const std::string floater = tool.floater;
            mResults.push_back({Kind::Tool, tool.title, "Tool", "Open", [floater] { LLFloaterReg::showInstance(floater); }});
            ++added;
        }
    }
    // Settings: opens Preferences at the section that shows it.
    if (want(Kind::Setting))
        for (const auto& match : aeloSearchSettings(wanted, cap))
        {
            const std::string section = match.section;
            mResults.push_back({Kind::Setting, match.label, match.detail.empty() ? std::string("Setting") : match.detail,
                "Open", [section] { LLFloaterReg::showInstance("aelo_settings", LLSD(section), true); }});
        }
}

void LLFloaterAeloSearchEverything::run(size_t index)
{
    if (index >= mResults.size()) return;
    const auto act = mResults[index].act;
    closeFloater();
    if (act) act();
}

void LLFloaterAeloSearchEverything::move(S32 by)
{
    if (mResults.empty()) return;
    mSelected = llclamp(mSelected + by, 0, S32(mResults.size()) - 1);
}

void LLFloaterAeloSearchEverything::draw()
{
    if (isMinimized()) { LLFloater::draw(); return; }
    const std::string query = mQuery ? mQuery->getText() : std::string();
    if (query != mLastQuery)
    {
        mLastQuery = query;
        search();
        mSelected = 0;
        mScroll = 0;
    }
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mMouseX = mx;
    mMouseY = my;
    mHits.clear();
    AeloMotion::step(mOpen, AeloMotion::snappy);
    const F32 a = mOpen.alpha();

    AurexaProfileDraw::rounded(getLocalRect(), 18.f, c.rim % a, c.rim % a);
    LLRect inner = getLocalRect();
    inner.stretch(-1);
    AurexaProfileDraw::rounded(inner, 17.f, c.surface % a, c.surface % a);
    AeloRPDraw::icon("path:c11,11,6|20,20 16,16", LLRect(20, H - 22, 40, H - 42), c.muted % a);

    // Filter chips.
    S32 x = 16;
    const auto chip = [&](const std::string& label, S32 value)
    {
        const S32 w = AeloRPDraw::textWidth(label, true) + 22;
        const LLRect box(x, H - 76, x + w, H - 104);
        const bool on = mFilter == value, over = box.pointInRect(mMouseX, mMouseY);
        const LLColor4 face = on ? c.accent : c.text % (over ? .12f : .06f);
        AurexaProfileDraw::rounded(box, 14.f, face % a, face % a);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), (on ? (c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f)) : c.muted) % a,
            on, w - 6, 1);
        mHits.push_back({box, [this, value] { mFilter = value; mLastQuery = "\x01"; }});
        x += w + 6;
    };
    chip("All", -1);
    for (S32 k = 0; k < 5; ++k) chip(chipLabels[k], k);

    // Results, grouped under headings; only rows on screen are drawn.
    const S32 listTop = H - 116, listBottom = 44;
    {
        LLLocalClipRect clip(LLRect(0, listTop, W, listBottom));
        S32 y = listTop + mScroll;
        S32 lastKind = -1;
        for (size_t i = 0; i < mResults.size(); ++i)
        {
            const auto& r = mResults[i];
            if (S32(r.kind) != lastKind)
            {
                lastKind = S32(r.kind);
                y -= 26;
                if (y < listTop + 30) AeloRPDraw::text(groupTitles[lastKind], 20, y + 12, c.muted % a, true, 200);
            }
            const LLRect box(10, y, W - 10, y - rowHeight);
            y -= rowHeight + 2;
            if (box.mBottom > listTop || box.mTop < listBottom) continue;
            const bool selected = S32(i) == mSelected;
            if (selected)
            {
                AeloMotion::step(mSelectY, F32(box.mTop), AeloMotion::snappy);
                const S32 top = ll_round(mSelectY.value);
                AurexaProfileDraw::rounded(LLRect(box.mLeft, top, box.mRight, top - rowHeight), 12.f, c.accent % (.16f * a), c.accent % (.16f * a));
            }
            else if (box.pointInRect(mMouseX, mMouseY))
                AurexaProfileDraw::rounded(box, 12.f, c.text % (.05f * a), c.text % (.05f * a));
            const S32 verbW = AeloRPDraw::textWidth(r.verb, false) + 8;
            AeloRPDraw::text(r.title, box.mLeft + 14, box.getCenterY() + 8, c.text % a, true, box.getWidth() - verbW - 40);
            AeloRPDraw::text(r.detail, box.mLeft + 14, box.getCenterY() - 10, c.muted % a, false, box.getWidth() - verbW - 40);
            AeloRPDraw::text(selected ? r.verb + "  \xE2\x86\xB5" : r.verb, box.mRight - 14, box.getCenterY(), (selected ? c.text : c.muted) % a,
                selected, verbW + 30, 2);
            mHits.push_back({box, [this, i] { mSelected = S32(i); run(i); }});
        }
        if (mResults.empty())
            AeloRPDraw::text(query.size() < 2 ? "Type to search places, inventory, people, tools and settings."
                : "Nothing found. Try fewer letters.", W / 2, (listTop + listBottom) / 2, c.muted % a, false, W - 40, 1);
    }
    gl_rect_2d(1, 40, W - 1, 39, c.text % (.07f * a));
    AeloRPDraw::text("\xE2\x86\x91 \xE2\x86\x93 move  \xC2\xB7  Enter to act  \xC2\xB7  Esc to close", 18, 20, c.muted % a, false, W - 36);
    if (!mOpen.resting()) dirtyRect();
    LLFloater::draw();
}

bool LLFloaterAeloSearchEverything::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (mQuery && mQuery->getRect().pointInRect(x, y)) return LLFloater::handleMouseDown(x, y, mask);
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            click();
            return true;
        }
    return LLFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloSearchEverything::handleKeyHere(KEY key, MASK mask)
{
    if (key == KEY_ESCAPE) { closeFloater(); return true; }
    if (key == KEY_DOWN) { move(1); return true; }
    if (key == KEY_UP) { move(-1); return true; }
    if (key == KEY_RETURN && mask == MASK_NONE) { run(size_t(llmax(0, mSelected))); return true; }
    if (key == KEY_TAB && mask == MASK_NONE)
    {
        mFilter = mFilter >= 4 ? -1 : mFilter + 1;
        mLastQuery = "\x01";
        return true;
    }
    return LLFloater::handleKeyHere(key, mask);
}

bool LLFloaterAeloSearchEverything::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    mScroll = llmax(0, mScroll + clicks * rowHeight);
    return true;
}
