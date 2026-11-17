/** Local scene cameras. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include "llenvironment.h"
#include "llvoavatar.h"
#include "llagentcamera.h"
class LLViewerObject;
class LLViewerTexture;
class LLToolset;class LLTool;
namespace AeloPhoto {
bool playing();bool hidingTags();void tick();void pause();void stop();
bool cameraMode();
bool hideLoadingEffects();
bool takeNativeCamera();
void updateWorkspace();
bool focusTarget(LLVector3d& target);bool followingTarget();
bool isolatingSubjects();bool hideObject(LLViewerObject* object);bool pickSubject(S32 x,S32 y,MASK mask);
void refreshVisibility();
void drawGuides(S32 width,S32 height);
bool backgroundColor(LLColor4& color);
void renderBackground();bool mattePass();bool gradingCutout();
bool prepareRead(S32 width,S32 height);
void readLine(S32 x,S32 y,S32 width,S32 pixelOffset);
class RenderScope {bool mActive=false;S32 mOcclusion=0;public:RenderScope();~RenderScope();};
}
class LLFloaterAeloPhotoStudio final : public LLFloater {
public:
 explicit LLFloaterAeloPhotoStudio(const LLSD& key):LLFloater(key){}
 ~LLFloaterAeloPhotoStudio() override;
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
private:
 void applyLens();void syncAspect();void isolate();void refreshSubjects();bool addSubject(LLViewerObject* object,bool exclude,bool update=true);void startFraming(const std::string& page);void restoreSession();void collapse();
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
 std::vector<LLAnimPauseRequest> mPausedAvatars;
 struct ViewState {LLHandle<LLView> view;bool visible=false,floater=false,minimized=false;LLRect rect;};
 std::vector<ViewState> mBeforeViews;std::vector<LLHandle<LLView>> mHelpers;
 LLHandle<LLView> mBeforeFocus,mPoseOverlay;
 LLHandle<LLView> mBeforeParent,mStatusContainer;bool mBeforeStatusMouse=true;
 LLToolset* mBeforeToolset=nullptr;LLTool* mBeforeTool=nullptr;LLTool* mWorkspaceTool=nullptr;
 bool mWorkspace=false,mDockOpen=false,mClean=false,mBeforeHUD=true,mBeforeUIFeature=true;
};
