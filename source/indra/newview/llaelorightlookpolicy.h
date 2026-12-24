/** Hold right click to look around: the rules. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Kept free of viewer types so the rules can be tested on their own. */
#pragma once

namespace AeloRightLookPolicy
{
// How far the pointer may wander while the button is down and still be a click.
constexpr int slop = 4;
inline bool dragged(int dx, int dy) { return dx * dx + dy * dy > slop * slop; }

// A drag across the whole world view is one full turn, the same as Alt-drag.
// Pointer left looks left, pointer up looks up.
inline float radians(int pixels, int viewWidth)
{
    return viewWidth > 0 ? -6.2831853f * float(pixels) / float(viewWidth) : 0.f;
}

// Look: only the camera turns. Steer: you turn and the camera stays behind you.
enum class Mode { Look, Steer };

// Moving faster than this (metres a second) when the drag begins steers from the start.
constexpr float steerSpeed = .5f;
inline Mode start(float speed) { return speed > steerSpeed ? Mode::Steer : Mode::Look; }

// The camera was freed for this drag and follows you again: you set off, so the
// rest of the drag steers instead of fighting the camera for the view.
inline Mode next(Mode mode, bool cameraFollows, bool freed)
{
    return mode == Mode::Look && cameraFollows && freed ? Mode::Steer : mode;
}
}
