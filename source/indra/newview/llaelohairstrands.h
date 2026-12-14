/** Finds the strands in a worn hair mesh. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelohair.h"

#include <atomic>
#include <cctype>
#include <limits>
#include <queue>
#include <unordered_map>

// Most hair is made of separate pieces: one for each lock, dread or braid.
// Each piece runs from its root near the scalp to its tip. A braid may also be
// a stack of short pieces, knot after knot: those are followed from the scalp
// down and move as one strand, so no piece is left hanging from thin air.
// Hair made as one solid piece has no such parts, so its points share the nearest of a few
// strands laid through it and it moves in sections without tearing.
// No viewer or graphics dependencies: this runs on a worker thread.
namespace AeloHair
{
struct Mesh
{
    std::vector<Vec> points, normals;      // body axes
    std::vector<std::uint32_t> triangles;
    Ball head;
    std::string name;
};
constexpr int mostLines = 480;             // strands that keep a path of their own
constexpr int mostNear = 3;                // other guides a line listens to

// A strand as it was fitted. Many may move like one guide, each from its own root.
struct Line
{
    std::array<Vec, nodes> rest{};
    int guide = 0;
    // Between two guides it moves a little like both, so that neighbours that
    // follow different ones do not cross. What is left is the share of its own.
    std::array<int, mostNear> near0{};
    std::array<float, mostNear> share{};
};
inline Vec shift(const Line& line, const Sim& sim, int i)
{
    const auto moved = [&](int guide) { return sim.points()[guide*nodes + i] - sim.rest()[guide*nodes + i]; };
    const Vec own = moved(line.guide);
    Vec sum = own;
    for (int k = 0; k < mostNear; ++k) if (line.share[k] > 0.f) sum = sum + (moved(line.near0[k]) - own) * line.share[k];
    return sum;
}
inline Frame turned(const Line& line, const std::vector<Frame>& bones, int i)
{
    const Frame& own = bones[line.guide*nodes + i];
    Frame sum = own;
    for (int k = 0; k < mostNear; ++k)
    {
        if (line.share[k] <= 0.f) continue;
        const Frame& other = bones[line.near0[k]*nodes + i];
        sum.x = sum.x + (other.x - own.x) * line.share[k];
        sum.y = sum.y + (other.y - own.y) * line.share[k];
        sum.z = sum.z + (other.z - own.z) * line.share[k];
    }
    return sum;
}
// Where one point of the mesh holds on.
struct Hook
{
    int line = -1;                         // -1 stays still
    float along = 0.f;                     // 0 to nodes - 1
    int shared = -1;                       // into Rig::shared
};
struct Shared
{
    std::array<std::uint16_t, mostPulls> line{};
    std::array<float, mostPulls> weight{};
};
struct Rig
{
    std::vector<Guide> guides;
    std::vector<Line> lines;
    std::vector<int> leads;                // the line each guide was made from
    std::vector<Hook> hooks;               // one for each point
    std::vector<Shared> shared;
    Kind kind = Kind::Flowy;
    int pieces = 0;                        // separate strands found
    bool solid = false;                    // mostly one piece
};

namespace Split
{
struct Piece
{
    std::vector<int> points;               // welded
    float size = 0.f, thick = 0.f, round = 0.f, coil = 1.f;
    std::array<Vec, nodes> line0{};
    Vec head, tail;                        // its two ends, of a tiny one too
    Vec low, high;
    bool tiny = false;                     // a bead, a cuff or one knot
    bool flat = false;                     // lies on the scalp
    float up = 0.f;                        // smaller is nearer to the scalp
    int parent = -1, next = -1;            // hangs from; goes on as
    float attach = 0.f, gap = 0.f, reach = 0.f; // along the parent, to it, and down to the last tip
    bool rides = false;
    int line = -1;
    float from = 0.f;                      // where it starts on that line
};
// A strand as it is put together, with any number of steps.
struct Path
{
    std::vector<Vec> points;
    std::vector<float> along;
    int parent = -1;                       // forks off another one
    float fork = 0.f;
    int pieces = 0, only = -1;
    bool flat = true;                      // all of it lies on the scalp
    float size() const { return along.empty() ? 0.f : along.back(); }
    void add(Vec p)
    {
        const float step = points.empty() ? 0.f : length(p - points.back());
        if (!points.empty() && step < 1.e-4f) return;
        points.push_back(p);
        along.push_back(size() + step);
    }
    Vec at(float where) const
    {
        const auto found = std::lower_bound(along.begin(), along.end(), where);
        if (found == along.end()) return points.back();
        const std::size_t i = std::size_t(found - along.begin());
        return i ? mix(points[i-1], points[i], (where - along[i-1]) / (std::max)(along[i] - along[i-1], 1.e-6f)) : points[0];
    }
    void trim(float where)
    {
        if (where >= size()) return;
        const Vec end = at(where);
        while (!along.empty() && along.back() > where) { along.pop_back(); points.pop_back(); }
        add(end);
    }
};
// Finds what is near a place.
class Nearby
{
public:
    explicit Nearby(float cell) : mCell(cell) {}
    void add(Vec p, int value) { mCells[key(cell(p.x), cell(p.y), cell(p.z))].push_back(value); }
    template<class Fn> void each(Vec p, float reach, Fn&& visit) const
    {
        const int a[3] = {cell(p.x - reach), cell(p.y - reach), cell(p.z - reach)}, b[3] = {cell(p.x + reach), cell(p.y + reach), cell(p.z + reach)};
        for (int x = a[0]; x <= b[0]; ++x)
            for (int y = a[1]; y <= b[1]; ++y)
                for (int z = a[2]; z <= b[2]; ++z)
                {
                    const auto found = mCells.find(key(x, y, z));
                    if (found != mCells.end()) for (const int value : found->second) visit(value);
                }
    }

private:
    float mCell;
    std::unordered_map<std::uint64_t, std::vector<int>> mCells;
    int cell(float v) const { return int(std::floor(v / mCell)); }
    static std::uint64_t key(int x, int y, int z)
    {
        return (std::uint64_t(x) & 0x1fffff) | (std::uint64_t(y) & 0x1fffff) << 21 | (std::uint64_t(z) & 0x1fffff) << 42;
    }
};

inline int kindFromName(std::string name)
{
    for (char& c : name) c = char(std::tolower(static_cast<unsigned char>(c)));
    struct Word { const char* word; Kind kind; };
    static const Word words[] = {
        {"dread", Kind::Dreads}, {"locs", Kind::Dreads}, {"loc'd", Kind::Dreads}, {"faux loc", Kind::Dreads},
        {"braid", Kind::Braids}, {"cornrow", Kind::Braids}, {"box br", Kind::Braids}, {"twists", Kind::Braids}, {"plait", Kind::Braids},
        {"afro", Kind::Coarse}, {"kinky", Kind::Coarse}, {"coily", Kind::Coarse}, {"4c", Kind::Coarse}, {"puff", Kind::Coarse},
        {"curl", Kind::Curls}, {"ringlet", Kind::Curls}, {"spiral", Kind::Curls},
        {"straight", Kind::Flowy}, {"wavy", Kind::Flowy}, {"waves", Kind::Flowy}, {"silk", Kind::Flowy}
    };
    for (const auto& each : words)
    {
        const auto at = name.find(each.word);
        if (at == std::string::npos) continue;
        // "4c" inside another word is not a hair type.
        if (std::string(each.word) == "4c" && at && std::isalnum(static_cast<unsigned char>(name[at-1]))) continue;
        return int(each.kind);
    }
    return -1;
}

// Gives every point the distance to one other, along the mesh.
inline int spread(const std::vector<Vec>& at, const std::vector<int>& first, const std::vector<int>& next, int from,
                  std::vector<float>& far0, std::vector<int>& touched)
{
    using Step = std::pair<float, int>;
    std::priority_queue<Step, std::vector<Step>, std::greater<Step>> todo;
    for (const int i : touched) far0[i] = (std::numeric_limits<float>::max)();
    touched.clear();
    far0[from] = 0.f;
    touched.push_back(from);
    todo.push({0.f, from});
    int last = from;
    while (!todo.empty())
    {
        const auto [size, i] = todo.top();
        todo.pop();
        if (size > far0[i]) continue;
        last = i;
        for (int e = first[i]; e < first[i + 1]; ++e)
        {
            const int j = next[e];
            const float to = size + length(at[j] - at[i]);
            if (to >= far0[j]) continue;
            if (far0[j] == (std::numeric_limits<float>::max)()) touched.push_back(j);
            far0[j] = to;
            todo.push({to, j});
        }
    }
    return last;
}

// Fills the steps no point fell into, then evens the line out a little.
inline bool fill(std::array<Vec, nodes>& line, std::array<float, nodes>& weight)
{
    int known = 0;
    for (int i = 0; i < nodes; ++i) if (weight[i] > 0.f) { line[i] = line[i] * (1.f / weight[i]); ++known; }
    if (known < 2) return false;
    for (int i = 0; i < nodes; ++i)
    {
        if (weight[i] > 0.f) continue;
        int a = i, b = i;
        while (a >= 0 && weight[a] <= 0.f) --a;
        while (b < nodes && weight[b] <= 0.f) ++b;
        if (a < 0)
        {
            int c = b + 1;
            while (c < nodes && weight[c] <= 0.f) ++c;
            line[i] = c < nodes ? line[b] + (line[b] - line[c]) * (float(b - i) / float(c - b)) : line[b];
        }
        else if (b >= nodes) line[i] = line[a] + (a > 0 ? (line[a] - line[a-1]) * float(i - a) : Vec{});
        else line[i] = mix(line[a], line[b], float(i - a) / float(b - a));
    }
    const auto before = line;
    for (int i = 1; i + 1 < nodes; ++i) line[i] = mix(before[i], (before[i-1] + before[i+1]) * .5f, .35f);
    return true;
}
inline float run(const std::array<Vec, nodes>& line)
{
    float size = 0.f;
    for (int i = 1; i < nodes; ++i) size += length(line[i] - line[i-1]);
    return size;
}
inline Vec on(const std::array<Vec, nodes>& line, float along)
{
    const int i = std::clamp(int(along), 0, nodes - 2);
    return mix(line[i], line[i+1], along - float(i));
}
// The nearest place on a line.
inline float nearest(const std::array<Vec, nodes>& line, Vec p, float& along)
{
    float best = (std::numeric_limits<float>::max)();
    for (int i = 0; i + 1 < nodes; ++i)
    {
        const Vec d = line[i+1] - line[i];
        const float t = std::clamp(dot(p - line[i], d) / (std::max)(dot(d, d), 1.e-12f), 0.f, 1.f);
        const Vec off = p - mix(line[i], line[i+1], t);
        if (dot(off, off) < best) { best = dot(off, off); along = float(i) + t; }
    }
    return std::sqrt(best);
}
}

inline Rig findStrands(const Mesh& mesh, const std::atomic<bool>* stop = nullptr)
{
    using namespace Split;
    Rig rig;
    const int count = int(mesh.points.size());
    rig.hooks.assign(count, {});
    const auto stopped = [stop] { return stop && stop->load(); };
    if (!count) return rig;

    // Points that share a place are one point: meshes are cut along their seams.
    std::vector<int> weld(count);
    std::vector<Vec> at, normal;
    {
        std::unordered_map<std::uint64_t, int> seen;
        seen.reserve(count * 2);
        const auto cell = [](float v) { return std::uint64_t(std::int64_t(std::llround(v * 20000.f)) & 0x1fffff); };
        for (int i = 0; i < count; ++i)
        {
            const Vec p = mesh.points[i];
            const auto found = seen.try_emplace(cell(p.x) | cell(p.y) << 21 | cell(p.z) << 42, int(at.size()));
            if (found.second) { at.push_back(p); normal.push_back({}); }
            weld[i] = found.first->second;
            if (i < int(mesh.normals.size())) normal[weld[i]] = normal[weld[i]] + mesh.normals[i];
        }
    }
    const int welded = int(at.size());
    std::vector<int> parent(welded);
    for (int i = 0; i < welded; ++i) parent[i] = i;
    const auto root = [&parent](int i) { while (parent[i] != i) i = parent[i] = parent[parent[i]]; return i; };
    std::vector<int> first(welded + 1, 0), next;
    const auto eachEdge = [&](auto&& visit)
    {
        for (std::size_t t = 0; t + 2 < mesh.triangles.size(); t += 3)
        {
            const auto a = mesh.triangles[t], b = mesh.triangles[t+1], c = mesh.triangles[t+2];
            if (a >= std::uint32_t(count) || b >= std::uint32_t(count) || c >= std::uint32_t(count)) continue;
            const int w[3] = {weld[a], weld[b], weld[c]};
            for (int k = 0; k < 3; ++k) if (w[k] != w[(k+1) % 3]) visit(w[k], w[(k+1) % 3]);
        }
    };
    eachEdge([&](int a, int b) { ++first[a+1]; ++first[b+1]; parent[root(a)] = root(b); });
    for (int i = 0; i < welded; ++i) first[i+1] += first[i];
    next.resize(first[welded]);
    {
        std::vector<int> fillAt(first.begin(), first.end() - 1);
        eachEdge([&](int a, int b) { next[fillAt[a]++] = b; next[fillAt[b]++] = a; });
    }
    if (stopped()) return rig;

    std::vector<Piece> pieces;
    std::vector<int> owner(welded, -1);
    for (int i = 0; i < welded; ++i)
    {
        const int r = root(i);
        if (owner[r] < 0) { owner[r] = int(pieces.size()); pieces.emplace_back(); }
        if (r != i) owner[i] = owner[r];
        pieces[owner[i]].points.push_back(i);
    }

    std::vector<float> fromA(welded, (std::numeric_limits<float>::max)()), fromB = fromA, along(welded, 0.f), out(welded);
    std::vector<int> touchedA, touchedB;
    Vec way;
    for (int i = 0; i < welded; ++i) out[i] = mesh.head.distance(at[i], way);
    std::vector<int> ropes, beads, shells;       // long ones, short ones, solid ones
    for (int k = 0; k < int(pieces.size()); ++k)
    {
        if (stopped()) return rig;
        auto& piece = pieces[k];
        piece.low = piece.high = at[piece.points.front()];
        float clear = 0.f;
        for (const int i : piece.points)
        {
            piece.low = {(std::min)(piece.low.x, at[i].x), (std::min)(piece.low.y, at[i].y), (std::min)(piece.low.z, at[i].z)};
            piece.high = {(std::max)(piece.high.x, at[i].x), (std::max)(piece.high.y, at[i].y), (std::max)(piece.high.z, at[i].z)};
            clear = (std::max)(clear, out[i]);
        }
        // A cap or a hairline drawn on the scalp stays still, unless it is a
        // short piece that a strand goes on from.
        piece.flat = clear < .012f;
        if (piece.flat && length(piece.high - piece.low) > .08f) continue;
        piece.tiny = length(piece.high - piece.low) < .03f || piece.points.size() < 4;
        const auto asBead = [&piece] { piece.tiny = true; piece.line0.fill((piece.low + piece.high) * .5f); };
        piece.head = piece.tail = (piece.low + piece.high) * .5f;

        // The two ends are the points farthest apart along the mesh.
        const int some = spread(at, first, next, piece.points.front(), fromA, touchedA);
        const int a = some, b = spread(at, first, next, a, fromA, touchedA);
        spread(at, first, next, b, fromB, touchedB);
        piece.size = fromA[b];
        const auto high = [&](int i) { return std::abs(out[i]) - .15f * at[i].y; };
        const bool flip = high(b) < high(a);
        std::array<float, nodes> weight{};
        for (const int i : piece.points)
        {
            const float start = flip ? fromB[i] : fromA[i], end = flip ? fromA[i] : fromB[i];
            along[i] = start / (std::max)(start + end, 1.e-6f) * float(nodes - 1);
            const int n = std::clamp(int(along[i] + .5f), 0, nodes - 1);
            piece.line0[n] = piece.line0[n] + at[i];
            weight[n] += 1.f;
        }
        if (!fill(piece.line0, weight)) asBead();
        else { piece.head = piece.line0[0]; piece.tail = piece.line0[nodes-1]; }
        float wide = 0.f, turned = 0.f;
        for (const int i : piece.points)
        {
            const int n = std::clamp(int(along[i]), 0, nodes - 2);
            const Vec line = unit(piece.line0[n+1] - piece.line0[n]);
            Vec off = at[i] - on(piece.line0, along[i]);
            off = off - line * dot(off, line);
            wide += dot(off, off);
            turned += std::abs(dot(unit(off), unit(normal[i])));
        }
        const float n = float(piece.points.size());
        piece.thick = std::sqrt(wide / n);
        piece.round = turned / n;
        piece.coil = piece.size / (std::max)(run(piece.line0), 1.e-4f);
        if (piece.flat && piece.thick > .012f) continue;
        if (piece.tiny) { asBead(); beads.push_back(k); }
        else if (piece.thick < .032f && run(piece.line0) > piece.thick * 2.f) ropes.push_back(k);
        else if (!piece.flat) shells.push_back(k);
    }
    std::size_t inRopes = 0, inShells = 0;
    for (const int k : ropes) inRopes += pieces[k].points.size();
    for (const int k : shells) inShells += pieces[k].points.size();
    rig.solid = inShells > inRopes;

    // Follow every strand down from the scalp. A piece that starts in the air
    // hangs from the one it touches there, if that one starts higher up.
    std::vector<int> order(ropes);
    order.insert(order.end(), beads.begin(), beads.end());
    const auto upOf = [&](Vec p) { return std::abs(mesh.head.distance(p, way)) - .15f * p.y; };
    for (const int k : order) pieces[k].up = upOf(pieces[k].line0[0]);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return pieces[a].up != pieces[b].up ? pieces[a].up < pieces[b].up : a < b; });
    {
        struct Mark { int piece; float along; Vec at, way; };
        std::vector<Mark> marks;
        Nearby grid(.02f), body(.02f);
        for (const int k : order)
        {
            float far0 = 0.f;
            const auto mark = [&](Vec p, float along0, Vec to) { grid.add(p, int(marks.size())); marks.push_back({k, along0, p, to}); };
            const auto& line = pieces[k].line0;
            mark(line[0], 0.f, unit(line[1] - line[0]));
            if (!pieces[k].tiny)
                for (int i = 1; i < nodes; ++i)
                {
                    const float size = length(line[i] - line[i-1]);
                    const int parts = (std::max)(1, int(std::ceil(size / .01f)));
                    for (int j = 1; j <= parts; ++j) mark(mix(line[i-1], line[i], float(j) / float(parts)), far0 + size * float(j) / float(parts), unit(line[i] - line[i-1]));
                    far0 += size;
                }
            pieces[k].size = far0;
        }
        for (const int k : shells) for (std::size_t i = 0; i < pieces[k].points.size(); i += 3) body.add(at[pieces[k].points[i]], pieces[k].points[i]);
        // Most strands start on the scalp and need no more looking.
        const auto inAir = [&](const Piece& piece) { return mesh.head.distance(piece.line0[0], way) >= (piece.tiny ? .012f : .03f); };
        Nearby skin(.008f);
        const auto brief = [](const Piece& piece) { return piece.size < .08f; };
        const bool stacked = std::any_of(order.begin(), order.end(), [&](int k) { return brief(pieces[k]); });
        if (stacked || std::any_of(order.begin(), order.end(), [&](int k) { return inAir(pieces[k]); }))
            for (const int k : order) for (const int i : pieces[k].points) skin.add(at[i], i);
        std::unordered_map<int, float> touch;
        std::vector<int> loose;
        for (const int k : order)
        {
            if (stopped()) return rig;
            auto& piece = pieces[k];
            const Vec start = piece.line0[0], to = piece.tiny ? unit(piece.tail - piece.head) : unit(piece.line0[1] - piece.line0[0]);
            const bool air = inAir(piece);
            if (!air && !stacked) continue;
            // What it really touches beats what only passes by.
            touch.clear();
            const std::size_t some = (std::max)(std::size_t(1), piece.points.size() / 40);
            for (std::size_t i = 0; i < piece.points.size(); i += some)
            {
                const int p = piece.points[i];
                if (!piece.tiny && along[p] > 3.f) continue;
                skin.each(at[p], .008f, [&](int q)
                {
                    if (owner[q] == k) return;
                    const float gap = length(at[q] - at[p]);
                    const auto found = touch.try_emplace(owner[q], gap);
                    if (!found.second) found.first->second = (std::min)(found.first->second, gap);
                });
            }
            const float reach = piece.tiny ? .04f : std::clamp(.012f + piece.thick * 2.f, .016f, .035f);
            float best = 1.f;
            grid.each(start, reach, [&](int m)
            {
                const auto& other = marks[m];
                if (other.piece == k || pieces[other.piece].up >= piece.up - 1.e-4f) return;
                const float gap = length(other.at - start);
                if (gap > reach) return;
                const auto touches = touch.find(other.piece);
                const auto& above = pieces[other.piece];
                // On the scalp it only goes on from a short piece that ends there.
                if (!air && (touches == touch.end() || !brief(above) || other.along < .6f * above.size)) return;
                // Braids lie side by side: what this goes on from runs right
                // through its end, not beside it.
                const Vec a = above.tiny ? above.head : other.at - other.way * .011f, b = above.tiny ? above.tail : other.at + other.way * .006f, d = b - a;
                const float t = std::clamp(dot(piece.head - a, d) / (std::max)(dot(d, d), 1.e-10f), 0.f, 1.f);
                const float score = length(piece.head - mix(a, b, t)) + .002f * (1.25f - dot(to, above.tiny ? unit(d) : other.way))
                                  + .4f * (touches == touch.end() ? .02f : touches->second)
                                  + (above.tiny ? 0.f : .003f * (1.f - other.along / (std::max)(above.size, 1.e-4f)));
                if (score < best) { best = score; piece.parent = other.piece; piece.attach = other.along; piece.gap = gap; }
            });
            if (!air || piece.parent >= 0 || shells.empty()) continue;
            bool touches = false;
            body.each(start, .02f, [&](int i) { touches = touches || length(at[i] - start) < .02f; });
            if (touches) loose.push_back(k);
        }
        // What starts on a solid piece moves with it.
        for (std::size_t n = 0; n < loose.size(); ++n)
        {
            const int k = loose[n];
            shells.push_back(k);
            order.erase(std::find(order.begin(), order.end(), k));
            for (const int other : order) if (pieces[other].parent == k) loose.push_back(other);
        }
    }
    for (auto it = order.rbegin(); it != order.rend(); ++it)
    {
        auto& piece = pieces[*it];
        piece.reach = (std::max)(piece.reach, piece.size);
        if (piece.parent < 0) continue;
        auto& above = pieces[piece.parent];
        const float down = piece.attach + piece.gap + piece.reach;
        if (down > above.reach + 1.e-4f && down > above.size + .004f) { above.reach = down; above.next = *it; }
    }
    std::vector<Path> paths;
    for (const int k : order)
    {
        auto& piece = pieces[k];
        const int up = piece.parent;
        const bool goesOn = up >= 0 && pieces[up].next == k;
        if (up >= 0 && (goesOn || piece.reach < .05f))
        {
            piece.line = pieces[up].line;
            piece.from = pieces[up].from + piece.attach;
            piece.rides = !goesOn || pieces[up].rides;
            if (piece.rides) continue; // A cuff or a loose end.
            paths[piece.line].trim(piece.from);
        }
        else
        {
            Path path;
            if (up >= 0)
            {
                const auto& other = paths[pieces[up].line];
                path.parent = pieces[up].line;
                path.fork = (std::min)(pieces[up].from + piece.attach, other.size());
                for (std::size_t i = 0; i < other.points.size() && other.along[i] < path.fork; ++i) path.add(other.points[i]);
                path.add(other.at(path.fork));
            }
            piece.line = int(paths.size());
            paths.push_back(std::move(path));
        }
        auto& path = paths[piece.line];
        path.add(piece.line0[0]);
        piece.from = path.size();
        if (!piece.tiny) for (int i = 1; i < nodes; ++i) path.add(piece.line0[i]);
        path.only = k;
        path.flat = path.flat && piece.flat;
        ++path.pieces;
    }

    // Every path becomes a line. Near neighbours of the same shape share one guide.
    std::vector<int> lineOf(paths.size(), -1), pathOf;
    std::vector<float> heavy(paths.size(), 0.f);
    for (const int k : order) heavy[pieces[k].line] += float(pieces[k].points.size());
    std::vector<std::array<Vec, nodes>> shape(paths.size());
    for (std::size_t p = 0; p < paths.size(); ++p)
    {
        const auto& path = paths[p];
        if (path.size() < .03f || path.flat) continue;
        if (path.pieces == 1 && path.parent < 0 && !pieces[path.only].tiny) shape[p] = pieces[path.only].line0;
        else
        {
            for (int i = 0; i < nodes; ++i) shape[p][i] = path.at(path.size() * float(i) / float(nodes - 1));
            const auto before = shape[p];
            for (int i = 1; i + 1 < nodes; ++i) shape[p][i] = mix(before[i], (before[i-1] + before[i+1]) * .5f, .35f);
        }
        pathOf.push_back(int(p));
    }
    const int strands = int(pathOf.size());
    rig.pieces = strands;
    const auto apart = [](const std::array<Vec, nodes>& a, const std::array<Vec, nodes>& b)
    {
        const Vec r = a[0] - b[0], m = a[nodes/2] - b[nodes/2], t = a[nodes-1] - b[nodes-1];
        return dot(r, r) + dot(m, m) + dot(t, t);
    };
    if (strands > mostLines)
    {
        // The small ones go along with a larger one next to them.
        std::vector<int> small0(pathOf);
        std::stable_sort(small0.begin(), small0.end(), [&](int a, int b) { return heavy[a] * paths[a].size() > heavy[b] * paths[b].size(); });
        pathOf.assign(small0.begin(), small0.begin() + mostLines);
        std::sort(pathOf.begin(), pathOf.end()); // What they fork from comes first.
        for (std::size_t i = mostLines; i < small0.size(); ++i)
        {
            if (stopped()) return rig;
            float best = (std::numeric_limits<float>::max)();
            for (int l = 0; l < mostLines; ++l)
            {
                const float d = apart(shape[small0[i]], shape[pathOf[l]]);
                if (d < best) { best = d; lineOf[small0[i]] = l; }
            }
        }
    }
    for (std::size_t l = 0; l < pathOf.size(); ++l)
    {
        lineOf[pathOf[l]] = int(l);
        rig.lines.push_back({shape[pathOf[l]], int(l), {}, {}});
    }
    const int room = shells.empty() ? mostGuides : mostGuides - 36, lines = int(rig.lines.size());
    std::vector<int> leader;                   // the line each guide was made from
    if (lines <= room) for (int l = 0; l < lines; ++l) leader.push_back(l);
    else
    {
        std::vector<std::array<Vec, nodes>> centre{rig.lines.front().rest};
        std::vector<float> far0(lines, (std::numeric_limits<float>::max)());
        while (int(centre.size()) < room)
        {
            int pick = 0;
            for (int l = 0; l < lines; ++l)
            {
                far0[l] = (std::min)(far0[l], apart(rig.lines[l].rest, centre.back()));
                if (far0[l] > far0[pick]) pick = l;
            }
            centre.push_back(rig.lines[pick].rest);
        }
        std::vector<float> miss(lines);
        for (int turn = 0; turn < 5; ++turn)
        {
            if (stopped()) return rig;
            std::vector<std::array<Vec, nodes>> sum(centre.size());
            std::vector<float> weight(centre.size(), 0.f);
            for (int l = 0; l < lines; ++l)
            {
                auto& line = rig.lines[l];
                miss[l] = (std::numeric_limits<float>::max)();
                for (int c = 0; c < int(centre.size()); ++c)
                {
                    const float d = apart(line.rest, centre[c]);
                    if (d < miss[l]) { miss[l] = d; line.guide = c; }
                }
                if (turn == 4) continue;
                const float w = heavy[pathOf[l]];
                for (int i = 0; i < nodes; ++i) sum[line.guide][i] = sum[line.guide][i] + line.rest[i] * w;
                weight[line.guide] += w;
            }
            if (turn == 4) break;
            for (std::size_t c = 0; c < centre.size(); ++c)
                if (weight[c] > 0.f) for (int i = 0; i < nodes; ++i) centre[c][i] = sum[c][i] * (1.f / weight[c]);
        }
        // The one nearest to the middle of its neighbours leads them.
        std::vector<int> first0(centre.size(), -1), renamed(centre.size(), -1);
        for (int l = 0; l < lines; ++l)
        {
            int& best = first0[rig.lines[l].guide];
            if (best < 0 || miss[l] < miss[best]) best = l;
        }
        for (const int l : first0) if (l >= 0) leader.push_back(l);
        std::sort(leader.begin(), leader.end());
        for (std::size_t g = 0; g < leader.size(); ++g) renamed[rig.lines[leader[g]].guide] = int(g);
        for (auto& line : rig.lines) line.guide = renamed[line.guide];
        // Forks and what they come from move exactly alike, or they would part.
        std::vector<bool> joined(paths.size(), false);
        for (std::size_t p = 0; p < paths.size(); ++p)
            if (paths[p].parent >= 0) joined[p] = joined[paths[p].parent] = true;
        for (int l = 0; l < lines; ++l)
        {
            auto& line = rig.lines[l];
            if (joined[pathOf[l]]) continue;
            std::array<std::pair<float, int>, mostNear + 1> near0;
            near0.fill({(std::numeric_limits<float>::max)(), -1});
            for (int g = 0; g < int(leader.size()); ++g)
            {
                if (g == line.guide || joined[pathOf[leader[g]]]) continue;
                std::pair<float, int> entry{apart(line.rest, rig.lines[leader[g]].rest), g};
                for (auto& each : near0) if (entry.first < each.first) std::swap(entry, each);
            }
            if (near0.back().second < 0) continue;
            // The last one fades to nothing, as above.
            const float edge = std::sqrt(near0.back().first) + 1.e-5f;
            const auto pull = [edge](float d) { const float left = (std::max)(0.f, 1.f - d / edge); return left * left / (d + .004f); };
            float sum = pull(std::sqrt(apart(line.rest, rig.lines[leader[line.guide]].rest)));
            for (int k = 0; k < mostNear; ++k)
            {
                line.near0[k] = near0[k].second;
                line.share[k] = pull(std::sqrt(near0[k].first));
                sum += line.share[k];
            }
            for (float& share : line.share) share = sum > 1.e-6f ? share / sum : 0.f;
        }
    }
    for (const int l : leader)
    {
        Guide guide{rig.lines[l].rest};
        const auto& path = paths[pathOf[l]];
        const int from = path.parent >= 0 ? lineOf[path.parent] : -1;
        if (from >= 0 && rig.lines[from].guide < int(rig.guides.size()))
        {
            guide.parent = rig.lines[from].guide;
            guide.fork = path.fork;
        }
        rig.leads.push_back(l);
        rig.guides.push_back(guide);
    }
    std::vector<Hook> hook(welded);
    for (const int k : order)
    {
        const auto& piece = pieces[k];
        const auto& path = paths[piece.line];
        const int line = lineOf[piece.line];
        if (line < 0) continue; // Too short to move.
        const bool whole0 = path.pieces == 1 && path.parent < 0 && !piece.tiny && !piece.rides;
        std::array<float, nodes> down{};
        for (int i = 1; i < nodes; ++i) down[i] = down[i-1] + length(piece.line0[i] - piece.line0[i-1]);
        // One knot of many bends with the strand. A cuff round it stays stiff.
        const bool knot = piece.tiny && !piece.rides;
        const Vec to = knot ? unit(path.at(piece.from + .012f) - path.at(piece.from - .012f)) : Vec{};
        for (const int i : piece.points)
        {
            float where = along[i];
            if (!whole0)
            {
                const int n = std::clamp(int(where), 0, nodes - 2);
                const float far0 = knot ? dot(at[i] - piece.line0[0], to) : piece.tiny ? 0.f : down[n] + (down[n+1] - down[n]) * (where - float(n));
                where = std::clamp((piece.from + far0) / path.size(), 0.f, 1.f) * float(nodes - 1);
            }
            hook[i] = {line, where, -1};
        }
    }

    // A solid piece: strands from the scalp out to its farthest parts.
    if (!shells.empty())
    {
        // Hair leaves the head at the hairline or above it, then hangs.
        const auto rootOf = [&head = mesh.head](Vec p)
        {
            const Vec d = p - head.centre;
            Vec l{dot(d, head.x), 0.f, dot(d, head.z)};
            const float side = length(l), up = (std::max)(dot(d, head.y), side * .3f);
            const Vec u = unit(Vec{l.x, up, l.z}, {0.f, 1.f, 0.f});
            const float size = 1.f / length(Vec{u.x / head.radius.x, u.y / head.radius.y, u.z / head.radius.z});
            return head.centre + (head.x * u.x + head.y * u.y + head.z * u.z) * size;
        };
        float deep = .02f;
        std::vector<int> points;
        for (const int k : shells)
            for (const int i : pieces[k].points)
            {
                points.push_back(i);
                along[i] = length(at[i] - rootOf(at[i]));
                deep = (std::max)(deep, along[i]);
            }
        const auto outward = [&](int i) { return along[i] / deep * float(nodes - 1); };
        const int start = int(rig.guides.size()), lineStart = int(rig.lines.size());
        std::vector<float> far0(points.size(), (std::numeric_limits<float>::max)());
        std::size_t pick = 0;
        for (std::size_t p = 0; p < points.size(); ++p) if (along[points[p]] > along[points[pick]]) pick = p;
        while (int(rig.guides.size()) - start < 36)
        {
            if (stopped()) return rig;
            const Vec tip = at[points[pick]], base = rootOf(tip);
            const float end = outward(points[pick]);
            Guide guide;
            for (int i = 0; i < nodes; ++i) guide.rest[i] = mix(base, tip, float(i) / (std::max)(end, 1.f));
            // Neighbours ripple together, so a solid piece never tears.
            guide.odd = .5f + .25f * std::sin(base.x * 14.f) + .25f * std::sin(base.z * 11.f + base.y * 7.f);
            rig.leads.push_back(int(rig.lines.size()));
            rig.lines.push_back({guide.rest, int(rig.guides.size()), {}, {}});
            rig.guides.push_back(guide);
            pick = points.size();
            float most = .03f * .03f;
            for (std::size_t p = 0; p < points.size(); ++p)
            {
                const Vec d = at[points[p]] - tip;
                far0[p] = (std::min)(far0[p], dot(d, d));
                if (outward(points[p]) > float(nodes - 1) * .4f && far0[p] > most) { most = far0[p]; pick = p; }
            }
            if (pick == points.size()) break;
        }
        const int end = int(rig.guides.size());
        for (int g = start; g < end; ++g)
        {
            std::array<std::pair<float, int>, 4> near0;
            near0.fill({(std::numeric_limits<float>::max)(), -1});
            for (int other = start; other < end; ++other)
            {
                if (other == g) continue;
                const Vec a = rig.guides[g].rest[nodes-1] - rig.guides[other].rest[nodes-1], b = rig.guides[g].rest[2] - rig.guides[other].rest[2];
                std::pair<float, int> entry{dot(a, a) + dot(b, b), other};
                for (auto& each : near0) if (entry.first < each.first) std::swap(entry, each);
            }
            for (int k = 0; k < 4; ++k) rig.guides[g].beside[k] = near0[k].second;
        }
        for (const int i : points)
        {
            const float how = outward(i);
            std::array<std::pair<float, int>, mostPulls + 1> near0;
            near0.fill({(std::numeric_limits<float>::max)(), start});
            for (int g = start; g < int(rig.guides.size()); ++g)
            {
                const Vec d = at[i] - on(rig.guides[g].rest, how);
                std::pair<float, int> entry{dot(d, d), g};
                for (auto& each : near0) if (entry.first < each.first) std::swap(entry, each);
            }
            // The last one fades to nothing, so a point can change hands without a jump.
            const bool few = near0.back().first == (std::numeric_limits<float>::max)();
            const float edge = few ? 1.e6f : std::sqrt(near0.back().first) + 1.e-5f;
            Shared shared;
            float sum = 0.f;
            for (int k = 0; k < mostPulls; ++k)
            {
                if (near0[k].first == (std::numeric_limits<float>::max)()) continue;
                const float d = std::sqrt(near0[k].first), w = few ? 1.f / (d + .01f) : (1.f - d / edge) * (1.f - d / edge) + 1.e-6f;
                shared.line[k] = std::uint16_t(lineStart + near0[k].second - start);
                shared.weight[k] = w;
                sum += w;
            }
            for (float& w : shared.weight) w /= sum;
            hook[i] = {int(shared.line[0]), how, int(rig.shared.size())};
            rig.shared.push_back(shared);
        }
    }
    for (int i = 0; i < count; ++i) rig.hooks[i] = hook[weld[i]];
    for (auto& guide : rig.guides)
    {
        int lies = 0;
        while (lies < nodes && mesh.head.distance(guide.rest[lies], way) < .014f) ++lies;
        guide.held = .6f * float((std::max)(0, lies - 1)) / float(nodes - 1);
    }

    // What kind of hair it looks like. Its name knows best.
    const int named = kindFromName(mesh.name);
    if (named >= 0) { rig.kind = Kind(named); return rig; }
    if (rig.solid || !strands)
    {
        // An afro or a puff holds its shape; what hangs past the neck flows.
        float low = 0.f;
        for (const int k : shells)
            for (const int i : pieces[k].points) low = (std::max)(low, -dot(at[i] - mesh.head.centre, mesh.head.y));
        rig.kind = low < mesh.head.radius.y + .13f ? Kind::Coarse : Kind::Flowy;
        return rig;
    }
    if (ropes.empty()) { rig.kind = Kind::Braids; return rig; } // all knots
    float weight = 0.f, round = 0.f, thick = 0.f, coil = 0.f, size = 0.f;
    for (const int k : ropes)
    {
        const float w = float(pieces[k].points.size());
        weight += w;
        round += pieces[k].round * w;
        thick += pieces[k].thick * w;
        coil += pieces[k].coil * w;
        size += (pieces[k].line >= 0 ? paths[pieces[k].line].size() : pieces[k].size) * w;
    }
    if (coil > weight * 1.3f) rig.kind = Kind::Curls;
    else if (round > weight * .72f && size > weight * .08f) rig.kind = thick > weight * .0055f ? Kind::Dreads : Kind::Braids;
    else if (size < weight * .09f) rig.kind = Kind::Coarse;
    else rig.kind = Kind::Flowy;
    return rig;
}
}
