#pragma once
#include "llsd.h"
#include <string>
#include <functional>
namespace AurexaShopAccount {
void update();void shutdown();void connect(bool create=false);void disconnect();void refresh();void registerUI();
std::string token();std::string status();LLSD account();LLSD capabilities();bool linked();bool owns(const std::string&);bool adopt(const std::string&);
void sendProof(const std::string& service,const std::string& code,std::function<void(LLSD)> done={});
void buy(const std::string& item);void claim(const std::string& item);void payOrder(const LLSD&,bool confirm,std::function<void(LLSD)> done={});
}
