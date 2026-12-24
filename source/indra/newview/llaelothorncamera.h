// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "stdtypes.h"

namespace AeloThorn::Shot
{
struct Frame
{
    F32 zoom = 1.f;
    F32 exposure = 0.f; // Percent change in scene light.
    F32 panX = 0.f;     // Fractions of the view, positive to the right and up.
    F32 panY = 0.f;
};

// The camera only accepts a lens while the user owns a valid world view.
// Any manual camera gesture, movement or change of view revokes it.
bool submit(const Frame& frame);
bool engaged();
void release();
}
