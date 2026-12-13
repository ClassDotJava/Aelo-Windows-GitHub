/** Asynchronous same-origin shop transport; no SL credentials. LGPL-2.1-only. */
#pragma once
#include "llsd.h"
#include <functional>
#include <string>
namespace AurexaShopAPI {
using Done=std::function<void(LLSD)>;
std::string endpoint();
// What the viewer keeps for a shop (sign-ins, receipts) is filed under its first
// address, so moving to a new address loses nothing.
std::string filed(const std::string& base);
std::string sha256(const std::string&);std::string challenge(const std::string&);
bool validCatalog(const LLSD&);bool validAccount(const LLSD&,const std::string& avatar);
void request(const std::string& base,const std::string& path,const std::string& token,const LLSD& body,Done);
void image(const std::string& hash,Done);
void previewImage(const std::string& base,const std::string& path,Done);
void storeImage(const std::string& base,const std::string& path,const std::string& token,Done);
LLSD cachedCatalog();void cacheCatalog(const LLSD&);
void catalog(Done);
}
