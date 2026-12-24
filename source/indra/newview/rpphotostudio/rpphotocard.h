/** Finished cards for photo mode: instant print, cinema bars, magazine cover,
 * ticket, date stamp and the four-shot strip. Pixels only, bottom row first,
 * no viewer dependency.
 *
 * A frame is a list of marks (paper, shades, words, notches) worked out once
 * for a picture of a given size. The saved photo and the picture on screen are
 * both painted from that one list, so what you see is what you keep. A frame
 * never changes the size or shape of the photo: paper covers its edges, and the
 * part left open is exactly the part of the scene that shows through.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace RPPhotoCard
{
enum Frame { None, Instant, Cinema, Cover, Ticket, Stamp, kFrames };
inline const std::array<const char*, kFrames>& names()
{
    static const std::array<const char*, kFrames> all{{"None", "Instant", "Cinema", "Cover", "Ticket", "Date stamp"}};
    return all;
}
// Words already drawn by the viewer's fonts: how much of each pixel is ink.
// Frame words are a whole line of the font tall, so letters keep one size and
// one baseline whatever is typed.
struct Art
{
    int w = 0, h = 0;
    std::vector<std::uint8_t> ink;
    bool empty() const { return w < 1 || h < 1 || ink.size() < std::size_t(w) * std::size_t(h); }
};
struct Labels { Art title, line, small; }; // masthead or caption, second line, fine print
struct View { const std::uint8_t* data = nullptr; int w = 0, h = 0, components = 3; bool valid() const { return data && w > 0 && h > 0 && components >= 3; } };
struct Picture
{
    int w = 0, h = 0;
    std::vector<std::uint8_t> rgb;
    bool valid() const { return w > 0 && h > 0 && rgb.size() == std::size_t(w) * std::size_t(h) * 3; }
};
using Colour = std::array<int, 3>;
struct Box { int x = 0, y = 0, w = 0, h = 0; };

// Colours you can give a frame. The first of each list is the frame's own.
struct Tone { const char* name; Colour colour; };
inline constexpr std::array<Tone, 10> inks{{{"Frame's own", {0, 0, 0}}, {"White", {255, 255, 255}}, {"Cream", {246, 236, 214}}, {"Black", {24, 24, 28}},
    {"Gold", {232, 190, 104}}, {"Rose", {255, 150, 178}}, {"Red", {214, 58, 58}}, {"Sky", {124, 190, 255}}, {"Mint", {140, 226, 190}}, {"Lilac", {190, 164, 255}}}};
inline constexpr std::array<Tone, 9> papers{{{"Frame's own", {0, 0, 0}}, {"White", {252, 252, 250}}, {"Cream", {243, 231, 208}}, {"Black", {16, 16, 20}},
    {"Blush", {250, 214, 220}}, {"Sky", {208, 228, 246}}, {"Sage", {210, 226, 208}}, {"Kraft", {196, 160, 116}}, {"Lilac", {224, 214, 246}}}};
// ink and paper are places in the lists above. inkRGB and paperRGB are colours picked
// on the wheel (0xRRGGBB); a picked colour wins, and is kept exactly as picked.
struct Style { int ink = 0, paper = 0, inkRGB = -1, paperRGB = -1; };
inline Colour picked(int rgb) { return {(rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255}; }
inline bool ownInk(Style s) { return s.inkRGB < 0 && (s.ink <= 0 || s.ink >= int(inks.size())); }
inline bool ownPaper(Style s) { return s.paperRGB < 0 && (s.paper <= 0 || s.paper >= int(papers.size())); }
// Which choices a frame has.
inline bool hasWords(Frame frame) { return frame == Instant || frame == Cinema || frame == Cover || frame == Ticket || frame == Stamp; }
inline bool hasPaper(Frame frame) { return frame == Instant || frame == Cinema || frame == Ticket; }
inline bool hasCaption(Frame frame) { return frame == Instant || frame == Cinema || frame == Cover; }

inline int light(Colour c) { return (c[0] * 299 + c[1] * 587 + c[2] * 114) / 1000; }
inline Colour mixed(Colour a, Colour b, int share) // share of b, 0 to 100
{
    Colour out{};
    for (std::size_t k = 0; k < 3; ++k) out[k] = (a[k] * (100 - share) + b[k] * share + 50) / 100;
    return out;
}
// Words can always be read on their paper.
inline Colour readable(Colour ink, Colour paper)
{
    if (std::abs(light(ink) - light(paper)) >= 70) return ink;
    return light(paper) > 128 ? Colour{30, 28, 34} : Colour{250, 248, 244};
}
inline Colour paperOf(Frame frame, Style s)
{
    if (s.paperRGB >= 0) return picked(s.paperRGB);
    if (!ownPaper(s)) return papers[std::size_t(s.paper)].colour;
    return frame == Ticket ? Colour{243, 231, 208} : frame == Cinema ? Colour{0, 0, 0} : Colour{251, 250, 246};
}
inline Colour inkOf(Frame frame, Style s)
{
    if (s.inkRGB >= 0) return picked(s.inkRGB);
    const Colour own = frame == Cover ? Colour{255, 217, 184} : frame == Stamp ? Colour{255, 176, 96} : frame == Cinema ? Colour{255, 255, 255} :
        frame == Ticket ? Colour{58, 46, 40} : Colour{46, 44, 52};
    const Colour ink = ownInk(s) ? own : inks[std::size_t(s.ink)].colour;
    return frame == Instant || frame == Ticket ? readable(ink, paperOf(frame, s)) : ink;
}

// The whole card is the photo's own size. This is the part of it the scene shows through.
struct Plan { int w = 0, h = 0; Box photo; };
inline int ticketStub(int w, int h)
{
    const int unit = std::max(1, std::min(w, h));
    return std::max(2, std::min(unit * 36 / 100, (w >= h ? w : h) * 30 / 100));
}
inline Plan plan(Frame frame, int w, int h)
{
    const int unit = std::max(1, std::min(w, h));
    Plan p{w, h, {0, 0, w, h}};
    if (frame == Instant)
    {
        const int side = std::max(1, unit * 45 / 1000), foot = std::max(2, unit * 19 / 100);
        p.photo = {side, foot, w - side * 2, h - side - foot};
    }
    else if (frame == Ticket)
    {
        // The stub goes on the long side's end: at the right of a wide photo, at the foot of a tall one.
        const int edge = std::max(1, unit * 4 / 100), stub = ticketStub(w, h);
        if (w >= h) p.photo = {edge, edge, w - stub - edge * 2, h - edge * 2};
        else p.photo = {edge, stub + edge, w - edge * 2, h - stub - edge * 2};
    }
    p.photo.w = std::max(1, p.photo.w);
    p.photo.h = std::max(1, p.photo.h);
    return p;
}

// One mark of a frame.
struct Mark
{
    enum Kind { Fill, Fade, Words, Hole } kind = Fill;
    // Fill and Fade: the area. Words: x is where they hang from, y the foot of
    // their line, w the most room, h the line's height. Hole: unused.
    Box box;
    Colour colour{};
    int ink = 255;      // strength, 0 to 255; a Fade's strength at its foot
    int to = 0;         // Fade: strength at its top
    int which = 0;      // Words: 0 title, 1 line, 2 small
    int align = 0;      // Words: 0 left, 1 centre, 2 right of x
    double cx = 0., cy = 0., r = 0.; // Hole
};

// Where a line of words lands: never wider than its room, and centred in its line when it had to shrink.
struct Placed { int x = 0, y = 0, w = 0, h = 0; };
inline Placed place(const Mark& m, int artW, int artH)
{
    if (artW < 1 || artH < 1 || m.box.w < 1 || m.box.h < 1) return {};
    double scale = double(m.box.h) / artH;
    if (artW * scale > m.box.w) scale = double(m.box.w) / artW;
    const int w = std::max(1, int(artW * scale)), h = std::max(1, int(artH * scale));
    return {m.box.x - (m.align == 1 ? w / 2 : m.align == 2 ? w : 0), m.box.y + (m.box.h - h) / 2, w, h};
}

inline std::vector<Mark> marks(Frame frame, int w, int h, Style style = {}, std::uint32_t seed = 1234567u)
{
    std::vector<Mark> out;
    if (w < 8 || h < 8 || frame <= None || frame >= kFrames) return out;
    const int unit = std::min(w, h);
    const Plan p = plan(frame, w, h);
    const Colour paper = paperOf(frame, style), ink = inkOf(frame, style);
    const auto fill = [&out](Box b, Colour c, int strength = 255)
    {
        if (b.w < 1 || b.h < 1 || strength < 1) return;
        Mark m; m.kind = Mark::Fill; m.box = b; m.colour = c; m.ink = strength;
        out.push_back(m);
    };
    const auto fade = [&out](Box b, int foot, int top)
    {
        if (b.w < 1 || b.h < 1) return;
        Mark m; m.kind = Mark::Fade; m.box = b; m.colour = {0, 0, 0}; m.ink = foot; m.to = top;
        out.push_back(m);
    };
    const auto words = [&out](int which, int x, int y, int height, int room, int align, Colour c, int strength = 255)
    {
        if (height < 1 || room < 1) return;
        Mark m; m.kind = Mark::Words; m.box = {x, y, room, height}; m.colour = c; m.ink = strength; m.which = which; m.align = align;
        out.push_back(m);
    };
    const auto hole = [&out](double cx, double cy, double r)
    {
        Mark m; m.kind = Mark::Hole; m.cx = cx; m.cy = cy; m.r = r; m.colour = {14, 15, 20};
        out.push_back(m);
    };
    // Paper everywhere but the open part.
    const auto around = [&]
    {
        const Box o = p.photo;
        fill({0, 0, w, o.y}, paper);
        fill({0, o.y + o.h, w, h - o.y - o.h}, paper);
        fill({0, o.y, o.x, o.h}, paper);
        fill({o.x + o.w, o.y, w - o.x - o.w, o.h}, paper);
        // A soft edge where the picture meets the paper.
        const int hair = std::max(1, unit / 400);
        fill({o.x, o.y, o.w, hair}, {0, 0, 0}, 46);
        fill({o.x, o.y + o.h - hair, o.w, hair}, {0, 0, 0}, 28);
        fill({o.x, o.y + hair, hair, o.h - hair * 2}, {0, 0, 0}, 28);
        fill({o.x + o.w - hair, o.y + hair, hair, o.h - hair * 2}, {0, 0, 0}, 28);
    };
    if (frame == Instant)
    {
        around();
        const int foot = p.photo.y;
        words(0, w / 2, foot * 20 / 100, foot * 60 / 100, w * 86 / 100, 1, ink);
    }
    else if (frame == Cinema)
    {
        // 2.39 to 1, the shape of a film screen. Tall photos keep most of their height.
        const int keep = std::max(int(w / 2.39), h * 62 / 100), bar = std::max(0, (h - keep) / 2);
        fill({0, 0, w, bar}, paper);
        fill({0, h - bar, w, bar}, paper);
        // The caption is a subtitle, resting just above the lower bar.
        const int size = std::max(2, unit * 46 / 1000), foot = bar + unit * 3 / 100, off = std::max(1, size / 14);
        words(1, w / 2 + off, foot - off, size, w * 84 / 100, 1, light(ink) > 110 ? Colour{0, 0, 0} : Colour{255, 255, 255}, 150);
        words(1, w / 2, foot, size, w * 84 / 100, 1, ink);
    }
    else if (frame == Cover)
    {
        fade({0, 0, w, h * 34 / 100}, 115, 0);
        fade({0, h * 72 / 100, w, h - h * 72 / 100}, 0, 88);
        const int edge = unit * 5 / 100, tall = h * 21 / 100;
        const Colour plain = ownInk(style) ? Colour{255, 255, 255} : ink;
        words(0, w / 2, h - edge / 2 - tall, tall, w - edge * 2, 1, ink);
        words(1, edge, edge + unit * 55 / 1000, unit * 9 / 100, w - edge * 2, 0, plain);
        words(2, edge, edge, unit * 48 / 1000, w - edge * 2, 0, ink);
    }
    else if (frame == Ticket)
    {
        around();
        const int edge = std::max(1, unit * 4 / 100), stub = ticketStub(w, h), dash = std::max(2, unit / 60), thin = std::max(1, unit / 300);
        const Colour second = mixed(ink, paper, 36), faint = mixed(ink, paper, 55);
        const int one = std::max(1, unit / 240);
        const auto bars = [&](int left, int right, int low, int tall)
        {
            for (int x = left; x < right;)
            {
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
                const int bar = std::min(right - x, one * (1 + int(seed & 3)));
                fill({x, low, bar, tall}, ink);
                x += bar + one * (1 + int(seed >> 4 & 1));
            }
        };
        if (w >= h)
        {
            const int line = w - stub, centre = line + stub / 2, room = stub * 78 / 100;
            for (int y = edge; y < h - edge; y += dash * 2) fill({line, y, thin, std::min(dash, h - edge - y)}, faint);
            for (const int y : {0, h}) hole(line, y, edge * .62);
            for (const int x : {0, w}) hole(x, h * .5, edge * .72);
            words(0, centre, h * 57 / 100, unit * 11 / 100, room, 1, ink);
            words(1, centre, h * 46 / 100, unit * 6 / 100, room, 1, second);
            words(2, centre, h * 37 / 100, unit * 5 / 100, room, 1, second);
            bars(line + stub * 14 / 100, line + stub * 86 / 100, h * 12 / 100, h * 14 / 100);
        }
        else
        {
            const int left = edge * 2, room = w * 54 / 100;
            for (int x = edge; x < w - edge; x += dash * 2) fill({x, stub, std::min(dash, w - edge - x), thin}, faint);
            for (const int x : {0, w}) hole(x, stub, edge * .62);
            for (const int y : {0, h}) hole(w * .5, y, edge * .72);
            words(0, left, stub * 54 / 100, stub * 34 / 100, room, 0, ink);
            words(1, left, stub * 33 / 100, stub * 19 / 100, room, 0, second);
            words(2, left, stub * 15 / 100, stub * 16 / 100, room, 0, second);
            bars(w * 64 / 100, w - edge * 2, stub * 20 / 100, stub * 58 / 100);
        }
    }
    else
    {
        // The glow of a camera's date, then the date itself.
        const Colour glow = ownInk(style) ? Colour{255, 90, 20} : ink;
        const int size = std::max(3, unit * 5 / 100), edge = unit * 45 / 1000, step = std::max(1, size / 18), room = w * 8 / 10;
        for (const int d : {3, 2, 1}) for (const int s : {-1, 1})
        {
            words(2, w - edge + s * d * step, edge, size, room, 2, glow, 36);
            words(2, w - edge, edge + s * d * step, size, room, 2, glow, 36);
        }
        words(2, w - edge, edge, size, room, 2, ink);
    }
    return out;
}

class Canvas
{
public:
    Canvas(int w, int h, Colour c)
    {
        out.w = w; out.h = h; out.rgb.resize(std::size_t(w) * std::size_t(h) * 3);
        for (std::size_t i = 0; i < out.rgb.size(); i += 3) for (std::size_t k = 0; k < 3; ++k) out.rgb[i + k] = std::uint8_t(c[k]);
    }
    void mix(int x, int y, Colour c, int ink)
    {
        if (x < 0 || y < 0 || x >= out.w || y >= out.h || ink <= 0) return;
        auto* p = &out.rgb[(std::size_t(y) * std::size_t(out.w) + std::size_t(x)) * 3];
        for (std::size_t k = 0; k < 3; ++k) p[k] = std::uint8_t((int(p[k]) * (255 - ink) + c[k] * ink + 127) / 255);
    }
    void rect(Box b, Colour c, int ink = 255)
    {
        for (int y = std::max(0, b.y); y < std::min(out.h, b.y + b.h); ++y)
            for (int x = std::max(0, b.x); x < std::min(out.w, b.x + b.w); ++x) mix(x, y, c, ink);
    }
    // The photo as it is, pixel for pixel. It must be the canvas's own size.
    bool same(const View& v)
    {
        if (!v.valid() || v.w != out.w || v.h != out.h) return false;
        const auto* from = v.data;
        auto* to = out.rgb.data();
        for (std::size_t i = 0, n = std::size_t(v.w) * std::size_t(v.h); i < n; ++i, from += v.components, to += 3)
        {
            to[0] = from[0]; to[1] = from[1]; to[2] = from[2];
        }
        return true;
    }
    // Fills the box with the middle of the photo, scaled smoothly.
    void photo(const View& v, Box b)
    {
        if (!v.valid() || b.w < 1 || b.h < 1) return;
        double sw = v.w, sh = v.h;
        if (sw * b.h > sh * b.w) sw = sh * b.w / b.h; else sh = sw * b.h / b.w;
        const double left = (v.w - sw) * .5, low = (v.h - sh) * .5, step = sw / b.w;
        const int taps = std::clamp(int(std::ceil(step)), 1, 8);
        for (int y = 0; y < b.h; ++y)
            for (int x = 0; x < b.w; ++x)
            {
                std::array<double, 3> sum{};
                for (int j = 0; j < taps; ++j) for (int i = 0; i < taps; ++i)
                {
                    const double px = left + (x + (i + .5) / taps) * step - .5, py = low + (y + (j + .5) / taps) * sh / b.h - .5;
                    const int x0 = int(std::floor(px)), y0 = int(std::floor(py));
                    const double fx = px - x0, fy = py - y0;
                    for (int q = 0; q < 4; ++q)
                    {
                        const int sx = std::clamp(x0 + (q & 1), 0, v.w - 1), sy = std::clamp(y0 + (q >> 1), 0, v.h - 1);
                        const double weight = (q & 1 ? fx : 1. - fx) * (q >> 1 ? fy : 1. - fy);
                        const auto* p = v.data + (std::size_t(sy) * std::size_t(v.w) + std::size_t(sx)) * std::size_t(v.components);
                        for (std::size_t k = 0; k < 3; ++k) sum[k] += weight * p[k];
                    }
                }
                const double n = double(taps * taps);
                mix(b.x + x, b.y + y, {int(sum[0] / n + .5), int(sum[1] / n + .5), int(sum[2] / n + .5)}, 255);
            }
    }
    // Words into the place worked out for them.
    void words(const Art& art, Placed at, Colour c, int ink = 255)
    {
        if (art.empty() || at.w < 1 || at.h < 1) return;
        const double sx = double(art.w) / at.w, sy = double(art.h) / at.h;
        const int tapsX = std::clamp(int(std::ceil(sx)), 1, 6), tapsY = std::clamp(int(std::ceil(sy)), 1, 6);
        for (int j = 0; j < at.h; ++j) for (int i = 0; i < at.w; ++i)
        {
            int sum = 0;
            for (int b = 0; b < tapsY; ++b) for (int a = 0; a < tapsX; ++a)
            {
                const int x = std::clamp(int((i + (a + .5) / tapsX) * sx), 0, art.w - 1), y = std::clamp(int((j + (b + .5) / tapsY) * sy), 0, art.h - 1);
                sum += art.ink[std::size_t(y) * std::size_t(art.w) + std::size_t(x)];
            }
            mix(at.x + i, at.y + j, c, sum / (tapsX * tapsY) * ink / 255);
        }
    }
    void hole(double cx, double cy, double r, Colour c)
    {
        for (int y = int(cy - r - 1); y <= int(cy + r + 1); ++y) for (int x = int(cx - r - 1); x <= int(cx + r + 1); ++x)
            mix(x, y, c, int(std::clamp(r - std::hypot(x + .5 - cx, y + .5 - cy) + .5, 0., 1.) * 255.));
    }
    void paint(const std::vector<Mark>& all, const Labels& labels)
    {
        const std::array<const Art*, 3> arts{{&labels.title, &labels.line, &labels.small}};
        for (const auto& m : all)
        {
            if (m.kind == Mark::Fill) rect(m.box, m.colour, m.ink);
            else if (m.kind == Mark::Fade)
                for (int y = 0; y < m.box.h; ++y) rect({m.box.x, m.box.y + y, m.box.w, 1}, m.colour, m.ink + int((m.to - m.ink) * (y + .5) / m.box.h));
            else if (m.kind == Mark::Hole) hole(m.cx, m.cy, m.r, m.colour);
            else if (const Art& art = *arts[std::size_t(std::clamp(m.which, 0, 2))]; !art.empty()) words(art, place(m, art.w, art.h), m.colour, m.ink);
        }
    }
    Picture out;
};

inline Picture compose(Frame frame, const View& photo, const Labels& labels, Style style = {})
{
    if (!photo.valid() || frame <= None || frame >= kFrames) return {};
    Canvas c(photo.w, photo.h, {0, 0, 0});
    if (!c.same(photo)) return {};
    // The ticket's bars are different for each photo.
    std::uint32_t seed = 2166136261u;
    for (std::size_t i = 0; i < std::size_t(photo.w) * std::size_t(photo.components); i += 7) seed = (seed ^ photo.data[i]) * 16777619u;
    c.paint(marks(frame, photo.w, photo.h, style, seed ? seed : 1u), labels);
    return std::move(c.out);
}

// Four shots, first at the top, like a photo booth.
struct StripPlan { int w = 0, h = 0; std::array<Box, 4> shots{}; };
inline StripPlan stripPlan(int cell)
{
    const int cw = std::max(40, cell), ch = cw * 3 / 4, edge = cw * 7 / 100, gap = cw * 4 / 100, foot = cw * 22 / 100;
    StripPlan p;
    p.w = cw + edge * 2;
    p.h = edge + ch * 4 + gap * 3 + foot;
    for (int i = 0; i < 4; ++i) p.shots[std::size_t(i)] = {edge, foot + (3 - i) * (ch + gap), cw, ch};
    return p;
}
inline Picture strip(const std::array<View, 4>& shots, const Labels& labels, Style style = {})
{
    for (const auto& shot : shots) if (!shot.valid()) return {};
    const auto p = stripPlan(std::clamp(std::min(shots[0].w, shots[0].h * 4 / 3), 320, 1440));
    const Colour paper = paperOf(Instant, style), ink = inkOf(Instant, style);
    Canvas c(p.w, p.h, paper);
    for (std::size_t i = 0; i < 4; ++i) c.photo(shots[i], p.shots[i]);
    const int foot = p.shots[3].y, room = p.shots[0].w;
    Mark title; title.kind = Mark::Words; title.box = {p.w / 2, foot * 34 / 100, room, foot * 52 / 100}; title.align = 1;
    Mark small; small.kind = Mark::Words; small.box = {p.w / 2, foot * 8 / 100, room, foot * 24 / 100}; small.align = 1;
    if (!labels.title.empty()) c.words(labels.title, place(title, labels.title.w, labels.title.h), ink);
    if (!labels.small.empty()) c.words(labels.small, place(small, labels.small.w, labels.small.h), mixed(ink, paper, 45));
    return std::move(c.out);
}
}
