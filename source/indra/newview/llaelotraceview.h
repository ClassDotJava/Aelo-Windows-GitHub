// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "stdtypes.h"

// Set on the main thread by the TRACE HUD and consumed during world tonemapping.
// Zero coverage is the inert state, including when the HUD is suspended.
namespace AeloTraceView
{
inline F32 coverage=0.f;
inline F32 seconds=0.f;
inline S32 signal=0;
// The HUD consumes and clears this after the world pass. A renderer which
// bypasses OpenGL post-processing leaves the HUD free to draw the fallback.
inline bool rendered=false;
}
