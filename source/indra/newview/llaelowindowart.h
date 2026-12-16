/** Small drawing pieces shared by Aelo's code-drawn windows. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfontgl.h"
#include <string>

namespace AeloWindowArt
{
// A title bigger than the interface's own sizes.
inline void headline(const std::string& text, S32 x, S32 y, const LLColor4& color, F32 size, S32 width)
{
    LLFontGL::scaledWindowFont(LLFontGL::getFontSansSerifBold(), size)->render(utf8str_to_wstring(text), 0, F32(x), F32(y), color,
        LLFontGL::LEFT, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, width, nullptr, true);
}

// Wraps plain words; returns the y below the last line.
inline S32 paragraph(const std::string& text, S32 x, S32 y, S32 width, const LLColor4& color, S32 most = 6)
{
    std::string line;
    const auto flush = [&] { if (!line.empty()) { AeloRPDraw::text(line, x, y, color, false, width); y -= 18; --most; line.clear(); } };
    for (size_t at = 0; at < text.size() && most > 0;)
    {
        const size_t end = llmin(text.find(' ', at), text.size());
        const std::string word = text.substr(at, end - at), next = line.empty() ? word : line + " " + word;
        if (!line.empty() && AeloRPDraw::textWidth(next, false) > width) { flush(); line = word; }
        else line = next;
        at = end + 1;
    }
    if (most > 0) flush();
    return y;
}

// A hairline ring around a fill.
inline void framed(const LLRect& box, F32 radius, const LLColor4& edge, const LLColor4& inside)
{
    AurexaProfileDraw::rounded(box, radius, edge, edge);
    LLRect hole = box;
    hole.stretch(-1);
    AurexaProfileDraw::rounded(hole, radius - 1.f, inside, inside);
}

// A soft drop shadow for something lifted off the page.
inline void shadow(const LLRect& box, F32 radius, F32 strength)
{
    const F32 depth = strength * (AeloRPDraw::colors().light ? .022f : .05f);
    for (S32 i = 8; i >= 1; --i)
    {
        LLRect edge = box;
        edge.stretch(i * 2);
        edge.translate(0, -5);
        const LLColor4 tone(0.f, 0.f, 0.f, depth);
        AurexaProfileDraw::rounded(edge, radius + F32(i * 2), tone, tone);
    }
}

inline LLRect square(const LLRect& box, S32 size)
{
    const S32 x = box.getCenterX(), y = box.getCenterY();
    return LLRect(x - size / 2, y + size / 2, x - size / 2 + size, y + size / 2 - size);
}
}
