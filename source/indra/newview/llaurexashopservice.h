#pragma once
#include "lluuid.h"
#include <string>
class LLMessageSystem;
namespace AurexaShopService {
void update();void shutdown();void setCredential(const std::string&);
bool instantMessage(const LLUUID& sender,const std::string& message,bool group,int dialog);
void money(LLMessageSystem*);std::string status();
}
