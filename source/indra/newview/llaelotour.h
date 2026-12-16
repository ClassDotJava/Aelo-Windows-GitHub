// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

// The beginner tour: the screen dims except the control being explained, and
// Aelo, the logo as a small bouncing character, explains it in a speech
// bubble. Lessons are in llaelotourscript.h. Progress is saved per account; the
// tour only points, explains and opens windows.
namespace AeloTour
{
// Starts at the saved lesson (resume) or the first one.
void start(bool resume);
void stop();
bool active();
// After login, offer a tour once per account and handle explicit requests.
void update();
}
