/** Decorator Mode: furniture projects, top view and the decoration grid in one panel. LGPL-2.1-only. */
#pragma once
#include "v3dmath.h"

namespace AeloDecorator
{
void registerUI();
// Where a piece being moved may go: inside the decoration grid when you asked for that.
// start is where the drag began and pivot where the selection's handle is now.
LLVector3d keepInside(const LLVector3d& desired, const LLVector3d& start, const LLVector3d& pivot);
// Where the region should start looking when something is dropped at `hit`: the camera, or just under the
// roof that top view has cut away, so the thing lands on the floor you see and not on the roof you don't.
LLVector3d dropStart(const LLVector3d& camera, const LLVector3d& hit);
// A saved layout you are looking at before placing it, drawn see-through with the world.
void renderPreview();
}
