/** Aelo People window from the redesign. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraelopeople.h"
#include "llaelolinktext.h"
#include "llaelomotion.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaeloavatarportrait.h"
#include "llagent.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcallingcard.h"
#include "llavatarpropertiesprocessor.h"
#include "llfloaterreg.h"
#include "llgroupactions.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llmutelist.h"
#include "llrecentpeople.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llstring.h"
#include "llworld.h"
#include "llcorehttputil.h"
#include "llhttpconstants.h"
#include "llsdutil.h"
#include "llcoros.h"
#include "lluri.h"
#include "llviewerregion.h"
#include "llfloaterimcontainer.h"
#include "llimview.h"
#include "llmenugl.h"
#include "llviewercontrol.h"
#include "llagentdata.h"
#include "llframetimer.h"
#include "llwindow.h"
#include "llsliderctrl.h"
#include "llviewerobjectlist.h"
#include "llvoavatar.h"
#include "llvoiceclient.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <set>

namespace
{
const char* const tabs[] = {"nearby", "friends", "groups", "recent", "blocked"};
const char* const tabTitles[] = {"Nearby", "Friends", "Groups", "Recent", "Blocked"};
constexpr S32 rowHeight = 56, sectionHeight = 32;

LLColor4 avatarColor(const LLUUID& id)
{
    static const LLColor4 palette[] = {
        LLColor4(.478f, .612f, .776f, 1.f), LLColor4(.788f, .561f, .420f, 1.f), LLColor4(.561f, .702f, .541f, 1.f),
        LLColor4(.612f, .478f, .776f, 1.f), LLColor4(.776f, .627f, .478f, 1.f), LLColor4(.435f, .659f, .659f, 1.f)};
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

std::string personName(const LLUUID& id)
{
    LLAvatarName name;
    return LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : std::string("Loading\xE2\x80\xA6");
}
}

bool LLPanelAeloPeople::postBuild()
{
    for (S32 i = 0; i < 5; ++i)
    {
        auto* segment = getChild<LLButton>(std::string("seg_") + tabs[i]);
        segment->setLabel(LLStringUtil::null);
        segment->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { showTab(tabs[i]); });
    }
    auto* find = getChild<LLButton>("find_people");
    find->setLabel(LLStringUtil::null);
    find->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("search", LLSD().with("category", "people")); });
    for (const auto* name : {"row_first", "row_second"})
    {
        auto* action = getChild<LLButton>(name);
        action->setLabel(LLStringUtil::null);
        const bool first = std::string(name) == "row_first";
        action->setClickedCallback([this, first](LLUICtrl*, const LLSD&) { act(first); });
    }
    auto* mute = getChild<LLButton>("row_mute");
    mute->setLabel(LLStringUtil::null);
    mute->setClickedCallback([this](LLUICtrl*, const LLSD&) { if (mSelected.notNull()) LLAvatarActions::toggleMuteVoice(mSelected); });
    getChild<LLUICtrl>("row_volume")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        if (mSelected.notNull() && LLVoiceClient::instanceExists())
            LLVoiceClient::getInstance()->setUserVolume(mSelected, F32(control->getValue().asReal()));
    });
    getChild<LLButton>("card_add_friend")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mSelected.notNull() && mSelected != gAgent.getID() && !LLAvatarActions::isFriend(mSelected))
            LLAvatarActions::requestFriendshipDialog(mSelected, personName(mSelected));
    });
    getChild<LLButton>("card_profile")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::showProfile(mSelected); });
    getChild<LLButton>("card_im")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::startIM(mSelected); });
    getChild<LLButton>("card_tp_offer")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::offerTeleport(mSelected); });
    getChild<LLButton>("card_tp_request")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::teleportRequest(mSelected); });
    for (S32 i = 0; i < 3; ++i)
        getChild<LLButton>("perm_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            const auto* buddy = LLAvatarTracker::instance().getBuddyInfo(mSelected);
            if (!buddy) return;
            static const S32 grants[] = {LLRelationship::GRANT_ONLINE_STATUS, LLRelationship::GRANT_MAP_LOCATION,
                LLRelationship::GRANT_MODIFY_OBJECTS};
            LLAvatarPropertiesProcessor::getInstance()->sendFriendRights(mSelected, buddy->getRightsGrantedTo() ^ grants[i]);
        });
    getChild<LLLineEditor>("filter")->setKeystrokeCallback([](LLLineEditor*, void* data)
    {
        auto* self = static_cast<LLPanelAeloPeople*>(data);
        self->mScroll = 0;
        self->mNextRebuild = 0.;
    }, this);
    showTab("nearby");
    return true;
}

void LLPanelAeloPeople::onOpen(const LLSD& key)
{
    LLPanel::onOpen(key);
    const auto tab = key.asString();
    for (const auto* name : tabs)
        if (tab == name) showTab(tab);
    mNextRebuild = 0.;
}

void LLPanelAeloPeople::showTab(const std::string& tab)
{
    mTab = tab;
    mScroll = 0;
    mSelected.setNull();
    mNextRebuild = 0.;
}

bool LLPanelAeloPeople::personCard() const
{
    if (mSelected.isNull()) return false;
    for (const auto& row : mRows)
        if (row.id == mSelected) return row.kind == 0;
    return false;
}

LLRect LLPanelAeloPeople::listArea() const
{
    return LLRect(8, getRect().getHeight() - head() - 104, getRect().getWidth() - 8, personCard() ? 12 + cardHeight : 12);
}

void LLPanelAeloPeople::rebuild()
{
    mRows.clear();
    std::string filter = getChild<LLLineEditor>("filter")->getText();
    LLStringUtil::toLower(filter);
    LLStringUtil::trim(filter);
    // Matches the display name, or the in-world username ("ava.thorne" or "Ava Thorne").
    const auto keepPerson = [&](const LLUUID& id, const std::string& name)
    {
        if (filter.empty()) return true;
        std::string text = name;
        LLAvatarName av;
        if (id.notNull() && LLAvatarNameCache::get(id, &av))
            text += " " + av.getUserName() + " " + av.getAccountName() + " " + av.getLegacyName();
        LLStringUtil::toLower(text);
        return text.find(filter) != std::string::npos;
    };
    const auto keep = [&](const std::string& name) { return keepPerson(LLUUID::null, name); };

    // Nearby
    uuid_vec_t ids;
    std::vector<LLVector3d> positions;
    LLWorld::getInstance()->getAvatars(&ids, &positions, gAgent.getPositionGlobal(), 4096.f);
    std::vector<std::pair<F64, LLUUID>> nearby;
    for (size_t i = 0; i < ids.size() && i < positions.size(); ++i)
        if (ids[i] != gAgentID) nearby.emplace_back((positions[i] - gAgent.getPositionGlobal()).length(), ids[i]);
    std::sort(nearby.begin(), nearby.end());
    mCounts[0] = S32(nearby.size());

    LLAvatarTracker::buddy_map_t buddies;
    LLAvatarTracker::instance().copyBuddyList(buddies);
    mCounts[1] = S32(buddies.size());
    mCounts[2] = S32(gAgent.mGroups.size());

    if (mTab == "nearby")
        for (const auto& [distance, id] : nearby)
        {
            Row row;
            row.id = id;
            row.name = personName(id);
            if (!keepPerson(id, row.name)) continue;
            const S32 metres = S32(distance + .5);
            row.detail = (LLAvatarActions::isFriend(id) ? std::string("Friend \xC2\xB7 ") : std::string()) +
                std::to_string(metres) + " m away";
            if (const auto* avatar = dynamic_cast<LLVOAvatar*>(gObjectList.findObject(id)); avatar && avatar->isTyping())
                row.detail += " \xC2\xB7 typing\xE2\x80\xA6";
            row.section = distance <= 20. ? "IN CHAT RANGE" : "FURTHER AWAY";
            row.status = 1;
            mRows.push_back(row);
        }
    else if (mTab == "friends")
    {
        for (const bool online : {true, false})
        {
            std::vector<Row> group;
            for (const auto& entry : buddies)
            {
                if (LLAvatarTracker::instance().isBuddyOnline(entry.first) != online) continue;
                Row row;
                row.id = entry.first;
                row.name = personName(entry.first);
                if (!keepPerson(entry.first, row.name)) continue;
                row.detail = online ? "Online" : "Offline";
                row.section = online ? "ONLINE" : "OFFLINE";
                row.status = online ? 1 : 0;
                group.push_back(row);
            }
            std::sort(group.begin(), group.end(), [](const Row& a, const Row& b)
            { return LLStringUtil::compareInsensitive(a.name, b.name) < 0; });
            mRows.insert(mRows.end(), group.begin(), group.end());
        }
    }
    else if (mTab == "groups")
    {
        for (const auto& data : gAgent.mGroups)
        {
            Row row;
            row.id = data.mID;
            row.name = data.mName;
            if (!keep(row.name)) continue;
            row.kind = 1;
            row.detail = gAgent.getGroupID() == data.mID ? "Wearing this tag" : data.mAcceptNotices ? "Notices on" : "Notices off";
            row.section = "YOUR GROUPS";
            mRows.push_back(row);
        }
        std::sort(mRows.begin(), mRows.end(), [](const Row& a, const Row& b)
        { return LLStringUtil::compareInsensitive(a.name, b.name) < 0; });
    }
    else if (mTab == "recent")
    {
        uuid_vec_t recent;
        LLRecentPeople::instance().get(recent);
        for (const auto& id : recent)
        {
            Row row;
            row.id = id;
            row.name = personName(id);
            if (!keepPerson(id, row.name)) continue;
            row.detail = LLAvatarTracker::instance().isBuddyOnline(id) ? "Friend \xC2\xB7 online" :
                LLAvatarActions::isFriend(id) ? "Friend" : "Met recently";
            row.section = "RECENTLY MET";
            row.status = LLAvatarTracker::instance().isBuddyOnline(id) ? 1 : 0;
            mRows.push_back(row);
        }
    }
    else if (mTab == "blocked")
    {
        for (const auto& mute : LLMuteList::getInstance()->getMutes())
        {
            Row row;
            row.id = mute.mID;
            row.name = mute.mName.empty() ? personName(mute.mID) : mute.mName;
            if (!keep(row.name)) continue;
            row.kind = 2;
            row.muteName = mute.mName;
            row.muteType = S32(mute.mType);
            row.detail = mute.mType == LLMute::OBJECT ? "Object" : mute.mType == LLMute::GROUP ? "Group" :
                mute.mType == LLMute::BY_NAME ? "Blocked by name" : "Person";
            row.section = "BLOCKED";
            mRows.push_back(row);
        }
    }

    // Find someone new: search every resident for what you typed.
    std::string typed = getChild<LLLineEditor>("filter")->getText();
    LLStringUtil::trim(typed);
    if (filter.size() >= 3 && mTab != "groups" && mTab != "blocked")
    {
        Row action;
        action.kind = 3;
        action.id = searchRowId();
        action.section = "FIND SOMEONE NEW";
        action.name = mSearching ? "Searching for \xE2\x80\x9C" + typed + "\xE2\x80\x9D\xE2\x80\xA6"
                                 : "Search everyone for \xE2\x80\x9C" + typed + "\xE2\x80\x9D";
        action.detail = !mSearchStatus.empty() && mSearchQuery == filter ? mSearchStatus : std::string("People you haven\xE2\x80\x99t met yet, by name or username");
        mRows.push_back(action);
        if (mSearchQuery == filter)
            for (const auto& found : mSearchRows)
                if (std::none_of(mRows.begin(), mRows.end(), [&](const Row& row) { return row.id == found.id; }))
                    mRows.push_back(found);
    }
}

LLUUID LLPanelAeloPeople::searchRowId()
{
    static const LLUUID id("5e1a3c00-0000-4000-8000-00000000a310");
    return id;
}

void LLPanelAeloPeople::searchEveryone(const std::string& text)
{
    auto* region = gAgent.getRegion();
    std::string url = region ? region->getCapability("AvatarPickerSearch") : std::string();
    std::string query = text;
    LLStringUtil::toLower(query);
    LLStringUtil::trim(query);
    if (query.size() < 3) return;
    mSearchQuery = query;
    mSearchRows.clear();
    if (url.empty())
    {
        mSearchStatus = "Searching people isn't available in this region. Try World > Search.";
        mNextRebuild = 0.;
        return;
    }
    if (url.back() != '/') url += "/";
    std::string names = text;
    std::replace(names.begin(), names.end(), '.', ' '); // usernames search like "first last"
    url += "?page_size=50&names=" + LLURI::escape(names);
    const auto handle = getHandle();
    const U64 token = ++mSearchToken;
    mSearching = true;
    mSearchStatus.clear();
    mNextRebuild = 0.;
    LLCoros::instance().launch("AeloPeopleSearch", [handle, url, token]()
    {
        auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloPeopleSearch", LLCore::HttpRequest::DEFAULT_POLICY_ID);
        auto request = std::make_shared<LLCore::HttpRequest>();
        auto options = std::make_shared<LLCore::HttpOptions>();
        options->setTimeout(30);
        LLSD result = adapter->getAndSuspend(request, url, options);
        auto* self = dynamic_cast<LLPanelAeloPeople*>(handle.get());
        if (!self || self->mSearchToken != token) return;
        self->mSearching = false;
        self->mNextRebuild = 0.;
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        if (!status && !(status == LLCore::HttpStatus(HTTP_BAD_REQUEST)))
        {
            self->mSearchStatus = "The search didn't go through. Try again in a moment.";
            return;
        }
        for (const auto& agent : llsd::inArray(result["agents"]))
        {
            const auto id = agent["id"].asUUID();
            if (id.isNull() || id == gAgent.getID() || self->mSearchRows.size() >= 50) continue;
            Row row;
            row.id = id;
            row.kind = 0;
            row.section = "EVERYONE";
            row.name = agent["display_name"].asString().empty() ? agent["legacy_first_name"].asString() + " " + agent["legacy_last_name"].asString()
                                                                : agent["display_name"].asString();
            const auto username = agent["username"].asString();
            row.detail = (LLAvatarActions::isFriend(id) ? std::string("Friend \xC2\xB7 ") : std::string()) + username;
            self->mSearchRows.push_back(row);
        }
        self->mSearchStatus = self->mSearchRows.empty() ? "Nobody by that name. Check the spelling or try their username."
            : llformat("%d %s found", S32(self->mSearchRows.size()), self->mSearchRows.size() == 1 ? "person" : "people");
    });
}

void LLPanelAeloPeople::act(bool first)
{
    const auto found = std::find_if(mRows.begin(), mRows.end(), [&](const Row& row) { return row.id == mSelected; });
    if (found == mRows.end()) return;
    if (found->kind == 1)
    {
        if (first) LLGroupActions::startIM(found->id);
        else LLGroupActions::show(found->id);
    }
    else if (found->kind == 2)
    {
        if (first) LLMuteList::getInstance()->remove(LLMute(found->id, found->muteName, LLMute::EType(found->muteType)));
        else if (found->muteType == LLMute::AGENT) LLAvatarActions::showProfile(found->id);
        mNextRebuild = 0.;
    }
    else if (first) LLAvatarActions::startIM(found->id);
    else LLAvatarActions::showProfile(found->id);
}

bool LLPanelAeloPeople::handleMouseDown(S32 x, S32 y, MASK mask)
{
    // The chosen row's buttons handle their own clicks.
    for (const auto* name : {"row_first", "row_second", "row_mute", "row_volume", "card_profile", "card_im", "card_tp_offer",
             "card_tp_request", "perm_0", "perm_1", "perm_2", "card_add_friend"})
    {
        const auto* control = getChildView(name);
        if (control->getVisible() && control->getRect().pointInRect(x, y)) return LLPanel::handleMouseDown(x, y, mask);
    }
    for (const auto& [box, index] : mHits)
        if (box.pointInRect(x, y) && index >= 0 && index < S32(mRows.size()))
        {
            if (mRows[size_t(index)].kind == 3)
            {
                if (!mSearching) searchEveryone(getChild<LLLineEditor>("filter")->getText());
                return true;
            }
            mSelected = mRows[size_t(index)].id;
            setFocus(true);
            return true;
        }
    return LLPanel::handleMouseDown(x, y, mask);
}

bool LLPanelAeloPeople::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    for (const auto& [box, index] : mHits)
        if (box.pointInRect(x, y) && index >= 0 && index < S32(mRows.size()))
        {
            mSelected = mRows[size_t(index)].id;
            act(mRows[size_t(index)].kind != 0);
            return true;
        }
    return LLPanel::handleDoubleClick(x, y, mask);
}

bool LLPanelAeloPeople::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (listArea().pointInRect(x, y))
    {
        mScroll = llmax(0, mScroll + clicks * 40);
        return true;
    }
    return LLPanel::handleScrollWheel(x, y, clicks);
}

void LLPanelAeloPeople::draw()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now >= mNextRebuild)
    {
        rebuild();
        mNextRebuild = now + 1.;
    }
    const auto c = AeloRPDraw::colors();
    const S32 width = getRect().getWidth(), height = getRect().getHeight();

    // Inside chat there is no title row; the filter follows the segments.
    getChildView("find_people")->setVisible(!mEmbedded);
    {
        const LLRect field(16, height - head() - 58, width - 16, height - head() - 92);
        auto* filter = getChildView("filter");
        if (filter->getRect() != field) filter->setShape(field);
    }
    // Segmented control: sized to each label, with counts.
    S32 x = 19;
    std::vector<std::string> labels;
    for (S32 i = 0; i < 5; ++i)
    {
        std::string label = tabTitles[i];
        if (i < 3) label += " \xC2\xB7 " + std::to_string(mCounts[i]);
        labels.push_back(label);
        auto* segment = getChild<LLButton>(std::string("seg_") + tabs[i]);
        const S32 w = AeloRPDraw::textWidth(label, mTab == tabs[i], false) + 28;
        const LLRect box(x, height - head() - 15, x + w, height - head() - 45);
        if (segment->getRect() != box) segment->setShape(box);
        x += w + 4;
    }
    const LLRect track(16, height - head() - 12, x - 1, height - head() - 48);

    // Place the chosen row's actions before children draw.
    auto* first = getChild<LLButton>("row_first");
    auto* second = getChild<LLButton>("row_second");
    // Visibility is decided first and applied once below: hiding a control
    // that is being pressed or dragged makes it lose the mouse, which broke
    // the volume slider and could swallow clicks.
    bool showFirst = false, showSecond = false, showMute = false, showVolume = false;
    const auto area = listArea();
    mHits.clear();
    S32 y = area.mTop + mScroll;
    std::string section;
    std::vector<std::pair<S32, S32>> layout; // (row index or -1 for a heading, top)
    const auto heightOf = [this](size_t i)
    {
        return mTab == "nearby" && mRows[i].id == mSelected ? rowHeight + 36 : rowHeight;
    };
    for (size_t i = 0; i < mRows.size(); ++i)
    {
        if (mRows[i].section != section)
        {
            section = mRows[i].section;
            layout.emplace_back(-S32(i) - 1, y);
            y -= sectionHeight;
        }
        layout.emplace_back(S32(i), y);
        y -= heightOf(i);
    }
    auto* mute = getChild<LLButton>("row_mute");
    auto* volume = getChild<LLUICtrl>("row_volume");
    const bool card = personCard();
    const bool friendCard = card && LLAvatarTracker::instance().getBuddyInfo(mSelected) != nullptr;
    const LLRect cardBox(8, 12 + cardHeight - 8, width - 8, 12);
    {
        const S32 bw = (cardBox.getWidth() - 24 - 3 * 8) / 4;
        const char* const actions[] = {"card_profile", "card_im", "card_tp_offer", "card_tp_request"};
        for (S32 i = 0; i < 4; ++i)
        {
            auto* control = getChildView(actions[i]);
            const S32 left = cardBox.mLeft + 12 + i * (bw + 8);
            const LLRect box(left, cardBox.mTop - 64, left + bw, cardBox.mTop - 96);
            if (control->getRect() != box) control->setShape(box);
            control->setVisible(card);
        }
        const S32 pw = (cardBox.getWidth() - 24 - 2 * 8) / 3;
        for (S32 i = 0; i < 3; ++i)
        {
            auto* control = getChildView("perm_" + std::to_string(i));
            const S32 left = cardBox.mLeft + 12 + i * (pw + 8);
            const LLRect box(left, cardBox.mTop - 108, left + pw, cardBox.mTop - 140);
            if (control->getRect() != box) control->setShape(box);
            control->setVisible(friendCard);
        }
        // Not friends yet: one button to send a request.
        auto* add = getChildView("card_add_friend");
        const LLRect addBox(cardBox.mLeft + 12, cardBox.mTop - 108, cardBox.mLeft + 12 + 130, cardBox.mTop - 140);
        if (add->getRect() != addBox) add->setShape(addBox);
        const bool showAdd = card && !friendCard && mSelected != gAgent.getID();
        if (add->getVisible() != showAdd) add->setVisible(showAdd);
    }
    const S32 contentHeight = area.mTop + mScroll - y;
    const S32 maxScroll = llmax(0, contentHeight - area.getHeight());
    if (mScroll > maxScroll)
    {
        // Clamp and lay out again next frame.
        mScroll = maxScroll;
    }
    for (const auto& [index, top] : layout)
    {
        if (index < 0 || mRows[size_t(index)].id != mSelected || mRows[size_t(index)].kind == 3) continue;
        const auto& row = mRows[size_t(index)];
        if (top - heightOf(size_t(index)) < area.mBottom || top > area.mTop) break;
        const S32 cy = top - rowHeight / 2;
        if (mTab == "nearby" && row.kind == 0)
        {
            // Turn this person down or mute their voice, right in the row.
            const S32 vy = top - rowHeight - 14;
            mute->setShape(LLRect(area.mRight - 12 - 84, vy + 14, area.mRight - 12, vy - 14));
            showMute = true;
            const LLRect slider(area.mLeft + 60 + 56, vy + 10, area.mRight - 12 - 84 - 16, vy - 10);
            if (volume->getRect() != slider) volume->setShape(slider);
            showVolume = LLVoiceClient::instanceExists();
            if (LLVoiceClient::instanceExists() && !volume->hasMouseCapture())
                volume->setValue(LLVoiceClient::getInstance()->getUserVolume(mSelected));
        }
        const bool group = row.kind == 1, blocked = row.kind == 2;
        const std::string a = group ? "Chat" : blocked ? "Unblock" : "Message";
        const std::string b = group ? "Open" : blocked ? (row.muteType == LLMute::AGENT ? "Profile" : "") : "Profile";
        const S32 wb = b.empty() ? 0 : AeloRPDraw::textWidth(b, false) + 26;
        const S32 wa = AeloRPDraw::textWidth(a, false) + 26;
        S32 right = area.mRight - 12;
        if (wb)
        {
            second->setShape(LLRect(right - wb, cy + 15, right, cy - 15));
            showSecond = true;
            right -= wb + 8;
        }
        first->setShape(LLRect(right - wa, cy + 15, right, cy - 15));
        showFirst = true;
        first->setToolTip(a);
        second->setToolTip(b);
    }

    // Inside chat the panel covers the messages with the chat's own surface.
    if (mEmbedded)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gl_rect_2d(getLocalRect(), c.surface);
    }
    if (first->getVisible() != showFirst) first->setVisible(showFirst);
    if (second->getVisible() != showSecond) second->setVisible(showSecond);
    if (mute->getVisible() != showMute) mute->setVisible(showMute);
    if (volume->getVisible() != showVolume) volume->setVisible(showVolume);
    LLPanel::draw();

    // Header
    if (!mEmbedded)
    {
        AeloRPDraw::text("People", 20, height - 26, c.text, true, 200, 0, false);
        gl_rect_2d(0, height - 52, width, height - 53, c.text % .08f);
        AeloRPDraw::outlined(this, getChild<LLButton>("find_people"), "Find people");
    }
    // Segments
    AurexaProfileDraw::rounded(track, 10.f, c.text % .06f, c.text % .06f);
    for (S32 i = 0; i < 5; ++i)
    {
        auto* segment = getChild<LLButton>(std::string("seg_") + tabs[i]);
        const bool on = mTab == tabs[i];
        const auto& box = segment->getRect();
        if (on) AurexaProfileDraw::rounded(box, 8.f, c.text % .12f, c.text % .12f);
        else if (AeloRPDraw::hovered(this, segment)) AurexaProfileDraw::rounded(box, 8.f, c.text % .06f, c.text % .06f);
        AeloRPDraw::text(labels[size_t(i)], box.getCenterX(), box.getCenterY(), on ? c.text : c.muted, on,
            box.getWidth() - 8, 1, false);
    }
    // Magnifier inside the filter field.
    const auto field = getChild<LLLineEditor>("filter")->getRect();
    AeloRPDraw::icon("search", LLRect(field.mLeft + 10, field.getCenterY() + 8, field.mLeft + 26, field.getCenterY() - 8), c.muted);
    if (getChild<LLLineEditor>("filter")->getText().empty() && !getChild<LLLineEditor>("filter")->hasFocus())
        AeloRPDraw::text("Filter by name", field.mLeft + 34, field.getCenterY(), c.muted, false, field.getWidth() - 44, 0, false);

    // List, clipped to its area.
    {
        LLLocalClipRect clip(area);
        for (const auto& [index, top] : layout)
        {
            if (top < area.mBottom) break;
            if (index < 0)
            {
                if (top - sectionHeight > area.mTop) continue;
                AeloRPDraw::text(mRows[size_t(-index - 1)].section, area.mLeft + 12, top - 20, c.muted, true, 300);
                continue;
            }
            const S32 h = heightOf(size_t(index));
            if (top - h > area.mTop) continue;
            const auto& row = mRows[size_t(index)];
            const LLRect box(area.mLeft, top, area.mRight, top - h);
            mHits.emplace_back(box, index);
            const bool selected = row.id == mSelected;
            S32 mx = 0, my = 0;
            LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
            if (selected) AurexaProfileDraw::rounded(box, 10.f, c.accent % .14f, c.accent % .14f);
            else if (box.pointInRect(mx, my)) AurexaProfileDraw::rounded(box, 10.f, c.text % .06f, c.text % .06f);
            const S32 cy = box.mTop - rowHeight / 2;
            const LLRect circle(box.mLeft + 12, cy + 18, box.mLeft + 48, cy - 18);
            if (row.kind == 3)
            {
                AurexaProfileDraw::ellipse(circle, c.accent % .18f);
                AeloRPDraw::icon("path:c10.5,10.5,6|15,15 20,20", LLRect(circle.getCenterX() - 9, cy + 9, circle.getCenterX() + 9, cy - 9), c.accent, 2.f);
            }
            else if (row.kind == 1)
            {
                // Groups show their insignia in a rounded square, or a coloured initial until it loads.
                LLUUID insignia;
                for (const auto& data : gAgent.mGroups) if (data.mID == row.id) insignia = data.mInsigniaID;
                LLPointer<LLViewerFetchedTexture> picture;
                if (insignia.notNull()) picture = LLViewerTextureManager::getFetchedTexture(insignia, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
                if (picture.notNull() && picture->hasGLTexture())
                    AurexaProfileDraw::rounded(circle, 10.f, LLColor4::white, LLColor4::white, picture.get());
                else
                {
                    AurexaProfileDraw::rounded(circle, 10.f, avatarColor(row.id), avatarColor(row.id));
                    AeloRPDraw::text(initial(row.name), circle.getCenterX(), cy, LLColor4::white, true, 30, 1, false);
                }
                if (gAgent.getGroupID() == row.id)
                {
                    const LLRect badge(circle.mRight - 12, circle.mBottom + 12, circle.mRight + 2, circle.mBottom - 2);
                    AurexaProfileDraw::ellipse(badge, c.surface);
                    LLRect dot(badge);
                    dot.stretch(-2);
                    AurexaProfileDraw::ellipse(dot, c.accent);
                }
            }
            else if (row.kind != 0)
            {
                // Blocked objects keep a coloured initial.
                AurexaProfileDraw::ellipse(circle, avatarColor(row.id));
                AeloRPDraw::text(initial(row.name), circle.getCenterX(), cy, LLColor4::white, true, 30, 1, false);
            }
            else AeloAvatarPortrait::draw(row.id, row.name, circle);
            if (row.status)
            {
                const LLRect ring(circle.mRight - 11, circle.mBottom + 11, circle.mRight + 2, circle.mBottom - 2);
                AurexaProfileDraw::ellipse(ring, c.surface);
                LLRect dot(ring);
                dot.stretch(-2);
                AurexaProfileDraw::ellipse(dot, row.status == 1 ? c.bar : c.warnFill);
            }
            const S32 textRight = selected && first->getVisible() ? first->getRect().mLeft - 8 : box.mRight - 12;
            if (row.kind != 0) AeloRPDraw::text(row.name, box.mLeft + 60, cy + 9, c.text, true, textRight - box.mLeft - 60);
            else AeloAvatarPortrait::name(row.id, row.name, box.mLeft + 60, cy + 9, textRight - box.mLeft - 60, c.text);
            AeloRPDraw::text(row.detail, box.mLeft + 60, cy - 9, c.muted, false, textRight - box.mLeft - 60);
        }
        if (mRows.empty())
        {
            const std::string empty = mTab == "nearby" ? "No one is nearby right now." :
                mTab == "friends" ? "No friends yet. Use Find people to meet someone." :
                mTab == "groups" ? "You are not in any groups yet." :
                mTab == "recent" ? "People you meet show up here." : "You have not blocked anyone.";
            AeloRPDraw::text(empty, area.getCenterX(), area.mTop - 40, c.muted, false, area.getWidth() - 40, 1, false);
        }
    }
    if (mute->getVisible())
    {
        const auto& box = mute->getRect();
        AeloRPDraw::text("Voice", area.mLeft + 60, box.getCenterY(), c.muted, false, 50);
        AeloRPDraw::outlined(this, mute, LLAvatarActions::isVoiceMuted(mSelected) ? "Unmute" : "Mute");
    }
    if (card)
    {
        const auto found = std::find_if(mRows.begin(), mRows.end(), [&](const Row& row) { return row.id == mSelected; });
        const std::string name = found != mRows.end() ? found->name : personName(mSelected);
        gl_rect_2d(cardBox.mLeft, cardBox.mTop + 4, cardBox.mRight, cardBox.mTop + 3, c.text % .08f);
        const LLRect picture(cardBox.mLeft + 12, cardBox.mTop - 6, cardBox.mLeft + 56, cardBox.mTop - 50);
        AeloAvatarPortrait::draw(mSelected, name, picture);
        AeloAvatarPortrait::name(mSelected, name, picture.mRight + 12, picture.getCenterY() + 9, cardBox.getWidth() - 90, c.text);
        LLAvatarName av;
        std::string sub = LLAvatarNameCache::get(mSelected, &av) ? av.getUserName() : std::string();
        const bool online = LLAvatarTracker::instance().isBuddyOnline(mSelected) ||
            (found != mRows.end() && found->status == 1);
        if (friendCard) sub += std::string(" \xC2\xB7 Friend \xC2\xB7 ") + (online ? "online" : "offline");
        AeloRPDraw::text(sub, picture.mRight + 12, picture.getCenterY() - 9, c.muted, false, cardBox.getWidth() - 90);
        const char* const labels[] = {"Profile", "Message", "Offer teleport", "Ask to teleport"};
        const char* const names[] = {"card_profile", "card_im", "card_tp_offer", "card_tp_request"};
        for (S32 i = 0; i < 4; ++i)
        {
            auto* control = getChild<LLButton>(names[i]);
            if (i == 2) AeloRPDraw::primary(this, control, labels[i]);
            else AeloRPDraw::outlined(this, control, labels[i]);
        }
        if (friendCard)
        {
            const S32 rights = LLAvatarTracker::instance().getBuddyInfo(mSelected)->getRightsGrantedTo();
            const S32 grants[] = {LLRelationship::GRANT_ONLINE_STATUS, LLRelationship::GRANT_MAP_LOCATION,
                LLRelationship::GRANT_MODIFY_OBJECTS};
            const char* const permLabels[] = {"Sees me online", "Sees me on map", "Can edit my things"};
            for (S32 i = 0; i < 3; ++i)
            {
                auto* control = getChild<LLButton>("perm_" + std::to_string(i));
                const bool on = (rights & grants[i]) != 0;
                AeloRPDraw::wash(this, control, on, 9.f);
                const auto& b = control->getRect();
                const LLRect sw(b.mLeft + 8, b.getCenterY() + 8, b.mLeft + 36, b.getCenterY() - 8);
                AurexaProfileDraw::rounded(sw, 8.f, on ? c.accent : c.track, on ? c.accent : c.track);
                const S32 knob = on ? sw.mRight - 8 : sw.mLeft + 8;
                AurexaProfileDraw::ellipse(LLRect(knob - 6, sw.getCenterY() + 6, knob + 6, sw.getCenterY() - 6), LLColor4::white);
                AeloRPDraw::text(permLabels[i], sw.mRight + 8, b.getCenterY(), c.text, on, b.getWidth() - 48);
            }
        }
        else if (getChildView("card_add_friend")->getVisible())
        {
            auto* add = getChild<LLButton>("card_add_friend");
            AeloRPDraw::primary(this, add, "Add friend");
            AeloRPDraw::text("Friends can see when you're online and more.", add->getRect().mRight + 12, add->getRect().getCenterY(),
                c.muted, false, cardBox.mRight - add->getRect().mRight - 24);
        }
    }
    // Row actions, drawn over the list.
    if (first->getVisible())
    {
        const auto found = std::find_if(mRows.begin(), mRows.end(), [&](const Row& row) { return row.id == mSelected; });
        if (found != mRows.end())
        {
            const bool group = found->kind == 1, blocked = found->kind == 2;
            AeloRPDraw::outlined(this, first, group ? "Chat" : blocked ? "Unblock" : "Message");
            if (second->getVisible()) AeloRPDraw::outlined(this, second, group ? "Open" : "Profile");
        }
    }
}

LLPanelAeloPeople* LLPanelAeloPeople::create(bool embedded)
{
    auto* panel = new LLPanelAeloPeople(embedded);
    if (!panel->buildFromFile("panel_aelo_people.xml"))
    {
        delete panel;
        return nullptr;
    }
    return panel;
}

// ---------------------------------------------------------------- the window
bool LLFloaterAeloPeople::postBuild()
{
    setBackgroundVisible(false);
    mPanel = LLPanelAeloPeople::create(false);
    if (!mPanel) return false;
    addChild(mPanel);
    mPanel->setShape(getLocalRect());
    mPanel->setFollowsAll();
    return true;
}

void LLFloaterAeloPeople::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    if (mPanel) mPanel->onOpen(key);
}

void LLFloaterAeloPeople::draw()
{
    // Minimized, only the title bar shows; the custom painting would spill out of it.
    if (isMinimized()) { LLFloater::draw(); return; }
    // The redesign's window: one rounded dark card with a thin edge, and the
    // close button in the header row.
    AeloRPDraw::card(getLocalRect(), false, 14.f);
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(width - 44, height - 10, width - 12, height - 42);
        if (close->getRect() != box) close->setShape(box);
    }
    if (mPanel && mPanel->getRect() != getLocalRect()) mPanel->setShape(getLocalRect());
    LLFloater::draw();
}

// ---------------------------------------------------------------- conversations
namespace
{
struct ConversationRow
{
    LLUUID id, avatar;
    std::string name, last, when;
    S32 unread = 0;
    bool nearby = false, group = false, pinned = false;
};

std::vector<ConversationRow> conversationRows(const std::string& filter)
{
    std::vector<ConversationRow> rows;
    auto* container = LLFloaterIMContainer::findInstance();
    if (!container) return rows;
    for (const auto& [id, item] : container->aeloConversations())
    {
        if (!item) continue;
        ConversationRow row;
        row.id = id;
        row.nearby = item->getType() == LLConversationItem::CONV_SESSION_NEARBY;
        row.group = item->getType() == LLConversationItem::CONV_SESSION_GROUP;
        row.name = row.nearby ? std::string("Nearby chat") : item->getDisplayName();
        if (!filter.empty())
        {
            auto lower = row.name;
            LLStringUtil::toLower(lower);
            if (lower.find(filter) == std::string::npos) continue;
        }
        if (!row.nearby && LLIMModel::instanceExists())
        {
            row.unread = LLIMModel::getInstance()->getNumUnread(id);
            row.avatar = LLIMModel::getInstance()->getOtherParticipantID(id);
            if (const auto* session = LLIMModel::getInstance()->findIMSession(id); session && !session->mMsgs.empty())
            {
                const auto& message = session->mMsgs.front();
                row.last = AeloLinkText::readable(message["message"].asString());
                row.when = message["time"].asString();
            }
        }
        if (row.nearby) row.last = "People around you";
        row.pinned = row.nearby || LLPanelAeloConversations::pinned(id);
        rows.push_back(row);
    }
    // Pinned (Nearby first), then unread, then by name.
    std::stable_sort(rows.begin(), rows.end(), [](const ConversationRow& a, const ConversationRow& b)
    {
        if (a.nearby != b.nearby) return a.nearby;
        if (a.pinned != b.pinned) return a.pinned;
        if ((a.unread > 0) != (b.unread > 0)) return a.unread > 0;
        return LLStringUtil::compareInsensitive(a.name, b.name) < 0;
    });
    return rows;
}
}

LLPanelAeloConversations* LLPanelAeloConversations::create(bool rail)
{
    auto* panel = new LLPanelAeloConversations(rail);
    if (!panel->buildFromFile("panel_aelo_conversations.xml"))
    {
        delete panel;
        return nullptr;
    }
    return panel;
}

bool LLPanelAeloConversations::pinned(const LLUUID& session)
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

void LLPanelAeloConversations::setPinned(const LLUUID& session, bool on)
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

bool LLPanelAeloConversations::postBuild()
{
    getChild<LLLineEditor>("conv_filter")->setKeystrokeCallback([](LLLineEditor*, void* data)
    {
        static_cast<LLPanelAeloConversations*>(data)->mScroll = 0;
    }, this);
    return true;
}

const LLPanelAeloConversations::Hit* LLPanelAeloConversations::at(S32 x, S32 y) const
{
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y)) return &*it;
    return nullptr;
}

void LLPanelAeloConversations::open(const LLUUID& session)
{
    if (auto* container = LLFloaterIMContainer::findInstance())
    {
        container->selectConversationPair(session, true, true);
        if (!mRail) container->showAeloOverlay(std::string());
    }
}

bool LLPanelAeloConversations::handleMouseDown(S32 x, S32 y, MASK mask)
{
    // The filter field takes its own clicks.
    if (auto* filter = findChild<LLLineEditor>("conv_filter"); filter && filter->getRect().pointInRect(x, y))
        return LLPanel::handleMouseDown(x, y, mask);
    if (const Hit* hit = at(x, y))
    {
        const Hit chosen = *hit;
        if (chosen.action == "tab_all" || chosen.action == "tab_people" || chosen.action == "tab_groups")
        {
            mTab = chosen.action.substr(4);
            mScroll = 0;
        }
        else if (chosen.action == "jump") LLFloaterReg::toggleInstanceOrBringToFront("aelo_chat_switcher");
        else if (chosen.action == "person") LLAvatarActions::startIM(chosen.id);
        else if (chosen.action == "group") LLGroupActions::startIM(chosen.id);
        else if (chosen.action == "people")
        {
            if (auto* container = LLFloaterIMContainer::findInstance()) container->showAeloOverlay("people");
        }
        else open(chosen.id);
        return true;
    }
    // In the rail, the list is the whole pane: nothing underneath takes clicks.
    return mRail ? true : LLPanel::handleMouseDown(x, y, mask);
}

bool LLPanelAeloConversations::handleMouseUp(S32 x, S32 y, MASK mask)
{
    const bool handled = LLPanel::handleMouseUp(x, y, mask);
    return handled || mRail;
}

bool LLPanelAeloConversations::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    if (at(x, y)) return true;
    const bool handled = LLPanel::handleDoubleClick(x, y, mask);
    return handled || mRail;
}

bool LLPanelAeloConversations::handleHover(S32 x, S32 y, MASK mask)
{
    if (at(x, y)) { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
    const bool handled = LLPanel::handleHover(x, y, mask);
    return handled || mRail;
}

bool LLPanelAeloConversations::handleToolTip(S32 x, S32 y, MASK mask)
{
    const bool handled = LLPanel::handleToolTip(x, y, mask);
    return handled || mRail;
}

bool LLPanelAeloConversations::handleRightMouseDown(S32 x, S32 y, MASK mask)
{
    const Hit* hit = at(x, y);
    if (!hit || hit->action != "row" || !LLMenuGL::sMenuContainer)
        return mRail || LLPanel::handleRightMouseDown(x, y, mask);
    const LLUUID session = hit->id;
    auto* menu = dynamic_cast<LLContextMenu*>(mMenu.get());
    if (!menu)
    {
        LLContextMenu::Params params;
        params.name("aelo_conversation_row_menu");
        menu = LLUICtrlFactory::create<LLContextMenu>(params);
        LLMenuGL::sMenuContainer->addChild(menu);
        mMenu = menu->getHandle();
    }
    menu->deleteAllChildren();
    const auto item = [menu](const std::string& label, std::function<void()> fn)
    {
        LLMenuItemCallGL::Params params;
        params.name(label);
        params.label(label);
        auto* entry = LLUICtrlFactory::create<LLMenuItemCallGL>(params);
        entry->setClickCallback([fn](LLUICtrl*, const LLSD&) { fn(); });
        menu->addChild(entry);
    };
    item("Open", [this, session] { open(session); });
    if (session.notNull())
    {
        const bool on = pinned(session);
        item(on ? "Unpin" : "Pin to the top", [session, on] { setPinned(session, !on); });
    }
    LLMenuGL::showPopup(this, menu, x, y);
    return true;
}

bool LLPanelAeloConversations::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    mScroll = llmax(0, mScroll + clicks * 40);
    return true;
}

void LLPanelAeloConversations::draw()
{
    const auto c = AeloRPDraw::colors();
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gl_rect_2d(getLocalRect(), c.surface);
    if (mRail) gl_rect_2d(width - 1, height, width, 0, c.text % .08f); // the edge toward the messages
    mHits.clear();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);

    // Rail header: "Chats" and the jump button.
    S32 top = height;
    if (mRail)
    {
        AeloRPDraw::text("Chats", 16, height - 22, c.text, true, width - 120, 0, false);
        const std::string label = "Jump  Ctrl+J";
        const S32 w = AeloRPDraw::textWidth(label, true) + 20;
        const LLRect jump(width - 12 - w, height - 10, width - 12, height - 34);
        const bool over = jump.pointInRect(mx, my);
        AurexaProfileDraw::rounded(jump, 10.f, c.text % (over ? .12f : .06f), c.text % (over ? .12f : .06f));
        AeloRPDraw::text(label, jump.getCenterX(), jump.getCenterY(), c.text, true, w, 1);
        mHits.push_back({jump, LLUUID::null, "jump"});
        top = height - 40;
    }

    auto* filter = getChild<LLLineEditor>("conv_filter");
    const LLRect field(12, top - 8, width - 12, top - 40);
    if (filter->getRect() != field) filter->setShape(field);
    LLPanel::draw();
    AeloRPDraw::icon("search", LLRect(field.mLeft + 10, field.getCenterY() + 8, field.mLeft + 26, field.getCenterY() - 8), c.muted);
    if (filter->getText().empty() && !filter->hasFocus())
        AeloRPDraw::text("Find a conversation", field.mLeft + 34, field.getCenterY(), c.muted, false, field.getWidth() - 44, 0, false);
    top = field.mBottom;

    // All / People / Groups.
    if (mRail)
    {
        const LLRect strip(12, top - 8, width - 12, top - 38);
        AurexaProfileDraw::rounded(strip, 10.f, c.text % .05f, c.text % .05f);
        const std::array<std::pair<const char*, const char*>, 3> tabs{{{"all", "All"}, {"people", "People"}, {"groups", "Groups"}}};
        for (size_t i = 0; i < tabs.size(); ++i)
        {
            const S32 left = strip.mLeft + 3 + S32(i) * (strip.getWidth() - 6) / 3;
            const S32 right = strip.mLeft + 3 + S32(i + 1) * (strip.getWidth() - 6) / 3;
            const LLRect tab(left, strip.mTop - 3, right, strip.mBottom + 3);
            const bool on = mTab == tabs[i].first;
            if (on) AurexaProfileDraw::rounded(tab, 8.f, c.accent % .22f, c.accent % .22f);
            else if (tab.pointInRect(mx, my)) AurexaProfileDraw::rounded(tab, 8.f, c.text % .06f, c.text % .06f);
            AeloRPDraw::text(tabs[i].second, tab.getCenterX(), tab.getCenterY(), on ? c.text : c.muted, true, tab.getWidth() - 6, 1);
            mHits.push_back({tab, LLUUID::null, std::string("tab_") + tabs[i].first});
        }
        top = strip.mBottom;
    }

    std::string query = filter->getText();
    LLStringUtil::toLower(query);
    LLStringUtil::trim(query);

    // What to list: open chats (All, People and Groups each take their kind),
    // then, in People and Groups, everyone and every group you can start one with.
    std::vector<Entry> entries;
    {
        const auto rows = conversationRows(query);
        const bool sections = mRail && query.empty();
        for (const auto& row : rows)
        {
            if (mTab == "people" && (row.nearby || row.group)) continue;
            if (mTab == "groups" && !row.group) continue;
            Entry entry;
            entry.action = "row";
            entry.id = row.id;
            entry.avatar = row.group ? LLUUID::null : row.avatar;
            entry.name = row.name;
            entry.detail = row.last;
            entry.when = row.when;
            entry.unread = row.unread;
            entry.nearby = row.nearby;
            entry.group = row.group;
            entry.section = !sections ? std::string() : mTab == "all" ? (row.pinned ? "PINNED" : "RECENT") :
                            mTab == "people" ? "CHATS" : "GROUP CHATS";
            if (!mRail) entry.section.clear();
            entries.push_back(entry);
        }
        if (mRail && mTab != "all")
            for (auto& extra : people(query)) entries.push_back(extra);
    }

    const LLRect area(6, top - 6, width - 6, 6);
    const S32 rowHeight = mRail ? 54 : 56, sectionHeight = mRail ? 26 : 0;
    S32 content = 0;
    {
        std::string section;
        for (const auto& entry : entries)
        {
            if (!entry.section.empty() && entry.section != section) { content += sectionHeight; section = entry.section; }
            content += entry.action == "people" ? 40 : rowHeight;
        }
    }
    mScroll = llclamp(mScroll, 0, llmax(0, content - area.getHeight()));
    const auto selected = LLFloaterIMContainer::findInstance() ? LLFloaterIMContainer::findInstance()->getSelectedSession() : LLUUID::null;
    LLLocalClipRect clip(area);
    S32 y = area.mTop + mScroll;
    std::string section;
    for (const auto& entry : entries)
    {
        if (!entry.section.empty() && entry.section != section)
        {
            section = entry.section;
            if (y - sectionHeight <= area.mTop && y >= area.mBottom)
                AeloRPDraw::text(section, area.mLeft + 10, y - sectionHeight / 2 - 2, c.muted, true, area.getWidth() - 20);
            y -= sectionHeight;
        }
        const S32 h = entry.action == "people" ? 40 : rowHeight;
        const LLRect box(area.mLeft, y, area.mRight, y - h);
        y -= h;
        if (box.mBottom > area.mTop) continue;
        if (box.mTop < area.mBottom) break;
        LLRect visible = box;
        visible.intersectWith(area);
        mHits.push_back({visible, entry.action == "person" ? entry.avatar : entry.id, entry.action});
        const bool over = visible.pointInRect(mx, my);
        if (entry.action == "people")
        {
            // A plain link-like row to everyone else.
            AurexaProfileDraw::rounded(box, 10.f, c.text % (over ? .08f : .04f), c.text % (over ? .08f : .04f));
            AeloRPDraw::text(entry.name, box.getCenterX(), box.getCenterY(), c.accent, true, box.getWidth() - 20, 1);
            continue;
        }
        if (entry.action == "row" && entry.id == selected)
        {
            // Halo: the highlight slides from the last chat to this one.
            if (!mSelectPlaced) { mSelectTop.snap(F32(box.mTop)); mSelectPlaced = true; }
            AeloMotion::step(mSelectTop, F32(box.mTop), AeloMotion::snappy);
            const S32 top = ll_round(mSelectTop.value);
            AurexaProfileDraw::rounded(LLRect(box.mLeft, top, box.mRight, top - box.getHeight()), 10.f, c.accent % .16f, c.accent % .16f);
        }
        else if (over) AurexaProfileDraw::rounded(box, 10.f, c.text % .06f, c.text % .06f);
        const S32 cy = box.getCenterY();
        const LLRect circle(box.mLeft + 10, cy + 18, box.mLeft + 46, cy - 18);
        if (entry.nearby)
        {
            AurexaProfileDraw::rounded(circle, 11.f, c.accent % .25f, c.accent % .25f);
            AeloRPDraw::icon("today", LLRect(circle.getCenterX() - 9, cy + 9, circle.getCenterX() + 9, cy - 9), c.text);
        }
        else if (entry.avatar.notNull()) AeloAvatarPortrait::draw(entry.avatar, entry.name, circle);
        else
        {
            // Groups: a rounded square with their initial, as in the mockup.
            AurexaProfileDraw::rounded(circle, 11.f, avatarColor(entry.id), avatarColor(entry.id));
            AeloRPDraw::text(initial(entry.name), circle.getCenterX(), cy, LLColor4::white, true, 30, 1, false);
        }
        if (entry.online)
        {
            const LLRect dot(circle.mRight - 10, circle.mBottom + 10, circle.mRight, circle.mBottom);
            AurexaProfileDraw::ellipse(dot, c.surface);
            LLRect inner = dot;
            inner.stretch(-2);
            AurexaProfileDraw::ellipse(inner, c.good);
        }
        S32 right = box.mRight - 10;
        if (entry.unread > 0)
        {
            const std::string count = entry.unread > 99 ? std::string("99+") : std::to_string(entry.unread);
            const S32 w = llmax(20, AeloRPDraw::textWidth(count, true) + 12);
            const LLRect badge(right - w, cy - 1, right, cy - 19);
            AurexaProfileDraw::rounded(badge, 9.f, c.bad, c.bad);
            AeloRPDraw::text(count, badge.getCenterX(), badge.getCenterY(), LLColor4::white, true, w, 1);
        }
        std::string when = entry.when;
        if (when.size() > 5 && when.find(' ') != std::string::npos) when = when.substr(when.rfind(' ') + 1); // the time only
        if (entry.action != "row" && over)
        {
            // Starting a chat is one click; say so where the time would be.
            when = "Message";
        }
        if (!when.empty()) AeloRPDraw::text(when, right, cy + 9, entry.action != "row" ? c.accent : c.muted, entry.action != "row", 70, 2);
        const S32 nameRight = right - (when.empty() ? 0 : AeloRPDraw::textWidth(when, entry.action != "row") + 8);
        const S32 textLeft = box.mLeft + 56;
        if (entry.avatar.notNull()) AeloAvatarPortrait::name(entry.avatar, entry.name, textLeft, cy + 9, nameRight - textLeft, c.text);
        else AeloRPDraw::text(entry.name, textLeft, cy + 9, c.text, true, nameRight - textLeft);
        const S32 lastRight = right - (entry.unread > 0 ? 30 : 0);
        AeloRPDraw::text(entry.detail, textLeft, cy - 10, entry.unread > 0 ? c.text : c.muted, false, lastRight - textLeft);
    }
    if (entries.empty())
        AeloRPDraw::text(query.empty() ? "No conversations yet. Message someone from People." : "Nothing matches.", area.getCenterX(),
            area.mTop - 40, c.muted, false, area.getWidth() - 30, 1, false);
}

// People: friends online and people nearby. Groups: every group you are in.
// Ones you already have a chat with are listed as that chat instead.
std::vector<LLPanelAeloConversations::Entry> LLPanelAeloConversations::people(const std::string& query)
{
    const std::string key = mTab + "\n" + query;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (key == mExtraKey && now < mExtraAt) return mExtra;
    mExtraKey = key;
    mExtraAt = now + 1.5;
    mExtra.clear();
    std::set<LLUUID> chatting;
    if (auto* container = LLFloaterIMContainer::findInstance())
        for (const auto& [id, item] : container->aeloConversations())
        {
            chatting.insert(id);
            if (LLIMModel::instanceExists()) chatting.insert(LLIMModel::getInstance()->getOtherParticipantID(id));
        }
    const auto matches = [&query](const std::string& name)
    {
        auto lower = name;
        LLStringUtil::toLower(lower);
        return query.empty() || lower.find(query) != std::string::npos;
    };
    const auto nameOf = [](const LLUUID& id)
    {
        LLAvatarName name;
        return LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : std::string();
    };
    if (mTab == "people")
    {
        // Friends who are online.
        LLAvatarTracker::buddy_map_t buddies;
        LLAvatarTracker::instance().copyBuddyList(buddies);
        std::vector<Entry> online;
        for (const auto& [id, relationship] : buddies)
        {
            if (chatting.count(id) || !relationship || !relationship->isOnline()) continue;
            const std::string name = nameOf(id);
            if (name.empty() || !matches(name)) continue;
            Entry entry;
            entry.section = "FRIENDS ONLINE";
            entry.action = "person";
            entry.avatar = id;
            entry.name = name;
            entry.detail = "Online";
            entry.online = true;
            online.push_back(entry);
        }
        std::sort(online.begin(), online.end(), [](const Entry& a, const Entry& b) { return LLStringUtil::compareInsensitive(a.name, b.name) < 0; });
        if (query.empty() && online.size() > 25) online.resize(25);
        mExtra.insert(mExtra.end(), online.begin(), online.end());
        // People around you.
        uuid_vec_t ids;
        std::vector<LLVector3d> positions;
        LLWorld::getInstance()->getAvatars(&ids, &positions, gAgent.getPositionGlobal(), 96.f);
        std::vector<std::pair<F64, Entry>> nearby;
        for (size_t i = 0; i < ids.size(); ++i)
        {
            if (ids[i] == gAgentID || chatting.count(ids[i]) || buddies.count(ids[i])) continue;
            const std::string name = nameOf(ids[i]);
            if (name.empty() || !matches(name)) continue;
            const F64 metres = i < positions.size() ? (positions[i] - gAgent.getPositionGlobal()).magVec() : 0.;
            Entry entry;
            entry.section = "NEARBY";
            entry.action = "person";
            entry.avatar = ids[i];
            entry.name = name;
            entry.detail = std::to_string(S32(metres + .5)) + " m away";
            nearby.emplace_back(metres, entry);
        }
        std::sort(nearby.begin(), nearby.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& [distance, entry] : nearby) mExtra.push_back(entry);
        Entry all;
        all.section = "EVERYONE";
        all.action = "people";
        all.name = "All friends, nearby and blocked \xE2\x80\xBA";
        mExtra.push_back(all);
    }
    else if (mTab == "groups")
    {
        std::vector<Entry> groups;
        for (const auto& group : gAgent.mGroups)
        {
            if (chatting.count(group.mID) || !matches(group.mName)) continue;
            Entry entry;
            entry.section = "YOUR GROUPS";
            entry.action = "group";
            entry.id = group.mID;
            entry.name = group.mName;
            entry.detail = "Start a group chat";
            entry.group = true;
            groups.push_back(entry);
        }
        std::sort(groups.begin(), groups.end(), [](const Entry& a, const Entry& b) { return LLStringUtil::compareInsensitive(a.name, b.name) < 0; });
        mExtra.insert(mExtra.end(), groups.begin(), groups.end());
    }
    return mExtra;
}
