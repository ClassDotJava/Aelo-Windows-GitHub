/** MONO camera controls and per-account Glide keyframes.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "stdtypes.h"
#include "v3math.h"
#include <string>

namespace AeloMono::Glide
{
// HUD lifecycle. Motion runs on the viewer clock and only in a live world.
void tick(bool active);
void release();
bool engaged();
std::string notice();

// lens (mm), ev, blur, tone, colour, vign, pan and speed (seconds).
F32 get(const std::string& key);
void set(const std::string& key, F32 value);
void preset(S32 index, bool lighting);
void reset(bool lighting);

S32 count();
F32 shot(S32 index, const std::string& key);
bool isDefault(S32 index);
S32 selected();
bool save();
bool replace(S32 index);
bool load(S32 index);
bool earlier(S32 index);
bool remove(S32 index);

bool play(); // Toggle play/pause. A new sequence aligns to its first frame.
bool playing();
bool transitioning();
void stop();
F32 frame();
bool seek(F32 normalized);

// Final camera and colour overlays. All native camera and graphics settings
// remain owned by the viewer, including during playback.
void manualCamera();
bool camera(LLVector3& position, LLVector3& focus, LLVector3& up, F32& fov);
struct Grade
{
    F32 exposure, saturation, warmth, vignette, blur, focus;
};
bool grade(Grade& values);
}
