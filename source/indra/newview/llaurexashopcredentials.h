/** Shop credentials belong in the operating system vault. LGPL-2.1-only. */
#pragma once
#include <string>
namespace AurexaShopCredentials {
std::string get(const std::string& key);
bool put(const std::string& key,const std::string& value);
bool erase(const std::string& key);
bool persistent();
}
