/** Aelo dock motion policy. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_DOCK_H
#define LL_AUREXA_DOCK_H
#include <algorithm>
#include <cmath>
namespace AurexaDock
{
struct Geometry
{
    int size, gap, padding, labeled_width;
};
inline Geometry geometry(int requested, bool magnify, float peak)
{
    const int size = std::clamp(requested, 32, 72);
    const int extra = magnify ? int(std::ceil(size * (std::clamp(peak, 1.f, 1.3f) - 1.f))) : 0;
    return {size, std::max(6, extra + 4), std::max(10, extra / 2 + 4),
        std::max(132, int(std::lround(156.f * size / 48.f)))};
}
// Exponential easing is independent of frame rate. Snap the tail so hidden
// controls eventually stop drawing and accepting input altogether.
inline float approach(float value, float target, float dt, float duration)
{
    const float result = value + (target - value) *
        (1.f - std::exp(-std::max(0.f, dt) * 5.f / std::max(.01f, duration)));
    return std::abs(result - target) < .002f ? target : result;
}
inline float magnification(float distance, float radius, float peak)
{
    const float t = std::clamp(1.f - std::abs(distance) / std::max(1.f, radius), 0.f, 1.f);
    return 1.f + (std::clamp(peak, 1.f, 1.3f) - 1.f) * t * t * (3.f - 2.f * t);
}
struct Visibility
{
    float amount = 1.f;
    double last_active = -1.;
    void update(double now, float dt, bool active, bool auto_hide, bool reduced, float delay, bool freeze = false)
    {
        if (last_active < 0. || active || !auto_hide) last_active = now;
        if (freeze) return; // keep a captured click at the same screen position
        const bool show = !auto_hide || active || now - last_active < std::clamp(delay, .2f, 3.f);
        amount = reduced ? (show ? 1.f : 0.f) : approach(amount, show ? 1.f : 0.f, dt, .22f);
    }
};
}
#endif
