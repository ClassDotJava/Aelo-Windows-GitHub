#pragma once
#include <string>
#include <functional>
namespace AurexaShopUpload {
void registerUI();void open(const std::string& stage);
void confirmCosts(int grid,int listing,const std::string& name,std::function<void()> action,std::function<void()> cancel={});
}
