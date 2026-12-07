/** Lo-Fi Afterhours record on its calibrated turntable plane. LGPL-2.1-only. */
#pragma once
#include "llaelocraftedlayout.h"
#include <array>
#include <cmath>

namespace AeloRecordMotion
{
inline constexpr char atlasFile[] = "aurexa/premium-reference-2026/lofi_afterhours-record.png";
inline constexpr int atlasWidth = 512, atlasHeight = 256;
inline constexpr char themeId[] = "lofi_afterhours";
using AeloCrafted::Patch;
using AeloCrafted::Point;
using AeloCrafted::Vertex;

// Project a point on the record, relative to its spindle, into the original
// cropped dock illustration. The nearer grooves are wider than the far ones.
inline Point project(float u, float v)
{
    const float inverseDepth = 1.f / (1.f - .112f * v);
    return {197.2f + (127.5f * u - 6.f * v) * inverseDepth,
            79.8f + 56.8f * v * inverseDepth};
}

template<class Emit> void draw(const Patch& patch, double seconds, Emit emit, bool detailed=true)
{
    if (patch.asset != 0 || patch.sx != 0.f || patch.sy != 0.f ||
        patch.sw < 320.f || patch.sh < 144.f || patch.w <= 0.f || patch.h <= 0.f) return;

    constexpr int sectors = 48;
    const int rings = detailed ? 4 : 2;
    const int step = detailed ? 1 : 2;
    constexpr float radius = .965f; // Keep the entire outer platter rim fixed.
    static const auto circle = [] {
        std::array<Point, sectors+1> points{};
        for (int i=0; i<sectors; ++i) {
            const double angle = double(i) * 6.283185307179586 / sectors;
            points[i] = {float(std::cos(angle)), float(std::sin(angle))};
        }
        points.back() = points.front();
        return points;
    }();

    const double angle = std::fmod(seconds, 4.0) * 1.5707963267948966;
    const float cosine = float(std::cos(angle)), sine = float(std::sin(angle));
    // Both layers project onto the same fixed ellipse. Only the groove/label
    // coordinates turn. The second tile restores photographed light and the
    // foreground needle, spindle, and their shadows.
    for (int layer=0; layer<2; ++layer) {
        const auto vertex = [&](int r, int s) {
            const float fraction = radius * float(r) / rings;
            const float u = fraction * circle[s].x, v = fraction * circle[s].y;
            const Point local = project(u, v);
            const float tu = layer == 0 ? u*cosine + v*sine : u;
            const float tv = layer == 0 ? v*cosine - u*sine : v;
            return Vertex{patch.x + local.x*patch.w/patch.sw, patch.y + local.y*patch.h/patch.sh,
                          layer*256.f + (tu+1.f)*128.f, (tv+1.f)*128.f};
        };
        std::array<Vertex, sectors+1> inner{}, outer{};
        inner.fill(vertex(0, 0));
        for (int r=1; r<=rings; ++r) {
            for (int s=0; s<=sectors; s+=step) outer[s] = vertex(r, s);
            for (int s=0; s<sectors; s+=step) {
                emit(inner[s], outer[s], outer[s+step]);
                if (r>1) emit(inner[s], outer[s+step], inner[s+step]);
            }
            std::swap(inner, outer);
        }
    }
}
}
