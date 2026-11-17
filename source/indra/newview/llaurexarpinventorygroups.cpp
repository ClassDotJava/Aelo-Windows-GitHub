/** Local Wardrobe & Vault name classification. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpinventorygroups.h"
#include "llstring.h"
#include <algorithm>

namespace RPInventory
{
namespace
{
bool boundary(char c)
{
    return c==' ' || c=='\t' || c=='_' || c=='-' || c=='[' || c==']' || c=='(' || c==')' || c=='/';
}

void trimSeparators(std::string& text)
{
    auto first=text.find_first_not_of(" \t-_");
    if (first==std::string::npos) { text.clear(); return; }
    const auto last=text.find_last_not_of(" \t-_");
    text=text.substr(first,last-first+1);
}

bool word(const std::string& value,const std::string& token)
{
    for (auto p=value.find(token);p!=std::string::npos;p=value.find(token,p+1))
        if ((p==0 || boundary(value[p-1])) && (p+token.size()==value.size() || boundary(value[p+token.size()]))) return true;
    return false;
}

Pack packFor(const std::string& value)
{
    if (word(value,"demo")) return Pack::Demo;
    if (word(value,"unpacker") || word(value,"unpack")) return Pack::Unpacker;
    if (word(value,"hud")) return Pack::Hud;
    if (word(value,"fatpack") || word(value,"fat pack")) return Pack::Fatpack;
    return Pack::Standard;
}

bool tokenMatches(const std::vector<std::string>& choices,const std::string& value)
{
    return std::any_of(choices.begin(),choices.end(),[&value](const auto& choice){return normalized(choice)==value;});
}

ProductName parse(std::string name,const PatternDictionary& dictionary)
{
    ProductName result;
    LLStringUtil::trim(name);
    if (name.empty()) return result;
    if (name.front()=='"' || name.front()=='[')
    {
        const auto end=name.find(name.front()=='"'?'"':']',1);
        if (end!=std::string::npos && end>1 && end<=41 && end+1<name.size())
        {
            const auto candidate=name.substr(1,end-1);
            const auto key=normalized(candidate);
            if (!key.empty() && packFor(key)==Pack::Standard
                && !tokenMatches(dictionary.fits,key) && !tokenMatches(dictionary.variants,key))
            {
                result.brand=candidate;
                result.explicitBrand=true;
                name.erase(0,end+1);
            }
        }
    }
    result.pack=packFor(normalized(name));
    // Strip only suffix tokens from the editable dictionary. Words in the body of
    // a product name can be colors or sizes without being variants.
    trimSeparators(name);
    for (int i=0;i<4 && !name.empty();++i)
    {
        const bool bracket=name.back()==']' || name.back()==')';
        const auto start=bracket?name.find_last_of(name.back()==']'?'[':'('):name.find_last_of(" -_");
        if (start==std::string::npos || start+1>=name.size()) break;
        const auto token=name.substr(start+1,name.size()-start-1-(bracket?1:0));
        const auto key=normalized(token);
        if (key.empty()) break;
        if (tokenMatches(dictionary.fits,key)) result.fit=token;
        else if (tokenMatches(dictionary.variants,key)) result.variant=token;
        else if (key=="fit" && bracket)
        {
            name.resize(start);
            trimSeparators(name);
            name+=" "+token;
            break;
        }
        else if (packFor(key)==Pack::Standard) break;
        name.resize(start);
        trimSeparators(name);
        if (name.size()>2 && (name.ends_with(" x") || name.ends_with(" X")))
        {
            name.resize(name.size()-2);
            trimSeparators(name);
        }
    }
    if (name.size()>=2) result.product=std::move(name);
    result.structured=!result.product.empty() && (result.explicitBrand || !result.variant.empty() || !result.fit.empty());
    return result;
}

std::string typeFor(const std::string& type,const std::string& name)
{
    if (type=="animatn" || type=="animation") return "Animations";
    if (type=="clothing") return "Clothing";
    if (type=="texture") return "Textures";
    if (type=="notecard") return "Notecards";
    if (type=="sound") return "Sounds";
    if (type=="gesture") return "Gestures";
    if (type=="object" || type=="bodypart")
    {
        if (word(name,"hair")) return "Hair";
        if (word(name,"head")) return "Heads";
        if (word(name,"body") || word(name,"bodies")) return "Bodies";
        if (word(name,"decor") || word(name,"furniture")) return "Decor";
        if (type=="bodypart") return "Body Parts";
        if (word(name,"dress") || word(name,"shirt") || word(name,"pants") || word(name,"jacket") ||
            word(name,"top") || word(name,"jeans") || word(name,"skirt") || word(name,"tee")) return "Clothing";
        return "Objects";
    }
    return type.empty()?"Other":type;
}
}

PatternDictionary PatternDictionary::defaults()
{
    return {{"Legacy","Maitreya","Lara","LaraX","Reborn","Kupra","Belleza","Jake","Gianni","Signature","Kario","Waifu","Lelutka","Genus"},
        {"XXS","XS","S","M","L","XL","XXL","J","K","Black","White","Red","Blue","Green","Pink","Grey","Gray","Beige",
        "Brown","Purple","Silver","Gold","Ink","Chalk","Oat","Ash","Olive","Cream"}};
}

std::string normalized(std::string value)
{
    LLStringUtil::trim(value);
    LLStringUtil::toLower(value);
    return value;
}

std::vector<std::string> patternTokens(const std::string& text)
{
    std::vector<std::string> result;
    size_t start=0;
    while (start<text.size() && result.size()<100)
    {
        const auto end=text.find_first_of(",\n\r",start);
        auto token=normalized(text.substr(start,end==std::string::npos?end:end-start));
        if (!token.empty() && token.size()<=32 && std::find(result.begin(),result.end(),token)==result.end())
            result.push_back(std::move(token));
        if (end==std::string::npos) break;
        start=end+1;
    }
    return result;
}

std::string patternText(const std::vector<std::string>& tokens)
{
    std::string result;
    for (const auto& token : tokens)
    {
        if (!result.empty()) result+=", ";
        result+=token;
    }
    return result;
}

ProductName classifyProduct(const std::string& name,const std::string& folder,const std::string& assetType,
    const PatternDictionary& dictionary)
{
    auto item=parse(name,dictionary);
    const auto parent=parse(folder,dictionary);
    if (item.brand.empty() && parent.explicitBrand) item.brand=parent.brand;
    if (item.fit.empty()) item.fit=parent.fit;
    item.type=typeFor(normalized(assetType),normalized(name+" "+folder));
    const auto rawType=normalized(assetType);
    const bool helper=item.pack==Pack::Demo || item.pack==Pack::Unpacker || item.pack==Pack::Hud;
    if (rawType=="object" && helper) item.type=item.pack==Pack::Demo?"Demos":item.pack==Pack::Hud?"HUDs":"Unpackers";
    if (!item.structured && !helper && parent.structured
        && normalized(item.product)==normalized(parent.product) && !item.product.empty()) item.structured=true;
    if (item.product.empty()) item.product=name;
    return item;
}

std::string ProductName::smartLabel() const
{
    if (brand.empty() || product.empty()) return {};
    return brand+" · "+product+(fit.empty()?std::string():" · "+fit);
}

std::string ProductName::groupKey(const LLUUID& creator) const
{
    if (creator.isNull() || brand.empty() || !structured || pack==Pack::Demo || pack==Pack::Hud || pack==Pack::Unpacker) return {};
    return creator.asString()+"\n"+normalized(brand)+"\n"+normalized(type)+"\n"+normalized(fit);
}

std::string ProductName::productKey(const LLUUID& creator) const
{
    if (!structured || creator.isNull() || brand.empty() || product.empty() || pack==Pack::Demo
        || pack==Pack::Hud || pack==Pack::Unpacker) return {};
    return creator.asString()+"\n"+normalized(brand)+"\n"+normalized(type)+"\n"+normalized(product);
}
}
