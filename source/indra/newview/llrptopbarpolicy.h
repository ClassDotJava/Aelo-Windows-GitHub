/** Orbit geometry and routing rules. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <cmath>
#include <string>

namespace RPTopBarPolicy
{
struct Layout
{
    bool compact, tiny;
    int domeWidth, slotGap, slotSize, wheelRadius;
};

inline Layout layout(int width, int height, bool idle)
{
    const bool compact = width < 530 || height < 425;
    const bool tiny = width < 390 || height < 330;
    const int slotGap = std::clamp((width - 15) / 10, 19, 42);
    return {compact, tiny, idle ? 62 : std::clamp(width - (compact ? 121 : 220), 132, 350),
        slotGap, std::min(35, slotGap - 2), std::clamp(std::min(width, height) / 2 - 8, 90, 170)};
}

inline int travelSlot(bool arcOpen, bool controlOnly, bool textFocus, int key)
{
    return arcOpen && controlOnly && !textFocus && key >= '1' && key <= '9' ? key - '1' : -1;
}

inline float easedHeading(float current, float target, float blend)
{
    return std::remainder(current + std::remainder(target - current, 360.f) * blend, 360.f);
}

inline std::string unreadBadge(int count)
{
    if (count <= 0) return {};
    return count > 99 ? "99+" : std::to_string(count);
}
}
