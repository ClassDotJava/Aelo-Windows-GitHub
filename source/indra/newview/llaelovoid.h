// SPDX-License-Identifier: LGPL-2.1-only
// Void, drawn: space behind the screen, the glass your world is on, the hands
// and tools in between, and you. All of it is one pass over the finished
// picture, before the interface. llaelovoidscene.h says what happens. Local
// display only: nothing here is ever sent to anybody.
#pragma once
#include "stdtypes.h"
#include "llaelovoidscene.h"

class LLRenderTarget;

namespace AeloVoid
{
Scene& scene();
void loadShaders(int level);
void release();
// The HUD is on the screen: called once in each of its frames. The pointer and
// what it rests on come from there, the size too.
void show(F32 width, F32 height, F32 scale, Input input, F32 dt);
// Can it be drawn on this machine? Not known until the first frames have passed.
enum class Ready { Waiting, Yes, No };
Ready ready();
// It is on the screen now.
bool active();
// The world behind the glass is broken so far that names in it hang in the air.
bool hidesTags();
bool wantsDepth();
// Draws everything over the finished picture. True: the picture is now in target.
bool render(LLRenderTarget& source, LLRenderTarget& target);
// Everything back as it was, at once.
void stop();
}
