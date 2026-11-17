/** Aelo experimental RLV subset. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_RLV_POLICY_H
#define LL_AUREXA_RLV_POLICY_H
#include <algorithm>
#include <charconv>
#include <cctype>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>
namespace AurexaRLVPolicy {
inline const std::set<std::string>& supported() {
    static const std::set<std::string> names = {"unsit", "fly", "tploc", "tplm", "tplure", "sendchat", "recvchat"};
    return names;
}
struct Command { std::string name, option, param; bool valid = false; };
enum class Effect { None, Restrict, Release };
inline Command parse(std::string text) {
    Command c;
    if (text.empty() || text.size() > 512 || text.find_first_of(" \t\r\n@") != std::string::npos) return c;
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
    if (text=="clear") { c.name="clear";c.valid=true;return c; }
    const auto eq = text.find('=');
    if (eq == std::string::npos || text.find('=',eq+1) != std::string::npos) return c;
    auto lhs=text.substr(0,eq); auto colon=lhs.find(':');
    c.name=lhs.substr(0,colon); c.option=colon==std::string::npos?"":lhs.substr(colon+1); c.param=text.substr(eq+1);
    c.valid=!c.name.empty(); return c;
}
inline bool channel(const std::string& s, int& result) {
    if (s.empty()) return false;
    auto p=std::from_chars(s.data(),s.data()+s.size(),result);
    return p.ec==std::errc() && p.ptr==s.data()+s.size() && result!=0;
}
inline Effect effect(const Command& command)
{
    if (!command.valid || !command.option.empty()) return Effect::None;
    if (command.name == "clear") return Effect::Release;
    if (!supported().count(command.name)) return Effect::None;
    if (command.param == "n" || command.param == "add") return Effect::Restrict;
    if (command.param == "y" || command.param == "rem") return Effect::Release;
    return Effect::None;
}
inline std::optional<std::string> commandList(const std::string& options)
{
    const auto first = options.find(';');
    const auto second = first == std::string::npos ? first : options.find(';', first + 1);
    const auto filter = options.substr(0, first);
    const auto type = first == std::string::npos ? std::string() :
        options.substr(first + 1, second == std::string::npos ? second : second - first - 1);
    const bool any = type.empty() || type == "any";
    if (!any && type != "add" && type != "reply" && type != "force") return std::nullopt;
    const auto separator = second == std::string::npos ? ";" : options.substr(second + 1);
    std::string result;
    auto append = [&](const std::string& name)
    {
        if (name.find(filter) == std::string::npos) return;
        if (!result.empty()) result += separator;
        result += name;
    };
    if (any || type == "add")
        for (const auto& name : supported()) append(name);
    if (any || type == "reply")
        for (const char* name : {"getcommand", "getstatus", "getstatusall", "version", "versionnew", "versionnum"})
            append(name);
    if (any) append("clear");
    return result;
}
inline bool emote(const std::string& text) {
    return text.rfind("/me ",0)==0 || text.rfind("/me'",0)==0;
}
inline std::string restrictedChat(const std::string& text) {
    if(text.empty() || text[0]!='/' || text.find_first_of("()\"-*=_^")!=std::string::npos) return "";
    // Count UTF-8 characters, not bytes, so truncation cannot corrupt a glyph.
    const size_t limit=emote(text)?30:15; size_t i=0,count=0;
    while(i<text.size() && count<limit && text[i]!='.') {
        ++i; while(i<text.size() && ((unsigned char)text[i]&0xc0)==0x80) ++i; ++count;
    }
    return text.substr(0,i);
}
class State {
public:
    std::map<std::string,std::set<std::string>> rules;
    bool change(const std::string& source,const Command& c) {
        if (!c.valid || !c.option.empty() || !supported().count(c.name)) return false;
        if (c.param=="n" || c.param=="add") {
            if (!rules.count(source) && rules.size()>=128) return false;
            rules[source].insert(c.name); return true;
        }
        if (c.param=="y" || c.param=="rem") {
            auto it=rules.find(source);
            if(it!=rules.end()) { it->second.erase(c.name); if(it->second.empty()) rules.erase(it); }
            return true;
        }
        return false;
    }
    void clear(const std::string& source,const std::string& filter="") {
        auto it=rules.find(source); if(it==rules.end()) return;
        for(auto r=it->second.begin();r!=it->second.end();) {
            if(r->find(filter)!=std::string::npos) r=it->second.erase(r); else ++r;
        }
        if(it->second.empty()) rules.erase(it);
    }
    bool blocked(const std::string& name) const {
        for(const auto& [source,list]:rules) if(list.count(name)) return true;
        return false;
    }
    std::string status(const std::string& source,const std::string& filter="",const std::string& sep="/") const {
        std::string out;
        for(const auto& [id,list]:rules) if(source.empty() || source==id)
            for(const auto& rule:list) if(rule.find(filter)!=std::string::npos) out+=(sep.empty()?"/":sep)+rule;
        return out;
    }
};
}
#endif
