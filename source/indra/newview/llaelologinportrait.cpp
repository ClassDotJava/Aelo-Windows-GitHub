// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelologinportrait.h"
#include "llaeloavatarphoto.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llanimationstates.h"
#include "llappviewer.h"
#include "llavatarnamecache.h"
#include "llcallbacklist.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llkeyframemotion.h"
#include "llframetimer.h"
#include "llimagepng.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewernetwork.h"
#include "llviewerregion.h"
#include "llvoavatarself.h"
#include <cstring>
#include <limits>
#include <memory>

namespace AeloLoginPortrait
{
// The frame clock as plain seconds (the timer itself returns a unit type).
static F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

namespace
{
constexpr int pictureWidth = 360, pictureHeight = 480;
constexpr S32 maxAccounts = 64;

std::string folder()
{
    return gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, "aelo_portraits");
}

std::string fileFor(const std::string& user_key)
{
    LLUUID id;
    id.generate("aelo-portrait:" + user_key);
    return gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, "aelo_portraits", id.asString() + ".png");
}

std::string motionFor(const std::string& user_key)
{
    // ".motion3": recorded by the viewer's own renderer as you log out.
    // Older sheets (drawn by the preview model) are left unused.
    auto path = fileFor(user_key);
    return path.substr(0, path.size() - 4) + ".motion3.png";
}

std::string oldMotionFor(const std::string& user_key)
{
    auto path = fileFor(user_key);
    return path.substr(0, path.size() - 4) + ".motion2.png";
}

bool liveEnabled()
{
    return gSavedSettings.getBOOL("AeloLoginLivePortraits");
}

// Copies one recorded frame into its cell on the sheet.
void place(LLImageRaw& sheet, const LLImageRaw& frame, int index)
{
    if (frame.getWidth() != Sheet::frameWidth || frame.getHeight() != Sheet::frameHeight || frame.getComponents() != 4) return;
    const int column = index % Sheet::columns, row = index / Sheet::columns;
    const std::size_t stride = std::size_t(Sheet::width) * 4, line = std::size_t(Sheet::frameWidth) * 4;
    for (int y = 0; y < Sheet::frameHeight; ++y)
        std::memcpy(sheet.getData() + (std::size_t(row * Sheet::frameHeight + y) * stride + std::size_t(column) * line),
                    frame.getData() + std::size_t(y) * line, line);
}

bool enabled()
{
    return gSavedSettings.getBOOL("AeloLoginPortraits");
}


// Recorded as you log out, with the viewer's own renderer: you exactly as
// Second Life draws you, standing, waving, then flying away from the camera.
// Only you see the wave and the flight, for the few seconds it takes.
struct State
{
    LLUUID session;
    F64 nextNote = 0.;
    std::unique_ptr<AeloAvatarPhoto::Studio> studio;
    LLPointer<LLImageRaw> still, sheet;
    std::string user;
    int frame = -1;          // -1 is the still picture, then the sheet's frames
    F64 phaseAt = 0., deadline = 0.;
    LLUUID playing;
    bool active = false, busy = false, done = false, quitAfter = true;
    bool waiting = false; // the wave or flight is still loading
};
State& state()
{
    static State* value = new State;
    return *value;
}

void play(const LLUUID& motion)
{
    auto& s = state();
    if (s.playing.notNull() && isAgentAvatarValid()) gAgentAvatarp->stopMotion(s.playing, true);
    s.playing = motion;
    if (motion.notNull() && isAgentAvatarValid()) gAgentAvatarp->startMotion(motion);
    s.phaseAt = secondsNow();
    // Frames wait until it really plays (it may still be downloading).
    s.waiting = motion.notNull();
}

// When the next shot is due: the idle loop over four seconds, the wave across
// its length, the flight once it is under way.
F64 due()
{
    const auto& s = state();
    if (s.frame < 0) return 0.;
    if (s.frame < Sheet::idleFrames) return s.phaseAt + s.frame * (Sheet::idleSeconds / Sheet::idleFrames);
    if (s.frame < Sheet::flightStart) return s.phaseAt + .15 + (s.frame - Sheet::idleFrames) * (2.4 / Sheet::waveFrames);
    return s.phaseAt + .4 + (s.frame - Sheet::flightStart) * (Sheet::flightSeconds / Sheet::flightFrames);
}

// Last-seen details: refreshed every minute, so the card is right however you leave.
void note(const std::string& user_key)
{
    auto& s = state();
    const F64 now = secondsNow();
    if (now < s.nextNote) return;
    s.nextNote = now + 60.;
    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (!all.isMap()) all = LLSD::emptyMap();
    LLSD entry = all[user_key];
    if (!entry.isMap()) entry = LLSD::emptyMap();
    LLAvatarName name;
    if (LLAvatarNameCache::get(gAgentID, &name))
    {
        entry["name"] = name.getDisplayName();
        entry["user"] = name.getUserName();
    }
    if (const auto* region = gAgent.getRegion()) entry["region"] = region->getName();
    entry["time"] = LLDate::now().secondsSinceEpoch();
    entry["grid"] = LLGridManager::getInstance()->getGrid();
    entry["agent"] = gAgentID;
    all[user_key] = entry;
    // Keep the list small: drop the account seen longest ago.
    while (all.size() > maxAccounts)
    {
        std::string oldest;
        F64 when = std::numeric_limits<F64>::max();
        for (auto it = all.beginMap(); it != all.endMap(); ++it)
            if (it->second["time"].asReal() < when) { when = it->second["time"].asReal(); oldest = it->first; }
        if (oldest.empty() || oldest == user_key) break;
        LLFile::remove(fileFor(oldest));
        LLFile::remove(motionFor(oldest));
        LLFile::remove(oldMotionFor(oldest));
        all.erase(oldest);
    }
    gSavedSettings.setLLSD("AeloLoginAccounts", all);
}

bool writePNG(const LLPointer<LLImageRaw>& raw, const std::string& target)
{
    LLPointer<LLImagePNG> png = new LLImagePNG;
    const auto temporary = target + ".tmp";
    if (!png->encode(raw, 0.f) || !png->save(temporary)) { LLFile::remove(temporary); return false; }
    LLFile::remove(target);
    return LLFile::rename(temporary, target) == 0;
}


// Saves what was recorded (on this thread: the viewer is about to quit) and
// lets the quit carry on.
void finish(bool saved)
{
    auto& s = state();
    play(LLUUID::null);
    s.studio.reset();
    if (saved && s.still.notNull() && !s.user.empty())
    {
        const auto dir = folder();
        if (!LLFile::isdir(dir)) LLFile::mkdir(dir);
        const bool picture = writePNG(s.still, fileFor(s.user));
        const bool frames = picture && s.sheet.notNull() && s.frame >= Sheet::frames && writePNG(s.sheet, motionFor(s.user));
        if (picture && !frames) LLFile::remove(motionFor(s.user));
        LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
        if (picture && all.isMap() && all.has(s.user))
        {
            const F64 now = LLDate::now().secondsSinceEpoch();
            all[s.user]["picture"] = now;
            if (frames) all[s.user]["motion"] = now;
            else all[s.user].erase("motion");
            gSavedSettings.setLLSD("AeloLoginAccounts", all);
        }
    }
    s.still = s.sheet = nullptr;
    s.active = s.busy = false;
    s.done = s.quitAfter;
    if (s.quitAfter) doOnIdleOneTime([] { LLAppViewer::instance()->requestQuit(); });
}

void shoot()
{
    auto& s = state();
    s.busy = false;
    if (!s.active) return;
    if (secondsNow() > s.deadline || !s.studio || !s.studio->open()) { finish(s.still.notNull()); return; }
    AeloAvatarPhoto::View view;
    if (s.frame < 0) { view.width = pictureWidth; view.height = pictureHeight; }
    else { view.width = Sheet::frameWidth; view.height = Sheet::frameHeight; }
    // The flight is seen from behind and a little above, heading into the horizon.
    if (s.frame >= Sheet::flightStart) { view.yaw = 180.f; view.pitch = 12.f; view.zoom = .95f; }
    // Animations hold still while each picture renders, so the slow capture
    // doesn't skip ahead: the wave and flight are recorded at their own pace.
    LLAnimPauseRequest hold;
    if (isAgentAvatarValid()) hold = gAgentAvatarp->requestPause();
    auto raw = AeloAvatarPhoto::shoot(view);
    hold = nullptr;
    if (raw.isNull()) { finish(s.still.notNull()); return; }
    if (s.frame < 0)
    {
        s.still = raw;
        if (!liveEnabled()) { finish(true); return; }
        s.sheet = new LLImageRaw(static_cast<U16>(Sheet::width), static_cast<U16>(Sheet::height), 4);
        if (s.sheet->isBufferInvalid()) { s.sheet = nullptr; finish(true); return; }
        s.sheet->clear(0, 0, 0, 0);
        s.frame = 0;
        s.phaseAt = secondsNow();
        // Start loading the wave and flight now, so they are ready in time.
        if (isAgentAvatarValid())
            for (const auto& motion : {ANIM_AGENT_HELLO, ANIM_AGENT_FLY}) gAgentAvatarp->createMotion(motion);
        return;
    }
    place(*s.sheet, *raw, s.frame);
    ++s.frame;
    if (s.frame == Sheet::idleFrames) play(ANIM_AGENT_HELLO);
    else if (s.frame == Sheet::flightStart)
    {
        play(ANIM_AGENT_FLY);
        if (s.studio) s.studio->reframe(); // flying lifts you: measure the figure again
    }
    else if (s.frame >= Sheet::frames) finish(true);
}
}

bool recordBeforeQuit()
{
    auto& s = state();
    if (s.active) return true;
    if (s.done) return false;
    if (LLStartUp::getStartupState() != STATE_STARTED || !enabled() || AurexaRLV::active()) return false;
    const auto user = LLStartUp::getUserId();
    if (user.empty() || !AeloAvatarPhoto::available()) return false;
    s.studio = std::make_unique<AeloAvatarPhoto::Studio>();
    if (!s.studio->open()) { s.studio.reset(); return false; }
    s.user = user;
    s.quitAfter = true;
    s.frame = -1;
    s.active = true;
    s.busy = false;
    s.deadline = secondsNow() + 40.;
    return true;
}

bool recording() { return state().active; }

bool recordNow()
{
    auto& s = state();
    if (s.active) return true;
    const bool wasDone = s.done;
    s.done = false;
    if (!recordBeforeQuit()) { s.done = wasDone; return false; }
    s.quitAfter = false; // a picture now, no quitting afterwards
    return true;
}

void update()
{
    if (LLStartUp::getStartupState() != STATE_STARTED || !gAgent.getRegion()) return;
    auto& s = state();
    if (s.session != gAgent.getSessionID())
    {
        s.session = gAgent.getSessionID();
        s.nextNote = 0.;
    }
    const auto user_key = LLStartUp::getUserId();
    if (!user_key.empty()) note(user_key);
    if (s.active && s.waiting && isAgentAvatarValid())
    {
        if (gAgentAvatarp->isMotionActive(s.playing))
        {
            // Above any AO stand, so the whole wave or flight shows.
            if (auto* motion = dynamic_cast<LLKeyframeMotion*>(gAgentAvatarp->findMotion(s.playing)))
                motion->setPriority(LLJoint::HIGHEST_PRIORITY);
            s.waiting = false;
            s.phaseAt = secondsNow();
            if (s.studio) s.studio->reframe(); // aim again: you may have turned
        }
        else if (secondsNow() - s.phaseAt > 8.) s.waiting = false; // never arrived: record what there is
        else return;
    }
    // Pictures are taken from idle, never inside drawing.
    if (s.active && !s.busy && secondsNow() >= due())
    {
        s.busy = true;
        doOnIdleOneTime([] { shoot(); });
    }
}

std::string pictureFile(const std::string& user_key)
{
    const auto path = fileFor(user_key);
    return LLFile::isfile(path) ? path : std::string();
}

LLSD accounts()
{
    const LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    return all.isMap() ? all : LLSD::emptyMap();
}

std::string motionFile(const std::string& user_key)
{
    // The real-renderer recording; until the first one exists, the older
    // preview-model recording keeps the login and loading screens moving.
    const auto path = motionFor(user_key);
    if (LLFile::isfile(path)) return path;
    const auto older = oldMotionFor(user_key);
    return LLFile::isfile(older) ? older : std::string();
}

void forget(const std::string& user_key)
{
    LLFile::remove(fileFor(user_key));
    LLFile::remove(motionFor(user_key));
    LLFile::remove(oldMotionFor(user_key));
    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (all.isMap() && all.has(user_key))
    {
        all.erase(user_key);
        gSavedSettings.setLLSD("AeloLoginAccounts", all);
    }
}
}
