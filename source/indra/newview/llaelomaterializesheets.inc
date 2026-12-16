/** Avoid solid stand-ins for animated weather sheets. SPDX-License-Identifier: LGPL-2.1-only */

namespace
{
bool animatedFace(const LLVOVolume& object, S32 f)
{
    // The network animation is available before the first texture matrix.
    const auto* anim = object.mTextureAnimp;
    return anim && (anim->mMode & LLTextureAnim::ON) && (anim->mFace < 0 || anim->mFace == f);
}

bool usesSheetAlpha(const LLTextureEntry& te, const LLViewerTexture* image)
{
    if (const auto* pbr = te.getGLTFRenderMaterial())
        return pbr->mAlphaMode != LLGLTFMaterial::ALPHA_MODE_OPAQUE;
    if (te.getAlpha() < .999f) return true;
    if (const auto* material = te.getMaterialParams().get())
    {
        const auto mode = material->getDiffuseAlphaMode();
        if (mode == LLMaterial::DIFFUSE_ALPHA_MODE_NONE || mode == LLMaterial::DIFFUSE_ALPHA_MODE_EMISSIVE)
            return false;
        if (mode == LLMaterial::DIFFUSE_ALPHA_MODE_BLEND || mode == LLMaterial::DIFFUSE_ALPHA_MODE_MASK)
            return true;
    }
    const S8 components = image && image->getGLTexture() ? image->getComponents() : 0;
    return components == 2 || components == 4;
}

bool thinSheet(const LLVOVolume& object)
{
    const auto& scale = object.getScale();
    if (!scale.isFinite()) return false;
    std::array<F32, 3> sides{scale.mV[VX], scale.mV[VY], scale.mV[VZ]};
    std::sort(sides.begin(), sides.end());
    return sides[0] > 0.f && sides[0] <= .05f * sides[1];
}

// A voxel shell has no cutout information. Never turn a mask, glass, moving
// UVs, or a material whose alpha mode is still unknown into a wall of cubes.
bool skipWorldFace(const LLVOVolume& object, S32 f)
{
    if (f < 0 || f >= object.getNumTEs()) return true;
    const auto* te = object.getTE(U8(f));
    if (!te || te->hasMedia() || animatedFace(object, f)) return true;
    const auto* asset = dynamic_cast<const LLFetchedGLTFMaterial*>(te->getGLTFMaterial());
    if (asset && asset->isFetching()) return true;
    const auto* face = object.mDrawable && f < object.mDrawable->getNumFaces() ? object.mDrawable->getFace(f) : nullptr;
    if (face && face->hasMedia()) return true;
    if (!te->getGLTFRenderMaterial() && !te->getMaterialID().isNull() && !te->getMaterialParams()) return true;
    const auto* image = face ? face->getTexture() : object.getTEImage(U8(f));
    // A legacy sign can report fully opaque until its first decoded mip.
    // Leave its normal draw alone and omit the optional shell during that gap.
    if (!te->getGLTFRenderMaterial() && !te->getMaterialParams() &&
        (!image || !image->hasGLTexture()) && thinSheet(object)) return true;
    return usesSheetAlpha(*te, image);
}

// Omitting a draw batch is narrower than excluding a face from sampling.
// An ordinary static window, opaque floor or wall keeps its usual renderer.
LLViewerFetchedTexture* pendingSheet(LLFace& face)
{
    const auto* te = face.getTextureEntry();
    if (!te) return nullptr;
    const auto* pbr = te->getGLTFRenderMaterial();
    auto* colour = face.getTexture(pbr ? LLRender::BASECOLOR_MAP : LLRender::DIFFUSE_MAP);
    // Even a low mip has the real silhouette. Leave it bound immediately.
    if (!colour || colour->hasGLTexture() || !face.getDrawable()) return nullptr;
    const auto* object = face.getDrawable()->getVOVolume();
    const S32 f = face.getTEOffset();
    if (!object || object != face.getViewerObject() || f < 0 || f >= object->getNumTEs()) return nullptr;
    const bool moving = animatedFace(*object, f);
    const bool lit = te->getGlow() > 0.f || (pbr ? pbr->mEmissiveColor.lengthSquared() > 0.f : te->getFullbright() != 0);
    if (!moving && !lit) return nullptr;
    const bool alpha = usesSheetAlpha(*te, colour);
    if (!moving && !alpha) return nullptr;
    // A thin card can be oriented on any axis. A thick emitter needs both
    // animation and explicit alpha, since any box has planar faces.
    if (!(moving && alpha) && !thinSheet(*object)) return nullptr;
    auto* image = LLViewerTextureManager::staticCastToFetchedTexture(colour);
    if (!image || image->getFTType() != FTT_DEFAULT || image->getTextureListType() != TEX_LIST_STANDARD ||
        !image->getGLTexture() || !image->isInImageList() || image->getID().isNull() || image->isMissingAsset() ||
        te->hasMedia() || face.hasMedia() || face.isState(LLFace::RIGGED | LLFace::HUD_RENDER)) return nullptr;
    const auto* root = object->getRootEdit();
    if (!root || root->isSelected() || object->isSelected() || root->isAttachment() || root->isHUDAttachment() ||
        object->isReflectionProbe() || object->isAnimatedObject() || object->getID().isNull()) return nullptr;
    return image;
}

// Keep IDs only. Rebuilding a draw map can replace every face in the group.
struct LoadingSheet
{
    LLUUID object, colour;
    S32 face = -1;
    double until = 0.;
    bool timedOut = false;
};
std::array<LoadingSheet, 96> loadingSheets;

void updateLoadingSheets()
{
    const double now = LLFrameTimer::getElapsedSeconds();
    const bool enabled = worldEnabled() && loadingPass() && !gDisconnected;
    for (auto& item : loadingSheets)
    {
        if (item.face < 0) continue;
        auto* object = gObjectList.findObject(item.object);
        auto* drawable = object && !object->isDead() ? object->mDrawable.get() : nullptr;
        if (!drawable || drawable->isDead()) { item = {}; continue; }
        auto* face = item.face < drawable->getNumFaces() && item.face < object->getNumTEs() ?
                     drawable->getFace(item.face) : nullptr;
        auto* image = enabled && face && face->getTEOffset() == item.face ? pendingSheet(*face) : nullptr;
        const bool waiting = image && image->getID() == item.colour;
        if (waiting && now < item.until)
        {
            if (drawable->getEntry() && drawable->isVisible())
                gTextureList.noteVisibleTexture(image, llmax(4096.f, face->getPixelArea()), false);
            continue;
        }
        if (!item.timedOut)
        {
            auto* group = drawable->getSpatialGroup();
            if (group && !group->isDead())
            {
                group->dirtyGeom();
                gPipeline.markRebuild(group);
            }
        }
        // Let a failed or stalled request fall back. A rebuild must not
        // immediately hide the same face again while that asset is pending.
        if (waiting) item.timedOut = true;
        else item = {};
    }
}

void releaseLoadingSheets()
{
    loadingSheets.fill(LoadingSheet{});
}
}

bool deferLoadingSheet(LLFace& face)
{
    if (!worldEnabled() || !on_main_thread()) return false;
    auto* image = pendingSheet(face);
    if (!image || !loadingPass() || gDisconnected || LLPipeline::sShadowRender ||
        AeloRenderer::MainView::replacesWorld()) return false;
    const auto& id = face.getViewerObject()->getID();
    const S32 f = face.getTEOffset();
    LoadingSheet* slot = nullptr;
    for (auto& item : loadingSheets)
    {
        if (item.face < 0)
        {
            if (!slot) slot = &item;
            continue;
        }
        if (item.face != f || item.object != id) continue;
        if (item.colour == image->getID()) return !item.timedOut;
        slot = &item;
        break;
    }
    if (!slot) return false;
    *slot = {id, image->getID(), f, LLFrameTimer::getElapsedSeconds().value() + 8.};
    gTextureList.noteVisibleTexture(image, llmax(4096.f, face.getPixelArea()), false);
    return true;
}
