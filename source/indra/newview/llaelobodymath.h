/** Aelo Motion: leg IK and foot planting maths. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure maths with no viewer dependencies, so it can be tested on its own.
 * Vectors are in metres, z up. Rotations use the usual q * v * q^-1 order:
 * mul(a, b) applies b first, then a. llaelobodymotion.cpp converts to LL types.
 */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloBody
{
struct V3 { float x = 0.f, y = 0.f, z = 0.f; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 normalize(V3 a, V3 fallback = {0.f, 0.f, 1.f})
{
    const float l = length(a);
    return l > 1e-6f ? a * (1.f / l) : fallback;
}

struct Q { float x = 0.f, y = 0.f, z = 0.f, w = 1.f; };
inline Q mul(Q a, Q b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Q axisAngle(V3 axis, float angle)
{
    axis = normalize(axis);
    const float s = std::sin(angle * .5f);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle * .5f)};
}
inline V3 rotate(Q q, V3 v)
{
    const V3 u{q.x, q.y, q.z};
    const V3 t = cross(u, v) * 2.f;
    return v + t * q.w + cross(u, t);
}
// The shortest rotation taking direction a onto direction b.
inline Q fromTo(V3 a, V3 b)
{
    a = normalize(a);
    b = normalize(b);
    const float c = std::clamp(dot(a, b), -1.f, 1.f);
    if (c > .999999f) return {};
    if (c < -.999999f)
    {
        const V3 side = std::fabs(a.x) < .9f ? V3{1.f, 0.f, 0.f} : V3{0.f, 1.f, 0.f};
        return axisAngle(cross(a, side), 3.14159265f);
    }
    return axisAngle(cross(a, b), std::acos(c));
}
// A fraction of a rotation (0 = none, 1 = all of it).
inline Q partial(Q q, float t)
{
    t = std::clamp(t, 0.f, 1.f);
    if (q.w < 0.f) q = {-q.x, -q.y, -q.z, -q.w};
    const float angle = 2.f * std::acos(std::clamp(q.w, -1.f, 1.f));
    const V3 axis{q.x, q.y, q.z};
    return length(axis) < 1e-6f ? Q{} : axisAngle(axis, angle * t);
}
inline float angleOf(Q q)
{
    return 2.f * std::acos(std::clamp(std::fabs(q.w), 0.f, 1.f));
}

// Two-bone leg IK. Returns world-space turns for the hip and the knee so the
// ankle lands on the target. The knee bends in the plane it already bends in,
// so the animation's knee direction is kept. Unreachable targets straighten
// the leg towards them instead of snapping.
struct LegTurn { Q hip, knee; };
inline LegTurn solveLeg(V3 hip, V3 knee, V3 ankle, V3 target, V3 forward)
{
    const float upper = length(knee - hip), lower = length(ankle - knee);
    LegTurn out;
    if (upper < 1e-4f || lower < 1e-4f) return out;
    const float reach = std::clamp(length(target - hip), std::fabs(upper - lower) + 1e-3f, upper + lower - 1e-3f);
    const V3 toHip = normalize(hip - knee), toAnkle = normalize(ankle - knee);
    const float now = std::acos(std::clamp(dot(toHip, toAnkle), -1.f, 1.f));
    const float want = std::acos(std::clamp((upper * upper + lower * lower - reach * reach) / (2.f * upper * lower), -1.f, 1.f));
    // A straight leg has no bend plane yet: bend it forwards, like a knee does.
    V3 axis = cross(toHip, toAnkle);
    const bool straight = length(axis) < 1e-4f;
    if (straight) axis = cross(normalize(ankle - hip), normalize(forward, {1.f, 0.f, 0.f}));
    axis = normalize(axis, {0.f, 1.f, 0.f});
    // Turn the lower leg so the angle between the bones becomes `want`.
    out.knee = axisAngle(axis, now - want);
    const V3 bent = rotate(out.knee, ankle - knee);
    if (straight ? dot(bent, forward) > 0.f
                 : std::fabs(std::acos(std::clamp(dot(toHip, normalize(bent)), -1.f, 1.f)) - want) > 1e-3f)
        out.knee = axisAngle(axis, want - now);  // the other way: knees bend forwards, feet go back
    const V3 newAnkle = knee + rotate(out.knee, ankle - knee);
    out.hip = fromTo(newAnkle - hip, target - hip);
    return out;
}

// Frame-rate independent easing towards a value over roughly `seconds`.
inline float ease(float value, float target, float dt, float seconds)
{
    if (seconds <= 1e-3f) return target;
    return value + (target - value) * (1.f - std::exp(-std::max(dt, 0.f) / seconds));
}

// How far a foot moves, from where the animation put it, to stand on the real
// ground. `ground` is the height under the foot, `centre` the height under the
// body: animations are made for flat ground at the body's height.
struct Feet { float pelvis = 0.f, left = 0.f, right = 0.f; };
inline Feet placeFeet(float groundLeft, float groundRight, float centre, float maxStep)
{
    const float left = std::clamp(groundLeft - centre, -maxStep, maxStep);
    const float right = std::clamp(groundRight - centre, -maxStep, maxStep);
    Feet out;
    // Lower the hips so the lower foot can reach; never lift the body.
    out.pelvis = std::min(0.f, std::min(left, right));
    out.left = left - out.pelvis;
    out.right = right - out.pelvis;
    return out;
}

// Keeps a foot still on the ground while the animation has it planted, so it
// does not slide. The lock eases in and out, and lets go before the leg would
// have to stretch.
struct FootLock
{
    V3 at;
    float weight = 0.f;
    bool locked = false;
    // planted: the animation has this foot down. Returns where the foot goes.
    V3 update(V3 animated, bool planted, float dt, float strength, float maxStretch = .16f)
    {
        if (planted && !locked)
        {
            locked = true;
            at = animated;
        }
        if (locked && (!planted || length(V3{animated.x - at.x, animated.y - at.y, 0.f}) > maxStretch)) locked = false;
        weight = ease(weight, locked ? std::clamp(strength, 0.f, 1.f) : 0.f, dt, locked ? .06f : .09f);
        if (weight < 1e-3f) return animated;
        // Only the sideways position is held; height follows the ground.
        return {animated.x + (at.x - animated.x) * weight, animated.y + (at.y - animated.y) * weight, animated.z};
    }
};
}
