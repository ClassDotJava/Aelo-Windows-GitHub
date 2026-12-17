// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloclouds.h"

#include "llaeloweather.h"
#include "llglslshader.h"
#include "llimage.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "pipeline.h"
#include <glm/gtc/type_ptr.hpp>

namespace AeloClouds
{
namespace
{
LLGLSLShader walk, lay;

// Never destroyed: its GL objects must not be released after the window closes.
LLRenderTarget& picture()
{
    static auto* value = new LLRenderTarget;
    return *value;
}
LLPointer<LLViewerTexture>& grid()
{
    static auto* value = new LLPointer<LLViewerTexture>;
    return *value;
}

// Tiling noise. Green repeats red 37 across and 17 up, so one read of the
// picture gives two layers of a 3D grid (aeloCloudNoise in the shader).
LLViewerTexture* noise()
{
    auto& texture = grid();
    if (texture.isNull())
    {
        constexpr U32 size = 256;
        std::vector<U8> dots(size * size);
        U32 state = 0x9E3779B9u;
        for (auto& dot : dots)
        {
            state ^= state << 13; state ^= state >> 17; state ^= state << 5;
            dot = U8(state >> 24);
        }
        LLPointer<LLImageRaw> raw = new LLImageRaw(U16(size), U16(size), 4);
        U8* out = raw->getData();
        if (!out) return nullptr;
        for (U32 y = 0; y < size; ++y)
            for (U32 x = 0; x < size; ++x, out += 4)
            {
                out[0] = dots[y * size + x];
                out[1] = dots[((y + 17) & 255) * size + ((x + 37) & 255)];
                out[2] = 0;
                out[3] = 255;
            }
        texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
    }
    return texture->hasGLTexture() ? texture.get() : nullptr;
}

bool create(LLGLSLShader& shader, const char* name, int level, bool laying)
{
    shader.unload();
    shader.mName = name;
    shader.mShaderFiles = {{"deferred/aeloCloudsV.glsl", GL_VERTEX_SHADER},
                           {"deferred/aeloCloudsF.glsl", GL_FRAGMENT_SHADER}};
    shader.clearPermutations();
    if (laying) shader.addPermutation("AELO_CLOUDS_LAY", "1");
    shader.mShaderLevel = level;
    if (shader.createShader()) return true;
    shader.unload();
    return false;
}

void describe(LLGLSLShader& shader, const AeloWeather::Overhead& sky, S32 steps)
{
    const auto& camera = LLViewerCamera::instance();
    const auto projection = glm::inverse(glm::make_mat4((const F32*)camera.getProjection().mMatrix));
    const auto view = glm::inverse(glm::make_mat4((const F32*)camera.getModelview().mMatrix));
    shader.uniformMatrix4fv(LLStaticHashedString("aeloCloudInvProjection"), 1, GL_FALSE, glm::value_ptr(projection));
    shader.uniformMatrix4fv(LLStaticHashedString("aeloCloudInvView"), 1, GL_FALSE, glm::value_ptr(view));
    shader.uniform4f(LLStaticHashedString("aeloCloudSky"), sky.cover, sky.storm, F32(steps), 0.f);
    shader.uniform4f(LLStaticHashedString("aeloCloudDrift"), sky.east, sky.north, sky.churn, 0.f);
    shader.uniform4f(LLStaticHashedString("aeloCloudSun"), sky.light.mV[VX], sky.light.mV[VY], sky.light.mV[VZ], sky.glow);
    shader.uniform3fv(LLStaticHashedString("aeloCloudSunTint"), 1, sky.sun.mV);
    shader.uniform3fv(LLStaticHashedString("aeloCloudAir"), 1, sky.air.mV);
    shader.uniform4f(LLStaticHashedString("aeloCloudStrike"), sky.strike.mV[VX], sky.strike.mV[VY], sky.flash, sky.shape);
}
}

void loadShader(int level)
{
    // A reload can follow a new GL context; both are made again on use.
    picture().release();
    grid() = nullptr;
    if (!create(walk, "Aelo weather clouds", level, false) || !create(lay, "Aelo weather clouds over the sky", level, true))
    {
        walk.unload();
        lay.unload();
    }
}

bool ready() { return walk.isComplete() && lay.isComplete(); }

void draw()
{
    static LLCachedControl<S32> detail(gSavedSettings, "AeloWeatherCloudDetail", 2);
    const auto& sky = AeloWeather::overhead();
    auto* screen = LLRenderTarget::getCurrentBoundTarget();
    if (sky.cover < .004f || detail() <= 0 || !ready() || !screen || gPipeline.mScreenTriangleVB.isNull()) return;
    const bool full = detail() > 1;
    const U32 share = full ? 3 : 4;
    const U32 width = llmax(screen->getWidth() / share, 64u), height = llmax(screen->getHeight() / share, 64u);
    auto* dots = noise();
    if (!dots) return;
    auto& small0 = picture();
    if (!small0.isComplete() || small0.getWidth() != width || small0.getHeight() != height)
    {
        small0.release();
        if (!small0.allocate(width, height, GL_RGBA16F)) return;
    }

    LL_PROFILE_GPU_ZONE("aelo clouds");
    gGL.flush();
    gGL.setColorMask(true, true);
    {
        LLGLDepthTest depth(GL_FALSE, GL_FALSE);
        LLGLDisable blend(GL_BLEND);
        small0.bindTarget();
        walk.bind();
        describe(walk, sky, full ? 40 : 22);
        const S32 channel = walk.bindTexture(LLShaderMgr::DIFFUSE_MAP, dots);
        if (channel >= 0)
        {
            gGL.getTexUnit(channel)->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
            gGL.getTexUnit(channel)->setTextureAddressMode(LLTexUnit::TAM_WRAP);
        }
        gPipeline.mScreenTriangleVB->setBuffer();
        gPipeline.mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
        if (channel >= 0) gGL.getTexUnit(channel)->unbind(LLTexUnit::TT_TEXTURE);
        walk.unbind();
        small0.flush();
    }
    {
        // Only where nothing solid was drawn. The glow mask in alpha stays.
        LLGLDepthTest depth(GL_TRUE, GL_FALSE, GL_LEQUAL);
        LLGLEnable blend(GL_BLEND);
        gGL.setColorMask(true, false);
        gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
        lay.bind();
        describe(lay, sky, 0);
        lay.bindTexture(LLShaderMgr::DIFFUSE_MAP, &small0);
        gPipeline.mScreenTriangleVB->setBuffer();
        gPipeline.mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
        lay.unbindTexture(LLShaderMgr::DIFFUSE_MAP);
        lay.unbind();
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        gGL.setColorMask(true, true);
    }
}
}
