/** Aelo Dollhouse: what is solid around you, and what is overhead.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaelodollhouseroute.h"
#include "llpointer.h"
#include "v3math.h"
#include <map>
#include <vector>

class LLViewerObject;

namespace AeloDollhouseWorld
{
// The box round an object, its whole linkset included. Agent coordinates.
struct Bounds
{
    LLVector3 lo, hi;
    bool valid = false;
    LLVector3 centre() const { return (lo + hi) * .5f; }
};
Bounds bounds(LLViewerObject* object, bool linkset);

// The solid things in one area, as they stand right now. Read from the shapes
// the viewer has already loaded: nothing is asked of the region.
class Solids final : public AeloDollhouseRoute::World
{
public:
    void gather(const LLVector3& lo, const LLVector3& hi);
    void clear();
    bool surface(double x, double y, double feet, double& z) override;
    bool clear(const AeloDollhouseRoute::Point& from, const AeloDollhouseRoute::Point& to) override;

private:
    struct Solid
    {
        LLPointer<LLViewerObject> object;
        LLVector3 lo, hi;
        bool checked = false, solid = true;
    };
    bool hit(Solid& solid, const LLVector3& from, const LLVector3& to, LLVector3& at);
    static int square(float value);
    std::vector<Solid> mSolids;
    std::map<std::pair<int, int>, std::vector<int>> mSquares; // which solids touch each square metre
};

// Is there a roof, a ceiling or an upper floor over this spot? Metres above it.
bool covered(const LLVector3& floor, float lowest, float highest);
}
