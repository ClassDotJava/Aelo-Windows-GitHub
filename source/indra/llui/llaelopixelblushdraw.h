/** Native Pixel Blush adapter. LGPL-2.1-only. */
#pragma once
#include "llaelopixelblushart.h"
#include "llrender.h"
#include "llui.h"
#include "llframetimer.h"
#include "v4color.h"

namespace AeloPixelBlush
{
// Snap every edge in physical pixels, including fractional viewer UI scales.
template<class Paint> void native(const LLRect& bounds,float alpha,Paint paint)
{
    const auto dpi=LLUI::getScaleFactor();
    const float dx=std::max(.5f,dpi.mV[0]),dy=std::max(.5f,dpi.mV[1]);
    const auto sx=[&](float x){return std::round((float(bounds.mLeft)+x)*dx)/dx;};
    const auto sy=[&](float y){return std::round((float(bounds.mTop)-y)*dy)/dy;};
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    paint([&](Rect r){
        if(r.w<=0||r.h<=0)return;
        const float l=sx(float(r.x)),right=sx(float(r.x+r.w)),top=sy(float(r.y)),bottom=sy(float(r.y+r.h));
        gGL.color4f(float((r.color>>16)&255)/255.f,float((r.color>>8)&255)/255.f,float(r.color&255)/255.f,alpha);
        gGL.vertex2f(l,bottom);gGL.vertex2f(right,bottom);gGL.vertex2f(right,top);
        gGL.vertex2f(l,bottom);gGL.vertex2f(right,top);gGL.vertex2f(l,top);
    });
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void drawIcon(AeloIcons::Icon id,const LLRect& bounds,const LLColor4& color,bool contrast,bool allowBounce=true)
{
    const int side=std::min(bounds.getWidth(),bounds.getHeight());
    const int hop=contentHop(LLFrameTimer::getElapsedSeconds(),static_cast<std::uint32_t>(id),
        animateContent&&allowBounce&&hoppingIcon(id)&&side>=20);
    const int left=(bounds.getWidth()-side)/2,top=(bounds.getHeight()-side)/2-hop;
    const auto& art=tool(id);
    native(bounds,color.mV[3],[&](auto emit){sprite(art,0,0,1,[&](Rect r){
        const int x=int(std::lround(float(r.x*side)/20.f)),y=int(std::lround(float(r.y*side)/20.f));
        const int right=int(std::lround(float((r.x+r.w)*side)/20.f)),bottom=int(std::lround(float((r.y+r.h)*side)/20.f));
        if(contrast&&r.color!=cream&&r.color!=white)r.color=ink;
        emit(Rect{left+x,top+y,right-x,bottom-y,r.color});
    });});
}
inline bool draw(Surface role,const LLRect& bounds,float alpha,bool motion)
{
    native(bounds,alpha,[&](auto emit){surface(role,bounds.getWidth(),bounds.getHeight(),
        LLFrameTimer::getElapsedSeconds(),motion,emit);});return true;
}
}
