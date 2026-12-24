/** Aelo decorations. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloaccountlinkpolicy.h"
#include "llaeloartdownloads.h"
#include "llaelomotionshare.h"
#include "llaelonowplaying.h"
#include "llaelohudpack.h"
#include "llaurexashop.h"
#include "llaelomoments.h"
#include "llaelodecorationart.h"
#include "llaeloprofileskin.h"
#include "llaelocollectibles.h"
#include "rpstorebuilder/llrpstorebuilder.h"
#include "llaurexashopapi.h"
#include "llaurexashopaccount.h"
#include "llaeloshopbot.h"
#include "llaurexashopupload.h"
#include "llspinctrl.h"
#include "llaurexastickers.h"
#include "llaurexashopperf.h"
#include "llaurexaexperiencepolicy.h"
#include "llaurexatheme.h"
#include "llaurexathemeclicks.h"
#include "llaurexathemepalette.h"
#include "llaurexaglass.h"
#include "llaurexapremium.h"
#include "llaurexaoverhead.h"
#include "llchat.h"
#include "llaurexasocial.h"
#include "llcallingcard.h"
#include "llmutelist.h"
#include "llaurexaprofiledraw.h"
#include "rpsocial.h"
#include "llviewernetwork.h"
#include "llagent.h"
#include "llvoavatar.h"
#include "llviewertexture.h"
#include "llcallbacklist.h"
#include "lldir.h"
#include "llavatariconctrl.h"
#include "llavatarpropertiesprocessor.h"
#include "llaurexarlv.h"
#include <cmath>
#include "llnotificationsutil.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewermessage.h"
#include "lltransactiontypes.h"
#include "llavataractions.h"
#include "llvoiceclient.h"
#include "llbutton.h"
#include "llweb.h"
#include "lllineeditor.h"
#include "llcheckboxctrl.h"
#include "lliconctrl.h"
#include "lllocalcliprect.h"
#include "llscrollcontainer.h"
#include "llmediactrl.h"
#include "llcombobox.h"
#include "llcommandhandler.h"
#include "llfloaterreg.h"
#include "llsecapi.h"
#include "llurldispatcher.h"
#include "llstring.h"
#include <algorithm>
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "llui.h"
#include "llframetimer.h"
#include "llsdutil.h"
#include <map>
#include <functional>
namespace {
struct RemoteArt { LLSD item; F64 touched = 0.; };
std::map<std::string,RemoteArt> remoteArt;
// The shop's current thumbnail for official items: a content-hashed PNG, so an
// updated thumbnail is a new address and shows without a new viewer build.
struct ShopThumbnail {std::string path;int frames=1;F64 seconds=2.;};
std::map<std::string,ShopThumbnail> shopThumbnails;
bool themePoster(const std::string& id){
 return AeloNativePremium::purchasedAs(id)!=nullptr;
}
bool publishedThumbnail(const std::string& file){
 static const std::string folder="/previews/decoration-art-v2/";
 if(!file.starts_with(folder)||!file.ends_with(".webp")||file.size()<folder.size()+23)return false;
 const auto name=std::string_view(file).substr(folder.size(),file.size()-folder.size()-5);
 const auto dash=name.size()-17;
 if(name[dash]!='-'||name.substr(dash+1).find_first_not_of("0123456789abcdef")!=std::string_view::npos)return false;
 return name.substr(0,dash).find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")==std::string_view::npos;
}
std::string artEndpoint;
std::string endpoint();
LLSD stored();
void registerArt(const LLSD& items) {
 AurexaStickers::registerItems(items);
 const auto base=endpoint();
 if(artEndpoint!=base){remoteArt.clear();shopThumbnails.clear();artEndpoint=base;}
 for(const auto& item:llsd::inArray(items)) {
  const auto id=item["id"].asString(),hash=item["asset"].asString(),kind=item["kind"].asString();
  if(!item["custom"].asBoolean()){
   const auto& thumbnail=item["shop_thumbnail"];
   const bool animated=thumbnail["animated"].isString();
   const std::string file=(animated?thumbnail["animated"]:thumbnail["poster"]).asString();
   if(publishedThumbnail(file)){
    const F64 seconds=thumbnail["duration"].asReal();
    shopThumbnails[id]={file.substr(0,file.size()-5)+".viewer.png",animated?16:1,seconds>0.&&seconds<=16.?seconds:2.};
   }
  }
  const bool upload=id.size()==23 && id.starts_with("custom_") &&
      id.substr(7).find_first_not_of("0123456789abcdef")==std::string::npos;
  const std::string stem=item["collection"].asString();
  const bool themed=AeloHudPack::remoteCollection(stem) && id==stem+"_"+kind && item["premium"].asBoolean();
  if(!upload && !themed)continue;
  if(hash.size()!=64 || hash.find_first_not_of("0123456789abcdef")!=std::string::npos)continue;
  if(kind!="banner" && kind!="border" && kind!="card" && kind!="frame" && kind!="nametag" &&
     (!themed || (kind!="chat" && kind!="font_effect" && kind!="text_effect" && kind!="bundle")))continue;
  if(item["frames"].asInteger()<1 || item["frames"].asInteger()>16 || !std::isfinite(item["fps"].asReal()) || item["fps"].asReal()<1.0 || item["fps"].asReal()>12.0)continue;
  if(remoteArt.size()>=512 && !remoteArt.count(id)){
   const auto oldest=std::min_element(remoteArt.begin(),remoteArt.end(),[](const auto& a,const auto& b){return a.second.touched<b.second.touched;});
   remoteArt.erase(oldest);
  }
  remoteArt[id]={item,LLFrameTimer::getElapsedSeconds()};
 }
}
std::string collection(const std::string& item) {
 if(const auto* theme=AeloNativePremium::signaturePurchase(item))return theme->id;
 if(const auto scene=AeloCollectibles::find(item))return scene.set->id;
 const std::string_view id(item);
 for(const std::string_view suffix:{"_chat", "_text_effect", "_font_effect"}) {
  if(!id.ends_with(suffix))continue;
  const auto stem=id.substr(0,id.size()-suffix.size());
  if(AeloHudPack::remoteCollection(stem) ||
     (suffix!="_chat" && AurexaTextFX::kind(stem)!=AurexaTextFX::Kind::None))return std::string(stem);
  break;
 }
 for(const auto* name:{"white_leopard","crimson_court","gothic_eclipse","lofi_afterhours","sakura_daydream","velvet_senpai","static_hearts","seaside_reverie","mecha_pulse","cozy_breeze","dreem","moonveil","contact_sheet","glasshouse","deep_current","velvet_hour"}){const std::string stem=name;if(item==stem+"_bundle"||item==stem+"_chat"||item==stem+"_theme"||item==stem+"_text_effect"||item==stem+"_font_effect"||item==stem+"_banner"||item==stem+"_border"||item==stem+"_card"||item==stem+"_frame"||item==stem+"_nametag")return stem;}return "";
}
bool known(const std::string& item) {
 if(AeloNativePremium::purchasedAs(item))return true;
 if(AurexaStickers::isSticker(item))return true;
 if(!collection(item).empty())return true;
 for(const char* stem:{"puppy_cloud","ribbon_daydream","love_letter","peach_paws","lilac_wishes","sugar_bows"})
  if(item==std::string(stem)+"_banner" || item==std::string(stem)+"_border" || item==std::string(stem)+"_nametag")return true;
 for(const char* stem:{"gothic_eclipse","sakura_starlight","lofi_afterhours","velvet_cathedral","lunar_moth","crimson_reverie","sakura_shrine","kitsune_twilight","wisteria_dream","rainy_day_records","midnight_matcha"})
  for(const char* kind:{"banner","border","card","frame","nametag"})
   if(item==std::string(stem)+"_"+kind)return true;
 return artEndpoint==endpoint() && remoteArt.count(item)!=0;
}
std::string endpoint(){return AurexaShopAPI::endpoint();}
void fetch(const std::string& base,const std::string& path,const std::string& token,const LLSD& data,std::function<void(LLSD)> done){
 if(gSavedSettings.getBOOL("AurexaShopWebEnabled")&&path=="/catalog"){AurexaShopAPI::catalog(done);return;}
 AurexaShopAPI::request(base,gSavedSettings.getBOOL("AurexaShopWebEnabled")&&path=="/me"?"/v1/me/entitlements":path,token,data,done);
}
LLUIImagePtr artwork(const std::string& item,bool animate=true,F32 pixels=1048576.f) {
 // Native themes have bundled posters even if the live preview is unavailable.
 if(const auto* theme=AeloNativePremium::purchasedAs(item))
  return LLUI::getUIImage("AurexaStudio70_"+std::string(theme->id));
 if(AeloDecorationArt::known(item))return AeloDecorationArt::preview(item);
 if(AurexaStickers::isSticker(item))return AurexaStickers::image(item,animate);
 if(!known(item))return LLUIImagePtr();
 const F64 now=LLFrameTimer::getElapsedSeconds();const bool reduced=gSavedSettings.getBOOL("AurexaReducedMotion");
 const auto remote=artEndpoint==endpoint()?remoteArt.find(item):remoteArt.end();
 if(remote==remoteArt.end()) {
  struct Frames {std::array<LLUIImagePtr,12> image;std::array<F64,12> retry{};};static std::map<std::string,Frames> cache;
  const bool scene = item.starts_with("deep_current_") || item.starts_with("velvet_hour_") || item.starts_with("white_leopard_");
  const bool poster = scene && (item.ends_with("_theme") || item.ends_with("_bundle"));
  const bool motion = animate && (!scene || gSavedSettings.getBOOL("AurexaPremiumMotion"));
  const int frame=AurexaShopPerf::frame(now,poster ? 1 : 12,8.,motion,reduced);auto& entry=cache[item];
  if(entry.image[frame].isNull()&&now>=entry.retry[frame]){entry.retry[frame]=now+2.;entry.image[frame]=LLUI::getUIImage("AurexaDecor_"+item+"_"+std::to_string(frame));}
  return entry.image[frame];
 }
 struct Loaded { LLUIImagePtr image; F64 touched=0,statsAt=0;F32 pixels=0; int frame=-1; S32 width=0,height=0; };
 static std::map<std::string,Loaded> loaded;
 remote->second.touched=now;
 const auto& data=remote->second.item;
 const std::string url=endpoint()+"/assets/"+data["asset"].asString()+".png";
 auto found=loaded.find(url);
 if(found==loaded.end()) {
  if(loaded.size()>=64) {
   auto oldest=std::min_element(loaded.begin(),loaded.end(),[](const auto& a,const auto& b){return a.second.touched<b.second.touched;});
   loaded.erase(oldest);
  }
  auto* texture=LLViewerTextureManager::getFetchedTextureFromUrl(url,FTT_DEFAULT,false,LLGLTexture::BOOST_UI);
  if(!texture)return LLUIImagePtr();
  texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
  texture->setAddressMode(LLTexUnit::TAM_CLAMP);
  Loaded entry;entry.image=new LLUIImage(url,LLPointer<LLTexture>(texture));
  found=loaded.emplace(url,entry).first;
 }
 auto& entry=found->second;
 pixels=llclamp(pixels,16384.f,1048576.f);
 if(now>=entry.statsAt||pixels>entry.pixels){if(auto* fetched=dynamic_cast<LLViewerFetchedTexture*>(static_cast<LLTexture*>(entry.image->getImage())))fetched->addTextureStats(pixels);entry.pixels=pixels;entry.statsAt=now+.25;}
 entry.touched=now;
 const bool motion=animate && (!data["premium"].asBoolean() || gSavedSettings.getBOOL("AurexaPremiumMotion"));
 const int frame=AurexaShopPerf::frame(now,data["frames"].asInteger(),data["fps"].asReal(),motion,reduced);
 const S32 width=entry.image->getImage()->getWidth(),height=entry.image->getImage()->getHeight();
 if(entry.frame!=frame || entry.width!=width || entry.height!=height)
 {
  entry.frame=frame;entry.width=width;entry.height=height;
  const F32 x=F32(frame%4)*.25f,y=1.f-F32(frame/4)*.25f;
  // Sample within each tile so filtering cannot blend in the next frame.
  const F32 dx=.5f/llmax(8,width),dy=.5f/llmax(8,height);
  entry.image->setClipRegion(LLRectf(x+dx,y-dy,x+.25f-dx,y-.25f+dy));
 }
 return entry.image;
}
std::string frameStyle(const std::string& item) {
 auto style=collection(item);if(!style.empty())return style;
 if(collection(item)=="moonveil")return "moonveil";
 if(item.find("lofi")!=std::string::npos||item.find("records")!=std::string::npos||item.find("matcha")!=std::string::npos)return "lofi_afterhours";
 if(item.find("crimson")!=std::string::npos)return "crimson_court";
 if(item.find("gothic")!=std::string::npos||item.find("cathedral")!=std::string::npos||item.find("moth")!=std::string::npos)return "gothic_eclipse";
 if(item.find("sakura")!=std::string::npos||item.find("wisteria")!=std::string::npos||item.find("kitsune")!=std::string::npos)return "sakura_daydream";
 return "velvet_senpai";
}
void art(const std::string& item,const LLRect& rect,bool cover=false,F32 opacity=1.f) {
 if(AeloDecorationArt::known(item)){AeloDecorationArt::draw(item,rect,opacity);return;}
 const bool border=item.size()>7 && item.compare(item.size()-7,7,"_border")==0;
 if(known(item) && remoteArt.count(item)==0 && border) {
  const bool motion=!gSavedSettings.getBOOL("AurexaReducedMotion");
  auto original=artwork(item);
  if(original) {
   // A portrait ring is one complete illustration. Native-size corner slices
   // exceed small profile pictures and collapse most of the visible ring.
   const LLColor4 tint=LLColor4::white%opacity;
   AurexaProfileDraw::rounded(rect,0.f,tint,tint,original->getImage(),original->getClipRegion());
  }
  AurexaPremium::frame(frameStyle(item),rect,F32(LLFrameTimer::getElapsedSeconds()),motion,opacity,border,!original);
  return;
 }
 auto image=artwork(item);
 const auto uploaded=remoteArt.find(item);
 if(image && uploaded!=remoteArt.end()) {
  // Uploaded art is a 4x4 animation atlas, not a standalone nine-slice texture.
  // Draw exactly one cell inside the destination. Whole-atlas corner sizes
  // otherwise exceed small avatar borders and create inverted/stretched strips.
  const LLColor4 tint(1.f,1.f,1.f,opacity);
  static LLCachedControl<bool> safeFrames(gSavedSettings,"AeloSafeThemeFrames",true);
  if(safeFrames && border && !AurexaProfileDraw::densityFits(rect,image->getWidth(),image->getHeight())){
   // Keep the center clear so an oversize decoration never masks controls.
   const auto color=AurexaThemePalette::current().accent % (.68f*opacity);
   gl_rect_2d(rect,color,false);
   return;
  }
  const auto uv=cover ? AurexaProfileDraw::clippedCover(image->getClipRegion(),
    image->getWidth(),image->getHeight(),rect.getWidth(),rect.getHeight()) : image->getClipRegion();
  AurexaProfileDraw::rounded(rect,cover?14.f:0.f,tint,tint,image->getImage(),uv);
  return;
 }
 if(image) {
  const LLColor4 tint(1.f,1.f,1.f,opacity);
  if(cover) AurexaProfileDraw::rounded(rect,14.f,tint,tint,image->getImage(),
    AurexaProfileDraw::clippedCover(image->getClipRegion(),image->getWidth(),image->getHeight(),rect.getWidth(),rect.getHeight()));
  else image->draw(rect,tint);
 }
}
bool readyArtwork(const LLUIImagePtr& image)
{
 if (!image || image->getWidth() <= 0 || image->getHeight() <= 0) return false;
 const auto* fetched=dynamic_cast<const LLViewerFetchedTexture*>(image->getImage().get());
 return !fetched || (!fetched->isMissingAsset() && fetched->getDiscardLevel()>=0 &&
        fetched!=LLViewerFetchedTexture::sDefaultImagep.get());
}
LLUIImagePtr profileArtwork(const std::string& item, F32 pixels)
{
 if(item.empty()) return {};
 auto image=artwork(item,true,pixels);
 if(readyArtwork(image)) return image;
 image=artwork(item,false,pixels);
 return readyArtwork(image) ? image : LLUIImagePtr();
}
struct Cached {
 LLSD equipped,style,music,stickers,badges;
 LLSD profileArt;
 std::string role;
 F64 musicUntil=0,expires=0,touched=0,presenceUntil=0,effectRefresh=0,badgesAt=0,profileArtUntil=0.;
 U64 serial=0;
 bool pending=false;
 void rememberProfileArt(const LLSD& items,F64 now){
  if(!items.isMap())return;
  profileArt=LLSD::emptyMap();
  for(const auto* slot:{"card","frame"})if(items.has(slot))profileArt[slot]=items[slot];
  profileArtUntil=now+300.;
 }
};
std::map<std::string,Cached> profiles;
// Items being tried on in Edit profile: they show on your own profile only,
// on this computer, until kept or put back.
LLSD tryOn=LLSD::emptyMap();
LLSD withTryOn(const LLUUID& avatar,LLSD items){
 if(avatar!=gAgentID||!tryOn.isMap()||tryOn.size()==0)return items;
 if(!items.isMap())items=LLSD::emptyMap();
 for(auto it=tryOn.beginMap();it!=tryOn.endMap();++it)items[it->first]=it->second;
 return items;
}
U64 profileSerial=0;
void refreshProfile(const std::string& key)
{
 const auto found=profiles.find(key);
 if(found==profiles.end())return;
 auto& profile=found->second;
 const F64 now=LLFrameTimer::getElapsedSeconds();
 profile.expires=llmin(profile.expires,now+5.);
 profile.serial=++profileSerial;
 profile.pending=false;
}
LLRect relative(LLView* view,LLView* parent) {
 S32 x=0,y=0;view->localPointToOtherView(0,0,&x,&y,parent);
 return LLRect(x,y+view->getRect().getHeight(),x+view->getRect().getWidth(),y);
}
LLSD profileItems(const LLUUID& avatar,bool effects=false) {
 if(avatar.isNull())return LLSD();
 const std::string base=endpoint();if(base.empty())return LLSD();
 const auto viewerSession=AurexaShopAccount::token();
 static std::string profileSession;
 if(profileSession!=viewerSession){profiles.clear();profileSession=viewerSession;}
 const std::string key=base+"/profiles/"+avatar.asString();
 if(avatar!=gAgent.getID() && LLMuteList::getInstance()->isMuted(avatar)){
  profiles.erase(key);
  return LLSD();
 }
 if(!profiles.count(key) && profiles.size()>=256) {
  auto victim=profiles.end();for(auto it=profiles.begin();it!=profiles.end();++it)if(!it->second.pending && (victim==profiles.end() || it->second.touched<victim->second.touched))victim=it;
  if(victim==profiles.end())return LLSD();profiles.erase(victim);
 }
 auto& entry=profiles[key];const F64 now=LLFrameTimer::getElapsedSeconds();
 entry.touched=now;
 static F64 nextRequest=0;
 if((now>=entry.expires-5.0 || (effects && now>=entry.effectRefresh)) && !entry.pending && now>=nextRequest &&
    std::count_if(profiles.begin(),profiles.end(),[](const auto& pair){return pair.second.pending;})<4) {
  nextRequest=now+.15;
  const U64 serial=++profileSerial;entry.serial=serial;
  entry.pending=true;
  fetch(base,"/profiles/"+avatar.asString(),viewerSession,LLSD(),[key,base,serial,avatar](LLSD data){
   if(endpoint()!=base)return;
   auto it=profiles.find(key);if(it==profiles.end() || it->second.serial!=serial)return;
   const bool verified=!data.has("error") && LLUUID(data["avatar"].asString())==avatar;
   const F64 completedAt=LLFrameTimer::getElapsedSeconds();
   const bool audienceChecked=verified && data.has("style_ttl");
   const F64 ttl=audienceChecked?llclamp(data["style_ttl"].asReal(),5.,60.):60.;
   it->second.pending=false;it->second.expires=completedAt+(verified?ttl:15.);
   it->second.effectRefresh=LLFrameTimer::getElapsedSeconds()+15.0;
   it->second.badgesAt=LLFrameTimer::getElapsedSeconds();
   it->second.badges=(!data.has("error")&&LLUUID(data["avatar"].asString())==avatar)?data["aelo_badges"]:LLSD();
   it->second.presenceUntil=LLFrameTimer::getElapsedSeconds()+llclamp(data["text_effect_presence_ttl"].asReal(),0.0,75.0);
   if(verified){registerArt(data["decorations"]);it->second.equipped=data["equipped"];it->second.rememberProfileArt(it->second.equipped,LLFrameTimer::getElapsedSeconds());it->second.stickers=AurexaStickers::freePlacement()&&data["stickers_v2"].isArray()?data["stickers_v2"]:data["stickers"];it->second.role=data["role"].asString();it->second.style=data["role_style"];it->second.music=data["music"];it->second.musicUntil=LLFrameTimer::getElapsedSeconds()+llclamp(data["music"]["ttl"].asReal(),0.,75.);}else {it->second.equipped=LLSD();it->second.stickers=LLSD();it->second.role.clear();it->second.style=LLSD();it->second.music=LLSD();it->second.musicUntil=0.;it->second.presenceUntil=0.;}
   if(audienceChecked){
    it->second.profileArtUntil=llmin(it->second.profileArtUntil,it->second.expires);
    it->second.musicUntil=llmin(it->second.musicUntil,it->second.expires);
    it->second.presenceUntil=llmin(it->second.presenceUntil,it->second.expires);
   }
  });
 }
 if(now<entry.expires && entry.equipped.isMap())return withTryOn(avatar,entry.equipped);
 return withTryOn(avatar,now<entry.profileArtUntil?entry.profileArt:LLSD());
}
}
bool AurexaShop::socialAvailable(){
 return LLGridManager::getInstance()->isInProductionGrid();
}
// Declared in rpsocial.h. It asks nothing of the service: it reads what a
// profile already fetched said.
bool AurexaShop::present(const LLUUID& avatar){
 const auto found=profiles.find(endpoint()+"/profiles/"+avatar.asString());
 return found!=profiles.end() && LLFrameTimer::getElapsedSeconds()<found->second.presenceUntil;
}
LLSD AurexaShop::accountBadges(const LLUUID& avatar, bool profileOpen){
 if(avatar.isNull()||!socialAvailable())return LLSD();
 const auto key=endpoint()+"/profiles/"+avatar.asString();
 const auto known=profiles.find(key);
 // Names in busy views share the profile cache. Only an open profile or an
 // account known to have a badge needs the faster revocation refresh.
 const bool hadBadge=known!=profiles.end()&&known->second.badges.isArray()&&known->second.badges.size()>0;
 profileItems(avatar,profileOpen||hadBadge);
 const auto it=profiles.find(key);
 if(it==profiles.end()||!it->second.badges.isArray())return LLSD();
 const F64 age=LLFrameTimer::getElapsedSeconds()-it->second.badgesAt;
 LLSD active;
 for(const auto& badge:llsd::inArray(it->second.badges)){
  if(active.size()>=12)break;
  const auto label=badge["label"].asString();
  if(badge["issuer"].asString()=="Aelo"&&!label.empty()&&label.size()<=192&&
     age<llclamp(badge["ttl"].asReal(),0.,30.))active.append(badge);
 }
 return active;
}
void AurexaShop::requestActivity(const std::string& action,const LLSD& body,std::function<void(LLSD)> done){
 const auto base=endpoint(),token=stored()["token"].asString();
 const auto agent=gAgent.getID();
 if(base.empty()||token.empty()||agent.isNull()||!gAgent.getRegion()||!socialAvailable()){
  LLSD error;error["error"]="Connect Decoration Shop to use activity sharing.";error["http_status"]=401;done(error);return;
 }
 fetch(base,"/v1/activity/"+action,token,body,[base,token,agent,done](LLSD result){
  if(base!=endpoint()||agent!=gAgent.getID()||!socialAvailable()||token!=stored()["token"].asString()){
   LLSD error;error["error"]="The linked account changed. Reload activity to continue.";done(error);return;
  }
  const auto status=result["http_status"].asInteger();
  if(status>=500||status==0)
   result["error"]="The activity service is unavailable. Try again.";
  done(result);
 });
}
namespace {
std::string activeChat;LLUUID experienceOwner;F64 nextExperience=0.;
F64 nextPresence=0.;bool presenceBusy=false;U64 presenceGeneration=0;std::string presenceIdentity;
AurexaTextFX::Kind localInk=AurexaTextFX::Kind::None;
LLUUID localInkLogin;
F64 localInkExpires=0.;
void acceptLocalInk(const LLSD& data){
 if(gAgentID.isNull() || LLUUID(data["avatar"].asString())!=gAgentID)return;
 localInk=AurexaTextFX::equippedKind(data["equipped"]["text_effect"].asString());
 localInkLogin=gAgent.getSessionID();
 localInkExpires=LLFrameTimer::getElapsedSeconds()+300.;
}
AurexaTextFX::Settings makeInk(AurexaTextFX::Kind kind,bool dark){
 if(kind==AurexaTextFX::Kind::None)return {};
 static LLCachedControl<bool> enabled(gSavedSettings,"AurexaChatTextEffects",true);
 static LLCachedControl<bool> reduce(gSavedSettings,"AurexaReducedMotion",false);
 static LLCachedControl<bool> animate(gSavedSettings,"AeloChatTextAnimation",true);
 static LLCachedControl<F32> intensity(gSavedSettings,"AurexaLetterEffectIntensity",.9f);
 if(!enabled || intensity<=0.f)return {};
 return AurexaTextFX::chatSettings({kind,F32(std::fmod(LLFrameTimer::getElapsedSeconds(),3600.)),
         AurexaTextFX::clamp(intensity), animate && !reduce && !AeloAppearance::tokens.reduceMotion,dark},dark);
}
AurexaTextFX::Settings ownInk(bool dark){
 if(localInkLogin!=gAgent.getSessionID() || !gAgent.getRegion() ||
    LLFrameTimer::getElapsedSeconds()>=localInkExpires)return {};
 return makeInk(localInk,dark);
}
void updatePresence(){
 const auto base=endpoint();const std::string token=stored()["token"].asString();
 const auto agent=gAgentID;const std::string identity=base+agent.asString()+token;
 if(identity!=presenceIdentity){presenceIdentity=identity;++presenceGeneration;presenceBusy=false;nextPresence=0.;profiles.clear();localInkExpires=0.;}
 // Const lookup prevents inserting null song fields into an empty map.
 // Those fields would make the server reject the text-effect heartbeat.
 const LLSD music=gSavedPerAccountSettings.getBOOL("AeloShareSpotify")?AeloMusic::metadata():LLSD::emptyMap();
 const bool hide=gSavedPerAccountSettings.getBOOL("AeloHideRole");
 // Face Call (llaelophone.cpp): the phone calls only someone whose viewer says
 // here that it can take one, which it can while its voice is on.
 const bool faceCall=LLVoiceClient::instanceExists()&&LLVoiceClient::getInstance()->voiceEnabled();
 const std::string identityState=identity+music["title"].asString()+"\n"+music["artist"].asString()+(hide?"hidden":"visible")+(faceCall?" calls":"");
 static std::string lastState;if(identityState!=lastState){lastState=identityState;nextPresence=0.;}
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(agent.isNull() || !gAgent.getRegion() || token.empty() || base.empty() || presenceBusy || now<nextPresence)return;
 presenceBusy=true;nextPresence=now+25.;const U64 generation=presenceGeneration;
 LLSD body;body["client"]="aurexa";body["text_effect_protocol"]=1;body["hide_role"]=hide;body["music"]=music;
 if(faceCall)body["face_call"]=1;
 AeloMoments::beat(); // ends "until I leave" once you have left
 fetch(base,"/viewer-presence",token,body,[base,agent,generation](LLSD data){
  if(generation!=presenceGeneration || base!=endpoint() || agent!=gAgentID)return;
  presenceBusy=false;
  if(data.has("error") || LLUUID(data["avatar"].asString())!=agent){
   if(data["http_status"].asInteger()==401 || data["http_status"].asInteger()==403)localInkExpires=0.;
   LL_WARNS("AeloShop") << "Text-effect heartbeat rejected (HTTP " << data["http_status"].asInteger() << "). Refresh the shop connection." << LL_ENDL;return;
  }
  acceptLocalInk(data);
  auto& cache=profiles[base+"/profiles/"+agent.asString()];
  registerArt(data["decorations"]);
  cache.equipped=data["equipped"];cache.role=data["role"].asString();cache.style=data["role_style"];cache.music=data["music"];cache.musicUntil=LLFrameTimer::getElapsedSeconds()+llclamp(data["music"]["ttl"].asReal(),0.,75.);cache.expires=LLFrameTimer::getElapsedSeconds()+60.;
  cache.rememberProfileArt(cache.equipped,LLFrameTimer::getElapsedSeconds());
  cache.effectRefresh=LLFrameTimer::getElapsedSeconds()+15.;
  cache.badges=data["aelo_badges"];cache.badgesAt=LLFrameTimer::getElapsedSeconds();
  cache.presenceUntil=LLFrameTimer::getElapsedSeconds()+llclamp(data["text_effect_presence_ttl"].asReal(),0.0,75.0);
  cache.pending=false;cache.serial=++profileSerial;
 });
}
}
void AurexaShop::updateExperience(){
 AurexaTextFX::draftStyleProvider=+[](bool dark){
  static LLCachedControl<bool> preview(gSavedSettings,"AeloChatDraftEffects",true);
  return preview?ownInk(dark):AurexaTextFX::Settings{};
 };
 AeloMusic::update();
 RPSocial::update();
 AeloMotionShare::update();
 syncThemes();
 if(experienceOwner!=gAgentID){experienceOwner=gAgentID;activeChat.clear();gSavedSettings.setString("AurexaActivePremiumTheme","");nextExperience=0.;AurexaTheme::apply();}
 const F64 now=LLFrameTimer::getElapsedSeconds();if(now<nextExperience || gAgentID.isNull())return;nextExperience=now+1.;
 updatePresence();
 const LLSD equipped=profileItems(gAgentID);
 // Old uploaded themes keep their purchase IDs. Only a verified entitlement
 // can restore that selection as a built-in theme; no ZIP is downloaded.
 if(!gSavedPerAccountSettings.getBOOL("AeloNativeThemeMigrated")){
  auto previous=gSavedSettings.getString("AeloArchivedHudPack");
  if(previous.empty())previous=gSavedSettings.getString("AeloActiveHudPack");
  if(previous.starts_with("shop:"))previous.erase(0,5);
  if(const auto* native=AeloNativePremium::purchasedAs(previous);native&&ownsTheme(native->id)){
   gSavedPerAccountSettings.setString("AeloNativeThemeSelection",native->id);
   gSavedPerAccountSettings.setBOOL("AurexaUsePremiumTheme",true);
   gSavedPerAccountSettings.setBOOL("AeloNativeThemeMigrated",true);
  }
 }
 std::string theme=gSavedPerAccountSettings.getBOOL("AurexaUsePremiumTheme")?collection(equipped["theme"].asString()):"";
 const auto local=gSavedPerAccountSettings.getString("AeloNativeThemeSelection");
 if(AeloNativePremium::find(theme)){
  if(!ownsTheme(theme))theme.clear();
  else if(theme=="isoline" && gSavedPerAccountSettings.getBOOL("AeloIsolineDark"))theme="isoline_dark";
 }
 if(gSavedPerAccountSettings.getBOOL("AurexaUsePremiumTheme")&&AeloNativePremium::localSelection(local)&&ownsTheme(local))theme=local;
 activeChat=gSavedPerAccountSettings.getBOOL("AurexaUseChatPack")?collection(equipped["chat"].asString()):"";
 if(activeChat.empty() && gSavedPerAccountSettings.getBOOL("AurexaUseChatPack") && (AeloCoastal::supported(theme)||theme=="contact_sheet"))activeChat=theme;
 if(theme!=gSavedSettings.getString("AurexaActivePremiumTheme")){gSavedSettings.setString("AurexaActivePremiumTheme",theme);AurexaTheme::apply();}
}
LLUIImagePtr AurexaShop::chatImage(){return activeChat.empty()?LLUIImagePtr():artwork(activeChat+"_card");}
bool AurexaShop::chatStyled(){return !activeChat.empty();}
bool AurexaShop::chatUsesArtwork(){return AeloDecorationArt::known(activeChat+"_chat");}
LLColor4 AurexaShop::chatSurface(bool mine){
 if(activeChat=="white_leopard")return mine?LLColor4(.91f,.92f,.94f,1.f):LLColor4(.97f,.97f,.98f,1.f);
 if(const auto scene=AeloCollectibles::find(activeChat+"_chat")){
  const auto bg=scene.set->background;
  return LLColor4(F32(bg>>16)/255.f,F32((bg>>8)&255)/255.f,F32(bg&255)/255.f,1.f);
 }
 if(activeChat=="arcade_cabinet")return mine ? LLColor4(.10f,.07f,.17f,1.f) : LLColor4(.06f,.07f,.13f,1.f);
 if(activeChat=="paper_district")return mine ? LLColor4(.13f,.22f,.49f,1.f) : LLColor4(.07f,.13f,.32f,1.f);
 if(activeChat=="sample_room")return mine ? LLColor4(.19f,.16f,.14f,1.f) : LLColor4(.10f,.10f,.12f,1.f);
 if(activeChat=="kitty_hotline")return mine ? LLColor4(.26f,.09f,.19f,1.f) : LLColor4(.16f,.045f,.11f,1.f);
 if(activeChat=="night_service")return mine ? LLColor4(.13f,.17f,.22f,1.f) : LLColor4(.07f,.08f,.10f,1.f);
 if(const auto scene=AeloPremiumScenes::style(activeChat);scene!=AeloPremiumScenes::Style::None)
  return AeloPremiumScenes::materials(scene).surface;
 if(activeChat=="contact_sheet")return AeloContactSheet::surface(mine);
 if(activeChat=="moonveil")return AeloMoonveil::surface(mine);
 if(AeloCoastal::supported(activeChat))return AeloCoastal::surface(activeChat,mine);
 if(activeChat=="sakura_daydream")return mine?LLColor4(.97f,.83f,.90f,1.f):LLColor4(.99f,.94f,.96f,1.f);
 if(activeChat=="seaside_reverie")return mine?LLColor4(.76f,.91f,.94f,1.f):LLColor4(.92f,.97f,.98f,1.f);
 LLColor4 base(.10f,.09f,.14f,1.f);
 if(activeChat=="crimson_court")base=LLColor4(.16f,.07f,.10f,1.f);
 else if(activeChat=="lofi_afterhours")base=LLColor4(.15f,.12f,.10f,1.f);
 else if(activeChat=="velvet_senpai")base=LLColor4(.17f,.10f,.16f,1.f);
 else if(activeChat=="static_hearts")base=LLColor4(.10f,.13f,.10f,1.f);
 else if(activeChat=="mecha_pulse")base=LLColor4(.06f,.13f,.16f,1.f);
 if(mine)for(S32 i=0;i<3;++i)base.mV[i]+=.06f;
 return base;
}
// Keep the four-argument symbol available to objects from incremental builds.
void AurexaShop::drawChatBubble(const LLRect& rect,F32 age,bool own,F32 alpha){
 drawChatBubble(rect,age,own,alpha,true,true);
}
void AurexaShop::drawChatBubble(const LLRect& rect,F32 age,bool own,F32 alpha,bool topCap,bool bottomCap){
 if(activeChat.empty()||rect.isEmpty())return;
 const LLLocalClipRect clip(rect);
 if(AeloDecorationArt::known(activeChat+"_chat")){
  LLRect body=rect;body.stretch(-7);if(!topCap)body.mTop=rect.mTop;if(!bottomCap)body.mBottom=rect.mBottom;
  if(!AeloDecorationArt::interior(activeChat+"_chat",body,alpha,chatSurface(own)%(.68f*alpha),topCap,bottomCap))
   gl_rect_2d(body,chatSurface(own)%alpha,true);
  AeloDecorationArt::draw(activeChat+"_chat",rect,alpha,topCap,bottomCap);
  return;
 }
 if(AeloHudPack::remoteCollection(activeChat)){
  const auto shape=(activeChat=="sample_room" || activeChat=="kitty_hotline") ? AurexaProfileDraw::Shape::Round : AurexaProfileDraw::Shape::Step;
  if(topCap && bottomCap)
   AurexaProfileDraw::silhouette(rect,shape,chatSurface(own)%alpha,chatSurface(own)%alpha,8.f);
  static LLCachedControl<bool> safeFrames(gSavedSettings,"AeloSafeThemeFrames",true);
  if(!safeFrames) art(activeChat+"_chat",rect,false,alpha);
  else if(AeloHudPack::activeId()!=activeChat || !AeloHudPack::drawChat(rect,alpha,topCap,bottomCap)){
   // Archived catalog atlases never declared where their ornaments end.
   // Keep their colors and use native-resolution trim until replaced.
   const auto color=chatInk() % (.34f*alpha);
   if(rect.getWidth()>24){
    if(topCap) gl_line_2d(rect.mLeft+8,rect.mTop-1,rect.mRight-8,rect.mTop-1,color);
    if(bottomCap) gl_line_2d(rect.mLeft+8,rect.mBottom+1,rect.mRight-8,rect.mBottom+1,color);
    if(!AeloHudPack::reduceDockMotion() && gSavedSettings.getBOOL("AurexaPremiumMotion") && topCap){
     const F32 phase=F32(std::fmod(std::floor(LLFrameTimer::getElapsedSeconds()*8.)/8.,4.)/4.);
     const S32 point=rect.mLeft+10+ll_round((rect.getWidth()-24)*phase);
     gl_line_2d(point,rect.mTop-1,point+4,rect.mTop-1,chatInk() % (.65f*alpha));
    }
   }
  }
  return;
 }
 const bool motion=!gSavedSettings.getBOOL("AurexaReducedMotion");
 AurexaPremium::bubble(activeChat,rect,age,own,motion,gSavedSettings.getF32("AurexaChatEffectIntensity"),alpha,topCap,bottomCap);
}
LLColor4 AurexaShop::chatInk(){
 if(activeChat=="white_leopard")return LLColor4(.09f,.10f,.12f,1.f);
 if(AeloCollectibles::find(activeChat+"_chat"))return LLColor4(.98f,.97f,1.f,1.f);
 if(activeChat=="kitty_hotline")return LLColor4(1.f,.94f,.98f,1.f);
 if(activeChat=="contact_sheet")return AeloContactSheet::ink();
 if(activeChat=="moonveil")return AeloMoonveil::ink();
 if(activeChat.empty())return LLUIColorTable::instance().getColor("AurexaText").get();
 if(const auto scene=AeloPremiumScenes::style(activeChat);scene!=AeloPremiumScenes::Style::None)
  return AeloPremiumScenes::materials(scene).ink;
 return AurexaPremium::light(activeChat)?LLColor4(.10f,.12f,.18f,1.f):LLColor4(.97f,.98f,1.f,1.f);
}
LLColor4 AurexaShop::chatText(bool,F32){return chatInk();}
std::array<S32,4> AurexaShop::chatInsets(S32 width,bool compact,bool topCap,bool bottomCap){
 if(compact)return {8,6,8,6};
 auto result=AeloDecorationArt::insets(activeChat+"_chat");
 if(*std::max_element(result.begin(),result.end())==0)result.fill(llmax(16,AeloHudPack::chatInset()));
 const S32 limit=llmax(6,llmin(32,(width-40)/2));
 result[0]=llclamp(result[0],6,limit);result[2]=llclamp(result[2],6,limit);
 result[1]=topCap?llclamp(result[1],8,32):6;result[3]=bottomCap?llclamp(result[3],8,32):6;
 return result;
}
S32 AurexaShop::chatPadding(S32 width,bool compact){
 const auto inset=chatInsets(width,compact);return llmax(inset[0],inset[2]);
}
AurexaTextFX::Settings AurexaShop::previewGlyphEffect(const std::string& style,bool dark,bool animate){
 auto recipe=makeInk(AurexaTextFX::kind(style),dark);
 recipe.motion=recipe.motion&&animate;
 return recipe;
}
AurexaTextFX::Settings AurexaShop::chatGlyphEffect(const LLUUID& sender,bool dark){
 if(sender.isNull() || !gSavedSettings.getBOOL("AurexaChatTextEffects"))return {};
 if(sender==gAgentID)return ownInk(dark);
 const auto items=profileItems(sender,true);
 const auto found=profiles.find(endpoint()+"/profiles/"+sender.asString());
 if(found==profiles.end() || LLFrameTimer::getElapsedSeconds()>=found->second.presenceUntil)return {};
 return makeInk(AurexaTextFX::equippedKind(items["text_effect"].asString()),dark);
}
AurexaTextFX::Settings AurexaShop::chatGlyphEffect(const LLUUID& sender,const LLColor4& surface){
 return chatGlyphEffect(sender,AeloAppearance::contrast(LLColor4::white,surface)>=
                               AeloAppearance::contrast(LLColor4::black,surface));
}
F32 AurexaShop::chatTextShift(bool,F32){return 0.f;}
F32 AurexaShop::chatFade(F32 elapsed){return gSavedSettings.getBOOL("AurexaReducedMotion")?1.f:AurexaChat::arrivalAlpha(elapsed);}
F32 AurexaShop::chatArrival(F32 elapsed){
 if(gSavedSettings.getBOOL("AurexaReducedMotion"))return 0.f;
 const F32 speed=activeChat=="lofi_afterhours"||activeChat=="seaside_reverie"?.75f:activeChat=="mecha_pulse"||activeChat=="static_hearts"?1.25f:1.f;
 return AurexaChat::arrivalOffset(elapsed*speed,false);
}
bool AurexaShop::notifyChat()
{
 if (!gSavedSettings.getBOOL("AurexaChatPackSounds")) return false;
 return playMessageCue();
}
bool AurexaShop::playMessageCue()
{
 // A separately equipped chat decoration takes priority over the current
 // theme; themes without a cue of their own use the default premium one.
 const bool pack = !activeChat.empty() && gSavedPerAccountSettings.getBOOL("AurexaUseChatPack");
 const auto selection = pack ? activeChat : AurexaGlass::presentation();
 const auto* setting = AurexaThemeClicks::soundSwitch(selection);
 if (setting && !gSavedSettings.getBOOL(setting)) return false;
 const auto* sound = AurexaThemeClicks::messageFor(selection);
 const auto callback = LLUI::getInstance()->mAudioCallback;
 if (!sound || !callback) return false;
 // One cue per burst: a message and its pop-up share this cooldown.
 static F64 next = 0.;
 const F64 now = LLFrameTimer::getElapsedSeconds();
 if (now < next) return true;
 next = now + .8;
 callback(LLUUID(sound->playback));
 return true;
}
namespace {
void identityChanged(const LLUUID& avatar,const std::string& signature){
 static std::map<LLUUID,std::string> displayed;auto old=displayed.find(avatar);
 if((old==displayed.end() && !signature.empty()) || (old!=displayed.end() && old->second!=signature)){
  LLVOAvatar::invalidateNameTag(avatar);if(signature.empty())displayed.erase(avatar);
  else{if(displayed.size()>=512){displayed.clear();LLVOAvatar::invalidateNameTags();}displayed[avatar]=signature;}
 }
}
std::string shortLabel(const std::string& value,size_t limit){auto s=utf8str_to_wstring(value);if(s.size()>limit){s.resize(limit-1);s.push_back(0x2026);}return wstring_to_utf8str(s);}
}
LLSD AurexaShop::roleStyle(const LLUUID& avatar){
 // The shop's automated account always wears a Bot label, even to itself.
 if(AeloShopBot::is(avatar)){LLSD bot;bot["label"]="Bot \xC2\xB7 Aelo Shop";bot["color"]="#A8DCFF";bot["bold"]=true;bot["outline"]=true;bot["bot"]=true;return bot;}
 if(avatar==gAgentID && gSavedPerAccountSettings.getBOOL("AeloHideRole"))return LLSD();
 profileItems(avatar);const auto it=profiles.find(endpoint()+"/profiles/"+avatar.asString());
 return it!=profiles.end() && LLFrameTimer::getElapsedSeconds()<it->second.expires?it->second.style:LLSD();
}
std::string AurexaShop::musicLabel(const LLUUID& avatar){
 LLSD music;
 if(avatar==gAgentID)music=AeloMusic::metadata();
 else{profileItems(avatar,true);const auto it=profiles.find(endpoint()+"/profiles/"+avatar.asString());if(it!=profiles.end() && LLFrameTimer::getElapsedSeconds()<it->second.musicUntil)music=it->second.music;}
 const auto title=music["title"].asString();if(title.empty())return "";
 return "     "+shortLabel(title,28)+(music["artist"].asString().empty()?"":" — "+shortLabel(music["artist"].asString(),22));
}
std::string AurexaShop::roleLabel(const LLUUID& avatar){
 const auto style=roleStyle(avatar);const auto icon=style["icon"].asString();
 const std::string label=style["label"].asString().empty()?"":(icon=="crown"?std::string("♛ "):icon=="star"?std::string("★ "):icon=="shield"?std::string("◆ "):std::string())+shortLabel(style["label"].asString(),24);
 identityChanged(avatar,label+style["color"].asString()+style["font"].asString()+style["size"].asString()+style["bold"].asString()+style["italic"].asString()+style["glow"].asString()+style["outline"].asString()+musicLabel(avatar));
 return label;
}
void AurexaShop::drawMusicIcon(const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,F32 x,F32 y,F32 alpha){
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
 auto vertex=[&](F32 dx,F32 dy){const auto p=origin+xAxis*(x+dx*(4.f/3.f))+yAxis*(y+dy*(4.f/3.f));gGL.vertex3fv(p.mV);};
 gGL.color4f(.114f,.725f,.329f,alpha);gGL.begin(LLRender::TRIANGLE_FAN);vertex(0.f,0.f);
 for(S32 i=0;i<=32;++i){const F32 a=F32(i)*F_TWO_PI/32.f;vertex(std::cos(a)*6.f,std::sin(a)*6.f);}gGL.end();
 gGL.color4f(.02f,.06f,.03f,alpha);
 for(S32 row=0;row<3;++row){gGL.begin(LLRender::TRIANGLE_STRIP);for(S32 i=0;i<=12;++i){const F32 dx=-3.8f+F32(i)*.6f;const F32 dy=2.f-F32(row)*1.9f-.065f*dx*dx;vertex(dx,dy+.4f);vertex(dx,dy-.4f);}gGL.end();}
 gGL.color4f(1.f,1.f,1.f,1.f);
}
AurexaTextFX::Settings AurexaShop::nameEffect(const LLUUID& avatar,LLColor4& color,bool light){
 if(avatar.isNull() || !gSavedSettings.getBOOL("AurexaProfileDecorations"))return {};
 const auto stem=collection(profileItems(avatar)["font_effect"].asString());
 // A colour you picked for this one person comes first, then the one they
 // wear, then the general colour for friends and favorites.
 const auto highlight=[&]{return AurexaSocial::nameColor(avatar,LLAvatarTracker::instance().isBuddy(avatar),color);};
 if(stem.empty() || gSavedPerAccountSettings.getLLSD("AurexaPersonColors").has(avatar.asString())){if(highlight() || stem.empty())return {};}
 const bool motion=gSavedSettings.getBOOL("AurexaPremiumMotion")&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&!AeloAppearance::tokens.reduceMotion;
 auto recipe=AurexaTextFX::make(stem,F32(std::fmod(LLFrameTimer::getElapsedSeconds(),3600.)),1.f,motion,!light);
 if(recipe.kind==AurexaTextFX::Kind::None){highlight();return {};}
 recipe.name=true;
 // Text labels cache the still fallback. Animate at draw time, never by
 // changing a label's style every frame or applying ink to its siblings.
 const auto colors=AurexaTextFX::palette(recipe.kind);
 const auto ink=AurexaTextFX::swatch(light?colors.light:colors.dark);
 for(S32 i=0;i<3;++i)color.mV[i]=ink[i];
 return recipe;
}
bool AurexaShop::profileBorderEquipped(const LLUUID& avatar) {
 return gSavedSettings.getBOOL("AurexaProfileDecorations")&&!profileItems(avatar)["border"].asString().empty();
}
LLRect AurexaShop::profilePortraitRect(const LLUUID& avatar,const LLRect& outer) {
 const auto item=gSavedSettings.getBOOL("AurexaProfileDecorations")?profileItems(avatar)["border"].asString():std::string{};
 if(AeloDecorationArt::known(item))return AeloDecorationArt::portraitRect(item,outer);
 LLRect picture(outer);
 // Older/custom rings have no declared opening. Keep their complete image and
 // a conservative inset instead of putting the photo outside the ring.
 const S32 padding=item.empty()?5:ll_round(F32(llmin(outer.getWidth(),outer.getHeight()))*.22f);
 picture.stretch(-padding);return picture;
}
bool AurexaShop::drawProfilePortrait(const LLUUID& avatar,const LLRect& box,LLTexture* image,F32 alpha) {
 if(!gSavedSettings.getBOOL("AurexaProfileDecorations"))return false;
 return AeloDecorationArt::portrait(profileItems(avatar)["border"].asString(),box,image,alpha);
}
void AurexaShop::drawPortraitBorder(const LLUUID& avatar,const LLRect& rect,F32 alpha) {
 if(!gSavedSettings.getBOOL("AurexaProfileDecorations"))return;
 const auto item=profileItems(avatar)["border"].asString();
 if(!item.empty())art(item,rect,false,alpha);
}
void AurexaShop::drawProfile(const LLUUID& avatar,LLView* panel,LLView* banner,LLView* picture) {
 if(!gSavedSettings.getBOOL("AurexaProfileDecorations"))return;
 const auto equipped=profileItems(avatar);
 if(banner)art(equipped["banner"].asString(),relative(banner,panel),true);
 if(picture)art(equipped["border"].asString(),relative(picture,panel));
}
bool AurexaShop::drawEquippedCardBackground(const LLUUID& avatar,LLView* panel,F32 opacity) {
 if(!gSavedSettings.getBOOL("AurexaProfileDecorations"))return false;
 const LLRect rect=panel->getLocalRect();
 if(rect.isEmpty())return false;
 const auto item=profileItems(avatar)["card"].asString();
 if(AeloDecorationArt::known(item)){
  // Keep the decorated identity during asynchronous loading, without flashing
  // the old avatar background. The reading panels retain their own contrast.
  gl_rect_2d(rect,LLColor4(.07f,.08f,.12f,opacity));
  return AeloDecorationArt::draw(item,rect,opacity*LLViewDrawContext::getCurrentContext().mAlpha);
 }
 const auto image=profileArtwork(item,F32(rect.getWidth())*rect.getHeight());
 if(!image)return false;
 const auto tint=LLColor4::white % (opacity*LLViewDrawContext::getCurrentContext().mAlpha);
 AurexaProfileDraw::rounded(rect,0.f,tint,tint,image->getImage(),AurexaProfileDraw::clippedCover(
   image->getClipRegion(),image->getWidth(),image->getHeight(),rect.getWidth(),rect.getHeight()));
 return true;
}
void AurexaShop::drawActivityBackground(const LLUUID& avatar, const LLRect& rect, const std::string& style)
{
 if ((style!="profile" && style!="collection") || !gSavedSettings.getBOOL("AurexaProfileDecorations")) return;
 const auto equipped=profileItems(avatar);
 const auto theme=collection(equipped["theme"].asString());
 const std::string card=equipped["card"].asString();
 const auto remote=remoteArt.find(card);
 const bool downloadable=remote!=remoteArt.end() && AeloHudPack::remoteCollection(remote->second.item["collection"].asString());
 const std::string item=style=="profile" || AeloNativePremium::isSignature(theme) || (theme.empty() && downloadable) ?
     card : theme.empty() ? "" : theme+"_card";
 if (!item.empty()) art(item,rect,true,.22f);
}
namespace {
bool sharpUploadedProfileFrames()
{
 static LLCachedControl<bool> enabled(gSavedSettings,"AeloSharpUploadedProfileFrames",true);
 return enabled;
}

bool drawUploadedProfileFrame(const std::string& item,const LLRect& rect,F32 alpha)
{
 const auto found=remoteArt.find(item);
 if(found==remoteArt.end())return false;
 const auto& manifest=found->second.item["profile_frame"];
 const S32 schema=manifest["schema"].asInteger();
 if(schema!=1&&schema!=2)return false;
 const auto& variants=manifest["variants"];
 if(!variants.isArray()||variants.size()>3)return false;
 const auto scale=LLUI::getScaleFactor();
 const F32 density=llmax(scale.mV[VX],scale.mV[VY]);
 const LLSD* variant=nullptr;
 for(const auto& candidate:llsd::inArray(variants)){
  const S32 tier=candidate["tier"].asInteger();
  if((tier==1||tier==2||tier==4)&&tier>=density&&(!variant||tier<(*variant)["tier"].asInteger()))
   variant=&candidate;
 }
 if(!variant)return false;
 AeloFramePolicy::Frame spec;
 spec.tier=(*variant)["tier"].asInteger();
 spec.minAspect=20;spec.maxAspect=400;
 const auto& slices=(*variant)["margins_px"];
 const auto& size=(*variant)["size_px"];
 if(!slices.isArray()||slices.size()!=4||!size.isArray()||size.size()!=2)return false;
 for(S32 i=0;i<4;++i){
  spec.margins[i]=slices[i].asInteger();
  if(!slices[i].isInteger()||spec.margins[i]<1||spec.margins[i]>(schema==1?12:173)*spec.tier)return false;
 }
 const S32 width=size[0].asInteger(),height=size[1].asInteger();
 if(width<1||height<1||width>1024||height>1536||!spec.fitsSource(width,height))return false;
 const auto hash=(*variant)["asset"].asString();
 if(hash.size()!=64||hash.find_first_not_of("0123456789abcdef")!=std::string::npos)return false;
 const auto url=artEndpoint+"/assets/"+hash+".png";
 auto* texture=LLViewerTextureManager::getFetchedTextureFromUrl(url,FTT_DEFAULT,true,LLGLTexture::BOOST_UI);
 if(!texture||texture->isMissingAsset())return false;
 texture->addTextureStats(F32(width)*height);
 const auto backing=[](S32 value){S32 side=1;while(side<value)side*=2;return side;};
 if(texture->getDiscardLevel()!=0||texture->getWidth()!=backing(width)||texture->getHeight()!=backing(height))
  return false;
 texture->setFilteringOption(LLTexUnit::TFO_TRILINEAR);
 texture->setAddressMode(LLTexUnit::TAM_CLAMP);
 const F32 texWidth=F32(texture->getWidth()),texHeight=F32(texture->getHeight());
 const LLRectf uv(.5f/texWidth,(height-.5f)/texHeight,(width-.5f)/texWidth,.5f/texHeight);
 return AurexaProfileDraw::frame(rect,texture,uv,width,height,spec,alpha,true,true,true);
}
}

std::array<S32,4> AurexaShop::profileFrameInsets(const LLUUID& avatar,const LLRect* bounds){
 std::array<S32,4> result{};
 if(!gSavedSettings.getBOOL("AurexaProfileDecorations"))return result;
 const auto id=profileItems(avatar)["frame"].asString();
 if(id.empty())return result;
 if(AeloDecorationArt::known(id)){
  if(bounds){
   const auto inner=AeloDecorationArt::readingRect(id,*bounds);
   return {inner.mLeft-bounds->mLeft,bounds->mTop-inner.mTop,bounds->mRight-inner.mRight,inner.mBottom-bounds->mBottom};
  }
  return AeloDecorationArt::insets(id);
 }
 const auto found=remoteArt.find(id);
 if(found!=remoteArt.end()){
  const auto& manifest=found->second.item["profile_frame"];
  const auto& insets=manifest["content_insets_dp"];
  if((manifest["schema"].asInteger()==1||manifest["schema"].asInteger()==2)&&insets.isArray()&&insets.size()==4){
   for(S32 i=0;i<4;++i)result[i]=llclamp(insets[i].asInteger(),12,72)+8;
   return result;
  }
 }
 // Old illustrated frames retain their complete 22% source bands. Their
 // destination gutters agree with profileTrim, not the old generic thin trim.
 result.fill(80);
 return result;
}

void AurexaShop::drawCardFrame(const LLUUID& avatar,LLView* panel) {
 if(!gSavedSettings.getBOOL("AurexaProfileDecorations"))return;
 const auto frame=profileItems(avatar)["frame"].asString();
 if(frame.empty())return;
 LLRect rect=panel->getLocalRect();rect.stretch(-3);
 if(rect.isEmpty())return;
 const F32 alpha=LLViewDrawContext::getCurrentContext().mAlpha;
 if(AeloDecorationArt::draw(frame,rect,alpha))return;
 const bool hosted=artEndpoint==endpoint() && remoteArt.count(frame)!=0;
 const bool sharp=hosted && sharpUploadedProfileFrames();
 const LLLocalClipRect clip(rect);
 if(sharp&&drawUploadedProfileFrame(frame,rect,alpha))return;
 const auto image=profileArtwork(frame,F32(rect.getWidth())*rect.getHeight());
 if(image){
  const auto uv=image->getClipRegion();
  if(!hosted){
   // Preserve native-sized corners on the original illustrations, including Moonveil.
   if(!AurexaProfileDraw::profileTrim(rect,image->getImage(),uv,alpha))return;
   const bool motion=gSavedSettings.getBOOL("AurexaPremiumMotion") && !gSavedSettings.getBOOL("AurexaReducedMotion");
   AurexaPremium::frame(frameStyle(frame),rect,F32(LLFrameTimer::getElapsedSeconds()),motion,alpha,false,false);
   return;
  }
  if(AurexaProfileDraw::profileTrim(rect,image->getImage(),uv,alpha))return;
 }
 const auto color=AurexaThemePalette::current().accent % (.72f*alpha);
 gl_rect_2d(rect,color,false);
}

namespace {
class PortraitObserver final : public LLAvatarPropertiesObserver {
public:
 std::map<LLUUID,F64> watched;
 F64 next=0;
 void request(const LLUUID& avatar) {
  const F64 now=LLFrameTimer::getElapsedSeconds();
  auto it=watched.find(avatar);
  if(now<next || (it!=watched.end() && now-it->second<120.0))return;
  auto* processor=LLAvatarPropertiesProcessor::getInstance();
  if(it==watched.end()) {
   if(watched.size()>=128){auto old=std::min_element(watched.begin(),watched.end(),[](const auto& a,const auto& b){return a.second<b.second;});processor->removeObserver(old->first,this);watched.erase(old);}
   processor->addObserver(avatar,this);
  }
  watched[avatar]=now;next=now+.25;
  processor->sendAvatarLegacyPropertiesRequest(avatar);
 }
 void processProperties(void* data,EAvatarProcessorType type) override {
  if(!data)return;
  LLUUID avatar,id;
  if(type==APT_PROPERTIES_LEGACY){auto* p=static_cast<LLAvatarLegacyData*>(data);avatar=p->avatar_id;id=p->image_id;}
  else if(type==APT_PROPERTIES){auto* p=static_cast<LLAvatarData*>(data);avatar=p->avatar_id;id=p->image_id;}
  else return;
  if(watched.count(avatar))LLAvatarIconIDCache::getInstance()->add(avatar,id);
 }
};
// A billboard in the native name-tag pixel basis: unaffected by scene exposure.
void billboard(LLTexture* texture,const LLRectf& uv,const LLRect& rect,
               const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,F32 alpha,F32 radius=9.f) {
 if(!texture || rect.getWidth()<=0 || rect.getHeight()<=0)return;
 gGL.getTexUnit(0)->bind(texture);
 radius=llmin(radius,F32(llmin(rect.getWidth(),rect.getHeight()))*.5f);
 const auto scale = LLUI::getScaleFactor();
 const auto vertex=[&](F32 x,F32 y,F32 dx,F32 dy,F32 coverage){
  const F32 u=llclamp((x-F32(rect.mLeft))/F32(rect.getWidth()),0.f,1.f);
  const F32 v=llclamp((y-F32(rect.mBottom))/F32(rect.getHeight()),0.f,1.f);
  gGL.color4f(1.f,1.f,1.f,alpha*coverage);
  gGL.texCoord2f(uv.mLeft+u*uv.getWidth(),uv.mBottom+v*uv.getHeight());
  const LLVector3 position=origin+xAxis*(x+dx)+yAxis*(y+dy);gGL.vertex3fv(position.mV);
 };
 constexpr S32 subdivisions = 8, cornerPoints = subdivisions + 1, pointCount = 4 * cornerPoints;
 const auto edge = [&](S32 index, bool feather)
 {
  index %= pointCount;
  const S32 corner=index/cornerPoints;
  constexpr S32 quarter=AurexaProfileDraw::circleSegments/4;
  const auto& normal=AurexaProfileDraw::unitCircle()[corner*quarter+(index%cornerPoints)*(quarter/subdivisions)];
  const F32 cx=corner==0||corner==3?F32(rect.mRight)-radius:F32(rect.mLeft)+radius;
  const F32 cy=corner<2?F32(rect.mTop)-radius:F32(rect.mBottom)+radius;
  const F32 nx=normal.mV[VX],ny=normal.mV[VY],offset=feather?.65f:-.45f;
  vertex(cx+nx*radius,cy+ny*radius,offset*nx/scale.mV[VX],offset*ny/scale.mV[VY],feather?0.f:1.f);
 };
 gGL.begin(LLRender::TRIANGLE_FAN);
 vertex(F32(rect.mLeft+rect.mRight)*.5f,F32(rect.mBottom+rect.mTop)*.5f,0.f,0.f,1.f);
 for(S32 i=0;i<=pointCount;++i)edge(i,false);
 gGL.end();
 gGL.begin(LLRender::TRIANGLE_STRIP);
 for(S32 i=0;i<=pointCount;++i){edge(i,false);edge(i,true);}
 gGL.end();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.color4f(1.f,1.f,1.f,1.f);
}
// Name tag artwork at its own shape: no rounded clip (its transparency is its
// shape) and never squashed. A narrower image extends only in the middle so the
// ornaments at both ends keep their proportions.
void nameTagArt(LLTexture* texture,const LLRectf& uv,const LLRect& rect,
                const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,F32 alpha,F32 aspect) {
 if(!texture || rect.getWidth()<=0 || rect.getHeight()<=0)return;
 const F32 width=F32(rect.getWidth()),height=F32(rect.getHeight());
 // How wide each end is on screen, and how much of the artwork it holds.
 constexpr F32 capShare=.3f;
 const F32 fittedHeight=aspect>0.f?llmin(height,width/aspect):height;
 const F32 natural=aspect>0.f?fittedHeight*aspect:width;
 const F32 cap=width>natural+.5f?natural*capShare:width*.5f;
 const F32 capUV=width>natural+.5f?capShare:.5f;
 gGL.getTexUnit(0)->bind(texture);
 gGL.color4f(1.f,1.f,1.f,alpha);
 gGL.begin(LLRender::TRIANGLES);
 const auto quad=[&](F32 x0,F32 x1,F32 u0,F32 u1){
  const F32 y0=F32(rect.mBottom)+(height-fittedHeight)*.5f,y1=y0+fittedHeight;
  const F32 tu0=uv.mLeft+u0*uv.getWidth(),tu1=uv.mLeft+u1*uv.getWidth();
  const auto at=[&](F32 x,F32 y,F32 u,F32 v){gGL.texCoord2f(u,v);const LLVector3 p=origin+xAxis*x+yAxis*y;gGL.vertex3fv(p.mV);};
  at(x0,y0,tu0,uv.mBottom);at(x1,y0,tu1,uv.mBottom);at(x1,y1,tu1,uv.mTop);
  at(x0,y0,tu0,uv.mBottom);at(x1,y1,tu1,uv.mTop);at(x0,y1,tu0,uv.mTop);
 };
 const F32 left=F32(rect.mLeft),right=F32(rect.mRight);
 quad(left,left+cap,0.f,capUV);
 if(right-cap>left+cap)quad(left+cap,right-cap,capUV,1.f-capUV);
 quad(right-cap,right,1.f-capUV,1.f);
 gGL.end();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.color4f(1.f,1.f,1.f,1.f);
}
}
bool AurexaShop::nameTagsEnabled() {
 return gSavedSettings.getBOOL("AurexaProfileDecorations") && gSavedSettings.getBOOL("AurexaNameTagDecorations") && !AurexaRLV::blocked("shownames");
}
bool AurexaShop::nameTagPortraitEnabled() {
 return nameTagsEnabled() && gSavedSettings.getBOOL("AurexaNameTagPortrait");
}
std::array<S32,4> AurexaShop::nameTagInsets(const LLUUID& avatar) {
 if(!nameTagsEnabled() || avatar.isNull())return AurexaChat::namePlainInsets;
 const auto tag=profileItems(avatar)["nametag"].asString();
 if(tag.empty())return AurexaChat::namePlainInsets;
 // Uploaded textures are normalized to 4:1. Never wait for the texture to
 // measure the tag or move its text when an animation frame arrives.
 if(!AeloDecorationArt::known(tag))return {16,3,16,3};
 // Native frames contain a six-pixel transparent gutter on each edge.
 // Measure the same opening and uniform ornament scale we actually draw.
 constexpr S32 w=AurexaChat::namePlateWidth,h=AurexaChat::namePlateHeight,g=AurexaChat::nameArtGutter;
 const LLRect box(-g,h+g,w+g,-g);
 const auto well=AeloDecorationArt::readingRect(tag,box);
 return {llmax(12,well.mLeft+2),llmax(3,h-well.mTop+2),
         llmax(12,w-well.mRight+2),llmax(3,well.mBottom+2)};
}
bool AurexaShop::nameTagLightSurface(const LLUUID& avatar){
 if(!nameTagsEnabled() || avatar.isNull())return false;
 const auto tag=profileItems(avatar)["nametag"].asString();
 return tag=="white_leopard_nametag" && !AeloCollectibles::find(tag);
}
bool AurexaShop::nameTagEquipped(const LLUUID& avatar) {
 if(!nameTagsEnabled() || avatar.isNull())return false;
 const auto equipped=profileItems(avatar);
 return !equipped["nametag"].asString().empty();
}
bool AurexaShop::drawNameTag(const LLUUID& avatar,const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,const LLRect& rect,F32 alpha) {
 if(!nameTagsEnabled() || avatar.isNull())return false;
 const auto equipped=profileItems(avatar);const auto tag=equipped["nametag"].asString();
 const bool native=AeloDecorationArt::known(tag);
 auto image=native?LLUIImagePtr{}:artwork(tag);
 if(native){
  LLRect outer=rect;
  outer.stretch(AurexaChat::nameArtGutter);
  if(!AeloCollectibles::find(tag)){
  const auto well=AeloDecorationArt::readingRect(tag,outer);
  // The inside scene stays within the rim of the artwork.
  AeloDecorationArt::worldInterior(tag,AeloDecorationArt::nameTagInterior(tag,outer),origin,xAxis,yAxis,alpha);
  // A soft reading wash follows the actual text well; the scene remains fully
  // visible around it and the names do not move with the animation.
  gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
  if(tag=="white_leopard_nametag")gGL.color4f(.96f,.96f,.97f,alpha*.48f);
  else gGL.color4f(.025f,.03f,.045f,alpha*.58f);
  gGL.begin(LLRender::TRIANGLES);
  for(const auto xy:std::array<std::array<S32,2>,6>{{{well.mLeft,well.mBottom},{well.mRight,well.mBottom},{well.mRight,well.mTop},
      {well.mLeft,well.mBottom},{well.mRight,well.mTop},{well.mLeft,well.mTop}}}){
   const auto p=origin+xAxis*F32(xy[0])+yAxis*F32(xy[1]);gGL.vertex3fv(p.mV);
  }gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
  }
  AeloDecorationArt::world(tag,outer,origin,xAxis,yAxis,alpha);
 }else if(image)nameTagArt(image->getImage(),image->getClipRegion(),rect,origin,xAxis,yAxis,alpha,
   image->getHeight()>0?F32(image->getWidth())/F32(image->getHeight()):0.f);
 if(nameTagPortraitEnabled()) {
  const auto content=AurexaChat::nameTagContent(F32(rect.mLeft),F32(rect.mBottom),F32(rect.getWidth()),F32(rect.getHeight()),nameTagInsets(avatar),true);
  const S32 left=ll_round(content.portrait_left),bottom=ll_round(content.portrait_bottom);
  const S32 side=content.portrait_side;
  const LLRect portrait(left,bottom+side,left+side,bottom);
  const auto borderID=equipped["border"].asString();
  const bool roundPortrait=bool(AeloCollectibles::find(borderID));
  const F32 corner=roundPortrait?.5f*F32(side):8.f;
  static PortraitObserver observer;
  LLUUID* id=LLAvatarIconIDCache::getInstance()->get(avatar);
  bool drawn=false;
  if(!id)observer.request(avatar);
  else if(id->notNull()) {
   auto* texture=LLViewerTextureManager::getFetchedTexture(*id,FTT_DEFAULT,false,LLGLTexture::BOOST_UI);
   if(texture){texture->addTextureStats(4096.f);if(texture->isFullyLoaded()){
    billboard(texture,AurexaProfileDraw::cover(texture->getFullWidth(),texture->getFullHeight(),side,side),portrait,origin,xAxis,yAxis,alpha,corner);drawn=true;
   }}
  }
  if(!drawn){auto fallback=LLUI::getUIImage("Generic_Person_Large");if(fallback)billboard(fallback->getImage(),fallback->getClipRegion(),portrait,origin,xAxis,yAxis,alpha,corner);}
  LLRect borderRect=portrait;borderRect.stretch(roundPortrait?ll_round(F32(side)*34.f/188.f):AurexaChat::namePortraitBorder+6);
  if(AeloDecorationArt::known(borderID))AeloDecorationArt::world(borderID,borderRect,origin,xAxis,yAxis,alpha);
  else if(auto border=artwork(borderID)){borderRect=portrait;borderRect.stretch(AurexaChat::namePortraitBorder);billboard(border->getImage(),border->getClipRegion(),borderRect,origin,xAxis,yAxis,alpha,8.f);}
 }
 return native||image.notNull();
}

LLUIImagePtr AeloProfileSkin::picture(const std::string& card,F32 pixels){return profileArtwork(card,pixels);}
LLPointer<LLImageRaw> AeloProfileSkin::uploaded(const std::string& card){
 static std::map<std::string,F64> asked;
 const auto image=profileArtwork(card,65536.f);
 if(!image)return {};
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(asked.size()>256)asked.clear();
 const F64 since=asked.emplace(card,now).first->second;
 auto* texture=dynamic_cast<LLViewerFetchedTexture*>(static_cast<LLTexture*>(image->getImage()));
 // A picture that does not hand over its dots gets the quiet colours.
 if(!texture || now-since>6.)return new LLImageRaw(U16(2),U16(2),S8(3));
 S32 level=0;
 for(S32 side=llmax(texture->getFullWidth(),texture->getFullHeight());side>512 && level<5;side/=2)++level;
 texture->forceToSaveRawImage(level,2.f);texture->addTextureStats(262144.f);
 auto* saved=texture->getSavedRawImage();
 if(!saved || saved->isBufferInvalid() || saved->getComponents()<3)return {};
 // Only its first frame: the others lie beside it on the same sheet.
 const LLImageDataSharedLock lock(saved);
 const auto uv=image->getClipRegion();const S32 wide=saved->getWidth(),high=saved->getHeight(),parts=saved->getComponents();
 const S32 l=llclamp(S32(uv.mLeft*wide),0,wide-1),r=llclamp(S32(uv.mRight*wide),l+1,wide);
 const S32 b=llclamp(S32(uv.mBottom*high),0,high-1),t=llclamp(S32(uv.mTop*high),b+1,high);
 LLPointer<LLImageRaw> dots=new LLImageRaw(U16(64),U16(64),S8(parts));
 if(dots->isBufferInvalid())return {};
 for(S32 y=0;y<64;++y)for(S32 x=0;x<64;++x){
  const U8* from=saved->getData()+(size_t(b+(t-b)*y/64)*size_t(wide)+size_t(l+(r-l)*x/64))*size_t(parts);
  std::copy(from,from+parts,dots->getData()+(size_t(y)*64+size_t(x))*size_t(parts));
 }
 return dots;
}
bool AeloProfileSkin::nameTag(const LLUUID& avatar,const LLRect& rect,F32 alpha){
 if(!AurexaShop::nameTagsEnabled() || avatar.isNull())return false;
 const auto tag=profileItems(avatar)["nametag"].asString();
 if(AeloDecorationArt::known(tag)){
  LLRect outer=rect;outer.stretch(AurexaChat::nameArtGutter);
  if(!AeloCollectibles::find(tag))AeloDecorationArt::interior(tag,AeloDecorationArt::nameTagInterior(tag,outer),alpha,
   tag=="white_leopard_nametag"?LLColor4(.96f,.96f,.97f,alpha*.48f):LLColor4(.025f,.03f,.045f,alpha*.58f));
  return AeloDecorationArt::draw(tag,outer,alpha);
 }
 const auto image=artwork(tag);
 if(!readyArtwork(image))return false;
 nameTagArt(image->getImage(),image->getClipRegion(),rect,LLVector3::zero,LLVector3::x_axis,LLVector3::y_axis,alpha,
  F32(image->getWidth())/F32(image->getHeight()));
 return true;
}

namespace {void shopText(LLTextBox* view,const std::string& text){if(view->getText()!=text)view->setText(text);}}
void LLFloaterAurexaShop::status(const std::string& text){
 shopText(getChild<LLTextBox>("status"),text);shopText(getChild<LLTextBox>("marketplace_status"),text);mActionsDirty=true;
}
namespace {
std::string storageKey() { return AurexaShopAPI::filed(endpoint())+"/"+gAgentID.asString(); }
LLSD stored(){LLSD data;try{if(gSecAPIHandler)data=gSecAPIHandler->getProtectedData("aurexa_shop",storageKey());}catch(const LLProtectedDataException&) {}if(gSavedSettings.getBOOL("AurexaShopWebEnabled"))data["token"]=AurexaShopAccount::token();return data;}
void storeField(const std::string& name,const LLSD& value){
 if(name=="token"&&gSavedSettings.getBOOL("AurexaShopWebEnabled")){if(value.asString().empty())AurexaShopAccount::disconnect();else AurexaShopAccount::adopt(value.asString());return;}
 try{if(gSecAPIHandler){auto data=gSecAPIHandler->getProtectedData("aurexa_shop",storageKey());if(gSavedSettings.getBOOL("AurexaShopWebEnabled"))data.erase("token");data[name]=value;gSecAPIHandler->setProtectedData("aurexa_shop",storageKey(),data);gSecAPIHandler->syncProtectedMap();}}catch(const LLProtectedDataException&) {}
}
}
namespace {
std::set<std::string> studioThemes;
LLUUID studioAgent;
std::string studioEndpoint,studioStatus="Connecting your purchases...";
F64 studioNext=0.;
bool studioBusy=false,studioSeen=false;
U64 studioGeneration=0;
void resetStudioIdentity() {
 if(studioAgent==gAgentID && studioEndpoint==endpoint())return;
 studioAgent=gAgentID;studioEndpoint=endpoint();studioThemes.clear();studioNext=0.;studioBusy=false;studioSeen=false;++studioGeneration;
 studioStatus="Connecting your purchases...";
}
}
void AurexaShop::acceptThemeAccount(const LLSD& account) {
 resetStudioIdentity();
 if(LLUUID(account["avatar"].asString())!=gAgentID || !account["owned"].isArray())return;
 acceptLocalInk(account);
 std::set<std::string> next;
 for(const auto& item:llsd::inArray(account["owned"])) {
  const auto id=item.asString(),style=collection(id);
  if(const auto* native=AeloNativePremium::purchasedAs(id))next.insert(native->id);
  if(!style.empty() && id==style+"_theme")next.insert(style);
 }
 bool unlocked=false;for(const auto& style:next)if(!studioThemes.count(style))unlocked=true;
 studioThemes=next;studioStatus=next.empty()?"No paid themes owned yet. Browse the Decoration Shop.":"Your purchased themes. Choose a card to apply.";
 if(studioSeen && unlocked)LLNotificationsUtil::add("AurexaThemesUnlocked",LLSD(),LLSD(),
  [](const LLSD& n,const LLSD& answer){if(LLNotificationsUtil::getSelectedOption(n,answer)==0)LLFloaterReg::showInstance("aurexa_theme",LLSD("owned"));return false;});
 studioSeen=true;studioNext=LLFrameTimer::getElapsedSeconds()+30.;
}
bool AurexaShop::ownsTheme(const std::string& style) {
 resetStudioIdentity();
 // The server grants a single product. Its second finish is a local choice.
 if(const auto* native=AeloNativePremium::find(style)){
  if(!AurexaTheme::trustedShop(studioEndpoint))return false;
  // A stale Studio cache must not unlock a native theme after a credential change.
  if(gSavedSettings.getBOOL("AurexaShopWebEnabled") &&
     (!AurexaShopAccount::linked() || !AurexaShopAccount::owns(native->purchase)))return false;
 }
 return studioThemes.count(style=="isoline_dark" ? "isoline" : style)!=0;
}
std::string AurexaShop::themeStatus() {resetStudioIdentity();return studioStatus;}
void AurexaShop::syncThemes() {
 if(gSavedSettings.getBOOL("AurexaShopWebEnabled")){resetStudioIdentity();if(LLFrameTimer::getElapsedSeconds()<studioNext)return;studioNext=LLFrameTimer::getElapsedSeconds()+30.;const auto value=AurexaShopAccount::account();if(AurexaShopAPI::validAccount(value,gAgentID.asString()))acceptThemeAccount(value);else {studioThemes.clear();studioStatus="Connect your shop account to restore purchases.";}return;}
 resetStudioIdentity();
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(studioBusy || now<studioNext || gAgentID.isNull() || endpoint().empty())return;
 studioNext=now+30.;const std::string token=stored()["token"].asString();
 if(token.empty()){studioStatus="Connect your shop account to restore purchased themes.";return;}
 studioBusy=true;const auto agent=gAgentID;const auto base=endpoint();const U64 generation=studioGeneration;
 fetch(base,"/me",token,LLSD(),[agent,base,generation](LLSD data){
  if(agent!=gAgentID || base!=endpoint() || generation!=studioGeneration)return;
  studioBusy=false;
  if(data.has("error")) {
   if(data["http_status"].asInteger()==401){studioThemes.clear();studioStatus="Reconnect your shop account to restore purchases.";}
   else studioStatus="Shop temporarily unavailable. Retry shortly.";
   return;
  }
  if(LLUUID(data["avatar"].asString())!=agent || !data["owned"].isArray()){studioThemes.clear();studioStatus="Could not verify purchases. Reconnect in the shop.";return;}
  AurexaShop::acceptThemeAccount(data);
 });
}
void AurexaShop::applyTheme(const std::string& style) {
 resetStudioIdentity();
 if(studioBusy || !ownsTheme(style))return;
 AurexaTheme::endPaidTrial();
 if(AeloNativePremium::localSelection(style)){
  AeloHudPack::select("");
  if(AeloNativePremium::isIsoline(style))gSavedPerAccountSettings.setBOOL("AeloIsolineDark",style=="isoline_dark");
  gSavedPerAccountSettings.setString("AeloNativeThemeSelection",style);
  gSavedPerAccountSettings.setBOOL("AeloNativeThemeMigrated",true);
  gSavedPerAccountSettings.setBOOL("AurexaUsePremiumTheme",true);
  gSavedSettings.setString("AurexaActivePremiumTheme",style);
  AurexaTheme::apply();studioStatus="Theme applied.";nextExperience=0.;return;
 }
 const auto token=stored()["token"].asString();if(token.empty()){studioStatus="Reconnect in the shop to apply this theme.";return;}
 studioBusy=true;studioStatus="Applying theme...";
 const auto agent=gAgentID;const auto base=endpoint();const U64 generation=studioGeneration;
 LLSD data;data["kind"]="theme";data["item"]=style+"_theme";
 fetch(base,"/equip",token,data,[agent,base,generation,style](LLSD result){
  if(agent!=gAgentID || base!=endpoint() || generation!=studioGeneration)return;
  studioBusy=false;
  if(result.has("error")){studioStatus=result["error"].asString();studioNext=0.;return;}
  if(LLUUID(result["avatar"].asString())!=agent || result["equipped"]["theme"].asString()!=style+"_theme") {studioStatus="Theme response could not be verified.";return;}
  if(AeloHudPack::canRemove())AeloHudPack::select("");
  gSavedPerAccountSettings.setBOOL("AurexaUsePremiumTheme",true);
  gSavedPerAccountSettings.setString("AeloNativeThemeSelection","");
  gSavedPerAccountSettings.setBOOL("AeloNativeThemeMigrated",true);
  gSavedSettings.setString("AurexaActivePremiumTheme",style);AurexaTheme::apply();
  auto& cache=profiles[base+"/profiles/"+agent.asString()];cache.equipped=result["equipped"];cache.expires=LLFrameTimer::getElapsedSeconds()+60.;cache.pending=false;cache.serial=++profileSerial;
  nextExperience=0.;studioNext=0.;studioStatus="Theme applied.";
 });
}
namespace {
bool openHudPack(const std::string& id,const LLSD& verifiedAccount = LLSD())
{
 if(auto* studio=LLFloaterReg::showTypedInstance<LLFloaterAurexaTheme>("aurexa_theme")){
  if(const auto* native=AeloNativePremium::purchasedAs(id)){
   AurexaShop::acceptThemeAccount(verifiedAccount.isMap()?verifiedAccount:AurexaShopAccount::account());
   studio->openShopTheme(id);
   if(AurexaShop::ownsTheme(native->id)){
    const bool dark=id=="isoline_theme" && gSavedPerAccountSettings.getBOOL("AeloIsolineDark");
    AurexaShop::applyTheme(dark?"isoline_dark":native->id);
   }
   return true;
  }
  studio->openShopTheme(id);
  return true;
 }
 return false;
}
class AurexaShopLinkHandler final : public LLCommandHandler {
public:
 AurexaShopLinkHandler():LLCommandHandler("aurexa_shop",UNTRUSTED_THROTTLE){}
 bool canHandleUntrusted(const LLSD& tokens,const LLSD&,LLMediaCtrl* web,const std::string& nav) override {
  if(nav==NAV_TYPE_CLICKED)return true;
  if(AeloAccountLinkPolicy::externalCart(tokens[0].asString(),nav,web!=nullptr,int(tokens.size()),gAgentID.notNull()))return true;
  if(tokens.size()!=3)return false;
  const LLUUID target(tokens[1].asString());
  return AeloAccountLinkPolicy::externalAction(tokens[0].asString(),nav,web!=nullptr,3,
      gAgentID.notNull(),target==gAgentID,target.notNull(),tokens[2].asString());
 }
 bool handle(const LLSD& tokens,const LLSD&,const std::string&,LLMediaCtrl*) override {
  if(gAgentID.isNull() || tokens.size()<1)return false;
  const auto action=tokens[0].asString();
  if(action=="proof"&&tokens.size()==3){AurexaShopAccount::sendProof(tokens[1].asString(),tokens[2].asString());return true;}
  if(action=="upload"&&tokens.size()==2&&LLUUID(tokens[1].asString()).notNull()){AurexaShopUpload::open(tokens[1].asString());return true;}
  if(action=="hud_pack"&&tokens.size()==2){
   const auto id=tokens[1].asString();
   if(!id.starts_with("hudpack_")||id.size()<=8||id.size()>56||id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=std::string::npos)return false;
   return openHudPack(id);
  }
  if((action=="account"||action=="create")&&tokens.size()==1){AurexaShopAccount::connect(action=="create");return true;}
  if(action!="connect"){
   const bool simple=action=="open" || action=="cart" || action=="native" || action=="logout" || action=="fund";
   if((simple && tokens.size()!=1) || (!simple && (tokens.size()!=2 || (action!="buy" && action!="equip"))))return false;
   const std::string item=simple?"":tokens[1].asString();
   if(!simple && (item.empty() || item.size()>100 || item.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=std::string::npos))return false;
   auto* shop=LLFloaterReg::showTypedInstance<LLFloaterAurexaShop>("aurexa_shop");
   if(shop)shop->marketplaceAction(action,item);
   return shop!=nullptr;
  }
  if(tokens.size()!=3)return false;
  if(LLUUID(tokens[1].asString())!=gAgentID)return false;
  const auto code=tokens[2].asString();
  if(code.size()<20 || code.size()>128 || code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_")!=std::string::npos)return false;
  auto* shop=LLFloaterReg::showTypedInstance<LLFloaterAurexaShop>("aurexa_shop");
  if(shop)shop->connectCode(code);
  return shop!=nullptr;
 }
} shopLinkHandler;
}
LLSD LLFloaterAurexaShop::selected() const {
 return mSelection;
}
bool LLFloaterAurexaShop::owns(const std::string& id) const {
 return mOwnedIDs.count(id)!=0;
}
void LLFloaterAurexaShop::rebuildCatalog(){
 mCatalogCache.clear();mItemsByID.clear();mOwnedIDs.clear();mFiltered.clear();
 const LLSD& account=mAccount;const LLSD& catalog=mCatalog;
 for(const auto& id:llsd::inArray(account["owned"]))mOwnedIDs.insert(id.asString());
 auto append=[this](const LLSD& items){for(const auto& item:llsd::inArray(items)){
  CatalogEntry entry;entry.id=item["id"].asString();if(!known(entry.id)||!mItemsByID.emplace(entry.id,item).second)continue;
  entry.item=item;entry.name=item["name"].asString();entry.kind=item["kind"].asString();entry.theme=item["theme"].asString();entry.price=item["price"].asInteger();
  entry.search=entry.name+" "+item["collection"].asString()+" "+entry.theme;
  if(entry.kind=="theme" || entry.kind=="hud_pack")entry.search+=" "+item["theme_tier"].asString();
  LLStringUtil::toLower(entry.search);mCatalogCache.push_back(std::move(entry));
 }};
 append(catalog["items"]);append(account["owned_items"]);append(account["personal_items"]);
 for(auto& slot:mSlots){slot.source=nullptr;slot.image=nullptr;slot.discard=-99;if(slot.icon)slot.icon->setImage(LLUIImagePtr());}
 mActionsDirty=true;mNextPreview=0.;
}
void LLFloaterAurexaShop::connectCode(const std::string& code) {
 mPendingCode=code;
 status("Connecting your avatar securely...");
}
void LLFloaterAurexaShop::showNativeShop() {
 mShowMarketplace=false;mNativeRequested=true;getChild<LLCheckBoxCtrl>("shop_low_power")->setVisible(true);
 getChild<LLUICtrl>("legacy_shop")->setVisible(true);
 getChild<LLPanel>("marketplace_page")->setVisible(false);
 getChild<LLPanel>("shop_loading")->setVisible(false);
 getChild<LLButton>("open_marketplace")->setVisible(mMarketplaceAvailable);
 getChild<LLMediaCtrl>("marketplace_browser")->setFrequentUpdates(false);mNextPreview=0.;
}
void AurexaShop::registerStoreItems(const LLSD& items){registerArt(items);}
LLUIImagePtr AurexaShop::signatureCover(const std::string& theme, LLRectf& region)
{
 if(!AeloNativePremium::isSignature(theme) || AeloAppearance::tokens.reduceMotion ||
    !gSavedSettings.getBOOL("AurexaPremiumMotion") || gSavedSettings.getBOOL("AurexaReducedMotion")) return {};
 // An open cover takes 8 MB and there are twenty of them, so only the ones being looked at
 // stay in memory. The caller shows the still picture until this one is ready.
 struct Cover {LLUIImagePtr image;F64 seen=0.;};
 static auto& covers=*new std::map<std::string,Cover>;
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(covers.empty())doPeriodically([]{
  std::erase_if(covers,[](const auto& cover){return LLFrameTimer::getElapsedSeconds()-cover.second.seen>20.;});
  return covers.empty();},10.f);
 auto& cover=covers[theme=="isoline_dark"?"isoline":theme];
 if(!cover.image){
  const std::string stem="aurexa/signature/"+(theme=="isoline_dark"?"isoline":theme)+"-gallery-motion";
  // The cover may still have to download; its list says which kind it is.
  const bool photo=!gDirUtilp->findSkinnedFilename("textures",stem+".jpg").empty()||!AeloArtDownloads::destination(stem+".jpg").empty();
  const std::string file=stem+(photo?".jpg":".png");
  auto* opened=LLViewerTextureManager::getFetchedTextureFromFile(file,FTT_LOCAL_FILE,false,LLGLTexture::BOOST_UI);
  if(!opened)return {};
  opened->setAddressMode(LLTexUnit::TAM_CLAMP);opened->setFilteringOption(LLTexUnit::TFO_BILINEAR);
  if(opened->getGLTexture())opened->getGLTexture()->setAllowCompression(false);
  cover.image=new LLUIImage(file,LLPointer<LLTexture>(opened));
 }
 cover.seen=now;
 const auto sheet=cover.image;
 auto* texture=dynamic_cast<LLViewerFetchedTexture*>(sheet->getImage().get());
 if(!texture)return {};
 texture->addTextureStats(2097152.f);
 if(texture->isMissingAsset() || texture->getDiscardLevel()<0 || !texture->hasGLTexture() ||
    texture==LLViewerFetchedTexture::sDefaultImagep.get())return {};
 // Return the UVs separately so the gallery and shop can display the
 // same resource without changing the shared LLUIImage's clip region.
 const auto uv=AurexaShopPerf::signatureCell(now,AurexaShopPerf::signatureLoop(theme));
 region=LLRectf(uv.left,uv.top,uv.right,uv.bottom);
 return sheet;
}
LLUIImagePtr AurexaShop::storeItemPreview(const std::string& id,bool animate){
 const auto found=artEndpoint==endpoint()?shopThumbnails.find(id):shopThumbnails.end();
 if(found==shopThumbnails.end())return artwork(id,animate);
 // The built-in thumbnail shows until the shop's current one has loaded.
 struct Shown {LLUIImagePtr image;int frame=-1;};
 static std::map<std::string,Shown> shown;
 const std::string url=endpoint()+found->second.path;
 if(themePoster(id)){
  const auto& preview=found->second;
  if(!animate||preview.frames<=1||AeloAppearance::tokens.reduceMotion||!gSavedSettings.getBOOL("AurexaPremiumMotion")||
     gSavedSettings.getBOOL("AurexaReducedMotion"))return artwork(id,false);
  // The 4:3 sheet is padded on the shop worker before upload. Keep its
  // original loop time even though the viewer samples only sixteen poses.
  auto sheet=AeloHudPack::thumbnail(url);
  if(!sheet||!sheet->getImage())return artwork(id,false);
  const S32 w=sheet->getImage()->getWidth(0),h=sheet->getImage()->getHeight(0);
  if(w<4*AurexaShopPerf::tileWidth||h<4*AurexaShopPerf::tileHeight)return artwork(id,false);
  const int cell=AurexaShopPerf::frame(LLFrameTimer::getElapsedSeconds(),preview.frames,
                                        preview.frames/preview.seconds,true,false);
  const auto uv=AurexaShopPerf::sheetCell(cell,w,h);
  const LLRectf region(uv.left,uv.top,uv.right,uv.bottom);
  if(sheet->getClipRegion()!=region)sheet->setClipRegion(region);
  return sheet;
 }
 if(!shown.count(url)){
  if(shown.size()>=128)shown.clear();
  auto* texture=LLViewerTextureManager::getFetchedTextureFromUrl(url,FTT_DEFAULT,false,LLGLTexture::BOOST_UI);
  if(!texture)return artwork(id,animate);
  texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
  texture->setAddressMode(LLTexUnit::TAM_CLAMP);
  shown[url].image=new LLUIImage(url,LLPointer<LLTexture>(texture));
 }
 auto& entry=shown[url];
 auto* fetched=dynamic_cast<LLViewerFetchedTexture*>(static_cast<LLTexture*>(entry.image->getImage()));
 if(!fetched)return artwork(id,animate);
 fetched->addTextureStats(589824.f);
 if(fetched->isMissingAsset()||fetched->getDiscardLevel()<0||!fetched->hasGLTexture())return artwork(id,animate);
 const int frames=found->second.frames;
 const int frame=frames>1?AurexaShopPerf::frame(LLFrameTimer::getElapsedSeconds(),frames,8.,animate,gSavedSettings.getBOOL("AurexaReducedMotion")):0;
 if(frames>1&&entry.frame!=frame){
  entry.frame=frame;
  // A 4 x 4 grid; sample inside each tile so filtering never blends the next frame.
  const F32 x=F32(frame%4)*.25f,y=1.f-F32(frame/4)*.25f,d=.5f/768.f;
  entry.image->setClipRegion(LLRectf(x+d,y-d,x+.25f-d,y-.25f+d));
 }
 return entry.image;
}
void LLFloaterAurexaShop::showMarketplace(const std::string& page) {
 if(RPStoreBuilder::enabled() && (page=="stores" || page.rfind("store/",0)==0)){RPStoreBuilder::open(page=="stores"?"":page.substr(6));return;}
 const bool linking=page=="connect"||page=="create";const auto previousPage=mMarketplacePage;const auto base=endpoint();
 if(base.empty()){status("The shop address is invalid. Check Shop URL in Preferences.");return;}
 mMarketplacePage=linking?"account":page;mNativeRequested=false;mMarketplaceAvailable=true;mShowMarketplace=true;
 getChild<LLUICtrl>("legacy_shop")->setVisible(false);getChild<LLPanel>("marketplace_page")->setVisible(true);getChild<LLPanel>("shop_loading")->setVisible(false);getChild<LLButton>("open_marketplace")->setVisible(false);getChild<LLCheckBoxCtrl>("shop_low_power")->setVisible(false);
 auto* browser=getChild<LLMediaCtrl>("marketplace_browser");browser->setTrustedContent(false);browser->setFrequentUpdates(true);
 const std::string identity=base+"/"+gAgentID.asString()+(linking?"/link/"+page:"");
 const bool alive=browser->getMediaPlugin()!=nullptr||AurexaShopPerf::fresh(LLFrameTimer::getElapsedSeconds(),mBrowserAt,15.);
 if(mBrowserIdentity!=identity||!alive||page=="logout"||linking||(page!="discover"&&page!=previousPage)){
  mBrowserIdentity=identity;mBrowserAt=LLFrameTimer::getElapsedSeconds();
  const std::string address=linking?base+"/link?viewer=1&avatar="+gAgentID.asString()+"&mode="+(page=="create"?"create":"link")+"&start=1":base+"/shop?viewer=1&avatar="+gAgentID.asString()+(RPStoreBuilder::enabled()?"&store_builder=1":"")+"#"+page;
  browser->navigateTo(address);mNeedMarketplaceLogin=!linking&&!mToken.empty();
 }
}
void LLFloaterAurexaShop::marketplaceAction(const std::string& action,const std::string& item) {
 if(action=="equip"&&item.rfind("storetheme_",0)==0){RPStoreBuilder::edit();return;}
 if(action=="connect_account"||action=="create_account"){showMarketplace(action=="create_account"?"create":"connect");return;}
 if(action=="account_home"){showMarketplace("account");return;}
 // The page puts its cart away again by itself, so asking twice has to load it twice.
 if(action=="cart"||action=="gifts"){mMarketplacePage.clear();showMarketplace(action=="cart"?"cart":"collection");return;}
 if(gSavedSettings.getBOOL("AurexaShopWebEnabled")&&action=="buy"){AurexaShopAccount::buy(item);return;}
 if(action=="native"){showNativeShop();return;}
 if(action=="logout"){
  ++mSessionGeneration;mBusy=false;mPayDialog=false;mToken.clear();mAccount=LLSD();mPendingCode.clear();
  mPendingPurchase.clear();mPendingEquip.clear();mPendingFunding=false;mRefreshAction=false;mNeedMarketplaceLogin=false;
  storeField("token",LLSD());rebuildCatalog();showMarketplace("logout");mNeedMarketplaceLogin=false;refreshList();return;
 }
 if(action=="fund"&&gSavedSettings.getBOOL("AurexaShopWebEnabled")){status("Uploads use direct grid and listing fees. Prepaid credits are no longer required.");return;}
 if(action=="fund")mPendingFunding=true;
 else if(action=="buy"){mPendingPurchase=item;mRefreshAction=true;}
 else if(action=="equip"){mPendingEquip=item;mRefreshAction=true;}
 else if(action=="open")showMarketplace();
}
namespace {
class AurexaShopMessagePreview final:public LLPanel {
public:
 std::string style;F64 birth=-100.;
 AurexaShopMessagePreview():LLPanel(LLPanel::Params()){setMouseOpaque(false);}
 void draw() override {
  const F32 age=F32(LLFrameTimer::getElapsedSeconds()-birth);
  if(style=="white_leopard" && age<8.f){
   LLRect body=getLocalRect();body.stretch(-7);const F32 alpha=getDrawContext().mAlpha;
   AeloDecorationArt::interior(style+"_chat",body,alpha,LLColor4(.97f,.97f,.98f,.68f*alpha));
   AeloDecorationArt::draw(style+"_chat",getLocalRect(),alpha);return;
  }
  if(!style.empty() && age<8.f && AeloDecorationArt::known(style+"_chat")){
   gl_rect_2d(AeloDecorationArt::readingRect(style+"_chat",getLocalRect()),AurexaPremium::surface(style,true)%getDrawContext().mAlpha,true);
   AeloDecorationArt::draw(style+"_chat",getLocalRect(),getDrawContext().mAlpha);return;
  }
  if(!style.empty() && age<8.f)AurexaPremium::bubble(style,getLocalRect(),age,true,!gSavedSettings.getBOOL("AurexaReducedMotion"),gSavedSettings.getF32("AurexaChatEffectIntensity"),getDrawContext().mAlpha);
 }
};
}
bool LLFloaterAurexaShop::postBuild() {
 for(int i=0;i<8;++i){const auto n=std::to_string(i);auto& slot=mSlots[i];
  slot.card=getChild<LLPanel>("card_"+n);slot.area=getChild<LLPanel>("aurexa_art_preview_"+n);slot.icon=getChild<LLIconCtrl>("art_"+n);slot.portrait=getChild<LLIconCtrl>("portrait_"+n);
  slot.sample=getChild<LLPanel>("sample_"+n);slot.surface=getChild<LLPanel>("sample_surface_"+n);slot.status=getChild<LLTextBox>("preview_status_"+n);slot.name=getChild<LLTextBox>("name_"+n);slot.price=getChild<LLTextBox>("price_"+n);slot.choose=getChild<LLButton>("choose_"+n);
 }
 getChild<LLCheckBoxCtrl>("shop_low_power")->setCommitCallback([this](LLUICtrl*,const LLSD&){mNextPreview=0.;});
 getChild<LLButton>("web_external")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(!endpoint().empty())LLWeb::loadURLExternal(endpoint()+"/shop?viewer=1&avatar="+gAgentID.asString()+"#"+mMarketplacePage);});
 getChild<LLButton>("web_retry")->setClickedCallback([this](LLUICtrl*,const LLSD&){mBrowserIdentity.clear();showMarketplace(mMarketplacePage);});
 getChild<LLButton>("web_native")->setClickedCallback([this](LLUICtrl*,const LLSD&){showNativeShop();});
 getChild<LLButton>("web_connect")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaShopAccount::connect();});
 getChild<LLButton>("open_marketplace")->setClickedCallback([this](LLUICtrl*,const LLSD&){showMarketplace("studio");});
 for(const std::string tab:{"featured","browse","owned","favorites"})
  getChild<LLButton>(tab)->setClickedCallback([this,tab](LLUICtrl*,const LLSD&){mTab=tab;mPage=0;refreshList();});
 getChild<LLLineEditor>("search")->setKeystrokeCallback([this](LLLineEditor*,void*){mPage=0;mSearchAt=LLFrameTimer::getElapsedSeconds()+AurexaShopPerf::searchDelay;},nullptr);
 getChild<LLComboBox>("sort")->setCommitCallback([this](LLUICtrl*,const LLSD&){mPage=0;refreshList();});
 for(int i=0;i<8;++i) {
  getChild<LLButton>("choose_"+std::to_string(i))->setClickedCallback([this,i](LLUICtrl*,const LLSD&){
   if(i>=int(mVisible.size()))return;
   mSelected=mVisible[i]["id"].asString();refreshSelection();
  });
 }
 getChild<LLButton>("previous")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(mPage>0)--mPage;refreshList(false);});
 getChild<LLButton>("next")->setClickedCallback([this](LLUICtrl*,const LLSD&){++mPage;refreshList(false);});
 getChild<LLButton>("favorite")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  if(mSelected.empty())return;
  if(mFavorites.count(mSelected))mFavorites.erase(mSelected);else mFavorites.insert(mSelected);
  LLSD list=LLSD::emptyArray();for(const auto& id:mFavorites)list.append(id);storeField("favorites",list);if(mTab=="favorites")refreshList();else refreshSelection();
 });
 getChild<LLButton>("visit")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaShopAccount::connect();});
 getChild<LLLineEditor>("creator_filter")->setKeystrokeCallback([this](LLLineEditor*,void*){mPage=0;mSearchAt=LLFrameTimer::getElapsedSeconds()+AurexaShopPerf::searchDelay;},nullptr);
 for(const char* field:{"minimum_price","maximum_price"})getChild<LLSpinCtrl>(field)->setCommitCallback([this](LLUICtrl*,const LLSD&){mPage=0;refreshList();});
 getChild<LLButton>("receipts")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_shop_receipt");});
 getChild<LLButton>("details")->setClickedCallback([this](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_shop_detail",selected());});
 getChild<LLButton>("buy")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  if(mBusy || mPayDialog || owns(mSelected) || mPaymentSent.count(mSelected))return;
  const auto item=selected();if(item.isUndefined())return;
  LLSD data;data["item"]=item["id"];request("/checkout",data);
 });
 auto* sample=new AurexaShopMessagePreview;sample->setName("aurexa_message_preview_surface");sample->setRect(LLRect(232,238,824,210));getChild<LLPanel>("legacy_content")->addChildInBack(sample);
 getChild<LLButton>("preview_message")->setClickedCallback([this,sample](LLUICtrl*,const LLSD&){
  const auto item=selected();if(item["kind"].asString()!="chat" && item["kind"].asString()!="text_effect")return;
  mPreviewStyle=collection(item["id"].asString());mPreviewBirth=LLFrameTimer::getElapsedSeconds();
  sample->style=item["kind"].asString()=="text_effect"?activeChat:mPreviewStyle;sample->birth=mPreviewBirth;
  status("Preview only. Text effects and chat packs equip separately; no purchase is made.");
 });
 getChild<LLButton>("gift")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  if(mBusy || mPayDialog)return;
  const auto item=selected();if(item.isUndefined())return;
  const std::string id=item["id"].asString();
  const LLUUID recipient(getChild<LLLineEditor>("gift_recipient")->getText());
  if(recipient.isNull() || recipient==gAgentID){status("Enter another avatar's valid UUID from their profile.");return;}
  bool direct=false;for(const auto& owned:llsd::inArray(mAccount["purchased"]))if(owned.asString()==id)direct=true;
  if(!direct){status("Buy this item first. Bundle components cannot be gifted separately; send the whole bundle.");return;}
  LLSD args;args["ITEM"]=item["name"];args["RECIPIENT"]=recipient.asString();
  const auto handle=getHandle();const auto base=endpoint();const LLUUID agent=gAgentID;const U64 generation=mSessionGeneration;
  mPayDialog=true;
  LLNotificationsUtil::add("AurexaShopConfirmGift",args,LLSD(),[handle,base,agent,id,recipient,generation](const LLSD& notification,const LLSD& response){
   auto* self=dynamic_cast<LLFloaterAurexaShop*>(handle.get());if(!self)return false;
   if(generation!=self->mSessionGeneration)return false;
   self->mPayDialog=false;
   if(LLNotificationsUtil::getSelectedOption(notification,response)!=0)return false;
   if(self->mBusy || base!=endpoint() || agent!=gAgentID)return false;
   LLUUID requestID;requestID.generate();LLSD data;data["item"]=id;data["recipient"]=recipient.asString();data["request_id"]=requestID.asString();
   self->request("/gifts",data);return false;
  });
 });
 getChild<LLComboBox>("slot")->setCommitCallback([this](LLUICtrl*,const LLSD&){mPage=0;refreshList();});
 getChild<LLComboBox>("collection")->setCommitCallback([this](LLUICtrl*,const LLSD&){mPage=0;refreshList();});
 getChild<LLButton>("refresh")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(!mBusy)request("/catalog");});
 getChild<LLButton>("equip")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  const auto item=selected();if(item.isUndefined() || mBusy)return;
  if(item["kind"].asString()=="sticker"){AurexaStickers::open(item["id"].asString());return;}
  if(item["kind"].asString()=="hud_pack" || AeloNativePremium::signaturePurchase(item["id"].asString())){openHudPack(item["id"].asString(),mAccount);return;}
  if(item["kind"].asString()=="store_theme"){RPStoreBuilder::edit();return;}
  LLSD data;data["item"]=item["id"];data["kind"]=item["kind"];request("/equip",data);
 });
 for(const std::string kind:{"banner","border","card","frame","nametag","font_effect","chat","theme","text_effect"})getChild<LLButton>("remove_"+kind)->setClickedCallback([this,kind](LLUICtrl*,const LLSD&){if(mBusy)return;LLSD data;data["kind"]=kind;data["item"]="";request("/equip",data);});
 refreshList();
 return true;
}
void LLFloaterAurexaShop::onOpen(const LLSD& key) {
 if(mAgent!=gAgentID || mEndpoint!=endpoint()) {
  ++mSessionGeneration;mBusy=false;mMarketplaceAvailable=false;mShowMarketplace=false;mNativeRequested=false;
  mPendingPurchase.clear();mPendingEquip.clear();mPendingFunding=false;mRefreshAction=false;mFundingMarker.clear();
  mAgent=gAgentID;mEndpoint=endpoint();mGiftStatus.clear();mPaymentSent.clear();mPayDialog=false;mToken.clear();mAccount=LLSD();mPendingCode.clear();mFavorites.clear();
  mCatalog=LLSD();mCatalogAt=-100.;mSelected.clear();mSelection=LLSD();mBrowserIdentity.clear();mBrowserAt=-100.;mMarketplacePage="discover";getChild<LLMediaCtrl>("marketplace_browser")->unloadMediaSource();
  const auto saved=stored();mToken=saved["token"].asString();
  for(const auto& id:llsd::inArray(saved["favorites"]))mFavorites.insert(id.asString());
  rebuildCatalog();refreshList();
 }
 LLFloater::onOpen(key);
 getChild<LLMediaCtrl>("marketplace_browser")->setFrequentUpdates(mShowMarketplace);
 if(key.asString()=="signature"){
  if(gSavedSettings.getBOOL("AurexaShopWebEnabled")&&!mNativeRequested)showMarketplace("discover/signature");
  else{
   showNativeShop();mTab="browse";mPage=0;
   getChild<LLComboBox>("slot")->setValue(LLSD("signature"));
   getChild<LLComboBox>("collection")->setValue(LLSD("all"));
   getChild<LLSpinCtrl>("minimum_price")->setValue(LLSD(0));
   getChild<LLSpinCtrl>("maximum_price")->setValue(LLSD(100000));
   getChild<LLLineEditor>("search")->setText(LLStringExplicit(""));
   getChild<LLLineEditor>("creator_filter")->setText(LLStringExplicit(""));
   refreshList();
  }
 }
 else if(gSavedSettings.getBOOL("AurexaShopWebEnabled")&&!mNativeRequested&&!mShowMarketplace)showMarketplace(mMarketplacePage);
 else if(!gSavedSettings.getBOOL("AurexaShopWebEnabled")&&!mShowMarketplace)showNativeShop();
 if(gFloaterView)gFloaterView->adjustToFitScreen(this,false);
 if(!mBusy&&(!mCatalog["items"].isArray()||!AurexaShopPerf::fresh(LLFrameTimer::getElapsedSeconds(),mCatalogAt)))request("/catalog");
}
void LLFloaterAurexaShop::onClose(bool quitting){getChild<LLMediaCtrl>("marketplace_browser")->setFrequentUpdates(false);LLFloater::onClose(quitting);}
void LLFloaterAurexaShop::request(const std::string& path,const LLSD& data,bool quiet) {
 if(gSavedSettings.getBOOL("AurexaShopWebEnabled")&&path=="/checkout"){const auto id=data["item"].asString();const auto found=mItemsByID.find(id);if(found!=mItemsByID.end()&&found->second["price"].asInteger()==0&&found->second["kind"].asString()!="hud_pack")AurexaShopAccount::claim(id);else AurexaShopAccount::buy(id);return;}
 if(mBusy)return;
 const std::string base=endpoint();
 if(base.empty()){status("The shop address is unavailable. Please contact the owner.");return;}
 if(path!="/catalog" && path!="/checkout" && path!="/verify/exchange" && mToken.empty()){if(gSavedSettings.getBOOL("AurexaShopWebEnabled")){AurexaShopAccount::connect();status("Connect your shop account to continue.");}else status("Touch a vendor and click its private Connect Aelo link. No codes to copy.");return;}
 mBusy=true;mEndpoint=base;mActionsDirty=true;
 if(!quiet)status(path=="/verify/exchange"?"Connecting your avatar...":"Loading shop...");
 const auto handle=getHandle();const LLUUID agent=gAgentID;const U64 generation=mSessionGeneration;
 fetch(base,path,mToken,data,[handle,base,path,agent,quiet,data,generation](LLSD answer){
  auto* self=dynamic_cast<LLFloaterAurexaShop*>(handle.get());if(!self)return;
  if(generation!=self->mSessionGeneration)return;
  self->mBusy=false;self->mActionsDirty=true;
  if(base!=endpoint() || agent!=gAgentID)return;
  if(path=="/equip" && !answer.has("error")) {
   if(LLUUID(answer["avatar"].asString())!=agent){self->status("The equip response did not match your avatar. Refresh before trying again.");return;}
   // Only the specific requested slot can change the resident's local opt-in.
   if(data["kind"].asString()=="theme" && data["item"].asString()==answer["equipped"]["theme"].asString()){
    gSavedPerAccountSettings.setString("AeloNativeThemeSelection","");
    gSavedPerAccountSettings.setBOOL("AeloNativeThemeMigrated",true);
   }
   if(AurexaExperiencePolicy::activateSlot("theme",data["kind"].asString(),data["item"].asString(),answer["equipped"]["theme"].asString())){
    AurexaTheme::endPaidTrial();
    if(AeloHudPack::canRemove())AeloHudPack::select("");
    gSavedPerAccountSettings.setBOOL("AurexaUsePremiumTheme",true);
   }
   if(AurexaExperiencePolicy::activateSlot("chat",data["kind"].asString(),data["item"].asString(),answer["equipped"]["chat"].asString()))gSavedPerAccountSettings.setBOOL("AurexaUseChatPack",true);
  }
  self->result(path,answer,quiet);
 });
}
void LLFloaterAurexaShop::result(const std::string& path,const LLSD& data,bool quiet) {
 mNextRefresh=LLFrameTimer::getElapsedSeconds()+15.0;
 if(data.has("error")) {
  if(path=="/catalog"){mOffline=true;if(!mCatalog["items"].isArray()){const auto cached=AurexaShopAPI::cachedCatalog();if(cached["items"].isArray()){mCatalog=cached;registerArt(cached["items"]);rebuildCatalog();refreshList();}}if(!mShowMarketplace){if(gSavedSettings.getBOOL("AurexaShopWebEnabled")&&!mNativeRequested)showMarketplace(mMarketplacePage);else showNativeShop();}}
  if(data["http_status"].asInteger()==401 && path!="/verify/exchange"){
   mToken.clear();mAccount=LLSD();storeField("token",LLSD());rebuildCatalog();refreshList();
  }
  status(data["error"].asString());return;
 }
 if(path=="/catalog") {
  if(!AurexaShopAPI::validCatalog(data)){status("Shop returned an invalid catalog. Please try Refresh.");return;}
  mOffline=false;AurexaShopAPI::cacheCatalog(data);registerArt(data["items"]);mCatalog=data;mCatalogAt=LLFrameTimer::getElapsedSeconds();rebuildCatalog();refreshList();
  mMarketplaceAvailable=data["creator_marketplace"].asBoolean();
  if(gSavedSettings.getBOOL("AurexaShopWebEnabled")&&!mNativeRequested){if(!mShowMarketplace)showMarketplace(mMarketplacePage);}else if(!mShowMarketplace)showNativeShop();
  if(!mToken.empty())request("/me");
  else status(gSavedSettings.getBOOL("AurexaShopWebEnabled")?"Connect to buy. Payments are verified by the shop service.":"Choose an item and Buy. Be near its vendor. Payment is confirmed before ownership unlocks.");
 } else if(path=="/checkout" || path=="/creator/funding") {
  const std::string id=data["item"].asString();
  const bool funding=path=="/creator/funding" && id=="aelo_upload_credit";
  const LLUUID owner(data["owner"].asString());
  const S32 price=data["price"].asInteger();
  if((!funding && !known(id)) || owner.isNull() || price<=0 || !data["vendors"].isArray()){
   status("Invalid checkout quote. No payment sent.");return;
  }
  LLUUID vendor;
  for(const auto& v:llsd::inArray(data["vendors"])){
   auto* object=gObjectList.findObject(LLUUID(v.asString()));
   if(object && !object->isDead() && !object->isAvatar() && !object->isAttachment()
      && object->getRegion()==gAgent.getRegion() && object->mOwnerID==owner){vendor=object->getID();break;}
  }
  if(vendor.isNull()){
   status("Visit vendor, wait for it to load, then click Buy again. Checkout needs a nearby vendor with a verified owner.");return;
  }
  if(owns(id) || mPaymentSent.count(id))return;
  mPayDialog=true;
  LLSD args;args["ITEM"]=data["name"];args["PRICE"]=price;args["OWNER"]=owner.asString();
  const auto handle=getHandle();const auto base=endpoint();const LLUUID agent=gAgentID;
  const F64 expires=LLFrameTimer::getElapsedSeconds()+30.0;const U64 generation=mSessionGeneration;
  LLNotificationsUtil::add("AurexaShopConfirmPurchase",args,LLSD(),
   [handle,base,agent,id,vendor,owner,price,expires,generation,funding](const LLSD& notification,const LLSD& response){
    auto* self=dynamic_cast<LLFloaterAurexaShop*>(handle.get());if(!self)return false;
    if(generation!=self->mSessionGeneration)return false;
    self->mPayDialog=false;
    if(LLNotificationsUtil::getSelectedOption(notification,response)!=0)return false;
    auto* object=gObjectList.findObject(vendor);
    if(generation!=self->mSessionGeneration || base!=endpoint() || agent!=gAgentID || LLFrameTimer::getElapsedSeconds()>expires ||
       !object || object->isDead() || object->isAvatar() || object->isAttachment() ||
       !gAgent.getRegion() || object->getRegion()!=gAgent.getRegion() || object->mOwnerID!=owner){
     self->status("Checkout expired or vendor changed. No payment sent. Click Buy for a new quote.");return false;
    }
    if(self->owns(id) || self->mPaymentSent.count(id))return false;
    if(!can_afford_transaction(price)){self->status("Not enough L$ for this purchase. No payment sent.");return false;}
    self->mPaymentSent.insert(id); // Never retry money transfers automatically.
    if(funding)self->mFundingMarker=self->mAccount["creator"]["last_credit"].asString();
    give_money(vendor,object->getRegion(),price,false,TRANS_PAY_OBJECT,"Aelo: "+id);
    self->mNextRefresh=LLFrameTimer::getElapsedSeconds()+3.0;
    self->status("Payment requested. Wait for the vendor receipt; do not pay again. If not connected, click the vendor's private Connect Aelo link.");
    return false;
   });
 } else if(path=="/verify/exchange") {
  if(LLUUID(data["avatar"].asString())!=gAgentID || data["token"].asString().empty()){
   status("The account link did not match your avatar. Touch the vendor for a fresh link.");return;
  }
  mToken=data["token"].asString();storeField("token",mToken);request("/me");
  mNeedMarketplaceLogin=mMarketplaceAvailable;
 } else if(path=="/me") {
  if(LLUUID(data["avatar"].asString())!=gAgentID || !data["owned"].isArray()){
   mToken.clear();mAccount=LLSD();storeField("token",LLSD());rebuildCatalog();status("Account response invalid. Reconnect at the vendor.");refreshList();return;
  }
  AurexaShop::acceptThemeAccount(data);
  registerArt(data["owned_items"]);
  registerArt(data["personal_items"]);
  const auto creditMarker=data["creator"]["last_credit"].asString();
  if(!creditMarker.empty() && creditMarker!=mFundingMarker)mPaymentSent.erase("aelo_upload_credit");
  const LLSD& before=mAccount;const bool listChanged=before["owned"]!=data["owned"]||before["owned_items"]!=data["owned_items"]||before["personal_items"]!=data["personal_items"];
  const bool changed=mAccount!=data;mAccount=data;mAccountRevision=data["revision"].asString();mActionsDirty=true;
  if(listChanged){rebuildCatalog();refreshList();}
  if(!mGiftStatus.empty()){status(mGiftStatus);mGiftStatus.clear();}
  else if(!quiet || changed)status("Account connected. Owned items are ready to equip. Purchases refresh automatically.");
 } else if(path=="/shop/handoff") {
  const auto code=data["code"].asString();
  if(!mShowMarketplace || LLUUID(data["avatar"].asString())!=gAgentID || code.size()<20 || code.size()>128 || code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_")!=std::string::npos)return;
  getChild<LLMediaCtrl>("marketplace_browser")->navigateTo(endpoint()+"/shop?viewer=1&avatar="+gAgentID.asString()+"#connect/"+gAgentID.asString()+"/"+code+"/"+mMarketplacePage);
 } else if(path=="/gifts") {
  mGiftStatus="Gift delivered to "+data["gift"]["recipient"].asString()+". They can refresh Shop > Owned to equip.";
  refreshProfile(endpoint()+"/profiles/"+data["gift"]["recipient"].asString());
  mPaymentSent.erase(data["gift"]["item"].asString());nextExperience=0.;request("/me");
 } else if(path=="/equip") {
  acceptLocalInk(data);
  nextPresence=0.;
  if(LLUUID(data["avatar"].asString())==gAgentID && data["equipped"].isMap()){
   registerArt(data["decorations"]);
   auto& profile=profiles[endpoint()+"/profiles/"+gAgentID.asString()];
   profile.serial=++profileSerial;
   profile.pending=false;
   profile.equipped=data["equipped"];
   profile.rememberProfileArt(profile.equipped,LLFrameTimer::getElapsedSeconds());
   profile.expires=0.;
  }
  nextExperience=0.;
  request("/me");
 }
}
void LLFloaterAurexaShop::refreshList(bool filterChanged) {
 if(!filterChanged&&mSearchAt>0.){filterChanged=true;mPage=0;}
 mSearchAt=0.;
 std::string query=getChild<LLLineEditor>("search")->getText();LLStringUtil::toLower(query);
 std::string creatorFilter=getChild<LLLineEditor>("creator_filter")->getText();LLStringUtil::toLower(creatorFilter);const int minimum=getChild<LLSpinCtrl>("minimum_price")->getValue().asInteger(),maximum=getChild<LLSpinCtrl>("maximum_price")->getValue().asInteger();
 const auto slot=getChild<LLComboBox>("slot")->getValue().asString(),category=getChild<LLComboBox>("collection")->getValue().asString(),sort=getChild<LLComboBox>("sort")->getValue().asString();
 if(filterChanged){mFiltered.clear();for(S32 index=0;index<S32(mCatalogCache.size());++index){
  const auto& entry=mCatalogCache[index];const auto& item=entry.item;const auto& id=entry.id;
  std::string creator=item["creator"].asString()+" "+item["store_name"].asString();LLStringUtil::toLower(creator);if((!creatorFilter.empty()&&creator.find(creatorFilter)==std::string::npos)||entry.price<minimum||entry.price>maximum)continue;
  if(item["component"].asBoolean() && mTab!="owned")continue;
  if(item.has("available") && !item["available"].asBoolean() && !owns(id))continue;
  if(mTab=="owned" && !owns(id))continue;
  if(mTab=="favorites" && !mFavorites.count(id))continue;
  if(slot=="signature"){
   if((entry.kind!="theme" && entry.kind!="hud_pack") || item["theme_tier"].asString()!="signature")continue;
  }
  else if(!slot.empty() && slot!="all" && entry.kind!=slot && !(slot=="theme" && entry.kind=="hud_pack"))continue;
  if(!category.empty() && category!="all" && entry.theme!=category)continue;
  if(!query.empty() && entry.search.find(query)==std::string::npos)continue;
  mFiltered.push_back(index);
 }
 if(sort!="featured")std::stable_sort(mFiltered.begin(),mFiltered.end(),[this,&sort](S32 a,S32 b){return sort=="price"?mCatalogCache[a].price<mCatalogCache[b].price:mCatalogCache[a].name<mCatalogCache[b].name;});
 }
 const int pages=std::max(1,(int(mFiltered.size())+7)/8);mPage=std::max(0,std::min(mPage,pages-1));
 mVisible.clear();for(int i=mPage*8;i<std::min(int(mFiltered.size()),mPage*8+8);++i)mVisible.push_back(mCatalogCache[mFiltered[i]].item);
 const bool selectionVisible=std::any_of(mVisible.begin(),mVisible.end(),[this](const LLSD& value){return value["id"].asString()==mSelected;});
 if(!selectionVisible)mSelected=mVisible.empty()?std::string():mVisible[0]["id"].asString();
 for(int i=0;i<8;++i){
  const bool present=i<int(mVisible.size());
  auto& tile=mSlots[i];tile.card->setVisible(present);if(!present){tile.source=nullptr;tile.image=nullptr;tile.icon->setImage(LLUIImagePtr());tile.id.clear();continue;}
  const auto item=mVisible[i];const auto id=item["id"].asString();
  if(tile.id!=id){tile.id=id;tile.source=nullptr;tile.image=nullptr;tile.discard=-99;tile.icon->setImage(LLUIImagePtr());}
  shopText(tile.name,item["name"].asString());
  const auto kind=item["kind"].asString();
  const std::string slotName=kind=="bundle"?"Decoration bundle":kind=="theme"||kind=="hud_pack"?"Theme":kind=="chat"?"Chat appearance":kind=="text_effect"?"Text effect":kind=="font_effect"?"Name effect":kind=="nametag"?"Name tag":kind=="card"?"Card background":kind=="frame"?"Card frame":kind=="border"?"Avatar border":kind=="sticker"?"Profile sticker":"Banner";
  const bool signature=(kind=="theme" || kind=="hud_pack") && item["theme_tier"].asString()=="signature";
  shopText(tile.price,(owns(id)?std::string("Owned"):item["price"].asInteger()==0?std::string("Free"):"L$"+item["price"].asString())+" / "+(signature?"Signature":slotName));
  tile.portrait->setVisible(kind=="border");const bool card=kind=="card"||kind=="frame";tile.sample->setVisible(card);tile.surface->setVisible(card);
  tile.icon->setColor(LLUIColor(LLColor4(1.f,1.f,1.f,kind=="card"?.65f:1.f)));
  const bool banner=kind=="banner"||kind=="nametag"||kind=="bundle"||kind=="theme"||kind=="hud_pack"||kind=="chat";
  LLRect previewRect=banner?LLRect(0,104,224,28):card?LLRect(64,132,160,0):LLRect(48,130,176,2);
  if(kind=="bundle"&&AeloCollectibles::find(id))previewRect=LLRect(0,132,224,0);
  if(themePoster(id))previewRect=LLRect(0,122,224,10); // 2:1 poster
  const auto size=AeloDecorationArt::dimensions(id);
  if(size[0]>0&&size[1]>0){
   const F32 fit=llmin(F32(previewRect.getWidth())/size[0],F32(previewRect.getHeight())/size[1]);
   const S32 w=llmax(1,ll_round(size[0]*fit)),h=llmax(1,ll_round(size[1]*fit));
   previewRect.mLeft+=(previewRect.getWidth()-w)/2;previewRect.mBottom+=(previewRect.getHeight()-h)/2;
   previewRect.mRight=previewRect.mLeft+w;previewRect.mTop=previewRect.mBottom+h;
  }
  tile.icon->setRect(previewRect);
 }
 getChild<LLTextBox>("empty")->setVisible(mFiltered.empty());
 shopText(getChild<LLTextBox>("empty"),std::string(mTab=="owned" && mToken.empty()?"Connect your shop account to view your purchases.":"No matching decorations. Try Browse or clear your search."));
 shopText(getChild<LLTextBox>("page"),std::to_string(mPage+1)+" / "+std::to_string(pages));
 getChild<LLButton>("previous")->setEnabled(mPage>0);getChild<LLButton>("next")->setEnabled(mPage+1<pages);
 for(const std::string tab:{"featured","browse","owned","favorites"})getChild<LLButton>(tab)->setToggleState(tab==mTab);
 refreshSelection();
}
void LLFloaterAurexaShop::refreshSelection(){
 const auto found=mItemsByID.find(mSelected);mSelection=found==mItemsByID.end()?LLSD():found->second;const auto item=selected();
 for(auto& slot:mSlots)slot.choose->setToggleState(!slot.id.empty()&&slot.id==mSelected);
 shopText(getChild<LLTextBox>("selection"),item.isUndefined()?"Choose a decoration":item["name"].asString());
 shopText(getChild<LLTextBox>("description"),item["description"].asString());
 getChild<LLButton>("favorite")->setLabel(mFavorites.count(mSelected)?"Unfavorite":"Favorite");
 getChild<LLButton>("preview_message")->setToolTip(item["description"].asString());mActionsDirty=true;mNextPreview=0.;
}
void LLFloaterAurexaShop::refreshActions(){
 const bool paymentOffline=gSavedSettings.getBOOL("AurexaShopWebEnabled")&&(mOffline||!AurexaShopAccount::capabilities()["payments_available"].asBoolean());
 const bool ready=mAgent==gAgentID&&!mBusy&&!mToken.empty();const auto chosen=selected();const auto kind=chosen["kind"].asString();
 const LLSD& account=mAccount;
 const auto* active=AeloNativePremium::find(gSavedSettings.getString("AurexaActivePremiumTheme"));
 const bool equipped=AeloNativePremium::signaturePurchase(mSelected)
     ? active && mSelected==active->purchase
     : !mSelected.empty()&&account["equipped"][kind].asString()==mSelected;
 const bool disabled=(kind=="theme"&&!gSavedPerAccountSettings.getBOOL("AurexaUsePremiumTheme"))||(kind=="chat"&&!gSavedPerAccountSettings.getBOOL("AurexaUseChatPack"));
 const bool hud=kind=="hud_pack",freeHud=hud&&chosen["price"].asInteger()==0,freeItem=!hud&&!chosen.isUndefined()&&chosen["price"].asInteger()==0;
 getChild<LLButton>("preview_message")->setEnabled(kind=="chat"||kind=="text_effect");
 getChild<LLButton>("equip")->setLabel(kind=="store_theme"?"Store Studio":hud?(AeloNativePremium::purchasedAs(mSelected)?"Apply theme":"Download & apply"):equipped&&disabled?"Use again":equipped?"Equipped":"Equip");
 getChild<LLButton>("equip")->setEnabled((freeHud&&!mBusy)||(ready&&owns(mSelected)&&(!equipped||disabled)));
 for(const char* name:{"remove_banner","remove_border","remove_card","remove_frame","remove_nametag","remove_font_effect","remove_chat","remove_theme","remove_text_effect"})getChild<LLButton>(name)->setEnabled(ready);
 getChild<LLButton>("refresh")->setEnabled(!mBusy);
 getChild<LLButton>("buy")->setEnabled(!freeHud&&!mBusy&&!mPayDialog&&!chosen.isUndefined()&&(!paymentOffline||freeItem)&&(!chosen.has("available")||chosen["available"].asBoolean())&&!owns(mSelected)&&!mPaymentSent.count(mSelected));
 getChild<LLButton>("buy")->setLabel(freeHud?"Free":owns(mSelected)?"Owned":freeItem?(mToken.empty()?"Connect to add":"Add to collection"):paymentOffline?"Shop offline":mToken.empty()?"Connect to buy":mPaymentSent.count(mSelected)?"Payment sent":"Buy L$"+chosen["price"].asString());
 getChild<LLButton>("favorite")->setEnabled(!mSelected.empty());shopText(getChild<LLTextBox>("account"),mToken.empty()?"● Connect to buy":"Account connected");
 mActionsDirty=false;mNextActions=LLFrameTimer::getElapsedSeconds()+AurexaShopPerf::stateInterval;
}
void LLFloaterAurexaShop::refreshPreviews(F64 now){
 const bool low=gSavedSettings.getBOOL("AurexaShopLowPower"),reduced=gSavedSettings.getBOOL("AurexaReducedMotion");
 if(now<mNextPreview)return;mNextPreview=now+AurexaShopPerf::previewInterval(low,reduced);
 const auto clip=getChild<LLView>("legacy_shop")->calcScreenRect();
 for(S32 i=0;i<S32(mVisible.size());++i){auto& slot=mSlots[i];const auto box=slot.area->calcScreenRect();
  if(box.mRight<=clip.mLeft||box.mLeft>=clip.mRight||box.mTop<=clip.mBottom||box.mBottom>=clip.mTop)continue;
  const bool text=mVisible[i]["kind"].asString()=="text_effect" || mVisible[i]["kind"].asString()=="font_effect";
  const bool poster=themePoster(slot.id),animate=!low||slot.id==mSelected;
  LLRectf pose;
  const auto* signature=poster&&animate?AeloNativePremium::signaturePurchase(slot.id):nullptr;
  auto image=signature?AurexaShop::signatureCover(signature->id,pose):LLUIImagePtr();
  const bool localMotion=image.notNull();
  if(!localMotion)image=text?LLUIImagePtr():signature?artwork(slot.id,false):poster?AurexaShop::storeItemPreview(slot.id,animate):
     artwork(slot.id,animate,AurexaShopPerf::atlasPixels(box.getWidth(),box.getHeight()));
  // Keep this tile's atlas cell independent of equipped/world decorations.
  if(image!=slot.source){slot.source=image;slot.image=image?LLUIImagePtr(new LLUIImage(image->getName(),image->getImage())):LLUIImagePtr();slot.discard=-99;slot.icon->setImage(slot.image);}
  if(slot.image&&image){
   auto region=image->getClipRegion();
   if(poster){
    // Keep the full 4:3 animation in the 224 x 132 slot. The 2:1 fallback
    // uses the same center, cropping only the Signature poster's safe margins.
    const bool sheet=image->getName().ends_with(".viewer.png");
    const LLRect rect=sheet?LLRect(24,132,200,0):LLRect(0,122,224,10);
    if(slot.icon->getRect()!=rect)slot.icon->setRect(rect);
    if(localMotion)region=pose;
    else if(!sheet&&AeloNativePremium::signaturePurchase(slot.id))
     region=AurexaProfileDraw::clippedCover(region,image->getWidth(),image->getHeight(),rect.getWidth(),rect.getHeight());
   }
   if(slot.image->getClipRegion()!=region)slot.image->setClipRegion(region);
  }
  auto* fetched=image?dynamic_cast<LLViewerFetchedTexture*>(static_cast<LLTexture*>(image->getImage())):nullptr;
  const S32 discard=fetched?fetched->getDiscardLevel():0;
  if(slot.image&&discard!=slot.discard){slot.discard=discard;slot.image->onImageLoaded();}
  const bool missing=!image||(fetched&&fetched->isMissingAsset()),loading=fetched&&discard<0;
  slot.status->setVisible(!text&&(missing||loading));
  if(!text&&(missing||loading))shopText(slot.status,missing?"Preview unavailable. Refresh or check installed artwork.":"Loading preview...");
  const bool scene=AeloCollectibles::find(slot.id)||((mVisible[i]["kind"].asString()=="banner"||mVisible[i]["kind"].asString()=="frame"||mVisible[i]["kind"].asString()=="border")&&AeloDecorationArt::known(slot.id));
  slot.icon->setVisible(!missing&&!text&&!scene);
 }
}
void LLFloaterAurexaShop::draw() {
 if(mAgent!=gAgentID || mEndpoint!=endpoint())onOpen(LLSD());
 auto* browser=getChild<LLMediaCtrl>("marketplace_browser");
 browser->setFrequentUpdates(mShowMarketplace&&!isMinimized());
 if(isMinimized()){LLFloater::draw();return;}
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(gSavedSettings.getBOOL("AurexaShopWebEnabled")){mToken=AurexaShopAccount::token();if(mToken.empty()&&mAccount.has("avatar")){mAccountRevision.clear();mAccount=LLSD();rebuildCatalog();refreshList();}const auto account=AurexaShopAccount::account();if(account["revision"].asString()!=mAccountRevision&&AurexaShopAPI::validAccount(account,gAgentID.asString()))result("/me",account,true);shopText(getChild<LLTextBox>(mShowMarketplace?"marketplace_status":"status"),mOffline&&!mShowMarketplace?"Offline catalogue · browsing cached items. Refresh to enable checkout.":AurexaShopAccount::status());}
 if(!mShowMarketplace&&mSearchAt>0.&&now>=mSearchAt)refreshList();
 if(!mBusy && !mPendingCode.empty()){
  LLSD data;data["code"]=mPendingCode;data["avatar"]=gAgentID.asString();mPendingCode.clear();request("/verify/exchange",data);
 } else if(!mBusy && mRefreshAction){
  mRefreshAction=false;
  const auto& target=mPendingPurchase.empty()?mPendingEquip:mPendingPurchase;
  if(!mCatalog["items"].isArray()||!mItemsByID.count(target))request("/catalog",LLSD(),true);
  else if(!mToken.empty())request("/me",LLSD(),true);
 } else if(!mBusy && mNeedMarketplaceLogin && mShowMarketplace && !mToken.empty() && mAccount["avatar"].asString()==gAgentID.asString()){
  mNeedMarketplaceLogin=false;request("/shop/handoff",LLSD::emptyMap(),true);
 } else if(!mBusy && !mPendingPurchase.empty() && mCatalog["items"].isArray()){
  LLSD data;data["item"]=mPendingPurchase;mPendingPurchase.clear();request("/checkout",data);
 } else if(!mBusy && mPendingFunding){
  mPendingFunding=false;
  if(mToken.empty())showMarketplace("account");else request("/creator/funding");
 } else if(!mBusy && !mPendingEquip.empty()){
  const auto id=mPendingEquip;mPendingEquip.clear();
  if(mToken.empty() || !owns(id))showMarketplace("account");
  else if(AeloNativePremium::signaturePurchase(id))openHudPack(id,mAccount);
  else {const auto item=mItemsByID.find(id);if(item!=mItemsByID.end()){if(item->second["kind"].asString()=="sticker"){AurexaStickers::open(id);return;}LLSD data;data["item"]=id;data["kind"]=item->second["kind"];request("/equip",data);}
   else status("This decoration is unavailable. Refresh your collection before equipping.");}
 } else if(!gSavedSettings.getBOOL("AurexaShopWebEnabled") && !mBusy && !mToken.empty() && now>=mNextRefresh)request("/me",LLSD(),true);
 if(mShowMarketplace){LLFloater::draw();return;}
 if(!mPreviewStyle.empty() && collection(selected()["id"].asString())!=mPreviewStyle){
  mPreviewStyle.clear();
  if(auto* sample=dynamic_cast<AurexaShopMessagePreview*>(findChildView("aurexa_message_preview_surface")))sample->style.clear();
 }
 const F32 previewAge=F32(LLFrameTimer::getElapsedSeconds()-mPreviewBirth);
 auto* preview=getChild<LLTextBox>("aurexa_pack_text_preview");
 preview->setVisible(!mPreviewStyle.empty() && previewAge<8.f);
 getChild<LLTextBox>("description")->setVisible(!preview->getVisible());
 if(preview->getVisible()){
  const auto ink=selected()["kind"].asString()=="chat"?(mPreviewStyle=="white_leopard"?LLColor4(.09f,.10f,.12f,1.f):AeloCollectibles::find(mPreviewStyle+"_chat")?LLColor4(.98f,.97f,1.f,1.f):AurexaPremium::ink(mPreviewStyle)):AurexaShop::chatInk();preview->setColor(ink);preview->setReadOnlyColor(ink);
 }
 const auto chosen=selected();
 if(mActionsDirty||now>=mNextActions)refreshActions();
 refreshPreviews(now);
 AurexaTextFX::Scope preview_ink(gSavedSettings.getBOOL("AurexaChatTextEffects") && chosen["kind"].asString()=="text_effect" ?
   AurexaShop::previewGlyphEffect(mPreviewStyle,activeChat.empty()?!AurexaGlass::lightSurface():AeloCollectibles::find(activeChat+"_chat")?activeChat!="white_leopard":!AurexaPremium::light(activeChat)) : AurexaTextFX::Settings{});
 LLFloater::draw();
 auto* scroller=getChild<LLScrollContainer>("legacy_shop");
 auto content=scroller->getContentWindowRect();const auto origin=relative(scroller,this);
 content.translate(origin.mLeft,origin.mBottom);
 auto clip=scroller->getContentWindowRect();const auto screenOrigin=scroller->calcScreenRect();
 clip.translate(screenOrigin.mLeft,screenOrigin.mBottom);
 LLLocalClipRect tileClip(content);
 for(S32 i=0;i<S32(mVisible.size());++i)if(AeloCollectibles::find(mSlots[i].id)||mVisible[i]["kind"].asString()=="banner"||mVisible[i]["kind"].asString()=="frame"||mVisible[i]["kind"].asString()=="border"){
  const auto screen=mSlots[i].area->calcScreenRect();
  if(screen.mRight<=clip.mLeft||screen.mLeft>=clip.mRight||screen.mTop<=clip.mBottom||screen.mBottom>=clip.mTop)continue;
  const bool allowMotion=!gSavedSettings.getBOOL("AurexaShopLowPower")||mSlots[i].id==mSelected;
  const auto box=relative(mSlots[i].icon,this);
  if(!AeloDecorationArt::bannerPreview(mSlots[i].id,box,getDrawContext().mAlpha,allowMotion))
   AeloDecorationArt::profilePreview(mSlots[i].id,box,getDrawContext().mAlpha,allowMotion);
 }
 for(int i=0;i<int(mVisible.size());++i)if(mVisible[i]["kind"].asString()=="text_effect" || mVisible[i]["kind"].asString()=="font_effect"){
  const auto screen=mSlots[i].area->calcScreenRect();
  if(screen.mRight<=clip.mLeft||screen.mLeft>=clip.mRight||screen.mTop<=clip.mBottom||screen.mBottom>=clip.mTop)continue;
  const auto box=relative(mSlots[i].area,this);
  const bool animate=!gSavedSettings.getBOOL("AurexaReducedMotion")&&(!gSavedSettings.getBOOL("AurexaShopLowPower")||mSlots[i].id==mSelected);
  const bool namePreview=mVisible[i]["kind"].asString()=="font_effect";
  const auto stem=collection(mSlots[i].id);
  auto recipe=namePreview ? AurexaTextFX::make(stem,F32(std::fmod(now,3600.)),1.f,
      animate && gSavedSettings.getBOOL("AurexaPremiumMotion") && !AeloAppearance::tokens.reduceMotion,true) :
      AurexaShop::previewGlyphEffect(stem,true,animate);
  recipe.name=namePreview;
  AurexaTextFX::NameInk tileInk(recipe);
  LLFontGL::getFontSansSerifHuge()->renderUTF8("Aa",0,F32(box.mLeft+28),F32(box.mBottom+85),LLColor4::white%getDrawContext().mAlpha,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
  LLFontGL::getFontSansSerif()->renderUTF8(namePreview?"Aelo Resident":"Your words, your effect",0,F32(box.mLeft+18),F32(box.mBottom+35),LLColor4::white%getDrawContext().mAlpha,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
 }
}

LLSD AurexaShop::profileStickers(const LLUUID& avatar){profileItems(avatar);const auto found=profiles.find(endpoint()+"/profiles/"+avatar.asString());return found!=profiles.end()&&LLFrameTimer::getElapsedSeconds()<found->second.expires?found->second.stickers:LLSD();}
std::string AurexaShop::stickerAssetURL(const std::string& hash){return hash.size()==64&&hash.find_first_not_of("0123456789abcdef")==std::string::npos?endpoint()+"/assets/"+hash+".png":"";}
std::string AurexaShop::motionToken(){return stored()["token"].asString();}
void AurexaShop::motion(const std::string& path,const LLSD& body,std::function<void(LLSD)> done){fetch(endpoint(),path,motionToken(),body,done);}
void AurexaShop::loadStickers(std::function<void(LLSD)> done){const auto token=stored()["token"].asString();if(token.empty()){LLSD result;result["error"]="Connect Decoration Shop first, then reload your sticker collection.";done(result);return;}fetch(endpoint(),"/stickers",token,LLSD(),done);}
void AurexaShop::saveStickers(const LLSD& placements,S32 revision,bool layered,std::function<void(LLSD)> done){const auto token=stored()["token"].asString();if(token.empty()){LLSD result;result["error"]="Reconnect Decoration Shop before saving.";done(result);return;}LLSD data;data["placements"]=placements;data["revision"]=revision;if(layered)data["layout_version"]=2;const auto agent=gAgent.getID();const auto base=endpoint();fetch(base,"/stickers",token,data,[agent,base,done](LLSD result){if(gAgent.getID()==agent&&!result.has("error"))refreshProfile(base+"/profiles/"+agent.asString());done(result);});}

namespace {
class ShopDetail final:public LLFloater {
public:explicit ShopDetail(const LLSD& key):LLFloater(key){}
 bool postBuild() override{getChild<LLButton>("buy")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(item["price"].asInteger()==0&&item["kind"].asString()!="hud_pack")AurexaShopAccount::claim(item["id"].asString());else AurexaShopAccount::buy(item["id"].asString());});getChild<LLButton>("use")->setClickedCallback([this](LLUICtrl*,const LLSD&){const auto id=item["id"].asString();if(!AurexaShopAccount::owns(id)&&!(item["kind"].asString()=="hud_pack"&&item["price"].asInteger()==0))return;if(item["kind"].asString()=="hud_pack")openHudPack(id);else if(item["kind"].asString()=="sticker")AurexaStickers::open(id);else if(auto* shop=LLFloaterReg::showTypedInstance<LLFloaterAurexaShop>("aurexa_shop"))shop->marketplaceAction("equip",id);});return true;}
 void onOpen(const LLSD& value) override{LLFloater::onOpen(value);item=value;getChild<LLTextBox>("name")->setText(item["name"].asString());getChild<LLTextBox>("description")->setText(item["description"].asString());}
 void draw() override{
  const auto id=item["id"].asString();
  const bool freeHud=item["kind"].asString()=="hud_pack"&&item["price"].asInteger()==0;
  const bool owned=AurexaShopAccount::owns(id),freeItem=!freeHud&&item["price"].asInteger()==0,offline=!AurexaShopAccount::capabilities()["payments_available"].asBoolean();
  getChild<LLButton>("buy")->setEnabled(!freeHud&&!owned&&(!offline||freeItem));
  getChild<LLButton>("buy")->setLabel(freeHud?"Free":owned?"Owned":freeItem?(AurexaShopAccount::linked()?"Add to collection":"Connect to add"):offline?"Shop offline":AurexaShopAccount::linked()?"Buy L$"+item["price"].asString():"Connect to buy");
  getChild<LLButton>("use")->setEnabled(owned||freeHud);
  getChild<LLTextBox>("price")->setText("L$"+item["price"].asString()+" · "+item["store_name"].asString()+"\nUnlocks in your decoration collection.");
  LLFloater::draw();
  const auto box=getChild<LLPanel>("preview")->getRect();
  if(AeloDecorationArt::bannerPreview(id,box,getDrawContext().mAlpha)||AeloDecorationArt::profilePreview(id,box,getDrawContext().mAlpha))return;
  const bool animate=!gSavedSettings.getBOOL("AurexaReducedMotion");
  const auto* signature=AeloNativePremium::signaturePurchase(id);
  LLRectf cell;
  auto image=signature?AurexaShop::signatureCover(signature->id,cell):LLUIImagePtr();
  const bool cover=image.notNull();
  if(!cover&&(image=signature?artwork(id,false):themePoster(id)?AurexaShop::storeItemPreview(id,animate):artwork(id,animate)))cell=image->getClipRegion();
  if(image){
   const F32 width=F32(image->getImage()->getWidth())*cell.getWidth(),height=F32(image->getImage()->getHeight())*cell.getHeight();
   const F32 scale=llmin(F32(box.getWidth())/llmax(1.f,width),F32(box.getHeight())/llmax(1.f,height));
   const S32 w=ll_round(width*scale),h=ll_round(height*scale);
   const S32 x=box.mLeft+(box.getWidth()-w)/2,y=box.mBottom+(box.getHeight()-h)/2;
   if(cover)AurexaProfileDraw::rounded(LLRect(x,y+h,x+w,y),6.f,LLColor4::white,LLColor4::white,image->getImage(),cell);
   else image->draw(LLRect(x,y+h,x+w,y),LLColor4::white);
  }
 }
private:LLSD item;
};
}
void AurexaShop::registerDetailUI(){LLFloaterReg::add("aurexa_shop_detail","floater_aurexa_shop_detail.xml",(LLFloaterBuildFunc)&LLFloaterReg::build<ShopDetail>);}

void AurexaShop::openAccount(bool create){if(auto* shop=LLFloaterReg::showTypedInstance<LLFloaterAurexaShop>("aurexa_shop"))shop->marketplaceAction(AurexaShopAccount::linked()?"account_home":create?"create_account":"connect_account");}

// ---------------------------------------------------------------- Edit profile
void AurexaShop::loadWardrobe(std::function<void(LLSD)> done){
 const auto token=stored()["token"].asString();const auto base=endpoint();
 if(token.empty()||base.empty()){LLSD error;error["error"]="Connect your shop account to see what you own.";done(error);return;}
 const auto agent=gAgentID;
 fetch(base,"/me",token,LLSD(),[agent,base,done](LLSD data){
  if(agent!=gAgentID||base!=endpoint())return;
  if(data.has("error")){LLSD error;error["error"]=data["http_status"].asInteger()==401?"Reconnect your shop account to see what you own.":"The shop is busy. Try again in a moment.";done(error);return;}
  if(LLUUID(data["avatar"].asString())!=agent||!data["owned"].isArray()){LLSD error;error["error"]="Could not check what you own. Reconnect in the shop.";done(error);return;}
  AurexaShop::acceptThemeAccount(data);registerArt(data["owned_items"]);registerArt(data["personal_items"]);
  std::set<std::string> owned,seen;for(const auto& id:llsd::inArray(data["owned"]))owned.insert(id.asString());
  LLSD items=LLSD::emptyArray();
  const auto add=[&](const LLSD& item){
   const auto id=item["id"].asString();if(id.empty()||!seen.insert(id).second||!known(id))return;
   LLSD row;row["id"]=id;row["kind"]=item["kind"];row["name"]=item["name"].asString().empty()?id:item["name"].asString();items.append(row);
  };
  for(const auto& item:llsd::inArray(data["owned_items"]))add(item);
  for(const auto& item:llsd::inArray(data["personal_items"]))add(item);
  for(const auto& item:llsd::inArray(AurexaShopAPI::cachedCatalog()["items"]))if(owned.count(item["id"].asString()))add(item);
  LLSD result;result["items"]=items;result["equipped"]=profileItems(agent);done(result);
 });
}
void AurexaShop::equipItem(const std::string& kind,const std::string& item,std::function<void(LLSD)> done){
 const auto token=stored()["token"].asString();const auto base=endpoint();
 if(token.empty()||base.empty()){LLSD error;error["error"]="Connect your shop account first.";if(done)done(error);return;}
 const auto agent=gAgentID;LLSD data;data["kind"]=kind;data["item"]=item;
 fetch(base,"/equip",token,data,[agent,base,done](LLSD result){
  if(agent!=gAgentID||base!=endpoint())return;
  if(!result.has("error")&&LLUUID(result["avatar"].asString())==agent&&result["equipped"].isMap()){
   acceptLocalInk(result);registerArt(result["decorations"]);
   auto& profile=profiles[base+"/profiles/"+agent.asString()];
   profile.serial=++profileSerial;profile.pending=false;profile.equipped=result["equipped"];
   profile.rememberProfileArt(profile.equipped,LLFrameTimer::getElapsedSeconds());
   profile.expires=LLFrameTimer::getElapsedSeconds()+60.;
   nextExperience=0.;nextPresence=0.;
  }
  else if(!result.has("error"))result["error"]="The shop did not confirm the change.";
  if(done)done(result);
 });
}
void AurexaShop::setTryOn(const std::string& kind,const std::string& item){if(!tryOn.isMap())tryOn=LLSD::emptyMap();tryOn[kind]=item;}
void AurexaShop::clearTryOn(){tryOn=LLSD::emptyMap();}
LLSD AurexaShop::equipped(const LLUUID& avatar){return profileItems(avatar);}
