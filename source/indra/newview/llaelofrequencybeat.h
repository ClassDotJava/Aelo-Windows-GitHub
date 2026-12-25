/** Frequency: the deck's own song in eight parts, and how loud any music is. SPDX-License-Identifier: LGPL-2.1-only */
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
inline F32 phase = -1.f; // how far into the beat, known for the deck's own song only
inline bool active = false;

// The song: thirty-two beats that start in the same instant and stay in step.
// Every blade of the deck is one part of it.
enum Part : S32 { Drums, Pad, Choir, Vox, Arp, Bells, Hats, Bass, Parts };
constexpr F32 Beat = 60.f / 118.f, Round = 32.f * Beat;
inline std::array<F32, Parts> parts{}; // how loud each of them is right now, 0 to 1
struct Hand
{
    std::array<F32, Parts> gains{}; // what the deck lets through
    F32 wind = 0.f;    // a hand holds the record back
    F32 crackle = 0.f; // the needle in the groove
    F32 lift = 0.f;    // the strings that come in after a drop
};
inline Hand hand;

bool play();    // put the needle down, on an explicit user gesture or with the theme's arrival
bool playing(); // the deck's own song only
F32 where();    // seconds since the needle came down, by the clock of the sound
void again();   // from the top, all in the same instant
void windUp();  // the sound of the record being held starts
void update();  // meter that song, otherwise the current parcel music
void stop();    // leave parcel playback untouched
}
