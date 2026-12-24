/** Aelo Smart Camera. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelosmartcamera.h"
#include "llaelosmartcamerapolicy.h"
#include "llaeloworldline.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llaurexacameramotion.h"
#include "llbutton.h"
#include "llcallbacklist.h"
#include "lldrawable.h"
#include "llface.h"
#include "llframetimer.h"
#include "llkeyboard.h"
#include "llradiogroup.h"
#include "llselectmgr.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llworld.h"
#include "pipeline.h"
#include <cmath>

namespace AeloSmartCamera
{
namespace
{
namespace Rules = AeloSmartCameraPolicy;

const char* kGeneral[] = {"AeloSmartCameraWalls", "AeloSmartCameraWallGap", "AeloSmartCameraEaseOut",
    "AeloSmartCameraFollow", "AeloSmartCameraReturn", "AeloSmartCameraReturnDelay", "AeloSmartCameraMirror",
    "AeloSmartCameraSwap", "AeloSmartCameraPull", "AeloSmartCameraLead"};
const char* kSaved = "AeloSmartCameraSaved";

// Smoothed framing. Everything starts from the native view (no offset) so
// turning the camera on, leaving free look or ending a teleport eases in.
struct State
{
    bool valid = false;
    double side = 0, height = 0, look = 0, scale = 1; // the view as shown
    double clear = 1, sideClear = 1;                  // how much of the arm and the shoulder step is free (0..1)
    double wantClear = 1, wantSideClear = 1;          // the latest wall check
    double head = .65;                                // your head above where you stand
    LLVector3d lead;                                  // how far the look point leads the way you go
    LLVector3d left;                                  // left as the camera sees it
    bool haveLeft = false;
    F64 nextCheck = 0, lastCheck = 0;
    LLVector3d checkedCamera;
    Rules::Swap swap;                                 // stepped to the other shoulder for a wall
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
F64 sRanAt = -10.;   // running holds for a moment, so a stumble does not swap views

Rules::Vec vec(const LLVector3d& v) { return {v.mdV[VX], v.mdV[VY], v.mdV[VZ]}; }
LLVector3d vec(const Rules::Vec& v) { return LLVector3d(v.x, v.y, v.z); }

double number(const std::string& name, double lo, double hi, double fallback)
{
    LLControlVariable* control = gSavedSettings.getControl(name);
    return control ? AurexaCameraMotion::bounded(control->getValue().asReal(), lo, hi, fallback) : fallback;
}

double ease(double current, double target, double dt, double half_life)
{
    return current + (target - current) * AurexaCameraMotion::blend(dt, half_life);
}

Rules::Framing framing(int view)
{
    Rules::Framing f{};
    f.shoulder = gSavedSettings.getS32(presetSetting(view, "Shoulder"));
    f.side = number(presetSetting(view, "Side"), 0, Rules::kSideMost, .45);
    f.distance = number(presetSetting(view, "Distance"), Rules::kDistanceLeast, Rules::kDistanceMost, 1);
    f.height = number(presetSetting(view, "Height"), Rules::kHeightLeast, Rules::kHeightMost, 0);
    f.look = number(presetSetting(view, "Look"), Rules::kLookLeast, Rules::kLookMost, 0);
    return Rules::bounded(f);
}

void setFraming(int view, const Rules::Framing& wanted)
{
    const Rules::Framing f = Rules::bounded(wanted);
    gSavedSettings.setS32(presetSetting(view, "Shoulder"), f.shoulder);
    gSavedSettings.setF32(presetSetting(view, "Side"), F32(f.side));
    gSavedSettings.setF32(presetSetting(view, "Distance"), F32(f.distance));
    gSavedSettings.setF32(presetSetting(view, "Height"), F32(f.height));
    gSavedSettings.setF32(presetSetting(view, "Look"), F32(f.look));
}

// Every setting the window changes.
template <class Do> void eachSetting(Do&& act)
{
    for (const char* name : kGeneral) act(std::string(name));
    for (int v = 0; v < Rules::kViews; ++v)
        for (const char* value : Rules::kValues) act(presetSetting(v, value));
}

std::string slotKey(int slot) { return llformat("%d", llclamp(slot, 1, 3)); }

// What you sit on, if anything.
LLViewerObject* seatRoot()
{
    if (!isAgentAvatarValid() || !gAgentAvatarp->isSitting() || !gAgentAvatarp->getParent()) return nullptr;
    return ((LLViewerObject*)gAgentAvatarp->getParent())->getRootEdit();
}

// People, what they wear (your own hair included) and the car you sit in are
// never in the camera's way.
bool inTheWay(LLViewerObject* object)
{
    if (!object || object->isAvatar() || object->isAttachment() || object->getAvatar()) return false;
    const LLViewerObject* seat = seatRoot();
    return !seat || object->getRootEdit() != seat;
}

// Behind the camera and never on the screen yet, so its picture is not loaded
// and it may turn out to be see-through. It does not hold the camera in: once
// the camera is past it, it is on the screen and counts for what it is.
bool notSeenYet(LLViewerObject* object, S32 face)
{
    LLDrawable* drawable = object->mDrawable;
    if (!drawable || drawable->isVisible() || face < 0 || face >= drawable->getNumFaces()) return false;
    const LLTextureEntry* look = object->getTE(U8(face));
    if (!look || look->getGLTFRenderMaterial()) return false;
    const LLFace* shown = drawable->getFace(face);
    const LLViewerTexture* picture = shown ? shown->getTexture() : nullptr;
    return picture && !picture->hasGLTexture();
}

// How far (0..1) the line from 'from' to 'to' is clear, keeping 'gap' metres
// from whatever is in the way. The wall behind the camera is not on the screen
// and counts all the same, or the camera would back out through it.
double clearFraction(const LLVector3d& from, const LLVector3d& to, double gap)
{
    const LLVector3 a = gAgent.getPosAgentFromGlobal(from), b = gAgent.getPosAgentFromGlobal(to);
    LLVector3 dir = b - a;
    const F32 length = dir.normalize();
    if (length < .05f) return 1;
    const AeloWorldLine::Only ahead(&inTheWay);
    LLVector3 start = a;
    for (int tries = 0; tries < 6; ++tries)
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
        if (!inTheWay(object) || notSeenYet(object, face))
        {
            // Look past it: a name tag stops a line too.
            start = point + dir * .05f;
            if (reach + .05f >= length) return 1;
            continue;
        }
        return Rules::clearOf(reach, gap, length);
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

int view()
{
    bool sitting = false, driving = false;
    if (isAgentAvatarValid() && gAgentAvatarp->isSitting() && gAgentAvatarp->getParent())
    {
        sitting = true;
        if (LLViewerObject* seat = seatRoot())
        {
            if (seat->flagUsePhysics() || gAgent.getVelocity().magVec() > 2.f) sDrivingSeat = seat->getID();
            driving = seat->getID() == sDrivingSeat;
        }
    }
    else sDrivingSeat.setNull();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    LLVector3 across = gAgent.getVelocity();
    across.mV[VZ] = 0.f;
    if (!sitting && (gAgent.getRunning() || gAgent.getAlwaysRun()) && across.magVec() > 1.5f) sRanAt = now;
    return Rules::viewOf(sitting, driving, gAgent.getFlying(), now - sRanAt < .6);
}

std::string status()
{
    if (!enabled()) return "Smart Camera is off. Your settings are kept for when you turn it on.";
    std::string words = std::string("On. Using the ") + Rules::kNames[Rules::viewIndex(view())] + " view now.";
    if (s.valid && s.swap.swapped) words += " Stepped to the other shoulder for a wall.";
    else if (s.valid && s.clear < .9) words += " Moved in for a wall.";
    return words;
}

std::string presetSetting(int view, const char* value)
{
    return std::string("AeloSmartCam") + Rules::kKeys[Rules::viewIndex(view)] + value;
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
    if (!frame.onAvatar || !isAgentAvatarValid())
    {
        s = State();
        return;
    }
    if ((camera - focus).magVec() < .05) return;
    double dt = LLFrameTimer::getFrameDeltaTimeF32();
    if (!std::isfinite(dt) || dt < 0) dt = 0;
    if (dt > .5) dt = .5;

    static LLCachedControl<bool> mirror(gSavedSettings, "AeloSmartCameraMirror");
    static LLCachedControl<bool> walls(gSavedSettings, "AeloSmartCameraWalls");
    static LLCachedControl<bool> stepAside(gSavedSettings, "AeloSmartCameraSwap");
    static LLCachedControl<bool> reduced(gSavedSettings, "AurexaReducedMotion");
    const Rules::Framing want = framing(view());
    double follow = number("AeloSmartCameraFollow", 0, 1.5, .25);
    double easeOut = number("AeloSmartCameraEaseOut", .05, 3, .6);
    double pull = number("AeloSmartCameraPull", 0, 1, .3);
    double leadSeconds = number("AeloSmartCameraLead", 0, .5, .1);
    // Reduced motion: no drifting with speed, and everything settles at once.
    if (reduced()) { follow = llmin(follow, .05); easeOut = llmin(easeOut, .1); pull = 0; leadSeconds = 0; }

    if (!s.valid)
    {
        s = State();
        s.valid = true;
    }
    const LLVector3d velocity(gAgent.getVelocity());
    // Your own shoulder choice; the camera may be on the other one for a wall.
    const double shoulder = Rules::sideSign(want.shoulder, mirror(), false);
    const double wantSide = Rules::sideSign(want.shoulder, mirror(), s.swap.swapped) * want.side;
    // Walking, running, flying, sitting and driving each glide into their own view.
    s.side = ease(s.side, wantSide, dt, follow);
    s.height = ease(s.height, want.height, dt, follow);
    s.look = ease(s.look, want.look, dt, follow);
    s.scale = ease(s.scale, Rules::pulled(want.distance, pull, velocity.magVec()), dt, llmax(follow, .3));
    s.lead += (vec(Rules::lead(vec(velocity), leadSeconds)) - s.lead) * AurexaCameraMotion::blend(dt, llmax(follow, .2));

    // Where you stand, and your head above it. The head is eased so a dance
    // does not shake the camera when it is close.
    const LLVector3d avatar = gAgent.getPositionGlobal();
    double headUp = .65;
    if (LLJoint* head = gAgentAvatarp->getJoint("mHead"))
        headUp = AurexaCameraMotion::bounded(gAgent.getPosGlobalFromAgent(head->getWorldPosition()).mdV[VZ] - avatar.mdV[VZ], -1, 2.5, .65);
    s.head = ease(s.head, headUp, dt, .3);
    const LLVector3d pivot = avatar + LLVector3d(0, 0, s.head);

    // Left across the picture, not across your avatar.
    Rules::Vec seenLeft;
    if (Rules::leftOf(vec(camera), vec(focus), seenLeft))
    {
        s.left = vec(seenLeft);
        s.haveLeft = true;
    }
    else if (!s.haveLeft)
    {
        s.left = LLVector3d(gAgent.getLeftAxis());
        s.left.mdV[VZ] = 0;
        if (s.left.normalize() < .001) s.left.setZero();
    }
    const Rules::Vec left = vec(s.left);
    const auto placed = [&](double side)
    {
        return Rules::place(vec(avatar), vec(camera), vec(focus), left, side, s.scale, s.height, s.look, vec(s.lead));
    };

    // Walls: about 30 times a second (or at once after a big move) look along
    // the shoulder step and along the arm from your head to the camera.
    if (walls())
    {
        const LLVector3d wanted = vec(placed(s.side).camera);
        if (now >= s.nextCheck || (wanted - s.checkedCamera).magVec() > .5)
        {
            const double gap = number("AeloSmartCameraWallGap", .05, 1, .3);
            double wantedClear = 1, otherClear = 1;
            if (shoulder != 0 && want.side > .02)
            {
                const LLVector3d over = s.left * (shoulder * want.side);
                wantedClear = clearFraction(pivot, pivot + over, .15);
                // The other shoulder is only looked at when it could matter.
                if (stepAside() && (wantedClear < .95 || s.swap.swapped)) otherClear = clearFraction(pivot, pivot - over, .15);
            }
            const bool swapped = s.swap.step(stepAside() && shoulder != 0, wantedClear, otherClear, llclamp(now - s.lastCheck, 0., .5));
            s.wantSideClear = swapped ? otherClear : wantedClear;
            const double side = s.side * s.wantSideClear;
            const LLVector3d shoulderPoint = pivot + s.left * side, at = vec(placed(side).camera);
            s.wantClear = llmax(Rules::closest((at - shoulderPoint).magVec()), clearFraction(shoulderPoint, at, gap));
            s.checkedCamera = wanted;
            s.nextCheck = now + 1. / 30.;
            s.lastCheck = now;
        }
    }
    else
    {
        s.wantClear = s.wantSideClear = 1;
        s.swap.clear();
    }
    // Move in quickly so the avatar stays in sight; ease back out gently.
    s.clear = ease(s.clear, s.wantClear, dt, s.wantClear < s.clear ? .03 : easeOut);
    s.sideClear = ease(s.sideClear, s.wantSideClear, dt, s.wantSideClear < s.sideClear ? .03 : easeOut);

    const double side = s.side * s.sideClear;
    const Rules::Placed out = placed(side);
    LLVector3d position = vec(Rules::pulledIn(vec(pivot + s.left * side), out.camera, s.clear));
    // Never under the ground: a low camera on a slope stays above it.
    const F64 land = LLWorld::getInstance()->resolveLandHeightGlobal(position) + .2;
    if (position.mdV[VZ] < land) position.mdV[VZ] = land;
    camera = position;
    focus = vec(out.focus);
}

void useCurrentView(int view)
{
    const std::string name = presetSetting(view, "Distance");
    const double zoom = gAgentCamera.getCurrentCameraZoomFraction();
    gSavedSettings.setF32(name, (F32)llclamp(number(name, Rules::kDistanceLeast, Rules::kDistanceMost, 1) * zoom,
        Rules::kDistanceLeast, Rules::kDistanceMost));
    gAgentCamera.resetCameraZoomFraction();
}

void copyToAll(int view)
{
    const Rules::Framing same = framing(view);
    for (int v = 0; v < Rules::kViews; ++v)
        if (v != Rules::viewIndex(view)) setFraming(v, same);
}

void applyStyle(int style)
{
    const Rules::Style& chosen = Rules::kStyles[Rules::styleIndex(style)];
    for (int v = 0; v < Rules::kViews; ++v) setFraming(v, chosen.views[v]);
}

bool slotFilled(int slot)
{
    return gSavedSettings.getLLSD(kSaved).has(slotKey(slot));
}

void saveSlot(int slot)
{
    LLSD all = gSavedSettings.getLLSD(kSaved);
    if (!all.isMap()) all = LLSD::emptyMap();
    LLSD one = LLSD::emptyMap();
    eachSetting([&one](const std::string& name)
    {
        if (LLControlVariable* control = gSavedSettings.getControl(name)) one[name] = control->getValue();
    });
    all[slotKey(slot)] = one;
    gSavedSettings.setLLSD(kSaved, all);
}

bool loadSlot(int slot)
{
    const LLSD all = gSavedSettings.getLLSD(kSaved);
    if (!all.has(slotKey(slot))) return false;
    const LLSD one = all[slotKey(slot)];
    eachSetting([&one](const std::string& name)
    {
        if (!one.has(name)) return;
        if (LLControlVariable* control = gSavedSettings.getControl(name)) control->set(one[name]);
    });
    return true;
}

void restoreDefaults()
{
    eachSetting([](const std::string& name)
    {
        if (LLControlVariable* control = gSavedSettings.getControl(name)) control->resetToDefault(true);
    });
}
}

bool LLFloaterAeloSmartCamera::postBuild()
{
    namespace Rules = AeloSmartCameraPolicy;
    getChild<LLRadioGroup>("preset")->setCommitCallback([this](LLUICtrl* ctrl, const LLSD&)
    {
        showView(static_cast<LLRadioGroup*>(ctrl)->getSelectedIndex());
    });
    for (int style = 0; style < Rules::kStyleCount; ++style)
        getChild<LLButton>(llformat("style_%d", style))->setClickedCallback([this, style](LLUICtrl*, const LLSD&)
        {
            AeloSmartCamera::applyStyle(style);
            showView(mEditing);
            say(std::string("All five views now start from ") + Rules::kStyles[style].name + ". Change anything you like.");
        });
    getChild<LLButton>("use_view")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        AeloSmartCamera::useCurrentView(mEditing);
        showView(mEditing);
        say(std::string("Saved your zoom as the ") + Rules::kNames[mEditing] + " view.");
    });
    getChild<LLButton>("copy_all")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        AeloSmartCamera::copyToAll(mEditing);
        say(std::string("All five views now match the ") + Rules::kNames[mEditing] + " view.");
    });
    for (int slot = 1; slot <= 3; ++slot)
    {
        getChild<LLButton>(llformat("load_%d", slot))->setClickedCallback([this, slot](LLUICtrl*, const LLSD&)
        {
            const bool loaded = AeloSmartCamera::loadSlot(slot);
            showView(mEditing);
            say(loaded ? llformat("Using your setup %d.", slot) : llformat("Setup %d is empty. Save into it first.", slot));
        });
        getChild<LLButton>(llformat("save_%d", slot))->setClickedCallback([this, slot](LLUICtrl*, const LLSD&)
        {
            AeloSmartCamera::saveSlot(slot);
            say(llformat("Saved everything here as setup %d.", slot));
        });
    }
    getChild<LLButton>("defaults")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        AeloSmartCamera::restoreDefaults();
        showView(mEditing);
        say("Back to the original settings. Your three setups are kept.");
    });
    return true;
}

void LLFloaterAeloSmartCamera::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    say(LLStringUtil::null);
    showView(AeloSmartCamera::view());
}

void LLFloaterAeloSmartCamera::say(const std::string& words)
{
    getChild<LLTextBox>("saved")->setText(words);
}

void LLFloaterAeloSmartCamera::showView(int view)
{
    namespace Rules = AeloSmartCameraPolicy;
    mEditing = Rules::viewIndex(view);
    getChild<LLRadioGroup>("preset")->setSelectedIndex(mEditing);
    // The same controls edit whichever view you picked.
    const char* boxes[5] = {"shoulder", "side", "distance", "height", "look"};
    for (int value = 0; value < 5; ++value)
        getChild<LLUICtrl>(boxes[value])->setControlName(AeloSmartCamera::presetSetting(mEditing, Rules::kValues[value]));
}

void LLFloaterAeloSmartCamera::draw()
{
    getChild<LLTextBox>("status")->setText(AeloSmartCamera::status());
    getChild<LLButton>("use_view")->setEnabled(AeloSmartCamera::enabled() && AeloSmartCamera::view() == mEditing);
    for (int slot = 1; slot <= 3; ++slot)
        getChild<LLButton>(llformat("load_%d", slot))->setEnabled(AeloSmartCamera::slotFilled(slot));
    LLFloater::draw();
}
