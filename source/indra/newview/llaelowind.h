/** A wind that comes and goes. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <cmath>

// Gusts swell and fade and the direction wanders a little. Angles follow a
// compass: 0 is north (+y), 90 is east (+x), and name where the wind comes
// from. No viewer or graphics dependencies.
namespace AeloWind
{
struct Setting
{
    float from = 25.f;      // degrees
    float strength = .05f;  // 0 to 1
    float gusts = .15f;     // 0 steady to 1
};
struct Now
{
    float x = 0.f, y = 0.f; // metres a second, east and north
    float strength = 0.f;   // after gusts, for the meter
    float speed() const { return std::hypot(x, y); }
    float mph() const { return speed() * 2.237f; }
};

// Smooth noise, about -1 to 1.
inline float noise(float t)
{
    const auto at = [](float n) { const float v = std::sin(n * 127.1f) * 43758.547f; return (v - std::floor(v)) * 2.f - 1.f; };
    const float n = std::floor(t), f = t - n, s = f * f * (3.f - 2.f * f);
    return at(n) + (at(n + 1.f) - at(n)) * s;
}
inline float bounded(float value, float low, float high, float fallback)
{
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

inline Now at(const Setting& set, float seconds)
{
    const float strength = bounded(set.strength, 0.f, 1.f, 0.f), gusts = bounded(set.gusts, 0.f, 1.f, 0.f);
    const float gust = std::clamp(.5f + .62f * noise(seconds * .55f) + .36f * noise(seconds * 1.35f + 40.f), 0.f, 1.4f);
    Now now;
    now.strength = strength * (1.f - gusts * .75f + gusts * 1.35f * gust);
    const float speed = std::pow(now.strength, 1.35f) * 8.5f;
    const float from = bounded(set.from, 0.f, 360.f, 0.f) * .01745329f + noise(seconds * .23f + 90.f) * .3f * gusts;
    now.x = -std::sin(from) * speed;
    now.y = -std::cos(from) * speed;
    return now;
}
}
