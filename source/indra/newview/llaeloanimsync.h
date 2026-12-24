/** Sync animations: everyone's playing animations begin again together, so
 * dances line up. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

namespace AeloAnimSync
{
// The menu entry and its key (Ctrl+S).
void registerUI();
// Begins every playing animation of every avatar in view again, in the same
// frame. It happens in this viewer only: nothing is sent to the region, and
// nobody else sees a change. Returns how many residents were synced.
int everyone();
}
