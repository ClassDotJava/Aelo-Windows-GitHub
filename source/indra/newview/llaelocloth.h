/** How worn cloth hangs, folds, swings and catches the wind, in metres. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelohair.h"

// A skirt, the lower half of a dress or the tails of a coat move as one net
// laid round the body: columns from the waist down, joined side to side. It is
// always drawn back to where the cloth was fitted, so a wearer who stands
// straight on a calm day sees exactly what they fitted. No viewer or graphics
// dependencies.
namespace AeloCloth
{
using AeloHair::Air;
using AeloHair::Ball;
using AeloHair::Frame;
using AeloHair::Grab;
using AeloHair::Moved;
using AeloHair::Vec;
using AeloHair::cross;
using AeloHair::dot;
using AeloHair::length;
using AeloHair::mix;
using AeloHair::smooth;
using AeloHair::unit;
using AeloHair::whole;

constexpr int levels = AeloHair::nodes;  // from the waist to the hem
constexpr int around = 32;               // columns
constexpr int nets = around * levels;
constexpr float usualRate = 90.f;

enum class Fabric { Silk, Cotton, Denim, Leather, Knit };
constexpr int fabrics = 5;

// The parts of a garment that can be set apart from each other.
enum Area { Tails, Body, Sleeves, Hood, Strings, Legs };
constexpr int areas = 6;
constexpr float usualArea = 50.f;        // as it was made. 0 holds still, 100 loosens close parts too
// A dab of the brush, where the cloth was when the wearer stood straight.
struct Spot
{
    Vec at;
    float size = .08f;                   // metres
    float much = 0.f;                    // -1 holds still, 1 lets go, 0 takes earlier paint off
    bool operator==(const Spot& b) const { return at.x == b.at.x && at.y == b.at.y && at.z == b.at.z && size == b.size && much == b.much; }
};
constexpr std::size_t mostSpots = 160;

struct Settings
{
    int fabric = -1;                     // -1: what Aelo found
    float line = 0.f;                    // per cent of its height that stays still at the top
    float weight = 40.f, stiff = 40.f, settle = 40.f, wind = 45.f; // per cent
    float amount = 70.f;                 // per cent: how far it may go
    float off = 0.f;                     // centimetres further from the body than it was fitted
    std::array<float, areas> areas{{usualArea, usualArea, usualArea, usualArea, usualArea, usualArea}}; // per cent
    std::vector<Spot> paint;             // the last dab wins
    float flow = -1.f;                   // per cent: how far the wind carries it along. -1: what suits it
    int from = 0;                        // what it hangs from: 0 what Aelo found, 1 the waist, 2 the shoulders
};
inline float painted(const Settings& set, Vec at, float free)
{
    float paint = 0.f;
    for (const auto& spot : set.paint)
    {
        const Vec d = at - spot.at;
        const float far0 = dot(d, d), size = spot.size * spot.size;
        if (far0 < size) paint += (spot.much - paint) * smooth(1.f, .45f, far0 / size);
    }
    return std::clamp(paint < 0.f ? free * (1.f + paint) : free + (1.f - free) * paint, 0.f, 1.f);
}

/* Each fabric moves its own way:
   spring   a pull back to the fitted shape on top of gravity
   bend     how stiffly neighbours follow each other
   flutter  how much of the wind becomes ripples
   opens    how far its folds open when it flares
   drag     how much the air slows it: light cloth floats down
   flows    how far the wind carries it along when nothing else was chosen  */
struct Nature
{
    const char* id;
    const char* name;
    const char* says;
    Settings usual;
    float spring, bend, flutter, opens, drag, flows;
};
inline const Nature& nature(Fabric fabric)
{
    static const Nature table[fabrics] = {
        {"silk", "Silk", "Light and loose. Floats, ripples and streams in the wind.",
            {0, 0.f, 14.f, 12.f, 26.f, 78.f, 82.f, 0.f}, 1.f, .10f, 1.f, 1.45f, 1.5f, .18f},
        {"cotton", "Cotton", "An everyday swing that folds softly and settles.",
            {1, 0.f, 36.f, 36.f, 40.f, 50.f, 70.f, 0.f}, 6.f, .26f, .55f, 1.32f, .9f, .18f},
        {"denim", "Denim", "Sturdy. Moves as larger panels and soon lies still.",
            {2, 0.f, 64.f, 68.f, 56.f, 36.f, 52.f, 0.f}, 12.f, .55f, .22f, 1.14f, .5f, .10f},
        {"leather", "Leather", "Heavy. A slow swing that keeps its shape.",
            {3, 0.f, 84.f, 74.f, 50.f, 30.f, 46.f, 0.f}, 8.f, .68f, .12f, 1.08f, .25f, .06f},
        {"knit", "Knit", "Soft and heavy. Sways, stretches a little and clings.",
            {4, 0.f, 58.f, 24.f, 62.f, 26.f, 60.f, 0.f}, 4.f, .34f, .28f, 1.24f, .8f, .16f}
    };
    return table[std::clamp(int(fabric), 0, fabrics - 1)];
}

// The net as it was fitted, on a body that stands straight.
struct Net
{
    std::array<Vec, nets> rest{};        // column by column, each from the top down
    std::array<float, nets> loose{};     // 0 lies close to the body, 1 hangs free of it
    std::array<float, nets> open{};      // 1 where it is cut open between this column and the next
    std::array<bool, around> there{};    // columns that have cloth
    float skin = 0.f;                    // how far the close parts stand off the measured body
    bool high = false;                   // hangs from the shoulders: a cape
    bool cape = false;                   // drapes over the arms, wherever it hangs from
    float flow = 0.f;                    // how far the wind carries it at least, 0 to 1
};
inline float flowOf(const Settings& set, const Nature& kind, const Net& net)
{
    return std::isfinite(set.flow) && set.flow >= 0.f ? (std::min)(set.flow, 100.f) * .01f : (std::max)(net.flow, kind.flows);
}
inline int at(int column, int level) { return ((column % around) + around) % around * levels + level; }

// A part of the body that cloth rests on. The round shapes a body is measured
// by end in a point, and legs do not: those go all the way from joint to joint.
struct Part
{
    Ball ball;
    Vec a, b;                            // the two ends of a piece of a leg
    float ra = 0.f, rb = 0.f;            // and how thick it is there. 0 is a ball.
    // Most of the time it is, and this says so without a root.
    bool clear(Vec p, float room) const
    {
        if (ra <= 0.f) return false;
        const Vec along = b - a, from = p - a;
        const float size = dot(along, along), t = size > 1.e-9f ? std::clamp(dot(from, along) / size, 0.f, 1.f) : 0.f;
        const Vec off = from - along * t;
        const float wide = ra + (rb - ra) * t + room;
        return wide <= 0.f || dot(off, off) >= wide * wide;
    }
    float distance(Vec p, Vec& out) const
    {
        if (ra <= 0.f) return ball.distance(p, out);
        const Vec along = b - a, from = p - a;
        const float size = dot(along, along), t = size > 1.e-9f ? std::clamp(dot(from, along) / size, 0.f, 1.f) : 0.f;
        const Vec off = from - along * t;
        const float far0 = length(off);
        out = far0 > 1.e-6f ? off * (1.f / far0) : ball.z;
        return far0 - (ra + (rb - ra) * t);
    }
};
// The seat is measured by one ball. It has two sides.
inline void addSeat(std::vector<Part>& body, const Ball& seat)
{
    for (const float side : {-1.f, 1.f})
    {
        Ball one = seat;
        one.centre = seat.centre + seat.x * (seat.radius.x * .68f * side) + seat.y * (seat.radius.y * .28f);
        one.radius = seat.radius * 1.02f;
        one.centre = one.centre + seat.z * (seat.radius.z * .12f);
        body.emplace_back().ball = one;
    }
}
// One leg from the two shapes it is measured by, its knee and its ankle.
inline void addLeg(std::vector<Part>& body, const Ball& thigh, const Ball& shin, Vec knee, Vec ankle)
{
    const float wide = (std::max)(thigh.radius.x, thigh.radius.z), calf = (std::max)(shin.radius.x, shin.radius.z);
    const Vec belly = shin.centre + shin.y * (shin.radius.y * .15f);
    const auto piece = [&body](const Ball& of, Vec a, Vec b, float ra, float rb)
    {
        Part& one = body.emplace_back();
        one.ball = of;
        one.a = a;
        one.b = b;
        one.ra = ra;
        one.rb = rb;
    };
    piece(thigh, thigh.centre + thigh.y * (thigh.radius.y * .55f), knee, wide * 1.04f, wide * .66f);
    piece(shin, knee, belly, wide * .66f, calf * 1.02f);
    piece(shin, belly, ankle, calf * 1.02f, calf * .7f);
}

class Sim
{
public:
    // How far it keeps from what was measured, as bodies are rounder than that.
    // What was fitted closer stays as close as it was.
    static constexpr float apart = .026f;

    void reset(const Net& net, const std::vector<Part>& body)
    {
        mNet = net;
        mRest.assign(net.rest.begin(), net.rest.end());
        mAt = mBefore = mRest;
        mSpeed.assign(nets, {});
        mHang.assign(nets, {0.f, -1.f, 0.f});
        mOut.assign(nets, {});
        mRound.assign(nets, {});
        mAlong.assign(nets, 0.f);
        mFree.assign(nets, 0.f);
        mPaint.clear();
        mTouched = mNet.loose;
        mStill.fill(1.f);
        mCarry.fill({});
        mLinks.clear();
        for (int c = 0; c < around; ++c)
        {
            if (!net.there[c]) continue;
            for (int i = 0; i < levels; ++i)
            {
                if (i) link(at(c, i-1), at(c, i), Down);
                if (!net.there[(c+1) % around] || net.open[at(c, i)] > .5f) continue;
                link(at(c, i), at(c+1, i), Round);
                if (!i || net.open[at(c, i-1)] > .5f) continue;
                link(at(c, i-1), at(c+1, i), Across);
                link(at(c+1, i-1), at(c, i), Across);
            }
        }
        mBalls = body.size();
        mFitted.assign(nets * mBalls, 0.f);
        Vec out;
        for (int a = 0; a < nets; ++a)
            for (std::size_t b = 0; b < mBalls; ++b) mFitted[a*mBalls + b] = body[b].distance(mRest[a], out);
        mMiddles.clear();
        mBetween.clear();
        for (std::size_t k = 0; k < mLinks.size(); ++k)
        {
            // Halfway along every square of it, and in its middle.
            if (mLinks[k].way == Down || (mLinks[k].way == Across && mLinks[k].a % levels > mLinks[k].b % levels)) continue;
            const Link& one = mLinks[k];
            const auto look = [&](float along)
            {
                mMiddles.push_back({k, along});
                for (const Part& part : body) mBetween.push_back(part.distance(mix(mRest[one.a], mRest[one.b], along), out));
            };
            look(.5f);
            if (one.way != Round) continue;
            // At the edge of a slit the cloth goes on a little past its last column.
            if (!joined(one.a / levels - 1, one.a % levels)) look(-.5f);
            if (!joined(one.b / levels, one.b % levels)) look(1.5f);
        }
        mGrabNode = -1;
        mGrabbed.clear();
        mClock = mStir = mRipple = mWave = 0.f;
        mRested = mReady = true;
        measure();
    }
    // Another level of detail of the same cloth: carry on where the old one was.
    void follow(const Sim& old)
    {
        if (!old.mReady || !mReady) return;
        for (int a = 0; a < nets; ++a)
        {
            mAt[a] = mBefore[a] = mRest[a] + old.mAt[a] - old.mRest[a];
            mSpeed[a] = old.mSpeed[a];
        }
        mClock = old.mClock;
        mRipple = old.mRipple;
        mWave = old.mWave;
        mRested = old.mRested;
    }
    // Cloth fitted to the body goes along with it: where it would be this
    // frame, and which way was down for it.
    void fit(const std::vector<Vec>& rest, const std::vector<Vec>& hang)
    {
        if (!mReady || rest.size() != mRest.size() || hang.size() != mRest.size()) return;
        for (int a = 0; a < nets; ++a) if (!whole(rest[a]) || !whole(hang[a])) return;
        float most = 0.f;
        for (int a = 0; a < nets; ++a) { const Vec d = rest[a] - mRest[a]; most = (std::max)(most, dot(d, d)); }
        if (most == 0.f) { mHang = hang; return; }
        // At rest it creeps along with the body. A real step leaves it behind.
        if (mRested && most < 2.e-4f * 2.e-4f) mAt = mBefore = rest;
        mRest = rest;
        mHang = hang;
        measure();
    }
    bool ready() const { return mReady; }
    // Hands and forearms, as the wearer holds them now. Where one rests on the
    // outside of the cloth it presses it in.
    void hands(const std::vector<Part>& now) { mHands = now; }
    // It hangs from cloth that moves as well: how far each column's top went.
    void carry(const std::array<Vec, around>& tops) { for (int c = 0; c < around; ++c) mCarry[c] = whole(tops[c]) ? tops[c] : Vec{}; }
    const std::vector<float>& free(const Settings& set) { loosen(set); return mFree; }
    const std::vector<Vec>& points() const { return mAt; }
    const std::vector<Vec>& rest() const { return mRest; }
    const std::array<Vec, nets>& fitted() const { return mNet.rest; } // standing straight
    const Net& net() const { return mNet; }
    bool rested() const { return mRested; }  // exactly as fitted
    // How close a node of a cape is to the wearer: 1 is right at them.
    float close(int a) const { return mClose[a]; }
    // Back to the fitted shape at once.
    void still()
    {
        mAt = mBefore = mRest;
        std::fill(mSpeed.begin(), mSpeed.end(), Vec{});
        mRested = true;
    }

    void step(float seconds, const Moved& moved, const Air& air, const std::vector<Part>& body,
              const Settings& set, Fabric fabric, const Grab& grab = {}, float speed = 1.f, float rate = usualRate)
    {
        if (!mReady || !(seconds > 0.f) || seconds > .25f || !whole(moved.kick) || !whole(air.wind) || !whole(moved.down)) return;
        // It stays behind when the hips turn under it.
        // Most of the air between it and the body turns along.
        for (int a = 0; a < nets; ++a)
        {
            mRound[a] = (mRest[a] - moved.turn.turn(mRest[a])) * (.85f / seconds);
            mAt[a] = moved.turn.turn(mAt[a]);
            mSpeed[a] = moved.turn.turn(mSpeed[a]) - moved.kick;
        }
        const float stir = length(moved.kick) / seconds + length(moved.turn.x - Vec{1.f, 0.f, 0.f}) / seconds + length(air.wind) * .5f;
        mStir += (stir - mStir) * (1.f - std::exp(-seconds * (stir > mStir ? 8.f : 1.5f)));
        loosen(set);
        hold(grab);
        const float time = (std::min)(seconds, .09f) * (std::isfinite(speed) ? std::clamp(speed, .4f, 2.5f) : 1.f);
        const int steps = std::clamp(int(std::ceil(time * std::clamp(rate, 40.f, usualRate))), 1, 12);
        const float h = time / float(steps);
        for (int i = 0; i < steps; ++i) advance(h, moved.down, air, body, set, nature(fabric), grab);
        mRested = true;
        for (int a = 0; a < nets; ++a)
        {
            const Vec off = mAt[a] - mRest[a];
            if (!whole(mAt[a]) || dot(off, off) > 9.f) { still(); return; }
            if (dot(off, off) > 2.5e-9f) mRested = false;
        }
        touch(body);
    }

private:
    enum Way { Down, Round, Across };
    struct Link { int a, b; Way way; float size; };
    Net mNet;
    std::vector<Vec> mRest, mAt, mStart, mBefore, mSpeed, mHang;
    std::vector<Vec> mOut;               // away from the body, at rest
    std::vector<Vec> mRound;             // how fast it goes round with the hips
    std::vector<Vec> mSpare;
    std::vector<float> mAlong;           // how far down the column, in metres
    std::vector<float> mFree;            // 0 held to 1 free, with the settings of this frame
    std::array<Vec, around> mCarry{};
    std::array<float, nets> mStill{};    // 0 where it was painted to hold still
    std::array<float, nets> mTouched{};  // how loose each node is, with what was painted
    std::vector<Spot> mPaint;
    std::vector<float> mFitted;          // how far each node was fitted from each part of the body
    std::vector<float> mBetween;         // the same between them
    std::vector<Link> mLinks;
    struct Between { std::size_t link; float along; };
    std::vector<Between> mMiddles;       // what is looked at besides the nodes
    std::vector<std::pair<int, int>> mNearNodes, mNearMiddles; // with the part of the body
    std::array<bool, nets> mNear{};
    std::vector<Vec> mLooked;            // where everything was then
    std::size_t mBalls = 0;
    std::vector<Part> mHands;
    std::vector<std::pair<int, float>> mGrabbed;
    std::vector<Vec> mGrabOffset;
    int mGrabNode = -1;
    float mClock = 0.f, mStir = 0.f;
    float mRipple = 0.f, mWave = 0.f;    // how far the folds have run, so a gust does not make them jump
    std::array<float, nets> mClose{};
    bool mRested = true, mReady = false;

    static float share(float value, float fallback)
    {
        return (std::isfinite(value) ? std::clamp(value, 0.f, 100.f) : fallback) * .01f;
    }
    void link(int a, int b, Way way) { mLinks.push_back({a, b, way, 0.f}); }
    bool joined(int column, int level) const   // to the next one
    {
        const int c = ((column % around) + around) % around;
        return mNet.there[c] && mNet.there[(c+1) % around] && mNet.open[at(c, level)] <= .5f;
    }

public:
    // Down the cloth, along the ring and straight out of it.
    Frame basis(const std::vector<Vec>& points, int column, int level) const
    {
        const int a = at(column, level);
        const Vec down = unit(points[at(column, (std::min)(levels-1, level+1))] - points[at(column, (std::max)(0, level-1))]);
        const bool next = joined(column, level), last = joined(column-1, level);
        Frame out;
        out.y = down;
        if (next || last)
        {
            const Vec ring = points[next ? at(column+1, level) : a] - points[last ? at(column-1, level) : a];
            const Vec flat = ring - down * dot(ring, down);
            if (length(flat) > .25f * length(ring) && length(ring) > 1.e-5f)
            {
                out.x = unit(flat);
                out.z = cross(down, out.x);
                return out;
            }
        }
        out.x = {};
        return out;
    }

private:
    // Sizes and directions of the fitted shape this frame.
    void measure()
    {
        for (auto& one : mLinks) one.size = length(mRest[one.a] - mRest[one.b]);
        for (int c = 0; c < around; ++c)
            for (int i = 0; i < levels; ++i)
            {
                const int a = at(c, i);
                mAlong[a] = i ? mAlong[a-1] + length(mRest[a] - mRest[a-1]) : 0.f;
                // Columns count from the front towards the wearer's left.
                const float angle = 6.2831853f * float(c) / float(around);
                const Vec away{std::sin(angle), 0.f, std::cos(angle)};
                const Frame f = basis(mRest, c, i);
                mOut[a] = length(f.x) > .5f ? f.z : away;
            }
    }
    void loosen(const Settings& set)
    {
        const float line = std::clamp(share(set.line, 0.f), 0.f, .9f);
        if (mPaint != set.paint)
        {
            mPaint = set.paint;
            for (int a = 0; a < nets; ++a) { mTouched[a] = painted(set, mNet.rest[a], mNet.loose[a]); mStill[a] = painted(set, mNet.rest[a], 1.f); }
        }
        const float by = share(set.areas[Tails], usualArea * .01f) * 2.f;
        for (int c = 0; c < around; ++c)
            for (int i = 0; i < levels; ++i)
            {
                const float u = float(i) / float(levels - 1);
                // Close cloth hardly moves by itself, and still makes way for a leg.
                mFree[at(c, i)] = !i || !mNet.there[c] ? 0.f : (std::max)(by <= 1.f ? mTouched[at(c, i)] * by : mTouched[at(c, i)] + (1.f - mTouched[at(c, i)]) * (by - 1.f) * .85f, .22f * mStill[at(c, i)] * (std::min)(1.f, by * 2.f)) * smooth(line - .02f, line + .24f, u);
            }
    }
    void hold(const Grab& grab)
    {
        if (grab.node == mGrabNode) return;
        mGrabNode = grab.node;
        mGrabbed.clear();
        mGrabOffset.clear();
        if (grab.node < 0 || grab.node >= nets) return;
        const Vec centre = mAt[grab.node];
        constexpr float reach = .11f;
        for (int a = 0; a < nets; ++a)
        {
            const Vec away = mAt[a] - centre;
            const float size = length(away);
            if (a % levels == 0 || !mNet.there[a / levels] || size > reach) continue;
            mGrabbed.push_back({a, 1.f - .8f * size / reach});
            mGrabOffset.push_back(away);
        }
    }

    void advance(float h, Vec down, const Air& air, const std::vector<Part>& body,
                 const Settings& set, const Nature& kind, const Grab& grab)
    {
        mStart = mAt;
        const float wet = std::clamp(air.wet, 0.f, 1.f);
        const float grams = (std::min)(share(set.weight, .4f) * (1.f + wet * .9f), 1.8f);
        const float stiff = share(set.stiff, .4f), settle = share(set.settle, .4f), amount = share(set.amount, .7f);
        const float light = 1.f / (.5f + grams * 1.1f);
        const float catching = share(set.wind, .4f) * light * (1.f - .55f * wet) * (.35f + .9f * amount);
        const float drag = std::exp(-(.7f + 6.f * settle*settle + kind.drag * (.5f + .5f * light) + 1.2f * wet) * h);
        const float heft = 9.81f * (.55f + .75f * grams);
        // Less is allowed: pulled home harder, so it swings less far.
        const float flow = flowOf(set, kind, mNet);
        const float tight = (1.f - .45f * flow) / (.2f + .8f * amount * amount + .2f * amount);
        const float shape = kind.spring * (.3f + 2.4f * stiff * stiff) * tight * (1.f - .8f * flow);
        const float bend = std::clamp(kind.bend * (.35f + 1.6f * stiff), .02f, .95f);
        const float flutter = kind.flutter * (1.25f - stiff * .8f);
        const float opens = 1.f + (kind.opens - 1.f) * (1.25f - .6f * stiff) * (.4f + .6f * amount);
        const float blow = length(air.wind);
        mClock += h;
        mRipple = std::fmod(mRipple + h * (4.6f + blow * .7f), 6283.1853f);
        mWave = std::fmod(mWave + h * (2.2f + blow * .95f), 6283.1853f);
        // What the wind carries along: it streams out behind, higher in a gust,
        // and large folds run down it to the hem.
        const float streams = flow * (std::min)(1.05f, std::sqrt(light)) * (1.f - .4f * wet) * (.7f + .55f * share(set.wind, .45f)) * heft * tight * .25f / (1.f + .05f * blow);
        const float rolls = flow * (.5f * blow + .1f * blow * blow) * (.6f + .4f * kind.flutter) * (1.2f - .7f * stiff) * light;
        const float most = .32f + .62f * flow;
        for (int a = 0; a < nets; ++a)
        {
            mBefore[a] = mAt[a];
            const float free = mFree[a];
            const int c = a / levels, i = a % levels;
            const Vec home = mRest[a] + mCarry[c];
            if (free <= 0.f) { mAt[a] = mBefore[a] = home; mSpeed[a] = {}; continue; }
            const float u = float(i) / float(levels - 1), far0 = mAlong[a] + .05f;
            const Vec off = mAt[a] - home;
            const float pull = heft * tight / far0 + shape + (1.f - free) * 260.f;
            // Swung far out it meets more and more resistance.
            const float wide = (std::max)(0.f, length(off) / far0 - most);
            Vec speed = mRound[a] + (mSpeed[a] - mRound[a]) * (drag * (wide > 0.f ? std::exp(-22.f * wide * h) : 1.f));
            Vec push = off * (-pull * (1.f + 5.f * wide)) + (down - mHang[a]) * (heft * (mNet.cape ? .14f : .35f) * free);
            if (blow > .02f)
            {
                // Wind presses on the side it meets and fills the other one.
                // Folds run down it and round it.
                const float turn = 6.2831853f * float(c) / float(around);
                const float wave = mRipple - mAlong[a] * 11.f;
                const float rip = std::sin(wave + turn * 5.f) * .55f + std::sin(wave * 1.37f - turn * 3.f + 1.7f) * .45f;
                const Vec past = air.wind - speed;
                const float into = dot(past, mOut[a]);
                // A light breeze is seen as well: cloth gives easily at first.
                const float fast = length(past);
                const float force = (std::min)(catching * (.6f + .12f * fast + 1.3f * std::exp(-fast * .4f)) * (.25f + .75f * u), .4f / h);
                push = push + mOut[a] * ((into + rip * blow * .8f * flutter) * force) + past * (force * .3f);
                push.y += blow * force * (.06f + .12f * flutter * std::sin(wave * .61f + turn * 2.f));
                if (flow > 0.f)
                {
                    // Straight out of the cloth as it lies now, which is up and
                    // down once it streams.
                    const Vec along = unit(mAt[a] - mAt[a-1], {0.f, -1.f, 0.f});
                    const Vec face = unit(mOut[a] - along * dot(mOut[a], along), mOut[a]);
                    const float gust = 1.f + .22f * std::sin(mClock * .9f + turn) + .16f * std::sin(mClock * 2.1f - turn * 2.f);
                    const float roll = mWave - mAlong[a] * 6.f;
                    push = push + past * ((std::min)(streams * gust, .4f / h) * (.4f + .6f * u));
                    push = push + face * (rolls * u * (std::sin(roll + turn) * .7f + std::sin(roll * 1.6f - turn * 2.f + .8f) * .3f));
                    push.y += blow * streams * .22f * u;
                }
            }
            speed = (speed + push * h) * (free < 1.f ? std::pow(free, h * 30.f) : 1.f);
            mAt[a] = mAt[a] + speed * h;
        }
        smoothen(h, bend, flow);
        for (std::size_t k = 0; k < mGrabbed.size(); ++k)
        {
            Vec& where = mAt[mGrabbed[k].first];
            where = where + (grab.to + mGrabOffset[k] - where) * ((1.f - std::pow(.8f, h * 120.f)) * mGrabbed[k].second * (std::min)(1.f, mFree[mGrabbed[k].first] * 2.f));
        }
        press();
        nearby(body, set);
        for (int again = 0; again < 4; ++again)
        {
            lengths(opens, 1.2f - .5f * stiff);
            if (again == 0 || again == 3) collide(body, set);
        }
        // What lies on the shoulders stays there: it is not thrown over them.
        if (mNet.high)
            for (int a = 0; a < nets; ++a)
            {
                const int i = a % levels;
                if (i < 1 || i > 2 || mFree[a] <= 0.f) continue;
                const Vec off = mAt[a] - mRest[a] - mCarry[a / levels];
                const float size = length(off), most0 = mAlong[a] * (i == 1 ? .6f : .95f);
                if (size > most0) mAt[a] = mAt[a] - off * ((size - most0) / size);
            }
        // Last of all, and again where two parts meet or a leg came in fast.
        float went = 0.f;
        for (int a = 0; a < nets; ++a) { const Vec d = mAt[a] - mLooked[a]; went = (std::max)(went, dot(d, d)); }
        if (went > .035f * .035f) nearby(body, set);
        for (int again = 0; again < 3; ++again) if (!collide(body, set)) break;
        // A cape caught between two parts slips out of there. It does not jump.
        if (mNet.high)
            for (int a = 0; a < nets; ++a)
            {
                const Vec went0 = mAt[a] - mStart[a];
                const float size = length(went0), far0 = .012f + 8.f * h;
                if (size <= far0 || mFree[a] <= 0.f) continue;
                mAt[a] = mStart[a] + went0 * (far0 / size);
            }
        const float per = 1.f / h, calm = mStir < 1.2f ? std::exp(-h * 2.5f) : 1.f;
        for (int a = 0; a < nets; ++a)
        {
            const Vec speed = (mAt[a] - mBefore[a]) * (per * calm);
            const float size = length(speed);
            mSpeed[a] = size > 8.f ? speed * (8.f / size) : speed;
        }
    }

    // Cloth that bends little takes its neighbours along. Measured from the
    // fitted shape, so the creator's own folds stay.
    // What flows bends down its length and keeps together side by side.
    void smoothen(float h, float bend, float flow)
    {
        const float beside = 1.f + 1.5f * flow, above = 1.f - .55f * flow;
        const float much = 1.f - std::pow(1.f - bend * .6f, h * 120.f);
        mSpare.resize(nets);
        for (int again = 0; again < 2; ++again)
        {
            for (int a = 0; a < nets; ++a) mSpare[a] = mAt[a] - mRest[a];
            for (int c = 0; c < around; ++c)
            {
                if (!mNet.there[c]) continue;
                for (int i = 1; i < levels; ++i)
                {
                    const int a = at(c, i);
                    if (mFree[a] <= 0.f) continue;
                    Vec sum;
                    float count = 0.f;
                    if (joined(c, i)) { sum = sum + mSpare[at(c+1, i)] * beside; count += beside; }
                    if (joined(c-1, i)) { sum = sum + mSpare[at(c-1, i)] * beside; count += beside; }
                    // The hem has nothing below: it carries on from the two above,
                    // a little less each time, so that corners do not curl up.
                    if (i + 1 < levels) { sum = sum + (mSpare[a-1] + mSpare[a+1]) * above; count += 2.f * above; }
                    else if (i > 1) { sum = sum + (mSpare[a-1] * 1.7f - mSpare[a-2] * .7f) * above; count += above; }
                    if (count > 0.f) mAt[a] = mAt[a] + (sum * (1.f / count) - mSpare[a]) * (much * .5f);
                }
            }
        }
    }

    void touch(const std::vector<Part>& body)
    {
        mClose.fill(0.f);
        if (!mNet.high || mRested) return;
        for (int a = 0; a < nets; ++a)
        {
            if (a % levels == 0 || !mNet.there[a / levels]) continue;
            float gap = .24f;
            Vec out;
            for (const Part& part : body) if (!part.clear(mAt[a], gap)) gap = (std::min)(gap, part.distance(mAt[a], out));
            mClose[a] = smooth(.24f, .14f, gap);
        }
    }

    // It hardly stretches, folds easily and opens up when it flares.
    void lengths(float opens, float skew)
    {
        for (const auto& one : mLinks)
        {
            const float p = mFree[one.a], q = mFree[one.b], all = p + q;
            if (all <= 0.f) continue;
            // Squeezed between an arm and the body a cape bunches up. Held apart
            // there it would jump from one side to the other.
            float low = .8f, high = 1.015f, much = 1.f;
            if (one.way == Round) { low = mNet.cape ? .1f : .5f; high = opens; much = .8f; }
            else if (one.way == Across) { low = mNet.cape ? .1f : .6f; high = (opens + skew) * .5f; high = (std::max)(high, 1.05f); much = .35f; }
            const Vec d = mAt[one.b] - mAt[one.a];
            const float square = dot(d, d), least = one.size * low, longest = one.size * high;
            if (square >= least * least && square <= longest * longest) continue;
            const float size = std::sqrt(square), want = std::clamp(size, least, longest);
            if (size < 1.e-6f) continue;
            const Vec e = d * ((size - want) / size * much / all);
            mAt[one.a] = mAt[one.a] + e * p;
            mAt[one.b] = mAt[one.b] - e * q;
        }
    }

    // How far it has to go to be out of a part again, with its room. Always
    // away from the body: pushed sideways it would end up between the legs.
    // Only a cape blown right across the wearer leaves by the side it is on.
    static Vec leave(const Part& part, Vec p, Vec away, float room, float across, Vec& way, const Vec* one = nullptr, const Vec* other = nullptr)
    {
        if (part.clear(p, room)) return {};
        Vec out;
        float deep = room - part.distance(p, out);
        if (deep <= 0.f) return {};
        away = unit(away);
        way = dot(away, out) > -.2f ? unit(away + out * .7f, away) : away;
        if (across > 0.f)
        {
            // Back to the side it came from, not out at the far one. Between two
            // that are on different sides: round it, the same way for both.
            Vec side = out, a, b;
            if (one) { part.distance(*one, a); side = a; }
            if (one && other) { part.distance(*other, b); side = unit(a + b + out, out); }
            way = unit(mix(way, side, across), side);
        }
        float gone = 0.f;
        for (int again = 0; again < 4 && deep > 2.e-4f; ++again)
        {
            gone += deep / (std::max)(.3f, dot(way, out));
            deep = room - part.distance(p + way * gone, out);
        }
        return way * (std::min)(gone, .12f + .1f * across);
    }
    // It stops there and rubs. It is not thrown.
    void shove(int a, Vec step, Vec way)
    {
        Vec went = mAt[a] - mBefore[a];
        went = (went - way * (std::min)(0.f, dot(went, way))) * .86f;
        mAt[a] = mAt[a] + step;
        mBefore[a] = mAt[a] - went - step * .15f;
    }
    bool collide(const std::vector<Part>& body, const Settings& set)
    {
        if (body.size() != mBalls) return false;
        bool met = false;
        const float off = std::isfinite(set.off) ? std::clamp(set.off, -2.f, 8.f) * .01f : 0.f;
        const float want = mNet.skin + apart + off;
        // What was fitted closer may stay as close.
        // Far from where it was fitted it folds more sharply, so it keeps away further.
        const auto room = [&](float fitted, int a)
        {
            const float far0 = length(mAt[a] - mRest[a]), down0 = float(a % levels) / float(levels - 1);
            const float gone = mNet.high ? (std::min)(.07f, far0 * .25f) * (std::min)(1.f, down0 * 3.f) : (std::min)(.03f, far0 * .12f) * down0;
            return (std::max)(-.03f, (std::min)(fitted + (std::max)(0.f, off), want) + gone);
        };
        // A cape may lie as close as its maker had it in this pose.
        // Once it moves it keeps a little away in any case.
        const auto close = [&](float want0, const Part& part, Vec rest, Vec now)
        {
            if (!mNet.cape) return want0;
            Vec out;
            const float least = -.03f + .05f * smooth(.005f, .05f, length(now - rest));
            return want0 > least ? (std::min)(want0, (std::max)(least, part.distance(rest, out))) : want0;
        };
        const auto across = [&](int a) { return mNet.high ? smooth(.12f, .32f, length(mAt[a] - mRest[a])) : 0.f; };
        Vec way;
        for (const auto& [a, b] : mNearNodes)
        {
            const Vec step = leave(body[b], mAt[a], mOut[a], close(room(mFitted[a*mBalls + b], a), body[b], mRest[a], mAt[a]), across(a), way, &mStart[a]);
            if (dot(step, step) <= 0.f) continue;
            met = met || dot(step, step) > 1.e-6f;
            shove(a, step * (std::min)(1.f, mFree[a] * 6.f), way);
        }
        // A knee does not come through between two columns either.
        for (const auto& [k, b] : mNearMiddles)
        {
            const float along = mMiddles[k].along;
            const Link& one = mLinks[mMiddles[k].link];
            const Vec step = leave(body[b], mix(mAt[one.a], mAt[one.b], along), mOut[one.a] + mOut[one.b], close(room(mBetween[k*mBalls + b], along > 1.f ? one.b : one.a), body[b], mix(mRest[one.a], mRest[one.b], along), mix(mAt[one.a], mAt[one.b], along)), (std::max)(across(one.a), across(one.b)), way, &mStart[one.a], &mStart[one.b]);
            if (dot(step, step) <= 0.f) continue;
            if (along < 1.f) shove(one.a, step * (std::min)(1.f, mFree[one.a] * 6.f), way);
            if (along > 0.f) shove(one.b, step * (std::min)(1.f, mFree[one.b] * 6.f), way);
            met = met || dot(step, step) > 1.e-6f;
        }
        return met;
    }
    // A hand on the outside of it pushes it towards the body. The body comes
    // after this and has the last word. A hand under it or in a pocket does
    // not, but an arm under a cape holds the cape out.
    void press()
    {
        constexpr float room = .012f, most = .07f;
        for (const Part& hand : mHands)
        {
            const Vec along = hand.b - hand.a, middle = (hand.a + hand.b) * .5f;
            const float size = dot(along, along), wide = (std::max)(hand.ra, hand.rb) + room, reach = std::sqrt(size) * .5f + wide;
            if (!whole(hand.a) || !whole(hand.b) || size < 1.e-8f) continue;
            for (int a = 0; a < nets; ++a)
            {
                if (mFree[a] <= .02f) continue;
                const Vec from = mAt[a] - middle;
                if (dot(from, from) > reach * reach || hand.clear(mAt[a], room)) continue;
                const Vec centre = hand.a + along * std::clamp(dot(mAt[a] - hand.a, along) / size, 0.f, 1.f);
                const bool under = dot(centre - mRest[a], mOut[a]) < -.005f;
                if (under && !mNet.high) continue;
                const Vec way = under ? mOut[a] : mOut[a] * -1.f;
                Vec out;
                // Where the maker's own shape is already closer, it stays, and on
                // the last bit of the way home nothing holds it up.
                const float least = (std::min)(room, hand.distance(mRest[a], out)) - (mNet.cape ? .03f * smooth(.05f, .01f, length(mAt[a] - mRest[a])) : 0.f);
                float gone = 0.f, deep = least - hand.distance(mAt[a], out);
                if (deep <= 0.f) continue;
                if (mNet.cape)
                {
                    // Softly, and only off the side it lies on: cloth that has
                    // been blown past an arm is left where it is, not thrown back.
                    const float lies = smooth(0.f, .6f, dot(way, out));
                    const Vec off = unit(way + out, way);
                    shove(a, off * ((std::min)(deep, .005f) * lies * (std::min)(1.f, mFree[a] * 4.f)), off);
                    continue;
                }
                for (int again = 0; again < 4 && deep > 2.e-4f; ++again)
                {
                    gone += deep / (std::max)(.35f, dot(way, out));
                    deep = least - hand.distance(mAt[a] + way * gone, out);
                }
                // An arm stretched out far beyond it does not take it along.
                gone = under ? (std::min)(gone, .16f) * smooth(.4f, .2f, gone) : (std::min)(gone, most);
                shove(a, way * (gone * (std::min)(1.f, mFree[a] * 4.f)), way);
            }
        }
    }
    // The few that can meet a part at all during this step.
    void nearby(const std::vector<Part>& body, const Settings& set)
    {
        mNearNodes.clear();
        mNearMiddles.clear();
        mLooked = mAt;
        if (body.size() != mBalls) return;
        const float more = (std::max)(0.f, mNet.skin + apart + (std::isfinite(set.off) ? std::clamp(set.off, 0.f, 8.f) * .01f : 0.f)) + (mNet.high ? .11f : .07f);
        for (std::size_t b = 0; b < mBalls; ++b)
        {
            // Without roots: this runs over the whole net for every part.
            const Part& part = body[b];
            const bool leg = part.ra > 0.f;
            const Vec along = part.b - part.a;
            const float size = dot(along, along), per = size > 1.e-9f ? 1.f / size : 0.f, wide = (std::max)(part.ra, part.rb) + more;
            const Ball& ball = part.ball;
            const Vec x = ball.x * (1.f / (ball.radius.x + more)), y = ball.y * (1.f / (ball.radius.y + more)), z = ball.z * (1.f / (ball.radius.z + more));
            const auto meets = [&](Vec p)
            {
                if (leg)
                {
                    const Vec from = p - part.a, off = from - along * std::clamp(dot(from, along) * per, 0.f, 1.f);
                    return dot(off, off) < wide * wide;
                }
                p = p - ball.centre;
                const float i = dot(p, x), j = dot(p, y), k = dot(p, z);
                return i*i + j*j + k*k < 1.f;
            };
            for (int a = 0; a < nets; ++a)
            {
                mNear[a] = mFree[a] > .02f && meets(mAt[a]);
                if (mNear[a]) mNearNodes.push_back({a, int(b)});
            }
            for (std::size_t k = 0; k < mMiddles.size(); ++k)
            {
                // Squares are small: one of the corners is near as well.
                const Link& one = mLinks[mMiddles[k].link];
                if ((mNear[one.a] || mNear[one.b]) && mFree[one.a] > .02f && mFree[one.b] > .02f) mNearMiddles.push_back({int(k), int(b)});
            }
        }
    }
};

// How one node has moved and turned since it was fitted.
inline Frame bend(const Sim& sim, int column, int level)
{
    const int a = at(column, level);
    if (!level && sim.net().high)
    {
        // Sewn to the shoulders: it goes along with them and does not tilt.
        Frame still;
        still.o = sim.points()[a] - sim.rest()[a];
        return still;
    }
    Frame from = sim.basis(sim.rest(), column, level), to = sim.basis(sim.points(), column, level), out;
    if (length(from.x) < .5f || length(to.x) < .5f)
    {
        // A column by itself: the shortest way from one direction to the other.
        const Vec f = from.y, t = to.y, w = cross(f, t);
        const float c = (std::max)(-.9f, dot(f, t)), k = 1.f / (1.f + c);
        out.x = {c + w.x*w.x*k, w.z + w.x*w.y*k, w.x*w.z*k - w.y};
        out.y = {w.x*w.y*k - w.z, c + w.y*w.y*k, w.x + w.y*w.z*k};
        out.z = {w.y + w.x*w.z*k, w.y*w.z*k - w.x, c + w.z*w.z*k};
    }
    else
    {
        // Its three directions then onto its three directions now.
        out.x = to.x * from.x.x + to.y * from.y.x + to.z * from.z.x;
        out.y = to.x * from.x.y + to.y * from.y.y + to.z * from.z.y;
        out.z = to.x * from.x.z + to.y * from.y.z + to.z * from.z.z;
    }
    if (const float close = sim.close(a); close > 0.f)
    {
        // Blown across the wearer a cape lies flat against them. Its own folds,
        // made for another side, would stand into the body there.
        const float turned = length(from.z) > .5f && length(to.z) > .5f ? smooth(.92f, .5f, dot(from.z, to.z)) : 0.f;
        const float folds = 1.f - .6f * close * (std::max)(turned, smooth(.1f, .3f, length(sim.points()[a] - sim.rest()[a])));
        out.x = out.x * folds; out.y = out.y * folds; out.z = out.z * folds;
    }
    out.o = sim.points()[a] - out.turn(sim.rest()[a]);
    return out;
}
}
