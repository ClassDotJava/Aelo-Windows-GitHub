/** Aelo Motion: feet that follow the ground and stay planted. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelobodymotion.h"
#include "llaelomotionshare.h"
#include "llaelobodymath.h"
#include "llagentcamera.h"
#include "llanimationstates.h"
#include "llframetimer.h"
#include "lltextbox.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llvoavatar.h"
#include <unordered_map>

namespace
{
using namespace AeloBody;

V3 toV3(const LLVector3& p) { return {p.mV[VX], p.mV[VY], p.mV[VZ]}; }
// Same components; LL composes in the other order (see setWorldTurn).
LLQuaternion toLL(Q q) { return LLQuaternion(q.x, q.y, q.z, q.w); }

// Turn a joint in world space. LL quaternions apply left to right, so
// "existing, then turn" is existing * turn.
void setWorldTurn(LLJoint* joint, Q turn)
{
    joint->setWorldRotation(joint->getWorldRotation() * toLL(turn));
}

// What this viewer wrote to a joint last frame. A joint that no animation
// touched this frame still holds it, so start again from the animation's own
// value: corrections never pile up frame after frame.
struct Written
{
    LLQuaternion rotation, base;
    bool has = false;
};
void restore(LLJoint* joint, Written& w)
{
    if (w.has && joint->getRotation() == w.rotation) joint->setRotation(w.base);
    w.has = false;
}
void remember(LLJoint* joint, Written& w, const LLQuaternion& base)
{
    w.base = base;
    w.rotation = joint->getRotation();
    w.has = true;
}

struct Leg
{
    LLJoint *hip = nullptr, *knee = nullptr, *ankle = nullptr;
    Written hipWritten, kneeWritten, ankleWritten;
    FootLock lock;
    float raise = 0.f, ground = 0.f, rest = 1.f, plant = 0.f;
    LLVector3 normal = LLVector3::z_axis;
    bool grounded = false;
};

struct State
{
    Leg left, right;
    LLJoint* pelvis = nullptr;
    LLVector3 pelvisWritten, pelvisBase;
    bool pelvisHas = false;
    float drop = 0.f, centre = 0.f;
    bool centreFound = false;
    F64 touched = 0.;
    U32 frame = 0;
};
std::unordered_map<LLUUID, State> states;

void undo(State& s)
{
    for (Leg* leg : {&s.left, &s.right})
    {
        if (!leg->hip) continue;
        restore(leg->ankle, leg->ankleWritten);
        restore(leg->knee, leg->kneeWritten);
        restore(leg->hip, leg->hipWritten);
    }
    if (s.pelvis && s.pelvisHas && s.pelvis->getPosition() == s.pelvisWritten) s.pelvis->setPosition(s.pelvisBase);
    s.pelvisHas = false;
}

// Ground under a point. False when there is nothing within a metre.
bool groundAt(LLVOAvatar& avatar, const LLVector3& at, F32& height, LLVector3& normal)
{
    LLVector3 hit, n;
    avatar.getGround(at, hit, n);
    if (std::fabs(hit.mV[VZ] - at.mV[VZ]) >= .98f || n.isExactlyZero()) return false;
    height = hit.mV[VZ];
    normal = n;
    normal.normVec();
    return true;
}
}

bool AeloBodyMotion::enabled()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloBodyMotion", false);
    return on;
}

void LLVOAvatar::updateAeloBody(bool visible)
{
    static LLCachedControl<bool> feetOn(gSavedSettings, "AeloBodyMotionFeet", true);
    static LLCachedControl<bool> plantOn(gSavedSettings, "AeloBodyMotionPlant", true);
    static LLCachedControl<bool> slopeOn(gSavedSettings, "AeloBodyMotionSlope", true);
    static LLCachedControl<bool> others(gSavedSettings, "AeloBodyMotionOthers", true);
    static LLCachedControl<F32> plantStrength(gSavedSettings, "AeloBodyMotionPlantStrength", .75f);
    static LLCachedControl<F32> stepLimit(gSavedSettings, "AeloBodyMotionMaxStep", .45f);
    static LLCachedControl<F32> smoothing(gSavedSettings, "AeloBodyMotionSmoothing", .12f);
    static LLCachedControl<F32> range(gSavedSettings, "AeloBodyMotionRange", 24.f);
    static LLCachedControl<F32> slopeLimit(gSavedSettings, "AeloBodyMotionSlopeLimit", 25.f);

    const F64 now = LLFrameTimer::getElapsedSeconds();
    // Forget avatars that have not been drawn for a while.
    static F64 nextSweep = 0.;
    if (now >= nextSweep)
    {
        nextSweep = now + 5.;
        for (auto it = states.begin(); it != states.end();)
            it = now - it->second.touched > 5. ? states.erase(it) : std::next(it);
    }

    auto found = states.find(getID());
    const bool nearby = isSelf() ||
        (others && (getPositionAgent() - LLViewerCamera::getInstance()->getOrigin()).magVec() <= F32(range));
    const bool wanted = AeloBodyMotion::enabled() && visible && nearby && mRoot && mPelvisp &&
        !isUIAvatar() && !isControlAvatar() && !isSitting() && !getParent() && !mInAir &&
        !isMotionActive(ANIM_AGENT_FLY) && !isMotionActive(ANIM_AGENT_HOVER) &&
        (isSelf() || !AeloMotionShare::hidden(getID())) && !(isSelf() && gAgentCamera.cameraMouselook()) && (isSelf() || !isImpostor());
    if (!wanted)
    {
        // Hand the legs back to the animation exactly as it left them.
        if (found != states.end())
        {
            undo(found->second);
            states.erase(found);
        }
        return;
    }

    State& s = states[getID()];
    s.touched = now;
    if (!s.pelvis)
    {
        s.pelvis = mPelvisp;
        s.left.hip = getJoint("mHipLeft");
        s.left.knee = getJoint("mKneeLeft");
        s.left.ankle = getJoint("mAnkleLeft");
        s.right.hip = getJoint("mHipRight");
        s.right.knee = getJoint("mKneeRight");
        s.right.ankle = getJoint("mAnkleRight");
    }
    if (!s.left.hip || !s.left.knee || !s.left.ankle || !s.right.hip || !s.right.knee || !s.right.ankle) return;
    const F32 dt = llclamp(LLFrameTimer::getFrameDeltaTimeF32(), 0.f, .1f);

    // Start from exactly what the animations made this frame.
    undo(s);
    s.pelvisBase = s.pelvis->getPosition();
    mRoot->updateWorldMatrixChildren();

    // Ground under each foot and under the body. Others refresh every other
    // frame; you, every frame.
    const bool probe = isSelf() || (s.frame++ % 2) == 0;
    const LLVector3 ankleLeft = s.left.ankle->getWorldPosition(), ankleRight = s.right.ankle->getWorldPosition();
    if (probe)
    {
        LLVector3 centreNormal;
        LLVector3 body = mRoot->getWorldPosition();
        body.mV[VZ] = llmin(ankleLeft.mV[VZ], ankleRight.mV[VZ]);
        s.centreFound = groundAt(*this, body, s.centre, centreNormal);
        s.left.grounded = groundAt(*this, ankleLeft, s.left.ground, s.left.normal);
        s.right.grounded = groundAt(*this, ankleRight, s.right.ground, s.right.normal);
    }
    const F32 legLength = (s.left.knee->getWorldPosition() - s.left.hip->getWorldPosition()).magVec() +
                          (ankleLeft - s.left.knee->getWorldPosition()).magVec();
    const F32 maxStep = llmin(F32(stepLimit), .5f * legLength);
    Feet feet;
    if (feetOn && s.centreFound)
        feet = placeFeet(s.left.grounded ? s.left.ground : s.centre, s.right.grounded ? s.right.ground : s.centre,
                         s.centre, maxStep);

    // Lower the hips first, so the lower foot can reach.
    s.drop = ease(s.drop, feet.pelvis, dt, F32(smoothing));
    if (std::fabs(s.drop) > 1e-4f)
    {
        const LLVector3 local = LLVector3(0.f, 0.f, s.drop) * ~mRoot->getWorldRotation();
        s.pelvis->setPosition(s.pelvisBase + local);
        s.pelvisWritten = s.pelvis->getPosition();
        s.pelvisHas = true;
        mRoot->updateWorldMatrixChildren();
    }

    const V3 forward = toV3(LLVector3::x_axis * mRoot->getWorldRotation());
    const F32 tilt = llclamp(F32(slopeLimit), 0.f, 45.f) * DEG_TO_RAD;
    for (Leg* leg : {&s.left, &s.right})
    {
        const F32 want = leg == &s.left ? feet.left : feet.right;
        // Lift onto a step a little faster than stepping down, so toes never
        // dip into the step's edge.
        const F32 settle = smoothing;
        leg->raise = ease(leg->raise, want, dt, want > leg->raise ? settle * .5f : settle);

        const LLQuaternion hipBase = leg->hip->getRotation(), kneeBase = leg->knee->getRotation(),
                           ankleBase = leg->ankle->getRotation();
        const LLQuaternion ankleWorld = leg->ankle->getWorldRotation();
        const V3 animated = toV3(leg->ankle->getWorldPosition());

        // Planted: the animation has this ankle near its lowest height.
        const F32 height = animated.z - s.drop - (s.centreFound ? s.centre : animated.z);
        leg->rest = llmin(ease(leg->rest, height, dt, 2.f), height);
        const bool planted = plantOn && height < leg->rest + .035f;
        leg->plant = ease(leg->plant, planted ? 1.f : 0.f, dt, .08f);

        V3 target = animated + V3{0.f, 0.f, leg->raise};
        target = leg->lock.update(target, planted, dt, plantOn ? F32(plantStrength) : 0.f);
        if (length(target - animated) < 5e-4f && !slopeOn) continue;

        const LegTurn turn = solveLeg(toV3(leg->hip->getWorldPosition()), toV3(leg->knee->getWorldPosition()),
                                      animated, target, forward);
        setWorldTurn(leg->knee, turn.knee);
        setWorldTurn(leg->hip, turn.hip);
        leg->hip->updateWorldMatrixChildren();

        // The foot keeps the animation's angle, tipped to lie on a slope
        // while it is down.
        Q lie;
        if (slopeOn && leg->grounded && feetOn)
        {
            lie = fromTo({0.f, 0.f, 1.f}, toV3(leg->normal));
            if (angleOf(lie) > tilt && angleOf(lie) > 1e-4f) lie = partial(lie, tilt / angleOf(lie));
            lie = partial(lie, leg->plant);
        }
        leg->ankle->setWorldRotation(ankleWorld * toLL(lie));
        leg->ankle->updateWorldMatrixChildren();

        remember(leg->hip, leg->hipWritten, hipBase);
        remember(leg->knee, leg->kneeWritten, kneeBase);
        remember(leg->ankle, leg->ankleWritten, ankleBase);
    }
}

LLFloaterAeloBodyMotion::LLFloaterAeloBodyMotion(const LLSD& key) : LLFloater(key) {}

bool LLFloaterAeloBodyMotion::postBuild()
{
    refreshState();
    return true;
}

void LLFloaterAeloBodyMotion::refreshState()
{
    std::string status;
    if (!AeloBodyMotion::enabled()) status = "Aelo Motion is off. Your settings are kept for when you turn it on.";
    else if (gAgentCamera.cameraMouselook()) status = "On. Paused in mouselook, where your legs are out of view.";
    else status = std::string("On. ") + (gSavedSettings.getBOOL("AeloBodyMotionOthers")
        ? "Your feet and the feet of avatars near you follow the ground."
        : "Your feet follow the ground. Avatars near you are left as they are.");
    getChild<LLTextBox>("status")->setText(status);
}

void LLFloaterAeloBodyMotion::draw()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now >= mNextRefresh)
    {
        mNextRefresh = now + .5;
        refreshState();
    }
    LLFloater::draw();
}
