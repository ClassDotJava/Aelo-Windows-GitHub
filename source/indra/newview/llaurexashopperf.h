/** Decoration Shop scheduling and artwork budgets. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>
namespace AurexaShopPerf {
// The shop converts a content-addressed animation to sixteen 192x144 tiles.
// Only allow this precise route through the asynchronous HUD image loader.
constexpr int tileWidth=192,tileHeight=144;
struct SheetUV {float left,top,right,bottom;};
// Every Signature cover is a sheet of up to 8 x 8 poses, 256 x 128 each. The number
// of poses matches design/signature-thumbs-2026/sheets.py.
struct SignatureLoop {int poses=64;double seconds=5.28;};
constexpr SignatureLoop signatureLoop(std::string_view theme){
 if(theme=="isoline"||theme=="isoline_dark"||theme=="meridian")return {64,8.};
 if(theme=="sidekick")return {56,5.6};
 if(theme=="trace")return {40,4.};
 if(theme=="rift")return {50,4.};
 for(const std::string_view name:{"papercraft","ghostlight","typeset","drift","chroma","mono","frequency"})
  if(theme==name)return {50,5.};
 return {};
}
// The inset keeps adjacent poses out of the filter.
inline SheetUV signatureCell(double now,SignatureLoop loop={}){
 const int i=std::isfinite(now)&&now>0.?std::min(loop.poses-1,int(std::fmod(now,loop.seconds)*(loop.poses/loop.seconds))):0;
 const float x=float((i%8)*256),y=float((7-i/8)*128);
 return {(x+.5f)/2048.f,(y+127.5f)/1024.f,(x+255.5f)/2048.f,(y+.5f)/1024.f};
}
// LLImageRaw pads on the right and top. Keep bilinear taps inside the frame.
constexpr SheetUV sheetCell(int cell,int width,int height){
 const float x=float(cell%4*tileWidth),y=float((3-cell/4)*tileHeight);
 return {(x+.5f)/width,(y+tileHeight-.5f)/height,(x+tileWidth-.5f)/width,(y+.5f)/height};
}
constexpr bool themeSheet(std::string_view path){
 constexpr std::string_view prefix="/previews/decoration-art-v2/",suffix=".viewer.png";
 if(path.size()<prefix.size()+suffix.size()+18||path.substr(0,prefix.size())!=prefix||
    path.substr(path.size()-suffix.size())!=suffix)return false;
 path.remove_prefix(prefix.size());path.remove_suffix(suffix.size());
 if(path.size()<18||path.size()>113)return false;
 const auto dash=path.size()-17;
 return path[dash]=='-'&&path.substr(0,dash).find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")==std::string_view::npos&&
        path.substr(dash+1).find_first_not_of("0123456789abcdef")==std::string_view::npos;
}
constexpr unsigned previewLimit(bool sheet){return (sheet?2u:1u)*1024*1024;}
constexpr double searchDelay=.15,catalogLifetime=60.,stateInterval=.25;
inline bool fresh(double now,double stored,double lifetime=catalogLifetime){return std::isfinite(now)&&std::isfinite(stored)&&now>=stored&&now-stored<lifetime;}
inline int frame(double now,int frames,double fps,bool animate,bool reduced){
 if(!animate||reduced||!std::isfinite(now)||now<0||!std::isfinite(fps)||frames<1)return 0;
 frames=std::clamp(frames,1,16);fps=std::clamp(fps,1.,12.);
 return std::clamp(int(std::fmod(now,double(frames)/fps)*fps),0,frames-1);
}
inline double previewInterval(bool lowPower,bool reduced){return reduced?.5:lowPower?.125:1./12.;}
inline float atlasPixels(int width,int height){return float(std::clamp(double(std::max(1,width))*std::max(1,height)*16.,16384.,1048576.));}
}
