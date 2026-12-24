/** Creator shelf naming rules: spot file names and suggest a shop name. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace RPCreatorShelfPolicy
{
inline std::string lower(std::string_view text)
{
    std::string out(text);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// The grid keeps plain letters only, so an accented letter becomes its plain one instead of a hole in the name.
inline std::string plain(std::string_view text)
{
    const auto simple = [](char c) { return static_cast<unsigned char>(c) < 0x80; };
    if (std::all_of(text.begin(), text.end(), simple)) return std::string(text);
    // From A with a grave accent to y with two dots, then from A with a bar to the long s.
    static constexpr const char* first[64] = {
        "A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I",
        "D", "N", "O", "O", "O", "O", "O", "x", "O", "U", "U", "U", "U", "Y", "Th", "ss",
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        "d", "n", "o", "o", "o", "o", "o", "-", "o", "u", "u", "u", "u", "y", "th", "y"};
    static constexpr std::string_view second =
        "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
        "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
    static_assert(second.size() == 128);
    const auto byte = [&](size_t at) { return at < text.size() ? static_cast<unsigned>(static_cast<unsigned char>(text[at])) : 0u; };
    std::string out;
    for (size_t i = 0; i < text.size();)
    {
        const unsigned a = byte(i), b = byte(i + 1), c = byte(i + 2);
        unsigned code = a;
        size_t length = 1;
        if ((a & 0xe0u) == 0xc0u && (b & 0xc0u) == 0x80u) { code = ((a & 0x1fu) << 6) | (b & 0x3fu); length = 2; }
        else if ((a & 0xf0u) == 0xe0u && (b & 0xc0u) == 0x80u && (c & 0xc0u) == 0x80u)
        {
            code = ((a & 0x0fu) << 12) | ((b & 0x3fu) << 6) | (c & 0x3fu);
            length = 3;
        }
        if (length == 1) out += text[i];
        else if (code >= 0xc0u && code <= 0xffu) out += first[code - 0xc0u];
        else if (code >= 0x100u && code <= 0x17fu)
        {
            out += second[code - 0x100u];
            if (code == 0x132u || code == 0x152u) out += code == 0x132u ? 'J' : 'E';
            else if (code == 0x133u || code == 0x153u) out += code == 0x133u ? 'j' : 'e';
        }
        else if (code >= 0x218u && code <= 0x21bu) out += "SsTt"[code - 0x218u];
        else if (code >= 0x300u && code <= 0x36fu) {} // only the accent of the letter before it, the way a Mac writes it
        else if ((code >= 0x2018u && code <= 0x201bu) || code == 0x2032u) out += '\'';
        else if (code >= 0x201cu && code <= 0x201fu) out += '"';
        else if (code >= 0x2010u && code <= 0x2015u) out += '-';
        else if (code == 0x2026u) out += "...";
        else if (code == 0xa0u || (code >= 0x2000u && code <= 0x200au) || code == 0x202fu) out += ' ';
        else out.append(text.substr(i, length));
        i += length;
    }
    return out;
}

// The order you would count in: part2 comes before part10.
inline bool before(std::string_view a, std::string_view b)
{
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size())
    {
        if (digit(a[i]) && digit(b[j]))
        {
            while (i < a.size() && a[i] == '0') ++i;
            while (j < b.size() && b[j] == '0') ++j;
            size_t m = i, n = j;
            while (m < a.size() && digit(a[m])) ++m;
            while (n < b.size() && digit(b[n])) ++n;
            if (m - i != n - j) return m - i < n - j; // more digits, a larger number
            if (const int way = a.substr(i, m - i).compare(b.substr(j, n - j)); way != 0) return way < 0;
            i = m;
            j = n;
            continue;
        }
        const int x = std::tolower(static_cast<unsigned char>(a[i])), y = std::tolower(static_cast<unsigned char>(b[j]));
        if (x != y) return x < y;
        ++i;
        ++j;
    }
    return a.size() - i < b.size() - j;
}

inline bool digitsOnly(std::string_view text)
{
    if (text.empty()) return false;
    for (char c : text) if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    return true;
}

// Words that only mean something to the person who made the file.
inline bool workWord(std::string_view word)
{
    const auto w = lower(word);
    if (w == "final" || w == "copy" || w == "new" || w == "test" || w == "wip" || w == "export" || w == "lod0"
        || w == "basecolor" || w == "diffuse" || w == "albedo") return true;
    if (w.size() > 5 && w.compare(0, 5, "final") == 0 && digitsOnly(std::string_view(w).substr(5))) return true;
    if (w.size() > 1 && w[0] == 'v' && digitsOnly(std::string_view(w).substr(1))) return true;
    return digitsOnly(w);
}

inline std::string_view extension(std::string_view name)
{
    const auto dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || name.size() - dot > 5) return {};
    return name.substr(dot + 1);
}

inline bool fileExtension(std::string_view name)
{
    const auto ext = lower(extension(name));
    for (const char* known : {"dae", "fbx", "obj", "gltf", "glb", "png", "jpg", "jpeg", "tga", "bmp", "blend"})
        if (ext == known) return true;
    return false;
}

// True for names like lounge_chair_FINAL3, Object012, recordplayer_v7 or "spkr low (2)".
inline bool fileLike(std::string_view name)
{
    if (name.empty()) return false;
    if (fileExtension(name) || name.find('_') != std::string_view::npos) return true;
    if (name.size() > 3 && name.back() == ')')
    {
        const auto open = name.rfind('(');
        if (open != std::string_view::npos && digitsOnly(name.substr(open + 1, name.size() - open - 2))) return true;
    }
    // A single word that ends in a number: Object012, Cube.001, Mesh3.
    if (name.find(' ') == std::string_view::npos)
    {
        size_t end = name.size();
        while (end > 0 && (std::isdigit(static_cast<unsigned char>(name[end - 1])) || name[end - 1] == '.')) --end;
        if (end > 0 && end < name.size()) return true;
    }
    for (size_t start = 0; start < name.size();)
    {
        auto stop = name.find(' ', start);
        if (stop == std::string_view::npos) stop = name.size();
        const auto word = lower(name.substr(start, stop - start));
        if (word == "final" || (word.size() > 1 && word[0] == 'v' && digitsOnly(std::string_view(word).substr(1)))) return true;
        start = stop + 1;
    }
    return false;
}

// A tidy first guess the creator can change: "lounge_chair_FINAL3" becomes "Lounge chair".
inline std::string suggest(std::string_view name)
{
    std::string text(name);
    if (fileExtension(text)) text.erase(text.size() - extension(text).size() - 1);
    if (!text.empty() && text.back() == ')')
        if (const auto open = text.rfind('('); open != std::string::npos && digitsOnly(std::string_view(text).substr(open + 1, text.size() - open - 2)))
            text.erase(open);
    for (auto& c : text) if (c == '_' || c == '-' || c == '.') c = ' ';
    std::vector<std::string> words;
    for (size_t start = 0; start < text.size();)
    {
        auto stop = text.find(' ', start);
        if (stop == std::string::npos) stop = text.size();
        std::string word = text.substr(start, stop - start);
        start = stop + 1;
        if (word.empty() || workWord(word)) continue;
        // Object012 keeps its word and loses the number.
        while (word.size() > 1 && std::isdigit(static_cast<unsigned char>(word.back()))) word.pop_back();
        bool shout = word.size() > 3;
        for (char c : word) if (std::islower(static_cast<unsigned char>(c))) { shout = false; break; }
        words.push_back(shout ? lower(word) : word);
    }
    std::string out;
    for (const auto& word : words) { if (!out.empty()) out += ' '; out += word; }
    if (out.empty()) return std::string(name);
    out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    for (size_t i = 1; i < out.size(); ++i)
        if (out[i - 1] == ' ' && i + 1 < out.size() && std::isupper(static_cast<unsigned char>(out[i])) && std::islower(static_cast<unsigned char>(out[i + 1])))
            out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    return out;
}
}
