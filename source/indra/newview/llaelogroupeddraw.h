/** Grouped shadow draws. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "lldrawpool.h"
#include "llfetchedgltfmaterial.h"
#include "llglheaders.h"
#include "llrender.h"
#include "llspatialpartition.h"
#include "llvertexbuffer.h"
#include "llvoavatar.h"
#include "pipeline.h"
#include <algorithm>
#include <cstddef>
#include <functional>
#include <vector>

// Solid shadow faces need only their shape: no textures and no material.
// So every face that shares a vertex buffer, a position and a culling mode
// goes to the graphics card in one glMultiDrawElements call, instead of one
// draw call per face for each of the four sun shadow layers. Draw order does
// not change a depth-only picture, so faces from every pass are gathered
// first and grouped. Rigged meshes are grouped by avatar and skin as well, so
// each skin's bones are sent once per layer instead of once per pass.
// Cut-outs and see-through faces keep their own path.
namespace AeloGroupedDraw {

// Index buffers start as 16-bit and can switch to 32-bit later. The switch
// halves the index count and keeps the byte size, so the size tells which.
inline GLenum indexType(const LLVertexBuffer& buffer)
{
    return buffer.getIndicesSize() >= 4u * buffer.getNumIndices() ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT;
}

struct Face
{
    LLVOAvatar* avatar = nullptr; // rigged meshes only
    LLMeshSkinInfo* skin = nullptr;
    U64 skinHash = 0;
    LLVertexBuffer* buffer = nullptr;
    const LLMatrix4* matrix = nullptr;
    bool doubleSided = false;
    GLsizei count = 0;
    size_t offset = 0; // in bytes
};

inline bool sameGroup(const Face& a, const Face& b)
{
    return a.avatar == b.avatar && a.skinHash == b.skinHash &&
        a.buffer == b.buffer && a.matrix == b.matrix && a.doubleSided == b.doubleSided;
}

// Avatar and skin first (bones cost the most to change), then buffer, position
// and culling; inside a buffer keep index order.
inline bool drawsBefore(const Face& a, const Face& b)
{
    if (a.avatar != b.avatar) return std::less<>()(a.avatar, b.avatar);
    if (a.skinHash != b.skinHash) return a.skinHash < b.skinHash;
    if (a.buffer != b.buffer) return std::less<>()(a.buffer, b.buffer);
    if (a.matrix != b.matrix) return std::less<>()(a.matrix, b.matrix);
    if (a.doubleSided != b.doubleSided) return a.doubleSided < b.doubleSided;
    return a.offset < b.offset;
}

inline void gather(std::vector<Face>& faces, U32 type, bool gltf, bool rigged)
{
    auto* begin = gPipeline.beginRenderMap(type);
    auto* end = gPipeline.endRenderMap(type);
    for (auto i = begin; i != end; )
    {
        LLDrawInfo* params = *i;
        LLCullResult::increment_iterator(i, end);
        if (!params || !params->mCount || params->mVertexBuffer.isNull()) continue;
        Face face;
        if (rigged)
        {
            face.avatar = params->mAvatar;
            face.skin = params->mSkinInfo;
            if (!face.avatar || !face.skin) continue;
            face.skinHash = face.skin->mHash;
        }
        face.buffer = params->mVertexBuffer.get();
        face.matrix = params->mModelMatrix;
        face.doubleSided = gltf && params->mGLTFMaterial.notNull() && params->mGLTFMaterial->mDoubleSided;
        face.count = (GLsizei)params->mCount;
        face.offset = (size_t)params->mOffset * (indexType(*face.buffer) == GL_UNSIGNED_INT ? 4 : 2);
        faces.push_back(face);
    }
}

// Draws every face of these passes (plus the PBR pass) with the shader that
// is already bound; rigged needs the rigged version of that shader, and draws
// each pass's rigged list (the one right after it). Returns the calls sent.
template <size_t N>
inline U32 drawShadowCasters(const U32 (&types)[N], U32 gltfType, bool rigged)
{
    static std::vector<Face> faces;
    static std::vector<GLsizei> counts;
    static std::vector<const void*> offsets;
    faces.clear();
    const U32 list = rigged ? 1 : 0;
    for (U32 type : types) gather(faces, type + list, false, rigged);
    gather(faces, gltfType + list, true, rigged);
    if (faces.empty()) return 0;

    std::sort(faces.begin(), faces.end(), drawsBefore);

    const LLVOAvatar* lastAvatar = nullptr;
    U64 lastSkin = 0;
    bool skipLastSkin = false;
    U32 calls = 0;
    for (size_t first = 0; first < faces.size(); )
    {
        const Face& head = faces[first];
        counts.clear();
        offsets.clear();
        size_t last = first;
        for (; last < faces.size() && sameGroup(faces[last], head); ++last)
        {
            counts.push_back(faces[last].count);
            offsets.push_back(reinterpret_cast<const void*>(faces[last].offset));
        }

        first = last;

        // Nothing to draw until this skin's bones have loaded.
        if (rigged && !LLRenderPass::uploadMatrixPalette(head.avatar, head.skin, lastAvatar, lastSkin, skipLastSkin))
            continue;

        LLGLDisable cull(head.doubleSided ? GL_CULL_FACE : 0);
        LLRenderPass::applyModelMatrix(head.matrix);
        head.buffer->setBuffer();
        gGL.syncMatrices();
        const GLenum type = indexType(*head.buffer);
        if (counts.size() == 1)
            glDrawElements(GL_TRIANGLES, counts[0], type, offsets[0]);
        else
            glMultiDrawElements(GL_TRIANGLES, counts.data(), type, offsets.data(), (GLsizei)counts.size());
        ++calls;
    }
    return calls;
}

} // namespace AeloGroupedDraw
