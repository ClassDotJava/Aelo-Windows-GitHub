/** Photo mode's Sky tool, the part that changes the sky.
 *
 * The first change makes the sky on screen your own; after that the very sky
 * being drawn is changed, so the picture follows the hand with no fade and no
 * reload. Only choosing a whole sky fades. Photo mode puts the old sky back
 * when it closes. The arithmetic is in rpphotoskypolicy.h.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "rpphotoskypolicy.h"
#include <functional>
#include <string>
#include <vector>

namespace RPPhotoSky
{
// Photo mode opens, and has closed.
void begin();
void finish();

// One slider (RPPhotoSkyPolicy::Dial): as it is, and as it was before anything here was changed.
float now(int dial);
float first(int dial);
void set(int dial, float value);
// One colour (RPPhotoSkyPolicy::Colour), as strong as the sky has it.
RPPhotoSkyPolicy::Tone tone(int colour);
RPPhotoSkyPolicy::Tone firstTone(int colour);
void setTone(int colour, const RPPhotoSkyPolicy::Tone& value);
// Where the sun or the moon stands.
RPPhotoSkyPolicy::Place stands(bool moon);
void aim(bool moon, const RPPhotoSkyPolicy::Place& place);
// All that colours the air, for the round map.
RPPhotoSkyPolicy::Air air();

// Skies made before reflections and HDR are lit the classic way. Either way back is open.
bool classic();
void setClassic(bool on);
// Light from around you needs reflections, which the graphics settings can turn off.
bool surroundings();
// The clouds stop where they are until photo mode closes.
bool cloudsHeld();
void holdClouds(bool on);

// Whole skies: this place's own, the ready-made ones, and the ones you kept.
struct Choice { std::string id, name; };
std::vector<Choice> choices();
std::string chosen();     // the one the sky began as, or nothing when it came from elsewhere
void pick(const std::string& id, std::function<void(const std::string&)> say);
const RPPhotoSkyPolicy::Picture& picture(const std::string& id);
// Keeps the sky on screen. Gives its name back, or nothing when there is no room.
std::string keep();
bool isKept(const std::string& id);
void forget(const std::string& id);

// Anything changed since the sky was chosen, and the way back to how it was.
bool changed();
void undo();
}
