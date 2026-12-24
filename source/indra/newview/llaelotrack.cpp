/** Photo mode's tracking: bones that follow the camera, the pointer or a spot.
 * See llaelotrack.h.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelotrack.h"
#include "llaeloappearance.h"
#include "llaeloface.h"
#include "llagent.h"
#include "llappviewer.h"
#include "llaurexapose.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "lljoint.h"
#include "llquaternion.h"
#include "llvector4a.h"
#include "llviewercamera.h"
#include "llviewerobjectlist.h"
#include "llviewerwindow.h"
#include "llvoavatar.h"
#include "llvoavatarself.h"
#include "v3dmath.h"
#include "v3math.h"
#include <array>
#include <vector>

namespace
{
namespace Policy = AeloTrackPolicy;

// What a bone held before tracking turned it, to put back before the next frame.
struct Kept { const char* joint = nullptr; LLQuaternion rotation; };
struct PartState
{
    bool on = false;
    float amount = 0.f;                 // glides between the animation (0) and the tracking (1)
    Policy::Vec shown{1.f, 0.f, 0.f};   // where it looks now, seen from the part it sits on
    bool fresh = true;                  // it has not looked anywhere yet
};
struct State
{
    std::array<PartState, Policy::kParts> part;
    int target = Policy::Camera;
    float reach = Policy::kNaturalReach, quick = .6f;
    LLVector3d pointerAt, heldAt;
    bool havePointer = false, haveHeld = false;
    F64 nextRay = 0.;
    std::function<bool(int, int)> pointerTest;
    U32 easedOn = 0;                    // the frame the parts last moved on
    LLUUID on;                          // whose bones are turned right now
    std::vector<Kept> kept;
};
State& state() { static State s; return s; }

bool known(int part) { return part >= 0 && part < Policy::kParts && part != Policy::Eyes; }
Policy::Vec vec(const LLVector3& v) { return {v.mV[VX], v.mV[VY], v.mV[VZ]}; }
LLVector3 vec(const Policy::Vec& v) { return LLVector3(v.x, v.y, v.z); }

// Tracking belongs to whoever is being posed, or to you, like the face tool.
bool mine(const LLVOAvatar& avatar)
{
    const LLUUID& posed = AurexaPose::session().target;
    return posed.notNull() ? avatar.getID() == posed : avatar.isSelf();
}

// What the pointer is on in the world, looked up a few times a second.
void readPointer()
{
    auto& s = state();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < s.nextRay || !gViewerWindow) return;
    s.nextRay = now + .08;
    const LLRect view = gViewerWindow->getWorldViewRectScaled();
    const S32 mx = gViewerWindow->getCurrentMouseX(), my = gViewerWindow->getCurrentMouseY();
    // Over photo mode's own keys, or while dragging, it stays on what it had.
    if (!gFocusMgr.getAppHasFocus() || gFocusMgr.getMouseCapture() || !view.pointInRect(mx, my) || (s.pointerTest && s.pointerTest(mx, my))) return;
    LLVector4a hit;
    hit.clear();
    LLVector3 point;
    if (LLViewerObject* found = gViewerWindow->cursorIntersect(mx, my, 512.f, nullptr, -1, true, true, true, false, nullptr, nullptr, nullptr, &hit))
    {
        // Nobody looks at their own nose.
        const bool self = isAgentAvatarValid() && (found == gAgentAvatarp || (found->isAttachment() && found->getAvatar() == gAgentAvatarp));
        if (self) return;
        point.set(hit.getF32ptr());
    }
    // Open sky: a spot a good way along the pointer.
    if (point.isExactlyZero()) point = LLViewerCamera::getInstance()->getOrigin() + gViewerWindow->mouseDirectionGlobal(mx, my) * 20.f;
    s.pointerAt = gAgent.getPosGlobalFromAgent(point);
    s.havePointer = true;
}

// The spot everything follows this frame.
LLVector3 targetPoint()
{
    auto& s = state();
    if (s.target == Policy::Held && s.haveHeld) return gAgent.getPosAgentFromGlobal(s.heldAt);
    if (s.target == Policy::Pointer)
    {
        readPointer();
        if (s.havePointer) return gAgent.getPosAgentFromGlobal(s.pointerAt);
    }
    return LLViewerCamera::getInstance()->getOrigin();
}

// Turns a chain of bones so the direction `from`, which its last bone carries,
// comes round to `to`. The turn is about one line in the world, so the shares
// add up and the animation underneath keeps its own lean and tilt.
void turnChain(LLVOAvatar& avatar, const Policy::Link* chain, size_t links, const LLVector3& from, const LLVector3& to, F32 amount)
{
    const Policy::Turn turn = Policy::turn(vec(from), vec(to));
    const F32 angle = turn.angle * Policy::smooth(amount);
    if (!(angle > .0005f)) return;
    const LLVector3 axis = vec(turn.axis);
    auto& kept = state().kept;
    for (size_t i = 0; i < links; ++i)
    {
        LLJoint* joint = avatar.getJoint(chain[i].joint);
        LLJoint* parent = joint ? joint->getParent() : nullptr;
        if (!joint || !parent) continue;
        const LLQuaternion rotation = joint->getRotation(), around = parent->getWorldRotation();
        kept.push_back({chain[i].joint, rotation});
        // A turn in the world, written in the bone's own terms.
        joint->setRotation(rotation * around * LLQuaternion(angle * chain[i].share, axis) * ~around);
    }
}
}

namespace AeloTrack
{
bool on(int part)
{
    if (part == Policy::Eyes) return AeloFace::eyes() == AeloFacePolicy::EyesOnCamera;
    return known(part) && state().part[size_t(part)].on;
}
void set(int part, bool value)
{
    if (part == Policy::Eyes) AeloFace::setEyes(value ? AeloFacePolicy::EyesOnCamera : AeloFacePolicy::EyesFree);
    else if (known(part)) state().part[size_t(part)].on = value;
}
int target() { return state().target; }
void setTarget(int target)
{
    auto& s = state();
    target = llclamp(target, int(Policy::Camera), int(Policy::Held));
    if (target == Policy::Held && s.target != Policy::Held)
    {
        // The spot it follows right now stays where it is: the lens, or what the pointer was on.
        s.heldAt = gAgent.getPosGlobalFromAgent(targetPoint());
        s.haveHeld = true;
    }
    s.target = target;
}
float reach() { return state().reach; }
void setReach(float slider) { state().reach = Policy::unit01(slider); }
float quick() { return state().quick; }
void setQuick(float slider) { state().quick = Policy::unit01(slider); }
bool following()
{
    for (int part = 0; part < Policy::kParts; ++part) if (on(part)) return true;
    return false;
}
void stop()
{
    for (auto& part : state().part) part.on = false;
    if (on(Policy::Eyes)) set(Policy::Eyes, false);
}
void clear()
{
    auto& s = state();
    s.part = {};
    s.target = Policy::Camera;
    s.havePointer = s.haveHeld = false;
    // Bones already turned this frame are put back by the next update, as always.
}
void setPointerTest(std::function<bool(int, int)> test) { state().pointerTest = std::move(test); }
bool eyePoint(LLVector3& point)
{
    if (state().target == Policy::Camera) return false;
    point = targetPoint();
    return true;
}

// Bones are still turning while a part that was switched off glides back.
static bool active()
{
    for (int part = 0; part < Policy::kParts; ++part)
        if (known(part) && (state().part[size_t(part)].on || state().part[size_t(part)].amount > 0.f)) return true;
    return false;
}
bool wears(const LLVOAvatar& avatar) { return mine(avatar) && active(); }

void beforeUpdate(LLVOAvatar& avatar)
{
    auto& s = state();
    if (s.kept.empty() || s.on != avatar.getID()) return;
    for (auto one = s.kept.rbegin(); one != s.kept.rend(); ++one)
        if (auto* joint = avatar.getJoint(one->joint)) joint->setRotation(one->rotation);
    s.kept.clear();
    s.on.setNull();
}

bool afterUpdate(LLVOAvatar& avatar)
{
    auto& s = state();
    if (!mine(avatar) || !active()) return false;
    if (!s.kept.empty())
    {
        // Still on from a moment ago, here or on whoever was posed before: take it off first.
        LLVOAvatar* had = s.on == avatar.getID() ? &avatar : nullptr;
        if (!had) if (LLViewerObject* object = gObjectList.findObject(s.on); object && !object->isDead()) had = object->asAvatar();
        if (had) beforeUpdate(*had);
        s.kept.clear();
        s.on.setNull();
    }
    LLJoint* pelvis = avatar.getJoint("mPelvis");
    LLJoint* chest = avatar.getJoint("mChest");
    LLJoint* head = avatar.getJoint("mHead");
    if (!pelvis || !chest || !head) return false;

    // Parts move once a frame, however many times the avatar is updated in it.
    const U32 count = LLFrameTimer::getFrameCount();
    const F32 seconds = count == s.easedOn ? 0.f : llclamp(gFrameIntervalSeconds.value(), 0.f, .1f);
    s.easedOn = count;
    const bool snap = AeloAppearance::tokens.reduceMotion;
    const F32 blend = snap ? 1.f : Policy::blend(seconds, s.quick), reach = Policy::reachOf(s.reach);
    const LLVector3 target = targetPoint();

    // A part on its way in or out. Nothing to do once it is all the way out.
    const auto step = [&](int which) -> PartState*
    {
        PartState& part = s.part[size_t(which)];
        part.amount = snap ? (part.on ? 1.f : 0.f) : Policy::faded(part.amount, part.on, seconds);
        if (part.amount > 0.f) return &part;
        part.fresh = true;
        return nullptr;
    };
    // Where a part looks: toward the target as seen from the part it sits on, no
    // farther than it can turn. A part gliding out keeps looking where it was.
    const auto settle = [&](PartState& part, const LLVector3& from, const LLQuaternion& base, const Policy::Limits& limits)
    {
        LLVector3 to = target - from;
        if (part.on && to.normalize() > .02f)
        {
            const Policy::Vec want = Policy::aimed(vec(to * ~base), limits, reach);
            part.shown = part.fresh ? want : Policy::toward(part.shown, want, blend);
            part.fresh = false;
        }
        return vec(part.shown) * base;
    };

    // The upper body first, then the head on top of it, then the arms.
    if (PartState* part = step(Policy::Body))
    {
        const LLVector3 ahead = LLVector3::x_axis * chest->getWorldRotation();
        const LLVector3 wanted = settle(*part, chest->getWorldPosition(), pelvis->getWorldRotation(), Policy::kBody);
        turnChain(avatar, Policy::kBodyChain, std::size(Policy::kBodyChain), ahead, wanted, part->amount);
    }
    if (PartState* part = step(Policy::Head))
    {
        LLVector3 eyes = head->getWorldPosition();
        LLJoint* left = avatar.getJoint("mEyeLeft");
        LLJoint* right = avatar.getJoint("mEyeRight");
        if (left && right) eyes = (left->getWorldPosition() + right->getWorldPosition()) * .5f;
        const LLVector3 ahead = LLVector3::x_axis * head->getWorldRotation();
        const LLVector3 wanted = settle(*part, eyes, chest->getWorldRotation(), Policy::kHead);
        turnChain(avatar, Policy::kHeadChain, std::size(Policy::kHeadChain), ahead, wanted, part->amount);
    }
    const auto arm = [&](int which, const char* shoulder, const char* elbow, const char* wrist, const Policy::Limits& limits)
    {
        PartState* part = step(which);
        if (!part) return;
        LLJoint* top = avatar.getJoint(shoulder);
        LLJoint* middle = avatar.getJoint(elbow);
        LLJoint* hand = avatar.getJoint(wrist);
        if (!top || !middle || !hand) return;
        // A bent elbow straightens most of the way, so the hand goes where the arm points.
        LLVector3 upper = middle->getWorldPosition() - top->getWorldPosition(), fore = hand->getWorldPosition() - middle->getWorldPosition();
        const Policy::Link bend[]{{elbow, Policy::kStraighten}};
        if (upper.normalize() > .01f && fore.normalize() > .01f) turnChain(avatar, bend, 1, fore, upper, part->amount);
        LLVector3 along = hand->getWorldPosition() - top->getWorldPosition();
        if (along.normalize() < .01f) return;
        const LLVector3 wanted = settle(*part, top->getWorldPosition(), chest->getWorldRotation(), limits);
        const Policy::Link lift[]{{shoulder, 1.f}};
        turnChain(avatar, lift, 1, along, wanted, part->amount);
    };
    arm(Policy::LeftArm, "mShoulderLeft", "mElbowLeft", "mWristLeft", Policy::kLeftArm);
    arm(Policy::RightArm, "mShoulderRight", "mElbowRight", "mWristRight", Policy::kRightArm);

    if (s.kept.empty()) return false;
    s.on = avatar.getID();
    return true;
}
}
