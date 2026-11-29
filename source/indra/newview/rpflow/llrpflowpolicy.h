/** Bounded local scheduling policies. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <queue>

namespace RPFlowPolicy
{
enum class Preset
{
    Off,
    Balanced,
    Smooth
};
enum class Task : std::size_t
{
    Protocol,
    TextureFetch,
    TextureUpload,
    Mesh,
    Avatar,
    Inventory,
    Thumbnail,
    UI,
    Disk,
    Count
};
inline constexpr std::size_t taskCount = std::size_t(Task::Count);
inline constexpr std::array<const char *, taskCount> taskNames{
    "protocol", "texture_fetch", "texture_upload", "mesh", "avatar", "inventory", "thumbnail", "ui", "disk"};
enum class Priority
{
    Ordinary,
    Visible,
    Interaction,
    Focus,
    Self,
    Aged,
    Mandatory
};
struct Demand
{
    bool self = false, focus = false, interaction = false, visible = false;
};
inline constexpr Priority priority(Demand d)
{
    return d.self          ? Priority::Self
           : d.focus       ? Priority::Focus
           : d.interaction ? Priority::Interaction
           : d.visible     ? Priority::Visible
                           : Priority::Ordinary;
}
inline float fetchPriority(float native, Priority p)
{
    if (!std::isfinite(native) || native <= 0.f)
        return native; // Never create a native request.
    const float factor = p == Priority::Self          ? 4.f
                         : p == Priority::Focus       ? 3.f
                         : p == Priority::Interaction ? 2.f
                                                      : 1.f;
    return std::min(native, std::numeric_limits<float>::max() / factor) * factor;
}

struct FrameBudget
{
    Preset preset = Preset::Off;
    double started = 0., limitMs = 0., spentMs = 0., deadlineMs = 0.;
    std::array<double, taskCount> spent{}, waitingSince{};
    std::array<std::uint32_t, taskCount> deferred{}, calls{};
    std::uint32_t uploads = 0;
    std::uint64_t uploadBytes = 0;
    bool progressGranted = false, urgentGranted = false, failed = false;

    void begin(Preset mode, double now, unsigned fps, double foregroundMs, double capMs, bool loading,
               bool replay)
    {
        preset = mode;
        started = now;
        spentMs = 0.;
        spent.fill(0.);
        calls.fill(0);
        uploads = 0;
        uploadBytes = 0;
        progressGranted = urgentGranted = false;
        if (mode == Preset::Off)
        {
            limitMs = 0.;
            return;
        }
        if (!std::isfinite(now) || !std::isfinite(foregroundMs) || !std::isfinite(capMs))
        {
            failed = true;
            limitMs = 0.;
            return;
        }
        const double target = 1000. / std::clamp(fps, 24u, 240u);
        deadlineMs = target - 2.;
        const double ceiling = std::clamp(capMs, .25, 8.);
        limitMs = std::clamp(target - std::max(0., foregroundMs) - 2., 0., ceiling);
        if (loading)
            limitMs = std::min(12., std::max(limitMs, ceiling * 1.5));
        if (replay)
            limitMs *= .5;
    }
    double remaining(double now) const
    {
        if (preset == Preset::Off)
            return 1.e9;
        // Measured charged work and frame wall pressure both constrain admission.
        const double wall = std::max(0., (now - started) * 1000.);
        return std::max(0., std::min(limitMs - spentMs, deadlineMs - wall));
    }
    bool admit(Task task, Priority urgency, double estimateMs, std::uint64_t bytes, double now)
    {
        if (preset == Preset::Off)
            return true;
        const auto i = std::size_t(task);
        if (i >= taskCount || !std::isfinite(estimateMs) || estimateMs < 0. || !std::isfinite(now))
        {
            failed = true;
            return false;
        }
        if (urgency == Priority::Mandatory || task == Task::Protocol)
            return true;
        const bool upload = task == Task::TextureUpload;
        const std::uint64_t byteCap = (preset == Preset::Smooth ? 4u : 8u) * 1024u * 1024u;
        const bool capped = upload && (uploads >= (preset == Preset::Smooth ? 1u : 2u) ||
                                       uploadBytes >= byteCap || bytes > byteCap - uploadBytes);
        const bool fits = !capped && std::max(.02, estimateMs) <= remaining(now);
        if (fits)
        {
            waitingSince[i] = 0.;
            return true;
        }
        if (!capped && !urgentGranted && urgency >= Priority::Focus && urgency <= Priority::Self &&
            estimateMs <= .25)
        {
            urgentGranted = true;
            return true;
        }
        if (waitingSince[i] == 0.)
            waitingSince[i] = std::max(now, 1.e-9);
        ++deferred[i];
        // One aged continuation per frame, oldest system first. An earlier
        // texture phase cannot repeatedly consume every other owner's progress.
        bool oldest = true;
        for (std::size_t n = 0; n < taskCount; ++n)
            if (n != i && waitingSince[n] > 0. && waitingSince[n] < waitingSince[i])
                oldest = false;
        // An indivisible native upload larger than the byte allowance must
        // still finish: admit it alone after aging and charge its full overrun.
        const bool loneOversize = upload && uploads == 0 && uploadBytes == 0 && bytes > byteCap;
        const double age = now - waitingSince[i];
        if (!progressGranted && (urgency == Priority::Aged || (oldest && age >= .016)) && estimateMs <= .5 &&
            (!capped || (loneOversize && age >= 2.)))
        {
            progressGranted = true;
            waitingSince[i] = 0.;
            return true;
        }
        return false;
    }
    void charge(Task task, double ms, std::uint64_t bytes = 0)
    {
        if (preset == Preset::Off)
            return;
        const auto i = std::size_t(task);
        if (i >= taskCount || !std::isfinite(ms) || ms < 0.)
        {
            failed = true;
            return;
        }
        spent[i] += ms;
        spentMs += ms;
        ++calls[i];
        if (task == Task::TextureUpload)
        {
            ++uploads;
            uploadBytes += bytes;
        }
    }
};

struct Crowd
{
    int tier = 0;
    double pressureAt = -1., headroomAt = -1., changedAt = -100.;
    int update(double now, bool pressure, bool protectedSubject, bool allowed = true)
    {
        if (protectedSubject || !allowed)
        {
            tier = 0;
            pressureAt = headroomAt = -1.;
            changedAt = now;
            return tier;
        }
        if (pressure)
        {
            headroomAt = -1.;
            if (pressureAt < 0.)
                pressureAt = now;
        }
        else
        {
            pressureAt = -1.;
            if (headroomAt < 0.)
                headroomAt = now;
        }
        if (now - changedAt < 3.)
            return tier;
        if (pressure && now - pressureAt >= 2. && tier < 2)
        {
            ++tier;
            changedAt = now;
            pressureAt = now;
        }
        else if (!pressure && now - headroomAt >= 5. && tier > 0)
        {
            --tier;
            changedAt = now;
            headroomAt = now;
        }
        return tier;
    }
    int period(int native) const
    {
        return std::max(native, tier == 2 ? 8 : tier == 1 ? 4 : 1);
    }
};

struct Sample
{
    double wallMs = 0., flowMs = 0.;
    std::array<double, taskCount> taskMs{};
    std::array<std::uint32_t, taskCount> deferred{};
    std::int32_t textureQueue = -1, meshQueue = -1;
    std::uint32_t crowdTier1 = 0, crowdTier2 = 0;
    float gpuMs = -1.f, renderCpuMs = -1.f;
    bool valid = false;
};
template <std::size_t Capacity> struct Ring
{
    std::array<Sample, Capacity> samples{};
    std::size_t next = 0, count = 0, lost = 0;
    void push(const Sample &sample)
    {
        samples[next] = sample;
        next = (next + 1) % Capacity;
        if (count < Capacity)
            ++count;
        else
            ++lost;
    }
    const Sample &at(std::size_t chronological) const
    {
        return samples[(next + Capacity - count + chronological) % Capacity];
    }
    Sample &newest()
    {
        return samples[(next + Capacity - 1) % Capacity];
    }
};
// Same storage and FIFO behavior as the native queue while disabled. Promotion
// scans a bounded prefix in place; it allocates no second staging queue and keeps
// the native LLPointer lifetime/texture deletion rules intact.
template <class Value> class UploadQueue : public std::queue<Value>
{
  public:
    template <class Rank> void promote(Rank rank)
    {
        if (this->c.empty())
            return;
        auto best = this->c.begin(), it = best;
        auto score = rank(*best);
        for (unsigned n = 0; it != this->c.end() && n < 128; ++it, ++n)
        {
            const auto value = rank(*it);
            if (value > score)
            {
                score = value;
                best = it;
            }
        }
        if (best != this->c.begin())
            std::rotate(this->c.begin(), best, std::next(best));
    }
};
} // namespace RPFlowPolicy
