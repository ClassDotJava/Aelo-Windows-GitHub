// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "stdtypes.h"
#include <string>
#include <vector>
class LLGLSLShader;

// Aelo look: screen-space effects in the final pass on top of the stock
// renderer. Sun rays and atmosphere, light bounce with soft corners, a choice
// of tone curve (Neutral, ACES, AgX), eye adaptation speed, and lens flare and
// dirt. All local to your view.
namespace AeloLook
{
// Sets the final pass inputs; true when any effect is drawn this frame (the
// pass then needs the scene depth).
bool bind(LLGLSLShader& shader, bool permitted);

struct Preset
{
    const char* id;
    const char* name;
    const char* detail;
    F32 rays, air, bounce, lens;
    S32 reach, tone, eye;
    // Clarity, AO strength and shadow map scale; a scale above 1 also turns on
    // Aelo shadows & contact lighting and ambient occlusion.
    F32 clarity, ao, shadowScale;
    // Soft fill light (lifts dark areas gently, like a studio fill) and
    // sharpening; 0 keeps the quality level's own sharpening.
    F32 fill = 0.f, sharpen = 0.f;
    // The viewer quality level (0 Low .. 6 Ultra) applied first, so every
    // standard graphics value moves with the look, not just Aelo's effects.
    S32 level = 4;
};
const std::vector<Preset>& presets();
void applyPreset(const std::string& id);
// The preset whose values match the current settings, or "custom".
std::string currentPreset();
// Tone: 0 Neutral, 1 ACES, 2 AgX. Eye adaptation: 0 off, 1 slow, 2 natural, 3 fast.
void setTone(S32 tone);
void setEyeAdaptation(S32 speed);
}
