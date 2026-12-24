/** Finds the loose cloth in what somebody wears. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelocloth.h"

#include <atomic>
#include <cctype>
#include <limits>
#include <numeric>
#include <string>
#include <unordered_map>

// A garment is looked at on a body that stands straight with its legs
// together. Whatever wraps one leg by itself (trousers, stockings, shorts under
// a skirt) reaches deep between the legs: it stays as it is. What goes round
// both of them hangs, and moves as far as it was fitted away from the body.
// All of it follows one net, so layers stay in order and nothing tears.
// No viewer or graphics dependencies: this runs on a worker thread.
namespace AeloCloth
{
struct Mesh
{
    std::vector<Vec> points;                 // body axes, from the hips
    std::vector<std::uint32_t> triangles;
    std::vector<Ball> body;                  // standing straight
    float waist = .1f;                       // nothing above it moves
    std::string name;
};
// Where one point of the mesh holds on.
struct Hook
{
    int column = -1;                         // -1 stays still
    float level = 0.f;                       // 0 to levels - 1
    float across = 0.f;                      // towards the next column
};
struct Rig
{
    Net net;
    std::vector<Hook> hooks;                 // one for each point
    Fabric fabric = Fabric::Cotton;
    float top = 0.f, hem = 0.f;
    bool slit = false;                       // open somewhere
    const char* problem = nullptr;
};
// How cloth is worn above the waist, to tell a cape from a coat.
struct Drop
{
    int from = 1;                        // 0 finds out, 1 hangs from the waist, 2 from the shoulders
    bool sleeves = false;
    bool over = false;                   // lies over the arms without going round them
    bool cape = false;                   // already known to be one
    float neck = .5f;                    // how high its base is
    std::vector<Ball> chest;             // the body above the waist, without arms
};

// The outline round the body at every height, as if a tape went round it: the
// space between the legs counts as inside.
class Outline
{
public:
    explicit Outline(const std::vector<Ball>& body)
    {
        if (body.empty()) return;
        mLow = (std::numeric_limits<float>::max)();
        mHigh = -mLow;
        for (const auto& ball : body)
        {
            const float tall = height(ball);
            mLow = (std::min)(mLow, ball.centre.y - tall);
            mHigh = (std::max)(mHigh, ball.centre.y + tall);
        }
        for (int k = 0; k < slices; ++k)
        {
            const float y = mLow + (mHigh - mLow) * (float(k) + .5f) / float(slices);
            for (const auto& ball : body)
            {
                const Vec a{ball.x.y * ball.radius.x, ball.y.y * ball.radius.y, ball.z.y * ball.radius.z};
                const float tall = length(a), t = (y - ball.centre.y) / tall;
                if (std::abs(t) > 1.f) continue;
                mKnown[k] = true;
                const Vec up = a * (1.f / tall);
                // Legs do not end in a point the way these shapes do.
                const float wide = std::sqrt(1.f - .5f * t * t);
                for (int d = 0; d < ways; ++d)
                {
                    const Vec way = direction(d);
                    const Vec g{dot(way, ball.x) * ball.radius.x, dot(way, ball.y) * ball.radius.y, dot(way, ball.z) * ball.radius.z};
                    const float lean = dot(g, up);
                    mReach[k][d] = (std::max)(mReach[k][d], dot(ball.centre, way) + t * lean + wide * length(g - up * lean));
                }
            }
        }
        // Between two parts, and past the last one, the nearest known height counts.
        const auto known = mKnown;
        for (int k = 0; k < slices; ++k)
            for (int away = 1; away < slices && !mKnown[k]; ++away)
                for (const int other : {k - away, k + away})
                    if (other >= 0 && other < slices && known[other] && !mKnown[k]) { mReach[k] = mReach[other]; mKnown[k] = true; }
    }
    // About how far outside the tape a point is. Below 0 it is within it.
    float distance(Vec p) const
    {
        const auto& reach = mReach[slice(p.y)];
        float most = -1.f;
        for (int d = 0; d < ways; ++d) most = (std::max)(most, dot(Vec{p.x, 0.f, p.z}, direction(d)) - reach[d]);
        return most;
    }
    Vec middle(float y) const
    {
        const auto& reach = mReach[slice(y)];
        return {(reach[ways/4] - reach[ways*3/4]) * .5f, y, (reach[0] - reach[ways/2]) * .5f};
    }

private:
    static constexpr int slices = 72, ways = 48;
    std::array<std::array<float, ways>, slices> mReach = none();
    std::array<bool, slices> mKnown{};
    float mLow = 0.f, mHigh = 1.f;
    static std::array<std::array<float, ways>, slices> none()
    {
        std::array<std::array<float, ways>, slices> all;
        for (auto& row : all) row.fill(-1.f);
        return all;
    }
    static float height(const Ball& ball)
    {
        return length(Vec{ball.x.y * ball.radius.x, ball.y.y * ball.radius.y, ball.z.y * ball.radius.z});
    }
    static const Vec& direction(int d)
    {
        static const auto table = []
        {
            std::array<Vec, ways> all;
            for (int i = 0; i < ways; ++i) all[i] = {std::sin(6.2831853f * float(i) / ways), 0.f, std::cos(6.2831853f * float(i) / ways)};
            return all;
        }();
        return table[d];
    }
    int slice(float y) const { return std::clamp(int((y - mLow) / (std::max)(mHigh - mLow, 1.e-4f) * float(slices)), 0, slices - 1); }
};

inline Fabric fabricFromName(std::string name)
{
    for (char& c : name) c = char(std::tolower(static_cast<unsigned char>(c)));
    const auto any = [&name](std::initializer_list<const char*> words)
    {
        for (const char* word : words) if (name.find(word) != std::string::npos) return true;
        return false;
    };
    if (any({"denim", "jean"})) return Fabric::Denim;
    if (any({"leather", "latex", "pvc", "vinyl", "suede"})) return Fabric::Leather;
    if (any({"knit", "wool", "sweater", "cashmere", "crochet"})) return Fabric::Knit;
    if (any({"silk", "satin", "chiffon", "tulle", "lace", "organza", "sheer", "gown", "tutu", "flowy", "sarong", "veil", "wedding"})) return Fabric::Silk;
    if (any({"trench", "peacoat", "overcoat", "duster"})) return Fabric::Denim;
    return Fabric::Cotton;
}

// "Cape" in a name, and not in "landscape".
inline bool namedCape(std::string name)
{
    for (char& c : name) c = char(std::tolower(static_cast<unsigned char>(c)));
    for (const char* word : {"cloak", "mantle", "poncho", "shawl"}) if (name.find(word) != std::string::npos) return true;
    for (std::size_t at = name.find("cape"); at != std::string::npos; at = name.find("cape", at + 1))
        if (!at || !std::isalpha(static_cast<unsigned char>(name[at - 1]))) return true;
    return false;
}

inline Rig findCloth(const Mesh& mesh, const std::atomic<bool>* stop = nullptr, const Drop& drop = {})
{
    Rig rig;
    rig.fabric = fabricFromName(mesh.name);
    const auto stopped = [stop] { return stop && *stop; };
    const int count = int(mesh.points.size());
    rig.hooks.assign(count, {});
    if (!count || mesh.body.empty()) { rig.problem = "Still being fitted. Try again in a moment."; return rig; }

    // Points in the same place are one, and what they join is one piece.
    std::vector<int> weld(count), piece;
    std::vector<Vec> points;
    {
        std::unordered_map<std::uint64_t, int> seen;
        seen.reserve(std::size_t(count));
        for (int i = 0; i < count; ++i)
        {
            const auto cell = [](float v) { return std::uint64_t(std::int64_t(std::lround(v * 5000.f)) & 0x1FFFFF); };
            const Vec p = mesh.points[i];
            const auto [it, fresh] = seen.try_emplace(cell(p.x) << 42 | cell(p.y) << 21 | cell(p.z), int(points.size()));
            if (fresh) points.push_back(p);
            weld[i] = it->second;
        }
    }
    const int welded = int(points.size());
    piece.resize(welded);
    std::iota(piece.begin(), piece.end(), 0);
    const auto root = [&piece](int i) { while (piece[i] != i) i = piece[i] = piece[piece[i]]; return i; };
    for (std::size_t t = 0; t + 2 < mesh.triangles.size(); t += 3)
    {
        if ((t & 0xFFFF) == 0 && stopped()) return rig;
        const int a = root(weld[mesh.triangles[t]]), b = root(weld[mesh.triangles[t+1]]), c = root(weld[mesh.triangles[t+2]]);
        piece[b] = a;
        piece[root(c)] = a;
    }
    for (int i = 0; i < welded; ++i) piece[i] = root(i);
    if (stopped()) return rig;

    struct Part
    {
        int points = 0, below = 0, deep = 0, left = 0, right = 0;
        std::uint64_t bands = 0, deepBands = 0;  // 4 cm each down the legs: where it is, and where it is between them
        float between = -1.e9f;                  // the highest of it that is between the legs
        Vec low{1.e9f, 1.e9f, 1.e9f}, high{-1.e9f, -1.e9f, -1.e9f};
        bool cloth = false, small0 = false, shut = false, leg = false;
    };
    std::unordered_map<int, Part> parts;
    // A cape hangs from the shoulders, well clear of the chest and the back,
    // and has no sleeves.
    float start = mesh.waist;
    auto body = mesh.body;
    if (drop.from != 1 && !drop.chest.empty())
    {
        body.insert(body.end(), drop.chest.begin(), drop.chest.end());
        const Outline all(body);
        std::unordered_map<int, std::vector<float>> bands;
        std::unordered_map<int, float> tops;
        for (int i = 0; i < welded; ++i)
        {
            const Vec p = points[i];
            auto& top = tops.try_emplace(piece[i], -1.e9f).first->second;
            top = (std::max)(top, p.y);
            if (p.y > mesh.waist + .03f && p.y < drop.neck - .16f) bands[piece[i]].push_back(all.distance(p));
        }
        const bool named = namedCape(mesh.name);
        bool cape = false;
        for (auto& [id, band] : bands)
        {
            if (band.size() < 12) continue;
            std::sort(band.begin(), band.end());
            const float close = band[band.size() / 4], middle = band[band.size() / 2];
            const bool clear = named || drop.over ? middle > .02f : close > .02f && middle > .045f;
            cape = cape || drop.cape || (clear && !drop.sleeves && tops[id] > drop.neck - .15f);
            // What lies on the chest under it stays there.
            parts[id].shut = middle < .012f;
        }
        rig.net.high = cape || drop.from == 2;
        if (rig.net.high)
        {
            // Under the arms if it has sleeves.
            start = (std::max)(mesh.waist, drop.neck - (drop.sleeves ? .26f : .1f));
            rig.net.flow = cape ? .8f : .5f;
        }
        else body = mesh.body;
        if (stopped()) return rig;
    }
    const Outline outline(body);
    std::vector<float> gap(welded);
    for (int i = 0; i < welded; ++i)
    {
        const Vec p = points[i];
        gap[i] = outline.distance(p);
        Part& one = parts[piece[i]];
        ++one.points;
        one.low = {(std::min)(one.low.x, p.x), (std::min)(one.low.y, p.y), (std::min)(one.low.z, p.z)};
        one.high = {(std::max)(one.high.x, p.x), (std::max)(one.high.y, p.y), (std::max)(one.high.z, p.z)};
        if (p.y < start - .04f) ++one.below;
        if (p.y >= mesh.waist - .04f) continue;
        const std::uint64_t band = std::uint64_t(1) << std::clamp(int((mesh.waist - .04f - p.y) * 25.f), 0, 63);
        one.bands |= band;
        if (gap[i] < -.028f)
        {
            ++one.deep;
            one.deepBands |= band;
            one.between = (std::max)(one.between, p.y);
        }
        const float side = p.x - outline.middle(p.y).x;
        if (side > .01f) ++one.left;
        else if (side < -.01f) ++one.right;
    }
    // Between the legs: it goes round one of them, not round both. Wide legs
    // are only between them along the inside seam, but all the way down.
    const auto many = [](std::uint64_t bits) { int n = 0; for (; bits; bits &= bits - 1) ++n; return n; };
    float crotch = -1.e9f;
    for (auto& [id, one] : parts)
    {
        one.small0 = length(one.high - one.low) < .07f;
        const int along = many(one.deepBands);
        one.leg = !one.small0 && one.deep > 0 && (one.deep * 12 > one.below || (along >= 3 && along * 2 >= many(one.bands)));
        if (one.leg) crotch = (std::max)(crotch, one.between);
    }
    float top = -1.e9f, low0 = 1.e9f;
    for (auto& [id, one] : parts)
    {
        // Pants are often sewn from pieces: a seat, a front and a back for each
        // leg, cuffs and pockets. All of that goes with the legs. Only what goes
        // round both legs, and well below the seat, is a skirt over them.
        const bool aside = (std::min)(one.left, one.right) * 10 <= one.left + one.right;
        const bool pants = one.leg || (crotch > -1.e8f && (aside || one.low.y > crotch - .06f));
        one.cloth = !one.small0 && !pants && one.below > one.points / 50 && one.low.y < start - .06f && !(rig.net.high && one.shut);
        if (!one.cloth) continue;
        top = (std::max)(top, one.high.y);
        low0 = (std::min)(low0, one.low.y);
    }
    constexpr const char* tight = "This fits closely, so nothing in it hangs loose.";
    if (top < -1.e8f) { rig.problem = tight; return rig; }
    top = (std::min)(top, start);
    // A loose thread does not make it longer.
    std::vector<float> heights, close;
    for (int i = 0; i < welded; ++i)
    {
        if (!parts[piece[i]].cloth || points[i].y > top) continue;
        heights.push_back(points[i].y);
        if (points[i].y > top - .1f) close.push_back(gap[i]);
    }
    if (heights.size() < 12) { rig.problem = tight; return rig; }
    std::nth_element(heights.begin(), heights.begin() + std::ptrdiff_t(heights.size() / 200), heights.end());
    const float hem = heights[heights.size() / 200], tall = top - hem;
    if (tall < .07f) { rig.problem = "This is too short to swing."; return rig; }
    rig.top = top;
    rig.hem = hem;
    // Bodies are larger than what they are measured by. Where it lies close
    // tells by how much.
    if (!close.empty())
    {
        const auto where = close.begin() + std::ptrdiff_t(close.size() / 4);
        std::nth_element(close.begin(), where, close.end());
        rig.net.skin = std::clamp(*where, .003f, .03f);
    }

    const Vec axis = outline.middle(top - (std::min)(tall * .5f, .2f));
    constexpr float circle = 6.2831853f, wide = circle / float(around);
    const auto turnOf = [&axis](Vec p) { const float a = std::atan2(p.x - axis.x, p.z - axis.z); return a < 0.f ? a + circle : a; };
    const auto levelOf = [&](float y) { return std::clamp((top - y) / tall, 0.f, 1.f) * float(levels - 1); };
    struct Cell { float inner = 1.e9f, radius = 0.f, gap = 0.f, sum = 0.f; };
    std::array<Cell, nets> cells;
    const auto eachCell = [&](int i, auto&& visit)
    {
        const Vec p = points[i];
        if (p.y > top + tall / float(levels - 1) * .5f || !parts[piece[i]].cloth) return;
        const float u = turnOf(p) / wide, v = levelOf(p.y);
        const int c = int(u), l = (std::min)(int(v), levels - 2);
        const float fu = u - float(c), fv = v - float(l), r = std::hypot(p.x - axis.x, p.z - axis.z);
        visit(cells[at(c, l)], (1.f-fu) * (1.f-fv), r, i);
        visit(cells[at(c+1, l)], fu * (1.f-fv), r, i);
        visit(cells[at(c, l+1)], (1.f-fu) * fv, r, i);
        visit(cells[at(c+1, l+1)], fu * fv, r, i);
    };
    // The innermost layer is what rests on the body.
    for (int i = 0; i < welded; ++i)
        eachCell(i, [](Cell& cell, float share, float r, int) { if (share > .2f) cell.inner = (std::min)(cell.inner, r); });
    for (int i = 0; i < welded; ++i)
        eachCell(i, [&gap](Cell& cell, float share, float r, int point)
        {
            if (r > cell.inner + .03f) return;
            cell.radius += r * share;
            cell.gap += gap[point] * share;
            cell.sum += share;
        });
    if (stopped()) return rig;

    // How far round every triangle reaches, to find where the cloth is open.
    constexpr int fine = 8;
    std::array<std::array<bool, around * fine>, levels> covered{};
    for (std::size_t t = 0; t + 2 < mesh.triangles.size(); t += 3)
    {
        if ((t & 0xFFFF) == 0 && stopped()) return rig;
        int corner[3];
        for (int k = 0; k < 3; ++k) corner[k] = weld[mesh.triangles[t+k]];
        if (!parts[piece[corner[0]]].cloth) continue;
        float from = turnOf(points[corner[0]]), to = from, high = points[corner[0]].y, low = high;
        const float first = from;
        for (int k = 1; k < 3; ++k)
        {
            float a = turnOf(points[corner[k]]);
            if (a - first > circle * .5f) a -= circle;
            if (first - a > circle * .5f) a += circle;
            from = (std::min)(from, a);
            to = (std::max)(to, a);
            high = (std::max)(high, points[corner[k]].y);
            low = (std::min)(low, points[corner[k]].y);
        }
        if (to - from > circle * .4f || low > top) continue;
        const int a = int(std::floor(from / wide * fine)), b = int(std::floor(to / wide * fine));
        const int l0 = int(levelOf(high) + .5f), l1 = int(levelOf(low) + .5f);
        for (int l = l0; l <= l1; ++l)
            for (int k = a; k <= b; ++k) covered[l][((k % (around*fine)) + around*fine) % (around*fine)] = true;
    }
    std::array<float, nets> cut;             // where in the gap to the next column
    cut.fill(.5f);
    int columns = 0;
    for (int c = 0; c < around; ++c)
    {
        int found = 0;
        for (int l = 1; l < levels; ++l) if (cells[at(c, l)].sum > 0.f) ++found;
        rig.net.there[c] = found > 1;
        columns += found > 1;
    }
    if (columns < 3) { rig.problem = tight; return rig; }
    for (int c = 0; c < around; ++c)
        for (int l = 0; l < levels; ++l)
        {
            int open = 0, sum = 0;
            for (int k = 0; k < fine; ++k) if (!covered[l][c*fine + k]) { ++open; sum += k; }
            // Level with nothing at all there it is above or below the cloth.
            const bool some = cells[at(c, l)].sum > 0.f || cells[at(c+1, l)].sum > 0.f;
            if (!open || !some) continue;
            rig.net.open[at(c, l)] = 1.f;
            cut[at(c, l)] = (float(sum) / float(open) + .5f) / float(fine);
        }
    // A hole or a missing hem is not a slit: open down to the hem, and over
    // more than one step. Above it, it closes over the length of one.
    for (int c = 0; c < around; ++c)
    {
        int lowest = levels - 1;
        while (lowest > 0 && cells[at(c, lowest)].sum <= 0.f && cells[at(c+1, lowest)].sum <= 0.f) --lowest;
        int first = lowest + 1;
        while (first > 0 && rig.net.open[at(c, first-1)] > 0.f) --first;
        const bool slit = lowest + 1 - first >= 2;
        rig.slit = rig.slit || (slit && rig.net.there[c] && rig.net.there[(c+1) % around]);
        for (int l = 0; l < levels; ++l)
        {
            rig.net.open[at(c, l)] = slit && l >= first ? 1.f : 0.f;
            if (slit && l > lowest) cut[at(c, l)] = cut[at(c, lowest)];
        }
    }

    // The net: each column straight out from the middle. Where there is no
    // cloth it goes on as the part next to it.
    for (int c = 0; c < around; ++c)
    {
        const float a = wide * float(c);
        int known = -1;
        for (int l = 0; l < levels && known < 0; ++l) if (cells[at(c, l)].sum > 0.f) known = l;
        Cell last;
        if (known >= 0) last = cells[at(c, known)];
        for (int l = 0; l < levels; ++l)
        {
            const Cell& cell = cells[at(c, l)];
            if (cell.sum > 0.f) last = cell;
            const float r = last.sum > 0.f ? last.radius / last.sum : .15f, stands = last.sum > 0.f ? last.gap / last.sum : 0.f;
            rig.net.rest[at(c, l)] = axis + Vec{std::sin(a) * r, top - tall * float(l) / float(levels-1) - axis.y, std::cos(a) * r};
            rig.net.loose[at(c, l)] = smooth(.002f, .034f, stands - rig.net.skin);
            // Where a cape lies on the back it is as free as anywhere else.
            if (rig.net.high) rig.net.loose[at(c, l)] = (std::max)(rig.net.loose[at(c, l)], drop.sleeves ? .45f : .85f);
        }
    }
    float most = 0.f;
    for (int c = 0; c < around; ++c)
        for (int l = 3; l < levels; ++l) if (rig.net.there[c]) most = (std::max)(most, rig.net.loose[at(c, l)]);
    if (most < .3f) { rig.problem = tight; return rig; }
    // One side of the cloth does not hang much looser than what is beside it.
    for (int again = 0; again < 2; ++again)
    {
        const auto before = rig.net.loose;
        for (int c = 0; c < around; ++c)
            for (int l = 1; l < levels; ++l)
            {
                const auto beside = [&](int other) { return rig.net.there[((other % around) + around) % around] ? before[at(other, l)] : before[at(c, l)]; };
                rig.net.loose[at(c, l)] = before[at(c, l)] * .5f + (beside(c-1) + beside(c+1)) * .25f;
            }
    }

    const auto hookAt = [&](Vec p)
    {
        Hook hook;
        if (p.y >= top) return hook;
        const float u = turnOf(p) / wide;
        hook.column = int(u) % around;
        hook.across = u - std::floor(u);
        hook.level = levelOf(p.y);
        const int c = hook.column, l = (std::min)(int(hook.level), levels - 2);
        const bool here = rig.net.there[c], next = rig.net.there[(c+1) % around];
        if (!here && !next) { hook.column = -1; return hook; }
        // At a slit it belongs to its own side only.
        const float part = hook.level - float(l), open = rig.net.open[at(c, l)] * (1.f - part) + rig.net.open[at(c, l+1)] * part;
        const float side = hook.across < cut[at(c, part > .5f ? l+1 : l)] ? 0.f : 1.f;
        hook.across += (side - hook.across) * open;
        if (!here) hook.across = 1.f;
        if (!next) hook.across = 0.f;
        return hook;
    };
    std::unordered_map<int, Hook> knobs;     // buttons and bows move as one
    for (auto& [id, one] : parts)
    {
        if (!one.small0 || one.high.y > top) continue;
        const Vec p = mix(one.low, one.high, .5f);
        Hook hook = hookAt(p);
        if (hook.column < 0) continue;
        const int c = hook.across < .5f ? hook.column : hook.column + 1, l = int(hook.level + .5f);
        const Vec rest = rig.net.rest[at(c, l)];
        if (length(rest - p) < .16f && outline.distance(p) > -.028f) knobs[id] = hook;
    }
    for (int i = 0; i < count; ++i)
    {
        const int id = piece[weld[i]];
        if (parts[id].cloth) rig.hooks[i] = hookAt(points[weld[i]]);
        else if (const auto found = knobs.find(id); found != knobs.end()) rig.hooks[i] = found->second;
    }
    return rig;
}
}
