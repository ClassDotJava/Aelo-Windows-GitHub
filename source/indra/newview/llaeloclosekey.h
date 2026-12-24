/** A window that paints its own header keeps one close key. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llrect.h"

class LLButton;
class LLFloater;

namespace AeloCloseKey
{
// Puts the window's close button in `box` as a click target that paints
// nothing, and returns it so the window can paint its own mark there. The
// minimize button would sit under it, so such a window goes without one.
LLButton* place(LLFloater* window, const LLRect& box);
// The plain mark, for a window that has none of its own. Call it last.
void paint(LLFloater* window);
// For a window whose close mark is entirely its own.
void hide(LLFloater* window);
}
