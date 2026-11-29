/** Aelo Pose Stand. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llfloater.h"
#include "lluuid.h"

namespace AeloPoseStand
{
bool active();
bool movementLocked();
void stop();
void update();
bool playPreset(const std::string& key);
bool playInventoryAnimation(const LLUUID& item);
U32 playbackGeneration();
}

class LLFloaterAeloPoseStand final : public LLFloater
{
public:
    explicit LLFloaterAeloPoseStand(const LLSD& key) : LLFloater(key) {}

    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void draw() override;

private:
    void playSelected();
};
