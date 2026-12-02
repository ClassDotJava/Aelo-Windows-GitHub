/** Chat bubbles: which conversations float on screen, and in what order. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure rules, no viewer dependencies. Each conversation with unread messages
 * gets one round bubble; the newest message moves its bubble to the top. */
#pragma once
#include "llaelomotionmath.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace AeloChatHeads
{
template<typename Id> struct Head
{
    Id session{}, avatar{};
    std::string name, preview;
    int unread = 0;
    bool group = false;
    double arrived = 0.;
};

inline constexpr size_t maxShown = 6;
inline constexpr double previewSeconds = 6.;

// A new message: the conversation's bubble moves to the top with the newest
// text, its count rises, and only the newest `limit` are kept.
template<typename Id>
void arrive(std::vector<Head<Id>>& heads, const Head<Id>& message, size_t limit = 24)
{
    auto found = std::find_if(heads.begin(), heads.end(), [&](const Head<Id>& h) { return h.session == message.session; });
    Head<Id> head = message;
    if (found != heads.end())
    {
        head.unread = std::max(found->unread + 1, message.unread);
        heads.erase(found);
    }
    else head.unread = std::max(1, message.unread);
    heads.insert(heads.begin(), head);
    if (heads.size() > limit) heads.resize(limit);
}

// The conversation was read or dismissed.
template<typename Id> void remove(std::vector<Head<Id>>& heads, const Id& session)
{
    heads.erase(std::remove_if(heads.begin(), heads.end(), [&](const Head<Id>& h) { return h.session == session; }), heads.end());
}

// How many show as bubbles and whether a "+N" bubble is needed for the rest.
inline size_t shownCount(size_t total) { return total > maxShown ? maxShown - 1 : total; }
inline size_t hiddenCount(size_t total) { return total - shownCount(total); }

// The shared Halo spring (llaelomotionmath.h).
using Spring = AeloMotion::Spring;

// One line of preview text: whitespace folded, cut with an ellipsis.
// Second Life wraps names in <nolink>...</nolink> so they aren't turned into links.
// A one-line preview shows plain text, so the markers go.
inline std::string withoutNoLink(std::string text)
{
    for (const char* tag : {"<nolink>", "</nolink>"})
    {
        const size_t length = std::char_traits<char>::length(tag);
        for (size_t at = 0; (at = text.find('<', at)) != std::string::npos;)
        {
            bool same = at + length <= text.size();
            for (size_t i = 0; same && i < length; ++i)
                same = std::tolower(static_cast<unsigned char>(text[at + i])) == tag[i];
            if (same) text.erase(at, length);
            else ++at;
        }
    }
    return text;
}

inline std::string previewLine(const std::string& raw, size_t limit = 90)
{
    const std::string text = withoutNoLink(raw);
    std::string out;
    bool space = false;
    for (unsigned char c : text)
    {
        if (c == '\n' || c == '\r' || c == '\t' || c == ' ') { space = !out.empty(); continue; }
        if (space) { out += ' '; space = false; }
        out += char(c);
    }
    if (out.size() > limit)
    {
        size_t cut = limit;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut; // keep UTF-8 whole
        out = out.substr(0, cut) + "\xE2\x80\xA6";
    }
    return out;
}
}
