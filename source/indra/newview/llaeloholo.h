// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

// Holographic interface (off by default; Ctrl+Alt+H, View menu or Settings).
// The 2D interface is drawn to its own layer and shown as a pane tilted up to
// a few degrees, turning around the mouse pointer so the spot under the
// pointer never moves and clicks land where they always do. It lies flat
// while you type, drag or hold the mouse, and is off with Reduce Motion.
namespace AeloHolo
{
// From the interface shader load; safe to call again on every reload.
void loadShader(int level);
// Draws the viewer window's interface through the holographic pane. Returns
// false (drawing nothing) when it is off or lying flat; the caller then draws
// the interface as usual.
bool drawInterface(bool allowed);
}
