/** Halo: Search everything. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelosearcheverything.h"
#include "llaeloavatarportrait.h"
#include "llaelofriendsonly.h"
#include "llaelogoto.h"
#include "llaeloitemdraw.h"
#include "llaelomotion.h"
#include "llaelosearchtext.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llaurexarlv.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llcallingcard.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "lleventtimer.h"
#include "llfloateraelosettings.h"
#include "llfloateraurexarp.h" // AeloRPDraw: theme colours and drawing
#include "llfloaterreg.h"
#include "llfloaterworldmap.h"
#include "llgroupactions.h"
#include "llinventorybridge.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llpaneldirbrowser.h"
#include "llparcel.h"
#include "llqueryflags.h"
#include "llremoteparcelrequest.h"
#include "llrender2dutils.h"
#include "llrptoolcatalog.h"
#include "llsdutil.h"
#include "llteleporthistory.h"
#include "llui.h"
#include "lluri.h"
#include "llurldispatcher.h"
#include "llviewerinventory.h"
#include "llviewerregion.h"
#include "llweb.h"
#include "llworldmap.h"
#include "llworldmapmessage.h"
#include "message.h"
#include <set>
#include <string_view>

namespace
{
using Picture = AeloItemIcons::Picture;
constexpr S32 rowHeight = 46, rowStep = rowHeight + 2, headHeight = 26, perGroup = 4, most = 60;
const char* const groupTitles[] = {"GO", "YOUR PLACES", "FRIENDS", "YOUR GROUPS", "YOUR INVENTORY", "TOOLS", "SETTINGS",
    "PLACES IN SECOND LIFE", "GROUPS IN SECOND LIFE", "PEOPLE IN SECOND LIFE"};
const char* const chipLabels[] = {"All", "Friends", "Places", "Groups", "People", "Inventory", "Tools", "Settings"};

std::string lower(std::string text)
{
    LLStringUtil::toLower(text);
    return text;
}
bool contains(const std::string& text, const std::string& wanted) { return lower(text).find(wanted) != std::string::npos; }
bool placesHidden() { return AurexaRLV::blocked("showloc"); }

// Studio is a toggle command on the dock. Search should always open it,
// even when it is already visible behind another window.
const char* searchWindow(const RPToolCatalog::Tool& tool)
{
    return std::string_view(tool.id) == "aurexa_theme" ? tool.id : tool.floater;
}

// 12345 as 12,345.
std::string grouped(S64 number)
{
    std::string text = std::to_string(llmax<S64>(0, number));
    for (S32 at = S32(text.size()) - 3; at > 0; at -= 3) text.insert(size_t(at), ",");
    return text;
}

void showOnMap(const LLVector3d& where)
{
    if (placesHidden() || AurexaRLV::blocked("showworldmap")) { LLAeloGoTo::tip("The map is blocked right now (RLV)."); return; }
    if (auto* map = LLFloaterReg::showTypedInstance<LLFloaterWorldMap>("world_map")) map->trackLocation(where);
}
void arrive(const LLVector3d& where, bool map)
{
    if (map) { showOnMap(where); return; }
    if (AurexaRLV::blocked("tploc")) { LLAeloGoTo::tip("Teleporting is blocked right now (RLV)."); return; }
    gAgent.teleportViaLocation(where);
}

// Goes to a spot in a region by its name, or shows it on the map.
void visitRegion(const std::string& name, const LLVector3& spot, bool map)
{
    const auto go = [spot, map](const LLVector3d& corner) { arrive(corner + LLVector3d(spot), map); };
    if (const auto* sim = LLWorldMap::instance().simInfoFromName(name))
    {
        if (sim->isDown()) LLAeloGoTo::tip(sim->getName() + " is offline right now.");
        else go(sim->getGlobalOrigin());
        return;
    }
    const auto found = std::make_shared<bool>(false);
    LLWorldMapMessage::instance().sendNamedRegionRequest(name, [found, go](U64 handle, const std::string&, const LLUUID&, bool)
    {
        if (*found) return;
        *found = true;
        go(from_region_handle(handle));
    }, std::string(), false);
    LLEventTimer::run_after(8.f, [found, name]
    {
        if (*found) return;
        *found = true;
        LLAeloGoTo::tip("There is no region called \xE2\x80\x9C" + name + "\xE2\x80\x9D. Check the spelling.");
    });
}

// Where the places Second Life answered with are. Asked for once each.
struct Parcels final : public LLRemoteParcelInfoObserver
{
    struct One { std::string region; LLVector3d at; bool known = false; };
    std::map<LLUUID, One> all;
    LLUUID going;
    bool map = false;

    void need(const LLUUID& id)
    {
        if (id.isNull() || all.count(id)) return;
        all[id];
        request(id);
    }
    void visit(const LLUUID& id, bool onMap)
    {
        if (const auto at = all.find(id); at != all.end() && at->second.known) { arrive(at->second.at, onMap); return; }
        going = id;
        map = onMap;
        all[id];
        request(id);
        LLEventTimer::run_after(8.f, [this, id]
        {
            if (going != id) return;
            going.setNull();
            LLAeloGoTo::tip("Second Life didn't say where that place is. Try again in a moment.");
        });
    }
    void request(const LLUUID& id)
    {
        LLRemoteParcelInfoProcessor::instance().addObserver(id, this);
        LLRemoteParcelInfoProcessor::instance().sendParcelInfoRequest(id);
    }
    void processParcelInfo(const LLParcelData& data) override
    {
        auto& one = all[data.parcel_id];
        one.region = data.sim_name;
        one.at.set(data.global_x, data.global_y, data.global_z);
        one.known = true;
        if (going != data.parcel_id) return;
        going.setNull();
        arrive(one.at, map);
    }
    void setParcelID(const LLUUID&) override {}
    void setErrorStatus(S32, const std::string&) override {}
};
Parcels& parcels()
{
    static auto* one = new Parcels; // answers may come at any time, so it stays
    return *one;
}
}

void LLFloaterAeloSearchEverything::show()
{
    LLFloaterReg::showInstance("aelo_search_everything", LLSD(), true);
}

LLFloaterAeloSearchEverything::Show LLFloaterAeloSearchEverything::chipOf(Kind kind)
{
    switch (kind)
    {
        case Kind::Place: case Kind::AllPlaces: return Show::Places;
        case Kind::Person: return Show::Friends;
        case Kind::Group: case Kind::AllGroups: return Show::Groups;
        case Kind::AllPeople: return Show::People;
        case Kind::Inventory: return Show::Inventory;
        case Kind::Tool: return Show::Tools;
        case Kind::Setting: return Show::Settings;
        default: return Show::All;
    }
}

bool LLFloaterAeloSearchEverything::postBuild()
{
    mQuery = getChild<LLLineEditor>("query");
    // Enter in the box acts on the chosen result.
    mQuery->setCommitOnFocusLost(false);
    mQuery->setCommitCallback([this](LLUICtrl*, const LLSD&) { run(size_t(llmax(0, mSelected))); });
    return true;
}

void LLFloaterAeloSearchEverything::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mOpen.spring.snap(0.f);
    mOpen.show(true);
    mSelected = 0;
    mScroll.snap(mScrollTo = 0.f);
    mLastQuery = "\x01";
    mShow = key.isMap() && key["show"].asString() == "friends" ? Show::Friends : Show::All;
    if (mQuery)
    {
        if (key.isMap() && key.has("query")) mQuery->setText(key["query"].asString());
        mQuery->selectAll();
        mQuery->setFocus(true);
    }
}

void LLFloaterAeloSearchEverything::choose(Show what)
{
    mShow = what;
    mLastQuery = "\x01";
    if (mQuery) mQuery->setFocus(true);
}

// A link or a place written out: the first row goes there.
void LLFloaterAeloSearchEverything::direct(const std::string& text)
{
    const auto typed = AeloSearchText::read(text);
    const auto place = [this](const std::string& region, const LLVector3& at)
    {
        if (placesHidden()) return;
        mLocal.push_back({Kind::Direct, "Go to " + region, llformat("Region (%d, %d, %d)", ll_round(at.mV[VX]), ll_round(at.mV[VY]), ll_round(at.mV[VZ])),
            "Teleport", [region, at] { visitRegion(region, at, false); }, Picture::Landmark, LLUUID::null, "Map", [region, at] { visitRegion(region, at, true); }});
    };
    mLink = typed.what != AeloSearchText::What::Words;
    const std::string link = typed.text;
    switch (typed.what)
    {
        case AeloSearchText::What::Place:
            place(typed.region, LLVector3(typed.spot[0], typed.spot[1], typed.spot[2]));
            return;
        case AeloSearchText::What::Web:
            mLocal.push_back({Kind::Direct, link, "Web page", "Open", [link] { LLWeb::loadURL(link); }, Picture::Web, LLUUID::null,
                "In my browser", [link] { LLWeb::loadURLExternal(link); }});
            return;
        case AeloSearchText::What::Link:
        {
            const LLSLURL url(link);
            const bool here = url.getGrid() == LLGridManager::getInstance()->getGridId();
            if (url.getType() == LLSLURL::LOCATION && here && lower(link).rfind("hop://", 0) != 0) { place(url.getRegion(), url.getPosition()); return; }
            if (url.getType() == LLSLURL::APP && here)
            {
                const LLSD path = url.getAppPath();
                const std::string what = url.getAppCmd();
                const bool about = path.size() == 2 && LLUUID::validate(path[0].asString()) && path[1].asString() == "about";
                const LLUUID id = about ? path[0].asUUID() : LLUUID::null;
                if (about && what == "agent")
                    mLocal.push_back({Kind::Direct, "Open this person's profile", "Second Life link", "Profile", [id] { LLAvatarActions::showProfile(id); },
                        Picture::Person, LLUUID::null, "Chat", [id] { LLAvatarActions::startIM(id); }});
                else if (about && what == "group")
                    mLocal.push_back({Kind::Direct, "Open this group", "Second Life link", "Open", [id] { LLGroupActions::show(id); }, Picture::Group});
                else
                    mLocal.push_back({Kind::Direct, "Open this link", link, "Open", [link]
                        { LLURLDispatcher::dispatch(link, LLCommandHandler::NAV_TYPE_CLICKED, nullptr, false); }, Picture::Web});
                return;
            }
            // Other grids and the rarer kinds are the Go to window's to explain.
            mLocal.push_back({Kind::Direct, "Check this link", link, "Open", [link] { LLAeloGoTo::open(link); }, Picture::Landmark});
            return;
        }
        default: return;
    }
}

void LLFloaterAeloSearchEverything::search()
{
    mLocal.clear();
    const std::string typed = AeloSearchText::trimmed(mQuery ? mQuery->getText() : std::string());
    const std::string wanted = lower(typed);
    const size_t cap = size_t(most);
    direct(typed);
    if (mLink) return; // nothing else is meant by a link

    // Places: landmarks first, then where you have been.
    if (wants(Show::Places) && !placesHidden())
    {
        size_t added = 0;
        if (typed.empty())
            if (const std::string link = LLAeloGoTo::copiedLink(); !link.empty())
            {
                direct(link);
                mLink = false;
                if (!mLocal.empty()) mLocal.back().detail += "  \xC2\xB7  from the link you copied";
            }
        if (wanted.size() >= 2 && !AurexaRLV::blocked("showinv"))
        {
            LLInventoryModel::cat_array_t folders;
            LLInventoryModel::item_array_t items;
            LLIsType landmarks(LLAssetType::AT_LANDMARK);
            gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, landmarks);
            for (const auto& item : items)
            {
                if (added >= cap) break;
                if (!item || !contains(item->getName(), wanted)) continue;
                const LLUUID asset = item->getAssetUUID(), id = item->getUUID();
                mLocal.push_back({Kind::Place, item->getName(), "Landmark", "Teleport", [asset] { gAgent.teleportViaLandmark(asset); },
                    Picture::Landmark, LLUUID::null, "Map", [id]
                    {
                        if (placesHidden() || AurexaRLV::blocked("showworldmap")) return;
                        if (auto* map = LLFloaterReg::showTypedInstance<LLFloaterWorldMap>("world_map")) map->trackLandmark(id);
                    }});
                ++added;
            }
        }
        const auto& history = LLTeleportHistory::getInstance()->getItems();
        const size_t limit = typed.empty() ? size_t(8) : cap;
        std::set<std::string> listed;
        for (S32 i = S32(history.size()) - 1; i >= 0 && added < limit; --i)
        {
            const auto& place = history[size_t(i)];
            if (place.mTitle.empty() || (!wanted.empty() && !contains(place.mTitle, wanted)) || !listed.insert(place.mTitle).second) continue;
            const LLVector3d at = place.mGlobalPos;
            mLocal.push_back({Kind::Place, place.mTitle, "Where you have been", "Teleport", [i] { LLTeleportHistory::getInstance()->goToItem(i); },
                Picture::Landmark, LLUUID::null, "Map", [at] { showOnMap(at); }});
            ++added;
        }
    }
    // Friends only: by display or user name, whoever is online first. The
    // Friends chip lists them all before anything is typed.
    if ((wants(Show::Friends) || mShow == Show::People) && (wanted.size() >= 2 || mShow == Show::Friends))
    {
        LLCollectAllBuddies buddies;
        LLAvatarTracker::instance().applyFunctor(buddies);
        for (const auto* list : {&buddies.mOnline, &buddies.mOffline})
        {
            const bool online = list == &buddies.mOnline;
            std::vector<Result> some;
            for (const auto& [id, legacy] : *list)
            {
                LLAvatarName name;
                const bool known = LLAvatarNameCache::get(id, &name);
                const std::string display = known ? name.getDisplayName() : legacy;
                if (!wanted.empty() && !contains(display, wanted) && !contains(legacy, wanted) && !(known && contains(name.getAccountName(), wanted))) continue;
                const LLUUID person = id;
                some.push_back({Kind::Person, display, online ? "Online now" : "Offline", "Chat", [person] { LLAvatarActions::startIM(person); },
                    Picture::Person, person, "Profile", [person] { LLAvatarActions::showProfile(person); }});
            }
            std::sort(some.begin(), some.end(), [](const Result& a, const Result& b) { return LLStringUtil::compareInsensitive(a.title, b.title) < 0; });
            mLocal.insert(mLocal.end(), std::make_move_iterator(some.begin()), std::make_move_iterator(some.end()));
        }
    }
    // Groups you are in.
    if (wants(Show::Groups) && (wanted.size() >= 2 || mShow == Show::Groups))
    {
        std::vector<const LLGroupData*> some;
        for (const auto& group : gAgent.mGroups) if (wanted.empty() || contains(group.mName, wanted)) some.push_back(&group);
        std::sort(some.begin(), some.end(), [](const LLGroupData* a, const LLGroupData* b) { return LLStringUtil::compareInsensitive(a->mName, b->mName) < 0; });
        for (const auto* group : some)
        {
            const LLUUID id = group->mID;
            mLocal.push_back({Kind::Group, group->mName, "You are a member", "Chat", [id] { LLGroupActions::startIM(id); },
                Picture::Group, id, "About", [id] { LLGroupActions::show(id); }});
        }
    }
    if (wanted.size() < 2)
    {
        // Before typing: a few handy tools to start from.
        if (wants(Show::Tools))
            for (const char* id : {"aelo_outfits", "aelo_inventory_flow", "aelo_photo_studio", "aurexa_theme", "aelo_settings"})
                for (const auto& tool : RPToolCatalog::tools)
                    if (const char* target = searchWindow(tool); target && std::string_view(target) == id)
                    {
                        const std::string floater = target;
                        mLocal.push_back({Kind::Tool, tool.title, "Tool", "Open", [floater] { LLFloaterReg::showInstance(floater); }, Picture::Tool});
                        break;
                    }
        return;
    }
    // Inventory: wear what can be worn, open the rest.
    if (wants(Show::Inventory) && !AurexaRLV::blocked("showinv"))
    {
        struct Named final : public LLInventoryCollectFunctor
        {
            std::string wanted;
            size_t found = 0, cap = 0;
            bool operator()(LLInventoryCategory*, LLInventoryItem* item) override
            {
                if (!item || found >= cap || item->getType() == LLAssetType::AT_LANDMARK || item->getIsLinkType()) return false;
                if (!contains(item->getName(), wanted)) return false;
                ++found;
                return true;
            }
        } named;
        named.wanted = wanted;
        named.cap = cap;
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t items;
        gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, named);
        for (const auto& item : items)
        {
            if (!item) continue;
            const LLUUID id = item->getUUID();
            const auto type = item->getType();
            const bool worn = get_is_item_worn(id);
            const bool wearable = type == LLAssetType::AT_CLOTHING || type == LLAssetType::AT_BODYPART || type == LLAssetType::AT_OBJECT;
            const auto picture = AeloItemDraw::pictureOf(item.get());
            const std::string name = item->getName();
            mLocal.push_back({Kind::Inventory, name, std::string(AeloItemIcons::faces[size_t(picture)].word) + (worn ? "  \xC2\xB7  wearing" : ""),
                wearable ? (worn ? "Take off" : "Wear") : "Open", [id, type, wearable, worn]
                {
                    if (!wearable) LLInvFVBridgeAction::doAction(type, id, &gInventory);
                    else if (worn) LLAppearanceMgr::instance().removeItemFromAvatar(id);
                    else LLAppearanceMgr::instance().wearItemOnAvatar(id, true, false);
                }, picture, id, "Show", [name]
                { LLFloaterReg::showInstance("aelo_inventory_flow", LLSD().with("search", name), true); }});
        }
    }
    // Tools, by name or keyword.
    if (wants(Show::Tools))
    {
        size_t added = 0;
        for (const auto& tool : RPToolCatalog::tools)
        {
            if (added >= cap) break;
            const char* target = searchWindow(tool);
            if (!target && !tool.menuAction) continue;
            if (!contains(tool.title, wanted) && !(tool.keywords && contains(tool.keywords, wanted))) continue;
            ++added;
            if (std::string(tool.id) == "aelo_friends_only")
            {
                const bool on = AeloFriendsOnly::on();
                mLocal.push_back({Kind::Tool, tool.title, on ? "On: everyone else is hidden in-world" : "Show only your friends in-world", on ? "Turn off" : "Turn on",
                    [] { AeloFriendsOnly::toggle(); }, Picture::Person});
                continue;
            }
            if (!target)
            {
                const std::string name = tool.menuAction;
                const auto* enabled = tool.menuEnable ? LLUICtrl::EnableCallbackRegistry::getValue(tool.menuEnable) : nullptr;
                if (!LLUICtrl::CommitCallbackRegistry::getValue(name) || (enabled && !(*enabled)(this, LLSD()))) continue;
                mLocal.push_back({Kind::Tool, tool.title, "Tool", "Open", [name]
                    { if (const auto* action = LLUICtrl::CommitCallbackRegistry::getValue(name)) (*action)(nullptr, LLSD()); }, Picture::Tool});
                continue;
            }
            const std::string floater = target;
            mLocal.push_back({Kind::Tool, tool.title, "Tool", "Open", [floater] { LLFloaterReg::showInstance(floater); }, Picture::Tool});
        }
    }
    // Settings: opens Preferences at the section that shows it.
    if (wants(Show::Settings))
        for (const auto& match : aeloSearchSettings(wanted, cap))
        {
            const std::string section = match.section;
            mLocal.push_back({Kind::Setting, match.label, match.detail.empty() ? std::string("Setting") : match.detail,
                "Open", [section] { LLFloaterReg::showInstance("aelo_settings", LLSD(section), true); }, Picture::Setting});
        }
}

// Asks Second Life itself, once the typing has paused.
void LLFloaterAeloSearchEverything::ask(const std::string& text)
{
    LLMessageSystem* msg = gMessageSystem;
    if (!msg || !gAgent.getRegion()) return;
    mGiveUpAt = LLFrameTimer::getElapsedSeconds() + 10.;
    const bool mature = gAgent.canAccessMature(), adult = gAgent.canAccessAdult();
    if (wants(Show::Places) && !placesHidden())
    {
        mPlacesQuery.generate();
        ++mWaiting;
        msg->newMessage("DirPlacesQuery");
        msg->nextBlock("AgentData");
        msg->addUUID("AgentID", gAgent.getID());
        msg->addUUID("SessionID", gAgent.getSessionID());
        msg->nextBlock("QueryData");
        msg->addUUID("QueryID", mPlacesQuery);
        msg->addString("QueryText", text);
        msg->addU32("QueryFlags", DFQ_INC_PG | (mature ? DFQ_INC_MATURE : 0) | (adult ? DFQ_INC_ADULT : 0) | DFQ_DWELL_SORT);
        msg->addS8("Category", S8(LLParcel::C_ANY));
        msg->addString("SimName", "");
        msg->addS32("QueryStart", 0);
        gAgent.sendReliableMessage();
        // Regions by that name come through the map.
        mRegionWanted = lower(text);
        LLWorldMapMessage::instance().sendNamedRegionRequest(text);
    }
    if (wants(Show::Groups))
    {
        mGroupsQuery.generate();
        ++mWaiting;
        msg->newMessage("DirFindQuery");
        msg->nextBlock("AgentData");
        msg->addUUID("AgentID", gAgent.getID());
        msg->addUUID("SessionID", gAgent.getSessionID());
        msg->nextBlock("QueryData");
        msg->addUUID("QueryID", mGroupsQuery);
        msg->addString("QueryText", text);
        msg->addU32("QueryFlags", DFQ_GROUPS | (mature ? DFQ_INC_NEW_VIEWER : DFQ_FILTER_MATURE));
        msg->addS32("QueryStart", 0);
        gAgent.sendReliableMessage();
    }
    if (wants(Show::People)) askPeople(text);
}

void LLFloaterAeloSearchEverything::askPeople(const std::string& text)
{
    auto* region = gAgent.getRegion();
    std::string url = region ? region->getCapability("AvatarPickerSearch") : std::string();
    if (url.empty()) return;
    if (url.back() != '/') url += "/";
    std::string names = text;
    std::replace(names.begin(), names.end(), '.', ' '); // usernames search like "first last"
    url += "?page_size=40&names=" + LLURI::escape(names);
    const auto handle = getHandle();
    const U64 token = ++mPeopleToken;
    ++mWaiting;
    LLCoros::instance().launch("AeloSearchPeople", [handle, url, token]()
    {
        auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloSearchPeople", LLCore::HttpRequest::DEFAULT_POLICY_ID);
        auto request = std::make_shared<LLCore::HttpRequest>();
        auto options = std::make_shared<LLCore::HttpOptions>();
        options->setTimeout(15);
        const LLSD result = adapter->getAndSuspend(request, url, options);
        auto* self = dynamic_cast<LLFloaterAeloSearchEverything*>(handle.get());
        if (!self || self->mPeopleToken != token) return;
        self->mWaiting = llmax(0, self->mWaiting - 1);
        for (const auto& agent : llsd::inArray(result["agents"]))
        {
            const LLUUID id = agent["id"].asUUID();
            if (id.isNull() || id == gAgentID || LLAvatarActions::isFriend(id)) continue;
            std::string name = agent["display_name"].asString();
            if (name.empty()) name = agent["legacy_first_name"].asString() + " " + agent["legacy_last_name"].asString();
            self->mAnswers.push_back({Kind::AllPeople, name, agent["username"].asString(), "Profile", [id] { LLAvatarActions::showProfile(id); },
                Picture::Person, id, "Chat", [id] { LLAvatarActions::startIM(id); }});
        }
        self->build();
    });
}

// static
void LLFloaterAeloSearchEverything::placesReply(LLMessageSystem* msg, void** data)
{
    LLUUID query;
    msg->getUUID("QueryData", "QueryID", query);
    auto* self = LLFloaterReg::findTypedInstance<LLFloaterAeloSearchEverything>("aelo_search_everything");
    if (!self || query.isNull() || query != self->mPlacesQuery) { LLPanelDirBrowser::processDirPlacesReply(msg, data); return; }
    S32 have = 0;
    for (const auto& one : self->mAnswers) have += one.kind == Kind::AllPlaces && one.id.notNull() ? 1 : 0;
    if (have == 0) self->mWaiting = llmax(0, self->mWaiting - 1); // more may follow the first
    for (S32 i = 0, count = msg->getNumberOfBlocks("QueryReplies"); i < count && have < most; ++i)
    {
        LLUUID parcel;
        std::string name;
        F32 traffic = 0.f;
        msg->getUUID("QueryReplies", "ParcelID", parcel, i);
        msg->getString("QueryReplies", "Name", name, i);
        msg->getF32("QueryReplies", "Dwell", traffic, i);
        LLStringUtil::trim(name);
        if (parcel.isNull() || name.empty()) continue;
        self->mAnswers.push_back({Kind::AllPlaces, name, grouped(S64(llmax(0.f, traffic))) + " traffic", "Teleport", [parcel] { parcels().visit(parcel, false); },
            Picture::Landmark, parcel, "Map", [parcel] { parcels().visit(parcel, true); }});
        ++have;
    }
    self->build();
}

// static
void LLFloaterAeloSearchEverything::groupsReply(LLMessageSystem* msg, void** data)
{
    LLUUID query;
    msg->getUUID("QueryData", "QueryID", query);
    auto* self = LLFloaterReg::findTypedInstance<LLFloaterAeloSearchEverything>("aelo_search_everything");
    if (!self || query.isNull() || query != self->mGroupsQuery) { LLPanelDirBrowser::processDirGroupsReply(msg, data); return; }
    S32 have = 0;
    for (const auto& one : self->mAnswers) have += one.kind == Kind::AllGroups ? 1 : 0;
    if (have == 0) self->mWaiting = llmax(0, self->mWaiting - 1);
    for (S32 i = 0, count = msg->getNumberOfBlocks("QueryReplies"); i < count && have < most; ++i)
    {
        LLUUID id;
        std::string name;
        S32 members = 0;
        msg->getUUID("QueryReplies", "GroupID", id, i);
        msg->getString("QueryReplies", "GroupName", name, i);
        msg->getS32("QueryReplies", "Members", members, i);
        if (id.isNull() || name.empty() || gAgent.isInGroup(id)) continue;
        self->mAnswers.push_back({Kind::AllGroups, name, grouped(members) + (members == 1 ? " member" : " members"), "Open",
            [id] { LLGroupActions::show(id); }, Picture::Group, id});
        ++have;
    }
    self->build();
}

// Regions whose name starts with what was typed, once the map knows them.
void LLFloaterAeloSearchEverything::regions()
{
    if (mRegionWanted.empty()) return;
    const auto& map = LLWorldMap::instance().getRegionMap();
    if (map.size() == mRegionCount) return;
    mRegionCount = map.size();
    std::vector<const LLSimInfo*> some;
    for (const auto& [handle, sim] : map) if (sim && lower(sim->getName()).rfind(mRegionWanted, 0) == 0) some.push_back(sim);
    std::sort(some.begin(), some.end(), [](const LLSimInfo* a, const LLSimInfo* b)
    {
        const auto one = a->getName(), two = b->getName();
        return one.size() != two.size() ? one.size() < two.size() : one < two;
    });
    if (some.size() > 8) some.resize(8);
    std::vector<Result> rows;
    for (const auto* sim : some)
    {
        const std::string name = sim->getName();
        const LLVector3 middle(128.f, 128.f, 0.f);
        rows.push_back({Kind::AllPlaces, name, sim->isDown() ? std::string("Region  \xC2\xB7  offline") : "Region  \xC2\xB7  " + sim->getAccessString(), "Teleport",
            [name, middle] { visitRegion(name, middle, false); }, Picture::Landmark, LLUUID::null, "Map", [name, middle] { visitRegion(name, middle, true); }});
    }
    for (auto& one : mAnswers) if (one.kind != Kind::AllPlaces || one.id.notNull()) rows.push_back(std::move(one));
    mAnswers = std::move(rows);
    build();
}

// Puts both lists together under their headings, and keeps the chosen row chosen.
void LLFloaterAeloSearchEverything::build()
{
    const bool had = mSelected > 0 && mSelected < S32(mResults.size());
    const Result chosen = had ? mResults[size_t(mSelected)] : Result{};
    mResults.clear();
    mCounts.fill(0);
    for (S32 k = 0; k < S32(Kind::Count); ++k)
    {
        const Kind kind = Kind(k);
        const Show chip = chipOf(kind);
        S32 count = 0;
        for (const auto* list : {&mLocal, &mAnswers})
            for (const auto& one : *list)
                if (one.kind == kind)
                {
                    if (mShow != Show::All || count < perGroup) mResults.push_back(one);
                    ++count;
                }
        mCounts[size_t(chip)] += count;
        if (mShow != Show::All || count <= perGroup || chip == Show::All) continue;
        Result more;
        more.kind = kind;
        more.title = "See all " + std::to_string(count);
        more.more = chip;
        mResults.push_back(more);
    }
    // The Go to window has your bookmarks and every other way to travel.
    if (mShow == Show::Places && !placesHidden())
    {
        const std::string typed = mQuery ? mQuery->getText() : std::string();
        mResults.push_back({mResults.empty() ? Kind::Place : mResults.back().kind, "More ways to go", "Bookmarks, landmarks and coordinates", "Open",
            [typed] { LLAeloGoTo::open(typed); }, Picture::Landmark});
    }
    mSelected = llclamp(mSelected, 0, llmax(0, S32(mResults.size()) - 1));
    if (!had) return;
    for (size_t i = 0; i < mResults.size(); ++i)
    {
        const auto& one = mResults[i];
        if (one.kind == chosen.kind && one.id == chosen.id && one.title == chosen.title && one.verb == chosen.verb) { mSelected = S32(i); return; }
    }
}

void LLFloaterAeloSearchEverything::run(size_t index, bool also)
{
    if (index >= mResults.size()) return;
    const Result one = mResults[index];
    if (one.more != Show::Count) { choose(one.more); return; }
    const auto act = also && one.alsoAct ? one.alsoAct : one.act;
    closeFloater();
    if (act) act();
}

void LLFloaterAeloSearchEverything::move(S32 by)
{
    if (mResults.empty()) return;
    mSelected = llclamp(mSelected + by, 0, S32(mResults.size()) - 1);
    mFollow = true;
}

void LLFloaterAeloSearchEverything::draw()
{
    clearScrollBars();
    if (isMinimized()) { LLFloater::draw(); return; }
    const std::string query = mQuery ? mQuery->getText() : std::string();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (query != mLastQuery)
    {
        mLastQuery = query;
        mAnswers.clear();
        mRegionWanted.clear();
        mRegionCount = 0;
        mPlacesQuery.setNull();
        mGroupsQuery.setNull();
        ++mPeopleToken;
        mWaiting = 0;
        mSelected = 0;
        search();
        build();
        mScroll.snap(mScrollTo = 0.f);
        // Second Life wants three letters, and a moment without typing.
        const bool world = mShow == Show::All || mShow == Show::Places || mShow == Show::Groups || mShow == Show::People;
        mAskAt = world && !mLink && AeloSearchText::trimmed(query).size() >= 3 ? now + .35 : 0.;
    }
    if (mAskAt > 0. && now >= mAskAt) { mAskAt = 0.; ask(AeloSearchText::trimmed(query)); }
    if (mWaiting > 0 && now > mGiveUpAt) mWaiting = 0;
    if (now > mNextRegions) { mNextRegions = now + .2; regions(); }
    // Friends come and go while the list is open.
    if (mShow == Show::Friends && now > mNextFriends) { mNextFriends = now + 3.; search(); build(); }

    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mMouseX = mx;
    mMouseY = my;
    mHits.clear();
    AeloMotion::step(mOpen, AeloMotion::snappy);
    const F32 a = mOpen.alpha();
    const LLColor4 onAccent = c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f);

    AurexaProfileDraw::rounded(getLocalRect(), 18.f, c.rim % a, c.rim % a);
    LLRect inner = getLocalRect();
    inner.stretch(-1);
    AurexaProfileDraw::rounded(inner, 17.f, c.surface % a, c.surface % a);
    AeloRPDraw::icon("path:c11,11,6|20,20 16,16", LLRect(20, H - 22, 40, H - 42), c.muted % a);

    // Filter chips, with how many each one found.
    {
        std::array<std::string, size_t(Show::Count)> labels;
        S32 words = 0;
        for (size_t k = 0; k < labels.size(); ++k)
        {
            labels[k] = chipLabels[k];
            if (k > 0 && mShow == Show::All && !query.empty() && mCounts[k] > 0) labels[k] += " " + std::to_string(mCounts[k]);
            words += AeloRPDraw::textWidth(labels[k], true);
        }
        const S32 count = S32(labels.size());
        const S32 pad = llclamp((W - 32 - words - 6 * (count - 1)) / count, 8, 22);
        S32 x = 16;
        for (S32 k = 0; k < count; ++k)
        {
            const S32 w = AeloRPDraw::textWidth(labels[size_t(k)], true) + pad;
            const LLRect box(x, H - 76, x + w, H - 104);
            const bool on = S32(mShow) == k, over = box.pointInRect(mMouseX, mMouseY);
            const LLColor4 face = on ? c.accent : c.text % (over ? .12f : .06f);
            AurexaProfileDraw::rounded(box, 14.f, face % a, face % a);
            AeloRPDraw::text(labels[size_t(k)], box.getCenterX(), box.getCenterY(), (on ? onAccent : c.muted) % a, true, w, 1);
            mHits.push_back({box, [this, k] { choose(Show(k)); }});
            x += w + 6;
        }
    }

    // Results, grouped under headings; only rows on screen are drawn.
    const LLRect list(0, H - 116, W, 44);
    {
        const S32 room = list.getHeight();
        // Where everything is first, so the chosen row can be brought into view.
        S32 content = 0, chosen = 0, lastKind = -1;
        for (size_t i = 0; i < mResults.size(); ++i)
        {
            if (S32(mResults[i].kind) != lastKind) { lastKind = S32(mResults[i].kind); content += headHeight; }
            if (S32(i) == mSelected) chosen = content;
            content += rowStep;
        }
        content += 8;
        if (mFollow)
        {
            mFollow = false;
            mScrollTo = llmin(llmax(mScrollTo, F32(chosen + rowStep + 8 - room)), F32(chosen - headHeight));
        }
        mScrollTo = llclamp(mScrollTo, 0.f, F32(llmax(0, content - room)));
        AeloMotion::step(mScroll, mScrollTo, AeloMotion::snappy);
        AeloMotion::step(mSelectY, F32(chosen), AeloMotion::snappy);

        LLLocalClipRect clip(list);
        const S32 origin = list.mTop + ll_round(mScroll.value);
        const bool inside = list.pointInRect(mMouseX, mMouseY);
        if (!mResults.empty())
        {
            const S32 top = origin - ll_round(mSelectY.value);
            AurexaProfileDraw::rounded(LLRect(10, top, W - 10, top - rowHeight), 12.f, c.accent % (.16f * a), c.accent % (.16f * a));
        }
        S32 y = origin, asked = 0;
        lastKind = -1;
        for (size_t i = 0; i < mResults.size(); ++i)
        {
            const auto& r = mResults[i];
            if (S32(r.kind) != lastKind)
            {
                lastKind = S32(r.kind);
                y -= headHeight;
                if (y < list.mTop + 30 && y > list.mBottom - 30) AeloRPDraw::text(groupTitles[lastKind], 20, y + 12, c.muted % a, true, 300);
            }
            const LLRect box(10, y, W - 10, y - rowHeight);
            y -= rowStep;
            if (box.mBottom >= list.mTop || box.mTop <= list.mBottom) continue;
            LLRect touch(box);
            touch.intersectWith(list);
            const bool selected = S32(i) == mSelected, over = inside && box.pointInRect(mMouseX, mMouseY);
            if (over && !selected) AurexaProfileDraw::rounded(box, 12.f, c.text % (.05f * a), c.text % (.05f * a));
            const S32 middle = box.getCenterY();
            if (r.more != Show::Count)
            {
                AeloRPDraw::text(r.title, box.mLeft + 56, middle, c.accent % a, true, 300);
                mHits.push_back({touch, [this, i] { run(i); }});
                continue;
            }
            const LLRect picture(box.mLeft + 12, middle + 16, box.mLeft + 44, middle - 16);
            if ((r.kind == Kind::Person || r.kind == Kind::AllPeople) && r.id.notNull()) AeloAvatarPortrait::draw(r.id, r.title, picture, a);
            else AeloItemDraw::draw(r.picture, picture, c.surface, a);
            mHits.push_back({touch, [this, i] { mSelected = S32(i); run(i); }});
            // What can be done with it: plain words, and buttons on the row you are on.
            S32 right = box.mRight - 12;
            const auto button = [&](const std::string& label, bool main, bool also)
            {
                const S32 w = AeloRPDraw::textWidth(label, true) + 22;
                const LLRect key(right - w, middle + 14, right, middle - 14);
                const bool on = inside && key.pointInRect(mMouseX, mMouseY);
                const LLColor4 face = main ? AurexaProfileDraw::mix(c.accent, c.text, on ? .15f : 0.f) : c.text % (on ? .20f : .10f);
                AurexaProfileDraw::rounded(key, 10.f, face % a, face % a);
                AeloRPDraw::text(label, key.getCenterX(), middle, (main ? onAccent : c.text) % a, true, w, 1);
                LLRect keyTouch(key);
                keyTouch.intersectWith(list);
                mHits.push_back({keyTouch, [this, i, also] { run(i, also); }});
                right -= w + 6;
            };
            if (selected || over)
            {
                button(r.verb, true, false);
                if (r.alsoAct) button(r.also, false, true);
            }
            else
            {
                const S32 w = AeloRPDraw::textWidth(r.verb, false) + 4;
                AeloRPDraw::text(r.verb, right, middle, c.muted % a, false, w + 8, 2);
                right -= w + 8;
            }
            std::string detail = r.detail;
            if (r.kind == Kind::AllPlaces && r.id.notNull())
            {
                // Its region takes a question of its own; only for what is on screen.
                auto& book = parcels();
                if (const auto at = book.all.find(r.id); at == book.all.end()) { if (asked++ < 2) book.need(r.id); }
                else if (at->second.known && !at->second.region.empty()) detail = at->second.region + "  \xC2\xB7  " + detail;
            }
            const bool online = r.kind == Kind::Person && r.detail == "Online now";
            const S32 left = picture.mRight + 12, across = right - left - 6;
            AeloRPDraw::text(r.title, left, middle + 8, c.text % a, true, across);
            AeloRPDraw::text(detail, left, middle - 10, (online ? c.good : c.muted) % a, false, across);
        }
        if (mResults.empty())
        {
            const size_t letters = AeloSearchText::trimmed(query).size();
            const std::string words = mWaiting > 0 || mAskAt > 0. ? "Searching Second Life\xE2\x80\xA6" :
                mShow == Show::Friends && letters == 0 ? "There is nobody on your friends list yet." :
                mShow == Show::Friends ? "None of your friends has that name." :
                letters < 3 ? "Type a name, or paste a link to go there." : "Nothing found. Check the spelling, or try fewer letters.";
            AeloRPDraw::text(words, W / 2, list.getCenterY(), c.muted % a, false, W - 40, 1);
        }
        scrollBar(list, W - 7, content - room, mScrollTo, c.text % a, &mScroll);
    }
    gl_rect_2d(1, 40, W - 1, 39, c.text % (.07f * a));
    const bool busy = !mResults.empty() && (mWaiting > 0 || mAskAt > 0.);
    AeloRPDraw::text("\xE2\x86\x91 \xE2\x86\x93 move  \xC2\xB7  Enter to act  \xC2\xB7  Tab for the next filter  \xC2\xB7  Esc to close", 18, 20, c.muted % a, false,
        W - (busy ? 200 : 36));
    if (busy) AeloRPDraw::text("Searching Second Life\xE2\x80\xA6", W - 18, 20, c.accent % a, true, 170, 2);
    if (!mOpen.resting()) dirtyRect();
    LLFloater::draw();
}

bool LLFloaterAeloSearchEverything::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    if (mQuery && mQuery->getRect().pointInRect(x, y)) return LLAeloScrollFloater::handleMouseDown(x, y, mask);
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            click();
            return true;
        }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloSearchEverything::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    if (key == KEY_ESCAPE) { closeFloater(); return true; }
    if (key == KEY_DOWN) { move(1); return true; }
    if (key == KEY_UP) { move(-1); return true; }
    if (key == KEY_PAGE_DOWN) { move(6); return true; }
    if (key == KEY_PAGE_UP) { move(-6); return true; }
    if (key == KEY_RETURN && (mask == MASK_NONE || mask == MASK_CONTROL)) { run(size_t(llmax(0, mSelected)), mask == MASK_CONTROL); return true; }
    if (key == KEY_TAB && (mask == MASK_NONE || mask == MASK_SHIFT))
    {
        const S32 count = S32(Show::Count);
        choose(Show((S32(mShow) + (mask == MASK_SHIFT ? count - 1 : 1)) % count));
        return true;
    }
    return LLFloater::handleKeyHere(key, mask);
}

bool LLFloaterAeloSearchEverything::handleScrollWheel(S32, S32, S32 clicks)
{
    if (isScrolling()) return true;
    mScrollTo += F32(clicks * rowStep); // kept within the list where it is drawn
    return true;
}
