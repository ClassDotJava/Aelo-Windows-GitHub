/** Aelo coastal conservatory and cloud atelier. LGPL-2.1-only. */
#pragma once
#include "llui.h"
#include "lluiimage.h"
#include "llaurexamacos.h"
namespace AeloCoastal {
inline bool supported(const std::string& s){return s=="cozy_breeze"||s=="dreem";}
inline LLColor4 accent(const std::string& s){return s=="dreem"?LLColor4(.55f,.28f,.46f,1.f):LLColor4(.16f,.36f,.32f,1.f);}
inline LLColor4 metal(const std::string& s){return s=="dreem"?LLColor4(.73f,.62f,.79f,1.f):LLColor4(.66f,.52f,.30f,1.f);}
inline LLColor4 surface(const std::string& s,bool raised=false){
 return s=="dreem"?(raised?LLColor4(1.f,.98f,.995f,1.f):LLColor4(.98f,.89f,.94f,1.f)):
 (raised?LLColor4(.88f,.94f,.87f,1.f):LLColor4(.98f,.96f,.89f,1.f));
}
// Deterministic geometry; every point stays within the unchanged hit rectangle.
inline void shape(const std::string& s,const LLRect& b,const LLColor4& c,bool fill,bool dock=false){
 if(b.getWidth()<3||b.getHeight()<3)return;
 S32 x[64],y[64],n=0;const S32 cx=(b.mLeft+b.mRight)/2,cy=(b.mTop+b.mBottom)/2;
 if(dock&&s=="dreem"){
  for(S32 i=0;i<64;++i){const F32 a=F32(i)*.0981747704f,co=std::cos(a),si=std::sin(a);
   const F32 scallop=.94f+.06f*std::cos(a*10.f);
   x[n]=cx+ll_round(F32(b.getWidth())*.5f*std::copysign(std::pow(std::abs(co),.58f),co)*scallop);
   y[n++]=cy+ll_round(F32(b.getHeight())*.5f*std::copysign(std::pow(std::abs(si),.58f),si)*scallop);
  }
 }else for(S32 corner=0;corner<4;++corner){
  const bool top=corner==0||corner==3;
  const F32 radius=llmin(F32(llmin(b.getWidth(),b.getHeight()))*.5f,
    s=="dreem"?18.f:(top?(dock?26.f:16.f):4.f));
  const F32 px=F32(corner<2?b.mRight:b.mLeft)+(corner<2?-radius:radius);
  const F32 py=F32(top?b.mTop:b.mBottom)+(top?-radius:radius);
  for(S32 j=0;j<=6;++j){const F32 a=(F32(corner)*90.f+F32(j)*15.f)*.0174532925f;
   x[n]=ll_round(px+radius*std::sin(a));y[n++]=ll_round(py+radius*std::cos(a));}
 }
 for(S32 i=0;i<n;++i){const S32 k=(i+1)%n;
  if(fill)gl_triangle_2d(cx,cy,x[i],y[i],x[k],y[k],c,true);
  else gl_line_2d(x[i],y[i],x[k],y[k],c);
 }
}
// Nine material patches respect padded-image UVs. Transparent frame centers are
// skipped, keeping artwork outside text and preventing stretched corner details.
inline void skin(const std::string& s,const std::string& part,const LLRect& b,F32 alpha){
 if(b.getWidth()<4||b.getHeight()<4)return;
 const S32 style=s=="dreem"?1:0;
 const S32 slot=part=="Frame"?0:part=="Cradle"?1:part=="Tile"?2:3;
 static LLUIImagePtr images[2][4];auto& image=images[style][slot];
 if(!image)image=LLUI::getUIImage("AeloCoastal_"+s+"_"+part);
 if(!image)return;
 const LLRectf content=image->getClipRegion();
 // Atlas bounds are top-left normalized source coordinates. Compose them with
 // the asynchronous image provider's content rectangle, never replace it.
 static const F32 bounds[2][4][4]={
  {{.022f,.024f,.510f,.526f},{.025f,.776f,.975f,.980f},{.560f,.037f,.963f,.460f},{.022f,.597f,.503f,.732f}},
  {{.025f,.034f,.493f,.507f},{.025f,.780f,.975f,.978f},{.506f,.055f,.984f,.474f},{.029f,.586f,.487f,.744f}}};
 const auto& patch=bounds[style][slot];
 const F32 cw=content.mRight-content.mLeft,ch=content.mTop-content.mBottom;
 const LLRectf uv(content.mLeft+patch[0]*cw,content.mBottom+(1.f-patch[1])*ch,
   content.mLeft+patch[2]*cw,content.mBottom+(1.f-patch[3])*ch);
 if(part=="Tile"){
  gl_draw_scaled_image(b.mLeft,b.mBottom,b.getWidth(),b.getHeight(),image->getImage(),LLColor4::white%alpha,uv);return;
 }
 const F32 w=uv.mRight-uv.mLeft,h=uv.mTop-uv.mBottom;
 const S32 frameCap=b.getHeight()<80?9:26;
 const S32 cap=llmin(part=="Frame"?frameCap:part=="Cradle"?30:14,llmin(b.getWidth(),b.getHeight())/3);
 if(part=="Frame"||part=="Cradle"){
  // Reserve a fixed center patch as well as corners: medallions and hanging
  // jewels must not stretch into long smears on wide windows or docks.
  const S32 cx=(b.mLeft+b.mRight)/2,cy=(b.mTop+b.mBottom)/2;
  const S32 mx=llmin(10,llmax(0,(b.getWidth()-2*cap)/4));
  const S32 my=llmin(10,llmax(0,(b.getHeight()-2*cap)/4));
  const S32 x[]={b.mLeft,b.mLeft+cap,cx-mx,cx+mx,b.mRight-cap,b.mRight};
  const S32 y[]={b.mTop,b.mTop-cap,cy+my,cy-my,b.mBottom+cap,b.mBottom};
  const F32 u[]={0.f,.25f,.46f,.54f,.75f,1.f},v[]={1.f,.75f,.54f,.46f,.25f,0.f};
  for(S32 row=0;row<5;++row)for(S32 col=0;col<5;++col){
   if(part=="Frame"&&row>0&&row<4&&col>0&&col<4)continue;
   if(x[col+1]<=x[col]||y[row]<=y[row+1])continue;
   gl_draw_scaled_image(x[col],y[row+1],x[col+1]-x[col],y[row]-y[row+1],image->getImage(),
     LLColor4::white%alpha,LLRectf(uv.mLeft+u[col]*w,uv.mBottom+v[row]*h,
       uv.mLeft+u[col+1]*w,uv.mBottom+v[row+1]*h));
  }
  return;
 }
 const S32 x[]={b.mLeft,b.mLeft+cap,b.mRight-cap,b.mRight};
 const S32 y[]={b.mTop,b.mTop-cap,b.mBottom+cap,b.mBottom};
 const F32 u[]={0.f,.25f,.75f,1.f},v[]={1.f,.75f,.25f,0.f};
 for(S32 row=0;row<3;++row)for(S32 col=0;col<3;++col){
  if(part=="Frame"&&row==1&&col==1)continue;
  gl_draw_scaled_image(x[col],y[row+1],x[col+1]-x[col],y[row]-y[row+1],image->getImage(),
    LLColor4::white%alpha,LLRectf(uv.mLeft+u[col]*w,uv.mBottom+v[row]*h,
      uv.mLeft+u[col+1]*w,uv.mBottom+v[row+1]*h));
 }
}
inline void star(S32 x,S32 y,S32 radius,const LLColor4& c){
 gl_triangle_2d(x-radius,y,x,y+2,x+radius,y,c,true);
 gl_triangle_2d(x-radius,y,x,y-2,x+radius,y,c,true);
 gl_triangle_2d(x,y-radius,x-2,y,x,y+radius,c,true);
 gl_triangle_2d(x,y-radius,x+2,y,x,y+radius,c,true);
}
inline void pane(const std::string& s,const LLRect& box,F32 alpha,bool raised=false){
 if(box.getWidth()<8||box.getHeight()<8)return;
 LLRect b=box;b.stretch(-2);LLRect shadow=b;shadow.mTop-=2;shadow.mBottom-=2;
 shape(s,shadow,metal(s)%(alpha*.16f),true);
 shape(s,b,surface(s,raised)%alpha,true);
 shape(s,b,metal(s)%(alpha*.45f),false);
 LLRect inner=b;inner.stretch(-2);shape(s,inner,LLColor4::white%(alpha*.8f),false);
 if(!raised&&b.getWidth()>=100&&b.getHeight()>=38)skin(s,"Frame",b,alpha);
}
inline void button(const std::string& s,const LLRect& box,F32 alpha,bool selected,bool pressed,F32 hover,bool dock){
 if(box.getWidth()<8||box.getHeight()<8)return;
 LLRect b=box;b.stretch(-2);LLRect shadow=b;shadow.mTop-=2;shadow.mBottom-=2;
 const F32 hot=llclamp(hover,0.f,1.f);
 if(!dock){shape(s,shadow,metal(s)%(alpha*.25f),true);shape(s,b,surface(s,true)%alpha,true);}
 skin(s,dock?"Tile":"Button",b,alpha*(pressed?.80f:selected?1.f:.92f+.08f*hot));
 if(!dock&&(hot>0.f||selected||pressed)){
  shape(s,b,accent(s)%(alpha*(selected||pressed?.85f:hot*.55f)),false,dock);
 }
 if(selected){const S32 x=(b.mLeft+b.mRight)/2;
  if(s=="dreem")star(x,b.mBottom+5,3,accent(s)%alpha);
  else {gl_line_2d(x-7,b.mBottom+4,x+7,b.mBottom+4,accent(s)%alpha);
   gl_line_2d(x-5,b.mBottom+6,x+5,b.mBottom+6,metal(s)%alpha);}
 }
}
// Slow ribbons and constellation glints stay in a reserved bottom gutter.
// Reduced motion fixes phase AND brightness; labels and hit targets never move.
inline void edge(const std::string& s,const LLRect& b,F32 seconds,bool motion,F32 alpha){
 if(b.getWidth()<32||b.getHeight()<16)return;
 const F32 t=motion?seconds*.32f:0.f;const S32 l=b.mLeft+8,r=b.mRight-8,y=b.mBottom+4;
 if(s=="dreem"){
  for(S32 i=0;i<3;++i){const S32 x=l+ll_round(F32(r-l)*(F32(i)+1.f)/4.f);
   const F32 glow=motion?.45f+.35f*std::sin(t+F32(i)*2.f):.6f;
   star(x,y+(i%2),i==1?3:2,metal(s)%(alpha*glow));}
 }else for(S32 j=0;j<2;++j)for(S32 i=0;i<18;++i){
  const F32 a=F32(i)/18.f,z=F32(i+1)/18.f;const F32 offset=F32(j)*1.7f;
  gl_line_2d(l+ll_round(F32(r-l)*a),y+j*2+ll_round(std::sin(a*6.2831853f+t+offset)),
    l+ll_round(F32(r-l)*z),y+j*2+ll_round(std::sin(z*6.2831853f+t+offset)),
    (j==0?accent(s):metal(s))%(alpha*.4f));
 }
}
inline void component(const std::string& s,const std::string& part,const LLRect& b,F32 alpha){
 if(part=="Frame")skin(s,"Frame",b,alpha);
 else if(part=="Cradle")skin(s,"Cradle",b,alpha);
 else button(s,b,alpha,false,false,0.f,part=="Tile");
}
inline void login(const std::string& s,const LLRect& b,F32 seconds,bool motion,F32 alpha){
 if(b.getWidth()<160||b.getHeight()<120)return;
 const F32 t=motion?seconds*.12f:0.f;
 if(s=="dreem"){
  const S32 w=llmin(240,b.getWidth()/5),h=w*2/3;
  for(S32 i=0;i<2;++i){
   const S32 x=b.mLeft+(i==0?b.getWidth()/16:b.getWidth()*4/5)+ll_round(6.f*std::sin(t+F32(i)*2.f));
   const S32 y=b.mBottom+b.getHeight()*(i==0?3:2)/4+ll_round(3.f*std::cos(t+F32(i)));
   skin(s,"Tile",LLRect(x,y+h,x+w,y),alpha*.70f);
  }
 }else edge(s,LLRect(b.mLeft+24,b.mBottom+32,b.mRight-24,b.mBottom+12),seconds,motion,alpha*.65f);
}
}
