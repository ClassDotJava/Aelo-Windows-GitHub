/** Photo mode's tracking: the head, the upper body and the arms turn toward the
 * camera, the pointer or a spot you held, over whatever the avatar is doing.
 * Like the face tool it moves bones after animation and takes its changes off
 * again before the next frame. Local only: seen here and in your photos.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaelotrackpolicy.h"
#include <functional>

class LLVOAvatar;
class LLVector3;
namespace AeloTrack
{
bool on(int part);                      // AeloTrackPolicy::Part
void set(int part, bool on);            // the eyes are the face tool's "on the camera"
int target();                           // AeloTrackPolicy::Target
void setTarget(int target);             // Held keeps the spot it follows right now
float reach();                          // the two sliders, 0 to 1
void setReach(float slider);
float quick();
void setQuick(float slider);
bool following();                       // anything is turned on
void stop();                            // everything off; parts glide back to their animation

// Photo mode opened or closed: nothing follows.
void clear();
// True over photo mode's own keys and pages: the pointer is not pointing at the world there.
void setPointerTest(std::function<bool(int, int)> test);
// Where the eyes look when that is not the lens. False while it is the lens.
bool eyePoint(LLVector3& point);

// True while this avatar's bones are being turned: things attached to it wait for them.
bool wears(const LLVOAvatar& avatar);
// Around every avatar update (llaurexapose.cpp).
void beforeUpdate(LLVOAvatar& avatar);
bool afterUpdate(LLVOAvatar& avatar);   // true when bones were moved
}
