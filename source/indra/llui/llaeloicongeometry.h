/** Portable icon curves and anti-aliased stroke mesh. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloicons.h"
#include <cmath>
#include <cstdlib>
#include <vector>

namespace AeloIconGeometry
{
struct Point { float x = 0.f, y = 0.f; };
inline Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
inline Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
inline Point operator*(Point a, float b) { return {a.x * b, a.y * b}; }
inline float dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
inline float length(Point a) { return std::sqrt(dot(a, a)); }
inline Point unit(Point a) { const float d = length(a); return d > .0001f ? a * (1.f / d) : Point{}; }
inline Point normal(Point a) { return {-a.y, a.x}; }
struct Contour { std::vector<Point> points; bool closed = false; };
using Geometry = std::vector<Contour>;

inline void cubic(std::vector<Point>& points, Point a, Point b, Point c, Point d, int depth = 0)
{
    // Bound curve error on the 24-unit drawing board, including at high DPI.
    const Point chord = d - a;
    const float distance = std::max(std::abs(chord.x * (a.y - b.y) - chord.y * (a.x - b.x)),
        std::abs(chord.x * (a.y - c.y) - chord.y * (a.x - c.x)));
    if (depth >= 8 || (length(chord) > .001f && distance <= .045f * length(chord)))
    { points.push_back(d); return; }
    const Point ab = (a + b) * .5f, bc = (b + c) * .5f, cd = (c + d) * .5f;
    const Point abc = (ab + bc) * .5f, bcd = (bc + cd) * .5f, middle = (abc + bcd) * .5f;
    cubic(points, a, ab, abc, middle, depth + 1);
    cubic(points, middle, bcd, cd, d, depth + 1);
}

inline Geometry parse(const char* source)
{
    Geometry result;
    if (!source) return result;
    const char* cursor = source;
    Point point{}, previousControl{};
    char command = 0, previous = 0;
    const auto number = [&]() { while (*cursor == ' ' || *cursor == ',') ++cursor; char* end = nullptr;
        const float value = std::strtof(cursor, &end); cursor = end; return value; };
    const auto pair = [&]() { const float x = number(), y = number(); return Point{x, y}; };
    while (*cursor)
    {
        while (*cursor == ' ' || *cursor == ',') ++cursor;
        if (!*cursor) break;
        if (*cursor >= 'A' && *cursor <= 'Z') command = *cursor++;
        if (command == 'Z')
        {
            if (!result.empty()) { result.back().closed = true; point = result.back().points.front(); }
            previous = command; command = 0; continue;
        }
        const char* before = cursor;
        if (command == 'M') { point = pair(); result.push_back({{point}, false}); command = 'L'; previous = 'M'; }
        else if (result.empty()) break;
        else if (command == 'L') { point = pair(); result.back().points.push_back(point); previous = 'L'; }
        else if (command == 'H') { point.x = number(); result.back().points.push_back(point); previous = 'H'; }
        else if (command == 'V') { point.y = number(); result.back().points.push_back(point); previous = 'V'; }
        else if (command == 'C' || command == 'S')
        {
            const Point a = command == 'C' ? pair() : (previous == 'C' || previous == 'S' ? point * 2.f - previousControl : point);
            const Point b = pair(), end = pair();
            cubic(result.back().points, point, a, b, end); point = end; previousControl = b; previous = command;
        }
        else if (command == 'Q')
        {
            const Point control = pair(), end = pair();
            cubic(result.back().points, point, point + (control - point) * (2.f / 3.f),
                end + (control - end) * (2.f / 3.f), end);
            point = end; previousControl = control; previous = command;
        }
        else break;
        if (cursor == before) break; // bounded failure for an unsupported or incomplete path
    }
    for (auto& contour : result)
    {
        auto& points = contour.points;
        points.erase(std::unique(points.begin(), points.end(), [](Point a, Point b) { return length(a - b) < .001f; }), points.end());
        if (contour.closed && points.size() > 1 && length(points.front() - points.back()) < .001f) points.pop_back();
    }
    return result;
}

inline const Geometry& geometry(AeloIcons::Icon icon)
{
    // The catalog is immutable. Parse each definition once, never during hover/paint.
    static const auto cache = [] {
        std::array<Geometry, static_cast<std::size_t>(AeloIcons::Icon::Count)> value{};
        for (const auto& item : AeloIcons::definitions) value[static_cast<std::size_t>(item.id)] = parse(item.path);
        return value;
    }();
    const auto index = static_cast<std::size_t>(icon);
    return cache[index < cache.size() ? index : 0];
}

struct Vertex { Point point; float alpha; };

// Emit one continuous ribbon, with a transparent one-pixel fringe. No GL line
// widths or MSAA dependency; adjacent stroke segments share their exact joins.
template<typename Emit>
void mesh(const Geometry& shape, float scale, float width, float feather, Emit emit)
{
    const float half = width * .5f;
    const auto quad = [&](Point a, Point b, Point c, Point d, float first, float second) {
        emit(Vertex{a, first}, Vertex{b, first}, Vertex{c, second});
        emit(Vertex{c, second}, Vertex{b, first}, Vertex{d, second});
    };
    const auto cap = [&](Point center, Point direction) {
        constexpr int count = 10;
        const float angle = std::atan2(direction.y, direction.x);
        for (int i = 0; i < count; ++i)
        {
            constexpr float pi = 3.14159265358979323846f;
            const float a = angle - pi * .5f + pi * float(i) / float(count);
            const float b = angle - pi * .5f + pi * float(i + 1) / float(count);
            const Point na{std::cos(a), std::sin(a)}, nb{std::cos(b), std::sin(b)};
            const Point innerA = center + na * half, innerB = center + nb * half;
            emit(Vertex{center, 1.f}, Vertex{innerA, 1.f}, Vertex{innerB, 1.f});
            quad(innerA, innerB, center + na * (half + feather), center + nb * (half + feather), 1.f, 0.f);
        }
    };
    for (const auto& contour : shape)
    {
        const auto& points = contour.points; const auto count = points.size();
        if (count < 2) continue;
        const auto at = [&](std::size_t index) { return points[index % count] * scale; };
        const auto join = [&](std::size_t index) {
            const Point before = at(index == 0 ? count - 1 : index - 1), here = at(index), after = at(index + 1);
            if (!contour.closed && index == 0) return normal(unit(after - here));
            if (!contour.closed && index + 1 == count) return normal(unit(here - before));
            const Point a = normal(unit(here - before)), b = normal(unit(after - here));
            const Point bisector = unit(a + b);
            const float denominator = dot(bisector, b);
            return denominator > .1f ? bisector * std::min(2.f, 1.f / denominator) : b;
        };
        const auto end = contour.closed ? count : count - 1;
        for (std::size_t i = 0; i < end; ++i)
        {
            const Point a = at(i), b = at(i + 1), na = join(i), nb = join((i + 1) % count);
            quad(a + na * half, b + nb * half, a - na * half, b - nb * half, 1.f, 1.f);
            quad(a + na * half, b + nb * half, a + na * (half + feather), b + nb * (half + feather), 1.f, 0.f);
            quad(a - na * half, b - nb * half, a - na * (half + feather), b - nb * (half + feather), 1.f, 0.f);
        }
        if (!contour.closed)
        {
            cap(at(0), unit(at(0) - at(1)));
            cap(at(count - 1), unit(at(count - 1) - at(count - 2)));
        }
    }
}

// Fit the complete stroke, including caps and its AA fringe, into the icon's
// optical box. Acute arrows and open folders get the same clear edge padding
// as circles; no control has to clip the artwork to conceal an oversized join.
template<typename Emit>
void fittedMesh(const Geometry& shape, float size, float width, float feather, Emit emit)
{
    if (shape.empty() || size < 4.f) return;
    Point low{size * 2.f, size * 2.f}, high{-size, -size};
    mesh(shape, size / 24.f, width, feather, [&](Vertex a, Vertex b, Vertex c) {
        for (const auto& v : {a, b, c})
        {
            low.x = std::min(low.x, v.point.x); low.y = std::min(low.y, v.point.y);
            high.x = std::max(high.x, v.point.x); high.y = std::max(high.y, v.point.y);
        }
    });
    if (high.x <= low.x || high.y <= low.y) return;
    const float fit = std::min({1.f, (size - 1.f) / (high.x - low.x), (size - 1.f) / (high.y - low.y)});
    const Point offset{(size - (high.x + low.x) * fit) * .5f, (size - (high.y + low.y) * fit) * .5f};
    mesh(shape, size / 24.f, width, feather, [&](Vertex a, Vertex b, Vertex c) {
        a.point = a.point * fit + offset; b.point = b.point * fit + offset; c.point = c.point * fit + offset;
        emit(a, b, c);
    });
}

inline const std::vector<Vertex>& paintMesh(AeloIcons::Icon icon, float size, float width, float feather)
{
    struct Mesh { float size = 0.f, width = 0.f, feather = 0.f; std::vector<Vertex> vertices; };
    struct Slots { std::array<Mesh, 4> meshes; std::size_t next = 0; };
    // Four optical sizes per icon cover a toolbar, rail, caption row and title
    // simultaneously. Color/hover never invalidates geometry. The cache is
    // bounded and belongs to the drawing thread, including after DPI changes.
    static thread_local std::array<Slots, static_cast<std::size_t>(AeloIcons::Icon::Count)> cache{};
    const auto index = static_cast<std::size_t>(icon);
    auto& slots = cache[index < cache.size() ? index : 0];
    for (const auto& item : slots.meshes)
        if (item.size == size && item.width == width && item.feather == feather) return item.vertices;
    auto& item = slots.meshes[slots.next++ % slots.meshes.size()];
    item.size = size; item.width = width; item.feather = feather; item.vertices.clear();
    fittedMesh(geometry(icon), size, width, feather, [&](Vertex a, Vertex b, Vertex c) {
        item.vertices.push_back(a); item.vertices.push_back(b); item.vertices.push_back(c);
    });
    return item.vertices;
}
}
