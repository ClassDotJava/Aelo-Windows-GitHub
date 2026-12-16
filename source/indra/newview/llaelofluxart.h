// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llaelologindraw.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace AeloFlux
{
using AeloLoginDraw::fade;
using AeloLoginDraw::smooth;
using Palette = std::array<LLColor4, 9>;
inline LLColor4 tint(U32 value)
{
    return LLColor4(F32(value >> 16 & 255)/255.f,F32(value >> 8 & 255)/255.f,F32(value & 255)/255.f,1.f);
}
inline const Palette& glass(S32 i)
{
    static const Palette colors[] = {
        {tint(0xf1f6ff),tint(0xb6cafa),tint(0x0a1646),tint(0x2634ba),tint(0x457bff),tint(0x74d9ff),tint(0xf8fcff),tint(0xa8a2ff),tint(0x3950d6)},
        {tint(0xfff4ed),tint(0xf9c3d7),tint(0x390f4b),tint(0x921984),tint(0xec537d),tint(0xffab71),tint(0xfff6de),tint(0xf3afff),tint(0xb33495)},
        {tint(0xeefbf9),tint(0xa3dedb),tint(0x062443),tint(0x006077),tint(0x08b49d),tint(0x97efd6),tint(0xf6ffdf),tint(0x80b2fc),tint(0x036e99)}};
    return colors[llclamp(i,0,2)];
}

struct Motion
{
    S32 scene = -1;
    Palette previous{}, colors{};
    F64 last = 0.;
    F32 time = 0.f, dx = 0.f, dy = 0.f, phase = 0.f, start = 0.f, change = 1.f, hover = 0.f;

    void tick(F64 now, S32 index, bool moving, F32 x, F32 y, bool over)
    {
        const F32 dt = last > 0. ? llclamp(F32(now-last),0.f,.067f) : 0.f;
        last = now;
        if(scene != index)
        {
            change = scene < 0 ? 1.f : 0.f;
            start = phase;
            previous = colors;
            scene = index;
        }
        change = moving ? llmin(1.f,change+dt/.78f) : 1.f;
        const F32 progress = smooth(change);
        phase = start + (1.9f*scene-start)*progress;
        for(S32 i=0;i<9;++i) colors[i] = lerp(previous[i],glass(scene)[i],progress);
        if(moving)
        {
            time = std::fmod(time+dt,100.f*F_TWO_PI);
            const F32 chase = 1.f-std::exp(-7.f*dt);
            dx += (x-dx)*chase;
            dy += (y-dy)*chase;
        }
        hover += ((over?1.f:0.f)-hover)*(moving?1.f-std::exp(-14.f*dt):1.f);
    }
};

struct Point { F32 x, y; };
struct Rib { Point centre, u, v; F32 depth, angle; };

// A continuous stack of elliptical glass slices. The two in-plane axes
// project into an ellipse. Rotate the basis in that plane to line up its
// spans with the moving reflection, without building a per-pixel texture.
inline void sculpture(S32 width, S32 height, const Motion& motion)
{
    const auto& p=motion.colors;
    const F32 w=F32(width),h=F32(height),cx=.5f*w,cy=.49f*h;
    const F32 scale=llmin(.248f*w,.214f*h),t=motion.time;
    if(scale<1.f)return;
    const auto vertex=[h](F32 x,F32 y,const LLColor4& color)
    {
        gGL.color4fv(color.mV);
        gGL.vertex2f(x,h-y);
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    vertex(0,0,p[0]);vertex(w,0,lerp(p[0],p[1],.17f));
    vertex(0,.71f*h,p[1]);vertex(w,.71f*h,p[1]);
    vertex(0,h,lerp(p[1],p[0],.48f));vertex(w,h,lerp(p[1],p[0],.48f));
    gGL.end();
    constexpr S32 sides=56, slices=152;
    static const auto circle=[] {
        std::array<Point,sides+1> unit{};
        for(S32 j=0;j<=sides;++j)
        {
            const F32 a=F_TWO_PI*F32(j)/sides;
            unit[j]={std::cos(a),std::sin(a)};
        }
        return unit;
    }();
    const auto glow=[&](F32 x,F32 y,F32 rx,F32 ry,const LLColor4& color,F32 alpha)
    {
        gGL.begin(LLRender::TRIANGLES);
        for(S32 j=0;j<sides;++j)
        {
            vertex(x,y,fade(color,alpha));
            for(auto k:{j,j+1})vertex(x+rx*circle[k].x,y+ry*circle[k].y,fade(color,0.f));
        }
        gGL.end();
    };
    glow(w*.76f,h*.38f,w*.68f,h*.57f,p[6],.93f);
    glow(cx,cy+1.28f*scale,1.36f*scale,.18f*scale,p[8],.28f);
    const F32 phase=motion.phase+.66f*std::sin(.53f*t)+.75f*motion.dx;
    const F32 tilt=-.55f+.16f*std::sin(.37f*t)+motion.dx*.47f, st=std::sin(tilt),ct=std::cos(tilt);
    const auto turn=[&](F32 x,F32 y)->Point {return {x*ct-y*st,y*ct+x*st};};
    std::array<Rib,slices> ribs;
    for(S32 i=0;i<slices;++i)
    {
        const F32 a=i*F_TWO_PI/slices,q=a*2.f+phase,c=std::cos(a),s=std::sin(a);
        const F32 r=1.f+.13f*std::cos(q+.7f),z=.54f*std::sin(q);
        const F32 b=.41f*std::sin(q-.9f)+.32f+motion.dy*.44f;
        const F32 rad=.54f+.1f*std::cos(q-.3f),rx=rad*std::cos(b),rz=rad*std::sin(b);
        ribs[i]={turn(c*r,.72f*s*r+.49f*z),turn(c*rx,.72f*s*rx+.68f*rz),
                 turn(-c*rz,-.72f*s*rz+.68f*rx),z-.76f*s,a};
    }
    std::sort(ribs.begin(),ribs.end(),[](const Rib& a,const Rib& b){return a.depth<b.depth;});

    // Join strips with degenerate triangles. Eight ribs per batch leave
    // plenty of space in LLRender's 4095-vertex immediate-mode buffer.
    for(S32 group=0;group<slices;group+=8)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        bool first=true;
        Point last{};
        const auto emit=[&](Point pos,const LLColor4& color,bool restart)
        {
            if(restart && !first){vertex(last.x,last.y,color);vertex(pos.x,pos.y,color);}
            vertex(pos.x,pos.y,color);
            last=pos;first=false;
        };
        for(S32 n=group;n<group+8;++n)
        {
            const auto& rib=ribs[n];
            const F32 a=rib.angle,phi=a+.32f*std::sin(t*.49f+a*2.f)+.32f;
            const F32 glint=.5f+.5f*std::cos(a*3.f-.58f*t);
            const auto& u=rib.u;const auto& v=rib.v;
            const F32 hx=std::cos(phi),hy=std::sin(phi);
            const F32 gu=u.x*hx+u.y*hy,gv=v.x*hx+v.y*hy;
            const F32 power=std::sqrt(gu*gu+gv*gv);
            const F32 co=power>.0001f?gu/power:1.f,si=power>.0001f?gv/power:0.f;
            const Point along{u.x*co+v.x*si,u.y*co+v.y*si};
            const Point across{v.x*co-u.x*si,v.y*co-u.y*si};
            const Palette spec{p[3],p[4],p[6],p[5],p[8],p[2],p[3],lerp(p[7],p[5],glint),p[6]};
            const auto reflection=[&](F32 pos)
            {
                const F32 k=llclamp(4.f+pos*power*(8.f/.88f),0.f,8.f);
                const S32 i=llmin(S32(k),7);
                return lerp(spec[i],spec[i+1],k-F32(i));
            };
            const auto project=[&](F32 x,F32 y)->Point
            {
                return {cx+scale*(rib.centre.x+x*along.x+y*across.x),cy+scale*(rib.centre.y+x*along.y+y*across.y)};
            };
            for(S32 j=0;j<=sides/2;++j)
            {
                const auto& q=circle[j];
                const auto color=fade(reflection(q.x),.23f+.11f*glint);
                emit(project(q.x,q.y),color,j==0);
                emit(project(q.x,-q.y),color,false);
            }
            const F32 bevel=llmax(.85f,scale*.004f);
            for(S32 band=0;band<2;++band)
                for(S32 j=0;j<=sides;++j)
                {
                    const auto& q=circle[j];
                    const auto point=project(q.x,q.y);
                    const F32 vx=across.x*q.x-along.x*q.y,vy=across.y*q.x-along.y*q.y;
                    const F32 k=(band==0?bevel*1.35f:bevel*.62f)/llmax(.001f,std::sqrt(vx*vx+vy*vy));
                    const LLColor4 color=band==0?fade(p[2],.48f):fade(reflection(q.x),.94f);
                    emit({point.x-vy*k,point.y+vx*k},color,j==0);
                    emit({point.x+vy*k,point.y-vx*k},color,false);
                }
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}
}
