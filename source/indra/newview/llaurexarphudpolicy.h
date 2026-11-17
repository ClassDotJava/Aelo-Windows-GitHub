/** Geometry/animation policies independent of GL and the stat engine. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cmath>
namespace AurexaRPHUDPolicy {
inline double fraction(double value){return std::isfinite(value)?std::clamp(value/100.,0.,1.):0.;}
inline double tween(double shown,double target,double dt,bool reduced){if(reduced)return target;return shown+(target-shown)*(1.-std::exp(-std::clamp(dt,0.,.1)*8.));}
struct Size{int width,height;};
inline Size size(bool horizontal,bool compact,double scale,int columns=4,int count=4)
{
    scale=std::isfinite(scale)?std::clamp(scale,.1,2.):1.;
    columns=horizontal?std::clamp(columns,1,count):1;
    const int rows=(count+columns-1)/columns;
    const int width=horizontal?columns*166+28:304;
    const int height=92+rows*(compact?29:43);
    return {int(std::lround(width*scale)),int(std::lround(height*scale))};
}
inline double fit(double scale,int width,int height,Size logical){return std::min({scale,double(std::max(1,width-8))/std::max(1,logical.width),double(std::max(1,height-8))/std::max(1,logical.height)});}
inline int segments(double value,int count=12){return int(std::ceil(fraction(value)*count));}
inline double pulse(double value,double warning,double now,bool reduced){return !reduced&&value<=warning?.78+.22*std::pow(std::sin(now*3.),2):1.;}
}
