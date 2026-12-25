// SPDX-License-Identifier: LGPL-2.1-only
// Driven once before UI drawing. This clock never changes the environment.
namespace AeloMeridianClock
{
namespace
{
struct Movement
{
    S32 source = -1;
    F32 origin = 0.f, fixed = 0.f;
    F64 start = -1., last = -1.;
    bool touring = false, requested = false, snap = false;
};
Movement hand;
F32 led = 0.f;
F64 ledAt = -1.;
}

F32 deviceHour()
{
    const std::time_t now = std::time(nullptr);
    std::tm civil{};
#if LL_WINDOWS
    if (localtime_s(&civil,&now) != 0) return 12.f;
#else
    if (!localtime_r(&now,&civil)) return 12.f;
#endif
    return civil.tm_hour + civil.tm_min/60.f + civil.tm_sec/3600.f;
}

F32 regionHour()
{
    if (!gAgent.getRegion()) return deviceHour();
    const auto sun = LLEnvironment::instance().getSunDirection();
    const F32 east = sun.mV[VX], up = sun.mV[VZ];
    if (!std::isfinite(east) || !std::isfinite(up) || east*east+up*up < .0001f)
        return deviceHour();
    return AeloNativePremium::Meridian::wrap(6.f + std::atan2(up,east)*12.f/F_PI);
}

void lead(F32 hour)
{
    if (!std::isfinite(hour)) return;
    led = AeloNativePremium::Meridian::wrap(hour);
    ledAt = LLFrameTimer::getElapsedSeconds();
}

S32 mode()
{
    return hand.touring ? S32(Tour) : llclamp(gSavedSettings.getS32("AeloMeridianTime"),0,2);
}
void setMode(S32 source)
{
    if (source < Local || source > Tour) return;
    hand.touring = source == Tour;
    hand.requested = true;
    hand.snap = false;
    if (!hand.touring) gSavedSettings.setS32("AeloMeridianTime",source);
}
void setHour(F32 hour, bool smooth)
{
    if (!std::isfinite(hour)) return;
    gSavedSettings.setF32("AeloMeridianHour", AeloNativePremium::Meridian::wrap(hour));
    setMode(Fixed);
    hand.snap = !smooth;
}

void update(bool active)
{
    using namespace AeloNativePremium::Meridian;
    if (!active)
    {
        if (hand.source != -1 || hand.touring) hand = Movement{};
        return;
    }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (ledAt >= 0. && now - ledAt < .25)
    {
        hand.source = mode();
        hand.requested = hand.snap = false;
        hand.start = -1.;
        hand.last = now;
        hand.fixed = wrap(gSavedSettings.getF32("AeloMeridianHour"));
        if (std::abs(led - frame().hour) < .0001f) return;
        frame() = sample(led);
        publishMeridian();
        AeloAppearance::premiumArtPainted = true;
        return;
    }
    const bool motion = !AeloAppearance::tokens.reduceMotion && AeloAppearance::tokens.premiumMotion;
    if (hand.touring && !motion) setHour(frame().hour,false);
    const S32 source = mode();
    const F32 saved = gSavedSettings.getF32("AeloMeridianHour");
    const F32 fixed = std::isfinite(saved) ? wrap(saved) : 18.7f;
    const bool changed = hand.requested || hand.source != source || (source == Fixed && fixed != hand.fixed);
    if (changed)
    {
        hand.start = hand.source < 0 || hand.snap || !motion || source == Tour ? -1. : now;
        hand.origin = frame().hour;
        hand.fixed = fixed;
        hand.source = source;
        hand.requested = hand.snap = false;
    }
    if (!changed && hand.start < 0.)
    {
        if (source == Fixed || (source == Local && now-hand.last < .25)) return;
    }
    const F32 dt = F32(std::clamp(now-hand.last,0.,.1));
    hand.last = now;
    if (source == Tour && !gFocusMgr.getAppHasFocus()) return;
    F32 goal = source == Tour ? wrap(frame().hour + dt) :
               source == Fixed ? fixed : source == Region ? regionHour() : deviceHour();
    if (hand.start >= 0.)
    {
        const F32 u = motion ? llclamp(F32((now-hand.start)/.72),0.f,1.f) : 1.f;
        if (u >= 1.f) hand.start = -1.;
        else goal = wrap(hand.origin + (wrap(goal-hand.origin+12.f)-12.f)*u*u*(3.f-2.f*u));
    }
    if (!changed && goal == frame().hour) return;
    frame() = sample(goal);
    publishMeridian();
    AeloAppearance::premiumArtPainted = true;
}
}
