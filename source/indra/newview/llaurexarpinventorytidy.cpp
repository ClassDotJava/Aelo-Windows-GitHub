/** Local Vault review, rules and history. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpinventorytidy.h"
#include "llfile.h"
#include "llsdserialize.h"
#include "llsdutil.h"

namespace RPInventory
{
namespace
{
constexpr size_t ruleLimit=2048, reviewLimit=4096, historyLimit=12, rowLimit=tidyHistoryRowLimit;

}

LLSD TidyState::exportRules() const
{
    LLSD out;
    out["version"]=1;
    out["rules"]=LLSD::emptyArray();
    for (const auto& [key,rule] : rules)
        out["rules"].append(LLSD().with("match",key).with("label",rule.label)
            .with("folder",rule.folder).with("paused",rule.paused));
    return out;
}

bool TidyState::importRules(const LLSD& data,bool replace)
{
    if (data["version"].asInteger()!=1 || !data["rules"].isArray()
        || size_t(data["rules"].size())>ruleLimit) return false;
    auto merged=replace?std::map<std::string,TidyRule>():rules;
    for (const auto& value : llsd::inArray(data["rules"]))
    {
        const auto key=value["match"].asString();
        const auto label=value["label"].asString();
        const auto folder=value["folder"].asUUID();
        const auto end=key.find('\n');
        if (key.size()>420 || end!=36 || LLUUID(key.substr(0,end)).isNull() || label.empty()
            || label.size()>180 || folder.isNull()) return false;
        merged[key]={label,folder,!replace || value["paused"].asBoolean()};
        if (merged.size()>ruleLimit) return false;
    }
    rules=std::move(merged);
    return true;
}

void TidyState::load(const LLSD& state,const LLUUID& owner,const LLUUID& root)
{
    *this={};
    if (owner.isNull() || root.isNull() || state["owner"].asUUID()!=owner || state["root"].asUUID()!=root) return;
    autopilot=state["autopilot"].asBoolean();
    collapse=!state.has("collapse") || state["collapse"].asBoolean();
    if (state.has("rail")) rail=llclamp(state["rail"].asInteger(),168,226);
    if (state.has("fits")) patterns.fits=patternTokens(state["fits"].asString());
    if (state.has("variants")) patterns.variants=patternTokens(state["variants"].asString());
    importRules(state["rule_data"],true);
    for (const auto& [key,value] : llsd::inMap(state["reviewed"]))
    {
        if (reviewed.size()>=reviewLimit) break;
        if (key.size()<=420 && value.isString() && value.asString().size()<=80) reviewed.emplace(key,value.asString());
    }
    size_t rows=0;
    for (const auto& saved : llsd::inArray(state["history"]))
    {
        if (history.size()>=historyLimit) break;
        TidyHistory batch;
        batch.label=utf8str_truncate(saved["label"].asString(),180);
        batch.rule=utf8str_truncate(saved["rule"].asString(),420);
        batch.review=utf8str_truncate(saved["review"].asString(),480);
        batch.id=saved["id"].asUUID();
        if (batch.id.isNull()) batch.id.generate();
        batch.undone=saved["undone"].asBoolean();
        batch.plan.owner=owner;
        batch.plan.root=root;
        batch.plan.trash=saved["trash"].asBoolean();
        for (const auto& row : llsd::inArray(saved["moves"]))
        {
            if (++rows>rowLimit) return;
            const auto id=row[0].asUUID(), from=row[1].asUUID(), to=row[2].asUUID();
            if (id.notNull() && from.notNull() && to.notNull())
                batch.plan.moves.push_back({id,from,to,row[3].asBoolean(),row[4].asUUID()});
        }
        for (const auto& row : llsd::inArray(saved["tags"]))
        {
            if (++rows>rowLimit) return;
            if (const auto id=row[0].asUUID();id.notNull())
                batch.tags.push_back({id,utf8str_truncate(row[1].asString(),128),utf8str_truncate(row[2].asString(),128)});
        }
        if (!batch.plan.moves.empty() || !batch.tags.empty()) history.push_back(std::move(batch));
    }
}

LLSD TidyState::save(const LLUUID& owner,const LLUUID& root) const
{
    LLSD out;
    out["owner"]=owner;
    out["root"]=root;
    out["autopilot"]=autopilot;
    out["collapse"]=collapse;
    out["rail"]=rail;
    out["fits"]=patternText(patterns.fits);
    out["variants"]=patternText(patterns.variants);
    out["rule_data"]=exportRules();
    for (const auto& [key,stamp] : reviewed) out["reviewed"][key]=stamp;
    out["history"]=LLSD::emptyArray();
    for (const auto& batch : history)
    {
        LLSD saved;
        saved["label"]=batch.label;
        saved["rule"]=batch.rule;
        saved["review"]=batch.review;
        saved["id"]=batch.id;
        saved["undone"]=batch.undone;
        saved["trash"]=batch.plan.trash;
        for (const auto& row : batch.plan.moves)
            saved["moves"].append(LLSD::emptyArray().append(row.item).append(row.from).append(row.to).append(row.category).append(row.keep));
        for (const auto& row : batch.tags)
            saved["tags"].append(LLSD::emptyArray().append(row.item).append(row.before).append(row.after));
        out["history"].append(saved);
    }
    return out;
}

void TidyState::record(TidyHistory batch)
{
    if (batch.plan.moves.empty() && batch.tags.empty()) return;
    if (batch.id.isNull()) batch.id.generate();
    history.push_back(std::move(batch));
    size_t rows=0;
    size_t keep=0;
    for (auto it=history.rbegin();it!=history.rend() && keep<historyLimit;++it)
    {
        rows+=it->plan.moves.size()+it->tags.size();
        if (rows>rowLimit && keep) break;
        ++keep;
    }
    history.erase(history.begin(),history.end()-keep);
}

LLSD readTidyJournal(const std::string& path)
{
    if (path.empty()) return {};
    llifstream stream(path,std::ios::binary|std::ios::ate);
    if (!stream) return {};
    const auto bytes=stream.tellg();
    if (bytes<=0 || bytes>64*1024*1024) return {};
    stream.seekg(0);
    LLSD result;
    if (LLSDSerialize::fromBinary(result,stream,llssize(bytes),16)<=0 || !result.isMap()) return {};
    return result;
}

void writeTidyJournal(const std::string& path,const LLSD& state)
{
    if (path.empty()) return;
    LLUUID id;
    id.generate();
    const auto temporary=path+"."+id.asString()+".tmp";
    llofstream stream(temporary,std::ios::binary|std::ios::trunc);
    if (!stream) return;
    LLSDSerialize::toBinary(state,stream);
    stream.close();
    if (!stream || LLFile::rename(temporary,path)!=0) LLFile::remove(temporary);
}
}
