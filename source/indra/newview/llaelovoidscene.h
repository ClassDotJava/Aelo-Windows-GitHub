// SPDX-License-Identifier: LGPL-2.1-only
// Void: what happens, and nothing about how it is drawn. The viewer's picture is
// a pane of glass; this breaks it, keeps every piece, feeds the pieces to a black
// hole and puts them all back. The look is the approved mockup's,
// design/signature-void-breach-2026. Standard library only, so it can be tested
// without a viewer.
//
// Three rulers are in use. Plan: units of the interface from the top left. Dock:
// the mockup's own numbers, held at the bottom middle and scaled with the theme.
// Space: the same numbers, scaled to cover the whole window.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace AeloVoid
{
constexpr float TURN = 6.2831853f, HALF = 3.1415927f;
inline float hold(float v, float a = 0.f, float b = 1.f) { return v < a ? a : v > b ? b : v; }
inline float blend(float a, float b, float t) { return a + (b - a) * t; }
inline float ramp(float t, float a = 0.f, float b = 1.f) { t = hold((t - a) / (b - a)); return t * t * (3.f - 2.f * t); }
inline float landing(float t) { t = 1.f - hold(t); return 1.f - t * t * t; }
inline float length(float x, float y) { return std::sqrt(x * x + y * y); }

struct Point { float x = 0.f, y = 0.f; };
using Shape = std::vector<Point>;
struct Reach { float ax, ay, bx, by; }; // a place that was hit: a short line

// The same pieces every time: a small generator of its own, not the system's.
struct Chance
{
    std::uint32_t s;
    explicit Chance(std::uint32_t seed) : s(seed) {}
    float operator()()
    {
        s += 0x6D2B79F5u;
        std::uint32_t t = (s ^ s >> 15) * (1u | s);
        t = (t + (t ^ t >> 7) * (61u | t)) ^ t;
        return float((t ^ t >> 14) >> 8) / 16777216.f;
    }
    float between(float a, float b) { return blend(a, b, (*this)()); }
};

struct Spring
{
    float x = 0.f, to = 0.f, v = 0.f, w = 16.f, z = .7f;
    Spring(float at = 0.f, float quick = 16.f, float damp = .7f) : x(at), to(at), w(quick), z(damp) {}
    float go(float dt, bool calm)
    {
        if (calm) { x = to; v = 0.f; return x; }
        const int steps = std::max(1, int(std::ceil(dt * 90.f)));
        const float d = dt / float(steps);
        for (int i = 0; i < steps; ++i)
        {
            v += (w * w * (to - x) - 2.f * z * w * v) * d;
            x += v * d;
        }
        return x;
    }
};

// ---------------------------------------------------------------- breaking glass
inline float areaOf(const Shape& p)
{
    float a = 0.f;
    for (size_t i = 0; i < p.size(); ++i)
    {
        const Point &c = p[i], &n = p[(i + 1) % p.size()];
        a += c.x * n.y - n.x * c.y;
    }
    return a * .5f;
}
inline Point middleOf(const Shape& p)
{
    float x = 0.f, y = 0.f, a = 0.f;
    // Worked out from one corner, so far away pieces do not lose their digits.
    const Point o = p[0];
    for (size_t i = 0; i < p.size(); ++i)
    {
        const Point c{p[i].x - o.x, p[i].y - o.y}, n{p[(i + 1) % p.size()].x - o.x, p[(i + 1) % p.size()].y - o.y};
        const float k = c.x * n.y - n.x * c.y;
        a += k; x += (c.x + n.x) * k; y += (c.y + n.y) * k;
    }
    return std::abs(a) > 1e-5f ? Point{x / 3.f / a + o.x, y / 3.f / a + o.y} : o;
}
// Cuts a shape along the line through o with normal n. Either part can be empty.
inline void halves(const Shape& p, Point o, Point n, Shape& front, Shape& back)
{
    front.clear(); back.clear();
    for (size_t i = 0; i < p.size(); ++i)
    {
        const Point &a = p[i], &b = p[(i + 1) % p.size()];
        const float s = (a.x - o.x) * n.x + (a.y - o.y) * n.y, t = (b.x - o.x) * n.x + (b.y - o.y) * n.y;
        if (s >= 0.f) front.push_back(a);
        if (s <= 0.f) back.push_back(a);
        if (s * t < 0.f)
        {
            const float k = s / (s - t);
            const Point m{blend(a.x, b.x, k), blend(a.y, b.y, k)};
            front.push_back(m); back.push_back(m);
        }
    }
    for (Shape* q : {&front, &back}) if (q->size() < 3 || std::abs(areaOf(*q)) <= 8.f) q->clear();
}
inline Point closest(const Reach& g, Point p)
{
    const float dx = g.bx - g.ax, dy = g.by - g.ay, l = dx * dx + dy * dy;
    const float t = l > 0.f ? hold(((p.x - g.ax) * dx + (p.y - g.ay) * dy) / l) : 0.f;
    return {g.ax + dx * t, g.ay + dy * t};
}
// Cracks run away from the place that was hit, others run across them. Close to
// it the pieces are small.
template<class Size>
std::vector<Shape> shatter(const Shape& whole, const std::vector<Reach>& hits, Size&& size, Chance& r, float slim = 2.1f)
{
    std::vector<Shape> done, todo{whole};
    Shape one, two;
    int guard = 0;
    while (!todo.empty() && guard++ < 9000)
    {
        Shape p = std::move(todo.back());
        todo.pop_back();
        const Point c = middleOf(p);
        const float have = std::abs(areaOf(p));
        float d = 1e9f;
        Point o = c;
        for (const Reach& h : hits)
        {
            const Point q = closest(h, c);
            const float e = length(q.x - c.x, q.y - c.y);
            if (e < d) { d = e; o = q; }
        }
        const float want = size(d, c) * blend(.72f, 1.35f, r());
        if (have < want * want) { done.push_back(std::move(p)); continue; }
        float rx = c.x - o.x, ry = c.y - o.y;
        const float l = std::max(length(rx, ry), .0001f);
        rx /= l; ry /= l;
        if (l < 3.f) { rx = 0.f; ry = -1.f; }
        float a = 1e9f, b = -1e9f, e = 1e9f, f = -1e9f;
        for (const Point& v : p)
        {
            const float s = v.x * rx + v.y * ry, t = -v.x * ry + v.y * rx;
            a = std::min(a, s); b = std::max(b, s); e = std::min(e, t); f = std::max(f, t);
        }
        const bool across = (b - a) / (f - e + .01f) > slim * blend(.7f, 1.4f, r());
        const float w = (r() + r() - 1.f) * (across ? .75f : .30f), nx = across ? rx : -ry, ny = across ? ry : rx;
        Point n{nx * std::cos(w) - ny * std::sin(w), nx * std::sin(w) + ny * std::cos(w)};
        const float k = .34f, j0 = r() - .5f, j1 = r() - .5f, j2 = r() - .5f, j3 = r() - .5f;
        Point m{c.x + j0 * (b - a) * k * std::abs(rx) + j1 * (f - e) * k * std::abs(ry),
                c.y + j2 * (b - a) * k * std::abs(ry) + j3 * (f - e) * k * std::abs(rx)};
        if (p.size() > 3 && r() < .46f && !across)
        {
            float best = -1.f;
            for (const Point& v : p)
            {
                const Point q{c.x * 2.f - v.x + (r() - .5f) * (f - e) * .5f, c.y * 2.f - v.y + (r() - .5f) * (b - a) * .3f};
                const float s = std::max(length(q.x - v.x, q.y - v.y), .0001f);
                const float along = std::abs(((q.x - v.x) * rx + (q.y - v.y) * ry) / s) * (.6f + .5f * r());
                if (along > best) { best = along; m = v; n = {-(q.y - v.y) / s, (q.x - v.x) / s}; }
            }
        }
        halves(p, m, n, one, two);
        if (one.empty() || two.empty()) done.push_back(std::move(p));
        else { todo.push_back(one); todo.push_back(two); }
    }
    for (Shape& p : todo) done.push_back(std::move(p));
    return done;
}
// Does enough of a piece lie in a convex place?
inline bool touches(const Shape& p, const Shape& place, float least = 7.f)
{
    const float s = areaOf(place) < 0.f ? -1.f : 1.f;
    Shape q = p, one, two;
    for (size_t i = 0; i < place.size(); ++i)
    {
        const Point &a = place[i], &b = place[(i + 1) % place.size()];
        Point n{-(b.y - a.y) * s, (b.x - a.x) * s};
        const float l = std::max(length(n.x, n.y), .0001f);
        n.x /= l; n.y /= l;
        halves(q, a, n, one, two);
        if (one.empty()) return false;
        q = one;
    }
    return std::abs(areaOf(q)) > least;
}

// ---------------------------------------------------------------- a pane of pieces
// What the shader reads for one piece: where it is, how it is turned, how it looks.
struct Row { float at[4], turn[4], look[4], own[4]; };

struct Shard
{
    Point c, dir;
    Shape shape;
    float rad = 0.f, r[6] = {}, gap = 0.f, a = 0.f, k = 0.f, kv = 0.f, f = 0.f, q = 0.f;
    float th = 0.f, crack = 0.f, rate = 1.f, big = 1.f, turns = 3.f, late = 0.f, home[3] = {}, axis[3] = {};
    float ring = 0.f, angle = 0.f, speed = 0.f; // the orbit a piece that broke away ends on
    int core = -1;
    bool hang = false, gone = false, stay = false, circles = false, idle = false;
};

struct Pane
{
    std::vector<Shard> list;
    std::vector<float> corners; // eight numbers a corner
    std::vector<float> table;   // four rows, one piece a column
    int count() const { return int(list.size()); }
    int cornerCount() const { return int(corners.size() / 8); }

    void make(std::vector<Shape>& shapes)
    {
        list.assign(shapes.size(), Shard());
        corners.clear();
        table.assign(shapes.size() * 16, 0.f);
        for (size_t i = 0; i < shapes.size(); ++i)
        {
            Shape& p = shapes[i];
            if (areaOf(p) < 0.f) std::reverse(p.begin(), p.end());
            Shard& s = list[i];
            s.c = middleOf(p);
            for (const Point& v : p) s.rad = std::max(s.rad, length(v.x - s.c.x, v.y - s.c.y));
            for (size_t k = 0; k < p.size(); ++k)
            {
                const Point a{p[k].x - s.c.x, p[k].y - s.c.y}, b{p[(k + 1) % p.size()].x - s.c.x, p[(k + 1) % p.size()].y - s.c.y};
                const float l = std::max(length(b.x - a.x, b.y - a.y), .0001f), nx = (b.y - a.y) / l, ny = -(b.x - a.x) / l;
                const float h = std::abs(a.x * nx + a.y * ny);
                const auto put = [&](Point v, float z, float d, float side)
                { for (float n : {v.x, v.y, z, d, nx, ny, float(i), side}) corners.push_back(n); };
                put({0.f, 0.f}, 0.f, h, 0.f); put(a, 0.f, 0.f, 0.f); put(b, 0.f, 0.f, 0.f);
                put(a, 0.f, 0.f, 1.f); put(b, 0.f, 0.f, 1.f); put(b, 1.f, 0.f, 1.f);
                put(a, 0.f, 0.f, 1.f); put(b, 1.f, 0.f, 1.f); put(a, 1.f, 0.f, 1.f);
            }
            s.shape = p;
        }
    }
    void set(size_t i, const Row& row)
    {
        const size_t n = list.size();
        std::copy(row.at, row.at + 4, &table[i * 4]);
        std::copy(row.turn, row.turn + 4, &table[(n + i) * 4]);
        std::copy(row.look, row.look + 4, &table[(2 * n + i) * 4]);
        std::copy(row.own, row.own + 4, &table[(3 * n + i) * 4]);
    }
};

// ---------------------------------------------------------------- who lives there
enum Thing { HOLE, BAG, COAT, MAIL, FOLK, LENS, DOOR, MOON, ALL, BELL, MIC, HORN, GLASS, COG, COIN,
             MAP, FACE, MASK, SONG, SEEK, GEM, BUILD, GEAR, THINGS };
constexpr int TOOLS = 8, SMALL = 5, MORE = 8, LIMBS = TOOLS * 2 + 5, BEADS = 30;

struct Tool
{
    Thing thing = BAG;
    float hx = 0.f, hy = 0.f, x = 0.f, y = 0.f; // dock
    float seed = 0.f, k = 0.f, shake = 0.f, in = 1.f, fly = -1.f;
    Point from, to;
    Spring up{0.f, 15.f, .45f}, size{1.f, 18.f, .42f}, broken{.14f, 9.f, .6f}, lit{0.f, 14.f, .9f}, turn{0.f, 7.f, .35f}, deep{0.f, 9.f, 1.f};
    bool open = false, spent = false;
    int badge = 0;
    std::array<Point, BEADS> limb{};
    bool grown = false;
};
struct Trinket
{
    Thing thing = BELL;
    float x = 0.f, y = 0.f, k = 0.f; // plan
    Spring size{1.f, 18.f, .4f}, turn{0.f, 9.f, .25f}, lit{0.f, 12.f, .8f};
    bool on = true;
};
struct Feeler
{
    float x = 0.f, long_ = 1.f, seed = 0.f;
    Spring reach{0.f, 5.f, .9f}, lit{0.f, 8.f, 1.f};
    std::array<Point, BEADS> limb{};
    bool grown = false;
};
struct Limb { int first = 0, last = 0; float seed = 0.f, light = 0.f; };
struct Drift { float x, y, w, d, r, s; };
struct Rock { float x, y, w, d, r, s; };
inline constexpr std::array<Drift, 6> RELICS{{
    {250, 330, 330, .55f, -.06f, .05f}, {1235, 470, 300, .75f, .12f, -.06f}, {640, 170, 250, .45f, .05f, .04f},
    {1430, 215, 260, .6f, .1f, .03f}, {1010, 200, 215, .7f, -.04f, -.05f}, {430, 560, 128, 1.2f, .3f, .22f}}};

struct Swallowed { float x, y, dir, along, across, scale; }; // where something is on its way in

struct Input
{
    float x = 0.f, y = 0.f;       // the pointer, plan
    int tool = -1, trinket = -1;  // what it rests on
    bool hole = false, word = false, dragging = false, gripped = false; // a window in the hand; the star in the hand
    bool calm = false, covered = false;
    float sway = 0.f;             // how fast you look round
    bool feet = false;            // are they in the picture, and where
    float feetX = 0.f, feetY = 0.f, tall = 200.f;
};
struct Sound { const char* name; int index; float gain; };

class Scene
{
public:
    static constexpr float USUAL = .25f;
    float W = 0.f, H = 0.f, k = 1.f, fit = 1.f;
    float time = 0.f, level = 0.f, want = 0.f, flash = 0.f, intro = 0.f, gulp = 0.f;
    float eat = 0.f;             // the world on its way in: 0 here, 1 gone
    bool eating = false, eaten = false, playing = false, calm = false, alone = false;
    float headX = 0.f, headY = 0.f;
    Pane glass, crumbs;
    std::array<Tool, TOOLS> tools;
    std::array<Trinket, SMALL> small;
    std::array<Rock, 15> rocks;
    std::array<Feeler, 5> feelers;
    std::array<float, LIMBS * 3 * 64 * 4> limbs{};
    std::array<Limb, LIMBS> limbInfo;
    Spring holeX{799.f, 4.f, 1.f}, holeY{760.f, 4.f, 1.f}, holeW{236.f, 4.f, 1.f}, holeLit{0.f, 9.f, 1.f};
    float holeKick = 0.f;
    float whaleX = 2500.f, whaleY = 742.f, whalePhase = 0.f; // space
    int whalePass = 0;
    Spring eyeOpen{0.f, 5.f, 1.f}, eyePower{0.f, 3.f, 1.f}, gazeX{0.f, 8.f, .8f}, gazeY{0.f, 8.f, .8f}, eyeWide{1.f, 5.f, .7f};
    float eyeX = 799.f, eyeY = 770.f, eyeW = 900.f; // plan
    float coinX = 250.f, coinY = 43.f;
    std::vector<Sound> sounds;   // to be played, emptied by whoever plays them
    int news = 0;                // counts up when something worth a word happens
    enum class News { None, Breaking, Alone, OnlyYou, Taking, Giving, Seen } said = News::None;
    double acted = 0.;
    int windows = 0;             // open ones, they light the hole a little

    // From the mockup's numbers to the interface.
    Point dock(float x, float y) const { return {W * .5f + (x - 799.f) * k, H - (838.f - y) * k}; }
    Point undock(float x, float y) const { return {799.f + (x - W * .5f) / k, 838.f - (H - y) / k}; }
    Point space(float x, float y) const { return {W * .5f + (x - 799.f) * fit, H * .5f + (y - 419.f) * fit}; }
    Point left(float x, float y) const { return {x * k, y * k}; }
    Point right(float x, float y) const { return {W - (1598.f - x) * k, y * k}; }
    Point top(float x, float y) const { return {W * .5f + (x - 799.f) * k, y * k}; }
    // The dock's outline runs on to both sides of the window, however wide it is.
    Point outline(float x, float y) const
    {
        const float dx = x - 799.f, ax = std::abs(dx), rim = 560.f;
        const float far_ = ax <= rim ? ax * k : rim * k + (ax - rim) * std::max(.2f, (W * .5f + 20.f - rim * k) / (819.f - rim));
        return {W * .5f + (dx < 0.f ? -far_ : far_), H - (838.f - y) * k};
    }

    // The dial: a crack at the right side.
    static constexpr int NOTCHES = 9;
    Point notch(int i) const
    {
        static constexpr float at[NOTCHES][2] = {{1562, 816}, {1549, 742}, {1566, 668}, {1543, 585}, {1563, 498}, {1546, 412}, {1568, 322}, {1550, 236}, {1561, 168}};
        const float top_ = std::max(168.f * k, H * .20f), low = H - 22.f * k;
        return {W - (1598.f - at[i][0]) * k, blend(low, top_, (816.f - at[i][1]) / 648.f)};
    }
    Point star(float b) const
    {
        const float q = hold(b) * float(NOTCHES - 1);
        const int i = std::min(NOTCHES - 2, int(q));
        const Point a = notch(i), c = notch(i + 1);
        return {blend(a.x, c.x, q - float(i)), blend(a.y, c.y, q - float(i))};
    }
    float dialAt(float y) const { return hold((notch(0).y - y) / std::max(1.f, notch(0).y - notch(NOTCHES - 1).y)); }

    Scene()
    {
        for (int i = 0; i < TOOLS; ++i)
        {
            static constexpr float lift[4] = {-4.f, 2.f, -3.f, 3.f};
            const int q = i < 4 ? 3 - i : i - 4;
            Tool& t = tools[size_t(i)];
            t.thing = Thing(BAG + i);
            t.hx = t.x = 799.f + (i < 4 ? -1.f : 1.f) * (158.f + 112.f * float(q));
            t.hy = t.y = 750.f + lift[q];
            t.seed = float(i) * 1.9f;
        }
        for (int i = 0; i < SMALL; ++i) small[size_t(i)].thing = Thing(BELL + i);
        for (int i = 0; i < 15; ++i)
        {
            Chance r(std::uint32_t(77 + i * 13));
            Rock& q = rocks[size_t(i)];
            q.x = 70.f + float(i) * 104.f + r() * 50.f;
            const float down = r();
            q.y = i % 3 ? 700.f + down * 120.f : 120.f + down * 480.f;
            q.w = 22.f + r() * 44.f; q.d = 1.f + r() * .9f; q.s = (r() - .5f) * .5f; q.r = r() * 9.f;
        }
        static constexpr float feel[5][2] = {{26.f, 1.f}, {138.f, 1.f}, {236.f, .8f}, {1362.f, .8f}, {1462.f, 1.f}};
        for (int i = 0; i < 5; ++i)
        {
            feelers[size_t(i)].x = feel[i][0]; feelers[size_t(i)].long_ = feel[i][1];
            feelers[size_t(i)].seed = float(i) * 2.31f + .7f;
        }
    }

    bool ready() const { return !glass.list.empty(); }
    // Breaks a new pane for this window and this size of the theme.
    void build(float width, float height, float scale);
    // Something hits your screen from the other side, and then it breaks.
    void begin();
    void step(float dt, const Input& in);

    void hit(float x, float y, float power = 1.f, float reach = 150.f)
    {
        reach *= fit;
        for (Shard& s : glass.list)
        {
            const float d = length(s.c.x - x, s.c.y - y);
            if (d >= reach * 2.2f) continue;
            const float q = std::exp(-d * d / (reach * reach));
            s.kv += q * power * 260.f * (.6f + .8f * s.r[0]);
            s.f = std::max(s.f, q * .9f * power);
        }
    }
    // Where something at x y is when it has been pulled in this far.
    Swallowed sucked(float x, float y, float e) const
    {
        const float an = e * e * 2.3f, cx = (x - holeX.x) * (1.f - e), cy = (y - holeY.x) * (1.f - e), c = std::cos(an), s = std::sin(an);
        const float X = holeX.x + cx * c - cy * s, Y = holeY.x + cx * s + cy * c, p = std::sin(HALF * std::min(1.f, e * 1.05f));
        return {X, Y, std::atan2(Y - holeY.x, X - holeX.x), 1.f + p * 1.5f, 1.f - p * .45f, 1.f - .92f * e};
    }
    // The black hole was clicked.
    void swallow()
    {
        if (eat > 0.f && eat < 1.f) return;
        if (eating) { give(); return; }
        holeKick = 1.f; eating = true; eat = 1e-6f; eaten = false;
        before = want > .05f && want < .9f ? want : USUAL;
        cue("swallow"); tell(News::Taking);
    }
    void give()
    {
        if (!eating) return;
        eating = eaten = alone = false;
        want = before; holeKick = 1.f;
        cue("giveback"); tell(News::Giving);
    }
    // The world has to be back at once: a teleport, photo mode, another theme.
    void restoreNow()
    {
        if (eating || eat > 0.f || alone) { want = level = before; }
        eating = eaten = alone = false; eat = 0.f;
        for (Shard& s : glass.list) s.idle = false;
    }
    void cue(const char* name, float gain = 1.f, int index = 0) { if (sounds.size() < 24) sounds.push_back({name, index, gain}); }
    void tell(News what) { said = what; ++news; }

    // A tool was clicked: the void throws it at your screen.
    void launch(int i, Point to)
    {
        Tool& t = tools[size_t(i)];
        t.size.v += 5.f; t.k = 1.f; t.turn.v += 6.f;
        if (calm || t.fly >= 0.f) { t.spent = true; return; }
        t.fly = 0.f; t.from = dock(t.x, t.y); t.to = to;
        cue("lift");
    }
    // True once, when a thrown tool has reached the glass.
    bool landed(int i)
    {
        Tool& t = tools[size_t(i)];
        const bool there = t.spent;
        t.spent = false;
        return there;
    }
    // A knock on the glass from the other side, over a tool: somebody wrote.
    void knock(int i)
    {
        Tool& t = tools[size_t(i)];
        for (int n = 0; n < 3; ++n) knocks.push_back({time + .34f * float(n), i, n});
        t.lit.v += 10.f;
    }

private:
    struct Knock { float at; int tool, n; };
    std::vector<Knock> knocks;
    std::vector<int> edges;
    Chance chance{990127u};
    float before = USUAL, was = 0.f, healing = 0.f, edgesAt = -1.f, blink = 0.f, near_ = 0.f;
    bool told = false;
    int opening = 0;
    float mx = 0.f, my = 0.f;
    struct Crumb { float t = 1.f, wait = 0.f, x = 0.f, y = 0.f, life = 4.f, spin = 0.f; };
    std::vector<Crumb> crumbState;

    void orbit(Shard& s, float t) const
    {
        const float f = 1500.f / (1500.f - s.home[2] / fit), a = s.angle + t * s.speed;
        const Point p = space(std::cos(a) * s.ring * 1.28f / f + 799.f, 980.f + (224.f + std::sin(a) * s.ring * .50f - 980.f) / f);
        s.home[0] = p.x; s.home[1] = p.y;
    }
    float lateness(Shard& s) const
    {
        const float d = length(s.c.x - W * .5f, s.c.y - (H - 78.f * k)) / fit;
        s.late = .12f + .51f * std::pow(d / 1130.f, .85f) + .07f * s.r[0];
        return hold((eat - s.late) / .30f);
    }
    void shards(float dt, const Input& in);
    void crumble(float dt);
    void middle(float dt, const Input& in);
    void swim(float dt, const Input& in);
    void grow(float dt, const Input& in);
    void write(int limb, const std::array<Point, BEADS>& P, int first, int last, float seed, float light, float show,
               float (*wide)(float, float), float more);
    static float cubic(float a, float b, float c, float d, float t)
    {
        const float u = 1.f - t;
        return u * u * u * a + 3.f * u * u * t * b + 3.f * u * t * t * c + t * t * t * d;
    }
};

// ---------------------------------------------------------------- the pane
inline void Scene::build(float width, float height, float scale)
{
    const bool first = glass.list.empty();
    W = std::max(320.f, width); H = std::max(240.f, height); k = scale;
    fit = std::max(W / 1598.f, H / 838.f);
    const float u = fit;
    Chance r(20261u);

    const auto spot = [](Point p) { return Reach{p.x, p.y, p.x + 2.f, p.y}; };
    const auto line = [](Point a, Point b) { return Reach{a.x, a.y, b.x, b.y}; };
    const std::vector<Reach> hits{spot(outline(210, 850)), spot(outline(520, 800)), spot(dock(799, 838)), spot(outline(1080, 800)),
        spot(outline(1390, 850)), line(top(700, 34), top(898, 34)), line(left(90, 34), left(170, 34)), line(right(1350, 34), right(1500, 34))};
    std::vector<Shape> cores(4);
    for (const Point& p : {Point{-20, 858}, {-20, 800}, {150, 764}, {330, 712}, {540, 690}, {799, 686}, {1058, 690}, {1268, 712}, {1448, 764}, {1618, 800}, {1618, 858}})
        cores[0].push_back(outline(p.x, p.y));
    for (const Point& p : {Point{652, 6}, {946, 6}, {930, 62}, {668, 64}}) cores[1].push_back(top(p.x, p.y));
    for (const Point& p : {Point{8, 6}, {300, 4}, {292, 58}, {214, 70}, {14, 66}}) cores[2].push_back(left(p.x, p.y));
    for (const Point& p : {Point{1290, 4}, {1590, 4}, {1586, 62}, {1298, 64}}) cores[3].push_back(right(p.x, p.y));

    const auto size = [&](float d, Point c)
    {
        d /= u;
        return u * (c.y < 300.f * u && c.y < (d + 60.f) * u ? hold(17.f + d * .42f, 18.f, 150.f) : hold(20.f + d * .36f, 27.f, 160.f));
    };
    const auto coreOf = [&](const Shape& p) { for (size_t i = 0; i < cores.size(); ++i) if (touches(p, cores[i])) return int(i); return -1; };
    std::vector<Shape> pieces;
    const float rim = 30.f * u;
    for (Shape& p : shatter({{-rim, -rim}, {W + rim, -rim}, {W + rim, H + rim}, {-rim, H + rim}}, hits, size, r, 2.5f))
    {
        const int core = coreOf(p);
        if (core < 0) { pieces.push_back(std::move(p)); continue; }
        // Splinters reach only so far into your view.
        const Point c = middleOf(p);
        const float x = (c.x - W * .5f) / (120.f * k);
        const float limit = core == 0 ? H - (838.f - (592.f + 72.f * std::exp(-x * x) + r() * 44.f)) * k : (88.f + r() * 26.f) * k;
        Shape one, two;
        halves(p, {c.x, limit}, {(r() - .5f) * .7f, core == 0 ? 1.f : -1.f}, one, two);
        if (one.empty() || two.empty()) pieces.push_back(std::move(p));
        else { pieces.push_back(one); pieces.push_back(two); }
    }
    struct Info { Shape p; int core; };
    std::vector<Info> info;
    info.reserve(pieces.size());
    for (Shape& p : pieces) { const int core = coreOf(p); info.push_back({std::move(p), core}); }
    std::stable_sort(info.begin(), info.end(), [](const Info& a, const Info& b) { return (a.core >= 0) > (b.core >= 0); });
    pieces.clear();
    for (Info& i : info) pieces.push_back(std::move(i.p));
    glass.make(pieces);
    std::vector<Point> open;
    for (size_t i = 0; i < info.size(); ++i) if (info[i].core >= 0) open.push_back(glass.list[i].c);

    for (size_t i = 0; i < glass.list.size(); ++i)
    {
        Shard& s = glass.list[i];
        for (float& v : s.r) v = r();
        const float x = s.c.x, y = s.c.y;
        s.core = info[i].core;
        s.gap = s.core >= 0 ? 0.f : 1e9f;
        if (s.core < 0)
        {
            for (const Point& o : open) s.gap = std::min(s.gap, length(o.x - x, o.y - y));
            s.gap = s.gap / u - 14.f;
        }
        const Point d = undock(x, y);
        if (s.core == 0) s.th = .03f + .15f * hold(std::abs(x - W * .5f) / (W * .51f)) + .02f * r();
        else if (s.core > 0) s.th = .10f + .10f * r();
        // The sky goes first, the ground at your feet last.
        else s.th = .29f + .66f * hold(.70f * hold(y / (H * .80f)) + .30f * r());
        const float spoke = std::sin(std::atan2(y - H * 1.31f, x - W * .5f) * 23.f + 4.f) * .5f + .5f, g = std::max(s.gap, 0.f);
        const bool high = y < 300.f * u;
        s.crack = s.core >= 0 ? 1.f : hold(std::exp(-g / (high ? 26.f : 58.f)) + (!high && spoke > .80f ? .34f * std::exp(-g / 210.f) : 0.f));
        s.rate = blend(.75f, 1.5f, r());
        const float dx = x - W * .5f, dy = y - (s.core == 0 ? H - 38.f * k : s.core > 0 ? (y > 40.f * k ? y - 20.f : y + 20.f) : H * .5f);
        const float n = std::max(length(dx, dy), 1.f);
        const float d0 = r(), d1 = r();
        s.dir = s.core > 0 ? Point{(d0 - .5f) * 1.4f, .9f} : Point{dx / n * .8f + (d0 - .5f) * .5f, dy / n + (d1 - .5f) * .4f - (s.core == 0 ? .25f : 0.f)};
        s.hang = s.core == 0 && d.y < 800.f && r() < .30f;
        if (s.hang)
        {
            const float hy = std::min(660.f, d.y - 60.f - 70.f * r() - 20.f * std::abs(dx) / (700.f * k));
            s.home[0] = x + ((r() - .5f) * 70.f + s.dir.x * 34.f) * k;
            s.home[1] = H - (838.f - hy) * k;
            s.home[2] = (30.f + 90.f * r()) * u;
        }
        else if (s.core >= 0)
        {
            s.home[0] = x + s.dir.x * 160.f * u; s.home[1] = y + s.dir.y * 120.f * u; s.home[2] = (-3400.f - 1500.f * r()) * u;
        }
        else
        {
            const float sx = 799.f + (x - W * .5f) / fit, sy = 419.f + (y - H * .5f) / fit;
            s.home[2] = u * std::min(-700.f - 3000.f * std::pow(r(), 1.4f), 1500.f - 1500.f * s.rad / u / 52.f);
            s.ring = blend(330.f, 690.f, std::pow(r(), .8f));
            s.angle = std::atan2((sy - 232.f) * 2.f, sx - 799.f) + (r() - .5f) * 1.2f;
            s.speed = .045f * std::pow(420.f / s.ring, 1.5f) * blend(.8f, 1.2f, r());
            s.circles = true;
            orbit(s, 0.f);
            s.gone = r() < .34f;
        }
        s.big = s.hang ? std::min(blend(.45f, .85f, r()), 30.f * u / s.rad) : 1.f;
        s.axis[0] = r() - .5f; s.axis[1] = r() - .5f; s.axis[2] = (r() - .5f) * .6f;
        const float m = std::max(.001f, std::sqrt(s.axis[0] * s.axis[0] + s.axis[1] * s.axis[1] + s.axis[2] * s.axis[2]));
        for (float& v : s.axis) v /= m;
        s.turns = blend(2.f, 6.f, r());
        // A new pane for a new window size starts as broken as the old one was.
        if (!first && level > s.th) s.a = 1.f;
    }

    Chance q(515u);
    std::vector<Shape> bits;
    crumbState.assign(64, Crumb());
    for (Crumb& c : crumbState)
    {
        const int n = 3 + int(q() * 2.f);
        const float a0 = q() * TURN, b0 = q(), R = (3.5f + 9.f * b0 * b0) * u;
        Shape p;
        for (int i = 0; i < n; ++i)
        {
            const float a = a0 + TURN * float(i) / float(n) + (q() - .5f) * .7f, l = R * (.7f + .6f * q());
            p.push_back({std::cos(a) * l * 1.3f, std::sin(a) * l});
        }
        bits.push_back(std::move(p));
        c.wait = q() * 6.f;
    }
    crumbs.make(bits);
    for (Shard& s : crumbs.list) for (float& v : s.r) v = q();
    edges.clear(); edgesAt = -1.f;

    static constexpr float at[SMALL] = {1312, 1366, 1420, 1474, 1528};
    for (int i = 0; i < SMALL; ++i) { const Point p = right(at[i], 42.f); small[size_t(i)].x = p.x; small[size_t(i)].y = p.y; }
    const Point coin = left(250.f, 43.f), h = dock(799.f, 760.f);
    coinX = coin.x; coinY = coin.y;
    if (level < .86f) { holeX.x = holeX.to = h.x; holeY.x = holeY.to = h.y; holeW.x = holeW.to = 236.f * k; }
    for (Tool& t : tools) t.grown = false;
    for (Feeler& f : feelers) f.grown = false;
}

inline void Scene::begin()
{
    playing = true;
    intro = calm ? 1.f : 0.f;
    level = want = was = eat = 0.f;
    eating = eaten = alone = false;
    whaleX = 1598.f + 1480.f * .38f; whaleY = 742.f; whalePass = 0;
    for (Shard& s : glass.list) { s.a = 0.f; s.idle = false; }
    opening = calm ? 3 : 0;
    if (calm) want = USUAL;
}

inline void Scene::step(float dt, const Input& in)
{
    dt = hold(dt, 0.f, .1f);
    calm = in.calm;
    time += dt;
    mx = in.x; my = in.y;
    if (playing && intro < 1.f)
    {
        intro = calm ? 1.f : std::min(1.f, intro + dt / 4.4f);
        // Two knocks, and then it breaks.
        const Point p = dock(799.f, 700.f);
        const float t = intro * 4.4f;
        if (opening == 0 && t >= .25f) { ++opening; cue("knock", .9f); hit(p.x - 50.f * k, p.y, .9f, 120.f); flash = .12f; }
        if (opening == 1 && t >= .72f) { ++opening; cue("knock", 1.1f); hit(p.x + 40.f * k, p.y, 1.35f, 170.f); flash = .22f; }
        if (opening == 2 && t >= 1.28f) { ++opening; cue("arrive"); flash = 1.f; hit(p.x, p.y + 40.f * k, 2.2f, 330.f); }
        if (intro > .30f && want < USUAL) want = USUAL;
        if (intro >= 1.f) acted = time;
    }
    for (int i = 0; i < TOOLS; ++i) tools[size_t(i)].in = calm ? 1.f : hold((intro - .42f - .045f * float(i < 4 ? 3 - i : i - 4)) / .30f);
    const float follow = 1.f - std::exp(-dt * 3.f);
    headX = blend(headX, calm ? 0.f : hold((mx / W - .5f) * 2.f + hold(in.sway, -1.2f, 1.2f), -1.8f, 1.8f), follow);
    headY = blend(headY, calm ? 0.f : (my / H - .5f) * 2.f, follow);
    if (!in.gripped) level = calm ? want : std::abs(want - level) < .002f ? want : level + hold((want - level) * 5.f, -.95f, .95f) * dt;
    flash = std::max(0.f, flash - dt * 2.6f);

    static constexpr float steps[5] = {.32f, .45f, .58f, .70f, .82f};
    for (int i = 0; i < 5; ++i)
        if (was < steps[i] && level >= steps[i] && eat <= 0.f) { cue("crack"); if (!i) tell(News::Breaking); }
    if (was < .985f && level >= .985f && eat <= 0.f) { cue("deep"); flash = .8f; tell(News::OnlyYou); }
    if (was > level + .004f) { healing += dt; if (healing > .12f) { cue("mend", .8f); healing = -.4f; } }
    was = level;

    for (int i = 0; i < TOOLS; ++i)
    {
        Tool& t = tools[size_t(i)];
        const bool h = in.tool == i && t.deep.to <= 0.f;
        t.lit.to = h ? 1.f : t.open ? .35f : 0.f; t.up.to = h ? 20.f : 0.f; t.size.to = h ? 1.20f : 1.f;
        t.broken.to = h ? 0.f : .15f + .55f * hold(t.deep.x);
        for (Spring* s : {&t.lit, &t.up, &t.size, &t.broken, &t.turn, &t.deep}) s->go(dt, calm);
        const float e = 1.f - landing(t.in);
        t.x = t.hx + headX * -9.f + (799.f - t.hx) * e * .8f;
        t.y = t.hy - t.up.x - 8.f + 40.f * e - t.deep.x * 30.f;
        t.shake = std::max(0.f, t.shake - dt * 1.3f);
        if (t.shake > 0.f && !calm) t.x += std::sin(time * 50.f) * 4.f * t.shake;
        t.k = std::max(0.f, t.k - dt * 1.5f);
        if (t.fly >= 0.f && (t.fly += dt / .30f) >= 1.f)
        {
            // It is what breaks the glass there.
            t.fly = -1.f; t.deep.x = 1.f; t.deep.to = 0.f; t.deep.v = 0.f; t.spent = true;
            flash = .35f; hit(t.to.x, t.to.y, .5f, 190.f);
        }
    }
    for (int i = 0; i < SMALL; ++i)
    {
        Trinket& t = small[size_t(i)];
        const bool h = in.trinket == i;
        t.size.to = h ? 1.2f : 1.f; t.lit.to = h ? 1.f : 0.f;
        for (Spring* s : {&t.size, &t.turn, &t.lit}) s->go(dt, calm);
        t.k = std::max(0.f, t.k - dt * 1.6f);
    }
    for (size_t i = 0; i < knocks.size();)
    {
        if (time < knocks[i].at) { ++i; continue; }
        const Knock n = knocks[i];
        knocks.erase(knocks.begin() + std::ptrdiff_t(i));
        Tool& t = tools[size_t(n.tool)];
        const Point p = dock(t.hx + float(n.n - 1) * 36.f, 628.f - float(n.n) * 10.f);
        cue("knock", .75f + .12f * float(n.n));
        hit(p.x, p.y, .75f + .3f * float(n.n), 86.f);
        t.shake = .6f; t.lit.v += 10.f;
    }
    if (gulp > 0.f) gulp += dt * (calm ? 4.f : 1.f);
    swim(dt, in);
    middle(dt, in);
    if (ready()) { shards(dt, in); crumble(dt); }
    grow(dt, in);
}

// ---------------------------------------------------------------- the hole, and what it takes
inline void Scene::middle(float dt, const Input& in)
{
    const bool deep = ramp(level, .86f, 1.f) > .5f;
    const float e = hold(eyePower.x) * hold(eyeOpen.x);
    const Point low = dock(799.f, 760.f), high = space(799.f, 219.f), p = deep ? high : low;
    holeX.to = p.x + gazeX.x * e * (deep ? 66.f * fit : 50.f * k);
    holeY.to = p.y - (deep ? 0.f : 30.f * k * (eating ? ramp(eat, 0.f, .2f) : 0.f)) + gazeY.x * e * 14.f * (deep ? fit : k);
    holeW.to = deep ? 372.f * fit : 236.f * k * (1.f + 1.05f * (eating ? ramp(eat, .02f, .45f) : 0.f));
    holeLit.to = in.hole ? 1.f : std::min(.5f, .12f * float(windows));
    for (Spring* s : {&holeX, &holeY, &holeW, &holeLit}) s->go(dt, calm);
    holeKick = std::max(0.f, holeKick - dt * 1.3f);
    if (eating)
    {
        eat = std::min(1.f, eat + dt / (calm ? .5f : 4.2f));
        if (eat > .955f && !eaten)
        {
            eaten = alone = true; want = 1.f; flash = 1.1f; holeKick = 1.f;
            tell(News::Alone);
        }
        if (eaten && want < .9f) { before = want; give(); }
    }
    else if (eat > 0.f && (level < .55f || calm))
    {
        eat = std::max(0.f, eat - dt / (calm ? .5f : 2.5f));
        if (eat <= 0.f)
        {
            holeKick = 1.f; flash = .5f; cue("mend");
            const Point m = dock(799.f, 560.f);
            hit(m.x, m.y, 1.1f, 420.f);
        }
    }
    if (eat > 0.f && eat < 1.f) for (Tool& t : tools) t.shake = std::max(t.shake, .28f);
}

// ---------------------------------------------------------------- the pieces
inline void Scene::shards(float dt, const Input& in)
{
    const float u = fit, t = calm ? 2.f : time;
    const bool dockHot = !in.dragging && !in.covered && my > H - 278.f * k && my < H;
    const float reachX = std::max(150.f * u, 1.25f * in.tall), reachY = reachX * .25f;
    for (size_t i = 0; i < glass.list.size(); ++i)
    {
        Shard& s = glass.list[i];
        const float x = s.c.x, y = s.c.y;
        // The ground right under you holds until you are alone.
        bool stay = false;
        if (in.feet && s.core < 0 && !eaten)
        {
            const float ex = (x - in.feetX) / reachX, ey = (y - in.feetY) / reachY;
            stay = ex * ex + ey * ey < (s.stay ? 1.25f : 1.f);
        }
        s.stay = stay;
        const bool go = !stay && level > s.th;
        const float eq = stay || eat <= 0.f ? 0.f : calm ? (eat > .5f ? 1.f : 0.f) : lateness(s);
        const bool resting = !go && s.a == 0.f && s.k == 0.f && s.kv == 0.f && s.f == 0.f && s.gap > 150.f && !stay && level <= .26f && eq <= 0.f && eat <= 0.f;
        if (resting && s.idle) continue;
        s.idle = resting;
        s.a = calm ? (go ? 1.f : 0.f) : hold(s.a + (go ? 1.15f : -1.35f) * dt * s.rate);
        const float a = s.a;
        const float r0 = s.r[0], r1 = s.r[1], r2 = s.r[2], r3 = s.r[3];
        if (s.k != 0.f || s.kv != 0.f)
        {
            const int n = std::max(1, int(std::ceil(dt * 60.f)));
            const float d = dt / float(n);
            for (int j = 0; j < n; ++j) { s.kv += (-420.f * s.k - 13.f * s.kv) * d; s.k += s.kv * d; }
            if (std::abs(s.k) < .02f && std::abs(s.kv) < .4f) s.k = s.kv = 0.f;
        }
        s.f = std::max(0.f, s.f - dt * 1.9f);
        float ox = 0.f, oy = 0.f, oz = s.k * u, size = 1.f, rx = 0.f, ry = 0.f, rz = 0.f, light = 1.f, loose = 0.f, heat = s.f;
        float crack = s.crack * ramp(level, 0.f, .10f) * (1.f + 1.4f * ramp(level, .26f, .6f));
        const bool high = y < 300.f * u;
        float thick = (high ? 22.f : 46.f) * u;
        if (stay) crack = std::max(crack, ramp(level, .35f, .7f));
        const float g = std::max(s.gap, 0.f);
        if (a <= 0.f)
        {
            const float q = std::exp(-g / (high ? 20.f : 46.f)) * ramp(level, .02f, .2f);
            if (s.core < 0)
            {
                float h = 0.f;
                if (dockHot && s.gap < 120.f) { const float d = length(mx - x, my - y) / u; h = std::exp(-d * d / 9000.f); }
                s.q = blend(s.q, h, 1.f - std::exp(-dt * 9.f));
                if (s.q < .0005f) s.q = 0.f;
                loose = hold(q * 1.1f + s.q * .8f + std::abs(s.k) * .06f + .10f * crack);
                oz += u * (q * (5.f + 12.f * r0 + 2.4f * std::sin(t * (.6f + r1) + r2 * 9.f)) + s.q * 16.f);
                const float w = q * .12f + s.q * .20f;
                rx = (r1 - .5f) * w * 1.6f + .02f * q * std::sin(t * .7f + r3 * 9.f);
                ry = (r2 - .5f) * w * 1.6f + .02f * q * std::cos(t * .6f + r0 * 9.f);
                oy -= 3.f * u * s.q;
            }
        }
        else
        {
            const float e = ramp(a), b = std::sin(HALF * hold(a * 1.45f)) * (1.f - a);
            if (s.circles) orbit(s, t);
            loose = ramp(a, 0.f, .12f);
            const float sway = (s.hang ? std::sin(t * .5f + r0 * 9.f) * 6.f : std::sin(t * .13f + r0 * 9.f) * 22.f) * u;
            ox = (s.home[0] - x) * e + s.dir.x * b * 150.f * u;
            oy = (s.home[1] - y) * e + s.dir.y * b * 110.f * u + sway * e;
            oz += s.home[2] * e * (s.hang ? 1.f : e) + b * (230.f + 260.f * r1) * u;
            size = blend(1.f, s.big, e);
            if ((s.core >= 0 && !s.hang) || s.gone) size *= 1.f - ramp(a, .72f, 1.f);
            const float an = s.turns * e + (s.hang ? .35f * std::sin(t * .33f + r2 * 9.f) + t * .10f * (r3 - .5f) : t * .16f * (r3 - .3f));
            rx = s.axis[0] * an; ry = s.axis[1] * an; rz = s.axis[2] * an;
            thick = u * blend(52.f, s.hang ? 13.f : 16.f, ramp(a, 0.f, .35f));
            light = s.hang ? 1.f : blend(1.f, s.home[2] > 0.f ? .95f : hold(1.05f + s.home[2] / u / 5600.f, .30f, 1.f), e);
            crack = 1.f;
            if (s.hang && dockHot)
            {
                const float d = length(mx - (x + ox), my - (y + oy)) / u;
                s.q = blend(s.q, std::exp(-d * d / 5200.f), 1.f - std::exp(-dt * 7.f));
                ox += (x + ox - mx) / (d + 20.f) * s.q * 30.f; oy += (y + oy - my) / (d + 20.f) * s.q * 22.f;
                rz += s.q * .4f;
            }
        }
        if (eat > 0.f && !stay)
        {
            crack = std::max(crack, .9f * ramp(eat, s.late - .15f, s.late));
            // A third of them comes back as a memory of the place, far out.
            if (eq >= 1.f) size *= s.r[4] < .34f && s.core < 0 && !s.gone ? ramp(level, .80f, 1.f) : 0.f;
            else if (eq > 0.f)
            {
                const float e = std::pow(eq, 2.3f), X = x + ox - holeX.x, Y = y + oy - holeY.x, an = e * 2.7f, c = std::cos(an), n = std::sin(an), w = eq * eq * s.turns;
                ox = holeX.x + (X * c - Y * n) * (1.f - e) - x;
                oy = holeY.x + (X * n + Y * c) * (1.f - e) - y;
                oz = oz * (1.f - e) + std::sin(HALF * std::pow(eq, .7f)) * (170.f + 240.f * r1) * u;
                size *= 1.f - .90f * e;
                rx += s.axis[0] * w; ry += s.axis[1] * w; rz += s.axis[2] * w;
                loose = std::max(loose, ramp(eq, 0.f, .06f)); crack = 1.f;
                thick = blend(thick, 20.f * u, eq);
                heat = std::max(heat, .75f * ramp(eq, 0.f, .05f) * (1.f - ramp(eq, .05f, .3f)) + .9f * ramp(eq, .7f, 1.f));
                light *= 1.f - .35f * eq;
            }
        }
        const float glow = s.core < 0 ? std::exp(-g / 74.f) * .62f * ramp(level, .03f, .22f) : 0.f;
        glass.set(i, {{ox, oy, oz, size}, {rx, ry, rz, hold(crack, 0.f, 1.2f)}, {thick, light, hold(loose), heat}, {x, y, r0, glow}});
    }
}

// Small pieces that never stop falling in.
inline void Scene::crumble(float dt)
{
    const bool on = level > .12f && playing && !calm && eat <= 0.f;
    const float now = std::round(level * 30.f);
    if (on && now != edgesAt)
    {
        edgesAt = now;
        edges.clear();
        for (size_t i = 0; i < glass.list.size(); ++i)
        {
            const Shard& s = glass.list[i];
            if (s.a == 0.f && s.gap < 70.f && s.c.y > H * .3f && s.core < 0) edges.push_back(int(i));
        }
    }
    for (size_t i = 0; i < crumbState.size(); ++i)
    {
        Crumb& c = crumbState[i];
        const Shard& s = crumbs.list[i];
        const Row none{{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}};
        if (c.wait > 0.f)
        {
            c.wait -= dt;
            if (c.wait > 0.f || !on || edges.empty()) { crumbs.set(i, none); if (c.wait <= 0.f) c.wait = 1.f; continue; }
            const Shard& from = glass.list[size_t(edges[size_t(chance() * float(edges.size())) % edges.size()])];
            c.t = 0.f; c.x = from.c.x + chance.between(-.6f, .6f) * from.rad; c.y = from.c.y + chance.between(-.2f, .7f) * from.rad;
            c.life = chance.between(3.2f, 6.5f); c.spin = chance.between(-3.f, 3.f);
        }
        c.t += dt / c.life;
        if (c.t >= 1.f) { c.wait = chance.between(.1f, 3.f); crumbs.set(i, none); continue; }
        const float t = c.t, e = std::pow(t, 2.6f), an = e * 3.2f * (c.x < holeX.x ? -1.f : 1.f), cx = (c.x - holeX.x) * (1.f - e);
        const float cy = (c.y - holeY.x) * (1.f - e) + std::sin(HALF * t) * 26.f * fit, q = std::cos(an), n = std::sin(an), a = time * c.spin;
        const float x = holeX.x + cx * q - cy * n, y = holeY.x + (cx * n * .45f + cy * q);
        crumbs.set(i, {{x - c.x, y - c.y, 14.f * fit * ramp(t, 0.f, .1f), ramp(t, 0.f, .08f) * (1.f - .75f * e) * (1.f - ramp(t, .93f, 1.f))},
            {a * s.r[0], a * s.r[1], a * .6f, 1.f}, {7.f * fit, 1.1f - .4f * e, 1.f, .25f * (1.f - ramp(t, 0.f, .2f)) + .5f * e}, {c.x, c.y, s.r[2], 0.f}});
    }
}

// ---------------------------------------------------------------- what swims behind everything
inline void Scene::swim(float dt, const Input& in)
{
    static constexpr float lanes[5] = {742, 300, 600, 770, 420};
    constexpr float wide = 1480.f;
    if (!calm) { whalePhase += dt * 1.15f; whaleX -= 46.f * dt; }
    if (whaleX < -wide * .62f) { whaleX = 1598.f + wide * .62f; whaleY = lanes[++whalePass % 5]; }
    const float deep = ramp(level, .86f, 1.f);
    const Point d = undock(mx, my);
    if (!in.dragging && !in.covered && d.y > 690.f && std::abs(d.x - 799.f) < 620.f && in.tool < 0 && playing && intro >= 1.f && time - float(acted) > 2.2f && level < .6f && level > .1f) near_ = 5.f;
    near_ = std::max(0.f, near_ - dt);
    const bool seen = deep > .5f || near_ > 0.f;
    if (deep > .5f) { const Point p = space(799.f, 232.f); eyeX = p.x; eyeY = p.y; eyeW = 1240.f * fit; }
    else if (eyePower.x < .03f) { const Point p = dock(799.f, 772.f); eyeX = p.x; eyeY = p.y; eyeW = 1010.f * k; }
    eyePower.to = seen ? 1.f : 0.f;
    eyeOpen.to = seen && eyePower.x > .35f ? 1.f : 0.f;
    if (blink > 0.f) { blink -= dt; if (blink > .13f) eyeOpen.to = 0.f; }
    else if (seen && !calm && chance() < dt * .16f) blink = .26f;
    gazeX.to = hold((mx - eyeX) / (520.f * fit), -1.f, 1.f); gazeY.to = hold((my - eyeY) / (330.f * fit), -1.f, 1.f);
    eyeWide.to = in.dragging ? 1.32f : in.tool >= 0 || in.hole ? 1.12f : 1.f;
    for (Spring* s : {&eyeOpen, &eyePower, &gazeX, &gazeY, &eyeWide}) s->go(dt, calm);
    if (seen && !told && eyeOpen.x > .5f) { told = true; cue("look"); if (deep < .5f) tell(News::Seen); }
    if (!seen) told = false;
}

// ---------------------------------------------------------------- the void has hands
inline void Scene::write(int limb, const std::array<Point, BEADS>& P, int first, int last, float seed, float light, float show,
                         float (*wide)(float, float), float more)
{
    limbInfo[size_t(limb)] = {first, last, seed, light};
    float* row = &limbs[size_t(limb) * 3 * 64 * 4];
    float along = 0.f;
    for (int j = 0; j < BEADS; ++j)
    {
        const Point p = P[size_t(j)], a = P[size_t(std::max(0, j - 1))], b = P[size_t(std::min(BEADS - 1, j + 1))];
        if (j) along += length(p.x - a.x, p.y - a.y);
        float tx = b.x - a.x, ty = b.y - a.y;
        const float l = std::max(length(tx, ty), .0001f), s = float(j) / float(BEADS - 1);
        tx /= l; ty /= l;
        const Point q = dock(p.x, p.y);
        float* v = row + j * 4;
        v[0] = q.x; v[1] = q.y; v[2] = -ty; v[3] = tx;
        v = row + (64 + j) * 4;
        v[0] = std::max(0.f, wide(s, seed)) * more * 1.7f * k; v[1] = along; v[2] = show; v[3] = s;
    }
    float* v = row + 128 * 4;
    v[0] = float(first); v[1] = float(last); v[2] = seed; v[3] = light;
}
inline void Scene::grow(float dt, const Input& in)
{
    const float t = calm ? 3.f : time, show = ramp(level, .04f, .22f) * (calm ? 1.f : ramp(intro, .42f, .75f)) * (1.f - ramp(gulp, .5f, 1.4f));
    const Point m = undock(mx, my);
    const auto chase = [](Point& p, float x, float y, float q) { p.x += (x - p.x) * q; p.y += (y - p.y) * q; };
    for (int i = 0; i < TOOLS; ++i)
    {
        Tool& o = tools[size_t(i)];
        const float d = i < 4 ? 1.f : -1.f, gone = hold(o.deep.x), lit = hold(o.lit.x), big = blend(1.f, o.size.x, .6f);
        const float f = o.fly >= 0.f ? std::min(.30f, o.fly * o.fly) : 0.f;
        const Point aim = undock(o.to.x, o.to.y);
        const float cx = o.fly >= 0.f ? blend(o.hx, aim.x, f) : o.x + gone * std::sin(t * 3.f + o.seed) * 16.f;
        const float cy = (o.fly >= 0.f ? blend(o.hy, aim.y, f) : o.y) + 27.f * big - gone * 18.f;
        const float rx = 47.f * big * blend(1.f, 1.20f, lit) * blend(1.f, .55f, gone), ry = 14.f * blend(1.f, .8f, lit);
        const float x0 = o.hx + (799.f - o.hx) * .20f - d * 26.f, y0 = 872.f, ax = cx - d * rx, ay = cy, turns = blend(1.74f, 1.22f, lit) * blend(1.f, .8f, gone);
        for (int j = 0; j < BEADS; ++j)
        {
            const float s = float(j) / float(BEADS - 1);
            float x, y;
            if (s < .42f)
            {
                const float q = s / .42f;
                x = cubic(x0, x0 - d * 34.f, ax - d * 20.f, ax, q) + std::sin(t * 1.1f + o.seed + q * 4.f) * 16.f * q * (1.f - q);
                y = cubic(y0, y0 - 52.f, ay + 42.f, ay, q);
            }
            else
            {
                const float q = (s - .42f) / .58f, a = HALF * (1.f + turns * q), w = 1.f - .16f * q;
                x = cx + d * std::cos(a) * rx * w;
                y = cy + std::sin(a) * ry - 13.f * q * q + std::sin(t * 1.7f + o.seed + q * 5.f) * 1.6f;
            }
            Point& p = o.limb[size_t(j)];
            if (!o.grown || calm) { p.x = x; p.y = blend(898.f, y, calm ? 1.f : show); }
            else chase(p, x, blend(908.f, y, show), 1.f - std::exp(-dt * blend(34.f, 10.f, s)));
        }
        o.grown = true;
        const auto wide = +[](float s, float seed) { return blend(9.5f, 1.5f, std::pow(s, .85f)) + 1.2f * std::sin(s * 21.f + seed); };
        const float light = .55f + 1.1f * lit + (o.fly >= 0.f ? 1.5f : 0.f);
        const int cut = std::min(BEADS - 1, int(float(BEADS) * .42f + float(BEADS) * .58f / turns));
        write(i, o.limb, 0, std::min(cut + 1, BEADS - 1), o.seed, light, show, wide, 1.f);
        write(TOOLS + i, o.limb, cut, BEADS - 1, o.seed, light, cut < BEADS - 2 ? show : 0.f, wide, 1.f);
    }
    // The ones that feel about at the edges, and come to see what your hand is doing.
    const bool free_ = !in.dragging && !in.gripped && !in.covered && playing && intro >= 1.f && in.tool < 0;
    const float edge = W * .5f / k;
    for (int i = 0; i < 5; ++i)
    {
        Feeler& a = feelers[size_t(i)];
        const float bx = a.x < 799.f ? 799.f - edge + a.x : 799.f + edge - (1598.f - a.x);
        const float up = 300.f * ramp(level, .34f, 1.f), tall = (150.f + 18.f * std::sin(t * .5f + a.seed)) * a.long_ + up, y0 = 864.f;
        const float dx = m.x - bx, dy = m.y - y0, D = std::max(1.f, length(dx, dy)), most = 290.f + up;
        a.reach.to = free_ && D < most + 90.f && m.y > 360.f ? 1.f : 0.f; a.reach.go(dt, calm);
        a.lit.to = a.reach.to > 0.f && D < most ? 1.f : 0.f; a.lit.go(dt, calm);
        const float R = hold(a.reach.x), rd = std::min(D - 16.f, most), ex = bx + dx / D * rd, ey = y0 + dy / D * rd, side = a.x < 799.f ? 1.f : -1.f, st = tall / float(BEADS - 1);
        float hx = bx, hy = y0;
        for (int j = 0; j < BEADS; ++j)
        {
            const float s = float(j) / float(BEADS - 1);
            if (j)
            {
                const float an = -HALF * .5f + side * .34f * s + .42f * std::sin(t * .7f - s * 4.2f + a.seed) * s + side * std::pow(s, 3.2f) * (3.3f + .6f * std::sin(t * .9f + a.seed * 2.f));
                hx += std::cos(an) * st; hy += std::sin(an) * st;
            }
            const float gx = cubic(bx, bx - side * 30.f, blend(bx, ex, .55f) - side * 50.f, ex, s) + std::sin(t * 2.f - s * 6.f + a.seed) * 21.f * s * (1.f - s);
            const float gy = cubic(y0, y0 - 70.f, blend(y0, ey, .75f), ey, s), x = blend(hx, gx, R), y = blend(hy, gy, R);
            Point& p = a.limb[size_t(j)];
            if (!a.grown || calm) { p.x = x; p.y = calm ? y : 898.f; }
            else chase(p, x, blend(928.f, y, show), 1.f - std::exp(-dt * blend(26.f, 6.5f, s)));
        }
        a.grown = true;
        write(TOOLS * 2 + i, a.limb, 0, BEADS - 1, a.seed, .5f + 1.3f * hold(a.lit.x), show,
              +[](float s, float seed) { return blend(14.f, 1.4f, std::pow(s, .8f)) + 1.5f * std::sin(s * 24.f + seed); }, .8f + .4f * ramp(level, .4f, 1.f));
    }
}
} // namespace AeloVoid
