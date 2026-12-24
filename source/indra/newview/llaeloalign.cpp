// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloalign.h"
#include "llaeloalignpolicy.h"
#include "llagent.h"
#include "llbbox.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llfloatertools.h"
#include "llmanip.h"
#include "llselectmgr.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llworld.h"

namespace
{
// One thing to move: a whole linked object, or one part when parts are edited.
struct Piece
{
    LLViewerObject* object = nullptr;
    bool part = false;
    AeloAlignPolicy::Span span;
};

// Widens low and high to take in this object's box along the axis.
void reach(const LLViewerObject& object, S32 axis, F64& low, F64& high)
{
    const LLBBox box = object.getBoundingBoxAgent();
    const LLVector3 least = box.getMinLocal(), most = box.getMaxLocal();
    for (S32 corner = 0; corner < 8; ++corner)
    {
        const LLVector3 local(corner & 1 ? most.mV[VX] : least.mV[VX], corner & 2 ? most.mV[VY] : least.mV[VY],
                              corner & 4 ? most.mV[VZ] : least.mV[VZ]);
        const F64 where = gAgent.getPosGlobalFromAgent(box.localToAgent(local)).mdV[axis];
        low = llmin(low, where);
        high = llmax(high, where);
    }
}

bool canMove(LLViewerObject& object)
{
    auto* root = object.getRootEdit();
    return !object.isDead() && object.permMove() && !object.isPermanentEnforced() && !object.isAttachment() &&
        (!root || !root->isPermanentEnforced());
}

// What is picked and can move. key: which of them is the highlighted one, or -1.
std::vector<Piece> pieces(S32 axis, S32& key)
{
    std::vector<Piece> found;
    key = -1;
    LLObjectSelectionHandle selection = LLSelectMgr::getInstance()->getSelection();
    if (selection.isNull() || selection->isEmpty()) return found;
    const bool parts = gSavedSettings.getBOOL("EditLinkedParts");
    auto* highlighted = selection->getPrimaryObject();
    const auto add = [&](LLViewerObject* object)
    {
        if (!object || !canMove(*object)) return;
        Piece piece;
        piece.object = object;
        piece.part = parts;
        F64 low = F64_MAX, high = -F64_MAX;
        reach(*object, axis, low, high);
        // A whole linked object reaches as far as its parts do; people sitting on it do not count.
        if (!parts)
            for (const auto& child : object->getChildren())
                if (child.notNull() && !child->isDead() && !child->isAvatar()) reach(*child, axis, low, high);
        piece.span = {low, high};
        if (highlighted && (highlighted == object || (!parts && highlighted->getRootEdit() == object))) key = S32(found.size());
        found.push_back(piece);
    };
    if (parts)
        for (LLObjectSelection::iterator it = selection->begin(); it != selection->end(); ++it) add((*it)->getObject());
    else
        for (LLObjectSelection::root_iterator it = selection->root_begin(); it != selection->root_end(); ++it) add((*it)->getObject());
    return found;
}

bool shift(const Piece& piece, S32 axis, F64 by)
{
    auto* object = piece.object;
    LLVector3d move;
    move.mdV[axis] = by;
    if (piece.part && !object->isRootEdit())
    {
        auto* parent = static_cast<LLViewerObject*>(object->getParent());
        if (!parent) return false;
        object->setPosition(object->getPosition() + LLVector3(move) * ~parent->getRotationRegion());
    }
    else
    {
        const LLVector3d target = object->getPositionGlobal() + move;
        if (!LLWorld::getInstance()->positionRegionValidGlobal(target)) return false;
        object->setPositionGlobal(target);
        // A root picked by itself leaves its other parts where they were.
        if (piece.part) object->resetChildrenPosition(LLVector3(-move), true, true);
    }
    LLManip::rebuild(object);
    return true;
}

AeloAlign::Result apply(S32 axis, const std::vector<Piece>& found, const std::vector<double>& moves)
{
    AeloAlign::Result result;
    result.found = S32(found.size());
    bool any = false;
    for (double move : moves) any = any || std::abs(move) >= .0005;
    if (!any) return result;
    auto* manager = LLSelectMgr::getInstance();
    // Remembered first, so Undo puts every one of them back.
    manager->saveSelectedObjectTransform(SELECT_ACTION_TYPE_PICK);
    for (size_t i = 0; i < found.size(); ++i)
    {
        if (std::abs(moves[i]) < .0005) continue;
        if (shift(found[i], axis, moves[i])) ++result.moved;
        else ++result.stuck;
    }
    if (result.moved)
    {
        manager->sendMultipleUpdate(UPD_POSITION);
        manager->updateSelectionCenter();
        if (gFloaterTools) gFloaterTools->dirty();
    }
    return result;
}

std::vector<AeloAlignPolicy::Span> spans(const std::vector<Piece>& found)
{
    std::vector<AeloAlignPolicy::Span> all;
    all.reserve(found.size());
    for (const auto& piece : found) all.push_back(piece.span);
    return all;
}
}

namespace AeloAlign
{
Result line(S32 axis, S32 edge, bool onKey)
{
    axis = llclamp(axis, 0, 2);
    S32 key = -1;
    const auto found = pieces(axis, key);
    const auto where = edge <= 0 ? AeloAlignPolicy::Edge::Low : edge == 1 ? AeloAlignPolicy::Edge::Middle : AeloAlignPolicy::Edge::High;
    return apply(axis, found, AeloAlignPolicy::line(spans(found), where, onKey ? key : -1));
}

Result spread(S32 axis)
{
    axis = llclamp(axis, 0, 2);
    S32 key = -1;
    const auto found = pieces(axis, key);
    return apply(axis, found, AeloAlignPolicy::spread(spans(found)));
}

S32 movable()
{
    S32 key = -1;
    return S32(pieces(0, key).size());
}
}

bool LLFloaterAeloAlign::postBuild()
{
    mStatus = getChild<LLTextBox>("align_status");
    static const char* const edges[] = {"low", "mid", "high"};
    for (S32 axis = 0; axis < 3; ++axis)
    {
        for (S32 edge = 0; edge < 3; ++edge)
            getChild<LLButton>(llformat("align_%d_%s", axis, edges[edge]))->setClickedCallback([this, axis, edge](LLUICtrl*, const LLSD&) {
                say(AeloAlign::line(axis, edge, getChild<LLCheckBoxCtrl>("align_on_key")->get()), "Lined up");
            });
        getChild<LLButton>(llformat("align_%d_space", axis))->setClickedCallback([this, axis](LLUICtrl*, const LLSD&) {
            say(AeloAlign::spread(axis), "Spaced out");
        });
    }
    return true;
}

void LLFloaterAeloAlign::say(const AeloAlign::Result& result, const char* done)
{
    std::string text;
    if (result.found < 2) text = "Pick two or more objects in Edit first.";
    else if (!result.moved && !result.stuck) text = "They are already there.";
    else
    {
        text = llformat("%s %d object%s.", done, result.moved, result.moved == 1 ? "" : "s");
        if (result.stuck) text += llformat(" %d could not go there.", result.stuck);
        if (result.moved) text += " Ctrl+Z takes it back.";
    }
    mStatus->setText(text);
    mSaidAt = LLFrameTimer::getElapsedSeconds().value();
}

void LLFloaterAeloAlign::draw()
{
    const S32 count = AeloAlign::movable();
    static const char* const edges[] = {"low", "mid", "high"};
    for (S32 axis = 0; axis < 3; ++axis)
    {
        for (const char* edge : edges) getChildView(llformat("align_%d_%s", axis, edge))->setEnabled(count >= 2);
        getChildView(llformat("align_%d_space", axis))->setEnabled(count >= 3);
    }
    // What was just done stays up for a moment; then it says what is picked.
    if (LLFrameTimer::getElapsedSeconds().value() - mSaidAt > 5.)
        mStatus->setText(count < 2 ? std::string("Pick two or more objects in Edit, then choose where they line up.") :
            llformat("%d objects picked. Spacing out needs three or more.", count));
    LLFloater::draw();
}
