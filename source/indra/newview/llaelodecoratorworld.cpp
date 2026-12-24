/** Decorator Mode's hands in the world: it puts furniture out, knows what stands where, and moves it. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaelodecoratorworld.h"
#include "llaelodecorator.h"
#include "rpcreatormode/llrpcreatorborrow.h"
#include "rpcreatormode/llrpcreatormeshpicture.h"
#include "llaelorez.h"
#include "llaurexarlv.h"
#include "llaurexatools.h"
#include "llfloateraurexarp.h"
#include "llagent.h"
#include "lldir.h"
#include "lldrawable.h"
#include "llface.h"
#include "llfile.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llglslshader.h"
#include "llglstates.h"
#include "llimage.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "llmanip.h"
#include "llparcel.h"
#include "llrender.h"
#include "lltoolcomp.h"
#include "lltooldraganddrop.h"
#include "lltoolmgr.h"
#include "lltoolpie.h"
#include "llviewerinventory.h"
#include "llviewermenu.h"
#include "llviewerobjectlist.h"
#include "llviewerparcelmgr.h"
#include "llviewerparceloverlay.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llvoavatarself.h"
#include "llvolume.h"
#include "llvovolume.h"
#include "m4math.h"
#include "pipeline.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace Store = AeloDecoratorStore;
using RPCreator::usable;

namespace
{
constexpr F64 kPatience = 12.; // how long a new piece may take to show up
constexpr F64 kArrive = 25.;   // and one of many, when a whole layout is put out
constexpr S32 kMostFaces = 4096;
constexpr S32 kMostTriangles = 90000;

// Something of yours that stands on its own in the world.
bool mine(const LLViewerObject* object)
{
    // A part that got here before the thing it belongs to is not a thing of its own.
    return usable(object) && !object->isAttachment() && !object->getParent() && !object->isOrphaned() && object->getPCode() == LL_PCODE_VOLUME &&
           object->permYouOwner();
}

// The room it takes up, in the world's own directions.
bool bounds(LLViewerObject* root, LLVector3& lo, LLVector3& hi)
{
    lo.set(F32_MAX, F32_MAX, F32_MAX);
    hi.set(-F32_MAX, -F32_MAX, -F32_MAX);
    const auto one = [&](LLViewerObject* object)
    {
        if (!usable(object)) return;
        const LLBBox box = object->getBoundingBoxAgent();
        const LLVector3 a = box.getMinLocal(), b = box.getMaxLocal();
        for (S32 corner = 0; corner < 8; ++corner)
        {
            const LLVector3 at = box.localToAgent(LLVector3(corner & 1 ? b.mV[VX] : a.mV[VX], corner & 2 ? b.mV[VY] : a.mV[VY], corner & 4 ? b.mV[VZ] : a.mV[VZ]));
            for (S32 axis = 0; axis < 3; ++axis)
            {
                lo.mV[axis] = llmin(lo.mV[axis], at.mV[axis]);
                hi.mV[axis] = llmax(hi.mV[axis], at.mV[axis]);
            }
        }
    };
    one(root);
    for (const auto& child : root->getChildren()) one(child.get());
    return lo.mV[VX] <= hi.mV[VX];
}

// Its own width, depth and height, however it is turned, and where the middle of that is from the point it is moved by.
bool measure(LLViewerObject* root, LLVector3& size, LLVector3& middle)
{
    LLVector3 lo(F32_MAX, F32_MAX, F32_MAX), hi(-F32_MAX, -F32_MAX, -F32_MAX);
    const LLVector3 origin = root->getPositionAgent();
    const LLQuaternion back = ~root->getRenderRotation();
    const auto one = [&](LLViewerObject* object)
    {
        if (!usable(object)) return;
        const LLBBox box = object->getBoundingBoxAgent();
        const LLVector3 a = box.getMinLocal(), b = box.getMaxLocal();
        for (S32 corner = 0; corner < 8; ++corner)
        {
            const LLVector3 at = (box.localToAgent(LLVector3(corner & 1 ? b.mV[VX] : a.mV[VX], corner & 2 ? b.mV[VY] : a.mV[VY], corner & 4 ? b.mV[VZ] : a.mV[VZ])) - origin) * back;
            for (S32 axis = 0; axis < 3; ++axis)
            {
                lo.mV[axis] = llmin(lo.mV[axis], at.mV[axis]);
                hi.mV[axis] = llmax(hi.mV[axis], at.mV[axis]);
            }
        }
    };
    one(root);
    for (const auto& child : root->getChildren()) one(child.get());
    if (lo.mV[VX] > hi.mV[VX]) return false;
    size = hi - lo;
    middle = (lo + hi) * .5f;
    return size.mV[VX] > 0.f;
}

// Every prim of it as plain triangles, standing the way it was made.
std::vector<RPCreatorMeshPicture::Shape> shapes(LLViewerObject* root)
{
    std::vector<RPCreatorMeshPicture::Shape> out;
    const LLVector3 origin = root->getPositionAgent();
    const LLQuaternion back = ~root->getRenderRotation();
    S32 room = kMostTriangles;
    const auto one = [&](LLViewerObject* object)
    {
        auto* prim = usable(object) ? dynamic_cast<LLVOVolume*>(object) : nullptr;
        const LLVolume* volume = prim ? prim->getVolume() : nullptr;
        if (!volume) return;
        for (S32 f = 0; f < volume->getNumVolumeFaces() && room > 0; ++f)
        {
            const LLVolumeFace& face = volume->getVolumeFace(f);
            if (face.mNumVertices <= 0 || face.mNumIndices < 3 || !face.mPositions || !face.mIndices) continue;
            // Glass you cannot see is no part of the shape.
            if (const auto* skin = prim->getTE(U8(f)); skin && skin->getColor().mV[VALPHA] < .05f) continue;
            RPCreatorMeshPicture::Shape shape;
            shape.points.reserve(size_t(face.mNumVertices) * 3);
            for (S32 v = 0; v < face.mNumVertices; ++v)
            {
                const LLVector3 at = (prim->volumePositionToAgent(LLVector3(face.mPositions[v].getF32ptr())) - origin) * back;
                shape.points.push_back(at.mV[VX]);
                shape.points.push_back(at.mV[VY]);
                shape.points.push_back(at.mV[VZ]);
            }
            const S32 corners = face.mNumIndices - face.mNumIndices % 3;
            shape.corners.reserve(size_t(corners));
            bool sound = true;
            for (S32 i = 0; i < corners; ++i)
            {
                sound = sound && S32(face.mIndices[i]) < face.mNumVertices;
                shape.corners.push_back(face.mIndices[i]);
            }
            if (!sound) continue;
            room -= corners / 3;
            out.push_back(std::move(shape));
        }
    };
    one(root);
    for (const auto& child : root->getChildren()) one(child.get());
    return out;
}

Store::Stand standOf(const LLViewerObject* object)
{
    Store::Stand at;
    const LLVector3d where = object->getPositionGlobal();
    const LLQuaternion turned = object->getRotationEdit();
    at.x = where.mdV[VX];
    at.y = where.mdV[VY];
    at.z = where.mdV[VZ];
    at.qx = turned.mQ[VX];
    at.qy = turned.mQ[VY];
    at.qz = turned.mQ[VZ];
    at.qw = turned.mQ[VW];
    return at;
}

// Standing there, to the eye. A turn reads the same with every sign changed.
bool settled(const Store::Stand& a, const Store::Stand& b)
{
    return std::abs(a.x - b.x) < .01 && std::abs(a.y - b.y) < .01 && std::abs(a.z - b.z) < .01 &&
           std::abs(a.qx * b.qx + a.qy * b.qy + a.qz * b.qz + a.qw * b.qw) > .99995f;
}

LLQuaternion turnOf(const Store::Stand& at) { return LLQuaternion(at.qx, at.qy, at.qz, at.qw); }

// A see-through box: where a piece will stand.
void ghostBox(const LLVector3& centre, const LLQuaternion& turned, const LLVector3& half, const LLColor4& tint, F32 fill, F32 line)
{
    LLVector3 corner[8];
    for (S32 i = 0; i < 8; ++i)
        corner[i] = centre + LLVector3(i & 1 ? half.mV[VX] : -half.mV[VX], i & 2 ? half.mV[VY] : -half.mV[VY], i & 4 ? half.mV[VZ] : -half.mV[VZ]) * turned;
    if (fill > 0.f)
    {
        static const S32 sides[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
        gGL.begin(LLRender::TRIANGLES);
        for (S32 side = 0; side < 6; ++side)
        {
            // The floor it will stand on shows a little stronger.
            gGL.color4f(tint.mV[VRED], tint.mV[VGREEN], tint.mV[VBLUE], side == 0 ? fill * 1.8f : fill);
            const S32* quad = sides[side];
            gGL.vertex3fv(corner[quad[0]].mV);
            gGL.vertex3fv(corner[quad[1]].mV);
            gGL.vertex3fv(corner[quad[2]].mV);
            gGL.vertex3fv(corner[quad[0]].mV);
            gGL.vertex3fv(corner[quad[2]].mV);
            gGL.vertex3fv(corner[quad[3]].mV);
        }
        gGL.end();
    }
    gGL.color4f(tint.mV[VRED], tint.mV[VGREEN], tint.mV[VBLUE], line);
    gGL.begin(LLRender::LINES);
    for (S32 i = 0; i < 8; ++i)
        for (S32 bit = 1; bit <= 4; bit *= 2)
            if (!(i & bit))
            {
                gGL.vertex3fv(corner[i].mV);
                gGL.vertex3fv(corner[i | bit].mV);
            }
    gGL.end();
}

bool differs(const Store::Stand& a, const Store::Stand& b)
{
    return std::abs(a.x - b.x) > .004 || std::abs(a.y - b.y) > .004 || std::abs(a.z - b.z) > .004 || std::abs(a.qx - b.qx) > .0004f ||
           std::abs(a.qy - b.qy) > .0004f || std::abs(a.qz - b.qz) > .0004f || std::abs(a.qw - b.qw) > .0004f;
}

// Height of your feet, where you are. The same place the grid's floor is drawn.
F32 feet()
{
    if (!isAgentAvatarValid()) return gAgent.getPositionAgent().mV[VZ];
    return gAgentAvatarp->getPositionAgent().mV[VZ] - gAgentAvatarp->getPelvisToFoot();
}

struct ObjectsOnly final : public LLInventoryCollectFunctor
{
    bool operator()(LLInventoryCategory*, LLInventoryItem* item) override
    {
        return item && item->getType() == LLAssetType::AT_OBJECT && !item->getIsLinkType();
    }
};

struct Named final : public LLInventoryCollectFunctor
{
    explicit Named(const std::string& name) : mName(name) {}
    bool operator()(LLInventoryCategory*, LLInventoryItem* item) override
    {
        return item && item->getType() == LLAssetType::AT_OBJECT && !item->getIsLinkType() && item->getName() == mName;
    }
    std::string mName;
};
}

LLAeloDecoratorWorld& LLAeloDecoratorWorld::instance()
{
    static LLAeloDecoratorWorld world;
    return world;
}

std::string LLAeloDecoratorWorld::file() const
{
    return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo_decorator.txt");
}

void LLAeloDecoratorWorld::load()
{
    mBook = Store::Book();
    mMissing.clear();
    mWatch = Watch();
    mClay.clear();
    mComing.clear();
    mComingKnown.clear();
    preview(-1);
    mDirty = false;
    llifstream in(file().c_str(), std::ios::binary);
    if (in.is_open())
    {
        std::stringstream text;
        text << in.rdbuf();
        if (!Store::decode(text.str(), mBook)) mBook = Store::Book();
    }
    // There is always somewhere to put furniture.
    if (mBook.projects.empty()) Store::addProject(mBook, "My room");
}

void LLAeloDecoratorWorld::save()
{
    mDirty = false;
    mSaveAt = 0.;
    if (mAccount.isNull()) return;
    // Whole or not at all: a half-written file must never take the place of a good one.
    const std::string path = file(), fresh = path + ".new";
    {
        llofstream out(fresh.c_str(), std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return;
        out << Store::encode(mBook);
        out.flush();
        if (!out.good()) { out.close(); LLFile::remove(fresh, ENOENT); return; }
    }
    LLFile::remove(path, ENOENT);
    if (LLFile::rename(fresh, path) != 0) LLFile::remove(fresh, ENOENT);
}

void LLAeloDecoratorWorld::close()
{
    if (mDirty) save();
    // The hand goes back where the viewer keeps it, unless its own build window took over.
    if (mHandSet && !hand().empty() && !LLFloaterReg::instanceVisible("build")) setHand(std::string());
    mHandSet = false;
    mHold = nullptr;
    // Nothing is left half shown or half placed behind a closed panel.
    mComing.clear();
    mComingKnown.clear();
    preview(-1);
}

void LLAeloDecoratorWorld::tick()
{
    if (mAccount != gAgent.getID())
    {
        if (mDirty) save();
        mAccount = gAgent.getID();
        load();
    }
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (now >= mFollowAt)
    {
        mFollowAt = now + .5;
        follow();
    }
    if (now >= mRebindAt)
    {
        mRebindAt = now + 3.;
        if (mComing.empty()) rebind();
    }
    if (mPreview >= 0 && now >= mGhostsAt)
    {
        mGhostsAt = now + .2;
        ghosts();
    }
    if (!mComing.empty() && now >= mComingScan)
    {
        mComingScan = now + .22;
        arrivals();
    }
    if (!hand().empty()) mHold = LLSelectMgr::instance().getSelection();
    else mHold = nullptr;
    if (mDirty)
    {
        if (mSaveAt == 0.) mSaveAt = now + 1.5;
        else if (now >= mSaveAt) save();
    }
}

// Keeps what stands up to date, notices what was taken away, and finds the piece you just put out.
void LLAeloDecoratorWorld::follow()
{
    auto* region = gAgent.getRegion();
    if (!region) return;
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (region->getRegionID() != mRegion)
    {
        mRegion = region->getRegionID();
        mRegionSince = now;
        mMissing.clear();
    }
    const LLVector3d me = gAgent.getPositionGlobal();
    const std::string here = mRegion.asString();
    for (auto& project : mBook.projects)
    {
        std::vector<std::string> lost;
        for (auto& piece : project.pieces)
            for (auto& copy : piece.out)
            {
                const LLUUID id(copy.object);
                auto* object = gObjectList.findObject(id);
                if (usable(object))
                {
                    mMissing.erase(id);
                    const auto at = standOf(object);
                    if (differs(at, copy.at)) { copy.at = at; mDirty = true; }
                    if (auto* home = object->getRegion(); home && home->getRegionID().asString() != copy.region)
                    {
                        copy.region = home->getRegionID().asString();
                        mDirty = true;
                    }
                    const S32 cost = S32(std::ceil(object->getLinksetCost() - .001f));
                    if (cost > 0 && cost != piece.land) { piece.land = cost; mDirty = true; }
                    if (piece.wide <= 0.f)
                    {
                        LLVector3 size, middle;
                        if (measure(object, size, middle))
                        {
                            piece.wide = size.mV[VX];
                            piece.deep = size.mV[VY];
                            piece.high = size.mV[VZ];
                            piece.cx = middle.mV[VX];
                            piece.cy = middle.mV[VY];
                            piece.cz = middle.mV[VZ];
                            mDirty = true;
                        }
                    }
                    continue;
                }
                // Gone only when it should be in plain sight and has stayed away for a while.
                if (copy.region != here || now - mRegionSince < 20.) continue;
                // Something far off, or on a platform high above, is simply not shown to you.
                const F64 dx = copy.at.x - me.mdV[VX], dy = copy.at.y - me.mdV[VY], dz = copy.at.z - me.mdV[VZ];
                if (dx * dx + dy * dy + dz * dz > 40. * 40.) { mMissing.erase(id); continue; }
                const auto seen = mMissing.emplace(id, now).first;
                if (now - seen->second > 6.) lost.push_back(copy.object);
            }
        for (const auto& object : lost)
        {
            Store::gone(project, object);
            mMissing.erase(LLUUID(object));
            mDirty = true;
        }
    }

    if (mWatch.item.isNull()) return;
    if (LLToolDragAndDrop::getInstance()->hasMouseCapture()) { mWatch.until = now + kPatience; return; }
    if (now > mWatch.until || mWatch.project < 0 || mWatch.project >= S32(mBook.projects.size())) { mWatch = Watch(); return; }
    auto& project = mBook.projects[size_t(mWatch.project)];
    const S32 count = gObjectList.getNumObjects();
    for (S32 i = 0; i < count; ++i)
    {
        auto* object = gObjectList.getObject(i);
        if (!mine(object) || mWatch.known.count(object->getID())) continue;
        Store::Copy copy;
        copy.object = object->getID().asString();
        copy.region = object->getRegion() ? object->getRegion()->getRegionID().asString() : here;
        copy.at = standOf(object);
        if (Store::stand(project, mWatch.item.asString(), copy)) mDirty = true;
        mWatch = Watch();
        return;
    }
}

// Something you can't copy comes back from the world as a new inventory item. Find it again by its name.
void LLAeloDecoratorWorld::rebind()
{
    auto* project = now();
    if (!project || !gInventory.isInventoryUsable()) return;
    for (auto& piece : project->pieces)
    {
        if (!piece.out.empty() || gInventory.getItem(LLUUID(piece.item))) continue;
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t items;
        Named named(piece.name);
        gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, named);
        LLViewerInventoryItem* best = nullptr;
        for (const auto& item : items)
        {
            if (item.isNull() || Store::find(*project, item->getUUID().asString())) continue;
            if (!best || item->getCreationDate() > best->getCreationDate()) best = item.get();
        }
        // Its places in saved layouts follow it.
        if (best && Store::rebind(*project, std::string(piece.item), best->getUUID().asString())) mDirty = true;
        return; // one search at a time is plenty
    }
}

// ---------------------------------------------------------------- furniture from your inventory

bool LLAeloDecoratorWorld::add(const LLUUID& item, S32 category)
{
    auto* project = now();
    LLViewerInventoryItem* entry = gInventory.getItem(item);
    if (entry && entry->getIsLinkType()) entry = entry->getLinkedItem();
    if (!project || !entry || entry->getType() != LLAssetType::AT_OBJECT) return false;
    const bool single = !entry->getPermissions().allowCopyBy(gAgent.getID());
    if (!Store::add(*project, entry->getUUID().asString(), entry->getName(), category, single)) return false;
    mDirty = true;
    return true;
}

S32 LLAeloDecoratorWorld::addFolder(const LLUUID& folder, S32 category)
{
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    ObjectsOnly objects;
    gInventory.collectDescendentsIf(folder, folders, items, LLInventoryModel::EXCLUDE_TRASH, objects);
    S32 added = 0;
    for (const auto& item : items)
        if (item.notNull() && add(item->getUUID(), category)) ++added;
    return added;
}

bool LLAeloDecoratorWorld::inInventory(const Store::Piece& piece) const
{
    return gInventory.getItem(LLUUID(piece.item)) != nullptr;
}

void LLAeloDecoratorWorld::carried(const LLUUID& item)
{
    mWatch = Watch();
    mWatch.item = item;
    mWatch.project = mBook.open;
    mWatch.until = LLFrameTimer::getTotalSeconds() + kPatience;
    const S32 count = gObjectList.getNumObjects();
    for (S32 i = 0; i < count; ++i)
        if (auto* object = gObjectList.getObject(i); mine(object)) mWatch.known.insert(object->getID());
}

void LLAeloDecoratorWorld::place(const LLUUID& item)
{
    auto* region = gAgent.getRegion();
    auto* entry = gInventory.getItem(item);
    if (!region || !entry) { mSay = "That piece isn't in your inventory any more."; return; }
    if (const std::string why = AeloRez::refusal(); !why.empty()) { mSay = why; return; }
    // A step in front of you, on the floor you stand on.
    LLVector3 ahead = gAgent.getAtAxis();
    ahead.mV[VZ] = 0.f;
    if (ahead.normVec() < .01f) ahead.set(1.f, 0.f, 0.f);
    LLVector3 spot = region->getPosRegionFromAgent(gAgent.getPositionAgent() + ahead * 2.4f);
    spot.mV[VX] = llclamp(spot.mV[VX], .5f, 255.5f);
    spot.mV[VY] = llclamp(spot.mV[VY], .5f, 255.5f);
    spot.mV[VZ] = AeloRez::floorUnder(spot) + .6f;
    carried(entry->getUUID());
    if (!AeloRez::rez(*entry, spot))
    {
        mWatch = Watch();
        mSay = "It couldn't be put down here.";
    }
}

// ---------------------------------------------------------------- what stands

std::vector<LLViewerObject*> LLAeloDecoratorWorld::standing(const Store::Piece& piece) const
{
    std::vector<LLViewerObject*> out;
    for (const auto& copy : piece.out)
        if (auto* object = gObjectList.findObject(LLUUID(copy.object)); usable(object)) out.push_back(object);
    return out;
}

std::vector<LLViewerObject*> LLAeloDecoratorWorld::chosen() const
{
    std::vector<LLViewerObject*> out;
    auto selection = LLSelectMgr::instance().getSelection();
    for (auto it = selection->root_begin(); it != selection->root_end(); ++it)
        if (auto* object = (*it)->getObject(); mine(object)) out.push_back(object);
    return out;
}

const Store::Piece* LLAeloDecoratorWorld::pieceOf(const LLViewerObject* object)
{
    auto* project = now();
    return project && object ? Store::owner(*project, object->getID().asString()) : nullptr;
}

void LLAeloDecoratorWorld::show(const Store::Piece& piece)
{
    const auto list = standing(piece);
    if (list.empty()) { mSay = "It isn't in view. Go nearer to where you put it."; return; }
    // With the hand that moves things, so it stays selected and is ready to be moved.
    if (hand().empty()) setHand("move");
    auto& select = LLSelectMgr::instance();
    select.deselectAll();
    mHold = select.selectObjectAndFamily(list.front(), true);
    handle_zoom_to_object(list.front()->getID());
}

void LLAeloDecoratorWorld::setHand(const std::string& hand)
{
    if (!gBasicToolset) return;
    if (!hand.empty() && AurexaRLV::blocked("edit")) { mSay = "Editing is restricted by RLV."; return; }
    LLTool* tool = hand == "turn" ? static_cast<LLTool*>(LLToolCompRotate::getInstance())
        : hand == "move" ? static_cast<LLTool*>(LLToolCompTranslate::getInstance()) : static_cast<LLTool*>(LLToolPie::getInstance());
    LLToolMgr::getInstance()->setCurrentToolset(gBasicToolset);
    gBasicToolset->selectTool(tool);
    mHandSet = !hand.empty();
    if (hand.empty())
    {
        mHold = nullptr;
        LLSelectMgr::instance().deselectAll();
    }
}

std::string LLAeloDecoratorWorld::hand() const
{
    const LLTool* tool = LLToolMgr::getInstance()->getCurrentTool();
    if (tool == LLToolCompTranslate::getInstance()) return "move";
    if (tool == LLToolCompRotate::getInstance()) return "turn";
    return std::string();
}

// ---------------------------------------------------------------- on what you have selected

void LLAeloDecoratorWorld::move(const std::vector<LLViewerObject*>& list, const std::vector<LLVector3>& by)
{
    std::vector<LLViewerObject*> moved;
    for (size_t i = 0; i < list.size() && i < by.size(); ++i)
    {
        auto* object = list[i];
        if (!usable(object) || !object->permMove() || by[i].magVecSquared() < 1e-8f) continue;
        object->setPositionEdit(object->getPositionEdit() + by[i]);
        LLManip::rebuild(object);
        moved.push_back(object);
    }
    if (moved.empty()) return;
    RPCreator::Borrow borrow(moved);
    LLSelectMgr::instance().sendMultipleUpdate(UPD_POSITION);
}

void LLAeloDecoratorWorld::turn(F32 degrees)
{
    std::vector<LLViewerObject*> turned;
    const LLQuaternion step(degrees * DEG_TO_RAD, LLVector3::z_axis);
    for (auto* object : chosen())
    {
        if (!object->permMove()) continue;
        object->setRotation(object->getRotationEdit() * step);
        LLManip::rebuild(object);
        turned.push_back(object);
    }
    if (turned.empty()) { mSay = "Select a piece you can move first."; return; }
    RPCreator::Borrow borrow(turned);
    LLSelectMgr::instance().sendMultipleUpdate(UPD_ROTATION);
}

void LLAeloDecoratorWorld::duplicate()
{
    const auto list = chosen();
    if (list.empty()) return;
    // One copy of one piece is counted for its project. Several at once stay yours to sort.
    if (const auto* piece = list.size() == 1 ? pieceOf(list.front()) : nullptr) carried(LLUUID(piece->item));
    LLSelectMgr::instance().selectDuplicate(LLVector3(.5f, .5f, 0.f), true);
}

bool LLAeloDecoratorWorld::locked() const
{
    const auto list = chosen();
    return !list.empty() && !list.front()->permMove();
}

void LLAeloDecoratorWorld::lock(bool on)
{
    if (chosen().empty()) return;
    LLSelectMgr::instance().selectionSetObjectPermissions(PERM_OWNER, !on, PERM_MOVE | PERM_MODIFY);
}

void LLAeloDecoratorWorld::pickUp()
{
    const auto list = chosen();
    if (list.empty()) return;
    // They are counted out as soon as they are really gone.
    const F64 soon = LLFrameTimer::getTotalSeconds() - 5.;
    for (auto* object : list)
        if (pieceOf(object)) mMissing[object->getID()] = soon;
    handle_take();
}

bool LLAeloDecoratorWorld::hasGrid() const
{
    LLVector3d lo, hi;
    return AurexaTools::gridBox(lo, hi);
}

void LLAeloDecoratorWorld::toFloor()
{
    const auto list = chosen();
    LLVector3d lo, hi;
    const bool grid = AurexaTools::gridBox(lo, hi);
    const F32 floor = grid ? gAgent.getPosAgentFromGlobal(lo).mV[VZ] : feet();
    std::vector<LLVector3> by;
    for (auto* object : list)
    {
        LLVector3 low, high;
        by.push_back(bounds(object, low, high) ? LLVector3(0.f, 0.f, floor - low.mV[VZ]) : LLVector3::zero);
    }
    move(list, by);
}

void LLAeloDecoratorWorld::lineUp(S32 axis, S32 where)
{
    const auto list = chosen();
    if (list.size() < 2 || axis < 0 || axis > 1) { mSay = "Select two or more pieces to line them up."; return; }
    std::vector<LLVector3> lows(list.size()), highs(list.size());
    F32 low = F32_MAX, high = -F32_MAX;
    for (size_t i = 0; i < list.size(); ++i)
    {
        if (!bounds(list[i], lows[i], highs[i])) return;
        low = llmin(low, lows[i].mV[axis]);
        high = llmax(high, highs[i].mV[axis]);
    }
    std::vector<LLVector3> by(list.size());
    for (size_t i = 0; i < list.size(); ++i)
    {
        const F32 a = lows[i].mV[axis], b = highs[i].mV[axis];
        by[i].mV[axis] = where < 0 ? low - a : where > 0 ? high - b : (low + high) * .5f - (a + b) * .5f;
    }
    move(list, by);
}

void LLAeloDecoratorWorld::spread()
{
    auto list = chosen();
    if (list.size() < 3) { mSay = "Select three or more pieces to space them out."; return; }
    struct Run { LLViewerObject* object; LLVector3 lo, hi; };
    std::vector<Run> runs;
    LLVector3 low(F32_MAX, F32_MAX, 0.f), high(-F32_MAX, -F32_MAX, 0.f);
    for (auto* object : list)
    {
        Run run{object, LLVector3(), LLVector3()};
        if (!bounds(object, run.lo, run.hi)) return;
        for (S32 axis = 0; axis < 2; ++axis)
        {
            const F32 middle = (run.lo.mV[axis] + run.hi.mV[axis]) * .5f;
            low.mV[axis] = llmin(low.mV[axis], middle);
            high.mV[axis] = llmax(high.mV[axis], middle);
        }
        runs.push_back(run);
    }
    // Along the way they already run.
    const S32 axis = high.mV[VX] - low.mV[VX] >= high.mV[VY] - low.mV[VY] ? VX : VY;
    std::sort(runs.begin(), runs.end(), [axis](const Run& a, const Run& b) { return a.lo.mV[axis] + a.hi.mV[axis] < b.lo.mV[axis] + b.hi.mV[axis]; });
    F32 taken = 0.f;
    for (const auto& run : runs) taken += run.hi.mV[axis] - run.lo.mV[axis];
    const F32 gap = (runs.back().hi.mV[axis] - runs.front().lo.mV[axis] - taken) / F32(runs.size() - 1);
    std::vector<LLViewerObject*> order;
    std::vector<LLVector3> by;
    F32 at = runs.front().lo.mV[axis];
    for (const auto& run : runs)
    {
        LLVector3 shift;
        shift.mV[axis] = at - run.lo.mV[axis];
        order.push_back(run.object);
        by.push_back(shift);
        at += run.hi.mV[axis] - run.lo.mV[axis] + gap;
    }
    move(order, by);
}

void LLAeloDecoratorWorld::centre()
{
    const auto list = chosen();
    LLVector3d lo, hi;
    if (list.empty() || !AurexaTools::gridBox(lo, hi)) { mSay = "Draw a grid first. Its middle is the middle of your room."; return; }
    const LLVector3 middle = gAgent.getPosAgentFromGlobal((lo + hi) * .5);
    LLVector3 low(F32_MAX, F32_MAX, 0.f), high(-F32_MAX, -F32_MAX, 0.f);
    for (auto* object : list)
    {
        LLVector3 a, b;
        if (!bounds(object, a, b)) return;
        for (S32 axis = 0; axis < 2; ++axis)
        {
            low.mV[axis] = llmin(low.mV[axis], a.mV[axis]);
            high.mV[axis] = llmax(high.mV[axis], b.mV[axis]);
        }
    }
    // Together, so a group keeps its shape.
    const LLVector3 shift(middle.mV[VX] - (low.mV[VX] + high.mV[VX]) * .5f, middle.mV[VY] - (low.mV[VY] + high.mV[VY]) * .5f, 0.f);
    move(list, std::vector<LLVector3>(list.size(), shift));
}

// ---------------------------------------------------------------- the whole project

S32 LLAeloDecoratorWorld::pickUpAll()
{
    auto* project = now();
    if (!project) return 0;
    std::vector<LLViewerObject*> list;
    for (const auto& piece : project->pieces)
        for (auto* object : standing(piece)) list.push_back(object);
    if (list.empty()) { mSay = "Nothing of this project is in view here."; return 0; }
    auto& select = LLSelectMgr::instance();
    select.deselectAll();
    const F64 soon = LLFrameTimer::getTotalSeconds() - 5.;
    for (auto* object : list)
    {
        select.selectObjectAndFamily(object, true);
        mMissing[object->getID()] = soon;
    }
    mHold = select.getSelection();
    handle_take();
    return S32(list.size());
}

// ---------------------------------------------------------------- a saved layout, shown and then placed

// Where each place of the layout is headed: where it was saved, or carried along to stand around you.
std::vector<Store::Stand> LLAeloDecoratorWorld::targets(const Store::Layout& layout) const
{
    std::vector<Store::Stand> to;
    to.reserve(layout.spots.size());
    for (const auto& spot : layout.spots)
    {
        Store::Stand at = spot.at;
        if (mHere)
        {
            at.x += mShift.mdV[VX];
            at.y += mShift.mdV[VY];
            at.z += mShift.mdV[VZ];
        }
        to.push_back(at);
    }
    return to;
}

void LLAeloDecoratorWorld::preview(S32 index)
{
    auto* project = now();
    mPreview = !placing() && project && index >= 0 && index < S32(project->layouts.size()) ? index : placing() ? mPreview : -1;
    if (placing()) return;
    mPreviewProject = mBook.open;
    mHere = false;
    mShift.clearVec();
    mGhosts.clear();
    mPlan = Plan();
    mGhostsAt = 0.;
    if (mPreview < 0) return;
    const auto& layout = project->layouts[size_t(mPreview)];
    if (layout.spots.empty())
    {
        mPreview = -1;
        mSay = "That layout has no pieces in it.";
        return;
    }
    // Saved in another place altogether: it is shown around you instead.
    const std::string here = gAgent.getRegion() ? gAgent.getRegion()->getRegionID().asString() : std::string();
    const bool known = std::any_of(layout.spots.begin(), layout.spots.end(), [](const Store::Spot& spot) { return !spot.region.empty(); });
    const bool local = std::any_of(layout.spots.begin(), layout.spots.end(), [&](const Store::Spot& spot) { return spot.region == here; });
    if (known && !local)
    {
        previewHere(true);
        mSay = "This layout was saved somewhere else, so it is shown around you.";
    }
    ghosts();
}

void LLAeloDecoratorWorld::previewHere(bool here)
{
    if (placing()) return;
    mHere = false;
    mShift.clearVec();
    mGhostsAt = 0.;
    auto* project = now();
    if (!here || !project || mPreview < 0 || mPreview >= S32(project->layouts.size())) return;
    const auto& layout = project->layouts[size_t(mPreview)];
    if (layout.spots.empty()) return;
    // Its middle comes to the middle of the grid, or to where you stand, and its lowest piece to that floor.
    F64 west = DBL_MAX, east = -DBL_MAX, south = DBL_MAX, north = -DBL_MAX, low = DBL_MAX;
    for (const auto& spot : layout.spots)
    {
        const Store::Piece* piece = Store::find(*project, spot.item);
        west = llmin(west, spot.at.x);
        east = llmax(east, spot.at.x);
        south = llmin(south, spot.at.y);
        north = llmax(north, spot.at.y);
        low = llmin(low, spot.at.z + (piece && piece->wide > 0.f ? F64(piece->cz - piece->high * .5f) : 0.));
    }
    LLVector3d lo, hi;
    const bool grid = AurexaTools::gridBox(lo, hi);
    LLVector3 ground = gAgent.getPositionAgent();
    ground.mV[VZ] = feet();
    const LLVector3d middle = grid ? (lo + hi) * .5 : gAgent.getPositionGlobal();
    const F64 floor = grid ? lo.mdV[VZ] : gAgent.getPosGlobalFromAgent(ground).mdV[VZ];
    mShift.set(middle.mdV[VX] - (west + east) * .5, middle.mdV[VY] - (south + north) * .5, floor - low);
    mHere = true;
}

// What the preview shows, and what placing it would do. Worked out a few times a second.
void LLAeloDecoratorWorld::ghosts()
{
    mGhosts.clear();
    mPlan = Plan();
    auto* project = now();
    if (mPreview < 0) return;
    if (!project || mBook.open != mPreviewProject || mPreview >= S32(project->layouts.size()))
    {
        mPreview = -1;
        return;
    }
    const auto& layout = project->layouts[size_t(mPreview)];
    const auto to = targets(layout);
    const auto who = Store::claims(*project, layout, to);
    std::set<std::string> only; // pieces there is one of, already spoken for
    for (size_t i = 0; i < layout.spots.size(); ++i)
    {
        const Store::Piece* piece = Store::find(*project, layout.spots[i].item);
        if (!piece) continue;
        Ghost ghost;
        ghost.at.set(to[i].x, to[i].y, to[i].z);
        ghost.turned = turnOf(to[i]);
        const bool sized = piece->wide > 0.f;
        ghost.half = sized ? LLVector3(piece->wide, piece->deep, piece->high) * .5f : LLVector3(.4f, .4f, .4f);
        ghost.middle = sized ? LLVector3(piece->cx, piece->cy, piece->cz) : LLVector3::zero;
        if (!who[i].empty())
        {
            const auto copy = std::find_if(piece->out.begin(), piece->out.end(), [&](const Store::Copy& one) { return one.object == who[i]; });
            if (copy != piece->out.end() && settled(copy->at, to[i]))
            {
                ++mPlan.stay;
                continue;
            }
            const LLUUID id(who[i]);
            auto* object = gObjectList.findObject(id);
            if (usable(object) && object->permMove())
            {
                ++mPlan.move;
                ghost.kind = 1;
                ghost.from = id;
            }
            else
            {
                ++mPlan.away;
                ghost.kind = 2;
            }
        }
        else if (gInventory.getItem(LLUUID(piece->item)) && (!piece->single || only.insert(piece->item).second))
        {
            ++mPlan.bring;
            mPlan.land += llmax(1, piece->land);
        }
        else
        {
            ++mPlan.lost;
            ghost.kind = 2;
        }
        mGhosts.push_back(ghost);
    }
}

S32 LLAeloDecoratorWorld::placed() const
{
    return S32(std::count_if(mComing.begin(), mComing.end(), [](const Coming& one) { return one.id.notNull(); }));
}

// The one key. What already stands moves over at once; the rest comes out of your inventory, a few at a time.
void LLAeloDecoratorWorld::placeAll()
{
    auto* project = now();
    auto* region = gAgent.getRegion();
    if (!project || !region || placing() || mPreview < 0 || mPreview >= S32(project->layouts.size()) || mBook.open != mPreviewProject) return;
    if (AurexaRLV::blocked("edit")) { mSay = "Editing is restricted by RLV."; return; }
    auto& layout = project->layouts[size_t(mPreview)];
    const auto to = targets(layout);
    const auto who = Store::claims(*project, layout, to);
    mWatch = Watch();
    std::vector<LLViewerObject*> moved;
    std::vector<Coming> coming;
    std::set<std::string> only;
    S32 left = 0;
    const F32 edge = region->getWidth() - .2f;
    for (size_t i = 0; i < layout.spots.size(); ++i)
    {
        const Store::Piece* piece = Store::find(*project, layout.spots[i].item);
        if (!piece) continue;
        const LLVector3d goal(to[i].x, to[i].y, to[i].z);
        if (!who[i].empty())
        {
            auto* object = gObjectList.findObject(LLUUID(who[i]));
            if (!usable(object) || !object->permMove() || !object->getRegion()) { ++left; continue; }
            // From now on this is the copy that stands in that place.
            if (layout.spots[i].object != who[i]) { layout.spots[i].object = who[i]; mDirty = true; }
            if (settled(standOf(object), to[i])) continue;
            object->setRotation(turnOf(to[i]));
            object->setPositionEdit(object->getRegion()->getPosRegionFromGlobal(goal));
            LLManip::rebuild(object);
            moved.push_back(object);
            continue;
        }
        auto* item = gInventory.getItem(LLUUID(piece->item));
        const LLVector3 at = region->getPosRegionFromGlobal(goal);
        const bool inside = at.mV[VX] > .2f && at.mV[VX] < edge && at.mV[VY] > .2f && at.mV[VY] < edge && at.mV[VZ] > 0.f && at.mV[VZ] < 4090.f;
        if (!item || !inside || (piece->single && !only.insert(piece->item).second)) { ++left; continue; }
        Coming one;
        one.spot = S32(i);
        one.item = item->getUUID();
        one.to = to[i];
        one.at = at;
        coming.push_back(one);
    }
    if (!moved.empty())
    {
        RPCreator::Borrow borrow(moved);
        LLSelectMgr::instance().sendMultipleUpdate(UPD_POSITION | UPD_ROTATION);
    }
    const S32 shifted = S32(moved.size());
    const std::string why = coming.empty() ? std::string() : AeloRez::refusal();
    if (coming.empty() || !why.empty())
    {
        if (!why.empty()) mSay = why;
        else if (left) mSay = (shifted ? std::to_string(shifted) + " moved. " : std::string()) + std::to_string(left) + (left == 1 ? " piece" : " pieces") + " couldn't be placed from here.";
        else if (shifted) mSay = "Layout placed: " + std::to_string(shifted) + (shifted == 1 ? " piece" : " pieces") + " moved.";
        else mSay = "Everything is already in place.";
        mGhostsAt = 0.;
        if (why.empty() && !left) preview(-1);
        return;
    }
    mComing = std::move(coming);
    mComingTo = region->getRegionID();
    mComingProject = mBook.open;
    mComingLayout = mPreview;
    mComingMoved = shifted;
    mComingLeft = left;
    mComingScan = 0.;
    // What is yours and already here is not what is on its way.
    mComingKnown.clear();
    const S32 count = gObjectList.getNumObjects();
    for (S32 i = 0; i < count; ++i)
        if (auto* object = gObjectList.getObject(i); mine(object)) mComingKnown.insert(object->getID());
}

// A few times a second while a layout is being put out.
void LLAeloDecoratorWorld::arrivals()
{
    const F64 now = LLFrameTimer::getTotalSeconds();
    auto* region = gAgent.getRegion();
    if (!region || region->getRegionID() != mComingTo || mComingProject != mBook.open || mComingProject < 0 || mComingProject >= S32(mBook.projects.size()))
    {
        finishPlacing(true);
        return;
    }
    auto& project = mBook.projects[size_t(mComingProject)];
    // Each new thing of yours belongs to the place it was asked for nearest to.
    const S32 count = gObjectList.getNumObjects();
    for (S32 i = 0; i < count; ++i)
    {
        auto* object = gObjectList.getObject(i);
        if (!mine(object) || !mComingKnown.insert(object->getID()).second) continue;
        const LLVector3d at = object->getPositionGlobal();
        Coming* best = nullptr;
        F64 least = 1.2;
        for (auto& one : mComing)
        {
            if (!one.asked || one.id.notNull() || now >= one.until) continue;
            const F64 flat = std::hypot(at.mdV[VX] - one.to.x, at.mdV[VY] - one.to.y);
            if (flat < least && std::abs(at.mdV[VZ] - one.to.z) < 12.)
            {
                least = flat;
                best = &one;
            }
        }
        if (!best) continue;
        best->id = object->getID();
        best->here = now;
        Store::Copy copy;
        copy.object = object->getID().asString();
        copy.region = object->getRegion() ? object->getRegion()->getRegionID().asString() : mComingTo.asString();
        copy.at = standOf(object);
        if (Store::stand(project, best->item.asString(), copy)) mDirty = true;
        // From now on this is the copy that stands in that place.
        if (mComingLayout >= 0 && mComingLayout < S32(project.layouts.size()))
        {
            auto& spots = project.layouts[size_t(mComingLayout)].spots;
            if (best->spot >= 0 && best->spot < S32(spots.size()) && spots[size_t(best->spot)].item == best->item.asString())
                spots[size_t(best->spot)].object = copy.object;
        }
    }
    // A moment after it shows up it is whole. Then it goes exactly where it belongs, turned the way it was.
    std::vector<LLViewerObject*> seated;
    for (auto& one : mComing)
    {
        if (one.done || one.id.isNull() || now - one.here < .5) continue;
        one.done = true;
        auto* object = gObjectList.findObject(one.id);
        if (!usable(object) || !object->permMove() || !object->getRegion()) continue;
        object->setRotation(turnOf(one.to));
        object->setPositionEdit(object->getRegion()->getPosRegionFromGlobal(LLVector3d(one.to.x, one.to.y, one.to.z)));
        LLManip::rebuild(object);
        seated.push_back(object);
    }
    if (!seated.empty())
    {
        RPCreator::Borrow borrow(seated);
        LLSelectMgr::instance().sendMultipleUpdate(UPD_POSITION | UPD_ROTATION);
    }
    // The next ones. Two headed for nearly the same place go one after the other, so each is known when it lands.
    S32 flying = 0, asked = 0;
    for (const auto& one : mComing) flying += one.asked && one.id.isNull() && now < one.until;
    for (auto& one : mComing)
    {
        if (flying >= 4 || asked >= 2) break;
        if (one.asked) continue;
        const bool crowded = std::any_of(mComing.begin(), mComing.end(), [&](const Coming& other)
        {
            return &other != &one && other.asked && other.id.isNull() && now < other.until &&
                   std::hypot(other.at.mV[VX] - one.at.mV[VX], other.at.mV[VY] - one.at.mV[VY]) < 1.5f;
        });
        if (crowded) continue;
        const auto* item = gInventory.getItem(one.item);
        one.asked = true;
        one.until = item && AeloRez::rez(*item, one.at) ? now + kArrive : now;
        ++asked;
        ++flying;
    }
    const bool busy = std::any_of(mComing.begin(), mComing.end(), [&](const Coming& one)
    {
        return !one.done && (!one.asked || one.id.notNull() || now < one.until);
    });
    if (!busy) finishPlacing(false);
}

void LLAeloDecoratorWorld::finishPlacing(bool stopped)
{
    const S32 all = S32(mComing.size()), out = placed(), late = all - out;
    mComing.clear();
    mComingKnown.clear();
    mGhostsAt = 0.;
    const auto pieces = [](S32 count) { return std::to_string(count) + (count == 1 ? " piece" : " pieces"); };
    if (stopped) mSay = "Stopped. " + std::to_string(out) + " of " + std::to_string(all) + " are out.";
    else if (late) mSay = pieces(late) + " didn't arrive. Check that the land has room and lets you build.";
    else if (mComingLeft) mSay = pieces(out + mComingMoved) + " placed. " + pieces(mComingLeft) + " couldn't be placed from here.";
    else mSay = "Layout placed: " + pieces(out + mComingMoved) + ".";
    // Done and whole: the preview has nothing left to show.
    if (!stopped && !late && !mComingLeft) preview(-1);
}

// The preview itself. What already stands is shown as its own shape at its new place; what is still in your
// inventory as a see-through box of its size.
void LLAeloDecoratorWorld::drawPreview()
{
    if (mGhosts.empty() || LLPipeline::sReflectionRender || LLPipeline::sShadowRender || LLPipeline::sRenderingHUDs) return;
    static LLCachedControl<bool> still(gSavedSettings, "AurexaReducedMotion", false);
    const F32 breath = still ? 1.f : .8f + .2f * std::sin(F32(std::fmod(LLFrameTimer::getTotalSeconds(), 1000.)) * 2.4f);
    const auto c = AeloRPDraw::colors();
    const LLColor4 kinds[3] = {c.accent, LLColor4(.92f, .95f, 1.f, 1.f), c.warn};
    LLGLDepthTest depth(GL_TRUE, GL_FALSE);
    LLGLEnable blend(GL_BLEND);
    LLGLDisable cull(GL_CULL_FACE);
    auto* previous = LLGLSLShader::sCurBoundShaderPtr;
    gGL.flush();
    gUIProgram.bind();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    // Its own shape, carried over to where it will stand.
    S32 faces = 0;
    std::vector<bool> shaped(mGhosts.size(), false);
    for (size_t i = 0; i < mGhosts.size(); ++i)
    {
        const auto& ghost = mGhosts[i];
        auto* root = ghost.kind == 1 && faces < kMostFaces ? gObjectList.findObject(ghost.from) : nullptr;
        if (!usable(root) || root->mDrawable.isNull()) continue;
        const LLVector3 to = gAgent.getPosAgentFromGlobal(ghost.at), from = root->getPositionAgent();
        LLColor4 tint = kinds[1];
        tint.mV[VALPHA] = .3f * breath;
        gGL.pushMatrix();
        gGL.translatef(to.mV[VX], to.mV[VY], to.mV[VZ]);
        LLMatrix4 delta(~root->getRenderRotation() * ghost.turned);
        gGL.multMatrix(reinterpret_cast<const F32*>(delta.mMatrix));
        gGL.translatef(-from.mV[VX], -from.mV[VY], -from.mV[VZ]);
        const auto one = [&](LLViewerObject* part)
        {
            if (!usable(part) || part->mDrawable.isNull()) return;
            for (S32 f = 0; f < part->mDrawable->getNumFaces() && faces < kMostFaces; ++f, ++faces)
                if (auto* face = part->mDrawable->getFace(f)) face->renderSelected(LLViewerTexture::sNullImagep, tint);
        };
        one(root);
        for (const auto& child : root->getChildren()) one(child.get());
        gGL.popMatrix();
        shaped[i] = true;
    }
    gGL.flush();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for (size_t i = 0; i < mGhosts.size(); ++i)
    {
        const auto& ghost = mGhosts[i];
        const LLVector3 centre = gAgent.getPosAgentFromGlobal(ghost.at) + ghost.middle * ghost.turned;
        const LLColor4& tint = kinds[llclamp(ghost.kind, 0, 2)];
        // A shape already says what it is: it only gets its outline.
        ghostBox(centre, ghost.turned, ghost.half, tint, shaped[i] || ghost.kind == 2 ? 0.f : .13f * breath, shaped[i] ? .35f : .9f);
    }
    gGL.flush();
    if (previous) previous->bind();
    else gUIProgram.unbind();
}

void AeloDecorator::renderPreview() { LLAeloDecoratorWorld::instance().drawPreview(); }

LLAeloDecoratorWorld::Checks LLAeloDecoratorWorld::checks()
{
    Checks out;
    auto* project = now();
    if (!project) return out;
    out.boxed = Store::boxed(*project);
    for (const auto& piece : project->pieces)
        for (auto* object : standing(piece))
        {
            auto* region = object->getRegion();
            auto* overlay = region ? region->getParcelOverlay() : nullptr;
            if (!overlay) continue;
            const LLVector3 at = region->getPosRegionFromGlobal(object->getPositionGlobal());
            if (!overlay->isOwnedSelf(at) && !overlay->isOwnedGroup(at)) ++out.astray;
        }
    if (auto* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel())
    {
        out.used = parcel->getSimWidePrimCount();
        out.most = parcel->getSimWideMaxPrimCapacity();
    }
    return out;
}

LLViewerTexture* LLAeloDecoratorWorld::clay(const Store::Piece& piece, S32 size, F32 turned)
{
    auto& made = mClay[piece.item + ":" + std::to_string(size)];
    const auto list = standing(piece);
    if (list.empty()) return made.picture.get();
    const bool stale = made.picture.isNull() || made.from != list.front()->getID() || std::abs(made.turned - turned) > .01f;
    const U32 frame = LLFrameTimer::getFrameCount();
    const F64 now = LLFrameTimer::getTotalSeconds();
    // One a frame, and something that isn't here yet is not asked for again at once.
    if (!stale || frame == mClayFrame || now < made.at) return made.picture.get();
    mClayFrame = frame;
    made.at = now + .5;
    const auto art = RPCreatorMeshPicture::draw(shapes(list.front()), size, turned);
    if (art.empty()) return made.picture.get();
    LLPointer<LLImageRaw> raw = new LLImageRaw(art.pixels.data(), U16(art.size), U16(art.size), 4);
    made.picture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
    made.size = size;
    made.turned = turned;
    made.from = list.front()->getID();
    made.at = 0.;
    return made.picture.get();
}
