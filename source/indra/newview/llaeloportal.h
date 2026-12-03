/** Aelo Portals: cinematic teleports. SPDX-License-Identifier: LGPL-2.1-only
 *
 * When you teleport, the world draws into a glowing portal; while you travel
 * the portal turns with the destination's name under it; when you arrive it
 * opens outward onto the new place, with the place's name and a soft sound.
 * Premium themes have their own portal: Deep Current a ring of water and
 * refracted light, Gothic Eclipse a moonlit tear in mist, Kitty Hotline a pink
 * heart with sparkles, Mecha Pulse mechanical shutters and a scanning light.
 * Every other theme gets a ring in its own colour.
 *
 * Settings: AeloPortals (on/off), AeloPortalQuick (a shorter transition) and
 * AeloPortalSound. Reduce motion (AurexaReducedMotion) turns the motion into
 * a short fade. Logging in keeps the normal loading screen. */
#pragma once
#include "llrect.h"
#include <string>

namespace AeloPortal
{
// From the progress view, in place of its start picture, while it shows for a
// teleport. True when the portal drew; the caller then skips its own picture.
bool drawTravel(const LLRect& rect, F32 alpha, F32 percent, const std::string& text);
// After the whole interface: the portal opening onto where you arrived.
void drawArrival();
// True while a portal transition is on screen.
bool active();
}
