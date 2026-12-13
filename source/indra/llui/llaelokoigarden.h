/** Articulated pond and porcelain details for Koi Garden. LGPL-2.1-only. */
#pragma once
#include "llaelocraftedlayout.h"
#include <algorithm>
#include <cmath>

namespace AeloKoiGarden
{
inline bool waterRipples=true, petalDrift=true;
inline constexpr float tau=6.28318530718f;
inline float phase(double seconds) { return float(std::fmod(seconds,12.))*tau/12.f; }

// The photograph is a curved, top-down fish. Swim around the center of the
// open water at the left end of the tray. Keep the head rigid and fan the tail
// out behind the turn. The texture never includes the lake bed or the rim.
inline AeloCrafted::Point swim(float x,float y,float t)
{
    const float tail=std::clamp((72.f-y)/54.f,0.f,1.f);
    const float fin=std::clamp((y-85.f)/14.f,0.f,1.f);
    const float a=-t+.18f*std::sin(t*2.f);
    const float u=x-69.f+tail*tail*12.f*std::sin(11.f*t+tail*1.8f);
    const float v=y-47.f+3.f*fin*std::sin(15.f*t)+3.f*std::sin(t*3.f);
    return {99.f+.92f*(u*std::cos(a)-v*std::sin(a)),
            82.f+.69f*(v*std::cos(a)+u*std::sin(a))};
}

template<class Emit> void petals(float width,float height,double seconds,Emit emit)
{
    if(!petalDrift)return;
    using namespace AeloCrafted;
    const float scale=std::min({width*.068f,height*.024f,5.f});
    for(int i=0;i<4;++i)
    {
        const float p=std::fmod(float(std::fmod(seconds,12.))/4.f+.25f*float(i),1.f);
        const float a=p*tau+float(i)*1.7f;
        const float alpha=.90f*std::min({1.f,p*7.f,(1.f-p)*5.f});
        const float x=width*(.81f+.094f*std::sin(a)+.035f*std::sin(2.f*a));
        const float y=height*(.15f+.76f*p);
        const float s=std::sin(2.f*a),c=std::cos(2.f*a);
        const auto vertex=[&](float u,float v,Tint color){
            return Colored{x+scale*(c*u-s*v),y+scale*(s*u+c*v),color};
        };
        const auto tip=vertex(0,1,{.79f,.45f,.80f,alpha});
        const auto lip=vertex(.07f,-.85f,{1.f,.92f,1.f,alpha});
        emit(tip,vertex(-.66f,-.25f,{.96f,.75f,.95f,alpha}),lip);
        emit(lip,vertex(.52f,-.43f,{.73f,.51f,.84f,alpha}),tip);
    }
}

template<class Map,class Emit> void wakes(float height,float t,Map map,Emit emit)
{
    if(!waterRipples)return;
    using namespace AeloCrafted;
    for(int i=0;i<3;++i)
    {
        const float progress=std::fmod(t*6.f/tau+float(i)/3.f,1.f);
        const auto nose=swim(105.f,76.f,t-progress*tau/6.f);
        const float radius=3.f+17.f*progress;
        const auto point=[&](float angle){
            return map((nose.x+radius*std::cos(angle))/1176.f,
                       (nose.y+.47f*radius*std::sin(angle))/156.f);
        };
        const float opacity=.76f*std::sin(progress*3.14159265f);
        for(int j=0;j<20;++j)
        {
            if(j==4 || j==5 || j==15)continue;
            const float a=t+.05f*float(j)*tau;
            line(point(a),point(a+.05f*tau),std::max(.72f,height*.009f),
                 {.86f,.98f,.88f,opacity},emit);
        }
    }
}

// Login and Home use a 1152 x 648 painting. Keep its framing fixed even
// when the user switches motion off. Positions below are in painting pixels.
struct Pond
{
    float scale, left, top;
    explicit Pond(float w,float h):scale(std::max(w/1152.f,h/648.f)),
        left(std::max(0.f,(1152.f-w/scale)*.5f)),top(std::max(0.f,(648.f-h/scale)*.5f)) {}
    AeloCrafted::Point screen(float x,float y) const { return {(x-left)*scale,(y-top)*scale}; }
};
struct Fish { float x,y,radiusX,radiusY,direction; };
inline constexpr std::array<Fish,4> school{{
    {811,485,67,20,1}, {1057,449,60,24,-1}, {678,397,44,13,1}, {752,456,35,15,1}
}};

// The waterline and head stay nearly still while the tail sweeps out a fan.
// Each influence ends in clear water, before the bridge, rocks and lily pads.
inline AeloCrafted::Point samplePond(float x,float y,float t)
{
    for(std::size_t i=0;i<school.size();++i)
    {
        const auto& fish=school[i];
        const float u=(x-fish.x)*fish.direction/fish.radiusX,v=(y-fish.y)/fish.radiusY;
        if(std::abs(u)>=1.f||std::abs(v)>=1.f)continue;
        const float weight=std::min(1.f,(1.f-u*u)*1.7f)*std::min(1.f,(1.f-v*v)*1.5f);
        const float beat=t*(i%2?2.f:3.f)+float(i)*2.4f;
        const float tail=std::clamp(.14f-u,0.f,1.f);
        return {x-fish.direction*fish.radiusX*weight*.11f*std::sin(beat),
                y-fish.radiusY*weight*(.06f*std::cos(beat)+.37f*tail*std::sin(t*11.f+2.f*u+float(i)))};
    }
    return {x,y};
}

template<class Emit> void gardenLight(const Pond& view,double seconds,Emit emit)
{
    using namespace AeloCrafted;
    const float t=phase(seconds);
    const float glow=.24f+.11f*std::sin(5.f*t)+.06f*std::sin(13.f*t);
    halo(view.screen(188,315),view.scale*57.f,{1.f,.64f,.16f,glow},emit);
    halo(view.screen(128,183),view.scale*54.f,{1.f,.78f,.42f,.38f-glow*.6f},emit);
    if(waterRipples)for(std::size_t i=0;i<school.size();++i)
    {
        const auto& fish=school[i];
        const float p=std::fmod(4.f*t/tau+.27f*float(i),1.f);
        const float r=fish.radiusX*(.2f+.63f*p);
        const auto point=[&](float a) {
            return view.screen(fish.x+fish.direction*fish.radiusX*.42f+r*std::cos(a),
                               fish.y+.19f*r*std::sin(a));
        };
        for(int j=0;j<24;++j)
        {
            if(j%6==0)continue;
            const float a=(float(j)/24.f)*tau;
            line(point(a),point(a+tau/24.f),std::max(.75f,view.scale*.95f),
                 {.95f,.95f,.77f,.6f*std::sin(p*tau*.5f)},emit);
        }
    }
    if(!petalDrift)return;
    for(int i=0;i<9;++i)
    {
        const float p=std::fmod(2.f*t/tau+float(i)/9.f,1.f);
        const float a=p*tau+float(i)*1.8f;
        const auto center=view.screen(122.f+float(i)*48.f+70.f*p+35.f*std::sin(a),90.f+p*346.f);
        const float size=view.scale*(5.f+float(i%3));
        const float c=size*std::cos(2.f*a),s=size*std::sin(2.f*a);
        const float opacity=.88f*std::min({1.f,p*8.f,(1.f-p)*7.f});
        const auto vertex=[&](float u,float v,Tint color) {
            const float fold=.34f+.66f*std::abs(std::cos(3.f*a));
            return Colored{center.x+c*u-s*v*fold,center.y+s*u+c*v*fold,color};
        };
        const auto stem=vertex(-1,0,{.52f,.14f,.09f,opacity});
        const auto tip=vertex(1,0,{1.f,.76f,.34f,opacity});
        emit(stem,vertex(.1f,-.52f,{1.f,.41f,.14f,opacity}),tip);
        emit(stem,tip,vertex(-.18f,.58f,{.83f,.18f,.09f,opacity}));
    }
}
}
