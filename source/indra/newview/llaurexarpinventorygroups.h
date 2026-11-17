/** Local Wardrobe & Vault name classification. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "lluuid.h"
#include <string>
#include <vector>

namespace RPInventory
{
enum class SmartView { None, Creator, Type, Product, Fit };
enum class Pack { Standard, Fatpack, Demo, Hud, Unpacker };

struct PatternDictionary
{
    std::vector<std::string> fits, variants;
    bool operator==(const PatternDictionary&) const = default;
    static PatternDictionary defaults();
};

struct ProductName
{
    std::string brand, product, fit, variant, type;
    Pack pack=Pack::Standard;
    bool explicitBrand=false, structured=false;
    std::string smartLabel() const;
    std::string groupKey(const LLUUID& creator) const;
    std::string productKey(const LLUUID& creator) const;
};

std::string normalized(std::string value);
std::vector<std::string> patternTokens(const std::string& text);
std::string patternText(const std::vector<std::string>& tokens);
ProductName classifyProduct(const std::string& name,const std::string& folder,const std::string& assetType,
    const PatternDictionary& dictionary);
}
