/** The pad's game menu, its two wheels and the pad in windows. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Only llaelopadgame.cpp and llaelopadmenu.cpp read this, so a change here
 * rebuilds just those two. The rules are in llaelopadmenupolicy.h. */
#pragma once
#include "stdtypes.h"
#include "llaelopadgamepolicy.h"

namespace AeloPadMenu
{
// The pad this frame, as llaelopadgame.cpp hands it over.
struct Pad
{
    U32 down = 0u, fresh = 0u;            // buttons as the base viewer numbers them
    const unsigned short* half = nullptr; // its half axes
    int count = 0;
    F32 dt = 0.f;
    F64 now = 0.;
    int mode = 0;          // AeloPadMenu::Mode
    bool grabbed = false;  // a script has taken your controls
    unsigned taken = 0u;   // buttons Controller settings gives Aelo's own rows
};
// Once a frame, before your avatar plays. True while the menus have the pad:
// then nothing else acts on it.
bool play(const Pad& pad);
// Something of the menus is on screen.
bool open();
// Everything closes at once: the fly cam started, the pad went away.
void close();
// The stick walked you: a dance from the emote wheel stops.
void walked();
}

// What llaelopadgame.cpp shares with the menus.
namespace AeloPadKit
{
// A button the way it is printed on the pad in your hands, centred on x, y. Gives back its width.
S32 drawKey(int glyph, S32 x, S32 y, S32 size, F32 alpha, F32 press = 0.f);
// How wide drawKey() draws it.
S32 keyWidth(int glyph, S32 size);
void buzz(const AeloPadGame::Buzz& b);
bool padsTurn();
// The pad moved the pointer: that was the pad, not the mouse.
void touchedNow();
}
