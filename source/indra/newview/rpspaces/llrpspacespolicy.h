/** Local workspace geometry and privacy bounds. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "../llrphudlayout.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <string_view>

namespace RPSpacesPolicy
{
inline bool userWindow(std::string_view name)
{
    return !name.empty() && !name.starts_with("aelo_spaces") && !name.starts_with("aelo_flow") &&
           name != "grid_status" && name != "aelo_space_edit" && name != "aurexa_rp_hud" &&
           name != "aelo_creator_mode" && name != "aelo_photo_studio" && name != "aelo_photo" && name != "snapshot" &&
           name != "notifications";
}
inline constexpr std::size_t maxSpaces = 32, maxWindows = 64, maxInstances = 128, maxFileBytes = 1024 * 1024;
using Bounds = RPHudLayout::Bounds;
struct Normal
{
    double left = 0., bottom = 0., width = .4, height = .5;
};
inline bool valid(Normal r)
{
    return std::isfinite(r.left) && std::isfinite(r.bottom) && std::isfinite(r.width) && std::isfinite(r.height) &&
           r.left >= 0. && r.bottom >= 0. && r.width > 0. && r.height > 0. && r.left + r.width <= 1.000001 &&
           r.bottom + r.height <= 1.000001;
}
inline Normal normalize(Bounds r, Bounds area)
{
    if (area.width() <= 0 || area.height() <= 0)
        return {};
    const int width = std::clamp(r.width(), 1, area.width()), height = std::clamp(r.height(), 1, area.height());
    r.left = std::clamp(r.left, area.left, area.right - width);
    r.bottom = std::clamp(r.bottom, area.bottom, area.top - height);
    r.right = r.left + width;
    r.top = r.bottom + height;
    return {double(r.left - area.left) / area.width(), double(r.bottom - area.bottom) / area.height(),
            double(r.width()) / area.width(), double(r.height()) / area.height()};
}
struct Placement
{
    Normal normal;
    int minWidth = 160, minHeight = 100;
    Bounds rect{};
};
inline bool resolve(Placement &p, Bounds area)
{
    if (!valid(p.normal) || p.minWidth > area.width() || p.minHeight > area.height())
        return false;
    const auto round = [](double n) { return int(std::lround(n)); };
    const int w = std::clamp(round(p.normal.width * area.width()), p.minWidth, area.width());
    const int h = std::clamp(round(p.normal.height * area.height()), p.minHeight, area.height());
    const int l = std::clamp(area.left + round(p.normal.left * area.width()), area.left, area.right - w);
    const int b = std::clamp(area.bottom + round(p.normal.bottom * area.height()), area.bottom, area.top - h);
    p.rect = {l, b, l + w, b + h};
    return true;
}
inline bool collisionFree(std::span<const Placement> places)
{
    for (std::size_t i = 0; i < places.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (places[i].rect.overlaps(places[j].rect))
                return false;
    return true;
}
inline bool solve(std::span<Placement> places, Bounds area, bool arrange = false)
{
    if (places.size() > maxWindows || area.width() <= 0 || area.height() <= 0)
        return false;
    for (auto &p : places)
        if (!resolve(p, area))
            return false;
    if (!arrange && collisionFree(places))
        return true;
    if (places.empty())
        return true;
    constexpr int gap = 12;
    // Test every readable grid before committing any live window. If no grid
    // respects native minima, cancel instead of making controls unreadable.
    for (std::size_t columns = 1; columns <= places.size(); ++columns)
    {
        const auto rows = (places.size() + columns - 1) / columns;
        const int width = (area.width() - gap * int(columns - 1)) / int(columns);
        const int height = (area.height() - gap * int(rows - 1)) / int(rows);
        bool fits = true;
        for (const auto &p : places)
            fits &= p.minWidth <= width && p.minHeight <= height;
        if (!fits)
            continue;
        for (std::size_t i = 0; i < places.size(); ++i)
        {
            const int l = area.left + int(i % columns) * (width + gap),
                      t = area.top - int(i / columns) * (height + gap);
            places[i].rect = {l, t - height, l + width, t};
        }
        return true;
    }
    return false;
}
struct Grid
{
    int columns = 1, rows = 1, perPage = 1;
};
inline bool solvePinned(std::span<Placement> places, std::span<const Bounds> occupied, Bounds area)
{
    if (places.size() + occupied.size() > maxInstances)
        return false;
    for (const auto &b : occupied)
        if (!area.contains(b))
            return false;
    for (std::size_t i = 0; i < occupied.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (occupied[i].overlaps(occupied[j]))
                return false;
    std::array<Bounds, maxInstances * 4 + 1> free{};
    std::size_t count = 1;
    free[0] = area;
    const auto subtract = [&](Bounds used) {
        std::array<Bounds, maxInstances * 4 + 1> next{};
        std::size_t length = 0;
        const auto add = [&](Bounds b) {
            if (b.width() <= 0 || b.height() <= 0)
                return true;
            if (length == next.size())
                return false;
            next[length++] = b;
            return true;
        };
        for (std::size_t n = 0; n < count; ++n)
        {
            const auto b = free[n];
            if (!b.overlaps(used))
            {
                if (!add(b))
                    return false;
                continue;
            }
            const int left = std::max(b.left, used.left), right = std::min(b.right, used.right);
            if (!add({b.left, b.bottom, std::min(b.right, used.left), b.top}) ||
                !add({std::max(b.left, used.right), b.bottom, b.right, b.top}) ||
                !add({left, b.bottom, right, std::min(b.top, used.bottom)}) ||
                !add({left, std::max(b.bottom, used.top), right, b.top}))
                return false;
        }
        free = next;
        count = length;
        return true;
    };
    for (const auto b : occupied)
        if (!subtract(b))
            return false;
    for (auto &p : places)
    {
        if (!resolve(p, area))
            return false;
        bool exact = false;
        for (std::size_t n = 0; n < count; ++n)
            if (free[n].contains(p.rect))
            {
                exact = true;
                break;
            }
        if (!exact)
        {
            std::size_t best = count;
            long long waste = 0;
            for (std::size_t n = 0; n < count; ++n)
            {
                const auto b = free[n];
                if (b.width() < p.minWidth || b.height() < p.minHeight)
                    continue;
                const long long score = std::abs(static_cast<long long>(b.width()) - p.rect.width()) +
                                        std::abs(static_cast<long long>(b.height()) - p.rect.height());
                if (best == count || score < waste)
                {
                    best = n;
                    waste = score;
                }
            }
            if (best == count)
                return false;
            const auto b = free[best];
            const int w = std::clamp(p.rect.width(), p.minWidth, b.width()),
                      h = std::clamp(p.rect.height(), p.minHeight, b.height());
            p.rect = {b.left, b.top - h, b.left + w, b.top};
        }
        if (!subtract(p.rect))
            return false;
    }
    return collisionFree(places);
}
inline Grid overview(int width, int height, int count)
{
    const int columns = std::min(std::clamp((width + 16) / 296, 1, 5), std::max(1, count));
    const int rows = std::max(1, (height + 16) / 218),
              perPage = std::max(1, std::min({12, columns * rows, std::max(1, count)}));
    return {columns, std::min(rows, (perPage + columns - 1) / columns), perPage};
}
inline Bounds card(Bounds area, Grid grid, int index)
{
    constexpr int gap = 16;
    const int w = (area.width() - (grid.columns - 1) * gap) / grid.columns;
    const int h = std::min(240, (area.height() - (grid.rows - 1) * gap) / grid.rows);
    const int l = area.left + (index % grid.columns) * (w + gap), t = area.top - (index / grid.columns) * (h + gap);
    return {l, t - h, l + w, t};
}
} // namespace RPSpacesPolicy
