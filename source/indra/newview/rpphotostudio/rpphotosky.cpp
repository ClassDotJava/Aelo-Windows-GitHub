/** Photo mode's Sky tool, the part that changes the sky. See rpphotosky.h.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "rpphotosky.h"
#include "llaeloappearance.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llenvironment.h"
#include "llframetimer.h"
#include "llquaternion.h"
#include "llsd.h"
#include "llsettingssky.h"
#include "llsettingsvo.h"
#include "llviewercontrol.h"
#include "pipeline.h"
#include "v3math.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace
{
namespace Policy = RPPhotoSkyPolicy;
using Env = LLEnvironment;
using SkyPtr = LLSettingsSky::ptr_t;

const char* const kPlace = "place";
const std::string kKept = "kept/";
const char* const shelf = "AeloPhotoSkies";
constexpr size_t shelfRoom = 12;
// Light from the surroundings, just as they are.
constexpr F32 kNewerLight = 1.f;

enum Compass { OfSun, OfMoon, OfDrift, kCompasses };
struct State
{
    bool on = false;                      // photo mode is open
    SkyPtr own, first;                    // the sky being changed, and how it was before
    LLSettingsWater::ptr_t water;         // put beside it where the place's own water was showing
    bool place = false, touched = false;  // it began as the place's own sky; something was changed
    std::string chosen;
    // The last direction each one had: straight up, or standing still, has none of its own.
    std::array<float, kCompasses> compass{{180.f, 0.f, 90.f}};
    U32 asked = 0;                        // a sky that arrives after something else was done is dropped
    bool cloudsSet = false, cloudsWere = false;
    std::map<std::string, Policy::Picture> pictures;
    F64 placeSeen = 0.;
};
State& state() { static State s; return s; }

bool allowed() { return state().on && Env::instanceExists() && !AurexaRLV::blocked("setenv"); }
// The sky on screen, or the one it is fading to.
SkyPtr shown() { return Env::instanceExists() ? Env::instance().getEnvironmentFixedSky(Env::ENV_CURRENT) : SkyPtr(); }
// A sky of your own is showing, rather than the place's.
bool personal()
{
    auto& env = Env::instance();
    return env.getSelectedEnvironment() == Env::ENV_LOCAL && env.hasEnvironment(Env::ENV_LOCAL);
}
// The sky on screen is the one this tool changes. A preset, a saved view or another window may have put its own there.
bool mine()
{
    const auto& s = state();
    return s.own && Env::instanceExists() && personal() && Env::instance().getEnvironmentFixedSky(Env::ENV_LOCAL) == s.own;
}

void show(const SkyPtr& sky, LLSettingsBase::Seconds fade)
{
    auto& s = state();
    auto& env = Env::instance();
    if (personal())
    {
        // Water you chose yourself stays.
        if (env.getEnvironmentFixedWater(Env::ENV_LOCAL) != s.water) s.water.reset();
        env.setEnvironment(Env::ENV_LOCAL, sky);
    }
    else
    {
        const auto water = env.getEnvironmentFixedWater(Env::ENV_CURRENT);
        s.water = water ? water->buildClone() : LLSettingsWater::ptr_t();
        env.setEnvironment(Env::ENV_LOCAL, sky, s.water);
    }
    s.own = sky;
    env.setSelectedEnvironment(Env::ENV_LOCAL, fade);
}
LLSettingsBase::Seconds gently() { return AeloAppearance::tokens.reduceMotion ? Env::TRANSITION_INSTANT : Env::TRANSITION_FAST; }

// A whole sky, chosen: changes start from it.
void wear(const SkyPtr& sky, const std::string& id)
{
    auto& s = state();
    s.first = sky->buildClone();
    s.place = s.touched = false;
    s.chosen = id;
    show(sky, gently());
}
// The place's own sky and water again.
void home(LLSettingsBase::Seconds fade)
{
    auto& s = state();
    s.own.reset();
    s.first.reset();
    s.water.reset();
    s.chosen.clear();
    s.place = s.touched = false;
    auto& env = Env::instance();
    env.clearEnvironment(Env::ENV_LOCAL);
    env.setSelectedEnvironment(Env::ENV_LOCAL, fade);
}

// Makes the sky on screen this tool's own, unless it is already. Nothing on screen changes by it.
bool take()
{
    auto& s = state();
    if (!allowed()) return false;
    ++s.asked;
    if (mine()) return true;
    const SkyPtr sky = shown();
    if (!sky) return false;
    s.place = !personal();
    s.chosen = s.place ? kPlace : "";
    s.touched = false;
    s.first = sky->buildClone();
    show(sky->buildClone(), Env::TRANSITION_INSTANT);
    // A fade cut short here would leave reflections waiting for its end.
    gPipeline.mReflectionMapManager.resume();
    return true;
}
template <class Change> void edit(Change change)
{
    if (!take()) return;
    auto& s = state();
    change(*s.own);
    s.own->update();
    s.touched = true;
}

Policy::Place placeOf(const LLSettingsSky& sky, bool moon)
{
    const LLVector3 way = LLVector3::x_axis * (moon ? sky.getMoonRotation() : sky.getSunRotation());
    return Policy::placeOf({way.mV[VX], way.mV[VY], way.mV[VZ]}, state().compass[moon ? OfMoon : OfSun]);
}
void put(LLSettingsSky& sky, bool moon, const Policy::Place& place)
{
    state().compass[moon ? OfMoon : OfSun] = Policy::around(place.compass);
    const auto way = Policy::toward(place);
    LLQuaternion turn;
    turn.shortestArc(LLVector3::x_axis, LLVector3(way.x, way.y, way.z));
    if (moon) sky.setMoonRotation(turn);
    else sky.setSunRotation(turn);
}
// Which way the clouds drift: the first number carries them east, the second north.
float driftCompass(const LLVector2& rate)
{
    return rate.length() < .0001f ? state().compass[OfDrift] : Policy::around(std::atan2(rate.mV[VX], rate.mV[VY]) * RAD_TO_DEG);
}
LLVector2 drift(float speed, float compass) { return LLVector2(speed * std::sin(compass * DEG_TO_RAD), speed * std::cos(compass * DEG_TO_RAD)); }

float read(const LLSettingsSky& sky, int dial)
{
    switch (dial)
    {
    case Policy::SunHeight: return placeOf(sky, false).height;
    case Policy::SunCompass: return placeOf(sky, false).compass;
    case Policy::SunSize: return sky.getSunScale();
    case Policy::Glow: return sky.getGlow().mV[0];
    case Policy::GlowFocus: return -sky.getGlow().mV[2];
    case Policy::MoonHeight: return placeOf(sky, true).height;
    case Policy::MoonCompass: return placeOf(sky, true).compass;
    case Policy::MoonSize: return sky.getMoonScale();
    case Policy::MoonLight: return sky.getMoonBrightness();
    case Policy::Stars: return sky.getStarBrightness();
    case Policy::Brightness: return sky.getGamma();
    case Policy::SkyLight: return sky.getReflectionProbeAmbiance();
    case Policy::Haze: return sky.getHazeDensity();
    case Policy::HazeHorizon: return sky.getHazeHorizon();
    case Policy::Fade: return sky.getDistanceMultiplier();
    case Policy::Thickness: return sky.getDensityMultiplier();
    case Policy::Depth: return sky.getMaxY();
    case Policy::Rainbow: return sky.getSkyMoistureLevel();
    case Policy::RainbowWidth: return sky.getSkyDropletRadius();
    case Policy::Halo: return sky.getSkyIceLevel();
    case Policy::CloudCover: return sky.getCloudShadow();
    case Policy::CloudSize: return sky.getCloudScale();
    case Policy::CloudBody: return sky.getCloudPosDensity1().mV[2];
    case Policy::CloudDetail: return sky.getCloudPosDensity2().mV[2];
    case Policy::CloudRuffle: return sky.getCloudVariance();
    case Policy::CloudEast: return sky.getCloudPosDensity1().mV[0];
    case Policy::CloudNorth: return sky.getCloudPosDensity1().mV[1];
    case Policy::DriftSpeed: return sky.getCloudScrollRate().length();
    case Policy::DriftCompass: return driftCompass(sky.getCloudScrollRate());
    default: return 0.f;
    }
}
void write(LLSettingsSky& sky, int dial, float value)
{
    const auto part = [value](LLColor3 whole, int at, float sign = 1.f) { whole.mV[at] = value * sign; return whole; };
    switch (dial)
    {
    case Policy::SunHeight: put(sky, false, {value, placeOf(sky, false).compass}); break;
    case Policy::SunCompass: put(sky, false, {placeOf(sky, false).height, value}); break;
    case Policy::SunSize: sky.setSunScale(value); break;
    case Policy::Glow: sky.setGlow(part(sky.getGlow(), 0)); break;
    case Policy::GlowFocus: sky.setGlow(part(sky.getGlow(), 2, -1.f)); break;
    case Policy::MoonHeight: put(sky, true, {value, placeOf(sky, true).compass}); break;
    case Policy::MoonCompass: put(sky, true, {placeOf(sky, true).height, value}); break;
    case Policy::MoonSize: sky.setMoonScale(value); break;
    case Policy::MoonLight: sky.setMoonBrightness(value); break;
    case Policy::Stars: sky.setStarBrightness(value); break;
    case Policy::Brightness: sky.setGamma(value); break;
    // Any number here also turns the newer light on, so it is only for skies that have it.
    case Policy::SkyLight: if (!sky.canAutoAdjust()) sky.setReflectionProbeAmbiance(value); break;
    case Policy::Haze: sky.setHazeDensity(value); break;
    case Policy::HazeHorizon: sky.setHazeHorizon(value); break;
    case Policy::Fade: sky.setDistanceMultiplier(value); break;
    case Policy::Thickness: sky.setDensityMultiplier(value); break;
    case Policy::Depth: sky.setMaxY(value); break;
    case Policy::Rainbow: sky.setSkyMoistureLevel(value); break;
    case Policy::RainbowWidth: sky.setSkyDropletRadius(value); break;
    case Policy::Halo: sky.setSkyIceLevel(value); break;
    case Policy::CloudCover: sky.setCloudShadow(value); break;
    case Policy::CloudSize: sky.setCloudScale(value); break;
    case Policy::CloudBody: sky.setCloudPosDensity1(part(sky.getCloudPosDensity1(), 2)); break;
    case Policy::CloudDetail: sky.setCloudPosDensity2(part(sky.getCloudPosDensity2(), 2)); break;
    case Policy::CloudRuffle: sky.setCloudVariance(value); break;
    case Policy::CloudEast: sky.setCloudPosDensity1(part(sky.getCloudPosDensity1(), 0)); break;
    case Policy::CloudNorth: sky.setCloudPosDensity1(part(sky.getCloudPosDensity1(), 1)); break;
    case Policy::DriftSpeed: sky.setCloudScrollRate(drift(value, driftCompass(sky.getCloudScrollRate()))); break;
    case Policy::DriftCompass:
        state().compass[OfDrift] = Policy::around(value);
        sky.setCloudScrollRate(drift(sky.getCloudScrollRate().length(), value));
        break;
    default: break;
    }
}

LLColor3 colour(const LLSettingsSky& sky, int which)
{
    switch (which)
    {
    case Policy::Sunlight: return sky.getSunlightColor();
    case Policy::Shade: return sky.getAmbientColor();
    case Policy::SkyTint: return sky.getBlueDensity();
    case Policy::HorizonTint: return sky.getBlueHorizon();
    default: return sky.getCloudColor();
    }
}
Policy::Tone toneOf(const LLColor3& c) { return {c.mV[0], c.mV[1], c.mV[2]}; }

Policy::Air airOf(const LLSettingsSky& sky)
{
    Policy::Air a;
    a.sunlight = toneOf(sky.getSunlightColor());
    a.ambient = toneOf(sky.getAmbientColor());
    a.horizon = toneOf(sky.getBlueHorizon());
    a.density = toneOf(sky.getBlueDensity());
    a.hazeHorizon = sky.getHazeHorizon();
    a.haze = sky.getHazeDensity();
    a.thickness = sky.getDensityMultiplier();
    a.depth = sky.getMaxY();
    a.cover = sky.getCloudShadow();
    a.glow = sky.getGlow().mV[0];
    a.focus = sky.getGlow().mV[2];
    a.brightness = sky.getGamma();
    a.stars = sky.getStarBrightness();
    a.moonLight = sky.getMoonBrightness();
    a.sun = placeOf(sky, false);
    a.moon = placeOf(sky, true);
    return a;
}

LLSD shelved()
{
    const LLSD all = gSavedPerAccountSettings.getLLSD(shelf);
    return all.isMap() ? all : LLSD::emptyMap();
}
// A kept sky, if what was saved is still one.
SkyPtr unpacked(LLSD kept)
{
    if (!kept.isMap()) return SkyPtr();
    auto checks = LLSettingsSky::validationList();
    if (!LLSettingsBase::settingValidation(kept, checks)["success"].asBoolean()) return SkyPtr();
    return LLSettingsVOSky::buildSky(kept);
}
std::string keptName(const std::string& id) { return id.substr(kKept.size()); }
}

namespace RPPhotoSky
{
void begin()
{
    auto& s = state();
    const U32 asked = s.asked + 1;
    s = State();
    s.asked = asked;
    s.on = true;
}
void finish()
{
    auto& s = state();
    // Photo mode has put the old sky back by now. Only the clouds are still ours to let go.
    if (s.cloudsSet && Env::instanceExists())
    {
        if (s.cloudsWere) Env::instance().pauseCloudScroll();
        else Env::instance().resumeCloudScroll();
    }
    const U32 asked = s.asked + 1;
    s = State();
    s.asked = asked;
}

float now(int dial)
{
    const SkyPtr sky = shown();
    return sky ? read(*sky, dial) : 0.f;
}
float first(int dial) { return mine() ? read(*state().first, dial) : now(dial); }
void set(int dial, float value)
{
    if (std::isfinite(value)) edit([dial, value](LLSettingsSky& sky) { write(sky, dial, value); });
}

Policy::Tone tone(int which)
{
    const SkyPtr sky = shown();
    return sky ? toneOf(colour(*sky, which)) : Policy::Tone{};
}
Policy::Tone firstTone(int which) { return mine() ? toneOf(colour(*state().first, which)) : tone(which); }
void setTone(int which, const Policy::Tone& value)
{
    edit([which, c = LLColor3(value[0], value[1], value[2])](LLSettingsSky& sky)
    {
        switch (which)
        {
        case Policy::Sunlight: sky.setSunlightColor(c); break;
        case Policy::Shade: sky.setAmbientColor(c); break;
        case Policy::SkyTint: sky.setBlueDensity(c); break;
        case Policy::HorizonTint: sky.setBlueHorizon(c); break;
        default: sky.setCloudColor(c); break;
        }
    });
}

Policy::Place stands(bool moon)
{
    const SkyPtr sky = shown();
    if (!sky) return Policy::Place();
    const auto place = placeOf(*sky, moon);
    state().compass[moon ? OfMoon : OfSun] = place.compass;
    return place;
}
void aim(bool moon, const Policy::Place& place) { edit([moon, place](LLSettingsSky& sky) { put(sky, moon, place); }); }
Policy::Air air()
{
    const SkyPtr sky = shown();
    return sky ? airOf(*sky) : Policy::ready(Policy::Midday).air;
}

bool classic()
{
    const SkyPtr sky = shown();
    return !sky || sky->canAutoAdjust();
}
void setClassic(bool on)
{
    if (on == classic()) return;
    edit([on](LLSettingsSky& sky)
    {
        if (!on) { sky.setReflectionProbeAmbiance(kNewerLight); return; }
        // A sky without this number is a classic one, so it is read again without it.
        LLSD plain = sky.getSettings();
        plain.erase(LLSettingsSky::SETTING_REFLECTION_PROBE_AMBIANCE);
        sky.replaceSettings(plain);
    });
}

bool surroundings() { return LLPipeline::sReflectionProbesEnabled; }

bool cloudsHeld() { return Env::instanceExists() && Env::instance().isCloudScrollPaused(); }
void holdClouds(bool on)
{
    auto& s = state();
    if (!s.on || !Env::instanceExists()) return;
    if (!s.cloudsSet) { s.cloudsWere = cloudsHeld(); s.cloudsSet = true; }
    if (on) Env::instance().pauseCloudScroll();
    else Env::instance().resumeCloudScroll();
}

std::vector<Choice> choices()
{
    std::vector<Choice> out{{kPlace, "This place"}};
    for (int i = 0; i < Policy::kReady; ++i) out.push_back({Policy::ready(i).id, Policy::ready(i).name});
    std::vector<std::string> names;
    const LLSD all = shelved();
    for (auto it = all.beginMap(); it != all.endMap(); ++it) names.push_back(it->first);
    // Sky 2 before Sky 10.
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return a.size() != b.size() ? a.size() < b.size() : a < b; });
    for (const auto& name : names) out.push_back({kKept + name, name});
    return out;
}
std::string chosen()
{
    if (mine()) return state().chosen;
    return Env::instanceExists() && !personal() ? kPlace : "";
}
void pick(const std::string& id, std::function<void(const std::string&)> say)
{
    auto& s = state();
    if (!allowed()) return;
    const U32 asked = ++s.asked;
    if (id == kPlace) { home(gently()); say("This place's own sky and water"); return; }
    if (isKept(id))
    {
        const SkyPtr sky = unpacked(shelved()[keptName(id)]);
        if (!sky) { say("That sky could not be read. Nothing was changed."); return; }
        wear(sky, id);
        say(keptName(id) + " is on");
        return;
    }
    for (int i = 0; i < Policy::kReady; ++i)
    {
        if (id != Policy::ready(i).id) continue;
        const std::array<LLUUID, Policy::kReady> assets{{Env::KNOWN_SKY_SUNRISE, Env::KNOWN_SKY_MIDDAY, Env::KNOWN_SKY_SUNSET, Env::KNOWN_SKY_MIDNIGHT}};
        const SkyPtr before = Env::instance().getEnvironmentFixedSky(Env::ENV_LOCAL);
        LLSettingsVOBase::getSettingsAsset(assets[size_t(i)], [asked, before, id, say, account = gAgent.getID(), name = std::string(Policy::ready(i).name)](LLUUID, LLSettingsBase::ptr_t settings, S32 status, LLExtStat)
        {
            // Dropped when photo mode closed, or something else was done to the sky, while it was on its way.
            if (asked != state().asked || !allowed() || account != gAgent.getID() || Env::instance().getEnvironmentFixedSky(Env::ENV_LOCAL) != before) return;
            const SkyPtr sky = std::dynamic_pointer_cast<LLSettingsSky>(settings);
            if (status || !sky) { say(name + " could not load. Nothing was changed."); return; }
            wear(sky->buildClone(), id);
            say(name + " is on");
        });
        return;
    }
}
const Policy::Picture& picture(const std::string& id)
{
    auto& s = state();
    const F64 time = LLFrameTimer::getElapsedSeconds();
    const auto found = s.pictures.find(id);
    // The place's own sky moves through its day, so its picture is taken again now and then.
    if (found != s.pictures.end() && (id != kPlace || time - s.placeSeen < 2.)) return found->second;
    auto& made = s.pictures[id];
    if (id == kPlace)
    {
        s.placeSeen = time;
        const SkyPtr sky = Env::instanceExists() ? Env::instance().getEnvironmentFixedSky(Env::ENV_PUSH, true) : SkyPtr();
        if (sky) made = Policy::picture(airOf(*sky));
    }
    else if (isKept(id))
    {
        if (const SkyPtr sky = unpacked(shelved()[keptName(id)])) made = Policy::picture(airOf(*sky));
    }
    else for (int i = 0; i < Policy::kReady; ++i) if (id == Policy::ready(i).id) made = Policy::picture(Policy::ready(i).air);
    return made;
}

std::string keep()
{
    auto& s = state();
    const SkyPtr sky = shown();
    LLSD all = shelved();
    if (!sky || size_t(all.size()) >= shelfRoom) return std::string();
    std::string name;
    for (int n = 1; name.empty(); ++n) if (const std::string tried = "Sky " + std::to_string(n); !all.has(tried)) name = tried;
    all[name] = sky->getSettings();
    gSavedPerAccountSettings.setLLSD(shelf, all);
    if (mine())
    {
        // From here on, changes are changes to the kept one.
        s.chosen = kKept + name;
        s.first = sky->buildClone();
        s.place = s.touched = false;
    }
    return name;
}
bool isKept(const std::string& id) { return id.compare(0, kKept.size(), kKept) == 0; }
void forget(const std::string& id)
{
    auto& s = state();
    LLSD all = shelved();
    if (!isKept(id) || !all.has(keptName(id))) return;
    all.erase(keptName(id));
    gSavedPerAccountSettings.setLLSD(shelf, all);
    s.pictures.erase(id);
    // It stays on the picture until another is chosen.
    if (s.chosen == id) s.chosen.clear();
}

bool changed() { return state().touched && mine(); }
void undo()
{
    auto& s = state();
    if (!allowed() || !mine()) return;
    ++s.asked;
    // The place's own sky goes on through its day, unless the water beside it is one you chose since.
    if (s.place && s.water && Env::instance().getEnvironmentFixedWater(Env::ENV_LOCAL) == s.water) { home(Env::TRANSITION_INSTANT); return; }
    s.own->replaceSettings(std::static_pointer_cast<LLSettingsBase>(s.first));
    s.own->update();
    s.touched = false;
}
}
