// SPDX-License-Identifier: LGPL-2.1-only
// Rig Preview: try a model on your avatar before uploading it. Rigged DAE,
// GLB and glTF files are read by Upload Model's own loaders; OBJ files hold no
// bones, so they are pinned to a bone you choose. Every label, card and switch
// here is drawn; the XML only holds transparent hit targets placed by layout().
#include "llviewerprecompiledheaders.h"

#include "llpanelrprigpreview.h"
#include "llrprigavatarsnapshot.h"
#include "llrprigformats.h"
#include "llrprigimport.h"
#include "llrprigbodycomposition.h"
#include "llrplocalbodymask.h"

#include "llagent.h"
#include "llappearancemgr.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "fsyspath.h"
#include "llfile.h"
#include "lljoint.h"
#include "llsdutil.h"
#include "llfloatermodelpreview.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "lllineeditor.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llsliderctrl.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "llui.h"
#include "llviewercontrol.h"
#include "llviewermenufile.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llrender2dutils.h"
#include "workqueue.h"

#include <array>
#include <map>
#include <set>
#include <sstream>
#include <tuple>
#include <unordered_set>

using namespace RPRigPreview;

namespace
{
LLHandle<LLView> previewTab;
constexpr std::string_view fileDropPrefix = "aelo-files-v1\n";
constexpr std::array<const char*, 4> partFields{{"part_head", "part_body", "part_hands", "part_feet"}};
constexpr std::array<const char*, 4> partNames{{"System head", "System body", "System hands", "System feet"}};
constexpr S32 titleHeight = 52, railWidth = 56;

struct MotionChip { Motion motion; const char* label; };
constexpr std::array<MotionChip, 7> motionChips{{{Motion::Stand, "Stand"}, {Motion::FingerWiggle, "Fingers"}, {Motion::Run, "Run"},
    {Motion::JumpingJacks, "Jumping jacks"}, {Motion::TPose, "T-pose"}, {Motion::APose, "A-pose"}, {Motion::MyPose, "My pose"}}};
constexpr std::array<std::pair<const char*, View>, 5> cameraChips{{{"Front", View::Front}, {"Side", View::Left},
    {"Back", View::Back}, {"Hands", View::Hands}, {"Feet", View::Feet}}};
constexpr std::array<std::pair<const char*, const char*>, 6> pinChips{{{"Head", "mHead"}, {"Chest", "mChest"}, {"Pelvis", "mPelvis"},
    {"Left hand", "mWristLeft"}, {"Right hand", "mWristRight"}, {"Feet", "mFootLeft"}}};
constexpr std::array<const char*, 4> lightNames{{"Studio light", "Daylight", "Flat light", "High contrast"}};

LLUUID previewOutfit()
{
    const auto outfit = LLAppearanceMgr::instance().getBaseOutfitUUID();
    return outfit.notNull() ? outfit : LLAppearanceMgr::instance().getCOF();
}

bool animated(Motion motion)
{
    // Every motion moves except the held poses (standing, T, A and your own pose).
    return motion != Motion::Stand && motion != Motion::TPose && motion != Motion::APose && motion != Motion::MyPose;
}

View handView(Hand hand)
{
    return hand == Hand::Left ? View::LeftHand : hand == Hand::Right ? View::RightHand : View::Hands;
}

// "cam_0", "motion_3": a numbered control's name.
std::string numbered(const char* prefix, std::size_t index) { return prefix + std::to_string(index); }

std::string fileName(const std::string& path)
{
    const auto slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// Word-wraps text to a width with the redesign's small font.
std::vector<std::string> wrap(const std::string& text, S32 width, bool bold = false)
{
    std::vector<std::string> lines;
    std::string line, word;
    std::istringstream words(text);
    while (words >> word)
    {
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && AeloRPDraw::textWidth(candidate, bold) > width) { lines.push_back(line); line = word; }
        else line = candidate;
    }
    if (!line.empty()) lines.push_back(line);
    if (lines.empty()) lines.emplace_back();
    return lines;
}

// Things drawn in the inspector, worked out by layout() and painted by draw().
enum class ItemKind { Heading, Tile, Bar, Check, Card, Switch, Link, Note, Chip, Label, BoneRow };
struct Item
{
    ItemKind kind;
    LLRect box;
    std::string text, value, button;
    std::vector<std::string> lines;
    int tone = 0; // 0 neutral, 1 good, 2 warning, 3 problem
    float fraction = 0.f;
    bool on = false, enabled = true;
    int joint = -1;
};
std::vector<Item> inspector;
std::vector<std::pair<LLRect, int>> boneHits;
LLRect scrubTrack, dropCard;
}

class LLRigPreviewViewport final : public LLPanel
{
public:
    LLRigPreviewViewport(const Params& params, Renderer& renderer, LLPanelRPRigPreview& owner)
        : LLPanel(params), mRenderer(renderer), mOwner(owner) {}

    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        mX = mStartX = x;
        mY = mStartY = y;
        gFocusMgr.setMouseCapture(this);
        return true;
    }

    bool handleMouseUp(S32 x, S32 y, MASK) override
    {
        if (!hasMouseCapture()) return true;
        gFocusMgr.setMouseCapture(nullptr);
        // A click without a drag picks a bone in the weights view.
        if (std::abs(x - mStartX) + std::abs(y - mStartY) < 4) mOwner.stageClicked(x, y);
        return true;
    }

    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (hasMouseCapture())
        {
            if (mask & MASK_SHIFT) mRenderer.pan(F32(x - mX), F32(y - mY));
            else mRenderer.orbit(F32(x - mX), F32(y - mY));
            mX = x;
            mY = y;
        }
        return true;
    }

    bool handleScrollWheel(S32, S32, S32 clicks) override
    {
        mRenderer.zoom(clicks);
        return true;
    }

    void show(const Rig& rig, Motion motion, Hand hand, F32 phase)
    {
        mRig = &rig;
        mMotion = motion;
        mHand = hand;
        mPhase = phase;
    }

    void draw() override
    {
        if (mRig) mRenderer.draw(getRect().getWidth(), getRect().getHeight(), *mRig, mMotion, mHand, mPhase);
        LLPanel::draw();
    }

private:
    Renderer& mRenderer;
    LLPanelRPRigPreview& mOwner;
    const Rig* mRig = nullptr;
    Motion mMotion = Motion::Stand;
    Hand mHand = Hand::Both;
    F32 mPhase = 0.f;
    S32 mX = 0, mY = 0, mStartX = 0, mStartY = 0;
};

LLPanelRPRigPreview::~LLPanelRPRigPreview()
{
    if (mCancel) mCancel->store(true);
    if ((mViewport && mViewport->hasMouseCapture()) || hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
}

void LLPanelRPRigPreview::addTab(LLTabContainer& tabs)
{
    if (!gSavedSettings.getBOOL("AeloRigPreviewEnabled")) return;
    auto panel = std::make_unique<LLPanelRPRigPreview>(LLPanel::Params());
    if (!panel->buildFromFile("panel_rprigpreview.xml")) return;
    previewTab = panel->getHandle();
    tabs.addTabPanel(LLTabContainer::TabPanelParams().panel(panel.release()).label("Rig Preview"));
}

bool LLPanelRPRigPreview::postBuild()
{
    auto* host = getChild<LLPanel>("viewport_host");
    mViewport = new LLRigPreviewViewport(LLPanel::Params(), mRenderer, *this);
    host->addChild(mViewport);
    mViewport->setShape(host->getLocalRect());
    mViewport->setFollowsAll();
    mRenderer.background = Background::Gradient;
    mRenderer.skeleton = false;
    mRenderer.overlayWorn = true;

    const auto click = [this](const std::string& name, auto callback)
    {
        getChild<LLButton>(name)->setClickedCallback([this, callback](LLUICtrl*, const LLSD&) { callback(); layout(); });
    };
    click("body_you", [this] { if (!mSelf) { mSelf = true; refreshRig(); } });
    click("body_standard", [this] { if (mSelf) { mSelf = false; refreshRig(); } });
    click("open_file", [this] { browse(); });
    click("choose_file", [this] { browse(); });
    click("clear_file", [this] { clearModel(); });
    click("upload_model", [] { LLFloaterModelPreview::showModelPreview(); });
    click("t_skeleton", [this] { mRenderer.skeleton = !mRenderer.skeleton; mRenderer.invalidate(); });
    click("t_weights", [this]
    {
        mMode = mMode == Mode::Weights ? Mode::Look : Mode::Weights;
        if (mMode == Mode::Weights && mSelectedBone < 0 && !mBones.empty()) mSelectedBone = mBones.front().joint;
        mRenderer.weightJoint = mMode == Mode::Weights ? mSelectedBone : -1;
        mRenderer.invalidate();
    });
    click("t_wireframe", [this] { mRenderer.wireframe = !mRenderer.wireframe; mRenderer.invalidate(); });
    click("t_light", [this]
    {
        mLighting = (mLighting + 1) % 4;
        mRenderer.lighting = Lighting(mLighting);
        mRenderer.invalidate();
        toast(lightNames[std::size_t(mLighting)]);
    });
    click("t_reset", [this] { setView(mView); });
    for (std::size_t i = 0; i < cameraChips.size(); ++i)
        click(numbered("cam_", i), [this, i] { setView(cameraChips[i].second); });
    for (std::size_t i = 0; i < motionChips.size(); ++i)
        click(numbered("motion_", i), [this, i] { setMotion(motionChips[i].motion); });
    for (int i = 0; i < 3; ++i)
        click(numbered("hand_", i), [this, i] { mHand = Hand(i); setView(handView(mHand)); });
    click("play", [this]
    {
        if (!animated(mMotion)) setMotion(Motion::Run);
        else mPlaying = !mPlaying;
        mLastTick = 0.;
    });
    click("speed", [this] { mSpeed = mSpeed < .75f ? 1.f : mSpeed < 1.5f ? 2.f : .5f; });
    click("sw_meshbody", [this] { mUseMeshBody = !mUseMeshBody; applyBodyParts(false); });
    click("sw_outfit", [this]
    {
        mShowOutfit = !mShowOutfit;
        getChild<LLCheckBoxCtrl>("show_wear")->setValue(mShowOutfit);
        getChild<LLScrollListCtrl>("wear_items")->setVisible(mShowOutfit);
        applyBodyParts(false);
    });
    click("sw_offsets", [this] { mOffsets = !mOffsets; refreshRig(); });
    click("sw_jointpos", [this] { mUseJointPositions = !mUseJointPositions; updateShownRig(); });
    click("choose_parts", [this] { mPartsOpen = !mPartsOpen; });
    click("show_unweighted", [this]
    {
        mMode = Mode::Weights;
        if (mSelectedBone < 0 && !mBones.empty()) mSelectedBone = mBones.front().joint;
        mRenderer.weightJoint = mSelectedBone;
        mRenderer.invalidate();
    });
    for (std::size_t i = 0; i < pinChips.size(); ++i)
        click(numbered("pin_", i), [this, i]
        {
            mPinBone = mStandard.find(pinChips[i].second);
            getChild<LLComboBox>("pin_bone")->setValue(LLSD(mPinBone));
            showModel(false);
        });
    for (std::size_t i = 0; i < 4; ++i)
        click(numbered("recent_", i), [this, i]
        {
            const auto files = recentFiles();
            if (i < files.size()) load(files[i]);
        });
    getChild<LLComboBox>("pin_bone")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        mPinBone = control->getValue().asInteger();
        showModel(false);
        layout();
    });
    for (const char* slider : {"pin_raise", "pin_turn", "pin_size"})
        getChild<LLSliderCtrl>(slider)->setCommitCallback([this](LLUICtrl*, const LLSD&) { showModel(false); });
    getChild<LLLineEditor>("bone_search")->setKeystrokeCallback([this](LLLineEditor*, void*) { mBoneScroll = 0; layout(); }, nullptr);

    // The body-parts card (kept from the earlier design: it already works).
    for (const auto* field : partFields)
        getChild<LLComboBox>(field)->setCommitCallback([this](LLUICtrl*, const LLSD&) { applyBodyParts(true); });
    for (const auto* field : {"part_default_feet", "standard_head", "standard_torso", "standard_left_hand", "standard_right_hand",
                              "standard_left_foot", "standard_right_foot", "standard_extremities"})
        getChild<LLCheckBoxCtrl>(field)->setCommitCallback([this](LLUICtrl*, const LLSD&) { applyBodyParts(true); });
    getChild<LLCheckBoxCtrl>("show_wear")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        mShowOutfit = control->getValue().asBoolean();
        getChild<LLScrollListCtrl>("wear_items")->setVisible(mShowOutfit);
        applyBodyParts(false);
        layout();
    });
    auto* wear = getChild<LLScrollListCtrl>("wear_items");
    wear->setCommitOnSelectionChange(true);
    wear->setCommitCallback([this](LLUICtrl*, const LLSD&) { applyBodyParts(false); });
    getChild<LLCheckBoxCtrl>("show_wear")->setValue(true);
    mBuilt = true;
    layout();
    return true;
}

// ---- Your avatar ---------------------------------------------------------

void LLPanelRPRigPreview::refreshRig()
{
    if (mStandard.joints().empty() && !mStandard.loadStandard())
    {
        toast("The bundled skeleton could not be loaded.");
        return;
    }
    if (getChild<LLComboBox>("pin_bone")->getItemCount() == 0)
    {
        auto* picker = getChild<LLComboBox>("pin_bone");
        for (std::size_t i = 0; i < mStandard.joints().size(); ++i)
        {
            const auto& joint = mStandard.joints()[i];
            if (!joint.volume) picker->add(joint.name, LLSD(S32(i)));
        }
    }
    mCapturedSelf = mSelf && mRig.captureSelf(mStandard, mOffsets);
    if (!mCapturedSelf) mRig = mStandard;
    updateShownRig();
    mSession = gAgent.getSessionID();
    mRigReady = true;
    refreshBodyParts();
    if (staticModel()) showModel(false);
    mRenderer.invalidate();
    layout();
}

// The skeleton the stage shows: yours, moved to the file's joint positions
// when the file has them and you want them (as an upload with joint positions).
void LLPanelRPRigPreview::updateShownRig()
{
    const bool moved = mModel && mModel->rigged && mUseJointPositions && !mModel->jointPositions.empty();
    mShownRig = moved ? mRig.withJointPositions(mModel->jointPositions) : mRig;
    if (mMotion == Motion::MyPose) mShownRig.captureLivePose();
    mRenderer.invalidate();
}

void LLPanelRPRigPreview::refreshBodyParts()
{
    const auto meshes = mCapturedSelf ? listSelfMeshes() : std::vector<WornMesh>{};
    const auto outfit = previewOutfit();
    const LLSD remembered = outfit.notNull() ? gSavedPerAccountSettings.getLLSD("AeloRigPreviewBodyParts")[outfit.asString()] : LLSD{};
    auto* wear = getChild<LLScrollListCtrl>("wear_items");
    wear->deleteAllItems();
    // The outfit list also has prim items (jewellery, hair, props); the body
    // part choices below stay mesh only.
    for (const auto& mesh : mCapturedSelf ? listSelfMeshes(true) : std::vector<WornMesh>{})
    {
        LLSD row;
        row["value"] = mesh.item;
        row["columns"][0]["column"] = "name";
        row["columns"][0]["value"] = mesh.name;
        wear->addElement(row);
    }
    // Never chosen for this outfit: recognise the mesh body, head, hands and feet.
    std::array<LLUUID, 4> guessed{};
    if (!remembered.isMap() && !meshes.empty() && !mStandard.joints().empty())
    {
        const auto reference = coverage(standardBody(mStandard), mStandard);
        for (const auto& mesh : meshes)
        {
            const auto model = captureSelfMesh(mRig, mesh.item);
            if (!model.error.empty()) continue;
            const int kind = bodyPartKind(reference, coverage(model, mRig));
            if (kind >= 0 && guessed[std::size_t(kind)].isNull()) guessed[std::size_t(kind)] = mesh.item;
        }
    }
    for (std::size_t slot = 0; slot < partFields.size(); ++slot)
    {
        auto* picker = getChild<LLComboBox>(partFields[slot]);
        picker->removeall();
        picker->add(partNames[slot], LLSD(LLUUID::null));
        S32 selected = 0;
        const LLUUID chosen = remembered.isMap() ? remembered[partFields[slot]].asUUID() : guessed[slot];
        for (const auto& mesh : meshes)
        {
            picker->add(mesh.name, LLSD(mesh.item));
            if (mesh.item == chosen) selected = picker->getItemCount() - 1;
        }
        picker->setCurrentByIndex(selected);
        picker->setEnabled(!meshes.empty());
    }
    getChild<LLCheckBoxCtrl>("part_default_feet")->setValue(remembered["standard_feet"].asBoolean());
    for (const auto* field : {"standard_head", "standard_torso", "standard_left_hand", "standard_right_hand", "standard_left_foot", "standard_right_foot", "standard_extremities"})
        getChild<LLCheckBoxCtrl>(field)->setValue(remembered[field].asBoolean());
    wear->setVisible(mShowOutfit);
    applyBodyParts(false);
}

void LLPanelRPRigPreview::applyBodyParts(bool remember)
{
    LocalBodyMask::invalidate();
    const auto revision = ++mBodyRevision;
    const auto session = gAgent.getSessionID();
    const auto handle = getHandle();
    const bool standardFeet = getChild<LLCheckBoxCtrl>("part_default_feet")->getValue().asBoolean();
    bool shaped = mCapturedSelf;
    auto system = standardBody(mStandard, shaped);
    if (system.surfaces.empty() && shaped) { shaped = false; system = standardBody(mStandard); }
    if (system.surfaces.empty()) { toast("Your body is still loading. It appears once your avatar is ready."); return; }
    BodyPolicy::Mask standard{};
    constexpr std::array<const char*, 6> fields{"standard_head", "standard_torso", "standard_left_hand", "standard_right_hand", "standard_left_foot", "standard_right_foot"};
    LLSD preferences;
    preferences["standard_feet"] = standardFeet;
    for (std::size_t i = 0; i < fields.size(); ++i)
    {
        standard[i] = getChild<LLCheckBoxCtrl>(fields[i])->getValue().asBoolean();
        preferences[fields[i]] = standard[i];
    }
    if (getChild<LLCheckBoxCtrl>("standard_extremities")->getValue().asBoolean())
        standard[2] = standard[3] = standard[4] = standard[5] = true;
    preferences["standard_extremities"] = getChild<LLCheckBoxCtrl>("standard_extremities")->getValue();
    if (standardFeet) standard[4] = standard[5] = true;
    ImportedModel custom, worn;
    std::unordered_set<LLUUID> bodyItems;
    const auto append = [](ImportedModel& destination, ImportedModel& mesh)
    {
        if (destination.surfaces.size() + mesh.surfaces.size() > 2048) return false;
        destination.surfaces.insert(destination.surfaces.end(), std::make_move_iterator(mesh.surfaces.begin()), std::make_move_iterator(mesh.surfaces.end()));
        destination.hidden.insert(destination.hidden.end(), std::make_move_iterator(mesh.hidden.begin()), std::make_move_iterator(mesh.hidden.end()));
        return true;
    };
    if (mCapturedSelf)
    {
        for (std::size_t slot = 0; slot < partFields.size(); ++slot)
        {
            const auto item = getChild<LLComboBox>(partFields[slot])->getValue().asUUID();
            preferences[partFields[slot]] = item;
            if (!mUseMeshBody || item.isNull() || bodyItems.contains(item)) continue;
            auto mesh = captureSelfMesh(mRig, item);
            if (!mesh.error.empty())
            {
                toast(getChild<LLComboBox>(partFields[slot])->getSelectedItemLabel() + " couldn't be shown: " + mesh.error);
                continue;
            }
            if ((!mesh.surfaces.empty() || !mesh.hidden.empty()) && append(custom, mesh)) bodyItems.insert(item);
        }
        if (remember && previewOutfit().notNull())
        {
            auto selections = gSavedPerAccountSettings.getLLSD("AeloRigPreviewBodyParts");
            const auto key = previewOutfit().asString();
            if (selections.size() >= 256 && !selections.has(key)) selections.erase(selections.beginMap()->first);
            selections[key] = preferences;
            gSavedPerAccountSettings.setLLSD("AeloRigPreviewBodyParts", selections);
        }
        if (mShowOutfit)
        {
            auto* list = getChild<LLScrollListCtrl>("wear_items");
            auto chosen = list->getAllSelected();
            if (chosen.empty()) chosen = list->getAllData();
            for (const auto* selected : chosen)
            {
                if (bodyItems.contains(selected->getUUID())) continue;
                auto mesh = captureSelfMesh(mRig, selected->getUUID(), true);
                if (mesh.error.empty()) append(worn, mesh);
            }
        }
    }
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) { toast("Body analysis is unavailable right now."); return; }
    struct Result { ImportedModel body, worn; BodyPolicy::Mask replaced{}; };
    getChild<LLTextBox>("body_coverage")->setText(std::string("Checking the selected mesh regions\xE2\x80\xA6"));
    const auto rig = mRig, baseline = mStandard;
    if (!main->postTo(worker, [system = std::move(system), custom = std::move(custom), worn = std::move(worn), rig, baseline, standard, standardFeet]() mutable
        {
            Result result;
            result.replaced = BodyPolicy::declaredReplacements(coverage(system, baseline), coverage(custom, rig), standard);
            if (standardFeet)
            {
                const BodyPolicy::Mask feet{false, false, false, false, true, true};
                for (auto& surface : custom.surfaces) filterParts(surface, rig, 1, feet);
            }
            for (std::size_t i = 0; i < system.surfaces.size(); ++i)
                filterParts(system.surfaces[i], baseline, i == 0 ? 0 : 1, result.replaced);
            std::erase_if(system.surfaces, [](const auto& surface) { return surface.indices.empty(); });
            std::erase_if(custom.surfaces, [](const auto& surface) { return surface.indices.empty(); });
            system.surfaces.insert(system.surfaces.end(), std::make_move_iterator(custom.surfaces.begin()), std::make_move_iterator(custom.surfaces.end()));
            result.body = std::move(system);
            result.worn = std::move(worn);
            return result;
        }, [handle, revision, session](Result result)
        {
            auto* panel = dynamic_cast<LLPanelRPRigPreview*>(handle.get());
            if (!panel || !panel->isInVisibleChain() || panel->mBodyRevision != revision || session != gAgent.getSessionID()) return;
            panel->mBodyAvailable = panel->mRenderer.setBody(result.body);
            panel->mBody = std::move(result.body);
            panel->mRenderer.clearWorn();
            if (!result.worn.surfaces.empty()) panel->mRenderer.setWorn(result.worn);
            const bool hands = result.replaced[2] && result.replaced[3], feet = result.replaced[4] && result.replaced[5];
            panel->getChild<LLTextBox>("body_coverage")->setText(std::string(hands && feet ? "Using your mesh body's hands and feet" :
                hands ? "Mesh hands, standard feet where needed" : feet ? "Mesh feet, standard hands where needed" :
                "Standard hands and feet stay where coverage is uncertain"));
            panel->layout();
        })) toast("Body analysis is busy. Try again in a moment.");
}

// ---- Files ---------------------------------------------------------------

void LLPanelRPRigPreview::browse()
{
    const auto handle = getHandle();
    LLFilePickerReplyThread::startPicker([handle](const std::vector<std::string>& paths, LLFilePicker::ELoadFilter, LLFilePicker::ESaveFilter)
    {
        if (auto* self = dynamic_cast<LLPanelRPRigPreview*>(handle.get()); self && !paths.empty()) self->load(paths.front());
    }, LLFilePicker::FFLOAD_ALL, false);
}

void LLPanelRPRigPreview::load(const std::string& path)
{
    const auto format = formatOf(path);
    if (format.empty()) { toast("Rig Preview opens DAE, GLB, glTF and OBJ files."); return; }
    if (!mRigReady) refreshRig();
    if (!mRigReady) return;
    if (mCancel) mCancel->store(true);
    auto cancel = std::make_shared<std::atomic_bool>(false);
    mCancel = cancel;
    const U64 token = ++mLoadToken;
    const bool reload = path == mSourcePath && mModel;
    mLoading = true;
    if (!reload) toast("Reading " + fileName(path) + "\xE2\x80\xA6");
    const auto handle = getHandle();
    const auto finish = [handle, token, path, reload](ImportedModel model, bool uploader)
    {
        auto* self = dynamic_cast<LLPanelRPRigPreview*>(handle.get());
        if (!self || self->mLoadToken != token) return;
        self->mLoading = false;
        self->mCancel.reset();
        if (model.error.empty()) self->mUploaderRead = uploader;
        self->finishLoad(std::move(model), path, reload);
    };
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    const auto onWorker = [&](auto work)
    {
        if (!main || !worker || !main->postTo(worker, std::move(work), [finish](ImportedModel model) { finish(std::move(model), false); }))
        {
            mLoading = false;
            toast("File reading is busy. Try again.");
        }
    };
    if (format == "OBJ")
    {
        onWorker([path, cancel] { return importObj(path, *cancel); });
        return;
    }
    if (loadWithUploader(path, mStandard, [finish](ImportedModel model) { finish(std::move(model), true); })) return;
    if (format == "GLB")
        onWorker([path, standard = mStandard, cancel] { auto model = importGlb(path, standard, *cancel); model.format = "GLB"; return model; });
    else
    {
        mLoading = false;
        toast("Log in to preview " + format + " files: Rig Preview reads them with Upload Model's own loader.");
    }
}

void LLPanelRPRigPreview::finishLoad(ImportedModel model, const std::string& path, bool reload)
{
    if (!model.error.empty())
    {
        toast(model.error);
        layout();
        return;
    }
    // Which bones move this mesh, and how many vertices each one moves.
    std::map<int, std::size_t> counts;
    for (const auto& surface : model.surfaces)
        for (const auto& vertex : surface.vertices)
            for (float packed : vertex.weights)
            {
                const int slot = int(std::floor(packed));
                if (packed - float(slot) > 0.f && slot >= 0 && std::size_t(slot) < surface.skin.size() && surface.skin[std::size_t(slot)].joint >= 0)
                    ++counts[surface.skin[std::size_t(slot)].joint];
            }
    mBones.clear();
    for (const auto& [joint, vertices] : counts) mBones.push_back({joint, vertices});
    std::sort(mBones.begin(), mBones.end(), [](const auto& a, const auto& b) { return a.vertices > b.vertices; });
    if (model.bonesUsed == 0) model.bonesUsed = mBones.size();
    mModel = std::make_shared<const ImportedModel>(std::move(model));
    mSourcePath = path;
    std::error_code error;
    mSourceTime = std::filesystem::last_write_time(fsyspath(path), error);
    if (!reload)
    {
        mSelectedBone = mBones.empty() ? -1 : mBones.front().joint;
        if (mModel->rigged) mPinBone = -1;
        else if (mPinBone < 0) mPinBone = mStandard.find("mChest");
        getChild<LLComboBox>("pin_bone")->setValue(LLSD(mPinBone));
        getChild<LLSliderCtrl>("pin_raise")->setValue(0.);
        getChild<LLSliderCtrl>("pin_turn")->setValue(0.);
        getChild<LLSliderCtrl>("pin_size")->setValue(1.);
    }
    if (mMode == Mode::Weights) mRenderer.weightJoint = mSelectedBone;
    rememberRecent(path);
    updateShownRig(); // joint positions from the file move the skeleton
    showModel(!reload);
    if (reload) { mSavedAt = LLFrameTimer::getTotalSeconds(); toast("Reloaded: you saved it in your modeling tool", true); }
    else if (!mModel->problems.empty()) toast("Loaded. See what to fix before uploading.");
    else toast(fileName(path) + (mModel->rigged ? " is on your avatar" : " is pinned to your avatar"), true);
    layout();
}

void LLPanelRPRigPreview::showModel(bool fit)
{
    if (!mModel) { mRenderer.clearModel(); return; }
    const ImportedModel* shown = mModel.get();
    ImportedModel pinned;
    if (staticModel())
    {
        const F32 raise = getChild<LLSliderCtrl>("pin_raise")->getValueF32();
        const F32 turn = getChild<LLSliderCtrl>("pin_turn")->getValueF32();
        const F32 size = getChild<LLSliderCtrl>("pin_size")->getValueF32();
        pinned = pinToBone(*mModel, mShownRig, mPinBone, glm::vec3(0.f, 0.f, raise), glm::vec3(0.f, 0.f, turn), size);
        shown = &pinned;
    }
    if (!mRenderer.setModel(*shown)) toast("There isn't enough graphics memory to show this model.");
    mRenderer.showModel = true;
    if (fit) setView(staticModel() && (mPinBone == mStandard.find("mWristLeft") || mPinBone == mStandard.find("mWristRight")) ? View::Hands : View::Front);
    mRenderer.invalidate();
}

void LLPanelRPRigPreview::clearModel()
{
    if (mCancel) mCancel->store(true);
    mCancel.reset();
    mModel.reset();
    mBones.clear();
    mSourcePath.clear();
    mLoading = false;
    mMode = Mode::Look;
    mRenderer.weightJoint = -1;
    mRenderer.clearModel();
    refreshRig();
}

void LLPanelRPRigPreview::pollFile(F64 now)
{
    if (mSourcePath.empty() || mLoading || now < mNextFileCheck) return;
    mNextFileCheck = now + 2.;
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    const auto handle = getHandle();
    const auto path = mSourcePath;
    main->postTo(worker, [path]
    {
        std::error_code error;
        return std::filesystem::last_write_time(fsyspath(path), error);
    }, [handle, path](std::filesystem::file_time_type time)
    {
        auto* panel = dynamic_cast<LLPanelRPRigPreview*>(handle.get());
        if (!panel || !panel->isInVisibleChain() || panel->mSourcePath != path || panel->mLoading ||
            time == std::filesystem::file_time_type::min() || time == panel->mSourceTime) return;
        panel->mSourceTime = time;
        panel->load(path);
    });
}

void LLPanelRPRigPreview::rememberRecent(const std::string& path)
{
    LLSD files = gSavedPerAccountSettings.getLLSD("AeloRigPreviewRecent");
    LLSD next = LLSD::emptyArray();
    next.append(path);
    for (const auto& file : llsd::inArray(files))
        if (file.asString() != path && next.size() < 6) next.append(file);
    gSavedPerAccountSettings.setLLSD("AeloRigPreviewRecent", next);
}

std::vector<std::string> LLPanelRPRigPreview::recentFiles() const
{
    std::vector<std::string> files;
    for (const auto& file : llsd::inArray(gSavedPerAccountSettings.getLLSD("AeloRigPreviewRecent")))
        if (files.size() < 4 && LLFile::isfile(file.asString())) files.push_back(file.asString());
    return files;
}

// ---- Stage ---------------------------------------------------------------

void LLPanelRPRigPreview::setView(View view)
{
    mView = view;
    mRenderer.setView(view);
}

void LLPanelRPRigPreview::setMotion(Motion motion)
{
    if (motion == Motion::MyPose && !mShownRig.captureLivePose())
    {
        toast("Your avatar isn't ready yet, so its pose can't be copied.");
        return;
    }
    mMotion = motion;
    mPhase = 0.f;
    mLastTick = 0.;
    mPlaying = animated(motion);
    if (motion == Motion::FingerWiggle) setView(handView(mHand));
    else if (mView == View::Hands || mView == View::LeftHand || mView == View::RightHand) setView(View::Front);
    mRenderer.invalidate();
}

void LLPanelRPRigPreview::selectBone(int joint)
{
    mSelectedBone = joint;
    mRenderer.weightJoint = mMode == Mode::Weights ? joint : -1;
    mRenderer.invalidate();
    layout();
}

void LLPanelRPRigPreview::stageClicked(S32 x, S32 y)
{
    if (mMode != Mode::Weights) return;
    const int joint = mRenderer.pickJoint(x, y);
    if (joint >= 0) selectBone(joint);
}

void LLPanelRPRigPreview::toast(const std::string& text, bool good)
{
    mToast = text;
    mToastGood = good;
    mToastAt = LLFrameTimer::getTotalSeconds();
}

void LLPanelRPRigPreview::draw()
{
    if (!mRigReady || mSession != gAgent.getSessionID()) refreshRig();
    const F64 now = LLFrameTimer::getTotalSeconds();
    pollFile(now);
    if (mPlaying && animated(mMotion))
    {
        if (mLastTick > 0.)
        {
            mPhase += F32(std::min(now - mLastTick, 0.10)) * mSpeed / duration(mMotion);
            mPhase = std::fmod(mPhase, 1.f);
            mRenderer.invalidate();
        }
        mLastTick = now;
    }
    mViewport->show(mShownRig, mMotion, mHand, mPhase);
    LLPanel::draw();
    drawPanel();
}

void LLPanelRPRigPreview::onVisibilityChange(bool visible)
{
    LLPanel::onVisibilityChange(visible);
    if (visible || !mBuilt) return;
    if (mViewport->hasMouseCapture() || hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    if (mCancel) { mCancel->store(true); mCancel.reset(); mLoading = false; }
    mBody = {};
    mRigReady = false;
    mRenderer.release();
}

bool LLPanelRPRigPreview::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (scrubTrack.notEmpty() && animated(mMotion))
    {
        LLRect grab(scrubTrack);
        grab.stretch(0, 10);
        if (grab.pointInRect(x, y))
        {
            mScrubbing = true;
            mPlaying = false;
            gFocusMgr.setMouseCapture(this);
            handleHover(x, y, mask);
            return true;
        }
    }
    for (const auto& [box, joint] : boneHits)
        if (box.pointInRect(x, y)) { selectBone(joint); return true; }
    return LLPanel::handleMouseDown(x, y, mask);
}

bool LLPanelRPRigPreview::handleHover(S32 x, S32 y, MASK mask)
{
    if (mScrubbing && hasMouseCapture())
    {
        mPhase = llclamp(F32(x - scrubTrack.mLeft) / F32(llmax(1, scrubTrack.getWidth())), 0.f, .999f);
        mRenderer.invalidate();
        return true;
    }
    return LLPanel::handleHover(x, y, mask);
}

bool LLPanelRPRigPreview::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (mScrubbing)
    {
        mScrubbing = false;
        if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    return LLPanel::handleMouseUp(x, y, mask);
}

// ---- Layout --------------------------------------------------------------

void LLPanelRPRigPreview::place(const std::string& name, const LLRect& rect, bool visible)
{
    auto* view = getChild<LLView>(name);
    if (visible && view->getRect() != rect) view->setShape(rect);
    if (view->getVisible() != visible) view->setVisible(visible);
}

LLRect LLPanelRPRigPreview::stageRect() const
{
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 inspectorWidth = llclamp(W * 3 / 10, 280, 340);
    return LLRect(railWidth, H - titleHeight, W - inspectorWidth, 0);
}

void LLPanelRPRigPreview::reshape(S32 width, S32 height, bool fromParent)
{
    LLPanel::reshape(width, height, fromParent);
    if (mBuilt) layout();
}

void LLPanelRPRigPreview::layout()
{
    if (!mBuilt) return;
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const LLRect stage = stageRect();
    const S32 titleY = H - titleHeight / 2;
    const bool hasModel = static_cast<bool>(mModel);

    // Title bar, right to left.
    S32 x = W - 16;
    const auto right = [&](const char* name, S32 width, S32 height, bool visible = true)
    {
        x -= width;
        place(name, LLRect(x, titleY + height / 2, x + width, titleY - height / 2), visible);
        x -= 8;
    };
    right("upload_model", 92, 32);
    right("open_file", AeloRPDraw::textWidth("Open file", false) + 28, 32);
    x -= 4;
    right("body_standard", AeloRPDraw::textWidth("Standard", true) + 24, 28);
    x += 6;
    right("body_you", AeloRPDraw::textWidth("My avatar", true) + 24, 28);
    {
        const S32 chipLeft = 128 + 14;
        const std::string name = hasModel ? fileName(mSourcePath) : std::string();
        const S32 chipWidth = AeloRPDraw::textWidth(name, false) + 150;
        place("clear_file", LLRect(chipLeft + chipWidth - 28, titleY + 10, chipLeft + chipWidth - 8, titleY - 10), hasModel);
    }

    // Tool rail.
    S32 y = H - titleHeight - 12;
    for (const char* name : {"t_skeleton", "t_weights", "t_wireframe", "t_light"})
    {
        place(name, LLRect(8, y, 48, y - 40));
        y -= 46;
    }
    y -= 12;
    place("t_reset", LLRect(8, y, 48, y - 40));
    getChild<LLButton>("t_weights")->setEnabled(hasModel && !mBones.empty());

    // Stage.
    place("viewport_host", stage);
    x = stage.mRight - 16;
    const S32 camTop = stage.mTop - 16;
    for (int i = int(cameraChips.size()) - 1; i >= 0; --i)
    {
        const S32 width = AeloRPDraw::textWidth(cameraChips[std::size_t(i)].first, true) + 22;
        x -= width;
        place("cam_" + std::to_string(i), LLRect(x, camTop - 4, x + width, camTop - 32), stage.getWidth() > 420);
        x -= 2;
    }
    const S32 dockWidth = llmin(660, stage.getWidth() - 40);
    const LLRect dock(stage.getCenterX() - dockWidth / 2, stage.mBottom + 18 + 92, stage.getCenterX() + dockWidth / 2, stage.mBottom + 18);
    const bool showDock = hasModel || mRigReady;
    x = dock.mLeft + 14;
    for (std::size_t i = 0; i < motionChips.size(); ++i)
    {
        const S32 width = AeloRPDraw::textWidth(motionChips[i].label, true) + 22;
        const bool fits = x + width <= dock.mRight - 14;
        place("motion_" + std::to_string(i), LLRect(x, dock.mTop - 12, x + width, dock.mTop - 42), showDock && fits);
        x += width + 6;
    }
    const S32 rowY = dock.mBottom + 12 + 17;
    place("play", LLRect(dock.mLeft + 14, rowY + 17, dock.mLeft + 48, rowY - 17), showDock);
    place("speed", LLRect(dock.mRight - 14 - 44, rowY + 14, dock.mRight - 14, rowY - 14), showDock);
    scrubTrack = showDock ? LLRect(dock.mLeft + 62, rowY + 3, dock.mRight - 14 - 44 - 96, rowY - 3) : LLRect();
    x = dock.mLeft;
    for (int i = 0; i < 3; ++i)
    {
        const char* labels[] = {"Both hands", "Left", "Right"};
        const S32 width = AeloRPDraw::textWidth(labels[i], true) + 22;
        place("hand_" + std::to_string(i), LLRect(x, dock.mTop + 40, x + width, dock.mTop + 12), mMotion == Motion::FingerWiggle && showDock);
        x += width + 6;
    }
    // Empty state: a drop card and your recent files.
    const auto recent = recentFiles();
    const bool empty = !hasModel && !mLoading;
    const S32 cardWidth = llmin(480, stage.getWidth() - 48), cardHeight = 300;
    const bool besides = stage.getWidth() >= cardWidth + 300;
    const S32 cardLeft = besides ? stage.getCenterX() - (cardWidth + 280) / 2 : stage.getCenterX() - cardWidth / 2;
    dropCard = empty ? LLRect(cardLeft, stage.getCenterY() + cardHeight / 2 + 40, cardLeft + cardWidth, stage.getCenterY() - cardHeight / 2 + 40) : LLRect();
    place("choose_file", LLRect(dropCard.getCenterX() - 70, dropCard.mBottom + 64, dropCard.getCenterX() + 70, dropCard.mBottom + 26), empty);
    for (std::size_t i = 0; i < 4; ++i)
    {
        const LLRect row = besides ? LLRect(dropCard.mRight + 24, dropCard.mTop - 30 - S32(i) * 58, dropCard.mRight + 280, dropCard.mTop - 82 - S32(i) * 58)
                                   : LLRect(dropCard.mLeft, dropCard.mBottom - 16 - S32(i) * 50, dropCard.mRight, dropCard.mBottom - 60 - S32(i) * 50);
        place("recent_" + std::to_string(i), row, empty && i < recent.size() && row.mBottom > stage.mBottom + 120);
    }

    // Inspector: worked out here, drawn in drawPanel().
    inspector.clear();
    boneHits.clear();
    const S32 left = stage.mRight + 18, width = W - stage.mRight - 36;
    y = H - titleHeight - 18;
    const auto push = [&](Item item) { inspector.push_back(std::move(item)); };
    const auto heading = [&](const std::string& text)
    {
        push({ItemKind::Heading, LLRect(left, y, left + width, y - 16), text});
        y -= 26;
    };
    std::set<std::string> used;
    const auto button = [&](const std::string& name, const LLRect& rect) { place(name, rect); used.insert(name); };
    if (mMode == Mode::Weights && hasModel)
    {
        heading("BONES THAT MOVE THIS MESH");
        button("bone_search", LLRect(left, y, left + width, y - 32));
        y -= 42;
        std::string filter = getChild<LLLineEditor>("bone_search")->getText();
        LLStringUtil::toLower(filter);
        S32 shown = 0;
        for (const auto& bone : mBones)
        {
            std::string name = mStandard.joints()[std::size_t(bone.joint)].name;
            std::string lower = name;
            LLStringUtil::toLower(lower);
            if (!filter.empty() && lower.find(filter) == std::string::npos) continue;
            if (y - 32 < 70) break;
            Item row{ItemKind::BoneRow, LLRect(left, y, left + width, y - 32), name, llformat("%zu", bone.vertices)};
            row.on = bone.joint == mSelectedBone;
            row.joint = bone.joint;
            boneHits.emplace_back(row.box, bone.joint);
            push(std::move(row));
            y -= 34;
            ++shown;
        }
        if (shown == 0) { push({ItemKind::Note, LLRect(left, y, left + width, y - 18), "No bone matches that name."}); y -= 24; }
        push({ItemKind::Note, LLRect(left, 56, left + width, 20), "",
              {}, {}, wrap("Click a bone on the avatar or in this list. The colours show how strongly it moves each part.", width)});
    }
    else
    {
        if (hasModel)
        {
            heading("THIS FILE");
            const S32 half = (width - 8) / 2;
            push({ItemKind::Tile, LLRect(left, y, left + half, y - 52), "Triangles", llformat("%zu", mModel->triangles)});
            push({ItemKind::Tile, LLRect(left + half + 8, y, left + width, y - 52), "Materials", llformat("%zu", mModel->materials)});
            y -= 60;
            if (mModel->rigged)
            {
                Item bar{ItemKind::Bar, LLRect(left, y, left + width, y - 46), "Bones that move this mesh",
                         llformat("%zu / %d", mModel->bonesUsed, LL_MAX_JOINTS_PER_MESH_OBJECT)};
                bar.fraction = F32(mModel->bonesUsed) / F32(LL_MAX_JOINTS_PER_MESH_OBJECT);
                bar.tone = mModel->bonesUsed > LL_MAX_JOINTS_PER_MESH_OBJECT ? 3 : 0;
                push(std::move(bar));
                y -= 54;
            }
            heading(mModel->problems.empty() ? "READY TO UPLOAD" : "FIX BEFORE UPLOADING");
            for (const auto& problem : mModel->problems)
            {
                Item card{ItemKind::Card, LLRect(), problem};
                card.lines = wrap(problem, width - 24);
                card.tone = 3;
                const S32 h = 20 + S32(card.lines.size()) * 17;
                card.box = LLRect(left, y, left + width, y - h);
                push(std::move(card));
                y -= h + 8;
            }
            const auto check = [&](int tone, const std::string& text, const std::string& link = {})
            {
                Item item{ItemKind::Check, LLRect(), text};
                item.lines = wrap(text, width - 26);
                item.tone = tone;
                const S32 h = S32(item.lines.size()) * 17 + 6;
                item.box = LLRect(left, y, left + width, y - h);
                item.button = link;
                push(std::move(item));
                y -= h + 4;
                if (!link.empty())
                {
                    button(link, LLRect(left + 26, y + 2, left + 26 + AeloRPDraw::textWidth("Show them", false) + 6, y - 16));
                    y -= 20;
                }
            };
            check(mUploaderRead ? 1 : 2, mUploaderRead ? "Read the same way as Upload Model" :
                mModel->format == "OBJ" ? "OBJ is static: Upload Model doesn't take OBJ, so export a DAE or GLB to upload"
                                        : "Read by Rig Preview's own reader. Log in to read it the Upload Model way.");
            if (mModel->rigged && mModel->problems.empty()) check(1, "Faces forward and is the right size");
            if (mModel->rigged) check(1, "Up to 4 weights per vertex, as Second Life uses");
            if (mModel->unweighted > 0) check(2, llformat("%zu vertices have no weights.", mModel->unweighted), "show_unweighted");
            for (const auto& note : mModel->notes) check(2, note);
            y -= 6;
            if (!mModel->rigged)
            {
                heading("PIN TO");
                const S32 third = (width - 12) / 3;
                for (std::size_t i = 0; i < pinChips.size(); ++i)
                {
                    const LLRect chip(left + S32(i % 3) * (third + 6), y - S32(i / 3) * 40, left + S32(i % 3) * (third + 6) + third, y - S32(i / 3) * 40 - 34);
                    button("pin_" + std::to_string(i), chip);
                    Item item{ItemKind::Chip, chip, pinChips[i].first};
                    item.on = mPinBone == mStandard.find(pinChips[i].second);
                    push(std::move(item));
                }
                y -= 86;
                push({ItemKind::Label, LLRect(left, y, left + 70, y - 26), "Exact bone"});
                button("pin_bone", LLRect(left + 74, y, left + width, y - 26));
                y -= 34;
                for (const auto& [name, label] : std::array<std::pair<const char*, const char*>, 3>{{{"pin_raise", "Raise"}, {"pin_turn", "Turn"}, {"pin_size", "Size"}}})
                {
                    push({ItemKind::Label, LLRect(left, y, left + 70, y - 22), label});
                    button(name, LLRect(left + 74, y, left + width, y - 22));
                    y -= 28;
                }
                y -= 6;
            }
        }
        heading("ON YOUR AVATAR");
        const auto toggle = [&](const std::string& name, const std::string& label, bool on, bool enabled)
        {
            const LLRect row(left, y, left + width, y - 26);
            button(name, row);
            getChild<LLButton>(name)->setEnabled(enabled);
            Item item{ItemKind::Switch, row, label};
            item.on = on;
            item.enabled = enabled;
            push(std::move(item));
            y -= 32;
        };
        toggle("sw_meshbody", "Mesh body, head, hands and feet", mUseMeshBody, mCapturedSelf);
        toggle("sw_outfit", "Rest of your outfit", mShowOutfit, mCapturedSelf);
        toggle("sw_offsets", "Your attachment offsets", mOffsets, mSelf);
        if (hasModel && mModel->rigged)
            toggle("sw_jointpos", "Use the file's joint positions", mUseJointPositions && !mModel->jointPositions.empty(), !mModel->jointPositions.empty());
        if (mCapturedSelf)
        {
            const LLRect link(left, y, left + AeloRPDraw::textWidth("Choose body parts\xE2\x80\xA6", false) + 4, y - 20);
            button("choose_parts", link);
            push({ItemKind::Link, link, mPartsOpen ? "Done choosing body parts" : "Choose body parts\xE2\x80\xA6"});
            y -= 28;
        }
        if (y > 120)
        {
            const auto lines = wrap("Opens DAE, GLB and glTF with bones and weights, and OBJ as a static piece you pin to a bone.", width - 24);
            Item note{ItemKind::Note, LLRect(left, 16 + S32(lines.size()) * 17 + 20, left + width, 16)};
            note.lines = lines;
            note.tone = 1;
            push(std::move(note));
        }
    }
    for (const char* name : {"bone_search", "show_unweighted", "pin_0", "pin_1", "pin_2", "pin_3", "pin_4", "pin_5", "pin_bone", "pin_raise",
                             "pin_turn", "pin_size", "sw_meshbody", "sw_outfit", "sw_offsets", "sw_jointpos", "choose_parts"})
        if (!used.contains(name)) getChild<LLView>(name)->setVisible(false);

    // The body-parts card opens over the stage.
    auto* parts = getChild<LLPanel>("body_parts");
    LLRect partsRect;
    partsRect.setLeftTopAndSize(stage.mLeft + 16, stage.mTop - 56, parts->getRect().getWidth(), llmin(parts->getRect().getHeight(), stage.getHeight() - 180));
    if (parts->getRect() != partsRect) parts->setShape(partsRect);
    parts->setVisible(mPartsOpen && mCapturedSelf);
}

// ---- Drawing -------------------------------------------------------------

void LLPanelRPRigPreview::drawPanel()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const LLRect stage = stageRect();
    const F64 now = LLFrameTimer::getTotalSeconds();
    const bool hasModel = static_cast<bool>(mModel);
    const LLColor4 glass(0.f, 0.f, 0.f, .52f), divider = c.text % .07f;
    gl_rect_2d(0, H - titleHeight, W, H - titleHeight - 1, divider);
    gl_rect_2d(railWidth - 1, H - titleHeight, railWidth, 0, divider);
    gl_rect_2d(stage.mRight, H - titleHeight, stage.mRight + 1, 0, divider);

    // Title bar.
    const S32 titleY = H - titleHeight / 2;
    AeloRPDraw::text("Rig Preview", 20, titleY, c.text, true, 110, 0, false);
    if (hasModel)
    {
        const std::string name = fileName(mSourcePath);
        const S32 chipLeft = 142, nameWidth = AeloRPDraw::textWidth(name, false);
        const LLRect chip(chipLeft, titleY + 16, chipLeft + nameWidth + 150, titleY - 16);
        AurexaProfileDraw::rounded(chip, 10.f, c.text % .08f, c.text % .05f);
        AeloRPDraw::text(name, chipLeft + 12, titleY, c.text, false, nameWidth + 4);
        S32 bx = chipLeft + 20 + nameWidth;
        const auto badge = [&](const std::string& text, const LLColor4& tone)
        {
            const S32 w = AeloRPDraw::textWidth(text, true) + 12;
            AurexaProfileDraw::rounded(LLRect(bx, titleY + 9, bx + w, titleY - 9), 5.f, tone % .2f, tone % .2f);
            AeloRPDraw::text(text, bx + w / 2, titleY, tone, true, w, 1);
            bx += w + 6;
        };
        badge(mModel->format, c.accent);
        badge(mModel->rigged ? "RIGGED" : "STATIC", mModel->rigged ? c.good : c.muted);
        AeloRPDraw::icon("path:6,6 18,18|18,6 6,18", getChild<LLView>("clear_file")->getRect(), AeloRPDraw::hovered(this, getChild<LLButton>("clear_file")) ? c.text : c.muted, 1.6f);
        const S32 watchLeft = chip.mRight + 14;
        if (watchLeft + 160 < getChild<LLView>("body_you")->getRect().mLeft)
        {
            AurexaProfileDraw::ellipse(LLRect(watchLeft, titleY + 4, watchLeft + 8, titleY - 4), c.good);
            AeloRPDraw::text("Watching for changes", watchLeft + 14, titleY, c.good, false, 150);
        }
    }
    {
        auto* you = getChild<LLButton>("body_you");
        auto* standard = getChild<LLButton>("body_standard");
        LLRect track(you->getRect().mLeft - 3, you->getRect().mTop + 3, standard->getRect().mRight + 3, you->getRect().mBottom - 3);
        AurexaProfileDraw::rounded(track, 10.f, c.text % .06f, c.text % .06f);
        for (const auto& [button, label, on] : std::array<std::tuple<LLButton*, const char*, bool>, 2>{{{you, "My avatar", mSelf}, {standard, "Standard", !mSelf}}})
        {
            const auto& b = button->getRect();
            if (on) AurexaProfileDraw::rounded(b, 8.f, c.text, c.text);
            AeloRPDraw::text(label, b.getCenterX(), b.getCenterY(), on ? c.surface : c.muted, on, b.getWidth(), 1);
        }
    }
    AeloRPDraw::outlined(this, getChild<LLButton>("open_file"), "Open file");
    AeloRPDraw::primary(this, getChild<LLButton>("upload_model"), "Upload\xE2\x80\xA6");

    // Tool rail.
    const std::array<std::tuple<const char*, const char*, bool>, 5> tools{{
        {"t_skeleton", "path:c12,4.5,2|12,7 12,14|12,9 7,12|12,9 17,12|12,14 8.5,20|12,14 15.5,20", mRenderer.skeleton},
        {"t_weights", "path:12,3 15,7.5 18,11 18,14.5 16.5,18 12,20 7.5,18 6,14.5 6,11 9,7.5 12,3", mMode == Mode::Weights},
        {"t_wireframe", "path:12,3 20,7.5 20,16.5 12,21 4,16.5 4,7.5 12,3|12,12 20,7.5|12,12 4,7.5|12,12 12,21", mRenderer.wireframe},
        {"t_light", "path:c12,12,4|12,2 12,4|12,20 12,22|2,12 4,12|20,12 22,12|4.9,4.9 6.3,6.3|17.7,17.7 19.1,19.1|4.9,19.1 6.3,17.7|17.7,6.3 19.1,4.9", false},
        {"t_reset", "path:20,12 19,15.5 16.5,18.5 12,20 7.5,18.5 4.5,15 4,11 6,7 9.5,4.5 14,4.3 18,6.5|18,3 18,6.5 14.5,6.5", false}}};
    for (const auto& [name, icon, on] : tools)
    {
        auto* button = getChild<LLButton>(name);
        const auto& b = button->getRect();
        const bool hover = AeloRPDraw::hovered(this, button);
        if (on || hover) AurexaProfileDraw::rounded(b, 11.f, (on ? c.accent : c.text) % (on ? .2f : .07f), (on ? c.accent : c.text) % (on ? .2f : .07f));
        AeloRPDraw::icon(icon, LLRect(b.getCenterX() - 10, b.getCenterY() + 10, b.getCenterX() + 10, b.getCenterY() - 10),
            !button->getEnabled() ? c.muted % .4f : on ? c.accent : c.muted, 1.8f);
    }

    // Stage overlays.
    if (getChild<LLView>("cam_0")->getVisible())
    {
        LLRect group = getChild<LLView>("cam_0")->getRect();
        group.mRight = getChild<LLView>("cam_4")->getRect().mRight;
        group.stretch(4);
        AurexaProfileDraw::rounded(group, 12.f, glass, glass);
        for (std::size_t i = 0; i < cameraChips.size(); ++i)
        {
            auto* button = getChild<LLButton>("cam_" + std::to_string(i));
            const auto& b = button->getRect();
            const bool on = mView == cameraChips[i].second || (cameraChips[i].second == View::Hands && (mView == View::LeftHand || mView == View::RightHand));
            if (on || AeloRPDraw::hovered(this, button)) AurexaProfileDraw::rounded(b, 8.f, LLColor4::white % (on ? .16f : .08f), LLColor4::white % (on ? .16f : .08f));
            AeloRPDraw::text(cameraChips[i].first, b.getCenterX(), b.getCenterY(), LLColor4::white % (on ? 1.f : .72f), on, b.getWidth(), 1);
        }
    }
    // A notice in the top-left of the stage: loading, reloaded, problems.
    if (mLoading || now - mToastAt < 6.)
    {
        const std::string text = mLoading && mToast.empty() ? std::string("Reading\xE2\x80\xA6") : mToast;
        const F32 alpha = mLoading ? 1.f : llclamp(F32(6. - (now - mToastAt)), 0.f, 1.f);
        const S32 w = llmin(stage.getWidth() - 260, AeloRPDraw::textWidth(text, false) + 30);
        const LLRect box(stage.mLeft + 16, stage.mTop - 16, stage.mLeft + 16 + w, stage.mTop - 50);
        const LLColor4 tone = mToastGood ? c.good : c.text;
        AurexaProfileDraw::rounded(box, 10.f, (mToastGood ? c.good % .16f : glass) % alpha, (mToastGood ? c.good % .16f : glass) % alpha);
        AeloRPDraw::text(text, box.mLeft + 14, box.getCenterY(), tone % alpha, false, w - 24);
    }
    // Empty state.
    if (dropCard.notEmpty())
    {
        AurexaProfileDraw::rounded(dropCard, 20.f, c.accent % .45f, c.accent % .45f);
        LLRect inner(dropCard);
        inner.stretch(-2);
        AurexaProfileDraw::rounded(inner, 18.f, c.surface % .96f, c.surface % .96f);
        const S32 cx = dropCard.getCenterX();
        const LLRect badge(cx - 30, dropCard.mTop - 34, cx + 30, dropCard.mTop - 94);
        AurexaProfileDraw::rounded(badge, 16.f, c.accent % .16f, c.accent % .16f);
        AeloRPDraw::icon("path:12,15 12,4|7,9 12,4 17,9|4,15 4,18 6,20 18,20 20,18 20,15", LLRect(cx - 14, badge.getCenterY() + 14, cx + 14, badge.getCenterY() - 14), c.accent, 1.9f);
        AeloRPDraw::text("Drop a model to try it on", cx, dropCard.mTop - 124, c.text, true, dropCard.getWidth() - 40, 1, false);
        const auto lines = wrap("It appears on your avatar straight away, read the way Upload Model reads it. Nothing is uploaded.", dropCard.getWidth() - 80);
        S32 ty = dropCard.mTop - 152;
        for (const auto& line : lines) { AeloRPDraw::text(line, cx, ty, c.muted, false, dropCard.getWidth() - 60, 1); ty -= 18; }
        const std::array<const char*, 4> formats{"DAE", "GLB", "glTF", "OBJ (static)"};
        S32 total = 0;
        for (const char* f : formats) total += AeloRPDraw::textWidth(f, true) + 20 + 8;
        S32 fx = cx - total / 2;
        for (const char* f : formats)
        {
            const S32 w = AeloRPDraw::textWidth(f, true) + 20;
            AurexaProfileDraw::rounded(LLRect(fx, ty - 2, fx + w, ty - 26), 7.f, c.text % .08f, c.text % .08f);
            AeloRPDraw::text(f, fx + w / 2, ty - 14, c.text, true, w, 1);
            fx += w + 8;
        }
        AeloRPDraw::primary(this, getChild<LLButton>("choose_file"), "Choose a file");
        const auto files = recentFiles();
        if (!files.empty() && getChild<LLView>("recent_0")->getVisible())
        {
            const auto& first = getChild<LLView>("recent_0")->getRect();
            AeloRPDraw::text("RECENT", first.mLeft, first.mTop + 14, c.muted, true, 120);
            for (std::size_t i = 0; i < files.size(); ++i)
            {
                auto* row = getChild<LLButton>("recent_" + std::to_string(i));
                if (!row->getVisible()) continue;
                const auto& b = row->getRect();
                const bool hover = AeloRPDraw::hovered(this, row);
                AurexaProfileDraw::rounded(b, 12.f, c.text % (hover ? .09f : .05f), c.text % (hover ? .09f : .05f));
                const auto format = formatOf(files[i]);
                const LLRect icon(b.mLeft + 10, b.getCenterY() + 16, b.mLeft + 42, b.getCenterY() - 16);
                AurexaProfileDraw::rounded(icon, 9.f, c.accent % .18f, c.accent % .18f);
                AeloRPDraw::text(format, icon.getCenterX(), icon.getCenterY(), c.accent, true, 32, 1);
                AeloRPDraw::text(fileName(files[i]), b.mLeft + 52, b.getCenterY() + 8, c.text, false, b.getWidth() - 60);
                AeloRPDraw::text(format == "OBJ" ? "Static piece" : "Opens on your avatar", b.mLeft + 52, b.getCenterY() - 9, c.muted, false, b.getWidth() - 60);
            }
        }
    }
    // Motion dock.
    if (getChild<LLView>("play")->getVisible())
    {
        const auto& play = getChild<LLView>("play")->getRect();
        const auto& speed = getChild<LLView>("speed")->getRect();
        LLRect dock(play.mLeft - 14, getChild<LLView>("motion_0")->getRect().mTop + 12, speed.mRight + 14, play.mBottom - 12);
        AurexaProfileDraw::rounded(dock, 16.f, glass, glass);
        for (std::size_t i = 0; i < motionChips.size(); ++i)
        {
            auto* button = getChild<LLButton>("motion_" + std::to_string(i));
            if (!button->getVisible()) continue;
            const auto& b = button->getRect();
            const bool on = mMotion == motionChips[i].motion;
            if (on) AurexaProfileDraw::rounded(b, 9.f, LLColor4::white % .92f, LLColor4::white % .92f);
            else
            {
                const LLColor4 line = LLColor4::white % (AeloRPDraw::hovered(this, button) ? .32f : .16f);
                AurexaProfileDraw::rounded(b, 9.f, line, line);
                LLRect hole(b);
                hole.stretch(-1);
                AurexaProfileDraw::rounded(hole, 8.f, LLColor4(.07f, .08f, .1f, 1.f), LLColor4(.07f, .08f, .1f, 1.f));
            }
            AeloRPDraw::text(motionChips[i].label, b.getCenterX(), b.getCenterY(), on ? LLColor4(.08f, .09f, .11f, 1.f) : LLColor4::white % .75f, on, b.getWidth(), 1);
        }
        for (int i = 0; i < 3; ++i)
        {
            auto* button = getChild<LLButton>("hand_" + std::to_string(i));
            if (!button->getVisible()) continue;
            const auto& b = button->getRect();
            const bool on = int(mHand) == i;
            AurexaProfileDraw::rounded(b, 9.f, on ? c.accent : glass, on ? c.accent : glass);
            const char* labels[] = {"Both hands", "Left", "Right"};
            AeloRPDraw::text(labels[i], b.getCenterX(), b.getCenterY(), LLColor4::white, on, b.getWidth(), 1);
        }
        const bool moving = animated(mMotion);
        AurexaProfileDraw::ellipse(play, c.accent);
        if (moving && mPlaying)
            AeloRPDraw::icon("path:9,6 9,18|15,6 15,18", LLRect(play.getCenterX() - 8, play.getCenterY() + 8, play.getCenterX() + 8, play.getCenterY() - 8), LLColor4::white, 2.6f);
        else
            AeloRPDraw::icon("path:9,6 18,12 9,18 9,6", LLRect(play.getCenterX() - 7, play.getCenterY() + 8, play.getCenterX() + 9, play.getCenterY() - 8), LLColor4::white, 2.2f);
        if (scrubTrack.notEmpty())
        {
            AurexaProfileDraw::rounded(scrubTrack, 3.f, LLColor4::white % .14f, LLColor4::white % .14f);
            const S32 at = scrubTrack.mLeft + ll_round(F32(scrubTrack.getWidth()) * (moving ? mPhase : 0.f));
            if (moving) AurexaProfileDraw::rounded(LLRect(scrubTrack.mLeft, scrubTrack.mTop, at, scrubTrack.mBottom), 3.f, c.accent, c.accent);
            AurexaProfileDraw::ellipse(LLRect(at - 8, scrubTrack.getCenterY() + 8, at + 8, scrubTrack.getCenterY() - 8), LLColor4::white % (moving ? 1.f : .4f));
            const std::string time = moving ? llformat("%.2f / %.2f s", mPhase * duration(mMotion), duration(mMotion)) : std::string("Holds still");
            AeloRPDraw::text(time, scrubTrack.mRight + 12, scrubTrack.getCenterY(), LLColor4::white % .7f, false, 90);
        }
        auto* speedButton = getChild<LLButton>("speed");
        const LLColor4 line = LLColor4::white % (AeloRPDraw::hovered(this, speedButton) ? .32f : .16f);
        AurexaProfileDraw::rounded(speed, 8.f, line, line);
        LLRect hole(speed);
        hole.stretch(-1);
        AurexaProfileDraw::rounded(hole, 7.f, LLColor4(.07f, .08f, .1f, 1.f), LLColor4(.07f, .08f, .1f, 1.f));
        AeloRPDraw::text(mSpeed < .75f ? "\xC2\xBD\xC3\x97" : mSpeed < 1.5f ? "1\xC3\x97" : "2\xC3\x97", speed.getCenterX(), speed.getCenterY(), LLColor4::white, false, speed.getWidth(), 1);
    }
    if (hasModel && mMode == Mode::Weights)
    {
        const S32 w = llmin(380, stage.getWidth() - 40);
        const S32 y = stage.mBottom + 18 + 92 + 18;
        const LLRect ramp(stage.getCenterX() - w / 2 + 30, y + 4, stage.getCenterX() + w / 2 - 30, y - 4);
        const std::array<LLColor4, 4> stops{LLColor4(.17f, .23f, .56f, 1.f), LLColor4(.24f, .69f, .79f, 1.f), LLColor4(.95f, .71f, .36f, 1.f), LLColor4(.94f, .35f, .35f, 1.f)};
        for (S32 i = 0; i < ramp.getWidth(); ++i)
        {
            const F32 t = F32(i) / F32(llmax(1, ramp.getWidth() - 1)) * 3.f;
            const std::size_t k = std::min<std::size_t>(2, std::size_t(t));
            gl_rect_2d(ramp.mLeft + i, ramp.mTop, ramp.mLeft + i + 1, ramp.mBottom, lerp(stops[k], stops[k + 1], t - F32(k)));
        }
        AeloRPDraw::text("Doesn't follow", ramp.mLeft - 6, ramp.getCenterY(), c.muted, false, 90, 2);
        AeloRPDraw::text("Follows fully", ramp.mRight + 6, ramp.getCenterY(), c.muted, false, 90);
    }
    if (mPartsOpen && getChild<LLView>("body_parts")->getVisible())
    {
        LLRect back = getChild<LLView>("body_parts")->getRect();
        back.stretch(8);
        AeloRPDraw::card(back, true, 14.f);
    }

    // Inspector.
    for (const auto& item : inspector)
    {
        const auto& b = item.box;
        switch (item.kind)
        {
            case ItemKind::Heading:
                AeloRPDraw::text(item.text, b.mLeft, b.getCenterY(), c.muted, true, b.getWidth());
                break;
            case ItemKind::Tile:
                AurexaProfileDraw::rounded(b, 11.f, c.text % .045f, c.text % .045f);
                AeloRPDraw::text(item.text, b.mLeft + 12, b.mTop - 16, c.muted, false, b.getWidth() - 20);
                AeloRPDraw::text(item.value, b.mLeft + 12, b.mBottom + 16, c.text, true, b.getWidth() - 20, 0, false);
                break;
            case ItemKind::Bar:
            {
                AurexaProfileDraw::rounded(b, 11.f, c.text % .045f, c.text % .045f);
                AeloRPDraw::text(item.text, b.mLeft + 12, b.mTop - 15, c.muted, false, b.getWidth() - 90);
                AeloRPDraw::text(item.value, b.mRight - 12, b.mTop - 15, item.tone == 3 ? c.bad : c.text, true, 80, 2);
                const LLRect track(b.mLeft + 12, b.mBottom + 16, b.mRight - 12, b.mBottom + 10);
                AurexaProfileDraw::rounded(track, 3.f, c.text % .1f, c.text % .1f);
                const S32 fill = track.mLeft + ll_round(F32(track.getWidth()) * llclamp(item.fraction, 0.f, 1.f));
                AurexaProfileDraw::rounded(LLRect(track.mLeft, track.mTop, fill, track.mBottom), 3.f, item.tone == 3 ? c.bad : c.accent, item.tone == 3 ? c.bad : c.accent);
                break;
            }
            case ItemKind::Card:
            {
                const LLColor4 tone = item.tone == 3 ? c.bad : c.warn;
                AurexaProfileDraw::rounded(b, 12.f, tone % .35f, tone % .35f);
                LLRect inner(b);
                inner.stretch(-1);
                AurexaProfileDraw::rounded(inner, 11.f, lerp(c.surface, tone, .1f), lerp(c.surface, tone, .1f));
                S32 ty = b.mTop - 18;
                for (const auto& line : item.lines) { AeloRPDraw::text(line, b.mLeft + 12, ty, c.text, false, b.getWidth() - 24); ty -= 17; }
                break;
            }
            case ItemKind::Check:
            {
                const LLColor4 tone = item.tone == 1 ? c.good : item.tone == 3 ? c.bad : c.warn;
                const LLRect mark(b.mLeft, b.mTop - 2, b.mLeft + 16, b.mTop - 18);
                AeloRPDraw::icon(item.tone == 1 ? "path:5,12.5 9.5,17 19,7" : "path:c12,12,9|12,7 12,13|12,17 12,17", mark, tone, 2.2f);
                S32 ty = b.mTop - 10;
                for (const auto& line : item.lines) { AeloRPDraw::text(line, b.mLeft + 26, ty, c.text, false, b.getWidth() - 26); ty -= 17; }
                if (!item.button.empty() && getChild<LLView>(item.button)->getVisible())
                {
                    const auto& link = getChild<LLView>(item.button)->getRect();
                    AeloRPDraw::text("Show them", link.mLeft, link.getCenterY(), AeloRPDraw::hovered(this, getChild<LLButton>(item.button)) ? c.text : c.accent, false, link.getWidth());
                }
                break;
            }
            case ItemKind::Switch:
            {
                const LLRect sw(b.mRight - 40, b.getCenterY() + 11, b.mRight, b.getCenterY() - 11);
                const LLColor4 track = (item.on ? c.accent : c.track) % (item.enabled ? 1.f : .45f);
                AurexaProfileDraw::rounded(sw, 11.f, track, track);
                const S32 knob = item.on ? sw.mRight - 11 : sw.mLeft + 11;
                AurexaProfileDraw::ellipse(LLRect(knob - 8, sw.getCenterY() + 8, knob + 8, sw.getCenterY() - 8), LLColor4::white % (item.enabled ? 1.f : .6f));
                AeloRPDraw::text(item.text, b.mLeft, b.getCenterY(), item.enabled ? c.text : c.muted, false, b.getWidth() - 50);
                break;
            }
            case ItemKind::Link:
                AeloRPDraw::text(item.text, b.mLeft, b.getCenterY(), AeloRPDraw::hovered(this, getChild<LLButton>("choose_parts")) ? c.text : c.accent, false, b.getWidth() + 120);
                break;
            case ItemKind::Chip:
            {
                if (item.on) AurexaProfileDraw::rounded(b, 9.f, c.accent, c.accent);
                else
                {
                    AurexaProfileDraw::rounded(b, 9.f, c.text % .14f, c.text % .14f);
                    LLRect hole(b);
                    hole.stretch(-1);
                    AurexaProfileDraw::rounded(hole, 8.f, c.surface, c.surface);
                }
                AeloRPDraw::text(item.text, b.getCenterX(), b.getCenterY(), item.on ? LLColor4::white : c.text, item.on, b.getWidth() - 6, 1);
                break;
            }
            case ItemKind::Label:
                AeloRPDraw::text(item.text, b.mLeft, b.getCenterY(), c.muted, false, b.getWidth());
                break;
            case ItemKind::Note:
            {
                if (item.tone == 1)
                {
                    AurexaProfileDraw::rounded(b, 12.f, c.accent % .1f, c.accent % .1f);
                    S32 ty = b.mTop - 18;
                    for (const auto& line : item.lines) { AeloRPDraw::text(line, b.mLeft + 12, ty, c.text, false, b.getWidth() - 24); ty -= 17; }
                }
                else
                {
                    S32 ty = item.lines.empty() ? b.getCenterY() : b.mTop - 10;
                    if (item.lines.empty()) AeloRPDraw::text(item.text, b.mLeft, ty, c.muted, false, b.getWidth());
                    for (const auto& line : item.lines) { AeloRPDraw::text(line, b.mLeft, ty, c.muted, false, b.getWidth()); ty -= 17; }
                }
                break;
            }
            case ItemKind::BoneRow:
            {
                S32 mx = 0, my = 0;
                LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
                const bool hover = b.pointInRect(mx, my);
                if (item.on) AurexaProfileDraw::rounded(b, 9.f, c.warn % .18f, c.warn % .18f);
                else if (hover) AurexaProfileDraw::rounded(b, 9.f, c.text % .06f, c.text % .06f);
                AeloRPDraw::text(item.text, b.mLeft + 10, b.getCenterY(), item.on ? c.text : c.text, item.on, b.getWidth() - 80);
                AeloRPDraw::text(item.value, b.mRight - 10, b.getCenterY(), c.muted, false, 70, 2);
                break;
            }
        }
    }
}

bool RPRigPreview::drop(S32 rawX, S32 rawY, const std::string& payload, bool commit)
{
    auto* panel = dynamic_cast<LLPanelRPRigPreview*>(previewTab.get());
    if (!panel || !panel->isInVisibleChain() || !payload.starts_with(fileDropPrefix) || payload.size() > 65536)
        return false;
    const auto& scale = LLUI::getScaleFactor();
    S32 x, y;
    panel->screenPointToLocal(ll_round(rawX / scale.mV[0]), ll_round(rawY / scale.mV[1]), &x, &y);
    if (!panel->getLocalRect().pointInRect(x, y)) return false;
    std::istringstream paths(payload.substr(fileDropPrefix.size()));
    std::string path;
    if (!std::getline(paths, path) || path.empty() || path.find('\0') != std::string::npos) return false;
    if (commit) panel->load(path);
    return true;
}
