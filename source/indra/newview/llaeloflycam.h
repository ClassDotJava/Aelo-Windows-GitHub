/** Aelo local flycam. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include "v3math.h"
#include "v3dmath.h"
namespace AeloFlycam {
struct CameraFrame {LLVector3d position;F32 yaw=0.f,pitch=0.f,roll=0.f,fov=1.f,focusDistance=4.f;};
CameraFrame sampleFrame();
bool applyFrame(const CameraFrame& frame);
bool active();
bool start(bool navigate=true, bool preserveAvatar=false);
bool navigating();void setNavigation(bool enabled);
bool controlsCamera();
bool handlesKey(KEY key, MASK mask);
bool beginWorldLook(S32 x, S32 y, MASK mask);
bool mouseLooking();void setMouseLook(bool enabled);bool toggleMouseLook();
void stop(bool resetView=true);
void input(F32 forward,F32 left,F32 up,F32 yaw,F32 pitch);
void look(F32 dx,F32 dy);
void orbit(F32 yaw,F32 pitch,F32 zoom=0.f);
LLSD capture();
bool restore(const LLSD& state);
F32 fieldOfView(F32 defaultFov, F32 nativeZoom);
F32 focalDistance();
void update(LLVector3& position,LLVector3& focus,LLVector3& up);
}
class LLFloaterAeloFlycam final : public LLFloater {
public:
 explicit LLFloaterAeloFlycam(const LLSD& key):LLFloater(key){}
 bool postBuild() override;
 void draw() override;
 void onClose(bool app_quitting) override;
 bool handleKeyHere(KEY key,MASK mask) override;
private:
 bool mWasActive=false;
};
