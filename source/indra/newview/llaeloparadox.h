// SPDX-License-Identifier: LGPL-2.1-only
// Paradox, drawn: the tear, the clock at the end of it, the cuts, and the screen
// in pieces. All of it is one pass over the finished picture, before the
// interface. llaeloparadoxscene.h says what happens, llaeloparadoxplaces.h keeps
// the places you have been. Local display only: nothing here is ever sent to anybody.
#pragma once
#include "stdtypes.h"
#include "llaeloparadoxplaces.h"
#include "llaeloparadoxscene.h"

class LLRenderTarget;

namespace AeloParadox
{
Scene& scene();
void loadShaders(int level);
void release();
// The HUD is on the screen: called once in each of its frames, with the pointer
// and how it is set. Leaves and arrives by itself when you teleport.
void show(F32 width, F32 height, F32 scale, Input input, F32 dt);
// Can it be drawn on this machine? Not known until the first frames have passed.
enum class Ready { Waiting, Yes, No };
Ready ready();
// It is on the screen now.
bool active();
// You are between two places and see it: no other teleport screen is needed.
bool flying();
// Names over people would float in front of a picture that is not now.
bool hidesTags();
bool wantsDepth();
// How wide the plaque is, and how much of that the money at its end takes. Units of the clock.
void plaque(F32 width, F32 purse);
// Back to one of the places you have been. Yes: you are on your way, and it shows.
Places::Going depart(S32 slot);
// Where the hand is just now, on its way to the pointer or in it: its point, its
// turn, its length, units of the interface from the top left. False: on the clock.
struct Hand { F32 x = 0.f, y = 0.f, turn = 0.f, length = 0.f; };
bool hand(Hand& out);
// Draws everything over the finished picture. True: the picture is now in target.
bool render(LLRenderTarget& source, LLRenderTarget& target);
// Everything back as it was, at once.
void stop();
}
