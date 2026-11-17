// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llpanelrprigpreview.h"
#include "llrprigavatarsnapshot.h"
#include "llrprigimport.h"

#include "llagent.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llsliderctrl.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "llui.h"
#include "llviewercontrol.h"
#include "llviewermenufile.h"
#include "workqueue.h"

using namespace RPRigPreview;

namespace
{
LLHandle<LLView> previewTab;
constexpr std::string_view fileDropPrefix = "aelo-files-v1\n";

View handView(Hand hand)
{
    switch (hand)
    {
        case Hand::Left: return View::LeftHand;
        case Hand::Right: return View::RightHand;
        default: return View::Hands;
    }
}
}

class LLRigPreviewViewport final : public LLPanel
{
public:
    LLRigPreviewViewport(const Params& params, Renderer& renderer) : LLPanel(params), mRenderer(renderer) {}

    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        mX = x;
        mY = y;
        gFocusMgr.setMouseCapture(this);
        return true;
    }

    bool handleMouseUp(S32, S32, MASK) override
    {
        if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }

    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (hasMouseCapture())
        {
            if (mask & MASK_SHIFT) mRenderer.pan(static_cast<float>(x - mX), static_cast<float>(y - mY));
            else mRenderer.orbit(static_cast<float>(x - mX), static_cast<float>(y - mY));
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
    const Rig* mRig = nullptr;
    Motion mMotion = Motion::Stand;
    Hand mHand = Hand::Both;
    F32 mPhase = 0.f;
    S32 mX = 0, mY = 0;
};

LLPanelRPRigPreview::~LLPanelRPRigPreview()
{
    if (mCancel) mCancel->store(true);
    if (mViewport && mViewport->hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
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
    auto* viewport = new LLRigPreviewViewport(LLPanel::Params(), mRenderer);
    host->addChild(viewport);
    viewport->setShape(host->getLocalRect());
    viewport->setFollowsAll();
    mViewport = viewport;

    auto combo = [this](const char* name, std::initializer_list<const char*> labels)
    {
        auto* control = getChild<LLComboBox>(name);
        S32 index = 0;
        for (const char* label : labels) control->add(label, LLSD(index++));
        control->setCurrentByIndex(0);
        return control;
    };
    combo("rig", {"My avatar", "Standard Avatar"})->setCommitCallback(
        [this](LLUICtrl*, const LLSD&) { refreshRig(); });
    combo("offsets", {"Current offsets", "No attachment offsets"})->setCommitCallback(
        [this](LLUICtrl*, const LLSD&) { refreshRig(); });
    combo("motion", {"Stand", "Finger Wiggle", "Run", "Jumping Jacks", "T-pose", "A-pose"})->setCommitCallback(
        [this](LLUICtrl* control, const LLSD&)
        {
            mMotion = static_cast<Motion>(control->getValue().asInteger());
            resetPlayback();
            if (mMotion == Motion::FingerWiggle) setView(handView(mHand));
            else if (mHasModel && mRenderer.showModel)
            {
                getChild<LLComboBox>("view")->setCurrentByIndex(static_cast<S32>(View::Front));
                mRenderer.fitModel();
            }
            else setView(View::Front);
        });
    combo("hand", {"Both hands", "Left hand", "Right hand"})->setCommitCallback(
        [this](LLUICtrl* control, const LLSD&)
        {
            mHand = static_cast<Hand>(control->getValue().asInteger());
            setView(handView(mHand));
        });
    combo("view", {"Front", "Back", "Left", "Right", "Top", "Bottom", "Both hands", "Left hand", "Right hand"})->setCommitCallback(
        [this](LLUICtrl* control, const LLSD&) { mRenderer.setView(static_cast<View>(control->getValue().asInteger())); });
    combo("lighting", {"Studio", "Daylight", "Flat", "High contrast"})->setCommitCallback(
        [this](LLUICtrl* control, const LLSD&)
        {
            mRenderer.lighting = static_cast<Lighting>(control->getValue().asInteger());
            mRenderer.invalidate();
        });
    combo("background", {"Grid", "Solid", "Gradient", "Transparent"})->setCommitCallback(
        [this](LLUICtrl* control, const LLSD&)
        {
            mRenderer.background = static_cast<Background>(control->getValue().asInteger());
            mRenderer.invalidate();
        });
    auto click = [this](const char* name, auto callback)
    {
        getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); });
    };
    click("refresh", [this] { refreshRig(); });
    click("refresh_worn", [this] { refreshWorn(); });
    getChild<LLComboBox>("worn")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        mWornItem = control->getValue().asUUID();
        applyWorn();
    });
    click("reset_view", [this] { setView(View::Front); });
    click("fit_model", [this]
    {
        getChild<LLComboBox>("view")->setCurrentByIndex(static_cast<S32>(View::Front));
        mRenderer.fitModel();
    });
    click("focus", [this]
    {
        mFocused = !mFocused;
        getChild<LLButton>("focus")->setLabel(std::string(mFocused ? "Show panels" : "Focus view"));
        reshape(getRect().getWidth(), getRect().getHeight());
    });
    click("play", [this]
    {
        if (!mPlaying && mPhase >= 1.f) mPhase = 0.f;
        mPlaying = !mPlaying;
        mLastTick = 0.;
        updateControls();
    });
    click("restart", [this] { resetPlayback(); });
    auto step = [this](F32 direction)
    {
        mPlaying = false;
        mPhase = llclamp(mPhase + direction / (30.f * duration(mMotion)), 0.f, 1.f);
        mRenderer.invalidate();
        updateControls();
    };
    click("previous_frame", [step] { step(-1.f); });
    click("next_frame", [step] { step(1.f); });
    click("browse", [this]
    {
        const auto handle = getHandle();
        LLFilePickerReplyThread::startPicker([handle](const std::vector<std::string>& paths, LLFilePicker::ELoadFilter, LLFilePicker::ESaveFilter)
        {
            if (auto* self = dynamic_cast<LLPanelRPRigPreview*>(handle.get()); self && !paths.empty())
                self->load(paths.front());
        }, LLFilePicker::FFLOAD_GLTF, false);
    });
    click("clear", [this]
    {
        if (mCancel) mCancel->store(true);
        mCancel.reset();
        mRenderer.clearModel();
        mHasModel = false;
        getChild<LLTextBox>("model")->setText(LLStringExplicit("No model loaded"));
        getChild<LLTextBox>("checks")->setText(LLStringExplicit("Load a GLB to check its geometry and weights."));
        setStatus("Drop a local GLB, or play a motion on the skeleton.");
        updateControls();
    });
    getChild<LLSliderCtrl>("timeline")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        mPhase = static_cast<F32>(control->getValue().asReal());
        mPlaying = false;
        mRenderer.invalidate();
        updateControls();
    });
    getChild<LLCheckBoxCtrl>("loop")->setCommitCallback(
        [this](LLUICtrl* control, const LLSD&) { mLoop = control->getValue().asBoolean(); });
    getChild<LLCheckBoxCtrl>("skeleton")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        mRenderer.skeleton = control->getValue().asBoolean();
        mRenderer.invalidate();
    });
    getChild<LLCheckBoxCtrl>("show_model")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        mRenderer.showModel = control->getValue().asBoolean();
        updateControls();
        mRenderer.invalidate();
    });
    getChild<LLCheckBoxCtrl>("show_body")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        mRenderer.showBody = control->getValue().asBoolean();
        mRenderer.invalidate();
        updateRigLabel();
    });
    mBuilt = true;
    updateControls();
    return true;
}

void LLPanelRPRigPreview::refreshRig()
{
    if (mStandard.joints().empty())
    {
        if (!mStandard.loadStandard())
        {
            setStatus("The bundled skeleton could not be loaded.");
            return;
        }
        mBodyAvailable = mRenderer.setBody(standardBody(mStandard));
        getChild<LLCheckBoxCtrl>("show_body")->setEnabled(mBodyAvailable);
    }
    const bool self = getChild<LLComboBox>("rig")->getValue().asInteger() == 0;
    const bool offsets = getChild<LLComboBox>("offsets")->getValue().asInteger() == 0;
    if (mSession != gAgent.getSessionID()) mWornItem.setNull();
    mCapturedSelf = self && mRig.captureSelf(mStandard, offsets);
    if (!self) mRig = mStandard;
    if (mCapturedSelf)
    {
        mRigLabel = offsets ? "My avatar skeleton · Current offsets" : "My avatar skeleton · No attachment offsets";
    }
    else
    {
        mRigLabel = self ? "Standard skeleton · Avatar unavailable" : "Standard skeleton";
    }
    getChild<LLComboBox>("offsets")->setEnabled(self);
    getChild<LLButton>("refresh")->setEnabled(self);
    mSession = gAgent.getSessionID();
    mRigReady = true;
    refreshWorn();
    mRenderer.invalidate();
}

void LLPanelRPRigPreview::refreshWorn()
{
    auto* picker = getChild<LLComboBox>("worn");
    picker->removeall();
    picker->add("Standard body", LLSD(LLUUID::null));
    S32 selection = 0;
    if (mCapturedSelf)
    {
        for (const auto& mesh : listSelfMeshes())
        {
            picker->add(mesh.name, LLSD(mesh.item));
            if (mesh.item == mWornItem) selection = picker->getItemCount() - 1;
        }
    }
    picker->setCurrentByIndex(selection);
    if (selection == 0) mWornItem.setNull();
    picker->setEnabled(picker->getItemCount() > 1);
    getChild<LLButton>("refresh_worn")->setEnabled(mCapturedSelf);
    applyWorn();
}

void LLPanelRPRigPreview::applyWorn()
{
    mWornName.clear();
    mRenderer.clearWorn();
    if (mCapturedSelf && mWornItem.notNull())
    {
        const auto worn = captureSelfMesh(mStandard, mWornItem);
        if (!worn.error.empty()) setStatus(worn.error);
        else if (!mRenderer.setWorn(worn)) setStatus("There is not enough graphics memory to display this worn mesh.");
        else
        {
            mWornName = getChild<LLComboBox>("worn")->getSelectedItemLabel();
            setStatus("Worn mesh ready · Surface shown with a neutral material.");
        }
    }
    updateRigLabel();
}

void LLPanelRPRigPreview::updateRigLabel()
{
    std::string label = mRigLabel;
    if (!mWornName.empty()) label += " · " + mWornName;
    else if (mBodyAvailable && mRenderer.showBody) label += " · Standard body";
    getChild<LLTextBox>("rig_status")->setText(label);
}

void LLPanelRPRigPreview::resetPlayback()
{
    mPlaying = false;
    mLastTick = 0.;
    mPhase = 0.f;
    mRenderer.invalidate();
    updateControls();
}

void LLPanelRPRigPreview::updateControls()
{
    const bool animated = mMotion == Motion::FingerWiggle || mMotion == Motion::Run || mMotion == Motion::JumpingJacks;
    getChild<LLComboBox>("hand")->setEnabled(mMotion == Motion::FingerWiggle);
    getChild<LLButton>("play")->setEnabled(animated);
    getChild<LLButton>("play")->setLabel(std::string(mPlaying ? "Pause" : "Play"));
    getChild<LLButton>("restart")->setEnabled(animated);
    getChild<LLSliderCtrl>("timeline")->setEnabled(animated);
    getChild<LLSliderCtrl>("timeline")->setValue(mPhase);
    getChild<LLButton>("previous_frame")->setEnabled(animated);
    getChild<LLButton>("next_frame")->setEnabled(animated);
    getChild<LLSliderCtrl>("speed")->setEnabled(animated);
    getChild<LLCheckBoxCtrl>("loop")->setEnabled(animated);
    getChild<LLButton>("clear")->setEnabled(mHasModel || static_cast<bool>(mCancel));
    getChild<LLCheckBoxCtrl>("show_model")->setEnabled(mHasModel);
    getChild<LLButton>("fit_model")->setEnabled(mHasModel && mRenderer.showModel);
}

void LLPanelRPRigPreview::setStatus(const std::string& text)
{
    getChild<LLTextBox>("status")->setText(text);
}

void LLPanelRPRigPreview::setView(View view)
{
    getChild<LLComboBox>("view")->setCurrentByIndex(static_cast<S32>(view));
    mRenderer.setView(view);
}

void LLPanelRPRigPreview::draw()
{
    if (!mRigReady || mSession != gAgent.getSessionID()) refreshRig();
    if (mPlaying)
    {
        const auto now = LLFrameTimer::getTotalSeconds();
        if (mLastTick > 0.)
        {
            const auto speed = getChild<LLSliderCtrl>("speed")->getValueF32();
            mPhase += static_cast<F32>(std::min(now - mLastTick, 0.10)) * speed / duration(mMotion);
            if (mPhase >= 1.f)
            {
                if (mLoop) mPhase = std::fmod(mPhase, 1.f);
                else
                {
                    mPhase = 1.f;
                    mPlaying = false;
                    updateControls();
                }
            }
            getChild<LLSliderCtrl>("timeline")->setValue(mPhase);
            mRenderer.invalidate();
        }
        mLastTick = now;
    }
    mViewport->show(mRig, mMotion, mHand, mPhase);
    LLPanel::draw();
}

void LLPanelRPRigPreview::onVisibilityChange(bool visible)
{
    LLPanel::onVisibilityChange(visible);
    if (visible || !mBuilt) return;
    if (mViewport->hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    if (mCancel)
    {
        mCancel->store(true);
        mCancel.reset();
        setStatus("Load cancelled.");
    }
    mRig = {};
    mWornItem.setNull();
    mWornName.clear();
    mRenderer.clearWorn();
    getChild<LLComboBox>("worn")->removeall();
    mRigReady = false;
    mRenderer.release();
    resetPlayback();
}

void LLPanelRPRigPreview::reshape(S32 width, S32 height, bool fromParent)
{
    LLPanel::reshape(width, height, fromParent);
    if (!mBuilt) return;
    const bool compact = width < 830;
    const S32 top = compact ? 74 : 48;
    const S32 left = mFocused ? 12 : 194;
    const S32 right = width - 200;
    auto place = [this, height](const char* name, S32 x, S32 y, S32 w, S32 h)
    {
        LLRect rect;
        rect.setLeftTopAndSize(x, height - y, llmax(1, w), llmax(1, h));
        getChild<LLView>(name)->setShape(rect);
    };
    const S32 viewportRight = mFocused ? width - 12 : right - 12;
    place("viewport_host", left, top, viewportRight - left, height - top - 81);
    place("rig_status", left, height - 76, viewportRight - left, 26);
    place("status", 12, height - 43, width - 24, 34);
    place("focus", width - 111, 8, 98, 26);
    place("fit_model", compact ? 216 : 616, compact ? 37 : 8, 98, 26);
    place("background_label", compact ? 12 : 419, compact ? 43 : 15, 74, 18);
    place("background", compact ? 88 : 495, compact ? 37 : 8, 112, 26);
    place("left_panel", 12, top, 170, 394);
    place("right_panel", right, top, 188, height - top - 50);
    getChild<LLPanel>("left_panel")->setVisible(!mFocused);
    getChild<LLPanel>("right_panel")->setVisible(!mFocused);
}

void LLPanelRPRigPreview::load(const std::string& path)
{
    if (!isInVisibleChain()) return;
    if (!mRigReady) refreshRig();
    if (!mRigReady) return;
    const auto main = LL::WorkQueue::getInstance("mainloop");
    const auto worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker)
    {
        setStatus("File processing is unavailable. Try again.");
        return;
    }
    if (mCancel) mCancel->store(true);
    auto cancel = std::make_shared<std::atomic_bool>(false);
    mCancel = cancel;
    const auto handle = getHandle();
    setStatus("Reading local GLB…");
    if (!main->postTo(worker, [path, standard = mStandard, cancel]
        {
            return importGlb(path, standard, *cancel);
        }, [handle, path, cancel](const ImportedModel& result)
        {
            auto* self = dynamic_cast<LLPanelRPRigPreview*>(handle.get());
            if (!self || cancel->load() || self->mCancel != cancel || !self->isInVisibleChain()) return;
            self->mCancel.reset();
            if (!result.error.empty())
            {
                self->setStatus(result.error);
            }
            else if (!self->mRenderer.setModel(result))
            {
                self->setStatus("There is not enough graphics memory to display this model.");
            }
            else
            {
                self->mHasModel = true;
                self->mRenderer.showModel = true;
                self->getChild<LLCheckBoxCtrl>("show_model")->setValue(true);
                self->getChild<LLComboBox>("view")->setCurrentByIndex(static_cast<S32>(View::Front));
                self->mRenderer.fitModel();
                self->getChild<LLTextBox>("model")->setText(gDirUtilp->getBaseFileName(path));
                self->getChild<LLTextBox>("checks")->setText(
                    std::to_string(result.triangles) + " triangles\n" +
                    std::to_string(result.unweighted) + " unweighted vertices\n" +
                    std::to_string(result.normalized) + " weights normalized\n" +
                    std::to_string(result.degenerate) + " degenerate triangles");
                const bool rigged = std::any_of(result.surfaces.begin(), result.surfaces.end(),
                                                [](const auto& surface) { return !surface.skin.empty(); });
                self->setStatus(rigged ? "GLB loaded · Choose a motion and press Play."
                                      : "GLB loaded · This model has no skin weights.");
            }
            self->updateControls();
        }))
    {
        mCancel.reset();
        setStatus("File processing is busy. Try again.");
    }
    updateControls();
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
