/** A game pad that plays like a game. SPDX-License-Identifier: LGPL-2.1-only
 *
 * The base viewer reads every pad through SDL and turns it into actions
 * (LLGameControl). Once a frame, before LLAgent acts on them, play() makes
 * them Aelo's: the right stick swings the camera around you and you walk
 * where it looks, Y uses what is in the middle of your view, the rows of
 * Controller settings (jump, crouch, fly, run, first person) work on any pad,
 * the D-pad's sides lean the camera over a shoulder, holding View starts the
 * fly cam, and the pad buzzes when you land, bump into something, take off,
 * cross into another region or get a message. With "Move my avatar" off the
 * pad is for the fly cam only. Menu, LB, RB and D-pad down open the game menu, the wheels and
 * your phone (llaelopadmenu.cpp). A layer behind every window shows what Y would do, with the
 * button drawn the way it is printed on your pad. The rules are in
 * llaelopadgamepolicy.h, and none of this holds up quitting. */
#include "llviewerprecompiledheaders.h"
#include "llaelopadgame.h"
#include "llaelopadgamepolicy.h"
#include "llaelopadmenu.h"
#include "llaelopadmenupolicy.h"
#include "llaelodollhouse.h"
#include "llaeloflycam.h"
#include "llaeloflycambar.h"
#include "llaeloflycampad.h"
#include "llaelomonoglide.h"
#include "llaelomotion.h"
#include "llaelophotostudio.h"
#include "llaelosmartcamera.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llfloateraurexarp.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llimview.h"
#include "llrootview.h"
#include "llselectmgr.h"
#include "lltool.h"
#include "lltoolmgr.h"
#include "lltoolpie.h"
#include "llviewercontrol.h"
#include "llviewerjoystick.h"
#include "llviewerobject.h"
#include "llviewerregion.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "rpcreatormode/llrpcreatordraw.h"
#include "SDL3/SDL_gamepad.h"
#include <algorithm>
#include <cmath>
#include <string>

static_assert(int(AeloPadGame::South) == int(LLGameControl::BUTTON_SOUTH) && int(AeloPadGame::North) == int(LLGameControl::BUTTON_NORTH)
    && int(AeloPadGame::Select) == int(LLGameControl::BUTTON_SELECT) && int(AeloPadGame::LeftStick) == int(LLGameControl::BUTTON_LEFT_STICK)
    && int(AeloPadGame::RightShoulder) == int(LLGameControl::BUTTON_RIGHT_SHOULDER) && int(AeloPadGame::DpadRight) == int(LLGameControl::BUTTON_DPAD_RIGHT),
    "the pad's buttons are in the base viewer's order");
static_assert(int(AeloPadGame::RightY) == int(LLGameControl::AXIS_RIGHTY) && int(AeloPadGame::RightTrigger) == int(LLGameControl::AXIS_RIGHT_TRIGGER),
    "the pad's axes are in the base viewer's order");
static_assert(AeloPadGame::ClickSit == CLICK_ACTION_SIT && AeloPadGame::ClickPay == CLICK_ACTION_PAY && AeloPadGame::ClickOpenMedia == CLICK_ACTION_OPEN_MEDIA
    && AeloPadGame::ClickZoom == CLICK_ACTION_ZOOM && AeloPadGame::ClickIgnore == CLICK_ACTION_IGNORE, "click actions as the server numbers them");

// lltoolpie.cpp: the click action a left click on this ends up with, its own or its root's.
U8 final_click_action(LLViewerObject* obj);

namespace
{
using Pad = LLGameControl;

// ---- the camera while it is Aelo's
F32 sSwing = 0.f;                   // radians it has swung around you from straight behind
F32 sLean = 0.f;                    // metres it leans over a shoulder now, gliding to where the D-pad put it
F32 sTurning = 0.f, sNodding = 0.f; // the right stick, feathered
U32 sCameraFrame = ~0u;
bool sCameraLive = false;
U32 sSteerFrame = ~0u;              // the frame the left stick last walked you
bool sRunByStick = false;           // the stick, not Always run, has you running

// ---- the buttons
U32 sBefore = 0u;
unsigned sTriggers = 0u; // the triggers that are down, as Controller settings' buttons
AeloPadGame::Hold sHold;

// ---- whose turn it is
AeloPadGame::Turns sTurns;
LLCoordGL sMouse;
bool sMouseKnown = false;

// ---- the use button
struct Target
{
    AeloPadGame::Verb verb = AeloPadGame::Nothing;
    LLUUID who;       // the person whose profile it opens
    std::string name; // their name, once it is known
};
Target sTarget;
F64 sNextLook = 0.;
bool sUseDown = false; // a click is held on the world
LLCoordGL sUseAt;
F64 sUsedAt = -10.;    // when Y last did something, for the prompt's press

// ---- the buzz
AeloPadGame::Fall sFall;
AeloPadGame::Bump sBump;
bool sWasFlying = false, sFlyKnown = false;
LLUUID sRegion;
F64 sQuietUntil = 0., sSecondTapAt = -1.;
bool sMessage = false;
boost::signals2::connection sMessages;

// ---- the controls card: the first time the pad plays in a session
F64 sCardFrom = -1.;

// Controller settings: "Move my avatar with the controller". Off, the pad is for the fly cam only.
bool movesAvatar()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloPadAvatar", true);
    return on();
}

bool cameraLive()
{
    const U32 frame = LLFrameTimer::getFrameCount();
    if (frame == sCameraFrame) return sCameraLive;
    sCameraFrame = frame;
    static LLCachedControl<bool> game(gSavedSettings, "AeloPadGameCamera", true);
    sCameraLive = game() && movesAvatar() && AeloPadGame::owns() && isAgentAvatarValid() && !gAgentAvatarp->isSitting()
        && gAgentCamera.cameraThirdPerson() && gAgentCamera.getFocusOnAvatar() && !gAgentCamera.isAurexaTracking()
        && !AeloFlycam::active() && !AeloPhoto::cameraMode() && !AeloDollhouse::active() && !AeloMono::Glide::engaged()
        && !AeloSmartCamera::enabled() // it frames you its own way: the pad leaves it the classic controls
        && !LLViewerJoystick::getInstance()->getOverrideCamera() && !LLToolMgr::getInstance()->inBuildMode();
    if (!sCameraLive)
    {
        sSwing = sLean = 0.f;
        sTurning = sNodding = 0.f;
    }
    return sCameraLive;
}

F32 facing()
{
    const LLVector3& at = gAgent.getAtAxis();
    return AeloPadGame::heading(at.mV[VX], at.mV[VY]);
}

// ---- the buzz
void shake(const AeloPadGame::Buzz& b)
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloPadVibration", true);
    static LLCachedControl<F32> strength(gSavedSettings, "AeloPadVibrationStrength", 1.f);
    if (!on() || !gFocusMgr.getAppHasFocus() || !AeloPadGame::padsTurn(sTurns)) return;
    const AeloPadGame::Buzz shaken = AeloPadGame::scaled(b, strength());
    if (!shaken.any()) return;
    for (const Pad::Device& device : Pad::getDevices())
    {
        if (SDL_Gamepad* pad = SDL_GetGamepadFromID(SDL_JoystickID(device.getJoystickID())))
        {
            SDL_RumbleGamepad(pad, AeloPadGame::motor(shaken.low), AeloPadGame::motor(shaken.high), Uint32(shaken.ms));
        }
    }
}

void hookMessages()
{
    if (sMessages.connected() || !LLIMModel::instanceExists()) return;
    sMessages = LLIMModel::getInstance()->addNewMsgCallback([](const LLSD& said)
    {
        // Someone wrote to you alone: not your own words, not a group, not the region.
        const LLUUID from = said["from_id"].asUUID();
        if (from.isNull() || from == gAgent.getID() || said["is_region_msg"].asBoolean()) return;
        if (said["session_type"].asInteger() != LLIMModel::LLIMSession::P2P_SESSION) return;
        sMessage = true;
    });
}

void buzzes(bool pushing, F32 dt, F64 now)
{
    if (sSecondTapAt > 0. && now >= sSecondTapAt)
    {
        sSecondTapAt = -1.;
        shake(AeloPadGame::crossing());
    }
    if (sMessage)
    {
        sMessage = false;
        shake(AeloPadGame::message());
    }
    if (!isAgentAvatarValid()) return;
    // Into the next region on foot or in flight; a teleport is its own news.
    if (gAgent.getTeleportState() != LLAgent::TELEPORT_NONE) sQuietUntil = now + 4.;
    if (const LLViewerRegion* region = gAgent.getRegion())
    {
        const LLUUID& id = region->getRegionID();
        if (sRegion.notNull() && id != sRegion && now > sQuietUntil)
        {
            shake(AeloPadGame::crossing());
            sSecondTapAt = now + AeloPadGame::kSecondTap;
        }
        sRegion = id;
    }
    const LLVector3 velocity = gAgent.getVelocity();
    const F32 fall = AeloPadGame::landed(sFall, gAgentAvatarp->mInAir, velocity.mV[VZ]);
    if (fall > 0.f) shake(AeloPadGame::landing(fall));
    const bool flying = gAgent.getFlying();
    if (sFlyKnown && flying && !sWasFlying) shake(AeloPadGame::takeOff());
    sWasFlying = flying;
    sFlyKnown = true;
    const F32 across = std::sqrt(velocity.mV[VX] * velocity.mV[VX] + velocity.mV[VY] * velocity.mV[VY]);
    if (AeloPadGame::bumped(sBump, across, pushing, dt, now)) shake(AeloPadGame::bump());
}

// ---- whose turn it is
void notice(U32 down, const F32 axes[6], F64 now)
{
    if (AeloPadGame::touched(down, axes)) sTurns.pad = now;
    if (!gViewerWindow) return;
    const LLCoordGL mouse = gViewerWindow->getCurrentMouse();
    const bool moved = sMouseKnown && (std::abs(mouse.mX - sMouse.mX) > 2 || std::abs(mouse.mY - sMouse.mY) > 2);
    sMouse = mouse;
    sMouseKnown = true;
    const bool clicked = gViewerWindow->getLeftMouseDown() || gViewerWindow->getRightMouseDown();
    // Keys walking, turning or flying you: read before the pad adds anything this frame.
    constexpr U32 kKeys = AGENT_CONTROL_AT_POS | AGENT_CONTROL_AT_NEG | AGENT_CONTROL_LEFT_POS | AGENT_CONTROL_LEFT_NEG
        | AGENT_CONTROL_UP_POS | AGENT_CONTROL_UP_NEG | AGENT_CONTROL_YAW_POS | AGENT_CONTROL_YAW_NEG;
    const bool keys = (gAgent.getControlFlags() & kKeys) != 0;
    if (((moved || clicked) && AeloPadGame::mouseCounts(sTurns, now)) || keys) sTurns.other = now;
}

// ---- running
void stopRunning()
{
    if (sRunByStick && !gAgent.getAlwaysRun() && gAgent.getRunning())
    {
        gAgent.clearRunning();
        gAgent.sendWalkRun(false);
    }
    sRunByStick = false;
}

void running(F32 push)
{
    const bool always = gAgent.getAlwaysRun(), was = gAgent.getRunning();
    const bool want = AeloPadGame::runs(was, push, always);
    if (want != was)
    {
        if (want) gAgent.setRunning();
        else gAgent.clearRunning();
        gAgent.sendWalkRun(want);
    }
    sRunByStick = want && !always;
}

// ---- the buttons Aelo answers itself
// The buttons Controller settings gives its avatar rows, as the base viewer numbers them.
unsigned rowButtons(const AeloPad::Config& set)
{
    unsigned out = 0u;
    for (const AeloPad::Action action : {AeloPad::Jump, AeloPad::Crouch, AeloPad::ToggleFly, AeloPad::ToggleRun, AeloPad::Mouselook})
        out |= AeloPadGame::sdl(AeloPad::kBits[AeloPad::button(set.button[action])]);
    return out;
}

int glyphFor(const AeloPad::Config& set, AeloPad::Action action)
{
    const int button = AeloPad::button(set.button[action]);
    if (button == AeloPad::LeftTrigger) return AeloPadGame::GlyphLeftTrigger;
    if (button == AeloPad::RightTrigger) return AeloPadGame::GlyphRightTrigger;
    return AeloPadGame::glyphOf(AeloPad::kBits[AeloPad::button(set.button[action])]);
}

// The base viewer flies you up and down on the triggers. One with a job of its own on foot stops doing that.
void quietTriggers(const AeloPad::Config& set, Pad::AgentActions& actions, const F32 axes[6], U32 down, Pad::AgentControlMode mode)
{
    for (const AeloPad::Button which : {AeloPad::LeftTrigger, AeloPad::RightTrigger})
    {
        const bool right = which == AeloPad::RightTrigger;
        if (axes[right ? 5 : 4] <= 0.f || !AeloPad::busy(set, which, false)) continue;
        // The right one goes up, unless the base viewer's settings have the pair turned round.
        const bool up = right != Pad::getAxisInvert(Pad::getModeName(mode), "Fly up/down");
        // Its jump or crouch button is held too: that stays.
        if (down & AeloPadGame::bit(up ? AeloPadGame::South : AeloPadGame::East)) continue;
        actions.mControlFlags &= ~U32(up ? AGENT_CONTROL_UP_POS : AGENT_CONTROL_UP_NEG);
    }
}

void buttons(const AeloPad::Config& set, unsigned padFresh, U32 fresh, bool held, Pad::AgentControlMode mode)
{
    if (mode == Pad::CONTROL_MODE_CURSOR) return;
    // Controller settings' rows, on whatever buttons you gave them there.
    if (AeloPad::hit(set, AeloPad::ToggleFly, padFresh) && !held && !gAgentAvatarp->isSitting())
    {
        gAgent.setFlying(!gAgent.getFlying());
    }
    if (AeloPad::hit(set, AeloPad::ToggleRun, padFresh))
    {
        if (gAgent.getAlwaysRun())
        {
            gAgent.clearAlwaysRun();
            gAgent.clearRunning();
        }
        else
        {
            gAgent.setAlwaysRun();
            gAgent.setRunning();
        }
        gAgent.sendWalkRun(gAgent.getAlwaysRun());
    }
    if (AeloPad::hit(set, AeloPad::Mouselook, padFresh))
    {
        // Through your own eyes, and back.
        if (gAgentCamera.cameraMouselook()) gAgentCamera.changeCameraToDefault();
        else gAgentCamera.changeCameraToMouselook();
    }
    // The D-pad's sides: the camera over a shoulder.
    const int step = ((fresh & AeloPadGame::bit(AeloPadGame::DpadRight)) ? 1 : 0) - ((fresh & AeloPadGame::bit(AeloPadGame::DpadLeft)) ? 1 : 0);
    if (step && cameraLive()) gSavedSettings.setS32("AeloPadShoulder", AeloPadGame::shoulder(gSavedSettings.getS32("AeloPadShoulder"), step));
}

// ---- the camera and walking. True while the stick walks you.
bool steer(Pad::AgentActions& actions, bool held, Pad::AgentControlMode mode, const unsigned short* half, int count, F32 dt)
{
    static LLCachedControl<S32> leaning(gSavedSettings, "AeloPadShoulder", 0);
    static LLCachedControl<bool> upsideDown(gSavedSettings, "AeloFlycamInvertY", false);
    if (held || mode != Pad::CONTROL_MODE_AVATAR || !cameraLive())
    {
        stopRunning();
        return false;
    }
    sSteerFrame = LLFrameTimer::getFrameCount();
    const F32 lean = AeloPadGame::kShoulder * F32(llclamp(S32(leaning), -1, 1));
    sLean = AeloMotion::reduced() ? lean : sLean + (lean - sLean) * llmin(1.f, dt * 7.f);
    // The base viewer's walking and turning are Aelo's now. Jumping,
    // crouching and flying up and down stay as they are.
    constexpr U32 kWalking = AGENT_CONTROL_AT_POS | AGENT_CONTROL_AT_NEG | AGENT_CONTROL_LEFT_POS | AGENT_CONTROL_LEFT_NEG
        | AGENT_CONTROL_YAW_POS | AGENT_CONTROL_YAW_NEG | AGENT_CONTROL_PITCH_POS | AGENT_CONTROL_PITCH_NEG
        | AGENT_CONTROL_FAST_AT | AGENT_CONTROL_FAST_LEFT;
    actions.mControlFlags &= ~kWalking;
    actions.mYawAmplitude = actions.mPitchAmplitude = 0.f;

    // The right stick swings the camera around you and over you.
    const AeloPad::Mode& walk = AeloFlycamPad::config().avatar;
    const F32 right = AeloPad::shaped(AeloPadGame::stick(half, count, AeloPadGame::RightX),
        llmin(walk.rest[AeloPad::Yaw], AeloPadGame::kCameraRest), 1.f);
    const F32 up = AeloPad::shaped(-AeloPadGame::stick(half, count, AeloPadGame::RightY),
        llmin(walk.rest[AeloPad::Pitch], AeloPadGame::kCameraRest), 1.f);
    sTurning = AeloPad::feathered(sTurning, right, dt, walk.feather);
    sNodding = AeloPad::feathered(sNodding, up, dt, walk.feather);
    // The base viewer's Slow to Fast turn speed counts too.
    const F32 quick = LLGameControl::getSpeedFactor(LLGameControl::getModeName(LLGameControl::CONTROL_MODE_AVATAR));
    sSwing = AeloPadGame::wrap(sSwing + AeloPadGame::swing(sTurning, walk.scale[AeloPad::Yaw] * quick, dt));
    if (std::fabs(sNodding) > .01f)
    {
        gAgentCamera.cameraOrbitOver(AeloPadGame::nod(sNodding, walk.scale[AeloPad::Pitch] * quick, dt, upsideDown));
    }

    // The left stick: turn to the way you push, as the camera sees it, and walk.
    const AeloPadGame::Push push = AeloPadGame::pushed(
        AeloPadGame::stick(half, count, AeloPadGame::LeftX) * llclamp(walk.scale[AeloPad::Sideways], -1.f, 1.f),
        -AeloPadGame::stick(half, count, AeloPadGame::LeftY) * llclamp(walk.scale[AeloPad::Forward], -1.f, 1.f),
        llmax(walk.rest[AeloPad::Sideways], walk.rest[AeloPad::Forward]));
    if (push.size <= 0.f)
    {
        stopRunning();
        return false;
    }
    const F32 before = facing();
    const F32 wished = AeloPadGame::wish(before + sSwing, push);
    gAgent.yaw(AeloPadGame::turn(before, wished, dt));
    const F32 after = facing();
    // What your avatar turned, the camera did not: it stays where it looks.
    sSwing = AeloPadGame::kept(sSwing, AeloPadGame::wrap(after - before));
    if (!AeloPadGame::walks(after, wished)) return false; // still turning about
    gAgent.moveAt(1, false);
    running(push.size);
    return true;
}

// ---- the use button
Target judge(const LLPickInfo& pick)
{
    Target found;
    LLViewerObject* object = pick.getObject();
    if (!object || object->isDead() || pick.mPickType != LLPickInfo::PICK_OBJECT) return found;
    LLViewerObject* root = object->getRootEdit();
    LLVOAvatar* wearer = object->isAvatar() ? static_cast<LLVOAvatar*>(object) : (object->isAttachment() ? object->getAvatar() : nullptr);
    AeloPadGame::Thing thing;
    thing.person = object->isAvatar();
    thing.worn = !thing.person && object->isAttachment();
    thing.you = wearer && wearer->isSelf();
    thing.hud = object->isHUDAttachment();
    thing.click = final_click_action(object);
    thing.touchable = object->flagHandleTouch() || (root && root->flagHandleTouch());
    thing.takesMoney = object->flagTakesMoney() || (root && root->flagTakesMoney());
    thing.opens = root && root->allowOpen();
    thing.sitting = gAgentAvatarp->isSitting();
    thing.away = F32((pick.mPosGlobal - gAgent.getPositionGlobal()).length());
    found.verb = AeloPadGame::verb(thing);
    if (found.verb == AeloPadGame::Profile && wearer)
    {
        found.who = wearer->getID();
        LLAvatarName name;
        if (LLAvatarNameCache::get(found.who, &name)) found.name = name.getDisplayName();
    }
    return found;
}

LLCoordGL middle()
{
    const LLRect view = gViewerWindow->getWorldViewRectScaled();
    return LLCoordGL(view.getCenterX(), view.getCenterY());
}

// What is in the middle of your view: looked for a few times a second, and once more as Y goes down.
void look(F64 now, bool atOnce)
{
    if (!atOnce && now < sNextLook) return;
    sNextLook = now + AeloPadGame::kLookEvery;
    sTarget = Target();
    if (LLToolMgr::getInstance()->getCurrentTool() != LLToolPie::getInstance()) return;
    // As a click does: something see-through that answers clicks first, then what you see.
    for (const bool seeThrough : {true, false})
    {
        LLPickInfo pick(middle(), MASK_NONE, seeThrough, false, false, false, false, false, nullptr);
        pick.fetchResults();
        Target found = judge(pick);
        if (found.verb != AeloPadGame::Nothing)
        {
            sTarget = found;
            return;
        }
    }
}

void release()
{
    if (!sUseDown) return;
    sUseDown = false;
    if (LLTool* tool = LLToolMgr::getInstance()->getCurrentTool()) tool->handleAnyMouseClick(sUseAt.mX, sUseAt.mY, MASK_NONE, CLICK_LEFT, false);
}

void use(F64 now)
{
    if (sTarget.verb == AeloPadGame::Nothing) return;
    sUsedAt = now;
    if (sTarget.verb == AeloPadGame::Profile)
    {
        LLAvatarActions::showProfile(sTarget.who);
        return;
    }
    LLTool* tool = LLToolMgr::getInstance()->getCurrentTool();
    if (tool != LLToolPie::getInstance()) return;
    // A left click in the middle of the view, straight to the world: a window in the way never takes it.
    release();
    sUseAt = middle();
    tool->handleAnyMouseClick(sUseAt.mX, sUseAt.mY, MASK_NONE, CLICK_LEFT, true);
    sUseDown = true;
}

void uses(U32 fresh, U32 down, F64 now, Pad::AgentControlMode mode)
{
    if (sUseDown && !(down & AeloPadGame::bit(AeloPadGame::North))) release();
    const bool can = AeloPadGame::padsTurn(sTurns) && gFocusMgr.getAppHasFocus()
        && (mode == Pad::CONTROL_MODE_AVATAR || mode == Pad::CONTROL_MODE_MOUSELOOK || mode == Pad::CONTROL_MODE_CAPTIVE);
    if (!can)
    {
        sTarget = Target();
        return;
    }
    const bool pressed = (fresh & AeloPadGame::bit(AeloPadGame::North)) != 0;
    look(now, pressed);
    if (pressed) use(now);
}

// ---- on screen: what Y does, and the controls card
int padFamily()
{
    static U32 frame = ~0u;
    static int family = AeloPadGame::Xbox;
    if (frame == LLFrameTimer::getFrameCount()) return family;
    frame = LLFrameTimer::getFrameCount();
    family = AeloPadGame::Xbox;
    for (const Pad::Device& device : Pad::getDevices())
    {
        if (SDL_Gamepad* pad = SDL_GetGamepadFromID(SDL_JoystickID(device.getJoystickID())))
        {
            switch (SDL_GetGamepadType(pad))
            {
            case SDL_GAMEPAD_TYPE_PS3:
            case SDL_GAMEPAD_TYPE_PS4:
            case SDL_GAMEPAD_TYPE_PS5:
                family = AeloPadGame::PlayStation;
                break;
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
                family = AeloPadGame::Nintendo;
                break;
            default:
                break;
            }
            break;
        }
    }
    return family;
}

void shapeOf(AeloPadGame::Shape shape, F32 x, F32 y, F32 r, const LLColor4& ink)
{
    const F32 k = r * .42f, w = llmax(1.5f, r * .16f);
    switch (shape)
    {
    case AeloPadGame::Cross:
        RPCreatorDraw::line(x - k, y - k, x + k, y + k, w, ink);
        RPCreatorDraw::line(x - k, y + k, x + k, y - k, w, ink);
        break;
    case AeloPadGame::Circle:
        RPCreatorDraw::arc(x, y, r * .44f, 1.f, w, ink);
        break;
    case AeloPadGame::Square:
    {
        const F32 s = k * .9f;
        RPCreatorDraw::line(x - s, y - s, x + s, y - s, w, ink);
        RPCreatorDraw::line(x + s, y - s, x + s, y + s, w, ink);
        RPCreatorDraw::line(x + s, y + s, x - s, y + s, w, ink);
        RPCreatorDraw::line(x - s, y + s, x - s, y - s, w, ink);
        break;
    }
    case AeloPadGame::Triangle:
    {
        const F32 tx = x, ty = y + r * .48f, lx = x - r * .46f, ly = y - r * .3f, rx = x + r * .46f;
        RPCreatorDraw::line(tx, ty, lx, ly, w, ink);
        RPCreatorDraw::line(lx, ly, rx, ly, w, ink);
        RPCreatorDraw::line(rx, ly, tx, ty, w, ink);
        break;
    }
    default:
        break;
    }
}

// One button the way it is printed on your pad, centred on x, y. Gives back how wide it was drawn.
S32 keyArt(int which, S32 x, S32 y, S32 size, F32 alpha, F32 press = 0.f)
{
    const AeloRPDraw::Colors c = AeloRPDraw::colors();
    const int family = padFamily();
    const F32 r = F32(size) * .5f * (1.f - .12f * press);
    const LLColor4 dark(.07f, .08f, .10f, alpha);
    if (which == AeloPadGame::GlyphDpad)
    {
        // A cross; its sides lit, as those are the ones that do something.
        const S32 arm = ll_round(r), thick = llmax(4, size / 3);
        AeloRPDraw::rounded(LLRect(x - thick / 2, y + arm, x + thick / 2, y - arm), 2.f, c.text % (.4f * alpha), c.text % (.4f * alpha));
        AeloRPDraw::rounded(LLRect(x - arm, y + thick / 2, x + arm, y - thick / 2), 2.f, c.text % (.95f * alpha), c.text % (.95f * alpha));
        return size;
    }
    const char* name = AeloPadGame::label(family, which);
    const AeloPadGame::Shape shape = AeloPadGame::shape(family, which);
    const AeloPadGame::Tint tint = AeloPadGame::tint(family, which);
    const bool round = which <= AeloPadGame::GlyphNorth;
    const S32 tall = ll_round(r * 2.f);
    const S32 wide = round ? tall : llmax(tall, AeloRPDraw::textWidth(name, true) + 12);
    const LLRect box(x - wide / 2, y + tall / 2, x - wide / 2 + wide, y + tall / 2 - tall);
    if (shape != AeloPadGame::Letters)
    {
        // PlayStation: a dark button with its shape in colour.
        AeloRPDraw::rounded(box, r, dark, dark);
        shapeOf(shape, F32(x), F32(y), r, LLColor4(tint.r, tint.g, tint.b, alpha));
    }
    else if (tint.own)
    {
        // Xbox: the letter on its own colour.
        const LLColor4 fill(tint.r, tint.g, tint.b, alpha);
        AeloRPDraw::rounded(box, r, fill, fill);
        AeloRPDraw::text(name, x, y, dark, true, wide, 1);
    }
    else
    {
        // Everything else wears the theme: its ink as the key, its surface as the writing.
        AeloRPDraw::rounded(box, r, c.text % (.92f * alpha), c.text % (.92f * alpha));
        AeloRPDraw::text(name, x, y, c.surface % alpha, true, wide, 1);
    }
    return wide;
}

class PadLayer final : public LLRPCreatorPane
{
public:
    void draw() override
    {
        if (const auto* parent = getParent(); parent && getRect() != parent->getLocalRect()) setShape(parent->getLocalRect());
        LLRPCreatorPane::draw();
    }

protected:
    // Nothing here takes a click: it is all the world's.
    bool solid() const override { return false; }
    void paint() override
    {
        static LLCachedControl<bool> prompts(gSavedSettings, "AeloPadPrompts", true);
        const F64 now = LLFrameTimer::getElapsedSeconds();
        const bool showing = prompts() && movesAvatar() && AeloPadGame::owns() && AeloPadGame::padsTurn(sTurns)
            && gViewerWindow && gViewerWindow->getUIVisibility() && !AeloFlycam::active() && !AeloPadMenu::open();
        const bool aimed = showing && sTarget.verb != AeloPadGame::Nothing;
        if (aimed)
        {
            mSays = AeloPadGame::kVerbNames[sTarget.verb];
            if (sTarget.verb == AeloPadGame::Profile && !sTarget.name.empty()) mSays += "  \xC2\xB7  " + sTarget.name;
        }
        const F32 shown = ease("use", aimed ? 1.f : 0.f);
        if (shown > .01f && !mSays.empty()) prompt(shown, now);
        const bool card = showing && sCardFrom >= 0. && now - sCardFrom < AeloPadGame::kCardFor;
        const F32 open = ease("card", card ? 1.f : 0.f);
        if (open > .01f) controls(open);
    }

private:
    std::string mSays;

    // A ring where you look closes in on what Y will use, and under it the
    // button and what it does.
    void prompt(F32 shown, F64 now)
    {
        const AeloRPDraw::Colors c = AeloRPDraw::colors();
        const LLCoordGL at = middle();
        RPCreatorDraw::arc(F32(at.mX), F32(at.mY), 8.f + (1.f - shown) * 10.f, 1.f, 2.f, c.text % (.75f * shown));
        RPCreatorDraw::arc(F32(at.mX), F32(at.mY), 1.5f, 1.f, 3.f, c.text % (.9f * shown));
        const F32 press = llclamp(F32(1. - (now - sUsedAt) / .25), 0.f, 1.f);
        const S32 size = 26, gap = 9, edge = 12;
        const S32 words = AeloRPDraw::textWidth(mSays, true, false);
        const S32 wide = edge + size + gap + words + edge + 4;
        const S32 top = at.mY - 44 - ll_round((1.f - shown) * 8.f), bottom = top - 38;
        const LLRect chip(at.mX - wide / 2, top, at.mX - wide / 2 + wide, bottom);
        AeloRPDraw::card(chip, false, 19.f, shown);
        const S32 y = (top + bottom) / 2;
        keyArt(AeloPadGame::GlyphNorth, chip.mLeft + edge + size / 2, y, size, shown, press);
        AeloRPDraw::text(mSays, chip.mLeft + edge + size + gap, y, c.text % shown, true, words + 4, 0, false);
    }

    // What every button does, for a few seconds the first time the pad plays,
    // each on the button Controller settings gives it.
    void controls(F32 open)
    {
        static LLCachedControl<bool> game(gSavedSettings, "AeloPadGameCamera", true);
        const AeloPad::Config& set = AeloFlycamPad::config();
        AeloPadGame::Mapped mapped;
        static LLCachedControl<bool> menus(gSavedSettings, "AeloPadMenus", true);
        mapped.jump = glyphFor(set, AeloPad::Jump);
        mapped.crouch = glyphFor(set, AeloPad::Crouch);
        mapped.fly = glyphFor(set, AeloPad::ToggleFly);
        mapped.run = glyphFor(set, AeloPad::ToggleRun);
        mapped.firstPerson = glyphFor(set, AeloPad::Mouselook);
        mapped.flycam = glyphFor(set, AeloPad::ToggleFlycam);
        mapped.camera = game() && !AeloSmartCamera::enabled();
        mapped.menus = menus();
        AeloPadGame::Row rows[AeloPadGame::kMostRows];
        const int count = AeloPadGame::card(mapped, rows);
        const AeloRPDraw::Colors c = AeloRPDraw::colors();
        const LLRect view = gViewerWindow->getWorldViewRectScaled();
        constexpr S32 kRow = 28, kWide = 420, kHead = 36, kColumn = 64;
        const S32 tall = kHead + count * kRow + 12;
        const S32 left = view.mLeft + 18 - ll_round((1.f - open) * 24.f), top = view.getCenterY() + tall / 2;
        const LLRect box(left, top, left + kWide, top - tall);
        AeloRPDraw::card(box, false, 18.f, open);
        AeloRPDraw::text("Your controller", left + 16, top - 20, c.text % open, true, kWide - 32, 0, false);
        for (int i = 0; i < count; ++i)
        {
            const S32 y = top - kHead - kRow * i - kRow / 2;
            keyArt(rows[i].key, left + 16 + kColumn / 2, y, 22, open);
            AeloRPDraw::text(rows[i].says, left + 16 + kColumn + 8, y, c.text % open, false, kWide - kColumn - 40, 0, true);
        }
    }
};

LLHandle<LLView> sLayer;

void ensureLayer()
{
    if (sLayer.get() || !gViewerWindow) return;
    LLView* root = gViewerWindow->getRootView();
    if (!root) return;
    auto* layer = new PadLayer;
    layer->setName("aelo_pad_game");
    layer->setRect(root->getLocalRect());
    layer->setFollowsAll();
    // Behind every window and the HUD, in front of the world: it never covers what you opened.
    root->addChildInBack(layer);
    sLayer = layer->getHandle();
}

// A pad the base viewer reads, and you did not tell Aelo to leave pads alone.
bool connected()
{
    static LLCachedControl<std::string> device(gSavedSettings, "AeloFlycamInputDevice", std::string("auto"));
    return device() != "keyboard" && LLGameControl::isInitialized() && LLGameControl::isEnabled();
}

// Nothing of Aelo's is going on with the pad.
void rest()
{
    release();
    sTarget = Target();
    sHold = AeloPadGame::Hold();
    stopRunning();
}

// The game menu, the wheels and the pad in windows. True while they have the pad.
bool menusHave(U32 down, U32 fresh, const unsigned short* half, int count, F32 dt, F64 now, Pad::AgentControlMode mode,
    const AeloPad::Config& set)
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloPadMenus", true);
    if (!on())
    {
        AeloPadMenu::close();
        return false;
    }
    AeloPadMenu::Pad pad;
    pad.down = down;
    pad.fresh = fresh;
    pad.half = half;
    pad.count = count;
    pad.dt = dt;
    pad.now = now;
    pad.mode = mode == Pad::CONTROL_MODE_AVATAR ? AeloPadMenu::Walking
        : mode == Pad::CONTROL_MODE_MOUSELOOK ? AeloPadMenu::FirstPerson
        : mode == Pad::CONTROL_MODE_CAPTIVE ? AeloPadMenu::Seated
        : mode == Pad::CONTROL_MODE_CURSOR ? AeloPadMenu::Pointer : AeloPadMenu::Elsewhere;
    pad.grabbed = gAgent.anyControlGrabbed();
    pad.taken = rowButtons(set) | AeloPadGame::sdl(AeloPad::kBits[AeloPad::button(set.button[AeloPad::ToggleFlycam])]);
    return AeloPadMenu::play(pad);
}
}

S32 AeloPadKit::drawKey(int glyph, S32 x, S32 y, S32 size, F32 alpha, F32 press)
{
    return keyArt(glyph, x, y, size, alpha, press);
}

S32 AeloPadKit::keyWidth(int glyph, S32 size)
{
    // As keyArt() measures it at rest.
    if (glyph == AeloPadGame::GlyphDpad || glyph <= AeloPadGame::GlyphNorth) return size;
    return llmax(size, AeloRPDraw::textWidth(AeloPadGame::label(padFamily(), glyph), true) + 12);
}

void AeloPadKit::buzz(const AeloPadGame::Buzz& b)
{
    shake(b);
}

bool AeloPadKit::padsTurn()
{
    return AeloPadGame::padsTurn(sTurns);
}

void AeloPadKit::touchedNow()
{
    sTurns.pad = LLFrameTimer::getElapsedSeconds();
}

bool AeloPadGame::owns()
{
    // Exactly when the base viewer acts on the pad this frame (LLAppViewer::idle).
    return connected() && (LLGameControl::willControlAvatar() || LLGameControl::willControlFlycam());
}

void AeloPadGame::play(LLGameControl::AgentActions& actions, bool held)
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const F32 dt = AeloPadGame::frame(LLFrameTimer::getFrameDeltaTimeF32());
    const LLGameControl::State& state = LLGameControl::getState();
    const int count = int(state.mAxes.size());
    const unsigned short* half = count ? state.mAxes.data() : nullptr;
    const U32 down = state.mButtons, fresh = down & ~sBefore;
    sBefore = down;
    F32 axes[6];
    AeloPadGame::xinput(half, count, axes);
    notice(down, axes, now);
    const unsigned triggersBefore = sTriggers;
    sTriggers = AeloPad::triggers(axes[4], axes[5], triggersBefore);
    if (!owns())
    {
        AeloPadMenu::close();
        rest();
        return;
    }
    hookMessages();
    ensureLayer();
    if (movesAvatar() && sCardFrom < 0. && AeloPadGame::padsTurn(sTurns)) sCardFrom = now;

    // The fly cam button. In the fly cam one press leaves at once.
    const AeloPad::Config& set = AeloFlycamPad::config();
    const unsigned padFresh = AeloPadGame::xinput(fresh) | AeloPad::pressed(sTriggers, triggersBefore),
        padDown = AeloPadGame::xinput(down) | sTriggers;
    if (AeloFlycam::active())
    {
        AeloPadMenu::close();
        rest();
        if (AeloPad::hit(set, AeloPad::ToggleFlycam, padFresh)) AeloFlycamBar::toggle();
        return;
    }
    const LLGameControl::AgentControlMode mode = LLGameControl::getAgentControlMode();
    if (!movesAvatar()) AeloPadMenu::close();
    else if (menusHave(down, fresh, half, count, dt, now, mode, set))
    {
        // A menu, a wheel or a window has the pad: you stand still, and nothing else answers it.
        rest();
        actions = LLGameControl::AgentActions();
        buzzes(false, dt, now);
        return;
    }
    const bool playing = movesAvatar() && mode != LLGameControl::CONTROL_MODE_CURSOR;
    // Y, Controller settings' rows and, for the game camera, the D-pad's sides are Aelo's.
    const unsigned claimed = AeloPadGame::kUse | rowButtons(set)
        | (cameraLive() ? AeloPadGame::bit(AeloPadGame::DpadLeft) | AeloPadGame::bit(AeloPadGame::DpadRight) : 0u);
    U32 misc = actions.mMiscActionBits;
    if (playing) misc = AeloPadGame::quieted(misc, fresh, claimed);
    const AeloPadGame::Says says = AeloPadGame::hold(sHold, AeloPad::hit(set, AeloPad::ToggleFlycam, padFresh),
        AeloPad::held(set, AeloPad::ToggleFlycam, padDown), now, misc);
    actions.mMiscActionBits = misc;
    if (says == AeloPadGame::Begin)
    {
        // Held a moment: the fly cam starts, and nothing else happens this frame.
        rest();
        actions = LLGameControl::AgentActions();
        AeloFlycamBar::toggle();
        return;
    }
    if (!movesAvatar())
    {
        // "Move my avatar" is off: the pad is for the fly cam only. A pointer already up stays yours to put away.
        rest();
        if (mode != LLGameControl::CONTROL_MODE_CURSOR) actions = LLGameControl::AgentActions();
        buzzes(false, dt, now);
        return;
    }

    bool pushing = false;
    if (playing && isAgentAvatarValid() && gAgent.getTeleportState() == LLAgent::TELEPORT_NONE && !gAgentCamera.cameraCustomizeAvatar())
    {
        buttons(set, padFresh, fresh, held, mode);
        quietTriggers(set, actions, axes, down, mode);
        // Controller settings' jump and crouch, wherever you put them; the base viewer's own stay too.
        if (!held && AeloPad::held(set, AeloPad::Jump, padDown)) actions.mControlFlags |= AGENT_CONTROL_UP_POS;
        else if (!held && AeloPad::held(set, AeloPad::Crouch, padDown)) actions.mControlFlags |= AGENT_CONTROL_UP_NEG;
        pushing = steer(actions, held, mode, half, count, dt);
        if (pushing) AeloPadMenu::walked(); // walking off ends a dance from the emote wheel
        // Running is Aelo's while the stick walks you: the base viewer leaves it as it is.
        if (AeloPadGame::steering()) actions.mIsRunning = gAgent.getRunning();
        uses(fresh, down, now, mode);
    }
    else
    {
        release();
        sTarget = Target();
        stopRunning();
    }
    buzzes(pushing, dt, now);
}

bool AeloPadGame::steering()
{
    return sSteerFrame == LLFrameTimer::getFrameCount();
}

void AeloPadGame::swingCamera(LLVector3& offset)
{
    if (!cameraLive() || sSwing == 0.f) return;
    offset = offset * LLQuaternion(sSwing, LLVector3::z_axis);
}

LLVector3d AeloPadGame::aimCamera(const LLVector3d& focusOffset)
{
    if (!cameraLive()) return focusOffset;
    const LLVector3d swung = sSwing != 0.f ? focusOffset * LLQuaternion(sSwing, LLVector3::z_axis) : focusOffset;
    return swung + shoulderOffset();
}

LLVector3d AeloPadGame::shoulderOffset()
{
    if (!cameraLive() || std::fabs(sLean) < .001f) return LLVector3d::zero;
    // Sideways across the picture, so it stays over the shoulder as the camera circles.
    const F32 looking = facing() + sSwing;
    return LLVector3d(std::sin(looking) * sLean, -std::cos(looking) * sLean, 0.);
}

void AeloPadGame::forget()
{
    sSwing = 0.f;
    sTurning = sNodding = 0.f;
}

bool AeloPadGame::readPad(F32 axes[6], unsigned& buttons)
{
    if (!connected()) return false;
    const LLGameControl::State& state = LLGameControl::getState();
    const int count = int(state.mAxes.size());
    AeloPadGame::xinput(count ? state.mAxes.data() : nullptr, count, axes);
    buttons = AeloPadGame::xinput(state.mButtons);
    return true;
}
