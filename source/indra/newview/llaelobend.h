/** How the points of worn hair and jewelry follow their steps. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
#if defined(_M_X64) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

// One packed point and one table of steps, read the same way by the graphics
// card and by the processor. The points never change after a mesh was looked
// at; the table is small and new for every frame. No viewer dependencies.
namespace AeloBend
{
enum Kind : std::uint8_t
{
    Still = 0,                   // stays as it was fitted
    Rope,                        // turns with its strand: hair
    Shift,                       // goes along with up to four strands: solid hair
    Chain,                       // goes along with its line, and with the one that carries it: jewelry
    Swing,                       // a pendant: one stiff piece on its own step
    Cloth                        // turns with up to four columns, a share of each
};

struct Point
{
    float place[3];
    float along = 0.f;           // between its step and the next
    std::int16_t normal[3] = {};
    std::uint8_t kind = Still, spare = 0;
    std::uint16_t step[4] = {};  // rows of the table
    std::uint16_t share[4] = {}; // Shift and Cloth: of each strand. Chain: front of its line; of the other one along, front, and whether there is one
};
static_assert(sizeof(Point) == 40, "The graphics card reads this layout");

// A row of the table. Rope, Swing and Cloth: three columns, the origin and the shift.
// Chain: what every point does, what only the front does, and the turn of both.
constexpr int texels = 5;
struct Row { float at[texels][4]; };

inline std::uint16_t part(float v) { return std::uint16_t(std::clamp(v, 0.f, 1.f) * 65535.f + .5f); }
inline float whole(std::uint16_t v) { return float(v) * (1.f / 65535.f); }
inline void setNormal(Point& p, float x, float y, float z)
{
    // Only where it points counts: the viewer makes it one long when it draws.
    const float size = std::sqrt(x*x + y*y + z*z), s = size > 1.e-12f && std::isfinite(size) ? 32767.f / size : 0.f;
    p.normal[0] = std::int16_t(std::lround(x * s));
    p.normal[1] = std::int16_t(std::lround(y * s));
    p.normal[2] = std::int16_t(std::lround(z * s));
}

// The points of one face that move at all, in the order of the mesh.
struct Span { std::uint32_t first = 0, count = 0; };
inline Span moving(const std::vector<Point>& points)
{
    std::size_t a = 0, b = points.size();
    while (a < b && points[a].kind == Still) ++a;
    while (b > a && points[b-1].kind == Still) --b;
    return {std::uint32_t(a), std::uint32_t(b - a)};
}

// ---- On the processor ------------------------------------------------------

inline void mixed(const float* a, const float* b, float t, float* out)
{
    for (int i = 0; i < 4; ++i) out[i] = a[i] + (b[i] - a[i]) * t;
}
// One point, exactly as the shader below does it.
inline void bend(const Point& p, const Row* rows, float* place, float* normal)
{
    float n[3] = {float(p.normal[0]) / 32767.f, float(p.normal[1]) / 32767.f, float(p.normal[2]) / 32767.f};
    float to[3] = {p.place[0], p.place[1], p.place[2]};
    if (p.kind == Rope || p.kind == Swing)
    {
        const Row& a = rows[p.step[0]];
        const Row& b = rows[p.step[0] + (p.kind == Rope ? 1 : 0)];
        float axis[4][4];
        for (int k = 0; k < 4; ++k) mixed(a.at[k], b.at[k], p.along, axis[k]);
        for (int i = 0; i < 3; ++i)
        {
            to[i] = axis[0][i] * p.place[0] + axis[1][i] * p.place[1] + axis[2][i] * p.place[2] + axis[3][i];
            place[i] = to[i];
        }
        if (normal) for (int i = 0; i < 3; ++i) normal[i] = axis[0][i] * n[0] + axis[1][i] * n[1] + axis[2][i] * n[2];
        return;
    }
    if (p.kind == Cloth)
    {
        float at[3] = {}, turned[3] = {};
        for (int k = 0; k < 4; ++k)
        {
            if (!p.share[k]) continue;
            const Row& a = rows[p.step[k]];
            const Row& b = rows[p.step[k] + 1];
            const float share = whole(p.share[k]);
            float axis[4][4];
            for (int t = 0; t < 4; ++t) mixed(a.at[t], b.at[t], p.along, axis[t]);
            for (int i = 0; i < 3; ++i)
            {
                at[i] += (axis[0][i] * p.place[0] + axis[1][i] * p.place[1] + axis[2][i] * p.place[2] + axis[3][i]) * share;
                turned[i] += (axis[0][i] * n[0] + axis[1][i] * n[1] + axis[2][i] * n[2]) * share;
            }
        }
        for (int i = 0; i < 3; ++i) place[i] = at[i];
        if (normal) for (int i = 0; i < 3; ++i) normal[i] = turned[i];
        return;
    }
    if (p.kind == Shift)
        for (int k = 0; k < 4; ++k)
        {
            if (!p.share[k]) continue;
            const float* a = rows[p.step[k]].at[4];
            const float* b = rows[p.step[k] + 1].at[4];
            const float share = whole(p.share[k]);
            for (int i = 0; i < 3; ++i) to[i] += (a[i] + (b[i] - a[i]) * p.along) * share;
        }
    else if (p.kind == Chain)
    {
        float turn[3] = {};
        for (int k = 0; k < (p.share[3] ? 2 : 1); ++k)
        {
            const float along = k ? whole(p.share[1]) : p.along, front = whole(p.share[k ? 2 : 0]);
            const Row& a = rows[p.step[k]];
            const Row& b = rows[p.step[k] + 1];
            float row[4][4];
            for (int t = 0; t < 4; ++t) mixed(a.at[t], b.at[t], along, row[t]);
            for (int i = 0; i < 3; ++i)
            {
                to[i] += row[0][i] + row[1][i] * front;
                turn[i] += row[2][i] + row[3][i] * front;
            }
        }
        const float m[3] = {n[0], n[1], n[2]};
        n[0] += turn[1]*m[2] - turn[2]*m[1];
        n[1] += turn[2]*m[0] - turn[0]*m[2];
        n[2] += turn[0]*m[1] - turn[1]*m[0];
    }
    for (int i = 0; i < 3; ++i) place[i] = to[i];
    if (normal) for (int i = 0; i < 3; ++i) normal[i] = n[i];
}

// A whole run of points. Four numbers for each place and normal: the last one
// is the viewer's own and stays.
inline void bend(const Point* points, std::size_t count, const Row* rows, std::uint8_t* places, std::uint8_t* normals)
{
    constexpr std::size_t stride = 4 * sizeof(float);
    for (std::size_t i = 0; i < count; ++i)
    {
        const Point& p = points[i];
        if (p.kind == Still) continue;
        float place[4], normal[4];
#if defined(_M_X64) || defined(__x86_64__)
        if (p.kind == Rope)
        {
            // Nearly all points of a hair: the same sums, four at a time.
            const Row& a = rows[p.step[0]];
            const Row& b = rows[p.step[0] + 1];
            const __m128 along = _mm_set1_ps(p.along);
            __m128 axis[4];
            for (int k = 0; k < 4; ++k)
            {
                const __m128 from = _mm_loadu_ps(a.at[k]);
                axis[k] = _mm_add_ps(from, _mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(b.at[k]), from), along));
            }
            const auto turned = [&axis](float x, float y, float z)
            {
                return _mm_add_ps(_mm_mul_ps(axis[0], _mm_set1_ps(x)), _mm_add_ps(_mm_mul_ps(axis[1], _mm_set1_ps(y)), _mm_mul_ps(axis[2], _mm_set1_ps(z))));
            };
            _mm_storeu_ps(place, _mm_add_ps(turned(p.place[0], p.place[1], p.place[2]), axis[3]));
            if (normals) _mm_storeu_ps(normal, turned(float(p.normal[0]) * (1.f / 32767.f), float(p.normal[1]) * (1.f / 32767.f), float(p.normal[2]) * (1.f / 32767.f)));
        }
        else
#endif
        bend(p, rows, place, normals ? normal : nullptr);
        std::memcpy(places + stride * i, place, 3 * sizeof(float));
        if (normals) std::memcpy(normals + stride * i, normal, 3 * sizeof(float));
    }
}

// ---- On the graphics card --------------------------------------------------

inline const char* shader()
{
    return R"(#version 330 core
layout(location = 0) in vec4 place;
layout(location = 1) in vec3 normal;
layout(location = 2) in uint kind;
layout(location = 3) in uvec4 step0;
layout(location = 4) in vec4 share;
uniform samplerBuffer rows;
uniform int first;
out vec3 bentPlace;
out vec3 bentNormal;
vec3 at(uint row, int k) { return texelFetch(rows, (first + int(row)) * 5 + k).xyz; }
vec3 between(uint row, int k, float t) { vec3 a = at(row, k); return a + (at(row + 1u, k) - a) * t; }
void main()
{
    vec3 p = place.xyz, n = normal;
    if (kind == 1u || kind == 4u)
    {
        mat3 turn;
        vec3 origin;
        if (kind == 1u)
        {
            turn = mat3(between(step0.x, 0, place.w), between(step0.x, 1, place.w), between(step0.x, 2, place.w));
            origin = between(step0.x, 3, place.w);
        }
        else
        {
            turn = mat3(at(step0.x, 0), at(step0.x, 1), at(step0.x, 2));
            origin = at(step0.x, 3);
        }
        p = turn * place.xyz + origin;
        n = turn * normal;
    }
    else if (kind == 2u)
    {
        for (int k = 0; k < 4; ++k)
            if (share[k] > 0.0) p += between(step0[k], 4, place.w) * share[k];
    }
    else if (kind == 3u)
    {
        vec3 turned = vec3(0.0);
        for (int k = 0; k < 2; ++k)
        {
            if (k == 1 && share.w == 0.0) break;
            float along = k == 0 ? place.w : share.y, front = k == 0 ? share.x : share.z;
            p += between(step0[k], 0, along) + between(step0[k], 1, along) * front;
            turned += between(step0[k], 2, along) + between(step0[k], 3, along) * front;
        }
        n += cross(turned, normal);
    }
    else if (kind == 5u)
    {
        p = vec3(0.0);
        n = vec3(0.0);
        for (int k = 0; k < 4; ++k)
        {
            if (share[k] == 0.0) continue;
            mat3 turn = mat3(between(step0[k], 0, place.w), between(step0[k], 1, place.w), between(step0[k], 2, place.w));
            p += (turn * place.xyz + between(step0[k], 3, place.w)) * share[k];
            n += turn * normal * share[k];
        }
    }
    bentPlace = p;
    bentNormal = n;
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
)";
}

// A few points of every kind, to see whether a driver does this right.
struct Trial
{
    std::vector<Point> points;
    std::vector<Row> rows;
    std::vector<std::array<float, 3>> places, normals;
};
inline Trial trial()
{
    Trial t;
    t.rows.resize(64);
    auto some = [n = 0]() mutable { const float v = std::sin(float(++n) * 12.9898f) * 43758.547f; return (v - std::floor(v)) * 2.f - 1.f; };
    for (auto& row : t.rows) for (auto& texel : row.at) for (float& v : texel) v = some();
    for (int i = 0; i < 96; ++i)
    {
        Point p;
        for (float& v : p.place) v = some();
        p.along = some() * .5f + .5f;
        setNormal(p, some(), some(), some());
        p.kind = std::uint8_t(i % 6);
        for (int k = 0; k < 4; ++k)
        {
            p.step[k] = std::uint16_t((i * 7 + k * 13) % 62);
            p.share[k] = p.kind == Shift || p.kind == Cloth ? 16384 : part(some() * .5f + .5f);
        }
        if (p.kind == Chain) p.share[3] = i % 15 == 3 ? 0 : 65535; // some hang by themselves
        t.points.push_back(p);
        std::array<float, 3> place, normal;
        bend(p, t.rows.data(), place.data(), normal.data());
        t.places.push_back(place);
        t.normals.push_back(normal);
    }
    return t;
}
}
