/** Look at: your privacy, who is looking at you, and clear markers. LGPL-2.1-only. */
#pragma once

#include "llfloater.h"
#include "llsd.h"
#include "lluuid.h"
#include "v3math.h"

namespace AeloLookAt
{
// Called by each avatar's look-at effect as it updates: where that avatar
// is looking (agent coordinates), at what, and why (LLHUDEffectLookAt type).
void observe(const LLUUID& source, const LLUUID& target, S32 type, const LLVector3& head, const LLVector3& spot);
// Markers over the world, drawn with the rest of the screen overlays.
void draw(S32 width, S32 height);
// People looking at you now: [{id, name, since}], longest first.
LLSD lookers();

// The Look at window: what others see of you, and what you see of them.
class Floater final : public LLFloater
{
public:
    explicit Floater(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
};
}
