/** Where a loose inventory item or delivered folder belongs. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure rules, no viewer dependencies: a name, the kinds of things inside and the
 * names of the items inside decide one destination folder, and whether that is
 * a sure decision. Your own rules (ruleMatches) are checked before these. */
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace AeloInventorySort
{
enum class Bucket { Avatar, Clothing, Shoes, Hair, Accessories, Animations, Gestures, Home, Landmarks, Pictures, Notes, Boxes, Demos, Other };
inline constexpr int bucketCount = 14;

inline const char* folderName(Bucket bucket)
{
    switch (bucket)
    {
    case Bucket::Avatar: return "Avatar";
    case Bucket::Clothing: return "Clothing";
    case Bucket::Shoes: return "Shoes";
    case Bucket::Hair: return "Hair";
    case Bucket::Accessories: return "Accessories";
    case Bucket::Animations: return "Animations & poses";
    case Bucket::Gestures: return "Gestures";
    case Bucket::Home: return "Home & furniture";
    case Bucket::Landmarks: return "Landmarks";
    case Bucket::Pictures: return "Pictures";
    case Bucket::Notes: return "Notes & scripts";
    case Bucket::Boxes: return "Boxes to unpack";
    case Bucket::Demos: return "Demos";
    default: return "Other";
    }
}

// How many of each kind of thing a folder holds (an item counts as one of its kind).
struct Counts
{
    int clothing = 0, bodypart = 0, object = 0, animation = 0, gesture = 0, landmark = 0,
        texture = 0, notecard = 0, script = 0, sound = 0, other = 0;
    int total() const { return clothing + bodypart + object + animation + gesture + landmark + texture + notecard + script + sound + other; }
};

// Lower-case words of a name: letters and digits, everything else separates.
inline std::string words(const std::string& name)
{
    std::string out = " ";
    for (unsigned char c : name) out += std::isalnum(c) ? char(std::tolower(c)) : ' ';
    return out + " ";
}

template<size_t N> bool has(const std::string& text, const std::array<const char*, N>& list)
{
    return std::any_of(list.begin(), list.end(), [&text](const char* word) { return text.find(std::string(" ") + word + " ") != std::string::npos; });
}

// What the words of a name say on their own (no demo or box checks), or Other.
inline Bucket byWords(const std::string& text)
{
    // Shoes go by many names in Second Life stores; any one of these is enough.
    static const std::array<const char*, 56> shoes{"shoe", "shoes", "heel", "heels", "highheels", "boot", "boots", "booties", "bootie",
        "sneaker", "sneakers", "sneaks", "kicks", "sandal", "sandals", "pump", "pumps", "stilettos", "stiletto", "slides", "slide",
        "loafers", "loafer", "flats", "trainers", "slippers", "slipper", "mules", "mule", "wedges", "wedge", "platforms", "clogs",
        "oxfords", "espadrilles", "flipflops", "flip flops", "mary janes", "maryjanes", "slingbacks", "slingback", "peeptoe",
        "peeptoes", "kitten heels", "uggs", "crocs", "converse", "jordans", "footwear", "shoebase", "shoe base", "derby",
        "brogues", "moccasins", "creepers", "geta"};
    static const std::array<const char*, 10> hair{"hair", "hairstyle", "hairbase", "ponytail", "braids", "bangs", "wig", "afro", "locs", "updo"};
    static const std::array<const char*, 36> clothing{"dress", "shirt", "tshirt", "tee", "top", "crop", "pants", "jeans", "trousers", "skirt",
        "hoodie", "jacket", "coat", "sweater", "cardigan", "shorts", "bikini", "swimsuit", "lingerie", "bra", "panties", "underwear",
        "outfit", "outfits", "suit", "socks", "stockings", "gloves", "corset", "blouse", "leggings", "jumpsuit", "romper", "vest", "joggers", "gown"};
    static const std::array<const char*, 22> accessories{"necklace", "ring", "rings", "earring", "earrings", "bracelet", "bracelets", "piercing",
        "piercings", "jewelry", "jewellery", "glasses", "sunglasses", "watch", "bag", "purse", "hat", "cap", "choker", "belt", "chain", "headband"};
    static const std::array<const char*, 9> animation{"pose", "poses", "ao", "dance", "dances", "animation", "animations", "anim", "walk"};
    static const std::array<const char*, 30> avatar{"body", "head", "skin", "shape", "eyes", "lashes", "brows", "eyebrows", "teeth", "tattoo",
        "bento", "hands", "feet", "bom", "evox", "lelutka", "catwa", "genus", "maitreya", "legacy", "ebody", "belleza", "reborn", "kupra",
        "gianni", "jake", "geralt", "signature", "inithium", "freckles"};
    static const std::array<const char*, 16> home{"furniture", "decor", "sofa", "couch", "chair", "bed", "table", "lamp", "rug", "plant",
                                                  "kitchen", "house", "home", "skybox", "shelf", "desk"};
    if (has(text, shoes)) return Bucket::Shoes;
    if (has(text, hair)) return Bucket::Hair;
    if (has(text, clothing)) return Bucket::Clothing;
    if (has(text, accessories)) return Bucket::Accessories;
    if (has(text, animation)) return Bucket::Animations; // "Bento poses", "AO for Maitreya"
    if (has(text, avatar)) return Bucket::Avatar;
    if (has(text, home)) return Bucket::Home;
    return Bucket::Other;
}

// Well-known Second Life stores, by what they mostly make.
inline Bucket byBrand(const std::string& text)
{
    static const std::array<const char*, 22> hair{"doux", "stealthic", "sintiklia", "magika", "burley", "elikatira", "ayashi", "monso",
        "kalback", "little bones", "analog dog", "no match", "exile", "truth", "lamb", "dura", "spellbound", "barberyumyum", "bbyy",
        "modulus", "letre", "wings"};
    static const std::array<const char*, 12> shoes{"essenz", "pure poison", "ingenue", "mirdon", "fashionnatic", "phedora", "ncore",
        "n core", "lybra", "kc couture", "flite", "reign"};
    static const std::array<const char*, 13> clothing{"blueberry", "addams", "rosevil", "ricielli", "legal insanity", "hilly haalan",
        "kalnetsu", "pixicat", "insomnia angel", "erratic", "baiastice", "meva", "amias"};
    static const std::array<const char*, 3> jewelry{"kunglers", "zuri", "maxi gossamer"};
    static const std::array<const char*, 8> poses{"akeyo", "vista", "oracul", "kokoloko", "marukin", "foxcity", "bueno", "tableau vivant"};
    static const std::array<const char*, 6> home{"apple fall", "dust bunny", "kalopsia", "ariskea", "8f8", "hive"};
    if (has(text, hair)) return Bucket::Hair;
    if (has(text, shoes)) return Bucket::Shoes;
    if (has(text, clothing)) return Bucket::Clothing;
    if (has(text, jewelry)) return Bucket::Accessories;
    if (has(text, poses)) return Bucket::Animations;
    if (has(text, home)) return Bucket::Home;
    return Bucket::Other;
}

struct Decision
{
    Bucket bucket = Bucket::Other;
    bool sure = false; // false: nothing pointed anywhere; better left for you to decide
    const char* why = "nothing to go on";
};

// A name, the kinds of things inside, and (for folders) the names of the items
// inside. Order: demos, boxes, words in the name, what most of the items inside
// are called, the store's name, body parts inside, then the most common kind.
inline Decision decide(const std::string& name, const Counts& counts, const std::vector<std::string>& itemNames = {})
{
    const std::string text = words(name);
    static const std::array<const char*, 3> demo{"demo", "demos", "try"};
    static const std::array<const char*, 9> box{"box", "unpack", "unpacker", "unpackme", "unboxer", "packed", "rez", "crate", "package"};
    if (has(text, demo)) return {Bucket::Demos, true, "a demo"};
    if (has(text, box) && counts.object > 0 && counts.total() <= 3) return {Bucket::Boxes, true, "a box to unpack"};
    if (const Bucket b = byWords(text); b != Bucket::Other) return {b, true, "its name"};

    // Inside an unlabelled folder ("[ROSEVIL] Kayla"), the items usually say it:
    // "Kayla Dress - Maitreya", "Nikki hair - black". A clear majority decides.
    if (!itemNames.empty())
    {
        std::array<int, bucketCount> votes{};
        int named = 0;
        for (const auto& item : itemNames)
        {
            const Bucket b = byWords(words(item));
            if (b == Bucket::Other) continue;
            ++votes[size_t(b)];
            ++named;
        }
        const auto best = std::max_element(votes.begin(), votes.end());
        if (*best >= 2 && *best * 10 >= named * 6) return {Bucket(best - votes.begin()), true, "the items inside"};
        // An outfit: mostly clothes, with the shoes and jewellery that come with them.
        const int clothes = votes[size_t(Bucket::Clothing)];
        const int outfit = clothes + votes[size_t(Bucket::Shoes)] + votes[size_t(Bucket::Accessories)];
        if (clothes >= 2 && clothes == *best && outfit * 10 >= named * 7) return {Bucket::Clothing, true, "an outfit inside"};
        if (*best == 1 && named == 1 && itemNames.size() <= 3) return {Bucket(best - votes.begin()), true, "the item inside"};
    }
    if (const Bucket b = byBrand(text); b != Bucket::Other) return {b, true, "the store"};
    if (counts.bodypart > 0) return {Bucket::Avatar, true, "body parts inside"};

    // By the most common kind inside. Unknown objects are not a decision.
    const std::array<std::pair<int, Bucket>, 9> kinds{{{counts.clothing, Bucket::Clothing}, {counts.animation, Bucket::Animations},
        {counts.gesture, Bucket::Gestures}, {counts.landmark, Bucket::Landmarks}, {counts.texture, Bucket::Pictures},
        {counts.notecard + counts.script, Bucket::Notes}, {counts.object, Bucket::Other}, {counts.sound, Bucket::Other},
        {counts.other, Bucket::Other}}};
    const auto most = std::max_element(kinds.begin(), kinds.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    if (most->first <= 0 || most->second == Bucket::Other) return {};
    return {most->second, true, "what is inside"};
}

inline Bucket classify(const std::string& name, const Counts& counts) { return decide(name, counts).bucket; }

// Your own rules: "when the name has <these> put it in <that folder>". Terms are
// separated by commas. A plain word matches whole words ("doux" in "doux -
// Nikki", not in "Douxie"); a term with symbols, like a tag "[AV]", matches anywhere.
struct Rule
{
    std::string match, folder;
};

inline std::string lower(std::string text)
{
    for (char& c : text) c = char(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

inline bool ruleMatches(const std::string& match, const std::string& name)
{
    const std::string text = words(name), plain = lower(name);
    size_t start = 0;
    while (start <= match.size())
    {
        const size_t end = std::min(match.find(',', start), match.size());
        std::string term = match.substr(start, end - start);
        start = end + 1;
        const auto first = term.find_first_not_of(" \t"), last = term.find_last_not_of(" \t");
        if (first == std::string::npos) continue;
        term = lower(term.substr(first, last - first + 1));
        const bool plainWords = std::all_of(term.begin(), term.end(), [](unsigned char c) { return std::isalnum(c) || c == ' '; });
        if (plainWords)
        {
            std::string spaced = words(term);
            // Collapse the doubled spaces words() leaves between terms.
            spaced.erase(std::unique(spaced.begin(), spaced.end(), [](char a, char b) { return a == ' ' && b == ' '; }), spaced.end());
            std::string collapsed = text;
            collapsed.erase(std::unique(collapsed.begin(), collapsed.end(), [](char a, char b) { return a == ' ' && b == ' '; }), collapsed.end());
            if (collapsed.find(spaced) != std::string::npos) return true;
        }
        else if (plain.find(term) != std::string::npos)
            return true;
    }
    return false;
}

// How well a folder name answers what was typed: 4 exactly, 3 starts with it,
// 2 a later word does, 1 has it somewhere, 0 not at all.
inline int matchRank(const std::string& name, const std::string& typed)
{
    const std::string text = lower(name), query = lower(typed);
    if (query.empty()) return 0;
    if (text == query) return 4;
    const size_t at = text.find(query);
    if (at == std::string::npos) return 0;
    if (!at) return 3;
    for (size_t i = at; i != std::string::npos; i = text.find(query, i + 1))
        if (!std::isalnum(static_cast<unsigned char>(text[i - 1]))) return 2;
    return 1;
}

// A good first rule for a name: its [tag] if it has one, else the store's first word.
inline std::string suggestion(const std::string& name)
{
    const auto open = name.find_first_of("[(");
    if (open != std::string::npos)
    {
        const auto close = name.find_first_of("])", open + 1);
        // A comma separates the words of a rule, so a tag with one cannot be a rule.
        if (close != std::string::npos && close - open > 1 && close - open < 24 && name.substr(open, close - open).find(',') == std::string::npos)
            return name.substr(open, close - open + 1);
    }
    const std::string text = words(name);
    size_t start = 0;
    while ((start = text.find_first_not_of(' ', start)) != std::string::npos)
    {
        const size_t end = text.find(' ', start);
        if (end - start >= 3) return text.substr(start, end - start);
        start = end;
    }
    return {};
}

// Saves "names with these words go to this folder". The words leave any other
// rule they were in, and join the folder's rule when it already has one.
inline void remember(std::vector<Rule>& rules, const std::string& match, const std::string& folder)
{
    const auto split = [](const std::string& text)
    {
        std::vector<std::string> out;
        for (size_t start = 0; start <= text.size();)
        {
            const size_t end = std::min(text.find(',', start), text.size());
            const std::string term = text.substr(start, end - start);
            start = end + 1;
            const auto first = term.find_first_not_of(" \t"), last = term.find_last_not_of(" \t");
            if (first != std::string::npos) out.push_back(term.substr(first, last - first + 1));
        }
        return out;
    };
    const auto join = [](const std::vector<std::string>& terms)
    {
        std::string out;
        for (const auto& term : terms) out += (out.empty() ? "" : ", ") + term;
        return out;
    };
    const auto wanted = split(match);
    if (wanted.empty() || folder.empty()) return;
    for (auto& rule : rules)
    {
        auto terms = split(rule.match);
        terms.erase(std::remove_if(terms.begin(), terms.end(), [&wanted](const std::string& term)
        {
            return std::any_of(wanted.begin(), wanted.end(), [&term](const std::string& w) { return lower(w) == lower(term); });
        }), terms.end());
        rule.match = join(terms);
    }
    rules.erase(std::remove_if(rules.begin(), rules.end(), [](const Rule& rule) { return rule.match.empty(); }), rules.end());
    // First, so that it wins over a broader rule you made before.
    const auto same = std::find_if(rules.begin(), rules.end(), [&folder](const Rule& rule) { return lower(rule.folder) == lower(folder); });
    Rule rule{join(wanted), folder};
    if (same != rules.end()) { rule.match = same->match + ", " + rule.match; rules.erase(same); }
    rules.insert(rules.begin(), rule);
}

// The first rule that matches, or nullptr.
inline const Rule* firstRule(const std::vector<Rule>& rules, const std::string& name)
{
    for (const auto& rule : rules)
        if (!rule.folder.empty() && ruleMatches(rule.match, name)) return &rule;
    return nullptr;
}
}
