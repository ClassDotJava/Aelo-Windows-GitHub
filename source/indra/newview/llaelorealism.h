/** Scene timing and adaptive quality for Cinematic Graphics. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace AeloRealism
{
enum class Pass { Frame, Shadows, Lighting, Post, Count };
inline constexpr std::size_t passCount = std::size_t(Pass::Count);
inline constexpr int maxStep = 3;
inline constexpr unsigned reflections = 1u << 0;
inline constexpr unsigned shadows = 1u << 1;
inline constexpr unsigned occlusion = 1u << 2;
inline constexpr unsigned allEffects = reflections | shadows | occlusion;

struct Timings
{
    std::array<float, passCount> gpuMs{};
    float cpuMs = 0.f;
    int qualityStep = 0;
    bool available = false;
    bool paused = false;
    double sampledAt = -1.;
};

struct Pressure
{
    float frameMs = 0.f;
    unsigned samples = 0;
    bool overloaded = false;
};

class Governor
{
public:
    void reset(double now)
    {
        step = 0;
        resetSamples(now);
        nextChange = now;
    }

    void resetSamples(double now)
    {
        sampleCount = nextSample = overBudget = underBudget = 0;
        until = now + 2.;
    }

    void observeFrame(float wallMs, unsigned target)
    {
        if (!std::isfinite(wallMs) || wallMs <= 0.f || wallMs > 2000.f) return;
        frame.frameMs = frame.samples ? frame.frameMs * .9f + wallMs * .1f : wallMs;
        frame.samples = std::min(frame.samples + 1, 1000u);
        frame.overloaded = frame.samples >= 8 && frame.frameMs > 1080.f / std::clamp(target, 24u, 240u);
    }
    Pressure pressure() const { return frame; }
    void resetPressure() { frame = {}; }

    int update(double now, float gpu, float cpu, unsigned target, unsigned effects = allEffects, bool deferIncrease = false)
    {
        if (!std::isfinite(gpu) || !std::isfinite(cpu) || gpu <= 0.f || cpu < 0.f) return step;
        const float budget = 1000.f / std::clamp(target, 24u, 240u);
        gpuSamples[nextSample] = gpu;
        cpuSamples[nextSample] = cpu;
        nextSample = (nextSample + 1) % gpuSamples.size();
        sampleCount = std::min(sampleCount + 1, gpuSamples.size());
        if (now < until) return step;

        if (sampleCount >= 8)
        {
            const auto rank = (sampleCount - 1) * 9 / 10;
            const auto gpu90 = percentile(gpuSamples, sampleCount, rank);
            const auto cpu90 = percentile(cpuSamples, sampleCount, rank);
            overBudget = gpu90 > budget * 1.04f && cpu90 < gpu90 * .9f ? overBudget + 1 : 0;
            underBudget = gpu90 < budget * .80f && cpu90 < budget * .80f ? underBudget + 1 : 0;
            int candidate = step;
            if (overBudget >= 3 && !deferIncrease)
            {
                for (int next = step + 1; next <= maxStep; ++next)
                    if (effects & (1u << (next - 1))) { candidate = next; break; }
            }
            else if (underBudget >= 6 && step > 0)
            {
                candidate = step - 1;
                while (candidate > 0 && !(effects & (1u << (candidate - 1)))) --candidate;
            }
            if (now >= nextChange && candidate != step)
            {
                step = candidate;
                nextChange = now + 5.;
                overBudget = underBudget = 0;
            }
        }
        else overBudget = underBudget = 0;
        nextSample = sampleCount = 0;
        until = now + 2.;
        return step;
    }

private:
    static float percentile(std::array<float, 256>& samples, std::size_t count, std::size_t rank)
    {
        std::nth_element(samples.begin(), samples.begin() + rank, samples.begin() + count);
        return samples[rank];
    }
    std::array<float, 256> gpuSamples{}, cpuSamples{};
    std::size_t sampleCount = 0, nextSample = 0;
    int step = 0, overBudget = 0, underBudget = 0;
    double until = 0., nextChange = 0.;
    Pressure frame;
};

// Context lifetime is owned by LLPipeline. Frame and pass scopes are used only
// in the main world render and timestamp reads occur after availability checks.
class Frame
{
public:
    explicit Frame(bool eligible);
    ~Frame();
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
private:
    bool mOwner = false;
};

class Scope
{
public:
    explicit Scope(Pass pass);
    ~Scope();
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
private:
    Pass mPass;
    bool mActive = false;
};

Timings currentTimings();
Pressure pressure();
void observeFrame(double now, float wallMs, unsigned target);
void resetPressure();
int activeStep();
void releaseGL();
}
