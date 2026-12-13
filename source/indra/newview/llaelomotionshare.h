/** Hair and jewelry motion shared between Aelo users. SPDX-License-Identifier: LGPL-2.1-only
 *
 * What you saved in Appearance, Motion goes to the Aelo server with your shop
 * connection, and the settings of people near you come back, so everybody
 * sees the same hair and chains move. Only slider values, the wind and the
 * in-world IDs of the items are sent. Each viewer does its own drawing. */
#pragma once

#include "llaeloaccessorymotion.h"
#include "llaelowind.h"

#include <map>
#include <string>

namespace AeloMotionShare
{
struct Person
{
    std::map<LLUUID, AeloAccessoryMotion::Profile> items; // by object in world
    AeloWind::Setting wind{0.f, 0.f, 0.f};
    bool windHair = false, windJewelry = false;
    float wet = 0.f;
    float gap = -1.f; // between necklaces in millimetres, below 0 is off
};

void update(); // once a frame; does its work about once a second
const std::map<LLUUID, Person>& people();

bool sharing();  // others may see yours
bool showing();  // you see theirs
std::string status(); // one line for the Motion window

// People whose motion you turned off. Kept for your account.
bool hidden(const LLUUID& avatar);
void hide(const LLUUID& avatar, bool on);
// The right-click entry on a person and on what they wear.
void registerMenu();
}
