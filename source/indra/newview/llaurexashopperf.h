/** Decoration Shop scheduling and artwork budgets. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cmath>
namespace AurexaShopPerf {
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
