// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llrprigmodel.h"
#include "llrprigbodypolicy.h"
#include "llavatarappearancedefines.h"
#include <algorithm>
#include <cmath>
namespace RPRigPreview {
inline int bodySlot(const Surface& surface, const Vertex& vertex, const Rig& rig, int fallback)
{
    float best = 0.f;
    int slot = fallback;
    for (const auto packed : vertex.weights)
    {
        const auto index = static_cast<std::size_t>(packed);
        const float weight = packed - std::floor(packed);
        if (weight <= best || index >= surface.skin.size() || surface.skin[index].joint < 0) continue;
        const auto& name = rig.joints()[surface.skin[index].joint].name;
        best = weight;
        slot = BodyPolicy::region(name, fallback);
    }
    return slot;
}

inline void filterParts(Surface& surface, const Rig& rig, int slot, const BodyPolicy::Mask& hide)
{
    std::vector<U16> kept;
    kept.reserve(surface.indices.size());
    for (std::size_t index = 0; index + 2 < surface.indices.size(); index += 3)
    {
        int hidden = 0;
        for (std::size_t corner = 0; corner < 3; ++corner)
            hidden += hide[bodySlot(surface, surface.vertices[surface.indices[index + corner]], rig, slot)] ? 1 : 0;
        if (hidden < 2) kept.insert(kept.end(), surface.indices.begin() + index, surface.indices.begin() + index + 3);
    }
    surface.indices = std::move(kept);
}

inline BodyPolicy::Coverage coverage(const ImportedModel& model, const Rig& rig)
{
    BodyPolicy::Coverage result;
    const std::size_t total = model.surfaces.size() + model.hidden.size();
    for (std::size_t index = 0; index < total; ++index)
    {
        const auto& surface = index < model.surfaces.size() ? model.surfaces[index] : model.hidden[index - model.surfaces.size()];
        // An unrigged part (a hat, an earring) rides on one joint: it covers nothing of the body.
        if (surface.rigid) continue;
        const int fallback = surface.skinLayer == LLAvatarAppearanceDefines::TEX_HEAD_BODYPAINT ? 0 : 1;
        for (const auto vertexIndex : surface.indices)
        {
            if (vertexIndex >= surface.vertices.size()) continue;
            const auto& vertex = surface.vertices[vertexIndex];
            auto& extent = result[bodySlot(surface, vertex, rig, fallback)];
            extent.add(vertex.position.x, vertex.position.y, vertex.position.z);
        }
    }
    return result;
}

// What a worn mesh is, judged only by what it covers compared with the
// system body: 0 head, 1 body, 2 hands, 3 feet, or -1 for clothing and
// accessories. A body covers the torso and at least one hand or foot; a
// head is about head-sized (hair and hats are much larger). A shirt or
// trousers alone never count, so the body under clothes is never cut out.
inline int bodyPartKind(const BodyPolicy::Coverage& reference, const BodyPolicy::Coverage& mesh)
{
    using namespace BodyPolicy;
    const auto covers = replacements(reference, mesh, Mask{});
    const auto snug = [&](int part)
    {
        if (mesh[part].samples == 0) return false;
        for (unsigned axis = 0; axis < 3; ++axis)
        {
            const float referenceSpan = reference[part].high[axis] - reference[part].low[axis];
            const float meshSpan = mesh[part].high[axis] - mesh[part].low[axis];
            if (meshSpan > referenceSpan * 1.45f + .02f) return false;
        }
        return true;
    };
    const bool torso = covers[Torso];
    const bool hands = covers[LeftHand] || covers[RightHand];
    const bool feet = covers[LeftFoot] || covers[RightFoot];
    if (torso && (hands || feet)) return 1;
    if (covers[Head] && snug(Head)) return 0;
    if (hands && !torso) return 2;
    if (feet && !torso) return 3;
    return -1;
}

}
