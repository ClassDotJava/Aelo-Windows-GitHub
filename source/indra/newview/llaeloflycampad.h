// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
#include "llaeloflycampadpolicy.h"

// The game pad's own settings: what each button does, how strong each stick
// is for the fly cam and for your avatar, and where the sticks rest.
namespace AeloFlycamPad
{
// Once a frame, with or without the fly cam (llaeloflycam.cpp).
void tick();
// What the pad says now: left stick x and y, right stick x and y, the two
// triggers, and its buttons. False when none is plugged in.
bool state(F32 axes[6], unsigned& buttons);
// The settings as they are saved, read once and again when they change.
const AeloPad::Config& config();
void save(const AeloPad::Config& config);
}

class LLFloaterAeloFlycamPad final : public LLFloater
{
public:
    explicit LLFloaterAeloFlycamPad(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
private:
    void fill(const AeloPad::Config& config);
    void change(const std::function<void(AeloPad::Config&)>& edit);
};
