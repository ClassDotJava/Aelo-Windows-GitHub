// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloavatarphoto.h"
#include "llaelophotostudio.h"
#include "llaurexavisibility.h"
#include "llagent.h"
#include "llviewercamera.h"
#include "llvoavatarself.h"
#include "pipeline.h"
#include <algorithm>
#include <cmath>

namespace AeloAvatarPhoto
{
namespace
{
constexpr float fieldOfView = 28.f; // degrees, vertical: a portrait lens, little distortion

// Your figure, measured once per sequence so frames line up.
struct Frame
{
    bool valid = false;
    LLVector3 base;     // under your feet, agent frame
    LLVector3 forward;  // the way your face points, level
    float height = 1.8f;
};
int depth = 0;
Frame frame;
AurexaVisibility::Snapshot before;

void measure()
{
    frame = {};
    if (!isAgentAvatarValid()) return;
    const LLVector3 root = gAgentAvatarp->getRenderPosition();
    // Which way your body faces (animations and AOs turn it), not the avatar object.
    LLVector3 forward = LLVector3::x_axis * (gAgentAvatarp->mPelvisp ? gAgentAvatarp->mPelvisp->getWorldRotation() : gAgentAvatarp->getRotation());
    forward.mV[VZ] = 0.f;
    if (forward.normVec() < 1e-3f) forward = LLVector3::x_axis;
    float feet = root.mV[VZ] - gAgentAvatarp->getPelvisToFoot();
    float top = feet + llclamp(gAgentAvatarp->mBodySize.mV[VZ], .4f, 4.f);
    // Hair, hats and heels reach past the shape's own size: include the head joint too.
    if (gAgentAvatarp->mHeadp) top = llmax(top, gAgentAvatarp->mHeadp->getWorldPosition().mV[VZ] + .18f);
    frame.base = LLVector3(root.mV[VX], root.mV[VY], feet);
    frame.forward = forward;
    frame.height = llmax(.3f, top - feet);
    frame.valid = true;
}
}

bool available(std::string* why)
{
    const auto say = [why](const char* text) { if (why) *why = text; return false; };
    if (!gAgent.getRegion() || !isAgentAvatarValid()) return say("You need to be logged in.");
    if (!gAgentAvatarp->isFullyLoaded()) return say("Your avatar is still loading.");
    if (!LLPipeline::sRenderDeferred) return say("Pictures need the viewer's advanced lighting, which is off.");
    if (AeloPhoto::cameraMode()) return say("Close Photo Studio first.");
    return true;
}

Studio::Studio()
{
    if (depth == 0)
    {
        if (!available()) return;
        before = AurexaVisibility::snapshot();
        // Only you and what you wear; no sky, ground, water or other people.
        AurexaVisibility::subjects({gAgentID}, {}, true);
        for (int i = 0; i < AurexaVisibilityPolicy::Count; ++i)
            AurexaVisibility::setCategory(static_cast<AurexaVisibility::Category>(i), i == AurexaVisibilityPolicy::MyAvatar);
        AurexaVisibility::enable(true);
        measure();
    }
    ++depth;
    mOpen = true;
}

Studio::~Studio()
{
    if (!mOpen) return;
    if (--depth == 0)
    {
        AurexaVisibility::restore(before);
        frame = {};
    }
}

void Studio::reframe()
{
    if (mOpen) measure();
}

LLPointer<LLImageRaw> shoot(const View& view)
{
    if (depth == 0 || !available()) return nullptr;
    if (!frame.valid) measure();
    if (!frame.valid || view.width < 16 || view.height < 16) return nullptr;

    // Head kept near the top with a little headroom; zooming in moves toward the face.
    const float zoom = llclamp(view.zoom, .6f, 4.f);
    const float span = frame.height * 1.12f / zoom;
    const float top = frame.base.mV[VZ] + frame.height * 1.04f;
    const float targetZ = llmax(frame.base.mV[VZ] + span * .5f - frame.height * .06f, top - span * .5f);
    const LLVector3 target(frame.base.mV[VX], frame.base.mV[VY], targetZ);
    const float fov = fieldOfView * DEG_TO_RAD;
    // Wide figures (wings, big skirts) need the narrower side to fit too.
    const float aspect = F32(view.width) / F32(view.height);
    const float fit = aspect < .75f ? .75f / aspect : 1.f;
    const float distance = span * .5f / std::tan(fov * .5f) * fit;
    const float yaw = view.yaw * DEG_TO_RAD, pitch = llclamp(view.pitch, -60.f, 75.f) * DEG_TO_RAD;
    const LLVector3 side(-frame.forward.mV[VY], frame.forward.mV[VX], 0.f);
    LLVector3 level = frame.forward * std::cos(yaw) + side * std::sin(yaw);
    const LLVector3 toCamera = level * std::cos(pitch) + LLVector3::z_axis * std::sin(pitch);
    const LLVector3 origin = target + toCamera * distance;

    auto* camera = LLViewerCamera::getInstance();
    const LLVector3 oldOrigin = camera->getOrigin(), at = camera->getAtAxis(), left = camera->getLeftAxis(), up = camera->getUpAxis();
    const F32 oldView = camera->getView(), oldAspect = camera->getAspect();
    camera->setViewNoBroadcast(fov);
    camera->setAspect(aspect);
    camera->setOriginAndLookAt(origin, LLVector3::z_axis, target);
    auto picture = AeloPhoto::captureCutout(view.width, view.height);
    camera->setOrigin(oldOrigin);
    camera->setAxes(at, left, up);
    camera->setViewNoBroadcast(oldView);
    camera->setAspect(oldAspect);
    return picture;
}

LLPointer<LLImageRaw> onBackdrop(const LLPointer<LLImageRaw>& clear, Backdrop backdrop, const LLColor4& tone)
{
    if (clear.isNull() || backdrop == Backdrop::Clear || clear->getComponents() != 4) return clear;
    const S32 w = clear->getWidth(), h = clear->getHeight();
    LLPointer<LLImageRaw> out = new LLImageRaw(static_cast<U16>(w), static_cast<U16>(h), 4);
    if (out->isBufferInvalid()) return clear;
    const U8* in = clear->getData();
    U8* px = out->getData();
    for (S32 y = 0; y < h; ++y)
        for (S32 x = 0; x < w; ++x)
        {
            const float u = (x + .5f) / w, v = (y + .5f) / h; // v = 0 at the bottom row
            LLColor4 bg = tone;
            if (backdrop == Backdrop::Studio)
            {
                // A soft sweep: lighter behind you, darker toward the edges and floor.
                const float dx = (u - .5f) * 1.3f, dy = v - .55f;
                const float glow = llclamp(1.f - std::sqrt(dx * dx + dy * dy) * 1.25f, 0.f, 1.f);
                const float shade = .62f + .38f * v * .6f + glow * .35f;
                bg = LLColor4(tone.mV[0] * shade, tone.mV[1] * shade, tone.mV[2] * shade, 1.f);
            }
            else if (backdrop == Backdrop::Grid)
            {
                const bool line = (x % 32) == 0 || (y % 32) == 0;
                if (line) bg = LLColor4(tone.mV[0] * .8f + .2f, tone.mV[1] * .8f + .2f, tone.mV[2] * .8f + .2f, 1.f);
            }
            const std::size_t i = (std::size_t(y) * w + x) * 4;
            const float a = in[i + 3] / 255.f;
            for (int c = 0; c < 3; ++c)
                px[i + c] = U8(llclamp(in[i + c] * a + bg.mV[c] * 255.f * (1.f - a), 0.f, 255.f) + .5f);
            px[i + 3] = 255;
        }
    return out;
}
}
