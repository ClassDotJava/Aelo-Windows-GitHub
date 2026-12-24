/** Artwork clearance shared by the two native Inventory workspaces.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloeditoriallayout.h"
#include "llaelopixelblushart.h"
#include "llaelopremiumatelier.h"
#include "llaelopremiumreference.h"
#include "llaurexaglass.h"
#include "lldraghandle.h"
#include "llrect.h"
#include "llrender2dutils.h"

namespace AeloInventoryFrame
{
inline bool exposureSheet()
{
    return AeloReference::enabled() && std::string_view(AeloReference::active->id) == "ink_mischief";
}

// Registration strokes stay inside the hit area even in compact lists.
inline void pencilBox(const LLRect& box, F32 alpha)
{
    if (box.getWidth() < 24 || box.getHeight() < 12) return;
    const LLColor4 pencil(.105f, .263f, .734f, alpha);
    const S32 l = box.mLeft + 2, r = box.mRight - 2, t = box.mTop - 3, b = box.mBottom + 3;
    gl_line_2d(l + 1, t, r, t - 1, pencil);
    gl_line_2d(l, b, r - 1, b + 1, pencil);
    gl_line_2d(l + 4, t + 2, l + 1, b - 2, pencil);
    gl_line_2d(r - 1, t + 2, r - 4, b - 2, pencil);
    gl_line_2d(l + 3, b + 1, l + box.getWidth() / 3, b + 1, pencil % (.48f * alpha));
}

inline bool active()
{
    return AeloAtelier::active || AeloReference::enabled() || AeloCrafted::enabled() || AeloEditorial::active || AeloPixelBlush::active;
}

// Keep the toolbar below the Mac traffic lights without adding artwork insets.
inline bool nativeTitle()
{
    return active() || (AeloStandard::mac() && AurexaGlass::standard());
}

inline LLRect body(const LLRect& window, S32 titleHeight)
{
    if (!active())
        return nativeTitle() ? LLRect(window.mLeft, window.mTop - titleHeight, window.mRight, window.mBottom) : window;
    return LLRect(window.mLeft + 16, window.mTop - titleHeight, window.mRight - 16, window.mBottom + 20);
}

// For windows that show the normal title: always below it, with every theme.
inline LLRect content(const LLRect& window, S32 titleHeight)
{
    if (active()) return body(window, titleHeight);
    return LLRect(window.mLeft, window.mTop - titleHeight, window.mRight, window.mBottom);
}

inline void syncTitle(LLDragHandle* handle, const std::string& title, bool minimized)
{
    // The plain Inventory draws its own title in the toolbar. The floater keeps
    // its XUI title for Spaces and accessibility. Only its drag caption changes.
    if (!handle) return;
    const bool useNative = nativeTitle() || minimized;
    const bool hasCaption = !handle->getTitle().empty();
    if (useNative != hasCaption) handle->setTitle(useNative ? title : std::string());
}
}
