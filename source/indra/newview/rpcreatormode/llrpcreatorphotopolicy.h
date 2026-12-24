/** Creator Mode's product pictures: how far away they are taken, what is behind the clothes, how all colours share one
 * picture, and what the files are called. No viewer types here, so all of it can be tested on its own. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace RPCreatorPhotoPolicy
{
enum class Backdrop { Clear, White, Grey, Dark };
constexpr int kBackdrops = 4;
constexpr float kLens = .314f;  // 18 degrees from top to bottom: a long lens, so nothing bulges
constexpr float kFilled = .84f; // how much of the picture the clothes may fill

// Straight colour and coverage with the lowest row first, as the viewer keeps its own pictures.
struct Image
{
    int wide = 0, high = 0;
    std::vector<std::uint8_t> rgba;
    Image() = default;
    Image(int w, int h) : wide(w), high(h), rgba(std::size_t(w) * std::size_t(h) * 4) {}
    bool empty() const { return rgba.empty(); }
    std::uint8_t* at(int x, int y) { return rgba.data() + (std::size_t(y) * std::size_t(wide) + std::size_t(x)) * 4; }
    const std::uint8_t* at(int x, int y) const { return rgba.data() + (std::size_t(y) * std::size_t(wide) + std::size_t(x)) * 4; }
};

struct Area
{
    int left = 0, bottom = 0, right = 0, top = 0; // right and top are one past the end
    bool empty() const { return right <= left || top <= bottom; }
    int wide() const { return right - left; }
    int high() const { return top - bottom; }
};

// Where the camera aims: metres to the right and up from the middle of the box round the clothes, and how far away
// from its front. The box is only a first guess, because clothes rarely fill it.
struct Aim { float across = 0.f, up = 0.f, away = 1.f; };
inline Aim aim(float halfAcross, float halfUp)
{
    return {0.f, 0.f, std::max({halfAcross, halfUp, .05f}) / (std::tan(kLens * .5f) * kFilled)};
}

inline std::uint8_t rounded(float value) { return std::uint8_t(std::clamp(value, 0.f, 255.f) + .5f); }

// Half as large. Four dots become one, and a dot without clothes on it doesn't colour the edge.
inline Image half(const std::uint8_t* from, int wide, int high)
{
    Image out(wide / 2, high / 2);
    for (int y = 0; y < out.high; ++y)
        for (int x = 0; x < out.wide; ++x)
        {
            const std::uint8_t* row = from + std::size_t(y) * 2 * std::size_t(wide) * 4 + std::size_t(x) * 8;
            const std::uint8_t* const dots[4] = {row, row + 4, row + std::size_t(wide) * 4, row + std::size_t(wide) * 4 + 4};
            int sum[3] = {0, 0, 0}, cover = 0;
            for (const auto* dot : dots)
            {
                cover += dot[3];
                for (int c = 0; c < 3; ++c) sum[c] += dot[c] * dot[3];
            }
            auto* to = out.at(x, y);
            if (cover) for (int c = 0; c < 3; ++c) to[c] = std::uint8_t((sum[c] + cover / 2) / cover);
            to[3] = std::uint8_t((cover + 2) / 4);
        }
    return out;
}

// The part of a clear picture with something on it.
inline Area inked(const Image& image)
{
    Area out{image.wide, image.high, 0, 0};
    for (int y = 0; y < image.high; ++y)
        for (int x = 0; x < image.wide; ++x)
            if (image.at(x, y)[3] > 6)
            {
                out.left = std::min(out.left, x);
                out.right = std::max(out.right, x + 1);
                out.bottom = std::min(out.bottom, y);
                out.top = std::max(out.top, y + 1);
            }
    return out;
}

inline Area both(const Area& a, const Area& b)
{
    if (a.empty()) return b;
    if (b.empty()) return a;
    return {std::min(a.left, b.left), std::min(a.bottom, b.bottom), std::max(a.right, b.right), std::max(a.top, b.top)};
}

// The first picture shows where the clothes really are. True when it is worth taking again, closer and in the middle.
inline bool better(Aim& aim, const Area& seen, int edge)
{
    if (seen.empty() || edge < 1) return false;
    const float tall = 2.f * std::tan(kLens * .5f) * aim.away, size = float(edge);
    const float right = (float(seen.left + seen.right) * .5f / size - .5f) * tall, high = (float(seen.bottom + seen.top) * .5f / size - .5f) * tall;
    const float filled = float(std::max(seen.wide(), seen.high())) / size;
    const bool cut = seen.left <= 0 || seen.bottom <= 0 || seen.right >= edge || seen.top >= edge;
    if (!cut && std::abs(right) < tall * .015f && std::abs(high) < tall * .015f && filled > kFilled * .94f && filled < kFilled * 1.04f) return false;
    aim.across += right;
    aim.up += high;
    // What was cut off is larger than it looks.
    aim.away = std::clamp(aim.away * (cut ? 1.35f : filled / kFilled), .12f, 200.f);
    return true;
}

// Puts a part of one picture into a box of another, as large as the box. Every dot counts as much as it covers.
inline void fitted(const Image& from, const Area& part, Image& to, int left, int bottom, int wide, int high)
{
    if (part.empty() || wide < 1 || high < 1) return;
    const float across = float(part.wide()) / float(wide), up = float(part.high()) / float(high);
    for (int y = std::max(0, -bottom); y < high && bottom + y < to.high; ++y)
    {
        const float low = float(part.bottom) + float(y) * up, top = low + up;
        for (int x = std::max(0, -left); x < wide && left + x < to.wide; ++x)
        {
            const float first = float(part.left) + float(x) * across, last = first + across;
            float sum[3] = {0.f, 0.f, 0.f}, cover = 0.f, all = 0.f;
            for (int v = int(low); v < part.top && float(v) < top; ++v)
            {
                const float tall = std::min(top, float(v + 1)) - std::max(low, float(v));
                for (int u = int(first); u < part.right && float(u) < last; ++u)
                {
                    const float share = tall * (std::min(last, float(u + 1)) - std::max(first, float(u)));
                    const auto* dot = from.at(u, v);
                    const float weight = share * float(dot[3]);
                    all += share;
                    cover += weight;
                    for (int c = 0; c < 3; ++c) sum[c] += weight * float(dot[c]);
                }
            }
            auto* dot = to.at(left + x, bottom + y);
            if (cover <= 0.f || all <= 0.f) continue;
            for (int c = 0; c < 3; ++c) dot[c] = rounded(sum[c] / cover);
            dot[3] = rounded(cover / all);
        }
    }
}

// How many colours stand beside each other, so that each is as large as it can be.
struct Grid { int across = 1, down = 1; float scale = 1.f; int gap = 0; };
inline Grid grid(int count, int wide, int high, int edge)
{
    Grid out;
    out.gap = edge * 3 / 100;
    const float room = float(edge) * kFilled;
    float best = 0.f;
    for (int across = 1; across <= std::max(1, count); ++across)
    {
        const int down = (count + across - 1) / across;
        const float scale = std::min((room - float(out.gap * (across - 1))) / float(across * std::max(1, wide)),
                                     (room - float(out.gap * (down - 1))) / float(down * std::max(1, high)));
        if (scale < best - .0001f) continue; // as large as before, but with more beside each other
        best = scale;
        out.across = across;
        out.down = down;
    }
    out.scale = std::clamp(best, .01f, 1.f);
    return out;
}

// Every colour in one clear picture, all cut to the same size so they line up.
inline Image together(const std::vector<const Image*>& cuts, int edge)
{
    Image out(edge, edge);
    Area part;
    for (const auto* cut : cuts) part = both(part, inked(*cut));
    if (part.empty()) return out;
    const int count = int(cuts.size());
    const Grid plan = grid(count, part.wide(), part.high(), edge);
    const int wide = std::max(1, int(float(part.wide()) * plan.scale)), high = std::max(1, int(float(part.high()) * plan.scale));
    const int tall = plan.down * high + (plan.down - 1) * plan.gap, top = (edge + tall) / 2;
    for (int i = 0; i < count; ++i)
    {
        const int row = i / plan.across, here = std::min(plan.across, count - row * plan.across); // a shorter last row stands in the middle
        const int left = (edge - here * wide - (here - 1) * plan.gap) / 2 + (i % plan.across) * (wide + plan.gap);
        fitted(*cuts[std::size_t(i)], part, out, left, top - (row + 1) * high - row * plan.gap, wide, high);
    }
    return out;
}

// What is behind the clothes: lighter in the middle, with grain too fine to see, so the fade has no steps.
inline float tone(Backdrop backdrop, float u, float v)
{
    const float x = (u - .5f) * 1.15f, y = v - .54f;
    const float away = std::clamp(std::sqrt(x * x + y * y) / .72f, 0.f, 1.f), fade = away * away * (3.f - 2.f * away);
    switch (backdrop)
    {
    case Backdrop::Grey: return .83f - .20f * fade;
    case Backdrop::Dark: return .175f - .105f * fade;
    default: return 1.f - .055f * fade;
    }
}

// The soft shadow the clothes throw on it, worked out small because it is only a blur.
struct Shadow
{
    int wide = 0, high = 0, step = 8;
    std::vector<float> dark;
    float at(float x, float y) const
    {
        x = std::clamp(x / float(step) - .5f, 0.f, float(wide - 1));
        y = std::clamp(y / float(step) - .5f, 0.f, float(high - 1));
        const int u = std::min(int(x), std::max(0, wide - 2)), v = std::min(int(y), std::max(0, high - 2));
        const float a = x - float(u), b = y - float(v);
        const auto spot = [this](int i, int j) { return dark[std::size_t(std::min(j, high - 1)) * std::size_t(wide) + std::size_t(std::min(i, wide - 1))]; };
        return (spot(u, v) * (1.f - a) + spot(u + 1, v) * a) * (1.f - b) + (spot(u, v + 1) * (1.f - a) + spot(u + 1, v + 1) * a) * b;
    }
};
inline Shadow shadow(const Image& cut)
{
    Shadow out;
    out.step = std::max(1, cut.wide / 160);
    out.wide = std::max(1, cut.wide / out.step);
    out.high = std::max(1, cut.high / out.step);
    out.dark.assign(std::size_t(out.wide) * std::size_t(out.high), 0.f);
    for (int y = 0; y < out.high; ++y)
        for (int x = 0; x < out.wide; ++x)
        {
            int sum = 0;
            for (int v = 0; v < out.step; ++v) for (int u = 0; u < out.step; ++u) sum += cut.at(x * out.step + u, y * out.step + v)[3];
            out.dark[std::size_t(y) * std::size_t(out.wide) + std::size_t(x)] = float(sum) / (255.f * float(out.step * out.step));
        }
    // Three plain blurs after each other are as good as a round one.
    const int reach = std::max(1, out.wide / 45);
    std::vector<float> next(out.dark.size());
    for (int pass = 0; pass < 6; ++pass)
    {
        const bool sideways = pass % 2 == 0;
        for (int y = 0; y < out.high; ++y)
            for (int x = 0; x < out.wide; ++x)
            {
                float sum = 0.f;
                for (int k = -reach; k <= reach; ++k)
                {
                    const int u = sideways ? x + k : x, v = sideways ? y : y + k;
                    if (u >= 0 && v >= 0 && u < out.wide && v < out.high) sum += out.dark[std::size_t(v) * std::size_t(out.wide) + std::size_t(u)];
                }
                next[std::size_t(y) * std::size_t(out.wide) + std::size_t(x)] = sum / float(2 * reach + 1);
            }
        out.dark.swap(next);
    }
    return out;
}

inline Image laid(const Image& cut, Backdrop backdrop)
{
    if (backdrop == Backdrop::Clear || cut.empty()) return cut;
    Image out(cut.wide, cut.high);
    const Shadow soft = shadow(cut);
    const float deep = backdrop == Backdrop::Dark ? .55f : backdrop == Backdrop::Grey ? .30f : .20f, drop = float(cut.high) * .016f;
    for (int y = 0; y < cut.high; ++y)
        for (int x = 0; x < cut.wide; ++x)
        {
            const float grain = std::fmod(52.9829189f * std::fmod(.06711056f * float(x) + .00583715f * float(y), 1.f), 1.f) - .5f;
            const float behind = tone(backdrop, (float(x) + .5f) / float(cut.wide), (float(y) + .5f) / float(cut.high))
                * (1.f - deep * soft.at(float(x), float(y) + drop)) * 255.f + grain;
            const auto* dot = cut.at(x, y);
            auto* to = out.at(x, y);
            const float cover = float(dot[3]) / 255.f;
            for (int c = 0; c < 3; ++c) to[c] = rounded(float(dot[c]) * cover + behind * (1.f - cover));
            to[3] = 255;
        }
    return out;
}

// For the panel. Clear pictures stay clear.
inline Image thumb(const Image& image, int edge)
{
    Image out(edge, edge);
    fitted(image, {0, 0, image.wide, image.high}, out, 0, 0, edge, edge);
    return out;
}

// A name that every computer can keep a file under.
inline std::string fileName(const std::string& text)
{
    std::string out;
    for (const char letter : text)
    {
        const auto code = static_cast<unsigned char>(letter);
        const bool bad = code < 32 || code == 127 || std::string("\\/:*?\"<>|").find(letter) != std::string::npos;
        if (bad || letter == ' ') { if (!out.empty() && out.back() != ' ') out += ' '; }
        else out += letter;
    }
    if (out.size() > 80)
    {
        out.resize(80);
        // Never in the middle of a letter that takes several bytes.
        std::size_t start = out.size();
        while (start > 0 && (static_cast<unsigned char>(out[start - 1]) & 0xC0) == 0x80) --start;
        if (start > 0 && static_cast<unsigned char>(out[start - 1]) >= 0xC0) out.resize(start - 1);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    while (!out.empty() && (out.front() == ' ' || out.front() == '.')) out.erase(0, 1);
    std::string plain;
    for (const char letter : out.substr(0, out.find('.'))) plain += letter >= 'a' && letter <= 'z' ? char(letter - 'a' + 'A') : letter;
    const bool port = plain.size() == 4 && (plain.rfind("COM", 0) == 0 || plain.rfind("LPT", 0) == 0) && plain[3] >= '0' && plain[3] <= '9';
    if (port || plain == "CON" || plain == "PRN" || plain == "AUX" || plain == "NUL") out = "_" + out;
    return out.empty() ? "Outfit" : out;
}
}
