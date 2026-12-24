// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigmodel.h"
#include "llrprigsubject.h"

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

LLVOAvatar* chosen = nullptr;
}

Subject::Subject(LLVOAvatar* avatar) : mBefore(chosen) { chosen = avatar; }
Subject::~Subject() { chosen = mBefore; }

LLVOAvatar* Subject::avatar()
{
    if (chosen) return chosen->isDead() ? nullptr : chosen;
    return isAgentAvatarValid() ? gAgentAvatarp.get() : nullptr;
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
            joint.volume = child->hasName("collision_volume");
            joint.eulerDegrees = vec(rotation);
            joint.supportBase = support != "extended";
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
    mLivePose.clear();
    mLivePlace.clear();
    mLiveSize.clear();
    mRest.clear();
    auto* avatar = Subject::avatar();
    if (!gAgent.getRegion() || !avatar || !avatar->isBuilt())
    {
        return false;
    }
    if (currentOffsets)
    {
        mRest.reserve(mJoints.size());
        for (const auto& joint : mJoints) mRest.push_back(joint.position);
    }
    for (auto& joint : mJoints)
    {
        if (auto* live = avatar->getJoint(joint.name))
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

bool Rig::captureLivePose()
{
    mLivePose.clear();
    mLivePlace.clear();
    mLiveSize.clear();
    auto* avatar = Subject::avatar();
    if (!gAgent.getRegion() || !avatar || !avatar->isBuilt()) return false;
    mLivePose.reserve(mJoints.size());
    // A rig that follows the avatar reads where every joint is as well: mesh
    // heads move their face bones, and the turns alone would bend the face.
    const bool placed = mRest.size() == mJoints.size();
    if (placed)
    {
        mLivePlace.reserve(mJoints.size());
        mLiveSize.reserve(mJoints.size());
    }
    const auto finite = [](const glm::vec3& value) { return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z); };
    for (std::size_t i = 0; i < mJoints.size(); ++i)
    {
        const auto& joint = mJoints[i];
        glm::quat rotation = joint.rotation;
        glm::vec3 place = joint.position, size = joint.scale;
        if (auto* live = avatar->getJoint(joint.name))
        {
            // Local rotation relative to the parent joint; the pelvis is
            // relative to the avatar, so which way you face doesn't matter.
            const LLQuaternion& q = live->getRotation();
            rotation = glm::quat(q.mQ[VW], q.mQ[VX], q.mQ[VY], q.mQ[VZ]);
            if (placed)
            {
                // The avatar's origin is at the pelvis; the preview's is the floor.
                const auto now = joint.parent < 0 ? mRest[i] + vec(live->getPosition()) : vec(live->getPosition());
                const auto large = vec(live->getScale());
                if (finite(now)) place = now;
                if (finite(large)) size = large;
            }
        }
        mLivePose.push_back(rotation);
        if (placed)
        {
            mLivePlace.push_back(place);
            mLiveSize.push_back(size);
        }
    }
    // With no animation playing (between outfits, or when a stand stops) every
    // joint rests at zero: the T-pose. Then the caller uses the renderer's stand.
    int arms = 0, resting = 0;
    for (std::size_t i = 0; i < mJoints.size(); ++i)
    {
        const std::string_view name(mJoints[i].name);
        if (name != "mShoulderLeft" && name != "mShoulderRight" && name != "mElbowLeft" && name != "mElbowRight") continue;
        ++arms;
        auto* live = avatar->getJoint(mJoints[i].name);
        if (live && std::abs(live->getRotation().mQ[VW]) > .995f) ++resting;
    }
    if (arms == 4 && resting == 4)
    {
        mLivePose.clear();
        mLivePlace.clear();
        mLiveSize.clear();
        return false;
    }
    return true;
}

std::map<std::string, std::string, std::less<>> Rig::aliases() const
{
    std::map<std::string, std::string, std::less<>> names;
    for (const auto& [alias, index] : mNames) names.emplace(alias, mJoints[std::size_t(index)].name);
    return names;
}

Rig Rig::withJointPositions(const std::vector<std::pair<int, glm::vec3>>& positions) const
{
    Rig moved = *this;
    // Its joints are placed by the file now, not by an avatar.
    moved.mRest.clear();
    moved.mLivePlace.clear();
    moved.mLiveSize.clear();
    for (const auto& [joint, position] : positions)
        if (joint >= 0 && std::size_t(joint) < moved.mJoints.size()) moved.mJoints[std::size_t(joint)].position = position;
    return moved;
}

std::vector<JointPose> restPose(const Rig& rig)
{
    std::vector<JointPose> pose;
    rig.sample(Motion::TPose, Hand::Both, 0.f, pose); // the T-pose adds no rotation: the rest skeleton
    return pose;
}

ImportedModel pinToBone(const ImportedModel& model, const Rig& rig, int bone,
                        const glm::vec3& offset, const glm::vec3& turn, float size)
{
    ImportedModel pinned = model;
    if (bone < 0 || bone >= int(rig.joints().size())) return pinned;
    const auto rest = restPose(rig);
    const glm::vec3 centre = (model.boundsMin + model.boundsMax) * .5f;
    const glm::mat4 place = glm::translate(glm::mat4(1.f), rest[std::size_t(bone)].position + offset) *
        glm::mat4_cast(glm::quat(glm::radians(turn))) * glm::scale(glm::mat4(1.f), glm::vec3(std::max(.01f, size))) *
        glm::translate(glm::mat4(1.f), -centre);
    const glm::mat3 normals = glm::transpose(glm::inverse(glm::mat3(place)));
    SkinJoint joint;
    joint.joint = bone;
    joint.inverseBind = glm::inverse(rest[std::size_t(bone)].matrix);
    joint.name = rig.joints()[std::size_t(bone)].name;
    bool first = true;
    for (auto& surface : pinned.surfaces)
    {
        surface.skin = {joint};
        for (auto& vertex : surface.vertices)
        {
            vertex.position = glm::vec3(place * glm::vec4(vertex.position, 1.f));
            vertex.normal = glm::normalize(normals * vertex.normal);
            vertex.weights = {0.9999f, 0.f, 0.f, 0.f};
            pinned.boundsMin = first ? vertex.position : glm::min(pinned.boundsMin, vertex.position);
            pinned.boundsMax = first ? vertex.position : glm::max(pinned.boundsMax, vertex.position);
            first = false;
        }
        surface.unweighted.clear();
    }
    return pinned;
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
        case Motion::Idle: return 4.f;
        case Motion::Wave: return 2.6f;
        case Motion::Walk: return 1.1f;
        case Motion::Fly: return 1.8f;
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
    // Wave: the right arm rises, waves twice, calmly, and comes back down. The
    // waving only runs while the arm is up and starts and ends at the middle of
    // a swing, so nothing snaps; the wrist follows the forearm a beat later.
    const auto ease = [](float x) { x = llclamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); };
    const float raised = motion == Motion::Wave ? ease(phase / .26f) * ease((1.f - phase) / .26f) : 0.f;
    const float waveTime = llclamp((phase - .2f) / .6f, 0.f, 1.f);
    const float waving = motion == Motion::Wave ? std::sin(waveTime * F_TWO_PI * 2.f) * raised * raised : 0.f;
    const float trailing = motion == Motion::Wave ? std::sin(waveTime * F_TWO_PI * 2.f - .7f) * raised * raised : 0.f;
    // Idle: breathing twice a loop, a small weight shift and a look around.
    const float breath = motion == Motion::Idle ? 0.5f - 0.5f * std::cos(cycle * 2.f) : 0.f;
    const float sway = motion == Motion::Idle ? std::sin(cycle) : 0.f;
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
        if (motion == Motion::MyPose && hasLivePose())
        {
            rotation = mLivePose[i];
            // Where the joint is and how large, as the avatar has it right now.
            const bool placed = mLivePlace.size() == mJoints.size() && mLiveSize.size() == mJoints.size();
            if (placed) position = mLivePlace[i];
            auto& held = pose[i];
            if (joint.parent >= 0)
            {
                const auto& parent = pose[joint.parent];
                held.position = parent.position + parent.rotation *
                    (position * (placed ? mLiveSize[std::size_t(joint.parent)] : mJoints[joint.parent].scale));
                held.rotation = parent.rotation * rotation;
            }
            else
            {
                held.position = position;
                held.rotation = rotation;
            }
            held.matrix = glm::scale(glm::translate(glm::mat4(1.f), held.position) * glm::mat4_cast(held.rotation),
                placed ? mLiveSize[i] : joint.scale);
            continue;
        }
        if (name.starts_with("mShoulder"))
        {
            if (motion == Motion::FingerWiggle)
                rotation *= turn(-10.f * side, xAxis);
            else if (motion == Motion::JumpingJacks)
                rotation *= turn((-79.f + 158.f * open) * side, xAxis);
            else if (motion == Motion::APose)
                rotation *= turn(-35.f * side, xAxis);
            else if (motion == Motion::Wave && right)
                // Out to the side and a little forward, about 40 degrees below level,
                // with a small lift on each swing.
                rotation *= turn(15.f * raised, zAxis) * turn(-72.f * side - (34.f + 3.f * std::fabs(waving)) * raised, xAxis);
            else if (motion != Motion::TPose)
            {
                if (motion == Motion::Run)
                    rotation *= turn(-35.f * swing, yAxis);
                if (motion == Motion::Fly)
                    // Arms low beside the body and swept a little back, as if gliding.
                    rotation *= turn(18.f + 2.f * std::sin(cycle + side), yAxis) * turn(-10.f * side, zAxis);
                if (motion == Motion::Walk)
                    // Arms swing opposite the legs, a little further forward than back.
                    rotation *= turn(-26.f * swing - 4.f, yAxis) * turn(3.f * side * (1.f - std::fabs(swing)), zAxis);
                rotation *= turn(-72.f * side, xAxis);
            }
        }
        if (motion == Motion::Idle || motion == Motion::Wave)
        {
            // Arms hang relaxed, not dead straight.
            if (name.starts_with("mElbow") && !(motion == Motion::Wave && right))
                rotation *= turn((-8.f - 2.f * breath) * side, zAxis);
            if (name == "mPelvis") position.y += 0.012f * sway;
            if (name == "mTorso") rotation *= turn(-1.5f * sway, xAxis);
            if (name == "mChest") rotation *= turn(-1.6f * breath, yAxis);
            if (name == "mHead")
                rotation *= turn(7.f * sway, zAxis) * turn(2.5f * std::sin(cycle * 2.f) * (motion == Motion::Idle ? 1.f : 0.f), yAxis) *
                            turn(5.f * raised, xAxis) * turn(-1.5f * waving, zAxis);
            if (motion == Motion::Wave && name == "mTorso") rotation *= turn(-2.5f * raised, xAxis); // leans into the wave a touch
            if (motion == Motion::Wave && right)
            {
                // Forearm up, swinging side to side in front of the shoulder.
                if (name == "mElbowRight") rotation *= turn(-8.f * side * (1.f - raised), zAxis) * turn(-112.f * raised + 24.f * waving, xAxis);
                if (name == "mWristRight") rotation *= turn(14.f * trailing, xAxis) * turn(-6.f * raised, zAxis);
            }
        }
        if (motion == Motion::Walk)
        {
            // A relaxed gait. Each leg's swing lags its hip a little, so the knee
            // folds as the foot leaves the ground and straightens to land; the
            // pelvis rises twice a cycle, shifts over the standing leg and turns
            // with the stride; chest and head turn back so the gaze stays level.
            const float lagged = side * std::sin(cycle - .6f);            // this leg's swing, a little later
            const float reach = std::max(0.f, -lagged);                  // folding through the swing
            const float plant = std::max(0.f, side * std::sin(cycle + .9f)); // pushing off behind
            if (name == "mPelvis")
            {
                position.z += .016f * std::cos(2.f * cycle) - .012f;
                position.y += .018f * std::sin(cycle);
                rotation *= turn(6.f * stride, zAxis) * turn(-3.f * std::sin(cycle), xAxis);
            }
            if (name == "mTorso") rotation *= turn(3.f, yAxis) * turn(-4.f * stride, zAxis) * turn(2.f * std::sin(cycle), xAxis);
            if (name == "mChest") rotation *= turn(-4.f * stride, zAxis) * turn(-1.2f * std::cos(2.f * cycle), yAxis);
            if (name == "mNeck") rotation *= turn(2.f * stride, zAxis);
            if (name == "mHead") rotation *= turn(2.f * stride, zAxis) * turn(1.5f * std::cos(2.f * cycle), yAxis);
            if (name.starts_with("mElbow")) rotation *= turn((-16.f - 14.f * std::max(0.f, -swing)) * side, zAxis);
            if (name.starts_with("mWrist")) rotation *= turn(-6.f * side, zAxis);
            if (name.starts_with("mHip")) rotation *= turn(-26.f * swing, yAxis) * turn(2.f * side, xAxis);
            if (name.starts_with("mKnee")) rotation *= turn(6.f + 52.f * reach * reach + 10.f * plant, yAxis);
            if (name.starts_with("mAnkle")) rotation *= turn(-6.f - 14.f * reach + 12.f * plant, yAxis);
        }
        if (motion == Motion::Fly)
        {
            // A calm, upright glide: leaning forward a little, rising and settling
            // on a slow swell and banking gently side to side. Legs stay together
            // with one knee softly bent and the toes pointed; nothing paddles.
            const float glide = std::sin(cycle), bank = std::sin(cycle + .6f);
            if (name == "mPelvis")
            {
                position.z += .02f * glide;
                rotation *= turn(16.f + 1.5f * std::cos(cycle), yAxis) * turn(3.f * bank, xAxis);
            }
            if (name == "mTorso") rotation *= turn(-3.f, yAxis) * turn(-1.f * bank, xAxis);
            if (name == "mChest") rotation *= turn(-2.f + .8f * glide, yAxis);
            if (name == "mNeck") rotation *= turn(-4.f, yAxis);
            if (name == "mHead") rotation *= turn(-3.f, yAxis) * turn(-1.5f * bank, xAxis); // eyes on the horizon
            if (name.starts_with("mElbow")) rotation *= turn((-14.f - 2.f * glide) * side, zAxis);
            if (name.starts_with("mWrist")) rotation *= turn(-10.f * side, zAxis);
            if (name.starts_with("mHip")) rotation *= turn((right ? 10.f : 4.f) + 1.5f * glide, yAxis) * turn(1.5f * side, xAxis);
            if (name.starts_with("mKnee")) rotation *= turn((right ? 22.f : 6.f) + 2.f * glide, yAxis);
            if (name.starts_with("mAnkle")) rotation *= turn(30.f, yAxis);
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

ImportedModel standardBody(const Rig& standard, bool selfShape)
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
    constexpr std::array meshIDs{LLAvatarAppearanceDefines::MESH_ID_HEAD, LLAvatarAppearanceDefines::MESH_ID_UPPER_BODY,
                                 LLAvatarAppearanceDefines::MESH_ID_LOWER_BODY};
    constexpr std::array skinLayers{LLAvatarAppearanceDefines::TEX_HEAD_BODYPAINT, LLAvatarAppearanceDefines::TEX_UPPER_BODYPAINT,
                                    LLAvatarAppearanceDefines::TEX_LOWER_BODYPAINT};
    for (std::size_t meshIndex = 0; meshIndex < meshes.size(); ++meshIndex)
    {
        std::unique_ptr<LLPolyMesh> reference;
        LLPolyMesh* mesh = nullptr;
        if (selfShape && isAgentAvatarValid())
        {
            mesh = gAgentAvatarp->getSelfPreviewMesh(meshIDs[meshIndex]);
        }
        else
        {
            reference.reset(LLPolyMesh::getMesh(meshes[meshIndex]));
            mesh = reference.get();
        }
        if (!mesh || !mesh->hasWeights()) return {};
        std::vector<bool> used(bones.size(), false);
        for (U32 i = 0; i < mesh->getNumJointNames(); ++i)
        {
            const int index = standard.find(mesh->getJointNames()[i]);
            if (index < 0) return {};
            used[index] = true;
        }
        Surface surface;
        if (selfShape) surface.skinLayer = skinLayers[meshIndex];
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
            const auto& uv = mesh->getTexCoords()[i];
            surface.vertices[i] = {{p[0], p[1], p[2]}, {n[0], n[1], n[2]},
                                   {bone + std::min(0.9999f, 1.f - fraction), fraction > 0.f ? bone + 1.f + fraction : 0.f, 0.f, 0.f},
                                   {uv.mV[0], uv.mV[1]}};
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
