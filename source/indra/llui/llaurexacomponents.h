/** Shared Aelo shape rendering. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llrender.h"
#include "llrect.h"
#include "llui.h"
#include "v4color.h"
#include <array>
#include <cmath>

namespace AurexaProfileDraw
{
// Turns and scales everything drawn while it exists: the point (fromX, fromY)
// lands on (x, y). Widgets add their window's place on screen to every corner
// before the matrix sees it, so a bare gGL.scalef also shrinks the distance to
// the screen's edge and the picture slides away from its window. Always use this.
class Placed
{
public:
    Placed(F32 x, F32 y, F32 degrees, F32 scaleX = 1.f, F32 scaleY = 1.f, F32 fromX = 0.f, F32 fromY = 0.f)
    {
        const auto origin = gGL.getUITranslation();
        const auto scale = gGL.getUIScale();
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.pushMatrix();
        gGL.translatef((origin.mV[VX] + x) * scale.mV[VX], (origin.mV[VY] + y) * scale.mV[VY], 0.f);
        if (degrees != 0.f) gGL.rotatef(degrees, 0.f, 0.f, 1.f);
        if (scaleX != 1.f || scaleY != 1.f) gGL.scalef(scaleX, scaleY, 1.f);
        gGL.translatef(-(origin.mV[VX] + fromX) * scale.mV[VX], -(origin.mV[VY] + fromY) * scale.mV[VY], 0.f);
    }
    ~Placed()
    {
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popMatrix();
    }
    Placed(const Placed&) = delete;
    Placed& operator=(const Placed&) = delete;
};

inline LLColor4 mix(const LLColor4& a, const LLColor4& b, F32 t)
{
    LLColor4 c;
    for (S32 i=0;i<4;++i) c.mV[i]=a.mV[i]*(1.f-t)+b.mV[i]*t;
    return c;
}
struct EdgePoint
{
    F32 x, y, nx, ny;
};

constexpr S32 circleSegments = 192;
inline const auto& unitCircle()
{
    static const auto points = []
    {
        std::array<LLVector2, circleSegments + 1> result;
        for (S32 i = 0; i <= circleSegments; ++i)
        {
            const F32 angle = F32(i % circleSegments) * (6.28318530718f / circleSegments);
            result[i].set(std::cos(angle), std::sin(angle));
        }
        return result;
    }();
    return points;
}

// The contour normal is measured in device space. Coverage fades over one
// pixel while the fill and texture remain at their native positions.
template<class PointAt>
inline void fillContour(const LLRect& rect, const LLColor4& top, const LLColor4& bottom,
    S32 count, const PointAt& point, LLTexture* texture = nullptr,
    const LLRectf& uv = LLRectf(0.f, 1.f, 1.f, 0.f), U32 textureName = 0)
{
    if (rect.getWidth() < 1 || rect.getHeight() < 1) return;
    const auto scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    if (textureName) gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE, textureName);
    else if (texture) gGL.getTexUnit(0)->bind(texture);
    else gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto vertex = [&](const EdgePoint& p, F32 feather, F32 coverage)
    {
        const F32 tx = llclamp((p.x - rect.mLeft) / rect.getWidth(), 0.f, 1.f);
        const F32 ty = llclamp((p.y - rect.mBottom) / rect.getHeight(), 0.f, 1.f);
        const auto color = mix(bottom, top, ty) % coverage;
        gGL.color4fv(color.mV);
        if (texture || textureName)
            gGL.texCoord2f(uv.mLeft + uv.getWidth() * tx, uv.mBottom + uv.getHeight() * ty);
        gGL.vertex2f(p.x + feather * p.nx / sx, p.y + feather * p.ny / sy);
    };
    gGL.begin(LLRender::TRIANGLE_FAN);
    vertex({(rect.mLeft + rect.mRight) * .5f, (rect.mBottom + rect.mTop) * .5f, 0.f, 0.f}, 0.f, 1.f);
    for (S32 i = 0; i <= count; ++i) vertex(point(i % count), -.45f, 1.f);
    gGL.end();
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i = 0; i <= count; ++i)
    {
        const auto p = point(i % count);
        vertex(p, -.45f, 1.f);
        vertex(p, .65f, 0.f);
    }
    gGL.end();
    if (texture || textureName) gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

inline void rounded(const LLRect& rect, F32 radius, const LLColor4& top, const LLColor4& bottom,
    LLTexture* texture = nullptr, const LLRectf& uv = LLRectf(0.f, 1.f, 1.f, 0.f))
{
    const auto scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    const F32 l = std::round(rect.mLeft * sx) / sx, r = std::round(rect.mRight * sx) / sx;
    const F32 b = std::round(rect.mBottom * sy) / sy, t = std::round(rect.mTop * sy) / sy;
    radius = llclamp(radius, 0.f, llmax(0.f, llmin(r - l, t - b) * .5f));
    const S32 step = radius * llmax(sx, sy) > 36.f ? 2 : 6;
    const S32 quarter = circleSegments / 4;
    const S32 corners = quarter / step + 1;
    const auto& circle = unitCircle();
    fillContour(rect, top, bottom, corners * 4, [&](S32 index)
    {
        const S32 corner = index / corners;
        const auto& v = circle[corner * quarter + (index % corners) * step];
        const F32 nx = v.mV[VX], ny = v.mV[VY];
        const F32 cx = corner == 0 || corner == 3 ? r - radius : l + radius;
        const F32 cy = corner < 2 ? t - radius : b + radius;
        return EdgePoint{cx + nx * radius, cy + ny * radius, nx, ny};
    }, texture, uv);
}

inline void ellipse(const LLRect& rect, const LLColor4& top, const LLColor4& bottom, bool lowerHalf = false)
{
    if (rect.getWidth() < 1 || rect.getHeight() < 1) return;
    const auto scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    const F32 rx = rect.getWidth() * .5f, ry = rect.getHeight() * (lowerHalf ? 1.f : .5f);
    const F32 x = std::round((rect.mLeft + rect.mRight) * .5f * sx) / sx;
    const F32 y = std::round((lowerHalf ? rect.mTop : (rect.mBottom + rect.mTop) * .5f) * sy) / sy;
    const S32 step = llmax(rx * sx, ry * sy) > 80.f ? 2 : 4;
    const S32 first = lowerHalf ? circleSegments / 2 : 0;
    const S32 count = (circleSegments - first) / step + (lowerHalf ? 1 : 0);
    const auto& circle = unitCircle();
    fillContour(rect, top, bottom, count, [&](S32 i)
    {
        const auto& v = circle[first + i * step];
        const F32 nx = v.mV[VX] / (rx * sx), ny = v.mV[VY] / (ry * sy);
        const F32 n = 1.f / std::sqrt(nx * nx + ny * ny);
        return EdgePoint{x + rx * v.mV[VX], y + ry * v.mV[VY], nx * n, ny * n};
    });
}

inline void ellipse(const LLRect& rect, const LLColor4& color, bool lowerHalf = false)
{
    ellipse(rect, color, color, lowerHalf);
}

enum class Shape : U32
{
    Round, Capsule, Bevel, Blade, Shield, Ticket, Step, Stamp, Square, Oval
};

inline void silhouette(const LLRect& box, Shape shape, const LLColor4& top, const LLColor4& bottom, F32 radius)
{
    if (shape == Shape::Oval)
    {
        ellipse(box, top, bottom);
        return;
    }
    if (shape == Shape::Round || shape == Shape::Capsule)
    {
        const F32 corner = shape == Shape::Capsule ? box.getHeight() * .5f : radius;
        rounded(box, corner, top, bottom);
        return;
    }
    const auto scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    const F32 l = std::round(box.mLeft * sx) / sx, r = std::round(box.mRight * sx) / sx;
    const F32 b = std::round(box.mBottom * sy) / sy, t = std::round(box.mTop * sy) / sy;
    const F32 cut = llmin(radius, llmin(r - l, t - b) * .32f);
    const F32 mid = (l + r) * .5f;
    std::array<LLVector2, 12> points{};
    S32 size = 0;
    const auto add = [&](std::initializer_list<LLVector2> vertices)
    {
        size = S32(vertices.size());
        std::copy(vertices.begin(), vertices.end(), points.begin());
    };
    switch (shape)
    {
        case Shape::Blade:
            add({{r - cut,t}, {l + cut,t}, {l,b}, {r - cut,b}, {r,b + cut}, {r,t - cut}});
            break;
        case Shape::Shield:
            add({{r - cut * .45f,t}, {l + cut * .45f,t}, {l,t - cut},
                {l + cut * .25f,b + cut}, {mid,b}, {r - cut * .25f,b + cut}, {r,t - cut}});
            break;
        case Shape::Ticket:
            add({{r - cut,t}, {l + cut,t}, {l + cut,t - cut}, {l,t - cut}, {l,b + cut},
                {l + cut,b + cut}, {l + cut,b}, {r - cut,b}, {r - cut,b + cut},
                {r,b + cut}, {r,t - cut}, {r - cut,t - cut}});
            break;
        case Shape::Step:
            add({{r - cut,t}, {l,t}, {l,b + cut}, {l + cut,b + cut}, {l + cut,b}, {r,b}, {r,t - cut}, {r - cut,t - cut}});
            break;
        case Shape::Stamp:
            add({{r,t}, {l + cut,t}, {l,t - cut}, {l,b}, {r - cut,b}, {r,b + cut}});
            break;
        case Shape::Square:
            add({{r,t}, {l,t}, {l,b}, {r,b}});
            break;
        default:
            add({{r - cut,t}, {l + cut,t}, {l,t - cut}, {l,b + cut}, {l + cut,b}, {r - cut,b}, {r,b + cut}, {r,t - cut}});
            break;
    }
    std::array<EdgePoint, 12> edge;
    const auto normal = [&](const LLVector2& from, const LLVector2& to)
    {
        LLVector2 v((to.mV[VY] - from.mV[VY]) * sy, (from.mV[VX] - to.mV[VX]) * sx);
        v.normalize();
        return v;
    };
    for (S32 i = 0; i < size; ++i)
    {
        const auto& point = points[i];
        auto v = normal(points[(i + size - 1) % size], point) + normal(point, points[(i + 1) % size]);
        v.normalize();
        edge[i] = {point.mV[VX], point.mV[VY], v.mV[VX], v.mV[VY]};
    }
    fillContour(box, top, bottom, size, [&](S32 i) { return edge[i]; });
}
}
