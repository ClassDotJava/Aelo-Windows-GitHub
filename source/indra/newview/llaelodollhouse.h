/** Aelo Dollhouse: an optional life-sim view. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Off until you open it. The camera looks down at an angle with the roof off.
 * Click the floor to walk there, double-click to run, click somewhere else to
 * change your mind. Things you can use have a marker with their actions. W A S D takes over at once and Esc stops.
 * Drag slides the view, Alt and drag turns it, the wheel zooms.
 *
 * It draws its own camera over the normal one, so closing it gives back the
 * view you had. Walking uses the viewer's own autopilot: nothing here can go
 * where you could not walk yourself, and clicks on doors, seats and other
 * things that react still go to them as usual. */
#pragma once
#include "llfloater.h"
#include "v3dmath.h"
#include "v3math.h"

class LLViewerObject;

namespace AeloDollhouse
{
bool active();
bool begin();   // false when it cannot start right now; says why
void end();
void update();  // once a frame, before the camera

// The camera, after the normal one has been placed. Agent coordinates.
void camera(LLVector3& position, LLVector3& focus, LLVector3& up);
F32 fieldOfView(F32 normal);

// World input the interface did not take. True when Dollhouse used it.
bool pointer(S32 x, S32 y, MASK mask, bool down, bool twice);
bool scroll(S32 clicks);
bool escape();

bool hides(LLViewerObject* object); // wholly cut away on your screen: roof, upstairs, in front
void render();                      // the path and the target ring on the floor

bool following();
void setFollowing(bool on);
void turn(F32 degrees);
void zoom(S32 clicks);
bool walking();
void stop();
std::string status();
void say(const std::string& text); // a short note on the bar
F32 shown();        // 0 is your usual view, 1 is Dollhouse
F32 floorHeight();  // the floor you stand on, agent coordinates

// Walking for the action queue. It goes round walls and furniture.
enum class Trip { None, Going, Arrived, Blocked, Left }; // Left: you took over or stopped
bool walk(const LLVector3d& target, bool run, F32 stopDistance);
bool walkToThing(LLViewerObject* object);
Trip trip();
}

class LLFloaterAeloDollhouse final : public LLFloater
{
public:
    explicit LLFloaterAeloDollhouse(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void draw() override;
    void handleReshape(const LLRect& rect, bool by_user = false) override;
};
