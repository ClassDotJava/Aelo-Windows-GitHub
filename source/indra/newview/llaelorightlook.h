/** Hold right click to look around. SPDX-License-Identifier: LGPL-2.1-only
 *
 * With AeloRightClickLook on, a right press in the world waits a moment: drag
 * and the camera turns until you let go; let go without dragging and it was an
 * ordinary right click, so the menu opens where you pressed. Standing still,
 * only the camera turns. On the move, the drag steers you. */
#pragma once
#include "indra_constants.h" // MASK
#include "llcoord.h"

namespace AeloRightLook
{
// A right press that reached the world. `raw` is the window's own point, x and y
// the same point in interface units. True when the press is being held back.
bool press(const LLCoordGL& raw, S32 x, S32 y, MASK mask);
// True while a drag is turning the view (the pointer is hidden and kept centred).
bool looking();
}
