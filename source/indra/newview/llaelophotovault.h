/** Local photos for the current account. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llimage.h"
#include "llpointer.h"
#include "llrect.h"
#include <string>

class LLPanel;
class LLView;
namespace AeloRPDraw { struct Colors; }

namespace AeloPhotoVault
{
// Main thread, after the shutter has produced a finished still. The caller must
// not reuse this buffer for a later frame. A Studio PNG may already exist.
bool enabled();
void capture(LLPointer<LLImageRaw> image, const std::string& savedPNG = {});

LLPanel* createPanel(const LLRect& area);
bool handleStudioEscape(LLView* focus);
AeloRPDraw::Colors colors();
}
