/** Shape import validation; independent of inventory and rendering. LGPL-2.1-only. */
#pragma once
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <algorithm>
namespace AurexaShapeImport {
struct Parameter {int id;float value;bool shape;float minimum,maximum;};
inline bool allowedDocument(const std::string& xml){
 return !xml.empty()&&xml.size()<=1024*1024&&xml.find("<!DOCTYPE")==std::string::npos&&xml.find("<!ENTITY")==std::string::npos;
}
inline bool validate(const std::vector<Parameter>& entries,std::map<int,float>& output,int& ignored,std::string& error){
 output.clear();ignored=0;error.clear();std::map<int,float> ready;std::set<int> seen;
 if(entries.size()>4096){error="Too many XML parameters. Nothing was imported.";return false;}
 for(const auto& p:entries){
  if(!std::isfinite(p.value)||!seen.insert(p.id).second){error="Invalid or duplicate parameter values. Nothing was imported.";return false;}
  if(!p.shape){++ignored;continue;}
  if(!std::isfinite(p.minimum)||!std::isfinite(p.maximum)||p.minimum>p.maximum||p.value<p.minimum-.0001f||p.value>p.maximum+.0001f){
   error="A shape value is outside its native parameter range. Percentage-value XML is not supported.";return false;
  }
  ready[p.id]=std::clamp(p.value,p.minimum,p.maximum);
 }
 if(ready.empty()){error="This XML contains no supported editable shape parameters.";return false;}
 output=std::move(ready);return true;
}
}
