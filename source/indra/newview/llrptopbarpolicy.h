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
    bool arrows, performance, mixer, voice;
};

struct OrbitInstrument { int x=0,width=0; };
struct OrbitHeader
{
    int left=0,top=8,width=0,height=46;
    OrbitInstrument compass,place,back,forward,favorite,search,wallet,clock,performance,voice,mute,mixer,renderer,alerts,settings,avatar;
};

// One navigation instrument with a fixed maximum width. Optional readouts
// fold into Status from right to left without shifting the row below the HUD.
inline OrbitHeader orbitHeader(int viewportWidth)
{
    OrbitHeader h;
    h.width=std::clamp(viewportWidth-24,0,1080);
    h.left=(viewportWidth-h.width)/2;
    if (h.width<530) return h;
    int end=h.left+h.width-8;
    auto take=[&](int w){end-=w;OrbitInstrument s{end,w};end-=5;return s;};
    h.avatar=take(32); h.settings=take(28); h.alerts=take(30);
    if (h.width>=996) h.renderer=take(28);
    if (h.width>=930) h.mixer=take(28);
    if (h.width>=720) h.mute=take(28);
    h.voice=take(28);
    if (h.width>=980) h.performance=take(62);
    if (h.width>=800) h.clock=take(82);
    h.wallet=take(h.width>=800?86:74);
    h.compass={h.left+8,h.width>=900?134:h.width>=700?96:72};
    const int placeLeft=h.compass.x+h.compass.width+9;
    const int spare=end-placeLeft;
    const int searchWidth=std::clamp(spare*48/100,104,246);
    h.search={end-searchWidth,searchWidth};
    h.favorite={h.search.x-33,26};
    int placeEnd=h.favorite.x-3;
    if (h.width>=1060)
    {
        h.forward={placeEnd-26,26};
        h.back={h.forward.x-28,26};
        placeEnd=h.back.x-3;
    }
    h.place={placeLeft,placeEnd-placeLeft};
    return h;
}

// Horizontal hit lanes shared by the inlaid and compact Halo controls.
struct KeyStrip
{
    int left=0,width=0,key=0;
    OrbitInstrument voice,mute,mixer,back,forward,favorite,label,pause,clock,performance;

    void moveTo(int x)
    {
        for (auto* lane : {&voice,&mute,&mixer,&back,&forward,&favorite,&label,&pause,&clock,&performance})
            if (lane->width) lane->x+=x-left;
        left=x;
    }
};
inline KeyStrip keyStrip(int centre,int leftLimit,int rightLimit,int key,bool roleplay,bool compact=false)
{
    constexpr int labelWidth=108,pauseWidth=100;
    const int pad=compact?3:4,gap=compact?0:1,divide=compact?8:9;
    const int clockWidth=roleplay?96:compact?58:88,performanceWidth=compact?28:54;
    KeyStrip s;
    s.key=key;
    const int room=2*std::min(centre-leftLimit,rightLimit-centre);
    int total=2*pad+3*key+2*gap;
    const auto add=[&](int w){ if (total+w>room) return false; total+=w; return true; };
    const bool star=add(divide+key);
    const bool needs=roleplay && add(divide+labelWidth+gap+pauseWidth);
    const bool clock=add(divide+clockWidth);
    const bool arrows=star && add(2*(key+gap));
    const bool performance=clock && add(gap+performanceWidth);
    s.width=total;
    s.left=centre-total/2;
    int x=s.left+pad;
    const auto put=[&](OrbitInstrument& at,int w){ at={x,w}; x+=w+gap; };
    put(s.voice,key); put(s.mute,key); put(s.mixer,key);
    if (star)
    {
        x+=divide-gap;
        if (arrows) { put(s.back,key); put(s.forward,key); }
        put(s.favorite,key);
    }
    if (needs) { x+=divide-gap; put(s.label,labelWidth); put(s.pause,pauseWidth); }
    if (clock) { x+=divide-gap; put(s.clock,clockWidth); }
    if (performance) put(s.performance,performanceWidth);
    return s;
}

// Use the header's reading well, rather than the viewport edge: illustrated
// end caps and ornaments must never share space with the live Halo controls.
inline HaloHeader haloHeader(int left, int right, int preferredPlace, int clockWidth,
                             bool roleplay, bool illustrated, int artCap=16)
{
    // Premium art frames each bar on its own. Reserve both painted end caps
    // before the next bar; Pixel Blush's strawberries need wider caps.
    const int gap = illustrated ? 2*artCap+12 : 12;
    constexpr int pad = 6, youWidth = 162;
    const int time = std::clamp(clockWidth, 124, 160);
    const int roleplayWidth = roleplay ? 224 : 0;
    const int fixed = 2 * pad + 6 + time + roleplayWidth;
    // Wider illustrated caps leave less room at the minimum bar width.
    // Compact the alert keys before allowing either bar's artwork to overlap.
    const int key = illustrated && artCap>16 ?
        std::clamp((right-left-youWidth-2*gap-fixed-3*8)/4,30,36) : illustrated ? 36 : 44;
    // Renderer settings stays beside sound in both layouts. At narrow widths,
    // keep the main actions reachable and leave the mixer in All tools.
    const bool mixer = right - left >= youWidth + 5 * key + 4 * 8 + 2 * gap + fixed + 160;
    // Voice joins them wherever the place name keeps its full width.
    const bool voice = right - left >= youWidth + 6 * key + 5 * 8 + 2 * gap + fixed + 160;
    const int keys = (mixer ? 5 : 4) + (voice ? 1 : 0);
    const int alertsWidth = keys * key + (keys - 1) * 8;
    const int available = std::max(0, right - left - youWidth - alertsWidth - 2 * gap);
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
            key, place, time, arrows, performance, mixer, voice};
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
