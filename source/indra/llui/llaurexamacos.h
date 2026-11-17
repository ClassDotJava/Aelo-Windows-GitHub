/** macOS-inspired glass controls. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llrender2dutils.h"
#include "llaeloappearance.h"
#include <cmath>
#include <string>
namespace AurexaMacOS {
// Geometry follows UI scale; no enlarged bitmap edges or continuous animation.
inline void rounded(const LLRect& b,F32 radius,const LLColor4& color,bool fill) {
 if(b.getWidth()<2 || b.getHeight()<2)return;
 radius=llmin(radius,F32(llmin(b.getWidth(),b.getHeight()))*.5f);
 F32 px[36],py[36];S32 n=0;
 for(S32 corner=0;corner<4;++corner){
  const F32 x=F32(corner<2?b.mRight:b.mLeft)+(corner<2?-radius:radius);
  const F32 y=F32(corner==0||corner==3?b.mTop:b.mBottom)+(corner==0||corner==3?-radius:radius);
  for(S32 j=0;j<=8;++j){const F32 a=(F32(corner)*90.f+F32(j)*11.25f)*.0174532925f;
   px[n]=x+radius*std::sin(a);py[n++]=y+radius*std::cos(a);}
 }
 const S32 cx=(b.mLeft+b.mRight)/2,cy=(b.mTop+b.mBottom)/2;
 for(S32 i=0;i<n;++i){const S32 k=(i+1)%n;
  if(fill)gl_triangle_2d(cx,cy,ll_round(px[i]),ll_round(py[i]),ll_round(px[k]),ll_round(py[k]),color,true);
  else gl_line_2d(ll_round(px[i]),ll_round(py[i]),ll_round(px[k]),ll_round(py[k]),color);
 }
}
inline void pane(const LLRect& box, F32 alpha, bool card = false, bool dock = false)
{
    using namespace AeloAppearance;
    if (box.getWidth() < 5 || box.getHeight() < 5) return;
    const F32 radius = dock ? 22.f : card ? 14.f : 18.f;
    const LLColor4 rim(.98f,.99f,1.f), shade(.62f,.71f,.83f);
    LLRect shadow(box);
    shadow.translate(0, -3);
    shape(shadow, radius, LLColor4(.05f,.09f,.18f,alpha * .20f));
    LLRect inner(box);
    inner.stretch(-1);
    shape(box, radius, rim % (.88f * alpha), shade % (.65f * alpha));
    const bool blur = !tokens.reduceTransparency && sampleScene &&
        sampleScene(inner, radius - 1.f, dock ? 25.f : 28.f, 1.18f, .004f, alpha);
    static LLUICachedControl<F32> opacitySetting("AurexaGlassOpacity", .86f);
    const F32 opacity = blur ? llclamp(F32(opacitySetting) - (dock ? .31f : .08f), .39f, .92f) : 1.f;
    shape(inner, radius - 1.f, LLColor4(.97f,.985f,1.f,alpha * opacity),
        LLColor4(dock ? .81f : .89f,dock ? .87f : .93f,.975f,alpha * opacity));
    if (box.getWidth() > 70 && box.getHeight() > 35)
        gl_rect_2d(box.mLeft + 18, box.mTop - 3, box.mRight - 18, box.mTop - 4, rim % (.78f * alpha));
}
inline void button(const LLRect& box, F32 alpha, bool selected, bool pressed, F32 hover, bool dock = false)
{
    using namespace AeloAppearance;
    const Shape style = tokens.shape == Shape::Theme ? Shape::Squircle : tokens.shape;
    const F32 radius = tokens.shape == Shape::Theme ? (dock ? 11.f : 8.f) : controlRadius(box);
    const F32 glow = llclamp(hover, 0.f, 1.f);
    LLRect inner(box);
    inner.stretch(-1);
    const auto accent = LLColor4(.22f,.49f,.88f);
    const auto fill = selected ? LLColor4(.73f,.85f,1.f) : LLColor4(.91f,.95f,.99f);
    const auto highlight = AurexaProfileDraw::mix(fill, LLColor4::white, .55f + .33f * glow);
    const auto edge = AurexaProfileDraw::mix(LLColor4(.69f,.77f,.87f), accent, selected || pressed ? .72f : .28f * glow);
    plate(box, radius, LLColor4::white % alpha, edge % alpha, style);
    plate(inner, radius - 1.f, (pressed ? fill : highlight) % alpha, fill % alpha, style);
}
inline void component(const std::string& part,const LLRect& box,F32 alpha) {
 if(part=="Frame") {LLRect b=box;b.stretch(-2);rounded(b,14.f,LLColor4(1.f,1.f,1.f,alpha*.65f),false);}
 else if(part=="Cradle")pane(box,alpha);
 else button(box,alpha,false,false,0.f,part=="Tile");
}
}
