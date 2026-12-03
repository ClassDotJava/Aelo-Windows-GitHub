/** Aelo Smart Camera. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelosmartcamera.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llaurexacameramotion.h"
#include "llbutton.h"
#include "llcallbacklist.h"
#include "llframetimer.h"
#include "llkeyboard.h"
#include "llradiogroup.h"
#include "llselectmgr.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "pipeline.h"
#include <cmath>

namespace AeloSmartCamera
{
namespace
{
const char* kModes[3] = {"Walk", "Sit", "Drive"};
const char* kValues[4] = {"Shoulder", "Side", "Distance", "Height"};
const char* kGeneral[] = {"AeloSmartCameraWalls", "AeloSmartCameraWallGap", "AeloSmartCameraEaseOut",
    "AeloSmartCameraFollow", "AeloSmartCameraReturn", "AeloSmartCameraReturnDelay", "AeloSmartCameraMirror"};

// Smoothed framing. Everything starts from the native view (no offset) so
// turning the camera on, leaving free look or ending a teleport eases in.
struct State
{
    bool valid = false;
    double side = 0, height = 0, scale = 1;  // shoulder, height and distance as shown
    double clear = 1, sideClear = 1;         // how much of the view is free of walls (0..1)
    double wantClear = 1, wantSideClear = 1; // the latest wall check
    F64 nextCheck = 0;
    LLVector3d checkedCamera;
};
State s;

// Free look: how long the camera has been left alone after you looked around.
struct Look
{
    bool valid = false, pending = false;
    bool byUser = false; // you used Alt-camera; other tools that frame the camera are left alone
    LLVector3d camera, focus;
    F64 since = 0;
};
Look look;

LLUUID sDrivingSeat; // a seat you drove on stays "driving" until you stand

double number(const std::string& name, double lo, double hi, double fallback)
{
    LLControlVariable* control = gSavedSettings.getControl(name);
    return control ? AurexaCameraMotion::bounded(control->getValue().asReal(), lo, hi, fallback) : fallback;
}

double ease(double current, double target, double dt, double half_life)
{
    return current + (target - current) * AurexaCameraMotion::blend(dt, half_life);
}

// How far (0..1) the line from 'from' to 'to' is clear, keeping 'gap' metres
// from whatever is in the way. Avatars and attachments never count.
double clearFraction(const LLVector3d& from, const LLVector3d& to, double gap)
{
    const LLVector3 a = gAgent.getPosAgentFromGlobal(from), b = gAgent.getPosAgentFromGlobal(to);
    LLVector3 dir = b - a;
    const F32 length = dir.normalize();
    if (length < .05f) return 1;
    LLVector3 start = a;
    for (int tries = 0; tries < 4; ++tries)
    {
        LLVector4a start4, end4, hit;
        start4.load3(start.mV);
        end4.load3(b.mV);
        S32 face = -1;
        LLViewerObject* object = gPipeline.lineSegmentIntersectInWorld(start4, end4, false, false, true, false,
                                                                       &face, nullptr, nullptr, &hit);
        if (!object) return 1;
        const LLVector3 point(hit.getF32ptr());
        const F32 reach = (point - a) * dir;
        if (object->isAvatar() || object->getAvatar())
        {
            // Look past people and their attachments (your own hair included).
            start = point + dir * .05f;
            if (reach + .05f >= length) return 1;
            continue;
        }
        return llclamp((reach - (F32)gap) / length, 0.f, 1.f);
    }
    return 1;
}

void watchFreeLook(const LLVector3d& camera, const LLVector3d& focus, F64 now)
{
    static LLCachedControl<bool> comeBack(gSavedSettings, "AeloSmartCameraReturn");
    if (!comeBack())
    {
        look = Look();
        return;
    }
    const MASK mask = gKeyboard ? gKeyboard->currentMask(false) : 0;
    const bool busy = gViewerWindow->getLeftMouseDown() || gViewerWindow->getRightMouseDown() ||
        gViewerWindow->getMiddleMouseDown() || (mask & (MASK_ALT | MASK_CONTROL)) != 0 ||
        LLSelectMgr::getInstance()->getSelection()->getObjectCount() > 0;
    const bool moved = !look.valid || (camera - look.camera).magVec() > .01 || (focus - look.focus).magVec() > .01;
    if (mask & MASK_ALT) look.byUser = true;
    if (busy || moved) look.since = now;
    look.valid = true;
    look.camera = camera;
    look.focus = focus;
    if (!look.byUser || look.pending || now - look.since < number("AeloSmartCameraReturnDelay", .5, 30, 3)) return;
    // Glide back on the next idle, never from inside the camera update.
    look.pending = true;
    look.since = now;
    doOnIdleOneTime([]()
    {
        look.pending = false;
        if (enabled() && !gAgentCamera.getFocusOnAvatar() && gAgentCamera.cameraThirdPerson() &&
            !gAgentCamera.isAurexaTracking())
            gAgentCamera.setFocusOnAvatar(true, ANIMATE);
    });
}
}

bool enabled()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloSmartCamera");
    return on();
}

Mode mode()
{
    if (!isAgentAvatarValid() || !gAgentAvatarp->isSitting() || !gAgentAvatarp->getParent())
    {
        sDrivingSeat.setNull();
        return Walking;
    }
    LLViewerObject* seat = ((LLViewerObject*)gAgentAvatarp->getParent())->getRootEdit();
    if (!seat) return Sitting;
    if (seat->flagUsePhysics() || gAgent.getVelocity().magVec() > 2.f) sDrivingSeat = seat->getID();
    return seat->getID() == sDrivingSeat ? Driving : Sitting;
}

const char* modeName(Mode mode)
{
    return mode == Driving ? "Driving" : mode == Sitting ? "Sitting" : "Walking";
}

std::string presetSetting(Mode mode, const char* value)
{
    return std::string("AeloSmartCam") + kModes[llclamp((int)mode, 0, 2)] + value;
}

void apply(const Frame& frame, LLVector3d& camera, LLVector3d& focus)
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (!enabled() || !frame.thirdPerson || frame.blocked)
    {
        s = State();
        look = Look();
        return;
    }
    if (frame.freeLook)
    {
        // Alt-camera already starts from where the Smart Camera put you, so
        // dropping the framing here does not jump.
        s = State();
        watchFreeLook(camera, focus, now);
        return;
    }
    look = Look();
    if (!frame.onAvatar)
    {
        s = State();
        return;
    }

    LLVector3d offset = camera - focus;
    if (offset.magVec() < .05) return;
    double dt = LLFrameTimer::getFrameDeltaTimeF32();
    if (!std::isfinite(dt) || dt < 0) dt = 0;
    if (dt > .5) dt = .5;

    static LLCachedControl<bool> mirror(gSavedSettings, "AeloSmartCameraMirror");
    static LLCachedControl<bool> walls(gSavedSettings, "AeloSmartCameraWalls");
    static LLCachedControl<bool> reduced(gSavedSettings, "AurexaReducedMotion");
    const Mode m = mode();
    const S32 shoulder = gSavedSettings.getS32(presetSetting(m, "Shoulder"));
    double sign = shoulder == 1 ? 1. : shoulder == 2 ? -1. : 0.;
    if (mirror()) sign = -sign;
    const double wantSide = sign * number(presetSetting(m, "Side"), 0, 1.5, .45);
    const double wantScale = number(presetSetting(m, "Distance"), .4, 2.5, 1);
    const double wantHeight = number(presetSetting(m, "Height"), -1, 2, 0);
    double follow = number("AeloSmartCameraFollow", 0, 1.5, .25);
    double easeOut = number("AeloSmartCameraEaseOut", .05, 3, .6);
    if (reduced()) { follow = llmin(follow, .05); easeOut = llmin(easeOut, .1); }

    if (!s.valid)
    {
        s = State();
        s.valid = true;
    }
    // Walking, sitting and driving each glide into their own view.
    s.side = ease(s.side, wantSide, dt, follow);
    s.height = ease(s.height, wantHeight, dt, follow);
    s.scale = ease(s.scale, wantScale, dt, follow);

    LLVector3d left(frame.leftAxis);
    left.mdV[VZ] = 0;
    if (left.normalize() < .001) left.setZero();
    const LLVector3d shoulderFocus = focus + left * s.side;
    LLVector3d view = offset * s.scale;
    view.mdV[VZ] += s.height;

    // Indoors: check about 30 times a second (or at once after a big move)
    // whether a wall or ceiling is between your head and the camera.
    if (walls())
    {
        const double gap = number("AeloSmartCameraWallGap", .05, 1, .3);
        if (now >= s.nextCheck || (shoulderFocus + view - s.checkedCamera).magVec() > .5)
        {
            s.wantSideClear = clearFraction(focus, shoulderFocus, .15);
            const LLVector3d from = focus + left * (s.side * s.wantSideClear);
            const double length = view.magVec();
            const double closest = length > .01 ? llmin(1., .35 / length) : 1.;
            s.wantClear = llmax(closest, clearFraction(from, from + view, gap));
            s.checkedCamera = shoulderFocus + view;
            s.nextCheck = now + 1. / 30.;
        }
    }
    else
    {
        s.wantClear = s.wantSideClear = 1;
    }
    // Move in quickly so the avatar stays in sight; ease back out gently.
    s.clear = ease(s.clear, s.wantClear, dt, s.wantClear < s.clear ? .03 : easeOut);
    s.sideClear = ease(s.sideClear, s.wantSideClear, dt, s.wantSideClear < s.sideClear ? .03 : easeOut);

    focus = focus + left * (s.side * s.sideClear);
    camera = focus + view * s.clear;
}

void useCurrentView(Mode mode)
{
    const std::string name = presetSetting(mode, "Distance");
    const double zoom = gAgentCamera.getCurrentCameraZoomFraction();
    gSavedSettings.setF32(name, (F32)llclamp(number(name, .4, 2.5, 1) * zoom, .4, 2.5));
    gAgentCamera.resetCameraZoomFraction();
}

void restoreDefaults()
{
    for (const char* name : kGeneral)
        if (LLControlVariable* control = gSavedSettings.getControl(name)) control->resetToDefault(true);
    for (int m = 0; m < 3; ++m)
        for (const char* value : kValues)
            if (LLControlVariable* control = gSavedSettings.getControl(presetSetting((Mode)m, value)))
                control->resetToDefault(true);
}
}

bool LLFloaterAeloSmartCamera::postBuild()
{
    getChild<LLRadioGroup>("preset")->setCommitCallback([this](LLUICtrl* ctrl, const LLSD&)
    {
        showPreset((AeloSmartCamera::Mode)llclamp(static_cast<LLRadioGroup*>(ctrl)->getSelectedIndex(), 0, 2));
    });
    getChild<LLButton>("use_view")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        AeloSmartCamera::useCurrentView(mEditing);
        showPreset(mEditing);
        getChild<LLTextBox>("saved")->setText(std::string("Saved your zoom as the ") + AeloSmartCamera::modeName(mEditing) + " view.");
    });
    getChild<LLButton>("defaults")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        AeloSmartCamera::restoreDefaults();
        showPreset(mEditing);
        getChild<LLTextBox>("saved")->setText(std::string("Back to the original settings."));
    });
    return true;
}

void LLFloaterAeloSmartCamera::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    getChild<LLTextBox>("saved")->setText(LLStringUtil::null);
    showPreset(AeloSmartCamera::mode());
}

void LLFloaterAeloSmartCamera::showPreset(AeloSmartCamera::Mode mode)
{
    mEditing = mode;
    getChild<LLRadioGroup>("preset")->setSelectedIndex((S32)mode);
    // The same sliders edit whichever preset you picked.
    const char* boxes[4][2] = {{"shoulder", "Shoulder"}, {"side", "Side"}, {"distance", "Distance"}, {"height", "Height"}};
    for (const auto& box : boxes)
        getChild<LLUICtrl>(box[0])->setControlName(AeloSmartCamera::presetSetting(mode, box[1]));
}

void LLFloaterAeloSmartCamera::draw()
{
    const AeloSmartCamera::Mode now = AeloSmartCamera::mode();
    std::string status;
    if (!AeloSmartCamera::enabled()) status = "Smart Camera is off. Your settings are kept for when you turn it on.";
    else status = std::string("On. Using the ") + AeloSmartCamera::modeName(now) + " view now.";
    getChild<LLTextBox>("status")->setText(status);
    getChild<LLButton>("use_view")->setEnabled(AeloSmartCamera::enabled() && now == mEditing);
    LLFloater::draw();
}
