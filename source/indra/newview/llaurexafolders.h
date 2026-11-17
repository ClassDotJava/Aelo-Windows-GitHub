/** Folder display policy. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_FOLDERS_H
#define LL_AUREXA_FOLDERS_H
#include "llaurexasort.h"
namespace AurexaFolders
{
// Browsing shows physical direct children, including links. Recursive searches
// and flat views omit aliases so each original appears once. Collection searches
// stay inside the open folder; sidebar sections search across the inventory.
inline bool include(bool folder, bool link, bool folder_view, bool collection,
                    bool searching, bool direct_child, bool descendant)
{
    if (!folder_view) return !folder && !link;
    if (!collection) return !link;
    return searching ? descendant && !link : direct_child;
}

template<class Entry> bool before(const Entry& a, const Entry& b, const std::string& mode, bool ascending)
{
    if (a.is_folder != b.is_folder) return a.is_folder;
    return AurexaSort::before(a, b, mode, ascending);
}
// Descendant categories arrive in preorder; apply this in reverse order after
// recording newest direct-child item dates. Work is proportional to folders.
template<class Map, class Id> void propagateRecent(Map& dates, const Id& folder, const Id& parent)
{
    const auto value = dates[folder];
    auto& target = dates[parent];
    if (value > target) target = value;
}
}
#endif
