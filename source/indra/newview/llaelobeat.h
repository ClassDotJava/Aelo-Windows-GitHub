// SPDX-License-Identifier: LGPL-2.1-only
#ifndef LL_AELOBEAT_H
#define LL_AELOBEAT_H
#include "stdtypes.h"
// The crew on Graffiti's wall is a drum machine: two bars at 92 beats a minute,
// eight parts that start together. The HUD says who plays, and moves everyone
// on their own hits by the same clock the loops run on.
namespace AeloBeat
{
enum Part : S32 {Kick,Snare,Vox,Hats,Scratch,Bass,Keys,Perc,Parts};
constexpr S32 Steps=32;                 // sixteenths in the loop
constexpr F32 Step=60.f/92.f/4.f;       // seconds in one of them
// Counts in for that many seconds. Runs silently when the theme's sounds are off.
void start(F32 after);
void stop();
bool on();
// Every frame: one bit for each part that sounds.
void mix(U32 parts);
// Sixteenths since the start. Below 0 while it counts in.
F32 position();
}
#endif
