/** Aelo profile badges and activity UI. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"

#include "rpsocial.h"
#include "llaeloclosekey.h"
#include "llaurexashop.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llaurexarp.h"
#include "llaelophotostudio.h"
#include "llaelonowplaying.h"
#include "llaeloactivityrules.h"
#include "llaeloactivitypage.h"
#include "llcallingcard.h"
#include "llaurexapose.h"
#include "llagent.h"
#include "llapp.h"
#include "llavatarname.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llframetimer.h"
#include "lllineeditor.h"
#include "llmutelist.h"
#include "llnotificationsutil.h"
#include "llnamelistctrl.h"
#include "lltextbox.h"
#include "lltoolmgr.h"
#include "llviewercontrol.h"
#include "llfloaterreg.h"
#include "llaelowatchtogether.h"
#include "llfloateravatarpicker.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "lldir.h"
#include "workqueue.h"
#include "llimagejpeg.h"
#include "llimagepng.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include "llweb.h"
#include "llsdutil.h"
#include "lluicolortable.h"
#include "llui.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaeloavatarportrait.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <ctime>
#include <map>
#include <mutex>
#include <set>
#include <string_view>

namespace
{
constexpr std::array<std::string_view,22> badgeArtwork = {
    "gloss-blue", "piano-black", "brushed-silver", "liquid-gold", "graphite-chrome",
    "pearl-opal", "ice-blue-check", "sapphire-cut", "diamond-cut", "matte-black",
    "cobalt-glass", "pink-crown", "mercury-blue", "prism-glass", "midnight-orbit",
    "glacier-crystal", "pink-plush", "lime-spark", "quilted-noir", "pink-pave", "violet-jelly", "stellar-chrome"
};
constexpr S32 firstArtwork = static_cast<S32>(RPSocial::BadgeMark::GlossBlue);
static_assert(badgeArtwork.size()==static_cast<size_t>(static_cast<S32>(RPSocial::BadgeMark::StellarChrome)-firstArtwork+1));

RPSocial::BadgeMark artworkMark(std::string_view id)
{
    const auto found = std::find(badgeArtwork.begin(),badgeArtwork.end(),id);
    if (found==badgeArtwork.end()) return RPSocial::BadgeMark::Check;
    return static_cast<RPSocial::BadgeMark>(firstArtwork+static_cast<S32>(found-badgeArtwork.begin()));
}

struct BadgeSizeLimit { const char* field; S32 minimum, maximum, fallback; };
constexpr std::array<BadgeSizeLimit,4> badgeSizeLimits = {{
    {"profile", 14, 34, 26}, {"nametag", 14, 40, 26},
    {"chat", 12, 22, 18}, {"friends", 12, 22, 18}
}};

S32 badgePixels(const LLSD& badge, RPSocial::BadgePlacement placement)
{
    const auto& limit=badgeSizeLimits[static_cast<size_t>(placement)];
    const auto& value=badge["sizes"][limit.field];
    if (!value.isInteger()) return limit.fallback;
    const S32 pixels=value.asInteger();
    return pixels>=limit.minimum && pixels<=limit.maximum ? pixels : limit.fallback;
}

// The width of the "+3" that stands for badges without a place.
S32 badgeCounter(S32 more)
{
    return more < 10 ? 20 : 26;
}

LLUUID publisher;
U64 publishGeneration = 0;
F64 nextHeartbeat = 0.;
bool publisherUsesViewer = false, heartbeatPending = false;
bool resumePublisher = false;
LLUUID watchingSession;
F64 watchingUntil = 0.;
bool watchingHost = false;

bool watching()
{
    return watchingSession == gAgent.getSessionID() && LLFrameTimer::getElapsedSeconds() < watchingUntil;
}

void setPublisher(const LLUUID& avatar, bool viewer = false, bool resume = false)
{
    publisher = avatar;
    publisherUsesViewer = viewer;
    heartbeatPending = false;
    resumePublisher = resume;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    nextHeartbeat = resume ? 0. : now + 25.;
    ++publishGeneration;
}

struct ActivityDiskOrder
{
    std::mutex lock;
    U64 submitted = 0;
    U64 written = 0;
};

struct LocalActivityStatus
{
    LLUUID avatar, session;
    LLSD data;
    std::shared_ptr<ActivityDiskOrder> order;
    bool loaded = false, loading = false, saving = false, syncing = false, readServer = false;
    F64 next = 0.;
    unsigned failures = 0;
    U64 notice = 0;
    std::string message;
    LLSD replay;           // a change to make again, on top of what another device saved
    unsigned replays = 0;
};

LocalActivityStatus localStatus;
U64 localStatusNotice = 0;

bool shareWatching()
{
    const auto& preferences = static_cast<const LLSD&>(localStatus.data)["preferences"];
    const bool enabled = preferences.has("watch_enabled") ? preferences["watch_enabled"].asBoolean() :
        gSavedPerAccountSettings.getBOOL("AeloActivityShareWatch");
    return watching() && enabled;
}

void statusNotice(const std::string& message)
{
    localStatus.message = message;
    localStatus.notice = ++localStatusNotice;
}

std::string activityPath()
{
    return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo-activity-status.json");
}

void persistActivity()
{
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    const auto retry = [] {
        localStatus.next = LLFrameTimer::getElapsedSeconds() + 5.;
        statusNotice("Activity could not be saved on this device. Retrying…");
        localStatus.data["disk_retry"] = true;
    };
    if (!main || !worker || !localStatus.order) { retry(); return; }
    localStatus.saving = true;
    const auto order = localStatus.order;
    const auto sequence = ++order->submitted;
    const auto file = activityPath();
    const auto data = localStatus.data;
    if (!main->postTo(worker, [order, sequence, file, data] {
        std::lock_guard<std::mutex> lock(order->lock);
        if (sequence <= order->written) return true;
        if (!AurexaRP::writeJSON(file, data)) return false;
        order->written = sequence;
        return true;
    }, [order, sequence, retry](bool ok) {
        if (localStatus.order != order || sequence != order->submitted) return;
        localStatus.saving = false;
        if (!ok) retry();
        else if (static_cast<const LLSD&>(localStatus.data)["pending"].isMap())
            statusNotice("Saved on this device. Syncing when connected…");
    })) { localStatus.saving = false; retry(); }
}

void loadActivity()
{
    const auto avatar = gAgent.getID(), session = gAgent.getSessionID();
    if (localStatus.avatar != avatar || localStatus.session != session)
    {
        localStatus = LocalActivityStatus();
        localStatus.avatar = avatar;
        localStatus.session = session;
        localStatus.order = std::make_shared<ActivityDiskOrder>();
        setPublisher(LLUUID::null);
    }
    if (localStatus.loaded || localStatus.loading || avatar.isNull() || !gAgent.getRegion() ||
        gSavedSettings.getString("PerAccountSettingsFile").empty()) return;
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    const auto file = activityPath();
    localStatus.loading = true;
    if (!main->postTo(worker, [file, avatar] {
        for (const auto* suffix : {"", ".bak", ".bak.2", ".bak.3"})
        {
            auto data = AurexaRP::readJSON(file + suffix, 16 * 1024);
            if (data["version"].asInteger() == 1 && data["avatar"].asUUID() == avatar && data["preferences"].isMap())
                return data;
        }
        return LLSD();
    }, [avatar, session](const LLSD& data) {
        if (avatar != localStatus.avatar || session != localStatus.session || session != gAgent.getSessionID()) return;
        localStatus.loading = false;
        localStatus.loaded = true;
        if (data.isMap()) localStatus.data = data;
    })) localStatus.loading = false;
}

std::string viewerActivity()
{
    if (AurexaPose::movementLocked()) return "pose";
    if (AeloPhoto::cameraMode()) return "photo";
    if (LLFloaterReg::instanceVisible("aurexa_creator") || LLToolMgr::instance().inBuildMode())
        return "creating";
    if (shareWatching()) return "watch";
    return "none";
}

bool locallyMuted(const LLUUID& subject)
{
    return subject != gAgent.getID() && LLMuteList::getInstance()->isMuted(subject);
}

struct ActivityRead
{
    LLSD response;
    F64 next = 0., received = 0., expires = 0.;
    U64 request = 0;
};
std::map<LLUUID, ActivityRead> profileReads;
struct WatchRow
{
    F64 next = 0., expires = 0., seen = 0.;
};
std::map<LLUUID, WatchRow> watchRows;
F64 watchRowsNext = 0.;
LLUUID watchRowsSession;
std::string watchRowsToken;
LLUUID profileSession;
std::string profileToken;
U64 profileRequest = 0;
struct Cover
{
    LLUIImagePtr image;
    F64 touched = 0., retry = 0.;
    U64 request = 0;
};
std::map<std::string, Cover> spotifyCovers;
U64 coverRequest = 0;
constexpr std::array<const char*,4> cardFields = {"show", "icon", "subtitle", "elapsed"};

void clearProfileReads()
{
    profileReads.clear();
    watchRows.clear();
}

void updateWatchRows()
{
    const auto session = gAgent.getSessionID();
    const auto token = AurexaShopAccount::token();
    if (watchRowsSession != session || watchRowsToken != token)
    {
        watchRows.clear();
        watchRowsNext = 0.;
        watchRowsSession = session;
        watchRowsToken = token;
    }
    const auto now = LLFrameTimer::getElapsedSeconds();
    if (now < watchRowsNext || watchRows.empty() || token.empty() || gDisconnected ||
        !gAgent.getRegion() || !gSavedSettings.getBOOL("RPActivityCardEnabled")) return;
    watchRowsNext = now + 7.;
    LLSD ids = LLSD::emptyArray();
    for (auto it = watchRows.begin(); it != watchRows.end();)
    {
        if (now - it->second.seen > 35.)
        {
            it = watchRows.erase(it);
            continue;
        }
        if (ids.size() < 32 && now >= it->second.next && !locallyMuted(it->first))
        {
            ids.append(it->first);
            it->second.next = now + 16.;
        }
        ++it;
    }
    if (!ids.size()) return;
    LLSD body;
    body["avatars"] = ids;
    AurexaShop::requestActivity("watch-people", body, [ids, session, token](const LLSD& result) {
        if (gAgent.getSessionID() != session || AurexaShopAccount::token() != token ||
            !result["avatars"].isArray() || result["avatars"].size() > ids.size()) return;
        const F64 expiry = LLFrameTimer::getElapsedSeconds() + 20.;
        for (const auto& requested : llsd::inArray(ids))
        {
            auto found = watchRows.find(requested.asUUID());
            if (found == watchRows.end()) continue;
            found->second.expires = 0.;
            for (const auto& visible : llsd::inArray(result["avatars"]))
                if (visible.asUUID() == found->first) { found->second.expires = expiry; break; }
        }
    });
}

std::string newMutation()
{
    auto mutation = LLUUID::generateNewID().asString();
    mutation.erase(std::remove(mutation.begin(), mutation.end(), '-'), mutation.end());
    return mutation;
}

bool currentActivitySession(const LLUUID& avatar, const LLUUID& session)
{
    return localStatus.avatar == avatar && localStatus.session == session &&
        gAgent.getID() == avatar && gAgent.getSessionID() == session;
}

void acceptActivitySettings(const LLSD& result, bool saved)
{
    const LLSD& preferences = result["preferences"];
    if (result["avatar"].asUUID() != localStatus.avatar || !preferences["revision"].isInteger()) return;
    const LLSD previous = static_cast<const LLSD&>(localStatus.data)["preferences"];
    const bool initialized = previous.isMap();
    const auto revision = preferences["revision"].asInteger();
    if (!saved && initialized && revision <= previous["revision"].asInteger()) return;
    if (!saved && revision == 0 && !result["draft"].isMap()) return;
    localStatus.data["version"] = 1;
    localStatus.data["avatar"] = localStatus.avatar;
    localStatus.data["preferences"] = preferences;
    localStatus.data["draft"] = result["draft"];
    localStatus.data["published"] = result["published"].asBoolean();
    persistActivity();
}

// Who you are paired with, and how your card is laid out: both come with any
// answer about yourself.
std::map<LLUUID, AeloActivity::Relation> contacts;
bool contactsKnown = false;
LLSD ownCardSettings;

void takeOwn(const LLSD& result)
{
    if (result["card"].isMap()) ownCardSettings = result["card"];
    if (!result["contacts"].isArray()) return;
    contacts.clear();
    for (const auto& entry : llsd::inArray(result["contacts"]))
        contacts[entry["avatar"].asUUID()] = AeloActivity::relation(entry["relation"].asString());
    contactsKnown = true;
}

void tickActivitySettings()
{
    loadActivity();
    if (!localStatus.loaded || localStatus.saving || localStatus.syncing) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < localStatus.next) return;
    if (static_cast<const LLSD&>(localStatus.data)["disk_retry"].asBoolean())
    {
        localStatus.data.erase("disk_retry");
        persistActivity();
        return;
    }
    if (!gAgent.getRegion() || gDisconnected || !AurexaShop::socialAvailable() || !AurexaShopAccount::linked()) return;
    const LLSD body = static_cast<const LLSD&>(localStatus.data)["pending"];
    const bool save = body.isMap();
    if (!save && localStatus.readServer) return;
    const auto avatar = localStatus.avatar, session = localStatus.session;
    localStatus.syncing = true;
    AurexaShop::requestActivity(save ? "save" : "state", save ? body : LLSD::emptyMap(),
        [avatar, session, body, save](const LLSD& result) {
        if (!currentActivitySession(avatar, session)) return;
        localStatus.syncing = false;
        const auto pending = static_cast<const LLSD&>(localStatus.data)["pending"];
        if (save && pending["mutation"].asString() != body["mutation"].asString())
        {
            if (!result.has("error") && result["avatar"].asUUID() == avatar && pending.isMap() &&
                pending["revision"].asInteger() == body["revision"].asInteger() &&
                result["preferences"]["revision"].asInteger() == body["revision"].asInteger() + 1)
            {
                localStatus.data["pending"]["revision"] = result["preferences"]["revision"];
                acceptActivitySettings(result, true);
            }
            return;
        }
        if (!save && pending.isMap()) return;
        if (result.has("error") || result["avatar"].asUUID() != avatar || !result["preferences"]["revision"].isInteger())
        {
            const int http = result["http_status"].asInteger();
            if (save && http >= 400 && http < 500 && http != 401 && http != 429)
            {
                // Saved on another device since: read what is there now, then
                // make this change again on top of it. Anything else the
                // service will not take is dropped, so the window shows what
                // is really saved.
                localStatus.data.erase("pending");
                localStatus.data.erase("unsynced");
                if (http == 409 && localStatus.replays < 2)
                {
                    localStatus.replay = pending;
                    ++localStatus.replays;
                }
                localStatus.readServer = false;
                localStatus.next = 0.;
                const auto reason = result["error"].asString();
                statusNotice(http == 409 ? "Changed on another device. Catching up\xE2\x80\xA6" :
                    reason.empty() ? "That could not be saved." : reason);
                persistActivity();
                return;
            }
            const F64 delay = F64(1U << std::min(++localStatus.failures, 6U));
            localStatus.next = LLFrameTimer::getElapsedSeconds() + delay;
            if (save) statusNotice("Saved on this device. Activity sync will retry…");
            return;
        }
        localStatus.failures = 0;
        localStatus.readServer = true;
        takeOwn(result);
        if (save)
        {
            localStatus.data.erase("pending");
            localStatus.data.erase("unsynced");
            localStatus.replays = 0;
            statusNotice("Saved.");
            clearProfileReads();
        }
        acceptActivitySettings(result, save);
        if (!save && localStatus.replay.isMap())
        {
            LLSD again = localStatus.replay;
            localStatus.replay = LLSD();
            again["revision"] = static_cast<const LLSD&>(localStatus.data)["preferences"]["revision"].asInteger();
            again["mutation"] = newMutation();
            localStatus.data["pending"] = again;
            localStatus.next = 0.;
            persistActivity();
        }
        const bool published = result["published"].asBoolean() && result["preferences"]["consent"].asBoolean();
        setPublisher(published ? avatar : LLUUID::null, result["preferences"]["viewer"].asBoolean(), published);
    });
}

LLSD localActivityFields(const LLSD& remote)
{
    LLSD result = remote;
    const LLSD& stored = localStatus.data;
    const auto pending = stored["pending"].isMap() ? stored["pending"] : stored["unsynced"];
    if (stored["preferences"].isMap() && (!remote["preferences"].isMap() ||
        stored["preferences"]["revision"].asInteger() >= remote["preferences"]["revision"].asInteger()))
    {
        result["preferences"] = stored["preferences"];
        result["draft"] = stored["draft"];
    }
    if (pending.isMap())
    {
        for (const auto* field : {"manual", "subtitle", "presence", "game", "clears"}) result["draft"][field] = pending[field];
        for (const auto* field : {"audience", "manual_audience", "viewer", "manual_enabled", "consent", "watch_enabled", "watch_hide_room"})
            result["preferences"][field] = pending[field];
    }
    if (result["draft"]["clears"].asInteger() > 0 && result["draft"]["clears"].asInteger() <= std::time(nullptr))
    {
        for (const auto* field : {"manual", "subtitle", "game", "clears"}) result["draft"].erase(field);
        if (result["draft"]["presence"].asString() == "playing") result["draft"]["presence"] = "available";
    }
    return result;
}

bool spotifyAlphanumeric(std::string_view value)
{
    return value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == std::string_view::npos;
}

bool spotifyArtworkURL(std::string_view value)
{
    constexpr std::string_view prefix = "https://i.scdn.co/image/";
    if (!value.starts_with(prefix)) return false;
    value.remove_prefix(prefix.size());
    return value.size() >= 20 && value.size() <= 100 && spotifyAlphanumeric(value);
}

void tidyCovers()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    for (auto it = spotifyCovers.begin(); it != spotifyCovers.end();)
    {
        if (now - it->second.touched > 16.) it = spotifyCovers.erase(it);
        else ++it;
    }
}

RPSocial::Sharing readSharing();

bool reachable()
{
    return gAgent.getRegion() && !gDisconnected && !LLApp::isExiting() && AurexaShop::socialAvailable();
}

// Music. It is read on this computer (llaelonowplaying). It is sent only while
// you share your activity, and only to those you share it with.
AeloActivity::Sent sentSong;
AeloActivity::Song songNow;
F64 songSince = 0., musicRetry = 0.;
bool musicBusy = false, musicOld = false;
LLUUID musicSession;

void tickMusic(const RPSocial::Sharing& share)
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (musicSession != gAgent.getSessionID())
    {
        musicSession = gAgent.getSessionID();
        sentSong = AeloActivity::Sent();
        songNow = AeloActivity::Song();
        musicBusy = musicOld = false;
        musicRetry = 0.;
    }
    // Someone who shared their song above their head before had chosen to:
    // that choice is kept as the Music switch.
    static LLUUID checked;
    if (checked != musicSession)
    {
        checked = musicSession;
        if (gSavedPerAccountSettings.getBOOL("AeloShareSpotify") && !gSavedPerAccountSettings.getBOOL("AeloActivityShareMusic"))
            gSavedPerAccountSettings.setBOOL("AeloActivityShareMusic", true);
    }
    const bool sharing = share.linked && share.on && share.music && share.presence != "invisible" && reachable();
    // Above your head, for everyone near you who uses Aelo: only when everyone
    // is who you share with.
    const bool tag = sharing && share.everyone;
    if (gSavedPerAccountSettings.getBOOL("AeloShareSpotify") != tag) gSavedPerAccountSettings.setBOOL("AeloShareSpotify", tag);
    AeloActivity::Song song;
    if (sharing) song = AeloMusic::song();
    if (!AeloActivity::sameSong(song, songNow) || bool(song) != bool(songNow)) songSince = now;
    songNow = song;
    if (musicBusy || now < musicRetry || !reachable() || !share.linked) return;
    const auto step = AeloActivity::send(sentSong, songNow, now - songSince, now);
    if (step == AeloActivity::Send::Nothing) return;
    LLSD body = LLSD::emptyMap();
    if (step == AeloActivity::Send::Song)
    {
        body["title"] = songNow.title;
        body["artist"] = songNow.artist;
        body["album"] = songNow.album;
        body["app"] = songNow.app;
        if (songNow.length > 0)
        {
            body["length"] = LLSD::Integer(songNow.length);
            body["position"] = LLSD::Integer(AeloActivity::positionNow(songNow, AeloMusic::songAge()));
        }
        if (songNow.app == "Spotify")
        {
            if (songNow.link.size() == 22 && spotifyAlphanumeric(songNow.link)) body["track"] = songNow.link;
            if (spotifyArtworkURL(songNow.cover)) body["cover"] = songNow.cover;
        }
    }
    musicBusy = true;
    const auto session = musicSession;
    const auto sending = songNow;
    const bool clear = step == AeloActivity::Send::Clear;
    AurexaShop::requestActivity("music", body, [session, sending, clear](const LLSD& result) {
        if (session != gAgent.getSessionID()) return;
        musicBusy = false;
        const F64 at = LLFrameTimer::getElapsedSeconds();
        if (result["http_status"].asInteger() == 404)
        {
            // An Aelo service from before this: it has no music entry yet.
            musicOld = true;
            musicRetry = at + 1800.;
            sentSong = AeloActivity::Sent();
            return;
        }
        if (result.has("error"))
        {
            const int http = result["http_status"].asInteger();
            musicRetry = at + (http >= 400 && http < 500 && http != 401 && http != 429 ? 120. : 20.);
            return;
        }
        musicOld = false;
        sentSong.song = sending;
        sentSong.at = at;
        sentSong.live = !clear && result["music"].has("title");
        if (!clear && !sentSong.live) musicRetry = at + 20.; // not kept: sharing has not reached the service yet
    });
}

// Friends. See llaeloactivityrules.h: no friends list is sent anywhere. Each
// viewer answers for its own resident, one friend at a time, and only for a
// friend whose own Aelo viewer has been seen.
std::map<LLUUID, F64> pairLater;
std::set<LLUUID> usesAelo;
F64 contactsNext = 0., pairNext = 0., sightNext = 0.;
bool contactsBusy = false, pairBusy = false;
LLUUID pairSession;

void tickPairs(const RPSocial::Sharing& share)
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (pairSession != gAgent.getSessionID())
    {
        pairSession = gAgent.getSessionID();
        contacts.clear();
        pairLater.clear();
        usesAelo.clear();
        contactsKnown = contactsBusy = pairBusy = false;
        contactsNext = now + 5.;
        pairNext = sightNext = 0.;
    }
    // Asleep unless you share, look at what others share, or use Moments,
    // which shows what you post to the same friends.
    const bool moments = gSavedPerAccountSettings.getBOOL("AeloMomentsJoined");
    if (!share.linked || !(share.on || moments || gSavedSettings.getBOOL("RPActivityCardEnabled")) || !reachable()) return;
    const auto session = pairSession;
    if (!contactsBusy && now >= contactsNext)
    {
        contactsBusy = true;
        contactsNext = now + (share.on ? 90. : 300.);
        AurexaShop::requestActivity("state", LLSD::emptyMap(), [session](const LLSD& result) {
            if (session != gAgent.getSessionID()) return;
            contactsBusy = false;
            if (!result.has("error") && result["avatar"].asUUID() == gAgent.getID()) takeOwn(result);
        });
        return;
    }
    LLAvatarTracker::buddy_map_t buddies;
    if (now >= sightNext)
    {
        // Friends whose own Aelo viewer has been seen in the normal course of
        // things: near you, in a list, on a profile. Nobody is looked up.
        sightNext = now + 5.;
        LLAvatarTracker::instance().copyBuddyList(buddies);
        for (const auto& [id, friendship] : buddies)
            if (friendship && friendship->isOnline() && !usesAelo.count(id) && AurexaShop::present(id)) usesAelo.insert(id);
    }
    if (!contactsKnown || contactsBusy || pairBusy || now < pairNext) return;
    pairNext = now + 5.;
    if (buddies.empty()) LLAvatarTracker::instance().copyBuddyList(buddies);
    const auto bondWith = [&buddies](const LLUUID& id)
    {
        AeloActivity::Bond bond;
        const auto found = buddies.find(id);
        bond.isFriend = found != buddies.end() && found->second;
        bond.onlineShown = bond.isFriend && found->second->isRightGrantedTo(LLRelationship::GRANT_ONLINE_STATUS);
        bond.muted = LLMuteList::getInstance()->isMuted(id);
        bond.usesAelo = usesAelo.count(id) > 0 || AurexaShop::present(id);
        return bond;
    };
    const auto waits = [now](const LLUUID& id)
    {
        const auto found = pairLater.find(id);
        return found != pairLater.end() && now < found->second;
    };
    LLUUID who;
    auto step = AeloActivity::Pair::Nothing;
    for (const auto& [id, relation] : contacts)
    {
        if (waits(id)) continue;
        const auto wanted = AeloActivity::pair(relation, bondWith(id));
        // An empty friends list is one that has not arrived, not one to act on.
        if (wanted == AeloActivity::Pair::Nothing || (wanted == AeloActivity::Pair::Remove && buddies.empty())) continue;
        who = id;
        step = wanted;
        break;
    }
    // Only someone who shares, or uses Moments, asks a friend to pair. Someone
    // who does not only confirms a friend who does, so that it shows for them.
    if (step == AeloActivity::Pair::Nothing && (share.on || moments))
    {
        for (const auto& [id, friendship] : buddies)
        {
            if (!friendship || !friendship->isOnline() || contacts.count(id) || waits(id)) continue;
            if (AeloActivity::pair(AeloActivity::Relation::None, bondWith(id)) != AeloActivity::Pair::Request) continue;
            who = id;
            step = AeloActivity::Pair::Request;
            break;
        }
    }
    if (step == AeloActivity::Pair::Nothing) return;
    pairBusy = true;
    LLSD body;
    body["avatar"] = who;
    body["action"] = AeloActivity::pairWord(step);
    AurexaShop::requestActivity("contact", body, [session, who](const LLSD& result) {
        if (session != gAgent.getSessionID()) return;
        pairBusy = false;
        if (result.has("error") || result["avatar"].asUUID() != who)
        {
            pairLater[who] = LLFrameTimer::getElapsedSeconds() + 600.;
            return;
        }
        const auto relation = AeloActivity::relation(result["relation"].asString());
        if (relation == AeloActivity::Relation::None) contacts.erase(who);
        else contacts[who] = relation;
        profileReads.erase(who); // what they share shows at once
    });
}

std::string activityLabel(const std::string& mode)
{
    if (mode == "photo") return "Taking photos";
    if (mode == "pose") return "Posing";
    if (mode == "creating") return "Creating";
    if (mode == "watch") return "Watching together";
    return {};
}

std::string presenceLabel(const std::string& presence)
{
    if (presence == "away") return "Away";
    if (presence == "busy") return "Do Not Disturb";
    if (presence == "creating") return "Creating";
    if (presence == "invisible") return "Invisible";
    return presence == "available" ? "Available" : "";
}

struct Game
{
    std::string_view id;
    const char* name;
    const char* emblem;
};
constexpr std::array<Game, 8> games = {{
    {"second-life", "Second Life", "◈"}, {"fortnite", "Fortnite", "ϟ"},
    {"gta-v", "Grand Theft Auto V", "V"}, {"minecraft", "Minecraft", "▦"},
    {"roblox", "Roblox", "◇"}, {"sims-4", "The Sims 4", "✿"},
    {"valorant", "VALORANT", "⌖"}, {"call-of-duty", "Call of Duty", "✦"},
}};

const Game* findGame(std::string_view id)
{
    const auto found = std::find_if(games.begin(), games.end(), [id](const Game& game) { return game.id == id; });
    return found == games.end() ? nullptr : &*found;
}

std::string cardPosition(const LLSD& card)
{
    const auto position = card["position"].asString();
    return position == "below" || position == "bottom" ? position : "above";
}

bool cardField(const LLSD& card, const char* field)
{
    return !card.has(field) || card[field].asBoolean();
}

int reach(const std::string& audience)
{
    return audience == "everyone" ? 3 : audience == "friends" ? 2 : audience == "close" ? 1 : 0;
}

// What is saved for you now, with what still waits to be sent.
RPSocial::Sharing readSharing()
{
    RPSocial::Sharing out;
    out.loaded = localStatus.loaded;
    out.linked = AurexaShopAccount::linked();
    // A song is shared only once Music was switched on in the Activity window.
    out.music = gSavedPerAccountSettings.getBOOL("AeloActivityShareMusic") && gSavedSettings.getBOOL("AeloSpotifyNowPlaying");
    out.others = gSavedSettings.getBOOL("RPActivityCardEnabled");
    out.cardPosition = cardPosition(ownCardSettings);
    const auto look = static_cast<const LLSD&>(ownCardSettings)["background"].asString();
    if (look == "profile" || look == "collection") out.cardLook = look;
    if (!out.loaded) return out;
    const auto settings = localActivityFields(LLSD());
    const LLSD& preferences = settings["preferences"];
    const LLSD& draft = settings["draft"];
    const LLSD& stored = localStatus.data;
    const bool published = stored["pending"].isMap() ? stored["pending"]["published"].asBoolean() : stored["published"].asBoolean();
    const bool consent = preferences["consent"].asBoolean();
    // There used to be one audience for your status and one for the rest.
    // Now there is one: the smaller of the two, so nothing is ever shown to
    // more people than was chosen.
    const int viewerReach = reach(preferences["audience"].asString());
    const int statusReach = preferences.has("manual_audience") ? reach(preferences["manual_audience"].asString()) : viewerReach;
    // Never set up, or shown to nobody: the one switch then turns on your
    // status, what you do in Aelo and Watch Together, for friends.
    const bool untouched = (viewerReach == 0 && statusReach == 0) || (!consent && preferences["revision"].asInteger() == 0);
    if (!untouched)
    {
        out.status = preferences["manual_enabled"].asBoolean() && statusReach > 0;
        out.viewer = preferences["viewer"].asBoolean() && viewerReach > 0;
        out.watch = (preferences.has("watch_enabled") ? preferences["watch_enabled"].asBoolean() : preferences["viewer"].asBoolean()) &&
            viewerReach > 0;
        out.hideRoom = preferences["watch_hide_room"].asBoolean();
        int widest = viewerReach > 0 ? viewerReach : statusReach;
        if (out.status && statusReach < widest) widest = statusReach;
        out.everyone = widest == 3;
        out.closeOnly = widest == 1;
        out.on = out.linked && consent && published;
    }
    const auto presence = draft["presence"].asString();
    out.presence = presence == "away" || presence == "busy" || presence == "invisible" || presence == "playing" ? presence : "available";
    out.line = draft["manual"].asString();
    out.detail = draft["subtitle"].asString();
    out.game = out.presence == "playing" ? draft["game"].asString() : std::string();
    out.clears = draft["clears"].asInteger() > std::time(nullptr) ? static_cast<S32>(draft["clears"].asInteger()) : 0;
    return out;
}

// Where your card sits on your profile, and its look.
bool cardBusy = false;
void saveCardLook(const std::string& position, const std::string& look)
{
    if (cardBusy) return;
    LLSD card;
    for (const char* field : cardFields) card[field] = cardField(ownCardSettings, field);
    card["position"] = position == "below" || position == "bottom" ? position : std::string("above");
    card["background"] = look == "profile" || look == "collection" ? look : std::string("plain");
    LLSD body;
    body["card"] = card;
    body["revision"] = static_cast<const LLSD&>(ownCardSettings)["revision"].asInteger();
    // Shown at once; the service's answer settles it.
    ownCardSettings["position"] = card["position"];
    ownCardSettings["background"] = card["background"];
    cardBusy = true;
    const auto session = gAgent.getSessionID();
    AurexaShop::requestActivity("layout", body, [session](const LLSD& result) {
        if (session != gAgent.getSessionID()) return;
        cardBusy = false;
        if (!result.has("error") && result["avatar"].asUUID() == gAgent.getID())
        {
            takeOwn(result);
            clearProfileReads();
            return;
        }
        // Not taken: read what the service has, so the window shows that.
        localStatus.readServer = false;
        localStatus.next = 0.;
    });
}

RPSocial::ActivityCard setupCard(const LLSD& card)
{
    if (!cardField(card, "show")) return {};
    return {cardPosition(card), "ACTIVITY  \xC2\xB7  ONLY YOU", "Share what you are doing",
            cardField(card, "subtitle") ? "Your music, your status and what you do in Aelo, for your friends." : "",
            cardField(card, "icon") ? "\xE2\x9C\xA6" : "", "", card["background"].asString(), "", true};
}

// A song, as a card. age is how long ago it was read or heard of.
RPSocial::ActivityCard musicCard(const AeloActivity::Song& song, F64 age, const LLSD& card)
{
    RPSocial::ActivityCard output;
    if (song.title.empty() || !cardField(card, "show")) return output;
    output.position = cardPosition(card);
    output.background = card["background"].asString();
    std::string app = song.app;
    LLStringUtil::toUpper(app);
    output.category = app.empty() ? std::string("LISTENING") : "LISTENING ON " + app;
    output.title = song.title;
    if (cardField(card, "subtitle")) output.subtitle = song.artist;
    if (cardField(card, "icon"))
    {
        output.icon = "\xE2\x99\xAA";
        if (spotifyArtworkURL(song.cover)) output.spotifyCover = song.cover;
    }
    if (song.link.size() == 22 && spotifyAlphanumeric(song.link)) output.spotifyTrack = song.link;
    output.musicFind = song.artist.empty() ? song.title : song.title + " " + song.artist;
    if (song.length > 0) output.spotifyProgress = F32(AeloActivity::positionNow(song, age)) / F32(song.length);
    return output;
}

// The song the service says a resident is playing: as their own viewer read
// it, or from a Spotify account they connected before.
AeloActivity::Song songFrom(const LLSD& music)
{
    AeloActivity::Song song;
    song.title = AeloActivity::tidy(music["title"].asString());
    song.artist = AeloActivity::tidy(music["artist"].asString());
    song.album = AeloActivity::tidy(music["album"].asString());
    const bool connected = music.has("id");
    const auto app = music["app"].asString();
    for (const auto& known : AeloActivity::kMusicApps)
        if (app == known.name) song.app = app;
    if (connected) song.app = "Spotify";
    song.link = (connected ? music["id"] : music["track"]).asString();
    song.cover = (connected ? music["artwork"] : music["cover"]).asString();
    const auto length = (connected ? music["duration_ms"] : music["length"]).asInteger();
    const auto position = (connected ? music["progress_ms"] : music["position"]).asInteger();
    if (length > 0 && length <= 86400000 && position >= 0 && position <= length)
    {
        song.length = length;
        song.position = position;
    }
    song.playing = true;
    return song;
}

// What is happening now comes before a line that was typed: a room being
// watched, a song, a game or the typed line, then what the viewer is used for.
RPSocial::ActivityCard makeActivityCard(const LLSD& activity, const LLSD& card, S32 age, const RPSocial::ActivityCard& music = {})
{
    const auto presence = activity["presence"].asString();
    if (presence == "invisible" || !cardField(card, "show")) return {};
    const auto mode = activity["activity"].asString();
    const auto manual = activity["manual"].isString() ? activity["manual"].asString() : "";
    const auto subtitle = activity["subtitle"].isString() ? activity["subtitle"].asString() : "";
    if (manual.size() > 384 || subtitle.size() > 400) return {};

    const auto* game = presence == "playing" ? findGame(activity["game"].asString()) : nullptr;
    const auto viewer = mode == "watch" ? std::string() : activityLabel(mode);
    const auto mood = presence == "available" ? std::string() : presenceLabel(presence);
    AeloActivity::Have have;
    have.watch = mode == "watch" || activity["watching"].asBoolean();
    have.music = bool(music);
    have.status = game || !manual.empty();
    have.viewer = !viewer.empty();
    const auto pick = AeloActivity::show(have);
    if (pick == AeloActivity::Show::Music) return music;
    if (pick == AeloActivity::Show::Nothing && mood.empty()) return {};
    const bool chooseWatch = pick == AeloActivity::Show::Watch;
    const bool chooseViewer = pick == AeloActivity::Show::Viewer;
    const bool chooseManual = !chooseWatch && !chooseViewer;
    RPSocial::ActivityCard output;
    output.position = cardPosition(card);
    output.background = card["background"].asString();
    output.category = chooseWatch ? "WATCH TOGETHER" : chooseViewer ? "IN AELO" : game ? "PLAYING" : "STATUS";
    output.title = chooseWatch ? "Watching together" : chooseViewer ? viewer : game ? game->name : !manual.empty() ? manual : mood;
    const auto& watchRoom = activity["watch"];
    if (chooseWatch && watchRoom.isMap())
    {
        const auto name = watchRoom["name"].asString();
        const auto video = watchRoom["video"].asString();
        output.title = name.empty() ? (watchRoom["private"].asBoolean() && video.empty() ? "In a private room" : "Watching in Watch Together") : name;
        if (cardField(card, "subtitle")) output.subtitle = video;
    }
    if (output.title.empty()) return {};
    if (cardField(card, "subtitle") && chooseManual)
        output.subtitle = !subtitle.empty() ? subtitle : game ? manual : !manual.empty() ? mood : "";
    if (cardField(card, "icon"))
        output.icon = chooseWatch ? "\xE2\x96\xB6" : chooseManual && game ? game->emblem : chooseViewer && mode == "photo" ? "\xE2\x96\xA3" :
                      chooseManual && presence == "away" ? "\xE2\x97\x90" : chooseManual && presence == "busy" ? "\xE2\x88\x92" : "\xE2\x9C\xA6";
    if (chooseManual && game) output.source = "G";
    if (cardField(card, "elapsed") && activity["elapsed"].isInteger())
    {
        const auto elapsed = llclamp(activity["elapsed"].asInteger(), 0, 86400) + age;
        const auto time = elapsed >= 3600 ? llformat("%d:%02d:%02d", elapsed/3600, elapsed/60%60, elapsed%60)
                                         : llformat("%d:%02d", elapsed/60, elapsed%60);
        output.elapsed = "\xE2\x97\xB7  " + time + " elapsed";
    }
    return output;
}

// Your own card is made here, from what this viewer knows: there is nothing
// to wait for, and it says on it who sees it.
RPSocial::ActivityCard ownCard(const RPSocial::Sharing& share)
{
    if (!share.loaded) return {};
    const LLSD& card = ownCardSettings;
    RPSocial::ActivityCard output;
    if (share.presence == "invisible")
    {
        if (!cardField(card, "show")) return {};
        output.position = cardPosition(card);
        output.background = card["background"].asString();
        output.category = "INVISIBLE";
        output.title = "Nothing is shared";
        if (cardField(card, "subtitle")) output.subtitle = "Nobody sees your activity while you are invisible.";
        if (cardField(card, "icon")) output.icon = "\xE2\x88\x92";
    }
    else
    {
        LLSD activity;
        activity["presence"] = share.status ? share.presence : std::string("available");
        if (share.status)
        {
            activity["manual"] = share.line;
            activity["subtitle"] = share.detail;
            activity["game"] = share.game;
        }
        activity["activity"] = share.viewer ? viewerActivity() : std::string("none");
        activity["watching"] = share.watch && watching();
        const auto& playing = AeloMusic::song();
        output = makeActivityCard(activity, card, 0, share.music && playing ? musicCard(playing, AeloMusic::songAge(), card) : RPSocial::ActivityCard{});
    }
    if (!output) return share.on ? output : setupCard(card);
    output.category += !share.on || share.presence == "invisible" ? "  \xC2\xB7  ONLY YOU" : share.everyone ? "  \xC2\xB7  EVERYONE ON AELO" : "  \xC2\xB7  FRIENDS";
    return output;
}

S32 statusExpiry(const std::string& choice)
{
    const auto now = std::time(nullptr);
    if (choice == "30") return static_cast<S32>(now + 1800);
    if (choice == "60") return static_cast<S32>(now + 3600);
    if (choice != "today") return 0;
    const std::tm* local = std::localtime(&now);
    if (!local) return 0;
    auto midnight = *local;
    ++midnight.tm_mday;
    midnight.tm_hour = midnight.tm_min = midnight.tm_sec = 0;
    midnight.tm_isdst = -1;
    const auto end = std::mktime(&midnight);
    return end > now ? static_cast<S32>(end) : 0;
}

}

void RPSocial::watchActivity(bool active, bool host)
{
    const bool changed = watching() != active || watchingHost != (active && host);
    watchingSession = gAgent.getSessionID();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    watchingUntil = active ? now + 15. : 0.;
    watchingHost = active && host;
    if (changed && nextHeartbeat > now + 2.) nextHeartbeat = now + 2.;
    if (active && !gSavedPerAccountSettings.getBOOL("AeloActivityWatchAsked"))
    {
        gSavedPerAccountSettings.setBOOL("AeloActivityWatchAsked", true);
        LLSD args;
        args["MESSAGE"] = "To let friends see that you are watching, open Activity and switch on Share my activity.";
        LLNotificationsUtil::add("AurexaToolsNotice", args);
    }
}

void RPSocial::requestWatch(const LLUUID& host)
{
    if (host.isNull() || host == gAgent.getID() || locallyMuted(host)) return;
    if (profileActivity(host).watchJoin)
    {
        if (auto* watch = LLFloaterReg::getTypedInstance<LLFloaterAeloWatchTogether>("aelo_watch_together"))
            watch->joinActivity(host);
        return;
    }
    LLSD body;
    body["avatar"] = host;
    const auto session = gAgent.getSessionID();
    AurexaShop::requestActivity("watch-request", body, [host, session](const LLSD& result) {
        if (session != gAgent.getSessionID()) return;
        LLSD args;
        if (result["requested"].asBoolean() && result["avatar"].asUUID() == host)
            args["MESSAGE"] = "Request sent. Open World → Watch Together to see any approval.";
        else
        {
            const auto error = result["error"].asString();
            args["MESSAGE"] = error.empty() ? "Could not send the watch request." : error;
        }
        LLNotificationsUtil::add("AurexaToolsNotice", args);
    });
}

LLUIImagePtr RPSocial::spotifyArtwork(const std::string& url)
{
    if (!spotifyArtworkURL(url)) return {};
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (!spotifyCovers.count(url) && spotifyCovers.size() >= 8) return {};
    auto& cover = spotifyCovers[url];
    cover.touched = now;
    if (cover.image || now < cover.retry) return cover.image;
    cover.retry = now + 10.;
    const auto request = cover.request = ++coverRequest;
    LLCoros::instance().launch("AeloSpotifyCover", [url, request] {
        auto options = std::make_shared<LLCore::HttpOptions>();
        options->setTimeout(6);
        options->setTransferTimeout(10);
        options->setRetries(0);
        options->setFollowRedirects(false);
        options->setSSLVerifyPeer(true);
        options->setSSLVerifyHost(true);
        auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>(
            "AeloSpotifyCover", LLCore::HttpRequest::DEFAULT_POLICY_ID);
        const LLSD result = adapter->getRawAndSuspend(std::make_shared<LLCore::HttpRequest>(), url, options);
        auto found = spotifyCovers.find(url);
        if (found == spotifyCovers.end() || found->second.request != request ||
            LLFrameTimer::getElapsedSeconds() - found->second.touched > 3.) return;
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(
            result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        auto bytes = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
        if (!status || bytes.size() < 8 || bytes.size() > 524288) return;
        LLPointer<LLImageFormatted> encoded;
        if (bytes[0] == 0xff && bytes[1] == 0xd8) encoded = new LLImageJPEG();
        else if (bytes[0] == 0x89 && bytes[1] == 'P') encoded = new LLImagePNG();
        else return;
        auto* buffer = encoded->allocateData(static_cast<S32>(bytes.size()));
        if (!buffer) return;
        std::memcpy(buffer, bytes.data(), bytes.size());
        if (!encoded->updateData() || encoded->getWidth() < 1 || encoded->getWidth() > 1024 ||
            encoded->getHeight() < 1 || encoded->getHeight() > 1024) return;
        LLPointer<LLImageRaw> raw = new LLImageRaw();
        if (!encoded->decode(raw, 0.f)) return;
        auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
        if (texture) found->second.image = new LLUIImage(url, texture.get());
    });
    return {};
}

RPSocial::ActivityCard RPSocial::profileActivity(const LLUUID& subject)
{
    if (subject.isNull() || !AurexaShop::socialAvailable() || !gAgent.getRegion() || gDisconnected)
        return {};
    if (subject == gAgent.getID())
    {
        loadActivity();
        return ownCard(readSharing());
    }
    if (!gSavedSettings.getBOOL("RPActivityCardEnabled")) return {};
    const auto session = gAgent.getSessionID();
    const auto token = AurexaShopAccount::token();
    if (profileSession != session || profileToken != token)
    {
        profileSession = session;
        profileToken = token;
        clearProfileReads();
    }
    if (token.empty()) return {};
    if (locallyMuted(subject))
    {
        profileReads.erase(subject);
        return {};
    }
    if (!profileReads.count(subject) && profileReads.size() >= 32)
    {
        const auto oldest = std::min_element(profileReads.begin(), profileReads.end(), [](const auto& left, const auto& right) {
            return left.second.next < right.second.next;
        });
        profileReads.erase(oldest);
    }
    auto& read = profileReads[subject];
    const auto now = LLFrameTimer::getElapsedSeconds();
    if (now >= read.next)
    {
        read.next = now + 10.;
        const auto request = read.request = ++profileRequest;
        LLSD body;
        body["avatar"] = subject;
        AurexaShop::requestActivity("card", body, [subject, request, session](const LLSD& result) {
            auto entry = profileReads.find(subject);
            if (entry == profileReads.end() || request != entry->second.request ||
                session != gAgent.getSessionID() || locallyMuted(subject)) return;
            auto& current = entry->second;
            current.received = LLFrameTimer::getElapsedSeconds();
            if (result.has("error") || result["avatar"].asUUID() != subject)
            {
                current.expires = 0.;
                current.response = LLSD();
                return;
            }
            current.response = result;
            const LLSD& ttl = static_cast<const LLSD&>(current.response)["activity"]["ttl"];
            current.expires = current.received + (ttl.isInteger() ? llclamp(ttl.asInteger(), 0, 15) : 0);
            if (result["music"].isMap() || result["spotify"].isMap()) current.next = current.received + 5.;
        });
    }
    const auto& response = static_cast<const LLSD&>(read.response);
    const auto& card = response["card"];
    const bool validCard = std::all_of(cardFields.begin(), cardFields.end(),
        [&card](const char* field) { return card[field].isBoolean(); });
    const F64 age = now - read.received;
    // Their song: as their own viewer read it, or from a Spotify account they
    // connected before.
    const auto& music = response["music"].isMap() ? response["music"] : response["spotify"];
    const bool musicFresh = music["ttl"].isInteger() && age < llclamp(music["ttl"].asInteger(), 0, 15);
    auto song = musicFresh && validCard ? musicCard(songFrom(music), age, card) : ActivityCard{};
    if (!song)
    {
        // With an Aelo service from before this, a song shared with everyone
        // is the one on their name tag.
        auto label = AurexaShop::musicLabel(subject);
        LLStringUtil::trim(label);
        if (!label.empty())
        {
            AeloActivity::Song tagged;
            const auto dash = label.find(" \xE2\x80\x94 ");
            tagged.title = AeloActivity::tidy(label.substr(0, dash));
            if (dash != std::string::npos) tagged.artist = AeloActivity::tidy(label.substr(dash + 5));
            tagged.playing = true;
            song = musicCard(tagged, 0., LLSD());
        }
    }
    if (now < read.expires && validCard)
    {
        auto live = makeActivityCard(response["activity"], card, static_cast<S32>(age), song);
        live.watchRequest = response["watch_request"].isBoolean() && response["watch_request"].asBoolean();
        live.watchJoin = response["watch_join"].isBoolean() && response["watch_join"].asBoolean();
        if (live) return live;
    }
    return song;
}

void RPSocial::openMusic(const ActivityCard& card)
{
    if (card.spotifyTrack.size() == 22 && spotifyAlphanumeric(card.spotifyTrack))
        LLWeb::loadURLExternal("https://open.spotify.com/track/" + card.spotifyTrack);
    else if (!card.musicFind.empty())
        LLWeb::loadURLExternal("https://open.spotify.com/search/" + LLURI::escape(card.musicFind));
}

bool RPSocial::watchInPeople(const LLUUID& subject)
{
    if (subject.isNull() || subject == gAgent.getID() || gDisconnected ||
        watchRowsSession != gAgent.getSessionID() || watchRowsToken.empty() ||
        !gSavedSettings.getBOOL("RPActivityCardEnabled") || locallyMuted(subject)) return false;
    auto found = watchRows.find(subject);
    if (found == watchRows.end())
    {
        if (watchRows.size() >= 160) return false;
        found = watchRows.emplace(subject, WatchRow{}).first;
    }
    const auto now = LLFrameTimer::getElapsedSeconds();
    found->second.seen = now;
    return now < found->second.expires;
}

void RPSocial::update()
{
    tickActivitySettings();
    updateWatchRows();
    tidyCovers();
    {
        // Music and friends are looked at twice a second, not every frame.
        static F64 next = 0.;
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (now >= next)
        {
            next = now + .5;
            const auto share = readSharing();
            if (share.loaded)
            {
                tickMusic(share);
                tickPairs(share);
            }
        }
    }
    if (publisher.isNull()) return;
    if (publisher != gAgent.getID() || !gAgent.getRegion() || gDisconnected ||
        LLApp::isExiting() || !AurexaShop::socialAvailable())
    {
        setPublisher(LLUUID::null);
        return;
    }
    const auto now = LLFrameTimer::getElapsedSeconds();
    if (heartbeatPending || now < nextHeartbeat) return;
    heartbeatPending = true;
    nextHeartbeat = now + 25.;
    LLSD body;
    body["activity"] = publisherUsesViewer ? viewerActivity() : "none";
    const auto preferences = static_cast<const LLSD&>(localStatus.data)["preferences"];
    const bool watchOptIn = preferences.has("watch_enabled") ? preferences["watch_enabled"].asBoolean() :
        publisherUsesViewer && gSavedPerAccountSettings.getBOOL("AeloActivityShareWatch");
    body["watching"] = watchOptIn && watching();
    body["watch_host"] = body["watching"].asBoolean() && watchingHost;
    const auto generation = publishGeneration;
    const bool resuming = resumePublisher;
    AurexaShop::requestActivity(resuming ? "resume" : "heartbeat", body, [generation, resuming](const LLSD& result) {
        if (generation != publishGeneration) return;
        heartbeatPending = false;
        if (result["http_status"].asInteger() == 401)
        {
            setPublisher(LLUUID::null);
            localStatus.readServer = false;
            localStatus.next = LLFrameTimer::getElapsedSeconds() + 10.;
        }
        else if (result["active"].asBoolean()) resumePublisher = false;
        else if (result.has("active") && resuming) setPublisher(LLUUID::null);
        else if (result.has("active")) { resumePublisher = true; nextHeartbeat = 0.; }
    });
}

S32 RPSocial::BadgeRow::space() const
{
    S32 width = more ? gap + badgeCounter(more) : 0;
    for (S32 i = 0; i < count; ++i) width += (i ? gap : BADGE_GAP) + badges[i].pixels;
    return width;
}

S32 RPSocial::BadgeRow::tallest() const
{
    S32 pixels = 0;
    for (S32 i = 0; i < count; ++i) pixels = llmax(pixels, badges[i].pixels);
    return pixels;
}

LLRect RPSocial::BadgeRow::box(S32 i, S32 x, S32 y) const
{
    x += BADGE_GAP;
    for (S32 before = 0; before < i; ++before) x += badges[before].pixels + gap;
    const S32 pixels = badges[i].pixels, bottom = y - pixels / 2;
    return LLRect(x, bottom + pixels, x + pixels, bottom);
}

void RPSocial::BadgeRow::limit(S32 pixels)
{
    for (S32 i = 0; i < count; ++i) badges[i].pixels = llmin(badges[i].pixels, pixels);
}

bool RPSocial::BadgeRow::fit(S32 room, S32 least)
{
    if (count > 1 && space() > room)
    {
        const auto whole = badges;
        gap = 2;
        limit(least);
        while (count > 1 && space() > room) { --count; ++more; }
        // Those with a place share what is left of the room.
        const S32 pixels = least + llmax(0, room - space()) / count;
        badges = whole;
        limit(pixels);
    }
    return more == 0;
}

RPSocial::BadgeRow RPSocial::nameBadges(const LLSD& badges, BadgePlacement placement)
{
    BadgeRow row;
    if (!badges.isArray()) return row;
    for (const bool verified : {true, false})
    {
        S32 entry = 0;
        for (const auto& badge : llsd::inArray(badges))
        {
            const S32 at = entry++;
            const auto icon = badge["icon"].asString();
            if ((icon == "check") != verified || row.count == S32(row.badges.size())) continue;
            const auto mark = verified ? artworkMark(badge["artwork"].asString()) : icon == "star" ? BadgeMark::Star :
                icon == "diamond" ? BadgeMark::Diamond : icon == "heart" ? BadgeMark::Heart : BadgeMark::None;
            if (mark != BadgeMark::None) row.badges[row.count++] = {mark, badgePixels(badge, placement), at};
        }
    }
    return row;
}

RPSocial::BadgeRow RPSocial::nameBadges(const LLUUID& avatar, BadgePlacement placement)
{
    return nameBadges(AurexaShop::accountBadges(avatar, false), placement);
}

RPSocial::BadgeAppearance RPSocial::primaryBadge(const LLUUID& avatar, BadgePlacement placement)
{
    return nameBadges(avatar, placement).badges.front();
}

LLUIImagePtr RPSocial::badgeImage(BadgeMark mark)
{
    const S32 index = static_cast<S32>(mark)-firstArtwork;
    if (index>=0 && static_cast<size_t>(index)<badgeArtwork.size())
        return LLUI::getUIImage("AeloBadgeArt_"+std::string(badgeArtwork[index]));
    switch (mark)
    {
    case BadgeMark::Check: return LLUI::getUIImage("AeloAccountBadgeCheck");
    case BadgeMark::Star: return LLUI::getUIImage("AeloAccountBadgeStar");
    case BadgeMark::Diamond: return LLUI::getUIImage("AeloAccountBadgeDiamond");
    case BadgeMark::Heart: return LLUI::getUIImage("AeloAccountBadgeHeart");
    default: return nullptr;
    }
}

void RPSocial::drawBadges(const BadgeRow& row, S32 x, S32 y, F32 alpha)
{
    for (S32 i = 0; i < row.count; ++i)
        if (auto image = badgeImage(row.badges[i].mark)) image->draw(row.box(i, x, y), LLColor4::white % alpha);
    if (!row.more) return;
    const auto c = AeloRPDraw::colors();
    const S32 right = x + row.space();
    const LLRect coin(right - badgeCounter(row.more), y + 7, right, y - 7);
    const auto fill = AurexaProfileDraw::mix(c.surface, c.text, .16f) % alpha;
    AeloRPDraw::rounded(coin, 7.f, fill, fill);
    AeloRPDraw::text("+" + std::to_string(row.more), coin.getCenterX(), y, c.text % alpha, true, 40, 1);
}

LLColor4 RPSocial::badgeInk(const LLSD& badge, const LLColor4& text)
{
    const auto hex = badge["color"].asString();
    if (hex.size() != 7 || hex.front() != '#') return text;
    unsigned int rgb = 0;
    const auto end = hex.data() + hex.size();
    const auto parsed = std::from_chars(hex.data()+1, end, rgb, 16);
    if (parsed.ec != std::errc() || parsed.ptr != end) return text;
    LLColor4 ink = text;
    for (int channel = 0; channel < 3; ++channel)
    {
        const auto component = (rgb >> (16-8*channel)) & 255u;
        ink.mV[channel] = text.mV[channel]*.7f + F32(component)*(.3f/255.f);
    }
    return ink;
}

RPSocial::Sharing RPSocial::sharing()
{
    loadActivity();
    return readSharing();
}

std::string RPSocial::sharingNote()
{
    return localStatus.message;
}

bool RPSocial::musicWaitsForService()
{
    return musicOld;
}

bool RPSocial::setSharing(const Sharing& wanted)
{
    loadActivity();
    if (!localStatus.loaded) return false;
    const auto current = readSharing();
    if (wanted.others != current.others) gSavedSettings.setBOOL("RPActivityCardEnabled", wanted.others);
    if (wanted.music != current.music)
    {
        gSavedPerAccountSettings.setBOOL("AeloActivityShareMusic", wanted.music);
        // Sharing a song means reading it: the one switch does both.
        if (wanted.music) gSavedSettings.setBOOL("AeloSpotifyNowPlaying", true);
    }
    if (current.linked && (wanted.cardPosition != current.cardPosition || wanted.cardLook != current.cardLook))
        saveCardLook(wanted.cardPosition, wanted.cardLook);

    std::string presence = wanted.presence;
    if (presence != "away" && presence != "busy" && presence != "invisible" && presence != "playing") presence = "available";
    if (presence == "playing" && !findGame(wanted.game)) presence = "available";
    const std::string game = presence == "playing" ? wanted.game : std::string();
    const auto line = AeloActivity::tidy(wanted.line, 96), detail = AeloActivity::tidy(wanted.detail, 100);
    const auto today = std::time(nullptr);
    const S32 clears = wanted.clears > today && wanted.clears <= today + 90000 ? wanted.clears : 0;
    const bool on = wanted.on && current.linked;
    if (on == current.on && wanted.everyone == current.everyone && wanted.closeOnly == current.closeOnly &&
        wanted.status == current.status && wanted.viewer == current.viewer && wanted.watch == current.watch &&
        wanted.hideRoom == current.hideRoom && presence == current.presence && line == current.line &&
        detail == current.detail && game == current.game && clears == current.clears)
        return true;

    const auto settings = localActivityFields(LLSD());
    const int revision = settings["preferences"]["revision"].asInteger();
    const std::string audience = wanted.everyone ? "everyone" : wanted.closeOnly ? "close" : "friends";
    LLSD body;
    body["presence"] = presence;
    body["manual"] = line;
    body["subtitle"] = detail;
    body["game"] = game;
    // The one switch: off takes back the consent as well.
    body["consent"] = on;
    body["published"] = on;
    body["revision"] = revision;
    body["audience"] = audience;
    body["manual_audience"] = audience;
    body["manual_enabled"] = wanted.status;
    body["viewer"] = wanted.viewer;
    body["watch_enabled"] = wanted.watch;
    body["watch_hide_room"] = wanted.hideRoom;
    body["clears"] = clears;
    body["mutation"] = newMutation();
    if (!localStatus.data["preferences"].isMap()) localStatus.data["preferences"]["revision"] = revision;
    localStatus.data["version"] = 1;
    localStatus.data["avatar"] = gAgent.getID();
    localStatus.data["pending"] = body;
    localStatus.data.erase("unsynced");
    localStatus.replay = LLSD();
    localStatus.next = LLFrameTimer::getElapsedSeconds() + .5;
    if (!on) setPublisher(LLUUID::null);
    statusNotice("Saving\xE2\x80\xA6");
    persistActivity();
    return true;
}

void RPSocial::forgetSharing()
{
    loadActivity();
    if (!localStatus.loaded) return;
    localStatus.data.erase("pending");
    localStatus.data.erase("unsynced");
    localStatus.replay = LLSD();
    persistActivity();
    setPublisher(LLUUID::null);
    statusNotice("Deleting\xE2\x80\xA6");
    const auto avatar = localStatus.avatar, session = localStatus.session;
    LLSD body;
    body["avatar"] = avatar;
    AurexaShop::requestActivity("delete", body, [avatar, session](const LLSD& result) {
        if (!currentActivitySession(avatar, session)) return;
        if (result.has("error") || result["avatar"].asUUID() != avatar)
        {
            statusNotice("That could not be deleted. Try again in a moment.");
            return;
        }
        acceptActivitySettings(result, true);
        takeOwn(result);
        clearProfileReads();
        sentSong = AeloActivity::Sent();
        statusNotice("Your activity data was deleted. Nothing is shared.");
    });
}

std::string RPSocial::manualStatus()
{
    return sharing().line;
}

bool RPSocial::setManualStatus(const std::string& text)
{
    auto share = sharing();
    if (!share.loaded) return false;
    share.line = text;
    return setSharing(share);
}

namespace
{
struct Choice { const char* value; const char* title; };
constexpr Choice presenceChoices[AeloActivityPage::kPresences] = {{"available", "Available"}, {"away", "Away"},
    {"busy", "Do not disturb"}, {"playing", "Playing a game"}, {"invisible", "Invisible"}};
constexpr Choice clearChoices[AeloActivityPage::kClears] = {{"never", "Never"}, {"30", "30 min"}, {"60", "1 hour"}, {"today", "End of today"}};
constexpr Choice placeChoices[AeloActivityPage::kPlaces] = {{"above", "Above About"}, {"below", "Below About"}, {"bottom", "At the bottom"}};
constexpr Choice lookChoices[AeloActivityPage::kLooks] = {{"plain", "Plain"}, {"profile", "My profile look"}, {"collection", "My shop theme"}};
constexpr const char* shareSwitches[AeloActivityPage::kShares] = {"sw_music", "sw_viewer", "sw_watch", "sw_status"};
static_assert(games.size() == AeloActivityPage::kGames, "one key for each game");

std::string numbered(const char* prefix, int index)
{
    return prefix + std::to_string(index);
}
}

// One page. Every key saves at once: there is nothing to press afterwards.
bool LLFloaterRPSocial::postBuild()
{
    using Edit = std::function<void(RPSocial::Sharing&)>;
    const auto key = [this](const std::string& name, Edit edit)
    {
        getChild<LLButton>(name)->setClickedCallback([this, edit](LLUICtrl*, const LLSD&) { change(edit); });
    };
    key("sw_share", [](RPSocial::Sharing& share) { share.on = !share.on; });
    key("aud_0", [](RPSocial::Sharing& share) { share.everyone = share.closeOnly = false; });
    key("aud_1", [](RPSocial::Sharing& share) { share.everyone = true; share.closeOnly = false; });
    key("aud_2", [](RPSocial::Sharing& share) { share.everyone = false; share.closeOnly = true; });
    key("sw_others", [](RPSocial::Sharing& share) { share.others = !share.others; });
    key("sw_music", [](RPSocial::Sharing& share) { share.music = !share.music; });
    key("sw_viewer", [](RPSocial::Sharing& share) { share.viewer = !share.viewer; });
    key("sw_watch", [](RPSocial::Sharing& share) { share.watch = !share.watch; });
    key("sw_status", [](RPSocial::Sharing& share) { share.status = !share.status; });
    key("sw_room", [](RPSocial::Sharing& share) { share.hideRoom = !share.hideRoom; });
    for (int i = 0; i < AeloActivityPage::kPresences; ++i)
        key(numbered("pres_", i), [value = std::string(presenceChoices[i].value)](RPSocial::Sharing& share) {
            share.presence = value;
            if (value == "playing" && !findGame(share.game)) share.game = std::string(games[0].id);
        });
    for (int i = 0; i < AeloActivityPage::kGames; ++i)
        key(numbered("game_", i), [id = std::string(games[i].id)](RPSocial::Sharing& share) {
            share.presence = "playing";
            share.game = id;
        });
    for (int i = 0; i < AeloActivityPage::kClears; ++i)
        key(numbered("clear_", i), [this, i, choice = std::string(clearChoices[i].value)](RPSocial::Sharing& share) {
            mClear = i;
            share.clears = statusExpiry(choice);
        });
    for (int i = 0; i < AeloActivityPage::kPlaces; ++i)
        key(numbered("place_", i), [value = std::string(placeChoices[i].value)](RPSocial::Sharing& share) { share.cardPosition = value; });
    for (int i = 0; i < AeloActivityPage::kLooks; ++i)
        key(numbered("look_", i), [value = std::string(lookChoices[i].value)](RPSocial::Sharing& share) { share.cardLook = value; });
    getChild<LLButton>("music_setup")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aelo_now_playing"); });
    getChild<LLButton>("connect")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaShopAccount::connect(); });
    getChild<LLButton>("forget")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        // Asked once: the second click within a few seconds does it.
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (now >= mAskUntil)
        {
            mAskUntil = now + 6.;
            return;
        }
        mAskUntil = 0.;
        mWords = false;
        RPSocial::forgetSharing();
    });
    for (const char* name : {"line", "detail"})
    {
        auto* field = getChild<LLLineEditor>(name);
        field->setCommitOnFocusLost(true);
        field->setCommitCallback([this](LLUICtrl*, const LLSD&) { saveWords(); });
    }
    return true;
}

void LLFloaterRPSocial::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mWords = false;
    mClear = -1;
    mAskUntil = 0.;
    // Another device may have changed it: read it again.
    if (localStatus.loaded && !static_cast<const LLSD&>(localStatus.data)["pending"].isMap())
    {
        localStatus.readServer = false;
        localStatus.next = 0.;
    }
}

void LLFloaterRPSocial::change(const std::function<void(RPSocial::Sharing&)>& edit)
{
    auto share = RPSocial::sharing();
    if (!share.loaded) return;
    // What is typed but not yet entered goes along.
    if (mWords)
    {
        const auto line = getChild<LLLineEditor>("line")->getText(), detail = getChild<LLLineEditor>("detail")->getText();
        if (line != mLine) share.line = line;
        if (detail != mDetail) share.detail = detail;
    }
    edit(share);
    RPSocial::setSharing(share);
}

void LLFloaterRPSocial::saveWords()
{
    change([](RPSocial::Sharing&) {});
}

void LLFloaterRPSocial::draw()
{
    using namespace AeloActivityPage;
    const auto share = RPSocial::sharing();
    const bool ready = share.loaded && share.linked;
    const bool playing = share.presence == "playing";
    const auto page = AeloActivityPage::page(share.linked, playing, share.closeOnly);
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const auto rect = [H](const Box& box) { return LLRect(box.left, H - box.top, box.left + box.width, H - box.top - box.height); };
    const auto put = [&](const std::string& name, const Box& box, bool enabled)
    {
        auto* view = getChild<LLView>(name);
        view->setVisible(box.shown());
        if (box.shown() && view->getRect() != rect(box)) view->setShape(rect(box));
        view->setEnabled(enabled);
    };
    put("connect", page.connect, share.loaded);
    put("sw_share", page.master, ready);
    for (int i = 0; i < kAudiences; ++i) put(numbered("aud_", i), page.audience[i], ready);
    put("sw_others", page.others, true);
    put("music_setup", page.music, true);
    put("forget", page.forget, ready);
    for (int i = 0; i < kShares; ++i) put(shareSwitches[i], page.share[i], ready);
    put("sw_room", page.room, ready && share.watch);
    for (int i = 0; i < kPresences; ++i) put(numbered("pres_", i), page.presence[i], ready);
    put("line", page.line, ready);
    put("detail", page.detail, ready);
    for (int i = 0; i < kGames; ++i) put(numbered("game_", i), page.games[i], ready);
    for (int i = 0; i < kClears; ++i) put(numbered("clear_", i), page.clears[i], ready);
    for (int i = 0; i < kPlaces; ++i) put(numbered("place_", i), page.places[i], ready);
    for (int i = 0; i < kLooks; ++i) put(numbered("look_", i), page.looks[i], ready);

    // The two fields follow what is saved, but never while they are being typed in.
    if (share.loaded)
    {
        const auto follow = [this](const char* name, std::string& seen, const std::string& value)
        {
            if (mWords && value == seen) return;
            auto* field = getChild<LLLineEditor>(name);
            if (!mWords || field->getText() == seen) field->setText(value);
            seen = value;
        };
        follow("line", mLine, share.line);
        follow("detail", mDetail, share.detail);
        mWords = true;
    }

    const auto c = AeloRPDraw::colors();
    AeloCloseKey::place(this, LLRect(W - 44, H - 10, W - 12, H - 42));
    const std::string sub = "What you share, and who sees it";
    const S32 after = 20 + AeloRPDraw::textWidth("Activity", true, false) + 14;
    const bool ruled = AeloRPDraw::window(this, 14.f, {kHeader, after + AeloRPDraw::textWidth(sub, false), W - 48});
    LLFloater::draw();
    AeloRPDraw::text("Activity", 20, H - 26, c.text, true, 200, 0, false);
    AeloRPDraw::text(sub, after, H - 26, c.muted, false, 520);
    if (!ruled) gl_rect_2d(0, H - 52, W, H - 53, c.text % .08f);
    gl_rect_2d(page.card.right() + 12, H - 66, page.card.right() + 13, 20, c.text % .08f);

    const auto button = [this](const std::string& name) { return getChild<LLButton>(name); };
    const auto chip = [&](const std::string& name, const std::string& label, bool on)
    {
        auto* control = button(name);
        if (!control->getVisible()) return;
        const auto& b = control->getRect();
        const bool enabled = control->getEnabled();
        if (enabled || on) AeloRPDraw::wash(this, control, on, F32(b.getHeight()) * .5f);
        AeloRPDraw::text(label, b.getCenterX(), b.getCenterY(), !enabled ? c.muted % .6f : on ? c.text : c.muted, on, b.getWidth() - 8, 1);
    };
    const auto row = [&](const std::string& name, const std::string& label, const std::string& hint, bool on)
    {
        auto* control = button(name);
        if (!control->getVisible()) return;
        const auto& b = control->getRect();
        const bool enabled = control->getEnabled();
        const F32 lit = enabled && AeloRPDraw::hovered(this, control) ? .10f : .06f;
        AeloRPDraw::rounded(b, 12.f, c.text % lit, c.text % (lit * .5f));
        const S32 tall = llmin(24, b.getHeight() - 8);
        const LLRect track(b.mLeft + 12, b.getCenterY() + tall / 2, b.mLeft + 12 + tall * 11 / 6, b.getCenterY() - tall / 2);
        AeloRPDraw::toggle(control, track, on, enabled ? 1.f : .45f);
        const S32 x = track.mRight + 12, wide = b.mRight - x - 10;
        AeloRPDraw::text(label, x, b.getCenterY() + (hint.empty() ? 0 : 8), enabled ? c.text : c.muted, !hint.empty(), wide);
        if (!hint.empty()) AeloRPDraw::text(hint, x, b.getCenterY() - 9, c.muted, false, wide);
    };
    const auto heading = [&](const std::string& words, int top) { AeloRPDraw::text(words, page.share[0].left, H - top - 8, c.muted, true, 400); };
    const auto label = [&](const std::string& words, const Box& box)
    {
        AeloRPDraw::text(words, box.left, H - box.top - box.height / 2, c.muted, false, box.width);
    };

    // Left: your card as others see it, the one switch, and who sees it.
    drawCard(rect(page.card));
    if (!share.linked) AeloRPDraw::primary(this, button("connect"), "Connect your Aelo account");
    row("sw_share", "Share my activity", !share.on ? "Off \xC2\xB7 nothing is shared" : share.presence == "invisible" ?
        "On \xC2\xB7 hidden while you are invisible" : share.everyone ? "On \xC2\xB7 everyone on Aelo sees it" :
        share.closeOnly ? "On \xC2\xB7 your close friends see it" : "On \xC2\xB7 your friends see it", share.on);
    chip("aud_0", "My friends", !share.everyone && !share.closeOnly);
    chip("aud_1", "Everyone on Aelo", share.everyone);
    chip("aud_2", "Close friends", share.closeOnly);
    {
        const S32 x = page.hint.left, y = H - page.hint.top - 9, wide = page.hint.width;
        const char* first = "Friends are your Second Life friends who use Aelo";
        const char* second = "and who you let see when you are online.";
        if (!share.linked)
        {
            first = "Activity is shared through your Aelo account.";
            second = "Connect it once. After that it works by itself.";
        }
        else if (share.everyone)
        {
            first = "Anyone using Aelo sees it on your profile.";
            second = "Your song also shows above your head.";
        }
        else if (share.closeOnly)
        {
            first = "Only the close friends you picked before.";
            second = "Pick My friends to share with all your friends.";
        }
        AeloRPDraw::text(first, x, y, c.muted, false, wide);
        AeloRPDraw::text(second, x, y - 18, c.muted, false, wide);
    }
    row("sw_others", "Show what friends share on their profiles", "", share.others);
    AeloRPDraw::outlined(this, button("music_setup"), "Music app settings");
    if (button("forget")->getEnabled())
        AeloRPDraw::outlined(this, button("forget"), LLFrameTimer::getElapsedSeconds() < mAskUntil ? "Click again to delete" : "Delete my activity data");
    {
        const std::string saved = !share.loaded ? "Loading\xE2\x80\xA6" : !share.linked ? std::string() : RPSocial::sharingNote();
        std::string music = share.music ? AeloMusic::note() : std::string();
        if (share.on && share.music && !share.everyone && RPSocial::musicWaitsForService())
            music = "Friends see your song after the next Aelo service update.";
        const S32 x = page.note.left, y = H - page.note.top - 10;
        AeloRPDraw::text(saved, x, y, c.muted, false, page.note.width);
        AeloRPDraw::text(music, x, y - 18, c.muted, false, page.note.width);
    }

    // Right: what is shared.
    heading("WHAT TO SHARE", page.headShare);
    row("sw_music", "Music", "The song in your music app", share.music);
    row("sw_viewer", "What I do in Aelo", "Posing, building, photos", share.viewer);
    row("sw_watch", "Watch Together", "That you are watching", share.watch);
    row("sw_status", "My status", "Your status and its line", share.status);
    row("sw_room", "Hide the room\xE2\x80\x99s name", "", share.hideRoom);

    heading("STATUS", page.headStatus);
    for (int i = 0; i < kPresences; ++i) chip(numbered("pres_", i), presenceChoices[i].title, share.presence == presenceChoices[i].value);
    for (int i = 0; i < kGames; ++i) chip(numbered("game_", i), games[i].name, playing && share.game == games[i].id);
    label("Clear after", page.clearLabel);
    for (int i = 0; i < kClears; ++i) chip(numbered("clear_", i), clearChoices[i].title, i == 0 ? share.clears == 0 : share.clears > 0 && mClear == i);
    if (share.clears > 0)
    {
        const std::time_t at = share.clears;
        if (const std::tm* local = std::localtime(&at)) label(llformat("at %d:%02d", local->tm_hour, local->tm_min), page.clearNote);
    }

    heading("CARD ON MY PROFILE", page.headProfile);
    label("Where", page.placeLabel);
    for (int i = 0; i < kPlaces; ++i) chip(numbered("place_", i), placeChoices[i].title, share.cardPosition == placeChoices[i].value);
    label("Look", page.lookLabel);
    for (int i = 0; i < kLooks; ++i) chip(numbered("look_", i), lookChoices[i].title, share.cardLook == lookChoices[i].value);
    // The header is painted here, so the close key needs its mark painted too.
    AeloCloseKey::paint(this);
}

// Your card, as those you share with see it.
void LLFloaterRPSocial::drawCard(const LLRect& box)
{
    const auto c = AeloRPDraw::colors();
    const auto plain = AurexaProfileDraw::mix(c.surface, c.text, .05f);
    AeloRPDraw::rounded(box, 14.f, c.text % .12f, c.text % .12f);
    LLRect face(box);
    face.stretch(-1);
    AeloRPDraw::rounded(face, 13.f, plain, plain);
    const LLUUID self = gAgent.getID();
    LLAvatarName name;
    const std::string display = LLAvatarNameCache::get(self, &name) ? name.getDisplayName() : std::string("Loading\xE2\x80\xA6");
    const LLRect picture(box.mLeft + 16, box.mTop - 16, box.mLeft + 60, box.mTop - 60);
    AeloAvatarPortrait::draw(self, display, picture);
    const S32 beside = box.getWidth() - 148;
    AeloAvatarPortrait::name(self, display, picture.mRight + 12, picture.getCenterY() + 9, beside, c.text);
    const auto activity = RPSocial::profileActivity(self);
    if (!activity)
    {
        AeloRPDraw::text("Nothing to show yet.", box.mLeft + 16, box.mTop - 96, c.text, true, box.getWidth() - 32);
        AeloRPDraw::text("Play a song, pick a status or type what you are doing.", box.mLeft + 16, box.mTop - 118, c.muted,
            false, box.getWidth() - 32);
        return;
    }
    AeloRPDraw::text(activity.category, picture.mRight + 12, picture.getCenterY() - 9, activity.setup ? c.muted : c.good, false, beside);
    const LLRect art(box.mRight - 60, box.mTop - 16, box.mRight - 16, box.mTop - 60);
    if (auto cover = RPSocial::spotifyArtwork(activity.spotifyCover))
        AeloRPDraw::rounded(art, 8.f, LLColor4::white, LLColor4::white, cover->getImage(), cover->getClipRegion());
    else if (!activity.icon.empty())
    {
        AeloRPDraw::rounded(art, 10.f, c.accent % .18f, c.accent % .18f);
        AeloRPDraw::text(activity.icon, art.getCenterX(), art.getCenterY(), c.text, true, 40, 1, false);
    }
    S32 y = box.mTop - 92;
    AeloRPDraw::text(activity.title, box.mLeft + 16, y, c.text, true, box.getWidth() - 32, 0, false);
    y -= 22;
    for (const auto* line : {&activity.subtitle, &activity.elapsed})
    {
        if (line->empty()) continue;
        AeloRPDraw::text(*line, box.mLeft + 16, y, c.muted, false, box.getWidth() - 32);
        y -= 20;
    }
    if (activity.spotifyProgress >= 0.f)
    {
        const S32 left = box.mLeft + 16, right = box.mRight - 16, low = box.mBottom + 16;
        gl_rect_2d(left, low + 3, right, low, c.track);
        gl_rect_2d(left, low + 3, left + S32(F32(right - left) * llclamp(activity.spotifyProgress, 0.f, 1.f)), low, c.good);
    }
}
