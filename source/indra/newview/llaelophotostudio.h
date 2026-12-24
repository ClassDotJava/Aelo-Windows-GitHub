/** Local scene cameras. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include "llenvironment.h"
#include "llvoavatar.h"
#include "llagentcamera.h"
#include "llimage.h"
#include <memory>
#include <atomic>
#include <functional>
#include <string>
#include <vector>
namespace RPPhotoStudio { class Controller; }
class LLViewerObject;
class LLViewerTexture;
class LLToolset;class LLTool;
namespace AeloPhoto {
bool playing();bool hidingTags();void tick();void pause();void stop();
void shutdown();
bool cameraMode();
// The Studio is open with its controls hidden.
bool cleanView();
// Ctrl+Shift+U, Ctrl+Shift+F1 or Ctrl+Alt+F1: photo mode hides everything but the picture and its effects.
bool hideKey(KEY key,MASK mask);
bool studioMotion();
bool hideLoadingEffects();
bool takeNativeCamera();
void updateWorkspace();
bool captureSessionPreview();
bool focusTarget(LLVector3d& target);bool followingTarget();
// Focus. With nothing locked, depth of field follows your chosen subjects,
// else a head near the pointer, else whatever is under it (RPPhotoStudioAutoFocus).
// focusFace() locks onto the head in focus, else the one nearest the frame's centre.
// Pressing again adds the next person; after the last one it turns off.
std::string focusFace();
std::string focusEveryone();
bool faceLocked();
// Let go of every head and follow the pointer again.
void releaseFocus();
// How many heads are kept in focus, and how far from the camera they reach.
S32 headsInFocus();
bool focusReach(F32& nearest,F32& farthest);
// The people kept in focus, else the one auto focus is on; may be nobody.
void peopleInFocus(std::vector<LLVOAvatar*>& people);
// A click on a head in the picture adds or removes it.
void pressHead(S32 x,S32 y);
// Auto focus is on a head the pointer came near. It stays there, so moving
// to the shutter does not lose it, until the pointer nears another head.
bool headHeld();
bool autoFocusing();
// The Studio's own controls: the pointer over them never moves the focus.
void setPointerTest(std::function<bool(S32,S32)> test);
bool isolatingSubjects();bool hideObject(LLViewerObject* object);bool pickSubject(S32 x,S32 y,MASK mask);
void refreshVisibility();
void drawGuides(S32 width,S32 height);
bool backgroundColor(LLColor4& color);
void renderBackground();bool mattePass();bool gradingCutout();
// A clear-background picture (straight RGBA) of whatever AurexaVisibility
// keeps, from the current camera. For AeloAvatarPhoto; null when not isolated.
LLPointer<LLImageRaw> captureCutout(S32 width,S32 height);
bool prepareRead(S32 width,S32 height);
void readLine(S32 x,S32 y,S32 width,S32 pixelOffset);
// Reads rows [y, y+height) at once when they sit side by side in the picture.
void readBlock(S32 x,S32 y,S32 width,S32 height,S32 pixelOffset,S32 rowPixels);
// Both matte passes reuse one picture-sized set of render buffers.
bool heldBuffers(S32 width,S32 height,S32& originalWidth,S32& originalHeight);
void holdBuffers(S32 originalWidth,S32 originalHeight,S32 width,S32 height);
bool holdingBuffers();
class RenderScope {bool mActive=false;S32 mOcclusion=0;public:RenderScope();~RenderScope();};
}
class LLFloaterAeloPhotoStudio final : public LLFloater {
public:
 explicit LLFloaterAeloPhotoStudio(const LLSD& key);
 ~LLFloaterAeloPhotoStudio() override;
 // The key selects a page. Every entry point shares the same camera session.
 bool matchesKey(const LLSD&) override { return true; }
 bool postBuild() override;
 void onOpen(const LLSD& key) override;
 void draw() override;
 void onClose(bool quitting) override;
 bool handleKeyHere(KEY key,MASK mask) override;
 bool handleMouseDown(S32 x,S32 y,MASK mask) override {return LLPanel::handleMouseDown(x,y,mask);}
 bool handleRightMouseDown(S32 x,S32 y,MASK mask) override {return LLPanel::handleRightMouseDown(x,y,mask);}
 bool handleMiddleMouseDown(S32 x,S32 y,MASK mask) override {return LLPanel::handleMiddleMouseDown(x,y,mask);}
 bool handleDoubleClick(S32 x,S32 y,MASK mask) override {LLPanel::handleDoubleClick(x,y,mask);return true;}
 bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
 void updateWorkspace();
 bool takeNativeCamera();
 bool cleanView() const { return mClean; }
 bool pickSubject(S32 x,S32 y,MASK mask);
 bool sessionPreview();
 void say(const std::string& message){status(message);}
private:
 friend class RPPhotoStudio::Controller;
 friend void AeloPhoto::shutdown();
 void savePhoto(bool choose=true);
 std::unique_ptr<RPPhotoStudio::Controller> mStudio;
 bool mPhoneRequested=false,mEncoding=false,mSessionPreview=false;
 U64 mCaptureGeneration=0;
 std::shared_ptr<std::atomic<bool>> mEncodeCancel;
 std::string mStatusText;
 LLRect mWorkspaceBounds;
 void applyLens();void syncAspect();void isolate();void refreshSubjects();bool addSubject(LLViewerObject* object,bool exclude,bool update=true);void startFraming(const std::string& page);void restoreSession(bool disconnecting=false);void collapse();
 void beginWorkspace();void restoreWorkspace();void layoutWorkspace();void setCleanView(bool clean);
 void selectPage(const std::string& name,bool open=true);void showHelper(const std::string& name,const LLSD& key=LLSD());
 void rememberView(LLView* view,bool initial);void hideWorkspaceViews(bool initial);
 void capture(bool save);
 void poseControls();
 void restorePose(const LLSD& frame);
 void refresh() override;
 void saveFrame();
 void recall();
 void play();
 void transfer(bool importing);
 void status(const std::string& message);
 std::string mCaptureFile;
 F64 mCaptureAt=0.;
 bool mSession=false,mSaveCapture=true,mWasFlycam=false,mBeforeMouseLook=false,mBeforeNavigation=false;S32 mSubjectPick=0;std::string mReturnPage="camera";
 bool mOwnPose=false;U32 mPoseGeneration=0;U64 mLookRequest=0;
 LLUUID mAccount,mRegion;
 LLSD mBeforeLook,mBeforeCamera;
 LLAgentCamera::PhotoView mBeforeNativeView;
 bool mRestoreNativeView=false;
 LLEnvironment::EnvSelection_t mBeforeEnvironment=LLEnvironment::ENV_LOCAL;
 LLSettingsSky::ptr_t mBeforeSky;LLSettingsWater::ptr_t mBeforeWater;LLSettingsDay::ptr_t mBeforeDay;
 LLSettingsDay::Seconds mBeforeDayLength{},mBeforeDayOffset{};
 LLPointer<LLImageRaw> mPhoto;
 LLPointer<LLViewerTexture> mPreview;
 LLRectf mPreviewUV{0.f,1.f,1.f,0.f};
 F64 mPreviewAspect=1.;
 std::vector<LLAnimPauseRequest> mPausedAvatars;
 struct ViewState {LLHandle<LLView> view;bool visible=false,floater=false,minimized=false;LLRect rect;};
 std::vector<ViewState> mBeforeViews;std::vector<LLHandle<LLView>> mHelpers;
 std::vector<LLView*> mWorkspaceScratch;
 LLHandle<LLView> mBeforeFocus,mPoseOverlay;
 LLHandle<LLView> mBeforeParent,mStatusContainer;bool mBeforeStatusMouse=true;
 LLToolset* mBeforeToolset=nullptr;LLTool* mBeforeTool=nullptr;LLTool* mWorkspaceTool=nullptr;
 bool mWorkspace=false,mDockOpen=false,mClean=false,mBeforeHUD=true,mBeforeUIFeature=true;
};
