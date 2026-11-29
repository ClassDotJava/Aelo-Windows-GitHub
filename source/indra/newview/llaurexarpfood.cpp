/** Corroborated, own-item-only food signals; no remote avatar inspection. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpfood.h"
#include "llaurexarpfoodpolicy.h"
#include "llaurexarp.h"
#include "llviewercontrol.h"
#include "llsdutil.h"
#include "llsdjson.h"
#include "llaurexarpobjects.h"
#include "llaurexarpobjectpicker.h"
#include "llaurexarpinventorybatch.h"
#include "llaeloflycam.h"
#include "llaurexathemepalette.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llfontgl.h"
#include "llfloateraurexarp.h"
#include "llfloaterreg.h"
#include "llfloaterimnearbychat.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llselectmgr.h"
#include "lltoolmgr.h"
#include "llui.h"
#include "lluiimage.h"
#include "llviewercamera.h"
#include "llviewerregion.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llviewerjointattachment.h"
#include "llviewerinventory.h"
#include "llappearancemgr.h"
#include "llviewerobjectlist.h"
#include "llviewerobject.h"
#include "llinventorymodel.h"
#include "llanimationstates.h"
#include "llframetimer.h"
#include "message.h"
#include "lldir.h"
#include "llfile.h"
#include "llpermissions.h"
#include "llsaleinfo.h"
#include "llviewerassetupload.h"
#include "lltimer.h"
#include "llvoinventorylistener.h"
#include <sstream>
#include <map>
#include <set>
#include <cmath>
#include <deque>
namespace {
struct Candidate {LLUUID object,item;std::string name,key;LLSD rule;};
LLSD attachments;
std::map<LLUUID,Candidate> choices;std::map<std::string,double> cooldown;LLUUID account;
std::map<LLUUID,std::string> temporaryNames;
std::map<LLUUID,bool> previousAnimation;std::map<LLUUID,double> animationUntil,messages;
enum class MealPhase { Idle, Prompt, Attaching, Eating, Detaching };
struct WorldMeal
{
    MealPhase phase = MealPhase::Idle;
    LLUUID object, item, region, owner, animation;
    LLSD recipe, receipt;
    F64 start = 0., deadline = 0.;
    bool trash = false;
};
WorldMeal meal;
std::vector<std::pair<LLUUID, std::string>> visibleLabels;
F64 nextLabels = 0.;
U64 promptGeneration = 0;
LLUUID cleanupAttempt;
F64 cleanupDeadline = 0.;
constexpr std::string_view sharedProtocol=" AeloRPFood/1 ";
struct SharedTouch {LLUUID object,region; F64 until;};
std::deque<SharedTouch> sharedTouches;
std::deque<LLUUID> sharedReceipts;
std::map<LLUUID,F64> sharedPickupRequests;
struct SharedPublish
{
    LLUUID object,region,nonce;
    F64 until=0.;
    LLSD recipe;
};
SharedPublish sharedPublish;

bool busyEating() { return meal.phase != MealPhase::Idle; }

std::string lower(std::string value){LLStringUtil::toLower(value);return value;}
LLSD matched(const LLUUID& item,const std::string& name){
 const auto label=lower(name);
 const llsd::inArray rules(AurexaRP::savedData()["food"]);
 for(const auto& rule:rules)if(item.notNull()&&LLUUID(rule["item"].asString())==item)return rule;
 if(const auto* inventory=gInventory.getLinkedItem(item))
     for(const auto& rule:rules)
         if(inventory->getAssetUUID().notNull()&&rule.has("asset")&&LLUUID(rule["asset"].asString())==inventory->getAssetUUID())
             return rule;
 for(const auto& rule:rules)
     if(!rule.has("world_object")&&!label.empty()&&rule.has("original")&&lower(rule["original"].asString())==label)return rule;
 LLSD best;
 size_t longest=0;
 for(const auto& rule:rules)
 {
     if(rule.has("world_object")) continue;
     const auto keyword=lower(rule["keyword"].asString());
     if(keyword.size()>longest&&AurexaRPFoodPolicy::signal(label,{keyword})){best=rule;longest=keyword.size();}
 }
 return best;
}
LLSD effectsFor(const LLSD& rule)
{
    LLSD result;
    const bool drink=rule["drink"].asBoolean();
    result[drink?"drink":"food"]=std::clamp(rule["food"].asReal(),0.,100.);
    result[drink?"food":"drink"]=std::clamp(rule["secondary"].asReal(),0.,100.);
    for(const auto* key:{"health","sanity","hygiene","energy"})
        result[key]=std::clamp(rule[key].asReal(),-100.,100.);
    return result;
}

bool servingAllowed(const LLSD& rule,const std::string& key)
{
    const auto now=LLDate::now().secondsSinceEpoch();
    const auto day=int(now/86400);
    auto daily=AurexaRP::savedData()["food_daily"];
    if(daily["day"].asInteger()!=day)
    {
        daily=LLSD::emptyMap();
        daily["day"]=day;
    }
    const auto previous=AurexaRP::savedData()["food_cooldowns"][key].asReal();
    if(previous>0.&&now-previous<std::clamp(rule["cooldown"].asReal(),15.,3600.))
    {
        AurexaRP::setStatus("This recipe is still on cooldown.");
        return false;
    }
    const int count=daily["items"][key].asInteger();
    const int cap=rule["daily_cap"].isDefined()?std::clamp(rule["daily_cap"].asInteger(),1,30):6;
    if(count>=cap||daily["total"].asInteger()>=30)
    {
        AurexaRP::setStatus("You reached today’s serving limit.");
        return false;
    }
    return true;
}

bool applyRule(const LLSD& rule,const std::string& key)
{
    if (!servingAllowed(rule,key)) return false;
    const auto now = LLDate::now().secondsSinceEpoch();
    const auto day = int(now / 86400);
    auto daily = AurexaRP::savedData()["food_daily"];
    if (daily["day"].asInteger() != day)
    {
        daily = LLSD::emptyMap();
        daily["day"] = day;
    }
    const int count = daily["items"][key].asInteger();
    auto effects=effectsFor(rule);
    const bool kitchen=AurexaRPZones::contains("Fridge/Kitchen")||AurexaRPObjects::nearType("Fridge/Kitchen");
    if(daily["last"].isDefined()&&daily["last"].asString()!=key)
        effects["sanity"]=std::min(100.,effects["sanity"].asReal()+.6);
    const double scale=(kitchen?std::clamp(AurexaRP::config()["kitchen_bonus"].asReal(),1.,3.):1.)/(1.+.24*count);
    AurexaRP::restore(effects,scale);
    daily["items"][key]=count+1;
    daily["last"]=key;
    daily["total"]=daily["total"].asInteger()+1;
    AurexaRP::data()["food_daily"]=daily;
    AurexaRP::data()["food_cooldowns"][key]=now;
    return true;
}
}
void AurexaRPFood::reset()
{
    meal.trash = false;
    cancelWorldEat();
    visibleLabels.clear();nextLabels=0.;choices.clear();attachments=LLSD::emptyArray();
    messages.clear();temporaryNames.clear();animationUntil.clear();previousAnimation.clear();
    sharedTouches.clear();sharedReceipts.clear();sharedPickupRequests.clear();sharedPublish={};
}
LLSD AurexaRPFood::candidates(){LLSD out=LLSD::emptyArray();for(const auto& pair:choices){LLSD entry;entry["id"]=pair.first;entry["name"]=pair.second.name;entry["item"]=pair.second.item;out.append(entry);}return out;}
bool AurexaRPFood::consume(const LLUUID& id,bool manual){
 if(!AurexaRP::active()||AurexaRP::paused()||busyEating())return false;const auto it=choices.find(id);if(it==choices.end())return false;const auto& c=it->second;auto* object=gObjectList.findObject(c.object);
 if(!object||object->isDead()||!object->isAttachment()||object->getAvatar()!=gAgentAvatarp)return false;
 const double now=LLFrameTimer::getElapsedSeconds(),wall=LLDate::now().secondsSinceEpoch();
 const double duration=std::clamp(c.rule["cooldown"].asReal(),15.,3600.);double age=1.e12;
 if(cooldown.count(c.key))age=std::min(age,now-cooldown[c.key]);const auto saved=AurexaRP::savedData()["food_cooldowns"][c.key].asReal();if(saved>0)age=std::min(age,wall-saved);
 const bool animation=animationUntil.count(c.object)&&now<=animationUntil[c.object],script=messages.count(c.object)&&now<=messages[c.object];
 if(!AurexaRPFoodPolicy::allowed(true,true,manual,animation,script,age,duration)){if(manual&&age<duration)AurexaRP::setStatus("This food is still on cooldown.");return false;}
 if(!applyRule(c.rule,c.key)) return false;
 cooldown[c.key]=now;auto& savedCooldowns=AurexaRP::data()["food_cooldowns"];savedCooldowns[c.key]=wall;
 for(auto i=cooldown.begin();i!=cooldown.end();)if(now-i->second>3600.)i=cooldown.erase(i);else ++i;
 std::vector<std::string> expired;for(auto i=savedCooldowns.beginMap();i!=savedCooldowns.endMap();++i)if(wall-i->second.asReal()>3600.)expired.push_back(i->first);for(const auto& key:expired)savedCooldowns.erase(key);
 while(savedCooldowns.size()>256){auto oldest=savedCooldowns.beginMap();for(auto i=savedCooldowns.beginMap();i!=savedCooldowns.endMap();++i)if(i->second.asReal()<oldest->second.asReal())oldest=i;savedCooldowns.erase(oldest->first);}animationUntil.erase(c.object);messages.erase(c.object);AurexaRP::notice("Consumed "+c.name+".");AurexaRP::save();return true;
}
void AurexaRPFood::message(const LLUUID& object,const LLUUID&,const std::string& text,const std::string& suppliedName){
 if(!AurexaRP::active())return;auto* source=gObjectList.findObject(object);if(!source||!source->isAttachment()||source->getAvatar()!=gAgentAvatarp)return;auto* root=source->getRootEdit();const auto id=root?root->getID():object;if(!choices.count(id)){const auto name=suppliedName.substr(0,255);if(name.empty()||matched(id,name).isUndefined())return;if(temporaryNames.size()<64)temporaryNames[id]=name;}
 std::vector<std::string> signals;for(const auto& term:llsd::inArray(AurexaRP::config()["food_signals"]))signals.push_back(term.asString());
 if(AurexaRPFoodPolicy::signal(text.substr(0,1024),signals))messages[id]=LLFrameTimer::getElapsedSeconds()+std::clamp(AurexaRP::config()["food_signal_seconds"].asReal(),1.,30.);

}
void sharedInstallTick();
void sharedInstallCancel();

void AurexaRPFood::update(){
 if(account!=gAgent.getID()){account=gAgent.getID();reset();cooldown.clear();sharedInstallCancel();}
 sharedInstallTick();
 choices.clear();attachments=LLSD::emptyArray();if(!AurexaRP::active()||!isAgentAvatarValid())return;
 for(const auto& point:gAgentAvatarp->mAttachmentPoints)for(const auto& attached:point.second->mAttachedObjects){auto* o=attached.get();if(!o||o->isDead()||o->isHUDAttachment())continue;const auto item=o->getAttachmentItemID();auto* inventory=gInventory.getItem(item);const auto label=inventory?inventory->getName():temporaryNames.count(o->getID())?temporaryNames[o->getID()]:AurexaRPObjects::name(o);
  if(attachments.size()<64&&!label.empty()){
      LLSD row;row["item"]=item;row["name"]=label;
      // The stock avatar uses these IDs for the hands and ring fingers.
      row["held"]=point.first==5||point.first==6||point.first==41||point.first==42;
      attachments.append(row);
  }
  const auto rule=matched(item.notNull()?item:o->getID(),label);if(rule.isUndefined())continue;Candidate candidate;candidate.object=o->getID();candidate.item=item;candidate.name=label;candidate.key=canonical(rule);candidate.rule=rule;if(choices.size()<64)choices[candidate.object]=candidate;
 }
 const bool drinking=gAgentAvatarp->isMotionActive(ANIM_AGENT_DRINK);const double now=LLFrameTimer::getElapsedSeconds();
 std::map<LLUUID,int> signals;for(const auto& pair:choices){const LLUUID custom(pair.second.rule["animation"].asString());if(custom.notNull())++signals[custom];else if(pair.second.rule["drink"].asBoolean())++signals[ANIM_AGENT_DRINK];}
 for(const auto& pair:choices){const auto& c=pair.second;const LLUUID custom(c.rule["animation"].asString());const bool motion=custom.notNull()?gAgentAvatarp->isMotionActive(custom):(c.rule["drink"].asBoolean()&&drinking);const auto animation=custom.notNull()?custom:ANIM_AGENT_DRINK;if(motion&&!previousAnimation[pair.first]&&signals[animation]==1)animationUntil[pair.first]=now+std::clamp(AurexaRP::config()["food_signal_seconds"].asReal(),1.,30.);previousAnimation[pair.first]=motion;}
 for(auto it=previousAnimation.begin();it!=previousAnimation.end();)if(!choices.count(it->first)){animationUntil.erase(it->first);messages.erase(it->first);it=previousAnimation.erase(it);}else ++it;
 if(gSavedPerAccountSettings.getBOOL("AurexaRPAutoFood"))for(const auto& pair:choices)if(consume(pair.first))break;
 for(auto i=messages.begin();i!=messages.end();)if(i->second<LLFrameTimer::getElapsedSeconds())i=messages.erase(i);else ++i;
}

LLSD AurexaRPFood::learnable(){return attachments;}

std::string AurexaRPFood::category(const LLSD& rule)
{
    const auto category=rule["category"].asString();
    if(!category.empty()) return category;
    return rule["drink"].asBoolean()?"drinks":"meals";
}

std::string AurexaRPFood::canonical(const LLSD& rule)
{
    // Prefer the normalized recipe keyword to prevent aliases of one recipe
    // from resetting its cooldown when a physical item is replaced.
    auto keyword=lower(rule["keyword"].asString().substr(0,80));
    LLStringUtil::trim(keyword);
    if(!keyword.empty()) return "recipe:"+keyword;
    const LLUUID item(rule["item"].asString());
    return item.notNull()?item.asString():std::string();
}

LLSD AurexaRPFood::clean(const LLSD& value)
{
    if(!value.isMap()) return LLSD();
    auto keyword=value["keyword"].asString();
    LLStringUtil::trim(keyword);
    const LLUUID item(value["item"].asString()),animation(value["animation"].asString());
    if(keyword.size()>80||(keyword.empty()&&item.isNull())) return LLSD();
    LLSD out;
    out["keyword"]=keyword;
    out["name"]=value["name"].asString().substr(0,80);
    out["item"]=item.notNull()?item.asString():"";
    if(const LLUUID asset(value["asset"].asString());asset.notNull()) out["asset"]=asset.asString();
    const auto original=value["original"].asString().substr(0,255);
    if(!original.empty()) out["original"]=original;
    out["animation"]=animation.notNull()?animation.asString():"";
    out["drink"]=value["drink"].asBoolean();
    out["favorite"]=value["favorite"].asBoolean();
    const auto category=value["category"].asString();
    static const std::set<std::string> categories{"meals","snacks","drinks","desserts","alcohol","custom"};
    out["category"]=categories.count(category)?category:out["drink"].asBoolean()?"drinks":"custom";
    for(const auto* field:{"food","secondary","health","sanity","energy","hygiene"})
    {
        const auto amount=value[field].asReal();
        if(!std::isfinite(amount)) return LLSD();
        out[field]=std::clamp(amount,(std::string_view(field)=="food"||std::string_view(field)=="secondary")?0.:-100.,100.);
    }
    out["cooldown"]=std::clamp(value["cooldown"].asReal(),15.,3600.);
    out["daily_cap"]=value["daily_cap"].isDefined()?std::clamp(value["daily_cap"].asInteger(),1,30):6;
    // Servings: how many times it can be had before it is used up.
    out["servings"] = value.has("servings") ? std::clamp(value["servings"].asInteger(), 1, 30) : 1;
    out["servings_left"] = value.has("servings_left")
        ? std::clamp(value["servings_left"].asInteger(), 0, out["servings"].asInteger())
        : out["servings"].asInteger();
    if (const auto object = value["world_object"].asUUID(); object.notNull())
    {
        out["world_object"] = object.asString();
        out["eat_seconds"] = value.has("eat_seconds") ? std::clamp(value["eat_seconds"].asInteger(), 1, 30) : 3;
        const auto point = value["attach_to"].asString();
        out["attach_to"] = point == "none" || point == "mouth" ? point : "hand";
        const auto click = value["world_click"].asString();
        out["world_click"] = click == "ctrl" || click == "touch" || click == "eat" ? click : "auto";
        const auto disposal = value["disposal"].asString();
        out["disposal"] = disposal == "keep" || disposal == "trash" || disposal == "leave" ? disposal : "default";
        out["quick_eat"] = value["quick_eat"].asBoolean();
        if(const auto nonce=value["shared_food_nonce"].asUUID();nonce.notNull()) out["shared_food_nonce"]=nonce;
    }
    return out;
}

LLSD AurexaRPFood::portable(LLSD recipe)
{
    for (const auto* field : {"item","animation","asset","original","world_object","servings",
        "eat_seconds","attach_to","world_click","disposal","quick_eat","servings_left","shared_food_nonce"})
        recipe.erase(field);
    return recipe;
}

bool AurexaRPFood::eatLabel(const LLSD& rule)
{
    if(!AurexaRP::active()||AurexaRP::paused()||busyEating())
    {
        AurexaRP::setStatus("Resume Roleplay needs before eating.");
        return false;
    }
    const auto recipe=clean(rule);
    if(recipe.isUndefined()) return false;
    const LLUUID item(recipe["item"].asString());
    if(item.isNull()||!gInventory.getItem(item)||!gInventory.isObjectDescendentOf(item,gInventory.getRootFolderID()))
    {
        AurexaRP::setStatus("Find this food in your inventory before eating.");
        return false;
    }
    if(!applyRule(recipe,canonical(recipe))) return false;
    S32 left=0;
    auto& library=AurexaRP::data()["food"];
    for(S32 i=0;i<library.size();++i)
    {
        if(library[i]["world_object"].asUUID().notNull()||LLUUID(library[i]["item"].asString())!=item) continue;
        left=llmax(0,servingsLeft(library[i])-1);
        library[i]["servings_left"]=left;
        if(left==0) library.erase(i);
        break;
    }
    AurexaRP::save();
    const auto name=recipe["name"].asString();
    if(left>0)
    {
        AurexaRP::notice("You had "+name+" \xC2\xB7 "+std::to_string(left)+(left==1?" serving left.":" servings left."));
        return true;
    }
    // Used up: take it off if you are holding or wearing it, then to the Trash.
    if(isAgentAvatarValid()&&gAgentAvatarp->isWearingAttachment(item))
        LLAppearanceMgr::instance().removeItemFromAvatar(item);
    gInventory.removeItem(item);
    AurexaRP::notice("You finished "+name+". It went to your Trash.");
    return true;
}

S32 AurexaRPFood::servingsLeft(const LLSD& rule)
{
    const S32 servings=rule.has("servings")?std::clamp(rule["servings"].asInteger(),1,30):1;
    return rule.has("servings_left")?std::clamp(rule["servings_left"].asInteger(),0,servings):servings;
}

bool AurexaRPFood::canEat(const LLSD& rule,std::string* why)
{
    const auto say=[why](const char* text){if(why)*why=text;return false;};
    if(!AurexaRP::active()) return say("Roleplay is off");
    if(servingsLeft(rule)<=0) return say("Used up");
    if(rule["world_object"].asUUID().isNull())
    {
        const LLUUID item(rule["item"].asString());
        if(item.isNull()||!gInventory.getItem(item)||!gInventory.isObjectDescendentOf(item,gInventory.getRootFolderID())||
           gInventory.isObjectDescendentOf(item,gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH)))
            return say("Not in your inventory");
    }
    const auto key=canonical(rule);
    const auto now=LLDate::now().secondsSinceEpoch();
    const auto previous=AurexaRP::savedData()["food_cooldowns"][key].asReal();
    if(previous>0.&&now-previous<std::clamp(rule["cooldown"].asReal(),15.,3600.)) return say("Resting");
    const auto& daily=AurexaRP::savedData()["food_daily"];
    if(daily["day"].asInteger()==int(now/86400))
    {
        const int cap=rule["daily_cap"].isDefined()?std::clamp(rule["daily_cap"].asInteger(),1,30):6;
        if(daily["items"][key].asInteger()>=cap||daily["total"].asInteger()>=30) return say("Done for today");
    }
    return true;
}

LLSD AurexaRPFood::ruleForItem(const LLUUID& id)
{
    const auto* item=gInventory.getLinkedItem(id);
    if(!item) return LLSD();
    for(const auto& rule:llsd::inArray(AurexaRP::savedData()["food"]))
    {
        if(rule["world_object"].asUUID().notNull()) continue;
        if(LLUUID(rule["item"].asString())==item->getUUID()) return rule;
    }
    return LLSD();
}

bool AurexaRPFood::eatItem(const LLUUID& id)
{
    const auto rule=ruleForItem(id);
    if(!rule.isMap()) return false;
    std::string why;
    if(!canEat(rule,&why))
    {
        AurexaRP::notice(why=="Resting"?rule["name"].asString()+" needs a short rest before you have it again.":
            why=="Done for today"?"You have had enough "+rule["name"].asString()+" today.":why+".");
        return false;
    }
    if(!eatLabel(rule))
    {
        const auto reason=AurexaRP::status();
        AurexaRP::notice(reason.empty()?std::string("You can't eat that right now."):reason);
        return false;
    }
    return true;
}

namespace
{
LLViewerObject* worldObject(const LLUUID& id)
{
    auto* object = gObjectList.findObject(id);
    return object && !object->isDead() && !object->isAvatar() && !object->isAttachment()
        && object->getRegion() == gAgent.getRegion() ? object : nullptr;
}

bool personallyOwned(LLViewerObject* object)
{
    return object && object->permYouOwner()
        && AurexaRPObjects::owner(object) == gAgent.getID();
}

LLUUID regionID()
{
    return gAgent.getRegion() ? gAgent.getRegion()->getRegionID() : LLUUID::null;
}

bool isSharedFood(const LLViewerObject* object)
{
    return object&&object->flagHandleTouch()&&object->mHudText.starts_with("Shared RP food\n");
}

double clickRange()
{
    const auto& options = AurexaRP::savedData()["options"];
    return options.has("food_range") ? std::clamp(options["food_range"].asReal(), 1., 12.) : 3.;
}

bool inRange(const LLViewerObject& object)
{
    return (object.getPositionGlobal() - gAgent.getPositionGlobal()).length() <= clickRange();
}

LLSD boundRecipe(const LLUUID& id)
{
    for (const auto& row : llsd::inArray(AurexaRP::savedData()["food"]))
        if (row["world_object"].asUUID() == id) return row;
    return {};
}

bool pickUpEmptySharedFood(LLViewerObject& object,const LLSD& recipe,F64 now)
{
    if(!object.permYouOwner()||!object.permMove()||object.isPermanentEnforced()||!gInventory.isInventoryUsable()
        ||LLToolMgr::instance().inEdit()||!gMessageSystem) return false;
    const auto id=object.getID();
    const auto disposition=recipe["disposal"].asString();
    if(disposition!="keep"&&disposition!="trash") return false;
    for(auto i=sharedPickupRequests.begin();i!=sharedPickupRequests.end();)
        if(i->second<=now) i=sharedPickupRequests.erase(i); else ++i;
    if(sharedPickupRequests.count(id)) return true;
    const bool trash=disposition=="trash"&&RPInventory::trashCapacity(1);
    const auto folder=gInventory.findCategoryUUIDForType(trash?LLFolderType::FT_TRASH:LLFolderType::FT_OBJECT);
    if(folder.isNull()||!gInventory.getCategory(folder)) return false;

    // One owned root, using the same single-object inventory transaction as Take/Delete.
    LLMessageSystem* msg=gMessageSystem;
    msg->newMessageFast(_PREHASH_DeRezObject);
    msg->nextBlockFast(_PREHASH_AgentData);
    msg->addUUIDFast(_PREHASH_AgentID,gAgent.getID());
    msg->addUUIDFast(_PREHASH_SessionID,gAgent.getSessionID());
    msg->nextBlockFast(_PREHASH_AgentBlock);
    msg->addUUIDFast(_PREHASH_GroupID,gAgent.getGroupID());
    msg->addU8Fast(_PREHASH_Destination,trash?DRD_TRASH:DRD_TAKE_INTO_AGENT_INVENTORY);
    msg->addUUIDFast(_PREHASH_DestinationID,folder);
    msg->addUUIDFast(_PREHASH_TransactionID,LLUUID::generateNewID());
    msg->addU8Fast(_PREHASH_PacketCount,1);
    msg->addU8Fast(_PREHASH_PacketNumber,0);
    msg->nextBlockFast(_PREHASH_ObjectData);
    msg->addU32Fast(_PREHASH_ObjectLocalID,object.getLocalID());
    msg->sendReliable(object.getRegion()->getHost());
    sharedPickupRequests[id]=now+10.;
    AurexaRP::notice(trash?"Requested pickup of the empty food into Trash.":disposition=="trash"?
        "Trash is unavailable. Requested pickup into Objects instead.":"Requested pickup of the empty food into Objects.");
    return true;
}

LLViewerInventoryItem* ownInventoryObject(const LLUUID& id)
{
    auto* item = id.notNull() ? gInventory.getItem(id) : nullptr;
    return item && item->isFinished() && item->getType() == LLAssetType::AT_OBJECT
        && item->getPermissions().getOwner() == gAgent.getID()
        && gInventory.isObjectDescendentOf(id, gInventory.getRootFolderID()) ? item : nullptr;
}

bool equipped(const LLUUID& item)
{
    return item.notNull() && isAgentAvatarValid() && gAgentAvatarp->isWearingAttachment(item);
}

LLUUID confirmedAttachment()
{
    auto* object = gObjectList.findObject(meal.object);
    return object && !object->isDead() && isAgentAvatarValid() && object->isAttachment()
        && object->getAvatar() == gAgentAvatarp ? object->getAttachmentItemID() : LLUUID::null;
}

void stopMealAnimation()
{
    if (meal.animation.notNull() && gAgent.getRegion() && meal.owner == gAgent.getID())
        gAgent.sendAnimationRequest(meal.animation, ANIM_REQUEST_STOP);
    meal.animation.setNull();
}

void clearMeal()
{
    stopMealAnimation();
    meal = {};
    ++promptGeneration;
}

void clearCleanup()
{
    cleanupAttempt.setNull();
    if (!AurexaRP::savedData()["food_pending"].isMap()) return;
    AurexaRP::data().erase("food_pending");
    AurexaRP::save();
}

void recoverInterruptedAttachment(F64 now)
{
    const auto& pending = AurexaRP::savedData()["food_pending"];
    if (!pending.isMap() || !isAgentAvatarValid()) return;
    const auto age = LLDate::now().secondsSinceEpoch() - pending["time"].asReal();
    if (age < 0. || age > 120.)
    {
        clearCleanup();
        return;
    }
    auto item = pending["item"].asUUID();
    if (item.isNull())
    {
        auto* object = gObjectList.findObject(pending["object"].asUUID());
        if (object && object->isAttachment() && object->getAvatar() == gAgentAvatarp)
            item = object->getAttachmentItemID();
    }
    if (item.notNull() && equipped(item))
    {
        if (cleanupAttempt != item)
        {
            cleanupAttempt = item;
            cleanupDeadline = now + 10.;
            gAgentAvatarp->detachAttachmentIntoInventory(item);
            AurexaRP::setStatus("Returning interrupted food to inventory.");
        }
        else if (now >= cleanupDeadline)
        {
            clearCleanup();
            AurexaRP::setStatus("Check Worn Items for the interrupted food.");
        }
    }
    else if (age > 12.) clearCleanup();
}

void saveMealHistory(const std::string& disposition)
{
    meal.receipt["disposition"] = disposition;
    auto& rows = AurexaRP::data()["eaten_items"];
    if (!rows.isArray()) rows = LLSD::emptyArray();
    const auto id = meal.receipt["id"].asUUID();
    for (auto& row : llsd::inArray(rows))
    {
        if (row["id"].asUUID() != id) continue;
        row = meal.receipt;
        AurexaRP::save();
        return;
    }
    while (rows.size() >= 64) rows.erase(0);
    rows.append(meal.receipt);
    AurexaRP::save();
}

void recordMeal(const std::string& disposition)
{
    const auto name = meal.recipe["name"].asString();
    if (meal.receipt.isMap())
    {
        saveMealHistory(disposition);
        std::string changes;
        for (const auto* key : AurexaRPStats::keys)
        {
            const auto value = meal.receipt["effects"][key].asReal();
            if (std::abs(value) >= .1)
                changes += (changes.empty() ? "" : ", ") + llformat("%+.1f %s", value, key);
        }
        const auto summary = "Ate " + name + (changes.empty() ? "" : " (" + changes + ")") + ". " + disposition;
        AurexaRP::notice(summary);
        if (meal.receipt["trashed"].asBoolean())
        {
            LLSD args;
            args["SUMMARY"] = summary;
            const auto receipt = meal.receipt["id"].asUUID();
            const auto owner = gAgent.getID();
            LLNotificationsUtil::add("AurexaRPFoodAte", args, LLSD(),
                [receipt,owner](const LLSD& notification, const LLSD& response)
                {
                    if (owner == gAgent.getID() && LLNotificationsUtil::getSelectedOption(notification,response) == 0)
                    {
                        const bool restored = AurexaRPFood::restoreWorldMeal(receipt,true);
                        AurexaRP::setStatus(restored ? "Meal undone." : "Undo expired. Check Eaten Items to restore the item.");
                    }
                    return false;
                });
        }
    }
    clearMeal();
}

void startEating()
{
    meal.phase = MealPhase::Eating;
    meal.start = LLFrameTimer::getElapsedSeconds();
    const double speed = AurexaRP::interactionSpeed(AurexaRP::InteractionKind::Meal,
        meal.recipe["drink"].asBoolean() ? "Drink" : "Food");
    const int seconds = std::clamp(meal.recipe["eat_seconds"].asInteger(), 1, 30);
    meal.deadline = meal.start + seconds / speed;
    const auto animation = meal.recipe["animation"].asUUID();
    if (animation.notNull() && isAgentAvatarValid() && !gAgentAvatarp->isMotionActive(animation))
    {
        meal.animation = animation;
        gAgent.sendAnimationRequest(animation, ANIM_REQUEST_START);
    }
}

void finishDetach()
{
    if (!meal.receipt.isMap())
    {
        clearMeal();
        return;
    }
    auto* item = ownInventoryObject(meal.item);
    if (item)
    {
        meal.receipt["item"] = item->getUUID();
        meal.receipt["parent"] = item->getParentUUID();
        meal.receipt["asset"] = item->getAssetUUID();
        for (auto& label : llsd::inArray(AurexaRP::data()["food"]))
        {
            if (label["world_object"].asUUID() != meal.object) continue;
            label["item"] = item->getUUID();
            label["asset"] = item->getAssetUUID();
            break;
        }
    }
    if (!meal.trash || !item)
    {
        recordMeal(item ? "Kept in inventory." : "Check your inventory for the food item.");
        return;
    }
    const auto trash = gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
    if (trash.isNull() || !gInventory.isCategoryComplete(trash)
        || gInventory.isObjectDescendentOf(meal.item, trash))
    {
        recordMeal("Trash is unavailable. Kept in inventory.");
        return;
    }
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    gInventory.collectDescendents(trash, folders, items, LLInventoryModel::INCLUDE_TRASH);
    const auto capacity = gSavedSettings.getU32("InventoryTrashMaxCapacity");
    const bool complete = std::all_of(folders.begin(), folders.end(), [](const auto& folder)
    {
        return folder && gInventory.isCategoryComplete(folder->getUUID());
    });
    const bool space = complete && (!capacity || folders.size() + items.size() + 1 < capacity);
    if (!AurexaRPFoodPolicy::trashEligible(meal.trash, AurexaRP::savedData()["options"]["food_trash_consent"].asBoolean(),
        meal.region == regionID(), !equipped(meal.item), item != nullptr, space))
    {
        recordMeal(!complete ? "Trash is still loading. Kept in inventory."
            : space ? "Kept in inventory." : "Trash is near its limit. Kept in inventory.");
        return;
    }
    gInventory.changeItemParent(item, trash, true);
    const auto* moved = gInventory.getItem(meal.item);
    const bool inTrash = moved && moved->getParentUUID() == trash;
    meal.receipt["trashed"] = inTrash;
    recordMeal(inTrash ? "Moved to Trash. Undo is available in Eaten items." : "Kept in inventory.");
}

void detachMeal()
{
    stopMealAnimation();
    meal.phase = MealPhase::Detaching;
    meal.deadline = LLFrameTimer::getElapsedSeconds() + 10.;
    if (equipped(meal.item))
        gAgentAvatarp->detachAttachmentIntoInventory(meal.item);
}

void startWorldMeal()
{
    auto* object = worldObject(meal.object);
    if (!AurexaRP::active() || AurexaRP::paused() || meal.region != regionID()
        || !object || !inRange(*object) || !boundRecipe(meal.object).isMap()
        || !servingAllowed(meal.recipe, AurexaRPFood::canonical(meal.recipe)))
    {
        AurexaRP::setStatus("Food is unavailable or too far away.");
        clearMeal();
        return;
    }
    const auto pointName = meal.recipe["attach_to"].asString();
    const bool lastServing = meal.recipe["servings_left"].asInteger() <= 1;
    const bool wantsAttachment = pointName != "none" && meal.recipe["disposal"].asString() != "leave"
        && lastServing && personallyOwned(object)
        && object->getRootEdit() == object && !object->isPermanentEnforced()
        && !AurexaRP::savedData()["food_pending"].isMap()
        && isAgentAvatarValid() && !gAgentAvatarp->isSitting() && gAgentAvatarp->canAttachMoreObjects();
    if (wantsAttachment && !LLToolMgr::instance().inEdit())
    {
        // Default avatar attachment points are Right Hand (6) and Mouth (11).
        const U8 slot = pointName == "mouth" ? 11 : 6;
        const auto point = gAgentAvatarp->mAttachmentPoints.find(slot);
        auto& select = LLSelectMgr::instance();
        if (point != gAgentAvatarp->mAttachmentPoints.end() && point->second
            && point->second->mAttachedObjects.empty() && select.getSelection()->isEmpty())
        {
            auto selection = select.selectObjectAndFamily(object, false, true);
            if (selection.notNull() && selection->getFirstRootObject() == object)
            {
                meal.phase = MealPhase::Attaching;
                meal.deadline = LLFrameTimer::getElapsedSeconds() + 8.;
                auto& pending = AurexaRP::data()["food_pending"];
                pending["object"] = meal.object;
                pending["time"] = LLDate::now().secondsSinceEpoch();
                AurexaRP::save();
                select.sendAttach(selection, slot, false);
                return;
            }
        }
    }
    AurexaRP::setStatus("Eating locally. The object stays in the world.");
    startEating();
}

void acceptMeal()
{
    if (!AurexaRP::active() || meal.phase != MealPhase::Prompt) return;
    const auto disposal = meal.recipe["disposal"].asString();
    const auto& options = AurexaRP::savedData()["options"];
    // Your own finished food goes back to your inventory unless it was
    // labelled to go to the Trash.
    meal.trash = disposal == "trash";
    auto* object = worldObject(meal.object);
    const bool canTrash = personallyOwned(object) && object->getRootEdit() == object
        && meal.recipe["attach_to"].asString() != "none" && meal.recipe["servings_left"].asInteger() <= 1;
    if (meal.trash && canTrash && !options["food_trash_consent"].asBoolean())
    {
        const auto generation = promptGeneration;
        LLNotificationsUtil::add("AurexaRPFoodTrashConsent", LLSD(), LLSD(),
            [generation](const LLSD& notification, const LLSD& response)
            {
                if (generation != promptGeneration || !AurexaRP::active()) return false;
                meal.trash = LLNotificationsUtil::getSelectedOption(notification, response) == 0;
                if (meal.trash)
                {
                    AurexaRP::data()["options"]["food_trash_consent"] = true;
                    AurexaRP::save();
                }
                startWorldMeal();
                return false;
            });
        return;
    }
    meal.trash = meal.trash && canTrash;
    startWorldMeal();
}
}

LLSD AurexaRPFood::worldRecipe(const LLUUID& id)
{
    auto* object = worldObject(id);
    if (!object) return {};
    auto recipe = boundRecipe(id);
    if (recipe.isMap()) return recipe;
    auto name = AurexaRPObjects::name(object).substr(0, 80);
    LLStringUtil::trim(name);
    const auto normalized=lower(name);
    if (!normalized.empty())
    {
        for (const auto& candidate : llsd::inArray(AurexaRP::savedData()["food"]))
        {
            if (lower(candidate["original"].asString()) != normalized) continue;
            if (recipe.isMap()) { recipe = LLSD(); break; }
            recipe = portable(candidate);
        }
    }
    if (name.empty()) name = "World food";
    recipe["world_object"] = id;
    recipe["name"] = name;
    recipe["keyword"] = name;
    recipe["original"] = name;
    if (!recipe.has("category"))
    {
        recipe["category"] = "meals";
        recipe["food"] = 25;
        recipe["sanity"] = 2;
        recipe["cooldown"] = 30;
    }
    recipe["world_click"] = "auto";
    return clean(recipe);
}

namespace
{
// Serve to others: the shared food script goes into your food by itself.
// The viewer checks the food's contents, creates "Aelo shared food" if it
// is missing, uploads the script and starts it, then publishes the label.
constexpr const char* sharedScriptName = "Aelo shared food";
class SharedFoodInstaller final : public LLVOInventoryListener
{
public:
    enum class Phase { Idle, Looking, Uploading, Starting };
    void begin(LLViewerObject* object, const LLSD& recipe)
    {
        cancel();
        mObject = object->getID();
        mRecipe = recipe;
        mPhase = Phase::Looking;
        mCreated = false;
        mUntil = LLFrameTimer::getElapsedSeconds() + 25.;
        mNextAsk = 0.;
        registerVOInventoryListener(object, nullptr);
        requestVOInventory();
        AurexaRP::setStatus("Getting your food ready to share\xE2\x80\xA6");
    }
    void cancel()
    {
        if (mPhase != Phase::Idle) removeVOInventoryListener();
        mPhase = Phase::Idle;
    }
    bool busy() const { return mPhase != Phase::Idle; }
    void inventoryChanged(LLViewerObject* object, LLInventoryObject::object_list_t* inventory, S32, void*) override
    {
        if (mPhase != Phase::Looking || !object || object->getID() != mObject || !inventory) return;
        for (const auto& entry : *inventory)
            if (entry && entry->getType() == LLAssetType::AT_LSL_TEXT && entry->getName() == sharedScriptName)
            {
                upload(object, entry->getUUID());
                return;
            }
        if (!mCreated)
        {
            // Same as Contents → New Script, with our own name.
            LLPermissions perm;
            perm.init(gAgent.getID(), gAgent.getID(), LLUUID::null, LLUUID::null);
            perm.initMasks(PERM_ALL, PERM_ALL, PERM_NONE, PERM_NONE, PERM_MOVE | PERM_TRANSFER);
            LLPointer<LLViewerInventoryItem> script = new LLViewerInventoryItem(LLUUID::null, LLUUID::null, perm, LLUUID::null,
                LLAssetType::AT_LSL_TEXT, LLInventoryType::IT_LSL, sharedScriptName, "Aelo roleplay shared food",
                LLSaleInfo::DEFAULT, LLInventoryItemFlags::II_FLAGS_NONE, time_corrected());
            object->saveScript(script, true, true, LLUUID::null);
            mCreated = true;
            mNextAsk = LLFrameTimer::getElapsedSeconds() + 1.;
        }
    }
    void tick()
    {
        if (mPhase == Phase::Idle) return;
        const auto now = LLFrameTimer::getElapsedSeconds();
        auto* object = gObjectList.findObject(mObject);
        if (!object || object->isDead())
        {
            cancel();
            AurexaRP::setStatus("The food is out of view. Stand near it and choose Serve to others again.");
            return;
        }
        if (now > mUntil)
        {
            cancel();
            AurexaRP::setStatus(object->getRegion() && object->getRegion()->getCapability("UpdateScriptTask").empty() ?
                "This region doesn't allow adding scripts. Copy the script and add it by hand instead." :
                "The food script didn't start. Scripts may be off on this land; try your home or a sandbox.");
            return;
        }
        if (mPhase == Phase::Looking && now >= mNextAsk)
        {
            mNextAsk = now + 1.;
            requestVOInventory();
        }
        if (mPhase == Phase::Starting && object->flagHandleTouch())
        {
            // Running: hand over to the usual publish.
            const auto recipe = mRecipe;
            cancel();
            AurexaRPFood::publishShared(recipe);
        }
    }
private:
    void upload(LLViewerObject* object, const LLUUID& item)
    {
        llifstream file(gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "aurexa_shared_food.lsl"));
        std::ostringstream source;
        source << file.rdbuf();
        const auto url = object->getRegion() ? object->getRegion()->getCapability("UpdateScriptTask") : std::string();
        if (source.str().empty() || url.empty())
        {
            cancel();
            AurexaRP::setStatus(source.str().empty() ? "The shared food script is missing from this installation." :
                "This region doesn't allow adding scripts. Copy the script and add it by hand instead.");
            return;
        }
        mPhase = Phase::Uploading;
        mUntil = LLFrameTimer::getElapsedSeconds() + 30.;
        const auto objectID = object->getID();
        auto info = std::make_shared<LLScriptAssetUpload>(objectID, item, std::string("mono"), true, LLUUID::null, source.str(),
            [this, objectID](LLUUID, LLUUID, LLUUID, LLSD response)
            {
                if (mObject != objectID || mPhase != Phase::Uploading) return;
                if (response.has("compiled") && !response["compiled"].asBoolean())
                {
                    cancel();
                    AurexaRP::setStatus("The food script couldn't be compiled here. Copy the script and add it by hand instead.");
                    return;
                }
                mPhase = Phase::Starting;
                mUntil = LLFrameTimer::getElapsedSeconds() + 15.;
                AurexaRP::setStatus("Food script added. Starting it\xE2\x80\xA6");
            },
            [this, objectID](LLUUID, LLUUID, LLSD, std::string reason)
            {
                if (mObject != objectID) return true;
                cancel();
                AurexaRP::setStatus("The food script couldn't be added: " + reason);
                return true;
            });
        LLViewerAssetUpload::EnqueueInventoryUpload(url, info);
        AurexaRP::setStatus("Adding the food script\xE2\x80\xA6");
    }
    LLUUID mObject;
    LLSD mRecipe;
    Phase mPhase = Phase::Idle;
    bool mCreated = false;
    F64 mUntil = 0., mNextAsk = 0.;
};
// Lives for the whole session.
SharedFoodInstaller& installer() { static auto* value = new SharedFoodInstaller; return *value; }
}
void sharedInstallTick() { installer().tick(); }
void sharedInstallCancel() { installer().cancel(); }

bool AurexaRPFood::publishShared(const LLSD& value)
{
    auto recipe=clean(value);
    const auto id=recipe["world_object"].asUUID();
    auto* object=worldObject(id);
    const auto now=LLFrameTimer::getElapsedSeconds();
    if(!AurexaRP::active()||!object||object->getRootEdit()!=object||!object->permYouOwner()
        ||(object->getPositionGlobal()-gAgent.getPositionGlobal()).length()>8.)
    {
        AurexaRP::setStatus("Stand within 8 m of a food object you own, and select its root prim.");
        return false;
    }
    if(now<sharedPublish.until)
    {
        AurexaRP::setStatus("Waiting for the shared food script to confirm the last publish.");
        return false;
    }
    if(!object->flagHandleTouch())
    {
        // No script yet: add it, then publish once it runs.
        if(!object->permModify())
        {
            AurexaRP::setStatus("You can't add scripts to this food (it isn't modifiable). Use food you made or can edit.");
            return false;
        }
        if(installer().busy()) { AurexaRP::setStatus("Still getting your food ready to share…"); return false; }
        installer().begin(object,recipe);
        return true;
    }
    if(AurexaRP::savedData()["food"].size()>=2000&&!boundRecipe(id).isMap())
    {
        AurexaRP::setStatus("Remove a food label before adding another. The library holds 2,000 recipes.");
        return false;
    }
    LLSD setup;
    const auto nonce=LLUUID::generateNewID();
    recipe["name"]=utf8str_truncate(value["name"].asString(),80);
    setup["object"]=id;
    setup["nonce"]=nonce;
    setup["name"]=recipe["name"];
    setup["uses"]=recipe["servings"];
    setup["disposal"]=recipe["disposal"];
    setup["effects"]=LLSD::emptyArray();
    const auto effects=effectsFor(recipe);
    for(const auto* key:AurexaRPStats::keys) setup["effects"].append(effects[key]);
    sharedPublish={id,regionID(),nonce,now+8.,std::move(recipe)};
    LLFloaterIMNearbyChat::sendChatFromViewer("/271643 "+boost::json::serialize(LlsdToJson(setup)),CHAT_TYPE_WHISPER,false);
    AurexaRP::setStatus("Publishing shared food. Wait for confirmation from the object.");
    return true;
}

bool AurexaRPFood::sharedFoodMessage(const LLUUID& id,const LLUUID& owner,const std::string& text)
{
    if(!AurexaRP::active()||text.size()>1024) return false;
    const auto marker=text.find(sharedProtocol);
    if(marker==std::string::npos) return false;
    auto* object=worldObject(id);
    if(!object||object->getRootEdit()!=object) return false;
    boost::system::error_code error;
    const auto json=boost::json::parse(text.substr(marker+sharedProtocol.size()),error);
    if(error||!json.is_object()) return false;
    const auto payload=LlsdFromJson(json);
    const auto kind=payload["kind"].asString();
    const auto now=LLFrameTimer::getElapsedSeconds();
    if(kind=="saved"||kind=="failed")
    {
        if(owner!=gAgent.getID()||sharedPublish.object!=id||sharedPublish.region!=regionID()
            ||now>=sharedPublish.until||payload["nonce"].asUUID()!=sharedPublish.nonce) return false;
        if(kind=="saved")
        {
            auto& library=AurexaRP::data()["food"];
            S32 index=0;
            for(;index<library.size();++index)
                if(library[index]["world_object"].asUUID()==id) break;
            if(index<2000)
            {
                sharedPublish.recipe["world_click"]="touch";
                sharedPublish.recipe["shared_food_nonce"]=sharedPublish.nonce;
                library[index]=std::move(sharedPublish.recipe);
                AurexaRP::save();
            }
        }
        sharedPublish={};
        AurexaRP::notice(text.substr(0,marker));
        return true;
    }
    if(kind=="depleted")
    {
        if(owner!=gAgent.getID()||!isSharedFood(object)||(sharedPublish.object==id&&now<sharedPublish.until)) return false;
        const auto recipe=boundRecipe(id);
        const auto nonce=recipe["shared_food_nonce"].asUUID();
        if(nonce.isNull()||payload["nonce"].asUUID()!=nonce||payload["disposal"]!=recipe["disposal"]) return false;
        if(!pickUpEmptySharedFood(*object,recipe,now))
            AurexaRP::notice("Shared food is empty. Touch it again when it can be picked up, or take it manually.");
        return true;
    }
    if(kind!="served"||payload["avatar"].asUUID()!=gAgent.getID()||AurexaRP::paused()) return false;
    const auto receipt=payload["receipt"].asUUID();
    if(receipt.isNull()||std::find(sharedReceipts.begin(),sharedReceipts.end(),receipt)!=sharedReceipts.end()) return false;
    const auto touch=std::find_if(sharedTouches.begin(),sharedTouches.end(),[&](const SharedTouch& pending){
        return pending.object==id&&pending.region==regionID()&&now<pending.until;
    });
    if(touch==sharedTouches.end()) return false;
    const auto& incoming=payload["effects"];
    if(!incoming.isArray()||incoming.size()!=AurexaRPStats::Count) return false;
    LLSD effects;
    for(S32 i=0;i<AurexaRPStats::Count;++i)
    {
        const auto& value=incoming[i];
        if((!value.isReal()&&!value.isInteger())||!std::isfinite(value.asReal())) return false;
        effects[AurexaRPStats::keys[i]]=std::clamp(value.asReal(),i==AurexaRPStats::Food||i==AurexaRPStats::Drink?0.:-100.,100.);
    }
    sharedTouches.erase(touch);
    if(sharedReceipts.size()>=32) sharedReceipts.pop_front();
    sharedReceipts.push_back(receipt);
    AurexaRP::restore(effects);
    AurexaRP::save();
    AurexaRP::notice(text.substr(0,marker));
    return true;
}

namespace
{
bool promptWorldMeal(const LLSD& recipe)
{
    auto* object = worldObject(recipe["world_object"].asUUID());
    if (!object) return false;
    if (busyEating()) return true;
    if (recipe["servings_left"].asInteger() <= 0)
    {
        AurexaRP::setStatus("No servings left. Edit the label to refill this food.");
        return true;
    }
    if (!inRange(*object))
    {
        AurexaRP::setStatus(llformat("Move within %.1f m to eat this food.", clickRange()));
        return true;
    }
    if (!servingAllowed(recipe, AurexaRPFood::canonical(recipe))) return true;
    meal.phase = MealPhase::Prompt;
    meal.object = object->getID();
    meal.region = regionID();
    meal.owner = gAgent.getID();
    meal.recipe = recipe;
    const bool limited = personallyOwned(object) && (!object->permCopy() || !object->permTransfer());
    if (recipe["quick_eat"].asBoolean() && !limited)
    {
        acceptMeal();
        return true;
    }
    LLSD args;
    args["FOOD"] = recipe["name"];
    args["WARNING"] = limited ? "This item has restricted copy or transfer permissions. An only copy can be recovered until Trash is emptied." : "";
    const auto generation = ++promptGeneration;
    LLNotificationsUtil::add("AurexaRPFoodEat", args, LLSD(),
        [generation](const LLSD& notification, const LLSD& response)
        {
            if (generation != promptGeneration || !AurexaRP::active()) return false;
            const auto action = LLNotificationsUtil::getSelectedOption(notification, response);
            if (action == 0) acceptMeal();
            else
            {
                const auto recipe = meal.recipe;
                clearMeal();
                if (action == 1)
                    if (auto* floater = dynamic_cast<LLFloaterAurexaRP*>(LLFloaterReg::showInstance("aurexa_roleplay")))
                        floater->inspectWorldFood(recipe);
            }
            return false;
        });
    return true;
}
}

bool AurexaRPFood::worldClick(S32 x, S32 y, MASK mask)
{
    const auto& options = AurexaRP::savedData()["options"];
    if (!AurexaRP::active() || AurexaRP::paused() || AeloFlycam::active() || LLToolMgr::instance().inEdit()
        || gAgentCamera.cameraMouselook() || (mask & (MASK_ALT | MASK_SHIFT))
        || (options.has("food_eat_click") && !options["food_eat_click"].asBoolean())) return false;
    const auto picked = AurexaRPObjectPicker::raycastWorld(x,y,mask).getObject();
    if (!picked || picked->isAvatar() || picked->isAttachment()) return false;
    auto* root = picked->getRootEdit();
    if(isSharedFood(root))
    {
        const auto now=LLFrameTimer::getElapsedSeconds();
        while(!sharedTouches.empty()&&(sharedTouches.front().until<=now||sharedTouches.size()>=8)) sharedTouches.pop_front();
        sharedTouches.push_back({root->getID(),regionID(),now+5.});
        return false;
    }
    if(visibleLabels.empty()) return false;
    auto recipe = boundRecipe(picked->getID());
    if (!recipe.isMap() && root && root != picked.get()) recipe = boundRecipe(root->getID());
    if (!recipe.isMap()) return false;
    recipe = clean(recipe);
    const bool scripted = picked->flagHandleTouch() || picked->getClickAction() || (root && (root->flagHandleTouch() || root->getClickAction()));
    return AurexaRPFoodPolicy::clickToEat(recipe["world_click"].asString(),scripted,mask & MASK_CONTROL) && promptWorldMeal(recipe);
}

bool AurexaRPFood::eatWorldLabel(const LLUUID& id)
{
    if (!AurexaRP::active() || AurexaRP::paused() || AeloFlycam::active() || LLToolMgr::instance().inEdit()
        || gAgentCamera.cameraMouselook()) return false;
    auto* object = worldObject(id);
    if (!object || isSharedFood(object->getRootEdit()))
    {
        AurexaRP::setStatus("Touch a shared food in-world to take a serving.");
        return false;
    }
    const auto recipe = clean(boundRecipe(id));
    return recipe.isMap() && promptWorldMeal(recipe);
}

bool AurexaRPFood::cancelWorldEat()
{
    if (!busyEating() || meal.phase == MealPhase::Detaching) return false;
    if (meal.owner != gAgent.getID())
    {
        clearMeal();
        return false;
    }
    const auto phase = meal.phase;
    meal.trash = false;
    if (phase == MealPhase::Attaching)
    {
        // An attach acknowledgement may still arrive. Observe it before cleanup.
        meal.recipe = LLSD();
    }
    else if (meal.item.notNull()) detachMeal();
    else clearMeal();
    AurexaRP::setStatus("Eating canceled.");
    return true;
}

bool AurexaRPFood::worldContext(S32 x, S32 y, MASK mask)
{
    if (!AurexaRP::active() || mask != MASK_CONTROL || visibleLabels.empty()
        || AeloFlycam::active() || LLToolMgr::instance().inEdit() || gAgentCamera.cameraMouselook()) return false;
    const auto picked = AurexaRPObjectPicker::raycastWorld(x,y,mask).getObject();
    if (!picked || picked->isAvatar() || picked->isAttachment()) return false;
    const auto* root = picked->getRootEdit();
    auto recipe = boundRecipe(picked->getID());
    if (!recipe.isMap() && root) recipe = boundRecipe(root->getID());
    if (!recipe.isMap()) return false;
    if (auto* floater = dynamic_cast<LLFloaterAurexaRP*>(LLFloaterReg::showInstance("aurexa_roleplay")))
        floater->inspectWorldFood(recipe);
    return true;
}

void AurexaRPFood::tickWorldEat()
{
    if (!AurexaRP::active()) return;
    if (busyEating() && meal.owner != gAgent.getID()) clearMeal();
    const auto now = LLFrameTimer::getElapsedSeconds();
    if(sharedPublish.nonce.notNull()&&(now>=sharedPublish.until||sharedPublish.region!=regionID()))
    {
        sharedPublish={};
        AurexaRP::setStatus("Shared food did not confirm. Check that the script is running in the root prim and try again.");
    }
    if (now >= nextLabels)
    {
        nextLabels = now + .25;
        visibleLabels.clear();
        for (const auto& rule : llsd::inArray(AurexaRP::savedData()["food"]))
        {
            const auto id = rule["world_object"].asUUID();
            auto* object = id.notNull() ? worldObject(id) : nullptr;
            if (object && (object->getPositionGlobal() - gAgent.getPositionGlobal()).lengthSquared() <= 1024.)
                visibleLabels.emplace_back(id, rule["name"].asString());
            if (visibleLabels.size() == 32) break;
        }
    }
    if (!busyEating())
    {
        recoverInterruptedAttachment(now);
        return;
    }
    if (meal.phase != MealPhase::Detaching && (meal.region != regionID() || AurexaRP::paused()))
        cancelWorldEat();
    if (meal.phase == MealPhase::Detaching && meal.region != regionID()) meal.trash = false;
    if (meal.phase == MealPhase::Attaching)
    {
        const auto item = confirmedAttachment();
        if (item.notNull())
        {
            meal.item = item;
            AurexaRP::data()["food_pending"]["item"] = item;
            AurexaRP::save();
            if (meal.recipe.isMap()) startEating();
            else detachMeal();
        }
        else if (now >= meal.deadline)
        {
            if (meal.recipe.isMap() && worldObject(meal.object))
            {
                AurexaRP::setStatus("Attachment did not complete. Eating locally.");
                startEating();
            }
            else clearMeal();
        }
        return;
    }
    if (meal.phase == MealPhase::Detaching)
    {
        if (!equipped(meal.item) && ownInventoryObject(meal.item))
        {
            clearCleanup();
            finishDetach();
        }
        else if (now >= meal.deadline)
            recordMeal("Detach could not be confirmed. Check your worn items and inventory.");
        return;
    }
    if (meal.phase != MealPhase::Eating) return;
    auto* object = meal.item.isNull() ? worldObject(meal.object) : nullptr;
    if (meal.item.isNull() ? !object || !inRange(*object) : !equipped(meal.item))
    {
        cancelWorldEat();
        return;
    }
    if (now < meal.deadline) return;
    const auto before = AurexaRP::stats();
    const auto key = canonical(meal.recipe);
    if (!boundRecipe(meal.object).isMap() || !applyRule(meal.recipe, key))
    {
        cancelWorldEat();
        return;
    }
    meal.receipt["id"] = LLUUID::generateNewID();
    meal.receipt["name"] = meal.recipe["name"];
    meal.receipt["time"] = LLDate::now().secondsSinceEpoch();
    meal.receipt["object"] = meal.object;
    const auto& after = AurexaRP::stats();
    for (int index = 0; index < AurexaRPStats::Count; ++index)
        meal.receipt["effects"][AurexaRPStats::keys[index]] = after[index] - before[index];
    for (auto& row : llsd::inArray(AurexaRP::data()["food"]))
        if (row["world_object"].asUUID() == meal.object)
            row["servings_left"] = meal.recipe["servings_left"].asInteger() - 1;
    const bool finished = meal.recipe["servings_left"].asInteger() - 1 <= 0;
    if (meal.item.notNull())
    {
        saveMealHistory("Returning to inventory.");
        detachMeal();
        return;
    }
    // Still in the world: when the last serving is gone it leaves the world,
    // back to your inventory if it is yours.
    const LLUUID objectID = meal.object;
    LLSD recipe = meal.recipe;
    const std::string name = recipe["name"].asString();
    recordMeal(finished ? "Finished." : "Object left in world.");
    if (!finished) return;
    recipe["disposal"] = recipe["disposal"].asString() == "trash" ? "trash" : "keep";
    auto* world = worldObject(objectID);
    if (world && personallyOwned(world) && pickUpEmptySharedFood(*world, recipe, LLFrameTimer::getElapsedSeconds()))
        AurexaRP::notice(name + " is finished. It went back to your inventory.");
    else AurexaRP::notice(name + " is all gone.");
}

double AurexaRPFood::worldProgress()
{
    if (meal.phase != MealPhase::Eating) return 0.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    return std::clamp((now - meal.start) / (meal.deadline - meal.start), 0., 1.);
}

std::string AurexaRPFood::worldInteraction()
{
    if (meal.phase == MealPhase::Eating) return "Eating " + meal.recipe["name"].asString() + " · Esc to cancel";
    if (meal.phase == MealPhase::Attaching) return "Preparing food · Esc to cancel";
    if (meal.phase == MealPhase::Detaching) return "Returning food to inventory";
    return {};
}

LLSD AurexaRPFood::worldHistory() { return AurexaRP::savedData()["eaten_items"]; }

bool AurexaRPFood::restoreWorldMeal(const LLUUID& receipt, bool undo)
{
    if (!AurexaRP::active() || busyEating() || (undo && AurexaRP::paused())) return false;
    auto& rows = AurexaRP::data()["eaten_items"];
    for (auto& row : llsd::inArray(rows))
    {
        if (row["id"].asUUID() != receipt) continue;
        const auto age = LLDate::now().secondsSinceEpoch() - row["time"].asReal();
        if (undo && (row["undone"].asBoolean() || age < 0. || age > 30.)) return false;
        if (row["trashed"].asBoolean())
        {
            const auto trash = gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
            auto* item = ownInventoryObject(row["item"].asUUID());
            if (!item || trash.isNull() || !gInventory.isObjectDescendentOf(item->getUUID(), trash)) return false;
            auto parent = row["parent"].asUUID();
            const auto root = gInventory.getRootFolderID();
            if (parent.isNull() || !gInventory.getCategory(parent) || parent == trash
                || (parent != root && !gInventory.isObjectDescendentOf(parent, root))
                || gInventory.isObjectDescendentOf(parent, trash))
                parent = gInventory.findCategoryUUIDForType(LLFolderType::FT_OBJECT);
            if (parent.isNull()) return false;
            const auto itemID = item->getUUID();
            gInventory.changeItemParent(item, parent, false);
            const auto* moved = gInventory.getItem(itemID);
            if (!moved || moved->getParentUUID() != parent) return false;
            row["trashed"] = false;
            row["disposition"] = "Restored to inventory.";
        }
        else if (!undo) return false;
        if (undo)
        {
            LLSD reverse;
            for (const auto* key : AurexaRPStats::keys) reverse[key] = -row["effects"][key].asReal();
            AurexaRP::restore(reverse);
            row["undone"] = true;
            for (auto& label : llsd::inArray(AurexaRP::data()["food"]))
                if (label["world_object"].asUUID() == row["object"].asUUID())
                    label["servings_left"] = std::min(label["servings"].asInteger(),label["servings_left"].asInteger()+1);
        }
        AurexaRP::save();
        return true;
    }
    return false;
}

void AurexaRPFood::drawWorldLabels(S32 width, S32 height)
{
    const auto& options = AurexaRP::savedData()["options"];
    if (!AurexaRP::active() || gAgentCamera.cameraMouselook()
        || (options.has("food_labels") && !options["food_labels"].asBoolean())) return;
    const auto& theme = AurexaThemePalette::current();
    const auto distance = options.has("food_label_range")
        ? std::clamp(options["food_label_range"].asReal(), 3., 24.) : 12.;
    const auto icon = LLUI::getUIImage("AurexaRPFood");
    int count = 0;
    for (const auto& [id, name] : visibleLabels)
    {
        auto* object = worldObject(id);
        if (!object || isSharedFood(object) || (object->getPositionGlobal() - gAgent.getPositionGlobal()).lengthSquared() > distance*distance) continue;
        LLCoordGL point;
        auto position = object->getPositionAgent();
        position.mV[VZ] += object->getScale().mV[VZ] * .5f + .15f;
        if (!LLViewerCamera::getInstance()->projectPosAgentToScreen(position, point, false)) continue;
        const auto* font = LLFontGL::getFontSansSerifSmall();
        const S32 labelWidth = llmin(font->getWidth(name) + 36, 180);
        if (point.mX < labelWidth / 2 || point.mX > width - labelWidth / 2
            || point.mY < 24 || point.mY > height - 24) continue;
        const S32 left = point.mX - labelWidth / 2;
        gl_rect_2d(left, point.mY + 11, left + labelWidth, point.mY - 8, theme.surface);
        if (icon.notNull()) icon->draw(left + 5, point.mY - 6, 14, 14, theme.accent);
        font->renderUTF8(name, 0, F32(left + 22), F32(point.mY - 3), theme.text, LLFontGL::LEFT,
            LLFontGL::BASELINE, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, labelWidth - 28, nullptr, true);
        if (++count == 12) break;
    }
}

LLSD AurexaRPFood::servingEffects(const std::string& key)
{
    for(const auto& row:llsd::inArray(AurexaRP::savedData()["food"]))
        if(canonical(row)==key) return effectsFor(row);
    return LLSD();
}

bool AurexaRPFood::serveLocal(const std::string& key)
{
    if(!AurexaRP::active()||AurexaRP::paused()) return false;
    const auto zone=AurexaRPZones::current();
    if(zone["type"].asString()!="Fridge/Kitchen"||!AurexaRPZones::contains("Fridge/Kitchen")) return false;
    for(const auto& row:llsd::inArray(AurexaRP::savedData()["food"]))
    {
        if(canonical(row)!=key) continue;
        for(const auto& spot:llsd::inArray(AurexaRPZones::servingSpots(true)))
        {
            const auto offer=spot["recipe"].asString();
            if(offer!=key&&offer!="category:"+category(row)) continue;
            if(!applyRule(row,key)) return false;
            AurexaRP::save();
            return true;
        }
    }
    return false;
}

bool AurexaRPFood::applyShared(const std::string& receipt,const LLSD& effects)
{
    if(!AurexaRP::active()||AurexaRP::paused()||receipt.size()!=32||!effects.isMap()) return false;
    auto& used=AurexaRP::data()["shared_meals"];
    for(const auto& prior:llsd::inArray(used)) if(prior.asString()==receipt) return false;
    const int day=int(LLDate::now().secondsSinceEpoch()/86400);
    auto& budget=AurexaRP::data()["shared_meal_budget"];
    const int count=budget["day"].asInteger()==day?budget["count"].asInteger():0;
    if(count>=8) return false;
    LLSD capped;
    for(const auto* field:AurexaRPStats::keys) capped[field]=std::clamp(effects[field].asReal(),0.,15.);
    AurexaRP::restore(capped);
    if(used.size()>=128) used.erase(0);
    used.append(receipt);
    budget["day"]=day;
    budget["count"]=count+1;
    AurexaRP::save();
    return true;
}
