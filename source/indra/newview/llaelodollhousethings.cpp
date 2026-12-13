/** Aelo Dollhouse: furniture markers, the action menu and the queue.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelodollhousethings.h"
#include "llaelodollhouse.h"
#include "llaelodollhouseworld.h"
#include "llaelomotion.h"
#include "llaelorplabels.h"
#include "llaurexaprofiledraw.h"
#include "llaurexarp.h"
#include "llaurexarpobjectpicker.h"
#include "llaurexarpobjects.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llagent.h"
#include "llbutton.h"
#include "llcallbacklist.h"
#include "llclipboard.h"
#include "lldir.h"
#include "llfile.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llkeyboard.h"
#include "llselectmgr.h"
#include "lltoolgrab.h"
#include "lltoolpie.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewermenu.h"
#include "llviewermessage.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "message.h"
#include <array>
#include <cmath>
#include <deque>
#include <map>
#include <set>
#include <sstream>

void send_chat_from_viewer(const std::string& utf8_out_text, EChatType type, S32 channel);

namespace
{
using namespace AeloDollhouseThings;
namespace Rules = AeloDollhouseThingsPolicy;
using Jobs = Rules::Queue<Job>;
using Stage = Jobs::Stage;

constexpr F32 scanReach = 14.f;
constexpr S32 markRadius = 17, rowsMost = 10;

struct Thing
{
    std::string kind, title;
    bool sit = false, use = false;
    std::vector<std::string> creator;
    LLUUID assignment; // your Roleplay label
    S32 rank = 0;
    LLVector3 top;       // where the marker floats, agent coordinates
    S32 x = 0, y = 0;
    bool shown = false, seen = false;
    AeloMotion::Spring appear, hover;
};
std::map<LLUUID, Thing> sThings;
struct Known { std::string name, description; };
std::map<LLUUID, Known> sKnown;
std::set<LLUUID> sAsked;
std::deque<LLUUID> sAsk;
LLUUID sRegion, sHover;
F64 sNextScan = 0., sNextAsk = 0.;
Jobs sQueue;
bool sAdding = false;
// The running job: what has been seen of it so far.
bool sSent = false, sSeen = false;
F64 sAllowed = 0.;

F64 now() { return LLFrameTimer::getElapsedSeconds(); }

LLViewerObject* find(const LLUUID& id)
{
    auto* object = gObjectList.findObject(id);
    return object && !object->isDead() && object->getRegion() == gAgent.getRegion() ? object : nullptr;
}
bool sittingOn(const LLUUID& id)
{
    if (!isAgentAvatarValid() || !gAgentAvatarp->isSitting()) return false;
    auto* seat = dynamic_cast<LLViewerObject*>(gAgentAvatarp->getParent());
    return seat && seat->getRootEdit() && seat->getRootEdit()->getID() == id;
}
// The part of an object that reacts to a touch.
LLViewerObject* touchPart(LLViewerObject* root)
{
    if (!root || root->flagHandleTouch()) return root;
    for (const auto& child : root->getChildren())
        if (child && !child->isDead() && !child->isAvatar() && child->flagHandleTouch()) return child;
    return nullptr;
}

// Your own Roleplay label on an object. Nothing while Roleplay is off.
LLSD labelFor(const LLUUID& object)
{
    if (AurexaRP::active() && !AurexaRP::paused() && gAgent.getRegion())
        for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
            if (entry["object"].asUUID() == object && entry["region"].asUUID() == gAgent.getRegion()->getRegionID()) return entry;
    return LLSD();
}
const AeloRPLabels::Kind& labelKind(const LLSD& entry)
{
    return AeloRPLabels::kindOf(entry["kind"].asString(), entry["type"].asString());
}

std::string guessKind(const std::string& name)
{
    const std::string extra = Rules::extraKind(name);
    const std::string known = AeloRPLabels::guess(name).key;
    if (!extra.empty() && (known == "other" || known == "table" || known == "tv" || extra == "coffee")) return extra;
    return known == "other" ? std::string() : known;
}

void ask(const LLUUID& id)
{
    if (sAsked.size() < 400 && sAsked.insert(id).second) sAsk.push_back(id);
}
// Names and descriptions come a few at a time.
void askSome()
{
    if (now() < sNextAsk) return;
    sNextAsk = now() + .1;
    for (S32 i = 0; i < 4 && !sAsk.empty(); ++i)
    {
        const LLUUID id = sAsk.front();
        sAsk.pop_front();
        auto* object = find(id);
        if (!object || !gMessageSystem) continue;
        LLMessageSystem* msg = gMessageSystem;
        msg->newMessageFast(_PREHASH_RequestObjectPropertiesFamily);
        msg->nextBlockFast(_PREHASH_AgentData);
        msg->addUUIDFast(_PREHASH_AgentID, gAgent.getID());
        msg->addUUIDFast(_PREHASH_SessionID, gAgent.getSessionID());
        msg->nextBlockFast(_PREHASH_ObjectData);
        msg->addU32Fast(_PREHASH_RequestFlags, 0);
        msg->addUUIDFast(_PREHASH_ObjectID, id);
        msg->sendReliable(object->getRegion()->getHost());
    }
}

// Looks at what is around you and what each thing offers.
void scan()
{
    sNextScan = now() + .7;
    for (auto& pair : sThings) pair.second.seen = false;
    const LLVector3 me = gAgent.getPositionAgent();
    const F32 feet = AeloDollhouse::floorHeight();
    for (S32 i = 0; i < gObjectList.getNumObjects(); ++i)
    {
        auto* object = gObjectList.getObject(i);
        if (!object || object->isDead() || object->getPCode() != LL_PCODE_VOLUME || object->getRootEdit() != object ||
            object->isAttachment() || object->isHUDAttachment() || object->getRegion() != gAgent.getRegion()) continue;
        const LLVector3 away = object->getPositionAgent() - me;
        const F32 distance = std::hypot(away.mV[VX], away.mV[VY]);
        if (distance > scanReach || fabsf(away.mV[VZ]) > 8.f) continue;
        const auto box = AeloDollhouseWorld::bounds(object, true);
        if (!box.valid || box.lo.mV[VZ] > feet + 2.f || box.hi.mV[VZ] < feet - .2f || box.lo.mV[VZ] < feet - 1.5f) continue;
        if (AeloDollhouse::hides(object)) continue;
        ask(object->getID());
        const LLSD label = labelFor(object->getID());
        const auto known = sKnown.find(object->getID());
        const Known about = known == sKnown.end() ? Known() : known->second;
        Thing thing;
        thing.creator = Rules::creatorActions(about.description);
        // A whole house is not furniture, unless somebody says what it does.
        const LLVector3 size = box.hi - box.lo;
        if (size.mV[VX] > 6.f && size.mV[VY] > 6.f && label.isUndefined() && thing.creator.empty()) continue;
        if (label.isDefined())
        {
            thing.kind = labelKind(label).key;
            thing.title = label["name"].asString();
            thing.assignment = label["id"].asUUID();
        }
        if (thing.kind.empty() || thing.kind == "other") thing.kind = guessKind(about.name);
        if (thing.title.empty()) thing.title = about.name;
        const bool named = !thing.kind.empty();
        thing.sit = object->getClickAction() == CLICK_ACTION_SIT || (named && Rules::look(thing.kind).seat);
        thing.use = touchPart(object) != nullptr;
        if (!thing.sit && !thing.use && thing.creator.empty() && thing.assignment.isNull()) continue;
        if (!named) thing.kind = thing.sit ? "seat" : "use";
        thing.rank = (!thing.creator.empty() ? 400 : 0) + (thing.assignment.notNull() ? 300 : 0) + (named ? 200 : 0) +
            (thing.sit ? 100 : 0) - S32(distance * 4.f);
        thing.top = box.centre();
        thing.top.mV[VZ] = llmin(box.hi.mV[VZ] + .15f, feet + 2.1f);
        auto& kept = sThings[object->getID()];
        thing.appear = kept.appear;
        thing.hover = kept.hover;
        thing.x = kept.x;
        thing.y = kept.y;
        thing.shown = kept.shown;
        thing.seen = true;
        kept = thing;
    }
    for (auto it = sThings.begin(); it != sThings.end();)
    {
        if (!it->second.seen) it = sThings.erase(it);
        else ++it;
    }
}

bool toScreen(const LLVector3& at, S32& x, S32& y)
{
    LLCoordGL point;
    if (!LLViewerCamera::getInstance()->projectPosAgentToScreen(at, point, false)) return false;
    const auto scale = gViewerWindow->getDisplayScale();
    x = ll_round(F32(point.mX) / llmax(.01f, scale.mV[VX]));
    y = ll_round(F32(point.mY) / llmax(.01f, scale.mV[VY]));
    return true;
}

// Where each marker sits on screen, and which ones there is room for.
void place()
{
    constexpr S32 hidden = -1000;
    std::vector<Rules::Mark> marks;
    std::vector<Thing*> order;
    for (auto& [id, thing] : sThings)
    {
        Rules::Mark mark;
        mark.rank = hidden;
        // Off screen or gone: far from everything else, so it blocks nothing.
        mark.x = -100000 - S32(marks.size()) * 100;
        if (find(id) && toScreen(thing.top, thing.x, thing.y))
        {
            // What the queue is about to use always keeps its marker.
            bool queued = false;
            for (const auto& job : sQueue.jobs()) queued |= job.object == id;
            mark.rank = thing.rank + (queued ? 5000 : 0) + (thing.shown ? 40 : 0);
            mark.x = thing.x;
            mark.y = thing.y;
        }
        marks.push_back(mark);
        order.push_back(&thing);
    }
    Rules::choose(marks);
    for (size_t i = 0; i < marks.size(); ++i) order[i]->shown = marks[i].shown && marks[i].rank > hidden;
}

// The marker under a spot on the screen, if any.
bool markAt(S32 x, S32 y, LLUUID& which)
{
    S32 closest = (markRadius + 3) * (markRadius + 3) + 1;
    bool found = false;
    for (const auto& [id, thing] : sThings)
    {
        if (!thing.shown) continue;
        const S32 dx = thing.x - x, dy = thing.y - y, apart = dx * dx + dy * dy;
        if (apart >= closest) continue;
        closest = apart;
        which = id;
        found = true;
    }
    return found;
}

void openMenu(const LLUUID& id, S32 x, S32 y)
{
    if (auto* menu = dynamic_cast<LLFloaterAeloDollhouseMenu*>(LLFloaterReg::showInstance("aelo_dollhouse_menu")))
        menu->showFor(id, x, y);
}

// The usual right-click menu for an object: pay, buy, open, edit and the rest.
void nativeMenu(const LLUUID& id)
{
    auto* object = find(id);
    if (!object || !gViewerWindow) return;
    const auto box = AeloDollhouseWorld::bounds(object, true);
    const LLVector3 size = box.hi - box.lo;
    // Find a spot on the screen where this object is really the one in front.
    for (const F32 height : {.5f, .85f, .2f, .97f})
        for (const F32 across : {.5f, .25f, .75f})
            for (const F32 deep : {.5f, .25f, .75f})
            {
                S32 x = 0, y = 0;
                const LLVector3 spot = box.lo + LLVector3(size.mV[VX] * across, size.mV[VY] * deep, size.mV[VZ] * height);
                if (!toScreen(spot, x, y)) continue;
                const LLPickInfo pick = AurexaRPObjectPicker::raycastWorld(x, y, MASK_NONE, true);
                LLViewerObject* hit = pick.getObject();
                auto* root = hit ? hit->getRootEdit() : nullptr;
                if (!root || root->getID() != id) continue;
                LLToolPie::getInstance()->handleRightMouseDown(x, y, MASK_NONE);
                return;
            }
    AeloDollhouse::say("Turn the view to see it");
}

// The current action did not work out. A plain walk is dropped; anything else
// waits, so you can play it again or take it out.
void fail(const std::string& why)
{
    if (!why.empty()) AeloDollhouse::say(why);
    const auto* job = sQueue.current();
    if (job && job->what == Do::Walk) sQueue.next();
    if (!sQueue.empty()) sQueue.pause();
    sSent = sSeen = false;
}

void finish()
{
    const auto* job = sQueue.current();
    if (!job) return;
    // You stay seated, or the thing runs, for a moment before the next action.
    const bool stays = sQueue.size() > 1 && (job->what == Do::Sit || job->what == Do::Use);
    if (stays) sQueue.enter(Stage::Rest);
    else sQueue.next();
    sSent = sSeen = false;
}

void faceThing(LLViewerObject* object)
{
    if (gAgentAvatarp->isSitting()) return;
    LLVector3 way = object->getPositionAgent() - gAgent.getPositionAgent();
    way.mV[VZ] = 0.f;
    if (way.normalize() > .1f) gAgent.resetAxes(way);
}

void touch(LLViewerObject* part)
{
    LLPickInfo pick;
    pick.mObjectFace = 0;
    pick.mIntersection = part->getPositionAgent();
    pick.mNormal = LLVector3::z_axis;
    send_ObjectGrab_message(part, pick, LLVector3::zero);
    send_ObjectDeGrab_message(part, pick);
}

// The creator's script says it is done. If you labelled the object in Roleplay
// and its action has the same name there, your needs rise now and not before.
void creatorDone(const Job& job)
{
    const LLSD label = labelFor(job.object);
    if (label.isUndefined()) return;
    const auto& kind = labelKind(label);
    for (size_t i = 0; i < kind.actionCount; ++i)
    {
        const auto& action = kind.actions[i];
        if (LLStringUtil::compareInsensitive(action.verb, job.verb) != 0) continue;
        LLSD gains = LLSD::emptyMap();
        for (size_t need = 0; need < action.restores.size(); ++need)
            if (action.restores[need] != 0.) gains[AurexaRPStats::keys[need]] = action.restores[need];
        if (gains.size() == 0) return;
        AurexaRP::restore(gains, 1.);
        AurexaRPObjects::logGain(job.verb + " \xC2\xB7 " + AeloRPLabels::gains(action.restores));
        AurexaRP::save();
        return;
    }
}

void actRoleplay(const Job& job)
{
    const LLSD label = labelFor(job.object);
    if (label.isUndefined()) { fail("Its Roleplay label is gone"); return; }
    const auto& kind = labelKind(label);
    if (job.index < 0 || size_t(job.index) >= kind.actionCount) { fail("Its Roleplay label changed"); return; }
    const std::string id = kind.actions[size_t(job.index)].id, key = kind.key;
    if (id == "outfit") { LLFloaterReg::showInstance("appearance"); finish(); return; }
    if (id == "screen") { LLFloaterReg::showInstance("aelo_watch_together"); finish(); return; }
    // Beds and sofas: sit first, so needs rise only while you are really on it.
    if ((key == "bed" || key == "sofa") && !sittingOn(job.object))
    {
        if (sSeen) fail("You got up");
        else if (!sSent) { sSent = true; handle_object_sit(job.object); }
        else if (sQueue.waited() > 6.) fail("You can't sit there");
        return;
    }
    if (!sSeen)
    {
        if (AurexaRPObjects::activate(job.assignment, id == "use" ? -1 : job.index)) sSeen = true;
        else fail("Get a little closer first");
        return;
    }
    if (!AurexaRPObjects::busy()) finish();
}

void act(const Job& job, LLViewerObject* object)
{
    const F64 waited = sQueue.waited();
    switch (job.what)
    {
    case Do::Sit:
        if (sittingOn(job.object)) finish();
        else if (!sSent) { sSent = true; handle_object_sit(job.object); }
        else if (waited > 6.) fail("You can't sit there");
        break;
    case Do::Use:
        if (auto* part = touchPart(object))
        {
            faceThing(object);
            touch(part);
            finish();
        }
        else fail("It doesn't react any more");
        break;
    case Do::Creator:
        if (!sSent)
        {
            sSent = true;
            faceThing(object);
            // A private channel only the object listens on. Nobody reads this.
            send_chat_from_viewer("aelo-do;" + job.object.asString() + ";" + std::to_string(job.index),
                CHAT_TYPE_WHISPER, Rules::doChannel);
        }
        else if (!sSeen && waited > 6.) fail("It didn't answer");
        else if (sSeen && waited > sAllowed + 15.) fail("It never said it was done");
        break;
    case Do::Roleplay:
        actRoleplay(job);
        break;
    case Do::Walk:
    case Do::Stand:
    case Do::More:
        finish();
        break;
    }
}

void runQueue(F32 dt)
{
    sQueue.tick(dt);
    if (!sQueue.current() || !sQueue.playing()) return;
    const Job job = *sQueue.current();
    auto* object = job.object.notNull() ? find(job.object) : nullptr;
    if (job.object.notNull() && !object) { fail("It isn't there any more"); return; }
    switch (sQueue.stage())
    {
    case Stage::Start:
        sSent = sSeen = false;
        if (object && sittingOn(job.object)) { sQueue.enter(Stage::Act); return; }
        if (object) AeloDollhouse::walkToThing(object);
        else AeloDollhouse::walk(job.target, job.run, job.stop);
        sQueue.enter(Stage::Walk);
        break;
    case Stage::Walk:
        switch (AeloDollhouse::trip())
        {
        case AeloDollhouse::Trip::Going:
            break;
        case AeloDollhouse::Trip::Arrived:
            sQueue.enter(Stage::Act);
            break;
        case AeloDollhouse::Trip::Blocked:
            fail(std::string()); // the walk already said why
            break;
        case AeloDollhouse::Trip::Left:
        case AeloDollhouse::Trip::None:
            fail(sQueue.size() > 1 || job.what != Do::Walk ? "Paused, you took over" : "");
            break;
        }
        break;
    case Stage::Act:
        act(job, object);
        break;
    case Stage::Rest:
    {
        static LLCachedControl<F32> wait(gSavedSettings, "AeloDollhouseWait", 12.f);
        if (sQueue.size() < 2 || sQueue.waited() >= llclamp(wait(), 2.f, 120.f)) sQueue.next();
        break;
    }
    }
}

// Ends what is running for the current job: for pause, stop and take out.
void interrupt()
{
    const auto* job = sQueue.current();
    if (job && job->what == Do::Roleplay && sSeen) AurexaRPObjects::cancelCurrent();
    if (job && sQueue.stage() == Stage::Walk) AeloDollhouse::stop();
    sSent = sSeen = false;
}

void forget()
{
    sThings.clear();
    sKnown.clear();
    sAsked.clear();
    sAsk.clear();
    sNextScan = 0.;
}
}

namespace AeloDollhouseThings
{
void begin()
{
    forget();
    sQueue.clear();
    sAdding = false;
    sRegion = gAgent.getRegion() ? gAgent.getRegion()->getRegionID() : LLUUID::null;
}

void end()
{
    stop();
    closeMenu();
    if (auto* help = LLFloaterReg::findInstance("aelo_dollhouse_help"); help && help->getVisible()) help->closeFloater();
    forget();
}

void update(F32 dt)
{
    if (sRegion != gAgent.getRegion()->getRegionID())
    {
        // Somewhere new: nothing here is what was queued.
        stop();
        forget();
        sRegion = gAgent.getRegion()->getRegionID();
    }
    if (now() >= sNextScan) scan();
    askSome();
    runQueue(dt);
}

bool markersShown()
{
    static LLCachedControl<bool> markers(gSavedSettings, "AeloDollhouseMarkers", true);
    return AeloDollhouse::active() && markers();
}

void draw()
{
    if (!AeloDollhouse::active() || !gViewerWindow || !gAgent.getRegion()) return;
    place();
    const bool show = markersShown();
    sHover.setNull();
    if (show && !LLFloaterReg::instanceVisible("aelo_dollhouse_menu"))
    {
        const auto mouse = gViewerWindow->getCurrentMouse();
        markAt(mouse.mX, mouse.mY, sHover);
    }
    const auto c = AeloRPDraw::colors();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for (auto& [id, thing] : sThings)
    {
        S32 turn = 0; // its place in the queue
        for (size_t i = 0; i < sQueue.size() && !turn; ++i)
            if (sQueue.jobs()[i].object == id) turn = S32(i) + 1;
        const bool over = sHover.notNull() && id == sHover, lit = turn == 1 || over;
        AeloMotion::step(thing.appear, thing.shown && (show || turn) ? 1.f : 0.f, AeloMotion::gentle);
        AeloMotion::step(thing.hover, lit ? 1.f : 0.f);
        const F32 alpha = llclamp(F32(thing.appear.value), 0.f, 1.f) * AeloDollhouse::shown();
        if (alpha < .02f) continue;
        const F32 lift = llclamp(F32(thing.hover.value), 0.f, 1.2f);
        const S32 radius = S32(ll_round((F32(markRadius) + 2.f * lift) * (.75f + .25f * alpha)));
        const LLRect chip(thing.x - radius, thing.y + radius, thing.x + radius, thing.y - radius);
        LLRect shade(chip), rim(chip);
        shade.translate(0, -2);
        shade.stretch(3);
        rim.stretch(2);
        const LLColor4 edge = c.light ? LLColor4::white : lerp(c.surface, c.text, .30f);
        AurexaProfileDraw::ellipse(shade, LLColor4(0.f, 0.f, 0.f, .24f * alpha), LLColor4(0.f, 0.f, 0.f, 0.f));
        AurexaProfileDraw::ellipse(rim, edge % (.9f * alpha));
        AurexaProfileDraw::ellipse(chip, (lit ? c.accent : c.surface) % alpha);
        const S32 half = 10;
        AeloRPDraw::icon(std::string(Rules::look(thing.kind).icon),
            LLRect(thing.x - half, thing.y + half, thing.x + half, thing.y - half), (lit ? c.on : c.text) % alpha, 1.8f);
        if (turn > 1)
        {
            const LLRect badge(chip.mRight - 9, chip.mTop + 5, chip.mRight + 7, chip.mTop - 11);
            AurexaProfileDraw::ellipse(badge, c.accent % alpha);
            AeloRPDraw::text(std::to_string(turn), badge.getCenterX(), badge.getCenterY(), c.on % alpha, true, 16, 1);
        }
        if (over && !thing.title.empty())
        {
            const S32 width = llmin(190, AeloRPDraw::textWidth(thing.title, true)) + 20;
            const LLRect tag(thing.x - width / 2, chip.mBottom - 6, thing.x + width / 2, chip.mBottom - 28);
            const LLColor4 paper = c.surface % (.94f * alpha);
            AurexaProfileDraw::rounded(tag, 11.f, paper, paper);
            AeloRPDraw::text(thing.title, thing.x, tag.getCenterY(), c.text % alpha, true, width - 16, 1);
        }
    }
}

bool press(S32 x, S32 y, MASK mask)
{
    closeMenu();
    if ((mask & MASK_ALT) || !markersShown()) return false;
    LLUUID id;
    if (markAt(x, y, id))
    {
        openMenu(id, x, y);
        return true;
    }
    // Clicking the furniture itself does the same, when we know what it is.
    const LLPickInfo pick = AurexaRPObjectPicker::raycastWorld(x, y, mask, true);
    LLViewerObject* object = pick.getObject();
    auto* root = object && !object->isAvatar() && !object->isAttachment() ? object->getRootEdit() : nullptr;
    const auto found = root ? sThings.find(root->getID()) : sThings.end();
    if (found == sThings.end()) return false;
    // Doors, lamps and unknown gadgets keep their own plain click.
    const auto& thing = found->second;
    if (!thing.sit && thing.creator.empty() && thing.assignment.isNull()) return false;
    const U8 own = object->getClickAction() ? object->getClickAction() : root->getClickAction();
    if (own != CLICK_ACTION_NONE && own != CLICK_ACTION_SIT) return false; // pay, buy, open, play...
    openMenu(root->getID(), x, y);
    return true;
}

void floor(const LLVector3d& at, bool run, F32 stopDistance, bool add)
{
    // The second half of a double-click: that spot is in the queue already.
    if (add && !sQueue.empty() && sQueue.jobs().back().object.isNull() &&
        (sQueue.jobs().back().target - at).length() < .8) return;
    Job job;
    job.verb = run ? "Run here" : "Walk here";
    job.icon = Rules::look("walk").icon;
    job.target = at;
    job.run = run;
    job.stop = stopDistance;
    order(job, add);
}

bool closeMenu()
{
    auto* menu = LLFloaterReg::findInstance("aelo_dollhouse_menu");
    if (!menu || !menu->getVisible()) return false;
    menu->closeFloater();
    return true;
}

const std::vector<Job>& jobs() { return sQueue.jobs(); }
bool busy() { return !sQueue.empty(); }

void order(const Job& job, bool add)
{
    if (job.what == Do::More) { nativeMenu(job.object); return; }
    if (job.what == Do::Stand)
    {
        stop();
        gAgent.standUp();
        return;
    }
    if (add)
    {
        if (!sQueue.add(job)) AeloDollhouse::say("Six is the most");
        return;
    }
    interrupt();
    sQueue.replace(job);
}

void remove(size_t index)
{
    if (index == 0) interrupt();
    sQueue.remove(index);
}

void stop()
{
    interrupt();
    sQueue.clear();
}

Play playKey()
{
    if (!sQueue.playing() || sQueue.empty()) return Play::Play;
    return sQueue.stage() == Stage::Rest ? Play::Next : Play::Pause;
}

void playPauseNext()
{
    switch (playKey())
    {
    case Play::Play:
        sQueue.play();
        break;
    case Play::Next:
        sQueue.next();
        break;
    case Play::Pause:
        interrupt();
        sQueue.pause();
        break;
    }
}

bool adding() { return sAdding; }
void setAdding(bool on) { sAdding = on; }

std::string status()
{
    if (sQueue.empty()) return std::string();
    if (!sQueue.playing()) return "Paused";
    if (sQueue.stage() == Stage::Rest)
    {
        static LLCachedControl<F32> wait(gSavedSettings, "AeloDollhouseWait", 12.f);
        return "Next in " + std::to_string(llmax(1, S32(wait() - F32(sQueue.waited()) + .99f))) + " s";
    }
    const auto& job = sQueue.jobs().front();
    return job.what == Do::Walk ? std::string() : job.verb;
}

void properties(const LLUUID& id, const std::string& name, const std::string& description)
{
    if (!AeloDollhouse::active() || !sAsked.count(id)) return;
    sKnown[id] = {name.substr(0, 80), description.substr(0, 255)};
    sNextScan = llmin(sNextScan, now() + .15);
}

bool heard(const LLUUID& from, const std::string& text)
{
    const auto said = Rules::answer(text);
    if (said.kind == Rules::Answer::Kind::None || !AeloDollhouse::active()) return false;
    auto* speaker = find(from);
    auto* root = speaker ? speaker->getRootEdit() : nullptr;
    // Only the object that was asked can answer, and only while it is its turn.
    if (!sQueue.current() || sQueue.stage() != Stage::Act || !sQueue.playing() || !sSent || !root) return true;
    const Job job = *sQueue.current();
    if (job.what != Do::Creator || root->getID() != job.object) return true;
    switch (said.kind)
    {
    case Rules::Answer::Kind::Started:
        sSeen = true;
        sAllowed = said.seconds;
        sQueue.enter(Stage::Act); // the waiting time counts from now
        break;
    case Rules::Answer::Kind::Done:
        creatorDone(job);
        finish();
        break;
    case Rules::Answer::Kind::No:
        fail(said.reason.empty() ? std::string("It can't do that now") : said.reason);
        break;
    case Rules::Answer::Kind::None:
        break;
    }
    return true;
}
}

// ------------------------------------------------------------------ the menu
namespace
{
bool addingNow()
{
    return AeloDollhouseThings::adding() || (gKeyboard && (gKeyboard->currentMask(true) & MASK_SHIFT));
}
LLButton* rowButton(const LLFloater* menu, size_t index)
{
    return menu->getChild<LLButton>("act_" + std::to_string(index));
}
}

bool LLFloaterAeloDollhouseMenu::postBuild()
{
    setBackgroundVisible(false);
    for (size_t i = 0; i < size_t(rowsMost); ++i)
        rowButton(this, i)->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { choose(i); });
    return true;
}

void LLFloaterAeloDollhouseMenu::showFor(const LLUUID& id, S32 x, S32 y)
{
    mObject = id;
    mRows.clear();
    const auto found = sThings.find(id);
    if (found == sThings.end() || !find(id)) { closeFloater(); return; }
    const auto& thing = found->second;
    const std::string look = Rules::look(thing.kind).icon;
    mTitle = thing.title.empty() ? std::string("This object") : thing.title;
    const auto row = [&](Do what, const std::string& verb, const std::string& icon, S32 index = 0,
        const std::string& gain = std::string())
    {
        if (S32(mRows.size()) >= rowsMost) return;
        Row next;
        next.job.what = what;
        next.job.object = id;
        next.job.verb = verb;
        next.job.icon = icon;
        next.job.index = index;
        next.job.assignment = thing.assignment;
        next.gain = gain;
        mRows.push_back(next);
    };
    for (size_t i = 0; i < thing.creator.size(); ++i) row(Do::Creator, thing.creator[i], look, S32(i));
    if (const LLSD label = labelFor(id); label.isDefined())
    {
        const auto& kind = labelKind(label);
        for (size_t i = 0; i < kind.actionCount; ++i) row(Do::Roleplay, kind.actions[i].verb, look, S32(i), kind.actions[i].gain);
    }
    const bool seated = sittingOn(id);
    if (seated) row(Do::Stand, "Stand up", Rules::look("walk").icon);
    else if (thing.sit) row(Do::Sit, thing.kind == "bed" ? "Sit or lie down" : "Sit", Rules::look("seat").icon);
    if (thing.use) row(Do::Use, "Use", Rules::look("use").icon);
    if (!seated) row(Do::Walk, "Go here", Rules::look("walk").icon);
    row(Do::More, "More", "path:c5.5,12,1.2|c12,12,1.2|c18.5,12,1.2");

    const S32 count = S32(mRows.size()), tall = 44 + count * 38 + 8, width = getRect().getWidth();
    reshape(width, tall);
    for (S32 i = 0; i < rowsMost; ++i)
    {
        auto* button = rowButton(this, size_t(i));
        button->setVisible(i < count);
        if (i >= count) continue;
        button->setShape(LLRect(8, tall - 40 - i * 38, width - 8, tall - 40 - i * 38 - 36));
        const auto what = mRows[size_t(i)].job.what;
        button->setToolTip(std::string(what == Do::More ? "The usual menu: pay, buy, open, edit and the rest" :
            what == Do::Use ? "Touches it. Its own script decides what happens." : ""));
    }
    if (gFloaterView)
    {
        // Beside the marker, on the side with room.
        const LLRect space = gFloaterView->getLocalRect();
        const S32 left = x + 26 + width + 8 <= space.getWidth() ? x + 26 : x - 26 - width;
        setOrigin(llclamp(left, 8, llmax(8, space.getWidth() - width - 8)),
            llclamp(y - tall + 34, 8, llmax(8, space.getHeight() - tall - 8)));
    }
    rowButton(this, 0)->setFocus(true);
}

void LLFloaterAeloDollhouseMenu::choose(size_t index)
{
    if (index >= mRows.size()) return;
    const Job job = mRows[index].job;
    const bool add = addingNow();
    closeFloater();
    AeloDollhouseThings::order(job, add);
}

void LLFloaterAeloDollhouseMenu::draw()
{
    // Gone, or Dollhouse closed: the menu goes too.
    if (!AeloDollhouse::active() || !find(mObject))
    {
        doOnIdleOneTime([] { AeloDollhouseThings::closeMenu(); });
        return;
    }
    const auto c = AeloRPDraw::colors();
    const LLRect box = getLocalRect();
    AeloRPDraw::card(box, false, 14.f);
    for (size_t i = 0; i < mRows.size(); ++i) AeloRPDraw::wash(this, rowButton(this, i), false, 9.f);
    LLFloater::draw();
    const bool add = addingNow();
    AeloRPDraw::text(mTitle, 18, box.mTop - 22, c.text, true, box.getWidth() - (add ? 118 : 36));
    if (add) AeloRPDraw::text("Adds to queue", box.mRight - 16, box.mTop - 22, c.accent, true, 98, 2);
    for (size_t i = 0; i < mRows.size(); ++i)
    {
        const LLRect& at = rowButton(this, i)->getRect();
        const auto& row = mRows[i];
        const LLColor4 ink = row.job.what == Do::More ? c.muted : c.text;
        AeloRPDraw::icon(row.job.icon, LLRect(at.mLeft + 10, at.getCenterY() + 9, at.mLeft + 28, at.getCenterY() - 9), ink);
        const S32 gain = row.gain.empty() ? 0 : AeloRPDraw::textWidth(row.gain, true) + 8;
        AeloRPDraw::text(row.job.verb, at.mLeft + 38, at.getCenterY(), ink, false, at.getWidth() - 48 - gain, 0, false);
        if (gain) AeloRPDraw::text(row.gain, at.mRight - 10, at.getCenterY(), c.good, true, gain, 2);
    }
}

// ------------------------------------------------------------------ the help
namespace
{
struct Tip { const char* key; const char* what; };
constexpr std::array<Tip, 9> tips{{
    {"Click the floor", "Walk there"},
    {"Double-click", "Run there"},
    {"Click a marker", "Choose an action"},
    {"Shift and click", "Add it to the queue"},
    {"W A S D", "Walk yourself"},
    {"Drag", "Slide the view"},
    {"Alt and drag", "Turn the view"},
    {"Wheel", "Zoom"},
    {"Esc", "Close the menu, or stop"},
}};
}

bool LLFloaterAeloDollhouseHelp::postBuild()
{
    setBackgroundVisible(false);
    getChild<LLButton>("close")->setClickedCallback([this](LLUICtrl*, const LLSD&) { closeFloater(); });
    getChild<LLButton>("script")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        llifstream file(gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "aelo_dollhouse_action.lsl"));
        std::ostringstream source;
        source << file.rdbuf();
        const auto script = utf8str_to_wstring(source.str());
        if (script.empty())
        {
            AeloDollhouse::say("The script is missing");
            return;
        }
        LLClipboard::instance().copyToClipboard(script, 0, S32(script.size()));
        mCopied = true;
    });
    return true;
}

void LLFloaterAeloDollhouseHelp::onOpen(const LLSD&)
{
    mCopied = false;
    if (auto* bar = LLFloaterReg::findInstance("aelo_dollhouse"); bar && gFloaterView)
    {
        // Just above the right end of the bar.
        const LLRect space = gFloaterView->getLocalRect(), mine = getRect();
        setOrigin(llclamp(bar->getRect().mRight - mine.getWidth(), 8, llmax(8, space.getWidth() - mine.getWidth() - 8)),
            llclamp(bar->getRect().mTop + 10, 8, llmax(8, space.getHeight() - mine.getHeight() - 8)));
    }
}

void LLFloaterAeloDollhouseHelp::draw()
{
    const auto c = AeloRPDraw::colors();
    const LLRect box = getLocalRect();
    AeloRPDraw::card(box, false, 16.f);
    AeloRPDraw::wash(this, getChild<LLButton>("close"), false, 9.f);
    LLFloater::draw();
    AeloRPDraw::text("Controls", 20, box.mTop - 26, c.text, true, 200, 0, false);
    const LLRect& cross = getChild<LLButton>("close")->getRect();
    AeloRPDraw::icon("path:7,7 17,17|17,7 7,17",
        LLRect(cross.getCenterX() - 9, cross.getCenterY() + 9, cross.getCenterX() + 9, cross.getCenterY() - 9), c.text);
    S32 y = box.mTop - 58;
    for (const auto& tip : tips)
    {
        AeloRPDraw::text(tip.key, 20, y, c.muted, false, 120);
        AeloRPDraw::text(tip.what, 146, y, c.text, false, box.getWidth() - 162);
        y -= 22;
    }
    gl_rect_2d(20, y + 4, box.mRight - 20, y + 3, c.rim);
    AeloRPDraw::text("Make your own furniture do things", 20, y - 16, c.text, true, box.getWidth() - 40);
    AeloRPDraw::text(mCopied ? "Copied. Paste it into a new script in your object." : "A free script gives an object its own actions.",
        20, y - 34, mCopied ? c.good : c.muted, false, box.getWidth() - 40);
    AeloRPDraw::outlined(this, getChild<LLButton>("script"), mCopied ? "Copy again" : "Copy the script");
}
