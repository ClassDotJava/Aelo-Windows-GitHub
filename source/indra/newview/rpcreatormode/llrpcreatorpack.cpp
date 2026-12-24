/** Creator Mode: straight shop walls, named groups, and packing boxes or folders. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatorrack.h"
#include "llrpcreatorborrow.h"
#include "llrpcreatorlibrary.h"
#include "llrpcreatormode.h"
#include "llrpcreatorrackpolicy.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llbbox.h"
#include "llfoldertype.h"
#include "llinventorymodel.h"
#include "llmanip.h"
#include "lltooldraganddrop.h"
#include "llviewercamera.h"
#include "llviewerinventory.h"
#include "llviewermenu.h"
#include "llviewerregion.h"
#include "pipeline.h"
#include <algorithm>
#include <cmath>

using namespace RPCreator;
namespace Policy = RPCreatorRackPolicy;

// Behind "Take copies as separate items". Taking everything in one go would make a single item of it all.
void handle_take_separate_copy(); // in llviewermenu.cpp, but not in its header

namespace
{
constexpr S32 kAcross = 0, kUp = 1, kOut = 2;
constexpr size_t kMostGroups = 60, kMostInGroup = 300;

// The axis a board is thinnest along, pointing the way it faces.
LLVector3 faceOfBoard(LLViewerObject* object)
{
    const LLVector3 size = object->getScale();
    S32 thin = VX;
    for (S32 axis = VY; axis <= VZ; ++axis) if (size.mV[axis] < size.mV[thin]) thin = axis;
    LLVector3 local;
    local.mV[thin] = 1.f;
    LLVector3 out = local * object->getRotationRegion();
    const LLVector3 towards = LLViewerCamera::getInstance()->getOrigin() - object->getPositionAgent();
    return out * towards < 0.f ? -out : out;
}

// What a straight line meets first, past the things you picked themselves. `flat` points straight out of what it met.
LLViewerObject* pastThem(LLVector3 from, const LLVector3& to, const std::vector<LLViewerObject*>& own, LLVector3& at, LLVector3& flat)
{
    LLVector3 on = to - from;
    if (on.normalize() < .001f) return nullptr;
    for (S32 tries = 0; tries < 6; ++tries)
    {
        LLVector4a start, end, hit, normal;
        start.load3(from.mV);
        end.load3(to.mV);
        auto* object = gPipeline.lineSegmentIntersectInWorld(start, end, false, false, true, false, nullptr, nullptr, nullptr, &hit, nullptr, &normal);
        if (!object) return nullptr;
        at = LLVector3(hit.getF32ptr());
        if (!object->isAvatar() && std::find(own.begin(), own.end(), object->getRootEdit()) == own.end())
        {
            flat = LLVector3(normal.getF32ptr());
            return object;
        }
        from = at + on * .01f;
    }
    return nullptr;
}
}

S32 LLRPCreatorRack::picked() const { return selected(); }

// The wall's own directions, as you see them standing in front of it.
bool LLRPCreatorRack::wall(Wall& out) const
{
    const auto list = pickedRoots();
    if (list.empty()) return false;
    LLVector3 facing = faceOfBoard(list.front());
    if (std::abs(facing.mV[VZ]) > .6f) facing = LLViewerCamera::getInstance()->getOrigin() - list.front()->getPositionAgent();
    facing.mV[VZ] = 0.f;
    if (facing.normalize() < .01f) return false;
    // The first one may hang crooked. The wall behind them doesn't, so most of it decides.
    std::vector<LLVector3> walls;
    for (size_t i = 0; i < list.size() && walls.size() < 6 && i < 12; ++i)
    {
        LLVector3 at, flat;
        const LLVector3 from = list[i]->getPositionAgent();
        if (!pastThem(from, from - facing * 4.f, list, at, flat)) continue;
        flat.mV[VZ] = 0.f;
        if (flat.normalize() > .9f && flat * facing > .8f) walls.push_back(flat);
    }
    S64 most = 0;
    for (const auto& one : walls)
        if (const S64 agree = std::count_if(walls.begin(), walls.end(), [&](const LLVector3& other) { return other * one > .9998f; }); agree > most) { most = agree; facing = one; }
    out.out = facing;
    out.up = LLVector3::z_axis;
    out.across = out.up % facing; // your right when you look at it
    return true;
}

std::vector<LLRPCreatorRack::Board> LLRPCreatorRack::boards(const Wall& wall)
{
    std::vector<Board> list;
    const LLVector3 axes[3] = {wall.across, wall.up, wall.out};
    for (auto* root : pickedRoots())
    {
        if (!root->permMove() || root->isPermanentEnforced()) continue;
        Board board;
        board.object = root;
        LLBBox box = root->getBoundingBoxAgent();
        for (const auto& child : root->getChildren())
            if (child.notNull() && usable(child.get())) box.addBBoxAgent(child->getBoundingBoxAgent());
        const LLVector3 low = box.getMinLocal(), high = box.getMaxLocal();
        for (S32 axis = 0; axis < 3; ++axis) { board.low[axis] = 1e6f; board.high[axis] = -1e6f; }
        for (S32 i = 0; i < 8; ++i)
        {
            const LLVector3 at = box.localToAgent(LLVector3((i & 1 ? high : low).mV[VX], (i & 2 ? high : low).mV[VY], (i & 4 ? high : low).mV[VZ]));
            for (S32 axis = 0; axis < 3; ++axis)
            {
                board.low[axis] = llmin(board.low[axis], at * axes[axis]);
                board.high[axis] = llmax(board.high[axis], at * axes[axis]);
            }
        }
        list.push_back(std::move(board));
    }
    return list;
}

// How far out the wall behind them is, found by looking straight back from each one.
F32 LLRPCreatorRack::behind(const std::vector<Board>& list, const Wall& wall, LLVector3* middle)
{
    F32 found = -1e6f, back = 1e6f;
    std::vector<LLViewerObject*> own;
    for (const auto& board : list) own.push_back(board.object.get());
    for (const auto& board : list)
    {
        back = llmin(back, board.low[kOut]);
        const LLVector3 centre = wall.across * ((board.low[kAcross] + board.high[kAcross]) * .5f) + wall.up * ((board.low[kUp] + board.high[kUp]) * .5f);
        LLVector3 at, flat;
        auto* object = pastThem(centre + wall.out * (board.low[kOut] + .05f), centre + wall.out * (board.low[kOut] - 4.f), own, at, flat);
        if (!object || at * wall.out <= found) continue;
        found = at * wall.out;
        if (middle) *middle = object->getBoundingBoxAgent().getCenterAgent();
    }
    if (found < -1e5f) { if (middle) middle->setZero(); return back; }
    return found;
}

void LLRPCreatorRack::shift(const std::vector<Board>& list, const Wall& wall, const std::vector<LLVector3>& moves, bool turned)
{
    std::vector<LLViewerObject*> moved;
    for (size_t i = 0; i < list.size(); ++i)
    {
        auto* object = list[i].object.get();
        if (!usable(object)) continue;
        const LLVector3 by = wall.across * moves[i].mV[kAcross] + wall.up * moves[i].mV[kUp] + wall.out * moves[i].mV[kOut];
        object->setPositionEdit(object->getPositionEdit() + by);
        LLManip::rebuild(object);
        moved.push_back(object);
    }
    sendPlaces(moved, turned);
}

namespace
{
bool enough(S32 count, S32 least)
{
    if (count >= least) return true;
    RPCreatorMode::notify(least > 1 ? "Pick two or more things in the world first." : "Pick something in the world first.");
    return false;
}
}

void LLRPCreatorRack::straighten()
{
    Wall side;
    if (!allowed() || !enough(selected(), 1) || !wall(side)) return;
    auto list = boards(side);
    if (list.empty()) { RPCreatorMode::notify("Those can't be moved here."); return; }
    std::vector<LLViewerObject*> all;
    for (const auto& board : list) all.push_back(board.object.get());
    remember("straightening", [was = stands(all)]() { putBack(was); });
    // First face them all the same way and level, then measure again.
    for (auto* object : all)
    {
        LLQuaternion turn;
        turn.shortestArc(faceOfBoard(object), side.out);
        LLQuaternion now = object->getRotationEdit() * turn;
        LLVector3 top;
        F32 best = -1.f;
        for (const LLVector3& axis : {LLVector3::x_axis, LLVector3::y_axis, LLVector3::z_axis})
        {
            const LLVector3 way = axis * now;
            if (std::abs(way * side.out) > .5f || std::abs(way.mV[VZ]) <= best) continue;
            best = std::abs(way.mV[VZ]);
            top = way.mV[VZ] < 0.f ? -way : way;
        }
        if (best > 0.f)
        {
            LLQuaternion level;
            level.shortestArc(top, side.up);
            now = now * level;
        }
        now.normalize();
        object->setRotation(now);
        LLManip::rebuild(object);
    }
    list = boards(side);
    const F32 back = behind(list, side, nullptr) + .002f;
    std::vector<Policy::Extent> tall;
    for (const auto& board : list) tall.push_back({board.low[kUp], board.high[kUp]});
    const auto row = Policy::rows(tall);
    std::vector<LLVector3> moves(list.size());
    for (S32 r = 0; r <= *std::max_element(row.begin(), row.end()); ++r)
    {
        std::vector<Policy::Extent> wide;
        std::vector<size_t> which;
        F32 level = 0.f, span = 0.f, low = 1e6f, high = -1e6f;
        for (size_t i = 0; i < list.size(); ++i)
            if (row[i] == r)
            {
                which.push_back(i);
                wide.push_back({list[i].low[kAcross], list[i].high[kAcross]});
                level += (list[i].low[kUp] + list[i].high[kUp]) * .5f;
                span += list[i].high[kAcross] - list[i].low[kAcross];
                low = llmin(low, list[i].low[kAcross]);
                high = llmax(high, list[i].high[kAcross]);
            }
        level /= F32(which.size());
        // Keep the room they already have between them, as long as none overlap.
        const F32 gap = which.size() > 1 ? llmax(.05f, (high - low - span) / F32(which.size() - 1)) : 0.f;
        const auto sideways = Policy::spread(wide, gap);
        for (size_t k = 0; k < which.size(); ++k)
        {
            const auto& board = list[which[k]];
            moves[which[k]] = LLVector3(sideways[k], level - (board.low[kUp] + board.high[kUp]) * .5f, back - board.low[kOut]);
        }
    }
    shift(list, side, moves, true);
    RPCreatorMode::notify("Flat, level and evenly spaced.");
}

void LLRPCreatorRack::lineUp(Line line)
{
    Wall side;
    if (!allowed() || !enough(selected(), 2) || !wall(side)) return;
    const auto list = boards(side);
    if (list.size() < 2) return;
    std::vector<LLViewerObject*> all;
    const S32 axis = line == Line::Left || line == Line::Centre || line == Line::Right ? kAcross : kUp;
    F32 low = 1e6f, high = -1e6f;
    for (const auto& board : list)
    {
        all.push_back(board.object.get());
        low = llmin(low, board.low[axis]);
        high = llmax(high, board.high[axis]);
    }
    remember("lining up", [was = stands(all)]() { putBack(was); });
    std::vector<LLVector3> moves(list.size());
    for (size_t i = 0; i < list.size(); ++i)
        moves[i].mV[axis] = line == Line::Left || line == Line::Bottoms ? low - list[i].low[axis]
            : line == Line::Right || line == Line::Tops ? high - list[i].high[axis]
            : (low + high - list[i].low[axis] - list[i].high[axis]) * .5f;
    shift(list, side, moves, false);
}

void LLRPCreatorRack::spaceOut(F32 gap, bool first, bool done)
{
    Wall side;
    if (!allowed(first) || (first && !enough(selected(), 2)) || !wall(side)) return;
    const auto list = boards(side);
    if (list.size() < 2) return;
    if (first)
    {
        std::vector<LLViewerObject*> all;
        for (const auto& board : list) all.push_back(board.object.get());
        remember("the spacing", [was = stands(all)]() { putBack(was); });
    }
    std::vector<Policy::Extent> tall;
    for (const auto& board : list) tall.push_back({board.low[kUp], board.high[kUp]});
    const auto row = Policy::rows(tall);
    std::vector<LLVector3> moves(list.size());
    for (S32 r = 0; r <= *std::max_element(row.begin(), row.end()); ++r)
    {
        std::vector<Policy::Extent> wide;
        std::vector<size_t> which;
        for (size_t i = 0; i < list.size(); ++i)
            if (row[i] == r) { which.push_back(i); wide.push_back({list[i].low[kAcross], list[i].high[kAcross]}); }
        const auto sideways = Policy::spread(wide, gap);
        for (size_t k = 0; k < which.size(); ++k) moves[which[k]].mV[kAcross] = sideways[k];
    }
    if (done) { shift(list, side, moves, false); return; }
    for (size_t i = 0; i < list.size(); ++i)
    {
        auto* object = list[i].object.get();
        object->setPositionEdit(object->getPositionEdit() + side.across * moves[i].mV[kAcross]);
        LLManip::rebuild(object);
    }
}

void LLRPCreatorRack::againstWall()
{
    Wall side;
    if (!allowed() || !enough(selected(), 1) || !wall(side)) return;
    const auto list = boards(side);
    if (list.empty()) return;
    std::vector<LLViewerObject*> all;
    for (const auto& board : list) all.push_back(board.object.get());
    remember("moving to the wall", [was = stands(all)]() { putBack(was); });
    LLVector3 middle;
    const F32 back = behind(list, side, &middle) + .002f;
    std::vector<LLVector3> moves(list.size());
    for (size_t i = 0; i < list.size(); ++i) moves[i].mV[kOut] = back - list[i].low[kOut];
    shift(list, side, moves, false);
    if (middle.isExactlyZero()) RPCreatorMode::notify("No wall within 4 metres behind them, so they line up with the one furthest back.");
}

void LLRPCreatorRack::move(From from, const LLVector3& by)
{
    Wall side;
    if (!allowed() || !enough(selected(), 1) || !wall(side)) return;
    const auto list = boards(side);
    if (list.empty()) return;
    F32 low[3] = {1e6f, 1e6f, 1e6f}, high[3] = {-1e6f, -1e6f, -1e6f};
    std::vector<LLViewerObject*> all;
    for (const auto& board : list)
    {
        all.push_back(board.object.get());
        for (S32 axis = 0; axis < 3; ++axis) { low[axis] = llmin(low[axis], board.low[axis]); high[axis] = llmax(high[axis], board.high[axis]); }
    }
    LLVector3 go(by);
    if (from == From::Wall)
    {
        LLVector3 middle;
        const F32 back = behind(list, side, &middle);
        if (middle.isExactlyZero()) { RPCreatorMode::notify("No wall within 4 metres behind them."); return; }
        go.mV[kAcross] += middle * side.across - (low[kAcross] + high[kAcross]) * .5f;
        go.mV[kUp] += middle * side.up - (low[kUp] + high[kUp]) * .5f;
        go.mV[kOut] += back - low[kOut];
    }
    else if (from == From::Floor)
    {
        // Straight down from the lowest one, past the things being moved.
        const LLVector3 start = side.across * ((low[kAcross] + high[kAcross]) * .5f) + side.out * (high[kOut] + .1f) + side.up * (low[kUp] + .2f);
        LLVector4a a, b, hit;
        a.load3(start.mV);
        b.load3((start - side.up * 12.f).mV);
        if (!gPipeline.lineSegmentIntersectInWorld(a, b, false, false, true, false, nullptr, nullptr, nullptr, &hit))
        { RPCreatorMode::notify("No floor below them."); return; }
        go.mV[kUp] += hit.getF32ptr()[VZ] - low[kUp];
    }
    remember("the move", [was = stands(all)]() { putBack(was); });
    shift(list, side, std::vector<LLVector3>(list.size(), go), false);
}

void LLRPCreatorRack::pickMore()
{
    const auto list = pickedRoots();
    if (!allowed() || !enough(S32(list.size()), 1)) return;
    auto* first = list.front();
    const LLVector3 size = first->getScale(), at = first->getPositionAgent();
    S32 added = 0;
    for (S32 i = 0; i < gObjectList.getNumObjects() && added < 200; ++i)
    {
        auto* object = gObjectList.getObject(i);
        if (!usable(object) || object->getRootEdit() != object || object->isSelected() || object->isAttachment() || !object->permYouOwner()) continue;
        if ((object->getPositionAgent() - at).length() > 12.f) continue;
        const LLVector3 other = object->getScale();
        bool alike = true;
        for (S32 axis = 0; axis < 3; ++axis) alike = alike && std::abs(other.mV[axis] - size.mV[axis]) <= llmax(.02f, size.mV[axis] * .2f);
        if (!alike) continue;
        LLSelectMgr::instance().selectObjectAndFamily(object, true);
        ++added;
    }
    RPCreatorMode::notify(added ? "Picked " + std::to_string(added) + " more like it." : "Nothing else of yours close by is that size.");
}

void LLRPCreatorRack::keepGroup(const std::string& name)
{
    const auto list = pickedRoots();
    if (name.empty() || !enough(S32(list.size()), 1)) return;
    if (mGroups.size() >= kMostGroups) { RPCreatorMode::notify("You can keep 60 groups. Remove one first."); return; }
    Group group;
    group.name = Policy::fit(name, 40);
    for (auto* object : list) if (group.ids.size() < kMostInGroup) group.ids.push_back(object->getID());
    mGroups.erase(std::remove_if(mGroups.begin(), mGroups.end(), [&](const Group& old) { return old.name == group.name; }), mGroups.end());
    mGroups.push_back(std::move(group));
    mDirty = true;
    RPCreatorMode::notify("Saved " + inQuotes(name) + ". Find it by clicking the title.");
}

void LLRPCreatorRack::useGroup(S32 index)
{
    if (index < 0 || index >= S32(mGroups.size()) || !allowed()) return;
    auto& select = LLSelectMgr::instance();
    select.deselectAll();
    S32 gone = 0;
    for (const auto& id : mGroups[index].ids)
        if (auto* object = gObjectList.findObject(id); usable(object)) select.selectObjectAndFamily(object, true); else ++gone;
    RPCreatorMode::notify(gone == 0 ? "Picked " + inQuotes(mGroups[index].name) + "."
        : gone == S32(mGroups[index].ids.size()) ? inQuotes(mGroups[index].name) + " isn't in view here."
        : "Picked " + inQuotes(mGroups[index].name) + ", but " + std::to_string(gone) + " of it isn't here.");
}

void LLRPCreatorRack::dropGroup(S32 index)
{
    if (index < 0 || index >= S32(mGroups.size())) return;
    RPCreatorMode::notify("Removed the group " + inQuotes(mGroups[index].name) + ". The things in it stay.");
    mGroups.erase(mGroups.begin() + index);
    mDirty = true;
}

// ---------------------------------------------------------------- packing

bool LLRPCreatorRack::addExtra(const LLUUID& id)
{
    const auto* item = gInventory.getItem(id);
    if (!item || mExtras.size() >= 10) return false;
    if (std::any_of(mExtras.begin(), mExtras.end(), [&](const Extra& extra) { return extra.item == id; })) return true;
    const auto& perms = item->getPermissions();
    if (!perms.allowOperationBy(PERM_COPY, gAgent.getID()) || !perms.allowOperationBy(PERM_TRANSFER, gAgent.getID()))
    { RPCreatorMode::notify("It has to be yours to copy and give away before it can go in every box."); return false; }
    mExtras.push_back({id, item->getName()});
    mDirty = true;
    RPCreatorMode::notify(inQuotes(item->getName()) + " goes in every box.");
    return true;
}

void LLRPCreatorRack::dropExtra(S32 index)
{
    if (index < 0 || index >= S32(mExtras.size())) return;
    mExtras.erase(mExtras.begin() + index);
    mDirty = true;
}

void LLRPCreatorRack::step(S32 index)
{
    if (!any() || index < 0 || index >= S32(now().steps.size())) return;
    mine().steps[index].second = !mine().steps[index].second;
    mDirty = true;
}

void LLRPCreatorRack::addStep(const std::string& name)
{
    if (!any() || name.empty() || now().steps.size() >= 30) return;
    mine().steps.emplace_back(Policy::fit(name, 80), false);
    mDirty = true;
}

void LLRPCreatorRack::dropStep(S32 index)
{
    if (!any() || index < 0 || index >= S32(now().steps.size())) return;
    mine().steps.erase(mine().steps.begin() + index);
    mDirty = true;
}

std::string LLRPCreatorRack::buyers(S32 index)
{
    can[index] = !can[index];
    mDirty = true;
    if (can[0] || can[2]) return {};
    // A buyer has to be able to copy it or give it away.
    can[2] = true;
    return index == 2 ? "Buyers must be able to copy it or give it away. Turn on Make copies first."
        : "Buyers must be able to copy it or give it away, so Give or resell is on.";
}

void LLRPCreatorRack::wants(S32 index)
{
    if (index < 0 || index >= kBoxes || busy()) return;
    want[index] = !want[index];
    if (index == Folders) want[Singles] = want[Fatpack] = !want[Folders];
    else if (want[index]) want[Folders] = false;
    if (want[Folders]) want[ByRig] = false;
    if (std::none_of(std::begin(want), std::end(want), [](bool on) { return on; })) want[index] = true; // something has to come out
    mDirty = true;
}

std::string LLRPCreatorRack::titled(Box kind, S32 rig, S32 colour) const
{
    const auto& outfit = now();
    // A single always says its colour, and a box for one rig says the rig.
    const std::string own = colour >= 0 ? shade(colour) : rig >= 0 ? outfit.rigs[rig] : std::string();
    Policy::Words words;
    bool said = own.empty();
    for (const auto& word : mNaming.use)
        if (word == "Shop") words.push_back(mNaming.shop);
        else if (word == "Outfit") words.push_back(outfit.name);
        else if (!said && (colour >= 0 ? word == "Colour" || word == "Texture" : word == "Rig")) { words.push_back(own); said = true; }
    if (std::all_of(words.begin(), words.end(), [](const std::string& word) { return word.empty(); })) words.push_back(outfit.name);
    if (!said) words.push_back(own);
    if (kind == Fatpack) words.push_back("Fatpack");
    std::string name = Policy::gridName(Policy::join(words, mNaming.between));
    if (name.empty()) name = "Outfit";
    LLInventoryObject::correctInventoryName(name);
    return name;
}

std::vector<LLRPCreatorRack::Model> LLRPCreatorRack::models(bool names) const
{
    std::vector<Model> out;
    if (!any() || !now().built) return out;
    const S32 down = S32(now().rigs.size()), across = S32(now().colours.size());
    const auto& empty = bare();
    const auto here = [&](S32 i, S32 j) { return !left(i, j) && mesh(i, j); };
    const auto dressed = [&](S32 i, S32 j) { return here(i, j) && !empty.count({i, j}); };
    // The same rig in every colour, so the pictures match: the one that can show the most of them.
    S32 best = 0, most = -1;
    for (S32 i = 0; i < down; ++i)
    {
        S32 shows = 0;
        for (S32 j = 0; j < across; ++j) shows += dressed(i, j) ? 100 : here(i, j) ? 1 : 0;
        if (shows > most) { most = shows; best = i; }
    }
    std::vector<std::string> titles;
    for (S32 j = 0; j < across; ++j)
    {
        S32 rig = dressed(best, j) ? best : -1;
        for (S32 i = 0; i < down && rig < 0; ++i) if (dressed(i, j)) rig = i;
        if (rig < 0 && here(best, j)) rig = best;
        for (S32 i = 0; i < down && rig < 0; ++i) if (here(i, j)) rig = i;
        if (rig < 0) continue;
        out.push_back({rig, j, mesh(rig, j)->getID(), std::string()});
        if (names) titles.push_back(titled(Singles, -1, j));
    }
    Policy::number(titles, {});
    for (size_t k = 0; k < titles.size(); ++k) out[k].name = titles[k];
    return out;
}

void LLRPCreatorRack::finished(const std::string& outfit, const std::string& step)
{
    for (auto& one : mOutfits)
        if (one.id == outfit)
            for (auto& [name, on] : one.steps) if (name == step && !on) { on = true; mDirty = true; }
}

void LLRPCreatorRack::advertise(const LLUUID& item)
{
    if (item.isNull()) return;
    if (!mOpen)
    {
        // You left Creator Mode before it arrived, and it still has to be known the next time.
        LLSD data = gSavedPerAccountSettings.getLLSD("AeloCreatorModeData");
        data["packing"]["ads"].append(item);
        gSavedPerAccountSettings.setLLSD("AeloCreatorModeData", data);
        return;
    }
    mAds.insert(item);
    ++mOwned;
    touch();
}

// Which boxes there will be and what goes in each. Every mesh is copied once: the fatpack gets the same copies as the singles.
std::vector<LLRPCreatorRack::Pack> LLRPCreatorRack::plan(bool names) const
{
    std::vector<Pack> out;
    if (!any() || !now().built) return out;
    const auto& outfit = now();
    const S32 down = S32(outfit.rigs.size()), across = S32(outfit.colours.size());
    S32 first = -1;
    const auto add = [&](Box kind, S32 rig, S32 colour)
    {
        Pack pack;
        for (S32 i = 0; i < down; ++i)
            for (S32 j = 0; j < across; ++j)
                if ((rig < 0 || rig == i) && (colour < 0 || colour == j) && !left(i, j)) pack.meshes.emplace_back(i, j);
        // With one colour the fatpack would hold the same as its single.
        if (pack.meshes.empty() || std::any_of(out.begin(), out.end(), [&](const Pack& other) { return other.meshes == pack.meshes; })) return;
        if (first < 0) first = kind;
        pack.home = kind == first;
        if (names) pack.name = titled(kind, rig, colour);
        out.push_back(std::move(pack));
    };
    if (want[Singles] || want[Folders]) for (S32 j = 0; j < across; ++j) add(Singles, -1, j);
    if (want[Fatpack]) add(Fatpack, -1, -1);
    if (want[ByRig]) for (S32 i = 0; i < down; ++i) add(ByRig, i, -1);
    if (!names) return out;
    std::vector<std::string> list;
    for (const auto& pack : out) list.push_back(pack.name);
    Policy::number(list, {});
    for (size_t k = 0; k < out.size(); ++k) out[k].name = list[k];
    return out;
}

S32 LLRPCreatorRack::boxes() const { return S32(plan(false).size()); }

std::vector<LLViewerObject*> LLRPCreatorRack::packed() const
{
    std::vector<LLViewerObject*> all;
    for (const auto& pack : mPacks)
        if (pack.home) for (const auto& [rig, colour] : pack.meshes) if (auto* object = mesh(rig, colour)) all.push_back(object);
    return all;
}

void LLRPCreatorRack::stopPacking(const std::string& why)
{
    mStage = Stage::Idle;
    mBorrow.reset();
    mPacks.clear();
    mExpect.clear();
    mJobs.clear();
    mTasks.clear();
    if (!why.empty()) RPCreatorMode::notify(why);
}

void LLRPCreatorRack::pack()
{
    if (!any() || !now().built || !allowed()) return;
    if (busy()) { RPCreatorMode::notify("Still working. Try again in a moment."); return; }
    if (!gInventory.isInventoryUsable()) { RPCreatorMode::notify("Your inventory is still loading."); return; }
    const auto& outfit = now();
    if (const S32 gaps = S32(missing().size())) { RPCreatorMode::notify(count(gaps, "mesh is", "meshes are") + " missing. Make them first."); return; }
    mExpect.clear();
    mPacks = plan(true);
    if (mPacks.empty()) { RPCreatorMode::notify("Everything is left out of the boxes. Put something back in first."); return; }
    std::vector<LLViewerObject*> all;
    for (S32 i = 0; i < S32(outfit.rigs.size()); ++i)
        for (S32 j = 0; j < S32(outfit.colours.size()); ++j)
        {
            if (left(i, j)) continue;
            auto* object = mesh(i, j);
            if (!object) { stopPacking("The rack isn't here."); return; }
            if (!object->permCopy() || !object->permTransfer()) { stopPacking("You can't sell " + outfit.rigs[i] + " because you can't copy it or give it away."); return; }
            all.push_back(object);
        }
    if (!want[Folders])
    {
        // The box is one of yours, so your own box art comes along. It stays as it is, ready for the next outfit:
        // every box you sell is a copy of it. Only one you can't copy is filled itself.
        auto list = pickedRoots();
        list.erase(std::remove_if(list.begin(), list.end(), [this](LLViewerObject* object) { S32 a, b, c; return locate(object, 0, a, b, c); }), list.end());
        auto* box = list.size() == 1 ? list.front() : nullptr;
        if (!box || !box->permYouOwner() || !box->permModify() || (mPacks.size() > 1 && !box->permCopy()))
        {
            stopPacking("Click the box you sell in first. Any object you own works, and it is copied for each one.");
            return;
        }
        if (!roomFor(box->permCopy() ? llceil(box->getLinksetCost() * F32(mPacks.size())) : 0)) { stopPacking(""); return; }
        mBox = box->getID();
    }
    const auto within = [this](const Cell& cell)
    {
        std::vector<S32> in;
        for (S32 k = 0; k < S32(mPacks.size()); ++k)
            if (std::find(mPacks[k].meshes.begin(), mPacks[k].meshes.end(), cell) != mPacks[k].meshes.end()) in.push_back(k);
        return in;
    };
    const auto list = rows(What::Meshes);
    size_t index = 0;
    for (S32 i = 0; i < S32(outfit.rigs.size()); ++i)
        for (S32 j = 0; j < S32(outfit.colours.size()); ++j)
        {
            if (!mesh(i, j) || index >= list.size()) continue;
            const auto& row = list[index++];
            if (!left(i, j)) mExpect[row.now] = {within({i, j}), 1};
        }
    if (mExpect.size() != all.size()) { stopPacking("Two meshes have the same name. Give them different names in Names first."); return; }
    callMeshes(false); // every mesh gets its own name, so each copy can be told apart
    mNamed = false;
    {
        Borrow borrow(all);
        auto& select = LLSelectMgr::instance();
        select.selectionSetObjectPermissions(PERM_NEXT_OWNER, can[0], PERM_COPY);
        select.selectionSetObjectPermissions(PERM_NEXT_OWNER, can[1], PERM_MODIFY);
        select.selectionSetObjectPermissions(PERM_NEXT_OWNER, can[2], PERM_TRANSFER);
    }
    mStage = Stage::Folders;
    mDeadline = LLTimer::getElapsedSeconds() + 30.;
    const std::string id = outfit.id;
    gInventory.createNewCategory(gInventory.getRootFolderID(), LLFolderType::FT_NONE, outfit.name, [this, id](const LLUUID& parent)
    {
        if (mStage != Stage::Folders || !any() || now().id != id) return;
        for (size_t k = 0; k < mPacks.size(); ++k)
            if (mPacks[k].home)
                gInventory.createNewCategory(parent, LLFolderType::FT_NONE, mPacks[k].name, [this, id, k](const LLUUID& folder)
                {
                    if (mStage != Stage::Folders || k >= mPacks.size() || !any() || now().id != id) return;
                    mPacks[k].folder = folder;
                    mPacks[k].folderReady = folder.notNull();
                });
    });
    RPCreatorMode::notify("Packing\xE2\x80\xA6 you can keep looking around.");
}

void LLRPCreatorRack::arrived(LLViewerInventoryItem* item)
{
    if (mStage != Stage::Taking || !item) return;
    const auto found = mExpect.find(item->getName());
    if (found == mExpect.end() || found->second.second <= 0) return;
    --found->second.second;
    for (const S32 k : found->second.first) mPacks[k].items.push_back(item->getUUID());
}

void LLRPCreatorRack::packing()
{
    if (mStage == Stage::Idle) return;
    const F64 now = LLTimer::getElapsedSeconds();
    switch (mStage)
    {
    case Stage::Folders:
    {
        if (now > mDeadline) { stopPacking("Your inventory didn't answer, so nothing was packed. Try again in a moment."); return; }
        // Names and permissions go out first, so the copies carry them.
        if (!mTasks.empty() || !std::all_of(mPacks.begin(), mPacks.end(), [](const Pack& pack) { return pack.folderReady || !pack.home; })) return;
        if (now < mDeadline - 27.) return;
        mStage = Stage::Taking;
        mTaken = false;
        mDeadline = now + 20.;
        mBorrow = std::make_unique<Borrow>(packed());
        return;
    }
    case Stage::Taking:
    {
        if (!mTaken)
        {
            // The region has to confirm each mesh before the viewer may take it.
            if (now > mDeadline) { stopPacking("The region didn't answer, so nothing was packed. Try again in a moment."); return; }
            const auto all = packed();
            auto selection = LLSelectMgr::instance().getSelection();
            bool kept = !all.empty(), known = true;
            for (auto* object : all)
            {
                const auto* node = selection->findNode(object);
                kept = kept && node;
                known = known && node && node->mValid;
            }
            if (!kept) { mBorrow.reset(); mBorrow = std::make_unique<Borrow>(all); return; }
            if (!known) return;
            // The copies arrive under the names the region has. One you renamed by hand gets its name from the list back first.
            std::map<Cell, std::vector<S32>> within;
            for (S32 k = 0; k < S32(mPacks.size()); ++k) for (const auto& cell : mPacks[k].meshes) within[cell].push_back(k);
            decltype(mExpect) expect;
            bool wrong = false, apart = true;
            for (const auto& [cell, in] : within)
            {
                const auto [rig, colour] = cell;
                auto* object = mesh(rig, colour);
                if (!object) continue;
                const std::string& name = selection->findNode(object)->mName;
                const std::string& wanted = this->now().called[rig][colour];
                auto& place = expect.try_emplace(name, in, 0).first->second;
                apart = apart && place.first == in;
                ++place.second;
                if (mNamed || name == wanted || wanted.empty()) continue;
                callLater(rig, colour, object->getID(), wanted);
                wrong = true;
            }
            if (wrong)
            {
                mNamed = true;
                mBorrow.reset();
                mStage = Stage::Folders;
                mDeadline = now + 28.5; // a second and a half for the new names to get there
                return;
            }
            if (apart) mExpect = std::move(expect);
            mTaken = true;
            mDeadline = now + 45. + F64(all.size());
            handle_take_separate_copy();
            mBorrow.reset();
            return;
        }
        size_t here = 0, wanted = 0;
        for (const auto& pack : mPacks) if (pack.home) { here += pack.items.size(); wanted += pack.meshes.size(); }
        if (here < wanted && now < mDeadline) return;
        // Moving one tells everyone who watches the inventory, and a late copy may join the list right then.
        const auto here_ = mPacks;
        for (const auto& pack : here_)
            if (pack.home) for (const auto& id : pack.items)
                if (auto* item = gInventory.getItem(id); item && item->getParentUUID() != pack.folder) gInventory.changeItemParent(item, pack.folder, false);
        gInventory.notifyObservers();
        if (here < wanted)
        { stopPacking(std::to_string(wanted - here) + " copies never reached your inventory. The rest are in the folder " + inQuotes(this->now().name) + "."); return; }
        if (want[Folders])
        {
            const S32 folders = S32(mPacks.size());
            stopPacking("Took " + count(S32(here), "mesh", "meshes") + " into " + count(folders, "folder", "folders") + " in " + inQuotes(this->now().name) + ".");
            return;
        }
        auto* box = gObjectList.findObject(mBox);
        if (!usable(box)) { stopPacking("The box is gone. Everything is in the folder " + inQuotes(this->now().name) + "."); return; }
        mKnown.clear();
        for (S32 i = 0; i < gObjectList.getNumObjects(); ++i) if (auto* object = gObjectList.getObject(i)) mKnown.insert(object->getID());
        mStage = Stage::Boxes;
        mLate = 0;
        // The boxes stand side by side, the way you look at them.
        LLVector3 across = LLViewerCamera::getInstance()->getLeftAxis() * -1.f;
        across.mV[VZ] = 0.f;
        across.normalize();
        const LLBBox bounds = box->getBoundingBoxAgent();
        const F32 step = bounds.getExtentLocal().length() + .1f;
        if (!box->permCopy()) { mPacks.front().box = mBox; return; }
        for (size_t k = 0; k < mPacks.size(); ++k)
        {
            Job job;
            job.source = mBox;
            job.target = box->getPositionEdit() + across * (step * F32(k + 1));
            job.done = [this, k](LLViewerObject* made) { if (k < mPacks.size()) mPacks[k].box = made->getID(); };
            mJobs.push_back(std::move(job));
        }
        return;
    }
    case Stage::Boxes:
        if (!mJobs.empty()) return;
        mStage = Stage::Filling;
        for (size_t k = 0; k < mPacks.size(); ++k)
        {
            task([this, k]()
            {
                if (k >= mPacks.size()) return;
                auto* box = gObjectList.findObject(mPacks[k].box);
                if (!usable(box)) { mPacks[k].box.setNull(); return; }
                Borrow borrow({box});
                auto& select = LLSelectMgr::instance();
                select.selectionSetObjectName(mPacks[k].name);
                select.selectionSetObjectPermissions(PERM_NEXT_OWNER, can[0], PERM_COPY);
                select.selectionSetObjectPermissions(PERM_NEXT_OWNER, can[1], PERM_MODIFY);
                select.selectionSetObjectPermissions(PERM_NEXT_OWNER, can[2], PERM_TRANSFER);
            });
            // A fatpack can hold hundreds of meshes, so they go in a few at a time.
            constexpr size_t few = 8;
            for (size_t from = 0; from < mPacks[k].items.size() + mExtras.size(); from += few)
                task([this, k, from]()
                {
                    auto* box = k < mPacks.size() ? gObjectList.findObject(mPacks[k].box) : nullptr;
                    if (k < mPacks.size() && !usable(box)) mPacks[k].box.setNull();
                    if (!usable(box)) return;
                    const auto& items = mPacks[k].items;
                    for (size_t at = from; at < llmin(from + few, items.size() + mExtras.size()); ++at)
                    {
                        auto* item = gInventory.getItem(at < items.size() ? items[at] : mExtras[at - items.size()].item);
                        if (!item) continue;
                        // Your own unpacker goes in running, so touching the box opens it.
                        if (item->getType() == LLAssetType::AT_LSL_TEXT)
                            LLToolDragAndDrop::dropScript(box, item, true, LLToolDragAndDrop::SOURCE_AGENT, gAgent.getID());
                        else LLToolDragAndDrop::dropInventory(box, item, LLToolDragAndDrop::SOURCE_AGENT, gAgent.getID());
                    }
                });
        }
        return;
    case Stage::Filling:
    {
        if (!mTasks.empty()) return;
        const S32 lost = S32(std::count_if(mPacks.begin(), mPacks.end(), [](const Pack& pack) { return pack.box.isNull(); }));
        const S32 done = S32(mPacks.size()) - lost;
        stopPacking("Packed " + count(done, "box", "boxes") + ". Take " + (done == 1 ? "it" : "them") + " into your inventory to sell."
            + (lost ? " " + count(lost, "box", "boxes") + " did not arrive, but the copies are in your inventory." : ""));
        return;
    }
    default: return;
    }
}
