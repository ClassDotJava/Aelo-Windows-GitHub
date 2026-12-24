/** Where the picture goes in a profile's header, and where the name starts
 * beside it. Pure, so it is tested without the viewer.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <cstddef>

namespace AeloProfilePortrait
{
// From the header's left edge, and from the lower edge of the cover (up is +).
struct Place
{
    int left, top, right, bottom;
    int text;   // where the name starts
    bool large; // a decorated border, drawn large
    constexpr int side() const { return right - left; }
};

// A border's own picture is drawn this far inside its box, all round.
constexpr int kArtMargin = 6;
// What the profile leaves under the cover before its tabs begin, and the
// lowest its cover ever is.
constexpr int kTabsBelow = 102, kLeastCover = 84;
// The box a decorated border had before: its artwork was a rim a dozen dots wide.
constexpr int kOldBordered = 120;

// The profile. A plain picture is a small circle. A decorated border is drawn
// half as large again as it was, so its flowers, chains and creatures can be
// seen: from just under the top of the lowest cover to just above the tabs.
// The name moves over to make the room.
constexpr Place header(bool bordered)
{
    return bordered ? Place{10, 82, 190, -98, 198, true} : Place{24, 44, 128, -60, 144, false};
}

// The sample in the profile editor is a smaller card: the same idea in the
// room it has. A narrow sample puts the name under the picture.
constexpr Place sample(bool bordered, bool narrow)
{
    if (narrow) return {14, 42, 98, -42, 16, false};
    return bordered ? Place{10, 72, 158, -76, 166, true} : Place{16, 52, 128, -60, 140, false};
}

// Banner stickers stand in rows of six, three at the left and three at the
// right. Beside a large border the left three move clear of its artwork, as
// far as the right three let them.
constexpr int kStickerColumns = 6, kStickerGap = 6;
constexpr int stickerShift(int borderRight, int groupLeft, int groupRight, int nextLeft)
{
    const int wanted = borderRight + kStickerGap - groupLeft, room = nextLeft - kStickerGap - groupRight;
    return wanted <= 0 || room <= 0 ? 0 : wanted < room ? wanted : room;
}
template <class Zones> void keepClear(Zones& zones, int borderRight)
{
    constexpr std::size_t columns = kStickerColumns, half = columns / 2;
    if (zones.size() < columns || zones[0].mRight <= zones[0].mLeft) return; // none fit on this banner
    const int shift = stickerShift(borderRight, zones[0].mLeft, zones[half - 1].mRight, zones[half].mLeft);
    if (shift <= 0) return;
    for (std::size_t i = 0; i < zones.size(); ++i)
    {
        if (i % columns >= half) continue;
        zones[i].mLeft += shift;
        zones[i].mRight += shift;
    }
}
}
