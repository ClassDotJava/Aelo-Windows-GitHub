/** When the invitation to the shop may show, and how it moves. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure, so it is tested without the viewer. The same times and curves are in
 * design/shop-invite-2026/mockup.html. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloShopInvitePolicy
{
// It asks at most three times ever, a week apart, and never again once
// "Don't show this again" is ticked.
inline constexpr int Most = 3;
inline constexpr double Rest = 7. * 24. * 3600.;
// Seconds of ordinary play before it comes in, and for someone new, who gets
// the beginner tour's invitation first.
inline constexpr double Settle = 45., SettleNew = 300.;
// It leaves by itself after this long without the pointer on it.
inline constexpr float Stay = 45.f;

struct Memory { int shown = 0; double next = 0.; bool off = false; };

inline bool due(const Memory& m, double now)
{
    // A clock set back a long way must not silence it for good.
    return !m.off && m.shown < Most && (now >= m.next || m.next - now > Rest);
}
inline void arrived(Memory& m, double now) { ++m.shown; m.next = now + Rest; }

inline float clamp01(float t) { return std::min(std::max(t, 0.f), 1.f); }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float part(float t, float from, float take) { return clamp01((t - from) / take); }
inline float out(float t) { t = 1.f - clamp01(t); return 1.f - t * t * t; }
inline float both(float t) { t = clamp01(t); return t < .5f ? 4.f * t * t * t : 1.f - std::pow(2.f - 2.f * t, 3.f) / 2.f; }
// Goes a little past its end, then settles on it.
inline float back(float t, float past) { if (t <= 0.f) return 0.f; t = clamp01(t) - 1.f; return 1.f + (past + 1.f) * t * t * t + past * t * t; }

// Which set it wears, and how long it has worn it. The first change is five
// seconds after the first ring lands.
inline constexpr float Turn = 5.f, FirstRing = 1.75f, Gone = .62f;
struct Wearing { int set = 0; float into = 0.f; bool first = true; };
inline Wearing wearing(float age)
{
    const float lived = std::max(0.f, age - FirstRing);
    const int turn = int(lived / Turn);
    return {turn, lived - float(turn) * Turn, turn == 0};
}

// The frame of it: a round bubble at the edge that unfolds into the card.
struct Frame { float push = 0.f, open = 1.f, hop = 0.f, inside = 1.f, show = 1.f; };
inline Frame frame(float age, float leaving, bool calm)
{
    Frame f;
    if (calm)
    {
        f.show = leaving < 0.f ? part(age, 0.f, .2f) : 1.f - part(leaving, 0.f, .2f);
        return f;
    }
    const float away = leaving < 0.f ? 0.f : part(leaving, .34f, .26f), fold = leaving < 0.f ? 0.f : both(part(leaving, .06f, .3f));
    const float hop = part(age, .55f, .8f);
    f.push = (1.f - back(part(age, 0.f, .6f), 1.4f)) * 110.f + away * away * 120.f;
    f.open = std::max(0.f, back(part(age, 1.35f, .5f), 1.1f)) * (1.f - fold);
    f.hop = std::abs(std::sin(hop * 6.2831853f)) * 7.f * (1.f - hop);
    f.inside = part(f.open, .45f, .4f);
    return f;
}
}
