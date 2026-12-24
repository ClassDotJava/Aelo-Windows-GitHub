// SPDX-License-Identifier: LGPL-2.1-only
// The loading ring's timing and shapes: where the rings are at a moment, when
// they glitch, and how the avatar appears when they break. Plain maths with no
// viewer types, so it can be checked on its own against the approved mockup
// (design/avatar-loading-2026/index.html, the functions path and moment).
// Lengths are in the mockup figure's metres: a body FIGURE_HEIGHT tall that
// stands at the origin and faces +X.
#pragma once

#include <algorithm>
#include <cmath>

namespace AeloLoadingRingPolicy
{
constexpr float MIDDLE = 1.16f;         // height the avatar appears from
constexpr float FIGURE_HEIGHT = 2.073f; // top of the mockup figure's head
constexpr float CENTRE_Y = -.045f;      // where the mockup figure's middle is
constexpr double GATHER = .55;          // seconds from "loaded" to the break
constexpr double EARLIEST = 1.30;       // the ring is never over sooner than this
constexpr double AFTER = 2.4;           // the pieces last this long after the break
constexpr double STILL = 3.0;           // the moment shown when motion is reduced
constexpr double NEVER = 1e9;           // break time while the avatar is still loading
constexpr float SHOWN = 1.2f;           // reveal past this: the whole avatar is there
constexpr int MAX_RINGS = 5;
constexpr int MAX_CUTS = 7;

enum class Style { One, Crossed, Stacked };

struct Colours
{
    float glow[3], second[3], split[2][3];
};

// 0 Aelo, 1 Lime, 2 Ice, 3 Ember, 4 Rose.
inline const Colours& colours(int which)
{
    static const Colours all[] = {
        {{.27f, .30f, 1.0f}, {1.0f, .30f, .62f}, {{.10f, .85f, 1.0f}, {1.0f, .12f, .55f}}},
        {{.16f, 1.0f, .20f}, {.72f, 1.0f, .10f}, {{.05f, 1.0f, .75f}, {1.0f, .85f, .05f}}},
        {{.10f, .66f, 1.0f}, {.55f, .95f, 1.0f}, {{.05f, 1.0f, .85f}, {.45f, .25f, 1.0f}}},
        {{1.0f, .38f, .07f}, {1.0f, .12f, .08f}, {{1.0f, .80f, .10f}, {1.0f, .08f, .35f}}},
        {{1.0f, .15f, .46f}, {1.0f, .48f, .20f}, {{.55f, .30f, 1.0f}, {1.0f, .55f, .10f}}},
    };
    return all[which >= 0 && which < 5 ? which : 0];
}

// A colour of the user's own: the same family of four, built round it.
inline Colours coloursFrom(float r, float g, float b)
{
    const float top = std::max(std::max(r, g), std::max(b, .001f));
    const float c[3] = {r / top, g / top, b / top};
    Colours out{};
    for (int i = 0; i < 3; ++i)
    {
        const float next = c[(i + 1) % 3], last = c[(i + 2) % 3];
        out.glow[i] = std::max(c[i] * c[i], .07f);
        out.second[i] = std::min(1.f, .55f * c[i] + .45f * last + .08f);
        out.split[0][i] = std::min(1.f, .35f * c[i] + .65f * next + .05f);
        out.split[1][i] = std::min(1.f, .35f * c[i] + .65f * last + .05f);
    }
    return out;
}

struct Ring
{
    float c[3];             // centre
    float radius;
    float n[3], u[3], v[3]; // its axis, and two directions in its plane
    float head;             // where its bright head is, radians
    float spin;             // which way the head runs: 1 or -1
    float k;                // strength
    bool echo;              // one of the two that run up and down the body at the break
};

struct Moment
{
    double t = 0.;
    float burst = 0.f, seed = 1.f; // a glitch: how strong, and which shapes
    float broken = -1.f;           // seconds since the break, below 0 before it
    float cuts[MAX_CUTS * 3] = {}; // slices pushed aside: from, to, how far
    int slabs = 1;                 // the body and its slices
    int main = 0, count = 0;       // rings before the echoes, and all of them
    Ring rings[MAX_RINGS] = {};
    float reveal = -1.f;           // how far the avatar has appeared from MIDDLE
    float lamp = 1.f;              // how much the rings light what is near
    float dust = 1.f;
    float up = 9.f;                // the glass is drawn from the feet to here
    float drawn = 0.f;             // how much of the ring is drawn
    float go = 0.f;                // how fast it climbs or falls
    float wave = 0.f;              // the ripple on the ground
    float early = 0.f;             // share of slices of the real avatar that flash before the break
    float edge = 0.f;              // how bright the edge it appears from is
};

inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline double clamp01(double x) { return std::min(1., std::max(0., x)); }
inline double smooth(double x) { x = clamp01(x); return x * x * (3. - 2. * x); }
inline double hash(double n) { const double s = std::sin(n * 127.1) * 43758.5453; return s - std::floor(s); }

// When the ring breaks, for an avatar that was loaded at a time on its own clock.
inline double breakTime(double loadedAt) { return std::max(loadedAt + GATHER, EARLIEST); }
inline bool finished(double t, double breakAt) { return t >= breakAt + AFTER; }

inline double rise(double t) { return mix(.03, 1.92, smooth((t - .12) / 1.23)); }
inline double gather(double t, double breakAt) { return smooth((t - breakAt + .55) / .5); }

// The height of the single ring: up from the feet, then up and down the body,
// then to the middle just before it breaks.
inline double path(double t, double breakAt)
{
    const double pi = 3.14159265358979323846;
    const double z = t < 1.35 ? rise(t) : 1.08 + .84 * std::cos((t - 1.35) * pi * 2. / 2.7);
    return mix(z, MIDDLE, gather(t, breakAt));
}

namespace detail
{
inline void unit(float* a)
{
    const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    const float k = l > 0.f ? 1.f / l : 1.f;
    a[0] *= k; a[1] *= k; a[2] *= k;
}
inline void cross(const float* a, const float* b, float* out)
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}
inline void add(Moment& m, double z, double tilt, double turn, double radius, float dir, double k, double seed,
                double spin, double grip)
{
    if (m.count >= MAX_RINGS) return;
    Ring& r = m.rings[m.count++];
    r.n[0] = float(std::sin(tilt) * std::cos(turn));
    r.n[1] = float(std::sin(tilt) * std::sin(turn));
    r.n[2] = float(std::cos(tilt));
    unit(r.n);
    const float side[3] = {0.f, 1.f, 0.f};
    cross(side, r.n, r.u);
    unit(r.u);
    cross(r.n, r.u, r.v);
    r.c[0] = 0.f; r.c[1] = CENTRE_Y; r.c[2] = float(z);
    r.radius = float(radius * (1. - .10 * grip * (m.broken < 0.f ? 1. : 0.)));
    r.head = float(spin * dir * (.92 + .12 * seed) + seed * 2.1);
    r.spin = dir;
    r.k = float(k);
    r.echo = false;
}
}

// Everything about one moment. t: seconds since this avatar's ring began.
// breakAt: when it breaks on that clock, NEVER while it is still loading.
// still: reduced motion. facing: the direction to the eye, radians round the body.
inline Moment moment(double t, double breakAt, bool still, double facing, Style style)
{
    const double pi = 3.14159265358979323846;
    Moment m;
    m.t = t;
    m.broken = t >= breakAt ? float(t - breakAt) : -1.f;

    // Glitches: five in 3.75 seconds, over and over, and one as it breaks.
    if (!still)
    {
        static const double pattern[5][2] = {{1.55, .15}, {2.32, .23}, {3.18, .13}, {3.86, .25}, {4.62, .17}};
        const auto strike = [&](double at, double length)
        {
            if (t < at || t >= at + length) return;
            const double n = std::floor((t - at) * 19.);
            m.burst = float(.55 + .45 * hash(at + n));
            m.seed = float(3. + std::floor(hash(at * 3. + n) * 900.));
        };
        if (t < breakAt)
        {
            const double round = std::floor((t - 1.55) / 3.75);
            for (double r = std::max(0., round - 1.); r <= std::max(0., round); r += 1.)
                for (const auto& one : pattern) strike(one[0] + r * 3.75, one[1]);
        }
        strike(breakAt - .10, .17);
    }

    // The slices that jump aside: at most one in every 27 cm, so they never overlap.
    if (m.burst > 0.f)
    {
        for (int i = 0; i < MAX_CUTS; ++i)
        {
            const auto r = [&](double k) { return hash(double(m.seed) * .37 + i * 3.1 + k * 11.3); };
            if (r(1.) > .30 + .55 * m.burst) continue;
            const double z = (i + .06 + .5 * r(2.)) * .27;
            float* cut = m.cuts + (m.slabs++ - 1) * 3;
            cut[0] = float(z);
            cut[1] = float(z + .012 + .10 * r(3.) * r(3.));
            cut[2] = float((r(4.) - .5) * .34 * m.burst);
        }
    }

    const double grip = smooth((t - breakAt + .16) / .14);
    const double start = smooth((t - .02) / .3);
    const double spin = t * 5.6 + smooth((t - breakAt + .5) / .5) * 2.4;
    const double flat = 1. - .6 * smooth((t - breakAt + .5) / .42);
    const double power = start * (1. + .75 * grip);
    const double closing = gather(t, breakAt);
    double first = rise(t); // the first ring's height before it gathers
    if (style == Style::Crossed)
    {
        detail::add(m, path(t, breakAt), .46, facing + .5 + t * .95, .60, 1.f, power * .85, 0., spin, grip);
        detail::add(m, path(t, breakAt), .46, facing + .5 + t * .95 + pi, .60, -1.f, power * .85, 1., spin, grip);
    }
    else if (style == Style::Stacked)
    {
        static const double radii[3] = {.575, .605, .55};
        for (int i = 0; i < 3; ++i)
        {
            const double swing = 1.08 + .80 * std::cos((t - 1.35) * pi * 2. / 3.6 + i * 1.18);
            double z;
            if (i && t < 1.75)
                z = mix(rise(std::min(t, 1.35)) * (1. - i * .30) + .02, swing, smooth((t - 1.35) / .4));
            else if (t < 1.35)
                z = rise(t) * (1. - i * .30) + .02;
            else
                z = 1.08 + .80 * std::cos((t - 1.35) * pi * 2. / 3.6 + i * 1.18) * 1.02;
            if (!i) first = z;
            z = mix(z, MIDDLE + (1 - i) * .20, closing);
            detail::add(m, z, .13 * flat, facing + .9 * std::sin(t * 1.1 + i * 2.1), radii[i], i % 2 ? -1.f : 1.f,
                        power * .72, double(i), spin, grip);
        }
    }
    else
    {
        // It leans towards whoever is looking, so it always reads as a ring.
        detail::add(m, path(t, breakAt), .185 * flat, facing + .95 * std::sin(t * 1.25), .575, 1.f, power, 0., spin, grip);
    }
    m.main = m.count;

    const double b = m.broken;
    if (b >= 0.)
    {
        m.reveal = float(1.24 * smooth(std::pow(clamp01(b / .62), .82)));
        m.lamp = float(std::exp(-b * 5.5) * (1. + .5 * std::exp(-b * 20.)));
        m.dust = float(1. - smooth((b - .2) / 1.3));
        m.wave = float(clamp01(b / .95));
    }
    if (b >= 0. && b < .8)
    {
        // Two faint rings run from the middle to the head and to the feet.
        for (int s = 1; s >= -1 && m.count < MAX_RINGS; s -= 2)
        {
            Ring& r = m.rings[m.count++];
            r.c[0] = 0.f; r.c[1] = CENTRE_Y;
            r.c[2] = float(std::min(2.14, std::max(.02, MIDDLE + s * double(m.reveal))));
            r.radius = .45f;
            r.n[0] = float(.0998 * std::cos(facing)); r.n[1] = float(.0998 * std::sin(facing)); r.n[2] = .995f;
            r.u[0] = float(std::sin(facing)); r.u[1] = float(-std::cos(facing)); r.u[2] = 0.f;
            r.v[0] = float(.995 * std::cos(facing)); r.v[1] = float(.995 * std::sin(facing)); r.v[2] = -.0998f;
            r.head = float(t * 9. * s);
            r.spin = float(s);
            r.k = float(.60 * smooth(b / .08) * (1. - smooth((b - .30) / .30)));
            r.echo = true;
        }
    }
    m.up = t < 1.35 ? float(first + .03) : 9.f;
    m.drawn = float(smooth((t - .02) / .42));
    m.go = b < 0. ? float(std::min(2., std::max(-2., (path(t + .02, breakAt) - path(t - .02, breakAt)) / .04 * .8))) : 0.f;
    m.early = t > breakAt - .12 && b < 0. ? .34f * m.burst : 0.f;
    m.edge = b >= 0. && b < 1.2 ? 1.f : m.burst;
    return m;
}

// How much light one ring throws on what is near it. day: 0 at night to 1 in daylight.
inline float lampOf(const Moment& m, const Ring& r, float day)
{
    return r.k * (r.echo ? .55f : m.lamp) * (1.f + .5f * day) * (m.main > 1 && !r.echo ? .8f : 1.f) * .50f;
}
}
