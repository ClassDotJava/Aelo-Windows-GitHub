/** Asynchronous same-origin shop transport; no SL credentials. LGPL-2.1-only. */
#pragma once
#include "llsd.h"
#include <functional>
#include <string>
namespace AurexaShopAPI {
using Done=std::function<void(LLSD)>;
std::string endpoint();std::string sha256(const std::string&);std::string challenge(const std::string&);
bool validCatalog(const LLSD&);bool validAccount(const LLSD&,const std::string& avatar);
void request(const std::string& base,const std::string& path,const std::string& token,const LLSD& body,Done);
void image(const std::string& hash,Done);
void previewImage(const std::string& base,const std::string& path,Done);
void storeImage(const std::string& base,const std::string& path,const std::string& token,Done);
LLSD cachedCatalog();void cacheCatalog(const LLSD&);
void catalog(Done);
}
