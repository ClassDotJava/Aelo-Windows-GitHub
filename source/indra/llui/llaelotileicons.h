/** Two-tone icons for the coloured tiles. SPDX-License-Identifier: LGPL-2.1-only
 *
 * A bold shape, a softer second tone and details cut back to the tile, all on
 * a 24 unit board. Each icon becomes triangles once for a size and is then
 * only coloured, so hovering costs nothing. No textures and no line widths. */
#pragma once
#include "llaeloicongeometry.h"

namespace AeloTileIcons
{
using AeloIcons::Icon;
using AeloIconGeometry::Point;
enum class Kind { Solid, Soft, Cut, SolidLine, SoftLine, CutLine };
enum class Tone : unsigned char { Solid, Soft, Cut };

struct Layer { Icon icon; Kind kind; float width; const char* path; };
inline constexpr Layer layers[] = {
#include "llaelotileicons.inc"
};

// Keep the artwork layer with each vertex so small colour details survive
// scale changes and the antialiased fringe stays the same colour as its face.
struct Corner { Point point; float alpha; Tone tone; unsigned char layer; };

// Cuts one outline into triangles. It may bend inwards but never cross itself.
template<typename Emit>
void fill(const std::vector<Point>& outline, float feather, Emit emit)
{
    const std::size_t count = outline.size();
    if (count < 3) return;
    const auto cross = [](Point a, Point b, Point c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    float area = 0.f;
    for (std::size_t i = 0; i < count; ++i)
    {
        const Point a = outline[i], b = outline[(i + 1) % count];
        area += a.x * b.y - b.x * a.y;
    }
    const float turn = area < 0.f ? -1.f : 1.f;
    std::vector<std::size_t> left(count);
    for (std::size_t i = 0; i < count; ++i) left[i] = i;
    std::size_t at = 0, missed = 0;
    while (left.size() > 3 && missed <= left.size())
    {
        const std::size_t n = left.size();
        at %= n;
        const Point a = outline[left[(at + n - 1) % n]], b = outline[left[at]], c = outline[left[(at + 1) % n]];
        bool ear = cross(a, b, c) * turn > 0.f;
        for (std::size_t i = 2; ear && i + 1 < n; ++i)
        {
            const Point q = outline[left[(at + i) % n]];
            ear = cross(a, b, q) * turn <= 0.f || cross(b, c, q) * turn <= 0.f || cross(c, a, q) * turn <= 0.f;
        }
        // A corner that is dead straight holds no area and can simply go.
        const bool flat = std::abs(cross(a, b, c)) < 1e-5f;
        if (!ear && !flat) { ++at; ++missed; continue; }
        if (ear) emit(a, 1.f, b, 1.f, c, 1.f);
        left.erase(left.begin() + std::ptrdiff_t(at));
        missed = 0;
        // Every other corner in turn keeps the triangles from becoming slivers.
        ++at;
    }
    if (left.size() == 3) emit(outline[left[0]], 1.f, outline[left[1]], 1.f, outline[left[2]], 1.f);
    // One soft pixel around the edge.
    const auto out = [&](std::size_t i)
    {
        const Point a = outline[(i + count - 1) % count], b = outline[i], c = outline[(i + 1) % count];
        const Point before = AeloIconGeometry::normal(AeloIconGeometry::unit(b - a)) * -turn;
        const Point after = AeloIconGeometry::normal(AeloIconGeometry::unit(c - b)) * -turn;
        const Point middle = AeloIconGeometry::unit(before + after);
        const float alignment = AeloIconGeometry::dot(middle, after);
        return b + middle * (feather * std::min(1.6f, 1.f / std::max(.3f, alignment)));
    };
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::size_t j = (i + 1) % count;
        const Point a = outline[i], b = outline[j], c = out(i), d = out(j);
        emit(a, 1.f, b, 1.f, c, 0.f);
        emit(c, 0.f, b, 1.f, d, 0.f);
    }
}

inline bool has(Icon icon)
{
    for (const auto& layer : layers) if (layer.icon == icon) return true;
    return false;
}

// Triangles for a size, in its own units with y down; empty when the icon has no tile picture.
inline const std::vector<Corner>& picture(Icon icon, float size, float feather)
{
    struct Kept { float size = 0.f, feather = 0.f; std::vector<Corner> corners; };
    struct Slots { std::array<Kept, 4> kept; std::size_t next = 0; };
    static thread_local std::array<Slots, static_cast<std::size_t>(Icon::Count)> cache{};
    const auto index = static_cast<std::size_t>(icon);
    auto& slots = cache[index < cache.size() ? index : 0];
    for (const auto& one : slots.kept) if (one.size == size && one.feather == feather) return one.corners;
    auto& one = slots.kept[slots.next++ % slots.kept.size()];
    one = {size, feather, {}};
    const float scale = size / 24.f;
    unsigned char part = 0;
    for (const auto& layer : layers)
    {
        if (layer.icon != icon) continue;
        const auto indexInIcon = part++;
        const auto tone = layer.kind == Kind::Solid || layer.kind == Kind::SolidLine ? Tone::Solid :
            layer.kind == Kind::Soft || layer.kind == Kind::SoftLine ? Tone::Soft : Tone::Cut;
        const auto shape = AeloIconGeometry::parse(layer.path);
        if (layer.width > 0.f)
            AeloIconGeometry::mesh(shape, scale, std::max(1.f, layer.width * scale), feather, [&](auto a, auto b, auto c)
                { for (const auto& corner : {a, b, c}) one.corners.push_back({corner.point, corner.alpha, tone, indexInIcon}); });
        else for (const auto& contour : shape)
        {
            auto points = contour.points;
            for (auto& point : points) point = point * scale;
            fill(points, feather, [&](Point a, float x, Point b, float y, Point c, float z)
                { one.corners.push_back({a, x, tone, indexInIcon}); one.corners.push_back({b, y, tone, indexInIcon}); one.corners.push_back({c, z, tone, indexInIcon}); });
        }
    }
    return one.corners;
}
}
