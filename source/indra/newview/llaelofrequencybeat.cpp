/** Frequency: the deck's own song in eight parts, and how loud any music is. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelofrequencybeat.h"
#include "llaudioengine.h"
#ifdef LL_OPENAL
#include "llaudioengine_openal.h"
#endif
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llviewercontrol.h"
#include "llviewermedia_streamingaudio.h"
#include "workqueue.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#if LL_WINDOWS
#include "llwin32headers.h"
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <chrono>
#include <mutex>
#include <system_error>
#include <thread>
#pragma comment(lib, "ole32.lib")
#endif

namespace AeloFrequencyBeat
{
namespace
{
// Every recording is brought to one rate and one length, so nothing can drift.
constexpr S32 rate = 32000, frames = 520678, hop = rate / 100, framesPerBeat = frames / 32;
enum Loop : S32 { Lift = Parts, Crackle, Rise, Under, Loops };
constexpr const char* names[Under] = {"drums", "pad", "choir", "vox", "arp", "bells", "hats", "bass", "lift", "crackle", "rise"};
struct Song
{
    std::vector<S16> samples; // one loop after another
    std::array<std::array<F32, (frames + hop - 1) / hop>, Parts> envelope{};
};
std::shared_ptr<const Song> song;
bool running = false, sounding = false, loading = false, missing = false, rising = false;
F64 begun = 0.;
S32 turns = 0, lastFrame = 0;
F32 pitch = 1.f;

LLStreamingAudio_MediaPlugins* player()
{
    return gAudiop ? dynamic_cast<LLStreamingAudio_MediaPlugins*>(gAudiop->getStreamingAudioImpl()) : nullptr;
}

F32 gain()
{
    static LLCachedControl<F32> music(gSavedSettings, "AudioLevelMusic");
    static LLCachedControl<bool> mute(gSavedSettings, "MuteMusic");
    return mute() ? 0.f : llclamp(music(), 0.f, 1.f);
}

void silence()
{
    bins.fill(0.f);
    parts.fill(0.f);
    pulse = level = bpm = 0.f;
    phase = -1.f;
    active = false;
}

// Only the mono recordings that come with the theme. A short or damaged file
// must never be allowed to size an allocation.
std::vector<S16> recording(const std::string& path, S32& from)
{
    llifstream file(path, std::ios::binary);
    U8 h[44]{};
    if (!file.read(reinterpret_cast<char*>(h), sizeof(h))) return {};
    const auto word = [&h](int i) { return U32(h[i]) | (U32(h[i+1]) << 8); };
    const auto dword = [&word](int i) { return word(i) | (word(i+2) << 16); };
    from = S32(dword(24));
    const U32 bytes = dword(40);
    if (std::memcmp(h, "RIFF", 4) || std::memcmp(h+8, "WAVEfmt ", 8) || dword(16) != 16 || word(20) != 1 || word(22) != 1 ||
        from < 8000 || from > 48000 || word(34) != 16 || std::memcmp(h+36, "data", 4) || bytes < 2000 || bytes > 4 * 1024 * 1024) return {};
    std::vector<S16> out(bytes / 2);
    if (!file.read(reinterpret_cast<char*>(out.data()), out.size() * 2)) return {};
    return out;
}

// The recording goes round, so there is no edge to be careful with.
void fit(const std::vector<S16>& in, S16* out, S32 length, S32 rounds)
{
    constexpr S32 taps = 24, steps = 256;
    static const auto table = []
    {
        std::array<std::array<F32, taps>, steps> t{};
        for (S32 s = 0; s < steps; ++s)
        {
            F32 sum = 0.f;
            for (S32 k = 0; k < taps; ++k)
            {
                const F32 x = F32(k - taps / 2 + 1) - F32(s) / steps, y = x * F_PI;
                sum += t[s][k] = (std::abs(x) < 1.e-4f ? 1.f : std::sin(y) / y) * (.5f + .5f * std::cos(y / (taps / 2)));
            }
            for (F32& v : t[s]) v /= sum;
        }
        return t;
    }();
    const S64 count = S64(in.size());
    const F64 step = F64(count) * rounds / length;
    for (S32 i = 0; i < length; ++i)
    {
        const F64 at = i * step;
        const S64 whole = S64(at);
        const auto& t = table[llmin(steps - 1, S32((at - F64(whole)) * steps))];
        F32 v = 0.f;
        for (S32 k = 0; k < taps; ++k) v += t[k] * in[size_t((whole + k - taps / 2 + 1 + count) % count)];
        out[i] = S16(llclamp(v, -32767.f, 32767.f));
    }
}

std::shared_ptr<const Song> read(const std::string& folder)
{
    auto made = std::make_shared<Song>();
    made->samples.assign(size_t(frames) * Loops, 0);
    for (S32 i = 0; i < Under; ++i)
    {
        S32 from = 0;
        const auto in = recording(folder + "frequency_song_" + names[i] + ".wav", from);
        if (in.empty()) return {};
        S16* out = made->samples.data() + size_t(frames) * i;
        // The crackle is a short loop and goes round four times; the rise plays once.
        if (i == Rise) fit(in, out, llmin(frames, S32(S64(in.size()) * rate / from)), 1);
        else fit(in, out, frames, i == Crackle ? 4 : 1);
        if (i >= Parts) continue;
        auto& loud = made->envelope[i];
        F32 top = 1.e-4f;
        for (S32 start = 0; start < frames; start += hop)
        {
            const S32 end = llmin(start + hop, frames);
            F32 sum = 0.f;
            for (S32 k = start; k < end; ++k) { const F32 v = F32(out[k]) / 32768.f; sum += v*v; }
            top = llmax(top, loud[start / hop] = std::sqrt(sum / F32(end - start)));
        }
        for (F32& v : loud) v /= top;
    }
    // What is left of the song behind a closed door: all of it, only the lowest notes.
    std::vector<F32> low(frames, 0.f);
    for (S32 i = 0; i < Parts; ++i) for (S32 k = 0; k < frames; ++k) low[k] += F32(made->samples[size_t(frames) * i + k]);
    const F32 ease = 1.f - std::exp(-F_TWO_PI * 260.f / rate);
    F32 a = 0.f, b = 0.f;
    // There and back again, so it stays in time; twice round each way, so it closes.
    for (S32 k = 0; k < 2 * frames; ++k) { F32& v = low[k % frames]; a += (v - a) * ease; if (k >= frames) v = a; }
    for (S32 k = 2 * frames; k-- > 0;) { F32& v = low[k % frames]; b += (v - b) * ease; if (k < frames) v = b; }
    S16* out = made->samples.data() + size_t(frames) * Under;
    for (S32 k = 0; k < frames; ++k) out[k] = S16(llclamp(low[k] * .8f, -32767.f, 32767.f));
    return made;
}

void load()
{
    if (song || loading || missing || !gDirUtilp) return;
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    const std::string folder = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "aurexa_audio") + gDirUtilp->getDirDelimiter();
    loading = true;
    if (!main->postTo(worker, [folder] { return read(folder); }, [](const std::shared_ptr<const Song>& got)
    {
        loading = false;
        missing = !got;
        if (missing) LL_WARNS("Audio") << "Frequency's song is incomplete" << LL_ENDL;
        if (running) song = got;
    })) loading = false;
}

#ifdef LL_OPENAL
LLAudioEngine_OpenAL* deck() { return dynamic_cast<LLAudioEngine_OpenAL*>(gAudiop); }
#endif

void hush()
{
#ifdef LL_OPENAL
    if (sounding) if (auto* audio = deck()) audio->stopLoops();
#endif
    sounding = rising = false;
    pitch = 1.f;
}

// Follow the cursor of the sound even when the viewer drops frames.
void localSignal(S32 position, F32 volume)
{
    const F32 heard = llmin(1.f, 2.f * std::sqrt(volume));
    for (S32 i = 0; i < S32(bins.size()); ++i)
    {
        const S32 frame = (frames + position + (i - S32(bins.size()/2)) * hop) % frames;
        F32 sum = 0.f;
        for (S32 p = 0; p < Parts; ++p) sum += song->envelope[p][frame / hop] * hand.gains[p];
        bins[i] = llmin(1.f, sum * .42f * heard);
    }
    for (S32 p = 0; p < Parts; ++p) parts[p] = song->envelope[p][position / hop] * hand.gains[p] * heard;
    level = bins[bins.size()/2];
    phase = F32(position % framesPerBeat) / framesPerBeat;
    pulse = std::exp(-6.f * phase) * heard * llclamp(hand.gains[Drums], 0.f, 1.f) * (1.f - hand.wind);
    bpm = 118.f;
    active = true;
}

// Music that comes in one piece has no parts. The blades take turns with it:
// the beat for the drums, its body for the bass, and what was just heard for the others.
void shareOut()
{
    static constexpr S32 back[Parts] = {0, 14, 22, 5, 9, 3, 0, 1};
    const S32 last = S32(bins.size()) - 1;
    for (S32 p = 0; p < Parts; ++p)
    {
        const F32 now = bins[last - back[p]], before = bins[llmax(0, last - back[p] - 4)];
        const F32 want = p == Drums ? pulse : p == Hats ? llmin(1.f, llmax(0.f, now - before) * 3.f) : p == Bass ? now * .5f + pulse * .5f : now * now;
        parts[p] = want * hand.gains[p];
    }
}

#if LL_WINDOWS
using Microsoft::WRL::ComPtr;

// The parcel player runs in a separate plugin. Query only its active output
// session's scalar level. No input device, loopback stream or raw audio.
ComPtr<IAudioMeterInformation> findMeter(DWORD pid)
{
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> sessions;
    int count = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(devices.GetAddressOf()))) ||
        FAILED(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, device.GetAddressOf())) ||
        FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
            reinterpret_cast<void**>(manager.GetAddressOf()))) ||
        FAILED(manager->GetSessionEnumerator(sessions.GetAddressOf())) ||
        FAILED(sessions->GetCount(&count))) return {};
    for (int i = 0; i < count; ++i)
    {
        ComPtr<IAudioSessionControl> session;
        ComPtr<IAudioSessionControl2> details;
        ComPtr<IAudioMeterInformation> meter;
        DWORD owner = 0;
        AudioSessionState state = AudioSessionStateInactive;
        if (SUCCEEDED(sessions->GetSession(i, session.GetAddressOf())) && SUCCEEDED(session.As(&details)) &&
            details->GetProcessId(&owner) == S_OK && owner == pid &&
            SUCCEEDED(details->GetState(&state)) && state == AudioSessionStateActive &&
            SUCCEEDED(details.As(&meter))) return meter;
    }
    return {};
}

// Run metering on a separate MTA so slow device discovery cannot stall
// drawing, and a 15 FPS scene still detects a short kick. Store only the
// rolling level history, never PCM or any device-wide signal.
struct Signal
{
    std::array<F32, 184> peaks{};
    size_t next = 0;
    F32 energy = 0.f, beat = 0.f, tempo = 0.f;
};

struct Detector
{
    Signal signal;
    std::array<F32, 400> history{};
    size_t index = 0, count = 0;
    F32 floorLevel = 0.f, elapsed = 1.f;

    // Distinguish a repeating beat from a single loud transient. Correlate
    // four seconds of onsets over the 65–182 BPM band, twice per second.
    F32 estimate() const
    {
        std::array<F32, 400> onset{};
        std::array<F32, 95> scores{};
        const auto at = [this](size_t i) { return history[(index + i) % history.size()]; };
        for (size_t i = 3; i + 1 < history.size(); ++i)
        {
            const F32 v = llmax(0.f, at(i) - llmax(at(i-1), llmax(at(i-2), at(i-3))));
            onset[i-1] += v * .25f;
            onset[i]   += v * .50f;
            onset[i+1] += v * .25f;
        }
        F32 total = 0.f;
        size_t best = 33;
        for (size_t lag = 32; lag <= 94; ++lag)
        {
            F32 a = 0.f, b = 0.f, c = 0.f;
            for (size_t i = 100; i < onset.size(); ++i)
            {
                const F32 u = onset[i], v = onset[i-lag];
                a += u*u; b += v*v; c += u*v;
            }
            scores[lag] = a*b > 1.e-8f ? c / std::sqrt(a*b) : 0.f;
            total += scores[lag];
            if (lag > 32 && lag < 94 && scores[lag] > scores[best]) best = lag;
        }
        if (scores[best] < .57f || scores[best] < .13f + total / 63.f) return 0.f;
        const F32 left = scores[best-1], right = scores[best+1];
        const F32 curve = 2.f * (2.f * scores[best] - left - right);
        const F32 offset = curve > 0.f ? llclamp((right - left)/curve, -.5f, .5f) : 0.f;
        return std::round(6000.f / (F32(best) + offset));
    }

    void sample(F32 peak, F32 delta)
    {
        elapsed += delta;
        signal.beat *= std::exp(-delta * 11.f);
        const F32 previous = signal.energy;
        signal.energy = llmax(peak, previous * std::exp(-delta * 13.f));
        floorLevel += (peak - floorLevel) * llmin(1.f, delta * 3.f);
        signal.peaks[signal.next] = peak;
        signal.next = (signal.next + 1) % signal.peaks.size();
        history[index] = peak;
        index = (index + 1) % history.size();
        count = std::min(count + 1, history.size());
        if (count == history.size() && index % 50 == 0) signal.tempo = estimate();
        if (elapsed > 1.f) signal.tempo = 0.f;
        const F32 hold = signal.tempo > 0.f ? 42.f / signal.tempo : .24f;
        if (elapsed < hold || peak < .006f || peak < floorLevel * 1.24f || peak < previous * 1.12f) return;
        signal.beat = 1.f;
        elapsed = 0.f;
    }
};

class ParcelMeter
{
    std::mutex mMutex;
    Signal mSignal;
    DWORD mPid = 0;
    std::jthread mThread;

    void listen(std::stop_token stop, DWORD pid)
    {
        if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return;
        using Clock = std::chrono::steady_clock;
        Detector detector;
        auto last = Clock::now(), retry = last, next = last;
        ComPtr<IAudioMeterInformation> meter;
        while (!stop.stop_requested())
        {
            const auto now = Clock::now();
            if (now >= retry)
            {
                // A stream can reconnect or move to a new default output.
                meter = findMeter(pid);
                retry = now + std::chrono::seconds(meter ? 5 : 1);
            }
            float value = 0.f;
            if (meter && FAILED(meter->GetPeakValue(&value))) { value = 0.f; meter.Reset(); }
            const auto stamp = Clock::now();
            if (stamp - last > std::chrono::milliseconds(80))
            {
                detector = {};
                next = stamp;
            }
            detector.sample(value, std::chrono::duration<F32>(stamp - last).count());
            last = stamp;
            {
                std::lock_guard lock(mMutex);
                mSignal = detector.signal;
            }
            next += std::chrono::milliseconds(10);
            std::this_thread::sleep_until(next);
        }
        meter.Reset();
        CoUninitialize();
    }

public:
    void source(DWORD pid)
    {
        if (pid == mPid) return;
        mThread = std::jthread{};
        mPid = pid;
        mSignal = {};
        if (pid)
        {
            try
            {
                mThread = std::jthread([this, pid](std::stop_token stop) { listen(stop, pid); });
            }
            catch (const std::system_error&)
            {
                // Do not retry a failed thread creation every frame. A new
                // player session or toggling the theme allows another try.
                LL_WARNS("Audio") << "Frequency output meter unavailable" << LL_ENDL;
            }
        }
    }

    Signal read()
    {
        std::lock_guard lock(mMutex);
        return mSignal;
    }
};

ParcelMeter parcel;

void liveSignal(F32 volume)
{
    int pid = 0;
    if (volume > 0.f && gAudiop->isInternetStreamPlaying() == LLAudioEngine::AUDIO_PLAYING)
    {
        if (auto* plugin = player())
            pid = plugin->aeloProcessID();
    }
    parcel.source(pid > 0 ? DWORD(pid) : 0);
    if (pid <= 0) { silence(); return; }
    const auto data = parcel.read();
    if (data.energy < .001f) { silence(); return; }
    F32 ceiling = .06f;
    for (const F32 peak : data.peaks) ceiling = llmax(ceiling, peak);
    for (size_t i = 0; i < bins.size(); ++i)
        bins[i] = data.peaks[(data.next + i) % data.peaks.size()] / ceiling;
    level = llmin(1.f, data.energy / ceiling);
    pulse = data.beat;
    bpm = data.tempo;
    phase = -1.f;
    active = true;
    shareOut();
}
#endif
}

bool play()
{
    if (!gAudiop || !gDirUtilp) return false;
    stop();
    running = true;
    missing = false;
    turns = lastFrame = 0;
    begun = LLFrameTimer::getElapsedSeconds();
    load();
    if (auto* plugin = player()) plugin->setLocalMusicPreview(true);
    return true;
}

bool playing() { return running; }

F32 where()
{
    if (!running) return 0.f;
    return sounding ? F32(turns) * Round + F32(lastFrame) / rate : F32(LLFrameTimer::getElapsedSeconds() - begun);
}

void again()
{
    turns = lastFrame = 0;
    begun = LLFrameTimer::getElapsedSeconds();
    pitch = 1.f;
    rising = false;
#ifdef LL_OPENAL
    if (sounding) if (auto* audio = deck()) { audio->setLoopPitch(1.f); audio->restartLoops(); }
#endif
}

void windUp()
{
    rising = true;
#ifdef LL_OPENAL
    if (sounding) if (auto* audio = deck()) audio->restartLoops(Rise);
#endif
}

void update()
{
    if (!gAudiop) { stop(); return; }
    const F32 music = gain();
    const F32 volume = gAudiop->getMuted() ? 0.f : music * llclamp(gAudiop->getMasterGain(), 0.f, 1.f);
    if (running)
    {
#ifdef LL_OPENAL
        auto* audio = deck();
        if (!audio || missing) { stop(); return; }
        if (!sounding)
        {
            load();
            if (!song) { silence(); return; }
            if (!audio->startLoops(song->samples.data(), frames, Loops, rate)) { stop(); return; }
            sounding = true;
            turns = lastFrame = 0;
            begun = LLFrameTimer::getElapsedSeconds();
        }
        const S32 position = audio->loopFrame();
        if (position < 0) { stop(); return; }
        if (position < lastFrame - frames / 2) ++turns;
        lastFrame = position;
        const F32 wind = llclamp(hand.wind, 0.f, 1.f), open = (1.f - wind) * (1.f - wind);
        if (const F32 want = 1.f - .22f * wind; std::abs(want - pitch) > .0005f) audio->setLoopPitch(pitch = want);
        F32 all = 0.f;
        for (S32 i = 0; i < Parts; ++i) { all += hand.gains[i]; audio->setLoopGain(i, music * hand.gains[i] * .8f * open, true); }
        audio->setLoopGain(Under, music * llmin(1.f, all / F32(Parts) * 1.2f) * (1.f - open), true);
        audio->setLoopGain(Lift, music * hand.lift * .8f * open, true);
        audio->setLoopGain(Crackle, music * hand.crackle, true);
        audio->setLoopGain(Rise, rising ? music * wind * .9f : 0.f, true);
        if (volume > 0.f) localSignal(position % frames, volume);
        else silence();
        return;
#else
        stop();
#endif
    }
#if LL_WINDOWS
    liveSignal(volume);
#else
    silence();
#endif
}

void stop()
{
    if (running)
    {
        hush();
        if (auto* plugin = player()) plugin->setLocalMusicPreview(false);
    }
    running = false;
    song.reset();
#if LL_WINDOWS
    parcel.source(0);
#endif
    silence();
}
}
