/** Creator rack rules: reading file names, finding rigs and colours, naming, spacing. LGPL-2.1-only. */
#pragma once
#include "llrpcreatorshelfpolicy.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace RPCreatorRackPolicy
{
using Words = std::vector<std::string>;
enum class Role { Colour, Bumps, Shine, Other };

// "nova_top_black.png" reads as nova, top, black. Work words such as FINAL3 go.
inline Words split(std::string_view text)
{
    if (RPCreatorShelfPolicy::fileExtension(text)) text = text.substr(0, text.rfind('.'));
    std::string folded; // a colour you type with an accent still finds its files
    if (std::any_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; }))
    {
        folded = RPCreatorShelfPolicy::plain(text);
        text = folded;
    }
    Words out;
    std::string word;
    const auto flush = [&]
    {
        if (!word.empty() && !RPCreatorShelfPolicy::workWord(word)) out.push_back(word);
        word.clear();
    };
    for (const char c : text)
    {
        const auto u = static_cast<unsigned char>(c);
        if (u >= 0x80 || std::isalnum(u)) word += static_cast<char>(u < 0x80 ? std::tolower(u) : u);
        else if (c != '\'') flush();
    }
    flush();
    return out;
}

inline std::string title(const std::string& word)
{
    std::string out(word);
    if (!out.empty()) out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}

inline std::string titles(const Words& words)
{
    std::string out;
    for (const auto& word : words) { if (!out.empty()) out += ' '; out += title(word); }
    return out;
}

inline Role role(const std::string& word)
{
    for (const char* known : {"normal", "normals", "nrm", "norm", "bump", "bumps", "nm"}) if (word == known) return Role::Bumps;
    for (const char* known : {"spec", "specular", "shine", "gloss"}) if (word == known) return Role::Shine;
    for (const char* known : {"ao", "uv", "uvs", "emissive", "glow", "orm", "roughness", "metallic", "mask"})
        if (word == known) return Role::Other;
    return Role::Colour;
}

// The bodies people make clothes for, as they write them. Some words are something else too: "peach" is also a colour.
struct Body { std::string_view key, name; bool sure; };
inline const Body* body(std::string_view word)
{
    static constexpr std::array<Body, 40> list{{
        {"larax", "LaraX", true}, {"lara", "Lara", true}, {"petitex", "PetiteX", true}, {"petite", "Petite", true}, {"legacy", "Legacy", true},
        {"perky", "Perky", true}, {"reborn", "Reborn", true}, {"waifu", "Waifu", true}, {"kupra", "Kupra", true}, {"kups", "Kups", true},
        {"peach", "Peach", false}, {"juicy", "Juicy", false}, {"maitreya", "Maitreya", true}, {"belleza", "Belleza", true}, {"freya", "Freya", false},
        {"isis", "Isis", false}, {"venus", "Venus", false}, {"genx", "GenX", true}, {"curvy", "Curvy", false}, {"classic", "Classic", false},
        {"hourglass", "Hourglass", true}, {"physique", "Physique", true}, {"slink", "Slink", true}, {"khara", "Khara", true}, {"nerido", "Nerido", true},
        {"jake", "Jake", true}, {"gianni", "Gianni", true}, {"geralt", "Geralt", true}, {"signature", "Signature", false}, {"davis", "Davis", true},
        {"prime", "Prime", false}, {"anatomy", "Anatomy", false}, {"ebody", "eBody", true}, {"inithium", "Inithium", true}, {"sking", "Sking", true},
        {"brazilia", "Brazilia", true}, {"tonic", "Tonic", false}, {"altamura", "Altamura", true}, {"ruth", "Ruth", false}, {"roth", "Roth", false}}};
    const auto at = std::find_if(list.begin(), list.end(), [&](const Body& one) { return one.key == word; });
    return at == list.end() ? nullptr : &*at;
}

// "lara x" is one rig, however it is written.
inline Words whole(const Words& words)
{
    Words out;
    for (size_t i = 0; i < words.size(); ++i)
        if (i + 1 < words.size() && body(words[i] + words[i + 1])) { out.push_back(words[i] + words[i + 1]); ++i; }
        else out.push_back(words[i]);
    return out;
}

// The rig in a name, with everything that belongs to it: "LaraX Petite".
inline std::string knownRig(const Words& words)
{
    std::string out;
    std::set<std::string_view> had;
    for (const auto& word : whole(words))
        if (const auto* known = body(word); known && had.insert(known->key).second) { if (!out.empty()) out += ' '; out += known->name; }
    return out;
}

// Words that say which piece of the clothes it is.
inline bool partWord(std::string_view word)
{
    static constexpr std::array list = std::to_array<std::string_view>({
        "top", "bottom", "dress", "skirt", "shirt", "tshirt", "tee", "blouse", "tank", "bodysuit", "bra", "bralette", "bikini", "panties", "panty", "thong",
        "shorts", "pants", "jeans", "leggings", "trousers", "sweater", "hoodie", "jacket", "coat", "blazer", "vest", "cardigan", "corset", "bustier", "gown",
        "robe", "romper", "jumpsuit", "suit", "sleeve", "sleeves", "strap", "straps", "belt", "buckle", "buckles", "button", "buttons", "zip", "zipper",
        "zippers", "collar", "cuff", "cuffs", "hem", "trim", "lining", "pocket", "pockets", "laces", "bow", "bows", "string", "strings", "ring", "rings",
        "chain", "chains", "metal", "metals", "hardware", "stud", "studs", "ruffle", "ruffles", "fringe", "tie", "scarf", "hat", "beanie", "glove", "gloves",
        "sock", "socks", "stocking", "stockings", "tights", "garter", "garters", "shoe", "shoes", "boot", "boots", "heel", "heels", "sole", "soles",
        "sneaker", "sneakers", "sandal", "sandals", "bag", "handle", "necklace", "choker", "earring", "earrings", "bracelet", "anklet", "pendant", "gem",
        "gems", "pearls", "harness", "wings", "tail", "ears", "horns", "fabric", "inner", "outer", "inside", "outside", "front", "back", "left", "right",
        "upper", "lower", "underwear", "lingerie", "hood", "cape", "veil", "crown"});
    return std::find(list.begin(), list.end(), word) != list.end();
}

// Words that say what it looks like.
inline bool shadeWord(std::string_view word)
{
    static constexpr std::array list = std::to_array<std::string_view>({
        "black", "white", "grey", "gray", "silver", "gold", "golden", "rosegold", "rose", "red", "scarlet", "crimson", "burgundy", "wine", "maroon", "cherry",
        "pink", "hotpink", "blush", "fuchsia", "magenta", "coral", "peach", "salmon", "orange", "apricot", "rust", "copper", "bronze", "brown", "chocolate",
        "coffee", "mocha", "tan", "beige", "nude", "cream", "ivory", "yellow", "mustard", "lemon", "lime", "green", "olive", "sage", "mint", "emerald",
        "forest", "khaki", "teal", "turquoise", "aqua", "cyan", "blue", "navy", "royal", "sky", "baby", "ice", "purple", "violet", "lilac", "lavender",
        "plum", "mauve", "indigo", "light", "dark", "deep", "pale", "pastel", "neon", "hot", "soft", "dusty", "midnight", "snow", "ash", "charcoal", "smoke",
        "pearl", "champagne", "sand", "stone", "taupe", "caramel", "honey", "vanilla", "rainbow", "multi", "leopard", "cheetah", "zebra", "tiger", "snake",
        "python", "cow", "animal", "camo", "plaid", "tartan", "gingham", "checkered", "check", "striped", "stripe", "stripes", "dot", "dots", "polka",
        "floral", "flower", "flowers", "roses", "galaxy", "marble", "glitter", "sequin", "sequins", "sparkle", "holo", "holographic", "chrome", "print",
        "pattern", "tiedye", "ombre"});
    return std::find(list.begin(), list.end(), word) != list.end();
}

// Words that say nothing about a texture that is already in an outfit.
inline bool idleWord(std::string_view word)
{
    static constexpr std::array list = std::to_array<std::string_view>({"tex", "texture", "textures", "map", "color", "colour", "bake", "baked", "atlas",
        "set", "outfit", "1k", "2k", "4k", "hd"});
    return std::find(list.begin(), list.end(), word) != list.end();
}

// What every name in the list has in common, in the first name's order.
inline Words common(const std::vector<Words>& names)
{
    if (names.empty()) return {};
    Words out;
    for (const auto& word : names.front())
        if (std::all_of(names.begin(), names.end(), [&](const Words& other)
            { return std::find(other.begin(), other.end(), word) != other.end(); }) && knownRig({word}).empty())
            out.push_back(word);
    return out;
}

inline Words without(const Words& words, const Words& gone)
{
    Words out;
    for (const auto& word : words)
        if (std::find(gone.begin(), gone.end(), word) == gone.end()) out.push_back(word);
    return out;
}

// "Colour 2" is only a place in the row until something gives it a name.
inline bool unnamed(const std::string& name, std::string_view kind)
{
    return name.size() > kind.size() + 1 && name.compare(0, kind.size(), kind) == 0 && name[kind.size()] == ' '
        && RPCreatorShelfPolicy::digitsOnly(std::string_view(name).substr(kind.size() + 1));
}

// What an outfit knows already, so a file name is read the way its maker means it.
struct Known
{
    std::string key;                     // the outfit's own word, "nova"
    std::vector<Words> phrases;          // its whole name and your shop's, which go as one
    Words noise;                         // single words that say nothing new
    std::set<std::string> colours;       // whole, the way split() writes them: "black", "black leopard"
    std::set<std::string> shades, parts; // their single words
    std::vector<Words> rigs;             // in the rack's order

    void colour(const std::string& name)
    {
        const Words words = split(name);
        if (words.empty() || unnamed(name, "Colour")) return;
        std::string text;
        for (const auto& word : words) { if (!text.empty()) text += ' '; text += word; }
        colours.insert(text);
        shades.insert(words.begin(), words.end());
    }
    void part(const std::string& name) { if (!unnamed(name, "Part")) for (const auto& word : split(name)) parts.insert(word); }
    void rig(const std::string& name) { rigs.push_back(unnamed(name, "Rig") ? Words() : whole(split(name))); }
};

struct File
{
    bool mine = false;  // belongs to this outfit
    std::string part, colour;
    Role role = Role::Colour;
    int rig = -1;       // made for this rig of the outfit
    std::string body;   // made for one the outfit doesn't have
    int doubt = 0;      // 1: its part is a word that could mean anything, 2: so is its colour
};

enum class Sort { Part, Shade, Other };
inline Sort sort(const std::string& word, const Known& known)
{
    // What is on the rack counts first, then what the word usually means.
    if (known.parts.count(word)) return Sort::Part;
    if (known.shades.count(word)) return Sort::Shade;
    return partWord(word) ? Sort::Part : shadeWord(word) ? Sort::Shade : Sort::Other;
}

// Takes the rig out of a file's words: one of the outfit's own, or another body it was made for.
inline void takeRig(Words& words, const Known& known, File& file)
{
    words = whole(words);
    const auto has = [](const Words& list, const std::string& word) { return std::find(list.begin(), list.end(), word) != list.end(); };
    int best = -1, most = 0;
    size_t where = 0;
    for (size_t i = 0; i < known.rigs.size(); ++i)
    {
        const auto& rig = known.rigs[i];
        int score = 0;
        size_t last = 0;
        bool all = !rig.empty(), alone = false;
        for (const auto& word : rig)
        {
            const auto at = std::find(words.begin(), words.end(), word);
            if (at == words.end()) { all = false; continue; }
            ++score;
            last = std::max(last, static_cast<size_t>(at - words.begin()));
            // Half of its name is enough when no other rig shares that half.
            alone |= body(word) && std::none_of(known.rigs.begin(), known.rigs.end(), [&](const Words& other) { return &other != &rig && has(other, word); });
        }
        if (all) score += 100; else if (!alone) continue;
        // "LaraX Petite" goes before "LaraX", and of two rigs in one name the last one is meant.
        if (score > most || (score == most && last > where)) { best = static_cast<int>(i); most = score; where = last; }
    }
    Words rest;
    if (best >= 0)
    {
        for (const auto& word : words)
            if (const auto* other = body(word); !has(known.rigs[static_cast<size_t>(best)], word) && !(other && other->sure)) rest.push_back(word);
        // A peach top is not made for the Peach body.
        const bool shade = std::any_of(words.begin(), words.end(), [&](const std::string& word)
            { return has(known.rigs[static_cast<size_t>(best)], word) && sort(word, known) == Sort::Shade; });
        if (shade && std::all_of(rest.begin(), rest.end(), [&](const std::string& word) { return sort(word, known) == Sort::Part || role(word) != Role::Colour; })) return;
        file.rig = best;
        words = rest;
        return;
    }
    Words gone;
    for (const auto& word : words)
        if (const auto* other = body(word); other && other->sure && !known.shades.count(word) && !known.parts.count(word)) gone.push_back(word); else rest.push_back(word);
    if (gone.empty()) return;
    file.body = knownRig(gone);
    words = rest;
}

// The words a file has for itself, once everything it shares with the outfit is gone. `own` is for files you gave
// to this outfit: they belong to it whatever they are called.
inline Words ownWords(std::string_view name, const Known& known, bool own, File& file)
{
    Words words = split(name);
    const bool called = !known.key.empty() && std::find(words.begin(), words.end(), known.key) != words.end();
    if (!called && !own) return {};
    file.mine = true;
    for (const auto& phrase : known.phrases)
        if (const auto at = phrase.empty() ? words.end() : std::search(words.begin(), words.end(), phrase.begin(), phrase.end()); at != words.end())
            words.erase(at, at + static_cast<std::ptrdiff_t>(phrase.size()));
    if (const auto at = std::find(words.begin(), words.end(), known.key); at != words.end()) words.erase(at);
    words = without(words, known.noise);
    words.erase(std::remove_if(words.begin(), words.end(), [](const std::string& word) { return idleWord(word); }), words.end());
    takeRig(words, known, file);
    while (!words.empty() && role(words.back()) != Role::Colour)
    {
        file.role = role(words.back());
        words.pop_back();
    }
    return words;
}

inline std::string phrase(const Words& words)
{
    std::string out;
    for (const auto& word : words) { if (!out.empty()) out += ' '; out += word; }
    return out;
}

inline File read(std::string_view name, const Known& known, bool own = false)
{
    File out;
    const Words words = ownWords(name, known, own, out);
    if (words.empty()) return out;
    std::vector<Sort> kinds;
    for (const auto& word : words) kinds.push_back(sort(word, known));
    const size_t count = words.size();
    const auto shaded = [&](size_t from, size_t to) { return std::find(kinds.begin() + static_cast<std::ptrdiff_t>(from), kinds.begin() + static_cast<std::ptrdiff_t>(to), Sort::Shade) != kinds.begin() + static_cast<std::ptrdiff_t>(to); };
    size_t from = count, to = count; // where the colour stands
    const auto first = static_cast<size_t>(std::find(kinds.begin(), kinds.end(), Sort::Part) - kinds.begin());
    bool between = false;
    if (first < count)
    {
        size_t last = first;
        for (size_t i = first; i < count; ++i) if (kinds[i] == Sort::Part) last = i;
        // Behind the part, or before it: "top black leopard", "black leopard top".
        if (last + 1 < count && (shaded(last + 1, count) || !(shaded(0, first) || shaded(first, last)))) { from = last + 1; to = count; }
        else if (first > 0 && (shaded(0, first) || !shaded(first, last))) { from = 0; to = first; }
        else if (last > first + 1) { from = first; to = last; between = true; }
    }
    else
    {
        const auto shade = static_cast<size_t>(std::find(kinds.begin(), kinds.end(), Sort::Shade) - kinds.begin());
        from = shade < count ? shade : count > 1 ? count - 1 : count; // without a word we know, the last one is the colour
        out.doubt = shade == count ? 2 : shade ? 1 : 0;
    }
    Words part, colour;
    for (size_t i = 0; i < count; ++i) (i >= from && i < to && !(between && kinds[i] == Sort::Part) ? colour : part).push_back(words[i]);
    out.part = phrase(part);
    out.colour = phrase(colour);
    return out;
}

// What a texture is called when the words everything here shares are gone: "nova_top_black_leopard_legacy" gives "Black Leopard".
inline std::string ownName(std::string_view name, const Known& known)
{
    File file;
    const Words words = ownWords(name, known, true, file);
    Words rest;
    for (const auto& word : words) if (sort(word, known) != Sort::Part) rest.push_back(word);
    return titles(rest.empty() ? words : rest);
}

// "nova" says which outfit a file belongs to. "dress" and "black" don't.
inline bool proper(const std::string& word)
{
    return word.size() > 1 && !partWord(word) && !shadeWord(word) && !idleWord(word) && !body(word) && role(word) == Role::Colour
        && !RPCreatorShelfPolicy::digitsOnly(word);
}

// A word nobody knows is a part when it comes in two colours, or when other files do name parts.
inline bool parted(const std::vector<File>& files)
{
    std::map<std::string, std::set<std::string>> loose;
    return std::any_of(files.begin(), files.end(), [&](const File& file)
    {
        if (!file.mine || file.role != Role::Colour || file.part.empty()) return false;
        if (!file.doubt) return true;
        auto& shades = loose[file.part];
        if (!file.colour.empty()) shades.insert(file.colour);
        return shades.size() > 1;
    });
}
// Where nothing names a part, all of it is the colour: "wild flowers".
inline void settle(File& file, bool parted)
{
    if (!file.doubt || parted || file.part.empty()) return;
    file.colour = file.colour.empty() ? file.part : file.part + " " + file.colour;
    file.part.clear();
}

// Colours that most parts come in. A lone "gold" buckle is not a colourway.
inline std::vector<std::string> colours(const std::vector<File>& files)
{
    std::vector<std::string> order;
    std::map<std::string, std::set<std::string>> parts;
    for (const auto& file : files)
    {
        if (!file.mine || file.role != Role::Colour || file.colour.empty()) continue;
        if (!parts.count(file.colour)) order.push_back(file.colour);
        parts[file.colour].insert(file.part);
    }
    size_t most = 0;
    for (const auto& [colour, list] : parts) most = std::max(most, list.size());
    order.erase(std::remove_if(order.begin(), order.end(), [&](const std::string& colour) { return parts[colour].size() * 2 < most; }), order.end());
    return order;
}

inline std::string replaceAll(std::string text, const std::string& from, const std::string& to)
{
    if (from.empty()) return text;
    for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) text.replace(at, from.size(), to);
    return text;
}

inline std::string join(const Words& words, const std::string& between)
{
    std::string out;
    for (const auto& word : words)
    {
        if (word.empty()) continue;
        if (!out.empty()) out += between;
        out += word;
    }
    return out;
}

// A name in the room it has: never cut inside a letter, and no space left at its end.
inline std::string fit(const std::string& name, size_t most)
{
    std::string out = name.substr(0, most);
    while (!out.empty() && out.size() < name.size() && (static_cast<unsigned char>(name[out.size()]) & 0xc0) == 0x80) out.pop_back();
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// What the grid will call it: plain letters, single spaces, and 63 of them.
inline std::string gridName(const std::string& name)
{
    std::string out;
    for (const char c : RPCreatorShelfPolicy::plain(name))
    {
        const auto u = static_cast<unsigned char>(c);
        const char one = u < 0x20 || u >= 0x7f || c == '|' ? ' ' : c;
        if (one != ' ' || (!out.empty() && out.back() != ' ')) out += one;
    }
    return fit(out, 63);
}

// The same name twice becomes "Nova Black 1" and "Nova Black 2", in the room a name has,
// and never a number that something else on the list is already called.
inline void number(std::vector<std::string>& names, const std::vector<bool>& typed, size_t most = 63)
{
    std::map<std::string, int> count, used;
    for (const auto& name : names) ++count[name];
    std::set<std::string> taken(names.begin(), names.end());
    for (size_t i = 0; i < names.size(); ++i)
        if (count[names[i]] > 1 && !(i < typed.size() && typed[i]))
        {
            const std::string base = names[i];
            std::string name;
            do
            {
                const std::string end = " " + std::to_string(++used[base]);
                name = fit(base, most - end.size()) + end;
            }
            while (taken.count(name));
            taken.insert(name);
            names[i] = name;
        }
}

struct Spot { float across = 0.f, back = 0.f, up = 0.f; };
// Where a mesh's middle stands: columns are colours, and the first rig is at the back, or at the top in the air.
inline Spot spot(int rig, int colour, int rigs, float wide, float deep, float tall, float gapX, float gapY, bool air, float ownTall)
{
    const int row = rigs - 1 - rig;
    Spot out;
    out.across = static_cast<float>(colour) * (wide + gapX);
    out.back = air ? 0.f : static_cast<float>(row) * (deep + gapY);
    out.up = air ? static_cast<float>(row) * (tall + gapY) + tall * .5f : ownTall * .5f;
    return out;
}

struct Extent { float low = 0.f, high = 0.f; };
// Even gaps, left to right, around the middle they already have. Gives how far each one moves.
inline std::vector<float> spread(const std::vector<Extent>& list, float gap)
{
    std::vector<float> moves(list.size(), 0.f);
    if (list.empty()) return moves;
    std::vector<size_t> order(list.size());
    float span = gap * static_cast<float>(list.size() - 1), low = list[0].low, high = list[0].high;
    for (size_t i = 0; i < list.size(); ++i)
    {
        order[i] = i;
        span += list[i].high - list[i].low;
        low = std::min(low, list[i].low);
        high = std::max(high, list[i].high);
    }
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b)
    { return list[a].low + list[a].high < list[b].low + list[b].high; });
    float at = (low + high - span) * .5f;
    for (const size_t i : order)
    {
        moves[i] = at - list[i].low;
        at += list[i].high - list[i].low + gap;
    }
    return moves;
}

// Names that would lie on each other make room: each stays as close as it can to where it belongs, in the same
// order. `at` are the middles they would like, `wide` their sizes. Gives the middles they get.
inline std::vector<float> apart(const std::vector<float>& at, const std::vector<float>& wide, float gap)
{
    struct Block { float sum = 0.f; size_t count = 0; float middle() const { return sum / static_cast<float>(count); } };
    std::vector<float> offset(at.size(), 0.f), out(at.size(), 0.f);
    std::vector<Block> blocks;
    for (size_t i = 0; i < at.size(); ++i)
    {
        if (i) offset[i] = offset[i - 1] + (wide[i - 1] + wide[i]) * .5f + gap;
        blocks.push_back({at[i] - offset[i], 1});
        // Two that push each other settle in the middle, together.
        while (blocks.size() > 1 && blocks[blocks.size() - 2].middle() > blocks.back().middle())
        {
            blocks[blocks.size() - 2].sum += blocks.back().sum;
            blocks[blocks.size() - 2].count += blocks.back().count;
            blocks.pop_back();
        }
    }
    size_t i = 0;
    for (const auto& block : blocks)
        for (size_t k = 0; k < block.count; ++k, ++i) out[i] = block.middle() + offset[i];
    return out;
}

// Which column each copy of one rig stands in, when some are missing: the nearest one, in the same order.
// Both lists go from left to right, and there are never more copies than columns.
inline std::vector<size_t> seats(const std::vector<float>& at, const std::vector<float>& columns)
{
    const size_t copies = std::min(at.size(), columns.size()), across = columns.size();
    constexpr float never = 1e9f;
    std::vector<std::vector<float>> cost(copies + 1, std::vector<float>(across + 1, 0.f));
    for (size_t i = 1; i <= copies; ++i)
        for (size_t j = 0; j <= across; ++j)
            cost[i][j] = j < i ? never : std::min(j > i ? cost[i][j - 1] : never, cost[i - 1][j - 1] + std::abs(at[i - 1] - columns[j - 1]));
    std::vector<size_t> out(copies, 0);
    for (size_t i = copies, j = across; i > 0; --j)
        if (j == i || cost[i][j] < cost[i][j - 1]) out[--i] = j - 1;
    return out;
}

// Boards hung in rows stay in rows. Gives the row of each one, highest first.
inline std::vector<int> rows(const std::vector<Extent>& tall)
{
    std::vector<int> out(tall.size(), 0);
    if (tall.empty()) return out;
    std::vector<size_t> order(tall.size());
    float total = 0.f;
    for (size_t i = 0; i < tall.size(); ++i) { order[i] = i; total += tall[i].high - tall[i].low; }
    const float step = total / static_cast<float>(tall.size()) * .6f;
    const auto middle = [&](size_t i) { return (tall[i].low + tall[i].high) * .5f; };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return middle(a) > middle(b); });
    int row = 0;
    float first = middle(order[0]);
    for (const size_t i : order)
    {
        if (first - middle(i) > step) { ++row; first = middle(i); }
        out[i] = row;
    }
    return out;
}
}
