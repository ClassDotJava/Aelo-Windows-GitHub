/** The pad's game menu, its two wheels and the pad in windows. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Plain C++, so it can be tested without the viewer. Menu opens the game
 * menu: the places you go most, as big tiles. Holding LB brings up the emote
 * wheel and RB the quick wheel; point with either stick and let go. D-pad
 * down brings out your phone. In a window the pad works the window: the left
 * stick is the pointer and A clicks, the D-pad steps through lists and
 * controls, B goes back, the bumpers change tabs and the right stick scrolls.
 * The viewer side is llaelopadmenu.cpp. */
#pragma once
#include "llaelopadgamepolicy.h"
#include <algorithm>
#include <cmath>

namespace AeloPadMenu
{
using AeloPadGame::bit;

// ---- what the menus may take from the pad
// How the base viewer is using the pad (LLGameControl's control modes).
enum Mode { Walking, FirstPerson, Seated, Pointer, Elsewhere };
struct Free { bool menu = false, emotes = false, quick = false, phone = false; };
// taken: buttons Controller settings gives Aelo's own rows. grabbed: a script
// has your controls (a vehicle, a game), so the D-pad is its.
inline Free allowed(int mode, bool grabbed, unsigned taken)
{
    Free f;
    if (mode < Walking || mode >= Elsewhere) return f;
    f.menu = !(taken & bit(AeloPadGame::Start));
    // In first person the bumpers click, as a mouse does; in the pointer they click too.
    const bool hands = mode == Walking || (mode == Seated && !grabbed);
    f.emotes = hands && !(taken & bit(AeloPadGame::LeftShoulder));
    f.quick = hands && !(taken & bit(AeloPadGame::RightShoulder));
    f.phone = hands && !(taken & bit(AeloPadGame::DpadDown));
    return f;
}
// Buttons held as something opens or closes count again only once let go.
inline unsigned stillHeld(unsigned swallowed, unsigned down) { return swallowed & down; }

// ---- one step from the D-pad or a stick: x right, y up
struct Step
{
    int x = 0, y = 0;
    bool any() const { return x || y; }
};
inline Step dpad(unsigned down)
{
    using namespace AeloPadGame;
    return {((down & bit(DpadRight)) ? 1 : 0) - ((down & bit(DpadLeft)) ? 1 : 0),
            ((down & bit(DpadUp)) ? 1 : 0) - ((down & bit(DpadDown)) ? 1 : 0)};
}
// A stick past halfway steps the way it leans most. y is up.
constexpr float kStepFrom = .55f;
inline Step leaned(float x, float y)
{
    if (!std::isfinite(x) || !std::isfinite(y)) return {};
    const float across = std::fabs(x), up = std::fabs(y);
    if (std::max(across, up) < kStepFrom) return {};
    if (across > up) return {x > 0.f ? 1 : -1, 0};
    return {0, y > 0.f ? 1 : -1};
}
// Held, a step comes again: first after a pause, then quickly.
constexpr double kRepeatAfter = .38, kRepeatEvery = .085;
struct Repeat
{
    Step held;
    double next = 0.;
};
inline Step repeat(Repeat& r, Step now, double t)
{
    if (!now.any())
    {
        r = Repeat();
        return {};
    }
    if (now.x != r.held.x || now.y != r.held.y)
    {
        r.held = now;
        r.next = t + kRepeatAfter;
        return now;
    }
    if (t < r.next) return {};
    r.next = t + kRepeatEvery;
    return now;
}

// ---- what the menu and the quick wheel open
enum Item { Inventory, Outfits, People, Chats, Map, GoTo, Search, Photo, Phone, Emotes, Controller, Settings, FlyCam, kItems };
struct ItemInfo { const char* title; const char* says; };
constexpr ItemInfo kItemInfo[kItems] = {
    {"Inventory", "Everything you own"},
    {"Outfits", "Change how you look"},
    {"People", "Friends, groups, nearby"},
    {"Chats", "Your conversations"},
    {"Map", "The world and where you are"},
    {"Go to", "Places, landmarks, home"},
    {"Search", "People, places, events"},
    {"Photo", "Take a picture"},
    {"Phone", "Messages, music and more"},
    {"Emotes", "Your gestures"},
    {"Controller", "Buttons, sticks and buzz"},
    {"Settings", "Everything else"},
    {"Fly cam", "Fly the camera anywhere"},
};
// The game menu: four to a row.
constexpr int kColumns = 4;
constexpr int kMenuItems = 12;
constexpr int kMenu[kMenuItems] = {Inventory, Outfits, People, Chats, Map, GoTo, Search, Photo, Phone, Emotes, Controller, Settings};
// Where a step takes the chosen tile. Along a row it runs on into the next
// row, and round again at either end; up and down stay in the column.
inline int moved(int at, Step s, int columns, int count)
{
    if (count <= 0) return -1;
    columns = std::max(1, columns);
    at = std::clamp(at, 0, count - 1);
    if (s.x) at = ((at + s.x) % count + count) % count;
    if (s.y)
    {
        const int to = at - s.y * columns; // up is plus: a row up is a lower number
        if (to >= 0 && to < count) at = to;
        else if (s.y < 0 && at / columns < (count - 1) / columns) at = count - 1; // onto a shorter last row
    }
    return at;
}
// The tiles come in one after another as the menu opens.
inline float arriving(double since, int order)
{
    if (!std::isfinite(since)) return 1.f;
    return std::clamp(float((since - .022 * order) / .2), 0.f, 1.f);
}

// ---- the wheels: eight slices round the middle, the first straight up, then clockwise
constexpr float kPi = 3.14159265358979f;
constexpr int kSlices = 8;
constexpr int kQuick[kSlices] = {Map, Photo, Phone, People, Inventory, Outfits, FlyCam, GoTo};
// The slice a stick points at (x right, y up). At rest the last one stays chosen.
constexpr float kPointFrom = .5f;
inline int pointed(float x, float y, int was)
{
    if (!std::isfinite(x) || !std::isfinite(y)) return was;
    if (std::sqrt(x * x + y * y) < kPointFrom) return was;
    float angle = std::atan2(x, y); // 0 up, a quarter turn right is plus
    if (angle < 0.f) angle += 2.f * kPi;
    const float slice = 2.f * kPi / kSlices;
    const int at = int(std::floor(angle / slice + .5f)) % kSlices;
    if (was >= 0 && was < kSlices && at != was)
    {
        // A little give at the edge between two, so it never flickers.
        float off = std::fabs(angle - float(was) * slice);
        off = std::min(off, 2.f * kPi - off);
        if (off < slice * .62f) return was;
    }
    return at;
}
// Where slice i sits, as a direction: x right, y up.
inline float sliceX(int i) { return std::sin(float(i) * 2.f * kPi / kSlices); }
inline float sliceY(int i) { return std::cos(float(i) * 2.f * kPi / kSlices); }
// Held a moment the wheel shows; let go without pointing, quickly, and the
// last one happens again.
constexpr double kWheelAfter = .16, kTapWithin = .28;
struct Wheel
{
    bool down = false;
    double since = 0.;
    int chosen = -1;
    bool aimed = false; // a stick pointed at something since it opened
};
inline void begin(Wheel& w, double now)
{
    w = Wheel();
    w.down = true;
    w.since = now;
}
// Gives true when the chosen slice changed.
inline bool aim(Wheel& w, float x, float y)
{
    const int at = pointed(x, y, w.chosen);
    if (at < 0 || at == w.chosen) return false;
    w.chosen = at;
    w.aimed = true;
    return true;
}
inline bool shows(const Wheel& w, double now) { return w.down && (w.aimed || now - w.since >= kWheelAfter); }
enum Let { Choose, Again, Cancel };
inline Let let(const Wheel& w, double now)
{
    if (w.aimed && w.chosen >= 0) return Choose;
    return now - w.since <= kTapWithin ? Again : Cancel;
}
// The emote wheel: its moves first, then your active gestures, eight to a page.
enum Emote { Wave, Laugh, Clap, Bow, Dance, Shrug, Kiss, Peace, kEmotes };
constexpr const char* kEmoteNames[kEmotes] = {"Wave", "Laugh", "Clap", "Bow", "Dance", "Shrug", "Blow a kiss", "Peace"};
inline int pages(int gestures) { return 1 + std::max(0, gestures + kSlices - 1) / kSlices; }
// Which of your gestures a slice holds on a page: -1 on the moves page or past the end.
inline int gestureAt(int page, int slice, int gestures)
{
    if (page < 1 || slice < 0 || slice >= kSlices) return -1;
    const int i = (page - 1) * kSlices + slice;
    return i < gestures ? i : -1;
}

// ---- the pad in a window
// The left stick moves the pointer: slowly near the middle for small things, quickly at the edge.
constexpr float kPointerRest = .16f, kPointerSlow = 90.f, kPointerFast = 1250.f; // pixels a second
struct Nudge { float x = 0.f, y = 0.f; };
inline Nudge pointer(float x, float y, float dt)
{
    if (!std::isfinite(x) || !std::isfinite(y)) return {};
    const float length = std::sqrt(x * x + y * y);
    if (length <= kPointerRest) return {};
    const float size = std::min(1.f, (length - kPointerRest) / (1.f - kPointerRest));
    const float speed = kPointerSlow + (kPointerFast - kPointerSlow) * size * size;
    const float k = speed * AeloPadGame::frame(dt) / length;
    return {x * k, y * k};
}
constexpr float kNudge = 48.f; // the D-pad's step where there is nothing to step to
// The right stick scrolls under the pointer, as a wheel: plus is down, the first click at once.
constexpr float kScrollRest = .25f, kScrollSlow = 3.f, kScrollFast = 18.f; // clicks a second
struct Scroll { float carry = 0.f; bool on = false; };
inline int scrolled(Scroll& s, float up, float dt)
{
    if (!std::isfinite(up) || std::fabs(up) <= kScrollRest)
    {
        s = Scroll();
        return 0;
    }
    const float way = up > 0.f ? -1.f : 1.f;
    if (!s.on)
    {
        s.on = true;
        s.carry = way * .99f;
    }
    const float size = std::min(1.f, (std::fabs(up) - kScrollRest) / (1.f - kScrollRest));
    s.carry += way * (kScrollSlow + (kScrollFast - kScrollSlow) * size * size) * AeloPadGame::frame(dt);
    const int whole = int(s.carry);
    s.carry -= float(whole);
    return whole;
}
// A control on screen, as GL has it: top above bottom.
struct Box
{
    int left = 0, top = 0, right = 0, bottom = 0;
    int cx() const { return (left + right) / 2; }
    int cy() const { return (top + bottom) / 2; }
};
// The control a D-pad step goes to: the nearest one that way. One lined up
// with where you are wins: across always, up and down unless the other is
// wholly nearer. Among the rest, being farEdge along counts more than being off
// to the side.
struct Candidate
{
    int i = -1;
    bool lined = false;
    long long along = 0, farEdge = 0, score = 0;
};
inline bool beats(const Candidate& a, const Candidate& b, bool across)
{
    if (a.lined != b.lined)
    {
        const Candidate& in = a.lined ? a : b;
        const Candidate& out = a.lined ? b : a;
        const bool inWins = across || in.along < out.farEdge;
        return a.lined == inWins;
    }
    return a.score < b.score;
}
inline int nearest(const Box& from, const Box* boxes, int count, Step s)
{
    if (!s.any() || !boxes) return -1;
    Candidate best;
    for (int i = 0; i < count; ++i)
    {
        const Box& b = boxes[i];
        Candidate c;
        c.i = i;
        long long aside = 0;
        if (s.x)
        {
            if (s.x > 0 ? !(b.left >= from.cx() && b.cx() > from.cx()) : !(b.right <= from.cx() && b.cx() < from.cx())) continue;
            c.along = s.x > 0 ? std::max(0, b.left - from.right) : std::max(0, from.left - b.right);
            c.farEdge = s.x > 0 ? std::max(1, b.right - from.right) : std::max(1, from.left - b.left);
            c.lined = b.bottom < from.top && b.top > from.bottom;
            aside = c.lined ? 0 : std::abs(b.cy() - from.cy());
        }
        else
        {
            if (s.y > 0 ? !(b.bottom >= from.cy() && b.cy() > from.cy()) : !(b.top <= from.cy() && b.cy() < from.cy())) continue;
            c.along = s.y > 0 ? std::max(0, b.bottom - from.top) : std::max(0, from.bottom - b.top);
            c.farEdge = s.y > 0 ? std::max(1, b.top - from.top) : std::max(1, from.bottom - b.bottom);
            c.lined = b.left < from.right && b.right > from.left;
            aside = c.lined ? 0 : std::abs(b.cx() - from.cx());
        }
        c.score = 13 * c.along * c.along + aside * aside;
        if (best.i < 0 || beats(c, best, s.x != 0)) best = c;
    }
    return best.i;
}
// A press of A soon after the last, in the same place, is a double click.
constexpr double kTwiceWithin = .35;
constexpr int kTwiceNear = 6;
inline bool twice(double last, int lastX, int lastY, double now, int x, int y)
{
    return now - last <= kTwiceWithin && std::abs(x - lastX) <= kTwiceNear && std::abs(y - lastY) <= kTwiceNear;
}
// The bar along the bottom while the pad is in a window.
struct Hint { int glyph = -1; const char* says = ""; };
constexpr int kMostHints = 6;
inline int bar(bool pointing, bool search, Hint out[kMostHints])
{
    using namespace AeloPadGame;
    int n = 0;
    out[n++] = {GlyphSouth, pointing ? "Click" : "Choose"};
    out[n++] = {GlyphEast, "Back"};
    if (pointing) out[n++] = {GlyphNorth, "More"};
    if (search) out[n++] = {GlyphWest, "Search"};
    out[n++] = {GlyphView, "Next window"};
    out[n++] = {GlyphMenu, "Back to the world"};
    return n;
}
}
