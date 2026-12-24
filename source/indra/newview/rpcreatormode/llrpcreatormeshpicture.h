/** Creator Mode: a small clay picture of a mesh, drawn away from the main thread.
 * Plain arithmetic with no viewer types, so it can be tested on its own. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace RPCreatorMeshPicture
{
struct Shape
{
    std::vector<float> points;          // x, y, z. Second Life axes: x is forward, y is left, z is up
    std::vector<std::uint32_t> corners; // three for each triangle
    std::vector<float> normals;         // one for each point, or none: then they are worked out here
};

struct Picture
{
    int size = 0;
    std::vector<std::uint8_t> pixels;   // red, green, blue, alpha, from the bottom row up
    bool empty() const { return pixels.empty(); }
};

namespace Detail
{
struct Vec { float x = 0.f, y = 0.f, z = 0.f; };
inline Vec operator-(const Vec& a, const Vec& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec cross(const Vec& a, const Vec& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec unit(const Vec& a)
{
    const float length = std::sqrt(dot(a, a));
    return length > 1e-12f ? Vec{a.x / length, a.y / length, a.z / length} : Vec{0.f, 0.f, 1.f};
}
}

// Seen from the front, turned a little and from slightly above, the way shop pictures are taken.
// The clay is grey, so whoever shows the picture can give it the theme's colour.
inline Picture draw(const std::vector<Shape>& shapes, int size, float turn = .42f, float tip = .16f)
{
    using namespace Detail;
    Picture out;
    if (size < 8 || size > 1024) return out;
    const int fine = size * 2; // four samples for every pixel
    const float cosTurn = std::cos(turn), sinTurn = std::sin(turn), cosTip = std::cos(tip), sinTip = std::sin(tip);
    // Across the picture, up it, and towards the eye.
    const auto seen = [&](const float* p) -> Vec
    {
        const float forward = p[0] * cosTurn - p[1] * sinTurn, side = p[0] * sinTurn + p[1] * cosTurn;
        return {side, p[2] * cosTip - forward * sinTip, forward * cosTip + p[2] * sinTip};
    };
    struct Ready { std::vector<Vec> at, normal; const std::vector<std::uint32_t>* corners; };
    std::vector<Ready> list;
    float lowX = std::numeric_limits<float>::max(), lowY = lowX, lowZ = lowX, highX = -lowX, highY = -lowX, highZ = -lowX;
    for (const auto& shape : shapes)
    {
        const std::size_t count = shape.points.size() / 3;
        if (!count || shape.corners.size() < 3) continue;
        Ready ready;
        ready.corners = &shape.corners;
        ready.at.resize(count);
        ready.normal.assign(count, Vec{});
        const bool own = shape.normals.size() == shape.points.size();
        for (std::size_t i = 0; i < count; ++i)
        {
            Vec at = seen(&shape.points[i * 3]);
            if (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z)) at = {};
            ready.at[i] = at;
            if (own) ready.normal[i] = seen(&shape.normals[i * 3]);
        }
        for (std::size_t k = 0; k + 2 < shape.corners.size(); k += 3)
        {
            const auto a = shape.corners[k], b = shape.corners[k + 1], c = shape.corners[k + 2];
            if (a >= count || b >= count || c >= count) continue;
            // Bigger triangles count for more, so flat areas stay flat.
            const Vec face = cross(ready.at[b] - ready.at[a], ready.at[c] - ready.at[a]);
            for (const auto corner : {a, b, c})
            {
                if (!own)
                {
                    ready.normal[corner].x += face.x;
                    ready.normal[corner].y += face.y;
                    ready.normal[corner].z += face.z;
                }
                const Vec& at = ready.at[corner];
                lowX = std::min(lowX, at.x); highX = std::max(highX, at.x);
                lowY = std::min(lowY, at.y); highY = std::max(highY, at.y);
                lowZ = std::min(lowZ, at.z); highZ = std::max(highZ, at.z);
            }
        }
        for (auto& normal : ready.normal) normal = unit(normal);
        list.push_back(std::move(ready));
    }
    if (list.empty() || !(highX >= lowX)) return out;
    const float span = std::max({highX - lowX, highY - lowY, 1e-5f});
    const float scale = float(fine) * .88f / span;
    const float midX = (lowX + highX) * .5f, midY = (lowY + highY) * .5f;

    std::vector<float> depth(std::size_t(fine) * fine, -std::numeric_limits<float>::max());
    std::vector<float> light(depth.size(), 0.f);
    const Vec key = unit({-.45f, .62f, .78f}), fill = unit({.85f, .12f, .45f}), rim = unit({.35f, .55f, -.65f});
    for (const auto& ready : list)
    {
        const auto& corners = *ready.corners;
        for (std::size_t k = 0; k + 2 < corners.size(); k += 3)
        {
            const std::uint32_t index[3] = {corners[k], corners[k + 1], corners[k + 2]};
            if (index[0] >= ready.at.size() || index[1] >= ready.at.size() || index[2] >= ready.at.size()) continue;
            float x[3], y[3], z[3];
            for (int i = 0; i < 3; ++i)
            {
                const Vec& at = ready.at[index[i]];
                x[i] = (at.x - midX) * scale + float(fine) * .5f;
                y[i] = (at.y - midY) * scale + float(fine) * .5f;
                z[i] = at.z;
            }
            const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
            if (std::abs(area) < 1e-9f) continue;
            const int left = std::max(0, int(std::floor(std::min({x[0], x[1], x[2]})))), right = std::min(fine - 1, int(std::ceil(std::max({x[0], x[1], x[2]}))));
            const int bottom = std::max(0, int(std::floor(std::min({y[0], y[1], y[2]})))), top = std::min(fine - 1, int(std::ceil(std::max({y[0], y[1], y[2]}))));
            const float per = 1.f / area;
            Vec flat = unit(cross(ready.at[index[1]] - ready.at[index[0]], ready.at[index[2]] - ready.at[index[0]]));
            Vec normals[3];
            float agree = 0.f;
            for (int i = 0; i < 3; ++i)
            {
                normals[i] = ready.normal[index[i]];
                if (const float alike = dot(normals[i], flat); std::isfinite(alike)) agree += alike;
            }
            // The mesh itself says which side is out.
            if (agree < 0.f) flat = {-flat.x, -flat.y, -flat.z};
            // Where the surface turns sharply, each side keeps its own light instead of a smear around the edge.
            for (auto& normal : normals)
                if (const float alike = dot(normal, flat); !std::isfinite(alike) || alike < .85f) normal = flat;
            // Clothes are thin: the inside is lit as well as the outside, only darker.
            const float shade = flat.z < 0.f ? .62f : 1.f;
            if (flat.z < 0.f) for (auto& normal : normals) normal = {-normal.x, -normal.y, -normal.z};
            for (int row = bottom; row <= top; ++row)
                for (int column = left; column <= right; ++column)
                {
                    const float px = float(column) + .5f, py = float(row) + .5f;
                    const float b = ((px - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (py - y[0])) * per;
                    const float c = ((x[1] - x[0]) * (py - y[0]) - (px - x[0]) * (y[1] - y[0])) * per;
                    const float a = 1.f - b - c;
                    if (a < -1e-4f || b < -1e-4f || c < -1e-4f) continue;
                    const float at = a * z[0] + b * z[1] + c * z[2];
                    const std::size_t cell = std::size_t(row) * fine + column;
                    if (at <= depth[cell]) continue;
                    depth[cell] = at;
                    Vec normal{a * normals[0].x + b * normals[1].x + c * normals[2].x,
                        a * normals[0].y + b * normals[1].y + c * normals[2].y,
                        a * normals[0].z + b * normals[1].z + c * normals[2].z};
                    normal = unit(normal);
                    const float bright = .20f + .62f * std::max(0.f, dot(normal, key)) + .16f * std::max(0.f, dot(normal, fill))
                        + .22f * std::pow(std::max(0.f, dot(normal, rim)), 2.f);
                    light[cell] = std::min(1.f, bright) * shade;
                }
        }
    }
    // Creases and the space between layers get darker, which is what makes it look solid.
    const float reach = std::max(2.f, float(fine) * .028f), deep = span * .045f;
    static constexpr float around[6][2] = {{1.f, 0.f}, {.87f, .5f}, {.5f, .87f}, {0.f, 1.f}, {-.5f, .87f}, {-.87f, .5f}};
    const auto there = [&](int column, int row) { return column >= 0 && row >= 0 && column < fine && row < fine; };
    std::vector<float> value(light);
    for (int row = 0; row < fine; ++row)
        for (int column = 0; column < fine; ++column)
        {
            const std::size_t cell = std::size_t(row) * fine + column;
            if (depth[cell] <= -std::numeric_limits<float>::max()) continue;
            float hidden = 0.f;
            for (int ring = 1; ring <= 2; ++ring)
                for (const auto& step : around)
                {
                    // Both sides of it count together, so a flat side that leans away stays one even shade.
                    const int x = int(std::lround(step[0] * reach * float(ring) * .6f)), y = int(std::lround(step[1] * reach * float(ring) * .6f));
                    if (!there(column + x, row + y) || !there(column - x, row - y)) continue;
                    const float one = depth[std::size_t(row + y) * fine + column + x] - depth[cell], two = depth[std::size_t(row - y) * fine + column - x] - depth[cell];
                    // Past the edge of the mesh there is nothing that could hide it.
                    const float ahead = std::max(one, -deep * 8.f) + std::max(two, -deep * 8.f);
                    if (ahead > 0.f && std::max(one, two) < deep * 8.f) hidden += std::min(1.f, ahead / deep);
                }
            value[cell] = light[cell] * (1.f - .55f * std::min(1.f, hidden / 24.f * 1.6f));
        }

    out.size = size;
    out.pixels.assign(std::size_t(size) * size * 4, 0);
    for (int row = 0; row < size; ++row)
        for (int column = 0; column < size; ++column)
        {
            float sum = 0.f;
            int hits = 0;
            for (int i = 0; i < 4; ++i)
            {
                const std::size_t cell = std::size_t(row * 2 + i / 2) * fine + column * 2 + i % 2;
                if (depth[cell] <= -std::numeric_limits<float>::max()) continue;
                sum += value[cell];
                ++hits;
            }
            if (!hits) continue;
            const float grey = std::pow(std::min(1.f, std::max(0.f, sum / float(hits))), .82f);
            auto* pixel = &out.pixels[(std::size_t(row) * size + column) * 4];
            pixel[0] = pixel[1] = pixel[2] = std::uint8_t(std::lround(grey * 255.f));
            pixel[3] = std::uint8_t(std::lround(float(hits) * 63.75f));
        }
    return out;
}
}
