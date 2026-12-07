/** Local Aelo audio. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexaaudio.h"
#include "llaurexathemeclicks.h"
#include "llaurexaglass.h"
#include "llaurexaloginanimation.h"
#include "llaeloappearance.h"
#include "llfocusmgr.h"
#include "workqueue.h"
#include "llaudioengine.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llstartup.h"
#include "llframetimer.h"
#include "lldir.h"
#include "llfile.h"
#include <cmath>

namespace
{
const LLUUID clickID("e7219c1a-2abb-4c4b-b9ed-11e1f125d19c");
const LLUUID musicID("f3e277a8-8bd8-47f4-a7bf-33ec5aecc99f");
const LLUUID sourceID("39a1037f-c3e6-469b-b3e9-a9f747cc9271");
LLUUID readyTrack,requestedTrack;bool preparing=false;F64 retryAt=0.;
std::array<bool, AeloAppearance::sounds.size()> modernReady{};
bool modernPreparing = false;
F64 modernRetry = 0.;

void prepareModernAudio()
{
    if (!AeloAppearance::enabled() || modernPreparing || LLFrameTimer::getTotalSeconds() < modernRetry ||
        std::all_of(modernReady.begin(), modernReady.end(), [](bool ready) { return ready; })) return;
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    std::array<std::pair<std::string, std::string>, AeloAppearance::sounds.size()> paths;
    for (size_t i = 0; i < paths.size(); ++i)
    {
        const auto& sound = AeloAppearance::sounds[i];
        paths[i] = {gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "aurexa_audio", sound.file),
            gDirUtilp->getExpandedFilename(LL_PATH_CACHE, std::string(sound.id) + ".dsf")};
    }
    modernPreparing = true;
    modernRetry = LLFrameTimer::getTotalSeconds() + 5.;
    if (!main->postTo(worker, [paths]()
    {
        std::array<bool, AeloAppearance::sounds.size()> ready{};
        for (size_t i = 0; i < ready.size(); ++i)
            ready[i] = LLFile::isfile(paths[i].second) || LLFile::copy(paths[i].first, paths[i].second);
        return ready;
    }, [](const auto& ready)
    {
        modernPreparing = false;
        if (!gAudiop) return;
        for (size_t i = 0; i < ready.size(); ++i)
        {
            if (!ready[i]) continue;
            auto* data = gAudiop->getAudioData(LLUUID(AeloAppearance::sounds[i].id));
            data->setHasLocalData(true);
            data->setHasDecodedData(true);
            data->setHasCompletedDecode(true);
            modernReady[i] = true;
        }
    })) modernPreparing = false;
}
void prepareMusic(const LLUUID& id,const std::string& file)
{
    if(preparing || readyTrack==id || (requestedTrack==id && LLFrameTimer::getElapsedSeconds()<retryAt))return;
    auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");if(!main||!worker)return;
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_CACHE,id.asString()+".dsf");
    const auto bundled=gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,"aurexa_audio",file);
    preparing=true;requestedTrack=id;retryAt=LLFrameTimer::getElapsedSeconds()+5.;
    if(!main->postTo(worker,[path,bundled](){return LLFile::isfile(path)||LLFile::copy(bundled,path);},[id](bool ok){
        preparing=false;if(!ok||!gAudiop||requestedTrack!=id)return;
        auto* data=gAudiop->getAudioData(id);data->setHasLocalData(true);data->setHasDecodedData(true);data->setHasCompletedDecode(true);readyTrack=id;retryAt=0.;
    }))preparing=false;
}
F32 unit(F32 value) { return std::isfinite(value) ? llclamp(value, 0.f, 1.f) : 0.f; }
bool install(const LLUUID& id, const char* filename)
{
    if (!gAudiop) return false;
    // These UUIDs identify bundled, original WAVs; they are never grid assets.
    // The native audio decoder already consumes PCM WAVs with a .dsf suffix.
    const std::string path = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, id.asString() + ".dsf");
    const std::string bundled = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "aurexa_audio", filename);
    if (!gDirUtilp->fileExists(path) &&
        (!gDirUtilp->fileExists(bundled) || !LLFile::copy(bundled, path))) return false;
    // A data record can survive a user clearing the sound cache.
    auto* data = gAudiop->getAudioData(id);
    data->setHasLocalData(true);
    data->setHasDecodedData(true);
    data->setHasCompletedDecode(true);
    return true;
}
}
bool AurexaAudio::prepareClick(const LLUUID& id)
{
    for (size_t i = 0; i < AeloAppearance::sounds.size(); ++i)
        if (id == LLUUID(AeloAppearance::sounds[i].id)) return modernReady[i];
    // Parse bundled UUIDs once; this runs for every UI sound, including rapid clicks.
    static const auto bundledIds = [] {
        std::array<LLUUID, AurexaThemeClicks::sounds.size()> ids;
        for (size_t i = 0; i < ids.size(); ++i)
            ids[i] = LLUUID(AurexaThemeClicks::sounds[i].playback);
        return ids;
    }();
    for (size_t i = 0; i < bundledIds.size(); ++i)
        if (id == bundledIds[i]) return install(id, AurexaThemeClicks::sounds[i].file);
    return id != clickID || install(clickID, "soft-pop.wav");
}
void AurexaAudio::updateLogin()
{
    if (!gAudiop) return;
    prepareModernAudio();
    const bool login = LLStartUp::getStartupState() == STATE_LOGIN_WAIT;
    auto* source = gAudiop->findAudioSource(sourceID);
    const bool muted = gSavedSettings.getBOOL("MuteAudio") || gSavedSettings.getBOOL("MuteMusic") ||
        (gSavedSettings.getBOOL("MuteWhenMinimized") && gViewerWindow && !gViewerWindow->getActive());
    const auto manifest = login ? AurexaLoginAnimation::audio() : LLSD();
    // Palette manifests load on a worker. Wait for the selected collection's
    // track to arrive before starting audio on the login screen.
    const bool waitingForTheme = login && !manifest.isMap() && !AurexaGlass::premiumStyle().empty();
    const bool play = login && !waitingForTheme && !muted && gFocusMgr.getAppHasFocus() && gViewerWindow && gViewerWindow->getActive() && gSavedSettings.getBOOL("AurexaLoginMusic");
    const LLUUID track=manifest.isMap()?LLUUID(manifest["uuid"].asString()):musicID;
    const std::string file=manifest.isMap()?manifest["asset"].asString().substr(13):"aurexa-dawn.wav";
    static LLUUID playingTrack;
    if(source&&playingTrack!=track){gAudiop->cleanupAudioSource(source);source=nullptr;}
    const F32 target = play ? unit(gSavedSettings.getF32("AurexaLoginMusicVolume")) *
        unit(gSavedSettings.getF32("AudioLevelMusic")) * (manifest.isMap()?unit(F32(manifest["gain"].asReal())):1.f) : 0.f;
    // Drop immediately on login, mute or disable. No music leaks into the world.
    if (!play || target == 0.f)
    {
        if (source) gAudiop->cleanupAudioSource(source);
    }
    else
    {
        if(!source)prepareMusic(track,file);
        if (!source && readyTrack==track)
        {
                source = new LLAudioSource(sourceID, LLUUID::null, 0.f, LLAudioEngine::AUDIO_TYPE_NONE);
                source->setForcedPriority(true); // Listener-relative, no distance attenuation.
                source->setLoop(true);
                gAudiop->addAudioSource(source);
                source->play(track);playingTrack=track;
                readyTrack=LLUUID::null; // Check the cache again if playback is stopped and later resumed.
        }
        if (source)
        {
            const F32 step = llclamp(LLFrameTimer::getFrameDeltaTimeF32(), 0.f, .1f) * .30f;
            source->setGain(source->getGain() + llclamp(target - source->getGain(), -step, step));
        }
    }
    if (LLStartUp::getStartupState() < STATE_STARTED)
    {
        // Normal world audio updates do not run while idle_startup returns early.
        gAudiop->setMasterGain(unit(gSavedSettings.getF32("AudioLevelMaster")));
        gAudiop->setSecondaryGain(LLAudioEngine::AUDIO_TYPE_UI,
            gSavedSettings.getBOOL("MuteUI") ? 0.f : unit(gSavedSettings.getF32("AudioLevelUI")));
        gAudiop->setMuted(gSavedSettings.getBOOL("MuteAudio") ||
            (gSavedSettings.getBOOL("MuteWhenMinimized") && gViewerWindow && !gViewerWindow->getActive()));
        gAudiop->idle();
    }
}
