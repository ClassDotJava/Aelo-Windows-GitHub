/** Halo: nearby chat on screen. SPDX-License-Identifier: LGPL-2.1-only
 *
 * The last few nearby lines float in the bottom-left corner on soft glass,
 * fading in as they arrive and out after a while, with a "Say something
 * nearby" box under them that opens the chat bar. Hidden in mouselook and in
 * Calm mode, and switched off with AeloHaloNearbyRibbon. */
#pragma once
#include "llrect.h"
#include <string>

class LLChat;

namespace AeloNearbyRibbon
{
// From nearby chat, after its own filtering (muted people never arrive here).
void receive(const LLChat& chat);
// Called by the HUD every frame; `left`/`bottom` is the free corner above the dock.
void draw(S32 left, S32 bottom, S32 maxWidth);
// True when the click landed on the ribbon's lines (they open nearby chat).
bool handleMouseDown(S32 x, S32 y);
// Where the say box is this frame (empty when hidden): the HUD puts its own
// text box there, so you can type nearby chat right in the corner.
LLRect sayRect();
void setCalm(bool calm);
// The HUD draws its own text box as the say box (no second pill behind it).
void setInputShown(bool shown);
}
