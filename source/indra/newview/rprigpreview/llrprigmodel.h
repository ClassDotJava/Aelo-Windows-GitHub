// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "glm/glm.hpp"
#include "glm/gtc/quaternion.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace RPRigPreview
{
enum class Motion { Stand, FingerWiggle, Run, JumpingJacks, TPose, APose };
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
    int find(const std::string& name) const;
    void sample(Motion motion, Hand hand, float phase, std::vector<JointPose>& pose) const;
    const std::vector<Joint>& joints() const { return mJoints; }

private:
    std::vector<Joint> mJoints;
    std::unordered_map<std::string, int> mNames;
};

struct Vertex
{
    glm::vec3 position{0.f};
    glm::vec3 normal{0.f};
    std::array<float, 4> weights{};
};

struct SkinJoint
{
    int joint = -1;
    glm::mat4 inverseBind{1.f};
};

struct Surface
{
    std::vector<Vertex> vertices;
    std::vector<std::uint16_t> indices;
    std::vector<SkinJoint> skin;
};

struct ImportedModel
{
    std::vector<Surface> surfaces;
    std::string error;
    glm::vec3 boundsMin{0.f}, boundsMax{0.f};
    std::size_t triangles = 0;
    std::size_t unweighted = 0;
    std::size_t normalized = 0;
    std::size_t degenerate = 0;
};

float duration(Motion motion);
ImportedModel standardBody(const Rig& standard);
}
