/** Hair and jewelry animation for you and the Aelo users near you. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloaccessorymotion.h"

#include "llaeloappearance.h"
#include "llaelochainmodel.h"
#include "llaelohairstrands.h"
#include "llaelomotionshare.h"
#include "llaeloweather.h"
#include "llagent.h"
#include "lldrawable.h"
#include "llface.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "lljoint.h"
#include "llmodel.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewerjointattachment.h"
#include "llviewerobjectlist.h"
#include "llvoavatarself.h"
#include "llvolume.h"
#include "llvovolume.h"
#include "pipeline.h"
#include "workqueue.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <numeric>

namespace AeloAccessoryMotion
{
namespace
{
using AeloChain::Solver;
using AeloChain::Vec;
using AeloHang::Strand;
constexpr char setting[] = "AeloAccessoryMotionProfiles";
constexpr F32 reach = 25.f;              // metres from the camera
constexpr S32 mostPoints = 250000;       // in one item
constexpr S32 mostHairPoints = 400000;
constexpr F32 othersReach = 16.f;        // other people, closer than you
constexpr S32 othersPoints = 300000;     // moved for all of them together
constexpr S32 othersJobs = 2;            // hairs looked at at a time
const LLUUID& sampleID()
{
    static const LLUUID id("ce16a926-a403-470e-8427-4864620c4007");
    return id;
}

// A fitted mesh follows many bones at once. What each of them does to one
// part of it, from its vertex buffer to the axes of whatever carries the item.
struct Skin
{
    LLUUID object;
    std::vector<bool> used;              // by joint, as the mesh counts them
    std::vector<AeloHair::Frame> now;
    std::vector<Vec> down;               // where its bone points when standing: down
};
// The bones one step of a strand or a necklace follows, on average.
constexpr S32 mostFollowed = 6;
struct Track
{
    std::array<S32, mostFollowed> joint{};
    std::array<F32, mostFollowed> weight{};
};
// One point of a worn piece as it was fitted, in its vertex buffer's space.
struct Point
{
    Vec place, normal;
    F32 along = 0.f;                     // between this node and the next
    F32 front = 1.f;
    S32 node = 0;
};
// One face of one part. Its points in the vertex buffer are moved to the
// pose, and put back by an ordinary rebuild when motion ends.
struct Slot
{
    LLUUID object;                       // looked up each time, never held
    S32 face = 0;
    const LLVector4a* source = nullptr;
    S32 count = 0;
    std::array<S32, 4> probe{};
    std::array<Vec, 4> fitted{}, written{};
    U32 serial = 0;
    F64 asked = 0.;
};
struct Piece : Slot
{
    std::vector<Point> points;
    S32 skin = -1;                       // of a fitted mesh, into Worn::skins
    std::array<Track, AeloHang::nodes + 1> tracks;
    // A metre along each body axis, at each step.
    std::array<Vec, AeloHang::nodes + 1> left, up, forward;
};
// Whoever wears it, and the air around them.
struct Wearer
{
    LLVOAvatar& avatar;
    LLUUID id;
    bool self = false;
    LLVector3 windHair, windJewelry;
    F32 wet = 0.f;
};
struct Worn
{
    LLUUID wearer;
    LLUUID object;
    std::string bone;                    // of a fitted mesh
    std::size_t signature = 0;
    std::vector<Piece> pieces;
    AeloHang::Bounds bounds;
    LLVector3 top, bottom;               // of the hanging part, in body axes
    LLMatrix4 frame;                     // from the object to body axes, if it is not fitted
    std::vector<Skin> skins;
    AeloHang::Lies fitted, lies, held;   // its front when read, now, and in the space of the first piece
    Strand strand;
    AeloHang::Shape shape, next;
    std::array<F32, AeloHang::nodes + 1> depth{}, deep{}; // how far forward it hangs at each step, now and when read
    F32 half = 0.f;                      // and how far to each side
    AeloHang::Body body;                 // this frame, as fitted
    AeloHang::Layer layer;
    U32 serial = 1;
    F64 last = 0.;
    bool rigged = false;
    bool seen = false;
    bool moved = false;                  // next holds a new pose
};

// Hair: every point follows the strand it belongs to.
struct HairPoint
{
    F32 place[4], normal[4];
    S32 bone = -1;                       // the step of its strand, -1 stays still
    F32 along = 0.f;                     // between this step and the next
    S32 shared = -1;
};
struct HairPiece : Slot
{
    std::vector<HairPoint> points;
    std::size_t first = 0;               // in the mesh that was looked at
    AeloHair::Frame to, back;            // buffer to body axes and back, if it is not fitted
    std::vector<S32> lines;              // the strands it uses
    S32 skin = -1;                       // of a fitted mesh, into Locks::skins
    std::vector<LLVector4> weights;      // only until its strands are known
    std::vector<Track> tracks;           // every step of every strand it uses
};
struct Job                               // finding the strands, off the main thread
{
    AeloHair::Mesh mesh;
    AeloHair::Rig rig;
    std::atomic<bool> stop{false}, done{false};
};
struct Locks
{
    LLUUID wearer;
    LLUUID object;
    std::string bone;
    std::size_t signature = 0;
    std::shared_ptr<Job> job;
    std::vector<HairPiece> pieces, waiting;
    AeloHair::Rig rig;                   // without its hooks, which the pieces hold
    AeloHair::Sim sim;
    std::vector<AeloHair::Frame> bones;  // of the guides
    std::vector<Skin> skins, skinsWaiting;
    // Every step of every strand: where it is this frame when nothing pulls,
    // and for a fitted mesh what it follows.
    struct Holds { S32 piece = -1, slot = 0; };
    std::vector<Vec> rest, bind, hang, guideRest, guideHang;
    std::vector<Holds> holds;            // one for each strand
    std::string problem;
    LLVector3 at, speed;                 // of the head
    LLQuaternion turn;
    LLVector3 shownAt;                   // including what the window does
    LLQuaternion shownTurn;
    LLVector3 headAt;                    // where it is drawn
    LLQuaternion headTurn;
    F64 last = 0.;
    U32 serial = 1;
    bool started = false, atRest = true, ready = false, seen = false;

    Locks() = default;
    Locks(const Locks&) = delete;
    Locks& operator=(const Locks&) = delete;
    ~Locks() { if (job) job->stop = true; }
};
struct State
{
    LLUUID account;
    std::map<LLUUID, Profile> saved, drafts; // drafts win while the window is open
    // Yours by inventory item, other people's by the object in world.
    std::map<LLUUID, Worn> worn;
    std::map<LLUUID, Locks> hair;
    struct Held { LLVector3 at; LLQuaternion turn; bool moving = false; };
    std::map<LLUUID, Held> others;       // people moving now
    Strand sample;
    F64 sampled = 0.;
    Frames frames;
    Play moves;                          // what the window does to the wearer
    int gem = -1;
    bool drawing = false, nudged = false;
    struct Grabbed
    {
        LLUUID id;
        bool hair = false;
        S32 node = -1;
        F32 depth = 0.f;                 // metres from the camera
        LLVector3 start, to;
    } grab;

    const Profile* lookup(const LLUUID& id) const
    {
        const auto trying = drafts.find(id);
        if (trying != drafts.end()) return &trying->second;
        const auto found = saved.find(id);
        return found == saved.end() ? nullptr : &found->second;
    }
};
State state;

Profile sanitize(Profile value)
{
    auto clamp = [](F32 x, F32 low, F32 high, F32 normal)
    {
        return std::isfinite(x) ? std::clamp(x, low, high) : normal;
    };
    value.settings.grams = clamp(value.settings.grams, 5.f, 80.f, 36.f);
    value.settings.flexibility = clamp(value.settings.flexibility, 0.f, 100.f, 64.f);
    value.settings.damping = clamp(value.settings.damping, 0.f, 100.f, 32.f);
    value.clearance = clamp(value.clearance, -6.f, 12.f, 0.f);
    value.hold = clamp(value.hold, 0.f, 70.f, 15.f);
    value.speed = clamp(value.speed, 50.f, 200.f, usualSpeed);
    value.gem = std::clamp(value.gem, 0, 2);
    auto& hair = value.strands;
    if (hair.kind < 0 || hair.kind >= AeloHair::kinds) hair.kind = -1;
    const auto& usual = AeloHair::nature(AeloHair::Kind(llmax(0, hair.kind))).usual;
    hair.hold = clamp(hair.hold, 0.f, 100.f, usual.hold);
    hair.weight = clamp(hair.weight, 0.f, 100.f, usual.weight);
    hair.flex = clamp(hair.flex, 0.f, 100.f, usual.flex);
    hair.settle = clamp(hair.settle, 0.f, 100.f, usual.settle);
    hair.wind = clamp(hair.wind, 0.f, 100.f, usual.wind);
    return value;
}

void syncAccount()
{
    if (state.account == gAgent.getID()) return;
    state.account = gAgent.getID();
    state.worn.clear();
    state.hair.clear();
    state.others.clear();
    state.saved.clear();
    state.drafts.clear();
    state.grab = {};
    state.gem = -1;
    if (state.account.isNull()) return;
    const LLSD table = gSavedPerAccountSettings.getLLSD(setting);
    for (auto it = table.beginMap(); it != table.endMap(); ++it)
    {
        LLUUID id;
        const auto& row = it->second;
        if (!id.set(it->first, false) || id.isNull() || !row.isMap() || !row.has("enabled")) continue;
        state.saved[id] = fromRow(row);
    }
}

template<class Fn> void eachAttachment(LLVOAvatar& avatar, Fn&& visit)
{
    const bool self = avatar.isSelf();
    for (const auto& entry : avatar.mAttachmentPoints)
    {
        LLViewerJointAttachment* point = entry.second;
        if (!point || point->getIsHUDAttachment()) continue;
        for (const auto& root : point->mAttachedObjects)
        {
            if (!root || root->isDead()) continue;
            const LLUUID& id = self ? root->getAttachmentItemID() : root->getID();
            if (id.notNull()) visit(*root.get(), id, *point);
        }
    }
}
template<class Fn> void eachAttachment(Fn&& visit)
{
    if (isAgentAvatarValid()) eachAttachment(*gAgentAvatarp, visit);
}

Vec vec(const LLVector3& p) { return {p.mV[0], p.mV[1], p.mV[2]}; }
Vec vec(const F32* p) { return {p[0], p[1], p[2]}; }
LLVector3 vector3(Vec p) { return LLVector3(p.x, p.y, p.z); }
LLVector3 unit(LLVector3 value, const LLVector3& fallback)
{
    return value.normalize() > .00001f ? value : fallback;
}
Vec cross(Vec a, Vec b) { return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x}; }
bool same(Vec a, Vec b)
{
    return std::abs(a.x-b.x) < 2.e-5f && std::abs(a.y-b.y) < 2.e-5f && std::abs(a.z-b.z) < 2.e-5f;
}

bool startsWith(const std::string& name, const char* start) { return name.rfind(start, 0) == 0; }
bool onArm(const std::string& joint)
{
    for (const char* part : {"mShoulder", "mElbow", "mWrist", "mHand"}) if (startsWith(joint, part)) return true;
    return false;
}
bool onChest(const std::string& joint)
{
    for (const char* part : {"mChest", "mNeck", "mTorso", "mSpine", "mCollar"}) if (startsWith(joint, part)) return true;
    return false;
}

// Fitted meshes are mostly held by the soft parts of the body. The bone that
// each of those comes down to.
std::string carrierOf(const std::string& joint)
{
    static const std::pair<const char*, const char*> table[] = {
        {"HEAD", "mHead"}, {"mFace", "mHead"}, {"mSkull", "mHead"}, {"mEye", "mHead"}, {"NECK", "mNeck"},
        {"CHEST", "mChest"}, {"LEFT_PEC", "mChest"}, {"RIGHT_PEC", "mChest"}, {"UPPER_BACK", "mChest"},
        {"L_CLAVICLE", "mChest"}, {"R_CLAVICLE", "mChest"}, {"mCollar", "mChest"}, {"mSpine3", "mChest"}, {"mSpine4", "mChest"},
        {"BELLY", "mTorso"}, {"LOWER_BACK", "mTorso"}, {"LEFT_HANDLE", "mTorso"}, {"RIGHT_HANDLE", "mTorso"}, {"mSpine", "mTorso"},
        {"PELVIS", "mPelvis"}, {"BUTT", "mPelvis"}, {"mGroin", "mPelvis"},
        {"L_UPPER_ARM", "mShoulderLeft"}, {"R_UPPER_ARM", "mShoulderRight"}, {"L_LOWER_ARM", "mElbowLeft"}, {"R_LOWER_ARM", "mElbowRight"},
        {"L_HAND", "mWristLeft"}, {"R_HAND", "mWristRight"}, {"L_UPPER_LEG", "mHipLeft"}, {"R_UPPER_LEG", "mHipRight"},
        {"L_LOWER_LEG", "mKneeLeft"}, {"R_LOWER_LEG", "mKneeRight"}, {"L_FOOT", "mAnkleLeft"}, {"R_FOOT", "mAnkleRight"}};
    for (const auto& [start, bone] : table) if (startsWith(joint, start)) return bone;
    return startsWith(joint, "m") ? joint : std::string();
}
bool fits(const LLVOVolume& part)
{
    const auto* skin = part.getSkinInfo();
    return skin && !skin->mJointNames.empty() && skin->mInvBindMatrix.size() >= skin->mJointNames.size();
}
// Visits the joints one point follows. Its four numbers hold a joint and a share each.
template<class Fn> void eachWeight(const F32* packed, S32 joints, Fn&& visit)
{
    for (S32 k = 0; k < 4; ++k)
    {
        if (!(packed[k] > 0.f) || packed[k] >= 1000.f) continue;
        const F32 joint = std::floor(packed[k]);
        visit(llmin(S32(joint), joints - 1), packed[k] - joint);
    }
}
// The bone that carries most of a fitted mesh, from a sample of its points.
std::string mainBone(const LLVOVolume& part)
{
    const auto* volume = part.getVolume();
    if (!volume || !fits(part)) return {};
    const auto& names = part.getSkinInfo()->mJointNames;
    std::vector<F32> tally(names.size());
    for (S32 f = 0; f < volume->getNumVolumeFaces(); ++f)
    {
        const auto& face = volume->getVolumeFace(f);
        if (!face.mWeights) continue;
        const S32 step = llmax(1, face.mNumVertices / 64);
        for (S32 i = 0; i < face.mNumVertices; i += step)
            eachWeight(face.mWeights[i].getF32ptr(), S32(names.size()), [&](S32 joint, F32 share) { tally[joint] += share; });
    }
    std::map<std::string, F32> bones;
    F32 all = 0.f;
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        const std::string bone = carrierOf(names[i]);
        if (bone.empty() || tally[i] <= 0.f) continue;
        bones[bone] += tally[i];
        all += tally[i];
    }
    // Round the neck and down the chest: the chest is what it lies on.
    if (const auto chest = bones.find("mChest"); chest != bones.end() && chest->second > all * .2f)
    {
        chest->second += bones["mNeck"];
        bones.erase("mNeck");
    }
    std::string best = "mChest";
    F32 most = 0.f;
    for (const auto& entry : bones) if (entry.second > most) { most = entry.second; best = entry.first; }
    return best;
}

// Whatever carries an item, without the size of the bone.
struct Carrier
{
    LLVector3 at;
    LLQuaternion turn;
};
// Viewer axes are forward, left, up. Hair counts left, up, forward.
Vec toHair(const LLVector3& v) { return {v.mV[1], v.mV[2], v.mV[0]}; }
LLVector3 fromHair(const Vec& v) { return LLVector3(v.z, v.x, v.y); }
AeloHair::Frame hairFrame(const LLMatrix4& m)
{
    const auto row = [&m](S32 k) { return toHair(LLVector3(m.mMatrix[k][0], m.mMatrix[k][1], m.mMatrix[k][2])); };
    return {row(0), row(1), row(2), row(3)};
}

AeloHair::Ball ball(const LLVector3& at, const LLQuaternion& turn, const LLVector3& size)
{
    AeloHair::Ball result;
    result.centre = toHair(at);
    result.x = toHair(LLVector3::y_axis * turn);
    result.y = toHair(LLVector3::z_axis * turn);
    result.z = toHair(LLVector3::x_axis * turn);
    result.radius = {llmax(.01f, size.mV[1]), llmax(.01f, size.mV[2]), llmax(.01f, size.mV[0])};
    return result;
}
void add(AeloHair::Frame& sum, const AeloHair::Frame& one, F32 share)
{
    sum.x = sum.x + one.x * share;
    sum.y = sum.y + one.y * share;
    sum.z = sum.z + one.z * share;
    sum.o = sum.o + one.o * share;
}
const AeloHair::Frame nothing{{0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}};
// What the bones do to a fitted mesh this frame, the way it is drawn.
bool follow(LLVOAvatar& avatar, const LLVOVolume& part, const Carrier& carrier, Skin& skin)
{
    if (!fits(part)) return false;
    const auto& info = *part.getSkinInfo();
    const std::size_t count = info.mJointNames.size();
    if (skin.used.size() != count) skin.used.assign(count, true);
    skin.now.resize(count);
    skin.down.resize(count);
    const LLQuaternion back = ~carrier.turn;
    const AeloHair::Frame home{toHair(LLVector3::y_axis * back), toHair(LLVector3::z_axis * back), toHair(LLVector3::x_axis * back),
                               toHair(carrier.at * back) * -1.f};
    for (std::size_t j = 0; j < count; ++j)
    {
        if (!skin.used[j]) continue;
        const F32* m = info.mInvBindMatrix[j].getF32ptr();
        const AeloHair::Frame bind{vec(m), vec(m + 4), vec(m + 8), vec(m + 12)};
        auto* joint = avatar.getJoint(info.mJointNames[j]);
        if (!joint) return false;
        skin.now[j] = home.after(hairFrame(joint->getWorldMatrix()).after(bind));
        // A soft part is tilted on its bone, and the bone is not.
        auto* bone = !startsWith(joint->getName(), "m") && joint->getParent() ? joint->getParent() : joint;
        skin.down[j] = toHair(LLVector3::z_axis * bone->getWorldRotation() * back) * -1.f;
        if (!AeloHair::whole(skin.now[j].o) || !AeloHair::whole(skin.now[j].x) || !AeloHair::whole(skin.down[j])) return false;
    }
    return true;
}
// The same for one point, and for one step of a strand.
AeloHair::Frame posed(const Skin& skin, const F32* packed)
{
    AeloHair::Frame sum = nothing, result = nothing;
    F32 all = 0.f;
    eachWeight(packed, S32(skin.now.size()), [&](S32 joint, F32 share) { add(sum, skin.now[joint], share); all += share; });
    if (all < 1.e-4f) return skin.now.front();
    add(result, sum, 1.f / all);
    return result;
}
AeloHair::Frame posed(const Skin& skin, const Track& track)
{
    AeloHair::Frame sum = nothing;
    for (S32 k = 0; k < mostFollowed && track.weight[k] > 0.f; ++k) add(sum, skin.now[track.joint[k]], track.weight[k]);
    return sum;
}
// Averages the joints that the points round each step follow. Steps that no
// point is near go along with the next one that has some.
std::vector<Track> tracksOf(const std::vector<F32>& tally, S32 joints, S32 steps)
{
    std::vector<Track> result(joints ? tally.size() / joints : 0);
    std::vector<S32> order(joints);
    for (std::size_t t = 0; t < result.size(); ++t)
    {
        const S32 line = S32(t) / steps * steps, at = S32(t) - line;
        const F32* row = nullptr;
        for (S32 away = 0; away < steps && !row; ++away)
            for (const S32 step : {at - away, at + away})
            {
                if (row || step < 0 || step >= steps) continue;
                const F32* tries = &tally[std::size_t(line + step) * joints];
                if (std::any_of(tries, tries + joints, [](F32 v) { return v > 0.f; })) row = tries;
            }
        auto& track = result[t];
        if (!row) { track.weight[0] = 1.f; continue; }
        for (S32 j = 0; j < joints; ++j) order[j] = j;
        const S32 most = llmin(joints, mostFollowed);
        std::partial_sort(order.begin(), order.begin() + most, order.end(), [row](S32 a, S32 b) { return row[a] != row[b] ? row[a] > row[b] : a < b; });
        F32 all = 0.f;
        for (S32 k = 0; k < most; ++k) all += row[order[k]];
        for (S32 k = 0; k < most; ++k) { track.joint[k] = order[k]; track.weight[k] = row[order[k]] / all; }
    }
    return result;
}
// Only the bones that are followed are worth asking for every frame.
template<class Pieces> void keepUsed(std::vector<Skin>& skins, const Pieces& pieces)
{
    for (auto& skin : skins) skin.used.assign(skin.used.size(), false);
    for (const auto& piece : pieces)
        if (piece.skin >= 0)
            for (const auto& track : piece.tracks)
                for (S32 k = 0; k < mostFollowed; ++k) if (track.weight[k] > 0.f) skins[piece.skin].used[track.joint[k]] = true;
}
bool followAll(std::vector<Skin>& skins, LLVOAvatar& avatar, const Carrier& carrier)
{
    for (auto& skin : skins)
    {
        const auto* part = dynamic_cast<LLVOVolume*>(gObjectList.findObject(skin.object));
        if (!part || part->isDead() || !follow(avatar, *part, carrier, skin)) return false;
    }
    return true;
}

bool visibleFace(const LLVOVolume& part, S32 face)
{
    static const LLUUID clear("8dcd4a48-2d37-4909-9f78-f7a9eb4ef903");
    const auto* entry = part.getTE(U8(face));
    return entry && entry->getColor().mV[3] > .01f && entry->getID() != clear;
}

// What an item is made of and what it hangs from.
struct Look
{
    const char* problem = nullptr;       // why it cannot swing
    LLJoint* joint = nullptr;
    std::string bone;
    bool rigged = false;
    std::vector<LLVOVolume*> parts;
};
Look look(LLVOAvatar& avatar, LLViewerObject& root, LLViewerJointAttachment& point, const std::string& known = {}, S32 most = mostPoints)
{
    Look result;
    auto& parts = result.parts;
    bool loading = false;
    S32 points = 0;
    const auto visit = [&](LLViewerObject* object)
    {
        auto* part = dynamic_cast<LLVOVolume*>(object);
        if (!part || part->isDead()) return;
        if (part->isAnimatedObject()) { result.problem = "This item already moves by itself."; return; }
        if (part->isFlexible()) return;
        const auto* volume = part->getVolume();
        if (!volume || !part->mDrawable || (part->isMesh() && !volume->isMeshAssetLoaded())) { loading = true; return; }
        bool shown = false;
        for (S32 f = 0; f < volume->getNumVolumeFaces(); ++f)
            if (visibleFace(*part, f)) { shown = true; points += volume->getVolumeFace(f).mNumVertices; }
        if (!shown) return;
        parts.push_back(part);
        result.rigged |= part->isRiggedMesh();
    };
    visit(&root);
    for (const auto& child : root.getChildren()) visit(child.get());
    if (result.problem) return result;
    if (parts.empty())
    {
        result.problem = loading ? "Still loading. Try again in a moment." : "Nothing in this item can swing.";
        return result;
    }
    if (points > most) { result.problem = "This item is too detailed to swing smoothly."; return result; }
    const auto drop = [&parts](auto&& unfit) { parts.erase(std::remove_if(parts.begin(), parts.end(), unfit), parts.end()); };
    if (result.rigged)
    {
        // An unrigged prim beside a fitted mesh is only its handle.
        drop([](LLVOVolume* part) { return !part->isRiggedMesh(); });
        drop([](LLVOVolume* part) { return !fits(*part); });
        result.bone = known.empty() && !parts.empty() ? mainBone(*parts.front()) : known;
        result.joint = result.bone.empty() ? nullptr : avatar.getJoint(result.bone);
    }
    else result.joint = point.getParent();
    if (!result.joint || parts.empty()) result.problem = "Still being fitted. Try again in a moment.";
    else if (onArm(result.joint->getName())) result.problem = "Stays still: arms and hands are not supported.";
    return result;
}

// How an attachment is turned on the bone that carries it.
LLQuaternion fittedTurn(const LLViewerObject& root, LLViewerJointAttachment& point)
{
    return root.mDrawable->getRotation() * point.getRotation();
}
// What tells one fitting of an item from another: for an attachment how it is
// turned, for a fitted mesh what it was made for. Not how the wearer stands.
LLMatrix4 markFrame(const Look& item, const LLMatrix4& fitted)
{
    if (!item.rigged) return fitted;
    LLMatrix4 result;
    std::copy_n(item.parts.front()->getSkinInfo()->mInvBindMatrix.front().getF32ptr(), 16, &result.mMatrix[0][0]);
    return result;
}
// The rows of the inverse: how far to go for a metre along each axis.
bool axes(const LLMatrix4& m, Vec& forward, Vec& left, Vec& up)
{
    const Vec a = vec(m.mMatrix[0]), b = vec(m.mMatrix[1]), c = vec(m.mMatrix[2]);
    const Vec bc = cross(b, c), ca = cross(c, a), ab = cross(a, b);
    const F32 size = AeloHang::dot(a, bc);
    if (!std::isfinite(size) || std::abs(size) < 1.e-12f) return false;
    const F32 s = 1.f / size;
    forward = Vec{bc.x, ca.x, ab.x} * s;
    left = Vec{bc.y, ca.y, ab.y} * s;
    up = Vec{bc.z, ca.z, ab.z} * s;
    return true;
}

// Changes when any part gets a new shape, size, place or level of detail.
std::size_t signature(const Look& item, const LLMatrix4& frame, F32 hold)
{
    std::size_t hash = 1469598103934665603ull;
    const auto mix = [&hash](std::size_t value) { hash = (hash ^ value) * 1099511628211ull; };
    const auto matrix = [&](const LLMatrix4& m)
    {
        for (const auto& row : m.mMatrix)
            for (const F32 value : row) mix(std::isfinite(value) ? std::size_t(S64(std::llround(value * 5000.f))) : 0);
    };
    mix(std::size_t(hold * 10.f));
    matrix(frame);
    for (const auto* part : item.parts)
    {
        mix(std::size_t(part->getLocalID()));
        const auto* volume = part->getVolume();
        for (S32 f = 0; f < volume->getNumVolumeFaces(); ++f)
        {
            const auto& face = volume->getVolumeFace(f);
            mix(reinterpret_cast<std::size_t>(face.mPositions));
            mix(std::size_t(face.mNumVertices) * 2 + (visibleFace(*part, f) ? 1 : 0));
        }
        if (!item.rigged) matrix(part->getRelativeXform());
    }
    return hash;
}

// Where the front of a necklace is this frame, and how far a metre along each
// axis is at every step in the space of its own points.
void settle(Worn& worn)
{
    constexpr S32 steps = AeloHang::nodes + 1;
    for (auto& piece : worn.pieces)
    {
        if (piece.skin < 0) continue;
        for (S32 i = 0; i < steps; ++i)
        {
            AeloHair::Frame back;
            if (!posed(worn.skins[piece.skin], piece.tracks[i]).inverse(back)) continue;
            piece.left[i] = back.x;
            piece.up[i] = back.y;
            piece.forward[i] = back.z;
        }
    }
    if (worn.pieces.empty() || worn.pieces.front().skin < 0) return;
    const auto& first = worn.pieces.front();
    for (S32 i = 0; i < steps; ++i)
    {
        const auto frame = posed(worn.skins[first.skin], first.tracks[i]);
        worn.lies.left[i] = frame.at(worn.held.left[i]);
        worn.lies.right[i] = frame.at(worn.held.right[i]);
        worn.depth[i] = worn.deep[i] + (worn.lies.left[i].z + worn.lies.right[i].z - worn.fitted.left[i].z - worn.fitted.right[i].z) * .5f;
    }
}

// Reads the item as fitted and works out how every point hangs.
bool build(Worn& worn, LLVOAvatar& avatar, const Look& item, const Carrier& carrier, const LLQuaternion& fitted, F32 hold)
{
    auto& pieces = worn.pieces;
    worn.skins.clear();
    LLVector3 low(F32_MAX, F32_MAX, F32_MAX), high(-F32_MAX, -F32_MAX, -F32_MAX);
    const LLMatrix4 frame(fitted);
    const auto trunk = [](const std::string& bone) { return bone == "mChest" || bone == "mNeck" || bone == "mTorso"; };
    std::vector<std::vector<Vec>> bodies;    // every point in body axes
    std::vector<const LLVector4a*> weights;
    for (auto* part : item.parts)
    {
        LLMatrix4 place = part->getRelativeXform();
        Piece piece;
        piece.object = part->getID();
        if (item.rigged)
        {
            // A bracelet in the same set stays on its arm.
            const std::string bone = mainBone(*part);
            if (bone != item.bone && !(trunk(bone) && trunk(item.bone))) continue;
            std::copy_n(part->getSkinInfo()->mBindShapeMatrix.getF32ptr(), 16, &place.mMatrix[0][0]);
            Skin skin;
            skin.object = part->getID();
            if (!follow(avatar, *part, carrier, skin)) continue;
            piece.skin = S32(worn.skins.size());
            worn.skins.push_back(std::move(skin));
        }
        Vec nx, ny, nz, forward, left, up; // the inverse, for normals
        if (!axes(place, nx, ny, nz) || !axes(frame, forward, left, up)) continue;
        piece.forward.fill(forward);
        piece.left.fill(left);
        piece.up.fill(up);
        const auto* volume = part->getVolume();
        const S32 faces = llmin(part->mDrawable->getNumFaces(), volume->getNumVolumeFaces());
        for (S32 f = 0; f < faces; ++f)
        {
            const auto& face = volume->getVolumeFace(f);
            if (!visibleFace(*part, f) || !face.mPositions || face.mNumVertices <= 0 || (piece.skin >= 0 && !face.mWeights)) continue;
            piece.face = f;
            piece.source = face.mPositions;
            piece.count = face.mNumVertices;
            piece.points.assign(face.mNumVertices, {});
            std::vector<Vec> body(face.mNumVertices);
            for (S32 i = 0; i < face.mNumVertices; ++i)
            {
                auto& at = piece.points[i];
                const LLVector3 local = LLVector3(face.mPositions[i].getF32ptr()) * place;
                at.place = vec(local);
                if (face.mNormals)
                {
                    const Vec n = vec(face.mNormals[i].getF32ptr());
                    at.normal = {AeloHang::dot(nx, n), AeloHang::dot(ny, n), AeloHang::dot(nz, n)};
                }
                body[i] = piece.skin >= 0 ? posed(worn.skins[piece.skin], face.mWeights[i].getF32ptr()).at(at.place) : toHair(local * frame);
                if (!local.isFinite() || !AeloHang::whole(body[i])) { pieces.clear(); return false; }
                const LLVector3 on = fromHair(body[i]);
                for (S32 k = 0; k < 3; ++k)
                {
                    low.mV[k] = llmin(low.mV[k], on.mV[k]);
                    high.mV[k] = llmax(high.mV[k], on.mV[k]);
                }
            }
            pieces.push_back(piece);
            bodies.push_back(std::move(body));
            weights.push_back(face.mWeights);
        }
    }
    if (pieces.empty() || (high - low).length() > .8f || high.mV[2] - low.mV[2] < .004f)
    {
        pieces.clear();
        return false;
    }
    auto& bounds = worn.bounds;
    bounds.back = low.mV[0];
    bounds.front = high.mV[0];
    bounds.bottom = low.mV[2];
    bounds.top = high.mV[2];
    bounds.pinned = hold * .01f;
    // People also wear necklaces on spare points such as an ear. Anything as
    // wide as a collar lies on the body.
    bounds.chest = onChest(item.joint->getName())
                || (high.mV[1] - low.mV[1] > .1f && high.mV[2] - low.mV[2] > .08f);
    const F32 x = (low.mV[0] + high.mV[0]) * .5f, y = (low.mV[1] + high.mV[1]) * .5f;
    worn.half = (high.mV[1] - low.mV[1]) * .5f;
    constexpr S32 steps = AeloHang::nodes + 1;
    std::array<std::array<Vec, steps>, 2> sides{};
    std::array<std::array<F32, steps>, 2> found{};
    for (std::size_t p = 0; p < pieces.size(); ++p)
    {
        auto& piece = pieces[p];
        const S32 joints = piece.skin >= 0 ? S32(worn.skins[piece.skin].now.size()) : 0;
        std::vector<F32> tally(std::size_t(steps) * joints);
        S32 lowest = 0;
        F32 most = -1.f;
        const S32 last = S32(piece.points.size()) - 1;
        for (S32 i = 0; i <= last; ++i)
        {
            auto& at = piece.points[i];
            const Vec& body = bodies[p][i];
            const auto hung = bounds.hold(body.y, body.z);
            at.node = llmin(S32(hung.at), AeloHang::nodes - 1);
            at.along = hung.at - F32(at.node);
            at.front = hung.front;
            const S32 step = S32(hung.at + .5f);
            if (hung.front > .5f)
            {
                const std::size_t side = body.x < y ? 1 : 0;
                sides[side][step] = sides[side][step] + body;
                found[side][step] += 1.f;
            }
            if (joints)
                eachWeight(weights[p][i].getF32ptr(), joints, [&](S32 joint, F32 share)
                {
                    tally[std::size_t(step) * joints + joint] += share * (hung.front + .02f);
                });
            if (hung.at > most) { most = hung.at; lowest = i; }
        }
        if (joints)
        {
            const auto tracks = tracksOf(tally, joints, steps);
            std::copy_n(tracks.begin(), steps, piece.tracks.begin());
        }
        piece.probe = {lowest, 0, last / 2, last};
        for (S32 i = 0; i < 4; ++i) piece.fitted[i] = piece.written[i] = piece.points[piece.probe[i]].place;
    }
    keepUsed(worn.skins, pieces);
    // Where its front hangs, for the body under it and what is worn over it.
    std::array<Vec, 2> before{{{y + worn.half, bounds.start(), high.mV[0]}, {y - worn.half, bounds.start(), high.mV[0]}}};
    for (S32 i = 0; i < steps; ++i)
    {
        for (std::size_t side = 0; side < 2; ++side)
        {
            const std::size_t other = found[side][i] > 0.f ? side : 1 - side;
            if (found[other][i] > 0.f) before[side] = sides[other][i] * (1.f / found[other][i]);
        }
        worn.fitted.left[i] = before[0];
        worn.fitted.right[i] = before[1];
        worn.depth[i] = worn.deep[i] = (before[0].z + before[1].z) * .5f;
    }
    worn.lies = worn.held = worn.fitted;
    if (const auto& first = pieces.front(); first.skin >= 0)
        for (S32 i = 0; i < steps; ++i)
        {
            AeloHair::Frame back;
            if (!posed(worn.skins[first.skin], first.tracks[i]).inverse(back)) { pieces.clear(); return false; }
            worn.held.left[i] = back.at(worn.fitted.left[i]);
            worn.held.right[i] = back.at(worn.fitted.right[i]);
        }
    worn.top.set(x, y, bounds.start());
    worn.bottom.set(x, y, bounds.bottom);
    worn.frame = frame;
    worn.strand.setFit({bounds.hanging(), bounds.chest});
    return true;
}

// Finds one face in its vertex buffer. Only lets points be written over that
// are still as they were fitted or as this last left them, so a buffer that
// the viewer is rebuilding or has handed to something else is never touched.
struct Place
{
    U8* places = nullptr;
    U8* normals = nullptr;
    const U8* now = nullptr;
    Vec read(S32 index) const
    {
        F32 at[3];
        std::memcpy(at, now + sizeof(LLVector4a) * index, sizeof(at));
        return vec(at);
    }
};
bool locate(Slot& piece, U32 serial, bool resting, Place& out)
{
    auto* part = gObjectList.findObject(piece.object);
    if (!part || part->isDead() || !part->mDrawable || part->mDrawable->isDead()) return false;
    const auto* volume = part->getVolume();
    auto* drawable = part->mDrawable.get();
    if (!volume || piece.face >= volume->getNumVolumeFaces() || piece.face >= drawable->getNumFaces()) return false;
    const S32 count = piece.count;
    const auto& shape = volume->getVolumeFace(piece.face);
    if (shape.mPositions != piece.source || shape.mNumVertices != count) return false;
    const auto* face = drawable->getFace(piece.face);
    auto* buffer = face ? face->getVertexBuffer() : nullptr;
    if (!buffer || !buffer->getMappedData() || S32(face->getGeomCount()) < count
        || U32(face->getGeomIndex()) + U32(count) > buffer->getNumVerts()) return false;

    out.now = buffer->getMappedData() + buffer->getOffset(LLVertexBuffer::TYPE_VERTEX) + sizeof(LLVector4a) * face->getGeomIndex();
    bool ours = true, fitted = true;
    for (S32 i = 0; i < 4; ++i)
    {
        const Vec at = out.read(piece.probe[i]);
        ours = ours && same(at, piece.written[i]);
        fitted = fitted && same(at, piece.fitted[i]);
    }
    if (!ours && !fitted)
    {
        // Between rebuilds. If it stays that way, ask for a fresh one.
        const F64 time = LLFrameTimer::getTotalSeconds();
        if (piece.asked == 0.) piece.asked = time + 1.;
        else if (time > piece.asked)
        {
            piece.asked = time + 3.;
            gPipeline.markRebuild(drawable, LLDrawable::REBUILD_ALL);
            part->dirtySpatialGroup();
        }
        return false;
    }
    piece.asked = 0.;
    if (ours && piece.serial == serial) return false;
    piece.serial = serial;
    if (fitted && resting)
    {
        piece.written = piece.fitted;
        return false;
    }
    out.places = buffer->mapVertexBuffer(LLVertexBuffer::TYPE_VERTEX, face->getGeomIndex(), count);
    out.normals = buffer->hasDataType(LLVertexBuffer::TYPE_NORMAL)
        ? buffer->mapVertexBuffer(LLVertexBuffer::TYPE_NORMAL, face->getGeomIndex(), count) : nullptr;
    return out.places != nullptr;
}

// Moves one face to the pose.
bool place(Piece& piece, const Worn& worn)
{
    Place out;
    if (!locate(piece, worn.serial, worn.shape.most == 0.f, out)) return false;
    constexpr U32 stride = sizeof(LLVector4a);

    // The pose in this buffer's own space: what every point does, and what
    // only the points on the front do.
    constexpr S32 line = AeloHang::nodes + 1;
    std::array<Vec, line> all, front, turn, lift;
    for (S32 i = 0; i < line; ++i)
    {
        const F32 size = llmax(1.e-6f, AeloHang::length(piece.left[i]));
        const Vec left = piece.left[i] * (1.f / size), forward = piece.forward[i] * (1.f / size);
        const Vec at = worn.shape.offset[i], slope = worn.shape.slope[i];
        all[i] = piece.left[i] * at.x + piece.up[i] * at.y;
        front[i] = piece.forward[i] * at.z;
        turn[i] = forward * slope.x;
        lift[i] = left * -slope.z;
    }
    U8* places = out.places;
    U8* normals = out.normals;
    for (const auto& point : piece.points)
    {
        // The fourth number of a place is the point's texture: leave it.
        const S32 i = point.node;
        const Vec to = point.place + AeloHang::mix(all[i], all[i+1], point.along)
                     + AeloHang::mix(front[i], front[i+1], point.along) * point.front;
        const F32 at[3] = {to.x, to.y, to.z};
        std::memcpy(places, at, sizeof(at));
        places += stride;
        if (!normals) continue;
        const Vec bend = AeloHang::mix(turn[i], turn[i+1], point.along)
                       + AeloHang::mix(lift[i], lift[i+1], point.along) * point.front;
        const Vec normal = point.normal + cross(bend, point.normal);
        const F32 n[3] = {normal.x, normal.y, normal.z};
        std::memcpy(normals, n, sizeof(n));
        normals += stride;
    }
    for (S32 i = 0; i < 4; ++i) piece.written[i] = out.read(piece.probe[i]);
    return true;
}

// The same for hair. A rope keeps its thickness: its points turn with it.
bool place(HairPiece& piece, const Locks& worn)
{
    Place out;
    if (worn.bones.empty() || !locate(piece, worn.serial, worn.atRest, out)) return false;
    constexpr U32 stride = sizeof(LLVector4a);
    // Every step of the strands it uses, in this buffer's own space.
    struct Bone { F32 m[4][4]; };
    static std::vector<Bone> bones;
    static std::vector<Vec> shifts;
    bones.resize(worn.rest.size());
    shifts.resize(worn.rest.size());
    const auto& now = worn.sim.points();
    const auto& rest = worn.sim.rest();
    for (std::size_t slot = 0; slot < piece.lines.size(); ++slot)
        for (S32 n = 0; n < AeloHair::nodes; ++n)
        {
            const S32 line = piece.lines[slot], i = line * AeloHair::nodes + n, guide = worn.rig.lines[line].guide * AeloHair::nodes + n;
            // A strand bends like its guide, round its own place. A fitted
            // mesh is bent before the bones move it, so undo those first.
            auto to = piece.to, back = piece.back;
            if (piece.skin >= 0)
            {
                to = posed(worn.skins[piece.skin], piece.tracks[slot * AeloHair::nodes + n]);
                if (!to.inverse(back)) to = back = {};
            }
            const Vec shift = now[guide] - rest[guide];
            const auto frame = back.after(AeloHair::ride(worn.bones[guide], shift, worn.rest[i]).after(to));
            const Vec columns[4] = {frame.x, frame.y, frame.z, frame.o};
            for (S32 k = 0; k < 4; ++k)
            {
                auto* at = bones[i].m[k];
                at[0] = columns[k].x;
                at[1] = columns[k].y;
                at[2] = columns[k].z;
                at[3] = 0.f;
            }
            shifts[i] = back.turn(shift);
        }
    for (std::size_t p = 0; p < piece.points.size(); ++p)
    {
        const auto& point = piece.points[p];
        if (point.bone < 0) continue;
        // The fourth number of a place is the point's texture: leave it.
        U8* at = out.places + stride * p;
        if (point.shared >= 0)
        {
            // A solid piece only shifts: its points are far from any one strand.
            const auto& shared = worn.rig.shared[point.shared];
            const S32 step = point.bone % AeloHair::nodes;
            Vec to{point.place[0], point.place[1], point.place[2]};
            for (S32 k = 0; k < AeloHair::mostPulls; ++k)
            {
                const S32 bone = S32(shared.line[k]) * AeloHair::nodes + step;
                to = to + AeloHair::mix(shifts[bone], shifts[bone + 1], point.along) * shared.weight[k];
            }
            const F32 result[3] = {to.x, to.y, to.z};
            std::memcpy(at, result, sizeof(result));
            continue;
        }
        LLVector4a axis[4], part;
        for (S32 k = 0; k < 4; ++k)
        {
            LLVector4a from, to;
            from.loadua(bones[point.bone].m[k]);
            to.loadua(bones[point.bone + 1].m[k]);
            axis[k].setLerp(from, to, point.along);
        }
        LLVector4a result = axis[3];
        for (S32 k = 0; k < 3; ++k) { part = axis[k]; part.mul(point.place[k]); result.add(part); }
        std::memcpy(at, result.getF32ptr(), sizeof(F32) * 3);
        if (!out.normals) continue;
        result.clear();
        for (S32 k = 0; k < 3; ++k) { part = axis[k]; part.mul(point.normal[k]); result.add(part); }
        std::memcpy(out.normals + stride * p, result.getF32ptr(), sizeof(F32) * 3);
    }
    for (S32 i = 0; i < 4; ++i) piece.written[i] = out.read(piece.probe[i]);
    return true;
}

// The viewer's own rebuild puts every point back exactly as fitted.
template<class Pieces> void retire(Pieces& pieces)
{
    LLUUID done;
    for (const auto& piece : pieces)
    {
        if (piece.object == done) continue;
        done = piece.object;
        auto* part = gObjectList.findObject(piece.object);
        if (!part || part->isDead() || !part->mDrawable || part->mDrawable->isDead()) continue;
        gPipeline.markRebuild(part->mDrawable, LLDrawable::REBUILD_ALL);
        part->dirtySpatialGroup();
    }
    pieces.clear();
}

bool still() { return AeloAppearance::tokens.reduceMotion; }

bool chosen(const char* name) { return gSavedSettings.getBOOL(name); }

// One frame of a hanging line. The window can shake the wearer's shoulders,
// pull on the lowest point and nudge it.
void swing(Strand& strand, F64& last, const LLUUID& id, const Profile& p, AeloHang::Body body, F32 length, const LLVector3& breeze)
{
    const F64 now = LLFrameTimer::getTotalSeconds();
    const F32 seconds = F32(llclamp(now - last, 0., 10.));
    last = now;
    Vec target;
    const bool shown = state.drafts.count(id) != 0, held = shown && state.grab.id == id && !state.grab.hair;
    if (held)
    {
        // The whole drag, as if it had hold of the lowest point.
        const Vec drag = vec(state.grab.to - state.grab.start);
        target = {llclamp(AeloHang::dot(drag, body.left), -.42f * length, .42f * length), 0.f,
                  llclamp(AeloHang::dot(drag, body.forward), 0.f, .4f * length)};
        target.z = llmax(target.z, .12f * std::abs(target.x));
    }
    if (shown)
    {
        const auto& moves = state.moves;
        const Vec shift = body.left * (moves.side + moves.turn * .09f) + body.up * moves.up;
        body.top = body.top + shift;
        body.bottom = body.bottom + shift + body.left * (moves.lean * length);
    }
    Vec air;
    if (!breeze.isExactlyZero())
    {
        const Vec wind = vec(breeze);
        air = AeloHang::blown({AeloHang::dot(wind, body.left), 0.f, AeloHang::dot(wind, body.forward)}, p.settings.grams);
    }
    strand.step(seconds, body, p.settings, held ? &target : nullptr, air, p.speed * .01f);
    if (shown && state.nudged)
    {
        static F32 way = 1.f;
        strand.nudge(way * .7f);
        way = -way;
    }
}

bool changed(const AeloHang::Shape& a, const AeloHang::Shape& b)
{
    if ((a.most == 0.f) != (b.most == 0.f)) return true;
    for (S32 i = 1; i <= AeloHang::nodes; ++i)
        if (AeloHang::length(a.offset[i] - b.offset[i]) > 1.2e-4f) return true;
    return false;
}

// The parts of the body that hair and jewelry rest on as the wearer stands now,
// seen from whatever carries them. Their sizes come from the wearer's sliders.
std::vector<AeloHair::Ball> body(LLVOAvatar& avatar, const Carrier& carrier, bool limbs)
{
    std::vector<AeloHair::Ball> result;
    const LLQuaternion back = ~carrier.turn;
    const auto visit = [&](const char* name, bool limb)
    {
        auto* part = avatar.getJoint(name);
        if (!part || !part->getWorldPosition().isFinite()) return;
        result.push_back(ball((part->getWorldPosition() - carrier.at) * back, part->getWorldRotation() * back, part->getScale()));
        result.back().limb = limb;
    };
    for (const char* name : {"HEAD", "NECK", "CHEST", "UPPER_BACK", "LEFT_PEC", "RIGHT_PEC", "L_CLAVICLE", "R_CLAVICLE",
                             "LOWER_BACK", "BELLY", "PELVIS", "BUTT"}) visit(name, false);
    if (limbs)
        for (const char* name : {"L_UPPER_ARM", "R_UPPER_ARM", "L_LOWER_ARM", "R_LOWER_ARM", "L_HAND", "R_HAND",
                                 "L_UPPER_LEG", "R_UPPER_LEG"}) visit(name, true);
    return result;
}

void hang(const Wearer& who, LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment& point, const Profile& p, bool snapshot)
{
    if (!root.mDrawable || root.mDrawable->isDead()) return;
    auto& worn = state.worn[id];
    worn.wearer = who.id;
    const bool known = worn.object == root.getID();
    const auto item = look(who.avatar, root, point, known ? worn.bone : std::string());
    worn.seen = !item.problem || known; // Keep what there is while detail loads.
    if (item.problem) return;
    const LLQuaternion fitted = fittedTurn(root, point);
    if (!known)
    {
        worn.pieces.clear();
        worn.object = root.getID();
        worn.signature = 0;
        worn.strand.reset({});
    }
    worn.bone = item.bone;
    worn.rigged = item.rigged;
    // Turned like the bone that carries it. A fitted mesh is measured from
    // that bone, an attachment from its own root.
    const Carrier carrier = item.rigged ? Carrier{item.joint->getWorldPosition(), item.joint->getWorldRotation()}
                                        : Carrier{root.mDrawable->getWorldPosition(), ~fitted * root.mDrawable->getWorldRotation()};
    if (!carrier.at.isFinite() || !carrier.turn.isFinite()) return;
    const auto mark = signature(item, markFrame(item, LLMatrix4(fitted)), p.hold);
    if (mark != worn.signature)
    {
        worn.signature = mark;
        std::vector<Piece> before;
        before.swap(worn.pieces);
        build(worn, who.avatar, item, carrier, fitted, p.hold);
        ++worn.serial;
        // Remember how the same points were left, to recognise them.
        for (auto& piece : worn.pieces)
            for (const auto& old : before)
                if (old.object == piece.object && old.source == piece.source && old.points.size() == piece.points.size())
                {
                    piece.probe = old.probe;
                    piece.written = old.written;
                    break;
                }
    }
    if (worn.pieces.empty()) return;

    if (!followAll(worn.skins, who.avatar, carrier)) return;
    settle(worn);
    // A fitted mesh moves with every breath: its two ends go along.
    const auto gone = [&worn](S32 i)
    {
        return fromHair((worn.lies.left[i] + worn.lies.right[i] - worn.fitted.left[i] - worn.fitted.right[i]) * .5f);
    };
    const LLQuaternion& turn = carrier.turn;
    const LLVector3 top = (worn.top + gone(0)) * turn + carrier.at, bottom = (worn.bottom + gone(AeloHang::nodes)) * turn + carrier.at;
    if (!top.isFinite() || !bottom.isFinite()) return;
    if (dist_vec(top, LLViewerCamera::getInstance()->getOrigin()) > reach) return;
    const F32 length = worn.bounds.hanging();
    worn.body = {vec(top), vec(bottom), vec(LLVector3::y_axis * turn), vec(LLVector3::z_axis * turn), vec(LLVector3::x_axis * turn)};
    if (still())
    {
        worn.strand.reset({length, worn.bounds.chest});
        worn.last = 0.;
    }
    else if (!snapshot) swing(worn.strand, worn.last, id, p, worn.body, length, who.windJewelry);
    worn.next = worn.strand.shape(p.clearance * .01f);
    if (worn.next.most > 0.f)
    {
        auto lies = worn.lies;
        for (S32 i = 0; i <= AeloHang::nodes; ++i)
        {
            // Set closer to the body by hand, it may go closer.
            const F32 closer = llmin(0.f, p.clearance * .01f) * F32(i) / F32(AeloHang::nodes);
            lies.left[i].z += closer;
            lies.right[i].z += closer;
        }
        AeloHang::cushion(worn.next, lies, body(who.avatar, carrier, false));
    }
    worn.moved = true;
    // Its front line, measured on the chest like everything else worn there.
    auto* chest = who.avatar.getJoint("mChest");
    if (!chest) return;
    const LLQuaternion upright = ~chest->getWorldRotation();
    for (S32 i = 0; i <= AeloHang::nodes; ++i)
    {
        const LLVector3 at(worn.depth[i], worn.top.mV[1], worn.bounds.start() - length * F32(i) / F32(AeloHang::nodes));
        const LLVector3 on = (at * turn + carrier.at - chest->getWorldPosition()) * upright;
        worn.layer.depth[i] = on.mV[0];
        worn.layer.height[i] = on.mV[2];
    }
}

// Necklaces worn together rest on each other. The gap is in millimetres.
void layer(const LLUUID& wearer, F32 gap)
{
    static std::vector<AeloHang::Layer> layers;
    layers.clear();
    if (!still() && gap >= 0.f)
    {
        for (auto& entry : state.worn)
        {
            auto& worn = entry.second;
            if (worn.wearer != wearer || !worn.moved || !worn.bounds.chest || worn.pieces.empty()) continue;
            layers.push_back(worn.layer);
            layers.back().shape = &worn.next;
        }
        AeloHang::apart(layers, std::isfinite(gap) ? llmin(gap, 6.f) * .001f : .002f);
    }
    for (auto& entry : state.worn)
    {
        auto& worn = entry.second;
        if (worn.wearer != wearer || !worn.moved) continue;
        // Bent on a body that moves, it is bent anew every frame.
        if (!changed(worn.next, worn.shape) && (worn.skins.empty() || worn.shape.most == 0.f)) continue;
        worn.shape = worn.next;
        ++worn.serial;
    }
}

// ---- Hair -----------------------------------------------------------------

// Reads hair as fitted and sends it off to find its strands.
void study(LLVOAvatar& avatar, Locks& worn, const Look& item, const Carrier& carrier, const LLMatrix4& placed, const std::string& name)
{
    if (worn.job) worn.job->stop = true;
    auto job = std::make_shared<Job>();
    worn.job.reset();
    worn.waiting.clear();
    worn.skinsWaiting.clear();
    worn.problem.clear();
    auto& mesh = job->mesh;
    const auto parts = body(avatar, carrier, false);
    if (!parts.empty()) mesh.head = parts.front();
    mesh.name = name;
    LLVector3 low(F32_MAX, F32_MAX, F32_MAX), high(-F32_MAX, -F32_MAX, -F32_MAX);
    for (auto* part : item.parts)
    {
        LLMatrix4 place = part->getRelativeXform();
        if (item.rigged) std::copy_n(part->getSkinInfo()->mBindShapeMatrix.getF32ptr(), 16, &place.mMatrix[0][0]);
        Vec nx, ny, nz; // the inverse, for normals
        HairPiece piece;
        piece.object = part->getID();
        if (item.rigged)
        {
            Skin skin;
            skin.object = part->getID();
            if (!follow(avatar, *part, carrier, skin)) continue;
            piece.skin = S32(worn.skinsWaiting.size());
            worn.skinsWaiting.push_back(std::move(skin));
        }
        else piece.to = hairFrame(placed);
        if (!axes(place, nx, ny, nz) || !piece.to.inverse(piece.back)) continue;
        const auto* volume = part->getVolume();
        const S32 faces = llmin(part->mDrawable->getNumFaces(), volume->getNumVolumeFaces());
        for (S32 f = 0; f < faces; ++f)
        {
            const auto& face = volume->getVolumeFace(f);
            if (!visibleFace(*part, f) || !face.mPositions || face.mNumVertices <= 0 || (piece.skin >= 0 && !face.mWeights)) continue;
            piece.weights.clear();
            piece.face = f;
            piece.source = face.mPositions;
            piece.count = face.mNumVertices;
            piece.first = mesh.points.size();
            piece.points.assign(face.mNumVertices, {});
            for (S32 i = 0; i < face.mNumVertices; ++i)
            {
                auto& at = piece.points[i];
                const LLVector3 local = LLVector3(face.mPositions[i].getF32ptr()) * place;
                if (!local.isFinite()) { worn.waiting.clear(); return; }
                Vec normal;
                if (face.mNormals)
                {
                    const Vec n = vec(face.mNormals[i].getF32ptr());
                    normal = {AeloHang::dot(nx, n), AeloHang::dot(ny, n), AeloHang::dot(nz, n)};
                }
                for (S32 k = 0; k < 3; ++k) at.place[k] = local.mV[k];
                at.normal[0] = normal.x;
                at.normal[1] = normal.y;
                at.normal[2] = normal.z;
                auto to = piece.to;
                if (piece.skin >= 0)
                {
                    const F32* packed = face.mWeights[i].getF32ptr();
                    to = posed(worn.skinsWaiting[piece.skin], packed);
                    piece.weights.emplace_back(packed[0], packed[1], packed[2], packed[3]);
                }
                mesh.points.push_back(to.at(vec(local)));
                mesh.normals.push_back(to.turn(normal));
                if (!AeloHair::whole(mesh.points.back())) { worn.waiting.clear(); return; }
                const LLVector3 body = fromHair(mesh.points.back());
                for (S32 k = 0; k < 3; ++k)
                {
                    low.mV[k] = llmin(low.mV[k], body.mV[k]);
                    high.mV[k] = llmax(high.mV[k], body.mV[k]);
                }
            }
            if (face.mIndices)
                for (S32 i = 0; i < face.mNumIndices; ++i) mesh.triangles.push_back(U32(piece.first) + face.mIndices[i]);
            worn.waiting.push_back(piece);
        }
    }
    if (worn.waiting.empty() || (high - low).length() > 2.2f)
    {
        worn.problem = worn.waiting.empty() ? "Still being fitted. Try again in a moment." : "This is too large to move as hair.";
        worn.waiting.clear();
        return;
    }
    worn.job = job;
    const auto find = [job]
    {
        if (!job->stop) job->rig = AeloHair::findStrands(job->mesh, &job->stop);
        job->mesh = {};
        job->done = true;
    };
    const auto worker = LL::WorkQueue::getInstance("General");
    if (!worker || !worker->post(find)) find();
}

// The strands are known: hook every point onto its own.
void hook(Locks& worn)
{
    if (!worn.job || !worn.job->done) return;
    const auto job = worn.job;
    worn.job.reset();
    const auto& rig = job->rig;
    const std::vector<HairPiece> before = std::move(worn.pieces);
    worn.pieces.clear();
    if (rig.hooks.empty()) worn.waiting.clear();
    worn.holds.assign(rig.lines.size(), {});
    std::vector<F32> heaviest(rig.lines.size(), 0.f);
    for (auto& piece : worn.waiting)
    {
        std::vector<S32> slot(rig.lines.size(), -1);
        const S32 joints = piece.skin >= 0 ? S32(worn.skinsWaiting[piece.skin].now.size()) : 0;
        std::vector<F32> tally;              // for each step of each strand, every joint
        const auto holds = [&](S32 line, S32 step, F32 along, S32 i, F32 share)
        {
            if (slot[line] < 0)
            {
                slot[line] = S32(piece.lines.size());
                piece.lines.push_back(line);
                tally.resize(piece.lines.size() * AeloHair::nodes * joints);
            }
            if (!joints) return;
            const std::size_t at = std::size_t(slot[line] * AeloHair::nodes + step) * joints;
            eachWeight(piece.weights[i].mV, joints, [&](S32 joint, F32 much)
            {
                tally[at + joint] += much * share * (1.f - along);
                tally[at + joints + joint] += much * share * along;
            });
        };
        S32 lowest = -1;
        F32 most = -1.f;
        for (S32 i = 0; i < piece.count; ++i)
        {
            const auto& hook = rig.hooks[piece.first + i];
            auto& at = piece.points[i];
            if (hook.line < 0) continue;
            const S32 step = llclamp(S32(hook.along), 0, AeloHair::nodes - 2);
            at.bone = hook.line * AeloHair::nodes + step;
            at.along = hook.along - F32(step);
            at.shared = hook.shared;
            if (hook.shared < 0) holds(hook.line, step, at.along, i, 1.f);
            else
                for (S32 k = 0; k < AeloHair::mostPulls; ++k)
                    holds(rig.shared[hook.shared].line[k], step, at.along, i, rig.shared[hook.shared].weight[k]);
            if (hook.along > most) { most = hook.along; lowest = i; }
        }
        if (lowest < 0) continue; // All of it lies on the head.
        if (joints)
        {
            piece.tracks = tracksOf(tally, joints, AeloHair::nodes);
            // A strand is measured on the part that has most of it.
            for (std::size_t s = 0; s < piece.lines.size(); ++s)
            {
                const auto from = tally.begin() + s * AeloHair::nodes * joints;
                const F32 much = std::accumulate(from, from + AeloHair::nodes * joints, 0.f);
                F32& best = heaviest[piece.lines[s]];
                if (much <= best) continue;
                best = much;
                worn.holds[piece.lines[s]] = {S32(worn.pieces.size()), S32(s)};
            }
        }
        piece.weights = {};
        piece.probe = {lowest, 0, piece.count / 2, piece.count - 1};
        // Remember how the same points were left, to recognise them.
        const HairPiece* same = nullptr;
        for (const auto& old : before)
            if (old.object == piece.object && old.source == piece.source && old.count == piece.count) same = &old;
        if (same) piece.probe = same->probe;
        for (S32 i = 0; i < 4; ++i)
        {
            const auto& at = piece.points[piece.probe[i]].place;
            piece.fitted[i] = {at[0], at[1], at[2]};
        }
        piece.written = same ? same->written : piece.fitted;
        worn.pieces.push_back(std::move(piece));
    }
    worn.waiting.clear();
    worn.skins = std::move(worn.skinsWaiting);
    worn.skinsWaiting.clear();
    worn.rest.clear();
    worn.bind.clear();
    for (std::size_t line = 0; line < rig.lines.size(); ++line)
        for (S32 i = 0; i < AeloHair::nodes; ++i)
        {
            const Vec at = rig.lines[line].rest[i];
            const auto& holds = worn.holds[line];
            AeloHair::Frame back;
            const bool fitted = holds.piece >= 0
                && posed(worn.skins[worn.pieces[holds.piece].skin], worn.pieces[holds.piece].tracks[holds.slot * AeloHair::nodes + i]).inverse(back);
            worn.rest.push_back(at);
            worn.bind.push_back(fitted ? back.at(at) : at);
        }
    worn.hang.assign(worn.rest.size(), {0.f, -1.f, 0.f});
    keepUsed(worn.skins, worn.pieces);
    const AeloHair::Sim old = std::move(worn.sim);
    worn.sim = {};
    worn.sim.reset(rig.guides);
    if (worn.ready) worn.sim.follow(old); // Another level of detail: keep swinging.
    worn.rig = rig;
    worn.rig.hooks.clear();
    worn.bones.clear();
    worn.atRest = true;
    worn.ready = !worn.pieces.empty();
    worn.problem = worn.ready ? "" : "This lies flat on the head, so there is nothing to move.";
    ++worn.serial;
}

// Fitted hair bends with the body before it swings: where each strand is this
// frame when nothing pulls on it.
bool bendAlong(Locks& worn, LLVOAvatar& avatar, const Carrier& carrier)
{
    if (worn.skins.empty()) return true;
    if (!followAll(worn.skins, avatar, carrier)) return false;
    for (std::size_t line = 0; line < worn.holds.size(); ++line)
    {
        const auto& holds = worn.holds[line];
        if (holds.piece < 0) continue;
        const auto& piece = worn.pieces[holds.piece];
        const auto& skin = worn.skins[piece.skin];
        for (S32 i = 0; i < AeloHair::nodes; ++i)
        {
            const auto& track = piece.tracks[holds.slot * AeloHair::nodes + i];
            const std::size_t at = line * AeloHair::nodes + i;
            worn.rest[at] = posed(skin, track).at(worn.bind[at]);
            Vec down{};
            for (S32 k = 0; k < mostFollowed; ++k) if (track.weight[k] > 0.f) down = down + skin.down[track.joint[k]] * track.weight[k];
            worn.hang[at] = AeloHair::unit(down);
        }
    }
    worn.guideRest.clear();
    worn.guideHang.clear();
    for (const auto line : worn.rig.leads)
        for (S32 i = 0; i < AeloHair::nodes; ++i)
        {
            worn.guideRest.push_back(worn.rest[line * AeloHair::nodes + i]);
            worn.guideHang.push_back(worn.hang[line * AeloHair::nodes + i]);
        }
    worn.sim.fit(worn.guideRest, worn.guideHang);
    return true;
}

// One frame of hair.
void comb(const Wearer& who, LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment& point, const Profile& p, bool snapshot)
{
    auto& worn = state.hair[id];
    worn.wearer = who.id;
    worn.seen = true;
    if (!root.mDrawable || root.mDrawable->isDead()) return;
    const bool known = worn.object == root.getID();
    const auto item = look(who.avatar, root, point, known && !worn.bone.empty() ? worn.bone : std::string("mHead"), mostHairPoints);
    if (item.problem)
    {
        if (!worn.ready) worn.problem = item.problem;
        return; // Keep what there is while detail loads.
    }
    if (!known)
    {
        if (worn.job) worn.job->stop = true;
        worn.job.reset();
        worn.pieces.clear();
        worn.object = root.getID();
        worn.signature = 0;
        worn.started = worn.ready = false;
    }
    worn.bone = item.bone;
    const LLQuaternion turn = item.joint->getWorldRotation();
    const LLVector3 at = item.joint->getWorldPosition();
    if (!at.isFinite() || !turn.isFinite()) return;

    // An attachment keeps its place on its bone, however the wearer moves.
    LLMatrix4 fitted(fittedTurn(root, point));
    fitted.setTranslation(root.mDrawable->getPosition() + point.getPosition());
    const auto mark = signature(item, markFrame(item, fitted), 0.f);
    const auto busy = []
    {
        return std::count_if(state.hair.begin(), state.hair.end(),
            [](const auto& entry) { return entry.second.job && !entry.second.job->done; });
    };
    if (mark != worn.signature && (who.self || worn.job || busy() < othersJobs))
    {
        worn.signature = mark;
        const auto* entry = who.self ? gInventory.getItem(id) : nullptr;
        LLMatrix4 placed(root.mDrawable->getWorldRotation() * ~turn);
        placed.setTranslation((root.mDrawable->getWorldPosition() - at) * ~turn);
        study(who.avatar, worn, item, {at, turn}, placed, entry ? entry->getName() : std::string());
    }
    hook(worn);
    if (worn.pieces.empty()) return;
    if (dist_vec(at, LLViewerCamera::getInstance()->getOrigin()) > reach) return;
    if (!bendAlong(worn, who.avatar, {at, turn})) return;

    worn.headAt = at;
    worn.headTurn = turn;
    const bool shown = state.drafts.count(id) != 0;
    if (still() || !worn.started)
    {
        worn.shownTurn = turn;
        worn.shownAt = at;
    }
    if (still())
    {
        worn.started = false;
        worn.sim.still();
    }
    else if (!snapshot)
    {
        const F64 time = LLFrameTimer::getTotalSeconds();
        const F32 seconds = F32(llclamp(time - worn.last, 0., 10.));
        worn.last = time;
        worn.shownTurn = turn;
        worn.shownAt = at;
        if (shown)
        {
            const auto& moves = state.moves;
            worn.shownTurn = LLQuaternion(moves.turn, LLVector3::z_axis) * LLQuaternion(moves.lean, LLVector3::x_axis) * turn;
            worn.shownAt += LLVector3::y_axis * turn * (moves.side - moves.lean * .28f) + LLVector3::z_axis * turn * moves.up;
        }
        const LLVector3 travel = worn.shownAt - worn.at;
        // After a stall or a teleport, carry on from here.
        if (!worn.started || seconds > .25f || travel.length() > 8.f)
        {
            worn.started = true;
            worn.speed.clear();
        }
        else if (seconds > 0.f)
        {
            const LLQuaternion back = ~worn.shownTurn;
            LLVector3 change = (travel * (1.f / seconds) - worn.speed) * (1.f - std::exp(-seconds / .03f));
            worn.speed += change;
            if (change.length() > 2.5f) change *= 2.5f / change.length();
            AeloHair::Moved moved;
            moved.kick = toHair(change * back);
            const LLQuaternion swung = worn.turn * back;
            // A turn this large in one frame is a jump, not a movement.
            F32 angle = 0.f;
            LLVector3 about;
            swung.getAngleAxis(&angle, about);
            if (llmin(angle, F_TWO_PI - angle) < 1.2f)
                moved.turn = {toHair(LLVector3::y_axis * swung), toHair(LLVector3::z_axis * swung), toHair(LLVector3::x_axis * swung), {}};
            moved.down = toHair(LLVector3::z_axis * back) * -1.f;
            if (shown && state.nudged)
            {
                static F32 way = 1.f;
                moved.kick = moved.kick + Vec{way * 1.1f, 0.f, .35f};
                way = -way;
            }
            // Walking into still air is a little wind of its own.
            AeloHair::Air air;
            LLVector3 wind = worn.speed * -.5f;
            wind += who.windHair;
            if (wind.length() > 13.f) wind *= 13.f / wind.length();
            air.wind = toHair(wind * back);
            air.wet = who.wet;
            AeloHair::Grab grab;
            if (shown && state.grab.hair && state.grab.id == id)
            {
                grab.node = state.grab.node;
                grab.to = toHair((state.grab.to - worn.headAt) * ~worn.headTurn);
            }
            const bool found = p.strands.kind < 0; // Not changed by hand: what Aelo found.
            const auto kind = found ? worn.rig.kind : AeloHair::Kind(p.strands.kind);
            worn.sim.step(seconds, moved, air, body(who.avatar, {at, turn}, true),
                found ? AeloHair::nature(kind).usual : p.strands, kind, grab, p.speed * .01f);
        }
        worn.at = worn.shownAt;
        worn.turn = worn.shownTurn;
    }
    const bool resting = worn.sim.rested();
    if (resting && worn.atRest && !worn.bones.empty()) return;
    worn.atRest = resting;
    const S32 count = worn.sim.strands();
    worn.bones.resize(std::size_t(count) * AeloHair::nodes);
    for (S32 strand = 0; strand < count; ++strand)
        for (S32 i = 0; i < AeloHair::nodes; ++i)
            worn.bones[strand * AeloHair::nodes + i] = AeloHair::bend(worn.sim.rest(), worn.sim.points(), strand, i);
    ++worn.serial;
}

bool looksLikeHair(std::string name)
{
    LLStringUtil::toLower(name);
    for (const char* term : {"hairbase", "hair base", "eyebrow", "beard", "eyelash"}) // Painted on, or on the face.
        if (name.find(term) != std::string::npos) return false;
    for (const char* term : {"hair", "dread", "locs", "braid", "afro", "bangs", "ponytail", "pony", "pigtail", "curls",
                             "wig", "fringe", "twists", "cornrow", "bun ", "puffs"})
        if (name.find(term) != std::string::npos) return true;
    return false;
}

// The local necklace: fitted chest coordinates for the rest curve, and the
// same hanging line as a worn item for how it swings. Clearance is a manual
// fit adjustment, not collision against custom clothing.
void fitSample(const Profile& p, const LLVector3& neck, const LLVector3& forward,
               const LLVector3& side, const LLVector3& up, bool snapshot, const LLVector3& breeze)
{
    const LLVector3 collar = neck - up * .022f + forward * .032f;
    constexpr F32 length = .2f;
    if (!p.settings.enabled || still())
    {
        state.sample.reset({length, true});
        state.sampled = 0.;
    }
    else if (!snapshot)
    {
        state.sample.setFit({length, true});
        swing(state.sample, state.sampled, sampleID(), p,
              {vec(collar), vec(collar - up * length), vec(side), vec(up), vec(forward)}, length, breeze);
    }
    const auto shape = state.sample.shape();
    const Vec low = shape.offset[AeloHang::nodes], slope = shape.slope[AeloHang::nodes];
    const auto fitted = Solver::fitted(low.x, low.z, p.clearance);
    std::array<LLVector3, Solver::count + 2> points;
    for (int i = 0; i <= Solver::count; ++i)
        points[i] = collar + side * fitted[i].x - up * fitted[i].y + forward * fitted[i].z;
    const LLVector3& bail = points[Solver::middle];
    const LLVector3 down = unit(-up + side * (slope.x * 1.4f) + forward * llmax(0.f, slope.z * 1.2f), -up);
    points[Solver::pendant] = bail + down * .044f;
    for (int i = 0; i < Solver::count; ++i)
    {
        const LLVector3 segment = points[i + 1] - points[i];
        const LLVector3 y = unit(segment, -up);
        const LLVector3 across = unit(y % forward, side);
        const LLVector3 x = across * LLQuaternion((i % 2 ? .84f : -.73f), y);
        state.frames[i] = {(points[i] + points[i + 1]) * .5f, x, y, x % y};
    }
    // The bevel faces forward in the resting pose. The ring and stone share the pivot.
    const LLVector3 x = unit(forward % down, side);
    const LLVector3 z = x % (-down);
    state.frames[Solver::count] = {bail, x, -down, z};
    state.frames[Solver::pendant] = {points[Solver::pendant], x, -down, z};
    state.frames.back() = {collar, side, up, forward};
    state.gem = p.gem;
}

// Yours only: other people's items are kept by another key.
const Worn* swinging(const LLViewerObject& part)
{
    if (state.worn.empty()) return nullptr;
    const auto* root = part.getRootEdit();
    const auto found = root ? state.worn.find(root->getAttachmentItemID()) : state.worn.end();
    return found == state.worn.end() || found->second.rigged || found->second.pieces.empty() ? nullptr : &found->second;
}
} // namespace

bool isSample(const LLUUID& id) { return id == sampleID(); }
int sampleGem() { return state.gem; }
const Frames& sampleFrames() { return state.frames; }

std::vector<Item> worn()
{
    std::vector<Item> list = {{sampleID(), "Serpent's Eye (local sample)",
        "A necklace only you see.", true, false}};
    eachAttachment([&](LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment& point)
    {
        const auto* item = gInventory.getItem(id);
        const bool hair = item && looksLikeHair(item->getName());
        const auto seen = look(*gAgentAvatarp, root, point, hair ? "mHead" : "", hair ? mostHairPoints : mostPoints);
        list.push_back({id, item ? item->getName() : point.getName(),
            seen.problem ? seen.problem : "", !seen.problem, hair});
    });
    const auto priority = [](const Item& item)
    {
        if (!item.movable) return 2;
        std::string name = item.name;
        LLStringUtil::toLower(name);
        for (const auto* term : {"necklace", "pendant", "chain", "choker", "collar", "cuban", "tennis"})
            if (name.find(term) != std::string::npos) return 0;
        return 1;
    };
    std::stable_sort(list.begin() + 1, list.end(), [&](const Item& a, const Item& b)
    {
        const int pa = priority(a), pb = priority(b);
        return pa == pb ? a.name < b.name : pa < pb;
    });
    return list;
}

Profile load(const LLUUID& id)
{
    syncAccount();
    const auto saved = state.saved.find(id);
    if (saved != state.saved.end()) return saved->second;
    Profile p;
    p.settings.enabled = true; // Adding something starts it moving.
    return p;
}

bool hasProfile(const LLUUID& id)
{
    syncAccount();
    return state.saved.count(id) != 0;
}

Hair hair(const LLUUID& id)
{
    Hair result;
    const auto found = state.hair.find(id);
    if (found == state.hair.end()) return result;
    const auto& worn = found->second;
    result.ready = worn.ready;
    result.solid = worn.rig.solid;
    result.pieces = worn.rig.pieces;
    result.kind = worn.rig.kind;
    result.problem = worn.problem;
    return result;
}

void endPreview(const LLUUID& id)
{
    state.drafts.erase(id);
    if (state.grab.id == id) release();
}

void endPreview()
{
    state.drafts.clear();
    state.nudged = false;
    state.moves = {};
    release();
}

void preview(const LLUUID& id, const Profile& profile)
{
    syncAccount();
    if (id.notNull()) state.drafts[id] = sanitize(profile);
}

void nudge() { state.nudged = true; }

void play(const Play& moves) { state.moves = moves; }

bool grab(const LLVector3& from, const LLVector3& way, bool hairToo)
{
    release();
    if (!isAgentAvatarValid() || !from.isFinite() || !way.isFinite()) return false;
    F32 best = F32_MAX;
    auto& held = state.grab;
    // A chain lies in a plane in front of the chest.
    for (const auto& entry : state.worn)
    {
        const auto& worn = entry.second;
        if (worn.pieces.empty() || !state.drafts.count(entry.first)) continue;
        const LLVector3 forward = vector3(worn.body.forward), left = vector3(worn.body.left), up = vector3(worn.body.up);
        const LLVector3 top = vector3(worn.body.top), middle = (top + vector3(worn.body.bottom)) * .5f;
        const F32 length = worn.bounds.hanging(), lies = worn.depth[AeloHang::nodes / 2] - worn.top.mV[0];
        const F32 facing = way * forward;
        if (std::abs(facing) < .05f) continue;
        const F32 t = ((middle + forward * lies - from) * forward) / facing;
        if (t < .05f || t > best) continue;
        const LLVector3 at = from + way * t;
        const F32 down = (top - at) * up, aside = std::abs((at - middle) * left);
        if (down < -.02f || down > length + .03f || aside > worn.half + .02f) continue;
        best = t;
        held.id = entry.first;
        held.hair = false;
        held.depth = t;
    }
    if (hairToo && held.id.isNull())
        for (const auto& entry : state.hair)
        {
            const auto& worn = entry.second;
            if (!worn.ready || !state.drafts.count(entry.first)) continue;
            const auto& points = worn.sim.points();
            for (S32 i = 0; i < S32(points.size()); ++i)
            {
                if (i % AeloHair::nodes < 2) continue; // The roots stay on the head.
                const LLVector3 off = fromHair(points[i]) * worn.headTurn + worn.headAt - from;
                const F32 t = off * way, miss = (off - way * t).length();
                if (t < .05f || miss > .035f || miss + t * .25f >= best) continue;
                best = miss + t * .25f;
                held.id = entry.first;
                held.hair = true;
                held.node = i;
                held.depth = t;
            }
        }
    if (held.id.isNull()) return false;
    held.start = held.to = from + way * held.depth;
    return true;
}

void pull(const LLVector3& from, const LLVector3& way)
{
    if (state.grab.id.notNull() && from.isFinite() && way.isFinite()) state.grab.to = from + way * state.grab.depth;
}

void release() { state.grab = {}; }

std::vector<std::vector<LLVector3>> strands()
{
    std::vector<std::vector<LLVector3>> result;
    for (const auto& entry : state.hair)
    {
        const auto& worn = entry.second;
        if (!worn.ready || !state.drafts.count(entry.first)) continue;
        const auto& points = worn.sim.points();
        for (S32 strand = 0; strand < worn.sim.strands(); ++strand)
        {
            auto& line = result.emplace_back();
            for (S32 i = 0; i < AeloHair::nodes; ++i)
                line.push_back(fromHair(points[strand * AeloHair::nodes + i]) * worn.headTurn + worn.headAt);
        }
    }
    return result;
}

bool subject(bool hair, LLVector3& centre, float& height)
{
    if (!isAgentAvatarValid()) return false;
    auto* head = gAgentAvatarp->getJoint("mHead");
    auto* chest = gAgentAvatarp->getJoint("mChest");
    if (!head || !chest) return false;
    const LLVector3 top = head->getWorldPosition(), low = chest->getWorldPosition();
    if (!top.isFinite() || !low.isFinite()) return false;
    if (hair)
    {
        // The whole of it, from the crown to the longest tip.
        F32 lowest = top.mV[VZ] - .16f, highest = top.mV[VZ] + .22f;
        for (const auto& entry : state.hair)
        {
            if (!entry.second.ready || !state.drafts.count(entry.first)) continue;
            for (const auto& point : entry.second.sim.rest())
            {
                const F32 at = (fromHair(point) * entry.second.headTurn + entry.second.headAt).mV[VZ];
                lowest = llmin(lowest, at);
                highest = llmax(highest, at);
            }
        }
        lowest = llmax(lowest, top.mV[VZ] - 1.1f);
        highest = llmin(highest, top.mV[VZ] + .6f);
        centre.set(top.mV[VX], top.mV[VY], (lowest + highest) * .5f);
        height = (highest - lowest) * 1.3f;
        return true;
    }
    centre = lerp(low, top, .42f);
    height = .62f;
    return true;
}

LLSD toRow(const Profile& p)
{
    LLSD row = LLSD::emptyMap();
    row["enabled"] = p.settings.enabled;
    row["grams"] = p.settings.grams;
    row["flexibility"] = p.settings.flexibility;
    row["damping"] = p.settings.damping;
    row["gem"] = p.gem;
    row["clearance"] = p.clearance;
    row["hold"] = p.hold;
    row["speed"] = p.speed;
    if (p.hair)
    {
        row["hair"] = true;
        row["kind"] = p.strands.kind;
        row["roots"] = p.strands.hold;
        row["heft"] = p.strands.weight;
        row["bend"] = p.strands.flex;
        row["settle"] = p.strands.settle;
        row["wind"] = p.strands.wind;
    }
    return row;
}

Profile fromRow(const LLSD& row)
{
    Profile p;
    p.settings.enabled = row["enabled"].asBoolean();
    p.settings.grams = F32(row["grams"].asReal());
    p.settings.flexibility = F32(row["flexibility"].asReal());
    p.settings.damping = F32(row["damping"].asReal());
    p.gem = row["gem"].asInteger();
    p.clearance = F32(row["clearance"].asReal());
    // Older profiles name a single part. The whole item swings now.
    if (row.has("hold")) p.hold = F32(row["hold"].asReal());
    if (row.has("speed")) p.speed = F32(row["speed"].asReal());
    p.hair = row["hair"].asBoolean();
    if (p.hair)
    {
        p.strands.kind = row["kind"].asInteger();
        p.strands.hold = F32(row["roots"].asReal());
        p.strands.weight = F32(row["heft"].asReal());
        p.strands.flex = F32(row["bend"].asReal());
        p.strands.settle = F32(row["settle"].asReal());
        p.strands.wind = F32(row["wind"].asReal());
    }
    return sanitize(p);
}

std::vector<Shared> shared()
{
    syncAccount();
    std::vector<Shared> result;
    eachAttachment([&](LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment&)
    {
        const auto found = state.saved.find(id);
        if (found == state.saved.end() || !found->second.settings.enabled) return;
        result.push_back({root.getID(), found->second});
        auto& strands = result.back().profile.strands;
        if (!found->second.hair || strands.kind >= 0) return;
        // Others cannot read its name, so tell them the type Aelo found.
        const auto hair = state.hair.find(id);
        if (hair == state.hair.end() || !hair->second.ready) return;
        strands = AeloHair::nature(hair->second.rig.kind).usual;
        strands.kind = S32(hair->second.rig.kind);
    });
    return result;
}

bool save(const LLUUID& id, const Profile& profile)
{
    syncAccount();
    if (id.isNull() || state.account.isNull() || !isAgentAvatarValid()) return false;
    const Profile p = sanitize(profile);
    if (!isSample(id))
    {
        bool valid = false;
        eachAttachment([&](LLViewerObject& root, const LLUUID& item, LLViewerJointAttachment& point)
        {
            if (id == item && (!p.settings.enabled || !look(*gAgentAvatarp, root, point, p.hair ? "mHead" : "", p.hair ? mostHairPoints : mostPoints).problem)) valid = true;
        });
        if (!valid) return false;
    }
    LLSD table = gSavedPerAccountSettings.getLLSD(setting);
    table[id.asString()] = toRow(p);
    gSavedPerAccountSettings.setLLSD(setting, table);
    state.saved[id] = p; // It keeps swinging as it was.
    return true;
}

void forget(const LLUUID& id)
{
    syncAccount();
    endPreview(id);
    if (!state.saved.erase(id)) return;
    LLSD table = gSavedPerAccountSettings.getLLSD(setting);
    table.erase(id.asString());
    gSavedPerAccountSettings.setLLSD(setting, table);
    if (isSample(id)) state.gem = -1;
}

bool swings(const LLViewerObject& part) { return swinging(part) != nullptr; }

Sway swayOf(const LLViewerObject& part, const LLVector3& point)
{
    Sway result;
    const auto* worn = swinging(part);
    const auto* volume = dynamic_cast<const LLVOVolume*>(&part);
    if (!worn || !volume) return result;
    const LLVector3 body = point * volume->getRelativeXform() * worn->frame;
    const auto hung = worn->bounds.hold(body.mV[2], body.mV[0]);
    constexpr U32 line = AeloHang::nodes + 1;
    const U32 node = U32(llclamp(S32(hung.at), 0, AeloHang::nodes - 1));
    const F32 along = hung.at - F32(node);
    result.bones = {node, node + 1, line + node, line + node + 1};
    result.weights = {(1.f - along) * hung.front, along * hung.front,
                      (1.f - along) * (1.f - hung.front), along * (1.f - hung.front)};
    return result;
}

std::array<LLVector3, swayBones> swayPose(const LLViewerObject& part)
{
    std::array<LLVector3, swayBones> result;
    const auto* worn = swinging(part);
    const auto* root = part.getRootEdit();
    Vec forward, left, up;
    if (!worn || !root->mDrawable || !axes(worn->frame, forward, left, up)) return result;
    const LLQuaternion& turn = root->mDrawable->getWorldRotation();
    constexpr S32 line = AeloHang::nodes + 1;
    for (S32 i = 0; i < line; ++i)
    {
        const Vec at = worn->shape.offset[i], flat = left * at.x + up * at.y;
        result[i] = vector3(flat + forward * at.z) * turn;
        result[line + i] = vector3(flat) * turn;
    }
    return result;
}

unsigned int motionKey()
{
    U32 key = 0;
    for (const auto& entry : state.worn)
        if (entry.second.wearer == state.account && !entry.second.rigged && !entry.second.pieces.empty()) key = key * 16777619u + entry.first.getCRC32();
    return key;
}

void pose()
{
    if (state.worn.empty() && state.hair.empty()) return;
    bool wrote = false;
    for (auto& entry : state.worn)
        for (auto& piece : entry.second.pieces)
            if (place(piece, entry.second)) wrote = true;
    for (auto& entry : state.hair)
        for (auto& piece : entry.second.pieces)
            if (place(piece, entry.second)) wrote = true;
    if (wrote) LLVertexBuffer::flushBuffers();
}

namespace
{
void dress(const Wearer& who, const std::map<LLUUID, Profile>* theirs, F32 gap, bool snapshot)
{
    eachAttachment(who.avatar, [&](LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment& point)
    {
        const Profile* p = nullptr;
        if (!theirs) p = state.lookup(id);
        else if (const auto found = theirs->find(id); found != theirs->end()) p = &found->second;
        if (!p || !p->settings.enabled || isSample(id)) return;
        if (p->hair) comb(who, root, id, point, *p, snapshot);
        else hang(who, root, id, point, *p, snapshot);
    });
    layer(who.id, gap);
}

// Leaves what somebody wears as it is for this frame.
void hold(const LLUUID& wearer)
{
    for (auto& entry : state.worn) if (entry.second.wearer == wearer) entry.second.seen = true;
    for (auto& entry : state.hair) if (entry.second.wearer == wearer) entry.second.seen = true;
}

S32 pointsOf(const LLUUID& wearer)
{
    S32 points = 0;
    for (const auto& entry : state.worn)
        if (entry.second.wearer == wearer) for (const auto& piece : entry.second.pieces) points += piece.count;
    for (const auto& entry : state.hair)
        if (entry.second.wearer == wearer) for (const auto& piece : entry.second.pieces) points += piece.count;
    return points;
}

// The Aelo users near you, nearest first, with the settings they share.
void dressOthers(bool snapshot)
{
    struct Near { LLVOAvatar* avatar; const AeloMotionShare::Person* person; F32 away; };
    static std::vector<Near> people;
    people.clear();
    const LLVector3 camera = LLViewerCamera::getInstance()->getOrigin();
    if (!still() && AeloMotionShare::showing())
        for (const auto& [id, person] : AeloMotionShare::people())
        {
            auto* object = gObjectList.findObject(id);
            auto* avatar = object && object->isAvatar() ? static_cast<LLVOAvatar*>(object) : nullptr;
            if (!avatar || avatar->isDead() || avatar->isSelf() || !avatar->isBuilt() || person.items.empty()) continue;
            if (avatar->isVisuallyMuted() || avatar->isImpostor() || AeloMotionShare::hidden(id)) continue;
            auto* head = avatar->getJoint("mHead");
            if (!head || !head->getWorldPosition().isFinite()) continue;
            // Whoever is moving already keeps their turn over a small step.
            const auto held = state.others.find(id);
            const bool moving = held != state.others.end() && held->second.moving;
            const F32 away = dist_vec(head->getWorldPosition(), camera) - (moving ? 2.f : 0.f);
            if (away < othersReach) people.push_back({avatar, &person, away});
        }
    std::sort(people.begin(), people.end(), [](const Near& a, const Near& b) { return a.away < b.away; });
    for (auto& entry : state.others) entry.second.moving = false;
    const S32 most = llclamp(gSavedSettings.getS32("AeloMotionOthersMost"), 1, 16);
    S32 count = 0, points = 0;
    for (const auto& one : people)
    {
        if (count >= most || points > othersPoints) break;
        ++count;
        auto& avatar = *one.avatar;
        const LLUUID id = avatar.getID();
        auto* head = avatar.getJoint("mHead");
        auto& held = state.others[id];
        held.moving = true;
        // Out of sight, or between two steps of a body that the viewer moves
        // less often: wait. Further away every other frame is enough.
        const LLVector3 at = head->getWorldPosition();
        const LLQuaternion turn = head->getWorldRotation();
        const bool same = avatar.getUpdatePeriod() > 1 && held.at == at && held.turn == turn;
        const bool rests = one.away > 7.f && ((LLFrameTimer::getFrameCount() ^ id.mData[0]) & 1);
        if (!avatar.isVisible() || same || rests) hold(id);
        else
        {
            held.at = at;
            held.turn = turn;
            Wearer who{avatar, id};
            const LLVector3 wind = AeloWeather::blowing(one.person->wind);
            if (one.person->windHair) who.windHair = wind;
            if (one.person->windJewelry) who.windJewelry = wind;
            who.wet = one.person->wet;
            dress(who, &one.person->items, one.person->gap, snapshot);
        }
        points += pointsOf(id);
    }
    for (auto it = state.others.begin(); it != state.others.end(); )
        it = it->second.moving ? std::next(it) : state.others.erase(it);
}
} // namespace

RenderScope::RenderScope(bool snapshot)
{
    if (state.drawing) return;
    mOwner = state.drawing = true;
    state.gem = -1;
    syncAccount();
    if (!isAgentAvatarValid() || !gAgent.getRegion() || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE) return;
    if (state.saved.empty() && state.drafts.empty() && state.worn.empty() && state.hair.empty()
        && AeloMotionShare::people().empty()) return;
    for (auto& entry : state.worn) entry.second.seen = entry.second.moved = false;
    for (auto& entry : state.hair) entry.second.seen = false;
    auto* chest = gAgentAvatarp->getJoint("mChest");
    auto* neck = gAgentAvatarp->getJoint("mNeck");
    if (gAgent.needsRenderAvatar() && gAgentAvatarp->isBuilt() && chest && neck && neck->getWorldPosition().isFinite())
    {
        const auto& air = AeloWeather::air();
        Wearer you{*gAgentAvatarp, state.account, true};
        if (chosen("AeloMotionWindHair")) you.windHair = air.wind;
        if (chosen("AeloMotionWindJewelry")) you.windJewelry = air.wind;
        you.wet = air.wet;
        if (const auto* sample = state.lookup(sampleID()))
        {
            const LLQuaternion rotation = chest->getWorldRotation();
            fitSample(*sample, neck->getWorldPosition(), LLVector3::x_axis * rotation,
                      LLVector3::y_axis * rotation, LLVector3::z_axis * rotation, snapshot, you.windJewelry);
        }
        const F32 gap = gSavedSettings.getF32("AeloMotionLayerGap");
        dress(you, nullptr, !chosen("AeloMotionLayers") ? -1.f : std::isfinite(gap) ? llmax(gap, 0.f) : 2.f, snapshot);
    }
    else hold(state.account); // You are not drawn, others are.
    dressOthers(snapshot);
    const auto sweep = [](auto& items)
    {
        for (auto it = items.begin(); it != items.end(); )
        {
            if (it->second.seen) { ++it; continue; }
            retire(it->second.pieces);
            it = items.erase(it);
        }
    };
    sweep(state.worn);
    sweep(state.hair);
}

RenderScope::~RenderScope()
{
    if (!mOwner) return;
    state.nudged = false;
    state.drawing = false;
}
}
