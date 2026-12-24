// SPDX-License-Identifier: LGPL-2.1-only
// The Aelo loading ring: a glowing ring with glitches round an avatar that is
// still loading, a dark glass body in its place, and the burst it ends in as
// the avatar appears. The look is the approved mockup's,
// design/avatar-loading-2026. Local display only.
#pragma once

class LLRenderTarget;
class LLVOAvatar;

namespace AeloLoadingRing
{
void loadShader(int level);
// Chosen in Preferences and able to draw.
bool active();
// The avatar has just loaded. True while its ring still has to gather and
// break: the viewer keeps the avatar back for that moment, never long.
bool hold(const LLVOAvatar& avatar);
// Draws every ring over the finished picture. True: the picture is now in target.
bool render(LLRenderTarget& source, LLRenderTarget& target);
void release();
}
