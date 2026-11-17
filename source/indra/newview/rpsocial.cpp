/** Aelo profile badges and activity UI. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"

#include "rpsocial.h"
#include "llaurexashop.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llaurexarp.h"
#include "llaelophotostudio.h"
#include "llaelonowplaying.h"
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
#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <ctime>
#include <map>
#include <mutex>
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
F64 nextSpotifyPoll = 0.;
LLUUID spotifyPollSession;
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
                localStatus.data["unsynced"] = pending;
                localStatus.data.erase("pending");
                localStatus.readServer = false;
                localStatus.next = 0.;
                statusNotice(http == 409 ? "A newer status was saved on another device. Review your draft and save again." :
                    "Activity was saved locally. Review your settings before syncing again.");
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
        if (save)
        {
            localStatus.data.erase("pending");
            localStatus.data.erase("unsynced");
            statusNotice("Activity saved.");
            clearProfileReads();
        }
        acceptActivitySettings(result, save);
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

void spotifyRequest(const std::string& action, const LLSD& body, AurexaShopAPI::Done done)
{
    const auto token = AurexaShopAccount::token();
    const auto session = gAgent.getSessionID();
    const auto base = AurexaShopAPI::endpoint();
    if (token.empty() || !AurexaShop::socialAvailable() || !gAgent.getRegion())
    {
        LLSD error;
        error["error"] = "Connect your Aelo shop account to manage Spotify.";
        done(error);
        return;
    }
    AurexaShopAPI::request(base, "/v1/spotify/" + action, token, body, [token, session, base, done](LLSD result) {
        if (session == gAgent.getSessionID() && token == AurexaShopAccount::token() && base == AurexaShopAPI::endpoint())
            done(result);
    });
}

void updateSpotify()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    for (auto it = spotifyCovers.begin(); it != spotifyCovers.end();)
    {
        if (now - it->second.touched > 16.) it = spotifyCovers.erase(it);
        else ++it;
    }
    if (spotifyPollSession != gAgent.getSessionID())
    {
        spotifyPollSession = gAgent.getSessionID();
        nextSpotifyPoll = 0.;
        spotifyCovers.clear();
    }
    if (now < nextSpotifyPoll || !gSavedPerAccountSettings.getBOOL("AeloActivitySpotifyConnected") ||
        !gAgent.getRegion() || gDisconnected || LLApp::isExiting() || gAgent.getAFK() ||
        !gViewerWindow || !gViewerWindow->getWindow() || gViewerWindow->getWindow()->getMinimized())
        return;
    nextSpotifyPoll = now + 15.;
    spotifyRequest("poll", LLSD::emptyMap(), [](const LLSD& result) {
        if (result["connected"].isBoolean())
            gSavedPerAccountSettings.setBOOL("AeloActivitySpotifyConnected", result["connected"].asBoolean());
        if (result["testing_limited"].asBoolean() || !result["connected"].isBoolean())
            nextSpotifyPoll = LLFrameTimer::getElapsedSeconds() + 45.;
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

RPSocial::ActivityCard setupCard(const LLSD& card)
{
    if (!cardField(card, "show")) return {};
    return {cardPosition(card), "ACTIVITY  ·  ONLY YOU", "Set up your Activity Card",
            cardField(card, "subtitle") ? "Choose what to share with other Aelo users." : "",
            cardField(card, "icon") ? "✦" : "", "", card["background"].asString(), "", true};
}

RPSocial::ActivityCard makeActivityCard(const LLSD& activity, const LLSD& card, S32 age)
{
    const auto presence = activity["presence"].asString();
    if (presence == "invisible" || !cardField(card, "show")) return {};
    const auto mode = activity["activity"].asString();
    const auto manual = activity["manual"].isString() ? activity["manual"].asString() : "";
    const auto subtitle = activity["subtitle"].isString() ? activity["subtitle"].asString() : "";
    if (manual.size() > 384 || subtitle.size() > 400) return {};

    const auto pin = card["pin"].asString();
    const auto* game = presence == "playing" ? findGame(activity["game"].asString()) : nullptr;
    const bool watch = mode == "watch" || activity["watching"].asBoolean();
    const auto status = presenceLabel(presence);
    const auto viewer = mode == "watch" ? std::string() : activityLabel(mode);
    const bool hasManual = game || !manual.empty() || !status.empty();
    enum class Source { Manual, Viewer, Watch };
    Source source = Source::Manual;
    if (pin == "watch" && watch) source = Source::Watch;
    else if (pin == "viewer" && !viewer.empty()) source = Source::Viewer;
    else if (!(pin == "manual" && hasManual) && !game && manual.empty())
    {
        if (!viewer.empty()) source = Source::Viewer;
        else if (watch) source = Source::Watch;
    }
    const bool chooseWatch = source == Source::Watch;
    const bool chooseManual = source == Source::Manual;
    RPSocial::ActivityCard output;
    output.position = cardPosition(card);
    output.background = card["background"].asString();
    output.category = chooseWatch ? "WATCH TOGETHER" : chooseManual ? (game ? "PLAYING" : "STATUS") : "VIEWER ACTIVITY";
    output.title = chooseWatch ? "Watching together" : chooseManual ? (game ? game->name : !manual.empty() ? manual : status) : viewer;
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
        output.subtitle = !subtitle.empty() ? subtitle : game ? manual : "";
    if (cardField(card, "icon"))
        output.icon = chooseWatch ? "▶" : chooseManual && game ? game->emblem : !chooseManual && mode == "photo" ? "▣" :
                      chooseManual && presence == "away" ? "◐" : chooseManual && presence == "busy" ? "−" : "✦";
    if (chooseManual && game) output.source = "G";
    if (cardField(card, "elapsed") && activity["elapsed"].isInteger())
    {
        const auto elapsed = llclamp(activity["elapsed"].asInteger(), 0, 86400) + age;
        const auto time = elapsed >= 3600 ? llformat("%d:%02d:%02d", elapsed/3600, elapsed/60%60, elapsed%60)
                                         : llformat("%d:%02d", elapsed/60, elapsed%60);
        output.elapsed = "◷  " + time + " elapsed";
    }
    return output;
}

RPSocial::ActivityCard localActivityCard(const LLSD& card, std::string_view source = {})
{
    if (!cardField(card, "show")) return {};
    RPSocial::ActivityCard output;
    output.position = cardPosition(card);
    output.background = card["background"].asString();
    if (source != "watch" && gSavedPerAccountSettings.getBOOL("AeloActivityLocalSpotify"))
    {
        const LLSD music = AeloMusic::metadata();
        output.title = music["title"].asString();
        if (!output.title.empty())
        {
            output.category = "LISTENING ON SPOTIFY  ·  ONLY YOU";
            const auto artist = music["artist"].asString();
            if (cardField(card, "subtitle")) output.subtitle = artist;
            if (cardField(card, "icon"))
            {
                const auto letters = utf8str_to_wstring(artist);
                output.icon = letters.empty() ? "♪" : wstring_to_utf8str(letters.substr(0, 1));
                output.source = "♪";
            }
            return output;
        }
    }
    if (source != "spotify" && watching())
    {
        output.category = "WATCH TOGETHER  ·  ONLY YOU";
        output.title = "Watching together";
        if (cardField(card, "icon")) output.icon = "▶";
        return output;
    }
    return {};
}

RPSocial::ActivityCard connectedSpotifyCard(const LLSD& music, const LLSD& card)
{
    const auto id = music["id"].asString();
    const auto title = music["title"].asString();
    const auto artist = music["artist"].asString();
    if (!cardField(card, "show") || id.size() != 22 || !spotifyAlphanumeric(id) ||
        title.empty() || title.size() > 640 || artist.size() > 640)
        return {};
    RPSocial::ActivityCard output;
    output.position = cardPosition(card);
    output.background = card["background"].asString();
    output.category = music["explicit"].asBoolean() ? "LISTENING  ·  EXPLICIT" : "LISTENING";
    output.title = title;
    if (cardField(card, "subtitle")) output.subtitle = artist;
    if (cardField(card, "icon"))
    {
        output.icon = "♪";
        const auto url = music["artwork"].asString();
        if (spotifyArtworkURL(url)) output.spotifyCover = url;
    }
    output.spotifyTrack = id;
    const auto duration = music["duration_ms"].asInteger();
    const auto progress = music["progress_ms"].asInteger();
    if (duration > 0 && duration <= 86400000 && progress >= 0 && progress <= duration)
        output.spotifyProgress = 100.f * F32(progress) / F32(duration);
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

std::string relationLabel(const std::string& relation)
{
    if (relation == "incoming") return "Friend request received";
    if (relation == "outgoing") return "Friend request sent";
    if (relation == "friend") return "Aelo friend";
    if (relation == "close") return "Aelo close friend";
    if (relation == "blocked") return "Blocked on Aelo";
    return "No Aelo friendship";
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
        args["MESSAGE"] = "To share Watch Together, open your Activity settings, choose an audience, and enable Show Watch Together.";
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
    const bool own = subject == gAgent.getID();
    if (!own && !gSavedSettings.getBOOL("RPActivityCardEnabled")) return {};
    if (own)
    {
        auto* editor = LLFloaterReg::findTypedInstance<LLFloaterRPSocial>("rp_activity", LLSD(subject));
        ActivityCard preview;
        if (editor && editor->previewActivity(subject, preview)) return preview;
    }

    const auto session = gAgent.getSessionID();
    const auto token = AurexaShopAccount::token();
    if (profileSession != session || profileToken != token)
    {
        profileSession = session;
        profileToken = token;
        clearProfileReads();
    }
    if (token.empty())
    {
        if (!own) return {};
        const auto local = localActivityCard(LLSD());
        return local ? local : setupCard(LLSD());
    }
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
        AurexaShop::requestActivity(own ? "state" : "card", body, [subject, request, session](const LLSD& result) {
            auto entry = profileReads.find(subject);
            if (entry == profileReads.end() || request != entry->second.request ||
                session != gAgent.getSessionID() || locallyMuted(subject)) return;
            auto& current = entry->second;
            current.received = LLFrameTimer::getElapsedSeconds();
            if (result.has("error") || result["avatar"].asUUID() != subject)
            {
                current.expires = 0.;
                current.response.erase("spotify");
                return;
            }
            current.response = result;
            const LLSD& ttl = static_cast<const LLSD&>(current.response)["activity"]["ttl"];
            current.expires = current.received + (ttl.isInteger() ? llclamp(ttl.asInteger(), 0, 15) : 0);
            if (result["spotify"].isMap()) current.next = current.received + 5.;
        });
    }
    const auto& response = static_cast<const LLSD&>(read.response);
    const auto& card = response["card"];
    const bool validCard = std::all_of(cardFields.begin(), cardFields.end(),
        [&card](const char* field) { return card[field].isBoolean(); });
    const auto& music = response["spotify"];
    const auto pin = card["pin"].asString();
    const bool musicFresh = music["ttl"].isInteger() &&
        now - read.received < llclamp(music["ttl"].asInteger(), 0, 8);
    const auto spotify = musicFresh && (own || validCard) ? connectedSpotifyCard(music, card) : ActivityCard{};
    if (spotify && (pin == "spotify" || now >= read.expires)) return spotify;
    if (now < read.expires && (own || validCard))
    {
        LLSD activity = response["activity"];
        if (own && response["preferences"].has("manual_enabled") &&
            !response["preferences"]["manual_enabled"].asBoolean() && activity["presence"].asString() != "invisible")
            activity.erase("presence");
        auto live = makeActivityCard(activity, card, static_cast<S32>(now - read.received));
        if (!own)
        {
            live.watchRequest = response["watch_request"].isBoolean() && response["watch_request"].asBoolean();
            live.watchJoin = response["watch_join"].isBoolean() && response["watch_join"].asBoolean();
            return live ? live : spotify;
        }
        const auto pin = card["pin"].asString();
        if (own && activity["presence"].asString() != "invisible")
        {
            if (pin == "spotify" || pin == "watch")
            {
                const auto pinned = localActivityCard(card, pin);
                if (pinned && !(pin == "watch" && live.category == "WATCH TOGETHER")) return pinned;
            }
            if (live && (pin == "manual" || pin == "viewer" || live.category == "PLAYING" ||
                         live.category == "WATCH TOGETHER" || !activity["manual"].asString().empty())) return live;
            if (spotify) return spotify;
            const auto local = localActivityCard(card);
            if (local) return local;
        }
        if (live) return live;
    }
    if (!own) return {};
    ActivityCard fallback;
    if (response["draft"]["presence"].asString() != "invisible")
    {
        const auto pin = card["pin"].asString();
        const auto pinned = (pin == "watch" || pin == "spotify") ? localActivityCard(card, pin) : ActivityCard{};
        if (pinned) return pinned;
        fallback = localActivityCard(card);
        if (fallback && pin != "manual") return fallback;
    }
    const auto draft = makeActivityCard(response["draft"], card, 0);
    if (draft && (!response["draft"]["manual"].asString().empty() || !response["draft"]["subtitle"].asString().empty() ||
                  !response["draft"]["game"].asString().empty()))
    {
        auto saved = draft;
        saved.category = saved.category == "PLAYING" ? "PLAYING  ·  ONLY YOU" : "SAVED STATUS  ·  ONLY YOU";
        return saved;
    }
    return fallback ? fallback : setupCard(card);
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
    updateSpotify();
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

RPSocial::BadgeAppearance RPSocial::primaryBadge(const LLSD& badges, BadgePlacement placement)
{
    BadgeAppearance first;
    if (!badges.isArray()) return first;
    for (const auto& badge : llsd::inArray(badges))
    {
        const auto icon = badge["icon"].asString();
        if (icon == "check") return {artworkMark(badge["artwork"].asString()),badgePixels(badge,placement)};
        if (first) continue;
        if (icon == "star") first = {BadgeMark::Star,badgePixels(badge,placement)};
        else if (icon == "diamond") first = {BadgeMark::Diamond,badgePixels(badge,placement)};
        else if (icon == "heart") first = {BadgeMark::Heart,badgePixels(badge,placement)};
    }
    return first;
}

RPSocial::BadgeAppearance RPSocial::primaryBadge(const LLUUID& avatar, BadgePlacement placement)
{
    return primaryBadge(AurexaShop::accountBadges(avatar, false),placement);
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

void RPSocial::drawNameBadge(BadgeAppearance badge, const LLRect& nameRect, S32 textWidth, F32 alpha)
{
    if (!badge || textWidth <= 0 || nameRect.getWidth() <= 0) return;
    if (auto image = badgeImage(badge.mark))
    {
        const S32 x = nameRect.mLeft + llmin(textWidth, nameRect.getWidth()) + BADGE_GAP;
        const S32 y = nameRect.getCenterY() - badge.pixels/2;
        image->draw(x, y, badge.pixels, badge.pixels, LLColor4::white % alpha);
    }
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

bool LLFloaterRPSocial::postBuild()
{
    getChild<LLButton>("activity_spotify_open")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const bool open = !getChild<LLPanel>("activity_spotify_panel")->getVisible();
        childSetVisible("activity_spotify_panel", open);
        childSetVisible("activity_editor", !open);
        getChild<LLButton>("activity_spotify_open")->setLabel(open ? "Back to activity" : "Spotify");
        childSetVisible("activity_card_save", !open);
        if (open) spotifySettings("state");
    });
    for (const char* action : {"connect", "disconnect", "state"})
        getChild<LLButton>(std::string("activity_spotify_")+action)->setClickedCallback(
            [this, action](LLUICtrl*, const LLSD&) { spotifySettings(action); });
    getChild<LLCheckBoxCtrl>("activity_spotify_sharing")->setCommitCallback([this](LLUICtrl*, const LLSD& value) {
        LLSD body;
        body["enabled"] = value.asBoolean();
        spotifySettings("sharing", body);
    });
    getChild<LLButton>("activity_spotify_add")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const auto handle = getHandle();
        LLFloaterAvatarPicker::show([handle](const uuid_vec_t& ids, const std::vector<LLAvatarName>&) {
            auto* self = dynamic_cast<LLFloaterRPSocial*>(handle.get());
            if (self && !ids.empty()) self->spotifyAccess(ids.front(), true);
        }, false, true, true);
    });
    getChild<LLButton>("activity_spotify_remove")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        spotifyAccess(getChild<LLNameListCtrl>("activity_spotify_allow")->getSelectedValue().asUUID(), false);
    });
    auto* picker = getChild<LLComboBox>("activity_game");
    picker->add("Pick a game", LLSD(""));
    for (const auto& game : games) picker->add(game.name, LLSD(std::string(game.id)));
    picker->setCommitCallback([this](LLUICtrl*, const LLSD& value) {
        if (findGame(value.asString())) getChild<LLComboBox>("activity_presence")->setValue("playing");
    });
    getChild<LLButton>("activity_card_save")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (!mLinked) { status("Connect your shop account, then refresh before saving."); return; }
        if (!mData["card"]["revision"].isInteger()) { status("Card settings are unavailable on this shop service."); return; }
        LLSD body;
        body["revision"] = mData["card"]["revision"];
        body["card"] = layoutFields();
        request("layout", body);
    });
    getChild<LLButton>("activity_draft_save")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        publish(false);
    });
    getChild<LLButton>("activity_publish")->setClickedCallback([this](LLUICtrl*, const LLSD&) { publish(); });
    getChild<LLButton>("activity_hide")->setClickedCallback([this](LLUICtrl*, const LLSD&) { request("hide"); });
    getChild<LLButton>("activity_delete")->setClickedCallback([this](LLUICtrl*, const LLSD&) { request("delete"); });
    getChild<LLButton>("activity_refresh")->setClickedCallback([this](LLUICtrl*, const LLSD&) { request("state"); });
    getChild<LLButton>("activity_connect")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaShop::openAccount(); });
    getChild<LLButton>("activity_back")->setClickedCallback([this](LLUICtrl*, const LLSD&) { onOpen(LLSD(gAgent.getID())); });
    getChild<LLButton>("activity_contact_open")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const auto target = getChild<LLNameListCtrl>("activity_contacts")->getSelectedValue().asUUID();
        if (target.notNull()) onOpen(LLSD(target));
    });
    getChild<LLNameListCtrl>("activity_contacts")->setDoubleClickCallback([this] {
        const auto target = getChild<LLNameListCtrl>("activity_contacts")->getSelectedValue().asUUID();
        if (target.notNull()) onOpen(LLSD(target));
    });
    for (const char* name : {"request", "accept", "remove", "close", "unclose", "block", "unblock"})
    {
        getChild<LLButton>(std::string("contact_") + name)->setClickedCallback([this, name](LLUICtrl*, const LLSD&) {
            LLSD body;
            body["action"] = name;
            request("contact", body);
        });
    }
    return true;
}

bool LLFloaterRPSocial::previewActivity(const LLUUID& subject, RPSocial::ActivityCard& preview)
{
    if (mSubject != subject || mAccount != subject || !isInVisibleChain() || isMinimized()) return false;
    if (getChild<LLPanel>("activity_spotify_panel")->getVisible()) return false;

    const LLSD card = layoutFields();
    LLSD activity = statusFields();
    const auto pin = card["pin"].asString();
    if (pin == "spotify" || pin == "watch")
    {
        preview = localActivityCard(card, pin);
        if (preview) return true;
    }
    if (activity["manual"].asString().empty() && activity["subtitle"].asString().empty() &&
        activity["presence"].asString() != "playing" &&
        activity["presence"].asString() != "invisible")
    {
        preview = localActivityCard(card);
        if (preview) return true;
    }
    if (getChild<LLCheckBoxCtrl>("activity_viewer")->getValue().asBoolean())
        activity["activity"] = viewerActivity();
    activity["watching"] = watching();
    activity["elapsed"] = 0;
    preview = makeActivityCard(activity, card, 0);
    if (!preview) preview = setupCard(card);
    if (preview) preview.category = "ACTIVITY  ·  PRIVATE PREVIEW";
    return true;
}

void LLFloaterRPSocial::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mAccount = gAgent.getID();
    mSubject = key.asUUID();
    if (mSubject.isNull()) mSubject = mAccount;
    ++mRequest;
    mBusy = mLinked = false;
    mData = LLSD();
    loadActivity();
    mLocalLoaded = localStatus.loaded;
    mStatusNotice = localStatus.notice;
    mActivityUntil = 0.;
    ++mSpotifyRequest;
    mSpotifyBusy = false;
    mSpotifySharing = false;
    getChild<LLCheckBoxCtrl>("activity_spotify_sharing")->setValue(false);
    childSetVisible("activity_spotify_panel", false);
    getChild<LLButton>("activity_spotify_open")->setLabel("Spotify");
    render(true);
    if (mSubject == mAccount && !localStatus.message.empty()) status(localStatus.message);
    request("state");
}

void LLFloaterRPSocial::status(const std::string& message)
{
    getChild<LLTextBox>("activity_status")->setText(message);
}

void LLFloaterRPSocial::spotifyAccess(const LLUUID& peer, bool allowed)
{
    if (peer.isNull()) { status("Choose an avatar in the Spotify allow list."); return; }
    LLSD body;
    body["peer"] = peer;
    body["allowed"] = allowed;
    spotifySettings("allow", body);
}

void LLFloaterRPSocial::spotifySettings(const std::string& action, LLSD body)
{
    if (mSubject != mAccount || mAccount != gAgent.getID() || mSpotifyBusy) return;
    mSpotifyBusy = true;
    status("Updating Spotify settings…");
    const auto handle = getHandle();
    const auto account = mAccount;
    const auto ticket = ++mSpotifyRequest;
    spotifyRequest(action, body, [handle, account, action, ticket](const LLSD& result) {
        auto* self = dynamic_cast<LLFloaterRPSocial*>(handle.get());
        if (!self || self->mAccount != account || self->mSubject != account || self->mSpotifyRequest != ticket) return;
        self->mSpotifyBusy = false;
        if (result.has("error") || result["avatar"].asUUID() != account || !result["allow"].isArray() ||
            result["allow"].size() > 100)
        {
            self->getChild<LLCheckBoxCtrl>("activity_spotify_sharing")->setValue(self->mSpotifySharing);
            const auto message = result["error"].asString();
            self->status(message.empty() ? "Spotify settings could not be verified." : message);
            return;
        }
        const bool available = result["available"].asBoolean();
        const bool connected = result["connected"].asBoolean();
        gSavedPerAccountSettings.setBOOL("AeloActivitySpotifyConnected", connected);
        if (connected) nextSpotifyPoll = 0.;
        self->mSpotifySharing = result["sharing"].asBoolean();
        if (self->mSpotifySharing) gSavedPerAccountSettings.setBOOL("AeloShareSpotify", false);
        if (action != "state") clearProfileReads();
        self->getChild<LLCheckBoxCtrl>("activity_spotify_sharing")->setValue(self->mSpotifySharing);
        self->getChild<LLCheckBoxCtrl>("activity_spotify_sharing")->setEnabled(result["sharing_available"].asBoolean());
        self->getChild<LLButton>("activity_spotify_connect")->setEnabled(available && !connected);
        self->getChild<LLButton>("activity_spotify_disconnect")->setEnabled(connected);
        auto* list = self->getChild<LLNameListCtrl>("activity_spotify_allow");
        list->deleteAllItems();
        for (const auto& person : llsd::inArray(result["allow"]))
            if (const auto id = person.asUUID(); id.notNull()) list->addNameItem(id);
        const auto url = result["authorize"].asString();
        if (action == "connect" && url.starts_with("https://accounts.spotify.com/authorize?") &&
            url.size() <= 2048 && url.find_first_of("\r\n") == std::string::npos)
        {
            LLWeb::loadURLExternal(url);
            self->status("Finish in Spotify, then return here and click Refresh Spotify.");
        }
        else self->status(result["testing_limited"].asBoolean() ? "Spotify access is limited during testing. Ask the Aelo operator to add your Spotify account." :
                          !available ? "Your allow list is available. Aelo’s Spotify app still needs setup." :
                          connected ? "Spotify connected. Sharing uses your allow list." :
                          "Connect Spotify to show current music and album art.");
    });
}

LLSD LLFloaterRPSocial::statusFields()
{
    LLSD body;
    body["presence"] = getChild<LLComboBox>("activity_presence")->getValue().asString();
    body["manual"] = getChild<LLLineEditor>("activity_manual")->getText();
    body["subtitle"] = getChild<LLLineEditor>("activity_subtitle")->getText();
    body["game"] = getChild<LLComboBox>("activity_game")->getValue().asString();
    return body;
}

LLSD LLFloaterRPSocial::layoutFields()
{
    LLSD card;
    card["position"] = getChild<LLComboBox>("activity_card_position")->getValue().asString();
    card["background"] = getChild<LLComboBox>("activity_card_background")->getValue().asString();
    card["pin"] = getChild<LLComboBox>("activity_card_pin")->getValue().asString();
    card["watch_requests"] = getChild<LLCheckBoxCtrl>("activity_watch_requests")->getValue().asBoolean();
    for (const char* field : cardFields)
        card[field] = getChild<LLCheckBoxCtrl>(std::string("activity_card_") + field)->getValue().asBoolean();
    return card;
}

void LLFloaterRPSocial::publish(bool shared)
{
    if (mSubject != mAccount || mAccount != gAgent.getID() || !localStatus.loaded) return;
    const bool consent = getChild<LLCheckBoxCtrl>("activity_consent")->getValue().asBoolean();
    if (shared && !consent)
    {
        status("Check the consent box before sharing.");
        return;
    }
    LLSD body = statusFields();
    if (body["presence"].asString() == "playing" && !findGame(body["game"].asString()))
    {
        status("Choose a game for Playing status.");
        return;
    }
    body["consent"] = consent;
    body["published"] = shared;
    const auto settings = localActivityFields(mData);
    const int revision = settings["preferences"]["revision"].asInteger();
    body["revision"] = revision;
    body["audience"] = getChild<LLComboBox>("activity_audience")->getValue().asString();
    body["manual_enabled"] = getChild<LLCheckBoxCtrl>("activity_manual_enabled")->getValue().asBoolean();
    body["manual_audience"] = getChild<LLComboBox>("activity_manual_audience")->getValue().asString();
    const auto expiry = getChild<LLComboBox>("activity_clear_after")->getValue().asString();
    const auto existing = settings["draft"]["clears"].asInteger();
    body["clears"] = expiry == "keep" ? (existing > std::time(nullptr) ? existing : 0) : statusExpiry(expiry);
    body["viewer"] = getChild<LLCheckBoxCtrl>("activity_viewer")->getValue().asBoolean();
    body["watch_enabled"] = getChild<LLCheckBoxCtrl>("activity_share_watch")->getValue().asBoolean();
    body["watch_hide_room"] = getChild<LLCheckBoxCtrl>("activity_watch_hide_room")->getValue().asBoolean();
    auto mutation = LLUUID::generateNewID().asString();
    mutation.erase(std::remove(mutation.begin(), mutation.end(), '-'), mutation.end());
    body["mutation"] = mutation;
    if (!localStatus.data["preferences"].isMap()) localStatus.data["preferences"]["revision"] = revision;
    localStatus.data["version"] = 1;
    localStatus.data["avatar"] = mAccount;
    localStatus.data["pending"] = body;
    localStatus.data.erase("unsynced");
    localStatus.next = LLFrameTimer::getElapsedSeconds() + .5;
    if (!shared) setPublisher(LLUUID::null);
    statusNotice("Saving activity on this device…");
    status(localStatus.message);
    persistActivity();
}

void LLFloaterRPSocial::request(const std::string& action, LLSD body, bool quiet)
{
    if (mBusy || mSubject.isNull() || mAccount != gAgent.getID()) return;
    if (locallyMuted(mSubject) && action != "contact")
    {
        mData = LLSD();
        mActivityUntil = 0.;
        render(false);
        status("Activity is hidden for this avatar in your viewer.");
        return;
    }
    if (action == "hide" || action == "delete")
    {
        if (localStatus.syncing) { status("An activity save is still syncing. Try again shortly."); return; }
        localStatus.data.erase("pending");
        localStatus.data.erase("unsynced");
        persistActivity();
        setPublisher(LLUUID::null);
    }
    mBusy = true;
    mNextRead = LLFrameTimer::getElapsedSeconds() + 12.;
    if (!quiet) status("Working…");
    body["avatar"] = mSubject;
    const auto ticket = ++mRequest;
    const auto handle = getHandle();
    const auto account = mAccount;
    const auto subject = mSubject;
    const auto initialStatus = subject == account ? statusFields() : LLSD();
    const auto initialCard = subject == account ? layoutFields() : LLSD();
    AurexaShop::requestActivity(action, body, [handle, ticket, account, subject, action, quiet, initialStatus, initialCard](const LLSD& result) {
        if (account != gAgent.getID()) return;
        const bool success = !result.has("error") && result["avatar"].asUUID() == subject;
        if (success && action != "state") clearProfileReads();
        if (success && action == "publish")
            setPublisher(result["activity"]["presence"].asString() == "invisible" ? LLUUID::null : account,
                         result["preferences"]["viewer"].asBoolean());
        auto* self = dynamic_cast<LLFloaterRPSocial*>(handle.get());
        if (!self || self->mRequest != ticket) return;
        self->mBusy = false;
        if (!success)
        {
            if (result["http_status"].asInteger() == 409 && (action == "layout" || action == "publish"))
            {
                self->request("state", LLSD::emptyMap(), true);
                return;
            }
            if (result["http_status"].asInteger() == 401)
            {
                self->mLinked = false;
                self->mData = LLSD();
                self->mActivityUntil = 0.;
                self->mNextRead = LLFrameTimer::getElapsedSeconds() + 60.;
            }
            self->render(false);
            const auto error = result["error"].asString();
            self->status(error.empty() ? "Activity could not be loaded. Try refreshing." : error);
            return;
        }
        self->mLinked = true;
        self->mData = result;
        if (subject == account && (action == "state" || action == "hide" || action == "delete") && localStatus.loaded)
            acceptActivitySettings(result, action != "state");
        self->mActivityUntil = LLFrameTimer::getElapsedSeconds() + llclamp(result["activity"]["ttl"].asReal(), 0., 15.);
        const bool unedited = initialStatus == self->statusFields() && initialCard == self->layoutFields();
        self->render(!quiet && subject == account && (action == "delete" || (action == "state" && unedited)));
        self->status(action == "publish" ? (result["preferences"]["manual_enabled"].asBoolean()
                        ? "Status saved and sharing preferences applied."
                        : "Status saved privately. Manual status sharing is off.") :
                     action == "hide" ? "Activity hidden." :
                     action == "draft" ? "Status saved privately." :
                     action == "layout" ? "Profile card layout saved." :
                     quiet && subject == account ? "Settings refreshed. Your edits are intact. Save again to apply them." :
                     action == "delete" ? "Activity and sharing consent cleared." : "");
    });
}

void LLFloaterRPSocial::setContactActions()
{
    const std::string relation = mData["relation"].asString();
    const bool peer = mSubject != mAccount && mLinked && !locallyMuted(mSubject);
    const bool friendContact = relation == "friend" || relation == "close";
    childSetVisible("contact_request", peer && relation == "none");
    childSetVisible("contact_accept", peer && relation == "incoming");
    childSetVisible("contact_remove", peer && (friendContact || relation == "incoming" || relation == "outgoing"));
    childSetVisible("contact_close", peer && relation == "friend");
    childSetVisible("contact_unclose", peer && relation == "close");
    childSetVisible("contact_block", peer && relation != "blocked");
    childSetVisible("contact_unblock", peer && relation == "blocked");
}

void LLFloaterRPSocial::render(bool editFields)
{
    const bool own = mSubject == mAccount;
    LLAvatarName name;
    getChild<LLTextBox>("activity_title")->setText(own ? "My Aelo activity" :
        LLAvatarNameCache::get(mSubject, &name) ? name.getDisplayName() + " · Aelo activity" : "Aelo profile activity");
    const bool spotify = own && getChild<LLPanel>("activity_spotify_panel")->getVisible();
    childSetVisible("activity_editor", own && !spotify);
    childSetVisible("activity_card_save", own && !spotify);
    childSetVisible("activity_spotify_open", own);
    childSetVisible("activity_peer", !own);
    childSetVisible("activity_connect", !mLinked && !locallyMuted(mSubject));
    setContactActions();
    if (!own)
    {
        getChild<LLTextBox>("activity_relation")->setText(
            mLinked && !locallyMuted(mSubject) ? relationLabel(mData["relation"].asString()) : "");
        return;
    }
    getChild<LLButton>("activity_publish")->setEnabled(localStatus.loaded);
    getChild<LLButton>("activity_draft_save")->setEnabled(localStatus.loaded);
    for (const char* field : {"activity_hide", "activity_delete"})
        getChild<LLButton>(field)->setEnabled(mLinked);
    if (!editFields) return;
    const auto settings = localActivityFields(mData);
    const LLSD& preferences = settings["preferences"];
    const LLSD& current = settings["draft"].isMap() ? settings["draft"] : settings["activity"];
    getChild<LLComboBox>("activity_audience")->setValue(preferences.has("audience") ? preferences["audience"].asString() : "nobody");
    getChild<LLComboBox>("activity_presence")->setValue(current.has("presence") ? current["presence"].asString() : "available");
    getChild<LLComboBox>("activity_game")->setValue(current["game"].asString());
    getChild<LLLineEditor>("activity_manual")->setText(current["manual"].asString());
    getChild<LLLineEditor>("activity_subtitle")->setText(current["subtitle"].asString());
    getChild<LLComboBox>("activity_manual_audience")->setValue(
        preferences.has("manual_audience") ? preferences["manual_audience"].asString() : "nobody");
    getChild<LLCheckBoxCtrl>("activity_manual_enabled")->setValue(preferences["manual_enabled"].asBoolean());
    getChild<LLComboBox>("activity_clear_after")->setValue(current["clears"].asInteger() > std::time(nullptr) ? "keep" : "never");
    const LLSD& card = mData["card"];
    getChild<LLComboBox>("activity_card_position")->setValue(card.has("position") ? card["position"].asString() : "above");
    getChild<LLComboBox>("activity_card_background")->setValue(card.has("background") ? card["background"].asString() : "plain");
    getChild<LLComboBox>("activity_card_pin")->setValue(card.has("pin") ? card["pin"].asString() : "auto");
    getChild<LLCheckBoxCtrl>("activity_watch_requests")->setValue(card["watch_requests"].asBoolean());
    for (const char* field : cardFields)
        getChild<LLCheckBoxCtrl>(std::string("activity_card_") + field)->setValue(!card.has(field) || card[field].asBoolean());
    getChild<LLCheckBoxCtrl>("activity_viewer")->setValue(preferences["viewer"].asBoolean());
    getChild<LLCheckBoxCtrl>("activity_share_watch")->setValue(preferences.has("watch_enabled") ?
        preferences["watch_enabled"].asBoolean() : gSavedPerAccountSettings.getBOOL("AeloActivityShareWatch"));
    getChild<LLCheckBoxCtrl>("activity_watch_hide_room")->setValue(preferences["watch_hide_room"].asBoolean());
    getChild<LLCheckBoxCtrl>("activity_consent")->setValue(preferences["consent"].asBoolean());
    auto* list = getChild<LLNameListCtrl>("activity_contacts");
    const auto selected = list->getSelectedValue();
    list->deleteAllItems();
    if (mData["contacts"].isArray())
    {
        for (const auto& contact : llsd::inArray(mData["contacts"]))
        {
            const auto id = contact["avatar"].asUUID();
            if (id.notNull()) list->addNameItem(id, ADD_BOTTOM, true,
                " · " + relationLabel(contact["relation"].asString()));
        }
    }
    list->setSelectedByValue(selected, true);
}

void LLFloaterRPSocial::draw()
{
    if (mAccount != gAgent.getID())
    {
        childSetVisible("activity_editor", false);
        childSetVisible("activity_peer", false);
        getChild<LLTextBox>("activity_summary")->setText(std::string());
        getChild<LLTextBox>("activity_badges")->setText(std::string());
        LLFloater::draw();
        return;
    }
    const bool own = mSubject == mAccount;
    if (own && localStatus.loaded && !mLocalLoaded)
    {
        mLocalLoaded = true;
        render(true);
    }
    if (own && localStatus.notice != mStatusNotice)
    {
        mStatusNotice = localStatus.notice;
        status(localStatus.message);
    }
    const bool muted = locallyMuted(mSubject);
    const auto now = LLFrameTimer::getElapsedSeconds();
    if (!own && !muted && now >= mNextRead) request("state", LLSD::emptyMap(), true);
    if (muted) setContactActions();
    const LLSD& activity = mData["activity"];
    std::string summary = "No activity shared.";
    if (muted) summary = "Activity hidden in your viewer.";
    else if ((own ? publisher == mAccount || now < mActivityUntil : now < mActivityUntil) &&
             activity.has("presence"))
    {
        const auto presence = activity["presence"].asString();
        const auto mode = activity["activity"].asString();
        summary = presenceLabel(presence);
        if (const auto label = activityLabel(mode); !label.empty())
            summary += summary.empty() ? label : " · " + label;
        if (!activity["manual"].asString().empty()) summary += "\n" + activity["manual"].asString();
    }
    const auto badges = AurexaShop::accountBadges(mSubject);
    std::string labels, tooltip;
    if (badges.isArray())
    {
        for (const auto& badge : llsd::inArray(badges))
        {
            if (!labels.empty()) labels += " · ";
            labels += badge["label"].asString();
            if (!tooltip.empty()) tooltip += "\n";
            tooltip += badge["label"].asString() + " · Issued by Aelo\n" + badge["description"].asString();
        }
    }
    auto* summaryBox = getChild<LLTextBox>("activity_summary");
    if (summaryBox->getText() != summary) summaryBox->setText(summary);
    auto* badgeBox = getChild<LLTextBox>("activity_badges");
    const auto appearance=RPSocial::primaryBadge(badges,RPSocial::BadgePlacement::Profile);
    const S32 badgeWidth=llmax(0,getRect().getWidth()-36-appearance.space());
    if (badgeBox->getRect().getWidth()!=badgeWidth) badgeBox->reshape(badgeWidth,badgeBox->getRect().getHeight());
    if (badgeBox->getText() != labels) badgeBox->setText(labels);
    if (badges.isArray() && badges.size())
    {
        const auto text = LLUIColorTable::instance().getColor("AurexaText").get();
        const auto ink = RPSocial::badgeInk(badges[0], text);
        badgeBox->setColor(ink);
        badgeBox->setReadOnlyColor(ink);
    }
    badgeBox->setToolTip(tooltip);
    LLFloater::draw();
    RPSocial::drawNameBadge(appearance,badgeBox->getRect(),
        badgeBox->getTextPixelWidth()+badgeBox->getHPad(),getDrawContext().mAlpha);
}
