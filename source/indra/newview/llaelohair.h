/** How worn hair hangs, swings and catches the wind, in metres. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelochainphysics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Worn hair moves as a few hundred guide strands. Every point of the mesh
// follows the strand it belongs to. A strand is always pulled back to where
// the hair was fitted, so a wearer who stands straight on a calm day sees
// exactly what they fitted. No viewer or graphics dependencies.
namespace AeloHair
{
using AeloChain::Vec; // x: the wearer's left, y: up, z: forward

constexpr int nodes = 10;        // along one strand, the root included
constexpr int mostGuides = 180;
constexpr int mostPulls = 4;     // strands that share one point of a solid piece

inline Vec mix(Vec a, Vec b, float t) { return a + (b - a) * t; }
inline float dot(Vec a, Vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec cross(Vec a, Vec b) { return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x}; }
inline float length(Vec v) { return std::sqrt(dot(v, v)); }
inline Vec unit(Vec v, Vec fallback = {0.f, -1.f, 0.f})
{
    const float size = length(v);
    return size > 1.e-7f ? v * (1.f / size) : fallback;
}
inline bool whole(Vec v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline float smooth(float low, float high, float v)
{
    const float t = std::clamp((v - low) / (high - low), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// Three axes and an origin. at() places a point, turn() only its direction.
struct Frame
{
    Vec x{1.f, 0.f, 0.f}, y{0.f, 1.f, 0.f}, z{0.f, 0.f, 1.f}, o;
    Vec turn(Vec p) const { return x * p.x + y * p.y + z * p.z; }
    Vec at(Vec p) const { return turn(p) + o; }
    // This one after the other.
    Frame after(const Frame& first) const { return {turn(first.x), turn(first.y), turn(first.z), at(first.o)}; }
    bool inverse(Frame& out) const
    {
        const Vec yz = cross(y, z), zx = cross(z, x), xy = cross(x, y);
        const float size = dot(x, yz);
        if (!std::isfinite(size) || std::abs(size) < 1.e-12f) return false;
        const float s = 1.f / size;
        out.x = Vec{yz.x, zx.x, xy.x} * s;
        out.y = Vec{yz.y, zx.y, xy.y} * s;
        out.z = Vec{yz.z, zx.z, xy.z} * s;
        out.o = {};
        out.o = out.turn(o) * -1.f;
        return whole(out.o);
    }
};

// A part of the body that hair rests on: an ellipsoid.
struct Ball
{
    Vec centre, x{1.f, 0.f, 0.f}, y{0.f, 1.f, 0.f}, z{0.f, 0.f, 1.f};
    Vec radius{.1f, .1f, .1f};
    bool limb = false;           // an arm: it comes and goes, so hair always makes room for it

    // About how far outside it a point is, with the way out.
    float distance(Vec p, Vec& out) const
    {
        const Vec d = p - centre, l{dot(d, x), dot(d, y), dot(d, z)};
        const Vec a{l.x / radius.x, l.y / radius.y, l.z / radius.z};
        const Vec b{a.x / radius.x, a.y / radius.y, a.z / radius.z};
        const float near0 = length(a), near1 = length(b);
        if (near1 < 1.e-6f) { out = z; return -(std::min)({radius.x, radius.y, radius.z}); }
        const Vec n = b * (1.f / near1);
        out = x * n.x + y * n.y + z * n.z;
        return near0 * (near0 - 1.f) / near1;
    }
};

enum class Kind { Dreads, Flowy, Coarse, Curls, Braids };
constexpr int kinds = 5;

struct Settings
{
    int kind = -1;               // -1: what Aelo found
    float hold = 8.f, weight = 72.f, flex = 46.f, settle = 38.f, wind = 34.f; // per cent
};

/* Each kind moves its own way:
   rope     how stiffly neighbours follow each other (a dread is a rope, silk is not)
   spring   a pull back to the styled shape on top of gravity; high for coarse hair
   flutter  how much of the wind becomes ripples
   give     how far it stretches: curls uncoil and bounce back
   apart    how near two strands can come, for hair made of ropes            */
struct Nature
{
    const char* id;
    const char* name;
    const char* says;
    const char* one;
    const char* many;
    Settings usual;
    float rope, spring, flutter, give, apart;
};
inline const Nature& nature(Kind kind)
{
    static const Nature table[kinds] = {
        {"dreads", "Dreads", "Heavy ropes. A slow swing from the root that bumps and settles.", "dread", "dreads",
            {0, 8.f, 72.f, 46.f, 38.f, 34.f}, .62f, 5.f, .25f, .004f, .0125f},
        {"flowy", "Flowy", "Light and loose. Ripples run down it and it streams in the wind.", "lock", "locks",
            {1, 6.f, 18.f, 88.f, 30.f, 82.f}, .16f, 1.5f, 1.f, .003f, 0.f},
        {"coarse", "Coarse", "Springy. Holds its shape, leans with the wind and jiggles as one.", "tuft", "tufts",
            {2, 20.f, 24.f, 34.f, 46.f, 42.f}, .2f, 130.f, .35f, .05f, 0.f},
        {"curls", "Curls", "Coils that stretch and bounce back up, lagging behind you.", "curl", "curls",
            {3, 8.f, 34.f, 64.f, 24.f, 56.f}, .3f, 26.f, .5f, .16f, 0.f},
        {"braids", "Braids", "Smooth and even. They swing together and lie flat when you stop.", "braid", "braids",
            {4, 7.f, 50.f, 62.f, 44.f, 44.f}, .5f, 3.f, .35f, .003f, .0085f}
    };
    return table[std::clamp(int(kind), 0, kinds - 1)];
}

struct Guide
{
    std::array<Vec, nodes> rest;
    float held = 0.f;            // share that already lies on the scalp
    float odd = -1.f;            // 0 to 1, how out of step it is; -1 picks one
    std::array<int, 4> beside{-1, -1, -1, -1}; // neighbours in one solid piece
    int parent = -1;             // an earlier one it forks off
    float fork = 0.f;            // and how far down, in metres
};

// What one frame does to the wearer, in body axes.
struct Air
{
    Vec wind;                    // metres a second, the wearer's own speed taken off
    float wet = 0.f;             // 0 dry to 1 soaked
};
struct Moved
{
    Vec kick;                    // change of speed
    Frame turn;                  // from the old body axes to the new ones (no origin)
    Vec down{0.f, -1.f, 0.f};
};
struct Grab
{
    int node = -1;               // of all guides; -1 for none
    Vec to;
};

class Sim
{
public:
    void reset(const std::vector<Guide>& guides)
    {
        mRest.clear();
        mSize.clear();
        mAlong.clear();
        mHeld.clear();
        mOdd.clear();
        mBeside.clear();
        mParent.clear();
        mFork.clear();
        mRadii.clear();
        for (const auto& guide : guides)
        {
            float far0 = 0.f;
            for (int i = 0; i < nodes; ++i)
            {
                const float step = i ? length(guide.rest[i] - guide.rest[i-1]) : 0.f;
                far0 += step;
                mRest.push_back(guide.rest[i]);
                mSize.push_back(step);
                mAlong.push_back(far0);
            }
            mOdd.push_back(guide.odd < 0.f ? own(int(mHeld.size())) : guide.odd);
            mHeld.push_back(guide.held);
            mBeside.push_back(guide.beside);
            const int strand = int(mParent.size());
            mParent.push_back(guide.parent < strand ? guide.parent : -1);
            mFork.push_back(guide.fork);
            if (mParent.back() >= 0) mOdd.back() = mOdd[mParent.back()];
        }
        mHang.assign(mRest.size(), {0.f, -1.f, 0.f});
        mAt = mBefore = mRest;
        mSpeed.assign(mRest.size(), {});
        mDeep.clear();
        mGrabbed.clear();
        mClock = 0.f;
        mRested = true;
    }
    // Another level of detail of the same hair: carry on where the old one was.
    void follow(const Sim& old)
    {
        if (!old.strands()) return;
        for (int s = 0; s < strands(); ++s)
        {
            int from = 0;
            float best = 1.e9f;
            for (int other = 0; other < old.strands(); ++other)
            {
                const Vec a = mRest[s*nodes + nodes/2] - old.mRest[other*nodes + nodes/2];
                const Vec b = mRest[s*nodes + nodes-1] - old.mRest[other*nodes + nodes-1];
                const float d = dot(a, a) + dot(b, b);
                if (d < best) { best = d; from = other; }
            }
            for (int i = 1; i < nodes; ++i)
            {
                const int a = s*nodes + i, b = from*nodes + i;
                mAt[a] = mBefore[a] = mRest[a] + old.mAt[b] - old.mRest[b];
                mSpeed[a] = old.mSpeed[b];
            }
        }
        mClock = old.mClock;
        mRested = old.mRested;
    }
    // Hair fitted to the body bends along with it: where it would be this frame,
    // and which way was down when it was styled.
    void fit(const std::vector<Vec>& rest, const std::vector<Vec>& hang)
    {
        if (rest.size() != mRest.size() || hang.size() != mRest.size()) return;
        for (std::size_t i = 0; i < rest.size(); ++i)
        {
            if (!whole(rest[i]) || !whole(hang[i])) return;
        }
        // At rest it creeps along with the body. A real move leaves it behind.
        float most = 0.f;
        for (std::size_t i = 0; i < rest.size(); ++i) { const Vec d = rest[i] - mRest[i]; most = (std::max)(most, dot(d, d)); }
        if (mRested && most < 2.e-4f * 2.e-4f) mAt = mBefore = rest;
        mRest = rest;
        mHang = hang;
        for (std::size_t i = 0; i < rest.size(); ++i)
        {
            const bool root = i % nodes == 0;
            mSize[i] = root ? 0.f : length(mRest[i] - mRest[i-1]);
            mAlong[i] = root ? 0.f : mAlong[i-1] + mSize[i];
        }
    }
    int strands() const { return int(mHeld.size()); }
    const std::vector<Vec>& points() const { return mAt; }
    const std::vector<Vec>& rest() const { return mRest; }
    bool rested() const { return mRested; } // exactly as fitted

    // Back to the fitted shape at once.
    void still()
    {
        mAt = mBefore = mRest;
        std::fill(mSpeed.begin(), mSpeed.end(), Vec{});
        mRested = true;
    }

    void step(float seconds, const Moved& moved, const Air& air, const std::vector<Ball>& body,
              const Settings& set, Kind kind, const Grab& grab = {}, float speed = 1.f)
    {
        if (mRest.empty() || !(seconds > 0.f) || seconds > .25f || !whole(moved.kick) || !whole(air.wind)
            || !whole(moved.down)) return;
        // Loose hair stays behind when the head turns under it.
        for (std::size_t i = 0; i < mAt.size(); ++i)
        {
            mAt[i] = moved.turn.turn(mAt[i]);
            mSpeed[i] = moved.turn.turn(mSpeed[i]) - moved.kick;
        }
        rests(body);
        hold(grab);
        // Faster swings without wider ones: the same swing in less time.
        const float time = (std::min)(seconds, .09f) * (std::isfinite(speed) ? std::clamp(speed, .4f, 2.5f) : 1.f);
        const int steps = std::clamp(int(std::ceil(time * 90.f)), 1, 12);
        const float h = time / float(steps);
        for (int i = 0; i < steps; ++i) advance(h, moved.down, air, body, set, nature(kind), grab);
        mRested = true;
        for (std::size_t i = 0; i < mAt.size(); ++i)
        {
            const Vec off = mAt[i] - mRest[i];
            if (!whole(mAt[i]) || dot(off, off) > 4.f) { still(); return; }
            if (dot(off, off) > 2.5e-9f) mRested = false;
        }
    }

private:
    std::vector<Vec> mRest, mAt, mBefore, mSpeed;
    std::vector<float> mSize, mAlong, mHeld, mOdd;
    std::vector<std::array<int, 4>> mBeside;
    std::vector<int> mParent;
    std::vector<float> mFork;
    std::vector<Vec> mHang;      // which way each node hangs when nothing pulls
    std::vector<Vec> mRadii;
    std::vector<Vec> mSpare;
    std::vector<float> mDeep;    // how deep each node was fitted into each ball
    std::vector<float> mBetween; // and half way to the node above it
    std::size_t mBalls = 0;
    std::vector<std::pair<int, float>> mGrabbed;
    std::vector<Vec> mGrabOffset;
    int mGrabNode = -1;
    std::vector<int> mCellHead, mCellNext;
    float mClock = 0.f;
    bool mRested = true;

    static float share(float value, float fallback)
    {
        return (std::isfinite(value) ? std::clamp(value, 0.f, 100.f) : fallback) * .01f;
    }
    static float own(int strand) { const float v = std::sin(float(strand) * 12.9898f) * 43758.547f; return v - std::floor(v); }

    // Hair is often fitted a little into the body. Nothing is pushed out of
    // where it was fitted.
    void rests(const std::vector<Ball>& body)
    {
        bool same = mRadii.size() == body.size() && mDeep.size() == mRest.size() * body.size();
        for (std::size_t b = 0; same && b < body.size(); ++b) same = length(mRadii[b] - body[b].radius) < .002f;
        if (same) return;
        mRadii.clear();
        for (const auto& ball : body) mRadii.push_back(ball.radius);
        mBalls = body.size();
        mDeep.resize(mRest.size() * mBalls);
        mBetween.resize(mDeep.size());
        Vec out;
        for (std::size_t i = 0; i < mRest.size(); ++i)
            for (std::size_t b = 0; b < mBalls; ++b)
            {
                const float fitted = body[b].distance(mRest[i], out);
                const float middle = i % nodes ? body[b].distance((mRest[i] + mRest[i-1]) * .5f, out) : fitted;
                const auto room = [&](float deep) { return body[b].limb ? std::clamp(deep, -.012f, .004f) : (std::min)(.006f, deep); };
                mDeep[i*mBalls + b] = room(fitted);
                mBetween[i*mBalls + b] = room(middle);
            }
    }

    void hold(const Grab& grab)
    {
        if (grab.node == mGrabNode) return;
        mGrabNode = grab.node;
        mGrabbed.clear();
        mGrabOffset.clear();
        if (grab.node < 0 || grab.node >= int(mAt.size())) return;
        const Vec centre = mAt[grab.node];
        for (int i = 0; i < int(mAt.size()); ++i)
        {
            const Vec away = mAt[i] - centre;
            const float size = length(away);
            if (i % nodes < 2 || size > .06f) continue;
            mGrabbed.push_back({i, std::pow(1.f - size / .06f, .7f)});
            mGrabOffset.push_back(away);
        }
    }

    void advance(float h, Vec down, const Air& air, const std::vector<Ball>& body,
                 const Settings& set, const Nature& kind, const Grab& grab)
    {
        const float wet = std::clamp(air.wet, 0.f, 1.f);
        const float grams = (std::min)(share(set.weight, .5f) * (1.f + wet * .9f), 1.8f);
        const float flex = share(set.flex, .6f), settle = share(set.settle, .4f), pin = share(set.hold, .08f);
        const float light = 1.f / (.35f + grams * 1.5f);
        const float catching = share(set.wind, .5f) * light * (1.f - .55f * wet);
        const float drag = std::exp(-(1.f + 6.5f * settle*settle + 1.2f * wet) * (.55f + .45f * light) * h);
        const float rope = std::clamp(kind.rope * (1.55f - flex), .03f, .92f);
        const float shape = kind.spring * (.25f + 2.2f * (1.f - flex) * (1.f - flex)) * (1.f - .35f * wet);
        const float give = kind.give * (.4f + 1.1f * flex) * (1.f + wet * .4f);
        const float flutter = kind.flutter * (.5f + flex * .7f);
        const float heft = 9.81f * (.55f + .75f * grams);
        const float blow = length(air.wind);
        const Vec side = blow > .02f ? unit(cross(air.wind, {0.f, 1.f, 0.f}), {1.f, 0.f, 0.f}) : Vec{};
        mClock += h;
        const int count = strands();
        // Pulling one strand along its neighbours does not depend on the length of a step.
        const float along = 1.f - std::pow(1.f - rope * .5f, h * 120.f);

        for (int s = 0; s < count; ++s)
        {
            const float odd = mOdd[s], each = .82f + .36f * odd, shift = odd * 37.1f;
            const float stays = (std::max)(pin * .8f, mHeld[s]);
            const int base = s * nodes;
            for (int i = 0; i < nodes; ++i)
            {
                const int a = base + i;
                const float u = float(i) / float(nodes - 1), loose = smooth(stays, stays + .22f, u);
                mBefore[a] = mAt[a];
                if (!i || loose <= 0.f) { mAt[a] = mBefore[a] = mRest[a]; mSpeed[a] = {}; continue; }
                const Vec off = mAt[a] - mRest[a];
                const float pull = (heft / (mAlong[a] + .03f) + shape) * each;
                // Swung far out, hair meets more and more resistance, so that
                // a lock never stands on end.
                const float wide = (std::max)(0.f, length(off) / (mAlong[a] + .04f) - .4f);
                Vec speed = mSpeed[a] * (drag * (wide > 0.f ? std::exp(-16.f * wide * h) : 1.f));
                Vec push = Vec{-pull * off.x, -pull * off.y * .9f, -pull * off.z} + (down - mHang[a]) * heft - off * (pull * wide * 3.f);
                if (blow > .02f)
                {
                    // Ripples travel down the hair; each strand is a little out of step.
                    const float wave = mClock * (5.5f + blow * .75f) - mAlong[a] * 26.f + shift;
                    const float rip = std::sin(wave) * .6f + std::sin(wave * 1.73f + shift * 2.f) * .4f;
                    Vec gust = air.wind + side * (rip * blow * .55f * flutter);
                    gust.y += blow * (.10f + .26f * flutter * std::sin(wave * .63f + shift));
                    const Vec past = gust - speed;
                    const float force = (std::min)(catching * (1.15f + .22f * length(past)) * (.35f + .65f * u), .5f / h);
                    push = push + Vec{past.x, past.y * .8f, past.z} * force;
                }
                speed = (speed + push * h) * (loose < 1.f ? std::pow(loose, h * 60.f) : 1.f);
                mAt[a] = mAt[a] + speed * h;
            }
            // How rope-like it is, measured from its styled shape.
            for (int i = nodes - 2; i > 0; --i)
            {
                const int a = base + i;
                const Vec between = (mAt[a-1] - mRest[a-1] + mAt[a+1] - mRest[a+1]) * .5f;
                mAt[a] = mAt[a] + (between - (mAt[a] - mRest[a])) * along;
            }
        }
        together(h);
        for (std::size_t i = 0; i < mGrabbed.size(); ++i)
        {
            Vec& at = mAt[mGrabbed[i].first];
            at = at + (grab.to + mGrabOffset[i] - at) * ((1.f - std::pow(.78f, h * 120.f)) * mGrabbed[i].second);
        }
        if (kind.apart > 0.f) bump(kind.apart);

        for (int s = 0; s < count; ++s)
        {
            const int base = s * nodes;
            for (int again = 0; again < 2; ++again)
                for (int i = 1; i < nodes; ++i)
                {
                    const int a = base + i;
                    const Vec d = mAt[a] - mAt[a-1];
                    const float size = length(d), want = std::clamp(size, mSize[a] * (1.f - give * 1.6f), mSize[a] * (1.f + give));
                    if (size < 1.e-7f || want == size) continue;
                    const Vec e = d * ((size - want) / size);
                    const float above = i < 2 ? 0.f : .35f;
                    mAt[a] = mAt[a] - e * (1.f - above);
                    mAt[a-1] = mAt[a-1] + e * above;
                }
            collide(base, body);
            // A fork stays on the strand it comes from.
            if (mParent[s] >= 0)
                for (int i = 1; i < nodes && mAlong[base + i] <= mFork[s] + 1.e-4f; ++i)
                {
                    const int from = mParent[s] * nodes;
                    int n = 0;
                    while (n < nodes - 2 && mAlong[from + n + 1] < mAlong[base + i]) ++n;
                    const float t = std::clamp((mAlong[base + i] - mAlong[from + n]) / (std::max)(mSize[from + n + 1], 1.e-6f), 0.f, 1.f);
                    mAt[base + i] = mRest[base + i] + mix(mAt[from + n] - mRest[from + n], mAt[from + n + 1] - mRest[from + n + 1], t);
                }
        }
        const float per = 1.f / h;
        for (std::size_t i = 0; i < mAt.size(); ++i)
        {
            Vec speed = (mAt[i] - mBefore[i]) * per;
            const float size = length(speed);
            mSpeed[i] = size > 9.f ? speed * (9.f / size) : speed;
        }
    }

    // Out of the body, and a little round it towards home: hair is slippery.
    static Vec slide(Vec out, float much, Vec home)
    {
        const Vec side = home - out * dot(home, out);
        const float size = length(side);
        return size > 1.e-5f ? out * much + side * ((std::min)(much, size) / size) : out * much;
    }
    // Moves a node out of the body. It stops there and rubs, and goes along a
    // little with what pushed it, but is never thrown.
    void touch(int a, Vec out, float much, Vec step)
    {
        Vec went = mAt[a] - mBefore[a];
        went = (went - out * (std::min)(0.f, dot(went, out))) * .84f + out * (much * .2f);
        mAt[a] = mAt[a] + step;
        mBefore[a] = mAt[a] - went;
    }
    // Hair rests on the body and arms push it aside. Half way between two
    // nodes counts too, or an arm would slip through long hair.
    void collide(int base, const std::vector<Ball>& body)
    {
        Vec low = mAt[base], high = low;
        for (int i = 1; i < nodes; ++i)
        {
            const Vec p = mAt[base + i];
            low = {(std::min)(low.x, p.x), (std::min)(low.y, p.y), (std::min)(low.z, p.z)};
            high = {(std::max)(high.x, p.x), (std::max)(high.y, p.y), (std::max)(high.z, p.z)};
        }
        for (std::size_t b = 0; b < mBalls; ++b)
        {
            // Cheap tests first: most hair is nowhere near most of the body.
            const Vec c = body[b].centre;
            const float reach = (std::max)({body[b].radius.x, body[b].radius.y, body[b].radius.z}) + .01f;
            if (c.x + reach < low.x || c.x - reach > high.x || c.y + reach < low.y || c.y - reach > high.y
                || c.z + reach < low.z || c.z - reach > high.z) continue;
            // Blown right round to the far side, it comes home through the
            // body instead of hanging there. An arm carries hair a little further.
            const auto lost = [&](Vec now, Vec home)
            {
                const Vec gone = now - home;
                return dot(now - c, home - c) < 0.f && (!body[b].limb || dot(gone, gone) > .16f * .16f);
            };
            // Much hair is made running a little through the shoulders. Close
            // to home it may sink back in, or it would stay lying on top.
            const auto room = [&](float fitted, Vec now, Vec home)
            {
                return fitted < 0.f && !body[b].limb ? fitted - (std::max)(0.f, .03f - length(now - home)) * .6f : fitted;
            };
            for (int i = 1; i < nodes; ++i)
            {
                const int a = base + i;
                Vec out;
                Vec away = mAt[a] - c;
                if (dot(away, away) < reach * reach && !lost(mAt[a], mRest[a]))
                {
                    const float deep = body[b].distance(mAt[a], out), allowed = room(mDeep[a*mBalls + b], mAt[a], mRest[a]);
                    if (deep < allowed)
                    {
                        // Rubs on the shoulders and back.
                        const float much = (std::min)(allowed - deep, .03f);
                        touch(a, out, much, slide(out, much, mRest[a] - mAt[a]));
                    }
                }
                if (i < 2 || mSize[a] < .03f || mBeside[a / nodes][0] >= 0) continue;
                const Vec middle = (mAt[a] + mAt[a-1]) * .5f, home = (mRest[a] + mRest[a-1]) * .5f;
                away = middle - c;
                if (dot(away, away) >= reach * reach) continue;
                const float deep = body[b].distance(middle, out), allowed = room(mBetween[a*mBalls + b], middle, home);
                if (deep >= allowed || lost(middle, home)) continue;
                const float much = (std::min)(allowed - deep, .03f);
                const Vec step = slide(out, much, home - middle);
                touch(a, out, much, step);
                touch(a - 1, out, much, step);
            }
        }
    }

    // The strands of one solid piece move together, or it would tear.
    void together(float h)
    {
        const float much = 1.f - std::exp(-h * 14.f);
        mSpare.resize(mAt.size());
        for (int again = 0; again < 3; ++again)
        {
            for (std::size_t i = 0; i < mAt.size(); ++i) mSpare[i] = mAt[i] - mRest[i];
            for (int s = 0; s < strands(); ++s)
            {
                if (mBeside[s][0] < 0) continue;
                for (int i = 1; i < nodes; ++i)
                {
                    Vec sum;
                    int count = 0;
                    for (const int other : mBeside[s]) if (other >= 0) { sum = sum + mSpare[other*nodes + i]; ++count; }
                    const int a = s * nodes + i;
                    // Mostly their places even out. As speed it would add up,
                    // because not every neighbour pulls back, and never stop.
                    const Vec step = (sum * (1.f / float(count)) - mSpare[a]) * much;
                    mAt[a] = mAt[a] + step;
                    mBefore[a] = mBefore[a] + step * .7f;
                }
            }
        }
    }

    // Ropes do not pass through each other, unless they were styled that close.
    void bump(float apart)
    {
        constexpr int cells = 4096;
        const float size = 1.f / (apart * 1.4f);
        mCellHead.assign(cells, -1);
        mCellNext.assign(mAt.size(), -1);
        for (int a = 0; a < int(mAt.size()); ++a)
        {
            if (a % nodes < 3) continue;
            const std::uint32_t x = std::uint32_t(int(std::floor(mAt[a].x * size))), y = std::uint32_t(int(std::floor(mAt[a].y * size))),
                z = std::uint32_t(int(std::floor(mAt[a].z * size)));
            const int cell = int((x * 73856093u ^ y * 19349663u ^ z * 83492791u) % std::uint32_t(cells));
            for (int b = mCellHead[cell], seen = 0; b >= 0 && seen < 16; b = mCellNext[b], ++seen)
            {
                if (a / nodes == b / nodes) continue;
                const Vec d = mAt[a] - mAt[b];
                const float now = length(d);
                if (now > apart || now < 1.e-6f) continue;
                const float want = (std::min)(apart, length(mRest[a] - mRest[b]));
                if (now >= want) continue;
                const Vec e = d * ((want - now) / now * .28f);
                mAt[a] = mAt[a] + e;
                mAt[b] = mAt[b] - e;
            }
            mCellNext[a] = mCellHead[cell];
            mCellHead[cell] = a;
        }
    }
};

// How one step of a strand has moved and turned since it was fitted.
inline Frame bend(const std::vector<Vec>& rest, const std::vector<Vec>& now, int strand, int i)
{
    const int base = strand * nodes, a = base + (std::max)(0, i - 1), b = base + (std::min)(nodes - 1, i + 1);
    const Vec from = unit(rest[b] - rest[a]), to = unit(now[b] - now[a], from);
    const Vec w = cross(from, to);
    const float c = (std::max)(-.9f, dot(from, to)), k = 1.f / (1.f + c);
    Frame out;
    out.x = {c + w.x*w.x*k, w.z + w.x*w.y*k, w.x*w.z*k - w.y};
    out.y = {w.x*w.y*k - w.z, c + w.y*w.y*k, w.x + w.y*w.z*k};
    out.z = {w.y + w.x*w.z*k, w.y*w.z*k - w.x, c + w.z*w.z*k};
    out.o = now[base + i] - out.turn(rest[base + i]);
    return out;
}
// The same for a strand beside it that moves along: it bends about its own line.
inline Frame ride(Frame guide, Vec shift, Vec own)
{
    guide.o = own + shift - guide.turn(own);
    return guide;
}
}
