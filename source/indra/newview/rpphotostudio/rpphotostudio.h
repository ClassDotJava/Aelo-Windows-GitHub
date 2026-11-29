/** Native phone camera presenter. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "rpphotostudiostate.h"
#include "rpphotolayout.h"
#include "rpphotorestore.h"
#include "rpphotocapture.h"
#include "rpphotocapturepolicy.h"
#include "llinventoryobserver.h"
#include "llview.h"
#include <vector>
#include <string>
#include <array>
#include <atomic>
#include <memory>
#include <functional>

class LLFloaterAeloPhotoStudio;
class LLPanel;
class LLViewerTexture;
namespace RPPhotoStudio
{
class Controller final : public LLInventoryObserver
{
public:
    explicit Controller(LLFloaterAeloPhotoStudio& host);
    ~Controller() override;
    bool begin();
    void ready();
    void finish();
    bool active() const { return mState.state()!=State::Closed; }
    bool reviewing() const { return mReview; }
    void layout();
    void update();
    void setStatus(const std::string& message);
    void requestExit(bool keep=false,bool classic=false);
    // Shutter: capture() starts a shot after any timer. shoot() runs when the
    // timer ends; it returns true when the host must render the photo at the
    // given size (larger than the screen, or transparent), else the finished
    // frame is read back without re-rendering.
    bool capture();
    F64 settleDelay() const { return mPlan.instant ? 0. : .15; }
    bool shoot(bool cutout,S32& width,S32& height);
    void developed(LLPointer<LLImageRaw> photo,bool cutout);
    void captured(bool success);
    bool keepingView() const { return mKeepView; }
    void changed(U32) override { mLibraryDirty=true; }
    void showPage(const std::string& page);
    void legacyPage(const std::string& page,bool open);
    void cancelEnvironment(){mEnvironmentTickets.fill(0);mAppliedEnvironment.fill("");}
    StateMachine& state(){return mState;}
    void refreshGallery();
private:
    struct Placement {LLHandle<LLView> view;LLRect rect;};
    struct Shot
    {
        std::string path;
        LLPointer<LLViewerTexture> view,thumb;
        RPPhotoCapturePolicy::UV viewUV,thumbUV;
        F64 aspect=1.;
    };
    void command(const std::string& action);
    void mode(const std::string& name);
    void library();
    void playAnimation(bool preset);
    void stopAnimation();
    void graphics();
    void windlight();
    void reflow(S32 width);
    void notify(const std::string& message);
    F64 frameAspect() const;
    RPPhotoCapturePolicy::Plan plan() const;
    void develop(LLPointer<LLImageRaw> photo);
    void finished(U64 visit,RPPhotoCapture::Developed result);
    void saveCopy();
    void openFolder();
    void chooseFolder();
    void drawOverlay(const LLRect& rect);
    // The camera chrome (rpphotochrome.cpp): glass, icons and keys drawn under
    // the live controls. Its keys press the classic controls they stand for.
    struct ChromeHit {LLRect rect;std::function<void()> click;bool menu=false;};
    // Two layers: the back one paints under the live controls; the front one
    // is invisible except for name tips and pick lists, and takes the clicks
    // for every drawn key (the sheets above the back layer would swallow them).
    enum class Layer { Back, Front, Dock };
    LLView* createChrome(Layer layer);
    void drawDockGlass();
    LLHandle<LLView> mDockGlass;
    void drawChrome(const LLRect& rect);
    void drawChromeFront(const LLRect& rect);
    LLRect mTip;
    std::string mTipText;
    LLHandle<LLView> mChromeFront;
    bool chromeMouse(S32 x,S32 y);
    // True over the Studio's own keys and sheets (autofocus ignores the pointer there).
    bool coversPoint(S32 x,S32 y) const;
    std::vector<ChromeHit> mChromeHits;
    std::string mMenu; // the open quick list: "aspect" or "quality"
    LLHandle<LLView> mChrome;
    Layout mLayout;
    // The tool pages, drawn natively (rpphotosheet.h): page panel name and its sheet.
    std::vector<std::pair<std::string,LLHandle<LLView>>> mSheets;
    LLViewerTexture* selectedTexture() const;
    LLRectf selectedRegion() const;
    F64 selectedAspect() const;
    LLFloaterAeloPhotoStudio& mHost;
    StateMachine mState;
    Restore mRestore;
    LLHandle<LLView> mUI;
    std::vector<Placement> mOriginal;
    std::vector<Placement> mPanels;
    std::vector<Placement> mFieldChildren;
    LLHandle<LLView> mShutter,mThumb,mOverlay,mFilmstrip,mStatusPill;
    LLHandle<LLView> mReviewPreview;
    LLRect mBounds;
    LLRect mAnchor;
    std::string mPage,mMode="Photo",mFolder;
    LLUUID mAccount;
    U32 mPosePlayback=0;
    bool mObserved=false,mLibraryDirty=true,mKeepView=false,mReview=false,mHeld=false,mForceRender=false;
    S32 mContentWidth=0,mJobs=0,mSelected=0;
    U64 mVisit=0,mFastTicket=0;
    F64 mLibraryRefreshAt=0.,mFlashAt=-1.,mStatusAt=0.;
    RPPhotoCapturePolicy::Plan mPlan;
    std::vector<Shot> mShots;
    std::shared_ptr<std::atomic<bool>> mCancel;
    std::array<U64,3> mEnvironmentTickets{};
    std::array<std::string,3> mAppliedEnvironment{};
};
}
