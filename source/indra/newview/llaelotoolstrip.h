/** The tools on a Signature HUD's own strip, for the tool editor.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llsd.h"

#include <string>

namespace AeloToolStrip
{
// A Signature HUD is up: tools go on its strip, not on a dock.
bool active();
// What is on it, in order.
LLSD tools();
// Changes whenever the strip does.
unsigned revision();
bool place(const std::string& name, int rank = -1);
bool remove(const std::string& name);
// The tool being dragged out of the editor, so the HUD can show it in the hand.
void carry(const std::string& name);
}
