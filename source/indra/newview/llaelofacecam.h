/** Face Call's camera: you and the world behind you, filmed for the person you call. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "stdtypes.h"

class LLUUID;

// A Face Call shows each of you the other's face and the world behind them.
// The viewer films you from in front, as a phone held at arm's length would,
// and sends that picture, a few times a second, to the person you call through
// the Aelo service; theirs comes back the same way. Nothing is kept: the
// service holds only the newest picture, only until the other viewer takes it.
namespace AeloFaceCam
{
// The phone tells it each time it is drawn who the call is with, whether
// your camera is on, how close it frames you (0 face, 1 half, 2 all of you),
// whether the call's screen is on show, and whether the call is connected.
// You are filmed from the moment it rings, so you see yourself; pictures go
// between the two of you only once the call is connected. It stops by itself
// soon after the phone stops telling it.
void call(const LLUUID& other, bool camera, S32 framing, bool watching, bool connected);
// Which way your camera looks: at you, or flipped, the way you are facing, so
// the person you call sees what you see.
void flip(bool rear);
// The call is over.
void hangUp();

// Films you, when a picture is due, before the main view is drawn.
void film();
// How far the picture being taken right now sees, in metres, or 0 when none is.
F32 reach();
// Lets go of everything it keeps on the graphics card.
void release();

// Draws your own picture, as in a mirror, or theirs, filling (0, 0) to
// (width, height) of the current UI frame. False while there is none to show.
bool drawYou(S32 width, S32 height, F32 alpha);
bool drawThem(S32 width, S32 height, F32 alpha);
// Whether their viewer is passing pictures with yours, and whether their
// camera is off, as far as the service knows.
bool themHere();
bool themOff();
// Why your picture is not reaching them, in words for the phone, or empty.
const char* trouble();
}
