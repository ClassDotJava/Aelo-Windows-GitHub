/** Hair, jewelry and clothing animation for you and the Aelo users near you. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloaccessorymotion.h"

#include "llaeloappearance.h"
#include "llaelochainmodel.h"
#include "llaelogarment.h"
#include "llaelohairstrands.h"
#include "llaelojewelry.h"
#include "llaelomotionshare.h"
#include "llaeloweather.h"
#include "llagent.h"
#include "lldrawable.h"
#include "llface.h"
#include "llframetimer.h"
#include "llglslshader.h"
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

#include "llaelobendcard.h"

#include <sstream>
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
constexpr F32 simpler = 9.f;             // from here on hair gets by with fewer steps
// Allow denser chains on the local avatar without raising the cost of a crowd.
constexpr S32 selfJewelryPoints = 500000, selfCardJewelryPoints = 3000000;
constexpr S32 mostPoints = 250000, mostCardPoints = 1000000;
constexpr S32 mostHairPoints = 400000, mostCardHairPoints = 1500000;
constexpr char tooDetailed[] = "This item is too detailed to swing smoothly.";
constexpr F32 othersReach = 16.f;        // other people, closer than you
constexpr S32 othersPoints = 300000, othersCardPoints = 2000000; // moved for all of them together
constexpr S32 sentAtOnce = 120000;       // points handed to the card in one frame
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
    std::vector<bool> arm;               // joints of the arms
    Vec chest{0.f, -1.f, 0.f};           // down for the chest
};
// The bones one step of a strand or a necklace follows, on average.
constexpr S32 mostFollowed = 6;
struct Track
{
    std::array<S32, mostFollowed> joint{};
    std::array<F32, mostFollowed> weight{};
};
// One face of one part. Its points in the vertex buffer are moved to the
// pose, and put back by an ordinary rebuild when motion ends.
struct Slot
{
    LLUUID object;                       // looked up each time, never held
    S32 face = 0;
    const LLVector4a* source = nullptr;
    S32 count = 0;
    S32 space = 0;                       // whose steps its points follow
    std::vector<AeloBend::Point> points; // let go of once the card has them
    AeloBend::Span span;                 // the ones that move
    AeloBend::Card::Mesh mesh;
    // Four of them tell whose points are in the buffer.
    std::array<S32, 4> probe{};
    std::array<AeloBend::Point, 4> probed{};
    std::array<Vec, 4> fitted{}, written{};
    U32 buffer = 0;                      // where the card last wrote them
    U32 serial = 0;
    F64 asked = 0.;
};
// One part of an item. All its faces lie in the same space and share steps,
// so neighbours stay together where one face ends and the next one begins.
struct Space
{
    LLUUID object;
    S32 skin = -1;                       // of a fitted mesh
    AeloHair::Frame to, back;            // buffer to body axes and back, if it is not fitted
    std::vector<S32> lines;              // the strands of hair it uses
    std::vector<S32> places;             // the places of a garment it uses, each two steps
    // What each step follows, of a fitted mesh: every step of every strand it
    // uses, or of every line of an item and then each charm.
    std::vector<Track> tracks;
    U32 pass = 0, row = 0;               // where its steps are in the table of this pass
};
// Whoever wears it, and the air around them.
struct Wearer
{
    LLVOAvatar& avatar;
    LLUUID id;
    bool self = false;
    LLVector3 windHair, windJewelry, windClothes;
    F32 wet = 0.f;
};
struct Job;                              // looking at an item, off the main thread
struct Loading
{
    std::shared_ptr<Job> job;
    Loading() = default;
    Loading(const Loading&) = delete;
    Loading& operator=(const Loading&) = delete;
    ~Loading() { drop(); }
    void drop();
};
// One hanging line of an item.
struct Chain
{
    AeloJewelry::Line fit;
    S32 space = 0;                       // the part that has most of it
    AeloHang::Lies lies, held;           // its front now, and in that part's own space
    std::array<F32, AeloHang::nodes + 1> depth{}; // how far forward it hangs at each step
    Strand strand;
    AeloHang::Shape shape, next;
    AeloHang::Body body;                 // this frame, as fitted
    AeloHang::Layer layer;
};
// A pendant or a charm on one of them.
struct Charm
{
    AeloJewelry::Charm fit;
    S32 space = 0;
    Vec held, pivot;                     // in that part's own space, and now
    AeloJewelry::Swing swing;
    Vec at, next;                        // how far it has swung
};
struct Worn : Loading
{
    LLUUID wearer;
    LLUUID object;
    std::string bone;                    // of a fitted mesh
    std::size_t signature = 0;
    std::vector<Slot> pieces;
    std::vector<Space> spaces;
    std::vector<Skin> skins;
    std::vector<Chain> lines;
    std::vector<Charm> charms;
    LLMatrix4 frame;                     // from the object to body axes, if it is not fitted
    U32 serial = 1;
    F64 last = 0.;
    bool rigged = false;
    bool seen = false;
    bool moved = false;                  // next holds a new pose
    bool rests() const
    {
        return std::all_of(lines.begin(), lines.end(), [](const Chain& line) { return line.shape.most == 0.f; })
            && std::all_of(charms.begin(), charms.end(), [](const Charm& charm) { return charm.at.x == 0.f && charm.at.z == 0.f; });
    }
};
// What hangs on a bone and lags behind when that bone moves.
struct Riding : Loading
{
    LLVector3 at, speed;                 // of the bone
    LLQuaternion turn;
    LLVector3 shownAt;                   // including what the window does
    LLQuaternion shownTurn;
    LLVector3 headAt;                    // where it is drawn
    LLQuaternion headTurn;
    F64 last = 0.;
    bool started = false;
};
// The step of a fitted hair that tells where a strand is.
struct Holds { S32 space = -1, slot = 0; };
struct Locks : Riding
{
    LLUUID wearer;
    LLUUID object;
    std::string bone;
    std::size_t signature = 0;
    std::vector<Slot> pieces;
    std::vector<Space> spaces;
    std::vector<Skin> skins;
    AeloHair::Rig rig;                   // without its hooks, which the pieces hold
    AeloHair::Sim sim;
    std::vector<AeloHair::Frame> bones;  // of the guides
    // Every step of every strand: where it is this frame when nothing pulls,
    // and for a fitted mesh what it follows.
    std::vector<Vec> rest, bind, hang, guideRest, guideHang;
    std::vector<Holds> holds;            // one for each strand
    std::string problem;
    U32 serial = 1;
    bool atRest = true, ready = false, seen = false;
    bool rests() const { return atRest; }
};
// The lower half of a body.
struct Figure
{
    std::vector<AeloHair::Ball> balls;   // hips, seat, belly, back, then a thigh and a shin for each leg
    std::vector<AeloCloth::Part> parts;  // the same with whole legs
    AeloCloth::Flesh flesh;              // standing straight: all of the body
    std::vector<AeloCloth::Part> chest;  // standing straight: what a cape lies on as well
};
// Clothing with something loose in it.
struct Drape : Riding
{
    LLUUID wearer;
    LLUUID object;
    std::size_t signature = 0;
    std::vector<Slot> pieces;
    std::vector<Space> spaces;           // their lines are the columns of the net they use
    std::vector<Skin> skins;
    AeloCloth::Rig rig;                  // without its hooks, which the pieces hold
    AeloCloth::Sim sim;
    Figure measured;                     // the body it was fitted on, standing straight
    std::vector<AeloHair::Frame> bones;  // one for each node of the net
    std::vector<Vec> rest, bind, hang;
    std::vector<S32> holds;              // the space that has most of each column
    // The rest of the garment, place by place.
    struct Sewn { Holds holds; Vec bind, out; };
    AeloCloth::Loose loose;
    std::vector<Sewn> sewn;
    std::vector<Vec> placeRest, placeHang, placeOut;
    std::vector<AeloHair::Frame> placeBones;
    std::array<AeloCloth::Grip, AeloCloth::around> carry;
    std::array<bool, AeloCloth::areas> has{};
    std::string problem;
    F64 measure = 0.;                    // when to look at the body again
    U32 serial = 1;
    bool atRest = true, ready = false, seen = false;
    bool rests() const { return atRest; }
};
// An item as it was read, and what was found in it.
struct Job
{
    struct Face
    {
        Slot slot;
        std::vector<F32> places, normals, weights; // four numbers each, as the mesh has them
        std::vector<U16> triangles;
    };
    struct Made
    {
        AeloHair::Frame place;           // from the mesh to its buffer
        Vec nx, ny, nz;                  // and for normals
        std::vector<U8> limb;            // clothing: what each joint belongs to
    };
    Type type = Type::Jewelry;
    bool chest = true;
    F32 hold = 15.f;
    std::string name;
    AeloHair::Ball head;
    Figure body;                         // clothing: standing straight
    F32 waist = 0.f, neck = .5f;
    S32 from = 0;                        // clothing: what it was told to hang from
    std::vector<Skin> lowered;           // clothing: the same skins with the arms down, for a cape
    std::vector<Face> faces;
    std::vector<Made> made;              // one for each space

    std::vector<Slot> pieces;
    std::vector<Space> spaces;
    std::vector<Skin> skins;
    AeloHair::Rig rig;
    std::vector<Holds> holds;
    AeloCloth::Garment cloth;
    std::vector<S32> columns;            // the space that has most of each
    std::vector<Drape::Sewn> sewn;
    std::vector<Vec> rest, bind;
    std::vector<Chain> lines;
    std::vector<Charm> charms;
    const char* problem = nullptr;
    std::size_t sent = 0;                // pieces the card already has
    bool known = false;                  // compared with what was worn before
    std::atomic<bool> stop{false}, done{false};
};
void Loading::drop()
{
    if (job) job->stop = true;
    job.reset();
}
struct State
{
    LLUUID account;
    std::map<LLUUID, Profile> saved, drafts; // drafts win while the window is open
    // Yours by inventory item, other people's by the object in world.
    std::map<LLUUID, Worn> worn;
    std::map<LLUUID, Locks> hair;
    std::map<LLUUID, Drape> cloth;
    struct Held { LLVector3 at; LLQuaternion turn; bool moving = false; };
    std::map<LLUUID, Held> others;       // people moving now
    Strand sample;
    F64 sampled = 0.;
    Frames frames;
    Play moves;                          // what the window does to the wearer
    int gem = -1;
    bool drawing = false, nudged = false;
    F32 way = 1.f;                       // of the next nudge
    S32 sendable = 0;                    // points the card may still get this frame
    std::weak_ptr<Job> largeChain;       // one high-detail necklace fitting at a time
    enum { Unasked, Able, Unable } card = Unasked;
    struct Grabbed
    {
        LLUUID id;
        Type type = Type::Jewelry;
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

// The card that bends the points, and the viewer's drawing put aside for it.
AeloBend::Card& card()
{
    static auto* one = new AeloBend::Card; // Never freed: the drawing ends before this would.
    return *one;
}
struct Aside
{
    LLGLSLShader* shader = nullptr;
    Aside()
    {
        gGL.flush();
        shader = LLGLSLShader::sCurBoundShaderPtr;
        LLGLSLShader::unbind();
        LLVertexBuffer::unbind();
    }
    ~Aside() { if (shader) shader->bind(); }
    static U32 unit() { return gGL.getCurrentTexUnitIndex(); }
};
void askCard()
{
    if (state.card != State::Unasked) return;
    state.card = State::Unable;
    if (!gSavedSettings.getBOOL("AeloMotionOnCard")) return;
    const Aside aside;
    if (card().ready(gGLManager.mGLVersion, Aside::unit())) state.card = State::Able;
    LL_INFOS("AeloMotion") << "Hair, jewelry and clothes are moved by the " << (state.card == State::Able ? "graphics card" : "processor") << LL_ENDL;
}
// Clothing has the limit of hair.
S32 mostOf(bool hair, bool self)
{
    const bool able = state.card == State::Able
        || (state.card == State::Unasked && gSavedSettings.getBOOL("AeloMotionOnCard"));
    if (hair) return able ? mostCardHairPoints : mostHairPoints;
    if (self) return able ? selfCardJewelryPoints : selfJewelryPoints;
    return able ? mostCardPoints : mostPoints;
}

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
    auto& sheet = value.sheet;
    if (sheet.fabric < 0 || sheet.fabric >= AeloCloth::fabrics) sheet.fabric = -1;
    const auto& plain = AeloCloth::nature(AeloCloth::Fabric(llmax(0, sheet.fabric))).usual;
    sheet.line = clamp(sheet.line, 0.f, 80.f, plain.line);
    sheet.weight = clamp(sheet.weight, 0.f, 100.f, plain.weight);
    sheet.stiff = clamp(sheet.stiff, 0.f, 100.f, plain.stiff);
    sheet.settle = clamp(sheet.settle, 0.f, 100.f, plain.settle);
    sheet.wind = clamp(sheet.wind, 0.f, 100.f, plain.wind);
    sheet.amount = clamp(sheet.amount, 0.f, 100.f, plain.amount);
    sheet.off = clamp(sheet.off, -2.f, 6.f, plain.off);
    if (!std::isfinite(sheet.flow) || sheet.flow < 0.f) sheet.flow = -1.f; // What suits it.
    sheet.flow = llmin(sheet.flow, 100.f);
    if (sheet.from < 0 || sheet.from > 2) sheet.from = 0;
    for (F32& area : sheet.areas) area = clamp(area, 0.f, 100.f, AeloCloth::usualArea);
    if (sheet.paint.size() > AeloCloth::mostSpots) sheet.paint.erase(sheet.paint.begin(), sheet.paint.end() - AeloCloth::mostSpots);
    for (auto& spot : sheet.paint)
    {
        for (F32* v : {&spot.at.x, &spot.at.y, &spot.at.z}) *v = clamp(*v, -3.f, 3.f, 0.f);
        spot.size = clamp(spot.size, .02f, .4f, .08f);
        spot.much = clamp(spot.much, -1.f, 1.f, 0.f);
    }
    return value;
}

void syncAccount()
{
    if (state.account == gAgent.getID()) return;
    state.account = gAgent.getID();
    state.worn.clear();
    state.hair.clear();
    state.cloth.clear();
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
        if (!id.set(it->first, false) || id.isNull() || !row.isMap() || (!row.has("enabled") && !row.has("cloth"))) continue;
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

// Which limb a joint of fitted clothing belongs to.
enum Limb : U8 { NoLimb, ArmLeft, ArmRight, LegLeft, LegRight, OnHead };
U8 limbOf(const std::string& joint)
{
    const bool left = startsWith(joint, "L_") || joint.find("Left") != std::string::npos;
    const bool right = startsWith(joint, "R_") || joint.find("Right") != std::string::npos;
    const auto any = [&joint](std::initializer_list<const char*> parts)
    {
        return std::any_of(parts.begin(), parts.end(), [&joint](const char* part) { return joint.find(part) != std::string::npos; });
    };
    if (any({"mHead", "mSkull", "mNeck", "mFace", "HEAD", "NECK"})) return OnHead;
    if (any({"mHind", "mWing", "mTail", "CLAVICLE"}) || !(left || right)) return NoLimb;
    if (onArm(joint) || any({"_ARM", "_HAND"})) return left ? ArmLeft : ArmRight;
    if (any({"mHip", "mKnee", "mAnkle", "mFoot", "mToe", "_LEG", "_FOOT"})) return left ? LegLeft : LegRight;
    return NoLimb;
}

// Where clothing can be attached. Fitted clothing is always seen from the hips.
bool carriesCloth(const std::string& joint)
{
    for (const char* part : {"mPelvis", "mTorso", "mSpine", "mChest", "mGroin"}) if (startsWith(joint, part)) return true;
    return false;
}
constexpr char wornElsewhere[] = "Only clothing worn on the hips, waist or chest can move.";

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
    if (skin.arm.size() != count)
    {
        skin.arm.clear();
        for (const auto& name : info.mJointNames) { const U8 limb = limbOf(name); skin.arm.push_back(limb == ArmLeft || limb == ArmRight); }
    }
    skin.now.resize(count);
    skin.down.resize(count);
    const LLQuaternion back = ~carrier.turn;
    if (auto* chest = avatar.getJoint("mChest")) skin.chest = toHair(LLVector3::z_axis * chest->getWorldRotation() * back) * -1.f;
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
// Where a bone is, and how it is turned, on this body standing straight: the
// wearer's own shape without any pose or animation. Measured from the hips.
Carrier upright(LLJoint& joint, bool armsDown = false)
{
    auto* parent = joint.getParent();
    if (!parent || joint.getName() == "mPelvis") return {};
    const Carrier on = upright(*parent, armsDown);
    LLVector3 at = joint.getPosition();
    at.scaleVec(parent->getScale());
    // Skeletons are made with the arms straight out. Nobody wears a cape so.
    const bool left = armsDown && joint.getName() == "mShoulderLeft";
    if (left || (armsDown && joint.getName() == "mShoulderRight"))
        return {on.at + at * on.turn, LLQuaternion(left ? -1.25f : 1.25f, LLVector3::x_axis) * on.turn};
    // Only the soft parts of the body are fitted at an angle.
    return {on.at + at * on.turn, startsWith(joint.getName(), "m") ? on.turn : joint.getRotation() * on.turn};
}
// A fitted mesh on that body.
bool stand(LLVOAvatar& avatar, const LLVOVolume& part, const LLVector3& home, Skin& skin, bool armsDown = false)
{
    if (!fits(part)) return false;
    const auto& info = *part.getSkinInfo();
    const std::size_t count = info.mJointNames.size();
    skin.used.assign(count, true);
    skin.now.resize(count);
    skin.down.assign(count, {0.f, -1.f, 0.f});
    for (std::size_t j = 0; j < count; ++j)
    {
        auto* joint = avatar.getJoint(info.mJointNames[j]);
        if (!joint) return false;
        const F32* m = info.mInvBindMatrix[j].getF32ptr();
        const Carrier straight = upright(*joint, armsDown);
        LLMatrix4 world;
        world.initAll(joint->getScale(), straight.turn, straight.at - home);
        skin.now[j] = hairFrame(world).after({vec(m), vec(m + 4), vec(m + 8), vec(m + 12)});
        if (!AeloHair::whole(skin.now[j].o) || !AeloHair::whole(skin.now[j].x)) return false;
    }
    return true;
}
// What loose clothing rests on: as the wearer stands now, or standing straight.
Figure lower(LLVOAvatar& avatar, const Carrier& carrier, bool straight)
{
    Figure result;
    const LLQuaternion back = ~carrier.turn;
    const auto find = [&](const char* name, Carrier& on)
    {
        auto* joint = avatar.getJoint(name);
        if (!joint) return static_cast<LLJoint*>(nullptr);
        on = straight ? upright(*joint) : Carrier{joint->getWorldPosition(), joint->getWorldRotation()};
        return on.at.isFinite() && on.turn.isFinite() ? joint : nullptr;
    };
    for (const char* name : {"PELVIS", "BUTT", "BELLY", "LOWER_BACK", "L_UPPER_LEG", "L_LOWER_LEG", "R_UPPER_LEG", "R_LOWER_LEG"})
    {
        Carrier on;
        auto* part = find(name, on);
        if (!part) return {};
        result.balls.push_back(ball((on.at - carrier.at) * back, on.turn * back, part->getScale()));
    }
    const auto& balls = result.balls;
    for (const S32 i : {0, 2, 3}) result.parts.emplace_back().ball = balls[i];
    AeloCloth::addSeat(result.parts, balls[1]);
    for (S32 leg = 0; leg < 2; ++leg)
    {
        Carrier knee, ankle;
        if (!find(leg ? "mKneeRight" : "mKneeLeft", knee) || !find(leg ? "mAnkleRight" : "mAnkleLeft", ankle)) return {};
        AeloCloth::addLeg(result.parts, balls[4 + leg*2], balls[5 + leg*2], toHair((knee.at - carrier.at) * back), toHair((ankle.at - carrier.at) * back));
    }
    return result;
}
// The chest and the upper back: what a cape hangs down from lies on them.
std::vector<AeloCloth::Part> chestOf(LLVOAvatar& avatar, const Carrier& carrier, bool straight)
{
    std::vector<AeloCloth::Part> result;
    const LLQuaternion back = ~carrier.turn;
    for (const char* name : {"CHEST", "UPPER_BACK"})
    {
        auto* part = avatar.getJoint(name);
        if (!part) return {};
        const Carrier on = straight ? upright(*part) : Carrier{part->getWorldPosition(), part->getWorldRotation()};
        if (!on.at.isFinite() || !on.turn.isFinite()) return {};
        result.emplace_back().ball = ball((on.at - carrier.at) * back, on.turn * back, part->getScale());
    }
    return result;
}
// Both hands and forearms as they are held now: they press on what hangs
// there. Under a cape the upper arms count too.
std::vector<AeloCloth::Part> handsOf(LLVOAvatar& avatar, const Carrier& carrier, bool arms)
{
    std::vector<AeloCloth::Part> result;
    const LLQuaternion back = ~carrier.turn;
    for (S32 side = 0; side < 2; ++side)
    {
        auto* elbow = avatar.getJoint(side ? "mElbowRight" : "mElbowLeft");
        auto* wrist = avatar.getJoint(side ? "mWristRight" : "mWristLeft");
        if (!elbow || !wrist) continue;
        const LLVector3 a = elbow->getWorldPosition(), b = wrist->getWorldPosition();
        if (!a.isFinite() || !b.isFinite()) continue;
        const F32 fore = dist_vec(a, b);
        if (fore < .05f || fore > 1.f) continue;
        // Fingers follow their own joints when an animation moves them.
        LLVector3 tip = b + (b - a) * .62f;
        if (auto* finger = avatar.getJoint(side ? "mHandMiddle2Right" : "mHandMiddle2Left"))
        {
            const LLVector3 at = finger->getWorldPosition();
            const F32 far0 = dist_vec(at, b);
            if (at.isFinite() && far0 > .02f && far0 < fore) tip = at + (at - b) * .35f;
        }
        const auto add = [&](const LLVector3& from, const LLVector3& to, F32 ra, F32 rb)
        {
            auto& one = result.emplace_back();
            one.a = toHair((from - carrier.at) * back);
            one.b = toHair((to - carrier.at) * back);
            one.ra = ra * fore;
            one.rb = rb * fore;
            one.ball.z = {0.f, 0.f, 1.f};
        };
        add(a, b, .20f, .15f);
        add(b, tip, .15f, .13f);
        auto* shoulder = arms ? avatar.getJoint(side ? "mShoulderRight" : "mShoulderLeft") : nullptr;
        if (shoulder && shoulder->getWorldPosition().isFinite()) add(shoulder->getWorldPosition(), a, .24f, .21f);
    }
    return result;
}
// All of a body that stands straight, for what a garment lies on.
Figure standing(LLVOAvatar& avatar, const Carrier& carrier)
{
    Figure result = lower(avatar, carrier, true);
    if (result.parts.empty()) return result;
    auto& flesh = result.flesh;
    flesh.parts = result.parts;
    result.chest = chestOf(avatar, carrier, true);
    // Hips and seat, then three pieces for each leg.
    for (std::size_t i = 0; i < flesh.parts.size(); ++i) flesh.round.push_back(i < 5 ? AeloCloth::Trunk : i < 8 ? AeloCloth::LeftLeg : AeloCloth::RightLeg);
    const LLQuaternion back = ~carrier.turn;
    const auto find = [&](const char* name, AeloHair::Ball& one)
    {
        auto* part = avatar.getJoint(name);
        if (!part) return false;
        const Carrier on = upright(*part);
        if (!on.at.isFinite() || !on.turn.isFinite()) return false;
        one = ball((on.at - carrier.at) * back, on.turn * back, part->getScale());
        return true;
    };
    for (const char* name : {"CHEST", "UPPER_BACK", "LEFT_PEC", "RIGHT_PEC", "LEFT_HANDLE", "RIGHT_HANDLE", "L_CLAVICLE", "R_CLAVICLE", "NECK", "HEAD"})
    {
        AeloHair::Ball one;
        if (!find(name, one)) continue;
        result.balls.push_back(one);     // So that another shape is seen.
        flesh.parts.emplace_back().ball = one;
        flesh.round.push_back(AeloCloth::Trunk);
    }
    for (S32 side = 0; side < 2; ++side)
    {
        AeloHair::Ball upper, fore;
        std::array<Vec, 3> at;
        bool all = find(side ? "R_UPPER_ARM" : "L_UPPER_ARM", upper) && find(side ? "R_LOWER_ARM" : "L_LOWER_ARM", fore);
        S32 k = 0;
        for (const char* name : {side ? "mShoulderRight" : "mShoulderLeft", side ? "mElbowRight" : "mElbowLeft", side ? "mWristRight" : "mWristLeft"})
        {
            auto* joint = avatar.getJoint(name);
            if (joint) at[k++] = toHair((upright(*joint).at - carrier.at) * back);
            else all = false;
        }
        if (!all) continue;
        result.balls.push_back(upper);
        result.balls.push_back(fore);
        // As thick as it is across: the longest side lies along the arm.
        const auto thick = [](const AeloHair::Ball& one) { const Vec r = one.radius; return llmax(llmin(r.x, r.y), llmin(llmax(r.x, r.y), r.z)); };
        const F32 a = thick(upper), b = thick(fore);
        for (S32 i = 0; i < 2; ++i)
        {
            auto& one = flesh.parts.emplace_back();
            one.ball = i ? fore : upper;
            one.a = at[i];
            one.b = at[i + 1];
            one.ra = i ? (a + b) * .5f : a;
            one.rb = i ? b * .8f : (a + b) * .5f;
            flesh.round.push_back(side ? AeloCloth::RightArm : AeloCloth::LeftArm);
        }
    }
    return result;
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
void keepUsed(std::vector<Skin>& skins, const std::vector<Space>& spaces)
{
    for (auto& skin : skins) skin.used.assign(skin.used.size(), false);
    for (const auto& space : spaces)
        if (space.skin >= 0)
            for (const auto& track : space.tracks)
                for (S32 k = 0; k < mostFollowed; ++k) if (track.weight[k] > 0.f) skins[space.skin].used[track.joint[k]] = true;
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

bool readableFace(const LLVolumeFace& face, bool rigged)
{
    return face.mPositions && face.mNumVertices > 0 && (!rigged || face.mWeights);
}

// What an item is made of and what it hangs from.
struct Look
{
    const char* problem = nullptr;       // why it cannot swing
    LLJoint* joint = nullptr;
    std::string bone;
    bool rigged = false;
    S32 points = 0;
    std::vector<LLVOVolume*> parts;
};
Look look(LLVOAvatar& avatar, LLViewerObject& root, LLViewerJointAttachment& point, const std::string& known, S32 most)
{
    Look result;
    auto& parts = result.parts;
    bool loading = false;
    std::size_t fittedPoints = 0, rigidPoints = 0;
    const auto visit = [&](LLViewerObject* object)
    {
        auto* part = dynamic_cast<LLVOVolume*>(object);
        if (!part || part->isDead()) return;
        if (part->isAnimatedObject()) { result.problem = "This item already moves by itself."; return; }
        if (part->isFlexible()) return;
        const auto* volume = part->getVolume();
        if (!volume || !part->mDrawable || (part->isMesh() && !volume->isMeshAssetLoaded())) { loading = true; return; }
        const bool rigged = part->isRiggedMesh();
        const S32 drawableFaces = part->mDrawable->getNumFaces();
        std::size_t count = 0;
        bool shown = false;
        for (S32 f = 0; f < volume->getNumVolumeFaces(); ++f)
        {
            if (!visibleFace(*part, f)) continue;
            shown = true;
            const auto& face = volume->getVolumeFace(f);
            if (f < drawableFaces && readableFace(face, rigged)) count += face.mNumVertices;
        }
        if (!shown) return;
        result.rigged |= rigged;
        if (!count || (rigged && !fits(*part))) { loading = true; return; }
        if (rigged) fittedPoints += count;
        else rigidPoints += count;
        parts.push_back(part);
    };
    visit(&root);
    for (const auto& child : root.getChildren()) visit(child.get());
    if (result.problem) return result;
    if (parts.empty())
    {
        result.problem = loading ? "Still loading. Try again in a moment." : "Nothing in this item can swing.";
        return result;
    }
    // An unrigged prim beside a fitted mesh is only its handle.
    const auto points = result.rigged ? fittedPoints : rigidPoints;
    if (points > std::size_t(most)) { result.problem = tooDetailed; return result; }
    result.points = S32(points);
    if (result.rigged)
    {
        parts.erase(std::remove_if(parts.begin(), parts.end(), [](LLVOVolume* part) { return !part->isRiggedMesh(); }), parts.end());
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
        const S32 faces = llmin(part->mDrawable->getNumFaces(), volume->getNumVolumeFaces());
        mix(std::size_t(faces));
        for (S32 f = 0; f < faces; ++f)
        {
            const auto& face = volume->getVolumeFace(f);
            mix(reinterpret_cast<std::size_t>(face.mPositions));
            mix(std::size_t(face.mNumVertices) * 2 + (readableFace(face, item.rigged) && visibleFace(*part, f) ? 1 : 0));
        }
        if (!item.rigged) matrix(part->getRelativeXform());
    }
    return hash;
}

// How far a line has carried something that holds on to it, in body axes.
Vec carried(const Worn& worn, const AeloJewelry::Grip& on, bool next)
{
    Vec moved;
    for (const auto* grip = &on; grip->line >= 0; grip = &worn.lines[grip->line].fit.on)
    {
        const auto& line = worn.lines[grip->line];
        moved = moved + AeloHang::offsetAt((next ? line.next : line.shape).offset, grip->hold);
    }
    return moved;
}
// Where the front of a necklace is this frame, and where each charm hangs.
void settle(Worn& worn)
{
    constexpr S32 steps = AeloHang::nodes + 1;
    for (std::size_t l = 0; l < worn.lines.size(); ++l)
    {
        auto& line = worn.lines[l];
        const auto& space = worn.spaces[line.space];
        if (space.skin < 0) continue;
        const auto& fitted = line.fit.lies;
        for (S32 i = 0; i < steps; ++i)
        {
            const auto frame = posed(worn.skins[space.skin], space.tracks[l * steps + i]);
            line.lies.left[i] = frame.at(line.held.left[i]);
            line.lies.right[i] = frame.at(line.held.right[i]);
            line.depth[i] = line.fit.depth[i] + (line.lies.left[i].z + line.lies.right[i].z - fitted.left[i].z - fitted.right[i].z) * .5f;
        }
    }
    for (std::size_t c = 0; c < worn.charms.size(); ++c)
    {
        auto& charm = worn.charms[c];
        const auto& space = worn.spaces[charm.space];
        if (space.skin >= 0) charm.pivot = posed(worn.skins[space.skin], space.tracks[worn.lines.size() * steps + c]).at(charm.held);
    }
}
// The table of steps that the points of one part follow: every step of every
// line, then each charm, in that part's own space.
std::size_t rowsOf(const Worn& worn, const Space&) { return worn.lines.size() * (AeloHang::nodes + 1) + worn.charms.size(); }
void put(AeloBend::Row& row, S32 k, Vec v)
{
    row.at[k][0] = v.x;
    row.at[k][1] = v.y;
    row.at[k][2] = v.z;
    row.at[k][3] = 0.f;
}
void tabulate(const Worn& worn, const Space& space, AeloBend::Row* rows)
{
    constexpr S32 steps = AeloHang::nodes + 1;
    for (std::size_t l = 0; l < worn.lines.size(); ++l)
        for (S32 i = 0; i < steps; ++i, ++rows)
        {
            // A metre along each body axis.
            AeloHair::Frame back = space.back;
            if (space.skin >= 0 && !posed(worn.skins[space.skin], space.tracks[l * steps + i]).inverse(back)) back = {};
            const auto& shape = worn.lines[l].shape;
            const F32 size = 1.f / llmax(1.e-6f, AeloHang::length(back.x));
            const Vec at = shape.offset[i], slope = shape.slope[i];
            put(*rows, 0, back.x * at.x + back.y * at.y);
            put(*rows, 1, back.z * at.z);
            put(*rows, 2, back.z * (size * slope.x));
            put(*rows, 3, back.x * (size * -slope.z));
            put(*rows, 4, {});
        }
    for (std::size_t c = 0; c < worn.charms.size(); ++c, ++rows)
    {
        const auto& charm = worn.charms[c];
        auto to = space.to, back = space.back;
        if (space.skin >= 0)
        {
            to = posed(worn.skins[space.skin], space.tracks[worn.lines.size() * steps + c]);
            if (!to.inverse(back)) to = back = {};
        }
        const auto frame = back.after(AeloJewelry::swung(charm.fit, charm.at, charm.pivot, carried(worn, charm.fit.on, false))).after(to);
        put(*rows, 0, frame.x);
        put(*rows, 1, frame.y);
        put(*rows, 2, frame.z);
        put(*rows, 3, frame.o);
        put(*rows, 4, {});
    }
}

// The table of steps for clothing: every node of its net, then the places of
// the rest of it. Those are there twice, as a point lies between two steps.
std::size_t rowsOf(const Drape&, const Space& space) { return AeloCloth::nets + space.places.size() * 2; }
void tabulate(const Drape& worn, const Space& space, AeloBend::Row* rows)
{
    const auto fill = [&](std::size_t row, const AeloHair::Frame& bone)
    {
        auto to = space.to, back = space.back;
        if (space.skin >= 0)
        {
            to = posed(worn.skins[space.skin], space.tracks[row]);
            if (!to.inverse(back)) to = back = {};
        }
        const auto frame = back.after(bone).after(to);
        put(rows[row], 0, frame.x);
        put(rows[row], 1, frame.y);
        put(rows[row], 2, frame.z);
        put(rows[row], 3, frame.o);
        put(rows[row], 4, {});
    };
    for (const S32 column : space.lines)
        for (S32 a = AeloCloth::at(column, 0), end = a + AeloCloth::levels; a < end; ++a) fill(a, worn.bones[a]);
    for (std::size_t k = 0; k < space.places.size(); ++k)
    {
        const std::size_t row = AeloCloth::nets + k * 2;
        fill(row, worn.placeBones[space.places[k]]);
        rows[row + 1] = rows[row];
    }
}

// Reads the item as fitted. Only copies it: the rest is a worker's job.
std::shared_ptr<Job> read(LLVOAvatar& avatar, const Look& item, const Carrier& carrier, const LLMatrix4& placed, Type type)
{
    auto job = std::make_shared<Job>();
    job->type = type;
    const bool jewelry = type == Type::Jewelry;
    const auto trunk = [](const std::string& bone) { return bone == "mChest" || bone == "mNeck" || bone == "mTorso"; };
    for (auto* part : item.parts)
    {
        LLMatrix4 place = part->getRelativeXform();
        Space space;
        space.object = part->getID();
        if (item.rigged)
        {
            // A bracelet in the same set stays on its arm.
            const std::string bone = jewelry ? mainBone(*part) : std::string();
            if (jewelry && bone != item.bone && !(trunk(bone) && trunk(item.bone))) continue;
            std::copy_n(part->getSkinInfo()->mBindShapeMatrix.getF32ptr(), 16, &place.mMatrix[0][0]);
            Skin skin;
            skin.object = part->getID();
            if (!(type == Type::Clothes ? stand(avatar, *part, carrier.at, skin) : follow(avatar, *part, carrier, skin))) continue;
            space.skin = S32(job->skins.size());
            job->skins.push_back(std::move(skin));
            if (type == Type::Clothes)
            {
                auto& low = job->lowered.emplace_back();
                low.object = part->getID();
                if (!stand(avatar, *part, carrier.at, low, true)) low = job->skins.back();
            }
        }
        else space.to = hairFrame(placed);
        Job::Made made;
        if (item.rigged && type == Type::Clothes)
            for (const auto& name : part->getSkinInfo()->mJointNames) made.limb.push_back(limbOf(name));
        made.place = {vec(place.mMatrix[0]), vec(place.mMatrix[1]), vec(place.mMatrix[2]), vec(place.mMatrix[3])};
        if (!axes(place, made.nx, made.ny, made.nz) || !space.to.inverse(space.back)) continue;
        const auto* volume = part->getVolume();
        const S32 faces = llmin(part->mDrawable->getNumFaces(), volume->getNumVolumeFaces());
        for (S32 f = 0; f < faces; ++f)
        {
            const auto& face = volume->getVolumeFace(f);
            if (!visibleFace(*part, f) || !readableFace(face, item.rigged)) continue;
            auto& raw = job->faces.emplace_back();
            raw.slot.object = part->getID();
            raw.slot.face = f;
            raw.slot.source = face.mPositions;
            raw.slot.count = face.mNumVertices;
            raw.slot.space = S32(job->spaces.size());
            const auto copy = [&face](std::vector<F32>& to, const LLVector4a* from)
            {
                if (!from) return;
                to.resize(std::size_t(face.mNumVertices) * 4);
                std::memcpy(to.data(), from, to.size() * sizeof(F32));
            };
            copy(raw.places, face.mPositions);
            copy(raw.normals, face.mNormals);
            if (space.skin >= 0) copy(raw.weights, face.mWeights);
            if (face.mIndices && face.mNumIndices > 0) raw.triangles.assign(face.mIndices, face.mIndices + face.mNumIndices);
        }
        job->spaces.push_back(std::move(space));
        job->made.push_back(made);
    }
    return job;
}

// ---- On a worker -----------------------------------------------------------

// What a step follows, counted over all the points near it.
struct Tally
{
    S32 joints = 0;
    std::vector<F32> sum;                // for each step, every joint
    void add(std::size_t step, const F32* packed, F32 share)
    {
        if (!joints || !(share > 0.f)) return;
        if (sum.size() < (step + 1) * joints) sum.resize((step + 1) * joints);
        eachWeight(packed, joints, [&](S32 joint, F32 much) { sum[step * joints + joint] += much * share; });
    }
    F32 of(std::size_t from, std::size_t steps) const
    {
        const std::size_t a = llmin(from * joints, sum.size()), b = llmin((from + steps) * joints, sum.size());
        return std::accumulate(sum.begin() + a, sum.begin() + b, 0.f);
    }
};
// Keeps a face whose points move, and remembers four of them.
void keep(Job& job, Slot& slot, S32 lowest)
{
    slot.span = AeloBend::moving(slot.points);
    if (!slot.span.count) return;
    slot.probe = {lowest, 0, slot.count / 2, slot.count - 1};
    job.pieces.push_back(std::move(slot));
}

// Every point of the hair holds on to its own strand.
void hookHair(Job& job, const std::vector<std::size_t>& first)
{
    const auto& rig = job.rig;
    const std::size_t lines = rig.lines.size();
    job.holds.assign(lines, {});
    if (rig.hooks.empty()) return;
    std::vector<F32> heaviest(lines, 0.f);
    for (std::size_t s = 0; s < job.spaces.size(); ++s)
    {
        auto& space = job.spaces[s];
        Tally tally;
        if (space.skin >= 0) tally.joints = S32(job.skins[space.skin].now.size());
        std::vector<S32> slots(lines, -1);
        std::vector<F32> much;           // of each strand it uses
        for (std::size_t f = 0; f < job.faces.size(); ++f)
        {
            auto& raw = job.faces[f];
            if (raw.slot.space != S32(s)) continue;
            S32 lowest = -1;
            F32 most = -1.f;
            for (S32 i = 0; i < raw.slot.count; ++i)
            {
                const auto& hook = rig.hooks[first[f] + i];
                if (hook.line < 0) continue;
                auto& at = raw.slot.points[i];
                const S32 step = llclamp(S32(hook.along), 0, AeloHair::nodes - 2);
                at.along = hook.along - F32(step);
                const auto holds = [&](S32 line, F32 share)
                {
                    if (slots[line] < 0)
                    {
                        slots[line] = S32(space.lines.size());
                        space.lines.push_back(line);
                        much.push_back(0.f);
                    }
                    const S32 row = slots[line] * AeloHair::nodes + step;
                    much[slots[line]] += share;
                    if (tally.joints)
                    {
                        tally.add(row, &raw.weights[std::size_t(i) * 4], share * (1.f - at.along));
                        tally.add(row + 1, &raw.weights[std::size_t(i) * 4], share * at.along);
                    }
                    return U16(row);
                };
                if (hook.shared < 0)
                {
                    at.kind = AeloBend::Rope;
                    at.step[0] = holds(hook.line, 1.f);
                }
                else
                {
                    // A solid piece only shifts: its points are far from any one strand.
                    at.kind = AeloBend::Shift;
                    const auto& shared = rig.shared[hook.shared];
                    for (S32 k = 0; k < AeloHair::mostPulls; ++k)
                    {
                        if (!(shared.weight[k] > 0.f)) continue;
                        at.step[k] = holds(shared.line[k], shared.weight[k]);
                        at.share[k] = AeloBend::part(shared.weight[k]);
                    }
                }
                if (hook.along > most) { most = hook.along; lowest = i; }
            }
            if (lowest >= 0) keep(job, raw.slot, lowest); // Otherwise all of it lies on the head.
        }
        if (!tally.joints || space.lines.empty()) continue;
        tally.sum.resize(space.lines.size() * AeloHair::nodes * tally.joints);
        space.tracks = tracksOf(tally.sum, tally.joints, AeloHair::nodes);
        // A strand is measured on the part that has most of it.
        for (std::size_t k = 0; k < space.lines.size(); ++k)
        {
            F32& best = heaviest[space.lines[k]];
            if (much[k] <= best) continue;
            best = much[k];
            job.holds[space.lines[k]] = {S32(s), S32(k)};
        }
    }
    for (std::size_t line = 0; line < lines; ++line)
        for (S32 i = 0; i < AeloHair::nodes; ++i)
        {
            const Vec at = rig.lines[line].rest[i];
            const auto& holds = job.holds[line];
            AeloHair::Frame back;
            const bool fitted = holds.space >= 0
                && posed(job.skins[job.spaces[holds.space].skin], job.spaces[holds.space].tracks[holds.slot * AeloHair::nodes + i]).inverse(back);
            job.rest.push_back(at);
            job.bind.push_back(fitted ? back.at(at) : at);
        }
}

// Every loose point of clothing holds on to the two columns beside it. Above
// the waist, on the sleeves and the legs, to the places nearest to it.
void hookCloth(Job& job, const std::vector<std::size_t>& first)
{
    using AeloCloth::around;
    using AeloCloth::levels;
    auto& rig = job.cloth.rig;
    const auto& places = job.cloth.places;
    job.columns.assign(around, -1);
    job.sewn.assign(places.size(), {});
    if (rig.problem) { job.problem = rig.problem; return; }
    std::vector<F32> heaviest(around, 0.f), fullest(places.size(), 0.f);
    for (std::size_t s = 0; s < job.spaces.size(); ++s)
    {
        auto& space = job.spaces[s];
        Tally tally, spots;
        if (space.skin >= 0) tally.joints = spots.joints = S32(job.skins[space.skin].now.size());
        std::vector<F32> much(around, 0.f), each;
        std::vector<S32> slots(places.size(), -1);
        for (std::size_t f = 0; f < job.faces.size(); ++f)
        {
            auto& raw = job.faces[f];
            if (raw.slot.space != S32(s)) continue;
            S32 lowest = -1;
            F32 most = -2.f;
            for (S32 i = 0; i < raw.slot.count; ++i)
            {
                const auto& hook = rig.hooks[first[f] + i];
                auto& at = raw.slot.points[i];
                if (hook.column < 0)
                {
                    const auto& grip = job.cloth.grips[first[f] + i];
                    if (grip.node[0] < 0) continue;
                    at.kind = AeloBend::Cloth;
                    at.along = 0.f;
                    S32 left = 65535;
                    for (S32 k = 3; k >= 0; --k)
                    {
                        if (grip.node[k] < 0) continue;
                        // Together exactly one, so a place that rests moves nothing.
                        at.share[k] = U16(k ? llmin(left, S32(AeloBend::part(grip.share[k]))) : left);
                        left -= at.share[k];
                        if (!at.share[k]) continue;
                        S32& slot = slots[grip.node[k]];
                        if (slot < 0)
                        {
                            slot = S32(space.places.size());
                            space.places.push_back(grip.node[k]);
                            each.push_back(0.f);
                        }
                        at.step[k] = U16(AeloCloth::nets + slot * 2);
                        const F32 share = AeloBend::whole(at.share[k]);
                        each[slot] += share;
                        if (spots.joints) spots.add(std::size_t(slot) * 2, &raw.weights[std::size_t(i) * 4], share);
                    }
                    if (most < -1.f) { most = -1.f; lowest = i; }
                    continue;
                }
                const S32 level = llclamp(S32(hook.level), 0, levels - 2);
                at.kind = AeloBend::Cloth;
                at.along = hook.level - F32(level);
                at.share[0] = AeloBend::part(1.f - hook.across);
                at.share[1] = U16(65535 - at.share[0]);
                for (S32 k = 0; k < 2; ++k)
                {
                    const S32 row = AeloCloth::at(hook.column + k, level);
                    at.step[k] = U16(row);
                    if (!at.share[k]) continue;
                    const F32 share = AeloBend::whole(at.share[k]);
                    much[row / levels] += share;
                    if (!tally.joints) continue;
                    tally.add(row, &raw.weights[std::size_t(i) * 4], share * (1.f - at.along));
                    tally.add(row + 1, &raw.weights[std::size_t(i) * 4], share * at.along);
                }
                if (hook.level > most) { most = hook.level; lowest = i; }
            }
            if (lowest >= 0) keep(job, raw.slot, lowest); // Otherwise none of it is loose.
        }
        for (S32 c = 0; c < around; ++c)
        {
            if (much[c] <= 0.f) continue;
            space.lines.push_back(c);
            if (much[c] > heaviest[c]) { heaviest[c] = much[c]; job.columns[c] = S32(s); }
        }
        for (std::size_t k = 0; k < each.size(); ++k)
        {
            const S32 place = space.places[k];
            if (each[k] > fullest[place]) { fullest[place] = each[k]; job.sewn[place].holds = {S32(s), S32(k)}; }
        }
        if (!tally.joints || (space.lines.empty() && space.places.empty())) continue;
        tally.sum.resize(std::size_t(AeloCloth::nets) * tally.joints);
        space.tracks = tracksOf(tally.sum, tally.joints, levels);
        spots.sum.resize(space.places.size() * 2 * spots.joints);
        const auto more = tracksOf(spots.sum, spots.joints, 2);
        space.tracks.insert(space.tracks.end(), more.begin(), more.end());
    }
    for (S32 a = 0; a < AeloCloth::nets; ++a)
    {
        const S32 c = a / levels, s = job.columns[c];
        if (s < 0) rig.net.there[c] = false;
        const Vec at = rig.net.rest[a];
        AeloHair::Frame back;
        const bool fitted = s >= 0 && job.spaces[s].skin >= 0 && posed(job.skins[job.spaces[s].skin], job.spaces[s].tracks[a]).inverse(back);
        job.rest.push_back(at);
        job.bind.push_back(fitted ? back.at(at) : at);
    }
    for (std::size_t i = 0; i < places.size(); ++i)
    {
        auto& sewn = job.sewn[i];
        sewn.bind = places[i].rest;
        sewn.out = places[i].out;
        const auto& on = sewn.holds;
        AeloHair::Frame back;
        if (on.space < 0 || job.spaces[on.space].skin < 0
            || !posed(job.skins[job.spaces[on.space].skin], job.spaces[on.space].tracks[AeloCloth::nets + on.slot * 2]).inverse(back)) continue;
        sewn.bind = back.at(sewn.bind);
        sewn.out = back.turn(sewn.out);
    }
    if (job.pieces.empty()) job.problem = "Nothing in this can move.";
}

// Every point of a necklace hangs on its line, or on a charm of that line.
void hookJewelry(Job& job, const AeloJewelry::Rig& rig, const std::vector<std::size_t>& first)
{
    constexpr S32 steps = AeloHang::nodes + 1;
    const std::size_t lines = rig.lines.size(), charms = rig.charms.size();
    for (const auto& line : rig.lines) job.lines.emplace_back().fit = line;
    for (const auto& charm : rig.charms) job.charms.emplace_back().fit = charm;
    std::vector<F32> heaviest(lines + charms, 0.f);
    const auto step = [](AeloHang::Hold hold, F32& along)
    {
        const S32 node = llmin(S32(hold.at), AeloHang::nodes - 1);
        along = hold.at - F32(node);
        return node;
    };
    for (std::size_t s = 0; s < job.spaces.size(); ++s)
    {
        auto& space = job.spaces[s];
        Tally hang, swing;
        if (space.skin >= 0) hang.joints = swing.joints = S32(job.skins[space.skin].now.size());
        std::vector<F32> much(lines + charms, 0.f);
        for (std::size_t f = 0; f < job.faces.size(); ++f)
        {
            auto& raw = job.faces[f];
            if (raw.slot.space != S32(s)) continue;
            S32 lowest = 0;
            F32 most = -1.f;
            for (S32 i = 0; i < raw.slot.count; ++i)
            {
                const auto& hook = rig.hooks[first[f] + i];
                auto& at = raw.slot.points[i];
                const F32* packed = hang.joints ? &raw.weights[std::size_t(i) * 4] : nullptr;
                F32 low = hook.hold.at;
                if (hook.charm >= 0)
                {
                    at.kind = AeloBend::Swing;
                    at.step[0] = U16(lines * steps + hook.charm);
                    much[lines + hook.charm] += 1.f;
                    swing.add(hook.charm, packed, 1.f);
                    low = F32(steps);
                }
                else
                {
                    const auto& on = rig.lines[hook.line].on;
                    much[hook.line] += 1.f;
                    hang.add(hook.line * steps + S32(hook.hold.at + .5f), packed, hook.hold.front + .02f);
                    if (hook.hold.at > 0.f || on.line >= 0)
                    {
                        at.kind = AeloBend::Chain;
                        at.step[0] = U16(hook.line * steps + step(hook.hold, at.along));
                        at.share[0] = AeloBend::part(hook.hold.front);
                    }
                    if (on.line >= 0)
                    {
                        F32 along = 0.f;
                        at.step[1] = U16(on.line * steps + step(on.hold, along));
                        at.share[1] = AeloBend::part(along);
                        at.share[2] = AeloBend::part(on.hold.front);
                        at.share[3] = 65535;
                    }
                }
                if (low > most) { most = low; lowest = i; }
            }
            keep(job, raw.slot, lowest);
        }
        if (hang.joints)
        {
            hang.sum.resize(lines * steps * hang.joints);
            swing.sum.resize(charms * swing.joints);
            space.tracks = tracksOf(hang.sum, hang.joints, steps);
            const auto more = tracksOf(swing.sum, swing.joints, 1);
            space.tracks.insert(space.tracks.end(), more.begin(), more.end());
        }
        // Each is measured on the part that has most of it.
        for (std::size_t k = 0; k < much.size(); ++k)
        {
            if (much[k] <= heaviest[k]) continue;
            heaviest[k] = much[k];
            (k < lines ? job.lines[k].space : job.charms[k - lines].space) = S32(s);
        }
    }
    for (std::size_t l = 0; l < lines; ++l)
    {
        auto& line = job.lines[l];
        line.lies = line.held = line.fit.lies;
        line.depth = line.fit.depth;
        const auto& space = job.spaces[line.space];
        if (space.skin < 0) continue;
        for (S32 i = 0; i < steps; ++i)
        {
            AeloHair::Frame back;
            if (!posed(job.skins[space.skin], space.tracks[l * steps + i]).inverse(back)) { job.pieces.clear(); return; }
            line.held.left[i] = back.at(line.fit.lies.left[i]);
            line.held.right[i] = back.at(line.fit.lies.right[i]);
        }
    }
    for (std::size_t c = 0; c < charms; ++c)
    {
        auto& charm = job.charms[c];
        charm.held = charm.pivot = charm.fit.pivot;
        const auto& space = job.spaces[charm.space];
        if (space.skin < 0) continue;
        AeloHair::Frame back;
        if (!posed(job.skins[space.skin], space.tracks[lines * steps + c]).inverse(back)) { job.pieces.clear(); return; }
        charm.held = back.at(charm.fit.pivot);
    }
}

template<class T> void letGo(std::vector<T>& what) { std::vector<T>().swap(what); }
// Works out what an item is made of and what each of its points follows.
void work(Job& job)
{
    std::vector<Vec> points, normals;
    std::vector<std::uint32_t> triangles;
    std::vector<std::size_t> first;
    // Avoid growing and copying multi-million-element vectors during fitting.
    std::size_t vertices = 0, indices = 0;
    for (const auto& raw : job.faces)
    {
        vertices += raw.slot.count;
        indices += raw.triangles.size();
    }
    if (job.stop) return;
    points.reserve(vertices);
    const bool hair = job.type == Type::Hair;
    if (hair) normals.reserve(vertices);
    triangles.reserve(indices);
    first.reserve(job.faces.size());
    Vec low{F32_MAX, F32_MAX, F32_MAX}, high = low * -1.f;
    for (auto& raw : job.faces)
    {
        if (job.stop) return;
        const auto& space = job.spaces[raw.slot.space];
        const auto& made = job.made[raw.slot.space];
        first.push_back(points.size());
        for (const U16 i : raw.triangles) triangles.push_back(std::uint32_t(first.back()) + i);
        raw.slot.points.resize(raw.slot.count);
        for (S32 i = 0; i < raw.slot.count; ++i)
        {
            const std::size_t at = std::size_t(i) * 4;
            const Vec local = made.place.at(vec(&raw.places[at]));
            Vec normal;
            if (!raw.normals.empty())
            {
                const Vec n = vec(&raw.normals[at]);
                normal = {AeloHang::dot(made.nx, n), AeloHang::dot(made.ny, n), AeloHang::dot(made.nz, n)};
            }
            auto& point = raw.slot.points[i];
            point.place[0] = local.x;
            point.place[1] = local.y;
            point.place[2] = local.z;
            AeloBend::setNormal(point, normal.x, normal.y, normal.z);
            const auto to = space.skin >= 0 ? posed(job.skins[space.skin], &raw.weights[at]) : space.to;
            const Vec body = to.at(local);
            if (!AeloHang::whole(local) || !AeloHang::whole(body)) return;
            points.push_back(body);
            if (hair) normals.push_back(to.turn(normal));
            low = {llmin(low.x, body.x), llmin(low.y, body.y), llmin(low.z, body.z)};
            high = {llmax(high.x, body.x), llmax(high.y, body.y), llmax(high.z, body.z)};
        }
        letGo(raw.places);
        letGo(raw.normals);
        letGo(raw.triangles);
    }
    if (points.empty()) { job.problem = "Still being fitted. Try again in a moment."; return; }
    const F32 size = AeloHang::length(high - low);
    if (job.type == Type::Clothes)
    {
        if (size > 5.f) { job.problem = "This is too large to move as clothing."; return; }
        AeloCloth::Cut cut;
        if (!job.skins.empty())
        {
            cut.limbs.reserve(points.size());
            for (const auto& raw : job.faces)
            {
                const auto& limb = job.made[raw.slot.space].limb;
                for (S32 i = 0; i < raw.slot.count; ++i)
                {
                    F32 by[6] = {}, all = 1.e-6f;
                    if (!raw.weights.empty() && !limb.empty())
                        eachWeight(&raw.weights[std::size_t(i) * 4], S32(limb.size()), [&](S32 joint, F32 share) { by[limb[joint]] += share; all += share; });
                    cut.limbs.push_back({by[ArmLeft] / all, by[ArmRight] / all, by[OnHead] / all, by[LegLeft] / all, by[LegRight] / all});
                }
            }
        }
        cut.mesh.points = std::move(points);
        cut.mesh.triangles = std::move(triangles);
        cut.mesh.body.assign(job.body.balls.begin(), job.body.balls.begin() + llmin(job.body.balls.size(), std::size_t(8)));
        cut.mesh.waist = job.waist;
        cut.mesh.name = job.name;
        cut.flesh = job.body.flesh;
        cut.neck = job.neck;
        cut.from = job.from;
        job.cloth = AeloCloth::findGarment(cut, &job.stop);
        if (!job.stop && job.cloth.cape && !job.lowered.empty() && job.lowered.size() == job.skins.size())
        {
            // With the arms out it is spread over them. Look again at how it
            // hangs when they are down: that is the shape its net should have.
            job.skins = std::move(job.lowered);
            for (std::size_t f = 0; f < job.faces.size() && !job.stop; ++f)
            {
                const auto& raw = job.faces[f];
                const auto& space = job.spaces[raw.slot.space];
                for (S32 i = 0; i < raw.slot.count; ++i)
                {
                    const auto to = space.skin >= 0 ? posed(job.skins[space.skin], &raw.weights[std::size_t(i) * 4]) : space.to;
                    const auto& place = raw.slot.points[i].place;
                    cut.mesh.points[first[f] + i] = to.at({place[0], place[1], place[2]});
                }
            }
            cut.cape = true;
            if (!job.stop) job.cloth = AeloCloth::findGarment(cut, &job.stop);
        }
        letGo(job.lowered);
        if (!job.stop) hookCloth(job, first);
        letGo(job.cloth.rig.hooks);
        letGo(job.cloth.grips);
    }
    else if (hair)
    {
        if (size > 2.2f) { job.problem = "This is too large to move as hair."; return; }
        AeloHair::Mesh mesh;
        mesh.points = std::move(points);
        mesh.normals = std::move(normals);
        mesh.triangles = std::move(triangles);
        mesh.head = job.head;
        mesh.name = job.name;
        job.rig = AeloHair::findStrands(mesh, &job.stop);
        if (!job.stop) hookHair(job, first);
        letGo(job.rig.hooks);
        letGo(job.rig.shared);
        if (job.pieces.empty()) job.problem = "This lies flat on the head, so there is nothing to move.";
    }
    else
    {
        if (size > .8f || high.y - low.y < .004f) return;
        AeloJewelry::Mesh mesh;
        mesh.points = std::move(points);
        mesh.triangles = std::move(triangles);
        mesh.pinned = job.hold * .01f;
        mesh.chest = job.chest;
        const auto rig = AeloJewelry::find(mesh, &job.stop);
        if (!job.stop && !rig.lines.empty()) hookJewelry(job, rig, first);
    }
    keepUsed(job.skins, job.spaces);
}
void start(Loading& worn, std::shared_ptr<Job> job)
{
    worn.drop();
    worn.job = job;
    const auto run = [job]
    {
        if (!job->stop) work(*job);
        letGo(job->faces);
        job->done = true;
    };
    const auto worker = LL::WorkQueue::getInstance("General");
    if (!worker || !worker->post(run)) run();
}

// ---- Back on the main thread ------------------------------------------------

// True once it is all there: the card takes a large mesh over a few frames.
bool arrived(Loading& worn, const std::vector<Slot>& before)
{
    if (!worn.job || !worn.job->done) return false;
    auto& job = *worn.job;
    if (!job.known)
    {
        job.known = true;
        for (auto& piece : job.pieces)
        {
            // Remember which points told how the same face was left.
            for (const auto& old : before)
                if (old.object == piece.object && old.source == piece.source && old.count == piece.count && old.face == piece.face) piece.probe = old.probe;
            for (S32 i = 0; i < 4; ++i)
            {
                piece.probed[i] = piece.points[piece.probe[i]];
                piece.fitted[i] = piece.written[i] = vec(piece.probed[i].place);
            }
        }
    }
    if (state.card != State::Able) return true;
    while (job.sent < job.pieces.size())
    {
        auto& piece = job.pieces[job.sent];
        // A face must be uploaded whole. Defer it if it would exceed the
        // remaining budget, but always let the first face make progress.
        if (piece.count > state.sendable && state.sendable != sentAtOnce) return false;
        ++job.sent;
        state.sendable -= piece.count;
        const Aside aside;
        piece.mesh = card().load(piece.points);
        if (piece.mesh) letGo(piece.points);
    }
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
// The new points take the place of the old ones. A point that moved before
// and stays still now has to go home, so the faces start afresh.
void replace(std::vector<Slot>& pieces, std::vector<Slot>& with)
{
    for (auto& piece : with)
        for (const auto& old : pieces)
            if (old.object == piece.object && old.source == piece.source && old.count == piece.count && old.face == piece.face
                && old.probe == piece.probe) piece.written = old.written;
    retire(pieces);
    pieces = std::move(with);
}

// Finds one face in its vertex buffer. Only lets points be written over that
// are still as they were fitted or as this last left them, so a buffer that
// the viewer is rebuilding or has handed to something else is never touched.
struct Place
{
    U8* places = nullptr;                // where the processor writes
    U8* normals = nullptr;
    U8* now = nullptr;
    U32 buffer = 0;                      // and the card
    std::size_t placesAt = 0, normalsAt = 0;
    bool lit = false;
    Vec read(S32 index) const
    {
        F32 at[3];
        std::memcpy(at, now + sizeof(LLVector4a) * index, sizeof(at));
        return vec(at);
    }
};
// The name of a vertex buffer, which the viewer keeps to itself.
struct NameOf
{
    typedef U32 LLVertexBuffer::* Member;
    friend Member member(NameOf);
};
template<class Tag, typename Tag::Member M> struct Reveal { friend typename Tag::Member member(Tag) { return M; } };
template struct Reveal<NameOf, &LLVertexBuffer::mGLBuffer>;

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

    out.placesAt = buffer->getOffset(LLVertexBuffer::TYPE_VERTEX) + sizeof(LLVector4a) * face->getGeomIndex();
    out.now = buffer->getMappedData() + out.placesAt;
    out.buffer = buffer->*member(NameOf());
    out.lit = buffer->hasDataType(LLVertexBuffer::TYPE_NORMAL);
    if (out.lit) out.normalsAt = buffer->getOffset(LLVertexBuffer::TYPE_NORMAL) + sizeof(LLVector4a) * face->getGeomIndex();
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
    // A Mac sends a whole new buffer whenever any part of it changed, without
    // what the card wrote in the old one.
    if (ours && piece.serial == serial && (!piece.mesh || piece.buffer == out.buffer)) return false;
    piece.serial = serial;
    piece.buffer = out.buffer;
    if (fitted && resting)
    {
        piece.written = piece.fitted;
        return false;
    }
    if (piece.mesh) return true;
    out.places = buffer->mapVertexBuffer(LLVertexBuffer::TYPE_VERTEX, face->getGeomIndex(), count);
    out.normals = out.lit
        ? buffer->mapVertexBuffer(LLVertexBuffer::TYPE_NORMAL, face->getGeomIndex(), count) : nullptr;
    return out.places != nullptr;
}

// The steps of hair: every one of every strand a part uses, in its own space.
std::size_t rowsOf(const Locks&, const Space& space) { return space.lines.size() * AeloHair::nodes; }
void tabulate(const Locks& worn, const Space& space, AeloBend::Row* rows)
{
    for (std::size_t slot = 0; slot < space.lines.size(); ++slot)
        for (S32 n = 0; n < AeloHair::nodes; ++n, ++rows)
        {
            const S32 line = space.lines[slot], i = line * AeloHair::nodes + n;
            // A strand bends like its guide, round its own place. A fitted
            // mesh is bent before the bones move it, so undo those first.
            auto to = space.to, back = space.back;
            if (space.skin >= 0)
            {
                to = posed(worn.skins[space.skin], space.tracks[slot * AeloHair::nodes + n]);
                if (!to.inverse(back)) to = back = {};
            }
            const Vec shift = AeloHair::shift(worn.rig.lines[line], worn.sim, n);
            const auto frame = back.after(AeloHair::ride(AeloHair::turned(worn.rig.lines[line], worn.bones, n), shift, worn.rest[i]).after(to));
            put(*rows, 0, frame.x);
            put(*rows, 1, frame.y);
            put(*rows, 2, frame.z);
            put(*rows, 3, frame.o);
            put(*rows, 4, back.turn(shift));
        }
}

// Everything that moves in one pass: the steps, and what the card has to do.
struct Batch
{
    std::vector<AeloBend::Row> rows;
    std::vector<AeloBend::Card::Job> jobs;
    U32 pass = 1;
    bool wrote = false;                  // by the processor

    void submit()
    {
        if (wrote || !jobs.empty()) LLVertexBuffer::flushBuffers();
        if (!jobs.empty())
        {
            const Aside aside;
            card().run(rows, jobs, Aside::unit());
        }
        rows.clear();
        jobs.clear();
        wrote = false;
        ++pass;
    }
};
Batch batch;

// Moves one face to the pose.
template<class Owner> void place(Slot& piece, Owner& worn)
{
    Place out;
    if (!locate(piece, worn.serial, worn.rests(), out)) return;
    auto& space = worn.spaces[piece.space];
    if (space.pass != batch.pass)
    {
        const std::size_t more = rowsOf(worn, space);
        if (state.card == State::Able && batch.rows.size() + more > card().mostRows()) batch.submit();
        space.pass = batch.pass;
        space.row = U32(batch.rows.size());
        batch.rows.resize(batch.rows.size() + more);
        tabulate(worn, space, &batch.rows[space.row]);
    }
    const auto* rows = &batch.rows[space.row];
    if (piece.mesh)
    {
        batch.jobs.push_back({&piece.mesh, piece.span, space.row, out.buffer, out.placesAt, out.normalsAt, out.lit});
        // The viewer's own copy only gets the four that are looked at.
        for (S32 i = 0; i < 4; ++i)
        {
            const auto& point = piece.probed[i];
            if (point.kind == AeloBend::Still) continue;
            F32 at[3];
            AeloBend::bend(point, rows, at, nullptr);
            std::memcpy(out.now + sizeof(LLVector4a) * piece.probe[i], at, sizeof(at));
        }
    }
    else
    {
        const std::size_t from = sizeof(LLVector4a) * piece.span.first;
        AeloBend::bend(&piece.points[piece.span.first], piece.span.count, rows, out.places + from, out.normals ? out.normals + from : nullptr);
        batch.wrote = true;
    }
    for (S32 i = 0; i < 4; ++i) piece.written[i] = out.read(piece.probe[i]);
}

bool still() { return AeloAppearance::tokens.reduceMotion; }

bool chosen(const char* name) { return gSavedSettings.getBOOL(name); }

// One frame of a hanging line. The window can shake the wearer's shoulders,
// pull on the lowest point and nudge it.
F32 since(F64& last)
{
    const F64 now = LLFrameTimer::getTotalSeconds();
    const F32 seconds = F32(llclamp(now - last, 0., 10.));
    last = now;
    return seconds;
}
Vec airOn(const LLVector3& breeze, const AeloHang::Body& body, const Profile& p)
{
    if (breeze.isExactlyZero()) return {};
    const Vec wind = vec(breeze);
    return AeloHang::blown({AeloHang::dot(wind, body.left), 0.f, AeloHang::dot(wind, body.forward)}, p.settings.grams);
}
void swing(Strand& strand, F32 seconds, const LLUUID& id, const Profile& p, AeloHang::Body body, F32 length, const LLVector3& breeze)
{
    Vec target;
    const bool shown = state.drafts.count(id) != 0, held = shown && state.grab.id == id && state.grab.type == Type::Jewelry;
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
    strand.step(seconds, body, p.settings, held ? &target : nullptr, airOn(breeze, body, p), p.speed * .01f);
    if (shown && state.nudged) strand.nudge(state.way * .7f);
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

// What is being looked at for everybody now.
S32 busy()
{
    const auto looking = [](const auto& entry) { return entry.second.job && !entry.second.job->done; };
    return S32(std::count_if(state.hair.begin(), state.hair.end(), looking) + std::count_if(state.worn.begin(), state.worn.end(), looking)
        + std::count_if(state.cloth.begin(), state.cloth.end(), looking));
}

// Check before read() copies the mesh on the render thread. Large chains
// wait for the previous worker, never for an off-screen item's GPU upload.
bool canFitChain(bool large)
{
    if (!large) return true;
    const auto pending = state.largeChain.lock();
    return !pending || pending->done;
}

void hang(const Wearer& who, LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment& point, const Profile& p, bool snapshot)
{
    if (!root.mDrawable || root.mDrawable->isDead()) return;
    auto& worn = state.worn[id];
    worn.wearer = who.id;
    const bool known = worn.object == root.getID();
    const auto item = look(who.avatar, root, point, known ? worn.bone : std::string(), mostOf(false, who.self));
    worn.seen = !item.problem || known; // Keep what there is while detail loads.
    if (item.problem) return;
    const LLQuaternion fitted = fittedTurn(root, point);
    if (!known)
    {
        worn.drop();
        worn.pieces.clear();
        worn.lines.clear();
        worn.charms.clear();
        worn.object = root.getID();
        worn.signature = 0;
    }
    worn.bone = item.bone;
    worn.rigged = item.rigged;
    // Turned like the bone that carries it. A fitted mesh is measured from
    // that bone, an attachment from its own root.
    const Carrier carrier = item.rigged ? Carrier{item.joint->getWorldPosition(), item.joint->getWorldRotation()}
                                        : Carrier{root.mDrawable->getWorldPosition(), ~fitted * root.mDrawable->getWorldRotation()};
    if (!carrier.at.isFinite() || !carrier.turn.isFinite()) return;
    const LLMatrix4 frame(fitted);
    const auto mark = signature(item, markFrame(item, frame), p.hold);
    const bool large = who.self && item.points > mostOf(false, false);
    if (mark != worn.signature && !worn.job && (who.self || busy() < othersJobs) && canFitChain(large))
    {
        worn.signature = mark;
        auto job = read(who.avatar, item, carrier, frame, Type::Jewelry);
        job->hold = p.hold;
        job->chest = onChest(item.joint->getName());
        if (large) state.largeChain = job;
        start(worn, job);
    }
    if (arrived(worn, worn.pieces))
    {
        const auto job = worn.job;
        worn.drop();
        // Another level of detail, or held a little higher: keep swinging.
        const bool same = worn.lines.size() == job->lines.size() && worn.charms.size() == job->charms.size();
        for (std::size_t i = 0; i < job->lines.size(); ++i)
        {
            auto& line = job->lines[i];
            const AeloHang::Fit fit{line.fit.bounds.hanging(), line.fit.bounds.chest};
            if (same)
            {
                line.strand = worn.lines[i].strand;
                line.strand.setFit(fit);
            }
            else line.strand.reset(fit);
        }
        for (std::size_t i = 0; same && i < job->charms.size(); ++i) job->charms[i].swing = worn.charms[i].swing;
        replace(worn.pieces, job->pieces);
        worn.spaces = std::move(job->spaces);
        worn.skins = std::move(job->skins);
        worn.lines = std::move(job->lines);
        worn.charms = std::move(job->charms);
        worn.frame = frame;
        ++worn.serial;
    }
    if (worn.pieces.empty()) return;

    if (!followAll(worn.skins, who.avatar, carrier)) return;
    settle(worn);
    const LLQuaternion& turn = carrier.turn;
    const auto world = [&](Vec v) { return fromHair(v) * turn + carrier.at; };
    const LLVector3 camera = LLViewerCamera::getInstance()->getOrigin();
    if (dist_vec(carrier.at, camera) > reach) return;
    const bool resting = still(), shown = state.drafts.count(id) != 0;
    const F32 seconds = resting || snapshot ? 0.f : since(worn.last);
    if (resting) worn.last = 0.;
    const auto parts = body(who.avatar, carrier, false);
    auto* chest = who.avatar.getJoint("mChest");
    AeloHang::Body axes0;
    axes0.left = vec(LLVector3::y_axis * turn);
    axes0.up = vec(LLVector3::z_axis * turn);
    axes0.forward = vec(LLVector3::x_axis * turn);
    for (auto& line : worn.lines)
    {
        // A fitted mesh moves with every breath: its two ends go along. So
        // does a line with the one that carries it.
        const auto gone = [&line](S32 i)
        {
            return (line.lies.left[i] + line.lies.right[i] - line.fit.lies.left[i] - line.fit.lies.right[i]) * .5f;
        };
        const auto& bounds = line.fit.bounds;
        const Vec with = carried(worn, line.fit.on, true);
        const Vec top{line.fit.middle, bounds.start(), line.fit.forward}, bottom{line.fit.middle, bounds.bottom, line.fit.forward};
        const LLVector3 from = world(top + gone(0) + with), to = world(bottom + gone(AeloHang::nodes) + with);
        if (!from.isFinite() || !to.isFinite()) return;
        const F32 length = bounds.hanging();
        line.body = axes0;
        line.body.top = vec(from);
        line.body.bottom = vec(to);
        if (resting) line.strand.reset({length, bounds.chest});
        else if (!snapshot) swing(line.strand, seconds, id, p, line.body, length, who.windJewelry);
        line.next = line.strand.shape(p.clearance * .01f);
        if (line.next.most > 0.f)
        {
            auto lies = line.lies;
            for (S32 i = 0; i <= AeloHang::nodes; ++i)
            {
                // Set closer to the body by hand, it may go closer.
                const F32 closer = llmin(0.f, p.clearance * .01f) * F32(i) / F32(AeloHang::nodes);
                lies.left[i].z += closer;
                lies.right[i].z += closer;
            }
            AeloHang::cushion(line.next, lies, parts);
        }
        // Its front line, measured on the chest like everything else worn there.
        if (!chest) continue;
        const LLQuaternion upright = ~chest->getWorldRotation();
        for (S32 i = 0; i <= AeloHang::nodes; ++i)
        {
            const LLVector3 at(line.depth[i], line.fit.middle, bounds.start() - length * F32(i) / F32(AeloHang::nodes));
            const LLVector3 on = (at * turn + carrier.at - chest->getWorldPosition()) * upright;
            line.layer.depth[i] = on.mV[0];
            line.layer.height[i] = on.mV[2];
            if (i) continue;
            line.layer.right = on.mV[1] - line.fit.half;
            line.layer.left = on.mV[1] + line.fit.half;
        }
    }
    for (auto& charm : worn.charms)
    {
        if (resting) charm.swing.reset();
        else if (!snapshot)
        {
            const Vec moved = carried(worn, charm.fit.on, true);
            auto axes1 = axes0;
            if (shown)
            {
                // The window shakes it like the line it hangs on.
                const Vec shake = axes0.left * (state.moves.side + state.moves.turn * .09f) + axes0.up * state.moves.up;
                axes1.top = vec(world(charm.pivot + moved)) + shake;
            }
            else axes1.top = vec(world(charm.pivot + moved));
            // It slides over the body too.
            F32 floor = 0.f;
            const Vec low = charm.pivot - Vec{0.f, charm.fit.reach, 0.f};
            if (charm.fit.chest)
                for (const auto& ball : parts)
                {
                    Vec out;
                    const F32 deep = llmin(.003f, ball.distance(low, out)) - ball.distance(low + moved, out);
                    if (deep > 1.e-4f && out.z > .2f) floor = llmax(floor, deep * charm.fit.length / charm.fit.reach);
                }
            charm.swing.step(seconds, axes1.top, axes1, p.settings, charm.fit, floor, airOn(who.windJewelry, axes0, p), p.speed * .01f);
            if (shown && state.nudged) charm.swing.nudge(state.way * .5f);
        }
        charm.next = charm.swing.at();
    }
    worn.moved = true;
}

// Necklaces worn together rest on each other, and so do the chains of one
// item. The gap is in millimetres.
void layer(const LLUUID& wearer, F32 gap)
{
    static std::vector<AeloHang::Layer> layers;
    layers.clear();
    if (!still() && gap >= 0.f)
    {
        S32 group = 0;
        for (auto& entry : state.worn)
        {
            auto& worn = entry.second;
            if (worn.wearer != wearer || !worn.moved || worn.pieces.empty()) continue;
            ++group;
            for (auto& line : worn.lines)
            {
                if (!line.fit.bounds.chest) continue;
                layers.push_back(line.layer);
                layers.back().shape = &line.next;
                layers.back().group = group;
            }
        }
        AeloHang::apart(layers, std::isfinite(gap) ? llmin(gap, 6.f) * .001f : .002f);
    }
    for (auto& entry : state.worn)
    {
        auto& worn = entry.second;
        if (worn.wearer != wearer || !worn.moved) continue;
        bool moves = false;
        for (const auto& line : worn.lines) moves = moves || changed(line.next, line.shape);
        for (const auto& charm : worn.charms)
            moves = moves || AeloHang::length(charm.next - charm.at) > 8.e-5f
                 || (AeloHang::length(charm.next) == 0.f) != (AeloHang::length(charm.at) == 0.f);
        // Bent on a body that moves, it is bent anew every frame.
        if (!moves && (worn.skins.empty() || worn.rests())) continue;
        for (auto& line : worn.lines) line.shape = line.next;
        for (auto& charm : worn.charms) charm.at = charm.next;
        ++worn.serial;
    }
}

// ---- Hair -----------------------------------------------------------------

// The strands are known: the new points take over.
void hook(Locks& worn)
{
    if (!arrived(worn, worn.pieces)) return;
    const auto job = worn.job;
    worn.drop();
    replace(worn.pieces, job->pieces);
    worn.spaces = std::move(job->spaces);
    worn.skins = std::move(job->skins);
    worn.holds = std::move(job->holds);
    worn.rest = std::move(job->rest);
    worn.bind = std::move(job->bind);
    worn.hang.assign(worn.rest.size(), {0.f, -1.f, 0.f});
    worn.rig = std::move(job->rig);
    const AeloHair::Sim old = std::move(worn.sim);
    worn.sim = {};
    worn.sim.reset(worn.rig.guides);
    if (worn.ready) worn.sim.follow(old); // Another level of detail: keep swinging.
    worn.bones.clear();
    worn.atRest = true;
    worn.ready = !worn.pieces.empty();
    worn.problem = job->problem ? job->problem : "";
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
        if (holds.space < 0) continue;
        const auto& space = worn.spaces[holds.space];
        const auto& skin = worn.skins[space.skin];
        for (S32 i = 0; i < AeloHair::nodes; ++i)
        {
            const auto& track = space.tracks[holds.slot * AeloHair::nodes + i];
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

// How a bone has moved since the last frame, and the air that it meets. The
// window moves it as well, round a place this far below it. False when it
// starts here.
bool travel(Riding& worn, F32 seconds, bool shown, F32 below, const LLVector3& breeze, AeloHair::Moved& moved, AeloHair::Air& air)
{
    const LLQuaternion turn = worn.headTurn;
    worn.shownTurn = turn;
    worn.shownAt = worn.headAt;
    if (shown)
    {
        const auto& moves = state.moves;
        worn.shownTurn = LLQuaternion(moves.turn, LLVector3::z_axis) * LLQuaternion(moves.lean, LLVector3::x_axis) * turn;
        worn.shownAt += LLVector3::y_axis * turn * (moves.side - moves.lean * below) + LLVector3::z_axis * turn * moves.up;
    }
    const LLVector3 went = worn.shownAt - worn.at;
    const LLQuaternion before = worn.turn;
    worn.at = worn.shownAt;
    worn.turn = worn.shownTurn;
    // After a stall or a teleport, carry on from here.
    if (!worn.started || seconds > .25f || went.length() > 8.f)
    {
        worn.started = true;
        worn.speed.clear();
        return false;
    }
    if (!(seconds > 0.f)) return false;
    const LLQuaternion back = ~worn.shownTurn;
    LLVector3 change = (went * (1.f / seconds) - worn.speed) * (1.f - std::exp(-seconds / .03f));
    worn.speed += change;
    if (change.length() > 2.5f) change *= 2.5f / change.length();
    moved.kick = toHair(change * back);
    const LLQuaternion swung = before * back;
    // A turn this large in one frame is a jump, not a movement.
    F32 angle = 0.f;
    LLVector3 about;
    swung.getAngleAxis(&angle, about);
    if (llmin(angle, F_TWO_PI - angle) < 1.2f)
        moved.turn = {toHair(LLVector3::y_axis * swung), toHair(LLVector3::z_axis * swung), toHair(LLVector3::x_axis * swung), {}};
    moved.down = toHair(LLVector3::z_axis * back) * -1.f;
    if (shown && state.nudged) moved.kick = moved.kick + Vec{state.way * 1.1f, 0.f, .35f};
    // Walking into still air is a little wind of its own.
    LLVector3 wind = worn.speed * -.5f + breeze;
    if (wind.length() > 13.f) wind *= 13.f / wind.length();
    air.wind = toHair(wind * back);
    return true;
}
AeloHair::Grab grabbed(const Riding& worn, const LLUUID& id, Type type)
{
    AeloHair::Grab grab;
    if (state.grab.type != type || state.grab.id != id || !state.drafts.count(id)) return grab;
    grab.node = state.grab.node;
    grab.to = toHair((state.grab.to - worn.headAt) * ~worn.headTurn);
    return grab;
}

// One frame of hair.
void comb(const Wearer& who, LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment& point, const Profile& p, bool snapshot)
{
    auto& worn = state.hair[id];
    worn.wearer = who.id;
    worn.seen = true;
    if (!root.mDrawable || root.mDrawable->isDead()) return;
    const bool known = worn.object == root.getID();
    const auto item = look(who.avatar, root, point, known && !worn.bone.empty() ? worn.bone : std::string("mHead"), mostOf(true, who.self));
    if (item.problem)
    {
        if (!worn.ready) worn.problem = item.problem;
        return; // Keep what there is while detail loads.
    }
    if (!known)
    {
        worn.drop();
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
    if (mark != worn.signature && (who.self || worn.job || busy() < othersJobs))
    {
        worn.signature = mark;
        const auto* entry = who.self ? gInventory.getItem(id) : nullptr;
        LLMatrix4 placed(root.mDrawable->getWorldRotation() * ~turn);
        placed.setTranslation((root.mDrawable->getWorldPosition() - at) * ~turn);
        worn.problem.clear();
        auto job = read(who.avatar, item, {at, turn}, placed, Type::Hair);
        const auto parts = body(who.avatar, {at, turn}, false);
        if (!parts.empty()) job->head = parts.front();
        if (entry) job->name = entry->getName();
        if (!job->faces.empty()) start(worn, job);
        else
        {
            worn.signature = 0; // Not all there yet.
            if (!worn.ready) worn.problem = "Still being fitted. Try again in a moment.";
        }
    }
    hook(worn);
    if (worn.pieces.empty()) return;
    const F32 away = dist_vec(at, LLViewerCamera::getInstance()->getOrigin());
    if (away > reach) return;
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
        const F32 seconds = since(worn.last);
        AeloHair::Moved moved;
        AeloHair::Air air;
        if (travel(worn, seconds, shown, .28f, who.windHair, moved, air))
        {
            air.wet = who.wet;
            const bool found = p.strands.kind < 0; // Not changed by hand: what Aelo found.
            const auto kind = found ? worn.rig.kind : AeloHair::Kind(p.strands.kind);
            worn.sim.step(seconds, moved, air, body(who.avatar, {at, turn}, true),
                found ? AeloHair::nature(kind).usual : p.strands, kind, grabbed(worn, id, Type::Hair), p.speed * .01f, away > simpler ? 48.f : AeloHair::usualRate);
        }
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

// ---- Clothes ---------------------------------------------------------------

// The net is known: the new points take over.
void hook(Drape& worn)
{
    if (!arrived(worn, worn.pieces)) return;
    const auto job = worn.job;
    worn.drop();
    replace(worn.pieces, job->pieces);
    worn.spaces = std::move(job->spaces);
    worn.skins = std::move(job->skins);
    worn.holds = std::move(job->columns);
    worn.rest = std::move(job->rest);
    worn.bind = std::move(job->bind);
    worn.hang.assign(worn.rest.size(), {0.f, -1.f, 0.f});
    worn.rig = std::move(job->cloth.rig);
    worn.carry = job->cloth.carry;
    worn.has = job->cloth.has;
    worn.sewn = std::move(job->sewn);
    const AeloCloth::Loose last = std::move(worn.loose);
    worn.loose = {};
    worn.loose.reset(job->cloth.places);
    worn.placeRest = worn.loose.rest();
    worn.placeOut.clear();
    for (const auto& one : job->cloth.places) worn.placeOut.push_back(one.out);
    worn.placeHang.assign(worn.sewn.size(), {0.f, -1.f, 0.f});
    worn.placeBones.clear();
    worn.measured = std::move(job->body);
    const AeloCloth::Sim old = std::move(worn.sim);
    worn.sim = {};
    worn.bones.clear();
    worn.atRest = true;
    const bool before = worn.ready;
    worn.ready = !worn.pieces.empty();
    if (worn.ready)
    {
        auto rests = worn.measured.parts;
        if (worn.rig.net.high) rests.insert(rests.end(), worn.measured.chest.begin(), worn.measured.chest.end());
        worn.sim.reset(worn.rig.net, rests);
        if (before && old.net().high == worn.rig.net.high) { worn.sim.follow(old); worn.loose.follow(last); } // Another level of detail: keep swinging.
    }
    worn.problem = job->problem ? job->problem : "";
    ++worn.serial;
}

// Where fitted cloth is this frame when nothing pulls on it.
bool bendAlong(Drape& worn, LLVOAvatar& avatar, const Carrier& carrier)
{
    if (worn.skins.empty()) return true;
    if (!followAll(worn.skins, avatar, carrier)) return false;
    for (S32 a = 0; a < AeloCloth::nets; ++a)
    {
        const S32 s = worn.holds[a / AeloCloth::levels];
        if (s < 0) continue;
        const auto& space = worn.spaces[s];
        const auto& skin = worn.skins[space.skin];
        const auto& track = space.tracks[a];
        worn.rest[a] = posed(skin, track).at(worn.bind[a]);
        Vec down{};
        // What hangs goes down from the chest, whichever way the arms point.
        for (S32 k = 0; k < mostFollowed; ++k)
        {
            if (track.weight[k] <= 0.f) continue;
            const std::size_t joint = std::size_t(track.joint[k]);
            down = down + (joint < skin.arm.size() && skin.arm[joint] ? skin.chest : skin.down[joint]) * track.weight[k];
        }
        worn.hang[a] = AeloHair::unit(down);
    }
    worn.sim.fit(worn.rest, worn.hang);
    for (std::size_t i = 0; i < worn.sewn.size(); ++i)
    {
        const auto& sewn = worn.sewn[i];
        if (sewn.holds.space < 0) continue;
        const auto& space = worn.spaces[sewn.holds.space];
        const auto& skin = worn.skins[space.skin];
        const auto& track = space.tracks[AeloCloth::nets + sewn.holds.slot * 2];
        const auto on = posed(skin, track);
        worn.placeRest[i] = on.at(sewn.bind);
        worn.placeOut[i] = AeloHair::unit(on.turn(sewn.out));
        Vec down{};
        for (S32 k = 0; k < mostFollowed; ++k) if (track.weight[k] > 0.f) down = down + skin.down[track.joint[k]] * track.weight[k];
        worn.placeHang[i] = AeloHair::unit(down);
    }
    worn.loose.fit(worn.placeRest, worn.placeHang, worn.placeOut);
    return true;
}

// Another shape of the body needs another fitting. A breath does not.
bool reshaped(const std::vector<AeloHair::Ball>& a, const std::vector<AeloHair::Ball>& b)
{
    if (a.size() != b.size()) return true;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (AeloHair::length(a[i].centre - b[i].centre) > .02f || AeloHair::length(a[i].radius - b[i].radius) > .012f) return true;
    return false;
}

// One frame of a skirt, a dress or the tails of a coat.
void drape(const Wearer& who, LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment& point, const Profile& p, bool snapshot)
{
    auto& worn = state.cloth[id];
    worn.wearer = who.id;
    worn.seen = true;
    if (!root.mDrawable || root.mDrawable->isDead()) return;
    const bool known = worn.object == root.getID();
    auto item = look(who.avatar, root, point, "mPelvis", mostOf(true, who.self));
    if (!item.problem && !carriesCloth(item.joint->getName())) item.problem = wornElsewhere;
    if (item.problem)
    {
        if (!worn.ready) worn.problem = item.problem;
        return; // Keep what there is while detail loads.
    }
    if (!known)
    {
        worn.drop();
        worn.pieces.clear();
        worn.object = root.getID();
        worn.signature = 0;
        worn.measure = 0.;
        worn.started = worn.ready = false;
    }
    const Carrier carrier{item.joint->getWorldPosition(), item.joint->getWorldRotation()};
    if (!carrier.at.isFinite() || !carrier.turn.isFinite()) return;

    const F64 now = LLFrameTimer::getTotalSeconds();
    if (now > worn.measure)
    {
        worn.measure = now + 2.;
        if (!worn.job && !worn.measured.balls.empty() && reshaped(worn.measured.balls, standing(who.avatar, upright(*item.joint)).balls)) worn.signature = 0;
    }
    LLMatrix4 fitted(fittedTurn(root, point));
    fitted.setTranslation(root.mDrawable->getPosition() + point.getPosition());
    const auto mark = signature(item, markFrame(item, fitted), F32(p.sheet.from));
    if (mark != worn.signature && (who.self || worn.job || busy() < othersJobs))
    {
        worn.signature = mark;
        const auto* entry = who.self ? gInventory.getItem(id) : nullptr;
        LLMatrix4 placed(root.mDrawable->getWorldRotation() * ~carrier.turn);
        placed.setTranslation((root.mDrawable->getWorldPosition() - carrier.at) * ~carrier.turn);
        worn.problem.clear();
        // Looked at on a body that stands straight, however the wearer stands.
        const Carrier straight = upright(*item.joint);
        auto job = read(who.avatar, item, straight, placed, Type::Clothes);
        job->body = standing(who.avatar, straight);
        job->from = p.sheet.from;
        if (auto* neck = who.avatar.getJoint("mNeck")) job->neck = (upright(*neck).at - straight.at).mV[VZ];
        if (auto* waist = who.avatar.getJoint("mTorso")) job->waist = (upright(*waist).at - straight.at).mV[VZ];
        if (entry) job->name = entry->getName();
        if (!job->faces.empty()) start(worn, job);
        else
        {
            worn.signature = 0; // Not all there yet.
            if (!worn.ready) worn.problem = "Still being fitted. Try again in a moment.";
        }
    }
    hook(worn);
    if (!worn.ready) return;
    const F32 away = dist_vec(carrier.at, LLViewerCamera::getInstance()->getOrigin());
    if (away > reach) return;
    if (!bendAlong(worn, who.avatar, carrier)) return;

    worn.headAt = carrier.at;
    worn.headTurn = carrier.turn;
    const bool shown = state.drafts.count(id) != 0;
    if (still())
    {
        worn.started = false;
        worn.sim.carry({});
        worn.sim.still();
        worn.loose.still();
    }
    else if (!snapshot)
    {
        const F32 seconds = since(worn.last);
        AeloHair::Moved moved;
        AeloHair::Air air;
        if (travel(worn, seconds, shown, -.1f, who.windClothes, moved, air))
        {
            air.wet = who.wet;
            const bool found = p.sheet.fabric < 0; // Not changed by hand: what Aelo found.
            const auto fabric = found ? worn.rig.fabric : AeloCloth::Fabric(p.sheet.fabric);
            const auto& set = found ? AeloCloth::nature(fabric).usual : p.sheet;
            auto held = grabbed(worn, id, Type::Clothes);
            AeloHair::Grab above;
            if (held.node >= AeloCloth::nets) { above = held; above.node -= AeloCloth::nets; held.node = -1; }
            if (worn.loose.ready())
            {
                worn.loose.step(seconds, moved, air, set, fabric, above, p.speed * .01f);
                std::array<Vec, AeloCloth::around> tops;
                for (S32 c = 0; c < AeloCloth::around; ++c) tops[c] = worn.loose.moved(worn.carry[c]);
                worn.sim.carry(tops);
            }
            if (worn.has[AeloCloth::Tails])
            {
                const bool cape = worn.rig.net.high;
                worn.sim.hands(handsOf(who.avatar, carrier, cape));
                auto rests = lower(who.avatar, carrier, false).parts;
                if (cape)
                {
                    const auto chest = chestOf(who.avatar, carrier, false);
                    rests.insert(rests.end(), chest.begin(), chest.end());
                }
                worn.sim.step(seconds, moved, air, rests, set,
                    fabric, held, p.speed * .01f, away > simpler ? 48.f : AeloCloth::usualRate);
            }
        }
    }
    const bool resting = worn.sim.rested() && worn.loose.rested();
    if (resting && worn.atRest && !worn.bones.empty()) return;
    worn.atRest = resting;
    worn.placeBones.resize(worn.sewn.size());
    for (std::size_t i = 0; i < worn.sewn.size(); ++i) worn.placeBones[i] = worn.loose.bend(i);
    worn.bones.resize(AeloCloth::nets);
    for (S32 a = 0; a < AeloCloth::nets; ++a)
        if (worn.rig.net.there[a / AeloCloth::levels]) worn.bones[a] = AeloCloth::bend(worn.sim, a / AeloCloth::levels, a % AeloCloth::levels);
    ++worn.serial;
}
// A node of the net, in world.
LLVector3 nodeAt(const Drape& worn, S32 column, S32 level)
{
    return fromHair(worn.sim.points()[AeloCloth::at(column, level)]) * worn.headTurn + worn.headAt;
}
LLVector3 placeAt(const Drape& worn, std::size_t i) { return fromHair(worn.loose.points()[i]) * worn.headTurn + worn.headAt; }
bool joined(const Drape& worn, S32 column, S32 level)
{
    const auto& net = worn.rig.net;
    return net.there[column] && net.there[(column + 1) % AeloCloth::around] && net.open[AeloCloth::at(column, level)] < .5f;
}

bool looksLikeClothes(std::string name)
{
    LLStringUtil::toLower(name);
    for (const char* term : {"skirt", "dress", "gown", "coat", "robe", "kimono", "tutu", "sarong", "kilt", "tunic", "cloak",
                             "mantle", "shawl", "poncho", "parka", "trench", "hoodie", "jacket", "cardigan", "abaya", "hanbok", "qipao", "petticoat", "duster", "caftan", "kaftan", "miniskirt",
                             // Pants and the like: their legs move.
                             "pants", "trouser", "jeans", "shorts", "legging", "jogger", "slacks", "chinos", "culotte", "capris", "overalls", "dungaree", "jumpsuit",
                             "romper", "bloomers", "bell bottom", "bellbottom", "palazzo", "hakama", "salwar", "shalwar", "dhoti", "pantalon", "sweatpant", "trackpant", "cargopant"})
        if (name.find(term) != std::string::npos) return true;
    // "Pant" by itself, not in "panther", "pantry" or "rampant".
    const auto letter = [&name](std::size_t i) { return i < name.size() && name[i] >= 'a' && name[i] <= 'z'; };
    for (std::size_t at = name.find("pant"); at != std::string::npos; at = name.find("pant", at + 1))
        if ((!at || !letter(at - 1)) && !letter(at + 4)) return true;
    return AeloCloth::namedCape(name);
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
        swing(state.sample, since(state.sampled), sampleID(), p,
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
    return found == state.worn.end() || found->second.rigged || found->second.lines.empty() ? nullptr : &found->second;
}
} // namespace

bool isSample(const LLUUID& id) { return id == sampleID(); }
int sampleGem() { return state.gem; }
const Frames& sampleFrames() { return state.frames; }

std::vector<Item> worn()
{
    std::vector<Item> list = {{sampleID(), "Serpent's Eye (local sample)", false, false, nullptr, nullptr, "This is a necklace."}};
    const S32 jewelryLimit = mostOf(false, true), hairLimit = mostOf(true, true);
    eachAttachment([&](LLViewerObject& root, const LLUUID& id, LLViewerJointAttachment& point)
    {
        const auto* item = gInventory.getItem(id);
        const bool hair = item && looksLikeHair(item->getName());
        // The name only suggests a tab. Apply the limit of the tab the user
        // chooses, even for a chain named "braid" or "fringe".
        const auto seen = look(*gAgentAvatarp, root, point, hair ? "mHead" : "", llmax(jewelryLimit, hairLimit));
        list.push_back({id, item ? item->getName() : point.getName(),
            hair, item && !hair && looksLikeClothes(item->getName()), seen.points > jewelryLimit ? tooDetailed : seen.problem,
            seen.points > hairLimit ? tooDetailed : seen.problem,
            // A coat may be held by its sleeves more than by anything else.
            seen.points > hairLimit ? tooDetailed : seen.rigged && seen.joint ? nullptr : seen.problem ? seen.problem
                : carriesCloth(seen.joint->getName()) ? nullptr : wornElsewhere});
    });
    const auto priority = [](const Item& item)
    {
        if (item.problem(item.type())) return 2;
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

Cloth cloth(const LLUUID& id)
{
    Cloth result;
    const auto found = state.cloth.find(id);
    if (found == state.cloth.end()) return result;
    const auto& worn = found->second;
    result.ready = worn.ready;
    result.slit = worn.rig.slit;
    result.cape = worn.rig.net.high;
    result.flow = AeloCloth::flowOf({}, AeloCloth::nature(worn.rig.fabric), worn.rig.net) * 100.f;
    result.fabric = worn.rig.fabric;
    result.length = worn.rig.top - worn.rig.hem;
    result.has = worn.has;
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

bool grab(const LLVector3& from, const LLVector3& way, bool hairToo, bool clothToo)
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
        for (const auto& line : worn.lines)
        {
            const LLVector3 forward = vector3(line.body.forward), left = vector3(line.body.left), up = vector3(line.body.up);
            const LLVector3 top = vector3(line.body.top), middle = (top + vector3(line.body.bottom)) * .5f;
            const F32 length = line.fit.bounds.hanging(), lies = line.depth[AeloHang::nodes / 2] - line.fit.forward;
            const F32 facing = way * forward;
            if (std::abs(facing) < .05f) continue;
            const F32 t = ((middle + forward * lies - from) * forward) / facing;
            if (t < .05f || t > best) continue;
            const LLVector3 at = from + way * t;
            const F32 down = (top - at) * up, aside = std::abs((at - middle) * left);
            if (down < -.02f || down > length + .05f || aside > line.fit.half + .02f) continue;
            best = t;
            held.id = entry.first;
            held.type = Type::Jewelry;
            held.depth = t;
        }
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
                held.type = Type::Hair;
                held.node = i;
                held.depth = t;
            }
        }
    if (clothToo && held.id.isNull())
        for (const auto& entry : state.cloth)
        {
            const auto& worn = entry.second;
            if (!worn.ready || !state.drafts.count(entry.first)) continue;
            for (S32 a = 0; a < AeloCloth::nets; ++a)
            {
                // The waistband stays where it is.
                const S32 column = a / AeloCloth::levels, level = a % AeloCloth::levels;
                if (level < 2 || !worn.rig.net.there[column]) continue;
                const LLVector3 off = nodeAt(worn, column, level) - from;
                const F32 t = off * way, miss = (off - way * t).length();
                if (t < .05f || miss > .07f || miss + t * .5f >= best) continue;
                best = miss + t * .5f; // The side that faces the camera.
                held.id = entry.first;
                held.type = Type::Clothes;
                held.node = a;
                held.depth = t;
            }
            for (std::size_t i = 0; i < worn.sewn.size(); ++i)
            {
                const LLVector3 off = placeAt(worn, i) - from;
                const F32 t = off * way, miss = (off - way * t).length();
                if (t < .05f || miss > .06f || miss + t * .5f >= best) continue;
                best = miss + t * .5f;
                held.id = entry.first;
                held.type = Type::Clothes;
                held.node = AeloCloth::nets + S32(i);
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

std::vector<std::vector<LLVector3>> net(const LLUUID& id)
{
    std::vector<std::vector<LLVector3>> result;
    const auto found = state.cloth.find(id);
    if (found == state.cloth.end() || !found->second.ready) return result;
    const auto& worn = found->second;
    for (S32 c = 0; c < AeloCloth::around; ++c)
    {
        if (!worn.rig.net.there[c]) continue;
        auto& line = result.emplace_back();
        for (S32 i = 0; i < AeloCloth::levels; ++i) line.push_back(nodeAt(worn, c, i));
    }
    for (S32 i = 0; i < AeloCloth::levels; ++i)
        for (S32 c = 0; c < AeloCloth::around; ++c)
            if (joined(worn, c, i)) result.push_back({nodeAt(worn, c, i), nodeAt(worn, c + 1, i)});
    const auto& places = worn.loose.places();
    for (std::size_t i = 0; i < places.size(); ++i)
        for (const S32 other : places[i].beside) if (other > S32(i)) result.push_back({placeAt(worn, i), placeAt(worn, other)});
    return result;
}

std::vector<Feel> feel(const LLUUID& id, const LLVector3& from)
{
    std::vector<Feel> result;
    const auto found = state.cloth.find(id);
    const auto* p = state.lookup(id);
    if (found == state.cloth.end() || !found->second.ready || !p) return result;
    auto& worn = found->second;
    const auto add = [&](const LLVector3& at, const Vec& out, F32 free)
    {
        // Only the side you look at.
        if ((from - at) * (fromHair(out) * worn.headTurn) > 0.f) result.push_back({at, free});
    };
    const auto& free = worn.sim.free(p->sheet);
    for (S32 a = 0; a < AeloCloth::nets; ++a)
    {
        const S32 c = a / AeloCloth::levels, level = a % AeloCloth::levels;
        if (!worn.rig.net.there[c]) continue;
        const F32 angle = F_TWO_PI * F32(c) / F32(AeloCloth::around);
        add(nodeAt(worn, c, level), {std::sin(angle), 0.f, std::cos(angle)}, free[a]);
    }
    const auto& loose = worn.loose.free(p->sheet);
    for (std::size_t i = 0; i < worn.sewn.size(); ++i) add(placeAt(worn, i), worn.placeOut[i], loose[i]);
    return result;
}

bool surfaceAt(const LLUUID& id, const LLVector3& from, const LLVector3& way, AeloHair::Vec& fitted)
{
    const auto found = state.cloth.find(id);
    if (found == state.cloth.end() || !found->second.ready) return false;
    const auto& worn = found->second;
    // Where the ray first passes the cloth, and what was there when it was fitted.
    struct Near { F32 t, miss; Vec rest; };
    std::vector<Near> all;
    F32 best = F32_MAX, depth = 0.f;
    const auto add = [&](const LLVector3& at, const Vec& rest)
    {
        const LLVector3 off = at - from;
        const F32 t = off * way, miss = (off - way * t).length();
        if (t < .05f || miss > .1f) return;
        all.push_back({t, miss, rest});
        if (miss + t * .5f < best) { best = miss + t * .5f; depth = t; }
    };
    for (S32 a = 0; a < AeloCloth::nets; ++a)
        if (worn.rig.net.there[a / AeloCloth::levels]) add(nodeAt(worn, a / AeloCloth::levels, a % AeloCloth::levels), worn.rig.net.rest[a]);
    const auto& places = worn.loose.places();
    for (std::size_t i = 0; i < places.size(); ++i) add(placeAt(worn, i), places[i].rest);
    Vec sum;
    F32 weight = 0.f;
    for (const auto& one : all)
    {
        if (std::abs(one.t - depth) > .08f) continue;
        const F32 share = std::exp(-one.miss * one.miss * 900.f);
        sum = sum + one.rest * share;
        weight += share;
    }
    if (weight < 1.e-6f) return false;
    fitted = sum * (1.f / weight);
    return true;
}

std::vector<std::vector<LLVector3>> startLine(const LLUUID& id)
{
    std::vector<std::vector<LLVector3>> result;
    const auto found = state.cloth.find(id);
    const auto* p = state.lookup(id);
    if (found == state.cloth.end() || !found->second.ready || !p) return result;
    const auto& worn = found->second;
    const F32 level = llclamp(p->sheet.line * .01f, 0.f, 1.f) * F32(AeloCloth::levels - 1);
    const S32 i = llmin(S32(level), AeloCloth::levels - 2);
    const auto on = [&](S32 c) { return lerp(nodeAt(worn, c, i), nodeAt(worn, c, i + 1), level - F32(i)); };
    for (S32 c = 0; c < AeloCloth::around; ++c) if (joined(worn, c, i)) result.push_back({on(c), on(c + 1)});
    return result;
}

bool heightAt(const LLUUID& id, const LLVector3& from, const LLVector3& way, float& percent)
{
    const auto found = state.cloth.find(id);
    if (found == state.cloth.end() || !found->second.ready) return false;
    const auto& worn = found->second;
    F32 best = F32_MAX;
    for (S32 c = 0; c < AeloCloth::around; ++c)
    {
        if (!worn.rig.net.there[c]) continue;
        for (S32 i = 0; i + 1 < AeloCloth::levels; ++i)
        {
            // Seen along the ray, the nearest point of this piece of the column.
            const LLVector3 a = nodeAt(worn, c, i) - from, b = nodeAt(worn, c, i + 1) - from;
            const LLVector3 flat = a - way * (a * way), step = b - way * (b * way) - flat;
            const F32 size = step * step, along = size > 1.e-8f ? llclamp(-(flat * step) / size, 0.f, 1.f) : 0.f;
            const F32 score = (flat + step * along).length() + (a * way) * .3f;
            if (score >= best) continue;
            best = score;
            percent = (F32(i) + along) * 100.f / F32(AeloCloth::levels - 1);
        }
    }
    return best < F32_MAX;
}

bool subject(Type type, LLVector3& centre, float& height)
{
    if (!isAgentAvatarValid()) return false;
    auto* head = gAgentAvatarp->getJoint("mHead");
    auto* chest = gAgentAvatarp->getJoint("mChest");
    if (!head || !chest) return false;
    const LLVector3 top = head->getWorldPosition(), low = chest->getWorldPosition();
    if (!top.isFinite() || !low.isFinite()) return false;
    if (type == Type::Clothes)
    {
        // From above the waist to the hem.
        auto* hips = gAgentAvatarp->getJoint("mPelvis");
        if (!hips || !hips->getWorldPosition().isFinite()) return false;
        const LLVector3 middle = hips->getWorldPosition();
        F32 lowest = middle.mV[VZ] - .5f, highest = middle.mV[VZ] + .3f;
        for (const auto& entry : state.cloth)
        {
            if (!entry.second.ready || !state.drafts.count(entry.first)) continue;
            for (const auto& point : entry.second.sim.rest())
                if (entry.second.has[AeloCloth::Tails]) lowest = llmin(lowest, (fromHair(point) * entry.second.headTurn + entry.second.headAt).mV[VZ]);
            for (const auto& point : entry.second.loose.rest())
            {
                const F32 at = (fromHair(point) * entry.second.headTurn + entry.second.headAt).mV[VZ];
                lowest = llmin(lowest, at);
                highest = llmax(highest, at + .08f);
            }
        }
        lowest = llmax(lowest, middle.mV[VZ] - 1.2f);
        highest = llmin(highest, top.mV[VZ] + .25f);
        centre.set(middle.mV[VX], middle.mV[VY], (lowest + highest) * .5f);
        height = (highest - lowest) * 1.35f;
        return true;
    }
    if (type == Type::Hair)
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
    if (p.cloth)
    {
        // Without "enabled": an older Aelo leaves it alone instead of taking
        // a skirt for a necklace.
        row["cloth"] = true;
        row["on"] = p.settings.enabled;
        row["speed"] = p.speed;
        row["fabric"] = p.sheet.fabric;
        row["line"] = p.sheet.line;
        row["heft"] = p.sheet.weight;
        row["stiff"] = p.sheet.stiff;
        row["settle"] = p.sheet.settle;
        row["wind"] = p.sheet.wind;
        row["amount"] = p.sheet.amount;
        row["off"] = p.sheet.off;
        if (p.sheet.flow >= 0.f) row["flow"] = p.sheet.flow;
        if (p.sheet.from) row["from"] = p.sheet.from;
        LLSD areas = LLSD::emptyArray();
        for (const F32 area : p.sheet.areas) areas.append(area);
        row["areas"] = areas;
        std::string paint;               // five whole numbers for each dab
        for (const auto& spot : p.sheet.paint)
            paint += llformat("%d %d %d %d %d ", ll_round(spot.at.x * 1000.f), ll_round(spot.at.y * 1000.f), ll_round(spot.at.z * 1000.f),
                ll_round(spot.size * 1000.f), ll_round(spot.much * 100.f));
        if (!paint.empty()) row["paint"] = paint;
        return row;
    }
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
    if (row["cloth"].asBoolean())
    {
        p.cloth = true;
        p.settings.enabled = row["on"].asBoolean();
        if (row.has("speed")) p.speed = F32(row["speed"].asReal());
        p.sheet.fabric = row.has("fabric") ? row["fabric"].asInteger() : -1;
        for (const auto& [key, value] : {std::pair<const char*, F32*>{"line", &p.sheet.line}, {"heft", &p.sheet.weight}, {"stiff", &p.sheet.stiff},
                {"settle", &p.sheet.settle}, {"wind", &p.sheet.wind}, {"amount", &p.sheet.amount}, {"off", &p.sheet.off}, {"flow", &p.sheet.flow}})
            if (row.has(key)) *value = F32(row[key].asReal());
        p.sheet.from = row["from"].asInteger();
        for (S32 i = 0; i < llmin(AeloCloth::areas, S32(row["areas"].size())); ++i) p.sheet.areas[i] = F32(row["areas"][i].asReal());
        std::istringstream paint(row["paint"].asString());
        for (S32 x, y, z, size, much; p.sheet.paint.size() < AeloCloth::mostSpots && paint >> x >> y >> z >> size >> much;)
            p.sheet.paint.push_back({{F32(x) * .001f, F32(y) * .001f, F32(z) * .001f}, F32(size) * .001f, F32(much) * .01f});
        return sanitize(p);
    }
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
        if (found->second.cloth) return; // Only you see this for now.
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
            if (id == item && (!p.settings.enabled || !look(*gAgentAvatarp, root, point, p.hair ? "mHead" : p.cloth ? "mPelvis" : "",
                mostOf(p.hair || p.cloth, true)).problem)) valid = true;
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
    const auto hung = worn->lines.front().fit.bounds.hold(body.mV[2], body.mV[0]);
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
        const Vec at = worn->lines.front().shape.offset[i], flat = left * at.x + up * at.y;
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
    if (state.worn.empty() && state.hair.empty() && state.cloth.empty()) return;
    for (auto& entry : state.worn)
        for (auto& piece : entry.second.pieces) place(piece, entry.second);
    for (auto& entry : state.hair)
        if (!entry.second.bones.empty()) for (auto& piece : entry.second.pieces) place(piece, entry.second);
    for (auto& entry : state.cloth)
        if (!entry.second.bones.empty()) for (auto& piece : entry.second.pieces) place(piece, entry.second);
    batch.submit();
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
        else if (p->cloth) drape(who, root, id, point, *p, snapshot);
        else hang(who, root, id, point, *p, snapshot);
    });
    layer(who.id, gap);
}

// Leaves what somebody wears as it is for this frame.
void hold(const LLUUID& wearer)
{
    for (auto& entry : state.worn) if (entry.second.wearer == wearer) entry.second.seen = true;
    for (auto& entry : state.hair) if (entry.second.wearer == wearer) entry.second.seen = true;
    for (auto& entry : state.cloth) if (entry.second.wearer == wearer) entry.second.seen = true;
}

S32 pointsOf(const LLUUID& wearer)
{
    S32 points = 0;
    for (const auto& entry : state.worn)
        if (entry.second.wearer == wearer) for (const auto& piece : entry.second.pieces) points += piece.count;
    for (const auto& entry : state.hair)
        if (entry.second.wearer == wearer) for (const auto& piece : entry.second.pieces) points += piece.count;
    for (const auto& entry : state.cloth)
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
        if (count >= most || points > (state.card == State::Able ? othersCardPoints : othersPoints)) break;
        ++count;
        auto& avatar = *one.avatar;
        const LLUUID id = avatar.getID();
        auto* head = avatar.getJoint("mHead");
        auto& held = state.others[id];
        held.moving = true;
        // Out of sight, or between two steps of a body that the viewer moves
        // less often: wait. Further away fewer steps are enough.
        const LLVector3 at = head->getWorldPosition();
        const LLQuaternion turn = head->getWorldRotation();
        const bool same = avatar.getUpdatePeriod() > 1 && held.at == at && held.turn == turn;
        const U32 every = one.away > 11.f ? 3 : one.away > 7.f ? 2 : 1;
        const bool rests = (LLFrameTimer::getFrameCount() + id.mData[0]) % every != 0;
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
    if (state.card == State::Able) AeloBend::Card::tidy();
    if (!isAgentAvatarValid() || !gAgent.getRegion() || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE) return;
    if (state.saved.empty() && state.drafts.empty() && state.worn.empty() && state.hair.empty() && state.cloth.empty()
        && AeloMotionShare::people().empty()) return;
    askCard();
    state.sendable = sentAtOnce;
    for (auto& entry : state.worn) entry.second.seen = entry.second.moved = false;
    for (auto& entry : state.hair) entry.second.seen = false;
    for (auto& entry : state.cloth) entry.second.seen = false;
    auto* chest = gAgentAvatarp->getJoint("mChest");
    auto* neck = gAgentAvatarp->getJoint("mNeck");
    if (gAgent.needsRenderAvatar() && gAgentAvatarp->isBuilt() && chest && neck && neck->getWorldPosition().isFinite())
    {
        const auto& air = AeloWeather::air();
        Wearer you{*gAgentAvatarp, state.account, true};
        if (chosen("AeloMotionWindHair")) you.windHair = air.wind;
        if (chosen("AeloMotionWindJewelry")) you.windJewelry = air.wind;
        if (chosen("AeloMotionWindClothes")) you.windClothes = air.wind;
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
    sweep(state.cloth);
}

RenderScope::~RenderScope()
{
    if (!mOwner) return;
    if (state.nudged) state.way = -state.way;
    state.nudged = false;
    state.drawing = false;
}
}
