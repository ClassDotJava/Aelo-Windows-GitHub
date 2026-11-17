/** Bounded local tools. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <cmath>
namespace AurexaToolsPolicy {
inline double snap(double value,double origin,double spacing){
 if(!std::isfinite(value)||!std::isfinite(origin)||!std::isfinite(spacing)||spacing<.01)return value;
 return origin+std::round((value-origin)/std::clamp(spacing,.01,10.))*std::clamp(spacing,.01,10.);
}
inline bool reminder(double now,double when,int minutes){return when>0.&&now>=when-std::clamp(minutes,0,10080)*60.&&now<when+600.;}
}
