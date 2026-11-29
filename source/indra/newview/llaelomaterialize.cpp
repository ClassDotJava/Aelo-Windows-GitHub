/** Local avatar-loading overlays. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"

#include "llaelomaterialize.h"
#include "llaeloappearance.h"
#include "llaelophotostudio.h"
#include "llaurexathemepalette.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llvoavatar.h"
#include "pipeline.h"

#include <algorithm>
#include <array>
#include <cmath>

extern bool gSnapshot;
extern bool gCubeSnapshot;

namespace AeloMaterialize
{
namespace
{
constexpr int MAX_INSTANCES = 48; // matches materializeV.glsl
constexpr int MAX_SILHOUETTES = 6;
constexpr float MAX_DISTANCE = 36.f;
constexpr float SILHOUETTE_DISTANCE = 20.f;
constexpr double REVEAL_TIME = .8; // the upward dissolve and the pad's ring of light
constexpr double SEEN_WINDOW = .18;

LLGLSLShader program;

struct Seen
{
    LLUUID id;
    double at = 0.;
};

struct Instance
{
    LLVector4 originHeight;
    LLVector4 controls;
    float distanceSquared = 0.f;
};

std::array<Seen, MAX_SILHOUETTES> shown;
std::array<Seen, MAX_SILHOUETTES> reveals;

Mode mode()
{
    static LLCachedControl<S32> value(gSavedSettings, "AeloAvatarLoadingEffect");
    const auto selected = value();
    return selected >= 0 && selected <= 3 ? static_cast<Mode>(selected) : Mode::Classic;
}

bool canDraw()
{
    if (!program.isComplete() || gUseWireframe || gCubeSnapshot || LLPipeline::sRenderingHUDs ||
        LLPipeline::sReflectionRender || LLPipeline::sImpostorRender || AeloPhoto::hideLoadingEffects())
        return false;
    static LLCachedControl<bool> capture(gSavedSettings, "AeloAvatarLoadingInSnapshots");
    const auto selected = mode();
    return (selected == Mode::Materialize || selected == Mode::Minimal) && (!gSnapshot || capture());
}

bool motion()
{
    static LLCachedControl<bool> reduced(gSavedSettings, "AurexaReducedMotion");
    return !reduced() && !AeloAppearance::tokens.reduceMotion && gFocusMgr.getAppHasFocus();
}

float animationTime()
{
    const double time = std::fmod(double(LLFrameTimer::getElapsedSeconds()), 60.);
    return float(std::floor(time * 30.) / 30.);
}

bool visible(const LLVOAvatar& avatar)
{
    return !avatar.isDead() && !avatar.mIsDummy && !avatar.isUIAvatar() && !avatar.isControlAvatar() &&
        avatar.isVisible() && !(avatar.isSelf() && gAgentCamera.cameraMouselook());
}

float revealProgress(const LLUUID& id, double now)
{
    for (const auto& entry : reveals)
        if (entry.id == id && now >= entry.at && now - entry.at < REVEAL_TIME)
            return float((now - entry.at) / REVEAL_TIME);
    return -1.f;
}

LLVector3 feet(const LLVOAvatar& avatar)
{
    LLVector3 base = avatar.getRenderPosition();
    const float offset = avatar.getPelvisToFoot();
    base.mV[VZ] += .035f - (std::isfinite(offset) && offset > .2f ? llmin(offset, 3.f) : .9f);
    return base;
}
}

void loadShader(int level)
{
#if !LL_DARWIN
    if (!glDrawArraysInstanced) return;
#endif
    program.mName = "Aelo avatar loading overlay";
    program.mShaderFiles = {{ "interface/materializeV.glsl", GL_VERTEX_SHADER },
                            { "interface/materializeF.glsl", GL_FRAGMENT_SHADER }};
    program.mShaderLevel = level;
    if (!program.createShader()) program.unload();
}

bool classicCloud()
{
    return usesClassic(mode(), program.isComplete());
}

void ready(const LLVOAvatar& avatar)
{
    if (mode() != Mode::Materialize) return;
    const double now = LLFrameTimer::getElapsedSeconds();
    const auto seen = std::find_if(shown.begin(), shown.end(), [&](const Seen& entry)
    {
        return entry.id == avatar.getID() && now - entry.at < SEEN_WINDOW;
    });
    if (seen == shown.end()) return;
    auto oldest = std::min_element(reveals.begin(), reveals.end(), [](const Seen& a, const Seen& b)
    {
        return a.at < b.at;
    });
    *oldest = {avatar.getID(), now};
}

TagProgress tagProgress(const LLVOAvatar& avatar)
{
    if (!canDraw() || avatar.isFullyLoaded() || !visible(avatar) || avatar.isInMuteList()) return {};
    const auto* camera = LLViewerCamera::getInstance();
    if ((avatar.getRenderPosition() - camera->getOrigin()).lengthSquared() > MAX_DISTANCE * MAX_DISTANCE)
        return {};
    const float fill = progressForStage(avatar.mLastRezzedStatus);
    const float pulse = fill == 0.f && motion() ? .5f + .5f * std::sin(animationTime() * F_PI) : .5f;
    return {fill, pulse};
}

void draw()
{
    if (!canDraw() || !gPipeline.mScreenTriangleVB) return;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_AVATAR;
    LL_PROFILE_GPU_ZONE("Aelo avatar loading overlay");

    const auto* camera = LLViewerCamera::getInstance();
    const auto origin = camera->getOrigin();
    const double now = LLFrameTimer::getElapsedSeconds();
    const bool fullMode = mode() == Mode::Materialize;
    const bool animate = motion();
    const float seconds = animate ? animationTime() : 0.f;
    const bool revealing = fullMode && std::any_of(reveals.begin(), reveals.end(), [&](const Seen& entry)
    {
        return entry.id.notNull() && now - entry.at < REVEAL_TIME;
    });
    std::array<Instance, MAX_INSTANCES> instances;
    int count = 0;
    int silhouettes = 0;
    shown.fill({});

    // Native avatar culling ranks the most visible avatars first.
    for (LLCharacter* character : LLCharacter::sInstances)
    {
        auto& avatar = *static_cast<LLVOAvatar*>(character);
        const bool loaded = avatar.isFullyLoaded();
        const float reveal = loaded && revealing ? revealProgress(avatar.getID(), now) : -1.f;
        if ((loaded && reveal < 0.f) || !visible(avatar)) continue;

        const auto base = feet(avatar);
        const auto distanceSquared = (base - origin).lengthSquared();
        if (distanceSquared > MAX_DISTANCE * MAX_DISTANCE) continue;
        const float bodyHeight = avatar.mBodySize.mV[VZ];
        const float height = std::isfinite(bodyHeight) && bodyHeight > .5f ? llclamp(bodyHeight, .6f, 4.f) : 1.85f;
        if (!camera->sphereInFrustum(base + LLVector3(0.f, 0.f, height * .5f), height * .62f)) continue;

        const auto appearance = avatar.getOverallAppearance();
        if (appearance == LLVOAvatar::AOA_INVISIBLE) continue;
        const bool silhouette = fullMode && silhouettes < MAX_SILHOUETTES &&
            distanceSquared <= SILHOUETTE_DISTANCE * SILHOUETTE_DISTANCE &&
            appearance == LLVOAvatar::AOA_NORMAL && !avatar.isImpostor();
        if (loaded && !silhouette) continue;

        if (silhouette)
        {
            if (!loaded) shown[silhouettes] = {avatar.getID(), now};
            ++silhouettes;
        }
        const float fill = loaded ? 1.f : progressForStage(avatar.mLastRezzedStatus);
        const float opacity = 1.f - .72f * llclamp((std::sqrt(distanceSquared) - 18.f) / 18.f, 0.f, 1.f);
        instances[count++] = { LLVector4(base.mV[VX], base.mV[VY], base.mV[VZ], height),
                               LLVector4(fill, opacity, silhouette ? 1.f : 0.f, reveal), distanceSquared };
        if (count == MAX_INSTANCES) break;
    }
    if (!count) return;
    std::sort(instances.begin(), instances.begin() + count, [](const Instance& a, const Instance& b)
    {
        return a.distanceSquared > b.distanceSquared;
    });
    std::array<LLVector4, MAX_INSTANCES> origins;
    std::array<LLVector4, MAX_INSTANCES> controls;
    for (int i = 0; i < count; ++i)
    {
        origins[i] = instances[i].originHeight;
        controls[i] = instances[i].controls;
    }

    const auto& palette = AurexaThemePalette::current();
    const auto accent = linearColor4(palette.accent);
    const auto highlight = linearColor4(palette.text);
    static LLCachedControl<bool> premiumMotion(gSavedSettings, "AurexaPremiumMotion");
    const float sheen = palette.compassAnimated && premiumMotion() ? .18f : .075f;
    const float finish = palette.frameStyle == "organic" ? 2.f : palette.frameStyle == "block" ? 1.f : 0.f;
    auto right = -camera->getLeftAxis();
    right.mV[VZ] = 0.f;
    if (right.normalize() < .01f) right.set(1.f, 0.f, 0.f);

    gGL.flush();
    LLGLDepthTest depth(GL_TRUE, GL_FALSE, GL_LEQUAL);
    LLGLEnable blend(GL_BLEND);
    LLGLDisable cull(GL_CULL_FACE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    program.bind();
    static const LLStaticHashedString originsUniform("materialize_origin"), controlsUniform("materialize_state"),
        rightUniform("materialize_right"), accentUniform("materialize_accent"), highlightUniform("materialize_highlight"),
        motionUniform("materialize_motion");
    program.uniform4fv(originsUniform, count, origins[0].mV);
    program.uniform4fv(controlsUniform, count, controls[0].mV);
    program.uniform3f(rightUniform, right.mV[VX], right.mV[VY], right.mV[VZ]);
    program.uniform3f(accentUniform, accent.mV[VX], accent.mV[VY], accent.mV[VZ]);
    program.uniform3f(highlightUniform, highlight.mV[VX], highlight.mV[VY], highlight.mV[VZ]);
    program.uniform4f(motionUniform, seconds, animate ? 1.f : 0.f, sheen, finish);
    gPipeline.mScreenTriangleVB->setBuffer();
    gGL.syncMatrices();
    glDrawArraysInstanced(GL_TRIANGLES, 0, 12, count);
    LLVertexBuffer::unbind();
    program.unbind();
}
}
