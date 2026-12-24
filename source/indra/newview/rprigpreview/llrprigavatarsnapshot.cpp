// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigavatarsnapshot.h"
#include "llrprigsubject.h"

#include "llagent.h"
#include "llcontrolavatar.h"
#include "lldrawable.h"
#include "llinventorymodel.h"
#include "llmodel.h"
#include "lltextureentry.h"
#include "llviewerjointattachment.h"
#include "llviewerinventory.h"
#include "llvoavatarself.h"
#include "llvovolume.h"
#include "llvolumemgr.h"
#include "glm/gtc/matrix_transform.hpp"
#include <cstring>

namespace RPRigPreview
{
namespace
{
constexpr std::size_t maxParts = 512; // linked prims in one worn item

// Every part of a worn item the preview can draw: mesh always, and with
// `prims` also ordinary prims and sculpties (flexible prims bend every frame
// and stay out). Linked parts are all visited, not just the root.
bool visitParts(const LLViewerObject* root, bool prims, const auto& visitor)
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
        if (const auto* volume = dynamic_cast<const LLVOVolume*>(object);
            volume && (volume->isMesh() || (prims && !volume->isFlexible())) && !visitor(*volume))
            return false;
        // Last child first onto the stack, so parts come off it in link
        // order: see-through faces stacked on one another keep the order
        // their creator gave them.
        const auto& children = object->getChildren();
        if (remaining.size() + children.size() > maxParts) return false;
        for (auto child = children.rbegin(); child != children.rend(); ++child) remaining.push_back(child->get());
    }
    return true;
}

ImportedModel unavailable(const char* message)
{
    ImportedModel model;
    model.error = message;
    return model;
}

glm::mat4 toGlm(const LLMatrix4& matrix) { return glm::make_mat4(&matrix.mMatrix[0][0]); }

// Something someone else wears, found by the worn object's own id.
LLViewerObject* wornObject(LLVOAvatar& avatar, const LLUUID& id)
{
    for (const auto& [point, attachment] : avatar.mAttachmentPoints)
        if (attachment)
            for (const auto& object : attachment->mAttachedObjects)
                if (object && object->getID() == id) return object.get();
    return nullptr;
}

// Where a part's own vertices sit in the agent frame. Attachments draw as
// active drawables: the render matrix is the root's (no size), and the part's
// relative transform adds its own offset, turn and size. Using the render
// matrix alone piled every linked part onto the root.
bool partWorld(const LLVOVolume& part, glm::mat4& world)
{
    if (part.mDrawable.isNull()) return false;
    world = toGlm(part.getRenderMatrix());
    if (part.mDrawable->isActive())
        world = world * toGlm(part.getRelativeXform());
    else if (!part.isVolumeGlobal())
        world = glm::scale(world, glm::make_vec3(part.getScale().mV));
    return true;
}

// Loading problems make the caller wait and try again; anything else only
// leaves out the one part that has it, so the rest of the item still shows.
// Ignore is a part this kind of capture never draws (an unrigged part in a
// rigged-only capture): it is left out without a note.
enum class Part { Ok, Skip, Wait, Ignore };
}

std::vector<WornMesh> listSelfMeshes(bool includePrims)
{
    std::vector<WornMesh> result;
    auto* avatar = Subject::avatar();
    if (!gAgent.getRegion() || !avatar || !avatar->isBuilt()) return result;
    // Your things are known by their inventory item; someone else's by the worn object.
    const bool mine = avatar->isSelf();
    for (const auto& [point, attachment] : avatar->mAttachmentPoints)
    {
        if (!attachment || attachment->getIsHUDAttachment()) continue;
        for (const auto& object : attachment->mAttachedObjects)
        {
            if (!object || object->isDead() || object->isHUDAttachment()) continue;
            const auto item = mine ? object->getAttachmentItemID() : object->getID();
            const auto* entry = mine ? gInventory.getItem(item) : nullptr;
            if (mine ? !entry : item.isNull()) continue;
            bool drawable = false;
            visitParts(object.get(), includePrims, [&](const LLVOVolume&)
            {
                drawable = true;
                return false;
            });
            if (drawable) result.push_back({item, entry ? entry->getName() : item.asString()});
        }
    }
    std::stable_sort(result.begin(), result.end(), [](const WornMesh& a, const WornMesh& b) { return a.name < b.name; });
    return result;
}

ImportedModel captureSelfMesh(const Rig& rig, const LLUUID& item, bool includeRigid, SnapshotPolicy::Counts limits)
{
    auto* avatar = Subject::avatar();
    if (!gAgent.getRegion() || !avatar || !avatar->isBuilt())
        return unavailable("Your avatar is still loading.");
    const auto* root = avatar->isSelf() ? gAgentAvatarp->getWornAttachment(item) : wornObject(*avatar, item);
    if (!root || root->isDead() || root->isHUDAttachment())
        return unavailable("This mesh is no longer worn. Refresh the list.");

    ImportedModel model;
    LLJoint* anchor = nullptr;
    int anchorIndex = -1;
    if (includeRigid)
        for (const auto& [point, attachment] : avatar->mAttachmentPoints)
            if (attachment && attachment->isObjectAttached(root))
            {
                anchor = attachment->getParent();
                while (anchor && (anchorIndex = rig.find(anchor->getName())) < 0) anchor = anchor->getParent();
                break;
            }
    const bool canPin = includeRigid && anchor && anchorIndex >= 0;
    // Animated mesh moves on its own skeleton, not yours: it is frozen as it
    // looks now and carried by the attachment point.
    const LLControlAvatar* puppet = root->isAnimatedObject() ? root->getControlAvatar() : nullptr;
    const glm::mat4 anchorWorld = canPin ? toGlm(anchor->getWorldMatrix()) : glm::mat4(1.f);
    const glm::mat4 toAnchor = glm::inverse(anchorWorld);

    SnapshotPolicy::Counts used;
    bool hiddenFaces = false, visibleFaces = false, waiting = false, tooBig = false;
    std::size_t skipped = 0;
    const auto capturePart = [&](const LLVOVolume& part) -> Part
    {
        // Which baked textures its faces show is known before the mesh
        // arrives, so the system part under a mesh head or body hides at once.
        for (S32 f = 0; f < part.getNumTEs(); ++f)
            if (const auto* te = part.getTE(static_cast<U8>(f)))
            {
                const auto bake = LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::assetIdToBakedTextureIndex(te->getID());
                if (bake != LLAvatarAppearanceDefines::BAKED_NUM_INDICES) model.bakes |= 1u << static_cast<unsigned>(bake);
            }
        const auto* volume = part.getVolume();
        if (!volume) return Part::Wait;
        const bool mesh = part.isMesh();
        if (mesh && !volume->isMeshAssetLoaded()) return Part::Wait;
        // Read as it is for now; its finest detail replaces it when it arrives.
        if (mesh && LLVolumeLODGroup::getVolumeDetailFromScale(volume->getDetail()) < LLVolumeLODGroup::NUM_LODS - 1) model.coarse = true;
        const auto* skin = mesh ? part.getSkinInfo() : nullptr;
        if (mesh && !skin && !part.isSkinInfoUnavaliable()) return Part::Wait; // weights not arrived yet
        const bool frozen = skin && puppet;
        const bool rigid = !skin || frozen;
        if (rigid && !canPin) return Part::Ignore;
        if (skin && (skin->mJointNames.empty() || skin->mJointNames.size() > LL_MAX_JOINTS_PER_MESH_OBJECT ||
            skin->mInvBindMatrix.size() != skin->mJointNames.size()))
            return Part::Skip;

        // Rigged: one palette entry per skin joint, mapped onto the preview rig.
        // Frozen animated mesh: the puppet's joints as they are right now.
        std::vector<SkinJoint> palette;
        std::vector<glm::mat4> frozenJoints;
        for (std::size_t i = 0; skin && i < skin->mJointNames.size(); ++i)
        {
            glm::mat4 inverseBind = glm::make_mat4(skin->mInvBindMatrix[i].getF32ptr());
            if (frozen)
            {
                auto* joint = const_cast<LLControlAvatar*>(puppet)->getJoint(skin->mJointNames[i]);
                if (!joint) return Part::Skip;
                frozenJoints.push_back(toGlm(joint->getWorldMatrix()) * inverseBind);
                continue;
            }
            int joint = rig.find(skin->mJointNames[i]);
            // Mesh bodies and heads use fitted-mesh joints (BELLY, PELVIS, CHEST,
            // L_UPPER_ARM...) that ride on a skeleton bone. Follow them to that
            // bone and carry their offset and scale, so the body still loads.
            if (joint < 0)
            {
                LLJoint* volumeJoint = avatar->getJoint(skin->mJointNames[i]);
                glm::mat4 local(1.f);
                for (int depth = 0; volumeJoint && joint < 0 && depth < 4; ++depth)
                {
                    const LLVector3& position = volumeJoint->getPosition();
                    const LLVector3& scale = volumeJoint->getScale();
                    local = glm::translate(glm::mat4(1.f), glm::make_vec3(position.mV)) *
                        glm::scale(glm::mat4(1.f), glm::make_vec3(scale.mV)) * local;
                    volumeJoint = volumeJoint->getParent();
                    if (volumeJoint) joint = rig.find(volumeJoint->getName());
                }
                if (joint >= 0) inverseBind = local * inverseBind;
            }
            if (joint < 0) return Part::Skip;
            palette.push_back({joint, inverseBind});
        }

        glm::mat4 place(1.f);
        if (skin) place = glm::make_mat4(skin->mBindShapeMatrix.getF32ptr());
        if (rigid)
        {
            palette.assign(1, {anchorIndex, glm::mat4(1.f)});
            if (!frozen)
            {
                glm::mat4 world;
                if (!partWorld(part, world)) return Part::Wait;
                place = toAnchor * world;
            }
        }
        const auto normalMatrix = glm::transpose(glm::inverse(glm::mat3(place)));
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
                tooBig = true;
                return Part::Skip;
            }
            Surface surface;
            surface.skin = palette;
            surface.rigid = rigid;
            if (te)
            {
                using namespace LLAvatarAppearanceDefines;
                const auto bake = LLAvatarAppearanceDictionary::assetIdToBakedTextureIndex(te->getID());
                if (bake != BAKED_NUM_INDICES && LLAvatarAppearance::getDictionary())
                    surface.bakedTexture = LLAvatarAppearance::getDictionary()->bakedToLocalTextureIndex(bake);
                switch (bake)
                {
                case BAKED_HEAD: surface.skinLayer = TEX_HEAD_BODYPAINT; break;
                case BAKED_UPPER: surface.skinLayer = TEX_UPPER_BODYPAINT; break;
                case BAKED_LOWER: surface.skinLayer = TEX_LOWER_BODYPAINT; break;
                default: break;
                }
                // Every face keeps where it came from: its colour, how
                // see-through it is and how its picture is placed are read
                // from the face itself, baked skin included.
                surface.textureObject = part.getID();
                surface.textureFace = f;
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
                const auto normal = face.mNormals ? glm::make_vec3(face.mNormals[v].getF32ptr()) : glm::vec3(0.f, 0.f, 1.f);
                if (face.mTexCoords)
                    vertex.uv = {face.mTexCoords[v].mV[0], face.mTexCoords[v].mV[1]};
                if (frozen)
                {
                    // Skin it once on the puppet's skeleton, then hold it to the attachment point.
                    const float* packed = face.mWeights[v].getF32ptr();
                    glm::mat4 blend(0.f);
                    float total = 0.f;
                    for (int w = 0; w < 4; ++w)
                    {
                        if (!std::isfinite(packed[w]) || packed[w] < 0.f) continue;
                        const auto index = static_cast<std::size_t>(std::floor(packed[w]));
                        const float weight = packed[w] - std::floor(packed[w]);
                        if (index >= frozenJoints.size() || weight <= 0.f) continue;
                        blend += frozenJoints[index] * weight;
                        total += weight;
                    }
                    if (total <= 0.f && !frozenJoints.empty()) { blend = frozenJoints[0]; total = 1.f; }
                    const glm::mat4 skinned = toAnchor * (blend / std::max(total, 1e-6f)) * place;
                    vertex.position = glm::vec3(skinned * glm::vec4(position, 1.f));
                    vertex.normal = glm::mat3(skinned) * normal;
                    vertex.weights[0] = 0.9999f;
                }
                else
                {
                    vertex.position = glm::vec3(place * glm::vec4(position, 1.f));
                    vertex.normal = normalMatrix * normal;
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
                }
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
        return Part::Ok;
    };
    const bool complete = visitParts(root, includeRigid, [&](const LLVOVolume& part)
    {
        switch (capturePart(part))
        {
        // A part that is still loading no longer holds back the rest of the
        // item (a head never waits for its last eyelash): what has arrived
        // shows now, and the item is read again when the rest is in.
        case Part::Wait: waiting = true; return true;
        case Part::Skip: ++skipped; return !tooBig;
        case Part::Ok:
        case Part::Ignore: return true;
        }
        return true;
    });
    // What is known about the item even when nothing of it can be drawn yet.
    const auto none = [&](const char* message)
    {
        auto empty = unavailable(message);
        empty.pending = waiting;
        empty.coarse = model.coarse;
        empty.bakes = model.bakes;
        return empty;
    };
    if (tooBig) return none("This attachment exceeds the available 3D preview limit.");
    if (!complete) return none("This attachment has too many parts to preview.");
    model.pending = waiting;
    if (skipped)
        model.notes.push_back(std::to_string(skipped) + (skipped == 1 ? " part" : " parts") + " of this item could not be shown in the preview.");
    if (waiting) model.notes.push_back("Part of this item is still loading.");
    // A completely hidden attachment contributes nothing to a full-outfit capture.
    if (model.surfaces.empty() && !(includeRigid && hiddenFaces && !visibleFaces))
        return none(waiting ? "The worn mesh is still loading. Use Refresh worn mesh to try again." :
            skipped ? "This attachment uses bones the preview can't show." : "No loaded rigged surfaces were found on this attachment.");
    return model;
}

std::size_t wornState(const LLUUID& item)
{
    auto* avatar = Subject::avatar();
    if (!gAgent.getRegion() || !avatar || !avatar->isBuilt()) return 0;
    const auto* root = avatar->isSelf() ? gAgentAvatarp->getWornAttachment(item) : wornObject(*avatar, item);
    if (!root || root->isDead()) return 0;
    std::size_t state = 1469598103934665603ull;
    const auto mix = [&](std::size_t value) { state = (state ^ value) * 1099511628211ull; };
    const auto mixNumber = [&](F32 value)
    {
        U32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        mix(bits);
    };
    visitParts(root, true, [&](const LLVOVolume& part)
    {
        mix(std::hash<LLUUID>()(part.getID()));
        const auto* volume = part.getVolume();
        const bool mesh = part.isMesh();
        // Whether its shape and weights have arrived; not how detailed it is
        // right now, which only changes with where your camera is.
        mix(volume ? std::hash<LLUUID>()(volume->getParams().getSculptID()) : 0);
        mix(volume && (!mesh || volume->isMeshAssetLoaded()) ? 1 : 0);
        mix(mesh && part.getSkinInfo() ? 1 : 0);
        // Moved, turned or resized on its attachment point.
        for (int axis = 0; axis < 3; ++axis)
        {
            mixNumber(part.getPosition().mV[axis]);
            mixNumber(part.getScale().mV[axis]);
        }
        for (int axis = 0; axis < 4; ++axis) mixNumber(part.getRotation().mQ[axis]);
        for (S32 f = 0; f < part.getNumTEs(); ++f)
            if (const auto* te = part.getTE(static_cast<U8>(f)))
            {
                mix(SnapshotPolicy::hiddenLegacyFace(te->getColor().mV[3], te->getGLTFRenderMaterial() != nullptr) ? 2 : 1);
                mix(static_cast<std::size_t>(LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::assetIdToBakedTextureIndex(te->getID())));
            }
        return true;
    });
    return state | 1;
}
}
