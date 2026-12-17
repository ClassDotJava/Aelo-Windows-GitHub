/** Frequency transport and music envelope. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "stdtypes.h"
#include <array>

namespace AeloFrequencyBeat
{
// Read and updated only on the viewer thread. One bar represents 10 ms.
inline std::array<F32, 184> bins{};
inline F32 pulse = 0.f;
inline F32 level = 0.f;
inline F32 bpm = 0.f; // zero until a tempo is known
inline F32 phase = -1.f; // how far into the beat, known for the local loop only
inline bool active = false;

bool play();    // start the local Velvet Rain loop on an explicit user gesture
bool playing(); // local loop transport only
void update();  // meter that loop, otherwise the current parcel music
void stop();    // leave parcel playback untouched
}
