/** Every L$ that comes in or goes out. SPDX-License-Identifier: LGPL-2.1-only
 *
 * One list, kept for each account on this computer. The balance reads what
 * just changed from here, the popups who and how much, and the Transactions
 * tab all of it. Nothing here ever moves money. */
#pragma once

#include "lluuid.h"
#include "v4color.h"

#include <deque>
#include <string>

class LLFontGL;
class LLMessageSystem;

namespace AeloWallet
{
struct Entry
{
    LLUUID id, who;       // who is empty for fees
    S32 amount = 0, type = 0; // what came in is above zero
    bool group = false, failed = false;
    std::string text;     // the note or the thing it was for
    F64 when = 0.;
};

// Each balance Second Life sends, with the payment behind it when it says so.
void heard(LLMessageSystem* msg, S32 balance);
void tick();

const std::deque<Entry>& entries(); // newest first
const Entry* find(const LLUUID& transaction);

S64 change();      // what the balance just did; 0 once it has been seen
F32 changeAge();
// The balance as it is written, or "+L$1,000" for a few seconds after a change.
std::string shown(const std::string& balance);
// The same for a box this wide: the amount leaves out its L$ before it is cut off.
std::string shown(const std::string& balance, const LLFontGL* face, F32 room);
std::string amount(S64 value);
// Green for in and red for out, light or dark to suit the text around it.
LLColor4 tone(S64 value, const LLColor4& ink);

std::string title(const Entry& entry);
std::string detail(const Entry& entry);
std::string ago(F64 when);
void open(const Entry& entry); // the other person's or group's profile
}
