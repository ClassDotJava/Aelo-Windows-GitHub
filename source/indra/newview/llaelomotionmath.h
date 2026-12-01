/** Aelo motion: the springs and curves every Halo piece moves with. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure maths, no viewer dependencies, so the same feel is shared by the HUD,
 * chat, inventory, search and preferences, and can be tested on its own.
 * Use AeloMotion::reduced() (llaelomotion.h) to honour Reduce motion. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloMotion
{
// A damped spring: values chase their target with a little overshoot, which is
// what makes things feel springy rather than slid. Frame-rate independent
// (fixed 4 ms steps); a long pause cannot make it explode.
struct Spring
{
    float value = 0.f, velocity = 0.f;
    void step(float target, float dt, float stiffness = 320.f, float damping = 20.f)
    {
        dt = std::min(std::max(dt, 0.f), 0.1f);
        while (dt > 0.f)
        {
            const float h = std::min(dt, 0.004f);
            velocity += (stiffness * (target - value) - damping * velocity) * h;
            value += velocity * h;
            dt -= h;
        }
    }
    void snap(float target) { value = target; velocity = 0.f; }
    bool settled(float target) const { return std::abs(value - target) < 0.002f && std::abs(velocity) < 0.01f; }
};

// The feels Halo uses, so every piece moves alike. All are critically damped:
// quick and clean, they settle without overshooting or wobbling.
struct Feel { float stiffness, damping; };
inline constexpr Feel snappy{900.f, 60.f};   // hover, press, chips: about 0.12 s
inline constexpr Feel gentle{400.f, 40.f};   // panels and windows opening: about 0.25 s
inline constexpr Feel bouncy{600.f, 49.f};   // badges and highlights: crisp, no bounce

inline float clamp01(float t) { return std::min(std::max(t, 0.f), 1.f); }
inline float easeOut(float t) { t = clamp01(t); return 1.f - (1.f - t) * (1.f - t) * (1.f - t); }
inline float easeInOut(float t) { t = clamp01(t); return t < .5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) / 2.f; }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }

// Showing and hiding: one spring drives fade, a small lift and a slight scale,
// so things arrive and leave the same way everywhere.
struct Presence
{
    Spring spring;
    bool shown = false;
    void show(bool on) { shown = on; }
    // `instant` (Reduce motion) jumps straight to the end state.
    void step(float dt, bool instant, Feel feel = gentle)
    {
        const float target = shown ? 1.f : 0.f;
        if (instant) spring.snap(target);
        else spring.step(target, dt, feel.stiffness, feel.damping);
    }
    float amount() const { return clamp01(spring.value); }
    float alpha() const { return amount(); }
    float lift(float pixels = 8.f) const { return (1.f - amount()) * pixels; }
    float scale(float from = .96f) const { return mix(from, 1.f, std::min(spring.value, 1.04f)); }
    bool visible() const { return spring.value > 0.004f || shown; }
    bool resting() const { return spring.settled(shown ? 1.f : 0.f); }
};
}
