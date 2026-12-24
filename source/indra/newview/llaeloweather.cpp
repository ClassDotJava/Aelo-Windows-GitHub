// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloweather.h"
#include "llaelomurmurview.h"
#include "llaeloclosekey.h"
#include "llaeloclouds.h"
#include "llaelophotostudio.h"
#include "llaelorealweather.h"
#include "llaeloskyplan.h"
#include "llaeloworldline.h"
#include "llfloateraelorenderpreview.h" // AeloRenderer::MainView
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
#include "llimagegl.h"
#include "llshadermgr.h"
#include "llviewertexture.h"
#include "llviewerobject.h"
#include "llrand.h"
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
constexpr const char* newer[]={"AeloWeatherWindStrength","AeloWeatherGusts","AeloWeatherClouds","AeloWeatherStorm"};
constexpr S32 maxSteps=16;
LLUUID account,session;F64 previous=0.,nextShelter=0.;bool sheltered=false;
// Accumulate travel once per frame. A gust or a change on the compass
// should bend the path ahead without moving all the drops already in view.
struct Precipitation
{
    F64 seconds=0.,east=0.,north=0.;
    F32 vx=0.f,vy=0.f;

    void advance(F32 dt,const AeloWind::Setting& weather)
    {
        if(dt<=0.f)return;
        const auto gust=AeloWind::at(weather,F32(seconds));
        const F32 response=.42f/(1.f+.06f*gust.speed());
        const F32 blend=1.f-std::exp(-dt*4.f);
        vx+=(gust.x*response-vx)*blend;
        vy+=(gust.y*response-vy)*blend;
        east+=vx*dt;
        north+=vy*dt;
        seconds+=dt;
    }
};
Precipitation precipitation;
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

constexpr const auto& presets=AeloSky::looks;

// Who decides: you, the weather itself, or the sky outside.
enum Mode:S32{Mine,Living,Real};
Mode mode(){return Mode(llclamp(gSavedSettings.getS32("AeloWeatherMode"),0,2));}
// What is drawn now, always on its way to what was asked for.
AeloSky::Look live;
F32 heading=25.f,indoors=0.f;
F64 hurry=0.; // until then changes come quicker
struct Changing{std::string now,then;F64 until=0.;F32 from=25.f;};
Changing changing;
struct Lightning{F64 at=-100.,next=0.;LLVector2 way;F32 shape=0.f;};
Lightning lightning;
Overhead above;

AeloSky::Look asked()
{
    return {amount("AeloWeatherRain"),amount("AeloWeatherSnow"),amount("AeloWeatherFog"),amount("AeloWeatherWetness"),
        amount("AeloWeatherWindStrength"),amount("AeloWeatherGusts"),amount("AeloWeatherClouds"),amount("AeloWeatherStorm")};
}
void ask(const AeloSky::Look& look)
{
    gSavedSettings.setF32("AeloWeatherRain",look.rain);gSavedSettings.setF32("AeloWeatherSnow",look.snow);
    gSavedSettings.setF32("AeloWeatherFog",look.fog);gSavedSettings.setF32("AeloWeatherWetness",look.wet);
    gSavedSettings.setF32("AeloWeatherWindStrength",look.wind);gSavedSettings.setF32("AeloWeatherGusts",look.gusts);
    gSavedSettings.setF32("AeloWeatherClouds",look.clouds);gSavedSettings.setF32("AeloWeatherStorm",look.storm);
}
// Touching a control takes over from where the weather is.
void takeOver()
{
    if(mode()==Mine)return;
    ask(live);gSavedSettings.setF32("AeloWeatherWind",std::round(heading));
    gSavedSettings.setS32("AeloWeatherMode",Mine);
}
// The value a control shows.
F32 showing(const std::string& key,F32 high)
{
    if(mode()==Mine)return amount(key.c_str(),high);
    if(key=="AeloWeatherRain")return live.rain;
    if(key=="AeloWeatherSnow")return live.snow;
    if(key=="AeloWeatherFog")return live.fog;
    if(key=="AeloWeatherWetness")return live.wet;
    if(key=="AeloWeatherWindStrength")return live.wind;
    if(key=="AeloWeatherGusts")return live.gusts;
    if(key=="AeloWeatherClouds")return live.clouds;
    if(key=="AeloWeatherStorm")return live.storm;
    if(key=="AeloWeatherWind")return heading;
    return amount(key.c_str(),high);
}
AeloSky::Season season(){return AeloSky::Season(llclamp(gSavedSettings.getS32("AeloWeatherSeason"),0,3));}
void changeNow(F64 now)
{
    changing.now=changing.then.empty()?AeloSky::next(changing.now,season(),ll_frand()):changing.then;
    changing.then=AeloSky::next(changing.now,season(),ll_frand());
    changing.until=now+AeloSky::stays(changing.now,amount("AeloWeatherPace",120.f),ll_frand());
    changing.from=std::fmod(heading+(ll_frand()-.5f)*110.f+360.f,360.f);
}
// Overcast takes the sun away a little before the sky has quite closed.
F32 overcast(){return AeloSky::smooth(.35f,1.f,live.clouds);}

void preset(const std::string& id)
{
    for(const auto& p:presets)
        if(id==p.id)
        {
            gSavedSettings.setS32("AeloWeatherMode",Mine);ask(p.look);
            gSavedSettings.setBOOL("AeloWeatherEnabled",id!="clear");
            return;
        }
    const auto saved=gSavedPerAccountSettings.getLLSD("AeloWeatherPresets");restore(saved[id]);
}

// The preset that matches the sliders now, if any.
std::string current()
{
    if(!on())return "clear";
    if(mode()==Living)return changing.now;
    if(mode()==Real)return {};
    const auto now=asked();
    const auto same=[](F32 a,F32 b){return std::abs(a-b)<.01f;};
    for(const auto& p:presets)
        // With nothing falling, how hard it blows tells them apart.
        if((p.look.rain+p.look.snow+p.look.fog>0.f||std::abs(now.wind-p.look.wind)<.06f)&&
           same(now.rain,p.look.rain)&&same(now.snow,p.look.snow)&&same(now.fog,p.look.fog)&&
           same(now.wet,p.look.wet)&&same(now.clouds,p.look.clouds)&&same(now.storm,p.look.storm))return p.id;
    return {};
}

// A step is recorded each time an avatar on the ground covers a stride.
void trackSteps(F64 now)
{
    const bool wanted=on()&&gSavedSettings.getBOOL("AeloWeatherFootsteps")&&(soak>.05f||cover>.05f||live.rain>0.f);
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

// Roofs. The highest thing over each square metre around the camera, found with
// a few straight-down checks a frame and kept in a small picture the weather
// reads. Floors under cover stay dry, and so do the people standing on them.
namespace Roof
{
constexpr S32 edge=64;                  // squares each way; a square is one metre
constexpr F32 ceiling=56.f,cellar=16.f; // how far over and under the camera's level a check reaches
constexpr F32 span=ceiling+cellar;      // the heights the picture can hold (the shader has the same 72)
struct Square{S32 x=0,y=0;F32 top=0.f;bool known=false,any=false;};
std::array<Square,edge*edge> squares;
std::vector<std::pair<S8,S8>> outward;  // every square's place, from the middle outwards
LLPointer<LLImageRaw> pixels;
LLPointer<LLViewerTexture> picture;
const LLViewerRegion* home=nullptr;     // squares count this region's metres
S32 midX=0,midY=0;F32 level=0.f;
bool ready=false,changed=true;
size_t closeTurn=0,wideTurn=0;

S32 wrap(S32 v){return ((v%edge)+edge)%edge;}
Square& square(S32 x,S32 y){return squares[wrap(y)*edge+wrap(x)];}
bool holds(const Square& s,S32 x,S32 y){return s.known&&s.x==x&&s.y==y;}
// Anything but people and what they wear keeps rain off.
bool shelters(LLViewerObject* thing){return thing&&!thing->isAvatar()&&!thing->isAttachment();}
// The highest thing over a spot that is not somebody; false when the sky is
// open. Ceilings count without having to look up at them.
bool highest(F32 x,F32 y,F32& top)
{
    const AeloWorldLine::Only roofs(&shelters);
    F32 from=level+ceiling;
    for(S32 pass=0;pass<3;++pass)
    {
        LLVector4a start,end,hit;
        start.set(x,y,from,0.f);end.set(x,y,level-cellar,0.f);hit=end;
        auto* thing=gPipeline.lineSegmentIntersectInWorld(start,end,false,false,true,false,nullptr,nullptr,nullptr,&hit);
        if(!thing)return false;
        if(shelters(thing)){top=hit[VZ];return true;}
        from=hit[VZ]-.05f; // somebody's name tag is up there: look under it
    }
    return false;
}
void check(S32 x,S32 y)
{
    auto& s=square(x,y);F32 top=0.f;
    const bool found=highest(F32(x)+.5f,F32(y)+.5f,top);
    if(!holds(s,x,y)||s.any!=found||std::abs(s.top-top)>.02f)changed=true;
    s.x=x;s.y=y;s.top=top;s.any=found;s.known=true;
}
// A few checks a frame: squares not seen yet first, nearest first; then all of
// them again in turn, so a roof that is built, moved or taken away is noticed.
void scan()
{
    const LLVector3 eye=LLViewerCamera::instance().getOrigin();
    const S32 x0=llfloor(eye.mV[VX]),y0=llfloor(eye.mV[VY]);
    const bool moved=!home||eye.mV[VZ]<level-2.f||eye.mV[VZ]>level+10.f;
    const F32 storey=moved?std::floor(eye.mV[VZ]/8.f)*8.f:level;
    if(outward.empty())
    {
        for(S32 y=-edge/2;y<edge/2;++y)for(S32 x=-edge/2;x<edge/2;++x)outward.emplace_back(S8(x),S8(y));
        std::sort(outward.begin(),outward.end(),[](const auto& a,const auto& b){
            return a.first*a.first+a.second*a.second<b.first*b.first+b.second*b.second;});
    }
    if(gAgent.getRegion()!=home||storey!=level)
    {
        home=gAgent.getRegion();level=storey;changed=true;
        for(auto& s:squares)s.known=false;
    }
    if(x0!=midX||y0!=midY){midX=x0;midY=y0;changed=true;}
    S32 budget=10;bool whole=true;
    for(const auto& place:outward)
    {
        const S32 x=midX+place.first,y=midY+place.second;
        if(holds(square(x,y),x,y))continue;
        if(budget==0){whole=false;break;}
        check(x,y);--budget;
    }
    if(!whole)return;
    const auto& a=outward[closeTurn++%llmin(size_t(400),outward.size())];check(midX+a.first,midY+a.second);
    const auto& b=outward[wideTurn++%outward.size()];check(midX+b.first,midY+b.second);
}
// Is this spot under a roof with that much room over it? Squares not seen yet
// answer with what is true for the camera.
bool covers(const LLVector3& at,F32 room,bool guess)
{
    if(!ready)return guess;
    const S32 x=llfloor(at.mV[VX]),y=llfloor(at.mV[VY]);
    if(std::abs(x-midX)>edge/2-2||std::abs(y-midY)>edge/2-2)return false;
    const auto& s=square(x,y);
    if(!holds(s,x,y))return guess;
    return s.any&&s.top>at.mV[VZ]+room;
}
// Sends the picture again when squares changed. Only between frames: sending
// one borrows the first texture slot, which a frame being drawn is using.
void send()
{
    if(!changed)return;
    if(pixels.isNull())pixels=new LLImageRaw(edge,edge,4);
    U8* out=pixels->getData();
    if(!out)return;
    const S32 lowX=midX-edge/2,lowY=midY-edge/2;
    for(S32 ty=0;ty<edge;++ty)for(S32 tx=0;tx<edge;++tx,out+=4)
    {
        // The square this dot stands for now: the one in view with its remainder.
        const auto& s=squares[ty*edge+tx];
        const bool seen=holds(s,lowX+wrap(tx-lowX),lowY+wrap(ty-lowY));
        const S32 height=seen&&s.any?llclamp(ll_round((s.top-(level-cellar))/span*65535.f),0,65535):0;
        out[0]=U8(height>>8);out[1]=U8(height&255);out[2]=seen&&s.any?255:0;out[3]=seen?255:0;
    }
    if(picture.isNull()||!picture->hasGLTexture()||!picture->setSubImage(pixels.get(),0,0,edge,edge))
    {
        // Heights are packed into the dots, so the picture must stay exactly as written.
        picture=LLViewerTextureManager::getLocalTexture(U32(edge),U32(edge),U8(4),false);
        if(picture.notNull()&&picture->getGLTexture())picture->getGLTexture()->setAllowCompression(false);
        if(picture.isNull()||!picture->createGLTexture(0,pixels.get())||!picture->hasGLTexture()){picture=nullptr;return;}
        picture->setFilteringOption(LLTexUnit::TFO_POINT);
        picture->setAddressMode(LLTexUnit::TAM_WRAP);
    }
    changed=false;
}
// Once a frame, between frames.
void look(bool wanted)
{
    ready=wanted;
    if(!wanted)return;
    scan();
    send();
}
// The picture for the shader; null when there is no map to use.
LLViewerTexture* drawn(){return ready&&!changed&&picture.notNull()&&picture->hasGLTexture()?picture.get():nullptr;}
}
// People in the weather: how soaked each one near you is, how much snow has
// gathered on them, and whether rain or snow reaches them now.
struct Soaked{F32 wet=0.f,frost=0.f,bare=1.f;F64 seen=0.;};
std::map<LLUUID,Soaked> soaking;F64 soakedAt=0.;
}

F32 groundWetness(){return soak;}
F32 snowCover(){return cover;}
const Air& air(){return breath;}
const Overhead& overhead(){return above;}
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
    if(!on())return {heading,.05f,.15f};
    return {heading,live.wind,live.gusts};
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
    if(mode()!=Mine)
    {
        // Weather that decides for itself is kept as it looks at this moment.
        result["AeloWeatherRain"]=F64(live.rain);result["AeloWeatherSnow"]=F64(live.snow);result["AeloWeatherFog"]=F64(live.fog);
        result["AeloWeatherWetness"]=F64(live.wet);result["AeloWeatherWindStrength"]=F64(live.wind);result["AeloWeatherGusts"]=F64(live.gusts);
        result["AeloWeatherClouds"]=F64(live.clouds);result["AeloWeatherStorm"]=F64(live.storm);result["AeloWeatherWind"]=F64(std::round(heading));
    }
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
    gSavedSettings.setS32("AeloWeatherMode",Mine);
    for(const auto* key:keys)gSavedSettings.getControl(key)->setValue(value[key]);
    for(const auto* key:newer)
    {
        const auto field=value[key];
        if(field.isReal()&&std::isfinite(field.asReal()))gSavedSettings.setF32(key,llclamp(F32(field.asReal()),0.f,1.f));
        // Saved before there were clouds: rain and snow bring their own.
        else if(std::string(key)=="AeloWeatherClouds")
            gSavedSettings.setF32(key,llmin(1.f,llmax(amount("AeloWeatherRain"),amount("AeloWeatherSnow"))>.01f?.88f:amount("AeloWeatherFog")*.6f));
        else gSavedSettings.getControl(key)->resetToDefault(true);
    }
    return true;
}
namespace{void lookUp(F64 now);}
void tick()
{
    const F64 now=secondsNow();
    if(account!=gAgent.getID()||session!=gAgent.getSessionID())
    {account=gAgent.getID();session=gAgent.getSessionID();
     // Weather that runs by itself picks up again if it was on; a look you set is for that visit.
     gSavedSettings.setBOOL("AeloWeatherEnabled",mode()!=Mine&&gSavedSettings.getBOOL("AeloWeatherResume"));
     precipitation={};nextShelter=0.;soak=cover=0.f;steps.clear();walkers.clear();soaking.clear();live={};changing={};lightning={};hurry=now+20.;}
    const F32 dt=F32(llclamp(now-previous,0.,.25));
    const bool running=gAgent.getRegion()&&!gDisconnected;
    if(running&&mode()!=Mine&&gSavedSettings.getBOOL("AeloWeatherResume")!=on())gSavedSettings.setBOOL("AeloWeatherResume",on());
    // Where the weather is heading.
    AeloSky::Look aim;F32 from=amount("AeloWeatherWind",360.f);
    AeloRealWeather::tick(running&&on()&&mode()==Real,now);
    if(on()&&mode()==Mine)aim=asked();
    else if(on()&&mode()==Living)
    {
        if(changing.now.empty())
        {
            changing.now=live.rain+live.snow+live.clouds>.1f?"cloudy":"fair";
            changing.then=AeloSky::next(changing.now,season(),ll_frand());changing.from=heading;
            // The first change comes soon, so you can see that it is working.
            changing.until=now+llmin(90.,AeloSky::stays(changing.now,amount("AeloWeatherPace",120.f),0.f));hurry=now+20.;
        }
        else if(now>=changing.until)changeNow(now);
        if(const auto* look=AeloSky::named(changing.now))aim=look->look;
        from=changing.from;
    }
    else if(on())
    {
        const auto& outside=AeloRealWeather::report();
        if(outside.known){aim=outside.look;from=outside.from;}else aim=live;
    }
    if(mode()!=Living)changing={};
    const bool natural=on()&&mode()!=Mine;
    AeloSky::glide(live,aim,dt,natural?(now<hurry?5.f:24.f):1.1f,natural);
    heading=AeloSky::turn(heading,from,dt,natural?20.f:.35f);
    const bool stillness=gSavedSettings.getBOOL("AurexaReducedMotion");
    // A lens preview uses the same rain field and roof mask. It must not
    // change the forecast, soak the ground, or alter hair and clothing.
    const bool previewRain=AeloMurmur::shot.weight*AeloMurmur::shot.rain>0.f;
    if((on()||previewRain)&&gFocusMgr.getAppHasFocus()&&!stillness)
        precipitation.advance(dt*amount("AeloWeatherSpeed",2.f),{heading,live.wind,live.gusts});
    // Clouds ride the steady wind, faster than anything near the ground.
    if(!stillness)
    {
        const F32 pace=dt*(.0025f+.016f*live.wind)*amount("AeloWeatherSpeed",2.f),way=heading*DEG_TO_RAD;
        above.east=std::fmod(above.east-std::sin(way)*pace,1024.f);above.north=std::fmod(above.north-std::cos(way)*pace,1024.f);
        above.churn=std::fmod(above.churn+dt*.0035f,1024.f);
    }
    if(live.storm>.1f&&!stillness)
    {
        if(lightning.next<=0.)lightning.next=now+3.;
        if(now>=lightning.next)
        {
            // Mostly somewhere you are looking.
            const LLVector3 at=LLViewerCamera::instance().getAtAxis();
            const F32 way=std::atan2(at.mV[VY],at.mV[VX])+(ll_frand()-.5f)*(ll_frand()<.7f?1.1f:5.5f);
            lightning.at=now;lightning.way.set(std::cos(way),std::sin(way));lightning.shape=ll_frand()*50.f;
            lightning.next=now+AeloSky::pause(live.storm,ll_frand());
        }
    }
    else lightning.next=0.;
    previous=now;
    // The ground soaks while it rains and dries slowly afterwards; snow
    // settles while it snows and melts away more slowly still.
    const F32 rain=live.rain,snow=live.snow,wet=live.wet;
    if(rain>0.f)soak=llmin(1.f,soak+dt*(.012f+rain/35.f));
    else if(soak<wet)soak=llmin(wet,soak+dt*.4f);
    else soak=llmax(wet,soak-dt/(on()?240.f:20.f));
    if(snow>0.f)cover=llmin(1.f,cover+dt*snow/80.f);
    else cover=llmax(0.f,cover-dt/(on()?300.f:15.f));
    if(gAgent.getRegion())trackSteps(now);
    // Kept up while anything is left to keep out, also while wet ground dries after the weather is switched off.
    Roof::look(running&&gSavedSettings.getBOOL("AeloWeatherShelter")&&(previewRain||rain>0.f||snow>0.f||soak>.01f||cover>.01f));
    lookUp(now);
    // The wind on you: gusts come and go, calmer under a roof. Rain soaks
    // hair in a little while and it dries slowly.
    const auto blow=wind();
    const bool own=!gSavedSettings.getBOOL("AeloMotionWindFollow"),covered=sheltered&&(on()||own);
    if(!gSavedSettings.getBOOL("AurexaReducedMotion"))gustClock=std::fmod(gustClock+dt,4096.f);
    open+=((covered?.12f:1.f)-open)*(1.f-std::exp(-dt*1.5f));
    indoors+=((sheltered&&(on()||previewRain)?1.f:0.f)-indoors)*(1.f-std::exp(-dt*2.5f));
    const auto gust=AeloWind::at(blow,gustClock);
    breath.wind.set(gust.x*open,gust.y*open,0.f);
    breath.strength=gust.strength*open;breath.sheltered=covered;
    const F32 drench=rain>0.f&&!covered&&gSavedSettings.getBOOL("AeloMotionRainHeavy")?llmin(1.f,.45f+rain*.6f):0.f;
    breath.wet+=(drench-breath.wet)*(1.f-std::exp(-dt*(drench>breath.wet?.3f:.05f)));
    if(!(on()||own||previewRain)||!gAgent.getRegion()||now<nextShelter)return;
    nextShelter=now+.5;sheltered=false;
    if(gSavedSettings.getBOOL("AeloWeatherShelter"))
    {
        const auto camera=LLViewerCamera::instance().getOrigin();LLVector4a start,end;
        start.set(camera.mV[0],camera.mV[1],camera.mV[2]+.3f,0.f);
        end.set(camera.mV[0],camera.mV[1],camera.mV[2]+48.f,0.f);
        const AeloWorldLine::Only roofs(&Roof::shelters);
        sheltered=Roof::shelters(gPipeline.lineSegmentIntersectInWorld(start,end,false,false,true,false,nullptr));
    }
}
namespace
{
struct Light{LLColor3 air{.32f,.37f,.44f},sun{1.f,1.f,1.f};LLVector3 way{0.f,0.f,1.f};F32 glow=0.f;};
Light skyLight()
{
    Light light;
    if(auto sky=LLEnvironment::instance().getCurrentSky())
    {
        const LLColor4 ambient=sky->getTotalAmbient();light.sun=sky->getSunlightColor();
        light.air=LLColor3(ambient.mV[0],ambient.mV[1],ambient.mV[2])*.75f+light.sun*.18f;
        for(S32 i=0;i<3;++i)light.air.mV[i]=llclamp(light.air.mV[i],.04f,1.4f);
        light.way=LLEnvironment::instance().getLightDirection();light.way.normVec();
        light.glow=llclamp(light.way.mV[VZ]*4.f+.2f,0.f,1.f)*llclamp((light.sun.mV[0]+light.sun.mV[1]+light.sun.mV[2])/3.f,0.f,1.5f);
    }
    return light;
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
    shader.uniform4f(LLStaticHashedString("aeloWeatherState"),settled,F32(std::fmod(secondsNow(),600.)),floor,F32(precipitation.seconds));
    // Haze and atmosphere take their colour from the sky and glow toward the sun.
    const auto light=skyLight();
    LLColor3 tint=light.air;
    // Behind an overcast the sun neither glares nor throws rays.
    const F32 sunGlow=light.glow*(1.f-.88f*overcast());
    if(live.snow>0.f)tint=tint*(1.f-.3f*live.snow)+LLColor3(.62f,.66f,.72f)*(.3f*live.snow)*llclamp((tint.mV[0]+tint.mV[1]+tint.mV[2])*.75f,0.f,1.f);
    const F32 fogTint[3]={tint.mV[0],tint.mV[1],tint.mV[2]};
    shader.uniform3fv(LLStaticHashedString("aeloWeatherFogTint"),1,fogTint);
    shader.uniform4f(LLStaticHashedString("aeloWeatherSun"),light.way.mV[0],light.way.mV[1],light.way.mV[2],sunGlow);
}

namespace
{
// What hangs overhead this frame.
void lookUp(F64 now)
{
    const bool seen=gAgent.getRegion()&&!gDisconnected;
    above.cover=seen?live.clouds:0.f;above.storm=live.storm;
    above.flash=seen?AeloSky::flash(now-lightning.at)*live.storm:0.f;
    above.strike=lightning.way;above.shape=lightning.shape;
    if(above.cover<=0.f)return;
    const auto light=skyLight();
    const F32 sun=llmax(.05f,(light.sun.mV[0]+light.sun.mV[1]+light.sun.mV[2])/3.f);
    for(S32 i=0;i<3;++i)above.sun.mV[i]=llclamp(light.sun.mV[i]/sun,0.f,1.6f);
    above.light=light.way;
    // Moonlight only silvers the edges.
    above.glow=light.glow*(LLEnvironment::instance().getIsSunUp()?1.f:.22f);
    above.air=light.air;
}
}

bool bind(LLGLSLShader& shader,bool permitted)
{
    const bool enabled=permitted&&gAgent.getRegion()&&!gDisconnected;
    const F32 falls=enabled&&indoors<.995f?1.f-indoors:0.f;
    const auto& preview=AeloMurmur::shot;
    const F32 rainfall=preview.weather(live.rain,preview.rain);
    const F32 rain=rainfall*falls,snow=live.snow*falls;
    const F32 fog=enabled?preview.weather(live.fog,preview.mist):0.f;
    const F32 ground=enabled&&soak>.01f?soak:0.f,settled=enabled&&cover>.01f?cover:0.f;
    const F32 gloom=enabled?overcast():0.f,flash=enabled?above.flash:0.f;
    shader.uniform4f(LLStaticHashedString("aeloWeather"),rain,snow,fog,ground);
    // What falls in the open, whatever roof the camera is under: for the people out in it.
    const bool people=enabled&&gSavedSettings.getBOOL("AeloWeatherOnPeople");
    shader.uniform4f(LLStaticHashedString("aeloWeatherFall"),people?rainfall:0.f,people?live.snow:0.f,0.f,0.f);
    shader.uniform4f(LLStaticHashedString("aeloWeatherMood"),gloom,enabled?live.storm:0.f,flash,gSavedSettings.getS32("AeloWeatherCloudDetail")>1?1.f:0.f);
    if(rain+snow+fog+ground+settled+gloom+flash<=0.f)return false;
    // Wrap the particle field before converting to float, so even after
    // hours of weather we keep sub-frame precision. Haze and ground effects
    // have different periods and use continuous travel and time.
    shader.uniform4f(LLStaticHashedString("aeloWeatherWind"),precipitation.vx,precipitation.vy,
        F32(std::fmod(precipitation.seconds,1024.)),gSavedSettings.getBOOL("AeloWeatherReflections")?1.f:0.f);
    shader.uniform4f(LLStaticHashedString("aeloWeatherDrift"),
        F32(std::fmod(precipitation.east,64.)),F32(std::fmod(precipitation.north,64.)),
        F32(precipitation.east),F32(precipitation.north));
    bindSky(shader,settled);
    // Roofs: the picture of what is overhead, so floors under cover stay dry.
    {
        const bool cover0=gSavedSettings.getBOOL("AeloWeatherShelter");
        auto* roofs=cover0?Roof::drawn():nullptr;
        const S32 channel=roofs?shader.bindTexture(LLShaderMgr::DIFFUSE_MAP,roofs):-1;
        shader.uniform4f(LLStaticHashedString("aeloWeatherRoof"),F32(Roof::midX),F32(Roof::midY),Roof::level-Roof::cellar,channel>=0?1.f+indoors:0.f);
    }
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
    // With them goes what the weather has done to each: wet, snow dusting,
    // whether it reaches them now and a number of their own; and the way they face.
    {
        std::array<F32,maxSteps*4> bodies,states,turns;bodies.fill(0.f);states.fill(0.f);turns.fill(0.f);
        struct Near{F32 distance;LLVOAvatar* who;LLVector4 box;};
        std::vector<Near> found;
        const LLVector3 eye=camera.getOrigin();
        for(auto* character:LLCharacter::sInstances)
        {
            auto* avatar=dynamic_cast<LLVOAvatar*>(character);
            if(!avatar||avatar->isDead()||avatar->isUIAvatar())continue;
            const LLVector3 centre=avatar->getPositionAgent();
            const F32 distance=dist_vec(centre,eye);
            if(distance>64.f)continue;
            const F32 height=llclamp(avatar->mBodySize.mV[VZ],.5f,4.f);
            found.push_back({distance,avatar,LLVector4(centre.mV[VX],centre.mV[VY],centre.mV[VZ]-height*.5f,height)});
        }
        std::sort(found.begin(),found.end(),[](const Near& a,const Near& b){return a.distance<b.distance;});
        const bool roofs=gSavedSettings.getBOOL("AeloWeatherShelter");
        const F32 passed=F32(llclamp(now-soakedAt,0.,.25));soakedAt=now;
        for(size_t i=0;i<found.size()&&i<size_t(maxSteps);++i)
        {
            for(S32 k=0;k<4;++k)bodies[i*4+k]=found[i].box.mV[k];
            auto* who=found[i].who;auto& state=soaking[who->getID()];
            // Is the sky open over their head?
            const LLVector3 crown(found[i].box.mV[VX],found[i].box.mV[VY],found[i].box.mV[VZ]+found[i].box.mV[3]);
            const bool under=roofs&&Roof::covers(crown,.15f,indoors>.5f);
            state.bare+=((under?0.f:1.f)-state.bare)*(1.f-std::exp(-passed*3.f));
            state.seen=now;
            // Rain soaks them in a little while and they dry in about half a minute under
            // cover; snow gathers on someone standing still and is shaken off by a walk.
            const F32 rainOn=people?live.rain*state.bare:0.f,snowOn=people?live.snow*state.bare:0.f;
            if(rainOn>0.f)state.wet=llmin(1.f,state.wet+passed*(.04f+.12f*rainOn));
            else state.wet=llmax(0.f,state.wet-passed/28.f);
            const bool still=who->getVelocity().lengthSquared()<.04f;
            if(snowOn>0.f&&still)state.frost=llmin(1.f,state.frost+passed*snowOn/30.f);
            else state.frost=llmax(0.f,state.frost-passed*(snowOn>0.f?.25f:1.f/14.f));
            // Switched off, they keep the light dusting that lying snow always gave them.
            states[i*4]=people?state.wet:0.f;states[i*4+1]=people?state.frost:cover*state.bare;
            states[i*4+2]=state.bare;states[i*4+3]=F32(who->getID().mData[3])/255.f;
            LLVector3 ahead(1.f,0.f,0.f);
            if(auto* root=who->getRootJoint())ahead=LLVector3::x_axis*root->getWorldRotation();
            const F32 flat=std::sqrt(ahead.mV[VX]*ahead.mV[VX]+ahead.mV[VY]*ahead.mV[VY]);
            turns[i*4]=flat>.001f?ahead.mV[VX]/flat:1.f;turns[i*4+1]=flat>.001f?ahead.mV[VY]/flat:0.f;
        }
        for(auto it=soaking.begin();it!=soaking.end();)
            if(now-it->second.seen>90.)it=soaking.erase(it);else ++it;
        shader.uniform4fv(LLStaticHashedString("aeloWeatherBodies"),maxSteps,bodies.data());
        shader.uniform4fv(LLStaticHashedString("aeloWeatherBodyState"),maxSteps,states.data());
        shader.uniform4fv(LLStaticHashedString("aeloWeatherBodyTurn"),maxSteps,turns.data());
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
// Small print, wrapped to the window. Returns where the next line would be.
S32 paragraph(const std::string& words,S32 y,S32 left,S32 right)
{
    const auto color=AeloRPDraw::colors().muted;
    const auto* f=font("Small",false);
    std::string line,word;
    const auto flush=[&]{write(f,line,left,y,color,LLFontGL::LEFT,right-left);y-=17;};
    for(size_t i=0;i<=words.size();++i)
    {
        if(i<words.size()&&words[i]!=' '){word+=words[i];continue;}
        const std::string longer=line.empty()?word:line+" "+word;
        if(!line.empty()&&f->getWidth(longer)>right-left){flush();line=word;}
        else line=longer;
        word.clear();
    }
    if(!line.empty())flush();
    return y;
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
    mCity=getChild<LLLineEditor>("city_name");
    mCity->setCommitCallback([this](LLUICtrl*,const LLSD&)
    {
        const auto found=AeloRealWeather::find(mCity->getText(),1);
        if(!found.empty()){AeloRealWeather::choose(*found.front());mCity->clear();}
    });
    return true;
}

void Floater::hit(const LLRect& box,std::function<void()> click){mHits.push_back({box,std::move(click),{}});}
void Floater::drag(const LLRect& box,std::function<void(S32,S32)> move){mHits.push_back({box,{},std::move(move)});}
bool Floater::over(const LLRect& box) const{return box.pointInRect(mMouseX,mMouseY);}

void Floater::slider(const std::string& label,const char* setting,F32 high,const std::string& value,S32 y,S32 left,S32 right)
{
    const auto c=AeloRPDraw::colors();
    const F32 t=llclamp(showing(setting,high)/high,0.f,1.f);
    write(font("Large",true),label,left,y+12,c.text);
    write(font("Medium",true),value,right,y+12,c.muted,LLFontGL::RIGHT);
    const S32 ty=y-10;
    const LLRect track(left,ty+3,right,ty-3);
    AeloRPDraw::rounded(track,3.f,c.text%.14f,c.text%.14f);
    const S32 x=left+S32(std::lround(t*(right-left)));
    if(x>left+1)AeloRPDraw::rounded(LLRect(left,ty+3,x,ty-3),3.f,c.accent,c.accent);
    const LLRect knob(x-9,ty+9,x+9,ty-9);
    Draw::ellipse(LLRect(knob.mLeft-1,knob.mTop+1,knob.mRight+1,knob.mBottom-1),c.text%.18f);
    Draw::ellipse(knob,LLColor4::white);
    const std::string name=setting;
    drag(LLRect(left-10,ty+14,right+10,ty-14),[name,left,right,high](S32 mx,S32)
    {
        const F32 at=llclamp(F32(mx-left)/F32(llmax(1,right-left)),0.f,1.f);
        if(name!="AeloWeatherSpeed"&&name!="AeloWeatherPace")takeOver();
        gSavedSettings.setF32(name,at*high);
        if(at>0.f&&name!="AeloWeatherSpeed"&&name!="AeloWeatherPace")gSavedSettings.setBOOL("AeloWeatherEnabled",true);
    });
}

void Floater::toggle(const std::string& label,const std::string& detail,const char* setting,S32 y,S32 left,S32 right)
{
    const auto c=AeloRPDraw::colors();
    const bool value=gSavedSettings.getBOOL(setting);
    const LLRect row(left-8,y+22,right+8,y-22);
    if(over(row))AeloRPDraw::rounded(row,12.f,c.text%.05f,c.text%.05f);
    write(font("Large",true),label,left,y+8,c.text,LLFontGL::LEFT,right-left-60);
    write(font("Medium",false),detail,left,y-10,c.muted,LLFontGL::LEFT,right-left-60);
    AeloRPDraw::toggle(setting,LLRect(right-42,y+12,right,y-12),value);
    const std::string name=setting;
    hit(row,[name]{gSavedSettings.setBOOL(name,!gSavedSettings.getBOOL(name));});
}

// Looks as cards, then the ones you saved.
S32 Floater::drawMine(S32 y,S32 left,S32 right)
{
    const auto c=AeloRPDraw::colors();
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
        AeloRPDraw::rounded(box,14.f,face,face);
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
            AeloRPDraw::icon("path:8,8 16,16|16,8 8,16",x,asking?c.surface:c.text,2.f);
            hit(x,[this,id,asking]
            {
                if(!asking){mPendingDelete=id;return;}
                auto all=gSavedPerAccountSettings.getLLSD("AeloWeatherPresets");all.erase(id);
                gSavedPerAccountSettings.setLLSD("AeloWeatherPresets",all);mPendingDelete.clear();
            });
        }
    }
    y-=S32((cards.size()+columns-1)/columns)*(ch+gap)+14;
    return y;
}

S32 Floater::segments(const std::vector<std::string>& names,S32 chosen,S32 y,S32 left,S32 right,std::function<void(S32)> pick)
{
    const auto c=AeloRPDraw::colors();
    const S32 high=38,wide=(right-left)/llmax(1,S32(names.size()));
    AeloRPDraw::rounded(LLRect(left,y,right,y-high),12.f,c.text%.07f,c.text%.07f);
    for(S32 i=0;i<S32(names.size());++i)
    {
        const LLRect box(left+i*wide+3,y-3,i+1==S32(names.size())?right-3:left+(i+1)*wide-3,y-high+3);
        const bool on0=i==chosen;
        if(on0)AeloRPDraw::rounded(box,9.f,c.accent%.24f,c.accent%.24f);
        else if(over(box))AeloRPDraw::rounded(box,9.f,c.text%.07f,c.text%.07f);
        write(font("Medium",true),names[i],box.getCenterX(),box.getCenterY(),on0?c.accent:c.text,LLFontGL::HCENTER,box.getWidth()-8);
        hit(box,[pick,i]{pick(i);});
    }
    return y-high-20;
}

S32 Floater::drawLiving(S32 y,S32 left,S32 right)
{
    const auto c=AeloRPDraw::colors();
    const auto title=[](const std::string& id){const auto* look=AeloSky::named(id);return std::string(look?look->name:"Fair");};
    const LLRect card(left,y,right,y-82);
    AeloRPDraw::rounded(card,14.f,c.text%.05f,c.text%.05f);
    const auto* now=AeloSky::named(changing.now);
    AeloRPDraw::icon((now?now:&presets[1])->icon,LLRect(left+16,card.mTop-20,left+58,card.mBottom+20),c.accent,1.8f);
    write(font("Large",true),title(changing.now),left+74,card.getCenterY()+11,c.text);
    const S32 minutes=llmax(1,S32(std::ceil((changing.until-secondsNow())/60.)));
    write(font("Medium",false),changing.then.empty()?std::string("Settling in"):title(changing.then)+llformat(" in about %d min",minutes),
        left+74,card.getCenterY()-11,c.muted,LLFontGL::LEFT,right-left-74-100);
    const LLRect skip(right-92,card.getCenterY()+16,right-14,card.getCenterY()-16);
    AeloRPDraw::rounded(skip,16.f,c.text%(over(skip)?.16f:.08f),c.text%(over(skip)?.16f:.08f));
    write(font("Medium",true),"Next",skip.getCenterX(),skip.getCenterY(),c.text,LLFontGL::HCENTER);
    hit(skip,[]{changeNow(secondsNow());hurry=secondsNow()+25.;});
    y=card.mBottom-18;
    y=segments({"Mild","Stormy","Winter","Anything"},season(),y,left,right,[](S32 pick)
    {
        gSavedSettings.setS32("AeloWeatherSeason",pick);
        changing.then=AeloSky::next(changing.now,season(),ll_frand());
    })-8;
    slider("Changes about every","AeloWeatherPace",120.f,llformat("%d min",llmax(1,S32(std::lround(amount("AeloWeatherPace",120.f))))),y,left,right);
    return y-58;
}

S32 Floater::drawReal(S32 y,S32 left,S32 right,const LLRect& body)
{
    const auto c=AeloRPDraw::colors();
    const auto* city=AeloRealWeather::city();
    const auto& outside=AeloRealWeather::report();
    if(city)
    {
        const LLRect card(left,y,right,y-82);
        AeloRPDraw::rounded(card,14.f,c.text%.05f,c.text%.05f);
        write(font("Large",true),city->label(),left+16,card.getCenterY()+11,c.text,LLFontGL::LEFT,right-left-130);
        std::string line=AeloRealWeather::problem();
        if(line.empty())
        {
            if(outside.known)line=outside.words+llformat(" \xC2\xB7 %.0f mph wind",outside.look.wind>0.f?std::pow(outside.look.wind,1.35f)*8.5f*2.237f:0.f);
            else line="Looking outside...";
        }
        write(font("Medium",false),line,left+16,card.getCenterY()-11,c.muted,LLFontGL::LEFT,right-left-(outside.known?130:32));
        if(outside.known)
        {
            write(font("Huge",true),llformat("%.0f\xC2\xB0",outside.celsius*1.8f+32.f)+"F",right-16,card.getCenterY()+9,c.text,LLFontGL::RIGHT);
            write(font("Medium",false),llformat("%.0f\xC2\xB0",outside.celsius)+"C",right-16,card.getCenterY()-14,c.muted,LLFontGL::RIGHT);
        }
        y=card.mBottom-26;
    }
    else y-=8;
    const LLRect field(left,y+18,right,y-18);
    if(mCity->getRect()!=field)mCity->setShape(field);
    mCity->setVisible(field.mTop<=body.mTop&&field.mBottom>=body.mBottom);
    y-=30;
    const auto found=AeloRealWeather::find(mCity->getText(),6);
    for(const auto* one:found)
    {
        const LLRect row(left,y,right,y-34);
        AeloRPDraw::rounded(row,9.f,c.text%(over(row)?.12f:.04f),c.text%(over(row)?.12f:.04f));
        write(font("Medium",true),one->label(),left+14,row.getCenterY(),c.text,LLFontGL::LEFT,right-left-28);
        hit(row,[this,one]{AeloRealWeather::choose(*one);mCity->clear();hurry=secondsNow()+30.;});
        y-=38;
    }
    if(found.empty()&&mCity->getText().size()>2)
    {
        write(font("Medium",false),"Not in the list. Try the nearest bigger city.",left,y-10,c.muted,LLFontGL::LEFT,right-left);
        y-=30;
    }
    y-=10;
    y=paragraph("Every half hour Aelo asks MET Norway for this city's weather. They see the city's rough position and, like any website, your internet address. "
        "Never your name or account. Data from MET Norway, CC BY 4.0.",y,left,right);
    return y-22;
}

void Floater::draw()
{
    clearScrollBars();
    mHits.clear();
    if(isMinimized()){LLAeloScrollFloater::draw();return;}
    const auto c=AeloRPDraw::colors();
    const S32 W=getRect().getWidth(),H=getRect().getHeight();
    std::string summary;
    if(!on())summary="Weather off. Pick a look below.";
    else if(AeloRenderer::MainView::replacesWorld())summary="The Rust world view has no weather yet";
    else if(!LLPipeline::sRenderDeferred)summary="Needs the deferred renderer (turn on advanced lighting)";
    else if(AeloPhoto::isolatingSubjects())summary="Hidden while photo isolation is on";
    else if(sheltered&&gSavedSettings.getBOOL("AeloWeatherShelter"))summary="Roof above camera \xC2\xB7 rain and snow paused";
    else if(mode()==Real&&!AeloRealWeather::city())summary="Type your city to start";
    else if(live.rain+live.snow+live.fog+live.clouds+soak+cover<=0.f)summary="On, with all effects at zero";
    else if(gSavedSettings.getBOOL("AurexaReducedMotion")||amount("AeloWeatherSpeed",2.f)==0.f)summary="Still: Reduce Motion or speed zero";
    else if(live.storm>.1f)summary="Stormy \xC2\xB7 ground "+percent(soak)+" soaked";
    else if(live.snow>.02f)summary="Snowing \xC2\xB7 "+percent(cover)+" settled";
    else if(live.rain>.02f)summary="Raining \xC2\xB7 ground "+percent(soak)+" soaked";
    else if(live.fog>.1f)summary="Hazy";
    else if(live.clouds>.6f)summary="Cloudy";
    else if(live.clouds>.02f)summary="Some cloud";
    else summary="On";
    const S32 after=20+font("Huge",true)->getWidth("Weather")+12;
    AeloRPDraw::window(this,16.f,{53,after+llmin(W-260,font("Medium",false)->getWidth(summary)),W-98});
    // The window's own close button is replaced by the drawn one below.
    AeloCloseKey::hide(this);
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
    write(font("Medium",false),summary,after,H-29,c.muted,LLFontGL::LEFT,W-260);
    {
        const LLRect track(W-98,H-16,W-52,H-40);
        AeloRPDraw::toggle(this,track,on());
        hit(track,[]{gSavedSettings.setBOOL("AeloWeatherEnabled",!on());});
    }

    const size_t firstBodyHit=mHits.size();
    const LLRect body(0,H-56,W,0);
    // Clips the scrolling body only; ended before the window draws its own parts.
    auto clip=std::make_unique<LLLocalClipRect>(body);
    S32 y=H-62+mScroll;

    // Who decides. Each choice has its own controls below.
    y=segments({"You choose","By itself","Real weather"},mode(),y,left,right,[](S32 pick)
    {
        if(pick==Mine){takeOver();return;}
        gSavedSettings.setS32("AeloWeatherMode",pick);gSavedSettings.setBOOL("AeloWeatherEnabled",true);
        changing={};hurry=secondsNow()+25.;
    });
    if(mode()!=Real)mCity->setVisible(false);
    if(mode()==Living)y=drawLiving(y,left,right);
    else if(mode()==Real)y=drawReal(y,left,right,body);
    else y=drawMine(y,left,right);

    // Sky
    write(font("Medium",true),"SKY",left,y,c.muted);y-=34;
    slider("Clouds","AeloWeatherClouds",1.f,percent(showing("AeloWeatherClouds",1.f)),y,left,right);y-=56;
    slider("Rain","AeloWeatherRain",1.f,percent(showing("AeloWeatherRain",1.f)),y,left,right);y-=56;
    slider("Snow","AeloWeatherSnow",1.f,percent(showing("AeloWeatherSnow",1.f)),y,left,right);y-=56;
    slider("Haze","AeloWeatherFog",1.f,percent(showing("AeloWeatherFog",1.f)),y,left,right);y-=56;
    slider("Lightning","AeloWeatherStorm",1.f,showing("AeloWeatherStorm",1.f)>.1f?percent(showing("AeloWeatherStorm",1.f)):std::string("Off"),y,left,right);y-=56;

    // Wind: a dial you drag, and how fast things move.
    {
        const F32 facing=showing("AeloWeatherWind",360.f);
        const S32 r=34,cx=left+r,cy=y-r+6;
        const LLRect dial(cx-r,cy+r,cx+r,cy-r);
        Draw::ellipse(dial,c.text%.07f);
        for(S32 i=0;i<4;++i)
        {
            const F32 a=F32(i)*F_PI_BY_TWO;
            write(font("Small",true),i==0?"N":i==1?"E":i==2?"S":"W",cx+S32(std::sin(a)*(r-9)),cy+S32(std::cos(a)*(r-9)),c.muted,LLFontGL::HCENTER);
        }
        const F32 a=facing*DEG_TO_RAD;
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
            takeOver();
            gSavedSettings.setF32("AeloWeatherWind",std::round(deg));
        });
        const S32 sx=dial.mRight+24;
        write(font("Large",true),"Wind",sx,cy+18,c.text);
        write(font("Medium",false),llformat("From the %s \xC2\xB7 %d\xC2\xB0",compass(facing),S32(facing)),sx,cy,c.muted,LLFontGL::LEFT,right-sx);
        slider("","AeloWeatherSpeed",2.f,llformat("%.1f\xC3\x97 speed",amount("AeloWeatherSpeed",2.f)),cy-18,sx,right);
        y-=2*r+42;
        slider("Strength","AeloWeatherWindStrength",1.f,llformat("%.0f mph",breath.wind.magVec()*2.237f),y,left,right);y-=56;
        slider("Gusts","AeloWeatherGusts",1.f,percent(showing("AeloWeatherGusts",1.f)),y,left,right);y-=56;
    }

    // Ground: what has built up, with quick ways to reset it.
    write(font("Medium",true),"GROUND",left,y,c.muted);y-=30;
    const auto meter=[&](const std::string& label,F32 value,const std::string& action,std::function<void()> click)
    {
        write(font("Large",true),label,left,y+8,c.text);
        const S32 bw=font("Medium",true)->getWidth(action)+28;
        const LLRect button(right-bw,y+15,right,y-15);
        AeloRPDraw::rounded(button,15.f,c.text%(over(button)?.14f:.07f),c.text%(over(button)?.14f:.07f));
        write(font("Medium",true),action,button.getCenterX(),y,c.text,LLFontGL::HCENTER);
        hit(button,std::move(click));
        const S32 bar=button.mLeft-14;
        const LLRect track(left,y-11,bar,y-15);
        AeloRPDraw::rounded(track,2.f,c.text%.12f,c.text%.12f);
        if(value>.001f)AeloRPDraw::rounded(LLRect(left,y-11,left+S32((bar-left)*value),y-15),2.f,c.accent,c.accent);
        write(font("Medium",false),percent(value),bar,y+8,c.muted,LLFontGL::RIGHT);
        y-=48;
    };
    meter("Puddles",soak,soak>.02f?"Dry ground":"Soak now",[]{
        if(soak>.02f){takeOver();soak=0.f;live.wet=0.f;gSavedSettings.setF32("AeloWeatherWetness",0.f);}
        else{soak=1.f;gSavedSettings.setBOOL("AeloWeatherEnabled",true);}
    });
    meter("Snow on the ground",cover,cover>.02f?"Clear snow":"Settle now",[]{
        if(cover>.02f)cover=0.f;else{cover=1.f;gSavedSettings.setBOOL("AeloWeatherEnabled",true);}
    });
    slider("Wetness after rain","AeloWeatherWetness",1.f,percent(showing("AeloWeatherWetness",1.f)),y,left,right);y-=58;

    // Options
    write(font("Medium",true),"OPTIONS",left,y,c.muted);y-=34;
    write(font("Large",true),"Cloud detail",left,y+6,c.text);y-=18;
    y=segments({"Off","Light","Full"},llclamp(gSavedSettings.getS32("AeloWeatherCloudDetail"),0,2),y,left,right,[](S32 pick){gSavedSettings.setS32("AeloWeatherCloudDetail",pick);})-14;
    toggle("Footstep splashes","Ripples in puddles and prints in snow","AeloWeatherFootsteps",y,left,right);y-=52;
    toggle("Reflections in puddles","Turn off for more speed","AeloWeatherReflections",y,left,right);y-=52;
    toggle("Dry under cover","No rain, snow or puddles where there is a roof","AeloWeatherShelter",y,left,right);y-=52;
    toggle("Rain and snow on people","Drops run down, flakes land and melt","AeloWeatherOnPeople",y,left,right);y-=48;

    // Save the current look.
    write(font("Medium",true),"SAVE THIS LOOK",left,y,c.muted);y-=30;
    {
        const LLRect field(left,y+18,right-96,y-18);
        if(mName->getRect()!=field)mName->setShape(field);
        mName->setVisible(field.mTop<=body.mTop&&field.mBottom>=body.mBottom);
        const LLRect save(right-86,y+18,right,y-18);
        AeloRPDraw::rounded(save,18.f,over(save)?Draw::mix(c.accent,LLColor4::white,.12f):c.accent,over(save)?Draw::mix(c.accent,LLColor4::white,.12f):c.accent);
        write(font("Medium",true),"Save",save.getCenterX(),y,c.on,LLFontGL::HCENTER);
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
