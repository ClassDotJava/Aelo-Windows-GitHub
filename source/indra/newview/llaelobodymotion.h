/** Aelo Motion: feet that follow the ground and stay planted. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Runs after the animations (your AO) are blended into the skeleton, and only
 * corrects the legs, so every animation keeps its own style. It is drawn by
 * this viewer only: you see it on yourself and on the avatars around you.
 * The maths is in llaelobodymath.h; the per-avatar work is
 * LLVOAvatar::updateAeloBody() in llaelobodymotion.cpp. */
#pragma once
#include "llfloater.h"

namespace AeloBodyMotion
{
bool enabled();
}

class LLFloaterAeloBodyMotion final : public LLFloater
{
public:
    explicit LLFloaterAeloBodyMotion(const LLSD& key);
    bool postBuild() override;
    void draw() override;

private:
    void refreshState();
    F64 mNextRefresh = 0.;
};
