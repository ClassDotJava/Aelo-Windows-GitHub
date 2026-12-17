/** Finds the parts of a worn necklace that swing by themselves. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelohair.h"
#include "llaelohang.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <unordered_map>
#include <vector>

// One item can hold several chains, a pendant and any number of charms. Seen
// from the lowest point up, every part that hangs has a lowest point of its
// own, and it ends where it meets something that hangs lower. Long ones
// become hanging lines, like a necklace worn alone. Short ones, and the
// pendant where the two sides of a chain meet, are stiff and swing from that
// place. No viewer or graphics dependencies: this runs on a worker thread.
namespace AeloJewelry
{
using AeloChain::Vec; // x: the wearer's left, y: up, z: forward
constexpr int steps = AeloHang::nodes + 1;
constexpr int mostLines = 8;
constexpr int mostCharms = 64;

struct Mesh
{
    std::vector<Vec> points;               // body axes
    std::vector<std::uint32_t> triangles;
    float pinned = .15f;                   // share of the height held still at the top
    bool chest = true;                     // on a bone of the chest or neck
};
// Where something holds on to a line.
struct Grip
{
    int line = -1;
    AeloHang::Hold hold;
};
struct Line
{
    AeloHang::Bounds bounds;
    AeloHang::Lies lies;                   // its front at each step, left and right
    std::array<float, steps> depth{};      // and how far forward that is
    float middle = 0.f, half = 0.f;        // across
    float forward = 0.f;
    Grip on;                               // another line that carries it
};
struct Charm
{
    Vec pivot;
    float length = .02f;                   // from there to its weight
    float reach = .02f;                    // and to its lowest point
    Grip on;
    bool chest = true;
};
struct Hook
{
    std::int16_t line = -1, charm = -1;
    AeloHang::Hold hold;                   // on its line
};
struct Rig
{
    std::vector<Line> lines;               // the largest first; none: it cannot swing
    std::vector<Charm> charms;
    std::vector<Hook> hooks;               // one for each point
};

namespace Split
{
constexpr float cell = .002f;
struct Sets
{
    std::vector<int> up;
    explicit Sets(std::size_t count) : up(count) { std::iota(up.begin(), up.end(), 0); }
    int find(int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }
};
struct Size
{
    Vec low{1.e9f, 1.e9f, 1.e9f}, high{-1.e9f, -1.e9f, -1.e9f};
    void add(Vec p)
    {
        low = {(std::min)(low.x, p.x), (std::min)(low.y, p.y), (std::min)(low.z, p.z)};
        high = {(std::max)(high.x, p.x), (std::max)(high.y, p.y), (std::max)(high.z, p.z)};
    }
};
// The places a mesh passes through, and which ones touch.
struct Grid
{
    std::vector<Vec> at;                   // the mean of what lies in it
    std::vector<int> weight;
    std::vector<int> of;                   // the cell of each point
    std::vector<std::vector<int>> beside;

    static std::uint64_t key(int x, int y, int z)
    {
        return (std::uint64_t(x + (1 << 20)) << 42) | (std::uint64_t(y + (1 << 20)) << 21) | std::uint64_t(z + (1 << 20));
    }
    static int down(float v, float size) { return int(std::floor(v / size)); }

    Grid(const Mesh& mesh, const std::atomic<bool>* stop)
    {
        std::unordered_map<std::uint64_t, int> known;
        std::vector<std::array<int, 3>> where;
        const auto visit = [&](Vec p, bool point)
        {
            const std::array<int, 3> on{down(p.x, cell), down(p.y, cell), down(p.z, cell)};
            const auto [found, fresh] = known.try_emplace(key(on[0], on[1], on[2]), int(at.size()));
            if (fresh) { at.push_back({}); weight.push_back(0); where.push_back(on); }
            const int i = found->second;
            if (point || fresh)
            {
                // Points count, the edges between them only fill the gaps.
                at[i] = at[i] + (p - at[i]) * (1.f / float(++weight[i]));
            }
            return i;
        };
        of.reserve(mesh.points.size());
        for (const Vec p : mesh.points) of.push_back(visit(p, true));
        for (std::size_t t = 0; t + 2 < mesh.triangles.size(); t += 3)
        {
            if (t % 12288 == 0 && stop && stop->load()) return;
            for (int k = 0; k < 3; ++k)
            {
                const auto a = mesh.triangles[t + k], b = mesh.triangles[t + (k + 1) % 3];
                if (a >= mesh.points.size() || b >= mesh.points.size() || of[a] == of[b]) continue;
                const Vec from = mesh.points[a], way = mesh.points[b] - from;
                const int parts = (std::min)(400, int(AeloHang::length(way) / (cell * .8f)));
                for (int i = 1; i < parts; ++i) visit(from + way * (float(i) / float(parts)), false);
            }
        }
        beside.resize(at.size());
        for (std::size_t i = 0; i < at.size(); ++i)
            for (int n = 0; n < 13; ++n)
            {
                // Half of the 26 around it: the other half finds this one.
                const int x = n / 9 - 1, y = n / 3 % 3 - 1, z = n % 3 - 1;
                const auto found = known.find(key(where[i][0] + x, where[i][1] + y, where[i][2] + z));
                if (found == known.end()) continue;
                beside[i].push_back(found->second);
                beside[found->second].push_back(int(i));
            }
    }
    void join(int a, int b) { beside[a].push_back(b); beside[b].push_back(a); }
};

// Loose links, beads and stones belong to whatever is next to them, and so
// does a pendant that hangs a little off its chain.
inline void gather(Grid& grid, const std::atomic<bool>* stop)
{
    constexpr float apart = .014f, tall = .02f, close = .007f, large = .06f;
    const int count = int(grid.at.size());
    Sets sets{grid.at.size()};
    for (int i = 0; i < count; ++i) for (const int k : grid.beside[i]) sets.up[sets.find(i)] = sets.find(k);
    std::unordered_map<std::uint64_t, std::vector<int>> coarse;
    const auto place = [](Vec p) { return std::array<int, 3>{Grid::down(p.x, apart), Grid::down(p.y, apart), Grid::down(p.z, apart)}; };
    for (int i = 0; i < count; ++i) { const auto p = place(grid.at[i]); coarse[Grid::key(p[0], p[1], p[2])].push_back(i); }
    for (int again = 0; again < 12; ++again)
    {
        struct Group { Size size; std::vector<int> cells; };
        std::unordered_map<int, Group> groups;
        for (int i = 0; i < count; ++i)
        {
            auto& group = groups[sets.find(i)];
            group.size.add(grid.at[i]);
            group.cells.push_back(i);
        }
        if (groups.size() < 2) return;
        struct Tie { float away; int a, b; };
        std::vector<Tie> ties;
        for (const auto& [root, group] : groups)
        {
            const float high = group.size.high.y - group.size.low.y;
            if (high >= large || (high >= tall && group.size.high.x - group.size.low.x >= large)) continue;
            if (stop && stop->load()) return;
            Tie best{high < tall ? apart : close, -1, -1};
            const std::size_t skip = 1 + group.cells.size() / 96;
            for (std::size_t c = 0; c < group.cells.size(); c += skip)
            {
                const int i = group.cells[c];
                const auto p = place(grid.at[i]);
                for (int n = 0; n < 27; ++n)
                {
                    const auto found = coarse.find(Grid::key(p[0] + n / 9 - 1, p[1] + n / 3 % 3 - 1, p[2] + n % 3 - 1));
                    if (found == coarse.end()) continue;
                    for (const int k : found->second)
                    {
                        const float away = AeloHang::length(grid.at[k] - grid.at[i]);
                        if (away < best.away && sets.find(k) != root) best = {away, i, k};
                    }
                }
            }
            if (best.a >= 0) ties.push_back(best);
        }
        std::sort(ties.begin(), ties.end(), [](const Tie& a, const Tie& b) { return a.away != b.away ? a.away < b.away : a.a < b.a; });
        bool any = false;
        for (const auto& tie : ties)
        {
            const int a = sets.find(tie.a), b = sets.find(tie.b);
            if (a == b) continue;
            sets.up[a] = b;
            grid.join(tie.a, tie.b);
            any = true;
        }
        if (!any) return;
    }
}

struct Branch
{
    int lowest = -1, saddle = -1, parent = -1;
    float low = 0.f, high = 0.f, drop = 0.f;
    enum What { Part, Hanging, Swinging } what = Part; // Part: of its parent
    int index = -1;
};
}

inline Rig find(const Mesh& mesh, const std::atomic<bool>* stop = nullptr)
{
    using namespace Split;
    using Split::Size; // macOS has a Size of its own
    Rig rig;
    const auto stopped = [stop] { return stop && stop->load(); };
    if (mesh.points.empty()) return rig;
    Grid grid(mesh, stop);
    if (stopped()) return rig;
    gather(grid, stop);
    if (stopped()) return rig;
    const int count = int(grid.at.size());
    const auto& at = grid.at;

    // Fill it from below. Where two pools meet, the shallower one ends.
    std::vector<int> order(count), branch(count, -1), owner(count, -1);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&at](int a, int b) { return at[a].y != at[b].y ? at[a].y < at[b].y : a < b; });
    Sets sets{std::size_t(count)};
    std::vector<Branch> branches;
    for (const int c : order)
    {
        int elder = -1;
        for (const int k : grid.beside[c])
        {
            if (branch[k] < 0) continue;
            const int b = owner[sets.find(k)];
            if (elder < 0 || branches[b].low < branches[elder].low || (branches[b].low == branches[elder].low && b < elder)) elder = b;
        }
        if (elder < 0)
        {
            elder = int(branches.size());
            branches.push_back({});
            branches.back().lowest = c;
            branches.back().low = at[c].y;
        }
        branch[c] = owner[c] = elder;
        for (const int k : grid.beside[c])
        {
            if (branch[k] < 0) continue;
            const int root = sets.find(k), b = owner[root];
            if (b != elder)
            {
                branches[b].parent = elder;
                branches[b].saddle = c;
                branches[b].drop = at[c].y - branches[b].low;
            }
            sets.up[root] = sets.find(c);
            owner[sets.find(c)] = elder;
        }
        branches[elder].high = at[c].y;
    }
    // Everything that was in a branch when it ended, its own branches included.
    std::vector<std::vector<int>> under(branches.size()), cells(branches.size());
    for (std::size_t b = 0; b < branches.size(); ++b) if (branches[b].parent >= 0) under[branches[b].parent].push_back(int(b));
    for (int c = 0; c < count; ++c) cells[branch[c]].push_back(c);
    const auto everything = [&](int b)
    {
        std::vector<int> all, open{b};
        while (!open.empty())
        {
            const int next = open.back();
            open.pop_back();
            all.insert(all.end(), cells[next].begin(), cells[next].end());
            open.insert(open.end(), under[next].begin(), under[next].end());
        }
        return all;
    };
    const auto longer = [&](int a, int b) { return branches[a].drop != branches[b].drop ? branches[a].drop > branches[b].drop : a < b; };

    // The separate ones first, then what hangs from them.
    std::vector<int> roots, lines, thin, falls, stiff;
    for (int b = 0; b < int(branches.size()); ++b) if (branches[b].parent < 0) roots.push_back(b);
    std::sort(roots.begin(), roots.end(), [&](int a, int b)
    {
        const float ta = branches[a].high - branches[a].low, tb = branches[b].high - branches[b].low;
        return ta != tb ? ta > tb : a < b;
    });
    std::vector<char> wide(branches.size(), 0);
    for (const int b : roots)
    {
        if (!lines.empty() && (branches[b].high - branches[b].low < .012f || int(lines.size()) >= mostLines)) continue;
        wide[b] = 1;
        lines.push_back(b);
    }
    const int first = lines.front();
    for (int b = 0; b < int(branches.size()); ++b) if (branches[b].parent >= 0 && branches[b].drop >= .007f) falls.push_back(b);
    std::sort(falls.begin(), falls.end(), longer);
    for (const int b : falls)
    {
        if (stopped()) return {};
        const auto& each = branches[b];
        // How wide it is where it ends tells whether it hangs from one place.
        const float end = at[each.saddle].y;
        Size neck, all;
        for (const int c : everything(b))
        {
            all.add(at[c]);
            if (at[c].y > end - (std::max)(.004f, each.drop * .12f)) neck.add(at[c]);
        }
        const float room = (std::max)(.012f, .5f * each.drop);
        const bool one = neck.high.x - neck.low.x < room && neck.high.z - neck.low.z < room;
        int top = b;
        while (branches[top].parent >= 0) top = branches[top].parent;
        const bool high = branches[top].high - end < .35f * (branches[top].high - branches[top].low);
        if (high && each.drop >= (one ? .05f : .03f)) { wide[b] = one ? 0 : 1; (one ? thin : lines).push_back(b); }
        else if (one && all.high.x - all.low.x < 3.f * each.drop) stiff.push_back(b);
    }
    // A whole fringe is too much for lines of their own.
    const bool few = thin.size() + lines.size() <= std::size_t(mostLines);
    for (const int b : thin) (few ? lines : stiff).push_back(b);
    if (lines.size() > std::size_t(mostLines)) lines.resize(mostLines);
    std::sort(stiff.begin(), stiff.end(), longer);
    if (stiff.size() > std::size_t(mostCharms - mostLines)) stiff.resize(mostCharms - mostLines);
    for (const int b : stiff) branches[b].what = Branch::Swinging;
    for (const int b : lines) branches[b].what = Branch::Hanging;
    // The part a branch belongs to. A bit of a charm is part of that charm.
    std::vector<int> belongs(branches.size(), first);
    for (int b = 0; b < int(branches.size()); ++b)
    {
        int result = -1;
        for (int i = b; i >= 0; i = branches[i].parent)
        {
            if (branches[i].what == Branch::Swinging) result = i;
            else if (branches[i].what == Branch::Hanging) { if (result < 0) result = i; break; }
        }
        if (result >= 0) belongs[b] = result;
    }

    // ---- The lines
    std::vector<int> of(count);            // the branch each cell belongs to in the end
    std::vector<std::vector<int>> has(branches.size());
    for (int c = 0; c < count; ++c) { of[c] = belongs[branch[c]]; has[of[c]].push_back(c); }
    std::sort(lines.begin(), lines.end(), [&](int a, int b)
    {
        // What carries the others comes first, then the larger one.
        const bool ra = branches[a].parent < 0, rb = branches[b].parent < 0;
        return ra != rb ? ra : has[a].size() != has[b].size() ? has[a].size() > has[b].size() : a < b;
    });
    for (std::size_t i = 0; i < lines.size(); ++i) branches[lines[i]].index = int(i);
    struct Neck { int line; Vec pivot; std::vector<int> cells; };
    std::vector<Neck> necks;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        if (stopped()) return {};
        const int b = lines[i];
        Size size;
        for (const int c : has[b]) size.add(at[c]);
        Line line;
        auto& bounds = line.bounds;
        bounds.top = size.high.y;
        bounds.bottom = size.low.y;
        bounds.back = size.low.z;
        bounds.front = size.high.z;
        bounds.pinned = mesh.pinned;
        // People also wear necklaces on spare points such as an ear. Anything
        // as wide as a collar lies on the body.
        bounds.chest = mesh.chest || (size.high.x - size.low.x > .1f && size.high.y - size.low.y > .08f);
        if (!wide[b])
        {
            // It hangs from one place, and all of it can leave the body.
            bounds.top = at[branches[b].saddle].y;
            bounds.pinned = 0.f;
            bounds.back = bounds.front;
        }
        line.middle = (size.low.x + size.high.x) * .5f;
        line.half = (size.high.x - size.low.x) * .5f;
        line.forward = (size.low.z + size.high.z) * .5f;

        // Where its two sides meet, a pendant goes on by itself. Come down
        // from the top: the last time two sides that both reach up there
        // meet is right above it.
        const float start = bounds.start();
        if (start - bounds.bottom > .035f)
        {
            Sets sides{std::size_t(count)};
            std::vector<char> up(count, 0), in(count, 0);
            std::vector<int> down = has[b];
            std::sort(down.begin(), down.end(), [&at](int a, int c) { return at[a].y != at[c].y ? at[a].y > at[c].y : a < c; });
            int meet = -1;
            for (const int c : down)
            {
                if (at[c].y > start) continue;
                in[c] = 1;
                up[c] = at[c].y > start - cell * 1.6f;
                for (const int k : grid.beside[c])
                {
                    if (!in[k]) continue;
                    const int p = sides.find(k), q = sides.find(c);
                    if (p == q) continue;
                    if (up[p] && up[q] && at[c].y < start - .015f) meet = c;
                    up[q] = char(up[p] || up[q]);
                    sides.up[p] = q;
                }
            }
            const float drop = meet >= 0 ? at[meet].y - bounds.bottom : 0.f;
            if (drop >= .009f)
            {
                // All that hangs together below some height.
                const auto below = [&](float height)
                {
                    std::vector<int> found{branches[b].lowest};
                    std::vector<char> seen(count, 0);
                    seen[found.front()] = 1;
                    for (std::size_t n = 0; n < found.size(); ++n)
                        for (const int k : grid.beside[found[n]])
                            if (!seen[k] && of[k] == b && at[k].y < height) { seen[k] = 1; found.push_back(k); }
                    return found;
                };
                // The lowest links still belong to the chain. The pendant
                // starts where it is the thinnest, right below them.
                constexpr int most = 24;
                const int slices = std::clamp(int((std::max)(.008f, .35f * drop) / cell), 2, most);
                std::array<Size, most> slice;
                Size all;
                for (const int c : below(at[meet].y))
                {
                    all.add(at[c]);
                    const int n = int((at[meet].y - at[c].y) / cell);
                    if (n < slices) slice[n].add(at[c]);
                }
                int best = -1;
                const auto across = [&slice](int n) { return (std::max)(slice[n].high.x - slice[n].low.x, slice[n].high.z - slice[n].low.z); };
                for (int n = 0; n < slices; ++n) if (slice[n].high.x >= slice[n].low.x && (best < 0 || across(n) < across(best) - .0005f)) best = n;
                // A plate that its chain holds by the corners cannot swing.
                const float cut = at[meet].y - cell * float(best);
                if (best >= 0 && cut - bounds.bottom >= .008f && across(best) < (std::max)(.014f, .6f * drop)
                    && all.high.x - all.low.x < 3.f * drop)
                {
                    const auto& thin0 = slice[best];
                    necks.push_back({int(i), {(thin0.low.x + thin0.high.x) * .5f, cut, (thin0.low.z + thin0.high.z) * .5f}, below(cut)});
                    bounds.bottom = cut;
                }
            }
        }
        rig.lines.push_back(line);
    }
    const auto grip = [&](int b, Vec p)
    {
        Grip on;
        on.line = branches[b].index;
        on.hold = rig.lines[on.line].bounds.hold(p.y, p.z);
        return on;
    };
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const auto& each = branches[lines[i]];
        if (each.parent < 0) continue;
        // Only what stands by itself carries another line.
        int on = belongs[each.parent];
        while (branches[on].parent >= 0) on = belongs[branches[on].parent];
        if (branches[on].what == Branch::Hanging && branches[on].index < int(i)) rig.lines[i].on = grip(on, at[each.saddle]);
    }

    // ---- What swings from them
    std::vector<int> charm(count, -1);
    const auto add = [&](const std::vector<int>& with, Vec pivot, Grip on)
    {
        Charm one;
        one.pivot = pivot;
        one.on = on;
        one.chest = rig.lines[on.line].bounds.chest;
        float sum = 0.f, weight = 0.f, low = pivot.y;
        for (const int c : with)
        {
            charm[c] = int(rig.charms.size());
            sum += at[c].y * float(grid.weight[c]);
            weight += float(grid.weight[c]);
            low = (std::min)(low, at[c].y);
        }
        one.reach = (std::max)(.006f, pivot.y - low);
        one.length = std::clamp((pivot.y - sum / (std::max)(1.f, weight)) * 1.25f, .4f * one.reach, one.reach);
        rig.charms.push_back(one);
    };
    for (const auto& neck : necks)
        add(neck.cells, neck.pivot, {neck.line, rig.lines[neck.line].bounds.hold(neck.pivot.y, neck.pivot.z)});
    for (const int b : stiff)
    {
        if (belongs[b] != b) continue;
        const int on = belongs[branches[b].parent];
        if (branches[on].what != Branch::Hanging) continue;
        const Vec end = at[branches[b].saddle];
        add(has[b], end, grip(on, end));
    }

    // ---- Every point, and where the front of each line lies
    rig.hooks.resize(mesh.points.size());
    struct Side { std::array<Vec, steps> sum{}; std::array<float, steps> found{}; };
    std::vector<std::array<Side, 2>> sides(rig.lines.size());
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
    {
        const int c = grid.of[i];
        auto& hook = rig.hooks[i];
        hook.charm = std::int16_t(charm[c]);
        hook.line = std::int16_t(hook.charm >= 0 ? rig.charms[hook.charm].on.line
                                 : branches[of[c]].what == Branch::Hanging ? branches[of[c]].index : 0);
        const auto& line = rig.lines[hook.line];
        const Vec p = mesh.points[i];
        hook.hold = line.bounds.hold(p.y, p.z);
        if (hook.charm >= 0 || hook.hold.front <= .5f) continue;
        auto& side = sides[hook.line][p.x < line.middle ? 1 : 0];
        const int step = int(hook.hold.at + .5f);
        side.sum[step] = side.sum[step] + p;
        side.found[step] += 1.f;
    }
    for (std::size_t l = 0; l < rig.lines.size(); ++l)
    {
        auto& line = rig.lines[l];
        const float start = line.bounds.start();
        std::array<Vec, 2> before{{{line.middle + line.half, start, line.bounds.front}, {line.middle - line.half, start, line.bounds.front}}};
        for (int i = 0; i < steps; ++i)
        {
            for (std::size_t side = 0; side < 2; ++side)
            {
                const std::size_t other = sides[l][side].found[i] > 0.f ? side : 1 - side;
                if (sides[l][other].found[i] > 0.f) before[side] = sides[l][other].sum[i] * (1.f / sides[l][other].found[i]);
            }
            line.lies.left[i] = before[0];
            line.lies.right[i] = before[1];
            line.depth[i] = (before[0].z + before[1].z) * .5f;
        }
    }
    return rig;
}

// A pendant or a charm: stiff, on a ring. Only its pivot moves it.
class Swing
{
public:
    void reset() { *this = {}; }
    void nudge(float sideways) { mSpeed = mSpeed + Vec{sideways, 0.f, std::abs(sideways) * .3f}; }
    // How far its weight is from where it hangs at rest.
    Vec at() const { return AeloHang::length(mAt) < 6.e-5f ? Vec{} : mAt; }

    // pivot: in world space (z up). body: the axes of what it is worn on.
    // floor: how far forward its weight has to stay, from straight down.
    void step(float seconds, Vec pivot, const AeloHang::Body& body, const AeloHang::Settings& settings, const Charm& charm,
              float floor, Vec air = {}, float speed = 1.f)
    {
        if (!(seconds > 0.f) || !AeloHang::whole(pivot) || !AeloHang::whole(body.left) || !AeloHang::whole(body.forward)) return;
        const Vec lean{-body.left.z, 0.f, -body.forward.z}, went = pivot - mPivot;
        mPivot = pivot;
        if (!mStarted || seconds > .25f)
        {
            mStarted = true;
            mAt = mSpeed = mWent = mOwed = {};
            mLean = lean;
            return;
        }
        if (AeloHang::length(went) < 8.f)
        {
            Vec change = (went * (1.f / seconds) - mWent) * (1.f - std::exp(-seconds / .02f));
            mWent = mWent + change;
            const float size = AeloHang::length(change);
            if (size > 2.5f) change = change * (2.5f / size);
            mOwed = mOwed + Vec{AeloHang::dot(change, body.left), 0.f, AeloHang::dot(change, body.forward)};
        }
        mLean = mLean + (lean - mLean) * (1.f - std::exp(-seconds / .9f));
        Vec pull = (lean - mLean) * 9.81f;
        if (charm.chest) pull.z += 9.81f * (std::max)(0.f, lean.z - .26f);
        if (AeloHang::whole(air)) pull = pull + air;

        const float grams = bounded(settings.grams, 36.f, 5.f, 80.f);
        const float stiff = 1.f - bounded(settings.flexibility, 64.f, 0.f, 100.f) * .01f;
        const float damping = bounded(settings.damping, 32.f, 0.f, 100.f) * .01f;
        const float size = std::clamp(charm.length, .005f, .3f);
        const float back = 9.81f / size + stiff * stiff * 420.f;
        const float drag = std::exp(-(2.2f + 9.f * damping) * std::sqrt(36.f / (grams + 6.f)) * tick);
        const float wide = .62f * size;
        mPhase += seconds * bounded(speed, 1.f, .4f, 2.5f) / tick;
        const int count = int(mPhase + 1.e-4f);
        mPhase = (std::max)(0.f, mPhase - float(count));
        if (!count) return;
        const Vec kick = mOwed * (1.f / float(count));
        mOwed = {};
        const float low = charm.chest ? std::clamp(floor, 0.f, .5f * size) : -wide;
        for (int i = 0; i < count; ++i)
        {
            // The further out, the harder it is pulled back.
            const float out0 = (mAt.x*mAt.x + mAt.z*mAt.z) / (size * size);
            const float more = back * (1.f + 6.f * out0 * out0);
            const float rub = charm.chest && mAt.z < low + .0005f ? 4.f : 0.f;
            mSpeed = mSpeed - kick;
            mSpeed.x += (pull.x - more * mAt.x - rub * mSpeed.x) * tick;
            mSpeed.z += (pull.z - more * mAt.z) * tick;
            mSpeed = mSpeed * drag;
            mAt = mAt + mSpeed * tick;
            if (mAt.z < low) { mAt.z = low; mSpeed.z = (std::max)(mSpeed.z, -.25f * mSpeed.z); }
            const float out = std::sqrt(mAt.x*mAt.x + mAt.z*mAt.z);
            if (out > wide)
            {
                const Vec way{mAt.x / out, 0.f, mAt.z / out};
                mAt = way * wide;
                mSpeed = mSpeed - way * (1.2f * (std::max)(0.f, AeloHang::dot(mSpeed, way)));
            }
        }
        if (!AeloHang::whole(mAt) || !AeloHang::whole(mSpeed)) mAt = mSpeed = {};
    }

private:
    static constexpr float tick = 1.f / 240.f;
    Vec mAt, mSpeed, mPivot, mWent, mLean, mOwed;
    float mPhase = 0.f;
    bool mStarted = false;
    static float bounded(float value, float fallback, float low, float high)
    {
        return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
    }
};

// What that does to its points, in body axes: pivot is where the body has it
// now, moved is how far its line has carried it from there.
inline AeloHair::Frame swung(const Charm& charm, Vec at, Vec pivot, Vec moved)
{
    const float size = std::clamp(charm.length, .005f, .3f);
    const float x = at.x / size, z = at.z / size, c = std::sqrt((std::max)(.05f, 1.f - x*x - z*z)), k = 1.f / (1.f + c);
    // The shortest turn from straight down to there.
    const Vec w = AeloHair::cross({0.f, -1.f, 0.f}, {x, -c, z});
    AeloHair::Frame out;
    out.x = {c + w.x*w.x*k, w.z + w.x*w.y*k, w.x*w.z*k - w.y};
    out.y = {w.x*w.y*k - w.z, c + w.y*w.y*k, w.x + w.y*w.z*k};
    out.z = {w.y + w.x*w.z*k, w.y*w.z*k - w.x, c + w.z*w.z*k};
    out.o = pivot + moved - out.turn(pivot);
    return out;
}
}
