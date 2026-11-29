/** Native inventory search policies. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace AeloInventorySearch
{
inline bool space(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}
inline std::string_view trim(std::string_view text)
{
    while (!text.empty() && space(text.front())) text.remove_prefix(1);
    while (!text.empty() && space(text.back())) text.remove_suffix(1);
    return text;
}
// Parse once when the query changes, not once per inventory entry. The caller
// supplies consistently case-folded UTF-8 strings from the native string APIs.
inline void parse(std::string_view query, std::vector<std::string>& terms, std::string& exact)
{
    terms.clear(); exact.clear(); query = trim(query);
    if (query.size() > 2 && query.front() == '"' && query.back() == '"')
    {
        exact = trim(query.substr(1, query.size() - 2));
        return;
    }
    if (query.find('+') == std::string_view::npos) return;
    while (!query.empty())
    {
        const auto end = query.find('+');
        const auto term = trim(query.substr(0, end));
        if (!term.empty()) terms.emplace_back(term);
        if (end == std::string_view::npos) break;
        query.remove_prefix(end + 1);
    }
}
inline bool matches(std::string_view text, std::string_view query,
                    const std::vector<std::string>& terms, std::string_view exact, bool name)
{
    if (query.empty()) return true;
    if (name && !exact.empty())
    {
        for (auto at = text.find(exact); at != std::string_view::npos; at = text.find(exact, at + 1))
        {
            const auto end = at + exact.size();
            if ((at == 0 || space(text[at - 1])) && (end == text.size() || space(text[end]))) return true;
        }
        return false;
    }
    if (name && !terms.empty())
    {
        for (const auto& term : terms) if (text.find(term) == std::string_view::npos) return false;
        return true;
    }
    return text.find(query) != std::string_view::npos;
}
// Foreground searches share this allowance across windows for the whole frame.
// Actual work is charged to Flow too; this cannot multiply per open inventory.
inline double foregroundSeconds(double nativeSeconds, double usedMs)
{
    return std::min(nativeSeconds, std::max(0., 2. - usedMs) * .001);
}
inline bool resumeFetch(bool complete, bool active, double now, double& nextRetry)
{
    if (complete || active || now < nextRetry) return false;
    nextRetry = now + 15.;
    return true;
}
} // namespace AeloInventorySearch
