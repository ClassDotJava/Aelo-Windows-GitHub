// SPDX-License-Identifier: LGPL-2.1-only
// Paradox: what happens, and nothing about how it is drawn. One tear runs down
// the side of the screen and along the bottom, and winds itself up into a clock
// without a last turn. Its hand comes off. With that you cut the screen open onto
// places you have been, and after the third cut time does not hold. The look is
// the approved mockup's, design/signature-paradox-2026. Standard library only, so
// it can be tested without a viewer.
//
// Two rulers are in use, both the mockup's own numbers from the top left. Screen:
// scaled to cover the whole window. Clock: scaled with the size of the theme.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace AeloParadox
{
constexpr float TURN = 6.2831853f, HALF = 3.1415927f;
inline float hold(float v, float a = 0.f, float b = 1.f) { return v < a ? a : v > b ? b : v; }
inline float blend(float a, float b, float t) { return a + (b - a) * t; }
inline float ramp(float t, float a = 0.f, float b = 1.f) { t = hold((t - a) / (b - a)); return t * t * (3.f - 2.f * t); }
inline float length(float x, float y) { return std::sqrt(x * x + y * y); }
inline float round_(float v) { return std::floor(v + .5f); }
inline float around(float a) { a = std::fmod(a + HALF, TURN); return (a < 0.f ? a + TURN : a) - HALF; } // -HALF to HALF

struct Point { float x = 0.f, y = 0.f; };
inline float between(Point a, Point b) { return length(a.x - b.x, a.y - b.y); }
using Shape = std::vector<Point>;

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
};

struct Spring
{
    float x = 0.f, to = 0.f, v = 0.f, w = 16.f, z = .7f;
    Spring(float at = 0.f, float quick = 16.f, float damp = .7f) : x(at), to(at), w(quick), z(damp) {}
    void snap(float at) { x = to = at; v = 0.f; }
    float go(float dt, bool calm)
    {
        if (calm) { x = to; v = 0.f; return x; }
        const int steps = std::max(1, int(std::ceil(dt * 180.f)));
        const float d = dt / float(steps);
        for (int i = 0; i < steps; ++i)
        {
            v += (w * w * (to - x) - 2.f * z * w * v) * d;
            x += v * d;
        }
        return x;
    }
};

// ---------------------------------------------------------------- breaking a flat thing
inline float areaOf(const Shape& p)
{
    float a = 0.f;
    for (size_t i = 0; i < p.size(); ++i) { const Point &c = p[i], &n = p[(i + 1) % p.size()]; a += c.x * n.y - n.x * c.y; }
    return std::abs(a) * .5f;
}
inline Point middleOf(const Shape& p)
{
    // Worked out from one corner, so far away pieces do not lose their digits.
    float x = 0.f, y = 0.f, a = 0.f;
    const Point o = p[0];
    for (size_t i = 0; i < p.size(); ++i)
    {
        const Point c{p[i].x - o.x, p[i].y - o.y}, n{p[(i + 1) % p.size()].x - o.x, p[(i + 1) % p.size()].y - o.y};
        const float k = c.x * n.y - n.x * c.y;
        a += k; x += (c.x + n.x) * k; y += (c.y + n.y) * k;
    }
    return std::abs(a) > 1e-5f ? Point{x / 3.f / a + o.x, y / 3.f / a + o.y} : o;
}
// Cuts it along the line n·p = d. A crack is never straight, and both sides of it
// fit. True: there are two halves now.
inline bool halves(const Shape& p, Point n, float d, Chance& r, float jag, Shape& front, Shape& back)
{
    front.clear(); back.clear();
    std::vector<Point> on;
    const auto same = [](Point a, Point b) { return a.x == b.x && a.y == b.y; };
    for (size_t i = 0; i < p.size(); ++i)
    {
        const Point &a = p[i], &b = p[(i + 1) % p.size()];
        const float u = a.x * n.x + a.y * n.y - d, v = b.x * n.x + b.y * n.y - d;
        if (std::abs(u) < 1e-4f) { front.push_back(a); back.push_back(a); on.push_back(a); continue; }
        (u < 0.f ? front : back).push_back(a);
        if (std::abs(v) >= 1e-4f && u * v < 0.f)
        {
            const float t = u / (u - v);
            const Point q{blend(a.x, b.x, t), blend(a.y, b.y, t)};
            front.push_back(q); back.push_back(q); on.push_back(q);
        }
    }
    if (on.size() != 2) return false;
    const Point s = on[0], e = on[1];
    const float l = between(s, e);
    const int count = std::min(9, int(l / 34.f));
    if (jag > 0.f && count > 0)
    {
        std::vector<Point> way;
        for (int k = 0; k < count; ++k)
        {
            const float t = (float(k + 1) + (r() - .5f) * .6f) / float(count + 1), o = (r() - .5f) * 2.f * std::min(jag, l * .055f);
            way.push_back({blend(s.x, e.x, t) + n.x * o, blend(s.y, e.y, t) + n.y * o});
        }
        for (Shape* q : {&front, &back})
            for (size_t k = 0; k < q->size(); ++k)
            {
                const Point a = (*q)[k], b = (*q)[(k + 1) % q->size()];
                if (same(a, s) && same(b, e)) { q->insert(q->begin() + long(k) + 1, way.begin(), way.end()); break; }
                if (same(a, e) && same(b, s)) { q->insert(q->begin() + long(k) + 1, way.rbegin(), way.rend()); break; }
            }
    }
    return front.size() > 2 && back.size() > 2;
}
// Crystal breaks across its length.
template<class Want> void shatter(Shape whole, Want&& want, Chance& r, float wild, float jag, std::vector<Shape>& out)
{
    std::vector<Shape> todo{std::move(whole)};
    Shape a, b, bestA, bestB;
    for (int guard = 0; !todo.empty() && guard < 4000; ++guard)
    {
        Shape p = std::move(todo.back());
        todo.pop_back();
        const float have = areaOf(p);
        const Point c = middleOf(p);
        if (have < want(c) * (.65f + .9f * r())) { out.push_back(std::move(p)); continue; }
        float xx = 0.f, yy = 0.f, xy = 0.f, best = 0.f;
        for (const Point& q : p) { const float u = q.x - c.x, v = q.y - c.y; xx += u * u; yy += v * v; xy += u * v; }
        const float along = .5f * std::atan2(2.f * xy, xx - yy);
        for (int t = 0; t < 6 && best <= .24f; ++t)
        {
            const float an = along + (r() - .5f) * wild, nx = std::cos(an), ny = std::sin(an), off = (r() - .5f) * 2.f * std::sqrt(have) * .22f;
            if (!halves(p, {nx, ny}, c.x * nx + c.y * ny + off, r, jag, a, b)) continue;
            const float m = std::min(areaOf(a), areaOf(b)) / have;
            if (m > best) { best = m; bestA = a; bestB = b; }
        }
        if (best <= 0.f) { out.push_back(std::move(p)); continue; }
        todo.push_back(bestA); todo.push_back(bestB);
    }
    for (Shape& p : todo) out.push_back(std::move(p));
}

// ---------------------------------------------------------------- what there is
// The numbers of the living tools: PARADOX_THING is one more than these.
enum Thing { BAG, COAT, MAIL, FOLK, LENS, DOOR, MOON, ALL, BELL, MIC, HORN, GLASS, COG, COIN,
             MAP, FACE, MASK, SONG, SEEK, GEM, BUILD, GEAR, THINGS };
constexpr int TOOLS = 16, SMALL = 5, SLOTS = 5, KNOTS = 16;
// In the order in which they hang on the clock, from the outside in.
inline constexpr std::array<Thing, TOOLS> ON_CLOCK{BAG, COAT, MAIL, FOLK, LENS, DOOR, MOON, ALL, MAP, FACE, MASK, SONG, SEEK, GEM, BUILD, GEAR};
constexpr int SHOWN = 8; // as many as one turn of it holds

struct Seat { float x = 0.f, y = 0.f, k = 1.f, a = HALF * .5f; }; // where on the clock, how big there, which way is out
struct Live
{
    Spring size{1.f, 17.f, .42f}, lit{0.f, 14.f, .9f}, soon{0.f, 20.f, 1.f}, broken{.55f, 11.f, .5f}, turn{0.f, 7.f, .35f};
    float past = 0.f, k = 0.f, wait = 2.f, glint = 0.f, seed = 0.f;
};
struct Tool : Live { Thing thing = BAG; float s = 0.f, x = 0.f, y = 0.f, wide = 60.f; Seat seat; bool open = false; };
struct Trinket : Live { Thing thing = BELL; float x = 35.f, y = 0.f; bool on = true; };
struct Splinter { Spring x{0.f, 9.f, .8f}, w{0.f, 9.f, .8f}, lit{0.f, 13.f, .8f}; float y = 0.f, seatY = 0.f, flash = 0.f, on = 0.f, seed = 0.f; };
struct Ribbon { float x, y, l; int n; float r; bool m; float w; float push = 0.f; };
struct Pop { float x, y, r, t, d; int age; Spring open{0.f, 13.f, .42f}; };
struct Shard
{
    Point c, dir;
    float d = 0.f, me = 0.f, away = 0.f, r[5] = {}, hue = 0.f, b = 0.f, bv = 0.f, flash = 0.f, px = 0.f, py = 0.f, crack = 0.f, kick = 0.f;
    int side = 0, age = 0, will = 0;
};
struct Cut
{
    int id = 0, n = 0, slot = 0, before = 0;
    std::array<float, KNOTS * 4> path{}; // x y, how far along
    float wide = 40.f, seed = 0.f;
    Spring turned{1.f, 7.f, 1.f}, open{0.f, 10.f, .5f}, lit{0.f, 12.f, .9f};
    bool dead = false;
};
// One of the five times that show through. place: you have been there and can go
// back. Without one it is this same place in another age. age: 10 and up a kept
// picture, else see at_age() in the shader.
struct Slot { bool place = false; int age = -1; };

enum class On { None, Hub, Tool, Small, Splinter, Cut, Coil, Side };
struct Hit
{
    On on = On::None;
    int i = -1;
    bool operator==(const Hit& o) const { return on == o.on && i == o.i; }
    bool operator!=(const Hit& o) const { return !(*this == o); }
};
struct Act { enum What { Nothing, Click, Stroke, Wound } what = Nothing; Hit at; };

struct Input
{
    float x = 0.f, y = 0.f;       // the pointer, units of the interface
    bool covered = false, calm = false, away = false; // away: a window of its own is open
    float torn = .6f, slips = .5f, hue = 0.f;
    bool here = false;            // are you in the picture, and where
    float hereX = 0.f, hereY = 0.f, tall = 314.f;
    Hit focus;                    // what the keyboard is on
};
struct Sound { const char* name; int index; float gain; };

class Scene
{
public:
    float W = 0.f, H = 0.f, k = 1.f, fit = 1.f; // the window, and the two rulers
    float sw = 1598.f, sh = 838.f, dw = 1598.f, dh = 838.f; // how large it is on each
    float time = 0.f, intro = 0.f, torn = .6f, hue = 0.f;
    bool playing = false, calm = false;

    // The clock and its hand.
    float coX = 1378.f, coY = 586.f;
    static constexpr float coR = 172.f;
    Spring wind{0.f, 7.5f, .82f}, out{0.f, 9.5f, .78f}, stopped{0.f, 6.f, 1.f}, wide{0.f, 5.f, .62f}, close{0.f, 9.f, 1.f};
    bool blade = false, broke = false, roll = true;
    float aim = -.66f, spin = 0.f;
    std::array<Tool, TOOLS> tools;
    std::array<Trinket, SMALL> small;
    std::array<Splinter, SLOTS> splinters;
    std::array<Slot, SLOTS> slots;
    Live hub;
    std::vector<Ribbon> ribbons;
    struct Trace { float x, y, t; };
    std::vector<Trace> trail;      // where the hand has just been, screen

    // The broken screen.
    std::vector<Shard> shards;
    std::vector<float> corners;    // eight numbers a corner
    std::vector<float> table;      // four rows, one piece a column
    bool newGlass = false, newWay = false;
    std::vector<float> way;        // four numbers a place: how far from the tear, how far along
    int wayW = 0, wayH = 0;
    std::vector<Pop> pops;
    std::vector<Cut> cuts;
    std::vector<Point> stroke;     // the one you are making, screen
    float grow = 0.f, edge = 0.f, burst = 0.f, flash = 0.f, jolt = 0.f, shakeX = 0.f, shakeY = 0.f, rush = 0.f;
    float brokenAt = -99.f, crackAt = -99.f;
    int strokes = 0;               // how far the cracks have run
    Point me{799.f, 470.f}, hole{799.f, 400.f}; // you, and where the flight comes from: screen
    float body = 1.f;

    // The flight. It ends when the place at its end is there.
    struct Flight
    {
        bool on = false, open = false, leaving = false;
        float t = 0.f, d = 1.f, from = 0.f, last = 0.f, speed = 0.f, age = 0.f;
    } flight;
    float Z = 0.f;                 // where between the moments
    std::array<int, 64> ages{};
    int agesTo = 0;

    float lookX = 0.f, lookY = 0.f; // how far what is close moves against what is not, screen
    float sx = 0.f, sy = 0.f, hx = 0.f, hy = 0.f; // the pointer on both rulers
    float speedX = 0.f, speedY = 0.f;
    Hit hot, soon;
    float named = -1.f;            // the names stay until then, for the keyboard
    std::vector<Sound> sounds;     // to be played, emptied by whoever plays them
    enum class News { None, Stopped, First, Second, Broken, Healed };
    News said = News::None;
    int news = 0;

    bool ready() const { return !table.empty(); }
    bool busy() const { return flight.on || intro < 1.f; }
    bool loose() const { return broke || (burst > 0.f && burst < 1.f) || time - crackAt < 3.f || shardsMove_; }
    // The last picture stays: time stands still, or you have left and are not there yet.
    bool holds() const { return flight.on ? flight.leaving && flight.open : stopped.to > .5f && stopped.x > .97f; }
    int openCuts() const { return int(std::count_if(cuts.begin(), cuts.end(), [](const Cut& c) { return !c.dead; })); }
    float torn_() const { return torn / .6f; }

    Seat spot(float s) const
    {
        const float t = s / 8.f, a = HALF * .5f - t * TURN, e = std::exp(-.5978f * t);
        if (s < 0.f) return {coX + s * 150.f, coY + coR * (1.f - .01f * s), 1.f - s * .06f, HALF * .5f};
        return {coX + std::cos(a) * coR * e, coY + std::sin(a) * coR * e, e, a};
    }
    // A place of the mockup's tear on this window: the side stretches down, the bottom along.
    Point side(float x, float y) const { return {x, blend(96.f, dh - 148.f, (y - 96.f) / 594.f)}; }
    Point bottom(float x, float y) const { return {x < 1112.f ? blend(134.f, coX - 266.f, (x - 134.f) / 978.f) : coX + x - 1378.f, dh - 838.f + y}; }

    void build(float width, float height, float scale)
    {
        W = width; H = height; k = scale;
        fit = std::max(.2f, std::min(W / 1598.f, H / 838.f));
        sw = W / fit; sh = H / fit; dw = W / k; dh = H / k;
        coX = dw - 220.f; coY = dh - 252.f;
        me = {sw * .5f, sh * .561f}; hole = {sw * .5f, sh * .477f}; body = 1.f;
        for (int i = 0; i < TOOLS; ++i) { tools[size_t(i)].thing = ON_CLOCK[size_t(i)]; tools[size_t(i)].seed = float(i) * 1.9f + .4f; }
        const float middle = side(35.f, 372.f).y;
        for (int i = 0; i < SMALL; ++i) { Trinket& t = small[size_t(i)]; t.thing = Thing(BELL + i); t.x = 35.f; t.y = middle + float(i - 2) * 52.f; t.seed = float(i) * 3.1f; }
        static constexpr float seats[SLOTS][3] = {{1112, 768, 172}, {948, 776, 152}, {806, 780, 134}, {682, 783, 118}, {573, 785, 104}};
        const float across = hold((coX - 400.f) / 978.f, .45f, 1.25f);
        for (int i = 0; i < SLOTS; ++i)
        {
            Splinter& g = splinters[size_t(i)];
            const Point p = bottom(seats[i][0], seats[i][1]);
            g.x.snap(p.x); g.w.snap(seats[i][2] * across); g.seatY = g.y = p.y; g.seed = float(i) * 2.7f + 1.3f;
        }
        static constexpr Ribbon hang[10] = {{-34, 706, 230, 4, -.62f, false, 1}, {-32, 336, 180, 1, .30f, false, 1.1f}, {-30, 168, 170, 3, .52f, false, .9f},
            {300, 850, 210, 1, -.52f, false, 1}, {884, 856, 200, 4, -.50f, true, 1}, {1236, 640, 190, 3, -2.86f, false, 1.1f}, {1300, 428, 210, 0, -2.34f, false, 1},
            {1500, 424, 190, 4, -1.32f, false, 1}, {1590, 560, 170, 1, -1.75f, false, 1}, {1602, 806, 200, 0, -1.95f, false, .9f}};
        ribbons.assign(hang, hang + 10);
        for (int i = 0; i < 10; ++i)
        {
            Ribbon& r = ribbons[size_t(i)];
            const Point p = i < 3 ? side(r.x, r.y) : i < 5 ? bottom(r.x, r.y) : Point{coX + r.x - 1378.f, coY + r.y - 586.f};
            r.x = p.x; r.y = p.y;
        }
        layWay();
        breakUp();
        cuts.clear(); pops.clear(); stroke.clear(); trail.clear();
    }

    // Everything begins: a clear morning, it stops, three blows, and it bursts.
    void begin()
    {
        playing = true; intro = 0.f; broke = blade = false; roll = true;
        grow = edge = burst = flash = jolt = rush = Z = 0.f; strokes = 0; brokenAt = crackAt = -99.f; time = 0.f;
        flight = Flight();
        for (Spring* s : {&stopped, &wide, &out, &close}) s->snap(0.f);
        wind.snap(-30.f); lastTick_ = -30.f; next_ = 6.f;
        cuts.clear(); pops.clear(); stroke.clear(); trail.clear(); grab_ = Grab(); press_ = Press();
        for (Shard& p : shards) { p.b = p.bv = p.flash = p.crack = p.px = p.py = p.kick = 0.f; p.age = 0; }
        for (Splinter& g : splinters) { g.on = g.flash = 0.f; g.lit.snap(0.f); }
        hot = soon = Hit();
        write();
    }
    // Straight to the end of that, for whoever does not want to wait.
    void finish()
    {
        intro = 1.f; grow = edge = 1.f; burst = flash = rush = Z = 0.f; flight = Flight(); stopped.to = 0.f; roll = landing_ = false; settle_ = 0.f;
        wind.w = 7.5f; wind.z = .82f; wind.snap(0.f); lastTick_ = 0.f; crackAt = -99.f;
        for (Splinter& g : splinters) g.on = 1.f;
        for (Shard& p : shards) { p.b = p.bv = p.flash = p.crack = 0.f; p.age = 0; }
    }

    void step(float dt, const Input& in);

    // ------------------------------------------------------------ what you do
    Hit what(float x, float y) const;
    void take()
    {
        if (blade || broke || busy()) return;
        blade = true; stopped.to = 1.f; stopped.w = 9.f; hub.k = 1.f; jolt = std::max(jolt, .3f);
        cue("take"); tell(News::Stopped);
    }
    void put()
    {
        if (!blade && cuts.empty()) return;
        blade = false; stroke.clear(); stopped.to = 0.f; stopped.w = 6.f; hub.k = 1.f;
        for (Cut& c : cuts) heal(c);
        cue("put"); tell(News::Healed);
    }
    void windBy(int d) { wind.w = 9.f; wind.to = round_(wind.to) + float(d); }
    // Something was clicked: it jumps, rings and closes up.
    static void struck(Live& m, float spin) { m.k = 1.f; m.size.v -= 5.f; m.turn.v += spin; m.broken.v += 15.f; }
    // Where the name of a tool goes: on the outside, like the hours do.
    Point nameAt(const Tool& t) const
    {
        const Seat& p = t.seat;
        const float ux = std::cos(p.a), uy = std::sin(p.a), o = 40.f * p.k + 7.f, all = t.wide + 16.f;
        if (ux > .55f && p.x + 40.f * p.k + all > dw) return {std::min(p.x, dw - all * .5f + 4.f), p.y + 38.f * p.k + 13.f};
        return {p.x + ux * (o + t.wide * .5f * std::abs(ux)), p.y + uy * (o + 12.5f * std::abs(uy))};
    }
    // The tool comes to the outer turn, as the keyboard needs it there.
    void bring(int tool)
    {
        const float s = tools[size_t(tool)].s;
        if (s < -.4f || s > float(SHOWN) - .6f) windBy(int(round_(s < 0.f ? s : s - float(SHOWN) + 1.f)));
    }
    void turn(int cut, int d)
    {
        for (Cut& c : cuts) if (c.id == cut && !c.dead)
        {
            c.before = c.slot; c.slot = (c.slot + d + SLOTS) % SLOTS;
            c.turned.x = c.turned.v = 0.f; c.turned.to = 1.f; c.open.v += 1.6f;
            cue("turn", 0, .9f);
        }
    }
    void breakNow()
    {
        if (broke || busy()) return;
        breakUp();
        broke = true; brokenAt = time + .06f; crackAt = time; strokes = 3; stopped.to = 1.f; stopped.w = 14.f; hub.k = 1.f; jolt = 1.f; flash = .35f;
        for (Ribbon& r : ribbons) r.push = 1.f;
        for (Cut& c : cuts) heal(c);
        cue("break"); tell(News::Broken);
    }
    void mend()
    {
        if (!broke || flight.on) return;
        broke = blade = false; hub.k = .7f;
        if (calm) { stopped.to = 0.f; burst = 0.f; return; }
        for (Shard& p : shards) if (p.away <= 74.f) p.will = 0;
        fly(-6.f, 2.7f);
        cue("mend");
    }
    // You leave for some other place. Until arrived() the flight goes on.
    void leave()
    {
        if (flight.on && flight.leaving) return;
        if (calm) { finish(); blade = broke = false; cuts.clear(); stroke.clear(); pops.clear(); return; }
        if (!broke) { breakUp(); for (Shard& p : shards) p.will = 0; }
        else for (Shard& p : shards) if (p.away <= 74.f) p.will = 0;
        for (Cut& c : cuts) { c.dead = true; c.open.snap(0.f); }
        cuts.clear(); stroke.clear(); pops.clear();
        if (intro < 1.f) finish();
        blade = broke = false; hot = soon = Hit(); grab_ = Grab(); press_ = Press();
        stopped.to = 1.f; stopped.w = 14.f;
        flight = Flight();
        flight.on = flight.open = flight.leaving = true; flight.speed = 4.4f;
        Z = 0.f; agesTo = 0; crackAt = -99.f;
        if (!calm) { burst = .001f; flash = jolt = 1.f; }
        for (Ribbon& r : ribbons) r.push = 1.f;
        cue("smash");
    }
    // The other place is there. there false: you never left.
    void arrived(bool there)
    {
        if (!flight.on || !flight.open || landing_) return;
        landing_ = true;
        if (there) splinters[0].flash = 1.f;
    }
    // Another place went into the tear, next to the clock: the others move on.
    void push()
    {
        for (int i = SLOTS - 1; i > 0; --i) { splinters[size_t(i)].x.x = splinters[size_t(i - 1)].x.to; splinters[size_t(i)].w.x = splinters[size_t(i - 1)].w.to; }
        splinters[0].flash = 1.f; splinters[0].x.x = dw * .5f; splinters[0].w.x = 30.f;
    }
    // A hole opens somewhere, it is another time in there, and it closes again.
    void pop(float x, float y, float r, int age)
    {
        if (calm || pops.size() > 5) return;
        Pop p{x, y, r, 0.f, 1.3f + chance_() * 1.3f, age, Spring(0.f, 13.f, .42f)};
        pops.push_back(p);
        cue("slip", int(chance_() * 4.f), .5f + .004f * r);
    }
    void peek(int slot) { if (!busy() && !broke) pop(me.x, me.y - 60.f * body, 150.f * body, slots[size_t(slot)].age); }

    // The pointer, units of the interface. down(): true when what follows belongs to it.
    // covered: a window lies there, so nothing behind it is meant.
    bool down(float x, float y, bool covered = false)
    {
        if (busy()) return false;
        point(x, y);
        const Hit h = covered ? Hit() : what(x, y);
        press_ = {true, h, sx, sy};
        if (h.on == On::Coil || h.on == On::Tool) grab_ = {true, false, angle(), 0.f, wind.to, hx, hy};
        return h.on != On::None || blade;
    }
    void move(float x, float y)
    {
        point(x, y);
        if (grab_.on)
        {
            if (!grab_.moved && length(hx - grab_.x, hy - grab_.y) < 8.f) return;
            if (!grab_.moved) { grab_.moved = true; cue("lift"); }
            const float a = angle();
            grab_.turned += around(a - grab_.a); grab_.a = a;
            wind.to = grab_.base + grab_.turned / (HALF * .25f); wind.w = 16.f;
            return;
        }
        if (!stroke.empty())
        {
            if (length(sx - stroke.back().x, sy - stroke.back().y) > 6.f && strokeLong_ < 2200.f)
            {
                strokeLong_ += length(sx - stroke.back().x, sy - stroke.back().y);
                stroke.push_back({sx, sy});
            }
            return;
        }
        if (blade && !broke && press_.on && length(sx - press_.x, sy - press_.y) > 12.f)
        {
            stroke = {{press_.x, press_.y}, {sx, sy}};
            strokeLong_ = length(sx - press_.x, sy - press_.y); press_.on = false; hot = Hit();
            cue("swing", 0, .9f);
        }
    }
    Act up(float x, float y)
    {
        point(x, y);
        if (grab_.on)
        {
            const bool moved = grab_.moved;
            grab_ = Grab(); wind.w = 8.f;
            if (moved) { wind.to = round_(wind.to); press_.on = false; cue("lock", 0, .8f); return {Act::Wound, Hit()}; }
        }
        if (!stroke.empty()) { if (length(sx - stroke.back().x, sy - stroke.back().y) > 2.f) stroke.push_back({sx, sy}); return {Act::Stroke, Hit()}; }
        const Press p = press_;
        press_.on = false;
        if (!p.on || p.at.on == On::None || what(x, y) != p.at) return {};
        return {Act::Click, p.at};
    }
    void letGo() { if (grab_.on) wind.to = round_(wind.to); grab_ = Grab(); press_ = Press(); stroke.clear(); }
    // The end of a stroke. spent: how much of it went through windows, 0 to 1. The third cut breaks everything.
    void slash(float spent)
    {
        const std::vector<Point> way_ = std::move(stroke);
        stroke.clear();
        const float l = longOf(way_);
        if (l < 70.f || !blade || broke || spent > .45f) return;
        const int open = openCuts();
        Cut c = cutAlong(way_, l);
        cue("slash", std::min(2, open));
        if (open >= 2) { cuts.push_back(c); breakIn_ = .16f; return; }
        cue("rip", 0, .9f);
        jolt = std::max(jolt, .4f);
        cuts.push_back(c);
        tell(open ? News::Second : News::First);
    }
    void closeCut(int id) { if (Cut* c = find(id)) { heal(*c); cue("slip", id & 3, .8f); } }
    Cut* find(int id) { for (Cut& c : cuts) if (c.id == id && !c.dead) return &c; return nullptr; }

    // ------------------------------------------------------------ for whoever draws it
    // How far each of these has come.
    float bar() const { return calm ? (intro >= 1.f ? 1.f : 0.f) : hold((intro * LONG - 6.2f) / .75f); }
    // Which times the flight goes through: the first of them, and twenty from there.
    int agesFrom(std::array<int, 20>& to) const
    {
        const int first = int(std::floor(Z));
        for (int i = 0; i < 20; ++i) to[size_t(i)] = !flight.open && first + i >= int(flight.last) ? 0 : ages[size_t((first + i) & 63)];
        return first;
    }
    int last() const { return !flight.on ? 0 : flight.open ? 1000000 : int(flight.last); }
    Point seatOf(int slot) const
    {
        static constexpr float at[SLOTS][2] = {{262, 236}, {800, 128}, {1215, 214}, {300, 560}, {1050, 520}};
        return {at[slot][0] * sw / 1598.f, at[slot][1] * sh / 838.f};
    }

    static constexpr float LONG = 8.6f; // of its beginning, in seconds
private:
    struct Grab { bool on = false, moved = false; float a = 0.f, turned = 0.f, base = 0.f, x = 0.f, y = 0.f; } grab_;
    struct Press { bool on = false; Hit at; float x = 0.f, y = 0.f; } press_;
    Chance chance_{771u};
    float strokeLong_ = 0.f, lastTick_ = 0.f, next_ = 6.f, breakIn_ = 0.f, lastX_ = 0.f, lastY_ = 0.f, settle_ = 0.f, humAt_ = 0.f;
    int ids_ = 0;
    bool landing_ = false, shardsMove_ = false, stood_ = false;

    void cue(const char* name, int index = 0, float gain = 1.f) { sounds.push_back({name, index, gain}); }
    void tell(News n) { said = n; ++news; }
    void point(float x, float y) { sx = x / fit; sy = y / fit; hx = x / k; hy = y / k; }
    float angle() const { return std::atan2(hy - coY, hx - coX); }
    static float longOf(const std::vector<Point>& p) { float l = 0.f; for (size_t i = 1; i < p.size(); ++i) l += between(p[i], p[i - 1]); return l; }
    void heal(Cut& c) { if (c.dead) return; c.dead = true; c.open.to = -.08f; c.open.w = 13.f; c.open.z = 1.f; }
    float fromMe(float x, float y) const { return length((x - me.x) * .92f, y - hold(y, me.y - 98.f * body, me.y + 140.f * body)) / body; }

    Cut cutAlong(const std::vector<Point>& p, float l)
    {
        Cut c;
        c.id = ++ids_;
        c.n = int(hold(round_(l / 44.f), 4.f, float(KNOTS)));
        lay(p, l, c.n, c.path);
        c.wide = hold(l * .155f, 24.f, 96.f); c.seed = chance_() * 9.f;
        // One you are not looking into already, the newest first.
        for (int i = 0; i < SLOTS; ++i)
            if (std::none_of(cuts.begin(), cuts.end(), [i](const Cut& o) { return !o.dead && o.slot == i; })) { c.slot = i; break; }
        c.before = c.slot;
        c.open.to = 1.f;
        return c;
    }
public:
    // As many places along a line, equally far apart.
    static void lay(const std::vector<Point>& p, float l, int n, std::array<float, KNOTS * 4>& to)
    {
        size_t i = 1;
        float gone = 0.f, part = p.size() > 1 ? between(p[1], p[0]) : 0.f;
        for (int j = 0; j < n; ++j)
        {
            const float d = l * float(j) / float(n - 1);
            while (i + 1 < p.size() && gone + part < d) { gone += part; ++i; part = between(p[i], p[i - 1]); }
            const float t = hold((d - gone) / std::max(part, .001f));
            float* q = &to[size_t(j) * 4];
            q[0] = blend(p[i - 1].x, p[i].x, t); q[1] = blend(p[i - 1].y, p[i].y, t); q[2] = float(j) / float(n - 1); q[3] = 0.f;
        }
    }
private:
    static float toCut(const Cut& c, float x, float y)
    {
        float best = 1e9f;
        for (int i = 0; i + 1 < c.n; ++i)
        {
            const float *a = &c.path[size_t(i) * 4], *b = a + 4, dx = b[0] - a[0], dy = b[1] - a[1];
            const float h = hold(((x - a[0]) * dx + (y - a[1]) * dy) / std::max(dx * dx + dy * dy, .01f)), t = (float(i) + h) / float(c.n - 1);
            best = std::min(best, length(x - a[0] - dx * h, y - a[1] - dy * h) - c.wide * c.open.x * std::pow(std::max(std::sin(HALF * t), 0.f), .6f));
        }
        return best;
    }

    void layWay();
    void breakUp();
    void fly(float from, float seconds)
    {
        burst = .001f; flash = jolt = 1.f; crackAt = -99.f;
        flight = Flight();
        flight.on = true; flight.from = from; flight.d = seconds; flight.last = 0.f;
        Z = from; agesTo = int(from);
        ageUp(0);
        for (Ribbon& r : ribbons) r.push = 1.f;
    }
    // Every second one is a moment you were in, the others this place in another age.
    void ageUp(int to)
    {
        static constexpr int others[5] = {-1, -2, -3, 1, 2};
        std::array<int, SLOTS> kept{};
        int count = 0;
        for (const Slot& s : slots) if (s.age >= 10) kept[size_t(count++)] = s.age;
        for (; agesTo < to; ++agesTo)
        {
            const int before = ages[size_t((agesTo - 1) & 63)];
            int a = before;
            for (int i = 0; i < 12 && a == before; ++i)
                a = (count > 1 || (count && before < 10)) && ((agesTo & 1) || landing_) ? kept[size_t(chance_() * float(count)) % size_t(count)] : others[size_t(chance_() * 5.f) % 5];
            ages[size_t(agesTo & 63)] = a;
        }
    }
    void arrive(float dt);
    void flying(float dt);
    void pieces(float dt);
    void write();
    void share();
    void popping(float dt);
    void alive(Live& m, bool on, bool next, float dt);
    void seat();
};

// ---------------------------------------------------------------- the way of the tear
inline void Scene::layWay()
{
    static constexpr float knots[19][3] = {{24, 96, 2}, {27, 150, 9}, {32, 250, 17}, {35, 380, 21}, {37, 500, 21}, {46, 600, 19}, {74, 690, 18},
        {134, 748, 17}, {230, 778, 19}, {350, 790, 22}, {470, 789, 27}, {573, 786, 31}, {682, 784, 35}, {806, 781, 38}, {948, 778, 41},
        {1112, 770, 42}, {1240, 756, 38}, {1312, 755, 34}, {1378, 758, 31}};
    struct Knot { float x, y, w; };
    std::vector<Knot> at, line;
    for (const auto& q : knots) { const Point p = q[0] < 100.f ? side(q[0], q[1]) : bottom(q[0], q[1]); at.push_back({p.x, p.y, q[2]}); }
    const int n = int(at.size());
    const auto knot = [&](int i) { return at[size_t(std::clamp(i, 0, n - 1))]; };
    for (int i = 0; i + 1 < n; ++i)
        for (int j = 0; j < 4; ++j)
        {
            const float t = float(j) / 4.f;
            const Knot a = knot(i - 1), b = knot(i), c = knot(i + 1), d = knot(i + 2);
            const auto bend = [t](float a, float b, float c, float d)
            { return .5f * (2.f * b + (c - a) * t + (2.f * a - 5.f * b + 4.f * c - d) * t * t + (3.f * b - a - 3.f * c + d) * t * t * t); };
            line.push_back({bend(a.x, b.x, c.x, d.x), bend(a.y, b.y, c.y, d.y), bend(a.w, b.w, c.w, d.w)});
        }
    line.push_back(at.back());
    std::vector<float> gone{0.f};
    for (size_t i = 1; i < line.size(); ++i) gone.push_back(gone.back() + length(line[i].x - line[i - 1].x, line[i].y - line[i - 1].y));
    const float all = std::max(1.f, gone.back());
    wayW = 400; wayH = std::clamp(int(400.f * dh / dw), 80, 400);
    way.assign(size_t(wayW) * size_t(wayH) * 4, 0.f);
    for (int y = 0; y < wayH; ++y)
        for (int x = 0; x < wayW; ++x)
        {
            const float X = (float(x) + .5f) / float(wayW) * dw, Y = (float(y) + .5f) / float(wayH) * dh;
            float best = 400.f, along = 0.f;
            // Nothing of it is drawn further away than this.
            if (X < 260.f || Y > dh - 278.f)
                for (size_t i = 0; i + 1 < line.size(); ++i)
                {
                    const Knot &p = line[i], &r = line[i + 1];
                    const float ax = r.x - p.x, ay = r.y - p.y, t = hold(((X - p.x) * ax + (Y - p.y) * ay) / std::max(ax * ax + ay * ay, .001f));
                    const float d = length(X - p.x - ax * t, Y - p.y - ay * t) - blend(p.w, r.w, t);
                    if (d < best) { best = d; along = blend(gone[i], gone[i + 1], t) / all; }
                }
            float* o = &way[(size_t(y) * size_t(wayW) + size_t(x)) * 4];
            o[0] = best; o[1] = along;
        }
    newWay = true;
}

// ---------------------------------------------------------------- the screen in pieces
// It is struck behind whoever stands there: long splinters, all pointing at the blow.
inline void Scene::breakUp()
{
    Chance r(4177u);
    std::vector<Shape> list{{{-30.f, -30.f}, {sw + 30.f, -30.f}, {sw + 30.f, sh + 30.f}, {-30.f, sh + 30.f}}}, next;
    Shape a, b;
    for (int i = 0; i < 9; ++i)
    {
        const float an = (float(i) + .15f + .7f * r()) / 9.f * HALF, nx = -std::sin(an), ny = std::cos(an), d = me.x * nx + me.y * ny;
        next.clear();
        for (Shape& p : list)
        {
            if (!halves(p, {nx, ny}, d, r, 10.f, a, b)) { next.push_back(std::move(p)); continue; }
            for (Shape* q : {&a, &b}) if (areaOf(*q) > 40.f) next.push_back(*q);
        }
        list.swap(next);
    }
    struct Todo { Shape p; int n; };
    std::vector<Todo> todo;
    for (Shape& p : list) todo.push_back({std::move(p), 3});
    list.clear();
    while (!todo.empty())
    {
        Todo t = std::move(todo.back());
        todo.pop_back();
        const Point c = middleOf(t.p);
        float low = 1e9f, high = 0.f;
        for (const Point& q : t.p) { const float d = between(q, me); low = std::min(low, d); high = std::max(high, d); }
        if (t.n <= 0 || high - low < 90.f || areaOf(t.p) < 2600.f) { list.push_back(std::move(t.p)); continue; }
        const float d = low + (high - low) * (.36f + .28f * r()), way_ = std::atan2(c.y - me.y, c.x - me.x), an = way_ + (r() - .5f) * .9f;
        const float nx = std::cos(an), ny = std::sin(an);
        if (halves(t.p, {nx, ny}, (me.x + std::cos(way_) * d) * nx + (me.y + std::sin(way_) * d) * ny, r, 10.f, a, b))
        { todo.push_back({a, t.n - 1}); todo.push_back({b, t.n - 1}); }
        else list.push_back(std::move(t.p));
    }
    std::vector<Shape> done;
    for (Shape& p : list) shatter(std::move(p), [this](Point q) { return 7200.f + std::min(26000.f, fromMe(q.x, q.y) * 44.f); }, r, .9f, 9.f, done);
    done.erase(std::remove_if(done.begin(), done.end(), [](const Shape& p) { return areaOf(p) <= 60.f; }), done.end());

    shards.assign(done.size(), Shard());
    corners.clear();
    table.assign(done.size() * 16, 0.f);
    for (size_t i = 0; i < done.size(); ++i)
    {
        const Shape& p = done[i];
        Shard& s = shards[i];
        s.c = middleOf(p);
        for (size_t j = 0; j < p.size(); ++j)
        {
            const Point u = p[j], v = p[(j + 1) % p.size()];
            float nx = v.y - u.y, ny = u.x - v.x;
            const float l = length(nx, ny);
            if (l < .01f) continue;
            nx /= l; ny /= l;
            float h = (u.x - s.c.x) * nx + (u.y - s.c.y) * ny;
            if (h < 0.f) { nx = -nx; ny = -ny; h = -h; }
            for (const float n : {s.c.x, s.c.y, h, float(i), nx, ny, h, 1.f, u.x, u.y, 0.f, float(i), nx, ny, h, 0.f, v.x, v.y, 0.f, float(i), nx, ny, h, 0.f}) corners.push_back(n);
        }
        s.d = between(s.c, me); s.away = fromMe(s.c.x, s.c.y); s.me = ramp(s.away, 60.f, 260.f);
        const float d = std::max(s.d, 1.f);
        s.dir = {(s.c.x - me.x) / d, (s.c.y - me.y) / d};
        for (float& n : s.r) n = r();
        s.hue = r();
        // Every moment gets its own side of the broken screen.
        float best = 1e9f;
        for (int j = 0; j < SLOTS; ++j)
        {
            const Point at = seatOf(j);
            const float far_ = length(s.c.x + (s.r[0] - .5f) * 70.f - at.x, s.c.y + (s.r[1] - .5f) * 70.f - at.y * 1.1f);
            if (far_ < best) { best = far_; s.side = j; }
        }
    }
    share();
    newGlass = true;
}
inline void Scene::write()
{
    std::fill(table.begin(), table.end(), 0.f);
    const size_t n = shards.size();
    for (size_t i = 0; i < n; ++i) { table[(n + i) * 4 + 3] = 1.f; table[(3 * n + i) * 4] = shards[i].c.x; table[(3 * n + i) * 4 + 1] = shards[i].c.y; }
}
inline void Scene::pieces(float dt)
{
    const float amount = torn_(), bu = burst, ck = time - crackAt, reach = strokes == 1 ? 230.f : strokes == 2 ? 520.f : strokes ? 1600.f : 0.f;
    const float before = strokes == 2 ? 230.f : strokes > 2 ? 520.f : 0.f;
    const size_t n = shards.size();
    shardsMove_ = false;
    for (size_t i = 0; i < n; ++i)
    {
        Shard& p = shards[i];
        float to = 0.f, crack = 0.f;
        int age = 0;
        if (bu > 0.f || (broke && time - brokenAt > p.d / 1900.f + p.r[1] * .08f && p.away > 74.f))
        {
            to = (.34f + .62f * p.r[2]) * blend(.16f, 1.f, p.me) * hold(amount, .5f, 1.5f);
            age = p.will;
            if (broke && hot.on == On::Side && hot.i == p.side && p.away > 74.f) p.flash = std::max(p.flash, .34f);
        }
        if (calm) { p.b = std::min(to, .5f); p.bv = p.flash = p.kick = 0.f; p.age = age; }
        else
        {
            if (age != p.age) { p.age = age; p.flash = .8f; p.kick = 1.f; p.bv += 2.2f; }
            const float w = to > p.b ? 10.f : 12.f, z = to > p.b ? .46f : .72f;
            const int steps = std::max(2, int(std::ceil(dt * 120.f)));
            for (int j = 0; j < steps; ++j) { const float h = dt / float(steps); p.bv += (w * w * (to - p.b) - 2.f * z * w * p.bv) * h; p.b += p.bv * h; }
            if (to == 0.f && std::abs(p.b) < .004f && std::abs(p.bv) < .05f) p.b = p.bv = 0.f;
        }
        p.flash = std::max(0.f, p.flash - dt * (p.flash > .5f ? 5.f : 2.4f));
        p.kick = std::max(0.f, p.kick - dt * 2.6f);
        // They make way for your hand.
        const float b = std::max(0.f, p.b), loose_ = broke ? b : 0.f, dx = p.c.x + p.px - sx, dy = p.c.y + p.py - sy, dd = length(dx, dy) + 1.f;
        const float f = loose_ > .1f ? std::exp(-dd * dd / 12000.f) * 26.f * loose_ : 0.f, e = 1.f - std::exp(-dt * 7.f);
        p.px += (dx / dd * f - p.px) * e; p.py += (dy / dd * f - p.py) * e;
        const float t = calm ? p.r[0] * 9.f : time * (.35f + .3f * p.r[3]) + p.r[0] * 9.f, amp = b * std::min(1.3f, amount);
        float x = p.px + p.dir.x * (30.f + 76.f * p.r[2]) * amp + std::sin(t) * 7.f * amp;
        float y = p.py + p.dir.y * (20.f + 52.f * p.r[3]) * amp + std::cos(t * .8f) * 7.f * amp;
        float z = (16.f + 150.f * p.r[2] * p.me) * amp + p.kick * 18.f, turn_ = (p.r[0] - .5f) * .30f * amp + std::sin(t * .7f) * .03f * amp;
        float tx = ((p.r[1] - .5f) * .56f + std::sin(t * .9f) * .10f) * amp + p.kick * (p.r[0] - .5f) * .5f;
        float ty = ((p.r[3] - .5f) * .56f + std::cos(t * .6f) * .10f) * amp + p.kick * (p.r[1] - .5f) * .5f;
        // And then they come past us.
        if (bu > 0.f)
        {
            const float q = std::max(0.f, bu * 1.25f - .25f * p.r[1]), h = q * q;
            x += p.dir.x * h * (900.f + 900.f * p.r[2]); y += p.dir.y * h * (620.f + 700.f * p.r[3]) - h * 60.f; z += h * 560.f;
            turn_ += (p.r[0] - .5f) * h * 3.2f; tx += (p.r[1] - .5f) * h * 3.f; ty += (p.r[3] - .5f) * h * 3.f;
        }
        // The cracks run out from the blow, in three strokes.
        if (!calm && ck < 3.f && bu <= 0.f)
            crack = hold((before + (reach - before) * ramp(ck, 0.f, .13f) - p.d + 70.f * p.r[0]) / 90.f) * (broke ? ramp(ck, .9f, .3f) : 1.f);
        p.crack += (crack - p.crack) * (1.f - std::exp(-dt * (crack > p.crack ? 30.f : 5.f)));
        const bool on = bu < 1.f && (b > .003f || bu > 0.f || p.age != 0 || p.flash > .01f);
        shardsMove_ = shardsMove_ || on;
        float* row = &table[i * 4];
        row[0] = x + shakeX * (.3f + p.r[2]); row[1] = y + shakeY * (.3f + p.r[2]); row[2] = z; row[3] = turn_;
        row = &table[(n + i) * 4];
        row[0] = tx; row[1] = ty; row[2] = hold(b * 1.6f); row[3] = blend(1.f, .95f, hold(b * 1.4f));
        row = &table[(2 * n + i) * 4];
        row[0] = float(p.age); row[1] = 0.f; row[2] = p.flash * .8f; row[3] = p.hue;
        row = &table[(3 * n + i) * 4];
        row[0] = p.c.x; row[1] = p.c.y; row[2] = on ? 1.f : 0.f; row[3] = b > .3f || bu > 0.f ? 0.f : p.crack;
    }
}

inline void Scene::share()
{
    for (Shard& p : shards) p.will = p.away > 74.f ? slots[size_t(p.side)].age : 0;
}
inline void Scene::popping(float dt)
{
    for (size_t i = pops.size(); i-- > 0;)
    {
        Pop& p = pops[i];
        p.t += dt;
        if (p.t < p.d && (flight.on || broke)) p.t = p.d;
        p.open.to = p.t < p.d ? 1.f : -.25f;
        if (p.t > p.d) { p.open.w = 9.f; p.open.z = 1.f; }
        p.open.go(dt, false);
        if (p.t > p.d && p.open.x <= 0.f) pops.erase(pops.begin() + long(i));
    }
}

// ---------------------------------------------------------------- the flight
inline void Scene::flying(float dt)
{
    if (burst > 0.f && burst < 1.f) burst = std::min(1.f, burst + dt / .80f);
    flash = std::max(0.f, flash - dt * (flash > .4f ? 2.6f : 1.5f));
    Flight& f = flight;
    if (!f.on) { rush = std::max(0.f, rush - dt * 3.f); Z = 0.f; return; }
    f.age += dt;
    if (f.open)
    {
        // Nobody knows yet how long this takes. It keeps its speed.
        f.speed += (2.4f - f.speed) * (1.f - std::exp(-dt * 1.6f));
        Z += f.speed * dt;
        rush = ramp(f.age, 0.f, .17f);
        ageUp(int(std::floor(Z)) + 22);
        if (landing_ && f.age > 1.3f)
        {
            f.open = false; f.last = std::floor(Z) + 3.f; f.from = Z - f.last; f.t = 0.f;
            f.d = -f.from * 2.15f / f.speed;
            // What you see is another place from here on.
            flash = std::max(flash, .45f);
        }
        return;
    }
    f.t += dt / f.d;
    const float t = hold(f.t);
    Z = f.last + f.from * std::pow(1.f - t, 2.15f);
    rush = (f.leaving ? 1.f : ramp(t, 0.f, .05f)) * ramp(t, .94f, .52f);
    if (f.t < 1.f) return;
    flight = Flight();
    landing_ = false;
    burst = Z = 0.f;
    stopped.to = 0.f; stopped.w = 6.f;
    for (Shard& p : shards) { p.b = p.bv = p.flash = p.kick = p.crack = 0.f; p.age = 0; }
}

// A clear morning. It stands still. Three blows, and it bursts. Then we fly, and
// everything you need appears on the way.
inline void Scene::arrive(float dt)
{
    const float a = intro * LONG;
    intro = std::min(1.f, intro + dt / (calm ? 1.2f : LONG));
    const float t = intro * LONG;
    const auto at = [a, t](float q) { return a < q && t >= q; };
    if (calm) { finish(); return; }
    if (at(.05f)) cue("arrive");
    if (at(.95f)) { stopped.to = 1.f; stopped.w = 14.f; breakUp(); }
    static constexpr float blows[3] = {1.45f, 1.95f, 2.35f};
    for (int i = 0; i < 3; ++i) if (at(blows[i])) { strokes = i + 1; crackAt = time; jolt = .35f + .2f * float(i); flash = .10f + .06f * float(i); cue("crack", i); }
    if (at(2.80f)) { share(); fly(-13.f, 3.7f); cue("smash"); }
    // One tear, from the top, down the side, along the bottom, and then it winds itself up.
    edge = ramp(t, 5.7f, 6.95f);
    if (at(5.7f)) cue("tear");
    for (int i = 0; i < SLOTS; ++i)
    {
        Splinter& g = splinters[size_t(i)];
        const float was = g.on;
        g.on = hold((t - 6.45f - .13f * float(4 - i)) / .45f);
        if (was <= 0.f && g.on > 0.f) cue("appear", 0, .6f);
    }
    grow = hold((t - 6.85f) / .85f);
    if (at(6.2f)) cue("open", 0, .55f);
    if (at(6.85f)) { roll = true; wind.x = -21.f; wind.v = 0.f; wind.w = 3.4f; wind.z = .95f; wind.to = 0.f; lastTick_ = -21.f; cue("coil"); hub.k = 1.f; }
    if (intro >= 1.f) { wind.w = 7.5f; wind.z = .82f; settle_ = .7f; next_ = 5.f; }
}

// ---------------------------------------------------------------- every moment
// Reach for a thing and its pieces come together.
inline void Scene::alive(Live& m, bool on, bool next, float dt)
{
    if (m.lit.to > .5f && !on && !calm) m.past = 1.f;
    m.past = std::max(0.f, m.past - dt * 2.3f);
    m.lit.to = on ? 1.f : 0.f;
    m.soon.to = next && !on && !calm ? 1.f : 0.f;
    m.size.to = on ? 1.13f : 1.f;
    m.k = std::max(0.f, m.k - dt * 1.7f);
    m.wait -= dt;
    if (m.wait < 0.f) { m.wait = 2.5f + chance_() * 6.f; m.glint = .35f; }
    m.glint = std::max(0.f, m.glint - dt);
    const float rest = (.14f + .42f * torn) * .55f;
    m.broken.to = on || m.k > .5f ? 0.f : next ? rest * .4f : rest + (m.glint > 0.f ? .5f : 0.f) + (broke ? .35f : 0.f);
    for (Spring* s : {&m.lit, &m.soon, &m.size, &m.turn, &m.broken}) s->go(dt, calm);
}
inline void Scene::seat()
{
    for (int i = 0; i < TOOLS; ++i)
    {
        Tool& t = tools[size_t(i)];
        float s = float(i) - wind.x;
        if (!roll) { s = std::fmod(s + .5f, float(TOOLS)); s = (s < 0.f ? s + float(TOOLS) : s) - .5f; }
        t.s = s;
        t.seat = spot(std::min(s, 40.f));
        t.x = t.seat.x; t.y = t.seat.y - 7.f * t.lit.x;
    }
}
inline void Scene::step(float dt, const Input& in)
{
    dt = hold(dt, 0.f, .05f);
    if (dt <= 0.f || !ready()) return;
    time += dt;
    calm = in.calm; torn = in.torn; hue = in.hue;
    point(in.x, in.y);
    const float e = 1.f - std::exp(-dt * 16.f);
    speedX = blend(speedX, (sx - lastX_) / dt, e); speedY = blend(speedY, (sy - lastY_) / dt, e);
    lastX_ = sx; lastY_ = sy;

    // Where you stand. The broken screen keeps the place it broke at.
    if (!loose() && !flight.on)
    {
        const bool here = in.here && in.hereX > sw * .06f && in.hereX < sw * .94f && in.hereY > sh * .08f && in.hereY < sh * .96f;
        const Point to = here ? Point{in.hereX, in.hereY} : Point{sw * .5f, sh * .561f};
        const float big = here ? hold(in.tall / 314.f, .45f, 2.f) : 1.f, q = stood_ ? 1.f - std::exp(-dt * 5.f) : 1.f;
        me.x = blend(me.x, to.x, q); me.y = blend(me.y, to.y, q); body = blend(body, big, q);
        hole = {hold(me.x, sw * .32f, sw * .68f), hold(me.y - 70.f * body, sh * .30f, sh * .62f)};
        stood_ = true;
    }

    stopped.go(dt, calm); wind.go(dt, calm);
    out.to = blade ? 1.f : 0.f; out.go(dt, calm);
    if (playing && std::floor(wind.x + .5f) != lastTick_) { lastTick_ = std::floor(wind.x + .5f); if (intro > .8f) cue("tick", 0, .9f); }
    if (settle_ > 0.f && (settle_ -= dt) <= 0.f)
    {
        roll = false;
        wind.x = std::fmod(wind.x, 16.f); if (wind.x < 0.f) wind.x += 16.f; if (wind.x > 8.f) wind.x -= 16.f;
        wind.to = round_(wind.x); lastTick_ = std::floor(wind.x + .5f);
    }
    if (playing && intro >= 1.f && !broke && !flight.on && !grab_.on && !blade && !in.covered && !in.away && (next_ -= dt) < 0.f)
    {
        next_ = (3.f + 5.f * chance_()) * blend(3.2f, .45f, in.slips);
        // Somewhere with nothing in front of it.
        for (int i = 0; i < 8 && in.slips > .02f; ++i)
        {
            const float x = sw * (.11f + .68f * chance_()), y = sh * (.24f + .43f * chance_());
            if (fromMe(x, y) < 170.f) continue;
            const Slot& s = slots[size_t(chance_() * float(SLOTS)) % SLOTS];
            pop(x, y, 34.f + 62.f * chance_() * (.5f + torn), s.age);
            break;
        }
    }
    flying(dt);
    if (playing && intro < 1.f) arrive(dt);
    wide.to = broke ? 1.f : 0.f; wide.go(dt, calm);
    jolt = std::max(0.f, jolt - dt * 1.8f);
    const float j = calm ? 0.f : jolt * jolt * 11.f;
    shakeX = j * std::sin(time * 71.f); shakeY = j * std::cos(time * 83.f);
    for (Ribbon& r : ribbons) r.push = std::max(0.f, r.push - dt * .8f);
    // The sound of time not going on.
    if ((broke || stopped.to > .5f) && !flight.on && intro >= 1.f) { if (time > humAt_) { humAt_ = time + 2.1f; cue("still", 0, .5f); } }
    else humAt_ = 0.f;
    if (breakIn_ > 0.f && (breakIn_ -= dt) <= 0.f) breakNow();

    const float deep = calm ? 0.f : 8.f + 22.f * wide.x, q = 1.f - std::exp(-dt * 3.4f);
    lookX = blend(lookX, -hold((sx - sw * .5f) / (sw * .5f), -1.f, 1.f) * deep, q);
    lookY = blend(lookY, -hold((sy - sh * .477f) / (sh * .5f), -1.f, 1.f) * deep * .5f, q);

    seat();
    if (!grab_.on)
    {
        const bool can = playing && !busy() && stroke.empty() && !in.covered && !in.away;
        const Hit was = hot;
        hot = can ? what(in.x, in.y) : Hit();
        if (hot.on == On::None && !busy()) hot = in.focus;
        if (hot != was && hot.on != On::None && hot.on != On::Coil)
            cue("focus", hot.on == On::Tool ? hot.i % 8 : (int(hot.on) * 3 + (hot.on == On::Cut ? 0 : hot.i)) % 8, .8f);
        soon = can && length(speedX, speedY) > 170.f ? what(in.x + speedX * .17f * fit, in.y + speedY * .17f * fit) : Hit();
    }
    for (int i = 0; i < TOOLS; ++i) alive(tools[size_t(i)], hot == Hit{On::Tool, i}, soon == Hit{On::Tool, i}, dt);
    for (int i = 0; i < SMALL; ++i) alive(small[size_t(i)], hot == Hit{On::Small, i}, soon == Hit{On::Small, i}, dt);
    alive(hub, hot.on == On::Hub, soon.on == On::Hub, dt);
    close.to = playing && !busy() && stroke.empty() && (time < named || (!in.covered && length(hx - coX, hy - coY) < coR * 2.2f)) ? 1.f : 0.f;
    close.go(dt, calm);
    for (int i = 0; i < SLOTS; ++i)
    {
        Splinter& g = splinters[size_t(i)];
        g.lit.to = hot == Hit{On::Splinter, i} ? 1.f : 0.f;
        for (Spring* s : {&g.x, &g.w, &g.lit}) s->go(dt, calm);
        g.flash = std::max(0.f, g.flash - dt * 1.4f);
        const float h = g.w.x * (1.f + .95f * g.lit.x) * .6f;
        g.y = blend(g.seatY, g.seatY - 52.f - h * .22f, g.lit.x) + (calm ? 0.f : std::sin(time * .8f + g.seed) * 2.4f) - (1.f - ramp(g.on)) * 50.f;
    }
    for (size_t i = cuts.size(); i-- > 0;)
    {
        Cut& c = cuts[i];
        c.lit.to = !c.dead && hot == Hit{On::Cut, c.id} ? 1.f : 0.f;
        for (Spring* s : {&c.lit, &c.turned, &c.open}) s->go(dt, calm);
        if (c.dead && c.open.x <= .004f) cuts.erase(cuts.begin() + long(i));
    }
    // Which way the blade points: after your hand, and home again when you rest.
    const float quick = length(speedX, speedY), old = aim;
    const bool going = !stroke.empty() && quick > 90.f;
    const float to = going ? std::atan2(speedX, -speedY) : -.66f + hold(speedX / 2400.f, -.35f, .35f);
    aim = old + around(to - old) * (1.f - std::exp(-dt * (going ? 22.f : 8.f)));
    spin = (aim - old) / std::max(dt, .001f) * .05f;
    if (blade && (quick > 260.f || !stroke.empty())) trail.push_back({sx, sy, time});
    trail.erase(trail.begin(), std::find_if(trail.begin(), trail.end(), [this](const Trace& t) { return time - t.t <= .26f; }));

    if (loose()) pieces(dt);
    if (!pops.empty()) popping(dt);
}

// ---------------------------------------------------------------- what the pointer rests on
inline Hit Scene::what(float x, float y) const
{
    if (!playing || busy()) return {};
    const float a = x / k, b = y / k, u = x / fit, v = y / fit, d = length(a - coX, b - coY);
    if (d < coR * .24f) return {On::Hub, 0};
    if (d < coR * 1.9f)
    {
        int best = -1;
        float least = 1.f;
        for (int i = 0; i < TOOLS; ++i)
        {
            const Tool& t = tools[size_t(i)];
            if (t.s < -.4f || t.s > 15.4f) continue;
            const float e = length(a - t.x, b - t.y) / (46.f * t.seat.k + 3.f);
            if (e < least) { least = e; best = i; }
            // Its name counts too.
            if (t.s < SHOWN - .4f && close.x > .6f)
            {
                const Point p = nameAt(t);
                if (std::abs(a - p.x) < t.wide * .5f && std::abs(b - p.y) < 12.5f) return {On::Tool, i};
            }
        }
        if (best >= 0) return {On::Tool, best};
    }
    for (int i = 0; i < SMALL; ++i) if (length(a - small[size_t(i)].x, b - small[size_t(i)].y) < 26.f) return {On::Small, i};
    for (int i = 0; i < SLOTS; ++i)
    {
        const Splinter& g = splinters[size_t(i)];
        const float w = g.w.x * (1.f + .95f * g.lit.x);
        if (g.on >= 1.f && std::abs(a - g.x.x) < w * .46f && std::abs(b - g.y) < w * .3f) return {On::Splinter, i};
    }
    for (auto c = cuts.rbegin(); c != cuts.rend(); ++c) if (!c->dead && toCut(*c, u, v) < 9.f) return {On::Cut, c->id};
    if (d < coR * 1.36f) return {On::Coil, 0};
    if (broke && time - brokenAt > .6f)
    {
        float least = 150.f;
        int side_ = -1;
        for (const Shard& p : shards)
        {
            if (p.away <= 74.f) continue;
            const float e = length(u - p.c.x - p.dir.x * 60.f * p.b, v - p.c.y - p.dir.y * 40.f * p.b);
            if (e < least) { least = e; side_ = p.side; }
        }
        if (side_ >= 0) return {On::Side, side_};
    }
    return {};
}

} // namespace AeloParadox
