/** Fly cam: whoever is in the middle of the view is kept sharp, and what is behind them blurs.
 *  SPDX-License-Identifier: LGPL-2.1-only
 *
 * Plain C++, so it can be tested without the viewer: who counts as the
 * subject, how the focus travels to them, and how far the lens opens. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloFlycamFocus
{
constexpr float kReach = 40.f;  // farther away than this, no lens sets anyone apart
constexpr float kShut = 512.f;  // so small an opening that everything is sharp

// How far off the middle someone may be and still be the subject, in radians.
// Whoever is in focus already is given more room, so the focus does not
// flutter at the edge; and someone close fills more of the view.
inline float room(float fov, float away, bool held)
{
    return std::clamp(fov, .05f, 3.f) * .5f * (held ? .62f : .38f) + std::atan2(.4f, std::fmax(away, .3f));
}

// Lower is a better subject; below zero is nobody to focus on. `off` is the
// angle from the middle of the view and `away` the distance along it.
inline float mark(float off, float away, float fov, bool held)
{
    if (!std::isfinite(off) || !std::isfinite(away) || !std::isfinite(fov)) return -1.f;
    if (away < .3f || away > kReach * (held ? 1.15f : 1.f)) return -1.f;
    const float most = room(fov, away, held);
    if (off < 0.f || off > most) return -1.f;
    // Nearer the middle wins, then nearer the lens; and it takes a clearly better one to take the focus away.
    return off / most + .5f * away / kReach + (held ? 0.f : .25f);
}

// Focus travels the way a lens ring does, in dioptres: the same turn close up or far off.
inline float pull(float from, float to, float dt, float seconds)
{
    to = std::isfinite(to) ? std::clamp(to, .1f, 1000.f) : 4.f;
    from = std::isfinite(from) ? std::clamp(from, .1f, 1000.f) : to;
    if (!std::isfinite(dt) || dt <= 0.f) return from;
    const float t = seconds <= .001f ? 1.f : 1.f - std::exp(-std::fmin(dt, .25f) / seconds);
    const float a = 1.f / from, b = 1.f / to;
    return 1.f / (a + (b - a) * t);
}

// The opening for a portrait: from f/5.6 (a little blur) to f/1.2 (a lot).
inline float portrait(float strength)
{
    return 5.6f * std::pow(1.2f / 5.6f, std::isfinite(strength) ? std::clamp(strength, 0.f, 1.f) : .7f);
}

// The opening the lens has now. `open` runs from 0 (nobody in focus) to 1
// (someone is). With depth of field on by your own choice it starts from your
// opening and never blurs less than you asked; without, it starts shut.
inline float opened(float yours, bool yoursOn, float open, float strength)
{
    const float from = yoursOn && std::isfinite(yours) ? std::clamp(yours, .5f, kShut) : kShut;
    const float to = std::fmin(from, portrait(strength));
    float t = std::isfinite(open) ? std::clamp(open, 0.f, 1.f) : 0.f;
    t = t * t * (3.f - 2.f * t);
    return from * std::pow(to / from, t);
}
}
