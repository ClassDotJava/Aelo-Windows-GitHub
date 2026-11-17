/** Screen projection of a joint's 3D transform handles. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace RPPoser
{
struct Point
{
    float x = 0.f, y = 0.f;
};

inline Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
inline Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
inline Point operator*(Point point, float scale) { return {point.x * scale, point.y * scale}; }
inline float dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
inline float distanceSquared(Point a, Point b) { return dot(a - b, a - b); }

struct ProjectedAxis
{
    Point screen;
    float depth = 0.f;
};

struct RotationRing
{
    static constexpr int segments = 48;
    static constexpr float turn = 6.28318530718f;
    std::array<Point, segments + 1> points{};
    std::array<float, segments + 1> depth{};
    Point u, v;

    void build(ProjectedAxis first, ProjectedAxis second, float radius)
    {
        // Cache unit-circle samples once. No allocations or trig per ring segment.
        static const auto circle = [] {
            std::array<Point, segments + 1> result{};
            for (int i = 0; i <= segments; ++i)
            {
                const float angle = turn * static_cast<float>(i) / segments;
                result[i] = {std::cos(angle), std::sin(angle)};
            }
            return result;
        }();
        u = first.screen * radius;
        v = second.screen * radius;
        for (int i = 0; i <= segments; ++i)
        {
            const auto sample = circle[i];
            points[i] = u * sample.x + v * sample.y;
            depth[i] = first.depth * sample.x + second.depth * sample.y;
        }
    }

    float distanceTo(Point cursor, float& phase) const
    {
        float nearest = 1.e20f;
        for (int i = 0; i < segments; ++i)
        {
            const Point segment = points[i + 1] - points[i];
            const float length = dot(segment, segment);
            const float t = length > .0001f ?
                std::clamp(dot(cursor - points[i], segment) / length, 0.f, 1.f) : 0.f;
            const float distance = distanceSquared(cursor, points[i] + segment * t);
            if (distance < nearest)
            {
                nearest = distance;
                phase = turn * (static_cast<float>(i) + t) / segments;
            }
        }
        return nearest;
    }

    float dragRadians(float phase, Point delta) const
    {
        const Point major = dot(u, u) >= dot(v, v) ? u : v;
        const float span = dot(major, major);
        const float area = std::abs(u.x * v.y - u.y * v.x);
        // At a nearly edge-on angle the projected ring folds over itself.
        // Use its long direction so dragging still works at either tip.
        if (span > 4.f && area < .08f * span)
        {
            return std::clamp(dot(delta, major) / span, -.8f, .8f);
        }
        const Point tangent = u * -std::sin(phase) + v * std::cos(phase);
        const float length = dot(tangent, tangent);
        return length > 4.f ? std::clamp(dot(delta, tangent) / length, -.8f, .8f) : 0.f;
    }
};
}
