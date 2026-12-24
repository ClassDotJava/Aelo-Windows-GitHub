// SPDX-License-Identifier: LGPL-2.1-only
// Session-only values passed from the Murmur HUD to the main world pass.
// An empty shot has zero weight. No saved camera, graphics or weather
// controls are rewritten, so Original always shows the user's live scene.
#pragma once

#include "stdtypes.h"

namespace AeloMurmur
{
struct Shot
{
    F32 weight = 0.f;
    F32 lens = 38.f, crop = 1.f, pan = 0.f, roll = 0.f;
    F32 exposure = 0.f, silver = 0.f, moon = 0.f;
    F32 rain = 0.f, mist = 0.f;
    F32 weather(F32 original, F32 value) const { return original + (value - original) * weight; }
};

inline Shot shot;
bool framingAvailable();
}
