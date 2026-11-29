/** Aelo Decoration grid panel from the redesign. LGPL-2.1-only. */
#pragma once

#include "llfloater.h"

// A compact panel docked over the world: draw a box on your floor, set how
// high it is and how finely things snap, look at it from above with the roof
// cut away, and return selected objects. The box shows its size in the world.
class LLFloaterAeloDecorGrid final : public LLFloater
{
public:
    explicit LLFloaterAeloDecorGrid(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
private:
    void drawMeasurements();
    std::string mNote;
    F64 mNoteUntil = 0.;
};
