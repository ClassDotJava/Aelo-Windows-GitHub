/** Paper theatre cues for Ink & Mischief. LGPL-2.1-only. */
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
    int entrance=-1, glance=-1;
    bool moving() const
    {
        return delivery>=0 || entrance>=0 || glance>=0 || shutter>=0 || voice>=0 || landscape>=0;
    }
};
struct Motion
{
    double delivery=-1., shutter=-1., voice=-1., landscape=-1.;
    double entrance=-1., quietSince=0.;
    int previous=-1;
    Frame advance(double now,int unreadCount,bool animate)
    {
        // The cat lives on the dock. Only the envelope represents an unread IM.
        // Existing messages get a pinned letter without a fresh delivery.
        const int count=std::max(0,unreadCount);
        if (animate && previous<0) entrance=now;
        if (animate && previous>=0 && count>previous && (delivery<0. || now-delivery>=26./12.))
        {
            entrance=-1.;
            delivery=now;
        }
        if (!count) delivery=-1.;
        previous=count;
        const auto cel=[&](double& start,int duration) {
            if (start<0.) return -1;
            const double age=(now-start)*12.;
            if (!animate || age<0. || age>=duration) { start=-1.; return -1; }
            return int(age);
        };
        Frame frame{cel(delivery,26),cel(shutter,4),cel(voice,5),cel(landscape,12),count>0};
        frame.entrance=cel(entrance,12);
        if (!animate || frame.entrance>=0 || frame.delivery>=0) quietSince=now;
        // A short look over the edge between long holds of the resting drawing.
        if (animate && now-quietSince>=4.5)
        {
            const int phase=int(std::fmod(now-quietSince-4.5,7.)*12.);
            if (phase<16) frame.glance=phase;
        }
        return frame;
    }
};

// Atlas pixels are top-down. Positions are measured from the painted key's
// upper edge in key widths. Clip the disappearing drawings at the paper lip.
template<class Emit> bool courier(const Frame& frame,Emit emit)
{
    const int i=frame.delivery;
    const auto sprite=[&](int u,int v,int w,int h,float x,float y,float size,float clip) {
        const float scale=size/float(w);
        const float visible=std::min(float(h),(clip-y)/scale);
        if (visible>0.f) emit(x,y,x+size,y+visible*scale,float(u),float(v),float(u+w),float(v)+visible);
    };
    float head=1.f, tail=1.f, flick=0.f;
    if (frame.entrance>=0)
    {
        // Ears first, then the paws and the curl of the tail.
        constexpr float rise[]={.32f,.42f,.64f,.89f,1.f,.97f,.94f,.98f,1.f};
        const int step=frame.entrance;
        head=rise[std::min(step,8)];
        tail=step<3 ? .06f : rise[std::min(step-3,8)];
        flick=.045f*std::sin(float(step)*.57f);
    }
    else if (i>=0 || frame.glance>=0)
    {
        const int step=i>=0 ? i : frame.glance;
        constexpr float dip[]={1.f,.94f,.82f,.69f,.63f,.63f,.72f,.91f,1.f,.97f,1.f};
        const float lift=dip[std::min(step,10)];
        head=i>=0 ? lift : .55f+.45f*lift;
        tail=.92f+.08f*std::cos(float(step)*.79f);
        flick=.085f*std::sin(float(step)*.79f);
    }
    sprite(258,2,114,172,-.60f+flick,-.62f*tail,.44f,0.f);
    sprite(2,2,252,191,-.18f,.09f-.82f*head,1.08f,.09f);
    if (!frame.unread || (i>=0 && i<9)) return true;
    // The clip bounces once on contact. The letter stays until read.
    constexpr float drop[]={-.39f,-.31f,-.16f,.036f,-.022f};
    const float offset=i>=9 && i<14?drop[i-9]:0.f;
    sprite(386,2,124,114,std::min(.62f,.615f+offset*.34f),-.165f+offset,.38f,1.f);
    return true;
}
}
