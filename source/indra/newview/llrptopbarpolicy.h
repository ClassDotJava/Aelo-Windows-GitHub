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

struct HaloHeader
{
    int youLeft, youWidth, alertsLeft, alertsWidth, whereLeft, whereWidth;
    int keySize, placeWidth, timeWidth;
    bool arrows, performance;
};

// Use the header's reading well, rather than the viewport edge: illustrated
// end caps and ornaments must never share space with the live Halo controls.
inline HaloHeader haloHeader(int left, int right, int preferredPlace, int clockWidth,
                             bool roleplay, bool illustrated)
{
    // Premium art frames each bar on its own: its caps take 16px either side
    // of the bar and its rim overhangs 6px, so illustrated bars sit further apart.
    const int gap = illustrated ? 44 : 12;
    constexpr int pad = 6, youWidth = 162;
    const int key = illustrated ? 36 : 44;
    const int alertsWidth = 4 * key + 3 * 8;
    const int available = std::max(0, right - left - youWidth - alertsWidth - 2 * gap);
    const int time = std::clamp(clockWidth, 124, 160);
    const int roleplayWidth = roleplay ? 224 : 0;
    const int fixed = 2 * pad + 6 + time + roleplayWidth;
    // Drop the optional heading-history arrows and performance label before
    // shrinking the place name. RP actions, the clock and alerts stay reachable.
    const bool performance = available >= fixed + 160 + 60;
    const bool arrows = available >= fixed + 200 + (performance ? 60 : 0) + 70;
    const int extras = (performance ? 60 : 0) + (arrows ? 70 : 0);
    const int place = std::min(std::clamp(preferredPlace, 160, 300), std::max(0, available - fixed - extras));
    const int whereWidth = fixed + extras + place;
    const int lowest = left + youWidth + gap;
    const int highest = std::max(lowest, right - alertsWidth - gap - whereWidth);
    const int whereLeft = std::clamp((left + right - whereWidth) / 2, lowest, highest);
    return {left, youWidth, right - alertsWidth, alertsWidth, whereLeft, whereWidth,
            key, place, time, arrows, performance};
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
