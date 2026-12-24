// Wearable favorites: what the small window lists, in what order, and what a
// click does. Pure rules, so they are tested without the viewer.
#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace AeloWearFavorites
{
enum class Kind { Folder, Clothing, Attachment, BodyPart, Gesture, Other };

struct Entry
{
    std::string name;
    Kind kind = Kind::Other;
    bool worn = false; // on you now; for a gesture: switched on
};

// Something you put on, as opposed to something you open or play.
inline bool wears(Kind kind) { return kind != Kind::Gesture && kind != Kind::Other; }

inline std::string lowered(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return text;
}

// Things to wear come first, then the rest, each by name.
inline bool before(const Entry& a, const Entry& b)
{
    if (wears(a.kind) != wears(b.kind)) return wears(a.kind);
    const std::string x = lowered(a.name), y = lowered(b.name);
    return x != y ? x < y : a.name < b.name;
}

// Every word typed has to be somewhere in the name.
inline bool matches(const std::string& name, const std::string& typed)
{
    const std::string hay = lowered(name), words = lowered(typed);
    size_t at = 0;
    while (at < words.size())
    {
        size_t end = words.find(' ', at);
        if (end == std::string::npos) end = words.size();
        if (end > at && hay.find(words.substr(at, end - at)) == std::string::npos) return false;
        at = end + 1;
    }
    return true;
}

// What a double click does to one of them. A body part cannot come off: you
// can only wear another in its place.
inline const char* verb(const Entry& entry)
{
    switch (entry.kind)
    {
        case Kind::Folder:
        case Kind::Clothing:
        case Kind::Attachment: return entry.worn ? "Take off" : "Wear";
        case Kind::BodyPart: return entry.worn ? "" : "Wear";
        case Kind::Gesture: return entry.worn ? "Turn off" : "Turn on";
        default: return "Open";
    }
}

// One button for everything picked. Wearing wins: with one thing on and one
// off, the button puts the missing one on rather than strip the other.
inline std::string verb(const std::vector<Entry>& chosen)
{
    std::string found;
    for (const char* want : {"Wear", "Take off", "Turn on", "Turn off", "Open"})
    {
        for (const auto& entry : chosen) if (std::string(verb(entry)) == want) return want;
    }
    return found;
}

// The word beside the name.
inline const char* state(const Entry& entry)
{
    return !entry.worn ? "" : entry.kind == Kind::Gesture ? "On" : "Worn";
}
}
