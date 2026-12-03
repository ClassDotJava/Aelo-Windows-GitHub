/** Scene-local photographic activity. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace AeloBannerScenes
{
enum class Kind { Cloud, Cloth, Paper, Leaves, Petals, Rain, Steam, Mist, Moth, Fire, Neon, Water, Metal, Street };
inline constexpr float tau=6.283185307179586f;
struct Bounds { float left=0.f,top=0.f,right=0.f,bottom=0.f; };
struct Lamp { float x=0.f,y=0.f,rx=0.f,ry=0.f,amount=0.f,offset=0.f; };
struct Surface { Bounds bounds; float dx=0.f,dy=0.f; };
struct Activity {
    Bounds shadow; float shadowStrength=0.f; int shadowStyle=0;
    std::array<Lamp,3> lamps;
    std::array<Bounds,2> rain; int rainCount=0;
    std::array<float,3> steam{};
    Bounds mist; float mistStrength=0.f;
    Bounds water; float waterStrength=0.f;
    Bounds petals; int petalCount=0;
    std::array<float,8> display{}; int displayMode=0;
    std::array<Surface,2> surfaces{};
};
struct Particle { float x=0.f,y=0.f,radius=0.f,alpha=0.f,angle=0.f; };
inline float smooth(float a,float b,float value){const float p=std::clamp((value-a)/(b-a),0.f,1.f);return p*p*(3.f-2.f*p);}
inline float phase(double time,float period,bool motion){return motion&&std::isfinite(time)&&period>0.f?float(std::fmod(std::max(0.,time),double(period))/double(period))*tau:0.f;}
inline bool valid(Bounds b){return b.right>b.left&&b.bottom>b.top;}
inline float edge(Bounds b,float x,float y){
    if(!valid(b))return 0.f;
    const float u=(x-b.left)/(b.right-b.left),v=(y-b.top)/(b.bottom-b.top);
    return smooth(0.f,.10f,u)*(1.f-smooth(.90f,1.f,u))*smooth(0.f,.12f,v)*(1.f-smooth(.88f,1.f,v));
}
inline float lampPulse(float p,float offset){
    const float t=p+offset*tau;
    // Independent practical-light changes; all frequencies meet at the loop.
    return .56f*std::sin(t)+.25f*std::sin(3.f*t+.7f)+.19f*std::sin(7.f*t+1.4f);
}
inline float shade(const Activity& a,double time,float period,float x,float y,bool motion){
    if(!motion)return 1.f;
    const float p=phase(time,period,true);float light=1.f;
    if(a.shadowStrength>0.f&&valid(a.shadow)){
        const float u=(x-a.shadow.left)/(a.shadow.right-a.shadow.left),v=(y-a.shadow.top)/(a.shadow.bottom-a.shadow.top);
        float mask=0.f;
        if(a.shadowStyle==1){
            // Only the projected shadow moves. The photographed surface stays fixed.
            for(int i=0;i<7;++i){
                const float n=float(i),cx=.12f+std::fmod(n*.273f,.83f)+.065f*std::sin(p+n*.7f);
                const float cy=.12f+std::fmod(n*.193f,.77f)+.055f*std::sin(p+n*.5f);
                const float dx=u-cx,dy=v-cy,along=dx*.80f+dy*.60f,across=dy*.80f-dx*.60f;
                mask+=std::exp(-(along*along*28.f+across*across*150.f));
            }
            mask=std::min(1.f,mask);
        }else{
            const float cx=.50f+.31f*std::sin(p),cy=.48f+.13f*std::sin(p+.8f);
            mask=std::exp(-((u-cx)*(u-cx)*5.f+(v-cy)*(v-cy)*1.8f));
        }
        light-=a.shadowStrength*mask*edge(a.shadow,x,y);
    }
    for(const auto& lamp:a.lamps)if(lamp.amount>0.f&&lamp.rx>0.f&&lamp.ry>0.f){
        const float dx=(x-lamp.x)/lamp.rx,dy=(y-lamp.y)/lamp.ry;
        light+=lamp.amount*std::exp(-2.f*(dx*dx+dy*dy))*lampPulse(p,lamp.offset);
    }
    if(a.waterStrength>0.f){
        const float reflection=.62f*std::sin(2.f*p+x*32.f+y*11.f)+.38f*std::sin(3.f*p-x*19.f+y*27.f);
        light+=a.waterStrength*reflection*edge(a.water,x,y);
    }
    return std::clamp(light,.55f,1.55f);
}
inline float displayWake(double time,float period,bool motion){
    if(!motion)return 0.f;
    const float p=phase(time,period,true)/tau;
    return smooth(.10f,.17f,p)*(1.f-smooth(.65f,.73f,p));
}
inline float fract(float x){return x-std::floor(x);}
inline std::array<float,2> surfaceUV(const Activity& a,float u,float v,double time,float period,bool motion){
    if(!motion)return {u,v};
    const float p=phase(time,period,true);float x=u,y=v;
    // Only authored cloth, foliage or water regions move. Fixed edges and
    // feathered masks keep furniture, walls and the camera completely steady.
    for(const auto& surface:a.surfaces){
        const float mask=edge(surface.bounds,u,v);
        x+=surface.dx*mask*std::sin(p+v*5.f);
        y+=surface.dy*mask*std::sin(p+u*6.f);
    }
    return {std::clamp(x,0.f,1.f),std::clamp(y,0.f,1.f)};
}
// The extracted moth folds its wings around the photographed body's axis.
// Coordinates use the 4:1 source's physical aspect; the camera never moves.
inline std::array<float,2> mothPoint(float u,float v,double time,float period,bool motion){
    if(!motion)return {u,v};
    constexpr float cx=.654f,cy=.42f,ax=.431f,ay=-.902f;
    const float x=(u-cx)*4.f,y=v-cy,along=x*ax+y*ay,across=-x*ay+y*ax;
    const float p=phase(time,period,true);
    const float fold=.38f*(.5f-.5f*std::cos(2.f*p));
    const float weight=smooth(.018f,.075f,std::abs(across));
    const float wing=across*(1.f-fold*weight);
    return {cx+(along*ax-wing*ay)/4.f,cy+along*ay+wing*ax};
}
inline Particle rainDrop(const Activity& a,double time,float period,int index,bool motion){
    if(!motion||index<0||index>=a.rainCount)return {};
    const Bounds b=valid(a.rain[1])?a.rain[std::size_t(index%2)]:a.rain[0];if(!valid(b))return {};
    const float p=phase(time,period,true)/tau,n=float(index),travel=fract(p*(3.f+float(index%2))+n*.61803399f);
    const float u=fract(n*.173f+.19f)-travel*.035f,v=travel;
    const float x=b.left+u*(b.right-b.left),y=b.top+v*(b.bottom-b.top),fade=std::sin(travel*tau*.5f);
    return {x,y,.0015f+.001f*fract(n*.37f),(.34f+.22f*fract(n*.23f))*fade*fade*edge(b,x,y),-.10f};
}
inline Particle petal(const Activity& a,double time,float period,int index,bool motion){
    if(!motion||index<0||index>=a.petalCount||!valid(a.petals))return {};
    const float p=phase(time,period,true)/tau,n=float(index),travel=fract(p+n*.61803399f);
    const float u=fract(n*.173f+.11f)+.06f*std::sin(tau*p+n),fade=std::sin(travel*tau*.5f);
    const float x=a.petals.left+u*(a.petals.right-a.petals.left),y=a.petals.top+travel*(a.petals.bottom-a.petals.top);
    return {x,y,.008f,.65f*fade*fade*edge(a.petals,x,y),std::sin(tau*p+n)};
}
inline std::array<float,2> displayPoint(const Activity& a,float u,float v){
    const float tx=a.display[0]+u*(a.display[2]-a.display[0]),ty=a.display[1]+u*(a.display[3]-a.display[1]);
    const float bx=a.display[6]+u*(a.display[4]-a.display[6]),by=a.display[7]+u*(a.display[5]-a.display[7]);
    return {tx+v*(bx-tx),ty+v*(by-ty)};
}
inline std::array<float,4> cover(float width,float height,float focusX,float focusY){
    if(width<=0.f||height<=0.f)return {0.f,0.f,1.f,1.f};
    const float ratio=width/height/4.f,w=std::min(1.f,ratio),h=std::min(1.f,1.f/ratio);
    const float x=std::clamp(focusX-w*.5f,0.f,1.f-w),y=std::clamp(focusY-h*.5f,0.f,1.f-h);
    return {x,y,x+w,y+h};
}
}
