/** Portable flycam numeric policy. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <cmath>
#include <string>
namespace AeloFlycamPolicy {
struct InputSources {bool keyboard,controller;};
inline InputSources inputSources(bool navigation,bool focused,const std::string& source){
 const bool accept=navigation&&focused;
 return {accept&&source!="controller",accept&&source=="controller"};
}
inline float step(float dt){return std::isfinite(dt)?std::fmax(0.f,std::fmin(dt,.1f)):0.f;}
inline float blend(float dt,float seconds){return seconds<=.001f?1.f:1.f-std::exp(-step(dt)/seconds);}
inline float axis(float value,float dead){
 if(!std::isfinite(value))return 0.f;
 dead=std::fmax(0.f,std::fmin(.8f,dead));
 const float v=std::fmax(-1.f,std::fmin(1.f,value));
 return std::fabs(v)<=dead?0.f:std::copysign((std::fabs(v)-dead)/(1.f-dead),v);
}
inline float angle(float from,float to,float t){return from+std::remainder(to-from,6.28318530718f)*t;}
inline float ease(float t){t=std::fmax(0.f,std::fmin(1.f,t));return t*t*(3.f-2.f*t);}
inline float pitch(float value){return std::fmax(-1.5f,std::fmin(value,1.5f));}
}
