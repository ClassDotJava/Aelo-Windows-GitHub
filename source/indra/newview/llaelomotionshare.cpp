/** Hair and jewelry motion shared between Aelo users. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelomotionshare.h"

#include "llaeloappearance.h"
#include "llaeloweather.h"
#include "llagent.h"
#include "llaurexashop.h"
#include "llcharacter.h"
#include "llframetimer.h"
#include "llmutelist.h"
#include "llsdserialize.h"
#include "llselectmgr.h"
#include "lluictrl.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llvoavatarself.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>
#include <vector>

namespace AeloMotionShare
{
namespace
{
constexpr char hiddenSetting[] = "AeloMotionHidden";
constexpr F32 earshot = 24.f;       // metres; motion itself starts closer
constexpr std::size_t mostItems = 12, mostAsked = 24; // the server's limits
constexpr F64 settled = 3.;         // a slider that still moves is not sent
constexpr F64 renew = 300.;         // a share ends by itself after 15 minutes
constexpr F64 again = 12., quiet = 30., forget = 45.;

struct Asked
{
    F64 next = 0., seen = 0.;
};
struct State
{
    LLUUID account;
    std::map<LLUUID, Person> people;
    std::map<LLUUID, Asked> asked;
    std::set<LLUUID> hidden;
    F64 tick = 0.;
    // Yours
    std::string waiting, sent;      // the last one seen, and the one it has
    std::string token;
    F64 since = 0., publishAt = 0., renewed = 0.;
    bool publishing = false, refused = false;
    // Theirs
    F64 askAt = 0.;
    bool asking = false;
    U32 session = 0;                // answers for another login are dropped
};
State state;

void syncAccount()
{
    if (state.account == gAgent.getID()) return;
    const U32 session = state.session + 1;
    state = {};
    state.session = session;
    state.account = gAgent.getID();
    if (state.account.isNull()) return;
    const LLSD table = gSavedPerAccountSettings.getLLSD(hiddenSetting);
    for (auto it = table.beginArray(); it != table.endArray(); ++it)
        if (const LLUUID id = it->asUUID(); id.notNull()) state.hidden.insert(id);
}

// The server may be older than this viewer, or away.
F64 later(const LLSD& answer) { return answer["http_status"].asInteger() == 404 ? 900. : 60.; }

LLSD yours()
{
    LLSD body = LLSD::emptyMap(), items = LLSD::emptyArray();
    if (sharing())
        for (const auto& one : AeloAccessoryMotion::shared())
        {
            if (items.size() >= S32(mostItems)) break;
            LLSD row = AeloAccessoryMotion::toRow(one.profile);
            row["object"] = one.object.asString();
            items.append(row);
        }
    body["items"] = items;
    if (!items.size()) return body;
    const auto wind = AeloWeather::wind();
    LLSD air = LLSD::emptyMap();
    air["from"] = wind.from;
    air["strength"] = wind.strength;
    air["gusts"] = wind.gusts;
    // Soaking takes a while: tell it in quarters.
    air["wet"] = F32(ll_round(AeloWeather::air().wet * 4.f)) * .25f;
    air["hair"] = gSavedSettings.getBOOL("AeloMotionWindHair");
    air["jewelry"] = gSavedSettings.getBOOL("AeloMotionWindJewelry");
    body["wind"] = air;
    const F32 gap = gSavedSettings.getF32("AeloMotionLayerGap");
    body["gap"] = !gSavedSettings.getBOOL("AeloMotionLayers") ? -1.f : std::isfinite(gap) ? llclamp(gap, 0.f, 6.f) : 2.f;
    return body;
}

void publish(F64 now)
{
    const std::string token = AurexaShop::motionToken();
    if (token != state.token)
    {
        state.token = token;
        state.sent.clear();
        state.publishAt = 0.;
        state.refused = false;
    }
    if (token.empty() || state.publishing) return;
    const LLSD body = yours();
    std::ostringstream text;
    text << body;
    const std::string mark = text.str();
    if (mark != state.waiting)
    {
        state.waiting = mark;
        state.since = now;
    }
    const bool nothing = !body["items"].size();
    if (nothing && state.sent.empty()) return; // It never had anything.
    if (now - state.since < settled || now < state.publishAt) return;
    if (mark == state.sent && now - state.renewed < renew) return;
    state.publishing = true;
    const U32 session = state.session;
    AurexaShop::motion("/motion", body, [session, token, mark, nothing](LLSD answer)
    {
        if (session != state.session) return;
        state.publishing = false;
        const F64 time = LLFrameTimer::getElapsedSeconds();
        if (token != state.token) return;
        state.refused = answer.has("error");
        if (state.refused)
        {
            state.publishAt = time + later(answer);
            return;
        }
        state.sent = nothing ? std::string() : mark;
        state.publishAt = 0.;
        state.renewed = time;
    });
}

Person read(const LLSD& row)
{
    Person person;
    const LLSD& items = row["items"];
    for (auto it = items.beginMap(); it != items.endMap() && person.items.size() < mostItems; ++it)
    {
        LLUUID id;
        if (!id.set(it->first, false) || id.isNull() || !it->second.isMap()) continue;
        LLSD one = it->second;
        one["enabled"] = true;
        person.items[id] = AeloAccessoryMotion::fromRow(one);
    }
    const LLSD& wind = row["wind"];
    if (wind.isMap())
    {
        person.wind = {AeloWind::bounded(F32(wind["from"].asReal()), 0.f, 360.f, 0.f),
                       AeloWind::bounded(F32(wind["strength"].asReal()), 0.f, 1.f, 0.f),
                       AeloWind::bounded(F32(wind["gusts"].asReal()), 0.f, 1.f, 0.f)};
        person.wet = AeloWind::bounded(F32(wind["wet"].asReal()), 0.f, 1.f, 0.f);
        person.windHair = wind["hair"].asBoolean();
        person.windJewelry = wind["jewelry"].asBoolean();
    }
    person.gap = row.has("gap") ? AeloWind::bounded(F32(row["gap"].asReal()), -1.f, 6.f, -1.f) : -1.f;
    return person;
}

void ask(F64 now)
{
    const LLVector3 camera = LLViewerCamera::getInstance()->getOrigin();
    std::vector<std::pair<F32, LLUUID>> around;
    for (auto* character : LLCharacter::sInstances)
    {
        auto* avatar = dynamic_cast<LLVOAvatar*>(character);
        if (!avatar || avatar->isDead() || avatar->isSelf() || avatar->isUIAvatar() || avatar->isControlAvatar()) continue;
        const F32 away = dist_vec(avatar->getPositionAgent(), camera);
        const LLUUID& id = avatar->getID();
        if (!(away < earshot) || state.hidden.count(id) || LLMuteList::getInstance()->isMuted(id)) continue;
        state.asked[id].seen = now;
        around.push_back({away, id});
    }
    for (auto it = state.asked.begin(); it != state.asked.end(); )
    {
        if (now - it->second.seen < forget) { ++it; continue; }
        state.people.erase(it->first);
        it = state.asked.erase(it);
    }
    if (state.asking || now < state.askAt || around.empty()) return;
    std::sort(around.begin(), around.end());
    // Nobody is asked about alone if others are due in a moment.
    std::vector<LLUUID> names;
    bool due = false;
    for (const auto& [away, id] : around)
    {
        const F64 next = state.asked[id].next;
        due = due || now >= next;
        if (now >= next - 4. && names.size() < mostAsked) names.push_back(id);
    }
    if (!due || names.empty()) return;
    LLSD body = LLSD::emptyMap(), list = LLSD::emptyArray();
    for (const auto& id : names) list.append(id.asString());
    body["avatars"] = list;
    state.asking = true;
    const U32 session = state.session;
    AurexaShop::motion("/motion/near", body, [session, names](LLSD answer)
    {
        if (session != state.session) return;
        state.asking = false;
        const F64 time = LLFrameTimer::getElapsedSeconds();
        const LLSD& answered = answer; // reading must not add a key
        if (answered.has("error") || !answered["people"].isMap())
        {
            state.askAt = time + later(answered);
            return;
        }
        state.askAt = time + 3.;
        for (const auto& id : names)
        {
            auto& one = state.asked[id];
            const LLSD& row = answered["people"][id.asString()];
            one.next = time + (row.isMap() ? again : quiet);
            if (!one.seen) one.seen = time;
            if (row.isMap()) state.people[id] = read(row);
            else state.people.erase(id);
        }
    });
}

// The person under the right-click, or the one wearing what was clicked.
LLVOAvatar* clicked()
{
    auto* object = LLSelectMgr::getInstance()->getSelection()->getPrimaryObject();
    auto* avatar = object ? object->getAvatarAncestor() : nullptr;
    return avatar && !avatar->isSelf() && !avatar->isControlAvatar() ? avatar : nullptr;
}
} // namespace

bool sharing() { return gSavedSettings.getBOOL("AeloMotionShare"); }
bool showing() { return gSavedSettings.getBOOL("AeloMotionOthers"); }
const std::map<LLUUID, Person>& people() { return state.people; }

void update()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < state.tick) return;
    syncAccount();
    state.tick = now + 1.;
    if (!isAgentAvatarValid() || !gAgent.getRegion() || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE
        || !AurexaShop::socialAvailable()) return;
    publish(now);
    if (showing() && !AeloAppearance::tokens.reduceMotion) ask(now);
    else if (!state.people.empty() || !state.asked.empty())
    {
        state.people.clear();
        state.asked.clear();
    }
}

std::string status()
{
    if (!sharing()) return "Only you see your hair and jewelry move.";
    if (state.token.empty()) return "Connect your Aelo account in the Decoration Shop to share this.";
    if (state.refused) return "The Aelo server is not taking this right now. It tries again by itself.";
    if (!state.sent.empty()) return "People near you who use Aelo see this too.";
    return "Saved items are shared with people near you who use Aelo.";
}

bool hidden(const LLUUID& avatar)
{
    syncAccount();
    return state.hidden.count(avatar) != 0;
}

void hide(const LLUUID& avatar, bool on)
{
    syncAccount();
    if (avatar.isNull() || avatar == state.account || state.account.isNull()) return;
    if (on)
    {
        state.hidden.insert(avatar);
        state.people.erase(avatar);
    }
    else state.hidden.erase(avatar);
    state.asked.erase(avatar); // Ask again at once when it is turned back on.
    LLSD table = LLSD::emptyArray();
    for (const auto& id : state.hidden) table.append(id);
    gSavedPerAccountSettings.setLLSD(hiddenSetting, table);
}

void registerMenu()
{
    LLUICtrl::CommitCallbackRegistry::defaultRegistrar().add("Aelo.HideMotion", [](LLUICtrl*, const LLSD&)
    {
        if (auto* avatar = clicked()) hide(avatar->getID(), !hidden(avatar->getID()));
    });
    LLUICtrl::EnableCallbackRegistry::defaultRegistrar().add("Aelo.MotionHidden", [](LLUICtrl*, const LLSD&)
    {
        const auto* avatar = clicked();
        return avatar && hidden(avatar->getID());
    });
}
}
