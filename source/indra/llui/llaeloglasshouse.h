/** Glasshouse materials and conservatory ornaments. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloappearance.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "lluiimage.h"

namespace AeloGlasshouse
{
inline LLColor4 ink() { return AeloAppearance::rgb(0xFAF0D7); }
inline LLColor4 brass() { return AeloAppearance::rgb(0xD5AC63); }
inline LLColor4 surface(bool raised) { return AeloAppearance::rgb(raised ? 0x1E4438 : 0x102720); }

inline F64 motionTime()
{
    static LLUICachedControl<bool> motion("AurexaPremiumMotion", true);
    static LLUICachedControl<bool> reduced("AurexaReducedMotion", false);
    if (!motion || reduced || !gFocusMgr.getAppHasFocus()) return 0.;
    return LLFrameTimer::getElapsedSeconds();
}

inline void sprite(const LLUIImagePtr& art, F32 x, F32 y, F32 width, F32 height, F32 angle, F32 alpha)
{
    if (!art || width <= 0.f || height <= 0.f || alpha <= 0.f) return;
    const auto uv = art->getClipRegion();
    const F32 c = std::cos(angle), s = std::sin(angle);
    gGL.getTexUnit(0)->bind(art->getImage());
    gGL.color4f(1.f, 1.f, 1.f, alpha);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i = 0; i < 4; ++i)
    {
        const bool right = (i & 1) != 0, top = i >= 2;
        const F32 u = right ? width * .5f : -width * .5f;
        const F32 v = top ? height * .5f : -height * .5f;
        gGL.texCoord2f(right ? uv.mRight : uv.mLeft, top ? uv.mTop : uv.mBottom);
        gGL.vertex2f(x + c*u - s*v, y + s*u + c*v);
    }
    gGL.end();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

inline void foliage(const LLRect& box, F32 alpha)
{
    const S32 size = llmin(70, llmin(box.getWidth() / 4, box.getHeight() / 2));
    if (size < 18) return;
    const F32 sway = F32(std::sin(motionTime() * 1.15));
    sprite(LLUI::getUIImage("AurexaGlasshouse_Fern"), box.mLeft + size * .56f, box.mBottom + size * .56f,
        F32(size), F32(size), .14f * sway, alpha * .83f);
    sprite(LLUI::getUIImage("AurexaGlasshouse_Orchid"), box.mRight - size * .52f, box.mBottom + size * .51f,
        size * .85f, size * .85f, -.09f * sway, alpha * .84f);
}

inline void pane(const LLRect& box, F32 alpha, bool dock = false)
{
    using namespace AeloAppearance;
    if (box.getWidth() < 5 || box.getHeight() < 5) return;
    const F32 radius = dock ? 18.f : 12.f;
    LLRect inner(box);
    inner.stretch(-2);
    plate(box, radius, brass() % alpha, rgb(0x625132) % alpha, Shape::Rounded);
    plate(inner, radius - 2.f, rgb(0x234C3D) % alpha, rgb(0x0B201A) % alpha, Shape::Rounded);
    if (box.getWidth() > 70)
    {
        const S32 y = box.mTop - 5;
        gl_rect_2d(box.mLeft + 15, y, box.mRight - 15, y - 1, brass() % (.42f * alpha));
        foliage(box, alpha);
    }
}

inline void roof(const LLRect& box, const LLColor4& top, const LLColor4& bottom)
{
    if (box.getWidth() < 10 || box.getHeight() < 10) return;
    constexpr std::array<std::array<F32, 2>, 13> outline{{
        {1.f,.63f}, {.95f,.76f}, {.84f,.89f}, {.69f,.97f}, {.5f,1.f}, {.31f,.97f},
        {.16f,.89f}, {.05f,.76f}, {0.f,.63f}, {0.f,.14f}, {.034f,0.f},
        {.966f,0.f}, {1.f,.14f}
    }};
    AurexaProfileDraw::fillContour(box, top, bottom, S32(outline.size()), [&](S32 i)
    {
        const auto& p = outline[i];
        const F32 dx = p[0] - .5f, dy = p[1] - .45f;
        const F32 length = std::hypot(dx, dy);
        return AurexaProfileDraw::EdgePoint{box.mLeft + p[0]*box.getWidth(),
            box.mBottom + p[1]*box.getHeight(), dx / length, dy / length};
    });
}

inline void dock(const LLRect& controls, const LLRect& clip, F32 alpha, bool horizontal, S32 inward)
{
    using namespace AeloAppearance;
    LLRect plateBox(controls);
    plateBox.stretch(5);
    if (horizontal)
    {
        plateBox.mLeft -= 15;
        plateBox.mRight += 15;
        plateBox.mTop += 20;
    }
    else if (inward > 0) plateBox.mRight += 10;
    else plateBox.mLeft -= 10;
    plateBox.intersectWith(clip);
    if (plateBox.getWidth() < 12 || plateBox.getHeight() < 12) return;
    const LLLocalClipRect clipArt(clip);
    LLRect glass(plateBox);
    glass.stretch(-2);
    if (horizontal)
    {
        roof(plateBox, rgb(0xE2BC76) % alpha, rgb(0x765732) % alpha);
        roof(glass, rgb(0x305747) % alpha, rgb(0x0B1D18) % alpha);
        const S32 header = controls.mTop + 3;
        if (header < plateBox.mTop - 4)
        {
            gl_rect_2d(glass.mLeft + 13, header, glass.mRight - 13, header - 1, brass() % (.50f * alpha));
            for (S32 i = 1; i <= 7; ++i)
            {
                const S32 x = glass.mLeft + glass.getWidth() * i / 8;
                const F32 taper = 1.f - .38f * std::abs(F32(i - 4)) / 3.f;
                const S32 end = header + ll_round((plateBox.mTop - 3 - header) * taper);
                gl_rect_2d(x, end, x + 1, header, brass() % (.56f * alpha));
            }
        }
    }
    else
    {
        AurexaProfileDraw::silhouette(plateBox, AurexaProfileDraw::Shape::Bevel,
            rgb(0xDEB975) % alpha, rgb(0x755633) % alpha, 12.f);
        AurexaProfileDraw::silhouette(glass, AurexaProfileDraw::Shape::Bevel,
            rgb(0x244F3D) % alpha, rgb(0x0B1D18) % alpha, 10.f);
    }

    const F64 time = motionTime();
    const F32 sway = F32(std::sin(time * 1.5));
    const auto fern = LLUI::getUIImage("AurexaGlasshouse_Fern");
    const auto orchid = LLUI::getUIImage("AurexaGlasshouse_Orchid");
    const auto vine = LLUI::getUIImage("AurexaGlasshouse_Vine");
    if (horizontal)
    {
        const F32 x = F32(plateBox.getCenterX()), y = F32(controls.mTop + 14);
        sprite(vine, x, y + 2.f * sway, plateBox.getWidth() * .92f, 23.f, .008f * sway, alpha);
        if (plateBox.getWidth() > 135)
        {
            const auto left = LLUI::getUIImage("AurexaGlasshouse_VineLeft");
            const auto right = LLUI::getUIImage("AurexaGlasshouse_VineRight");
            sprite(left ? left : fern, controls.mLeft - 4.f, y + 12.f, 50.f, 54.f, -.12f + .10f * sway, alpha);
            sprite(right ? right : orchid, controls.mRight + 4.f, y + 12.f, 47.f, 52.f, .14f - .09f * sway, alpha);
        }
    }
    else
    {
        const F32 x = inward > 0 ? F32(plateBox.mRight + 3) : F32(plateBox.mLeft - 3);
        sprite(vine, x + 2.f*sway, F32(plateBox.getCenterY()), plateBox.getHeight() * .98f,
            23.f, inward * (1.5708f + .018f*sway), alpha);
        sprite(fern, x + inward * 4.f, plateBox.mBottom + plateBox.getHeight() * .25f,
            29.f, 36.f, inward * (-.52f + .19f*sway), alpha);
        if (plateBox.getHeight() > 76)
        {
            const auto cluster = LLUI::getUIImage(inward > 0 ? "AurexaGlasshouse_VineLeft" : "AurexaGlasshouse_VineRight");
            sprite(cluster ? cluster : orchid, x + inward * 9.f, plateBox.mBottom + plateBox.getHeight() * .78f,
                35.f, 42.f, -.21f + .13f*sway, alpha);
        }
    }
    if (time > 0.)
    {
        // The drifting leaves stay in the decorative margin outside the controls.
        for (S32 i = 0; i < 3; ++i)
        {
            const F32 t = F32(std::fmod(time / 4.2 + i / 3., 1.));
            const F32 fade = std::sin(t * 3.14159265f) * .82f * alpha;
            const F32 x = horizontal ? controls.mLeft + controls.getWidth() * (.18f + .32f * i) + 15.f * t :
                (inward > 0 ? F32(plateBox.mRight) : F32(plateBox.mLeft)) + inward * (9.f + 19.f * t);
            const F32 y = horizontal ? controls.mTop + 16.f + 25.f * t :
                controls.mTop - controls.getHeight() * (.17f + .30f * i) - 21.f * t;
            sprite(fern, x, y, 10.f + 5.f*t, 14.f + 5.f*t, 1.8f*t + i, fade);
        }
    }
}

inline void compassTrim(const LLRect& box, F32 alpha, bool idle)
{
    using namespace AeloAppearance;
    if (box.getWidth() < 136 || box.getHeight() < 26) return;
    const LLLocalClipRect clip(box);
    const F32 sway = F32(std::sin(motionTime() * 1.45));
    const F32 x = idle ? F32(box.getCenterX()) : box.mRight - box.getWidth() * .14f;
    const F32 y = box.mTop - (idle ? 19.f : box.getHeight() * .53f);
    if (!idle && box.getWidth() >= 205)
    {
        sprite(LLUI::getUIImage("AurexaGlasshouse_Fern"), box.mLeft + box.getWidth() * .13f, y,
            31.f, 37.f, .29f + .15f*sway, alpha);
        sprite(LLUI::getUIImage("AurexaGlasshouse_Orchid"), x + 9.f, y - 9.f,
            24.f, 25.f, .09f*sway, alpha);
    }
    const S32 cx = ll_round(x - 3.f + 3.f*sway), cy = ll_round(y + 2.f);
    const LLRect lamp(cx - 5, cy + 7, cx + 5, cy - 6);
    AurexaProfileDraw::ellipse(LLRect(cx-12,cy+12,cx+12,cy-12), rgb(0xFFC060) % (.18f * alpha));
    shape(lamp, 2.f, brass() % alpha, rgb(0x75502C) % alpha);
    LLRect flame(lamp);
    flame.stretch(-2);
    shape(flame, 1.f, rgb(0xFFE5A8) % alpha, rgb(0xDD852C) % alpha);
    gl_rect_2d(cx, cy + 10, cx + 1, cy + 7, brass() % alpha);
}

inline void homeTrim(const LLRect& box, F32 alpha)
{
    const F64 time = motionTime();
    if (box.getWidth() < 360 || box.getHeight() < 210) return;
    const LLLocalClipRect clip(box);
    const F32 sway = F32(std::sin(time * 1.15));
    sprite(LLUI::getUIImage("AurexaGlasshouse_Fern"), box.mLeft + 35.f, box.mTop - 69.f,
        103.f, 117.f, -.67f + .13f*sway, alpha * .73f);
    sprite(LLUI::getUIImage("AurexaGlasshouse_Orchid"), box.mRight - 28.f, box.mTop - 43.f,
        84.f, 88.f, .36f - .13f*sway, alpha * .83f);
    if (time <= 0.) return;
    const F32 flight = F32(std::fmod(time / 9., 1.));
    const F32 fade = std::sin(flight * 3.14159265f) * .83f * alpha;
    sprite(LLUI::getUIImage("AurexaGlasshouse_Moth"), box.mRight - 58.f - 143.f*flight,
        box.mTop - 58.f - 23.f*sway, 23.f, 16.f, .33f*sway, fade);
}

inline void button(const LLRect& box, F32 alpha, bool active, bool pressed, F32 hover)
{
    using namespace AeloAppearance;
    const auto profile = tokens.shape;
    const F32 radius = profile == Shape::Theme ? llmin(12.f, box.getHeight() * .38f) : controlRadius(box);
    LLRect inner(box);
    inner.stretch(-2);
    const F32 glow = active ? .93f : pressed ? .74f : .36f + .54f * hover;
    const auto edge = AurexaProfileDraw::mix(rgb(0x62754E), brass(), glow);
    const auto glass = rgb(active ? 0x55734F : 0x2B5243);
    if (profile == Shape::Theme && box.getWidth() <= box.getHeight() + 6)
    {
        roof(box, edge % alpha, rgb(0x52462C) % alpha);
        roof(inner, glass % alpha, surface(false) % alpha);
    }
    else
    {
        const Shape curve = profile == Shape::Theme ? Shape::Rounded : profile;
        plate(box, radius, edge % alpha, rgb(0x52462C) % alpha, curve);
        plate(inner, radius - 2.f, glass % alpha, surface(false) % alpha, curve);
    }
    if (active && box.getWidth() >= 21)
    {
        const S32 x = box.getCenterX();
        shape(LLRect(x-5,box.mBottom+4,x+5,box.mBottom+2), 1.f, brass() % alpha);
    }
}
}
