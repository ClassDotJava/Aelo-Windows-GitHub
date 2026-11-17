/** Local Vault review, rules and history. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaurexarpinventorybatch.h"
#include "llaurexarpinventorygroups.h"
#include "llsd.h"
#include <map>

namespace RPInventory
{
inline constexpr size_t tidyHistoryRowLimit=120000;

struct SmartGroup
{
    std::string key,title,brand,type,fit,subtitle;
    LLUUID creator;
    std::vector<Move> members;
    size_t products=0;
    U64 signature=0;
    bool high=false, splitOnly=false, mixedBrand=false;
};

struct TidyRule
{
    std::string label;
    LLUUID folder;
    bool paused=false;
};

struct TagChange
{
    LLUUID item;
    std::string before, after;
};

struct TidyHistory
{
    std::string label, rule, review;
    LLUUID id;
    bool undone=false;
    MovePlan plan;
    std::vector<TagChange> tags;
};

struct TidyState
{
    PatternDictionary patterns=PatternDictionary::defaults();
    std::map<std::string,TidyRule> rules;
    std::map<std::string,std::string> reviewed;
    std::vector<TidyHistory> history;
    bool autopilot=false, collapse=true;
    S32 rail=192;

    void load(const LLSD& state,const LLUUID& owner,const LLUUID& root);
    LLSD save(const LLUUID& owner,const LLUUID& root) const;
    void record(TidyHistory batch);
    LLSD exportRules() const;
    bool importRules(const LLSD& data,bool replace);
};

LLSD readTidyJournal(const std::string& path);
void writeTidyJournal(const std::string& path,const LLSD& state);
}
