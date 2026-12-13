/** Official-build alpha access. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexaalpha.h"
#include "llsecapi.h"
#include "llmachineid.h"
#include "lluuid.h"
#include "llcoros.h"
#include "llcorehttputil.h"
#include "llframetimer.h"
#include "lldate.h"
#include "llfloaterreg.h"
#include "lltextbox.h"
#include "lllineeditor.h"
#include "llbutton.h"
#include <openssl/evp.h>
#include <array>
#include <sstream>
#include <vector>
#include <ctime>
namespace {
// Owner deployment endpoint, deliberately independent of shop/customer settings.
const std::string server="https://shop.aeloviewer.com";
// Activations are filed under the first address, so nobody has to enter a key again.
const std::string filed="https://decoration-shop-production-94e1.up.railway.app";
bool checking=false,allowed=false,prompted=false;
F64 retryAt=0.;
std::string message="Checking alpha access...",device;
LLSD cache;
std::string hex(const unsigned char* bytes,size_t size){static const char digits[]="0123456789abcdef";std::string s;for(size_t i=0;i<size;++i){s+=digits[bytes[i]>>4];s+=digits[bytes[i]&15];}return s;}
bool unhex(const std::string& s,unsigned char* out,size_t size){if(s.size()!=size*2)return false;for(size_t i=0;i<size;++i){unsigned v=0;for(size_t j=0;j<2;++j){char c=s[i*2+j];if(c>='0'&&c<='9')v=v*16+unsigned(c-'0');else if(c>='a'&&c<='f')v=v*16+unsigned(c-'a'+10);else return false;}out[i]=static_cast<unsigned char>(v);}return true;}
void save(){try{if(gSecAPIHandler){gSecAPIHandler->setProtectedData("aurexa_alpha",filed,cache);gSecAPIHandler->syncProtectedMap();}}catch(const LLProtectedDataException&) {}}
void init(){
 if(!device.empty())return;
 try{if(gSecAPIHandler)cache=gSecAPIHandler->getProtectedData("aurexa_alpha",filed);}catch(const LLProtectedDataException&) {}
 std::array<unsigned char,6> machine{};const S32 count=LLMachineID::getUniqueID(machine.data(),machine.size());
 std::string identity="Aelo alpha device v1/";
 if(count>0)identity+=hex(machine.data(),machine.size());
 else {std::string fallback=cache["installation"].asString();if(fallback.empty()){LLUUID id;id.generate();fallback=id.asString();cache["installation"]=fallback;}identity+=fallback;}
 unsigned char hash[EVP_MAX_MD_SIZE];unsigned length=0;
 if(EVP_Digest(identity.data(),identity.size(),hash,&length,EVP_sha256(),nullptr)!=1){message="Could not identify this computer. Restart Aelo.";return;}
 device=hex(hash,length);save();
}
bool validLease(const LLSD& lease){
 const std::string payload=lease["payload"].asString();if(payload.empty()||payload.size()>512)return false;
 std::array<unsigned char,32> key{};std::array<unsigned char,64> signature{};
 if(!unhex(lease["public_key"].asString(),key.data(),key.size())||!unhex(lease["signature"].asString(),signature.data(),signature.size()))return false;
 EVP_PKEY* pub=EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,nullptr,key.data(),key.size());if(!pub)return false;
 EVP_MD_CTX* ctx=EVP_MD_CTX_new();bool ok=ctx && EVP_DigestVerifyInit(ctx,nullptr,nullptr,nullptr,pub)==1 && EVP_DigestVerify(ctx,signature.data(),signature.size(),reinterpret_cast<const unsigned char*>(payload.data()),payload.size())==1;
 EVP_MD_CTX_free(ctx);EVP_PKEY_free(pub);if(!ok)return false;
 std::istringstream input(payload);std::vector<std::string> fields;std::string line;while(std::getline(input,line))fields.push_back(line);
 if(fields.size()!=6 || fields[0]!="aurexa-alpha-v1" || fields[1]!=device || (fields[5]!="open"&&fields[5]!="licensed") || (fields[5]=="licensed"&&fields[2].empty()))return false;
 try {
  size_t a=0,b=0;const auto issued=std::stoll(fields[3],&a),expires=std::stoll(fields[4],&b);const F64 now=LLDate::now().secondsSinceEpoch();
  if(a!=fields[3].size()||b!=fields[4].size()||issued<0||expires<issued||expires-issued>48*3600||now<F64(issued)-300.||now>=F64(expires)||now+300.<cache["last_seen"].asReal())return false;
 }catch(const std::exception&){return false;}
 return true;
}
void request(const std::string& key){
 init();if(device.empty()||checking)return;
 checking=true;retryAt=LLFrameTimer::getElapsedSeconds()+60.;message="Checking alpha access...";
 LLSD data;data["device"]=device;if(!key.empty())data["key"]=key;else data["session"]=cache["session"];
 LLCoros::instance().launch("AurexaAlpha",[data](){
  auto adapter=std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AurexaAlpha",LLCore::HttpRequest::DEFAULT_POLICY_ID);
  auto http=std::make_shared<LLCore::HttpRequest>();auto options=std::make_shared<LLCore::HttpOptions>();auto headers=std::make_shared<LLCore::HttpHeaders>();
  options->setTimeout(15);options->setSSLVerifyPeer(true);options->setSSLVerifyHost(true);
  LLSD result=adapter->postJsonAndSuspend(http,server+"/alpha/check",data,options,headers);
  const auto code=LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
  checking=false;
  // LLCore stores HTTP response numbers in getType(); getStatus() is its
  // internal success/error code (zero for HTTP 200).
  if(code && int(code.getType())==200){
   if(result["needs_key"].asBoolean()){allowed=false;cache.erase("lease");message="Enter the alpha key supplied by the Aelo owner.";}
   else if(validLease(result["lease"])){
    cache["lease"]=result["lease"];cache["last_seen"]=LLDate::now().secondsSinceEpoch();if(result.has("session"))cache["session"]=result["session"];
    allowed=true;message=result["required"].asBoolean()?"Activated. You can sign in to Second Life.":"Alpha keys are not required. You can sign in.";
   }else {allowed=false;cache.erase("lease");message="Access response could not be verified. Contact the Aelo owner.";}
   save();
  }else if(int(code.getType())==403 || int(code.getType())==409 || int(code.getType())==401){
   allowed=false;cache.erase("lease");cache.erase("session");save();message=result["error"].asString();if(message.empty())message="Alpha access was rejected. Contact the owner.";
  }else {
   allowed=validLease(cache["lease"]);message=allowed?"Server unavailable. Your previously verified access is temporarily valid.":"Cannot check alpha access. Check your connection or contact the owner, then Retry.";
  }
  if(!allowed&&!prompted){prompted=true;LLFloaterReg::showInstance("aurexa_alpha");}
 });
}
}
void AurexaAlpha::poll(){if(!checking&&LLFrameTimer::getElapsedSeconds()>=retryAt)request("");if(allowed&&!validLease(cache["lease"]))allowed=false;}
bool AurexaAlpha::allowLogin(){poll();if(!allowed)LLFloaterReg::showInstance("aurexa_alpha");return allowed;}
void AurexaAlpha::activate(const std::string& key){request(key);}
std::string AurexaAlpha::status(){return message;}
bool AurexaAlpha::busy(){return checking;}
bool LLFloaterAurexaAlpha::postBuild(){
 getChild<LLButton>("activate")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto* field=getChild<LLLineEditor>("alpha_key");const auto key=field->getText();field->setText(std::string());AurexaAlpha::activate(key);});
 getChild<LLButton>("retry")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaAlpha::activate("");});
 getChild<LLButton>("done")->setClickedCallback([this](LLUICtrl*,const LLSD&){closeFloater();});return true;
}
void LLFloaterAurexaAlpha::draw(){getChild<LLTextBox>("status")->setText(AurexaAlpha::status());getChild<LLButton>("activate")->setEnabled(!AurexaAlpha::busy());getChild<LLButton>("retry")->setEnabled(!AurexaAlpha::busy());LLFloater::draw();}
