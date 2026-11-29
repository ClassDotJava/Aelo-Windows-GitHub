// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llrect.h"
#include <string>

// The loading scene: you fly toward a bright horizon through drifting stars
// while the viewer logs in or teleports. Drawn by the progress view in place of
// its start picture; the stock text, bar and message are read from here and the
// Cancel button and intro page keep working. AeloLoadingScreen turns it off.
namespace AeloLoading
{
// Draws the scene over rect at the view's fade. False when it is off (the
// caller then draws the classic picture and card).
bool draw(const LLRect& rect, F32 alpha);
bool enabled();
// Mirrors of what the progress view is told.
void setText(const std::string& text);
void setPercent(F32 percent);
void setMessage(const std::string& message);
}
