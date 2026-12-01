/** Isolated RP manager. No simulator writes, teleports, or shared needs. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexarp.h"
#include "llnotificationsutil.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "llviewercontrol.h"
#include "llsdutil.h"
#include "llaurexarpobjects.h"
#include "llaurexarpfood.h"
#include "llaurexarpwardrobe.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llagent.h"
#include "llvoavatarself.h"
#include <ctime>
#include <memory>
#include <map>
#include <mutex>
#include <set>
#include "workqueue.h"
#include "llviewerregion.h"
#include "llviewercontrol.h"
#include "llframetimer.h"
#include "llfloaterreg.h"
#include "llsdjson.h"
#include "lldir.h"
#include "llfile.h"
#include "llchat.h"
#include "llui.h"
#include "llfloaterimnearbychat.h"
#include "llrender2dutils.h"
#include "llviewercamera.h"

namespace {
using namespace AurexaRPStats;
const char* interactionGroup(AurexaRP::InteractionKind kind)
{
    using Kind=AurexaRP::InteractionKind;
    switch(kind)
    {
        case Kind::Object: return "objects";
        case Kind::Zone: return "zones";
        case Kind::Meal: return "meals";
    }
    return "";
}

LLUUID account;
LLSD state, configuration;
Values values=fullNeeds;
bool running=false, dirty=false, loading=false;
bool awayPause=false;
bool creatorPause=false; // Presentation lease, never written into saved options.
F64 nextTick=0, lastTick=0, nextSave=0, nextHistory=0;
F32 sanityWash=0.f;
std::time_t collapsedAt=0;
std::string message="Roleplay is off.";
std::array<int,Count> warningState{};
U64 accountGeneration=0;

struct SaveOrder {
    std::mutex mutex;
    U64 submitted=0;
    U64 written=0;
};
std::shared_ptr<SaveOrder> saveOrder;
F64 nextCloud=0.;
bool cloudBusy=false,cloudConflict=false;
U64 cloudGeneration=0;
std::string backedUp,pendingDigest;
LLSD cloudBase,cloudPending,cloudPendingSnapshot;
bool cloudSupportsDelta=false;
constexpr std::array<const char*,10> backedUpOptions{{
    "offline","split_drink","energy","chat_warnings","preset","hud_colors","show_zones",
    "sanity_desaturation","sanity_vignette","collapse_requires_rest"}};

LLSD cloudSnapshot()
{
    LLSD snapshot;
    snapshot["options"]=LLSD::emptyMap();
    snapshot["recipes"]=LLSD::emptyArray();
    snapshot["zones"]=LLSD::emptyArray();
    const auto& saved=AurexaRP::savedData();
    for(const auto* key:backedUpOptions)
        if(saved["options"].has(key)) snapshot["options"][key]=saved["options"][key];
    std::set<std::string> recipeKeys;
    for(const auto& row:llsd::inArray(saved["food"]))
    {
        const auto rule=AurexaRPFood::portable(row);
        if(!rule["keyword"].asString().empty()&&recipeKeys.insert(AurexaRPFood::canonical(rule)).second)
            snapshot["recipes"].append(rule);
    }
    for(const auto& zone:llsd::inArray(saved["zones"]))
    {
        const auto portable=AurexaRPZones::portable(zone);
        if(portable.isMap()) snapshot["zones"].append(portable);
    }
    for(const auto& recipe:llsd::inArray(saved["zone_templates"]))
    {
        if(snapshot["zones"].size()>=128) break;
        bool duplicate=false;
        for(const auto& zone:llsd::inArray(snapshot["zones"]))
            if(zone==recipe){duplicate=true;break;}
        if(!duplicate) snapshot["zones"].append(recipe);
    }
    return snapshot;
}

LLSD backupDelta(const LLSD& previous,const LLSD& current)
{
    LLSD changes=LLSD::emptyMap();
    for(const auto* field:{"options","zones"})
        if(previous[field]!=current[field]) changes[field]=current[field];
    const auto& before=previous["recipes"];
    const auto& after=current["recipes"];
    if(before!=after)
    {
        S32 start=0, tail=0;
        const S32 beforeCount=static_cast<S32>(before.size());
        const S32 afterCount=static_cast<S32>(after.size());
        const S32 size=std::min(beforeCount,afterCount);
        while(start<size&&before[start]==after[start]) ++start;
        while(tail<size-start&&before[beforeCount-tail-1]==after[afterCount-tail-1]) ++tail;
        auto& recipes=changes["recipes"];
        recipes["start"]=start;
        recipes["remove"]=beforeCount-start-tail;
        recipes["insert"]=LLSD::emptyArray();
        for(S32 i=start;i<afterCount-tail;++i) recipes["insert"].append(after[i]);
    }
    return changes;
}

void cloudRequest(const std::string& action,const LLSD& payload,const std::function<void(const LLSD&)>& done)
{
    if(cloudBusy) return;
    if(!AurexaShopAccount::linked())
    {
        if(action!="put") AurexaRP::setStatus("Connect your verified Aelo account in Decoration Shop first.");
        return;
    }
    cloudBusy=true;
    const auto owner=account;
    const auto generation=cloudGeneration;
    const auto base=AurexaShopAPI::endpoint();
    AurexaShopAPI::request(base,"/v1/rp/backup/"+action,AurexaShopAccount::token(),payload,
        [owner,generation,base,done](const LLSD& response){
            if(account!=owner||gAgent.getID()!=owner||generation!=cloudGeneration) return;
            cloudBusy=false;
            if(base!=AurexaShopAPI::endpoint()) return;
            if(response.has("error"))
            {
                AurexaRP::setStatus("Roleplay cloud backup is unavailable. Local saves are active.");
                return;
            }
            done(response);
        });
}

void backupTick(F64 now)
{
    if(now<nextCloud||cloudBusy||cloudConflict||!AurexaRP::savedData()["options"]["cloud"].asBoolean()) return;
    nextCloud=now+30.;
    if(!AurexaShopAccount::linked()) return;
    if(!cloudPending.isMap())
    {
        const auto snapshot=cloudSnapshot();
        const auto digest=AurexaShopAPI::sha256(boost::json::serialize(LlsdToJson(snapshot)));
        if(digest==backedUp) return;
        const auto revision=AurexaRP::savedData()["cloud_revision"].asInteger();
        if(revision>0&&!cloudBase.isMap())
        {
            cloudRequest("get",LLSD::emptyMap(),[revision](const LLSD& response){
                if(!response["revision"].isInteger()) return;
                if(response["revision"].asInteger()!=revision||!response["backup"].isMap())
                {
                    cloudConflict=true;
                    AurexaRP::setStatus("A newer cloud backup exists. Restore it from Setup to resume backups.");
                    return;
                }
                cloudBase=response["backup"];
                cloudSupportsDelta=response["delta"].asInteger()==1;
                nextCloud=0.;
            });
            return;
        }
        cloudPending=LLSD::emptyMap();
        cloudPending["base_revision"]=revision;
        cloudPending["mutation"]=LLUUID::generateNewID().asString();
        const auto delta=cloudSupportsDelta&&cloudBase.isMap()?backupDelta(cloudBase,snapshot):LLSD();
        if(delta.isMap()&&delta.size()) cloudPending["delta"]=delta;
        else cloudPending["backup"]=snapshot;
        cloudPendingSnapshot=snapshot;
        pendingDigest=digest;
    }
    cloudRequest("put",cloudPending,[](const LLSD& response){
        const auto now=LLFrameTimer::getElapsedSeconds();
        if(response["conflict"].asBoolean())
        {
            cloudConflict=true;
            AurexaRP::setStatus("A newer cloud backup exists. Restore it from Setup to resume backups.");
            return;
        }
        if(response["retry_after"].asInteger()>0)
        {
            nextCloud=now+response["retry_after"].asInteger()+2.;
            return;
        }
        if(!response["revision"].isInteger()) return;
        AurexaRP::data()["cloud_revision"]=response["revision"];
        AurexaRP::data()["cloud_digest"]=backedUp=pendingDigest;
        if(cloudBase.isMap()) cloudBase=cloudPendingSnapshot;
        cloudPending=cloudPendingSnapshot=LLSD();
        pendingDigest.clear();
        nextCloud=now+300.;
        AurexaRP::save();
    });
}
std::string path(){return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT,"aurexa-roleplay.json");}

LLSD encode(const Values& source)
{
    LLSD result=LLSD::emptyMap();
    for (int i=0;i<Count;++i) result[keys[i]]=source[i];
    return result;
}

Values decode(const LLSD& source)
{
    Values result=fullNeeds;
    for (int i=0;i<Count;++i)
    {
        const auto value=source.isMap()?source[keys[i]]:i<4?source[i]:LLSD();
        if (value.isReal()||value.isInteger()) result[i]=AurexaRPStats::clampNeed(value.asReal());
    }
    return result;
}

bool validAccount(const LLSD& file,const LLUUID& owner)
{
    const int version=file["version"].asInteger();
    return file["avatar"].asString()==owner.asString()
        && ((version==1&&file["stats"].isArray()&&file["stats"].size()==4)
            ||(version==2&&file["stats"].isMap()));
}

double setting(const LLSD& source,const char* key,double fallback,double min,double max)
{
    const auto value=source[key];
    return (value.isReal()||value.isInteger())&&std::isfinite(value.asReal())
        ?std::clamp(value.asReal(),min,max):fallback;
}

Rates rates()
{
    const auto r=configuration["rates"];
    const auto presets=configuration["presets"];
    const auto preset=state["options"]["preset"].asString();
    const double speed=std::clamp(gSavedPerAccountSettings.getF32("AurexaRPDecayScale"),0.f,10.f)
        *setting(presets,preset.c_str(),1.,.1,4.);
    Rates p;
    p.food=setting(r,"food_decay",.0028,0,1)*speed;
    p.drink=setting(r,"drink_decay",.0033,0,1)*speed;
    p.hygiene=setting(r,"hygiene_decay",.0022,0,1)*speed;
    p.sanity=setting(r,"sanity_decay",.0006,0,1)*speed;
    p.energy=setting(r,"energy_decay",.0018,0,1)*speed;
    p.stress=setting(r,"stress_decay",.0022,0,1)*speed;
    p.sanityPenalty=setting(r,"sanity_penalty",.75,0,4);
    p.healthLoss=setting(r,"health_loss",.03,0,1)*speed;
    p.warningLoss=setting(r,"warning_health_loss",.006,0,1)*speed;
    p.maxHealthLoss=setting(r,"max_health_loss",.11,0,1)*speed;
    p.healthRegen=setting(r,"health_regen",.005,0,1)*speed;
    p.sanityRegen=setting(r,"sanity_regen",.0002,0,1)*speed;
    p.warning=setting(configuration,"warning",30,1,98);
    p.critical=setting(configuration,"critical",10,0,p.warning);
    p.comfort=setting(configuration,"comfort",65,p.warning+1,100);
    p.energyEnabled=AurexaRP::energyEnabled();
    return p;
}
}
LLSD AurexaRP::readJSON(const std::string& file,size_t limit){
 std::unique_ptr<FILE,decltype(&fclose)> input(LLFile::fopen(file,LLFILE_MODE("rb")),&fclose);if(!input)return LLSD();if(fseek(input.get(),0,SEEK_END)!=0)return LLSD();const long size=ftell(input.get());if(size<0||size>long(limit)||fseek(input.get(),0,SEEK_SET)!=0)return LLSD();std::string text(size_t(size),char(0));if(fread(text.data(),1,text.size(),input.get())!=text.size())return LLSD();
 boost::system::error_code error;auto json=boost::json::parse(text,error);return error?LLSD():LlsdFromJson(json);
}
bool AurexaRP::writeJSONText(const std::string& file,std::string_view text){
 const auto tmp=file+"."+LLUUID::generateNewID().asString()+".tmp",backup=file+".bak";{FILE* stream=LLFile::fopen(tmp,LLFILE_MODE("wb"));if(!stream)return false;const bool written=fwrite(text.data(),1,text.size(),stream)==text.size();const bool closed=fclose(stream)==0;if(!written||!closed){LLFile::remove(tmp);return false;}}
 // Keep the current file in place until its replacement is ready.
 if (LLFile::isfile(file))
 {
     if (LLFile::isfile(file+".bak.2")) LLFile::rename(file+".bak.2",file+".bak.3");
     if (LLFile::isfile(backup)) LLFile::rename(backup,file+".bak.2");
     if (!LLFile::copy(file,backup)){LLFile::remove(tmp);return false;}
 }
 if(LLFile::rename(tmp,file)!=0){LLFile::remove(tmp);return false;}
 return true;
}
bool AurexaRP::writeJSON(const std::string& file,const LLSD& value)
{
    return writeJSONText(file,boost::json::serialize(LlsdToJson(value)));
}
bool AurexaRP::enabled(){return gAgent.getID().notNull()&&gSavedPerAccountSettings.getBOOL("AurexaRPEnabled");}
bool AurexaRP::active(){return running&&account==gAgent.getID();}
void AurexaRP::setEnabled(bool on)
{
    if(on&&RPCreatorMode::active()){RPCreatorMode::roleplay();return;}
    gSavedPerAccountSettings.setBOOL("AurexaRPEnabled",on);
    if(!on&&configuration.isMap())
    {
        dirty=true;
        save();
    }
    nextTick=0;
    update();
}
LLSD& AurexaRP::data(){dirty=true;return state;}
const LLSD& AurexaRP::savedData(){return state;}
const LLSD& AurexaRP::config(){return configuration;}
const AurexaRPStats::Values& AurexaRP::stats(){return values;}
double AurexaRP::interactionSpeed(InteractionKind kind,std::string_view type)
{
    const auto speeds=gSavedPerAccountSettings.getLLSD("AurexaRPInteractionSpeeds");
    const auto& speed=speeds[interactionGroup(kind)][type];
    // Existing accounts inherit their previous group speed until they change a slider.
    const double value=speed.isReal()||speed.isInteger()?speed.asReal():
        gSavedPerAccountSettings.getF32(kind==InteractionKind::Zone?"AurexaRPZoneSpeed":"AurexaRPItemSpeed");
    return AurexaRPStats::interactionSpeed(value);
}

void AurexaRP::setInteractionSpeed(InteractionKind kind,std::string_view type,double speed)
{
    if(gAgent.getID().isNull()) return;
    auto speeds=gSavedPerAccountSettings.getLLSD("AurexaRPInteractionSpeeds");
    speeds[interactionGroup(kind)][type]=AurexaRPStats::interactionSpeed(speed);
    gSavedPerAccountSettings.setLLSD("AurexaRPInteractionSpeeds",speeds);
}

std::string AurexaRP::status(){return message;}
void AurexaRP::setStatus(const std::string& value){message=value.substr(0,300);}
void AurexaRP::notice(const std::string& text){
 setStatus(text);
 // A notification toast, as the redesign shows them, not a chat line.
 // Repeats of the same message within a few seconds are dropped.
 static std::string last;static F64 lastAt=-100.;
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(text==last&&now-lastAt<4.)return;
 last=text;lastAt=now;
 LLSD args;args["MESSAGE"]=text;LLNotificationsUtil::add("AeloRoleplayNotice",args);
}
void AurexaRP::setStats(const AurexaRPStats::Values& next){if(!active())return;values=next;for(auto& n:values)n=AurexaRPStats::clampNeed(n);dirty=true;}
bool AurexaRP::paused(){return savedData()["options"]["paused"].asBoolean()||awayPause||creatorPause;}
void AurexaRP::setCreatorPaused(bool pause)
{
    creatorPause=pause;lastTick=LLFrameTimer::getElapsedSeconds();
    if(pause)LLFloaterReg::hideInstance("aurexa_rp_hud");
}
bool AurexaRP::creatorPaused(){return creatorPause;}
bool AurexaRP::collapsed(){return collapsedAt!=0||values[Health]<=0.;}
bool AurexaRP::energyEnabled(){return static_cast<const LLSD&>(state)["options"]["energy"].asBoolean();}
F32 AurexaRP::sanityDesaturation(){return active()?sanityWash:0.f;}
bool AurexaRP::splitDrink(){return static_cast<const LLSD&>(state)["options"]["split_drink"].asBoolean();}

void AurexaRP::restore(const LLSD& effects,double scale,bool drink)
{
    if(!active()||paused()||!std::isfinite(scale)||scale<0) return;
    if(!effects.isMap()&&(!effects.isArray()||effects.size()!=4)) return;
    auto next=values;
    for(int i=0;i<Count;++i)
    {
        const auto effect=effects.isMap()?effects[keys[i]]:i<4?effects[i]:LLSD();
        const auto index=drink&&i==Food?Drink:i;
        const double n=effect.asReal();
        if(std::isfinite(n)) next[index]=AurexaRPStats::clampNeed(next[index]+std::clamp(n,-100.,100.)*scale);
    }
    setStats(next);
}

void AurexaRP::cloudConsent(bool accepted)
{
    if(!active()) return;
    data()["options"]["cloud"]=accepted;
    if(!accepted)
    {
        ++cloudGeneration;
        cloudBusy=false;
        setStatus("Automatic cloud backup is paused.");
    }
    else
    {
        nextCloud=LLFrameTimer::getElapsedSeconds()+30.;
        setStatus(AurexaShopAccount::linked()?"Cloud backup enabled. Your next backup will sync shortly.":
                  "Cloud backup enabled. Link your verified Aelo account in Decoration Shop to start.");
    }
    save();
}

void AurexaRP::restoreCloud()
{
    if(!active()) return;
    cloudRequest("get",LLSD::emptyMap(),[](const LLSD& response){
        const auto backup=response["backup"];
        if(!backup.isMap()){setStatus("There is no cloud backup for this account.");return;}
        auto recipes=savedData()["food"];
        std::map<std::string,int> index;
        for(int i=0;i<recipes.size();++i) index.emplace(AurexaRPFood::canonical(recipes[i]),i);
        int count=0;
        for(const auto& row:llsd::inArray(backup["recipes"]))
        {
            const auto rule=AurexaRPFood::clean(row);
            if(rule.isUndefined()) continue;
            const auto key=AurexaRPFood::canonical(rule);
            const auto current=index.find(key);
            if(current!=index.end()) continue;
            if(recipes.size()>=2000) break;
            index.emplace(key,int(recipes.size()));
            recipes.append(rule);
            ++count;
        }
        data()["food"]=recipes;
        const auto options=backup["options"];
        for(const auto* key:backedUpOptions)
            if(options.has(key)) data()["options"][key]=options[key];
        data()["zone_templates"]=backup["zones"];
        data()["cloud_revision"]=response["revision"].asInteger();
        const auto digest=AurexaShopAPI::sha256(boost::json::serialize(LlsdToJson(cloudSnapshot())));
        data()["cloud_digest"]=backedUp=digest;
        cloudBase=backup;
        cloudSupportsDelta=response["delta"].asInteger()==1;
        cloudPending=cloudPendingSnapshot=LLSD();
        pendingDigest.clear();
        cloudConflict=false;
        nextCloud=LLFrameTimer::getElapsedSeconds()+300.;
        setStatus(llformat("Restored %d new recipes and %d zone templates. Existing recipes and placed zones were kept.",
                          count,int(backup["zones"].size())));
        save();
    });
}

void AurexaRP::deleteCloud()
{
    if(!active()||cloudBusy) return;
    cloudConsent(false);
    cloudRequest("delete",LLSD::emptyMap(),[](const LLSD& response){
        if(response["revision"].asInteger()!=0) return;
        data().erase("cloud_revision");
        data().erase("cloud_digest");
        backedUp.clear();
        cloudBase=cloudPending=cloudPendingSnapshot=LLSD();
        pendingDigest.clear();
        cloudSupportsDelta=false;
        cloudConflict=false;
        setStatus("Cloud backup deleted. Your local Roleplay data is still available.");
        save();
    });
}

void AurexaRP::simulate(double seconds)
{
    if(!active()) return;
    advance(values,rates(),seconds);
    dirty=true;
    save();
}

std::string AurexaRP::healthBreakdown()
{
    const auto loss=drains(values,rates());
    std::string text;
    for (const auto need:{Food,Drink,Hygiene,Sanity})
    {
        if (loss[need]<=0.) continue;
        if (!text.empty()) text+="\n";
        text+=llformat("%s  −%.2f / min",labels[need],loss[need]*60.);
    }
    return text.empty()?"No active health drains.":text;
}

void AurexaRP::save()
{
    if(account.isNull()||loading||!dirty||!saveOrder) return;
    auto worker=LL::WorkQueue::getInstance("General");
    auto main=LL::WorkQueue::getInstance("mainloop");
    if(!main||!worker) return;
    state["version"]=2;
    state["avatar"]=account;
    state["stats"]=encode(values);
    state["checkpoint"]=F64(std::time(nullptr));
    state["offline_eligible"]=enabled();
    state["collapsed_at"]=F64(collapsedAt);
    // LLSD's shared values use non-atomic reference counts. Hand off owned JSON.
    auto snapshot=LlsdToJson(state);
    const auto file=path();
    const auto order=saveOrder;
    const auto sequence=++order->submitted;
    dirty=false;
    if(!main->postTo(worker,[file,snapshot=std::move(snapshot),order,sequence](){
        std::lock_guard<std::mutex> lock(order->mutex);
        if (sequence<=order->written) return true;
        if (!writeJSONText(file,boost::json::serialize(snapshot))) return false;
        order->written=sequence;
        return true;
    },[order,sequence](bool ok){
        if(!ok&&order==saveOrder&&sequence==order->submitted)
        {
            dirty=true;
            setStatus("RP data could not be saved. Check your account folder permissions.");
        }
    })) dirty=true;
}

void AurexaRP::shutdown()
{
    if (account==gAgent.getID()) save();
    running=false;
    AurexaRPObjects::reset();
    AurexaRPZones::reset();
    AurexaRPFood::reset();
    AurexaRPWardrobe::reset();
    if(gSavedSettings.getBOOL("AurexaRoleplayActive")) gSavedSettings.setBOOL("AurexaRoleplayActive",false);
    LLFloaterReg::hideInstance("aurexa_rp_hud");
}

void AurexaRP::update()
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    if(now<nextTick) return;
    nextTick=now+1.;
    if(account!=gAgent.getID())
    {
        shutdown();
        account=gAgent.getID();
        ++accountGeneration;
        ++cloudGeneration;
        backedUp.clear();
        cloudBase=cloudPending=cloudPendingSnapshot=LLSD();
        pendingDigest.clear();
        cloudSupportsDelta=false;
        cloudBusy=cloudConflict=false;
        nextCloud=now+30.;
        saveOrder=std::make_shared<SaveOrder>();
        state=LLSD::emptyMap();
        configuration=LLSD();
        values=fullNeeds;
        warningState.fill(0);
        collapsedAt=0;
        loading=dirty=awayPause=false;
        lastTick=now;
        nextSave=now+60.;
        nextHistory=now+300.;
    }
    if(account.isNull()) return;
    if(!configuration.isMap()&&!loading&&enabled())
    {
        auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
        if(!main||!worker) return;
        const auto owner=account;
        const auto generation=accountGeneration;
        const auto file=path();
        const auto configFile=gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,"aurexa_roleplay.json");
        loading=true;
        if(!main->postTo(worker,[file,configFile,owner](){
            LLSD result;
            result["config"]=readJSON(configFile);
            for (const auto* suffix:{"",".bak",".bak.2",".bak.3"})
            {
                auto candidate=readJSON(file+suffix,2*1024*1024);
                if(validAccount(candidate,owner)){result["state"]=candidate;break;}
            }
            return result;
        },[owner,generation](const LLSD& result){
            if(account!=owner||owner!=gAgent.getID()||generation!=accountGeneration) return;
            loading=false;
            configuration=result["config"];
            if (!configuration.isMap())
            {
                gSavedPerAccountSettings.setBOOL("AurexaRPEnabled",false);
                setStatus("Roleplay settings could not be loaded.");
                return;
            }
            state=result["state"].isMap()?result["state"]:LLSD::emptyMap();
            values=decode(savedData()["stats"]);
            backedUp=savedData()["cloud_digest"].asString();
            if(!state["objects"].isArray()||state["objects"].size()>64) state["objects"]=LLSD::emptyArray();
            if(!state["food"].isArray()||state["food"].size()>2000) state["food"]=configuration["food_defaults"];
            if(!state["eaten_items"].isArray()||state["eaten_items"].size()>64) state["eaten_items"]=LLSD::emptyArray();
            if(!state["zones"].isArray()||state["zones"].size()>128) state["zones"]=LLSD::emptyArray();
            if(!state["zone_cooldowns"].isMap()||state["zone_cooldowns"].size()>128) state["zone_cooldowns"]=LLSD::emptyMap();
            if(!state["history"].isArray()||state["history"].size()>144) state["history"]=LLSD::emptyArray();
            const double wall=double(std::time(nullptr));
            collapsedAt=std::time_t(setting(state,"collapsed_at",0,0,wall));
            if(savedData()["offline_eligible"].asBoolean()&&savedData()["options"]["offline"].asBoolean()
               &&!savedData()["options"]["paused"].asBoolean())
            {
                const double checkpoint=setting(state,"checkpoint",wall,0,wall);
                advance(values,rates(),std::min(wall-checkpoint,setting(configuration,"offline_max_seconds",7200,0,86400)));
            }
            dirty=true;
            save();
        })) loading=false;
    }
    const bool next=enabled()&&gAgent.getRegion()&&gAgent.getTeleportState()==LLAgent::TELEPORT_NONE
        &&isAgentAvatarValid()&&gAgentAvatarp->isFullyLoaded()&&configuration.isMap();
    if(next!=running)
    {
        running=next;
        lastTick=now;
        gSavedSettings.setBOOL("AurexaRoleplayActive",running);
        if(running)
        {
            if(!creatorPause)LLFloaterReg::showInstance("aurexa_rp_hud");
            setStatus("Roleplay enabled. Your needs are local to this account.");
        }
        else
        {
            LLFloaterReg::hideInstance("aurexa_rp_hud");
            AurexaRPObjects::cancelPick();
            AurexaRPZones::reset();
            AurexaRPFood::reset();
            AurexaRPWardrobe::reset();
            setStatus("Roleplay paused. Your needs are saved.");
            save();
        }
    }
    const double dt=std::clamp(now-lastTick,0.,2.);
    lastTick=now;
    if(!running) return;
    awayPause=gSavedPerAccountSettings.getBOOL("AurexaRPPauseAway")&&gAgent.getAFK();
    const auto p=rates();
    const auto previous=values;
    step(values,p,dt,paused());
    AurexaRPZones::update(paused()?0.:dt);
    if(!creatorPause)AurexaRPFood::tickWorldEat();
    if(!paused())
    {
        AurexaRPObjects::update(dt);
        AurexaRPFood::update();
        const auto wall=std::time(nullptr);
        if(values[Health]<=0.&&!collapsedAt)
        {
            collapsedAt=wall;
            setStatus("Collapsed. Rest until your recovery timer ends.");
            dirty=true;
        }
        const auto& options=savedData()["options"];
        const bool requiresRest=options.has("collapse_requires_rest")?
            options["collapse_requires_rest"].asBoolean():configuration["collapse_requires_rest"].asBoolean();
        if(collapsedAt&&double(wall-collapsedAt)>=setting(configuration,"collapse_seconds",90,5,3600)
           &&(!requiresRest||AurexaRPZones::contains("Bed")))
        {
            collapsedAt=0;
            values[Health]=std::max(values[Health],setting(configuration,"collapse_recovery",15,1,100));
            dirty=true;
        }
    }
    sanityWash=savedData()["options"]["sanity_desaturation"].asBoolean()?
        F32(deficit(values[Sanity],p.warning)*.32):0.f;
    dirty=dirty||values!=previous;
    if(now>=nextHistory&&!paused())
    {
        nextHistory=now+300.;
        auto& history=state["history"];
        if(history.size()>=144) history.erase(0);
        LLSD point=encode(values);
        point["time"]=F64(std::time(nullptr));
        history.append(point);
        dirty=true;
    }
    for(int i=0;i<Count;++i)
    {
        if(i==Energy&&!p.energyEnabled) continue;
        const auto threshold=warningState[i];
        const int stage=values[i]<=p.critical?2:values[i]<=p.warning?1:0;
        if(stage>threshold&&!paused())
        {
            const auto alert=std::string(labels[i])+(stage==2?" is critical.":" is low.");
            if(savedData()["options"]["chat_warnings"].asBoolean()) notice(alert);
            else setStatus(alert);
            if(gSavedPerAccountSettings.getBOOL("AurexaRPSounds")) make_ui_sound("UISndAlert");
        }
        if(stage>=threshold||values[i]>(threshold==2?p.critical:p.warning)+2.) warningState[i]=stage;
    }
    backupTick(now);
    if(now>=nextSave){nextSave=now+60.;save();}
}
void AurexaRP::drawOverlay(S32 width,S32 height){
 if(!active()||creatorPause||width<1||height<1)return;
 AurexaRPObjects::drawTags();
 const auto threshold=configuration["critical"].asReal();
 const bool health=gSavedPerAccountSettings.getBOOL("AurexaRPConsequences")&&(collapsed()||values[Health]<=threshold);
 const bool sanity=savedData()["options"]["sanity_vignette"].asBoolean()&&values[Sanity]<=threshold;
 if(!health&&!sanity)return;
 const S32 edge=llmax(1,llmin(width,height)/5);for(int n=0;n<16;++n){const S32 a=n*edge/16,b=(n+1)*edge/16;const LLColor4 c(0,0,0,.025f*(1.f-F32(n)/16.f));gl_rect_2d(a,height,width-a,height-b,c);gl_rect_2d(a,b,width-a,a,c);gl_rect_2d(a,height-a,b,a,c);gl_rect_2d(width-b,height-a,width-a,a,c);}
}
