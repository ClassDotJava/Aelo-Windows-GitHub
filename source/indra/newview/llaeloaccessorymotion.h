/** Jewelry, hair and clothing motion for you and the Aelo users near you. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelocloth.h"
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
enum class Type { Jewelry, Hair, Clothes };
struct Item
{
    LLUUID id;
    std::string name;
    bool hair = false;     // it looks like hair
    bool cloth = false;    // it sounds like something that hangs loose
    const char* jewelryProblem = nullptr;
    const char* hairProblem = nullptr;
    const char* clothProblem = nullptr;
    Type type() const { return hair ? Type::Hair : cloth ? Type::Clothes : Type::Jewelry; }
    const char* problem(Type as) const { return as == Type::Hair ? hairProblem : as == Type::Clothes ? clothProblem : jewelryProblem; }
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
    bool cloth = false;    // moves as a sheet: a skirt, a dress, the tails of a coat
    AeloCloth::Settings sheet;
    Type type() const { return hair ? Type::Hair : cloth ? Type::Clothes : Type::Jewelry; }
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

// What was found in something you wear.
struct Cloth
{
    bool ready = false, slit = false;
    bool cape = false;     // it hangs from the shoulders
    float flow = 0.f;      // per cent: how far the wind carries it unless something else is chosen
    AeloCloth::Fabric fabric = AeloCloth::Fabric::Cotton;
    float length = 0.f;    // metres, from where it starts to the hem
    std::array<bool, AeloCloth::areas> has{}; // the parts that can be set apart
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
Cloth cloth(const LLUUID& id);

// While the window is open it tries settings on you before they are saved,
// for as many items as you like.
void preview(const LLUUID& id, const Profile& profile);
void endPreview(const LLUUID& id);
void endPreview();
void nudge();
void play(const Play& moves);
// Pull on whatever moves under a ray from the camera.
bool grab(const LLVector3& from, const LLVector3& way, bool hairToo, bool clothToo = false);
void pull(const LLVector3& from, const LLVector3& way);
void release();
// The strands of your hair as they are now, and what to point the camera at.
std::vector<std::vector<LLVector3>> strands();
bool subject(Type type, LLVector3& centre, float& height);
// The net that carries a piece of clothing, the line above which it stays
// still, and how far down the cloth a ray meets it, in per cent.
std::vector<std::vector<LLVector3>> net(const LLUUID& id);
std::vector<std::vector<LLVector3>> startLine(const LLUUID& id);
bool heightAt(const LLUUID& id, const LLVector3& from, const LLVector3& way, float& percent);
// Every place you can see of it, with how freely it moves: 0 still, 1 loose.
struct Feel { LLVector3 at; float free; };
std::vector<Feel> feel(const LLUUID& id, const LLVector3& from);
// Where a ray meets it, as it was when the wearer stood straight: for painting.
bool surfaceAt(const LLUUID& id, const LLVector3& from, const LLVector3& way, AeloHair::Vec& fitted);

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
