/** Aelo Together. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelotogether.h"

#include "llaeloavatarportrait.h"
#include "llaelowatchtogether.h"
#include "llagent.h"
#include "llagentui.h"
#include "llaurexacomponents.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llcallbacklist.h"
#include "llcallingcard.h"
#include "llcommandhandler.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llinstantmessage.h"
#include "lllineeditor.h"
#include "llmutelist.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llsdutil.h"
#include "llui.h"
#include "llviewermessage.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include <algorithm>
#include <deque>

namespace AeloTogether
{
namespace
{
struct Member
{
    LLUUID id, region;
    bool leader = false, away = false, located = false;
    std::string place;
    LLVector3d position;
};
struct Line
{
    LLUUID who;
    bool event = false;
    std::string text;
};
struct Invite
{
    LLUUID party, from;
    std::string name;
    S32 icon = 0, members = 0;
};
struct State
{
    LLUUID agent, party, leader, activityHost, lastLeaderRegion;
    std::string name, activity, base, notice;
    S32 icon = 0, lastMessage = 0;
    std::vector<Member> members;
    std::vector<LLUUID> invited;
    std::deque<Line> chat;
    std::vector<Invite> invites;
    bool follow = false, busy = false, beating = false, checked = false, ticking = false;
    U32 generation = 0;
    F64 nextBeat = 0., nextCheck = 0., noticeAt = 0.;
} s;

// Party colours: the badge behind the party's first letter.
const LLColor4 kColors[8] = {
    LLColor4(.56f, .59f, 1.f, 1.f), LLColor4(1.f, .71f, .82f, 1.f), LLColor4(.5f, .85f, .71f, 1.f), LLColor4(1.f, .73f, .54f, 1.f),
    LLColor4(.78f, .64f, 1.f, 1.f), LLColor4(.49f, .78f, 1.f, 1.f), LLColor4(1.f, .88f, .48f, 1.f), LLColor4(1.f, .56f, .64f, 1.f)};

F64 now() { return LLFrameTimer::getElapsedSeconds(); }
LLFloaterAeloTogether* ui() { return dynamic_cast<LLFloaterAeloTogether*>(LLFloaterReg::findInstance("aelo_together")); }
bool open() { auto* view = ui(); return view && view->getVisible() && !view->isMinimized(); }

std::string name(const LLUUID& id)
{
    if (id == gAgentID) return "You";
    LLAvatarName found;
    if (LLAvatarNameCache::get(id, &found)) return found.getDisplayName();
    return "Resident";
}

void say(const std::string& text) { s.notice = text; s.noticeAt = now(); }

void reset()
{
    const auto generation = s.generation + 1;
    const bool ticking = s.ticking;
    s = State{};
    s.generation = generation;
    s.ticking = ticking;
    s.agent = gAgentID;
}

const Member* leader()
{
    for (const auto& m : s.members) if (m.leader) return &m;
    return nullptr;
}

void apply(const LLSD& view)
{
    if (!view.isMap() || !view.has("party")) return;
    const LLUUID party = view["party"].asUUID();
    if (party != s.party) { s.chat.clear(); s.lastMessage = 0; s.lastLeaderRegion.setNull(); }
    s.party = party;
    s.name = view["name"].asString();
    s.icon = llclamp(view["icon"].asInteger(), 0, 7);
    s.leader = view["leader"].asUUID();
    s.members.clear();
    for (const auto& row : llsd::inArray(view["members"]))
    {
        Member m;
        m.id = row["avatar"].asUUID();
        m.leader = row["leader"].asBoolean();
        m.away = row["status"].asString() != "here";
        m.place = row["place"].asString();
        m.region = row["region"].asUUID();
        if (row["position"].isArray() && row["position"].size() == 3)
        {
            m.position = LLVector3d(row["position"][0].asReal(), row["position"][1].asReal(), row["position"][2].asReal());
            m.located = true;
        }
        if (m.id.notNull()) s.members.push_back(m);
    }
    s.invited.clear();
    for (const auto& id : llsd::inArray(view["invited"])) s.invited.push_back(id.asUUID());
    for (const auto& row : llsd::inArray(view["messages"]))
    {
        const S32 id = row["id"].asInteger();
        if (id <= s.lastMessage) continue;
        s.lastMessage = id;
        const LLUUID who = row["avatar"].asUUID();
        if (LLMuteList::getInstance()->isMuted(who)) continue;
        s.chat.push_back({who, row["kind"].asString() == "event", row["text"].asString()});
        if (s.chat.size() > 200) s.chat.pop_front();
    }
    s.activity = view["activity"]["kind"].asString();
    s.activityHost = view["activity"]["host"].asUUID();

    // Follow the leader: when they arrive somewhere new, go with them (when chosen) or offer it.
    if (const auto* lead = leader())
    {
        if (lead->id != gAgentID && lead->region.notNull())
        {
            const bool moved = s.lastLeaderRegion.notNull() && lead->region != s.lastLeaderRegion;
            const bool apart = !gAgent.getRegion() || gAgent.getRegion()->getRegionID() != lead->region;
            if (moved && apart && s.follow && lead->located)
            {
                say("Following " + name(lead->id) + " to " + (lead->place.empty() ? std::string("their new place") : lead->place) + "…");
                gAgent.teleportViaLocation(lead->position);
            }
        }
        s.lastLeaderRegion = lead->region;
    }
}

void invites(const LLSD& list)
{
    s.invites.clear();
    for (const auto& row : llsd::inArray(list))
    {
        Invite i;
        i.party = row["party"].asUUID();
        i.from = row["invited_by"].asUUID();
        i.name = row["name"].asString();
        i.icon = llclamp(row["icon"].asInteger(), 0, 7);
        i.members = row["members"].asInteger();
        if (i.party.notNull() && !LLMuteList::getInstance()->isMuted(i.from)) s.invites.push_back(i);
    }
}

// One request to the party service. Answers for another avatar or login are dropped.
void call(const std::string& path, const LLSD& body, std::function<void(const LLSD&)> done)
{
    if (gAgentID.isNull() || !AurexaShopAccount::linked())
    {
        say("Link your avatar to Aelo first (the account prompt opens).");
        AurexaShopAccount::connect();
        return;
    }
    const auto generation = s.generation;
    const auto agent = gAgentID;
    s.base = AurexaShopAPI::endpoint();
    AurexaShopAPI::request(s.base, "/v1/together/" + path, AurexaShopAccount::token(), body,
        [generation, agent, done, path](LLSD result)
        {
            if (generation != s.generation || agent != gAgentID) return;
            if (result.has("error"))
            {
                const auto& error = result["error"];
                say(error.isMap() ? error["message"].asString() : error.asString());
                // The party ended or you were removed: back to the start screen.
                if (result["http_status"].asInteger() == 404 && path != "join" && path != "decline")
                {
                    s.party.setNull(); s.members.clear(); s.chat.clear(); s.lastMessage = 0;
                }
                done(LLSD());
                return;
            }
            done(result);
        });
}

void check()
{
    if (s.busy) return;
    s.busy = true;
    call("mine", LLSD(), [](const LLSD& result)
    {
        s.busy = false; s.checked = true;
        if (!result.isMap()) return;
        if (result["party"].isMap()) apply(result["party"]);
        else { s.party.setNull(); s.members.clear(); }
        invites(result["invites"]);
    });
}

void beat()
{
    if (s.beating || s.party.isNull()) return;
    LLSD body;
    body["party"] = s.party;
    body["after"] = s.lastMessage;
    body["status"] = gAgent.getAFK() ? "away" : "here";
    if (auto* region = gAgent.getRegion())
    {
        std::string place = LLViewerParcelMgr::getInstance()->getAgentParcelName();
        place = place.empty() ? region->getName() : place + ", " + region->getName();
        body["place"] = place.substr(0, 80);
        body["region"] = region->getRegionID();
        const LLVector3d at = gAgent.getPositionGlobal();
        LLSD position = LLSD::emptyArray();
        position.append(at.mdV[VX]); position.append(at.mdV[VY]); position.append(at.mdV[VZ]);
        body["position"] = position;
    }
    s.beating = true;
    call("beat", body, [](const LLSD& result) { s.beating = false; if (result.isMap()) apply(result); });
}

// Runs once a second while logged in: keeps you in your party and the window current.
void tick()
{
    if (gAgentID != s.agent) reset();
    if (gAgentID.isNull()) return;
    const F64 time = now();
    if (s.party.notNull())
    {
        if (time >= s.nextBeat) { s.nextBeat = time + (open() ? 3. : 10.); beat(); }
    }
    else if (open() && time >= s.nextCheck)
    {
        s.nextCheck = time + 10.;
        check();
    }
}

void startTicking()
{
    if (s.ticking) return;
    s.ticking = true;
    doPeriodically([] { tick(); return false; }, 1.f);
}

void act(const std::string& action, LLSD body, const std::string& done = "")
{
    body["party"] = s.party;
    body["after"] = s.lastMessage;
    call(action, body, [done](const LLSD& result)
    {
        if (!result.isMap()) return;
        if (result.has("left")) { s.party.setNull(); s.members.clear(); s.chat.clear(); s.lastMessage = 0; invites(result["invites"]); }
        else apply(result);
        if (!done.empty()) say(done);
    });
}

void join(const LLUUID& party)
{
    LLSD body;
    body["party"] = party;
    call("join", body, [](const LLSD& result)
    {
        if (!result.isMap()) return;
        apply(result);
        s.invites.erase(std::remove_if(s.invites.begin(), s.invites.end(), [](const Invite& i) { return i.party == s.party; }), s.invites.end());
        say("You joined " + s.name + ".");
    });
}

void invite(const LLUUID& friendID)
{
    LLSD body;
    body["avatar"] = friendID;
    body["party"] = s.party;
    const auto party = s.party;
    const auto partyName = s.name;
    call("invite", body, [friendID, party, partyName](const LLSD& result)
    {
        if (!result.isMap()) return;
        apply(result);
        std::string me;
        LLAgentUI::buildFullname(me);
        // The link only works for someone who was invited, and only in Aelo.
        send_improved_im(friendID, me,
            "Join my Aelo Together party \"" + partyName + "\": secondlife:///app/aelo_together/join/" + party.asString() +
            " (opens in the Aelo viewer)", IM_ONLINE, IM_NOTHING_SPECIAL, LLUUID::null);
    });
}

class Link final : public LLCommandHandler
{
public:
    Link() : LLCommandHandler("aelo_together", UNTRUSTED_CLICK_ONLY) {}
    bool handle(const LLSD& tokens, const LLSD&, const std::string&, LLMediaCtrl*) override
    {
        if (tokens.size() != 2 || tokens[0].asString() != "join") return false;
        const LLUUID party(tokens[1].asString());
        if (party.isNull()) return false;
        LLFloaterReg::showInstance("aelo_together");
        acceptInvite(party);
        return true;
    }
} link;
} // namespace

bool inParty() { return s.party.notNull() && s.agent == gAgentID; }

void acceptInvite(const LLUUID& party)
{
    startTicking();
    if (gAgentID != s.agent) reset();
    if (party == s.party) return;
    if (s.party.isNull()) { join(party); return; }
    LLSD args;
    args["PARTY"] = s.name;
    LLNotificationsUtil::add("AeloTogetherSwitch", args, LLSD(), [party](const LLSD& notice, const LLSD& reply)
    {
        if (LLNotificationsUtil::getSelectedOption(notice, reply) == 0) join(party);
        return false;
    });
}
} // namespace AeloTogether

using namespace AeloTogether;

namespace
{
LLColor4 onAccent(const AeloRPDraw::Colors& c) { return c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f); }

// Splits text into lines that fit the width.
std::vector<std::string> wrap(const std::string& text, S32 width, bool bold)
{
    std::vector<std::string> lines;
    std::string line, word;
    auto flush = [&](const std::string& next)
    {
        const std::string candidate = line.empty() ? next : line + " " + next;
        if (!line.empty() && AeloRPDraw::textWidth(candidate, bold) > width) { lines.push_back(line); line = next; }
        else line = candidate;
    };
    for (char ch : text)
    {
        if (ch == ' ') { if (!word.empty()) flush(word); word.clear(); }
        else word += ch;
    }
    if (!word.empty()) flush(word);
    if (!line.empty()) lines.push_back(line);
    return lines;
}
}

bool LLFloaterAeloTogether::postBuild()
{
    getChild<LLLineEditor>("party_name")->setLabel(std::string("Name your party"));
    getChild<LLLineEditor>("chat_input")->setLabel(std::string("Message your party…"));
    getChild<LLLineEditor>("chat_input")->setCommitCallback([this](LLUICtrl*, const LLSD&) { sendChat(); });
    getChild<LLLineEditor>("friend_search")->setLabel(std::string("Search friends"));
    return true;
}

void LLFloaterAeloTogether::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    startTicking();
    if (gAgentID != s.agent) reset();
    s.nextCheck = 0.;
    if (s.party.notNull()) s.nextBeat = 0.;
}

void LLFloaterAeloTogether::sendChat()
{
    auto* input = getChild<LLLineEditor>("chat_input");
    const std::string text = input->getText();
    if (text.empty() || s.party.isNull()) return;
    input->clear();
    LLSD body;
    body["text"] = text.substr(0, 300);
    mChatScroll = 0;
    act("say", body);
}

void LLFloaterAeloTogether::place(const char* name, const LLRect& box, bool visible)
{
    auto* child = getChild<LLLineEditor>(name);
    child->setVisible(visible);
    if (visible && child->getRect() != box) child->setRect(box);
}

void LLFloaterAeloTogether::button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click, bool enabled)
{
    const auto c = AeloRPDraw::colors();
    const bool over = enabled && box.pointInRect(mMouseX, mMouseY);
    LLColor4 ink = enabled ? c.text : c.muted;
    if (primary)
    {
        const LLColor4 face = enabled ? (over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent) : c.accent % .35f;
        AurexaProfileDraw::rounded(box, 10.f, face, face);
        ink = onAccent(c);
    }
    else
    {
        const LLColor4 edge = c.text % (over ? .3f : .16f);
        AurexaProfileDraw::rounded(box, 10.f, edge, edge);
        LLRect hole = box;
        hole.stretch(-1);
        const LLColor4 inside = over ? AurexaProfileDraw::mix(c.surface, c.text, .06f) : c.surface;
        AurexaProfileDraw::rounded(hole, 9.f, inside, inside);
    }
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), ink, true, box.getWidth() - 12, 1);
    if (enabled && click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloTogether::chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const bool over = box.pointInRect(mMouseX, mMouseY);
    const F32 radius = F32(box.getHeight()) * .5f;
    const LLColor4 edge = on ? c.accent : c.text % (over ? .3f : .16f);
    AurexaProfileDraw::rounded(box, radius, edge, edge);
    LLRect hole = box;
    hole.stretch(-1);
    const LLColor4 inside = on ? AurexaProfileDraw::mix(c.surface, c.accent, .2f) : over ? AurexaProfileDraw::mix(c.surface, c.text, .06f) : c.surface;
    AurexaProfileDraw::rounded(hole, radius - 1.f, inside, inside);
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), on ? c.text : c.muted, on, box.getWidth() - 12, 1);
    if (click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloTogether::card(const LLRect& box)
{
    const auto c = AeloRPDraw::colors();
    const LLColor4 soft = AurexaProfileDraw::mix(c.surface, c.text, .05f);
    AurexaProfileDraw::rounded(box, 14.f, soft, soft);
}

namespace
{
void badge(const LLRect& box, S32 icon, const std::string& title)
{
    const LLColor4 face = kColors[llclamp(icon, 0, 7)];
    AurexaProfileDraw::rounded(box, F32(box.getHeight()) * .3f, face, face);
    const std::string letter = title.empty() ? std::string("A") : title.substr(0, 1);
    AeloRPDraw::text(letter, box.getCenterX(), box.getCenterY(), LLColor4(.08f, .09f, .12f, 1.f), true, box.getWidth(), 1, false);
}
}

void LLFloaterAeloTogether::draw()
{
    clearScrollBars();
    if (isMinimized()) { LLFloater::draw(); return; }
    if (gAgentID != s.agent) reset();
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mMouseX = mx;
    mMouseY = my;
    mHits.clear();

    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face = c.surface, rim = c.rim;
        face.mV[VALPHA] = .99f;
        rim.mV[VALPHA] = 1.f;
        AurexaProfileDraw::rounded(getLocalRect(), 16.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 15.f, face, face);
    }
    if (s.party.isNull()) mInviting = false;
    if (mInviting) drawInvite(W, H);
    else if (s.party.notNull()) drawParty(W, H);
    else drawStart(W, H);

    // A short message (sent, joined, or what went wrong) under everything else.
    if (!s.notice.empty() && now() - s.noticeAt < 6.)
    {
        const S32 width = llmin(W - 48, AeloRPDraw::textWidth(s.notice, false) + 28);
        const LLRect pill(W / 2 - width / 2, 92, W / 2 + width / 2, 62);
        AurexaProfileDraw::rounded(pill, 12.f, c.text, c.text);
        AeloRPDraw::text(s.notice, pill.getCenterX(), pill.getCenterY(), c.surface, false, width - 16, 1);
    }
    LLFloater::draw();
}

void LLFloaterAeloTogether::drawStart(S32 W, S32 H)
{
    const auto c = AeloRPDraw::colors();
    const S32 pad = 20;
    S32 y = H - 48;
    AeloRPDraw::text("AELO TOGETHER", pad, y, c.muted, true, W - 2 * pad);
    AeloRPDraw::text("Start a party", pad, y - 26, c.text, true, W - 2 * pad, 0, false);
    AeloRPDraw::text("Go places and do things with friends, all in one window.", pad, y - 50, c.muted, false, W - 2 * pad);
    y -= 84;
    AeloRPDraw::text("Party name", pad, y, c.muted, true, W - 2 * pad);
    place("party_name", LLRect(pad, y - 14, W - pad, y - 50), true);
    place("chat_input", LLRect(), false);
    place("friend_search", LLRect(), false);
    y -= 76;
    AeloRPDraw::text("Pick a colour", pad, y, c.muted, true, W - 2 * pad);
    const S32 size = 38, gap = (W - 2 * pad - 8 * size) / 7;
    for (S32 i = 0; i < 8; ++i)
    {
        const LLRect box(pad + i * (size + gap), y - 14, pad + i * (size + gap) + size, y - 14 - size);
        if (i == mIcon)
        {
            LLRect ring = box;
            ring.stretch(3);
            AurexaProfileDraw::rounded(ring, 14.f, c.accent, c.accent);
            LLRect gapRing = box;
            gapRing.stretch(1);
            AurexaProfileDraw::rounded(gapRing, 12.f, c.surface, c.surface);
        }
        AurexaProfileDraw::rounded(box, 11.f, kColors[i], kColors[i]);
        mHits.push_back({box, [this, i] { mIcon = i; }});
    }
    y -= 74;
    const std::string typed = getChild<LLLineEditor>("party_name")->getText();
    button(LLRect(pad, y, W - pad, y - 42), "Start a party", true, [this, typed]
    {
        LLSD body;
        body["name"] = typed.empty() ? std::string("My party") : typed.substr(0, 40);
        body["icon"] = mIcon;
        call("create", body, [](const LLSD& result) { if (result.isMap()) { apply(result); say("Party started. Invite your friends."); } });
    });
    y -= 70;
    AeloRPDraw::text("INVITES FOR YOU", pad, y, c.muted, true, W - 2 * pad);
    y -= 14;
    if (s.invites.empty())
    {
        AeloRPDraw::text(s.checked ? "No invites right now. Friends' invites show up here and in your IMs." : "Checking for invites…",
            pad, y - 14, c.muted, false, W - 2 * pad);
        return;
    }
    for (const auto& invite : s.invites)
    {
        if (y - 60 < 100) break;
        const LLRect row(pad, y, W - pad, y - 60);
        card(row);
        badge(LLRect(row.mLeft + 10, row.mTop - 12, row.mLeft + 46, row.mTop - 48), invite.icon, invite.name);
        AeloRPDraw::text(invite.name, row.mLeft + 56, row.mTop - 22, c.text, true, 150);
        AeloRPDraw::text("From " + name(invite.from) + " · " + std::to_string(invite.members) + " in the party", row.mLeft + 56,
            row.mTop - 40, c.muted, false, 150);
        const LLUUID party = invite.party;
        button(LLRect(row.mRight - 140, row.mTop - 14, row.mRight - 78, row.mBottom + 14), "Join", true, [party] { join(party); });
        button(LLRect(row.mRight - 72, row.mTop - 14, row.mRight - 10, row.mBottom + 14), "Not now", false, [party]
        {
            LLSD body;
            body["party"] = party;
            call("decline", body, [](const LLSD& result) { if (result.isMap()) invites(result["invites"]); });
        });
        y -= 68;
    }
}

void LLFloaterAeloTogether::drawParty(S32 W, S32 H)
{
    const auto c = AeloRPDraw::colors();
    const S32 pad = 16;
    const bool leading = s.leader == gAgentID;
    const Member* lead = leader();

    // Header: colour badge, name, who leads; Invite and Leave.
    S32 top = H - 36;
    badge(LLRect(pad, top, pad + 44, top - 44), s.icon, s.name);
    AeloRPDraw::text(s.name, pad + 56, top - 14, c.text, true, W - 220, 0, false);
    const std::string who = std::to_string(s.members.size()) + (s.members.size() == 1 ? " in the party" : " in the party") +
        (lead ? " · " + (lead->id == gAgentID ? std::string("you lead") : name(lead->id) + " leads") : std::string());
    AeloRPDraw::text(who, pad + 56, top - 34, c.muted, false, W - 220);
    button(LLRect(W - pad - 136, top - 6, W - pad - 72, top - 38), "Invite", false, [this] { mInviting = true; mPicked.clear(); mFriendScroll = 0; });
    button(LLRect(W - pad - 64, top - 6, W - pad, top - 38), "Leave", false, [] { act("leave", LLSD::emptyMap(), "You left the party."); });
    top -= 60;

    // Heads: six to a row, leader ringed, a dot for here or away.
    const S32 cell = (W - 2 * pad) / 6;
    S32 index = 0;
    for (const auto& m : s.members)
    {
        const S32 col = index % 6, row = index / 6;
        if (row > 1) break;
        const S32 cx = pad + col * cell + cell / 2, cy = top - 30 - row * 80;
        const LLRect circle(cx - 24, cy + 24, cx + 24, cy - 24);
        const LLColor4 ringColor = m.id == mSelected ? c.accent : m.leader ? c.warn : c.text % .16f;
        LLRect ring = circle;
        ring.stretch(4);
        AurexaProfileDraw::rounded(ring, 28.f, ringColor, ringColor);
        LLRect gapRing = circle;
        gapRing.stretch(2);
        AurexaProfileDraw::rounded(gapRing, 26.f, c.surface, c.surface);
        AeloAvatarPortrait::draw(m.id, name(m.id), circle);
        const LLRect dot(circle.mRight - 12, circle.mBottom + 12, circle.mRight + 1, circle.mBottom - 1);
        LLRect dotRing = dot;
        dotRing.stretch(2);
        AurexaProfileDraw::rounded(dotRing, 8.f, c.surface, c.surface);
        const LLColor4 status = m.away ? c.warn : c.good;
        AurexaProfileDraw::rounded(dot, 6.5f, status, status);
        AeloRPDraw::text((m.leader ? std::string("★ ") : std::string()) + name(m.id), cx, cy - 38, m.leader ? c.text : c.muted, m.leader, cell - 4, 1);
        const LLUUID id = m.id;
        mHits.push_back({LLRect(cx - cell / 2, cy + 28, cx + cell / 2, cy - 46), [this, id] { mSelected = mSelected == id ? LLUUID::null : id; }});
        ++index;
    }
    top -= index > 6 ? 160 : 82;

    // What you can do with the head you picked.
    const auto picked = std::find_if(s.members.begin(), s.members.end(), [this](const Member& m) { return m.id == mSelected; });
    if (picked != s.members.end())
    {
        const Member m = *picked;
        std::vector<std::pair<std::string, std::function<void()>>> actions;
        if (m.id != gAgentID && m.located)
            actions.push_back({"Go to " + name(m.id), [m] { gAgent.teleportViaLocation(m.position); }});
        actions.push_back({"Profile", [m] { LLAvatarActions::showProfile(m.id); }});
        if (leading && m.id != gAgentID)
        {
            actions.push_back({"Make leader", [m] { LLSD b; b["avatar"] = m.id; act("lead", b); }});
            actions.push_back({"Remove", [this, m] { LLSD b; b["avatar"] = m.id; mSelected.setNull(); act("kick", b); }});
        }
        S32 x = pad;
        for (const auto& action : actions)
        {
            const S32 width = AeloRPDraw::textWidth(action.first, true) + 24;
            if (x + width > W - pad) break;
            button(LLRect(x, top, x + width, top - 30), action.first, false, action.second);
            x += width + 6;
        }
        top -= 40;
    }
    else mSelected.setNull();

    // Follow the leader.
    {
        const LLRect box(pad, top, W - pad, top - 56);
        card(box);
        if (leading || !lead)
        {
            AeloRPDraw::text("You lead the party", box.mLeft + 12, box.mTop - 20, c.text, true, box.getWidth() - 24);
            AeloRPDraw::text("Friends can follow you when you teleport.", box.mLeft + 12, box.mTop - 38, c.muted, false, box.getWidth() - 24);
        }
        else
        {
            const bool apart = lead->region.notNull() && (!gAgent.getRegion() || gAgent.getRegion()->getRegionID() != lead->region);
            AeloRPDraw::text("Follow " + name(lead->id), box.mLeft + 12, box.mTop - 20, c.text, true, box.getWidth() - 200);
            AeloRPDraw::text(lead->place.empty() ? std::string("Finding where they are…") :
                (apart ? "At " : "Here with you at ") + lead->place, box.mLeft + 12, box.mTop - 38, c.muted, false, box.getWidth() - 200);
            chip(LLRect(box.mRight - 104, box.mTop - 14, box.mRight - 10, box.mBottom + 14), s.follow ? "Always: on" : "Always: off",
                s.follow, [] { s.follow = !s.follow; say(s.follow ? "You'll follow the leader when they teleport." : "Auto-follow is off."); });
            if (apart && lead->located)
            {
                const LLVector3d at = lead->position;
                button(LLRect(box.mRight - 190, box.mTop - 14, box.mRight - 112, box.mBottom + 14), "Go there", true, [at] { gAgent.teleportViaLocation(at); });
            }
        }
        top -= 64;
    }

    // Watch together.
    {
        const LLRect box(pad, top, W - pad, top - 56);
        card(box);
        AeloRPDraw::text("Watch together", box.mLeft + 12, box.mTop - 20, c.text, true, box.getWidth() - 200);
        const LLRect right(box.mRight - 90, box.mTop - 14, box.mRight - 10, box.mBottom + 14);
        if (s.activity == "watch" && s.activityHost == gAgentID)
        {
            AeloRPDraw::text("You're hosting. Your party can join your room.", box.mLeft + 12, box.mTop - 38, c.muted, false, box.getWidth() - 200);
            button(right, "Stop", false, [] { LLSD b; b["kind"] = ""; act("activity", b); });
            button(LLRect(right.mLeft - 86, right.mTop, right.mLeft - 6, right.mBottom), "Open", true,
                [] { LLFloaterReg::showInstance("aelo_watch_together"); });
        }
        else if (s.activity == "watch")
        {
            AeloRPDraw::text(name(s.activityHost) + " started a watch room", box.mLeft + 12, box.mTop - 38, c.muted, false, box.getWidth() - 110);
            const LLUUID host = s.activityHost;
            button(right, "Join", true, [host]
            {
                if (auto* watch = LLFloaterReg::getTypedInstance<LLFloaterAeloWatchTogether>("aelo_watch_together")) watch->joinActivity(host);
            });
        }
        else if (leading)
        {
            AeloRPDraw::text("Start a room and your party can join.", box.mLeft + 12, box.mTop - 38, c.muted, false, box.getWidth() - 110);
            button(right, "Start", true, []
            {
                LLSD b;
                b["kind"] = "watch";
                act("activity", b, "Create a room in Watch Together. Your party can join it.");
                LLFloaterReg::showInstance("aelo_watch_together");
            });
        }
        else AeloRPDraw::text("The leader can start a watch room.", box.mLeft + 12, box.mTop - 38, c.muted, false, box.getWidth() - 24);
        top -= 64;
    }

    // Chat fills the rest, with the message box under it.
    mChatArea = LLRect(pad, top, W - pad, 64);
    card(mChatArea);
    drawChat(mChatArea);
    place("party_name", LLRect(), false);
    place("friend_search", LLRect(), false);
    place("chat_input", LLRect(pad, 52, W - pad - 74, 18), true);
    button(LLRect(W - pad - 66, 52, W - pad, 18), "Send", true, [this] { sendChat(); });
}

void LLFloaterAeloTogether::drawChat(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const S32 width = area.getWidth() - 24, lineHeight = 18;
    struct Row { std::string text; bool event; LLUUID who; bool first; };
    std::vector<Row> rows;
    for (const auto& line : s.chat)
    {
        const std::string prefix = line.event ? name(line.who) + " " : name(line.who) + ": ";
        const auto parts = wrap(prefix + line.text, width, false);
        for (size_t i = 0; i < parts.size(); ++i) rows.push_back({parts[i], line.event, line.who, i == 0});
    }
    if (rows.empty())
    {
        AeloRPDraw::text("Say hi to your party.", area.getCenterX(), area.getCenterY(), c.muted, false, width, 1);
        return;
    }
    const S32 visible = llmax(1, (area.getHeight() - 16) / lineHeight);
    mChatScroll = llclamp(mChatScroll, 0, llmax(0, S32(rows.size()) - visible));
    scrollBar(area, area.mRight - 6, S32(rows.size()) - visible, mChatScroll, c.text, nullptr, lineHeight, true);
    const S32 last = S32(rows.size()) - 1 - mChatScroll;
    S32 y = area.mBottom + 8 + lineHeight / 2;
    for (S32 i = last; i >= 0 && y < area.mTop - 8; --i, y += lineHeight)
    {
        const auto& row = rows[size_t(i)];
        if (row.event) { AeloRPDraw::text(row.text, area.mLeft + 12, y, c.muted, false, width); continue; }
        const std::string speaker = name(row.who) + ":";
        if (row.first && row.text.rfind(speaker, 0) == 0)
        {
            AeloRPDraw::text(speaker, area.mLeft + 12, y, c.accent, true, width);
            const S32 used = AeloRPDraw::textWidth(speaker + " ", true);
            AeloRPDraw::text(row.text.substr(speaker.size() + 1 <= row.text.size() ? speaker.size() + 1 : row.text.size()), area.mLeft + 12 + used, y,
                c.text, false, width - used);
        }
        else AeloRPDraw::text(row.text, area.mLeft + 12, y, c.text, false, width);
    }
}

void LLFloaterAeloTogether::drawInvite(S32 W, S32 H)
{
    const auto c = AeloRPDraw::colors();
    const S32 pad = 16;
    S32 top = H - 36;
    AeloRPDraw::text("Invite friends", pad, top - 12, c.text, true, W - 120, 0, false);
    AeloRPDraw::text("Online friends get an IM with a Join link.", pad, top - 32, c.muted, false, W - 120);
    button(LLRect(W - pad - 70, top - 4, W - pad, top - 36), "Back", false, [this] { mInviting = false; });
    top -= 52;
    place("party_name", LLRect(), false);
    place("chat_input", LLRect(), false);
    place("friend_search", LLRect(pad, top, W - pad, top - 34), true);
    top -= 44;

    LLCollectOnlineBuddies online;
    LLAvatarTracker::instance().applyFunctor(online);
    std::string search = getChild<LLLineEditor>("friend_search")->getText();
    LLStringUtil::toLower(search);
    std::vector<std::pair<std::string, LLUUID>> friends;
    for (const auto& entry : online.mOnline)
    {
        const LLUUID id = entry.first;
        const std::string& fullName = entry.second;
        if (std::find_if(s.members.begin(), s.members.end(), [id](const Member& m) { return m.id == id; }) != s.members.end()) continue;
        std::string shown = name(id) == "Resident" ? fullName : name(id), lower = shown + " " + fullName;
        LLStringUtil::toLower(lower);
        if (search.empty() || lower.find(search) != std::string::npos) friends.push_back({shown, id});
    }
    mFriendArea = LLRect(pad, top, W - pad, 70);
    if (friends.empty())
        AeloRPDraw::text(search.empty() ? "None of your friends are online right now." : "No online friend matches that.",
            W / 2, top - 30, c.muted, false, W - 2 * pad, 1);
    const S32 rowHeight = 44, visible = llmax(1, mFriendArea.getHeight() / rowHeight);
    mFriendScroll = llclamp(mFriendScroll, 0, llmax(0, S32(friends.size()) - visible));
    scrollBar(mFriendArea, mFriendArea.mRight - 6, S32(friends.size()) - visible, mFriendScroll, c.text, nullptr, rowHeight);
    S32 y = top;
    for (S32 i = mFriendScroll; i < S32(friends.size()) && y - rowHeight >= mFriendArea.mBottom; ++i, y -= rowHeight)
    {
        const std::string shown = friends[size_t(i)].first;
        const LLUUID id = friends[size_t(i)].second;
        const bool picked = std::find(mPicked.begin(), mPicked.end(), id) != mPicked.end();
        const bool waiting = std::find(s.invited.begin(), s.invited.end(), id) != s.invited.end();
        const LLRect row(pad, y, W - pad, y - rowHeight + 4);
        if (picked || row.pointInRect(mMouseX, mMouseY)) card(row);
        AeloAvatarPortrait::draw(id, shown, LLRect(row.mLeft + 8, row.getCenterY() + 15, row.mLeft + 38, row.getCenterY() - 15));
        AeloRPDraw::text(shown, row.mLeft + 48, row.getCenterY(), c.text, picked, row.getWidth() - 140);
        if (waiting) AeloRPDraw::text("Invited", row.mRight - 40, row.getCenterY(), c.muted, false, 80, 2);
        const LLRect box(row.mRight - 30, row.getCenterY() + 9, row.mRight - 12, row.getCenterY() - 9);
        const LLColor4 edge = picked ? c.accent : c.text % .3f;
        AurexaProfileDraw::rounded(box, 5.f, edge, edge);
        if (!picked)
        {
            LLRect hole = box;
            hole.stretch(-2);
            AurexaProfileDraw::rounded(hole, 3.f, c.surface, c.surface);
        }
        mHits.push_back({row, [this, id]
        {
            const auto found = std::find(mPicked.begin(), mPicked.end(), id);
            if (found != mPicked.end()) mPicked.erase(found);
            else if (mPicked.size() < 11) mPicked.push_back(id);
        }});
    }
    const std::string label = mPicked.empty() ? std::string("Pick friends to invite") :
        "Send " + std::to_string(mPicked.size()) + (mPicked.size() == 1 ? " invite" : " invites");
    button(LLRect(pad, 58, W - pad, 16), label, true, [this]
    {
        for (const auto& id : mPicked) invite(id);
        say(mPicked.size() == 1 ? "Invite sent." : "Invites sent.");
        mPicked.clear();
        mInviting = false;
    }, !mPicked.empty());
}

bool LLFloaterAeloTogether::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            click();
            return true;
        }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloTogether::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (!mInviting && s.party.notNull() && mChatArea.pointInRect(x, y)) { mChatScroll -= clicks * 3; return true; }
    if (mInviting && mFriendArea.pointInRect(x, y)) { mFriendScroll += clicks; return true; }
    return LLFloater::handleScrollWheel(x, y, clicks);
}
