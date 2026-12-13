// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include <initializer_list>
#include <string>
#include <string_view>

namespace RPOutfitCatalog::Policy
{
enum class SignIn { SignedOut, Checking, Confirming, Waiting, SignedIn, Failed };
inline bool signingIn(SignIn state) { return state == SignIn::Checking || state == SignIn::Confirming || state == SignIn::Waiting; }
inline std::string visibility(std::string_view audience, std::string_view review, bool listed)
{
    if (audience == "private") return "Private · Only you";
    if (review == "rejected") return "Removed after review";
    if (review == "pending") return listed ? "Awaiting catalog review" : "Shared link · Awaiting review";
    if (audience == "public" && listed && review == "approved") return "Published in catalog";
    return audience == "friends" ? "Friends link · Not in catalog" : "Public link · Not in catalog";
}
inline constexpr std::string_view appPrefix = "secondlife:///app/aelo_outfit/";
inline std::string reference(std::string_view value)
{
    if (value.size() == 12)
    {
        std::string code(value);
        for (auto& ch : code) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        if (code.find_first_not_of("23456789ABCDEFGHJKLMNPQRSTUVWXYZ") == std::string::npos) return code;
    }
    if (value.size() == 22 && value.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string_view::npos)
        return std::string(value);
    return {};
}
inline std::string code(std::string_view value)
{
    if (value.size() > 40) return {};
    std::string cleaned;
    for (char ch : value) if (ch != ' ' && ch != '-') cleaned.push_back(ch);
    return cleaned.size() == 12 ? reference(cleaned) : std::string{};
}
inline std::string viewerLink(std::string_view value)
{
    const auto id = reference(value);
    return id.empty() ? std::string{} : std::string(appPrefix) + id;
}
inline bool prefix(std::string_view value, std::string_view expected)
{
    if (value.size() < expected.size()) return false;
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        char ch = value[i];
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        if (ch != expected[i]) return false;
    }
    return true;
}
inline std::string fromLink(std::string_view value)
{
    if (value.size() > 1024) return {};
    for (const auto start : {appPrefix,
        std::string_view("https://outfits.aeloviewer.com/outfits/"),
        std::string_view("https://shop.aeloviewer.com/outfits/"),
        // Links shared before the move.
        std::string_view("https://aelo-outfit-catalog-production.up.railway.app/outfits/"),
        std::string_view("https://decoration-shop-production-94e1.up.railway.app/outfits/")})
    {
        if (!prefix(value, start)) continue;
        auto id = value.substr(start.size());
        id = id.substr(0, id.find_first_of("?#"));
        if (id.ends_with('/')) id.remove_suffix(1);
        return reference(id);
    }
    return {};
}
inline bool navigation(std::string_view value, std::string_view nav, bool embedded)
{
    return !reference(value).empty() && (nav == "clicked" || (nav == "external" && !embedded));
}
}
