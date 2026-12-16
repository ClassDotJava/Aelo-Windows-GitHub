/** Posed attachment samples for the avatar loading grid. SPDX-License-Identifier: LGPL-2.1-only */

// A cloud can already have its geometry even though no draw pass has skinned it
// yet. Reuse this frame's palette when available. Otherwise pose only the sampled
// vertices, leaving the mesh, joint indices and picking octrees untouched.
const LLMatrix4a* attachmentPalette(LLVOAvatar& avatar, const LLMeshSkinInfo& skin,
                                    U32 joints, LLMatrix4a* scratch)
{
    if (!joints || joints > LL_MAX_JOINTS_PER_MESH_OBJECT ||
        skin.mInvBindMatrix.size() < joints || skin.mJointNames.size() < joints) return nullptr;

    const auto found = avatar.mMatrixPaletteCache.find(skin.mHash);
    if (skin.mHash && found != avatar.mMatrixPaletteCache.end() &&
        found->second.mFrame == gFrameCount && found->second.mMatrixPalette.size() == joints)
        return found->second.mMatrixPalette.data();

    for (U32 i = 0; i < joints; ++i)
    {
        LLJoint* joint = skin.mJointNumsInitialized && i < skin.mJointNums.size() && skin.mJointNums[i] >= 0
            ? avatar.getJoint(skin.mJointNums[i]) : avatar.getJoint(skin.mJointNames[i]);
        if (!joint) return nullptr;
        matMulUnsafe(skin.mInvBindMatrix[i], joint->getWorldMatrix4a(), scratch[i]);
    }
    return scratch;
}

// Shared by worn and world meshes. Use the picking mask if it is already
// resident. Loading an effect must never initiate another texture fetch.
bool shellFace(const LLVOVolume& part, S32 f, const LLVolumeFace& face, LLFace*& mask)
{
    const auto* te = part.getTE(U8(f));
    if (!te || !face.mIndices || !face.mPositions || face.mNumVertices < 3 || face.mNumIndices < 3)
        return false;
    const auto* material = te->getGLTFRenderMaterial();
    if (!AurexaShoeContact::visibleFace(te->getColor().mV[3], material != nullptr,
        material && material->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_OPAQUE,
        material ? material->mBaseColor.mV[3] : 1.f)) return false;
    if (material) return true;
    const auto* image = part.getTEImage(U8(f));
    if (te->getID() == IMG_INVISIBLE || (image && image->getID() == IMG_INVISIBLE)) return false;
    if (te->getTexGen() == LLTextureEntry::TEX_GEN_DEFAULT &&
        face.mTexCoords && face.mNormals && f < part.mDrawable->getNumFaces())
    {
        auto* drawFace = part.mDrawable->getFace(f);
        auto* colour = drawFace ? drawFace->getTexture() : nullptr;
        if (colour && colour->hasGLTexture() && colour->getComponents() == 4 &&
            drawFace->getTEOffset() == f) mask = drawFace;
    }
    return true;
}

bool maskedTriangle(const LLVolumeFace& face, const U16* indices, LLFace* mask)
{
    if (!mask) return false;
    const auto* uv = face.mTexCoords;
    const LLVector2 centre = (uv[indices[0]] + uv[indices[1]] + uv[indices[2]]) * (1.f / 3.f);
    const LLVector2 tc = mask->surfaceToTexture(centre, face.mPositions[indices[0]], face.mNormals[indices[0]]);
    return !mask->getTexture()->getMask(tc);
}

void sampleAttachments(LLVOAvatar& avatar, VoxelGrid& grid)
{
    if (grid.full() || !avatar.isBuilt() || avatar.isDead() || avatar.isControlAvatar() ||
        avatar.isUIAvatar() || avatar.isInMuteList() || (avatar.isSelf() && gAgentCamera.cameraMouselook()) ||
        !gPipeline.hasRenderType(LLPipeline::RENDER_TYPE_VOLUME)) return;

    // Collect roots before link children so a single elaborate accessory can't
    // crowd out the wearer's body. All pointers are local to this draw call.
    std::array<LLViewerObject*, 128> parts;
    std::size_t count = 0;
    S32 candidates = 0;
    const auto finished = [&]() { return count == parts.size() || candidates >= 384; };
    const auto add = [&](LLViewerObject* object)
    {
        ++candidates;
        if (!object || object->isDead() || object->isHUDAttachment() || object->getControlAvatar() ||
            !object->mDrawable || object->mDrawable->isDead() ||
            object->mDrawable->isState(LLDrawable::FORCE_INVISIBLE)) return;
        auto* bridge = object->mDrawable->getSpatialBridge();
        if (bridge && !bridge->mDrawableType) return;
        parts[count++] = object;
    };
    for (const auto& item : avatar.mAttachmentPoints)
    {
        if (finished()) break;
        const auto* point = item.second;
        if (!point || point->getIsHUDAttachment()) continue;
        for (const auto& root : point->mAttachedObjects)
        {
            if (finished()) break;
            add(root.get());
        }
    }
    for (std::size_t i = 0; i < count && !finished(); ++i)
        for (const auto& child : parts[i]->getChildren())
        {
            if (finished()) break;
            add(child.get());
        }

    struct Surface
    {
        const LLVOVolume* part;
        const LLVolumeFace* face;
        LLFace* maskFace;
        S32 weight;
    };
    std::array<Surface, 512> candidatesByFace;
    std::size_t used = 0;
    S32 total = 0;
    for (std::size_t i = 0; i < count && used < candidatesByFace.size(); ++i)
    {
        const auto* part = dynamic_cast<const LLVOVolume*>(parts[i]);
        if (!part || part->isReflectionProbe() || part->isAnimatedObjectFast()) continue;
        const auto* volume = part->getVolume();
        const auto* skin = part->getSkinInfo();
        if (!volume || (part->isMesh() && (!volume->isMeshAssetLoaded() ||
            (!skin && !part->isSkinInfoUnavaliable())))) continue;
        // A sculpt's temporary sphere is not part of the outfit.
        if (!part->isMesh() && part->isSculpted() && volume->getSculptLevel() < 0) continue;
        const S32 faces = llmin(volume->getNumVolumeFaces(), S32(part->getNumTEs()));
        for (S32 f = 0; f < faces && used < candidatesByFace.size(); ++f)
        {
            const auto& face = volume->getVolumeFace(f);
            LLFace* mask = nullptr;
            if ((skin && !face.mWeights) || !shellFace(*part, f, face, mask)) continue;
            // Sublinear weight keeps fine hair cards from dominating simpler garments.
            const S32 weight = llmin(256, S32(std::sqrt(F32(face.mNumIndices / 3))));
            candidatesByFace[used++] = {part, &face, mask, weight};
            total += weight;
        }
    }

    LLMatrix4a scratch[LL_MAX_JOINTS_PER_MESH_OBJECT];
    const LLMatrix4a* palette = nullptr;
    const LLMeshSkinInfo* skin = nullptr;
    U32 joints = 0;
    S32 budget = 6200;
    for (std::size_t i = 0; i < used && budget > 0 && !grid.full(); ++i)
    {
        const auto& surface = candidatesByFace[i];
        const auto& face = *surface.face;
        const S32 triangles = face.mNumIndices / 3;
        const S32 samples = llmin(triangles, llmax(1, budget * surface.weight / total));
        total -= surface.weight;
        if (skin != surface.part->getSkinInfo())
        {
            skin = surface.part->getSkinInfo();
            joints = skin ? LLSkinningUtil::getMeshJointCount(skin) : 0;
            palette = skin ? attachmentPalette(avatar, *skin, joints, scratch) : nullptr;
        }
        if (skin && !palette) continue;
        const auto position = [&](U16 index, LLVector3& result)
        {
            if (index >= face.mNumVertices) return false;
            const auto& p = face.mPositions[index];
            if (!skin)
                result = surface.part->volumePositionToAgent(LLVector3(p.getF32ptr()));
            else
            {
                auto packed = face.mWeights[index];
                F32* weights = packed.getF32ptr();
                if (!AurexaShoeContact::validSkinWeights(weights, S32(joints))) return false;
                LLMatrix4a transform;
                LLVector4a bound, posed;
                LLSkinningUtil::getPerVertexSkinMatrix(weights, palette, false, transform, joints);
                skin->mBindShapeMatrix.affineTransform(p, bound);
                transform.affineTransform(bound, posed);
                result = LLVector3(posed.getF32ptr());
            }
            return result.isFinite();
        };
        budget -= samples;
        for (S32 j = 0; j < samples && !grid.full(); ++j)
        {
            const S32 tri = AurexaShoeContact::sampleVertex(triangles, j, samples);
            const U16* indices = face.mIndices + 3 * tri;
            LLVector3 a, b, c;
            if (!position(indices[0], a) || !position(indices[1], b) || !position(indices[2], c)) continue;
            if (maskedTriangle(face, indices, surface.maskFace)) continue;
            grid.triangle(a, b, c);
        }
    }
}
