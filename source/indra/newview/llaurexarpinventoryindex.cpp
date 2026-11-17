/** Private inventory search index. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpinventoryindex.h"
#include "llstring.h"
#include <algorithm>
#include <utility>

namespace RPInventory
{
void Index::update(std::vector<Entry> entries, std::vector<Folder> folders, const std::vector<LLUUID>& removed)
{
    for (const auto& id : removed)
    {
        mEntries.erase(id);
        mProducts.erase(id);
        if (mFolders.erase(id)) { mProducts.clear(); mFolderProducts.clear(); }
    }
    for (auto& entry : entries)
    {
        entry.searchName=normalized(entry.name);
        entry.type=normalized(entry.type);
        mProducts.erase(entry.id);
        mEntries.insert_or_assign(entry.id, std::move(entry));
    }
    for (auto& folder : folders)
    {
        folder.searchName=normalized(folder.name);
        const auto old=mFolders.find(folder.id);
        if (old!=mFolders.end() && (old->second.name!=folder.name || old->second.parent!=folder.parent))
            mProducts.clear();
        mFolderProducts.erase(folder.id);
        mFolders.insert_or_assign(folder.id,std::move(folder));
    }
}

const ProductName& Index::folderProduct(const LLUUID& id)
{
    if (const auto found=mFolderProducts.find(id);found!=mFolderProducts.end()) return found->second;
    const auto folder=mFolders.find(id);
    return mFolderProducts.emplace(id,classifyProduct(folder==mFolders.end()?std::string():folder->second.name,
        {},{},mPatterns)).first->second;
}

const ProductName& Index::product(const Entry& entry)
{
    if (const auto found=mProducts.find(entry.id);found!=mProducts.end()) return found->second;
    auto id=entry.folder;
    const Folder* source=nullptr;
    for (int depth=0;depth<12 && id.notNull();++depth)
    {
        const auto folder=mFolders.find(id);
        if (folder==mFolders.end()) break;
        if (!source || folderProduct(id).explicitBrand) source=&folder->second;
        if (folderProduct(id).explicitBrand) break;
        id=folder->second.parent;
    }
    return mProducts.emplace(entry.id,classifyProduct(entry.name,source?source->name:std::string(),entry.type,mPatterns)).first->second;
}

void Index::scan(const Query& query,Matches& result)
{
    result.scannedReady=true;
    std::unordered_map<std::string,size_t> groups;
    std::unordered_map<std::string,const Entry*> duplicates;
    std::unordered_set<std::string> products;
    std::unordered_map<std::string,std::unordered_set<std::string>> groupProducts;
    std::unordered_set<LLUUID> creators,organized;
    std::unordered_map<std::string,LLUUID> brandOwner;
    std::unordered_set<std::string> mixed;
    std::unordered_map<LLUUID,size_t> direct;
    for (const auto& [id,folder] : mFolders)
    {
        if (id!=query.root) ++direct[folder.parent];
        if (folder.parent==query.root && folder.ordinary && folder.searchName=="wardrobe & vault") organized.insert(id);
    }
    auto within=[&](LLUUID folder,const auto& contains,int minDepth=0)
    {
        for (int depth=0;depth<128 && folder.notNull();++depth)
        {
            if (depth>=minDepth && contains(folder)) return true;
            const auto parent=mFolders.find(folder);
            if (parent==mFolders.end()) break;
            folder=parent->second.parent;
        }
        return false;
    };
    auto inScope=[&](const LLUUID& folder)
    {
        return query.tidyFolder.isNull() || within(folder,[&](const auto& id){return id==query.tidyFolder;});
    };
    auto group=[&](const std::string& key)->SmartGroup&
    {
        auto [it,added]=groups.emplace(key,result.tidyGroups.size());
        if (added) { result.tidyGroups.emplace_back(); result.tidyGroups.back().key=key; }
        return result.tidyGroups[it->second];
    };
    for (const auto& [id,entry] : mEntries)
    {
        ++direct[entry.folder];
        if (!inScope(entry.folder) || (query.tidyInbox && !entry.inbox && !query.pending.count(id))) continue;
        ++result.scanned;
        const auto& name=product(entry);
        if (query.cleanup)
        {
            if (entry.link)
            {
                if (query.complete && entry.broken)
                {
                    auto& row=group("cleanup:links");
                    row.title="Broken links";
                    row.members.push_back({id,entry.folder,{},false,{},entry.name,true});
                }
                continue;
            }
            if (name.pack==Pack::Demo)
            {
                auto& row=group("cleanup:demos");
                row.title="Demos";
                row.members.push_back({id,entry.folder,{},false,{},entry.name});
                continue;
            }
            if (entry.copy && entry.asset.notNull() && entry.creator.notNull())
            {
                const auto key=entry.folder.asString()+entry.creator.asString()+entry.asset.asString()+"\n"
                    +entry.type+"\n"+entry.name+"\n"+std::to_string(entry.permissions);
                const auto [it,first]=duplicates.emplace(key,&entry);
                if (!first)
                {
                    auto& row=group("cleanup:duplicates");
                    row.title="Exact duplicate copies";
                    row.members.push_back({id,entry.folder,{},false,it->second->id,entry.name});
                }
            }
            continue;
        }
        if (!organized.empty() && within(entry.folder,[&](const auto& folder){return organized.count(folder);},2))
        {
            ++result.organized;
            continue;
        }
        if (entry.link) continue;
        auto key=name.groupKey(entry.creator);
        const bool high=!key.empty();
        const auto display=query.creators.find(entry.creator);
        auto brandName=name.brand.empty() && display!=query.creators.end()?display->second:name.brand;
        if (!high)
        {
            if (entry.creator.isNull() || brandName.empty())
            {
                brandName="Needs review";
                key="type:"+normalized(name.type);
            }
            else key="review:"+entry.creator.asString()+"\n"+normalized(brandName)+"\n"+normalized(name.type);
        }
        auto& row=group(key);
        row.title=brandName;
        row.brand=brandName;
        row.type=name.type;
        row.fit=name.fit;
        if (!key.starts_with("type:"))
        {
            row.creator=entry.creator;
            const auto brand=normalized(row.type)+"\n"+normalized(row.brand);
            const auto [owner,first]=brandOwner.emplace(brand,entry.creator);
            if (!first && owner->second!=entry.creator) mixed.insert(brand);
            if (display!=query.creators.end()) row.subtitle=display->second;
        }
        row.high=high;
        row.members.push_back({id,entry.folder,{},false,{},entry.name});
        if (const auto productKey=name.productKey(entry.creator);!productKey.empty())
        {
            products.insert(productKey);
            groupProducts[key].insert(productKey);
        }
        if (entry.creator.notNull()) creators.insert(entry.creator);
        ++result.grouped;
    }
    if (query.cleanup)
        for (const auto& [id,folder] : mFolders)
        {
            if (id==query.root || !folder.loaded || !folder.ordinary || !inScope(id)) continue;
            if (!direct.count(id))
            {
                auto& row=group("cleanup:empty");
                row.title="Empty personal folders";
                row.members.push_back({id,folder.parent,{},true,{}});
            }
            else if (direct[id]>=5000)
            {
                auto& row=group("split:"+id.asString());
                row.title=folder.name;
                row.subtitle=std::to_string(direct[id])+" entries · review a split";
                row.splitOnly=true;
                row.members.push_back({id,folder.parent,{},true,{}});
            }
        }
    result.productCount=products.size();
    result.creatorCount=creators.size();
    for (auto& row : result.tidyGroups)
    {
        row.mixedBrand=mixed.count(normalized(row.type)+"\n"+normalized(row.brand));
        if (row.mixedBrand) row.high=false;
        if (const auto it=groupProducts.find(row.key);it!=groupProducts.end()) row.products=it->second.size();
        std::sort(row.members.begin(),row.members.end(),[](const auto& a,const auto& b){return a.item<b.item;});
        for (const auto& member : row.members)
            row.signature=(row.signature*1099511628211ULL)^U64(std::hash<LLUUID>{}(member.item))
                ^(U64(std::hash<LLUUID>{}(member.from))*31ULL);
    }
    std::sort(result.tidyGroups.begin(),result.tidyGroups.end(),[](const auto& a,const auto& b)
    {
        return a.members.size()==b.members.size()?a.key<b.key:a.members.size()>b.members.size();
    });
}

Matches Index::search(const Query& query)
{
    if (query.patterns!=mPatterns)
    {
        mPatterns=query.patterns;
        mProducts.clear();
        mFolderProducts.clear();
    }
    auto text = query.text;
    LLStringUtil::toLower(text);
    std::vector<std::string> terms;
    std::string token;
    bool quoted=false;
    for (const char ch : text)
    {
        if (ch=='"') quoted=!quoted;
        else if (!quoted && (ch==' ' || ch=='\t'))
        {
            if (!token.empty()) terms.push_back(std::exchange(token,{}));
        }
        else token+=ch;
    }
    if (!token.empty()) terms.push_back(std::move(token));
    const std::string empty;
    const auto creator = [&](const Entry& entry) -> const std::string&
    {
        const auto found=query.creators.find(entry.creator);
        return found==query.creators.end()?empty:found->second;
    };
    const auto matchesWord = [&](const Entry& entry, const std::string& word)
    {
        if (word.starts_with("type:")) return entry.type == word.substr(5);
        if (word.starts_with("creator:")) return normalized(creator(entry)+" "+product(entry).brand).find(word.substr(8))!=std::string::npos;
        if (word.starts_with("tag:"))
        {
            const auto found=query.tags.find(entry.id);
            return found!=query.tags.end() && normalized(found->second).find(word.substr(4))!=std::string::npos;
        }
        if (word == "date:week") return entry.created >= query.recentSince;
        if (word == "perm:copy") return entry.copy;
        if (word == "perm:no-copy") return !entry.copy;
        if (word == "perm:modify") return entry.modify;
        if (word == "perm:transfer") return entry.transfer;
        if (entry.searchName.find(word) != std::string::npos) return true;
        if (query.smart==SmartView::None) return false;
        const auto& name=product(entry);
        return normalized(creator(entry)+" "+name.brand+" "+name.type+" "+name.fit+" "+name.product).find(word)!=std::string::npos;
    };
    Matches result;
    result.indexed = mEntries.size();
    result.showPaths = !terms.empty() || query.mode == Mode::Flatten;
    if (const auto it = mFolders.find(query.folder); it != mFolders.end()) result.folderLoaded = it->second.loaded;
    std::unordered_map<LLUUID,std::vector<const Folder*>> children;
    for (const auto& [id,folder] : mFolders)
        if (id != query.root && id != folder.parent) children[folder.parent].push_back(&folder);
    for (auto& [id, rows] : children)
        std::sort(rows.begin(),rows.end(),[](const Folder* a,const Folder* b)
        {
            return a->searchName == b->searchName ? a->id < b->id : a->searchName < b->searchName;
        });

    const bool scoped = query.smart==SmartView::None && query.folder.notNull() && query.collection == Collection::All;
    result.scoped=scoped;
    const bool descendants = scoped && (!terms.empty() || query.mode != Mode::Explorer);
    std::unordered_set<LLUUID> scope;
    std::vector<const Folder*> flowRoots;
    if (scoped && terms.empty() && query.mode==Mode::Flow)
        if (const auto selected=mFolders.find(query.folder);selected!=mFolders.end())
        {
            flowRoots.push_back(&selected->second);
            if (const auto siblings=children.find(selected->second.parent);siblings!=children.end())
            {
                const auto found=std::find(siblings->second.begin(),siblings->second.end(),&selected->second);
                if (found!=siblings->second.end()) flowRoots.insert(flowRoots.end(),found+1,siblings->second.end());
            }
        }
    if (descendants)
    {
        std::vector<LLUUID> queue{query.folder};
        scope.insert(query.folder);
        for (const auto* sibling : flowRoots)
            if (scope.insert(sibling->id).second) queue.push_back(sibling->id);
        for (size_t i=0; i<queue.size(); ++i)
            if (const auto it=children.find(queue[i]); it!=children.end())
                for (const auto* child : it->second)
                    if (scope.insert(child->id).second) queue.push_back(child->id);
    }
    std::vector<const Entry*> ordered;
    std::unordered_map<LLUUID,size_t> counts;
    std::unordered_map<LLUUID,LLUUID> folderPreviews;
    std::unordered_map<std::string,LLUUID> productPreviews;
    std::unordered_map<std::string,SmartFacet> facets;
    const bool browseFacets=query.smart!=SmartView::None && query.smart!=SmartView::Product && query.facet.empty();
    if (query.tidy || query.cleanup) scan(query,result);
    if (scoped && !descendants)
        if (const auto it=children.find(query.folder); it!=children.end())
            for (const auto* child : it->second) result.folderSamples.try_emplace(child->id);
    for (const auto& [id, entry] : mEntries)
    {
        const auto count=counts[entry.folder]++;
        if (entry.thumbnail.notNull()) folderPreviews.try_emplace(entry.folder,id);
        if (count<4)
            if (const auto sample=result.folderSamples.find(entry.folder); sample!=result.folderSamples.end())
                sample->second[count]=id;
        if (entry.inbox)
        {
            ++result.inboxTotal;
        }
        if (query.unread.count(id)) ++result.inbox;
        if (scoped && (descendants ? !scope.count(entry.folder) : entry.folder != query.folder)) continue;
        if (query.collection == Collection::Inbox && !entry.inbox && !query.pending.count(id)) continue;
        if (query.collection == Collection::Favorites && !query.favorites.count(id)) continue;
        if (query.collection == Collection::NoCopy && entry.copy) continue;
        if (query.collection == Collection::Demos && product(entry).pack!=Pack::Demo) continue;
        if (!query.productOnly.empty() && product(entry).productKey(entry.creator)!=query.productOnly) continue;
        if (!std::all_of(terms.begin(), terms.end(), [&](const auto& term) { return matchesWord(entry, term); })) continue;
        if (query.smart!=SmartView::None && query.smart!=SmartView::Product)
        {
            const auto& name=product(entry);
            std::string key,label,subtitle;
            if (query.smart==SmartView::Creator)
            {
                key=entry.creator.asString()+"/"+normalized(name.brand);
                label=name.brand.empty()?creator(entry):name.brand;
                if (label.empty()) label="Unidentified brand";
                subtitle=name.brand.empty()?std::string():creator(entry);
            }
            else if (query.smart==SmartView::Fit)
            {
                label=name.fit.empty()?"Unspecified fit":name.fit;
                key=normalized(label);
            }
            else key=label=name.type;
            if (browseFacets)
            {
                auto [it,added]=facets.try_emplace(key,SmartFacet{key,label,subtitle,0});
                ++it->second.count;
                continue;
            }
            if (key!=query.facet) continue;
        }
        if (entry.folder==query.folder) result.latest=std::max(result.latest,entry.created);
        ordered.push_back(&entry);
    }
    for (auto& [key,facet] : facets) result.facets.push_back(std::move(facet));
    std::sort(result.facets.begin(),result.facets.end(),[](const auto& a,const auto& b)
    {
        return a.count==b.count?a.label<b.label:a.count>b.count;
    });
    constexpr size_t recentLimit=200;
    if (query.collection==Collection::Recent && ordered.size()>recentLimit)
    {
        std::nth_element(ordered.begin(),ordered.begin()+recentLimit,ordered.end(),[](const Entry* a,const Entry* b)
        {
            return a->created==b->created?a->id<b->id:a->created>b->created;
        });
        ordered.resize(recentLimit);
    }
    std::sort(ordered.begin(), ordered.end(), [&](const Entry* a, const Entry* b)
    {
        if (query.descending) std::swap(a,b);
        if (query.sort == Sort::Date && a->created != b->created) return a->created > b->created;
        if (query.sort == Sort::Creator)
        {
            const auto& nameA=creator(*a);
            const auto& nameB=creator(*b);
            if (nameA!=nameB) return nameA<nameB;
        }
        if (query.sort == Sort::Type && a->type != b->type) return a->type < b->type;
        return a->searchName == b->searchName ? a->id < b->id : a->searchName < b->searchName;
    });

    const auto folderRow = [&](const Folder& folder,unsigned depth,bool open)
    {
        const auto direct = counts.find(folder.id);
        const auto nested = children.find(folder.id);
        return FolderRow{folder.id,(direct == counts.end() ? 0 : direct->second)
            +(nested == children.end() ? 0 : nested->second.size()),depth,nested != children.end(),open,folder.loaded,
            folderProduct(folder.id).smartLabel()};
    };
    std::unordered_set<LLUUID> walked;
    const auto walkTree = [&](const auto& self,const Folder& folder,unsigned depth) -> void
    {
        if (depth>128 || !walked.insert(folder.id).second) return;
        const bool open = query.expanded.count(folder.id) || folder.id==query.root;
        result.tree.push_back(folderRow(folder,depth,open));
        if (open)
            if (const auto it=children.find(folder.id); it!=children.end())
                for (const auto* child : it->second) self(self,*child,depth+1);
    };
    if (const auto it=mFolders.find(query.root); it!=mFolders.end()) walkTree(walkTree,it->second,0);

    result.items.reserve(ordered.size());
    if (query.collapse)
        for (const auto* entry : ordered)
            if (entry->thumbnail.notNull())
                if (const auto key=product(*entry).productKey(entry->creator);!key.empty()) productPreviews.try_emplace(key,entry->id);
    auto append=[&](const auto& rows)
    {
        std::unordered_map<std::string,LLUUID> representatives;
        std::unordered_map<LLUUID,std::unordered_set<std::string>> labels;
        for (const auto* entry : rows)
        {
            const auto& name=product(*entry);
            if (!name.brand.empty()) result.brands.emplace(entry->id,name.brand);
            const auto key=query.collapse?name.productKey(entry->creator):std::string();
            if (entry->thumbnail.isNull())
            {
                if (const auto thumb=productPreviews.find(key);thumb!=productPreviews.end()) result.previews[entry->id]=thumb->second;
                else if (const auto thumb=folderPreviews.find(entry->folder);thumb!=folderPreviews.end()) result.previews[entry->id]=thumb->second;
            }
            if (key.empty()) { result.items.push_back(entry->id); continue; }
            const auto [rep,first]=representatives.emplace(key,entry->id);
            auto& card=result.products[rep->second];
            if (first)
            {
                result.items.push_back(entry->id);
                card.key=key;
                card.name=name.product;
                card.brand=name.brand;
            }
            auto label=name.variant;
            if (!name.fit.empty()) label=label.empty()?name.fit:name.fit+" "+label;
            if (label.empty()) label=name.pack==Pack::Fatpack?"Fatpack":"Original";
            ++card.count;
            if (labels[rep->second].insert(normalized(label)).second)
                card.variants.emplace_back(entry->id,std::move(label));
        }
    };
    if (scoped && terms.empty() && query.mode == Mode::Flow)
    {
        std::unordered_map<LLUUID,std::vector<const Entry*>> grouped;
        for (const auto* entry : ordered) grouped[entry->folder].push_back(entry);
        walked.clear();
        const auto walkFlow = [&](const auto& self,const Folder& folder,unsigned depth) -> void
        {
            if (depth>128 || !walked.insert(folder.id).second) return;
            const bool open = folder.id==query.folder || (query.flowAll != bool(query.flowOverrides.count(folder.id)));
            const auto items=grouped.find(folder.id);
            const size_t count=items==grouped.end()?0:items->second.size();
            const auto section=result.sections.size();
            const auto first=result.items.size();
            result.sections.push_back({folderRow(folder,depth,open),first,0});
            if (!open) return;
            if (count) append(items->second);
            result.sections[section].count=result.items.size()-first;
            if (const auto it=children.find(folder.id); it!=children.end())
                for (const auto* child : it->second) self(self,*child,depth+1);
        };
        for (const auto* folder : flowRoots) walkFlow(walkFlow,*folder,0);
    }
    else
    {
        append(ordered);
        if (scoped && terms.empty() && query.mode==Mode::Explorer)
            if (const auto it=children.find(query.folder); it!=children.end())
                for (const auto* child : it->second) result.childFolders.push_back(folderRow(*child,0,false));
    }
    return result;
}
}
