/** Optional dedicated-account observer. No customer SL credentials or automated payouts. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexashopservice.h"
#include "llaurexashopapi.h"
#include "llaurexashopcredentials.h"
#include "llviewercontrol.h"
#include "llagent.h"
#include "llframetimer.h"
#include "llinstantmessage.h"
#include "llsdjson.h"
#include "message.h"
#include <deque>
#include <set>
namespace {
LLUUID account;std::string base,secret,info="Service mode is off.";std::deque<std::pair<int,LLSD>> events;std::set<int> slots;U64 generation=0;bool loaded=false,busy=false,heartbeatBusy=false,storageOK=true;F64 next=0,nextHeartbeat=0;
std::string key(){return AurexaShopAPI::filed(base)+"/"+account.asString()+"/service";}
bool permitted(){return gSavedSettings.getBOOL("AurexaShopServiceEnabled")&&account.notNull()&&account==gAgent.getID()&&LLUUID(gSavedSettings.getString("AurexaShopServiceAvatar"))==account&&!secret.empty()&&base==AurexaShopAPI::endpoint();}
void load(){++generation;account=gAgent.getID();base=AurexaShopAPI::endpoint();secret=AurexaShopCredentials::get(key());events.clear();slots.clear();loaded=true;busy=heartbeatBusy=false;storageOK=true;next=nextHeartbeat=0;
 if(!gSavedSettings.getBOOL("AurexaShopServiceEnabled"))return;
 for(int slot=0;slot<128;++slot){const auto value=AurexaShopCredentials::get(key()+"/outbox/"+std::to_string(slot));if(value.empty())continue;boost::system::error_code error;auto parsed=boost::json::parse(value,error);if(!error){auto event=LlsdFromJson(parsed);if(event.isMap()&&event["service_avatar"].asString()==account.asString()){events.emplace_back(slot,event);slots.insert(slot);}}}
}
bool current(U64 serial){return serial==generation&&permitted();}
bool enqueue(LLSD event){if(!permitted())return false;const auto id=event["event_id"].asString();for(const auto& entry:events)if(entry.second["event_id"].asString()==id)return true;int slot=0;while(slots.count(slot)&&slot<128)++slot;if(slot>=128){storageOK=false;info="Service outbox full. New checkout quotes will stop; reconnect to drain receipts.";return false;}event["service_avatar"]=account.asString();const auto encoded=boost::json::serialize(LlsdToJson(event));storageOK=AurexaShopCredentials::put(key()+"/outbox/"+std::to_string(slot),encoded);events.emplace_back(slot,event);slots.insert(slot);if(!storageOK)info="Service outbox could not be persisted. Restore the OS vault before accepting more payments.";return true;}
}
void AurexaShopService::setCredential(const std::string& value){if(!loaded||account!=gAgent.getID()||base!=AurexaShopAPI::endpoint())load();if(value.size()<32||value.size()>256||value.find_first_of("\r\n")!=std::string::npos){info="Enter a valid service operator token (32–256 characters).";return;}if(!AurexaShopCredentials::put(key(),value)){info="The operator token could not be saved to the OS vault.";return;}load();info="Service credential saved to the OS vault.";}
std::string AurexaShopService::status(){return info;}
void AurexaShopService::shutdown(){++generation;loaded=false;secret.clear();events.clear();slots.clear();busy=heartbeatBusy=false;}
bool AurexaShopService::instantMessage(const LLUUID& sender,const std::string& message,bool group,int dialog){
 if(!gSavedSettings.getBOOL("AurexaShopServiceEnabled"))return false;
 if(!loaded||account!=gAgent.getID()||base!=AurexaShopAPI::endpoint())load();if(!permitted()||group||dialog!=IM_NOTHING_SPECIAL||sender.isNull()||sender==account||message.substr(0,10)!="AELO-LINK ")return false;const auto code=message.substr(10);if(code.size()!=10||code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ23456789")!=std::string::npos)return false;LLSD event;event["type"]="link";event["event_id"]=LLUUID::generateNewID().asString();event["sender"]=sender.asString();event["code"]=code;return enqueue(event);
}
void AurexaShopService::money(LLMessageSystem* msg){
 if(!gSavedSettings.getBOOL("AurexaShopServiceEnabled"))return;
 if(!loaded||account!=gAgent.getID()||base!=AurexaShopAPI::endpoint())load();if(!permitted()||!msg||!msg->has("TransactionInfo"))return;LLUUID source,destination,transaction;S32 amount=0;bool success=false,sourceGroup=false,destinationGroup=false;std::string description;msg->getUUID("MoneyData","TransactionID",transaction);msg->getBOOL("MoneyData","TransactionSuccess",success);msg->getUUID("TransactionInfo","SourceID",source);msg->getUUID("TransactionInfo","DestID",destination);msg->getBOOL("TransactionInfo","IsSourceGroup",sourceGroup);msg->getBOOL("TransactionInfo","IsDestGroup",destinationGroup);msg->getS32("TransactionInfo","Amount",amount);msg->getString("TransactionInfo","ItemDescription",description);
 if(!success||transaction.isNull()||source.isNull()||source==account||destination!=account||sourceGroup||destinationGroup||amount<=0||amount>1000000)return;
 LLSD event;event["type"]="payment";event["event_id"]=transaction.asString();event["transaction_id"]=transaction.asString();event["source"]=source.asString();event["destination"]=destination.asString();event["amount"]=amount;event["reference"]=description.substr(0,128);event["success"]=true;enqueue(event);
}
void AurexaShopService::update(){
 if(!gSavedSettings.getBOOL("AurexaShopServiceEnabled")){if(loaded)shutdown();return;}if(!loaded||account!=gAgent.getID()||base!=AurexaShopAPI::endpoint())load();if(!permitted()||!gAgent.getRegion()){info="Service disabled: sign in as the configured avatar and save its operator credential.";return;}const auto now=LLFrameTimer::getElapsedSeconds();
 if(storageOK&&!heartbeatBusy&&now>=nextHeartbeat){heartbeatBusy=true;nextHeartbeat=now+20.;const auto serial=generation;AurexaShopAPI::request(base,"/v1/service/status",secret,LLSD(),[serial](LLSD result){if(!current(serial))return;heartbeatBusy=false;info=result.has("error")?result["error"].asString():"Service online. Incoming links and receipts are being verified.";});}
 if(!busy&&!events.empty()&&now>=next){busy=true;next=now+5.;const auto serial=generation;const int slot=events.front().first;AurexaShopAPI::request(base,"/v1/service/events",secret,events.front().second,[serial,slot](LLSD result){if(!current(serial))return;busy=false;if(result.has("error")){info=result["error"].asString();next=LLFrameTimer::getElapsedSeconds()+30.;return;}if(!events.empty()&&events.front().first==slot){AurexaShopCredentials::erase(key()+"/outbox/"+std::to_string(slot));events.pop_front();slots.erase(slot);storageOK=true;}next=LLFrameTimer::getElapsedSeconds()+.2;});}
}
