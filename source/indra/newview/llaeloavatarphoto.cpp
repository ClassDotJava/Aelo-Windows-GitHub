// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloavatarphoto.h"
#include "rprigpreview/llrprigavatarsnapshot.h"
#include "rprigpreview/llrprigbodycomposition.h"
#include "rprigpreview/llrprigrenderer.h"
#include "llagent.h"
#include "llagentwearables.h"
#include "llappearancemgr.h"
#include "llcallbacklist.h"
#include "llfetchedgltfmaterial.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "llviewercontrol.h"
#include "llviewercamera.h"
#include "llviewerjointattachment.h"
#include "llviewertexture.h"
#include "llvoavatarself.h"
#include "workqueue.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace AeloAvatarPhoto
{
namespace
{
using namespace RPRigPreview;
constexpr std::array<const char*, 4> partFields{{"part_head", "part_body", "part_hands", "part_feet"}};
constexpr float fieldOfView = 41.f; // the renderer's lens, degrees, vertical

// You, as the renderer draws you: your skeleton, your body (with the mesh
// body, head, hands and feet you chose in Rig Preview, or the ones it
// recognises) and everything else you wear. Built again when your outfit changes.
struct Self
{
    Rig standard, rig;
    Renderer renderer;
    std::size_t signature = 0;   // the outfit it was built for
    std::size_t building = 0;    // the outfit being built now, or 0
    U64 revision = 0;
    U64 beforeStudio = 0;
    std::string echoIssue;
    bool built = false;
    int retries = 0;
    F64 retryAt = 0.;
    LLUUID session;
};
Self& self()
{
    static Self* value = new Self;
    return *value;
}

// What you are wearing: attachments, the outfit folder's version, the session.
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
    return std::hash<std::string>()(key) | 1u;
}

LLUUID previewOutfit()
{
    const auto outfit = LLAppearanceMgr::instance().getBaseOutfitUUID();
    return outfit.notNull() ? outfit : LLAppearanceMgr::instance().getCOF();
}

// Builds your body and outfit for the renderer: the same choices Rig Preview
// makes, read from what you picked there (or recognised the same way).
void build(bool refresh = false)
{
    auto& s = self();
    if (!isAgentAvatarValid()) return;
    if (s.session != gAgent.getSessionID())
    {
        // A new login: nothing from the last one carries over.
        s.renderer.clearWorn();
        s.renderer.release();
        s.rig = Rig();
        s.signature = s.building = 0;
        s.built = false;
        s.retries = 0;
        ++s.revision;
        s.session = gAgent.getSessionID();
    }
    const auto signature = outfitSignature();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (signature == s.building) return;
    if (!refresh && signature == s.signature && (s.retries == 0 || now < s.retryAt)) return;
    if (s.standard.joints().empty() && !s.standard.loadStandard()) return;
    if (!s.rig.captureSelf(s.standard, true)) s.rig = s.standard;
    if (signature != s.signature) s.retries = 0;

    bool shaped = true;
    auto system = standardBody(s.standard, shaped);
    if (system.surfaces.empty()) { shaped = false; system = standardBody(s.standard); }
    if (system.surfaces.empty()) return; // your shape is still loading

    const LLSD remembered = previewOutfit().notNull() ?
        gSavedPerAccountSettings.getLLSD("AeloRigPreviewBodyParts")[previewOutfit().asString()] : LLSD{};
    const auto meshes = listSelfMeshes();
    std::array<LLUUID, 4> chosen{};
    bool incomplete = false;
    if (remembered.isMap())
        for (std::size_t slot = 0; slot < partFields.size(); ++slot) chosen[slot] = remembered[partFields[slot]].asUUID();
    else if (!meshes.empty())
    {
        // Never chosen in Rig Preview: recognise the mesh body, head, hands and feet.
        const auto reference = coverage(standardBody(s.standard), s.standard);
        for (const auto& mesh : meshes)
        {
            const auto model = captureSelfMesh(s.rig, mesh.item);
            if (!model.error.empty()) { incomplete = true; continue; }
            const int kind = bodyPartKind(reference, coverage(model, s.rig));
            if (kind >= 0 && chosen[std::size_t(kind)].isNull()) chosen[std::size_t(kind)] = mesh.item;
        }
    }
    BodyPolicy::Mask standard{};
    constexpr std::array<const char*, 6> fields{"standard_head", "standard_torso", "standard_left_hand", "standard_right_hand", "standard_left_foot", "standard_right_foot"};
    for (std::size_t i = 0; i < fields.size(); ++i) standard[i] = remembered[fields[i]].asBoolean();
    if (remembered["standard_extremities"].asBoolean()) standard[2] = standard[3] = standard[4] = standard[5] = true;
    const bool standardFeet = remembered["standard_feet"].asBoolean();
    if (standardFeet) standard[4] = standard[5] = true;

    ImportedModel custom, worn;
    std::unordered_set<LLUUID> bodyItems;
    const auto append = [](ImportedModel& destination, ImportedModel& mesh)
    {
        if (destination.surfaces.size() + mesh.surfaces.size() > 2048) return false;
        destination.surfaces.insert(destination.surfaces.end(), std::make_move_iterator(mesh.surfaces.begin()), std::make_move_iterator(mesh.surfaces.end()));
        destination.hidden.insert(destination.hidden.end(), std::make_move_iterator(mesh.hidden.begin()), std::make_move_iterator(mesh.hidden.end()));
        return true;
    };
    for (const auto& item : chosen)
    {
        if (item.isNull() || bodyItems.contains(item)) continue;
        auto mesh = captureSelfMesh(s.rig, item);
        if (!mesh.error.empty()) { incomplete = true; continue; }
        if ((!mesh.surfaces.empty() || !mesh.hidden.empty()) && append(custom, mesh)) bodyItems.insert(item);
    }
    std::string echoIssue;
    for (const auto& piece : listSelfMeshes(true))
    {
        if (bodyItems.contains(piece.item)) continue;
        auto mesh = captureSelfMesh(s.rig, piece.item, true);
        if (mesh.error.empty())
        {
            if (!append(worn, mesh)) echoIssue = "This outfit has too many surfaces for an echo.";
        }
        else
        {
            incomplete = true;
            echoIssue = mesh.error;
        }
    }
    // Something was still loading: read it again shortly, a few times.
    s.retries = incomplete && s.retries < 6 ? s.retries + 1 : 0;
    s.retryAt = now + 2.;

    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    struct Result { ImportedModel body, worn; };
    const auto revision = ++s.revision;
    const auto session = gAgent.getSessionID();
    const auto rig = s.rig, baseline = s.standard;
    s.building = signature;
    if (!main->postTo(worker, [system = std::move(system), custom = std::move(custom), worn = std::move(worn), rig, baseline, standard, standardFeet]() mutable
        {
            Result result;
            const auto replaced = BodyPolicy::declaredReplacements(coverage(system, baseline), coverage(custom, rig), standard);
            if (standardFeet)
            {
                const BodyPolicy::Mask feet{false, false, false, false, true, true};
                for (auto& surface : custom.surfaces) filterParts(surface, rig, 1, feet);
            }
            for (std::size_t i = 0; i < system.surfaces.size(); ++i)
                filterParts(system.surfaces[i], baseline, i == 0 ? 0 : 1, replaced);
            std::erase_if(system.surfaces, [](const auto& surface) { return surface.indices.empty(); });
            std::erase_if(custom.surfaces, [](const auto& surface) { return surface.indices.empty(); });
            system.surfaces.insert(system.surfaces.end(), std::make_move_iterator(custom.surfaces.begin()), std::make_move_iterator(custom.surfaces.end()));
            result.body = std::move(system);
            result.worn = std::move(worn);
            return result;
        }, [revision, session, signature, echoIssue](Result result)
        {
            auto& s = self();
            if (s.revision != revision || session != gAgent.getSessionID()) return;
            s.building = 0;
            s.signature = signature;
            s.echoIssue = echoIssue;
            const bool bodyReady = s.renderer.setBody(result.body);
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

// Every texture your attachments use, held at full size while a Studio or
// Preload is open, and the loading priority each had before.
struct Sharp { LLPointer<LLViewerFetchedTexture> texture; S32 before = 0; };
std::vector<Sharp> sharp;
F64 nextScan = 0.;
int loading = 0; // open Studios and Preloads

void hold(LLViewerTexture* image)
{
    auto* texture = dynamic_cast<LLViewerFetchedTexture*>(image);
    if (!texture) return;
    for (const auto& held : sharp) if (held.texture.get() == texture) return;
    sharp.push_back({texture, texture->getBoostLevel()});
    // Top priority lifts the size cap the graphics settings put on textures.
    if (texture->getBoostLevel() < LLGLTexture::BOOST_HIGH) texture->setBoostLevel(LLGLTexture::BOOST_HIGH);
}

void holdObject(LLViewerObject* object)
{
    if (!object || object->isDead()) return;
    for (U8 te = 0; te < object->getNumTEs(); ++te)
    {
        hold(object->getTEImage(te));
        if (const auto* entry = object->getTE(te))
            if (auto* material = dynamic_cast<LLFetchedGLTFMaterial*>(entry->getGLTFRenderMaterial()))
                hold(material->mBaseColorTexture.get());
    }
    for (const auto& child : object->getChildren()) holdObject(child.get());
}

void keepSharp()
{
    if (!isAgentAvatarValid()) return;
    build();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    // Outfits change and attachments stream in: look for new textures each second.
    if (now >= nextScan)
    {
        nextScan = now + 1.;
        for (const auto& [index, point] : gAgentAvatarp->mAttachmentPoints)
            if (point) for (const auto& object : point->mAttachedObjects) holdObject(object.get());
        // Your baked skin, which skin-textured pieces show.
        for (S32 bake = 0; bake < LLAvatarAppearanceDefines::BAKED_NUM_INDICES; ++bake)
            hold(gAgentAvatarp->getBakedTexture(U8(bake)));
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
    for (auto& held : sharp)
        if (held.texture->getBoostLevel() == LLGLTexture::BOOST_HIGH && held.before < LLGLTexture::BOOST_HIGH)
            held.texture->setBoostLevel(held.before);
    sharp.clear();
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
    if (mOpen) build();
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
    if (!s.building) build(s.revision == s.beforeStudio);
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
    build();
    if (!s.built) return nullptr;
    auto& rig = s.rig;
    Motion motion = motionFor(view.pose);
    if (motion == Motion::MyPose && !rig.captureLivePose()) motion = Motion::Stand;
    const float phase = view.phase - std::floor(view.phase);

    // Your figure in this pose: from the feet to a little over the head.
    std::vector<JointPose> pose;
    rig.sample(motion, Hand::Both, phase, pose);
    float bottom = 1e6f, top = -1e6f;
    for (std::size_t i = 0; i < pose.size() && i < rig.joints().size(); ++i)
    {
        const std::string_view name(rig.joints()[i].name);
        if (name.starts_with("mFoot") || name.starts_with("mToe") || name.starts_with("mAnkle")) bottom = std::min(bottom, pose[i].position.z);
        if (name == "mHead" || name == "mSkull") top = std::max(top, pose[i].position.z);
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
    renderer.setCamera(view.yaw * DEG_TO_RAD, llclamp(view.pitch, -60.f, 75.f) * DEG_TO_RAD, distance, glm::vec3(0.f, 0.f, targetZ));
    if (!renderer.draw(view.width, view.height, rig, motion, Hand::Both, phase, false, true)) return nullptr;
    return renderer.pixelsNow();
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
