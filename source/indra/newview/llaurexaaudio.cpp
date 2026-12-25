/** Local Aelo audio. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexaaudio.h"
#include "llaelomonolustre.h"
#include "llaurexasound.h"
#include "llaurexathemeclicks.h"
#include "llui.h"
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
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
const LLUUID clickID("e7219c1a-2abb-4c4b-b9ed-11e1f125d19c");
const LLUUID musicID("f3e277a8-8bd8-47f4-a7bf-33ec5aecc99f");
const LLUUID sourceID("39a1037f-c3e6-469b-b3e9-a9f747cc9271");
LLUUID readyTrack,requestedTrack;bool preparing=false;F64 retryAt=0.;
struct HudCue
{
    const char* key;
    int index;
    const char* id;
    const char* file;
};
constexpr auto traceCues = std::to_array<HudCue>({
#include "llaelotracesounds.inc"
});
constexpr auto riftCues = std::to_array<HudCue>({
#include "llaeloriftsounds.inc"
});
constexpr auto cardCues = std::to_array<HudCue>({
#include "llaelowildcardsounds.inc"
});
constexpr auto graffitiCues = std::to_array<HudCue>({
#include "llaelograffitisounds.inc"
});
constexpr auto switchboardCues = std::to_array<HudCue>({
#include "llaeloswitchboardsounds.inc"
});
constexpr auto papercraftCues = std::to_array<HudCue>({
#include "llaelopapercraftsounds.inc"
});
constexpr auto ghostlightCues = std::to_array<HudCue>({
#include "llaeloghostlightsounds.inc"
});
constexpr auto typesetCues = std::to_array<HudCue>({
#include "llaelotypesetsounds.inc"
});
constexpr auto driftCues = std::to_array<HudCue>({
#include "llaelodriftsounds.inc"
});
constexpr auto murmurCues = std::to_array<HudCue>({
#include "llaelomurmursounds.inc"
});
constexpr auto thornCues = std::to_array<HudCue>({
#include "llaelothornsounds.inc"
});
constexpr auto vesperCues = std::to_array<HudCue>({
#include "llaelovespersounds.inc"
});
constexpr auto seamCues = std::to_array<HudCue>({
#include "llaeloseamsounds.inc"
});
constexpr auto voidCues = std::to_array<HudCue>({
#include "llaelovoidsounds.inc"
});
constexpr auto paradoxCues = std::to_array<HudCue>({
#include "llaeloparadoxsounds.inc"
});
constexpr auto frequencyCues = std::to_array<HudCue>({
#include "llaelofrequencysounds.inc"
});
constexpr auto chromaCues = std::to_array<HudCue>({
#include "llaelochromasounds.inc"
});
constexpr auto sidekickCues = std::to_array<HudCue>({
#include "llaelosidekicksounds.inc"
});
constexpr auto isolineCues = std::to_array<HudCue>({
#include "llaeloisolinesounds.inc"
});
constexpr auto meridianCues = std::to_array<HudCue>({
#include "llaelomeridiansounds.inc"
});

// Decode-ready files are staged by the worker once per bank, never during
// pointer motion. Only the main loop touches audio engine records.
template<const auto& Sounds>
struct CueBank
{
    std::array<bool, Sounds.size()> ready{};
    bool loading = false;
    F64 next = 0.;
    void prepare();
};
CueBank<AeloAppearance::sounds> modernAudio;
CueBank<traceCues> traceAudio;
CueBank<riftCues> riftAudio;
CueBank<cardCues> cardAudio;
CueBank<graffitiCues> graffitiAudio;
CueBank<switchboardCues> switchboardAudio;
CueBank<papercraftCues> papercraftAudio;
CueBank<ghostlightCues> ghostlightAudio;
CueBank<typesetCues> typesetAudio;
CueBank<driftCues> driftAudio;
CueBank<murmurCues> murmurAudio;
CueBank<thornCues> thornAudio;
CueBank<vesperCues> vesperAudio;
CueBank<seamCues> seamAudio;
CueBank<voidCues> voidAudio;
CueBank<paradoxCues> paradoxAudio;
CueBank<frequencyCues> frequencyAudio;
CueBank<chromaCues> chromaAudio;
CueBank<sidekickCues> sidekickAudio;
CueBank<isolineCues> isolineAudio;
CueBank<meridianCues> meridianAudio;
bool isIsoline(std::string_view theme) { return theme == "isoline" || theme == "isoline_dark"; }

template<const auto& Sounds>
void CueBank<Sounds>::prepare()
{
    if (loading || LLFrameTimer::getTotalSeconds() < next ||
        std::all_of(ready.begin(), ready.end(), [](bool value) { return value; })) return;
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    std::array<std::pair<std::string, std::string>, Sounds.size()> paths;
    for (size_t i = 0; i < paths.size(); ++i)
    {
        const auto& sound = Sounds[i];
        paths[i] = {gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "aurexa_audio", sound.file),
            gDirUtilp->getExpandedFilename(LL_PATH_CACHE, std::string(sound.id) + ".dsf")};
    }
    loading = true;
    next = LLFrameTimer::getTotalSeconds() + 5.;
    if (!main->postTo(worker, [paths]()
    {
        std::array<bool, Sounds.size()> installed{};
        for (size_t i = 0; i < installed.size(); ++i)
            installed[i] = LLFile::isfile(paths[i].second) || LLFile::copy(paths[i].first, paths[i].second);
        return installed;
    }, [this](const auto& installed)
    {
        loading = false;
        if (!gAudiop) return;
        for (size_t i = 0; i < installed.size(); ++i)
        {
            if (!installed[i]) continue;
            auto* data = gAudiop->getAudioData(LLUUID(Sounds[i].id));
            data->setHasLocalData(true);
            data->setHasDecodedData(true);
            data->setHasCompletedDecode(true);
            ready[i] = true;
        }
    })) loading = false;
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
        if (id == LLUUID(AeloAppearance::sounds[i].id)) return modernAudio.ready[i];
    // Parse bundled UUIDs once; this runs for every UI sound, including rapid clicks.
    static const auto bundledIds = [] {
        std::array<LLUUID, AurexaThemeClicks::sounds.size()> ids;
        for (size_t i = 0; i < ids.size(); ++i)
            ids[i] = LLUUID(AurexaThemeClicks::sounds[i].playback);
        return ids;
    }();
    for (size_t i = 0; i < bundledIds.size(); ++i)
    {
        if (id != bundledIds[i]) continue;
        const auto& sound = AurexaThemeClicks::sounds[i];
        // The inherited MONO click follows its live synthesis controls. Keep
        // the fixed recording for explicit picker choices in all themes.
        if (std::string_view(sound.theme) == "mono" && AurexaGlass::premiumStyle() == "mono" &&
            gSavedSettings.getBOOL("AurexaThemeClicks") && gSavedSettings.getString("AurexaSoundButtons").empty())
        {
            AeloMono::cue(AeloMono::Tap);
            return false;
        }
        return install(id, sound.file);
    }
    return id != clickID || install(clickID, "soft-pop.wav");
}
namespace
{
bool useHudCues()
{
    return gSavedSettings.getBOOL("AurexaThemeClicks") && gSavedSettings.getString("AurexaSoundButtons").empty();
}

// A theme often opens before its recordings have reached the sound cache.
// Its opening cue then plays when they arrive, as long as that is soon.
struct { std::string theme; F64 until = 0.; } opening;

template<const auto& Sounds>
void playHudCue(const CueBank<Sounds>& bank, std::string_view theme, std::string_view cue, int index)
{
    const auto* setting = AurexaThemeClicks::soundSwitch(theme);
    if (!gAudiop || !setting || !useHudCues() || (!gSavedSettings.getBOOL(setting) && cue != "off") ||
        !gFocusMgr.getAppHasFocus() || !gViewerWindow || !gViewerWindow->getActive() ||
        gSavedSettings.getBOOL("MuteAudio") || gSavedSettings.getBOOL("MuteUI") ||
        unit(gSavedSettings.getF32("AudioLevelMaster")) <= 0.f ||
        unit(gSavedSettings.getF32("AudioLevelUI")) <= 0.f) return;
    if (cue == "send" && !gSavedSettings.getString("AurexaSoundChat").empty()) return;
    const auto callback = LLUI::getInstance()->mAudioCallback;
    if (!callback) return;
    // Every tool a theme has speaks with its own voice.
    constexpr int last = std::max_element(Sounds.begin(), Sounds.end(), [](const auto& a, const auto& b) { return a.index < b.index; })->index;
    // Other cues have one recording each, unless the theme gives them more.
    const bool own = std::any_of(Sounds.begin(), Sounds.end(), [&](const auto& s) { return cue == s.key && index == s.index; });
    index = cue == "select" ? llclamp(index, 0, last) : own ? index : 0;
    for (size_t i = 0; i < Sounds.size(); ++i)
    {
        const auto& sound = Sounds[i];
        if (cue != sound.key || index != sound.index) continue;
        if (cue == "arrive" && !bank.ready[i])
        {
            opening = {std::string(theme), LLFrameTimer::getElapsedSeconds() + 1.5};
            return;
        }
        // The HUD reserves the gesture on press and resolves on
        // release. A normal chat send button may already have clicked.
        if (!AurexaSound::claimClick() && cue == "send") return;
        if (!bank.ready[i]) return;
        static F64 nextSelection = 0.;
        static std::array<F64, Sounds.size()> nextCue{};
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (now < nextCue[i] || (cue == "select" && now < nextSelection)) return;
        if (cue == "select") nextSelection = now + (last > 7 ? .12 : .055); // a whole cast has longer voices
        const F64 interval = (cue == "travel" || cue == "shuffle") ? .46 :
                             ((theme == "murmur" || theme == "thorn" || theme == "vesper" || theme == "seam" || theme == "void" || theme == "paradox" ||
                               theme == "frequency" || theme == "chroma" || theme == "sidekick" || theme == "meridian" || isIsoline(theme)) &&
                              cue == "focus") ? .19 : .085;
        nextCue[i] = now + interval;
        callback(LLUUID(sound.id));
        return;
    }
}
}

void AurexaAudio::reserveTraceClick()
{
    if (AurexaGlass::premiumStyle() == "trace" && useHudCues()) AurexaSound::claimClick();
}

void AurexaAudio::playTrace(std::string_view cue, int index)
{
    if (AurexaGlass::premiumStyle() == "trace") playHudCue(traceAudio, "trace", cue, index);
}

void AurexaAudio::reserveSignatureClick()
{
    const auto theme = AurexaGlass::premiumStyle();
    if ((theme == "rift" || theme == "wildcard" ||
         theme == "graffiti" || theme == "switchboard" || theme == "papercraft" || theme == "ghostlight" ||
         theme == "murmur" || theme == "thorn" || theme == "vesper" || theme == "seam" || theme == "void" || theme == "paradox" ||
         theme == "typeset" || theme == "drift" || theme == "frequency" || theme == "mono" || theme == "chroma" || theme == "sidekick" ||
         theme == "meridian") && useHudCues()) AurexaSound::claimClick();
}

void AurexaAudio::playSignature(std::string_view cue, int index)
{
    const auto theme = AurexaGlass::premiumStyle();
    if (theme == "rift") playHudCue(riftAudio, theme, cue, index);
    else if (theme == "wildcard") playHudCue(cardAudio, theme, cue, index);
    else if (theme == "graffiti") playHudCue(graffitiAudio, theme, cue, index);
    else if (theme == "switchboard") playHudCue(switchboardAudio, theme, cue, index);
    else if (theme == "papercraft") playHudCue(papercraftAudio, theme, cue, index);
    else if (theme == "ghostlight") playHudCue(ghostlightAudio, theme, cue, index);
    else if (theme == "typeset") playHudCue(typesetAudio, theme, cue, index);
    else if (theme == "drift") playHudCue(driftAudio, theme, cue, index);
    else if (theme == "murmur") playHudCue(murmurAudio, theme, cue, index);
    else if (theme == "thorn") playHudCue(thornAudio, theme, cue, index);
    else if (theme == "vesper") playHudCue(vesperAudio, theme, cue, index);
    else if (theme == "seam") playHudCue(seamAudio, theme, cue, index);
    else if (theme == "void") playHudCue(voidAudio, theme, cue, index);
    else if (theme == "paradox") playHudCue(paradoxAudio, theme, cue, index);
    else if (theme == "frequency") playHudCue(frequencyAudio, theme, cue, index);
    else if (theme == "mono")
    {
        static constexpr std::pair<std::string_view, S32> cues[] = {
            {"snap", AeloMono::Shutter}, {"shutter", AeloMono::Shutter}, {"send", AeloMono::Send},
            {"select", AeloMono::Adjust}, {"focus", AeloMono::Hover}, {"open", AeloMono::Open},
            {"wake", AeloMono::Open}, {"close", AeloMono::Close}, {"arrive", AeloMono::Arrive},
            {"on", AeloMono::On}, {"off", AeloMono::Off}};
        S32 note = AeloMono::Tap;
        for (const auto& [name, index_] : cues) if (name == cue) note = index_;
        AeloMono::cue(note);
    }
    else if (theme == "chroma") playHudCue(chromaAudio, theme, cue, index);
    else if (theme == "sidekick") playHudCue(sidekickAudio, theme, cue, index);
    else if (theme == "meridian") playHudCue(meridianAudio, theme, cue, index);
    else if (isIsoline(theme)) playHudCue(isolineAudio, theme, cue, index);
}

void AurexaAudio::updateLogin()
{
    if (!gAudiop) return;
    if (AeloAppearance::enabled()) modernAudio.prepare();
    const auto theme = AurexaGlass::premiumStyle();
    if (theme == "trace" && gSavedSettings.getBOOL("AeloTraceSounds")) traceAudio.prepare();
    else if (theme == "rift" && gSavedSettings.getBOOL("AeloRiftSounds")) riftAudio.prepare();
    else if (theme == "wildcard" && gSavedSettings.getBOOL("AeloWildCardSounds")) cardAudio.prepare();
    else if (theme == "graffiti" && gSavedSettings.getBOOL("AeloGraffitiSounds")) graffitiAudio.prepare();
    else if (theme == "switchboard" && gSavedSettings.getBOOL("AeloSwitchboardSounds")) switchboardAudio.prepare();
    else if (theme == "papercraft" && gSavedSettings.getBOOL("AeloPapercraftSounds")) papercraftAudio.prepare();
    else if (theme == "ghostlight" && gSavedSettings.getBOOL("AeloGhostlightSounds")) ghostlightAudio.prepare();
    else if (theme == "typeset" && gSavedSettings.getBOOL("AeloTypesetSounds")) typesetAudio.prepare();
    else if (theme == "drift" && gSavedSettings.getBOOL("AeloDriftSounds")) driftAudio.prepare();
    else if (theme == "murmur" && gSavedSettings.getBOOL("AeloMurmurSounds")) murmurAudio.prepare();
    else if (theme == "thorn" && gSavedSettings.getBOOL("AeloThornSounds")) thornAudio.prepare();
    else if (theme == "vesper" && gSavedSettings.getBOOL("AeloVesperSounds")) vesperAudio.prepare();
    else if (theme == "seam" && gSavedSettings.getBOOL("AeloSeamSounds")) seamAudio.prepare();
    else if (theme == "void" && gSavedSettings.getBOOL("AeloVoidSounds")) voidAudio.prepare();
    else if (theme == "paradox" && gSavedSettings.getBOOL("AeloParadoxSounds")) paradoxAudio.prepare();
    else if (theme == "frequency" && gSavedSettings.getBOOL("AeloFrequencySounds")) frequencyAudio.prepare();
    else if (theme == "chroma" && gSavedSettings.getBOOL("AeloChromaSounds")) chromaAudio.prepare();
    else if (theme == "sidekick" && gSavedSettings.getBOOL("AeloSidekickSounds")) sidekickAudio.prepare();
    else if (theme == "meridian" && gSavedSettings.getBOOL("AeloMeridianSounds")) meridianAudio.prepare();
    else if (isIsoline(theme) && gSavedSettings.getBOOL("AeloIsolineSounds")) isolineAudio.prepare();
    if (opening.until > 0.)
    {
        const F64 until = std::exchange(opening.until, 0.);
        if (opening.theme == theme && LLFrameTimer::getElapsedSeconds() < until)
        {
            playSignature("arrive");
            if (opening.until > 0.) opening.until = until; // not here yet
        }
    }
    const bool login = LLStartUp::getStartupState() == STATE_LOGIN_WAIT;
    auto* source = gAudiop->findAudioSource(sourceID);
    const bool muted = gSavedSettings.getBOOL("MuteAudio") || gSavedSettings.getBOOL("MuteMusic") ||
        (gSavedSettings.getBOOL("MuteWhenMinimized") && gViewerWindow && !gViewerWindow->getActive());
    const auto manifest = login ? AurexaLoginAnimation::audio() : LLSD();
    // Palette manifests load on a worker. Wait for the selected collection's
    // track to arrive before starting audio on the login screen.
    const bool waitingForTheme = login && !manifest.isMap() && !theme.empty();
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
