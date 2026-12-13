// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "stdtypes.h"

namespace AeloMeridianClock
{
enum Source : S32 { Local, Region, Fixed, Tour };
S32 mode();
void setMode(S32 source);
void setHour(F32 hour, bool smooth = true);
}
