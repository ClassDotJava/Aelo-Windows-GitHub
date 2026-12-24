// SPDX-License-Identifier: LGPL-2.1-only
// What Paradox's scene (newview/llaeloparadox.cpp) lends to the windows in front
// of it: the openings they lie in and the living tools. Plain numbers, so the
// interface library needs nothing of the viewer.
#pragma once
#include "llaelouiblend.h"
#include "llgl.h"
#include "llframetimer.h"
#include <cmath>

namespace AeloParadoxShare
{
struct Cell { F32 left = 0.f, bottom = 0.f, right = 0.f, top = 0.f; };
constexpr S32 Living = 22;
inline U32 living = 0;
inline Cell cells[Living];
inline bool alive[Living] = {};     // drawn at least once
inline F64 asked[Living] = {};      // when a window last showed this one
inline F32 heat[Living] = {}, kick[Living] = {}; // reached for, pressed: said by whoever shows it
// An opening with straight sides, torn into the picture. In units of the
// interface from the bottom left, as windows count.
struct Slit
{
    F32 left = 0.f, bottom = 0.f, width = 0.f, height = 0.f;
    F32 open = 1.f, torn = 26.f, kick = 0.f, seed = 0.f;
    F32 lagX = 0.f, lagY = 0.f;     // how far it has been dragged from where it was
    F32 shiftX = 0.f, shiftY = 0.f; // how far this half has slid
    F32 nx = 0.f, ny = 0.f, d = 0.f, side = 0.f; // where it was cut in two, and which half this is
    F32 alpha = 1.f, world = .09f;
    F32 strands = 0.f;              // torn film at three of its corners: how long it has grown
};
inline bool (*slit)(const Slit&) = nullptr;
// The hand of the clock goes through a window that is closing: the line it cuts along.
struct Chord { bool on = false; F32 nx = 0.f, ny = 0.f, d = 0.f; };
inline Chord chord;
// A soft step, and how far the shader has an opening for how open it is.
inline F32 step(F32 v, F32 a, F32 b) { v = llclamp((v - a) / (b - a), 0.f, 1.f); return v * v * (3.f - 2.f * v); }
inline F32 across(F32 open) { return .03f + .97f * step(open, .20f, 1.f); }
// Every window tears a little differently, and always the same way.
inline F32 numberOf(S32 width, S32 height)
{
    const F32 v = std::sin(F32(width) * 12.9898f + F32(height) * 78.233f) * 43758.547f;
    return 7.f * (v - std::floor(v));
}
inline F32 along(F32 open) { return step(open, 0.f, .52f); }
// The next window is painted without its opening: only what lies on it, for a picture.
inline bool bare = false;
inline F32 time = 0.f;
inline bool calm = false, stopped = false;
inline F64 drawn = -1.;
inline bool on() { return slit && LLFrameTimer::getElapsedSeconds() - drawn < .5; }
}
