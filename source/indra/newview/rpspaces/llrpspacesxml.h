/** Bound XML nesting before the native XML reader allocates LLSD. LGPL-2.1-only */
#pragma once
#include "llrpspacespolicy.h"
#include <string_view>
namespace RPSpacesPolicy
{
inline bool xmlEnvelope(std::string_view bytes)
{
    if (bytes.empty() || bytes.size() > maxFileBytes)
        return false;
    unsigned depth = 0, nodes = 0;
    std::size_t offset = 0;
    while ((offset = bytes.find('<', offset)) != std::string_view::npos)
    {
        if (bytes.substr(offset, 4) == "<!--")
        {
            const auto end = bytes.find("-->", offset + 4);
            if (end == std::string_view::npos)
                return false;
            offset = end + 3;
            continue;
        }
        if (bytes.substr(offset, 2) == "<?")
        {
            const auto end = bytes.find("?>", offset + 2);
            if (end == std::string_view::npos)
                return false;
            offset = end + 2;
            continue;
        }
        // Spaces metadata never needs a DTD, entity declaration or CDATA.
        if (offset + 1 >= bytes.size() || bytes[offset + 1] == '!')
            return false;
        char quote = 0;
        auto end = offset + 1;
        for (; end < bytes.size(); ++end)
        {
            const char c = bytes[end];
            if (quote)
            {
                if (c == quote)
                    quote = 0;
            }
            else if (c == '\'' || c == '"')
                quote = c;
            else if (c == '>')
                break;
        }
        if (end == bytes.size() || ++nodes > 65536)
            return false;
        if (bytes[offset + 1] == '/')
        {
            if (depth == 0)
                return false;
            --depth;
        }
        else if (bytes[end - 1] != '/')
        {
            if (++depth > 16)
                return false;
        }
        offset = end + 1;
    }
    return depth == 0 && nodes > 0;
}
} // namespace RPSpacesPolicy
