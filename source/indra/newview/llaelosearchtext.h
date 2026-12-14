/** What was typed or pasted into the search box: words to look for, a place
 * written out, a Second Life link or a web address. Plain C++, so it can be
 * tested without the viewer. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace AeloSearchText
{
enum class What { Words, Place, Link, Web };
struct Typed
{
    What what = What::Words;
    std::string text;   // the words, or the whole link ready to open
    std::string region; // for a place: its name and the spot in it
    std::array<float, 3> spot{128.f, 128.f, 0.f};
};

inline std::string trimmed(std::string_view text)
{
    const auto edge = [](char c) { return std::isspace(static_cast<unsigned char>(c)) || c == '<' || c == '>' || c == '"' || c == '\''; };
    while (!text.empty() && edge(text.front())) text.remove_prefix(1);
    while (!text.empty() && edge(text.back())) text.remove_suffix(1);
    return std::string(text);
}
inline std::string lowered(std::string text)
{
    for (auto& c : text) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return text;
}
inline bool starts(std::string_view text, std::string_view with) { return text.substr(0, with.size()) == with; }

// "example.com", "www.example.com/page": a web address without its https.
// A name like "first.last" is somebody, not a web address.
inline bool webby(const std::string& low)
{
    if (low.find_first_of(" \t@,()") != std::string::npos) return false;
    const auto slash = low.find('/');
    const std::string host = low.substr(0, slash);
    const auto dot = host.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 >= host.size()) return false;
    if (starts(host, "www.")) return dot > 4;
    for (std::string_view known : {"com", "net", "org", "io", "gg", "tv", "co", "uk", "de", "fr", "nl", "edu", "gov", "app", "dev", "shop", "store", "info", "link"})
        if (host.substr(dot + 1) == known) return true;
    return false;
}

// "Region/128/128/25", "Region, 128, 128, 25" or "Region (128, 128, 25)".
inline bool place(const std::string& text, Typed& out)
{
    std::string plain = text;
    if (plain.back() == ')')
    {
        const auto open = plain.rfind('(');
        if (open == std::string::npos || open == 0) return false;
        plain[open] = ',';
        plain.pop_back();
    }
    std::vector<std::string> parts(1);
    for (const char c : plain)
        if (c == '/' || c == ',') parts.emplace_back();
        else parts.back() += c;
    for (auto& part : parts) part = trimmed(part);
    while (parts.size() > 1 && parts.back().empty()) parts.pop_back();
    if (parts.size() < 3 || parts.size() > 4 || parts[0].empty() || parts[0].size() > 63) return false;
    std::array<float, 3> spot{128.f, 128.f, 0.f};
    for (std::size_t i = 1; i < parts.size(); ++i)
    {
        if (parts[i].empty() || parts[i].size() > 12 || parts[i].find_first_not_of("0123456789.") != std::string::npos) return false;
        spot[i - 1] = std::strtof(parts[i].c_str(), nullptr);
        if (spot[i - 1] > (i < 3 ? 255.99f : 4096.f)) return false;
    }
    out.what = What::Place;
    out.region = parts[0];
    out.spot = spot;
    return true;
}

inline Typed read(const std::string& typed)
{
    Typed out;
    out.text = trimmed(typed);
    if (out.text.empty() || out.text.size() > 1024) return out;
    const std::string low = lowered(out.text);
    for (const auto& c : low) if (static_cast<unsigned char>(c) < 32) return out;
    const bool spaced = out.text.find(' ') != std::string::npos;
    if (starts(low, "secondlife://") || starts(low, "hop://") || starts(low, "x-grid-"))
    {
        out.what = What::Link;
        return out;
    }
    std::string_view rest(low);
    for (std::string_view scheme : {"https://", "http://"}) if (starts(rest, scheme)) { rest.remove_prefix(scheme.size()); break; }
    const bool scheme = rest.size() != low.size();
    for (std::string_view map : {"maps.secondlife.com/secondlife/", "slurl.com/secondlife/", "www.slurl.com/secondlife/"})
        if (starts(rest, map) && rest.size() > map.size())
        {
            out.what = What::Link;
            if (!scheme) out.text = "https://" + out.text;
            return out;
        }
    // The web pages of people and groups open in the viewer instead.
    for (const auto& [page, app] : {std::pair<std::string_view, const char*>{"world.secondlife.com/resident/", "agent"}, {"world.secondlife.com/group/", "group"}})
        if (starts(rest, page))
        {
            const std::string id(rest.substr(page.size(), 36));
            if (id.size() != 36 || id.find_first_not_of("0123456789abcdef-") != std::string::npos) break;
            out.what = What::Link;
            out.text = std::string("secondlife:///app/") + app + "/" + id + "/about";
            return out;
        }
    if (scheme ? !spaced && rest.find('.') != std::string_view::npos : webby(low))
    {
        out.what = What::Web;
        if (!scheme) out.text = "https://" + out.text;
        return out;
    }
    if (scheme) return out;
    place(out.text, out);
    return out;
}
}
