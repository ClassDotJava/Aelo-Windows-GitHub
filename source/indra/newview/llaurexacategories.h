/** Aelo category suggestions. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_CATEGORIES_H
#define LL_AUREXA_CATEGORIES_H
#include <string>
#include <set>
#include <cctype>
#include <map>
namespace AurexaCategories
{
inline const std::set<std::string> names = {
    "Clothing", "Jewelry", "Hair", "Shoes", "Accessories", "Bodies", "Skin & makeup",
    "Eyes", "Brows & bald bases", "Alphas", "HUDs", "Demos", "Animations",
    "Textures", "Documents", "Scripts", "Landmarks", "Objects", "Other", "Unsorted",
    "Furniture", "Home & decor", "Buildings", "Landscaping", "Vehicles", "Pets",
    "Food & drinks", "Tools & gadgets", "Sounds", "Gestures", "Environments",
    "Poses", "Boxes & unpackers", "Random objects", "Mixed folders", "Materials", "Meshes", "Contacts"
};
// Whole words only: "chair" must never become Hair. These are reviewable hints,
// not authoritative classifications. Item names take priority over folder hints.
inline std::string suggest(const std::string& name)
{
    std::string text = " ";
    for (unsigned char c : name) text += std::isalnum(c) ? char(std::tolower(c)) : ' ';
    text += ' ';
    auto has = [&](const char* word) { return text.find(std::string(" ") + word + " ") != std::string::npos; };
    if (has("demo") || has("demos")) return "Demos";
    if (has("hud") || has("huds") || has("resizer")) return "HUDs";
    if (has("unpacker") || has("box") || has("boxes") || has("boxed") || has("unpack") || has("packaging")) return "Boxes & unpackers";
    if (has("bald") || has("brows") || has("brow") || has("eyebrow") || has("eyebrows")) return "Brows & bald bases";
    if (has("hairbase") || has("skin") || has("makeup") || has("lipstick") || has("tattoo") || (has("hair") && has("base"))) return "Skin & makeup";
    if (has("hair") || has("wig")) return "Hair";
    if (has("shoe") || has("shoes") || has("boots") || has("heels") || has("sneakers") || has("sandals")) return "Shoes";
    if (has("earrings") || has("necklace") || has("bracelet") || has("jewelry") || has("jewellery") || has("ring")) return "Jewelry";
    if (has("clothing") || has("clothes") || has("outfits") || has("tops") || has("bottoms") || has("dress") || has("shirt") || has("pants") || has("skirt") || has("jacket") || has("jeans") || has("sweater") || has("lingerie")) return "Clothing";
    if (has("accessories") || has("handbag") || has("glasses") || has("hat") || has("belt")) return "Accessories";
    if (has("eyes")) return "Eyes";
    if (has("body") || has("head")) return "Bodies";
    if (has("pose") || has("poses") || has("poseball")) return "Poses";
    if (has("furniture") || has("sofa") || has("couch") || has("chair") || has("chairs") || has("table") || has("bed") || has("desk") || has("stool") || has("wardrobe")) return "Furniture";
    if (has("lamp") || has("rug") || has("curtain") || has("curtains") || has("vase") || has("pillow") || has("decor") || has("decorations") || has("mirror") || has("painting")) return "Home & decor";
    if (has("buildings") || has("house") || has("skybox") || has("building") || has("cottage") || has("garage") || has("apartment")) return "Buildings";
    if (has("tree") || has("trees") || has("plant") || has("plants") || has("grass") || has("flowers") || has("bush") || has("rocks") || has("landscaping")) return "Landscaping";
    if (has("vehicles") || has("car") || has("truck") || has("boat") || has("yacht") || has("bike") || has("motorcycle") || has("helicopter") || has("vehicle")) return "Vehicles";
    if (has("pet") || has("pets") || has("cat") || has("dog") || has("puppy") || has("kitten") || has("horse") || has("bunny")) return "Pets";
    if (has("food") || has("drink") || has("coffee") || has("tea") || has("pizza") || has("cake") || has("cocktail") || has("burger")) return "Food & drinks";
    if (has("tool") || has("tools") || has("gadget") || has("rezzer") || has("teleporter") || has("scanner") || has("camera")) return "Tools & gadgets";
    return "";
}
inline bool folderEligible(const std::string& name)
{
    auto hint = suggest(name);
    return hint != "HUDs" && hint != "Demos" && hint != "Boxes & unpackers";
}
// Asset types and manual choices are resolved by the viewer before these hints.
inline std::string objectCategory(const std::string& name, const std::string& parent)
{
    const auto own = suggest(name);
    if (!own.empty()) return own;
    const auto inherited = suggest(parent);
    return inherited.empty() ? "Random objects" : inherited;
}
using Counts = std::map<std::string, size_t>;
inline std::string folderCategory(const std::string& name, const Counts& children)
{
    const auto hint = suggest(name);
    if (!hint.empty()) return hint;
    const std::set<std::string> supporting = {"Documents", "Scripts", "HUDs", "Demos", "Boxes & unpackers"};
    bool has_primary = false;
    for (const auto& [category, count] : children)
        if (count && !supporting.count(category)) has_primary = true;
    std::string result;
    for (const auto& [category, count] : children)
    {
        if (!count || (has_primary && supporting.count(category))) continue;
        if (!result.empty() && result != category) return "Mixed folders";
        result = category;
    }
    return result.empty() ? "Other" : result;
}
}
#endif
