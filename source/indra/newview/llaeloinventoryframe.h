/** Artwork clearance shared by the two native Inventory workspaces.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloeditoriallayout.h"
#include "llaelopixelblushart.h"
#include "llaelopremiumreference.h"
#include "lldraghandle.h"
#include "llrect.h"

namespace AeloInventoryFrame
{
inline bool active()
{
    return AeloReference::enabled() || AeloCrafted::enabled() || AeloEditorial::active || AeloPixelBlush::active;
}

inline LLRect body(const LLRect& window, S32 titleHeight)
{
    if (!active()) return window;
    return LLRect(window.mLeft + 16, window.mTop - titleHeight, window.mRight - 16, window.mBottom + 20);
}

inline void syncTitle(LLDragHandle* handle, const std::string& title, bool minimized)
{
    // The plain Inventory draws its own title in the toolbar. The floater keeps
    // its XUI title for Spaces and accessibility. Only its drag caption changes.
    if (!handle) return;
    const bool useNative = active() || minimized;
    const bool hasCaption = !handle->getTitle().empty();
    if (useNative != hasCaption) handle->setTitle(useNative ? title : std::string());
}
}
