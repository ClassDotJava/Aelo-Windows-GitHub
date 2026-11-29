// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigavatarsnapshot.h"

#include "llagent.h"
#include "llinventorymodel.h"
#include "llmodel.h"
#include "lltextureentry.h"
#include "llviewerjointattachment.h"
#include "llviewerinventory.h"
#include "llvoavatarself.h"
#include "llvovolume.h"
#include "glm/gtc/matrix_transform.hpp"

namespace RPRigPreview
{
namespace
{
constexpr std::size_t maxParts = 512; // linked prims in one worn item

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

ImportedModel captureSelfMesh(const Rig& rig, const LLUUID& item, bool includeRigid, SnapshotPolicy::Counts limits)
{
    if (!gAgent.getRegion() || !isAgentAvatarValid() || !gAgentAvatarp->isBuilt())
        return unavailable("Your avatar is still loading.");
    const auto* root = gAgentAvatarp->getWornAttachment(item);
    if (!root || root->isDead() || root->isHUDAttachment())
        return unavailable("This mesh is no longer worn. Refresh the list.");

    ImportedModel model;
    LLJoint* anchor = nullptr;
    int anchorIndex = -1;
    if (includeRigid)
        for (const auto& [point, attachment] : gAgentAvatarp->mAttachmentPoints)
            if (attachment && attachment->isObjectAttached(root))
            {
                anchor = attachment->getParent();
                while (anchor && (anchorIndex = rig.find(anchor->getName())) < 0) anchor = anchor->getParent();
                break;
            }
    SnapshotPolicy::Counts used;
    bool hiddenFaces = false, visibleFaces = false;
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
            if (part.isSkinInfoUnavaliable() && !includeRigid) return true;
            if (part.isSkinInfoUnavaliable() && anchorIndex >= 0) {}
            else
            {
            model.error = "The worn mesh has no available skin weights yet.";
            return false;
            }
        }
        if (skin && (skin->mJointNames.empty() || skin->mJointNames.size() > LL_MAX_JOINTS_PER_MESH_OBJECT ||
            skin->mInvBindMatrix.size() != skin->mJointNames.size()))
        {
            model.error = "The worn mesh has unsupported skin data.";
            return false;
        }
        std::vector<SkinJoint> palette;
        palette.reserve(skin ? skin->mJointNames.size() : 1);
        for (std::size_t i = 0; skin && i < skin->mJointNames.size(); ++i)
        {
            int joint = rig.find(skin->mJointNames[i]);
            glm::mat4 inverseBind = glm::make_mat4(skin->mInvBindMatrix[i].getF32ptr());
            // Mesh bodies and heads use fitted-mesh joints (BELLY, PELVIS, CHEST,
            // L_UPPER_ARM...) that ride on a skeleton bone. Follow them to that
            // bone and carry their offset and scale, so the body still loads.
            if (joint < 0)
            {
                LLJoint* volume = gAgentAvatarp->getJoint(skin->mJointNames[i]);
                glm::mat4 local(1.f);
                for (int depth = 0; volume && joint < 0 && depth < 4; ++depth)
                {
                    const LLVector3& position = volume->getPosition();
                    const LLVector3& scale = volume->getScale();
                    local = glm::translate(glm::mat4(1.f), glm::make_vec3(position.mV)) *
                        glm::scale(glm::mat4(1.f), glm::make_vec3(scale.mV)) * local;
                    volume = volume->getParent();
                    if (volume) joint = rig.find(volume->getName());
                }
                if (joint >= 0) inverseBind = local * inverseBind;
            }
            if (joint < 0)
            {
                model.error = "A joint used by this worn mesh is unavailable in Rig Preview.";
                return false;
            }
            palette.push_back({joint, inverseBind});
        }
        glm::mat4 bindShape(1.f);
        if (skin) bindShape = glm::make_mat4(skin->mBindShapeMatrix.getF32ptr());
        else
        {
            if(part.mDrawable.isNull())
            {
                model.error = "A worn attachment is still drawing. Refresh the avatar when it finishes loading.";
                return false;
            }
            const auto world = part.getRenderMatrix();
            const auto& parentWorld = anchor->getWorldMatrix();
            bindShape = glm::inverse(glm::make_mat4(&parentWorld.mMatrix[0][0])) * glm::make_mat4(&world.mMatrix[0][0]);
            if (!part.isVolumeGlobal()) bindShape = glm::scale(bindShape, glm::make_vec3(part.getScale().mV));
            palette.push_back({anchorIndex, glm::mat4(1.f)});
        }
        const auto normalMatrix = glm::transpose(glm::inverse(glm::mat3(bindShape)));
        for (S32 f = 0; f < volume->getNumVolumeFaces(); ++f)
        {
            const auto* te = f < part.getNumTEs() ? part.getTE(static_cast<U8>(f)) : nullptr;
            const bool hiddenFace = te && SnapshotPolicy::hiddenLegacyFace(te->getColor().mV[3], te->getGLTFRenderMaterial() != nullptr);
            if (hiddenFace) hiddenFaces = true; else visibleFaces = true;
            if (hiddenFace && model.hidden.size() >= 1024) continue;
            const auto& face = volume->getVolumeFace(f);
            if (!face.mPositions || !face.mIndices || (skin && !face.mWeights) || face.mNumIndices <= 0 || face.mNumVertices <= 0)
                continue;
            if (!hiddenFace && !SnapshotPolicy::reserve(used, limits,
                {static_cast<std::size_t>(face.mNumVertices), static_cast<std::size_t>(face.mNumIndices), 1}))
            {
                model.error = "This attachment exceeds the available 3D preview limit.";
                return false;
            }
            Surface surface;
            surface.skin = palette;
            if (f < part.getNumTEs())
            {
                if (te)
                {
                    using namespace LLAvatarAppearanceDefines;
                    switch (LLAvatarAppearanceDictionary::assetIdToBakedTextureIndex(te->getID()))
                    {
                    case BAKED_HEAD: surface.skinLayer = TEX_HEAD_BODYPAINT; break;
                    case BAKED_UPPER: surface.skinLayer = TEX_UPPER_BODYPAINT; break;
                    case BAKED_LOWER: surface.skinLayer = TEX_LOWER_BODYPAINT; break;
                    default:
                        if (!LLAvatarAppearanceDictionary::isBakedImageId(te->getID()))
                        {
                            surface.textureObject = part.getID();
                            surface.textureFace = f;
                        }
                        break;
                    }
                }
            }
            surface.vertices.resize(face.mNumVertices);
            surface.indices.assign(face.mIndices, face.mIndices + face.mNumIndices);
            // One broken face (a bad position or a triangle pointing past the
            // vertices) is left out; the rest of the item still shows.
            bool brokenFace = false;
            for (S32 v = 0; v < face.mNumVertices && !brokenFace; ++v)
            {
                auto& vertex = surface.vertices[v];
                const auto position = glm::make_vec3(face.mPositions[v].getF32ptr());
                vertex.position = glm::vec3(bindShape * glm::vec4(position, 1.f));
                const auto normal = face.mNormals ? glm::make_vec3(face.mNormals[v].getF32ptr()) : glm::vec3(0.f, 0.f, 1.f);
                vertex.normal = normalMatrix * normal;
                if (face.mTexCoords)
                    vertex.uv = {face.mTexCoords[v].mV[0], face.mTexCoords[v].mV[1]};
                const auto* weights = skin ? face.mWeights[v].getF32ptr() : nullptr;
                float sum = 0.f;
                for (std::size_t w = 0; w < vertex.weights.size(); ++w)
                {
                    const float packed = weights ? weights[w] : (w == 0 ? .9999f : 0.f);
                    if (!std::isfinite(packed) || packed < 0.f) continue;
                    const float joint = std::floor(packed);
                    if (joint >= static_cast<float>(palette.size())) continue;
                    vertex.weights[w] = packed;
                    sum += packed - joint;
                }
                if (sum <= 0.f) vertex.weights[0] = 0.9999f;
                // Many small items (piercings, jewellery) ship with zero-length
                // normals: give them a usable one instead of rejecting the item.
                const float normalLength = glm::dot(vertex.normal, vertex.normal);
                if (!std::isfinite(normalLength) || normalLength < 1e-12f) vertex.normal = glm::vec3(0.f, 0.f, 1.f);
                if (!std::isfinite(glm::dot(vertex.position, vertex.position))) brokenFace = true;
            }
            if (brokenFace ||
                std::any_of(surface.indices.begin(), surface.indices.end(), [&](U16 index) { return index >= surface.vertices.size(); }))
                continue;
            (hiddenFace ? model.hidden : model.surfaces).push_back(std::move(surface));
        }
        return true;
    });
    if (!complete && model.error.empty()) return unavailable("This attachment has too many parts to preview.");
    if (!model.error.empty()) return unavailable(model.error.c_str());
    // A completely hidden attachment contributes nothing to a full-outfit capture.
    if (model.surfaces.empty() && !(includeRigid && hiddenFaces && !visibleFaces))
        return unavailable("No loaded rigged surfaces were found on this attachment.");
    return model;
}
}
