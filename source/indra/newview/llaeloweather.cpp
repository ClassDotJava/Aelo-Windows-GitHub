// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloweather.h"
#include "llaelophotostudio.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexacomponents.h"
#include "llagent.h"
#include "llbutton.h"
#include "llcharacter.h"
#include "llenvironment.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llglslshader.h"
#include "lljoint.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llvoavatar.h"
#include "llvoavatarself.h"
#include "llwindow.h"
#include "pipeline.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <map>
#include <memory>
#include <glm/gtc/type_ptr.hpp>

namespace AeloWeather
{
namespace
{
namespace Draw = AurexaProfileDraw;
constexpr const char* keys[]={"AeloWeatherEnabled","AeloWeatherRain","AeloWeatherSnow","AeloWeatherFog","AeloWeatherWetness","AeloWeatherWind","AeloWeatherSpeed","AeloWeatherShelter"};
// Newer ones: a look saved before they existed still works.
constexpr const char* newer[]={"AeloWeatherWindStrength","AeloWeatherGusts"};
constexpr S32 maxSteps=16;
LLUUID account,session;F64 previous=0.,nextShelter=0.;F32 phase=0.f;bool sheltered=false;
// Ground state: how soaked it is, and how much snow lies on it.
F32 soak=0.f,cover=0.f;
Air breath;F32 gustClock=0.f,open=1.f;
// Footsteps of you and the avatars near you, newest last.
struct Step{LLVector3 at;F64 when;};
std::deque<Step> steps;
struct Walker{LLVector3 last;bool left=false;F64 seen=0.;};
std::map<LLUUID,Walker> walkers;

F64 secondsNow(){return F64(LLFrameTimer::getElapsedSeconds().value());}
F32 amount(const char* key,F32 high=1.f){const F32 value=gSavedSettings.getF32(key);return std::isfinite(value)?llclamp(value,0.f,high):0.f;}
bool on(){return gSavedSettings.getBOOL("AeloWeatherEnabled");}

struct Preset{const char* id;const char* name;const char* icon;F32 rain,snow,fog,wet,wind,gusts;};
constexpr std::array<Preset,9> presets{{
    {"clear","Clear","path:c12,12,4|12,2 12,4.5|12,19.5 12,22|2,12 4.5,12|19.5,12 22,12|4.9,4.9 6.6,6.6|17.4,17.4 19.1,19.1|4.9,19.1 6.6,17.4|17.4,6.6 19.1,4.9",0.f,0.f,0.f,0.f,.05f,.15f},
    {"breeze","Breeze","path:3,9 13,9 15.5,8 16,5.5 14,4 11.5,5|3,14 18,14 20.5,15 21,17.5 19,19.5 16.5,18.5|3,19 11,19",0.f,0.f,0.f,0.f,.28f,.45f},
    {"windy","Windy","path:3,7 14,7 16.5,6 17,3.5 15,2 12.5,3|6,11 21,11|3,15 17,15 20,16 20.5,19 18,21 15.5,20|8,19 12,19",0.f,0.f,0.f,0.f,.62f,.7f},
    {"rain","Rain","path:6,15 4,13 4,10 6.5,7.5 9.5,7.5 11,5 15,4.5 18,7 18.5,9.5 20.5,11 20.5,14 18.5,15 6,15|8,18 7,21|12,18 11,21|16,18 15,21",.65f,0.f,.2f,.65f,.42f,.4f},
    {"storm","Storm","path:6,14 4,12 4,9 6.5,6.5 9.5,6.5 11,4 15,3.5 18,6 18.5,8.5 20.5,10 20.5,13 18.5,14 6,14|13,14 10,18.5 13,18.5 11,22",1.f,0.f,.55f,1.f,.92f,.8f},
    {"snow","Snow","path:12,3 12,21|4.2,7.5 19.8,16.5|4.2,16.5 19.8,7.5|10,4.5 12,6.5 14,4.5|10,19.5 12,17.5 14,19.5",0.f,.75f,.35f,0.f,.28f,.35f},
    {"mist","Mist","path:3,8 21,8|5,12 19,12|3,16 21,16|7,20 17,20",0.f,0.f,.75f,.25f,.08f,.2f},
    {"drizzle","Drizzle","path:6,13 4,11 4,9 6.5,6.5 9.5,6.5 11,4.5 15,4 18,6.5 18.5,8.5 20.5,10 20.5,12 18.5,13 6,13|9,16.5 8.6,18|13,16.5 12.6,18|17,16.5 16.6,18",.3f,0.f,.3f,.4f,.22f,.3f},
    {"blizzard","Blizzard","path:3,6 13,6 15,5 15.5,3 13.5,2|3,10 19,10 21,11.5 20.5,14 18.5,14.5|8,13.5 8,21|4.8,15.4 11.2,19.1|4.8,19.1 11.2,15.4",0.f,1.f,.7f,0.f,.85f,.75f},
}};

void preset(const std::string& id)
{
    for(const auto& p:presets)
        if(id==p.id)
        {
            gSavedSettings.setF32("AeloWeatherRain",p.rain);gSavedSettings.setF32("AeloWeatherSnow",p.snow);
            gSavedSettings.setF32("AeloWeatherFog",p.fog);gSavedSettings.setF32("AeloWeatherWetness",p.wet);
            gSavedSettings.setF32("AeloWeatherWindStrength",p.wind);gSavedSettings.setF32("AeloWeatherGusts",p.gusts);
            gSavedSettings.setBOOL("AeloWeatherEnabled",id!="clear");
            return;
        }
    const auto saved=gSavedPerAccountSettings.getLLSD("AeloWeatherPresets");restore(saved[id]);
}

// The preset that matches the sliders now, if any.
std::string current()
{
    if(!on())return "clear";
    for(const auto& p:presets)
        // With nothing falling, how hard it blows tells them apart.
        if((p.rain+p.snow+p.fog>0.f||std::abs(amount("AeloWeatherWindStrength")-p.wind)<.06f)&&
           std::abs(amount("AeloWeatherRain")-p.rain)<.01f&&std::abs(amount("AeloWeatherSnow")-p.snow)<.01f&&
           std::abs(amount("AeloWeatherFog")-p.fog)<.01f&&std::abs(amount("AeloWeatherWetness")-p.wet)<.01f)return p.id;
    return {};
}

// A step is recorded each time an avatar on the ground covers a stride.
void trackSteps(F64 now)
{
    const bool wanted=on()&&gSavedSettings.getBOOL("AeloWeatherFootsteps")&&(soak>.05f||cover>.05f||amount("AeloWeatherRain")>0.f);
    while(!steps.empty()&&now-steps.front().when>(cover>.05f?150.:4.))steps.pop_front();
    if(!wanted){walkers.clear();return;}
    const LLVector3 camera=LLViewerCamera::instance().getOrigin();
    for(auto* character:LLCharacter::sInstances)
    {
        auto* avatar=dynamic_cast<LLVOAvatar*>(character);
        if(!avatar||avatar->isDead()||avatar->isSitting()||avatar->isUIAvatar())continue;
        if(avatar->isSelf()?gAgent.getFlying():std::abs(avatar->getVelocity().mV[VZ])>1.5f)continue;
        const LLVector3 body=avatar->getPositionAgent();
        if(dist_vec(body,camera)>32.f)continue;
        auto& walker=walkers[avatar->getID()];
        walker.seen=now;
        LLVector3 moved=body-walker.last;moved.mV[VZ]=0.f;
        if(walker.last.isExactlyZero()){walker.last=body;continue;}
        if(moved.magVec()<.62f)continue;
        walker.last=body;walker.left=!walker.left;
        LLJoint* foot=avatar->getJoint(walker.left?"mFootLeft":"mFootRight");
        LLVector3 at=foot?foot->getWorldPosition():body-LLVector3(0.f,0.f,1.f);
        at.mV[VZ]-=.06f;
        steps.push_back({at,now});
        while(steps.size()>48)steps.pop_front();
    }
    for(auto it=walkers.begin();it!=walkers.end();)
        if(now-it->second.seen>5.)it=walkers.erase(it);else ++it;
}
}

F32 groundWetness(){return soak;}
F32 snowCover(){return cover;}
const Air& air(){return breath;}
LLVector3 blowing(const AeloWind::Setting& wind)
{
    const auto gust=AeloWind::at(wind,gustClock);
    return LLVector3(gust.x,gust.y,0.f);
}
AeloWind::Setting wind()
{
    if(!gSavedSettings.getBOOL("AeloMotionWindFollow"))
        return {amount("AeloMotionWind",360.f),amount("AeloMotionWindStrength"),amount("AeloMotionWindGusts")};
    // No weather still has a breath of air.
    if(!on())return {amount("AeloWeatherWind",360.f),.05f,.15f};
    return {amount("AeloWeatherWind",360.f),amount("AeloWeatherWindStrength"),amount("AeloWeatherGusts")};
}
void choose(const std::string& id){preset(id);}
std::string chosen(){return current();}
std::vector<Look> looks()
{
    std::vector<Look> result;for(const auto& p:presets)result.push_back({p.id,p.name,p.icon});return result;
}

LLSD snapshot()
{
    LLSD result=LLSD::emptyMap();for(const auto* key:keys)result[key]=gSavedSettings.getControl(key)->getValue();
    for(const auto* key:newer)result[key]=gSavedSettings.getControl(key)->getValue();
    return result;
}
bool restore(const LLSD& value)
{
    if(!value.isMap())return false;
    for(const auto* key:keys)
    {
        const auto field=value[key];const bool flag=std::string(key)=="AeloWeatherEnabled"||std::string(key)=="AeloWeatherShelter";
        if(flag?!field.isBoolean():!field.isReal()||!std::isfinite(field.asReal())||field.asReal()<0.||field.asReal()>(std::string(key)=="AeloWeatherWind"?360.:std::string(key)=="AeloWeatherSpeed"?2.:1.))return false;
    }
    for(const auto* key:keys)gSavedSettings.getControl(key)->setValue(value[key]);
    for(const auto* key:newer)
    {
        const auto field=value[key];
        if(field.isReal()&&std::isfinite(field.asReal()))gSavedSettings.setF32(key,llclamp(F32(field.asReal()),0.f,1.f));
        else gSavedSettings.getControl(key)->resetToDefault(true);
    }
    return true;
}
void tick()
{
    const F64 now=secondsNow();
    if(account!=gAgent.getID()||session!=gAgent.getSessionID())
    {account=gAgent.getID();session=gAgent.getSessionID();gSavedSettings.setBOOL("AeloWeatherEnabled",false);phase=0.f;nextShelter=0.;soak=cover=0.f;steps.clear();walkers.clear();}
    const F32 dt=F32(llclamp(now-previous,0.,.25));
    if(on()&&gFocusMgr.getAppHasFocus()&&!gSavedSettings.getBOOL("AurexaReducedMotion"))
        phase+=dt*amount("AeloWeatherSpeed",2.f);
    previous=now;
    // The ground soaks while it rains and dries slowly afterwards; snow
    // settles while it snows and melts away more slowly still.
    const F32 rain=on()?amount("AeloWeatherRain"):0.f,snow=on()?amount("AeloWeatherSnow"):0.f,wet=on()?amount("AeloWeatherWetness"):0.f;
    if(rain>0.f)soak=llmin(1.f,soak+dt*(.012f+rain/35.f));
    else if(soak<wet)soak=llmin(wet,soak+dt*.4f);
    else soak=llmax(wet,soak-dt/(on()?240.f:20.f));
    if(snow>0.f)cover=llmin(1.f,cover+dt*snow/80.f);
    else cover=llmax(0.f,cover-dt/(on()?300.f:15.f));
    if(gAgent.getRegion())trackSteps(now);
    // The wind on you: gusts come and go, calmer under a roof. Rain soaks
    // hair in a little while and it dries slowly.
    const auto blow=wind();
    const bool own=!gSavedSettings.getBOOL("AeloMotionWindFollow"),covered=sheltered&&(on()||own);
    if(!gSavedSettings.getBOOL("AurexaReducedMotion"))gustClock=std::fmod(gustClock+dt,4096.f);
    open+=((covered?.12f:1.f)-open)*(1.f-std::exp(-dt*1.5f));
    const auto gust=AeloWind::at(blow,gustClock);
    breath.wind.set(gust.x*open,gust.y*open,0.f);
    breath.strength=gust.strength*open;breath.sheltered=covered;
    const F32 drench=rain>0.f&&!covered&&gSavedSettings.getBOOL("AeloMotionRainHeavy")?llmin(1.f,.45f+rain*.6f):0.f;
    breath.wet+=(drench-breath.wet)*(1.f-std::exp(-dt*(drench>breath.wet?.3f:.05f)));
    if(!(on()||own)||!gAgent.getRegion()||now<nextShelter)return;
    nextShelter=now+.5;sheltered=false;
    if(gSavedSettings.getBOOL("AeloWeatherShelter"))
    {
        const auto camera=LLViewerCamera::instance().getOrigin();LLVector4a start,end;
        start.set(camera.mV[0],camera.mV[1],camera.mV[2]+.3f,0.f);
        end.set(camera.mV[0],camera.mV[1],camera.mV[2]+48.f,0.f);
        auto* roof=gPipeline.lineSegmentIntersectInWorld(start,end,false,false,true,false,nullptr);
        sheltered=roof&&!roof->isAvatar()&&!roof->isAttachment();
    }
}
// Camera, sky tint, sun and floor height: shared by the weather and the
// realism effects (sun rays, atmosphere, light bounce, lens).
void bindSky(LLGLSLShader& shader,F32 settled)
{
    const auto& camera=LLViewerCamera::instance();
    const auto projection=glm::make_mat4((const F32*)camera.getProjection().mMatrix);
    const auto view=glm::make_mat4((const F32*)camera.getModelview().mMatrix);
    const auto inverseProjection=glm::inverse(projection),inverseView=glm::inverse(view);
    shader.uniformMatrix4fv(LLStaticHashedString("aeloWeatherInvProjection"),1,GL_FALSE,glm::value_ptr(inverseProjection));
    shader.uniformMatrix4fv(LLStaticHashedString("aeloWeatherInvView"),1,GL_FALSE,glm::value_ptr(inverseView));
    shader.uniformMatrix4fv(LLStaticHashedString("aeloWeatherProjection"),1,GL_FALSE,glm::value_ptr(projection));
    shader.uniformMatrix4fv(LLStaticHashedString("aeloWeatherView"),1,GL_FALSE,glm::value_ptr(view));
    // Ground height for the haze: the floor under you.
    F32 floor=camera.getOrigin().mV[VZ]-1.7f;
    if(isAgentAvatarValid())floor=gAgentAvatarp->getPositionAgent().mV[VZ]-1.f;
    shader.uniform4f(LLStaticHashedString("aeloWeatherState"),settled,F32(std::fmod(secondsNow(),600.)),floor,0.f);
    // Haze and atmosphere take their colour from the sky and glow toward the sun.
    LLColor3 tint(.32f,.37f,.44f);F32 sunGlow=0.f;LLVector3 light(0.f,0.f,1.f);
    if(auto sky=LLEnvironment::instance().getCurrentSky())
    {
        const LLColor4 ambient=sky->getTotalAmbient();const LLColor3 sun=sky->getSunlightColor();
        tint=LLColor3(ambient.mV[0],ambient.mV[1],ambient.mV[2])*.75f+sun*.18f;
        for(S32 i=0;i<3;++i)tint.mV[i]=llclamp(tint.mV[i],.04f,1.4f);
        light=LLEnvironment::instance().getLightDirection();light.normVec();
        sunGlow=llclamp(light.mV[VZ]*4.f+.2f,0.f,1.f)*llclamp((sun.mV[0]+sun.mV[1]+sun.mV[2])/3.f,0.f,1.5f);
    }
    if(on()&&amount("AeloWeatherSnow")>0.f)tint=tint*.7f+LLColor3(.62f,.66f,.72f)*.3f;
    const F32 fogTint[3]={tint.mV[0],tint.mV[1],tint.mV[2]};
    shader.uniform3fv(LLStaticHashedString("aeloWeatherFogTint"),1,fogTint);
    shader.uniform4f(LLStaticHashedString("aeloWeatherSun"),light.mV[0],light.mV[1],light.mV[2],sunGlow);
}

bool bind(LLGLSLShader& shader,bool permitted)
{
    const bool enabled=permitted&&gAgent.getRegion()&&!gDisconnected&&(on()||soak>.01f||cover>.01f);
    const F32 rain=enabled&&on()&&!sheltered?amount("AeloWeatherRain"):0.f,snow=enabled&&on()&&!sheltered?amount("AeloWeatherSnow"):0.f;
    const F32 fog=enabled&&on()?amount("AeloWeatherFog"):0.f;
    const F32 ground=enabled?soak:0.f,settled=enabled?cover:0.f;
    shader.uniform4f(LLStaticHashedString("aeloWeather"),rain,snow,fog,ground);
    if(rain+snow+fog+ground+settled<=0.f)return false;
    // Where the wind comes from, as the dial shows it. Gusts are left out: the
    // rain pattern is fixed to the world and would jump with them.
    const F32 heading=amount("AeloWeatherWind",360.f)*DEG_TO_RAD,tilt=.08f+amount("AeloWeatherWindStrength")*.96f;
    shader.uniform4f(LLStaticHashedString("aeloWeatherWind"),std::sin(heading)*tilt,std::cos(heading)*tilt,phase,
        gSavedSettings.getBOOL("AeloWeatherReflections")?1.f:0.f);
    bindSky(shader,settled);
    const auto& camera=LLViewerCamera::instance();
    // Footsteps: position and age, newest first; unused slots are far in the past.
    std::array<F32,maxSteps*4> packed;packed.fill(0.f);
    const F64 now=secondsNow();S32 n=0;
    for(auto it=steps.rbegin();it!=steps.rend()&&n<maxSteps;++it,++n)
    {
        packed[n*4]=it->at.mV[VX];packed[n*4+1]=it->at.mV[VY];packed[n*4+2]=it->at.mV[VZ];packed[n*4+3]=F32(now-it->when);
    }
    for(;n<maxSteps;++n)packed[n*4+3]=1.0e6f;
    shader.uniform4fv(LLStaticHashedString("aeloWeatherSteps"),maxSteps,packed.data());
    // Avatars near the camera: ground effects (puddle sheen, wet darkening,
    // settled snow) stay off them. xy centre, feet height, body height.
    {
        std::array<F32,maxSteps*4> bodies;bodies.fill(0.f);
        std::vector<std::pair<F32,LLVector4>> found;
        const LLVector3 eye=camera.getOrigin();
        for(auto* character:LLCharacter::sInstances)
        {
            auto* avatar=dynamic_cast<LLVOAvatar*>(character);
            if(!avatar||avatar->isDead()||avatar->isUIAvatar())continue;
            const LLVector3 centre=avatar->getPositionAgent();
            const F32 distance=dist_vec(centre,eye);
            if(distance>64.f)continue;
            const F32 height=llclamp(avatar->mBodySize.mV[VZ],.5f,4.f);
            found.emplace_back(distance,LLVector4(centre.mV[VX],centre.mV[VY],centre.mV[VZ]-height*.5f,height));
        }
        std::sort(found.begin(),found.end(),[](const auto& a,const auto& b){return a.first<b.first;});
        for(size_t i=0;i<found.size()&&i<size_t(maxSteps);++i)
            for(S32 k=0;k<4;++k)bodies[i*4+k]=found[i].second.mV[k];
        shader.uniform4fv(LLStaticHashedString("aeloWeatherBodies"),maxSteps,bodies.data());
    }
    return true;
}

// ---- The weather window ----------------------------------------------------

namespace
{
const LLFontGL* font(const char* size,bool bold)
{
    const LLFontGL* found=LLFontGL::getFont(LLFontDescriptor("SansSerif",size,bold?LLFontGL::BOLD:LLFontGL::NORMAL));
    if(!found)found=LLFontGL::getFont(LLFontDescriptor("SansSerif",size,LLFontGL::NORMAL));
    return found?found:LLFontGL::getFontSansSerif();
}
void write(const LLFontGL* f,const std::string& value,S32 x,S32 y,const LLColor4& color,LLFontGL::HAlign align=LLFontGL::LEFT,S32 maxWidth=S32_MAX)
{
    if(value.empty()||maxWidth<=0)return;
    f->renderUTF8(value,0,F32(x),F32(y),color,align,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,maxWidth,nullptr,true);
}
std::string percent(F32 value){return llformat("%d%%",S32(std::lround(value*100.f)));}
const char* compass(F32 degrees)
{
    static const char* names[]={"N","NE","E","SE","S","SW","W","NW"};
    return names[S32(std::fmod(degrees+22.5f+360.f,360.f)/45.f)%8];
}
}

bool Floater::postBuild()
{
    setBackgroundVisible(false);
    mName=getChild<LLLineEditor>("preset_name");
    mName->setCommitCallback([this](LLUICtrl*,const LLSD&)
    {
        auto name=mName->getText();LLStringUtil::trim(name);
        if(name.empty()||name.size()>48)return;
        for(const auto& p:presets)if(name==p.id)return;
        auto saved=gSavedPerAccountSettings.getLLSD("AeloWeatherPresets");if(!saved.isMap())saved=LLSD::emptyMap();
        if(saved.size()>=32&&!saved.has(name))return;
        saved[name]=AeloWeather::snapshot();gSavedPerAccountSettings.setLLSD("AeloWeatherPresets",saved);
        mName->clear();
    });
    return true;
}

void Floater::hit(const LLRect& box,std::function<void()> click){mHits.push_back({box,std::move(click),{}});}
void Floater::drag(const LLRect& box,std::function<void(S32,S32)> move){mHits.push_back({box,{},std::move(move)});}
bool Floater::over(const LLRect& box) const{return box.pointInRect(mMouseX,mMouseY);}

void Floater::slider(const std::string& label,const char* setting,F32 high,const std::string& value,S32 y,S32 left,S32 right)
{
    const auto c=AeloRPDraw::colors();
    const F32 t=amount(setting,high)/high;
    write(font("Large",true),label,left,y+12,c.text);
    write(font("Medium",true),value,right,y+12,c.muted,LLFontGL::RIGHT);
    const S32 ty=y-10;
    const LLRect track(left,ty+3,right,ty-3);
    Draw::rounded(track,3.f,c.text%.14f,c.text%.14f);
    const S32 x=left+S32(std::lround(t*(right-left)));
    if(x>left+1)Draw::rounded(LLRect(left,ty+3,x,ty-3),3.f,c.accent,c.accent);
    const LLRect knob(x-9,ty+9,x+9,ty-9);
    Draw::ellipse(LLRect(knob.mLeft-1,knob.mTop+1,knob.mRight+1,knob.mBottom-1),c.text%.18f);
    Draw::ellipse(knob,LLColor4::white);
    const std::string name=setting;
    drag(LLRect(left-10,ty+14,right+10,ty-14),[name,left,right,high](S32 mx,S32)
    {
        const F32 at=llclamp(F32(mx-left)/F32(llmax(1,right-left)),0.f,1.f);
        gSavedSettings.setF32(name,at*high);
        if(at>0.f&&name!="AeloWeatherSpeed")gSavedSettings.setBOOL("AeloWeatherEnabled",true);
    });
}

void Floater::toggle(const std::string& label,const std::string& detail,const char* setting,S32 y,S32 left,S32 right)
{
    const auto c=AeloRPDraw::colors();
    const bool value=gSavedSettings.getBOOL(setting);
    const LLRect row(left-8,y+22,right+8,y-22);
    if(over(row))Draw::rounded(row,12.f,c.text%.05f,c.text%.05f);
    write(font("Large",true),label,left,y+8,c.text,LLFontGL::LEFT,right-left-60);
    write(font("Medium",false),detail,left,y-10,c.muted,LLFontGL::LEFT,right-left-60);
    const LLRect track(right-42,y+12,right,y-12);
    const LLColor4 face=value?c.accent:c.text%.2f;
    Draw::rounded(track,12.f,face,face);
    const S32 knob=value?track.mRight-21:track.mLeft+3;
    Draw::ellipse(LLRect(knob,track.mTop-3,knob+18,track.mBottom+3),LLColor4::white);
    const std::string name=setting;
    hit(row,[name]{gSavedSettings.setBOOL(name,!gSavedSettings.getBOOL(name));});
}

void Floater::draw()
{
    clearScrollBars();
    mHits.clear();
    if(isMinimized()){LLAeloScrollFloater::draw();return;}
    const auto c=AeloRPDraw::colors();
    const S32 W=getRect().getWidth(),H=getRect().getHeight();
    AeloRPDraw::card(getLocalRect(),false,16.f);
    // The window's own close button is replaced by the drawn one below.
    if(auto* close=findChild<LLButton>("llfloater_close_btn"))close->setVisible(false);
    // Keep the full slider knob and its hit box clear of the scrollbar.
    const S32 left=20,right=W-28;
    {
        const LLRect exit(W-42,H-14,W-14,H-42);
        if(over(exit))Draw::ellipse(exit,c.text%.12f);
        AeloRPDraw::icon("path:7,7 17,17|17,7 7,17",LLRect(exit.mLeft+6,exit.mTop-6,exit.mRight-6,exit.mBottom+6),over(exit)?c.text:c.muted,2.f);
        hit(exit,[this]{closeFloater();});
    }
    // Header: title, a live summary and the master switch.
    write(font("Huge",true),"Weather",left,H-28,c.text);
    std::string summary;
    if(!on())summary="Weather off. Pick a look below.";
    else if(!LLPipeline::sRenderDeferred)summary="Needs the deferred renderer (turn on advanced lighting)";
    else if(AeloPhoto::isolatingSubjects())summary="Hidden while photo isolation is on";
    else if(sheltered&&gSavedSettings.getBOOL("AeloWeatherShelter"))summary="Roof above camera \xC2\xB7 rain and snow paused";
    else if(amount("AeloWeatherRain")+amount("AeloWeatherSnow")+amount("AeloWeatherFog")+soak+cover<=0.f)summary="On, with all effects at zero";
    else if(gSavedSettings.getBOOL("AurexaReducedMotion")||amount("AeloWeatherSpeed",2.f)==0.f)summary="Still: Reduce Motion or speed zero";
    else if(amount("AeloWeatherSnow")>0.f)summary="Snowing \xC2\xB7 "+percent(cover)+" settled";
    else if(amount("AeloWeatherRain")>0.f)summary="Raining \xC2\xB7 ground "+percent(soak)+" soaked";
    else if(amount("AeloWeatherFog")>0.f)summary="Hazy";
    else summary="On";
    write(font("Medium",false),summary,left+font("Huge",true)->getWidth("Weather")+12,H-29,c.muted,LLFontGL::LEFT,W-260);
    {
        const LLRect track(W-98,H-16,W-52,H-40);
        const LLColor4 face=on()?c.accent:c.text%.2f;
        Draw::rounded(track,12.f,face,face);
        const S32 knob=on()?track.mRight-21:track.mLeft+3;
        Draw::ellipse(LLRect(knob,track.mTop-3,knob+18,track.mBottom+3),LLColor4::white);
        hit(track,[]{gSavedSettings.setBOOL("AeloWeatherEnabled",!on());});
    }

    const size_t firstBodyHit=mHits.size();
    const LLRect body(0,H-56,W,0);
    // Clips the scrolling body only; ended before the window draws its own parts.
    auto clip=std::make_unique<LLLocalClipRect>(body);
    S32 y=H-62+mScroll;

    // Presets as cards, then your saved looks.
    {
        const std::string active=current();
        const S32 columns=3,gap=10,cw=(right-left-gap*(columns-1))/columns,ch=74;
        std::vector<std::pair<std::string,std::string>> cards;
        for(const auto& p:presets)cards.emplace_back(p.id,p.name);
        const auto saved=gSavedPerAccountSettings.getLLSD("AeloWeatherPresets");
        for(auto it=saved.beginMap();it!=saved.endMap();++it)cards.emplace_back(it->first,it->first);
        for(size_t i=0;i<cards.size();++i)
        {
            const S32 col=S32(i)%columns,row=S32(i)/columns;
            const LLRect box(left+col*(cw+gap),y-row*(ch+gap),left+col*(cw+gap)+cw,y-row*(ch+gap)-ch);
            const bool selected=cards[i].first==active;
            const LLColor4 face=selected?c.accent%.22f:c.text%(over(box)?.1f:.05f);
            Draw::rounded(box,14.f,face,face);
            const char* icon="path:4,6 20,6 20,18 4,18 4,6|4,10 20,10";
            for(const auto& p:presets)if(cards[i].first==p.id)icon=p.icon;
            AeloRPDraw::icon(icon,LLRect(box.getCenterX()-13,box.mTop-12,box.getCenterX()+13,box.mTop-38),selected?c.accent:c.text,1.6f);
            write(font("Medium",true),cards[i].second,box.getCenterX(),box.mBottom+16,selected?c.accent:c.text,LLFontGL::HCENTER,cw-12);
            const std::string id=cards[i].first;
            const bool custom=i>=presets.size();
            hit(box,[id]{preset(id);});
            if(custom&&over(box))
            {
                const bool asking=mPendingDelete==id;
                const LLRect x(box.mRight-26,box.mTop-6,box.mRight-6,box.mTop-26);
                Draw::ellipse(x,asking?c.bad:c.text%.18f);
                AeloRPDraw::icon("path:8,8 16,16|16,8 8,16",x,LLColor4::white,2.f);
                hit(x,[this,id,asking]
                {
                    if(!asking){mPendingDelete=id;return;}
                    auto all=gSavedPerAccountSettings.getLLSD("AeloWeatherPresets");all.erase(id);
                    gSavedPerAccountSettings.setLLSD("AeloWeatherPresets",all);mPendingDelete.clear();
                });
            }
        }
        y-=S32((cards.size()+columns-1)/columns)*(ch+gap)+14;
    }

    // Sky
    write(font("Medium",true),"SKY",left,y,c.muted);y-=34;
    slider("Rain","AeloWeatherRain",1.f,percent(amount("AeloWeatherRain")),y,left,right);y-=56;
    slider("Snow","AeloWeatherSnow",1.f,percent(amount("AeloWeatherSnow")),y,left,right);y-=56;
    slider("Haze","AeloWeatherFog",1.f,percent(amount("AeloWeatherFog")),y,left,right);y-=56;

    // Wind: a dial you drag, and how fast things move.
    {
        const F32 heading=amount("AeloWeatherWind",360.f);
        const S32 r=34,cx=left+r,cy=y-r+6;
        const LLRect dial(cx-r,cy+r,cx+r,cy-r);
        Draw::ellipse(dial,c.text%.07f);
        for(S32 i=0;i<4;++i)
        {
            const F32 a=F32(i)*F_PI_BY_TWO;
            write(font("Small",true),i==0?"N":i==1?"E":i==2?"S":"W",cx+S32(std::sin(a)*(r-9)),cy+S32(std::cos(a)*(r-9)),c.muted,LLFontGL::HCENTER);
        }
        const F32 a=heading*DEG_TO_RAD;
        const F32 dx=std::sin(a),dy=std::cos(a);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.color4fv(c.accent.mV);
        gGL.begin(LLRender::TRIANGLES);
        gGL.vertex2f(cx+dx*(r-16),cy+dy*(r-16));
        gGL.vertex2f(cx-dy*6.f,cy+dx*6.f);
        gGL.vertex2f(cx+dy*6.f,cy-dx*6.f);
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        drag(dial,[=](S32 mx,S32 my)
        {
            F32 deg=std::atan2(F32(mx-cx),F32(my-cy))*RAD_TO_DEG;
            if(deg<0.f)deg+=360.f;
            gSavedSettings.setF32("AeloWeatherWind",std::round(deg));
        });
        const S32 sx=dial.mRight+24;
        write(font("Large",true),"Wind",sx,cy+18,c.text);
        write(font("Medium",false),llformat("From the %s \xC2\xB7 %d\xC2\xB0",compass(heading),S32(heading)),sx,cy,c.muted,LLFontGL::LEFT,right-sx);
        slider("","AeloWeatherSpeed",2.f,llformat("%.1f\xC3\x97 speed",amount("AeloWeatherSpeed",2.f)),cy-18,sx,right);
        y-=2*r+42;
        slider("Strength","AeloWeatherWindStrength",1.f,llformat("%.0f mph",breath.wind.magVec()*2.237f),y,left,right);y-=56;
        slider("Gusts","AeloWeatherGusts",1.f,percent(amount("AeloWeatherGusts")),y,left,right);y-=56;
    }

    // Ground: what has built up, with quick ways to reset it.
    write(font("Medium",true),"GROUND",left,y,c.muted);y-=30;
    const auto meter=[&](const std::string& label,F32 value,const std::string& action,std::function<void()> click)
    {
        write(font("Large",true),label,left,y+8,c.text);
        const S32 bw=font("Medium",true)->getWidth(action)+28;
        const LLRect button(right-bw,y+15,right,y-15);
        Draw::rounded(button,15.f,c.text%(over(button)?.14f:.07f),c.text%(over(button)?.14f:.07f));
        write(font("Medium",true),action,button.getCenterX(),y,c.text,LLFontGL::HCENTER);
        hit(button,std::move(click));
        const S32 bar=button.mLeft-14;
        const LLRect track(left,y-11,bar,y-15);
        Draw::rounded(track,2.f,c.text%.12f,c.text%.12f);
        if(value>.001f)Draw::rounded(LLRect(left,y-11,left+S32((bar-left)*value),y-15),2.f,c.accent,c.accent);
        write(font("Medium",false),percent(value),bar,y+8,c.muted,LLFontGL::RIGHT);
        y-=48;
    };
    meter("Puddles",soak,soak>.02f?"Dry ground":"Soak now",[]{
        if(soak>.02f){soak=0.f;gSavedSettings.setF32("AeloWeatherWetness",0.f);}
        else{soak=1.f;gSavedSettings.setBOOL("AeloWeatherEnabled",true);}
    });
    meter("Snow on the ground",cover,cover>.02f?"Clear snow":"Settle now",[]{
        if(cover>.02f)cover=0.f;else{cover=1.f;gSavedSettings.setBOOL("AeloWeatherEnabled",true);}
    });
    slider("Wetness after rain","AeloWeatherWetness",1.f,percent(amount("AeloWeatherWetness")),y,left,right);y-=58;

    // Options
    write(font("Medium",true),"OPTIONS",left,y,c.muted);y-=34;
    toggle("Footstep splashes","Ripples in puddles and prints in snow","AeloWeatherFootsteps",y,left,right);y-=52;
    toggle("Reflections in puddles","Turn off for more speed","AeloWeatherReflections",y,left,right);y-=52;
    toggle("Pause under cover","Stops rain and snow when a roof is above you","AeloWeatherShelter",y,left,right);y-=48;

    // Save the current look.
    write(font("Medium",true),"SAVE THIS LOOK",left,y,c.muted);y-=30;
    {
        const LLRect field(left,y+18,right-96,y-18);
        if(mName->getRect()!=field)mName->setShape(field);
        mName->setVisible(field.mTop<=body.mTop&&field.mBottom>=body.mBottom);
        const LLRect save(right-86,y+18,right,y-18);
        Draw::rounded(save,18.f,over(save)?Draw::mix(c.accent,LLColor4::white,.12f):c.accent,over(save)?Draw::mix(c.accent,LLColor4::white,.12f):c.accent);
        write(font("Medium",true),"Save",save.getCenterX(),y,c.light?LLColor4::white:LLColor4(.06f,.07f,.12f,1.f),LLFontGL::HCENTER);
        hit(save,[this]{mName->onCommit();});
        y-=36;
    }
    write(font("Small",false),"Weather is drawn for your view only. Others keep their own sky.",left,y,c.muted,LLFontGL::LEFT,right-left);
    y-=20;
    // Measure the unscrolled content. Otherwise the range shrinks as we
    // scroll and the save controls at the bottom become unreachable.
    mMaxScroll=llmax(0,mScroll+body.mBottom+12-y);
    mScroll=llclamp(mScroll,0,mMaxScroll);
    for(size_t i=firstBodyHit;i<mHits.size();++i)mHits[i].rect.intersectWith(body);
    const LLRect track(body.mLeft,body.mTop-4,body.mRight,body.mBottom+18);
    scrollBar(track,W-10,mMaxScroll,mScroll,c.text);
    clip.reset();
    LLAeloScrollFloater::draw();
}

bool Floater::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(isMinimized())return LLAeloScrollFloater::handleMouseDown(x,y,mask);
    if(grabScrollBar(x,y))return true;
    for(auto it=mHits.rbegin();it!=mHits.rend();++it)
    {
        if(!it->rect.pointInRect(x,y))continue;
        bringToFront(x,y);
        if(it->drag){mDrag=it->drag;mDrag(x,y);gFocusMgr.setMouseCapture(this);return true;}
        if(it->click){const auto click=it->click;click();}
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x,y,mask);
}
bool Floater::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(isScrolling())return LLAeloScrollFloater::handleMouseUp(x,y,mask);
    if(hasMouseCapture()&&mDrag){gFocusMgr.setMouseCapture(nullptr);return true;}
    return LLAeloScrollFloater::handleMouseUp(x,y,mask);
}
void Floater::onMouseCaptureLost()
{
    mDrag={};
    LLAeloScrollFloater::onMouseCaptureLost();
}
bool Floater::handleHover(S32 x,S32 y,MASK mask)
{
    mMouseX=x;mMouseY=y;
    if(isScrolling())return LLAeloScrollFloater::handleHover(x,y,mask);
    if(hasMouseCapture()&&mDrag){mDrag(x,y);return true;}
    for(const auto& h:mHits)if(h.rect.pointInRect(x,y)){getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    return LLAeloScrollFloater::handleHover(x,y,mask);
}
bool Floater::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(isScrolling()||hasMouseCapture())return true;
    mScroll=llclamp(mScroll+clicks*40,0,mMaxScroll);
    return true;
}
}
