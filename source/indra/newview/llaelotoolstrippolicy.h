/** Tools you put on a HUD yourself, and what a tool does when it lands there.
 * Pure rules: no viewer types. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Every HUD takes tools by drag and drop. The round layouts and the premium
 * themes have their docks. A Signature HUD is one painting, so a tool dropped
 * on it becomes one more thing of that painting: a paper lantern, a framed
 * picture on its chain, a card in the hand. The HUD says where its artwork
 * has room (its seats) and paints each tool there itself; these rules keep
 * the order, find the seat under the pointer and time the arrival.
 *
 * A tool that lands does something that belongs to its theme: paint for
 * Graffiti, a spark for Switchboard, cut paper for Papercraft. Everything is
 * worked out from the time since the drop, so nothing is kept from frame to
 * frame. */
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

namespace AeloToolStrip
{
constexpr int kMost = 10; // tools one Signature HUD holds

struct Box
{
    int l = 0, b = 0, r = 0, t = 0;
    bool has(int x, int y) const { return x >= l && x < r && y >= b && y < t; }
    bool empty() const { return r <= l || t <= b; }
    int cx() const { return (l + r) / 2; }
    int cy() const { return (b + t) / 2; }
};

struct Plan
{
    int tools = 0;
    Box bounds;
    std::vector<Box> keys; // one for each tool, then the open place while customizing
};

// How many seats to ask the HUD for.
inline int places(int tools, bool customizing)
{
    const int have = std::clamp(tools, 0, kMost);
    return have + (customizing && have < kMost ? 1 : 0);
}

// The HUD said where its artwork has room. Keep the seats that are real, in its order.
inline Plan seated(int tools, bool customizing, const std::vector<Box>& seats)
{
    Plan p;
    int have = 0;
    while (have < int(seats.size()) && have < kMost + 1 && !seats[size_t(have)].empty()) ++have;
    p.tools = std::clamp(tools, 0, std::min(kMost, have));
    const int shown = std::min(have, places(p.tools, customizing && tools <= p.tools));
    for (int i = 0; i < shown; ++i)
    {
        const Box& seat = seats[size_t(i)];
        p.keys.push_back(seat);
        p.bounds = i ? Box{std::min(p.bounds.l, seat.l), std::min(p.bounds.b, seat.b), std::max(p.bounds.r, seat.r), std::max(p.bounds.t, seat.t)} : seat;
    }
    return p;
}

inline int keyAt(const Plan& p, int x, int y)
{
    for (int i = 0; i < p.tools && i < int(p.keys.size()); ++i)
        if (p.keys[size_t(i)].has(x, y)) return i;
    return -1;
}

// The seat a held tool would take: the one closest to it. Seats can stand in a
// row, hang at two heights or lie round a dial, so this goes by distance.
inline int rankAt(const Plan& p, int x, int y)
{
    int best = -1;
    long least = 0;
    for (int i = 0; i < int(p.keys.size()); ++i)
    {
        const long dx = p.keys[size_t(i)].cx() - x, dy = p.keys[size_t(i)].cy() - y;
        const long d = dx * dx + dy * dy;
        if (best < 0 || d < least) { best = i; least = d; }
    }
    return best;
}

// A drop is taken a little way outside a seat too: nobody aims at a few points.
inline bool reaches(const Plan& p, int x, int y, int slack = 30)
{
    for (const Box& key : p.keys)
        if (x >= key.l - slack && x < key.r + slack && y >= key.b - slack && y < key.t + slack) return true;
    return false;
}

// Put a tool on a seat. One already there moves to that seat and the rest close
// up or make room; a full HUD takes no more. Under 0 means the next free seat.
inline bool put(std::vector<std::string>& tools, const std::string& name, int rank)
{
    if (name.empty()) return false;
    const auto old = std::find(tools.begin(), tools.end(), name);
    const int from = old == tools.end() ? -1 : int(old - tools.begin());
    if (from < 0 && int(tools.size()) >= kMost) return false;
    if (from >= 0)
    {
        const int to = rank < 0 ? int(tools.size()) - 1 : std::min(rank, int(tools.size()) - 1);
        if (to == from) return false;
        tools.erase(old);
        tools.insert(tools.begin() + to, name);
        return true;
    }
    tools.insert(tools.begin() + (rank < 0 ? int(tools.size()) : std::min(rank, int(tools.size()))), name);
    return true;
}

inline bool take(std::vector<std::string>& tools, const std::string& name)
{
    const auto old = std::find(tools.begin(), tools.end(), name);
    if (old == tools.end()) return false;
    tools.erase(old);
    return true;
}
}

// What a HUD is told about one seat when it paints it.
namespace AeloToolSeat
{
struct Face
{
    int rank = 0, count = 0; // which seat this is, of how many tools
    float age = -1.f;        // seconds since the tool landed here; under 0 once that is long over
    float heat = 0.f;        // 0 to 1 as the pointer comes over it
    bool open = false;       // the empty seat a new tool would take
    bool target = false;     // a carried tool is over this seat
    bool down = false;       // pressed
    bool held = false;       // being carried away: only its shadow is left here
    bool carried = false;    // this is the tool in the hand, at the pointer
    bool still = false;      // less motion was asked for
};

inline float unit(float v) { return std::clamp(v, 0.f, 1.f); }
inline float ease(float v) { v = unit(v); return v * v * (3.f - 2.f * v); }
inline bool arriving(const Face& f) { return f.age >= 0.f && !f.still; }

// 0 at the drop, 1 once it has arrived. Always 1 for a tool that was here already.
inline float arrived(const Face& f, float seconds) { return arriving(f) ? ease(f.age / seconds) : 1.f; }

// What is left of the commotion after a drop: 1 at first, 0 when it is over.
inline float ringing(const Face& f, float seconds) { return arriving(f) ? unit(1.f - f.age / seconds) : 0.f; }

// Something hung up and let go at one side: 1 to -1 and to rest, in so many swings.
inline float swing(const Face& f, float swings, float seconds)
{
    const float left = ringing(f, seconds);
    return left * left * std::cos(f.age / seconds * swings * 6.2831853f);
}

// Something dropped that bounces twice: the height it still has, from 1 to 0.
inline float fall(const Face& f, float seconds)
{
    const float left = ringing(f, seconds);
    return left * left * std::abs(std::cos((1.f - left) * 2.5f * 3.14159265f));
}

// Something pressed down hard: it starts large, lands a little flat and comes back to 1.
inline float press(const Face& f, float seconds)
{
    if (!arriving(f) || f.age >= seconds) return 1.f;
    const float t = f.age / seconds;
    return t < .35f ? 1.9f - .98f * ease(t / .35f) : .92f + .08f * ease((t - .35f) / .65f);
}

// Parts that come one after another: part i of n, each taking a share of the time.
inline float part(const Face& f, int i, int n, float seconds)
{
    if (!arriving(f)) return 1.f;
    const float each = seconds / float(std::max(1, n));
    return ease((f.age - each * float(i) * .8f) / each);
}
}

namespace AeloDropFx
{
enum class Kind { Pulse, Spray, Spark, Paper, Wisp, Stamp, Ripple, Liquid, Wave, Flash, Stars, Cards, Survey, Petals };
enum class Shape { Dot, Square, Streak, Ring, Star, Card, Bar, Frame, Heart, Leaf };

struct Bit
{
    Shape shape = Shape::Dot;
    float x = 0.f, y = 0.f, vx = 0.f, vy = 0.f, pull = 0.f; // points, points a second, and how hard it falls
    float size = 4.f, grow = 0.f, spin = 0.f, turn = 0.f, sway = 0.f;
    float born = 0.f, life = .6f, glow = 1.f;
    unsigned tint = 0; // 0xRRGGBB; 0 takes the theme's own accent
};

struct Burst
{
    std::vector<Bit> bits;
    float life = 0.f; // seconds until the last of it has gone
    float pop = 0.f;  // how far the tool itself jumps as it lands
};

struct Seen { float x = 0.f, y = 0.f, size = 0.f, angle = 0.f, alpha = 0.f; };

// What matches each theme. Signature HUDs come first, then the premium themes.
inline Kind kindFor(std::string_view theme)
{
    struct Row { std::string_view id; Kind kind; };
    static constexpr Row rows[] = {
        {"graffiti", Kind::Spray}, {"switchboard", Kind::Spark}, {"papercraft", Kind::Paper},
        {"ghostlight", Kind::Wisp}, {"typeset", Kind::Stamp}, {"drift", Kind::Ripple},
        {"murmur", Kind::Paper},
        {"thorn", Kind::Flash},
        {"vesper", Kind::Wisp},
        {"seam", Kind::Flash},
        {"void", Kind::Stars},
        {"paradox", Kind::Ripple},
        {"chroma", Kind::Liquid}, {"frequency", Kind::Wave}, {"mono", Kind::Flash},
        {"rift", Kind::Stars}, {"wildcard", Kind::Cards}, {"trace", Kind::Survey},
        {"koi_garden", Kind::Petals}, {"sakura_daydream", Kind::Petals}, {"pixel_blush", Kind::Paper},
        {"paper_district", Kind::Paper}, {"contact_sheet", Kind::Flash}, {"ink_mischief", Kind::Stamp},
        {"glasshouse", Kind::Ripple}, {"isoline", Kind::Ripple}, {"isoline_dark", Kind::Ripple},
        {"meridian", Kind::Spark},
    };
    for (const auto& row : rows)
        if (row.id == theme) return row.kind;
    return Kind::Pulse;
}

// Each theme's own colours. Pulse has none: it takes the accent of the theme that is on.
inline const std::vector<unsigned>& tints(Kind kind)
{
    static const std::vector<unsigned> sets[] = {
        {0},                                                        // Pulse
        {0xd9ff1b, 0xff267b, 0x22efff, 0xfff3d6},                   // Spray
        {0xffbc46, 0xffe8b5, 0x89f2dc},                             // Spark
        {0xa13324, 0x3f7f78, 0xe0a83c, 0xfff1d5, 0x172744},         // Paper
        {0x97f5e9, 0xf2fffa, 0xebca87},                             // Wisp
        {0x16130f, 0xc7372f},                                       // Stamp
        {0xffffff, 0xcfd8ff, 0x9fb4ff},                             // Ripple
        {0xff4d6d, 0xffb03b, 0xffe74c, 0x3ddc97, 0x3db8ff, 0xa06cff}, // Liquid
        {0x61e6ff, 0xad91ff, 0xffb666},                             // Wave
        {0xf9f9fa, 0xb8b9be},                                       // Flash
        {0x94e9ff, 0xc9bdff, 0xffbea4, 0xf7f5ff},                   // Stars
        {0xfff2cf, 0x8b1826, 0xf4d28f},                             // Cards
        {0xeafff5, 0xc5a4ff, 0xb7d6c7},                             // Survey
        {0xffb7c9, 0xffd9e2, 0xbfe6ff},                             // Petals
    };
    return sets[size_t(kind)];
}

// A theme's own show: one of the kinds above in that theme's colours, and for
// some a piece of their own (hearts, leaves, pixels) in place of the loose
// dots and stars. No colours: the kind keeps its own.
struct Show
{
    Kind kind = Kind::Pulse;
    std::vector<unsigned> tints; // in the kind's own order; the last is the lightest
    Shape piece = Shape::Dot;
    bool own = false;            // loose pieces become `piece`
};

inline Show showFor(std::string_view theme)
{
    struct Row { std::string_view id; Show show; };
    static const std::vector<Row> rows = {
        // Signature themes that keep their docks.
        {"isoline", {Kind::Ripple, {0x111318, 0x39424f, 0x7a8699}}},
        {"isoline_dark", {Kind::Ripple, {0xffffff, 0xcfd8ff, 0x9fb4ff}}},
        {"meridian", {Kind::Spark, {0xf2c14e, 0xfff0c2, 0x8fd3ff}}},
        {"sidekick", {Kind::Stars, {0xffd23f, 0xff4b3e, 0x3d8bff, 0xffffff}}},
        // Premium themes.
        {"mecha_pulse", {Kind::Survey, {0x4de8ff, 0xff7a2e, 0xe8f6ff}}},
        {"crimson_court", {Kind::Stars, {0xd4263a, 0xf0c46a, 0xb3122a, 0xfff0d0}}},
        {"deep_current", {Kind::Ripple, {0x38d6c9, 0x2a8cff, 0xd8fbff}}},
        {"velvet_hour", {Kind::Wisp, {0xffb35a, 0xffe7c2, 0xd96a8f}}},
        {"glasshouse", {Kind::Petals, {0x7fd18b, 0xcdeecb, 0xf5fff0}, Shape::Leaf, true}},
        {"gothic_eclipse", {Kind::Wisp, {0x9b5cff, 0xd9c8ff, 0xff4f7a}}},
        {"lofi_afterhours", {Kind::Wave, {0xff9e6b, 0xb48cff, 0xffe2b8}}},
        {"sakura_daydream", {Kind::Petals, {0xffb7c9, 0xffd9e2, 0xfff5f8}}},
        {"velvet_senpai", {Kind::Petals, {0xc9a6ff, 0xffc4dc, 0xfff6fb}, Shape::Heart, true}},
        {"static_hearts", {Kind::Survey, {0xff4f9a, 0x5cf2ff, 0xffffff}, Shape::Heart, true}},
        {"seaside_reverie", {Kind::Ripple, {0x7fd6e8, 0xffd9a8, 0xffffff}}},
        {"cozy_breeze", {Kind::Petals, {0xe8c27a, 0x9fd8cf, 0xfff8e8}, Shape::Leaf, true}},
        {"dreem", {Kind::Stars, {0xffc9de, 0xcfe0ff, 0xfff3b8, 0xffffff}}},
        {"moonveil", {Kind::Wisp, {0xcfd8ff, 0xf4f6ff, 0x9fb4ff}}},
        {"contact_sheet", {Kind::Flash, {0xf9f9fa, 0xffd23f}}},
        // HUD packs.
        {"arcade_cabinet", {Kind::Paper, {0xff3d6e, 0x3df2ff, 0xffe14a, 0x7dff6b, 0xffffff}, Shape::Square, true}},
        {"paper_district", {Kind::Paper, {0xd9583b, 0x2f6f8f, 0xf2c14e, 0xfff4dc, 0x24324a}}},
        {"sample_room", {Kind::Wave, {0xff7a59, 0x59d2ff, 0xf7f3ea}}},
        {"night_service", {Kind::Spark, {0xffc56b, 0xfff1d6, 0xff6b6b}}},
        {"kitty_hotline", {Kind::Stars, {0xff8fc0, 0xffd1e6, 0xffb3d1, 0xffffff}, Shape::Heart, true}},
        {"chromaforge", {Kind::Spark, {0xff8a3d, 0xffd27a, 0x8fd3ff}}},
        {"lumen_grove", {Kind::Wisp, {0xb8ff8f, 0xfff7a8, 0x7fe3c4}}},
        {"sunstone_relay", {Kind::Spark, {0xffb347, 0xfff0c9, 0xff7847}}},
        {"pixel_blush", {Kind::Paper, {0xff9fc6, 0xb9a6ff, 0x9fe8ff, 0xffffff, 0xffd1e6}, Shape::Square, true}},
        {"ink_mischief", {Kind::Stamp, {0x16130f, 0x6b3fd6}}},
    };
    for (const auto& row : rows)
        if (row.id == theme) return row.show;
    Show plain;
    plain.kind = kindFor(theme);
    return plain;
}

// One of the kind's colours as the show has it: the same place in the show's
// list, and its lightest for a highlight the kind paints in a colour of its own.
inline unsigned shown(const Show& show, unsigned tint)
{
    if (!tint || show.tints.empty()) return tint;
    const auto& set = tints(show.kind);
    const auto found = std::find(set.begin(), set.end(), tint);
    return found == set.end() ? show.tints.back() : show.tints[size_t(found - set.begin()) % show.tints.size()];
}

inline void dress(const Show& show, Bit& bit)
{
    bit.tint = shown(show, bit.tint);
    if (show.own && (bit.shape == Shape::Dot || bit.shape == Shape::Square || bit.shape == Shape::Star) && bit.grow > -20.f) // not the flash that shrinks away
    {
        bit.shape = show.piece;
        bit.size = std::max(bit.size, 4.f);
    }
}

namespace detail
{
struct Dice
{
    unsigned state;
    float next() { state = state * 1664525u + 1013904223u; return float((state >> 8) & 0xffffu) / 65535.f; }
    float in(float low, float high) { return low + (high - low) * next(); }
    unsigned pick(const std::vector<unsigned>& from) { return from[size_t(next() * 65534.f) % from.size()]; }
};

inline Bit ring(unsigned tint, float born, float grow, float life, float glow = .9f, float size = 16.f)
{
    Bit b;
    b.shape = Shape::Ring; b.tint = tint; b.born = born; b.grow = grow; b.life = life; b.glow = glow; b.size = size;
    return b;
}

// Thrown out from the middle: between two angles, counted from straight right.
inline Bit thrown(Dice& dice, Shape shape, unsigned tint, float fromAngle, float toAngle, float slow, float fast)
{
    Bit b;
    const float angle = dice.in(fromAngle, toAngle), speed = dice.in(slow, fast);
    b.shape = shape; b.tint = tint;
    b.vx = std::cos(angle) * speed; b.vy = std::sin(angle) * speed;
    b.spin = angle;
    return b;
}
}

constexpr float kTurn = 6.2831853f;

// Everything that flies when a tool lands. quiet is the premium version: a few
// pieces, slower, in the theme's own accent.
inline Burst burst(Kind kind, unsigned seed, bool quiet = false)
{
    using namespace detail;
    Dice dice{seed * 2654435761u + 97u};
    const auto& set = tints(kind);
    Burst out;
    const auto add = [&out](Bit bit) { out.bits.push_back(bit); };
    switch (kind)
    {
    case Kind::Pulse:
        add(ring(0, 0.f, 90.f, .45f));
        for (int i = 0; i < 6; ++i)
        {
            Bit b = thrown(dice, Shape::Dot, 0, kTurn * float(i) / 6.f, kTurn * float(i + 1) / 6.f, 60.f, 110.f);
            b.size = 2.5f; b.life = .5f;
            add(b);
        }
        out.pop = .12f;
        break;
    case Kind::Spray: // paint, and a few runs of it
        add(ring(0xfff3d6, 0.f, 150.f, .3f, .7f));
        for (int i = 0; i < 26; ++i)
        {
            Bit b = thrown(dice, Shape::Dot, dice.pick(set), 0.f, kTurn, 40.f, 260.f);
            b.size = dice.in(2.f, 5.f); b.life = dice.in(.5f, .9f); b.pull = 220.f;
            add(b);
        }
        for (int i = 0; i < 5; ++i)
        {
            Bit b;
            b.shape = Shape::Bar; b.tint = dice.pick(set);
            b.x = dice.in(-16.f, 16.f); b.y = dice.in(-14.f, 2.f); b.vy = -dice.in(26.f, 60.f);
            b.size = 4.f; b.grow = dice.in(10.f, 22.f); b.born = dice.in(.08f, .3f); b.life = dice.in(.9f, 1.3f);
            add(b);
        }
        out.pop = .22f;
        break;
    case Kind::Spark: // a plug going home
    {
        Bit flash;
        flash.tint = 0xffe8b5; flash.size = 22.f; flash.grow = -110.f; flash.life = .18f;
        add(flash);
        add(ring(0x89f2dc, 0.f, 120.f, .5f));
        for (int i = 0; i < 14; ++i)
        {
            Bit b = thrown(dice, Shape::Streak, dice.pick(set), 0.f, kTurn, 180.f, 360.f);
            b.size = dice.in(7.f, 12.f); b.life = dice.in(.25f, .45f); b.pull = 300.f;
            add(b);
        }
        out.pop = .16f;
        break;
    }
    case Kind::Paper: // cut paper thrown up, fluttering down
        for (int i = 0; i < 18; ++i)
        {
            Bit b = thrown(dice, Shape::Square, dice.pick(set), kTurn * .12f, kTurn * .38f, 90.f, 230.f);
            b.size = dice.in(5.f, 9.f); b.life = dice.in(.9f, 1.4f); b.pull = 260.f;
            b.turn = dice.in(-6.f, 6.f); b.sway = dice.in(6.f, 14.f);
            add(b);
        }
        out.pop = .25f;
        break;
    case Kind::Wisp: // something pale that rises and is gone
        add(ring(0x97f5e9, 0.f, 50.f, .9f, .5f));
        for (int i = 0; i < 12; ++i)
        {
            Bit b;
            b.tint = dice.pick(set);
            b.x = dice.in(-14.f, 14.f); b.vx = dice.in(-20.f, 20.f); b.vy = dice.in(30.f, 90.f); b.pull = -20.f;
            b.size = dice.in(4.f, 8.f); b.grow = 6.f; b.sway = dice.in(10.f, 18.f);
            b.born = dice.in(0.f, .25f); b.life = dice.in(1.f, 1.6f); b.glow = .55f;
            add(b);
        }
        out.pop = .1f;
        break;
    case Kind::Stamp: // the press comes down
        add(ring(0x16130f, 0.f, 150.f, .28f));
        for (int i = 0; i < 4; ++i)
        {
            Bit b;
            b.shape = Shape::Bar; b.tint = 0xc7372f; b.size = 10.f; b.life = .4f;
            b.spin = kTurn * .25f * float(i);
            b.x = std::cos(b.spin) * 30.f; b.y = std::sin(b.spin) * 30.f; b.spin += kTurn * .25f;
            add(b);
        }
        for (int i = 0; i < 10; ++i)
        {
            Bit b = thrown(dice, Shape::Dot, dice.pick(set), 0.f, kTurn, 50.f, 160.f);
            b.size = dice.in(2.f, 4.f); b.life = dice.in(.35f, .6f); b.pull = 120.f;
            add(b);
        }
        out.pop = .3f;
        break;
    case Kind::Ripple: // rings on water
        for (int i = 0; i < 3; ++i) add(ring(set[size_t(i)], .14f * float(i), 80.f, 1.f, .7f, 14.f));
        for (int i = 0; i < 6; ++i)
        {
            Bit b = thrown(dice, Shape::Dot, 0xffffff, kTurn * .15f, kTurn * .35f, 80.f, 160.f);
            b.size = 2.5f; b.life = .5f; b.pull = 300.f;
            add(b);
        }
        out.pop = .12f;
        break;
    case Kind::Liquid: // drops of every colour
        add(ring(0xfffcfa, 0.f, 120.f, .35f, .8f));
        for (int i = 0; i < 20; ++i)
        {
            Bit b = thrown(dice, Shape::Dot, set[size_t(i) % set.size()], 0.f, kTurn, 80.f, 240.f);
            b.size = dice.in(3.f, 7.f); b.grow = -3.f; b.life = dice.in(.6f, 1.f); b.pull = 420.f;
            add(b);
        }
        out.pop = .2f;
        break;
    case Kind::Wave: // the meters jump
        add(ring(0x61e6ff, 0.f, 110.f, .45f));
        add(ring(0xad91ff, .18f, 110.f, .45f, .7f));
        for (int i = 0; i < 9; ++i)
        {
            Bit b;
            b.shape = Shape::Bar; b.tint = set[size_t(i) % set.size()];
            b.x = float(i - 4) * 8.f; b.y = 30.f;
            b.size = dice.in(8.f, 14.f); b.grow = dice.in(20.f, 60.f);
            b.born = dice.in(0.f, .15f); b.life = dice.in(.35f, .6f);
            add(b);
        }
        out.pop = .14f;
        break;
    case Kind::Flash: // one clean click, no colour
        add(ring(0xf9f9fa, 0.f, 160.f, .3f));
        add(ring(0xb8b9be, .08f, 160.f, .3f, .6f));
        for (int i = 0; i < 8; ++i)
        {
            Bit b;
            b.shape = Shape::Streak; b.tint = 0xf9f9fa;
            b.spin = kTurn * float(i) / 8.f;
            b.x = std::cos(b.spin) * 22.f; b.y = std::sin(b.spin) * 22.f;
            b.vx = std::cos(b.spin) * 240.f; b.vy = std::sin(b.spin) * 240.f;
            b.size = 8.f; b.life = .22f;
            add(b);
        }
        out.pop = .1f;
        break;
    case Kind::Stars: // the sky opens for a moment
        add(ring(0xaa8dff, 0.f, 130.f, .6f));
        add(ring(0x94e9ff, .1f, 130.f, .5f, .6f));
        for (int i = 0; i < 12; ++i)
        {
            Bit b = thrown(dice, Shape::Star, dice.pick(set), 0.f, kTurn, 70.f, 220.f);
            b.size = dice.in(5.f, 10.f); b.grow = -5.f; b.turn = dice.in(-3.f, 3.f); b.life = dice.in(.7f, 1.1f);
            add(b);
        }
        out.pop = .2f;
        break;
    case Kind::Cards: // a hand of cards thrown up
        for (int i = 0; i < 7; ++i)
        {
            Bit b = thrown(dice, Shape::Card, set[size_t(i) % set.size()], kTurn * .14f, kTurn * .36f, 200.f, 320.f);
            b.size = dice.in(10.f, 13.f); b.turn = dice.in(-7.f, 7.f); b.life = dice.in(.9f, 1.2f); b.pull = 520.f;
            add(b);
        }
        for (int i = 0; i < 8; ++i)
        {
            Bit b = thrown(dice, Shape::Star, 0xf4d28f, 0.f, kTurn, 60.f, 150.f);
            b.size = dice.in(3.f, 5.f); b.life = dice.in(.4f, .7f);
            add(b);
        }
        out.pop = .22f;
        break;
    case Kind::Survey: // drawn in, like a plan
    {
        Bit first, second;
        first.shape = second.shape = Shape::Frame;
        first.tint = 0xeafff5; second.tint = 0xc5a4ff;
        first.size = second.size = 18.f; first.grow = second.grow = 100.f;
        first.life = second.life = .45f; second.born = .12f; second.glow = .7f;
        add(first); add(second);
        for (int i = 0; i < 8; ++i)
        {
            Bit b;
            b.shape = Shape::Bar; b.tint = 0xb7d6c7;
            b.spin = kTurn * .25f * float(i % 4);
            b.vx = std::cos(b.spin) * (i < 4 ? 120.f : 70.f); b.vy = std::sin(b.spin) * (i < 4 ? 120.f : 70.f);
            b.x = std::cos(b.spin) * 22.f; b.y = std::sin(b.spin) * 22.f; b.spin += kTurn * .25f;
            b.size = i < 4 ? 8.f : 5.f; b.life = .35f;
            add(b);
        }
        out.pop = .1f;
        break;
    }
    case Kind::Petals: // a ring on the pond, and petals
        add(ring(0xbfe6ff, 0.f, 60.f, .9f, .5f, 14.f));
        add(ring(0xbfe6ff, .18f, 60.f, .9f, .35f, 14.f));
        for (int i = 0; i < 8; ++i)
        {
            Bit b;
            b.shape = Shape::Square; b.tint = i % 2 ? 0xffb7c9 : 0xffd9e2;
            b.x = dice.in(-22.f, 22.f); b.y = dice.in(4.f, 26.f);
            b.vx = dice.in(-30.f, 30.f); b.vy = -dice.in(20.f, 50.f);
            b.size = dice.in(4.f, 6.f); b.turn = dice.in(-2.f, 2.f); b.sway = 10.f;
            b.born = dice.in(0.f, .2f); b.life = dice.in(1.f, 1.3f); b.glow = .85f;
            add(b);
        }
        out.pop = .08f;
        break;
    }
    if (quiet)
    {
        // Rings stay; every third piece of the rest, slower, in the theme's accent.
        std::vector<Bit> kept;
        int loose = 0;
        for (Bit bit : out.bits)
        {
            const bool round = bit.shape == Shape::Ring || bit.shape == Shape::Frame;
            if (!round && loose++ % 3) continue;
            if (kind != Kind::Petals) bit.tint = 0;
            bit.vx *= .75f; bit.vy *= .75f; bit.glow *= .8f;
            kept.push_back(bit);
        }
        out.bits = std::move(kept);
        out.pop = std::min(out.pop, .1f);
    }
    for (const Bit& bit : out.bits) out.life = std::max(out.life, bit.born + bit.life);
    return out;
}

// For people who asked for less motion: one ring that stays where it is and fades.
inline Burst still(Kind kind)
{
    Burst out;
    Bit one = detail::ring(kind == Kind::Pulse ? 0u : tints(kind).front(), 0.f, 0.f, .35f, .9f, 24.f);
    out.bits.push_back(one);
    out.life = one.life;
    return out;
}

// One small piece left behind by a tool that is being carried over the HUD.
inline Bit trail(Kind kind, unsigned seed)
{
    detail::Dice dice{seed * 2246822519u + 13u};
    Bit b;
    b.shape = kind == Kind::Stars ? Shape::Star : kind == Kind::Paper || kind == Kind::Petals ? Shape::Square :
        kind == Kind::Cards ? Shape::Card : kind == Kind::Spark || kind == Kind::Flash ? Shape::Streak :
        kind == Kind::Wave || kind == Kind::Survey ? Shape::Bar : Shape::Dot;
    b.tint = kind == Kind::Pulse ? 0u : dice.pick(tints(kind));
    b.vx = dice.in(-26.f, 26.f); b.vy = dice.in(-34.f, 14.f);
    b.spin = dice.in(0.f, kTurn); b.turn = dice.in(-3.f, 3.f);
    b.size = dice.in(2.5f, 4.5f); b.life = .45f; b.glow = .8f;
    return b;
}

// What a theme throws when a tool lands on it. calm: for people who asked for
// less motion.
inline Burst landing(std::string_view theme, unsigned seed, bool quiet, bool calm)
{
    const Show show = showFor(theme);
    Burst out = calm ? still(show.kind) : burst(show.kind, seed, quiet);
    // The quiet version is in the theme's accent already.
    if (!quiet || calm)
        for (Bit& bit : out.bits) dress(show, bit);
    return out;
}

// The crumb a carried tool leaves, in the theme's own colours and pieces.
inline Bit trailFor(std::string_view theme, unsigned seed)
{
    const Show show = showFor(theme);
    Bit bit = trail(show.kind, seed);
    dress(show, bit);
    return bit;
}

// Where one piece is, a time after the drop. False once it has gone, or before it starts.
inline bool at(const Bit& bit, float time, Seen& seen)
{
    const float age = time - bit.born;
    if (!(age >= 0.f) || age >= bit.life || bit.life <= 0.f) return false;
    const float part = age / bit.life, eased = age * (1.f - .35f * part); // it slows as it goes
    seen.x = bit.x + bit.vx * eased + bit.sway * std::sin(age * 6.f);
    seen.y = bit.y + bit.vy * eased - .5f * bit.pull * age * age;
    seen.size = std::max(0.f, bit.size + bit.grow * age);
    seen.angle = bit.spin + bit.turn * age;
    const bool round = bit.shape == Shape::Ring || bit.shape == Shape::Frame;
    seen.alpha = bit.glow * (round ? 1.f - part : part < .12f ? part / .12f : (1.f - part) / .88f);
    return seen.alpha > 0.f && seen.size > 0.f;
}

// How big the tool itself is as it lands: it jumps, and settles within half a second.
inline float pop(const Burst& burst, float time)
{
    if (!(time >= 0.f) || time > .6f) return 1.f;
    return 1.f + burst.pop * std::exp(-8.f * time) * std::cos(16.f * time);
}
}
