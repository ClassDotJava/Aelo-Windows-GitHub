/** Aelo window redirects: one window name opens another. LGPL-2.1-only. */
#pragma once

#include "llsd.h"
#include <functional>
#include <map>
#include <string>
#include <string_view>

// A retired window can hand every show, toggle and hide to its replacement.
// The old window can still be built hidden for code that reads from it; only
// what people see moves. The key mapper turns an old page name into the new one.
namespace AeloFloaterRedirect
{
struct Target
{
    std::string name;
    std::function<LLSD(const LLSD&)> key;
    LLSD keyFor(const LLSD& old) const { return key ? key(old) : old; }
};

inline std::map<std::string, Target, std::less<>>& targets()
{
    static std::map<std::string, Target, std::less<>> all;
    return all;
}

// While one of these exists, names mean the old windows again. For the one
// deliberate way to an old window; everything else always gets the new one.
struct Direct
{
    Direct() { ++depth(); }
    ~Direct() { --depth(); }
    Direct(const Direct&) = delete;
    Direct& operator=(const Direct&) = delete;
    static int& depth() { static int count = 0; return count; }
};

inline void add(std::string from, std::string to, std::function<LLSD(const LLSD&)> key = {})
{
    targets()[std::move(from)] = Target{std::move(to), std::move(key)};
}

inline const Target* find(std::string_view name)
{
    if (Direct::depth() > 0) return nullptr;
    const auto found = targets().find(name);
    return found == targets().end() ? nullptr : &found->second;
}
}
