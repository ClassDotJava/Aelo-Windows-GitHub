/** Local EEP crossfader and per-account scene cues for Frequency.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloweather.h"
#include "llagent.h"
#include "llaurexarlv.h"
#include "llenvironment.h"
#include "llframetimer.h"
#include "llsdutil.h"
#include "llsettingsvo.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include <array>
#include <cmath>
#include <string_view>

namespace AeloFrequencyScene
{
namespace detail
{
using Env = LLEnvironment;
using Sky = LLSettingsSky::ptr_t;
inline constexpr const char* saved = "AeloFrequencySkies";
inline constexpr const char* weatherKeys[] = {
    "AeloWeatherRain", "AeloWeatherSnow", "AeloWeatherFog", "AeloWeatherWetness",
    "AeloWeatherWindStrength", "AeloWeatherGusts", "AeloWeatherClouds", "AeloWeatherStorm", "AeloWeatherEnabled"
};
// 0 means the sliders decide. Weather that runs by itself has to wait while
// a scene is being mixed, and carries on when the mix ends.
inline constexpr const char* weatherMode = "AeloWeatherMode";

inline LLSD weather()
{
    LLSD values = LLSD::emptyMap();
    for (const auto* key : weatherKeys)
        values[key] = gSavedSettings.getControl(key)->getValue();
    return values;
}

// Leave shelter, speed and wind direction alone. These are personal controls
// even when the two cues have very different precipitation and cloud cover.
inline LLSD forecast(bool night)
{
    LLSD values = LLSD::emptyMap();
    values["AeloWeatherRain"] = night ? .56 : 0.;
    values["AeloWeatherSnow"] = 0.;
    values["AeloWeatherFog"] = night ? .13 : 0.;
    values["AeloWeatherWetness"] = night ? .63 : 0.;
    values["AeloWeatherWindStrength"] = night ? .34 : .05;
    values["AeloWeatherGusts"] = night ? .28 : .15;
    values["AeloWeatherClouds"] = night ? .9 : 0.;
    values["AeloWeatherStorm"] = 0.;
    values["AeloWeatherEnabled"] = night;
    return values;
}

// Scenes saved before there were clouds: rain and snow bring their own.
inline LLSD withClouds(LLSD values)
{
    if (!values.isMap()) return values;
    if (!values.has("AeloWeatherClouds"))
        values["AeloWeatherClouds"] = values["AeloWeatherRain"].asReal() + values["AeloWeatherSnow"].asReal() > .01 ? .88 : 0.;
    if (!values.has("AeloWeatherStorm")) values["AeloWeatherStorm"] = 0.;
    return values;
}

inline bool validWeather(const LLSD& values)
{
    if (!values.isMap() || !values["AeloWeatherEnabled"].isBoolean()) return false;
    for (const auto* key : weatherKeys)
    {
        if (std::string_view(key) == "AeloWeatherEnabled") continue;
        const auto& v = values[key];
        if (!v.isReal() || !std::isfinite(v.asReal()) || v.asReal() < 0. || v.asReal() > 1.) return false;
    }
    return true;
}

// The default pair is available offline. Both rotations follow the same
// meridian, so EEP slerp carries the sun below the horizon as the moon rises.
inline Sky studioSky(bool night)
{
    auto sky = LLSettingsVOSky::buildDefaultSky();
    if (!sky) return {};
    const F32 elevation = night ? -.68f : .19f;
    const LLVector3 sun(.6f * std::cos(elevation), .8f * std::cos(elevation), std::sin(elevation));
    LLQuaternion rotation;
    rotation.shortestArc(LLVector3::x_axis, sun);
    sky->setSunRotation(rotation);
    rotation.shortestArc(LLVector3::x_axis, -sun);
    sky->setMoonRotation(rotation);
    sky->setName(night ? "Midnight" : "Golden hour");
    sky->setSunlightColor(night ? LLColor3(.46f, .57f, .98f) : LLColor3(1.28f, .87f, .55f));
    sky->setAmbientColor(night ? LLColor3(.12f, .15f, .28f) : LLColor3(.41f, .35f, .31f));
    sky->setBlueHorizon(night ? LLColor3(.22f, .24f, .57f) : LLColor3(.82f, .55f, .47f));
    sky->setCloudColor(night ? LLColor3(.24f, .29f, .52f) : LLColor3(.71f, .54f, .42f));
    sky->setCloudShadow(night ? .42f : .18f);
    sky->setHazeDensity(night ? .42f : .62f);
    sky->setMoonBrightness(night ? .83f : .45f);
    sky->setStarBrightness(night ? 310.f : 0.f);
    sky->setReflectionProbeAmbiance(night ? .23f : .42f);
    sky->update();
    return sky;
}

inline bool recordable(const Sky& sky)
{
    return sky && !(sky->getFlags() &
        (LLSettingsBase::FLAG_NOCOPY | LLSettingsBase::FLAG_NOMOD | LLSettingsBase::FLAG_NOSAVE));
}

struct Cue
{
    Sky sky;
    LLSD weather;
    bool captured = false;
};

inline Cue readCue(const LLSD& entry, bool night)
{
    const LLSD air = withClouds(entry["weather"]);
    if (entry.isMap() && validWeather(air) && entry["sky"].isMap() &&
        entry["sky"][LLSettingsBase::SETTING_TYPE].asString() == "sky")
    {
        auto settings = llsd_clone(entry["sky"]);
        auto checks = LLSettingsSky::validationList();
        if (LLSettingsBase::settingValidation(settings, checks)["success"].asBoolean())
        {
            auto sky = LLSettingsVOSky::buildSky(settings);
            if (recordable(sky)) return {sky, air, true};
        }
    }
    return {studioSky(night), forecast(night), false};
}

struct Deck
{
    LLUUID session;
    std::array<Cue, 2> cues;
    F32 position = .77f;
};
inline Deck deck;

// ENV_EDIT is a transient preview above personal EEP. Never replace the
// resident's actual day cycle, its running water track or a live sky editor.
struct Preview
{
    LLUUID region;
    Env::EnvSelection_t previous = Env::ENV_LOCAL;
    Sky sky;
    Sky startingSky;
    LLSettingsWater::ptr_t water;
    LLSD before, written;
    S32 mode = 0;
    F64 nextCheck = 0.;

    bool ownsLayer(Env& env) const
    {
        if (!sky) return false;
        const auto pair = env.getEnvironmentFixed(Env::ENV_EDIT);
        return pair.first == sky && pair.second == water;
    }

    void fadeWeather(F32 amount, F32 startingWeight)
    {
        const auto& a = deck.cues[0].weather;
        const auto& b = deck.cues[1].weather;
        const bool onA = a["AeloWeatherEnabled"].asBoolean();
        const bool onB = b["AeloWeatherEnabled"].asBoolean();
        const bool wasOn = before["AeloWeatherEnabled"].asBoolean();
        for (const auto* key : weatherKeys)
        {
            // An edit in Weather Studio takes priority over the fader.
            if (!written.has(key)) continue;
            auto control = gSavedSettings.getControl(key);
            if (!llsd_equals(control->getValue(), written[key]))
            {
                written.erase(key);
                continue;
            }
            LLSD target;
            if (std::string_view(key) == "AeloWeatherEnabled")
                target = (wasOn && startingWeight > 0.f) ||
                    (startingWeight < 1.f && ((onA && amount < 1.f) || (onB && amount > 0.f)));
            else
            {
                const F64 first = onA ? a[key].asReal() : 0.;
                const F64 last = onB ? b[key].asReal() : 0.;
                const F64 mix = first + (last - first) * amount;
                target = mix + ((wasOn ? before[key].asReal() : 0.) - mix) * startingWeight;
            }
            if (llsd_equals(target, written[key])) continue;
            control->setValue(target, false); // transient, never rewrite saved preferences
            written[key] = control->getValue();
        }
    }
};
inline Preview live;

inline bool ready()
{
    if (!gAgent.getRegion() || gAgent.getSessionID().isNull() || !Env::instanceExists()) return false;
    if (deck.session != gAgent.getSessionID())
    {
        deck = Deck{};
        deck.session = gAgent.getSessionID();
        const auto entries = gSavedPerAccountSettings.getLLSD(saved);
        deck.cues[0] = readCue(entries["a"], false);
        deck.cues[1] = readCue(entries["b"], true);
    }
    return deck.cues[0].sky && deck.cues[1].sky;
}
}

inline bool active() { return bool(detail::live.sky); }
inline F32 value() { return detail::deck.position; }
inline bool custom(bool b) { return detail::ready() && detail::deck.cues[b ? 1 : 0].captured; }

inline void reset()
{
    using namespace detail;
    if (!active()) return;
    const Preview previous = live;
    live = Preview{};
    if (deck.session != gAgent.getSessionID() || !Env::instanceExists()) return;
    auto& env = Env::instance();
    if (previous.ownsLayer(env))
    {
        env.clearEnvironment(Env::ENV_EDIT);
        if (env.getSelectedEnvironment() == Env::ENV_EDIT && !env.hasEnvironment(Env::ENV_EDIT))
            env.setSelectedEnvironment(previous.previous, Env::TRANSITION_INSTANT);
    }
    for (const auto* key : weatherKeys)
    {
        auto control = gSavedSettings.getControl(key);
        if (previous.written.has(key) && llsd_equals(control->getValue(), previous.written[key]))
            control->setValue(previous.before[key], false);
    }
    // Still as we left it: give the weather back to whoever was deciding.
    if (previous.mode && gSavedSettings.getS32(weatherMode) == 0)
        gSavedSettings.getControl(weatherMode)->setValue(LLSD(previous.mode), false);
}

inline void update()
{
    using namespace detail;
    if (!active()) return;
    if (deck.session != gAgent.getSessionID() || !gAgent.getRegion() ||
        live.region != gAgent.getRegion()->getRegionID() || !Env::instanceExists())
    {
        reset();
        return;
    }
    const F64 now = LLFrameTimer::getElapsedSeconds().value();
    if (now < live.nextCheck) return;
    live.nextCheck = now + .2;
    auto& env = Env::instance();
    if (env.getSelectedEnvironment() != Env::ENV_EDIT || !live.ownsLayer(env) || AurexaRLV::blocked("setenv"))
        reset();
}

inline bool set(F32 midnight, F32 startingWeight = 0.f)
{
    using namespace detail;
    update();
    if (!std::isfinite(midnight) || !ready() || AurexaRLV::blocked("setenv")) return false;
    auto& env = Env::instance();
    const auto selected = env.getSelectedEnvironment();
    const bool start = !active();
    const F32 amount = llclamp(midnight, 0.f, 1.f);
    if (start)
    {
        if (selected < Env::ENV_LOCAL || selected > Env::ENV_DEFAULT || env.hasEnvironment(Env::ENV_EDIT))
            return false;
        auto water = env.getCurrentWater();
        if (!water) return false;
        auto copy = water->buildClone();
        auto sky = LLSettingsVOSky::buildDefaultSky();
        if (!sky || !copy) return false;
        live.region = gAgent.getRegion()->getRegionID();
        live.previous = selected;
        live.sky = sky;
        if (startingWeight > 0.f)
        {
            auto current = env.getCurrentSky();
            if (current) live.startingSky = current->buildClone();
        }
        live.water = copy;
        live.before = weather();
        live.written = live.before;
        live.mode = gSavedSettings.getS32(weatherMode);
        if (live.mode) gSavedSettings.getControl(weatherMode)->setValue(LLSD(0), false);
    }
    else if (selected != Env::ENV_EDIT || !live.ownsLayer(env))
    {
        reset();
        return false;
    }
    // Interpolate from A each time. Reusing one preview sky avoids allocating
    // a DayInstance and resetting the reflection probes on every mouse delta.
    live.sky->replaceSettings(amount == 1.f ? deck.cues[1].sky : deck.cues[0].sky);
    if (amount > 0.f && amount < 1.f)
    {
        LLSettingsBase::ptr_t target = deck.cues[1].sky;
        live.sky->blend(target, F64(amount));
    }
    if (startingWeight > 0.f && live.startingSky)
    {
        LLSettingsBase::ptr_t source = live.startingSky;
        live.sky->blend(source, F64(startingWeight));
    }
    else live.startingSky.reset();
    live.sky->update();
    if (start)
    {
        env.setEnvironment(Env::ENV_EDIT, live.sky, live.water);
        if (!live.ownsLayer(env)) { reset(); return false; }
        env.setSelectedEnvironment(Env::ENV_EDIT, Env::TRANSITION_INSTANT);
    }
    else env.updateEnvironment(Env::TRANSITION_INSTANT, true);
    live.fadeWeather(amount, startingWeight);
    deck.position = amount;
    return true;
}

inline bool capture(bool b)
{
    using namespace detail;
    update();
    if (!ready() || AurexaRLV::blocked("setenv")) return false;
    auto& env = Env::instance();
    if (env.getSelectedEnvironment() == Env::ENV_EDIT && !live.ownsLayer(env)) return false;
    const auto sky = env.getCurrentSky();
    if (!recordable(sky)) return false;
    LLSD entry;
    entry["sky"] = llsd_clone(sky->getSettings());
    entry["weather"] = weather();
    if (gSavedSettings.getS32(weatherMode))
    {
        // Weather that runs by itself is kept as it looks right now.
        const LLSD now = AeloWeather::snapshot();
        for (const auto* key : weatherKeys) if (now.has(key)) entry["weather"][key] = now[key];
    }
    // A fresh login can still carry the XML integer 0 for this boolean.
    entry["weather"]["AeloWeatherEnabled"] = bool(gSavedSettings.getBOOL("AeloWeatherEnabled"));
    auto cue = readCue(entry, b);
    if (!cue.captured) return false;
    auto entries = gSavedPerAccountSettings.getLLSD(saved);
    entries[b ? "b" : "a"] = entry;
    gSavedPerAccountSettings.setLLSD(saved, entries);
    deck.cues[b ? 1 : 0] = cue;
    if (active()) deck.position = b ? 1.f : 0.f;
    return true;
}

inline void defaults()
{
    reset();
    if (gAgent.getSessionID().notNull())
        gSavedPerAccountSettings.setLLSD(detail::saved, LLSD::emptyMap());
    detail::deck = detail::Deck{};
}
}
