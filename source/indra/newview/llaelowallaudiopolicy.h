// Wall audio: how much of a sound gets through what stands between it and
// you. Pure rules, so they are tested without the viewer.
// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include <algorithm>
#include <cmath>

namespace AeloWallAudio
{
constexpr float kLevelDb = 28.f;   // what a sealed room takes off a sound, at full strength
constexpr float kTrebleDb = 40.f;  // and what it takes off the treble on top of that
constexpr float kVoiceDb = 24.f;   // voices can only be made quieter, not duller
constexpr int kMostWalls = 3;      // past three walls there is nothing left to take
constexpr float kReach = 96.f;     // metres; further off than this nothing is checked
constexpr float kApart = .75f;     // metres between two hits that makes them two walls
constexpr float kBend = .28f;      // what a sound loses going round a corner
constexpr float kGap = .10f;       // what it loses slipping past the edge of something

inline bool sane(float value) { return std::isfinite(value); }

// 0 with nothing in the way, a half through one wall, and less of what is
// left through each wall after it.
inline float blocked(int walls)
{
    return 1.f - std::pow(.5f, float(std::clamp(walls, 0, kMostWalls)));
}

// How far beside the source the side lines aim, and how far out a way round goes.
inline float spread(float distance) { return std::clamp(distance * .10f, .35f, 1.2f); }
inline float swing(float distance) { return std::clamp(distance * .35f, 1.f, 4.f); }

// The straight line, and lines that pass just beside the source. One line
// through a crack does not open a wall: the two best side lines are averaged.
inline float around(float straight, const float* sides, int count)
{
    if (count < 2) return straight;
    float first = 1.f, second = 1.f;
    for (int i = 0; i < count; ++i)
    {
        const float side = std::clamp(sides[i], 0.f, 1.f);
        if (side < first) { second = first; first = side; }
        else if (side < second) second = side;
    }
    return std::min(straight, std::max(kGap, (first + second) * .5f));
}

// A way round, by a doorway off to one side: quieter for the bend, and
// never better than the walls still on it.
inline float detour(float best, int walls)
{
    return std::min(best, std::min(1.f, blocked(walls) + kBend));
}

// The sound engine goes by how far the camera is from a sound: half as loud
// each time that doubles, from a metre out. Behind a wall a sound is no louder
// than from where you stand, so what a closer camera adds is taken off again.
inline float closer(float amount, float fromYou, float fromCamera)
{
    const float times = std::max(1.f, fromYou) / std::max(1.f, fromCamera);
    if (amount <= 0.f || !sane(times) || times <= 1.f) return amount;
    const float added = 20.f * std::log10(times) / kLevelDb;
    return std::min(1.f, amount + added * std::min(1.f, amount / blocked(1)));
}

// What the sound engine does with it. amount: 0 open to 1 sealed, already
// scaled by how strong you set the effect.
inline float gain(float amount, float db)
{
    return sane(amount) ? std::pow(10.f, -db * std::clamp(amount, 0.f, 1.f) / 20.f) : 1.f;
}
inline float level(float amount) { return gain(amount, kLevelDb); }
inline float treble(float amount) { return std::max(.01f, gain(amount, kTrebleDb)); }
inline float voice(float amount) { return gain(amount, kVoiceDb); }

// A sound that starts behind a wall starts muffled; after that it changes
// over a fifth of a second, so walking through a door is not a click.
inline float eased(float value, float target, float seconds, bool first)
{
    if (first || !sane(value)) return std::clamp(target, 0.f, 1.f);
    const float step = 1.f - std::exp(-std::clamp(seconds, 0.f, .1f) / .2f);
    return std::clamp(value + (target - value) * step, 0.f, 1.f);
}

// How long until a sound is checked again: often up close, where a step
// changes what is in the way, less often far off.
inline double again(float distance) { return distance < 12.f ? .25 : distance < 40.f ? .4 : .7; }
}
