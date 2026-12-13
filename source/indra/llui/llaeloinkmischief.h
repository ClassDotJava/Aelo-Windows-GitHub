/** One-shot paper theatre cues for Ink & Mischief. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

namespace AeloInkMischief
{
inline constexpr std::string_view id="ink_mischief";
inline constexpr int width=512, height=256;
inline constexpr char courierFile[]="aurexa/premium-reference-2026/ink_mischief-courier.png";

// Animation on twos. A held drawing is independent of the viewer's frame rate.
struct Frame
{
    int delivery=-1, shutter=-1, voice=-1, landscape=-1;
    bool unread=false;
    bool moving() const { return delivery>=0 || shutter>=0 || voice>=0 || landscape>=0; }
};
struct Motion
{
    double delivery=-1., shutter=-1., voice=-1., landscape=-1.;
    bool initialized=false, previous=false;
    Frame advance(double now,bool unread,bool animate)
    {
        // Applying a theme, restoring focus or turning animations on with old
        // mail in the inbox should show the pinned letter without redelivery.
        if (animate && initialized && unread && !previous) delivery=now;
        if (!unread) delivery=-1.;
        previous=unread;
        initialized=true;
        const auto cel=[&](double& start,int count) {
            if (start<0.) return -1;
            const double age=(now-start)*12.;
            if (!animate || age<0. || age>=count) { start=-1.; return -1; }
            return int(age);
        };
        return {cel(delivery,26),cel(shutter,4),cel(voice,5),cel(landscape,12),unread};
    }
};

// Atlas pixels are top-down. Positions are measured from the painted key's
// upper edge in key widths. Clip the disappearing drawings at the paper lip.
template<class Emit> bool courier(const Frame& frame,Emit emit)
{
    if (!frame.unread) return false;
    const int i=frame.delivery;
    const auto sprite=[&](int u,int v,int w,int h,float x,float y,float size,float clip) {
        const float scale=size/float(w);
        const float visible=std::min(float(h),(clip-y)/scale);
        if (visible>0.f) emit(x,y,x+size,y+visible*scale,float(u),float(v),float(u+w),float(v)+visible);
    };
    if (i>=0)
    {
        constexpr float rise[]={.12f,.21f,.21f,.48f,.84f,1.f,.97f};
        constexpr float tuck[]={.91f,.74f,.48f,.22f,.12f};
        const auto lift=[&](int step){
            if(step<0 || step>=21)return 0.f;
            if(step<7)return rise[step];
            return step<16?.97f:tuck[step-16];
        };
        const float tail=lift(i-5);
        const float flick=.045f*std::sin(float(i)*.69f);
        sprite(258,2,114,172,-.60f+flick,-.62f*tail,.44f,0.f);
        sprite(2,2,252,191,-.18f,.09f-.82f*lift(i),1.08f,.09f);
        if (i<9) return true;
    }
    // The clip bounces once on contact. The letter stays until read.
    constexpr float drop[]={-.39f,-.31f,-.16f,.036f,-.022f};
    const float offset=i>=9 && i<14?drop[i-9]:0.f;
    sprite(386,2,124,114,.615f+offset*.34f,-.165f+offset,.38f,1.f);
    return true;
}
}
