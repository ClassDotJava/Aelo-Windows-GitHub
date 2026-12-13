/** Small motions inside a window: what glides, springs and ripples. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure maths with no viewer dependencies. A widget names itself (its address)
 * and the part that moves; the value is kept here, stepped once a frame on the
 * clock windows already share, and forgotten soon after it stops being drawn.
 * Anything drawn again after a pause starts where it belongs, never mid-way. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include "llaelowindowmotion.h"

namespace AeloFluid
{
enum class Part : std::uint32_t { On, Press, Scale, Tilt, Focus, Show, Low, High };

struct Feel { float stiffness, damping; };
inline constexpr Feel quick{900.f, 60.f};    // colours and presses: about 0.12 s
inline constexpr Feel smooth{380.f, 39.f};   // marks that travel: about 0.28 s
inline constexpr Feel springy{520.f, 29.f};  // tiles and ticks: one small, soft overshoot

struct Value
{
    float at = 0.f, speed = 0.f;
    unsigned frame = 0;

    void step(float target, float seconds, Feel feel)
    {
        // Fixed small steps, so it moves alike at 30 and 240 frames a second.
        for (float left = std::clamp(seconds, 0.f, .1f); left > 0.f; left -= .004f)
        {
            const float h = std::min(left, .004f);
            speed += (feel.stiffness * (target - at) - feel.damping * speed) * h;
            at += speed * h;
        }
        if (std::abs(target - at) < .0005f && std::abs(speed) < .005f) { at = target; speed = 0.f; }
    }
};

constexpr unsigned rest = 12; // frames without drawing after which a value starts afresh

inline std::unordered_map<std::uint64_t, Value>& values()
{
    static std::unordered_map<std::uint64_t, Value> kept;
    return kept;
}

inline std::uint64_t name(const void* owner, Part part)
{
    return (std::uint64_t(reinterpret_cast<std::uintptr_t>(owner)) << 4) | std::uint64_t(part);
}

// Follows target from wherever it is now. Drawn for the first time, it is simply there.
inline float follow(const void* owner, Part part, float target, Feel feel = smooth)
{
    const auto& clock = AeloWindowMotion::clock;
    auto& kept = values();
    static unsigned swept = 0;
    if (kept.size() > 256 && clock.frame - swept > 600)
    {
        swept = clock.frame;
        for (auto each = kept.begin(); each != kept.end();)
            if (clock.frame - each->second.frame > rest) each = kept.erase(each);
            else ++each;
    }
    const auto [found, fresh] = kept.try_emplace(name(owner, part));
    auto& value = found->second;
    if (fresh || clock.frame - value.frame > rest) value = {target, 0.f, clock.frame};
    else if (value.frame != clock.frame)
    {
        value.step(target, clock.seconds, feel);
        value.frame = clock.frame;
    }
    return value.at;
}

// Puts a value somewhere without travelling there.
inline void place(const void* owner, Part part, float at)
{
    values()[name(owner, part)] = {at, 0.f, AeloWindowMotion::clock.frame};
}

// Where a button was pressed, as a share of its size, for the ripple that starts there.
struct Touch
{
    const void* owner = nullptr;
    float x = .5f, y = .5f, age = 0.f;
    unsigned frame = 0;
};
constexpr float rippleSeconds = .55f;

inline std::array<Touch, 8> touches;

inline void touch(const void* owner, float x, float y)
{
    static std::size_t next = 0;
    auto* spot = &touches[next % touches.size()];
    for (auto& each : touches) if (each.owner == owner) spot = &each;
    if (spot->owner != owner) ++next;
    *spot = {owner, std::clamp(x, 0.f, 1.f), std::clamp(y, 0.f, 1.f), 0.f, AeloWindowMotion::clock.frame};
}

// The ripple still running on this widget, moved on by this frame.
inline const Touch* ripple(const void* owner)
{
    const auto& clock = AeloWindowMotion::clock;
    for (auto& each : touches)
        if (owner && each.owner == owner)
        {
            if (clock.frame - each.frame > rest || each.age >= rippleSeconds)
            {
                each.owner = nullptr;
                return nullptr;
            }
            if (each.frame != clock.frame)
            {
                each.age += clock.seconds;
                each.frame = clock.frame;
            }
            return &each;
        }
    return nullptr;
}

// It spreads fast and slows down, and is only let go once it has arrived.
inline float rippleReach(float age)
{
    const float left = 1.f - std::clamp(age / .38f, 0.f, 1.f);
    return 1.f - left * left * left;
}
inline float rippleStrength(float age)
{
    const float t = std::clamp((age - .16f) / (rippleSeconds - .16f), 0.f, 1.f);
    return 1.f - t * t * (3.f - 2.f * t);
}
}
