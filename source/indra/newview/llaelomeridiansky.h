/** The sky that follows Meridian's watch, for you only.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llagent.h"
#include "llaurexarlv.h"
#include "llenvironment.h"
#include "llframetimer.h"
#include "llsettingsvo.h"
#include "llviewerregion.h"
#include <cmath>

// A preview above everybody's own environment. Your day cycle, the land's and
// an open sky editor are never written to: reset() leaves them as they were.
namespace AeloMeridianSky
{
namespace detail
{
using Env = LLEnvironment;
using Sky = LLSettingsSky::ptr_t;

struct Air { LLColor3 sun, ambient, horizon, clouds; F32 shadow, haze, moon, stars, probes; };
// Day, dusk, dawn and night, like the four paintings on the watch.
inline const Air& air(S32 i)
{
    static const Air list[] = {
        {{1.02f, 1.00f, .94f}, {.52f, .56f, .62f}, {.50f, .56f, .66f}, {.62f, .64f, .66f}, .22f, .48f, .45f, 0.f, .50f},
        {{1.34f, .80f, .44f}, {.42f, .34f, .32f}, {.84f, .50f, .40f}, {.76f, .50f, .37f}, .20f, .66f, .45f, 0.f, .40f},
        {{1.24f, .82f, .76f}, {.43f, .37f, .43f}, {.78f, .55f, .66f}, {.77f, .59f, .63f}, .22f, .60f, .45f, 0.f, .42f},
        {{.46f, .58f, .98f}, {.13f, .16f, .30f}, {.20f, .25f, .56f}, {.23f, .30f, .52f}, .30f, .40f, .86f, 360.f, .24f}};
    return list[i];
}
inline F32 ramp(F32 a, F32 b, F32 v) { v = llclamp((v - a) / (b - a), 0.f, 1.f); return v * v * (3.f - 2.f * v); }
}

inline F32 wrap(F32 h) { h = std::fmod(h, 24.f); return h < 0.f ? h + 24.f : h; }
// How much of each of the four there is at an hour.
inline void weights(F32 hour, F32 (&w)[4])
{
    using detail::ramp;
    const F32 h = wrap(hour);
    w[0] = w[1] = w[2] = w[3] = 0.f;
    if (h >= 6.25f && h < 12.5f) { w[0] = ramp(6.25f, 10.2f, h); w[2] = 1.f - w[0]; }
    else if (h >= 12.5f && h < 18.f) { w[1] = ramp(14.8f, 17.7f, h); w[0] = 1.f - w[1]; }
    else if (h >= 18.f && h < 23.25f) { w[3] = ramp(18.7f, 21.3f, h); w[1] = 1.f - w[3]; }
    else { w[2] = ramp(28.2f, 30.25f, h < 12.f ? h + 24.f : h); w[3] = 1.f - w[2]; }
}
inline bool night(F32 hour) { const F32 h = wrap(hour); return h < 6.f || h >= 18.9f; }
// How far the sun, or after dusk the moon, has come on its way, from 0 to 1.
inline F32 course(F32 hour) { const F32 h = wrap(hour); return night(h) ? std::fmod(h + 24.f - 18.9f, 24.f) / 11.1f : (h - 6.f) / 12.9f; }

namespace detail
{
// The sun and the moon cross the sky in front of you, from your left to your
// right, wherever you looked when you took hold of the watch.
inline LLQuaternion towards(F32 heading, F32 across, F32 up)
{
    const F32 a = heading - across;
    LLQuaternion turn;
    turn.shortestArc(LLVector3::x_axis, LLVector3(std::cos(a) * std::cos(up), std::sin(a) * std::cos(up), std::sin(up)));
    return turn;
}
inline void paint(LLSettingsSky& sky, F32 hour, F32 heading)
{
    F32 w[4];
    weights(hour, w);
    const auto sum = [&](auto of) { return of(air(0)) * w[0] + of(air(1)) * w[1] + of(air(2)) * w[2] + of(air(3)) * w[3]; };
    sky.setSunlightColor(sum([](const Air& a) { return a.sun; }));
    sky.setAmbientColor(sum([](const Air& a) { return a.ambient; }));
    sky.setBlueHorizon(sum([](const Air& a) { return a.horizon; }));
    sky.setCloudColor(sum([](const Air& a) { return a.clouds; }));
    sky.setCloudShadow(sum([](const Air& a) { return a.shadow; }));
    sky.setHazeDensity(sum([](const Air& a) { return a.haze; }));
    sky.setMoonBrightness(sum([](const Air& a) { return a.moon; }));
    sky.setStarBrightness(sum([](const Air& a) { return a.stars; }));
    sky.setReflectionProbeAmbiance(sum([](const Air& a) { return a.probes; }));
    // One of the two is always up: nothing goes dark when they change over.
    constexpr F32 wide = 62.f * DEG_TO_RAD, high = 25.f * DEG_TO_RAD;
    const F32 c = course(hour), arc = std::sin(F_PI * c);
    const F32 seen = (2.f * c - 1.f) * wide, up = .006f + high * arc, behind = wide + (F_TWO_PI - 2.f * wide) * c, down = -.02f - .5f * arc;
    const bool dark = night(hour);
    sky.setSunRotation(dark ? towards(heading, behind, down) : towards(heading, seen, up));
    sky.setMoonRotation(dark ? towards(heading, seen, up) : towards(heading, behind, down));
}

struct Preview
{
    LLUUID session, region;
    Env::EnvSelection_t previous = Env::ENV_LOCAL;
    Sky sky, before;
    LLSettingsWater::ptr_t water;
    F32 hour = 0.f;     // the land's own, when this began
    F64 next = 0.;
    bool ours(Env& env) const
    {
        const auto pair = env.getEnvironmentFixed(Env::ENV_EDIT);
        return sky && pair.first == sky && pair.second == water;
    }
};
inline Preview live;
}

inline bool active() { return bool(detail::live.sky); }
// The hour of the sky underneath, as the sun stands there.
inline F32 underneath() { return detail::live.hour; }

inline void reset(bool slowly = false)
{
    using namespace detail;
    if (!active()) return;
    const Preview was = live;
    live = Preview{};
    if (!Env::instanceExists() || was.session != gAgent.getSessionID()) return;
    auto& env = Env::instance();
    if (!was.ours(env)) return;
    env.clearEnvironment(Env::ENV_EDIT);
    if (env.getSelectedEnvironment() == Env::ENV_EDIT)
        env.setSelectedEnvironment(was.previous, slowly ? Env::TRANSITION_FAST : Env::TRANSITION_INSTANT);
}

// Every frame. Another region, a sky editor or a restriction ends it.
inline void update()
{
    using namespace detail;
    if (!active()) return;
    const auto* region = gAgent.getRegion();
    if (!region || live.session != gAgent.getSessionID() || live.region != region->getRegionID() || !Env::instanceExists()) { reset(); return; }
    const F64 now = LLFrameTimer::getElapsedSeconds().value();
    if (now < live.next) return;
    live.next = now + .2;
    auto& env = Env::instance();
    if (env.getSelectedEnvironment() != Env::ENV_EDIT || !live.ours(env) || AurexaRLV::blocked("setenv")) reset();
}

// The sky at an hour. before: how much of the sky you came from is still there.
inline bool set(F32 hour, F32 heading, F32 landHour, F32 before = 0.f)
{
    using namespace detail;
    update();
    if (!std::isfinite(hour) || !std::isfinite(heading) || !gAgent.getRegion() || !Env::instanceExists() || AurexaRLV::blocked("setenv")) return false;
    auto& env = Env::instance();
    const auto selected = env.getSelectedEnvironment();
    const bool start = !active();
    if (start)
    {
        if (selected < Env::ENV_LOCAL || selected > Env::ENV_DEFAULT || env.hasEnvironment(Env::ENV_EDIT)) return false;
        const auto water = env.getCurrentWater();
        const auto current = env.getCurrentSky();
        auto sky = LLSettingsVOSky::buildDefaultSky();
        if (!water || !sky) return false;
        live.session = gAgent.getSessionID();
        live.region = gAgent.getRegion()->getRegionID();
        live.previous = selected;
        live.sky = sky;
        live.water = water->buildClone();
        live.hour = landHour;
        if (current) live.before = current->buildClone();
        if (!live.water) { live = Preview{}; return false; }
    }
    else if (selected != Env::ENV_EDIT || !live.ours(env)) { reset(); return false; }
    paint(*live.sky, hour, heading);
    if (before > .002f && live.before)
    {
        LLSettingsBase::ptr_t from = live.before;
        live.sky->blend(from, F64(llmin(before, 1.f)));
    }
    live.sky->update();
    if (start)
    {
        env.setEnvironment(Env::ENV_EDIT, live.sky, live.water);
        if (!live.ours(env)) { live = Preview{}; return false; }
        env.setSelectedEnvironment(Env::ENV_EDIT, Env::TRANSITION_INSTANT);
    }
    else env.updateEnvironment(Env::TRANSITION_INSTANT, true);
    return true;
}
}
