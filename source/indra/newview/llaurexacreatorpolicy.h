/** Aelo creator input policies. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <string>
#include <cmath>
#include <vector>
namespace AurexaCreatorPolicy {
// Expand template tokens only; token-looking text in existing names is literal.
inline std::string rename(const std::string& pattern,const std::string& original,int number)
{
 std::string result;
 for(size_t i=0;i<pattern.size();) {
    if(pattern.compare(i,6,"{name}")==0){result+=original;i+=6;}
    else if(pattern.compare(i,3,"{n}")==0){result+=std::to_string(number);i+=3;}
    else result+=pattern[i++];
 }
 return result;
}
inline std::vector<float> aligned(const std::vector<float>& sorted, bool spacing) {
 if(sorted.size()<2)return sorted;
 float mean=0.f;for(float value:sorted)mean+=value/static_cast<float>(sorted.size());
 std::vector<float> result(sorted.size(),mean);
 if(spacing) for(size_t i=0;i<result.size();++i)result[i]=sorted.front()+(sorted.back()-sorted.front())*static_cast<float>(i)/static_cast<float>(result.size()-1);
 return result;
}
inline bool validName(const std::string& name) {
 if(name.empty()||name.size()>63)return false;
 for(unsigned char c:name)if(c<32||c==127)return false;
 return name.find_first_not_of(' ')!=std::string::npos;
}
inline bool validCamera(double distance,double fov) {
 return std::isfinite(distance)&&distance<=256.0&&distance>=0.0&&std::isfinite(fov)&&fov>0.01&&fov<3.14;
}
}
