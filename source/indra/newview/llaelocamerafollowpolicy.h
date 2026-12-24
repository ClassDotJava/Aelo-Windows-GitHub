/** Aelo camera follow rules. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Photo mode's camera can stay with one part of a person, or with an object.
 * These are the sums, kept free of the viewer so they can be checked alone. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloCameraFollowPolicy
{
struct Vec { double x = 0, y = 0, z = 0; };
inline Vec operator+(const Vec& a, const Vec& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(const Vec& a, const Vec& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

// The parts of a person the camera can stay with.
struct Bone { const char* joint; const char* name; const char* said; };
constexpr Bone kBones[] = {
    {"mHead", "Head", "head"},
    {"mChest", "Chest", "chest"},
    {"mPelvis", "Hips", "hips"},
    {"mWristLeft", "Left hand", "left hand"},
    {"mWristRight", "Right hand", "right hand"},
    {"mAnkleLeft", "Left foot", "left foot"},
    {"mAnkleRight", "Right foot", "right foot"}};
constexpr int kBoneCount = int(sizeof(kBones) / sizeof(kBones[0]));
inline int boneIndex(int bone) { return std::clamp(bone, 0, kBoneCount - 1); }

// Ride: the camera is carried along and keeps its distance and angle.
// Aim: the camera stays where it was put and turns to keep its subject in the picture.
enum How { Ride = 0, Aim = 1 };
enum Kind { Nothing = 0, Me = 1, Someone = 2, Object = 3 };

constexpr double kPi = 3.14159265358979323846;
inline double wrapped(double angle) { return std::remainder(angle, 2 * kPi); }

// Which way something faces across the ground. False while it points up or down.
inline bool heading(const Vec& forward, double& yaw)
{
    const double flat = forward.x * forward.x + forward.y * forward.y;
    if (!std::isfinite(flat) || flat < .04) return false;
    yaw = std::atan2(forward.y, forward.x);
    return true;
}

// Round the upright, anticlockwise seen from above.
inline Vec swung(const Vec& v, double yaw)
{
    const double c = std::cos(yaw), s = std::sin(yaw);
    return {v.x * c - v.y * s, v.x * s + v.y * c, v.z};
}

// The camera's offset from the point it looks at, after that point has gone
// from 'before' to 'after'. 'before' already holds this frame's panning and
// circling, so whatever the camera was asked to do is kept. 'moved' is how far
// the subject itself went: riding, the camera goes with it; aiming, it stays.
inline Vec carried(const Vec& offset, const Vec& before, const Vec& after, const Vec& moved, int how)
{
    const Vec camera = how == Ride ? before + offset + moved : before + offset;
    return camera - after;
}

// A dance shakes a bone. The camera takes each turn in gently instead of
// shaking with it, and a turn too sudden to be real is left out.
struct Swing
{
    bool have = false;
    double last = 0, owed = 0;
    void clear() { *this = Swing(); }
    // How far to swing the camera this frame.
    double step(bool valid, double yaw, double dt, double halfLife)
    {
        if (valid)
        {
            if (have)
            {
                const double turn = wrapped(yaw - last);
                if (std::abs(turn) < kPi * .75) owed = std::clamp(owed + turn, -4 * kPi, 4 * kPi);
            }
            last = yaw;
            have = true;
        }
        else have = false;
        if (!std::isfinite(dt) || dt <= 0) return 0;
        const double amount = halfLife <= .0001 ? 1. : -std::expm1(-.69314718056 * std::min(dt, .5) / halfLife);
        const double now = owed * amount;
        owed -= now;
        return now;
    }
};

// The sliders, each from 0 to 1.
// How tightly: the settle time of the camera's spring, loose to rigid.
inline double responseOf(double slider) { return 1. - std::clamp(slider, 0., 1.) * .98; }
inline double tightOf(double response) { return std::clamp((1. - response) / .98, 0., 1.); }
inline double swingHalfLife(double response) { return std::clamp(response, 0., 2.) * .5; }
// Raise or lower: a metre and a half either way, and the middle is exactly level.
inline double heightOf(double slider)
{
    const double metres = (std::clamp(slider, 0., 1.) - .5) * 3.;
    return std::abs(metres) < .04 ? 0. : metres;
}
inline double heightSlider(double metres) { return std::clamp(metres / 3. + .5, 0., 1.); }
}
