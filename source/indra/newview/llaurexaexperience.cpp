#include "llviewerprecompiledheaders.h"
#include "llaurexaexperience.h"
#include "llaurexashoes.h"
#include "llviewercontrol.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llsliderctrl.h"
#include "lllineeditor.h"
#include "lltextbox.h"
#include "llfloaterreg.h"
#include "llaudioengine.h"
#include "llvieweraudio.h"
#include <map>
#include "llscrolllistctrl.h"
#include "llimview.h"
#include "llfloaterimsession.h"
#include "lltabcontainer.h"
#include "llframetimer.h"
#include <algorithm>
namespace {const char* keys[]={"RenderHDREnabled","AurexaEffectsVignette","AurexaEffectsGrain","AurexaEffectsChromatic","AurexaEffectsVibrance","AurexaEffectsBlackPoint","AurexaEffectsWhitePoint","AurexaEffectsGamma","AurexaEffectsFade","AurexaEffectsLUTStrength","AurexaEffectsLUT","AurexaGraphicsEnabled","AurexaGraphicsContrast","AurexaGraphicsSaturation","AurexaGraphicsWarmth","AurexaGraphicsStrength","RenderGlow","RenderGlowStrength"};}
LLSD LLFloaterAurexaExperience::snapshot() const {
 LLSD values;for(const auto* key:keys)if(auto c=gSavedSettings.getControl(key))values[key]=c->getValue();return values;
}
void LLFloaterAurexaExperience::backup(){if(!gSavedSettings.getLLSD("AurexaEffectsBackup").isMap() || gSavedSettings.getLLSD("AurexaEffectsBackup").size()==0)gSavedSettings.setLLSD("AurexaEffectsBackup",snapshot());}
void LLFloaterAurexaExperience::refresh(){
 for(const auto* key:keys)if(auto* c=findChild<LLUICtrl>(key))c->setValue(gSavedSettings.getControl(key)->getValue());
 auto* list=getChild<LLComboBox>("saved");const LLSD selected=list->getValue();list->removeall();
 const LLSD presets=gSavedPerAccountSettings.getLLSD("AurexaEffectsPresets");for(auto i=presets.beginMap();i!=presets.endMap();++i)list->add(i->first,i->first);list->setValue(selected);
}
void LLFloaterAurexaExperience::preset(const std::string& name){
 backup();gSavedSettings.setBOOL("AurexaGraphicsEnabled",true);gSavedSettings.setBOOL("AurexaEffectsCompare",false);if(gGLManager.mGLVersion>4.05f)gSavedSettings.setBOOL("RenderHDREnabled",true);
 gSavedSettings.setF32("AurexaGraphicsStrength",1.f);gSavedSettings.setF32("AurexaGraphicsContrast",1.08f);
 gSavedSettings.setF32("AurexaGraphicsSaturation",1.f);gSavedSettings.setF32("AurexaGraphicsWarmth",0.f);
 gSavedSettings.setString("AurexaEffectsLUT",name);gSavedSettings.setF32("AurexaEffectsLUTStrength",.8f);
 gSavedSettings.setF32("AurexaEffectsVignette",.18f);gSavedSettings.setF32("AurexaEffectsGrain",name=="film"?.12f:0.f);
 gSavedSettings.setF32("AurexaEffectsChromatic",0.f);gSavedSettings.setF32("AurexaEffectsVibrance",.1f);
 gSavedSettings.setF32("AurexaEffectsBlackPoint",0.f);gSavedSettings.setF32("AurexaEffectsWhitePoint",1.f);gSavedSettings.setF32("AurexaEffectsGamma",1.f);gSavedSettings.setF32("AurexaEffectsFade",name=="film"?.08f:0.f);refresh();
}
void LLFloaterAurexaExperience::status(const std::string& message){getChild<LLTextBox>("restore_note")->setText(message);}
void LLFloaterAurexaExperience::onOpen(const LLSD& key){
 LLFloater::onOpen(key);refresh();mNextChats=0.;
 getChild<LLComboBox>("music")->setValue(gSavedSettings.getString("AurexaMusicMode"));
 const auto current=gSavedSettings.getString("AurexaEffectsLUT");
 getChild<LLComboBox>("look")->setValue(LLSD(current));
 status("Save a personal look, or restore the settings captured before your first Color lab edit.");
 if(key.isString())getChild<LLTabContainer>("tabs")->selectTabByName(key.asString());
}
bool LLFloaterAurexaExperience::postBuild(){
 getChild<LLButton>("shop_packs")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_shop");});
 getChild<LLButton>("open_chat")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto* row=getChild<LLScrollListCtrl>("chats")->getFirstSelected();if(row)LLFloaterIMSession::show(row->getValue().asUUID());});
 getChild<LLButton>("unpin_chat")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto* row=getChild<LLScrollListCtrl>("chats")->getFirstSelected();if(!row)return;LLSD pins=gSavedPerAccountSettings.getLLSD("AurexaPinnedConversations");pins.erase(row->getValue().asString());gSavedPerAccountSettings.setLLSD("AurexaPinnedConversations",pins);mNextChats=0.;});
 getChild<LLButton>("nearby_chat")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_nearby");});

 for(const auto* key:keys)if(auto* c=findChild<LLUICtrl>(key)){
  const std::string setting=key;c->setValue(gSavedSettings.getControl(key)->getValue());
  c->setCommitCallback([this,setting](LLUICtrl* control,const LLSD&){backup();gSavedSettings.getControl(setting)->setValue(control->getValue());
   if(setting!="AurexaGraphicsEnabled" && setting!="RenderGlow" && setting!="RenderGlowStrength"){
    gSavedSettings.setBOOL("AurexaGraphicsEnabled",true);gSavedSettings.setBOOL("AurexaEffectsCompare",false);if(gGLManager.mGLVersion>4.05f)gSavedSettings.setBOOL("RenderHDREnabled",true);
    if(gSavedSettings.getF32("AurexaGraphicsStrength")<=0.f && setting!="AurexaGraphicsStrength")gSavedSettings.setF32("AurexaGraphicsStrength",1.f);
   }
   refresh();status(gGLManager.mGLVersion>4.05f?"Preview updated. Before/after is off.":"Color effects need an HDR-capable graphics context. Settings are saved but this context cannot preview them.");});
 }
 getChild<LLButton>("apply")->setClickedCallback([this](LLUICtrl*,const LLSD&){preset(getChild<LLComboBox>("look")->getValue().asString());});
 getChild<LLButton>("save")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  std::string name=getChild<LLLineEditor>("preset_name")->getText();LLStringUtil::trim(name);if(name.empty()){status("Enter a name for this look before saving.");return;}if(utf8str_to_wstring(name).size()>48){status("Use a name with at most 48 characters.");return;}
  LLSD all=gSavedPerAccountSettings.getLLSD("AurexaEffectsPresets");if(all.size()>=32&&!all.has(name)){status("You have 32 saved looks. Delete one or use an existing name to replace it.");return;}const bool replaced=all.has(name);all[name]=snapshot();gSavedPerAccountSettings.setLLSD("AurexaEffectsPresets",all);refresh();getChild<LLComboBox>("saved")->setValue(name);status((replaced?std::string("Updated: "):std::string("Saved: "))+name);
 });
 getChild<LLButton>("load")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  const LLSD all=gSavedPerAccountSettings.getLLSD("AurexaEffectsPresets"),value=all[getChild<LLComboBox>("saved")->getValue().asString()];if(!value.isMap()){status("Choose a saved look before pressing Load.");return;}backup();
  for(const auto* key:keys)if(value.has(key))if(auto c=gSavedSettings.getControl(key))c->setValue(value[key]);gSavedSettings.setBOOL("AurexaEffectsCompare",false);refresh();status("Loaded your saved look.");
 });
 getChild<LLButton>("delete")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  LLSD all=gSavedPerAccountSettings.getLLSD("AurexaEffectsPresets");const auto name=getChild<LLComboBox>("saved")->getValue().asString();
  if(!all.has(name)){status("Choose a saved look before pressing Delete.");return;}
  all.erase(name);gSavedPerAccountSettings.setLLSD("AurexaEffectsPresets",all);refresh();status("Deleted: "+name);
 });
 getChild<LLButton>("restore")->setClickedCallback([this](LLUICtrl*,const LLSD&){const LLSD saved=gSavedSettings.getLLSD("AurexaEffectsBackup");if(!saved.isMap() || saved.size()==0){status("There are no Color lab changes to restore yet.");return;}for(const auto* key:keys)if(saved.has(key))if(auto c=gSavedSettings.getControl(key))c->setValue(saved[key]);gSavedSettings.setLLSD("AurexaEffectsBackup",LLSD::emptyMap());gSavedSettings.setBOOL("AurexaEffectsCompare",false);refresh();status("Restored the settings captured before your Color lab edits.");});
 getChild<LLComboBox>("music")->setCommitCallback([](LLUICtrl* c,const LLSD&){gSavedSettings.setString("AurexaMusicMode",c->getValue().asString());gSavedSettings.setBOOL("AurexaMusicStopped",false);if(c->getValue().asString()!="auto")LLViewerAudio::getInstance()->stopInternetStreamWithAutoFade();});
 getChild<LLButton>("stop_music")->setClickedCallback([](LLUICtrl*,const LLSD&){gSavedSettings.setBOOL("AurexaMusicStopped",true);LLViewerAudio::getInstance()->stopInternetStreamWithAutoFade();});
 getChild<LLComboBox>("music")->setValue(gSavedSettings.getString("AurexaMusicMode"));refresh();return true;
}
void LLFloaterAurexaExperience::draw(){
 getChild<LLTextBox>("shoe_status")->setText(AurexaShoes::status());
 const F64 now=LLFrameTimer::getTotalSeconds();if(now>=mNextChats){
  mNextChats=now+1.;std::vector<std::pair<std::string,LLUUID>> rows;const LLSD pins=gSavedPerAccountSettings.getLLSD("AurexaPinnedConversations");
  for(const auto& entry:LLIMModel::instance().mId2SessionMap)if(entry.second && entry.first.notNull())rows.emplace_back(std::string(pins.has(entry.first.asString())?"★ ":"  ")+entry.second->mName,entry.first);
  std::sort(rows.begin(),rows.end(),[&pins](const auto& a,const auto& b){const bool ap=pins.has(a.second.asString()),bp=pins.has(b.second.asString());return ap!=bp?ap>bp:a.first<b.first;});
  std::string signature;for(const auto& row:rows)signature+=row.second.asString()+row.first;
  if(signature!=mChatsSignature){mChatsSignature=signature;auto* list=getChild<LLScrollListCtrl>("chats");auto* current=list->getFirstSelected();const LLUUID selected=current?current->getValue().asUUID():LLUUID::null;list->deleteAllItems();
   for(const auto& row:rows){LLSD value;value["value"]=row.second;value["columns"][0]["column"]="name";value["columns"][0]["value"]=row.first;list->addElement(value);}list->selectByID(selected);
  }
 }
 LLFloater::draw();
}
