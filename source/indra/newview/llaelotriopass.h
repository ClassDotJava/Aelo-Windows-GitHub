// SPDX-License-Identifier: LGPL-2.1-only
// What Frequency, Chroma, Ghostlight, Meridian and Papercraft do to the picture of the world: one
// pass over the finished picture, before the interface. Each theme has a shader
// of its own in interface/ and hands it a list of numbers in every frame.
// Local display only: nothing here is ever sent to anybody.
#pragma once
#include "stdtypes.h"

class LLRenderTarget;

namespace AeloTrio
{
enum Theme : S32 { FREQUENCY, CHROMA, GHOSTLIGHT, MERIDIAN, PAPERCRAFT, THEMES };
constexpr S32 VALUES = 128;
// Lengths are units of the theme's plan, from the top left; scale says how many
// units of the interface one of them is.
struct Show
{
    Theme theme = FREQUENCY;
    F32 width = 1598.f, height = 838.f, scale = 1.f, time = 0.f;
    F32 v[VALUES][4] = {};
    S32 used = VALUES;
    bool soft = false;      // it also needs the picture out of focus
    bool depth = false;     // and the distances kept half as large, with you and the floor
    bool mips = false;      // the picture that hold() keeps is also seen from further away
    bool trip = false;      // the theme shows the way there itself, in place of the teleport screen
    bool noTags = false;    // names over people would float in front of all of it
    S32 boxes = 0;          // when only these parts of the plan change; 0: all of it
    F32 box[16][4] = {};    // left, top, right, bottom
    // Places in the region (east, north, up; of the whole grid). When the world is
    // drawn they land in v[to+i]: x and y on the plan, the units a metre has
    // there, and how far away it is; 0 when it is behind you.
    struct Spot { double x = 0., y = 0., z = 0.; };
    S32 spots = 0, to = 0;
    Spot spot[8];
    void only(F32 l, F32 t, F32 r, F32 b) { if (boxes < 16 && r > l && b > t) { F32* one = box[boxes++]; one[0] = l; one[1] = t; one[2] = r; one[3] = b; } }
    void set(S32 i, F32 a, F32 b = 0.f, F32 c = 0.f, F32 d = 0.f) { v[i][0] = a; v[i][1] = b; v[i][2] = c; v[i][3] = d; }
};
// Once in every frame in which the theme's HUD is on the screen.
void show(const Show& what);
enum class Ready { Waiting, Yes, No };
Ready ready(Theme theme);
bool active(Theme theme);
bool flying();   // it is showing the way there right now
bool hidesTags();
bool wantsDepth();
// The same as in Show, for right now.
bool project(const Show::Spot& at, F32& x, F32& y, F32& metre, F32& away);
// The floor somebody would stand on at a spot of the plan, seen from here.
// Nothing when that is a wall, or too close, or further away than reach.
bool floorAt(F32 x, F32 y, F32 reach, Show::Spot& at);
// Where you stand in the picture, and where the horizon and the sun are. Units of the plan.
// feet: the same place in the region, for somebody size times as tall as most.
struct Seen { bool here = false, sun = false; F32 x = 0.f, y = 0.f, tall = 0.f, horizon = 420.f, sunX = 0.f, sunY = 0.f, away = 4.f, size = 1.f; Show::Spot feet; };
const Seen& seen();
// Keeps the next picture, to show it once the world has changed. held() is true
// as soon as there is one, until letGo().
void hold();
bool held();
void letGo();
// The colour at a spot of the plan, before anything was done to it. Ask in every
// frame if you like: one answer is on its way at a time, and it takes a few frames.
struct Taste
{
    S32 count = 0;              // goes up with every answer
    F32 x = 0.f, y = 0.f;       // where that was
    bool strong = false;        // whether there is a real colour close by
    F32 hsv[3] = {}, plain[3] = {}; // that colour, and what lies exactly there
};
void taste(F32 x, F32 y);
const Taste& tasted();
// The same for a patch of pixels, RGBA from the bottom up. apart: pixels in four units.
Taste judge(const unsigned char* pixels, S32 width, S32 height, S32 x, S32 y, F32 apart);
bool render(LLRenderTarget& source, LLRenderTarget& target);
void loadShaders(int level);
void stop();
void release();
}
