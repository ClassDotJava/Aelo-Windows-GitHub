/** Moonveil: black graphite gradients, silver lunar trim and orbit docks. LGPL-2.1-only. */
#pragma once
#include "llui.h"
#include "lluiimage.h"
#include "llrender2dutils.h"
#include "llaurexamacos.h"
#include <cmath>
namespace AeloMoonveil {
inline LLColor4 ink(){return LLColor4(.94f,.94f,.94f,1.f);}
inline LLColor4 accent(){return LLColor4(.72f,.72f,.72f,1.f);}
inline LLColor4 surface(bool raised=false){return raised?LLColor4(.16f,.16f,.16f,1.f):LLColor4(.07f,.07f,.07f,1.f);}
inline bool gradient(const std::string& part,const LLRect& box,F32 alpha){
 auto image=LLUI::getUIImage("AurexaPremium_moonveil_"+part);
 if(!image)return false;image->draw(box,LLColor4::white%alpha);return true;
}
inline void roundBox(const LLRect& box,F32 radius,const LLColor4& color,bool fill=true){AurexaMacOS::rounded(box,llmin(radius,F32(llmin(box.getWidth(),box.getHeight()))*.5f),color,fill);}
inline void arc(S32 cx,S32 cy,F32 radius,F32 start,F32 end,const LLColor4& color){
 for(S32 i=0;i<24;++i){const F32 a=start+(end-start)*F32(i)/24.f,b=start+(end-start)*F32(i+1)/24.f;
  gl_line_2d(cx+ll_round(radius*std::cos(a)),cy+ll_round(radius*std::sin(a)),cx+ll_round(radius*std::cos(b)),cy+ll_round(radius*std::sin(b)),color);}
}
inline void bat(S32 x,S32 y,S32 size,F32 phase,const LLColor4& color){
 const S32 lift=ll_round(F32(size)*(.25f+.2f*std::sin(phase)));
 gl_triangle_2d(x,y,x-size,y+lift,x-size/2,y-2,color,true);
 gl_triangle_2d(x,y,x+size,y+lift,x+size/2,y-2,color,true);
 gl_triangle_2d(x-2,y+2,x+2,y+2,x,y-3,color,true);
}
inline void moon(S32 x,S32 y,S32 radius,F32 alpha){
 arc(x,y,F32(radius),.5f,5.8f,accent()%alpha);
 arc(x+3,y+1,F32(llmax(1,radius-3)),1.1f,5.2f,accent()%(alpha*.5f));
}
inline void edge(const LLRect& box,F32 time,bool motion,F32 alpha){
 if(box.getWidth()<160||box.getHeight()<72)return;
 const F32 t=motion?time:0.f;
 const S32 x=box.mLeft+10+ll_round(F32(box.getWidth()-24)*(.5f+.45f*std::sin(t*.5f)));
 bat(x,box.mBottom+5,4,t*2.4f,accent()%(alpha*.60f));
}
inline void controlMotion(const LLRect& box,F32 time,bool motion,F32 alpha){
 if(box.getWidth()<36||box.getHeight()<20||!motion)return;
 const S32 left=box.mLeft+12,right=box.mRight-12,span=llmax(1,right-left);
 const F32 wave=.5f+.5f*std::sin(time*1.25f);const S32 x=left+ll_round((span-6)*wave);
 gl_line_2d(x,box.mTop-4,llmin(right,x+6),box.mTop-4,ink()%(alpha*(.35f+.25f*wave)));
}
inline void illustratedFrame(const LLRect& box,F32 alpha){
 static LLUIImagePtr image=LLUI::getUIImage("AeloMoonveilFrame");if(!image)return;
 const auto content=image->getClipRegion();const F32 w=content.mRight-content.mLeft,h=content.mTop-content.mBottom;
 const S32 cap=llmin(18,llmin(box.getWidth(),box.getHeight())/3);
 const S32 x[]={box.mLeft,box.mLeft+cap,box.mRight-cap,box.mRight};
 const S32 y[]={box.mTop,box.mTop-cap,box.mBottom+cap,box.mBottom};
 const F32 u[]={0.f,.20f,.80f,1.f},v[]={1.f,.80f,.20f,0.f};
 for(S32 row=0;row<3;++row)for(S32 col=0;col<3;++col){
  if(row==1||col==1)continue; // Fixed corners only; never stretch artwork across text gutters.
  gl_draw_scaled_image(x[col],y[row+1],x[col+1]-x[col],y[row]-y[row+1],image->getImage(),LLColor4::white%alpha,
    LLRectf(content.mLeft+u[col]*w,content.mBottom+v[row]*h,content.mLeft+u[col+1]*w,content.mBottom+v[row+1]*h));
 }
}
inline void pane(const LLRect& box,F32 alpha,bool card=false){
 LLRect b=box;b.stretch(-2);if(!gradient(card?"Card":"Surface",b,alpha))roundBox(b,card?16.f:22.f,surface(card)%alpha);
 roundBox(b,card?16.f:22.f,LLColor4(.6f,.6f,.6f,.28f*alpha),false);
 if(!card&&b.getWidth()>160&&b.getHeight()>90){
  // Ornament is confined to the header gutter, outside the reading area.
  gl_line_2d(b.mLeft+20,b.mTop-8,b.mRight-54,b.mTop-8,LLColor4(1.f,1.f,1.f,.22f*alpha));
  moon(b.mRight-28,b.mTop-17,9,alpha*.8f);
 }
 // Profile artwork belongs to decorations; small native corners use clean geometry.
}
inline void button(const LLRect& box,F32 alpha,bool selected,bool pressed,F32 hover,bool dock=false){
 LLRect b=box;b.stretch(-2);
 LLColor4 color=selected?LLColor4(.30f,.30f,.30f,1.f):surface(true);
 const F32 shift=pressed?-.07f:hover*.035f;for(S32 i=0;i<3;++i)color.mV[i]+=shift;
 if(!gradient(selected||pressed?"Selected":hover>.1f?"Hover":"Control",b,alpha))roundBox(b,dock?18.f:14.f,color%alpha);
 roundBox(b,dock?18.f:14.f,accent()%(alpha*(selected?.8f:.25f)),false);
 if(dock){const S32 x=(b.mLeft+b.mRight)/2,y=(b.mTop+b.mBottom)/2;
  arc(x,y,F32(llmin(b.getWidth(),b.getHeight()))*.46f,.3f,2.7f,accent()%(alpha*.5f));
 }else if(selected)gl_line_2d(b.mLeft+12,b.mBottom+3,b.mRight-12,b.mBottom+3,ink()%(alpha*.8f));
}
inline void frame(const LLRect& box,F32 time,bool motion,F32 alpha){
 LLRect b=box;b.stretch(-2);roundBox(b,18.f,accent()%(alpha*.72f),false);
 // Broken lunar arcs replace the other premium themes' continuous heavy trim.
 if(b.getWidth()>280&&b.getHeight()>120)for(S32 x:{b.mLeft+12,b.mRight-12})moon(x,b.mTop-12,8,alpha);
 edge(b,time,motion,alpha);
}
inline void component(const std::string& part,const LLRect& box,F32 alpha){
 if(part=="Frame"){frame(box,0.f,false,alpha);return;}
 if(part=="Cradle"){
  LLRect b=box;b.stretch(-1);if(!gradient("Surface",b,alpha))roundBox(b,24.f,surface()%alpha);roundBox(b,24.f,accent()%(alpha*.45f),false);
  moon(b.mLeft+12,(b.mBottom+b.mTop)/2,7,alpha);moon(b.mRight-12,(b.mBottom+b.mTop)/2,7,alpha);return;
 }
 button(box,alpha,false,false,0.f,part=="Tile");
}
inline void banner(const LLRect& box,F32 alpha){
 static LLUIImagePtr image=LLUI::getUIImage("AeloMoonveilArt");
 if(image)image->draw(box,LLColor4::white%alpha);else pane(box,alpha,true);
}
}
