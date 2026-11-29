// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
namespace AeloPhotoSession
{
bool active();
void tick();
void leave();
void drawCountdown(S32 width,S32 height);
class Floater final:public LLFloater
{
public:
    explicit Floater(const LLSD& key):LLFloater(key){}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool quitting) override;
    void draw() override;
};
}
