/** Aelo Dollhouse: an optional life-sim view. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelodollhouse.h"
#include "llaelodollhousecut.h"
#include "llaelodollhousepolicy.h"
#include "llaelodollhousethings.h"
#include "llaelodollhouseworld.h"
#include "llaeloflycam.h"
#include "llaelomotion.h"
#include "llaelophotostudio.h"
#include "llaeloposestand.h"
#include "llaelorpbuild.h"
#include "llaurexapose.h"
#include "llaurexaprofiledraw.h"
#include "llaurexarpobjectpicker.h"
#include "llaurexathemepalette.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llavatariconctrl.h"
#include "llavatarnamecache.h"
#include "llbbox.h"
#include "llbutton.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llkeyboard.h"
#include "llglslshader.h"
#include "llnotificationsutil.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "lltoolmgr.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewermenu.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llworld.h"
#include "pipeline.h"
#include <array>
#include <cmath>

extern bool gSnapshot;

namespace
{
using namespace AeloDollhousePolicy;

constexpr F32 walkReach = 60.f;

bool sActive = false;
// 0 is your normal camera, 1 is the Dollhouse one; in between while it glides.
F32 sBlend = 0.f;
Orbit sWanted, sShown;
LLVector3d sFocus, sShownFocus;
bool sFollow = true, sSnap = true;
F32 sFeet = 0.f; // region height of the floor you stand on
F32 sSlice = 0.f; // the same for the roof slice, eased, agent height
F64 sNextFloor = 0., sLastTrip = 0.;

// A mouse press on the world, until it is let go.
struct Press
{
    bool down = false, moved = false, turning = false, twice = false;
    S32 x = 0, y = 0, lastX = 0, lastY = 0;
};
Press sPress;

// Where you are going.
struct Trip
{
    enum class Step { Idle, Standing, Finding, Walking };
    Step step = Step::Idle;
    bool run = false, madeRun = false;
    LLVector3d target;
    AeloDollhouseRoute::Box box; // the thing you are going to, in agent coordinates
    bool thing = false;
    LLUUID region;
    F32 stop = .6f;
    F64 since = 0.;
    Walk walk;
    // The way there: corners on the floor. `leg` is the one ahead of you.
    std::vector<LLVector3d> way;
    size_t leg = 0;
    LLVector3 heading;
    S32 tries = 0;
    std::vector<AeloDollhouseRoute::Point> bumps; // spots that turned out to be blocked
    bool going() const { return step != Step::Idle; }
};
Trip sTrip;
AeloDollhouse::Trip sOutcome = AeloDollhouse::Trip::None;
AeloDollhouseRoute::Search sSearch;
AeloDollhouseWorld::Solids sSolids;
AeloMotion::Spring sRing; // the target ring, 0 hidden to 1 shown
LLVector3d sRingAt;
std::string sMessage;
F64 sMessageUntil = 0.;

F64 now() { return LLFrameTimer::getElapsedSeconds(); }
F32 frameTime() { return llclamp(F32(gFrameIntervalSeconds.value()), 0.f, .25f); }

void say(const std::string& text) { AeloDollhouse::say(text); }
bool movementLocked() { return AurexaPose::movementLocked() || AeloPoseStand::movementLocked(); }
bool sitting() { return isAgentAvatarValid() && gAgentAvatarp->isSitting(); }

LLVector3d bodyGlobal()
{
    return isAgentAvatarValid() ? gAgent.getPosGlobalFromAgent(gAgentAvatarp->getRenderPosition()) : gAgent.getPositionGlobal();
}
F32 regionHeight(const LLVector3d& at)
{
    return gAgent.getRegion() ? gAgent.getRegion()->getPosRegionFromGlobal(at).mV[VZ] : 0.f;
}
F32 flatDistance(const LLVector3d& a, const LLVector3d& b)
{
    return F32(std::hypot(a.mdV[VX] - b.mdV[VX], a.mdV[VY] - b.mdV[VY]));
}

void findFloor()
{
    const LLVector3d me = gAgent.getPositionGlobal();
    sFeet = AeloRPBuild::floorBelow(me, regionHeight(me) - .9f);
    sNextFloor = now() + .5;
}

// Other cameras and building keep their own view.
const char* cannotRun()
{
    if (!gAgent.getRegion() || !isAgentAvatarValid()) return "Dollhouse works once you are in world.";
    if (gAgentCamera.cameraMouselook()) return "Leave mouselook to use Dollhouse.";
    if (gAgentCamera.cameraCustomizeAvatar()) return "Finish changing your look to use Dollhouse.";
    if (AeloFlycam::active() || gAgentCamera.isUsingFlycam()) return "Turn off Flycam to use Dollhouse.";
    if (AeloPhoto::cameraMode()) return "Close Photo Studio to use Dollhouse.";
    if (LLToolMgr::getInstance()->inBuildMode()) return "Close the build window to use Dollhouse.";
    return nullptr;
}

// Puts your walk or run setting back the way it was.
void endRun()
{
    if (!sTrip.madeRun) return;
    sTrip.madeRun = false;
    if (gAgent.getAlwaysRun()) return;
    gAgent.clearRunning();
    gAgent.sendWalkRun(false);
}

void startRun()
{
    if (!sTrip.run || sTrip.madeRun || gAgent.getRunning() || gAgent.getAlwaysRun()) return;
    sTrip.madeRun = true;
    gAgent.setRunning();
    gAgent.sendWalkRun(true);
}

void endTrip(AeloDollhouse::Trip outcome)
{
    endRun();
    if (sTrip.going())
    {
        sLastTrip = now();
        sOutcome = outcome;
    }
    sTrip.step = Trip::Step::Idle;
    sSearch = AeloDollhouseRoute::Search();
    sSolids.clear();
}

// Stops the feet too. The outcome is kept for the action queue.
void halt(AeloDollhouse::Trip outcome)
{
    const bool walkingNow = sTrip.step == Trip::Step::Walking;
    endTrip(outcome);
    if (walkingNow && gAgent.getAutoPilot()) gAgent.stopAutoPilot(true);
}

F32 feetAgent()
{
    return gAgent.getRegion()->getPosAgentFromRegion(LLVector3(0.f, 0.f, sFeet)).mV[VZ];
}

// Heads for the next corner. The autopilot walks in a straight line and slows
// down for its target, so at a corner it aims a little past it.
void startLeg()
{
    const bool last = sTrip.leg + 1 >= sTrip.way.size();
    const LLVector3d me = gAgent.getPositionGlobal();
    LLVector3d aim = sTrip.way[sTrip.leg];
    LLVector3 heading(aim - me);
    heading.mV[VZ] = 0.f;
    sTrip.heading = heading.normalize() > .01f ? heading : LLVector3::x_axis;
    if (!last) aim += LLVector3d(sTrip.heading * 3.4f);
    // The last argument: never fly.
    gAgent.startAutoPilotGlobal(aim, std::string(), nullptr, nullptr, nullptr, last ? sTrip.stop : .3f, .03f, false);
    sTrip.walk.start(flatDistance(me, sTrip.way[sTrip.leg]));
}

void setOff(std::vector<LLVector3d> way)
{
    sSolids.clear();
    sTrip.way = std::move(way);
    sTrip.leg = 0;
    sTrip.step = Trip::Step::Walking;
    startRun();
    startLeg();
}

// Looks at what is solid between here and there, then searches over the next frames.
void findWay()
{
    sTrip.step = Trip::Step::Finding;
    sTrip.since = now();
    findFloor();
    const LLVector3 me = gAgent.getPositionAgent(), target = gAgent.getPosAgentFromGlobal(sTrip.target);
    const F32 feet = feetAgent();
    if (!sTrip.thing) sTrip.box = {target.mV[VX], target.mV[VY], target.mV[VX], target.mV[VY]};
    const F32 out = F32(AeloDollhouseRoute::margin) + 1.f;
    const LLVector3 lo(llmin(me.mV[VX], F32(sTrip.box.x0)) - out, llmin(me.mV[VY], F32(sTrip.box.y0)) - out,
        llmin(feet, target.mV[VZ]) - 4.f);
    const LLVector3 hi(llmax(me.mV[VX], F32(sTrip.box.x1)) + out, llmax(me.mV[VY], F32(sTrip.box.y1)) + out,
        llmax(feet, target.mV[VZ]) + 4.f);
    sSolids.gather(lo, hi);
    const AeloDollhouseRoute::Point start{me.mV[VX], me.mV[VY], feet};
    sSearch.begin(start, sTrip.box, sTrip.thing ? .5 : .2, sTrip.thing ? 1.5 : 1.1, sTrip.bumps);
}

void searchOn()
{
    using State = AeloDollhouseRoute::Search::State;
    // A few thousandths of a second each frame, so nothing stutters.
    LLTimer clock;
    const State state = sSearch.step(sSolids, [&clock] { return clock.getElapsedTimeF32() > .004f; });
    if (state == State::Searching && now() - sTrip.since < 4.) return;
    if (state == State::Found)
    {
        std::vector<LLVector3d> way;
        for (const auto& spot : sSearch.path())
            way.push_back(gAgent.getPosGlobalFromAgent(LLVector3(F32(spot.x), F32(spot.y), F32(spot.z))));
        const bool exact = !sTrip.thing && flatDistance(way.back(), sTrip.target) < .3f;
        if (exact) way.back() = sTrip.target;
        else { sTrip.stop = .35f; sRingAt = way.back(); }
        setOff(std::move(way));
        return;
    }
    // Boxed in from the first step: the shapes around you don't say much, so
    // try the plain straight line and let your feet find out.
    if (!sTrip.thing && sTrip.tries == 0 && sSearch.explored() < 12)
    {
        setOff({sTrip.target});
        return;
    }
    halt(AeloDollhouse::Trip::Blocked);
    say("No clear path");
}

void leave()
{
    if (flatDistance(gAgent.getPositionGlobal(), sTrip.target) > 34.f) setOff({sTrip.target}); // too far to plan
    else findWay();
}

bool setOut(const LLVector3d& target, bool run, F32 stopDistance, const AeloDollhouseRoute::Box* box)
{
    const auto refuse = [](const char* why) { sOutcome = AeloDollhouse::Trip::Blocked; say(why); return false; };
    if (movementLocked()) return refuse("Held by your pose");
    if (gAgent.getFlying()) return refuse("Land first, then click");
    if ((target - gAgent.getPositionGlobal()).length() > walkReach) return refuse("Too far to walk");
    if (sTrip.going()) endTrip(AeloDollhouse::Trip::Left); // a new place replaces the old one
    sTrip = Trip();
    sTrip.run = run;
    sTrip.target = target;
    sTrip.thing = box != nullptr;
    if (box) sTrip.box = *box;
    sTrip.region = gAgent.getRegion()->getRegionID();
    sTrip.stop = stopDistance;
    sTrip.since = now();
    sOutcome = AeloDollhouse::Trip::Going;
    sRing.snap(0.f);
    sRingAt = target;
    sMessageUntil = 0.;
    if (sitting())
    {
        sTrip.step = Trip::Step::Standing;
        gAgent.standUp(); // does nothing while a restraint keeps you seated
        return true;
    }
    leave();
    return true;
}

// Starts walking to what is under the pointer. False leaves the click to the
// normal tools. testOnly answers without walking.
bool walkTo(S32 x, S32 y, MASK mask, bool run, bool testOnly)
{
    const bool add = (mask & MASK_SHIFT) || AeloDollhouseThings::adding();
    const LLPickInfo pick = AurexaRPObjectPicker::raycastWorld(x, y, mask, true);
    LLViewerObject* object = pick.getObject();
    LLVector3d at = pick.mPosGlobal;
    Surface surface;
    if (object)
    {
        auto* root = object->getRootEdit();
        const auto acts = [](LLViewerObject* part)
        {
            return part && part->getClickAction() && part->getClickAction() != CLICK_ACTION_DISABLED;
        };
        surface.avatar = object->isAvatar() || (root && root->isAvatar());
        surface.attachment = object->isAttachment() || object->isHUDAttachment();
        surface.own = acts(object);
        surface.touch = object->flagHandleTouch() || acts(root) || (root && root->flagHandleTouch());
        surface.up = pick.mNormal.mV[VZ];
        surface.step = regionHeight(at) - sFeet;
        const LLVector3 size = object->getBoundingBoxAgent().getExtentLocal();
        surface.width = size.mV[VX];
        surface.depth = size.mV[VY];
        if (AeloDollhousePolicy::click(surface) == Click::Object) return false;
    }
    if (testOnly) return true;
    auto* region = gAgent.getRegion();
    if (!region || at.isExactlyZero()) { say("Choose a spot on the floor"); return true; }
    F32 stopDistance = run ? .9f : .6f;
    if (object && surface.up < .6)
    {
        // A wall or the side of something: stand on the floor beside it.
        LLVector3 away(pick.mNormal.mV[VX], pick.mNormal.mV[VY], 0.f);
        if (away.normalize() > .01f) at += LLVector3d(away * .5f);
        LLVector3 spot = region->getPosRegionFromGlobal(at);
        spot.mV[VZ] = AeloRPBuild::floorBelow(at, sFeet);
        at = region->getPosGlobalFromRegion(spot);
    }
    else if (surface.step > .6) stopDistance = 1.1f; // a table top: next to it will do
    AeloDollhouseThings::floor(at, run, stopDistance, add);
    return true;
}

// The usual movement keys. The viewer also ends a walk by itself when it makes
// no headway; with none of these down, that is what happened.
bool keysDown()
{
    if (!gKeyboard) return false;
    for (const KEY key : {KEY('W'), KEY('A'), KEY('S'), KEY('D'), KEY('E'), KEY('C'), KEY(KEY_UP), KEY(KEY_DOWN), KEY(KEY_LEFT), KEY(KEY_RIGHT)})
        if (gKeyboard->getKeyDown(key)) return true;
    return false;
}

// A door closed or a chair moved: remember the spot and look for another way.
void bumped()
{
    if (++sTrip.tries > 2)
    {
        halt(AeloDollhouse::Trip::Blocked);
        say("Something is in the way");
        return;
    }
    const LLVector3 ahead = gAgent.getPositionAgent() + sTrip.heading * .55f;
    sTrip.bumps.push_back({ahead.mV[VX], ahead.mV[VY], ahead.mV[VZ]});
    gAgent.stopAutoPilot(true);
    endRun();
    findWay();
}

void followTrip(F32 dt)
{
    if (!sTrip.going()) return;
    if (gAgent.getRegion()->getRegionID() != sTrip.region || movementLocked() ||
        gAgent.getTeleportState() != LLAgent::TELEPORT_NONE)
    {
        halt(AeloDollhouse::Trip::Left);
        return;
    }
    const LLVector3d me = gAgent.getPositionGlobal();
    switch (sTrip.step)
    {
    case Trip::Step::Standing:
        if (!sitting()) leave();
        else if (now() - sTrip.since > 3.) { endTrip(AeloDollhouse::Trip::Blocked); say("You can't stand up now"); }
        return;
    case Trip::Step::Finding:
        if (gAgent.getVelocity().length() > .8f && now() - sTrip.since > .6) { endTrip(AeloDollhouse::Trip::Left); return; }
        searchOn();
        return;
    case Trip::Step::Idle:
        return;
    case Trip::Step::Walking:
        break;
    }
    const bool last = sTrip.leg + 1 >= sTrip.way.size();
    const LLVector3d corner = sTrip.way[sTrip.leg];
    const F32 left = flatDistance(me, corner);
    if (!gAgent.getAutoPilot())
    {
        if (last && left < sTrip.stop + .7f) endTrip(AeloDollhouse::Trip::Arrived);
        else if (keysDown()) endTrip(AeloDollhouse::Trip::Left); // you took over
        else bumped();
        return;
    }
    if (!last && (left < .3f || LLVector3(corner - me) * sTrip.heading < .12f))
    {
        ++sTrip.leg;
        startLeg();
        return;
    }
    switch (sTrip.walk.step(left, dt))
    {
    case Walk::State::Going: break;
    case Walk::State::Near:
        if (last) halt(AeloDollhouse::Trip::Arrived);
        else { ++sTrip.leg; startLeg(); }
        break;
    case Walk::State::Stuck:
        bumped();
        break;
    }
}

void followPress()
{
    if (!sPress.down || !gViewerWindow) return;
    const auto mouse = gViewerWindow->getCurrentMouse();
    if (!sPress.moved && dragged(mouse.mX - sPress.x, mouse.mY - sPress.y)) sPress.moved = true;
    const S32 dx = mouse.mX - sPress.lastX, dy = mouse.mY - sPress.lastY;
    if (sPress.moved && (dx || dy))
    {
        if (sPress.turning) sWanted = turned(sWanted, -dx * .006, -dy * .005);
        else
        {
            if (sFollow) AeloDollhouse::setFollowing(false);
            const Vec by = pan(sShown, dx, dy, gViewerWindow->getWorldViewHeightScaled());
            sFocus += LLVector3d(by.x, by.y, 0.);
            // Never lose yourself: the view stays within reach of you.
            LLVector3d away = sFocus - bodyGlobal();
            away.mdV[VZ] = 0.;
            const F64 distance = away.length();
            if (distance > walkReach) sFocus -= away * ((distance - walkReach) / distance);
            sShownFocus.mdV[VX] = sFocus.mdV[VX]; // the floor stays under the pointer
            sShownFocus.mdV[VY] = sFocus.mdV[VY];
        }
        sPress.lastX = mouse.mX;
        sPress.lastY = mouse.mY;
    }
    // Let go over a window: that release never reaches the world.
    if (!gViewerWindow->getLeftMouseDown()) sPress = Press();
}

// The lowest point of a part, from the corners of its box.
F32 lowestPoint(LLViewerObject* object)
{
    const LLBBox box = object->getBoundingBoxAgent();
    const LLVector3 lo = box.getMinLocal(), hi = box.getMaxLocal();
    F32 low = F32_MAX;
    for (S32 i = 0; i < 8; ++i)
    {
        const LLVector3 corner((i & 1 ? hi : lo).mV[VX], (i & 2 ? hi : lo).mV[VY], (i & 4 ? hi : lo).mV[VZ]);
        low = llmin(low, box.localToAgent(corner).mV[VZ]);
    }
    return low;
}

void quad(const LLVector3& a, const LLVector3& b, const LLVector3& c, const LLVector3& d)
{
    for (const LLVector3* p : {&a, &b, &c, &a, &c, &d}) gGL.vertex3fv(p->mV);
}

// A flat ring on the floor.
void ring(const LLVector3& at, F32 inner, F32 outer, const LLColor4& color)
{
    constexpr S32 steps = 40;
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < steps; ++i)
    {
        const F32 a = F_TWO_PI * i / steps, b = F_TWO_PI * (i + 1) / steps;
        const LLVector3 from(cosf(a), sinf(a), 0.f), to(cosf(b), sinf(b), 0.f);
        quad(at + from * inner, at + from * outer, at + to * outer, at + to * inner);
    }
    gGL.end();
}

void strip(const LLVector3& from, const LLVector3& to, F32 half, const LLColor4& color)
{
    LLVector3 side = (to - from) % LLVector3::z_axis;
    if (side.normalize() < .0001f) return;
    side *= half;
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLES);
    quad(from - side, to - side, to + side, from + side);
    gGL.end();
}

void drawFloorMarks(F32 alpha)
{
    auto* region = gAgent.getRegion();
    const LLVector3 lift(0.f, 0.f, .05f);
    const LLColor4 accent = AurexaThemePalette::current().accent;
    const LLColor4 ink(.03f, .16f, .15f, 1.f), chalk(1.f, .99f, .95f, 1.f);
    LLVector3 feet = gAgent.getPosAgentFromGlobal(bodyGlobal());
    feet.mV[VZ] = region->getPosAgentFromRegion(LLVector3(0.f, 0.f, sFeet)).mV[VZ];
    if (!sitting() && !gAgent.getFlying())
    {
        ring(feet + lift, .33f, .39f, ink % (.45f * alpha));
        ring(feet + lift, .345f, .375f, accent % (.95f * alpha));
    }
    const F32 shown = llclamp(F32(sRing.value), 0.f, 1.1f);
    if (shown < .01f) return;
    const LLVector3 target = gAgent.getPosAgentFromGlobal(sRingAt);
    alpha *= llmin(1.f, shown);
    const bool still = AeloMotion::reduced();
    if (sTrip.step == Trip::Step::Walking)
    {
        // Round the corners: you, each corner still ahead, the target.
        std::vector<LLVector3> line{feet};
        for (size_t i = sTrip.leg; i + 1 < sTrip.way.size(); ++i) line.push_back(gAgent.getPosAgentFromGlobal(sTrip.way[i]));
        line.push_back(target);
        F32 whole = 0.f;
        for (size_t i = 1; i < line.size(); ++i) whole += (line[i] - line[i - 1]).length();
        const F32 start = .42f, finish = whole - .34f;
        // Draws the part of the line between two distances from you.
        const auto along = [&](F32 from, F32 to, F32 half, const LLColor4& color)
        {
            F32 passed = 0.f;
            for (size_t i = 1; i < line.size() && passed < to; ++i)
            {
                LLVector3 way = line[i] - line[i - 1];
                const F32 length = way.normalize();
                const F32 a = llmax(from - passed, 0.f), b = llmin(to - passed, length);
                if (b > a) strip(line[i - 1] + lift + way * a, line[i - 1] + lift + way * b, half, color);
                passed += length;
            }
        };
        if (finish > start)
        {
            along(start, finish, .055f, ink % (.5f * alpha));
            // Dashes drift towards the target.
            S32 count = 0;
            for (F64 d = firstDash(now(), !still); d < finish && count < 240; d += dash + gap, ++count)
            {
                const F32 a = llmax(start, F32(d)), b = llmin(finish, F32(d + dash));
                if (b > a) along(a, b, .03f, chalk % alpha);
            }
        }
    }
    const F32 grow = .6f + .4f * shown;
    const F32 breath = still || !sTrip.going() ? 0.f : .03f * sinf(F32(std::fmod(now() * 4., F64(F_TWO_PI))));
    ring(target + lift, 0.f, .25f * grow, ink % (.72f * alpha));
    ring(target + lift, (.25f + breath) * grow, (.30f + breath) * grow, accent % alpha);
    ring(target + lift * 1.2f, 0.f, .13f * grow, accent % alpha);
}
}

namespace AeloDollhouse
{
bool active() { return sActive; }
bool following() { return sFollow; }
bool walking() { return sActive && sTrip.going(); }
Trip trip() { return sTrip.going() ? Trip::Going : sOutcome; }
F32 shown() { return sBlend; }
F32 floorHeight() { return gAgent.getRegion() ? feetAgent() : 0.f; }
void say(const std::string& text) { sMessage = text; sMessageUntil = now() + 2.8; }

bool walk(const LLVector3d& target, bool run, F32 stopDistance) { return setOut(target, run, stopDistance, nullptr); }

bool walkToThing(LLViewerObject* object)
{
    const auto box = AeloDollhouseWorld::bounds(object, true);
    if (!box.valid) { sOutcome = Trip::Blocked; return false; }
    const AeloDollhouseRoute::Box flat{box.lo.mV[VX], box.lo.mV[VY], box.hi.mV[VX], box.hi.mV[VY]};
    const LLVector3 me = gAgent.getPositionAgent();
    if (!sitting() && AeloDollhouseRoute::gapTo(flat, me.mV[VX], me.mV[VY]) < .75)
    {
        halt(Trip::Left);
        sOutcome = Trip::Arrived; // close enough already
        return true;
    }
    LLVector3 middle = box.centre();
    middle.mV[VZ] = feetAgent();
    return setOut(gAgent.getPosGlobalFromAgent(middle), false, .35f, &flat);
}

bool begin()
{
    if (sActive) return true;
    if (const char* why = cannotRun())
    {
        LLSD args;
        args["MESSAGE"] = why;
        LLNotificationsUtil::add("SystemMessageTip", args);
        return false;
    }
    if (AeloRPBuild::active()) AeloRPBuild::end();
    sActive = true;
    sPress = Press();
    sTrip = ::Trip();
    sOutcome = Trip::None;
    sMessageUntil = 0.;
    sRing.snap(0.f);
    sFollow = sSnap = true;
    // Start from the way you already look, so the view tips up instead of swinging round.
    const LLVector3 look = LLViewerCamera::getInstance()->getAtAxis();
    sWanted.yaw = std::atan2(look.mV[VY], look.mV[VX]);
    sWanted.pitch = gSavedSettings.getF32("AeloDollhousePitch");
    sWanted.distance = gSavedSettings.getF32("AeloDollhouseDistance");
    sWanted = bounded(sWanted);
    findFloor();
    AeloDollhouseThings::begin();
    return true;
}

void end()
{
    if (!sActive) return;
    AeloDollhouseThings::end();
    stop();
    sActive = false;
    sPress = Press();
    gSavedSettings.setF32("AeloDollhousePitch", F32(sWanted.pitch));
    gSavedSettings.setF32("AeloDollhouseDistance", F32(sWanted.distance));
    if (auto* bar = LLFloaterReg::findInstance("aelo_dollhouse"); bar && bar->getVisible()) bar->closeFloater();
}

void stop() { halt(Trip::Left); }

void update()
{
    if (!sActive) return;
    if (gDisconnected) { end(); return; }
    if (!gAgent.getRegion() || !isAgentAvatarValid()) return; // between regions
    // Mouselook, Flycam, Photo Studio, building or changing your look: their view wins.
    if (cannotRun()) { sBlend = 0.f; end(); return; }
    if (now() >= sNextFloor && !gAgentAvatarp->mInAir) findFloor();
    followTrip(frameTime());
    AeloDollhouseThings::update(frameTime());
    followPress();
    // Walking with the keys brings the view back to you.
    if (!sPress.down && !sTrip.going() && now() - sLastTrip > 1.5 && gAgent.getVelocity().length() > .6f) sFollow = true;
    AeloMotion::step(sRing, sTrip.going() ? 1.f : 0.f, sTrip.going() ? AeloMotion::bouncy : AeloMotion::gentle);
}

void camera(LLVector3& position, LLVector3& focus, LLVector3& up)
{
    if (!sActive && sBlend <= 0.f) { AeloDollhouseCut::clear(); return; }
    if (gAgentCamera.cameraMouselook() || AeloFlycam::active() || AeloPhoto::cameraMode() || !isAgentAvatarValid())
    {
        sBlend = 0.f;
        AeloDollhouseCut::clear();
        return;
    }
    const F32 dt = frameTime();
    const bool still = AeloMotion::reduced();
    sBlend = still ? (sActive ? 1.f : 0.f) : llclamp(sBlend + (sActive ? dt : -dt) / .55f, 0.f, 1.f);
    if (sBlend <= 0.f) { AeloDollhouseCut::clear(); return; }

    const LLVector3d body = bodyGlobal() + LLVector3d(0., 0., .15);
    if (sFollow) sFocus = body;
    else sFocus.mdV[VZ] = body.mdV[VZ];
    if (sSnap || still) sShown = sWanted;
    // Just opened, or you teleported: no long sweep across the world.
    const bool jumped = sSnap || (sFocus - sShownFocus).length() > 25.;
    if (jumped || still) sShownFocus = sFocus;
    sSnap = false;
    for (S32 i = 0; i < 3; ++i) sShownFocus.mdV[i] = ease(sShownFocus.mdV[i], sFocus.mdV[i], dt, i == VZ ? .16 : .07);
    sShown.yaw = easeAngle(sShown.yaw, sWanted.yaw, dt, .07);
    sShown.pitch = ease(sShown.pitch, sWanted.pitch, dt, .07);
    sShown.distance = ease(sShown.distance, sWanted.distance, dt, .07);

    const Vec away = offset(sShown);
    LLVector3d eye = sShownFocus + LLVector3d(away.x, away.y, away.z);
    // Hills: stay above the ground.
    eye.mdV[VZ] = llmax(eye.mdV[VZ], F64(LLWorld::getInstance()->resolveLandHeightGlobal(eye)) + .6);
    const F32 t = AeloMotion::easeInOut(sBlend);
    position = lerp(position, gAgent.getPosAgentFromGlobal(eye), t);
    focus = lerp(focus, gAgent.getPosAgentFromGlobal(sShownFocus), t);
    up = lerp(up, LLVector3::z_axis, t);
    if (up.normalize() < .01f) up = LLVector3::z_axis;

    static LLCachedControl<bool> inside(gSavedSettings, "AeloDollhouseRoofOff", true);
    if (inside() && gAgent.getRegion())
    {
        LLVector3 floor = gAgent.getPosAgentFromGlobal(sShownFocus);
        floor.mV[VZ] = feetAgent();
        // Stairs: the slice follows you up instead of jumping.
        sSlice = jumped || still || fabsf(floor.mV[VZ] - sSlice) > 6.f ? floor.mV[VZ] : F32(ease(sSlice, floor.mV[VZ], dt, .12));
        floor.mV[VZ] = sSlice;
        AeloDollhouseCut::place(floor, LLVector3(F32(away.x), F32(away.y), 0.f), sShown.pitch, sBlend, jumped);
    }
    else AeloDollhouseCut::clear();
}

F32 fieldOfView(F32 normal)
{
    return sBlend <= 0.f ? normal : lerp(normal, F32(lens), AeloMotion::easeInOut(sBlend));
}

bool pointer(S32 x, S32 y, MASK mask, bool down, bool twice)
{
    if (!sActive) return false;
    if (!down)
    {
        if (!sPress.down) return false;
        const Press press = sPress;
        sPress = Press();
        if (!press.moved && !press.turning && !dragged(x - press.x, y - press.y))
            walkTo(press.x, press.y, mask, press.twice, false);
        return true;
    }
    if (mask & MASK_CONTROL) return false;
    if (AeloDollhouseThings::press(x, y, mask)) return true; // a marker or a piece of furniture
    const bool turning = (mask & MASK_ALT) != 0;
    // Doors, seats, people and anything else that reacts keep their own click.
    if (!turning && !walkTo(x, y, mask, false, true)) return false;
    // As with any click on the world, typing ends and the keys walk again.
    gFocusMgr.setKeyboardFocus(nullptr);
    if (gMenuHolder) gMenuHolder->hideMenus();
    sPress = Press();
    sPress.down = true;
    sPress.turning = turning;
    sPress.twice = twice;
    sPress.x = sPress.lastX = x;
    sPress.y = sPress.lastY = y;
    return true;
}

bool scroll(S32 clicks)
{
    if (!sActive) return false;
    zoom(clicks);
    return true;
}

bool escape()
{
    if (!sActive) return false;
    if (AeloDollhouseThings::closeMenu()) return true;
    if (!walking() && !AeloDollhouseThings::busy()) return false;
    AeloDollhouseThings::stop();
    stop();
    say("Stopped");
    return true;
}

void zoom(S32 clicks) { sWanted = zoomed(sWanted, clicks); }
void turn(F32 degrees) { sWanted = turned(sWanted, degrees * DEG_TO_RAD, 0.); }
void setFollowing(bool on)
{
    sFollow = on;
    if (!on) sFocus = sShownFocus;
}

bool hides(LLViewerObject* object)
{
    if (!sActive || !AeloDollhouseCut::on() || !AeloDollhouseCut::cuts(object) || object->getRegion() != gAgent.getRegion()) return false;
    return AeloDollhouseCut::hides(object->getPositionAgent(), lowestPoint(object));
}

void render()
{
    if (!sActive || sBlend < .05f || gSnapshot || !gAgent.getRegion() || !isAgentAvatarValid() ||
        LLPipeline::sReflectionRender || LLPipeline::sShadowRender || LLPipeline::sRenderingHUDs) return;
    auto* previous = LLGLSLShader::sCurBoundShaderPtr;
    gGL.flush();
    gUIProgram.bind();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLGLEnable blend(GL_BLEND);
        LLGLDisable cull(GL_CULL_FACE);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        {
            // Faint where furniture is in front, so the way stays readable.
            LLGLDepthTest depth(GL_FALSE, GL_FALSE);
            drawFloorMarks(.22f * sBlend);
            gGL.flush();
        }
        LLGLDepthTest depth(GL_TRUE, GL_FALSE);
        drawFloorMarks(sBlend);
        gGL.flush();
    }
    if (previous) previous->bind();
    else gUIProgram.unbind();
}

std::string status()
{
    if (now() < sMessageUntil) return sMessage;
    if (sTrip.step == ::Trip::Step::Standing) return "Standing up";
    if (sTrip.step == ::Trip::Step::Finding) return "Finding a way";
    if (sTrip.step == ::Trip::Step::Walking)
    {
        F32 left = flatDistance(gAgent.getPositionGlobal(), sTrip.way[sTrip.leg]);
        for (size_t i = sTrip.leg + 1; i < sTrip.way.size(); ++i) left += flatDistance(sTrip.way[i - 1], sTrip.way[i]);
        return std::string(sTrip.run ? "Running" : "Walking") + " \xC2\xB7 " + std::to_string(llmax(1, S32(ll_round(left)))) + " m";
    }
    if (const auto doing = AeloDollhouseThings::status(); !doing.empty()) return doing;
    if (sitting()) return "Sitting";
    if (gAgent.getFlying()) return "Flying";
    return gAgent.getVelocity().length() > .6f ? "Walking" : "Ready";
}
}

// ------------------------------------------------------------------- the bar
namespace
{
struct Key { const char* name; const char* icon; };
// The small keys on the right, in the order they sit on the bar.
constexpr std::array<Key, 8> barKeys{{
    {"follow", "path:4,9 4,4 9,4|15,4 20,4 20,9|20,15 20,20 15,20|9,20 4,20 4,15|c12,12,2.6"},
    {"roof", "path:3,11 12,4 21,11|6,14 6,20 18,20 18,14"},
    {"markers", "path:12,21 7,15 5,11 5,8 8,4 12,3 16,4 19,8 19,11 17,15 12,21|c12,9.5,2.6"},
    {"turn_left", "path:9,7 4,7 4,2|4,7 6,5 9,4 13,4 17,6 19,10 19,14 17,18 13,20 9,20 6,18"},
    {"turn_right", "path:15,7 20,7 20,2|20,7 18,5 15,4 11,4 7,6 5,10 5,14 7,18 11,20 15,20 18,18"},
    {"zoom_out", "path:5,12 19,12"},
    {"zoom_in", "path:12,5 12,19|5,12 19,12"},
    {"help", "path:9,9 10,7 12,6 14,7 15,9 14,11 12,13 12,15|c12,18.4,0.6"},
}};
constexpr const char* playIcon = "path:8,5 18,12 8,19 8,5";
constexpr const char* pauseIcon = "path:9,6 9,18|15,6 15,18";
constexpr const char* nextIcon = "path:6,6 14,12 6,18 6,6|18,6 18,18";
constexpr const char* stopIcon = "path:7,7 17,7 17,17 7,17 7,7";
constexpr const char* addIcon = "path:4,6 20,6|4,12 13,12|4,18 10,18|17,14 17,21|13.5,17.5 20.5,17.5";
constexpr const char* crossIcon = "path:7,7 17,17|17,7 7,17";
constexpr S32 queueLeft = 232, queueRight = 586, chipGap = 6;

LLRect inBox(const LLRect& box, S32 half)
{
    return LLRect(box.getCenterX() - half, box.getCenterY() + half, box.getCenterX() + half, box.getCenterY() - half);
}
}

bool LLFloaterAeloDollhouse::postBuild()
{
    setBackgroundVisible(false);
    const auto on = [this](const std::string& name, std::function<void()> action)
    {
        getChild<LLButton>(name)->setClickedCallback([action](LLUICtrl*, const LLSD&) { action(); });
    };
    const auto flip = [](const char* name) { gSavedSettings.setBOOL(name, !gSavedSettings.getBOOL(name)); };
    on("follow", [] { AeloDollhouse::setFollowing(!AeloDollhouse::following()); });
    on("roof", [flip] { flip("AeloDollhouseRoofOff"); });
    on("markers", [flip] { flip("AeloDollhouseMarkers"); });
    on("turn_left", [] { AeloDollhouse::turn(45.f); });
    on("turn_right", [] { AeloDollhouse::turn(-45.f); });
    on("zoom_out", [] { AeloDollhouse::zoom(2); });
    on("zoom_in", [] { AeloDollhouse::zoom(-2); });
    on("help", [] { LLFloaterReg::toggleInstance("aelo_dollhouse_help"); });
    on("add", [] { AeloDollhouseThings::setAdding(!AeloDollhouseThings::adding()); });
    on("play", [] { AeloDollhouseThings::playPauseNext(); });
    on("stop", []
    {
        AeloDollhouseThings::stop();
        AeloDollhouse::stop();
    });
    on("done", [] { AeloDollhouse::end(); });
    for (size_t i = 0; i < AeloDollhouseThings::mostJobs; ++i)
        on("job_" + std::to_string(i), [i] { AeloDollhouseThings::remove(i); });
    return true;
}

void LLFloaterAeloDollhouse::onOpen(const LLSD&)
{
    if (!AeloDollhouse::begin())
    {
        closeFloater();
        return;
    }
    getChild<LLAvatarIconCtrl>("portrait")->setValue(gAgent.getID());
    if (gFloaterView && !gSavedSettings.getBOOL("AeloDollhouseBarMoved"))
    {
        // Bottom middle, above the dock. Drag it anywhere and it stays there.
        const LLRect space = gFloaterView->getSnapRect();
        setOrigin(space.getCenterX() - getRect().getWidth() / 2,
            llmax(space.mBottom, llmin(space.mBottom + 132, space.mTop - getRect().getHeight())));
    }
}

void LLFloaterAeloDollhouse::onClose(bool app_quitting)
{
    if (!app_quitting) AeloDollhouse::end();
    LLFloater::onClose(app_quitting);
}

void LLFloaterAeloDollhouse::handleReshape(const LLRect& rect, bool by_user)
{
    if (by_user && rect != getRect()) gSavedSettings.setBOOL("AeloDollhouseBarMoved", true);
    LLFloater::handleReshape(rect, by_user);
}

void LLFloaterAeloDollhouse::draw()
{
    static LLCachedControl<bool> roofOff(gSavedSettings, "AeloDollhouseRoofOff", true);
    static LLCachedControl<bool> markers(gSavedSettings, "AeloDollhouseMarkers", true);
    const auto c = AeloRPDraw::colors();
    const LLRect bar = getLocalRect();
    const auto button = [this](const std::string& name) { return getChild<LLButton>(name); };
    auto* play = button("play");
    auto* stopKey = button("stop");
    auto* add = button("add");
    const auto jobs = AeloDollhouseThings::jobs();
    const bool working = AeloDollhouse::walking() || !jobs.empty();
    stopKey->setEnabled(working);
    play->setEnabled(!jobs.empty());
    const auto mode = AeloDollhouseThings::playKey();
    play->setToolTip(std::string(mode == AeloDollhouseThings::Play::Next ? "Go on to the next action" :
        mode == AeloDollhouseThings::Play::Pause ? "Pause the queue" : "Play the queue"));

    // The waiting actions share the room between them.
    const S32 count = S32(jobs.size());
    const S32 even = count ? llmin(170, (queueRight - queueLeft - chipGap * (count - 1)) / count) : 0;
    // The running one gets a little more, for its name.
    const S32 share = count > 1 && count < 5 ? 14 : 0;
    const auto chipWidth = [&](S32 i) { return i ? even - share : even + share * (count - 1); };
    for (S32 i = 0; i < S32(AeloDollhouseThings::mostJobs); ++i)
    {
        auto* chip = button("job_" + std::to_string(i));
        chip->setVisible(i < count);
        if (i >= count) continue;
        const S32 left = queueLeft + (i ? chipWidth(0) + chipGap + (i - 1) * (chipWidth(i) + chipGap) : 0);
        chip->setShape(LLRect(left, bar.mTop - 48, left + chipWidth(i), bar.mTop - 88));
        chip->setToolTip("Take out: " + jobs[size_t(i)].verb);
    }

    AeloRPDraw::card(bar, false, 18.f);
    for (S32 i = 0; i < S32(barKeys.size()); ++i)
        AeloRPDraw::wash(this, button(barKeys[size_t(i)].name),
            i == 0 ? AeloDollhouse::following() : i == 1 ? roofOff() : i == 2 && markers(), 9.f);
    AeloRPDraw::wash(this, add, AeloDollhouseThings::adding(), 9.f);

    const auto round = [&](const LLButton* key, const LLColor4& fill)
    {
        const LLRect& box = key->getRect();
        const bool over = key->getEnabled() && AeloRPDraw::hovered(this, key);
        const LLColor4 tone = (over ? lerp(fill, c.text, .12f) : fill) % (key->getEnabled() ? 1.f : .45f);
        AurexaProfileDraw::rounded(box, F32(box.getHeight()) * .5f, tone, tone);
    };
    const bool live = !jobs.empty();
    round(play, live ? c.accent : c.raised);
    round(stopKey, c.raised);

    for (S32 i = 0; i < count; ++i)
    {
        const auto* chip = button("job_" + std::to_string(i));
        const LLColor4 fill = i == 0 ? c.soft : AeloRPDraw::hovered(this, chip) ? c.hover : c.raised;
        AurexaProfileDraw::rounded(chip->getRect(), 11.f, fill, fill);
    }
    LLFloater::draw();

    const S32 left = getChildView("portrait")->getRect().mRight + 12, room = 208 - left;
    LLAvatarName name;
    const std::string who = LLAvatarNameCache::get(gAgent.getID(), &name) ? name.getDisplayName() : std::string("You");
    AeloRPDraw::text(who, left, bar.mTop - 42, c.text, true, room, 0, false);
    AeloRPDraw::text(AeloDollhouse::status(), left, bar.mTop - 62, working ? c.good : c.muted, false, room);
    for (const S32 line : {218, 600}) gl_rect_2d(line, bar.mTop - 18, line + 1, bar.mBottom + 18, c.rim);

    AeloRPDraw::text(count ? "Action queue  " + std::to_string(count) : std::string("Action queue"), queueLeft, bar.mTop - 26,
        c.muted, true, 180);
    const LLRect& addBox = add->getRect();
    const LLColor4 addInk = AeloDollhouseThings::adding() ? c.accent : c.text;
    AeloRPDraw::icon(addIcon, LLRect(addBox.mLeft + 8, addBox.getCenterY() + 8, addBox.mLeft + 24, addBox.getCenterY() - 8), addInk);
    AeloRPDraw::text("Add to queue", addBox.mLeft + 30, addBox.getCenterY(), addInk, false, addBox.getWidth() - 34);
    if (!count)
    {
        AeloRPDraw::text("Click the floor to walk. Double-click to run.", queueLeft, bar.mTop - 60, c.text, false, queueRight - queueLeft);
        AeloRPDraw::text(markers() ? "Click a marker to choose what to do there." : "Turn markers on to see what you can use.",
            queueLeft, bar.mTop - 77, c.muted, false, queueRight - queueLeft);
    }
    for (S32 i = 0; i < count; ++i)
    {
        const auto* chip = button("job_" + std::to_string(i));
        const LLRect& box = chip->getRect();
        const bool over = AeloRPDraw::hovered(this, chip);
        const auto& job = jobs[size_t(i)];
        const S32 width = box.getWidth();
        if (width < 78)
        {
            AeloRPDraw::icon(over ? crossIcon : job.icon, inBox(box, 10), c.text);
            continue;
        }
        AeloRPDraw::icon(job.icon, LLRect(box.mLeft + 10, box.getCenterY() + 9, box.mLeft + 28, box.getCenterY() - 9), i == 0 ? c.accent : c.text);
        AeloRPDraw::text(job.verb, box.mLeft + 34, box.getCenterY(), c.text, i == 0, width - 34 - 24);
        AeloRPDraw::icon(crossIcon, LLRect(box.mRight - 22, box.getCenterY() + 7, box.mRight - 8, box.getCenterY() - 7), over ? c.text : c.muted);
    }

    for (const auto& key : barKeys) AeloRPDraw::icon(key.icon, inBox(button(key.name)->getRect(), 9), c.text);
    AeloRPDraw::icon(mode == AeloDollhouseThings::Play::Next ? nextIcon : mode == AeloDollhouseThings::Play::Pause ? pauseIcon : playIcon,
        inBox(play->getRect(), 11), live ? c.on : c.muted, 2.f);
    AeloRPDraw::icon(stopIcon, inBox(stopKey->getRect(), 10), working ? c.text : c.muted, 2.f);
    AeloRPDraw::primary(this, button("done"), "Done");
}
