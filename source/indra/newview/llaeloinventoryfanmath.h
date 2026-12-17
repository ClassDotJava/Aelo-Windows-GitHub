/** Where things go in the inventory: folder cards, rows, the panels that fan
 * out while you drag, and the card you carry. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Plain C++, so all of it can be tested without the viewer. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloInventoryFan
{
struct Box
{
    float left = 0.f, top = 0.f, right = 0.f, bottom = 0.f;
    float width() const { return right - left; }
};

// Everything in the list, measured down from its top: folder cards first when
// browsing, then rows. Without browsing there are only rows.
struct Layout
{
    static constexpr float side = 14.f, gap = 12.f, heading = 30.f, cardTall = 146.f, cardLeast = 140.f;
    bool browsing = false;
    int cards = 0, count = 0, columns = 1;
    float width = 0.f, rowTall = 28.f;

    void arrange(bool browse, int folders, int all, float wide)
    {
        browsing = browse;
        cards = browse ? folders : 0;
        count = all;
        width = wide;
        rowTall = browse ? 34.f : 28.f;
        columns = std::min(6, std::max(1, int((inner() + gap) / (cardLeast + gap))));
    }
    float inner() const { return std::max(1.f, width - side * 2.f - 6.f); }
    float cardWide() const { return (inner() - gap * float(columns - 1)) / float(columns); }
    int lines() const { return (cards + columns - 1) / columns; }
    float cardsTop() const { return 6.f + heading; }
    float itemsHeading() const { return cards ? cardsTop() + float(lines()) * (cardTall + gap) : 6.f; }
    float rowsTop() const { return browsing ? itemsHeading() + heading : 4.f; }
    float tall() const { return count > cards || !browsing ? rowsTop() + float(count - cards) * rowTall + 6.f : itemsHeading() + 6.f; }
    Box at(int i) const
    {
        if (i < cards)
        {
            const float left = side + float(i % columns) * (cardWide() + gap), top = cardsTop() + float(i / columns) * (cardTall + gap);
            return {left, top, left + cardWide(), top + cardTall};
        }
        const float top = rowsTop() + float(i - cards) * rowTall;
        return {6.f, top, width - 12.f, top + rowTall};
    }
    // What is at this place, or -1.
    int under(float x, float down) const
    {
        if (x >= width - 12.f) return -1;
        if (down >= rowsTop())
        {
            const int i = cards + int((down - rowsTop()) / rowTall);
            return i < count ? i : -1;
        }
        if (!cards || down < cardsTop() || x < side) return -1;
        const int line = int((down - cardsTop()) / (cardTall + gap)), column = int((x - side) / (cardWide() + gap));
        const int i = line * columns + column;
        if (line >= lines() || column >= columns || i >= cards) return -1;
        const Box box = at(i);
        return x < box.right && down < box.bottom ? i : -1;
    }
    // The first row to draw at this scroll.
    int first(float scroll) const { return std::max(cards, cards + int((scroll - rowsTop()) / rowTall) - 1); }
    // One up or down: cards move by a line, rows by one.
    int next(int i, int by) const
    {
        if (count <= 0) return -1;
        if (i < 0) return 0;
        if (i >= cards) return std::min(count - 1, std::max(0, i + by));
        const int to = i + by * columns;
        if (to < 0) return i;
        return to < cards ? to : i / columns < lines() - 1 ? cards - 1 : std::min(count - 1, cards);
    }
    // Moves as little as it can to bring one into view.
    float reveal(float scroll, int i, float view) const
    {
        const Box box = at(i);
        const float top = box.top - rowsMargin(), bottom = box.bottom - rowsMargin();
        if (top < scroll) return i == 0 ? 0.f : top;
        return bottom > scroll + view ? bottom - view : scroll;
    }
    float rowsMargin() const { return browsing ? 0.f : 4.f; }
};

// A panel beside what it came from: on the right, or on the left where the
// screen ends. It never leaves the screen. `screen` has top > bottom.
struct Placed { Box box; bool left = false; };
inline Placed beside(const Box& from, float wide, float tall, const Box& screen, bool goingLeft)
{
    const bool fitsRight = from.right + 6.f + wide <= screen.right - 4.f, fitsLeft = from.left - 6.f - wide >= screen.left + 4.f;
    const bool left = goingLeft ? fitsLeft || !fitsRight : !fitsRight && fitsLeft;
    float x = left ? from.left - 6.f - wide : from.right + 6.f;
    x = std::max(screen.left + 4.f, std::min(x, screen.right - 4.f - wide));
    const float top = std::max(screen.bottom + 6.f + tall, std::min(from.top + 8.f, screen.top - 6.f));
    return {{x, top, x + wide, top - tall}, left};
}

// Deciding when a folder opens. It opens when you rest on it. While you head
// for the panel that is already open, folders you brush past stay shut.
struct Dwell
{
    int level = -2;          // -1 the window, 0 the first panel, ...
    unsigned long long key = 0;
    double since = 0.;
    float pace = 0.f, lastX = 0.f;

    // `toward` is +1 when the open panel is on the right, -1 left, 0 none.
    void move(float x, float dt, int toward)
    {
        dt = std::max(dt, .001f);
        pace += ((x - lastX) / dt * float(toward) - pace) * (1.f - std::exp(-dt * 14.f));
        lastX = x;
    }
    bool heading() const { return pace > 25.f; }
    // True once it has rested here long enough.
    bool rested(int nowLevel, unsigned long long nowKey, bool otherOpen, double now)
    {
        if (nowLevel != level || nowKey != key || (otherOpen && heading())) { level = nowLevel; key = nowKey; since = now; }
        return key != 0 && now - since > (level < 0 ? .34 : .19);
    }
};

// The card you carry: it trails the pointer a little and leans into the speed.
struct Carried
{
    float x = 0.f, y = 0.f, lean = 0.f;
    void start(float px, float py) { x = px - 24.f; y = py + 14.f; lean = 0.f; }
    void move(float px, float py, float dt, bool still)
    {
        dt = std::min(std::max(dt, .001f), .05f);
        const float toX = px + 16.f, toY = py - 17.f;
        if (still) { x = toX; y = toY; lean = 0.f; return; }
        const float pull = 1.f - std::exp(-dt * 26.f), before = x;
        x += (toX - x) * pull;
        y += (toY - y) * pull;
        const float speed = (x - before) / dt;
        // Counter-clockwise is up here, so leaning right is negative.
        const float want = -std::min(13.f, std::max(-13.f, -2.5f + speed * .011f));
        lean += (want - lean) * (1.f - std::exp(-dt * 11.f));
    }
};
}
