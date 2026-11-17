/** Orbit compass vector drawing. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaurexacomponents.h"
#include "llrender2dutils.h"
#include "llrpcompassstyle.h"

namespace RPCompassArt
{
class Frame
{
public:
    void draw(const RPCompassStyle::Design& design, const LLRect& box,
        const LLColor4& top, const LLColor4& bottom, const LLColor4& edge,
        LLTexture* texture = nullptr, const LLRectf& uv = LLRectf(0.f, 1.f, 1.f, 0.f), F32 rimWidth = 1.2f)
    {
        if (box.getWidth() < 1 || box.getHeight() < 1) return;
        const auto scale = LLUI::getScaleFactor();
        if (&design != mDesign || box != mBox || scale != mScale)
            rebuild(design, box, scale);
        if (texture) gGL.getTexUnit(0)->bind(texture);
        else gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const auto vertex = [&](const AurexaProfileDraw::EdgePoint& p, F32 inset, const LLColor4& color)
        {
            gGL.color4fv(color.mV);
            gGL.vertex2f(p.x + inset * p.nx / mScale.mV[VX], p.y + inset * p.ny / mScale.mV[VY]);
        };
        const auto fill = [&](const auto& p)
        {
            return AurexaProfileDraw::mix(bottom, top, llclamp((p.y - box.mBottom) / box.getHeight(), 0.f, 1.f));
        };
        const auto surface = [&](const auto& p)
        {
            if (texture)
            {
                const F32 x = llclamp((p.x - box.mLeft) / box.getWidth(), 0.f, 1.f);
                const F32 y = llclamp((p.y - box.mBottom) / box.getHeight(), 0.f, 1.f);
                gGL.texCoord2f(uv.mLeft + uv.getWidth()*x, uv.mBottom + uv.getHeight()*y);
            }
            vertex(p, -rimWidth, fill(p));
        };
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i = 0; i < SAMPLES; ++i)
        {
            const auto& roof = mContour[SAMPLES - 1 - i];
            const auto& floor = mContour[SAMPLES + i];
            surface(roof);
            surface(floor);
        }
        gGL.end();
        if (texture) gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i = 0; i <= S32(mContour.size()); ++i)
        {
            const auto& point = mContour[i % mContour.size()];
            vertex(point, -rimWidth, texture ? edge : fill(point));
            vertex(point, -.32f, edge);
        }
        gGL.end();
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i = 0; i <= S32(mContour.size()); ++i)
        {
            const auto& point = mContour[i % mContour.size()];
            vertex(point, -.32f, edge);
            vertex(point, .7f, edge % 0.f);
        }
        gGL.end();
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
    }

private:
    static constexpr S32 SUBDIVISIONS = 6;
    static constexpr S32 SAMPLES = S32(RPCompassStyle::stations.size() - 1) * SUBDIVISIONS + 1;
    const RPCompassStyle::Design* mDesign = nullptr;
    LLRect mBox;
    LLVector2 mScale;
    std::array<AurexaProfileDraw::EdgePoint, 2 * SAMPLES> mContour{};

    void rebuild(const RPCompassStyle::Design& design, const LLRect& box, const LLVector2& scale)
    {
        mDesign = &design;
        mBox = box;
        mScale = scale;
        const auto snap = [](F32 coordinate, F32 factor) { return std::round(coordinate * factor) / factor; };
        const F32 left = snap(F32(box.mLeft), scale.mV[VX]);
        const F32 right = snap(F32(box.mRight), scale.mV[VX]);
        for (S32 i = 0; i < SAMPLES; ++i)
        {
            constexpr S32 last = S32(RPCompassStyle::stations.size()) - 1;
            const S32 section = llmin(i / SUBDIVISIONS, last - 1);
            const F32 t = F32(i - section * SUBDIVISIONS) / SUBDIVISIONS;
            const F32 blend = design.curved ? t * t * (3.f - 2.f * t) : t;
            const F32 x = left + (right - left) * .01f *
                lerp(F32(RPCompassStyle::stations[section]), F32(RPCompassStyle::stations[section + 1]), t);
            const auto y = [&](const auto& side)
            {
                return box.mTop - box.getHeight() * .01f * lerp(F32(side[section]), F32(side[section + 1]), blend);
            };
            mContour[SAMPLES - 1 - i] = {x, y(design.roof), 0.f, 0.f};
            mContour[SAMPLES + i] = {x, y(design.floor), 0.f, 0.f};
        }
        const auto outward = [&](const auto& from, const auto& to)
        {
            LLVector2 normal((to.y - from.y) * scale.mV[VY], (from.x - to.x) * scale.mV[VX]);
            normal.normalize();
            return normal;
        };
        constexpr S32 count = 2 * SAMPLES;
        for (S32 i = 0; i < count; ++i)
        {
            auto& point = mContour[i];
            auto normal = outward(mContour[(i + count - 1) % count], point) +
                outward(point, mContour[(i + 1) % count]);
            normal.normalize();
            point.nx = normal.mV[VX];
            point.ny = normal.mV[VY];
        }
    }
};

inline void dot(S32 x, S32 y, S32 radius, const LLColor4& color)
{
    AurexaProfileDraw::ellipse(LLRect(x - radius, y + radius, x + radius, y - radius), color);
}

inline void diamond(S32 x, S32 y, S32 width, S32 height, const LLColor4& color)
{
    gl_triangle_2d(x - width, y, x, y + height, x + width, y, color, true);
    gl_triangle_2d(x + width, y, x, y - height, x - width, y, color, true);
}

inline void ornament(RPCompassStyle::Ornament style, S32 x, S32 y, const LLColor4& ink, const LLColor4& paper, F32 scale = 1.f)
{
    using RPCompassStyle::Ornament;
    gGL.pushMatrix();
    gGL.translatef(F32(x), F32(y), 0.f);
    gGL.scalef(scale, scale, 1.f);
    x = y = 0;
    const auto box = [&](S32 l, S32 t, S32 r, S32 b, const LLColor4& color)
    {
        gl_rect_2d(x + l, y + t, x + r, y + b, color);
    };
    switch (style)
    {
        case Ornament::Bars:
            box(-8, 5, 8, 3, ink); box(-6, -1, 6, -3, ink % .6f);
            break;
        case Ornament::Diamond:
            diamond(x, y, 9, 11, ink); diamond(x, y, 4, 6, paper);
            break;
        case Ornament::Petal:
            dot(x - 5, y + 4, 4, ink); dot(x + 5, y + 4, 4, ink);
            dot(x - 3, y - 5, 4, ink); dot(x + 3, y - 5, 4, ink); dot(x, y, 2, paper);
            break;
        case Ornament::Stars:
            diamond(x, y, 4, 9, ink); diamond(x, y, 9, 4, ink);
            diamond(x + 11, y + 7, 2, 4, ink % .7f);
            break;
        case Ornament::Wave:
            for (S32 i = -10; i < 10; ++i)
                gl_line_2d(x + i, y + ll_round(3.f * std::sin(i * .38f)),
                    x + i + 1, y + ll_round(3.f * std::sin((i + 1) * .38f)), ink);
            break;
        case Ornament::Dial:
        case Ornament::Rings:
            dot(x, y, 9, ink); dot(x, y, 7, paper);
            dot(x + (style == Ornament::Rings ? 5 : 0), y, 4, ink);
            break;
        case Ornament::Stitches:
            for (S32 i = -9; i <= 9; i += 6)
                gl_line_2d(x + i, y - 3, x + i + 3, y + 3, ink);
            break;
        case Ornament::Moon:
            dot(x, y, 10, ink); dot(x + 4, y + 3, 8, paper);
            diamond(x + 8, y + 4, 2, 3, ink);
            break;
        case Ornament::Brackets:
            box(-8, 7, -6, -7, ink); box(6, 7, 8, -7, ink);
            box(-8, 7, -2, 5, ink); box(2, -5, 8, -7, ink);
            break;
        case Ornament::Fold:
            gl_triangle_2d(x - 8, y - 6, x - 8, y + 6, x + 8, y + 6, ink, true);
            break;
        case Ornament::Glass:
            dot(x - 6, y + 3, 5, ink % .55f); dot(x + 4, y - 3, 7, ink % .7f);
            break;
        case Ornament::Kitty:
            gl_triangle_2d(x - 10, y - 5, x - 10, y + 5, x, y, ink, true);
            gl_triangle_2d(x + 10, y + 5, x + 10, y - 5, x, y, ink, true);
            dot(x, y, 3, paper); dot(x, y, 2, ink);
            break;
        case Ornament::Kuromi:
            dot(x, y + 2, 7, ink); box(-4, 0, 4, -7, ink);
            dot(x - 2, y + 2, 1, paper); dot(x + 2, y + 2, 1, paper);
            break;
        case Ornament::Cross:
            box(-3, 10, 3, -10, ink); box(-9, 3, 9, -3, ink);
            diamond(x, y, 3, 3, paper);
            break;
        case Ornament::Plumbob:
            diamond(x, y, 6, 12, ink);
            gl_triangle_2d(x, y + 10, x + 5, y, x, y - 10, paper % .65f, true);
            break;
        case Ornament::Traffic:
            dot(x - 8, y, 3, ink); dot(x, y, 3, ink % .7f); dot(x + 8, y, 3, ink % .45f);
            break;
        case Ornament::Grid:
            box(-7, 7, -1, 1, ink); box(1, 7, 7, 1, ink % .6f);
            box(-7, -1, -1, -7, ink % .6f); box(1, -1, 7, -7, ink);
            break;
        case Ornament::Paw:
            dot(x, y - 3, 5, ink); dot(x - 7, y + 3, 2, ink);
            dot(x - 2, y + 7, 2, ink); dot(x + 3, y + 7, 2, ink); dot(x + 8, y + 3, 2, ink);
            break;
        case Ornament::Heart:
            dot(x - 4, y + 3, 5, ink); dot(x + 4, y + 3, 5, ink);
            gl_triangle_2d(x - 8, y + 1, x, y - 8, x + 8, y + 1, ink, true);
            break;
        case Ornament::Sprocket:
            for (S32 i = -11; i <= 7; i += 6)
            {
                box(i, 7, i + 3, 4, ink); box(i, -4, i + 3, -7, ink);
            }
            break;
    }
    gGL.popMatrix();
}
}
