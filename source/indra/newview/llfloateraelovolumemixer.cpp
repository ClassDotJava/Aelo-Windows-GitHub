// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llfloateraelovolumemixer.h"

#include "llaudioengine.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "llframetimer.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llvieweraudio.h"
#include "llviewermedia.h"
#include "lluri.h"

namespace
{
// A stream address reads better as its host: "radio.example.com".
std::string streamName(const std::string& url)
{
    if (url.empty()) return std::string();
    const LLURI uri(url);
    const std::string host = uri.hostName();
    return host.empty() ? url.substr(0, 60) : host;
}
}

bool LLFloaterAeloVolumeMixer::musicPlaying()
{
    return gAudiop && gAudiop->isInternetStreamPlaying() == LLAudioEngine::AUDIO_PLAYING;
}

void LLFloaterAeloVolumeMixer::playMusic()
{
    // Played on purpose: keep it playing as you move between parcels.
    gSavedSettings.setBOOL("AurexaMusicStopped", false);
    if (!gAudiop) return;
    gSavedSettings.setBOOL("MuteMusic", false);
    if (!gSavedSettings.getBOOL("AudioStreamingMusic")) gSavedSettings.setBOOL("AudioStreamingMusic", true);
    // The nearby-media panel remembers an earlier "stop" and would keep new
    // parcels silent; it re-reads this setting only when it changes.
    gSavedSettings.setBOOL("MediaTentativeAutoPlay", true);
    gSavedSettings.setS32("ParcelMediaAutoPlayEnable", 0);
    gSavedSettings.setS32("ParcelMediaAutoPlayEnable", 1);
    if (gAudiop->isInternetStreamPlaying() == LLAudioEngine::AUDIO_PAUSED)
        gAudiop->pauseInternetStream(false);
    else
        LLViewerAudio::getInstance()->startInternetStreamWithAutoFade(LLViewerMedia::getInstance()->getParcelAudioURL());
}

void LLFloaterAeloVolumeMixer::stopMusic()
{
    // Stopped on purpose: stays off until you press play again.
    gSavedSettings.setBOOL("AurexaMusicStopped", true);
    if (gAudiop) LLViewerAudio::getInstance()->stopInternetStreamWithAutoFade();
}

bool LLFloaterAeloVolumeMixer::postBuild()
{
    getChild<LLButton>("music_toggle")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (musicPlaying()) stopMusic();
        else playMusic();
        mNextRefresh = 0.;
    });
    getChild<LLButton>("media_toggle")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        auto* media = LLViewerMedia::getInstance();
        media->setAllMediaPaused(media->isAnyMediaPlaying());
        mNextRefresh = 0.;
    });
    auto* mode = getChild<LLComboBox>("music_mode");
    mode->setValue(gSavedSettings.getString("AurexaMusicMode"));
    mode->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        const std::string value = control->getValue().asString();
        gSavedSettings.setString("AurexaMusicMode", value);
        // Choosing to hear parcel music starts this parcel's straight away.
        if (value == "auto" && !musicPlaying() && LLViewerMedia::getInstance()->hasParcelAudio()) playMusic();
        mNextRefresh = 0.;
    });
    refresh();
    return true;
}

void LLFloaterAeloVolumeMixer::refresh()
{
    auto* media = LLViewerMedia::getInstance();
    const bool hasMusic = media->hasParcelAudio(), playing = musicPlaying();
    const std::string url = playing && gAudiop ? gAudiop->getInternetStreamURL() : media->getParcelAudioURL();
    std::string status;
    if (!hasMusic && !playing) status = "This parcel has no music stream.";
    else if (playing) status = "Playing \xC2\xB7 " + streamName(url);
    else if (gSavedSettings.getBOOL("MuteMusic") || gSavedSettings.getBOOL("MuteAudio")) status = "Muted \xC2\xB7 " + streamName(url);
    else status = "Stopped \xC2\xB7 " + streamName(url);
    getChild<LLTextBox>("music_status")->setText(status);
    auto* music = getChild<LLButton>("music_toggle");
    music->setLabel(playing ? std::string("Stop music") : std::string("Play music"));
    music->setEnabled(playing || hasMusic);
    auto* mediaButton = getChild<LLButton>("media_toggle");
    mediaButton->setLabel(media->isAnyMediaPlaying() ? std::string("Pause all media") : std::string("Play all media"));
    mediaButton->setEnabled(media->isAnyMediaShowing() || media->isAnyMediaPlaying());
    auto* mode = getChild<LLComboBox>("music_mode");
    if (!mode->hasFocus() && mode->getValue().asString() != gSavedSettings.getString("AurexaMusicMode"))
        mode->setValue(gSavedSettings.getString("AurexaMusicMode"));
}

void LLFloaterAeloVolumeMixer::draw()
{
    // The stream can start, stop or change parcels at any time.
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now >= mNextRefresh)
    {
        mNextRefresh = now + .5;
        refresh();
    }
    LLFloater::draw();
}
