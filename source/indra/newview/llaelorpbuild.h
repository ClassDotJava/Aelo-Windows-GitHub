/** Roleplay build mode: draw zones from above with the roof off. LGPL-2.1-only. */
#pragma once

#include "llfloater.h"
#include <string>

class LLViewerObject;
class LLVector3d;

// A Sims-style top view of your home: the camera looks straight down, the
// roof and anything above your floor is hidden, and you draw rooms on a
// 0.5 m grid. Leaving the mode puts the camera and the roof back.
namespace AeloRPBuild
{
enum class Tool { Rectangle, FreeShape, Move, Resize };
bool active();
void begin();
void end();
void update();                       // once a frame
bool roofHidden(LLViewerObject* object); // used by the object-hiding pass
// Region height of the floor under a place: the first surface below knee height,
// looking past people. guess: about where the floor should be.
F32 floorBelow(const LLVector3d& at, F32 guess);
F64 cutGlobalZ();                    // height of the roof cut, global metres
S32 hiddenCount();
// Right or middle drag pans the top view.
bool beginPan(S32 x, S32 y);
bool endPan();
S32 floor();                         // 1 = the floor you were on
void setFloor(S32 floor);
F32 floorZ();                        // region height of the drawing plane
Tool tool();
void setTool(Tool tool);
S32 room();                          // index into rooms()
void setRoom(S32 room);
void turn(F32 degrees);
void zoom(F32 factor);
bool snapping();
void setSnapping(bool on);

struct Room { const char* title; const char* type; const char* hint; const char* color; };
inline constexpr Room rooms[] = {
    {"Bedroom", "Bed", "Rest while lying down. Restores Energy and Health.", "9C7AC6"},
    {"Bathroom", "Shower", "Restores Hygiene while you are inside.", "6C8EF5"},
    {"Kitchen", "Fridge/Kitchen", "Cooking and eating here fill more Food.", "E8A75B"},
    {"Living room", "TV", "Restores Fun while you relax inside.", "5FB4A8"},
    {"Closet", "Wardrobe", "Outfit changes are allowed inside.", "C98F6B"},
    {"Custom", "Other", "Choose what it gives in Advanced.", "7FA36B"},
};
inline constexpr S32 roomCount = S32(sizeof(rooms) / sizeof(rooms[0]));
}

class LLFloaterAeloRPBuild final : public LLFloater
{
public:
    explicit LLFloaterAeloRPBuild(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
    void onClose(bool app_quitting) override;
};
