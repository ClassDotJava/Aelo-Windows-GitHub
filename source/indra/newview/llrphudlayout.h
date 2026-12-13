/** Shared geometry for the Orbit HUD. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace RPHudLayout
{
enum class Part { LeftRail, RightRail, ActionBar, Compass, Profile, Balance, Time, Performance, Notifications };

struct SizeSetting
{
    const char* key;
    int initial, minimum, maximum;
};

inline constexpr std::array<SizeSetting, 9> sizeSettings{{
    {"left", 32, 24, 64}, {"right", 36, 24, 64}, {"action", 40, 24, 64},
    {"compass", 100, 75, 150}, {"profile", 100, 65, 145}, {"balance", 100, 75, 145},
    {"time", 100, 65, 150}, {"performance", 100, 75, 150}, {"notifications", 100, 65, 150}
}};

inline constexpr int scaledSize(int size, int percent)
{
    return (size * percent + 50) / 100;
}

struct NavigationRail
{
    std::array<int, 4> keys{};
    int top = 0, span = 0;
};

inline constexpr NavigationRail fitNavigationRail(std::array<int, 4> keys, int gap, int roof,
                                                  int floor, int center, bool centered, bool autoFit)
{
    const int room = roof - floor, gaps = 3 * gap;
    int total = keys[0] + keys[1] + keys[2] + keys[3];
    if (total + gaps > room)
    {
        if (!autoFit || room < 4 * 24 + gaps) return {};
        // Each real button retains a 24px target. Share the remaining space
        // according to the requested sizes, including per-button overrides.
        const int spare = room - gaps - 4 * 24, requested = total - 4 * 24;
        total = 0;
        for (auto& key : keys)
        {
            key = 24 + (key - 24) * spare / std::max(1, requested);
            total += key;
        }
    }
    const int span = total + gaps;
    return {keys, centered ? std::clamp(center + span / 2, floor + span, roof) : roof, span};
}

inline constexpr int actionGap = 4;
inline constexpr int splitAfter = 3;

struct ActionRow
{
    int visible, span, height;
};

// Halo and Orbit use the same physical controls for every illustrated theme.
// Artwork is fitted *inside* this row; a wide painted key cannot change where
// an adjacent command, its tooltip or All tools will land on the next theme.
template<std::size_t N> struct PremiumActions
{
    std::array<int,N> heights{}, widths{};
    ActionRow row{};
    int overflowHeight=0, overflowWidth=0, leftEnd=0, rightEnd=0, frameHeight=0;
};

inline constexpr int premiumKeyWidth(int height,int caption)
{
    return caption ? (5*(height+caption)+2)/4 : height;
}

template<std::size_t N>
constexpr PremiumActions<N> fitPremiumActions(int width,const std::array<int,N>& requested,
    int count,int overflow,int caption,int percent,bool autoFit,float trayEnds=0.f,bool globeTray=false)
{
    const int inset=scaledSize(8,percent),gap=scaledSize(4,percent),padding=scaledSize(8,percent);
    const int available=std::max(0,width-2*inset);
    const auto fit=[&](int fraction){
        PremiumActions<N> result;
        const auto size=[&](int px){
            const int floor=std::min(px,std::max(24,scaledSize(30,percent)));
            return std::max(floor,(px*fraction+50)/100);
        };
        // The largest protected left painting is Moonveil (1.742:1); the
        // largest right one is Pixel Blush's console corner and rabbit (432:230).
        // ISOLINE has a square globe well and a narrow trailing inset. Use
        // those dimensions during fitting so visible tools are never dropped
        // to reserve space for painted ornaments that are absent.
        const auto leftEnd=[&](int h){return globeTray?h:(175*h+99)/100;};
        const auto rightEnd=[&](int h){return globeTray?std::min(h,scaledSize(10,percent)):(188*h+99)/100;};
        result.overflowHeight=size(overflow);
        result.overflowWidth=premiumKeyWidth(result.overflowHeight,caption);
        if(result.overflowWidth>available)return result;
        const auto accept=[&](int visible,int span,int height){
            const int h=globeTray?height+2*padding:std::min(height+2*padding,available*13/100);
            if(span+leftEnd(h)+rightEnd(h)>available)return false;
            // Painted trays grow with the keys: leave every theme room for its ends.
            if(!globeTray && trayEnds>0.f && span+int(float(height)*trayEnds)+8>available)return false;
            result.row={visible,span,height};
            result.leftEnd=leftEnd(h);
            result.rightEnd=rightEnd(h);
            result.frameHeight=h;
            return true;
        };
        if(!accept(0,result.overflowWidth,result.overflowHeight+caption)){
            // An extremely narrow viewport still leaves All tools reachable.
            result.row={0,result.overflowWidth,result.overflowHeight+caption};
            const int space=available-result.row.span;
            if (globeTray)
            {
                result.frameHeight=result.row.height+2*padding;
                result.rightEnd=std::min(space/2,scaledSize(10,percent));
                result.leftEnd=std::min(result.frameHeight,space-result.rightEnd);
                return result;
            }
            int h=space*100/363;
            if(leftEnd(h)+rightEnd(h)>space)--h;
            result.frameHeight=h;
            result.leftEnd=leftEnd(h);
            result.rightEnd=rightEnd(h);
            return result;
        }
        for(int i=0;i<count;++i){
            result.heights[i]=size(requested[i]);
            result.widths[i]=premiumKeyWidth(result.heights[i],caption);
            if(!accept(i+1,result.row.span+gap+result.widths[i],
                std::max(result.row.height,result.heights[i]+caption)))break;
        }
        return result;
    };
    auto normal=fit(100);
    if(!autoFit||normal.row.visible==count)return normal;
    auto compact=fit(75);
    if(compact.row.visible==normal.row.visible)return normal;
    // Use the largest button size that exposes the same tools as the minimum.
    int low=75,high=100;
    while(high-low>1){
        const int mid=(low+high)/2;
        auto next=fit(mid);
        if(next.row.visible==compact.row.visible){low=mid;compact=next;}else high=mid;
    }
    return compact;
}

template<class ButtonSizes>
inline constexpr ActionRow fitActions(int width, const ButtonSizes& sizes, int count, int overflowSize,
    int gap = actionGap, int split = 0, int inset = 8)
{
    if (width < overflowSize + 2 * inset) return {};
    ActionRow row{0, overflowSize, overflowSize};
    for (int i = 0; i < count; ++i)
    {
        const int space = gap + (i == splitAfter ? split : 0);
        if (row.span + sizes[i] + space > width - 2 * inset) break;
        row.span += sizes[i] + space;
        row.height = std::max(row.height, sizes[i]);
        ++row.visible;
    }
    return row;
}

// When a dock holds more tools than fit, its buttons shrink (not below
// `minimum`) until they all fit or the minimum is reached. Returns the scale
// applied, 1 when everything already fits.
inline float shrinkToFit(int available, int total, int count, int gap, float minimumScale)
{
    if (count <= 0 || available <= 0 || total <= available) return 1.f;
    const int gaps = gap * std::max(0, count - 1);
    const float scale = float(available - gaps) / float(std::max(1, total - gaps));
    return std::max(minimumScale, std::min(1.f, scale));
}

struct Bounds
{
    int left, bottom, right, top;

    constexpr bool operator==(const Bounds& other) const
    {
        return left == other.left && bottom == other.bottom &&
            right == other.right && top == other.top;
    }
    constexpr int width() const { return right - left; }
    constexpr int height() const { return top - bottom; }
    constexpr bool contains(const Bounds& other) const
    {
        return left <= other.left && bottom <= other.bottom &&
            right >= other.right && top >= other.top;
    }
    constexpr bool overlaps(const Bounds& other) const
    {
        return width() > 0 && height() > 0 && other.width() > 0 && other.height() > 0 &&
            left < other.right && other.left < right &&
            bottom < other.top && other.bottom < top;
    }
};

struct Layout
{
    Bounds screen, actions, walk, tooltip, chiclets, chat, toasts;
    int actionSize, actionGap;
};

struct CreatorLayout
{
    Bounds header, dock, inspector, status;
    int button, columns;
};
// Logical UI units; monitor and per-window DPI stay owned by native views.
inline constexpr CreatorLayout creatorWorkspace(int width, int height, bool compact, int preferredWidth = 0, int toolCount = 13)
{
    const int inset = 12, gap = 8;
    const int top = std::max(inset, height - inset);
    const int headerHeight = width < 1160 ? 88 : 48;
    const int button = compact ? 32 : 40;
    const int room = std::max(button + 16, top - headerHeight - 100);
    const int rows = std::max(1, (room - gap) / (button + gap));
    const int columns = std::clamp((std::max(1,toolCount) + rows - 1) / rows, 1, 4);
    const int dockWidth = columns * (button + gap) + gap;
    const int inspectorWidth = std::clamp(preferredWidth > 0 ? preferredWidth : width / 3, 430, 560);
    const int right = std::max(inset, width - inset);
    return {{inset, top - headerHeight, right, top},
        {inset, 100, inset + dockWidth, top - headerHeight - gap},
        {std::max(inset + dockWidth + gap, right - inspectorWidth), 100, right, top - headerHeight - gap},
        {inset, inset, right, 88}, button, columns};
}

template<std::size_t N>
constexpr Bounds noticeBubble(Bounds safe, Bounds target, int width, int height,
                              const std::array<Bounds, N>& obstacles)
{
    constexpr int gap = 5;
    if (target.width() <= 0 || target.height() <= 0 ||
        safe.width() < width || safe.height() < height) return {};
    const int y = std::clamp((target.top + target.bottom - height) / 2, safe.bottom, safe.top - height);
    const int x = std::clamp((target.right + target.left - width) / 2, safe.left, safe.right - width);
    const Bounds candidates[] = {
        {target.right + gap, y, target.right + gap + width, y + height},
        {target.left - gap - width, y, target.left - gap, y + height},
        {x, target.top + gap, x + width, target.top + gap + height},
        {x, target.bottom - gap - height, x + width, target.bottom - gap}};
    for (std::size_t direction = 0; direction < 4; ++direction)
    {
        const Bounds start = candidates[direction];
        Bounds box = start;
        for (std::size_t step = 0; step <= N; ++step)
        {
            if (!safe.contains(box) || std::max({box.left - start.left, start.left - box.left,
                                                box.bottom - start.bottom, start.bottom - box.bottom}) > 48)
                break;
            bool blocked = false;
            for (const auto& obstacle : obstacles)
            {
                if (!box.overlaps(obstacle)) continue;
                blocked = true;
                if (direction == 0) { box.left = obstacle.right + gap; box.right = box.left + width; }
                if (direction == 1) { box.right = obstacle.left - gap; box.left = box.right - width; }
                if (direction == 2) { box.bottom = obstacle.top + gap; box.top = box.bottom + height; }
                if (direction == 3) { box.top = obstacle.bottom - gap; box.bottom = box.top - height; }
                break;
            }
            if (!blocked) return box;
        }
    }
    return {};
}

inline constexpr Bounds placeObjectDialog(Bounds safe, int width, int height, int x, int y, bool anchored)
{
    constexpr int gap = 24;
    int left = safe.left + (safe.width() - width) / 2;
    int bottom = safe.bottom + (safe.height() - height) / 2;
    if (anchored)
    {
        if (x + gap + width <= safe.right) left = x + gap;
        else if (x - gap - width >= safe.left) left = x - gap - width;
        bottom = y - height / 2;
    }
    left = std::clamp(left, safe.left, std::max(safe.left, safe.right - width));
    bottom = std::clamp(bottom, safe.bottom, std::max(safe.bottom, safe.top - height));
    return {left, bottom, left + width, bottom + height};
}

inline constexpr int actionCapacity(int width, int buttonSize, int maximumSlots)
{
    return std::clamp((width - 12) / (buttonSize + 4) - 1, 0, maximumSlots);
}

inline constexpr Layout arrangeRow(int width, int height, ActionRow row, int leftRailRight,
    int alignment = 0, int inset = 8, int arc = 0, int gap = actionGap, int leftEnd = 0, int trayHeight = 0, int rightEnd = -1,
    int keyLift = -1)
{
    if (!row.span || height < 172)
        return {{0, 0, width, height}, {}, {}, {}, {}, {}, {}, 0, gap};
    const int span = row.span;
    if(rightEnd<0)rightEnd=leftEnd;
    const int trayWidth=leftEnd+span+rightEnd;
    const int trayLeft=alignment<0?inset:alignment>0?width-inset-trayWidth:(width-trayWidth)/2;
    const int left=trayLeft+leftEnd;
    // keyLift seats the keys in a painted tray that is not centred in its picture.
    const int keyBottom=inset+(keyLift>=0?keyLift:std::max(0,(trayHeight-row.height+1)/2));
    const Bounds actions{left, keyBottom, left + span, keyBottom + row.height + arc};
    const int trayTop=std::max(actions.top,inset+trayHeight);
    const int walkBottom = trayLeft < 157 ? trayTop + 8 : 8;
    const int right = std::max(8, width - 8);
    const bool narrow = right - actions.right - rightEnd < 104;
    const int chicletBottom = narrow ? std::min(walkBottom + 124, height - 32) : 8;
    const Bounds walk{8, walkBottom, std::min(141, width), std::min(walkBottom + 116, height)};
    const Bounds chiclets{narrow ? std::max(8, right - 250) : std::max(actions.right + rightEnd + 12, right - 320),
        chicletBottom, right, chicletBottom + 30};
    const int toastRight = std::max(8, width - 80);
    const int toastLeft = std::max(8, toastRight - 340);
    const int toastTop = std::max(chiclets.top, height - 96);
    const int toastFloor = toastLeft < walk.right ? walk.top : trayTop;
    const int toastBottom = std::min(toastTop, std::max(chiclets.top, toastFloor) + 8);
    const Bounds toasts{toastLeft, toastBottom, toastRight, toastTop};
    const int chatBottom = walk.top + 8;
    const int chatLeft = std::min(width >= 880 ? 146 : 68, right);
    const bool sideBySide = toasts.left - chatLeft >= 360;
    const int chatCeiling = narrow ? std::min(toasts.bottom, chiclets.bottom) : toasts.bottom;
    const Bounds chat{chatLeft, std::min(chatBottom, height - 72),
        sideBySide ? toasts.left - 8 : std::max(chatLeft, toastRight),
        sideBySide ? height - 72 : std::max(std::min(chatBottom, height - 72), chatCeiling - 8)};
    const int tipLeft = std::min(right, leftRailRight + 8);
    const Bounds tip{tipLeft, height - 60,
        std::max(tipLeft, width / 2 - 184), height - 12};
    return {{0, 0, width, height}, actions, walk, tip, chiclets, chat, toasts, row.height, gap};
}

inline constexpr int lift(int index, int count, int arc)
{
    if (count < 3 || !arc) return 0;
    const int edge = count - 1, offset = 2 * index - edge;
    return arc * (edge * edge - offset * offset) / (edge * edge);
}

inline constexpr Layout arrange(int width, int height, int count, int leftRailRight, int maximumActionSize = 40)
{
    count = std::max(1, count);
    if (width < count + 16 + actionGap * (count - 1))
        return arrangeRow(width, height, {}, leftRailRight);
    const int size = std::clamp((width - 16 - actionGap * (count - 1)) / count, 1, maximumActionSize);
    return arrangeRow(width, height, {count - 1, count * size + (count - 1) * actionGap, size}, leftRailRight);
}

// A single corridor between the compass/scene and the actual gauge column.
inline constexpr Bounds notificationZone(int width, int height, int compassRight, int gaugeLeft)
{
    const int right = std::max(8, gaugeLeft - 14);
    const int left = std::min(right, std::max({width / 2 + 24, compassRight + 12, right - 364}));
    const int top = std::max(8, height - 18);
    return {left, std::min(top, std::max(8, height - 424)), right, top};
}

inline constexpr int badgeCenter(int left, int right, int width, int badgeWidth)
{
    return std::clamp(right - badgeWidth / 2 - 3, left + badgeWidth / 2,
        std::max(left + badgeWidth / 2, width - badgeWidth / 2));
}
}
