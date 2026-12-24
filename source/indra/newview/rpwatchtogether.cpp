/** Origin-bound Watch bridge and window modes. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "rpwatchtogether.h"
#include "llagent.h"
#include "llfloater.h"
#include "llmediactrl.h"
#include "llpluginclassmedia.h"
#include "llviewercontrol.h"
#include "lluicolortable.h"
#include "llsdjson.h"
#include "lluri.h"
#include "llbase64.h"
#include "llfloateravatarpicker.h"
#include "llvoiceclient.h"
#include "llspeakers.h"
#include "llcommandhandler.h"
#include "rpsocial.h"
#include "llaurexarp.h"
#include "llaurexarpfood.h"
#include "llmutelist.h"
#include "llviewerobjectlist.h"
#include "llviewerobject.h"
#include "llsdutil.h"
#include <set>
#include <sstream>

namespace
{
// Dispatching this SLAPP has no effect. Only the observer of the actual Watch
// browser may act, after checking its origin, document nonce and feature flags.
class WatchBridgeMarker final : public LLCommandHandler
{
public:
    WatchBridgeMarker() : LLCommandHandler("aelo_watch_bridge", UNTRUSTED_ALLOW) {}
    bool handle(const LLSD&, const LLSD&, const std::string&, LLMediaCtrl*) override { return true; }
} gWatchBridgeMarker;
}

RPWatchTogether::RPWatchTogether(LLFloater* owner, LLMediaCtrl* browser)
    : mOwner(owner), mBrowser(browser)
{
    mBrowser->addObserver(this);
}
RPWatchTogether::~RPWatchTogether() { *mAlive = false; close(); mBrowser->remObserver(this); }
void RPWatchTogether::invalidate()
{
    RPSocial::watchActivity(false);
    ++mGeneration; mReady = false; mNonce.setNull(); mNames.cancel(); mTheme.clear(); mObserved.clear();
}
void RPWatchTogether::open(const std::string& origin)
{
    invalidate(); mOrigin = origin; mAgent = gAgentID;
}
void RPWatchTogether::close()
{
    mode("Floating"); invalidate(); mOrigin.clear(); mAgent.setNull();
}
bool RPWatchTogether::allowed() const
{
    if (mAgent.isNull() || mAgent != gAgentID || mOrigin.empty()) return false;
    const auto url = mBrowser->getCurrentNavUrl();
    const auto base = mOrigin + "/";
    if (url == base || url.starts_with(base + "#")) return true;
    const auto entry = base + "?entry=";
    if (!url.starts_with(entry)) return false;
    const auto fragment = url.find('#', entry.size());
    const auto nonce = url.substr(entry.size(), fragment == std::string::npos ? fragment : fragment - entry.size());
    return nonce.size() == 36 && LLUUID::validate(nonce);
}
void RPWatchTogether::send(const std::string& method, const LLSD& value)
{
    if (!mReady || !allowed()) return;
    const auto json = boost::json::serialize(LlsdToJson(value));
    const auto encoded = LLBase64::encode(reinterpret_cast<const U8*>(json.data()), json.size());
    // Only fixed method names and base64 are executable. Names remain JSON data.
    mBrowser->executeJavaScript("window.RPWatchNative&&window.RPWatchNative." + method +
        "(JSON.parse(new TextDecoder().decode(Uint8Array.from(atob('" + encoded + "'),c=>c.charCodeAt(0)))));");
}
LLSD RPWatchTogether::theme() const
{
    LLSD value;
    const std::pair<const char*, const char*> colors[] = {
        {"background", "PanelDefaultBackgroundColor"}, {"surface", "AurexaControl"},
        {"text", "AurexaText"}, {"muted", "AurexaMuted"},
        {"accent", "AurexaSelected"}, {"accentInk", "AurexaSelectedInk"},
        {"focus", "AurexaFocus"}};
    for (const auto& token : colors)
    {
        const LLColor4 color = LLUIColorTable::instance().getColor(token.second).get();
        value[token.first] = llformat("rgb(%d,%d,%d)",
            ll_round(llclamp(color.mV[0],0.f,1.f)*255.f),
            ll_round(llclamp(color.mV[1],0.f,1.f)*255.f),
            ll_round(llclamp(color.mV[2],0.f,1.f)*255.f));
    }
    return value;
}
void RPWatchTogether::initialize()
{
    if (!allowed()) return;
    mReady = true; mNonce.generate(); mRateWindow.reset(); mBatches = 0;
    LLSD config;
    config["nonce"] = mNonce.asString();
    const bool modern = gSavedSettings.getBOOL("RPWatchTogetherV2Enabled");
    config["nativeNames"] = modern && gSavedSettings.getBOOL("RPWatchTogetherNativeNamesEnabled");
    config["activity"] = true;
    config["modes"] = modern; // Dock, Fullscreen and Mini are this window's to give
    config["party"] = AurexaRP::active();
    config["mode"] = mMode;
    config["nameMode"] = gSavedSettings.getString("RPWatchTogetherNameMode");
    config["theme"] = theme();
    mTheme = boost::json::serialize(LlsdToJson(config["theme"]));
    send("initialize", config);
    if(mPartyFocus) focusParty();
}
void RPWatchTogether::focusParty()
{
    if(!mReady||!allowed())
    {
        mPartyFocus=true;
        return;
    }
    mPartyFocus=false;
    LLSD response;
    response["kind"]="focus";
    response["enabled"]=AurexaRP::active();
    response["nonce"]=mNonce.asString();
    send("party",response);
}

namespace
{
bool visiblePartyPeer(const LLUUID& id)
{
    return id.notNull()&&id!=gAgentID&&!LLMuteList::getInstance()->isMuted(id);
}

bool nearbyPartyPeer(const LLUUID& id)
{
    if(!visiblePartyPeer(id)) return false;
    auto* avatar=gObjectList.findObject(id);
    return avatar&&avatar->isAvatar()&&!avatar->isDead()&&avatar->getRegion()==gAgent.getRegion()
        &&(avatar->getPositionGlobal()-gAgent.getPositionGlobal()).lengthSquared()<=400.;
}
}

void RPWatchTogether::partyBridge(const std::string& action,const LLSD& query)
{
    LLSD response;
    response["nonce"]=mNonce.asString();
    response["enabled"]=AurexaRP::active();
    if(action=="party-state")
    {
        const auto now=LLFrameTimer::getElapsedSeconds();
        if(now<mPartyBridgeAt) return;
        mPartyBridgeAt=now+.15;
        response["kind"]="state";
        response["sync"]=query["sync"].asString()=="1";
        response["visible"]=LLSD::emptyArray();
        response["nearby"]=LLSD::emptyArray();
        response["members"]=LLSD::emptyArray();
        if(AurexaRP::active())
        {
            std::string peer;
            std::istringstream ids(query["peers"].asString());
            for(int i=0;i<24&&std::getline(ids,peer,',');++i)
            {
                if(!LLUUID::validate(peer)) continue;
                const LLUUID id(peer);
                if(!visiblePartyPeer(id)) continue;
                response["visible"].append(peer);
                if(nearbyPartyPeer(id)) response["nearby"].append(peer);
                LLSD info;
                info["peer"]=peer;
                info["badge"]=bool(RPSocial::primaryBadge(id,RPSocial::BadgePlacement::Friends));
                const auto activity=RPSocial::profileActivity(id);
                if(activity&&!activity.setup) info["activity"]=activity.title.substr(0,120);
                response["members"].append(info);
            }
            const auto& values=AurexaRP::stats();
            using namespace AurexaRPStats;
            response["values"]=LLSD::emptyMap();
            for(int i=0;i<Count;++i)
                if(i!=Energy||AurexaRP::energyEnabled()) response["values"][keys[i]]=ll_round(F32(values[i]));
            if(response["sync"].asBoolean())
            {
                response["recipes"]=LLSD::emptyArray();
                const auto& recipes=AurexaRP::savedData()["food"];
                for(int i=0;i<recipes.size()&&i<60;++i)
                {
                    LLSD recipe;
                    const auto& data=recipes[i];
                    recipe["index"]=i;
                    const auto name=data["name"].asString();
                    recipe["name"]=name.empty()?data["keyword"]:data["name"];
                    if(!recipe["name"].asString().empty()) response["recipes"].append(recipe);
                }
            }
        }
        send("party",response);
        return;
    }
    if(!AurexaRP::active()) return;
    if(action=="party-pick")
    {
        const auto alive=mAlive;
        const auto generation=mGeneration;
        LLFloaterAvatarPicker::show([this,alive,generation](const uuid_vec_t& ids,const std::vector<LLAvatarName>&){
            if(!*alive||generation!=mGeneration||!allowed()||!AurexaRP::active()||ids.empty()||!visiblePartyPeer(ids.front()))
                return;
            LLSD result;
            result["nonce"]=mNonce.asString();
            result["kind"]="picked";
            result["peer"]=ids.front();
            send("party",result);
        },false,true);
        return;
    }
    const LLUUID peer(query["peer"].asString());
    if(!nearbyPartyPeer(peer)||AurexaRP::paused()) return;
    if(action=="party-serve")
    {
        const auto selection=query["index"].asString();
        if(selection.empty()||selection.size()>4||selection.find_first_not_of("0123456789")!=std::string::npos) return;
        const int index=std::stoi(selection);
        const auto& recipes=AurexaRP::savedData()["food"];
        if(index>=recipes.size()) return;
        const auto& recipe=recipes[index];
        const auto effects=AurexaRPFood::servingEffects(AurexaRPFood::canonical(recipe));
        if(!effects.isMap()) return;
        response["kind"]="serve";
        response["peer"]=peer;
        response["name"]=recipe["name"].asString().empty()?recipe["keyword"]:recipe["name"];
        response["values"]=LLSD::emptyMap();
        for(const auto* key:AurexaRPStats::keys)
            response["values"][key]=ll_round(F32(std::clamp(effects[key].asReal(),0.,15.)));
        send("party",response);
    }
    if(action=="party-meal")
    {
        const auto id=query["id"].asString();
        const auto raw=query["values"].asString();
        if(id.size()!=32||id.find_first_not_of("0123456789abcdef")!=std::string::npos||raw.size()>256) return;
        boost::system::error_code error;
        const auto parsed=boost::json::parse(raw,error);
        if(error||!parsed.is_object()) return;
        auto effects=LlsdFromJson(parsed);
        if(query["bonus"].asString()=="1") effects["sanity"]=std::min(15.,effects["sanity"].asReal()+1.5);
        response["kind"]="meal-result";
        response["applied"]=AurexaRPFood::applyShared(id,effects);
        send("party",response);
    }
}

void RPWatchTogether::handleMediaEvent(LLPluginClassMedia* media, EMediaEvent event)
{
    if (event == MEDIA_EVENT_NAVIGATE_BEGIN) { invalidate(); return; }
    if (event == MEDIA_EVENT_NAVIGATE_COMPLETE) { initialize(); return; }
    if (event != MEDIA_EVENT_CLICK_LINK_NOFOLLOW || !media || !mReady || !allowed()) return;
    const auto raw = media->getClickURL();
    if (raw.size() > 3000) return;
    const std::string prefix = "secondlife:///app/aelo_watch_bridge/";
    if (raw.compare(0,prefix.size(),prefix) != 0) return;
    // Use CEF's existing secondlife scheme. Parse only the validated suffix;
    // neither this URI nor the artificial HTTPS parsing origin is fetched.
    const LLURI uri("https://bridge/" + raw.substr(prefix.size()));
    const auto path = uri.pathArray();
    if (path.size() != 2 || path[0].asString() != mNonce.asString()) return;
    const auto query = uri.queryMap();
    if (path[1].asString() == "activity")
    {
        const auto value = query["value"].asString();
        if (value == "0" || value == "1" || value == "host")
            RPSocial::watchActivity(value != "0", value == "host");
        return;
    }
    const auto action=path[1].asString();
    if(action=="party-state"||action=="party-pick"||action=="party-serve"||action=="party-meal")
    {
        partyBridge(action,query);
        return;
    }
    const bool activityNames = action == "activity-names";
    if (!activityNames && action != "pick-avatar" && action != "name-mode" && !gSavedSettings.getBOOL("RPWatchTogetherV2Enabled")) return;
    if ((path[1].asString() == "mode" || path[1].asString() == "pick-avatar") && media->getClickNavType() != "clicked") return;
    if (path[1].asString() == "mode") { mode(query["value"].asString()); return; }
    if (action == "pick-avatar")
    {
        const auto alive = mAlive; const auto generation = mGeneration;
        LLFloaterAvatarPicker::show([this, alive, generation](const uuid_vec_t& ids, const std::vector<LLAvatarName>&) {
            if (!*alive || generation != mGeneration || !allowed() || ids.empty()) return;
            LLSD response; response["avatar"] = ids.front().asString(); response["nonce"] = mNonce.asString();
            send("picked",response);
        },false,true);
        return;
    }
    if (path[1].asString() == "name-mode")
    {
        const auto value = query["value"].asString();
        if (value == "display" || value == "username" || value == "both")
            gSavedSettings.setString("RPWatchTogetherNameMode", value);
        return;
    }
    const bool observing = path[1].asString() == "observe";
    if (!activityNames && ((!observing && path[1].asString() != "names") ||
                          !gSavedSettings.getBOOL("RPWatchTogetherNativeNamesEnabled"))) return;
    if (mRateWindow.getElapsedTimeF32() >= 1.f) { mRateWindow.reset(); mBatches = 0; }
    if (++mBatches > 4) return;
    const auto request = query["request"].asString();
    if (!observing && !LLUUID::validate(request)) return;
    std::vector<LLUUID> ids; std::set<std::string> unique;
    std::istringstream input(query["ids"].asString()); std::string id;
    while (std::getline(input,id,','))
    {
        if (!LLUUID::validate(id) || ids.size() >= (activityNames ? 40 : 64)) return;
        if (unique.insert(id).second) ids.emplace_back(id);
    }
    const auto generation = mGeneration;
    if (observing) { mObserved = ids; return; }
    mNames.request(ids, [this, generation, request](const LLSD& row) {
        if (generation != mGeneration || !allowed()) return;
        LLSD response; response["request"] = request; response["nonce"] = mNonce.asString(); response["row"] = row;
        send("names", response);
    }, !activityNames);
}
void RPWatchTogether::mode(const std::string& value)
{
    if (value != "Floating" && value != "Docked" && value != "Fullscreen" && value != "Mini") return;
    if (value == mMode) return;
    if (mMode == "Floating") mFloatingRect = mOwner->getRect();
    mMode = value;
    mOwner->setCanResize(value == "Floating" || value == "Mini");
    if (value == "Floating") { if (mFloatingRect.isValid()) mOwner->setRect(mFloatingRect); }
    else if (value == "Mini") mOwner->reshape(560, 660);
    else if (auto* parent = mOwner->getParent())
    {
        const auto bounds = parent->getLocalRect();
        mOwner->setRect(value == "Fullscreen" ? bounds : LLRect(llmax(0,bounds.getWidth()-600),bounds.getHeight(),bounds.getWidth(),0));
    }
    LLSD state; state["mode"] = value; send("mode", state);
}
bool RPWatchTogether::escape()
{
    if (mMode == "Floating") return false;
    mode("Floating"); return true;
}
void RPWatchTogether::tick()
{
    if (!gSavedSettings.getBOOL("RPWatchTogetherV2Enabled")&&!AurexaRP::active())
    {
        if (mMode != "Floating") mode("Floating");
        return;
    }
    if (!mReady || !allowed() || !mOwner->getVisible() || mUpdate.getElapsedTimeF32() < .5f) return;
    mUpdate.reset();
    if ((mMode == "Docked" || mMode == "Fullscreen") && mOwner->getParent())
    {
        const auto bounds = mOwner->getParent()->getLocalRect();
        const LLRect target = mMode == "Fullscreen" ? bounds : LLRect(llmax(0,bounds.getWidth()-600),bounds.getHeight(),bounds.getWidth(),0);
        if (mOwner->getRect() != target) mOwner->setRect(target);
    }
    const auto colors = theme(); const auto serialized = boost::json::serialize(LlsdToJson(colors));
    if (serialized != mTheme) { mTheme = serialized; send("theme", colors); }
    if (gSavedSettings.getBOOL("RPWatchTogetherNativeNamesEnabled") && !mObserved.empty())
    {
        LLSD rows = LLSD::emptyArray(); auto* voice = LLVoiceClient::getInstance();
        for (const auto& id : mObserved)
        {
            LLSD row; row["avatar"] = id.asString();
            const bool available = voice && voice->isVoiceWorking() && voice->isParticipant(id);
            row["voiceAvailable"] = available;
            row["speaking"] = available && voice->getIsSpeaking(id);
            const auto speaker = LLLocalSpeakerMgr::getInstance()->findSpeaker(id);
            row["typing"] = speaker.notNull() && speaker->mTyping;
            rows.append(row);
        }
        send("voice",rows);
    }
}
