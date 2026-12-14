/** Friends only: the world shows you and your friends, and nobody else.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * The viewer itself hides the others (RenderAvatarFriendsOnly): their avatar,
 * what they wear, their name and their shadow. Chat and the people lists stay
 * as they are. This is the one switch for it, wherever it is shown. */
#pragma once

namespace AeloFriendsOnly
{
void start();   // once, before any menu or dock asks for it
bool on();
void toggle();  // and says what it did
void remind();  // at login, so a world without people is no surprise
}
