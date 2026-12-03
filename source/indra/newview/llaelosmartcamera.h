/** Aelo Smart Camera. SPDX-License-Identifier: LGPL-2.1-only
 *
 * An optional third-person camera (off until you turn it on):
 *  - moves closer when walls or ceilings block the view, then eases back out;
 *  - follows smoothly, with no sudden snapping;
 *  - shoulder framing: left, right or centered (Ctrl+Alt+V mirrors it);
 *  - free look: after you look around (Alt-camera), it glides back to your view;
 *  - its own preset for walking, sitting and driving.
 * LLAgentCamera::updateCamera calls apply() once per frame after the native
 * camera is placed. Settings window: floater_aelo_smart_camera.xml. */
#pragma once
#include "llfloater.h"
#include "v3dmath.h"
#include "v3math.h"
#include <string>

namespace AeloSmartCamera
{
enum Mode { Walking = 0, Sitting = 1, Driving = 2 };

// What the agent camera knows this frame.
struct Frame
{
    bool thirdPerson = false; // third person, not mouselook or appearance
    bool onAvatar = false;    // the camera follows your avatar (no Alt-camera)
    bool freeLook = false;    // you moved the camera away with Alt-camera
    bool blocked = false;     // teleport, flycam, photo camera, build, scripted or sit camera
    LLVector3 leftAxis;       // your avatar's left
};

bool enabled();
Mode mode();
const char* modeName(Mode mode);
// Setting name for one preset value: "Shoulder", "Side", "Distance" or "Height".
std::string presetSetting(Mode mode, const char* value);
void apply(const Frame& frame, LLVector3d& camera, LLVector3d& focus);
// Saves your current mouse-wheel zoom into this mode's preset.
void useCurrentView(Mode mode);
void restoreDefaults();
}

class LLFloaterAeloSmartCamera final : public LLFloater
{
public:
    explicit LLFloaterAeloSmartCamera(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;

private:
    void showPreset(AeloSmartCamera::Mode mode);
    AeloSmartCamera::Mode mEditing = AeloSmartCamera::Walking;
};
