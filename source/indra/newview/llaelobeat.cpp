// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelobeat.h"
#include "llaurexathemeclicks.h"
#include "llaudioengine.h"
#ifdef LL_OPENAL
#include "llaudioengine_openal.h"
#endif
#include "llviewercontrol.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "lldir.h"
#include "llfile.h"
#include "workqueue.h"
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

namespace
{
using Samples=std::vector<S16>;
constexpr S32 Rate=22050;
constexpr const char* File="graffiti_beat.wav";
// The recordings sit beside the HUD's own cues, and a little under them.
constexpr F32 Level=.42f;
bool running=false,sounding=false,loading=false,missing=false;
F64 begun=0.;
S32 length=0;
std::shared_ptr<const Samples> loops;
std::array<F32,AeloBeat::Parts> gains{};

bool wanted()
{
    const auto* setting=AurexaThemeClicks::soundSwitch("graffiti");
    return setting && gSavedSettings.getBOOL(setting) && gSavedSettings.getBOOL("AurexaThemeClicks") &&
        gSavedSettings.getString("AurexaSoundButtons").empty();
}
std::shared_ptr<const Samples> read(const std::string& path)
{
    llifstream file(path,std::ios::binary);
    char head[44];
    if(!file.read(head,sizeof(head)) || std::memcmp(head,"RIFF",4) || std::memcmp(head+8,"WAVEfmt ",8) || std::memcmp(head+36,"data",4))return {};
    U32 bytes=0;
    std::memcpy(&bytes,head+40,4);
    if(!bytes || bytes>16*1024*1024 || bytes%(2*AeloBeat::Parts))return {};
    auto out=std::make_shared<Samples>(bytes/2);
    if(!file.read(reinterpret_cast<char*>(out->data()),bytes))return {};
    return out;
}
void load()
{
    if(loops || loading || missing)return;
    auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
    if(!main || !worker)return;
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,"aurexa_audio",File);
    loading=true;
    if(!main->postTo(worker,[path]{return read(path);},[](const std::shared_ptr<const Samples>& got)
    {
        loading=false;
        missing=!got;
        if(running)loops=got;
    }))loading=false;
}
#ifdef LL_OPENAL
LLAudioEngine_OpenAL* player() {return dynamic_cast<LLAudioEngine_OpenAL*>(gAudiop);}
#endif
void hush()
{
#ifdef LL_OPENAL
    if(sounding)if(auto* audio=player())audio->stopLoops();
#endif
    sounding=false;
    gains.fill(0.f);
}
}

void AeloBeat::start(F32 after)
{
    hush();
    running=true;
    missing=false;
    begun=LLFrameTimer::getElapsedSeconds()+llmax(0.f,after);
    if(wanted())load();
}
void AeloBeat::stop()
{
    hush();
    running=false;
    loops.reset();
}
bool AeloBeat::on() {return running;}
F32 AeloBeat::position() {return running?F32((LLFrameTimer::getElapsedSeconds()-begun)/Step):-1.f;}

void AeloBeat::mix(U32 parts)
{
    if(!running)return;
#ifdef LL_OPENAL
    auto* audio=player();
    if(!audio)return;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    if(!wanted()){hush();return;}
    if(!sounding)
    {
        load();
        if(!loops || now<begun)return;
        length=S32(loops->size())/Parts;
        if(!audio->startLoops(loops->data(),length,Parts,Rate))return;
        // The files came late, or the sounds were switched on halfway: the first bar starts here.
        if(now-begun>.06)begun=now;
        sounding=true;
    }
    const S32 frame=audio->loopFrame();
    if(frame<0){hush();return;}
    // The clock of the picture follows the clock of the sound, without a jolt.
    // What leaves the mixer is heard a moment later.
    const F64 span=F64(length)/Rate;
    F64 off=std::fmod(now-begun,span)-(F64(frame)/Rate-.03);
    off-=span*std::round(off/span);
    begun+=std::abs(off)>.25?off:off*.08;
    const F32 dt=llclamp(LLFrameTimer::getFrameDeltaTimeF32(),0.f,.1f),ease=1.f-std::exp(-22.f*dt);
    const bool here=gFocusMgr.getAppHasFocus();
    for(S32 i=0;i<Parts;++i)
    {
        gains[i]+=((here && (parts>>i&1)?Level:0.f)-gains[i])*ease;
        audio->setLoopGain(i,gains[i]);
    }
#endif
}
