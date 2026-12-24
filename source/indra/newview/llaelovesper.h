// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "lluuid.h"

class LLSD;

// Presentation only. The IM model remains the sole owner of unread messages.
namespace AeloVesper
{
void start();
void stop();
bool quiet();
void hush(bool enabled);
bool starred(const LLUUID& session);
void toggle(const LLUUID& session);
bool holding(const LLUUID& session);
bool hold(const LLSD& event);

// Preview a local colour grade without writing over the viewer's saved look.
struct Grade
{
    F32 strength=0.f, contrast=1.f, saturation=1.f, warmth=0.f;
    F32 finish=0.f; // Seam's display-space print: 0 plain, 1 Silver, 2 Selvedge.
};
struct Split
{
    Grade previous;
    F32 threshold=0.f, light=0.f;
    bool active() const {return threshold>0.f;}
};
void preview(const Grade& value);
void previewSplit(const Grade& previous, const Grade& next, F32 threshold, F32 progress);
Grade grade();
Split split();
}
