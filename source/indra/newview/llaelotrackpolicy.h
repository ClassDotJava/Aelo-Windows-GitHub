/** Photo mode's tracking: how far a head, a chest or an arm may turn toward
 * what it follows, and how it gets there. No viewer types here, so the rules
 * are tested on their own.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <cmath>

namespace AeloTrackPolicy
{
enum Part { Head, Eyes, Body, LeftArm, RightArm, kParts };
enum Target { Camera, Pointer, Held, kTargets };

// The avatar's own directions: x ahead, y to its left, z up.
struct Vec { float x = 0.f, y = 0.f, z = 0.f; };
inline float dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec cross(const Vec& a, const Vec& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(const Vec& v) { return std::sqrt(dot(v, v)); }
inline Vec unit(const Vec& v, const Vec& otherwise = {1.f, 0.f, 0.f})
{
    const float size = length(v);
    return size > 1e-6f && std::isfinite(size) ? Vec{v.x / size, v.y / size, v.z / size} : otherwise;
}
inline float unit01(float value) { return value == value ? std::min(std::max(value, 0.f), 1.f) : 0.f; }
inline constexpr float kPi = 3.14159265358979f, kToRadians = kPi / 180.f;

// Degrees. To the left and up are positive.
struct Angles { float yaw = 0.f, pitch = 0.f; };
inline Angles anglesOf(const Vec& way)
{
    const Vec d = unit(way);
    return {std::atan2(d.y, d.x) / kToRadians, std::atan2(d.z, std::sqrt(d.x * d.x + d.y * d.y)) / kToRadians};
}
inline Vec direction(const Angles& a)
{
    const float yaw = a.yaw * kToRadians, pitch = a.pitch * kToRadians;
    return {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
}

// How far a part turns away from the part it sits on, in degrees.
struct Limits { float right, left, down, up; };
inline constexpr Limits kHead{70.f, 70.f, 40.f, 40.f};      // from the chest
inline constexpr Limits kBody{45.f, 45.f, 15.f, 15.f};      // from the hips
inline constexpr Limits kLeftArm{50.f, 150.f, 85.f, 85.f};  // across the chest, and round to the back
inline constexpr Limits kRightArm{150.f, 50.f, 85.f, 85.f};

// The "How far it turns" slider: from half as far to a third farther.
inline constexpr float kNaturalReach = .625f;               // where the slider starts: 100%
inline float reachOf(float slider) { return .5f + unit01(slider) * .8f; }
inline Angles limited(const Angles& want, const Limits& limits, float reach)
{
    reach = std::min(std::max(reach == reach ? reach : 1.f, 0.f), 1.5f);
    const auto within = [reach](float value, float low, float high, float most)
    {
        return std::min(std::max(value, -std::min(low * reach, most)), std::min(high * reach, most));
    };
    // Never right round, and never straight up: there the way to turn is anyone's guess.
    return {within(want.yaw, limits.right, limits.left, 170.f), within(want.pitch, limits.down, limits.up, 88.f)};
}
// Where a part ends up looking: toward `way`, no farther than it can turn.
inline Vec aimed(const Vec& way, const Limits& limits, float reach) { return direction(limited(anglesOf(way), limits, reach)); }

// The "How quickly" slider: from a slow glide to almost at once.
inline float settleSeconds(float slider) { return .5f - unit01(slider) * .44f; }
inline float blend(float seconds, float slider) { return seconds > 0.f ? 1.f - std::exp(-seconds / settleSeconds(slider)) : 0.f; }
inline Vec toward(const Vec& shown, const Vec& want, float amount)
{
    amount = unit01(amount);
    const Vec mixed{shown.x + (want.x - shown.x) * amount, shown.y + (want.y - shown.y) * amount, shown.z + (want.z - shown.z) * amount};
    // Straight through the middle there is no way round to pick: go there at once.
    return length(mixed) < .05f ? unit(want) : unit(mixed);
}
// A part glides in when it is turned on, and back to its animation when it is turned off.
inline constexpr float kFadeSeconds = .4f;
inline float faded(float amount, bool on, float seconds) { return unit01(amount + (on ? seconds : -seconds) / kFadeSeconds); }
inline float smooth(float amount) { amount = unit01(amount); return amount * amount * (3.f - 2.f * amount); }

// The shortest turn that takes one direction to another: radians about an axis, right-handed.
struct Turn { Vec axis{0.f, 0.f, 1.f}; float angle = 0.f; };
inline Turn turn(const Vec& from, const Vec& to)
{
    const Vec a = unit(from), b = unit(to), across = cross(a, b);
    const float sine = length(across), cosine = dot(a, b);
    if (sine < 1e-5f)
    {
        if (cosine > 0.f) return {};
        // Straight behind: round the upright, or round the side when it points up or down.
        const float lean = a.z;
        Vec round{-a.x * lean, -a.y * lean, 1.f - a.z * lean};
        if (length(round) < 1e-3f) round = Vec{0.f, 1.f, 0.f};
        return {unit(round), kPi};
    }
    return {Vec{across.x / sine, across.y / sine, across.z / sine}, std::atan2(sine, cosine)};
}
// A direction after such a turn.
inline Vec turned(const Vec& v, const Turn& by)
{
    const float c = std::cos(by.angle), s = std::sin(by.angle), along = dot(by.axis, v) * (1.f - c);
    const Vec side = cross(by.axis, v);
    return {v.x * c + side.x * s + by.axis.x * along, v.y * c + side.y * s + by.axis.y * along, v.z * c + side.z * s + by.axis.z * along};
}

// The bones that share a turn, from the body outward, and how much of it each takes.
struct Link { const char* joint; float share; };
inline constexpr Link kBodyChain[]{{"mTorso", .45f}, {"mChest", .55f}};
inline constexpr Link kHeadChain[]{{"mNeck", .4f}, {"mHead", .6f}};
// A reaching arm straightens its elbow this much of the way.
inline constexpr float kStraighten = .8f;
}
