// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llpanel.h"
#include "llrprigrenderer.h"
#include "lluuid.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace RPRigPreview
{
bool drop(S32 rawX, S32 rawY, const std::string& payload, bool commit);
}

class LLTabContainer;
class LLRigPreviewViewport;

// Rig Preview: try a DAE, GLB, glTF or OBJ on your avatar before uploading.
// Rigged files are read by the same loaders as Upload Model; OBJ (which holds
// no bones) is pinned to a bone you choose.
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
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    void load(const std::string& path);
    void stageClicked(S32 x, S32 y);

private:
    enum class Mode { Look, Weights };
    struct BoneCount { int joint = -1; std::size_t vertices = 0; };

    void refreshRig();
    void updateShownRig();
    void refreshBodyParts();
    void applyBodyParts(bool remember);
    void finishLoad(RPRigPreview::ImportedModel model, const std::string& path, bool reload);
    void showModel(bool fit);
    void pollFile(F64 now);
    void setView(RPRigPreview::View view);
    void setMotion(RPRigPreview::Motion motion);
    void selectBone(int joint);
    void browse();
    void clearModel();
    void rememberRecent(const std::string& path);
    std::vector<std::string> recentFiles() const;
    void toast(const std::string& text, bool good = false);
    void place(const std::string& name, const LLRect& rect, bool visible = true);
    void layout();
    void drawPanel();
    LLRect stageRect() const;
    bool staticModel() const { return mModel && !mModel->rigged; }

    RPRigPreview::Rig mStandard, mRig, mShownRig;
    RPRigPreview::Renderer mRenderer;
    LLRigPreviewViewport* mViewport = nullptr;
    std::shared_ptr<const RPRigPreview::ImportedModel> mModel;
    RPRigPreview::ImportedModel mBody;
    std::vector<BoneCount> mBones;
    std::shared_ptr<std::atomic_bool> mCancel;
    U64 mLoadToken = 0;
    LLUUID mSession;
    std::string mSourcePath, mToast;
    bool mToastGood = false;
    F64 mToastAt = 0., mNextFileCheck = 0., mLastTick = 0., mSavedAt = 0.;
    std::filesystem::file_time_type mSourceTime = std::filesystem::file_time_type::min();
    RPRigPreview::Motion mMotion = RPRigPreview::Motion::Stand;
    RPRigPreview::Hand mHand = RPRigPreview::Hand::Both;
    RPRigPreview::View mView = RPRigPreview::View::Front;
    Mode mMode = Mode::Look;
    int mSelectedBone = -1, mPinBone = -1, mBoneScroll = 0;
    U64 mBodyRevision = 0;
    F32 mPhase = 0.f, mSpeed = 1.f;
    bool mPlaying = true, mBuilt = false, mRigReady = false, mCapturedSelf = false, mBodyAvailable = false;
    bool mUploaderRead = false, mLoading = false, mScrubbing = false, mPartsOpen = false, mUseJointPositions = true;
    bool mOffsets = true, mShowOutfit = true, mUseMeshBody = true, mSelf = true;
    int mLighting = 0;
};
