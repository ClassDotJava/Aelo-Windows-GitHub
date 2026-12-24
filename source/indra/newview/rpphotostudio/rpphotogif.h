/** A small moving-picture (GIF) writer for photo mode's Loop. No viewer
 * dependency. Colours are chosen from all frames together, so nothing
 * flickers, and an ordered pattern hides the steps between them.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace RPPhotoGif
{
using Bytes = std::vector<std::uint8_t>;
struct Frame { const std::uint8_t* rgb = nullptr; }; // width*height*3, bottom row first

namespace detail
{
struct Box { std::vector<std::array<std::uint32_t, 4>> cells; std::uint64_t weight = 0; };
// Median cut over a 5-bit histogram.
inline std::vector<std::array<std::uint8_t, 3>> palette(const std::vector<Frame>& frames, std::size_t pixels)
{
    std::vector<std::uint32_t> counts(32768);
    const std::size_t step = std::max<std::size_t>(1, frames.size() * pixels / 2000000);
    for (const auto& frame : frames)
        for (std::size_t i = 0; i < pixels; i += step)
        {
            const auto* p = frame.rgb + i * 3;
            ++counts[(p[0] >> 3) << 10 | (p[1] >> 3) << 5 | p[2] >> 3];
        }
    Box all;
    for (std::uint32_t i = 0; i < counts.size(); ++i)
        if (counts[i]) { all.cells.push_back({i >> 10, i >> 5 & 31, i & 31, counts[i]}); all.weight += counts[i]; }
    std::vector<Box> boxes;
    if (!all.cells.empty()) boxes.push_back(std::move(all));
    while (boxes.size() < 256)
    {
        // Split the box that holds the most, across its longest side.
        int best = -1, axis = 0; double most = 0.;
        for (int b = 0; b < int(boxes.size()); ++b)
        {
            if (boxes[std::size_t(b)].cells.size() < 2) continue;
            for (int a = 0; a < 3; ++a)
            {
                std::uint32_t low = 255, high = 0;
                for (const auto& c : boxes[std::size_t(b)].cells) { low = std::min(low, c[std::size_t(a)]); high = std::max(high, c[std::size_t(a)]); }
                const double score = double(high - low) * (a == 1 ? 1.4 : 1.) * std::pow(double(boxes[std::size_t(b)].weight), .5);
                if (high > low && score > most) { most = score; best = b; axis = a; }
            }
        }
        if (best < 0) break;
        Box box = std::move(boxes[std::size_t(best)]);
        std::sort(box.cells.begin(), box.cells.end(), [axis](const auto& a, const auto& b) { return a[std::size_t(axis)] < b[std::size_t(axis)]; });
        std::uint64_t seen = 0; std::size_t cut = 1;
        for (std::size_t i = 0; i + 1 < box.cells.size(); ++i) { seen += box.cells[i][3]; cut = i + 1; if (seen * 2 >= box.weight) break; }
        Box right;
        right.cells.assign(box.cells.begin() + std::ptrdiff_t(cut), box.cells.end());
        box.cells.resize(cut);
        for (auto* part : {&box, &right}) { part->weight = 0; for (const auto& c : part->cells) part->weight += c[3]; }
        boxes[std::size_t(best)] = std::move(box);
        boxes.push_back(std::move(right));
    }
    std::vector<std::array<std::uint8_t, 3>> colours;
    for (const auto& box : boxes)
    {
        std::array<double, 3> sum{};
        for (const auto& c : box.cells) for (std::size_t a = 0; a < 3; ++a) sum[a] += (double(c[a]) * 8. + 4.) * double(c[3]);
        std::array<std::uint8_t, 3> colour{};
        for (std::size_t a = 0; a < 3; ++a) colour[a] = std::uint8_t(std::min(255., sum[a] / double(std::max<std::uint64_t>(1, box.weight))));
        colours.push_back(colour);
    }
    colours.resize(256);
    return colours;
}

class Bits
{
public:
    explicit Bits(Bytes& out) : mOut(out) {}
    void put(std::uint32_t code, int size)
    {
        mHeld |= code << mCount; mCount += size;
        while (mCount >= 8) { byte(std::uint8_t(mHeld & 255)); mHeld >>= 8; mCount -= 8; }
    }
    void finish() { if (mCount > 0) byte(std::uint8_t(mHeld & 255)); flush(); mOut.push_back(0); }
private:
    void byte(std::uint8_t b) { mBlock[mSize++] = b; if (mSize == 255) flush(); }
    void flush() { if (!mSize) return; mOut.push_back(std::uint8_t(mSize)); mOut.insert(mOut.end(), mBlock.begin(), mBlock.begin() + mSize); mSize = 0; }
    Bytes& mOut; std::uint32_t mHeld = 0; int mCount = 0, mSize = 0; std::array<std::uint8_t, 255> mBlock{};
};

inline void lzw(Bytes& out, const Bytes& pixels)
{
    out.push_back(8);
    Bits bits(out);
    constexpr std::uint32_t clear = 256, end = 257;
    std::vector<std::int16_t> next(4096 * 256, -1);
    std::uint32_t free = 258; int size = 9;
    bits.put(clear, size);
    int at = pixels.empty() ? 0 : pixels[0];
    for (std::size_t i = 1; i < pixels.size(); ++i)
    {
        auto& child = next[std::size_t(at) * 256 + pixels[i]];
        if (child >= 0) { at = child; continue; }
        bits.put(std::uint32_t(at), size);
        if (free < 4096)
        {
            child = std::int16_t(free);
            if (free == (1u << size) && size < 12) ++size;
            ++free;
        }
        else
        {
            bits.put(clear, size);
            std::fill(next.begin(), next.end(), std::int16_t(-1));
            free = 258; size = 9;
        }
        at = pixels[i];
    }
    if (!pixels.empty()) bits.put(std::uint32_t(at), size);
    bits.put(end, size);
    bits.finish();
}
}

// order: which frame to show when, so a loop can play forward and back again.
inline Bytes encode(const std::vector<Frame>& frames, const std::vector<int>& order, int width, int height, int hundredths,
    const std::atomic<bool>* cancel = nullptr)
{
    Bytes out;
    if (frames.empty() || order.empty() || width < 1 || height < 1 || width > 4096 || height > 4096) return out;
    for (const auto& frame : frames) if (!frame.rgb) return out;
    const std::size_t pixels = std::size_t(width) * std::size_t(height);
    const auto colours = detail::palette(frames, pixels);
    // Nearest colour for each 5-bit cell, worked out once.
    Bytes nearestOf(32768);
    for (int i = 0; i < 32768; ++i)
    {
        const int r = (i >> 10) * 8 + 4, g = (i >> 5 & 31) * 8 + 4, b = (i & 31) * 8 + 4;
        int best = 0, distance = 1 << 30;
        for (int c = 0; c < 256; ++c)
        {
            const int dr = r - colours[std::size_t(c)][0], dg = g - colours[std::size_t(c)][1], db = b - colours[std::size_t(c)][2];
            const int d = dr * dr * 3 + dg * dg * 6 + db * db;
            if (d < distance) { distance = d; best = c; }
        }
        nearestOf[std::size_t(i)] = std::uint8_t(best);
    }
    const auto word = [&out](int v) { out.push_back(std::uint8_t(v & 255)); out.push_back(std::uint8_t(v >> 8 & 255)); };
    for (const char c : {'G', 'I', 'F', '8', '9', 'a'}) out.push_back(std::uint8_t(c));
    word(width); word(height);
    out.push_back(0xF7); out.push_back(0); out.push_back(0);
    for (const auto& colour : colours) out.insert(out.end(), colour.begin(), colour.end());
    const std::array<std::uint8_t, 19> forever{{0x21, 0xFF, 11, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0', 3, 1, 0, 0, 0}};
    out.insert(out.end(), forever.begin(), forever.end());
    constexpr std::array<int, 16> pattern{{0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}};
    std::vector<Bytes> packed(frames.size());
    Bytes pixelsOut(pixels);
    for (const int index : order)
    {
        if (cancel && cancel->load()) return {};
        if (index < 0 || std::size_t(index) >= frames.size()) return {};
        auto& done = packed[std::size_t(index)];
        if (done.empty())
        {
            const auto* rgb = frames[std::size_t(index)].rgb;
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                {
                    const auto* p = rgb + (std::size_t(height - 1 - y) * std::size_t(width) + std::size_t(x)) * 3;
                    const int lift = (pattern[std::size_t((y & 3) * 4 + (x & 3))] - 7) * 10 / 16;
                    const auto cell = [lift](int v) { return std::clamp(v + lift, 0, 255) >> 3; };
                    pixelsOut[std::size_t(y) * std::size_t(width) + std::size_t(x)] = nearestOf[std::size_t(cell(p[0]) << 10 | cell(p[1]) << 5 | cell(p[2]))];
                }
            detail::lzw(done, pixelsOut);
        }
        for (const int b : {0x21, 0xF9, 4, 4, hundredths & 255, hundredths >> 8 & 255, 0, 0, 0x2C, 0, 0, 0, 0}) out.push_back(std::uint8_t(b));
        word(width); word(height);
        out.push_back(0);
        out.insert(out.end(), done.begin(), done.end());
    }
    out.push_back(0x3B);
    return out;
}
// 0 1 2 3 2 1: plays there and back, so the loop has no jump.
inline std::vector<int> thereAndBack(int count)
{
    std::vector<int> order;
    for (int i = 0; i < count; ++i) order.push_back(i);
    for (int i = count - 2; i > 0; --i) order.push_back(i);
    return order;
}
}
