// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llrect.h"
#include <string>

// Destination and native progress. The progress view owns Quit, Cancel and
// the intro page, and can still use the stock screen when disabled.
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
