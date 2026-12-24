/** Unpacked: the window for things an object hands you. Its sizes, colours,
 * words and motion. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure maths with no viewer dependencies, so it can be tested on its own. */
#pragma once
#include "llaelomotionmath.h"
#include "llaelopaymath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace AeloUnpack
{
using AeloPayNote::Line;
using AeloPayNote::Place;

// Everything sits in one column, in the middle of the window.
inline constexpr int windowWidth = 428, column = 380;
inline constexpr int padTop = 14, captionHeight = 30, stageGap = 18, stageHeight = 168, hintGap = 10, hintHeight = 16;
inline constexpr int listGap = 12, rowHeight = 44, rowGap = 6, rowsShown = 4, buttonHeight = 46, padBottom = 16;
// When everything is answered, the summary takes the room of the parcel and its hint.
inline constexpr int doneHeight = stageHeight + hintGap + hintHeight;
// The parcel, measured from the top left corner of its stage.
inline constexpr int lidHeight = 72, baseInset = 6, bandTop = 60, bandHeight = 24;
inline constexpr int tabWidth = 78, tabHeight = 38, tabInset = 10;
inline constexpr float tabTravel = float(column - 2 * tabInset - tabWidth);
inline constexpr float pullOpens = .82f; // let go of the tab past this and the parcel opens

// How tall the list is with this many things in the parcel. One thing needs none.
inline int listHeight(int things)
{
    if (things < 2) return 0;
    const int shown = std::min(things, rowsShown);
    return shown * rowHeight + (shown - 1) * rowGap;
}
// Everything under the title bar.
inline int bodyHeight(int things)
{
    const int list = listHeight(things);
    return padTop + captionHeight + stageGap + stageHeight + hintGap + hintHeight + (list > 0 ? listGap + list : 0)
        + listGap + buttonHeight + padBottom;
}
// A sender's parcel wears the colours of their pay note, so one person or
// group looks the same wherever money or things change hands.
struct Paper { unsigned tint, paper, ink, print; };
inline constexpr std::array<Paper, 7> papers{{
    {0xF0B7C4, 0xFBEEF1, 0x4A1F2C, 0xD58EA0}, {0x9DB8D6, 0xEBF1F7, 0x1C3148, 0x86A5C6},
    {0xB9D8B0, 0xEFF7EC, 0x21401A, 0x93BB88}, {0xECD08A, 0xFBF5E4, 0x44350F, 0xCFAE5C},
    {0xC7B6EE, 0xF3EFFB, 0x33255A, 0xA592D8}, {0xA8DCD6, 0xEAF6F4, 0x14403B, 0x7FBCB4},
    {0xE3B18F, 0xFAEFE7, 0x4C2A14, 0xC98F68}}};

inline unsigned blend(unsigned a, unsigned b, float t)
{
    unsigned out = 0;
    for (int shift = 16; shift >= 0; shift -= 8)
    {
        const float one = float(a >> shift & 255u), other = float(b >> shift & 255u);
        out |= unsigned(std::lround(one + (other - one) * t)) << shift;
    }
    return out;
}

struct Wrap { unsigned tint, lid, paper, ink, print, quiet, band; };
inline Wrap wrapFor(int seed)
{
    const Paper& p = papers[size_t(std::max(0, seed)) % papers.size()];
    return {p.tint, blend(p.tint, p.paper, .45f), p.paper, p.ink, p.print, blend(p.paper, p.ink, .12f), blend(p.print, p.ink, .32f)};
}

// The offer names its thing as 'Name' with spaces around it.
inline std::string tidy(std::string name)
{
    const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
    while (!name.empty() && blank(name.back())) name.pop_back();
    size_t start = 0;
    while (start < name.size() && blank(name[start])) ++start;
    name.erase(0, start);
    if (name.size() >= 2 && name.front() == '\'' && name.back() == '\'') name = name.substr(1, name.size() - 2);
    return name;
}
inline std::string capital(std::string word)
{
    if (!word.empty() && word[0] >= 'a' && word[0] <= 'z') word[0] = char(word[0] - 'a' + 'A');
    return word;
}
inline std::string keepLabel(int things) { return things > 1 ? "Keep all " + std::to_string(things) : "Keep"; }
inline std::string declineLabel(int things) { return things > 1 ? "Decline all" : "Decline"; }
inline std::string insideLabel(int things) { return std::to_string(things) + " things inside"; }
inline std::string hint(int things, int parcels)
{
    if (parcels > 1) return "Pull the tab to open it. " + std::to_string(parcels - 1) + " more waiting behind";
    return things > 1 ? "Pull the tab to keep all " + std::to_string(things) + ", or choose below" : "Pull the tab to open it, or press Keep";
}
inline std::string caption(int parcels, bool waiting)
{
    return parcels > 1 ? "Parcel 1 of " + std::to_string(parcels) : waiting ? "Just arrived" : "All done";
}
inline std::string doneLine(int kept, int declined)
{
    if (kept <= 0) return "Declined things are in your Trash.";
    return "In your Inventory, under New." + (declined > 0 ? " " + AeloPayNote::grouped(declined) + " declined." : std::string());
}
inline std::string keptLabel(int kept) { return kept > 0 ? AeloPayNote::grouped(kept) + " kept" : "Nothing kept"; }

// The line icon for a kind of thing, by the name Second Life gives its asset type.
inline const char* glyph(const std::string& type)
{
    if (type == "category") return "path:3,7 3,18.5 21,18.5 21,9 12,9 10,6 3,6 3,7";
    if (type == "notecard" || type == "lsltext" || type == "gesture")
        return "path:6,3 15,3 19,7 19,21 6,21 6,3|15,3 15,7 19,7|9,12 16,12|9,16 16,16";
    if (type == "landmark") return "path:12,21 6.5,13 6.5,9 9,5 12,4 15,5 17.5,9 17.5,13 12,21|c12,10,2.2";
    if (type == "clothing" || type == "bodypart") return "path:8,4 4,7 6,11 8,10 8,20 16,20 16,10 18,11 20,7 16,4 14,6 10,6 8,4";
    if (type == "sound" || type == "animatn") return "path:4,10 4,14 8,14 12,18 12,6 8,10 4,10|15,9 16.5,12 15,15|17.5,7 19.5,12 17.5,17";
    if (type == "texture" || type == "snapshot") return "path:4,5 20,5 20,19 4,19 4,5|4,16 9,11 13,15 16,12 20,16|c15.5,9,1.6";
    return "path:12,3 20,7.5 20,16.5 12,21 4,16.5 4,7.5 12,3|4,7.5 12,12 20,7.5|12,12 12,21";
}
inline constexpr const char* giftGlyph = "path:4,9 20,9 20,20 4,20 4,9|3,6 21,6 21,9 3,9 3,6|12,6 12,20|12,6 9,3 7,4 8,6|12,6 15,3 17,4 16,6";

// The stamp in the corner of the lid: a ring around rings of petals, one
// pattern for each sender. Points are measured from the middle of the stamp.
inline std::vector<Line> postmark(int seed, float radius)
{
    std::vector<Line> lines;
    const int petals = 5 + std::max(0, seed) % 6;
    constexpr float turn = 6.28318530718f;
    Line edge;
    for (int i = 0; i <= 72; ++i)
    {
        const float t = float(i) / 72.f * turn;
        edge.push_back({radius * std::cos(t), radius * std::sin(t)});
    }
    lines.push_back(std::move(edge));
    for (int ring = 0; ring < 3; ++ring)
    {
        Line line;
        const float size = radius * (.78f - .2f * float(ring)), wave = radius * (.1f + .03f * float(ring));
        for (int i = 0; i <= 96; ++i)
        {
            const float t = float(i) / 96.f * turn;
            const float r = size - wave + wave * std::sin(float(petals + ring * 2) * t + float(seed % 7) + float(ring));
            line.push_back({r * std::cos(t), r * std::sin(t)});
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

// The tab follows the pointer along the band and no further.
inline float pulled(float distance) { return std::clamp(distance / tabTravel, 0.f, 1.f); }

inline float easeIn(float t) { t = AeloMotion::clamp01(t); return t * t; }

// A parcel is set down from above, a little turned. `arrived` goes from 0 to 1.
inline Place drop(float arrived, bool leftHanded)
{
    // A spring may carry it a little past its place before it settles.
    const float rest = std::clamp(1.f - arrived, -.2f, 1.f);
    Place place;
    place.y = 40.f * rest;
    place.degrees = (leftHanded ? 3.f : -3.f) * rest;
    place.scaleX = place.scaleY = 1.f - .04f * rest;
    place.alpha = AeloMotion::clamp01(arrived * 1.6f);
    return place;
}

// Opening: the band slides off, the lid lifts away, the box drops, and what was
// inside rises, rests a moment and flies to the inventory at (bagX, bagY).
inline constexpr float openSeconds = .98f;
struct Opened { Place band, lid, base, card; };
inline Opened opening(float seconds, float bagX, float bagY)
{
    Opened parts;
    const float band = easeIn(seconds / .2f);
    parts.band.x = 70.f * band;
    parts.band.alpha = 1.f - band;
    const float lid = easeIn((seconds - .06f) / .34f);
    parts.lid.y = 38.f * lid;
    parts.lid.degrees = 6.f * lid;
    parts.lid.alpha = 1.f - lid;
    const float base = easeIn((seconds - .2f) / .32f);
    parts.base.y = -22.f * base;
    parts.base.alpha = 1.f - base;
    const float t = AeloMotion::clamp01((seconds - .08f) / .9f);
    Place& card = parts.card;
    if (t < .28f)
    {
        const float rise = AeloMotion::easeOut(t / .28f);
        card.y = -16.f + 22.f * rise;
        card.scaleX = card.scaleY = .8f + .24f * rise;
        card.alpha = rise;
    }
    else if (t < .42f)
    {
        const float settle = (t - .28f) / .14f;
        card.y = 6.f * (1.f - settle);
        card.scaleX = card.scaleY = 1.04f - .04f * settle;
    }
    else if (t >= .64f)
    {
        const float go = AeloMotion::easeInOut((t - .64f) / .36f);
        card.x = bagX * go;
        card.y = bagY * go;
        card.scaleX = card.scaleY = 1.f - .84f * go;
        card.alpha = 1.f - easeIn((t - .82f) / .18f);
    }
    return parts;
}

inline constexpr float rowSeconds = .3f, rowStagger = .07f;
// A long list leaves within about half a second, however many rows it has.
inline float stagger(int things) { return things > 1 ? std::min(rowStagger, .56f / float(things - 1)) : 0.f; }
// How long opening takes from the pull to the last row landing.
inline float openSpan(int things)
{
    return std::max(openSeconds + .08f, .14f + stagger(things) * float(std::max(0, things - 1)) + rowSeconds) + .04f;
}

// Declined: the whole parcel is slid off to the left.
inline constexpr float tossSeconds = .38f;
inline Place toss(float seconds, float width)
{
    const float gone = easeIn(seconds / tossSeconds);
    Place place;
    place.x = -1.2f * width * gone;
    place.degrees = 10.f * gone;
    place.alpha = 1.f - gone;
    return place;
}

// One row of the list leaving: kept rows shoot to the inventory, declined rows
// slide away. Each waits its turn, so a long list leaves like a dealt hand.
inline Place rowLeaves(bool kept, float seconds, float bagX, float bagY)
{
    const float gone = easeIn(seconds / rowSeconds);
    Place place;
    if (kept)
    {
        place.x = bagX * gone;
        place.y = bagY * gone;
        place.scaleX = place.scaleY = 1.f - .6f * gone;
    }
    else place.x = -70.f * gone;
    place.alpha = 1.f - gone;
    return place;
}

// The count on the inventory button swells for a moment each time it goes up.
inline constexpr float bumpSeconds = .36f;
inline float bump(float seconds)
{
    const float t = seconds / bumpSeconds;
    return t <= 0.f || t >= 1.f ? 1.f : 1.f + .16f * std::sin(3.14159265f * t);
}

// The tab gives a small tug now and then, to say it can be pulled.
inline float nudge(float seconds)
{
    const float t = std::fmod(std::max(0.f, seconds), 3.2f) / 3.2f;
    if (t < .84f) return 0.f;
    return t < .9f ? 8.f * (t - .84f) / .06f : t < .96f ? 8.f - 10.f * (t - .9f) / .06f : -2.f * (1.f - (t - .96f) / .04f);
}
}
