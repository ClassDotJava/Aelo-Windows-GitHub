/** Selecting chat with the mouse: which letters of which message, which word, and what a copy holds.
 * No viewer types here, so it can be tested on its own. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace AeloChatTextPolicy
{
struct Spot { int message = 0, letter = 0; }; // between two letters of one message, counted from the top
struct Span
{
    int from = 0, to = 0;
    bool empty() const { return from >= to; }
    bool holds(int letter) const { return !empty() && letter >= from && letter <= to; }
};

// How much of one message is selected when you drag from one spot to another, up or down.
inline Span span(int message, int letters, Spot from, Spot to)
{
    if (to.message < from.message || (to.message == from.message && to.letter < from.letter)) std::swap(from, to);
    if (message < from.message || message > to.message) return {};
    return {message == from.message ? std::clamp(from.letter, 0, letters) : 0,
            message == to.message ? std::clamp(to.letter, 0, letters) : letters};
}

// The word under the pointer. `inWord` says which letters make words.
template <class Text, class InWord>
Span word(const Text& text, int at, InWord inWord)
{
    const int size = int(text.size());
    if (size < 1) return {};
    at = std::clamp(at, 0, size - 1);
    const auto quote = [&](int i) { return text[std::size_t(i)] == '\'' || text[std::size_t(i)] == 0x2019; };
    const auto part = [&](int i)
    {
        if (inWord(text[std::size_t(i)])) return true;
        return quote(i) && i > 0 && i + 1 < size && inWord(text[std::size_t(i - 1)]) && inWord(text[std::size_t(i + 1)]); // "don't"
    };
    if (!part(at) && at > 0 && part(at - 1)) --at; // right behind the last letter
    if (!part(at)) return text[std::size_t(at)] == ' ' || text[std::size_t(at)] == '\n' ? Span{} : Span{at, at + 1};
    Span out{at, at + 1};
    while (out.from > 0 && part(out.from - 1)) --out.from;
    while (out.to < size && part(out.to)) ++out.to;
    return out;
}

// One message is copied as you see it. Several are copied like a log, each with its time and name in front,
// except when you started in the middle of one. `instead` stands for a picture without words.
template <class Text>
struct Piece { Text head, text, instead; Span span; };
template <class Text>
Text copied(const std::vector<Piece<Text>>& list)
{
    Text out;
    const bool several = list.size() > 1;
    for (const auto& piece : list)
    {
        const bool wordless = piece.text.empty();
        if (wordless ? piece.instead.empty() : piece.span.empty()) continue;
        if (!out.empty()) out += typename Text::value_type('\n');
        if (several && (wordless || piece.span.from == 0)) out += piece.head;
        out += wordless ? piece.instead : piece.text.substr(std::size_t(piece.span.from), std::size_t(piece.span.to - piece.span.from));
    }
    return out;
}
}
