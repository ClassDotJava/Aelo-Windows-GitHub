/** Photo mode's shared drawing: smoked glass, pills, small text and icons.
 * Included only by the camera chrome and its pages. LGPL-2.1-only. */
#pragma once
#include "rpphotolayout.h"
#include "llaeloappearance.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h"
#include "llfontgl.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "lluicolortable.h"
#include <cmath>
#include <string>
#include <vector>

namespace RPPhotoDraw
{
namespace Draw = AurexaProfileDraw;
using RPPhotoStudio::Rect;

inline const LLColor4 glassTint(.05f, .055f, .07f, .62f);
// Pickers and name tips: the camera's own dark glass.
inline const LLColor4 darkSheet(.05f, .055f, .07f, .92f);
inline const LLColor4 edge(1.f, 1.f, 1.f, .13f);
inline const LLColor4 ink(.96f, .97f, 1.f, 1.f);
inline const LLColor4 soft(.76f, .78f, .85f, 1.f);
inline const LLColor4 paper(.97f, .97f, 1.f, 1.f);
inline const LLColor4 onPaper(.06f, .07f, .1f, 1.f);

inline LLColor4 accentColor() { return LLUIColorTable::instance().getColor("AurexaAccent"); }
// Sheets that hold the classic controls (drawer, gallery, status) follow the
// theme, so its own text colours stay readable on them.
inline LLColor4 sheetTint() { LLColor4 c = LLUIColorTable::instance().getColor("FloaterDefaultBackgroundColor"); c.mV[VALPHA] = .93f; return c; }
inline LLColor4 sheetInk() { return LLUIColorTable::instance().getColor("AurexaText"); }
inline LLColor4 white(F32 alpha) { return LLColor4(1.f, 1.f, 1.f, alpha); }

inline LLRect box(const Rect& r, S32 dx = 0, S32 dy = 0) { return LLRect(dx + r.x, dy + r.y + r.h, dx + r.x + r.w, dy + r.y); }
inline void untextured() { gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE); }

// An outline just inside a rounded rectangle.
inline void ring(const LLRect& b, F32 radius, F32 thickness, const LLColor4& color)
{
    const F32 l = F32(b.mLeft), r = F32(b.mRight), bo = F32(b.mBottom), t = F32(b.mTop);
    radius = llclamp(radius, thickness, llmax(thickness, llmin(r - l, t - bo) * .5f));
    constexpr S32 steps = 12;
    untextured();
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 corner = 0; corner <= 4; ++corner)
        for (S32 i = 0; i <= (corner == 4 ? 0 : steps); ++i)
        {
            const S32 c = corner % 4;
            const F32 angle = (F32(c) * 90.f + F32(i) * 90.f / F32(steps)) * DEG_TO_RAD;
            const F32 nx = std::cos(angle), ny = std::sin(angle);
            const F32 cx = c == 0 || c == 3 ? r - radius : l + radius;
            const F32 cy = c < 2 ? t - radius : bo + radius;
            gGL.vertex2f(cx + nx * radius, cy + ny * radius);
            gGL.vertex2f(cx + nx * (radius - thickness), cy + ny * (radius - thickness));
        }
    gGL.end();
}
inline void fill(const LLRect& b, F32 radius, const LLColor4& color) { untextured(); Draw::rounded(b, radius, color, color); }
inline void disc(const LLRect& b, const LLColor4& color) { untextured(); Draw::ellipse(b, color, color); }
inline void dot(F32 cx, F32 cy, F32 r, const LLColor4& color)
{
    untextured();
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_FAN);
    gGL.vertex2f(cx, cy);
    for (S32 i = 0; i <= 32; ++i) { const F32 a = F_TWO_PI * F32(i) / 32.f; gGL.vertex2f(cx + r * std::cos(a), cy + r * std::sin(a)); }
    gGL.end();
}
// A soft round light: full in the middle, nothing at its edge.
inline void glowDot(F32 cx, F32 cy, F32 r, const LLColor4& color)
{
    untextured();
    gGL.begin(LLRender::TRIANGLE_FAN);
    gGL.color4fv(color.mV);
    gGL.vertex2f(cx, cy);
    gGL.color4f(color.mV[0], color.mV[1], color.mV[2], 0.f);
    for (S32 i = 0; i <= 32; ++i) { const F32 a = F_TWO_PI * F32(i) / 32.f; gGL.vertex2f(cx + r * std::cos(a), cy + r * std::sin(a)); }
    gGL.end();
}

// Frosted where the theme samples the scene, smoked everywhere else.
inline void glass(const LLRect& b, F32 radius, const LLColor4& tint = glassTint)
{
    if (b.getWidth() < 4 || b.getHeight() < 4) return;
    const auto& tokens = AeloAppearance::tokens;
    // A soft shadow lifts it off the picture.
    if (!tokens.reduceTransparency)
        for (S32 i = 3; i >= 1; --i)
        {
            LLRect under(b);
            under.stretch(i * 2);
            under.translate(0, -2 - i);
            fill(under, radius + F32(i * 2), LLColor4(0.f, 0.f, 0.f, .05f));
        }
    const bool frosted = AeloAppearance::sampleScene && !tokens.reduceTransparency &&
        AeloAppearance::sampleScene(b, radius, 22.f, 1.1f, 0.f, 1.f);
    LLColor4 face = tint;
    if (frosted) face.mV[VALPHA] *= .74f;
    if (tokens.reduceTransparency) face.mV[VALPHA] = llmax(face.mV[VALPHA], .94f);
    // Lit from above: a touch lighter at the top edge.
    LLColor4 lit = face;
    for (S32 i = 0; i < 3; ++i) lit.mV[i] = llmin(1.f, lit.mV[i] + .04f);
    untextured();
    Draw::rounded(b, radius, lit, face);
    ring(b, radius, 1.f, edge);
}

inline const LLFontGL* fontSmall(bool bold = false) { return bold ? LLFontGL::getFontSansSerifSmallBold() : LLFontGL::getFontSansSerifSmall(); }
inline const LLFontGL* fontBody(bool bold = false) { return bold ? LLFontGL::getFontSansSerifBold() : LLFontGL::getFontSansSerif(); }

inline void label(const LLFontGL* f, const std::string& text, S32 x, S32 y, const LLColor4& color,
    LLFontGL::HAlign align = LLFontGL::HCENTER, S32 maxWidth = S32_MAX)
{
    f->renderUTF8(text, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}
// Breaks a sentence into lines that fit.
inline std::vector<std::string> lines(const LLFontGL* f, const std::string& text, S32 width)
{
    std::vector<std::string> out(1);
    size_t at = 0;
    while (at < text.size())
    {
        size_t end = text.find(' ', at);
        if (end == std::string::npos) end = text.size();
        const std::string word = text.substr(at, end - at), joined = out.back().empty() ? word : out.back() + " " + word;
        if (!out.back().empty() && f->getWidth(joined) > width) out.push_back(word); else out.back() = joined;
        at = end + 1;
    }
    return out;
}
inline void icon(const char* path, S32 cx, S32 cy, S32 half, const LLColor4& color, F32 stroke = 1.8f)
{
    AeloRPDraw::icon(path, LLRect(cx - half, cy + half, cx + half, cy - half), color, stroke);
}

// Line icons on a 24-unit board, y down (AeloRPDraw path syntax).
namespace Icon
{
constexpr const char* close = "path:6,6 18,18|18,6 6,18";
constexpr const char* eye = "path:2,12 5,8.5 8.5,6.5 12,6 15.5,6.5 19,8.5 22,12 19,15.5 15.5,17.5 12,18 8.5,17.5 5,15.5 2,12|c12,12,2.6";
constexpr const char* hide = "path:2,12 5,8.5 8.5,6.5 12,6 15.5,6.5 19,8.5 22,12 19,15.5 15.5,17.5 12,18 8.5,17.5 5,15.5 2,12|3.5,3.5 20.5,20.5";
constexpr const char* face = "path:3,8 3,3 8,3|16,3 21,3 21,8|21,16 21,21 16,21|8,21 3,21 3,16|c12,10.5,3.5|6.5,19.5 8.5,16.5 12,15.5 15.5,16.5 17.5,19.5";
constexpr const char* timer = "path:c12,13,8|12,9 12,13 14.5,15|9.5,2.5 14.5,2.5";
constexpr const char* shape = "path:6,2 6,18 22,18|2,6 18,6 18,22";
constexpr const char* grid = "path:4,4 20,4 20,20 4,20 4,4|9.3,4 9.3,20|14.7,4 14.7,20|4,9.3 20,9.3|4,14.7 20,14.7";
constexpr const char* split = "path:12,3 12,21|8,8 4,12 8,16|16,8 20,12 16,16";
constexpr const char* chevron = "path:9,5 16,12 9,19";
constexpr const char* play = "path:7,5 19,12 7,19 7,5";
constexpr const char* check = "path:5,12.5 10,17.5 19,7";
constexpr const char* fly = "path:3,11 21,3 14,21 11,13 3,11|11,13 21,3";
constexpr const char* hud = "path:3,5 21,5 21,19 3,19 3,5|6,9 11,9|6,15 10,15|14,12 18,12 18,16 14,16 14,12";
}
}
