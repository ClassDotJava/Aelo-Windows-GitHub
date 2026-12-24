/** Aelo camera follow. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Photo mode's camera stays with one part of a person, or with an object:
 *  - it is carried along, or it stays put and turns to keep its subject in view;
 *  - it can swing round as the subject turns;
 *  - Alt-drag still circles and the wheel still moves in, round the subject.
 * It rides on the agent camera's own tracking, so it also works with the
 * interface hidden and while the fly camera is in charge. Nothing is saved. */
#pragma once
#include "lluuid.h"
#include "v3dmath.h"
#include <string>

namespace AeloCameraFollow
{
bool on();                 // the camera is following something for photo mode
int kind();                // AeloCameraFollowPolicy::Kind
std::string what();        // "your head", "an object"
bool followMe();
void pickNext(int kind);   // the next click on the world chooses Someone or an Object; 0 gives up
int picking();
bool pick(S32 x, S32 y, std::string& words); // a click on the world; true when it was taken
int bone();
void setBone(int bone);
int how();
void setHow(int how);
bool turns();
void setTurns(bool on);
bool staysPut();           // following, and the camera keeps its own place
void stop();

// Called by the agent camera once a frame, after the point it tracks has moved.
void shape(const LLVector3d& before, const LLVector3d& after, const LLVector3d& tracked,
           LLVector3d& offsetTarget, LLVector3d& offset);
// Called by the fly camera while it is in charge: the same following, for its own position and aim.
void carry(LLVector3d& position, F32& yaw, F32& wantYaw, F32& wantPitch, F32& distance);
}
