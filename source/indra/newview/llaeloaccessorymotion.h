/** Jewelry and hair motion for you and the Aelo users near you. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelohair.h"
#include "llaelohang.h"
#include "llsd.h"
#include "lluuid.h"
#include "v3math.h"
#include <array>
#include <string>
#include <vector>

class LLViewerObject;

namespace AeloAccessoryMotion
{
struct Item
{
    LLUUID id;
    std::string name;
    bool hair = false;     // it looks like hair
    const char* jewelryProblem = nullptr;
    const char* hairProblem = nullptr;
    const char* problem(bool asHair) const { return asHair ? hairProblem : jewelryProblem; }
};
constexpr float usualSpeed = 130.f;
struct Profile
{
    AeloChain::Settings settings; // enabled counts for hair as well
    int gem = 0;
    float clearance = 0.f; // centimetres
    float hold = 15.f;     // per cent of its height that stays still at the top
    float speed = usualSpeed; // per cent: the same swing in more or less time
    bool hair = false;     // moves as strands instead of one hanging piece
    AeloHair::Settings strands;
};
// What the window does to the wearer: moves in metres, turns in radians.
struct Play
{
    float side = 0.f, up = 0.f, lean = 0.f, turn = 0.f;
};
// What was found in a worn hair.
struct Hair
{
    bool ready = false, solid = false;
    int pieces = 0;
    AeloHair::Kind kind = AeloHair::Kind::Flowy;
    std::string problem;
};

bool isSample(const LLUUID& id);
std::vector<Item> worn();
Profile load(const LLUUID& id);
bool save(const LLUUID& id, const Profile& profile);
bool hasProfile(const LLUUID& id);
void forget(const LLUUID& id);

// Settings as they are kept on disk and sent to the people near you.
LLSD toRow(const Profile& profile);
Profile fromRow(const LLSD& row);
struct Shared
{
    LLUUID object; // in world: everyone near sees the same one
    Profile profile;
};
std::vector<Shared> shared(); // what you wear that is saved and switched on
Hair hair(const LLUUID& id);

// While the window is open it tries settings on you before they are saved,
// for as many items as you like.
void preview(const LLUUID& id, const Profile& profile);
void endPreview(const LLUUID& id);
void endPreview();
void nudge();
void play(const Play& moves);
// Pull on whatever moves under a ray from the camera.
bool grab(const LLVector3& from, const LLVector3& way, bool hairToo);
void pull(const LLVector3& from, const LLVector3& way);
void release();
// The strands of your hair as they are now, and what to point the camera at.
std::vector<std::vector<LLVector3>> strands();
bool subject(bool hair, LLVector3& centre, float& height);

// Works out this frame's pose of what you and the people near you wear. Local drawing only: no
// attachment edits or simulator updates.
class RenderScope
{
public:
    explicit RenderScope(bool snapshot);
    ~RenderScope();
    RenderScope(const RenderScope&) = delete;
    RenderScope& operator=(const RenderScope&) = delete;
private:
    bool mOwner = false;
};
// Moves the worn points into that pose, after the viewer has (re)built its
// vertex buffers and before it draws them.
void pose();
void render();

// For the Rust view, which bends the same items with bones: one for each step
// down the line, then one for each step of the part behind the neck. Hair,
// and what others wear, stays as fitted there.
constexpr unsigned int swayBones = 2 * (AeloHang::nodes + 1);
struct Sway
{
    std::array<unsigned int, 4> bones{};
    std::array<float, 4> weights{{1.f, 0.f, 0.f, 0.f}};
};
bool swings(const LLViewerObject& part);
Sway swayOf(const LLViewerObject& part, const LLVector3& point);
std::array<LLVector3, swayBones> swayPose(const LLViewerObject& part);
unsigned int motionKey(); // changes when another set of items swings
}
