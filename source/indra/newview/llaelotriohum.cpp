// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelotriohum.h"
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
// They lie well under the theme's own sounds, which are made to be quiet too.
constexpr F32 Level=.24f;
std::string theme;
bool sounding=false,loading=false,missing=false;
std::shared_ptr<const Samples> loops;
std::array<F32,AeloTrioHum::Most> gains{};

bool wanted()
{
    const auto* setting=AurexaThemeClicks::soundSwitch(theme);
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
    if(!bytes || bytes>16*1024*1024 || bytes%2)return {};
    auto out=std::make_shared<Samples>(bytes/2);
    if(!file.read(reinterpret_cast<char*>(out->data()),bytes))return {};
    return out;
}
void load()
{
    if(loops || loading || missing)return;
    auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
    if(!main || !worker)return;
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,"aurexa_audio",theme+"_loops.wav");
    loading=true;
    if(!main->postTo(worker,[path]{return read(path);},[want=theme](const std::shared_ptr<const Samples>& got)
    {
        loading=false;
        if(want!=theme)return; // another theme by now
        missing=!got;
        loops=got;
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

void AeloTrioHum::stop()
{
    hush();
    loops.reset();
    theme.clear();
    missing=false;
}

void AeloTrioHum::play(const char* name,S32 parts,const F32* want)
{
    if(theme!=name){stop();theme=name;}
    parts=llclamp(parts,1,Most);
#ifdef LL_OPENAL
    auto* audio=player();
    if(!audio)return;
    if(!wanted()){hush();return;}
    F32 most=0.f;
    for(S32 i=0;i<parts;++i)most=llmax(most,want[i]);
    if(!sounding)
    {
        if(most<=0.f)return;
        load();
        if(!loops || S32(loops->size())%parts || !audio->startLoops(loops->data(),S32(loops->size())/parts,parts,Rate))return;
        sounding=true;
    }
    // It comes and goes like weather. When the window is left it steps back at once.
    const F32 dt=llclamp(LLFrameTimer::getFrameDeltaTimeF32(),0.f,.1f);
    const bool here=gFocusMgr.getAppHasFocus();
    const F32 ease=1.f-std::exp(-(here?.8f:9.f)*dt);
    F32 heard=0.f;
    for(S32 i=0;i<parts;++i)
    {
        gains[i]+=((here?llclamp(want[i],0.f,1.f)*Level:0.f)-gains[i])*ease;
        heard=llmax(heard,gains[i]);
        audio->setLoopGain(i,gains[i]);
    }
    if(most<=0.f && heard<.0004f)hush();
#endif
}
