/** Local Aelo audio. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_AUDIO_H
#define LL_AUREXA_AUDIO_H
#include "lluuid.h"
namespace AurexaAudio
{
// Returns false only for a bundled sound whose local file is unavailable.
bool prepareClick(const LLUUID& id);
// Called by the application idle loop, including before world initialization.
void updateLogin();
}
#endif
