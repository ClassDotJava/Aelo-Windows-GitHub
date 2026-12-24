// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include <string_view>

namespace AeloAccountLinkPolicy
{
inline bool verificationCode(std::string_view value)
{
    return value.size() == 10 &&
        value.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ23456789") == std::string_view::npos;
}

inline bool handoffCode(std::string_view value)
{
    return value.size() >= 20 && value.size() <= 128 &&
        value.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") == std::string_view::npos;
}

// "Pay in Aelo" on the website. It only opens the shop on your own cart; paying is still asked there.
inline bool externalCart(std::string_view action, std::string_view navType, bool embeddedBrowser,
    int count, bool signedIn)
{
    return signedIn && !embeddedBrowser && navType == "external" && count == 1 && action == "cart";
}

inline bool externalAction(std::string_view action, std::string_view navType, bool embeddedBrowser,
    int count, bool signedIn, bool matchingAvatar, bool validService, std::string_view code)
{
    if (!signedIn || embeddedBrowser || navType != "external" || count != 3) return false;
    if (action == "proof") return validService && verificationCode(code);
    if (action == "connect") return matchingAvatar && handoffCode(code);
    return false;
}
}
