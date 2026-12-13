// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llaurexaprofiledraw.h"
#include "lldate.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llrender.h"
#include "llstring.h"
#include "v4color.h"
#include <cmath>
#include <string>

// Small drawing pieces shared by the sign-in screens.
namespace AeloLoginDraw
{
namespace Draw = AurexaProfileDraw;

// The frame clock as plain seconds (the timer itself returns a unit type).
inline F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

inline LLColor4 fade(LLColor4 color, F32 alpha)
{
    color.mV[VALPHA] *= alpha;
    return color;
}

inline const LLFontGL* font(const char* size, bool bold)
{
    const LLFontGL* found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    if (!found) found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, LLFontGL::NORMAL));
    return found ? found : LLFontGL::getFontSansSerif();
}
inline const LLFontGL* displayFont() { return font("AeloLoginDisplay", true); }
inline const LLFontGL* titleFont() { return font("AeloLoginTitle", true); }
inline const LLFontGL* headFont(bool bold = true) { return font("Huge", bold); }
inline const LLFontGL* bodyFont(bool bold = false) { return font("Large", bold); }
inline const LLFontGL* smallFont(bool bold = false) { return font("Medium", bold); }

// y is the vertical centre.
inline void text(const LLFontGL* f, const std::string& value, S32 x, S32 y, const LLColor4& color,
    LLFontGL::HAlign align = LLFontGL::LEFT, S32 maxWidth = S32_MAX)
{
    f->renderUTF8(value, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

inline S32 width(const LLFontGL* f, const std::string& value)
{
    return f->getWidth(value);
}

// An outline along a rounded rectangle, inside its edge.
inline void ring(const LLRect& box, F32 radius, F32 thickness, const LLColor4& color)
{
    const F32 l = F32(box.mLeft), r = F32(box.mRight), b = F32(box.mBottom), t = F32(box.mTop);
    radius = llclamp(radius, thickness, llmax(thickness, llmin(r - l, t - b) * .5f));
    constexpr S32 steps = 12;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 corner = 0; corner <= 4; ++corner)
        for (S32 i = 0; i <= (corner == 4 ? 0 : steps); ++i)
        {
            const S32 c = corner % 4;
            const F32 angle = (F32(c) * 90.f + F32(i) * 90.f / F32(steps)) * DEG_TO_RAD;
            const F32 nx = std::cos(angle), ny = std::sin(angle);
            const F32 cx = c == 0 || c == 3 ? r - radius : l + radius;
            const F32 cy = c < 2 ? t - radius : b + radius;
            gGL.vertex2f(cx + nx * radius, cy + ny * radius);
            gGL.vertex2f(cx + nx * (radius - thickness), cy + ny * (radius - thickness));
        }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// A face with an outline.
inline void panel(const LLRect& box, F32 radius, const LLColor4& face, const LLColor4& edge, F32 thickness = 1.f)
{
    Draw::rounded(box, radius, face, face);
    ring(box, radius, thickness, edge);
}

inline F32 smooth(F32 t)
{
    t = llclamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

inline std::string lastOn(F64 seen)
{
    if (seen <= 0.) return {};
    const F64 ago = LLDate::now().secondsSinceEpoch() - seen;
    if (ago < 90.) return "last on just now";
    if (ago < 3600.) return llformat("last on %d minutes ago", S32(ago / 60.));
    if (ago < 7200.) return "last on an hour ago";
    if (ago < 86400.) return llformat("last on %d hours ago", S32(ago / 3600.));
    if (ago < 172800.) return "last on yesterday";
    if (ago < 86400. * 30.) return llformat("last on %d days ago", S32(ago / 86400.));
    return "last on " + LLDate(seen).toHTTPDateString(std::string("%d %b %Y"));
}

inline std::string firstName(const std::string& name)
{
    const auto space = name.find(' ');
    return space == std::string::npos ? name : name.substr(0, space);
}
}
