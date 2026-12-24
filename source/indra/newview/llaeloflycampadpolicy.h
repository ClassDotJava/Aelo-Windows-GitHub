/** Game pad for the fly cam and for walking: buttons, sticks and their numbers. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Plain C++, so it can be tested without the viewer. A button does one of
 * twelve things; a stick or trigger is shaped by a rest zone and a strength,
 * once for the fly cam and once for your avatar. The triggers go up and down
 * until you give one a job of its own, as if it were a button. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloPad
{
enum Button { Unset, ButtonA, ButtonB, ButtonX, ButtonY, LeftShoulder, RightShoulder, Back, Start, LeftStick, RightStick,
    DpadUp, DpadDown, DpadLeft, DpadRight, LeftTrigger, RightTrigger, kButtons };
constexpr const char* kButtonNames[kButtons] = {"None", "Button A", "Button B", "Button X", "Button Y", "Left Shoulder Button",
    "Right Shoulder Button", "Back", "Start", "Thumbstick Left", "Thumbstick Right", "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right",
    "Left Trigger", "Right Trigger"};
// The bit each one has in what the pad reports. It has none for the triggers, so theirs sit above its sixteen.
constexpr unsigned kBits[kButtons] = {0u, 0x1000u, 0x2000u, 0x4000u, 0x8000u, 0x0100u, 0x0200u, 0x0020u, 0x0010u, 0x0040u, 0x0080u,
    0x0001u, 0x0002u, 0x0004u, 0x0008u, 0x10000u, 0x20000u};

enum Action { Jump, Crouch, ToggleFly, ToggleRun, Mouselook, ToggleFlycam, ZoomOut, ZoomIn, ZoomDefault, RollLeft, RollRight, RollDefault, kActions };
constexpr const char* kActionKeys[kActions] = {"jump", "crouch", "fly", "run", "mouselook", "flycam",
    "zoom_out", "zoom_in", "zoom_default", "roll_left", "roll_right", "roll_default"};
// The buttons a pad comes with. The left stick's click flies and running is a full push, so X
// stays the base viewer's sit and stand.
constexpr Button kDefaultButtons[kActions] = {ButtonA, ButtonB, LeftStick, Unset, RightStick, Back,
    RightShoulder, LeftShoulder, Back, Unset, Unset, Unset};

enum Axis { Sideways, Forward, Lift, Pitch, Yaw, Roll, Zoom, kAxes };
constexpr const char* kAxisKeys[kAxes] = {"x", "y", "z", "pitch", "yaw", "roll", "zoom"};
constexpr float kMostScale = 10.f, kMostRest = .8f, kMostFeather = 32.f;

// One use of the pad: how strong each direction is (below zero turns it the
// other way), where each stick rests, and how quickly it follows your hand
// (1 is slow and smooth, 32 is at once).
struct Mode
{
    float scale[kAxes] = {1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f};
    float rest[kAxes] = {.15f, .15f, .12f, .15f, .15f, .1f, .1f};
    float feather = kMostFeather;
};

struct Config
{
    int button[kActions] = {};
    Mode fly, avatar;
};

inline Config defaults()
{
    Config c;
    for (int i = 0; i < kActions; ++i) c.button[i] = kDefaultButtons[i];
    // Walking is all or nothing, so the sticks rest wider: a thumb lying on one does not walk you off.
    const float walking[kAxes] = {.35f, .3f, .3f, .3f, .25f, .1f, .1f};
    for (int i = 0; i < kAxes; ++i) c.avatar.rest[i] = walking[i];
    c.avatar.feather = 20.f;
    return c;
}

inline int button(int value) { return value >= 0 && value < kButtons ? value : int(Unset); }
inline float scale(float value) { return std::isfinite(value) ? std::clamp(value, -kMostScale, kMostScale) : 1.f; }
inline float rest(float value) { return std::isfinite(value) ? std::clamp(value, 0.f, kMostRest) : .15f; }
inline float feather(float value) { return std::isfinite(value) ? std::clamp(value, 1.f, kMostFeather) : kMostFeather; }

// A stick from -1 to 1: nothing inside its rest zone, then smoothly up to its strength.
inline float shaped(float raw, float restZone, float strength)
{
    if (!std::isfinite(raw)) return 0.f;
    const float zone = rest(restZone), v = std::clamp(raw, -1.f, 1.f), size = std::fabs(v);
    return size <= zone ? 0.f : std::copysign((size - zone) / (1.f - zone), v) * scale(strength);
}

// How far a value has come towards what the hand asks for after dt seconds.
inline float feathered(float was, float want, float dt, float feathering)
{
    const float f = feather(feathering);
    if (f >= kMostFeather || !std::isfinite(dt) || !std::isfinite(was)) return want;
    return was + (want - was) * std::clamp(dt * f, 0.f, 1.f);
}

inline bool held(const Config& c, Action action, unsigned down) { return (down & kBits[button(c.button[action])]) != 0u; }
// What is new this frame.
inline unsigned pressed(unsigned down, unsigned before) { return down & ~before; }
// True on the frame the action's button goes down.
inline bool hit(const Config& c, Action action, unsigned fresh) { return (fresh & kBits[button(c.button[action])]) != 0u; }

// ---- the triggers as buttons
// Down from half way, and up again only once you let it well back: a finger resting at the edge is one press.
constexpr float kPull = .5f, kLetGo = .3f;
inline unsigned triggers(float left, float right, unsigned before)
{
    const auto bit = [before](float pull, int which)
    {
        return std::isfinite(pull) && pull >= ((before & kBits[which]) ? kLetGo : kPull) ? kBits[which] : 0u;
    };
    return bit(left, LeftTrigger) | bit(right, RightTrigger);
}
// Zooming and tilting are the fly cam's; jumping, crouching, flying and running are your avatar's; the two between are both's.
inline bool works(int action, bool flycam) { return flycam ? action >= Mouselook : action <= ToggleFlycam; }
// It has a job there, so it does not go up or down there. A trigger that zooms the fly cam still lifts you on foot.
inline bool busy(const Config& c, Button which, bool flycam)
{
    for (int i = 0; i < kActions; ++i)
        if (works(i, flycam) && button(c.button[i]) == which) return true;
    return false;
}
// Up less down, from the triggers that have no job there. The pad's axes: two sticks, then the left and right trigger.
inline float lift(const Config& c, bool flycam, const float axes[6])
{
    return (busy(c, RightTrigger, flycam) ? 0.f : axes[5]) - (busy(c, LeftTrigger, flycam) ? 0.f : axes[4]);
}
// How hard a held action is asked for: all of it from a button, as far as you squeeze from a trigger.
inline float pulled(const Config& c, Action action, unsigned down, const float axes[6])
{
    const int which = button(c.button[action]);
    if (which == LeftTrigger || which == RightTrigger) return shaped(axes[which == LeftTrigger ? 4 : 5], c.fly.rest[Lift], 1.f);
    return held(c, action, down) ? 1.f : 0.f;
}
}
