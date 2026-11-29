/** Graphics Studio: the redesign's simple graphics page. LGPL-2.1-only. */
#pragma once

#include "llfloater.h"
#include "llpanel.h"

// Looks, "keep it smooth", the details that matter and diamond sparkle.
// Lives as the first tab of the Graphics window (Cinematic graphics).
class LLPanelAeloGraphicsStudio final : public LLPanel
{
public:
    LLPanelAeloGraphicsStudio() : LLPanel() {}
    bool postBuild() override;
    void draw() override;
};

// The old separate Graphics Studio window: opens the Graphics window on its
// Graphics Studio tab instead.
class LLFloaterAeloGraphics final : public LLFloater
{
public:
    explicit LLFloaterAeloGraphics(const LLSD& key) : LLFloater(key) {}
    void onOpen(const LLSD& key) override;
};
