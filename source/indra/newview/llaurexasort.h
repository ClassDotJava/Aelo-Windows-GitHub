/** Pure inventory display ordering. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_SORT_H
#define LL_AUREXA_SORT_H
#include <string>
namespace AurexaSort
{
// Stable UUID tie-breaks make duplicate names/dates deterministic in either direction.
template<class Entry> bool before(const Entry& a,const Entry& b,const std::string& mode,bool ascending)
{
    if (mode=="recent" && a.created!=b.created) return ascending ? a.created<b.created : a.created>b.created;
    if (mode=="category" && a.category!=b.category) return ascending ? a.category<b.category : a.category>b.category;
    if (a.sort_name!=b.sort_name) return (mode=="name" && !ascending) ? a.sort_name>b.sort_name : a.sort_name<b.sort_name;
    return a.id<b.id;
}
}
#endif
