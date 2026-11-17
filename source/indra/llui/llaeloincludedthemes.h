/** Night Drive and Porcelain native materials. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloappearance.h"
#include "llrender2dutils.h"

namespace AeloIncludedThemes
{
enum class Style { None, NightDrive, Porcelain };

inline Style style(std::string_view id)
{
    if (id == "night_drive") return Style::NightDrive;
    if (id == "porcelain") return Style::Porcelain;
    return Style::None;
}

struct Palette
{
    LLColor4 surface, raised, edge, ink, muted, accent;
};

inline Palette colors(Style style)
{
    using AeloAppearance::rgb;
    if (style == Style::Porcelain)
        return {rgb(0xF4EEE3), rgb(0xFFFBF1), rgb(0x4869A5), rgb(0x1D3254), rgb(0x4A5E7A), rgb(0x2457A7)};
    return {rgb(0x191A20), rgb(0x2C2D34), rgb(0x66666D), rgb(0xF5EADB), rgb(0xBDB3A5), rgb(0xECAE63)};
}

inline void pane(const LLRect& box, Style style, F32 alpha)
{
    using namespace AeloAppearance;
    if (box.getWidth() < 8 || box.getHeight() < 8) return;
    const bool porcelain = style == Style::Porcelain;
    const auto p = colors(style);
    const auto curve = porcelain ? Shape::Rounded : Shape::Bevel;
    const F32 radius = porcelain ? 14.f : 8.f;
    LLRect inner(box);
    inner.stretch(-2);
    plate(box, radius, porcelain ? p.edge % alpha : rgb(0x76767F) % alpha, p.edge % alpha, curve);
    plate(inner, radius - 2.f, p.raised % alpha, p.surface % alpha, curve);
    if (box.getWidth() < 80 || box.getHeight() < 38) return;
    const S32 y = box.mTop - 5;
    if (porcelain)
    {
        gl_rect_2d(box.mLeft + 16, y, box.mRight - 16, y - 1, p.edge % (.50f * alpha));
        for (const S32 x : {box.mLeft + 19, box.mRight - 19})
            AurexaProfileDraw::ellipse(LLRect(x - 3, y + 2, x + 3, y - 3), p.accent % (.60f * alpha));
    }
    else
    {
        gl_rect_2d(box.mLeft + 10, y, box.mRight - 10, y - 1, rgb(0x96949B) % (.48f * alpha));
        gl_rect_2d(box.mLeft + 12, y, box.mLeft + 33, y - 2, p.accent % (.83f * alpha));
    }
}

inline void dock(const LLRect& box, Style style, F32 alpha, bool horizontal)
{
    using namespace AeloAppearance;
    if (box.getWidth() < 8 || box.getHeight() < 8) return;
    const auto p = colors(style);
    const bool porcelain = style == Style::Porcelain;
    LLRect inner(box);
    inner.stretch(-2);
    if (porcelain)
    {
        plate(box, 19.f, rgb(0x7992BF) % alpha, rgb(0x244779) % alpha, Shape::Rounded);
        plate(inner, 17.f, rgb(0xFFFCF3) % alpha, rgb(0xE9DFCB) % alpha, Shape::Rounded);
        const S32 length = horizontal ? box.getWidth() : box.getHeight();
        for (S32 offset = 17; offset < length - 13; offset += 23)
        {
            const S32 x = horizontal ? box.mLeft + offset : box.mLeft + 4;
            const S32 y = horizontal ? box.mTop - 4 : box.mBottom + offset;
            AurexaProfileDraw::ellipse(LLRect(x - 2, y + 2, x + 2, y - 2), p.edge % (.73f * alpha));
        }
    }
    else
    {
        AurexaProfileDraw::silhouette(box, AurexaProfileDraw::Shape::Bevel,
            rgb(0x747780) % alpha, rgb(0x32323A) % alpha, 13.f);
        AurexaProfileDraw::silhouette(inner, AurexaProfileDraw::Shape::Bevel,
            rgb(0x303137) % alpha, rgb(0x121318) % alpha, 11.f);
        const S32 length = horizontal ? box.getWidth() : box.getHeight();
        for (S32 offset = 15; offset < length - 13; offset += 7)
        {
            const S32 x = horizontal ? box.mLeft + offset : box.mLeft + 4;
            const S32 y = horizontal ? box.mTop - 3 : box.mBottom + offset;
            gl_rect_2d(x, y, x + (horizontal ? 3 : 1), y - (horizontal ? 1 : 3), rgb(0x898991) % (.48f * alpha));
        }
    }
}

inline void button(const LLRect& box, Style style, F32 alpha, bool active, bool pressed, F32 hover)
{
    using namespace AeloAppearance;
    const bool porcelain = style == Style::Porcelain;
    const auto p = colors(style);
    const auto profile = tokens.shape == Shape::Theme ? (porcelain ? Shape::Rounded : Shape::Bevel) : tokens.shape;
    const F32 radius = tokens.shape == Shape::Theme ? (porcelain ? 12.f : 5.f) : controlRadius(box);
    const auto accent = readable(tokens.accent, p.surface, 3.f);
    const F32 light = active ? .82f : pressed ? .65f : .30f + .43f * hover;
    const auto rim = AurexaProfileDraw::mix(p.edge, accent, light);
    const auto fill = AurexaProfileDraw::mix(p.raised, accent, active ? (porcelain ? .17f : .23f) :
        (pressed ? .14f : .09f * hover));
    LLRect inset(box);
    inset.stretch(-2);
    plate(box, radius, (porcelain ? rgb(0xFFFCF5) : rim) % alpha, rim % alpha, profile);
    plate(inset, radius - 2.f, fill % alpha, p.surface % alpha, profile);
    if ((active || pressed) && box.getWidth() >= 22)
    {
        const S32 x = box.getCenterX();
        const auto mark = accent % alpha;
        shape(LLRect(x-5, box.mBottom+4, x+5, box.mBottom+2), 1.f, mark);
    }
}
}
