/** Aelo Smart Camera rules. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Where the camera sits and looks, worked out from the viewer's own third
 * person view. Kept free of the viewer so every sum can be checked alone. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloSmartCameraPolicy
{
struct Vec { double x = 0, y = 0, z = 0; };
inline Vec operator+(const Vec& a, const Vec& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(const Vec& a, const Vec& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator*(const Vec& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double length(const Vec& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

// What you are doing. Each has its own view, and the camera glides between them.
enum View { Walking = 0, Running = 1, Flying = 2, Sitting = 3, Driving = 4, kViews = 5 };
constexpr const char* kKeys[kViews] = {"Walk", "Run", "Fly", "Sit", "Drive"};
constexpr const char* kNames[kViews] = {"Walking", "Running", "Flying", "Sitting", "Driving"};
inline int viewIndex(int view) { return std::clamp(view, 0, int(kViews) - 1); }
inline View viewOf(bool sitting, bool driving, bool flying, bool running)
{
    if (sitting) return driving ? Driving : Sitting;
    return flying ? Flying : running ? Running : Walking;
}

// One view. Shoulder: 0 centred, 1 left, 2 right.
//  side      how far over that shoulder, in metres
//  distance  how far behind you, as a share of your own zoom
//  height    how much higher the camera sits, in metres
//  look      how much higher the point it looks at is, in metres
struct Framing { int shoulder; double side, distance, height, look; };
constexpr const char* kValues[5] = {"Shoulder", "Side", "Distance", "Height", "Look"};
constexpr double kSideMost = 1.5, kDistanceLeast = .4, kDistanceMost = 3., kHeightLeast = -1., kHeightMost = 2.,
    kLookLeast = -1., kLookMost = 1.5;
inline double sane(double value, double lo, double hi, double fallback)
{
    return std::isfinite(value) ? std::clamp(value, lo, hi) : fallback;
}
inline Framing bounded(const Framing& f)
{
    return {f.shoulder == 1 || f.shoulder == 2 ? f.shoulder : 0, sane(f.side, 0., kSideMost, .45),
        sane(f.distance, kDistanceLeast, kDistanceMost, 1.), sane(f.height, kHeightLeast, kHeightMost, 0.),
        sane(f.look, kLookLeast, kLookMost, 0.)};
}

// Ready-made starting points. Balanced is what a new install has.
struct Style { const char* key; const char* name; Framing views[kViews]; };
constexpr Style kStyles[] = {
    {"balanced", "Balanced", {{2, .45, 1., .1, -.15}, {2, .45, 1.15, .15, -.15}, {2, .35, 1.3, .3, -.3}, {0, .35, .85, 0., -.2}, {0, 0., 1.6, .6, 0.}}},
    {"shoulder", "Shoulder", {{2, .6, .7, .05, -.1}, {2, .6, .85, .1, -.1}, {2, .5, 1., .2, -.2}, {2, .5, .7, 0., -.15}, {0, 0., 1.3, .4, 0.}}},
    {"close", "Close", {{0, 0., .55, -.05, -.25}, {0, 0., .7, 0., -.25}, {0, 0., .8, .1, -.3}, {0, 0., .55, -.05, -.25}, {0, 0., 1.1, .3, -.1}}},
    {"wide", "Wide", {{0, 0., 1.8, .3, -.1}, {0, 0., 2., .35, -.1}, {0, 0., 2.3, .6, -.4}, {0, 0., 1.6, .25, -.15}, {0, 0., 2.4, 1., -.2}}},
    {"high", "High", {{0, 0., 1.5, 1.6, -.6}, {0, 0., 1.7, 1.7, -.6}, {0, 0., 2., 1.9, -.7}, {0, 0., 1.4, 1.4, -.5}, {0, 0., 2.2, 2., -.6}}}};
constexpr int kStyleCount = int(sizeof(kStyles) / sizeof(kStyles[0]));
inline int styleIndex(int style) { return std::clamp(style, 0, kStyleCount - 1); }

// Which way the shoulder goes: +1 your left, -1 your right, 0 centred.
// Mirror is your own swap (Ctrl+Alt+V); swapped is the camera stepping aside for a wall.
inline double sideSign(int shoulder, bool mirror, bool swapped)
{
    const double sign = shoulder == 1 ? 1. : shoulder == 2 ? -1. : 0.;
    return mirror != swapped ? -sign : sign;
}

// Left as the camera sees it. Over the shoulder is measured across the picture,
// not across your avatar, so it stays over the shoulder when the view circles
// round you. False while the camera looks straight down: keep the last one.
inline bool leftOf(const Vec& camera, const Vec& focus, Vec& left)
{
    const double x = focus.x - camera.x, y = focus.y - camera.y, flat = std::sqrt(x * x + y * y);
    if (!std::isfinite(flat) || flat < .02) return false;
    left = {-y / flat, x / flat, 0.};
    return true;
}

// The faster you go the further back the camera sits, for a wider look at the
// way ahead. Nothing at a walk, all of it by twenty metres a second.
constexpr double kWalkPace = 3.5, kFullPace = 20.;
inline double speedShare(double speed)
{
    if (!std::isfinite(speed)) return 0.;
    const double t = std::clamp((speed - kWalkPace) / (kFullPace - kWalkPace), 0., 1.);
    return t * t * (3. - 2. * t);
}
inline double pulled(double distance, double pull, double speed)
{
    return distance * (1. + sane(pull, 0., 1., 0.) * speedShare(speed));
}

// The point the camera looks at leads the way you are going: down when you
// fall, up when you rise. Never more than two and a half metres.
constexpr double kLeadMost = 2.5;
inline Vec lead(const Vec& velocity, double seconds)
{
    const Vec ahead = velocity * sane(seconds, 0., .5, 0.);
    const double reach = length(ahead);
    if (!std::isfinite(reach)) return {};
    return reach > kLeadMost ? ahead * (kLeadMost / reach) : ahead;
}

// The whole placement. 'camera' and 'focus' are the viewer's own third person
// view; 'avatar' is where you stand. Distance is measured from you, so close in
// stays behind you instead of sliding past your head.
struct Placed { Vec camera, focus; };
inline Placed place(const Vec& avatar, const Vec& camera, const Vec& focus, const Vec& left,
    double side, double distance, double height, double look, const Vec& ahead)
{
    const Vec across = left * side;
    Placed out;
    out.camera = avatar + (camera - avatar) * distance + across + Vec{0., 0., height};
    out.focus = focus + across + Vec{0., 0., look} + ahead;
    return out;
}

// Walls. The camera is on an arm from your head (stepped over to the shoulder).
// When something is in the way the arm shortens, so you never end up behind a
// wall looking at its back.
constexpr double kArmLeast = .35;   // never closer to the head than this, in metres
inline double clearOf(double reach, double gap, double arm)
{
    return arm < .05 ? 1. : std::clamp((reach - gap) / arm, 0., 1.);
}
inline double closest(double arm) { return arm > .01 ? std::min(1., kArmLeast / arm) : 1.; }
inline Vec pulledIn(const Vec& pivot, const Vec& camera, double clear)
{
    return pivot + (camera - pivot) * std::clamp(clear, 0., 1.);
}

// A wall on your shoulder side: the camera steps over to the other shoulder
// rather than squeezing in, and steps back once the first side has stayed clear.
struct Swap
{
    bool swapped = false;
    double clearFor = 0;
    void clear() { *this = Swap(); }
    // wanted and other: how much of each side is clear, 0 to 1.
    bool step(bool on, double wanted, double other, double dt)
    {
        if (!on) { clear(); return false; }
        if (!std::isfinite(dt) || dt < 0) dt = 0;
        if (!swapped)
        {
            if (wanted < .55 && other > .9) { swapped = true; clearFor = 0; }
            return swapped;
        }
        clearFor = wanted > .95 ? clearFor + dt : 0;
        if (clearFor >= 1.5 || (other < .55 && wanted > other)) clear();
        return swapped;
    }
};
}
