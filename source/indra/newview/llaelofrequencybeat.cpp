/** Frequency transport and music envelope. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelofrequencybeat.h"
#include "llaudioengine.h"
#include "lldir.h"
#include "llfile.h"
#include "llviewercontrol.h"
#include "llviewermedia_streamingaudio.h"

#include <algorithm>
#include <cmath>
#include <cstring>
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
constexpr S32 rate = 27000, frames = 240000, hop = rate / 100, framesPerBeat = frames / 16;
std::array<F32, (frames + hop - 1) / hop> envelope{};
bool running = false;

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
    pulse = level = bpm = 0.f;
    phase = -1.f;
    active = false;
}

// Only accept the exact bundled PCM asset. A short or incorrect file must
// never be interpreted at a different speed or allowed to size an allocation.
bool loadLoop(std::vector<S16>& stereo)
{
    const auto path = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "aurexa_audio", "frequency_velvet.wav");
    llifstream file(path, std::ios::binary);
    U8 h[44]{};
    if (!file.read(reinterpret_cast<char*>(h), sizeof(h))) return false;
    const auto word = [&h](int i) { return U32(h[i]) | (U32(h[i+1]) << 8); };
    const auto dword = [&word](int i) { return word(i) | (word(i+2) << 16); };
    if (std::memcmp(h, "RIFF", 4) || std::memcmp(h+8, "WAVEfmt ", 8) || dword(16) != 16 ||
        word(20) != 1 || word(22) != 2 || dword(24) != rate || word(32) != 4 || word(34) != 16 ||
        std::memcmp(h+36, "data", 4) || dword(40) != frames * 4) return false;
    stereo.resize(frames * 2);
    if (!file.read(reinterpret_cast<char*>(stereo.data()), frames * 4)) return false;
    for (S32 start = 0; start < frames; start += hop)
    {
        const S32 end = llmin(start + hop, frames);
        F32 sum = 0.f;
        for (S32 i = start * 2; i < end * 2; ++i)
        {
            const F32 s = F32(stereo[i]) / 32768.f;
            sum += s*s;
        }
        envelope[start / hop] = std::sqrt(sum / F32(2 * (end - start)));
    }
    return true;
}

void localSignal(S32 position, F32 volume)
{
    // Follow the OpenAL sample cursor even when the viewer drops frames.
    // The loop contains exactly sixteen beats at 108 BPM.
    const F32 scale = 10.f * std::sqrt(volume);
    for (S32 i = 0; i < S32(bins.size()); ++i)
    {
        const S32 frame = (frames + position + (i - S32(bins.size()/2)) * hop) % frames;
        bins[i] = llmin(1.f, scale * envelope[frame / hop]);
    }
    level = bins[bins.size()/2];
    pulse = std::exp(-6.f * F32(position % framesPerBeat) / framesPerBeat) * llmin(1.f, 2.f * std::sqrt(volume));
    bpm = F32(rate * 60) / framesPerBeat;
    phase = F32(position % framesPerBeat) / framesPerBeat;
    active = true;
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
}
#endif
}

bool play()
{
    if (!gAudiop || !gDirUtilp) return false;
    std::vector<S16> stereo;
    if (!loadLoop(stereo)) return false;
    stop();
    running = gAudiop->startLocalMusic(stereo.data(), frames, rate, gain());
    if (auto* plugin = player()) plugin->setLocalMusicPreview(running);
    return running;
}

bool playing() { return running; }

void update()
{
    if (!gAudiop) { stop(); return; }
    const F32 music = gain();
    const F32 volume = gAudiop->getMuted() ? 0.f : music * llclamp(gAudiop->getMasterGain(), 0.f, 1.f);
    if (running)
    {
        const S32 position = gAudiop->localMusicFrame(music);
        if (position < 0) { stop(); return; }
        if (volume > 0.f) localSignal(position % frames, volume);
        else silence();
        return;
    }
#if LL_WINDOWS
    liveSignal(volume);
#else
    silence();
#endif
}

void stop()
{
    if (running && gAudiop)
    {
        gAudiop->stopLocalMusic();
        if (auto* plugin = player()) plugin->setLocalMusicPreview(false);
    }
    running = false;
#if LL_WINDOWS
    parcel.source(0);
#endif
    silence();
}
}
