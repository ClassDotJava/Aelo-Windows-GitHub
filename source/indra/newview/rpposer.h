/** Feature switch for the local Poser and Photo input fixes. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelophotostudio.h"
#include "llaurexapose.h"
#include "llviewercontrol.h"

namespace RPPoser
{
LLHandle<LLView> addStudioCanvas();

inline bool enabled()
{
    static LLCachedControl<bool> enabled(gSavedSettings, "RPPoserEnabled");
    return enabled;
}

inline bool protectsScene()
{
    return enabled() && (AeloPhoto::cameraMode() || AurexaPose::movementLocked());
}
}
