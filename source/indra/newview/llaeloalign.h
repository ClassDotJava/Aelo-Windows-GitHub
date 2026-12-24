// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"

class LLTextBox;

// Align, for Edit: lines up the objects you have picked along one direction,
// or spaces them evenly. Whole linked objects move as one; with Edit linked
// on, each picked part moves by itself. Ctrl+Z takes it back.
namespace AeloAlign
{
struct Result { S32 found = 0, moved = 0, stuck = 0; };
// axis: 0 east-west, 1 north-south, 2 up-down. edge: 0 low, 1 middle, 2 high.
// onKey: the highlighted object stays and the others come to it.
Result line(S32 axis, S32 edge, bool onKey);
Result spread(S32 axis);
// How many of the picked objects can be moved.
S32 movable();
}

class LLFloaterAeloAlign final : public LLFloater
{
public:
    explicit LLFloaterAeloAlign(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
private:
    void say(const AeloAlign::Result& result, const char* done);
    LLTextBox* mStatus = nullptr;
    F64 mSaidAt = -10.;
};
