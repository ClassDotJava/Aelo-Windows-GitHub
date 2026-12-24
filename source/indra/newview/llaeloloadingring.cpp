// SPDX-License-Identifier: LGPL-2.1-only
// The Aelo loading ring. See llaeloloadingring.h, and llaeloloadingringpolicy.h
// for what happens when. Everything is drawn into a layer of its own and laid
// over the finished picture, so it looks the same whatever the graphics
// settings are: one shader file (interface/loadingring.glsl) draws every part.
#include "llviewerprecompiledheaders.h"

#include "llaeloloadingring.h"
#include "llaeloloadingreveal.h"
#include "llaeloloadingringpolicy.h"
#include "llaeloglassbody.h"
#include "llaeloappearance.h"
#include "llaelophotostudio.h"
#include "indra_constants.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llavatarappearancedefines.h"
#include "llavatarjointmesh.h"
#include "lldrawable.h"
#include "llface.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "lljoint.h"
#include "llmeshrepository.h"
#include "llmodel.h"
#include "llpolymesh.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerdisplay.h"
#include "llviewerjointattachment.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvoavatar.h"
#include "llvoavatarself.h"
#include "llvolume.h"
#include "llvolumemgr.h"
#include "llvovolume.h"
#include "pipeline.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace AeloLoadingReveal
{
int sActive = 0;
}

extern bool gSnapshot;
extern bool gCubeSnapshot;
// llrender.cpp: called before every draw while it is set.
extern void (*gAeloBeforeDraw)();

namespace AeloLoadingRing
{
namespace
{
namespace Policy = AeloLoadingRingPolicy;

#include "llaeloglassbodyshade.inc"

// The parts of interface/loadingring.glsl, by its RING_KIND.
enum Kind { STRIP = 1, VEIL, BITS, SKINNED, RIGID, LAMP, DEPTH, DOWN, UP, MEASURE, LAST, KINDS };
constexpr const char* KIND_NAMES[KINDS] = {"", "strip", "veil", "pieces", "glass", "worn glass", "light", "depth",
                                           "glow down", "glow up", "brightness", "picture"};

constexpr int MAX_ENTRIES = 16; // one texel each in the brightness strip
constexpr int MAX_BODIES = 10;  // the nearest get a glass body; the others a ring alone
constexpr int MAX_LAMPS = 4;    // the nearest light the ground
constexpr int MAX_TEARS = 4;    // uTear in the shader
constexpr int JOINTS = 110;     // RING_JOINTS in the shader
constexpr int BLOOM = 6;
constexpr double LEAD = .14;    // the avatar is drawn this long before the break: slices of it flash through
constexpr double LOST = .3;     // out of sight this long: forgotten
constexpr double SKIN_WAIT = 6.; // one ring for the body and its skin, if the skin comes this soon
constexpr double FADE = .3;     // reduced motion: the ring fades in and out
constexpr double SHOWN_AFTER = .6;  // seconds after the break when all of the avatar is there
constexpr double SHAPE_SEEN = .8;   // the avatar's own shape stands in the glass this long before the break
constexpr std::size_t MAX_WORN = 320;   // worn shapes one glass figure is made of
constexpr std::size_t MAX_SLICED = 96;  // the largest of them are sliced by a glitch
constexpr F32 RANGE = 64.f, BODY_RANGE = 40.f, LAMP_RANGE = 30.f;

struct Frame
{
    Policy::Moment m;
    glm::mat4 local{1.f}; // from the region to the figure's own metres
    F32 scale = 1.f;      // the avatar's size against the mockup figure's
    F32 fade = 1.f;
    double facing = 0.;
};

// A glass body being shaped, on a thread of its own: smoothing 14,000 points
// takes longer than a frame should. Everything it reads is a copy.
struct BodyJob
{
    struct Part
    {
        std::vector<float> points;
        std::vector<int> faces;
        std::vector<float> weights;
        int joints = 0, firstJoint = 0;
        const unsigned char* shade = nullptr;
    };
    Part parts[3];
    glm::vec3 wrist[2] = {glm::vec3(0.f), glm::vec3(0.f)}, face{0.f};
    bool haveWrist[2] = {false, false}, haveFace = false, shaped = true;
    F32 scale = 1.f;
    AeloGlassBody::Mesh mesh;
    bool ok = false;
    std::atomic<bool> done{false};
};

struct Entry
{
    LLUUID id;
    double born = 0., seen = -1., breakAt = Policy::NEVER, ready = -1.;
    bool skin = false;     // the avatar is there; only its skin is on the way
    bool still = false;    // reduced motion
    bool released = false; // the viewer may draw the avatar now
    bool fresh = true;     // the place's brightness has not been measured yet
    bool bodyFailed = false;
    U32 bakes = 0;         // skin pictures it waited for
    U8 parts = 0, jobParts = 0; // which of head, upper and lower body the glass is made of
    int joints = 0, jobJoints = 0;
    S32 shapeStatus = -1;  // how much of the avatar had arrived when its glass was shaped
    double shapeAt = -1.;  // when what it wears first stood in the glass, from born
    U32 partEnds[3] = {};  // where each part's corners end in the glass body
    LLPointer<LLVertexBuffer> body;
    std::shared_ptr<BodyJob> job;
    // This frame only.
    bool close = false;    // one of the nearest: it gets a glass body
    LLVOAvatar* avatar = nullptr;
    Frame frame;
    F32 distance = 0.f;
};

// An avatar that is appearing from the middle outwards.
struct Showing
{
    const LLVOAvatar* avatar = nullptr;
    F32 show[4] = {};
    glm::mat4 local{1.f};
};

// A viewer shader that has been told to hide part of an avatar.
struct Applied
{
    LLGLSLShader* shader = nullptr;
    U32 program = 0;
    int who = 0; // 1 + index in showing, 0 for nobody
    S32 frame = -1;
    bool has = false;
};

struct State
{
    LLGLSLShader programs[KINDS];
    bool ready = false;
    std::array<Entry, MAX_ENTRIES> entries;
    U32 layer = 0, layerColour = 0, layerDepth = 0, width = 0, height = 0;
    LLRenderTarget flat, strip, bloom[BLOOM];
    double quietSince = -1., lastFrame = -1.;
    std::shared_ptr<BodyJob> shaping; // one at a time
    std::vector<Showing> showing;
    std::vector<std::pair<const LLMatrix4*, int>> matrices;
    std::vector<Applied> applied;
    const LLVOAvatar* target = nullptr;
    int scopes = 0;
    S32 showingFrame = -1, eyeFrame = -1;
    glm::mat4 agentFromEye{1.f};
};

// Never destroyed: the graphics objects in it are released by release(), well before exit.
State& state()
{
    static State* all = new State;
    return *all;
}

namespace U
{
#define AELO_RING_UNIFORM(name) const LLStaticHashedString name(#name)
AELO_RING_UNIFORM(uT); AELO_RING_UNIFORM(uBurst); AELO_RING_UNIFORM(uSeed); AELO_RING_UNIFORM(uA); AELO_RING_UNIFORM(uB);
AELO_RING_UNIFORM(uHot); AELO_RING_UNIFORM(uC1); AELO_RING_UNIFORM(uC2); AELO_RING_UNIFORM(uRc); AELO_RING_UNIFORM(uRu);
AELO_RING_UNIFORM(uRv); AELO_RING_UNIFORM(uRn); AELO_RING_UNIFORM(uRh); AELO_RING_UNIFORM(uLamps); AELO_RING_UNIFORM(uShow);
AELO_RING_UNIFORM(uShowAll); AELO_RING_UNIFORM(uDust); AELO_RING_UNIFORM(uEdge); AELO_RING_UNIFORM(uBreak);
AELO_RING_UNIFORM(uDraw); AELO_RING_UNIFORM(uGo); AELO_RING_UNIFORM(uVP); AELO_RING_UNIFORM(uEye); AELO_RING_UNIFORM(uRight);
AELO_RING_UNIFORM(uUp); AELO_RING_UNIFORM(uSide); AELO_RING_UNIFORM(uLocal); AELO_RING_UNIFORM(uModel); AELO_RING_UNIFORM(uWho);
AELO_RING_UNIFORM(uKeyDir); AELO_RING_UNIFORM(uTall); AELO_RING_UNIFORM(uNum); AELO_RING_UNIFORM(uKind); AELO_RING_UNIFORM(uCut);
AELO_RING_UNIFORM(uPass); AELO_RING_UNIFORM(uSlab); AELO_RING_UNIFORM(uTop); AELO_RING_UNIFORM(uOnly); AELO_RING_UNIFORM(uMask);
AELO_RING_UNIFORM(uTint); AELO_RING_UNIFORM(uSplit); AELO_RING_UNIFORM(uShade); AELO_RING_UNIFORM(uBack); AELO_RING_UNIFORM(uTurn);
AELO_RING_UNIFORM(uWave); AELO_RING_UNIFORM(uReach); AELO_RING_UNIFORM(uPx); AELO_RING_UNIFORM(uFirst); AELO_RING_UNIFORM(uGain);
AELO_RING_UNIFORM(uAt); AELO_RING_UNIFORM(uEase); AELO_RING_UNIFORM(uTear); AELO_RING_UNIFORM(uTearMore); AELO_RING_UNIFORM(uTears);
AELO_RING_UNIFORM(aeloShowOn); AELO_RING_UNIFORM(aeloShow); AELO_RING_UNIFORM(aeloShowFrom);
#undef AELO_RING_UNIFORM
}

bool chosen()
{
    static LLCachedControl<S32> effect(gSavedSettings, "AeloAvatarLoadingEffect");
    return effect() == 4;
}

bool reduced()
{
    static LLCachedControl<bool> setting(gSavedSettings, "AurexaReducedMotion");
    return setting() || AeloAppearance::tokens.reduceMotion;
}

Policy::Style style()
{
    static LLCachedControl<S32> value(gSavedSettings, "AeloLoadingRingStyle");
    return static_cast<Policy::Style>(llclamp(S32(value()), 0, 2));
}

Policy::Colours colours()
{
    static LLCachedControl<S32> which(gSavedSettings, "AeloLoadingRingColor");
    if (which() != 5) return Policy::colours(llclamp(S32(which()), 0, 4));
    static LLCachedControl<LLColor4> own(gSavedSettings, "AeloMaterializeColor");
    const LLColor4 colour = linearColor4(own());
    return Policy::coloursFrom(colour.mV[VRED], colour.mV[VGREEN], colour.mV[VBLUE]);
}

// The one pass of the frame that shows the world to the user.
bool mainPass()
{
    return !gCubeSnapshot && !LLPipeline::sShadowRender && !LLPipeline::sReflectionRender &&
        !LLPipeline::sImpostorRender && !LLPipeline::sRenderingHUDs && gPipeline.mRT == &gPipeline.mMainRT &&
        !gPipeline.mHeroProbeManager.isMirrorPass() && LLViewerCamera::sCurCameraID == LLViewerCamera::CAMERA_WORLD;
}

bool usable()
{
    static LLCachedControl<bool> capture(gSavedSettings, "AeloAvatarLoadingInSnapshots");
    return state().ready && chosen() && mainPass() && !gUseWireframe && gPipeline.mScreenTriangleVB.notNull() &&
        !AeloPhoto::hideLoadingEffects() && !AeloPhoto::isolatingSubjects() && !AeloPhoto::mattePass() &&
        !AeloPhoto::gradingCutout() && (!gSnapshot || capture());
}

bool visible(const LLVOAvatar& avatar)
{
    auto* drawable = avatar.mDrawable.get();
    return !avatar.isDead() && !avatar.mIsDummy && !avatar.isUIAvatar() && !avatar.isControlAvatar() &&
        drawable && !drawable->isDead() && drawable->getEntry() && !drawable->isState(LLDrawable::FORCE_INVISIBLE) &&
        avatar.isVisible() && !(avatar.isSelf() && gAgentCamera.cameraMouselook());
}

F32 heightOf(const LLVOAvatar& avatar)
{
    const F32 height = avatar.mBodySize.mV[VZ];
    return std::isfinite(height) && height > .5f ? llclamp(height, .6f, 4.f) : 1.85f;
}

Entry* find(const LLUUID& id)
{
    for (Entry& e : state().entries)
        if (e.id == id) return &e;
    return nullptr;
}

Entry* create(const LLUUID& id, double now, bool skin)
{
    for (Entry& e : state().entries)
    {
        if (e.id.notNull()) continue;
        e = Entry{};
        e.id = id;
        e.born = now;
        e.skin = skin;
        e.still = reduced();
        return &e;
    }
    return nullptr;
}

bool done(const Entry& e, double now)
{
    const double t = now - e.born;
    return e.still ? e.breakAt != Policy::NEVER && t >= e.breakAt + FADE : Policy::finished(t, e.breakAt);
}

// Is the real avatar on its way in from the middle now?
bool appearing(const Entry& e, double now)
{
    if (e.id.isNull() || e.skin || e.still || !e.released || e.breakAt == Policy::NEVER || now - e.seen > LOST) return false;
    const double t = now - e.born;
    return t >= e.breakAt - LEAD - .05 && t < e.breakAt + SHOWN_AFTER;
}

// Where the avatar stands, and what its ring is doing, in this frame. The
// glass and the avatar's own clip both come from here, so they meet exactly.
void frameOf(const Entry& e, const LLVOAvatar& avatar, double now, Frame& out)
{
    out.scale = heightOf(avatar) / Policy::FIGURE_HEIGHT;
    LLVector3 base = avatar.getRenderPosition();
    const F32 offset = avatar.getPelvisToFoot();
    base.mV[VZ] -= std::isfinite(offset) && offset > .2f ? llmin(offset, 3.f) : .9f;
    const LLVector3 forward = LLVector3::x_axis * avatar.getRenderRotation();
    const F32 yaw = std::hypot(forward.mV[VX], forward.mV[VY]) > .001f ? std::atan2(forward.mV[VY], forward.mV[VX]) : 0.f;
    const glm::mat4 one(1.f);
    out.local = glm::translate(one, glm::vec3(0.f, Policy::CENTRE_Y, 0.f)) * glm::scale(one, glm::vec3(1.f / out.scale)) *
                glm::rotate(one, -yaw, glm::vec3(0.f, 0.f, 1.f)) *
                glm::translate(one, -glm::vec3(base.mV[VX], base.mV[VY], base.mV[VZ]));
    const glm::vec4 eye = out.local * glm::vec4(glm::make_vec3(LLViewerCamera::getInstance()->getOrigin().mV), 1.f);
    out.facing = std::atan2(double(eye.y - Policy::CENTRE_Y), double(eye.x));
    const double t = now - e.born;
    out.fade = 1.f;
    if (e.still)
    {
        out.m = Policy::moment(Policy::STILL, Policy::NEVER, true, out.facing, style());
        out.fade = F32(Policy::clamp01(t / FADE));
        if (e.breakAt != Policy::NEVER) out.fade *= F32(Policy::clamp01(1. - (t - e.breakAt) / FADE));
    }
    else out.m = Policy::moment(t, e.breakAt, false, out.facing, style());
}

// Skin pictures that are on their way and that something visible is waiting for.
U32 pendingSkin(LLVOAvatar& avatar)
{
    using namespace LLAvatarAppearanceDefines;
    if (avatar.isEditingAppearance()) return 0;
    U32 pending = 0;
    for (U8 i = 0; i < BAKED_NUM_INDICES && i < 32; ++i)
    {
        LLViewerTexture* image = avatar.getBakedTexture(i);
        if (!image || image->hasGLTexture() || image->isMissingAsset()) continue;
        const bool part = (i == BAKED_HEAD && avatar.getRenderPreviewMesh(MESH_ID_HEAD)) ||
                          (i == BAKED_UPPER && avatar.getRenderPreviewMesh(MESH_ID_UPPER_BODY)) ||
                          (i == BAKED_LOWER && avatar.getRenderPreviewMesh(MESH_ID_LOWER_BODY));
        if (part || image->getNumFaces(LLRender::DIFFUSE_MAP) + image->getNumFaces(LLRender::BASECOLOR_MAP) > 0)
            pending |= 1u << i;
    }
    return pending;
}

// ---------------------------------------------------------------- the glass body

// The body's joints as its packed weights count them. The same steps as
// LLViewerJointMesh::uploadJointMatrices, without the camera.
int jointMatrices(LLPolyMesh& mesh, glm::mat4* out, int room)
{
    const auto& joints = mesh.getReferenceMesh()->mJointRenderData;
    if (!mesh.hasWeights() || !mesh.getWeights() || joints.empty() || int(joints.size()) > room) return 0;
    for (std::size_t i = 0; i < joints.size(); ++i)
    {
        if (!joints[i] || !joints[i]->mWorldMatrix) return 0;
        out[i] = glm::make_mat4(&joints[i]->mWorldMatrix->mMatrix[0][0]);
    }
    std::size_t next = 0;
    const auto pivot = [&](const LLVector3& offset)
    {
        if (next >= joints.size()) return;
        glm::mat4& matrix = out[next++];
        matrix[3] += matrix * glm::vec4(glm::make_vec3(offset.mV), 0.f);
    };
    bool chain = false;
    for (const auto* joint : joints)
    {
        const auto* skin = joint->mSkinJoint;
        if (skin)
        {
            if (!chain) pivot(skin->mRootToParentJointSkinOffset);
            pivot(skin->mRootToJointSkinOffset);
        }
        chain = skin != nullptr;
    }
    return int(joints.size());
}

struct BodyPart
{
    LLAvatarAppearanceDefines::EMeshIndex id;
    LLAvatarAppearanceDefines::EBakedTextureIndex bake;
    const unsigned char* shade;
    U32 points;
};
const BodyPart BODY_PARTS[3] = {
    {LLAvatarAppearanceDefines::MESH_ID_HEAD, LLAvatarAppearanceDefines::BAKED_HEAD, GLASS_SHADE_HEAD,
     U32(std::size(GLASS_SHADE_HEAD))},
    {LLAvatarAppearanceDefines::MESH_ID_UPPER_BODY, LLAvatarAppearanceDefines::BAKED_UPPER, GLASS_SHADE_UPPER,
     U32(std::size(GLASS_SHADE_UPPER))},
    {LLAvatarAppearanceDefines::MESH_ID_LOWER_BODY, LLAvatarAppearanceDefines::BAKED_LOWER, GLASS_SHADE_LOWER,
     U32(std::size(GLASS_SHADE_LOWER))}};

// The finest body mesh of a part, hidden under a mesh body or not.
LLPolyMesh* bodyMesh(LLVOAvatar& avatar, int part)
{
    LLAvatarJointMesh* joint = avatar.getRenderPreviewMesh(S32(BODY_PARTS[part].id) + 256);
    LLPolyMesh* mesh = joint ? joint->getMesh() : nullptr;
    return mesh && mesh->getCoords() && mesh->getFaces() && mesh->getNumFaces() > 0 && mesh->getNumVertices() &&
        mesh->getNumVertices() <= 8192u ? mesh : nullptr;
}

// On its own thread: the body's parts become one figure. Smoothed for an avatar
// that is loading, as the mockup's was; its own shape for skin that is on its way.
void shapeBody(std::shared_ptr<BodyJob> job)
{
    try
    {
        AeloGlassBody::Part parts[3];
        for (int i = 0; i < 3; ++i)
        {
            const BodyJob::Part& from = job->parts[i];
            if (from.points.empty() || from.faces.empty()) continue;
            parts[i].points = from.points.data();
            parts[i].stride = 3;
            parts[i].count = int(from.points.size() / 3);
            parts[i].faces = from.faces.data();
            parts[i].faceCount = int(from.faces.size() / 3);
            parts[i].weights = from.weights.empty() ? nullptr : from.weights.data();
            parts[i].joints = from.joints;
            parts[i].firstJoint = from.firstJoint;
            parts[i].shade = from.shade;
        }
        // Hands and the face keep their shape, as they did on the mockup's figure.
        const BodyJob& in = *job;
        const auto keep = [&in](float x, float y, float z)
        {
            const glm::vec3 p(x, y, z);
            float hand = 0.f;
            for (int side = 0; side < 2; ++side)
            {
                if (!in.haveWrist[side]) continue;
                const glm::vec3& wrist = in.wrist[side];
                float amount = AeloGlassBody::ramp(glm::length(p - wrist), .02f * in.scale, -.02f * in.scale);
                if (y * wrist.y > 0.f && std::fabs(y) > std::fabs(wrist.y)) amount += 1.f;
                hand = std::max(hand, amount);
            }
            const float front = in.haveFace ?
                AeloGlassBody::ramp(glm::length(p - in.face), .10f * in.scale, .05f * in.scale) : 0.f;
            return std::min(std::max(1.f - hand * .9f - front * .55f, .1f), 1.f);
        };
        job->ok = AeloGlassBody::build(parts, 3, keep, job->mesh, in.shaped) && job->mesh.points.size() <= 65535 &&
            !job->mesh.faces.empty();
    }
    catch (...)
    {
        job->ok = false;
    }
    job->done.store(true, std::memory_order_release);
}

// Copies what the avatar's glass body is made of, and has it shaped off the frame.
bool startBody(Entry& e, LLVOAvatar& avatar, F32 scale)
{
    State& s = state();
    std::shared_ptr<BodyJob> job;
    try { job = std::make_shared<BodyJob>(); } catch (...) { return false; }
    job->shaped = !e.skin;
    job->scale = scale;
    glm::mat4 palette[JOINTS];
    int joints = 0;
    U8 used = 0;
    for (int i = 0; i < 3; ++i)
    {
        // Skin on its way: only the parts of the avatar's own body that are seen and wait for it.
        if (e.skin && (!((e.bakes >> U32(BODY_PARTS[i].bake)) & 1u) || !avatar.getRenderPreviewMesh(S32(BODY_PARTS[i].id))))
            continue;
        LLPolyMesh* mesh = bodyMesh(avatar, i);
        const int count = mesh ? jointMatrices(*mesh, palette + joints, JOINTS - joints) : 0;
        if (!count)
        {
            if (e.skin) continue;
            return false;
        }
        BodyJob::Part& part = job->parts[i];
        const U32 points = mesh->getNumVertices();
        const S32 faces = mesh->getNumFaces();
        part.points.resize(std::size_t(points) * 3);
        for (U32 k = 0; k < points; ++k)
        {
            const F32* from = mesh->getCoords()[k].getF32ptr();
            part.points[k * 3] = from[0]; part.points[k * 3 + 1] = from[1]; part.points[k * 3 + 2] = from[2];
        }
        part.faces.assign(&mesh->getFaces()[0][0], &mesh->getFaces()[0][0] + std::size_t(faces) * 3);
        part.weights.assign(mesh->getWeights(), mesh->getWeights() + points);
        part.joints = count;
        part.firstJoint = joints;
        part.shade = job->shaped && points == BODY_PARTS[i].points ? BODY_PARTS[i].shade : nullptr;

        // Where a joint is in the mesh's own resting shape, whatever the pose is now.
        const auto& data = mesh->getReferenceMesh()->mJointRenderData;
        const auto rest = [&](const char* name, const glm::vec3& offset, glm::vec3& out)
        {
            LLJoint* bone = avatar.getJoint(name);
            if (!bone) return false;
            const LLMatrix4* world = &bone->getWorldMatrix();
            for (int k = 0; k < count; ++k)
            {
                if (data[k]->mWorldMatrix != world) continue;
                out = glm::vec3(glm::inverse(palette[joints + k]) *
                                (glm::make_mat4(&world->mMatrix[0][0]) * glm::vec4(offset, 1.f)));
                return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
            }
            return false;
        };
        if (job->shaped && i == 0) job->haveFace = rest("mHead", glm::vec3(.09f, 0.f, .049f) * scale, job->face);
        if (job->shaped && i == 1)
        {
            job->haveWrist[0] = rest("mWristLeft", glm::vec3(0.f), job->wrist[0]);
            job->haveWrist[1] = rest("mWristRight", glm::vec3(0.f), job->wrist[1]);
        }
        used |= U8(1u << i);
        joints += count;
    }
    if (!used) return false;
    try { std::thread(shapeBody, job).detach(); } catch (...) { return false; }
    e.job = job;
    e.jobParts = used;
    e.jobJoints = joints;
    s.shaping = job;
    return true;
}

// The shaped body goes to the graphics card.
void finishBody(Entry& e)
{
    const std::shared_ptr<BodyJob> job = std::move(e.job);
    e.job.reset();
    const AeloGlassBody::Mesh& mesh = job->mesh;
    if (!job->ok)
    {
        e.bodyFailed = e.body.isNull();
        return;
    }
    LLPointer<LLVertexBuffer> buffer = new LLVertexBuffer(LLVertexBuffer::MAP_VERTEX | LLVertexBuffer::MAP_NORMAL |
                                                          LLVertexBuffer::MAP_TEXCOORD0 | LLVertexBuffer::MAP_WEIGHT4);
    LLStrider<LLVector3> position, normal;
    LLStrider<LLVector2> shade;
    LLStrider<LLVector4> weight;
    LLStrider<U16> index;
    if (!buffer->allocateBuffer(U32(mesh.points.size()), U32(mesh.faces.size())) || !buffer->getVertexStrider(position) ||
        !buffer->getNormalStrider(normal) || !buffer->getTexCoord0Strider(shade) || !buffer->getWeight4Strider(weight) ||
        !buffer->getIndexStrider(index))
    {
        e.bodyFailed = e.body.isNull();
        return;
    }
    for (const AeloGlassBody::Point& point : mesh.points)
    {
        *position++ = LLVector3(point.p[0], point.p[1], point.p[2]);
        *normal++ = LLVector3(point.n[0], point.n[1], point.n[2]);
        *shade++ = LLVector2(point.shade, 0.f);
        *weight++ = LLVector4(point.joint[0], point.joint[1], point.joint[2], point.joint[3]);
    }
    for (std::uint32_t corner : mesh.faces) *index++ = U16(corner);
    buffer->unmapBuffer();
    e.body = buffer;
    e.parts = e.jobParts;
    e.joints = e.jobJoints;
    for (std::size_t i = 0; i < 3; ++i) e.partEnds[i] = i < mesh.ends.size() ? mesh.ends[i] : U32(mesh.faces.size());
}

// The joints of this frame, in the order the body was shaped with. 0 if the body can't be posed now.
int bodyJoints(const Entry& e, LLVOAvatar& avatar, F32* out)
{
    glm::mat4 palette[JOINTS];
    int joints = 0;
    for (int i = 0; i < 3; ++i)
    {
        if (!(e.parts & (1u << i))) continue;
        LLPolyMesh* mesh = bodyMesh(avatar, i);
        const int count = mesh ? jointMatrices(*mesh, palette + joints, JOINTS - joints) : 0;
        if (!count) return 0;
        joints += count;
    }
    if (!joints || joints != e.joints) return 0;
    for (int i = 0; i < joints; ++i)
    {
        const glm::mat4& m = palette[i];
        for (int c = 0; c < 3; ++c)
        {
            *out++ = m[c][0]; *out++ = m[c][1]; *out++ = m[c][2]; *out++ = m[3][c];
        }
    }
    return joints;
}

// ---------------------------------------------------------------- buffers

void releaseTargets(bool all)
{
    State& s = state();
    if (s.layer) glDeleteFramebuffers(1, &s.layer);
    if (s.layerColour) glDeleteRenderbuffers(1, &s.layerColour);
    if (s.layerDepth) glDeleteRenderbuffers(1, &s.layerDepth);
    s.layer = s.layerColour = s.layerDepth = s.width = s.height = 0;
    s.flat.release();
    for (LLRenderTarget& level : s.bloom) level.release();
    if (all) s.strip.release();
}

bool prepare(U32 width, U32 height)
{
    State& s = state();
    if (!width || !height) return false;
    if (!s.strip.isComplete())
    {
        if (!s.strip.allocate(MAX_ENTRIES, 1, GL_RGBA16F)) return false;
        s.strip.bindTarget();
        glClearColor(0.f, 0.f, 0.f, 0.f);
        s.strip.clear(GL_COLOR_BUFFER_BIT);
        s.strip.flush();
        for (Entry& e : s.entries) e.fresh = true;
    }
    if (s.layer && s.width == width && s.height == height) return true;
    releaseTargets(false);

    // Its own layer has smooth edges whatever the viewer's own setting is.
    const S32 samples = llclamp(gGLManager.mMaxSamples, 0, U64(width) * height > 2300000ull ? 2 : 4);
    glGenFramebuffers(1, &s.layer);
    glGenRenderbuffers(1, &s.layerColour);
    glGenRenderbuffers(1, &s.layerDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, s.layerColour);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA16F, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, s.layerDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, s.layer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s.layerColour);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s.layerDepth);
    bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, LLRenderTarget::sCurFBO);

    complete = complete && s.flat.allocate(width, height, GL_RGBA16F);
    U32 w = width, h = height;
    for (LLRenderTarget& level : s.bloom)
    {
        w = llmax(2u, w / 2);
        h = llmax(2u, h / 2);
        complete = complete && level.allocate(w, h, GL_RGBA16F);
    }
    if (!complete)
    {
        releaseTargets(false);
        return false;
    }
    s.width = width;
    s.height = height;
    return true;
}

void triangle()
{
    gPipeline.mScreenTriangleVB->setBuffer();
    gPipeline.mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
}

// Strips and quads the shader places itself: no vertex data at all.
void instances(U32 mode, S32 points, S32 count)
{
    if (count <= 0) return;
    gPipeline.mScreenTriangleVB->setBuffer();
    glDrawArraysInstanced(mode, 0, points, count);
}

// ---------------------------------------------------------------- one avatar's ring

struct View
{
    glm::mat4 toClip{1.f}; // from the figure's metres to the screen
    glm::vec4 middle{0.f}; // the figure's middle there
    glm::vec3 eye{0.f}, right{1.f, 0.f, 0.f}, up{0.f, 0.f, 1.f}, key{0.f, 0.f, 1.f};
    F32 across = 0.f, tall = 0.f; // one of the figure's metres, as a share of the screen
    F32 time = 0.f;
    Policy::Colours colours{};
    F32 hot[3] = {1.f, 1.f, 1.f};
};

void viewOf(const Entry& e, double now, const glm::mat4& view, const glm::mat4& projection, View& out)
{
    const Frame& f = e.frame;
    out.toClip = projection * view * glm::inverse(f.local);
    out.middle = out.toClip * glm::vec4(0.f, Policy::CENTRE_Y, 1.1f, 1.f);
    const auto* camera = LLViewerCamera::getInstance();
    const glm::mat3 turn(f.local);
    out.eye = glm::vec3(f.local * glm::vec4(glm::make_vec3(camera->getOrigin().mV), 1.f));
    out.right = glm::normalize(turn * -glm::make_vec3(camera->getLeftAxis().mV));
    out.up = glm::normalize(turn * glm::make_vec3(camera->getUpAxis().mV));
    // The light of the place stands where it stood in the mockup: a little to the left of the eye.
    const F32 angle = F32(f.facing) - .36f, c = std::cos(angle), s = std::sin(angle);
    const glm::vec3 key = glm::normalize(glm::vec3(.62f, .52f, .95f));
    out.key = glm::vec3(key.x * c - key.y * s, key.x * s + key.y * c, key.z);
    const F32 depth = llmax(out.middle.w, .05f);
    out.across = .5f * projection[0][0] * f.scale / depth;
    out.tall = .5f * projection[1][1] * f.scale / depth;
    out.time = F32(e.still ? Policy::STILL : now - e.born) + 40.f;
    out.colours = colours();
    for (int i = 0; i < 3; ++i) out.hot[i] = 1.f + (out.colours.glow[i] - 1.f) * .16f;
}

// Everything every part of one avatar's ring reads. A part that has no use for a value ignores it.
void shared(LLGLSLShader& program, const Entry& e, const View& v, bool echoes = false)
{
    const Frame& f = e.frame;
    const Policy::Moment& m = f.m;
    F32 centre[Policy::MAX_RINGS * 4], along[Policy::MAX_RINGS * 3], across[Policy::MAX_RINGS * 3],
        axis[Policy::MAX_RINGS * 3], head[Policy::MAX_RINGS * 4];
    for (int i = 0; i < Policy::MAX_RINGS; ++i)
    {
        const bool on = i < m.count;
        const Policy::Ring& ring = m.rings[i];
        for (int k = 0; k < 3; ++k)
        {
            centre[i * 4 + k] = on ? ring.c[k] : (k == 2 ? -9.f : 0.f);
            along[i * 3 + k] = on ? ring.u[k] : (k == 0 ? 1.f : 0.f);
            across[i * 3 + k] = on ? ring.v[k] : (k == 1 ? 1.f : 0.f);
            axis[i * 3 + k] = on ? ring.n[k] : (k == 2 ? 1.f : 0.f);
        }
        centre[i * 4 + 3] = on ? ring.radius : 0.f;
        head[i * 4] = on ? ring.head : 0.f;
        head[i * 4 + 1] = on ? ring.spin : 1.f;
        // The echoes are drawn on their own, whole, and throw no light then.
        head[i * 4 + 2] = on && !echoes ? Policy::lampOf(m, ring, 0.f) * f.fade : 0.f;
        head[i * 4 + 3] = on && (!echoes || ring.echo) ? ring.k * f.fade : 0.f;
    }
    program.uniform1f(U::uT, v.time);
    program.uniform1f(U::uBurst, echoes ? 0.f : m.burst);
    program.uniform1f(U::uSeed, m.seed);
    program.uniform3fv(U::uA, 1, v.colours.glow);
    program.uniform3fv(U::uB, 1, v.colours.second);
    program.uniform3fv(U::uHot, 1, v.hot);
    program.uniform3fv(U::uC1, 1, v.colours.split[0]);
    program.uniform3fv(U::uC2, 1, v.colours.split[1]);
    program.uniform4fv(U::uRc, Policy::MAX_RINGS, centre);
    program.uniform3fv(U::uRu, Policy::MAX_RINGS, along);
    program.uniform3fv(U::uRv, Policy::MAX_RINGS, across);
    program.uniform3fv(U::uRn, Policy::MAX_RINGS, axis);
    program.uniform4fv(U::uRh, Policy::MAX_RINGS, head);
    program.uniform1i(U::uLamps, m.count);
    program.uniform4f(U::uShow, Policy::MIDDLE, m.reveal, 0.f, m.early);
    program.uniform1f(U::uShowAll, 0.f);
    program.uniform1f(U::uDust, m.dust * f.fade);
    program.uniform1f(U::uEdge, m.edge);
    program.uniform1f(U::uBreak, echoes ? -1.f : m.broken);
    program.uniform1f(U::uDraw, echoes ? 1.01f : m.drawn * 1.001f);
    program.uniform1f(U::uGo, m.go);
    program.uniformMatrix4fv(U::uVP, 1, GL_FALSE, glm::value_ptr(v.toClip));
    program.uniformMatrix4fv(U::uLocal, 1, GL_FALSE, glm::value_ptr(f.local));
    program.uniform3fv(U::uEye, 1, glm::value_ptr(v.eye));
    program.uniform3fv(U::uRight, 1, glm::value_ptr(v.right));
    program.uniform3fv(U::uUp, 1, glm::value_ptr(v.up));
    program.uniform3fv(U::uSide, 1, glm::value_ptr(v.right));
    program.uniform3fv(U::uKeyDir, 1, glm::value_ptr(v.key));
    program.uniform1i(U::uWho, int(&e - state().entries.data()));
    program.uniform1f(U::uTall, 1.f);
    program.uniform1f(U::uNum, F32(llmax(m.main, 1)));
    program.bindTexture(LLShaderMgr::DEFERRED_LIGHT, &state().strip, false, LLTexUnit::TFO_POINT);
}

// The part of the screen that anything within reach of the avatar's middle can be on. False: all of it.
bool screenBox(const View& v, F32 scale, F32 reach, U32 width, U32 height, S32 box[4])
{
    const F32 depth = v.middle.w, nearest = depth - reach * scale;
    if (v.across <= 0.f || nearest < .25f * depth) return false;
    const F32 grow = depth / nearest; // what is nearer looks larger
    const F32 x = v.middle.x / depth * .5f + .5f, y = v.middle.y / depth * .5f + .5f;
    const F32 halfX = reach * v.across * grow, halfY = reach * v.tall * grow;
    const S32 x0 = llclamp(S32(std::floor((x - halfX) * F32(width))), 0, S32(width)),
              x1 = llclamp(S32(std::ceil((x + halfX) * F32(width))), 0, S32(width)),
              y0 = llclamp(S32(std::floor((y - halfY) * F32(height))), 0, S32(height)),
              y1 = llclamp(S32(std::ceil((y + halfY) * F32(height))), 0, S32(height));
    box[0] = x0; box[1] = y0; box[2] = x1 - x0; box[3] = y1 - y0;
    return true;
}

// What the ring lights, the ripple on the ground, and the bright edge the real avatar appears from.
void lamp(const Entry& e, const View& v)
{
    State& s = state();
    const Policy::Moment& m = e.frame.m;
    S32 box[4];
    const bool boxed = screenBox(v, e.frame.scale, 3.7f, s.width, s.height, box);
    if (boxed && (box[2] <= 0 || box[3] <= 0)) return;
    LLGLDepthTest depth(GL_FALSE, GL_FALSE);
    LLGLEnable blend(GL_BLEND);
    LLGLState scissor(GL_SCISSOR_TEST, boxed);
    if (boxed) glScissor(box[0], box[1], box[2], box[3]);
    gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE);
    LLGLSLShader& program = s.programs[LAMP];
    LLRenderTarget& scene = gPipeline.mRT->deferredScreen;
    program.bind();
    shared(program, e, v);
    program.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &scene, true, LLTexUnit::TFO_POINT);
    program.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &scene, false, LLTexUnit::TFO_POINT, 0);
    program.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &scene, false, LLTexUnit::TFO_POINT, 1);
    program.bindTexture(LLShaderMgr::NORMAL_MAP, &scene, false, LLTexUnit::TFO_POINT, 2);
    const glm::mat4 back = glm::inverse(v.toClip);
    const glm::mat4 turn(glm::mat3(e.frame.local) * glm::mat3(glm::inverse(get_current_modelview())));
    program.uniformMatrix4fv(U::uBack, 1, GL_FALSE, glm::value_ptr(back));
    program.uniformMatrix4fv(U::uTurn, 1, GL_FALSE, glm::value_ptr(turn));
    program.uniform1f(U::uWave, m.wave < 1.f ? m.wave : 0.f);
    program.uniform1f(U::uReach, e.skin || e.still ? 0.f : .75f * .75f);
    triangle();
    program.unbind();
}

// Worn shapes that show the skin picture this avatar is waiting for, or that a loading avatar is made of.
struct Worn
{
    std::vector<LLFace*> rigged, rigid, sliced;
};

bool ownShape()
{
    static LLCachedControl<bool> setting(gSavedSettings, "AeloLoadingRingRealShape", true);
    return setting();
}

// What a loading avatar wears, as far as it has arrived. Its mesh body, head, hair and clothes are
// its shape, so its glass is made of them and not of the plain body they hide. Only shapes that move
// with its bones: a loose prim may be an unseen helper, and its picture is not here yet to say so.
// `replaced` gets the parts of the plain body a mesh body stands in for, once nothing is still coming.
void wornShapes(LLVOAvatar& avatar, Worn& out, U8& replaced)
{
    out.rigged.clear();
    out.rigid.clear();
    out.sliced.clear();
    replaced = 0;
    if (avatar.getOverallAppearance() != LLVOAvatar::AOA_NORMAL) return; // shown simply: its glass stays simple too
    U8 stands = 0;
    bool coming = false;
    const U32 needs = LLVertexBuffer::MAP_VERTEX | LLVertexBuffer::MAP_NORMAL | LLVertexBuffer::MAP_TEXCOORD0 |
                      LLVertexBuffer::MAP_WEIGHT4;
    const auto add = [&](LLViewerObject* object)
    {
        if (!object || object->isDead() || object->isHUDAttachment() || object->getAvatar() != &avatar) return;
        LLDrawable* drawable = object->mDrawable.get();
        LLVOVolume* worn = drawable && !drawable->isDead() ? drawable->getVOVolume() : nullptr;
        if (!worn || !worn->isMesh() || drawable->isState(LLDrawable::FORCE_INVISIBLE)) return;
        LLVolume* shape = worn->getVolume();
        if (!shape || !shape->isMeshAssetLoaded()) { coming = true; return; }
        if (!worn->getSkinInfo())
        {
            if (!worn->isSkinInfoUnavaliable()) coming = true; // its bones are on their way
            return;
        }
        // A finer shape is on its way: the coarse one that came first is not its look.
        const S32 has = LLVolumeLODGroup::getVolumeDetailFromScale(shape->getDetail()), wanted = worn->getLOD();
        if (has < wanted && has < gMeshRepo.getActualMeshLOD(shape->getParams(), wanted)) { coming = true; return; }
        int hoped = 0, there = 0;
        const S32 count = drawable->getNumFaces();
        for (S32 i = 0; i < count; ++i)
        {
            LLFace* face = drawable->getFace(i);
            const LLTextureEntry* te = face ? face->getTextureEntry() : nullptr;
            if (!te || te->getColor().mV[VALPHA] < .02f) continue; // switched off, as the cut parts of a mesh body are
            ++hoped;
            LLVertexBuffer* buffer = face->getVertexBuffer();
            if (!buffer || !face->getGeomCount() || !face->getIndicesCount() || !face->isState(LLFace::RIGGED) ||
                !face->mSkinInfo || (buffer->getTypeMask() & needs) != needs) continue;
            ++there;
            if (out.rigged.size() < MAX_WORN) out.rigged.push_back(face);
            const LLUUID& picture = te->getID();
            if (picture == IMG_USE_BAKED_HEAD) stands |= 1;
            else if (picture == IMG_USE_BAKED_UPPER) stands |= 2;
            else if (picture == IMG_USE_BAKED_LOWER) stands |= 4;
        }
        if (hoped && !there) coming = true; // loaded, and not built yet
    };
    for (const auto& point : avatar.mAttachmentPoints)
    {
        if (!point.second) continue;
        for (const auto& item : point.second->mAttachedObjects)
        {
            if (item.isNull()) continue;
            add(item.get());
            for (const auto& child : item->getChildren()) add(child.get());
        }
    }
    // A part of the plain body goes only when all of what replaces it is here: never a hole in between.
    if (!coming) replaced = stands;
    // A glitch slices the largest shapes; the small ones only blink.
    out.sliced = out.rigged;
    if (out.sliced.size() > MAX_SLICED)
    {
        std::nth_element(out.sliced.begin(), out.sliced.begin() + std::ptrdiff_t(MAX_SLICED), out.sliced.end(),
                         [](const LLFace* a, const LLFace* b) { return a->getIndicesCount() > b->getIndicesCount(); });
        out.sliced.resize(MAX_SLICED);
        // Shapes of one worn thing lie together again: its bones are sent once.
        std::stable_sort(out.sliced.begin(), out.sliced.end(),
                         [](const LLFace* a, const LLFace* b) { return std::less<const LLMeshSkinInfo*>()(a->mSkinInfo, b->mSkinInfo); });
    }
}

void wornSkin(const Entry& e, LLVOAvatar& avatar, Worn& out)
{
    using namespace LLAvatarAppearanceDefines;
    out.rigged.clear();
    out.rigid.clear();
    for (U8 i = 0; i < BAKED_NUM_INDICES && i < 32; ++i)
    {
        if (!(e.bakes & (1u << i))) continue;
        LLViewerTexture* image = avatar.getBakedTexture(i);
        if (!image) continue;
        for (U32 channel : {U32(LLRender::DIFFUSE_MAP), U32(LLRender::BASECOLOR_MAP)})
        {
            const auto* faces = image->getFaceList(channel);
            const S32 count = image->getNumFaces(channel);
            for (S32 k = 0; faces && k < count && k < S32(faces->size()); ++k)
            {
                LLFace* face = (*faces)[k];
                const LLViewerObject* object = face ? face->getViewerObject() : nullptr;
                const LLDrawable* drawable = face ? face->getDrawable() : nullptr;
                if (!object || object->isDead() || !drawable || drawable->isDead() || !object->isAttachment() ||
                    object->isHUDAttachment() || object->getAvatar() != &avatar || !face->getVertexBuffer() ||
                    !face->getGeomCount() || !face->getIndicesCount()) continue;
                const bool skinned = face->isState(LLFace::RIGGED) && face->mSkinInfo;
                const U32 needs = LLVertexBuffer::MAP_VERTEX | LLVertexBuffer::MAP_NORMAL | LLVertexBuffer::MAP_TEXCOORD0 |
                                  (skinned ? U32(LLVertexBuffer::MAP_WEIGHT4) : 0u);
                if ((face->getVertexBuffer()->getTypeMask() & needs) != needs) continue;
                auto& list = skinned ? out.rigged : out.rigid;
                if (list.size() < 96 && std::find(list.begin(), list.end(), face) == list.end()) list.push_back(face);
            }
        }
    }
}

void drawFace(const LLFace& face)
{
    LLVertexBuffer* buffer = face.getVertexBuffer();
    buffer->setBuffer();
    buffer->drawRange(LLRender::TRIANGLES, face.getGeomIndex(), face.getGeomIndex() + face.getGeomCount() - 1,
                      face.getIndicesCount(), face.getIndicesStart());
}

// The body as dark glass, and the slices a glitch pushes aside.
void glass(Entry& e, const View& v)
{
    State& s = state();
    LLVOAvatar& avatar = *e.avatar;
    const Policy::Moment& m = e.frame.m;
    static Worn worn;
    worn.rigged.clear();
    worn.rigid.clear();
    worn.sliced.clear();
    U8 replaced = 0;
    if (e.skin) wornSkin(e, avatar, worn);
    else if (e.close && ownShape()) wornShapes(avatar, worn, replaced);
    if (!e.skin && e.shapeAt < 0. && !worn.rigged.empty()) e.shapeAt = double(m.t);
    F32 joints[JOINTS * 12];
    const int count = e.body.notNull() ? bodyJoints(e, avatar, joints) : 0;
    if (!count && worn.rigged.empty() && worn.rigid.empty()) return;
    // Skin on its way is sliced whole, as it always was.
    const std::vector<LLFace*>& sliced = e.skin ? worn.rigged : worn.sliced;

    static const F32 white[3] = {1.f, 1.f, 1.f};
    // One pass over every shape: the body and each slice, with both programs.
    const auto shapes = [&](int pass, const F32* tint, F32 split, int slabs)
    {
        for (int kind : {int(SKINNED), int(RIGID)})
        {
            const bool skinned = kind == SKINNED;
            if (skinned ? !count && worn.rigged.empty() : worn.rigid.empty()) continue;
            LLGLSLShader& program = s.programs[kind];
            program.bind();
            shared(program, e, v);
            program.uniform3fv(U::uCut, Policy::MAX_CUTS, m.cuts);
            program.uniform1f(U::uTop, e.skin ? 9.f : m.up);
            program.uniform1f(U::uOnly, e.skin ? 1.f : 0.f);
            program.uniform1f(U::uMask, 0.f);
            program.uniform1f(U::uShade, e.skin ? 0.f : 1.f);
            program.uniform3fv(U::uTint, 1, tint);
            program.uniform1f(U::uSplit, split);
            program.uniform1i(U::uPass, pass);
            for (int slab = 0; slab < slabs; ++slab)
            {
                program.uniform1i(U::uSlab, slab);
                if (skinned && count)
                {
                    program.uniform1f(U::uShade, e.skin ? 0.f : 1.f);
                    program.uniformMatrix3x4fv(LLViewerShaderMgr::AVATAR_MATRIX, count, GL_FALSE, joints);
                    e.body->setBuffer();
                    // The plain body, without the parts a mesh body that has arrived stands in for.
                    U32 from = 0;
                    for (int part = 0; part < 3; ++part)
                    {
                        const U32 end = llmin(e.partEnds[part], e.body->getNumIndices());
                        if (!(replaced & (1u << part)) && end > from)
                            e.body->drawRange(LLRender::TRIANGLES, 0, e.body->getNumVerts() - 1, end - from, from);
                        from = llmax(from, end);
                    }
                }
                if (skinned)
                {
                    // What it wears has its own shading: none is baked for it.
                    program.uniform1f(U::uShade, 0.f);
                    const LLMeshSkinInfo* sent = nullptr;
                    for (LLFace* face : slab ? sliced : worn.rigged)
                    {
                        if (face->mSkinInfo != sent)
                        {
                            sent = nullptr;
                            const auto& bones = avatar.updateSkinInfoMatrixPalette(face->mSkinInfo);
                            const U32 used = llmin(U32(bones.mMatrixPalette.size()), U32(JOINTS));
                            if (!used || bones.mGLMp.size() < used * 12) continue;
                            program.uniformMatrix3x4fv(LLViewerShaderMgr::AVATAR_MATRIX, used, GL_FALSE, bones.mGLMp.data());
                            sent = face->mSkinInfo;
                        }
                        drawFace(*face);
                    }
                }
                else
                {
                    for (LLFace* face : worn.rigid)
                    {
                        // The matrix the viewer itself draws this shape with.
                        const LLDrawable* drawable = face->getDrawable();
                        const LLMatrix4& model = drawable->isState(LLDrawable::ANIMATED_CHILD) ?
                            drawable->getWorldMatrix() : drawable->getRenderMatrix();
                        program.uniformMatrix4fv(U::uModel, 1, GL_FALSE, (const GLfloat*)model.mMatrix);
                        drawFace(*face);
                    }
                }
            }
            program.unbind();
        }
    };

    LLGLEnable offset(GL_POLYGON_OFFSET_FILL);
    if (!e.skin)
    {
        // Its own depth first, so the glass is one layer thick wherever you look through it.
        LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_LESS);
        LLGLDisable blend(GL_BLEND);
        glPolygonOffset(1.5f, 6.f);
        gGL.setColorMask(false, false);
        shapes(0, white, 0.f, m.slabs);
        gGL.setColorMask(true, true);
    }
    {
        LLGLDepthTest depth(GL_TRUE, GL_FALSE, GL_LEQUAL);
        LLGLEnable blend(GL_BLEND);
        gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
        // Skin that is on its way lies exactly on the avatar's own shapes: a little nearer wins.
        if (e.skin) glPolygonOffset(-1.f, -3.f);
        else glPolygonOffset(1.f, 2.f);
        shapes(1, white, 0.f, m.slabs);
        if (e.skin && m.reveal > 0.f && m.edge > 0.f)
        {
            // The bright edge the skin appears from, on the side that is there already.
            gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE);
            shapes(3, white, 0.f, 1);
        }
        if (m.burst > 0.f)
        {
            // Two coloured copies to either side: the glitch splits its colours.
            LLGLEnable cull(GL_CULL_FACE);
            gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE);
            if (!e.skin) glPolygonOffset(0.f, -5000.f); // in front of all that is near; skin stays behind the clothes
            for (int side = 0; side < 2; ++side)
            {
                const F32* colour = v.colours.split[side];
                const F32 tint[3] = {colour[0] * .42f, colour[1] * .42f, colour[2] * .42f};
                shapes(2, tint, side ? -.034f : .034f, m.slabs);
            }
        }
    }
    glPolygonOffset(0.f, 0.f);
}

// The ring, the light that hangs from it, and the bits round it.
void ring(const Entry& e, const View& v)
{
    State& s = state();
    const Policy::Moment& m = e.frame.m;
    if (!m.count) return;
    LLGLDepthTest depth(GL_TRUE, GL_FALSE, GL_LESS);
    LLGLEnable blend(GL_BLEND);
    gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    if (m.broken < 0.f && m.main > 0)
    {
        LLGLSLShader& veil = s.programs[VEIL];
        veil.bind();
        shared(veil, e, v);
        instances(GL_TRIANGLE_STRIP, 962, m.main);
        veil.unbind();
    }
    if (m.broken < 1.1f)
    {
        LLGLSLShader& strip = s.programs[STRIP];
        strip.bind();
        if (m.main > 0)
        {
            shared(strip, e, v);
            instances(GL_TRIANGLE_STRIP, 1442, m.main * 4);
        }
        if (m.count > m.main)
        {
            shared(strip, e, v, true);
            instances(GL_TRIANGLE_STRIP, 1442, m.count * 4);
        }
        strip.unbind();
    }
    LLGLSLShader& bits = s.programs[BITS];
    bits.bind();
    shared(bits, e, v);
    bits.uniform1f(U::uBreak, m.broken);
    if (m.broken < 0.f && !e.still && m.main > 0)
    {
        bits.uniform1i(U::uKind, 0);
        instances(GL_TRIANGLE_STRIP, 4, 110 * m.main);
    }
    bits.uniform1i(U::uKind, 1);
    instances(GL_TRIANGLE_STRIP, 4, 260);
    if (m.broken >= 0.f && !e.still)
    {
        bits.uniform1i(U::uKind, 2);
        instances(GL_TRIANGLE_STRIP, 4, 2600);
    }
    bits.unbind();
}

// ---------------------------------------------------------------- every frame

// Who has a ring now, the farthest first.
int gather(double now, std::array<Entry*, MAX_ENTRIES>& order)
{
    State& s = state();
    const auto* camera = LLViewerCamera::getInstance();
    const LLVector3 origin = camera->getOrigin();
    const F32 range = llmin(camera->getFar(), RANGE);
    static LLCachedControl<bool> skinRings(gSavedSettings, "AeloDissolveAppearance");
    for (LLCharacter* character : LLCharacter::sInstances)
    {
        LLVOAvatar& avatar = *static_cast<LLVOAvatar*>(character);
        if (!visible(avatar) || avatar.isInMuteList()) continue;
        if (avatar.getOverallAppearance() == LLVOAvatar::AOA_INVISIBLE ||
            (avatar.isSelf() && !gAgent.needsRenderAvatar())) continue;
        const LLVector3 at = avatar.getRenderPosition();
        const F32 distanceSquared = (at - origin).lengthSquared();
        if (!std::isfinite(distanceSquared) || distanceSquared > range * range) continue;
        if (!camera->sphereInFrustum(at, heightOf(avatar) * 1.3f)) continue;

        Entry* e = find(avatar.getID());
        const bool loaded = avatar.isFullyLoaded();
        if (!loaded)
        {
            // Back to loading after it had appeared: a ring of its own again.
            if (e && (e->skin || e->released)) { *e = Entry{}; e = nullptr; }
            if (!e) e = create(avatar.getID(), now, false);
        }
        else if (e && !e->skin && !e->released)
        {
            // It loaded while its ring was out of sight: there is nothing to finish.
            *e = Entry{};
            e = nullptr;
        }
        if (loaded && (!e || e->skin))
        {
            const U32 pending = skinRings() && distanceSquared <= BODY_RANGE * BODY_RANGE ? pendingSkin(avatar) : 0;
            if (!e && pending) e = create(avatar.getID(), now, true);
            if (e)
            {
                e->bakes |= pending;
                if (!pending && e->breakAt == Policy::NEVER)
                    e->breakAt = e->still ? now - e->born : Policy::breakTime(now - e->born);
            }
        }
        if (!e) continue;
        if (done(*e, now))
        {
            *e = Entry{};
            continue;
        }
        e->seen = now;
        e->avatar = &avatar;
        e->distance = std::sqrt(distanceSquared);
    }
    int count = 0;
    for (Entry& e : s.entries)
    {
        if (e.id.isNull()) continue;
        if (e.seen != now)
        {
            e.avatar = nullptr;
            if (now - e.seen > LOST) e = Entry{};
            continue;
        }
        order[count++] = &e;
    }
    std::sort(order.begin(), order.begin() + count, [](const Entry* a, const Entry* b) { return a->distance > b->distance; });
    return count;
}

// ---------------------------------------------------------------- the avatar's own clip

int showingIndex(const LLVOAvatar* avatar)
{
    const auto& showing = state().showing;
    for (std::size_t i = 0; i < showing.size(); ++i)
        if (showing[i].avatar == avatar) return int(i);
    return -1;
}

// Once a frame: who is appearing, how far each has got, and which matrices are their unrigged worn shapes'.
void refresh()
{
    State& s = state();
    const S32 frame = S32(LLFrameTimer::getFrameCount());
    if (frame == s.showingFrame) return;
    s.showingFrame = frame;
    s.showing.clear();
    s.matrices.clear();
    const double now = LLFrameTimer::getElapsedSeconds();
    for (Entry& e : s.entries)
    {
        if (!appearing(e, now)) continue;
        LLViewerObject* object = gObjectList.findObject(e.id);
        LLVOAvatar* avatar = object && !object->isDead() ? object->asAvatar() : nullptr;
        if (!avatar) continue;
        Frame frameNow;
        frameOf(e, *avatar, now, frameNow);
        // All of it is there: what reaches past the figure, wings or a tall hat, is no longer held back.
        if (frameNow.m.reveal > Policy::SHOWN) continue;
        Showing one;
        one.avatar = avatar;
        one.show[0] = Policy::MIDDLE; one.show[1] = frameNow.m.reveal; one.show[2] = frameNow.m.seed; one.show[3] = frameNow.m.early;
        one.local = frameNow.local;
        const int who = int(s.showing.size());
        s.showing.push_back(one);
        const auto add = [&](const LLViewerObject* worn)
        {
            const LLDrawable* drawable = worn && !worn->isDead() ? worn->mDrawable.get() : nullptr;
            if (!drawable || drawable->isDead()) return;
            s.matrices.emplace_back(&drawable->getRenderMatrix(), who);
            s.matrices.emplace_back(&drawable->getWorldMatrix(), who);
        };
        for (const auto& point : avatar->mAttachmentPoints)
        {
            if (!point.second) continue;
            for (const auto& worn : point.second->mAttachedObjects)
            {
                if (worn.isNull() || worn->isHUDAttachment()) continue;
                add(worn.get());
                for (const auto& child : worn->getChildren()) add(child.get());
            }
        }
    }
    std::sort(s.matrices.begin(), s.matrices.end());
}

// Before every draw while an avatar is appearing: the shader about to draw learns whose shape it is.
void beforeDraw()
{
    State& s = state();
    const LLVOAvatar* target = s.target;
    if (!s.scopes) s.target = nullptr;
    LLGLSLShader* shader = LLGLSLShader::sCurBoundShaderPtr;
    if (!shader) return;
    const int who = target && mainPass() ? showingIndex(target) + 1 : 0;
    Applied* record = nullptr;
    for (Applied& each : s.applied)
        if (each.shader == shader) { record = &each; break; }
    if (!record)
    {
        if (!who) return;
        s.applied.push_back({shader, 0, 0, -1, false});
        record = &s.applied.back();
    }
    if (record->program != shader->mProgramObject)
    {
        record->program = shader->mProgramObject;
        record->who = 0;
        record->has = shader->getUniformLocation(U::aeloShowOn) >= 0;
    }
    if (!record->has) return;
    const S32 frame = S32(LLFrameTimer::getFrameCount());
    if (record->who == who && (!who || record->frame == frame)) return;
    if (who)
    {
        if (s.eyeFrame != frame)
        {
            s.eyeFrame = frame;
            s.agentFromEye = glm::inverse(get_current_modelview());
        }
        const Showing& one = s.showing[who - 1];
        const glm::mat4 from = one.local * s.agentFromEye;
        shader->uniform4fv(U::aeloShow, 1, one.show);
        shader->uniformMatrix4fv(U::aeloShowFrom, 1, GL_FALSE, glm::value_ptr(from));
        shader->uniform1f(U::aeloShowOn, 1.f);
    }
    else shader->uniform1f(U::aeloShowOn, 0.f);
    record->who = who;
    record->frame = frame;
}

// Once a frame: is anybody appearing? When the last one is there, every shader shows everything again.
void settle(double now)
{
    State& s = state();
    int count = 0;
    for (const Entry& e : s.entries)
        if (appearing(e, now)) ++count;
    AeloLoadingReveal::sActive = count;
    if (count)
    {
        gAeloBeforeDraw = &beforeDraw;
        return;
    }
    if (!gAeloBeforeDraw) return;
    gAeloBeforeDraw = nullptr;
    s.target = nullptr;
    s.scopes = 0;
    LLGLSLShader* bound = LLGLSLShader::sCurBoundShaderPtr;
    for (const Applied& record : s.applied)
    {
        if (!record.who || !record.program || record.shader->mProgramObject != record.program) continue;
        record.shader->bind();
        record.shader->uniform1f(U::aeloShowOn, 0.f);
    }
    s.applied.clear();
    if (bound) bound->bind();
    else LLGLSLShader::unbind();
}
// The viewer keeps compiled programs from one run to the next and knows them by name, not by
// what the file says. What the file says goes into that name, so a changed ring shader is
// compiled again and never passed over for an old copy.
std::string shaderSourceKey()
{
    std::uint32_t key = 2166136261u;
    llifstream file(LLViewerShaderMgr::instance()->getShaderDirPrefix() + "1/interface/loadingring.glsl",
                    std::ios::in | std::ios::binary);
    for (char byte; file.get(byte);) key = (key ^ static_cast<unsigned char>(byte)) * 16777619u;
    return std::to_string(key);
}
} // namespace

void loadShader(int level)
{
    State& s = state();
    s.ready = false;
    s.applied.clear();
#if !LL_DARWIN
    if (!glDrawArraysInstanced) return;
#endif
    const std::string source = shaderSourceKey();
    for (int kind = STRIP; kind < KINDS; ++kind)
    {
        LLGLSLShader& program = s.programs[kind];
        program.mName = std::string("Aelo loading ring ") + KIND_NAMES[kind];
        program.mShaderFiles = {{"interface/loadingring.glsl", GL_VERTEX_SHADER},
                                {"interface/loadingring.glsl", GL_FRAGMENT_SHADER}};
        program.mShaderLevel = level;
        program.clearPermutations();
        program.addPermutation("RING_KIND", std::to_string(kind));
        program.addPermutation("RING_SOURCE", source);
        if (!program.createShader())
        {
            for (LLGLSLShader& each : s.programs) each.unload();
            return;
        }
    }
    s.ready = true;
}

bool active()
{
    return state().ready && chosen();
}

bool hold(const LLVOAvatar& avatar)
{
    State& s = state();
    if (!s.ready) return false;
    Entry* e = find(avatar.getID());
    const double now = LLFrameTimer::getElapsedSeconds();
    if (!e || e->skin || e->released || now - e->seen > .25) return false;
    const double t = now - e->born;
    if (e->still)
    {
        // Reduced motion: the avatar is there at once and the ring fades.
        e->breakAt = t;
        e->released = true;
        return false;
    }
    if (e->ready < 0.) e->ready = t;
    if (e->breakAt == Policy::NEVER)
    {
        // Its skin is nearly here too: one ring for both.
        if (t - e->ready < SKIN_WAIT && pendingSkin(const_cast<LLVOAvatar&>(avatar))) return true;
        e->breakAt = Policy::breakTime(t);
        // Its own shape has only just come together in the glass: it is seen for a moment first.
        if (e->shapeAt >= 0.) e->breakAt = llmax(e->breakAt, llmin(e->shapeAt, t) + SHAPE_SEEN);
    }
    if (t < e->breakAt - LEAD) return true;
    e->released = true;
    AeloLoadingReveal::sActive = llmax(AeloLoadingReveal::sActive, 1);
    gAeloBeforeDraw = &beforeDraw;
    return false;
}

bool render(LLRenderTarget& source, LLRenderTarget& target)
{
    State& s = state();
    const double now = LLFrameTimer::getElapsedSeconds();
    settle(now);
    std::array<Entry*, MAX_ENTRIES> order{};
    const int count = usable() ? gather(now, order) : 0;
    if (!count || !prepare(source.getWidth(), source.getHeight()))
    {
        // A few seconds with no ring anywhere: its buffers go back.
        if (s.quietSince < 0.) s.quietSince = now;
        else if (now - s.quietSince > 4. && s.layer) releaseTargets(false);
        return false;
    }
    s.quietSince = -1.;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_AVATAR;
    LL_PROFILE_GPU_ZONE("Aelo loading ring");

    const glm::mat4 view = get_current_modelview(), projection = get_current_projection();
    std::array<View, MAX_ENTRIES> views;
    for (int i = 0; i < count; ++i)
    {
        Entry& e = *order[i];
        frameOf(e, *e.avatar, now, e.frame);
        viewOf(e, now, view, projection, views[i]);
        // The glass body. One is shaped at a time, off the frame, so an arriving crowd never stalls the picture.
        if (e.job && e.job->done.load(std::memory_order_acquire)) finishBody(e);
        const bool wanted = i >= count - MAX_BODIES && e.distance <= BODY_RANGE && e.avatar->isBuilt();
        e.close = wanted;
        if (wanted && !e.job && !e.bodyFailed && (!s.shaping || s.shaping->done.load(std::memory_order_acquire)))
        {
            const S32 status = e.avatar->mLastRezzedStatus;
            const bool first = e.body.isNull() && (!e.skin || (e.bakes & 7u));
            const bool again = e.body.notNull() && !e.skin && e.shapeStatus <= 0 && status > 0; // its shape has arrived since
            if (first || again)
            {
                e.shapeStatus = status;
                if (!startBody(e, *e.avatar, e.frame.scale)) e.bodyFailed = e.body.isNull();
            }
        }
    }

    gGL.flush();
    LLVertexBuffer::unbind();
    LLGLDepthTest noDepth(GL_FALSE, GL_FALSE);
    LLGLDisable noBlend(GL_BLEND), noCull(GL_CULL_FACE), noScissor(GL_SCISSOR_TEST);
    gGL.setColorMask(true, true);

    // How bright the place is round each avatar: eased, and kept where the shaders read it.
    {
        const F32 ease = 1.f - std::exp(-F32(llclamp(now - s.lastFrame, 0., .25)) / .4f);
        s.lastFrame = now;
        LLGLEnable blend(GL_BLEND);
        gGL.blendFunc(LLRender::BF_SOURCE_ALPHA, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
        LLGLSLShader& program = s.programs[MEASURE];
        s.strip.bindTarget();
        program.bind();
        program.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source);
        for (int i = 0; i < count; ++i)
        {
            Entry& e = *order[i];
            const View& v = views[i];
            if (v.middle.w < .05f) continue;
            glViewport(GLint(&e - s.entries.data()), 0, 1, 1);
            program.uniform4f(U::uAt, v.middle.x / v.middle.w * .5f + .5f, v.middle.y / v.middle.w * .5f + .5f,
                              llmin(1.3f * v.across, .5f), llmin(1.5f * v.tall, .5f));
            program.uniform1f(U::uEase, e.fresh ? 1.f : ease);
            e.fresh = false;
            triangle();
        }
        program.unbind();
        s.strip.flush();
    }

    // The layer: the scene's depth under it, then each avatar's light, glass and ring.
    glBindFramebuffer(GL_FRAMEBUFFER, s.layer);
    glViewport(0, 0, s.width, s.height);
    {
        LLGLEnable smooth(GL_MULTISAMPLE);
        {
            LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_ALWAYS);
            glClearColor(0.f, 0.f, 0.f, 0.f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            gGL.setColorMask(false, false);
            LLGLSLShader& program = s.programs[DEPTH];
            program.bind();
            program.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gPipeline.mRT->deferredScreen, true, LLTexUnit::TFO_POINT);
            triangle();
            program.unbind();
            gGL.setColorMask(true, true);
        }
        for (int i = 0; i < count; ++i)
        {
            Entry& e = *order[i];
            const Policy::Moment& m = e.frame.m;
            if (i >= count - MAX_LAMPS && e.distance <= LAMP_RANGE) lamp(e, views[i]);
            const bool whole = m.reveal > Policy::SHOWN;
            const bool waiting = e.still ? e.breakAt == Policy::NEVER : e.skin || m.t > .1;
            if (!whole && waiting) glass(e, views[i]);
            ring(e, views[i]);
        }
    }
    LLVertexBuffer::unbind();

    // Its many samples become one picture.
    s.flat.bindTarget();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, s.layer);
    glBlitFramebuffer(0, 0, s.width, s.height, 0, 0, s.width, s.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    s.flat.flush();

    // The glow: six sizes down, and back up through them.
    {
        LLGLSLShader& down = s.programs[DOWN];
        down.bind();
        LLRenderTarget* from = &s.flat;
        for (int i = 0; i < BLOOM; ++i)
        {
            s.bloom[i].bindTarget();
            down.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, from);
            down.uniform2f(U::uPx, 1.f / F32(from->getWidth()), 1.f / F32(from->getHeight()));
            down.uniform1f(U::uFirst, i ? 0.f : 1.f);
            triangle();
            s.bloom[i].flush();
            from = &s.bloom[i];
        }
        down.unbind();
        LLGLEnable blend(GL_BLEND);
        gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE);
        LLGLSLShader& up = s.programs[UP];
        up.bind();
        up.uniform1f(U::uGain, .92f);
        for (int i = BLOOM - 1; i > 0; --i)
        {
            s.bloom[i - 1].bindTarget();
            up.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.bloom[i]);
            up.uniform2f(U::uPx, 1.f / F32(s.bloom[i].getWidth()), 1.f / F32(s.bloom[i].getHeight()));
            triangle();
            s.bloom[i - 1].flush();
        }
        up.unbind();
    }

    // Onto the finished picture. A glitching ring tears the rows of the picture beside it.
    {
        F32 tear[MAX_TEARS * 4] = {}, more[MAX_TEARS * 4] = {};
        int tears = 0;
        for (int i = count - 1; i >= 0 && tears < MAX_TEARS; --i)
        {
            const Entry& e = *order[i];
            const View& v = views[i];
            const Policy::Moment& m = e.frame.m;
            if (m.burst <= 0.f || !m.count) continue;
            // The rows tear beside the ring itself, wherever it is on the body.
            const glm::vec4 at = v.toClip * glm::vec4(m.rings[0].c[0], m.rings[0].c[1], m.rings[0].c[2], 1.f);
            if (at.w < .3f) continue;
            tear[tears * 4] = at.x / at.w * .5f + .5f;
            tear[tears * 4 + 1] = at.y / at.w * .5f + .5f;
            tear[tears * 4 + 2] = llmax(.5f * projection[0][0] * e.frame.scale / at.w, 1e-4f);
            tear[tears * 4 + 3] = llmax(.5f * projection[1][1] * e.frame.scale / at.w, 1e-4f);
            more[tears * 4] = m.seed;
            more[tears * 4 + 1] = m.burst;
            ++tears;
        }
        LLGLSLShader& program = s.programs[LAST];
        target.bindTarget();
        program.bind();
        program.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source);
        program.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &s.flat);
        program.bindTexture(LLShaderMgr::DEFERRED_BLOOM, &s.bloom[0]);
        program.bindTexture(LLShaderMgr::DEFERRED_LIGHT, &s.strip, false, LLTexUnit::TFO_POINT);
        program.uniform1f(U::uT, F32(std::fmod(now, 600.)));
        program.uniform1i(U::uWho, int(order[count - 1] - s.entries.data()));
        program.uniform4fv(U::uTear, MAX_TEARS, tear);
        program.uniform4fv(U::uTearMore, MAX_TEARS, more);
        program.uniform1i(U::uTears, tears);
        triangle();
        program.unbind();
        target.flush();
    }
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    LLVertexBuffer::unbind();
    for (int i = 0; i < count; ++i) order[i]->avatar = nullptr;
    return true;
}

void release()
{
    State& s = state();
    releaseTargets(true);
    s.shaping.reset();
    for (Entry& e : s.entries)
    {
        e.body = nullptr;
        e.job.reset();
        e.parts = 0;
        e.joints = 0;
        e.bodyFailed = false;
        e.fresh = true;
    }
}
} // namespace AeloLoadingRing

namespace AeloLoadingReveal
{
void target(const LLVOAvatar* avatar, const LLMatrix4* matrix)
{
    auto& s = AeloLoadingRing::state();
    if (s.scopes) return; // inside the avatar's own drawing
    s.target = nullptr;
    if (!avatar && !matrix) return;
    AeloLoadingRing::refresh();
    const LLVOAvatar* whose = nullptr;
    if (avatar)
    {
        // A rigged shape says whose it is.
        if (AeloLoadingRing::showingIndex(avatar) >= 0) whose = avatar;
    }
    else
    {
        // An unrigged worn shape is known by the matrix it is drawn with.
        const auto found = std::lower_bound(s.matrices.begin(), s.matrices.end(), std::make_pair(matrix, 0));
        if (found != s.matrices.end() && found->first == matrix) whose = s.showing[found->second].avatar;
    }
    if (!whose) return;
    // Loose vertices somebody else left go out first, untouched: the next draw is this avatar's.
    gGL.flush();
    s.target = whose;
}

void begin(const LLVOAvatar* avatar)
{
    auto& s = AeloLoadingRing::state();
    AeloLoadingRing::refresh();
    const bool showing = avatar && AeloLoadingRing::showingIndex(avatar) >= 0;
    // Loose vertices somebody else left go out first, untouched.
    if (showing && !s.scopes) gGL.flush();
    ++s.scopes;
    s.target = showing ? avatar : nullptr;
}

void end()
{
    auto& s = AeloLoadingRing::state();
    // What the avatar drew with its own vertices goes out while it is still the target.
    if (s.target) gGL.flush();
    s.scopes = llmax(s.scopes - 1, 0);
    if (!s.scopes) s.target = nullptr;
}
}
