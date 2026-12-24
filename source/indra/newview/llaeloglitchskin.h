/** Falling code: what skin shows while its picture is still on the way.
 * Columns of glyphs run down it, each with a bright head, and now and then a
 * strip slips sideways or a block turns to static, as if the body were
 * dropping out of the simulation. Pure, so it is tested (and looked at)
 * without the viewer. The Rust view draws the same thing in scene.wgsl.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <algorithm>
#include <cmath>

namespace AeloGlitchSkin
{
// One tile: kCells glyphs each way, kCell dots to a glyph. A loop of kFrames
// tiles lasts kLoop seconds and ends where it began.
constexpr int kSide = 512, kCell = 16, kCells = kSide / kCell, kFrames = 24, kGlyphs = 40;
constexpr double kLoop = 2.;

// Five dots wide and seven tall, top row first: numbers, and letters in the
// manner of katakana.
constexpr unsigned char kGlyph[kGlyphs][7] = {
    {14, 17, 19, 21, 25, 17, 14},
    {4, 12, 4, 4, 4, 4, 14},
    {14, 17, 1, 2, 4, 8, 31},
    {31, 2, 4, 2, 1, 17, 14},
    {2, 6, 10, 18, 31, 2, 2},
    {31, 16, 30, 1, 1, 17, 14},
    {6, 8, 16, 30, 17, 17, 14},
    {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14},
    {14, 17, 17, 15, 1, 2, 12},
    {31, 1, 5, 6, 4, 8, 16},
    {1, 2, 4, 12, 20, 4, 4},
    {4, 31, 17, 1, 2, 4, 8},
    {0, 31, 4, 4, 4, 31, 0},
    {2, 31, 2, 6, 10, 18, 6},
    {8, 31, 9, 9, 9, 17, 18},
    {4, 31, 4, 31, 4, 4, 4},
    {15, 9, 17, 1, 2, 4, 8},
    {8, 15, 18, 2, 2, 4, 8},
    {31, 1, 1, 1, 1, 1, 31},
    {10, 31, 10, 10, 2, 4, 8},
    {16, 9, 17, 1, 2, 4, 24},
    {31, 1, 2, 4, 10, 17, 17},
    {8, 31, 9, 10, 8, 8, 7},
    {17, 17, 9, 1, 2, 4, 8},
    {15, 9, 21, 3, 2, 4, 8},
    {6, 28, 4, 31, 4, 4, 8},
    {21, 21, 21, 1, 2, 4, 8},
    {14, 0, 31, 4, 4, 4, 8},
    {8, 8, 8, 12, 10, 8, 8},
    {4, 4, 31, 4, 4, 8, 16},
    {0, 14, 0, 0, 0, 31, 0},
    {16, 16, 31, 16, 16, 16, 15},
    {31, 1, 1, 1, 2, 4, 8},
    {4, 31, 4, 4, 21, 21, 4},
    {31, 1, 1, 10, 4, 2, 0},
    {14, 0, 14, 0, 14, 1, 0},
    {4, 4, 8, 8, 18, 17, 31},
    {14, 4, 31, 4, 4, 4, 3},
    {8, 31, 9, 10, 8, 8, 8}
};

inline float scatter(float a, float b)
{
    const float v = std::sin(a * 127.1f + b * 311.7f) * 43758.5453f;
    return v - std::floor(v);
}

// A colour too dark to see is lifted until it shows.
inline void visible(float hue[3])
{
    for (int c = 0; c < 3; ++c) hue[c] = hue[c] >= 0.f ? std::min(hue[c], 1.f) : 0.f;
    const float top = std::max(hue[0], std::max(hue[1], hue[2]));
    if (top < .3f)
        for (int c = 0; c < 3; ++c) hue[c] += .3f - top;
}

// The colour as one whole number, 0xRRGGBB, which is how the Rust view is told.
inline float packed(const float rgb[3])
{
    float hue[3] = {rgb[0], rgb[1], rgb[2]};
    visible(hue);
    int whole = 0;
    for (int c = 0; c < 3; ++c) whole = whole * 256 + int(hue[c] * 255.f + .5f);
    return float(whole);
}

// One run of code down a column, at loop phase p (0 to 1): how lit the cell
// at this row is. head: it is the bright end of the run.
inline float trail(float column, float row, float p, float salt, bool& head)
{
    const float wraps = scatter(column, salt) > .7f ? 2.f : 1.f;
    float at = scatter(column, salt + 3.f) + wraps * p;
    at -= std::floor(at);
    const float top = kCells * (1.f - at); // it runs down
    float behind = row - top;
    behind -= kCells * std::floor(behind / kCells);
    const float reach = 6.f + 14.f * scatter(column, salt + 7.f);
    head = behind < 1.f;
    return behind < reach ? std::pow(1.f - behind / reach, 1.6f) : 0.f;
}

struct Cell
{
    float level = 0.f;
    bool head = false;
    unsigned char glyph = 0;
};

inline Cell cell(int column, int row, float p, int frame)
{
    const float c = float(column), r = float(row);
    Cell out;
    bool first = false, second = false;
    out.level = trail(c, r, p, 1.f, first);
    if (scatter(c, 41.f) > .45f) out.level = std::max(out.level, trail(c, r, p, 23.f, second) * .85f);
    out.head = first || second;
    // Most glyphs keep still; some change a few times a loop, heads every tile.
    float tick = 0.f;
    if (scatter(c, r + 100.f) > .72f)
    {
        const float t = p + scatter(c + 50.f, r);
        tick = std::floor((t - std::floor(t)) * 6.f);
    }
    if (out.head) tick = float(frame + 1);
    const int pick = int(scatter(c + 13.f * tick, r + 7.f * tick + 200.f) * kGlyphs);
    out.glyph = static_cast<unsigned char>(std::clamp(pick, 0, kGlyphs - 1));
    return out;
}

// One tile of the loop.
class Frame
{
public:
    explicit Frame(int frame) : mFrame(((frame % kFrames) + kFrames) % kFrames)
    {
        const float p = float(mFrame) / kFrames;
        for (int row = 0; row < kCells; ++row)
            for (int column = 0; column < kCells; ++column) mCells[row * kCells + column] = cell(column, row, p, mFrame);
        // What goes wrong changes twelve times a loop. The first beat is clean:
        // it is the picture shown when motion is reduced.
        const float beat = float(mFrame / 2);
        for (int k = 0; k < 2; ++k)
        {
            const float s = float(k);
            mTears[k].on = beat > 0.f && scatter(beat, 10.f + s) > .4f;
            mTears[k].low = int(scatter(beat, 20.f + s) * kSide);
            mTears[k].high = mTears[k].low + int((.015f + .09f * scatter(beat, 30.f + s)) * kSide);
            mTears[k].shift = int((scatter(beat, 40.f + s) - .5f) * .3f * kSide);
        }
        for (int k = 0; k < 3; ++k)
        {
            const float s = float(k);
            const bool on = beat > 0.f && scatter(beat, 50.f + s) > .45f;
            mSlabs[k].kind = !on ? 0 : scatter(beat, 95.f + s) > .5f ? 2 : 1;
            mSlabs[k].x0 = int(scatter(beat, 60.f + s) * 28.f) * kCell;
            mSlabs[k].y0 = int(scatter(beat, 70.f + s) * 30.f) * kCell;
            mSlabs[k].x1 = mSlabs[k].x0 + (2 + int(scatter(beat, 80.f + s) * 7.f)) * kCell;
            mSlabs[k].y1 = mSlabs[k].y0 + (1 + int(scatter(beat, 90.f + s) * 2.f)) * kCell;
        }
    }

    // The light of the glyph, or of its haze, at one dot. The tile repeats.
    float light(int x, int y, bool& head) const
    {
        x &= kSide - 1;
        y &= kSide - 1;
        const Cell& here = mCells[(y / kCell) * kCells + x / kCell];
        const int fx = x % kCell, fy = y % kCell;
        bool ink = false;
        if (fx >= 3 && fx < 13 && fy >= 1 && fy < 15)
            ink = ((kGlyph[here.glyph][6 - (fy - 1) / 2] >> (4 - (fx - 3) / 2)) & 1) != 0;
        head = here.head && ink;
        if (here.head)
        {
            // The head of a run: a white glyph in a soft glow of the colour.
            const float cx = fx - 7.5f, cy = fy - 7.5f;
            return ink ? 1.f : .34f * std::max(0.f, 1.f - (cx * cx + cy * cy) / 64.f);
        }
        // Unlit code is still faintly there, so the skin is never plain black.
        return (ink ? std::max(here.level, .07f) : 0.f) + .12f * here.level * here.level;
    }

    // What one dot looks like. lum: its light, whitened on the head of a run.
    // left and right: the red and blue ghosts beside a strip that slipped.
    // bar: the brighter bar of an old screen; gain: scan line and power.
    static void shade(const float hue[3], float lum, bool head, bool torn, float left, float right,
                      float bar, float gain, unsigned char* out)
    {
        // Heads are nearly white; the rest keeps the colour, whiter as it brightens.
        const float white = head ? .8f : .18f * lum * lum;
        for (int c = 0; c < 3; ++c)
        {
            float channel = (hue[c] + (1.f - hue[c]) * white) * lum;
            if (torn) channel = channel * 1.3f + (c == 0 ? .4f * left : c == 2 ? .4f * right : 0.f);
            const float shown = (channel + hue[c] * .1f * bar) * gain + hue[c] * .045f + .01f;
            out[c] = static_cast<unsigned char>(std::clamp(shown, 0.f, 1.f) * 255.f + .5f);
        }
    }

    // kSide by kSide dots, three bytes each, bottom row first.
    void paint(const float hue[3], unsigned char* out) const
    {
        const float p = float(mFrame) / kFrames;
        const int beat = mFrame / 2;
        // Now and then the whole picture loses a little power for a moment.
        const float power = beat > 0 && scatter(float(beat), 99.f) > .8f ? .8f : 1.f;
        // Nearly every dot is one of a few hundred brightnesses, on a plain row
        // or on a scan line: those are worked out once for the tile.
        constexpr int kSteps = 256;
        constexpr float kScale = 200.f;
        unsigned char ready[2][2][kSteps][3];
        for (int line = 0; line < 2; ++line)
            for (int head = 0; head < 2; ++head)
                for (int step = 0; step < kSteps; ++step)
                    shade(hue, float(step) / kScale, head != 0, false, 0.f, 0.f, 0.f, (line ? .8f : 1.f) * power,
                          ready[line][head][step]);
        float lum[kSide];
        bool heads[kSide];
        for (int y = 0; y < kSide; ++y)
        {
            int shift = 0;
            bool torn = false;
            for (const Tear& tear : mTears)
                if (tear.on && y >= tear.low && y < tear.high) { shift = tear.shift; torn = true; }
            bool slabbed = false;
            for (const Slab& slab : mSlabs) slabbed = slabbed || (slab.kind && y >= slab.y0 && y < slab.y1);
            // Scan lines, and a slow bar of brighter picture as on an old screen.
            const int line = (y & 3) == 3 ? 1 : 0;
            float away = (y + .5f) / kSide + p + .5f;
            away = std::abs(away - std::floor(away) - .5f) / .03f;
            const float bar = away < 1.f ? 1.f - away * away * (3.f - 2.f * away) : 0.f;
            const bool plain = !torn && bar <= 0.f;
            for (int x = 0; x < kSide; ++x) lum[x] = light(x, y, heads[x]);
            for (int x = 0; x < kSide; ++x, out += 3)
            {
                const int from = (x + shift) & (kSide - 1);
                float value = lum[from];
                bool head = heads[from];
                if (slabbed)
                {
                    int kind = 0;
                    for (const Slab& slab : mSlabs)
                        if (slab.kind && x >= slab.x0 && x < slab.x1 && y >= slab.y0 && y < slab.y1) kind = slab.kind;
                    // A block that turned to its own negative, or to static.
                    if (kind == 2) { value = 1.f - .85f * value; head = false; }
                    else if (kind == 1) { value = .25f + .75f * scatter(float(x / 2 + beat * 17), float(y / 2)); head = false; }
                }
                if (plain)
                {
                    const unsigned char* dot = ready[line][head ? 1 : 0][std::min(kSteps - 1, int(value * kScale + .5f))];
                    out[0] = dot[0];
                    out[1] = dot[1];
                    out[2] = dot[2];
                }
                else
                    shade(hue, value, head, torn, lum[(from - 4) & (kSide - 1)], lum[(from + 4) & (kSide - 1)], bar,
                          (line ? .8f : 1.f) * power, out);
            }
        }
    }

private:
    struct Tear { bool on = false; int low = 0, high = 0, shift = 0; };
    struct Slab { int kind = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0; };
    int mFrame;
    Cell mCells[kCells * kCells];
    Tear mTears[2];
    Slab mSlabs[3];
};

inline void paint(int frame, const float hue[3], unsigned char* out) { Frame(frame).paint(hue, out); }
}
