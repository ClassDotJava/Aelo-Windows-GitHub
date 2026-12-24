/** People and chats in one window: the list and the card. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraelopeople.h"
#include "llaeloavatarportrait.h"
#include "llaeloprofilesave.h"
#include "llaeloinventorylist.h" // search words
#include "llaeloinventoryflow.h"
#include "llaelofriendsonly.h"
#include "llaelolinktext.h"
#include "llaelomotion.h"
#include "llagent.h"
#include "llagentdata.h"
#include "llaurexaconversation.h"
#include "llaelostandardtheme.h"
#include "llaurexaprofiledraw.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llcallingcard.h"
#include "llclipboard.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "llfloateraurexarp.h" // AeloRPDraw: theme colours and drawing
#include "llfloaterimcontainer.h"
#include "llfloaterimnearbychat.h"
#include "llfloaterreg.h"
#include "llfloaterreporter.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llgroupactions.h"
#include "llhttpconstants.h"
#include "llimview.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llaelomotionshare.h"
#include "llmenugl.h"
#include "llmutelist.h"
#include "llnotifications.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llsdutil.h"
#include "llspeakers.h"
#include "llstring.h"
#include "lltexteditor.h"
#include "lltooltip.h"
#include "lluri.h"
#include "llviewercontrol.h"
#include "llviewermenu.h" // is_agent_mappable
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llvoiceclient.h"
#include "llwindow.h"
#include "llworld.h"
#include <algorithm>
#include <set>

namespace
{
constexpr S32 rowHeight = 52, sectionHeight = 28, requestHeight = 92, margin = 12;
constexpr const char* plusIcon = "path:12,5 12,19|5,12 19,12";
constexpr const char* blockedIcon = "path:c12,12,8.5|6,6 18,18";
constexpr const char* objectIcon = "path:12,3 21,8 21,16 12,21 3,16 3,8 12,3|3,8 12,13 21,8|12,13 12,21";
constexpr const char* peopleIcon = "path:c8.5,8.5,3.2|2.5,19 4.5,14.8 8.5,13.5 12.5,14.8 14.5,19|c16.5,9.5,2.6|16.5,14 19.7,15.2 21.5,18.6";
constexpr const char* lookIcon = "path:c10.5,10.5,6|15,15 20,20";

enum Look { Plain, Raised, Accent };

LLColor4 tileColor(const LLUUID& id)
{
    static const LLColor4 palette[] = {
        LLColor4(.616f, .722f, .839f, 1.f), LLColor4(.941f, .718f, .769f, 1.f), LLColor4(.725f, .847f, .690f, 1.f),
        LLColor4(.925f, .816f, .541f, 1.f), LLColor4(.780f, .714f, .933f, 1.f), LLColor4(.659f, .863f, .839f, 1.f)};
    return palette[id.mData[0] % 6];
}

std::string initial(const std::string& name)
{
    if (name.empty()) return "?";
    size_t length = 1;
    if ((unsigned char)name[0] >= 0x80)
        while (length < name.size() && ((unsigned char)name[length] & 0xC0) == 0x80) ++length;
    auto out = name.substr(0, length);
    LLStringUtil::toUpper(out);
    return out;
}

std::string lower(const std::string& text) { return utf8str_tolower(text); }

std::string personName(const LLUUID& id)
{
    LLAvatarName name;
    return LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : std::string("Loading\xE2\x80\xA6");
}

// Everything a person can be found by: "Ava", "ava.thorne" and "Ava Thorne".
std::string searchable(const LLUUID& id, const std::string& name)
{
    std::string text = name;
    LLAvatarName av;
    if (id.notNull() && LLAvatarNameCache::get(id, &av))
        text += " " + av.getUserName() + " " + av.getAccountName() + " " + av.getLegacyName();
    return lower(text);
}

bool matches(const std::string& low, const std::vector<std::string>& words)
{
    return AeloInventoryList::matched(low, words) == (1u << words.size()) - 1u;
}

// Others in this region and the next, nearest first.
std::vector<std::pair<F64, LLUUID>> around(F32 range)
{
    uuid_vec_t ids;
    std::vector<LLVector3d> positions;
    LLWorld::getInstance()->getAvatars(&ids, &positions, gAgent.getPositionGlobal(), range);
    std::vector<std::pair<F64, LLUUID>> others;
    for (size_t i = 0; i < ids.size() && i < positions.size(); ++i)
        if (ids[i] != gAgentID) others.emplace_back((positions[i] - gAgent.getPositionGlobal()).length(), ids[i]);
    std::sort(others.begin(), others.end());
    return others;
}

std::string metres(F64 distance) { return std::to_string(S32(distance + .5)) + " m away"; }
std::string countOf(size_t count, const char* one, const char* many) { return std::to_string(count) + " " + (count == 1 ? one : many); }

void groupTile(const LLUUID& id, const std::string& name, const LLRect& box, F32 radius)
{
    LLGroupData data;
    LLViewerFetchedTexture* picture = nullptr;
    if (gAgent.getGroupData(id, data) && data.mInsigniaID.notNull())
        picture = LLViewerTextureManager::getFetchedTexture(data.mInsigniaID, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
    if (picture) picture->addTextureStats(F32(box.getWidth() * box.getWidth() * 4));
    if (picture && picture->hasGLTexture()) AeloRPDraw::rounded(box, radius, LLColor4::white, LLColor4::white, picture);
    else
    {
        AeloRPDraw::rounded(box, radius, tileColor(id), tileColor(id));
        AeloRPDraw::text(initial(name), box.getCenterX(), box.getCenterY(), LLColor4(.08f, .09f, .11f, 1.f), true, box.getWidth(), 1, false);
    }
}

LLFloaterIMContainer* window() { return LLFloaterIMContainer::findInstance(); }
}

// ---------------------------------------------------------------- the list

LLPanelAeloPeople* LLPanelAeloPeople::create()
{
    auto* panel = new LLPanelAeloPeople;
    if (panel->buildFromFile("panel_aelo_people.xml")) return panel;
    delete panel;
    return nullptr;
}

bool LLPanelAeloPeople::postBuild()
{
    auto* find = getChild<LLLineEditor>("find");
    find->setLabel(LLStringExplicit("Search"));
    find->setCommitOnFocusLost(false);
    find->setKeystrokeCallback([](LLLineEditor*, void* data)
    {
        auto* self = static_cast<LLPanelAeloPeople*>(data);
        self->mScrollTarget = 0.f;
        self->mCursor = -1;
        self->mNextRebuild = 0.;
    }, this);
    find->setCommitCallback([this](LLUICtrl*, const LLSD&)
    {
        rebuild();
        const S32 at = mCursor >= 0 ? mCursor : 0;
        if (typed().empty() || at >= S32(mRows.size())) return;
        const Row row = mRows[size_t(at)];
        open(row);
    });
    return true;
}

std::string LLPanelAeloPeople::typed() const
{
    std::string text = getChild<LLLineEditor>("find")->getText();
    LLStringUtil::trim(text);
    return text;
}

void LLPanelAeloPeople::showTab(const std::string& tab)
{
    if (tab == "blocked" && mTab != "blocked") mBeforeBlocks = mTab;
    mTab = tab == "friends" || tab == "groups" || tab == "nearby" || tab == "blocked" ? tab : "all";
    mBlockFilter = BlockFilter::All;
    mBlockStatusUntil = 0.;
    mScrollTarget = 0.f;
    mScroll.snap(0.f);
    mCursor = -1;
    mNextRebuild = 0.;
    auto* find = getChild<LLLineEditor>("find");
    find->setLabel(LLStringExplicit(mTab == "blocked" ? "Find blocked" : "Search"));
    find->setToolTip(LLStringExplicit(mTab == "blocked" ? "Search blocked people, objects and groups" :
        "Names of people, groups and chats. Enter opens the first one."));
    if (!find->getText().empty()) find->setText(std::string());
}

bool LLPanelAeloPeople::pinned(const LLUUID& session)
{
    if (session.isNull() || !gSavedPerAccountSettings.controlExists("AeloPinnedChats")) return false;
    static LLCachedControl<LLSD> saved(gSavedPerAccountSettings, "AeloPinnedChats", LLSD::emptyArray());
    const LLSD& list = saved();
    if (!list.isArray()) return false;
    const std::string key = session.asString();
    for (LLSD::array_const_iterator it = list.beginArray(); it != list.endArray(); ++it)
        if (it->asString() == key) return true;
    return false;
}

void LLPanelAeloPeople::setPinned(const LLUUID& session, bool on)
{
    if (session.isNull() || !gSavedPerAccountSettings.controlExists("AeloPinnedChats")) return;
    const LLSD old = gSavedPerAccountSettings.getLLSD("AeloPinnedChats");
    LLSD list = LLSD::emptyArray();
    const std::string key = session.asString();
    if (old.isArray())
        for (LLSD::array_const_iterator it = old.beginArray(); it != old.endArray(); ++it)
            if (it->asString() != key) list.append(*it);
    if (on && list.size() < 30) list.append(key);
    gSavedPerAccountSettings.setLLSD("AeloPinnedChats", list);
}

void LLPanelAeloPeople::rebuild()
{
    mNextRebuild = LLFrameTimer::getElapsedSeconds() + .6;
    mRows.clear();
    mRequests.clear();
    mQuery = lower(typed());
    const auto words = AeloInventoryList::words(mQuery);
    const bool all = mTab == "all" || !words.empty(); // a search looks everywhere
    auto& tracker = LLAvatarTracker::instance();

    if (mTab == "blocked")
    {
        for (const auto& mute : LLMuteList::getInstance()->getMutes())
        {
            const bool object = mute.mType == LLMute::OBJECT || mute.mType == LLMute::BY_NAME;
            if ((mBlockFilter == BlockFilter::People && mute.mType != LLMute::AGENT) ||
                (mBlockFilter == BlockFilter::Objects && !object) ||
                (mBlockFilter == BlockFilter::Groups && mute.mType != LLMute::GROUP)) continue;
            Row row;
            row.kind = Kind::Blocked;
            row.section = "Block list";
            row.id = mute.mID;
            row.name = mute.mName;
            if (row.name.empty()) row.name = mute.mType == LLMute::AGENT ? personName(mute.mID) : mute.mID.asString();
            row.muteName = mute.mName;
            row.muteType = S32(mute.mType);
            row.detail = mute.mType == LLMute::OBJECT ? "Object" : mute.mType == LLMute::GROUP ? "Group" :
                mute.mType == LLMute::BY_NAME ? "Object by name" : "Person";
            if (words.empty() || matches(lower(row.name + " " + row.detail), words))
                mRows.push_back(std::move(row));
        }
        std::sort(mRows.begin(), mRows.end(), [](const Row& a, const Row& b) { return LLStringUtil::compareInsensitive(a.name, b.name) < 0; });
        return;
    }

    if (auto channel = LLNotifications::instance().getChannel("Visible"))
        channel->forEachNotification([&](LLNotificationPtr notice)
        {
            if (!notice || notice->isRespondedTo() || notice->isCancelled()) return;
            if (notice->getName() != "OfferFriendship" && notice->getName() != "OfferFriendshipNoMessage") return;
            const LLUUID person = notice->getPayload()["from_id"].asUUID();
            if (mRequests.size() < 3) mRequests.push_back({notice->id(), person, person.notNull() ? personName(person) : std::string("Someone")});
        });

    const auto people = around(all || mTab == "nearby" ? 4096.f : 20.f);
    const size_t hearing = size_t(std::count_if(people.begin(), people.end(), [](const auto& one) { return one.first <= 20.; }));

    // The chat around you.
    if (all || mTab == "nearby")
    {
        Row row;
        row.kind = Kind::Nearby;
        row.section = "Here";
        row.name = "Nearby chat";
        row.detail = hearing == 0 ? "Nobody in chat range" : countOf(hearing, "person here", "people here");
        if (const auto* chat = LLFloaterReg::findTypedInstance<LLFloaterIMNearbyChat>("nearby_chat"); chat && !chat->getMessageArchive().empty())
        {
            const auto& last = chat->getMessageArchive().back();
            if (!last.mText.empty()) row.detail = last.mFromName + ": " + AeloLinkText::readable(last.mText);
        }
        if (matches("nearby chat here", words)) mRows.push_back(std::move(row));
    }

    // Your chats: pinned, then unread, then the latest.
    std::set<LLUUID> chatting;
    if (auto* container = window())
    {
        std::vector<std::pair<F64, Row>> chats;
        for (const auto& [id, item] : container->aeloConversations())
        {
            if (!item || id.isNull() || item->getType() == LLConversationItem::CONV_SESSION_NEARBY) continue;
            Row row;
            row.kind = Kind::Chat;
            row.id = id;
            row.group = item->getType() == LLConversationItem::CONV_SESSION_GROUP;
            row.name = item->getDisplayName();
            F64 at = 0.;
            item->getTime(at);
            if (const auto* session = LLIMModel::instanceExists() ? LLIMModel::getInstance()->findIMSession(id) : nullptr)
            {
                row.unread = LLIMModel::getInstance()->getNumUnread(id);
                if (session->isP2PSessionType()) row.avatar = session->mOtherParticipantID;
                if (!session->mMsgs.empty())
                {
                    const auto& message = session->mMsgs.front();
                    row.detail = AeloLinkText::readable(message["message"].asString());
                    if (row.avatar.isNull() && !message["from"].asString().empty()) row.detail = message["from"].asString() + ": " + row.detail;
                    row.when = message["time"].asString();
                    if (const auto space = row.when.rfind(' '); space != std::string::npos) row.when = row.when.substr(space + 1);
                }
            }
            chatting.insert(id);
            if (row.avatar.notNull()) chatting.insert(row.avatar);
            row.online = row.avatar.notNull() && tracker.isBuddyOnline(row.avatar);
            const bool isPinned = pinned(id);
            row.section = isPinned ? "Pinned" : "Recent";
            const bool wanted = all || (mTab == "friends" && row.avatar.notNull()) || (mTab == "groups" && row.group) ||
                (mTab == "nearby" && std::any_of(people.begin(), people.end(), [&](const auto& one) { return one.second == row.avatar; }));
            if (!wanted || !matches(row.avatar.notNull() ? searchable(row.avatar, row.name) : lower(row.name), words)) continue;
            const F64 order = (isPinned ? 2e12 : 0.) + (row.unread > 0 ? 1e12 : 0.) + at;
            chats.emplace_back(order, std::move(row));
        }
        std::stable_sort(chats.begin(), chats.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        for (auto& chat : chats) mRows.push_back(std::move(chat.second));
    }

    if (mTab == "nearby" && words.empty())
        for (const auto& [distance, id] : people)
        {
            if (chatting.count(id)) continue;
            Row row;
            row.id = row.avatar = id;
            row.section = distance <= 20. ? "In chat range" : "Further away";
            row.name = personName(id);
            row.detail = (LLAvatarActions::isFriend(id) ? "Friend, " : "") + metres(distance);
            mRows.push_back(std::move(row));
        }

    // Friends, online first. All shows only who is online until you search.
    if (all || mTab == "friends")
    {
        LLAvatarTracker::buddy_map_t buddies;
        tracker.copyBuddyList(buddies);
        std::vector<Row> friends;
        for (const auto& [id, relation] : buddies)
        {
            const bool online = relation && relation->isOnline();
            if (chatting.count(id) || (!online && mTab == "all" && words.empty())) continue;
            Row row;
            row.id = row.avatar = id;
            row.online = online;
            row.name = personName(id);
            if (!matches(searchable(id, row.name), words)) continue;
            row.section = online ? "Friends online" : "Friends offline";
            row.detail = online ? "Online" : "Offline";
            if (online)
                for (const auto& one : people) if (one.second == id) { row.detail = metres(one.first); break; }
            friends.push_back(std::move(row));
        }
        std::sort(friends.begin(), friends.end(), [](const Row& a, const Row& b)
        {
            return a.online != b.online ? a.online : LLStringUtil::compareInsensitive(a.name, b.name) < 0;
        });
        for (auto& row : friends) mRows.push_back(std::move(row));
    }

    if (mTab == "groups" || !words.empty())
    {
        std::vector<Row> groups;
        for (const auto& group : gAgent.mGroups)
        {
            if (chatting.count(group.mID) || !matches(lower(group.mName), words)) continue;
            Row row;
            row.kind = Kind::Group;
            row.group = true;
            row.id = group.mID;
            row.section = "Your groups";
            row.name = group.mName;
            row.detail = gAgent.getGroupID() == group.mID ? "Wearing this tag" : "Open the group chat";
            groups.push_back(std::move(row));
        }
        std::sort(groups.begin(), groups.end(), [](const Row& a, const Row& b) { return LLStringUtil::compareInsensitive(a.name, b.name) < 0; });
        for (auto& row : groups) mRows.push_back(std::move(row));
    }

    if (!words.empty())
    {
        for (const auto& [distance, id] : people)
        {
            if (chatting.count(id) || LLAvatarActions::isFriend(id)) continue;
            Row row;
            row.id = row.avatar = id;
            row.name = personName(id);
            if (!matches(searchable(id, row.name), words)) continue;
            row.section = "Nearby";
            row.detail = metres(distance);
            mRows.push_back(std::move(row));
        }
        if (mQuery.size() >= 3)
        {
            Row row;
            row.kind = Kind::Everyone;
            row.section = "Everyone in Second Life";
            row.name = mSearching ? std::string("Searching\xE2\x80\xA6") : "Search everyone for \xE2\x80\x9C" + typed() + "\xE2\x80\x9D";
            row.detail = mFoundFor == mQuery && !mFoundStatus.empty() ? mFoundStatus : std::string("People you haven't met yet");
            mRows.push_back(std::move(row));
            if (mFoundFor == mQuery) mRows.insert(mRows.end(), mFound.begin(), mFound.end());
        }
    }
}

void LLPanelAeloPeople::searchEveryone(const std::string& text)
{
    if (mSearching || lower(text).size() < 3) return;
    auto* region = gAgent.getRegion();
    std::string url = region ? region->getCapability("AvatarPickerSearch") : std::string();
    mFoundFor = lower(text);
    mFound.clear();
    mNextRebuild = 0.;
    if (url.empty())
    {
        mFoundStatus = "This region can't search for people. Try again somewhere else.";
        return;
    }
    if (url.back() != '/') url += "/";
    std::string names = text;
    std::replace(names.begin(), names.end(), '.', ' '); // usernames search like "first last"
    url += "?page_size=50&names=" + LLURI::escape(names);
    const auto handle = getHandle();
    const U64 token = ++mSearchToken;
    mSearching = true;
    mFoundStatus.clear();
    LLCoros::instance().launch("AeloPeopleSearch", [handle, url, token]()
    {
        auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloPeopleSearch", LLCore::HttpRequest::DEFAULT_POLICY_ID);
        auto request = std::make_shared<LLCore::HttpRequest>();
        auto options = std::make_shared<LLCore::HttpOptions>();
        options->setTimeout(30);
        const LLSD result = adapter->getAndSuspend(request, url, options);
        auto* self = dynamic_cast<LLPanelAeloPeople*>(handle.get());
        if (!self || self->mSearchToken != token) return;
        self->mSearching = false;
        self->mNextRebuild = 0.;
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        if (!status && !(status == LLCore::HttpStatus(HTTP_BAD_REQUEST)))
        {
            self->mFoundStatus = "The search didn't go through. Try again in a moment.";
            return;
        }
        for (const auto& agent : llsd::inArray(result["agents"]))
        {
            const auto id = agent["id"].asUUID();
            if (id.isNull() || id == gAgentID || LLAvatarActions::isFriend(id)) continue;
            Row row;
            row.id = row.avatar = id;
            row.section = "Everyone in Second Life";
            row.name = agent["display_name"].asString();
            if (row.name.empty()) row.name = agent["legacy_first_name"].asString() + " " + agent["legacy_last_name"].asString();
            row.detail = agent["username"].asString();
            self->mFound.push_back(std::move(row));
        }
        self->mFoundStatus = self->mFound.empty() ? std::string("Nobody new by that name. Check the spelling.") : countOf(self->mFound.size(), "person found", "people found");
    });
}

void LLPanelAeloPeople::open(const Row& row)
{
    auto* container = window();
    switch (row.kind)
    {
        case Kind::Nearby:
            if (auto* nearby = LLFloaterReg::findTypedInstance<LLFloaterIMNearbyChat>("nearby_chat"); nearby && !nearby->getHost() && !nearby->getVisible())
                nearby->backToChats();
            [[fallthrough]];
        case Kind::Chat:
            if (container) container->selectConversationPair(row.id, true, true);
            break;
        case Kind::Person: LLAvatarActions::startIM(row.id); break;
        case Kind::Group: LLGroupActions::startIM(row.id); break;
        case Kind::Everyone: searchEveryone(typed()); return;
        case Kind::Blocked: if (row.muteType == LLMute::AGENT) LLAvatarActions::showProfile(row.id); return;
    }
    if (container) container->showAeloList(false); // on a slim window the chat takes over
}

void LLPanelAeloPeople::answer(const LLUUID& notice, const char* button)
{
    if (const auto found = LLNotifications::instance().find(notice); found && !found->isRespondedTo())
    {
        LLSD response = found->getResponseTemplate();
        response[button] = true;
        found->respond(response);
    }
    mNextRebuild = 0.;
}

void LLPanelAeloPeople::unblock(const Row& row)
{
    if (row.kind != Kind::Blocked || mTab != "blocked") return;
    auto* list = LLMuteList::getInstance();
    // Use the current stored entry. Constructing an LLMute from a visible
    // object can change its ID to its parent. Legacy name blocks all have
    // a null ID and must match the original, case-sensitive name.
    const auto same = [&row](const LLMute& mute)
    {
        if (mute.mID != row.id || S32(mute.mType) != row.muteType) return false;
        return row.id.notNull() || (mute.mType == LLMute::BY_NAME && mute.mName == row.muteName);
    };
    const auto entries = list->getMutes();
    const auto current = std::find_if(entries.begin(), entries.end(), same);
    if (current == entries.end()) mBlockStatus = "Already removed from the block list.";
    else if (!gAgent.getRegion()) mBlockStatus = "Reconnect to unblock this entry.";
    else
    {
        // No flags removes all restrictions on just this entry. The viewer's
        // remove() can return false after a successful removal, so verify it.
        list->remove(*current);
        const auto after = list->getMutes();
        mBlockStatus = std::none_of(after.begin(), after.end(), same) ?
            "Unblocked " + row.name : "Still blocked. Try again.";
    }
    mBlockStatusUntil = LLFrameTimer::getElapsedSeconds() + 4.;
    mCursor = mHovered = -1;
    mNextRebuild = 0.;
}

void LLPanelAeloPeople::popup(const std::vector<std::pair<std::string, std::function<void()>>>& items, S32 x, S32 y)
{
    if (!LLMenuGL::sMenuContainer) return;
    auto* menu = dynamic_cast<LLContextMenu*>(mMenu.get());
    if (!menu)
    {
        LLContextMenu::Params params;
        params.name("aelo_people_menu");
        menu = LLUICtrlFactory::create<LLContextMenu>(params);
        LLMenuGL::sMenuContainer->addChild(menu);
        mMenu = menu->getHandle();
    }
    menu->deleteAllChildren();
    for (const auto& [label, go] : items)
    {
        LLMenuItemCallGL::Params params;
        params.name(label);
        params.label(label);
        auto* entry = LLUICtrlFactory::create<LLMenuItemCallGL>(params);
        entry->setCommitCallback([owner = getHandle(), run = go](LLUICtrl*, const LLSD&) { if (owner.get()) run(); });
        menu->addChild(entry);
    }
    // A context menu only becomes visible through its own show(); showPopup then puts it in place.
    menu->show(x, y, this);
    LLMenuGL::showPopup(this, menu, x, y);
}

void LLPanelAeloPeople::newMenu(S32 x, S32 y)
{
    popup({{"Jump to a chat", [] { LLFloaterReg::showInstance("aelo_chat_switcher"); }},
        {"Chat with several people", [] { AurexaConversation::pickConversation(false); }},
        {"Offer a teleport to several people", [] { AurexaConversation::pickConversation(true); }},
        {"Find groups", [] { LLGroupActions::search(); }},
        {"Make a group", [] { LLGroupActions::createGroup(); }},
        {"Favorite people and name colours", [] { LLFloaterReg::showInstance("aurexa_people"); }},
        {"Blocked people and objects", [this] { showTab("blocked"); }}}, x, y);
}

void LLPanelAeloPeople::rowMenu(const Row& row, S32 x, S32 y)
{
    std::vector<std::pair<std::string, std::function<void()>>> items;
    const auto add = [&items](const std::string& label, std::function<void()> go) { items.emplace_back(label, std::move(go)); };
    const LLUUID id = row.id, person = row.avatar;
    const std::string name = row.name;
    if (row.kind == Kind::Blocked)
    {
        add("Unblock", [this, row] { unblock(row); });
        if (row.muteType == LLMute::AGENT) add("Full profile", [id] { LLAvatarActions::showProfile(id); });
    }
    else if (person.notNull())
    {
        add("Message", [this, row] { open(row); });
        add("Full profile", [person] { LLAvatarActions::showProfile(person); });
        if (LLAvatarActions::canCall()) add("Call", [person] { LLAvatarActions::startCall(person); });
        add("Invite here", [person] { LLAvatarActions::offerTeleport(person); });
        add("Ask to join them", [person] { LLAvatarActions::teleportRequest(person); });
        add("Give something", [person, name] { LLFloaterAeloInventoryFlow::giveTo(person, name); });
        add("Pay", [person] { LLAvatarActions::pay(person); });
        if (is_agent_mappable(person)) add("Show on the map", [person] { LLAvatarActions::showOnMap(person); });
        add("Invite to a group", [person] { LLAvatarActions::inviteToGroup(person); });
        add("Copy their key", [person] { const LLWString key = utf8str_to_wstring(person.asString()); LLClipboard::instance().copyToClipboard(key, 0, S32(key.size())); });
        if (LLAvatarActions::isFriend(person)) add("Remove friend", [person] { LLAvatarActions::removeFriendDialog(person); });
        else add("Add friend", [person, name] { LLAvatarActions::requestFriendshipDialog(person, name); });
        const bool still = AeloMotionShare::hidden(person);
        add(still ? "Show their Aelo motion" : "Turn off their Aelo motion", [person, still] { AeloMotionShare::hide(person, !still); });
        add(LLAvatarActions::isBlocked(person) ? "Unblock" : "Block", [person] { LLAvatarActions::toggleBlock(person); });
    }
    else if (row.group)
    {
        add("Open chat", [this, row] { open(row); });
        add("Group page", [id] { LLGroupActions::show(id); });
        if (gAgent.getGroupID() == id) add("Take off this tag", [] { LLGroupActions::activate(LLUUID::null); });
        else add("Wear this tag", [id] { LLGroupActions::activate(id); });
        add("Leave group", [id] { LLGroupActions::leave(id); });
    }
    if (row.kind == Kind::Chat)
    {
        const bool on = pinned(id);
        add(on ? "Unpin" : "Pin to the top", [this, id, on] { setPinned(id, !on); mNextRebuild = 0.; });
        add("Close chat", [id] { if (gIMMgr) gIMMgr->leaveSession(id); });
    }
    if (!items.empty()) popup(items, x, y);
}

void LLPanelAeloPeople::drawRow(const Row& row, const LLRect& box, bool chosen, bool over)
{
    const auto c = AeloRPDraw::colors();
    if (over && !chosen) AeloRPDraw::rounded(box, 9.f, c.hover, c.hover);
    const S32 y = box.getCenterY();
    const LLRect picture(box.mLeft + 10, y + 19, box.mLeft + 48, y - 19);
    const LLColor4 ground = chosen ? c.soft : over ? c.hover : c.side;
    if (row.kind == Kind::Nearby || row.kind == Kind::Everyone)
    {
        const LLColor4 tile = AurexaProfileDraw::mix(ground, c.accent, .24f);
        AeloRPDraw::rounded(picture, 11.f, tile, tile);
        LLRect mark(picture);
        mark.stretch(-9);
        AeloRPDraw::icon(row.kind == Kind::Nearby ? peopleIcon : lookIcon, mark, c.accent, 2.f);
    }
    else if (row.avatar.notNull() || (row.kind == Kind::Blocked && row.muteType == LLMute::AGENT))
        AeloAvatarPortrait::draw(row.avatar.notNull() ? row.avatar : row.id, row.name, picture);
    else if (row.kind == Kind::Blocked && row.muteType != LLMute::GROUP)
    {
        AeloRPDraw::rounded(picture, 10.f, c.raised, c.raised);
        LLRect mark(picture);
        mark.stretch(-8);
        AeloRPDraw::icon(objectIcon, mark, c.text, 1.8f);
    }
    else groupTile(row.id, row.name, picture, 11.f);
    if (row.online)
    {
        LLRect dot(picture.mRight - 11, picture.mBottom + 12, picture.mRight + 2, picture.mBottom - 1);
        AurexaProfileDraw::ellipse(dot, ground);
        dot.stretch(-2);
        AurexaProfileDraw::ellipse(dot, c.bar);
    }
    S32 right = box.mRight - 10;
    const S32 left = picture.mRight + 12;
    if (row.unread > 0)
    {
        const std::string count = row.unread > 99 ? std::string("99+") : std::to_string(row.unread);
        const S32 width = llmax(20, AeloRPDraw::textWidth(count, true) + 12);
        const LLRect pill(right - width, y + 10, right, y - 10);
        AeloRPDraw::rounded(pill, 10.f, c.accent, c.accent);
        AeloRPDraw::text(count, pill.getCenterX(), y, c.on, true, width, 1);
        right -= width + 8;
    }
    else if (row.kind == Kind::Blocked)
    {
        const LLRect action(right - 76, y + 16, right, y - 16);
        S32 mx = 0, my = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
        const bool hot = action.pointInRect(mx, my) && mList.pointInRect(mx, my);
        const auto face = hot ? c.accent : c.raised;
        AeloRPDraw::rounded(action, 8.f, face, face);
        AeloRPDraw::text("Unblock", action.getCenterX(), y, hot ? c.on : c.text, true, 70, 1);
        // Drawing is clipped to the scroll area. Hit targets must be too.
        LLRect hit(action);
        hit.intersectWith(mList);
        if (hit.isValid()) mHits.push_back({hit, [this, row] { unblock(row); }, "Unblock " + row.name});
        right = action.mLeft - 8;
    }
    S32 nameRight = right;
    if (!row.when.empty() && row.unread == 0)
    {
        AeloRPDraw::text(row.when, right, y + 9, c.muted, false, 60, 2);
        nameRight -= AeloRPDraw::textWidth(row.when, false) + 8;
    }
    if (row.avatar.notNull()) AeloAvatarPortrait::name(row.avatar, row.name, left, y + 9, nameRight - left, c.text);
    else AeloRPDraw::text(row.name, left, y + 9, row.kind == Kind::Everyone ? c.accent : c.text, true, nameRight - left);
    AeloRPDraw::text(row.detail, left, y - 9, row.unread > 0 ? c.text : c.muted, false, right - left);
}

void LLPanelAeloPeople::draw()
{
    clearScrollBars();
    const auto c = AeloRPDraw::colors();
    if (LLFrameTimer::getElapsedSeconds() >= mNextRebuild) rebuild();
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    AeloRPDraw::ground(this, getLocalRect(), AeloStandard::macGlass() ? c.side % .12f : c.side);
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mHits.clear();

    S32 y = height - margin;
    auto* find = getChild<LLLineEditor>("find");
    const bool blocks = mTab == "blocked";
    const S32 end = width - margin - (blocks ? 0 : 42);
    const LLRect link(end - (blocks ? 66 : 88), y, end, y - 36);
    const LLRect field(margin, y, link.mLeft - 6, y - 36);
    if (find->getRect() != field) find->setShape(field);
    const LLColor4 linkFace = link.pointInRect(mx, my) ? c.hover : c.raised;
    AeloRPDraw::rounded(link, 8.f, linkFace, linkFace);
    AeloRPDraw::icon(blocks ? "path:15,5 8,12 15,19" : blockedIcon,
        LLRect(link.mLeft + 6, y - 10, link.mLeft + 22, y - 26), c.text, 1.9f);
    AeloRPDraw::text(blocks ? "Back" : "Block list", link.mLeft + 25, link.getCenterY(), c.text, false, link.getWidth() - 29);
    mHits.push_back({link, [this, blocks] { showTab(blocks ? mBeforeBlocks : "blocked"); },
        blocks ? "Return to chats" : "See blocked people, objects and groups"});
    if (!blocks)
    {
        const LLRect box(width - margin - 36, y, width - margin, y - 36);
        const LLColor4 face = box.pointInRect(mx, my) ? c.hover : c.raised;
        AeloRPDraw::rounded(box, 8.f, face, face);
        LLRect mark(box);
        mark.stretch(-9);
        AeloRPDraw::icon(plusIcon, mark, c.text, 2.f);
        mHits.push_back({box, [this, box] { newMenu(box.mLeft, box.mBottom); }, "New chat, groups and more"});
    }
    y -= 44;

    // The block list uses local filters. Never send its search to people lookup.
    if (blocks)
    {
        static constexpr std::pair<BlockFilter, const char*> filters[] = {
            {BlockFilter::All, "All"}, {BlockFilter::People, "People"},
            {BlockFilter::Objects, "Objects"}, {BlockFilter::Groups, "Groups"}};
        const S32 each = (width - 2 * margin - 12) / 4;
        S32 x = margin;
        for (const auto& [filter, label] : filters)
        {
            const LLRect box(x, y, x + each, y - 30);
            const bool on = mBlockFilter == filter;
            if (on || box.pointInRect(mx, my))
                AeloRPDraw::rounded(box, 8.f, on ? c.soft : c.hover, on ? c.soft : c.hover);
            AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), c.text, on, each - 4, 1);
            mHits.push_back({box, [this, next = filter]
            {
                mBlockFilter = next;
                mScrollTarget = 0.f;
                mScroll.snap(0.f);
                mCursor = -1;
                mNextRebuild = 0.;
            }, {}});
            x += each + 4;
        }
    }
    else
    {
        static constexpr std::pair<const char*, const char*> tabs[] = {{"all", "All"}, {"friends", "Friends"}, {"groups", "Groups"}, {"nearby", "Nearby"}};
        const S32 each = (width - 2 * margin - 3 * 4) / 4;
        S32 x = margin;
        for (const auto& [id, label] : tabs)
        {
            const LLRect box(x, y, x + each, y - 30);
            const bool on = mTab == id, over = box.pointInRect(mx, my);
            if (on || over) AeloRPDraw::rounded(box, 8.f, on ? c.soft : c.hover, on ? c.soft : c.hover);
            AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), c.text, on, each - 6, 1);
            mHits.push_back({box, [this, tab = std::string(id)] { showTab(tab); }, {}});
            x += each + 4;
        }
    }
    y -= 38;

    // Someone wants to be friends: answer it right here.
    if (mRequests.empty()) mRequestFade.snap(0.f);
    else AeloMotion::step(mRequestFade, 1.f, AeloMotion::gentle);
    for (const auto& request : mRequests)
    {
        const F32 shown = llclamp(mRequestFade.value, 0.f, 1.f);
        const S32 lift = ll_round((1.f - shown) * 8.f);
        const LLRect box(margin, y - lift, width - margin, y - lift - requestHeight);
        AeloRPDraw::rounded(box, 10.f, c.raised % shown, c.raised % shown);
        const LLRect picture(box.mLeft + 12, box.mTop - 10, box.mLeft + 46, box.mTop - 44);
        AeloAvatarPortrait::draw(request.person, request.name, picture);
        AeloRPDraw::text(request.name, picture.mRight + 10, picture.getCenterY() + 8, c.text % shown, true, box.mRight - picture.mRight - 20);
        AeloRPDraw::text("wants to be friends", picture.mRight + 10, picture.getCenterY() - 9, c.muted % shown, false, box.mRight - picture.mRight - 20);
        const S32 half = (box.getWidth() - 24 - 8) / 2;
        const LLRect yes(box.mLeft + 12, box.mBottom + 38, box.mLeft + 12 + half, box.mBottom + 8), no(yes.mRight + 8, yes.mTop, box.mRight - 12, yes.mBottom);
        const LLColor4 fill = AurexaProfileDraw::mix(c.accent, LLColor4::white, yes.pointInRect(mx, my) ? .12f : 0.f) % shown;
        AeloRPDraw::rounded(yes, 8.f, fill, fill);
        AeloRPDraw::text("Accept", yes.getCenterX(), yes.getCenterY(), c.on % shown, true, half - 8, 1);
        if (no.pointInRect(mx, my)) AeloRPDraw::rounded(no, 8.f, c.hover, c.hover);
        AeloRPDraw::text("Not now", no.getCenterX(), no.getCenterY(), c.text % shown, false, half - 8, 1);
        mHits.push_back({yes, [this, id = request.notice] { answer(id, "Accept"); }, {}});
        mHits.push_back({no, [this, id = request.notice] { answer(id, "Decline"); }, {}});
        y -= requestHeight + 8;
    }

    if (blocks)
    {
        const bool notice = LLFrameTimer::getElapsedSeconds() < mBlockStatusUntil;
        const std::string line = notice ? mBlockStatus : countOf(mRows.size(), "entry", "entries");
        AeloRPDraw::text(line, margin, 27, notice ? c.text : c.muted, notice, width - 2 * margin);
    }
    else // Friends only: whether the world shows anybody else.
    {
        const bool on = AeloFriendsOnly::on();
        AeloMotion::step(mOnlyFriends, on ? 1.f : 0.f, AeloMotion::snappy);
        const F32 slid = llclamp(mOnlyFriends.value, 0.f, 1.f);
        const LLRect box(margin, 46, width - margin, 8);
        const LLColor4 face = box.pointInRect(mx, my) ? c.hover : AurexaProfileDraw::mix(c.raised, c.soft, slid);
        AeloRPDraw::rounded(box, 10.f, face, face);
        const LLRect track(box.mRight - 46, box.getCenterY() + 10, box.mRight - 10, box.getCenterY() - 10);
        AeloRPDraw::toggle(track, slid);
        AeloRPDraw::text(on ? "Only friends are shown in-world" : "Show only friends in-world", box.mLeft + 12, box.getCenterY(), c.text, on, track.mLeft - box.mLeft - 20);
        mHits.push_back({box, [] { AeloFriendsOnly::toggle(); }, on ? "Click to see everyone again" : "Hides everyone who isn't your friend. They can still see and talk to you"});
    }

    mList.set(6, y, width - 14, 50);
    S32 tall = 4;
    {
        const std::string* section = nullptr;
        for (const auto& row : mRows)
        {
            if (!section || *section != row.section) { tall += sectionHeight; section = &row.section; }
            tall += rowHeight;
        }
    }
    mScrollTarget = llclamp(mScrollTarget, 0.f, F32(llmax(0, tall - mList.getHeight())));
    AeloMotion::step(mScroll, mScrollTarget, AeloMotion::snappy);
    scrollBar(mList, mList.mRight + 6, tall - mList.getHeight(), mScrollTarget, c.text, &mScroll);
    const LLUUID selected = window() ? window()->getSelectedSession() : LLUUID::null;
    mHovered = -1;
    bool found = false;
    {
        LLLocalClipRect clip(mList);
        const bool inside = !isScrolling() && mList.pointInRect(mx, my);
        for (S32 pass = 0; pass < 2; ++pass) // the sliding highlight first, then the rows over it
        {
            S32 top = mList.mTop + ll_round(mScroll.value);
            const std::string* section = nullptr;
            for (S32 i = 0; i < S32(mRows.size()); ++i)
            {
                const auto& row = mRows[size_t(i)];
                if (!section || *section != row.section)
                {
                    section = &row.section;
                    if (pass == 1 && top > mList.mBottom && top - sectionHeight < mList.mTop)
                        AeloRPDraw::text(row.section, mList.mLeft + 10, top - 16, c.muted, true, mList.getWidth() - 20);
                    top -= sectionHeight;
                }
                const LLRect box(mList.mLeft, top, mList.mRight, top - rowHeight);
                top -= rowHeight;
                const bool chosen = (row.kind == Kind::Chat || row.kind == Kind::Nearby) && row.id == selected;
                if (pass == 0)
                {
                    if (!chosen) continue;
                    found = true;
                    const F32 at = F32(box.mTop) - mScroll.value; // scrolling carries it, changing chats slides it
                    if (!mSelectPlaced) mSelectTop.snap(at);
                    mSelectPlaced = true;
                    AeloMotion::step(mSelectTop, at, AeloMotion::snappy);
                    const S32 slide = ll_round(mSelectTop.value + mScroll.value);
                    AeloRPDraw::rounded(LLRect(box.mLeft, slide, box.mRight, slide - rowHeight), 9.f, c.soft, c.soft);
                    break;
                }
                if (box.mBottom > mList.mTop) continue;
                if (box.mTop < mList.mBottom) break;
                const bool under = inside && box.pointInRect(mx, my);
                if (under) mHovered = i;
                drawRow(row, box, chosen, under || i == mCursor);
            }
        }
        if (!found) mSelectPlaced = false;
        if (mRows.empty())
        {
            const auto* list = LLMuteList::getInstance();
            const char* nothing = blocks ?
                (list->isFailed() ? "Block list unavailable." : !list->isLoaded() ? "Loading block list…" :
                 !mQuery.empty() ? "No matching blocks." : mBlockFilter == BlockFilter::All ? "Your block list is empty." : "No entries in this category.") :
                mTab == "friends" ? "No friends yet. Use + to meet someone." :
                mTab == "groups" ? "You aren't in any groups yet." : "Nobody matches that.";
            AeloRPDraw::text(nothing, mList.getCenterX(), mList.mTop - 40, c.muted, false, mList.getWidth() - 20, 1);
        }
    }
    LLPanel::draw();
    AeloRPDraw::icon(lookIcon, LLRect(field.mLeft + 9, field.getCenterY() + 8, field.mLeft + 25, field.getCenterY() - 8), c.muted, 2.f);
}

bool LLPanelAeloPeople::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (grabScrollBar(x, y)) return true;
    if (getChild<LLLineEditor>("find")->getRect().pointInRect(x, y)) return LLPanel::handleMouseDown(x, y, mask);
    for (const auto& hit : mHits)
        if (hit.box.pointInRect(x, y))
        {
            const auto click = hit.click;
            click();
            return true;
        }
    if (mList.pointInRect(x, y) && mHovered >= 0 && mHovered < S32(mRows.size()))
    {
        const Row row = mRows[size_t(mHovered)];
        open(row);
    }
    return true; // the old list underneath never takes a click
}

bool LLPanelAeloPeople::handleMouseUp(S32 x, S32 y, MASK mask) { LLAeloScrollPanel::handleMouseUp(x, y, mask); return true; }
bool LLPanelAeloPeople::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    if (getChild<LLLineEditor>("find")->getRect().pointInRect(x, y)) return LLPanel::handleDoubleClick(x, y, mask);
    return true;
}

bool LLPanelAeloPeople::handleRightMouseDown(S32 x, S32 y, MASK mask)
{
    if (getChild<LLLineEditor>("find")->getRect().pointInRect(x, y)) return LLPanel::handleRightMouseDown(x, y, mask);
    if (mList.pointInRect(x, y) && mHovered >= 0 && mHovered < S32(mRows.size()))
    {
        const Row row = mRows[size_t(mHovered)];
        rowMenu(row, x, y);
    }
    return true;
}

bool LLPanelAeloPeople::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling() || x >= mList.mRight) return LLAeloScrollPanel::handleHover(x, y, mask);
    if (getChild<LLLineEditor>("find")->getRect().pointInRect(x, y)) return LLPanel::handleHover(x, y, mask);
    bool hand = mHovered >= 0 && mList.pointInRect(x, y);
    for (const auto& hit : mHits) hand = hand || hit.box.pointInRect(x, y);
    getWindow()->setCursor(hand ? UI_CURSOR_HAND : UI_CURSOR_ARROW);
    return true;
}

bool LLPanelAeloPeople::handleToolTip(S32 x, S32 y, MASK mask)
{
    for (const auto& hit : mHits)
        if (!hit.tip.empty() && hit.box.pointInRect(x, y)) { LLToolTipMgr::instance().show(hit.tip); return true; }
    if (mTab == "blocked" && mList.pointInRect(x, y) && mHovered >= 0 && mHovered < S32(mRows.size()))
    {
        const Row& row = mRows[size_t(mHovered)];
        LLToolTipMgr::instance().show(row.id.notNull() ? row.name + "\n" + row.id.asString() : row.name);
        return true;
    }
    LLPanel::handleToolTip(x, y, mask);
    return true;
}

bool LLPanelAeloPeople::handleScrollWheel(S32, S32, S32 clicks)
{
    if (isScrolling()) return true;
    mScrollTarget = llmax(0.f, mScrollTarget + F32(clicks * rowHeight));
    return true;
}

bool LLPanelAeloPeople::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollPanel::handleKeyHere(key, mask);
    if (mask == MASK_NONE && (key == KEY_DOWN || key == KEY_UP) && !mRows.empty())
    {
        mCursor = llclamp(mCursor + (key == KEY_DOWN ? 1 : -1), 0, S32(mRows.size()) - 1);
        S32 top = 0;
        const std::string* section = nullptr;
        for (S32 i = 0; i <= mCursor; ++i)
        {
            if (!section || *section != mRows[size_t(i)].section) { top += sectionHeight; section = &mRows[size_t(i)].section; }
            if (i < mCursor) top += rowHeight;
        }
        if (F32(top) < mScrollTarget + F32(sectionHeight)) mScrollTarget = F32(llmax(0, top - sectionHeight));
        if (F32(top + rowHeight) > mScrollTarget + F32(mList.getHeight())) mScrollTarget = F32(top + rowHeight - mList.getHeight());
        return true;
    }
    if (mask == MASK_NONE && key == KEY_ESCAPE && !typed().empty())
    {
        getChild<LLLineEditor>("find")->setText(std::string());
        mNextRebuild = 0.;
        return true;
    }
    return LLPanel::handleKeyHere(key, mask);
}

// ---------------------------------------------------------------- the card

LLPanelAeloAbout* LLPanelAeloAbout::create()
{
    auto* panel = new LLPanelAeloAbout;
    if (panel->buildFromFile("panel_aelo_about.xml")) return panel;
    delete panel;
    return nullptr;
}

LLPanelAeloAbout::~LLPanelAeloAbout()
{
    if (mWatched.notNull() && LLAvatarPropertiesProcessor::instanceExists())
        LLAvatarPropertiesProcessor::getInstance()->removeObserver(mWatched, this);
}

bool LLPanelAeloAbout::postBuild()
{
    mNoteBox = getChild<LLTextEditor>("note");
    mNoteBox->setCommitCallback([this](LLUICtrl*, const LLSD&) { saveNote(); });
    return true;
}

void LLPanelAeloAbout::setSession(const LLUUID& session)
{
    if (mSet && session == mSession) return;
    mSet = true;
    mSession = session;
    mPicked = false;
    const auto* chat = session.notNull() && LLIMModel::instanceExists() ? LLIMModel::getInstance()->findIMSession(session) : nullptr;
    setPerson(chat && chat->isP2PSessionType() ? chat->mOtherParticipantID : LLUUID::null);
}

void LLPanelAeloAbout::setPerson(const LLUUID& person)
{
    saveNote();
    mPerson = person;
    mScroll = 0;
    mScrollAt.snap(0.f);
    mNoteLoaded = false;
    mNote.clear();
    mNoteAnswer.clear();
    mBorn.clear();
    mNoteBox->setText(LLStringUtil::null);
    mNoteBox->setEnabled(false); // words written before the note arrives would replace it
    mNextAsk = LLFrameTimer::getElapsedSeconds() + 4.;
    for (auto& spring : mSwitch) spring.snap(-1.f);
    auto* processor = LLAvatarPropertiesProcessor::getInstance();
    if (mWatched.notNull()) processor->removeObserver(mWatched, this);
    mWatched = person;
    if (person.isNull()) return;
    processor->addObserver(person, this);
    processor->sendAvatarPropertiesRequest(person);
}

void LLPanelAeloAbout::processProperties(void* data, EAvatarProcessorType type)
{
    if ((type != APT_PROPERTIES && type != APT_PROPERTIES_LEGACY) || !data) return;
    const auto* avatar = static_cast<const LLAvatarData*>(data);
    if (avatar->avatar_id != mPerson) return;
    const S32 days = S32((LLDate::now().secondsSinceEpoch() - avatar->born_on.secondsSinceEpoch()) / 86400.);
    if (days > 0) mBorn = days < 60 ? countOf(size_t(days), "day old", "days old") : days < 730 ? std::to_string(days / 30) + " months old" :
        std::to_string(days / 365) + " years old";
    if (type != APT_PROPERTIES) return;
    mNoteAnswer = avatar->notes;
    mNoteAt = LLFrameTimer::getElapsedSeconds();
    showNote();
    mNoteLoaded = true;
    mNoteBox->setEnabled(true);
}

// The grid's copy, or what you wrote since, here or on their profile. Nothing
// that arrives while you are writing ever replaces your words.
void LLPanelAeloAbout::showNote()
{
    const std::string note = AeloProfileSave::latest(mPerson, AeloProfileSave::Notes, mNoteAnswer, mNoteAt).asString();
    if (mNoteLoaded && (note == mNote || mNoteBox->getText() != mNote)) return;
    mNoteBox->setText(note);
    mNote = mNoteBox->getText();
}

void LLPanelAeloAbout::saveNote()
{
    if (!mNoteBox || mPerson.isNull() || !mNoteLoaded) return;
    const std::string text = mNoteBox->getText();
    if (text == mNote) return;
    mNote = text;
    AeloProfileSave::set(mPerson, AeloProfileSave::Notes, text);
}

F32 LLPanelAeloAbout::over(size_t hit, bool lit)
{
    return llclamp(AeloStandard::glide(&mLit[llmin(hit, std::size(mLit) - 1)], AeloFluid::Part::Show, lit && !isScrolling() ? 1.f : 0.f,
        AeloFluid::quick), 0.f, 1.f);
}

void LLPanelAeloAbout::button(const LLRect& box, const std::string& label, S32 look, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const F32 lit = over(mHits.size(), box.pointInRect(mMouseX, mMouseY));
    const auto away = AeloAppearance::luminance(c.on) > .5f ? LLColor4::black : LLColor4::white;
    const LLColor4 face = look == Accent ? AurexaProfileDraw::mix(c.accent, away, .12f * lit) : look == Plain ? c.hover % lit :
        AurexaProfileDraw::mix(c.raised, c.hover, lit);
    AeloRPDraw::rounded(box, 8.f, face, face);
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), look == Accent ? c.on : look == Raised ? c.text : c.muted, look == Accent, box.getWidth() - 10, 1);
    mHits.push_back({box, std::move(click)});
}

void LLPanelAeloAbout::toggle(const LLRect& box, const std::string& label, S32 slot, bool on, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    auto& spring = mSwitch[slot];
    if (spring.value < -.5f) spring.snap(on ? 1.f : 0.f);
    AeloMotion::step(spring, on ? 1.f : 0.f, AeloMotion::snappy);
    const F32 at = llclamp(spring.value, 0.f, 1.f);
    AeloRPDraw::text(label, box.mLeft, box.getCenterY(), c.text, false, box.getWidth() - 50);
    AeloRPDraw::toggle(LLRect(box.mRight - 38, box.getCenterY() + 11, box.mRight, box.getCenterY() - 11), at);
    mHits.push_back({box, std::move(click)});
}

void LLPanelAeloAbout::drawPerson(S32 left, S32 right, S32& y)
{
    const auto c = AeloRPDraw::colors();
    const LLUUID id = mPerson;
    const std::string name = personName(id);
    const S32 half = (right - left - 8) / 2;
    const auto pair = [&](const std::string& one, S32 look, std::function<void()> first, const std::string& two, S32 other, std::function<void()> second, S32 tall)
    {
        button(LLRect(left, y, left + half, y - tall), one, look, std::move(first));
        button(LLRect(left + half + 8, y, right, y - tall), two, other, std::move(second));
        y -= tall + 8;
    };
    if (mPicked) pair("Message", Accent, [id] { LLAvatarActions::startIM(id); }, "Full profile", Raised, [id] { LLAvatarActions::showProfile(id); }, 38);
    else pair("Invite here", Accent, [id] { LLAvatarActions::offerTeleport(id); }, "Full profile", Raised, [id] { LLAvatarActions::showProfile(id); }, 38);
    pair("Ask to join them", Raised, [id] { LLAvatarActions::teleportRequest(id); }, "Pay", Raised, [id] { LLAvatarActions::pay(id); }, 34);
    const auto* relation = LLAvatarTracker::instance().getBuddyInfo(id);
    pair("Give something", Raised, [id, name] { LLFloaterAeloInventoryFlow::giveTo(id, name); }, relation ? "Remove friend" : "Add friend", Raised,
        [id, name, known = relation != nullptr] { if (known) LLAvatarActions::removeFriendDialog(id); else LLAvatarActions::requestFriendshipDialog(id, name); }, 34);

    if (relation)
    {
        y -= 8;
        AeloRPDraw::text(name.substr(0, name.find(' ')) + " can", left, y - 8, c.text, true, right - left);
        y -= 22;
        const S32 rights = relation->getRightsGrantedTo();
        static const std::pair<S32, const char*> grants[] = {{LLRelationship::GRANT_ONLINE_STATUS, "See when I'm online"},
            {LLRelationship::GRANT_MAP_LOCATION, "Find me on the map"}, {LLRelationship::GRANT_MODIFY_OBJECTS, "Edit my objects"}};
        S32 slot = 0;
        for (const auto& one : grants)
        {
            toggle(LLRect(left, y, right, y - 34), one.second, slot++, (rights & one.first) != 0, [id, grant = one.first]
            {
                if (const auto* buddy = LLAvatarTracker::instance().getBuddyInfo(id))
                    LLAvatarPropertiesProcessor::getInstance()->sendFriendRights(id, buddy->getRightsGrantedTo() ^ grant);
            });
            y -= 34;
        }
    }

    // How loud they are, for you only.
    mVolume.set(0, 0, 0, 0);
    if (LLVoiceClient::instanceExists() && LLVoiceClient::getInstance()->voiceEnabled())
    {
        y -= 8;
        const bool muted = LLAvatarActions::isVoiceMuted(id);
        AeloRPDraw::text("Their voice", left, y - 8, c.text, true, right - left);
        y -= 20;
        mVolume.set(left, y, right - 74, y - 28);
        const F32 value = llclamp(LLVoiceClient::getInstance()->getUserVolume(id), 0.f, 1.f);
        const S32 middle = mVolume.getCenterY(), at = mVolume.mLeft + 8 + ll_round(F32(mVolume.getWidth() - 16) * value);
        const LLColor4 rail = AurexaProfileDraw::mix(c.surface, c.text, .2f), fill = muted ? c.muted : c.accent;
        AeloRPDraw::rounded(LLRect(mVolume.mLeft, middle + 3, mVolume.mRight, middle - 3), 3.f, rail, rail);
        AeloRPDraw::rounded(LLRect(mVolume.mLeft, middle + 3, at, middle - 3), 3.f, fill, fill);
        AurexaProfileDraw::ellipse(LLRect(at - 8, middle + 8, at + 8, middle - 8), fill);
        button(LLRect(right - 64, y, right, y - 28), muted ? "Unmute" : "Mute", Raised, [id] { LLAvatarActions::toggleMuteVoice(id); });
        y -= 34;
    }

    y -= 8;
    AeloRPDraw::text("Private note", left, y - 8, c.text, true, right - left);
    using AeloProfileSave::State;
    const auto saving = AeloProfileSave::state(id, AeloProfileSave::Notes);
    AeloRPDraw::text(saving == State::Saving ? "Saving\xE2\x80\xA6" : saving == State::Saved ? "Saved" : saving == State::Retrying ? "Trying again soon" :
        saving == State::Failed ? "Could not be saved" : "", right, y - 8, saving == State::Failed ? c.warn : c.muted, false, (right - left) / 2, 2);
    y -= 22;
    const LLRect note(left, y, right, y - 72);
    const bool fits = note.mTop <= getRect().getHeight() && note.mBottom >= 0;
    if (fits && mNoteBox->getRect() != note) mNoteBox->setShape(note);
    if (mNoteBox->getVisible() != fits) mNoteBox->setVisible(fits);
    y -= 84;
    pair(LLAvatarActions::isBlocked(id) ? "Unblock" : "Block", Plain, [id] { LLAvatarActions::toggleBlock(id); },
        "Report", Plain, [id, name] { LLFloaterReporter::showFromAvatar(id, name); }, 34);
}

void LLPanelAeloAbout::drawGroup(S32 left, S32 right, S32& y)
{
    const LLUUID id = mSession;
    const S32 half = (right - left - 8) / 2;
    const bool worn = gAgent.getGroupID() == id;
    button(LLRect(left, y, left + half, y - 38), "Group page", Accent, [id] { LLGroupActions::show(id); });
    button(LLRect(left + half + 8, y, right, y - 38), worn ? "Take off tag" : "Wear tag", Raised, [id, worn] { LLGroupActions::activate(worn ? LLUUID::null : id); });
    y -= 54;
    LLGroupData data;
    if (gAgent.getGroupData(id, data))
    {
        const bool notices = data.mAcceptNotices, listed = data.mListInProfile;
        toggle(LLRect(left, y, right, y - 34), "Get its notices", 0, notices, [id, notices, listed] { gAgent.setUserGroupFlags(id, !notices, listed); });
        y -= 34;
        toggle(LLRect(left, y, right, y - 34), "Show it on my profile", 1, listed, [id, notices, listed] { gAgent.setUserGroupFlags(id, notices, !listed); });
        y -= 42;
    }
}

void LLPanelAeloAbout::drawPeople(S32 left, S32 right, S32& y, const std::string& title, const std::vector<std::pair<LLUUID, std::string>>& people)
{
    const auto c = AeloRPDraw::colors();
    if (people.empty()) return;
    AeloRPDraw::text(title, left, y - 10, c.text, true, right - left);
    y -= 26;
    for (const auto& one : people)
    {
        const LLUUID id = one.first;
        const std::string& detail = one.second;
        const LLRect box(left - 6, y, right + 6, y - 40);
        y -= 40;
        if (box.mBottom > getRect().getHeight() || box.mTop < 0) continue;
        const LLColor4 wash = c.hover % over(mHits.size(), box.pointInRect(mMouseX, mMouseY));
        AeloRPDraw::rounded(box, 8.f, wash, wash);
        const LLRect picture(left, box.getCenterY() + 15, left + 30, box.getCenterY() - 15);
        const std::string name = personName(id);
        AeloAvatarPortrait::draw(id, name, picture);
        const S32 width = detail.empty() ? 0 : AeloRPDraw::textWidth(detail, false) + 8;
        AeloAvatarPortrait::name(id, name, picture.mRight + 10, box.getCenterY(), right - picture.mRight - 10 - width, c.text);
        if (width) AeloRPDraw::text(detail, right, box.getCenterY(), c.muted, false, width, 2);
        mHits.push_back({box, [this, id] { mPicked = true; setPerson(id); }});
    }
    y -= 8;
}

void LLPanelAeloAbout::draw()
{
    clearScrollBars();
    const auto c = AeloRPDraw::colors();
    const S32 width = getRect().getWidth(), height = getRect().getHeight(), left = 16, right = width - 16;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    AeloRPDraw::ground(this, getLocalRect(), AeloStandard::macGlass() ? c.side % .12f : c.side);
    LLUI::getInstance()->getMousePositionLocal(this, &mMouseX, &mMouseY);
    mHits.clear();
    mVolume.set(0, 0, 0, 0);
    mScroll = llclamp(mScroll, 0, llmax(0, mTall - height));
    AeloMotion::step(mScrollAt, F32(mScroll), AeloMotion::snappy);
    const S32 scrolled = ll_round(mScrollAt.value);
    LLLocalClipRect clip(getLocalRect());
    S32 y = height - 18 + scrolled;

    // Right after a teleport the region may not be ready to answer yet.
    if (const F64 now = LLFrameTimer::getElapsedSeconds(); mPerson.notNull() && !mNoteLoaded && now > mNextAsk)
    {
        mNextAsk = now + 4.;
        LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(mPerson);
    }
    if (mNoteLoaded && mHeard != AeloProfileSave::changes())
    {
        mHeard = AeloProfileSave::changes();
        showNote();
    }

    const auto* chat = mSession.notNull() && LLIMModel::instanceExists() ? LLIMModel::getInstance()->findIMSession(mSession) : nullptr;
    const bool person = mPerson.notNull(), group = !person && chat && chat->isGroupSessionType();
    if (mPicked)
    {
        button(LLRect(left - 6, y + 6, left + 54, y - 22), "Back", Plain, [this] { mPicked = false; setPerson(LLUUID::null); });
        y -= 14;
    }
    const LLRect picture(width / 2 - 44, y, width / 2 + 44, y - 88);
    std::string name, line, state;
    if (person)
    {
        name = personName(mPerson);
        AeloAvatarPortrait::draw(mPerson, name, picture);
        LLAvatarName av;
        if (LLAvatarNameCache::get(mPerson, &av)) line = av.getUserName();
        const bool known = LLAvatarTracker::instance().isBuddy(mPerson), online = LLAvatarTracker::instance().isBuddyOnline(mPerson);
        const auto people = around(4096.f);
        for (const auto& one : people) if (one.second == mPerson) { state = metres(one.first); break; }
        if (known) state = (online ? "Online" : "Offline") + (state.empty() ? std::string() : ", " + state);
        if (!mBorn.empty()) state += (state.empty() ? "" : "  \xC2\xB7  ") + mBorn;
    }
    else if (group)
    {
        name = chat->mName;
        groupTile(mSession, name, picture, 22.f);
        line = "Group";
    }
    else
    {
        const bool here = mSession.isNull();
        name = here ? std::string("Nearby chat") : chat ? chat->mName : std::string("Chat");
        line = here ? LLViewerParcelMgr::getInstance()->getAgentParcelName() : std::string("Group chat");
        AeloRPDraw::rounded(picture, 22.f, c.soft, c.soft);
        LLRect mark(picture);
        mark.stretch(-22);
        AeloRPDraw::icon(peopleIcon, mark, c.accent, 1.8f);
    }
    y -= 104;
    AeloRPDraw::text(name, width / 2, y - 4, c.text, true, width - 24, 1, false);
    AeloRPDraw::text(line, width / 2, y - 23, c.muted, false, width - 24, 1);
    if (!state.empty()) AeloRPDraw::text(state, width / 2, y - 40, c.muted, false, width - 24, 1);
    y -= state.empty() ? 42 : 58;

    if (person) drawPerson(left, right, y);
    else
    {
        if (mNoteBox->getVisible()) mNoteBox->setVisible(false);
        std::vector<std::pair<LLUUID, std::string>> people;
        if (group) drawGroup(left, right, y);
        else
        {
            const S32 half = (right - left - 8) / 2;
            button(LLRect(left, y, left + half, y - 38), "Invite people", Accent, [] { AurexaConversation::pickConversation(true); });
            button(LLRect(left + half + 8, y, right, y - 38), "New chat", Raised, [] { AurexaConversation::pickConversation(false); });
            y -= 54;
        }
        if (mSession.isNull())
        {
            const auto others = around(20.f);
            for (const auto& one : others) people.emplace_back(one.second, metres(one.first));
            drawPeople(left, right, y, "Can read you: " + std::to_string(people.size()), people);
        }
        else if (chat && chat->mSpeakers)
        {
            LLSpeakerMgr::speaker_list_t speakers;
            chat->mSpeakers->getSpeakerList(&speakers, false);
            for (const auto& speaker : speakers)
                if (speaker.notNull() && speaker->mType == LLSpeaker::SPEAKER_AGENT && speaker->mID != gAgentID && people.size() < 200)
                    people.emplace_back(speaker->mID, std::string());
            drawPeople(left, right, y, "In this chat: " + std::to_string(people.size()), people);
        }
        if (group) { button(LLRect(left, y, right, y - 34), "Leave group", Plain, [id = mSession] { LLGroupActions::leave(id); }); y -= 42; }
    }
    mTall = height + scrolled - y + 8;
    scrollBar(getLocalRect(), width - 8, mTall - height, mScroll, c.text, &mScrollAt);
    LLPanel::draw();
    if (mNoteBox->getVisible() && !mNoteBox->hasFocus() && mNoteBox->getText().empty())
        AeloRPDraw::text(mNoteLoaded ? std::string("Only you can see this") : std::string("Getting your note\xE2\x80\xA6"), mNoteBox->getRect().mLeft + 10, mNoteBox->getRect().mTop - 14, c.muted, false,
            mNoteBox->getRect().getWidth() - 20);
}

bool LLPanelAeloAbout::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (grabScrollBar(x, y)) return true;
    if (mNoteBox->getVisible() && mNoteBox->getRect().pointInRect(x, y)) return LLPanel::handleMouseDown(x, y, mask);
    if (mNoteBox->hasFocus()) mNoteBox->setFocus(false); // saves it
    if (mVolume.pointInRect(x, y))
    {
        mDragging = true;
        gFocusMgr.setMouseCapture(this);
        return handleHover(x, y, mask);
    }
    for (const auto& hit : mHits)
        if (hit.box.pointInRect(x, y))
        {
            const auto click = hit.click;
            click();
            return true;
        }
    return true;
}

bool LLPanelAeloAbout::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollPanel::handleMouseUp(x, y, mask);
    if (hasMouseCapture()) { gFocusMgr.setMouseCapture(nullptr); return true; }
    return LLPanel::handleMouseUp(x, y, mask);
}

void LLPanelAeloAbout::onMouseCaptureLost() { mDragging = false; LLAeloScrollPanel::onMouseCaptureLost(); }

bool LLPanelAeloAbout::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling() || (!mDragging && x >= getRect().getWidth() - 14)) return LLAeloScrollPanel::handleHover(x, y, mask);
    if (mDragging && hasMouseCapture())
    {
        if (mPerson.notNull() && LLVoiceClient::instanceExists())
            LLVoiceClient::getInstance()->setUserVolume(mPerson, llclamp(F32(x - mVolume.mLeft - 8) / F32(llmax(1, mVolume.getWidth() - 16)), 0.f, 1.f));
        return true;
    }
    if (mNoteBox->getVisible() && mNoteBox->getRect().pointInRect(x, y)) return LLPanel::handleHover(x, y, mask);
    bool hand = mVolume.pointInRect(x, y);
    for (const auto& hit : mHits) hand = hand || hit.box.pointInRect(x, y);
    getWindow()->setCursor(hand ? UI_CURSOR_HAND : UI_CURSOR_ARROW);
    return true;
}

bool LLPanelAeloAbout::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (mNoteBox->getVisible() && mNoteBox->hasFocus() && mNoteBox->getRect().pointInRect(x, y)) return LLPanel::handleScrollWheel(x, y, clicks);
    mScroll = llmax(0, mScroll + clicks * 36);
    return true;
}
