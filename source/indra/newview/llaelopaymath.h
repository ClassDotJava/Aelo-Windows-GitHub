/** The Aelo pay note: its pattern and how it moves. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure maths with no viewer dependencies, so it can be tested on its own. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace AeloPayNote
{
inline constexpr float noteWidth = 380.f, noteHeight = 176.f;
inline constexpr float liftToPay = 70.f; // how far up the note is slid to pay

struct Point { float x, y; };
using Line = std::vector<Point>;

// Every person, group and object has a note of their own, always the same one.
inline int seedFrom(const std::uint8_t* bytes, size_t count)
{
    std::uint32_t hash = 2166136261u;
    for (size_t i = 0; i < count; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    return int(hash % 4093u);
}

// Fine rosettes around the portrait and waves along the bottom, like banknote
// engraving. Coordinates are inside the note, from its bottom left corner.
inline std::vector<Line> engrave(int seed)
{
    std::vector<Line> lines;
    const int petals = 5 + seed % 7, ripple = petals * 2 + seed % 5;
    constexpr float turn = 6.28318530718f;
    for (int ring = 0; ring < 8; ++ring)
    {
        Line line;
        for (int i = 0; i <= 144; ++i)
        {
            const float t = float(i) / 144.f * turn;
            const float r = 64.f + 13.f * std::sin(float(petals) * t + float(ring) * .7f)
                + 6.f * std::cos(float(ripple) * t - float(ring) * .5f);
            line.push_back({noteWidth - 68.f + r * std::cos(t), noteHeight * .5f + r * std::sin(t)});
        }
        lines.push_back(std::move(line));
    }
    for (int wave = 0; wave < 6; ++wave)
    {
        Line line;
        for (float x = 12.f; x <= noteWidth - 12.f; x += 5.f)
            line.push_back({x, 42.f + 14.f * std::sin(x / float(17 + seed % 12) + float(wave) * .9f)});
        lines.push_back(std::move(line));
    }
    return lines;
}

struct Place { float x = 0.f, y = 0.f, scaleX = 1.f, scaleY = 1.f, degrees = 0.f, alpha = 1.f; };

// 0 shows the front, 1 the back. The note turns over its middle, like a card.
inline bool backShown(float flip) { return flip > .5f; }
inline float flipHeight(float flip) { return std::max(.02f, std::abs(std::cos(3.14159265f * std::clamp(flip, 0.f, 1.f)))); }

// From where it was let go to the middle of the portrait, shrinking as it goes.
inline Place fly(Place from, float toX, float toY, float t)
{
    t = std::clamp(t, 0.f, 1.f);
    const float ease = t * t * (3.f - 2.f * t);
    Place place;
    place.x = from.x + (toX - from.x) * ease;
    place.y = from.y + (toY - from.y) * ease;
    place.scaleX = from.scaleX + (.16f - from.scaleX) * ease;
    place.scaleY = from.scaleY + (.16f - from.scaleY) * ease;
    place.degrees = from.degrees * (1.f - ease) + 5.f * std::sin(3.14159265f * t);
    place.alpha = 1.f - std::clamp((t - .72f) / .28f, 0.f, 1.f);
    return place;
}

// 12345 -> "12,345"
inline std::string grouped(long long value)
{
    std::string digits = std::to_string(std::max(0ll, value));
    for (int at = int(digits.size()) - 3; at > 0; at -= 3) digits.insert(size_t(at), 1, ',');
    return digits;
}

// The amount rolls: only the digits that change move. Columns count from the
// right, so 100 becoming 1,100 keeps the last three still.
struct Roll
{
    static constexpr size_t columns = 14;
    std::string now, before;
    std::array<float, columns> turn{}; // 0 just changed, 1 settled

    static char at(const std::string& text, size_t column) { return column < text.size() ? text[text.size() - 1 - column] : ' '; }
    void show(const std::string& text, bool instantly)
    {
        if (text == now) return;
        for (size_t i = 0; i < columns; ++i)
        {
            if (instantly) turn[i] = 1.f;
            else if (at(text, i) != at(now, i)) turn[i] = 0.f;
        }
        before = now;
        now = text;
    }
    void step(float seconds)
    {
        for (size_t i = 0; i < columns; ++i) // the last digit leads, the rest follow
            turn[i] = std::min(1.f, turn[i] + seconds / (.2f + .025f * float(std::min<size_t>(i, 6))));
    }
    bool settled() const { return std::all_of(turn.begin(), turn.end(), [](float t) { return t >= 1.f; }); }
};

// What may happen next. Money leaves exactly once for each note.
enum class Stage { Write, Check, Sent };
inline constexpr int askAbove = 200; // larger amounts are asked about first

enum class Next { Nothing, Ask, Pay };
inline Next next(Stage stage, long long amount, long long balance, bool ready)
{
    if (!ready || stage == Stage::Sent || amount < 0 || amount > balance) return Next::Nothing;
    if (stage == Stage::Write && amount > askAbove) return Next::Ask;
    return Next::Pay;
}
}
