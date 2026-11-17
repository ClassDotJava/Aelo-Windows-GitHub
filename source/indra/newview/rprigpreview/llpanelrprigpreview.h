// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llpanel.h"
#include "llrprigrenderer.h"
#include "lluuid.h"

#include <atomic>
#include <memory>

namespace RPRigPreview
{
bool drop(S32 rawX, S32 rawY, const std::string& payload, bool commit);
}

class LLTabContainer;
class LLRigPreviewViewport;

class LLPanelRPRigPreview final : public LLPanel
{
public:
    explicit LLPanelRPRigPreview(const LLPanel::Params& params) : LLPanel(params) {}
    ~LLPanelRPRigPreview() override;
    static void addTab(LLTabContainer& tabs);
    bool postBuild() override;
    void draw() override;
    void reshape(S32 width, S32 height, bool fromParent = true) override;
    void onVisibilityChange(bool visible) override;
    void load(const std::string& path);

private:
    void refreshRig();
    void refreshWorn();
    void applyWorn();
    void updateRigLabel();
    void resetPlayback();
    void updateControls();
    void setStatus(const std::string& text);
    void setView(RPRigPreview::View view);

    RPRigPreview::Rig mStandard, mRig;
    RPRigPreview::Motion mMotion = RPRigPreview::Motion::Stand;
    RPRigPreview::Hand mHand = RPRigPreview::Hand::Both;
    RPRigPreview::Renderer mRenderer;
    LLRigPreviewViewport* mViewport = nullptr;
    std::shared_ptr<std::atomic_bool> mCancel;
    LLUUID mSession;
    LLUUID mWornItem;
    std::string mRigLabel;
    std::string mWornName;
    F64 mLastTick = 0.;
    F32 mPhase = 0.f;
    bool mPlaying = false, mLoop = true, mBuilt = false, mRigReady = false, mFocused = false;
    bool mHasModel = false;
    bool mBodyAvailable = false;
    bool mCapturedSelf = false;
};
