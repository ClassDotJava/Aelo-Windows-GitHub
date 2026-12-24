/** Aelo Moments: asks the Aelo server, keeps its answers, takes the pictures. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelomoments.h"

#include "llagent.h"
#include "llaurexarlv.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llavatarnamecache.h"
#include "llbase64.h"
#include "llcallbacklist.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "llframetimer.h"
#include "llimagejpeg.h"
#include "llimview.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "lllandmarkactions.h"
#include "llmutelist.h"
#include "llparcel.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llviewerwindow.h"
#include "llworld.h"
#include "llworldmap.h"
#include "llworldmapmessage.h"
#include "workqueue.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <memory>

namespace AeloMoments
{
namespace
{
constexpr size_t MostBytes = 1024 * 1024;       // of a picture that arrives
constexpr size_t MostSent = 250 * 1024;         // of one that leaves
constexpr size_t KeptPictures = 40;
constexpr S32 Fetching = 3;                     // pictures on their way at once

struct Picture
{
    enum class State { Asking, Ready, Missing } state = State::Asking;
    LLPointer<LLViewerTexture> texture;
    F32 shape = 1.f;
    F64 used = 0., again = 0.;
};
struct Opened
{
    LLPointer<LLImageRaw> image;
    F32 shape = 1.f;
};
struct Shot
{
    LLPointer<LLViewerTexture> texture;
    F32 shape = 1.f;
    std::string sent;                           // the JPEG, as the server takes it
};
struct State
{
    Store store;
    std::string account;                        // the sign-in all of this belongs to
    U32 turn = 0;                               // goes up when that changes: old answers are dropped
    F64 next = 0.;                              // when the feed is read again
    bool asking = false, posting = false;
    std::map<std::string, Picture> pictures;
    S32 fetching = 0;
    std::map<std::pair<S32, S32>, LLPointer<LLViewerFetchedTexture>> maps;
    Shot shot;
    std::vector<LLUUID> blocked;                // the block list the server was last given
    bool blockedSent = false;
    F64 blockedNext = 0.;
    bool leaving = false;
};
// Never taken down: its textures must not outlive the graphics card's at quitting.
State& state()
{
    static State& s = *new State();
    return s;
}

// ---------------------------------------------------------------- reading the server's answers
const char* const Backs[] = {"dusk", "coral", "night", "mint", "ink", "photo"};
const char* const Faces[] = {"bold", "serif", "light", "script"};
const char* const Kinds[] = {"story", "quote", "place", "landmark"};
const char* const Audiences[] = {"friends", "close", "everyone"};
const char* const Shares[] = {"ask", "friends", "never"};
const char* const Stays[] = {"hour", "leave", "day"};
const char* const Tabs[] = {"friends", "popular", "saved"};

template <size_t N> S32 which(const char* const (&names)[N], const std::string& name)
{
    for (size_t i = 0; i < N; ++i)
        if (name == names[i]) return S32(i);
    return 0;
}
Moment moment(const LLSD& from)
{
    Moment m;
    m.id = from["id"].asString();
    m.words = from["words"].asString();
    m.owner = from["owner"].asUUID();
    m.kind = Kind(which(Kinds, from["kind"].asString()));
    m.audience = Audience(which(Audiences, from["audience"].asString()));
    m.back = which(Backs, from["back"].asString());
    m.face = which(Faces, from["face"].asString());
    m.created = from["created"].asInteger();
    m.expires = from["expires"].asInteger();
    m.likes = from["likes"].asInteger();
    m.replies = from["replies"].asInteger();
    m.picture = from["picture"].asBoolean();
    m.liked = from["liked"].asBoolean();
    m.seen = from["seen"].asBoolean();
    m.mine = from["mine"].asBoolean();
    m.held = from["held"].asBoolean();
    m.messages = from["messages"].asBoolean();
    const LLSD& place = from["place"];
    if (place.isMap())
    {
        m.place.region = place["region"].asString();
        m.place.parcel = place["parcel"].asString();
        m.place.x = place["x"].asInteger();
        m.place.y = place["y"].asInteger();
        m.place.z = place["z"].asInteger();
        m.place.gx = place["gx"].asInteger();
        m.place.gy = place["gy"].asInteger();
        m.place.people = place["people"].asInteger();
        m.place.teleport = place["teleport"].asBoolean();
        m.place.save = place["save"].asBoolean();
        m.place.saved = place["saved"].asBoolean();
    }
    return m;
}
std::vector<Moment> moments(const LLSD& from)
{
    std::vector<Moment> list;
    // Someone you blocked in Second Life is never shown, whatever the server says.
    for (auto one = from.beginArray(); one != from.endArray(); ++one)
        if (Moment m = moment(*one); !m.id.empty() && (m.mine || !LLMuteList::getInstance()->isMuted(m.owner))) list.push_back(std::move(m));
    return list;
}
Me me(const LLSD& from)
{
    Me m;
    m.joined = from["joined"].asBoolean();
    m.save = from["save"].asBoolean();
    m.messages = from["messages"].asBoolean();
    m.seen = from["seen"].asBoolean();
    m.audience = Audience(which(Audiences, from["audience"].asString()));
    m.place = Share(which(Shares, from["place"].asString()));
    m.about = from["about"].asString();
    return m;
}
// Everywhere a moment is shown.
void each(const std::string& id, const std::function<void(Moment&)>& change)
{
    Store& s = state().store;
    const auto run = [&](std::vector<Moment>& list)
    {
        for (auto& one : list)
            if (one.id == id) change(one);
    };
    run(s.posts);
    run(s.everyone);
    run(s.you.moments);
    run(s.other.moments);
    for (auto& list : s.places) run(list);
    for (auto& ring : s.rings) run(ring.moments);
}
void drop(const std::string& id)
{
    Store& s = state().store;
    const auto run = [&](std::vector<Moment>& list)
    {
        list.erase(std::remove_if(list.begin(), list.end(), [&](const Moment& one) { return one.id == id; }), list.end());
    };
    run(s.posts);
    run(s.everyone);
    run(s.you.moments);
    run(s.other.moments);
    // A place you saved stays yours when the moment it came from goes.
    run(s.places[S32(Tab::Friends)]);
    run(s.places[S32(Tab::Popular)]);
    for (auto& ring : s.rings) run(ring.moments);
    s.rings.erase(std::remove_if(s.rings.begin(), s.rings.end(), [](const Ring& one) { return one.moments.empty(); }), s.rings.end());
}

// ---------------------------------------------------------------- asking
S32 rating()
{
    return gAgent.prefersAdult() ? 2 : gAgent.prefersMature() ? 1 : 0;
}
S32 rated(U8 access)
{
    return access >= SIM_ACCESS_ADULT ? 2 : access >= SIM_ACCESS_MATURE ? 1 : 0;
}
// Everything known belongs to one sign-in. With another, it starts over.
State& settled()
{
    State& s = state();
    const std::string account = AurexaShopAPI::endpoint() + "\n" + AurexaShopAccount::token() + "\n" + gAgentID.asString();
    if (account != s.account)
    {
        const U32 turn = s.turn + 1;
        const S32 fetching = s.fetching;
        s = State();
        s.account = account;
        s.turn = turn;
        s.fetching = fetching;
    }
    return s;
}
std::string why(const LLSD& answer)
{
    const S32 status = answer["http_status"].asInteger();
    if (status == 401) return "Sign in to Aelo to use Moments";
    // An Aelo server that does not have Moments yet.
    if (status == 404 && answer["error"].asString() == "Unknown route") return "Moments isn't open yet";
    if (status == 429) return "One moment. That was a lot at once";
    if (status >= 400 && status < 500 && !answer["error"].asString().empty()) return answer["error"].asString();
    return "Can't reach Aelo right now";
}
void ask(const char* action, LLSD body, std::function<void(const LLSD& answer, const std::string& trouble)> done)
{
    State& s = settled();
    if (!signedIn())
    {
        if (done) done(LLSD(), "Sign in to Aelo to use Moments");
        return;
    }
    body["rating"] = rating();
    AurexaShopAPI::request(AurexaShopAPI::endpoint(), std::string("/v1/moments/") + action, AurexaShopAccount::token(), body,
        [turn = s.turn, done](LLSD answer)
        {
            if (turn != settled().turn || !done) return;
            done(answer, answer.has("error") ? why(answer) : std::string());
        });
}
LLSD byId(const std::string& id) { return LLSD().with("id", id); }

// Your block list, so that nobody on it is shown what you post. The server
// keeps a fingerprint of each pair, not the list.
void tellBlocks(State& s, F64 now)
{
    if (now < s.blockedNext || !LLMuteList::getInstance()->isLoaded()) return;
    s.blockedNext = now + 20.;
    std::vector<LLUUID> list;
    for (const auto& mute : LLMuteList::getInstance()->getMutes())
        if (mute.mType == LLMute::AGENT && mute.mID.notNull() && list.size() < 1000) list.push_back(mute.mID);
    std::sort(list.begin(), list.end());
    if (s.blockedSent && list == s.blocked) return;
    LLSD ids = LLSD::emptyArray();
    for (const auto& id : list) ids.append(id);
    s.blocked = list;
    s.blockedSent = true;
    ask("blocks", LLSD().with("avatars", ids), [](const LLSD&, const std::string& trouble)
    {
        if (!trouble.empty()) state().blockedSent = false;
    });
}
void readFeed()
{
    State& s = settled();
    if (s.asking) return;
    s.asking = true;
    ask("feed", LLSD::emptyMap(), [](const LLSD& answer, const std::string& trouble)
    {
        State& s = state();
        s.asking = false;
        s.store.trouble = trouble;
        if (!trouble.empty())
        {
            s.next = LLFrameTimer::getElapsedSeconds() + 15.;
            return;
        }
        s.store.known = true;
        s.store.me = me(answer["me"]);
        gSavedPerAccountSettings.setBOOL("AeloMomentsJoined", s.store.me.joined);
        s.store.rings.clear();
        for (auto one = answer["stories"].beginArray(); one != answer["stories"].endArray(); ++one)
        {
            Ring ring{(*one)["owner"].asUUID(), moments((*one)["moments"])};
            if (!ring.moments.empty()) s.store.rings.push_back(std::move(ring));
        }
        s.store.posts = moments(answer["posts"]);
        s.store.everyone = moments(answer["everyone"]);
        s.store.unread = answer["unread"].asInteger();
    });
}
void readPerson(const LLUUID& avatar)
{
    const bool you = avatar == gAgentID;
    Person& person = you ? settled().store.you : settled().store.other;
    if (person.avatar != avatar) person = Person();
    person.avatar = avatar;
    ask("you", LLSD().with("avatar", avatar), [avatar, you](const LLSD& answer, const std::string& trouble)
    {
        Person& person = you ? state().store.you : state().store.other;
        if (person.avatar != avatar) return;
        person.known = true;
        if (!trouble.empty()) return;
        person.about = answer["about"].asString();
        person.moments = moments(answer["moments"]);
        person.places = answer["places"].asInteger();
        person.friends = answer["friends"].asInteger();
    });
}
void change(const LLSD& what)
{
    ask("settings", what, [](const LLSD& answer, const std::string& trouble)
    {
        if (trouble.empty()) state().store.me = me(answer["me"]);
        else state().next = 0.;      // what was shown at once is put right
    });
}
void takeReplies(const std::string& id, const LLSD& from)
{
    Store& s = state().store;
    if (s.repliesFor != id) return;
    s.repliesKnown = true;
    s.replies.clear();
    for (auto one = from.beginArray(); one != from.endArray(); ++one)
    {
        Reply reply{(*one)["id"].asString(), (*one)["words"].asString(), (*one)["avatar"].asUUID(), S32((*one)["at"].asInteger()), (*one)["mine"].asBoolean()};
        if (reply.mine || !LLMuteList::getInstance()->isMuted(reply.avatar)) s.replies.push_back(std::move(reply));
    }
    const S32 count = S32(s.replies.size());
    each(id, [count](Moment& m) { m.replies = count; });
}
void takeFriends(const LLSD& from)
{
    Store& s = state().store;
    s.friendsKnown = true;
    s.friends.clear();
    for (auto one = from.beginArray(); one != from.endArray(); ++one) s.friends.push_back({(*one)["avatar"].asUUID(), (*one)["close"].asBoolean()});
}

// ---------------------------------------------------------------- pictures
// A texture's sides are powers of two. Pictures are drawn in their own shape.
void fitted(LLImageRaw& image)
{
    const F32 shape = F32(image.getWidth()) / F32(image.getHeight());
    image.scale(512, shape < .75f ? 1024 : shape > 1.34f ? 256 : 512);
}
LLPointer<LLViewerTexture> shown(const LLImageRaw* image)
{
    LLPointer<LLViewerTexture> texture = LLViewerTextureManager::getLocalTexture(image, false);
    if (texture.isNull() || !texture->hasGLTexture()) return nullptr;
    texture->setAddressMode(LLTexUnit::TAM_CLAMP);
    texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
    return texture;
}
void arrived(const std::string& id, U32 turn, const Opened& got)
{
    State& s = state();
    const auto found = s.pictures.find(id);
    if (s.turn != turn || found == s.pictures.end()) return;
    found->second.texture = got.image.notNull() ? shown(got.image.get()) : nullptr;
    found->second.shape = got.shape;
    found->second.state = found->second.texture.notNull() ? Picture::State::Ready : Picture::State::Missing;
    found->second.again = LLFrameTimer::getElapsedSeconds() + 60.;
}
void fetch(const std::string& id, U32 turn)
{
    const std::string address = AurexaShopAPI::endpoint(), token = AurexaShopAccount::token();
    ++state().fetching;
    LLCoros::instance().launch("AeloMoment", [id, turn, address, token]
    {
        LLSD::Binary bytes;
        try
        {
            auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloMoment", LLCore::HttpRequest::DEFAULT_POLICY_ID);
            auto headers = std::make_shared<LLCore::HttpHeaders>();
            headers->append("Accept", "image/jpeg");
            headers->append("Authorization", "Bearer " + token);
            auto options = std::make_shared<LLCore::HttpOptions>();
            options->setTimeout(15);
            options->setTransferTimeout(30);
            options->setRetries(0);
            options->setSSLVerifyPeer(true);
            options->setSSLVerifyHost(true);
            options->setFollowRedirects(false);
            const LLSD result = adapter->getRawAndSuspend(std::make_shared<LLCore::HttpRequest>(), address + "/v1/moments/picture/" + id, options, headers);
            if (LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]))
                bytes = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
        }
        catch (const LLCoros::Stop&) { throw; }
        catch (const std::exception&) { bytes.clear(); }
        --state().fetching;
        const auto main = LL::WorkQueue::getInstance("mainloop");
        const auto worker = LL::WorkQueue::getInstance("General");
        if (bytes.empty() || bytes.size() > MostBytes || !main || !worker ||
            !main->postTo(worker, [bytes]() -> Opened
            {
                LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
                U8* packed = jpeg->allocateData(S32(bytes.size()));
                if (!packed) return {};
                std::memcpy(packed, bytes.data(), bytes.size());
                // Its size is checked before it is opened.
                if (!jpeg->updateData() || jpeg->getComponents() != 3 || jpeg->getWidth() < 64 || jpeg->getWidth() > 1280 ||
                    jpeg->getHeight() < 64 || jpeg->getHeight() > 1280) return {};
                Opened got;
                got.image = new LLImageRaw;
                if (!jpeg->decode(got.image, 0.f) || got.image->isBufferInvalid() || got.image->getComponents() != 3) return {};
                got.shape = llclamp(F32(got.image->getWidth()) / F32(got.image->getHeight()), .2f, 5.f);
                fitted(*got.image);
                if (got.image->isBufferInvalid()) return {};
                return got;
            }, [id, turn](const Opened& got) { arrived(id, turn, got); }))
            arrived(id, turn, Opened());
    });
}
std::string spot()
{
    const auto* region = gAgent.getRegion();
    const auto* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel();
    if (!region || !parcel || parcel->getLocalID() <= 0) return std::string();
    return llformat("%llu/%d", static_cast<unsigned long long>(region->getHandle()), parcel->getLocalID());
}
}

const Store& store() { return settled().store; }

const Moment* find(const std::string& id)
{
    const Moment* found = nullptr;
    each(id, [&found](Moment& one) { if (!found) found = &one; });
    return found;
}

bool signedIn() { return !AurexaShopAPI::endpoint().empty() && !AurexaShopAccount::token().empty(); }

void watch(F64 now, bool showing)
{
    State& s = settled();
    if (!signedIn()) return;
    // Someone who never opened Moments is not asked about.
    if (!showing && !gSavedPerAccountSettings.getBOOL("AeloMomentsJoined")) return;
    if (s.store.known && s.store.me.joined) tellBlocks(s, now);
    if (now < s.next || s.asking) return;
    s.next = now + (showing ? 40. : 240.);
    readFeed();
}

void refresh() { settled().next = 0.; }

void join(Done done)
{
    ask("settings", LLSD().with("joined", true), [done](const LLSD& answer, const std::string& trouble)
    {
        if (trouble.empty())
        {
            state().store.me = me(answer["me"]);
            gSavedPerAccountSettings.setBOOL("AeloMomentsJoined", true);
            state().next = 0.;
        }
        if (done) done(trouble);
    });
}

// ---------------------------------------------------------------- the tabs
void places(Tab tab)
{
    ask("places", LLSD().with("tab", Tabs[S32(tab)]), [tab](const LLSD& answer, const std::string& trouble)
    {
        Store& s = state().store;
        s.placesKnown[S32(tab)] = true;
        if (trouble.empty()) s.places[S32(tab)] = moments(answer["moments"]);
    });
}

void activity()
{
    // What the events are about is among your own.
    readPerson(gAgentID);
    ask("activity", LLSD::emptyMap(), [](const LLSD& answer, const std::string& trouble)
    {
        Store& s = state().store;
        s.eventsKnown = true;
        if (!trouble.empty()) return;
        s.events.clear();
        s.unread = 0;
        for (auto one = answer["events"].beginArray(); one != answer["events"].endArray(); ++one)
        {
            Event event;
            const std::string what = (*one)["what"].asString();
            event.what = what == "reply" ? Event::What::Reply : what == "seen" ? Event::What::Seen : Event::What::Like;
            event.moment = (*one)["moment"].asString();
            event.words = (*one)["words"].asString();
            event.avatar = (*one)["avatar"].asUUID();
            event.at = (*one)["at"].asInteger();
            if (!LLMuteList::getInstance()->isMuted(event.avatar)) s.events.push_back(std::move(event));
        }
    });
}

void person(const LLUUID& avatar) { readPerson(avatar); }

void replies(const std::string& id)
{
    Store& s = settled().store;
    if (s.repliesFor != id)
    {
        s.repliesFor = id;
        s.replies.clear();
        s.repliesKnown = false;
    }
    ask("replies", byId(id), [id](const LLSD& answer, const std::string& trouble)
    {
        if (trouble.empty()) takeReplies(id, answer["replies"]);
        else if (state().store.repliesFor == id) state().store.repliesKnown = true;
    });
}

void friends()
{
    ask("friends", LLSD::emptyMap(), [](const LLSD& answer, const std::string& trouble)
    {
        if (trouble.empty()) takeFriends(answer["friends"]);
    });
}

// ---------------------------------------------------------------- what you do
void like(const Moment& moment)
{
    if (moment.mine) return;
    const std::string id = moment.id;
    const bool on = !moment.liked;
    // Shown at once, and put right by the answer.
    each(id, [on](Moment& m) { m.liked = on; m.likes = llmax(0, m.likes + (on ? 1 : -1)); });
    ask("like", byId(id).with("on", on), [id, on](const LLSD& answer, const std::string& trouble)
    {
        if (trouble.empty()) each(id, [&answer](Moment& m) { m.liked = answer["liked"].asBoolean(); m.likes = answer["likes"].asInteger(); });
        else each(id, [on](Moment& m) { m.liked = !on; m.likes = llmax(0, m.likes + (on ? -1 : 1)); });
    });
}

void seen(const Moment& moment)
{
    if (moment.seen || moment.mine) return;
    const std::string id = moment.id;
    each(id, [](Moment& m) { m.seen = true; });
    ask("seen", byId(id), nullptr);
}

void save(const Moment& moment)
{
    const bool on = !moment.place.saved;
    const Place place = moment.place;
    const auto show = [place](bool saved)
    {
        Store& s = state().store;
        const auto run = [&](std::vector<Moment>& list)
        {
            for (auto& one : list)
                if (one.place.region == place.region && one.place.parcel == place.parcel) one.place.saved = saved;
        };
        run(s.posts);
        run(s.everyone);
        run(s.other.moments);
        for (auto& list : s.places) run(list);
        for (auto& ring : s.rings) run(ring.moments);
    };
    show(on);
    const LLSD body = on ? byId(moment.id).with("on", true)
        : LLSD().with("on", false).with("place", LLSD().with("region", place.region).with("parcel", place.parcel));
    ask("save", body, [show, on](const LLSD&, const std::string& trouble)
    {
        if (!trouble.empty()) show(!on);
        else state().store.placesKnown[S32(Tab::Saved)] = false;
    });
}

void remove(const std::string& id, Done done)
{
    ask("remove", byId(id), [id, done](const LLSD&, const std::string& trouble)
    {
        if (trouble.empty()) drop(id);
        if (done) done(trouble);
    });
}

void report(const std::string& id, const char* reason, Done done)
{
    ask("report", byId(id).with("reason", reason), [id, done](const LLSD&, const std::string& trouble)
    {
        if (trouble.empty()) drop(id);
        if (done) done(trouble);
    });
}

void reply(const Moment& moment, const std::string& words, Done done)
{
    const std::string id = moment.id;
    ask("reply", byId(id).with("words", words), [id, words, done](const LLSD& answer, const std::string& trouble)
    {
        std::string problem = trouble;
        if (trouble.empty() && answer["message"].asBoolean())
        {
            // The owner of a story likes replies as messages: this one goes as any other message does.
            const LLUUID to = answer["to"].asUUID();
            LLAvatarName name;
            LLAvatarNameCache::get(to, &name);
            const LLUUID session = !gIMMgr || AurexaRLV::blocked("sendim") || AurexaRLV::blocked("startim") ? LLUUID::null
                : gIMMgr->addSession(name.getCompleteName(), IM_NOTHING_SPECIAL, to);
            if (session.isNull()) problem = "Messages are restricted right now";
            else LLIMModel::sendMessage("Your story: " + words, session, to, IM_NOTHING_SPECIAL);
        }
        else if (trouble.empty()) takeReplies(id, answer["replies"]);
        if (done) done(problem);
    });
}

void unreply(const std::string& id)
{
    Store& s = settled().store;
    const std::string of = s.repliesFor;
    ask("unreply", byId(id), [of](const LLSD&, const std::string&) { if (state().store.repliesFor == of) replies(of); });
}

void closeFriend(const LLUUID& avatar, bool on)
{
    for (auto& one : settled().store.friends)
        if (one.avatar == avatar) one.close = on;
    ask("close", LLSD().with("avatar", avatar).with("on", on), [](const LLSD& answer, const std::string& trouble)
    {
        if (trouble.empty()) takeFriends(answer["friends"]);
        else friends();
    });
}

void choose(Audience audience)
{
    settled().store.me.audience = audience;
    change(LLSD().with("audience", Audiences[S32(audience)]));
}

void choose(Share share)
{
    settled().store.me.place = share;
    change(LLSD().with("place", Shares[S32(share)]));
    if (share == Share::Never) refresh();
}

void choose(const char* key, bool on)
{
    Me& m = settled().store.me;
    const std::string name(key);
    (name == "save" ? m.save : name == "messages" ? m.messages : m.seen) = on;
    change(LLSD().with(name, on));
}

void about(const std::string& words)
{
    settled().store.me.about = settled().store.you.about = words;
    change(LLSD().with("about", words));
}

void erase(Done done)
{
    ask("erase", LLSD().with("confirmed", true), [done](const LLSD&, const std::string& trouble)
    {
        if (trouble.empty())
        {
            State& s = state();
            s.store = Store();
            s.pictures.clear();
            s.blockedSent = false;
            s.next = 0.;
            gSavedPerAccountSettings.setBOOL("AeloMomentsJoined", false);
            gSavedPerAccountSettings.setString("AeloMomentsHere", "");
        }
        if (done) done(trouble);
    });
}

bool posting() { return state().posting; }

void post(const Draft& draft, Done done)
{
    State& s = settled();
    if (s.posting) return;
    LLSD body;
    body["kind"] = Kinds[S32(draft.kind)];
    body["audience"] = Audiences[S32(draft.audience)];
    body["words"] = draft.words;
    body["back"] = Backs[llclamp(draft.back, 0, Photo)];
    body["face"] = Faces[llclamp(draft.face, 0, 3)];
    if (draft.kind == Kind::Place) body["stay"] = Stays[S32(draft.stay)];
    // A picture is rated by where it was taken, a place by the place.
    S32 content = gAgent.getRegion() ? rated(gAgent.getRegion()->getSimAccess()) : 1;
    if (!draft.place.empty())
    {
        const Place& place = draft.place;
        body["place"] = LLSD().with("region", place.region).with("parcel", place.parcel).with("x", place.x).with("y", place.y)
            .with("z", place.z).with("gx", place.gx).with("gy", place.gy).with("people", place.people);
        body["teleport"] = draft.teleport;
        body["savable"] = draft.savable;
        if (draft.kind == Kind::Landmark)
        {
            const auto* sim = LLWorldMap::getInstance()->simInfoFromName(place.region);
            content = sim && !sim->isDown() ? (sim->isPG() ? 0 : sim->getAccessString() == LLViewerRegion::accessToString(SIM_ACCESS_ADULT) ? 2 : 1) : 1;
        }
    }
    body["content"] = content;
    if (!s.shot.sent.empty()) body["picture"] = s.shot.sent;
    s.posting = true;
    const bool leaves = draft.kind == Kind::Place && draft.stay == Stay::Leave;
    const std::string at = spot();
    ask("post", body, [done, leaves, at](const LLSD&, const std::string& trouble)
    {
        State& s = state();
        s.posting = false;
        if (trouble.empty())
        {
            if (leaves) gSavedPerAccountSettings.setString("AeloMomentsHere", at.empty() ? std::string("-") : at);
            s.shot = Shot();
            s.next = 0.;
            if (s.store.you.known) readPerson(gAgentID);
        }
        if (done) done(trouble);
    });
}

// ---------------------------------------------------------------- pictures
LLTexture* picture(const std::string& id, F32& shape)
{
    State& s = settled();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    auto found = s.pictures.find(id);
    if (found == s.pictures.end() || (found->second.state == Picture::State::Missing && now >= found->second.again))
    {
        if (s.fetching >= Fetching || !signedIn()) return nullptr;
        if (found == s.pictures.end() && s.pictures.size() >= KeptPictures)
        {
            // The one longest out of sight makes room; one on screen never does.
            const auto oldest = std::min_element(s.pictures.begin(), s.pictures.end(),
                [](const auto& a, const auto& b) { return a.second.used < b.second.used; });
            if (now - oldest->second.used < 1.) return nullptr;
            s.pictures.erase(oldest);
        }
        found = s.pictures.insert_or_assign(id, Picture()).first;
        found->second.used = now;
        fetch(id, s.turn);
    }
    found->second.used = now;
    if (found->second.state != Picture::State::Ready) return nullptr;
    shape = found->second.shape;
    return found->second.texture.get();
}

LLTexture* map(const Place& place)
{
    if (place.gx <= 0 || place.gy <= 0) return nullptr;
    auto& maps = settled().maps;
    if (maps.size() > 40) maps.clear();
    auto& tile = maps[{place.gx, place.gy}];
    if (tile.isNull()) tile = LLWorldMap::getInstance()->getObjectsTile(U32(place.gx), U32(place.gy), 1);
    return tile.notNull() && tile->hasGLTexture() ? tile.get() : nullptr;
}

void shoot(Shape shape, Done done)
{
    // Between frames, so the picture never interrupts one being drawn.
    doOnIdleOneTime([shape, done, turn = settled().turn]
    {
        State& s = settled();
        if (s.turn != turn || !gViewerWindow) return;
        const S32 width = shape == Shape::Tall ? 480 : shape == Shape::Wide ? 640 : 560;
        const S32 height = shape == Shape::Tall ? 1039 : shape == Shape::Wide ? 400 : 560;
        LLPointer<LLImageRaw> raw = new LLImageRaw;
        std::string trouble;
        Shot shot;
        if (!gViewerWindow->rawSnapshot(raw, width, height, false, false, false, false, true, false, false, LLSnapshotModel::SNAPSHOT_TYPE_COLOR) ||
            raw->isBufferInvalid() || raw->getComponents() != 3)
            trouble = "That picture could not be taken";
        else
        {
            for (const S32 quality : {84, 70, 52})
            {
                LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
                jpeg->setEncodeQuality(quality);
                if (!jpeg->encode(raw, 0.f)) break;
                if (size_t(jpeg->getDataSize()) > MostSent) continue;
                shot.sent = LLBase64::encode(jpeg->getData(), size_t(jpeg->getDataSize()));
                break;
            }
            shot.shape = F32(raw->getWidth()) / F32(raw->getHeight());
            fitted(*raw);
            if (!raw->isBufferInvalid()) shot.texture = shown(raw.get());
            if (shot.sent.empty() || shot.texture.isNull()) trouble = "That picture could not be taken";
        }
        if (trouble.empty()) s.shot = shot;
        if (done) done(trouble);
    });
}

LLTexture* shot(F32& shape)
{
    shape = state().shot.shape;
    return state().shot.texture.get();
}

void dropShot() { state().shot = Shot(); }

// ---------------------------------------------------------------- places
Place here()
{
    Place place;
    const auto* region = gAgent.getRegion();
    if (!region || AurexaRLV::blocked("showloc") || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE) return place;
    place.region = region->getName();
    if (const auto* land = LLViewerParcelMgr::getInstance()->getAgentParcel()) place.parcel = land->getName();
    const LLVector3 at = gAgent.getPositionAgent();
    place.x = llclamp(ll_round(at.mV[VX]), 0, 1024);
    place.y = llclamp(ll_round(at.mV[VY]), 0, 1024);
    place.z = llclamp(ll_round(at.mV[VZ]), 0, 5000);
    U32 gx = 0, gy = 0;
    from_region_handle(region->getHandle(), &gx, &gy);
    place.gx = S32(gx / REGION_WIDTH_UNITS);
    place.gy = S32(gy / REGION_WIDTH_UNITS);
    uuid_vec_t ids;
    std::vector<LLVector3d> positions;
    LLWorld::getInstance()->getAvatars(&ids, &positions, gAgent.getPositionGlobal(), 96.f);
    place.people = llclamp(S32(ids.size()), 0, 500);
    place.teleport = true;
    return place;
}

void go(const Place& place, Done done)
{
    if (AurexaRLV::blocked("tploc"))
    {
        if (done) done("Teleports are restricted right now");
        return;
    }
    const LLVector3d within(place.x, place.y, place.z);
    if (const auto* sim = LLWorldMap::getInstance()->simInfoFromName(place.region))
    {
        if (sim->isDown())
        {
            if (done) done(place.region + " is offline right now");
            return;
        }
        gAgent.teleportViaLocation(sim->getGlobalOrigin() + within);
        return;
    }
    // Found by its name, as it may have moved on the map since.
    const auto found = std::make_shared<bool>(false);
    LLWorldMapMessage::getInstance()->sendNamedRegionRequest(place.region, [found, within](U64 handle, const std::string&, const LLUUID&, bool)
    {
        if (*found || !handle) return;
        *found = true;
        gAgent.teleportViaLocation(from_region_handle(handle) + within);
    }, std::string(), false);
    doAfterInterval([found, done]
    {
        if (*found) return;
        *found = true;
        if (done) done("That place is not on the map right now");
    }, 8.f);
}

std::vector<Landmark> landmarks()
{
    std::vector<Landmark> list;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    LLIsType kind(LLAssetType::AT_LANDMARK);
    gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, kind);
    for (const auto& item : items)
    {
        if (item.isNull()) continue;
        Landmark one{item->getUUID(), item->getName(), item->getName()};
        // Second Life ends their names with "(x, y, z)", which the list has no room for.
        if (const auto at = one.name.rfind(" ("); at != std::string::npos && at > 0 && one.name.back() == ')' &&
            one.name.find_first_not_of("0123456789, ", at + 2) == one.name.size() - 1) one.name.erase(at);
        LLStringUtil::toLower(one.find);
        list.push_back(std::move(one));
    }
    std::sort(list.begin(), list.end(), [](const Landmark& a, const Landmark& b) { return LLStringUtil::compareInsensitive(a.name, b.name) < 0; });
    return list;
}

void open(const LLUUID& item, std::function<void(const Place& place, const std::string& trouble)> done)
{
    const auto settledOnce = std::make_shared<bool>(false);
    const auto finish = [done, settledOnce](const Place& place, const std::string& trouble)
    {
        if (*settledOnce) return;
        *settledOnce = true;
        done(place, trouble);
    };
    const auto* kept = gInventory.getItem(item);
    if (!kept)
    {
        finish(Place(), "That landmark is gone");
        return;
    }
    const std::string name = kept->getName();
    const auto read = [item, name, finish]
    {
        LLVector3d global;
        if (!LLLandmarkActions::getLandmarkGlobalPos(item, global)) return false;
        LLLandmarkActions::getRegionNameAndCoordsFromPosGlobal(global, [global, name, finish](std::string& region, S32 x, S32 y, S32 z)
        {
            Place place;
            place.region = region;
            place.parcel = name.substr(0, name.find(", "));     // Second Life names them "Parcel, Region (x,y,z)"
            place.x = llclamp(x, 0, 1024);
            place.y = llclamp(y, 0, 1024);
            place.z = llclamp(z, 0, 5000);
            place.gx = S32(global.mdV[VX] / REGION_WIDTH_UNITS);
            place.gy = S32(global.mdV[VY] / REGION_WIDTH_UNITS);
            place.teleport = true;
            finish(place, region.empty() ? "That place is not on the map right now" : "");
        });
        return true;
    };
    if (!read()) LLLandmarkActions::getLandmark(item, [read](LLLandmark*) { read(); });
    doAfterInterval([finish] { finish(Place(), "That landmark could not be opened"); }, 10.f);
}

void beat()
{
    static LLCachedControl<std::string> kept(gSavedPerAccountSettings, "AeloMomentsHere", "");
    const std::string left = kept();
    State& s = state();
    if (left.empty() || s.leaving || !signedIn() || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE) return;
    const std::string at = spot();
    if (at.empty() || at == left) return;
    s.leaving = true;
    ask("leave", LLSD::emptyMap(), [left](const LLSD&, const std::string& trouble)
    {
        state().leaving = false;
        // A new "until I leave" may have been posted while this was away.
        if (trouble.empty() && gSavedPerAccountSettings.getString("AeloMomentsHere") == left) gSavedPerAccountSettings.setString("AeloMomentsHere", "");
        state().next = 0.;
    });
}
}
