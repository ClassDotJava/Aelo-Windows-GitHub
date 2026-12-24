#include "llviewerprecompiledheaders.h"
#include "llaurexashopapi.h"
#include "llaurexashopperf.h"
#include "llaurexarp.h"
#include "llviewercontrol.h"
#include "llcorehttputil.h"
#include "bufferarray.h"
#include "llcoros.h"
#include "lldir.h"
#include "llbase64.h"
#include "llsdutil.h"
#include "llsdjson.h"
#include <exception>
#include <set>
#include <openssl/sha.h>
namespace {
bool https(const std::string& value){return value.size()>=9&&value.size()<=1024&&value.substr(0,8)=="https://"&&value.find_first_of("?#@ \\<>\r\n\t")==std::string::npos;}
LLSD error(const std::string& message){LLSD result;result["error"]=message;return result;}
std::shared_ptr<LLCore::HttpOptions> options(){auto o=std::make_shared<LLCore::HttpOptions>();o->setTimeout(15);o->setTransferTimeout(30);o->setRetries(0);o->setUseRetryAfter(false);o->setSSLVerifyPeer(true);o->setSSLVerifyHost(true);o->setFollowRedirects(false);return o;}
std::string cachePath(){return gDirUtilp->getExpandedFilename(LL_PATH_CACHE,"aelo-shop-catalog-"+AurexaShopAPI::sha256(AurexaShopAPI::endpoint())+".json");}
}
std::string AurexaShopAPI::endpoint(){std::string value=gSavedSettings.getString("AurexaShopURL");LLStringUtil::trim(value);if(value.empty())value="https://shop.aeloviewer.com";if(value.find("://")==std::string::npos)value="https://"+value;while(!value.empty()&&value.back()=='/')value.pop_back();return https(value)?value:"";}
std::string AurexaShopAPI::filed(const std::string& base){return base=="https://shop.aeloviewer.com"?"https://decoration-shop-production-94e1.up.railway.app":base;}
std::string AurexaShopAPI::sha256(const std::string& value){unsigned char bytes[SHA256_DIGEST_LENGTH];SHA256(reinterpret_cast<const unsigned char*>(value.data()),value.size(),bytes);static const char hex[]="0123456789abcdef";std::string result;for(auto b:bytes){result.push_back(hex[b>>4]);result.push_back(hex[b&15]);}return result;}
std::string AurexaShopAPI::challenge(const std::string& value){unsigned char bytes[SHA256_DIGEST_LENGTH];SHA256(reinterpret_cast<const unsigned char*>(value.data()),value.size(),bytes);auto result=LLBase64::encode(bytes,SHA256_DIGEST_LENGTH);for(char& c:result){if(c=='+')c='-';if(c=='/')c='_';}while(!result.empty()&&result.back()=='=')result.pop_back();return result;}
bool AurexaShopAPI::validCatalog(const LLSD& data){if(!data["items"].isArray()||data["items"].size()>2048)return false;std::set<std::string> ids;for(const auto& item:llsd::inArray(data["items"])){const auto id=item["id"].asString();if(id.empty()||id.size()>96||id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=std::string::npos||!ids.insert(id).second||item["name"].asString().size()>160||!item["price"].isInteger()||item["price"].asInteger()<0||item["price"].asInteger()>100000)return false;}return true;}
bool AurexaShopAPI::validAccount(const LLSD& data,const std::string& avatar){if(data["avatar"].asString()!=avatar||!data["owned"].isArray()||data["owned"].size()>2048)return false;for(const auto& value:llsd::inArray(data["owned"]))if(!value.isString()||value.asString().size()>96)return false;return true;}
void AurexaShopAPI::request(const std::string& base,const std::string& path,const std::string& token,const LLSD& body,Done done){
 if(!https(base)||path.empty()||path.front()!='/'||path.substr(0,2)=="//"||path.find_first_of("\r\n\\#")!=std::string::npos||token.size()>256||token.find_first_of("\r\n")!=std::string::npos){done(error("Invalid shop address or session."));return;}
 LLCoros::instance().launch("AeloShopAPI",[base,path,token,body,done](){
  LLSD result;
  try{
   auto a=std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloShopAPI",LLCore::HttpRequest::DEFAULT_POLICY_ID);
   auto h=std::make_shared<LLCore::HttpHeaders>();h->append("Accept","application/json");h->append("Content-Type","application/json");
   if(!token.empty())h->append("Authorization","Bearer "+token);
   auto http=std::make_shared<LLCore::HttpRequest>();
   const bool outfitPhoto=!body.isUndefined();
   if(outfitPhoto){
    // The JSON helper logs request bodies, including device proofs and photos.
    const auto json=boost::json::serialize(LlsdToJson(body));
    LLCore::BufferArray::ptr_t buffer(new LLCore::BufferArray);
    buffer->append(json.data(),json.size());
    result=a->postRawAndSuspend(http,base+path,buffer,options(),h);
   }else result=body.isUndefined()?a->getJsonAndSuspend(http,base+path,options(),h):a->postJsonAndSuspend(http,base+path,body,options(),h);
   const auto metadata=result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS];
   const auto status=LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(metadata);
   if(outfitPhoto&&status){
    const auto bytes=result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
    if(!bytes.empty()&&bytes.size()<=4*1024*1024){
     boost::system::error_code ec;
     const auto parsed=boost::json::parse(std::string(bytes.begin(),bytes.end()),ec);
     if(!ec&&parsed.is_object())result=LlsdFromJson(parsed);
    }
    result.erase(LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW);
   }
   // LLCore retains 5xx bodies only in metadata. Keep the backend's useful
   // service_offline message instead of losing it during adapter cleanup.
   if(!status&&!result.has("error")){
    const auto raw=metadata["error_body"].asString();
    if(!raw.empty()&&raw.size()<=8192){boost::system::error_code ec;const auto parsed=boost::json::parse(raw,ec);if(!ec&&parsed.is_object())result=LlsdFromJson(parsed);}
   }
   result.erase(LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS);result["http_status"]=status.isHttpStatus()?int(status.getType()):0;
   const LLSD& read=result;const auto detail=read["error"];
   if(detail.isMap()){result["error_code"]=detail["code"];result["error"]=detail["message"];}
   if(!status&&(!result.has("error")||result["error"].asString().empty()))result["error"]="Shop unavailable. A pending payment may still complete; do not pay again.";
  }catch(const LLCoros::Stop&){throw;}
  catch(const std::exception&){result=error("The shop request could not complete. Please check the shop status and retry.");}
  done(result);
 });
}
void AurexaShopAPI::image(const std::string& hash,Done done){
 if(hash.size()!=64||hash.find_first_not_of("0123456789abcdef")!=std::string::npos||endpoint().empty()){done(error("Invalid artwork reference."));return;}const auto base=endpoint();
 LLCoros::instance().launch("AeloShopImage",[base,hash,done](){auto a=std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloShopImage",LLCore::HttpRequest::DEFAULT_POLICY_ID);auto result=a->getRawAndSuspend(std::make_shared<LLCore::HttpRequest>(),base+"/assets/"+hash+".png",options());const auto status=LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);result.erase(LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS);const auto raw=result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();if(!status||raw.empty()||raw.size()>8*1024*1024||sha256(std::string(raw.begin(),raw.end()))!=hash){done(error("Artwork download failed validation. No upload was sent."));return;}result["image"]=raw;done(result);});
}
LLSD AurexaShopAPI::cachedCatalog(){auto value=AurexaRP::readJSON(cachePath(),4*1024*1024);return validCatalog(value)?value:LLSD();}
void AurexaShopAPI::previewImage(const std::string& base, const std::string& path, Done done)
{
    const bool sheet = AurexaShopPerf::themeSheet(path);
    const bool pack = path.starts_with("/previews/hudpack_") && path.size() <= 128 &&
        path.find_first_not_of("/abcdefghijklmnopqrstuvwxyz0123456789_.?=") == std::string::npos;
    if (!https(base) || (!pack && !sheet))
    {
        done(LLSD());
        return;
    }
    LLCoros::instance().launch("AeloHUDPreview", [base, path, done, sheet]() {
        LLSD bytes;
        try
        {
            auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloHUDPreview", LLCore::HttpRequest::DEFAULT_POLICY_ID);
            const auto result = adapter->getRawAndSuspend(std::make_shared<LLCore::HttpRequest>(), base + path, options());
            const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
            const auto& raw = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
            if (status && !raw.empty() && raw.size() <= AurexaShopPerf::previewLimit(sheet)) bytes = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW];
        }
        catch (const LLCoros::Stop&) { throw; }
        catch (const std::exception&) {}
        done(bytes);
    });
}
void AurexaShopAPI::cacheCatalog(const LLSD& data){if(validCatalog(data))AurexaRP::writeJSON(cachePath(),data);}
void AurexaShopAPI::storeImage(const std::string& base,const std::string& path,const std::string& token,Done done)
{
 if(!https(base)||!path.starts_with("/v1/store-builder/image/")||path.size()>180||
    path.find_first_not_of("/abcdefghijklmnopqrstuvwxyz0123456789_.?=-")!=std::string::npos||token.size()>256||token.find_first_of("\r\n")!=std::string::npos)
 {done(LLSD());return;}
 LLCoros::instance().launch("AeloStoreImage",[base,path,token,done]()
 {
  LLSD result;
  try{
   auto adapter=std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloStoreImage",LLCore::HttpRequest::DEFAULT_POLICY_ID);
   auto headers=std::make_shared<LLCore::HttpHeaders>();if(!token.empty())headers->append("Authorization","Bearer "+token);
   const auto response=adapter->getRawAndSuspend(std::make_shared<LLCore::HttpRequest>(),base+path,options(),headers);
   const auto status=LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(response[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
   const auto bytes=response[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
   if(status&&!bytes.empty()&&bytes.size()<=16*1024*1024)result["image"]=bytes;
  }catch(const LLCoros::Stop&){throw;}catch(const std::exception&){}
  done(result);
 });
}
namespace {
void catalogPage(const std::string& base,const std::string& cursor,LLSD accumulated,int pages,AurexaShopAPI::Done done){
 AurexaShopAPI::request(base,"/v1/catalog?limit=64"+(cursor.empty()?"":"&cursor="+cursor),"",LLSD(),[base,accumulated,pages,done](LLSD page) mutable {
  if(page.has("error")){done(page);return;}if(!AurexaShopAPI::validCatalog(page)||base!=AurexaShopAPI::endpoint()){LLSD error;error["error"]="Catalogue page failed validation.";done(error);return;}
  if(accumulated.isUndefined()){accumulated=page;accumulated["items"]=LLSD::emptyArray();}
  for(const auto& item:llsd::inArray(page["items"]))accumulated["items"].append(item);
  const auto next=page["next_cursor"].asString();if(!next.empty()){if(pages>=31||next.size()>6||next.find_first_not_of("0123456789")!=std::string::npos||page["items"].size()==0){LLSD error;error["error"]="Catalogue exceeds the page limit.";done(error);return;}catalogPage(base,next,accumulated,pages+1,done);return;}
  if(!AurexaShopAPI::validCatalog(accumulated)){LLSD error;error["error"]="Catalogue contains invalid or duplicate items.";done(error);return;}accumulated.erase("next_cursor");AurexaShopAPI::cacheCatalog(accumulated);done(accumulated);
 });
}
}
void AurexaShopAPI::catalog(Done done){catalogPage(endpoint(),"",LLSD(),0,done);}
