/** Photo mode's face tool: the expression on the avatar. See llaeloface.h.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloface.h"
#include "llaelotrack.h"
#include "llaeloappearance.h"
#include "llappviewer.h"
#include "llaurexapose.h"
#include "llframetimer.h"
#include "lljoint.h"
#include "llquaternion.h"
#include "llsd.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerobjectlist.h"
#include "llvoavatar.h"
#include "v3math.h"
#include <cmath>

namespace
{
namespace Policy = AeloFacePolicy;

// What a bone held before the face touched it, to put back before the next frame.
struct Held { int bone = 0; LLVector3 position; LLQuaternion rotation; };
struct State
{
    Policy::Face want{}, shown{};
    float strength = 1.f;
    bool together = true;
    int eyes = Policy::EyesFree;
    U32 easedOn = 0;            // the frame the shown face last moved
    LLUUID on;                  // whose bones are moved right now
    std::vector<Held> held;
};
State& state() { static State s; return s; }

const char* const shelf = "AeloFaceKept";
constexpr size_t shelfRoom = 12;

// The face eases toward what is wanted, once a frame however many callers ask.
void ease()
{
    auto& s = state();
    const U32 frame = LLFrameTimer::getFrameCount();
    if (frame == s.easedOn) return;
    s.easedOn = frame;
    const F32 dt = llclamp(gFrameIntervalSeconds.value(), 0.f, .1f);
    s.shown = Policy::toward(s.shown, s.want, AeloAppearance::tokens.reduceMotion ? 1.f : 1.f - std::exp(-dt / .09f));
    // Eyes that follow the lens are placed each frame; easing them would only make them lag.
    if (s.eyes == Policy::EyesOnCamera) s.shown[Policy::Gaze] = s.want[Policy::Gaze];
}

// The face belongs to whoever is being posed, or to you.
bool mine(const LLVOAvatar& avatar)
{
    const LLUUID& posed = AurexaPose::session().target;
    return posed.notNull() ? avatar.getID() == posed : avatar.isSelf();
}

// Eyes on the lens: where the camera is, seen from the head.
void aim(LLVOAvatar& avatar)
{
    auto* head = avatar.getJoint("mHead");
    auto* left = avatar.getJoint("mEyeLeft");
    auto* right = avatar.getJoint("mEyeRight");
    if (!head || !left || !right) return;
    // The lens, or the pointer or held spot when tracking follows one of those.
    LLVector3 lens = LLViewerCamera::getInstance()->getOrigin();
    AeloTrack::eyePoint(lens);
    LLVector3 to = lens - (left->getWorldPosition() + right->getWorldPosition()) * .5f;
    if (to.normalize() < .02f) return;
    to = to * ~head->getWorldRotation();
    state().want[Policy::Gaze] = Policy::gazeToward(to.mV[VX], to.mV[VY], to.mV[VZ]);
}

LLSD packed(const Policy::Face& face)
{
    LLSD out = LLSD::emptyArray();
    for (const auto& p : face) { out.append(LLSD::Real(p.x)); out.append(LLSD::Real(p.y)); }
    return out;
}
bool unpacked(const LLSD& in, Policy::Face& face)
{
    if (!in.isArray() || size_t(in.size()) != size_t(Policy::kControls) * 2) return false;
    for (int i = 0; i < Policy::kControls; ++i)
        face[size_t(i)] = Policy::clean(i, {F32(in[size_t(i) * 2].asReal()), F32(in[size_t(i) * 2 + 1].asReal())});
    return true;
}
LLSD shelved()
{
    const LLSD all = gSavedPerAccountSettings.getLLSD(shelf);
    return all.isMap() ? all : LLSD::emptyMap();
}
}

namespace AeloFace
{
void set(int control, Point value)
{
    auto& s = state();
    s.want = Policy::moved(s.want, control, value, s.together);
    // Eyes you place stay where you put them.
    if (control == Policy::Gaze) s.eyes = Policy::EyesHeld;
}
void rest(int control)
{
    auto& s = state();
    s.want = Policy::moved(s.want, control, {}, s.together);
}
Point wanted(int control) { return Policy::known(control) ? state().want[size_t(control)] : Point(); }
Point shown(int control)
{
    ease();
    return Policy::known(control) ? state().shown[size_t(control)] : Point();
}
void choose(int preset)
{
    auto& s = state();
    s.want = Policy::preset(preset, s.want);
}
int chosen() { return Policy::chosen(state().want); }
void reset()
{
    auto& s = state();
    s.want = {};
    s.eyes = Policy::EyesFree;
}

float strength() { return state().strength; }
void setStrength(float amount) { state().strength = std::isfinite(amount) ? llclamp(amount, 0.f, 1.5f) : 1.f; }
bool together() { return state().together; }
void setTogether(bool on) { state().together = on; }
int eyes() { return state().eyes; }
void setEyes(int mode)
{
    auto& s = state();
    s.eyes = llclamp(mode, int(Policy::EyesFree), int(Policy::EyesOnCamera));
    // Free eyes go back to looking around by themselves from the middle.
    if (s.eyes == Policy::EyesFree) s.want[Policy::Gaze] = {};
}
bool active()
{
    const auto& s = state();
    return s.eyes != Policy::EyesFree || !Policy::resting(s.want) || !Policy::resting(s.shown);
}

std::vector<std::string> kept()
{
    std::vector<std::string> out;
    const LLSD all = shelved();
    for (auto it = all.beginMap(); it != all.endMap(); ++it) out.push_back(it->first);
    return out;
}
std::string keep()
{
    LLSD all = shelved();
    if (size_t(all.size()) >= shelfRoom) return std::string();
    std::string name;
    for (int n = 1; name.empty(); ++n) if (const std::string tried = "Face " + std::to_string(n); !all.has(tried)) name = tried;
    all[name] = packed(state().want);
    gSavedPerAccountSettings.setLLSD(shelf, all);
    return name;
}
void wear(const std::string& name)
{
    auto& s = state();
    const Point gaze = s.want[Policy::Gaze];
    Policy::Face face{};
    if (!unpacked(shelved()[name], face)) return;
    // Like the ready-made ones, a kept face leaves the eyes where they are unless you are holding them.
    if (s.eyes != Policy::EyesHeld) face[Policy::Gaze] = gaze;
    s.want = face;
}
void forget(const std::string& name)
{
    LLSD all = shelved();
    if (!all.has(name)) return;
    all.erase(name);
    gSavedPerAccountSettings.setLLSD(shelf, all);
}
std::string wearing()
{
    const auto& s = state();
    const LLSD all = shelved();
    for (auto it = all.beginMap(); it != all.endMap(); ++it)
    {
        Policy::Face face{};
        if (!unpacked(it->second, face)) continue;
        face[Policy::Gaze] = s.want[Policy::Gaze];
        if (Policy::same(face, s.want)) return it->first;
    }
    return std::string();
}

void clear()
{
    auto& s = state();
    s.want = s.shown = {};
    s.eyes = Policy::EyesFree;
    // Bones already moved this frame are put back by the next update, as always.
}

bool wears(const LLVOAvatar& avatar) { return mine(avatar) && active(); }

void beforeUpdate(LLVOAvatar& avatar)
{
    auto& s = state();
    if (s.held.empty() || s.on != avatar.getID()) return;
    for (const auto& one : s.held)
        if (auto* joint = avatar.getJoint(Policy::boneNames[size_t(one.bone)]))
        {
            joint->setPosition(one.position);
            joint->setRotation(one.rotation);
        }
    s.held.clear();
    s.on.setNull();
}

bool afterUpdate(LLVOAvatar& avatar)
{
    auto& s = state();
    if (!mine(avatar) || !active()) return false;
    if (!s.held.empty())
    {
        // Still on from a moment ago, here or on whoever was posed before: take it off first.
        LLVOAvatar* had = s.on == avatar.getID() ? &avatar : nullptr;
        if (!had) if (LLViewerObject* object = gObjectList.findObject(s.on); object && !object->isDead()) had = object->asAvatar();
        if (had) beforeUpdate(*had);
        s.held.clear();
        s.on.setNull();
    }
    if (s.eyes == Policy::EyesOnCamera) aim(avatar);
    ease();
    const auto pose = Policy::pose(s.shown, s.strength, s.eyes);
    for (int b = 0; b < Policy::kBones; ++b)
    {
        const auto& move = pose[size_t(b)];
        if (move.still()) continue;
        auto* joint = avatar.getJoint(Policy::boneNames[size_t(b)]);
        if (!joint) continue;
        const LLVector3 position = joint->getPosition();
        const LLQuaternion rotation = joint->getRotation();
        s.held.push_back({b, position, rotation});
        // Tip, then turn, about the head's own axes, on top of whatever the bone was doing.
        const LLQuaternion turn = LLQuaternion(move.pitch * DEG_TO_RAD, LLVector3(0.f, 1.f, 0.f)) * LLQuaternion(move.yaw * DEG_TO_RAD, LLVector3(0.f, 0.f, 1.f));
        joint->setPosition(position + LLVector3(move.x, move.y, move.z));
        joint->setRotation(move.sets ? turn : rotation * turn);
    }
    if (s.held.empty()) return false;
    s.on = avatar.getID();
    return true;
}
}
