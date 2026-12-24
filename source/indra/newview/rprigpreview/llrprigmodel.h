// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "glm/glm.hpp"
#include "glm/gtc/quaternion.hpp"
#include "lluuid.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace RPRigPreview
{
// MyPose holds still in the pose you had in-world when it was captured.
// Idle and Wave are the living login picture: a calm breathing loop that starts
// and ends at rest, and a right-hand wave that starts and ends in that rest pose.
// Walk is an easy stride. Fly is the loading screen: arms reaching ahead, legs
// trailing with a slow kick, recorded from behind as you fly toward the horizon.
enum class Motion { Stand, FingerWiggle, Run, JumpingJacks, TPose, APose, MyPose, Idle, Wave, Walk, Fly };
enum class Hand { Both, Left, Right };

struct Joint
{
    std::string name;
    int parent = -1;
    glm::vec3 position{0.f};
    glm::quat rotation{1.f, 0.f, 0.f, 0.f};
    glm::vec3 scale{1.f};
    glm::vec3 end{0.f};
    glm::vec3 skinPivot{0.f};
    bool base = false;
    // As written in avatar_skeleton.xml: collision volume or bone, the Euler
    // angles in degrees, and whether it is in the base (non-extended) set.
    // GLB binding follows the official importer's use of these.
    bool volume = false;
    glm::vec3 eulerDegrees{0.f};
    bool supportBase = true;
};

struct JointPose
{
    glm::vec3 position{0.f};
    glm::quat rotation{1.f, 0.f, 0.f, 0.f};
    glm::mat4 matrix{1.f};
};

class Rig
{
public:
    bool loadStandard();
    bool captureSelf(const Rig& standard, bool currentOffsets);
    // Snapshots your avatar's current joint rotations (the animation or pose
    // you are in now) for Motion::MyPose. False when the avatar isn't ready.
    bool captureLivePose();
    bool hasLivePose() const { return mLivePose.size() == mJoints.size() && !mLivePose.empty(); }
    int find(const std::string& name) const;
    // Every joint name and alias, mapped to the joint's own name (the
    // uploader's legal joint names).
    std::map<std::string, std::string, std::less<>> aliases() const;
    // The same skeleton with joints moved to a file's joint positions
    // (rig index, position relative to the parent), as an upload with
    // joint positions would move them.
    Rig withJointPositions(const std::vector<std::pair<int, glm::vec3>>& positions) const;
    void sample(Motion motion, Hand hand, float phase, std::vector<JointPose>& pose) const;
    const std::vector<Joint>& joints() const { return mJoints; }

private:
    std::vector<Joint> mJoints;
    std::unordered_map<std::string, int> mNames;
    std::vector<glm::quat> mLivePose;
    // Where each joint sits and how large it is in that pose. Face and hand
    // animations move bones as well as turning them, so a pose held with its
    // turns alone leaves a mesh head pulled out of shape.
    std::vector<glm::vec3> mLivePlace, mLiveSize;
    // The standard skeleton's joint places while this rig follows an avatar
    // as it is now (captureSelf with its current offsets); empty otherwise.
    std::vector<glm::vec3> mRest;
};

struct Vertex
{
    glm::vec3 position{0.f};
    glm::vec3 normal{0.f};
    std::array<float, 4> weights{};
    glm::vec2 uv{0.f};
};

struct SkinJoint
{
    int joint = -1;
    glm::mat4 inverseBind{1.f};
    std::string name; // the bone's name in the imported file, for messages
};

struct Surface
{
    std::vector<Vertex> vertices;
    std::vector<std::uint16_t> indices;
    std::vector<SkinJoint> skin;
    int skinLayer = -1;
    // The finished skin the avatar shows in-world (skin, tattoos and all), as
    // its baked texture slot; -1 when the face isn't skin.
    int bakedTexture = -1;
    LLUUID textureObject;
    int textureFace = -1;
    // Vertices with no weights at all (shown in amber in the weights view).
    std::vector<std::uint8_t> unweighted;
    // An unrigged part of something worn, carried whole by one joint.
    bool rigid = false;
};

struct ImportedModel
{
    std::vector<Surface> surfaces;
    // Faces hidden on the avatar (alpha'd out by a body or clothing HUD):
    // never drawn, but they still show which parts of the body a mesh
    // covers, so the system body stays hidden under them.
    std::vector<Surface> hidden;
    std::string error;
    // From something worn: part of it was still loading when it was read
    // (read it again shortly), some of its mesh was below its finest detail,
    // and which baked textures its faces show (a bit per baked index, hidden
    // faces included): the system body part under each is hidden in-world.
    bool pending = false, coarse = false;
    unsigned bakes = 0;
    glm::vec3 boundsMin{0.f}, boundsMax{0.f};
    std::size_t triangles = 0;
    std::size_t unweighted = 0;
    std::size_t normalized = 0;
    std::size_t degenerate = 0;
    // Things the creator should know, in plain words (facing, size, bones
    // the uploader will ignore). Shown after loading.
    std::vector<std::string> notes;
    // The model was turned 90 degrees the same way Second Life's uploader turns it.
    bool turnedLikeUploader = false;
    // What the inspector shows: the file's format, whether it is rigged, how
    // many bones move it, its materials, and anything that blocks upload.
    std::string format;
    bool rigged = false;
    std::size_t bonesUsed = 0, materials = 0, vertices = 0;
    std::vector<std::string> problems;
    // Joint positions the file carries (rig index, position relative to the parent).
    std::vector<std::pair<int, glm::vec3>> jointPositions;
};

float duration(Motion motion);
// The skeleton at rest (no motion), world matrices per joint.
std::vector<JointPose> restPose(const Rig& rig);
// A static model (no weights) made to follow one bone: centred on the bone,
// then moved, turned (degrees) and sized by the creator.
ImportedModel pinToBone(const ImportedModel& model, const Rig& rig, int bone,
                        const glm::vec3& offset, const glm::vec3& turn, float size);
ImportedModel standardBody(const Rig& standard, bool selfShape = false);
}
