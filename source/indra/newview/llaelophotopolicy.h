/** Photo composition and linear-light matte recovery. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cmath>
namespace AeloPhotoPolicy {
struct Frame {int left=0,bottom=0,width=0,height=0;};
inline Frame frame(int width,int height,double aspect) {
 if(width<=0||height<=0)return {};
 if(!std::isfinite(aspect)||aspect<=0)aspect=double(width)/height;
 int w=width,h=height;
 if(double(w)/h>aspect)w=std::max(1,int(h*aspect));else h=std::max(1,int(w/aspect));
 return {(width-w)/2,(height-h)/2,w,h};
}
// The same scene is rendered over linear black and white before grading.
// W - B is the transmitted background; recover straight RGB before filters.
inline float unmatte(const float* black,const float* white,float* rgb) {
 float transmitted=0;
 for(int c=0;c<3;++c){if(!std::isfinite(black[c])||!std::isfinite(white[c])){rgb[0]=rgb[1]=rgb[2]=0;return 0;}transmitted=std::max(transmitted,white[c]-black[c]);}
 const float alpha=1.f-std::clamp(transmitted,0.f,1.f);
 for(int c=0;c<3;++c)rgb[c]=alpha>1.f/1024.f?std::max(0.f,black[c]/alpha):0.f;
 return alpha>1.f/1024.f?alpha:0.f;
}
inline int pixels(int value){return std::clamp(value,256,4096)/4*4;}
struct Dimensions {int width,height;};
struct PreviewLayout {
 int width=0,height=0,texture_width=0,texture_height=0;
 double aspect=1.;
};
inline PreviewLayout previewLayout(int width,int height){
 PreviewLayout r;if(width<1||height<1||width>4096||height>4096)return r;
 r.aspect=double(width)/height;
 const double ratio=std::min(1.,2048./std::max(width,height));
 r.width=std::max(1,int(std::round(width*ratio)));r.height=std::max(1,int(std::round(height*ratio)));
 r.texture_width=r.texture_height=1;
 while(r.texture_width<r.width)r.texture_width*=2;
 while(r.texture_height<r.height)r.texture_height*=2;
 return r;
}
struct Workspace {
 Frame top,bottom,rail,dock,restore;
 bool compact=false,showRail=false,showDock=false;
};
inline Workspace workspace(int width,int height,bool dockOpen,bool clean){
 Workspace result;if(width<1||height<1)return result;
 const int margin=std::min(12,width/8);result.compact=width<640;
 const int top=std::min(result.compact?96:56,height/3);
 const int bottom=std::min(result.compact?112:72,height/3);
 const int available=std::max(0,height-top-bottom-2*margin);
 const int dockWidth=std::min(520,std::max(0,width-2*margin));
 result.top={0,height-top,width,top};result.bottom={0,0,width,bottom};
 result.rail={margin,bottom+margin,std::min(88,std::max(0,width-2*margin)),available};
 result.dock={width-margin-dockWidth,bottom+margin,dockWidth,available};
 const int restoreWidth=std::min(312,std::max(0,width-2*margin));
 result.restore={(width-restoreWidth)/2,margin,restoreWidth,std::min(44,std::max(0,height-2*margin))};
 result.showRail=!clean&&(!dockOpen||width>=760);result.showDock=!clean&&dockOpen;
 return result;
}
inline Dimensions dimensions(int width,int height,double aspect){
 if(!std::isfinite(aspect)||aspect<=0)return {pixels(width),pixels(height)};
 double w=pixels(width),h=w/aspect;
 if(h>4096.){h=4096.;w=h*aspect;}
 if(h<256.){h=256.;w=h*aspect;}
 return {pixels(int(std::round(w))),pixels(int(std::round(h)))};
}
}
