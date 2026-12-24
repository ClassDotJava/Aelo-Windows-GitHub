/** What you write on profiles, on its way to Second Life. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloprofilesave.h"
#include "llagent.h"
#include "llavatariconctrl.h" // LLAvatarIconIDCache
#include "llcallbacklist.h" // doAfterInterval
#include "llcorehttputil.h"
#include "llcoros.h"
#include "llframetimer.h"
#include "llsdutil.h"
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <utility>

namespace
{
// Seconds until another try, and for how long an answer may be older than a change.
constexpr std::array<F32, 4> waits{5.f, 15.f, 45.f, 120.f};
constexpr F64 settling = 20.;

using Part = std::pair<LLUUID, std::string>;
struct Line
{
    LLSD value;          // the newest one
    bool busy = false;   // a request is out
    bool done = false;   // and the grid has this value
    S32 misses = 0;
    U32 ticket = 0;      // the request or wait that still counts
    F64 at = 0.;         // when it arrived, or was given up
};
unsigned news = 0;

bool same(const LLSD& a, const LLSD& b) { return a.type() == b.type() && a.asString() == b.asString(); }
bool gaveUp(const Line& line) { return !line.busy && !line.done && line.misses > S32(waits.size()); }

// They belong to the account that made them and never reach another one.
std::map<Part, Line>& lines()
{
    static LLUUID owner;
    static std::map<Part, Line> kept;
    if (owner != gAgentID)
    {
        owner = gAgentID;
        kept.clear();
    }
    return kept;
}

// One request. Profile parts are saved through the AgentProfile capability, as
// the official viewer does.
void put(const LLUUID& person, const LLSD& parts, std::function<void(bool)> done)
{
    const std::string cap = gAgent.getRegionCapability("AgentProfile");
    if (cap.empty())
    {
        done(false);
        return;
    }
    LLCoros::instance().launch("aeloProfilePut", [url = cap + "/" + person.asString(), parts, done]()
    {
        auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("aeloProfilePut", LLCore::HttpRequest::DEFAULT_POLICY_ID);
        auto request = std::make_shared<LLCore::HttpRequest>();
        auto options = std::make_shared<LLCore::HttpOptions>();
        options->setFollowRedirects(true);
        const LLSD result = adapter->putAndSuspend(request, url, parts, options, LLCore::HttpHeaders::ptr_t());
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        if (!status) LL_WARNS("AeloProfile") << "A profile change was not saved: " << status.toString() << LL_ENDL;
        done(bool(status));
    });
}

void send(const Part& part)
{
    static U32 tickets = 0;
    auto& line = lines()[part];
    if (line.busy || line.done) return;
    line.busy = true;
    const U32 ticket = line.ticket = ++tickets;
    ++news;
    put(part.first, LLSD().with(part.second, line.value), [part, ticket, sent = line.value](bool ok)
    {
        auto& all = lines();
        const auto found = all.find(part);
        if (found == all.end() || found->second.ticket != ticket) return;
        auto& now = found->second;
        const bool newest = same(now.value, sent);
        now.busy = false;
        now.at = LLFrameTimer::getElapsedSeconds();
        now.done = ok && newest;
        now.misses = ok || !newest ? 0 : now.misses + 1;
        ++news;
        // Every small portrait of you shows the new picture.
        if (now.done && part.second == AeloProfileSave::Picture) LLAvatarIconIDCache::getInstance()->add(part.first, sent.asUUID());
        if (now.done || gaveUp(now)) return;
        if (now.misses == 0)
        {
            send(part); // it was changed again in the meantime
            return;
        }
        doAfterInterval([part, ticket]
        {
            const auto& waiting = lines();
            if (const auto again = waiting.find(part); again != waiting.end() && again->second.ticket == ticket) send(part);
        }, waits[size_t(now.misses - 1)]);
    });
}
}

void AeloProfileSave::set(const LLUUID& person, const std::string& part, const LLSD& value)
{
    if (person.isNull()) return;
    const Part key{person, part};
    auto& line = lines()[key];
    // The very same words on their way, or just arrived, need no second trip.
    const bool fresh = line.done && LLFrameTimer::getElapsedSeconds() - line.at < settling;
    if ((line.busy || fresh) && same(line.value, value)) return;
    line.value = value;
    line.done = false;
    line.misses = 0;
    ++news;
    send(key);
}

void AeloProfileSave::saved(const LLUUID& person, const std::string& part, const LLSD& value)
{
    if (person.isNull()) return;
    auto& line = lines()[{person, part}];
    line.value = value;
    line.misses = 0;
    // A request that is still out would put an older one back; this one follows it.
    line.done = !line.busy;
    if (line.done) line.ticket = 0;
    line.at = LLFrameTimer::getElapsedSeconds();
    ++news;
}

AeloProfileSave::State AeloProfileSave::state(const LLUUID& person, const std::string& part)
{
    const auto& all = lines();
    const auto found = all.find({person, part});
    if (found == all.end()) return State::Rest;
    const auto& line = found->second;
    if (line.done) return LLFrameTimer::getElapsedSeconds() - line.at < settling ? State::Saved : State::Rest;
    return gaveUp(line) ? State::Failed : line.misses > 0 ? State::Retrying : State::Saving;
}

LLSD AeloProfileSave::latest(const LLUUID& person, const std::string& part, const LLSD& answered, F64 when)
{
    const auto& all = lines();
    const auto found = all.find({person, part});
    if (found == all.end()) return answered;
    const auto& line = found->second;
    if (line.done) return when - line.at < settling ? line.value : answered;
    // Only your own words are worth keeping when the grid would not take them.
    return gaveUp(line) && part != Notes ? answered : line.value;
}

unsigned AeloProfileSave::changes() { return news; }
