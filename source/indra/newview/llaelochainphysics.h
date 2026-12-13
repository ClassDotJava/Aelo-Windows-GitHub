/** Wearer-local necklace motion, in metres. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace AeloChain
{
// World-aligned axes: right, down, forward. No viewer or graphics dependencies.
struct Vec
{
    float x = 0, y = 0, z = 0;
    constexpr Vec operator+(Vec v) const { return {x + v.x, y + v.y, z + v.z}; }
    constexpr Vec operator-(Vec v) const { return {x - v.x, y - v.y, z - v.z}; }
    constexpr Vec operator*(float s) const { return {x * s, y * s, z * s}; }
};

struct Settings
{
    float grams = 36.f;
    float flexibility = 64.f;
    float damping = 32.f;
    bool enabled = true;
};

// Reduced position-based dynamics. Simulate the bail and suspended weight,
// then distribute the slack of each half over its links at constant curvature.
// This avoids iterating 40 nearly rigid contacts per substep and guarantees
// equal link lengths even with a heavy pendant or a sudden change of direction.
class Solver
{
public:
    static constexpr int count = 40;
    static constexpr int middle = count / 2;
    static constexpr int pendant = count + 1;
    using Points = std::array<Vec, count + 2>;
    Points points{};

    void reset(Vec left, Vec right, float halfLength, float drop)
    {
        mLength = bounded(halfLength, .255f, .001f, 2.f);
        mDrop = bounded(drop, .055f, .001f, 1.f);
        if (!valid(left) || !valid(right))
        {
            left = {-.110f, .087f, 0};
            right = {.110f, .087f, 0};
        }
        neutral(left, right);
    }

    void nudge(float horizontalSpeed = .7f)
    {
        nudge(Vec{bounded(horizontalSpeed, 0.f, -2.f, 2.f), 0.f, 0.f});
    }

    void nudge(Vec impulse)
    {
        if (!valid(impulse)) return;
        impulse = limited(impulse, 2.f);
        mJewel.velocity = limited(mJewel.velocity + impulse, 4.f);
        mBail.velocity = limited(mBail.velocity + impulse * .45f, 4.f);
    }

    void step(float seconds, Vec left, Vec right, const Settings& settings, const Vec* grab = nullptr)
    {
        if (!valid(left) || !valid(right)) return;
        // Suspend, teleport, remount and disable never carry an impulse over.
        if (!settings.enabled || !mReady || !(seconds >= 0.f && seconds <= .125f)
            || length(left - mLeft) > .5f || length(right - mRight) > .5f)
        {
            neutral(left, right);
            return;
        }
        const float grams = bounded(settings.grams, 36.f, 5.f, 80.f);
        const float flex = bounded(settings.flexibility, 64.f, 0.f, 100.f) * .01f;
        const float damping = bounded(settings.damping, 32.f, 0.f, 100.f) * .01f;
        // For the same surface resistance a heavier pendant carries farther.
        const float drag = std::exp(-(1.f + 8.f * damping) * std::sqrt(36.f / grams) * tick);
        const float rigidity = (1.f - flex) * (1.f - flex);
        const float bend = (12.f + 330.f * rigidity) * (50.f / (grams + 14.f)) * tick * tick;
        const bool holding = grab && valid(*grab);

        // Interpolate the pins at the fixed simulation times rather than
        // applying the entire frame's movement on the first substep.
        const double frameTicks = 120. * seconds;
        const double available = mPhase + frameTicks;
        const int steps = seconds > 0.f ? int(available + 1.e-6) : 0;
        for (int i = 1; i <= steps; ++i)
        {
            const float t = std::clamp(float((i - mPhase) / frameTicks), 0.f, 1.f);
            const Vec a = mLeft + (left - mLeft) * t;
            const Vec b = mRight + (right - mRight) * t;
            const Vec origin = (a + b) * .5f;
            const Vec shift = origin - mOrigin;
            const Vec half = (b - a) * .5f;
            const Vec rest = restPosition(half);
            const Vec oldBail = mBail.position - shift, oldJewel = mJewel.position - shift;
            advance(mBail, shift, drag);
            advance(mJewel, shift, drag);
            // Bend resistance is local to the moving mounting points.
            mBail.position = mBail.position + (rest - mBail.position) * bend;
            const Vec straight = mBail.position + down * mDrop;
            mJewel.position = mJewel.position + (straight - mJewel.position) * (.4f * bend);
            if (holding)
            {
                const Vec target = limited(*grab - origin, mLength + mDrop);
                mJewel.position = mJewel.position + limited(target - mJewel.position, .035f) * .54f;
            }
            project(mBail.position, mJewel.position, half, grams / (grams + 14.f));
            mBail.velocity = limited((mBail.position - oldBail) * (1.f / tick), 4.f);
            mJewel.velocity = limited((mJewel.position - oldJewel) * (1.f / tick), 4.f);
            mOrigin = origin;
        }
        mPhase = (std::max)(0., available - steps);
        mLeft = left;
        mRight = right;
        publish();
    }

private:
    static constexpr float tick = 1.f / 120.f;
    static constexpr Vec down{0.f, 1.f, 0.f};
    struct Particle
    {
        Vec position, velocity;
    };
    Particle mBail, mJewel;
    Vec mLeft, mRight, mOrigin;
    double mPhase = 0.;
    float mLength = .255f, mDrop = .055f;
    bool mReady = false;

    static float bounded(float value, float fallback, float low, float high)
    {
        return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
    }
    static bool valid(Vec v)
    {
        return std::abs(v.x) < 1.e7f && std::abs(v.y) < 1.e7f && std::abs(v.z) < 1.e7f;
    }
    static float dot(Vec a, Vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
    static float length(Vec v) { return std::sqrt(dot(v, v)); }
    static Vec unit(Vec v, Vec fallback)
    {
        const float d = length(v);
        return d > 1.e-7f ? v * (1.f / d) : fallback;
    }
    static Vec limited(Vec v, float radius)
    {
        const float d = length(v);
        return d > radius ? v * (radius / d) : v;
    }
    static Vec perpendicular(Vec v)
    {
        const Vec u = unit(v, {1.f, 0.f, 0.f});
        return unit(down - u * u.y, {0.f, 0.f, 1.f});
    }
    static void advance(Particle& particle, Vec shift, float drag)
    {
        // Damping relative to the wearer, not to the region. A constant
        // walking velocity must not exert a permanent sideways force.
        particle.position = particle.position + (particle.velocity * tick - shift) * drag
                          + down * (9.81f * tick * tick);
    }
    float reach(Vec half) const
    {
        // Leave a little slack in the illustrated links at rest.
        return (std::max)(length(half), mLength * .991f);
    }
    Vec restPosition(Vec half) const
    {
        const float r = reach(half);
        return perpendicular(half) * std::sqrt((std::max)(0.f, r*r - dot(half, half)));
    }
    void neutral(Vec left, Vec right)
    {
        mLeft = left;
        mRight = right;
        mOrigin = (left + right) * .5f;
        mPhase = 0.;
        mBail = {restPosition((right - left) * .5f), {}};
        mJewel = {mBail.position + down * mDrop, {}};
        mReady = true;
        publish();
    }
    // Closest point in the intersection of the two reach spheres. A single
    // symmetric projection avoids a bias towards the last pin processed.
    Vec supported(Vec p, Vec half) const
    {
        const float r = reach(half);
        // Keep the bail below the pins even if the body is animated abruptly.
        const Vec fall = perpendicular(half);
        const float drop = std::sqrt((std::max)(0.f, r*r - dot(half, half)));
        p = p + fall * (std::max)(0.f, .32f * drop - dot(p, fall));
        if (dot(p, half) < 0.f) half = half * -1.f;
        const Vec q = limited(p + half, r) - half;
        if (dot(q - half, q - half) <= r*r) return q;
        const Vec axis = unit(half, {1.f, 0.f, 0.f});
        return unit(p - axis * dot(p, axis), fall) * drop;
    }
    Vec suspension(Vec direction) const
    {
        // A real bail cannot flip through the front of the chain.
        direction = unit(direction, down);
        constexpr float limit = .32f;
        if (direction.y < limit)
            direction = unit({direction.x, 0.f, direction.z}, {1.f, 0.f, 0.f})
                      * std::sqrt(1.f - limit*limit) + down * limit;
        return direction * mDrop;
    }
    void project(Vec& bail, Vec& jewel, Vec half, float weight) const
    {
        for (int k = 0; k < 6; ++k)
        {
            const Vec delta = jewel - bail;
            const Vec error = delta - suspension(delta);
            bail = supported(bail + error * weight, half);
            jewel = jewel - error * (1.f - weight);
        }
        jewel = bail + suspension(jewel - bail);
    }
    static void strand(Points& out, Vec origin, Vec pin, Vec bail, Vec bow,
                       float halfLength, int first, int stride)
    {
        const Vec chord = bail - pin;
        const float d = length(chord);
        // N equal chords subtend 2a. Solve sin(a) / (N sin(a/N)) = d/L.
        // This is a bounded geometric projection, not a time integrator.
        const float ratio = std::clamp(d / halfLength, 0.f, 1.f);
        const Vec tangent = unit(chord, down);
        // Bow outwards, including when a sideways tug takes the bail directly
        // underneath one pin, where a gravity-only normal would flip sides.
        const Vec normal = unit(bow - tangent * dot(bow, tangent), perpendicular(chord));
        float lo = 0.f, hi = 3.14159265f;
        for (int i = 0; i < 17; ++i)
        {
            const float a = .5f * (lo + hi);
            if (std::sin(a) > ratio * middle * std::sin(a / middle)) lo = a;
            else hi = a;
        }
        const float angle = .5f * (lo + hi);
        const float stepAngle = angle * (2.f / middle);
        const float link = (std::max)(halfLength, d) / middle;
        Vec p = pin;
        for (int i = 1; i < middle; ++i)
        {
            const float theta = angle - (float(i) - .5f) * stepAngle;
            p = p + (tangent * std::cos(theta) + normal * std::sin(theta)) * link;
            out[first + i*stride] = origin + p;
        }
    }
    void publish()
    {
        const Vec origin = (mLeft + mRight) * .5f;
        const Vec half = (mRight - mLeft) * .5f;
        // At refresh rates above the solver rate, interpolate the remaining
        // fraction for display only. Never feed it back as a second impulse.
        const float remaining = float(mPhase) * tick;
        const Vec bail = supported(mBail.position + (mOrigin - origin) + mBail.velocity * remaining, half);
        const Vec drop = suspension(mJewel.position - mBail.position +
                                    (mJewel.velocity - mBail.velocity) * remaining);
        strand(points, origin, half * -1.f, bail, half * -1.f, mLength, 0, 1);
        strand(points, origin, half, bail, half, mLength, count, -1);
        points[0] = mLeft;
        points[count] = mRight;
        points[middle] = origin + bail;
        points[pendant] = origin + bail + drop;
    }

public:
    // Project motion into a fitted collar in chest coordinates. Enforce reach
    // from the farther pin before distributing the slack over the nearer one.
    // More clearance therefore lifts the pendant instead of stretching links.
    static Points fitted(float lateral, float outward, float clearanceCm)
    {
        constexpr float pin = .070f, chain = .245f, reach = .243f;
        constexpr float maxDepth = .227f;
        const float depth = .105f + bounded(clearanceCm, 0.f, -6.f, 12.f) * .01f;
        const float z = depth + bounded(outward, 0.f, 0.f, (std::min)(.07f, maxDepth-depth));
        const float span = std::sqrt(reach*reach - z*z - .040f*.040f) - pin;
        const float x = bounded(lateral, 0.f, -span, span);
        const float farPin = pin + std::abs(x);
        const float y = std::sqrt((std::max)(.040f*.040f, reach*reach - z*z - farPin*farPin));
        const Vec bail{x, y, z};
        Points result{};
        result[0] = {-pin, 0.f, 0.f};
        result[count] = {pin, 0.f, 0.f};
        result[middle] = bail;
        strand(result, {}, result[0], bail, {-.55f, 0.f, .83f}, chain, 0, 1);
        strand(result, {}, result[count], bail, {.55f, 0.f, .83f}, chain, count, -1);
        result[pendant] = bail + down * .044f;
        return result;
    }
};
}
