/** A small triangle painter for Premium button gestures. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace AeloKeyMotion
{
// Clip in the button's own space so the geometry also follows scaled
// floaters. No GL scissors, render targets or per-frame allocations.
template<class Emit>
class Canvas
{
    struct Point { float x, y, alpha; };
    struct Edge { float nx, ny, k; };
    Emit emit;
    std::array<Edge, 16> edges;
    float width, height, corner, feather;

    void triangle(Point a, Point b, Point c, unsigned color)
    {
        if (std::max({a.alpha,b.alpha,c.alpha}) < .002f) return;
        const float x0 = std::min({a.x,b.x,c.x}), x1 = std::max({a.x,b.x,c.x});
        const float y0 = std::min({a.y,b.y,c.y}), y1 = std::max({a.y,b.y,c.y});
        if (x1 <= 0.f || y1 <= 0.f || x0 >= width || y0 >= height) return;
        // Keep the same winding after conversion to the viewer's Y-up axes.
        if ((b.x-a.x)*(c.y-a.y) > (b.y-a.y)*(c.x-a.x)) std::swap(b,c);
        if (x0 >= 0.f && y0 >= 0.f && x1 <= width && y1 <= height &&
            ((x0 >= corner && x1 <= width-corner) || (y0 >= corner && y1 <= height-corner)))
        {
            emit(a.x,a.y,color,a.alpha);
            emit(b.x,b.y,color,b.alpha);
            emit(c.x,c.y,color,c.alpha);
            return;
        }

        // Each clipping plane adds at most one vertex to a convex polygon.
        Point first[20], second[20];
        Point* src = first;
        Point* dst = second;
        src[0] = a; src[1] = b; src[2] = c;
        int n = 3;
        for (const auto& e : edges)
        {
            if (e.nx*(e.nx < 0 ? x0 : x1) + e.ny*(e.ny < 0 ? y0 : y1) <= e.k) continue;
            int count = 0;
            Point prev = src[n-1];
            float d = e.nx*prev.x + e.ny*prev.y - e.k;
            for (int i = 0; i < n; ++i)
            {
                const Point cur = src[i];
                const float f = e.nx*cur.x + e.ny*cur.y - e.k;
                if ((d > 0.f) != (f > 0.f))
                {
                    const float t = d/(d-f);
                    dst[count++] = {prev.x + (cur.x-prev.x)*t, prev.y + (cur.y-prev.y)*t,
                                    prev.alpha + (cur.alpha-prev.alpha)*t};
                }
                if (f <= 0.f) dst[count++] = cur;
                prev = cur;
                d = f;
            }
            if (count < 3) return;
            std::swap(src,dst);
            n = count;
        }
        for (int i = 2; i < n; ++i)
            for (int j : {0,i-1,i}) emit(src[j].x,src[j].y,color,src[j].alpha);
    }

    void band(Point a, Point b, Point c, Point d, unsigned color)
    {
        triangle(a,b,c,color);
        triangle(a,c,d,color);
    }

    void radial(float x, float y, float r, unsigned color, float alpha, bool soft)
    {
        if (r <= 0.f || alpha <= .001f) return;
        const int steps = std::clamp(int(r*1.9f),8,28);
        const float core = soft ? r*.39f : std::max(.03f,r-feather*.5f);
        const float rim = soft ? r : r+feather*.5f;
        const float value = soft ? .38f*alpha : alpha;
        const float angle = 6.28318530718f / float(steps);
        const float cs = std::cos(angle), sn = std::sin(angle);
        float u = 1.f, v = 0.f;
        Point a{x+core,y,value}, b{x+rim,y,0.f};
        for (int i = 0; i < steps; ++i)
        {
            const float next = u*cs - v*sn;
            v = u*sn + v*cs;
            u = next;
            const Point c{x+u*core,y+v*core,value}, d{x+u*rim,y+v*rim,0.f};
            triangle({x,y,alpha},a,c,color);
            band(a,b,d,c,color);
            a = c;
            b = d;
        }
    }

public:
    Canvas(float w, float h, float radius, float pixel, Emit sink)
    : emit(sink), width(w), height(h), corner(std::min(radius,.5f*std::min(w,h))),
      feather(std::clamp(pixel,.35f,1.35f))
    {
        edges[0] = {-1,0,0}; edges[1] = {1,0,w};
        edges[2] = {0,-1,0}; edges[3] = {0,1,h};
        int i = 4;
        for (float sx : {-1.f,1.f})
            for (float sy : {-1.f,1.f})
            {
                const float x = sx < 0 ? corner : w-corner, y = sy < 0 ? corner : h-corner;
                for (float cs : {.38268343f,.70710678f,.92387953f})
                {
                    const float nx = cs*sx, ny = std::sqrt(1.f-cs*cs)*sy;
                    edges[i++] = {nx,ny,nx*x+ny*y+corner};
                }
            }
    }

    void tri(float x, float y, float bx, float by, float cx, float cy, unsigned color, float a)
    {
        triangle({x,y,a},{bx,by,a},{cx,cy,a},color);
    }
    void dot(float x, float y, float r, unsigned color, float a) { radial(x,y,r,color,a,false); }
    void glow(float x, float y, float r, unsigned color, float a) { radial(x,y,r,color,a,true); }

    void line(float x, float y, float bx, float by, float thickness, unsigned color, float alpha)
    {
        if (alpha < .002f || thickness <= 0.f) return;
        const float dx = bx-x, dy = by-y, len = std::sqrt(dx*dx + dy*dy);
        if (len < .001f) return;
        const float nx = -dy/len, ny = dx/len;
        const float r = .5f*std::max(.02f,thickness-feather), rim = r+feather;
        const float a = alpha*std::min(1.f,thickness/feather);
        const auto left = [&](float v,float k){return Point{x+nx*v,y+ny*v,k};};
        const auto right = [&](float v,float k){return Point{bx+nx*v,by+ny*v,k};};
        band(left(-rim,0),right(-rim,0),right(-r,a),left(-r,a),color);
        band(left(-r,a),right(-r,a),right(r,a),left(r,a),color);
        band(left(r,a),right(r,a),right(rim,0),left(rim,0),color);
    }

    void arc(float x, float y, float r, float from, float to, float thickness, unsigned color, float alpha)
    {
        if (r <= 0.f || thickness <= 0.f || alpha < .002f || from == to) return;
        const int steps = std::clamp(int(std::ceil(std::abs(to-from)*std::sqrt(.8f*r))),3,72);
        const float step = (to-from)/float(steps);
        const float cs = std::cos(step), sn = std::sin(step);
        const float half = .5f*std::max(.02f,thickness-feather);
        const float a = alpha*std::min(1.f,thickness/feather);
        const auto edge = [&](float dx,float dy)
        {
            const auto at = [&](float d,float k)
            {
                const float radius = std::max(0.f,r+d);
                return Point{x+dx*radius,y+dy*radius,k};
            };
            return std::array<Point,4>{at(-half-feather,0),at(-half,a),at(half,a),at(half+feather,0)};
        };
        float u=std::cos(from), v=std::sin(from);
        auto a0 = edge(u,v);
        for (int i=0; i<steps; ++i)
        {
            const float next = u*cs-v*sn;
            v = v*cs+u*sn;
            u = next;
            auto a1 = edge(u,v);
            for (int j=0; j<3; ++j) band(a0[j],a0[j+1],a1[j+1],a1[j],color);
            a0 = a1;
        }
    }

    void ring(float x,float y,float r,float widthPx,unsigned color,float a)
    {
        arc(x,y,r,0.f,6.28318530718f,widthPx,color,a);
    }

    void star(float x,float y,float r,unsigned color,float alpha)
    {
        if (r <= 0.f || alpha < .002f) return;
        for (float sx : {-1.f,1.f})
            for (float sy : {-1.f,1.f})
            {
                const Point mid{x,y,alpha}, knot{x+sx*r*.22f,y+sy*r*.22f,alpha*.91f};
                triangle(mid,knot,{x+sx*r,y,alpha*.3f},color);
                triangle(mid,knot,{x,y+sy*r,alpha*.3f},color);
            }
    }
};
}
