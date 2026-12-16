/** How a worn necklace hangs and swings, in metres. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelochainphysics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// A worn accessory is bent as one piece: whatever is at the top stays where
// it was fitted, and everything below follows a hanging line of weights. The
// line holds how far the piece has moved from its fitted pose, never the pose
// itself, so a wearer who stands still always sees exactly what they fitted,
// however their stance leans. No viewer or graphics dependencies.
namespace AeloHang
{
using AeloChain::Settings;
using AeloChain::Vec; // x: the wearer's left, y: up, z: forward

constexpr int nodes = 8;

inline Vec mix(Vec a, Vec b, float t) { return a + (b - a) * t; }
inline float dot(Vec a, Vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline float length(Vec v) { return std::sqrt(dot(v, v)); }
inline bool whole(Vec v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// Where the fitted piece is this frame, in world space (z up).
struct Body
{
    Vec top, bottom;             // the two ends of the hanging part, unbent
    Vec left, up, forward;       // unit axes of what it is worn on
};

struct Fit
{
    float length = .15f;         // the hanging part, top to bottom
    bool chest = true;           // rests against the body: swings off it, never into it
};

struct Shape
{
    // Node 0 is where the piece is held. Body axes, from the fitted pose.
    std::array<Vec, nodes + 1> offset{};
    std::array<Vec, nodes + 1> slope{};
    float most = 0.f;            // the largest offset
    float link = 0.f;            // height of one step

    void finish()
    {
        most = 0.f;
        for (int i = 1; i <= nodes; ++i) most = (std::max)(most, length(offset[i]));
        if (most < 5.e-5f || link <= 0.f) { const float size = link; *this = {}; link = size; return; }
        for (int i = 0; i <= nodes; ++i)
        {
            const int a = (std::max)(0, i - 1), b = (std::min)(nodes, i + 1);
            slope[i] = (offset[b] - offset[a]) * (1.f / (link * float(b - a)));
        }
    }
};

// The wind on a piece: light things fly, heavy ones hardly notice. Takes
// metres a second in body axes and gives an acceleration.
inline Vec blown(Vec wind, float grams)
{
    const float much = .22f * 36.f / std::sqrt((std::max)(5.f, grams)) * .5f;
    Vec out = wind * much;
    out.y = 0.f;
    const float size = length(out);
    return size > 9.f ? out * (9.f / size) : out;
}

class Strand
{
public:
    void reset(const Fit& fit)
    {
        setFit(fit);
        mAt.fill({});
        mSpeed.fill({});
        mStarted = false;
        mPhase = 0.f;
        mOwed = mOwedLow = {};
    }
    // A change in detail level may change the length a little. Keep swinging.
    void setFit(const Fit& fit)
    {
        mFit = fit;
        mFit.length = std::isfinite(fit.length) ? std::clamp(fit.length, .04f, .8f) : .15f;
    }
    void nudge(float sideways)
    {
        for (int i = 1; i <= nodes; ++i)
            mSpeed[i] = mSpeed[i] + Vec{sideways, 0.f, std::abs(sideways) * .3f} * ramp(i);
    }

    // tug: where to hold the lowest point, from the fitted pose (body axes).
    // air: how the wind pushes it (body axes).
    void step(float seconds, const Body& body, const Settings& settings, const Vec* tug = nullptr, Vec air = {}, float speed = 1.f)
    {
        if (!(seconds > 0.f) || !whole(body.top) || !whole(body.bottom) || !whole(body.left)
            || !whole(body.up) || !whole(body.forward)) return;
        // After a stall, carry on from here instead of replaying the gap.
        if (!mStarted || seconds > .25f)
        {
            mTop = body.top;
            mBottom = body.bottom;
            mTopSpeed = mBottomSpeed = {};
            mLean = lean(body);
            if (mStarted) { mAt.fill({}); mSpeed.fill({}); }
            mStarted = true;
            return;
        }
        // Only a change of the wearer's speed moves the necklace. A teleport
        // or a region border changes coordinates, not speed.
        const Vec topStep = body.top - mTop, bottomStep = body.bottom - mBottom;
        Vec topKick{}, bottomKick{};
        if (length(topStep) < 8.f && length(bottomStep) < 8.f)
        {
            const float follow = 1.f - std::exp(-seconds / .03f);
            topKick = kick(mTopSpeed, topStep * (1.f / seconds), follow);
            bottomKick = kick(mBottomSpeed, bottomStep * (1.f / seconds), follow);
        }
        mTop = body.top;
        mBottom = body.bottom;
        const auto local = [&body](Vec v) { return Vec{dot(v, body.left), dot(v, body.up), dot(v, body.forward)}; };
        topKick = local(topKick);
        bottomKick = local(bottomKick);

        // A stance that leans was fitted that way. A new lean swings the
        // necklace, which then comes back to its fitted place.
        const Vec now = lean(body);
        mLean = mLean + (now - mLean) * (1.f - std::exp(-seconds / .9f));
        Vec pull = (now - mLean) * 9.81f;
        // Bent well forwards, the chest no longer holds it up.
        if (mFit.chest) pull.z += 9.81f * (std::max)(0.f, now.z - .26f);

        if (whole(air)) pull = pull + air;

        const float grams = bounded(settings.grams, 36.f, 5.f, 80.f);
        const float stiff = 1.f - bounded(settings.flexibility, 64.f, 0.f, 100.f) * .01f;
        const float damping = bounded(settings.damping, 32.f, 0.f, 100.f) * .01f;
        const float drag = std::exp(-(1.6f + 9.f * damping) * std::sqrt(36.f / (grams + 6.f)) * tick);
        const float bob = grams / 6.f;
        const float hold = stiff * stiff * 420.f;

        // Faster is the same swing in less time, not a wider one.
        mPhase += seconds * bounded(speed, 1.f, .4f, 2.5f) / tick;
        const int steps = int(mPhase + 1.e-4f);
        mPhase = (std::max)(0.f, mPhase - float(steps));
        mOwed = mOwed + topKick;
        mOwedLow = mOwedLow + bottomKick;
        if (!steps) return;
        const float share = 1.f / float(steps);
        const Vec topShare = mOwed * share, bottomShare = mOwedLow * share;
        mOwed = mOwedLow = {};
        for (int i = 0; i < steps; ++i) advance(topShare, bottomShare, pull, drag, bob, hold, tug);
    }

    // clearance: metres to hold the lowest point off the body.
    Shape shape(float clearance = 0.f) const
    {
        Shape out;
        const float h = mFit.length / nodes;
        float rise = 0.f;
        for (int i = 1; i <= nodes; ++i)
        {
            Vec at = mAt[i];
            // Links do not stretch: what swings out also comes up.
            const float dx = mAt[i].x - mAt[i-1].x, dz = mAt[i].z - mAt[i-1].z;
            const float across = (std::min)(dx*dx + dz*dz, h*h*.8f);
            rise += h - std::sqrt(h*h - across);
            at.y += rise;
            // A chest is round: moving sideways over it also moves outwards.
            if (mFit.chest) at.z += .22f * std::abs(at.x);
            at.z += clearance * ramp(i);
            out.offset[i] = at;
        }
        out.link = h;
        out.finish();
        return out;
    }

private:
    static constexpr float tick = 1.f / 240.f;
    std::array<Vec, nodes + 1> mAt{}, mSpeed{};
    Fit mFit;
    Vec mTop, mBottom, mTopSpeed, mBottomSpeed, mLean, mOwed, mOwedLow;
    float mPhase = 0.f;
    bool mStarted = false;

    static float ramp(int i) { return float(i) / float(nodes); }
    static float bounded(float value, float fallback, float low, float high)
    {
        return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
    }
    // Straight down, seen along the body's sideways and forward axes.
    static Vec lean(const Body& body) { return {-body.left.z, 0.f, -body.forward.z}; }
    static Vec kick(Vec& known, Vec speed, float follow)
    {
        Vec change = (speed - known) * follow;
        known = known + change;
        const float size = length(change);
        return size > 2.5f ? change * (2.5f / size) : change;
    }

    void advance(Vec topKick, Vec bottomKick, Vec pull, float drag, float bob, float hold, const Vec* tug)
    {
        const float h = mFit.length / nodes;
        const float g = 9.81f / h;
        const auto old = mAt;
        for (int i = 1; i <= nodes; ++i)
        {
            const float mass = i == nodes ? 1.f + bob : 1.f;
            const float above = float(nodes - i + 1) + bob, below = float(nodes - i) + bob;
            const float a = g * above / mass, b = i == nodes ? 0.f : g * below / mass;
            const Vec kicked = mix(topKick, bottomKick, ramp(i));
            Vec& v = mSpeed[i];
            v = v - kicked;
            v.x += (a * (old[i-1].x - old[i].x) + pull.x - hold * old[i].x) * tick;
            v.z += (a * (old[i-1].z - old[i].z) + pull.z - hold * old[i].z) * tick;
            // Thrown upwards it falls back; neighbouring links go along.
            const float low = i < nodes ? old[i+1].y : old[i].y;
            v.y += (700.f * (old[i-1].y + low - 2.f*old[i].y) - 9.81f - hold * old[i].y) * tick;
            if (b > 0.f)
            {
                v.x += b * (old[i+1].x - old[i].x) * tick;
                v.z += b * (old[i+1].z - old[i].z) * tick;
            }
            if (tug)
            {
                const Vec to = *tug * ramp(i) - old[i];
                v.x += (900.f * to.x - 50.f * v.x) * tick;
                v.z += (900.f * to.z - 50.f * v.z) * tick;
            }
            // Links that lie on the body rub against it, and a wide swing
            // meets more and more resistance.
            const float rub = mFit.chest ? 5.f / (1.f + 400.f * old[i].z) : 0.f;
            const float wide = (std::max)(0.f, std::abs(old[i].x) / (h * float(i)) - .2f);
            const float high = (std::max)(0.f, std::abs(old[i].z) / (h * float(i)) - .2f);
            v.x -= (rub * v.x + 900.f * wide * old[i].x) * tick;
            v.z -= 900.f * high * old[i].z * tick;
            v = v * drag;
            mAt[i] = old[i] + v * tick;
        }
        for (int i = 1; i <= nodes; ++i)
        {
            Vec& p = mAt[i];
            Vec& v = mSpeed[i];
            const float depth = h * float(i);
            // Links only pull: lifted, it drops back and stops, with a little
            // of that landing turned into a bounce off the body.
            if (p.y <= 0.f)
            {
                if (v.y < -.25f) v.z -= .18f * v.y * ramp(i);
                p.y = 0.f;
                v.y = (std::max)(0.f, v.y);
            }
            limit(p.y, v.y, 0.f, .16f * depth);
            limit(p.x, v.x, -.48f * depth, .48f * depth);
            limit(p.z, v.z, mFit.chest ? 0.f : -.48f * depth, .44f * depth);
        }
    }
    static void limit(float& at, float& speed, float low, float high)
    {
        if (at < low) { at = low; speed = (std::max)(speed, -.2f * speed); }
        else if (at > high) { at = high; speed = (std::min)(speed, -.2f * speed); }
    }
};

// Bends one point of the piece. Found once for each point: how far down the
// line it hangs, and whether it is on the side that can leave the body.
struct Hold
{
    float at = 0.f;              // 0 (held) to nodes (lowest)
    float front = 1.f;
};

struct Bounds
{
    float top = 0.f, bottom = 0.f, back = 0.f, front = 0.f; // body axes
    float pinned = .15f;         // share of the height held still at the top
    bool chest = true;

    float start() const { return top - (top - bottom) * pinned; }
    float hanging() const { return (std::max)(.005f, start() - bottom); }
    Hold hold(float up, float forward) const
    {
        Hold result;
        result.at = std::clamp((start() - up) / hanging(), 0.f, 1.f) * float(nodes);
        // The part behind the neck stays on the neck.
        if (chest && front - back > .05f)
        {
            const float t = std::clamp(((forward - back) / (front - back) - .18f) / .37f, 0.f, 1.f);
            result.front = t * t * (3.f - 2.f * t);
        }
        return result;
    }
};

// One of several necklaces worn together. Heights and depths are those of the
// fitted line at each step, measured on the same chest for all of them.
struct Layer
{
    std::array<float, nodes + 1> height{}, depth{};
    float right = -1.f, left = 1.f;  // how far it reaches to each side
    int group = -1;                  // chains of one item were fitted to each other
    Shape* shape = nullptr;

    // How far forward it is at some height, with what it is doing now.
    bool at(float up, float& forward, bool fitted = false) const
    {
        const auto moved = [&](int i) { return fitted ? Vec{} : shape->offset[i]; };
        for (int i = 0; i < nodes; ++i)
        {
            const float a = height[i] + moved(i).y, b = height[i+1] + moved(i+1).y;
            if (up > a + 1.e-4f || up < b - 1.e-4f) continue;
            const float t = std::clamp((a - up) / (std::max)(1.e-5f, a - b), 0.f, 1.f);
            forward = (depth[i] + moved(i).z) * (1.f - t) + (depth[i+1] + moved(i+1).z) * t;
            return true;
        }
        return false;
    }
    // Side by side they never meet.
    bool beside(const Layer& other) const
    {
        const float shared = (std::min)(left, other.left) - (std::max)(right, other.right);
        return shared < .35f * (std::min)(left - right, other.left - other.right);
    }
};

// Each one rests on the ones under it. Only ever adds room, and only where
// two of them would pass through each other.
inline void apart(std::vector<Layer>& layers, float gap)
{
    if (layers.size() < 2) return;
    // Who is on top was decided when they were fitted.
    const auto over = [](const Layer& a, const Layer& b)
    {
        const float top = (std::min)(a.height.front(), b.height.front()), low = (std::max)(a.height.back(), b.height.back());
        const auto mean = [&](const Layer& each)
        {
            float sum = 0.f, count = 0.f;
            for (int i = 0; i <= nodes; ++i)
                if (each.height[i] <= top + .01f && each.height[i] >= low - .01f) { sum += each.depth[i]; count += 1.f; }
            return count > 0.f ? sum / count : each.depth[nodes / 2];
        };
        const float apart = mean(a) - mean(b);
        // At the same depth the longer one hangs over the shorter one.
        return std::abs(apart) > .001f ? apart > 0.f : a.height.back() < b.height.back();
    };
    for (std::size_t i = 1; i < layers.size(); ++i)
        for (std::size_t k = i; k > 0 && over(layers[k-1], layers[k]); --k) std::swap(layers[k-1], layers[k]);
    for (std::size_t k = 1; k < layers.size(); ++k)
    {
        auto& mine = layers[k];
        std::array<float, nodes + 1> room{};
        bool any = false;
        for (std::size_t under = 0; under < k; ++under)
        {
            if (mine.beside(layers[under])) continue;
            const bool one = mine.group >= 0 && mine.group == layers[under].group;
            for (int i = 1; i <= nodes; ++i)
            {
                float other = 0.f, fitted = 0.f;
                if (!layers[under].at(mine.height[i] + mine.shape->offset[i].y, other)) continue;
                // One item keeps the distances it was made with.
                if (one && !layers[under].at(mine.height[i], fitted, true)) continue;
                const float room0 = one ? (std::min)(gap, mine.depth[i] - fitted) : gap;
                const float want = other + room0 - (mine.depth[i] + mine.shape->offset[i].z);
                // Far apart is another part of the body, not a crossing.
                if (want <= 1.e-6f || want > .12f) continue;
                room[i] = (std::max)(room[i], (std::min)(want, .06f));
                any = true;
            }
        }
        if (!any) continue;
        // Ease into it, so that no link jumps.
        for (int i = 1; i <= nodes; ++i) room[i] = (std::max)(room[i], room[i-1] * .72f);
        for (int i = nodes - 1; i > 0; --i) room[i] = (std::max)(room[i], room[i+1] * .72f);
        for (int i = 1; i <= nodes; ++i) mine.shape->offset[i].z += room[i];
        mine.shape->finish();
    }
}

// Where the front of a piece lies at each step, unbent: its left and right side.
struct Lies
{
    std::array<Vec, nodes + 1> left{}, right{};
};
// It slides over the body instead of through it. Where it was fitted a little
// into the body it may stay. Ball is a part of the body with a distance().
template<class Ball> void cushion(Shape& shape, const Lies& lies, const std::vector<Ball>& body)
{
    if (shape.most == 0.f) return;
    std::array<float, nodes + 1> room{};
    bool any = false;
    for (int i = 1; i <= nodes; ++i)
        for (const Vec rest : {lies.left[i], lies.right[i], (lies.left[i] + lies.right[i]) * .5f})
        {
            float push = 0.f;
            for (int again = 0; again < 2; ++again)
                for (const auto& ball : body)
                {
                    Vec out;
                    const float fitted = (std::min)(.003f, ball.distance(rest, out));
                    const float deep = fitted - ball.distance(rest + shape.offset[i] + Vec{0.f, 0.f, push}, out);
                    // Only what faces forward can carry it.
                    const float faces = std::clamp((out.z - .1f) * 5.f, 0.f, 1.f);
                    if (deep > 1.e-5f && faces > 0.f) push += (std::min)(deep / (std::max)(out.z, .35f), .05f) * faces;
                }
            if (!(push > 0.f)) continue;
            room[i] = (std::max)(room[i], (std::min)(push, .08f));
            any = true;
        }
    if (!any) return;
    for (int i = 1; i <= nodes; ++i) room[i] = (std::max)(room[i], room[i-1] * .72f);
    for (int i = nodes - 1; i > 0; --i) room[i] = (std::max)(room[i], room[i+1] * .72f);
    for (int i = 1; i <= nodes; ++i) shape.offset[i].z += room[i];
    shape.finish();
}

inline Vec offsetAt(const std::array<Vec, nodes + 1>& line, const Hold& hold)
{
    const int i = (std::min)(int(hold.at), nodes - 1);
    Vec out = mix(line[i], line[i + 1], hold.at - float(i));
    out.z *= hold.front;
    return out;
}
// The small turn that goes with a slope, to keep highlights right.
inline Vec turned(Vec normal, Vec slope)
{
    // The hanging direction is down: it turns towards the slope.
    const Vec w{-slope.z, 0.f, slope.x};
    return {normal.x + w.y*normal.z - w.z*normal.y,
            normal.y + w.z*normal.x - w.x*normal.z,
            normal.z + w.x*normal.y - w.y*normal.x};
}
}
