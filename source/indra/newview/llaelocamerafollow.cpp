/** Aelo camera follow. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelocamerafollow.h"
#include "llaelocamerafollowpolicy.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llframetimer.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include <cmath>

namespace AeloCameraFollow
{
namespace
{
namespace Rules = AeloCameraFollowPolicy;

bool sOn = false;            // photo mode asked the camera to follow
LLUUID sWho;                 // whom or what
bool sObject = false;        // an object, not a part of a person
int sBone = 0;               // which part of a person
int sHow = Rules::Ride;
bool sTurns = false;
int sPicking = 0;            // the next click chooses: 1 a person, 2 an object
bool sPinned = false;        // following has just begun: keep the camera where it is
LLVector3d sPin;
bool sHave = false;          // sTracked is from the frame before
LLVector3d sTracked;         // where the subject was
LLVector3d sMoved;           // how far it went this frame, for the fly camera
double sTurned = 0;          // and how far the camera swung
U32 sFrame = 0;              // the frame those two belong to
Rules::Swing sSwing;

Rules::Vec vec(const LLVector3d& v) { return {v.mdV[VX], v.mdV[VY], v.mdV[VZ]}; }
LLVector3d vec(const Rules::Vec& v) { return LLVector3d(v.x, v.y, v.z); }

LLViewerObject* followed()
{
    LLViewerObject* object = sWho.isNull() ? nullptr : gObjectList.findObject(sWho);
    return object && !object->isDead() ? object : nullptr;
}

// Which way the subject faces across the ground.
bool facing(double& yaw)
{
    LLViewerObject* object = followed();
    if (!object) return false;
    LLQuaternion turn;
    if (sObject) turn = object->getRenderRotation();
    else
    {
        auto* avatar = dynamic_cast<LLVOAvatar*>(object);
        LLJoint* joint = avatar ? avatar->getJoint(Rules::kBones[Rules::boneIndex(sBone)].joint) : nullptr;
        if (!joint) return false;
        turn = joint->getWorldRotation();
    }
    const LLVector3 ahead = LLVector3::x_axis * turn;
    return Rules::heading({ahead.mV[VX], ahead.mV[VY], ahead.mV[VZ]}, yaw);
}

bool start(const LLUUID& id, bool object)
{
    // The camera keeps its place: it turns to look, it does not jump.
    const LLVector3d camera = gAgentCamera.getCameraPositionGlobal();
    sOn = false; // the tracker sets its own focus while it starts
    const std::string joint = object ? std::string() : std::string(Rules::kBones[Rules::boneIndex(sBone)].joint);
    if (!gAgentCamera.startAurexaTracking(id, joint)) return false;
    sOn = true;
    sWho = id;
    sObject = object;
    sPinned = true;
    sPin = camera;
    sHave = false;
    sSwing.clear();
    sPicking = 0;
    return true;
}
}

bool on()
{
    // Reset view, a teleport or a subject that left ends the tracking under us.
    if (sOn && !gAgentCamera.isAurexaTracking())
    {
        sOn = false;
        sHave = false;
        sSwing.clear();
    }
    return sOn;
}

int kind()
{
    if (!on()) return Rules::Nothing;
    return sObject ? Rules::Object : sWho == gAgentID ? Rules::Me : Rules::Someone;
}

std::string what()
{
    if (!on()) return std::string();
    if (sObject) return "an object";
    const std::string part = Rules::kBones[Rules::boneIndex(sBone)].said;
    if (sWho == gAgentID) return "your " + part;
    auto* avatar = dynamic_cast<LLVOAvatar*>(followed());
    const std::string name = avatar ? avatar->getFullname() : std::string();
    return name.empty() ? "their " + part : name + "'s " + part;
}

bool followMe() { return isAgentAvatarValid() && start(gAgentID, false); }

void pickNext(int kind) { sPicking = kind == 1 || kind == 2 ? kind : 0; }
int picking() { return sPicking; }

bool pick(S32 x, S32 y, std::string& words)
{
    if (!sPicking || !gViewerWindow) return false;
    const LLPickInfo hit = gViewerWindow->pickImmediate(x, y, true, true);
    LLViewerObject* object = hit.getObject().get();
    if (object && object->isHUDAttachment()) object = nullptr;
    LLVOAvatar* person = !object ? nullptr : object->isAvatar() ? dynamic_cast<LLVOAvatar*>(object) : object->getAvatar();
    // A person stands for themself even when an object was asked for; what they wear is an object.
    const bool wantsPerson = sPicking == 1 || (object && object->isAvatar());
    if (wantsPerson)
    {
        if (!person) { words = "No one there \xC2\xB7 click a person"; return true; }
        if (start(person->getID(), false)) words = "The camera follows " + what();
        else words = "That person is not ready yet \xC2\xB7 try again in a moment";
        return true;
    }
    LLViewerObject* root = object ? object->getRootEdit() : nullptr;
    if (!root) { words = "Nothing there to follow \xC2\xB7 click an object"; return true; }
    if (start(root->getID(), true)) words = "The camera follows that object";
    else words = "That object cannot be followed \xC2\xB7 try another";
    return true;
}

int bone() { return sBone; }
void setBone(int bone)
{
    sBone = Rules::boneIndex(bone);
    if (on() && !sObject) start(sWho, false);
}

int how() { return sHow; }
void setHow(int how) { sHow = how == Rules::Aim ? Rules::Aim : Rules::Ride; }
bool turns() { return sTurns; }
void setTurns(bool turn) { sTurns = turn; sSwing.clear(); }
bool staysPut() { return sHow == Rules::Aim && on(); }

void stop()
{
    sPicking = 0;
    if (on()) gAgentCamera.stopAurexaTracking("Tracking off.");
    sOn = false;
    sHave = false;
    sSwing.clear();
}

void shape(const LLVector3d& before, const LLVector3d& after, const LLVector3d& tracked,
           LLVector3d& offsetTarget, LLVector3d& offset)
{
    if (!on()) return;
    sFrame = LLFrameTimer::getFrameCount();
    sTurned = 0;
    if (sPinned)
    {
        sPinned = false;
        offsetTarget = offset = sPin - after;
        sTracked = tracked;
        sHave = true;
        sMoved.clear();
        return;
    }
    const LLVector3d moved = sHave ? tracked - sTracked : LLVector3d::zero;
    sTracked = tracked;
    sHave = true;
    sMoved = moved;
    offsetTarget = vec(Rules::carried(vec(offsetTarget), vec(before), vec(after), vec(moved), sHow));
    offset = vec(Rules::carried(vec(offset), vec(before), vec(after), vec(moved), sHow));
    if (sHow != Rules::Ride || !sTurns)
    {
        sSwing.clear();
        return;
    }
    static LLCachedControl<F32> response(gSavedSettings, "AurexaTrackingResponse");
    static LLCachedControl<bool> reduced(gSavedSettings, "AurexaReducedMotion");
    double yaw = 0;
    const bool valid = facing(yaw);
    sTurned = sSwing.step(valid, yaw, LLFrameTimer::getFrameDeltaTimeF32(), reduced() ? 0. : Rules::swingHalfLife(response()));
    if (sTurned == 0) return;
    offsetTarget = vec(Rules::swung(vec(offsetTarget), sTurned));
    offset = vec(Rules::swung(vec(offset), sTurned));
}

void carry(LLVector3d& position, F32& yaw, F32& wantYaw, F32& wantPitch, F32& distance)
{
    if (!on() || !sHave || sFrame != LLFrameTimer::getFrameCount()) return;
    if (sHow == Rules::Ride)
    {
        position += sMoved;
        if (sTurned != 0)
        {
            position = sTracked + vec(Rules::swung(vec(position - sTracked), sTurned));
            yaw += F32(sTurned);
            wantYaw += F32(sTurned);
        }
        return;
    }
    const LLVector3d to = sTracked - position;
    const F64 away = to.magVec();
    if (!std::isfinite(away) || away < .1) return;
    distance = llclamp(F32(away), .1f, 256.f);
    wantYaw = F32(std::atan2(to.mdV[VY], to.mdV[VX]));
    wantPitch = F32(std::asin(llclamp(to.mdV[VZ] / away, -1., 1.)));
}
}
