// SPDX-License-Identifier: LGPL-2.1-only
// An optional receiver for the viewer's current deck. Ordinary title drags
// stay entirely inside llui when the deck is not on screen.
#pragma once

#include "llrect.h"

class LLFloater;
namespace AeloPocketDrag
{
struct Receiver
{
    virtual ~Receiver() = default;
    virtual void startPocketDrag(LLFloater& window, S32 x, S32 y) = 0;
    virtual void endPocketDrag(LLFloater& window, S32 x, S32 y) = 0;
    virtual LLRect pocketOrigin(const LLFloater& window) const = 0;
};

inline Receiver* active = nullptr;

inline LLRect origin(const LLFloater& window)
{
    return active ? active->pocketOrigin(window) : LLRect();
}
}
