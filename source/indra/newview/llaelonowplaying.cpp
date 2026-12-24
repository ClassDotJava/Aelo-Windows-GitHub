/** What a music app on this computer is playing: Spotify, Apple Music and the
 * other music apps named in llaeloactivityrules.h. Read from the operating
 * system, with no account and no sign-in. Nothing is sent from here: sharing
 * is the Activity window's business.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelonowplaying.h"
#include "llaelomediareader.h"
#include "llagent.h"
#include "llapp.h"
#include "llbutton.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

namespace
{
// The reader has a thread of its own, which the viewer never waits for:
// quitting does not stop to hear from a music app.
struct Shared
{
    std::mutex lock;
    AeloMediaReader::Reading reading;
    std::chrono::steady_clock::time_point at{};
    U64 serial = 0;
    std::atomic<bool> wanted{false}, running{false};
};
std::shared_ptr<Shared> shared()
{
    static const auto state = std::make_shared<Shared>();
    return state;
}
AeloMediaReader::Reading current;
F64 currentAt = 0., nextLook = 0.;
U64 seenSerial = 0;
bool wasOn = false;

bool wanted()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloSpotifyNowPlaying", false);
    return on && !LLApp::isExiting();
}

void work(std::shared_ptr<Shared> state)
{
    {
        AeloMediaReader::Reader reader;
        while (state->wanted)
        {
            auto result = reader.read();
            {
                std::lock_guard<std::mutex> guard(state->lock);
                state->reading = std::move(result);
                state->at = std::chrono::steady_clock::now();
                ++state->serial;
            }
            for (int i = 0; i < 20 && state->wanted; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    state->running = false;
}
}

void AeloMusic::update()
{
    const auto state = shared();
    const bool on = wanted();
    state->wanted = on;
    if (!on)
    {
        if (wasOn) current = AeloMediaReader::Reading();
        wasOn = false;
        return;
    }
    if (!wasOn)
    {
        // What was read before it was switched off is not shown again.
        std::lock_guard<std::mutex> guard(state->lock);
        state->reading = AeloMediaReader::Reading();
        seenSerial = ++state->serial;
        wasOn = true;
    }
    if (!state->running.exchange(true))
    {
        try { std::thread(work, state).detach(); }
        catch (...) { state->running = false; }
    }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < nextLook) return;
    nextLook = now + .25;
    std::lock_guard<std::mutex> guard(state->lock);
    if (state->serial == seenSerial) return;
    seenSerial = state->serial;
    current = state->reading;
    currentAt = now - std::chrono::duration<F64>(std::chrono::steady_clock::now() - state->at).count();
}

const AeloActivity::Song& AeloMusic::song()
{
    static const AeloActivity::Song none;
    return wanted() ? current.song : none;
}

F64 AeloMusic::songAge()
{
    const F64 age = F64(LLFrameTimer::getElapsedSeconds()) - currentAt;
    return age > 0. ? age : 0.;
}

std::string AeloMusic::note()
{
    if (!wanted()) return "Off.";
    return current.note.empty() ? std::string("Looking for your music app\xE2\x80\xA6") : current.note;
}

LLSD AeloMusic::metadata()
{
    LLSD data = LLSD::emptyMap();
    const auto& playing = song();
    if (!playing) return data;
    data["title"] = playing.title;
    data["artist"] = playing.artist;
    return data;
}

bool LLFloaterAeloNowPlaying::postBuild()
{
    getChild<LLButton>("sharing")->setCommitCallback([](LLUICtrl*, const LLSD&)
        { LLFloaterReg::showInstance("rp_activity", LLSD(gAgent.getID())); });
    return LLFloater::postBuild();
}

void LLFloaterAeloNowPlaying::draw()
{
    const bool on = wanted();
    const auto& playing = AeloMusic::song();
    const auto set = [this](const char* name, const std::string& text)
    {
        auto* box = getChild<LLTextBox>(name);
        if (box->getText() != text) box->setText(text);
    };
    std::string app = playing.app;
    LLStringUtil::toUpper(app);
    set("brand", app.empty() ? std::string("NOW PLAYING") : (playing.playing ? "PLAYING ON " : "PAUSED ON ") + app);
    set("song", !on ? std::string("Your music, here.") : playing.title.empty() ? std::string("Nothing playing") : playing.title);
    set("artist", on ? playing.artist : std::string());
    set("status", on ? AeloMusic::note() : std::string("Off. Switch it on below to read your music app."));
    LLFloater::draw();
}
