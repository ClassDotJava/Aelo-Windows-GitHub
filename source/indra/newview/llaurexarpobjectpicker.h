/** Local Roleplay object picker. LGPL-2.1-only. */
#pragma once

#include "lluuid.h"
#include "v3math.h"
#include "v3dmath.h"
#include <functional>
#include <string>

class LLViewerObject;
class LLPickInfo;

namespace AurexaRPObjectPicker
{
struct Hit
{
    LLUUID object;
    LLUUID surfaceObject;
    S32 face = -1;
    LLVector3d point;
    LLVector3 normal;
    bool child = false;
};

struct Options
{
    std::string prompt;
    std::function<std::string(LLViewerObject&, const Hit&)> validate;
    bool allowChild = true;
    bool allowSurface = false;
    // Leave the prompt banner out when the caller shows its own (Roleplay label mode).
    bool quiet = false;
};

// A null result means the pick was cancelled.
bool begin(Options options, std::function<void(const Hit*)> complete);
LLPickInfo raycastWorld(S32 x, S32 y, MASK mask, bool surface = false);
bool active();
void cancel();
void hover(S32 x, S32 y, MASK mask);
void leave();
bool click(S32 x, S32 y, MASK mask);
void draw(S32 width, S32 height);
const Hit& highlighted();
bool validHighlight();
F32 highlightAlpha();
}
