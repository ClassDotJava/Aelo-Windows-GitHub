/** Device linking, per-avatar vault tokens and bounded entitlement polling. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llaurexashopcredentials.h"
#include "llaurexashopservice.h"
#include "llaurexashop.h"
#include "llaeloshopbot.h"
#include "llaurexatheme.h"
#include "llagent.h"
#include "llagentui.h"
#include "llvoavatarself.h"
#include "llviewercontrol.h"
#include "llframetimer.h"
#include "llfloaterreg.h"
#include "llfloater.h"
#include "llbutton.h"
#include "lltextbox.h"
#include "lllineeditor.h"
#include "llweb.h"
#include "llsecapi.h"
#include "llimview.h"
#include "llinstantmessage.h"
#include "llviewermessage.h"
#include "llviewerregion.h"
#include "llmutelist.h"
#include "llslurl.h"
#include "llnotificationsutil.h"
#include "llnotifications.h"
#include "lltransactiontypes.h"
#include "llstatusbar.h"
#include "llsdjson.h"
#include "llsdutil.h"
#include <utility>
namespace {
LLUUID avatar,session;std::string origin,sessionToken,message="Browse freely. Connect to buy.";LLSD me,caps;
struct Watched {std::string id;std::function<void(LLSD)> done;F64 next=0;bool pending=false;};std::vector<Watched> orders;std::set<std::string> confirming;
bool loaded=false,busy=false,capsBusy=false,proofBusy=false;U64 generation=0;F64 next=0,capAt=0;unsigned failures=0;std::set<std::string> ownedIDs;
struct PurchaseQuote { bool busy=false;U64 revision=0;F64 deadline=0; } quote;
void clearQuote(){quote.busy=false;++quote.revision;quote.deadline=0;}
void paymentAlert(const std::string& text){message=text;LLSD args;args["MESSAGE"]=text;LLNotificationsUtil::add("GenericAlert",args);}
void quoteFailed(const std::string& text){clearQuote();paymentAlert(text);}
void expireQuote(F64 now){if(quote.busy&&now>=quote.deadline)quoteFailed("The shop price request timed out. No new payment was sent. Try Buy again once the shop is available.");}
std::string quoteError(const LLSD& value){
 if(value["http_status"].asInteger()==401)return "Your shop session expired. Reconnect your shop account and try again. No new payment was sent.";
 if(value["http_status"].asInteger()==503||value["error_code"].asString()=="service_offline")return "The shop payment service is offline. Its dedicated avatar service must be online before buying. No new payment was sent.";
 const auto detail=value["error"].asString();return (detail.empty()?"The shop did not return a usable price quote.":detail)+" No new payment was sent.";
}
std::string key(){return AurexaShopAPI::filed(origin)+"/"+avatar.asString();}
bool identity(U64 serial){return serial==generation&&avatar==gAgent.getID()&&session==gAgent.getSessionID()&&origin==AurexaShopAPI::endpoint();}
void reset(){clearQuote();++generation;avatar=gAgent.getID();session=gAgent.getSessionID();origin=AurexaShopAPI::endpoint();loaded=true;busy=capsBusy=proofBusy=false;orders.clear();confirming.clear();ownedIDs.clear();me=caps=LLSD();next=capAt=0;failures=0;sessionToken=avatar.notNull()?AurexaShopCredentials::get(key()):"";message=sessionToken.empty()?"Browse freely. Connect to buy.":"Checking your linked shop account…";gSavedSettings.setBOOL("AurexaShopConnected",false);
 // Migrate only the shop token. Keep unrelated viewer credentials/preferences intact.
 if(sessionToken.empty()&&avatar.notNull()&&gSecAPIHandler){try{auto previous=gSecAPIHandler->getProtectedData("aurexa_shop",key());const auto old=previous["token"].asString();if(!old.empty()){sessionToken=old;if(AurexaShopCredentials::put(key(),old)){previous.erase("token");gSecAPIHandler->setProtectedData("aurexa_shop",key(),previous);gSecAPIHandler->syncProtectedMap();}else message="Connected for this session; the OS credential vault is unavailable.";}}catch(const LLProtectedDataException&) {}}
}
void ensure(){if(!loaded||avatar!=gAgent.getID()||session!=gAgent.getSessionID()||origin!=AurexaShopAPI::endpoint())reset();}
void sendProofIM(const LLUUID& service,const std::string& proof){std::string name;LLAgentUI::buildFullname(name);send_improved_im(service,name,"AELO-LINK "+proof,IM_ONLINE,IM_NOTHING_SPECIAL,LLUUID::null);}
// A present somebody bought for you. Mentioned once each per login; an opened one leaves the list.
void tellGifts(const LLSD& account){
 static LLUUID login;static std::set<std::string> told;
 if(login!=session){login=session;told.clear();}
 if(!LLNotifications::instance().templateExists("AeloGiftArrived"))return;
 for(const auto& gift:llsd::inArray(account["new_gifts"])){
  const LLUUID sender(gift["sender"].asString());const auto id=gift["id"].asString();
  if(sender.isNull()||id.empty()||told.size()>=64||LLMuteList::getInstance()->isMuted(sender)||!told.insert(id).second)continue;
  LLSD args;args["SENDER"]=LLSLURL("agent",sender,"inspect").getSLURLString();
  LLNotificationsUtil::add("AeloGiftArrived",args,LLSD(),[](const LLSD& n,const LLSD& response){
   if(LLNotificationsUtil::getSelectedOption(n,response)==0)
    if(auto* shop=LLFloaterReg::showTypedInstance<LLFloaterAurexaShop>("aurexa_shop"))shop->marketplaceAction("gifts");
   return false;
  });
 }
}
// What one payment covered, a line for each thing.
std::string receiptLines(const LLSD& lines){
 const size_t shown=8;std::string text;
 for(size_t i=0;i<lines.size()&&i<shown;++i){
  const auto& line=lines[i];const auto name=line["to_name"].asString();
  text+=std::string(i?"\n":"")+line["name"].asString()+", L$"+line["price"].asString();
  if(!line["to"].asString().empty())text+=" (a gift for "+(name.empty()?std::string("a friend"):name)+")";
 }
 if(lines.size()>shown)text+="\nand "+llformat("%d",int(lines.size()-shown))+" more";
 return text;
}
class Receipt final:public LLFloater {
public:explicit Receipt(const LLSD& value):LLFloater(value){}
 void onOpen(const LLSD& value) override{LLFloater::onOpen(value);++serial;owner=gAgent.getID();login=gAgent.getSessionID();base=AurexaShopAPI::endpoint();order=value;if(value["receipt"].isMap())return;const auto handle=getHandle();const auto revision=serial;AurexaShopAPI::request(base,"/v1/me/orders",AurexaShopAccount::token(),LLSD(),[handle,revision](LLSD result){auto* self=dynamic_cast<Receipt*>(handle.get());if(!self||!self->current()||self->serial!=revision||result["avatar"].asString()!=self->owner.asString())return;for(const auto& row:llsd::inArray(result["orders"]))if(row["receipt"].isMap()){self->order=row;break;}});}
 void onClose(bool quitting) override{++serial;LLFloater::onClose(quitting);}
 void draw() override{if(!current()){closeFloater();return;}const LLSD& value=order;const auto paid=value["receipt"];std::string text="No verified shop receipt is available yet.";if(paid.isMap()&&paid["avatar"].asString()==owner.asString()&&paid["gross"].isInteger()&&paid["gross"].asInteger()>0&&paid["gross"].asInteger()<=1000000&&LLUUID(paid["transaction_id"].asString()).notNull()) {const bool several=paid["lines"].isArray()&&paid["lines"].size();text=(several?receiptLines(paid["lines"])+"\n":"Item: "+paid["item"].asString())+"\nPaid: L$"+paid["gross"].asString();if(several)text+=" in one payment";else if(!paid["creator"].asString().empty())text+="\nCreator: "+paid["creator"].asString()+"\nPlatform commission: "+llformat("%.2f%%",paid["commission_bps"].asReal()/100.)+" · L$"+paid["commission"].asString()+"\nCreator net (payable): L$"+paid["creator_payout"].asString();else text+="\nPlatform collection / listing payment";text+="\nTransaction: "+paid["transaction_id"].asString()+"\nStatus: verified by the shop service";}getChild<LLTextBox>("receipt")->setText(text);LLFloater::draw();}
private:bool current() const{return owner==gAgent.getID()&&login==gAgent.getSessionID()&&base==AurexaShopAPI::endpoint();}LLUUID owner,login;std::string base;U64 serial=0;LLSD order;
};
class Welcome final:public LLFloater {
public:explicit Welcome(const LLSD& value):LLFloater(value){}bool postBuild() override {getChild<LLButton>("connect")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaShopAccount::connect(false);});getChild<LLButton>("create")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaShopAccount::connect(true);});getChild<LLButton>("later")->setClickedCallback([this](LLUICtrl*,const LLSD&){closeFloater();});getChild<LLButton>("website")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaShopAccount::connect(false);});return true;}
void draw() override{getChild<LLTextBox>("status")->setText(AurexaShopAccount::status());getChild<LLTextBox>("code")->setText(std::string("Your avatar is filled in on the website. Follow the verification steps there."));getChild<LLButton>("website")->setEnabled(!AurexaShopAPI::endpoint().empty());LLFloater::draw();}
};
}
bool AurexaShopAccount::owns(const std::string& item){ensure();return ownedIDs.count(item)!=0;}
std::string AurexaShopAccount::token(){ensure();return sessionToken;}bool AurexaShopAccount::linked(){ensure();return !sessionToken.empty()&&me["avatar"].asString()==avatar.asString();}std::string AurexaShopAccount::status(){ensure();return message;}LLSD AurexaShopAccount::account(){ensure();return me;}LLSD AurexaShopAccount::capabilities(){ensure();return caps;}
bool AurexaShopAccount::adopt(const std::string& value){ensure();if(value.size()<32||value.size()>256||value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)return false;
 if(value!=sessionToken){
  AurexaTheme::endPaidTrial();
  me=LLSD();ownedIDs.clear();gSavedSettings.setBOOL("AurexaShopConnected",false);
 }
 sessionToken=value;const bool saved=AurexaShopCredentials::put(key(),value);message=saved?"Shop account connected.":"Connected for this session. The OS vault could not save the token.";next=0;return true;}
void AurexaShopAccount::disconnect(){ensure();AurexaTheme::endPaidTrial();clearQuote();const auto old=sessionToken;const auto base=origin;if(!old.empty())AurexaShopAPI::request(base,"/v1/auth/revoke",old,LLSD::emptyMap(),[](LLSD){});AurexaShopCredentials::erase(key());if(gSecAPIHandler){try{auto value=gSecAPIHandler->getProtectedData("aurexa_shop",key());value.erase("token");gSecAPIHandler->setProtectedData("aurexa_shop",key(),value);gSecAPIHandler->syncProtectedMap();}catch(const LLProtectedDataException&) {}}++generation;orders.clear();confirming.clear();ownedIDs.clear();sessionToken.clear();me=caps=LLSD();busy=capsBusy=proofBusy=false;capAt=next=0;message="Disconnected. Browsing remains available.";gSavedSettings.setBOOL("AurexaShopConnected",false);}
void AurexaShopAccount::connect(bool create){
 ensure();
 if(avatar.isNull()||!gAgent.getRegion()){message="Sign in and wait for your region to finish loading, then connect your shop account.";LLFloaterReg::showInstance("aurexa_shop_connect");return;}
 if(origin.empty()){message="The shop URL is invalid. Check the HTTPS shop address in Preferences.";LLFloaterReg::showInstance("aurexa_shop_connect");return;}
 message=create?"Opening Create account inside the shop…":"Opening the shop account connection…";
 AurexaShop::openAccount(create);LLFloaterReg::hideInstance("aurexa_shop_connect");
}
void AurexaShopAccount::refresh(){
 ensure();if(sessionToken.empty()||busy||avatar.isNull())return;
 busy=true;const auto serial=generation;const auto requestedToken=sessionToken;
 next=LLFrameTimer::getElapsedSeconds()+30.;
 AurexaShopAPI::request(origin,"/v1/me/entitlements",requestedToken,LLSD(),[serial,requestedToken](LLSD value){
  if(!identity(serial))return;busy=false;
  // A response for an older credential cannot erase a newly adopted sign-in.
  if(sessionToken!=requestedToken){next=0;return;}
  if(value.has("error")){
   message=value["error"].asString();
   if(value["http_status"].asInteger()==401){sessionToken.clear();me=LLSD();ownedIDs.clear();AurexaShopCredentials::erase(key());gSavedSettings.setBOOL("AurexaShopConnected",false);}
   else{++failures;next=LLFrameTimer::getElapsedSeconds()+std::min(300.,30.*std::pow(2.,std::min(failures,3u)));}
   return;
  }
  if(!AurexaShopAPI::validAccount(value,avatar.asString())){message="Account response did not match this avatar.";return;}
  failures=0;me=value;ownedIDs.clear();for(const auto& id:llsd::inArray(value["owned"]))ownedIDs.insert(id.asString());
  gSavedSettings.setBOOL("AurexaShopConnected",true);AurexaShop::acceptThemeAccount(value);tellGifts(value);
  if(!quote.busy&&confirming.empty()&&orders.empty())message="Account connected. Ownership updates automatically.";
 });
}
void AurexaShopAccount::update(){
 ensure();AurexaTheme::tickPaidTrial();const auto now=LLFrameTimer::getElapsedSeconds();expireQuote(now);if(!gSavedSettings.getBOOL("AurexaShopWebEnabled")||avatar.isNull()||!gAgent.getRegion())return;
 if(!capsBusy&&now>=capAt){capsBusy=true;capAt=now+60.;const auto serial=generation;AurexaShopAPI::request(origin,"/v1/capabilities","",LLSD(),[serial](LLSD value){if(!identity(serial))return;capsBusy=false;if(!value.has("error")&&value["version"].asInteger()==1){caps=value;AeloShopBot::learn(value["service_avatar"].asString());}else{caps["payments_available"]=false;caps["linking_available"]=false;}});}
 // Someone who is not signed in is asked by AeloShopInvite, from the side and rarely.
 for(auto& watched:orders)if(!watched.pending&&now>=watched.next){watched.pending=true;watched.next=now+3.;const auto id=watched.id;const auto serial=generation;AurexaShopAPI::request(origin,"/v1/orders/"+id,sessionToken,LLSD(),[serial,id](LLSD value){if(!identity(serial))return;auto found=std::find_if(orders.begin(),orders.end(),[&](const Watched& row){return row.id==id;});if(found==orders.end())return;found->pending=false;if(value.has("error")){message=value["error"].asString();found->next=LLFrameTimer::getElapsedSeconds()+15.;return;}const auto state=value["status"].asString();if(state=="fulfilled"){const auto confirmed=value["entitlements"];if(AurexaShopAPI::validAccount(confirmed,avatar.asString())){me=confirmed;ownedIDs.clear();for(const auto& id:llsd::inArray(confirmed["owned"]))ownedIDs.insert(id.asString());AurexaShop::acceptThemeAccount(me);}message="Purchase verified. Owned status updated.";LLFloaterReg::showInstance("aurexa_shop_receipt",value);AurexaShopCredentials::erase(key()+"/payment/"+id);auto callback=found->done;orders.erase(found);if(callback)callback(value);}else if(state=="expired"||state=="failed"||state=="refunded"){message="Payment requires review. Do not send a second payment for this order.";auto callback=found->done;orders.erase(found);if(callback)callback(value);}});break;}
 if(!sessionToken.empty()&&!busy&&now>=next)refresh();
}
void AurexaShopAccount::claim(const std::string& item){
 ensure();if(sessionToken.empty()){connect(false);return;}
 if(quote.busy||!confirming.empty()){message="Finish the current shop request first.";return;}
 quote.busy=true;quote.deadline=LLFrameTimer::getElapsedSeconds()+45.;const auto request=++quote.revision;const auto serial=generation;
 message="Adding this free item to your collection…";LLSD body;body["item"]=item;
 AurexaShopAPI::request(origin,"/v1/items/claim",sessionToken,body,[serial,request,item](LLSD value){
  if(!identity(serial)||!quote.busy||quote.revision!=request)return;
  clearQuote();if(value.has("error")){message=value["error"].asString();return;}
  const LLSD& result=value;const LLSD& account=result["entitlements"];
  if(result["status"].asString()!="fulfilled"||result["avatar"].asString()!=avatar.asString()||result["item"].asString()!=item||!result["amount"].isInteger()||result["amount"].asInteger()!=0||!AurexaShopAPI::validAccount(account,avatar.asString())){message="The free-item response could not be verified. Refresh your collection.";return;}
  std::set<std::string> confirmed;for(const auto& id:llsd::inArray(account["owned"]))confirmed.insert(id.asString());
  if(!confirmed.count(item)){message="The free item was not confirmed in your collection. Please refresh.";return;}
  me=account;ownedIDs=std::move(confirmed);AurexaShop::acceptThemeAccount(me);next=0.;message="Free item added to your collection.";
 });
}
void AurexaShopAccount::buy(const std::string& item){
 ensure();if(sessionToken.empty()){connect(false);return;}
 if(quote.busy){message="Checking the shop service and price. Please wait…";return;}
 if(!confirming.empty()){message="A shop payment is awaiting confirmation. Use Pay or Cancel in that dialog.";return;}
 quote.busy=true;quote.deadline=LLFrameTimer::getElapsedSeconds()+45.;const auto request=++quote.revision;const auto serial=generation;
 message="Checking whether shop payments are available…";
 AurexaShopAPI::request(origin,"/v1/capabilities","",LLSD(),[serial,request,item](LLSD service){
  if(!identity(serial)||!quote.busy||quote.revision!=request)return;
  if(service.has("error")){quoteFailed(quoteError(service));return;}
  if(service["version"].asInteger()!=1||LLUUID(service["service_avatar"].asString()).isNull()){quoteFailed("The shop payment service returned an invalid configuration. No new payment was sent.");return;}
  if(service["service_avatar"].asString()==avatar.asString()){quoteFailed("This is the receiving shop avatar. Use a different buyer avatar to test checkout, or use the owner tools to grant this avatar decorations. No new payment was sent.");return;}
  caps=service;AeloShopBot::learn(service["service_avatar"].asString());capAt=LLFrameTimer::getElapsedSeconds()+60.;
  if(!service["payments_available"].asBoolean()){quoteFailed("The shop payment service is offline. Its dedicated avatar service must be online before buying. No new payment was sent.");return;}
  message="Requesting the shop price and payment confirmation…";LLSD body;body["item"]=item;body["request_id"]=LLUUID::generateNewID().asString();
  AurexaShopAPI::request(origin,"/v1/orders",sessionToken,body,[serial,request,item](LLSD value){
   if(!identity(serial)||!quote.busy||quote.revision!=request)return;
   if(value.has("error")){quoteFailed(quoteError(value));return;}
   if(value["avatar"].asString()!=avatar.asString()||value["item"].asString()!=item){quoteFailed("The shop price quote did not match your avatar and item. No new payment was sent.");return;}
   const auto state=value["status"].asString();
   if(state!="pending"&&state!="fulfilled"){quoteFailed("The shop did not return a current price quote. No new payment was sent. Try Buy again.");return;}
   clearQuote();
   if(state=="fulfilled"){refresh();message="Already owned. Your collection is updating.";return;}
   payOrder(value,true);
  });
 });
}
void AurexaShopAccount::payOrder(const LLSD& order,bool confirm,std::function<void(LLSD)> done){
 ensure();if(order["status"].asString()!="pending"){message="This payment quote is no longer pending. Reopen the item to check its current status.";if(done)done(order);return;}const auto id=order["id"].asString(),reference=order["reference"].asString();const LLUUID payee(order["payee"].asString());const int amount=order["amount"].asInteger();const auto service=caps["service_avatar"].asString();
 if(sessionToken.empty()||order["avatar"].asString()!=avatar.asString()||LLUUID(id).isNull()||payee.isNull()||payee.asString()!=service||reference.size()!=29||reference.substr(0,5)!="AELO-"||reference.substr(5).find_first_not_of("0123456789abcdef")!=std::string::npos||!order["amount"].isInteger()||amount<=0||amount>1000000){message="Payment quote failed validation. No payment sent.";if(done){LLSD error;error["error"]=message;done(error);}return;}
 if(payee.asString()==avatar.asString()){paymentAlert("The receiving shop avatar cannot pay itself. Test checkout with a different buyer avatar, or grant this avatar decorations in the owner tools. No new payment was sent.");if(done){LLSD error;error["error"]=message;done(error);}return;}
 if(orders.size()>=16&&std::none_of(orders.begin(),orders.end(),[&](const Watched& w){return w.id==id;})){message="Waiting for earlier receipts. No additional payment sent.";if(done){LLSD error;error["error"]=message;done(error);}return;}const auto serial=generation;const auto marker=key()+"/payment/"+id;const bool sent=!AurexaShopCredentials::get(marker).empty();auto send=[order,id,reference,payee,amount,marker,serial,done](){if(!identity(serial))return;
  auto rejected=[done](){if(done){LLSD error;error["error"]=message;done(error);}};if(AurexaShopCredentials::get(marker).empty()){if(!gAgent.getRegion()||LLDate::now().secondsSinceEpoch()>=order["expires_at"].asReal()){message="Payment quote expired. No payment sent.";rejected();return;}if(!can_afford_transaction(amount)){message="Insufficient L$. Use Buy L$ before continuing.";LLNotificationsUtil::add("AurexaShopInsufficientBalance",LLSD(),LLSD(),[](const LLSD& n,const LLSD& response){if(LLNotificationsUtil::getSelectedOption(n,response)==0)LLFloaterReg::showInstance("buy_currency");return false;});rejected();return;}if(!AurexaShopCredentials::put(marker,"submitted")){message="Could not save payment recovery state in the OS vault. No payment sent.";rejected();return;}give_money(payee,gAgent.getRegion(),amount,false,TRANS_GIFT,reference);LLStatusBar::sendMoneyBalanceRequest();}
  bool watched=false;for(auto& entry:orders)if(entry.id==id){entry.done=done;watched=true;}if(!watched&&orders.size()<16)orders.push_back({id,done,0,false});message="Payment requested once. Waiting for the verified receipt; do not pay again.";
 };
 if(confirm&&!sent){
  if(!gAgent.getRegion()||!std::isfinite(order["expires_at"].asReal())||LLDate::now().secondsSinceEpoch()>=order["expires_at"].asReal()){paymentAlert("The payment quote expired or the region is unavailable. No new payment was sent. Try Buy again.");if(done){LLSD error;error["error"]=message;done(error);}return;}
  if(!LLNotifications::instance().templateExists("AurexaShopConfirmPurchase")){paymentAlert("Payment confirmation is missing from this viewer. Install a matching current viewer build. No new payment was sent.");if(done){LLSD error;error["error"]=message;done(error);}return;}
  if(!confirming.insert(id).second){message="This purchase is already awaiting Pay or Cancel in the confirmation dialog.";return;}
  message="Review the Pay or Cancel confirmation. No new payment has been sent.";
  LLSD args;args["ITEM"]=order["title"].asString().empty()?order["item"]:order["title"];args["PRICE"]=amount;args["OWNER"]=payee.asString();
  LLNotificationsUtil::add("AurexaShopConfirmPurchase",args,LLSD(),[send,id,serial,done](const LLSD& n,const LLSD& response){
   if(!identity(serial))return false;confirming.erase(id);
   if(LLNotificationsUtil::getSelectedOption(n,response)==0)send();
   else{message="Purchase canceled. No new payment was sent.";if(done){LLSD canceled;canceled["status"]="canceled";done(canceled);}}
   return false;
  });
 }else send();
}
void AurexaShopAccount::shutdown(){AurexaTheme::endPaidTrial(true);clearQuote();++generation;sessionToken.clear();me=caps=LLSD();loaded=false;busy=capsBusy=proofBusy=false;orders.clear();confirming.clear();ownedIDs.clear();gSavedSettings.setBOOL("AurexaShopConnected",false);}
void AurexaShopAccount::registerUI(){LLFloaterReg::add("aurexa_shop_receipt","floater_aurexa_shop_receipt.xml",(LLFloaterBuildFunc)&LLFloaterReg::build<Receipt>);LLFloaterReg::add("aurexa_shop_connect","floater_aurexa_shop_connect.xml",(LLFloaterBuildFunc)&LLFloaterReg::build<Welcome>);auto& callbacks=LLUICtrl::CommitCallbackRegistry::currentRegistrar();callbacks.add("AurexaShop.Connect",[](LLUICtrl*,const LLSD&){connect(false);});callbacks.add("AurexaShop.Create",[](LLUICtrl*,const LLSD&){connect(true);});callbacks.add("AurexaShop.Disconnect",[](LLUICtrl*,const LLSD&){disconnect();});callbacks.add("AurexaShop.Switch",[](LLUICtrl*,const LLSD&){disconnect();connect(false);});callbacks.add("AurexaShop.ServiceStatus",[](LLUICtrl*,const LLSD&){LLSD args;args["MESSAGE"]=AurexaShopService::status();LLNotificationsUtil::add("GenericAlert",args);});callbacks.add("AurexaShop.ServiceSave",[](LLUICtrl* control,const LLSD&){if(auto* parent=control->getParent()){auto* field=parent->findChild<LLLineEditor>("service_token");if(field){AurexaShopService::setCredential(field->getText());field->clear();}}});}

void AurexaShopAccount::sendProof(const std::string& service,const std::string& proof,std::function<void(LLSD)> done){
 ensure();auto alert=[done](const std::string& text){message=text;if(done){LLSD result;result["error"]=text;done(result);return;}LLSD args;args["MESSAGE"]=text;LLNotificationsUtil::add("GenericAlert",args);};
 if(LLUUID(service).isNull()||proof.size()!=10||proof.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ23456789")!=std::string::npos){alert("The account verification code is invalid. Request a fresh code and try again.");return;}
 if(avatar.isNull()||!gAgent.getRegion()){alert("Sign into your avatar and wait for the region, then click verification again.");return;}
 if(proofBusy){alert("Shop verification is already being checked. Please wait.");return;}
 proofBusy=true;message="Checking the shop verification service…";const auto serial=generation;
 AurexaShopAPI::request(origin,"/v1/capabilities","",LLSD(),[serial,service,proof,alert,done](LLSD result){if(!identity(serial))return;proofBusy=false;if(result.has("error")){alert("The shop verification service could not be reached. "+result["error"].asString());return;}if(result["version"].asInteger()!=1||service!=result["service_avatar"].asString()){alert("The verification service did not match this shop. Request a new code and try again.");return;}if(!result["linking_available"].asBoolean()){alert("The shop account service is offline. You can browse and retry later.");return;}caps=result;AeloShopBot::learn(result["service_avatar"].asString());
  LLSD args;args["CODE"]=proof;args["HOST"]=origin;
  auto notice=LLNotificationsUtil::add("AurexaShopVerifyWebsite",args,LLSD(),[serial,service,proof,done](const LLSD& n,const LLSD& response){
   if(!identity(serial))return false;
   LLSD outcome;
   if(LLNotificationsUtil::getSelectedOption(n,response)==0){sendProofIM(LLUUID(service),proof);message=done?"Verification sent. Waiting for Aelo to finish signing in…":"Verification sent from your avatar. Return to the account page and finish connecting Aelo.";outcome["status"]="sent";}
   else{message="Account verification canceled.";outcome["status"]="cancelled";}
   if(done)done(outcome);return false;
  });
  if(done&&notice){LLSD outcome;outcome["status"]="confirmation_required";outcome["notification"]=notice->getID();done(outcome);}
 });
}
