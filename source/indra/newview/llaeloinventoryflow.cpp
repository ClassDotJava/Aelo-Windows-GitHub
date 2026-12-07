/** Inventory, Halo style. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloinventoryflow.h"
#include "llaeloinventoryframe.h"
#include "llaelomotion.h"
#include "llaelohaloicons.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h" // AeloRPDraw: theme colours and drawing
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llinventorybridge.h"
#include "llinventoryfunctions.h"
#include "llinventorypanel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "lltooldraganddrop.h"
#include "llui.h"
#include "llviewerassettype.h"
#include "llviewerinventory.h"
#include "llviewertexture.h"
#include "llwindow.h"
#include <algorithm>

namespace
{
constexpr S32 rowHeight = 34, actionHeight = 40, indent = 18, maxFlat = 600;

std::string permissions(const LLViewerInventoryItem* item)
{
    if (!item) return {};
    const auto& p = item->getPermissions();
    std::string text;
    const auto add = [&text](bool on, const char* word) { if (on) text += (text.empty() ? "" : " \xC2\xB7 ") + std::string(word); };
    add(p.allowCopyBy(gAgentID), "copy");
    add(p.allowModifyBy(gAgentID), "mod");
    add(p.allowOperationBy(PERM_TRANSFER, gAgentID), "transfer");
    return text.empty() ? std::string("no copy") : text;
}

bool matches(const std::string& name, const std::string& query)
{
    if (query.empty()) return true;
    std::string a = name, b = query;
    LLStringUtil::toLower(a);
    LLStringUtil::toLower(b);
    return a.find(b) != std::string::npos;
}

bool wearable(LLAssetType::EType type)
{
    return type == LLAssetType::AT_CLOTHING || type == LLAssetType::AT_BODYPART || type == LLAssetType::AT_OBJECT;
}
}

bool LLFloaterAeloInventoryFlow::postBuild()
{
    mSearch = getChild<LLLineEditor>("search");
    mSearch->setKeystrokeCallback([](LLLineEditor* editor, void* data)
    {
        auto* self = static_cast<LLFloaterAeloInventoryFlow*>(data);
        self->mQuery = editor->getText();
        self->mScrollTarget = 0.f;
        self->mDirty = true;
    }, this);
    return true;
}

void LLFloaterAeloInventoryFlow::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mDirty = true;
    if (mOpen.empty())
        if (const LLUUID clothing = gInventory.findCategoryUUIDForType(LLFolderType::FT_CLOTHING); clothing.notNull())
            mOpen.insert(clothing);
}

LLFloaterAeloInventoryFlow::Row LLFloaterAeloInventoryFlow::rowFor(const LLInventoryObject* object, S32 depth) const
{
    Row row;
    row.id = object->getUUID();
    row.parent = object->getParentUUID();
    row.name = object->getName();
    row.depth = depth;
    row.type = object->getType();
    if (const auto* folder = dynamic_cast<const LLViewerInventoryCategory*>(object))
    {
        row.folder = true;
        row.open = mOpen.count(row.id) != 0;
        const S32 count = folder->getDescendentCount();
        row.detail = count >= 0 ? std::to_string(count) : std::string();
    }
    else if (const auto* item = dynamic_cast<const LLViewerInventoryItem*>(object))
    {
        row.worn = get_is_item_worn(item);
        row.fresh = time_corrected() - item->getCreationDate() < 3 * 24 * 3600;
        row.detail = permissions(item);
    }
    return row;
}

void LLFloaterAeloInventoryFlow::addFolder(const LLUUID& folder, S32 depth)
{
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(folder, folders, items);
    std::vector<const LLInventoryObject*> children;
    if (folders) for (const auto& f : *folders) if (f) children.push_back(f.get());
    if (items) for (const auto& i : *items) if (i) children.push_back(i.get());
    // Folders first, then by name, like the classic inventory.
    std::stable_sort(children.begin(), children.end(), [](const LLInventoryObject* a, const LLInventoryObject* b)
    {
        const bool fa = a->getType() == LLAssetType::AT_CATEGORY, fb = b->getType() == LLAssetType::AT_CATEGORY;
        if (fa != fb) return fa;
        return LLStringUtil::compareInsensitive(a->getName(), b->getName()) < 0;
    });
    for (const auto* child : children)
    {
        if (mRows.size() > 20000) return;
        mRows.push_back(rowFor(child, depth));
        if (mRows.back().folder && mRows.back().open) addFolder(child->getUUID(), depth + 1);
    }
}

void LLFloaterAeloInventoryFlow::rebuild()
{
    mDirty = false;
    mNextRebuild = LLFrameTimer::getElapsedSeconds() + 1.;
    mRows.clear();
    const LLUUID root = gInventory.getRootFolderID();
    if (root.isNull()) return;
    if (mQuery.empty() && mFilter == Filter::Everything)
    {
        addFolder(root, 0);
        return;
    }
    if (mQuery.empty() && mFilter == Filter::Received)
    {
        // Received items: what people and stores sent you, newest first, as a tree.
        const LLUUID inbox = gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX);
        if (inbox.notNull())
        {
            if (auto* folder = gInventory.getCategory(inbox)) folder->fetch();
            addFolder(inbox, 0);
        }
        return;
    }
    // Searches and filters are one flat list, newest first for Recent.
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    struct Collect final : public LLInventoryCollectFunctor
    {
        Filter filter;
        std::string query;
        bool operator()(LLInventoryCategory* folder, LLInventoryItem* item) override
        {
            const LLInventoryObject* object = item ? static_cast<LLInventoryObject*>(item) : static_cast<LLInventoryObject*>(folder);
            if (!object || !matches(object->getName(), query)) return false;
            if (filter == Filter::Everything) return true;
            if (filter == Filter::Received)
            {
                const LLUUID inbox = gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX);
                return inbox.notNull() && gInventory.isObjectDescendentOf(object->getUUID(), inbox);
            }
            if (!item) return false;
            if (filter == Filter::Worn) return get_is_item_worn(item->getUUID());
            if (filter == Filter::Favorites) return get_is_favorite(item);
            return time_corrected() - item->getCreationDate() < 14 * 24 * 3600;
        }
    } collect;
    collect.filter = mFilter;
    collect.query = mQuery;
    gInventory.collectDescendentsIf(root, folders, items, LLInventoryModel::EXCLUDE_TRASH, collect);
    for (const auto& folder : folders)
    {
        if (mRows.size() >= size_t(maxFlat)) break;
        if (folder) mRows.push_back(rowFor(folder.get(), 0));
    }
    std::vector<LLViewerInventoryItem*> sorted;
    for (const auto& item : items) if (item) sorted.push_back(item.get());
    if (mFilter == Filter::Recent)
        std::sort(sorted.begin(), sorted.end(), [](auto* a, auto* b) { return a->getCreationDate() > b->getCreationDate(); });
    for (auto* item : sorted)
    {
        if (mRows.size() >= size_t(maxFlat)) break;
        mRows.push_back(rowFor(item, 0));
    }
}

void LLFloaterAeloInventoryFlow::toggle(const LLUUID& folder)
{
    if (mOpen.erase(folder) == 0)
    {
        mOpen.insert(folder);
        if (auto* category = gInventory.getCategory(folder)) category->fetch();
        mReveal[folder].snap(0.f); // its rows slide and fade in
    }
    mDirty = true;
}

void LLFloaterAeloInventoryFlow::select(S32 index)
{
    if (mRows.empty()) return;
    index = llclamp(index, 0, S32(mRows.size()) - 1);
    mSelected = mRows[size_t(index)].id;
    // Keep the chosen row on screen.
    const F32 top = F32(index * rowHeight), visible = F32(llmax(rowHeight, mListTop - mListBottom - actionHeight));
    if (top < mScrollTarget) mScrollTarget = top;
    if (top + rowHeight + actionHeight > mScrollTarget + visible) mScrollTarget = top + rowHeight + actionHeight - visible;
}

void LLFloaterAeloInventoryFlow::wear(const Row& row, bool replace)
{
    if (row.folder)
    {
        if (auto* folder = gInventory.getCategory(row.id)) LLAppearanceMgr::instance().wearInventoryCategory(folder, false, !replace);
        return;
    }
    if (row.worn) LLAppearanceMgr::instance().removeItemFromAvatar(row.id);
    else LLAppearanceMgr::instance().wearItemOnAvatar(row.id, true, replace);
    mDirty = true;
}

void LLFloaterAeloInventoryFlow::open(const Row& row)
{
    if (row.folder) { toggle(row.id); return; }
    LLInvFVBridgeAction::doAction(row.type, row.id, &gInventory);
}

void LLFloaterAeloInventoryFlow::showClassic(const LLUUID& id)
{
    LLInventoryPanel::openInventoryPanelAndSetSelection(true, id, true);
}

void LLFloaterAeloInventoryFlow::chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const bool over = box.pointInRect(mMouseX, mMouseY);
    const LLColor4 face = on ? c.accent : c.text % (over ? .12f : .06f);
    AurexaProfileDraw::rounded(box, box.getHeight() * .5f, face, face);
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), on ? (c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f)) : c.muted,
        on, box.getWidth() - 8, 1);
    mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloInventoryFlow::action(const LLRect& box, const std::string& label, bool primary, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const bool over = box.pointInRect(mMouseX, mMouseY);
    if (primary)
    {
        const LLColor4 face = over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent;
        AurexaProfileDraw::rounded(box, 8.f, face, face);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f), true, box.getWidth() - 6, 1);
    }
    else
    {
        AurexaProfileDraw::rounded(box, 8.f, c.text % (over ? .3f : .16f), c.text % (over ? .3f : .16f));
        LLRect hole(box);
        hole.stretch(-1);
        AurexaProfileDraw::rounded(hole, 7.f, c.surface, c.surface);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), c.text, false, box.getWidth() - 6, 1);
    }
    mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloInventoryFlow::drawRow(const Row& row, const LLRect& box, F32 alpha)
{
    const auto c = AeloRPDraw::colors();
    const bool selected = row.id == mSelected, over = box.pointInRect(mMouseX, mMouseY);
    if (selected) AurexaProfileDraw::rounded(box, 10.f, c.accent % (.16f * alpha), c.accent % (.16f * alpha));
    else if (over) AurexaProfileDraw::rounded(box, 8.f, c.text % (.06f * alpha), c.text % (.06f * alpha));
    S32 x = box.mLeft + 8 + row.depth * indent;
    const S32 y = box.mTop - rowHeight / 2;
    if (row.folder)
        AeloRPDraw::icon(row.open ? "path:6,9 12,15 18,9" : "path:9,6 15,12 9,18", LLRect(x, y + 6, x + 12, y - 6), c.muted % alpha, 2.4f);
    x += 16;
    // The Halo icon set, the same family as the HUD.
    const char* typeName = LLAssetType::lookup(row.type);
    AeloRPDraw::icon(AeloHaloIcons::forItem(typeName ? typeName : "", row.folder, row.open), LLRect(x, y + 9, x + 18, y - 9),
        (selected ? c.accent : AurexaProfileDraw::mix(c.muted, c.text, .25f)) % alpha, 2.f);
    x += 26;
    const S32 right = box.mRight - 10;
    S32 tagLeft = right;
    if (row.worn || row.fresh)
    {
        const std::string tag = row.worn ? "Worn" : "New";
        const S32 w = AeloRPDraw::textWidth(tag, true) + 14;
        const LLRect pill(right - w, y + 10, right, y - 10);
        const LLColor4 tint = row.worn ? c.good : c.accent;
        AurexaProfileDraw::rounded(pill, 10.f, tint % (.18f * alpha), tint % (.18f * alpha));
        AeloRPDraw::text(tag, pill.getCenterX(), y, tint % alpha, true, w, 1);
        tagLeft = pill.mLeft - 8;
    }
    else if (!row.detail.empty())
    {
        const S32 w = llmin(140, AeloRPDraw::textWidth(row.detail, false) + 4);
        AeloRPDraw::text(row.detail, right, y, c.muted % alpha, false, w, 2);
        tagLeft = right - w - 8;
    }
    AeloRPDraw::text(row.name, x, y, c.text % alpha, row.folder || selected, llmax(20, tagLeft - x));
}

void LLFloaterAeloInventoryFlow::drawPreview(const Row& row)
{
    const auto c = AeloRPDraw::colors();
    const auto* item = gInventory.getItem(row.id);
    if (!item) return;
    const LLRect body = AeloInventoryFrame::body(getLocalRect(), getHeaderHeight());
    const S32 w = 220, h = item->getThumbnailUUID().notNull() ? 216 : 84;
    S32 left = mMouseX + 18, top = mMouseY + 20;
    if (left + w > body.mRight - 8) left = mMouseX - w - 18;
    left = llclamp(left, body.mLeft + 8, body.mRight - w - 8);
    top = llclamp(top, body.mBottom + h + 8, body.mTop - 8);
    const LLRect card(left, top, left + w, top - h);
    AurexaProfileDraw::rounded(card, 14.f, c.rim, c.rim);
    LLRect face(card);
    face.stretch(-1);
    AurexaProfileDraw::rounded(face, 13.f, c.surface, c.surface);
    S32 y = card.mTop - 10;
    if (item->getThumbnailUUID().notNull())
    {
        auto* texture = LLViewerTextureManager::getFetchedTexture(item->getThumbnailUUID());
        const LLRect picture(card.mLeft + 10, y, card.mRight - 10, y - 132);
        if (texture && texture->hasGLTexture()) gl_draw_scaled_image(picture.mLeft, picture.mBottom, picture.getWidth(), picture.getHeight(), texture);
        else AurexaProfileDraw::rounded(picture, 10.f, c.text % .06f, c.text % .06f);
        if (texture) texture->addTextureStats(256.f * 256.f);
        y = picture.mBottom - 8;
    }
    AeloRPDraw::text(item->getName(), card.mLeft + 12, y - 10, c.text, true, w - 24);
    AeloRPDraw::text(LLAssetType::lookupHumanReadable(item->getType()) ? std::string(LLAssetType::lookupHumanReadable(item->getType())) : std::string(),
        card.mLeft + 12, y - 30, c.muted, false, w - 24);
    AeloRPDraw::text(permissions(dynamic_cast<const LLViewerInventoryItem*>(item)), card.mLeft + 12, y - 48, c.muted, false, w - 24);
}

void LLFloaterAeloInventoryFlow::draw()
{
    const bool nativeChrome = AeloInventoryFrame::active() || isMinimized();
    setBackgroundVisible(nativeChrome);
    AeloInventoryFrame::syncTitle(getDragHandle(), getTitle(), isMinimized());
    LLFloater::draw();
    if (isMinimized()) return;

    // Draw the hover card above the native search field and list.
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (mHovered.notNull() && mHovered != mSelected)
    {
        if (mHoverSince <= 0.) mHoverSince = now;
        if (now - mHoverSince > .45)
            for (const auto& row : mRows)
                if (row.id == mHovered && !row.folder) { drawPreview(row); break; }
    }
    else mHoverSince = 0.;
}

void LLFloaterAeloInventoryFlow::drawFloaterContent()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (mDirty || now >= mNextRebuild) rebuild();
    const auto c = AeloRPDraw::colors();
    const LLRect body = AeloInventoryFrame::body(getLocalRect(), getHeaderHeight());
    const bool framed = AeloInventoryFrame::active();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mMouseX = mx;
    mMouseY = my;
    mHits.clear();

    if (!framed)
    {
        AurexaProfileDraw::rounded(body, 16.f, c.rim, c.rim);
        LLRect inner(body);
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 15.f, c.surface % .98f, c.surface % .98f);
        AeloRPDraw::text(getTitle(), 16, body.mTop - 26, c.text, true, 160, 0, false);
        action(LLRect(body.mRight - 42, body.mTop - 12, body.mRight - 12, body.mTop - 40), "\xC3\x97", false, [this] { closeFloater(); });
    }
    const S32 tidyRight = body.mRight - (framed ? 14 : 48);
    action(LLRect(tidyRight - 84, body.mTop - 12, tidyRight, body.mTop - 40), "Tidy up", false,
        [] { LLFloaterReg::showInstance("aelo_inventory_sort"); });
    const S32 searchTop = body.mTop - (framed ? 9 : 52);
    const LLRect search(body.mLeft + 14, searchTop, framed ? tidyRight - 94 : body.mRight - 14, searchTop - 34);
    if (mSearch && mSearch->getRect() != search) mSearch->setShape(search);

    // Filters.
    const S32 filterLeft = body.mLeft + 14;
    S32 x = filterLeft, filterTop = search.mBottom - 10;
    // How many things are waiting in Received items.
    S32 received = 0;
    if (const LLUUID inbox = gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX); inbox.notNull())
    {
        LLInventoryModel::cat_array_t* folders = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        gInventory.getDirectDescendentsOf(inbox, folders, items);
        received = S32((folders ? folders->size() : 0) + (items ? items->size() : 0));
    }
    const std::string receivedLabel = received > 0 ? llformat("Received \xC2\xB7 %d", received) : std::string("Received");
    for (const auto& [label, filter] : std::array<std::pair<std::string, Filter>, 5>{{
             {"All", Filter::Everything}, {receivedLabel, Filter::Received}, {"Recent", Filter::Recent}, {"Worn", Filter::Worn}, {"Favorites", Filter::Favorites}}})
    {
        const S32 w = AeloRPDraw::textWidth(label, true) + 20;
        if (x != filterLeft && x + w > body.mRight - 14)
        {
            x = filterLeft;
            filterTop -= 32;
        }
        chip(LLRect(x, filterTop, x + w, filterTop - 28), label, mFilter == filter, [this, filter = filter]
        {
            mFilter = filter;
            mScrollTarget = 0.f;
            mDirty = true;
        });
        x += w + 6;
    }
    // Where the chosen row lives.
    {
        std::string trail;
        if (const auto* object = gInventory.getObject(mSelected))
        {
            std::vector<std::string> names;
            for (LLUUID id = object->getParentUUID(); id.notNull() && names.size() < 3;)
            {
                const auto* folder = gInventory.getCategory(id);
                if (!folder || id == gInventory.getRootFolderID()) break;
                names.push_back(folder->getName());
                id = folder->getParentUUID();
            }
            for (auto it = names.rbegin(); it != names.rend(); ++it) trail += (trail.empty() ? "" : " \xE2\x80\xBA ") + *it;
        }
        AeloRPDraw::text(trail.empty() ? std::string("Inventory") : "Inventory \xE2\x80\xBA " + trail,
            body.mLeft + 16, filterTop - 44, c.muted, false, body.getWidth() - 32);
    }

    // The list: only rows on screen are drawn.
    mListTop = filterTop - 58;
    mListBottom = body.mBottom + 44;
    mScrollTarget = llclamp(mScrollTarget, 0.f, F32(llmax(0, S32(mRows.size()) * rowHeight + actionHeight - (mListTop - mListBottom))));
    AeloMotion::step(mScroll, mScrollTarget, AeloMotion::gentle);
    const S32 scroll = ll_round(mScroll.value);
    mHovered.setNull();
    {
        const LLRect list(body.mLeft, mListTop, body.mRight, mListBottom);
        LLLocalClipRect clip(list);
        const size_t firstRowHit = mHits.size();
        S32 top = mListTop + scroll;
        for (size_t i = 0; i < mRows.size(); ++i)
        {
            const auto& row = mRows[i];
            const bool selected = row.id == mSelected;
            const S32 height = rowHeight + (selected ? actionHeight : 0);
            if (top - height > mListTop) { top -= height; continue; }
            if (top < mListBottom) break;
            // A folder that has just opened slides its rows in.
            F32 alpha = 1.f;
            if (row.depth > 0)
                if (auto it = mReveal.find(row.parent); it != mReveal.end())
                {
                    AeloMotion::step(it->second, 1.f, AeloMotion::gentle);
                    alpha = llclamp(it->second.value, 0.f, 1.f);
                }
            const LLRect box(body.mLeft + 8, top, body.mRight - 8, top - rowHeight);
            const LLRect slid(box.mLeft, box.mTop + ll_round((1.f - alpha) * 10.f), box.mRight, box.mBottom + ll_round((1.f - alpha) * 10.f));
            drawRow(row, slid, alpha);
            if (list.pointInRect(mMouseX, mMouseY) && box.pointInRect(mMouseX, mMouseY)) mHovered = row.id;
            const Row copy = row;
            mHits.push_back({box, [this, copy]
            {
                if (mSelected == copy.id && copy.folder) toggle(copy.id);
                mSelected = copy.id;
            }});
            if (selected)
            {
                // The chosen row shows what it can do, right inside itself.
                S32 ax = box.mLeft + 34 + row.depth * indent;
                const S32 ay = box.mBottom - 4;
                const auto put = [&](const std::string& label, bool primary, std::function<void()> click)
                {
                    const S32 w = AeloRPDraw::textWidth(label, primary) + 22;
                    action(LLRect(ax, ay, ax + w, ay - 30), label, primary, std::move(click));
                    ax += w + 6;
                };
                if (row.folder)
                {
                    put("Wear", true, [this, copy] { wear(copy, true); });
                    put("Add", false, [this, copy] { wear(copy, false); });
                }
                else if (wearable(row.type))
                {
                    put(row.worn ? "Take off" : "Wear", true, [this, copy] { wear(copy, true); });
                    if (!row.worn) put("Add", false, [this, copy] { wear(copy, false); });
                }
                else put("Open", true, [this, copy] { open(copy); });
                put("More", false, [this, copy] { showClassic(copy.id); });
            }
            top -= height;
        }
        if (mRows.empty())
            AeloRPDraw::text(mQuery.empty() ? "Nothing here yet." : "Nothing matches that search.", body.getCenterX(),
                list.getCenterY(), c.muted, false, body.getWidth() - 40, 1);
        for (size_t i = firstRowHit; i < mHits.size(); ++i) mHits[i].box.intersectWith(list);
    }
    // Keys at the bottom.
    gl_rect_2d(body.mLeft + 1, body.mBottom + 40, body.mRight - 1, body.mBottom + 39, c.text % .07f);
    AeloRPDraw::text("\xE2\x86\x91 \xE2\x86\x93 move  \xC2\xB7  \xE2\x86\x92 open  \xC2\xB7  Enter wear  \xC2\xB7  drag onto yourself",
        body.mLeft + 16, body.mBottom + 20, c.muted, false, body.getWidth() - 32);
}

bool LLFloaterAeloInventoryFlow::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (mSearch && mSearch->getRect().pointInRect(x, y)) return LLFloater::handleMouseDown(x, y, mask);
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            // A row can also be dragged out (onto yourself, a prim, a person).
            if (y <= mListTop && y >= mListBottom)
                for (const auto& row : mRows)
                    if (row.id == mHovered && !row.folder) { mPressItem = row.id; mPressX = x; mPressY = y; }
            const auto click = it->click;
            click();
            setFocus(true);
            return true;
        }
    return LLFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloInventoryFlow::handleMouseUp(S32 x, S32 y, MASK mask)
{
    mPressItem.setNull();
    return LLFloater::handleMouseUp(x, y, mask);
}

bool LLFloaterAeloInventoryFlow::handleHover(S32 x, S32 y, MASK mask)
{
    if (mPressItem.notNull() && (mask & MASK_ALT) == 0 && llmax(std::abs(x - mPressX), std::abs(y - mPressY)) > 5)
    {
        if (const auto* item = gInventory.getItem(mPressItem))
            LLToolDragAndDrop::getInstance()->beginDrag(LLViewerAssetType::lookupDragAndDropType(item->getType()),
                mPressItem, LLToolDragAndDrop::SOURCE_AGENT);
        mPressItem.setNull();
        return true;
    }
    return LLFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloInventoryFlow::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    mScrollTarget = llmax(0.f, mScrollTarget + F32(clicks * rowHeight * 3));
    return true;
}

bool LLFloaterAeloInventoryFlow::handleKeyHere(KEY key, MASK mask)
{
    if (mask != MASK_NONE) return LLFloater::handleKeyHere(key, mask);
    if (key == '/' && mSearch) { mSearch->setFocus(true); return true; }
    S32 index = -1;
    for (size_t i = 0; i < mRows.size(); ++i) if (mRows[i].id == mSelected) { index = S32(i); break; }
    if (key == KEY_DOWN) { select(index + 1); return true; }
    if (key == KEY_UP) { select(llmax(0, index - 1)); return true; }
    if (index < 0) return LLFloater::handleKeyHere(key, mask);
    const Row row = mRows[size_t(index)];
    if (key == KEY_RIGHT && row.folder && !row.open) { toggle(row.id); return true; }
    if (key == KEY_LEFT)
    {
        if (row.folder && row.open) toggle(row.id);
        else for (S32 i = index; i >= 0; --i) if (mRows[size_t(i)].id == row.parent) { select(i); break; }
        return true;
    }
    if (key == KEY_RETURN)
    {
        if (row.folder) toggle(row.id);
        else if (wearable(row.type)) wear(row, true);
        else open(row);
        return true;
    }
    return LLFloater::handleKeyHere(key, mask);
}
