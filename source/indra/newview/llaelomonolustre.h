/** MONO · live material for the control ring. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llrect.h"

namespace AeloMono
{
// Main thread. Supply the HUD's motion clock and continuous shape between
// Camera (0), Light (1), Sound (2) and Settings (3). The studio lights stand
// turned by so many radians, to the right of whoever looks at the metal.
void drawLustre(const LLRect& square, F64 seconds, F32 value01, F32 mode, F32 turn = 0.f);
void releaseLustre();

// One short note for each thing that happens, made on the spot so volume,
// pitch and release follow the Sound page.
enum Cue : S32 { Tap, Adjust, Shutter, Send, Preview, Hover, Open, Close, Arrive, On, Off, Cues };
void cue(S32 index);
}
