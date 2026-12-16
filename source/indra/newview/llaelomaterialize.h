/** Local avatar and object loading effects. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

class LLFace;
class LLVOAvatar;
class LLVOVolume;
class LLViewerTexture;
class LLViewerObject;
class LLUUID;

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
void drawWorld();
void draw();
TagProgress tagProgress(const LLVOAvatar& avatar);

// Temporary colour for a visible surface with no resident texture yet.
void updateLoadingSurface();
bool deferLoadingSheet(LLFace& face);
// Pending bake display modes are 0 for off, 1 for still and 2 for animated.
int bakeLoadingMode();
bool waitingForBakeId(const LLViewerObject& object, const LLUUID& slot);
LLViewerTexture* pendingBakeDrawTexture();
bool bindLoadingSurface(LLViewerTexture& image, int stage);
void releaseLoadingSurface();

// Main-thread display events. No changes to visibility, clothing or alpha masks.
void volumeReady(LLVOVolume& object);
void appearanceChanged();
void rustSceneReady();
void dissolveFrame(bool rust, LLViewerTexture* packed = nullptr, int width = 0, int height = 0,
                   float nearPlane = 0.f, float farPlane = 0.f, float unitsPerMetre = 0.f);
void releaseDissolve();
}
