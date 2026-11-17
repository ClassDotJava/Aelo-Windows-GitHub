/** No credentials are written to settings or files. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexashopcredentials.h"
#include <map>
#if LL_WINDOWS
#include <windows.h>
#include <wincred.h>
#elif LL_DARWIN
#include <Security/Security.h>
#include <CoreFoundation/CoreFoundation.h>
void aurexaShopKeychainContext(CFMutableDictionaryRef);
#endif
namespace {std::map<std::string,std::string> memory;
#if LL_WINDOWS
std::wstring wide(const std::string& s){const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);std::wstring result(n,L'\0');if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),result.data(),n);return result;}
#elif LL_DARWIN
CFMutableDictionaryRef query(const std::string& key){auto q=CFDictionaryCreateMutable(nullptr,0,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);auto account=CFStringCreateWithBytes(nullptr,reinterpret_cast<const UInt8*>(key.data()),key.size(),kCFStringEncodingUTF8,false);CFDictionarySetValue(q,kSecClass,kSecClassGenericPassword);CFDictionarySetValue(q,kSecAttrService,CFSTR("Aelo Decoration Shop"));CFDictionarySetValue(q,kSecAttrAccount,account);aurexaShopKeychainContext(q);CFRelease(account);return q;}
#endif
}
bool AurexaShopCredentials::persistent(){
#if LL_WINDOWS || LL_DARWIN
 return true;
#else
 return false;
#endif
}
std::string AurexaShopCredentials::get(const std::string& key){
 if(key.empty()||key.size()>1600)return "";
#if LL_WINDOWS
 auto target=wide("AeloShop/"+key);PCREDENTIALW credential=nullptr;if(!CredReadW(target.c_str(),CRED_TYPE_GENERIC,0,&credential))return "";std::string result;if(credential->CredentialBlobSize<=4096)result.assign(reinterpret_cast<char*>(credential->CredentialBlob),credential->CredentialBlobSize);CredFree(credential);return result;
#elif LL_DARWIN
 auto q=query(key);CFDictionarySetValue(q,kSecReturnData,kCFBooleanTrue);CFDictionarySetValue(q,kSecMatchLimit,kSecMatchLimitOne);CFTypeRef result=nullptr;const auto status=SecItemCopyMatching(q,&result);CFRelease(q);if(status!=errSecSuccess||!result)return "";std::string value;if(CFGetTypeID(result)==CFDataGetTypeID()){auto d=static_cast<CFDataRef>(result);if(CFDataGetLength(d)<=4096)value.assign(reinterpret_cast<const char*>(CFDataGetBytePtr(d)),CFDataGetLength(d));}CFRelease(result);return value;
#else
 auto found=memory.find(key);return found==memory.end()?"":found->second;
#endif
}
bool AurexaShopCredentials::put(const std::string& key,const std::string& value){
 if(key.empty()||key.size()>1600||value.size()>4096)return false;if(value.empty())return erase(key);
#if LL_WINDOWS
 if(value.size()>CRED_MAX_CREDENTIAL_BLOB_SIZE)return false;auto target=wide("AeloShop/"+key);CREDENTIALW c={};c.Type=CRED_TYPE_GENERIC;c.TargetName=target.data();c.CredentialBlobSize=DWORD(value.size());c.CredentialBlob=reinterpret_cast<LPBYTE>(const_cast<char*>(value.data()));c.Persist=CRED_PERSIST_LOCAL_MACHINE;return CredWriteW(&c,0)!=0;
#elif LL_DARWIN
 auto q=query(key);auto d=CFDataCreate(nullptr,reinterpret_cast<const UInt8*>(value.data()),value.size());auto attributes=CFDictionaryCreateMutable(nullptr,0,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);CFDictionarySetValue(attributes,kSecValueData,d);auto status=SecItemUpdate(q,attributes);if(status==errSecItemNotFound){CFDictionarySetValue(q,kSecValueData,d);CFDictionarySetValue(q,kSecAttrAccessible,kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly);status=SecItemAdd(q,nullptr);}CFRelease(attributes);CFRelease(d);CFRelease(q);return status==errSecSuccess;
#else
 memory[key]=value;return false; // Caller reports session-only persistence.
#endif
}
bool AurexaShopCredentials::erase(const std::string& key){
 memory.erase(key);
#if LL_WINDOWS
 auto target=wide("AeloShop/"+key);return CredDeleteW(target.c_str(),CRED_TYPE_GENERIC,0)!=0||GetLastError()==ERROR_NOT_FOUND;
#elif LL_DARWIN
 auto q=query(key);auto status=SecItemDelete(q);CFRelease(q);return status==errSecSuccess||status==errSecItemNotFound;
#else
 return true;
#endif
}
