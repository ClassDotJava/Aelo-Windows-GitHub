/** The body figure shared by Outfits & Appearance and the Shape Mixer. SPDX-License-Identifier: LGPL-2.1-only
 *
 * One smooth figure whose parts light up, so a window can show where something
 * sits on you instead of only naming it. Drawn from a few outlines in a
 * 100 x 190 space (y down); it stays clean from a 20 pixel badge to a whole
 * panel. Colours come from the caller, so every theme works. */
#pragma once
#include "llaurexaprofiledraw.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace AeloBody
{
enum Zone : U32
{
    Head = 1u << 0, Neck = 1u << 1, Shoulders = 1u << 2, Chest = 1u << 3, Torso = 1u << 4, Waist = 1u << 5,
    Hips = 1u << 6, Arms = 1u << 7, Hands = 1u << 8, Legs = 1u << 9, Feet = 1u << 10,
    Upper = Neck | Shoulders | Chest | Torso | Waist | Arms | Hands,
    Lower = Hips | Legs | Feet,
    All = Head | Upper | Lower
};

// A slice of an outline: how far down, where its middle is, and half its width.
struct Knot { F32 y, x, half; };
struct Band { U32 zone; F32 from, to; };

inline constexpr Knot head[] = {{4.6f, 50, 1.2f}, {6, 50, 5.4f}, {9, 50, 7.7f}, {13, 50, 8.8f}, {17, 50, 8.8f}, {21, 50, 8.1f},
                                {25, 50, 6.6f}, {28, 50, 4.6f}, {29.8f, 50, 2.6f}, {30.4f, 50, .9f}};
inline constexpr Knot trunk[] = {{25, 50, 4.2f}, {30, 50, 4.1f}, {34, 50, 4.6f}, {37, 50, 8.4f}, {39.5f, 50, 14.6f}, {42.5f, 50, 18.4f},
                                 {47, 50, 18.6f}, {52, 50, 16.8f}, {58, 50, 15.8f}, {65, 50, 13.7f}, {72, 50, 12.1f}, {78, 50, 12.5f},
                                 {85, 50, 15.2f}, {93, 50, 17.6f}, {100, 50, 17.9f}, {105, 50, 17.4f}, {108, 50, 16.6f}};
inline constexpr Knot arm[] = {{40.4f, 31.5f, 1.6f}, {42, 31, 4.2f}, {46, 29.9f, 5.3f}, {54, 28.1f, 4.9f}, {64, 26.1f, 4.2f}, {72, 24.6f, 3.8f},
                               {80, 23.3f, 3.9f}, {88, 22.1f, 3.2f}, {95, 21.2f, 2.5f}, {99, 20.8f, 2.9f}, {103, 20.5f, 3.5f},
                               {107, 20.7f, 3.1f}, {110.5f, 21.3f, 2.0f}, {112, 21.7f, .7f}};
inline constexpr Knot leg[] = {{98, 41.2f, 8.9f}, {106, 41.1f, 8.8f}, {116, 41.0f, 7.9f}, {128, 41.4f, 6.5f}, {138, 41.9f, 5.2f},
                               {143, 41.8f, 5.0f}, {152, 41.3f, 5.5f}, {160, 41.8f, 4.5f}, {170, 42.4f, 3.1f}, {176, 42.0f, 3.3f},
                               {180, 41.0f, 4.6f}, {184, 40.2f, 5.6f}, {186.4f, 39.9f, 5.2f}, {187.6f, 40.1f, 3.0f}};

inline constexpr Band headBands[] = {{Head, 0, 40}};
inline constexpr Band trunkBands[] = {{Neck, 0, 37}, {Shoulders, 37, 47}, {Chest, 47, 61}, {Torso, 61, 73}, {Waist, 73, 83}, {Hips, 83, 130}};
inline constexpr Band armBands[] = {{Arms, 0, 96}, {Hands, 96, 130}};
inline constexpr Band legBands[] = {{Legs, 0, 174}, {Feet, 174, 200}};

// The whole figure in a box, kept in proportion. `glow` per zone (0 to 1) is
// how far a part has turned from `base` to `lit`.
class Figure
{
public:
    std::array<F32, 11> glow{};
    LLColor4 base, lit;

    void light(U32 zones, F32 amount = 1.f)
    {
        for (size_t i = 0; i < glow.size(); ++i) glow[i] = (zones >> i) & 1u ? amount : 0.f;
    }
    static F32 scaleFor(const LLRect& box) { return llmin(F32(box.getWidth()) / 72.f, F32(box.getHeight()) / 186.f); }

    void draw(const LLRect& box) const
    {
        const F32 k = scaleFor(box);
        if (k <= 0.f) return;
        const F32 x = .5f * F32(box.mLeft + box.mRight) - 50.f * k, y = .5f * F32(box.mTop + box.mBottom) + 96.f * k;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        for (const bool mirror : {false, true})
        {
            piece(leg, legBands, x, y, k, mirror);
            piece(arm, armBands, x, y, k, mirror);
        }
        piece(trunk, trunkBands, x, y, k, false);
        piece(head, headBands, x, y, k, false);
    }

private:
    template<size_t N> LLColor4 tone(const Band (&bands)[N], F32 y) const
    {
        // Neighbouring parts melt into each other over a couple of units.
        F32 lit_ = 0.f, sum = 0.f;
        for (const auto& band : bands)
        {
            const F32 in = llclamp(llmin(y - band.from, band.to - y) / 2.4f + .5f, 0.f, 1.f);
            size_t i = 0;
            while (!((band.zone >> i) & 1u)) ++i;
            lit_ += in * glow[i];
            sum += in;
        }
        return AurexaProfileDraw::mix(base, lit, sum > 0.f ? lit_ / sum : 0.f);
    }

    template<size_t K, size_t N> void piece(const Knot (&knots)[K], const Band (&bands)[N], F32 ox, F32 oy, F32 k, bool mirror) const
    {
        // Catmull-Rom between the outline's knots, then a strip with soft edges.
        const auto sample = [&](S32 i, F32 t)
        {
            const auto& p0 = knots[size_t(llmax(0, i - 1))];
            const auto& p1 = knots[size_t(i)];
            const auto& p2 = knots[size_t(llmin(S32(K) - 1, i + 1))];
            const auto& p3 = knots[size_t(llmin(S32(K) - 1, i + 2))];
            const auto curve = [t](F32 a, F32 b, F32 c, F32 d)
            {
                return .5f * (2.f * b + (c - a) * t + (2.f * a - 5.f * b + 4.f * c - d) * t * t + (3.f * b - a - 3.f * c + d) * t * t * t);
            };
            return Knot{p1.y + (p2.y - p1.y) * t, curve(p0.x, p1.x, p2.x, p3.x), llmax(.1f, curve(p0.half, p1.half, p2.half, p3.half))};
        };
        const S32 steps = llclamp(S32(std::ceil(k * 2.2f)), 2, 8);
        const F32 feather = .8f;
        struct Edge { F32 l, r, y; LLColor4 tone; };
        Edge last{};
        bool have = false;
        gGL.begin(LLRender::TRIANGLES);
        const auto put = [](F32 x, F32 y, const LLColor4& c, F32 a) { gGL.color4f(c.mV[0], c.mV[1], c.mV[2], c.mV[3] * a); gGL.vertex2f(x, y); };
        const auto quad = [&](F32 x0, F32 x1, F32 x2, F32 x3, F32 y0, F32 y1, const LLColor4& a, const LLColor4& b, const LLColor4& c,
            const LLColor4& d, F32 left, F32 right)
        {
            put(x0, y0, a, left); put(x2, y1, c, left); put(x3, y1, d, right);
            put(x0, y0, a, left); put(x3, y1, d, right); put(x1, y0, b, right);
        };
        // Light falls from the upper left, so the figure has some roundness.
        const auto shade = [](const LLColor4& c, F32 by) { return LLColor4(llclamp(c.mV[0] * by, 0.f, 1.f), llclamp(c.mV[1] * by, 0.f, 1.f), llclamp(c.mV[2] * by, 0.f, 1.f), c.mV[3]); };
        for (S32 i = 0; i + 1 < S32(K); ++i)
            for (S32 s = i == 0 ? 0 : 1; s <= steps; ++s)
            {
                const Knot at = sample(i, F32(s) / F32(steps));
                const F32 middle = mirror ? 100.f - at.x : at.x;
                const Edge edge{ox + (middle - at.half) * k, ox + (middle + at.half) * k, oy - at.y * k, tone(bands, at.y)};
                if (have)
                {
                    const auto al = shade(last.tone, 1.1f), ar = shade(last.tone, .86f), bl = shade(edge.tone, 1.1f), br = shade(edge.tone, .86f);
                    quad(last.l, last.r, edge.l, edge.r, last.y, edge.y, al, ar, bl, br, 1.f, 1.f);
                    quad(last.l - feather, last.l, edge.l - feather, edge.l, last.y, edge.y, al, al, bl, bl, 0.f, 1.f);
                    quad(last.r, last.r + feather, edge.r, edge.r + feather, last.y, edge.y, ar, ar, br, br, 1.f, 0.f);
                }
                last = edge;
                have = true;
            }
        gGL.end();
    }
};

// A small badge: grey figure, the given parts in the accent.
inline void badge(const LLRect& box, U32 zones, const LLColor4& base, const LLColor4& lit)
{
    Figure figure;
    figure.base = base;
    figure.lit = lit;
    figure.light(zones);
    figure.draw(box);
}

// "Head and upper body": what the zones cover, in plain words.
inline std::string words(U32 zones)
{
    const bool top = (zones & (Chest | Torso | Shoulders)) != 0, low = (zones & Legs) != 0, face = (zones & Head) != 0;
    if (face && top && low) return "whole body";
    if (top && low) return "upper and lower body";
    if (face && top) return "head and upper body";
    if (face && low) return "head and lower body";
    if (top) return (zones & Arms) ? "upper body and arms" : "upper body";
    if (low) return (zones & Feet) && (zones & Hips) ? "lower body" : (zones & Feet) ? "lower legs and feet" : "hips and legs";
    if (face) return "head";
    if (zones & Hips) return "hips";
    if (zones & Feet) return "feet";
    if (zones & Hands) return "hands";
    if (zones & Arms) return "arms";
    return "body";
}
}
