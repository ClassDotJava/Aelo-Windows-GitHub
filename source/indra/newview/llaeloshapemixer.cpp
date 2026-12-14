/** Aelo Shape Mixer. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloshapemixer.h"

#include "llagent.h"
#include "llagentwearables.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "llui.h"
#include "llviewerinventory.h"
#include "llviewervisualparam.h"
#include "llviewerwearable.h"
#include "llvoavatarself.h"
#include "llwearablelist.h"
#include <algorithm>
#include <memory>

namespace
{
// Layout (design/shape-mixer-2026/mockup.html).
constexpr S32 pad = 24, header = 72, leftWidth = 310, middleLeft = 360, middleWidth = 300, rightLeft = 690;
constexpr S32 rowHeight = 40, blendHeight = 46, historyLimit = 50;
using Part = LLFloaterAeloShapeMixer::Part;

const char* const lockIcon = "path:7.5,11 7.5,8 9,5.5 12,4.5 15,5.5 16.5,8 16.5,11|5.5,11 18.5,11 18.5,20 5.5,20 5.5,11";
const char* const undoIcon = "path:9,14 4,9 9,4|4,9 14,9 17,10 19,13 19,16 17,19 14,20 11,20";

// The figure: each part's area in a 100 x 190 figure, y down (the same table as the mockup).
struct Zone
{
    Part part;
    S32 x0, y0, x1, y1;
    bool round;
};
constexpr Zone zones[] = {
    {Part::Head, 39, 5, 61, 31, true},       {Part::Neck, 45, 31, 55, 38, false},    {Part::Shoulders, 27, 38, 73, 46, true},
    {Part::Chest, 32, 46, 68, 62, false},    {Part::Torso, 34, 62, 66, 76, false},   {Part::Waist, 36, 76, 64, 84, false},
    {Part::Hips, 32, 84, 68, 98, true},      {Part::Arms, 18, 42, 27, 98, true},     {Part::Arms, 73, 42, 82, 98, true},
    {Part::Hands, 16, 98, 27, 111, true},    {Part::Hands, 73, 98, 84, 111, true},   {Part::Legs, 34, 98, 49, 176, true},
    {Part::Legs, 51, 98, 66, 176, true},     {Part::Feet, 30, 176, 49, 187, true},   {Part::Feet, 51, 176, 70, 187, true}};

constexpr Part faceParts[] = {Part::Eyes, Part::Nose, Part::Mouth, Part::Jaw, Part::Ears, Part::Head};
constexpr Part bodyParts[] = {Part::Torso, Part::Shoulders, Part::Chest, Part::Waist, Part::Hips,
                              Part::Arms, Part::Hands, Part::Legs, Part::Feet};
// Chips under the mode choice: the small face parts, and proportions.
constexpr Part chipParts[] = {Part::Eyes, Part::Nose, Part::Mouth, Part::Jaw, Part::Ears, Part::Head, Part::Build};

LLColor4 onAccent(const AeloRPDraw::Colors& c) { return c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f); }

bool mixable(const LLInventoryItem* item)
{
    // Mixing copies the shape's sliders into another shape: only shapes whose
    // creator lets you copy and change them.
    if (!item) return false;
    const auto& perm = item->getPermissions();
    return perm.allowCopyBy(gAgent.getID()) && perm.allowModifyBy(gAgent.getID());
}

bool givable(const LLInventoryItem* item)
{
    return item && item->getPermissions().allowOperationBy(PERM_TRANSFER, gAgent.getID());
}

struct Pending
{
    LLHandle<LLFloater> handle;
    LLUUID item;
    U32 generation = 0;
};
} // namespace

LLFloaterAeloShapeMixer::Part LLFloaterAeloShapeMixer::partOf(S32 param, const std::string& editGroup)
{
    // Body sliders by id (avatar_lad.xml); the face by its edit group.
    static const std::map<S32, Part> ids = {
        {33, Part::Height},    {683, Part::Neck},      {756, Part::Neck},      {34, Part::Build},      {637, Part::Build},
        {633, Part::Build},    {36, Part::Shoulders},  {38, Part::Torso},      {106, Part::Torso},     {107, Part::Torso},
        {648, Part::Torso},    {649, Part::Torso},     {678, Part::Torso},     {677, Part::Torso},     {634, Part::Torso},
        {635, Part::Torso},    {626, Part::Chest},     {627, Part::Chest},     {843, Part::Chest},     {105, Part::Chest},
        {507, Part::Chest},    {684, Part::Chest},     {685, Part::Chest},     {157, Part::Waist},     {676, Part::Waist},
        {37, Part::Hips},      {842, Part::Hips},      {151, Part::Hips},      {794, Part::Hips},      {795, Part::Hips},
        {753, Part::Hips},     {693, Part::Arms},      {675, Part::Hands},     {692, Part::Legs},      {152, Part::Legs},
        {652, Part::Legs},     {651, Part::Legs},      {841, Part::Legs},      {879, Part::Legs},      {515, Part::Feet}};
    if (const auto found = ids.find(param); found != ids.end()) return found->second;
    if (editGroup == "shape_eyes") return Part::Eyes;
    if (editGroup == "shape_nose") return Part::Nose;
    if (editGroup == "shape_mouth") return Part::Mouth;
    if (editGroup == "shape_chin") return Part::Jaw;
    if (editGroup == "shape_ears") return Part::Ears;
    if (editGroup == "shape_head") return Part::Head;
    return Part::None; // hover, body type and the rest stay as your base has them
}

const char* LLFloaterAeloShapeMixer::partName(Part part)
{
    static const char* const names[] = {"Eyes", "Nose", "Mouth", "Jaw", "Ears", "Head shape", "Torso", "Shoulders", "Chest",
                                        "Waist", "Hips", "Arms", "Hands", "Legs", "Feet", "Height", "Neck", "Proportions"};
    return part < Part::Count ? names[S32(part)] : "";
}

void LLFloaterAeloShapeMixer::borrowFrom(const LLUUID& item)
{
    if (auto* self = LLFloaterReg::showTypedInstance<LLFloaterAeloShapeMixer>("aelo_shape_mixer"))
    {
        self->findShapes();
        const auto found = std::find_if(self->mShapes.begin(), self->mShapes.end(), [&](const Shape& s) { return s.item == item; });
        if (found != self->mShapes.end()) self->choose(*found);
    }
}

bool LLFloaterAeloShapeMixer::postBuild()
{
    getChild<LLLineEditor>("shape_name")->setLabel(std::string("Name your new shape"));
    return true;
}

void LLFloaterAeloShapeMixer::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mAccount = gAgent.getID();
    findShapes();
    captureBase();
}

void LLFloaterAeloShapeMixer::onClose(bool app_quitting)
{
    // Closing without saving puts your shape back as it was.
    if (!app_quitting) putBack(false);
    ++mGeneration;
    mDonor.clear();
    mDonorItem.setNull();
    mDonorName.clear();
    mHistory.clear();
    mChoice = Choice();
    mBefore = mPickBase = mSaving = false;
    if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    mDragging = -1;
    LLFloater::onClose(app_quitting);
}

void LLFloaterAeloShapeMixer::status(const std::string& text)
{
    mStatus = text;
    mStatusAt = LLFrameTimer::getElapsedSeconds();
}

void LLFloaterAeloShapeMixer::findShapes()
{
    mShapesAt = LLFrameTimer::getElapsedSeconds();
    mShapes.clear();
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    LLFindWearablesOfType shapes(LLWearableType::WT_SHAPE);
    gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, shapes);
    for (const auto& item : items)
        if (item && !item->getIsLinkType()) mShapes.push_back({item->getUUID(), item->getName(), mixable(item), givable(item)});
    std::sort(mShapes.begin(), mShapes.end(), [](const Shape& a, const Shape& b)
    {
        if (a.allowed != b.allowed) return a.allowed;
        return LLStringUtil::compareDict(a.name, b.name) < 0;
    });
}

void LLFloaterAeloShapeMixer::captureBase()
{
    mWearable = gAgentWearables.getViewerWearable(LLWearableType::WT_SHAPE, 0);
    mBaseItem = gAgentWearables.getWearableItemID(LLWearableType::WT_SHAPE, 0);
    const auto* item = gInventory.getItem(mBaseItem);
    mBaseName = item ? item->getName() : std::string("Your shape");
    mBaseAllowed = mWearable && mixable(item);
    mBaseGives = givable(item);
    mBase.clear();
    mParts.clear();
    mChanged = false;
    if (!mWearable) return;
    LLWearable::visual_param_vec_t params;
    mWearable->getVisualParams(params);
    for (auto* param : params)
    {
        const auto* visual = dynamic_cast<LLViewerVisualParam*>(param);
        if (!visual || !visual->isTweakable()) continue;
        const S32 id = param->getID();
        mBase[id] = mWearable->getVisualParamWeight(id);
        mParts[id] = partOf(id, visual->getEditGroup());
    }
    // A donor read before the base changed still fits: shapes share their sliders.
    // It may not be one this base can borrow from, though.
    if (mDonorItem.isNull()) return;
    if (const auto* donor = gInventory.getItem(mDonorItem); mixable(donor) && (givable(donor) || !mBaseGives)) loadDonor(mDonorItem);
    else
    {
        mDonor.clear();
        mDonorItem.setNull();
        mDonorName.clear();
    }
}

// The mix keeps your base's creator and permissions. So a shape that may not
// be given away can only go into a base that may not be given away either.
bool LLFloaterAeloShapeMixer::usable(const Shape& shape) const
{
    return shape.allowed && (mPickBase || shape.gives || !mBaseGives);
}

void LLFloaterAeloShapeMixer::choose(const Shape& shape)
{
    if (!shape.allowed)
    {
        status("The creator of " + shape.name + " doesn't allow copying or changes, so it can't be mixed.");
        return;
    }
    if (mPickBase)
    {
        // A new base: put your shape back, then wear the other one.
        mPickBase = false;
        if (shape.item == mBaseItem) return;
        putBack(false);
        LLAppearanceMgr::instance().wearItemOnAvatar(shape.item, true, true);
        status("Wearing " + shape.name + " as your base\xE2\x80\xA6");
        return;
    }
    if (shape.item == mBaseItem)
    {
        status("That's the shape you wear. Choose another shape to borrow from.");
        return;
    }
    if (!usable(shape))
    {
        status(shape.name + " can't be given away, but your base can. Change to a no-transfer base first.");
        return;
    }
    loadDonor(shape.item);
}

void LLFloaterAeloShapeMixer::loadDonor(const LLUUID& itemId)
{
    const auto* item = gInventory.getItem(itemId);
    if (!item || !mixable(item) || (mBaseGives && !givable(item)) || !isAgentAvatarValid()) return;
    mPending = itemId;
    auto* pending = new Pending{getHandle(), itemId, mGeneration};
    LLWearableList::instance().getAsset(item->getAssetUUID(), item->getName(), gAgentAvatarp.get(), LLAssetType::AT_BODYPART,
        [](LLViewerWearable* wearable, void* data)
        {
            std::unique_ptr<Pending> waiting(static_cast<Pending*>(data));
            auto* self = dynamic_cast<LLFloaterAeloShapeMixer*>(waiting->handle.get());
            if (self && self->mGeneration == waiting->generation && self->mPending == waiting->item)
                self->donorArrived(wearable, waiting->item);
        },
        pending);
}

void LLFloaterAeloShapeMixer::donorArrived(LLViewerWearable* wearable, const LLUUID& itemId)
{
    mPending.setNull();
    if (!wearable || wearable->getType() != LLWearableType::WT_SHAPE)
    {
        status("That shape didn't load. Try choosing it again.");
        return;
    }
    if (wearable == mWearable)
    {
        status("That's the same shape you wear. Choose another shape to borrow from.");
        return;
    }
    mDonor.clear();
    for (const auto& [id, weight] : mBase)
        if (wearable->getVisualParam(id)) mDonor[id] = wearable->getVisualParamWeight(id);
    mDonorItem = itemId;
    const auto* item = gInventory.getItem(itemId);
    mDonorName = item ? item->getName() : wearable->getName();
    auto* name = getChild<LLLineEditor>("shape_name");
    if (!name->hasFocus()) name->setText(mBaseName + " + " + mDonorName);
    // A first choice: borrow the head, the most common mix.
    if (std::none_of(mChoice.on.begin(), mChoice.on.end(), [](bool on) { return on; })) setMode(Mode::Head);
    else apply();
}

bool LLFloaterAeloShapeMixer::ready() const
{
    return mWearable && mBaseAllowed && !mDonor.empty() && isAgentAvatarValid() && !mSaving;
}

F32 LLFloaterAeloShapeMixer::mixed(S32 param, bool after) const
{
    const auto base = mBase.find(param);
    if (base == mBase.end()) return 0.f;
    const auto part = mParts.find(param);
    const auto donor = mDonor.find(param);
    if (!after || part == mParts.end() || part->second == Part::None || donor == mDonor.end() ||
        !mChoice.on[size_t(part->second)])
        return base->second;
    const F32 t = llclamp(mChoice.blend[size_t(part->second)], 0.f, 1.f);
    return base->second + (donor->second - base->second) * t;
}

void LLFloaterAeloShapeMixer::apply()
{
    if (!ready()) return;
    for (const auto& [id, weight] : mBase) mWearable->setVisualParamWeight(id, mixed(id, !mBefore));
    mWearable->writeToAvatar(gAgentAvatarp);
    gAgentAvatarp->updateVisualParams();
    mChanged = true;
}

void LLFloaterAeloShapeMixer::putBack(bool show)
{
    if (!mChanged || !mWearable) return;
    for (const auto& [id, weight] : mBase) mWearable->setVisualParamWeight(id, weight);
    if (isAgentAvatarValid() && gAgentWearables.getViewerWearable(LLWearableType::WT_SHAPE, 0) == mWearable)
    {
        mWearable->writeToAvatar(gAgentAvatarp);
        gAgentAvatarp->updateVisualParams();
    }
    mChanged = false;
    if (show) status("Your shape is back as it was.");
}

void LLFloaterAeloShapeMixer::remember()
{
    mHistory.push_back(mChoice);
    if (mHistory.size() > size_t(historyLimit)) mHistory.erase(mHistory.begin());
}

void LLFloaterAeloShapeMixer::undo()
{
    if (mHistory.empty()) return;
    mChoice = mHistory.back();
    mHistory.pop_back();
    apply();
}

void LLFloaterAeloShapeMixer::setMode(Mode mode)
{
    remember();
    mChoice.mode = mode;
    if (mode != Mode::Custom)
    {
        mChoice.on.fill(false);
        const auto turnOn = [this](Part part)
        {
            mChoice.on[size_t(part)] = true;
            if (mChoice.blend[size_t(part)] <= 0.f) mChoice.blend[size_t(part)] = 1.f;
        };
        if (mode == Mode::Head) for (const Part part : faceParts) turnOn(part);
        else for (const Part part : bodyParts) turnOn(part);
    }
    mBlendScroll = 0;
    apply();
}

void LLFloaterAeloShapeMixer::toggle(Part part)
{
    remember();
    mChoice.mode = Mode::Custom;
    auto& on = mChoice.on[size_t(part)];
    on = !on;
    if (on && mChoice.blend[size_t(part)] <= 0.f) mChoice.blend[size_t(part)] = 1.f;
    apply();
}

void LLFloaterAeloShapeMixer::save()
{
    if (!ready() || gAgent.getID() != mAccount || !gAgent.getRegion()) return;
    if (std::none_of(mChoice.on.begin(), mChoice.on.end(), [](bool on) { return on; }))
    {
        status("Pick at least one part to borrow first.");
        return;
    }
    std::string name = getChild<LLLineEditor>("shape_name")->getText();
    LLStringUtil::trim(name);
    if (name.empty()) name = mBaseName + " + " + mDonorName;
    if (name.size() > 63) name = utf8str_truncate(name, 63);
    const auto* base = gInventory.getItem(mBaseItem);
    if (!mixable(base) || gAgentWearables.getViewerWearable(LLWearableType::WT_SHAPE, 0) != mWearable)
    {
        status("Your base shape changed. Nothing was saved.");
        return;
    }
    // As the official viewer's Save As does: a copy of your base's item, with
    // the new sliders in it. Its creator and permissions stay what they were.
    mBefore = false;
    apply();
    auto* wearable = LLWearableList::instance().createCopy(mWearable, name);
    if (!wearable)
    {
        status("Couldn't prepare the new shape. Nothing was changed.");
        return;
    }
    mSaving = true;
    mSavingAt = LLFrameTimer::getElapsedSeconds();
    const LLUUID folder = base->getParentUUID();
    const auto handle = getHandle();
    const LLUUID account = mAccount;
    LLPointer<LLInventoryCallback> done = new LLBoostFuncInventoryCallback([handle, account, name, wearable](const LLUUID& id)
    {
        if (gAgent.getID() != account) return;
        // First the sliders, even when the window has been closed meanwhile.
        auto* item = gInventory.getItem(id);
        if (item && item->isFinished())
        {
            wearable->setItemID(id);
            item->setAssetUUID(wearable->getAssetID());
            item->setTransactionID(wearable->getTransactionID());
            gInventory.addChangedMask(LLInventoryObserver::INTERNAL, id);
            item->updateServer(false);
            gInventory.notifyObservers();
        }
        auto* self = dynamic_cast<LLFloaterAeloShapeMixer*>(handle.get());
        if (!self) return;
        self->mSaving = false;
        if (!item || !item->isFinished())
        {
            self->status("Saving didn't work. Your shapes are unchanged; try again.");
            return;
        }
        // Your original keeps its own sliders; the new shape goes on in its place.
        if (self->mWearable)
            for (const auto& [param, weight] : self->mBase) self->mWearable->setVisualParamWeight(param, weight);
        self->mChanged = false;
        self->mHistory.clear();
        self->mChoice.on.fill(false);
        LLAppearanceMgr::instance().wearItemOnAvatar(id, true, true);
        self->status("Saved \xE2\x80\x9C" + name + "\xE2\x80\x9D and put it on. Your original shapes are unchanged.");
    });
    status("Saving your new shape\xE2\x80\xA6");
    copy_inventory_item(account, base->getPermissions().getOwner(), base->getUUID(), folder, name, done);
}

void LLFloaterAeloShapeMixer::button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click,
    bool enabled, bool on)
{
    const auto c = AeloRPDraw::colors();
    const bool over = enabled && box.pointInRect(mMouseX, mMouseY);
    LLColor4 ink = enabled ? c.text : c.muted;
    if (primary)
    {
        const LLColor4 face = enabled ? (over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent) : c.accent % .35f;
        AurexaProfileDraw::rounded(box, 12.f, face, face);
        ink = onAccent(c);
    }
    else
    {
        const LLColor4 edge = on ? c.accent : c.text % (over ? .3f : .16f);
        AurexaProfileDraw::rounded(box, 12.f, edge, edge);
        LLRect hole = box;
        hole.stretch(-1);
        LLColor4 inside = over ? AurexaProfileDraw::mix(c.surface, c.text, .06f) : c.surface;
        if (on) inside = AurexaProfileDraw::mix(c.surface, c.accent, .18f);
        AurexaProfileDraw::rounded(hole, 11.f, inside, inside);
    }
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), ink, true, box.getWidth() - 16, 1);
    if (enabled && click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloShapeMixer::chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const bool over = box.pointInRect(mMouseX, mMouseY);
    const F32 radius = F32(box.getHeight()) * .5f;
    const LLColor4 edge = on ? c.accent : c.text % (over ? .3f : .16f);
    AurexaProfileDraw::rounded(box, radius, edge, edge);
    LLRect hole = box;
    hole.stretch(-1);
    const LLColor4 inside = on ? AurexaProfileDraw::mix(c.surface, c.accent, .2f) :
                                 over ? AurexaProfileDraw::mix(c.surface, c.text, .06f) : c.surface;
    AurexaProfileDraw::rounded(hole, radius - 1.f, inside, inside);
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), on ? c.text : c.muted, on, box.getWidth() - 12, 1);
    if (click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloShapeMixer::draw()
{
    if (isMinimized())
    {
        LLFloater::draw();
        return;
    }
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mMouseX = mx;
    mMouseY = my;
    mHits.clear();
    mTracks.clear();

    // You changed shape (a new base, or the saved mix went on): start from it.
    if (gAgentWearables.getWearableItemID(LLWearableType::WT_SHAPE, 0) != mBaseItem ||
        gAgentWearables.getViewerWearable(LLWearableType::WT_SHAPE, 0) != mWearable)
    {
        putBack(false);
        captureBase();
    }
    if (now - mShapesAt > 10.) findShapes();
    if (mSaving && now - mSavingAt > 40.)
    {
        mSaving = false;
        status("Second Life didn't answer. Look in your Body Parts before saving again.");
    }

    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face = c.surface, rim = c.rim;
        face.mV[VALPHA] = .99f;
        rim.mV[VALPHA] = 1.f;
        AurexaProfileDraw::rounded(getLocalRect(), 16.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 15.f, face, face);
    }
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - pad - 44, H - 14, W - pad, H - 58);
        if (close->getRect() != box) close->setShape(box);
    }
    auto* name = getChild<LLLineEditor>("shape_name");
    const LLRect nameBox(rightLeft, H - 550, W - pad, H - 590);
    if (name->getRect() != nameBox) name->setShape(nameBox);
    name->setEnabled(ready());
    LLFloater::draw();

    AeloRPDraw::text("Shape Mixer", pad, H - 28, c.text, true, 300, 0, false);
    AeloRPDraw::text("Borrow parts of another shape. The mix keeps your base's creator and permissions.", pad, H - 50, c.muted, false,
        W - 2 * pad - 80);

    drawSteps(LLRect(pad, H - header - 12, pad + leftWidth, pad));
    drawFigure(LLRect(middleLeft, H - header - 12, middleLeft + middleWidth, pad));
    drawBlends(LLRect(rightLeft, H - header - 12, W - pad, pad));

    if (!mStatus.empty() && now - mStatusAt < 6.)
    {
        const F32 fade = F32(llclamp((6. - (now - mStatusAt)) / .5, 0., 1.));
        AeloRPDraw::text(mStatus, rightLeft, pad + 6, c.muted % fade, false, W - pad - rightLeft);
    }
    else if (mPending.notNull())
        AeloRPDraw::text("Reading that shape\xE2\x80\xA6", rightLeft, pad + 6, c.muted, false, W - pad - rightLeft);
}

void LLFloaterAeloShapeMixer::drawSteps(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const S32 L = area.mLeft, R = area.mRight, top = area.mTop;
    AeloRPDraw::text("1 \xC2\xB7 YOUR BASE", L, top - 8, c.muted, true, leftWidth);
    const LLRect card(L, top - 20, R, top - 84);
    const LLColor4 soft = AurexaProfileDraw::mix(c.surface, c.text, .05f);
    AurexaProfileDraw::rounded(card, 14.f, mPickBase ? c.accent : soft, mPickBase ? c.accent : soft);
    if (mPickBase)
    {
        LLRect hole = card;
        hole.stretch(-1);
        AurexaProfileDraw::rounded(hole, 13.f, soft, soft);
    }
    const S32 nameWidth = card.getWidth() - 28 - 92;
    AeloRPDraw::text(mWearable ? mBaseName : std::string("No shape worn"), L + 14, card.getCenterY() + 10, c.text, true, nameWidth);
    AeloRPDraw::text(!mWearable ? std::string("Wear a shape to start.")
                     : mBaseAllowed ? std::string("The shape you wear now")
                                    : std::string("Can't be copied or changed. Pick another base."),
        L + 14, card.getCenterY() - 12, mBaseAllowed ? c.muted : c.warn, false, nameWidth);
    button(LLRect(R - 92, card.getCenterY() + 18, R - 12, card.getCenterY() - 18), mPickBase ? "Cancel" : "Change", false,
        [this] { mPickBase = !mPickBase; mListScroll = 0; }, true, mPickBase);

    AeloRPDraw::text(mPickBase ? "PICK A NEW BASE" : "2 \xC2\xB7 BORROW FROM", L, top - 110, mPickBase ? c.accent : c.muted, true,
        leftWidth);
    const LLRect list(L, top - 122, R, area.mBottom + 36);
    mListLeft = L;
    const S32 visible = llmax(1, list.getHeight() / rowHeight);
    const S32 count = S32(mShapes.size());
    mListScroll = llclamp(mListScroll, 0, llmax(0, count - visible));
    if (mShapes.empty())
        AeloRPDraw::text("No shapes found in your inventory.", L + 10, list.mTop - 20, c.muted, false, leftWidth - 20);
    {
        LLLocalClipRect clip(list);
        for (S32 i = 0; i < visible + 1 && mListScroll + i < count; ++i)
        {
            const Shape& shape = mShapes[size_t(mListScroll + i)];
            const LLRect row(L, list.mTop - i * rowHeight, R, list.mTop - (i + 1) * rowHeight + 2);
            const bool picked = mPickBase ? shape.item == mBaseItem : shape.item == mDonorItem || shape.item == mPending;
            const bool over = row.pointInRect(mMouseX, mMouseY) && list.pointInRect(mMouseX, mMouseY);
            if (picked)
            {
                AurexaProfileDraw::rounded(row, 10.f, c.accent, c.accent);
                LLRect hole = row;
                hole.stretch(-1);
                const auto fill = AurexaProfileDraw::mix(c.surface, c.accent, .18f);
                AurexaProfileDraw::rounded(hole, 9.f, fill, fill);
            }
            else if (over) AurexaProfileDraw::rounded(row, 10.f, c.text % .06f, c.text % .06f);
            const bool open = usable(shape);
            const LLColor4 ink = open ? c.text : c.muted;
            if (open)
                AurexaProfileDraw::ellipse(LLRect(L + 13, row.getCenterY() + 4, L + 21, row.getCenterY() - 4),
                    shape.item == mBaseItem ? c.good : c.accent);
            else AeloRPDraw::icon(lockIcon, LLRect(L + 9, row.getCenterY() + 8, L + 25, row.getCenterY() - 8), c.muted, 1.6f);
            std::string label = shape.name;
            if (shape.item == mBaseItem) label += "  \xC2\xB7 wearing";
            AeloRPDraw::text(label, L + 34, row.getCenterY(), ink, picked, leftWidth - 44);
            if (list.pointInRect(row.getCenterX(), row.getCenterY()))
                mHits.push_back({row, [this, shape] { choose(shape); }});
        }
    }
    AeloRPDraw::text("Only shapes you can copy and change can be mixed.", L, area.mBottom + 14, c.muted, false, leftWidth);
}

void LLFloaterAeloShapeMixer::drawFigure(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const S32 L = area.mLeft, top = area.mTop;
    AeloRPDraw::text("3 \xC2\xB7 WHAT TO BORROW", L, top - 8, c.muted, true, middleWidth);
    const bool live = !mDonor.empty() && mBaseAllowed;
    S32 x = L;
    for (const auto& [mode, label] : std::array<std::pair<Mode, const char*>, 3>{
             {{Mode::Head, "Head only"}, {Mode::Body, "Body only"}, {Mode::Custom, "Custom parts"}}})
    {
        const S32 w = AeloRPDraw::textWidth(label, true) + 28;
        chip(LLRect(x, top - 20, x + w, top - 52), label, live && mChoice.mode == mode,
            live ? std::function<void()>([this, mode = mode] { setMode(mode); }) : std::function<void()>());
        x += w + 8;
    }
    // The small face parts and proportions, as chips.
    x = L;
    S32 y = top - 60;
    for (const Part part : chipParts)
    {
        const S32 w = AeloRPDraw::textWidth(partName(part), false) + 26;
        if (x + w > L + middleWidth + 10)
        {
            x = L;
            y -= 34;
        }
        chip(LLRect(x, y, x + w, y - 28), partName(part), live && mChoice.on[size_t(part)],
            live ? std::function<void()>([this, part] { toggle(part); }) : std::function<void()>());
        x += w + 6;
    }

    // The figure, with the height ruler beside it.
    const S32 figureTop = y - 44, figureBottom = area.mBottom + 22;
    const F32 scale = llmin(F32(middleWidth - 70) / 100.f, F32(figureTop - figureBottom) / 190.f);
    const F32 ox = F32(L) + (F32(middleWidth) - 100.f * scale) * .5f + 14.f;
    const auto at = [&](S32 ux, S32 uy) { return LLVector2(ox + F32(ux) * scale, F32(figureTop) - F32(uy) * scale); };
    const bool faceOn = std::any_of(std::begin(faceParts), std::end(faceParts), [&](Part p) { return mChoice.on[size_t(p)]; });
    for (const Zone& zone : zones)
    {
        const LLVector2 a = at(zone.x0, zone.y0), b = at(zone.x1, zone.y1);
        const LLRect box(ll_round(a.mV[VX]), ll_round(a.mV[VY]), ll_round(b.mV[VX]), ll_round(b.mV[VY]));
        const bool on = live && (zone.part == Part::Head ? faceOn : mChoice.on[size_t(zone.part)]);
        const bool over = live && box.pointInRect(mMouseX, mMouseY);
        const F32 radius = zone.round ? F32(llmin(box.getWidth(), box.getHeight())) * .45f : 6.f;
        if (on)
        {
            AurexaProfileDraw::rounded(box, radius, c.accent, c.accent);
            LLRect hole = box;
            hole.stretch(-2);
            const auto fill = AurexaProfileDraw::mix(c.surface, c.accent, over ? .7f : .55f);
            AurexaProfileDraw::rounded(hole, llmax(0.f, radius - 2.f), fill, fill);
        }
        else
        {
            const LLColor4 fill = c.text % (over ? .22f : .12f);
            AurexaProfileDraw::rounded(box, radius, fill, fill);
        }
        if (!live) continue;
        if (zone.part == Part::Head)
            mHits.push_back({box, [this, faceOn]
            {
                // The head stands for every face part at once.
                remember();
                mChoice.mode = Mode::Custom;
                for (const Part p : faceParts)
                {
                    mChoice.on[size_t(p)] = !faceOn;
                    if (!faceOn && mChoice.blend[size_t(p)] <= 0.f) mChoice.blend[size_t(p)] = 1.f;
                }
                apply();
            }});
        else mHits.push_back({box, [this, part = zone.part] { toggle(part); }});
    }
    {
        const LLVector2 a = at(5, 5), b = at(5, 187);
        const S32 rx = ll_round(a.mV[VX]) - 30;
        const bool on = live && mChoice.on[size_t(Part::Height)];
        const LLRect ruler(rx, ll_round(a.mV[VY]), rx + 4, ll_round(b.mV[VY]));
        const LLRect hit(rx - 14, ruler.mTop, rx + 18, ruler.mBottom);
        const bool over = live && hit.pointInRect(mMouseX, mMouseY);
        const LLColor4 ink = on ? c.accent : c.text % (over ? .4f : .2f);
        AurexaProfileDraw::rounded(ruler, 2.f, ink, ink);
        for (S32 i = 0; i <= 6; ++i)
        {
            const S32 ty = ruler.mTop - (ruler.getHeight() * i) / 6;
            gl_rect_2d(rx - 5, ty + 1, rx, ty - 1, ink);
        }
        AeloRPDraw::text("HEIGHT", rx + 2, ruler.mBottom - 12, on ? c.accent : c.muted, true, 80, 1);
        if (live) mHits.push_back({hit, [this] { toggle(Part::Height); }});
    }
    if (!live)
    {
        const std::string hint = !mBaseAllowed ? "Choose a base you can copy and change" : "Choose a shape to borrow from";
        const S32 w = AeloRPDraw::textWidth(hint, false) + 32;
        const S32 cx = L + middleWidth / 2, cy = (figureTop + figureBottom) / 2;
        const LLRect toast(cx - w / 2, cy + 18, cx + w / 2, cy - 18);
        AurexaProfileDraw::rounded(toast, 18.f, LLColor4(0.f, 0.f, 0.f, .7f), LLColor4(0.f, 0.f, 0.f, .7f));
        AeloRPDraw::text(hint, cx, cy, LLColor4::white, false, w - 16, 1);
    }
}

void LLFloaterAeloShapeMixer::drawBlends(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const S32 L = area.mLeft, R = area.mRight, top = area.mTop;
    AeloRPDraw::text("4 \xC2\xB7 BLEND", L, top - 8, c.muted, true, R - L);
    const LLRect list(L, top - 22, R, top - 368);
    mBlendLeft = L;
    std::vector<Part> picked;
    for (S32 i = 0; i < partCount; ++i)
        if (mChoice.on[size_t(i)]) picked.push_back(Part(i));
    const S32 visible = llmax(1, list.getHeight() / blendHeight);
    mBlendScroll = llclamp(mBlendScroll, 0, llmax(0, S32(picked.size()) - visible));
    if (mDonor.empty() || picked.empty())
        AeloRPDraw::text(mDonor.empty() ? "Choose a shape to borrow from." : "Pick parts on the figure to blend them.", L,
            list.mTop - 16, c.muted, false, R - L);
    {
        LLLocalClipRect clip(list);
        for (S32 i = 0; i < visible + 1 && mBlendScroll + i < S32(picked.size()); ++i)
        {
            const Part part = picked[size_t(mBlendScroll + i)];
            const F32 value = llclamp(mChoice.blend[size_t(part)], 0.f, 1.f);
            const S32 rowTop = list.mTop - i * blendHeight;
            AeloRPDraw::text(partName(part), L, rowTop - 10, c.text, true, R - L - 60);
            AeloRPDraw::text(std::to_string(ll_round(value * 100.f)) + "%", R, rowTop - 10, c.muted, false, 60, 2);
            const LLRect track(L, rowTop - 26, R, rowTop - 32);
            AurexaProfileDraw::rounded(track, 3.f, c.text % .16f, c.text % .16f);
            const S32 knob = L + 10 + ll_round(value * F32(R - L - 20));
            AurexaProfileDraw::rounded(LLRect(L, track.mTop, knob, track.mBottom), 3.f, c.accent, c.accent);
            const bool held = mDragging == S32(part);
            const S32 size = held ? 12 : 10;
            AurexaProfileDraw::ellipse(LLRect(knob - size - 3, track.getCenterY() + size + 3, knob + size + 3, track.getCenterY() - size - 3),
                c.surface);
            AurexaProfileDraw::ellipse(LLRect(knob - size, track.getCenterY() + size, knob + size, track.getCenterY() - size), c.accent);
            if (rowTop - 32 > list.mBottom) mTracks.push_back({LLRect(L, track.mTop + 14, R, track.mBottom - 14), S32(part)});
        }
    }

    // Before and after, undo, then save.
    const S32 rowY = top - 386;
    const S32 third = (R - L - 16) / 3;
    const bool live = ready();
    button(LLRect(L, rowY, L + third, rowY - 44), "Before", false, [this] { mBefore = true; apply(); }, live, live && mBefore);
    button(LLRect(L + third + 8, rowY, L + 2 * third + 8, rowY - 44), "After", false, [this] { mBefore = false; apply(); }, live,
        live && !mBefore);
    {
        const LLRect box(R - third, rowY, R, rowY - 44);
        button(box, "   Undo", false, [this] { undo(); }, live && !mHistory.empty());
        const S32 tx = box.getCenterX() - AeloRPDraw::textWidth("Undo", true) / 2 - 12;
        AeloRPDraw::icon(undoIcon, LLRect(tx - 8, box.getCenterY() + 8, tx + 8, box.getCenterY() - 8),
            live && !mHistory.empty() ? c.text : c.muted, 2.f);
    }
    AeloRPDraw::text("5 \xC2\xB7 SAVE", L, top - 456, c.muted, true, R - L);
    const S32 saveY = top - 518;
    button(LLRect(L, saveY, L + (R - L) * 3 / 5 - 4, saveY - 44), mSaving ? "Saving\xE2\x80\xA6" : "Save as new shape", true,
        [this] { save(); }, live && std::any_of(mChoice.on.begin(), mChoice.on.end(), [](bool on) { return on; }));
    button(LLRect(L + (R - L) * 3 / 5 + 4, saveY, R, saveY - 44), "Put back", false, [this]
    {
        putBack(true);
        remember();
        mChoice.on.fill(false);
    }, mChanged && !mSaving);
}

bool LLFloaterAeloShapeMixer::handleMouseDown(S32 x, S32 y, MASK mask)
{
    for (const auto& [track, part] : mTracks)
        if (track.pointInRect(x, y) && ready())
        {
            remember();
            mDragging = part;
            gFocusMgr.setMouseCapture(this);
            handleHover(x, y, mask);
            return true;
        }
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            click();
            return true;
        }
    return LLFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloShapeMixer::handleHover(S32 x, S32 y, MASK mask)
{
    if (mDragging >= 0 && hasMouseCapture())
    {
        const auto found = std::find_if(mTracks.begin(), mTracks.end(), [this](const auto& t) { return t.second == mDragging; });
        if (found != mTracks.end())
        {
            const LLRect& track = found->first;
            const F32 value = llclamp(F32(x - track.mLeft - 10) / F32(llmax(1, track.getWidth() - 20)), 0.f, 1.f);
            // Whole percents, so the label and the shape agree.
            mChoice.blend[size_t(mDragging)] = F32(ll_round(value * 100.f)) / 100.f;
            mBefore = false;
            apply();
        }
        return true;
    }
    return LLFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloShapeMixer::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (mDragging >= 0)
    {
        mDragging = -1;
        if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    return LLFloater::handleMouseUp(x, y, mask);
}

bool LLFloaterAeloShapeMixer::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (x >= mBlendLeft) mBlendScroll += clicks;
    else if (x >= mListLeft && x < middleLeft) mListScroll += clicks;
    else return LLFloater::handleScrollWheel(x, y, clicks);
    return true;
}

bool LLFloaterAeloShapeMixer::handleKeyHere(KEY key, MASK mask)
{
    if (key == 'Z' && (mask & MASK_CONTROL))
    {
        undo();
        return true;
    }
    return LLFloater::handleKeyHere(key, mask);
}
