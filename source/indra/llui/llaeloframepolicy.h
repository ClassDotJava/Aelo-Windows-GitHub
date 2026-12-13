/** Shared pixel geometry for native theme art. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace AeloFramePolicy
{
struct Frame
{
    // Authored source pixels, ordered left, top, right, bottom.
    std::array<int, 4> margins{};
    int tier = 1;
    int minAspect = 100, maxAspect = 2400; // width / height, as percentages
    int inset = 8; // extra spacing in UI coordinates

    constexpr bool fitsSource(int width, int height) const
    {
        return margins[0] > 0 && margins[1] > 0 && margins[2] > 0 && margins[3] > 0 &&
            margins[0] + margins[2] < width && margins[1] + margins[3] < height;
    }
};

// An illustrated title bar is taller than the native one. The window grows to
// make room for it, so the controls below keep the space they were designed
// for. Fixed windows grow by the whole difference; resizable ones only when
// they would end up below their minimum. growth is how much was added, so
// switching theme takes off exactly that and the saved size never drifts.
struct HeaderFit { int height = 0, growth = 0; };
constexpr HeaderFit fitHeader(int outer, int growth, int oldExtra, int extra,
                              int minimum, bool resizable, int screen)
{
    // A window the resident has since enlarged keeps its chosen size.
    const int natural = resizable && outer > minimum + oldExtra ? outer : outer - growth;
    int added = !extra ? 0 : resizable ? minimum + extra - natural : extra;
    if (added > screen - natural) added = screen - natural;
    if (added < 0) added = 0;
    return {natural + added, added};
}

struct Axis { std::array<int, 4> source{}, destination{}; };

// Start/end coordinates are device pixels. Inner edges keep their thickness at
// every destination length. Adjacent slices use identical endpoints.
inline bool sliceAxis(int pixels, int first, int last, int source,
                      int leading, int trailing, Axis& axis)
{
    if (leading < 1 || trailing < 1 || leading + trailing >= source ||
        leading + trailing >= pixels) return false;
    axis = {{0, leading, source - trailing, source},
            {first, first + leading, last - trailing, last}};
    return true;
}

inline bool looksLikeID(std::string_view value)
{
    if (value.size() != 36) return false;
    for (size_t i = 0; i < value.size(); ++i)
    {
        const char c = value[i];
        if (i == 8 || i == 13 || i == 18 || i == 23)
        {
            if (c != '-') return false;
        }
        else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                   (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}

inline bool containsID(std::string_view value)
{
    for (size_t i = 0; i + 36 <= value.size(); ++i)
        if (value[i + 8] == '-' && looksLikeID(value.substr(i, 36))) return true;
    return false;
}

inline std::string systemDisplay(std::string_view value, bool keepNativeNameLinks = false)
{
    std::string result;
    size_t previous = 0;
    for (size_t i = 0; i + 36 <= value.size(); ++i)
    {
        if (value[i + 8] != '-' || !looksLikeID(value.substr(i, 36))) continue;
        if (keepNativeNameLinks)
        {
            const auto head = value.substr(0, i);
            const auto tail = value.substr(i + 36);
            // The URL renderer resolves these labels in the avatar/group cache.
            // Keep the action target while only displaying the resolved name.
            if ((head.ends_with("secondlife:///app/agent/") &&
                 (tail.starts_with("/about") || tail.starts_with("/inspect") || tail.starts_with("/displayname"))) ||
                (head.ends_with("secondlife:///app/group/") && tail.starts_with("/about")))
            {
                i += 35;
                continue;
            }
        }
        result.append(value.substr(previous, i - previous));
        result += "Unknown";
        i += 35;
        previous = i + 1;
    }
    result.append(value.substr(previous));
    return result;
}
}
