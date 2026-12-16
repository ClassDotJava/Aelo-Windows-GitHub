/** Aelo Try On (the Try-On Queue). SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelotryon.h"

#include "llaelomotion.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llcallbacklist.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "lllocalcliprect.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llui.h"
#include "llviewerinventory.h"
#include "llvoavatarself.h"
#include <algorithm>
#include <set>

namespace
{
// Layout (design/try-on-portals-2026/tryon-v2.html).
constexpr S32 header = 72, pad = 24, sideWidth = 330, gap = 12, cardHeight = 150, pictureHeight = 112, footer = 112;
const LLColor4 heartPink(1.f, .56f, .76f, 1.f);

const char* const heartIcon = "path:12,20 4.5,12.5 3.5,9 4.5,6 7.5,4.5 10.5,5.5 12,7.5 13.5,5.5 16.5,4.5 19.5,6 20.5,9 19.5,12.5 12,20";
const char* const passIcon = "path:6,6 18,18|18,6 6,18";
const char* const leftIcon = "path:14.5,5 7.5,12 14.5,19";
const char* const rightIcon = "path:9.5,5 16.5,12 9.5,19";
const char* const plusIcon = "path:12,5 12,19|5,12 19,12";
const char* const hangerIcon = "path:12,7 12,5.5 13.5,4 15,5.5 13,8 12,9|12,9 3,15 4,17 20,17 21,15 12,9";

LLColor4 onAccent(const AeloRPDraw::Colors& c) { return c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f); }

bool wearable(LLAssetType::EType type)
{
    return type == LLAssetType::AT_CLOTHING || type == LLAssetType::AT_OBJECT || type == LLAssetType::AT_BODYPART ||
        type == LLAssetType::AT_GESTURE;
}

// What you wear now: the items your Current Outfit links to.
uuid_vec_t wornNow()
{
    uuid_vec_t ids;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t links;
    gInventory.collectDescendents(LLAppearanceMgr::instance().getCOF(), folders, links, LLInventoryModel::EXCLUDE_TRASH);
    for (const auto& link : links)
        if (link && wearable(link->getType())) ids.push_back(link->getLinkedUUID());
    return ids;
}

LLInventoryModel::item_array_t itemsIn(const LLUUID& folder)
{
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    gInventory.collectDescendents(folder, folders, items, LLInventoryModel::EXCLUDE_TRASH);
    return items;
}

S32 countItems(const LLUUID& folder)
{
    const auto items = itemsIn(folder);
    return S32(std::count_if(items.begin(), items.end(), [](const auto& item) { return item && wearable(item->getType()); }));
}

bool isBodyPart(const LLUUID& id)
{
    const auto* item = gInventory.getItem(id);
    return item && item->getType() == LLAssetType::AT_BODYPART;
}

// A soft placeholder figure while a look has no picture yet.
void drawFigure(const LLRect& box, const LLColor4& ink)
{
    const S32 cx = box.getCenterX(), h = box.getHeight();
    const S32 head = llmax(4, h / 11);
    const S32 top = box.mTop - h / 6;
    AurexaProfileDraw::ellipse(LLRect(cx - head, top, cx + head, top - 2 * head), ink);
    AurexaProfileDraw::rounded(LLRect(cx - h / 7, top - 2 * head - 3, cx + h / 7, box.mBottom + h / 10), F32(llmax(2, h / 12)), ink, ink);
}

void roundIcon(const LLRect& box, const char* icon, const LLColor4& face, const LLColor4& ink, F32 stroke = 2.f)
{
    AurexaProfileDraw::ellipse(box, face);
    const S32 s = box.getWidth() / 4;
    AeloRPDraw::icon(icon, LLRect(box.getCenterX() - s, box.getCenterY() + s, box.getCenterX() + s, box.getCenterY() - s), ink, stroke);
}
}

void LLFloaterAeloTryOn::add(const LLUUID& folder)
{
    auto* self = LLFloaterReg::showTypedInstance<LLFloaterAeloTryOn>("aelo_tryon_queue");
    if (self) self->append(folder);
}

bool LLFloaterAeloTryOn::postBuild()
{
    return true;
}

void LLFloaterAeloTryOn::append(const LLUUID& folder)
{
    const auto* category = gInventory.getCategory(folder);
    if (!category || folder == LLAppearanceMgr::instance().getCOF()) return;
    for (const auto& look : mLooks)
        if (look.folder == folder) return;
    const S32 items = countItems(folder);
    if (!items)
    {
        status(category->getName() + " has nothing to wear.");
        return;
    }
    if (mLooks.empty())
    {
        // The first card is how you look now, so you can always go back.
        Look before;
        before.name = "Your look";
        mStart = wornNow();
        before.items = S32(mStart.size());
        mLooks.push_back(before);
        mIndex = 0;
        mPrevious = -1;
        mStarted = false;
    }
    Look look;
    look.folder = folder;
    look.name = category->getName();
    look.items = items;
    mLooks.push_back(look);
    // Every selected folder arrives in this frame; start once they are all in.
    if (!mStarted && !mBeginQueued)
    {
        mBeginQueued = true;
        doOnIdleOneTime([handle = getHandle()]
        {
            if (auto* self = dynamic_cast<LLFloaterAeloTryOn*>(handle.get())) self->begin();
        });
    }
    else status("Added " + look.name + ".");
}

void LLFloaterAeloTryOn::begin()
{
    mBeginQueued = false;
    mStarted = true;
    // A picture of how you look now comes first, then the first look goes on.
    mAutoNext = mLooks.size() > 1;
    mWearingSince = LLFrameTimer::getElapsedSeconds() - 2.;
}

void LLFloaterAeloTryOn::firstLook()
{
    if (!mAutoNext) return;
    mAutoNext = false;
    if (mLooks.size() > 1) go(1);
}

bool LLFloaterAeloTryOn::busy() const
{
    return LLAppearanceMgr::instance().isOutfitLocked();
}

bool LLFloaterAeloTryOn::dressing() const
{
    if (mLooks.empty() || !mStarted) return false;
    const Look& look = mLooks[size_t(mIndex)];
    return busy() || mPictureQueued || mAutoNext || !look.picture.texture;
}

void LLFloaterAeloTryOn::go(S32 index)
{
    if (index < 0 || index >= S32(mLooks.size()) || busy()) return;
    if (index == mIndex && index != 0 && mLooks[size_t(index)].picture.texture) return;
    if (index == 0) { restore(); return; }
    LLPointer<LLViewerInventoryCategory> next = gInventory.getCategory(mLooks[size_t(index)].folder);
    if (next.isNull())
    {
        status("That folder is gone from your inventory.");
        return;
    }
    if (index != mIndex) mPrevious = mIndex;
    mIndex = index;
    mWearingSince = LLFrameTimer::getElapsedSeconds();

    // Every look starts from your own outfit: take off anything you didn't
    // start with (body parts can only be swapped, never taken off)...
    const std::set<LLUUID> start(mStart.begin(), mStart.end());
    uuid_vec_t off;
    std::set<LLWearableType::EType> wornTypes;
    for (const auto& id : wornNow())
    {
        if (isBodyPart(id))
        {
            if (const auto* item = gInventory.getItem(id); item && start.count(id)) wornTypes.insert(item->getWearableType());
            continue;
        }
        if (!start.count(id)) off.push_back(id);
    }
    // ...put back your own body parts unless this look brings its own...
    std::set<LLWearableType::EType> brings;
    for (const auto& item : itemsIn(next->getUUID()))
        if (item && item->getType() == LLAssetType::AT_BODYPART) brings.insert(item->getWearableType());
    uuid_vec_t body;
    for (const auto& id : mStart)
        if (const auto* item = gInventory.getItem(id); item && item->getType() == LLAssetType::AT_BODYPART &&
            !brings.count(item->getWearableType()) && !wornTypes.count(item->getWearableType()))
            body.push_back(id);
    // ...then add this look on top.
    const auto put = [next, body]
    {
        if (!body.empty()) LLAppearanceMgr::instance().wearItemsOnAvatar(body, false, true);
        LLAppearanceMgr::instance().wearInventoryCategory(next.get(), false, true);
    };
    if (off.empty()) put();
    else LLAppearanceMgr::instance().removeItemsFromAvatar(off, put);
}

void LLFloaterAeloTryOn::restore()
{
    if (busy() || mLooks.empty()) return;
    // Take off anything you didn't start with, then wear what you did.
    const std::set<LLUUID> start(mStart.begin(), mStart.end());
    uuid_vec_t off;
    for (const auto& id : wornNow())
        if (!start.count(id) && !isBodyPart(id)) off.push_back(id);
    const uuid_vec_t back = mStart;
    const auto put = [back] { if (!back.empty()) LLAppearanceMgr::instance().wearItemsOnAvatar(back, true, false); };
    if (mIndex != 0) mPrevious = mIndex;
    mIndex = 0;
    mWearingSince = LLFrameTimer::getElapsedSeconds();
    if (off.empty()) put();
    else LLAppearanceMgr::instance().removeItemsFromAvatar(off, put);
    status("Back to your own look.");
}

void LLFloaterAeloTryOn::saveAsOutfit()
{
    std::string name = mLooks.empty() ? std::string("My outfit") : mLooks[size_t(mIndex)].name;
    if (mIndex == 0) LLAppearanceMgr::instance().getBaseOutfitName(name);
    LLSD args;
    args["DESC"] = name;
    LLNotificationsUtil::add("SaveOutfitAs", args, LLSD(), [handle = getHandle()](const LLSD& notification, const LLSD& response)
    {
        if (LLNotificationsUtil::getSelectedOption(notification, response) != 0) return false;
        std::string chosen = response["message"].asString();
        LLStringUtil::trim(chosen);
        if (chosen.empty()) return false;
        LLAppearanceMgr::instance().makeNewOutfitLinks(chosen, false);
        if (auto* self = dynamic_cast<LLFloaterAeloTryOn*>(handle.get())) self->status("Saved to My Outfits as " + chosen + ".");
        return false;
    });
}

void LLFloaterAeloTryOn::setMark(Mark mark)
{
    if (mIndex <= 0 || mIndex >= S32(mLooks.size())) return;
    Look& look = mLooks[size_t(mIndex)];
    look.mark = look.mark == mark ? Mark::None : mark;
    // Love also stars the folder in your inventory.
    set_favorite(look.folder, look.mark == Mark::Love);
    // Pass moves straight on to the next look you haven't passed.
    if (look.mark == Mark::Pass)
        for (S32 i = mIndex + 1; i < S32(mLooks.size()); ++i)
            if (mLooks[size_t(i)].mark != Mark::Pass) { go(i); break; }
}

void LLFloaterAeloTryOn::status(const std::string& text)
{
    mStatus = text;
    mStatusAt = LLFrameTimer::getElapsedSeconds();
}

void LLFloaterAeloTryOn::picture()
{
    mPictureQueued = false;
    if (mLooks.empty() || !AeloAvatarPhoto::available()) { mLoading.reset(); firstLook(); return; }
    if (!mLoading)
    {
        mLoading = std::make_unique<AeloAvatarPhoto::Preload>();
        mLoadingSince = LLFrameTimer::getElapsedSeconds();
    }
    // The whole look arrives and loads first; a piece that never comes stops the wait after 20s.
    const bool waited = LLFrameTimer::getElapsedSeconds() - mLoadingSince > 20.;
    if ((!waited && !AeloAvatarPhoto::outfitSettled()) || !AeloAvatarPhoto::texturesReady(mLoadingSince))
    {
        mPictureQueued = true;
        doOnIdleOneTime([handle = getHandle()]
        {
            if (auto* self = dynamic_cast<LLFloaterAeloTryOn*>(handle.get())) self->picture();
        });
        return;
    }
    const std::size_t key = AeloAvatarPhoto::outfitKey();
    LLPointer<LLImageRaw> raw;
    {
        // The same view for every look: same camera, same light, same pose.
        AeloAvatarPhoto::Studio studio;
        AeloAvatarPhoto::View view;
        view.width = 360;
        view.height = 480;
        view.pose = AeloAvatarPhoto::Pose::Stand;
        raw = AeloAvatarPhoto::shoot(view);
    }
    mLoading.reset();
    if (raw.isNull()) { if (mIndex == 0) firstLook(); return; }
    Picture shot;
    shot.width = raw->getWidth();
    shot.height = raw->getHeight();
    shot.key = key;
    if (!raw->scale(512, 512) || raw->isBufferInvalid()) return;
    auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
    if (texture.isNull() || !texture->hasGLTexture()) return;
    texture->setAddressMode(LLTexUnit::TAM_CLAMP);
    texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
    shot.texture = texture;
    shot.at = LLFrameTimer::getElapsedSeconds();
    if (mIndex >= 0 && mIndex < S32(mLooks.size())) mLooks[size_t(mIndex)].picture = shot;
    if (mIndex == 0) firstLook();
}

void LLFloaterAeloTryOn::onClose(bool app_quitting)
{
    // You keep whatever you have on; the window starts fresh next time.
    mLoading.reset();
    mLooks.clear();
    mStart.clear();
    mIndex = 0;
    mPrevious = -1;
    mSideBySide = false;
    mScroll = 0;
    mStarted = mBeginQueued = mPictureQueued = mAutoNext = false;
    LLAeloScrollFloater::onClose(app_quitting);
}

void LLFloaterAeloTryOn::button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click,
    bool enabled, bool on, const std::string& icon)
{
    const auto c = AeloRPDraw::colors();
    const bool over = enabled && box.pointInRect(mMouseX, mMouseY);
    LLColor4 ink = enabled ? c.text : c.muted;
    if (primary)
    {
        const LLColor4 face = enabled ? (over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent) : c.accent % .35f;
        AurexaProfileDraw::rounded(box, 12.f, face, face);
        ink = onAccent(c);
    }
    else
    {
        const LLColor4 edge = on ? c.accent : c.text % (over ? .3f : .16f);
        AurexaProfileDraw::rounded(box, 12.f, edge, edge);
        LLRect hole = box;
        hole.stretch(-1);
        LLColor4 inside = over ? AurexaProfileDraw::mix(c.surface, c.text, .06f) : c.surface;
        if (on) inside = AurexaProfileDraw::mix(c.surface, c.accent, .18f);
        AurexaProfileDraw::rounded(hole, 11.f, inside, inside);
    }
    // Icon and label sit together in the middle.
    const S32 iconSize = icon.empty() ? 0 : 16, space = icon.empty() ? 0 : 8;
    const S32 width = llmin(box.getWidth() - 20, AeloRPDraw::textWidth(label, true) + iconSize + space);
    S32 x = box.getCenterX() - width / 2;
    if (!icon.empty())
    {
        AeloRPDraw::icon(icon, LLRect(x, box.getCenterY() + 8, x + 16, box.getCenterY() - 8), ink, 2.f);
        x += iconSize + space;
    }
    AeloRPDraw::text(label, x, box.getCenterY(), ink, true, width - iconSize - space, 0);
    if (enabled && click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloTryOn::draw()
{
    clearScrollBars();
    if (isMinimized()) { LLFloater::draw(); return; }
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mMouseX = mx;
    mMouseY = my;
    mHits.clear();
    if (mDropHover && now - mDropAt > .2) mDropHover = false;

    // A fresh picture once a look has settled on you (taken from idle, never while drawing).
    if (const auto* cof = gInventory.getCategory(LLAppearanceMgr::instance().getCOF()); cof && mStarted && !mLooks.empty())
    {
        if (cof->getVersion() != mCofSeen) { mCofSeen = cof->getVersion(); mChangedAt = now; }
        const Look& look = mLooks[size_t(mIndex)];
        const bool stale = !look.picture.texture || look.picture.key != AeloAvatarPhoto::outfitKey();
        if (stale && !mPictureQueued && now - mChangedAt >= 1.5 && now - mWearingSince >= 1.5 && !busy() && AeloAvatarPhoto::available())
        {
            mPictureQueued = true;
            doOnIdleOneTime([handle = getHandle()]
            {
                if (auto* self = dynamic_cast<LLFloaterAeloTryOn*>(handle.get())) self->picture();
            });
        }
    }
    if (mAutoNext && now - mWearingSince > 30.) firstLook();

    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face = c.surface, rim = mDropHover ? c.accent : c.rim;
        face.mV[VALPHA] = .99f;
        rim.mV[VALPHA] = 1.f;
        AurexaProfileDraw::rounded(getLocalRect(), 16.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(mDropHover ? -2 : -1);
        AurexaProfileDraw::rounded(inner, 15.f, face, face);
    }
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - pad - 44, H - 14, W - pad, H - 58);
        if (close->getRect() != box) close->setShape(box);
    }
    LLFloater::draw();

    drawHeader(W, H);
    mSideLeft = W - pad - sideWidth;
    if (mLooks.size() < 2) drawEmpty(LLRect(pad, H - header - 12, W - pad, pad));
    else
    {
        drawStage(LLRect(pad, H - header - 12, mSideLeft - pad, pad));
        drawLooks(LLRect(mSideLeft, H - header - 4, W - pad, pad));
    }

    if (!mStatus.empty() && now - mStatusAt < 4.)
    {
        // Fades out over its last half second.
        const F32 fade = F32(llclamp((4. - (now - mStatusAt)) / .5, 0., 1.));
        const S32 w = AeloRPDraw::textWidth(mStatus, false) + 36;
        const S32 cx = mLooks.size() < 2 ? W / 2 : (pad + mSideLeft - pad) / 2;
        const LLRect toast(cx - w / 2, H - header - 22, cx + w / 2, H - header - 54);
        AurexaProfileDraw::rounded(toast, 16.f, LLColor4(0.f, 0.f, 0.f, .75f * fade), LLColor4(0.f, 0.f, 0.f, .75f * fade));
        AeloRPDraw::text(mStatus, toast.getCenterX(), toast.getCenterY(), LLColor4(1.f, 1.f, 1.f, fade), false, w - 16, 1);
    }
}

void LLFloaterAeloTryOn::drawHeader(S32 W, S32 H)
{
    const auto c = AeloRPDraw::colors();
    AeloRPDraw::text("Try On", pad, H - 28, c.text, true, 300, 0, false);
    AeloRPDraw::text("Drag clothing folders here, or right-click them in your inventory", pad, H - 50, c.muted, false, W - 2 * pad - 260);
    // Side by side: this look next to the one before it.
    const bool canCompare = mPrevious >= 0 && mPrevious < S32(mLooks.size()) && mPrevious != mIndex;
    const LLRect side(W - pad - 44 - 12 - 140, H - 14, W - pad - 44 - 12, H - 58);
    button(side, "Side by side", false, [this] { mSideBySide = !mSideBySide; }, canCompare, mSideBySide && canCompare);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        const auto edge = c.text % (AeloRPDraw::hovered(this, close) ? .3f : .16f);
        AurexaProfileDraw::rounded(b, 12.f, edge, edge);
        LLRect hole = b;
        hole.stretch(-1);
        AurexaProfileDraw::rounded(hole, 11.f, c.surface, c.surface);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
}

void LLFloaterAeloTryOn::drawEmpty(const LLRect& area)
{
    // Nothing yet: one big place to drop folders.
    const auto c = AeloRPDraw::colors();
    LLRect zone = area;
    zone.stretch(-8);
    const LLColor4 edge = mDropHover ? c.accent : c.text % .18f;
    AurexaProfileDraw::rounded(zone, 20.f, edge, edge);
    LLRect hole = zone;
    hole.stretch(mDropHover ? -2 : -1);
    const LLColor4 inside = mDropHover ? AurexaProfileDraw::mix(c.surface, c.accent, .12f) : AurexaProfileDraw::mix(c.surface, c.text, .02f);
    AurexaProfileDraw::rounded(hole, 19.f, inside, inside);
    const S32 cx = zone.getCenterX(), cy = zone.getCenterY();
    roundIcon(LLRect(cx - 36, cy + 110, cx + 36, cy + 38), hangerIcon, c.accent % .18f, c.accent, 1.6f);
    AeloRPDraw::text("Drag clothing folders here", cx, cy + 10, c.text, true, zone.getWidth() - 40, 1, false);
    AeloRPDraw::text("Pick a few in your inventory and drop them on this window. You can also right-click them and choose Try on queue.",
        cx, cy - 20, c.muted, false, llmin(620, zone.getWidth() - 40), 1);
    AeloRPDraw::text("Your own look is saved first, so you can always go back.", cx, cy - 44, c.muted, false, llmin(620, zone.getWidth() - 40), 1);
    button(LLRect(cx - 90, cy - 72, cx + 90, cy - 116), "Open inventory", true, [] { LLFloaterReg::showInstance("inventory"); });
}

void LLFloaterAeloTryOn::drawShot(const LLRect& box, S32 index, const std::string& tag, bool arrows)
{
    const auto c = AeloRPDraw::colors();
    const Look& look = mLooks[size_t(index)];
    // A soft spotlight in the theme's colour behind you.
    AurexaProfileDraw::rounded(box, 20.f, AurexaProfileDraw::mix(c.surface, c.accent, .3f), AurexaProfileDraw::mix(c.surface, c.text, .03f));
    if (look.picture.texture)
    {
        // The new picture fades in (Reduce motion shows it at once).
        const F32 t = AeloMotion::reduced() ? 1.f : AeloMotion::easeOut(F32((LLFrameTimer::getElapsedSeconds() - look.picture.at) / .25));
        const auto uv = AurexaProfileDraw::cover(look.picture.width, look.picture.height, box.getWidth(), box.getHeight());
        const LLColor4 tint(1.f, 1.f, 1.f, t);
        AurexaProfileDraw::rounded(box, 20.f, tint, tint, look.picture.texture.get(), uv);
    }
    else drawFigure(LLRect(box.mLeft, box.mTop - 24, box.mRight, box.mBottom + 24), c.accent % .25f);

    const LLColor4 dark(0.f, 0.f, 0.f, .5f);
    const S32 tw = AeloRPDraw::textWidth(tag, true) + 20;
    const LLRect label(box.mLeft + 14, box.mTop - 14, box.mLeft + 14 + tw, box.mTop - 38);
    AurexaProfileDraw::rounded(label, 8.f, dark, dark);
    AeloRPDraw::text(tag, label.getCenterX(), label.getCenterY(), LLColor4::white, true, tw, 1);

    if (index == mIndex && dressing())
    {
        // While the look goes on and loads.
        const std::string note = busy() ? "Dressing you\xE2\x80\xA6" : "Loading every piece\xE2\x80\xA6";
        const S32 w = AeloRPDraw::textWidth(note, false) + 32;
        const LLRect chip(box.getCenterX() - w / 2, box.mBottom + 50, box.getCenterX() + w / 2, box.mBottom + 18);
        AurexaProfileDraw::rounded(chip, 16.f, LLColor4(0.f, 0.f, 0.f, .65f), LLColor4(0.f, 0.f, 0.f, .65f));
        AeloRPDraw::text(note, chip.getCenterX(), chip.getCenterY(), LLColor4::white, false, w - 12, 1);
    }
    if (!arrows) return;
    // Big arrows on the picture itself.
    const S32 cy = box.getCenterY();
    const auto arrow = [&](const LLRect& b, const char* icon, S32 to)
    {
        const bool can = to >= 0 && to < S32(mLooks.size()) && !busy();
        const bool over = can && b.pointInRect(mMouseX, mMouseY);
        roundIcon(b, icon, LLColor4(0.f, 0.f, 0.f, can ? (over ? .75f : .5f) : .2f), LLColor4(1.f, 1.f, 1.f, can ? 1.f : .35f));
        if (can) mHits.push_back({b, [this, to] { go(to); }});
    };
    arrow(LLRect(box.mLeft + 12, cy + 24, box.mLeft + 60, cy - 24), leftIcon, mIndex - 1);
    arrow(LLRect(box.mRight - 60, cy + 24, box.mRight - 12, cy - 24), rightIcon, mIndex + 1);
}

void LLFloaterAeloTryOn::drawStage(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const S32 cx = area.getCenterX();
    // Bottom up: progress dots, Pass / Love, then the look's name.
    const S32 dotsY = area.mBottom + 8;
    const LLRect marks(area.mLeft, area.mBottom + 72, area.mRight, area.mBottom + 28);
    const S32 nameY = area.mBottom + 116, subY = area.mBottom + 94;
    const LLRect shots(area.mLeft, area.mTop, area.mRight, area.mBottom + 136);

    const bool side = mSideBySide && mPrevious >= 0 && mPrevious < S32(mLooks.size()) && mPrevious != mIndex;
    const S32 h = shots.getHeight();
    if (side)
    {
        const S32 w = llmin((shots.getWidth() - 16) / 2, h * 3 / 4);
        const S32 left = cx - w - 8;
        drawShot(LLRect(left, shots.mTop, left + w, shots.mTop - h), mPrevious, mPrevious == 0 ? "YOUR LOOK" : "BEFORE", false);
        drawShot(LLRect(left + w + 16, shots.mTop, left + 2 * w + 16, shots.mTop - h), mIndex, "NOW", true);
    }
    else
    {
        const S32 w = llmin(shots.getWidth(), h * 3 / 4);
        drawShot(LLRect(cx - w / 2, shots.mTop, cx + w / 2, shots.mTop - h), mIndex, mIndex == 0 ? "YOUR LOOK" : "NOW", true);
    }

    const Look& look = mLooks[size_t(mIndex)];
    AeloRPDraw::text(look.name, cx, nameY, c.text, true, area.getWidth(), 1, false);
    const std::string pieces = llformat("%d piece%s", look.items, look.items == 1 ? "" : "s");
    AeloRPDraw::text(mIndex == 0 ? std::string("How you looked before you started")
                                 : pieces + llformat(" \xC2\xB7 look %d of %d", mIndex, S32(mLooks.size()) - 1),
        cx, subY, c.muted, false, area.getWidth(), 1);

    const bool trying = mIndex > 0;
    button(LLRect(cx - 140, marks.mTop, cx - 6, marks.mBottom), "Pass", false, [this] { setMark(Mark::Pass); }, trying,
        trying && look.mark == Mark::Pass, passIcon);
    button(LLRect(cx + 6, marks.mTop, cx + 140, marks.mBottom), "Love", false, [this] { setMark(Mark::Love); }, trying,
        trying && look.mark == Mark::Love, heartIcon);

    // One dot per look; the one you have on is a short bar.
    const S32 count = llmin(S32(mLooks.size()), 16);
    S32 total = 0;
    for (S32 i = 0; i < count; ++i) total += (i == mIndex ? 20 : 7) + (i ? 6 : 0);
    S32 x = cx - total / 2;
    for (S32 i = 0; i < count; ++i)
    {
        const S32 w = i == mIndex ? 20 : 7;
        const LLColor4 dot = i == mIndex ? c.accent : c.text % .2f;
        AurexaProfileDraw::rounded(LLRect(x, dotsY + 4, x + w, dotsY - 3), 3.5f, dot, dot);
        x += w + 6;
    }
}

void LLFloaterAeloTryOn::drawLooks(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    S32 loved = 0;
    for (const auto& look : mLooks) loved += look.mark == Mark::Love;
    AeloRPDraw::text("YOUR LOOKS", area.mLeft, area.mTop - 12, c.muted, true, 160);
    if (loved) AeloRPDraw::text(llformat("%d LOVED", loved), area.mRight, area.mTop - 12, c.muted, true, 160, 2);

    // Picture cards, two to a row, then a card to drop more folders on. Scrolls.
    const LLRect grid(area.mLeft, area.mTop - 30, area.mRight, area.mBottom + footer + 12);
    const S32 cw = (area.getWidth() - gap) / 2;
    const S32 cards = S32(mLooks.size()) + 1;
    const S32 rows = (cards + 1) / 2;
    const S32 content = rows * cardHeight + (rows - 1) * gap;
    mScroll = llclamp(mScroll, 0, llmax(0, content - grid.getHeight()));
    scrollBar(grid, grid.mRight + 6, content - grid.getHeight(), mScroll, c.text);
    {
        LLLocalClipRect clip(grid);
        for (S32 i = 0; i < cards; ++i)
        {
            const S32 col = i % 2, row = i / 2;
            const S32 top = grid.mTop + mScroll - row * (cardHeight + gap);
            if (top - cardHeight > grid.mTop || top < grid.mBottom) continue;
            const LLRect card(area.mLeft + col * (cw + gap), top, area.mLeft + col * (cw + gap) + cw, top - cardHeight);
            const bool over = card.pointInRect(mMouseX, mMouseY) && grid.pointInRect(mMouseX, mMouseY);
            if (i == S32(mLooks.size()))
            {
                // Drop more folders here.
                const LLColor4 edge = mDropHover || over ? c.accent % .8f : c.text % .2f;
                AurexaProfileDraw::rounded(card, 14.f, edge, edge);
                LLRect hole = card;
                hole.stretch(-1);
                AurexaProfileDraw::rounded(hole, 13.f, c.surface, c.surface);
                roundIcon(LLRect(card.getCenterX() - 16, card.getCenterY() + 34, card.getCenterX() + 16, card.getCenterY() + 2), plusIcon,
                    c.text % .06f, c.muted);
                AeloRPDraw::text("Drag clothing", card.getCenterX(), card.getCenterY() - 18, c.muted, false, cw - 16, 1);
                AeloRPDraw::text("folders here", card.getCenterX(), card.getCenterY() - 36, c.muted, false, cw - 16, 1);
                if (over) mHits.push_back({card, [] { LLFloaterReg::showInstance("inventory"); }});
                continue;
            }
            const Look& look = mLooks[size_t(i)];
            const bool current = i == mIndex;
            const F32 dim = look.mark == Mark::Pass && !current ? .45f : 1.f;
            const LLColor4 ring = current ? c.accent : over ? c.text % .3f : c.text % .06f;
            AurexaProfileDraw::rounded(card, 14.f, ring, ring);
            LLRect face = card;
            face.stretch(current ? -2 : -1);
            AurexaProfileDraw::rounded(face, 13.f, AurexaProfileDraw::mix(c.surface, c.text, .04f), AurexaProfileDraw::mix(c.surface, c.text, .04f));
            const LLRect pic(face.mLeft, face.mTop, face.mRight, face.mTop - pictureHeight);
            AurexaProfileDraw::rounded(pic, 12.f, AurexaProfileDraw::mix(c.surface, c.accent, .28f) % dim, AurexaProfileDraw::mix(c.surface, c.text, .03f) % dim);
            if (look.picture.texture)
            {
                const auto uv = AurexaProfileDraw::cover(look.picture.width, look.picture.height, pic.getWidth(), pic.getHeight());
                const LLColor4 tint(1.f, 1.f, 1.f, dim);
                AurexaProfileDraw::rounded(pic, 12.f, tint, tint, look.picture.texture.get(), uv);
            }
            else drawFigure(LLRect(pic.mLeft, pic.mTop - 8, pic.mRight, pic.mBottom + 4), c.accent % (.3f * dim));
            AeloRPDraw::text(look.name, face.mLeft + 10, face.mBottom + 18, c.text % dim, true, face.getWidth() - 20);
            if (i == 0)
            {
                const LLRect tag(pic.mLeft + 8, pic.mTop - 8, pic.mLeft + 58, pic.mTop - 28);
                AurexaProfileDraw::rounded(tag, 6.f, LLColor4(0.f, 0.f, 0.f, .55f), LLColor4(0.f, 0.f, 0.f, .55f));
                AeloRPDraw::text("START", tag.getCenterX(), tag.getCenterY(), LLColor4::white, true, 50, 1);
            }
            if (look.mark == Mark::Love)
                roundIcon(LLRect(pic.mRight - 34, pic.mTop - 8, pic.mRight - 8, pic.mTop - 34), heartIcon, LLColor4(0.f, 0.f, 0.f, .55f), heartPink);
            if (over && !current) mHits.push_back({card, [this, i] { go(i); }});
        }
    }

    // Finish: wear it (and close), save it, or go back.
    const LLRect wear(area.mLeft, area.mBottom + 96, area.mRight, area.mBottom + 52);
    button(wear, mIndex == 0 ? "Keep my look" : "Wear this look", true, [this] { closeFloater(); }, !busy());
    const S32 half = (area.getWidth() - 8) / 2;
    button(LLRect(area.mLeft, area.mBottom + 44, area.mLeft + half, area.mBottom), "Save as outfit", false, [this] { saveAsOutfit(); }, !busy());
    button(LLRect(area.mRight - half, area.mBottom + 44, area.mRight, area.mBottom), "Back to my look", false, [this] { restore(); },
        mIndex != 0 && !busy());
}

bool LLFloaterAeloTryOn::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            click();
            return true;
        }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloTryOn::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (mLooks.size() > 1 && x >= mSideLeft)
    {
        mScroll += clicks * (cardHeight + gap) / 2;
        return true;
    }
    return LLFloater::handleScrollWheel(x, y, clicks);
}

bool LLFloaterAeloTryOn::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    // Arrows move between looks; L loves and P passes the look you have on.
    if (mask != MASK_NONE) return LLFloater::handleKeyHere(key, mask);
    switch (key)
    {
    case KEY_LEFT: go(mIndex - 1); return true;
    case KEY_RIGHT: go(mIndex + 1); return true;
    case 'L': setMark(Mark::Love); return true;
    case 'P': setMark(Mark::Pass); return true;
    default: return LLFloater::handleKeyHere(key, mask);
    }
}

bool LLFloaterAeloTryOn::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type, void* cargo_data,
    EAcceptance* accept, std::string& tooltip_msg)
{
    // Clothing folders dropped anywhere on the window join the looks.
    if (cargo_type != DAD_CATEGORY || !cargo_data)
        return LLFloater::handleDragAndDrop(x, y, mask, drop, cargo_type, cargo_data, accept, tooltip_msg);
    const auto* folder = static_cast<LLInventoryCategory*>(cargo_data);
    if (!countItems(folder->getUUID()))
    {
        *accept = ACCEPT_NO;
        tooltip_msg = "This folder has nothing to wear.";
        return true;
    }
    *accept = ACCEPT_YES_MULTI;
    tooltip_msg = "Try on " + folder->getName();
    mDropHover = true;
    mDropAt = LLFrameTimer::getElapsedSeconds();
    if (drop) append(folder->getUUID());
    return true;
}
