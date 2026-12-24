// SPDX-License-Identifier: LGPL-2.1-only
// THORN and MONO use the same two final, world-only camera and colour passes.
// This lens is entirely relative to the live view. It writes no preferences,
// moves no world-space camera position, and sends no camera updates.
namespace AeloThorn::Shot
{
namespace
{
struct Lens
{
    Frame frame;
    bool live = false;
    LLUUID session, region;
    LLVector3 anchor;
};
Lens lens;

bool available()
{
    return !gDisconnected && gAgent.getRegion() && gAgent.getSessionID().notNull() &&
        gAgent.getTeleportState()==LLAgent::TELEPORT_NONE && isAgentAvatarValid() &&
        gFocusMgr.getAppHasFocus() && gAgentCamera.cameraThirdPerson() &&
        !gAgentCamera.isAurexaTracking() && !gAgent.isCameraExternallyDriven() &&
        LLViewerJoystick::instance().getCameraNeedsUpdate() && !LLToolMgr::instance().inBuildMode() &&
        !AeloPhoto::cameraMode() && !AeloDollhouse::active() && !AeloFlycam::active() &&
        !AurexaRLV::blocked("setcam") && !AurexaRLV::blocked("setenv") &&
        AurexaGlass::premiumStyle()=="thorn";
}
}

void release()
{
    lens.live=false;
    lens.frame={};
}

bool engaged() {return lens.live;}

bool submit(const Frame& frame)
{
    if(!available() ||
       (lens.live && (lens.region!=gAgent.getRegion()->getRegionID() ||
                      lens.session!=gAgent.getSessionID() ||
                      (gAgent.getPositionAgent()-lens.anchor).lengthSquared()>.04f)) ||
       !std::isfinite(frame.zoom) || !std::isfinite(frame.exposure) ||
       !std::isfinite(frame.panX) || !std::isfinite(frame.panY))
    {
        release();
        return false;
    }
    if(!lens.live)
    {
        lens.anchor=gAgent.getPositionAgent();
        lens.region=gAgent.getRegion()->getRegionID();
        lens.session=gAgent.getSessionID();
        lens.live=true;
    }
    lens.frame=frame;
    return true;
}

void camera(const LLVector3& position,LLVector3& focus,const LLVector3& up,F32& fov)
{
    if(!lens.live || !submit(lens.frame))return;
    LLVector3 gaze=focus-position;
    const F32 distance=gaze.normalize();
    LLVector3 right=gaze%up;
    if(!(distance>.001f) || !(right.normalize()>.001f) || !gaze.isFinite() ||
       !right.isFinite() || !(fov>0.f && fov<F_PI))
    {
        release();
        return;
    }
    // Offset the projected framing in the camera's own axes. The normal
    // camera continues to compute the horizon, distance, roll and collision.
    const auto& view=LLViewerCamera::instance();
    const auto& f=lens.frame;
    fov=llclamp(2.f*std::atan(std::tan(fov*.5f)/llclamp(f.zoom,1.f,3.6f)),view.getMinView(),view.getMaxView());
    const LLVector3 rise=right%gaze;
    gaze-=(right*(f.panX*view.getAspect())+rise*f.panY)*(2.f*std::tan(fov*.5f));
    gaze.normalize();
    focus=position+gaze*distance;
}

bool grade(AeloMono::Glide::Grade& out)
{
    if(!lens.live || std::abs(lens.frame.exposure)<.01f)return false;
    out={1.f+llclamp(lens.frame.exposure,-38.f,58.f)*.01f,1.f,0.f,0.f,0.f,1.f};
    return true;
}
}
