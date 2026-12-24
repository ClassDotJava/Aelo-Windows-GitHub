/** Aelo local keyboard/mouse flycam. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloflycam.h"
#include "llaeloflycampolicy.h"
#include "llaeloflycambar.h"
#include "llaeloflycampad.h"
#include "llaeloflycamfocus.h"
#include "llaeloflycamfocuspolicy.h"
#include "llaelocamerafollow.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llviewercontrol.h"
#include "llviewercamera.h"
#include "llviewerjoystick.h"
#include "llviewerwindow.h"
#include "llviewerregion.h"
#include "llwindow.h"
#include "v3dmath.h"
#include "llvoavatarself.h"
#include "llviewerobjectlist.h"
#include "pipeline.h"
#include "llaurexapose.h"
#include "llkeyboard.h"
#include "llfocusmgr.h"
#include "llmodaldialog.h"
#include "llbutton.h"
#include "lltextbox.h"
#include "llframetimer.h"
#include "llsdutil_math.h"
#include "llfloaterreg.h"
#include "llaelophotostudio.h"
#include "llaelopadgame.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#if LL_WINDOWS
#include <windows.h>
#include <Xinput.h>
#endif
namespace {
bool running=false,navigation=false;
void publishNative();
LLUUID region;
LLVector3d positionGlobal;
LLVector3 velocity,axes;
F32 yaw=0.f,pitch=0.f,turn=0.f,tilt=0.f,roll=0.f,targetYaw=0.f,targetPitch=0.f,targetRoll=0.f,fov=1.f,focusDistance=4.f;
F32 studioLens=0.f;
F64 inputUntil=0.;
S32 controllerKind=0; // 0 none, 1 game pad, 2 another joystick
F64 edgeAt=-100.;
// What the pad says, untouched: left stick x and y, right stick x and y, the two triggers, and its buttons.
bool readXInput(F32 axes[6],unsigned& buttons){
#if LL_WINDOWS
 using GetState=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);
 static GetState getState=[](){
  GetState fn=nullptr;
  HMODULE module=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!module)module=LoadLibraryExW(L"xinput9_1_0.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(module){const FARPROC address=GetProcAddress(module,"XInputGetState");static_assert(sizeof(fn)==sizeof(address),"XInput pointer size");std::memcpy(&fn,&address,sizeof(fn));}
  return fn;
 }();
 // Missing devices are probed once a second; connected devices once a frame.
 static DWORD selected=XUSER_MAX_COUNT;static F64 nextProbe=0.;
 XINPUT_STATE state={};
 if(!getState)return false;
 if(selected<XUSER_MAX_COUNT && getState(selected,&state)!=ERROR_SUCCESS){selected=XUSER_MAX_COUNT;nextProbe=0.;}
 if(selected==XUSER_MAX_COUNT){
  const F64 now=LLFrameTimer::getElapsedSeconds();if(now<nextProbe)return false;nextProbe=now+1.;
  for(DWORD index=0;index<XUSER_MAX_COUNT;++index)if(getState(index,&state)==ERROR_SUCCESS){selected=index;break;}
  if(selected==XUSER_MAX_COUNT)return false;
 }
 const auto& pad=state.Gamepad;
 auto stick=[](SHORT value){return F32(value)/(value<0?32768.f:32767.f);};
 axes[0]=stick(pad.sThumbLX);axes[1]=stick(pad.sThumbLY);axes[2]=stick(pad.sThumbRX);axes[3]=stick(pad.sThumbRY);
 axes[4]=F32(pad.bLeftTrigger)/255.f;axes[5]=F32(pad.bRightTrigger)/255.f;
 buttons=pad.wButtons;
 return true;
#else
 (void)axes;(void)buttons;
 return false;
#endif
}
// XInput first on Windows; any other pad (PlayStation, Switch, a Mac) through the base viewer's.
bool readPad(F32 axes[6],unsigned& buttons){
 for(int i=0;i<6;++i)axes[i]=0.f;
 buttons=0u;
 if(readXInput(axes,buttons))return true;
 for(int i=0;i<6;++i)axes[i]=0.f;
 buttons=0u;
 return AeloPadGame::readPad(axes,buttons);
}
// Read once a frame, whoever asks first, so that a press is one press to everyone.
struct PadFrame {bool found=false;F32 axes[6]={};unsigned down=0u,fresh=0u;};
const PadFrame& padFrame(){
 static PadFrame frame;static S64 at=-1;static unsigned before=0u;
 const S64 now=S64(LLFrameTimer::getFrameCount());
 if(at!=now){
  at=now;frame=PadFrame();frame.found=readPad(frame.axes,frame.down);
  frame.down|=AeloPad::triggers(frame.axes[4],frame.axes[5],before);
  frame.fresh=AeloPad::pressed(frame.down,before);before=frame.down;
 }
 return frame;
}
// ---- people: whoever is in the middle of the view is kept sharp, and the lens opens so that what is behind them blurs
LLUUID subject;F32 lensOpen=0.f;F64 nextLook=0.,lostSince=0.;bool lensForced=false;
// Depth of field is switched on for the flight only. It is never saved, and what you chose comes back when you land.
void lensPower(bool on){
 static LLCachedControl<bool> blurs(gSavedSettings,"RenderDepthOfField",false);
 if(on?(lensForced||blurs):!lensForced)return;
 LLControlVariablePtr dof=gSavedSettings.getControl("RenderDepthOfField");
 if(dof.isNull())return;
 lensForced=on;
 if(on)dof->setValue(LLSD(true),false);else dof->setValue(dof->getSaveValue());
}
// Nothing solid between the lens and them. Glass, and what people wear or hold, does not count.
bool clearTo(const LLVector3& eye,const LLVector3& spot){
 LLVector3 to=spot-eye;const F32 length=to.length();
 if(length<1.2f)return true;
 to*=(length-.9f)/length;
 const LLVector3 reach=eye+to;
 LLVector4a start,end;start.load3(eye.mV);end.load3(reach.mV);
 S32 face=-1;
 const LLViewerObject* hit=gPipeline.lineSegmentIntersectInWorld(start,end,false,false,true,false,&face);
 return !hit||hit->isAttachment()||hit->isAvatar();
}
void focusPeople(bool want,F32 dt){
 static LLCachedControl<bool> wanted(gSavedSettings,"AeloFlycamFocusPeople",true);
 const bool on=want&&wanted;
 lensPower(on);
 if(!on){subject.setNull();lensOpen=0.f;lostSince=0.;return;}
 const LLViewerCamera& view=LLViewerCamera::instance();
 const LLVector3 eye=view.getOrigin(),ahead=view.getAtAxis();
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(now>=nextLook){
  // Who is there is looked for a few times a second, not every frame.
  nextLook=now+.15;
  struct Seen {LLUUID id;F32 mark;LLVector3 spot;};
  std::vector<Seen> seen;
  for(LLCharacter* character:LLCharacter::sInstances){
   auto* avatar=dynamic_cast<LLVOAvatar*>(character);
   if(!avatar||avatar->isDead()||avatar->isControlAvatar()||avatar->isUIAvatar()||!avatar->isVisible())continue;
   const bool held=avatar->getID()==subject;
   Seen one{avatar->getID(),-1.f,LLVector3()};
   // Their head or their chest, whichever is nearer the middle of the view.
   for(LLJoint* joint:{avatar->mHeadp,avatar->mChestp}){
    if(!joint)continue;
    const LLVector3 spot=joint->getWorldPosition(),to=spot-eye;
    const F32 away=to*ahead,length=to.length();
    if(away<.3f||length<.3f)continue;
    const F32 score=AeloFlycamFocus::mark(std::acos(llclamp(away/length,-1.f,1.f)),away,fov,held);
    if(score>=0.f&&(one.mark<0.f||score<one.mark)){one.mark=score;one.spot=spot;}
   }
   if(one.mark>=0.f)seen.push_back(one);
  }
  std::sort(seen.begin(),seen.end(),[](const Seen& a,const Seen& b){return a.mark<b.mark;});
  // Someone behind a wall is nobody to focus on: the next best is tried.
  LLUUID found;
  for(size_t i=0;i<seen.size()&&i<3&&found.isNull();++i)if(clearTo(eye,seen[i].spot))found=seen[i].id;
  if(found.notNull()){subject=found;lostSince=0.;}
  else if(subject.notNull()){
   // A moment's grace, so that someone walking past does not throw the focus.
   if(lostSince<=0.)lostSince=now;else if(now-lostSince>.45)subject.setNull();
  }
 }
 LLViewerObject* object=subject.notNull()?gObjectList.findObject(subject):nullptr;
 LLVOAvatar* who=object?object->asAvatar():nullptr;
 LLJoint* head=who&&!who->isDead()?(who->mHeadp?who->mHeadp:who->mChestp):nullptr;
 const F32 away=head?(head->getWorldPosition()-eye)*ahead:0.f;
 if(away>=.3f){
  focusDistance=AeloFlycamFocus::pull(focusDistance,llmin(away,256.f),dt,.16f);
  lensOpen=llmin(1.f,lensOpen+dt/.45f);
 }else{
  if(!head)subject.setNull();
  lensOpen=llmax(0.f,lensOpen-dt/.6f);
 }
}
bool acceptsCameraInput(){
 auto* focused=dynamic_cast<LLUICtrl*>(gFocusMgr.getKeyboardFocus());
 const auto* popup = gFocusMgr.getTopCtrl();
 const bool uiVisible = !gViewerWindow || gViewerWindow->getUIVisibility();
 return gFocusMgr.getAppHasFocus() && LLModalDialog::activeCount() == 0 &&
     !(uiVisible && popup && popup->isInVisibleChain()) &&
     !(uiVisible && focused && focused->isInVisibleChain() && focused->acceptsTextInput());
}
bool beforeCursorHidden=false;
class FreeLook final : public LLPanel {
public:
 explicit FreeLook(const LLPanel::Params& p):LLPanel(p){}
 bool handleHover(S32,S32,MASK) override {
  if(gFocusMgr.getMouseCapture()!=this)return false;
  if(!AeloFlycam::active()||!acceptsCameraInput()){AeloFlycam::setMouseLook(false);return true;}
  const S32 dx=gViewerWindow->getCurrentMouseDX(),dy=gViewerWindow->getCurrentMouseDY();
  gViewerWindow->getWindow()->setMouseClipping(true);
  if(dx||dy){AeloPhoto::pause();AeloFlycam::look(F32(dx),F32(dy));gViewerWindow->moveCursorToCenter();}
  gViewerWindow->hideCursor();return true;
 }
 void onMouseCaptureLost() override {
  if(gViewerWindow){gViewerWindow->getWindow()->setMouseClipping(false);gViewerWindow->getWindow()->releaseMouse();if(!beforeCursorHidden)gViewerWindow->showCursor();}
 }
 bool handleMouseDown(S32,S32,MASK) override {return true;}
 bool handleRightMouseDown(S32,S32,MASK) override {return true;}
 bool handleMouseUp(S32,S32,MASK) override {return true;}
 bool handleRightMouseUp(S32,S32,MASK) override {return true;}
 // Photo Studio moves in on its subject; the fly cam changes how fast it flies.
 bool handleScrollWheel(S32,S32,S32 clicks) override {if(AeloPhoto::cameraMode())AeloFlycam::orbit(0.f,0.f,F32(clicks)*.08f);else AeloFlycamControl::faster(-clicks);return true;}
};
FreeLook* worldLook=nullptr;
}
bool AeloFlycam::navigating(){return running&&navigation;}
bool AeloFlycam::controlsCamera(){
 return running&&(!AeloPhoto::cameraMode()||navigation||AeloPhoto::playing()||AeloPhoto::followingTarget());
}
void AeloFlycam::setNavigation(bool enabled){
 const bool wasControlling=controlsCamera();
 if(enabled&&running&&!wasControlling)fov=LLViewerCamera::instance().getView();
 navigation=running&&enabled;axes.clear();velocity.clear();turn=tilt=0.f;inputUntil=0.;targetYaw=yaw;targetPitch=pitch;targetRoll=roll;
 if(!navigation){setMouseLook(false);if(wasControlling&&AeloPhoto::cameraMode())publishNative();}
}
bool AeloFlycam::mouseLooking(){return running&&worldLook&&gFocusMgr.getMouseCapture()==worldLook;}
void AeloFlycam::setMouseLook(bool enabled){
 if(!enabled){
  if(worldLook&&gFocusMgr.getMouseCapture()==worldLook){gFocusMgr.setMouseCapture(nullptr);if(gViewerWindow&&!beforeCursorHidden)gViewerWindow->showCursor();}
  return;
 }
 if(mouseLooking()||!navigating()||!gViewerWindow||!acceptsCameraInput())return;
 if(gFocusMgr.getMouseCapture())return;
 if(!worldLook){LLPanel::Params p;p.name="aelo_free_mouse_look";p.rect=LLRect(0,0,0,0);worldLook=new FreeLook(p);}
 beforeCursorHidden=gViewerWindow->getWindow()->isCursorHidden();gFocusMgr.setKeyboardFocus(nullptr);gFocusMgr.setMouseCapture(worldLook);
 gViewerWindow->getWindow()->captureMouse();gViewerWindow->getWindow()->setMouseClipping(true);
 gViewerWindow->moveCursorToCenter();gViewerWindow->hideCursor();
}
bool AeloFlycam::toggleMouseLook(){if(!navigating()||!acceptsCameraInput())return false;setMouseLook(!mouseLooking());return true;}
bool AeloFlycam::handlesKey(KEY key,MASK mask){
 if(!navigating() || !acceptsCameraInput() || (mask & (MASK_CONTROL|MASK_ALT)))return false;
 return key=='W'||key=='A'||key=='S'||key=='D'||key=='Q'||key=='E'||key=='R'||key=='F'||key=='C'||key=='Z'||key=='X'||key=='H'||key==' '||
     key==KEY_LEFT||key==KEY_RIGHT||key==KEY_UP||key==KEY_DOWN||key==KEY_PAGE_UP||key==KEY_PAGE_DOWN;
}
bool AeloFlycam::beginWorldLook(S32,S32,MASK mask){
 if(!navigating()||mask!=MASK_NONE||!acceptsCameraInput())return false;
 setMouseLook(true);return mouseLooking();
}
bool AeloFlycam::active(){return running;}
bool AeloFlycam::start(bool navigate, bool preserveAvatar){
 if(running){setNavigation(navigate);if(navigate)setMouseLook(true);return true;}
 if(!gAgent.getRegion() || !isAgentAvatarValid() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
    gAgentCamera.cameraCustomizeAvatar() || LLViewerJoystick::instance().getOverrideCamera())return false;
 positionGlobal=gAgentCamera.getCameraPositionGlobal();
 const F64 nativeFocus=(gAgentCamera.getFocusGlobal()-positionGlobal).length();
 if(std::isfinite(nativeFocus))focusDistance=llclamp(F32(nativeFocus),.1f,256.f);
 const LLVector3 direction=LLViewerCamera::getInstance()->getAtAxis();
 yaw=std::atan2(direction.mV[1],direction.mV[0]);pitch=AeloFlycamPolicy::pitch(std::asin(llclamp(direction.mV[2],-1.f,1.f)));
 targetYaw=yaw;targetPitch=pitch;roll=targetRoll=gAgentCamera.getAurexaRoll()*DEG_TO_RAD;fov=LLViewerCamera::getInstance()->getView();
 if(navigate||!preserveAvatar){
  if(!preserveAvatar || gAgentCamera.getCameraMode()!=CAMERA_MODE_THIRD_PERSON)
   gAgentCamera.changeCameraToThirdPerson(false,!preserveAvatar);
  gAgentCamera.stopAurexaTracking();gAgentCamera.setFocusOnAvatar(false,false);
 }else if(gAgentCamera.cameraMouselook()){
  gAgentCamera.changeCameraToThirdPerson(false,false);
 }
 studioLens=0.f;
 gAgent.stopAutoPilot(preserveAvatar);gAgentCamera.clearGeneralKeys();
 velocity.clear();axes.clear();turn=tilt=0.f;region=gAgent.getRegion()->getRegionID();running=true;setNavigation(navigate);if(navigate)setMouseLook(true);
 AeloFlycamBar::wake();
 return true;
}
void AeloFlycam::stop(bool resetView){
 if(!running)return;
 focusPeople(false,0.f);
 setMouseLook(false);
 AeloPhoto::stop();running=navigation=false;studioLens=0.f;axes.clear();velocity.clear();turn=tilt=0.f;
 gAgentCamera.clearGeneralKeys();
 if(resetView){gAgentCamera.changeCameraToThirdPerson(false);gAgentCamera.setFocusOnAvatar(true,true);}
}
void AeloFlycam::input(F32 forward,F32 left,F32 up,F32 yawInput,F32 pitchInput){axes.setVec(forward,left,up);turn=yawInput;tilt=pitchInput;inputUntil=LLFrameTimer::getElapsedSeconds()+.15;}
void AeloFlycam::look(F32 dx,F32 dy){
 // The look speed you set is for the mouse as well as for a controller.
 const F32 rate=.004f*llclamp(gSavedSettings.getF32("AeloFlycamTurnSpeed"),.1f,4.f)/1.2f;
 targetYaw-=dx*rate;targetPitch=AeloFlycamPolicy::pitch(targetPitch+dy*rate*(gSavedSettings.getBOOL("AeloFlycamInvertY")?-1.f:1.f));
}
void AeloFlycamControl::faster(S32 steps){
 if(!steps)return;
 gSavedSettings.setF32("AeloFlycamSpeed",AeloFlycamPolicy::speedStep(gSavedSettings.getF32("AeloFlycamSpeed"),steps));AeloFlycamBar::touch();
}
void AeloFlycamControl::level(){targetRoll=0.f;AeloFlycamBar::touch();}
bool AeloFlycamControl::tilted(){return running&&std::abs(std::remainder(targetRoll,F_TWO_PI))>.02f;}
bool AeloFlycamControl::atEdge(){return running&&LLFrameTimer::getElapsedSeconds()-edgeAt<1.5;}
S32 AeloFlycamControl::controller(){
 // While flying the camera reads the pad itself; the setup card may ask before that.
 if(!AeloFlycam::navigating())controllerKind=padFrame().found?1:LLViewerJoystick::instance().isJoystickInitialized()?2:0;
 return controllerKind;
}
std::string AeloFlycamControl::refusal(){
 if(gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE)return "Wait for the teleport to finish, then start the fly cam.";
 if(gAgentCamera.cameraCustomizeAvatar())return "Finish changing your look first, then start the fly cam.";
 if(LLViewerJoystick::instance().getOverrideCamera())return "Turn off Joystick Flycam first.";
 return "The fly cam is not ready yet. Try again in a moment.";
}
void AeloFlycam::orbit(F32 yawDelta,F32 pitchDelta,F32 zoom){
 if(!running&&!start(false))return;
 const LLVector3 before(std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch));
 const LLVector3d pivot=positionGlobal+LLVector3d(before)*focusDistance;
 yaw=targetYaw=yaw+yawDelta;pitch=targetPitch=AeloFlycamPolicy::pitch(pitch+pitchDelta);
 focusDistance=llclamp(focusDistance*std::exp(llclamp(zoom,-1.f,1.f)),.15f,128.f);
 const LLVector3 after(std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch));
 positionGlobal=pivot-LLVector3d(after)*focusDistance;velocity.clear();axes.clear();turn=tilt=0.f;publishNative();
}
namespace {void publishNative(){if(!AeloPhoto::cameraMode()||navigation)return;const LLVector3 forward(std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch));gAgentCamera.setFocusOnAvatar(false,false);gAgentCamera.setCameraPosAndFocusGlobal(positionGlobal,positionGlobal+LLVector3d(forward)*focusDistance,LLUUID::null);gAgentCamera.setAurexaRoll(roll*RAD_TO_DEG);}}
F32 AeloFlycam::fieldOfView(F32 defaultFov,F32 nativeZoom){
 if(controlsCamera())return fov;
 return (running&&studioLens>0.f?studioLens:defaultFov)/nativeZoom;
}
F32 AeloFlycam::focalDistance(){return focusDistance;}
AeloFlycam::CameraFrame AeloFlycam::sampleFrame(){
 CameraFrame out;out.position=running?positionGlobal:gAgentCamera.getCameraPositionGlobal();
 const auto direction=LLViewerCamera::instance().getAtAxis();
 out.yaw=running?yaw:std::atan2(direction.mV[1],direction.mV[0]);
 out.pitch=running?pitch:std::asin(llclamp(direction.mV[2],-1.f,1.f));
 out.roll=running?roll:gAgentCamera.getAurexaRoll()*DEG_TO_RAD;
 out.fov=running?fieldOfView(LLViewerCamera::instance().getDefaultFOV(),1.f):LLViewerCamera::instance().getView();
 out.focusDistance=running?focusDistance:llclamp(F32((gAgentCamera.getFocusGlobal()-out.position).length()),.1f,256.f);return out;
}
bool AeloFlycam::applyFrame(const CameraFrame& frame){
 if(!running||!gAgent.getRegion()||region!=gAgent.getRegion()->getRegionID()||
    gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE||LLViewerJoystick::instance().getOverrideCamera()||
    !frame.position.isFinite()||(frame.position-gAgent.getPositionGlobal()).length()>256.)return false;
 for(F32 value:{frame.yaw,frame.pitch,frame.roll,frame.fov,frame.focusDistance})if(!std::isfinite(value))return false;
 if(std::abs(frame.pitch)>1.5f||frame.fov<.1f||frame.fov>2.5f||frame.focusDistance<.1f||frame.focusDistance>256.f)return false;
 positionGlobal=frame.position;velocity.clear();axes.clear();turn=tilt=0.f;
 yaw=targetYaw=frame.yaw;pitch=targetPitch=frame.pitch;roll=targetRoll=frame.roll;fov=frame.fov;focusDistance=frame.focusDistance;
 publishNative();return true;
}
LLSD AeloFlycam::capture(){
 LLSD s;s["region"]=gAgent.getRegion()?gAgent.getRegion()->getRegionID():LLUUID::null;
 s["position"]=ll_sd_from_vector3d(running?positionGlobal:gAgentCamera.getCameraPositionGlobal());
 const auto direction=LLViewerCamera::getInstance()->getAtAxis();
 s["yaw"]=running?yaw:std::atan2(direction.mV[1],direction.mV[0]);
 s["pitch"]=running?pitch:std::asin(llclamp(direction.mV[2],-1.f,1.f));
 s["roll"]=running?roll:gAgentCamera.getAurexaRoll()*DEG_TO_RAD;
 const auto& camera=LLViewerCamera::instance();
 const F32 lens=running?fieldOfView(camera.getDefaultFOV(),1.f):camera.getView();
 s["fov"]=lens;s["focus_distance"]=running?focusDistance:llclamp(F32((gAgentCamera.getFocusGlobal()-gAgentCamera.getCameraPositionGlobal()).length()),.1f,256.f);return s;
}
bool AeloFlycam::restore(const LLSD& s){
 if(!gAgent.getRegion() || s["region"].asUUID()!=gAgent.getRegion()->getRegionID() || !s["position"].isArray() || s["position"].size()!=3)return false;
 const LLVector3d pos=ll_vector3d_from_sd(s["position"]);
 if(!pos.isFinite() || (pos-gAgent.getPositionGlobal()).length()>256.)return false;
 for(const char* key:{"yaw","pitch","roll","fov"})if(!s[key].isReal() || !std::isfinite(s[key].asReal()))return false;
 if(s["fov"].asReal()<.1 || s["fov"].asReal()>2.5 || std::abs(s["pitch"].asReal())>1.5)return false;
 if(!running && !start(false))return false;
 positionGlobal=pos;velocity.clear();axes.clear();turn=tilt=0.f;
 yaw=targetYaw=F32(std::remainder(s["yaw"].asReal(),F_TWO_PI));pitch=targetPitch=F32(s["pitch"].asReal());
 roll=targetRoll=F32(std::remainder(s["roll"].asReal(),F_TWO_PI));fov=F32(s["fov"].asReal());
 if(AeloPhoto::cameraMode())studioLens=fov;
 if(s.has("focus_distance") && std::isfinite(s["focus_distance"].asReal()))focusDistance=llclamp(F32(s["focus_distance"].asReal()),.1f,256.f);publishNative();return true;
}
void AeloFlycam::update(LLVector3& position,LLVector3& focus,LLVector3& up){
 if(!running)return;
 const bool studio=AeloPhoto::cameraMode();
 if(!gAgent.getRegion() || gAgent.getRegion()->getRegionID()!=region || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
    gAgentCamera.cameraMouselook() || gAgentCamera.cameraCustomizeAvatar() || LLViewerJoystick::instance().getOverrideCamera()){
  stop(!studio);return;
 }
 if(!controlsCamera()){
  positionGlobal=gAgent.getPosGlobalFromAgent(position);LLVector3 direction=focus-position;focusDistance=llclamp(direction.normalize(),.1f,256.f);yaw=targetYaw=std::atan2(direction.mV[1],direction.mV[0]);pitch=targetPitch=AeloFlycamPolicy::pitch(std::asin(llclamp(direction.mV[2],-1.f,1.f)));roll=targetRoll=gAgentCamera.getAurexaRoll()*DEG_TO_RAD;return;
 }
 if(!gFocusMgr.getAppHasFocus()){setMouseLook(false);axes.clear();velocity.clear();turn=tilt=0.f;targetYaw=yaw;targetPitch=pitch;targetRoll=roll;AeloPhoto::pause();}
 else if(LLFrameTimer::getElapsedSeconds()>inputUntil){axes.clear();turn=tilt=0.f;}
 F32 rollInput=0.f;LLVector3 frameAxes=axes;F32 frameTurn=turn,frameTilt=tilt;
 // With the interface hidden (Photo Studio's clean view, or the viewer's hide-UI)
 // the camera is all that is left to drive: moving, looking and rolling turn on
 // by themselves, and hand back when the interface shows again.
 {
  static bool autoNavigation=false;
  const bool hidden=(gViewerWindow&&!gViewerWindow->getUIVisibility())||AeloPhoto::cleanView();
  if(hidden&&!navigation){navigation=true;autoNavigation=true;targetYaw=yaw;targetPitch=pitch;targetRoll=roll;}
  else if(!hidden&&autoNavigation){autoNavigation=false;setNavigation(false);}
  else if(!navigation)autoNavigation=false;
 }
 // Global camera input: independent of any window, so it works with the whole interface hidden.
 const std::string device=gSavedSettings.getString("AeloFlycamInputDevice");
 const auto sources=AeloFlycamPolicy::inputSources(navigating(),acceptsCameraInput(),device);
 const bool accept=sources.keyboard||sources.controller;
 bool fast=false;
 if(sources.keyboard && gKeyboard && !(gKeyboard->currentMask(true)&(MASK_CONTROL|MASK_ALT))){
  auto down=[](KEY key){return gKeyboard->getKeyDown(key)?1.f:0.f;};
  // Up and down the way Second Life flies (E and C), the way games do (Space and Q), and the way it was (R and F).
  const F32 rise=llmin(1.f,down('E')+down(' ')+down('R')+down(KEY_PAGE_UP)),sink=llmin(1.f,down('C')+down('Q')+down('F')+down(KEY_PAGE_DOWN));
  frameAxes+=LLVector3(down('W')-down('S'),down('A')-down('D'),rise-sink);
  // Tilting sits away from the moving keys, and both keys together bring the horizon back.
  if(down('Z')>0.f&&down('X')>0.f)targetRoll=0.f;else rollInput+=down('Z')-down('X');
  frameTurn+=down(KEY_LEFT)-down(KEY_RIGHT);frameTilt+=down(KEY_UP)-down(KEY_DOWN);
  fast=(gKeyboard->currentMask(true)&MASK_SHIFT)!=0;
  static bool guideKey=false;const bool guideNow=down('H')>0.f&&!studio;
  if(guideNow&&!guideKey)AeloFlycamBar::keys();
  guideKey=guideNow;
 }
 if(sources.controller){
  auto& joystick=LLViewerJoystick::instance();
  const PadFrame& pad=padFrame();
  if(pad.found){
   controllerKind=1;
   // Every stick has its own strength and rest zone, every button and trigger its own job (Controller settings).
   const AeloPad::Config& set=AeloFlycamPad::config();const AeloPad::Mode& fly=set.fly;
   const F32 padDt=AeloFlycamPolicy::step(LLFrameTimer::getFrameDeltaTimeF32());
   static F32 padHand[5]={};
   auto stick=[&](int slot,F32 raw,AeloPad::Axis axis){return padHand[slot]=AeloPad::feathered(padHand[slot],AeloPad::shaped(raw,fly.rest[axis],fly.scale[axis]),padDt,fly.feather);};
   frameAxes+=LLVector3(stick(0,pad.axes[1],AeloPad::Forward),-stick(1,pad.axes[0],AeloPad::Sideways),stick(2,AeloPad::lift(set,true,pad.axes),AeloPad::Lift));
   frameTurn-=stick(3,pad.axes[2],AeloPad::Yaw);
   frameTilt+=stick(4,pad.axes[3],AeloPad::Pitch)*(gSavedSettings.getBOOL("AeloFlycamInvertY")?-1.f:1.f);
   if(AeloPad::hit(set,AeloPad::Mouselook,pad.fresh))toggleMouseLook();
   // Tilting: let go and the horizon comes back, unless you would rather it stayed.
   static bool padTipped=false;
   const F32 tip=AeloPad::pulled(set,AeloPad::RollLeft,pad.down,pad.axes)-AeloPad::pulled(set,AeloPad::RollRight,pad.down,pad.axes);
   if(tip!=0.f){rollInput+=tip*fly.scale[AeloPad::Roll];padTipped=true;}
   else if(padTipped){padTipped=false;if(gSavedSettings.getBOOL("AeloPadAutoLevel"))targetRoll=0.f;}
   if(AeloPad::hit(set,AeloPad::RollDefault,pad.fresh))targetRoll=0.f;
   // The lens.
   const F32 closer=AeloPad::pulled(set,AeloPad::ZoomIn,pad.down,pad.axes)-AeloPad::pulled(set,AeloPad::ZoomOut,pad.down,pad.axes);
   const LLViewerCamera& lens=LLViewerCamera::instance();
   if(AeloPad::hit(set,AeloPad::ZoomDefault,pad.fresh))fov=lens.getDefaultFOV();
   else if(closer!=0.f)fov=llclamp(fov*std::exp(-closer*fly.scale[AeloPad::Zoom]*.9f*padDt),lens.getMinView(),lens.getMaxView());
  }else if(joystick.isJoystickInitialized()){
   controllerKind=2;
   if(AeloFlycamPolicy::legacyJoystick(device)){
    joystick.updateStatus();
    auto axis=[&](const char* key){const S32 index=gSavedSettings.getS32(key);return index<0||index>5?0.f:AeloFlycamPolicy::axis(joystick.getJoystickAxis(U32(index)),gSavedSettings.getF32("AeloFlycamDeadZone"));};
    frameAxes+=LLVector3(-axis("AeloFlycamAxisForward"),-axis("AeloFlycamAxisStrafe"),-axis("AeloFlycamAxisLift"));
    frameTurn-=axis("AeloFlycamAxisYaw");frameTilt+=axis("AeloFlycamAxisPitch")*(gSavedSettings.getBOOL("AeloFlycamInvertY")?1.f:-1.f);rollInput+=axis("AeloFlycamAxisRoll");
   }
  }else controllerKind=0;
 }
 if(!accept){setMouseLook(false);frameAxes.clear();velocity.clear();frameTurn=frameTilt=rollInput=0.f;}
 if(AeloPhoto::playing()&&(frameAxes.lengthSquared()>.0001f||std::abs(frameTurn)+std::abs(frameTilt)+std::abs(rollInput)>.001f))AeloPhoto::pause();
 if(AeloPhoto::playing()){AeloPhoto::tick();frameAxes.clear();frameTurn=frameTilt=rollInput=0.f;}
 const F32 dt=AeloFlycamPolicy::step(LLFrameTimer::getFrameDeltaTimeF32());
 // Flying, not Photo Studio: that has focus tools of its own.
 focusPeople(navigation&&!studio,dt);
 const F32 rate=llclamp(gSavedSettings.getF32("AeloFlycamTurnSpeed"),.1f,4.f);
 targetYaw+=frameTurn*rate*dt;targetPitch=AeloFlycamPolicy::pitch(targetPitch+frameTilt*rate*dt);targetRoll+=rollInput*rate*dt;
 LLVector3d photoTarget;
 if(AeloPhoto::focusTarget(photoTarget)){
  const auto delta=photoTarget-positionGlobal;const F64 distance=delta.length();
  if(distance>.1){focusDistance=llclamp(F32(distance),.1f,256.f);if(AeloPhoto::followingTarget()){targetYaw=F32(std::atan2(delta.mdV[1],delta.mdV[0]));targetPitch=AeloFlycamPolicy::pitch(F32(std::asin(llclamp(delta.mdV[2]/distance,-1.,1.))));}}
 }
 // Photo mode's camera follow goes on while the fly camera is in charge (the interface hidden, or flying).
 AeloCameraFollow::carry(positionGlobal,yaw,targetYaw,targetPitch,focusDistance);targetPitch=AeloFlycamPolicy::pitch(targetPitch);
 const F32 lookBlend=AeloFlycamPolicy::blend(dt,llclamp(gSavedSettings.getF32("AeloFlycamLookSmooth"),0.f,1.f));
 yaw=AeloFlycamPolicy::angle(yaw,targetYaw,lookBlend);pitch=lerp(pitch,targetPitch,lookBlend);roll=AeloFlycamPolicy::angle(roll,targetRoll,lookBlend);
 const LLVector3 forward(std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch));
 const LLVector3 left(-std::sin(yaw),std::cos(yaw),0.f);
 LLVector3 wish=forward*frameAxes.mV[0]+left*frameAxes.mV[1]+LLVector3::z_axis*frameAxes.mV[2];
 if(wish.lengthSquared()>1.f)wish.normalize();
 wish*=llclamp(gSavedSettings.getF32("AeloFlycamSpeed"),AeloFlycamPolicy::kSlowest,AeloFlycamPolicy::kFastest)*(fast?AeloFlycamPolicy::kBoost:1.f);
 velocity=lerp(velocity,wish,AeloFlycamPolicy::blend(dt,llclamp(gSavedSettings.getF32(wish.lengthSquared()<.00001f?"AeloFlycamBrake":"AeloFlycamSmooth"),0.f,1.f)));
 positionGlobal+=LLVector3d(velocity*dt);
 // Keep the camera within a useful local streaming radius. Never teleport the avatar.
 LLVector3d offset=positionGlobal-gAgent.getPositionGlobal();
 if(offset.lengthSquared()>256.0*256.0){offset.normalize();positionGlobal=gAgent.getPositionGlobal()+offset*256.0;velocity.clear();edgeAt=LLFrameTimer::getElapsedSeconds();}
 position=gAgent.getPosAgentFromGlobal(positionGlobal);focus=position+forward*focusDistance;up=LLVector3::z_axis;up.rotVec(roll,forward);
 gAgentCamera.clearGeneralKeys();
}
// The window is only the setup card. Flying never needs it: one key starts and stops it from anywhere.
F32 AeloFlycamFocus::aperture(F32 yours){
 if(!lensForced&&lensOpen<=0.f)return yours;
 static LLCachedControl<F32> strength(gSavedSettings,"AeloFlycamFocusBlur",.7f);
 return AeloFlycamFocus::opened(yours,!lensForced,lensOpen,strength);
}
bool AeloFlycamPad::state(F32 axes[6],unsigned& buttons){
 const PadFrame& pad=padFrame();
 for(int i=0;i<6;++i)axes[i]=pad.axes[i];
 buttons=pad.down;
 return pad.found;
}
// The pad away from the fly cam: it starts and leaves the fly cam, and it walks, turns, jumps and flies your avatar.
void AeloFlycamPad::tick(){
 static LLCachedControl<std::string> device(gSavedSettings,"AeloFlycamInputDevice",std::string("auto"));
 static LLCachedControl<bool> walks(gSavedSettings,"AeloPadAvatar",true);
 static LLCachedControl<bool> upsideDown(gSavedSettings,"AeloFlycamInvertY",false);
 static F32 turning=0.f,nodding=0.f;
 if(device()=="keyboard"||!gFocusMgr.getAppHasFocus()){turning=nodding=0.f;return;}
 // The base viewer reads this pad and Aelo plays it there (llaelopadgame.cpp): one press is never two.
 if(AeloPadGame::owns()){turning=nodding=0.f;return;}
 const PadFrame& pad=padFrame();
 if(!pad.found){turning=nodding=0.f;return;}
 const AeloPad::Config& set=AeloFlycamPad::config();
 if(AeloPad::hit(set,AeloPad::ToggleFlycam,pad.fresh)){turning=nodding=0.f;AeloFlycamBar::toggle();return;}
 if(running||!walks||!isAgentAvatarValid()||gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE||
    gAgentCamera.cameraCustomizeAvatar()||LLViewerJoystick::instance().getOverrideCamera()){turning=nodding=0.f;return;}
 const AeloPad::Mode& walk=set.avatar;
 auto stick=[&](F32 raw,AeloPad::Axis axis){return AeloPad::shaped(raw,walk.rest[axis],walk.scale[axis]);};
 const F32 dt=AeloFlycamPolicy::step(LLFrameTimer::getFrameDeltaTimeF32());
 const F32 ahead=stick(pad.axes[1],AeloPad::Forward),aside=stick(pad.axes[0],AeloPad::Sideways),lift=stick(AeloPad::lift(set,false,pad.axes),AeloPad::Lift);
 if(ahead!=0.f)gAgent.moveAt(ahead>0.f?1:-1);
 if(aside!=0.f)gAgent.moveLeft(aside>0.f?-1:1);
 if(AeloPad::held(set,AeloPad::Jump,pad.down)||lift>0.f)gAgent.moveUp(1);
 else if(AeloPad::held(set,AeloPad::Crouch,pad.down)||lift<0.f)gAgent.moveUp(-1);
 turning=AeloPad::feathered(turning,stick(pad.axes[2],AeloPad::Yaw),dt,walk.feather);
 nodding=AeloPad::feathered(nodding,stick(pad.axes[3],AeloPad::Pitch),dt,walk.feather);
 if(std::abs(turning)>.01f)gAgent.moveYaw(-turning);
 if(std::abs(nodding)>.01f){
  // Stick up looks up: in mouselook your eyes rise, otherwise the camera swings down behind you.
  const F32 angle=nodding*dt*1.2f*(upsideDown?-1.f:1.f);
  if(gAgentCamera.cameraMouselook())gAgent.pitch(-angle);else gAgentCamera.cameraOrbitOver(-angle);
 }
 if(AeloPad::hit(set,AeloPad::ToggleFly,pad.fresh))LLAgent::toggleFlying();
 if(AeloPad::hit(set,AeloPad::ToggleRun,pad.fresh)){
  if(gAgent.getAlwaysRun()){gAgent.clearAlwaysRun();gAgent.clearRunning();}else{gAgent.setAlwaysRun();gAgent.setRunning();}
  gAgent.sendWalkRun(gAgent.getAlwaysRun());
 }
 if(AeloPad::hit(set,AeloPad::Mouselook,pad.fresh)){
  if(gAgentCamera.cameraMouselook())gAgentCamera.changeCameraToDefault();else gAgentCamera.changeCameraToMouselook();
 }
}
bool LLFloaterAeloFlycam::postBuild(){
 if(auto* card=AeloFlycamBar::setup()){card->setName("setup");addChild(card);}
 return true;
}
void LLFloaterAeloFlycam::draw(){
 mWasActive=AeloFlycam::active();
 if(auto* card=findChildView("setup",false)){
  // The card says how tall it is; the window follows it and keeps its top where you put it.
  const S32 header=getHeaderHeight(),want=AeloFlycamBar::setupHeight()+header;
  if(want>header&&(getRect().getHeight()!=want||getRect().getWidth()!=360)){LLRect box=getRect();box.mBottom=box.mTop-want;box.mRight=box.mLeft+360;setShape(box);}
  const LLRect inner(0,getRect().getHeight()-header,getRect().getWidth(),0);
  if(card->getRect()!=inner)card->setShape(inner);
 }
 LLFloater::draw();
}
bool LLFloaterAeloFlycam::handleKeyHere(KEY key,MASK mask){
 if(AeloFlycam::navigating() && key==KEY_ESCAPE){AeloFlycam::stop();return true;}
 if(AeloFlycam::navigating() && key==KEY_TAB && mask==MASK_NONE)return AeloFlycam::toggleMouseLook();
 if(AeloFlycam::handlesKey(key,mask))return true;
 return LLFloater::handleKeyHere(key,mask);
}
// Closing the card leaves you flying: the bar on screen and the key are still there.
void LLFloaterAeloFlycam::onClose(bool quitting){LLFloater::onClose(quitting);}
