/** Outfits & Appearance, redesigned. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelooutfits.h"
#include "llaeloclosekey.h"
#include "llaelofloaterredirect.h"

#include "llaelobodyart.h"
#include "llaelologinportrait.h"
#include "llaelowindowart.h"
#include "llagent.h"
#include "llagentwearables.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "indra_constants.h"
#include "llviewerobject.h"
#include "llviewermenu.h" // handle_attachment_edit
#include "lllocaltextureobject.h"
#include "llinventoryfunctions.h"
#include "llavatarappearancedefines.h"
#include "llui.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfloatersidepanelcontainer.h"
#include "llframetimer.h"
#include "llgesturemgr.h"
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
#include "llaeloavatarlive.h"
#include "llcallbacklist.h"
#include "workqueue.h"
#include <algorithm>
#include <set>

using namespace AeloWindowArt;

namespace
{
constexpr S32 left = 342, gap = 16, cardWidth = 190, cardHeight = 296, rowH = 58, groupHead = 50, groupFoot = 8;
const LLColor4 pink(1.f, .71f, .82f, 1.f);
const char* const upIcon = "path:6,14 12,8 18,14";
const char* const downIcon = "path:6,10 12,16 18,10";
const char* const pencilIcon = "path:4,20 8,20 19,9 15,5 4,16 4,20";
// A folder with its tab: opens your inventory at the item.
const char* const folderIcon = "path:3,6 9,6 11,9 21,9 21,19 3,19 3,6";
const char* const heartIcon = "path:12,20 8,16.4 5.2,13.4 4,10.6 4.3,7.6 6.2,5.6 8.8,5.2 10.9,6.3 12,8.2 13.1,6.3 15.2,5.2 17.8,5.6 19.7,7.6 20,10.6 18.8,13.4 16,16.4 12,20";
const char* const turnLeftIcon = "path:14,6 8,12 14,18";
const char* const turnRightIcon = "path:10,6 16,12 10,18";
const char* const insideIcon = "path:2,12 6,7.4 12,5.6 18,7.4 22,12 18,16.6 12,18.4 6,16.6 2,12|12,9 14.4,10 15,12 14.4,14 12,15 9.6,14 9,12 9.6,10 12,9";

// Looking inside a look: its pieces listed without wearing it, so single pieces
// can be added. There is one Outfits window, so this lives beside it.
struct Inside
{
    LLUUID outfit;            // null: the cards are showing
    S32 cardsScroll = 0;      // where the cards were, for going back
    std::set<LLUUID> chosen;  // pieces ticked to add together
};
Inside inside;

// Every kind of layer, from the outside in: the order Second Life always paints
// them in. You choose the order inside a kind; the kinds themselves stay put.
struct Kind
{
    LLWearableType::EType type;
    const char* title;
    const char* line;
    const char* about;
    U32 zones;
};
const std::array<Kind, 13> kinds{{
    {LLWearableType::WT_JACKET, "Jackets", "Over everything else", "A jacket is painted over every shirt and pair of pants you wear.", AeloBody::Upper | AeloBody::Hips},
    {LLWearableType::WT_SKIRT, "Skirts", "The old system skirt", "A skirt shape that comes with the system body. Most skirts today are mesh, so look in Attached for those.", AeloBody::Hips | AeloBody::Legs},
    {LLWearableType::WT_SHIRT, "Shirts", "Painted on your upper body", "A picture of a shirt painted on your upper body and arms.", AeloBody::Upper},
    {LLWearableType::WT_PANTS, "Pants", "Painted on your hips and legs", "A picture of pants painted on your hips and legs.", AeloBody::Lower},
    {LLWearableType::WT_GLOVES, "Gloves", "Painted on your hands and arms", "Gloves go under shirts and jackets.", AeloBody::Arms | AeloBody::Hands},
    {LLWearableType::WT_SHOES, "Shoes", "Painted on your feet", "The old painted shoes. Mesh shoes are in Attached.", AeloBody::Feet | AeloBody::Legs},
    {LLWearableType::WT_SOCKS, "Socks and stockings", "Under shoes and pants", "Socks, tights and stockings painted on your legs and feet.", AeloBody::Legs | AeloBody::Feet},
    {LLWearableType::WT_UNDERSHIRT, "Undershirts", "Under shirts", "Bras, bodysuits and tops that go under a shirt.", AeloBody::Upper},
    {LLWearableType::WT_UNDERPANTS, "Underpants", "Under pants", "Underwear and tights that go under pants.", AeloBody::Lower},
    {LLWearableType::WT_UNIVERSAL, "Universal (BOM) layers", "Over tattoos, under clothing", "Made for mesh bodies. It can cover any part of you, and goes over tattoos and under clothing.", AeloBody::All},
    {LLWearableType::WT_TATTOO, "Tattoos and makeup", "Right on your skin", "Makeup, freckles, body hair, shading and ink. It sits right on your skin, under everything else.", AeloBody::All},
    {LLWearableType::WT_ALPHA, "Alpha masks", "Hide parts of your body", "An alpha mask hides parts of your body, so skin doesn't poke through mesh clothing and shoes.", AeloBody::All},
    {LLWearableType::WT_PHYSICS, "Physics", "Bounce and sway", "Adds movement to your chest, belly and bottom. It isn't something you can see.", AeloBody::Chest | AeloBody::Torso | AeloBody::Hips}}};

const Kind* kindOf(S32 type)
{
    for (const auto& kind : kinds) if (S32(kind.type) == type) return &kind;
    return nullptr;
}

bool painted(S32 type) { return type != LLWearableType::WT_ALPHA && type != LLWearableType::WT_PHYSICS; }

// Attachments, by where they sit.
struct Region { const char* title; const char* line; };
const std::array<Region, 4> regions{{{"Head and hair", "Head, hair, eyes and jewelry"}, {"Body and arms", "Body, tops, hands and bags"},
    {"Hips, legs and feet", "Bottoms, shoes and tails"}, {"HUDs", "On your screen. Only you can see these"}}};

std::string lowered(std::string text)
{
    LLStringUtil::toLower(text);
    return text;
}

bool has(const std::string& text, std::initializer_list<const char*> words)
{
    for (const auto* word : words) if (text.find(word) != std::string::npos) return true;
    return false;
}

// Where an attachment point is on the figure.
U32 pointZones(const std::string& point, bool hud)
{
    if (hud) return 0;
    const std::string p = lowered(point);
    if (has(p, {"skull", "head", "ear", "eye", "nose", "mouth", "chin", "jaw", "tongue"})) return AeloBody::Head;
    if (has(p, {"neck"})) return AeloBody::Neck;
    if (has(p, {"hand", "finger", "ring"})) return AeloBody::Hands;
    if (has(p, {"arm"})) return AeloBody::Arms;
    if (has(p, {"shoulder", "wing"})) return AeloBody::Shoulders;
    if (has(p, {"chest", "spine", "pec", "breast"})) return AeloBody::Chest | AeloBody::Torso;
    if (has(p, {"stomach"})) return AeloBody::Waist;
    if (has(p, {"foot"})) return AeloBody::Feet;
    if (has(p, {"leg", "knee", "hind"})) return AeloBody::Legs;
    if (has(p, {"pelvis", "hip", "groin", "tail"})) return AeloBody::Hips;
    return AeloBody::All; // the avatar centre
}

S32 pointRegion(const std::string& point, bool hud)
{
    if (hud) return 3;
    const U32 zones = pointZones(point, hud);
    if (zones == AeloBody::Head || zones == AeloBody::Neck) return 0;
    return zones == AeloBody::Feet || zones == AeloBody::Legs || zones == AeloBody::Hips ? 2 : 1;
}

// Which parts of you a layer really paints, from the textures it has, and the
// one that shows best in a small square.
std::string layerLook(const LLViewerWearable& wearable, LLWearableType::EType type, U32& zones, LLUUID& texture)
{
    using namespace LLAvatarAppearanceDefines;
    const auto* dictionary = LLAvatarAppearance::getDictionary();
    const Kind* kind = kindOf(S32(type));
    const U32 possible = kind ? kind->zones : U32(AeloBody::All);
    const bool mask = type == LLWearableType::WT_ALPHA;
    const bool bySlot = mask || type == LLWearableType::WT_UNIVERSAL || type == LLWearableType::WT_TATTOO;
    std::string slots;
    U32 found = 0;
    S32 best = 99;
    for (S32 i = 0; dictionary && i < S32(TEX_NUM_INDICES); ++i)
    {
        const auto* entry = dictionary->getTexture(ETextureIndex(i));
        if (!entry || !entry->mIsLocalTexture || entry->mWearableType != type) continue;
        const auto* local = wearable.getLocalTextureObject(i);
        if (!local) continue;
        const LLUUID id = local->getID();
        if (id.isNull() || id == IMG_DEFAULT || id == IMG_DEFAULT_AVATAR) continue;
        // The white default leaves the body visible. Invisible hides the entire bake.
        if (mask && id == wearable.getDefaultTextureImageID(ETextureIndex(i))) continue;
        if (!mask && id == IMG_INVISIBLE) continue;
        U32 part = 0;
        S32 rank = 5;
        const char* slot = nullptr;
        switch (entry->mBakedTextureIndex)
        {
        case BAKED_UPPER: part = AeloBody::Upper; rank = 0; slot = "upper body"; break;
        case BAKED_LOWER: part = AeloBody::Lower; rank = 1; slot = "lower body"; break;
        case BAKED_HEAD: part = AeloBody::Head | AeloBody::Neck; rank = 2; slot = "head"; break;
        case BAKED_SKIRT: part = AeloBody::Hips | AeloBody::Legs; rank = 3; slot = "skirt"; break;
        case BAKED_HAIR: part = AeloBody::Head; rank = 4; slot = "hair"; break;
        case BAKED_EYES: part = AeloBody::Head; rank = 4; slot = "eyes"; break;
        case BAKED_LEFT_ARM: part = AeloBody::Arms | AeloBody::Hands; slot = "left arm"; break;
        case BAKED_LEFT_LEG: part = AeloBody::Legs | AeloBody::Feet; slot = "left leg"; break;
        case BAKED_AUX1: slot = "AUX 1"; break;
        case BAKED_AUX2: slot = "AUX 2"; break;
        case BAKED_AUX3: slot = "AUX 3"; break;
        default: break;
        }
        found |= part & possible;
        if (bySlot && slot)
        {
            if (!slots.empty()) slots += ", ";
            slots += slot;
        }
        if (id != IMG_INVISIBLE && rank < best) { best = rank; texture = id; }
    }
    zones = found || bySlot ? found : possible;
    if (type == LLWearableType::WT_PHYSICS) return "Movement";
    if (!bySlot) return "On your " + AeloBody::words(zones);
    if (slots.empty()) return mask ? "No active mask" : "No texture found";
    return (mask ? "Masks " : "On ") + slots;
}

// A picture that fills its frame, keeping the top: heads matter more than feet.
LLRectf headFirst(S32 width, S32 height, const LLRect& box)
{
    LLRectf uv = AurexaProfileDraw::cover(width, height, box.getWidth(), box.getHeight());
    const F32 spare = llmax(0.f, 1.f - uv.mTop) * .8f;
    uv.mTop += spare;
    uv.mBottom += spare;
    return uv;
}

// Darkens the foot of a card, easing in, so a name reads on any picture.
void footShade(const LLRect& card, S32 height)
{
    const LLColor4 dark(.03f, .035f, .05f, 1.f);
    for (const F32 part : {1.f, .72f, .46f})
        AeloRPDraw::rounded(LLRect(card.mLeft, card.mBottom + llmin(card.getHeight(), S32(F32(height) * part)), card.mRight, card.mBottom),
            18.f, dark % 0.f, dark % .55f);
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

// Does this piece, or a part linked to it, show the layers painted on you?
bool showsBakes(LLViewerObject* object)
{
    const auto shows = [](const LLViewerObject* part)
    {
        for (S32 i = 0; part && i < part->getNumTEs(); ++i)
            if (const auto* te = part->getTE(U8(i)); te && LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::isBakedImageId(te->getID())) return true;
        return false;
    };
    if (shows(object)) return true;
    for (const auto& child : object->getChildren()) if (shows(child)) return true;
    return false;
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
    mSearch->setKeystrokeCallback([this](LLLineEditor*, void*)
    {
        mScroll = 0;
        mScrollShown.snap(0.f);
        mPlace.clear();
        mSelected.setNull();
        mRevealSelection = true;
    }, nullptr);
    return true;
}

void LLFloaterAeloOutfits::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    // Old ways in name a page of the classic window; they arrive as a tab here.
    if (const std::string tab = key.isMap() ? key["tab"].asString() : std::string(); !tab.empty())
        show(tab == "layers" ? Tab::Layers : tab == "attached" ? Tab::Attached : tab == "body" ? Tab::Body : Tab::Outfits);
    mNextRebuild = 0.;
    mNextStamps = 0.;
}

void LLFloaterAeloOutfits::onClose(bool app_quitting)
{
    if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    mTurning = false;
    mPendingPicture.setNull();
    LLAeloScrollFloater::onClose(app_quitting);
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

    // What you are wearing, outermost first.
    const auto addWearables = [this](LLWearableType::EType type)
    {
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
            row.type = S32(type);
            row.layered = !body && painted(row.type) && count > 1;
            row.layer = S32(i);
            row.count = S32(count);
            row.where = body ? LLWearableType::getInstance()->getTypeLabel(type) : layerLook(*wearable, type, row.zones, row.texture);
            if (const auto* item = gInventory.getItem(row.item))
            {
                row.picture = item->getThumbnailUUID();
                if (!item->getName().empty()) row.name = item->getName();
            }
            (body ? mBody : mClothing).push_back(row);
        }
    };
    for (const auto& kind : kinds) addWearables(kind.type);
    for (S32 t = 0; t < S32(LLWearableType::WT_COUNT); ++t)
        if (!kindOf(t)) addWearables(LLWearableType::EType(t));
    mBakes = false;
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
                if (item) row.picture = item->getThumbnailUUID();
                row.hud = attachment->getIsHUDAttachment();
                row.where = attachment->getName();
                row.zones = pointZones(row.where, row.hud);
                row.region = pointRegion(row.where, row.hud);
                row.bakes = !row.hud && showsBakes(object);
                mBakes = mBakes || row.bakes;
                mAttachments.push_back(row);
            }
        }
    std::stable_sort(mAttachments.begin(), mAttachments.end(), [](const Row& a, const Row& b) { return a.region < b.region; });
}

bool LLFloaterAeloOutfits::picture(const std::string& path, const std::string& key, Picture*& out)
{
    auto& entry = mPictures[key];
    out = &entry;
    if (entry.loading || path.empty() || (entry.stamp >= 0. && LLFrameTimer::getElapsedSeconds() < mNextStamps))
        return entry.texture.notNull();
    llstat status{};
    const F64 stamp = LLFile::stat(path, &status) == 0 ? F64(status.st_mtime) : 0.;
    if (stamp == entry.stamp) return entry.texture.notNull();
    entry.stamp = stamp;
    entry.texture = nullptr;
    if (stamp <= 0.) return false;
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) { entry.stamp = -1.; return false; }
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
    {
        entry.loading = false;
        entry.stamp = -1.;
    }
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
                self->say(saved ? "New picture saved." : "The picture couldn't be saved.");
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
        say("Putting it on for its picture\xE2\x80\xA6");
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

F32 LLFloaterAeloOutfits::heat(const std::string& key, bool on)
{
    if (mHeat.size() > 600) mHeat.clear();
    auto& spring = mHeat[key];
    AeloMotion::step(spring, on ? 1.f : 0.f);
    return AeloMotion::clamp01(spring.value);
}

bool LLFloaterAeloOutfits::over(const LLRect& box) const
{
    return !mDragging && box.pointInRect(mMouseX, mMouseY);
}

void LLFloaterAeloOutfits::button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click, bool enabled,
    const char* icon, const std::string& key)
{
    const auto c = AeloRPDraw::colors();
    LLRect seen = box;
    if (!mClip.isEmpty()) seen.intersectWith(mClip);
    const F32 warm = heat(key.empty() ? label : key, enabled && over(seen));
    const F32 radius = llmin(13.f, F32(box.getHeight()) * .5f);
    LLColor4 ink = enabled ? c.text : c.muted % .7f;
    if (primary && enabled)
    {
        const LLColor4 face = AurexaProfileDraw::mix(c.accent, LLColor4::white, .14f * warm);
        AeloRPDraw::rounded(box, radius, AurexaProfileDraw::mix(face, LLColor4::white, .1f), face);
        ink = c.on;
    }
    else
    {
        const LLColor4 inside = AurexaProfileDraw::mix(c.surface, c.text, enabled ? (c.light ? .02f : .055f) + .05f * warm : .02f);
        framed(box, radius, c.text % (enabled ? .13f + .16f * warm : .08f), inside);
    }
    const S32 mark = icon ? 16 : 0, space = icon && !label.empty() ? 7 : 0;
    const S32 wide = label.empty() ? 0 : llmin(AeloRPDraw::textWidth(label, true), box.getWidth() - 16 - mark - space);
    const S32 x = box.getCenterX() - (mark + space + wide) / 2;
    if (icon) AeloRPDraw::icon(icon, LLRect(x, box.getCenterY() + 8, x + 16, box.getCenterY() - 8), ink, 1.8f);
    if (!label.empty()) AeloRPDraw::text(label, x + mark + space, box.getCenterY(), ink, true, wide + 6);
    if (enabled && click && !seen.isEmpty()) mHits.push_back({seen, std::move(click)});
}

void LLFloaterAeloOutfits::iconButton(const LLRect& box, const char* icon, const std::string& hint, std::function<void()> click, bool enabled)
{
    const auto c = AeloRPDraw::colors();
    LLRect seen = box;
    if (!mClip.isEmpty()) seen.intersectWith(mClip);
    const bool hot = over(seen);
    if (hot && enabled) AeloRPDraw::rounded(box, 9.f, c.text % .11f, c.text % .11f);
    AeloRPDraw::icon(icon, square(box, 17), enabled ? (hot ? c.text : AurexaProfileDraw::mix(c.muted, c.text, .35f)) : c.text % .16f, 1.9f);
    if (hot) { mTip = hint; mTipBox = box; }
    if (enabled && seen.getHeight() > 4) mHits.push_back({seen, std::move(click)});
    else if (seen.getHeight() > 4) mHits.push_back({seen, {}});
}

// Keeps the page inside its content, eases it along and draws its bar.
S32 LLFloaterAeloOutfits::scrolled(S32 content, const LLRect& view)
{
    const S32 most = llmax(0, content - view.getHeight());
    mScroll = llclamp(mScroll, 0, most);
    AeloMotion::step(mScrollShown, F32(mScroll), AeloMotion::gentle);
    if (mScrollShown.value > F32(most)) mScrollShown.snap(F32(most));
    scrollBar(view, view.mRight + 8, most, mScroll, AeloRPDraw::colors().text, &mScrollShown);
    return llclamp(ll_round(mScrollShown.value), 0, most);
}

void LLFloaterAeloOutfits::show(Tab tab)
{
    if (inside.outfit.notNull())
    {
        // Any tab, Outfits included, leaves the look you were looking inside.
        inside.outfit.setNull();
        mScroll = mTab == tab ? inside.cardsScroll : 0;
        mScrollShown.snap(F32(mScroll));
    }
    if (mTab == tab) return;
    mTab = tab;
    mScroll = 0;
    mScrollShown.snap(0.f);
    mArrive.snap(0.f);
    mPlace.clear();
    mSelected.setNull();
    mVisibleItems.clear();
    mRevealSelection = !mSearch->getText().empty();
}

void LLFloaterAeloOutfits::say(const std::string& text, bool undo)
{
    mStatus = text;
    mStatusAt = LLFrameTimer::getElapsedSeconds();
    mCanUndo = undo;
}

void LLFloaterAeloOutfits::draw()
{
    if (isMinimized()) { LLFloater::draw(); return; }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now >= mNextRebuild && mDragItem.isNull()) rebuild();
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
    clearScrollBars();
    mTip.clear();
    mClip = LLRect();
    AeloMotion::step(mArrive, 1.f, AeloMotion::gentle);

    AeloRPDraw::window(this, 20.f);
    const LLRect field(llmax(left + 190, W - 384), H - 18, W - 66, H - 54);
    if (mSearch->getRect() != field) mSearch->setShape(field);
    auto* close = AeloCloseKey::place(this, LLRect(W - 54, H - 18, W - 18, H - 54));
    LLFloater::draw();
    AeloRPDraw::icon("path:20,20 15.8,15.8|17.5,10.5 16.4,14.2 13,17 8,17 4.6,14.2 3.5,10.5 4.6,6.8 8,4 13,4 16.4,6.8 17.5,10.5",
        LLRect(field.mLeft + 13, field.getCenterY() + 8, field.mLeft + 29, field.getCenterY() - 8), c.muted, 1.9f);
    if (mSearch->getText().empty() && !mSearch->hasFocus())
        AeloRPDraw::text(mTab == Tab::Outfits ? "Search your outfits" : "Search what you are wearing", field.mLeft + 38, field.getCenterY(), c.muted,
            false, field.getWidth() - 48);
    if (close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::ellipse(b, c.text % .12f);
        AeloRPDraw::icon("close", square(b, 16), c.text, 2.f);
    }

    // Title, tabs and tools.
    static const std::array<std::pair<const char*, const char*>, 4> titles{{{"Outfits", "Looks you saved"}, {"Layers", "Painted on your body"},
        {"Attached", "Mesh, hair and accessories"}, {"Body", "Your shape, skin and eyes"}}};
    const auto& title = titles[size_t(mTab)];
    headline(title.first, left, H - 29, c.text, 1.65f, 180);
    AeloRPDraw::text(title.second, left, H - 53, c.muted, false, field.mLeft - left - 12);
    const LLRect strip(left, H - 70, left + 404, H - 110);
    AeloRPDraw::rounded(strip, 20.f, c.text % .06f, c.text % .06f);
    const S32 each = (strip.getWidth() - 8) / 4;
    AeloMotion::step(mTabShown, F32(S32(mTab)));
    {
        const S32 x = strip.mLeft + 4 + ll_round(mTabShown.value * F32(each));
        AeloRPDraw::rounded(LLRect(x, strip.mTop - 4, x + each, strip.mBottom + 4), 16.f, c.accent, c.accent);
    }
    const std::array<size_t, 4> counts{mOutfits.size(), mClothing.size(), mAttachments.size(), mBody.size()};
    for (S32 i = 0; i < 4; ++i)
    {
        const LLRect box(strip.mLeft + 4 + i * each, strip.mTop - 4, strip.mLeft + 4 + (i + 1) * each, strip.mBottom + 4);
        const bool on = S32(mTab) == i;
        const F32 warm = heat(std::string("tab") + titles[size_t(i)].first, over(box));
        const std::string label = titles[size_t(i)].first, count = std::to_string(counts[size_t(i)]);
        const S32 w = AeloRPDraw::textWidth(label, true), all = w + 6 + AeloRPDraw::textWidth(count, false), x = box.getCenterX() - all / 2;
        AeloRPDraw::text(label, x, box.getCenterY(), on ? c.on : AurexaProfileDraw::mix(c.muted, c.text, .35f + .65f * warm), true, w + 8);
        AeloRPDraw::text(count, x + w + 6, box.getCenterY(), (on ? c.on : c.muted) % .75f, false, 40);
        mHits.push_back({box, [this, i] { show(Tab(i)); }});
    }
    {
        // Shorter names when there is little room, the plain marks when there is none.
        struct Tool { const char* label; void (*open)(); const char* icon; };
        static const std::array<Tool, 4> tools{{
            {"Try on", [] { LLFloaterReg::showInstance("aelo_tryon_queue"); }, "path:12,3 14.5,9.5 21,12 14.5,14.5 12,21 9.5,14.5 3,12 9.5,9.5 12,3"},
            {"Catalog", [] { LLFloaterReg::showInstance("aelo_outfit_catalog"); }, "path:4,4 10,4 10,10 4,10 4,4|14,4 20,4 20,10 14,10 14,4|4,14 10,14 10,20 4,20 4,14|14,14 20,14 20,20 14,20 14,14"},
            {"Hair and jewelry", [] { LLFloaterReg::showInstance("aelo_accessory_motion"); }, "path:4,5 6,12 12,16 18,12 20,5|12,16 14,18.5 12,21 10,18.5 12,16"},
            {"Classic", [] { AeloFloaterRedirect::Direct direct; LLFloaterReg::showInstance("appearance"); }, "path:3,5 21,5 21,19 3,19 3,5|3,9 21,9"}}};
        S32 wanted = 0;
        for (const auto& tool : tools) wanted += AeloRPDraw::textWidth(tool.label, true) + 47;
        const bool words = wanted + 18 <= W - 20 - strip.mRight;
        S32 x = W - 20;
        for (size_t i = tools.size(); i-- > 0;)
        {
            const auto& tool = tools[i];
            const S32 w = words ? AeloRPDraw::textWidth(tool.label, true) + 41 : 36;
            const LLRect box(x - w, strip.mTop - 2, x, strip.mBottom + 2);
            button(box, words ? tool.label : "", false, tool.open, true, tool.icon, tool.label);
            if (!words && over(box)) { mTip = tool.label; mTipBox = box; }
            x -= w + 6;
        }
    }

    drawYou(LLRect(14, H - 14, 322, 14));

    const LLRect area(left, H - 124, W - 24, 16);
    if (mTab == Tab::Outfits) drawOutfits(area);
    else if (mTab == Tab::Body) drawBody(area);
    else
    {
        // The list, and beside it what the chosen piece is.
        const bool room = area.getWidth() >= 720;
        LLRect list = area;
        if (room) list.mRight -= 282;
        drawWorn(list);
        if (room) drawDetails(LLRect(area.mRight - 266, area.mTop, area.mRight, area.mBottom));
    }
    mClip = LLRect();
    if (now >= mNextStamps) mNextStamps = now + 2.;

    if (!mStatus.empty() && now - mStatusAt < (mCanUndo ? 9. : 6.))
    {
        const F32 in = heat("toast", true);
        const bool worn = (mTab == Tab::Layers || mTab == Tab::Attached) && area.getWidth() >= 720;
        const S32 available = area.getWidth() - (worn ? 282 : 0);
        const S32 padding = 40 + (mCanUndo ? 74 : 0);
        const S32 w = llmin(available, AeloRPDraw::textWidth(mStatus, false) + padding);
        const S32 middle = left + available / 2;
        const LLRect toast(middle - w / 2, 64 + S32(8.f * in) - 8, middle + w / 2, 24 + S32(8.f * in) - 8);
        shadow(toast, 20.f, 1.f);
        const LLColor4 plate = AurexaProfileDraw::mix(c.surface, c.text, c.light ? .9f : .16f);
        framed(toast, 20.f, c.text % .2f, plate);
        AeloRPDraw::text(mStatus, toast.mLeft + 20, toast.getCenterY(), c.light ? c.surface : c.text, false, w - padding);
        mHits.push_back({toast, {}}); // block controls underneath the message
        if (mCanUndo)
        {
            const LLRect box(toast.mRight - 70, toast.mTop - 5, toast.mRight - 6, toast.mBottom + 5);
            AeloRPDraw::rounded(box, 15.f, c.accent, c.accent);
            AeloRPDraw::text("Undo", box.getCenterX(), box.getCenterY(), c.on, true, 60, 1);
            mHits.push_back({box, [this] { undoMove(); }});
        }
    }
    else { mCanUndo = false; heat("toast", false); }

    if (!mTip.empty())
    {
        const S32 w = llmin(W - 16, AeloRPDraw::textWidth(mTip, false) + 20);
        const S32 x = llclamp(mTipBox.getCenterX() - w / 2, 8, W - w - 8), y = mTipBox.mTop + 32 < H - 4 ? mTipBox.mTop + 32 : mTipBox.mBottom - 6;
        const LLRect box(x, y, x + w, y - 26);
        shadow(box, 9.f, .7f);
        const LLColor4 plate = AurexaProfileDraw::mix(c.surface, c.text, c.light ? .9f : .2f);
        AeloRPDraw::rounded(box, 9.f, plate, plate);
        AeloRPDraw::text(mTip, box.getCenterX(), box.getCenterY(), c.light ? c.surface : c.text, false, w - 8, 1);
    }
}

void LLFloaterAeloOutfits::drawYou(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    // A tall portrait: you as you look now, with your outfit under it.
    AeloRPDraw::rounded(area, 16.f, AurexaProfileDraw::mix(c.surface, c.accent, c.light ? .26f : .24f),
        AurexaProfileDraw::mix(c.surface, c.accent, c.light ? .07f : .05f));
    const S32 info = 238;
    const LLRect stage(area.mLeft, area.mTop - 10, area.mRight, area.mBottom + info - 14);
    for (S32 i = 5; i >= 1; --i)
    {
        const S32 w = stage.getWidth() * i / 11, h = stage.getHeight() * i / 11;
        AurexaProfileDraw::ellipse(LLRect(stage.getCenterX() - w, stage.getCenterY() + h + 20, stage.getCenterX() + w, stage.getCenterY() - h + 20),
            LLColor4::white % (c.light ? .09f : .022f));
    }
    for (S32 i = 4; i >= 1; --i)
        AurexaProfileDraw::ellipse(LLRect(stage.getCenterX() - 22 * i, stage.mBottom + 16 + 3 * i, stage.getCenterX() + 22 * i, stage.mBottom + 16 - 3 * i),
            LLColor4::black % (c.light ? .05f : .1f));
    mStage = stage;
    // You as you are right now, drawn live by the viewer's own renderer.
    // Nothing is photographed, read back or uploaded: you are there at once,
    // your outfit shows as it changes, and you turn smoothly.
    AeloMotion::step(mYawShown, mYaw, AeloMotion::gentle);
    bool live = false;
    if (AeloAvatarPhoto::available())
    {
        gGL.pushUIMatrix();
        gGL.translateUI(F32(stage.mLeft), F32(stage.mBottom), 0.f);
        live = AeloAvatarPhoto::drawLive(stage.getWidth(), stage.getHeight(), 1.f, mYawShown.value);
        gGL.popUIMatrix();
    }
    // Drawn already while the last pieces and pictures arrive.
    const bool loading = !live || AeloAvatarPhoto::liveLoading();
    if (!live)
    {
        // Until your outfit has been read: your last picture, or a figure.
        Picture* me = nullptr;
        const std::string key = LLStartUp::getUserId();
        if (picture(key.empty() ? std::string() : AeloLoginPortrait::pictureFile(key), "self", me) && me && me->texture)
            AeloRPDraw::rounded(stage, 16.f, LLColor4::white, LLColor4::white, me->texture.get(),
                AurexaProfileDraw::cover(me->width, me->height, stage.getWidth(), stage.getHeight()));
        else
        {
            LLRect box = stage;
            box.stretch(-34);
            AeloBody::badge(box, 0, AurexaProfileDraw::mix(c.surface, c.accent, .5f), c.accent);
        }
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        const LLRect tag(area.mLeft + 14, area.mTop - 14, area.mLeft + 14 + AeloRPDraw::textWidth("You, now", true) + 34, area.mTop - 40);
        AeloRPDraw::rounded(tag, 13.f, c.surface % .72f, c.surface % .72f);
        AurexaProfileDraw::ellipse(LLRect(tag.mLeft + 11, tag.getCenterY() + 4, tag.mLeft + 19, tag.getCenterY() - 4), loading ? c.warn : c.good);
        AeloRPDraw::text(loading ? "Loading" : "You, now", tag.mLeft + 25, tag.getCenterY(), c.text, true, 70);
    }
    if (AeloAvatarPhoto::available())
        for (const S32 way : {-1, 1})
        {
            const S32 x = way < 0 ? area.mLeft + 10 : area.mRight - 44, y = stage.getCenterY();
            const LLRect box(x, y + 17, x + 34, y - 17);
            const F32 warm = heat(way < 0 ? "turn-" : "turn+", over(box));
            AurexaProfileDraw::ellipse(box, c.surface % (.45f + .4f * warm));
            AeloRPDraw::icon(way < 0 ? turnLeftIcon : turnRightIcon, square(box, 18), c.text, 2.f);
            if (over(box)) { mTip = "Turn around (or drag the picture)"; mTipBox = box; }
            mHits.push_back({box, [this, way] { mYaw += 45.f * F32(way); }});
        }

    // Your outfit, on a plate that rises over the picture.
    const LLRect plate(area.mLeft + 10, area.mBottom + info - 10, area.mRight - 10, area.mBottom + 10);
    const LLColor4 tone = AurexaProfileDraw::mix(c.surface, c.text, c.light ? 0.f : .035f);
    framed(plate, 14.f, c.text % .1f, tone % .97f);
    const S32 L = plate.mLeft + 14, R = plate.mRight - 14;
    std::string name;
    const bool named = LLAppearanceMgr::instance().getBaseOutfitName(name);
    const bool dirty = LLAppearanceMgr::instance().isOutfitDirty();
    AeloRPDraw::text(named ? "You're wearing" : "Not saved yet", L, plate.mTop - 20, c.muted, false, 140);
    if (dirty && named)
    {
        const S32 w = AeloRPDraw::textWidth("Changed", true) + 18;
        const LLRect tag(R - w, plate.mTop - 10, R, plate.mTop - 30);
        AeloRPDraw::rounded(tag, 10.f, pink % .2f, pink % .2f);
        AeloRPDraw::text("Changed", tag.getCenterX(), tag.getCenterY(), c.light ? LLColor4(.75f, .2f, .45f, 1.f) : pink, true, w, 1);
    }
    headline(named ? name : std::string("This look"), L, plate.mTop - 43, c.text, 1.28f, R - L);
    S32 y = plate.mTop - 62;
    const S32 half = (R - L - 8) / 2;
    button(LLRect(L, y, L + half, y - 40), "Save changes", true, [this]
    {
        if (LLAppearanceMgr::instance().isOutfitLocked() || !LLAppearanceMgr::instance().updateBaseOutfit())
            say("Couldn't save changes right now.");
    }, named && dirty && !LLAppearanceMgr::instance().isOutfitLocked());
    button(LLRect(R - half, y, R, y - 40), "Save as new", !named, [this] { saveAs(); });
    y -= 56;
    gl_rect_2d(L, y + 2, R, y + 1, c.text % .08f);
    const auto first = [](LLWearableType::EType type)
    {
        return gAgentWearables.getWearableCount(type) ? gAgentWearables.getWearableItemID(type, 0) : LLUUID::null;
    };
    struct Quick { const char* label; const char* icon; std::function<void()> click; };
    const std::array<Quick, 3> tools{{
        {"Shape", "path:9,3 7,7 9,11 7,16 5,21|15,3 17,7 15,11 17,16 19,21|9,11 15,11|8,16 16,16", [first] { if (const auto id = first(LLWearableType::WT_SHAPE); id.notNull()) LLAgentWearables::editWearable(id); }},
        {"Skin", "path:12,3 16,9 18,14 16,19 12,21 8,19 6,14 8,9 12,3", [first] { if (const auto id = first(LLWearableType::WT_SKIN); id.notNull()) LLAgentWearables::editWearable(id); }},
        {"Add item", "path:12,5 12,19|5,12 19,12", [] { AeloFloaterRedirect::Direct direct; LLFloaterSidePanelContainer::showPanel("appearance", LLSD().with("type", "edit_outfit")); }}}};
    const S32 third = (R - L) / 3;
    for (S32 i = 0; i < 3; ++i)
    {
        const LLRect box(L + i * third, y - 4, L + (i + 1) * third, y - 62);
        const F32 warm = heat(std::string("quick") + tools[size_t(i)].label, over(box));
        if (warm > .01f) AeloRPDraw::rounded(box, 12.f, c.text % (.07f * warm), c.text % (.07f * warm));
        const LLRect mark(box.getCenterX() - 11, box.mTop - 9, box.getCenterX() + 11, box.mTop - 31);
        AeloRPDraw::icon(tools[size_t(i)].icon, mark, AurexaProfileDraw::mix(c.accent, c.text, .3f * warm), 1.8f);
        AeloRPDraw::text(tools[size_t(i)].label, box.getCenterX(), box.mBottom + 13, c.text, false, third - 4, 1);
        mHits.push_back({box, tools[size_t(i)].click});
    }
    if (isAgentAvatarValid())
    {
        const U32 complexity = gAgentAvatarp->getVisualComplexity();
        static LLCachedControl<U32> limit(gSavedSettings, "RenderAvatarMaxComplexity", 0);
        const bool fits = limit() == 0 || complexity <= limit();
        AurexaProfileDraw::ellipse(LLRect(L, plate.mBottom + 20, L + 8, plate.mBottom + 12), fits ? c.good : c.warn);
        std::string count = std::to_string(complexity);
        for (S32 at = S32(count.size()) - 3; at > 0; at -= 3) count.insert(size_t(at), ",");
        AeloRPDraw::text("Complexity " + count + (fits ? "" : " \xC2\xB7 over your limit"), L + 15, plate.mBottom + 16, c.muted, false, R - L - 15);
    }
}

void LLFloaterAeloOutfits::drawOutfits(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    if (inside.outfit.notNull() && !gInventory.getCategory(inside.outfit)) show(Tab::Outfits); // the look was deleted
    if (inside.outfit.notNull())
    {
        // Inside a look: every piece, what it is and whether it is on you now.
        // Nothing goes on until you say so, one piece or several ticked ones.
        const LLUUID outfitId = inside.outfit;
        LLViewerInventoryCategory* folder = gInventory.getCategory(outfitId);
        const bool loading = folder->getVersion() == LLViewerInventoryCategory::VERSION_UNKNOWN;
        if (loading) folder->fetch();
        struct Piece
        {
            LLUUID item, picture;
            std::string name, kind;
            S32 type = -1, group = 2;
            bool worn = false, gesture = false, missing = false;
        };
        static const char* const groupNames[] = {"Body", "Clothing", "Attached", "Gestures", "Other"};
        std::vector<Piece> pieces;
        std::vector<std::pair<LLUUID, bool>> picked; // ticked and still addable: item, is a gesture
        LLInventoryModel::cat_array_t* inner = nullptr;
        LLInventoryModel::item_array_t* links = nullptr;
        gInventory.getDirectDescendentsOf(outfitId, inner, links);
        const std::string query = lowered(mSearch->getText());
        S32 total = 0, wearing = 0;
        if (links)
            for (const auto& link : *links)
            {
                if (!link || link->getActualType() == LLAssetType::AT_LINK_FOLDER) continue;
                Piece piece;
                piece.item = link->getLinkedUUID();
                const LLViewerInventoryItem* item = gInventory.getItem(piece.item);
                piece.missing = !item;
                piece.name = item ? item->getName() : link->getName();
                const LLAssetType::EType asset = item ? item->getType() : LLAssetType::AT_NONE;
                if (asset == LLAssetType::AT_BODYPART || asset == LLAssetType::AT_CLOTHING)
                {
                    piece.type = S32(item->getWearableType());
                    piece.kind = LLWearableType::getInstance()->getTypeLabel(item->getWearableType());
                    piece.group = asset == LLAssetType::AT_BODYPART ? 0 : 1;
                }
                else if (asset == LLAssetType::AT_OBJECT) piece.kind = "Attachment";
                else if (asset == LLAssetType::AT_GESTURE)
                {
                    piece.kind = "Gesture";
                    piece.group = 3;
                    piece.gesture = true;
                }
                else
                {
                    piece.kind = item ? "Kept with the look" : "No longer in your inventory";
                    piece.group = 4;
                    piece.missing = true; // nothing to put on
                }
                if (item)
                {
                    piece.picture = item->getThumbnailUUID();
                    piece.worn = !piece.missing && get_is_item_worn(piece.item);
                }
                ++total;
                wearing += piece.worn ? 1 : 0;
                if (!piece.worn && !piece.missing && inside.chosen.count(piece.item)) picked.emplace_back(piece.item, piece.gesture);
                if (!query.empty() && lowered(piece.name).find(query) == std::string::npos &&
                    lowered(piece.kind).find(query) == std::string::npos) continue;
                pieces.push_back(piece);
            }
        std::stable_sort(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b)
        {
            if (a.group != b.group) return a.group < b.group;
            return LLStringUtil::compareInsensitive(a.name, b.name) < 0;
        });

        // Back, the look's name, and what to do with all of it or the ticked pieces.
        const S32 backWidth = AeloRPDraw::textWidth("Looks", true) + 46;
        button(LLRect(area.mLeft, area.mTop, area.mLeft + backWidth, area.mTop - 34), "Looks", false, [this] { show(Tab::Outfits); },
            true, turnLeftIcon, "inside back");
        S32 right = area.mRight;
        const auto head = [&](const std::string& label, bool primary, std::function<void()> click)
        {
            const S32 w = AeloRPDraw::textWidth(label, true) + 34;
            button(LLRect(right - w, area.mTop, right, area.mTop - 34), label, primary, std::move(click), true, nullptr, "inside " + label);
            right -= w + 8;
        };
        if (picked.empty())
        {
            head("Wear all", true, [this, outfitId]
            {
                if (auto* look = gInventory.getCategory(outfitId)) LLAppearanceMgr::instance().wearInventoryCategory(look, false, false);
                mNextRebuild = 0.;
            });
            head("Add all", false, [this, outfitId]
            {
                if (auto* look = gInventory.getCategory(outfitId)) LLAppearanceMgr::instance().wearInventoryCategory(look, false, true);
                mNextRebuild = 0.;
            });
        }
        else
        {
            head(picked.size() == 1 ? std::string("Add 1 piece") : llformat("Add %d pieces", S32(picked.size())), true, [this, picked]
            {
                uuid_vec_t wear;
                for (const auto& [item, gesture] : picked)
                {
                    if (gesture) LLGestureMgr::instance().activateGesture(item);
                    else wear.push_back(item);
                }
                if (!wear.empty()) LLAppearanceMgr::instance().wearItemsOnAvatar(wear, true, false);
                say(picked.size() == 1 ? std::string("Adding 1 piece") : llformat("Adding %d pieces", S32(picked.size())));
                inside.chosen.clear();
                mNextRebuild = 0.;
            });
            head("Clear", false, [] { inside.chosen.clear(); });
        }
        const S32 titleLeft = area.mLeft + backWidth + 14, titleWidth = right - titleLeft - 8;
        AeloRPDraw::text(folder->getName(), titleLeft, area.mTop - 9, c.text, true, titleWidth, 0, false);
        std::string count = total == 1 ? std::string("1 piece") : llformat("%d pieces", total);
        if (wearing > 0) count += llformat(" \xC2\xB7 %d on you now", wearing);
        count += " \xC2\xB7 tick pieces to add several at once";
        AeloRPDraw::text(count, titleLeft, area.mTop - 27, c.muted, false, titleWidth);

        const LLRect list(area.mLeft, area.mTop - 48, area.mRight, area.mBottom);
        constexpr S32 line = 52, step = 58, label = 30;
        S32 content = 0, before = -1;
        for (const auto& piece : pieces)
        {
            content += (piece.group != before ? label : 0) + step;
            before = piece.group;
        }
        const S32 offset = scrolled(content, list);
        if (pieces.empty())
        {
            AeloRPDraw::text(!query.empty() ? "Nothing in this look matches." : loading ? "Getting its pieces..." : "This look is empty.",
                list.getCenterX(), list.mTop - 80, c.muted, false, list.getWidth() - 40, 1, false);
            return;
        }
        mClip = list;
        LLLocalClipRect clip(list);
        S32 top = list.mTop + offset;
        before = -1;
        for (const auto& piece : pieces)
        {
            if (piece.group != before)
            {
                before = piece.group;
                if (top - label < list.mTop && top > list.mBottom)
                    AeloRPDraw::text(groupNames[llclamp(piece.group, 0, 4)], list.mLeft + 4, top - 17, c.muted, true, 200);
                top -= label;
            }
            const LLRect row(list.mLeft, top, list.mRight, top - line);
            top -= step;
            if (row.mBottom > list.mTop || row.mTop < list.mBottom) continue;
            LLRect visible = row;
            visible.intersectWith(list);
            const LLUUID item = piece.item;
            const std::string key = item.asString();
            const bool can = !piece.missing && !piece.worn, ticked = can && inside.chosen.count(item) > 0;
            const F32 warm = heat("piece" + key, can && over(visible));
            framed(row, 14.f, ticked ? c.accent % .85f : c.text % (.09f + .11f * warm),
                AurexaProfileDraw::mix(c.surface, ticked ? c.accent : c.text, ticked ? .13f : c.light ? .02f : .04f));
            if (can) mHits.push_back({visible, [item]
            {
                if (!inside.chosen.erase(item)) inside.chosen.insert(item);
            }});
            const S32 cy = row.getCenterY();
            S32 x = row.mLeft + 14;
            if (can)
            {
                const LLRect tick(x, cy + 10, x + 20, cy - 10);
                AurexaProfileDraw::ellipse(tick, ticked ? c.accent : c.text % (.2f + .2f * warm));
                if (ticked) AeloRPDraw::icon("path:6,12.5 10,16.5 18,8", square(tick, 14), c.on, 2.4f);
                else AurexaProfileDraw::ellipse(LLRect(x + 2, cy + 8, x + 18, cy - 8), c.surface);
            }
            x += 32;
            Row look;
            look.picture = piece.picture;
            look.type = piece.type;
            swatch(look, LLRect(x, cy + 20, x + 40, cy - 20), 10.f);
            x += 52;
            S32 edge = row.mRight - 10;
            if (!piece.missing)
            {
                const bool worn = piece.worn, gesture = piece.gesture;
                const std::string action = worn ? (gesture ? "Turn off" : "Take off") : gesture ? "Turn on" : piece.group == 0 ? "Wear" : "Add";
                const S32 bw = AeloRPDraw::textWidth(action, true) + 30;
                button(LLRect(edge - bw, cy + 16, edge, cy - 16), action, false, [this, item, worn, gesture]
                {
                    if (gesture)
                    {
                        if (worn) LLGestureMgr::instance().deactivateGesture(item);
                        else LLGestureMgr::instance().activateGesture(item);
                    }
                    else if (worn) takeOff(item);
                    else LLAppearanceMgr::instance().wearItemOnAvatar(item, true, false);
                    inside.chosen.erase(item);
                    mNextRebuild = 0.;
                }, true, nullptr, "piece do" + key);
                edge -= bw + 10;
                if (worn)
                {
                    const std::string on = gesture ? "On" : "Wearing";
                    const S32 tw = AeloRPDraw::textWidth(on, true) + 18;
                    const LLRect tag(edge - tw, cy + 12, edge, cy - 12);
                    AeloRPDraw::rounded(tag, 12.f, c.accent % .2f, c.accent % .2f);
                    AeloRPDraw::text(on, tag.getCenterX(), tag.getCenterY(), c.accent, true, tw, 1);
                    edge -= tw + 10;
                }
            }
            const S32 width = edge - x - 6;
            AeloRPDraw::text(piece.name, x, cy + 9, piece.missing ? c.muted : c.text, true, width);
            AeloRPDraw::text(piece.kind, x, cy - 10, c.muted, false, width);
            if (over(visible) && mMouseX <= edge && AeloRPDraw::textWidth(piece.name, true) > width)
            {
                mTip = piece.name;
                mTipBox = visible;
            }
        }
        return;
    }
    S32 x = area.mLeft;
    for (const auto& [id, label] : std::array<std::pair<const char*, const char*>, 2>{{{"all", "All"}, {"favorites", "Favorites"}}})
    {
        const S32 w = AeloRPDraw::textWidth(label, true) + 30;
        const LLRect chip(x, area.mTop, x + w, area.mTop - 30);
        const bool on = mFilter == id;
        const F32 warm = heat(std::string("chip") + id, over(chip));
        if (on) framed(chip, 15.f, c.accent, AurexaProfileDraw::mix(c.surface, c.accent, .24f));
        else framed(chip, 15.f, c.text % (.13f + .14f * warm), c.surface);
        AeloRPDraw::text(label, chip.getCenterX(), chip.getCenterY(), on ? c.text : c.muted, true, w, 1);
        const std::string chosen = id;
        mHits.push_back({chip, [this, chosen] { mFilter = chosen; mScroll = 0; }});
        x += w + 8;
    }
    AeloRPDraw::text("Click a look to see what's inside. Point at it to wear it, add it on or take its picture", area.mRight,
        area.mTop - 15, c.muted, false, area.mRight - x - 12, 2);

    const std::string query = lowered(mSearch->getText());
    std::vector<const Outfit*> shown;
    for (const auto& outfit : mOutfits)
    {
        if (mFilter == "favorites" && !outfit.favorite) continue;
        if (!query.empty() && lowered(outfit.name).find(query) == std::string::npos) continue;
        shown.push_back(&outfit);
    }
    // The first card makes a new one.
    const bool adds = query.empty() && mFilter == "all";
    const LLRect grid(area.mLeft, area.mTop - 44, area.mRight, area.mBottom);
    const S32 columns = llmax(1, (grid.getWidth() + gap) / (cardWidth + gap));
    const S32 w = (grid.getWidth() - gap * (columns - 1)) / columns;
    const S32 cards = S32(shown.size()) + (adds ? 1 : 0);
    const S32 rows = (cards + columns - 1) / columns;
    const S32 offset = scrolled(rows * (cardHeight + gap), grid);
    if (cards == 0)
    {
        AeloRPDraw::text(mFilter == "favorites" && query.empty() ? "Tap the heart on a look to keep it here." : "Nothing matches.",
            grid.getCenterX(), grid.mTop - 80, c.muted, false, grid.getWidth() - 40, 1, false);
        return;
    }
    mClip = grid;
    LLLocalClipRect clip(grid);
    const F32 arrive = AeloMotion::clamp01(mArrive.value);
    for (S32 i = 0; i < cards; ++i)
    {
        const S32 l = grid.mLeft + (i % columns) * (w + gap), top = grid.mTop - (i / columns) * (cardHeight + gap) + offset - ll_round((1.f - arrive) * 14.f);
        const LLRect card(l, top, l + w, top - cardHeight);
        if (card.mBottom > grid.mTop || card.mTop < grid.mBottom) continue;
        LLRect visible = card;
        visible.intersectWith(grid);
        if (adds && i == 0)
        {
            const F32 warm = heat("new outfit", over(visible));
            framed(card, 18.f, c.accent % (.3f + .5f * warm), AurexaProfileDraw::mix(c.surface, c.accent, .06f + .07f * warm));
            const LLRect mark(card.getCenterX() - 27, card.getCenterY() + 51, card.getCenterX() + 27, card.getCenterY() - 3);
            AurexaProfileDraw::ellipse(mark, c.accent);
            AeloRPDraw::icon("path:12,5 12,19|5,12 19,12", square(mark, 24), c.on, 2.f);
            AeloRPDraw::text("Save this look", card.getCenterX(), card.getCenterY() - 28, c.text, true, w - 20, 1, false);
            AeloRPDraw::text("Keep what you're wearing", card.getCenterX(), card.getCenterY() - 48, c.muted, false, w - 20, 1);
            mHits.push_back({visible, [this] { saveAs(); }});
            continue;
        }
        const Outfit& outfit = *shown[size_t(i - (adds ? 1 : 0))];
        const std::string id_ = outfit.id.asString();
        const F32 warm = heat("card" + id_, over(visible));
        if (outfit.worn || warm > .02f)
        {
            LLRect ring = card;
            ring.stretch(2);
            const LLColor4 tone = outfit.worn ? c.accent : c.text % (.28f * warm);
            AeloRPDraw::rounded(ring, 20.f, tone, tone);
        }
        AeloRPDraw::rounded(card, 18.f, AurexaProfileDraw::mix(c.surface, c.accent, .2f), AurexaProfileDraw::mix(c.surface, c.text, .05f));
        // Its picture fills the card: one you took in Aelo, else the outfit's
        // thumbnail, else a figure. It comes a little closer under the pointer.
        const auto closer = [warm](LLRectf uv)
        {
            const F32 k = .03f * warm, dx = (uv.mRight - uv.mLeft) * k, dy = (uv.mTop - uv.mBottom) * k;
            return LLRectf(uv.mLeft + dx, uv.mTop - dy, uv.mRight - dx, uv.mBottom + dy);
        };
        Picture* local = nullptr;
        bool filled = true;
        if (picture(pictureFile(outfit.id), id_, local) && local && local->texture)
            AeloRPDraw::rounded(card, 18.f, LLColor4::white, LLColor4::white, local->texture.get(),
                closer(headFirst(local->width, local->height, card)));
        else
        {
            filled = false;
            if (outfit.thumbnail.notNull())
            {
                LLViewerFetchedTexture* texture = LLViewerTextureManager::getFetchedTexture(outfit.thumbnail, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
                if (texture) texture->addTextureStats(F32(card.getWidth() * card.getHeight()));
                if (texture && texture->getFullWidth() > 0)
                {
                    filled = true;
                    AeloRPDraw::rounded(card, 18.f, LLColor4::white, LLColor4::white, texture,
                        closer(headFirst(texture->getFullWidth(), texture->getFullHeight(), card)));
                }
            }
            if (!filled)
                AeloBody::badge(LLRect(card.mLeft + 20, card.mTop - 22, card.mRight - 20, card.mBottom + 74), 0,
                    AurexaProfileDraw::mix(c.surface, c.accent, .42f), c.accent);
        }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        // The name sits on a shade over the foot of the picture.
        const S32 rise = ll_round(48.f * warm);
        footShade(card, 118 + rise);
        AeloRPDraw::text(outfit.name, card.mLeft + 14, card.mBottom + 37 + rise, LLColor4::white, true, w - 28, 0, false);
        AeloRPDraw::text(llformat("%d items", outfit.items), card.mLeft + 14, card.mBottom + 18 + rise, LLColor4::white % .72f, false, w - 28);
        if (outfit.worn)
        {
            const S32 tw = AeloRPDraw::textWidth("Wearing", true) + 20;
            const LLRect tag(card.mLeft + 10, card.mTop - 10, card.mLeft + 10 + tw, card.mTop - 34);
            AeloRPDraw::rounded(tag, 12.f, c.accent, c.accent);
            AeloRPDraw::text("Wearing", tag.getCenterX(), tag.getCenterY(), c.on, true, tw, 1);
        }
        const LLUUID id = outfit.id;
        const bool fav = outfit.favorite;
        // A click anywhere on the picture looks inside; the buttons below sit on top of it.
        const auto lookInside = [this, id]
        {
            inside.outfit = id;
            // What you typed found the look; inside, the box searches its pieces.
            inside.cardsScroll = mSearch->getText().empty() ? mScroll : 0;
            mSearch->clear();
            inside.chosen.clear();
            mScroll = 0;
            mScrollShown.snap(0.f);
        };
        mHits.push_back({visible, lookInside});
        if (warm > .05f)
        {
            LLRect eye(card.mRight - 84, card.mTop - 8, card.mRight - 50, card.mTop - 42);
            AurexaProfileDraw::ellipse(eye, LLColor4(0.f, 0.f, 0.f, .42f * warm));
            AeloRPDraw::icon(insideIcon, square(eye, 20), LLColor4::white % warm, 1.8f);
            eye.intersectWith(grid);
            if (over(eye)) { mTip = "See what's inside"; mTipBox = eye; }
        }
        LLRect heart(card.mRight - 44, card.mTop - 8, card.mRight - 10, card.mTop - 42);
        if (fav || warm > .05f)
        {
            const F32 a = fav ? 1.f : warm;
            AurexaProfileDraw::ellipse(heart, LLColor4(0.f, 0.f, 0.f, .42f * a));
            const LLColor4 ink = (fav ? pink : LLColor4::white) % a;
            AeloRPDraw::icon(heartIcon, square(heart, 18), ink, fav ? 2.6f : 1.9f);
            if (fav) AeloRPDraw::icon(heartIcon, square(heart, 10), ink, 7.f); // filled in
        }
        heart.intersectWith(grid);
        mHits.push_back({heart, [this, id, fav] { setFavorite(id, !fav); mNextRebuild = 0.; }});
        if (warm > .5f && over(visible))
        {
            const S32 bw = (w - 20 - 40 - 12) / 2, by = card.mBottom + 10;
            button(LLRect(card.mLeft + 10, by + 36, card.mLeft + 10 + bw, by), "Wear", true, [id]
            {
                if (auto* folder = gInventory.getCategory(id)) LLAppearanceMgr::instance().wearInventoryCategory(folder, false, false);
            }, true, nullptr, "wear" + id_);
            button(LLRect(card.mLeft + 16 + bw, by + 36, card.mLeft + 16 + 2 * bw, by), "Add on", false, [id]
            {
                if (auto* folder = gInventory.getCategory(id)) LLAppearanceMgr::instance().wearInventoryCategory(folder, false, true);
            }, true, nullptr, "add" + id_);
            const LLRect camera(card.mRight - 50, by + 36, card.mRight - 10, by);
            button(camera, "", false, [this, id] { takePicture(id); }, true,
                "path:4,8 7,8 9,5 15,5 17,8 20,8 20,19 4,19 4,8|12,10 14,11 15,13 14,15 12,16 10,15 9,13 10,11 12,10", "shot" + id_);
            if (over(camera)) { mTip = "New picture with a pose"; mTipBox = camera; }
        }
    }
}

// What a piece looks like: its own thumbnail or texture, else where it sits.
void LLFloaterAeloOutfits::swatch(const Row& row, const LLRect& box, F32 radius)
{
    const auto c = AeloRPDraw::colors();
    const LLUUID id = row.picture.notNull() ? row.picture : row.texture;
    AeloRPDraw::rounded(box, radius, AurexaProfileDraw::mix(c.surface, c.text, .16f), AurexaProfileDraw::mix(c.surface, c.text, .09f));
    if (id.notNull())
    {
        LLViewerFetchedTexture* texture = LLViewerTextureManager::getFetchedTexture(id, FTT_DEFAULT, true,
            row.picture.notNull() ? LLGLTexture::BOOST_UI : LLGLTexture::BOOST_NONE);
        if (texture) texture->addTextureStats(F32(box.getWidth() * box.getHeight() * 2));
        if (texture && texture->getFullWidth() > 0)
        {
            AeloRPDraw::rounded(box, radius, LLColor4::white, LLColor4::white, texture,
                AurexaProfileDraw::cover(texture->getFullWidth(), texture->getFullHeight(), box.getWidth(), box.getHeight()));
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            return;
        }
    }
    AeloRPDraw::icon(row.hud ? "path:3,5 21,5 21,16 3,16 3,5|9,20 15,20|12,16 12,20" : row.type == LLWearableType::WT_ALPHA ?
        "path:3,3 21,21|10,6 14,6 18,8 21,12 18.5,15|6,8 3,12 7,17 12,18.5 15,18" : row.type == LLWearableType::WT_PHYSICS ? "path:3,12 7,6 12,12 17,18 21,12" :
        row.type >= 0 ? "path:8,4 12,6 16,4 21,7 18.5,11 16,9.8 16,20 8,20 8,9.8 5.5,11 3,7 8,4" :
        "path:12,3 20,7.5 20,16.5 12,21 4,16.5 4,7.5 12,3|4,7.5 12,12 20,7.5|12,12 12,21", square(box, box.getHeight() * 5 / 9), c.accent, 1.7f);
}

const LLFloaterAeloOutfits::Row* LLFloaterAeloOutfits::selected() const
{
    if (mSelected.isNull()) return nullptr;
    const auto& rows = mTab == Tab::Layers ? mClothing : mAttachments;
    for (const auto& row : rows) if (row.item == mSelected) return &row;
    return nullptr;
}

// Layers and Attached: groups of rows. Layers can be dragged, or stepped with
// the arrows, among layers of their own kind.
void LLFloaterAeloOutfits::drawWorn(const LLRect& full)
{
    const auto c = AeloRPDraw::colors();
    const bool layers = mTab == Tab::Layers;
    const auto& rows = layers ? mClothing : mAttachments;
    const std::string query = lowered(mSearch->getText());
    struct Group { std::string title, line; std::vector<const Row*> rows; S32 type = -1, top = 0, height = 0; };
    std::vector<Group> groups;
    LLUUID firstMatch;
    const auto add = [&](const std::string& title, const std::string& line, S32 type, const auto& belongs)
    {
        Group group{title, line, {}, type};
        const bool all = query.empty() || lowered(title).find(query) != std::string::npos;
        bool match = false;
        for (const auto& row : rows)
            if (belongs(row))
            {
                const bool hit = all || lowered(row.name).find(query) != std::string::npos ||
                    lowered(row.where).find(query) != std::string::npos || (row.bakes && query == "bom");
                if (hit && firstMatch.isNull()) firstMatch = row.item;
                // Keep neighbours in a matching stack so a drag never skips hidden layers.
                if (hit || row.layered) group.rows.push_back(&row);
                match = match || hit;
            }
        if (!group.rows.empty() && match) groups.push_back(std::move(group));
    };
    if (layers) for (const auto& kind : kinds) add(kind.title, kind.line, S32(kind.type), [&](const Row& row) { return row.type == S32(kind.type); });
    else for (S32 i = 0; i < S32(regions.size()); ++i) add(regions[size_t(i)].title, regions[size_t(i)].line, -1, [i](const Row& row) { return row.region == i; });
    mVisibleItems.clear();
    for (const auto& group : groups)
        for (const Row* row : group.rows) mVisibleItems.push_back(row->item);
    if (std::find(mVisibleItems.begin(), mVisibleItems.end(), mSelected) == mVisibleItems.end()) mSelected = firstMatch;

    // One line that says what this page is.
    LLRect area = full;
    {
        const LLRect note(full.mLeft, full.mTop, full.mRight, full.mTop - 32);
        const LLColor4 tone = c.accent;
        AeloRPDraw::rounded(note, 12.f, tone % .13f, tone % .13f);
        AurexaProfileDraw::ellipse(LLRect(note.mLeft + 12, note.getCenterY() + 4, note.mLeft + 20, note.getCenterY() - 4), tone);
        AeloRPDraw::text(!layers ? "Use Move to position an attachment." :
            query.empty() ? "Top goes over bottom. Drag within a group or use Alt + Up / Down." :
                            "Matching layers are shown with their neighbours.",
            note.mLeft + 30, note.getCenterY(), c.text, false, note.getWidth() - 42);
        if (layers && over(note))
        {
            mTip = mBakes ? "A mesh attachment is using Bakes on Mesh (BOM)." :
                "If a layer is hidden, check Bakes on Mesh (BOM) on your mesh body.";
            mTipBox = note;
        }
        area.mTop -= 42;
    }
    mLayerArea = area;
    const S32 spine = layers ? 30 : 0;
    S32 content = 0;
    const bool skin = layers && query.empty();
    const auto skinRow = [&]() -> const Row* { for (const auto& row : mBody) if (row.type == LLWearableType::WT_SKIN) return &row; return nullptr; }();
    S32 skinTop = -1, outside = 0;
    for (auto& group : groups)
    {
        // Your skin is the floor of the stack; masks and physics are not part of it.
        if (skin && skinTop < 0 && !painted(group.type)) { skinTop = content; content += 44 + gap + 26; }
        group.top = content;
        if (mRevealSelection)
            for (S32 i = 0; i < S32(group.rows.size()); ++i)
                if (group.rows[size_t(i)]->item == mSelected)
                {
                    const S32 start = group.top + groupHead + i * rowH;
                    const S32 end = start + rowH + (mCanUndo ? 56 : 0);
                    mScroll = llclamp(mScroll, end - area.getHeight(), i == 0 ? group.top : start);
                }
        group.height = groupHead + S32(group.rows.size()) * rowH + groupFoot;
        content += group.height + 12;
        if (painted(group.type)) ++outside;
    }
    mRevealSelection = false;
    if (skin && skinTop < 0) { skinTop = content; content += 44 + gap; }
    if (mCanUndo) content += 56;
    // The page follows a row dragged to its edge.
    if (mDragging && area.pointInRect(mDragX, mDragY))
    {
        const S32 high = mDragGroup.mTop > area.mTop ? mDragY - (area.mTop - 46) : 0;
        const S32 low = mDragGroup.mBottom < area.mBottom ? area.mBottom + 46 - mDragY : 0;
        mEdge += F32(high > 0 ? -high : low > 0 ? low : 0) * AeloMotion::frameSeconds() * 14.f;
        const S32 whole = S32(mEdge);
        mEdge -= F32(whole);
        mScroll += whole;
    }
    const S32 offset = scrolled(content, area) - ll_round((1.f - AeloMotion::clamp01(mArrive.value)) * 14.f);
    if (groups.empty() && !skin)
    {
        AeloRPDraw::text(query.empty() ? "Nothing attached." : "Nothing matches.", area.getCenterX(), area.mTop - 80, c.muted, false, area.getWidth() - 40, 1, false);
        return;
    }
    mClip = area;
    LLLocalClipRect clip(area);
    const S32 top = area.mTop + offset;
    if (layers && skinTop >= 0)
    {
        // The stack's own line, from the outside down to your skin.
        const S32 x = area.mLeft + 9, from = top - 24, to = top - skinTop - 22;
        const LLColor4 flesh(.93f, .72f, .6f, 1.f);
        if (from > to) AeloRPDraw::rounded(LLRect(x - 2, from, x + 2, to), 2.f, c.accent, flesh);
        for (const auto& group : groups)
            if (painted(group.type))
            {
                const S32 y = top - group.top - 24;
                const LLColor4 tone = AurexaProfileDraw::mix(c.accent, flesh, llclamp(F32(group.top) / F32(llmax(1, skinTop)), 0.f, 1.f));
                AurexaProfileDraw::ellipse(LLRect(x - 6, y + 6, x + 6, y - 6), tone);
                AurexaProfileDraw::ellipse(LLRect(x - 3, y + 3, x + 3, y - 3), c.surface);
            }
        const LLRect floor(area.mLeft + spine, top - skinTop, area.mRight, top - skinTop - 44);
        AurexaProfileDraw::ellipse(LLRect(x - 7, to + 7, x + 7, to - 7), flesh);
        framed(floor, 14.f, flesh % .45f, AurexaProfileDraw::mix(c.surface, flesh, c.light ? .2f : .13f));
        AeloRPDraw::text("Your skin", floor.mLeft + 16, floor.getCenterY(), c.text, true, 90);
        AeloRPDraw::text(skinRow ? skinRow->name : std::string("No skin worn"), floor.mLeft + 92, floor.getCenterY(), c.muted, false, floor.getWidth() - 246);
        AeloRPDraw::text(outside ? "Always at the bottom" : "No layers on it yet", floor.mRight - 16, floor.getCenterY(), c.muted, false, 130, 2);
        if (outside < S32(groups.size())) AeloRPDraw::text("Also worn", area.mLeft + spine + 4, top - skinTop - 44 - gap - 10, c.muted, true, 200);
    }

    const Row* chosen = selected();
    const Row* lifted = nullptr;
    LLRect liftedBox;
    const auto paint = [&](const Row& row, const LLRect& line, bool held, S32 shownLayer)
    {
        LLRect visible = line;
        visible.intersectWith(area);
        const bool hot = over(visible), picked = chosen && chosen->item == row.item;
        const F32 warm = heat("row" + row.item.asString(), hot || held);
        if (held)
        {
            shadow(line, 13.f, 1.f);
            framed(line, 13.f, c.accent, AurexaProfileDraw::mix(c.surface, c.accent, .22f));
        }
        else if (picked) framed(line, 13.f, c.accent % .55f, AurexaProfileDraw::mix(c.raised, c.accent, .13f));
        else if (warm > .01f) AeloRPDraw::rounded(line, 13.f, c.text % (.06f * warm), c.text % (.06f * warm));
        const S32 cy = line.getCenterY();
        S32 x = line.mLeft + 10;
        if (layers)
        {
            const LLColor4 dots = row.layered ? AurexaProfileDraw::mix(c.muted, c.text, held ? 1.f : warm) : c.text % .14f;
            for (S32 dy = -7; dy <= 7; dy += 7)
                for (S32 dx = 0; dx <= 7; dx += 7)
                    AurexaProfileDraw::ellipse(LLRect(x + dx, cy + dy + 2, x + 4 + dx, cy + dy - 2), dots);
            x += 22;
        }
        swatch(row, LLRect(x, cy + 21, x + 42, cy - 21), 11.f);
        x += 52;
        if (!row.hud)
        {
            AeloBody::badge(LLRect(x, cy + 22, x + 19, cy - 22), row.zones, c.text % .24f, row.type == LLWearableType::WT_ALPHA ? c.warn : c.accent);
            x += 29;
        }
        S32 right = line.mRight - 8;
        const LLUUID item = row.item;
        if (held)
        {
            AeloRPDraw::text(row.name, x, cy + 9, c.text, true, right - x - 6);
            const S32 target = dropLayer(mDragX, mDragY);
            const std::string hint = target < 0 ? "Release to cancel" :
                llformat("Drop at %d of %d", row.count - target, row.count);
            AeloRPDraw::text(hint, x, cy - 10, c.muted, false, right - x - 6);
            return;
        }
        const auto tool = [&](const char* icon, const std::string& hint, std::function<void()> click, bool enabled = true)
        {
            iconButton(LLRect(right - 32, cy + 17, right, cy - 17), icon, hint, std::move(click), enabled);
            right -= 33;
        };
        tool("close", "Take off", [this, item] { takeOff(item); });
        if (row.type >= 0) tool(pencilIcon, "Edit", [item] { LLAgentWearables::editWearable(item); });
        else tool("path:12,3 12,21|3,12 21,12|9,6 12,3 15,6|9,18 12,21 15,18|6,9 3,12 6,15|18,9 21,12 18,15", row.hud ? "Move it on your screen" : "Move it on your body",
            [item] { handle_attachment_edit(item); });
        // Straight to where the item is kept in your inventory.
        tool(folderIcon, "Show in inventory", [item] { show_item_original(item); });
        if (row.layered)
        {
            right -= 4;
            const S32 type = row.type, layer = row.layer, most = row.count - 1;
            tool(downIcon, layer > 0 ? "Wear it under the next one" : "Already the lowest", [this, item, type, layer] { moveLayer(item, type, layer, layer - 1, true); }, layer > 0);
            tool(upIcon, layer < most ? "Wear it over the one above" : "Already on top", [this, item, type, layer] { moveLayer(item, type, layer, layer + 1, true); }, layer < most);
        }
        const S32 width = right - x - 6;
        AeloRPDraw::text(row.name, x, cy + 9, c.text, true, width);
        std::string detail = row.where;
        if (row.layered) detail = (shownLayer + 1 == row.count ? std::string("Top") : shownLayer == 0 ? std::string("Bottom") : llformat("%d of %d", row.count - shownLayer, row.count)) + " \xC2\xB7 " + detail;
        else if (row.bakes) detail += " \xC2\xB7 shows your layers";
        AeloRPDraw::text(detail, x, cy - 10, c.muted, false, width);
        if (hot && mMouseX <= right && (AeloRPDraw::textWidth(row.name, true) > width || AeloRPDraw::textWidth(detail, false) > width))
        {
            mTip = row.name + " \xC2\xB7 " + detail;
            mTipBox = visible;
        }
    };
    for (const auto& group : groups)
    {
        const LLRect card(area.mLeft + spine, top - group.top, area.mRight, top - group.top - group.height);
        const bool target = mDragging && group.type == mDragType;
        if (card.mBottom <= area.mTop && card.mTop >= area.mBottom)
        {
            framed(card, 16.f, target ? c.accent % .7f : c.text % .1f, AurexaProfileDraw::mix(c.surface, c.text, c.light ? .02f : .035f));
            const S32 ty = card.mTop - 25;
            AeloRPDraw::text(group.title, card.mLeft + 16, ty, c.text, true, 220, 0, false);
            const S32 tw = AeloRPDraw::textWidth(group.title, true, false);
            const bool several = group.type >= 0 && group.rows.size() > 1;
            const std::string side = !layers ? std::to_string(group.rows.size()) : several ? llformat("%d layers", S32(group.rows.size())) : std::string("1 layer");
            const S32 sw = AeloRPDraw::textWidth(side, true);
            AeloRPDraw::text(side, card.mRight - 16, ty, several ? c.accent : c.muted, true, sw + 8, 2);
            AeloRPDraw::text(group.line, card.mLeft + 28 + tw, ty, c.muted, false, card.getWidth() - 60 - tw - sw);
        }
        // While one is held, the others make room where it would land.
        const S32 count = S32(group.rows.size());
        const LLRect slots(card.mLeft + 6, card.mTop - groupHead, card.mRight - 6, card.mBottom + groupFoot);
        std::vector<const Row*> order = group.rows;
        if (target)
        {
            mDragGroup = slots;
            const S32 layer = dropLayer(mDragX, mDragY);
            const auto found = std::find_if(order.begin(), order.end(), [this](const Row* row) { return row->item == mDragItem; });
            if (layer >= 0 && found != order.end())
            {
                const Row* held = *found;
                order.erase(found);
                order.insert(order.begin() + llclamp(count - 1 - layer, 0, count - 1), held);
            }
        }
        for (S32 i = 0; i < count; ++i)
        {
            const Row& row = *order[size_t(i)];
            const bool held = target && row.item == mDragItem;
            const F32 slot = F32(group.top + groupHead + i * rowH);
            auto found = mPlace.find(row.item);
            if (found == mPlace.end()) { found = mPlace.emplace(row.item, AeloMotion::Spring()).first; found->second.snap(slot); }
            auto& place = found->second;
            if (held) place.snap(F32(top - mDragY - mDragGrab));
            else AeloMotion::step(place, slot);
            const S32 y = top - ll_round(place.value);
            const LLRect line(card.mLeft + 6, y - 2, card.mRight - 6, y - rowH + 2);
            if (held)
            {
                // The gap it would drop into.
                const S32 hole = top - S32(slot);
                framed(LLRect(card.mLeft + 10, hole - 5, card.mRight - 10, hole - rowH + 5), 11.f, c.accent % .5f, AurexaProfileDraw::mix(c.surface, c.accent, .08f));
                lifted = &row;
                liftedBox = line;
                continue;
            }
            if (line.mBottom > area.mTop || line.mTop < area.mBottom) continue;
            LLRect visible = line;
            visible.intersectWith(area);
            const LLUUID item = row.item;
            const S32 type = row.type, layer = row.layer;
            const bool draggable = row.layered && row.count == count;
            mHits.push_back({visible, [this, item, type, layer, draggable, slots, y]
            {
                mSelected = item;
                if (!draggable || item.isNull()) return;
                mDragItem = item;
                mDragType = type;
                mDragLayer = layer;
                mDragGroup = slots;
                mDragX = mMouseX;
                mDragStartY = mDragY = mMouseY;
                mDragGrab = y - mMouseY;
                mDragging = false;
                gFocusMgr.setMouseCapture(this);
            }});
            paint(row, line, false, count - 1 - i);
        }
    }
    if (lifted)
    {
        paint(*lifted, liftedBox, true, lifted->layer);
        // Dragged away from its kind: say why it can't go there.
        if (dropLayer(mDragX, mDragY) < 0)
            if (const Kind* kind = kindOf(mDragType))
            {
                mTip = std::string("Drop within ") + kind->title + " or release to cancel";
                mTipBox = liftedBox;
            }
    }
}

// What the chosen piece is, where it sits, and what you can do with it.
void LLFloaterAeloOutfits::drawDetails(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    mClip = LLRect();
    framed(area, 18.f, c.text % .1f, AurexaProfileDraw::mix(c.surface, c.text, c.light ? .02f : .035f));
    const Row* row = selected();
    const S32 L = area.mLeft + 16, R = area.mRight - 16;
    if (!row)
    {
        AeloBody::badge(LLRect(L, area.mTop - 30, R, area.mTop - 230), 0, c.text % .16f, c.accent);
        if (!mSearch->getText().empty())
        {
            AeloRPDraw::text("No matches", area.getCenterX(), area.mTop - 256, c.text, true, R - L, 1);
            return;
        }
        AeloRPDraw::text(mTab == Tab::Layers ? "No layers worn" : "Nothing attached", area.getCenterX(), area.mTop - 256, c.text, true, R - L, 1);
        paragraph("Drop a piece of clothing here from your inventory to put it on.", L, area.mTop - 282, R - L, c.muted);
        return;
    }
    const Kind* kind = kindOf(row->type);
    // The figure glides from one piece's parts to the next.
    const S32 tall = llclamp(area.getHeight() - 372, 120, 276);
    const LLRect stage(area.mLeft + 8, area.mTop - 8, area.mRight - 8, area.mTop - 8 - tall);
    AeloRPDraw::rounded(stage, 13.f, AurexaProfileDraw::mix(c.surface, c.accent, .17f), AurexaProfileDraw::mix(c.surface, c.accent, .06f));
    AeloBody::Figure figure;
    figure.base = AurexaProfileDraw::mix(c.surface, c.text, c.light ? .2f : .26f);
    figure.lit = row->type == LLWearableType::WT_ALPHA ? c.warn : c.accent;
    for (size_t i = 0; i < mZoneGlow.size(); ++i)
    {
        AeloMotion::step(mZoneGlow[i], (row->zones >> i) & 1u ? 1.f : 0.f, AeloMotion::gentle);
        figure.glow[i] = AeloMotion::clamp01(mZoneGlow[i].value);
    }
    if (row->hud)
    {
        const LLRect screen(stage.mLeft + 20, stage.getCenterY() + 38, stage.mLeft + 132, stage.getCenterY() - 30);
        framed(screen, 9.f, c.text % .4f, AurexaProfileDraw::mix(c.surface, c.text, .1f));
        AeloRPDraw::rounded(LLRect(screen.mRight - 40, screen.mBottom + 28, screen.mRight - 8, screen.mBottom + 8), 4.f, c.accent, c.accent);
    }
    else figure.draw(LLRect(stage.mLeft + 10, stage.mTop - 12, stage.mLeft + 138, stage.mBottom + 12));
    const S32 size = llmin(92, tall - 30);
    const LLRect look(stage.mRight - 14 - size, stage.getCenterY() + size / 2 + 8, stage.mRight - 14, stage.getCenterY() - size / 2 + 8);
    swatch(*row, look, 14.f);
    AeloRPDraw::text(row->picture.notNull() ? "Picture" : row->texture.notNull() ? "Its texture" : "No picture", look.getCenterX(), look.mBottom - 13, c.muted, false, size, 1);

    S32 y = stage.mBottom - 20;
    AeloRPDraw::text(row->name, L, y, c.text, true, R - L, 0, false);
    y -= 22;
    const std::string what = kind ? std::string(kind->title) : row->hud ? std::string("HUD") : std::string("Attached piece");
    AeloRPDraw::text(what, L, y, c.accent, true, R - L);
    y -= 20;
    AeloRPDraw::text(row->where, L, y, c.text, false, R - L);
    y -= 24;
    y = paragraph(kind ? std::string(kind->about) : row->hud ? std::string("A control panel on your screen. Other people don't see it.") :
        row->bakes ? std::string("Mesh you're wearing. It shows the layers and skin painted on your body.") : std::string("Mesh you're wearing. It follows this part of your body as you move."),
        L, y, R - L, c.muted, 4);
    if (row->layered)
    {
        // Its neighbours, in words.
        const S32 target = mDragging && mDragItem == row->item ? dropLayer(mDragX, mDragY) : -1;
        const S32 position = target < 0 ? row->layer : target;
        std::string above, below;
        for (const auto& other : mClothing)
            if (other.type == row->type && other.item != row->item)
            {
                S32 at = other.layer;
                if (at > row->layer && at <= position) --at;
                else if (at < row->layer && at >= position) ++at;
                if (at == position + 1) above = other.name;
                if (at == position - 1) below = other.name;
            }
        y -= 6;
        if (!above.empty()) { AeloRPDraw::text("Under  " + above, L, y, c.text, false, R - L); y -= 18; }
        if (!below.empty()) { AeloRPDraw::text("Over  " + below, L, y, c.text, false, R - L); y -= 18; }
    }

    const LLUUID item = row->item;
    S32 b = area.mBottom + 16;
    const S32 half = (R - L - 8) / 2;
    button(LLRect(L, b + 38, L + half, b), "In inventory", false, [item] { show_item_original(item); }, true, nullptr, "detail inventory");
    button(LLRect(R - half, b + 38, R, b), "Take off", false, [this, item] { takeOff(item); }, true, nullptr, "detail off");
    b += 46;
    if (row->type >= 0) button(LLRect(L, b + 40, R, b), row->type == LLWearableType::WT_PHYSICS ? "Edit movement" : "Edit color and texture", !row->layered,
        [item] { LLAgentWearables::editWearable(item); }, true, nullptr, "detail edit");
    else button(LLRect(L, b + 40, R, b), row->hud ? "Move on your screen" : "Move on your body", true, [item] { handle_attachment_edit(item); }, true, nullptr, "detail move");
    b += 48;
    if (row->layered && b + 40 < y)
    {
        const S32 type = row->type, layer = row->layer, most = row->count - 1;
        button(LLRect(L, b + 40, L + half, b), "Wear over", true, [this, item, type, layer] { moveLayer(item, type, layer, layer + 1, true); }, layer < most, upIcon, "detail up");
        button(LLRect(R - half, b + 40, R, b), "Wear under", true, [this, item, type, layer] { moveLayer(item, type, layer, layer - 1, true); }, layer > 0, downIcon, "detail down");
    }
}

void LLFloaterAeloOutfits::drawBody(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    struct Part { LLWearableType::EType type; const char* title; const char* text; U32 zones; };
    const std::array<Part, 6> parts{{
        {LLWearableType::WT_SHAPE, "Shape", "Your height, face and figure. Changes show on you as you go.", AeloBody::All},
        {LLWearableType::WT_SKIN, "Skin", "The base of your look. Every layer is painted over it.", AeloBody::All},
        {LLWearableType::WT_EYES, "Eyes", "Your eye color and depth.", AeloBody::Head},
        {LLWearableType::WT_HAIR, "Hair base", "The painted hair under your mesh hair.", AeloBody::Head},
        {LLWearableType::WT_ALPHA, "Alpha mask", "Hides parts of your body under shoes and clothing.", AeloBody::Legs | AeloBody::Feet},
        {LLWearableType::WT_PHYSICS, "Physics", "Movement for your chest, belly and bottom.", AeloBody::Chest | AeloBody::Torso | AeloBody::Hips}}};
    const std::string query = lowered(mSearch->getText());
    std::vector<Part> shown;
    for (auto part : parts)
    {
        bool match = query.empty() || lowered(part.title).find(query) != std::string::npos;
        if (part.type == LLWearableType::WT_ALPHA) part.zones = 0;
        const auto& worn = kindOf(part.type) ? mClothing : mBody;
        for (const auto& row : worn)
            if (row.type == part.type)
            {
                if (part.type == LLWearableType::WT_ALPHA) part.zones |= row.zones;
                if (lowered(row.name).find(query) != std::string::npos) match = true;
            }
        if (match) shown.push_back(part);
    }
    if (shown.empty())
    {
        AeloRPDraw::text("Nothing matches.", area.getCenterX(), area.mTop - 80, c.muted, false, area.getWidth() - 40, 1, false);
        return;
    }
    const S32 columns = area.getWidth() > 760 ? 3 : 2, rows = (S32(shown.size()) + columns - 1) / columns;
    const S32 w = (area.getWidth() - gap * (columns - 1)) / columns;
    const S32 h = llclamp((area.getHeight() - gap * (rows - 1)) / rows, 270, 330);
    const S32 offset = scrolled(rows * (h + gap) - gap, area) - ll_round((1.f - AeloMotion::clamp01(mArrive.value)) * 14.f);
    mClip = area;
    LLLocalClipRect clip(area);
    for (size_t i = 0; i < shown.size(); ++i)
    {
        const auto& part = shown[i];
        const S32 l = area.mLeft + (S32(i) % columns) * (w + gap), top = area.mTop - (S32(i) / columns) * (h + gap) + offset;
        const LLRect card(l, top, l + w, top - h);
        if (card.mBottom > area.mTop || card.mTop < area.mBottom) continue;
        LLRect visible = card;
        visible.intersectWith(area);
        const F32 warm = heat(std::string("part") + part.title, over(visible));
        framed(card, 18.f, AurexaProfileDraw::mix(c.surface, c.text, .12f + .16f * warm), AurexaProfileDraw::mix(c.surface, c.text, (c.light ? .02f : .035f) + .02f * warm));
        const S32 tall = h - 160;
        const LLRect stage(card.mLeft + 8, card.mTop - 8, card.mRight - 8, card.mTop - 8 - tall);
        AeloRPDraw::rounded(stage, 12.f, AurexaProfileDraw::mix(c.surface, c.accent, .12f + .08f * warm), AurexaProfileDraw::mix(c.surface, c.accent, .05f));
        const U32 count = gAgentWearables.getWearableCount(part.type);
        const auto* wearable = count ? gAgentWearables.getViewerWearable(part.type, 0) : nullptr;
        // Face parts get a close look at the head; the rest show the whole figure.
        LLRect box(stage.mLeft + 6, stage.mTop - 8, stage.mRight - 6, stage.mBottom + 8);
        {
            LLLocalClipRect inside(stage);
            if (part.zones == AeloBody::Head)
                box = LLRect(stage.mLeft - 400, stage.mTop + 4, stage.mRight + 400, stage.mTop + 4 - tall * 4);
            AeloBody::badge(box, wearable ? part.zones : 0u, AurexaProfileDraw::mix(c.surface, c.text, c.light ? .2f : .25f),
                part.type == LLWearableType::WT_ALPHA ? c.warn : c.accent);
        }
        S32 y = stage.mBottom - 20;
        AeloRPDraw::text(part.title, card.mLeft + 16, y, c.text, true, w - 32, 0, false);
        y -= 20;
        AeloRPDraw::text(wearable ? wearable->getName() + (count > 1 ? llformat(" + %u more", count - 1) : std::string()) : std::string("None worn"),
            card.mLeft + 16, y, wearable ? c.accent : c.muted, true, w - 32);
        y -= 21;
        paragraph(part.text, card.mLeft + 16, y, w - 32, c.muted, 2);
        const LLUUID item = wearable ? wearable->getItemID() : LLUUID::null;
        const auto type = part.type;
        const LLRect foot(card.mLeft + 14, card.mBottom + 50, card.mRight - 14, card.mBottom + 14);
        const bool mixer = part.type == LLWearableType::WT_SHAPE;
        LLRect edit = foot;
        if (mixer)
        {
            edit.mRight = foot.getCenterX() - 4;
            button(LLRect(foot.getCenterX() + 4, foot.mTop, foot.mRight, foot.mBottom), "Mix shapes", false, [] { LLFloaterReg::showInstance("aelo_shape_mixer"); });
        }
        button(edit, wearable ? "Edit" : "Add one", wearable == nullptr || mixer, [item, type]
        {
            if (item.notNull()) LLAgentWearables::editWearable(item);
            else LLAgentWearables::createWearable(type, true);
        }, true, nullptr, std::string("edit") + part.title);
    }
}

void LLFloaterAeloOutfits::takeOff(const LLUUID& item)
{
    LLAppearanceMgr::instance().removeItemFromAvatar(item);
    mNextRebuild = 0.;
}

// Moves a layer among layers of its kind; 0 is closest to the body.
void LLFloaterAeloOutfits::moveLayer(const LLUUID& item, S32 type, S32 from, S32 target, bool keep)
{
    if (target < 0 || target == from || from < 0 || !kindOf(type) || !painted(type)) return;
    const auto wearableType = LLWearableType::EType(type);
    const S32 count = S32(gAgentWearables.getWearableCount(wearableType));
    std::vector<LLUUID> order;
    order.reserve(size_t(count));
    for (S32 i = 0; i < count; ++i) order.push_back(gAgentWearables.getWearableItemID(wearableType, U32(i)));
    // The outfit can change while a row is held or before Undo is clicked.
    // Compare the whole stack. The appearance manager would clamp a stale index.
    bool current = from < count && target < count && item.notNull() && order[size_t(from)] == item;
    if (!keep) current = current && order == mUndo.order;
    std::string name, other;
    S32 seen = 0;
    for (const auto& row : mClothing)
    {
        if (row.type != type) continue;
        current = current && seen < count && row.layer == count - 1 - seen &&
            row.item.notNull() && row.item == order[size_t(row.layer)];
        ++seen;
        if (row.item == item) name = row.name;
        else if (row.layer == target) other = row.name;
    }
    mNextRebuild = 0.;
    if (!current || seen != count || LLAppearanceMgr::instance().isOutfitLocked())
    {
        say("The outfit changed. Check the layers and try again.");
        return;
    }
    // Layers are reordered through the outfit's link to the item, not the item itself.
    const auto links = LLAppearanceMgr::instance().findCOFItemLinks(item);
    LLViewerInventoryItem* link = links.size() == 1 ? links.front().get() : nullptr;
    const bool moved = link && link->getIsLinkType() && link->getWearableType() == wearableType &&
        LLAppearanceMgr::instance().reorderWearable(link, U32(target));
    if (moved)
    {
        order.erase(order.begin() + from);
        order.insert(order.begin() + target, item);
        mUndo = {item, type, target, from, std::move(order)};
        mSelected = item;
        mRevealSelection = true;
        say(llformat("%d of %d  ", count - target, count) + name + (target > from ? " over " : " under ") + other, keep);
    }
    else say("That layer couldn't be moved right now.");
}

void LLFloaterAeloOutfits::undoMove()
{
    mCanUndo = false;
    const Move last = mUndo;
    moveLayer(last.item, last.type, last.from, last.target, false);
}

S32 LLFloaterAeloOutfits::dropLayer(S32 x, S32 y) const
{
    if (!mLayerArea.pointInRect(x, y) || !mDragGroup.pointInRect(x, y)) return -1;
    // Follow the centre of the held row even when grabbed at its edge.
    const S32 center = y + mDragGrab - rowH / 2;
    return llclamp((center - mDragGroup.mBottom) / rowH, 0, mDragGroup.getHeight() / rowH - 1);
}

bool LLFloaterAeloOutfits::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized() || (mSearch && mSearch->getRect().pointInRect(x, y))) return LLAeloScrollFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    mMouseX = x;
    mMouseY = y;
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click; // the list is rebuilt by what it does
            if (!click) return true;
            setFocus(true);
            gFocusMgr.setKeyboardFocus(this); // let arrows navigate after editing the search
            click();
            return true;
        }
    // Dragging across the picture of you turns you round.
    if (mStage.pointInRect(x, y) && AeloAvatarPhoto::available())
    {
        mTurning = true;
        mTurnX = x;
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloOutfits::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (!hasMouseCapture() || (mDragItem.isNull() && !mTurning)) return LLAeloScrollFloater::handleMouseUp(x, y, mask);
    // Letting go of the pointer forgets the drag: read it first.
    const LLUUID item = mDragItem;
    const S32 target = mDragging ? dropLayer(x, y) : -1;
    const bool turned = mTurning;
    gFocusMgr.setMouseCapture(nullptr);
    mDragItem.setNull();
    mDragging = false;
    mTurning = false;
    if (turned) return true; // you were being turned round, no layer was moved
    if (target >= 0) moveLayer(item, mDragType, mDragLayer, target, true);
    mNextRebuild = 0.;
    return true;
}

void LLFloaterAeloOutfits::onMouseCaptureLost()
{
    // Another window took the pointer: the layer goes back where it was.
    mDragItem.setNull();
    mDragging = false;
    mTurning = false;
    LLAeloScrollFloater::onMouseCaptureLost();
}

bool LLFloaterAeloOutfits::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    if (hasMouseCapture() && mTurning)
    {
        // The side of you nearest the pointer follows it.
        mYaw += F32(mTurnX - x) * .5f;
        mTurnX = x;
        getWindow()->setCursor(UI_CURSOR_SIZEWE);
        return true;
    }
    if (hasMouseCapture() && mDragItem.notNull())
    {
        mDragX = x;
        mDragY = y;
        if (!mDragging && std::abs(y - mDragStartY) > 4) { mDragging = true; mEdge = 0.f; }
        getWindow()->setCursor(mDragging ? UI_CURSOR_ARROWDRAG : UI_CURSOR_HAND);
        return true;
    }
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y)) { getWindow()->setCursor(it->click ? UI_CURSOR_HAND : UI_CURSOR_ARROW); return true; }
    if (mStage.pointInRect(x, y) && AeloAvatarPhoto::available()) { getWindow()->setCursor(UI_CURSOR_SIZEWE); return true; }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloOutfits::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (x > left) { mScroll = llmax(0, mScroll + clicks * 64); return true; }
    return LLFloater::handleScrollWheel(x, y, clicks);
}

// Up and Down choose a piece; with Alt they move the layer instead.
bool LLFloaterAeloOutfits::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    if (mDragItem.notNull())
    {
        if (key == KEY_ESCAPE) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    if (key == KEY_ESCAPE && mask == MASK_NONE && mTab == Tab::Outfits && inside.outfit.notNull())
    {
        show(Tab::Outfits); // back to the cards
        return true;
    }
    if ((key == KEY_UP || key == KEY_DOWN) && (mTab == Tab::Layers || mTab == Tab::Attached) && !mSearch->hasFocus())
    {
        const Row* row = selected();
        if (!row) return true;
        const S32 step = key == KEY_UP ? -1 : 1;
        if (mask == MASK_ALT)
        {
            if (row->layered && row->layer - step >= 0 && row->layer - step < row->count)
                moveLayer(LLUUID(row->item), row->type, row->layer, row->layer - step, true);
            return true;
        }
        if (mask == MASK_NONE)
        {
            const auto it = std::find(mVisibleItems.begin(), mVisibleItems.end(), row->item);
            const S32 at = S32(it - mVisibleItems.begin()) + step;
            if (it != mVisibleItems.end() && at >= 0 && at < S32(mVisibleItems.size()))
            {
                mSelected = mVisibleItems[size_t(at)];
                mRevealSelection = true;
            }
            return true;
        }
    }
    return LLFloater::handleKeyHere(key, mask);
}

// Clothing, attachments and outfit folders dropped on the window go on you.
bool LLFloaterAeloOutfits::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type, void* cargo_data,
    EAcceptance* accept, std::string& tooltip_msg)
{
    const bool piece = cargo_type == DAD_CLOTHING || cargo_type == DAD_BODYPART || cargo_type == DAD_OBJECT;
    if (!cargo_data || (!piece && cargo_type != DAD_CATEGORY))
        return LLFloater::handleDragAndDrop(x, y, mask, drop, cargo_type, cargo_data, accept, tooltip_msg);
    const auto* thing = static_cast<LLInventoryObject*>(cargo_data);
    const LLUUID id = thing->getUUID();
    const bool mine = gInventory.isObjectDescendentOf(id, gInventory.getRootFolderID()) &&
        !gInventory.isObjectDescendentOf(id, gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH));
    *accept = mine ? ACCEPT_YES_MULTI : ACCEPT_NO;
    if (!mine) return true;
    tooltip_msg = "Wear " + thing->getName();
    if (drop)
    {
        if (cargo_type == DAD_CATEGORY)
        {
            if (auto* folder = gInventory.getCategory(id)) LLAppearanceMgr::instance().wearInventoryCategory(folder, false, true);
        }
        else LLAppearanceMgr::instance().wearItemOnAvatar(id, true, cargo_type == DAD_BODYPART);
        say("Putting on " + thing->getName() + "\xE2\x80\xA6");
        if (mTab != Tab::Body && piece) show(cargo_type == DAD_OBJECT ? Tab::Attached : cargo_type == DAD_CLOTHING ? Tab::Layers : mTab);
    }
    return true;
}
