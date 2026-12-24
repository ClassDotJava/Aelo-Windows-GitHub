// SPDX-License-Identifier: LGPL-2.1-only
// What Void's scene (newview/llaelovoid.cpp) lends to the windows in front of it:
// the space behind the screen, the picture they lie on, and the living tools.
// Plain texture names, so the interface library needs nothing of the viewer.
#pragma once
#include "llgl.h"
#include "llframetimer.h"

namespace AeloVoidShare
{
struct Cell { F32 left = 0.f, bottom = 0.f, right = 0.f, top = 0.f; };
constexpr S32 Hole = 0, Living = 23;
inline U32 space = 0, picture = 0, living = 0;
inline Cell cells[Living];
inline bool alive[Living] = {};     // drawn at least once
inline F64 asked[Living] = {};      // when a window last showed this one
inline F32 heat[Living] = {}, kick[Living] = {}; // reached for, pressed: said by whoever shows it
// The part of the interface both pictures cover, in its own units from the bottom left.
inline F32 left = 0.f, bottom = 0.f, width = 1.f, height = 1.f;
inline F32 holeX = 0.f, holeY = 0.f, holeSize = 236.f;
inline F32 level = 0.f, time = 0.f;
inline bool calm = false;
// The hole is feeding: a window that leaves now goes down it, any other lets the glass heal.
inline bool pulling = false;
// When it gave everything back: windows that open right after that fly out of it.
inline F64 gave = -9.;
inline F64 drawn = -1.;
inline bool on() { return space && LLFrameTimer::getElapsedSeconds() - drawn < .5; }
}
