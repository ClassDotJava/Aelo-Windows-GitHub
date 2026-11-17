/** Private inventory search index. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "lluuid.h"
#include "llaurexarpinventorytidy.h"
#include <array>
#include <ctime>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace RPInventory
{
struct Entry
{
    LLUUID id, folder, creator;
    std::string name, type;
    std::time_t created = 0;
    bool inbox = false, copy = false, modify = false, transfer = false;
    LLUUID asset, thumbnail, target;
    std::string searchName;
    U64 permissions=0;
    bool link=false, broken=false;
};

struct Folder
{
    LLUUID id, parent;
    std::string name;
    bool loaded = false;
    bool ordinary=false;
    std::string searchName;
};

enum class Collection { All, Inbox, Recent, Favorites, NoCopy, Demos };
enum class Mode { Explorer, Flow, Flatten };
enum class Sort { Name, Date, Creator, Type };

struct Query
{
    std::string text;
    LLUUID root, folder;
    Collection collection = Collection::All;
    Mode mode = Mode::Explorer;
    Sort sort = Sort::Name;
    bool descending = false, flowAll = false;
    std::time_t recentSince = 0;
    std::unordered_set<LLUUID> expanded, flowOverrides, favorites, unread, pending;
    std::unordered_map<LLUUID,std::string> creators, tags;
    SmartView smart=SmartView::None;
    std::string facet, productOnly;
    PatternDictionary patterns=PatternDictionary::defaults();
    LLUUID tidyFolder;
    bool collapse=false, tidy=false, cleanup=false, complete=false, tidyInbox=false;
};

struct FolderRow
{
    LLUUID id;
    size_t count = 0;
    unsigned depth = 0;
    bool expandable = false, open = false, loaded = false;
    std::string label;
};

struct SmartFacet
{
    std::string key,label,subtitle;
    size_t count=0;
};

struct ProductCard
{
    std::string key,name,brand;
    std::vector<std::pair<LLUUID,std::string>> variants;
    size_t count=0;
};

struct Section
{
    FolderRow folder;
    size_t first = 0, count = 0;
};

struct Matches
{
    std::vector<LLUUID> items;
    std::vector<FolderRow> tree, childFolders;
    std::vector<Section> sections;
    std::unordered_map<LLUUID,std::array<LLUUID,4>> folderSamples;
    std::unordered_map<LLUUID,ProductCard> products;
    std::unordered_map<LLUUID,LLUUID> previews;
    std::unordered_map<LLUUID,std::string> brands;
    std::vector<SmartFacet> facets;
    std::vector<SmartGroup> tidyGroups;
    size_t scanned=0, grouped=0, organized=0, productCount=0, creatorCount=0;
    std::time_t latest=0;
    size_t indexed = 0;
    size_t inbox = 0;
    size_t inboxTotal = 0;
    bool showPaths = false, folderLoaded = false, scoped = false, scannedReady=false;
};

// Owned by a single worker task at a time. Contains no viewer model pointers.
class Index
{
public:
    void update(std::vector<Entry> entries, std::vector<Folder> folders, const std::vector<LLUUID>& removed);
    Matches search(const Query& query);
private:
    const ProductName& product(const Entry& entry);
    const ProductName& folderProduct(const LLUUID& folder);
    void scan(const Query& query,Matches& result);
    std::unordered_map<LLUUID, Entry> mEntries;
    std::unordered_map<LLUUID, Folder> mFolders;
    std::unordered_map<LLUUID,ProductName> mProducts,mFolderProducts;
    PatternDictionary mPatterns=PatternDictionary::defaults();
};
}
