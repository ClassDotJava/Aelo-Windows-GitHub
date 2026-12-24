/** Small avatar pictures for redesign lists. LGPL-2.1-only. */
#pragma once

#include "llrect.h"
#include "lluuid.h"
#include "v4color.h"
#include <string>

// People, Conversations and chat rows show who someone is the way their
// profile does: their profile picture in a circle, their equipped avatar
// border around it, and their badge after their name.
namespace AeloAvatarPortrait
{
// The picture inside circle, with the border art when one is equipped. A
// coloured initial shows while the picture loads or when there is none.
void draw(const LLUUID& avatar, const std::string& name, const LLRect& circle, F32 alpha = 1.f);
// The ink for a letter on one of those coloured circles: light on a dark one,
// a deep shade of its own colour on a light one.
LLColor4 letterInk(const LLColor4& tile);
// Draws a name (bold, small) in the avatar's name effect colour with their
// badge after it. Returns the width used.
S32 name(const LLUUID& avatar, const std::string& text, S32 x, S32 centerY, S32 maxWidth, const LLColor4& color,
    F32 alpha = 1.f);
}
