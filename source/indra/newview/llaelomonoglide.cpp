// MONO Glide. The live camera remains the source of truth while composing.
// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelomonoglide.h"
#include "llaelothorncamera.h"

#include "llaeloappearance.h"
#include "llaelodollhouse.h"
#include "llaeloflycam.h"
#include "llaelohudpack.h"
#include "llaelophotostudio.h"
#include "llaurexaglass.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llapp.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llsd.h"
#include "lltoolmgr.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerjoystick.h"
#include "llviewerregion.h"
#include "llvoavatarself.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "llaelothorncamera.inc"

namespace AeloMono::Glide
{
namespace
{
enum Channel : int
{
    Lens, Exposure, Blur, Tone, Colour, Vignette, Pan,
    AimX, AimY, AimZ, Heading, Pitch, Roll, Distance, FieldOfView, Channels
};
struct Range
{
    const char* name;
    F32 low, high;
};
constexpr Range limits[] = {
    {"lens",24,110}, {"ev",-2,2}, {"blur",0,100}, {"tone",-100,100},
    {"colour",0,100}, {"vign",0,100}, {"pan",-100,100},
    {"x",-512,512}, {"y",-512,512}, {"z",-512,512},
    {"heading",-3.142f,3.142f}, {"pitch",-1.571f,1.571f}, {"roll",-3.142f,3.142f},
    {"distance",.01f,1024}, {"fov",.01f,3.14f}
};
static_assert(sizeof(limits) / sizeof(Range) == Channels);
constexpr int capacity = 4;
constexpr F32 minTime = 1.f, maxTime = 7.f;
constexpr const char* setting = "AeloMonoGlide";
using Pose = std::array<F32, Channels>;
constexpr Pose neutral = {50,0,0,0,72,0,0, 0,0,0,0,0,0,3,1};
constexpr Pose looks[] = {
    {28,-.1f,0,-11,4,10,48},
    {50,.2f,16,-11,18,25,0},
    {94,.4f,76,22,50,35,-30}
};
constexpr F32 grades[][3] = {{0,36,15},{0,0,50},{62,45,34}};
struct Shot
{
    Pose pose;
    S32 builtin;
};

struct State
{
    LLUUID account;
    LLUUID session;
    LLUUID region;
    LLVector3 anchor;
    std::vector<Shot> shots;
    Pose live = neutral;
    Pose shown = neutral;
    Pose from = neutral;
    Pose to = neutral;
    bool visible = false, valid = false, active = false, pinned = false;
    bool playing = false, resumable = false;
    F32 speed = 4.f, frame = .5f, transition = 0.f, elapsed = 0.f;
    S32 selected = -1;
    F64 lastTick = 0., until = 0.;
    std::string message;
};
State s;

int channel(const std::string& name)
{
    for (int i = 0; i < AimX; ++i)
        if (name == limits[i].name) return i;
    return -1;
}

bool alert(const std::string& message)
{
    s.message = message;
    s.until = LLFrameTimer::getElapsedSeconds() + 3.5;
    return false;
}

bool valid(S32 index)
{
    return index >= 0 && index < count();
}

bool fits(const Pose& p)
{
    for (int k = 0; k < Channels; ++k)
        if (!std::isfinite(p[k]) || p[k] < limits[k].low || p[k] > limits[k].high) return false;
    return true;
}

void restore()
{
    s = State();
    s.account = gAgent.getID();
    s.session = gAgent.getSessionID();
    const LLSD value = gSavedPerAccountSettings.getLLSD(setting);
    if (value["version"].asInteger() != 1 || !value["shots"].isArray())
    {
        for (S32 i = 0; i < 3; ++i) s.shots.push_back({looks[i], i});
        return;
    }
    const F32 seconds = F32(value["seconds"].asReal());
    if (std::isfinite(seconds) && seconds >= minTime && seconds <= maxTime) s.speed = seconds;
    const auto& frames = value["shots"];
    for (auto it = frames.beginArray(); it != frames.endArray() && count() < capacity; ++it)
    {
        if (it->isInteger())
        {
            const S32 i = it->asInteger();
            if (i >= 0 && i < 3) s.shots.push_back({looks[i], i});
        }
        else if (it->isMap())
        {
            Pose pose{};
            bool good = true;
            for (int k = 0; k < Channels; ++k)
            {
                const auto& n = (*it)[limits[k].name];
                if (!n.isReal() && !n.isInteger()) { good = false; break; }
                pose[k] = F32(n.asReal());
            }
            if (good && fits(pose)) s.shots.push_back({pose, -1});
        }
    }
}

void store()
{
    if (s.account.isNull() || s.account != gAgent.getID() || s.session != gAgent.getSessionID() || gDisconnected) return;
    LLSD data = LLSD::emptyMap();
    data["version"] = 1;
    data["seconds"] = s.speed;
    data["shots"] = LLSD::emptyArray();
    for (const auto& shot : s.shots)
    {
        if (shot.builtin >= 0) data["shots"].append(shot.builtin);
        else
        {
            // Store avatar-local offsets, never region, agent ID, focus
            // target, world coordinates or snapshot data.
            LLSD p;
            for (int k = 0; k < Channels; ++k) p[limits[k].name] = shot.pose[k];
            data["shots"].append(p);
        }
    }
    gSavedPerAccountSettings.setLLSD(setting, data);
}

bool allowed()
{
    return !gDisconnected && gAgent.getRegion() && gAgent.getID() == s.account && gAgent.getSessionID() == s.session &&
           gAgent.getTeleportState() == LLAgent::TELEPORT_NONE && isAgentAvatarValid() &&
           gAgentCamera.cameraThirdPerson() && !gAgentCamera.isAurexaTracking() &&
           !gAgent.isCameraExternallyDriven() && LLViewerJoystick::instance().getCameraNeedsUpdate() &&
           !AeloFlycam::active() && !AeloPhoto::cameraMode() && !AeloDollhouse::active() &&
           !LLToolMgr::instance().inBuildMode() &&
           !AurexaRLV::blocked("setcam") && !AurexaRLV::blocked("setenv") &&
           AurexaGlass::premiumStyle() == "mono";
}

bool current()
{
    return allowed() && (!s.active || (s.region == gAgent.getRegion()->getRegionID() &&
           (gAgent.getPositionAgent()-s.anchor).lengthSquared() <= .04f));
}

bool motion()
{
    return gSavedSettings.getBOOL("AeloMonoMotion") && AeloAppearance::tokens.premiumMotion &&
           !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
}

bool begin()
{
    if (!s.visible || !s.valid || !current()) return alert("Return to third-person view to use Glide");
    if (!s.active)
    {
        s.anchor = gAgent.getPositionAgent();
        s.region = gAgent.getRegion()->getRegionID();
        s.active = true;
    }
    s.until = 0.;
    return true;
}

void takePose(Pose& target, const Pose& source)
{
    std::copy(source.begin() + AimX, source.end(), target.begin() + AimX);
}

// Starter frames follow the same underlying camera. A user frame always has
// its own aim point, orientation, depth and base field of view.
Pose resolve(S32 index)
{
    Pose p = s.shots[index].pose;
    if (isDefault(index)) takePose(p, s.live);
    return p;
}

F32 delta(int k, F32 value)
{
    return k == Heading || k == Roll ? std::remainder(value, F_TWO_PI) : value;
}

// Monotone tangents keep adjacent segments continuous without overshooting
// a keyframe, even when a track doubles back or hits a slider limit.
F32 tangent(F32 a, F32 b)
{
    return a*b > 0.f ? 2.f*a*b/(a+b) : 0.f;
}

Pose sample(F32 position)
{
    const S32 last = count()-1;
    if (last <= 0) return last == 0 ? resolve(0) : s.shown;
    const F32 x = llclamp(position, 0.f, 1.f)*last;
    const S32 n = llmin(S32(x), last-1);
    const Pose before = resolve(llmax(0,n-1)), a = resolve(n);
    const Pose b = resolve(n+1), after = resolve(llmin(last,n+2));
    const F32 t = x-n;
    Pose p{};
    for (int k = 0; k < Channels; ++k)
    {
        const F32 d = delta(k, b[k]-a[k]);
        const F32 left = tangent(delta(k,a[k]-before[k]),d);
        const F32 right = tangent(d,delta(k,after[k]-b[k]));
        p[k] = delta(k,a[k]+d*t*t*(3.f-2.f*t)+t*(1.f-t)*((1.f-t)*left-t*right));
    }
    return p;
}

void transition(const Pose& target, F32 duration)
{
    s.from = s.shown;
    s.to = target;
    s.transition = motion() ? duration : 0.f;
    s.elapsed = 0.f;
    if (s.transition <= 0.f) s.shown = target;
}

void select(S32 index)
{
    s.selected = index;
    s.frame = count() > 1 && index >= 0 ? F32(index)/F32(count()-1) : 0.f;
}

void detach()
{
    stop();
    s.resumable = false;
    s.selected = -1;
}
} // namespace

void release()
{
    AeloThorn::Shot::release();
    detach();
    s.visible = s.active = s.pinned = s.valid = false;
    s.shown = neutral;
    s.frame = .5f;
    s.until = 0.;
}

bool engaged() { return s.active || AeloThorn::Shot::engaged(); }
std::string notice() { return LLFrameTimer::getElapsedSeconds() < s.until ? s.message : std::string(); }

void tick(bool active)
{
    if (!active || gDisconnected || !gAgent.getRegion() || gAgent.getID().isNull())
    {
        if (s.visible) release();
        s.visible = false;
        return;
    }
    if (s.account != gAgent.getID() || s.session != gAgent.getSessionID()) restore();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    F32 dt = s.visible ? llclamp(F32(now-s.lastTick),0.f,.12f) : 0.f;
    s.visible = true;
    s.lastTick = now;
    if (!s.active) return;
    if (!current())
    {
        release();
        return;
    }
    if (!gFocusMgr.getAppHasFocus()) return;
    if (s.transition <= 0.f && !s.playing) return;
    const bool animate = motion();
    if (s.transition > 0.f)
    {
        s.elapsed += dt;
        const F32 t = animate ? llmin(1.f, s.elapsed/s.transition) : 1.f;
        const F32 ease = t*t*(3.f-2.f*t);
        for (int k = 0; k < Channels; ++k)
            s.shown[k] = delta(k,s.from[k]+ease*delta(k,s.to[k]-s.from[k]));
        if (t < 1.f) return;
        s.shown = s.to;
        dt = s.elapsed-s.transition;
        s.transition = 0.f;
    }
    if (s.playing)
    {
        if (!animate) { stop(); return; }
        s.frame = llmin(1.f, s.frame+dt/s.speed);
        s.shown = sample(s.frame);
        if (s.frame >= 1.f)
        {
            select(count()-1);
            s.playing = s.resumable = false;
        }
    }
}

F32 get(const std::string& key)
{
    if (key == "speed") return s.speed;
    const int k = channel(key);
    return k >= 0 ? s.shown[k] : 0.f;
}

void set(const std::string& key, F32 value)
{
    if (!std::isfinite(value)) return;
    if (key == "speed")
    {
        const F32 v = llclamp(value,minTime,maxTime);
        if (s.speed != v) { s.speed = v; store(); }
        return;
    }
    const int k = channel(key);
    if (k < 0 || !begin()) return;
    detach();
    s.shown[k] = llclamp(value,limits[k].low,limits[k].high);
}

void preset(S32 index, bool lighting)
{
    if (index < 0 || index >= 3 || !begin()) return;
    detach();
    Pose target = s.shown;
    if (lighting) std::copy_n(grades[index],3,target.begin()+Tone);
    else
    {
        target[Lens] = looks[index][Lens];
        target[Blur] = looks[index][Blur];
    }
    transition(target,.44f);
}

void reset(bool lighting)
{
    if (!begin()) return;
    detach();
    Pose target = s.shown;
    if (lighting) std::copy_n(neutral.begin()+Tone,3,target.begin()+Tone);
    else
    {
        s.pinned = false;
        takePose(target, s.live);
        target[Lens] = looks[1][Lens];
        target[Exposure] = looks[1][Exposure];
        target[Blur] = looks[1][Blur];
        target[Pan] = 0.f;
    }
    transition(target,.44f);
}

S32 count() { return S32(s.shots.size()); }
S32 selected() { return s.selected; }
bool isDefault(S32 index) { return valid(index) && s.shots[index].builtin >= 0; }

F32 shot(S32 index, const std::string& key)
{
    const int k = channel(key);
    return valid(index) && k >= 0 ? s.shots[index].pose[k] : 0.f;
}

bool save()
{
    if (!begin()) return false;
    if (!fits(s.shown)) return alert("Move the camera closer before saving");
    if (count() >= capacity)
    {
        const auto first = std::find_if(s.shots.begin(),s.shots.end(),
            [](const Shot& sh){ return sh.builtin >= 0; });
        if (first == s.shots.end()) return alert("Four shots saved. Remove one to make room");
        s.shots.erase(first);
    }
    detach();
    s.shots.push_back({s.shown,-1});
    select(count()-1);
    store();
    return true;
}

bool replace(S32 index)
{
    if (!valid(index) || !begin()) return false;
    if (!fits(s.shown)) return alert("Move the camera closer before saving");
    detach();
    s.shots[index] = {s.shown,-1};
    select(index);
    store();
    return true;
}

bool load(S32 index)
{
    if (!valid(index) || !begin()) return false;
    detach();
    select(index);
    s.pinned = true;
    transition(resolve(index),.62f);
    return true;
}

bool earlier(S32 index)
{
    if (!valid(index) || index == 0 || !begin()) return false;
    std::swap(s.shots[index],s.shots[index-1]);
    store();
    return load(index-1);
}

bool remove(S32 index)
{
    if (!valid(index)) return false;
    detach();
    s.shots.erase(s.shots.begin()+index);
    s.frame = 0.f;
    store();
    return true;
}

bool play()
{
    if (s.playing) { stop(); return true; }
    if (count() < 2) return alert("Save at least two shots to glide");
    if (!motion()) return alert("Motion is off. Drag the timeline to preview");
    if (!begin()) return false;
    const bool resume = s.resumable && s.frame < 1.f;
    detach();
    s.playing = s.pinned = true;
    if (!resume)
    {
        s.frame = 0.f;
        const Pose start = resolve(0);
        if (s.shown != start) transition(start,.37f);
    }
    return true;
}

bool playing() { return s.playing; }
bool transitioning() { return s.transition > 0.f; }
F32 frame() { return s.frame; }

void stop()
{
    if (s.playing) s.resumable = s.transition <= 0.f && s.frame < 1.f;
    s.playing = false;
    s.transition = 0.f;
}

bool seek(F32 normalized)
{
    if (count() < 2) return alert("Save at least two shots to glide");
    if (!std::isfinite(normalized) || !begin()) return false;
    detach();
    s.pinned = s.resumable = true;
    s.frame = llclamp(normalized,0.f,1.f);
    s.shown = sample(s.frame);
    return true;
}

void manualCamera()
{
    AeloThorn::Shot::release();
    if (!s.active) return;
    detach();
    s.pinned = false;
}

bool camera(LLVector3& position, LLVector3& focus, LLVector3& up, F32& fov)
{
    if (AeloThorn::Shot::engaged())
    {
        AeloThorn::Shot::camera(position,focus,up,fov);
        return false; // Only the lens changes. The eye position stays put.
    }
    if (!s.visible) return false;
    if (!current())
    {
        if (s.active || s.valid) release();
        return false;
    }
    LLVector3 dir = focus-position;
    const F32 distance = dir.normalize();
    if (!(distance > .001f) || !dir.isFinite() || !position.isFinite() || !std::isfinite(fov))
    {
        release();
        return false;
    }
    const LLVector3 avatar = gAgent.getPositionAgent();
    const LLVector3 facing = gAgent.getFrameAgent().getAtAxis();
    const F32 yaw = std::atan2(facing.mV[1],facing.mV[0]);
    // Interpolate the point of interest and orbit radius, rather than a
    // chord through the subject when two shots face opposite directions.
    LLVector3 local = focus-avatar;
    local.rotVec(-yaw,LLVector3::z_axis);
    s.live[AimX] = local.mV[0];
    s.live[AimY] = local.mV[1];
    s.live[AimZ] = local.mV[2];
    s.live[Heading] = delta(Heading,std::atan2(dir.mV[1],dir.mV[0])-yaw);
    s.live[Pitch] = std::asin(llclamp(dir.mV[2],-1.f,1.f));
    const LLVector3 right = dir % LLVector3::z_axis;
    s.live[Roll] = std::atan2(up*right,up*(right % dir));
    s.live[Distance] = distance;
    s.live[FieldOfView] = fov;
    s.valid = fits(s.live);
    if (!s.valid)
    {
        if (s.active) release();
        return false;
    }
    if (!s.pinned) takePose(s.shown,s.live);
    if (!s.active) return false;

    // A 50 mm lens is the viewer's own FOV. Never edit CameraAngle or
    // gSavedSettings, which would persist a temporary shot after leaving.
    auto& view = LLViewerCamera::instance();
    const Pose& p = s.shown;
    const F32 angle = std::tan(.5f*p[FieldOfView])*50.f/p[Lens];
    fov = llclamp(2.f*std::atan(angle),view.getMinView(),view.getMaxView());
    if (!s.pinned && p[Pan] == 0.f) return false;

    const F32 heading = p[Heading]+yaw;
    const F32 pitch = llclamp(p[Pitch],-1.569f,1.569f);
    const F32 horizontal = std::cos(pitch);
    LLVector3 forward(horizontal*std::cos(heading),horizontal*std::sin(heading),std::sin(pitch));
    if (s.pinned)
    {
        LLVector3 aim(p[AimX],p[AimY],p[AimZ]);
        aim.rotVec(yaw,LLVector3::z_axis);
        position = avatar+aim-forward*p[Distance];
    }
    // Pan the composition without physically shifting the camera.
    forward.rotVec(std::atan(.0084f*p[Pan]*std::tan(.5f*fov)*view.getAspect()),LLVector3::z_axis);
    focus = position+forward*p[Distance];
    up = (forward % LLVector3::z_axis) % forward;
    up.normalize();
    up.rotVec(p[Roll],forward);
    return s.pinned;
}

bool grade(Grade& values)
{
    if (AeloThorn::Shot::engaged()) return AeloThorn::Shot::grade(values);
    if (!s.active || !s.valid) return false;
    const Pose& p = s.shown;
    values = {std::exp2(p[Exposure]/2.2f),p[Colour]/72.f,p[Tone]*.01f,
              p[Vignette]*.01f,p[Blur]*.01f,p[Distance]};
    return p[Exposure] != 0.f || p[Colour] != 72.f || p[Tone] != 0.f ||
           p[Vignette] != 0.f || p[Blur] != 0.f;
}
} // namespace AeloMono::Glide
