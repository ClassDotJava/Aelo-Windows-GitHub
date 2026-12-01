// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
#include "llimage.h"
#include "lltooldraganddrop.h"
#include "llaeloavatarphoto.h"
#include <functional>
#include <memory>
#include <string>

class LLViewerTexture;

namespace RPOutfitCards
{
using Captured = std::function<void(const LLSD&, const LLPointer<LLImageRaw>&)>;
void openCapture(const LLUUID& outfit, Captured done);
// One still picture (no 360 turn), for the outfit pictures in Outfits &
// Appearance. Kept on this computer; nothing is shared.
void openStill(const LLUUID& outfit, Captured done);

// The recorder: you, drawn by the viewer's own renderer exactly as you look
// in-world, on a backdrop, in a pose, and a 24-angle turn recorded on request.
// While it is open only you are drawn, like a photo studio.
class Capture final : public LLFloater
{
public:
    explicit Capture(const LLSD& key) : LLFloater(key) {}
    ~Capture() override;
    bool postBuild() override;
    void onOpen(const LLSD&) override;
    void onClose(bool quitting) override;
    void draw() override;
    void callback(Captured value) { mDone = std::move(value); }
    void still(bool on) { mStill = on; }
    // A pose or animation dragged in from your inventory: it plays on you
    // (only you see it) and the picture takes its pose.
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo,
        EAcceptance* accept, std::string& tooltip) override;
    void orbit(S32 dx, S32 dy);
    void zoom(S32 clicks);
    bool canPreview() const { return mReady && !mCapturing; }
    LLViewerTexture* preview() const;
private:
    void prepare();
    void start();
    void shootNext();
    void refreshPreview();
    void cancel();
    void status(const std::string&);
    void place();
    void drawChrome();
    void drawLabels();
    void playPose();
    void stopPose();
    void stopDropped();
    AeloAvatarPhoto::View view(S32 width, S32 height, int angle = 0) const;
    LLPointer<LLImageRaw> finish(const LLPointer<LLImageRaw>& clear) const;
    std::unique_ptr<AeloAvatarPhoto::Studio> mStudio;
    LLUUID mSession, mFolder, mPlaying;
    LLSD mSpin;
    LLPointer<LLImageRaw> mPoster;
    LLPointer<LLViewerTexture> mPreview;
    Captured mDone;
    std::string mStatus;
    U64 mTicket = 0;
    int mAngle = 0, mWidth = 384, mHeight = 512;
    int mBackground = 2, mFacing = 0, mPose = 0, mQuality = 384;
    float mYaw = 0.f, mPitch = 4.f, mZoom = 1.f;
    bool mReady = false, mCapturing = false, mEncoding = false, mShooting = false;
    bool mLikeness = false, mStill = false, mPreviewDirty = true;
    F64 mPoseAt = 0., mNextPreview = 0.;
    // The dropped animation: what plays, since when it plays, and its name.
    LLUUID mDroppedAnimation;
    std::string mDroppedName;
    F64 mDroppedAt = 0., mDroppedActiveAt = 0.;
};
}
