/** Aelo local keyboard/mouse flycam. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloflycam.h"
#include "llaeloflycampolicy.h"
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
#include <cmath>
#include <cstring>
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
std::string controllerStatus="Controller disabled.";
struct GamepadInput { F32 forward=0.f,left=0.f,up=0.f,yaw=0.f,pitch=0.f,roll=0.f;bool toggleLook=false; };
bool readGamepad(GamepadInput& out){
 out=GamepadInput();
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
 const auto& pad=state.Gamepad;static WORD previousButtons=0;out.toggleLook=(pad.wButtons&XINPUT_GAMEPAD_BACK)&&!(previousButtons&XINPUT_GAMEPAD_BACK);previousButtons=pad.wButtons;
 const F32 dead=gSavedSettings.getF32("AeloFlycamDeadZone");
 auto stick=[dead](SHORT value){return AeloFlycamPolicy::axis(F32(value)/(value<0?32768.f:32767.f),dead);};
 out.forward=stick(pad.sThumbLY);out.left=-stick(pad.sThumbLX);
 out.yaw=-stick(pad.sThumbRX);out.pitch=stick(pad.sThumbRY)*(gSavedSettings.getBOOL("AeloFlycamInvertY")?-1.f:1.f);
 out.up=AeloFlycamPolicy::axis(F32(pad.bRightTrigger)/255.f,.12f)-AeloFlycamPolicy::axis(F32(pad.bLeftTrigger)/255.f,.12f);
 out.roll=((pad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER)?1.f:0.f)-((pad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER)?1.f:0.f);
 return true;
#else
 return false;
#endif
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
 bool handleScrollWheel(S32,S32,S32 clicks) override {AeloFlycam::orbit(0.f,0.f,F32(clicks)*.08f);return true;}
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
 return key=='W'||key=='A'||key=='S'||key=='D'||key=='Q'||key=='E'||key=='R'||key=='F'||key==KEY_LEFT||key==KEY_RIGHT||key==KEY_UP||key==KEY_DOWN;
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
 return true;
}
void AeloFlycam::stop(bool resetView){
 if(!running)return;
 setMouseLook(false);
 AeloPhoto::stop();running=navigation=false;studioLens=0.f;axes.clear();velocity.clear();turn=tilt=0.f;
 gAgentCamera.clearGeneralKeys();
 if(resetView){gAgentCamera.changeCameraToThirdPerson(false);gAgentCamera.setFocusOnAvatar(true,true);}
}
void AeloFlycam::input(F32 forward,F32 left,F32 up,F32 yawInput,F32 pitchInput){axes.setVec(forward,left,up);turn=yawInput;tilt=pitchInput;inputUntil=LLFrameTimer::getElapsedSeconds()+.15;}
void AeloFlycam::look(F32 dx,F32 dy){targetYaw-=dx*.004f;targetPitch=AeloFlycamPolicy::pitch(targetPitch+dy*.004f*(gSavedSettings.getBOOL("AeloFlycamInvertY")?-1.f:1.f));}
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
 // Global camera input: independent of the floater draw/focus cycle.
 const auto sources=AeloFlycamPolicy::inputSources(navigating(),acceptsCameraInput(),gSavedSettings.getString("AeloFlycamInputDevice"));
 const bool accept=sources.keyboard||sources.controller,controller=sources.controller;
 static bool lastController=false;if(controller!=lastController){velocity.clear();axes.clear();frameAxes.clear();frameTurn=frameTilt=0.f;targetYaw=yaw;targetPitch=pitch;targetRoll=roll;lastController=controller;}
 if(sources.keyboard && gKeyboard && !(gKeyboard->currentMask(true)&(MASK_CONTROL|MASK_ALT))){
  auto down=[](KEY key){return gKeyboard->getKeyDown(key)?1.f:0.f;};
  frameAxes+=LLVector3(down('W')-down('S'),down('A')-down('D'),down('R')-down('F'));
  rollInput+=down('Q')-down('E');
  frameTurn+=down(KEY_LEFT)-down(KEY_RIGHT);frameTilt+=down(KEY_UP)-down(KEY_DOWN);
 }
 auto& joystick=LLViewerJoystick::instance();
 if(accept&&controller){
  GamepadInput pad;
  if(readGamepad(pad)){
   controllerStatus="Controller connected. Back toggles the free-look cursor.";if(pad.toggleLook&&accept)toggleMouseLook();
   if(accept){frameAxes+=LLVector3(pad.forward,pad.left,pad.up);frameTurn+=pad.yaw;frameTilt+=pad.pitch;rollInput+=pad.roll;}
  }else if(joystick.isJoystickInitialized()){
   controllerStatus="Joystick connected: "+joystick.getDescription();
   if(accept){
    joystick.updateStatus();
    auto axis=[&](const char* key){const S32 index=gSavedSettings.getS32(key);return index<0||index>5?0.f:AeloFlycamPolicy::axis(joystick.getJoystickAxis(U32(index)),gSavedSettings.getF32("AeloFlycamDeadZone"));};
    frameAxes+=LLVector3(-axis("AeloFlycamAxisForward"),-axis("AeloFlycamAxisStrafe"),-axis("AeloFlycamAxisLift"));
    frameTurn-=axis("AeloFlycamAxisYaw");frameTilt+=axis("AeloFlycamAxisPitch")*(gSavedSettings.getBOOL("AeloFlycamInvertY")?1.f:-1.f);rollInput+=axis("AeloFlycamAxisRoll");
   }
  }else controllerStatus="No supported controller detected. Connect an Xbox-compatible pad on Windows, or configure a joystick.";
 }else controllerStatus=controller?"Controller input paused until you enable free camera.":"Keyboard / mouse only. Connected controllers are ignored.";
 if(!accept){setMouseLook(false);frameAxes.clear();velocity.clear();frameTurn=frameTilt=rollInput=0.f;}
 if(AeloPhoto::playing()&&(frameAxes.lengthSquared()>.0001f||std::abs(frameTurn)+std::abs(frameTilt)+std::abs(rollInput)>.001f))AeloPhoto::pause();
 if(AeloPhoto::playing()){AeloPhoto::tick();frameAxes.clear();frameTurn=frameTilt=rollInput=0.f;}
 const F32 dt=AeloFlycamPolicy::step(LLFrameTimer::getFrameDeltaTimeF32());
 const F32 rate=llclamp(gSavedSettings.getF32("AeloFlycamTurnSpeed"),.1f,4.f);
 targetYaw+=frameTurn*rate*dt;targetPitch=AeloFlycamPolicy::pitch(targetPitch+frameTilt*rate*dt);targetRoll+=rollInput*rate*dt;
 LLVector3d photoTarget;
 if(AeloPhoto::focusTarget(photoTarget)){
  const auto delta=photoTarget-positionGlobal;const F64 distance=delta.length();
  if(distance>.1){focusDistance=llclamp(F32(distance),.1f,256.f);if(AeloPhoto::followingTarget()){targetYaw=F32(std::atan2(delta.mdV[1],delta.mdV[0]));targetPitch=AeloFlycamPolicy::pitch(F32(std::asin(llclamp(delta.mdV[2]/distance,-1.,1.))));}}
 }
 const F32 lookBlend=AeloFlycamPolicy::blend(dt,llclamp(gSavedSettings.getF32("AeloFlycamLookSmooth"),0.f,1.f));
 yaw=AeloFlycamPolicy::angle(yaw,targetYaw,lookBlend);pitch=lerp(pitch,targetPitch,lookBlend);roll=AeloFlycamPolicy::angle(roll,targetRoll,lookBlend);
 const LLVector3 forward(std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch));
 const LLVector3 left(-std::sin(yaw),std::cos(yaw),0.f);
 LLVector3 wish=forward*frameAxes.mV[0]+left*frameAxes.mV[1]+LLVector3::z_axis*frameAxes.mV[2];
 if(wish.lengthSquared()>1.f)wish.normalize();
 wish*=llclamp(gSavedSettings.getF32("AeloFlycamSpeed"),.1f,30.f);
 velocity=lerp(velocity,wish,AeloFlycamPolicy::blend(dt,llclamp(gSavedSettings.getF32(wish.lengthSquared()<.00001f?"AeloFlycamBrake":"AeloFlycamSmooth"),0.f,1.f)));
 positionGlobal+=LLVector3d(velocity*dt);
 // Keep the camera within a useful local streaming radius. Never teleport the avatar.
 LLVector3d offset=positionGlobal-gAgent.getPositionGlobal();
 if(offset.lengthSquared()>256.0*256.0){offset.normalize();positionGlobal=gAgent.getPositionGlobal()+offset*256.0;velocity.clear();}
 position=gAgent.getPosAgentFromGlobal(positionGlobal);focus=position+forward*focusDistance;up=LLVector3::z_axis;up.rotVec(roll,forward);
 gAgentCamera.clearGeneralKeys();
}
bool LLFloaterAeloFlycam::postBuild(){
 getChild<LLButton>("studio")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aelo_photo_studio");});
 getChild<LLButton>("controller_setup")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("pref_joystick");});
 getChild<LLButton>("start")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  if(AeloFlycam::start())setFocus(true);
  else getChild<LLTextBox>("status")->setText(std::string("Exit native joystick flycam or appearance editing first; wait for teleport/login to finish."));
 });
 getChild<LLButton>("stop")->setClickedCallback([](LLUICtrl*,const LLSD&){AeloFlycam::stop();});
 return true;
}
void LLFloaterAeloFlycam::draw(){
 const bool on=AeloFlycam::active();
 if(mWasActive && !on)getChild<LLTextBox>("status")->setText(std::string("Flycam stopped. Normal avatar controls restored."));
 mWasActive=on;
 getChild<LLButton>("start")->setEnabled(!AeloFlycam::navigating());getChild<LLButton>("stop")->setEnabled(on);
 if(on)getChild<LLTextBox>("status")->setText(std::string(!AeloFlycam::navigating()?"Movement off. Start flycam to enable keyboard or controller input.":acceptsCameraInput()?"Flycam active. Tab releases or resumes the cursor. Esc exits.":"Camera input paused while typing or app unfocused."));
 getChild<LLTextBox>("controller_status")->setText(controllerStatus);
 LLFloater::draw();
}
bool LLFloaterAeloFlycam::handleKeyHere(KEY key,MASK mask){
 if(AeloFlycam::active() && key==KEY_ESCAPE){AeloFlycam::stop();return true;}
 if(AeloFlycam::active() && key==KEY_TAB && mask==MASK_NONE)return AeloFlycam::toggleMouseLook();
 if(AeloFlycam::active() && (key=='R'||key=='F'||key=='W'||key=='A'||key=='S'||key=='D'||key=='Q'||key=='E'||key==KEY_LEFT||key==KEY_RIGHT||key==KEY_UP||key==KEY_DOWN))return true;
 return LLFloater::handleKeyHere(key,mask);
}
void LLFloaterAeloFlycam::onClose(bool quitting){if(!AeloPhoto::cameraMode())AeloFlycam::stop();LLFloater::onClose(quitting);}
