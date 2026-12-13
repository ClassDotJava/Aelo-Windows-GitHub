/** Aelo motion for viewer code: the shared springs plus Reduce motion. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaelomotionmath.h"
#include "llaelowindowmotion.h"
#include "llviewercontrol.h"

namespace AeloMotion
{
// Reduce motion (AurexaReducedMotion): every animation jumps to its end.
inline bool reduced()
{
    static LLCachedControl<bool> setting(gSavedSettings, "AurexaReducedMotion", false);
    return setting();
}
// How far motion moves this frame. Windows, menus and these springs share one
// evened-out clock, so a slow frame never makes any of them jump.
inline float frameSeconds() { return AeloWindowMotion::clock.seconds; }
// Steps a spring the Halo way: Reduce motion snaps it.
inline void step(Spring& spring, float target, Feel feel = snappy)
{
    if (reduced()) spring.snap(target);
    else spring.step(target, frameSeconds(), feel.stiffness, feel.damping);
}
inline void step(Presence& presence, Feel feel = gentle) { presence.step(frameSeconds(), reduced(), feel); }
}
