/** The fly cam's own bar, key guide and setup card. LGPL-2.1-only. */
#pragma once
#include "stdtypes.h"
#include <string>
class LLPanel;
// These draw straight onto the window, so they are there with the HUD hidden.
namespace AeloFlycamBar
{
void registerUI();                 // the menu entry and its key, Alt+Shift+F
void toggle();                     // start or stop flying, from anywhere
void wake();                       // flying began: show the bar and greet with the keys
void touch();                      // something changed: bring the bar back for a moment
void keys();                       // show or hide the key guide
void say(const std::string& line); // one line for a few seconds, flying or not
LLPanel* setup();                  // the card inside the setup window
S32 setupHeight();
}
// What the bar asks of the camera itself (llaeloflycam.cpp).
namespace AeloFlycamControl
{
void faster(S32 steps);
void level();
bool tilted();
bool atEdge();
S32 controller();                  // 0 none, 1 game pad, 2 another joystick
std::string refusal();
}
