/** Searching and choosing in the inventory list. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Plain C++ so it can be tested alone. Any words match in any order, in the
 * name or in the folders above: "boots black" finds "Deck Boots Black", and
 * "northline coat" finds every coat inside a folder called Northline. */
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace AeloInventoryList
{
struct Entry
{
    int parent = -1;       // index of the folder it is in; parents always come first
    std::string low;       // the name in lower case
    bool folder = false;
};

// Lower-case words, at most eight, each once.
inline std::vector<std::string> words(std::string_view query)
{
    std::vector<std::string> found;
    size_t at = 0;
    while (at < query.size() && found.size() < 8)
    {
        while (at < query.size() && (query[at] == ' ' || query[at] == '\t')) ++at;
        size_t end = at;
        while (end < query.size() && query[end] != ' ' && query[end] != '\t') ++end;
        if (end > at)
        {
            std::string word(query.substr(at, end - at));
            if (std::find(found.begin(), found.end(), word) == found.end()) found.push_back(std::move(word));
        }
        at = end;
    }
    return found;
}

// Which of the words are in the name.
inline uint32_t matched(std::string_view low, const std::vector<std::string>& words)
{
    uint32_t mask = 0;
    for (size_t i = 0; i < words.size(); ++i)
        if (low.find(words[i]) != std::string_view::npos) mask |= 1u << i;
    return mask;
}

// Best first: names that begin with the first word, then folders, then the
// rest, each group in the order it was given. A folder must hold at least one
// of the words itself, or a matching folder would list everything inside it twice.
inline std::vector<int> search(const std::vector<Entry>& all, const std::vector<std::string>& words, size_t limit)
{
    if (words.empty()) return {};
    const uint32_t every = (1u << words.size()) - 1u;
    std::vector<uint32_t> inside(all.size(), 0);
    std::vector<int> groups[4];
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto& entry = all[i];
        const uint32_t own = matched(entry.low, words);
        const uint32_t both = own | (entry.parent >= 0 ? inside[size_t(entry.parent)] : 0u);
        if (entry.folder) inside[i] = both;
        if (both != every || (entry.folder && own == 0)) continue;
        const bool begins = entry.low.compare(0, words[0].size(), words[0]) == 0;
        groups[(begins ? 0 : 2) + (entry.folder ? 0 : 1)].push_back(int(i));
    }
    std::vector<int> found;
    for (const auto& group : groups)
        for (const int i : group)
        {
            if (found.size() >= limit) return found;
            found.push_back(i);
        }
    return found;
}

// The part of the name to colour: start and length, or length 0.
inline std::pair<size_t, size_t> highlight(std::string_view low, const std::vector<std::string>& words)
{
    for (const auto& word : words)
        if (const size_t at = low.find(word); at != std::string_view::npos) return {at, word.size()};
    return {0, 0};
}

// Everything inside each folder, however deep. Folders are not counted.
inline std::vector<int> sizes(const std::vector<Entry>& all)
{
    std::vector<int> count(all.size(), 0);
    for (size_t i = all.size(); i-- > 0;)
    {
        const auto& entry = all[i];
        if (entry.parent >= 0) count[size_t(entry.parent)] += entry.folder ? count[i] : 1;
    }
    return count;
}

// The scroll position that brings a row into view, moving as little as possible.
inline float reveal(float scroll, int row, int rowHeight, int viewHeight)
{
    const float top = float(row * rowHeight), bottom = top + float(rowHeight);
    if (top < scroll) return top;
    if (bottom > scroll + float(viewHeight)) return bottom - float(viewHeight);
    return scroll;
}

// Shift and click: every row between the two, whichever is first.
inline std::pair<int, int> span(int a, int b) { return {std::min(a, b), std::max(a, b)}; }
}
