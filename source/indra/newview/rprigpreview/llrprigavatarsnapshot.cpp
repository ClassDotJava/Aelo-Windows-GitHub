// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigavatarsnapshot.h"

#include "llagent.h"
#include "llinventorymodel.h"
#include "llmodel.h"
#include "llviewerjointattachment.h"
#include "llviewerinventory.h"
#include "llvoavatarself.h"
#include "llvovolume.h"

namespace RPRigPreview
{
namespace
{
constexpr std::size_t maxFaces = 48;
constexpr std::size_t maxParts = 96;
constexpr std::size_t maxVertices = 150000;
constexpr std::size_t maxIndices = 540000;

bool visitMeshes(const LLViewerObject* root, const auto& visitor)
{
    if (!root) return true;
    std::vector<const LLViewerObject*> remaining{root};
    std::size_t parts = 0;
    while (!remaining.empty())
    {
        auto* object = remaining.back();
        remaining.pop_back();
        if (!object || object->isDead()) continue;
        if (++parts > maxParts) return false;
        if (const auto* volume = dynamic_cast<const LLVOVolume*>(object); volume && volume->isMesh() && !visitor(*volume))
            return false;
        for (const auto& child : object->getChildren())
        {
            if (remaining.size() >= maxParts) return false;
            remaining.push_back(child.get());
        }
    }
    return true;
}

ImportedModel unavailable(const char* message)
{
    ImportedModel model;
    model.error = message;
    return model;
}
}

std::vector<WornMesh> listSelfMeshes()
{
    std::vector<WornMesh> result;
    if (!gAgent.getRegion() || !isAgentAvatarValid() || !gAgentAvatarp->isBuilt()) return result;
    for (const auto& [point, attachment] : gAgentAvatarp->mAttachmentPoints)
    {
        if (!attachment || attachment->getIsHUDAttachment()) continue;
        for (const auto& object : attachment->mAttachedObjects)
        {
            if (!object || object->isDead() || object->isHUDAttachment()) continue;
            const auto item = object->getAttachmentItemID();
            const auto* entry = gInventory.getItem(item);
            if (!entry) continue;
            bool hasMesh = false;
            visitMeshes(object.get(), [&](const LLVOVolume&)
            {
                hasMesh = true;
                return false;
            });
            if (hasMesh) result.push_back({item, entry->getName()});
        }
    }
    std::stable_sort(result.begin(), result.end(), [](const WornMesh& a, const WornMesh& b) { return a.name < b.name; });
    return result;
}

ImportedModel captureSelfMesh(const Rig& rig, const LLUUID& item)
{
    if (!gAgent.getRegion() || !isAgentAvatarValid() || !gAgentAvatarp->isBuilt())
        return unavailable("Your avatar is still loading.");
    const auto* root = gAgentAvatarp->getWornAttachment(item);
    if (!root || root->isDead() || root->isHUDAttachment())
        return unavailable("This mesh is no longer worn. Refresh the list.");

    ImportedModel model;
    std::size_t vertices = 0, indices = 0;
    const bool complete = visitMeshes(root, [&](const LLVOVolume& part)
    {
        const auto* volume = part.getVolume();
        if (!volume || !volume->isMeshAssetLoaded())
        {
            model.error = "The worn mesh is still loading. Use Refresh worn mesh to try again.";
            return false;
        }
        const auto* skin = part.getSkinInfo();
        if (!skin)
        {
            if (part.isSkinInfoUnavaliable()) return true;
            model.error = "The worn mesh has no available skin weights yet.";
            return false;
        }
        if (skin->mJointNames.empty() || skin->mJointNames.size() > LL_MAX_JOINTS_PER_MESH_OBJECT ||
            skin->mInvBindMatrix.size() != skin->mJointNames.size())
        {
            model.error = "The worn mesh has unsupported skin data.";
            return false;
        }
        std::vector<SkinJoint> palette;
        palette.reserve(skin->mJointNames.size());
        for (std::size_t i = 0; i < skin->mJointNames.size(); ++i)
        {
            const int joint = rig.find(skin->mJointNames[i]);
            if (joint < 0)
            {
                model.error = "A joint used by this worn mesh is unavailable in Rig Preview.";
                return false;
            }
            palette.push_back({joint, glm::make_mat4(skin->mInvBindMatrix[i].getF32ptr())});
        }
        const glm::mat4 bindShape = glm::make_mat4(skin->mBindShapeMatrix.getF32ptr());
        const auto normalMatrix = glm::transpose(glm::inverse(glm::mat3(bindShape)));
        for (S32 f = 0; f < volume->getNumVolumeFaces(); ++f)
        {
            const auto& face = volume->getVolumeFace(f);
            if (!face.mPositions || !face.mIndices || !face.mWeights || face.mNumIndices <= 0 || face.mNumVertices <= 0)
                continue;
            vertices += static_cast<std::size_t>(face.mNumVertices);
            indices += static_cast<std::size_t>(face.mNumIndices);
            if (vertices > maxVertices || indices > maxIndices || model.surfaces.size() >= maxFaces)
            {
                model.error = "This worn mesh is too large for the preview budget.";
                return false;
            }
            Surface surface;
            surface.skin = palette;
            surface.vertices.resize(face.mNumVertices);
            surface.indices.assign(face.mIndices, face.mIndices + face.mNumIndices);
            for (S32 v = 0; v < face.mNumVertices; ++v)
            {
                auto& vertex = surface.vertices[v];
                const auto position = glm::make_vec3(face.mPositions[v].getF32ptr());
                vertex.position = glm::vec3(bindShape * glm::vec4(position, 1.f));
                const auto normal = face.mNormals ? glm::make_vec3(face.mNormals[v].getF32ptr()) : glm::vec3(0.f, 0.f, 1.f);
                vertex.normal = normalMatrix * normal;
                const auto* weights = face.mWeights[v].getF32ptr();
                float sum = 0.f;
                for (std::size_t w = 0; w < vertex.weights.size(); ++w)
                {
                    const float packed = weights[w];
                    if (!std::isfinite(packed) || packed < 0.f) continue;
                    const float joint = std::floor(packed);
                    if (joint >= static_cast<float>(palette.size())) continue;
                    vertex.weights[w] = packed;
                    sum += packed - joint;
                }
                if (sum <= 0.f) vertex.weights[0] = 0.9999f;
                if (!std::isfinite(glm::dot(vertex.position, vertex.position)) ||
                    !std::isfinite(glm::dot(vertex.normal, vertex.normal)))
                {
                    model.error = "The worn mesh has invalid geometry.";
                    return false;
                }
            }
            if (std::any_of(surface.indices.begin(), surface.indices.end(), [&](U16 index) { return index >= surface.vertices.size(); }))
            {
                model.error = "The worn mesh has invalid triangles.";
                return false;
            }
            model.surfaces.push_back(std::move(surface));
        }
        return true;
    });
    if (!complete && model.error.empty()) return unavailable("This attachment has too many parts to preview.");
    if (!model.error.empty()) return unavailable(model.error.c_str());
    if (model.surfaces.empty()) return unavailable("No loaded rigged surfaces were found on this attachment.");
    return model;
}
}
