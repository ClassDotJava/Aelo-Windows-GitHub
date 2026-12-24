/** Portable flycam numeric policy. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <cmath>
#include <string>
namespace AeloFlycamPolicy {
struct InputSources {bool keyboard,controller;};
inline InputSources inputSources(bool navigation,bool focused,const std::string& source){
 // The keyboard and mouse always work. A controller joins in by itself unless it is turned off.
 const bool accept=navigation&&focused;
 return {accept,accept&&source!="keyboard"};
}
// A plugged-in game pad is used at once. Other joysticks rest wherever they like, so they wait to be chosen.
inline bool legacyJoystick(const std::string& source){return source=="controller";}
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
// ---- the fly cam you start with one key
constexpr float kSlowest=.1f,kFastest=30.f,kBoost=3.f;
// One click of the wheel is a fifth faster or slower. It lands on a number the bar can show,
// always moves by at least one such number, and never leaves what the camera can do.
inline float speedStep(float speed,int clicks){
 if(!std::isfinite(speed))speed=3.f;
 clicks=clicks<-12?-12:clicks>12?12:clicks;
 float next=std::fmax(kSlowest,std::fmin(kFastest,speed));
 for(int i=0;i<(clicks<0?-clicks:clicks);++i){
  const float grain=next<10.f?.1f:.5f;
  float to=std::round((clicks>0?next*1.2f:next/1.2f)/grain)*grain;
  if(clicks>0&&to<next+grain*.5f)to=next+grain;
  if(clicks<0&&to>next-grain*.5f)to=next-grain;
  next=std::fmax(kSlowest,std::fmin(kFastest,to));
 }
 return std::round(next*10.f)/10.f;
}
// The slider shows slow speeds as wide as fast ones.
inline float speedShare(float speed){return std::fmax(0.f,std::fmin(1.f,std::log(std::fmax(kSlowest,speed)/.5f)/std::log(kFastest/.5f)));}
inline float speedAt(float share){const float s=.5f*std::pow(kFastest/.5f,std::fmax(0.f,std::fmin(1.f,share)));return s<10.f?std::round(s*10.f)/10.f:std::round(s*2.f)/2.f;}
// Three ways the camera can feel, each one setting of gliding, turning and stopping.
struct Feel {const char* name;float glide,look,brake;};
constexpr Feel kFeels[3]={{"Smooth",.45f,.32f,.40f},{"Balanced",.18f,.15f,.12f},{"Snappy",.05f,.03f,.04f}};
inline int feelOf(float glide,float look,float brake){
 for(int i=0;i<3;++i)if(std::fabs(glide-kFeels[i].glide)<.011f&&std::fabs(look-kFeels[i].look)<.011f&&std::fabs(brake-kFeels[i].brake)<.011f)return i;
 return -1;
}
// The bar stays while you can click it. Once the mouse is looking around it slips away, so a recording stays clean.
inline float barShown(bool looking,double sinceTouched){return looking?1.f-ease(float((sinceTouched-2.5)/.6)):1.f;}
// The key guide greets you for a while; asked for by key, it stays until it is sent away.
inline float guideShown(bool asked,bool greeting,double sinceStart){return asked?1.f:greeting?1.f-ease(float((sinceStart-9.)/.8)):0.f;}
}
