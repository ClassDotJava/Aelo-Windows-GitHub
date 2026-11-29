/** Bounded local camera paths; no scene or avatar simulation. LGPL-2.1-only */
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace RPFlowPath
{
inline constexpr std::size_t capacity = 601;
struct Point
{
    double time = 0.;
    std::array<double, 3> position{};
    double yaw = 0., pitch = 0., roll = 0., fov = 1., focus = 4.;
};
struct Path
{
    std::array<Point, capacity> points;
    std::size_t count = 0;
};
inline bool valid(const Point &p)
{
    for (double value :
         {p.time, p.position[0], p.position[1], p.position[2], p.yaw, p.pitch, p.roll, p.fov, p.focus})
        if (!std::isfinite(value))
            return false;
    return p.time >= 0. && p.time <= 60.1 && std::abs(p.position[0]) < 1.e9 &&
           std::abs(p.position[1]) < 1.e9 && std::abs(p.position[2]) < 1.e6 && std::abs(p.yaw) <= 100. &&
           std::abs(p.pitch) <= 1.5 && std::abs(p.roll) <= 100. && p.fov >= .1 && p.fov <= 2.5 &&
           p.focus >= .1 && p.focus <= 256.;
}
inline Point sample(const Path &path, double time, std::size_t &cursor)
{
    if (!path.count)
        return {};
    cursor = std::min(cursor, path.count - 1);
    while (cursor + 1 < path.count && path.points[cursor + 1].time <= time)
        ++cursor;
    while (cursor > 0 && path.points[cursor].time > time)
        --cursor;
    const auto &a = path.points[cursor];
    if (cursor + 1 == path.count)
        return a;
    const auto &b = path.points[cursor + 1];
    const double t = std::clamp((time - a.time) / std::max(.00001, b.time - a.time), 0., 1.);
    Point out = a;
    out.time = time;
    const auto mix = [t](double x, double y) { return x + (y - x) * t; };
    for (std::size_t n = 0; n < 3; ++n)
        out.position[n] = mix(a.position[n], b.position[n]);
    constexpr double tau = 6.2831853071795864769;
    out.yaw = a.yaw + std::remainder(b.yaw - a.yaw, tau) * t;
    out.roll = a.roll + std::remainder(b.roll - a.roll, tau) * t;
    out.pitch = mix(a.pitch, b.pitch);
    out.fov = mix(a.fov, b.fov);
    out.focus = mix(a.focus, b.focus);
    return out;
}
} // namespace RPFlowPath
