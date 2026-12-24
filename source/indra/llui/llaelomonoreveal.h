/** MONO window shutter. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaurexaglass.h"
#include <cmath>

namespace AeloMonoReveal
{
// Two graphite curtains part over the freshly drawn window, like the shutter
// of a camera. The window itself stands still and works from the first frame.
inline void draw(const LLRect& box, F32 progress)
{
    if (progress >= 1.f || box.getWidth() < 64 || box.getHeight() < 48 ||
        AurexaGlass::premiumStyle() != "mono" || !AeloAppearance::tokens.premiumMotion ||
        AeloAppearance::tokens.reduceMotion || !gFocusMgr.getAppHasFocus()) return;
    static LLUICachedControl<bool> motion("AeloMonoMotion", true);
    if (!motion) return;
    AeloAppearance::premiumArtPainted = true;

    using AurexaProfileDraw::mix;
    const F32 p = llclamp(progress, 0.f, 1.f), gone = p * p * (3.f - 2.f * p);
    const F32 fade = llclamp((1.f - p) * 5.f, 0.f, 1.f);
    const LLColor4 base = AeloAppearance::monoBase(), metal = AeloAppearance::monoSurface(true), white = LLColor4::white;
    const F32 l = F32(box.mLeft) + 1.f, r = F32(box.mRight) - 1.f;
    const F32 mid = .5f * F32(box.mBottom + box.mTop), reach = .5f * F32(box.getHeight()) - 1.f;
    const F32 corner = llclamp(.06f * F32(llmin(box.getWidth(), box.getHeight())), 9.f, 22.f) - 1.f;
    // How far the rounded window has drawn in at this distance from its middle.
    const auto inset = [&](F32 d)
    {
        const F32 in = d - (reach - corner);
        return in <= 0.f ? 0.f : corner - std::sqrt(llmax(0.f, corner * corner - in * in));
    };
    const auto strip = [](F32 x0, F32 y0, F32 x1, F32 y1, F32 in0, F32 in1, const LLColor4& a, const LLColor4& b)
    {
        gGL.color4fv(a.mV); gGL.vertex2f(x0 + in0, y0); gGL.vertex2f(x1 - in0, y0);
        gGL.color4fv(b.mV); gGL.vertex2f(x1 - in1, y1);
        gGL.vertex2f(x1 - in1, y1); gGL.vertex2f(x0 + in1, y1);
        gGL.color4fv(a.mV); gGL.vertex2f(x0 + in0, y0);
    };
    const F32 slit = reach * gone, room = reach - slit;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (const F32 side : {1.f, -1.f})
    {
        // The metal is lightest at the edge that leads.
        const F32 straight = llmax(slit, reach - corner);
        const auto tone = [&](F32 d) { return mix(metal, base, llclamp((d - slit) / llmax(1.f, room), 0.f, 1.f)) % fade; };
        constexpr S32 bends = 8;
        F32 from = slit;
        for (S32 i = 0; i <= bends; ++i)
        {
            const F32 to = straight + (reach - straight) * F32(i) / F32(bends);
            if (to <= from) continue;
            strip(l, mid + side * from, r, mid + side * to, inset(from), inset(to), tone(from), tone(to));
            from = to;
        }
        // Each curtain is three blades. They fan together as it opens.
        for (const F32 share : {.34f, .67f})
        {
            const F32 d = slit + room * share, in = inset(d + 5.f);
            if (room < 18.f) break;
            strip(l, mid + side * d, r, mid + side * (d + 5.f), in, in, LLColor4::black % (.30f * fade), LLColor4::black % 0.f);
            strip(l, mid + side * (d - 1.f), r, mid + side * d, in, in, white % (.12f * fade), white % (.12f * fade));
        }
        // Light comes through along the edges, with the marks of a scale.
        const F32 in = inset(slit), glow = llmin(26.f, slit);
        strip(l, mid + side * (slit - glow), r, mid + side * slit, inset(slit - glow), in, white % 0.f, white % (.16f * fade));
        for (F32 x = l + 12.f; x < r - 10.f; x += 8.f)
        {
            const S32 n = ll_round((x - l - 12.f) / 8.f);
            const F32 tall = llmin(room, n % 5 ? 4.f : 8.f);
            strip(x, mid + side * slit, x + 1.f, mid + side * (slit + tall), 0.f, 0.f, white % (.5f * fade), white % (.2f * fade));
        }
        strip(l, mid + side * (slit - .75f), r, mid + side * (slit + .75f), in, in, white % (.92f * fade), white % (.92f * fade));
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}
}
