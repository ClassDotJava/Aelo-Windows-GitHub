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
#include "workqueue.h"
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
    // ".motion4": drawn by the Rig Preview renderer from its own looping
    // motions, so every clip ends where it begins and plays with no jump.
    auto path = fileFor(user_key);
    return path.substr(0, path.size() - 4) + ".motion4.png";
}

std::string recordedMotionFor(const std::string& user_key)
{
    // The older in-world recordings, kept until a new one replaces them.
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


// Recorded quietly while you are in-world, once for each look: you and what
// you wear, drawn by the Rig Preview renderer standing, waving, then flying
// away from the camera. Nothing in-world is hidden or played. It is never left
// for the quit, so quitting doesn't wait for a picture.
constexpr F64 firstPicture = 45.;  // seconds in-world before the first one
constexpr F64 settled = 20.;       // seconds an outfit has to stay the same
constexpr F64 betweenFrames = .1;  // one small frame at a time in the background
constexpr F64 tryAgain = 180.;
struct State
{
    LLUUID session;
    F64 nextNote = 0.;
    std::unique_ptr<AeloAvatarPhoto::Studio> studio;
    LLPointer<LLImageRaw> still, sheet;
    std::string user;
    int frame = -1;          // -1 is the still picture, then the sheet's frames
    F64 deadline = 0., readySince = 0.; // readySince: when your outfit started loading
    bool active = false, busy = false, quietly = true;
    std::size_t worn = 0, pictured = 0, shooting = 0; // outfits: now, already pictured, in this picture
    F64 wornSince = 0., nextLook = 0., nextFrame = 0.;
};
State& state()
{
    static State* value = new State;
    return *value;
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
        LLFile::remove(recordedMotionFor(oldest));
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


// The files, written on a worker: packing the frames takes about a second.
struct Saved { bool picture = false, frames = false; };
Saved save(const LLPointer<LLImageRaw>& still, const LLPointer<LLImageRaw>& sheet, const std::string& dir,
    const std::string& picture, const std::string& motion, const std::string& recorded)
{
    Saved done;
    if (!LLFile::isdir(dir)) LLFile::mkdir(dir);
    // The frames first, so a picture never waits beside an older look's frames.
    done.frames = sheet.notNull() && writePNG(sheet, motion);
    done.picture = writePNG(still, picture);
    if (!done.frames) LLFile::remove(motion);
    else LLFile::remove(recorded); // the new loop replaces the old recording
    return done;
}

// Ends a recording, and saves it without holding up the viewer.
void finish(bool saved)
{
    auto& s = state();
    s.studio.reset();
    const bool whole = s.sheet.notNull() && s.frame >= Sheet::frames;
    if (saved && s.still.notNull() && !s.user.empty())
    {
        const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
        if (main && worker)
            main->postTo(worker, [still = s.still, sheet = whole ? s.sheet : LLPointer<LLImageRaw>(), dir = folder(),
                picture = fileFor(s.user), motion = motionFor(s.user), recorded = recordedMotionFor(s.user)]
                { return save(still, sheet, dir, picture, motion, recorded); },
                [user = s.user](Saved done)
                {
                    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
                    if (!done.picture || !all.isMap() || !all.has(user)) return;
                    const F64 now = LLDate::now().secondsSinceEpoch();
                    all[user]["picture"] = now;
                    if (done.frames) all[user]["motion"] = now;
                    else all[user].erase("motion");
                    gSavedSettings.setLLSD("AeloLoginAccounts", all);
                });
        s.pictured = s.shooting;
    }
    else s.nextLook = secondsNow() + tryAgain;
    s.still = s.sheet = nullptr;
    s.active = s.busy = false;
}

// One frame of the sheet: the idle loop, the wave, then the flight seen from
// behind and a little above, heading into the horizon. Each clip is one full
// turn of its motion, so its last frame leads straight back into its first.
AeloAvatarPhoto::View frameView(int frame)
{
    AeloAvatarPhoto::View view;
    view.width = Sheet::frameWidth;
    view.height = Sheet::frameHeight;
    if (frame < Sheet::idleFrames)
    {
        view.pose = AeloAvatarPhoto::Pose::Idle;
        view.phase = float(frame) / Sheet::idleFrames;
    }
    else if (frame < Sheet::flightStart)
    {
        view.pose = AeloAvatarPhoto::Pose::Wave;
        view.phase = float(frame - Sheet::idleFrames) / Sheet::waveFrames;
    }
    else
    {
        view.pose = AeloAvatarPhoto::Pose::Fly;
        view.phase = float(frame - Sheet::flightStart) / Sheet::flightFrames;
        view.yaw = 180.f;
        view.pitch = 12.f;
        view.zoom = .95f;
    }
    return view;
}

void shoot()
{
    auto& s = state();
    s.busy = false;
    if (!s.active) return;
    // Changed clothes halfway: these frames would show two looks.
    if (s.shooting != AeloAvatarPhoto::outfitKey()) { finish(false); return; }
    if (secondsNow() > s.deadline || !s.studio || !s.studio->open()) { finish(s.still.notNull()); return; }
    // The first picture waits until your body, outfit and textures have
    // loaded, so it never shows a broken texture or a missing piece.
    if (s.frame < 0)
    {
        if (!AeloAvatarPhoto::texturesReady(s.readySince)) return;
        AeloAvatarPhoto::View view = frameView(0); // the pose the living picture starts from
        view.width = pictureWidth;
        view.height = pictureHeight;
        s.still = AeloAvatarPhoto::shoot(view);
        if (s.still.isNull()) { finish(false); return; }
        if (!liveEnabled()) { finish(true); return; }
        s.sheet = new LLImageRaw(static_cast<U16>(Sheet::width), static_cast<U16>(Sheet::height), 4);
        if (s.sheet->isBufferInvalid()) { s.sheet = nullptr; finish(true); return; }
        s.sheet->clear(0, 0, 0, 0);
        s.frame = 0;
        return;
    }
    // One frame now and then in the background; a few at a time when you asked.
    const F64 now = secondsNow();
    if (s.quietly && now < s.nextFrame) return;
    s.nextFrame = now + betweenFrames;
    for (int i = 0; i < (s.quietly ? 1 : 4) && s.frame < Sheet::frames; ++i, ++s.frame)
    {
        auto raw = AeloAvatarPhoto::shoot(frameView(s.frame));
        if (raw.isNull()) { finish(true); return; }
        place(*s.sheet, *raw, s.frame);
    }
    if (s.frame >= Sheet::frames) finish(true);
}
}

static bool begin(bool quietly)
{
    auto& s = state();
    if (LLStartUp::getStartupState() != STATE_STARTED || !enabled() || AurexaRLV::active()) return false;
    const auto user = LLStartUp::getUserId();
    if (user.empty() || !AeloAvatarPhoto::available()) return false;
    s.studio = std::make_unique<AeloAvatarPhoto::Studio>();
    if (!s.studio->open()) { s.studio.reset(); return false; }
    s.user = user;
    s.quietly = quietly;
    s.shooting = AeloAvatarPhoto::outfitKey();
    s.frame = -1;
    s.active = true;
    s.busy = false;
    s.deadline = secondsNow() + 60.;
    s.readySince = LLFrameTimer::getElapsedSeconds();
    return true;
}

// Starts a picture when you have a look it hasn't seen, you have kept it on
// for a while, and you are standing still.
static void watch()
{
    auto& s = state();
    const F64 now = secondsNow();
    if (s.active || now < s.nextLook) return;
    s.nextLook = now + 2.;
    if (!enabled()) return;
    const auto worn = AeloAvatarPhoto::outfitKey();
    if (!worn) return;
    if (worn != s.worn) { s.worn = worn; s.wornSince = now; }
    if (worn == s.pictured || now - s.wornSince < settled) return;
    if (gAgent.getVelocity().magVecSquared() > .01f || !AeloAvatarPhoto::outfitSettled()) return;
    if (!begin(true)) s.nextLook = now + tryAgain;
}

void stop()
{
    auto& s = state();
    s.studio.reset();
    s.still = s.sheet = nullptr;
    s.active = s.busy = false;
}

bool recordNow()
{
    auto& s = state();
    if (!s.active) return begin(false);
    s.quietly = false; // already at it: hurry up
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
        s.worn = s.pictured = 0;
        s.nextLook = secondsNow() + firstPicture;
    }
    const auto user_key = LLStartUp::getUserId();
    if (!user_key.empty()) note(user_key);
    if (LLAppViewer::instance()->quitRequested()) return;
    watch();
    // Pictures are taken from idle, never inside drawing.
    if (s.active && !s.busy)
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
    for (const auto& path : {motionFor(user_key), recordedMotionFor(user_key)})
        if (LLFile::isfile(path)) return path;
    const auto older = oldMotionFor(user_key);
    return LLFile::isfile(older) ? older : std::string();
}

void clearPicture(const std::string& user_key)
{
    for (const auto& path : {fileFor(user_key), motionFor(user_key), recordedMotionFor(user_key), oldMotionFor(user_key)})
        LLFile::remove(path);
    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (!all.isMap() || !all.has(user_key)) return;
    all[user_key].erase("picture");
    all[user_key].erase("motion");
    gSavedSettings.setLLSD("AeloLoginAccounts", all);
}

void forget(const std::string& user_key)
{
    LLFile::remove(fileFor(user_key));
    LLFile::remove(motionFor(user_key));
    LLFile::remove(recordedMotionFor(user_key));
    LLFile::remove(oldMotionFor(user_key));
    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (all.isMap() && all.has(user_key))
    {
        all.erase(user_key);
        gSavedSettings.setLLSD("AeloLoginAccounts", all);
    }
}
}
