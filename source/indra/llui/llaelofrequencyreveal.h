/** Frequency window equalizer. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaurexaglass.h"
#include <cmath>

namespace AeloFrequencyReveal
{
// Paint over the freshly drawn window. Each advancing meter uncovers its
// finished column without moving content or changing the window's hit map.
inline void draw(const LLRect& box, F32 progress)
{
    if (progress >= 1.f || box.getWidth() < 64 || box.getHeight() < 48 ||
        AurexaGlass::premiumStyle() != "frequency" || !AeloAppearance::tokens.premiumMotion ||
        AeloAppearance::tokens.reduceMotion || !gFocusMgr.getAppHasFocus()) return;
    static LLUICachedControl<bool> motion("AeloFrequencyMotion", true);
    if (!motion) return;
    AeloAppearance::premiumArtPainted = true;

    using AeloAppearance::rgb;
    using AurexaProfileDraw::mix;
    const LLColor4 smoke = rgb(0x0b0e17), cyan = rgb(0x61e6ff), blue = rgb(0x659fff);
    const LLColor4 violet = rgb(0xad91ff), amber = rgb(0xffb666);
    const S32 width = box.getWidth() - 6;
    const S32 count = llclamp(width / 11, 8, 84);
    const F32 fade = llclamp((1.f - progress) * 4.f, 0.f, 1.f);
    const auto band = [](F32 l, F32 b, F32 r, F32 t, const LLColor4& low, const LLColor4& high)
    {
        if (t <= b) return;
        gGL.color4fv(low.mV);
        gGL.vertex2f(l,b); gGL.vertex2f(r,b);
        gGL.color4fv(high.mV);
        gGL.vertex2f(r,t); gGL.vertex2f(r,t); gGL.vertex2f(l,t);
        gGL.color4fv(low.mV);
        gGL.vertex2f(l,b);
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < count; ++i)
    {
        const F32 x = (F32(i) + .5f) / F32(count);
        const F32 l = F32(box.mLeft + 3 + width * i / count);
        const F32 r = F32(box.mLeft + 3 + width * (i + 1) / count);
        const F32 inset = (i == 0 || i + 1 == count) ? 9.f : 3.f;
        const F32 b = F32(box.mBottom) + inset, t = F32(box.mTop) - inset;
        // The midrange leads. Neighboring bands arrive a little apart, in
        // the same order at any frame rate, with no random noise or flicker.
        const F32 delay = .23f * std::abs(x - .5f) + .08f * (1.f + std::sin(2.39f * F32(i)));
        const F32 k = llclamp((progress - delay) / .72f, 0.f, 1.f);
        if (k >= 1.f) continue;
        const F32 y = b + (t - b) * k * k * (3.f - 2.f * k);
        const LLColor4 hue = x < .5f ? mix(cyan, blue, 2.f*x) : mix(blue, violet, 2.f*x - 1.f);
        const LLColor4 tip = (i == count/2) ? amber : mix(hue, LLColor4::white, .38f);
        const F32 alpha = fade * llclamp((1.f-k)*5.f, 0.f, 1.f);
        band(l, y, r, t, smoke % (.97f*alpha), smoke % (.90f*alpha));
        const F32 tail = llmax(b, y - llmin(65.f, .32f * (t-b)));
        band(l+1.f, tail, r-1.f, y, hue % 0.f, hue % (.54f*alpha));
        band(l+1.f, y, r-1.f, llmin(t, y+2.f), tip % alpha, tip % alpha);
        band(l+1.f, y+2.f, r-1.f, llmin(t, y+9.f), hue % (.3f*alpha), hue % 0.f);
    }
    gGL.end();
}
}
