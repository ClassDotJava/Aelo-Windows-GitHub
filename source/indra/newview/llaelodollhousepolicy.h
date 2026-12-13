/** Aelo Dollhouse: the numbers behind the camera and walking. SPDX-License-Identifier: LGPL-2.1-only
 * No viewer types here, so the rules can be tested on their own. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloDollhousePolicy
{
struct Vec { double x = 0., y = 0., z = 0.; };
inline constexpr double pi = 3.14159265358979323846;

// The view: which way it looks (yaw), how steeply down (pitch), how far away.
struct Orbit { double yaw = 0., pitch = .84, distance = 14.; };
inline constexpr double lowestPitch = .42, highestPitch = 1.43; // about 24 to 82 degrees
inline constexpr double closest = 4., furthest = 48.;
inline constexpr double lens = .62; // longer than the usual camera: the small-model look

inline double sane(double value, double fallback) { return std::isfinite(value) ? value : fallback; }
inline Orbit bounded(Orbit orbit)
{
    orbit.yaw = std::remainder(sane(orbit.yaw, 0.), 2. * pi);
    orbit.pitch = std::clamp(sane(orbit.pitch, .84), lowestPitch, highestPitch);
    orbit.distance = std::clamp(sane(orbit.distance, 14.), closest, furthest);
    return orbit;
}
// From what the camera looks at to the camera.
inline Vec offset(const Orbit& orbit)
{
    const double flat = std::cos(orbit.pitch) * orbit.distance;
    return {-std::cos(orbit.yaw) * flat, -std::sin(orbit.yaw) * flat, std::sin(orbit.pitch) * orbit.distance};
}
inline Orbit turned(Orbit orbit, double yaw, double pitch)
{
    orbit.yaw += yaw;
    orbit.pitch += pitch;
    return bounded(orbit);
}
// Wheel clicks: positive moves away, like the usual camera.
inline Orbit zoomed(Orbit orbit, double clicks)
{
    orbit.distance *= std::pow(1.12, std::clamp(sane(clicks, 0.), -12., 12.));
    return bounded(orbit);
}
// How far the view slides for a drag (x right, y up), so the floor stays under the pointer.
inline Vec pan(const Orbit& orbit, double dx, double dy, double viewHeight)
{
    const double metres = 2. * orbit.distance * std::tan(lens * .5) / std::max(1., viewHeight);
    const double along = dy * metres / std::sin(orbit.pitch), across = dx * metres;
    return {-std::sin(orbit.yaw) * across - std::cos(orbit.yaw) * along,
        std::cos(orbit.yaw) * across - std::sin(orbit.yaw) * along, 0.};
}
// Eases `from` towards `to`; `half` is the time to cover half the way.
inline double ease(double from, double to, double dt, double half)
{
    if (!std::isfinite(from) || half <= 0.) return to;
    return to + (from - to) * std::exp2(-std::clamp(sane(dt, 0.), 0., .25) / half);
}
inline double easeAngle(double from, double to, double dt, double half)
{
    return to - ease(std::remainder(to - from, 2. * pi), 0., dt, half);
}

// The slice that opens a building up, whatever it is built from. Behind you it
// takes off everything above head height; in front, everything that would hide
// the floor. Points are measured from the floor in the middle of the view:
// x towards the camera, y across, z up. globalF.glsl draws the same shape.
struct Cut { double high = 2.2, low = 1., reach = 48.; bool on = false; };
inline constexpr double stepFrom = .15, stepTo = .5;
inline constexpr double openSky = 60.; // nothing to take off behind you
// roof: 1 with something overhead, 0 outdoors. shown: 0 your usual view, 1 Dollhouse.
inline Cut cutFor(double pitch, double headroom, double roof, double shown)
{
    const double away = 1. - std::clamp(sane(shown, 0.), 0., 1.), sky = 1. - std::clamp(sane(roof, 0.), 0., 1.);
    Cut cut;
    cut.on = away < 1.;
    cut.high = std::clamp(sane(headroom, 2.2), 2.2, 3.) + openSky * sky * sky;
    // The lower you look from, the lower it must be to still see past it. Seats stay whole.
    cut.low = std::min(cut.high, std::clamp(.85 * std::tan(std::clamp(sane(pitch, .84), lowestPitch, highestPitch)) + .1, .85, 5.));
    // It comes down from above while the view glides in.
    cut.high += 30. * away * away;
    cut.low += 30. * away * away;
    return cut;
}
inline double cutHeight(const Cut& cut, double toward)
{
    return cut.high + (cut.low - cut.high) * std::clamp((toward - stepFrom) / (stepTo - stepFrom), 0., 1.);
}
inline bool cutAway(const Cut& cut, const Vec& p)
{
    return cut.on && p.z > cutHeight(cut, p.x) && p.x * p.x + p.y * p.y <= cut.reach * cut.reach;
}
// How far along a line from a to b (0 to 1) the first thing still there can be.
inline double openFrom(const Cut& cut, const Vec& a, const Vec& b)
{
    if (!cutAway(cut, a)) return 0.;
    const Vec d{b.x - a.x, b.y - a.y, b.z - a.z};
    const double length = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (!std::isfinite(length) || length < 1e-6) return 1.;
    const auto gone = [&](double t) { return cutAway(cut, {a.x + d.x * t, a.y + d.y * t, a.z + d.z * t}); };
    const double step = .2 / length;
    double before = 0., t = step;
    for (int i = 0; i < 800; ++i, before = t, t += step)
    {
        if (t >= 1.) { if (gone(1.)) return 1.; t = 1.; }
        if (gone(t)) continue;
        for (int i2 = 0; i2 < 8; ++i2)
        {
            const double middle = (before + t) * .5;
            (gone(middle) ? before : t) = middle;
        }
        return t;
    }
    return 1.;
}

// A press that barely moves is a click; more than this many pixels is a drag.
inline constexpr int dragPixels = 5;
inline bool dragged(int dx, int dy) { return dx * dx + dy * dy > dragPixels * dragPixels; }

// What a click on something in the world should do.
enum class Click { Walk, Object };
struct Surface
{
    bool avatar = false, attachment = false;
    bool own = false;      // this part has its own click action (sit, buy, open...)
    bool touch = false;    // this part or its object reacts to a click
    double up = 0.;        // how level the surface is: 1 is flat floor, 0 is a wall
    double step = 0.;      // height above your feet
    double width = 0., depth = 0.; // of this part
};
inline Click click(const Surface& s)
{
    if (s.avatar || s.attachment || s.own) return Click::Object;
    if (!s.touch) return Click::Walk;
    // One script in a house makes every part of it touchable. Its floor is still a floor.
    const bool floor = s.up > .7 && s.step < .5 && std::min(s.width, s.depth) >= 2.5;
    return floor ? Click::Walk : Click::Object;
}

// Watches a walk: still going, stuck against something, or as close as it gets.
struct Walk
{
    enum class State { Going, Stuck, Near };
    double best = 1e9, stalled = 0.;
    void start(double distance) { best = distance; stalled = 0.; }
    State step(double distance, double dt)
    {
        if (distance < best - .04) { best = distance; stalled = 0.; }
        else stalled += std::clamp(sane(dt, 0.), 0., .25);
        if (stalled < 1.4) return State::Going;
        return distance < 1.3 ? State::Near : State::Stuck; // right beside it is close enough
    }
};

// The dashed line on the floor: where the first dash starts, in metres from you.
inline constexpr double dash = .20, gap = .17;
inline double firstDash(double seconds, bool moving)
{
    return moving ? std::fmod(std::max(0., sane(seconds, 0.)) * .55, dash + gap) - (dash + gap) : 0.;
}
}
