/** Where things go in the Animation Override window, full and compact.
 * No viewer types here, so the layout is tested on its own.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace AeloAOView
{
// Left, bottom, right, top: the window's own points, counted up from its bottom edge.
struct Box
{
    int l = 0, b = 0, r = 0, t = 0;
    bool has(int x, int y) const { return x >= l && x < r && y >= b && y < t; }
    bool empty() const { return r <= l || t <= b; }
    int w() const { return r - l; }
    int h() const { return t - b; }
    int cx() const { return (l + r) / 2; }
    int cy() const { return (b + t) / 2; }
};
inline Box sized(int left, int top, int width, int height) { return {left, top - height, left + width, top}; }
inline Box around(int cx, int cy, int width, int height)
{
    return {cx - width / 2, cy - height / 2, cx - width / 2 + width, cy - height / 2 + height};
}

inline constexpr int kFullW = 600, kFullH = 620, kCompactW = 320, kCompactH = 104, kHeader = 52;
inline constexpr int kRow = 30, kMove = 21, kOption = 40;

// The window on its way between the two sizes: 0 is full, 1 is compact. One
// layout has gone before the other comes, so they never show through each other.
struct Size { int w, h; };
inline float unit(float value) { return std::min(std::max(value, 0.f), 1.f); }
inline Size size(float compact)
{
    compact = unit(compact);
    return {int(std::lround(kFullW + (kCompactW - kFullW) * compact)), int(std::lround(kFullH + (kCompactH - kFullH) * compact))};
}
inline float fullAlpha(float compact) { return unit(1.f - unit(compact) * 2.5f); }
inline float compactAlpha(float compact) { return unit((unit(compact) - .5f) * 2.5f); }

// Every movement, in the order people think of them. A new kind starts a new block.
struct Movement { const char* state; int kind; };
inline constexpr std::array<Movement, 18> movements{{
    {"Standing", 0}, {"Walking", 0}, {"Running", 0}, {"Crouching", 0}, {"Crouch walking", 0},
    {"Turning left", 0}, {"Turning right", 0},
    {"Sitting", 1}, {"Ground sitting", 1},
    {"Flying", 2}, {"Hovering", 2}, {"Flying up", 2}, {"Flying down", 2},
    {"Pre-jump", 3}, {"Jumping", 3}, {"Falling", 3}, {"Landing", 3},
    {"Typing", 4}}};
inline int indexOf(const std::string& state)
{
    for (int i = 0; i < int(movements.size()); ++i) if (state == movements[i].state) return i;
    return -1;
}
// The switches that belong to a movement. The others have none, and their list gets the room.
inline bool stands(const std::string& state) { return state == "Standing"; }
inline bool seated(const std::string& state) { return state == "Sitting" || state == "Ground sitting"; }

struct Full
{
    Box compact, close;                                // header keys
    Box hero, power, words, previous, next;            // on or off, what plays now, the stand before and after
    Box sets, view, add;                               // the row of sets, the part its chips scroll in, the new-set key
    std::vector<Box> chips;                            // one per set; scrolled ones lie outside `view`
    int chipsWide = 0;
    std::array<Box, 18> moves;
    Box card, shuffle, retry, list;
    Box cycle, fewer, seconds, more, random, sits;     // empty where the movement has no such switch
    Box status, bring, inventory;
};

// chipWidths: each set's chip, padding included. chipScroll: how far the row is scrolled.
inline Full full(const std::vector<int>& chipWidths, int chipScroll, const std::string& movement, int w = kFullW, int h = kFullH)
{
    Full f;
    f.close = sized(w - 40, h - 12, 28, 28);
    f.compact = sized(w - 72, h - 12, 28, 28);

    f.hero = {16, h - kHeader - 64, w - 16, h - kHeader - 8};
    f.power = around(56, f.hero.cy(), 52, 28);
    f.next = around(f.hero.r - 27, f.hero.cy(), 30, 30);
    f.previous = around(f.next.l - 19, f.hero.cy(), 30, 30);
    f.words = {f.power.r + 14, f.hero.b + 6, f.previous.l - 12, f.hero.t - 6};

    f.sets = {16, f.hero.b - 38, w - 16, f.hero.b - 8};
    f.add = sized(f.sets.r - 28, f.sets.t - 1, 28, 28);
    f.view = {f.sets.l + 36, f.sets.b, f.add.l - 8, f.sets.t};
    int x = f.view.l - chipScroll;
    for (const int wide : chipWidths)
    {
        f.chips.push_back({x, f.sets.b + 2, x + wide, f.sets.t - 2});
        x += wide + 6;
        f.chipsWide += wide + 6;
    }
    f.chipsWide = std::max(0, f.chipsWide - 6);

    const int top = f.sets.b - 8, bottom = 44;
    int y = top;
    for (int i = 0; i < int(movements.size()); ++i)
    {
        if (i && movements[i].kind != movements[i - 1].kind) y -= 7;
        f.moves[i] = {16, y - kMove, 196, y};
        y -= kMove;
    }

    f.card = {208, bottom, w - 16, top};
    f.shuffle = sized(f.card.r - 38, f.card.t - 6, 28, 28);
    f.retry = sized(f.shuffle.l - 98, f.card.t - 6, 92, 28);
    int floor = f.card.b + 6;
    const auto option = [&] { const Box row{f.card.l + 8, floor, f.card.r - 8, floor + kOption}; floor += kOption; return row; };
    if (stands(movement))
    {
        f.random = option();
        f.cycle = option();
        // Left of the switch: fewer, the seconds, more.
        f.more = around(f.cycle.r - 75, f.cycle.cy(), 26, 26);
        f.seconds = {f.more.l - 48, f.cycle.cy() - 13, f.more.l, f.cycle.cy() + 13};
        f.fewer = around(f.seconds.l - 13, f.cycle.cy(), 26, 26);
    }
    else if (seated(movement)) f.sits = option();
    if (floor != f.card.b + 6) floor += 6;
    f.list = {f.card.l + 6, floor, f.card.r - 6, f.card.t - 40};

    f.inventory = sized(w - 16 - 86, 36, 86, 26);
    f.bring = sized(f.inventory.l - 8 - 158, 36, 158, 26);
    f.status = {16, 10, f.bring.l - 12, 36};
    return f;
}

// The animations of one movement, in a list that scrolls.
inline int mostScroll(int rows, const Box& list) { return std::max(0, rows * kRow - list.h()); }
inline Box rowBox(const Box& list, int index, int scroll)
{
    const int top = list.t - index * kRow + scroll;
    return {list.l, top - kRow, list.r, top};
}
inline int rowAt(const Box& list, int x, int y, int scroll, int rows)
{
    if (!list.has(x, y)) return -1;
    const int index = (list.t + scroll - y - 1) / kRow;
    return index >= 0 && index < rows ? index : -1;
}
// The key at the end of a row that takes the animation out of the set.
inline Box removeKey(const Box& row) { return around(row.r - 18, row.cy(), 24, 24); }
// Scrolls just enough for one thing to be in view: a chip in its row, a row in its list.
inline int reveal(int scroll, int from, int to, int room, int most)
{
    if (from < scroll) scroll = from;
    else if (to > scroll + room) scroll = to - room;
    return std::min(std::max(scroll, 0), std::max(most, 0));
}

struct Compact { Box power, words, expand, close, setBefore, set, setAfter, previous, next, shuffle; };
inline Compact compact(int w = kCompactW, int h = kCompactH)
{
    Compact c;
    const int high = h - 26, low = 26;
    c.close = sized(w - 40, h - 12, 28, 28);
    c.expand = sized(w - 72, h - 12, 28, 28);
    c.power = around(37, high, 46, 24);
    c.words = {c.power.r + 12, high - 18, c.expand.l - 8, high + 18};
    c.shuffle = around(w - 28, low, 28, 28);
    c.next = around(c.shuffle.l - 18, low, 28, 28);
    c.previous = around(c.next.l - 16, low, 28, 28);
    c.setBefore = sized(12, low + 14, 24, 28);
    c.setAfter = sized(c.previous.l - 36, low + 14, 24, 28);
    c.set = {c.setBefore.r, low - 14, c.setAfter.l, low + 14};
    return c;
}

// The set before or after this one, going round at the ends.
inline int turn(int index, int count, int step)
{
    if (count <= 0) return -1;
    return ((std::max(index, 0) + step) % count + count) % count;
}
// How long a stand lasts: fives, from 5 seconds to 5 minutes.
inline int stepSeconds(float seconds, int direction)
{
    if (!(seconds == seconds)) seconds = 30.f;
    const int fives = int(std::lround(std::min(std::max(seconds, 5.f), 300.f) / 5.f)) * 5;
    return std::min(std::max(fives + 5 * direction, 5), 300);
}
// A row's label says when it is the one playing. The list shows that with a mark instead.
inline bool playing(std::string& label)
{
    static const std::string mark = " \xC2\xB7 Playing";
    if (label.size() < mark.size() || label.compare(label.size() - mark.size(), mark.size(), mark)) return false;
    label.erase(label.size() - mark.size());
    return true;
}
// The engine's own line, without the words the big switch already says.
inline std::string tidy(std::string status)
{
    for (const char* lead : {"AO on / ", "AO on \xC2\xB7 ", "AO on"})
    {
        const std::string start(lead);
        if (status.compare(0, start.size(), start) == 0) { status.erase(0, start.size()); break; }
    }
    if (!status.empty() && status[0] >= 'a' && status[0] <= 'z') status[0] = char(status[0] - 'a' + 'A');
    return status;
}
}
