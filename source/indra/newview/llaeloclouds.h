// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
// The weather's clouds: a layer with real depth, drawn small and laid over
// open sky, with lightning in front of it. Everything in the world, and hair,
// glass and leaves with see-through edges, stays in front.
namespace AeloClouds
{
void loadShader(int level);
// Called once the world is lit, before see-through things are drawn.
void draw();
bool ready();
}
