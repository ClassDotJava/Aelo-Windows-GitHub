/** Where everything sits in the Activity window. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

namespace AeloActivityPage
{
// From the window's left edge and down from its top, in pixels.
struct Box
{
    int left = 0, top = 0, width = 0, height = 0;
    bool shown() const { return width > 0 && height > 0; }
    int right() const { return left + width; }
    int bottom() const { return top + height; }
};

constexpr int kWidth = 880, kHeight = 560, kHeader = 53;
constexpr int kAudiences = 3, kShares = 4, kPresences = 5, kGames = 8, kClears = 4, kPlaces = 3, kLooks = 3;

// Left: your card as others see it, the one switch, and who sees it.
// Right: what is shared, your status, and where the card sits on your profile.
struct Page
{
    Box card, connect, master, audience[kAudiences], hint, others, music, forget, note;
    Box share[kShares], room;
    Box presence[kPresences], line, detail, games[kGames], clearLabel, clears[kClears], clearNote;
    Box placeLabel, places[kPlaces], lookLabel, looks[kLooks];
    int headShare = 0, headStatus = 0, headProfile = 0; // where the three headings start
};

// linked: an Aelo account is connected. playing: "Playing a game" is picked,
// so the games show. closeOnly: an older "close friends" choice is still set.
inline Page page(bool linked, bool playing, bool closeOnly)
{
    Page p;
    const int left = 20, wide = 320, right = 364, rightWide = 496;

    p.card = {left, 66, wide, 196};
    if (linked) p.master = {left, 274, wide, 56};
    else p.connect = {left, 282, wide, 40};
    if (closeOnly)
    {
        p.audience[0] = {left, 342, 92, 32};
        p.audience[1] = {left + 98, 342, 124, 32};
        p.audience[2] = {left + 228, 342, 92, 32};
    }
    else
    {
        p.audience[0] = {left, 342, 156, 32};
        p.audience[1] = {left + 164, 342, 156, 32};
    }
    p.hint = {left, 382, wide, 36};
    p.others = {left, 426, wide, 30};
    p.music = {left, 466, 150, 32};
    p.forget = {left + 158, 466, 162, 32};
    p.note = {left, 506, wide, 40};

    p.headShare = 66;
    for (int i = 0; i < kShares; ++i) p.share[i] = {right + (i % 2) * 252, 88 + (i / 2) * 52, 244, 46};
    p.room = {right, 190, 244, 26}; // under Watch Together

    p.headStatus = 230;
    const int presenceWide[kPresences] = {88, 64, 120, 116, 76};
    int x = right;
    for (int i = 0; i < kPresences; ++i)
    {
        p.presence[i] = {x, 252, presenceWide[i], 30};
        x += presenceWide[i] + 8;
    }
    p.line = {right, 292, 290, 34};
    p.detail = {right + 298, 292, 198, 34};
    int y = 336;
    if (playing)
    {
        for (int i = 0; i < kGames; ++i) p.games[i] = {right + (i % 4) * 126, y + (i / 4) * 34, 118, 28};
        y += 72;
    }
    p.clearLabel = {right, y, 78, 28};
    const int clearWide[kClears] = {64, 68, 68, 104};
    x = right + 84;
    for (int i = 0; i < kClears; ++i)
    {
        p.clears[i] = {x, y, clearWide[i], 28};
        x += clearWide[i] + 8;
    }
    p.clearNote = {x, y, right + rightWide - x, 28};

    y += 44;
    p.headProfile = y;
    y += 22;
    p.placeLabel = {right, y, 78, 28};
    const int placeWide[kPlaces] = {104, 104, 110};
    x = right + 84;
    for (int i = 0; i < kPlaces; ++i)
    {
        p.places[i] = {x, y, placeWide[i], 28};
        x += placeWide[i] + 8;
    }
    y += 34;
    p.lookLabel = {right, y, 78, 28};
    const int lookWide[kLooks] = {64, 124, 124};
    x = right + 84;
    for (int i = 0; i < kLooks; ++i)
    {
        p.looks[i] = {x, y, lookWide[i], 28};
        x += lookWide[i] + 8;
    }
    return p;
}
}
