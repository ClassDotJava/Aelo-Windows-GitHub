/** Aelo AO state policy. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_AO_POLICY_H
#define LL_AUREXA_AO_POLICY_H
#include <array>
#include <algorithm>
#include <cctype>
#include <set>
#include <string>
namespace AurexaAO
{
inline constexpr std::array<const char*, 18> states = {
    "Standing", "Walking", "Running", "Sitting", "Ground sitting", "Crouching",
    "Crouch walking", "Flying", "Hovering", "Flying up", "Flying down",
    "Jumping", "Falling", "Landing", "Turning left", "Turning right", "Pre-jump", "Typing"
};
inline std::string lowercase(std::string text)
{
    std::transform(text.begin(),text.end(),text.begin(),[](unsigned char c){return char(std::tolower(c));});
    return text;
}
inline std::string firestormState(const std::string& folder)
{
    const auto key=lowercase(folder.substr(0,folder.find(':')));
    for (const auto* state : states) if (key==lowercase(state)) return state;
    if (key=="sitting on ground" || key=="sit.g") return "Ground sitting";
    if (key=="pre jumping" || key=="jump.p") return "Pre-jump";
    if (key=="flying slow" || key=="fly.n") return "Flying";
    if (key=="soft landing" || key=="standing up" || key=="land.n" || key=="stand.u") return "Landing";
    if (key=="stand.1" || key=="stand.2" || key=="stand.3") return "Standing";
    if (key=="walk.n") return "Walking";
    if (key=="sit.n") return "Sitting";
    if (key=="walk.c") return "Crouch walking";
    if (key=="hover.n") return "Hovering";
    if (key=="hover.u") return "Flying up";
    if (key=="hover.d") return "Flying down";
    if (key=="jump.n") return "Jumping";
    if (key=="turn.l") return "Turning left";
    if (key=="turn.r") return "Turning right";
    return {};
}
inline bool repeatable(const std::string& state)
{
    return state=="Standing" || state=="Walking" || state=="Running" || state=="Crouching" ||
           state=="Crouch walking" || state=="Flying" || state=="Hovering" || state=="Flying up" || state=="Flying down";
}
inline bool recover(const std::string& state, bool owned, unsigned attempts, float elapsed)
{ return owned && repeatable(state) && attempts < 3 && elapsed >= 3.f; }
// A successful, sustained playback resets transport backoff. A stalled asset
// is retried indefinitely at a bounded rate, without an off/on toggle.
struct PlaybackRecovery
{
    double due = 0., runningSince = -1.;
    unsigned failures = 0;
    bool played = false;

    void start(double now)
    {
        *this = {};
        due = now + 3.;
    }

    bool observe(double now, bool running, bool mayRestart, bool oneShot)
    {
        if (running)
        {
            if (runningSince < 0.) runningSince = now;
            if (now - runningSince >= 1.) failures = 0;
            played = true;
            due = now + (oneShot ? .10 : .75);
            return false;
        }
        runningSince = -1.;
        if (!mayRestart || now < due) return false;
        constexpr std::array delays{1., 3., 7., 15., 30.};
        due = now + delays[failures];
        if (failures < delays.size() - 1) ++failures;
        return true;
    }
};

inline bool holdStanding(bool wasStanding, bool signalsPresent, bool eligible, double gap)
{
    return wasStanding && !signalsPresent && eligible && gap < .45;
}

inline bool validState(const std::string& state)
{
    for (const auto* value : states) if (state == value) return true;
    return false;
}
inline std::string chooseState(const std::set<std::string>& signals, bool seated, bool override_sits, bool suspended)
{
    if (suspended) return "";
    if (signals.count("Ground sitting")) return override_sits ? "Ground sitting" : "";
    if (seated || signals.count("Sitting")) return override_sits ? "Sitting" : "";
    for (const auto* state : {"Landing", "Pre-jump", "Jumping", "Falling", "Flying up", "Flying down",
                             "Flying", "Hovering", "Crouch walking", "Running", "Walking",
                             "Crouching", "Turning left", "Turning right", "Standing"})
        if (signals.count(state)) return state;
    return ""; // Never invent Standing during an unknown simulator state.
}
inline size_t cycleIndex(size_t current, size_t count, bool previous)
{
    if (!count) return 0;
    return previous ? (current % count + count - 1) % count : (current + 1) % count;
}
// Map a uniform draw in [0,count-2] to every index except the current one.
inline size_t randomIndex(size_t current, size_t count, size_t draw)
{
    if (count < 2) return 0;
    const size_t choice = draw % (count - 1);
    return choice >= current % count ? choice + 1 : choice;
}
}
#endif
