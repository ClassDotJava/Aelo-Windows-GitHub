/** Own-item corroboration and cooldown rules. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>
namespace AurexaRPFoodPolicy {
inline bool clickToEat(std::string_view mode, bool scripted, bool control)
{
    if (mode == "touch") return false;
    return mode == "eat" || control || (mode == "auto" && !scripted);
}
inline bool trashEligible(bool requested, bool consented, bool sameRegion, bool detached,
    bool ownedInventoryItem, bool trashHasSpace)
{
    return requested && consented && sameRegion && detached && ownedInventoryItem && trashHasSpace;
}
inline bool allowed(bool own,bool matched,bool manual,bool animation,bool itemMessage,double age,double cooldown){return own&&matched&&(manual||animation||itemMessage)&&!std::isnan(age)&&age>=std::clamp(cooldown,15.,3600.);}
inline bool signal(std::string text,const std::vector<std::string>& phrases){
 for(char& c:text)c=char(std::tolower(static_cast<unsigned char>(c)));
 for(const auto& phrase:phrases){if(phrase.empty()||phrase.size()>80)continue;size_t at=text.find(phrase);while(at!=std::string::npos){const size_t end=at+phrase.size();if((at==0||!std::isalnum(static_cast<unsigned char>(text[at-1])))&&(end==text.size()||!std::isalnum(static_cast<unsigned char>(text[end]))))return true;at=text.find(phrase,at+1);}}return false;
}
}
