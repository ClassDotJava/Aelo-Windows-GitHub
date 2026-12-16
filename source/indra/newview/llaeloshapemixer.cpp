/** Aelo Shape Mixer. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloshapemixer.h"

#include "llagent.h"
#include "llagentwearables.h"
#include "llappearancemgr.h"
#include "llaelobodyart.h"
#include "llaelowindowart.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "llinventoryobserver.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "llui.h"
#include "llviewerinventory.h"
#include "llviewervisualparam.h"
#include "llviewerwearable.h"
#include "llvoavatarself.h"
#include "llwearablelist.h"
#include "llwindow.h"
#include <algorithm>
#include <memory>

using namespace AeloWindowArt;

namespace
{
// Three cards under a title: your shapes, the figure, and your mix.
constexpr S32 pad = 16, header = 78, rowHeight = 46, blendHeight = 52, historyLimit = 50, saveHeight = 162;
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
    {Part::Head, 39, 4, 61, 31, true},       {Part::Neck, 43, 31, 57, 38, false},    {Part::Shoulders, 31, 38, 69, 47, true},
    {Part::Chest, 33, 47, 67, 61, false},    {Part::Torso, 35, 61, 65, 73, false},   {Part::Waist, 35, 73, 65, 83, false},
    {Part::Hips, 31, 83, 69, 102, true},     {Part::Arms, 17, 42, 33, 96, true},     {Part::Arms, 67, 42, 83, 96, true},
    {Part::Hands, 15, 96, 27, 113, true},    {Part::Hands, 73, 96, 85, 113, true},   {Part::Legs, 31, 102, 50, 174, true},
    {Part::Legs, 50, 102, 69, 174, true},    {Part::Feet, 31, 174, 50, 189, true},   {Part::Feet, 50, 174, 69, 189, true}};

constexpr Part faceParts[] = {Part::Eyes, Part::Nose, Part::Mouth, Part::Jaw, Part::Ears, Part::Head};
constexpr Part bodyParts[] = {Part::Torso, Part::Shoulders, Part::Chest, Part::Waist, Part::Hips,
                              Part::Arms, Part::Hands, Part::Legs, Part::Feet};
// Beside the head, as buttons: too small to pick on the figure.
constexpr Part leftFace[] = {Part::Eyes, Part::Nose, Part::Mouth};
constexpr Part rightFace[] = {Part::Ears, Part::Jaw, Part::Head};

// Each of the figure's areas (AeloBody::Figure::glow, in order) as a part.
constexpr Part figureParts[] = {Part::Head, Part::Neck, Part::Shoulders, Part::Chest, Part::Torso, Part::Waist,
                                Part::Hips, Part::Arms, Part::Hands, Part::Legs, Part::Feet};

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

// Only watch while the window is open. Inventory notifications can arrive in
// bursts during login, so let draw() coalesce them before walking the tree.
struct ShapeWatch final : LLInventoryObserver
{
    explicit ShapeWatch(bool& flag) : dirty(flag) { gInventory.addObserver(this); }
    ~ShapeWatch() override { gInventory.removeObserver(this); }
    void changed(U32 mask) override
    {
        if (mask & (LABEL | INTERNAL | ADD | REMOVE | STRUCTURE | REBUILD)) dirty = true;
    }
    bool& dirty;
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
        if (self->mShapesDirty) self->findShapes();
        self->mPickBase = false;
        const auto found = std::find_if(self->mShapes.begin(), self->mShapes.end(), [&](const Shape& s) { return s.item == item; });
        if (found != self->mShapes.end()) self->choose(*found);
    }
}

bool LLFloaterAeloShapeMixer::postBuild()
{
    getChild<LLLineEditor>("shape_name")->setLabel(std::string("Name your new shape"));
    getChild<LLLineEditor>("shape_search")->setKeystrokeCallback(
        [](LLLineEditor*, void* data) { static_cast<LLFloaterAeloShapeMixer*>(data)->mListScroll = 0; }, this);
    return true;
}

void LLFloaterAeloShapeMixer::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    // Raising an existing mixer must never recapture its preview as the base.
    if (mWatch && mAccount == gAgent.getID())
    {
        if (mBaseItem != gAgentWearables.getWearableItemID(LLWearableType::WT_SHAPE, 0) ||
            mWearable != gAgentWearables.getViewerWearable(LLWearableType::WT_SHAPE, 0))
        {
            putBack(false);
            captureBase();
        }
        return;
    }
    mAccount = gAgent.getID();
    mWatch = std::make_shared<ShapeWatch>(mShapesDirty);
    captureBase();
    findShapes();
}

void LLFloaterAeloShapeMixer::clearMix()
{
    ++mGeneration;
    mPending.setNull();
    mDonor.clear();
    mDonorItem.setNull();
    mDonorAsset.setNull();
    mDonorName.clear();
    mHistory.clear();
    mChoice = Choice();
    mBefore = mPickBase = mSaving = mChanged = false;
    mBlendScroll = 0;
    mReveal = Part::None;
    mBlendShown.snap(0.f);
    mTracks.clear();
    mHits.clear();
    if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    mDragging = -1;
    getChild<LLLineEditor>("shape_name")->setText(std::string());
}

void LLFloaterAeloShapeMixer::onClose(bool app_quitting)
{
    if (!app_quitting) putBack(false);
    clearMix();
    mWearable = nullptr;
    mWatch.reset();
    mStatus.clear();
    mListScroll = 0;
    mListShown.snap(0.f);
    getChild<LLLineEditor>("shape_search")->setText(std::string());
    LLAeloScrollFloater::onClose(app_quitting);
}

void LLFloaterAeloShapeMixer::status(const std::string& text)
{
    mStatus = text;
    mStatusAt = LLFrameTimer::getElapsedSeconds();
}

void LLFloaterAeloShapeMixer::findShapes()
{
    mShapesDirty = false;
    mFilterDirty = true;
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
    // The worn wearable may have arrived before its inventory record.
    const auto* base = gInventory.getItem(mBaseItem);
    mBaseAllowed = mWearable && mixable(base);
    mBaseGives = givable(base);
    if (base) mBaseName = base->getName();
    if (mDonorItem.notNull() && !mSaving)
    {
        const auto* donor = gInventory.getItem(mDonorItem);
        if (!mBaseAllowed || !mixable(donor) || donor->getAssetUUID() != mDonorAsset || (mBaseGives && !givable(donor)))
        {
            putBack(false);
            clearMix();
            status("One of the shapes changed. Choose a shape again.");
        }
    }
}

void LLFloaterAeloShapeMixer::captureBase()
{
    clearMix();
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
}

// The mix keeps your base's creator and permissions. So a shape that may not
// be given away can only go into a base that may not be given away either.
bool LLFloaterAeloShapeMixer::usable(const Shape& shape) const
{
    return shape.allowed && (mPickBase || shape.gives || !mBaseGives);
}

void LLFloaterAeloShapeMixer::choose(const Shape& shape)
{
    if (mSaving) return;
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
        clearMix();
        LLAppearanceMgr::instance().wearItemOnAvatar(shape.item, true, true);
        status("Wearing " + shape.name + " as your base\xE2\x80\xA6");
        return;
    }
    if (!mBaseAllowed)
    {
        status("Use Change to wear a shape you can copy and modify first.");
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
    mPendingAt = LLFrameTimer::getElapsedSeconds();
    mStatus.clear();
    auto* pending = new Pending{getHandle(), itemId, ++mGeneration};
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
    if (mAccount != gAgent.getID() || gAgentWearables.getViewerWearable(LLWearableType::WT_SHAPE, 0) != mWearable) return;
    const auto* item = gInventory.getItem(itemId);
    if (!wearable || wearable->getType() != LLWearableType::WT_SHAPE || !mixable(item) ||
        (mBaseGives && !givable(item)) || item->getAssetUUID() != wearable->getAssetID())
    {
        status("That shape didn't load. Try choosing it again.");
        return;
    }
    if (wearable == mWearable || itemId == mBaseItem)
    {
        status("That's the same shape you wear. Choose another shape to borrow from.");
        return;
    }
    mDonor.clear();
    for (const auto& [id, weight] : mBase)
        if (wearable->getVisualParam(id)) mDonor[id] = wearable->getVisualParamWeight(id);
    auto* name = getChild<LLLineEditor>("shape_name");
    const bool suggestName = name->getText().empty() || name->getText() == utf8str_truncate(mBaseName + " + " + mDonorName, 63);
    mDonorItem = itemId;
    mDonorAsset = item->getAssetUUID();
    mDonorName = item->getName();
    mStatus.clear();
    mBefore = false;
    if (suggestName) name->setText(utf8str_truncate(mBaseName + " + " + mDonorName, 63));
    // A first choice: borrow the head, the most common mix.
    if (std::none_of(mChoice.on.begin(), mChoice.on.end(), [](bool on) { return on; })) setMode(Mode::Head);
    else apply();
}

bool LLFloaterAeloShapeMixer::ready() const
{
    return mWearable && mBaseAllowed && !mDonor.empty() && isAgentAvatarValid() && !mSaving && mPending.isNull() &&
        gAgentWearables.getViewerWearable(LLWearableType::WT_SHAPE, 0) == mWearable &&
        gAgentWearables.getWearableItemID(LLWearableType::WT_SHAPE, 0) == mBaseItem;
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
    if (!ready() || mHistory.empty()) return;
    mBefore = false;
    mChoice = mHistory.back();
    mHistory.pop_back();
    apply();
}

void LLFloaterAeloShapeMixer::setMode(Mode mode)
{
    remember();
    mBefore = false;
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
    mReveal = Part::None;
    apply();
}

void LLFloaterAeloShapeMixer::toggle(Part part)
{
    remember();
    mBefore = false;
    mChoice.mode = Mode::Custom;
    auto& on = mChoice.on[size_t(part)];
    on = !on;
    if (on && mChoice.blend[size_t(part)] <= 0.f) mChoice.blend[size_t(part)] = 1.f;
    mReveal = on ? part : Part::None;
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
    const auto* donor = gInventory.getItem(mDonorItem);
    if (!mixable(base) || !mixable(donor) || donor->getAssetUUID() != mDonorAsset ||
        (givable(base) && !givable(donor)) || base->getAssetUUID() != mWearable->getAssetID())
    {
        status("One of the shapes changed. Nothing was saved.");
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
    const U32 generation = ++mGeneration;
    LLPointer<LLInventoryCallback> done = new LLBoostFuncInventoryCallback([handle, account, generation, name, wearable](const LLUUID& id)
    {
        if (gAgent.getID() != account) return;
        // First the sliders, even when the window has been closed meanwhile.
        auto* item = gInventory.getItem(id);
        const bool saved = item && item->isFinished();
        if (saved)
        {
            wearable->setItemID(id);
            item->setAssetUUID(wearable->getAssetID());
            item->setTransactionID(wearable->getTransactionID());
            gInventory.addChangedMask(LLInventoryObserver::INTERNAL, id);
            item->updateServer(false);
            gInventory.notifyObservers();
        }
        auto* self = dynamic_cast<LLFloaterAeloShapeMixer*>(handle.get());
        // Finish the inventory copy, but never change an outfit after a
        // timeout, a close/reopen, or a switch to another base.
        if (!self || self->mGeneration != generation || !self->mSaving) return;
        self->mSaving = false;
        if (!saved)
        {
            self->status("Couldn't save the mix. Your originals are unchanged.");
            return;
        }
        if (!self->ready()) return;
        self->putBack(false);
        self->clearMix();
        LLAppearanceMgr::instance().wearItemOnAvatar(id, true, true);
        self->status("Saved \xE2\x80\x9C" + name + "\xE2\x80\x9D and put it on. Your original shapes are unchanged.");
    });
    status("Saving your new shape\xE2\x80\xA6");
    copy_inventory_item(account, base->getPermissions().getOwner(), base->getUUID(), folder, name, done);
}

void LLFloaterAeloShapeMixer::toggleFace()
{
    // The head stands for every face part at once.
    const bool faceOn = std::any_of(std::begin(faceParts), std::end(faceParts), [this](Part p) { return mChoice.on[size_t(p)]; });
    remember();
    mBefore = false;
    mChoice.mode = Mode::Custom;
    for (const Part p : faceParts)
    {
        mChoice.on[size_t(p)] = !faceOn;
        if (!faceOn && mChoice.blend[size_t(p)] <= 0.f) mChoice.blend[size_t(p)] = 1.f;
    }
    if (!faceOn) mBlendScroll = 0;
    apply();
}

F32 LLFloaterAeloShapeMixer::heat(const std::string& key, bool on)
{
    if (mHeat.size() > 400) mHeat.clear();
    auto& spring = mHeat[key];
    AeloMotion::step(spring, on ? 1.f : 0.f);
    return AeloMotion::clamp01(spring.value);
}

bool LLFloaterAeloShapeMixer::over(const LLRect& box) const
{
    return mDragging < 0 && box.pointInRect(mMouseX, mMouseY);
}

S32 LLFloaterAeloShapeMixer::scrolled(S32& target, AeloMotion::Spring& shown, S32 content, const LLRect& view)
{
    const S32 most = llmax(0, content - view.getHeight());
    target = llclamp(target, 0, most);
    AeloMotion::step(shown, F32(target), AeloMotion::gentle);
    // A filter or a resize can take away entire pages in one frame.
    if (shown.value > F32(most)) shown.snap(F32(most));
    scrollBar(view, view.mRight + 6, most, target, AeloRPDraw::colors().text, &shown);
    return llclamp(ll_round(shown.value), 0, most);
}

void LLFloaterAeloShapeMixer::button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click,
    bool enabled, const char* icon)
{
    const auto c = AeloRPDraw::colors();
    const F32 warm = heat("button" + label, enabled && over(box));
    const F32 radius = llmin(13.f, F32(box.getHeight()) * .5f);
    LLColor4 ink = enabled ? c.text : c.muted % .7f;
    if (primary && enabled)
    {
        const LLColor4 face = AurexaProfileDraw::mix(c.accent, LLColor4::white, .14f * warm);
        AurexaProfileDraw::rounded(box, radius, AurexaProfileDraw::mix(face, LLColor4::white, .1f), face);
        ink = c.on;
    }
    else framed(box, radius, c.text % (enabled ? .13f + .16f * warm : .08f),
        AurexaProfileDraw::mix(c.surface, c.text, enabled ? (c.light ? .02f : .055f) + .05f * warm : .02f));
    const S32 mark = icon ? 23 : 0, wide = llmin(AeloRPDraw::textWidth(label, true), box.getWidth() - 16 - mark);
    const S32 x = box.getCenterX() - (mark + wide) / 2;
    if (icon) AeloRPDraw::icon(icon, LLRect(x, box.getCenterY() + 8, x + 16, box.getCenterY() - 8), ink, 1.9f);
    AeloRPDraw::text(label, x + mark, box.getCenterY(), ink, true, wide + 6);
    if (enabled && click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloShapeMixer::chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const F32 warm = heat("chip" + label, click && over(box)), lit = heat("chosen" + label, on);
    const F32 radius = F32(box.getHeight()) * .5f;
    framed(box, radius, AurexaProfileDraw::mix(c.text % (.14f + .18f * warm), c.accent, lit),
        AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.surface, c.text, .03f + .05f * warm), c.accent, lit * .3f));
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), on ? c.text : click ? AurexaProfileDraw::mix(c.muted, c.text, .4f) : c.muted % .7f,
        true, box.getWidth() - 10, 1);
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
    clearScrollBars();
    mTip.clear();

    // You changed shape (a new base, or the saved mix went on): start from it.
    if (gAgentWearables.getWearableItemID(LLWearableType::WT_SHAPE, 0) != mBaseItem ||
        gAgentWearables.getViewerWearable(LLWearableType::WT_SHAPE, 0) != mWearable)
    {
        putBack(false);
        captureBase();
    }
    if (mShapesDirty && now - mShapesAt > 2.) findShapes();
    if (mPending.notNull() && now - mPendingAt > 40.)
    {
        ++mGeneration;
        mPending.setNull();
        status("The shape took too long to load. Select it to try again.");
    }
    if (mSaving && now - mSavingAt > 40.)
    {
        ++mGeneration;
        mSaving = false;
        status("Second Life didn't answer. Look in your Body Parts before saving again.");
    }

    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face = c.surface, rim = c.rim;
        face.mV[VALPHA] = .99f;
        rim.mV[VALPHA] = 1.f;
        AurexaProfileDraw::rounded(getLocalRect(), 20.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 19.f, AurexaProfileDraw::mix(face, c.accent, c.light ? .02f : .035f), face);
    }
    const S32 side = llclamp(W * 27 / 100, 268, 330);
    const LLRect shapes(pad, H - header, pad + side, pad), mix(W - pad - side, H - header, W - pad, pad);
    const LLRect figure(shapes.mRight + 12, H - header, mix.mLeft - 12, pad);
    const LLColor4 plate = AurexaProfileDraw::mix(c.surface, c.text, c.light ? .02f : .035f);
    framed(shapes, 18.f, c.text % .1f, plate);
    framed(mix, 18.f, c.text % .1f, plate);
    AurexaProfileDraw::rounded(figure, 18.f, AurexaProfileDraw::mix(c.surface, c.accent, c.light ? .24f : .22f),
        AurexaProfileDraw::mix(c.surface, c.accent, c.light ? .06f : .05f));

    auto* close = findChild<LLButton>("llfloater_close_btn");
    if (close)
    {
        const LLRect box(W - 54, H - 18, W - 18, H - 54);
        if (close->getRect() != box) close->setShape(box);
    }
    auto* name = getChild<LLLineEditor>("shape_name");
    const LLRect nameBox(mix.mLeft + 14, mix.mBottom + saveHeight - 34, mix.mRight - 14, mix.mBottom + saveHeight - 72);
    if (name->getRect() != nameBox) name->setShape(nameBox);
    name->setEnabled(ready());
    auto* search = getChild<LLLineEditor>("shape_search");
    const LLRect searchBox(shapes.mLeft + 14, shapes.mTop - 152, shapes.mRight - 14, shapes.mTop - 186);
    if (search->getRect() != searchBox) search->setShape(searchBox);
    LLFloater::draw();

    headline("Shape Mixer", pad + 6, H - 30, c.text, 1.65f, 300);
    const bool talking = !mStatus.empty() && now - mStatusAt < 6.;
    AeloRPDraw::text(talking ? mStatus : "Keep your shape and borrow the parts you like from another one.",
        pad + 6, H - 55, talking ? c.text : c.muted, false, W - 200);
    if (close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::ellipse(b, c.text % .12f);
        AeloRPDraw::icon("close", square(b, 16), c.text, 2.f);
    }
    button(LLRect(W - 158, H - 18, W - 64, H - 54), "Undo", false, [this] { undo(); }, ready() && !mHistory.empty(), undoIcon);
    AeloRPDraw::icon("path:20,20 15.8,15.8|17.5,10.5 16.4,14.2 13,17 8,17 4.6,14.2 3.5,10.5 4.6,6.8 8,4 13,4 16.4,6.8 17.5,10.5",
        LLRect(searchBox.mLeft + 11, searchBox.getCenterY() + 8, searchBox.mLeft + 27, searchBox.getCenterY() - 8), c.muted, 1.9f);
    if (search->getText().empty() && !search->hasFocus())
        AeloRPDraw::text("Search your shapes", searchBox.mLeft + 35, searchBox.getCenterY(), c.muted, false, searchBox.getWidth() - 44);

    drawShapes(shapes);
    mHoveredSlider = Part::None;
    drawMix(mix);
    drawFigure(figure);

    if (!mTip.empty())
    {
        const S32 w = llmin(W - 16, AeloRPDraw::textWidth(mTip, false) + 20), x = llclamp(mMouseX - w / 2, 8, W - w - 8);
        const LLRect box(x, mMouseY + 44, x + w, mMouseY + 18);
        shadow(box, 9.f, .7f);
        const LLColor4 tone = AurexaProfileDraw::mix(c.surface, c.text, c.light ? .9f : .2f);
        AurexaProfileDraw::rounded(box, 9.f, tone, tone);
        AeloRPDraw::text(mTip, box.getCenterX(), box.getCenterY(), c.light ? c.surface : c.text, false, w - 8, 1);
    }
}

// Your base, and the shapes you can borrow from.
void LLFloaterAeloShapeMixer::drawShapes(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const S32 L = area.mLeft + 14, R = area.mRight - 14, top = area.mTop;
    AeloRPDraw::text("Your shape", L + 2, top - 22, c.text, true, 200, 0, false);
    const LLRect card(L, top - 38, R, top - 98);
    framed(card, 14.f, mPickBase ? c.accent : c.good % .4f, AurexaProfileDraw::mix(c.surface, mPickBase ? c.accent : c.good, .1f));
    const S32 nameWidth = card.getWidth() - 28 - 84;
    AeloRPDraw::text(mWearable ? mBaseName : std::string("No shape worn"), L + 14, card.getCenterY() + 10, c.text, true, nameWidth);
    AeloRPDraw::text(!mWearable ? std::string("Wear a shape to start")
                     : mBaseAllowed ? std::string("You're wearing it")
                                    : std::string("Locked by its creator"),
        L + 14, card.getCenterY() - 11, mBaseAllowed ? c.muted : c.warn, false, nameWidth);
    button(LLRect(R - 86, card.getCenterY() + 17, R - 12, card.getCenterY() - 17), mPickBase ? "Cancel" : "Change", false,
        [this] { mPickBase = !mPickBase; mListScroll = 0; }, !mSaving && mPending.isNull());

    AeloRPDraw::text(mPickBase ? "Choose a shape to wear" : "Borrow from", L + 2, top - 124, mPickBase ? c.accent : c.text, true, R - L, 0, false);
    const LLRect list(area.mLeft + 8, top - 194, area.mRight - 12, area.mBottom + 34);
    mListBox = list;
    std::string query = getChild<LLLineEditor>("shape_search")->getText();
    LLStringUtil::trim(query);
    LLStringUtil::toLower(query);
    if (mFilterDirty || query != mFilter)
    {
        if (query != mFilter)
        {
            mListScroll = 0;
            mListShown.snap(0.f);
        }
        mFilter = query;
        mFilterDirty = false;
        mMatches.clear();
        for (S32 i = 0; i < S32(mShapes.size()); ++i)
        {
            if (!query.empty())
            {
                std::string label = mShapes[size_t(i)].name;
                LLStringUtil::toLower(label);
                if (label.find(query) == std::string::npos) continue;
            }
            mMatches.push_back(i);
        }
    }
    const S32 offset = scrolled(mListScroll, mListShown, S32(mMatches.size()) * rowHeight, list);
    if (mMatches.empty())
        AeloRPDraw::text(query.empty() ? "No shapes found in your inventory." : "Nothing matches.", list.getCenterX(), list.mTop - 30, c.muted, false,
            list.getWidth() - 20, 1);
    {
        LLLocalClipRect clip(list);
        for (S32 i = offset / rowHeight; i < S32(mMatches.size()); ++i)
        {
            const Shape& shape = mShapes[size_t(mMatches[size_t(i)])];
            const S32 y = list.mTop - i * rowHeight + offset;
            const LLRect row(list.mLeft, y - 1, list.mRight, y - rowHeight + 1);
            if (row.mTop < list.mBottom) break;
            LLRect visible = row;
            visible.intersectWith(list);
            const bool mine = shape.item == mBaseItem, open = usable(shape);
            const bool pending = shape.item == mPending;
            const bool picked = mPickBase ? mine : mPending.notNull() ? pending : shape.item == mDonorItem;
            const bool hot = over(visible);
            const F32 warm = heat("shape" + shape.item.asString(), hot);
            if (picked) framed(row, 12.f, c.accent % .7f, AurexaProfileDraw::mix(c.surface, c.accent, .22f));
            else if (warm > .01f) AurexaProfileDraw::rounded(row, 12.f, c.text % (.07f * warm), c.text % (.07f * warm));
            const LLRect badge(row.mLeft + 10, row.getCenterY() + 16, row.mLeft + 34, row.getCenterY() - 16);
            if (open) AeloBody::badge(badge, picked || mine ? AeloBody::All : 0u, c.text % .3f, mine ? c.good : c.accent);
            else AeloRPDraw::icon(lockIcon, square(badge, 17), c.muted % .8f, 1.7f);
            const S32 x = row.mLeft + 44, w = row.mRight - x - 10;
            const std::string note = mine ? "You're wearing it" : !shape.allowed ? "Locked by its creator" : !open ? "Can't be given away" :
                pending ? "Loading shape..." : picked ? "Borrowing from it" : "";
            AeloRPDraw::text(shape.name, x, row.getCenterY() + (note.empty() ? 0 : 9), open ? c.text : c.muted, picked || open, w);
            if (!note.empty()) AeloRPDraw::text(note, x, row.getCenterY() - 9, mine ? c.good : picked ? c.accent : c.muted % .8f, false, w);
            if (hot && AeloRPDraw::textWidth(shape.name, picked || open) > w) mTip = shape.name;
            if (!mSaving && !pending && visible.getHeight() > 6) mHits.push_back({visible, [this, shape] { choose(shape); }});
        }
    }
    AeloRPDraw::text("Copy and modify rights required", area.getCenterX(), area.mBottom + 17, c.muted, false, area.getWidth() - 20, 1);
}

// The figure: press a part to borrow it. A part fills with color as far as it is blended.
void LLFloaterAeloShapeMixer::drawFigure(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const bool live = ready();
    const S32 cx = area.getCenterX();
    const auto when = [live](std::function<void()> click) { return live ? std::move(click) : std::function<void()>(); };

    // Head only, Body only or Custom parts, as one switch.
    const std::array<std::pair<Mode, const char*>, 3> modes{{{Mode::Head, "Head only"}, {Mode::Body, "Body only"}, {Mode::Custom, "Custom parts"}}};
    const S32 wide = llmin(330, area.getWidth() - 28), each = (wide - 8) / 3;
    const LLRect strip(cx - wide / 2, area.mTop - 14, cx - wide / 2 + wide, area.mTop - 50);
    AurexaProfileDraw::rounded(strip, 18.f, c.surface % .6f, c.surface % .6f);
    AeloMotion::step(mModeShown, F32(S32(mChoice.mode)));
    if (live)
    {
        const S32 x = strip.mLeft + 4 + ll_round(mModeShown.value * F32(each));
        AurexaProfileDraw::rounded(LLRect(x, strip.mTop - 4, x + each, strip.mBottom + 4), 14.f, c.accent, c.accent);
    }
    for (S32 i = 0; i < 3; ++i)
    {
        const LLRect box(strip.mLeft + 4 + i * each, strip.mTop - 4, strip.mLeft + 4 + (i + 1) * each, strip.mBottom + 4);
        const Mode mode = modes[size_t(i)].first;
        const bool on = live && mChoice.mode == mode;
        AeloRPDraw::text(modes[size_t(i)].second, box.getCenterX(), box.getCenterY(), on ? c.on : live ? c.text : c.muted, true, each - 6, 1);
        if (live) mHits.push_back({box, [this, mode] { setMode(mode); }});
    }

    // Leave room for both sets of chips and the ruler, even on a tall, narrow window.
    const S32 available = area.getHeight() - 130;
    const S32 height = llmin(available, (area.getWidth() - 24) * 186 / 140);
    const S32 inset = (available - height) / 2;
    const LLRect body(area.mLeft + 10, area.mTop - 66 - inset, area.mRight - 10, area.mBottom + 64 + inset);
    const F32 k = AeloBody::Figure::scaleFor(body);
    const S32 cy = body.getCenterY();
    const auto X = [&](F32 x) { return cx + ll_round((x - 50.f) * k); };
    const auto Y = [&](F32 y) { return cy - ll_round((y - 96.f) * k); };
    // A soft light behind, and the floor.
    for (S32 i = 5; i >= 1; --i)
    {
        const S32 w = ll_round(F32(i) * 13.f * k), h = llmin(ll_round(F32(i) * 21.f * k), area.getHeight() / 2 - 12);
        AurexaProfileDraw::ellipse(LLRect(cx - w, cy + h, cx + w, cy - h), LLColor4::white % (c.light ? .1f : .02f));
    }
    for (S32 i = 4; i >= 1; --i)
        AurexaProfileDraw::ellipse(LLRect(cx - S32(F32(i) * 9.f * k), Y(187.f) + i * 3, cx + S32(F32(i) * 9.f * k), Y(187.f) - i * 3), LLColor4::black % (c.light ? .05f : .1f));

    // What the pointer is on.
    Part hot = Part::None;
    if (live && mDragging < 0)
        for (const Zone& zone : zones)
            if (LLRect(X(F32(zone.x0)), Y(F32(zone.y0)), X(F32(zone.x1)), Y(F32(zone.y1))).pointInRect(mMouseX, mMouseY)) hot = zone.part;
    AeloBody::Figure figure;
    figure.base = AurexaProfileDraw::mix(c.surface, c.text, c.light ? .24f : .34f);
    figure.lit = c.accent;
    for (size_t i = 0; i < mGlow.size(); ++i)
    {
        F32 want = 0.f;
        const Part part = figureParts[i];
        if (live && part == Part::Head)
        {
            for (const Part p : faceParts) if (mChoice.on[size_t(p)]) want += mChoice.blend[size_t(p)] / F32(std::size(faceParts));
        }
        else if (live && mChoice.on[size_t(part)]) want = .25f + .75f * mChoice.blend[size_t(part)];
        const bool pointing = part == hot || part == mHoveredSlider ||
            (part == Part::Head && mHoveredSlider < Part::Head);
        if (pointing) want = llmin(1.f, want + .32f);
        AeloMotion::step(mGlow[i], want, AeloMotion::gentle);
        figure.glow[i] = AeloMotion::clamp01(mGlow[i].value);
    }
    figure.draw(body);
    for (const Zone& zone : zones)
    {
        if (!live) break;
        const LLRect box(X(F32(zone.x0)), Y(F32(zone.y0)), X(F32(zone.x1)), Y(F32(zone.y1)));
        if (zone.part == Part::Head) mHits.push_back({box, [this] { toggleFace(); }});
        else mHits.push_back({box, [this, part = zone.part] { toggle(part); }});
    }
    if (hot != Part::None)
    {
        const bool on = hot == Part::Head ? std::any_of(std::begin(faceParts), std::end(faceParts), [this](Part p) { return mChoice.on[size_t(p)]; }) :
            mChoice.on[size_t(hot)];
        mTip = (on ? "Stop borrowing: " : "Borrow: ") + std::string(hot == Part::Head ? "whole face" : partName(hot));
    }

    // Face parts beside the head, proportions by the legs, the height on a ruler.
    const S32 reach = llmax(60, ll_round(18.f * k));
    const S32 faceTop = llmin(Y(16.f) + 49, strip.mBottom - 8);
    const S32 faceStep = llclamp((faceTop - Y(42.f)) / 3, 31, 35);
    const auto beside = [&](const auto& parts, S32 way)
    {
        S32 y = faceTop;
        for (const Part part : parts)
        {
            const S32 w = AeloRPDraw::textWidth(partName(part), true) + 24, x = way < 0 ? cx - reach - w : cx + reach;
            chip(LLRect(x, y, x + w, y - faceStep + 5), partName(part), live && mChoice.on[size_t(part)], when([this, part] { toggle(part); }));
            y -= faceStep;
        }
    };
    beside(leftFace, -1);
    beside(rightFace, 1);
    {
        const S32 w = AeloRPDraw::textWidth(partName(Part::Build), true) + 24, x = llmax(area.mLeft + 8, X(27.f) - w);
        chip(LLRect(x, Y(138.f), x + w, Y(138.f) - 29), partName(Part::Build), live && mChoice.on[size_t(Part::Build)], when([this] { toggle(Part::Build); }));
    }
    {
        const S32 rx = llmin(llmax(X(96.f), cx + 118), area.mRight - 26);
        const bool on = live && mChoice.on[size_t(Part::Height)];
        const S32 rulerTop = llmin(Y(48.f), faceTop - (3 * faceStep + 42));
        const LLRect hit(rx - 22, rulerTop + 8, rx + 20, Y(188.f));
        const F32 lit = heat("height", on), warm = heat("height near", live && over(hit));
        const LLColor4 ink = AurexaProfileDraw::mix(c.text % (.22f + .25f * warm), c.accent, lit);
        const LLRect ruler(rx - 2, rulerTop, rx + 2, Y(187.f));
        AurexaProfileDraw::rounded(ruler, 2.f, ink, ink);
        for (S32 i = 0; i <= 12; ++i)
        {
            const S32 ty = ruler.mTop - 1 - (ruler.getHeight() - 2) * i / 12, length = i % 3 ? 5 : 10;
            gl_rect_2d(rx - 2 - length, ty + 1, rx - 2, ty - 1, ink);
        }
        const S32 w = AeloRPDraw::textWidth(partName(Part::Height), true) + 24;
        const S32 right = llmin(rx + w / 2, area.mRight - 8);
        chip(LLRect(right - w, ruler.mTop + 37, right, ruler.mTop + 8), partName(Part::Height), on, when([this] { toggle(Part::Height); }));
        if (live)
        {
            if (over(hit)) mTip = on ? "Stop borrowing: height" : "Borrow: height";
            mHits.push_back({hit, [this] { toggle(Part::Height); }});
        }
    }

    // See your own shape again, and the mix.
    {
        const LLRect box(cx - 112, area.mBottom + 50, cx + 112, area.mBottom + 14);
        const bool can = ready();
        AurexaProfileDraw::rounded(box, 18.f, c.surface % .6f, c.surface % .6f);
        AeloMotion::step(mSideShown, mBefore ? 0.f : 1.f);
        if (can)
        {
            const S32 x = box.mLeft + 4 + ll_round(mSideShown.value * 108.f);
            AurexaProfileDraw::rounded(LLRect(x, box.mTop - 4, x + 108, box.mBottom + 4), 14.f, c.text % .9f, c.text % .9f);
        }
        for (const bool before : {true, false})
        {
            const S32 x = box.mLeft + 4 + (before ? 0 : 108);
            const LLRect half(x, box.mTop - 4, x + 108, box.mBottom + 4);
            AeloRPDraw::text(before ? "Before" : "After", half.getCenterX(), half.getCenterY(), !can ? c.muted : mBefore == before ? c.surface : c.text, true, 100, 1);
            if (can) mHits.push_back({half, [this, before] { mBefore = before; apply(); }});
        }
    }
    if (!live)
    {
        const std::string hint = mSaving ? "Saving your mix..." : mPending.notNull() ? "Loading shape..." :
            !mBaseAllowed ? "Change to an editable shape first" : "Pick a shape on the left to borrow from";
        const S32 w = llmin(AeloRPDraw::textWidth(hint, true) + 36, area.getWidth() - 20);
        const LLRect note(cx - w / 2, cy + 20, cx + w / 2, cy - 20);
        shadow(note, 20.f, 1.f);
        AurexaProfileDraw::rounded(note, 20.f, c.accent, c.accent);
        AeloRPDraw::text(hint, cx, cy, c.on, true, w - 20, 1);
    }
}

// One named slider. `track` is its part, or partCount for all parts together.
void LLFloaterAeloShapeMixer::slider(const LLRect& row, const std::string& label, F32 value, S32 track, const LLRect& view)
{
    const auto c = AeloRPDraw::colors();
    const S32 L = row.mLeft, R = row.mRight;
    const bool held = mDragging == track;
    const LLRect line(L, row.mTop - 32, R, row.mTop - 38);
    LLRect reach(L, row.mTop - 25, R, line.mBottom - 12);
    reach.intersectWith(view);
    const bool active = ready() && reach.getHeight() > 8;
    const F32 warm = heat("slider" + label, active && (held || over(reach)));
    AeloRPDraw::text(label, L, row.mTop - 14, c.text, true, R - L - 90);
    AeloRPDraw::text(std::to_string(ll_round(value * 100.f)) + "%", track < partCount ? R - 24 : R, row.mTop - 14, AurexaProfileDraw::mix(c.muted, c.accent, warm), true, 60, 2);
    AurexaProfileDraw::rounded(line, 3.f, c.text % .15f, c.text % .15f);
    const S32 knob = L + 9 + ll_round(value * F32(R - L - 18));
    AurexaProfileDraw::rounded(LLRect(L, line.mTop, knob, line.mBottom), 3.f, AurexaProfileDraw::mix(c.accent, c.surface, .25f), c.accent);
    const S32 y = line.getCenterY(), size = 8 + ll_round(2.f * warm);
    if (warm > .01f) AurexaProfileDraw::ellipse(LLRect(knob - size - 6, y + size + 6, knob + size + 6, y - size - 6), c.accent % (.22f * warm));
    AurexaProfileDraw::ellipse(LLRect(knob - size, y + size, knob + size, y - size), c.light ? c.accent : LLColor4::white);
    if (c.light) AurexaProfileDraw::ellipse(LLRect(knob - size + 3, y + size - 3, knob + size - 3, y - size + 3), LLColor4::white);
    if (active) mTracks.push_back({reach, track});
}

// The parts you borrow, how much of each, and saving.
void LLFloaterAeloShapeMixer::drawMix(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const S32 L = area.mLeft + 18, R = area.mRight - 18, top = area.mTop;
    std::vector<Part> picked;
    for (S32 i = 0; i < partCount; ++i)
        if (mChoice.on[size_t(i)]) picked.push_back(Part(i));
    const bool live = ready();
    AeloRPDraw::text("Your mix", L - 2, top - 22, c.text, true, 120, 0, false);
    if (!picked.empty() && !mDonor.empty())
        AeloRPDraw::text(picked.size() == 1 ? std::string("1 part") : llformat("%d parts", S32(picked.size())), R, top - 22, c.accent, true, 90, 2);
    AeloRPDraw::text(mDonor.empty() ? std::string("0% yours, 100% borrowed") : "How much of " + mDonorName, L - 2, top - 42, c.muted, false, R - L + 4);

    S32 listTop = top - 58;
    if (!mDonor.empty() && picked.size() > 1)
    {
        // All parts at once.
        F32 mean = 0.f;
        for (const Part part : picked) mean += mChoice.blend[size_t(part)] / F32(picked.size());
        const LLRect plate(area.mLeft + 8, listTop, area.mRight - 8, listTop - blendHeight - 6);
        framed(plate, 13.f, c.accent % .35f, AurexaProfileDraw::mix(c.surface, c.accent, .1f));
        slider(LLRect(L, listTop - 1, R, listTop - blendHeight), "All parts", llclamp(mean, 0.f, 1.f), partCount, plate);
        listTop -= blendHeight + 14;
    }
    const LLRect list(area.mLeft + 8, listTop, area.mRight - 12, area.mBottom + saveHeight + 8);
    mBlendBox = list;
    if (mDonor.empty() || picked.empty())
    {
        AeloRPDraw::icon(mDonor.empty() ? "path:4,6 10,6|14,6 20,6|12,3.5 12,8.5|4,12 6,12|10,12 20,12|8,9.5 8,14.5|4,18 13,18|17,18 20,18|15,15.5 15,20.5" :
            "path:6,3 18,12 12,13 9,19 6,3", LLRect(area.getCenterX() - 17, list.mTop - 34, area.getCenterX() + 17, list.mTop - 68), c.muted, 1.6f);
        const std::string text = mDonor.empty() ? "Sliders show up here once you borrow from a shape." : "Press a part of the figure, or a button beside its head.";
        S32 y = list.mTop - 92;
        std::string line;
        for (size_t at = 0; at < text.size();)
        {
            const size_t end = llmin(text.find(' ', at), text.size());
            const std::string word = text.substr(at, end - at), next = line.empty() ? word : line + " " + word;
            if (!line.empty() && AeloRPDraw::textWidth(next, false) > area.getWidth() - 70)
            {
                AeloRPDraw::text(line, area.getCenterX(), y, c.muted, false, area.getWidth() - 40, 1);
                y -= 18;
                line = word;
            }
            else line = next;
            at = end + 1;
        }
        AeloRPDraw::text(line, area.getCenterX(), y, c.muted, false, area.getWidth() - 40, 1);
    }
    else
    {
        if (mReveal != Part::None)
        {
            const auto where = std::find(picked.begin(), picked.end(), mReveal);
            if (where != picked.end())
            {
                const S32 y = S32(where - picked.begin()) * blendHeight;
                mBlendScroll = llclamp(mBlendScroll, y + blendHeight - list.getHeight(), y);
            }
            mReveal = Part::None;
        }
        const S32 offset = scrolled(mBlendScroll, mBlendShown, S32(picked.size()) * blendHeight, list);
        LLLocalClipRect clip(list);
        for (S32 i = 0; i < S32(picked.size()); ++i)
        {
            const Part part = picked[size_t(i)];
            const S32 y = list.mTop - i * blendHeight + offset;
            const LLRect row(L, y, R, y - blendHeight);
            if (row.mBottom > list.mTop || row.mTop < list.mBottom) continue;
            if (live && (mDragging == S32(part) || (over(row) && over(list)))) mHoveredSlider = part;
            slider(row, partName(part), llclamp(mChoice.blend[size_t(part)], 0.f, 1.f), S32(part), list);
            LLRect drop(R - 16, y - 5, R + 4, y - 25);
            const bool hot = live && over(drop) && over(list);
            AeloRPDraw::icon("close", square(drop, 12), hot ? c.text : c.muted % .8f, 2.f);
            if (hot) mTip = std::string("Stop borrowing: ") + partName(part);
            drop.intersectWith(list);
            if (live && drop.getHeight() > 4) mHits.push_back({drop, [this, part] { toggle(part); }});
        }
    }

    gl_rect_2d(area.mLeft + 14, area.mBottom + saveHeight + 1, area.mRight - 14, area.mBottom + saveHeight, c.text % .09f);
    AeloRPDraw::text("Save it as", L - 2, area.mBottom + saveHeight - 18, c.muted, true, 200);
    const S32 b = area.mBottom + 14;
    button(LLRect(area.mLeft + 14, b + 68, area.mRight - 14, b + 26), mSaving ? "Saving\xE2\x80\xA6" : "Save as new shape", true, [this] { save(); },
        live && std::any_of(mChoice.on.begin(), mChoice.on.end(), [](bool on) { return on; }));
    {
        const bool can = mChanged && live;
        const LLRect box(area.mLeft + 14, b + 20, area.mRight - 14, b - 6);
        const bool hot = can && over(box);
        AeloRPDraw::text("Put my shape back", box.getCenterX(), box.getCenterY(), can ? (hot ? c.text : c.accent) : c.muted % .6f, true, box.getWidth(), 1);
        if (can) mHits.push_back({box, [this]
        {
            putBack(true);
            remember();
            mBefore = false;
            mChoice.mode = Mode::Custom;
            mChoice.on.fill(false);
        }});
    }
}

bool LLFloaterAeloShapeMixer::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            setFocus(true);
            click();
            return true;
        }
    for (const auto& [track, part] : mTracks)
        if (track.pointInRect(x, y) && ready())
        {
            setFocus(true);
            remember();
            mDragging = part;
            gFocusMgr.setMouseCapture(this);
            handleHover(x, y, mask);
            return true;
        }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloShapeMixer::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    if (mDragging >= 0 && hasMouseCapture())
    {
        const auto found = std::find_if(mTracks.begin(), mTracks.end(), [this](const auto& t) { return t.second == mDragging; });
        if (found != mTracks.end() && ready())
        {
            const LLRect& track = found->first;
            const F32 value = llclamp(F32(x - track.mLeft - 9) / F32(llmax(1, track.getWidth() - 18)), 0.f, 1.f);
            // Whole percents, so the label and the shape agree.
            const F32 whole = F32(ll_round(value * 100.f)) / 100.f;
            const auto old = mChoice.blend;
            if (mDragging < partCount) mChoice.blend[size_t(mDragging)] = whole;
            else
                for (S32 i = 0; i < partCount; ++i)
                    if (mChoice.on[size_t(i)]) mChoice.blend[size_t(i)] = whole;
            if (mChoice.blend != old || mBefore)
            {
                mBefore = false;
                apply();
            }
        }
        return true;
    }
    const bool hand = std::any_of(mHits.begin(), mHits.end(), [&](const Hit& hit) { return hit.box.pointInRect(x, y); }) ||
        std::any_of(mTracks.begin(), mTracks.end(), [&](const auto& track) { return track.first.pointInRect(x, y); });
    if (hand)
    {
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloShapeMixer::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (mDragging >= 0)
    {
        handleHover(x, y, mask);
        mDragging = -1;
        if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    return LLAeloScrollFloater::handleMouseUp(x, y, mask);
}

void LLFloaterAeloShapeMixer::onMouseCaptureLost()
{
    mDragging = -1;
    LLAeloScrollFloater::onMouseCaptureLost();
}

bool LLFloaterAeloShapeMixer::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (mDragging >= 0 || isScrolling()) return true;
    LLRect blend = mBlendBox, shapes = mListBox;
    blend.mRight += 12;
    shapes.mRight += 12;
    if (blend.pointInRect(x, y)) mBlendScroll += clicks * blendHeight;
    else if (shapes.pointInRect(x, y)) mListScroll += clicks * rowHeight;
    else return LLFloater::handleScrollWheel(x, y, clicks);
    return true;
}

bool LLFloaterAeloShapeMixer::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    if (key == 'Z' && (mask & MASK_CONTROL) && !getChild<LLLineEditor>("shape_name")->hasFocus() &&
        !getChild<LLLineEditor>("shape_search")->hasFocus() && mDragging < 0)
    {
        undo();
        return true;
    }
    return LLFloater::handleKeyHere(key, mask);
}
