// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigrenderer.h"

#include "llgl.h"
#include "llrender.h"
#include "llui.h"
#include "lluicolortable.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "glm/gtc/matrix_transform.hpp"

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
            uv[i] = LLVector2::zero;
            if (skinned) weights[i] = LLVector4(vertex.weights.data());
        }
        std::copy(source.indices.begin(), source.indices.end(), indices.get());
        surface.buffer->unmapBuffer();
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
    mTarget.release();
    mPose.clear();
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
        default: break;
    }
    invalidate();
}

void Renderer::fitModel()
{
    if (mSurfaces.empty()) return;
    setView(View::Front);
    mFitModel = true;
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

void Renderer::zoom(int clicks)
{
    mDistance = llclamp(mDistance * std::pow(1.12f, static_cast<float>(clicks)), mFitModel ? .55f : .17f, 20.f);
    invalidate();
}

bool Renderer::draw(int width, int height, const Rig& rig, Motion motion, Hand hand, float phase)
{
    if (!gGLManager.mInited || !gUIProgram.isComplete() || !LLViewerFetchedTexture::sWhiteImagep ||
        width <= 0 || height <= 0 || rig.joints().empty())
        return false;
    const auto& scale = LLUI::getScaleFactor();
    const int maxSize = llclamp(gGLManager.mGLMaxTextureSize, 1, 4096);
    const int physicalWidth = llclamp(ll_round(width * scale.mV[0]), 1, maxSize);
    const int physicalHeight = llclamp(ll_round(height * scale.mV[1]), 1, maxSize);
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
    if (mDirty || mSurface != surface || mInk != ink || mAccent != accent)
    {
        render(rig, motion, hand, phase, surface, ink, accent);
        mSurface = surface;
        mInk = ink;
        mAccent = accent;
        mDirty = false;
    }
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
            const auto drawSurfaces = [&](std::vector<DrawSurface>& surfaces, const LLColor4& material)
            {
                for (auto& draw : surfaces)
                {
                    const bool skinned = !draw.skin.empty();
                    auto* active = skinned ? gObjectPreviewProgram.mRiggedVariant : &gObjectPreviewProgram;
                    if (!active || !active->isComplete()) continue;
                    active->bind();
                    gGL.syncMatrices();
                    const auto savedLightHash = active->mLightHash;
                    active->uniform4fv(LLShaderMgr::LIGHT_POSITION, 8, lights[0].data());
                    active->uniform3fv(LLShaderMgr::LIGHT_DIFFUSE, 8, intensities[0].data());
                    gGL.diffuseColor4fv(material.mV);
                    tex->bind(LLViewerFetchedTexture::sWhiteImagep.get());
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
                    draw.buffer->setBuffer();
                    draw.buffer->drawRange(LLRender::TRIANGLES, 0, draw.buffer->getNumVerts() - 1, draw.buffer->getNumIndices(), 0);
                    active->mLightHash = savedLightHash - 1;
                }
            };
            if (showBody && mWorn.empty()) drawSurfaces(mBody, lerp(surface, ink, 0.56f));
            drawSurfaces(mWorn, lerp(surface, ink, 0.56f));
            if (showModel) drawSurfaces(mSurfaces, lerp(ink, accent, 0.50f));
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
                const glm::vec3 tick(0.f, 0.f, 0.007f);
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
