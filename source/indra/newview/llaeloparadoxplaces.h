// SPDX-License-Identifier: LGPL-2.1-only
// The places Paradox takes you back to: the last five you teleported away from,
// each with the picture you saw as you left and how far away everything in it
// was. They stay on this computer, in the folder of the account they belong to,
// and are never sent anywhere.
#pragma once
#include "stdtypes.h"
#include "v3dmath.h"
#include "v3math.h"
#include <string>

class LLRenderTarget;

namespace AeloParadox::Places
{
constexpr S32 KEPT = 5, CELLS = 6, ACROSS = 3;
struct Moment
{
    std::string file;       // what its pictures are called
    std::string region;
    LLVector3 within;       // where in it
    F64 when = 0.;          // seconds since 1970
    F32 shape = 1.9f;       // how wide its picture is for its height
    S32 cell = -1;          // where that is on the sheet
    bool seen = false;      // it is there
};
// Called in each frame of the HUD. busy: this is no moment to take a picture.
void tick(bool busy);
// The places behind you, the newest first. nullptr: not that many yet.
const Moment* slot(S32 which);
// When that was, in words.
std::string when(S32 which);
// You are on your way out of here / you are there. arrived() is false when you are still where you were.
void leaving();
bool arrived();
enum class Going { Yes, Here, Blocked, Nowhere };
Going go(S32 which);
// Lets go of all of them, on the disk too.
void forget();

// ---- for the drawing engine
// Room for the pictures. The first size it is asked for stays.
bool prepare(U32 width, U32 height);
LLRenderTarget& sheet();
// How much of each picture this window sees: across and down, for every cell.
void shares(F32 view, F32* to);
// A picture is wanted. where: left, bottom, width, height on the sheet.
bool wanted(S32* where);
// It is drawn. Reads it back and saves it, without holding anything up.
void drawn();
// Reads what the graphics card has finished and puts loaded pictures on the sheet.
void work();
void release();
}
