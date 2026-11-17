// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigmodel.h"

#include "llagent.h"
#include "lldir.h"
#include "llpolymesh.h"
#include "llvoavatarself.h"
#include "llxmltree.h"
#include "glm/gtc/matrix_transform.hpp"

namespace RPRigPreview
{
namespace
{
glm::vec3 vec(const LLVector3& value)
{
    return {value.mV[0], value.mV[1], value.mV[2]};
}

glm::quat quat(const LLQuaternion& value)
{
    return {value.mQ[3], value.mQ[0], value.mQ[1], value.mQ[2]};
}
}

bool Rig::loadStandard()
{
    LLXmlTree xml;
    if (!xml.parseFile(gDirUtilp->getExpandedFilename(LL_PATH_CHARACTER, "avatar_skeleton.xml"), false))
    {
        return false;
    }
    mJoints.clear();
    mNames.clear();
    const auto append = [this](auto&& self, LLXmlTreeNode* node, int parent) -> void
    {
        for (auto* child = node->getFirstChild(); child; child = node->getNextChild())
        {
            if (!child->hasName("bone") && !child->hasName("collision_volume"))
            {
                continue;
            }
            Joint joint;
            LLVector3 position, rotation, scale, end, pivot;
            if (!child->getAttributeString("name", joint.name) ||
                !child->getAttributeVector3("pos", position) ||
                !child->getAttributeVector3("rot", rotation) ||
                !child->getAttributeVector3("scale", scale))
            {
                continue;
            }
            child->getAttributeVector3("end", end);
            child->getAttributeVector3("pivot", pivot);
            std::string support;
            child->getAttributeString("support", support);
            joint.parent = parent;
            joint.position = vec(position);
            joint.rotation = quat(mayaQ(rotation.mV[0], rotation.mV[1], rotation.mV[2], LLQuaternion::XYZ));
            joint.scale = vec(scale);
            joint.end = vec(end);
            joint.skinPivot = vec(pivot);
            joint.base = child->hasName("bone") && support == "base";
            const int index = static_cast<int>(mJoints.size());
            mNames.emplace(joint.name, index);
            std::string aliases;
            child->getAttributeString("aliases", aliases);
            std::istringstream words(aliases);
            for (std::string alias; words >> alias;)
            {
                mNames.emplace(alias, index);
            }
            mJoints.push_back(std::move(joint));
            self(self, child, index);
        }
    };
    if (auto* root = xml.getRoot())
    {
        append(append, root, -1);
    }
    return find("mPelvis") >= 0;
}

bool Rig::captureSelf(const Rig& standard, bool currentOffsets)
{
    *this = standard;
    if (!gAgent.getRegion() || !isAgentAvatarValid() || !gAgentAvatarp->isBuilt())
    {
        return false;
    }
    for (auto& joint : mJoints)
    {
        if (auto* live = gAgentAvatarp->getJoint(joint.name))
        {
            LLUUID source;
            LLVector3 overrideValue;
            const bool hasPosition = live->hasAttachmentPosOverride(overrideValue, source);
            const bool hasScale = live->hasAttachmentScaleOverride(overrideValue, source);
            const auto localPosition = vec(currentOffsets || !hasPosition ? live->getPosition() : live->m_posBeforeOverrides);
            // The live avatar's origin is at the pelvis. The preview uses floor-relative coordinates.
            if (joint.parent < 0) joint.position += localPosition;
            else joint.position = localPosition;
            joint.scale = vec(currentOffsets || !hasScale ? live->getScale() : live->m_scaleBeforeOverrides);
        }
    }
    return true;
}

int Rig::find(const std::string& name) const
{
    const auto it = mNames.find(name);
    return it == mNames.end() ? -1 : it->second;
}

float duration(Motion motion)
{
    switch (motion)
    {
        case Motion::FingerWiggle: return 2.4f;
        case Motion::Run: return 0.82f;
        case Motion::JumpingJacks: return 1.4f;
        default: return 1.f;
    }
}

void Rig::sample(Motion motion, Hand hand, float phase, std::vector<JointPose>& pose) const
{
    pose.resize(mJoints.size());
    const float cycle = phase * F_TWO_PI;
    const float stride = std::sin(cycle);
    const float open = 0.5f - 0.5f * std::cos(cycle);
    const float lift = std::abs(std::sin(cycle));
    const auto turn = [](float degrees, const glm::vec3& axis)
    {
        return glm::angleAxis(glm::radians(degrees), axis);
    };
    const glm::vec3 xAxis(1.f, 0.f, 0.f), yAxis(0.f, 1.f, 0.f), zAxis(0.f, 0.f, 1.f);
    for (std::size_t i = 0; i < mJoints.size(); ++i)
    {
        const Joint& joint = mJoints[i];
        const std::string_view name(joint.name);
        const bool right = name.ends_with("Right");
        const float side = right ? -1.f : 1.f;
        const float swing = side * stride;
        glm::vec3 position = joint.position;
        glm::quat rotation = joint.rotation;
        if (name.starts_with("mShoulder"))
        {
            if (motion == Motion::FingerWiggle)
                rotation *= turn(-10.f * side, xAxis);
            else if (motion == Motion::JumpingJacks)
                rotation *= turn((-79.f + 158.f * open) * side, xAxis);
            else if (motion == Motion::APose)
                rotation *= turn(-35.f * side, xAxis);
            else if (motion != Motion::TPose)
            {
                if (motion == Motion::Run)
                    rotation *= turn(-35.f * swing, yAxis);
                rotation *= turn(-72.f * side, xAxis);
            }
        }
        if (motion == Motion::Run)
        {
            if (name == "mPelvis") position.z += 0.045f * lift;
            if (name == "mTorso") rotation *= turn(-9.f, yAxis) * turn(8.f * stride, zAxis);
            if (name.starts_with("mElbow")) rotation *= turn((-70.f - 13.f * swing) * side, zAxis);
            if (name.starts_with("mHip")) rotation *= turn(-42.f * swing, yAxis);
            if (name.starts_with("mKnee")) rotation *= turn(12.f + 88.f * std::max(0.f, -swing), yAxis);
            if (name.starts_with("mAnkle")) rotation *= turn(-12.f - 24.f * std::max(0.f, -swing), yAxis);
        }
        else if (motion == Motion::JumpingJacks)
        {
            if (name == "mPelvis") position.z += 0.10f * lift;
            if (name.starts_with("mHip")) rotation *= turn(27.f * open * side, xAxis) * turn(-9.f * lift, yAxis);
            if (name.starts_with("mKnee")) rotation *= turn(20.f * lift, yAxis);
            if (name.starts_with("mAnkle")) rotation *= turn(-10.f * lift, yAxis);
        }
        else if (motion == Motion::FingerWiggle && name.starts_with("mHand") &&
                 (hand == Hand::Both || (hand == Hand::Right) == right))
        {
            constexpr std::array<std::string_view, 5> digits{"Thumb", "Index", "Middle", "Ring", "Pinky"};
            const auto digit = std::find_if(digits.begin(), digits.end(),
                                           [&](auto candidate) { return name.substr(5).starts_with(candidate); });
            if (digit != digits.end())
            {
                const int segment = name[5 + digit->size()] - '1';
                const float index = static_cast<float>(digit - digits.begin());
                const float curl = 0.5f - 0.5f * std::cos(cycle - index * 0.71f - segment * 0.26f);
                rotation *= turn(-side * (segment == 0 ? 38.f : 58.f) * curl, xAxis);
                if (segment == 0)
                {
                    rotation *= turn(side * (2.f - index) * 7.f * (1.f - curl), zAxis);
                }
            }
        }

        auto& result = pose[i];
        if (joint.parent >= 0)
        {
            const auto& parent = pose[joint.parent];
            result.position = parent.position + parent.rotation * (position * mJoints[joint.parent].scale);
            result.rotation = parent.rotation * rotation;
        }
        else
        {
            result.position = position;
            result.rotation = rotation;
        }
        result.matrix = glm::scale(glm::translate(glm::mat4(1.f), result.position) *
                                   glm::mat4_cast(result.rotation), joint.scale);
    }
}

ImportedModel standardBody(const Rig& standard)
{
    ImportedModel body;
    const auto& bones = standard.joints();
    std::vector<glm::vec3> pivots(bones.size(), glm::vec3(0.f));
    for (std::size_t i = 0; i < bones.size(); ++i)
    {
        const auto& bone = bones[i];
        if (bone.parent >= 0) pivots[i] = pivots[bone.parent];
        if (bone.base) pivots[i] += bone.skinPivot;
    }
    constexpr std::array<const char*, 3> meshes{"avatar_head.llm", "avatar_upper_body.llm", "avatar_lower_body.llm"};
    for (const char* filename : meshes)
    {
        std::unique_ptr<LLPolyMesh> mesh(LLPolyMesh::getMesh(filename));
        if (!mesh || !mesh->hasWeights()) return {};
        std::vector<bool> used(bones.size(), false);
        for (U32 i = 0; i < mesh->getNumJointNames(); ++i)
        {
            const int index = standard.find(mesh->getJointNames()[i]);
            if (index < 0) return {};
            used[index] = true;
        }
        Surface surface;
        // Classic avatar weights index a depth-first palette containing each skin joint
        // and its closest base ancestor if that ancestor is not already last.
        auto append = [&](int index)
        {
            surface.skin.push_back({index, glm::translate(glm::mat4(1.f), -pivots[index])});
        };
        for (std::size_t i = 0; i < used.size(); ++i)
        {
            if (!used[i]) continue;
            int parent = bones[i].parent;
            while (parent >= 0 && !bones[parent].base) parent = bones[parent].parent;
            if (surface.skin.empty() || surface.skin.back().joint != parent)
            {
                if (parent < 0) surface.skin.push_back({-1, glm::mat4(1.f)});
                else append(parent);
            }
            append(static_cast<int>(i));
        }
        if (surface.skin.empty() || surface.skin.size() > LL_MAX_JOINTS_PER_MESH_OBJECT) return {};
        surface.vertices.resize(mesh->getNumVertices());
        for (U32 i = 0; i < mesh->getNumVertices(); ++i)
        {
            const auto* p = mesh->getCoords()[i].getF32ptr();
            const auto* n = mesh->getNormals()[i].getF32ptr();
            const float packed = mesh->getWeights()[i];
            if (!std::isfinite(packed) || packed < 0.f || packed >= static_cast<float>(surface.skin.size())) return {};
            const auto bone = std::floor(packed);
            const auto fraction = packed - bone;
            if (fraction > 0.f && bone + 1.f >= static_cast<float>(surface.skin.size())) return {};
            surface.vertices[i] = {{p[0], p[1], p[2]}, {n[0], n[1], n[2]},
                                   {bone + std::min(0.9999f, 1.f - fraction), bone + 1.f + fraction, 0.f, 0.f}};
        }
        for (S32 face = 0; face < mesh->getNumFaces(); ++face)
        {
            for (const auto index : mesh->getFaces()[face])
            {
                if (index < 0 || static_cast<U32>(index) >= mesh->getNumVertices()) return {};
                surface.indices.push_back(static_cast<U16>(index));
            }
        }
        body.surfaces.push_back(std::move(surface));
    }
    return body;
}
}
