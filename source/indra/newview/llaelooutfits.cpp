/** Outfits & Appearance, redesigned. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelooutfits.h"

#include "llaelologinportrait.h"
#include "llagent.h"
#include "llagentwearables.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llui.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfloatersidepanelcontainer.h"
#include "llframetimer.h"
#include "llimagepng.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewerjointattachment.h"
#include "llviewerwearable.h"
#include "llvoavatarself.h"
#include "llwearabletype.h"
#include "llwindow.h"
#include "rpoutfitcards/llrpoutfitcapture.h"
#include "llaeloavatarphoto.h"
#include "llcallbacklist.h"
#include "workqueue.h"
#include <algorithm>

namespace
{
constexpr S32 cardWidth = 210, cardHeight = 288, photoHeight = 228, gap = 16;
const LLColor4 pink(1.f, .71f, .82f, 1.f);

std::string lowered(std::string text)
{
    LLStringUtil::toLower(text);
    return text;
}

LLSD favorites()
{
    if (!gSavedPerAccountSettings.controlExists("AeloFavoriteOutfits")) return LLSD::emptyArray();
    const LLSD list = gSavedPerAccountSettings.getLLSD("AeloFavoriteOutfits");
    return list.isArray() ? list : LLSD::emptyArray();
}

bool isFavorite(const LLSD& list, const LLUUID& id)
{
    const std::string key = id.asString();
    for (LLSD::array_const_iterator it = list.beginArray(); it != list.endArray(); ++it)
        if (it->asString() == key) return true;
    return false;
}

void setFavorite(const LLUUID& id, bool on)
{
    if (!gSavedPerAccountSettings.controlExists("AeloFavoriteOutfits")) return;
    const LLSD old = favorites();
    LLSD list = LLSD::emptyArray();
    for (LLSD::array_const_iterator it = old.beginArray(); it != old.endArray(); ++it)
        if (it->asString() != id.asString()) list.append(*it);
    if (on) list.append(id.asString());
    gSavedPerAccountSettings.setLLSD("AeloFavoriteOutfits", list);
}

// A simple figure for outfits that have no picture yet.
void drawFigure(const LLRect& box, const LLColor4& ink)
{
    const S32 cx = box.getCenterX(), h = box.getHeight();
    const S32 head = llmax(8, h / 11);
    const S32 top = box.mTop - h / 6;
    AurexaProfileDraw::ellipse(LLRect(cx - head, top, cx + head, top - 2 * head), ink);
    AurexaProfileDraw::rounded(LLRect(cx - h / 7, top - 2 * head - 4, cx + h / 7, box.mBottom + h / 10), F32(h / 12), ink, ink);
}
}

std::string LLFloaterAeloOutfits::pictureFile(const LLUUID& outfit)
{
    const std::string folder = gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo_outfit_pictures");
    return folder + gDirUtilp->getDirDelimiter() + outfit.asString() + ".png";
}

bool LLFloaterAeloOutfits::postBuild()
{
    mSearch = getChild<LLLineEditor>("search");
    mSearch->setKeystrokeCallback([](LLLineEditor*, void* data) { static_cast<LLFloaterAeloOutfits*>(data)->mScroll = 0; }, this);
    return true;
}

void LLFloaterAeloOutfits::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mNextRebuild = 0.;
    mNextStamps = 0.;
}

void LLFloaterAeloOutfits::rebuild()
{
    mNextRebuild = LLFrameTimer::getElapsedSeconds() + 1.;
    mOutfits.clear();
    mClothing.clear();
    mAttachments.clear();
    mBody.clear();
    const LLSD favs = favorites();
    const LLUUID base = LLAppearanceMgr::instance().getBaseOutfitUUID();
    const LLUUID myOutfits = gInventory.findCategoryUUIDForType(LLFolderType::FT_MY_OUTFITS);
    if (myOutfits.notNull())
    {
        LLInventoryModel::cat_array_t* folders = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        gInventory.getDirectDescendentsOf(myOutfits, folders, items);
        if (folders)
            for (const auto& folder : *folders)
            {
                if (!folder || folder->getPreferredType() != LLFolderType::FT_OUTFIT) continue;
                Outfit outfit;
                outfit.id = folder->getUUID();
                outfit.name = folder->getName();
                outfit.thumbnail = folder->getThumbnailUUID();
                outfit.favorite = isFavorite(favs, outfit.id);
                outfit.worn = outfit.id == base;
                LLInventoryModel::cat_array_t* inner = nullptr;
                LLInventoryModel::item_array_t* links = nullptr;
                gInventory.getDirectDescendentsOf(outfit.id, inner, links);
                outfit.items = links ? S32(links->size()) : 0;
                mOutfits.push_back(outfit);
            }
    }
    // Worn first, then favourites, then by name.
    std::sort(mOutfits.begin(), mOutfits.end(), [](const Outfit& a, const Outfit& b)
    {
        if (a.worn != b.worn) return a.worn;
        if (a.favorite != b.favorite) return a.favorite;
        return LLStringUtil::compareInsensitive(a.name, b.name) < 0;
    });

    // What you are wearing.
    for (S32 t = 0; t < S32(LLWearableType::WT_COUNT); ++t)
    {
        const auto type = LLWearableType::EType(t);
        const U32 count = gAgentWearables.getWearableCount(type);
        const bool body = LLWearableType::getInstance()->getAssetType(type) == LLAssetType::AT_BODYPART;
        for (U32 n = 0; n < count; ++n)
        {
            const U32 i = body ? n : count - 1 - n; // clothing: the top layer first
            const auto* wearable = gAgentWearables.getViewerWearable(type, i);
            if (!wearable) continue;
            Row row;
            row.item = wearable->getItemID();
            row.name = wearable->getName();
            row.type = t;
            row.layered = !body && count > 1;
            row.layer = S32(i);
            row.where = LLWearableType::getInstance()->getTypeLabel(type) + (body ? std::string() :
                i + 1 == count && count > 1 ? llformat(" \xC2\xB7 top layer of %u", count) : llformat(" \xC2\xB7 layer %u of %u", i + 1, count));
            (body ? mBody : mClothing).push_back(row);
        }
    }
    if (isAgentAvatarValid())
        for (const auto& [point, attachment] : gAgentAvatarp->mAttachmentPoints)
        {
            if (!attachment) continue;
            for (const auto& object : attachment->mAttachedObjects)
            {
                if (!object) continue;
                Row row;
                row.item = object->getAttachmentItemID();
                const auto* item = gInventory.getItem(row.item);
                row.name = item ? item->getName() : std::string("Attachment");
                row.where = attachment->getName() + (attachment->getIsHUDAttachment() ? " (HUD)" : "");
                mAttachments.push_back(row);
            }
        }
}

bool LLFloaterAeloOutfits::picture(const std::string& path, const std::string& key, Picture*& out)
{
    auto& entry = mPictures[key];
    out = &entry;
    if (entry.loading || path.empty()) return entry.texture.notNull();
    llstat status{};
    const F64 stamp = LLFile::stat(path, &status) == 0 ? F64(status.st_mtime) : 0.;
    if (stamp == entry.stamp) return entry.texture.notNull();
    entry.stamp = stamp;
    entry.texture = nullptr;
    if (stamp <= 0.) return false;
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return false;
    entry.loading = true;
    const auto handle = getHandle();
    struct Loaded { LLPointer<LLImageRaw> raw; S32 width = 0, height = 0; };
    if (!main->postTo(worker, [path]() -> Loaded
        {
            LLPointer<LLImagePNG> png = new LLImagePNG;
            LLPointer<LLImageRaw> raw = new LLImageRaw;
            Loaded loaded;
            if (!png->load(path) || !png->decode(raw, 0.f) || raw->getWidth() < 8 || raw->getHeight() < 8) return loaded;
            // Keep the picture's own shape for framing, then give the graphics
            // card a power-of-two texture (others came out as plain grey).
            loaded.width = raw->getWidth();
            loaded.height = raw->getHeight();
            if (!raw->scale(512, 512) || raw->isBufferInvalid()) return Loaded{};
            loaded.raw = raw;
            return loaded;
        },
        [handle, key](Loaded loaded)
        {
            auto* self = dynamic_cast<LLFloaterAeloOutfits*>(handle.get());
            if (!self) return;
            auto& done = self->mPictures[key];
            done.loading = false;
            if (loaded.raw.isNull()) return;
            auto texture = LLViewerTextureManager::getLocalTexture(loaded.raw.get(), false);
            if (texture.isNull() || !texture->hasGLTexture()) return;
            texture->setAddressMode(LLTexUnit::TAM_CLAMP);
            texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
            done.width = loaded.width;
            done.height = loaded.height;
            done.texture = texture;
        }))
        entry.loading = false;
    return false;
}

void LLFloaterAeloOutfits::takePicture(const LLUUID& outfit)
{
    const auto save = [handle = getHandle(), outfit](const LLSD&, const LLPointer<LLImageRaw>& raw)
    {
        if (raw.isNull()) return;
        const std::string path = pictureFile(outfit);
        LLFile::mkdir(gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo_outfit_pictures"));
        const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
        if (!main || !worker) return;
        main->postTo(worker, [raw, path]
            {
                LLPointer<LLImagePNG> png = new LLImagePNG;
                return png->encode(raw, 0.f) && png->save(path);
            },
            [handle, outfit](bool saved)
            {
                auto* self = dynamic_cast<LLFloaterAeloOutfits*>(handle.get());
                if (!self) return;
                self->mPictures[outfit.asString()].stamp = -1.; // read it again
                self->mStatus = saved ? "New picture saved." : "The picture couldn't be saved.";
                self->mStatusAt = LLFrameTimer::getElapsedSeconds();
            });
    };
    if (LLAppearanceMgr::instance().getBaseOutfitUUID() == outfit)
    {
        RPOutfitCards::openStill(outfit, save);
        return;
    }
    // A picture shows the outfit on you: put it on first, then the picture tool opens.
    if (auto* folder = gInventory.getCategory(outfit))
    {
        LLAppearanceMgr::instance().wearInventoryCategory(folder, false, false);
        mPendingPicture = outfit;
        mPendingSince = LLFrameTimer::getElapsedSeconds();
        mStatus = "Putting it on for its picture\xE2\x80\xA6";
        mStatusAt = mPendingSince;
    }
}

void LLFloaterAeloOutfits::saveAs()
{
    std::string name;
    if (!LLAppearanceMgr::instance().getBaseOutfitName(name)) name = "My outfit";
    LLSD args;
    args["DESC"] = name;
    LLNotificationsUtil::add("SaveOutfitAs", args, LLSD(), [](const LLSD& notification, const LLSD& response)
    {
        if (LLNotificationsUtil::getSelectedOption(notification, response) != 0) return false;
        std::string chosen = response["message"].asString();
        LLStringUtil::trim(chosen);
        if (!chosen.empty()) LLAppearanceMgr::instance().makeNewOutfitLinks(chosen, false);
        return false;
    });
}

void LLFloaterAeloOutfits::button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click, bool enabled)
{
    const auto c = AeloRPDraw::colors();
    const bool over = enabled && box.pointInRect(mMouseX, mMouseY);
    if (primary)
    {
        const LLColor4 face = enabled ? (over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent) : c.accent % .35f;
        AurexaProfileDraw::rounded(box, 12.f, face, face);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f), true, box.getWidth() - 12, 1);
    }
    else
    {
        AurexaProfileDraw::rounded(box, 12.f, c.text % (over ? .3f : .16f), c.text % (over ? .3f : .16f));
        LLRect hole = box;
        hole.stretch(-1);
        const LLColor4 inside = over ? AurexaProfileDraw::mix(c.surface, c.text, .06f) : c.surface;
        AurexaProfileDraw::rounded(hole, 11.f, inside, inside);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), enabled ? c.text : c.muted, true, box.getWidth() - 12, 1);
    }
    if (enabled && click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloOutfits::draw()
{
    if (isMinimized()) { LLFloater::draw(); return; }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now >= mNextRebuild) rebuild();
    if (mPendingPicture.notNull())
    {
        if (LLAppearanceMgr::instance().getBaseOutfitUUID() == mPendingPicture && now - mPendingSince > 2.5)
        {
            const LLUUID outfit = mPendingPicture;
            mPendingPicture.setNull();
            takePicture(outfit);
        }
        else if (now - mPendingSince > 40.) mPendingPicture.setNull();
    }
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mMouseX = mx;
    mMouseY = my;
    mHits.clear();

    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face = c.surface, rim = c.rim;
        face.mV[VALPHA] = .99f;
        rim.mV[VALPHA] = 1.f;
        AurexaProfileDraw::rounded(getLocalRect(), 16.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 15.f, face, face);
    }
    gl_rect_2d(1, H - 64, W - 1, H - 65, c.text % .08f);
    gl_rect_2d(340, H - 65, 341, 1, c.text % .08f);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - 46, H - 16, W - 14, H - 48);
        if (close->getRect() != box) close->setShape(box);
    }
    {
        const LLRect field(250, H - 14, llmin(W - 430, 770), H - 50);
        if (mSearch->getRect() != field) mSearch->setShape(field);
    }
    LLFloater::draw();

    // Title bar.
    AeloRPDraw::icon("path:8,3 12,6 16,3 21,7 18,11 18,21 6,21 6,11 3,7 8,3", LLRect(20, H - 21, 42, H - 43), c.accent);
    AeloRPDraw::text("Outfits & Appearance", 52, H - 32, c.text, true, 200, 0, false);
    if (mSearch->getText().empty() && !mSearch->hasFocus())
        AeloRPDraw::text("Search your outfits and what you are wearing", mSearch->getRect().mLeft + 10, mSearch->getRect().getCenterY(), c.muted, false,
            mSearch->getRect().getWidth() - 20);
    // Try On: drag clothing folders in and step through them.
    button(LLRect(W - 418, H - 14, W - 318, H - 50), "Try On", false, [] { LLFloaterReg::showInstance("aelo_tryon_queue"); });
    button(LLRect(W - 310, H - 14, W - 186, H - 50), "Outfit Catalog", false, [] { LLFloaterReg::showInstance("aelo_outfit_catalog"); });
    button(LLRect(W - 178, H - 14, W - 60, H - 50), "Classic window", false, [] { LLFloaterReg::showInstance("appearance"); });
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 10.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }

    drawYou(LLRect(20, H - 84, 320, 20));

    // Tabs.
    const S32 left = 364;
    {
        const std::array<std::pair<Tab, std::string>, 3> tabs{{{Tab::Outfits, "Outfits  " + std::to_string(mOutfits.size())},
            {Tab::Wearing, "Wearing  " + std::to_string(mClothing.size() + mAttachments.size() + mBody.size())}, {Tab::Body, "Body"}}};
        S32 x = left;
        const LLRect strip(left, H - 82, left + 360, H - 126);
        AurexaProfileDraw::rounded(strip, 14.f, c.text % .05f, c.text % .05f);
        x = strip.mLeft + 4;
        for (const auto& [tab, label] : tabs)
        {
            const S32 w = (strip.getWidth() - 8) / 3;
            const LLRect box(x, strip.mTop - 4, x + w, strip.mBottom + 4);
            const bool on = mTab == tab;
            if (on) AurexaProfileDraw::rounded(box, 10.f, c.accent % .22f, c.accent % .22f);
            else if (box.pointInRect(mx, my)) AurexaProfileDraw::rounded(box, 10.f, c.text % .06f, c.text % .06f);
            AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), on ? c.text : c.muted, true, w - 8, 1);
            const Tab chosen = tab;
            mHits.push_back({box, [this, chosen] { mTab = chosen; mScroll = 0; }});
            x += w;
        }
    }
    button(LLRect(W - 186, H - 86, W - 20, H - 122), "Hair and jewelry", false,
           [] { LLFloaterReg::showInstance("aelo_accessory_motion"); });
    const LLRect area(left, H - 138, W - 20, 20);
    if (mTab == Tab::Outfits) drawOutfits(area);
    else if (mTab == Tab::Wearing) drawWearing(area);
    else drawBody(area);

    if (!mStatus.empty() && now - mStatusAt < 6.)
    {
        const S32 w = AeloRPDraw::textWidth(mStatus, false) + 36;
        const LLRect toast((W - w) / 2 + 170, 56, (W + w) / 2 + 170, 20);
        AeloRPDraw::card(toast, true, 18.f);
        AeloRPDraw::text(mStatus, toast.getCenterX(), toast.getCenterY(), c.text, false, w - 16, 1);
    }
}

void LLFloaterAeloOutfits::pictureNow()
{
    mNowQueued = false;
    const auto* cof = gInventory.getCategory(LLAppearanceMgr::instance().getCOF());
    if (!cof || !AeloAvatarPhoto::available()) return;
    if (!mNowLoading)
    {
        // Load your attachments in the background (nothing disappears meanwhile).
        mNowLoading = std::make_unique<AeloAvatarPhoto::Preload>();
        mNowSince = LLFrameTimer::getElapsedSeconds();
    }
    // Your whole outfit arrives and loads fully first, then one picture; check
    // again next frame. A piece that never arrives stops the wait after 20s.
    const bool waited = LLFrameTimer::getElapsedSeconds() - mNowSince > 20.;
    if ((!waited && !AeloAvatarPhoto::outfitSettled()) || !AeloAvatarPhoto::texturesReady(mNowSince))
    {
        mNowQueued = true;
        doOnIdleOneTime([handle = getHandle()]
        {
            if (auto* self = dynamic_cast<LLFloaterAeloOutfits*>(handle.get())) self->pictureNow();
        });
        return;
    }
    mNowVersion = cof->getVersion();
    mNowKey = AeloAvatarPhoto::outfitKey();
    LLPointer<LLImageRaw> raw;
    {
        AeloAvatarPhoto::Studio studio; // holds your textures sharp for this shot
        AeloAvatarPhoto::View view;
        view.width = 360; view.height = 480;
        raw = AeloAvatarPhoto::shoot(view);
    }
    mNowLoading.reset();
    if (raw.isNull()) return;
    mNow.width = raw->getWidth();
    mNow.height = raw->getHeight();
    if (!raw->scale(512, 512) || raw->isBufferInvalid()) return;
    auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
    if (texture.isNull() || !texture->hasGLTexture()) return;
    texture->setAddressMode(LLTexUnit::TAM_CLAMP);
    texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
    mNow.texture = texture;
}

void LLFloaterAeloOutfits::drawYou(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    // You, as you look now (the picture Aelo keeps for your login card).
    const LLRect stage(area.mLeft, area.mTop, area.mRight, area.mTop - 300);
    AurexaProfileDraw::rounded(stage, 18.f, AurexaProfileDraw::mix(c.surface, c.accent, .16f), AurexaProfileDraw::mix(c.surface, c.text, .03f));
    Picture* me = nullptr;
    const std::string key = LLStartUp::getUserId();
    // A fresh picture after an outfit change, taken from idle (never while drawing).
    // Wearing an outfit changes it item by item: wait until it has settled,
    // so one picture is taken instead of one per item.
    const auto* cof = gInventory.getCategory(LLAppearanceMgr::instance().getCOF());
    const F64 clock = LLFrameTimer::getElapsedSeconds();
    if (cof && cof->getVersion() != mCofSeen) { mCofSeen = cof->getVersion(); mCofChangedAt = clock; }
    // A late attachment changes the key too, so the picture is taken again.
    const bool changed = cof && (cof->getVersion() != mNowVersion || (mNowKey && AeloAvatarPhoto::outfitKey() != mNowKey));
    if (changed && !mNowQueued && clock - mCofChangedAt >= 1.5 &&
        !LLAppearanceMgr::instance().isOutfitLocked() && AeloAvatarPhoto::available())
    {
        mNowQueued = true;
        doOnIdleOneTime([handle = getHandle()]
        {
            if (auto* self = dynamic_cast<LLFloaterAeloOutfits*>(handle.get())) self->pictureNow();
        });
    }
    if (mNow.texture) me = &mNow;
    else if (!(picture(key.empty() ? std::string() : AeloLoginPortrait::pictureFile(key), "self", me) && me)) me = nullptr;
    if (me && me->texture)
    {
        const auto uv = AurexaProfileDraw::cover(me->width, me->height, stage.getWidth(), stage.getHeight());
        AurexaProfileDraw::rounded(stage, 18.f, LLColor4::white, LLColor4::white, me->texture.get(), uv);
    }
    else drawFigure(stage, c.accent % .45f);
    {
        const LLRect tag(stage.mLeft + 12, stage.mTop - 12, stage.mLeft + 92, stage.mTop - 34);
        AurexaProfileDraw::rounded(tag, 8.f, LLColor4(0.f, 0.f, 0.f, .45f), LLColor4(0.f, 0.f, 0.f, .45f));
        AeloRPDraw::text("YOU, NOW", tag.getCenterX(), tag.getCenterY(), LLColor4::white, true, 76, 1);
    }

    S32 y = stage.mBottom - 22;
    AeloRPDraw::text("CURRENT OUTFIT", area.mLeft, y, c.muted, true, 200);
    y -= 26;
    std::string name;
    const bool named = LLAppearanceMgr::instance().getBaseOutfitName(name);
    const bool dirty = LLAppearanceMgr::instance().isOutfitDirty();
    AeloRPDraw::text(named ? name : std::string("Not saved as an outfit"), area.mLeft, y, c.text, true, area.getWidth() - 90, 0, false);
    if (dirty && named)
    {
        const LLRect tag(area.mRight - 80, y + 11, area.mRight, y - 11);
        AurexaProfileDraw::rounded(tag, 9.f, pink % .16f, pink % .16f);
        AeloRPDraw::text("Changed", tag.getCenterX(), y, c.light ? LLColor4(.75f, .2f, .45f, 1.f) : pink, true, 76, 1);
    }
    y -= 34;
    const S32 half = (area.getWidth() - 8) / 2;
    button(LLRect(area.mLeft, y + 22, area.mLeft + half, y - 22), "Save changes", true, []
    {
        if (!LLAppearanceMgr::instance().updateBaseOutfit()) {}
    }, named && dirty);
    button(LLRect(area.mRight - half, y + 22, area.mRight, y - 22), "Save as new", false, [this] { saveAs(); });
    y -= 50;
    AeloRPDraw::text("EDIT YOUR LOOK", area.mLeft, y, c.muted, true, 200);
    y -= 40;
    const S32 third = (area.getWidth() - 16) / 3;
    const auto first = [](LLWearableType::EType type)
    {
        return gAgentWearables.getWearableCount(type) ? gAgentWearables.getWearableItemID(type, 0) : LLUUID::null;
    };
    const std::array<std::pair<const char*, std::function<void()>>, 3> tools{{
        {"Shape", [first] { if (const auto id = first(LLWearableType::WT_SHAPE); id.notNull()) LLAgentWearables::editWearable(id); }},
        {"Skin & eyes", [first] { if (const auto id = first(LLWearableType::WT_SKIN); id.notNull()) LLAgentWearables::editWearable(id); }},
        {"Add items", [] { LLFloaterSidePanelContainer::showPanel("appearance", LLSD().with("type", "edit_outfit")); }}}};
    for (S32 i = 0; i < 3; ++i)
        button(LLRect(area.mLeft + i * (third + 8), y + 20, area.mLeft + i * (third + 8) + third, y - 20), tools[size_t(i)].first, false, tools[size_t(i)].second);

    if (isAgentAvatarValid())
    {
        const U32 complexity = gAgentAvatarp->getVisualComplexity();
        static LLCachedControl<U32> limit(gSavedSettings, "RenderAvatarMaxComplexity", 0);
        const bool fits = limit() == 0 || complexity <= limit();
        AurexaProfileDraw::ellipse(LLRect(area.mLeft, area.mBottom + 18, area.mLeft + 8, area.mBottom + 10), fits ? c.good : c.warn);
        AeloRPDraw::text(llformat("Complexity %u", complexity) + (fits ? " \xC2\xB7 most people see you fully" : " \xC2\xB7 over your own limit"),
            area.mLeft + 16, area.mBottom + 14, c.muted, false, area.getWidth() - 16);
    }
}

void LLFloaterAeloOutfits::drawOutfits(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    // All, Favourites, Wearing.
    S32 x = area.mLeft;
    for (const auto& [id, label] : std::array<std::pair<const char*, const char*>, 2>{{{"all", "All"}, {"favorites", "Favorites"}}})
    {
        const S32 w = AeloRPDraw::textWidth(label, true) + 32;
        const LLRect chip(x, area.mTop, x + w, area.mTop - 34);
        const bool on = mFilter == id;
        if (on) AurexaProfileDraw::rounded(chip, 17.f, c.accent, c.accent);
        else
        {
            AurexaProfileDraw::rounded(chip, 17.f, c.text % .16f, c.text % .16f);
            LLRect hole = chip;
            hole.stretch(-1);
            AurexaProfileDraw::rounded(hole, 16.f, c.surface, c.surface);
        }
        AeloRPDraw::text(label, chip.getCenterX(), chip.getCenterY(), on ? (c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f)) : c.text, true, w, 1);
        const std::string chosen = id;
        mHits.push_back({chip, [this, chosen] { mFilter = chosen; mScroll = 0; }});
        x += w + 8;
    }
    button(LLRect(area.mRight - 140, area.mTop, area.mRight, area.mTop - 34), "+ New outfit", false, [this] { saveAs(); });

    const std::string query = lowered(mSearch->getText());
    std::vector<const Outfit*> shown;
    for (const auto& outfit : mOutfits)
    {
        if (mFilter == "favorites" && !outfit.favorite) continue;
        if (!query.empty() && lowered(outfit.name).find(query) == std::string::npos) continue;
        shown.push_back(&outfit);
    }
    const LLRect grid(area.mLeft, area.mTop - 48, area.mRight, area.mBottom);
    const S32 columns = llmax(1, (grid.getWidth() + gap) / (cardWidth + gap));
    const S32 w = (grid.getWidth() - gap * (columns - 1)) / columns;
    const S32 rows = (S32(shown.size()) + columns - 1) / columns;
    const S32 content = rows * (cardHeight + gap);
    mScroll = llclamp(mScroll, 0, llmax(0, content - grid.getHeight()));
    if (shown.empty())
    {
        AeloRPDraw::text(mOutfits.empty() ? "No outfits yet. Save what you are wearing with Save as new." : "Nothing matches.",
            grid.getCenterX(), grid.mTop - 60, c.muted, false, grid.getWidth() - 40, 1, false);
        return;
    }
    LLLocalClipRect clip(grid);
    for (size_t i = 0; i < shown.size(); ++i)
    {
        const Outfit& outfit = *shown[i];
        const S32 col = S32(i) % columns, row = S32(i) / columns;
        const S32 left = grid.mLeft + col * (w + gap), top = grid.mTop - row * (cardHeight + gap) + mScroll;
        const LLRect card(left, top, left + w, top - cardHeight);
        if (card.mBottom > grid.mTop || card.mTop < grid.mBottom) continue;
        LLRect visible = card;
        visible.intersectWith(grid);
        const bool over = visible.pointInRect(mMouseX, mMouseY);
        AeloRPDraw::card(card, over || outfit.worn, 16.f);
        const LLRect photo(card.mLeft + 1, card.mTop - 1, card.mRight - 1, card.mTop - photoHeight);
        // Its picture: one you took in Aelo, else the outfit's thumbnail, else a figure.
        Picture* local = nullptr;
        if (picture(pictureFile(outfit.id), outfit.id.asString(), local) && local && local->texture)
            AurexaProfileDraw::rounded(photo, 15.f, LLColor4::white, LLColor4::white, local->texture.get(),
                AurexaProfileDraw::cover(local->width, local->height, photo.getWidth(), photo.getHeight()));
        else if (outfit.thumbnail.notNull())
        {
            LLViewerFetchedTexture* texture = LLViewerTextureManager::getFetchedTexture(outfit.thumbnail, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
            if (texture) texture->addTextureStats(F32(photo.getWidth() * photo.getHeight()));
            if (texture && texture->getFullWidth() > 0)
                AurexaProfileDraw::rounded(photo, 15.f, LLColor4::white, LLColor4::white, texture,
                    AurexaProfileDraw::cover(texture->getFullWidth(), texture->getFullHeight(), photo.getWidth(), photo.getHeight()));
            else drawFigure(photo, c.accent % .35f);
        }
        else
        {
            AurexaProfileDraw::rounded(photo, 15.f, AurexaProfileDraw::mix(c.surface, c.accent, .14f), AurexaProfileDraw::mix(c.surface, c.text, .03f));
            drawFigure(photo, c.accent % .4f);
        }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        if (outfit.worn)
        {
            const LLRect tag(photo.mLeft + 10, photo.mTop - 10, photo.mLeft + 84, photo.mTop - 32);
            AurexaProfileDraw::rounded(tag, 9.f, pink, pink);
            AeloRPDraw::text("Wearing", tag.getCenterX(), tag.getCenterY(), LLColor4(.1f, .05f, .08f, 1.f), true, 70, 1);
        }
        {
            const LLRect heart(photo.mRight - 42, photo.mTop - 8, photo.mRight - 8, photo.mTop - 42);
            AurexaProfileDraw::ellipse(heart, LLColor4(0.f, 0.f, 0.f, .45f));
            AeloRPDraw::icon("path:12,20 5,13 5,9 8,6 12,9 16,6 19,9 19,13 12,20", LLRect(heart.mLeft + 8, heart.mTop - 8, heart.mRight - 8, heart.mBottom + 8),
                outfit.favorite ? pink : LLColor4::white, outfit.favorite ? 3.f : 1.8f);
            const LLUUID id = outfit.id;
            const bool fav = outfit.favorite;
            LLRect hitBox = heart;
            hitBox.intersectWith(grid);
            mHits.push_back({hitBox, [this, id, fav] { setFavorite(id, !fav); mNextRebuild = 0.; }});
        }
        if (over)
        {
            // Wear, Add on and the picture, on the picture.
            const S32 bw = (photo.getWidth() - 20 - 44 - 12) / 2;
            const S32 by = photo.mBottom + 10;
            const LLUUID id = outfit.id;
            button(LLRect(photo.mLeft + 10, by + 36, photo.mLeft + 10 + bw, by), "Wear", true, [id]
            {
                if (auto* folder = gInventory.getCategory(id)) LLAppearanceMgr::instance().wearInventoryCategory(folder, false, false);
            });
            button(LLRect(photo.mLeft + 16 + bw, by + 36, photo.mLeft + 16 + 2 * bw, by), "Add on", false, [id]
            {
                if (auto* folder = gInventory.getCategory(id)) LLAppearanceMgr::instance().wearInventoryCategory(folder, false, true);
            });
            const LLRect camera(photo.mRight - 54, by + 36, photo.mRight - 10, by);
            const bool overCamera = camera.pointInRect(mMouseX, mMouseY);
            AurexaProfileDraw::rounded(camera, 12.f, LLColor4(0.f, 0.f, 0.f, overCamera ? .7f : .5f), LLColor4(0.f, 0.f, 0.f, overCamera ? .7f : .5f));
            AeloRPDraw::icon("path:4,8 7,8 9,5 15,5 17,8 20,8 20,19 4,19 4,8|12,10 14,11 15,13 14,15 12,16 10,15 9,13 10,11 12,10",
                LLRect(camera.getCenterX() - 9, camera.getCenterY() + 9, camera.getCenterX() + 9, camera.getCenterY() - 9), LLColor4::white, 1.8f);
            mHits.push_back({camera, [this, id] { takePicture(id); }});
            if (overCamera) AeloRPDraw::text("New picture with a pose", photo.getCenterX(), by + 52, LLColor4::white, true, photo.getWidth() - 10, 1);
        }
        AeloRPDraw::text(outfit.name, card.mLeft + 14, card.mBottom + 38, c.text, true, w - 28);
        AeloRPDraw::text(llformat("%d items", outfit.items) + (outfit.worn ? " \xC2\xB7 wearing now" : ""), card.mLeft + 14, card.mBottom + 18, c.muted, false, w - 28);
    }
    if (content > grid.getHeight())
    {
        const S32 track = grid.getHeight(), thumb = llmax(30, track * grid.getHeight() / content);
        const S32 y = grid.mTop - (track - thumb) * mScroll / llmax(1, content - grid.getHeight());
        AurexaProfileDraw::rounded(LLRect(grid.mRight + 6, y, grid.mRight + 10, y - thumb), 2.f, c.text % .25f, c.text % .25f);
    }
}

void LLFloaterAeloOutfits::drawWearing(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const std::string query = lowered(mSearch->getText());
    const auto filtered = [&query](const std::vector<Row>& rows)
    {
        std::vector<const Row*> out;
        for (const auto& row : rows)
            if (query.empty() || lowered(row.name).find(query) != std::string::npos || lowered(row.where).find(query) != std::string::npos)
                out.push_back(&row);
        return out;
    };
    struct Group { const char* title; const char* hint; std::vector<const Row*> rows; };
    const Group clothing{"Clothing layers", "Drag a layer up to wear it over, down to wear it under", filtered(mClothing)};
    const Group body{"Body parts", "One of each is always worn", filtered(mBody)};
    const Group attachments{"Attachments", "Mesh body, head, hair and accessories", filtered(mAttachments)};
    constexpr S32 rowH = 46, head = 44, pad = 10;
    const auto height = [](const Group& g) { return head + llmax(1, S32(g.rows.size())) * rowH + pad; };
    const S32 colW = (area.getWidth() - gap - 12) / 2;
    const S32 leftH = height(clothing) + gap + height(body), rightH = height(attachments);
    const S32 content = llmax(leftH, rightH);
    mScroll = llclamp(mScroll, 0, llmax(0, content - area.getHeight()));
    mLayers.clear();
    const S32 target = mDragging ? dropLayer(mDragY) : -1;

    LLLocalClipRect clip(area);
    const auto drawGroup = [&](const Group& group, S32 left, S32 top, bool layers)
    {
        const LLRect card(left, top, left + colW, top - height(group));
        if (card.mBottom > area.mTop || card.mTop < area.mBottom) return;
        AeloRPDraw::card(card, false, 16.f);
        AeloRPDraw::text(group.title, card.mLeft + 14, card.mTop - 20, c.text, true, 200);
        const S32 titleW = AeloRPDraw::textWidth(group.title, true);
        AeloRPDraw::text(group.hint, card.mLeft + 22 + titleW, card.mTop - 20, c.muted, false, card.getWidth() - 40 - titleW - 40);
        AeloRPDraw::text(std::to_string(group.rows.size()), card.mRight - 14, card.mTop - 20, c.muted, true, 40, 2);
        if (group.rows.empty())
            AeloRPDraw::text(query.empty() ? "Nothing worn" : "Nothing matches", card.mLeft + 14, card.mTop - head - rowH / 2, c.muted, false, 200);
        for (size_t i = 0; i < group.rows.size(); ++i)
        {
            const Row& row = *group.rows[i];
            const S32 rowTop = card.mTop - head + 4 - S32(i) * rowH;
            const LLRect line(card.mLeft + 8, rowTop, card.mRight - 8, rowTop - rowH);
            if (line.mBottom > area.mTop || line.mTop < area.mBottom) continue;
            LLRect visible = line;
            visible.intersectWith(area);
            gl_rect_2d(line.mLeft + 6, line.mTop, line.mRight - 6, line.mTop - 1, c.text % .06f);
            const bool dragged = mDragging && row.item == mDragItem;
            if (dragged) AurexaProfileDraw::rounded(line, 10.f, c.accent % .12f, c.accent % .12f);
            else if (visible.pointInRect(mMouseX, mMouseY)) AurexaProfileDraw::rounded(line, 10.f, c.text % .05f, c.text % .05f);
            const S32 cy = line.getCenterY();
            if (layers && row.layered)
            {
                // A grip: this row can be dragged among layers of its type.
                mLayers.push_back({visible, row.item, row.type, row.layer});
                for (S32 dy = -6; dy <= 6; dy += 6)
                    for (S32 dx = 0; dx <= 6; dx += 6)
                        AurexaProfileDraw::ellipse(LLRect(line.mLeft + 14 + dx, cy + dy + 2, line.mLeft + 18 + dx, cy + dy - 2), c.muted);
                if (mDragging && row.type == mDragType && row.layer == target && !dragged)
                {
                    const S32 edge = target > mDragLayer ? line.mTop : line.mBottom;
                    gl_rect_2d(line.mLeft + 6, edge + 2, line.mRight - 6, edge - 1, c.accent);
                }
            }
            else AurexaProfileDraw::rounded(LLRect(line.mLeft + 8, cy + 14, line.mLeft + 36, cy - 14), 8.f, c.accent % .18f, c.accent % .18f);
            S32 right = line.mRight - 6;
            const LLUUID item = row.item;
            const auto iconButton = [&](const char* icon, std::function<void()> click)
            {
                LLRect b(right - 32, cy + 16, right, cy - 16);
                if (b.pointInRect(mMouseX, mMouseY)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
                AeloRPDraw::icon(icon, LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 1.8f);
                b.intersectWith(area);
                mHits.push_back({b, std::move(click)});
                right -= 36;
            };
            const bool bodyPart = row.type >= 0 && LLWearableType::getInstance()->getAssetType(LLWearableType::EType(row.type)) == LLAssetType::AT_BODYPART;
            if (!bodyPart) iconButton("close", [this, item] { LLAppearanceMgr::instance().removeItemFromAvatar(item); mNextRebuild = 0.; });
            if (row.type >= 0) iconButton("path:4,20 8,20 19,9 15,5 4,16 4,20", [item] { LLAgentWearables::editWearable(item); });
            AeloRPDraw::text(row.name, line.mLeft + 46, cy + 8, c.text, true, right - line.mLeft - 50);
            AeloRPDraw::text(row.where, line.mLeft + 46, cy - 10, c.muted, false, right - line.mLeft - 50);
        }
    };
    const S32 top = area.mTop + mScroll;
    drawGroup(clothing, area.mLeft, top, true);
    drawGroup(body, area.mLeft, top - height(clothing) - gap, false);
    drawGroup(attachments, area.mLeft + colW + gap, top, false);
    if (content > area.getHeight())
    {
        const S32 track = area.getHeight(), thumb = llmax(30, track * area.getHeight() / content);
        const S32 y = area.mTop - (track - thumb) * mScroll / llmax(1, content - area.getHeight());
        AurexaProfileDraw::rounded(LLRect(area.mRight - 6, y, area.mRight - 2, y - thumb), 2.f, c.text % .25f, c.text % .25f);
    }
}

void LLFloaterAeloOutfits::drawBody(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    struct Part { LLWearableType::EType type; const char* title; const char* text; const char* icon; };
    const std::array<Part, 6> parts{{
        {LLWearableType::WT_SHAPE, "Shape", "Height, face and body sliders. Changes show on you as you go.", "path:12,3 15,6 12,9 9,6 12,3|8,21 9,13 6,10 12,9 18,10 15,13 16,21"},
        {LLWearableType::WT_SKIN, "Skin", "Your skin and the layer under your clothing.", "path:4,12 6,6 12,4 18,6 20,12 18,18 12,20 6,18 4,12"},
        {LLWearableType::WT_EYES, "Eyes", "Eye colour and depth.", "path:2,12 7,7 12,5 17,7 22,12 17,17 12,19 7,17 2,12|12,9 15,12 12,15 9,12 12,9"},
        {LLWearableType::WT_HAIR, "Hair base", "The system hair under mesh hair.", "path:5,13 6,8 12,4 18,8 19,13|5,13 5,19|19,13 19,19"},
        {LLWearableType::WT_ALPHA, "Alpha", "Hides parts of your body under shoes and clothing.", "path:4,4 20,4 20,20 4,20 4,4|4,12 20,12"},
        {LLWearableType::WT_PHYSICS, "Physics", "Movement for chest, belly and bottom.", "path:4,12 8,7 12,12 16,17 20,12"}}};
    const S32 columns = area.getWidth() > 760 ? 3 : 2;
    const S32 w = (area.getWidth() - gap * (columns - 1)) / columns, h = 170;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        const auto& part = parts[i];
        const S32 col = S32(i) % columns, row = S32(i) / columns;
        const LLRect card(area.mLeft + col * (w + gap), area.mTop - row * (h + gap), area.mLeft + col * (w + gap) + w, area.mTop - row * (h + gap) - h);
        AeloRPDraw::card(card, card.pointInRect(mMouseX, mMouseY), 16.f);
        const LLRect icon(card.mLeft + 16, card.mTop - 16, card.mLeft + 56, card.mTop - 56);
        AurexaProfileDraw::rounded(icon, 12.f, c.accent % .16f, c.accent % .16f);
        AeloRPDraw::icon(part.icon, LLRect(icon.mLeft + 10, icon.mTop - 10, icon.mRight - 10, icon.mBottom + 10), c.accent, 1.8f);
        const U32 count = gAgentWearables.getWearableCount(part.type);
        const auto* wearable = count ? gAgentWearables.getViewerWearable(part.type, 0) : nullptr;
        AeloRPDraw::text(part.title, icon.mRight + 12, icon.getCenterY() + 9, c.text, true, card.getWidth() - 90);
        AeloRPDraw::text(wearable ? wearable->getName() + (count > 1 ? llformat(" + %u more", count - 1) : std::string()) : std::string("None worn"),
            icon.mRight + 12, icon.getCenterY() - 10, c.muted, false, card.getWidth() - 90);
        AeloRPDraw::text(part.text, card.mLeft + 16, icon.mBottom - 22, c.muted, false, card.getWidth() - 32);
        const LLUUID item = wearable ? wearable->getItemID() : LLUUID::null;
        const auto type = part.type;
        button(LLRect(card.mLeft + 16, card.mBottom + 52, card.mRight - 16, card.mBottom + 14), wearable ? std::string("Edit ") + lowered(part.title) :
            std::string("Add ") + lowered(part.title), wearable == nullptr, [item, type]
        {
            if (item.notNull()) LLAgentWearables::editWearable(item);
            else LLAgentWearables::createWearable(type, true);
        });
    }
}

S32 LLFloaterAeloOutfits::dropLayer(S32 y) const
{
    // The nearest row of the same type as the one being dragged.
    S32 best = -1, bestDistance = S32_MAX;
    for (const auto& layer : mLayers)
    {
        if (layer.type != mDragType) continue;
        const S32 distance = std::abs(layer.box.getCenterY() - y);
        if (distance < bestDistance) { bestDistance = distance; best = layer.layer; }
    }
    return best;
}

bool LLFloaterAeloOutfits::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (mSearch && mSearch->getRect().pointInRect(x, y)) return LLFloater::handleMouseDown(x, y, mask);
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click; // the list is rebuilt by what it does
            click();
            return true;
        }
    // Press on a clothing layer: it starts to drag once the pointer moves.
    if (mTab == Tab::Wearing)
        for (const auto& layer : mLayers)
            if (layer.box.pointInRect(x, y))
            {
                mDragItem = layer.item;
                mDragType = layer.type;
                mDragLayer = layer.layer;
                mDragStartY = mDragY = y;
                mDragging = false;
                gFocusMgr.setMouseCapture(this);
                return true;
            }
    return LLFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloOutfits::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (!hasMouseCapture() || mDragItem.isNull()) return LLFloater::handleMouseUp(x, y, mask);
    gFocusMgr.setMouseCapture(nullptr);
    if (mDragging)
    {
        const S32 target = dropLayer(y);
        if (target >= 0 && target != mDragLayer)
        {
            // Layers are reordered through the outfit's link to the item, not the item itself.
            const auto links = LLAppearanceMgr::instance().findCOFItemLinks(mDragItem);
            LLViewerInventoryItem* link = links.empty() ? nullptr : links.front().get();
            const bool under = target < mDragLayer;
            const bool moved = link && LLAppearanceMgr::instance().reorderWearable(link, U32(target));
            mStatus = !moved ? "That layer couldn't be moved right now." : under ? "Moved under." : "Moved over.";
            mStatusAt = LLFrameTimer::getElapsedSeconds();
        }
    }
    mDragItem.setNull();
    mDragging = false;
    mNextRebuild = 0.;
    return true;
}

bool LLFloaterAeloOutfits::handleHover(S32 x, S32 y, MASK mask)
{
    if (hasMouseCapture() && mDragItem.notNull())
    {
        mDragY = y;
        if (!mDragging && std::abs(y - mDragStartY) > 4) mDragging = true;
        getWindow()->setCursor(mDragging ? UI_CURSOR_ARROWDRAG : UI_CURSOR_HAND);
        return true;
    }
    for (const auto& hit : mHits)
        if (hit.box.pointInRect(x, y)) { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
    return LLFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloOutfits::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if ((mTab == Tab::Outfits || mTab == Tab::Wearing) && x > 340) { mScroll = llmax(0, mScroll + clicks * 60); return true; }
    return LLFloater::handleScrollWheel(x, y, clicks);
}
