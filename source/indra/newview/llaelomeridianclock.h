// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "stdtypes.h"

namespace AeloMeridianClock
{
enum Source : S32 { Local, Region, Fixed, Tour };
S32 mode();
void setMode(S32 source);
void setHour(F32 hour, bool smooth = true);
// Your own hour, and the hour of the sky around you.
F32 deviceHour();
F32 regionHour();
// The HUD's watch goes first while it is on the screen: say every frame where it
// stands, and the enamel, the windows and the observatory show the same hour.
void lead(F32 hour);
}
