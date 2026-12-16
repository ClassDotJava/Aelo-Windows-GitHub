/** Aelo local login wallpaper policy. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <cmath>
namespace AurexaLoginBackground {
bool draw(int width, int height, bool home);
enum class Artwork { Loading, Unavailable, Photo, Animated };
Artwork drawFlux(int width, int height, bool moving);
inline bool acceptable(long long bytes,int width,int height) {
 return bytes>0 && bytes<=32LL*1024*1024 && width>0 && height>0 && width<=8192 && height<=8192 && static_cast<long long>(width)*height<=16777216LL;
}
struct Frame {int x=0,y=0,width=0,height=0;};
inline Frame frame(float width,float height,float aspect,bool fit) {
 if(width<=0 || height<=0 || aspect<=0 || !std::isfinite(aspect))return {};
 const float scale=fit?std::min(width/aspect,height):std::max(width/aspect,height);
 const int w=static_cast<int>(std::lround(aspect*scale)),h=static_cast<int>(std::lround(scale));
 return {static_cast<int>(std::lround((width-static_cast<float>(w))*.5f)),static_cast<int>(std::lround((height-static_cast<float>(h))*.5f)),w,h};
}
// Logical pixels; narrow windows scroll the complete form and its utilities.
struct Layout { int canvasWidth, canvasHeight, cardHeight, left, bottom; };
inline Layout layout(int width,int height,bool expanded,bool grid) {
 const int card=(expanded?(grid?762:686):580)+112;
 const int cw=std::max(592,width-16),ch=std::max(card+32,height);
 return {cw,ch,card,cw>1100?cw-560-std::max(40,cw/16):(cw-560)/2,(ch-card)/2};
}

}
