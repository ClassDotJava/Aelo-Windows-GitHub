/** User-initiated outfit guard. RP off is a strict pass-through. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpwardrobe.h"
#include "llaurexarp.h"
#include "llviewercontrol.h"
#include "llsdutil.h"
#include "llaurexarpobjects.h"
#include "llagent.h"
#include "llviewercontrol.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "llviewerinventory.h"
#include "llvoavatarself.h"
#include "llviewerobject.h"
#include "llnotificationsutil.h"
#include <cctype>
namespace {
double temporaryUntil=0,nextNotice=0;
bool permitted(bool detach,bool hud,bool accessory){
 if(!AurexaRP::active())return true;
 return AurexaRPStats::wardrobe(AurexaRP::active(),gSavedPerAccountSettings.getBOOL("AurexaRPWardrobeLock"),(AurexaRPZones::hasClosets()?AurexaRPZones::contains("Wardrobe"):AurexaRPObjects::nearType("Wardrobe")),LLFrameTimer::getElapsedSeconds()<temporaryUntil,detach,gSavedPerAccountSettings.getBOOL("AurexaRPAllowDetach"),hud,gSavedPerAccountSettings.getBOOL("AurexaRPAllowHUDs"),accessory,gSavedPerAccountSettings.getBOOL("AurexaRPAllowAccessories"));
}
void blocked(bool notify){if(!notify)return;const double now=LLFrameTimer::getElapsedSeconds();if(now<nextNotice)return;nextNotice=now+2.;bool assigned=AurexaRPZones::hasClosets();for(const auto& e:llsd::inArray(AurexaRP::savedData()["objects"]))if(e["type"].asString()=="Wardrobe")assigned=true;
 const std::string text=assigned?"Go to your closet to change clothes.":"Draw a Closet in Roleplay → Zones, or use Unlock for 5 minutes in Roleplay settings.";
 AurexaRP::setStatus(text);LLSD args;args["MESSAGE"]=text;LLNotificationsUtil::add("GenericAlert",args);
}
bool accessory(const std::string& name){std::string lower=name;LLStringUtil::toLower(lower);for(const auto& keyword:llsd::inArray(AurexaRP::config()["accessory_keywords"])){
 const auto term=keyword.asString();size_t at=lower.find(term);while(at!=std::string::npos){const size_t end=at+term.size();if((at==0||!std::isalnum(static_cast<unsigned char>(lower[at-1])))&&(end==lower.size()||!std::isalnum(static_cast<unsigned char>(lower[end]))))return true;at=lower.find(term,at+1);}}
 return false;
}
}
void AurexaRPWardrobe::reset(){temporaryUntil=0;nextNotice=0;}
void AurexaRPWardrobe::unlockTemporarily(){if(AurexaRP::active()){temporaryUntil=LLFrameTimer::getElapsedSeconds()+300.;AurexaRP::notice("Wardrobe lock released for 5 minutes.");}}
bool AurexaRPWardrobe::allowAll(bool detach,bool notify){const bool ok=permitted(detach,false,false);if(!ok)blocked(notify);return ok;}
bool AurexaRPWardrobe::allow(const std::vector<LLUUID>& items,bool detach,int point,bool notify){
 if(!AurexaRP::active()||permitted(detach,false,false))return true;
 for(const auto& id:items){auto* item=gInventory.getItem(id);bool hud=point>=31&&point<=38;bool extra=false;
  if(item){const bool object=item->getType()==LLAssetType::AT_OBJECT;if(object&&isAgentAvatarValid())if(auto* worn=gAgentAvatarp->findAttachmentByID(item->getLinkedUUID()))hud|=worn->isHUDAttachment();extra=object&&accessory(item->getName());}
  if(!permitted(detach,hud,extra)){blocked(notify);return false;}
 }return !items.empty();
}
