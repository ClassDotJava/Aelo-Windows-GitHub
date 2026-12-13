/** Shared display necklace for the native and Rust renderers. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelochainphysics.h"
#include "v3math.h"
#include <array>
#include <vector>

namespace AeloAccessoryMotion
{
struct Frame
{
    LLVector3 origin, x, y, z;
    LLVector3 rotate(const LLVector3& local) const
    {
        return x * local.mV[0] + y * local.mV[1] + z * local.mV[2];
    }
};
// The back of the collar follows the neck as one unit.
using Frames = std::array<Frame, AeloChain::Solver::count + 3>;
struct Vertex
{
    LLVector3 position, normal, color;
    unsigned int frame;
};
struct Model
{
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
};
int sampleGem(); // -1 when hidden
const Frames& sampleFrames();
const Model& sampleModel();
}
