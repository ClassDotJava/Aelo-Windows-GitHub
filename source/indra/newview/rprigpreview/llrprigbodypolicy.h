// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>

namespace RPRigPreview::BodyPolicy
{
enum Region { Head, Torso, LeftHand, RightHand, LeftFoot, RightFoot, Count };
using Mask = std::array<bool, Count>;
inline int region(std::string_view joint, int fallback)
{
    const bool left = joint.find("Left") != std::string_view::npos;
    if (joint.starts_with("mHand") || joint.starts_with("mWrist")) return left ? LeftHand : RightHand;
    if (joint.starts_with("mFoot") || joint.starts_with("mToe") || joint.starts_with("mAnkle")) return left ? LeftFoot : RightFoot;
    if (joint.starts_with("mHead") || joint.starts_with("mFace") || joint.starts_with("mSkull")) return Head;
    return fallback;
}
struct Extent
{
    std::array<float, 3> low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()}, high{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    unsigned samples = 0;
    void add(float x, float y, float z)
    {
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return;
        const std::array<float, 3> point{x, y, z};
        for (unsigned axis = 0; axis < 3; ++axis) { low[axis] = std::min(low[axis], point[axis]); high[axis] = std::max(high[axis], point[axis]); }
        ++samples;
    }
};
using Coverage = std::array<Extent, Count>;
inline Mask replacements(const Coverage& reference, const Coverage& mesh, const Mask& standard)
{
    Mask result{};
    for (unsigned part = 0; part < Count; ++part)
    {
        if (standard[part] || reference[part].samples < 12 || mesh[part].samples < 24) continue;
        unsigned substantial = 0;
        for (unsigned axis = 0; axis < 3; ++axis)
        {
            const float span = reference[part].high[axis] - reference[part].low[axis];
            const float overlap = std::min(reference[part].high[axis], mesh[part].high[axis]) -
                                  std::max(reference[part].low[axis], mesh[part].low[axis]);
            if (span > .008f && overlap >= span * .62f) ++substantial;
        }
        // A cuff or ankle ring cannot replace a complete hand or foot.
        result[part] = substantial >= (part < LeftHand ? 3u : 2u);
    }
    return result;
}
// For meshes known to be your body (chosen by you or found automatically):
// a region the mesh really covers, with plenty of its surface weighted
// there, hides the system part even when your shape makes the outlines
// differ from the system body's. A body without feet still keeps them.
inline constexpr unsigned declaredSamples = 600;
inline Mask declaredReplacements(const Coverage& reference, const Coverage& mesh, const Mask& standard)
{
    auto result = replacements(reference, mesh, standard);
    for (unsigned part = 0; part < Count; ++part)
        if (!standard[part] && mesh[part].samples >= declaredSamples) result[part] = true;
    // A mesh body (it covers the torso) is worn with an alpha that hides the
    // whole system body, hands and feet included. Only "always show" parts
    // stay; the head stays unless a mesh head covers it.
    if (result[Torso])
        for (const unsigned part : {unsigned(LeftHand), unsigned(RightHand), unsigned(LeftFoot), unsigned(RightFoot)})
            if (!standard[part]) result[part] = true;
    return result;
}
}
