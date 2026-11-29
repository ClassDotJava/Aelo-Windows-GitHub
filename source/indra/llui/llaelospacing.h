/** Shared spacing for Aelo windows, docks and panels. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

// One 4px grid for every Aelo surface. New layout code should take its
// gutters, gaps and header geometry from here rather than local constants,
// so windows line up regardless of which theme path draws them.
namespace AeloSpacing
{
inline constexpr int unit = 4;
inline constexpr int xs = unit;          // icon-to-label, tight list rows
inline constexpr int sm = unit * 2;      // control gaps
inline constexpr int md = unit * 3;      // window gutter, header divider inset
inline constexpr int lg = unit * 4;      // section gaps
inline constexpr int xl = unit * 6;      // wide window gutter

inline constexpr int headerHeight = 25;  // native floater title rail
inline constexpr int controlHeight = 24;
inline constexpr int radiusSmall = 4;
inline constexpr int radiusLarge = 10;

// Gutter for a window or panel of the given width: compact panels get md,
// roomy windows xl.
constexpr int gutter(int width) { return width < 480 ? md : xl; }
}
