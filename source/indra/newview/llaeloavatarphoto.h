// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llimage.h"
#include "llpointer.h"
#include "v4color.h"
#include <string>

// Pictures of you taken with the viewer's own renderer, exactly as you look
// in-world: every material, alpha, glow, tint and attachment as Second Life
// draws it. Used by the outfit pictures, the 360 turns, the login picture,
// the loading screen, Rig Preview's "you" view and Outfits & Appearance.
//
// While a Studio is open only you (and what you wear) are drawn, on your
// screen too, so open one around a group of shots rather than per shot: the
// scene is rebuilt when it opens and when it closes. Shots run on the main
// thread outside drawing (from idle), never inside a draw() call.
namespace AeloAvatarPhoto
{
struct View
{
    float yaw = 0.f;    // degrees around you; 0 is in front of your face, 180 behind
    float pitch = 4.f;  // degrees the camera looks down from
    float zoom = 1.f;   // 1 is the whole figure, 2.5 head and shoulders
    S32 width = 384, height = 512;
};

// Can a picture be taken right now? `why` says what is missing, in plain words.
bool available(std::string* why = nullptr);

class Studio
{
public:
    Studio();
    ~Studio();
    Studio(const Studio&) = delete;
    Studio& operator=(const Studio&) = delete;
    bool open() const { return mOpen; }
    // Measures your figure again (after a pose change). A sequence keeps the
    // first measurement so the camera holds still between frames.
    void reframe();
private:
    bool mOpen = false;
};

// One picture of you with a clear background (straight RGBA), or null.
// Needs an open Studio.
LLPointer<LLImageRaw> shoot(const View& view);

// Backgrounds for a finished picture.
enum class Backdrop { Clear, Studio, Solid, Grid };
// Lays a clear picture over a backdrop; Clear returns it unchanged.
LLPointer<LLImageRaw> onBackdrop(const LLPointer<LLImageRaw>& clear, Backdrop backdrop, const LLColor4& tone);
}
