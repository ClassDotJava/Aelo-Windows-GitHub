/** ISOLINE's own HUD: one drawn landscape along the bottom of the screen.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * There is no bar, rail or dock here. A single ridge line carries everything:
 * a hill on the left for you and where you are, a plateau for your tools, a
 * short slope of readings and a summit holding a live survey map of the land
 * around you. The line is alive. It lifts under the pointer, ripples from a
 * click, carries an orange pulse for news and redraws itself on arrival.
 *
 * plan() decides where each control goes, Life holds every animation and
 * Painter draws. The HUD keeps its real buttons: their click areas never move,
 * only the drawing does.
 *
 * Its shape is your real horizon (Skyline), the people around you stand on it
 * where they really are (Stander), and the region's sun and moon light it (Sky).
 * A place you have just reached stands up from it as a hill (Knoll). */
#pragma once
#include "llaurexacomponents.h"
#include "llaeloicons.h"
#include "llaelomotionmath.h"
#include "llrender.h"
#include "llrect.h"
#include "v4color.h"
#include "llstring.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace AeloIsolineRidge
{
enum Key : S32
{
    Overview, Inventory, People, Search, World, Back, Forward, Portrait, Place, Star,
    Time, Balance, Speed, Summary, Bell, Voice, Sound, Mixer, Settings, Finish, KeyCount
};
constexpr S32 toolCount = 14;
constexpr F32 valley = 7.f;

inline S32 px(F32 value) { return S32(std::floor(value + .5f)); }
inline F32 smooth(F32 t) { t = AeloMotion::clamp01(t); return t * t * t * (t * (t * 6.f - 15.f) + 10.f); }
inline LLRect square(F32 x, F32 y, S32 size)
{
    const S32 left = px(x - size * .5f), bottom = px(y - size * .5f);
    return LLRect(left, bottom + size, left + size, bottom);
}

// ------------------------------------------------------------------ geometry

struct Request
{
    S32 width = 0, height = 0;
    F32 side = 1.f, nav = 1.f, dock = 1.f; // the HUD's size settings
    std::array<S32, toolCount> sizes{};    // each tool's own size, before `dock`
    S32 tools = 0, overflow = 40;
    bool captions = true, rail = true, map = true, roleplay = false, voice = true, fit = true;
};

struct Span { F32 left, right, height; };

struct Plan
{
    S32 width = 0, height = 0, visible = 0;
    F32 side = 1.f, nav = 1.f, dock = 1.f;
    bool captions = true, map = false;
    std::array<LLRect, KeyCount> keys{};
    std::array<LLRect, toolCount> tools{};
    LLRect all, label, pause;           // All tools, then the two Roleplay buttons
    LLRect hill, plateau, slope, summit; // what each group occupies
    F32 mapX = 0.f, mapY = 0.f, mapR = 0.f, domeR = 0.f;
    S32 tallest = 0;

    // The resting ridge, sampled finely on slopes and loosely on flat ground.
    std::vector<F32> x, y, soft, slope_;
    std::vector<Span> spans;

    bool empty() const { return x.empty(); }
    F32 ground(F32 at) const
    {
        F32 sum = 0.f;
        const auto add = [&](F32 h) { h *= .01f; h *= h; h *= h; sum += h * h; };
        // Nothing in a landscape is ruler-straight: crests and valleys roll.
        const F32 roll = .5f + .25f * (std::sin(at * .0127f + 1.1f) + std::sin(at * .0291f + 4.f));
        add(valley + 13.f * side * roll);
        const F32 shoulder = 92.f * side;
        for (const auto& s : spans)
        {
            const F32 out = at < s.left ? s.left - at : at > s.right ? at - s.right : 0.f;
            if (out < shoulder) add((s.height + 7.f * side * roll) * smooth(1.f - out / shoulder));
        }
        if (domeR > 0.f)
        {
            const F32 u = (at - mapX) / domeR;
            if (std::abs(u) < 1.f) add(mapY + domeR * std::sqrt(1.f - u * u));
        }
        return 100.f * std::pow(sum, .125f);
    }
    F32 at(F32 where) const
    {
        if (x.empty()) return 0.f;
        const auto next = std::lower_bound(x.begin(), x.end(), where);
        if (next == x.begin()) return y.front();
        if (next == x.end()) return y.back();
        const size_t i = size_t(next - x.begin());
        return AeloMotion::mix(y[i - 1], y[i], (where - x[i - 1]) / std::max(.01f, x[i] - x[i - 1]));
    }
    // True on the paper itself, so a click between two keys never walks you off.
    bool covers(S32 px_, S32 py) const { return px_ >= 0 && px_ < width && F32(py) < at(F32(px_)); }

    void survey()
    {
        x.clear(); y.clear(); soft.clear(); slope_.clear();
        const F32 flat = std::max(7.f, F32(width) / 300.f), steep = std::max(3.f, F32(width) / 900.f);
        for (F32 at = 0.f;;)
        {
            x.push_back(at);
            y.push_back(ground(at));
            if (at >= F32(width) || x.size() > 980) break;
            const F32 rate = std::abs(ground(at + 5.f) - y.back()) / 5.f;
            at = std::min(F32(width), at + (rate > .09f ? steep : flat));
        }
        const size_t n = x.size();
        soft.resize(n); slope_.resize(n);
        const auto average = [&](F32 where, F32 step)
        {
            F32 total = 0.f;
            for (S32 j = -4; j <= 4; ++j) total += ground(std::min(std::max(where + j * step, 0.f), F32(width)));
            return total / 9.f;
        };
        // Fill the creases where two shapes meet, never shaving a crest.
        for (size_t i = 0; i < n; ++i)
            if (const F32 low = average(x[i], 7.f * side) - y[i]; low > 0.f) y[i] += low * low / (low + 3.f);
        tallest = 0;
        for (size_t i = 0; i < n; ++i)
        {
            soft[i] = average(x[i], 13.f);
            const size_t a = i ? i - 1 : 0, b = std::min(n - 1, i + 1);
            slope_[i] = b > a ? (y[b] - y[a]) / std::max(.01f, x[b] - x[a]) : 0.f;
            tallest = std::max(tallest, px(y[i]));
        }
    }
};

inline Plan plan(const Request& ask)
{
    Plan p;
    p.width = ask.width; p.height = ask.height;
    p.side = ask.side; p.nav = ask.nav; p.dock = ask.dock; p.captions = ask.captions;
    const F32 s = ask.side, w = F32(ask.width);
    const auto side = [&](F32 v) { return px(v * s); };
    const auto nav = [&](F32 v) { return px(v * ask.nav); };

    // The summit: a round map in the corner with its keys standing around it.
    std::vector<Key> ring{Finish, Settings, Mixer, Sound};
    if (ask.voice) ring.push_back(Voice);
    ring.push_back(Bell);
    if (!ask.rail) ring.insert(ring.begin(), Search);
    const S32 round = side(32.f);
    p.map = ask.map && ask.height >= side(300.f);
    F32 rightEdge = w;
    if (p.map)
    {
        p.mapR = 54.f * s;
        p.mapX = w - 72.f * s;
        p.mapY = 64.f * s;
        const F32 orbit = p.mapR + 8.f * s + round * .5f;
        p.domeR = orbit + round * .5f + 9.f * s;
        const F32 pitch = 2.f * std::asin((round + 5.f * s) * .5f / orbit);
        F32 angle = 212.f * DEG_TO_RAD - pitch * F32(ring.size() - 1);
        for (const Key key : ring)
        {
            p.keys[key] = square(p.mapX + std::cos(angle) * orbit, p.mapY + std::sin(angle) * orbit, round);
            angle += pitch;
        }
        rightEdge = p.mapX - p.domeR;
        p.summit = LLRect(px(rightEdge), px(p.mapY + p.domeR), ask.width, 0);
    }
    else
    {
        F32 x = w - 12.f * s - round * .5f;
        for (const Key key : ring)
        {
            p.keys[key] = square(x, 8.f * s + round * .5f + 4.f, round);
            x -= round + 5.f * s;
        }
        rightEdge = x + round * .5f;
        p.spans.push_back({rightEdge + 6.f * s, w + 99.f, round + 22.f * s});
        p.summit = LLRect(px(rightEdge), round + side(22.f), ask.width, 0);
    }

    // Tool keys, as wide as a short name needs.
    const S32 count = std::min(std::max(ask.tools, 0), toolCount);
    const auto keyWidth = [&](S32 size, F32 k) { return std::max(24, px(size * ask.dock * k * (ask.captions ? 1.45f : 1.1f))); };
    const auto keyHeight = [&](S32 size, F32 k) { return std::max(24, px((size * (ask.captions ? .72f : 1.f) + (ask.captions ? 24.f : 4.f)) * ask.dock * k)); };
    const auto total = [&](S32 shown, F32 k)
    {
        S32 sum = keyWidth(ask.overflow, k) + px(11.f * ask.dock * k);
        for (S32 i = 0; i < shown; ++i) sum += keyWidth(ask.sizes[size_t(i)], k) + 2;
        return sum;
    };

    // Give the tools room by trimming the hills first and the keys last.
    struct Trim { F32 hill; bool arrows, readings; };
    constexpr std::array<Trim, 4> trims{{{300.f, true, true}, {252.f, false, true}, {252.f, false, false}, {212.f, false, false}}};
    const S32 navKey = nav(36.f), navGap = nav(4.f);
    const F32 gap = 22.f * std::min(1.f, s);
    F32 low = 0.f, high = w, scale = 1.f;
    Trim chosen = trims.front();
    F32 hillWidth = 0.f, slopeWidth = 0.f;
    for (const auto& trim : trims)
    {
        const S32 navCount = 1 + (ask.rail ? 4 : 0) + (trim.arrows ? 2 : 0);
        chosen = trim;
        hillWidth = std::max(trim.hill * s, F32(nav(12.f) + navCount * (navKey + navGap) + nav(6.f)));
        slopeWidth = trim.readings ? (ask.roleplay ? 154.f : 110.f) * s : 46.f * s;
        low = hillWidth + gap;
        high = rightEdge - slopeWidth - gap;
        scale = ask.fit ? std::min(1.f, std::max(.1f, (high - low) / std::max(1.f, F32(total(count, 1.f))))) : 1.f;
        if (scale >= .92f && total(count, 1.f) * .92f <= high - low) break;
    }
    scale = std::max(.74f, scale);
    p.visible = count;
    while (p.visible > 0 && total(p.visible, scale) > high - low) --p.visible;

    // The hill: your places on top, you and the name of this place below.
    const S32 foot = side(9.f), face = side(44.f);
    p.keys[Portrait] = LLRect(side(13.f), foot + face, side(13.f) + face, foot);
    const S32 star = side(28.f), hillRight = px(hillWidth);
    p.keys[Star] = square(hillWidth - 7.f * s - star * .5f, foot + face * .5f, star);
    p.keys[Place] = LLRect(p.keys[Portrait].mRight + side(5.f), foot + face, p.keys[Star].mLeft - 2, foot);
    const S32 shelf = foot + face + side(6.f);
    S32 x = nav(12.f);
    const auto stand = [&](Key key) { p.keys[key] = LLRect(x, shelf + navKey, x + navKey, shelf); x += navKey + navGap; };
    stand(Overview);
    if (ask.rail) for (const Key key : {Inventory, People, Search, World}) stand(key);
    if (chosen.arrows) { stand(Back); stand(Forward); }
    const F32 hillTop = F32(shelf + navKey + side(8.f));
    p.spans.push_back({-99.f, hillWidth, foot + face + 8.f * s});
    p.spans.push_back({-99.f, F32(x) + 2.f, hillTop});
    p.hill = LLRect(0, px(hillTop), hillRight, 0);

    // The plateau.
    const S32 wide = total(p.visible, scale);
    const F32 middle = std::min(std::max(w * .5f, low + wide * .5f), high - wide * .5f);
    S32 at = px(middle - wide * .5f);
    const S32 sill = std::max(6, px(7.f * ask.dock));
    S32 roof = 0;
    const S32 plateauLeft = at;
    for (S32 i = 0; i < p.visible; ++i)
    {
        const S32 size = ask.sizes[size_t(i)], kw = keyWidth(size, scale), kh = keyHeight(size, scale);
        p.tools[size_t(i)] = LLRect(at, sill + kh, at + kw, sill);
        roof = std::max(roof, kh);
        at += kw + 2;
    }
    at += px(9.f * ask.dock * scale);
    const S32 lastHeight = keyHeight(ask.overflow, scale);
    p.all = LLRect(at, sill + lastHeight, at + keyWidth(ask.overflow, scale), sill);
    roof = sill + std::max(roof, lastHeight) + sill;
    p.dock = ask.dock * scale;
    p.plateau = LLRect(plateauLeft, roof, p.all.mRight, 0);
    p.spans.push_back({F32(plateauLeft) - 4.f, F32(p.all.mRight) + 4.f, F32(roof)});

    // The slope of readings, or one key that opens them all.
    const F32 slopeRight = rightEdge - 2.f * s, slopeLeft = rightEdge - slopeWidth;
    const S32 row = side(22.f);
    S32 slopeTop;
    if (chosen.readings)
    {
        S32 y = foot;
        for (const Key key : {Speed, Balance, Time})
        {
            p.keys[key] = LLRect(px(slopeLeft), y + row, px(slopeRight), y);
            y += row;
        }
        slopeTop = y + side(8.f);
    }
    else
    {
        p.keys[Summary] = square((slopeLeft + slopeRight) * .5f, F32(foot + side(20.f)), side(38.f));
        slopeTop = side(58.f);
    }
    p.slope = LLRect(px(slopeLeft), slopeTop, px(slopeRight), 0);
    p.spans.push_back({slopeLeft - 2.f, slopeRight, F32(slopeTop)});
    if (ask.roleplay)
    {
        // Two flags standing on the slope while a story is running.
        const S32 bw = side(116.f), bh = side(28.f), left = px(slopeRight) - bw, base = std::max(slopeTop, left < p.all.mRight + 8 ? roof : 0) + side(16.f);
        p.pause = LLRect(left, base + bh, left + bw, base);
        p.label = LLRect(left, base + 2 * bh + 6, left + bw, base + bh + 6);
    }
    p.survey();
    return p;
}

// ------------------------------------------------------ the land around you

// The ridge is your real horizon, wrapped all the way round. Straight ahead is
// the middle of the screen, drawn wider; what is behind you stands at the ends.
inline F32 wrap(F32 angle) { angle = std::fmod(angle + F_PI, F_TWO_PI); return angle < 0.f ? angle + F_PI : angle - F_PI; }
// `away` is in radians to the right of where you look. 0 to 1 across the screen.
inline F32 across(F32 away)
{
    const F32 t = std::min(1.f, std::abs(away) / F_PI), u = 2.f * t / (1.f + t);
    return .5f + (away < 0.f ? -.5f : .5f) * u;
}
inline F32 away(F32 part)
{
    const F32 u = std::min(1.f, std::abs(part - .5f) * 2.f), t = u / (2.f - u);
    return (part < .5f ? -F_PI : F_PI) * t;
}

// How high the real ground stands in every direction. Bearings here are plain
// angles: 0 is east, a quarter turn is north.
struct Skyline
{
    static constexpr S32 count = 96;
    static constexpr F32 reach = 18.f;      // the most it lifts the line, before `side`
    std::array<F32, count> found{}, goal{}, now{};
    S32 next = count;                       // the next direction to look in
    bool known = false;

    void look() { next = 0; }
    bool looking() const { return next < count; }
    // ground(east, north) is the height that many metres away. A few directions
    // are read each frame, so a new place never costs one long one.
    template<class Ground> bool scan(const Ground& ground, S32 amount)
    {
        if (!looking()) return false;
        const F32 here = ground(0.f, 0.f);
        for (; amount > 0 && next < count; --amount, ++next)
        {
            const F32 angle = F_TWO_PI * next / count, east = std::cos(angle), north = std::sin(angle);
            F32 top = -9.f;
            for (const F32 d : {7.f, 11.f, 17.f, 26.f, 39.f, 58.f, 86.f, 128.f, 190.f})
            {
                const F32 h = ground(east * d, north * d);
                if (std::isfinite(h)) top = std::max(top, (h - here) / (d + 14.f));
            }
            found[size_t(next)] = std::isfinite(top) ? top : 0.f;
        }
        if (next == count) settle();
        return true;
    }
    void flatten() { goal.fill(0.f); next = count; }
    // Ease towards what was found, so one place melts into the next.
    bool step(F32 dt, bool still)
    {
        const F32 k = still || !known ? 1.f : 1.f - std::exp(-2.6f * dt);
        known = true;
        bool moving = false;
        for (size_t i = 0; i < count; ++i)
        {
            const F32 gap = goal[i] - now[i];
            if (std::abs(gap) < .002f) { now[i] = goal[i]; continue; }
            now[i] += gap * k;
            moving = true;
        }
        return moving;
    }
    F32 at(F32 angle) const
    {
        F32 where = angle / F_TWO_PI;
        where = (where - std::floor(where)) * count;
        const S32 i = std::min(count - 1, S32(where));
        const F32 t = where - F32(i);
        const auto v = [&](S32 j) { return now[size_t((j + count) % count)]; };
        const F32 a = v(i - 1), b = v(i), c = v(i + 1), d = v(i + 2);
        return AeloMotion::clamp01(b + .5f * t * (c - a + t * (2.f * a - 5.f * b + 4.f * c - d + t * (3.f * (b - c) + d - a))));
    }

private:
    void settle()
    {
        std::array<F32, count> smooth_{};
        F32 low = 99.f, high = -99.f;
        for (S32 i = 0; i < count; ++i)
        {
            const auto v = [&](S32 j) { return found[size_t((i + j + count) % count)]; };
            const F32 m = (v(-2) + v(2) + 3.f * (v(-1) + v(1)) + 4.f * v(0)) / 12.f;
            smooth_[size_t(i)] = m;
            low = std::min(low, m); high = std::max(high, m);
        }
        // Gentle land still shows, flat land stays flat, and a mountain fits.
        const F32 range = high - low, strength = range < .012f ? 0.f : range / (range + .07f);
        for (size_t i = 0; i < count; ++i) goal[i] = strength > 0.f ? (smooth_[i] - low) / range * strength : 0.f;
    }
};

// The light of the region you are in: gold near sunrise and sunset, blue at
// night and nothing at all by day. The sun or the moon stands on the ridge too.
struct Sky
{
    F32 gold = 0.f, blue = 0.f, body = 0.f;   // eased amounts
    F32 angle = 0.f, height = -1.f;           // the sun or moon: bearing and radians up
    bool moon = false, known = false;

    static F32 golden(F32 up) { const F32 k = (up - .035f) / .15f; return k * k < 12.f ? std::exp(-k * k) : 0.f; }
    static F32 dark(F32 up) { return smooth((-.02f - up) / .16f); }
    // Directions are unit vectors: east, north, up.
    void step(const std::array<F32, 3>& sun, const std::array<F32, 3>& lamp, bool on, F32 dt, bool still)
    {
        const F32 up = std::asin(std::min(1.f, std::max(-1.f, sun[2])));
        const bool night = up < (moon ? -.06f : -.10f);
        const auto& b = night ? lamp : sun;
        const F32 high = std::asin(std::min(1.f, std::max(-1.f, b[2])));
        const bool change = night != moon;
        const F32 k = still || !known ? 1.f : 1.f - std::exp(-2.2f * dt);
        const F32 shown = on && high < .62f && high > -.12f && std::abs(b[0]) + std::abs(b[1]) > .05f ? smooth((.62f - high) / .16f) : 0.f;
        gold += ((on ? golden(up) : 0.f) - gold) * k;
        blue += ((on ? dark(up) : 0.f) - blue) * k;
        // One sets before the other rises.
        if (change && body > .03f && known && !still) { body += (0.f - body) * k; return; }
        moon = night;
        body += (shown - body) * k;
        const F32 to = std::atan2(b[1], b[0]);
        if (change || !known || still) { angle = to; height = high; }
        else { angle = wrap(angle + wrap(to - angle) * k); height += (high - height) * k; }
        known = true;
    }
    // The light on a line of this tone, `by` is nearness to the sun itself.
    LLColor4 lit(const LLColor4& ink, F32 by) const
    {
        const bool pale = ink.mV[0] > .5f;
        const LLColor4 warm = pale ? LLColor4(1.f, .80f, .48f) : LLColor4(.52f, .28f, .07f);
        const LLColor4 cool = pale ? LLColor4(.58f, .73f, 1.f) : LLColor4(.10f, .20f, .50f);
        const F32 share = .50f + .50f * by;
        LLColor4 out = AurexaProfileDraw::mix(AurexaProfileDraw::mix(ink, cool, blue * .80f * share), warm, gold * .95f * share);
        out.mV[3] = ink.mV[3];
        return out;
    }
};

// Someone standing on the ridge, in the direction they really are.
struct Stander
{
    F32 angle = 0.f, metres = 0.f; // where they are: bearing and distance
    bool friendly = false, here = true;
    LLWString name;
    AeloMotion::Spring x, up, hover;
    F32 goal = 0.f;
    bool met = false;

    F32 size(F32 side) const // friends carry their picture; the far ones are smaller
    {
        if (!friendly) return 9.f * side;
        return (27.f - 8.f * AeloMotion::clamp01((metres - 12.f) / 120.f)) * side;
    }
    F32 stalk(F32 side) const { return (friendly ? 9.f : 5.f) * side; }
};
// Give everyone their place, then make room where they would overlap.
inline void arrange(std::vector<Stander*>& crowd, F32 facing, F32 width, F32 side, F32 dt, bool still)
{
    const F32 margin = 26.f * side;
    for (auto* s : crowd) s->goal = margin + across(wrap(facing - s->angle)) * (width - 2.f * margin);
    std::sort(crowd.begin(), crowd.end(), [](const Stander* a, const Stander* b) { return a->goal < b->goal; });
    // Neighbours who are too close become one group around their middle, which
    // may then meet the next group. Everyone moves as little as possible.
    struct Group { F32 sum; S32 count; };
    std::vector<Group> groups;
    std::vector<F32> offset(crowd.size(), 0.f);
    for (size_t i = 0; i < crowd.size(); ++i)
    {
        if (i) offset[i] = offset[i - 1] + (crowd[i - 1]->size(side) + crowd[i]->size(side)) * .5f + 5.f * side;
        groups.push_back({crowd[i]->goal - offset[i], 1});
        while (groups.size() > 1 && groups[groups.size() - 2].sum * groups.back().count > groups.back().sum * groups[groups.size() - 2].count)
        {
            const Group last = groups.back();
            groups.pop_back();
            groups.back().sum += last.sum;
            groups.back().count += last.count;
        }
    }
    const F32 room = std::max(margin, width - margin - (offset.empty() ? 0.f : offset.back()));
    size_t next = 0;
    for (const auto& g : groups)
        for (S32 k = 0; k < g.count; ++k, ++next)
            crowd[next]->goal = std::min(std::max(g.sum / F32(g.count), margin), room) + offset[next];
    for (auto* s : crowd)
    {
        if (!s->met || still) { s->x.snap(s->goal); if (still) s->up.snap(s->here ? 1.f : 0.f); }
        else if (std::abs(s->goal - s->x.value) > width * .5f) { s->x.snap(s->goal); s->up.snap(0.f); } // they passed behind you
        else s->x.step(s->goal, dt, 620.f, 50.f);
        s->met = true;
        if (!still) s->up.step(s->here ? 1.f : 0.f, dt, 260.f, 21.f);
    }
}

// --------------------------------------------------------------- living parts

struct Content;

struct Face { F32 hover = 0.f; bool on = false, pressed = false, focus = false, shown = true, enabled = true, minimized = false; };

// Every button keeps its own springs, so one can be settling while the next
// one is already moving.
struct Motion
{
    AeloMotion::Spring hover, press, on;
    F64 entered = -99., tapped = -99.;
    bool inside = false, down = false, met = false;
    void step(const Face& f, F64 now, F32 dt, bool still)
    {
        const bool over = f.hover > .02f && f.enabled;
        if (over && !inside) entered = now;
        if (down && !f.pressed) tapped = now;
        inside = over; down = f.pressed;
        const auto go = [&](AeloMotion::Spring& spring, F32 target, F32 stiffness, F32 damping)
        { if (still || !met) spring.snap(target); else spring.step(target, dt, stiffness, damping); };
        go(hover, over ? 1.f : 0.f, 340.f, 24.f);
        go(press, f.pressed ? 1.f : 0.f, f.pressed ? 1400.f : 520.f, f.pressed ? 70.f : 15.f); // down at once, up with a bounce
        go(on, f.on ? 1.f : 0.f, 360.f, 24.f);
        met = true;
    }
};
enum : S32 { AllTools = KeyCount + toolCount, LabelKey, PauseKey, MotionCount };

// How an icon moves about its middle.
struct Pose { F32 turn = 0.f, sx = 1.f, sy = 1.f, dx = 0.f, dy = 0.f; F32 pivot = 0.f; };
// Each button has a gesture of its own, drawn from what it does. It plays as
// the pointer arrives and comes to rest; a click adds a squash and a bounce.
inline Pose pose(AeloIcons::Icon icon, const Motion& m, F64 now, bool still)
{
    using I = AeloIcons::Icon;
    Pose p;
    if (still) return p;
    const F32 h = m.hover.value, t = F32(std::min(now - m.entered, 9.)), live = t < 1.6f ? std::exp(-3.2f * t) : 0.f;
    const auto wave = [&](F32 rate) { return live * std::sin(t * rate); };
    const auto once = [&](F32 length) { return t < length ? std::sin(F_PI * t / length) : 0.f; };
    switch (icon)
    {
    case I::Bell: p.turn = 22.f * wave(19.f); p.pivot = .42f; break;                 // swings from its top
    case I::Settings: p.turn = -75.f * h; break;                                     // the gear turns
    case I::Sky: p.turn = 60.f * h; p.sx = p.sy = 1.f + .06f * h; break;             // the sun comes round
    case I::Moon: p.turn = -18.f * h; break;
    case I::Outfit: p.turn = 13.f * wave(13.f); p.pivot = .40f; break;               // sways on its hanger
    case I::Palette: p.turn = 24.f * h - 9.f * wave(15.f); break;
    case I::Photo: p.sx = p.sy = 1.f - .20f * once(.16f) + .07f * h; break;          // a shutter click
    case I::View: p.sy = 1.f - .86f * once(.20f); break;                             // blinks
    case I::Chat: p.turn = 8.f * wave(15.f); p.dy = 2.f * std::abs(wave(10.f)); break;
    case I::Voice: p.sy = 1.f + .17f * wave(24.f); p.dy = 1.f * h; break;            // a level meter
    case I::Speaker: case I::Muted: p.sx = p.sy = 1.f + .13f * wave(21.f); break;
    case I::Animation: p.dy = 5.5f * std::abs(wave(11.f)); p.turn = 7.f * wave(11.f); break; // jumps
    case I::People: p.dy = 3.5f * std::abs(wave(12.f)); break;
    case I::Folder: case I::FolderOpen: p.sy = 1.f + .10f * wave(17.f); p.dy = 1.2f * h; break;
    case I::Search: p.dx = 2.8f * wave(14.f); p.dy = 2.8f * live * (std::cos(t * 14.f) - 1.f) * -.5f; p.sx = p.sy = 1.f + .08f * h; break;
    case I::Map: p.sx = 1.f - .55f * once(.26f); break;                              // folds and opens
    case I::Back: p.dx = -3.f * h - 2.f * wave(15.f); break;
    case I::Forward: p.dx = 3.f * h + 2.f * wave(15.f); break;
    case I::Sliders: p.sy = 1.f + .13f * wave(18.f); p.sx = 1.f + .05f * h; break;
    case I::Apps: p.turn = 90.f * h; break;                                          // the tiles turn over
    case I::Shop: p.dy = 2.4f * std::abs(wave(12.f)); p.sx = 1.f + .07f * wave(17.f); break;
    case I::Performance: p.sy = 1.f + .28f * wave(20.f); break;
    default: p.turn = 9.f * wave(14.f); p.sx = p.sy = 1.f + .07f * h; break;
    }
    const F32 squash = 1.f - .17f * m.press.value;
    p.sx *= squash; p.sy *= squash;
    return p;
}

// A place you have just come to stands up from the land as a hill of its own
// and wears its name along the top, the way a map does. Then it sinks back.
struct Knoll
{
    static constexpr F32 mark = 21.f;    // room for the survey mark before the name
    AeloMotion::Spring up;
    F32 x = 0.f, wide = 1.f, tall = 0.f; // its middle, how far it reaches and its height
    F32 size = 1.f, words = 0.f;         // the size of its letters and half the width of the label
    F32 age = 99.f;                      // seconds since you came here
    LLWString name;
    std::vector<F32> stops;              // where each letter begins, and the end of the last one
    size_t letters = 0;                  // how many of them fit
    bool stands() const { return up.value > .004f; }
    F32 shape(F32 at) const { const F32 d = (at - x) / wide, q = d * d; return q < 3.2f ? std::exp(-q * q) : 0.f; }
    F32 at(F32 where) const { return stands() ? tall * up.value * shape(where) : 0.f; }
    F32 lean(F32 where) const { return (at(where + 2.f) - at(where - 2.f)) * .25f; }
    void step(bool standing, F32 dt, bool still)
    {
        if (still) up.snap(standing ? 1.f : 0.f);
        else if (standing) up.step(1.f, dt, 110.f, 16.f); // the ground gives a little as it settles
        else up.step(0.f, dt, 120.f, 22.f);
    }
};

struct Life
{
    std::array<Motion, MotionCount> buttons{};
    AeloMotion::Spring swell, where, flag, calm;
    struct Ripple { F32 x = 0.f; F64 at = -99.; F32 force = 0.f; };
    std::array<Ripple, 5> ripples{};
    size_t nextRipple = 0;
    F64 introAt = -99., pulseAt = -99., arriveAt = -99., sweepAt = -99.;
    F64 now = 0.;
    F32 drift = 0.f;       // how far the contour lines have wandered
    F32 width = 1.f;
    Skyline land;          // the real ground in every direction
    Knoll knoll;           // the place you have just reached
    Sky sky;
    F32 facing = 0.f;      // the way you look: radians, east is 0
    F32 side = 1.f, mapX = 0.f, domeR = 0.f;
    bool still = false;    // Reduce motion: everything rests in place
    bool fromDark = false; // the finish being wiped away
    bool hovering = false;

    void begin(F64 time) { introAt = time; }
    // Feed every button's state once a frame, before drawing.
    void press(const Content& c, F32 dt);
    void ripple(F32 x, F32 force = 1.f)
    {
        if (still) return;
        ripples[nextRipple] = {x, now, force};
        nextRipple = (nextRipple + 1) % ripples.size();
    }
    // One step per frame. `quiet` rests the slow drift (no focus, or idle).
    void step(F64 time, F32 dt, bool reduced, bool quiet, bool hover, F32 hoverX, bool tucked, bool flagged)
    {
        now = time;
        still = reduced;
        const auto go = [&](AeloMotion::Spring& spring, F32 target, AeloMotion::Feel feel)
        { if (reduced) spring.snap(target); else spring.step(target, dt, feel.stiffness, feel.damping); };
        if (hover && !hovering && swell.value < .05f) where.snap(hoverX); // rise where the pointer is
        hovering = hover;
        go(swell, hover ? 1.f : 0.f, {300.f, 20.f});
        if (hover) go(where, hoverX, {420.f, 38.f});
        go(flag, flagged ? 1.f : 0.f, {300.f, 17.f});
        go(calm, tucked ? 1.f : 0.f, {150.f, 24.f});
        if (!reduced && !quiet) drift += dt;
        if (drift > 6000.f) drift = 0.f;
    }
    F32 since(F64 event) const { return F32(std::min(now - event, 99.)); }

    // How much of the land has risen at x: 0 is only the line, 1 is settled.
    F32 grown(F32 x) const
    {
        const F32 q = still ? 1.f : since(introAt) / 1.15f;
        return q >= 1.f ? 1.f : AeloMotion::easeOut((q - .30f - .24f * x / width) / .46f);
    }
    F32 risen(F32 x) const { return (1.f - AeloMotion::clamp01(calm.value)) * grown(x); }
    // The real horizon: 0 to 1 in the direction x stands for, and what it adds
    // to the line. It stays when Calm has put the rest of the land away.
    F32 tall(F32 x) const { return land.at(facing - away(x / std::max(1.f, width))); }
    F32 lift(F32 x, F32 height) const
    {
        const F32 dome = domeR > 0.f ? smooth(1.f - std::abs(x - mapX) / (domeR * 1.25f)) : 0.f; // the map keeps its round hill
        return (Skyline::reach * side * height * (1.f - .7f * dome) + knoll.at(x)) * grown(x);
    }
    F32 lift(F32 x) const { return lift(x, tall(x)); }
    // Where the sun or moon stands, and how strongly it lights x.
    F32 sunAt() const { return across(wrap(facing - sky.angle)) * width; }
    F32 lit(F32 x) const
    {
        const F32 k = (x - sunAt()) / (width * .15f);
        return k * k < 9.f ? sky.body * std::exp(-.5f * k * k) : 0.f;
    }
    F32 drawn() const { return still ? 1.f : AeloMotion::easeInOut(since(introAt) / .52f); }
    F32 shown(F32 x) const { return AeloMotion::clamp01(risen(x) * 2.2f - 1.2f); }

    // The land's movement on top of its resting shape.
    F32 moved(F32 x) const
    {
        if (still) return 0.f;
        const F32 d = (x - where.value) / 38.f;
        F32 y = d * d < 12.f ? 13.f * swell.value * std::exp(-.5f * d * d) : 0.f;
        for (const auto& r : ripples)
        {
            const F32 age = since(r.at);
            if (age > 1.3f) continue;
            const F32 front = std::abs(x - r.x) - 760.f * age, k = front / 46.f;
            if (k * k < 9.f) y += 9.f * r.force * std::exp(-2.6f * age - .5f * k * k) * std::cos(front / 13.f) * (age < .05f ? age * 20.f : 1.f);
            if (age < .3f) { const F32 dent = (x - r.x) / 26.f; y -= 7.f * r.force * std::exp(-.5f * dent * dent) * std::sin(F_PI * age / .3f); }
        }
        const F32 heat_ = heat(x);
        return y + 5.f * heat_;
    }
    // Orange: news running the length of the line, or the line being drawn.
    F32 heat(F32 x) const
    {
        if (still) return 0.f;
        F32 sum = 0.f;
        const auto glow = [&](F32 centre, F32 reach) { const F32 k = (x - centre) / reach; if (k * k < 9.f) sum += std::exp(-.5f * k * k); };
        const F32 p = since(pulseAt);
        if (p < 2.4f)
            for (S32 i = 0; i < 2; ++i)
            {
                const F32 q = (p - .55f * i) / 1.5f;
                if (q > 0.f && q < 1.f) glow(pulseX - (pulseX + 160.f) * q * (.45f + .55f * q), 70.f);
            }
        const F32 a = since(arriveAt);
        if (a < 1.1f) glow(-80.f + a / 1.1f * (width + 160.f), 90.f);
        return std::min(1.f, sum);
    }
    F32 pulseX = 0.f;
    // White to Dark (and back) is a change of paper that travels with the line.
    F32 wipe(F32 x) const
    {
        const F32 q = since(sweepAt) / .7f;
        return still || q >= 1.f ? 1.f : smooth((q * (width + 110.f) - x) / 110.f);
    }
    bool wiping() const { return !still && since(sweepAt) < .7f; }
    // How far the survey map has been redrawn from its middle.
    F32 surveyed() const { return still ? 1.f : AeloMotion::easeOut((since(std::max(arriveAt, introAt)) - .25f) / .9f); }
    bool busy() const
    {
        if (still) return false;
        for (const auto& r : ripples) if (since(r.at) < 1.3f) return true;
        return since(introAt) < 1.2f || since(pulseAt) < 2.4f || since(arriveAt) < 1.3f || since(sweepAt) < .7f ||
            (knoll.stands() && (knoll.age < 2.2f || std::abs(knoll.up.velocity) > .002f));
    }
};

// Contour lines of the ground around you, kept until you move.
struct Terrain
{
    struct Line { F32 ax, ay, bx, by; bool strong, shore; };
    std::vector<Line> lines;
    F32 slideX = 0.f, slideY = 0.f; // how far you have walked since the last survey
    static constexpr S32 cells = 24;
    static constexpr F32 spare = 1.14f; // a little more land than the map shows
    using Heights = std::array<F32, (cells + 1) * (cells + 1)>;

    // Heights cover a square from -spare to spare, south-west first.
    void trace(const Heights& h, F32 water)
    {
        lines.clear();
        F32 low = h[0], high = h[0];
        for (const F32 v : h)
        {
            if (!std::isfinite(v)) return;
            low = std::min(low, v); high = std::max(high, v);
        }
        const F32 range = high - low;
        if (range < .15f) return;
        F32 step = .25f;
        for (const F32 nice : {.25f, .5f, 1.f, 2.f, 5.f, 10.f, 20.f, 50.f}) { step = nice; if (range / nice <= 9.f) break; }
        const auto level = [&](F32 z, bool strong, bool shore)
        {
            for (S32 y = 0; y < cells; ++y)
                for (S32 x = 0; x < cells; ++x)
                {
                    const F32 c[4]{h[size_t(y * (cells + 1) + x)], h[size_t(y * (cells + 1) + x + 1)],
                        h[size_t((y + 1) * (cells + 1) + x + 1)], h[size_t((y + 1) * (cells + 1) + x)]};
                    constexpr F32 cx[4]{0.f, 1.f, 1.f, 0.f}, cy[4]{0.f, 0.f, 1.f, 1.f};
                    F32 hit[4][2]; S32 hits = 0;
                    for (S32 i = 0; i < 4; ++i)
                    {
                        const S32 j = (i + 1) % 4;
                        if ((c[i] < z) == (c[j] < z)) continue;
                        const F32 t = (z - c[i]) / (c[j] - c[i]);
                        hit[hits][0] = (F32(x) + cx[i] + (cx[j] - cx[i]) * t) * 2.f * spare / cells - spare;
                        hit[hits][1] = (F32(y) + cy[i] + (cy[j] - cy[i]) * t) * 2.f * spare / cells - spare;
                        ++hits;
                    }
                    for (S32 i = 0; i + 1 < hits && lines.size() < 620; i += 2)
                        clip({hit[i][0], hit[i][1], hit[i + 1][0], hit[i + 1][1], strong, shore});
                }
        };
        const bool coast = water > low + .05f && water < high - .05f;
        if (coast) level(water, true, true);
        S32 index = S32(std::floor(low / step)) + 1;
        for (; index * step < high; ++index) level(index * step + .0007f, index % 5 == 0, false);
    }

private:
    // Keep only what falls inside the round map.
    void clip(Line l)
    {
        const F32 dx = l.bx - l.ax, dy = l.by - l.ay;
        const F32 a = dx * dx + dy * dy, b = l.ax * dx + l.ay * dy, c = l.ax * l.ax + l.ay * l.ay - spare * spare;
        const F32 d = b * b - a * c;
        if (a < 1e-9f || d <= 0.f) return;
        const F32 root = std::sqrt(d), from = std::max(0.f, (-b - root) / a), to = std::min(1.f, (-b + root) / a);
        if (from >= to) return;
        lines.push_back({l.ax + dx * from, l.ay + dy * from, l.ax + dx * to, l.ay + dy * to, l.strong, l.shore});
    }
};

// ------------------------------------------------------------------- drawing

struct Palette { LLColor4 face, ink, rule, raised, muted; };
inline const LLColor4& signal() { static const LLColor4 orange(.929f, .302f, .149f, 1.f); return orange; }

struct Tool
{
    Face face;
    const LLWString* name = nullptr;
    AeloIcons::Icon icon = AeloIcons::Icon::Apps;
    std::function<void(const LLRect&, const LLColor4&)> art; // a tool that brings its own picture
    bool chat = false;
};
struct Dot { F32 x, y; bool friendly; }; // -1 to 1 across the map

struct Content
{
    std::array<Face, KeyCount> keys{};
    std::array<Tool, toolCount> tools{};
    Tool all;
    Face label, pause;
    const LLWString *place = nullptr, *detail = nullptr, *time = nullptr, *balance = nullptr, *speed = nullptr;
    const LLWString *unreadText = nullptr, *pauseText = nullptr, *labelText = nullptr, *north = nullptr;
    const LLWString *parcel = nullptr; // what stands under the name of a place you have just reached
    std::array<const LLWString*, 5> navNames{};
    LLColor4 speedColor, statusColor, balanceColor;
    bool balanceGlow = false, unreadNews = false, quiet = false, muted = false, talking = false, voiceOff = false, dark = true, mapHot = false;
    F32 heading = 0.f; // radians, east is 0
    std::vector<Dot> people;
    std::vector<Stander*> crowd; // on the ridge, left to right
    const Stander* pointed = nullptr;
};

inline void Life::press(const Content& c, F32 dt)
{
    for (size_t i = 0; i < KeyCount; ++i) buttons[i].step(c.keys[i], now, dt, still);
    for (size_t i = 0; i < toolCount; ++i) buttons[KeyCount + i].step(c.tools[i].face, now, dt, still);
    buttons[AllTools].step(c.all.face, now, dt, still);
    buttons[LabelKey].step(c.label, now, dt, still);
    buttons[PauseKey].step(c.pause, now, dt, still);
}

// The HUD lends its text and icon drawing, so both look the same everywhere.
struct Pen
{
    enum Weight { Plain, Bold };
    std::function<void(AeloIcons::Icon, const LLRect&, const LLColor4&, F32)> icon;
    // x is the left edge, middle or right edge for align 0, 1, 2; y is the middle.
    std::function<void(const LLWString&, S32, S32, const LLColor4&, S32, F32, S32, Weight)> text;
    std::function<S32(const LLWString&, F32, Weight)> measure;
    std::function<void(const LLRect&, const LLColor4&, F32)> portrait;
    std::function<void(const Stander&, const LLRect&, F32)> person;
    // A letter of a place's name: its middle, how far it is turned (degrees)
    // and its size. spread() is how wide such letters are at their full size.
    std::function<void(const LLWString&, F32, F32, F32, F32, const LLColor4&)> carve;
    std::function<F32(const LLWString&)> spread;
};
// Where the hill of a place stands, and how large its name can be.
inline void seat(Knoll& k, const Plan& p, const LLWString& name, bool parcel, const Pen& pen)
{
    if (p.empty() || !pen.spread) return;
    if (k.name != name || k.stops.empty())
    {
        k.name = name;
        k.stops.assign(1, 0.f);
        for (size_t i = 1; i <= name.size(); ++i) k.stops.push_back(pen.spread(name.substr(0, i)));
    }
    const F32 s = p.side, w = F32(p.width);
    const bool dock = !p.all.isEmpty();
    const F32 left = dock ? F32(p.visible ? p.tools[0].mLeft : p.all.mLeft) : w * .3f, right = dock ? F32(p.all.mRight) : w * .7f;
    k.x = (left + right) * .5f;
    const F32 whole = k.stops.back() + Knoll::mark;
    const F32 room = std::min(w - 60.f, std::max(190.f * s, std::min(right - left - 36.f * s, 480.f * s)));
    k.size = std::min(s, std::max(.6f * s, room / std::max(1.f, whole)));
    k.letters = name.size();
    if (whole * k.size > room + .5f) // even the smallest letters need more than there is
    {
        const F32 most = room / k.size - Knoll::mark - pen.spread(LLWString(1, llwchar(0x2026)));
        while (k.letters > 1 && k.stops[k.letters] > most) --k.letters;
    }
    k.words = std::min(whole * k.size, room) * .5f;
    k.tall = 25.f * k.size + (parcel ? 39.f : 25.f) * s;
    k.wide = std::max(150.f * s, k.words / .62f);
}
// Where someone's marker is: its middle, over the land at its feet.
inline F32 markerY(const Stander& s, const Plan& p, const Life& life)
{
    const F32 x = s.x.value;
    return p.at(x) * life.risen(x) + life.moved(x) + life.lift(x) + (s.stalk(life.side) + s.size(life.side) * .5f) * s.up.value;
}

class Painter
{
public:
    Painter(const Plan& plan, const Life& life, const Content& content, const Terrain& terrain,
            const Palette& now, const Palette& before, const Pen& pen)
        : p(plan), life(life), c(content), land(terrain), to(now), from(before), pen(pen) {}

    void draw()
    {
        if (p.empty()) return;
        ridge();
        sign();
        if (life.calm.value > .995f) return;
        crowd();
        hill();
        plateau();
        slope();
        summit();
        flags();
        label();
    }

private:
    const Plan& p; const Life& life; const Content& c; const Terrain& land;
    const Palette &to, &from; const Pen& pen;
    std::vector<F32> line, tall, warm; // the ridge, the real horizon and its light, this frame

    Palette at(F32 x) const
    {
        if (!life.wiping()) return to;
        const F32 t = life.wipe(x);
        using AurexaProfileDraw::mix;
        return {mix(from.face, to.face, t), mix(from.ink, to.ink, t), mix(from.rule, to.rule, t),
                mix(from.raised, to.raised, t), mix(from.muted, to.muted, t)};
    }
    static void vertex(F32 x, F32 y, const LLColor4& color, F32 alpha)
    {
        gGL.color4f(color.mV[0], color.mV[1], color.mV[2], color.mV[3] * alpha);
        gGL.vertex2f(x, y);
    }
    // The echoes lie over the world itself, so they are always the light tone.
    LLColor4 pale(F32 x) const { const Palette q = at(x); return q.ink.mV[0] > q.face.mV[0] ? q.ink : q.face; }
    static void plain() { gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE); }

    // A soft-edged line through the samples i..j. height(i) and tone(i) give
    // each point its place and its colour with opacity.
    template<class Height, class Tone>
    void stroke(size_t first, size_t last, size_t step, F32 half, const Height& height, const Tone& tone) const
    {
        if (last <= first) return;
        const F32 edge = half + .8f;
        for (const F32 way : {-1.f, 1.f})
        {
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for (size_t i = first;; i = std::min(last, i + step))
            {
                const size_t a = i > first ? i - std::min(step, i - first) : i, b = std::min(last, i + step);
                F32 nx = height(a) - height(b), ny = p.x[b] - p.x[a];
                const F32 length = std::max(.01f, std::sqrt(nx * nx + ny * ny));
                nx /= length; ny /= length;
                const F32 x = p.x[i], y = height(i);
                const LLColor4 color = tone(i);
                // The middle is solid, the last pixel fades away.
                vertex(x, y, color, 1.f);
                vertex(x + nx * way * edge, y + ny * way * edge, color, half > .9f ? .22f : 0.f);
                if (i == last) break;
            }
            gGL.end();
        }
    }

    void ridge()
    {
        const size_t n = p.x.size();
        line.resize(n); tall.resize(n); warm.resize(n);
        for (size_t i = 0; i < n; ++i)
        {
            const F32 x = p.x[i];
            tall[i] = life.tall(x);
            warm[i] = life.lit(x);
            line[i] = valley + (p.y[i] - valley) * life.risen(x) + life.moved(x) + life.lift(x, tall[i]);
        }
        const size_t drawn = std::min(n - 1, size_t(F32(n) * life.drawn()));
        if (drawn < 1) return;
        plain();
        const F32 t = life.drift;
        const F32 arrive = life.still ? 0.f : 1.f - AeloMotion::clamp01(life.since(life.arriveAt) / 1.4f);

        sun();

        // Echoes above the land: ranges further off, shaped by the same ground.
        for (S32 k = 3; k >= 1; --k)
        {
            const F32 rest = 6.5f * k + 2.4f * k * (k - 1) * .5f;
            const F32 range = (k == 3 ? 46.f : k == 2 ? 27.f : 11.f) * life.side; // real hills, each range taller than the one before it
            const auto height = [&](size_t i)
            {
                const F32 x = p.x[i], up = life.risen(x);
                const F32 wander = (std::sin(x * .011f + t * .42f + k) + std::sin(x * .0237f - t * .31f + 2.f * k)) * (1.1f + .55f * k);
                return line[i] + (p.soft[i] - p.y[i]) * up * (.22f * k) + rest + wander + arrive * 9.f * k * up +
                    range * tall[i] * life.grown(x);
            };
            if (k > 1) // far hills have a body of mist; flat land has none
            {
                gGL.begin(LLRender::TRIANGLE_STRIP);
                for (size_t i = 0;; i = std::min(drawn, i + 2))
                {
                    const F32 x = p.x[i], mist = AeloMotion::clamp01(tall[i] * 1.5f) * life.grown(x);
                    const LLColor4 face = AurexaProfileDraw::mix(at(x).face, life.sky.lit(at(x).face, warm[i]), .35f);
                    vertex(x, height(i), face, (k == 3 ? .26f : .34f) * mist);
                    vertex(x, line[i], face, .10f * mist);
                    if (i == drawn) break;
                }
                gGL.end();
            }
            stroke(0, drawn, 2, .35f, height, [&](size_t i) { return AurexaProfileDraw::mix(life.sky.lit(pale(p.x[i]), warm[i]), signal(), life.heat(p.x[i])) % (.62f - .15f * k); });
        }

        // The land itself.
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (size_t i = 0; i <= drawn; ++i)
        {
            const LLColor4 face = at(p.x[i]).face;
            vertex(p.x[i], line[i], face, .985f);
            vertex(p.x[i], -2.f, face, .985f);
        }
        gGL.end();

        // Contours gather on the slopes and leave flat, readable ground alone.
        for (S32 k = 1; k <= 4; ++k)
            for (size_t i = 0; i < drawn;)
            {
                while (i < drawn && std::abs(p.slope_[i]) < .10f) ++i;
                size_t j = i;
                while (j < drawn && std::abs(p.slope_[j]) >= .10f) ++j;
                if (j > i + 2 && !(p.domeR > 0.f && p.x[i] > p.mapX - p.domeR - 6.f))
                    stroke(i, j, 1, .3f, [&](size_t m)
                    {
                        const F32 steep = std::min(1.f, std::abs(p.slope_[m]));
                        const F32 sway = std::sin(p.x[m] * .05f + t * .5f + k * 1.3f) * .9f;
                        return std::max(-2.f, line[m] - F32(k) * (5.f + 5.5f * steep) + sway);
                    }, [&](size_t m)
                    {
                        const F32 edge = std::min(F32(m - i), F32(j - m)) / std::max(1.f, F32(j - i) * .5f);
                        return at(p.x[m]).ink % (std::min(1.f, edge * 1.6f) * (.40f - .07f * k) * life.risen(p.x[m]));
                    });
                i = j + 1;
            }

        // The line.
        stroke(0, drawn, 1, 1.05f, [&](size_t i) { return line[i]; }, [&](size_t i)
        {
            const F32 fresh = life.still ? 0.f : AeloMotion::clamp01(1.f - life.since(life.introAt) / 1.3f);
            return AurexaProfileDraw::mix(life.sky.lit(at(p.x[i]).ink, warm[i]), signal(), std::max(life.heat(p.x[i]), fresh));
        });
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
    }

    // One soft line inside an open batch of triangles.
    static void hair(F32 ax, F32 ay, F32 bx, F32 by, F32 half, const LLColor4& ink)
    {
        F32 nx = ay - by, ny = bx - ax;
        const F32 length = std::max(.01f, std::sqrt(nx * nx + ny * ny)), edge = half + .8f;
        nx *= edge / length; ny *= edge / length;
        for (const F32 way : {-1.f, 1.f})
        {
            const F32 ox = nx * way, oy = ny * way;
            vertex(ax, ay, ink, 1.f); vertex(bx, by, ink, 1.f); vertex(ax + ox, ay + oy, ink, 0.f);
            vertex(ax + ox, ay + oy, ink, 0.f); vertex(bx, by, ink, 1.f); vertex(bx + ox, by + oy, ink, 0.f);
        }
    }

    // The name of the place you have just reached, along the top of its hill.
    void sign() const
    {
        using AeloMotion::clamp01;
        const Knoll& k = life.knoll;
        if (!k.stands() || k.letters == 0 || k.letters >= k.stops.size() || !pen.carve) return;
        const F32 s = p.side, up = clamp01(k.up.value), seen = clamp01(up * 2.6f - 1.6f) * life.grown(k.x);
        // Contours gather on its flanks and leave the name alone.
        const auto sample = [&](F32 x) { return std::min(p.x.size() - 1, size_t(std::lower_bound(p.x.begin(), p.x.end(), x) - p.x.begin())); };
        const size_t first = sample(k.x - 1.7f * k.wide), last = sample(k.x + 1.7f * k.wide);
        plain();
        for (S32 j = 1; j <= 4; ++j)
            stroke(first, last, 1, .3f, [&](size_t i)
            {
                const F32 steep = std::min(1.f, std::abs(k.lean(p.x[i])) * 1.5f);
                return std::max(-2.f, line[i] - F32(j) * (4.5f + 5.5f * steep) * s);
            }, [&](size_t i)
            {
                const F32 x = p.x[i], steep = clamp01(std::abs(k.lean(x)) * 4.f - .25f);
                const F32 clear = clamp01((std::abs(x - k.x) - k.words - 6.f * s) / (22.f * s));
                return at(x).ink % ((.46f - .08f * j) * steep * clear * life.grown(x));
            });

        // The front runs along the name and leaves it behind in ink.
        const F32 base = valley + (p.at(k.x) - valley) * life.risen(k.x), from = k.x - k.words, size = k.size;
        const auto height = [&](F32 x) { return base + k.at(x) - 10.f * s - 12.5f * size; };
        const auto inked = [&](F32 x) { return life.still ? 9.f : (k.age - .52f - .42f * (x - from) / std::max(1.f, 2.f * k.words)) / .20f; };
        const auto tone = [&](F32 x, F32 in) { return AurexaProfileDraw::mix(signal(), at(x).ink, clamp01((in - 1.f) / 2.4f)) % (seen * clamp01(in)); };
        // A survey mark: the peak you are standing on.
        {
            const F32 x = from + 7.5f * size, in = inked(x), lean = std::atan(k.lean(x)), c_ = std::cos(lean), s_ = std::sin(lean);
            const F32 y = height(x) - 1.f * size, r = 7.4f * size * (.6f + .4f * AeloMotion::easeOut(in));
            const auto spot = [&](F32 u, F32 v) { return std::array<F32, 2>{x + (u * c_ - v * s_) * r, y + (u * s_ + v * c_) * r}; };
            const std::array<std::array<F32, 2>, 3> tip{spot(0.f, 1.02f), spot(.98f, -.66f), spot(-.98f, -.66f)};
            const LLColor4 ink = signal() % (seen * clamp01(in));
            plain();
            gGL.begin(LLRender::TRIANGLES);
            for (size_t i = 0; i < 3; ++i) hair(tip[i][0], tip[i][1], tip[(i + 1) % 3][0], tip[(i + 1) % 3][1], .55f * size, ink);
            gGL.end();
            gGL.color4f(1.f, 1.f, 1.f, 1.f);
            AurexaProfileDraw::ellipse(square(x, y - 1.f * size, px(4.2f * size)), ink);
        }
        const auto letter = [&](const LLWString& one, F32 left, F32 right)
        {
            const F32 x = from + (Knoll::mark + (left + right) * .5f) * size, in = inked(x);
            if (in <= 0.f || one[0] == ' ') return;
            pen.carve(one, x, height(x) - 6.f * size * (1.f - AeloMotion::easeOut(in)), std::atan(k.lean(x)) * RAD_TO_DEG, size, tone(x, in));
        };
        for (size_t i = 0; i < k.letters; ++i) letter(k.name.substr(i, 1), k.stops[i], k.stops[i + 1]);
        if (k.letters < k.name.size())
        {
            const LLWString more(1, llwchar(0x2026));
            letter(more, k.stops[k.letters], k.stops[k.letters] + pen.spread(more));
        }
        if (!c.parcel || c.parcel->empty()) return;
        const F32 in = life.still ? 1.f : clamp01((k.age - 1.05f) / .30f);
        pen.text(*c.parcel, px(k.x), px(base + 12.f * s), at(k.x).muted % (seen * in), px(2.f * k.words + 60.f * s), 1.06f * s, 1, Pen::Plain);
    }

    // The sun or the moon, setting behind the land in its real direction.
    void sun() const
    {
        const Sky& sky = life.sky;
        const F32 x = life.sunAt(), edge = std::min(x, life.width - x) / (30.f * life.side);
        const F32 alpha = sky.body * AeloMotion::clamp01(edge) * life.grown(x) * (1.f - AeloMotion::clamp01(life.calm.value));
        if (alpha < .01f) return;
        const F32 base = p.at(x) * life.risen(x) + life.lift(x), r = (sky.moon ? 7.5f : 9.f) * life.side;
        const F32 y = base + (4.f + 92.f * sky.height) * life.side;
        const LLColor4 tone = sky.moon ? LLColor4(.86f, .91f, 1.f) : AurexaProfileDraw::mix(LLColor4(1.f, .95f, .80f), LLColor4(1.f, .72f, .36f), sky.gold);
        gGL.begin(LLRender::TRIANGLES);
        const auto ring = [&](F32 in, F32 out, F32 a, F32 b)
        {
            for (S32 i = 0; i < 40; ++i)
            {
                const F32 s = F_TWO_PI * i / 40.f, e = F_TWO_PI * (i + 1) / 40.f;
                const F32 cs = std::cos(s), ss = std::sin(s), ce = std::cos(e), se = std::sin(e);
                vertex(x + cs * in, y + ss * in, tone, a); vertex(x + cs * out, y + ss * out, tone, b); vertex(x + ce * out, y + se * out, tone, b);
                if (in <= 0.f) continue;
                vertex(x + cs * in, y + ss * in, tone, a); vertex(x + ce * out, y + se * out, tone, b); vertex(x + ce * in, y + se * in, tone, a);
            }
        };
        ring(r, r * 4.4f, .34f * alpha, 0.f);
        ring(0.f, r - .5f, alpha, alpha);
        ring(r - .5f, r + .5f, alpha, .34f * alpha);
        gGL.end();
    }

    // Everyone around you, standing where they are. Friends carry a picture.
    void crowd() const
    {
        for (const auto* s : c.crowd)
        {
            const F32 x = s->x.value, side = life.side, up = AeloMotion::clamp01(s->up.value);
            const F32 alpha = up * life.shown(x) * AeloMotion::clamp01(std::min(x, life.width - x) / (24.f * side));
            if (alpha < .01f) continue;
            const Palette q = at(x);
            const F32 size = s->size(side) * (1.f + .14f * s->hover.value), y = markerY(*s, p, life);
            const F32 root = y - s->size(side) * .5f - s->stalk(side) * s->up.value;
            const LLColor4 stem = AurexaProfileDraw::mix(pale(x), signal(), s->friendly ? 1.f : AeloMotion::clamp01(s->hover.value)) % alpha;
            AurexaProfileDraw::rounded(LLRect(px(x) - 1, px(y), px(x) + 1, px(root) - 1), 0.f, stem, stem);
            const LLRect disc = square(x, y, px(size));
            if (!s->friendly)
            {
                LLRect rim(disc);
                rim.stretch(2);
                AurexaProfileDraw::ellipse(rim, q.face % alpha);
                AurexaProfileDraw::ellipse(disc, AurexaProfileDraw::mix(q.ink, signal(), AeloMotion::clamp01(s->hover.value)) % alpha);
                continue;
            }
            AurexaProfileDraw::ellipse(disc, signal() % alpha);
            LLRect inner(disc);
            inner.stretch(-2);
            AurexaProfileDraw::ellipse(inner, q.face % alpha);
            inner.stretch(-1);
            if (pen.person) pen.person(*s, inner, alpha);
        }
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
    }
    // Who you are pointing at, and how far they are.
    void label() const
    {
        const auto* s = c.pointed;
        if (!s || s->hover.value < .2f || s->name.empty()) return;
        const F32 a = AeloMotion::clamp01((s->hover.value - .2f) / .6f) * life.shown(s->x.value);
        const Palette q = at(s->x.value);
        const S32 w = std::min(p.width - 12, pen.measure(s->name, 1.f, Pen::Bold) + 22);
        const S32 left = std::min(std::max(px(s->x.value) - w / 2, 6), p.width - w - 6);
        const S32 base = px(markerY(*s, p, life) + s->size(life.side) * .6f) + 8 - px((1.f - a) * 5.f);
        const LLRect plate(left, base + 26, left + w, base);
        AurexaProfileDraw::rounded(plate, 8.f, q.ink % a, q.ink % a);
        pen.text(s->name, plate.getCenterX(), plate.getCenterY(), q.face % a, w - 10, 1.f, 1, Pen::Bold);
    }

    // Content comes up with the land under it; icons also ride its movement.
    struct Ride { S32 rise, bob; F32 alpha; };
    Ride ride(F32 x) const
    {
        const F32 up = life.risen(x);
        return {px((up - 1.f) * 34.f), px(life.moved(x) * .6f), life.shown(x)};
    }
    static LLRect shift(LLRect box, S32 y) { box.translate(0, y); return box; }

    LLColor4 well(const LLRect& box, const Face& f, const Motion& m, const Palette& q, F32 alpha, bool round, bool rest = false) const
    {
        using AurexaProfileDraw::mix;
        const F32 on = AeloMotion::clamp01(m.on.value), hover = AeloMotion::clamp01(m.hover.value), press = AeloMotion::clamp01(m.press.value);
        LLRect in(box);
        in.stretch(-(round ? 1 : 2));
        const F32 amount = hover * .10f + press * .12f;
        const LLColor4 tint = mix(q.ink, q.face, on);
        // The highlight opens from the middle of the key and gives as you press.
        const auto plate = [&](F32 size, const LLColor4& fill)
        {
            LLRect b(in);
            const S32 trim = px((1.f - size) * .5f * std::min(in.getWidth(), in.getHeight()));
            b.stretch(-trim);
            const F32 radius = round ? b.getHeight() * .5f : std::min(11.f, b.getHeight() * .24f);
            AurexaProfileDraw::rounded(b, radius, fill, fill);
        };
        const F32 give = 1.f - .07f * press;
        if (f.focus) plate(1.06f, q.ink % alpha);
        if (rest || f.focus) plate(f.focus ? .97f : give, mix(rest ? q.raised : q.face, q.ink, amount) % alpha);
        else if (hover > .01f || press > .01f) plate((.70f + .30f * std::max(hover, press)) * give, q.ink % (alpha * amount));
        if (on > .01f) plate((.55f + .45f * std::min(1.f, m.on.value)) * give, mix(q.ink, q.face, amount) % (alpha * std::min(1.f, on * 1.6f)));
        if (!life.still && round)
            if (const F32 t = life.since(m.tapped) / .45f; t < 1.f)
            {
                // A round key sends one orange ring out when it is clicked.
                const F32 x = F32(box.getCenterX()), y = F32(box.getCenterY()), r = box.getWidth() * (.46f + .30f * AeloMotion::easeOut(t));
                plain();
                gGL.begin(LLRender::TRIANGLE_STRIP);
                for (S32 i = 0; i <= 40; ++i)
                {
                    const F32 a = F_TWO_PI * i / 40.f, c_ = std::cos(a), s_ = std::sin(a);
                    vertex(x + c_ * (r + 1.f), y + s_ * (r + 1.f), signal(), alpha * (1.f - t));
                    vertex(x + c_ * (r - 1.f), y + s_ * (r - 1.f), signal(), alpha * (1.f - t));
                }
                gGL.end();
                gGL.color4f(1.f, 1.f, 1.f, 1.f);
            }
        return tint % (alpha * (f.enabled ? 1.f : .45f));
    }
    // An icon playing its own gesture. Only the drawing moves.
    void draw(AeloIcons::Icon icon, const LLRect& box, const LLColor4& tone, const Motion& m, F32 extra = 0.f,
        const std::function<void(const LLRect&, const LLColor4&)>* art = nullptr) const
    {
        Pose o = pose(icon, m, life.now, life.still);
        o.turn += extra;
        if (icon == AeloIcons::Icon::Folder && m.hover.value > .5f) icon = AeloIcons::Icon::FolderOpen;
        const F32 k = std::min(box.getWidth(), box.getHeight()) / 22.f;
        const auto paint = [&] { if (art && *art) (*art)(box, tone); else pen.icon(icon, box, tone, 1.9f); };
        const F32 x = (box.mLeft + box.mRight) * .5f, y = (box.mTop + box.mBottom) * .5f + o.pivot * box.getHeight();
        const bool rests = std::abs(o.turn) < .2f && std::abs(o.sx - 1.f) < .004f && std::abs(o.sy - 1.f) < .004f && std::abs(o.dx) < .05f && std::abs(o.dy) < .05f;
        if (rests) { paint(); return; } // crisp when nothing moves
        const AurexaProfileDraw::Placed placed(x + o.dx * k, y + o.dy * k, o.turn, o.sx, o.sy, x, y);
        paint();
    }
    void tip(const LLWString* text, const LLRect& box, F32 hover, const Palette& q, F32 alpha) const
    {
        if (!text || hover <= .55f) return;
        const F32 a = AeloMotion::clamp01((hover - .55f) / .45f) * alpha;
        const S32 w = pen.measure(*text, 1.f, Pen::Bold) + 22;
        S32 left = box.getCenterX() - w / 2;
        left = std::min(std::max(left, 6), p.width - w - 6);
        const S32 base = px(std::max(p.at(F32(box.getCenterX())), F32(box.mTop)) + life.lift(F32(box.getCenterX()))) + 17 - px((1.f - a) * 5.f);
        const LLRect plate(left, base + 26, left + w, base);
        AurexaProfileDraw::rounded(plate, 8.f, q.ink % a, q.ink % a);
        pen.text(*text, plate.getCenterX(), plate.getCenterY(), q.face % a, w - 10, 1.f, 1, Pen::Bold);
    }
    void marker(const LLRect& box, const Face& f, F32 alpha) const
    {
        if (f.minimized) AurexaProfileDraw::rounded(LLRect(box.getCenterX() - 4, box.mBottom + 4, box.getCenterX() + 4, box.mBottom + 1), 1.5f, signal() % alpha, signal() % alpha);
    }
    static S32 fitted(const LLRect& box, F32 part) { return std::max(10, px(std::min(box.getWidth(), box.getHeight()) * part)); }

    // The theme's folded-thread mark, breathing at the top of the hill.
    void mark(const LLRect& box, const LLColor4& ink, const Motion& m) const
    {
        const F32 k = std::min(box.getWidth(), box.getHeight()) / 34.f, x = F32(box.getCenterX()), y = F32(box.getCenterY());
        const F32 t = life.drift * 1.05f, pitch = 2.f + .18f * std::sin(t) + (life.still ? 0.f : 1.1f * m.hover.value - 1.2f * m.press.value); // its folds fan open
        plain();
        for (S32 j = -3; j <= 3; ++j)
        {
            const F32 radius = 3.f + .44f * std::sin(t + .55f * j);
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for (S32 i = 0; i <= 30; ++i)
            {
                const F32 a = F_TWO_PI * i / 30.f, co = std::cos(a), si = std::sin(a);
                const F32 ex = x + k * (10.f * co + j), ey = y + k * (6.f * co + radius * si - pitch * j);
                F32 nx = -(6.f * -si + radius * co), ny = -10.f * si;
                const F32 length = std::max(.1f, std::sqrt(nx * nx + ny * ny));
                nx *= .62f / length; ny *= .62f / length;
                vertex(ex + nx, ey + ny, ink, .85f);
                vertex(ex - nx, ey - ny, ink, .85f);
            }
            gGL.end();
        }
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
    }

    void hill()
    {
        constexpr std::array<std::pair<Key, AeloIcons::Icon>, 7> row{{{Overview, AeloIcons::Icon::None},
            {Inventory, AeloIcons::Icon::Folder}, {People, AeloIcons::Icon::People}, {Search, AeloIcons::Icon::Search},
            {World, AeloIcons::Icon::Map}, {Back, AeloIcons::Icon::Back}, {Forward, AeloIcons::Icon::Forward}}};
        for (const auto& [key, icon] : row)
        {
            const Face& f = c.keys[key];
            const LLRect& box = p.keys[key];
            if (!f.shown || box.isEmpty() || (key == Search && p.map && box.mLeft > p.width / 2)) continue;
            const F32 x = F32(box.getCenterX());
            const Ride r = ride(x);
            if (r.alpha <= 0.f) continue;
            const Palette q = at(x);
            const LLRect place = shift(box, r.rise);
            const Motion& m = life.buttons[key];
            const LLColor4 tone = well(place, f, m, q, r.alpha, false);
            const LLRect art = shift(square(x, F32(place.getCenterY()), fitted(box, key == Overview ? .92f : .56f)), r.bob);
            if (key == Overview) mark(art, tone, m);
            else draw(icon, art, tone, m);
            marker(place, f, r.alpha);
            if (S32(key) < S32(c.navNames.size())) tip(c.navNames[size_t(key)], box, m.hover.value, q, r.alpha);
        }
        const LLRect& face = p.keys[Portrait];
        const Ride r = ride(F32(face.getCenterX()));
        if (r.alpha > 0.f)
        {
            const Palette q = at(F32(face.getCenterX()));
            // The portrait leans towards you, and gives when pressed.
            const Motion& m = life.buttons[Portrait];
            const F32 size_ = face.getWidth() * (life.still ? 1.f : 1.f + .07f * m.hover.value - .10f * m.press.value);
            const LLRect disc = square(F32(face.getCenterX()), F32(face.getCenterY() + r.rise), px(size_));
            AurexaProfileDraw::ellipse(disc, AurexaProfileDraw::mix(q.rule, q.ink, std::max(c.keys[Portrait].focus ? 1.f : 0.f, .15f + .6f * std::min(1.f, life.buttons[Portrait].hover.value))) % r.alpha);
            LLRect inner(disc);
            inner.stretch(-2);
            pen.portrait(inner, q.ink, r.alpha);
            const S32 size = fitted(disc, .27f);
            const LLRect gem = square(F32(disc.mRight - size / 2), F32(disc.mBottom + size / 2), size + 4);
            AurexaProfileDraw::ellipse(gem, q.face % r.alpha);
            LLRect light(gem);
            light.stretch(-2);
            AurexaProfileDraw::ellipse(light, c.statusColor % r.alpha);
        }
        const LLRect& where = p.keys[Place];
        const Ride w = ride(F32(where.getCenterX()));
        if (w.alpha <= 0.f || !c.place) return;
        const Palette q = at(F32(where.getCenterX()));
        const LLRect box = shift(where, w.rise);
        well(box, c.keys[Place], life.buttons[Place], q, w.alpha, false);
        const S32 left = box.mLeft + px(6.f * p.side), room = box.getWidth() - px(9.f * p.side), mid = box.getCenterY();
        pen.text(*c.place, left, mid + px(9.f * p.side), q.ink % w.alpha, room, 1.16f * p.side, 0, Pen::Bold);
        if (c.detail) pen.text(*c.detail, left, mid - px(9.f * p.side), q.muted % w.alpha, room, p.side, 0, Pen::Plain);
    }

    void tool(const Tool& tool, const LLRect& box, const Motion& m) const
    {
        if (!tool.face.shown || box.isEmpty()) return;
        const F32 x = F32(box.getCenterX());
        const Ride r = ride(x);
        if (r.alpha <= 0.f) return;
        const Palette q = at(x);
        const LLRect place = shift(box, r.rise);
        const LLColor4 tone = well(place, tool.face, m, q, r.alpha, false);
        const S32 caption = p.captions && tool.name ? px(14.f * p.dock) : 0;
        const S32 size = std::max(12, px(std::min(box.getHeight() - caption - 12.f * p.dock, box.getWidth() * .62f)));
        const S32 middle = place.mBottom + caption + (place.getHeight() - caption) / 2 + (caption ? px(1.5f * p.dock) : 0);
        draw(tool.icon, shift(square(x, F32(middle), size), r.bob), tone, m, 0.f, &tool.art);
        if (caption)
        {
            const auto weight = tool.face.on ? Pen::Bold : Pen::Plain;
            const S32 room = box.getWidth() - 3, wide = pen.measure(*tool.name, .96f * p.dock, weight);
            pen.text(*tool.name, box.getCenterX(), place.mBottom + px(11.f * p.dock), tone, room,
                .96f * p.dock * std::max(.8f, std::min(1.f, F32(room) / std::max(1, wide + 1))), 1, weight);
        }
        else tip(tool.name, box, m.hover.value, q, r.alpha);
        marker(place, tool.face, r.alpha);
    }
    void plateau()
    {
        for (S32 i = 0; i < p.visible; ++i) tool(c.tools[size_t(i)], p.tools[size_t(i)], life.buttons[size_t(KeyCount + i)]);
        tool(c.all, p.all, life.buttons[AllTools]);
        if (!p.visible || !c.all.face.shown) return;
        const F32 x = F32(p.all.mLeft) - 5.f * p.dock;
        const Ride r = ride(x);
        const S32 left = px(x), mid = p.all.getCenterY() + r.rise, half = px(14.f * p.dock);
        const LLColor4 tone = at(x).rule % r.alpha;
        AurexaProfileDraw::rounded(LLRect(left, mid + half, left + 1, mid - half), 0.f, tone, tone);
    }

    void slope() const
    {
        const auto reading = [&](Key key, const LLWString* text, const LLColor4& tone, F32 size, Pen::Weight weight, bool light)
        {
            const LLRect& box = p.keys[key];
            const Face& f = c.keys[key];
            if (box.isEmpty() || !text || !f.shown) return;
            const Ride r = ride(F32(box.getCenterX()));
            if (r.alpha <= 0.f) return;
            const Palette q = at(F32(box.getCenterX()));
            const LLRect place = shift(box, r.rise);
            const Motion& m = life.buttons[key];
            well(place, f, m, q, r.alpha, false);
            // A reading steps out of its column when you point at it.
            const S32 right = place.mRight - px((8.f + (life.still ? 0.f : 4.f * m.hover.value)) * p.side);
            S32 room = box.getWidth() - px(12.f * p.side);
            if (light) room -= px(12.f * p.side);
            pen.text(*text, right, place.getCenterY(), tone % r.alpha, room, size * p.side, 2, weight);
            if (light)
            {
                const S32 wide = std::min(room, pen.measure(*text, size * p.side, weight));
                AurexaProfileDraw::ellipse(square(F32(right - wide) - 9.f * p.side, F32(place.getCenterY()), px(7.f * p.side)), c.speedColor % r.alpha);
            }
        };
        const Palette q = at(F32(p.slope.getCenterX()));
        reading(Time, c.time, q.ink, 1.08f, Pen::Bold, false);
        reading(Balance, c.balance, c.balanceGlow ? c.balanceColor : q.muted, 1.f, Pen::Plain, false);
        reading(Speed, c.speed, q.muted, 1.f, Pen::Plain, true);
        if (!p.keys[Summary].isEmpty() && c.keys[Summary].shown)
        {
            const LLRect& box = p.keys[Summary];
            const Ride r = ride(F32(box.getCenterX()));
            const LLRect place = shift(box, r.rise);
            const LLColor4 tone = well(place, c.keys[Summary], life.buttons[Summary], q, r.alpha, true, true);
            draw(AeloIcons::Icon::Performance, shift(square(F32(box.getCenterX()), F32(place.getCenterY()), fitted(box, .5f)), r.bob), tone, life.buttons[Summary]);
        }
    }

    void summit() const
    {
        if (p.map) chart();
        const F32 x = p.map ? p.mapX - p.domeR * .6f : F32(p.summit.getCenterX());
        const Ride r = ride(x);
        if (r.alpha <= 0.f) return;
        const std::array<std::pair<Key, AeloIcons::Icon>, 7> ring{{{Finish, c.dark ? AeloIcons::Icon::Moon : AeloIcons::Icon::Sky},
            {Settings, AeloIcons::Icon::Settings}, {Mixer, AeloIcons::Icon::Sliders},
            {Sound, c.muted ? AeloIcons::Icon::Muted : AeloIcons::Icon::Speaker}, {Voice, AeloIcons::Icon::Voice},
            {Bell, AeloIcons::Icon::Bell}, {Search, AeloIcons::Icon::Search}}};
        S32 order = 0;
        for (const auto& [key, icon] : ring)
        {
            const LLRect& box = p.keys[key];
            const Face& f = c.keys[key];
            if (box.isEmpty() || !f.shown || (key == Search && box.mLeft < p.width / 2)) continue;
            const Palette q = at(F32(box.getCenterX()));
            // Keys step out of the map one after another.
            const F32 turn = life.still ? 1.f : AeloMotion::easeOut((life.since(life.introAt) - .55f - .05f * order++) / .4f);
            if (turn <= 0.f) continue;
            const F32 cx = p.map ? AeloMotion::mix(p.mapX, F32(box.getCenterX()), turn) : F32(box.getCenterX());
            const F32 cy = p.map ? AeloMotion::mix(p.mapY, F32(box.getCenterY()), turn) : F32(box.getCenterY());
            const LLRect place = shift(square(cx, cy, box.getWidth()), r.rise);
            const Motion& m = life.buttons[key];
            const LLColor4 tone = well(place, f, m, q, r.alpha * turn, true, true);
            const LLRect art = square(cx, cy + r.rise, fitted(box, .54f));
            F32 swing = 0.f;
            if (key == Bell && !life.still && life.since(life.pulseAt) < 1.f)
            {
                const F32 t = life.since(life.pulseAt); // the bell nods as the pulse leaves it
                swing = 24.f * std::sin(t * 21.f) * (1.f - t) * (1.f - t);
            }
            if (key == Finish && life.wiping()) // sun and moon trade places as the paper changes
            {
                const F32 t = life.since(life.sweepAt) / .7f;
                swing = 180.f * (1.f - AeloMotion::easeOut(t));
            }
            draw(icon, art, tone % (key == Voice && c.voiceOff ? .45f : 1.f), m, swing);
            if (key == Bell && c.unreadNews)
            {
                const S32 size = px(8.f * p.side);
                const LLRect spot = square(F32(place.mRight) - size * .62f, F32(place.mTop) - size * .62f, size + 4);
                AurexaProfileDraw::ellipse(spot, q.face % r.alpha);
                LLRect light(spot);
                light.stretch(-2);
                AurexaProfileDraw::ellipse(light, (c.quiet ? q.muted : signal()) % r.alpha);
            }
        }
    }

    void chart() const
    {
        const Ride r = ride(p.mapX - p.domeR * .5f);
        if (r.alpha <= 0.f) return;
        const Palette q = at(p.mapX);
        const F32 x = std::round(p.mapX), y = std::round(p.mapY + r.rise), R = p.mapR;
        const LLRect disc = square(x, y, 2 * px(R));
        const bool hot = c.mapHot;
        AurexaProfileDraw::ellipse(disc, AurexaProfileDraw::mix(q.rule, q.ink, hot ? .8f : .25f) % r.alpha);
        LLRect paper(disc);
        paper.stretch(-1);
        AurexaProfileDraw::ellipse(paper, q.raised % r.alpha);
        const F32 grow = life.surveyed(), inner = R - 3.f;
        plain();
        gGL.begin(LLRender::TRIANGLES);
        const auto thread = [&](F32 ax, F32 ay, F32 bx, F32 by, F32 half, const LLColor4& ink)
        {
            F32 nx = ay - by, ny = bx - ax;
            const F32 length = std::sqrt(nx * nx + ny * ny);
            if (length < .01f) return;
            nx *= half / length; ny *= half / length;
            const LLColor4 none = ink % 0.f;
            for (const F32 way : {-1.f, 1.f})
            {
                const F32 ox = nx * way, oy = ny * way;
                vertex(ax, ay, ink, 1.f); vertex(bx, by, ink, 1.f); vertex(ax + ox, ay + oy, none, 1.f);
                vertex(ax + ox, ay + oy, none, 1.f); vertex(bx, by, ink, 1.f); vertex(bx + ox, by + oy, none, 1.f);
            }
        };
        for (auto l : land.lines)
        {
            l.ax += land.slideX; l.bx += land.slideX; l.ay += land.slideY; l.by += land.slideY;
            const F32 reach = std::sqrt(std::max(l.ax * l.ax + l.ay * l.ay, l.bx * l.bx + l.by * l.by));
            const F32 seen = AeloMotion::clamp01((grow * 1.15f - reach) / .12f);
            const F32 fade = AeloMotion::clamp01((1.01f - reach) / .10f);
            if (seen <= 0.f || fade <= 0.f) continue;
            const F32 front = AeloMotion::clamp01(1.f - std::abs(grow * 1.15f - reach) / .16f) * (grow < 1.f ? 1.f : 0.f);
            const LLColor4 ink = AurexaProfileDraw::mix(q.ink, signal(), front) % ((l.shore ? .95f : l.strong ? .70f : .42f) * seen * fade * r.alpha);
            thread(x + l.ax * inner, y + l.ay * inner, x + l.bx * inner, y + l.by * inner, l.shore ? 1.7f : 1.15f, ink);
        }
        if (land.lines.empty())
            for (S32 ring = 1; ring <= 3; ++ring) // flat ground or open sky: plain distance rings
            {
                const F32 radius = inner * ring * .25f * grow;
                for (S32 i = 0; i < 48; ++i)
                {
                    const F32 a = F_TWO_PI * i / 48.f, b = F_TWO_PI * (i + 1) / 48.f;
                    thread(x + std::cos(a) * radius, y + std::sin(a) * radius, x + std::cos(b) * radius, y + std::sin(b) * radius, 1.1f, q.ink % (.22f * r.alpha));
                }
            }
        // The way you are looking.
        const F32 open = .42f, look = R * .74f;
        for (S32 i = 0; i < 10; ++i)
        {
            const F32 a = c.heading - open + 2.f * open * i / 10.f, b = c.heading - open + 2.f * open * (i + 1) / 10.f;
            const LLColor4 warm = signal() % (.42f * r.alpha);
            vertex(x, y, warm, 1.f);
            vertex(x + std::cos(a) * look, y + std::sin(a) * look, warm, 0.f);
            vertex(x + std::cos(b) * look, y + std::sin(b) * look, warm, 0.f);
        }
        gGL.end();
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
        for (const auto& dot : c.people)
        {
            const F32 dx = x + dot.x * inner, dy = y + dot.y * inner;
            const S32 size = px((dot.friendly ? 8.f : 6.f) * p.side);
            AurexaProfileDraw::ellipse(square(dx, dy, size + 3), q.raised % r.alpha);
            AurexaProfileDraw::ellipse(square(dx, dy, size), (dot.friendly ? signal() : q.ink) % r.alpha);
        }
        AurexaProfileDraw::ellipse(square(x, y, px(12.f * p.side)), q.raised % r.alpha);
        AurexaProfileDraw::ellipse(square(x, y, px(8.f * p.side)), signal() % r.alpha);
        if (c.north)
        {
            const LLRect plate = square(x, y + R - 9.f * p.side, px(15.f * p.side));
            AurexaProfileDraw::ellipse(plate, q.raised % r.alpha);
            pen.text(*c.north, plate.getCenterX(), plate.getCenterY(), q.ink % r.alpha, 20, .92f * p.side, 1, Pen::Bold);
        }
    }

    void flags() const
    {
        // Unread chats plant a survey flag on the ridge over the Chats tool.
        const F32 up = life.flag.value;
        if (up > .02f)
            for (S32 i = 0; i < p.visible; ++i)
            {
                if (!c.tools[size_t(i)].chat || !c.tools[size_t(i)].face.shown) continue;
                const LLRect& box = p.tools[size_t(i)];
                const F32 x = F32(box.getCenterX()) + box.getWidth() * .20f;
                const Ride r = ride(x);
                if (r.alpha <= 0.f) break;
                const F32 root = p.at(x) * life.risen(x) + life.moved(x) + life.lift(x), top = root + 27.f * p.side * up;
                const Palette q = at(x);
                const S32 pole = px(x), wide = c.unreadText ? std::max(px(18.f * p.side), pen.measure(*c.unreadText, .88f * p.side, Pen::Bold) + px(11.f * p.side)) : px(16.f * p.side);
                const F32 drop = 14.f * p.side * std::min(1.f, up);
                const LLColor4 line_ = q.ink % r.alpha;
                AurexaProfileDraw::rounded(LLRect(pole, px(top), pole + 2, px(root)), 0.f, line_, line_);
                plain();
                gGL.begin(LLRender::TRIANGLE_STRIP);
                for (S32 k = 0; k <= 12; ++k)
                {
                    const F32 u = k / 12.f, wave = life.still ? 0.f : std::sin(u * 5.f - life.drift * 3.4f) * 1.6f * u;
                    vertex(pole + 2.f + u * wide, top + wave, signal(), r.alpha);
                    vertex(pole + 2.f + u * wide, top - drop + wave, signal(), r.alpha);
                }
                gGL.end();
                gGL.color4f(1.f, 1.f, 1.f, 1.f);
                if (c.unreadText && up > .7f)
                    pen.text(*c.unreadText, pole + 2 + wide / 2, px(top - drop * .5f), LLColor4(.07f, .07f, .08f, r.alpha), wide, .88f * p.side, 1, Pen::Bold);
                break;
            }
        // Roleplay's two buttons.
        for (const bool first : {true, false})
        {
            const LLRect& box = first ? p.label : p.pause;
            const Face& f = first ? c.label : c.pause;
            const LLWString* text = first ? c.labelText : c.pauseText;
            if (box.isEmpty() || !f.shown || !text) continue;
            const Ride r = ride(F32(box.getCenterX()));
            const Palette q = at(F32(box.getCenterX()));
            const Motion& m = life.buttons[first ? LabelKey : PauseKey];
            AurexaProfileDraw::rounded(box, 8.f, q.ink % (.75f * r.alpha), q.ink % (.75f * r.alpha));
            LLRect in(box);
            in.stretch(-1);
            const LLColor4 fill = AurexaProfileDraw::mix(q.face, q.ink, .10f * AeloMotion::clamp01(m.hover.value) + .10f * AeloMotion::clamp01(m.press.value) + (f.focus ? .08f : 0.f)) % r.alpha;
            AurexaProfileDraw::rounded(in, 7.f, fill, fill);
            pen.text(*text, box.getCenterX(), box.getCenterY() + (life.still ? 0 : px(1.5f * (m.hover.value - 2.f * m.press.value))), q.ink % r.alpha, box.getWidth() - 10, p.side, 1, Pen::Plain);
        }
    }
};
}
