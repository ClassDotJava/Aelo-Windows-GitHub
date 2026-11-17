/** Incremental loading for a personal inventory subtree. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include <deque>
#include <unordered_map>
#include <unordered_set>

namespace AurexaInventory
{
class SubtreeFetch
{
public:
    void open(const LLUUID& root,F64 now,bool refresh=false)
    {
        if (root.isNull()) return;
        if (root!=mRoot)
        {
            *this={};
            mRoot=root;
        }
        if (refresh && now>=mNextRefresh)
        {
            LLInventoryModelBackgroundFetch::instance().scheduleFolderFetch(root,true);
            mNextRefresh=now+8.;
            mRetry[root]=mNextRefresh;
        }
        if (pending()) { mRescan=true; return; }
        mSeen.clear();
        mSeen.insert(root);
        mFolders.push_back({root});
    }

    bool pending() const { return !mFolders.empty() || !mItems.empty(); }

    void tick(F64 now)
    {
        if (!pending() || now<mNextTick || !gInventory.isInventoryUsable()) return;
        mNextTick=now+.15;
        auto& fetch=LLInventoryModelBackgroundFetch::instance();
        int budget=192, requests=4;
        auto due=[&](const LLUUID& id)
        {
            if (!requests || now<mRetry[id]) return false;
            --requests;
            mRetry[id]=now+8.;
            return true;
        };
        for (auto n=mItems.size();n>0 && budget>0;--n,--budget)
        {
            const auto id=mItems.front();
            mItems.pop_front();
            const auto* item=gInventory.getItem(id);
            if (item && !item->isFinished())
            {
                if (due(id)) fetch.scheduleItemFetch(id,true);
                mItems.push_back(id);
            }
            else mRetry.erase(id);
        }
        for (auto n=mFolders.size();n>0 && budget>0;--n)
        {
            auto cursor=mFolders.front();
            mFolders.pop_front();
            --budget;
            if (!gInventory.getCategory(cursor.id)) { mRetry.erase(cursor.id); continue; }
            if (!gInventory.isCategoryComplete(cursor.id))
            {
                if (due(cursor.id)) fetch.scheduleFolderFetch(cursor.id,true);
                mFolders.push_back({cursor.id});
                continue;
            }
            mRetry.erase(cursor.id);
            LLInventoryModel::cat_array_t* folders=nullptr;
            LLInventoryModel::item_array_t* items=nullptr;
            gInventory.getDirectDescendentsOf(cursor.id,folders,items);
            while (folders && cursor.folder<folders->size() && budget>0)
            {
                const auto& folder=(*folders)[cursor.folder++];
                if (folder && mSeen.insert(folder->getUUID()).second) mFolders.push_back({folder->getUUID()});
                --budget;
            }
            while (items && cursor.item<items->size() && budget>0)
            {
                const auto& item=(*items)[cursor.item++];
                if (item && !item->isFinished() && mSeen.insert(item->getUUID()).second) mItems.push_back(item->getUUID());
                --budget;
            }
            if ((folders && cursor.folder<folders->size()) || (items && cursor.item<items->size())) mFolders.push_front(cursor);
        }
        if (!pending() && mRescan)
        {
            mRescan=false;
            open(mRoot,now);
        }
    }

private:
    struct Cursor { LLUUID id; size_t folder=0, item=0; };
    LLUUID mRoot;
    bool mRescan=false;
    F64 mNextTick=0.,mNextRefresh=0.;
    std::deque<Cursor> mFolders;
    std::deque<LLUUID> mItems;
    std::unordered_set<LLUUID> mSeen;
    std::unordered_map<LLUUID,F64> mRetry;
};
}
