/** A game pad that plays like a game. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Plain C++, so it can be tested without the viewer. The right stick swings
 * the camera around you and you walk where it looks; push all the way to
 * run. Y uses what is in the middle of your view. The pad buzzes when you
 * land, bump into something, take off, cross into another region or get a
 * message. Every prompt draws the button the way it is printed on the pad in
 * your hands. The viewer side is llaelopadgame.cpp. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloPadGame
{
constexpr float kPi = 3.14159265358979f;

// ---- the pad as the base viewer keeps it (LLGameControl::State)
// Buttons by where they sit on the pad, one bit each, in the base viewer's order.
enum Button { South, East, West, North, Select, Home, Start, LeftStick, RightStick, LeftShoulder, RightShoulder,
    DpadUp, DpadDown, DpadLeft, DpadRight, kButtons };
constexpr unsigned bit(int button) { return button >= 0 && button < 32 ? 1u << button : 0u; }
// Twelve half axes from 0 to 32767: axis a is half a*2 less half a*2+1.
enum Axis { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger, kAxes };
// A stick from -1 to 1, right and down being plus, as the pad says it.
inline float stick(const unsigned short* half, int count, int axis)
{
    if (!half || axis < 0 || axis * 2 + 1 >= count) return 0.f;
    return std::clamp((float(half[axis * 2]) - float(half[axis * 2 + 1])) / 32767.f, -1.f, 1.f);
}
// A trigger from 0 to 1, whichever half it comes in on.
inline float trigger(const unsigned short* half, int count, int axis)
{
    if (!half || axis < 0 || axis * 2 + 1 >= count) return 0.f;
    return std::clamp(float(std::max(half[axis * 2], half[axis * 2 + 1])) / 32767.f, 0.f, 1.f);
}

// ---- the same pad as XInput says it, for Aelo's fly cam (llaeloflycam.cpp)
constexpr unsigned kXInput[kButtons] = {0x1000u, 0x2000u, 0x4000u, 0x8000u, 0x0020u, 0u, 0x0010u, 0x0040u, 0x0080u,
    0x0100u, 0x0200u, 0x0001u, 0x0002u, 0x0004u, 0x0008u};
inline unsigned xinput(unsigned buttons)
{
    unsigned out = 0u;
    for (int b = 0; b < kButtons; ++b)
        if (buttons & bit(b)) out |= kXInput[b];
    return out;
}
// Left x and y, right x and y, with up being plus there, then the two triggers.
inline void xinput(const unsigned short* half, int count, float axes[6])
{
    axes[0] = stick(half, count, LeftX);
    axes[1] = -stick(half, count, LeftY);
    axes[2] = stick(half, count, RightX);
    axes[3] = -stick(half, count, RightY);
    axes[4] = trigger(half, count, LeftTrigger);
    axes[5] = trigger(half, count, RightTrigger);
}

// ---- angles
inline float wrap(float angle)
{
    if (!std::isfinite(angle)) return 0.f;
    angle = std::fmod(angle + kPi, 2.f * kPi);
    if (angle < 0.f) angle += 2.f * kPi;
    return angle - kPi;
}
// Which way a direction faces: 0 along x, a quarter turn to the left along y.
inline float heading(float x, float y) { return std::atan2(y, x); }
// Frame time as the rules use it: never below zero, never a long stall.
inline float frame(float dt) { return std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f; }

// ---- walking where the camera looks
// The left stick with up being ahead. Nothing inside its rest zone; past
// it, the push rises evenly to 1 whichever way it leans.
struct Push { float x = 0.f, y = 0.f, size = 0.f; };
inline Push pushed(float x, float y, float rest)
{
    if (!std::isfinite(x) || !std::isfinite(y)) return {};
    const float zone = std::clamp(std::isfinite(rest) ? rest : .3f, 0.f, .8f);
    const float length = std::sqrt(x * x + y * y);
    if (length <= zone || length <= 0.f) return {};
    const float size = std::min(1.f, (length - zone) / (1.f - zone));
    return {x / length * size, y / length * size, size};
}
// Where you want to go: the camera's heading turned by the stick. Up goes the
// way the camera looks, right to its right, down back towards it.
inline float wish(float cameraHeading, const Push& push) { return wrap(cameraHeading + std::atan2(-push.x, push.y)); }
constexpr float kTurnRate = 11.f;    // radians a second your avatar turns to face the way you push
constexpr float kWalkWithin = 1.75f; // it walks once it faces within this: turning about is a quick arc, not a walk backwards
// How far your avatar turns this frame toward where you want to go.
inline float turn(float facing, float wished, float dt)
{
    const float most = kTurnRate * frame(dt);
    return std::clamp(wrap(wished - facing), -most, most);
}
inline bool walks(float facing, float wished) { return std::fabs(wrap(wished - facing)) < kWalkWithin; }
// Push all the way to run, ease off a little to walk again. Always run stays running.
constexpr float kRunFrom = .92f, kWalkBelow = .72f;
inline bool runs(bool running, float push, bool alwaysRun)
{
    return alwaysRun || (running ? push > kWalkBelow : push >= kRunFrom);
}

// ---- the camera around you
constexpr float kSwing = 2.8f;       // radians a second around you at a full push
constexpr float kNod = 1.5f;         // over you, up and down
constexpr float kCameraRest = .15f;  // the camera follows the thumb smoothly, so its stick rests no wider than this
// Fine near the middle of the stick, all of it at the edge.
inline float curve(float v)
{
    if (!std::isfinite(v)) return 0.f;
    v = std::clamp(v, -1.f, 1.f);
    return v * (.35f + .65f * std::fabs(v));
}
inline float strength(float value) { return std::isfinite(value) ? std::clamp(value, -10.f, 10.f) : 1.f; }
// How far the camera swings this frame. A push to the right looks right, so its heading falls.
inline float swing(float stickRight, float speed, float dt) { return -curve(stickRight) * kSwing * strength(speed) * frame(dt); }
// The angle for the camera's orbit over you (LLAgentCamera::cameraOrbitOver):
// up looks up, so the camera dips, unless you asked for it the other way round.
inline float nod(float stickUp, float speed, float dt, bool upsideDown)
{
    return -curve(stickUp) * kNod * strength(speed) * frame(dt) * (upsideDown ? -1.f : 1.f);
}
// The camera keeps its own heading while your avatar turns under it: its
// swing loses what your avatar turned.
inline float kept(float swung, float avatarTurned) { return wrap(swung - avatarTurned); }
// Over a shoulder: -1 left, 0 straight behind, 1 right. The D-pad steps it.
constexpr float kShoulder = .55f; // metres to the side
inline int shoulder(int now, int step) { return std::clamp(std::clamp(now, -1, 1) + step, -1, 1); }

// ---- the fly cam button (View, unless you moved it in Controller settings)
// A tap keeps what the base viewer gives that button (the pointer, at
// first): its one-shot actions wait until you let go. Held a moment, the fly
// cam starts and they are dropped. A button with nothing of its own starts
// the fly cam at once.
constexpr double kHoldFor = .45;
struct Hold { bool down = false; double since = 0.; unsigned kept = 0u; };
enum Says { Wait, Give, Begin };
// pressed: it went down this frame; down: it is down now. misc is what the
// base viewer would do this frame; it keeps only what may happen now.
inline Says hold(Hold& h, bool pressed, bool down, double now, unsigned& misc)
{
    if (pressed)
    {
        if (!misc)
        {
            h = Hold();
            return Begin;
        }
        h.down = true;
        h.since = now;
        h.kept = misc;
        misc = 0u;
        return Wait;
    }
    if (!h.down) return Wait;
    if (down)
    {
        if (now - h.since < kHoldFor) return Wait;
        h = Hold();
        return Begin;
    }
    misc |= h.kept;
    h = Hold();
    return Give;
}

// ---- the buttons Aelo answers itself while it plays the pad
// Y uses. The rows of Controller settings (jump, crouch, fly, run, first
// person) are Aelo's too, on whatever buttons you gave them there, and the
// D-pad's sides lean the game camera over a shoulder.
constexpr unsigned kUse = bit(North);
// Controller settings keeps buttons as XInput bits: the same buttons, as the base viewer numbers them.
inline unsigned sdl(unsigned xinputBits)
{
    unsigned out = 0u;
    for (int b = 0; b < kButtons; ++b)
        if (kXInput[b] && (xinputBits & kXInput[b])) out |= bit(b);
    return out;
}
// What the base viewer put on Aelo's buttons stays quiet: a frame whose new
// presses are all Aelo's keeps none of its one-shot actions.
inline unsigned quieted(unsigned misc, unsigned fresh, unsigned claimed) { return fresh && !(fresh & ~claimed) ? 0u : misc; }

// ---- the use button: what is in the middle of your view, within reach
enum Verb { Nothing, Touch, Sit, Pay, Buy, Open, Play, Look, Profile, kVerbs };
constexpr const char* kVerbNames[kVerbs] = {"", "Touch", "Sit", "Pay", "Buy", "Open", "Play", "Look closer", "Profile"};
// What a click on it does, numbered as the server numbers it (CLICK_ACTION_*).
enum Click { ClickTouch, ClickSit, ClickBuy, ClickPay, ClickOpen, ClickPlay, ClickOpenMedia, ClickZoom, ClickDisabled, ClickIgnore };
constexpr float kReach = 5.f;        // metres to a thing you can use
constexpr float kPersonReach = 10.f; // and to someone whose profile it opens
struct Thing
{
    bool person = false;     // an avatar
    bool worn = false;       // something someone wears
    bool you = false;        // you, or something you wear
    bool hud = false;        // on a HUD: those are clicked with the pointer
    int click = ClickTouch;  // the click action it ends up with, its own or its root's
    bool touchable = false;  // a script listens for touches, on it or its root
    bool takesMoney = false; // it or its root
    bool opens = false;      // its root lets you open it
    bool sitting = false;    // you are sitting already
    float away = 0.f;        // metres from you to the point you look at
};
// The same choice a left click makes (LLToolPie::handleLeftClickPick).
inline Verb verb(const Thing& t)
{
    if (t.you || t.hud || !std::isfinite(t.away) || t.away < 0.f) return Nothing;
    if (t.person) return t.away <= kPersonReach ? Profile : Nothing;
    if (t.worn)
    {
        if (t.touchable && t.away <= kReach) return Touch;
        return t.away <= kPersonReach ? Profile : Nothing;
    }
    if (t.away > kReach) return Nothing;
    switch (t.click)
    {
    case ClickSit:
        if (!t.sitting) return Sit;
        [[fallthrough]]; // seated already: a click goes on as a pay or a touch would
    case ClickPay:
        if (t.takesMoney) return Pay;
        break;
    case ClickBuy:
        return Buy;
    case ClickOpen:
        if (t.opens) return Open;
        break;
    case ClickPlay:
    case ClickOpenMedia:
        return Play;
    case ClickZoom:
        return Look;
    case ClickDisabled:
    case ClickIgnore:
        return Nothing;
    default:
        break;
    }
    return t.touchable ? Touch : Nothing;
}
constexpr double kLookEvery = .12; // the use button looks for something this often, not every frame

// ---- the button the way it is printed on the pad in your hands
enum Family { Xbox, PlayStation, Nintendo, kFamilies };
enum Glyph { GlyphSouth, GlyphEast, GlyphWest, GlyphNorth, GlyphView, GlyphMenu, GlyphLeftStick, GlyphRightStick,
    GlyphLeftBumper, GlyphRightBumper, GlyphLeftTrigger, GlyphRightTrigger, GlyphDpad, kGlyphs };
constexpr const char* kLabels[kFamilies][kGlyphs] = {
    {"A", "B", "X", "Y", "View", "Menu", "LS", "RS", "LB", "RB", "LT", "RT", "D-pad"},
    {"Cross", "Circle", "Square", "Triangle", "Create", "Options", "L3", "R3", "L1", "R1", "L2", "R2", "D-pad"},
    // Nintendo prints A on the right and B at the bottom.
    {"B", "A", "Y", "X", "-", "+", "LS", "RS", "L", "R", "ZL", "ZR", "D-pad"},
};
inline const char* label(int family, int which)
{
    return family >= 0 && family < kFamilies && which >= 0 && which < kGlyphs ? kLabels[family][which] : "";
}
inline int glyph(int button)
{
    switch (button)
    {
    case South: return GlyphSouth;
    case East: return GlyphEast;
    case West: return GlyphWest;
    case North: return GlyphNorth;
    case Select: return GlyphView;
    case Start: return GlyphMenu;
    case LeftStick: return GlyphLeftStick;
    case RightStick: return GlyphRightStick;
    case LeftShoulder: return GlyphLeftBumper;
    case RightShoulder: return GlyphRightBumper;
    case DpadUp: case DpadDown: case DpadLeft: case DpadRight: return GlyphDpad;
    default: return -1;
    }
}
// PlayStation's face buttons are shapes, drawn rather than written.
enum Shape { Letters, Cross, Circle, Square, Triangle };
inline Shape shape(int family, int which)
{
    return family == PlayStation && which >= GlyphSouth && which <= GlyphNorth ? Shape(int(Cross) + which) : Letters;
}
// The face buttons' own colours on Xbox and PlayStation pads. Everything else
// wears the theme's ink.
struct Tint { float r = 0.f, g = 0.f, b = 0.f; bool own = false; };
inline Tint tint(int family, int which)
{
    if (which < GlyphSouth || which > GlyphNorth) return {};
    constexpr Tint xbox[4] = {{.38f, .76f, .35f, true}, {.90f, .32f, .29f, true}, {.24f, .56f, .92f, true}, {.95f, .76f, .19f, true}};
    constexpr Tint play[4] = {{.49f, .65f, .88f, true}, {.88f, .42f, .46f, true}, {.84f, .61f, .84f, true}, {.31f, .76f, .65f, true}};
    if (family == Xbox) return xbox[which];
    if (family == PlayStation) return play[which];
    return {};
}
// The picture for a button Controller settings names by its XInput bit; -1 for none.
inline int glyphOf(unsigned xinputBit)
{
    for (int b = 0; b < kButtons; ++b)
        if (xinputBit && kXInput[b] == xinputBit) return glyph(b);
    return -1;
}
// The card that shows the first time the pad plays in a session. Aelo's own
// rows sit on whatever buttons Controller settings gives them; -1 is none.
struct Mapped
{
    int jump = GlyphSouth, crouch = GlyphEast, fly = GlyphLeftStick, run = -1, firstPerson = GlyphRightStick, flycam = GlyphView;
    bool camera = true; // the game camera is on
    bool menus = true;  // the game menu, the wheels and the phone (llaelopadmenupolicy.h)
};
struct Row { int key = -1; const char* says = ""; };
constexpr int kMostRows = 14;
inline int card(const Mapped& m, Row out[kMostRows])
{
    int rows = 0;
    const auto add = [&](int key, const char* says)
    {
        if (key >= 0 && key < kGlyphs && rows < kMostRows) out[rows++] = {key, says};
    };
    // A button of Aelo's own: what the base viewer had on it stays quiet, so the card leaves it out.
    const auto mine = [&](int key)
    {
        return key == GlyphNorth || key == m.jump || key == m.crouch || key == m.fly || key == m.run || key == m.firstPerson || key == m.flycam;
    };
    const auto click = [](int key) { return key == GlyphLeftStick || key == GlyphRightStick; };
    add(GlyphLeftStick, "Move. Push all the way to run");
    add(GlyphRightStick, m.camera ? "Swing the camera" : "Turn and look");
    add(m.jump, "Jump. Hold to fly");
    add(m.fly, click(m.fly) ? "Click: fly on and off" : "Fly on and off");
    add(GlyphNorth, "Use what you look at");
    add(m.firstPerson, click(m.firstPerson) ? "Click: first person" : "First person");
    add(m.run, click(m.run) ? "Click: run on and off" : "Run on and off");
    if (!mine(GlyphWest)) add(GlyphWest, "Sit or stand");
    if (m.menus && !mine(GlyphMenu)) add(GlyphMenu, "Game menu");
    if (m.menus && !mine(GlyphLeftBumper)) add(GlyphLeftBumper, "Hold: emotes");
    if (m.menus && !mine(GlyphRightBumper)) add(GlyphRightBumper, "Hold: quick wheel");
    if (!mine(GlyphDpad))
    {
        if (m.camera && m.menus) add(GlyphDpad, "Down: phone. Sides: over a shoulder");
        else if (m.menus) add(GlyphDpad, "Down: your phone");
        else if (m.camera) add(GlyphDpad, "Left and right: over a shoulder");
    }
    if (m.flycam == GlyphView) add(GlyphView, "Pointer. Hold for the fly cam");
    else
    {
        add(m.flycam, "Fly cam");
        if (!mine(GlyphView)) add(GlyphView, "Pointer");
    }
    return rows;
}
constexpr double kCardFor = 9.; // seconds it stays

// ---- whose turn it is: the pad's from when it is touched until the mouse or keyboard is
struct Turns { double pad = -1.e9, other = -1.e9; };
inline bool padsTurn(const Turns& t) { return t.pad > t.other; }
// A touch is any button, or a stick or trigger pushed past a third.
inline bool touched(unsigned buttons, const float axes[6])
{
    if (buttons) return true;
    for (int i = 0; i < 6; ++i)
        if (std::isfinite(axes[i]) && std::fabs(axes[i]) > .33f) return true;
    return false;
}
// The pointer moving while the pad is held is the pad's own doing (its
// pointer mode), not the mouse.
constexpr double kOwnMotion = .15;
inline bool mouseCounts(const Turns& t, double now) { return now - t.pad > kOwnMotion; }

// ---- the pad buzzes
struct Buzz
{
    float low = 0.f, high = 0.f; // the heavy and the light motor, 0 to 1
    int ms = 0;
    bool any() const { return ms > 0 && (low > 0.f || high > 0.f); }
};
// Landing: nothing for a step down, a thud from a fall, more the faster you came down.
constexpr float kSoftLanding = 3.f; // metres a second
inline Buzz landing(float fall)
{
    if (!std::isfinite(fall) || fall < kSoftLanding) return {};
    const float k = std::clamp((fall - kSoftLanding) / 12.f, 0.f, 1.f);
    return {.25f + .65f * k, .10f + .30f * k, int(90.f + 110.f * k)};
}
inline Buzz takeOff() { return {0.f, .35f, 110}; }
inline Buzz bump() { return {.55f, .20f, 90}; }
inline Buzz crossing() { return {.15f, .45f, 60}; } // twice, a moment apart
constexpr double kSecondTap = .14;
inline Buzz message() { return {0.f, .30f, 70}; }
inline Buzz scaled(const Buzz& b, float strengthBy)
{
    const float k = std::isfinite(strengthBy) ? std::clamp(strengthBy, 0.f, 2.f) : 1.f;
    return {std::clamp(b.low * k, 0.f, 1.f), std::clamp(b.high * k, 0.f, 1.f), k > 0.f ? b.ms : 0};
}
inline unsigned short motor(float v) { return (unsigned short)(std::clamp(std::isfinite(v) ? v : 0.f, 0.f, 1.f) * 65535.f + .5f); }
// Falling: the fastest you came down while in the air, told once, on the frame you land.
struct Fall { bool air = false; float fastest = 0.f; };
inline float landed(Fall& f, bool inAir, float upSpeed)
{
    if (inAir)
    {
        f.air = true;
        if (std::isfinite(upSpeed)) f.fastest = std::max(f.fastest, -upSpeed);
        return 0.f;
    }
    const float hit = f.air ? f.fastest : 0.f;
    f = Fall();
    return hit;
}
// Running into something: you were moving well and stopped short while still pushing.
constexpr float kMoving = 2.f, kStopped = .4f, kFade = 8.f; // metres a second, and how fast a remembered speed fades
constexpr double kBumpRest = 1.;
struct Bump { float peak = 0.f; double last = -10.; };
inline bool bumped(Bump& b, float speed, bool pushing, float dt, double now)
{
    if (!std::isfinite(speed)) speed = 0.f;
    if (pushing && speed < kStopped && b.peak > kMoving && now - b.last >= kBumpRest)
    {
        b.last = now;
        b.peak = 0.f;
        return true;
    }
    b.peak = std::max(speed, b.peak - kFade * frame(dt));
    return false;
}
}
