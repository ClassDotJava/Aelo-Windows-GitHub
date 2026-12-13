/** Aelo Dollhouse: what is solid around you, and what is overhead.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelodollhouseworld.h"
#include "llagent.h"
#include "llbbox.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llvolume.h"
#include "llvovolume.h"
#include "llworld.h"
#include "pipeline.h"
#include <array>
#include <cmath>

namespace
{
void grow(AeloDollhouseWorld::Bounds& out, LLViewerObject* object)
{
    const LLBBox box = object->getBoundingBoxAgent();
    const LLVector3 lo = box.getMinLocal(), hi = box.getMaxLocal();
    for (S32 i = 0; i < 8; ++i)
    {
        const LLVector3 corner = box.localToAgent(
            LLVector3((i & 1 ? hi : lo).mV[VX], (i & 2 ? hi : lo).mV[VY], (i & 4 ? hi : lo).mV[VZ]));
        for (S32 axis = 0; axis < 3; ++axis)
        {
            out.lo.mV[axis] = out.valid ? llmin(out.lo.mV[axis], corner.mV[axis]) : corner.mV[axis];
            out.hi.mV[axis] = out.valid ? llmax(out.hi.mV[axis], corner.mV[axis]) : corner.mV[axis];
        }
        out.valid = true;
    }
}

bool built(LLViewerObject* object)
{
    return object && !object->isDead() && object->getPCode() == LL_PCODE_VOLUME && object->mDrawable &&
        !object->isAttachment() && !object->isHUDAttachment() && object->getRegion() == gAgent.getRegion();
}
}

namespace AeloDollhouseWorld
{
Bounds bounds(LLViewerObject* object, bool linkset)
{
    Bounds out;
    if (!object || object->isDead()) return out;
    grow(out, object);
    if (linkset)
        for (const auto& child : object->getChildren())
            if (child && !child->isDead() && !child->isAvatar()) grow(out, child);
    return out;
}

int Solids::square(float value) { return int(std::floor(value)); }

void Solids::clear()
{
    mSolids.clear();
    mSquares.clear();
}

void Solids::gather(const LLVector3& lo, const LLVector3& hi)
{
    clear();
    for (S32 i = 0; i < gObjectList.getNumObjects(); ++i)
    {
        auto* object = gObjectList.getObject(i);
        if (!built(object) || object->flagPhantom()) continue;
        const LLVector3 at = object->getPositionAgent();
        const F32 size = object->getScale().length() * .5f;
        bool outside = false;
        for (S32 axis = 0; axis < 3; ++axis)
            outside |= at.mV[axis] + size < lo.mV[axis] || at.mV[axis] - size > hi.mV[axis];
        if (outside) continue;
        auto* root = object->getRootEdit();
        if (root && (root->flagPhantom() || root->isAvatar())) continue;
        const Bounds box = bounds(object, false);
        Solid solid;
        solid.object = object;
        solid.lo = box.lo;
        solid.hi = box.hi;
        const int index = int(mSolids.size());
        mSolids.push_back(solid);
        for (int x = square(llmax(box.lo.mV[VX], lo.mV[VX])); x <= square(llmin(box.hi.mV[VX], hi.mV[VX])); ++x)
            for (int y = square(llmax(box.lo.mV[VY], lo.mV[VY])); y <= square(llmin(box.hi.mV[VY], hi.mV[VY])); ++y)
                mSquares[{x, y}].push_back(index);
    }
}

bool Solids::hit(Solid& solid, const LLVector3& from, const LLVector3& to, LLVector3& at)
{
    if (!solid.solid) return false;
    for (S32 axis = 0; axis < 3; ++axis)
        if (llmax(from.mV[axis], to.mV[axis]) < solid.lo.mV[axis] - .01f ||
            llmin(from.mV[axis], to.mV[axis]) > solid.hi.mV[axis] + .01f) return false;
    auto* object = dynamic_cast<LLVOVolume*>(solid.object.get());
    if (!object || object->isDead()) return false;
    auto* volume = object->getVolume();
    if (!volume) return false;
    const LLVector3 a = object->agentPositionToVolume(from), b = object->agentPositionToVolume(to);
    LLVector4a start, end, point;
    start.load3(a.mV);
    end.load3(b.mV);
    if (volume->lineSegmentIntersect(start, end, -1, &point) < 0) return false;
    if (!solid.checked)
    {
        // Parts of a build can be set to have no body at all.
        solid.checked = true;
        if (object->getParent()) solid.solid = object->getPhysicsShapeType() != LLViewerObject::PHYSICS_SHAPE_NONE;
        if (!solid.solid) return false;
    }
    at = object->volumePositionToAgent(LLVector3(point.getF32ptr()));
    return true;
}

bool Solids::surface(double x, double y, double feet, double& z)
{
    const LLVector3 from(F32(x), F32(y), F32(feet) + 1.75f), to(F32(x), F32(y), F32(feet) - .9f);
    bool found = false;
    F32 best = to.mV[VZ];
    const F32 land = LLWorld::getInstance()->resolveLandHeightAgent(from);
    if (land > best && land < from.mV[VZ]) { best = land; found = true; }
    if (const auto here = mSquares.find({square(from.mV[VX]), square(from.mV[VY])}); here != mSquares.end())
        for (const int index : here->second)
        {
            LLVector3 at;
            if (hit(mSolids[size_t(index)], from, to, at) && at.mV[VZ] > best) { best = at.mV[VZ]; found = true; }
        }
    z = best;
    return found;
}

bool Solids::clear(const AeloDollhouseRoute::Point& from, const AeloDollhouseRoute::Point& to)
{
    // Knee and chest. A rug or a door sill stays below both.
    for (const F32 height : {.55f, 1.25f})
    {
        const LLVector3 a(F32(from.x), F32(from.y), F32(from.z) + height), b(F32(to.x), F32(to.y), F32(to.z) + height);
        const std::pair<int, int> first(square(a.mV[VX]), square(a.mV[VY])), last(square(b.mV[VX]), square(b.mV[VY]));
        for (const auto& where : {first, last})
        {
            if (const auto here = mSquares.find(where); here != mSquares.end())
                for (const int index : here->second)
                {
                    // Both ways: a wall can have a face on one side only.
                    LLVector3 at;
                    auto& solid = mSolids[size_t(index)];
                    if (hit(solid, a, b, at) || hit(solid, b, a, at)) return false;
                }
            if (first == last) break;
        }
    }
    return true;
}

// Is there something built over this spot?
bool covered(const LLVector3& floor, float lowest, float highest)
{
    constexpr std::array<std::pair<F32, F32>, 5> spots{{{0.f, 0.f}, {1.2f, 0.f}, {-1.2f, 0.f}, {0.f, 1.2f}, {0.f, -1.2f}}};
    std::array<bool, 5> found{};
    S32 count = 0;
    for (S32 i = 0; i < gObjectList.getNumObjects(); ++i)
    {
        auto* object = gObjectList.getObject(i);
        if (!built(object)) continue;
        const LLVector3 from = object->getPositionAgent() - floor;
        const F32 size = object->getScale().length() * .5f;
        if (from.mV[VX] * from.mV[VX] + from.mV[VY] * from.mV[VY] > (size + 1.2f) * (size + 1.2f) ||
            from.mV[VZ] + size < lowest || from.mV[VZ] - size > highest) continue;
        auto* shape = dynamic_cast<LLVOVolume*>(object);
        auto* volume = shape ? shape->getVolume() : nullptr;
        if (!volume) continue;
        for (size_t spot = 0; spot < spots.size(); ++spot)
        {
            if (found[spot]) continue;
            const LLVector3 low = shape->agentPositionToVolume(floor + LLVector3(spots[spot].first, spots[spot].second, lowest));
            const LLVector3 high = shape->agentPositionToVolume(floor + LLVector3(spots[spot].first, spots[spot].second, highest));
            LLVector4a a, b;
            a.load3(low.mV);
            b.load3(high.mV);
            // Both ways: a ceiling can have a face on one side only.
            S32 face = volume->lineSegmentIntersect(a, b, -1);
            if (face < 0) face = volume->lineSegmentIntersect(b, a, -1);
            const auto* side = face < 0 ? nullptr : object->getTE(U8(face));
            if (!side || side->getColor().mV[VALPHA] < .1f) continue; // see-through is no roof
            found[spot] = true;
            if (++count >= 3) return true;
        }
    }
    return false;
}
}
