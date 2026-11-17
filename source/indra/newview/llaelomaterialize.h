/** Local avatar-loading overlays. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

class LLVOAvatar;

namespace AeloMaterialize
{
enum class Mode { Materialize, Minimal, Classic, Off };

inline constexpr float progressForStage(int stage)
{
    // The final step still awaits the viewer's native readiness check.
    switch (stage)
    {
    case 1: return .27f;
    case 2: return .56f;
    case 3: return .79f;
    case 4: return .94f;
    default: return 0.f;
    }
}

inline constexpr bool usesClassic(Mode mode, bool rendererReady)
{
    return mode == Mode::Classic || (mode != Mode::Off && !rendererReady);
}

struct TagProgress
{
    float fill = -1.f;
    float pulse = 0.f;
};

void loadShader(int level);
bool classicCloud();
void ready(const LLVOAvatar& avatar);
void draw();
TagProgress tagProgress(const LLVOAvatar& avatar);
}
