/** Aelo Dollhouse: the slice that opens a building up on your screen.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * The graphics card leaves out what is above the slice, so a house made as one
 * piece opens like one made of many, and nothing has to be built again when the
 * view turns. Only the picture of the world is cut: shadows, reflections, HUDs
 * and other people's screens are not. */
#pragma once
#include "v3dmath.h"
#include "v3math.h"
#include "v4math.h"

class LLGLSLShader;
class LLVector4a;
class LLViewerObject;

namespace AeloDollhouseCut
{
// Once a frame, with the camera. `floor` is the middle of the view, on the floor
// you stand on; `toward` is level and points to the camera. Agent coordinates.
void place(const LLVector3& floor, const LLVector3& toward, F64 pitch, F32 shown, bool snap);
void clear();
bool on();

// Is all of it above the slice? `low` is its lowest point.
bool hides(const LLVector3& at, F32 low);
// Where a line starts once it is past what was cut away. False: it never is.
bool openFrom(const LLVector4a& start, const LLVector4a& end, LLVector4a& open);
bool cuts(LLViewerObject* object); // people, land and water stay whole

// The world is drawn with the slice for as long as one of these lives.
class Pass
{
public:
    Pass();
    ~Pass();
    Pass(const Pass&) = delete;
    Pass& operator=(const Pass&) = delete;

private:
    bool mOn = false;
};
// Tells a shader where the slice is, when the viewer sets it up.
void apply(LLGLSLShader* shader);
}
