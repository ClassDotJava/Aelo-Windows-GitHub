/** Button-local motion for Aelo Premium. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace AeloKeyMotion
{
constexpr float pi = 3.14159265358979323846f;
constexpr float tau = 2.f * pi;
constexpr float sat(float x) { return std::clamp(x, 0.f, 1.f); }
constexpr float smooth(float x) { return sat(x) * sat(x) * (3.f - 2.f * sat(x)); }

struct Pose
{
    std::string_view id;
    float w, h, s, x, y;
    float hover, t, press, click, burst;
    bool hud;
    float hitX, hitY;
    bool held = false;
};

// Travel is in UI units, perpendicular to the tray. The painted face, its
// inset artwork and any live caption share one pivot. The hit box never moves.
struct Travel
{
    float offset = 0.f, scale = 1.f, shadow = 0.f;
    bool moving() const { return offset != 0.f || scale != 1.f; }
};

inline Travel travel(const Pose& p, float width, float height, float neighbor = 0.f)
{
    const float size = std::min(width,height);
    if (size < 10.f) return {};
    // A 65-unit painted key rises eight units. A neighbor follows two units
    // with no second gesture. Cap the reach on oversized docks and long tabs.
    const float rise = p.hud ? std::min(11.f,size*8.f/65.f) : std::min(1.8f,size*.065f);
    const float expansion = p.hud ? .085f : std::min(.032f,2.f/std::max(width,height));
    const float follow = sat(neighbor)*(1.f-p.hover);
    const float rest = p.hover+.25f*follow;
    const float zoom = expansion*(p.hover+.14f*follow);
    // The preview's eased 425 ms release reaches its two extremes at 61
    // and 121 ms. Preserve a full downstroke even for a sub-frame tap.
    const float seconds = .53f*p.click;
    if (p.hud && !p.held && p.burst>0.f && seconds<.425f)
    {
        const auto spring = [&](float down,float peak,float dip,float end)
        {
            if (seconds<.061f) return down+(peak-down)*smooth(seconds/.061f);
            if (seconds<.121f) return peak+(dip-peak)*smooth((seconds-.061f)/.060f);
            return dip+(end-dip)*smooth((seconds-.121f)/.304f);
        };
        const float lift = spring(-.25f,.5f+.875f*p.hover,p.hover-.125f,rest);
        return {rise*lift, 1.f+spring(-.06f,.06f,0.f,zoom), sat(lift)};
    }
    const float lift = rest*(1.f-p.press);
    const float kick = !p.hud && !p.held ? p.burst*smooth(seconds/.12f)*(1.f-smooth((seconds-.12f)/.175f)) : 0.f;
    return {rise*lift - p.press*(p.hud ? rise*.25f : 1.f),
            1.f+zoom*(1.f-p.press)-p.press*(p.hud ? .06f : expansion)+expansion*kick, sat(lift)};
}

// Keep fine lettering and glyphs readable during bright accents.
inline float opacity(const Pose& pose, float x, float y, float coverage)
{
    const float dx = std::min(x,pose.w-x), dy = std::min(y,pose.h-y);
    const float centre = smooth((std::min(dx,dy)/pose.s-.15f)*6.f);
    return sat(coverage)*(1.f-centre*(pose.hud ? .54f : .32f));
}

// Only live gestures need storage. Owner tokens are compared, never
// dereferenced. Forget them on destruction so a new button starts clean.
class Tracks
{
    struct Track
    {
        const void* owner = nullptr;
        const void* theme = nullptr;
        double start = 0., last = 0., released = -1.;
        float heat = 0.f, pressure = 0.f;
        float u = .5f, v = .5f;
        float hitU = .5f, hitV = .5f;
    };
    std::array<Track, 24> slots{};

    Track* lookup(const void* owner)
    {
        for (auto& slot : slots)
            if (slot.owner == owner) return &slot;
        return nullptr;
    }

    Track& start(const void* owner, const void* theme, double now)
    {
        Track* oldest = &slots.front();
        for (auto& slot : slots)
        {
            if (!slot.owner) { oldest = &slot; break; }
            if (slot.last < oldest->last) oldest = &slot;
        }
        *oldest = {owner, theme, now, now};
        return *oldest;
    }

public:
    bool pending(const void* owner) { return lookup(owner) != nullptr; }

    void forget(const void* owner)
    {
        if (auto* slot = lookup(owner)) *slot = {};
    }

    void release(const void* owner, const void* theme, double now, float u, float v)
    {
        auto* slot = lookup(owner);
        if (!slot) slot = &start(owner, theme, now);
        if (slot->theme != theme || now - slot->last > .35)
            *slot = {owner, theme, now, now};
        slot->released = now;
        slot->hitU = slot->u = sat(u);
        slot->hitV = slot->v = sat(v);
        slot->last = now;
        // A tap can begin and end between two frames. Give even that tap
        // a short pressure envelope while preserving an ongoing hover.
        slot->pressure = std::max(slot->pressure, .65f);
    }

    // x and y use the painted face, top left origin. A click uses the
    // pointer's last position as the button fades after a rapid exit.
    bool sample(const void* owner, const void* theme, std::string_view id, double now,
                bool over, bool held, bool hud, float w, float h, float x, float y,
                float intensity, Pose& out)
    {
        auto* slot = lookup(owner);
        if (slot && (slot->theme != theme || now - slot->last > .35 || now < slot->last))
        {
            *slot = {};
            slot = nullptr;
        }
        if (!slot && !over && !held) return false;
        auto& a = slot ? *slot : start(owner, theme, now);
        const float dt = float(now - a.last);
        a.last = now;
        const float phase = a.released < 0. ? 1.f : sat(float(now - a.released) / .53f);
        if (over || held)
        {
            a.u = sat(x / w);
            a.v = sat(y / h);
        }
        // Absolute times keep the spring and release lengths independent
        // of the frame rate. Preserve partial fades during a fast reversal.
        a.heat = sat(a.heat + dt * (over || held ? 6.8f : -5.8f));
        a.pressure = sat(a.pressure + dt * (held ? 12.f : -7.8f));
        if (!over && !held && a.heat == 0.f && a.pressure == 0.f && phase >= 1.f)
        {
            a = {};
            return false;
        }
        out = { id, w, h, std::min(w,h), a.u*w, a.v*h,
                smooth(a.heat), float(now-a.start), smooth(a.pressure),
                phase, (1.f-smooth(phase))*intensity, hud, a.hitU*w, a.hitV*h, held };
        return true;
    }
};

#include "llaeloateliergestures.inc"
#include "llaeloillustratedgestures.inc"
#include "llaelocraftedgestures.inc"

template<class Canvas>
inline void paint(Canvas& c, const Pose& p)
{
    atelierGestures(c, p);
    illustratedGestures(c, p);
    craftedGestures(c, p);
}
}
