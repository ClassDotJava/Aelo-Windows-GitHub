/** Avatar editor: your shape and your skin in one window. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloavatareditor.h"
#include "llaeloappearance.h"
#include "llaeloinventoryframe.h"
#include "llaelomotion.h"
#include "llaeloquietlanding.h"
#include "llagent.h"
#include "llagentbenefits.h"
#include "llagentcamera.h"
#include "llagentwearables.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llbuycurrencyhtml.h"
#include "lldir.h"
#include "llfilepicker.h"
#include "llfloateraurexarp.h" // AeloRPDraw: theme colours and drawing
#include "llfloaterperms.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "lljoint.h"
#include "lllineeditor.h"
#include "lllocalbitmaps.h"
#include "lllocalcliprect.h"
#include "lllocaltextureobject.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llstatusbar.h"
#include "llstring.h"
#include "lltexturectrl.h"
#include "lltrans.h"
#include "llui.h"
#include "llviewerassetupload.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewermenufile.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llviewervisualparam.h"
#include "llviewerwearable.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llwindow.h"
#include <algorithm>
#include <cmath>

using namespace AeloAvatarEdit;

namespace
{
constexpr S32 contentWidth = 480, everyGroup = -2, maleParam = 80;
constexpr F64 saidSeconds = 4., landSeconds = 20., copySeconds = 12., hintSeconds = 8.;

// Where the camera stands for each part: the joint it looks at, the point it
// aims for and where it is, both from that joint. The classic editor's views.
struct View { const char* joint; F32 tx, ty, tz, cx, cy, cz; };
constexpr View views[] = {
    {"mPelvis", 0.f, 0.f, .1f, -2.5f, .5f, .8f},    // 0 the whole figure
    {"mHead", 0.f, 0.f, .05f, -.5f, .05f, .07f},    // 1 the head
    {"mTorso", 0.f, 0.f, .3f, -1.f, .15f, .3f},     // 2 the upper body
    {"mPelvis", 0.f, 0.f, -.5f, -1.6f, .15f, -.5f}, // 3 the legs
    {"mPelvis", 0.f, 0.f, -.2f, -2.5f, .5f, .5f},   // 4 the whole skin
};
struct Part { const char* group; const char* name; S32 view; U32 zones; };
constexpr Part shapeParts[] = {
    {"shape_body", "Body", 0, AeloBody::All}, {"shape_head", "Head", 1, AeloBody::Head}, {"shape_eyes", "Eyes", 1, AeloBody::Head},
    {"shape_ears", "Ears", 1, AeloBody::Head}, {"shape_nose", "Nose", 1, AeloBody::Head}, {"shape_mouth", "Mouth", 1, AeloBody::Head},
    {"shape_chin", "Chin", 1, AeloBody::Head}, {"shape_torso", "Torso", 2, AeloBody::Upper}, {"shape_legs", "Legs", 3, AeloBody::Lower}};
constexpr Part skinParts[] = {
    {"skin_color", "Colour", 1, AeloBody::All}, {"skin_facedetail", "Face", 1, AeloBody::Head},
    {"skin_makeup", "Makeup", 1, AeloBody::Head}, {"skin_bodydetail", "Details", 4, AeloBody::All}};
constexpr S32 shapeCount = S32(std::size(shapeParts)), skinCount = S32(std::size(skinParts));
constexpr S32 headPart = 1, torsoPart = 7, legsPart = 8;

struct PlateInfo { const char* name; LLAvatarAppearanceDefines::ETextureIndex slot; S32 view; U32 zones; };
constexpr PlateInfo plateInfo[plates] = {
    {"Head", LLAvatarAppearanceDefines::TEX_HEAD_BODYPAINT, 1, AeloBody::Head},
    {"Upper body", LLAvatarAppearanceDefines::TEX_UPPER_BODYPAINT, 2, AeloBody::Upper},
    {"Lower body", LLAvatarAppearanceDefines::TEX_LOWER_BODYPAINT, 3, AeloBody::Lower}};

constexpr const char* iconLeft = "path:15,6 9,12 15,18";
constexpr const char* iconRight = "path:9,6 15,12 9,18";
constexpr const char* iconBack = "path:8,5 4,9 8,13|4,9 14,9 16.8,9.7 18.8,11.8 19.5,14.5 18.8,17.3 16.8,19.3 14,20 11,20";
constexpr const char* iconFolder =
    "path:3,7 3,18 3.5,19.1 4.5,19.5 19.5,19.5 20.5,19.1 21,18 21,9.5 20.5,8.4 19.5,8 12,8 10,5.5 4.5,5.5 3.5,5.9 3,7";
constexpr const char* iconEye = "path:2.5,12 4.6,9.2 7.2,7 9.6,5.9 12,5.5 14.4,5.9 16.8,7 19.4,9.2 21.5,12 19.4,14.8 16.8,17 14.4,18.1 "
    "12,18.5 9.6,18.1 7.2,17 4.6,14.8 2.5,12|c12,12,2.8";
constexpr const char* iconTick = "path:5,12.5 9.5,17 19,7.5";
constexpr const char* iconCross = "path:6,6 18,18|18,6 6,18";
constexpr const char* iconLock = "path:6,11 18,11 18,20 6,20 6,11|8.5,11 8.5,8 9.2,6.3 10.5,5.3 12,5 13.5,5.3 14.8,6.3 15.5,8 15.5,11";

const LLFontGL* face(const char* size)
{
    const auto* font = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, LLFontGL::BOLD));
    return font ? font : LLFontGL::getFontSansSerifHuge();
}

void write(const LLFontGL* font, const std::string& text, F32 x, F32 y, const LLColor4& color, S32 width)
{
    if (text.empty() || width <= 0 || color.mV[VALPHA] <= .004f) return;
    font->renderUTF8(text, 0, x, y, color, LLFontGL::LEFT, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, width,
        nullptr, true);
}

LLRect square(S32 centerX, S32 centerY, S32 size)
{
    return LLRect(centerX - size / 2, centerY + size / 2, centerX + size - size / 2, centerY + size / 2 - size);
}

// Ink that reads on a colour: the theme's own, whichever of its two is clearer.
LLColor4 inkOn(const AeloRPDraw::Colors& c, const LLColor4& fill)
{
    return AeloAppearance::contrast(c.text, fill) >= AeloAppearance::contrast(c.on, fill) ? c.text : c.on;
}

// A slider's words in your language, as the classic editor shows them.
std::string translated(const std::string& key)
{
    std::string out;
    return !key.empty() && LLTrans::findString(out, key, LLStringUtil::format_map_t()) ? out : key;
}

const Part* partsOf(LLWearableType::EType type, S32& count)
{
    count = type == LLWearableType::WT_SKIN ? skinCount : shapeCount;
    return type == LLWearableType::WT_SKIN ? skinParts : shapeParts;
}

// The last saved state of a wearable, which the viewer keeps to itself. Read only.
struct Saved : LLWearable
{
    static const auto& weights(const LLWearable& wearable) { return wearable.*(&Saved::mSavedVisualParamMap); }
    static const auto& textures(const LLWearable& wearable) { return wearable.*(&Saved::mSavedTEMap); }
};

LLUUID savedPicture(const LLViewerWearable& skin, LLAvatarAppearanceDefines::ETextureIndex slot)
{
    const auto& saved = Saved::textures(skin);
    const auto found = saved.find(S32(slot));
    return found != saved.end() && found->second ? found->second->getID() : skin.getDefaultTextureImageID(slot);
}

LLUUID wornPicture(const LLViewerWearable& skin, LLAvatarAppearanceDefines::ETextureIndex slot)
{
    const LLLocalTextureObject* picture = skin.getLocalTextureObject(S32(slot));
    return picture ? picture->getID() : skin.getDefaultTextureImageID(slot);
}

// A picture only this computer can see.
bool onlyHere(const LLUUID& id) { return id.notNull() && LLLocalBitmapMgr::getInstance()->isLocal(id); }

bool anyOnlyHere(const LLViewerWearable& skin)
{
    for (const auto& info : plateInfo) if (onlyHere(wornPicture(skin, info.slot))) return true;
    return false;
}

// Puts a picture on the skin you are wearing, the way the classic editor does.
void wear(LLViewerWearable* skin, LLAvatarAppearanceDefines::ETextureIndex slot, const LLUUID& id)
{
    U32 index = 0;
    if (!skin || !isAgentAvatarValid() || !gAgentWearables.getWearableIndex(skin, index)) return;
    LLViewerFetchedTexture* image = LLViewerTextureManager::getFetchedTexture(id);
    if (!image || image->getID() == IMG_DEFAULT) image = LLViewerTextureManager::getFetchedTexture(IMG_DEFAULT_AVATAR);
    gAgentAvatarp->setLocalTexture(slot, image, false, index);
    gAgentAvatarp->wearableUpdated(LLWearableType::WT_SKIN);
}

S32 priceOf(const LLUUID& picture)
{
    const auto& benefits = LLAgentBenefitsMgr::current();
    if (const LLViewerFetchedTexture* image = gTextureList.findImage(picture, TEX_LIST_STANDARD)) return benefits.getTextureUploadCost(image);
    return benefits.getTextureUploadCost();
}

// One picture on its way to Second Life. It brings no window and no
// "uploading" sign: its own plate says it all.
class SkinUpload final : public LLNewFileResourceUploadInfo
{
public:
    using Done = std::function<void(bool arrived, bool unsure, const LLUUID& asset, const std::string& why)>;
    SkinUpload(const std::string& file, const std::string& name, S32 cost, Done done)
        : LLNewFileResourceUploadInfo(file, name, std::string(), 0, LLFolderType::FT_NONE, LLInventoryType::IT_NONE,
              LLFloaterPerms::getNextOwnerPerms("Uploads"), LLFloaterPerms::getGroupPerms("Uploads"),
              LLFloaterPerms::getEveryonePerms("Uploads"), cost, LLUUID::null, false),
          mDone(std::move(done))
    {
        generateNewAssetId(); // now, so the upload can be told to land quietly
    }
    bool showUploadDialog() const override { return false; }
    bool showInventoryPanel() const override { return false; }
    LLUUID finishUpload(LLSD& result) override
    {
        const LLUUID item = LLNewFileResourceUploadInfo::finishUpload(result);
        AeloQuietLanding::pictures.erase(getAssetId());
        const LLUUID asset = result["new_asset"].asUUID();
        if (mDone) mDone(asset.notNull(), false, asset, std::string());
        return item;
    }
    bool failedUpload(LLSD& result, std::string& reason) override
    {
        AeloQuietLanding::pictures.erase(getAssetId());
        // Without an answer the picture may have arrived and been paid for.
        if (mDone) mDone(false, result.isMap() && result["aelo_unsure"].asBoolean(), LLUUID::null, reason);
        return true;
    }

private:
    Done mDone;
};

// The classic editor still does clothes, hair and eyes. While it is at work
// the editing is its to end.
bool classicEditing()
{
    LLFloater* classic = LLFloaterReg::findInstance("appearance");
    if (!classic || !classic->isInVisibleChain()) return false;
    for (const char* name : {"panel_edit_wearable", "panel_outfit_edit"})
        if (const LLPanel* panel = classic->findChild<LLPanel>(name); panel && panel->getVisible()) return true;
    return false;
}
}

LLFloaterAeloAvatarEditor::LLFloaterAeloAvatarEditor(const LLSD& key) : LLAeloScrollFloater(key) {}

bool LLFloaterAeloAvatarEditor::open(LLWearableType::EType type)
{
    if (type != LLWearableType::WT_SHAPE && type != LLWearableType::WT_SKIN) return false;
    if (!isAgentAvatarValid()) return false;
    // The classic editor refuses, and says why, when a part of you is still loading.
    for (const auto part : {LLWearableType::WT_SHAPE, LLWearableType::WT_SKIN, LLWearableType::WT_HAIR, LLWearableType::WT_EYES})
        if (gAgentWearables.getWearableCount(part) < 1) return false;
    return LLFloaterReg::showInstance("aelo_avatar_editor", LLSD().with("tab", type == LLWearableType::WT_SKIN ? "skin" : "shape")) != nullptr;
}

bool LLFloaterAeloAvatarEditor::postBuild()
{
    mSearchField = getChild<LLLineEditor>("search");
    mValueField = getChild<LLLineEditor>("value");
    mSearchField->setKeystrokeCallback([this](LLLineEditor* editor, void*)
    {
        mQuery = editor->getText();
        LLStringUtil::trim(mQuery);
        mKits[0].scroll = 0;
    }, nullptr);
    mValueField->setPrevalidate(LLTextValidate::validateNonNegativeS32);
    mValueField->setCommitOnFocusLost(true);
    mValueField->setCommitCallback([this](LLUICtrl*, const LLSD&) { commitValue(); });
    return LLAeloScrollFloater::postBuild();
}

void LLFloaterAeloAvatarEditor::onOpen(const LLSD& key)
{
    LLAeloScrollFloater::onOpen(key);
    if (!mLive) begin();
    if (key.isMap() && key.has("tab")) pick(key["tab"].asString() == "skin" ? Tab::Skin : Tab::Shape);
    mAskClose = false;
}

void LLFloaterAeloAvatarEditor::onClose(bool quitting)
{
    // Quitting is instant: nothing here is saved, and nothing needs putting back.
    if (quitting) mLive = false;
    else finish();
    mAskClose = false;
    LLAeloScrollFloater::onClose(quitting);
}

void LLFloaterAeloAvatarEditor::onClickCloseBtn(bool app_quitting)
{
    const bool loose = mLive && (unsaved(mKits[0]) || unsaved(mKits[1]) || sending() > 0);
    if (!app_quitting && loose && !mAskClose)
    {
        mAskClose = true; // the buttons at the bottom ask first
        return;
    }
    LLAeloScrollFloater::onClickCloseBtn(app_quitting);
}

void LLFloaterAeloAvatarEditor::begin()
{
    mLive = true;
    mKits[0].type = LLWearableType::WT_SHAPE;
    mKits[1].type = LLWearableType::WT_SKIN;
    for (auto& each : mKits)
    {
        capture(each);
        each.group = each.scroll = 0;
        each.onlyChanged = false;
    }
    mPlates = {};
    mUnits.clear();
    readPlates();
    mQuery.clear();
    if (mSearchField) mSearchField->setText(LLStringUtil::null);
    cancelValue();
    mAngle = mLooked = 0.f;
    mTurn.snap(0.f);
    mPill.snap(mTab == Tab::Skin ? 1.f : 0.f);
    mDrag = Drag::None;
    mPlate = 0;
    mCopying = -1;
    mBefore = mTurned = mMovedCamera = false;
    mSaid.clear();
    // Your own computer draws you while you edit, so every change shows at
    // once. The classic camera, pose and forced stand are left out.
    LLVOAvatarSelf::onCustomizeStart(true);
    aim();
}

void LLFloaterAeloAvatarEditor::finish()
{
    if (!mLive) return;
    mLive = false;
    if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    seeBefore(false);
    cancelValue();
    if (auto* picker = dynamic_cast<LLFloaterTexturePicker*>(mPicker.get()))
    {
        picker->setOwner(nullptr);
        picker->closeFloater();
    }
    mPicker = LLHandle<LLFloater>();
    if (isAgentAvatarValid())
    {
        // What was not saved goes back, as it does when the classic editor closes.
        // A locked item was never changed here, so it is left alone.
        for (auto& each : mKits)
        {
            if (!each.wearable || !each.modify || !each.wearable->isDirty()) continue;
            const bool worn = gAgentWearables.getViewerWearable(each.type, 0) == each.wearable;
            each.wearable->revertValuesWithoutUpdate();
            if (!worn) continue;
            each.wearable->writeToAvatar(gAgentAvatarp);
            gAgentAvatarp->wearableUpdated(each.type);
        }
        gAgentAvatarp->updateVisualParams();
    }
    dropUnits();
    if (isAgentAvatarValid() && !classicEditing()) LLVOAvatarSelf::onCustomizeEnd(true);
    if (mMovedCamera && !gAgentCamera.getFocusOnAvatar() && !gAgentCamera.cameraMouselook() && !gAgentCamera.cameraCustomizeAvatar())
        gAgentCamera.setFocusOnAvatar(true, true);
    mMovedCamera = false;
    for (auto& each : mKits)
    {
        each.wearable = nullptr;
        each.sliders.clear();
        each.history.clear();
    }
    mPlates = {};
    mCopying = -1;
}

// Reads a wearable's sliders, with what each was when it was last saved.
void LLFloaterAeloAvatarEditor::capture(Kit& which)
{
    which.sliders.clear();
    which.history.clear();
    which.wearable = isAgentAvatarValid() ? gAgentWearables.getViewerWearable(which.type, 0) : nullptr;
    which.item = which.wearable ? which.wearable->getItemID() : LLUUID::null;
    which.name = which.wearable ? which.wearable->getName() : std::string();
    which.modify = which.copy = false;
    if (!which.wearable) return;
    const LLViewerInventoryItem* item = gInventory.getItem(which.item);
    if (!item)
    {
        // Its inventory item has not come yet, so nothing is known about what you may do
        // with it. It counts as still loading, and upkeep() looks again.
        which.wearable = nullptr;
        which.item.setNull();
        which.name.clear();
        return;
    }
    const LLPermissions& perms = item->getPermissions();
    which.modify = perms.allowModifyBy(gAgent.getID(), gAgent.getGroupID()) && gAgentWearables.isWearableModifiable(which.type, 0);
    which.copy = perms.allowCopyBy(gAgent.getID()) && gAgentWearables.isWearableCopyable(which.type, 0);
    // No modify means shut. The classic editor never opens such an item, so its
    // numbers are not read here either: nothing shows them, changes them or is built from them.
    if (!which.modify) return;
    S32 count = 0;
    const Part* parts = partsOf(which.type, count);
    const auto& saved = Saved::weights(*which.wearable);
    LLWearable::visual_param_vec_t all;
    which.wearable->getVisualParams(all);
    for (LLVisualParam* each : all)
    {
        const auto* param = dynamic_cast<LLViewerVisualParam*>(each);
        if (!param || param->getID() == -1 || !param->isTweakable()) continue;
        Slider slider;
        slider.id = param->getID();
        for (S32 i = 0; i < count; ++i) if (param->getEditGroup() == parts[i].group) slider.group = i;
        if (slider.group < 0 && !(which.type == LLWearableType::WT_SHAPE && slider.id == maleParam)) continue;
        slider.name = translated(param->getDisplayName());
        slider.low = translated(param->getMinDisplayName());
        slider.high = translated(param->getMaxDisplayName());
        slider.words = lower(slider.name + " " + slider.low + " " + slider.high);
        slider.lowWeight = param->getMinWeight();
        slider.highWeight = param->getMaxWeight();
        slider.mine = which.wearable->getVisualParamWeight(slider.id);
        const auto was = saved.find(slider.id);
        slider.saved = was != saved.end() ? was->second : slider.mine;
        slider.order = param->getDisplayOrder();
        slider.sex = U32(param->getSex());
        which.sliders.push_back(slider);
    }
    std::stable_sort(which.sliders.begin(), which.sliders.end(), [](const Slider& a, const Slider& b)
    {
        return a.group != b.group ? a.group < b.group : a.order < b.order;
    });
}

// The item you are wearing is not the one that was being edited: it was
// saved, a copy took its place, or you put on another.
void LLFloaterAeloAvatarEditor::swapped(Kit& which)
{
    const S32 index = indexOf(which), group = which.group, scroll = which.scroll;
    const LLUUID item = which.item;
    // Edits that were never saved do not follow the old item around.
    if (which.wearable && unsaved(which)) which.wearable->revertValuesWithoutUpdate();
    if (mEditing >= 0 && index == (mTab == Tab::Skin ? 1 : 0)) cancelValue();
    capture(which);
    which.group = group;
    which.scroll = which.item == item ? scroll : 0; // saving keeps your place in the list
    which.onlyChanged = false;
    if (index == 1)
    {
        // The new skin's own pictures are read first, so nothing of the old skin's is ever put on it.
        mPlates = {};
        readPlates();
        dropUnits();
    }
    if (mCopying == index)
    {
        mCopying = -1;
        say(index == 1 ? "Saved as a new skin" : "Saved as a new shape");
    }
}

// Once a frame, before anything is drawn.
void LLFloaterAeloAvatarEditor::upkeep()
{
    if (!mLive || !isAgentAvatarValid()) return;
    if (!gAgentAvatarp->isEditingAppearance()) LLVOAvatarSelf::onCustomizeStart(true);
    for (auto& each : mKits)
        if (gAgentWearables.getViewerWearable(each.type, 0) != each.wearable) swapped(each);
    if (mCopying >= 0 && mNow - mCopyAt > copySeconds)
    {
        // No copy came. Asking for one took the item out of your outfit and put it
        // back as it was saved, so it is linked again and your edits go back on.
        Kit& late = mKits[size_t(mCopying)];
        if (late.wearable && LLAppearanceMgr::instance().findCOFItemLinks(late.item).empty())
            LLAppearanceMgr::instance().addCOFItemLink(late.item, gAgentAvatarp->mEndCustomizeCallback);
        reapply(late);
        mCopying = -1;
        say("Copy did not arrive");
    }
    if (!mBefore && mCopying != 1) readPlates();
    land();
}

void LLFloaterAeloAvatarEditor::reapply(Kit& which)
{
    if (!which.wearable || !which.modify || gAgentWearables.getViewerWearable(which.type, 0) != which.wearable) return;
    for (const auto& slider : which.sliders) which.wearable->setVisualParamWeight(slider.id, slider.mine);
    if (which.type == LLWearableType::WT_SKIN)
        for (S32 i = 0; i < plates; ++i)
        {
            const Plate& plate = mPlates[size_t(i)];
            if (plate.shown.notNull() && !plate.preview && plate.shown != wornPicture(*which.wearable, plateInfo[i].slot))
                wear(which.wearable, plateInfo[i].slot, plate.shown);
        }
    which.wearable->writeToAvatar(gAgentAvatarp);
    gAgentAvatarp->updateVisualParams();
    gAgentAvatarp->wearableUpdated(which.type);
}

// The three pictures are read from the skin itself each frame, so this window
// never believes something the skin does not have.
void LLFloaterAeloAvatarEditor::readPlates()
{
    Kit& skin = mKits[1];
    if (!skin.wearable || !skin.modify) return; // a locked skin keeps its pictures to itself
    auto* locals = LLLocalBitmapMgr::getInstance();
    for (S32 i = 0; i < plates; ++i)
    {
        Plate& plate = mPlates[size_t(i)];
        plate.saved = savedPicture(*skin.wearable, plateInfo[i].slot);
        plate.shown = wornPicture(*skin.wearable, plateInfo[i].slot);
        plate.preview = onlyHere(plate.shown);
        if (plate.noteUntil > 0. && mNow > plate.noteUntil)
        {
            plate.note.clear(); // a hint, not a state
            plate.noteUntil = 0.;
        }
        if (!plate.preview) plate.under = plate.shown;
        else if (plate.under.isNull()) plate.under = plate.saved;
        if (plate.preview && plate.unit.isNull())
        {
            // A preview put on elsewhere: it is treated like one of this window's.
            plate.unit = locals->getTrackingID(plate.shown);
            plate.file = fileName(locals->getFilename(plate.unit));
        }
        else if (!plate.preview && plate.unit.notNull() && plate.send == Send::None)
        {
            forget(plate.unit);
            plate.unit.setNull();
            plate.file.clear();
        }
    }
}

// An upload that has arrived takes its preview's place once it can be drawn,
// so the skin never blinks.
void LLFloaterAeloAvatarEditor::land()
{
    Kit& skin = mKits[1];
    if (mBefore || !skin.wearable || !skin.modify) return;
    for (S32 i = 0; i < plates; ++i)
    {
        Plate& plate = mPlates[size_t(i)];
        if (plate.send != Send::Landing) continue;
        LLViewerFetchedTexture* image = LLViewerTextureManager::getFetchedTexture(plate.asset, FTT_DEFAULT, true, LLGLTexture::BOOST_PREVIEW);
        if (image) image->addTextureStats(512.f * 512.f);
        if (!(image && image->hasGLTexture()) && mNow - plate.sentAt < landSeconds) continue;
        const LLUUID unit = plate.unit;
        plate.send = Send::None;
        plate.unit.setNull();
        plate.file.clear();
        plate.note.clear();
        wear(skin.wearable, plateInfo[i].slot, plate.asset);
        forget(unit);
        if (sending() == 0) say("Uploaded");
    }
}

// Takes every preview off. A skin never keeps one: the picture it had goes back first.
void LLFloaterAeloAvatarEditor::dropUnits()
{
    Kit& skin = mKits[1];
    auto* locals = LLLocalBitmapMgr::getInstance();
    if (skin.wearable && skin.modify && isAgentAvatarValid() && gAgentWearables.getViewerWearable(skin.type, 0) == skin.wearable)
        for (S32 i = 0; i < plates; ++i)
        {
            // Only this window's previews are let go below, so only those have to come off.
            const LLUUID worn = wornPicture(*skin.wearable, plateInfo[i].slot);
            if (!onlyHere(worn) || std::find(mUnits.begin(), mUnits.end(), locals->getTrackingID(worn)) == mUnits.end()) continue;
            wear(skin.wearable, plateInfo[i].slot, mPlates[size_t(i)].under);
        }
    for (const LLUUID& unit : mUnits) locals->delUnit(unit);
    mUnits.clear();
    for (auto& plate : mPlates)
    {
        plate.unit.setNull();
        plate.file.clear();
        plate.send = Send::None;
    }
}

void LLFloaterAeloAvatarEditor::forget(const LLUUID& unit)
{
    const auto found = std::find(mUnits.begin(), mUnits.end(), unit);
    if (unit.isNull() || found == mUnits.end()) return; // only the previews this window made
    mUnits.erase(found);
    LLLocalBitmapMgr::getInstance()->delUnit(unit);
}

// ---------------------------------------------------------------- the camera
void LLFloaterAeloAvatarEditor::aim()
{
    const Kit& which = kit();
    mView = mTab == Tab::Skin ? skinParts[size_t(llclamp(which.group, 0, skinCount - 1))].view :
        shapeParts[size_t(llclamp(which.group, 0, shapeCount - 1))].view;
    if (gSavedSettings.getBOOL("AppearanceCameraMovement")) mAimNow = true;
}

// The classic editor's views, with the camera on the side you are facing, so
// nobody is turned round or made to stand.
void LLFloaterAeloAvatarEditor::look()
{
    mAimNow = false;
    mLooked = mTurn.value;
    if (!isAgentAvatarValid() || gAgentCamera.cameraMouselook() || gAgentCamera.cameraCustomizeAvatar()) return;
    const View& view = views[size_t(llclamp(mView, 0, S32(std::size(views)) - 1))];
    LLJoint* joint = gAgentAvatarp->getJoint(view.joint);
    LLJoint* root = gAgentAvatarp->getRootJoint();
    if (!joint || !root) return;
    const LLQuaternion facing = root->getWorldRotation();
    const LLVector3d at = gAgent.getPosGlobalFromAgent(joint->getWorldPosition());
    const Offset from = turned(Offset{view.cx, view.cy, view.cz}, 180.f + mTurn.value);
    const LLVector3 camera(F32(from.x), F32(from.y), F32(from.z)), target(view.tx, view.ty, view.tz);
    gAgentCamera.setFocusOnAvatar(false, true);
    gAgentCamera.setCameraPosAndFocusGlobal(at + LLVector3d(camera * facing), at + LLVector3d(target * facing), gAgent.getID());
    mMovedCamera = true;
}

void LLFloaterAeloAvatarEditor::turn(S32 direction)
{
    mAngle = stepTurn(mAngle, direction);
    mTurned = true;
}

// A click on the figure picks what is under it: head, upper body or legs.
void LLFloaterAeloAvatarEditor::clickFigure(S32 y)
{
    if (mBodyBox.getHeight() <= 0) return;
    const S32 zone = zoneAt(F32(mBodyBox.mTop - y) / F32(mBodyBox.getHeight()));
    if (mTab == Tab::Skin) choosePlate(zone);
    else choose(zone == 0 ? headPart : zone == 1 ? torsoPart : legsPart);
}

// ---------------------------------------------------------------- sliders
LLFloaterAeloAvatarEditor::Slider* LLFloaterAeloAvatarEditor::find(Kit& which, S32 id)
{
    for (auto& slider : which.sliders) if (slider.id == id) return &slider;
    return nullptr;
}

bool LLFloaterAeloAvatarEditor::fits(const Slider& slider) const
{
    return slider.group >= 0 && isAgentAvatarValid() && (slider.sex & U32(gAgentAvatarp->getSex())) != 0;
}

S32 LLFloaterAeloAvatarEditor::changes(const Kit& which, S32 group) const
{
    S32 count = 0;
    for (const auto& slider : which.sliders)
        if ((group == everyGroup || slider.group == group) && fits(slider) &&
            changed(slider.mine, slider.saved, slider.lowWeight, slider.highWeight)) ++count;
    return count;
}

bool LLFloaterAeloAvatarEditor::unsaved(const Kit& which) const
{
    if (!which.wearable || !which.modify) return false;
    for (const auto& slider : which.sliders) if (slider.mine != slider.saved) return true;
    if (which.type == LLWearableType::WT_SKIN)
        for (const auto& plate : mPlates) if (plate.shown != plate.saved) return true;
    return false;
}

// A skin wearing a picture only you can see cannot be saved yet.
bool LLFloaterAeloAvatarEditor::blocked(const Kit& which) const
{
    return which.type == LLWearableType::WT_SKIN && (previews() > 0 || sending() > 0);
}

bool LLFloaterAeloAvatarEditor::savable(const Kit& which) const
{
    const bool held = blocked(which);
    return which.wearable && mCopying != indexOf(which) && canSave(unsaved(which), which.modify, held, held);
}

std::vector<LLFloaterAeloAvatarEditor::Slider*> LLFloaterAeloAvatarEditor::rows()
{
    Kit& which = kit();
    const bool searching = mTab == Tab::Shape && !mQuery.empty(), every = searching || which.onlyChanged;
    std::vector<Slider*> out;
    for (auto& slider : which.sliders)
    {
        if (!fits(slider) || (!every && slider.group != which.group)) continue;
        if (searching && !matches(slider.words, mQuery)) continue;
        if (which.onlyChanged && !changed(slider.mine, slider.saved, slider.lowWeight, slider.highWeight)) continue;
        out.push_back(&slider);
    }
    return out;
}

// Every change to a slider goes through here, and shows on you at once.
void LLFloaterAeloAvatarEditor::apply(Kit& which, Slider& slider, F32 weight)
{
    if (!which.wearable || !which.modify || !isAgentAvatarValid() || mBefore || mCopying == indexOf(which)) return;
    if (gAgentWearables.getViewerWearable(which.type, 0) != which.wearable) return;
    which.wearable->setVisualParamWeight(slider.id, weight);
    slider.mine = which.wearable->getVisualParamWeight(slider.id);
    which.wearable->writeToAvatar(gAgentAvatarp);
    gAgentAvatarp->updateVisualParams();
    if (which.type == LLWearableType::WT_SHAPE && slider.id == maleParam)
    {
        gAgentAvatarp->updateSexDependentLayerSets();
        gSavedSettings.setU32("AvatarSex", slider.mine > .5f ? 1 : 0);
        cancelValue();
        which.scroll = 0;
    }
}

void LLFloaterAeloAvatarEditor::put(Kit& which, Slider& slider, S32 value, bool note)
{
    const F32 to = settle(value, slider.saved, slider.lowWeight, slider.highWeight);
    if (to == slider.mine || !which.modify || mBefore || mCopying == indexOf(which)) return;
    if (note) remember(which.history, Step{slider.id, slider.mine});
    apply(which, slider, to);
}

void LLFloaterAeloAvatarEditor::reset(S32 id)
{
    Kit& which = kit();
    if (Slider* slider = find(which, id)) put(which, *slider, shown(slider->saved, slider->lowWeight, slider->highWeight), true);
}

void LLFloaterAeloAvatarEditor::undo()
{
    Kit& which = kit();
    if (which.history.empty() || !which.modify || mBefore || mCopying == indexOf(which)) return;
    const Step step = which.history.back();
    which.history.pop_back();
    cancelValue();
    if (Slider* slider = find(which, step.id)) apply(which, *slider, step.from);
}

void LLFloaterAeloAvatarEditor::revert()
{
    Kit& which = kit();
    const bool skin = which.type == LLWearableType::WT_SKIN;
    if (!which.wearable || !which.modify || !isAgentAvatarValid() || mBefore || mCopying == indexOf(which)) return;
    if (gAgentWearables.getViewerWearable(which.type, 0) != which.wearable || (skin && sending() > 0)) return;
    cancelValue();
    which.wearable->revertValuesWithoutUpdate();
    which.wearable->writeToAvatar(gAgentAvatarp);
    gAgentAvatarp->updateVisualParams();
    gAgentAvatarp->wearableUpdated(which.type);
    for (auto& slider : which.sliders) slider.mine = slider.saved = which.wearable->getVisualParamWeight(slider.id);
    which.history.clear();
    if (skin)
    {
        dropUnits(); // the saved pictures are back on, so the previews can go
        for (auto& plate : mPlates)
        {
            plate.asset.setNull();
            plate.note.clear();
        }
        readPlates();
    }
    else
    {
        gAgentAvatarp->updateSexDependentLayerSets();
        gSavedSettings.setU32("AvatarSex", gAgentAvatarp->getSex() == SEX_MALE ? 1 : 0);
    }
    say("Reverted");
}

void LLFloaterAeloAvatarEditor::save()
{
    if (!mLive || !isAgentAvatarValid() || mBefore) return;
    cancelValue();
    S32 done = 0;
    bool waits = false;
    for (auto& each : mKits)
    {
        const bool skin = each.type == LLWearableType::WT_SKIN;
        if (!savable(each))
        {
            waits = waits || (skin && blocked(each));
            continue;
        }
        // A picture only this computer can see never goes into a saved skin.
        if (skin && anyOnlyHere(*each.wearable))
        {
            waits = true;
            continue;
        }
        U32 index = 0;
        if (gAgentWearables.getViewerWearable(each.type, 0) != each.wearable || !gAgentWearables.getWearableIndex(each.wearable, index)) continue;
        if (!each.wearable->isDirty()) continue;
        // The classic editor's own steps: a fresh link in the outfit tells the
        // bake service that you changed, then the item itself is saved.
        const LLInventoryModel::item_array_t links = LLAppearanceMgr::instance().findCOFItemLinks(each.item);
        if (!links.empty() && links.at(0).notNull())
        {
            LLViewerInventoryItem* link = links.at(0).get();
            LLInventoryObject::const_object_list_t fresh;
            fresh.push_back(LLConstPointer<LLInventoryObject>(link));
            link_inventory_array(LLAppearanceMgr::instance().getCOF(), fresh, gAgentAvatarp->mEndCustomizeCallback);
            remove_inventory_item(link->getUUID(), gAgentAvatarp->mEndCustomizeCallback);
        }
        gAgentWearables.saveWearable(each.type, index);
        ++done;
    }
    say(done == 0 ? (waits ? "Upload previews first" : "Nothing to save") : waits ? "Saved the shape only" : "Saved");
}

// A copy needs the right to copy the item and to change it, and is made by
// the viewer's own copy, which keeps the item's permissions.
void LLFloaterAeloAvatarEditor::saveCopy()
{
    Kit& which = kit();
    const bool held = blocked(which);
    if (!which.wearable || mCopying >= 0 || mBefore || !canSaveCopy(which.modify, which.copy, held, held)) return;
    cancelValue();
    LLSD args;
    args["DESC"] = which.name;
    const auto handle = getDerivedHandle<LLFloaterAeloAvatarEditor>();
    const LLWearableType::EType type = which.type;
    const LLUUID item = which.item;
    LLNotificationsUtil::add("SaveWearableAs", args, LLSD(), [handle, type, item](const LLSD& notification, const LLSD& response)
    {
        if (LLNotificationsUtil::getSelectedOption(notification, response) != 0) return;
        if (auto* self = handle.get()) self->finishCopy(type, item, response["message"].asString());
    });
}

void LLFloaterAeloAvatarEditor::finishCopy(LLWearableType::EType type, const LLUUID& item, std::string name)
{
    Kit& which = mKits[type == LLWearableType::WT_SKIN ? 1 : 0];
    if (!mLive || !isAgentAvatarValid() || !which.wearable || which.item != item || mCopying >= 0 || mBefore) return;
    // Asked again here: the name was typed a while after the button was pressed.
    const bool held = blocked(which);
    if (!canSaveCopy(which.modify, which.copy, held, held)) return;
    if (type == LLWearableType::WT_SKIN && anyOnlyHere(*which.wearable)) return;
    LLInventoryObject::correctInventoryName(name);
    name = itemName(name);
    U32 index = 0;
    if (name.empty() || gAgentWearables.getViewerWearable(type, 0) != which.wearable || !gAgentWearables.getWearableIndex(which.wearable, index)) return;
    std::string description;
    const LLInventoryModel::item_array_t links = LLAppearanceMgr::instance().findCOFItemLinks(which.item);
    if (!links.empty() && links.at(0).notNull() && links.at(0)->getIsLinkType()) description = links.at(0)->getActualDescription();
    LLAppearanceMgr::instance().removeCOFItemLinks(which.item, gAgentAvatarp->mEndCustomizeCallback);
    gAgentWearables.saveWearableAs(type, index, name, description, false);
    mCopying = indexOf(which);
    mCopyAt = LLFrameTimer::getElapsedSeconds();
    say("Saving a copy\xE2\x80\xA6");
}

// While the button is held you see what is saved. Nothing is lost: what you
// changed goes back on when you let go.
void LLFloaterAeloAvatarEditor::seeBefore(bool on)
{
    if (on == mBefore) return;
    if (!isAgentAvatarValid())
    {
        mBefore = false;
        return;
    }
    if (on) cancelValue();
    mBefore = on;
    auto* locals = LLLocalBitmapMgr::getInstance();
    for (auto& each : mKits)
    {
        if (!each.wearable || mCopying == indexOf(each) || gAgentWearables.getViewerWearable(each.type, 0) != each.wearable) continue;
        bool any = false, sex = false;
        for (const auto& slider : each.sliders)
        {
            if (slider.mine == slider.saved) continue;
            each.wearable->setVisualParamWeight(slider.id, on ? slider.saved : slider.mine);
            any = true;
            sex = sex || (each.type == LLWearableType::WT_SHAPE && slider.id == maleParam);
        }
        if (each.type == LLWearableType::WT_SKIN)
            for (S32 i = 0; i < plates; ++i)
            {
                const Plate& plate = mPlates[size_t(i)];
                if (plate.shown == plate.saved) continue;
                // A preview's file may have changed while the button was held.
                LLUUID mine = plate.preview && plate.unit.notNull() ? locals->getWorldID(plate.unit) : plate.shown;
                if (mine.isNull()) mine = plate.under;
                wear(each.wearable, plateInfo[i].slot, on ? plate.saved : mine);
            }
        if (any) each.wearable->writeToAvatar(gAgentAvatarp);
        if (sex) gAgentAvatarp->updateSexDependentLayerSets();
    }
    gAgentAvatarp->updateVisualParams();
}

void LLFloaterAeloAvatarEditor::setMale(bool male)
{
    Kit& shape = mKits[0];
    if (Slider* slider = find(shape, maleParam)) put(shape, *slider, male ? 100 : 0, true);
}

void LLFloaterAeloAvatarEditor::pick(Tab tab)
{
    if (tab == mTab) return;
    cancelValue();
    mTab = tab;
    aim();
}

void LLFloaterAeloAvatarEditor::choose(S32 group)
{
    Kit& which = kit();
    cancelValue();
    which.group = llclamp(group, 0, (mTab == Tab::Skin ? skinCount : shapeCount) - 1);
    which.scroll = 0;
    which.onlyChanged = false;
    if (mTab == Tab::Shape && !mQuery.empty())
    {
        mQuery.clear();
        if (mSearchField) mSearchField->setText(LLStringUtil::null);
    }
    aim();
}

// A slider's number can be typed. The field is put over the number when its row is drawn.
void LLFloaterAeloAvatarEditor::editValue(S32 id)
{
    Kit& which = kit();
    const Slider* slider = find(which, id);
    if (!slider || !mValueField || !which.modify || mBefore || mCopying == indexOf(which)) return;
    mEditing = id;
    mValueField->setText(std::to_string(shown(slider->mine, slider->lowWeight, slider->highWeight)));
}

void LLFloaterAeloAvatarEditor::commitValue()
{
    if (mEditing < 0 || !mValueField) return;
    const S32 id = mEditing;
    mEditing = -1; // first: hiding the field makes it lose focus, which comes back here
    const S32 value = typed(mValueField->getText());
    const bool focused = mValueField->hasFocus();
    mValueField->setVisible(false);
    if (focused) gFocusMgr.setKeyboardFocus(this);
    Kit& which = kit();
    if (Slider* slider = find(which, id); slider && value >= 0) put(which, *slider, value, true);
}

void LLFloaterAeloAvatarEditor::cancelValue()
{
    const bool focused = mEditing >= 0 && mValueField && mValueField->hasFocus();
    mEditing = -1;
    if (mValueField && mValueField->getVisible()) mValueField->setVisible(false);
    if (focused) gFocusMgr.setKeyboardFocus(this);
}

void LLFloaterAeloAvatarEditor::say(const std::string& words)
{
    mSaid = words;
    mSaidAt = LLFrameTimer::getElapsedSeconds();
}

// ---------------------------------------------------------------- the skin's pictures
S32 LLFloaterAeloAvatarEditor::previews() const
{
    S32 count = 0;
    for (const auto& plate : mPlates) if (plate.preview && plate.send == Send::None) ++count;
    return count;
}

S32 LLFloaterAeloAvatarEditor::sending() const
{
    S32 count = 0;
    for (const auto& plate : mPlates) if (plate.send != Send::None) ++count;
    return count;
}

S32 LLFloaterAeloAvatarEditor::uploadedCount() const
{
    S32 count = 0;
    for (const auto& plate : mPlates)
        if (!plate.preview && plate.asset.notNull() && plate.shown == plate.asset && plate.shown != plate.saved) ++count;
    return count;
}

S32 LLFloaterAeloAvatarEditor::uploadCost() const
{
    S32 cost = 0;
    for (const auto& plate : mPlates) if (plate.preview && plate.send == Send::None) cost += priceOf(plate.shown);
    return cost;
}

void LLFloaterAeloAvatarEditor::choosePlate(S32 index)
{
    mPlate = llclamp(index, 0, plates - 1);
    mView = plateInfo[size_t(mPlate)].view;
    if (gSavedSettings.getBOOL("AppearanceCameraMovement")) mAimNow = true;
}

// Pictures from this computer go on as previews: only you see them, and they
// cost nothing until you upload.
void LLFloaterAeloAvatarEditor::tryFiles(S32 pressed)
{
    Kit& skin = mKits[1];
    if (!skin.wearable || !skin.modify || sending() > 0 || mCopying == 1 || mBefore) return;
    if (pressed >= 0) choosePlate(pressed);
    const auto handle = getDerivedHandle<LLFloaterAeloAvatarEditor>();
    const LLUUID item = skin.item;
    LLFilePickerReplyThread::startPicker(
        [handle, pressed, item](const std::vector<std::string>& files, LLFilePicker::ELoadFilter, LLFilePicker::ESaveFilter)
        {
            if (auto* self = handle.get()) self->gotFiles(files, pressed, item);
        },
        LLFilePicker::FFLOAD_IMAGE, true);
}

void LLFloaterAeloAvatarEditor::gotFiles(const std::vector<std::string>& files, S32 pressed, const LLUUID& item)
{
    Kit& skin = mKits[1];
    // The skin may have changed while the file window was open: only a skin you may modify takes a preview.
    if (!mLive || !skin.wearable || skin.item != item || !skin.modify || files.empty()) return;
    if (sending() > 0 || mCopying == 1 || mBefore || gAgentWearables.getViewerWearable(skin.type, 0) != skin.wearable) return;
    auto* locals = LLLocalBitmapMgr::getInstance();
    const Placed placed = place(files, pressed >= 0 ? pressed : mPlate, pressed >= 0);
    const F64 hintUntil = LLFrameTimer::getElapsedSeconds() + hintSeconds;
    S32 took = 0, unread = 0;
    for (S32 i = 0; i < plates; ++i)
    {
        const S32 chosen = placed.file[size_t(i)];
        if (chosen < 0) continue;
        Plate& plate = mPlates[size_t(i)];
        const LLUUID unit = locals->addUnit(files[size_t(chosen)]);
        const LLUUID world = unit.notNull() ? locals->getWorldID(unit) : LLUUID::null;
        if (world.isNull())
        {
            ++unread;
            plate.note = "Cannot read it";
            plate.noteUntil = hintUntil;
            continue;
        }
        mUnits.push_back(unit);
        const LLUUID old = plate.unit;
        wear(skin.wearable, plateInfo[i].slot, world);
        plate.unit = unit;
        plate.file = fileName(files[size_t(chosen)]);
        plate.note.clear();
        plate.asset.setNull();
        forget(old);
        mPlate = i;
        ++took;
    }
    // Several files whose names do not say where they go: each plate left empty says what it looks for.
    static const char* const looksFor[plates] = {"head", "upper", "lower"};
    if (placed.unmatched > 0)
        for (S32 i = 0; i < plates; ++i)
        {
            Plate& plate = mPlates[size_t(i)];
            if (placed.file[size_t(i)] >= 0 || plate.preview || !plate.note.empty()) continue;
            plate.note = std::string("No \xE2\x80\x9C") + looksFor[i] + "\xE2\x80\x9D file";
            plate.noteUntil = hintUntil;
        }
    const S32 out = placed.unmatched + placed.doubled + unread;
    if (took > 0 && out == 0) say(took == 1 ? "Previewing 1 picture" : "Previewing " + std::to_string(took) + " pictures");
    else if (took > 0) say(std::to_string(took) + " on, " + std::to_string(out) + " left out");
    else if (unread > 0) say("Cannot read that file");
    else say("Names did not match");
}

// A picture already in your inventory costs nothing and can be saved straight away.
void LLFloaterAeloAvatarEditor::fromInventory(S32 index)
{
    Kit& skin = mKits[1];
    if (index < 0 || index >= plates || !skin.wearable || !skin.modify || sending() > 0 || mCopying == 1 || mBefore) return;
    if (auto* old = dynamic_cast<LLFloaterTexturePicker*>(mPicker.get()))
    {
        old->setOwner(nullptr);
        old->closeFloater();
    }
    const Plate& plate = mPlates[size_t(index)];
    auto* picker = new LLFloaterTexturePicker(this, plate.under, LLUUID::null, LLUUID(gSavedSettings.getString("UIImgWhiteUUID")), false, true,
        plateInfo[index].name, PERM_NONE, PERM_NONE, false, LLUIImagePtr(), PICK_TEXTURE);
    const auto handle = getDerivedHandle<LLFloaterAeloAvatarEditor>();
    const LLUUID item = skin.item;
    picker->setOnFloaterCommitCallback(
        [handle, index, item](LLTextureCtrl::ETexturePickOp op, LLPickerSource source, const LLUUID& asset, const LLUUID&, const LLUUID&)
        {
            // Pictures on this computer go through "Try my files", where they can be uploaded.
            if (op != LLTextureCtrl::TEXTURE_SELECT || source == PICKER_LOCAL || source == PICKER_BAKE) return;
            if (auto* self = handle.get()) self->picked(index, item, asset);
        });
    picker->setLocalTextureEnabled(false);
    picker->setBakeTextureEnabled(false);
    mPicker = picker->getHandle();
    addDependentFloater(picker);
    picker->openFloater();
    picker->setFocus(true);
}

void LLFloaterAeloAvatarEditor::picked(S32 index, const LLUUID& item, const LLUUID& asset)
{
    Kit& skin = mKits[1];
    if (!mLive || index < 0 || index >= plates || !skin.wearable || skin.item != item || !skin.modify) return;
    if (sending() > 0 || mCopying == 1 || mBefore || onlyHere(asset)) return;
    if (gAgentWearables.getViewerWearable(skin.type, 0) != skin.wearable) return;
    Plate& plate = mPlates[size_t(index)];
    const LLUUID old = plate.unit;
    wear(skin.wearable, plateInfo[index].slot, asset);
    plate.unit.setNull();
    plate.file.clear();
    plate.note.clear();
    plate.asset.setNull();
    forget(old);
    mPlate = index;
}

void LLFloaterAeloAvatarEditor::dropPreview(S32 index)
{
    Kit& skin = mKits[1];
    if (index < 0 || index >= plates || !skin.wearable || !skin.modify || mBefore) return;
    Plate& plate = mPlates[size_t(index)];
    if (plate.send != Send::None || !plate.preview) return;
    const LLUUID old = plate.unit;
    wear(skin.wearable, plateInfo[index].slot, plate.under.notNull() ? plate.under : plate.saved);
    plate.unit.setNull();
    plate.file.clear();
    plate.note.clear();
    plate.preview = false;
    forget(old);
}

// Sends every preview to Second Life. Each one costs what the button says.
void LLFloaterAeloAvatarEditor::upload()
{
    Kit& skin = mKits[1];
    if (!mLive || !skin.wearable || !skin.modify || sending() > 0 || previews() <= 0 || mCopying == 1 || mBefore) return;
    const S32 cost = uploadCost();
    if (!can_afford_transaction(cost))
    {
        LLBuyCurrencyHTML::openCurrencyFloater("Uploading these pictures costs", cost);
        return;
    }
    const std::string url = gAgent.getRegionCapability("NewFileAgentInventory");
    if (url.empty())
    {
        say("Uploads are off here");
        return;
    }
    auto* locals = LLLocalBitmapMgr::getInstance();
    const auto handle = getDerivedHandle<LLFloaterAeloAvatarEditor>();
    for (S32 i = 0; i < plates; ++i)
    {
        Plate& plate = mPlates[size_t(i)];
        if (!plate.preview || plate.unit.isNull() || plate.send != Send::None) continue;
        const std::string file = locals->getFilename(plate.unit);
        if (file.empty()) continue;
        std::string name = gDirUtilp->getBaseFileName(file, true);
        LLInventoryObject::correctInventoryName(name);
        if (name.empty()) name = plateInfo[i].name;
        const LLUUID unit = plate.unit, item = skin.item;
        auto parcel = std::make_shared<SkinUpload>(file, name, priceOf(plate.shown),
            [handle, i, unit, item](bool arrived, bool unsure, const LLUUID& asset, const std::string& why)
            {
                if (auto* self = handle.get()) self->uploaded(i, unit, item, arrived, unsure, asset, why);
            });
        if (parcel->getAssetId().notNull()) AeloQuietLanding::pictures.insert(parcel->getAssetId());
        plate.send = Send::Sending;
        plate.sentAt = mNow;
        plate.note.clear();
        plate.noteUntil = 0.;
        LLViewerAssetUpload::EnqueueInventoryUpload(url, parcel);
    }
    say("Uploading\xE2\x80\xA6");
}

void LLFloaterAeloAvatarEditor::uploaded(S32 index, const LLUUID& unit, const LLUUID& item, bool arrived, bool unsure, const LLUUID& asset,
    const std::string& why)
{
    if (!mLive || index < 0 || index >= plates || mKits[1].item != item) return;
    Plate& plate = mPlates[size_t(index)];
    if (plate.unit != unit || plate.send != Send::Sending) return;
    if (!arrived || asset.isNull())
    {
        // The preview stays on, so it can be tried again.
        plate.send = Send::None;
        plate.note = unsure ? "Check inventory" : "Did not upload";
        plate.noteUntil = 0.;
        if (unsure)
        {
            // Sending it again could pay twice, so this says so before anybody tries.
            LLNotificationsUtil::add("GenericAlertOK", LLSD().with("MESSAGE", "No answer came back for " + plate.file +
                ", so it may have uploaded and been paid for.\n\nLook in your inventory before you try again. If the picture is there, "
                "choose it with From inventory: that costs nothing."));
        }
        else
        {
            LLSD args;
            args["FILE"] = plate.file;
            args["REASON"] = why.empty() ? std::string("Second Life did not take it") : why;
            LLNotificationsUtil::add("CannotUploadReason", args);
        }
        say(unsure ? "No answer came back" : "Upload failed");
        return;
    }
    plate.asset = asset;
    plate.send = Send::Landing;
    plate.sentAt = LLFrameTimer::getElapsedSeconds();
}

// ---------------------------------------------------------------- drawing
namespace
{
// A locked item: a padlock and why. Nothing of the item itself is shown.
void lockCard(const LLRect& area, const char* title, const char* first, const char* second)
{
    const auto c = AeloRPDraw::colors();
    AeloRPDraw::rounded(area, 12.f, c.raised, c.raised);
    const S32 x = area.getCenterX(), y = area.getCenterY() + 34, wide = area.getWidth() - 32;
    AurexaProfileDraw::ellipse(square(x, y, 48), c.soft);
    AeloRPDraw::icon(std::string(iconLock), square(x, y, 24), c.muted);
    AeloRPDraw::text(title, x, y - 46, c.text, true, wide, 1, false);
    AeloRPDraw::text(first, x, y - 68, c.muted, false, wide, 1);
    AeloRPDraw::text(second, x, y - 84, c.muted, false, wide, 1);
}

// Eight dots chasing round, while a picture is on its way.
void spinner(S32 centerX, S32 centerY, F64 now, const LLColor4& ink)
{
    const bool still = AeloMotion::reduced();
    for (S32 i = 0; i < 8; ++i)
    {
        const F32 angle = F32(i) * F_PI / 4.f;
        F32 phase = still ? F32(i) / 8.f : F32(std::fmod(now * 1.4 - F64(i) / 8., 1.));
        if (phase < 0.f) phase += 1.f;
        AurexaProfileDraw::ellipse(square(centerX + ll_round(11.f * std::cos(angle)), centerY + ll_round(11.f * std::sin(angle)), 5),
            ink % (.2f + .8f * (1.f - phase)));
    }
}
}

void LLFloaterAeloAvatarEditor::draw()
{
    mNow = LLFrameTimer::getElapsedSeconds();
    upkeep();
    LLAeloScrollFloater::draw();
}

void LLFloaterAeloAvatarEditor::button(const LLRect& box, const std::string& label, Look look, bool enabled, std::function<void()> click,
    const char* glyph, bool small)
{
    const auto c = AeloRPDraw::colors();
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
    // Inside the list a button is only there as far as the list shows it.
    LLRect reach(box);
    if (mClipped) reach.intersectWith(mClip);
    const bool reachable = reach.getWidth() > 0 && reach.getHeight() > 0;
    const bool over = enabled && click && reachable && mDrag == Drag::None && reach.pointInRect(x, y);
    LLRect shape(box);
    if (over && gViewerWindow && gViewerWindow->getLeftMouseDown()) shape.stretch(-1);
    LLColor4 fill = over ? c.hover : c.raised, ink = c.text;
    if (look == Look::Accent)
    {
        fill = over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent;
        ink = c.on;
    }
    else if (look == Look::Chosen) fill = AurexaProfileDraw::mix(c.raised, c.accent, c.light ? .16f : .26f);
    else if (look == Look::Plain && !over) fill = c.raised % 0.f;
    const F32 fade = enabled ? 1.f : .5f, radius = box.getHeight() >= 40 ? 10.f : 8.f;
    if (fill.mV[VALPHA] > .004f) AeloRPDraw::rounded(shape, radius, fill % fade, fill % fade);
    const bool bold = look == Look::Accent;
    const S32 centerY = shape.getCenterY();
    if (glyph)
    {
        const S32 size = 16, wide = label.empty() ? 0 : AeloRPDraw::textWidth(label, bold, small) + 6;
        const S32 left = shape.getCenterX() - (size + wide) / 2;
        AeloRPDraw::icon(std::string(glyph), LLRect(left, centerY + size / 2, left + size, centerY - size / 2), ink % fade);
        if (!label.empty()) AeloRPDraw::text(label, left + size + 6, centerY, ink % fade, bold, shape.mRight - left - size - 10, 0, small);
    }
    else AeloRPDraw::text(label, shape.getCenterX(), centerY, ink % fade, bold, shape.getWidth() - 12, 1, small);
    if (enabled && click && reachable) mHits.push_back({reach, std::move(click)});
}

// A part to choose, with how many of its sliders you have changed.
void LLFloaterAeloAvatarEditor::chip(const LLRect& box, const std::string& name, bool on, S32 count, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
    const bool over = mDrag == Drag::None && box.pointInRect(x, y);
    if (on)
    {
        AeloRPDraw::rounded(box, 8.f, c.accent, c.accent);
        LLRect inner(box);
        inner.stretch(-1);
        const LLColor4 fill = AurexaProfileDraw::mix(c.raised, c.accent, c.light ? .16f : .26f);
        AeloRPDraw::rounded(inner, 7.f, fill, fill);
    }
    else
    {
        const LLColor4 fill = over ? c.hover : c.raised;
        AeloRPDraw::rounded(box, 8.f, fill, fill);
    }
    const S32 badge = count > 0 ? 18 : 0;
    AeloRPDraw::text(name, box.getCenterX() - badge / 2, box.getCenterY(), c.text, on, box.getWidth() - 12 - badge, 1);
    if (count > 0)
    {
        const LLRect dot(box.mRight - 22, box.getCenterY() + 8, box.mRight - 6, box.getCenterY() - 8);
        AeloRPDraw::rounded(dot, 8.f, c.accent, c.accent);
        AeloRPDraw::text(std::to_string(llmin(count, 99)), dot.getCenterX(), dot.getCenterY(), c.on, true, 16, 1);
    }
    if (click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloAvatarEditor::drawFloaterContent()
{
    clearScrollBars();
    mHits.clear();
    mDoubles.clear();
    mRails.clear();
    mFigureBox = mBodyBox = mListBox = mBeforeBox = LLRect();
    mClipped = false;
    if (isMinimized()) return;
    const bool framed = AeloInventoryFrame::active();
    const LLRect body = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight());
    const S32 left = body.getCenterX() - contentWidth / 2, right = left + contentWidth;
    const S32 middle = middleHeight(body.getHeight(), framed);
    S32 y = body.mTop - padTop;
    drawTabs(LLRect(left, y, right, y - tabsHeight));
    y -= tabsHeight + gap;
    drawFigure(LLRect(left, y, left + leftColumn, y - middle + heightCard + block));
    drawHeight(LLRect(left, y - middle + heightCard, left + leftColumn, y - middle));
    const LLRect area(left + leftColumn + gap, y, right, y - middle);
    const LLRect list = mTab == Tab::Skin ? drawSkin(area) : drawShape(area);
    if (list.getHeight() > 0) drawList(list);
    y -= middle + gap;
    drawFoot(LLRect(left, y, right, y - footHeight));
    y -= footHeight + gap;
    drawButtons(LLRect(left, y, right, y - buttonHeight));
}

void LLFloaterAeloAvatarEditor::drawTabs(const LLRect& row)
{
    const auto c = AeloRPDraw::colors();
    constexpr S32 tabWide = 86, tabHigh = 30, inner = 3, between = 2;
    const LLRect pill(row.mLeft, row.mTop, row.mLeft + inner * 2 + tabWide * 2 + between, row.mBottom);
    AeloRPDraw::rounded(pill, 12.f, c.raised, c.raised);
    AeloMotion::step(mPill, mTab == Tab::Skin ? 1.f : 0.f, AeloMotion::snappy);
    const S32 slide = ll_round(AeloMotion::clamp01(mPill.value) * F32(tabWide + between));
    const S32 top = row.getCenterY() + tabHigh / 2, first = pill.mLeft + inner;
    AeloRPDraw::rounded(LLRect(first + slide, top, first + slide + tabWide, top - tabHigh), 10.f, c.accent, c.accent);
    for (S32 i = 0; i < 2; ++i)
    {
        const LLRect box(first + i * (tabWide + between), top, first + i * (tabWide + between) + tabWide, top - tabHigh);
        const bool on = (mTab == Tab::Skin) == (i == 1);
        AeloRPDraw::text(i == 1 ? "Skin" : "Shape", box.getCenterX(), box.getCenterY(), on ? c.on : c.text, on, tabWide - 8, 1, false);
        if (on) continue;
        // A dot on the other tab while it holds something unsaved.
        if (unsaved(mKits[size_t(i)])) AurexaProfileDraw::ellipse(square(box.mRight - 11, box.mTop - 9, 6), c.accent);
        mHits.push_back({box, [this, i] { pick(i == 1 ? Tab::Skin : Tab::Shape); }});
    }
    AeloRPDraw::text(kit().name, row.mRight, row.getCenterY(), c.muted, false, row.mRight - pill.mRight - gap, 2);
}

void LLFloaterAeloAvatarEditor::drawFigure(const LLRect& card)
{
    const auto c = AeloRPDraw::colors();
    AeloRPDraw::rounded(card, 12.f, c.raised, c.raised);
    const LLRect box(card.mLeft + 10, card.mTop - 14, card.mRight - 10, card.mBottom + 44);
    mFigureBox = LLRect(card.mLeft, card.mTop, card.mRight, card.mBottom + 30);
    // The part being worked on lights up.
    const Kit& which = kit();
    U32 zones = 0;
    if (mTab == Tab::Skin) zones = plateInfo[size_t(llclamp(mOver >= 0 ? mOver : mPlate, 0, plates - 1))].zones;
    else if (mQuery.empty() && !which.onlyChanged) zones = shapeParts[size_t(llclamp(which.group, 0, shapeCount - 1))].zones;
    mFigure.base = AurexaProfileDraw::mix(c.raised, c.text, c.light ? .24f : .34f);
    mFigure.lit = c.accent;
    for (size_t i = 0; i < mGlow.size(); ++i)
    {
        AeloMotion::step(mGlow[i], (zones >> i) & 1u ? 1.f : 0.f, AeloMotion::gentle);
        mFigure.glow[i] = AeloMotion::clamp01(mGlow[i].value);
    }
    // The figure's own space is 100 x 190, y down, as the figure itself draws it.
    const F32 k = AeloBody::Figure::scaleFor(box);
    const F32 originX = F32(box.getCenterX()) - 50.f * k, originY = F32(box.getCenterY()) + 96.f * k;
    mBodyBox = LLRect(box.mLeft, ll_round(originY - 3.f * k), box.mRight, ll_round(originY - 189.f * k));
    // It stands on a ring, and a dot on the ring shows which way it faces.
    AeloMotion::step(mTurn, mAngle, AeloMotion::gentle);
    if (mLive && (mAimNow || std::abs(mTurn.value - mLooked) > .05f)) look();
    const S32 ringX = ll_round(originX + 50.f * k), ringY = ll_round(originY - 191.f * k);
    const S32 radiusX = ll_round(32.f * k), radiusY = llmax(3, ll_round(6.f * k));
    AurexaProfileDraw::ellipse(LLRect(ringX - radiusX, ringY + radiusY, ringX + radiusX, ringY - radiusY), c.rim);
    AurexaProfileDraw::ellipse(LLRect(ringX - radiusX + 2, ringY + radiusY - 2, ringX + radiusX - 2, ringY - radiusY + 2), c.raised);
    const Dot dot = orbit(-mTurn.value);
    const LLRect marker = square(ll_round(originX + dot.x * k), ll_round(originY - dot.y * k), 8);
    const bool behind = dot.y < 191.f;
    if (behind) AurexaProfileDraw::ellipse(marker, c.accent);
    mFigure.draw(box);
    if (!behind) AurexaProfileDraw::ellipse(marker, c.accent);
    if (mBefore)
    {
        const LLRect tag(card.mLeft + 8, card.mTop - 8, card.mLeft + 62, card.mTop - 28);
        AeloRPDraw::rounded(tag, 10.f, c.accent, c.accent);
        AeloRPDraw::text("Before", tag.getCenterX(), tag.getCenterY(), c.on, true, 48, 1);
    }
    const S32 low = card.mBottom + 4;
    button(LLRect(card.mLeft + 6, low + 24, card.mLeft + 30, low), std::string(), Look::Plain, true, [this] { turn(1); }, iconLeft);
    button(LLRect(card.mRight - 30, low + 24, card.mRight - 6, low), std::string(), Look::Plain, true, [this] { turn(-1); }, iconRight);
    AeloRPDraw::text(mTurned ? sideName(mAngle) : "Drag to turn", card.getCenterX(), low + 12, c.muted, false, card.getWidth() - 64, 1);
}

void LLFloaterAeloAvatarEditor::drawHeight(const LLRect& card)
{
    const auto c = AeloRPDraw::colors();
    AeloRPDraw::rounded(card, 12.f, c.raised, c.raised);
    const S32 left = card.mLeft + 10, right = card.mRight - 10;
    const bool valid = isAgentAvatarValid();
    const F32 tall = valid ? gAgentAvatarp->mBodySize.mV[VZ] : 0.f;
    AeloRPDraw::text("Height", left, card.mTop - 17, c.muted, false, 60);
    write(face("Large"), metres(tall), F32(left), F32(card.mTop - 40), c.text, 72);
    AeloRPDraw::text(feet(tall), right, card.mTop - 41, c.muted, false, 60, 2);
    // Female or male is part of the shape, so it needs a shape you may change.
    const Kit& shape = mKits[0];
    const bool male = valid && gAgentAvatarp->getSex() == SEX_MALE, can = shape.wearable && shape.modify && mCopying != 0 && !mBefore;
    const S32 wide = (right - left - 4) / 2, top = card.mBottom + 36;
    button(LLRect(left, top, left + wide, top - 26), "Female", male ? Look::Quiet : Look::Chosen, male ? can : true,
        male ? std::function<void()>([this] { setMale(false); }) : std::function<void()>());
    button(LLRect(right - wide, top, right, top - 26), "Male", male ? Look::Chosen : Look::Quiet, male ? true : can,
        male ? std::function<void()>() : std::function<void()>([this] { setMale(true); }));
}

// The Shape tab: nine parts, a search across all of them, then the sliders.
LLRect LLFloaterAeloAvatarEditor::drawShape(const LLRect& area)
{
    Kit& shape = mKits[0];
    mOver = -1;
    if (shape.wearable && !shape.modify)
    {
        if (mSearchField && mSearchField->getVisible()) mSearchField->setVisible(false);
        lockCard(area, "This shape is no-modify", "It came locked, so it stays as it is.", "Wear one you can modify to edit it here.");
        return LLRect();
    }
    const bool searching = !mQuery.empty();
    const S32 wide = (area.getWidth() - 2 * chipGap) / 3;
    S32 y = area.mTop;
    for (S32 i = 0; i < shapeCount; ++i)
    {
        const S32 column = i % 3, x = area.mLeft + column * (wide + chipGap), top = y - (i / 3) * (chipHeight + chipGap);
        chip(LLRect(x, top, column == 2 ? area.mRight : x + wide, top - chipHeight), shapeParts[i].name,
            !searching && !shape.onlyChanged && shape.group == i, changes(shape, i), [this, i] { choose(i); });
    }
    y -= 3 * chipHeight + 2 * chipGap + block;
    const LLRect search(area.mLeft, y, area.mRight, y - searchHeight);
    if (mSearchField)
    {
        if (mSearchField->getRect() != search) mSearchField->setShape(search);
        if (!mSearchField->getVisible()) mSearchField->setVisible(true);
    }
    y -= searchHeight + block;
    return LLRect(area.mLeft, y, area.mRight, area.mBottom);
}

// The Skin tab: its three pictures, files to try on them, then the sliders.
LLRect LLFloaterAeloAvatarEditor::drawSkin(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    Kit& skin = mKits[1];
    if (mSearchField && mSearchField->getVisible()) mSearchField->setVisible(false);
    if (skin.wearable && !skin.modify)
    {
        mOver = -1;
        lockCard(area, "This skin is no-modify", "It came locked, so it stays as it is.", "Wear one you can modify to edit it here.");
        return LLRect();
    }
    const bool can = skin.wearable && skin.modify && mCopying != 1 && !mBefore;
    const S32 going = sending(), waiting = previews(), done = uploadedCount();
    S32 mouseX = 0, mouseY = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mouseX, &mouseY);
    const S32 wide = (area.getWidth() - (plates - 1) * plateGap) / plates;
    S32 y = area.mTop;
    mOver = -1;
    for (S32 i = 0; i < plates; ++i)
    {
        const S32 x = area.mLeft + i * (wide + plateGap);
        if (LLRect(x, y, x + wide, y - plateHeight).pointInRect(mouseX, mouseY)) mOver = i;
    }
    for (S32 i = 0; i < plates; ++i)
    {
        const S32 x = area.mLeft + i * (wide + plateGap);
        drawPlate(i, LLRect(x, y, i == plates - 1 ? area.mRight : x + wide, y - plateHeight), can);
    }
    y -= plateHeight + plateWords + block;
    const S32 tryWide = ll_round(F32(area.getWidth() - block) * 1.25f / 2.25f);
    button(LLRect(area.mLeft, y, area.mLeft + tryWide, y - pickHeight), "Try my files", Look::Accent, can && going == 0,
        [this] { tryFiles(-1); }, iconFolder);
    button(LLRect(area.mLeft + tryWide + block, y, area.mRight, y - pickHeight), "From inventory", Look::Quiet, can && going == 0,
        [this] { fromInventory(mPlate); });
    y -= pickHeight + block;
    if (going > 0 || waiting > 0 || done > 0)
    {
        // Previews are yours alone until they are uploaded, and uploads are not kept until the skin is saved.
        const LLRect bar(area.mLeft, y, area.mRight, y - barHeight);
        AeloRPDraw::rounded(bar, 10.f, c.soft, c.soft);
        if (going > 0)
            AeloRPDraw::text("Uploading\xE2\x80\xA6 keep this window open", bar.mLeft + 12, bar.getCenterY(), c.text, false, bar.getWidth() - 24);
        else if (waiting > 0)
        {
            const std::string label = uploadLabel(waiting, uploadCost());
            const LLRect go(bar.mRight - 6 - AeloRPDraw::textWidth(label, true) - 24, bar.mTop - 6, bar.mRight - 6, bar.mBottom + 6);
            button(go, label, Look::Accent, can, [this] { upload(); });
            AeloRPDraw::text(onlyYou(waiting), bar.mLeft + 12, bar.getCenterY(), c.text, false, go.mLeft - bar.mLeft - 20);
        }
        else AeloRPDraw::text(uploadedLine(done), bar.mLeft + 12, bar.getCenterY(), c.text, false, bar.getWidth() - 24);
        y -= barHeight + block;
    }
    const S32 toneWide = (area.getWidth() - (skinCount - 1) * chipGap) / skinCount;
    for (S32 i = 0; i < skinCount; ++i)
    {
        const S32 x = area.mLeft + i * (toneWide + chipGap);
        chip(LLRect(x, y, i == skinCount - 1 ? area.mRight : x + toneWide, y - toneHeight), skinParts[i].name,
            !skin.onlyChanged && skin.group == i, changes(skin, i), [this, i] { choose(i); });
    }
    y -= toneHeight + block;
    return LLRect(area.mLeft, y, area.mRight, area.mBottom);
}

void LLFloaterAeloAvatarEditor::drawPlate(S32 index, const LLRect& box, bool can)
{
    const auto c = AeloRPDraw::colors();
    const Plate& plate = mPlates[size_t(index)];
    const Kit& skin = mKits[1];
    const bool chosen = mPlate == index, over = mOver == index && mDrag == Drag::None, going = plate.send != Send::None;
    if (chosen || over)
    {
        LLRect ring(box);
        ring.stretch(2);
        const LLColor4 ink = c.accent % (chosen ? 1.f : .55f);
        AeloRPDraw::rounded(ring, 12.f, ink, ink);
    }
    AeloRPDraw::rounded(box, 10.f, c.side, c.side);
    // A locked skin never gets here: its tab is the padlock card. No skin yet means it is still loading.
    if (skin.wearable && skin.modify)
    {
        LLUUID id = plate.shown;
        if (plate.preview && plate.unit.notNull())
            if (const LLUUID live = LLLocalBitmapMgr::getInstance()->getWorldID(plate.unit); live.notNull()) id = live;
        LLViewerFetchedTexture* picture = id.notNull() ?
            LLViewerTextureManager::getFetchedTexture(id, FTT_DEFAULT, true, LLGLTexture::BOOST_PREVIEW) : nullptr;
        if (picture)
        {
            picture->addTextureStats(256.f * 256.f);
            if (picture->hasGLTexture() && picture->getFullWidth() > 0 && picture->getFullHeight() > 0)
                AeloRPDraw::rounded(box, 10.f, LLColor4::white, LLColor4::white, picture,
                    AurexaProfileDraw::cover(picture->getFullWidth(), picture->getFullHeight(), box.getWidth(), box.getHeight()));
        }
    }
    if (going)
    {
        const LLColor4 veil = LLColor4::black % .5f;
        AeloRPDraw::rounded(box, 10.f, veil, veil);
        spinner(box.getCenterX(), box.getCenterY(), mNow, LLColor4::white);
    }
    else if (plate.preview)
    {
        const LLRect pill(box.mLeft + 6, box.mTop - 6, box.mLeft + 78, box.mTop - 24);
        const LLColor4 veil = LLColor4::black % .6f;
        AeloRPDraw::rounded(pill, 9.f, veil, veil);
        const F32 pulse = AeloMotion::reduced() ? 1.f : .55f + .45f * F32(std::sin(mNow * 3.2));
        AurexaProfileDraw::ellipse(square(pill.mLeft + 10, pill.getCenterY(), 7), c.good % pulse);
        AeloRPDraw::text("Preview", pill.mLeft + 18, pill.getCenterY(), LLColor4::white, true, 54);
    }
    else if (plate.asset.notNull() && plate.shown == plate.asset && plate.shown != plate.saved)
    {
        const LLRect disc = square(box.mRight - 15, box.mBottom + 15, 20);
        AurexaProfileDraw::ellipse(disc, c.good);
        LLRect tick(disc);
        tick.stretch(-4);
        AeloRPDraw::icon(std::string(iconTick), tick, inkOn(c, c.good), 2.f);
    }
    const S32 nameY = box.mBottom - 14, noteY = nameY - 15;
    const bool removable = plate.preview && !going && can;
    AeloRPDraw::text(plateInfo[index].name, box.mLeft + 2, nameY, c.text, true, box.getWidth() - (removable ? 24 : 4));
    if (removable)
        button(LLRect(box.mRight - 18, nameY + 9, box.mRight, nameY - 9), std::string(), Look::Plain, true, [this, index] { dropPreview(index); },
            iconCross);
    const bool trouble = !going && !plate.note.empty();
    const std::string note = !skin.wearable || !skin.modify ? "Loading\xE2\x80\xA6" : going ? "Uploading\xE2\x80\xA6" : trouble ? plate.note :
        plate.preview ? plate.file :
        plate.shown == plate.saved ? "In your skin" : plate.asset.notNull() && plate.shown == plate.asset ? "Uploaded" : "From inventory";
    AeloRPDraw::text(note, box.mLeft + 2, noteY, trouble ? c.warn : c.muted, false, box.getWidth() - 4);
    mHits.push_back({box, [this, index] { choosePlate(index); }});
    if (can && !going) mDoubles.push_back({box, [this, index] { tryFiles(index); }});
}

void LLFloaterAeloAvatarEditor::drawList(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    mListBox = area;
    Kit& which = kit();
    const std::vector<Slider*> list = rows();
    if (area.getHeight() < 24) return;
    if (list.empty())
    {
        const bool searching = mTab == Tab::Shape && !mQuery.empty();
        const std::string words = !which.wearable ? "Still loading\xE2\x80\xA6" :
            searching ? "No slider matches \xE2\x80\x9C" + mQuery + "\xE2\x80\x9D" :
            which.onlyChanged ? "Nothing changed yet" : "Nothing to change here";
        AeloRPDraw::text(words, area.getCenterX(), area.getCenterY(), c.muted, false, area.getWidth() - 24, 1);
        if (mEditing >= 0) cancelValue();
        return;
    }
    const bool can = which.wearable && which.modify && mCopying != indexOf(which);
    const S32 all = S32(list.size()) * (rowHeight + rowGap) - rowGap;
    which.scroll = clampScroll(which.scroll, all, area.getHeight());
    bool editing = false;
    {
        LLLocalClipRect clip(area);
        mClip = area;
        mClipped = true;
        S32 top = area.mTop + which.scroll;
        for (Slider* slider : list)
        {
            const LLRect row(area.mLeft, top, area.mRight - 14, top - rowHeight);
            top -= rowHeight + rowGap;
            if (row.mBottom > area.mTop || row.mTop < area.mBottom)
            {
                slider->placed = false; // off the list: its knob starts in place when it comes back
                continue;
            }
            editing = drawRow(*slider, row, area, can) || editing;
        }
        mClipped = false;
    }
    scrollBar(area, area.mRight - 5, llmax(0, all - area.getHeight()), which.scroll, c.text);
    if (mEditing >= 0 && !editing) cancelValue(); // the row being typed in is no longer on the list
}

// One slider: its name and number, its rail, and what each end means.
bool LLFloaterAeloAvatarEditor::drawRow(Slider& slider, const LLRect& row, const LLRect& area, bool can)
{
    const auto c = AeloRPDraw::colors();
    const F32 fade = can ? 1.f : .55f;
    const bool live = can && !mBefore, moved = changed(slider.mine, slider.saved, slider.lowWeight, slider.highWeight);
    const S32 value = shown(mBefore ? slider.saved : slider.mine, slider.lowWeight, slider.highWeight);
    const S32 id = slider.id;

    const LLRect number(row.mRight - 42, row.mTop, row.mRight, row.mTop - 22);
    S32 nameRight = number.mLeft - 8;
    if (moved && live)
    {
        const LLRect back(number.mLeft - 28, row.mTop, number.mLeft - 4, row.mTop - 22);
        nameRight = back.mLeft - 6;
        button(back, std::string(), Look::Plain, true, [this, id] { reset(id); }, iconBack);
    }
    AeloRPDraw::text(slider.name, row.mLeft, row.mTop - 11, c.text % fade, false, nameRight - row.mLeft);
    const bool typing = mEditing == id && live;
    AeloRPDraw::rounded(number, 6.f, c.raised % fade, c.raised % fade);
    if (!typing)
    {
        AeloRPDraw::text(std::to_string(value), number.getCenterX(), number.getCenterY(), (moved ? c.accent : c.text) % fade, true, 38, 1);
        LLRect reach(number);
        reach.intersectWith(area);
        if (live && reach.getWidth() > 0 && reach.getHeight() > 0) mHits.push_back({reach, [this, id] { editValue(id); }});
    }

    const LLRect rail(row.mLeft, row.mTop - 24, row.mRight, row.mTop - 44);
    const S32 centerY = rail.getCenterY();
    const F32 target = knobAt(F32(value), rail.getWidth());
    if (!slider.placed || mHeldRail == id) slider.knob.snap(target);
    else AeloMotion::step(slider.knob, target, AeloMotion::snappy);
    slider.placed = true;
    const S32 knob = rail.mLeft + ll_round(slider.knob.value);
    AeloRPDraw::rounded(LLRect(rail.mLeft, centerY + 3, rail.mRight, centerY - 3), 3.f, c.track % fade, c.track % fade);
    AeloRPDraw::rounded(LLRect(rail.mLeft, centerY + 3, llmax(rail.mLeft + 6, knob), centerY - 3), 3.f, c.accent % fade, c.accent % fade);
    if (moved)
    {
        // A mark where it was when you last saved.
        const S32 mark = rail.mLeft + ll_round(knobAt(F32(shown(slider.saved, slider.lowWeight, slider.highWeight)), rail.getWidth()));
        gl_rect_2d(mark - 1, centerY + 8, mark + 1, centerY - 8, c.text % (.5f * fade));
    }
    if (mHeldRail == id) AurexaProfileDraw::ellipse(square(knob, centerY, 26), c.accent % .22f);
    AurexaProfileDraw::ellipse(square(knob, centerY, 16), c.accent % fade);
    AurexaProfileDraw::ellipse(square(knob, centerY, 8), inkOn(c, c.accent) % fade);
    if (live)
    {
        LLRect grab(rail);
        grab.intersectWith(area);
        if (grab.getWidth() > 0 && grab.getHeight() > 0) mRails.push_back({grab, id});
    }

    const S32 half = row.getWidth() / 2 - 6;
    AeloRPDraw::text(slider.low, row.mLeft, row.mBottom + 8, c.muted % fade, false, half);
    AeloRPDraw::text(slider.high, row.mRight, row.mBottom + 8, c.muted % fade, false, half, 2);

    if (!typing || !mValueField) return false;
    if (number.mTop > area.mTop || number.mBottom < area.mBottom) return false; // half off the list: typing ends
    if (mValueField->getRect() != number) mValueField->setShape(number);
    if (!mValueField->getVisible())
    {
        mValueField->setVisible(true);
        mValueField->setFocus(true);
        mValueField->selectAll();
    }
    return true;
}

void LLFloaterAeloAvatarEditor::drawFoot(const LLRect& row)
{
    const auto c = AeloRPDraw::colors();
    Kit& which = kit();
    const S32 count = changes(which, everyGroup);
    const std::string label = changesLabel(count);
    S32 x = row.mLeft;
    const S32 wide = AeloRPDraw::textWidth(label, false) + 22;
    button(LLRect(x, row.mTop, x + wide, row.mBottom), label, which.onlyChanged ? Look::Chosen : Look::Quiet, count > 0 || which.onlyChanged,
        [this]
        {
            Kit& mine = kit();
            cancelValue();
            mine.onlyChanged = !mine.onlyChanged;
            mine.scroll = 0;
        });
    x += wide + block;
    const bool can = which.modify && !which.history.empty() && mCopying != indexOf(which) && !mBefore;
    button(LLRect(x, row.mTop, x + 66, row.mBottom), "Undo", Look::Quiet, can, [this] { undo(); }, iconBack);
    x += 66 + block;
    // Held down, not clicked: the press is taken in handleMouseDown.
    const bool any = unsaved(mKits[0]) || unsaved(mKits[1]);
    const std::string hold = "Hold to see before";
    const LLRect before(row.mRight - AeloRPDraw::textWidth(hold, false) - 44, row.mTop, row.mRight, row.mBottom);
    button(before, hold, mBefore ? Look::Chosen : Look::Quiet, any, [] {}, iconEye);
    if (any) mBeforeBox = before;
    const F32 left = F32(saidSeconds - (mNow - mSaidAt));
    if (!mSaid.empty() && left > 0.f)
        AeloRPDraw::text(mSaid, (x + before.mLeft - block) / 2, row.getCenterY(), c.muted % AeloMotion::clamp01(left * 2.f), false,
            before.mLeft - block - x, 1);
}

void LLFloaterAeloAvatarEditor::drawButtons(const LLRect& row)
{
    const auto c = AeloRPDraw::colors();
    if (mAskClose)
    {
        // Closing puts back whatever was not saved, so it asks first.
        constexpr S32 wide = 124;
        AeloRPDraw::text("Close without saving?", row.mLeft + 4, row.getCenterY(), c.text, true, row.getWidth() - 2 * wide - 2 * block - 8, 0, false);
        button(LLRect(row.mRight - 2 * wide - block, row.mTop, row.mRight - wide - block, row.mBottom), "Keep editing", Look::Quiet, true,
            [this] { mAskClose = false; }, nullptr, false);
        button(LLRect(row.mRight - wide, row.mTop, row.mRight, row.mBottom), "Close", Look::Accent, true,
            [this]
            {
                mAskClose = false;
                closeFloater();
            }, nullptr, false);
        return;
    }
    Kit& which = kit();
    const bool waiting = mCopying == indexOf(which), held = blocked(which), skin = which.type == LLWearableType::WT_SKIN;
    const S32 space = row.getWidth() - 2 * block;
    const S32 first = ll_round(F32(space) / 3.7f), second = ll_round(F32(space) * 1.2f / 3.7f);
    const bool canRevert = which.wearable && which.modify && !waiting && !mBefore && unsaved(which) && !(skin && sending() > 0);
    button(LLRect(row.mLeft, row.mTop, row.mLeft + first, row.mBottom), "Revert", Look::Quiet, canRevert, [this] { revert(); }, nullptr, false);
    const bool canCopy = which.wearable && mCopying < 0 && !mBefore && canSaveCopy(which.modify, which.copy, held, held);
    const S32 middle = row.mLeft + first + block;
    button(LLRect(middle, row.mTop, middle + second, row.mBottom), waiting ? "Saving\xE2\x80\xA6" : "Save as new", Look::Quiet, canCopy,
        [this] { saveCopy(); }, nullptr, false);
    const bool canSaveNow = !mBefore && (savable(mKits[0]) || savable(mKits[1]));
    button(LLRect(middle + second + block, row.mTop, row.mRight, row.mBottom), skin && held && !savable(mKits[0]) ? "Upload to save" : "Save",
        Look::Accent, canSaveNow, [this] { save(); }, nullptr, false);
}

// ---------------------------------------------------------------- mouse and keys
void LLFloaterAeloAvatarEditor::slide(S32 x)
{
    Kit& which = kit();
    for (const auto& rail : mRails)
    {
        if (rail.id != mHeldRail) continue;
        Slider* slider = find(which, rail.id);
        if (!slider) return;
        const F32 was = slider->mine;
        // One drag is one step to undo, however far it goes.
        put(which, *slider, valueAt(x - rail.box.mLeft, rail.box.getWidth()), !mNoted);
        if (slider->mine != was) mNoted = true;
        return;
    }
}

bool LLFloaterAeloAvatarEditor::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (mEditing >= 0 && !(mValueField && mValueField->getRect().pointInRect(x, y))) commitValue();
    if (grabScrollBar(x, y)) return true;
    if (mBeforeBox.pointInRect(x, y))
    {
        bringToFront(x, y);
        gFocusMgr.setKeyboardFocus(this);
        mDrag = Drag::Before;
        gFocusMgr.setMouseCapture(this);
        seeBefore(true);
        return true;
    }
    if (mListBox.pointInRect(x, y))
        for (const auto& rail : mRails)
        {
            if (!rail.box.pointInRect(x, y)) continue;
            bringToFront(x, y);
            gFocusMgr.setKeyboardFocus(this);
            mDrag = Drag::Rail;
            mHeldRail = rail.id;
            mNoted = false;
            gFocusMgr.setMouseCapture(this);
            slide(x);
            return true;
        }
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->box.pointInRect(x, y)) continue;
        const auto click = it->click;
        bringToFront(x, y);
        gFocusMgr.setKeyboardFocus(this); // not setFocus: that would hand every click to the search field
        click();
        return true;
    }
    if (mFigureBox.pointInRect(x, y))
    {
        bringToFront(x, y);
        gFocusMgr.setKeyboardFocus(this);
        mDrag = Drag::Figure;
        mTurning = false;
        mGrabX = x;
        mGrabAngle = mAngle;
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloAvatarEditor::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (mDrag == Drag::None) return LLAeloScrollFloater::handleMouseUp(x, y, mask);
    const bool clicked = mDrag == Drag::Figure && !mTurning;
    if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr); // ends the drag in onMouseCaptureLost
    else onMouseCaptureLost();
    if (clicked) clickFigure(y);
    return true;
}

void LLFloaterAeloAvatarEditor::onMouseCaptureLost()
{
    if (mBefore) seeBefore(false);
    mDrag = Drag::None;
    mHeldRail = -1;
    mTurning = false;
    LLAeloScrollFloater::onMouseCaptureLost();
}

bool LLFloaterAeloAvatarEditor::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    if (!isMinimized())
    {
        for (auto it = mDoubles.rbegin(); it != mDoubles.rend(); ++it)
        {
            if (!it->box.pointInRect(x, y)) continue;
            const auto click = it->click;
            click();
            return true;
        }
        if (mFigureBox.pointInRect(x, y))
        {
            mAngle = frontOf(mAngle); // faces you again
            return true;
        }
    }
    return handleMouseDown(x, y, mask);
}

bool LLFloaterAeloAvatarEditor::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    if (mDrag != Drag::None && hasMouseCapture())
    {
        if (mDrag == Drag::Rail) slide(x);
        else if (mDrag == Drag::Figure)
        {
            if (!mTurning && std::abs(x - mGrabX) >= dragStarts) mTurning = true;
            if (mTurning)
            {
                // The figure follows the pointer, like something turned by hand.
                mAngle = mGrabAngle - F32(x - mGrabX) * dragTurn;
                mTurn.snap(mAngle);
                mTurned = true;
            }
        }
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    bool hot = mBeforeBox.pointInRect(x, y) || mFigureBox.pointInRect(x, y);
    if (!hot && mListBox.pointInRect(x, y))
        for (const auto& rail : mRails) hot = hot || rail.box.pointInRect(x, y);
    for (const auto& hit : mHits) hot = hot || hit.box.pointInRect(x, y);
    if (hot)
    {
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloAvatarEditor::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling() || mDrag != Drag::None) return true;
    if (mListBox.pointInRect(x, y))
    {
        if (mEditing >= 0) commitValue();
        kit().scroll += clicks * 34;
        return true;
    }
    return LLFloater::handleScrollWheel(x, y, clicks);
}

bool LLFloaterAeloAvatarEditor::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    const bool searching = mSearchField && mSearchField->hasFocus();
    if (mask == MASK_NONE && key == KEY_ESCAPE)
    {
        if (mEditing >= 0)
        {
            cancelValue();
            return true;
        }
        if (mAskClose)
        {
            mAskClose = false;
            return true;
        }
        if (searching && !mQuery.empty())
        {
            mQuery.clear();
            mSearchField->setText(LLStringUtil::null);
            return true;
        }
    }
    if (mask == MASK_NONE && key == KEY_RETURN)
    {
        if (mEditing >= 0)
        {
            commitValue();
            return true;
        }
        if (searching)
        {
            gFocusMgr.setKeyboardFocus(this);
            return true;
        }
    }
    if (mask == MASK_CONTROL && key == 'Z' && !searching && mEditing < 0)
    {
        undo();
        return true;
    }
    return LLAeloScrollFloater::handleKeyHere(key, mask);
}
