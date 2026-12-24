/** Aelo Smart Camera. SPDX-License-Identifier: LGPL-2.1-only
 *
 * An optional third-person camera (off until you turn it on):
 *  - its own view for walking, running, flying, sitting and driving, and it
 *    glides between them;
 *  - over the shoulder is measured across the picture, so it stays over the
 *    shoulder when the view circles round you;
 *  - distance is measured from you, so close in stays behind you;
 *  - the camera is on an arm from your head: walls and ceilings shorten the
 *    arm, and a wall on your shoulder side makes it step to the other shoulder;
 *  - it sits further back the faster you go, and looks the way you are going;
 *  - free look: after you look around (Alt-camera), it glides back to your view;
 *  - ready-made styles, three setups of your own, and every number is yours.
 * LLAgentCamera::updateCamera calls apply() once per frame after the native
 * camera is placed. Rules: llaelosmartcamerapolicy.h. Settings window:
 * floater_aelo_smart_camera.xml. */
#pragma once
#include "llfloater.h"
#include "v3dmath.h"
#include <string>

namespace AeloSmartCamera
{
// What the agent camera knows this frame.
struct Frame
{
    bool thirdPerson = false; // third person, not mouselook or appearance
    bool onAvatar = false;    // the camera follows your avatar (no Alt-camera)
    bool freeLook = false;    // you moved the camera away with Alt-camera
    bool blocked = false;     // teleport, flycam, photo camera, build, scripted or sit camera
};

bool enabled();
int view();                 // AeloSmartCameraPolicy::View in use now
std::string status();       // one line for the settings window
// Setting name for one value of a view: "Shoulder", "Side", "Distance", "Height" or "Look".
std::string presetSetting(int view, const char* value);
void apply(const Frame& frame, LLVector3d& camera, LLVector3d& focus);
// Saves your current mouse-wheel zoom into this view.
void useCurrentView(int view);
void copyToAll(int view);
void applyStyle(int style); // AeloSmartCameraPolicy::kStyles
// Three setups of your own: everything in the window, kept under a number.
bool slotFilled(int slot);
void saveSlot(int slot);
bool loadSlot(int slot);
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
    void showView(int view);
    void say(const std::string& words);
    int mEditing = 0;
};
