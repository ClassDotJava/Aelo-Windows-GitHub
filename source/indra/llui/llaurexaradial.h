/** Aelo radial toolbar geometry. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_RADIAL_H
#define LL_AUREXA_RADIAL_H
#include <algorithm>
#include <cmath>
#include <string>
namespace AurexaRadial
{
constexpr int page_size = 8;
constexpr double pi = 3.14159265358979323846;
inline bool enabled(const std::string& mode, const std::string& theme)
{ return mode == "radial" || (mode == "theme" && (theme == "sims" || theme == "mecha_pulse")); }
inline int pages(int count) { return std::max(1, (std::max(0, count) + page_size - 1) / page_size); }
struct Slot { int x, y, size; };
inline Slot slot(int index, int width, int height, int requested)
{
    const int extent = std::max(240, std::min(width, height));
    const double center = 88. * std::min(1., extent / 312.);
    const int limit = std::max(32, std::min(72, int((extent * .5 - 10 - center) / 1.2071067812)));
    const int size = std::clamp(requested, 32, limit);
    const double radius = (extent - size - 16) * .5;
    const double angle = (index % page_size) * (2. * pi / page_size);
    return {int(std::lround(width * .5 + std::sin(angle) * radius - size * .5)),
            int(std::lround(height * .5 + std::cos(angle) * radius - size * .5)), size};
}
inline int insertion(int x, int y, int width, int height, int page, int count)
{
    page = std::clamp(page, 0, pages(count) - 1);
    double angle = std::atan2(double(x) - width * .5, double(y) - height * .5);
    if (angle < 0.) angle += 2. * pi;
    const int index = int(std::lround(angle / (2. * pi / page_size))) % page_size;
    return std::min(std::max(0, count), page * page_size + index);
}
}
#endif
