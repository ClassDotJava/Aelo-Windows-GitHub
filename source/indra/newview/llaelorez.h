/** Puts something from your inventory down at a chosen spot. LGPL-2.1-only. */
#pragma once
#include "v3math.h"
#include <string>

class LLViewerInventoryItem;

namespace AeloRez
{
// Why nothing can be put down here right now, or nothing when you may.
std::string refusal();
// The height of the floor you see under this spot. Region coordinates, like the spot.
F32 floorUnder(const LLVector3& spot);
// The thing stands on this spot. The region answers by sending the new object.
bool rez(const LLViewerInventoryItem& item, const LLVector3& spot);
}
