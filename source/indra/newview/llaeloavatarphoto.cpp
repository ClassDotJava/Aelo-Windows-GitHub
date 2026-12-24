// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloavatarphoto.h"
#include "llaeloavatarlive.h"
#include "rprigpreview/llrprigavatarsnapshot.h"
#include "rprigpreview/llrprigbodycomposition.h"
#include "rprigpreview/llrprigrenderer.h"
#include "rprigpreview/llrprigsubject.h"
#include "llagent.h"
#include "llagentwearables.h"
#include "llappearancemgr.h"
#include "llcallbacklist.h"
#include "llfetchedgltfmaterial.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "llmutelist.h"
#include "llviewercontrol.h"
#include "llviewercamera.h"
#include "llviewerobjectlist.h"
#include "llviewerjointattachment.h"
#include "llviewertexture.h"
#include "llvoavatarself.h"
#include "workqueue.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

namespace AeloAvatarPhoto
{
namespace
{
using namespace RPRigPreview;
constexpr std::array<const char*, 4> partFields{{"part_head", "part_body", "part_hands", "part_feet"}};
constexpr float fieldOfView = 41.f; // the renderer's lens, degrees, vertical

// An avatar as the renderer draws it: the skeleton, the body (a mesh body,
// head, hands and feet in place of the system parts they cover) and
// everything else worn. Built again when the outfit changes.
// One worn item as it was last read. Kept between builds, so an outfit that
// arrives piece by piece, a part that loads late or a HUD that changes one
// item reads only what changed instead of everything you wear.
struct Piece
{
    std::size_t state = 0;                       // wornState() when it was read
    std::shared_ptr<const ImportedModel> model;
    int kind = -2;                               // bodyPartKind(), or -2 before it is worked out
    bool worn = false;                           // still worn in the build under way
};

struct Figure
{
    Rig standard, rig;
    Renderer renderer;
    std::size_t signature = 0;   // the outfit it was built for
    std::size_t building = 0;    // the outfit being built now, or 0
    U64 revision = 0;
    std::string echoIssue;
    bool built = false;
    int retries = 0;
    F64 retryAt = 0.;
    LLUUID session;
    std::unordered_map<LLUUID, Piece> pieces;
    std::size_t shape = 0;       // the body shape the pieces were read with
    std::size_t wanted = 0;      // a newer outfit seen while this one shows
    F64 wantedAt = 0., wantedSince = 0., usedAt = 0.;
    bool arriving = false;       // part of the outfit was still loading at the last build
    bool tidied = false;
};

// You, with the mesh body, head, hands and feet you chose in Rig Preview (or
// the ones it recognises).
struct Self : Figure
{
    U64 shots = 0;               // pictures taken; a live view frames itself again after one
    U64 beforeStudio = 0;
};
Self& self()
{
    static Self* value = []
    {
        auto* made = new Self;
        // Your system body wears your finished in-world skin, as theirs does.
        made->renderer.useBakedSkin = true;
        return made;
    }();
    return *value;
}

// An avatar the viewer has right now: yours, or someone near you. Null once gone.
LLVOAvatar* avatarFor(const LLUUID& id)
{
    if (id.isNull() || !gAgent.getRegion()) return nullptr;
    if (id == gAgentID) return isAgentAvatarValid() ? gAgentAvatarp.get() : nullptr;
    auto* avatar = dynamic_cast<LLVOAvatar*>(gObjectList.findObject(id));
    return avatar && !avatar->isDead() ? avatar : nullptr;
}

// How everything an avatar wears would be read right now: it changes when a
// part arrives, moves or is resized, or a HUD shows or hides a face.
//
// Scripts animate some attachments by showing and hiding faces or turning
// parts several times a second (blinking eyes, flapping wings, a spinning
// halo). Such an item is held as it was for half a minute at a time, so the
// figure is not rebuilt for ever.
struct Looks
{
    struct Item
    {
        std::size_t state = 0, held = 0;
        int changes = 0;
        F64 since = 0., heldUntil = 0.;
        bool worn = false;
    };
    std::unordered_map<LLUUID, Item> items;

    std::size_t read(LLVOAvatar& avatar, F64 now)
    {
        const Subject reading(&avatar);
        const bool mine = avatar.isSelf();
        for (auto& [id, item] : items) item.worn = false;
        std::size_t look = 1469598103934665603ull;
        for (const auto& [index, point] : avatar.mAttachmentPoints)
            if (point && !point->getIsHUDAttachment())
                for (const auto& object : point->mAttachedObjects)
                {
                    if (!object || object->isDead()) continue;
                    const LLUUID id = mine ? object->getAttachmentItemID() : object->getID();
                    auto& item = items[id];
                    item.worn = true;
                    if (now >= item.heldUntil)
                    {
                        const auto state = wornState(id);
                        if (item.state && state != item.state)
                        {
                            if (now - item.since > 5.) { item.since = now; item.changes = 0; }
                            if (++item.changes >= 6)
                            {
                                item.changes = 0;
                                item.heldUntil = now + 30.;
                            }
                        }
                        item.state = item.held = state;
                    }
                    look = (look ^ item.held) * 1099511628211ull;
                }
        std::erase_if(items, [](const auto& entry) { return !entry.second.worn; });
        return look;
    }
};

// Yours, read at most twice a second: it is asked for every frame.
std::size_t selfLook()
{
    static Looks* looks = new Looks;
    static std::size_t look = 0;
    static F64 readAt = -1.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now >= readAt || now + 1. < readAt)
    {
        readAt = now + .5;
        look = isAgentAvatarValid() ? looks->read(*gAgentAvatarp, now) : 0;
    }
    return look;
}

// What you are wearing: attachments, the outfit folder's version, the session
// and how each attachment looks now.
std::size_t outfitSignature()
{
    if (!isAgentAvatarValid()) return 0;
    std::vector<std::string> ids;
    for (const auto& [index, point] : gAgentAvatarp->mAttachmentPoints)
        if (point && !point->getIsHUDAttachment())
            for (const auto& object : point->mAttachedObjects)
                if (object) ids.push_back(object->getID().asString());
    std::sort(ids.begin(), ids.end());
    std::string key = gAgent.getSessionID().asString();
    for (const auto& id : ids) key += id;
    if (const auto* cof = gInventory.getCategory(LLAppearanceMgr::instance().getCOF())) key += "#" + std::to_string(cof->getVersion());
    key += "~" + std::to_string(selfLook());
    return std::hash<std::string>()(key) | 1u;
}

std::size_t triangleCount(const ImportedModel& model)
{
    std::size_t corners = 0;
    for (const auto& surface : model.surfaces) corners += surface.indices.size();
    for (const auto& surface : model.hidden) corners += surface.indices.size();
    return corners / 3;
}

// The body shape as the pieces depend on it: every joint's size and where
// the fitted-mesh volumes sit. Animations change neither.
std::size_t shapeOf(const Rig& rig)
{
    std::size_t shape = 1469598103934665603ull;
    const auto mix = [&](float value)
    {
        U32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        shape = (shape ^ bits) * 1099511628211ull;
    };
    for (const auto& joint : rig.joints())
        for (int axis = 0; axis < 3; ++axis)
        {
            mix(joint.scale[axis]);
            if (joint.volume) mix(joint.position[axis]);
        }
    return shape | 1u;
}

// The pieces are let go a little after the last picture or live view of the
// figure: they are only worth their memory while it is being drawn.
void tidy(Figure& figure)
{
    if (figure.tidied) return;
    figure.tidied = true;
    doOnIdleRepeating([&figure]
    {
        if (figure.building || LLFrameTimer::getElapsedSeconds() - figure.usedAt < 8.) return false;
        figure.pieces.clear();
        figure.tidied = false;
        return true;
    });
}

LLUUID previewOutfit()
{
    const auto outfit = LLAppearanceMgr::instance().getBaseOutfitUUID();
    return outfit.notNull() ? outfit : LLAppearanceMgr::instance().getCOF();
}

// Builds an avatar's body and outfit for the renderer with the choices Rig
// Preview makes: yours from what you picked there (or recognised the same
// way), someone else's recognised from what they wear. Every worn item is
// read once and kept; a later build reads only what changed.
void build(Figure& s, LLVOAvatar& avatar, std::size_t signature, bool refresh)
{
    if (s.session != gAgent.getSessionID())
    {
        // A new login: nothing from the last one carries over.
        s.renderer.clearWorn();
        s.renderer.release();
        s.rig = Rig();
        s.signature = s.building = s.wanted = 0;
        s.built = s.arriving = false;
        s.retries = 0;
        s.pieces.clear();
        ++s.revision;
        s.session = gAgent.getSessionID();
    }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    s.usedAt = now;
    if (signature == s.building) return;
    if (!refresh && signature == s.signature && (s.retries == 0 || now < s.retryAt))
    {
        s.wanted = 0;
        return;
    }
    // An outfit goes on item by item. While something already shows, wait for
    // a short lull (two seconds at most) and build once instead of per item.
    if (!refresh && s.built && signature != s.signature)
    {
        if (signature != s.wanted)
        {
            if (!s.wanted) s.wantedSince = now;
            s.wanted = signature;
            s.wantedAt = now;
        }
        if (now - s.wantedAt < .35 && now - s.wantedSince < 2.) return;
    }
    s.wanted = 0;
    if (s.standard.joints().empty() && !s.standard.loadStandard()) return;
    const bool mine = avatar.isSelf();
    // Their skeleton, worn things and skin are read below, not yours.
    const Subject reading(&avatar);
    if (!s.rig.captureSelf(s.standard, true)) s.rig = s.standard;
    if (signature != s.signature) s.retries = 0;
    if (const auto shape = shapeOf(s.rig); shape != s.shape)
    {
        s.shape = shape;
        s.pieces.clear();
    }

    // Your shaped body once it has loaded; someone else's shape is carried by their skeleton.
    auto system = mine ? standardBody(s.standard, true) : ImportedModel{};
    if (system.surfaces.empty()) system = standardBody(s.standard);
    if (system.surfaces.empty()) return; // the shape is still loading
    {
        // The system head, upper and lower body wear the finished in-world
        // skin: someone else's too, and yours while your own shape loads.
        using namespace LLAvatarAppearanceDefines;
        constexpr std::array<S32, 3> layers{TEX_HEAD_BODYPAINT, TEX_UPPER_BODYPAINT, TEX_LOWER_BODYPAINT};
        for (std::size_t i = 0; i < system.surfaces.size() && i < layers.size(); ++i)
            if (system.surfaces[i].skinLayer < 0) system.surfaces[i].skinLayer = layers[i];
    }

    // Everything worn, each item read once: its rigged mesh and, carried by
    // the joint they hang from, its unrigged parts.
    const auto worn = listSelfMeshes(true);
    for (auto& [id, piece] : s.pieces) piece.worn = false;
    bool changed = false, pending = false, coarse = false;
    unsigned bakes = 0;
    std::string echoIssue;
    for (const auto& entry : worn)
    {
        auto& piece = s.pieces[entry.item];
        if (piece.worn) continue; // listed twice
        piece.worn = true;
        const auto state = wornState(entry.item);
        if (refresh || !piece.model || piece.state != state || piece.model->pending || piece.model->coarse)
        {
            auto read = std::make_shared<const ImportedModel>(captureSelfMesh(s.rig, entry.item, true));
            // The same item read again: kept only if something more of it
            // arrived. A coarser reading (your camera moved away) never
            // replaces a finer one.
            const bool same = piece.model && !refresh && piece.state == state;
            const bool better = !same || read->pending != piece.model->pending || read->surfaces.size() != piece.model->surfaces.size() ||
                triangleCount(*read) > triangleCount(*piece.model);
            if (better)
            {
                piece.model = std::move(read);
                piece.kind = -2;
                changed = true;
            }
            piece.state = state;
        }
        bakes |= piece.model->bakes;
        pending = pending || piece.model->pending;
        coarse = coarse || piece.model->coarse;
        if (!piece.model->error.empty() && echoIssue.empty()) echoIssue = piece.model->error;
    }
    if (std::erase_if(s.pieces, [](const auto& entry) { return !entry.second.worn; }) > 0) changed = true;
    if (pending && echoIssue.empty()) echoIssue = "Your outfit is still loading.";
    tidy(s);
    // Something is still on its way: read it again shortly. Missing parts are
    // waited on for a couple of minutes, finer detail for a few tries.
    const bool incomplete = pending || coarse;
    s.arriving = pending;
    s.retries = incomplete && s.retries < (pending ? 40 : 10) ? s.retries + 1 : 0;
    s.retryAt = now + (s.retries <= 8 ? 1.5 : 4.);
    // Read again and nothing new: what shows is still right.
    if (!changed && !refresh && s.built && signature == s.signature) return;

    const LLSD remembered = mine && previewOutfit().notNull() ?
        gSavedPerAccountSettings.getLLSD("AeloRigPreviewBodyParts")[previewOutfit().asString()] : LLSD{};
    std::array<LLUUID, 4> chosen{};
    if (remembered.isMap())
        for (std::size_t slot = 0; slot < partFields.size(); ++slot) chosen[slot] = remembered[partFields[slot]].asUUID();
    else if (!worn.empty())
    {
        // Never chosen in Rig Preview: recognise the mesh body, head, hands and feet.
        const auto reference = coverage(standardBody(s.standard), s.standard);
        for (const auto& entry : worn)
        {
            auto& piece = s.pieces[entry.item];
            if (!piece.model || piece.model->surfaces.empty()) continue;
            if (piece.kind == -2) piece.kind = bodyPartKind(reference, coverage(*piece.model, s.rig));
            if (piece.kind >= 0 && chosen[std::size_t(piece.kind)].isNull()) chosen[std::size_t(piece.kind)] = entry.item;
        }
    }
    BodyPolicy::Mask standard{};
    constexpr std::array<const char*, 6> fields{"standard_head", "standard_torso", "standard_left_hand", "standard_right_hand", "standard_left_foot", "standard_right_foot"};
    for (std::size_t i = 0; i < fields.size(); ++i) standard[i] = remembered[fields[i]].asBoolean();
    if (remembered["standard_extremities"].asBoolean()) standard[2] = standard[3] = standard[4] = standard[5] = true;
    const bool standardFeet = remembered["standard_feet"].asBoolean();
    if (standardFeet) standard[4] = standard[5] = true;

    // The pieces in the order they are drawn, and which of them are the body.
    struct Part { std::shared_ptr<const ImportedModel> model; bool body = false; };
    std::vector<Part> parts;
    parts.reserve(worn.size());
    std::size_t surfaces = 0;
    for (const auto& entry : worn)
    {
        const auto& piece = s.pieces[entry.item];
        if (!piece.model || (piece.model->surfaces.empty() && piece.model->hidden.empty())) continue;
        if (std::any_of(parts.begin(), parts.end(), [&](const Part& part) { return part.model == piece.model; })) continue;
        if (surfaces + piece.model->surfaces.size() > 2048)
        {
            echoIssue = "This outfit has too many surfaces for an echo.";
            continue;
        }
        surfaces += piece.model->surfaces.size();
        parts.push_back({piece.model, std::find(chosen.begin(), chosen.end(), entry.item) != chosen.end()});
    }

    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    struct Result { ImportedModel body, worn; };
    const auto revision = ++s.revision;
    const auto session = gAgent.getSessionID();
    const auto rig = s.rig, baseline = s.standard;
    // Someone else is found again when it is ready, to read their skin.
    const LLUUID whose = mine ? LLUUID::null : avatar.getID();
    s.building = signature;
    if (!main->postTo(worker, [system = std::move(system), parts = std::move(parts), rig, baseline, standard, standardFeet, bakes]() mutable
        {
            Result result;
            // The copying is done here, off the main thread: the pieces stay
            // whole for the next build.
            ImportedModel custom;
            for (const auto& part : parts)
            {
                for (const auto& surface : part.model->surfaces)
                    (part.body && !surface.rigid ? custom : result.worn).surfaces.push_back(surface);
                if (part.body) custom.hidden.insert(custom.hidden.end(), part.model->hidden.begin(), part.model->hidden.end());
            }
            const auto replaced = BodyPolicy::declaredReplacements(coverage(system, baseline), coverage(custom, rig), standard);
            if (standardFeet)
            {
                const BodyPolicy::Mask feet{false, false, false, false, true, true};
                for (auto& surface : custom.surfaces) filterParts(surface, rig, 1, feet);
            }
            for (std::size_t i = 0; i < system.surfaces.size(); ++i)
                filterParts(system.surfaces[i], baseline, i == 0 ? 0 : 1, replaced);
            // The viewer's own rule in-world: a system head, upper or lower
            // body is hidden outright while anything worn shows that part's
            // baked skin (a Bakes on Mesh head or body). Without this the
            // system head showed through a mesh head it did not quite match.
            using namespace LLAvatarAppearanceDefines;
            constexpr std::array<unsigned, 3> shown{BAKED_HEAD, BAKED_UPPER, BAKED_LOWER};
            for (std::size_t i = 0; i < system.surfaces.size() && i < shown.size(); ++i)
                if (bakes & (1u << shown[i])) system.surfaces[i].indices.clear();
            std::erase_if(system.surfaces, [](const auto& surface) { return surface.indices.empty(); });
            std::erase_if(custom.surfaces, [](const auto& surface) { return surface.indices.empty(); });
            system.surfaces.insert(system.surfaces.end(), std::make_move_iterator(custom.surfaces.begin()), std::make_move_iterator(custom.surfaces.end()));
            result.body = std::move(system);
            return result;
        }, [figure = &s, whose, revision, session, signature, echoIssue](Result result)
        {
            auto& s = *figure;
            if (s.revision != revision || session != gAgent.getSessionID()) return;
            s.building = 0;
            s.signature = signature;
            s.echoIssue = echoIssue;
            auto* them = whose.notNull() ? avatarFor(whose) : nullptr;
            if (whose.notNull() && !them)
            {
                // Gone while it was built: tried again if they come back.
                s.built = false;
                s.retries = 1;
                s.retryAt = LLFrameTimer::getElapsedSeconds() + 2.;
                return;
            }
            const Subject reading(them); // null: you
            // A body with every system part hidden and no mesh yet has
            // nothing to draw: that is not a failure, the outfit follows.
            const bool bodyReady = result.body.surfaces.empty() ? (s.renderer.clearBody(), true) : s.renderer.setBody(result.body);
            s.renderer.clearWorn();
            const bool wornReady = result.worn.surfaces.empty() || s.renderer.setWorn(result.worn);
            s.built = bodyReady && wornReady;
            if (!s.built)
            {
                // Never pair an old body buffer with a new rig after an allocation failure.
                s.retries = 1;
                s.retryAt = LLFrameTimer::getElapsedSeconds() + 2.;
            }
        }))
        s.building = 0;
}

void buildSelf(bool refresh = false)
{
    if (isAgentAvatarValid()) build(self(), *gAgentAvatarp, outfitSignature(), refresh);
}

// Textures held at full size, and the loading priority each had before.
struct Sharp { LLPointer<LLViewerFetchedTexture> texture; S32 before = 0; };
using Held = std::vector<Sharp>;
// Every texture your attachments use, while a Studio or Preload is open.
Held sharp;
F64 nextScan = 0.;
int loading = 0; // open Studios and Preloads

void hold(Held& list, LLViewerTexture* image)
{
    auto* texture = dynamic_cast<LLViewerFetchedTexture*>(image);
    if (!texture) return;
    for (const auto& held : list) if (held.texture.get() == texture) return;
    list.push_back({texture, texture->getBoostLevel()});
    // Top priority lifts the size cap the graphics settings put on textures.
    if (texture->getBoostLevel() < LLGLTexture::BOOST_HIGH) texture->setBoostLevel(LLGLTexture::BOOST_HIGH);
}

void holdObject(Held& list, LLViewerObject* object)
{
    if (!object || object->isDead()) return;
    for (U8 te = 0; te < object->getNumTEs(); ++te)
    {
        hold(list, object->getTEImage(te));
        if (const auto* entry = object->getTE(te))
            if (auto* material = dynamic_cast<LLFetchedGLTFMaterial*>(entry->getGLTFRenderMaterial()))
                hold(list, material->mBaseColorTexture.get());
    }
    for (const auto& child : object->getChildren()) holdObject(list, child.get());
}

void holdAvatar(Held& list, LLVOAvatar& avatar)
{
    for (const auto& [index, point] : avatar.mAttachmentPoints)
        if (point) for (const auto& object : point->mAttachedObjects) holdObject(list, object.get());
    // The baked skin, which skin-textured pieces show.
    for (S32 bake = 0; bake < LLAvatarAppearanceDefines::BAKED_NUM_INDICES; ++bake)
        hold(list, avatar.getBakedTexture(U8(bake)));
}

void unhold(Held& list)
{
    for (auto& held : list)
        if (held.texture->getBoostLevel() == LLGLTexture::BOOST_HIGH && held.before < LLGLTexture::BOOST_HIGH)
            held.texture->setBoostLevel(held.before);
    list.clear();
}

void keepSharp()
{
    if (!isAgentAvatarValid()) return;
    buildSelf();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    // Outfits change and attachments stream in: look for new textures each second.
    if (now >= nextScan)
    {
        nextScan = now + 1.;
        holdAvatar(sharp, *gAgentAvatarp);
    }
    // Asked for at full size every frame: a texture's size is chosen anew each update.
    for (const auto& held : sharp) held.texture->addTextureStats(2048.f * 2048.f);
}

void onIdleKeepSharp(void*) { keepSharp(); }

void startLoading()
{
    if (loading++ > 0) return;
    nextScan = 0.;
    keepSharp();
    gIdleCallbacks.addFunction(&onIdleKeepSharp, nullptr);
}

void stopLoading()
{
    if (loading <= 0 || --loading > 0) return;
    gIdleCallbacks.deleteFunction(&onIdleKeepSharp, nullptr);
    unhold(sharp);
    nextScan = 0.;
}

Motion motionFor(Pose pose)
{
    switch (pose)
    {
        case Pose::Idle: return Motion::Idle;
        case Pose::Wave: return Motion::Wave;
        case Pose::Fly: return Motion::Fly;
        case Pose::Stand: return Motion::Stand;
        default: return Motion::MyPose;
    }
}

// A live view's camera, kept between frames so it moves smoothly.
struct Live
{
    F64 posedAt = -1.;
    U64 shots = 0;
    S32 width = 0, height = 0;
    F32 zoom = 0.f, distance = 0.f, yaw = 0.f;
    glm::vec3 center{0.f};
    Motion motion = Motion::Stand;
    bool ready = false;
};
Live live; // yours
F64 liveAt = -10.; // when you were last drawn live
// Who else is drawn live, and when last: asked about for every mesh the
// viewer picks a level of detail for, so it has to cost nothing.
LLUUID theirId;
F64 theirAt = -10.;

// Someone near you while a Face Call shows them, let go a few seconds after.
struct Other : Figure
{
    LLUUID id;
    Live live;
    Held sharp;
    Looks looks;
    std::size_t outfit = 0;  // what they wear, as last read
    F64 usedAt = 0., readAt = 0., scanAt = 0.;
    bool watched = false;
};
Other& other()
{
    static Other* value = []
    {
        auto* made = new Other;
        // Their system body wears their in-world skin.
        made->renderer.useBakedSkin = true;
        return made;
    }();
    return *value;
}

// What they wear and how they look: worn objects, skin and appearance.
std::size_t outfitOf(LLVOAvatar& avatar, Looks& looks)
{
    std::vector<std::string> ids;
    for (const auto& [index, point] : avatar.mAttachmentPoints)
        if (point && !point->getIsHUDAttachment())
            for (const auto& object : point->mAttachedObjects)
                if (object) ids.push_back(object->getID().asString());
    std::sort(ids.begin(), ids.end());
    std::string key = avatar.getID().asString();
    for (const auto& id : ids) key += id;
    for (S32 bake = 0; bake < LLAvatarAppearanceDefines::BAKED_NUM_INDICES; ++bake)
        if (const auto* texture = avatar.getBakedTexture(U8(bake))) key += texture->getID().asString();
    key += "#" + std::to_string(avatar.mLastUpdateReceivedCOFVersion);
    key += "~" + std::to_string(looks.read(avatar, LLFrameTimer::getElapsedSeconds()));
    return std::hash<std::string>()(key) | 1u;
}

void forget(Other& o)
{
    unhold(o.sharp);
    o.renderer.release();
    o.rig = Rig();
    o.signature = o.building = o.outfit = o.wanted = 0;
    o.built = o.arriving = false;
    o.retries = 0;
    o.pieces.clear();
    o.looks.items.clear();
    ++o.revision; // a build still on its way is dropped
    o.live = Live();
    o.readAt = o.scanAt = 0.;
    o.id.setNull();
    theirId.setNull();
}

// While they are shown their textures stay sharp; a few seconds after the
// last time (the call ended, or the phone was put away) it all goes.
void watch(Other& o)
{
    if (o.watched) return;
    o.watched = true;
    doOnIdleRepeating([]
    {
        auto& o = other();
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (now - o.usedAt > 3.)
        {
            forget(o);
            o.watched = false;
            return true;
        }
        if (now >= o.scanAt)
            if (auto* avatar = avatarFor(o.id))
            {
                o.scanAt = now + 1.;
                holdAvatar(o.sharp, *avatar);
            }
        for (const auto& held : o.sharp) held.texture->addTextureStats(2048.f * 2048.f);
        return false;
    });
}

// Someone you can see live: near enough for the viewer to have their avatar,
// loaded, and not hidden at your choice (blocked, or set to Do not render).
LLVOAvatar* seeable(const LLUUID& id)
{
    auto* avatar = id == gAgentID ? nullptr : avatarFor(id);
    if (!avatar || !avatar->isBuilt() || !avatar->isFullyLoaded() || avatar->isInMuteList()) return nullptr;
    if (LLRenderMuteList::getInstance()->getSavedVisualMuteSetting(id) == LLVOAvatar::AV_DO_NOT_RENDER) return nullptr;
    return avatar;
}
}

bool available(std::string* why)
{
    const auto say = [why](const char* text) { if (why) *why = text; return false; };
    if (!gAgent.getRegion() || !isAgentAvatarValid()) return say("You need to be logged in.");
    if (!gAgentAvatarp->isFullyLoaded()) return say("Your avatar is still loading.");
    return true;
}

Studio::Studio()
{
    if (!available()) return;
    self().beforeStudio = self().revision;
    startLoading();
    mOpen = true;
}

Studio::~Studio()
{
    if (mOpen) stopLoading();
}

void Studio::reframe()
{
    if (mOpen) buildSelf();
}

class Echo
{
public:
    LLUUID session;
    LLVector3d origin;
    std::shared_ptr<const RPRigPreview::FrozenRig> pose;
};

std::shared_ptr<Echo> freezeEcho(std::string& why)
{
    why.clear();
    if (!available(&why)) return {};
    auto& s = self();
    // A HUD can hide faces or resize a piece without replacing the attachment.
    // Refresh once if the Studio would reuse geometry from an earlier opening.
    if (!s.building) buildSelf(s.revision == s.beforeStudio);
    if (s.session != gAgent.getSessionID() || s.building || !s.built ||
        s.signature != outfitSignature() || s.revision == s.beforeStudio)
    {
        why = "Wisp is gathering your outfit.";
        return {};
    }
    if (!s.echoIssue.empty())
    {
        why = s.echoIssue;
        return {};
    }
    auto* pelvis = gAgentAvatarp->getJoint("mPelvis");
    if (!pelvis || !pelvis->getWorldPosition().isFinite())
    {
        why = "Waiting for your pose.";
        return {};
    }
    const LLVector3 anchor = pelvis->getWorldPosition();
    auto frozen = s.renderer.freezeSelf(s.rig, anchor, why);
    if (!frozen) return {};
    auto echo = std::make_shared<Echo>();
    echo->session = s.session;
    echo->origin = gAgent.getPosGlobalFromAgent(anchor);
    echo->pose = std::move(frozen);
    return echo;
}

LLVector3d echoPosition(const Echo& echo) { return echo.origin; }

void drawEcho(const Echo& echo, F32 opacity)
{
    if (!echo.pose || !gAgent.getRegion() || echo.session != gAgent.getSessionID() ||
        !std::isfinite(opacity) || opacity <= 0.f) return;
    const auto anchor = gAgent.getPosAgentFromGlobal(echo.origin);
    const auto* camera = LLViewerCamera::getInstance();
    if (!camera || !anchor.isFinite() || !camera->sphereInFrustum(anchor, 5.f)) return;
    RPRigPreview::drawFrozenRig(*echo.pose, anchor, llmin(1.f, opacity));
}

LLPointer<LLImageRaw> shoot(const View& view)
{
    auto& s = self();
    if (!available() || view.width < 16 || view.height < 16) return nullptr;
    buildSelf();
    if (!s.built) return nullptr;
    auto& rig = s.rig;
    Motion motion = motionFor(view.pose);
    if (motion == Motion::MyPose && !rig.captureLivePose()) motion = Motion::Stand;
    const float phase = view.phase - std::floor(view.phase);

    // Your figure in this pose: from the feet to a little over the head.
    std::vector<JointPose> pose;
    rig.sample(motion, Hand::Both, phase, pose);
    float bottom = 1e6f, top = -1e6f;
    glm::vec3 hips(0.f);
    for (std::size_t i = 0; i < pose.size() && i < rig.joints().size(); ++i)
    {
        const std::string_view name(rig.joints()[i].name);
        if (name.starts_with("mFoot") || name.starts_with("mToe") || name.starts_with("mAnkle")) bottom = std::min(bottom, pose[i].position.z);
        if (name == "mHead" || name == "mSkull") top = std::max(top, pose[i].position.z);
        // A pose can stand you well off your own centre: the camera goes with you.
        if (name == "mPelvis") hips = pose[i].position;
    }
    if (bottom > top) { bottom = 0.f; top = 1.7f; }
    bottom -= .06f;  // soles and heels
    top += .2f;      // hair and hats
    const float height = std::max(.3f, top - bottom);

    // Head kept near the top with a little headroom; zooming in moves toward the face.
    const float zoom = llclamp(view.zoom, .6f, 4.f);
    const float span = height * 1.12f / zoom;
    const float targetZ = std::max(bottom + span * .5f - height * .06f, bottom + height * 1.04f - span * .5f);
    const float aspect = F32(view.width) / F32(view.height);
    const float fit = aspect < .75f ? .75f / aspect : 1.f;
    const float distance = span * .5f / std::tan(fieldOfView * .5f * DEG_TO_RAD) * fit;

    auto& renderer = s.renderer;
    renderer.background = Background::Transparent;
    renderer.lighting = Lighting::Studio;
    renderer.skeleton = false;
    renderer.showBody = true;
    renderer.overlayWorn = true;
    renderer.setCamera(view.yaw * DEG_TO_RAD, llclamp(view.pitch, -60.f, 75.f) * DEG_TO_RAD, distance, glm::vec3(hips.x, hips.y, targetZ));
    ++s.shots;
    if (!renderer.draw(view.width, view.height, rig, motion, Hand::Both, phase, false, true)) return nullptr;
    return renderer.pixelsNow();
}

namespace
{
// Draws a figure in the pose its avatar is in now, from a camera that frames
// it as asked and follows it smoothly. A new picture taken frames it again at once.
bool drawFramed(Figure& f, Live& view, U64 shots, S32 width, S32 height, F32 zoom, F32 yaw = 0.f)
{
    auto& rig = f.rig;
    auto& renderer = f.renderer;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const F32 close = llclamp(zoom, .6f, 4.f);
    const bool moved = view.shots != shots || view.width != width || view.height != height || view.zoom != close;
    if (moved || now - view.posedAt >= 1. / 30.)
    {
        view.posedAt = now;
        view.motion = rig.captureLivePose() ? Motion::MyPose : Motion::Stand;
        std::vector<JointPose> pose;
        rig.sample(view.motion, Hand::Both, 0.f, pose);
        float bottom = 1e6f, top = -1e6f;
        glm::vec3 head(0.f), hips(0.f);
        bool found = false;
        for (std::size_t i = 0; i < pose.size() && i < rig.joints().size(); ++i)
        {
            const std::string_view name(rig.joints()[i].name);
            if (name.starts_with("mFoot") || name.starts_with("mToe") || name.starts_with("mAnkle")) bottom = std::min(bottom, pose[i].position.z);
            if (name == "mHead" || name == "mSkull") top = std::max(top, pose[i].position.z);
            if (name == "mHead") { head = pose[i].position; found = true; }
            if (name == "mPelvis") hips = pose[i].position;
        }
        if (bottom > top) { bottom = 0.f; top = 1.7f; }
        bottom -= .06f;
        top += .2f;
        const float tall = std::max(.3f, top - bottom);
        const float span = tall * 1.12f / close;
        const float targetZ = std::max(bottom + span * .5f - tall * .06f, bottom + tall * 1.04f - span * .5f);
        const float aspect = F32(width) / F32(height);
        const float fit = aspect < .75f ? .75f / aspect : 1.f;
        const float distance = span * .5f / std::tan(fieldOfView * .5f * DEG_TO_RAD) * fit;
        // Close up, the camera follows the head from side to side.
        const float follow = llclamp((close - 1.f) / 1.6f, 0.f, 1.f);
        // Otherwise it stays with the hips: a pose can stand you off your own centre.
        const glm::vec3 center(found ? glm::mix(hips.x, head.x, follow) : hips.x, found ? glm::mix(hips.y, head.y, follow) : hips.y, targetZ);
        const bool smooth = view.ready && !moved;
        view.center = smooth ? glm::mix(view.center, center, .3f) : center;
        view.distance = smooth ? view.distance + (distance - view.distance) * .3f : distance;
        view.ready = true;
        view.shots = shots;
        view.width = width;
        view.height = height;
        view.zoom = close;
        renderer.background = Background::Transparent;
        renderer.lighting = Lighting::Studio;
        renderer.skeleton = false;
        renderer.showBody = true;
        renderer.overlayWorn = true;
        view.yaw = yaw;
        renderer.setCamera(yaw * DEG_TO_RAD, 4.f * DEG_TO_RAD, view.distance, view.center);
    }
    else if (view.yaw != yaw)
    {
        // Turning is drawn every frame, between two readings of the pose.
        view.yaw = yaw;
        renderer.setCamera(yaw * DEG_TO_RAD, 4.f * DEG_TO_RAD, view.distance, view.center);
    }
    return renderer.draw(width, height, rig, view.motion, Hand::Both, 0.f, true, false);
}
}

bool drawLive(S32 width, S32 height, F32 zoom)
{
    return drawLive(width, height, zoom, 0.f);
}

bool drawLive(S32 width, S32 height, F32 zoom, F32 yaw)
{
    auto& s = self();
    if (width < 8 || height < 8 || !available()) return false;
    liveAt = LLFrameTimer::getElapsedSeconds();
    buildSelf();
    return s.built && drawFramed(s, live, s.shots, width, height, zoom, yaw);
}

bool liveLoading()
{
    auto& s = self();
    return !s.built || s.building || s.arriving || s.renderer.picturesArriving();
}

bool fullDetail(const LLVOAvatar* wearer)
{
    if (!wearer) return false;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (wearer->isSelf()) return !wearer->isControlAvatar() && (loading > 0 || now - liveAt < 2.);
    return theirId.notNull() && now - theirAt < 2. && wearer->getID() == theirId;
}

bool drawLive(const LLUUID& id, S32 width, S32 height, F32 zoom)
{
    auto* avatar = width < 8 || height < 8 ? nullptr : seeable(id);
    if (!avatar) return false;
    auto& o = other();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (o.id != id)
    {
        forget(o);
        o.id = id;
    }
    o.usedAt = now;
    theirId = id;
    theirAt = now;
    watch(o);
    if (!o.outfit || now >= o.readAt)
    {
        o.readAt = now + .5;
        o.outfit = outfitOf(*avatar, o.looks);
    }
    build(o, *avatar, o.outfit, false);
    if (!o.built) return false;
    // Their pose and skin are read from them.
    const Subject reading(avatar);
    return drawFramed(o, o.live, 0, width, height, zoom);
}

bool nearby(const LLUUID& id)
{
    return id != gAgentID && avatarFor(id);
}

Preload::Preload() { startLoading(); }
Preload::~Preload() { stopLoading(); }

std::size_t outfitKey() { return outfitSignature(); }

bool outfitSettled()
{
    if (!isAgentAvatarValid() || !gAgentWearables.areWearablesLoaded() ||
        LLAppearanceMgr::instance().isOutfitLocked()) return false;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t links;
    gInventory.collectDescendents(LLAppearanceMgr::instance().getCOF(), folders, links, LLInventoryModel::EXCLUDE_TRASH);
    for (const auto& link : links)
        if (link && link->getType() == LLAssetType::AT_OBJECT && !gAgentAvatarp->isWearingAttachment(link->getLinkedUUID()))
            return false; // still attaching
    for (const auto& [index, point] : gAgentAvatarp->mAttachmentPoints)
        if (point && !point->getIsHUDAttachment())
            for (const auto& object : point->mAttachedObjects)
                if (object && object->mDrawable.isNull()) return false; // arrived, not drawn yet
    return true;
}

bool texturesReady(F64 since)
{
    keepSharp();
    // Never wait forever on a texture that won't arrive.
    if (LLFrameTimer::getElapsedSeconds() - since > 10.) return true;
    auto& s = self();
    if (!s.built || s.building || s.retries > 0) return false;
    for (const auto& held : sharp)
        if (!held.texture->isMissingAsset() && !held.texture->isFullyLoaded()) return false;
    return s.renderer.texturesPending() == 0;
}

LLPointer<LLImageRaw> onBackdrop(const LLPointer<LLImageRaw>& clear, Backdrop backdrop, const LLColor4& tone)
{
    if (clear.isNull() || backdrop == Backdrop::Clear || clear->getComponents() != 4) return clear;
    const S32 w = clear->getWidth(), h = clear->getHeight();
    LLPointer<LLImageRaw> out = new LLImageRaw(static_cast<U16>(w), static_cast<U16>(h), 4);
    if (out->isBufferInvalid()) return clear;
    const U8* in = clear->getData();
    U8* px = out->getData();
    for (S32 y = 0; y < h; ++y)
        for (S32 x = 0; x < w; ++x)
        {
            const float u = (x + .5f) / w, v = (y + .5f) / h; // v = 0 at the bottom row
            LLColor4 bg = tone;
            if (backdrop == Backdrop::Studio)
            {
                // A soft sweep: lighter behind you, darker toward the edges and floor.
                const float dx = (u - .5f) * 1.3f, dy = v - .55f;
                const float glow = llclamp(1.f - std::sqrt(dx * dx + dy * dy) * 1.25f, 0.f, 1.f);
                const float shade = .62f + .38f * v * .6f + glow * .35f;
                bg = LLColor4(tone.mV[0] * shade, tone.mV[1] * shade, tone.mV[2] * shade, 1.f);
            }
            else if (backdrop == Backdrop::Grid)
            {
                const bool line = (x % 32) == 0 || (y % 32) == 0;
                if (line) bg = LLColor4(tone.mV[0] * .8f + .2f, tone.mV[1] * .8f + .2f, tone.mV[2] * .8f + .2f, 1.f);
            }
            const std::size_t i = (std::size_t(y) * w + x) * 4;
            const float a = in[i + 3] / 255.f;
            for (int c = 0; c < 3; ++c)
                px[i + c] = U8(llclamp(in[i + c] * a + bg.mV[c] * 255.f * (1.f - a), 0.f, 255.f) + .5f);
            px[i + 3] = 255;
        }
    return out;
}
}
