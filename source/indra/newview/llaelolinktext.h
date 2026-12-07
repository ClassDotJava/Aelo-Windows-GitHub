/** Second Life links shown as what they stand for. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

// Notices, offers, payments and chat previews often carry Second Life links
// such as secondlife:///app/agent/<id>/inspect. Chat turns those into names;
// text drawn straight onto the HUD would show the raw link. These helpers
// give the same words chat shows: a person's name, a group's name, a place,
// an object. Names not known yet show as "Loading..." and are asked for;
// changed() moves on when one arrives, so cached lines can be redone.

#include "llurlmatch.h"
#include "llurlregistry.h"
#include "lltrans.h"

#include <map>
#include <string>

namespace AeloLinkText
{
inline unsigned& generation()
{
    static unsigned value = 0;
    return value;
}

// Moves on each time a name or place behind a link arrives.
inline unsigned changed() { return generation(); }

// One pass over the text: every link replaced by its label. waiting is set
// when a label is still on its way.
inline std::string labelled(const std::string& raw, bool& waiting)
{
    waiting = false;
    std::string out, rest = raw;
    const std::string loading = LLTrans::getString("LoadingData");
    LLUrlMatch match;
    // Each link asked for once per pass; the answer bumps the generation.
    const auto arrived = [](const std::string&, const std::string&, const std::string&) { ++generation(); };
    for (int links = 0; links < 64 && !rest.empty() &&
         LLUrlRegistry::instance().findUrl(rest, match, arrived, true); ++links)
    {
        const size_t start = match.getStart(), end = size_t(match.getEnd()) + 1;
        if (start > rest.size() || end > rest.size() || end <= start) break;
        out.append(rest, 0, start);
        std::string label = match.getLabel();
        if (label.empty()) label = match.getUrl();
        if (label == loading) waiting = true;
        out += label;
        out += match.getQuery();
        rest.erase(0, end);
    }
    out += rest;
    return out;
}

// The text with every link shown as its label. Remembered, so drawing it
// every frame costs a lookup; lines still waiting for a name are redone once
// it arrives.
inline std::string readable(const std::string& raw)
{
    if (raw.find("://") == std::string::npos && raw.find("<nolink>") == std::string::npos) return raw;
    struct Line { std::string shown; bool waiting = false; unsigned made = 0; };
    static std::map<std::string, Line> lines;
    auto found = lines.find(raw);
    if (found != lines.end() && (!found->second.waiting || found->second.made == generation()))
        return found->second.shown;
    if (lines.size() > 512) { lines.clear(); found = lines.end(); }
    Line line;
    line.made = generation();
    line.shown = labelled(raw, line.waiting);
    if (found != lines.end()) found->second = line;
    else lines.emplace(raw, line);
    return line.shown;
}
}
