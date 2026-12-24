/** Local Aelo audio. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_AUDIO_H
#define LL_AUREXA_AUDIO_H
#include "lluuid.h"
#include <string_view>
namespace AurexaAudio
{
// False means skip normal playback (already synthesized or unavailable).
bool prepareClick(const LLUUID& id);
// Call on pointer down if a TRACE gesture will supply its own release cue.
void reserveTraceClick();
// The six positions in the slide menu have distinct notes (index 0..5).
void playTrace(std::string_view cue, int index = 0);
// RIFT and Wild Card use a release cue for a gesture reserved on pointer down.
// select takes the tool itself: Wild Card has ten voices, Graffiti fourteen.
void reserveSignatureClick();
void playSignature(std::string_view cue, int index = 0);
// Called by the application idle loop, including before world initialization.
void updateLogin();
}
#endif
