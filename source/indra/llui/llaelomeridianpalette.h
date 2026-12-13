// SPDX-License-Identifier: LGPL-2.1-only
// One enamel and metal sample for all views in a frame, including the clock.
#pragma once
#include "llaeloappearance.h"
#include <cmath>

namespace AeloNativePremium::Meridian
{
struct Palette
{
    LLColor4 face, ink, rule, raised, muted, accent, gold, spark, shade, rim, sky, horizon;
    bool light = false;
    F32 hour = 0.f, night = 1.f;
};

inline F32 wrap(F32 h)
{
    if (!std::isfinite(h)) return 0.f;
    const F32 hour = std::fmod(h, 24.f);
    return hour < 0.f ? hour + 24.f : hour;
}

inline Palette sample(F32 h)
{
    using AeloAppearance::rgb;
    using AurexaProfileDraw::mix;
    struct Key
    {
        F32 hour, night;
        U32 enamel, low, high, pigment, polish, bevel, sky, horizon;
    };
    static constexpr Key keys[] = {
        {0.f,    1.f, 0x102447,0x050f24,0x1e3b60,0xacf4ed,0xc3deff,0x4299a6,0x020b21,0x87c7cf},
        {3.65f,  1.f, 0x102447,0x050f24,0x1e3b60,0xacf4ed,0xc3deff,0x4299a6,0x040c23,0x839cba},
        {5.22f, .58f, 0x302549,0x141331,0x523751,0xfed9ef,0xffe1bf,0xce8d9d,0x111332,0xffe3b5},
        {6.25f,  0.f, 0xf8ddd0,0xefd0c4,0xfff2df,0x763c4c,0xffdec7,0xa25949,0x624077,0xffedc8},
        {8.9f,   0.f, 0xf9f1d6,0xebdfc2,0xfffbee,0x125853,0xffeba9,0xaa7636,0x226189,0xefe2b2},
        {12.5f,  0.f, 0xf9f1d6,0xebdfc2,0xfffbee,0x125853,0xffeba9,0xaa7636,0x10536b,0xfff3c6},
        {15.65f, 0.f, 0xf9f1d6,0xebdfc2,0xfffbee,0x125853,0xffeba9,0xaa7636,0x226189,0xefe2b2},
        {17.45f, 0.f, 0x153b37,0x102623,0x2c4e40,0xffdc97,0xffe7a6,0xbe8741,0x0c363c,0xffe2a6},
        {18.7f,  0.f, 0x361c25,0x1e141f,0x612f34,0xffda98,0xffcb86,0xde884d,0x0b242f,0xffc475},
        {20.24f,.49f, 0x241f41,0x171631,0x36325b,0xe7c7ff,0xf4d8fd,0x9c7ecd,0x070d2d,0xffb28b},
        {21.75f,.98f, 0x102447,0x050f24,0x1e3b60,0xacf4ed,0xc3deff,0x4299a6,0x040c23,0x839cba},
        {23.25f, 1.f, 0x102447,0x050f24,0x1e3b60,0xacf4ed,0xc3deff,0x4299a6,0x020b21,0x87c7cf},
        {24.f,   1.f, 0x102447,0x050f24,0x1e3b60,0xacf4ed,0xc3deff,0x4299a6,0x020b21,0x87c7cf}
    };
    h = wrap(h);
    size_t index = 1;
    while (h > keys[index].hour) ++index;
    const auto& a = keys[index-1];
    const auto& b = keys[index];
    const F32 f = (h-a.hour)/(b.hour-a.hour);
    const F32 u = f*f*(3.f-2.f*f);
    const auto color = [&](U32 Key::*field){ return mix(rgb(a.*field),rgb(b.*field),u); };
    Palette p;
    p.hour = h;
    p.night = a.night + (b.night-a.night)*u;
    p.face = color(&Key::enamel);
    const F32 y = AeloAppearance::luminance(p.face);
    p.light = y > .179f;
    // In the short transition between dark lacquer and porcelain, keep both
    // sides of the bevel behind the text on the same side of the contrast cut.
    const auto guard = [&](const LLColor4& paint){
        if (p.light ? AeloAppearance::luminance(paint) < .19f : AeloAppearance::luminance(paint) > .17f)
            return p.face;
        return paint;
    };
    p.shade = guard(color(&Key::low));
    p.raised = guard(mix(p.face,color(&Key::high),.62f));
    const LLColor4 mono = p.light ? LLColor4::black : LLColor4::white;
    const auto legible = [&](const LLColor4& text){
        for (const auto& surface : {p.face,p.shade,p.raised})
            if (AeloAppearance::contrast(text,surface)<4.5f) return mono;
        return text;
    };
    p.ink = legible(rgb(p.light ? 0x142426 : 0xfff9eb));
    p.muted = legible(mix(p.ink,p.face,.21f));
    p.accent = legible(color(&Key::pigment));
    p.gold = color(&Key::polish);
    p.spark = mix(p.gold,rgb(0xfff9ef),.48f);
    p.rim = color(&Key::bevel);
    p.rule = mix(p.face,p.rim,.62f);
    p.sky = color(&Key::sky);
    p.horizon = color(&Key::horizon);
    return p;
}

inline Palette& frame()
{
    static Palette current = sample(23.25f);
    return current;
}
inline const Palette& palette() { return frame(); }
}
