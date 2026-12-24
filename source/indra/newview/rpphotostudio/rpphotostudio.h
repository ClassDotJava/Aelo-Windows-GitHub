/** Native phone camera presenter. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "rpphotostudiostate.h"
#include "rpphotolayout.h"
#include "rpphotorestore.h"
#include "rpphotocapture.h"
#include "rpphotocapturepolicy.h"
#include "llinventoryobserver.h"
#include "llview.h"
#include "rpphotocard.h"
#include "v3math.h"
#include <vector>
#include <string>
#include <array>
#include <atomic>
#include <memory>
#include <functional>

class LLFloaterAeloPhotoStudio;
namespace RPPhotoSkyPolicy { struct Picture; }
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
    // Esc puts an open tool page or list away first.
    bool closeTool();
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
    void quickShot(const std::string& name);
    void cycleTimer();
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
    void post(RPPhotoCapture::Job job);
    // A strip (four shots, each with its own effect) or a loop (about three seconds).
    enum class Sequence { None, Strip, Loop };
    void beginSequence(Sequence kind);
    void stepSequence();
    void endSequence();
    void finished(U64 visit,RPPhotoCapture::Developed result);
    void saveCopy();
    void openFolder();
    void chooseFolder();
    void drawOverlay(const LLRect& rect);
    // The camera chrome (rpphotochrome.cpp): glass, icons and keys drawn under
    // the live controls. Its keys press the classic controls they stand for.
    struct ChromeHit
    {
        LLRect rect;
        std::function<void()> click;
        std::function<void(S32,S32)> drag;   // also called once where the press began
        std::function<void(S32)> wheel;
        bool menu=false,solid=false;         // solid: glass that keeps clicks off the world
    };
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
    std::string mMenu; // the open quick list: "aspect"
    std::vector<std::string> mShownFields;
    std::vector<LLRect> mLive; // real widgets that take their own clicks
    std::function<void(S32,S32)> mDrag;
    void addHit(const LLRect& rect,std::function<void()> click,bool menu=false);
    LLRect keptFrame(const LLRect& rect) const;
    F32 lensMM() const;
    void setLens(F32 mm);
    void stepLens(S32 by);
    void turnCamera(F32 around,F32 over);
    F32 cameraTilt() const;
    void tiltCamera(F32 degrees);
    void openTool(const std::string& name);
    void drawFilm(const LLRect& film,S32 mx,S32 my);
    void drawLamps(const LLRect& rect);
    void drawPrints(const LLRect& rect);
    void drawFlyingPrint(const LLRect& rect);
    void print(LLViewerTexture* image,const LLRectf& uv,F32 cx,F32 cy,F32 w,F32 h,F32 angle,F32 alpha);
    // Tool pages and finished frames (rpphotopages.cpp).
    struct Page;
    void drawTool();
    void pageLooks(Page& page);
    void pageEffects(Page& page);
    void pageLight(Page& page);
    // The Sky tool: rpphotosky.h changes the sky, rpphotoskydraw.cpp draws the map, the small skies and the rings on the photo.
    void pageSky(Page& page);
    void drawSkyMap(const LLRect& row,S32 size,const LLRect& view,S32 mx,S32 my,bool inside);
    void drawSkySmall(const LLRect& b,const RPPhotoSkyPolicy::Picture& picture);
    void drawSkyLights(const LLRect& rect);
    bool skyAllowed(); // before every change: says so when an RLV rule holds the sky, and drops any preset still loading
    enum SkyPart { SkyWhole, SkySun, SkyMoon, SkyLight, SkyAir, SkyClouds };
    S32 mSkyPart=SkyWhole,mSkyGrab=-1; // the open part of the page; what is being dragged: 0 the sun, 1 the moon
    F32 mSkyOffX=0.f,mSkyOffY=0.f;
    void pageLens(Page& page);
    void pageFrame(Page& page);
    void pagePose(Page& page);
    // The face tool (rpphotoface.cpp): the drawn face whose dots you drag.
    void pageFace(Page& page);
    void drawFace(const LLRect& area,const LLRect& view,S32 mx,S32 my,bool inside);
    void drawFaceSmall(const LLRect& b,S32 preset);
    bool mFaceView=false;
    void pageMore(Page& page);
    void prepareLabels();
    void drawCardInk(const LLRect& card,S32 frame);
    void drawCard(const LLRect& area,S32 frame);
    void drawFrames(const LLRect& rect,const LLRect& kept);
    RPPhotoCard::Labels mLabels;
    std::array<LLPointer<LLViewerTexture>,3> mLabelTextures;
    std::string mLabelKey,mTool,mBackTool; // the open page, and the one a classic page returns to
    F32 mScroll=0.f,mFilmTo=0.f,mFilmShown=0.f,mModeShown=-1.f,mDialShown=-1000.f,mDialStart=50.f;
    S32 mDialFrom=0,mTurnX=0,mTurnY=0,mLampX=0,mLampY=0;
    bool mDialTurning=false; // the press began on the dial's ring, which turns the camera
    LLVector3 mLampFrom;
    F64 mToolAt=0.,mFlyAt=0.;
    Sequence mSequence=Sequence::None;
    std::vector<LLPointer<LLImageRaw>> mSequenceShots;
    F64 mSequenceAt=0.,mSequenceNext=0.;
    F32 mSplitKept=-1.f;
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
    bool mFly=false; // flying the camera was turned on with its key, and stays on until that key turns it off
    bool mObserved=false,mLibraryDirty=true,mKeepView=false,mReview=false,mHeld=false,mForceRender=false;
    bool mVaultAuto=false;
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
