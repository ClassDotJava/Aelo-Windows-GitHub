/** Shared UI/world composition. No GL, widgets or viewer state. */
#pragma once
#include "llaelodecorationartdata.h"
#include <algorithm>
#include <array>
#include <cmath>
namespace AeloDecorationGeometry {
struct Rect {int left,top,right,bottom;int width()const{return right-left;}int height()const{return top-bottom;}};
// A portrait and its complete illustrated ring share one source transform.
// The clear opening, not the outside of the PNG, bounds the photograph.
inline Rect borderBounds(const AeloDecorationData::Entry& a,Rect outer){
 const Rect box{outer.left+6,outer.top-6,outer.right-6,outer.bottom+6};
 const float f=std::max(0.f,std::min(float(box.width())/a.width,float(box.height())/a.height));
 const int w=int(std::lround(a.width*f)),h=int(std::lround(a.height*f));
 const int x=(box.left+box.right-w)/2,y=(box.bottom+box.top-h)/2;
 return {x,y+h,x+w,y};
}
inline bool wide(const AeloDecorationData::Entry& a){return a.chat||std::string_view(a.kind)=="nametag";}
// Name tags show their whole artwork at one scale (about 66 px tall for 663 px
// art) with the name inside the artwork's own opening, as on the shop card.
// Only the thin connector strips stretch for a long name or extra lines.
inline constexpr float nameTagArtScale=.10f;
// The margins cover the biggest corner ornaments; along the middle of each
// edge the rim is thinner, so the name may use this share of them.
inline constexpr float nameTagRimShare=.85f;
// The tag's inside scene reaches this far under the rim, never past its outline.
inline constexpr float nameTagInteriorShare=.6f;
inline float nameTagFit(const AeloDecorationData::Entry& a,Rect box){
 return std::max(0.f,std::min({1.f,nameTagArtScale,float(std::max(1,box.height()-14))/float(a.height),
  float(std::max(1,box.width()-14))/float(a.width)}));
}
// Room (left, top, right, bottom) the name keeps from the ornaments, and the
// smallest plate (width, height) that shows the whole artwork.
inline std::array<int,4> nameTagPadding(const AeloDecorationData::Entry& a){
 const auto& m=a.margins;const float f=nameTagArtScale*nameTagRimShare;
 return {4+int(std::ceil(m[0]*f)),4+int(std::ceil(m[1]*f)),4+int(std::ceil(m[2]*f)),4+int(std::ceil(m[3]*f))};
}
inline std::array<int,2> nameTagPlate(const AeloDecorationData::Entry& a){
 return {14+int(std::ceil(a.width*nameTagArtScale)),14+int(std::ceil(a.height*nameTagArtScale))};
}
inline float scale(const AeloDecorationData::Entry& a,Rect box){
 const auto& m=a.margins;const bool tag=std::string_view(a.kind)=="nametag";
 if(tag)return nameTagFit(a,box);
 const int connectors=std::string_view(a.id).starts_with("white_leopard_")?192:2;
 const float mid=tag?float(std::max(1,a.width-m[0]-m[2]-connectors)):std::min(float(a.width-m[0]-m[2])*.5f,float(a.width)/3.f);
 const float cap=wide(a)?20.f:120.f;
 return std::max(0.f,std::min({1.f,cap/float(std::max(1,*std::max_element(m.begin(),m.end()))),
 float(std::max(1,box.width()-20))/(float(m[0]+m[2])+mid)}));
}
inline Rect reading(const AeloDecorationData::Entry& a,Rect box,bool top=true,bool bottom=true){
 const float f=scale(a,box)*(std::string_view(a.kind)=="nametag"?nameTagRimShare:1.f);const auto& m=a.margins;
 return {box.left+4+int(std::lround(m[0]*f)),top?box.top-4-int(std::lround(m[1]*f)):box.top,
 box.right-4-int(std::lround(m[2]*f)),bottom?box.bottom+4+int(std::lround(m[3]*f)):box.bottom};
}
// Where a name tag's inside scene is painted: inside the rim, so it never
// shows as a square panel past the artwork's own shape.
inline Rect nameTagInterior(const AeloDecorationData::Entry& a,Rect outer){
 const float f=scale(a,outer)*nameTagInteriorShare;const auto& m=a.margins;
 const Rect box{outer.left+6,outer.top-6,outer.right-6,outer.bottom+6};
 return {box.left+int(std::lround(m[0]*f)),box.top-int(std::lround(m[1]*f)),
         box.right-int(std::lround(m[2]*f)),box.bottom+int(std::lround(m[3]*f))};
}
template<class Emit>void compose(const AeloDecorationData::Entry& a,Rect outer,bool topCap,bool bottomCap,Emit emit){
 if(outer.width()<=0||outer.height()<=0)return;
 const std::string_view kind=a.kind;
 if(kind=="card"){
  // Overscan beneath the caller's clip so moving material cannot reveal a
  // one-pixel strip of the old profile surface at the viewport edge.
  Rect cover{outer.left-4,outer.top+4,outer.right+4,outer.bottom-4};
  const float src=float(a.width)/float(a.height),dst=float(cover.width())/float(cover.height());
  const float u=src>dst?(1.f-dst/src)*.5f:0.f,v=src<dst?(1.f-src/dst)*.5f:0.f;
  emit(cover,u,v,1.f-u,1.f-v);return;
 }
 Rect box{outer.left+6,outer.top-6,outer.right-6,outer.bottom+6};
 if(box.width()<4||box.height()<4)return;
 if(kind=="border"){
  emit(borderBounds(a,outer),0.f,0.f,1.f,1.f);return;
 }
 if(a.chat){if(!topCap)box.top=outer.top+2;if(!bottomCap)box.bottom=outer.bottom-2;}
 const auto& m=a.margins;
 // Nameplates keep complete corner/centre ornaments at one uniform scale.
 // Only one-pixel connector strips grow; crowns, roses and side crests never
 // become long narrow columns when the reading well changes height.
 const bool tag=kind=="nametag";
 const bool printed=std::string_view(a.id).starts_with("white_leopard_");
 const float mw=tag?float(std::max(1,a.width-m[0]-m[2]-(printed?192:2))):std::min(float(a.width-m[0]-m[2])*.5f,float(a.width)/3.f);
 const float mh=tag?float(std::max(1,a.height-m[1]-m[3]-(printed?48:2))):std::min(float(a.height-m[1]-m[3])*.5f,float(a.height)/3.f);
 float f=scale(a,outer);
 if(!wide(a))f=std::min(f,float(std::max(1,box.height()-8))/(float(m[1]+m[3])+mh));
 const float cx=float(m[0]+a.width-m[2])*.5f,cy=float(m[3]+a.height-m[1])*.5f;
 const float dx=float(box.left+box.right)*.5f,dy=float(box.bottom+box.top)*.5f;
 const auto round=[](float n){return int(std::lround(n));};
 const std::array<int,6>x{box.left,box.left+round(m[0]*f),round(dx-mw*f*.5f),round(dx+mw*f*.5f),box.right-round(m[2]*f),box.right};
 const int lo=a.chat&&!bottomCap?box.bottom:box.bottom+round(m[3]*f);
 const int hi=a.chat&&!topCap?box.top:box.top-round(m[1]*f);
 const int center=a.chat?lo+(hi-lo)/2:round(dy),half=std::min(round(mh*f*.5f),std::max(0,(hi-lo)/2));
 const std::array<int,6>y{box.bottom,lo,center-half,center+half,hi,box.top};
 const std::array<float,6>u{0.f,float(m[0])/a.width,(cx-mw*.5f)/a.width,(cx+mw*.5f)/a.width,1.f-float(m[2])/a.width,1.f};
 const std::array<float,6>v{0.f,float(m[3])/a.height,(cy-mh*.5f)/a.height,(cy+mh*.5f)/a.height,1.f-float(m[1])/a.height,1.f};
 for(int row=0;row<5;++row)for(int col=0;col<5;++col){
  if((row>0&&row<4&&col>0&&col<4)||(row==0&&!bottomCap)||(row==4&&!topCap))continue;
  const bool horizontal=col==1||col==3,vertical=row==1||row==3;
  const int length=horizontal?x[col+1]-x[col]:y[row+1]-y[row];
  const float natural=horizontal?(u[col+1]-u[col])*a.width*f:(v[row+1]-v[row])*a.height*f;
  int tiles=horizontal||vertical?std::clamp(round(float(length)/std::max(4.f,natural)),1,25):1;
  // A small nameplate needs a continuous bezel, not mirrored ornament chains.
  if(kind=="nametag"&&!printed)tiles=1;
  if(tiles%2==0)++tiles;
  for(int n=0;n<tiles;++n){
   const float p=float(n)/tiles,q=float(n+1)/tiles;const bool flip=n%2!=0;
   Rect r{horizontal?x[col]+round(p*length):x[col],vertical?y[row]+round(q*length):y[row+1],
          horizontal?x[col]+round(q*length):x[col+1],vertical?y[row]+round(p*length):y[row]};
   if(r.width()>0&&r.height()>0)emit(r,u[col+(horizontal&&flip?1:0)],v[row+(vertical&&flip?1:0)],u[col+(horizontal&&flip?0:1)],v[row+(vertical&&flip?0:1)]);
  }
 }
}
}
