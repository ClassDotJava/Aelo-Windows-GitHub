/** A game pad that plays like a game (llaelopadgame.cpp). SPDX-License-Identifier: LGPL-2.1-only
 *
 * Only a few files include this: the agent, its camera and the fly cam. Keep
 * it out of headers that many files read. */
#pragma once
#include "llgamecontrol.h"
#include "v3dmath.h"
#include "v3math.h"

namespace AeloPadGame
{
// The base viewer reads a pad (SDL) and Aelo plays it. The fly cam's own
// XInput reader stays out of the way then, so one press is never two.
bool owns();
// Once a frame from LLAgent::applyExternalActions, before anything moves.
// held: your avatar may not move now (a pose, the fly cam).
void play(LLGameControl::AgentActions& actions, bool held);
// The left stick walks you this frame: jumping and flying up and down leave
// the camera where it is.
bool steering();
// The camera while it is Aelo's. Its offset from you, already turned with
// you, swings around you; what it looks at swings the same way, and both
// lean over a shoulder.
void swingCamera(LLVector3& offset);
LLVector3d aimCamera(const LLVector3d& focusOffset);
LLVector3d shoulderOffset();
// The camera went back behind you (LLAgentCamera::resetView): it forgets its swing.
void forget();
// What Aelo's fly cam reads when XInput has no pad: the base viewer's pad,
// as XInput would say it. False when there is none.
bool readPad(F32 axes[6], unsigned& buttons);
}
