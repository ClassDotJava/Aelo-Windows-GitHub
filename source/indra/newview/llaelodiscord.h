/** "Playing Aelo Viewer" on Discord profiles. LGPL-2.1-only. */
#pragma once

namespace AeloDiscord
{
// Once a frame from the main loop; it looks at what to show about once a second.
void tick();
// The viewer is closing. Returns at once.
void leave();
}
