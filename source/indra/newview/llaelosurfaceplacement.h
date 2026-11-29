// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
namespace AeloSurfacePlacement
{
void render();
void cancel();
class Floater final : public LLFloater
{
public:
    explicit Floater(const LLSD& key):LLFloater(key){}
    bool postBuild() override;
    void draw() override;
    void onClose(bool quitting) override;
};
}
