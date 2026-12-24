/** Photo mode's face tool: an expression laid over whatever the avatar is
 * doing. It moves the face bones of a mesh head after animation and takes its
 * changes off again before the next frame, so nothing is left behind and the
 * body keeps moving. Local only: it is seen here and in your photos.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaelofacepolicy.h"
#include <string>
#include <vector>

class LLVOAvatar;
namespace AeloFace
{
using AeloFacePolicy::Point;

// One dot moved on the drawn face. With both sides together, its twin follows.
void set(int control, Point value);
void rest(int control);                 // that dot back where it started
Point wanted(int control);
Point shown(int control);               // eased toward what is wanted; this is what the drawing and the head show
void choose(int preset);                // a ready-made expression
int chosen();                           // the ready-made one this is, or -1
void reset();                           // a resting face, eyes free again

float strength();
void setStrength(float amount);         // 0 to 1.5
bool together();
void setTogether(bool on);
int eyes();                             // AeloFacePolicy::Eyes
void setEyes(int mode);
bool active();                          // anything is on the face

// Faces you kept. Names are given for you ("Face 1", "Face 2").
std::vector<std::string> kept();
std::string keep();                     // the name it was given; empty when the shelf is full
void wear(const std::string& name);
void forget(const std::string& name);
std::string wearing();                  // the kept face this is, or empty

// Photo mode opened or closed: the face starts and ends at rest.
void clear();

// True while this avatar's face is being moved: things attached to it wait for the face.
bool wears(const LLVOAvatar& avatar);
// Around every avatar update (llaurexapose.cpp).
void beforeUpdate(LLVOAvatar& avatar);
bool afterUpdate(LLVOAvatar& avatar);   // true when bones were moved
}
