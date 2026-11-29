// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
#include "lltooldraganddrop.h"
#include "rprigpreview/llrprigrenderer.h"
#include <functional>
#include <string>
#include <vector>

namespace RPOutfitCards
{
using Captured = std::function<void(const LLSD&, const LLPointer<LLImageRaw>&)>;
void openCapture(const LLUUID& outfit, Captured done);
// One still picture (no 360 turn), for the outfit pictures in Outfits &
// Appearance. Kept on this computer; nothing is shared.
void openStill(const LLUUID& outfit, Captured done);

// The recorder: you, live in 3D, with background, light and pose, and a
// smooth 24-angle turn recorded on request. Items whose mesh cannot be read
// are left out and listed rather than stopping the whole preview.
class Capture final : public LLFloater
{
public:
    explicit Capture(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD&) override;
    void onClose(bool quitting) override;
    void draw() override;
    void callback(Captured value) { mDone = std::move(value); }
    void still(bool on) { mStill = on; }
    F32 phase() const { return mPhase; }
    // A pose or animation dragged in from your inventory: it plays on you
    // (only you see it) and the picture takes its pose.
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo,
        EAcceptance* accept, std::string& tooltip) override;
    void orbit(S32 dx, S32 dy);
    void zoom(S32 clicks);
    bool canPreview() const { return mReady && !mCapturing; }
    RPRigPreview::Motion motion() const { return mMotion; }
private:
    void prepare(bool mannequin);
    void start(bool waited = false);
    void tick();
    void cancel();
    void status(const std::string&);
    void place();
    void studio();
    void drawChrome();
    void drawLabels();
    RPRigPreview::Rig mStandard, mRig;
    RPRigPreview::Renderer mRenderer;
    RPRigPreview::Motion mMotion = RPRigPreview::Motion::Stand;
    RPRigPreview::ImportedModel mScene;
    LLUUID mSession, mFolder;
    LLSD mSpin;
    LLPointer<LLImageRaw> mPoster;
    Captured mDone;
    std::vector<std::string> mLeftOut;
    std::string mStatus;
    U64 mTicket = 0;
    int mAngle = 0, mWidth = 384, mHeight = 512;
    int mBackground = 2, mLighting = 0, mPose = 0, mQuality = 384;
    int mRetries = 0;
    F64 mNext = 0., mDeadline = 0., mRetryAt = 0.;
    bool mReady = false, mCapturing = false, mEncoding = false, mMannequin = false, mPreparing = false;
    bool mLikeness = false;
    bool mStill = false;
    F32 mPhase = 0.f;
    // The dropped animation: what plays, since when it plays, and its name.
    LLUUID mDroppedAnimation;
    std::string mDroppedName;
    F64 mDroppedAt = 0., mDroppedActiveAt = 0.;
    void stopDropped();
    // Recording waits until every texture has arrived (or a short while).
    bool mWaitingTextures = false;
    F64 mWaitUntil = 0.;
};
}
