/** What you write on profiles, on its way to Second Life. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llsd.h"
#include "lluuid.h"
#include <string>

// Your About, your picture and your private notes are changed from several
// windows: the profile, Edit profile and the card beside a chat. Every part of
// a profile has one line to the grid. An older change can never land last, the
// newest one wins, and one that did not go through is kept and tried again,
// even when the window it was made in has closed.
namespace AeloProfileSave
{
// The grid's own names for the parts.
inline constexpr const char* About = "sl_about_text";
inline constexpr const char* Picture = "sl_image_id";
inline constexpr const char* RealLife = "fl_about_text";
inline constexpr const char* RealPicture = "fl_image_id";
inline constexpr const char* Notes = "notes";
inline constexpr const char* InSearch = "allow_publish";
inline constexpr const char* HideAge = "hide_age";

// Retrying: it did not go through and is sent again soon. Failed: it gave up
// after several tries; notes stay here until they are saved again.
enum class State { Rest, Saving, Saved, Retrying, Failed };

void set(const LLUUID& person, const std::string& part, const LLSD& value);
// The grid already has this one, such as a picture that was just uploaded.
void saved(const LLUUID& person, const std::string& part, const LLSD& value);
State state(const LLUUID& person, const std::string& part);
// What to show: the grid's answer from that moment, unless you changed it since.
// Right after a save an answer may still hold the older copy.
LLSD latest(const LLUUID& person, const std::string& part, const LLSD& answered, F64 when);
// Grows with every change above, so a window only looks again when there is news.
unsigned changes();
}
