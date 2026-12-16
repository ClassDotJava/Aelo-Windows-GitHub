// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llimage.h"
#include "llpointer.h"
#include "v3dmath.h"
#include "v4color.h"
#include <memory>
#include <string>

// Pictures of you drawn by Rig Preview's renderer: your body and everything
// you wear, with their textures, on their own, without touching the world.
// It is light enough to draw every frame, so nothing in-world is hidden or
// rebuilt and the viewer doesn't stall. Used by the outfit pictures, the 360
// turns, the login picture, the loading screen and Outfits & Appearance.
//
// Its motions (idle, wave, flight) are loops that end where they begin, so
// recorded frames play back with no jump. Shots run on the main thread
// outside drawing (from idle), never inside a draw() call.
namespace AeloAvatarPhoto
{
// How you stand in the picture. Live is your pose in-world right now (your
// stand or AO); the others are the renderer's own looping motions.
enum class Pose { Live, Stand, Idle, Wave, Fly };

struct View
{
    float yaw = 0.f;    // degrees around you; 0 is in front of your face, 180 behind
    float pitch = 4.f;  // degrees the camera looks down from
    float zoom = 1.f;   // 1 is the whole figure, 2.5 head and shoulders
    S32 width = 384, height = 512;
    Pose pose = Pose::Live;
    float phase = 0.f;  // 0 to 1 through the motion's loop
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
    // Reads your outfit again if it changed since the Studio opened.
    void reframe();
private:
    bool mOpen = false;
};

// One picture of you with a clear background (straight RGBA), or null.
// Needs an open Studio.
LLPointer<LLImageRaw> shoot(const View& view);

// Loads your attachments fully without hiding anything, for as long as it
// lives: use it to wait before opening a Studio for the shot itself. A Studio
// does the same while it is open.
class Preload
{
public:
    Preload();
    ~Preload();
    Preload(const Preload&) = delete;
    Preload& operator=(const Preload&) = delete;
};

// While a Studio (or Preload) is open your attachments load fully: every texture (colour,
// normal, specular and material maps) at full size and every mesh at its
// highest detail, whatever your normal camera sees. True once all of it has
// loaded and finished rebuilding, so pictures never catch a half-loaded
// texture or a missing piece.
// `since` is when you started waiting; after a few seconds it gives up and
// says true, so a stuck download never blocks a picture.
bool texturesReady(F64 since);

// True once your outfit has really arrived on you: wearables loaded, no outfit
// change in progress, and every attachment in your outfit attached and drawn.
// Check it before a picture, or it can miss pieces that are still attaching.
bool outfitSettled();
// Changes whenever what you're wearing changes, including an attachment that
// arrives late. Compare it with the one a picture was taken at.
std::size_t outfitKey();

// Ghostlight's local double. Freeze on the main thread from idle, with a
// Studio open. An echo owns the displayed clothing and the captured pose;
// it has no in-world object, inventory item or representation on the grid.
class Echo;
std::shared_ptr<Echo> freezeEcho(std::string& why);
LLVector3d echoPosition(const Echo& echo);
// Call inside the world pass with the current camera matrices already set.
void drawEcho(const Echo& echo, F32 opacity);

// Backgrounds for a finished picture.
enum class Backdrop { Clear, Studio, Solid, Grid };
// Lays a clear picture over a backdrop; Clear returns it unchanged.
LLPointer<LLImageRaw> onBackdrop(const LLPointer<LLImageRaw>& clear, Backdrop backdrop, const LLColor4& tone);
}
