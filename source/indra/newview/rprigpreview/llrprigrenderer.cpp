// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigrenderer.h"
#include "llrprigsnapshotpolicy.h"
#include "llagentwearables.h"
#include "lllocaltextureobject.h"
#include "llviewerwearable.h"
#include "llviewerobjectlist.h"
#include "llfetchedgltfmaterial.h"
#include "llmaterial.h"
#include "llvoavatarself.h"
#include "llimage.h"

#include "llgl.h"
#include "llrender.h"
#include "llui.h"
#include "lluicolortable.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llstaticstringtable.h"
#include "llframetimer.h"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/type_ptr.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <utility>

namespace RPRigPreview
{
namespace
{
void vertex(const glm::vec3& point)
{
    gGL.vertex3f(point.x, point.y, point.z);
}

void line(const glm::vec3& start, const glm::vec3& end)
{
    vertex(start);
    vertex(end);
}

bool bodyJoint(std::string_view name)
{
    constexpr std::array<std::string_view, 19> prefixes{
        "mPelvis", "mSpine", "mTorso", "mChest", "mNeck", "mHead", "mCollar",
        "mShoulder", "mElbow", "mWrist", "mHand", "mHip", "mKnee", "mAnkle",
        "mFoot", "mToe", "mSkull", "mEye", "mFaceRoot"
    };
    return std::any_of(prefixes.begin(), prefixes.end(), [&](auto prefix) { return name.starts_with(prefix); });
}
}

bool Renderer::resolveTexture(DrawSurface& surface)
{
    if (surface.skinLayer >= 0 || surface.bakedTexture >= 0)
    {
        // The skin you show in-world first: it has your tattoo layers, which is
        // where many skins keep the actual skin tone, and covers every skin
        // channel (ears and bodies on the extra ones too).
        if (surface.bakedTexture >= 0 && isAgentAvatarValid() &&
            gAgentAvatarp->isTextureDefined(static_cast<LLAvatarAppearanceDefines::ETextureIndex>(surface.bakedTexture), 0))
            if (auto* baked = gAgentAvatarp->getTEImage(static_cast<U8>(surface.bakedTexture)); baked && baked->hasGLTexture())
            {
                surface.skinImage = baked;
                return surface.ready = true;
            }
        if (surface.skinLayer < 0)
        {
            if (surface.bakedTexture >= 0 && isAgentAvatarValid()) surface.skinImage = gAgentAvatarp->getTEImage(static_cast<U8>(surface.bakedTexture));
        }
        else
        {
            // Until the in-world skin is ready: the skin layer on its own.
            const auto* wearable = gAgentWearables.getViewerWearable(LLWearableType::WT_SKIN, 0);
            const auto* layer = wearable ? wearable->getLocalTextureObject(surface.skinLayer) : nullptr;
            if (layer) surface.skinImage = layer->getImage();
        }
        if (useBakedSkin && surface.skinLayer >= 0 && isAgentAvatarValid())
        {
            using namespace LLAvatarAppearanceDefines;
            const auto baked = surface.skinLayer == TEX_HEAD_BODYPAINT ? TEX_HEAD_BAKED :
                surface.skinLayer == TEX_UPPER_BODYPAINT ? TEX_UPPER_BAKED : TEX_LOWER_BAKED;
            surface.skinImage = gAgentAvatarp->getTEImage(baked);
        }
    }
    else if (surface.textureFace >= 0 && surface.textureObject.notNull())
    {
        // Mesh bodies, heads and clothes are usually several linked prims:
        // any prim of an attachment counts, not only its root.
        auto* part = gObjectList.findObject(surface.textureObject);
        const auto* root = part ? part->getRootEdit() : nullptr;
        if (part && !part->isDead() && (part->isAttachment() || (root && root->isAttachment())) && surface.textureFace < part->getNumTEs())
        {
            surface.skinImage = part->getTEImage(static_cast<U8>(surface.textureFace));
            if (const auto* te = part->getTE(static_cast<U8>(surface.textureFace)))
            {
                surface.tint = te->getColor();
                surface.tint.mV[VALPHA] = 1.f;
                // PBR items keep their picture and colour in the material, not
                // the face (the face's own texture is a blank placeholder).
                if (auto* pbr = dynamic_cast<LLFetchedGLTFMaterial*>(te->getGLTFRenderMaterial()))
                {
                    if (pbr->mBaseColorTexture.notNull()) surface.skinImage = pbr->mBaseColorTexture;
                    surface.tint = LLColor4(pbr->mBaseColor.mV[0], pbr->mBaseColor.mV[1], pbr->mBaseColor.mV[2], 1.f);
                    surface.cutoff = pbr->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_MASK ? pbr->mAlphaCutoff :
                        pbr->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_BLEND ? .35f : 0.f;
                }
                else if (const auto& material = te->getMaterialParams(); material.notNull())
                {
                    const U8 mode = material->getDiffuseAlphaMode();
                    surface.cutoff = mode == LLMaterial::DIFFUSE_ALPHA_MODE_MASK ? material->getAlphaMaskCutoff() / 255.f :
                        mode == LLMaterial::DIFFUSE_ALPHA_MODE_BLEND ? .35f : 0.f;
                }
                // A plain texture with see-through parts (hair, lace) is blended in-world.
                else if (surface.skinImage.notNull() && surface.skinImage->getComponents() == 4) surface.cutoff = .35f;
            }
        }
    }
    else return surface.ready = true; // Nothing to load: drawn in the plain colour.
    surface.ready = surface.skinImage.notNull() && surface.skinImage->hasGLTexture();
    // Ask for the picture at a useful size if it is still on its way.
    if (!surface.ready)
        if (auto* viewer = dynamic_cast<LLViewerTexture*>(surface.skinImage.get())) viewer->addTextureStats(512.f * 512.f);
    return surface.ready;
}

int Renderer::texturesPending()
{
    int pending = 0;
    for (auto* list : {&mBody, &mWorn, &mSurfaces})
        for (auto& draw : *list)
            if (!draw.ready && !resolveTexture(draw)) ++pending;
    if (pending == 0) return 0;
    invalidate();
    return pending;
}

// All the Studio's self surfaces use skinning, even rigid attachments:
// these have one weight on the joint that carries the object. Keep that
// buffer and freeze the joint palette once. No live avatar is drawn twice
// and no reference to a joint or worn object survives the capture.
class FrozenRig
{
public:
    struct Part
    {
        LLPointer<LLVertexBuffer> geometry;
        LLPointer<LLGLTexture> texture;
        LLColor4 tint;
        F32 cutoff = 0.f;
        std::vector<GLfloat> palette;
    };
    std::vector<Part> parts;
    std::vector<LLPointer<LLViewerTexture>> images;
};

std::shared_ptr<const FrozenRig> Renderer::freezeSelf(const Rig& rig, const LLVector3& origin, std::string& why)
{
    if (mBody.empty() || !isAgentAvatarValid() || !gGLManager.mInited)
    {
        why = "Waiting for your avatar.";
        return {};
    }
    // Use actual world matrices, including the root turn, seat, joint
    // translations and fitted shape. Subtract the agent-local origin before
    // multiplying by the bind matrices to keep the shader palette small.
    const auto relative = glm::translate(glm::mat4(1.f), -glm::make_vec3(origin.mV));
    const auto local = [&](LLJoint* joint) {
        const LLMatrix4& world = joint->getWorldMatrix();
        return relative * glm::make_mat4(&world.mMatrix[0][0]);
    };
    auto* pelvis = gAgentAvatarp->getJoint("mPelvis");
    const int root = rig.find("mPelvis");
    if (!pelvis || root < 0) { why = "Waiting for your pose."; return {}; }
    // Legacy body weights may reference the parent of the pelvis.
    const auto base = glm::translate(local(pelvis->getParent() ? pelvis->getParent() : pelvis),
                                     -rig.joints()[root].skinPivot);
    std::vector<glm::mat4> joints(rig.joints().size());
    std::vector<bool> used(joints.size());
    auto result = std::make_shared<FrozenRig>();
    result->parts.reserve(mBody.size() + mWorn.size());
    std::unordered_set<LLViewerTexture*> seen;
    SnapshotPolicy::Counts counts;
    for (const auto* group : {&mBody, &mWorn})
    {
        for (const auto& src : *group)
        {
            if (src.buffer.isNull() || !src.buffer->getNumVerts() || !src.buffer->getNumIndices()) continue;
            if (src.skin.empty() || src.skin.size() > LL_MAX_JOINTS_PER_MESH_OBJECT ||
                !SnapshotPolicy::reserve(counts, SnapshotPolicy::perOutfit,
                    {std::size_t(src.buffer->getNumVerts()), std::size_t(src.buffer->getNumIndices()), 1}))
            {
                why = "This outfit exceeds the 3D preview limit.";
                return {};
            }
            // Read the current colour and texture, even for faces that the
            // preview has already resolved. An applier can change both.
            DrawSurface face;
            face.textureObject = src.textureObject;
            face.textureFace = src.textureFace;
            face.skinLayer = src.skinLayer;
            face.bakedTexture = src.bakedTexture;
            if (face.skinLayer >= 0 && face.bakedTexture < 0)
            {
                using namespace LLAvatarAppearanceDefines;
                face.bakedTexture = face.skinLayer == TEX_HEAD_BODYPAINT ? TEX_HEAD_BAKED :
                                    face.skinLayer == TEX_UPPER_BODYPAINT ? TEX_UPPER_BAKED : TEX_LOWER_BAKED;
            }
            if (!resolveTexture(face)) { why = "Waiting for your outfit textures."; return {}; }
            auto& part = result->parts.emplace_back();
            part.geometry = src.buffer;
            part.texture = face.skinImage;
            part.tint = face.tint;
            part.cutoff = face.skinLayer >= 0 ? .5f : face.cutoff;
            if (auto* texture = dynamic_cast<LLViewerTexture*>(part.texture.get()); texture && seen.insert(texture).second)
                result->images.emplace_back(texture);
            part.palette.resize(src.skin.size() * 12);
            for (std::size_t index = 0; index < src.skin.size(); ++index)
            {
                const auto& bind = src.skin[index];
                if (bind.joint >= 0)
                {
                    const auto id = std::size_t(bind.joint);
                    if (id >= joints.size()) { why = "This outfit has an unsupported joint."; return {}; }
                    if (!used[id])
                    {
                        auto* joint = gAgentAvatarp->getJoint(rig.joints()[id].name);
                        if (!joint) { why = "Waiting for your avatar skeleton."; return {}; }
                        joints[id] = local(joint);
                        used[id] = true;
                    }
                }
                const auto matrix = (bind.joint < 0 ? base : joints[bind.joint]) * bind.inverseBind;
                auto* values = part.palette.data() + index * 12;
                for (int axis = 0; axis < 3; ++axis)
                {
                    std::copy_n(glm::value_ptr(matrix[axis]), 3, values + axis * 4);
                    values[axis * 4 + 3] = matrix[3][axis];
                }
                if (!std::all_of(values, values + 12, [](F32 n) { return std::isfinite(n); }))
                {
                    why = "Waiting for a valid pose.";
                    return {};
                }
            }
        }
    }
    if (result->parts.empty()) { why = "Waiting for your outfit."; return {}; }
    return result;
}

void drawFrozenRig(const FrozenRig& frozen, const LLVector3& origin, F32 opacity)
{
    auto* program = gObjectPreviewProgram.mRiggedVariant;
    if (!gGLManager.mInited || !program || !program->isComplete() || !LLViewerFetchedTexture::sWhiteImagep) return;
    // Keep detached textures resident while visible, without pinning mip
    // levels or overriding the user's streaming and memory budgets.
    bool ready = true;
    for (const auto& image : frozen.images)
    {
        image->addTextureStats(512.f * 512.f);
        if (!image->hasGLTexture()) ready = false;
    }
    if (!ready) return;
    gGL.flush();
    auto* previous = LLGLSLShader::sCurBoundShaderPtr;
    const auto mode = gGL.getMatrixMode();
    const auto unit = gGL.getCurrentTexUnitIndex();
    auto* tex = gGL.getTexUnit(0);
    const auto texture = tex->getCurrTexture();
    const auto type = tex->getCurrType();
    tex->activate();
    gGL.matrixMode(LLRender::MM_TEXTURE); gGL.pushMatrix(); gGL.loadIdentity();
    gGL.matrixMode(LLRender::MM_MODELVIEW); gGL.pushMatrix();
    gGL.translatef(origin.mV[0], origin.mV[1], origin.mV[2]);
    LLGLDisable cull(GL_CULL_FACE);
    program->bind();
    gGL.syncMatrices();
    const auto savedLightHash = program->mLightHash;
    static constexpr std::array<std::array<float, 4>, 8> lights{{
        {}, {.25f, .65f, .72f, 0.f}, {-.65f, -.36f, .67f, 0.f}, {.25f, -.60f, -.76f, 0.f}, {}, {}, {}, {}
    }};
    static constexpr std::array<std::array<float, 3>, 8> intensities{{
        {}, {.85f, .85f, .85f}, {.62f, .62f, .62f}, {.62f, .62f, .62f}, {}, {}, {}, {}
    }};
    program->uniform4fv(LLShaderMgr::LIGHT_POSITION, 8, lights[0].data());
    program->uniform3fv(LLShaderMgr::LIGHT_DIFFUSE, 8, intensities[0].data());
    static const LLStaticHashedString echo("aelo_echo"), cutoff("aelo_alpha_cutoff");
    program->uniform2f(echo, opacity, LLRenderTarget::getCurrentBoundTarget() ? 1.f : 0.f);
    const auto submit = [&] {
        for (const auto& part : frozen.parts)
        {
            tex->bind(part.texture.notNull() ? part.texture.get() : LLViewerFetchedTexture::sWhiteImagep.get());
            gGL.diffuseColor4fv(part.tint.mV);
            program->uniform1f(cutoff, part.cutoff);
            program->uniformMatrix3x4fv(LLShaderMgr::AVATAR_MATRIX, U32(part.palette.size() / 12), false, part.palette.data());
            auto* buffer = part.geometry.get();
            buffer->setBuffer();
            buffer->drawRange(LLRender::TRIANGLES, 0, buffer->getNumVerts() - 1, buffer->getNumIndices(), 0);
        }
    };
    if (opacity < 1.f)
    {
        // Resolve the nearest visible surface first. Otherwise skin, a
        // shirt and its lining would all blend into the same pixel.
        GLboolean mask[4];
        glGetBooleanv(GL_COLOR_WRITEMASK, mask);
        {
            LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_LEQUAL);
            gGL.setColorMask(false, false);
            submit();
            gGL.setColorMask(mask[0], mask[1], mask[2], mask[3]);
        }
        LLGLDepthTest depth(GL_TRUE, GL_FALSE, GL_EQUAL);
        LLGLEnable blend(GL_BLEND);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        submit();
    }
    else
    {
        LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_LEQUAL);
        LLGLDisable blend(GL_BLEND);
        submit();
    }
    LLVertexBuffer::unbind();
    program->uniform2f(echo, 0.f, 0.f);
    program->uniform1f(cutoff, 0.f);
    program->mLightHash = savedLightHash - 1;
    gGL.popMatrix();
    gGL.matrixMode(LLRender::MM_TEXTURE); gGL.popMatrix();
    if (texture) tex->bindManual(type, texture);
    else tex->unbind(tex->getCurrType());
    gGL.getTexUnit(unit)->activate();
    gGL.matrixMode(mode);
    if (previous) previous->bind();
    else LLGLSLShader::unbind();
}

bool Renderer::setModel(const ImportedModel& model)
{
    if (!prepare(model, mSurfaces)) return false;
    mModelCenter = (model.boundsMin + model.boundsMax) * .5f;
    mModelRadius = glm::length(model.boundsMax - model.boundsMin) * .5f;
    return true;
}

bool Renderer::setBody(const ImportedModel& body)
{
    return !body.surfaces.empty() && prepare(body, mBody);
}

bool Renderer::setWorn(const ImportedModel& worn)
{
    return !worn.surfaces.empty() && prepare(worn, mWorn);
}

void Renderer::clearWorn()
{
    mWorn.clear();
    invalidate();
}

bool Renderer::prepare(const ImportedModel& model, std::vector<DrawSurface>& destination)
{
    std::vector<DrawSurface> surfaces;
    surfaces.reserve(model.surfaces.size());
    for (const auto& source : model.surfaces)
    {
        if (!std::in_range<U32>(source.vertices.size()) || !std::in_range<U32>(source.indices.size()))
            return false;
        const U32 vertexCount = static_cast<U32>(source.vertices.size());
        const U32 indexCount = static_cast<U32>(source.indices.size());
        const bool skinned = !source.skin.empty();
        const U32 mask = LLVertexBuffer::MAP_VERTEX | LLVertexBuffer::MAP_NORMAL | LLVertexBuffer::MAP_TEXCOORD0 |
                         (skinned ? LLVertexBuffer::MAP_WEIGHT4 : 0);
        DrawSurface surface;
        surface.skin = source.skin;
        surface.skinLayer = source.skinLayer;
        surface.bakedTexture = source.bakedTexture;
        surface.textureObject = source.textureObject;
        surface.textureFace = source.textureFace;
        resolveTexture(surface);
        surface.buffer = new LLVertexBuffer(mask);
        if (!surface.buffer->allocateBuffer(vertexCount, indexCount))
            return false;
        LLStrider<LLVector3> points, normals;
        LLStrider<LLVector2> uv;
        LLStrider<LLVector4> weights;
        LLStrider<U16> indices;
        surface.buffer->getVertexStrider(points);
        surface.buffer->getNormalStrider(normals);
        surface.buffer->getTexCoord0Strider(uv);
        surface.buffer->getIndexStrider(indices);
        if (skinned) surface.buffer->getWeight4Strider(weights);
        for (U32 i = 0; i < vertexCount; ++i)
        {
            const auto& vertex = source.vertices[i];
            points[i].setVec(vertex.position.x, vertex.position.y, vertex.position.z);
            normals[i].setVec(vertex.normal.x, vertex.normal.y, vertex.normal.z);
            uv[i].setVec(vertex.uv.x, vertex.uv.y);
            if (skinned) weights[i] = LLVector4(vertex.weights.data());
        }
        std::copy(source.indices.begin(), source.indices.end(), indices.get());
        surface.buffer->unmapBuffer();
        if (&destination == &mSurfaces && skinned)
        {
            surface.vertices = source.vertices;
            surface.indices = source.indices;
            surface.unweighted = source.unweighted;
        }
        surfaces.push_back(std::move(surface));
    }
    destination = std::move(surfaces);
    invalidate();
    return true;
}

void Renderer::clearModel()
{
    mSurfaces.clear();
    mFitModel = false;
    mModelRadius = 0.f;
    invalidate();
}

void Renderer::release()
{
    cancelPixels();
    mTarget.release();
    mPose.clear();
    mBody.clear();
    mSurfaces.clear();
    mWorn.clear();
    mWidth = mHeight = 0;
    invalidate();
}

void Renderer::setView(View view)
{
    mView = view;
    mFitModel = false;
    mPan = glm::vec3(0.f);
    mYaw = 0.f;
    mPitch = 0.07f;
    mDistance = 3.4f;
    switch (view)
    {
        case View::Back: mYaw = F_PI; break;
        case View::Left: mYaw = F_PI_BY_TWO; break;
        case View::Right: mYaw = -F_PI_BY_TWO; break;
        case View::Top: mPitch = F_PI_BY_TWO - 0.01f; break;
        case View::Bottom: mPitch = -F_PI_BY_TWO + 0.01f; break;
        case View::Hands:
            mPitch = 0.50f;
            mDistance = 2.6f;
            break;
        case View::LeftHand:
        case View::RightHand:
            mPitch = 0.60f;
            mDistance = 0.63f;
            break;
        case View::Feet:
            mYaw = 0.5f;
            mPitch = 0.32f;
            mDistance = 1.25f;
            break;
        default: break;
    }
    invalidate();
}

// The weights view's colours: a ramp from deep blue (no pull) through cyan and
// amber to red (follows the joint fully), and a solid amber row for vertices
// that have no weights at all. The ramp is u, the row is v.
bool Renderer::buildHeat(DrawSurface& surface, int joint)
{
    if (surface.vertices.empty()) return false;
    if (surface.heatJoint == joint && surface.heat.notNull()) return true;
    int slot = -1;
    for (std::size_t i = 0; i < surface.skin.size(); ++i)
        if (surface.skin[i].joint == joint) slot = int(i);
    const U32 count = U32(surface.vertices.size()), indexCount = U32(surface.indices.size());
    LLPointer<LLVertexBuffer> buffer = new LLVertexBuffer(LLVertexBuffer::MAP_VERTEX | LLVertexBuffer::MAP_NORMAL |
        LLVertexBuffer::MAP_TEXCOORD0 | LLVertexBuffer::MAP_WEIGHT4);
    if (!buffer->allocateBuffer(count, indexCount)) return false;
    LLStrider<LLVector3> points, normals;
    LLStrider<LLVector2> uv;
    LLStrider<LLVector4> weights;
    LLStrider<U16> indices;
    buffer->getVertexStrider(points);
    buffer->getNormalStrider(normals);
    buffer->getTexCoord0Strider(uv);
    buffer->getWeight4Strider(weights);
    buffer->getIndexStrider(indices);
    for (U32 i = 0; i < count; ++i)
    {
        const auto& vertex = surface.vertices[i];
        float pull = 0.f;
        for (float packed : vertex.weights)
            if (packed > 0.f && slot >= 0 && int(std::floor(packed)) == slot) pull += packed - std::floor(packed);
        const bool none = i < surface.unweighted.size() && surface.unweighted[i];
        points[i].setVec(vertex.position.x, vertex.position.y, vertex.position.z);
        normals[i].setVec(vertex.normal.x, vertex.normal.y, vertex.normal.z);
        uv[i].setVec(llclamp(pull, 0.f, 1.f) * .98f + .01f, none ? .75f : .25f);
        weights[i] = LLVector4(vertex.weights.data());
    }
    std::copy(surface.indices.begin(), surface.indices.end(), indices.get());
    buffer->unmapBuffer();
    surface.heat = buffer;
    surface.heatJoint = joint;
    return true;
}

int Renderer::pickJoint(int x, int y) const
{
    if (mPose.empty() || mLogicalWidth <= 0 || mLogicalHeight <= 0) return -1;
    int best = -1;
    float bestDistance = 18.f * 18.f;
    for (int i : mPickable)
    {
        if (i < 0 || std::size_t(i) >= mPose.size()) continue;
        const glm::vec4 clip = mViewProjection * glm::vec4(mPose[std::size_t(i)].position, 1.f);
        if (clip.w <= 0.f) continue;
        const float sx = (clip.x / clip.w * .5f + .5f) * float(mLogicalWidth);
        const float sy = (clip.y / clip.w * .5f + .5f) * float(mLogicalHeight);
        const float distance = (sx - float(x)) * (sx - float(x)) + (sy - float(y)) * (sy - float(y));
        if (distance < bestDistance) { bestDistance = distance; best = i; }
    }
    return best;
}

void Renderer::fitModel()
{
    if (mSurfaces.empty()) return;
    setView(View::Front);
    mFitModel = true;
    invalidate();
}

void Renderer::framePortrait()
{
    if (mSurfaces.empty()) return;
    setView(View::Front);
    mFitModel = true;
    mYaw = -.32f;
    mPitch = .06f;
    mDistance = 1.8f;
    mPan = glm::vec3(0.f, 0.f, .2f);
    invalidate();
}

void Renderer::orbit(float x, float y)
{
    mYaw = std::remainder(mYaw - x * 0.01f, F_TWO_PI);
    mPitch = llclamp(mPitch - y * 0.01f, -1.56f, 1.56f);
    invalidate();
}

void Renderer::pan(float x, float y)
{
    const glm::vec3 horizontal(-std::sin(mYaw), std::cos(mYaw), 0.f);
    mPan -= horizontal * (x * 0.0015f * mDistance);
    mPan.z -= y * 0.0015f * mDistance;
    invalidate();
}

void Renderer::matchView(const Renderer& reference)
{
    if (mView == reference.mView && mPan == reference.mPan && mYaw == reference.mYaw &&
        mPitch == reference.mPitch && mDistance == reference.mDistance &&
        mModelCenter == reference.mModelCenter && mFitModel == reference.mFitModel &&
        mModelRadius == reference.mModelRadius && lighting == reference.lighting &&
        background == reference.background && showBody == reference.showBody) return;
    mView = reference.mView;
    mPan = reference.mPan;
    mYaw = reference.mYaw;
    mPitch = reference.mPitch;
    mDistance = reference.mDistance;
    mFitModel = reference.mFitModel;
    mModelCenter = reference.mModelCenter;
    mModelRadius = reference.mModelRadius;
    background = reference.background;
    lighting = reference.lighting;
    showBody = reference.showBody;
    invalidate();
}

void Renderer::zoom(int clicks)
{
    mDistance = llclamp(mDistance * std::pow(1.12f, static_cast<float>(clicks)), mFitModel ? .55f : .17f, 20.f);
    invalidate();
}

bool Renderer::draw(int width, int height, const Rig& rig, Motion motion, Hand hand, float phase, bool composite, bool physicalPixels)
{
    if (!gGLManager.mInited || !gUIProgram.isComplete() || !LLViewerFetchedTexture::sWhiteImagep ||
        width <= 0 || height <= 0 || rig.joints().empty())
        return false;
    const auto& scale = LLUI::getScaleFactor();
    const int maxSize = llclamp(gGLManager.mGLMaxTextureSize, 1, 4096);
    const int physicalWidth = llclamp(ll_round(width * (physicalPixels ? 1.f : scale.mV[0])), 1, maxSize);
    const int physicalHeight = llclamp(ll_round(height * (physicalPixels ? 1.f : scale.mV[1])), 1, maxSize);
    mLogicalWidth = width;
    mLogicalHeight = height;
    auto& colors = LLUIColorTable::instance();
    const LLColor4 surface = colors.getColor("AurexaOrbitSurface").get();
    const LLColor4 ink = colors.getColor("AurexaOrbitText").get();
    const LLColor4 accent = colors.getColor("AurexaOrbitAccent").get();
    auto* texture = gGL.getTexUnit(0);
    const U32 oldUnit = gGL.getCurrentTexUnitIndex();
    const U32 oldTexture = texture->getCurrTexture();
    const auto oldType = texture->getCurrType();
    auto restoreTexture = [&]()
    {
        if (oldTexture) texture->bindManual(oldType, oldTexture);
        else texture->unbind(texture->getCurrType());
        gGL.getTexUnit(oldUnit)->activate();
    };
    if(!LLGLSLShader::sCurBoundShaderPtr)gUIProgram.bind();
    gGL.flush();
    if (!mTarget.isComplete() || physicalWidth != mWidth || physicalHeight != mHeight)
    {
        mTarget.release();
        mWidth = physicalWidth;
        mHeight = physicalHeight;
        if (!mTarget.allocate(mWidth, mHeight, GL_RGBA8, true))
        {
            mTarget.release();
            restoreTexture();
            return false;
        }
        mDirty = true;
    }
    if (const F64 now = LLFrameTimer::getElapsedSeconds(); now >= mNextTextureCheck)
    {
        mNextTextureCheck = now + .5;
        for (auto* list : {&mBody, &mWorn, &mSurfaces})
            for (auto& draw : *list)
                if (!draw.ready && resolveTexture(draw)) mDirty = true;
    }
    if (mDirty || mSurface != surface || mInk != ink || mAccent != accent)
    {
        render(rig, motion, hand, phase, surface, ink, accent);
        mSurface = surface;
        mInk = ink;
        mAccent = accent;
        mDirty = false;
    }
    if (!composite) { restoreTexture(); return true; }
    mTarget.bindTexture(0, 0);
    gGL.color4fv(LLColor4::white.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.texCoord2f(0.f, 0.f); gGL.vertex2f(0.f, 0.f);
    gGL.texCoord2f(1.f, 0.f); gGL.vertex2f(static_cast<F32>(width), 0.f);
    gGL.texCoord2f(0.f, 1.f); gGL.vertex2f(0.f, static_cast<F32>(height));
    gGL.texCoord2f(1.f, 1.f); gGL.vertex2f(static_cast<F32>(width), static_cast<F32>(height));
    gGL.end();
    gGL.flush();
    restoreTexture();
    return true;
}

void Renderer::turn(float fraction)
{
    mYaw = std::remainder(fraction * F_TWO_PI, F_TWO_PI);
    invalidate();
}

void Renderer::setCamera(float yaw, float pitch, float distance, const glm::vec3& center)
{
    mView = View::Front;
    mFitModel = false;
    mYaw = std::remainder(yaw, F_TWO_PI);
    mPitch = llclamp(pitch, -1.56f, 1.56f);
    mDistance = llmax(.05f, distance);
    mPan = center - glm::vec3(0.f, 0.f, 1.f); // the front view looks at (0, 0, 1)
    invalidate();
}

LLPointer<LLImageRaw> Renderer::pixelsNow()
{
    if (!mTarget.isComplete() || mWidth <= 0 || mHeight <= 0) return {};
    LLPointer<LLImageRaw> raw = new LLImageRaw(static_cast<U16>(mWidth), static_cast<U16>(mHeight), 4);
    if (raw->isBufferInvalid()) return {};
    GLint read = 0, pack = 0, alignment = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
    mTarget.bindTarget();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, LLRenderTarget::sCurFBO);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, mWidth, mHeight, GL_RGBA, GL_UNSIGNED_BYTE, raw->getData());
    mTarget.flush();
    glPixelStorei(GL_PACK_ALIGNMENT, alignment);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(pack));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read));
    return raw;
}

void Renderer::cancelPixels()
{
    if (mFence) { glDeleteSync(mFence); mFence = nullptr; }
    if (mReadback) { glDeleteBuffers(1, &mReadback); mReadback = 0; }
}

bool Renderer::queuePixels()
{
    if (mFence || !mTarget.isComplete() || mWidth > 1024 || mHeight > 1024) return false;
    GLint read = 0, draw = 0, pack = 0, alignment = 0, row = 0, skipRows = 0, skipPixels = 0;
    GLint viewport[4]{};
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glGetIntegerv(GL_PACK_ALIGNMENT, &alignment); glGetIntegerv(GL_PACK_ROW_LENGTH, &row);
    glGetIntegerv(GL_PACK_SKIP_ROWS, &skipRows); glGetIntegerv(GL_PACK_SKIP_PIXELS, &skipPixels);
    mTarget.bindTarget();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, LLRenderTarget::sCurFBO);
    if (!mReadback) glGenBuffers(1, &mReadback);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, mReadback);
    glBufferData(GL_PIXEL_PACK_BUFFER, mWidth * mHeight * 4, nullptr, GL_STREAM_READ);
    glPixelStorei(GL_PACK_ALIGNMENT, 1); glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glPixelStorei(GL_PACK_SKIP_ROWS, 0); glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    glReadPixels(0, 0, mWidth, mHeight, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    mFence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    mTarget.flush();
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(pack));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(draw));
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glPixelStorei(GL_PACK_ALIGNMENT, alignment); glPixelStorei(GL_PACK_ROW_LENGTH, row);
    glPixelStorei(GL_PACK_SKIP_ROWS, skipRows); glPixelStorei(GL_PACK_SKIP_PIXELS, skipPixels);
    return mFence != nullptr;
}

LLPointer<LLImageRaw> Renderer::collectPixels(bool& failed)
{
    failed = false;
    if (!mFence) return {};
    const auto ready = glClientWaitSync(mFence, 0, 0);
    if (ready == GL_TIMEOUT_EXPIRED) return {};
    glDeleteSync(mFence); mFence = nullptr;
    if (ready == GL_WAIT_FAILED) { failed = true; return {}; }
    LLPointer<LLImageRaw> raw = new LLImageRaw(static_cast<U16>(mWidth), static_cast<U16>(mHeight), 4);
    if (raw->isBufferInvalid()) { failed = true; return {}; }
    GLint pack = 0; glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, mReadback);
    const auto* pixels = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, raw->getDataSize(), GL_MAP_READ_BIT);
    if (pixels) std::memcpy(raw->getData(), pixels, static_cast<std::size_t>(raw->getDataSize()));
    const bool copied = pixels && glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(pack));
    if (!copied) { failed = true; return {}; }
    return raw;
}

void Renderer::render(const Rig& rig, Motion motion, Hand hand, float phase,
                      const LLColor4& surface, const LLColor4& ink, const LLColor4& accent)
{
    rig.sample(motion, hand, phase, mPose);
    auto* shader = LLGLSLShader::sCurBoundShaderPtr;
    auto* tex = gGL.getTexUnit(0);
    GLfloat clear[4];
    GLint viewport[4];
    GLboolean colorMask[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
    mTarget.bindTarget();
    {
        LLGLDisable scissor(GL_SCISSOR_TEST), blend(GL_BLEND), cull(GL_CULL_FACE);
        LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_LEQUAL);
        gGL.setColorMask(true, true);
        glClearColor(surface.mV[0], surface.mV[1], surface.mV[2], background == Background::Transparent ? 0.f : 1.f);
        if (background == Background::Transparent) glClearColor(0.f, 0.f, 0.f, 0.f);
        mTarget.clear();

        gGL.pushUIMatrix();
        gGL.loadUIIdentity();
        gGL.matrixMode(LLRender::MM_PROJECTION); gGL.pushMatrix();
        gGL.matrixMode(LLRender::MM_MODELVIEW); gGL.pushMatrix();
        gGL.matrixMode(LLRender::MM_TEXTURE); gGL.pushMatrix(); gGL.loadIdentity();
        if (background == Background::Gradient)
        {
            LLGLDepthTest noDepth(GL_FALSE, GL_FALSE);
            gGL.matrixMode(LLRender::MM_PROJECTION); gGL.loadIdentity();
            gGL.matrixMode(LLRender::MM_MODELVIEW); gGL.loadIdentity();
            gUIProgram.bind();
            tex->bind(LLViewerFetchedTexture::sWhiteImagep.get());
            gGL.begin(LLRender::TRIANGLE_STRIP);
            gGL.color4fv(surface.mV); gGL.vertex2f(-1.f, -1.f); gGL.vertex2f(1.f, -1.f);
            const auto top = lerp(surface, accent, 0.19f);
            gGL.color4fv(top.mV); gGL.vertex2f(-1.f, 1.f); gGL.vertex2f(1.f, 1.f);
            gGL.end();
            gGL.flush();
        }
        glm::vec3 center(0.f, 0.f, 1.f);
        if (mView == View::Hands) center.z = 1.46f;
        if (mView == View::Feet) center.z = .12f;
        if (mView == View::LeftHand || mView == View::RightHand)
        {
            const int wrist = rig.find(mView == View::LeftHand ? "mWristLeft" : "mWristRight");
            const int finger = rig.find(mView == View::LeftHand ? "mHandMiddle3Left" : "mHandMiddle3Right");
            if (wrist >= 0 && finger >= 0) center = (mPose[wrist].position + mPose[finger].position) * 0.5f;
        }
        if (mFitModel) center = mModelCenter;
        center += mPan * (mFitModel ? std::max(.015f, mModelRadius) : 1.f);
        const glm::vec3 direction(std::cos(mPitch) * std::cos(mYaw), std::cos(mPitch) * std::sin(mYaw), std::sin(mPitch));
        const float aspect = static_cast<float>(mWidth) / mHeight;
        const float radius = std::max(.015f, mModelRadius);
        const float fitting = std::max(.1f, std::min(1.f, aspect));
        const float distance = mFitModel ? radius * mDistance / fitting :
            mView == View::Hands ? mDistance / std::max(.45f, std::min(1.f, aspect)) : mDistance;
        const glm::mat4 projection = glm::perspective(glm::radians(41.f), aspect,
            mFitModel ? std::max(.001f, distance * .001f) : .015f,
            mFitModel ? std::max(80.f, distance + radius * 4.f) : 80.f);
        const glm::mat4 view = glm::lookAt(center + direction * distance, center, glm::vec3(0.f, 0.f, 1.f));
        gGL.matrixMode(LLRender::MM_PROJECTION); gGL.loadMatrix(glm::value_ptr(projection));
        gGL.matrixMode(LLRender::MM_MODELVIEW); gGL.loadMatrix(glm::value_ptr(view));
        mViewProjection = projection * view;
        mPickable.clear();
        for (std::size_t i = 0; i < rig.joints().size(); ++i)
            if (bodyJoint(rig.joints()[i].name)) mPickable.push_back(int(i));
        gUIProgram.bind();
        tex->bind(LLViewerFetchedTexture::sWhiteImagep.get());
        if (background == Background::Grid)
        {
            gGL.color4fv(lerp(surface, ink, 0.22f).mV);
            gGL.begin(LLRender::LINES);
            for (int i = -8; i <= 8; ++i)
            {
                const float position = i * 0.25f;
                line({position, -2.f, 0.f}, {position, 2.f, 0.f});
                line({-2.f, position, 0.f}, {2.f, position, 0.f});
            }
            gGL.end();
            gGL.flush();
        }
        if (weightJoint >= 0 && mHeatRamp.isNull())
        {
            LLPointer<LLImageRaw> ramp = new LLImageRaw(256, 4, 3);
            if (auto* pixels = ramp->getData())
            {
                const std::array<std::array<float, 4>, 4> stops{{{0.f, .17f, .23f, .56f}, {.45f, .24f, .69f, .79f},
                                                                 {.72f, .95f, .71f, .36f}, {1.f, .94f, .35f, .35f}}};
                for (int x = 0; x < 256; ++x)
                {
                    const float t = float(x) / 255.f;
                    std::size_t k = 0;
                    while (k + 2 < stops.size() && t > stops[k + 1][0]) ++k;
                    const float f = llclamp((t - stops[k][0]) / std::max(.001f, stops[k + 1][0] - stops[k][0]), 0.f, 1.f);
                    for (int y = 0; y < 4; ++y)
                    {
                        U8* p = pixels + (y * 256 + x) * 3;
                        for (int c = 0; c < 3; ++c)
                        {
                            const float value = y >= 2 ? std::array<float, 3>{.95f, .71f, .36f}[std::size_t(c)]
                                                       : stops[k][std::size_t(c) + 1] + (stops[k + 1][std::size_t(c) + 1] - stops[k][std::size_t(c) + 1]) * f;
                            p[c] = U8(llclamp(value, 0.f, 1.f) * 255.f);
                        }
                    }
                }
                mHeatRamp = LLViewerTextureManager::getLocalTexture(ramp.get(), false);
                if (mHeatRamp.notNull())
                {
                    mHeatRamp->setAddressMode(LLTexUnit::TAM_CLAMP);
                    mHeatRamp->setFilteringOption(LLTexUnit::TFO_BILINEAR);
                }
            }
        }
        if (gObjectPreviewProgram.isComplete())
        {
            constexpr std::size_t paletteSize = LL_MAX_JOINTS_PER_MESH_OBJECT;
            std::array<GLfloat, paletteSize * 12> palette{};
            const float key = lighting == Lighting::HighContrast ? 1.f : 0.85f;
            const float fill = lighting == Lighting::HighContrast ? 0.08f : 0.62f;
            const float broad = lighting == Lighting::Flat ? 0.9f : fill;
            const std::array<std::array<float, 4>, 8> lights{{
                {}, {0.25f, 0.65f, 0.72f, 0.f}, {-0.65f, -0.36f, 0.67f, 0.f},
                {0.25f, -0.60f, -0.76f, 0.f}, {}, {}, {}, {}
            }};
            const float warm = lighting == Lighting::Daylight ? 0.84f : 1.f;
            const std::array<std::array<float, 3>, 8> intensities{{
                {}, {key, key * warm, key * warm}, {broad, broad, broad}, {fill, fill, fill}, {}, {}, {}, {}
            }};
            const auto drawSurfaces = [&](std::vector<DrawSurface>& surfaces, const LLColor4& material, bool item = false)
            {
                for (auto& draw : surfaces)
                {
                    const bool skinned = !draw.skin.empty();
                    const bool heat = item && weightJoint >= 0 && mHeatRamp.notNull() && skinned && buildHeat(draw, weightJoint);
                    auto* active = skinned ? gObjectPreviewProgram.mRiggedVariant : &gObjectPreviewProgram;
                    if (!active || !active->isComplete()) continue;
                    active->bind();
                    gGL.syncMatrices();
                    const auto savedLightHash = active->mLightHash;
                    active->uniform4fv(LLShaderMgr::LIGHT_POSITION, 8, lights[0].data());
                    active->uniform3fv(LLShaderMgr::LIGHT_DIFFUSE, 8, intensities[0].data());
                    const bool textured = draw.skinImage.notNull() && draw.skinImage->hasGLTexture();
                    // Untextured or still loading: a neutral tone, never the theme's ink.
                    LLColor4 colour = textured ? draw.tint : (draw.textureObject.notNull() || draw.skinLayer >= 0 ? LLColor4(.74f, .72f, .7f, 1.f) * draw.tint : material);
                    if (heat) colour = LLColor4::white;
                    else if (item && weightJoint >= 0) colour = lerp(material, surface, .55f); // not moved by this joint
                    else if (!item && weightJoint >= 0) colour = lerp(colour, surface, .6f);   // the body steps back
                    colour.mV[VALPHA] = 1.f;
                    gGL.diffuseColor4fv(colour.mV);
                    tex->bind(heat ? mHeatRamp.get() : textured ? draw.skinImage.get() : LLViewerFetchedTexture::sWhiteImagep.get());
                    // Skin (baked or BOM) is masked by its alpha layer, as in-world.
                    static const LLStaticHashedString alphaCutoff("aelo_alpha_cutoff");
                    active->uniform1f(alphaCutoff, !textured ? 0.f : draw.skinLayer >= 0 ? .5f : draw.cutoff);
                    for (std::size_t i = 0; i < draw.skin.size(); ++i)
                    {
                        const auto& bone = draw.skin[i];
                        const auto matrix = bone.joint < 0 ? bone.inverseBind : mPose[bone.joint].matrix * bone.inverseBind;
                        auto* values = palette.data() + i * 12;
                        for (int axis = 0; axis < 3; ++axis)
                        {
                            std::copy_n(glm::value_ptr(matrix[axis]), 3, values + axis * 4);
                            values[axis * 4 + 3] = matrix[3][axis];
                        }
                    }
                    if (skinned)
                        active->uniformMatrix3x4fv(LLShaderMgr::AVATAR_MATRIX, static_cast<U32>(draw.skin.size()), false, palette.data());
                    auto& buffer = heat ? draw.heat : draw.buffer;
                    if (wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
                    buffer->setBuffer();
                    buffer->drawRange(LLRender::TRIANGLES, 0, buffer->getNumVerts() - 1, buffer->getNumIndices(), 0);
                    if (wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
                    active->mLightHash = savedLightHash - 1;
                }
            };
            if (showBody && (overlayWorn || mWorn.empty())) drawSurfaces(mBody, lerp(surface, ink, 0.56f));
            drawSurfaces(mWorn, lerp(surface, ink, 0.56f));
            if (showModel) drawSurfaces(mSurfaces, lerp(ink, accent, 0.50f), true);
        }
        if (skeleton || ((!showModel || mSurfaces.empty()) && (!showBody || mBody.empty()) && mWorn.empty()))
        {
            LLGLDepthTest overlayDepth(GL_FALSE, GL_FALSE);
            gUIProgram.bind();
            tex->bind(LLViewerFetchedTexture::sWhiteImagep.get());
            gGL.begin(LLRender::LINES);
            for (std::size_t i = 0; i < mPose.size(); ++i)
            {
                const auto& joint = rig.joints()[i];
                if (!bodyJoint(joint.name)) continue;
                const bool digit = std::string_view(joint.name).starts_with("mHand");
                const bool selected = hand == Hand::Both ||
                    (hand == Hand::Right) == std::string_view(joint.name).ends_with("Right");
                gGL.color4fv((digit && selected ? accent : ink).mV);
                if (joint.parent >= 0 && bodyJoint(rig.joints()[joint.parent].name))
                    line(mPose[joint.parent].position, mPose[i].position);
                if (digit && joint.name.find('3') != std::string::npos)
                    line(mPose[i].position, mPose[i].position + mPose[i].rotation * joint.end);
                const glm::vec3 tick(0.f, 0.f, int(i) == weightJoint ? .03f : 0.007f);
                if (int(i) == weightJoint)
                {
                    gGL.color4fv(accent.mV);
                    line(mPose[i].position - glm::vec3(.03f, 0.f, 0.f), mPose[i].position + glm::vec3(.03f, 0.f, 0.f));
                    line(mPose[i].position - glm::vec3(0.f, .03f, 0.f), mPose[i].position + glm::vec3(0.f, .03f, 0.f));
                }
                line(mPose[i].position - tick, mPose[i].position + tick);
            }
            gGL.end();
            gGL.flush();
        }
        LLVertexBuffer::unbind();
        gGL.matrixMode(LLRender::MM_TEXTURE); gGL.popMatrix();
        gGL.matrixMode(LLRender::MM_MODELVIEW); gGL.popMatrix();
        gGL.matrixMode(LLRender::MM_PROJECTION); gGL.popMatrix();
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popUIMatrix();
        gGL.setColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
    }
    mTarget.flush();
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glClearColor(clear[0], clear[1], clear[2], clear[3]);
    if (shader) shader->bind();
    else gUIProgram.bind();
}
}
