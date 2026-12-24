/** Wall audio: how much stands between a sound and where you listen.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "v3dmath.h"
#include "v3math.h"
#include "lluuid.h"

class LLViewerObject;

namespace AeloOcclusion
{
// 0 (open) to 1 (sealed), before the strength you chose. id names the sound,
// so each one keeps its own slowly changing answer.
F32 amount(const LLUUID& id, const LLVector3& source, const LLVector3& ear);
// The same for a sound an object plays, with your settings applied: 0 when
// the effect is off, or the sound is your own HUD's.
F32 forObject(LLViewerObject* object);
// What to multiply a nearby voice by.
F32 voiceFactor(const LLUUID& id, const LLVector3& ear);
}

namespace AeloWallAudio
{
// A one-shot sound somewhere in the world (a collision, a gesture, a
// script's llTriggerSound). Walls muffle it like any other.
void trigger(const LLUUID& sound, const LLUUID& owner, F32 gain, S32 type, const LLVector3d& where);
}
