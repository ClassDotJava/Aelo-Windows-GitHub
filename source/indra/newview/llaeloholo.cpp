// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloholo.h"

#include "llaeloappearance.h"
#include "llaelouiblend.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "llui.h"
#include "lluictrl.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include <cmath>

namespace AeloHolo
{
namespace
{
LLGLSLShader program;

// Never destroyed: its GL objects must not be released after the window closes.
LLRenderTarget& layer()
{
    static LLRenderTarget* value = new LLRenderTarget;
    return *value;
}

struct Pane
{
    F32 slopeX = 0.f, slopeY = 0.f; // dz/dx and dz/dy of the pane
    F32 engaged = 0.f;              // 0 flat, 1 tilting
    F64 last = 0.;
};
Pane pane;

bool typing()
{
    const auto* focus = dynamic_cast<const LLUICtrl*>(gFocusMgr.getKeyboardFocus());
    return focus && focus->acceptsTextInput();
}

F32 approach(F32 value, F32 target, F32 rate, F32 dt)
{
    return value + (target - value) * llmin(1.f, rate * dt);
}
}

void loadShader(int level)
{
    program.unload();
    // A reload can follow a new GL context; the layer is made again on use.
    layer().release();
    program.mName = "Aelo holographic interface";
    program.mShaderFiles = {{"interface/uiV.glsl", GL_VERTEX_SHADER},
                            {"interface/aeloHoloF.glsl", GL_FRAGMENT_SHADER}};
    program.mShaderLevel = level;
    if (!program.createShader()) program.unload();
}

bool drawInterface(bool allowed)
{
    static LLCachedControl<bool> wanted(gSavedSettings, "AeloHoloInterface", false);
    static LLCachedControl<F32> strength(gSavedSettings, "AeloHoloStrength", .6f);
    static LLCachedControl<bool> effects(gSavedSettings, "AeloHoloEffects", true);

    const F64 now = LLFrameTimer::getTotalSeconds();
    const F32 dt = llclamp(F32(now - pane.last), 0.f, .1f);
    pane.last = now;
    if (!allowed || !wanted() || !program.isComplete() || AeloAppearance::tokens.reduceMotion ||
        LLRenderTarget::getCurrentBoundTarget() || !gViewerWindow)
    {
        pane = Pane{0.f, 0.f, 0.f, now};
        return false;
    }

    const S32 width = gViewerWindow->getWindowWidthRaw(), height = gViewerWindow->getWindowHeightRaw();
    if (width < 64 || height < 64 || width > 8192 || height > 8192) return false;
    const auto& scale = LLUI::getScaleFactor();
    const F32 mouseX = F32(gViewerWindow->getCurrentMouseX()) * scale.mV[VX];
    const F32 mouseY = F32(gViewerWindow->getCurrentMouseY()) * scale.mV[VY];

    // Flat while typing, dragging or holding a control, and when the viewer
    // is in the background: nothing moves under the hand at work.
    const bool flat = gFocusMgr.getMouseCapture() || typing() || !gFocusMgr.getAppHasFocus();
    pane.engaged = approach(pane.engaged, flat ? 0.f : 1.f, flat ? 14.f : 3.f, dt);

    // Up to 3 degrees at full strength, leaning toward the pointer: the far
    // side of the screen sinks away, so nothing is pushed off the edges.
    const F32 tilt = std::tan(llclamp(F32(strength()), 0.f, 1.f) * 3.f * DEG_TO_RAD) * pane.engaged;
    const F32 aimX = llclamp((mouseX - width * .5f) / (width * .5f), -1.f, 1.f) * tilt;
    const F32 aimY = llclamp((mouseY - height * .5f) / (height * .5f), -1.f, 1.f) * tilt;
    pane.slopeX = approach(pane.slopeX, aimX, 6.f, dt);
    pane.slopeY = approach(pane.slopeY, aimY, 6.f, dt);
    if (pane.engaged < .004f) return false;

    auto& target = layer();
    if (!target.isComplete() || target.getWidth() != U32(width) || target.getHeight() != U32(height))
    {
        target.release();
        if (!target.allocate(U32(width), U32(height), GL_RGBA8)) return false;
    }

    LL_PROFILE_ZONE_NAMED_CATEGORY_UI("Aelo holographic interface");
    // The interface, drawn as usual but onto a clear layer whose alpha is
    // kept premultiplied so it lays over the world exactly as it would have.
    gGL.flush();
    target.bindTarget();
    gGL.setColorMask(true, true);
    {
        LLGLDisable scissor(GL_SCISSOR_TEST);
        constexpr GLfloat clear[4]{};
        glClearBufferfv(GL_COLOR, 0, clear);
    }
    AeloUIBlend::layer = true;
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gViewerWindow->draw();
    gGL.flush();
    AeloUIBlend::layer = false;
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    target.flush();
    gGL.setColorMask(true, false);

    // The pane, over the world.
    LLGLDisable cull(GL_CULL_FACE);
    LLGLEnable blend(GL_BLEND);
    gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    auto* previous = LLGLSLShader::sCurBoundShaderPtr;
    program.bind();
    program.uniform4f(LLStaticHashedString("aeloHoloView"), F32(width), F32(height),
        2.f * F32(llmax(width, height)), effects() ? pane.engaged : 0.f);
    program.uniform4f(LLStaticHashedString("aeloHoloPlane"), mouseX, mouseY, pane.slopeX, pane.slopeY);
    program.uniform4f(LLStaticHashedString("aeloHoloTint"), .45f, .84f, 1.f, F32(std::fmod(now, 3600.)));
    program.bindTexture(LLShaderMgr::DIFFUSE_MAP, &target);
    const S32 w = gViewerWindow->getWindowWidthScaled(), h = gViewerWindow->getWindowHeightScaled();
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    gGL.texCoord2f(0.f, 0.f); gGL.vertex2i(0, 0);
    gGL.texCoord2f(1.f, 0.f); gGL.vertex2i(w, 0);
    gGL.texCoord2f(0.f, 1.f); gGL.vertex2i(0, h);
    gGL.texCoord2f(1.f, 1.f); gGL.vertex2i(w, h);
    gGL.end();
    gGL.flush();
    if (previous && previous != &program) previous->bind();
    else program.unbind();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    return true;
}
}
