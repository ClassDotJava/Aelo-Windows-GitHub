// SPDX-License-Identifier: LGPL-2.1-only
// Where Paradox's paintings lie on its two sheets of 2048: left, top, width, height.
// Written by design/signature-paradox-2026/native/pack.py.
struct Patch { short x, y, w, h; };
constexpr float SHEET = 2048.f;
constexpr Patch BETWEEN{4, 4, 1672, 941};
constexpr Patch MOSAIC{1112, 1112, 928, 928};
constexpr Patch RING{4, 956, 1088, 1088};
constexpr Patch BLADE{1536, 4, 105, 1000}; // the long hand of the clock, point up
constexpr float HUB = 0.832f;             // where on it the clock holds it, from the point
constexpr Patch RIB_CUTS[6] = {
    {14, 46, 740, 245}, {774, 67, 740, 204}, {14, 376, 740, 246}, {774, 364, 634, 270}, {14, 705, 740, 247},
    {774, 721, 740, 215}};
constexpr Patch PART_CUTS[16] = {
    {4, 1012, 200, 200}, {208, 1012, 200, 200}, {412, 1012, 200, 200}, {616, 1012, 200, 200}, {4, 1216, 200, 200},
    {208, 1216, 200, 200}, {412, 1216, 200, 200}, {616, 1216, 200, 200}, {4, 1420, 200, 200}, {208, 1420, 200, 200},
    {412, 1420, 200, 200}, {616, 1420, 200, 200}, {4, 1624, 200, 200}, {208, 1624, 200, 200}, {412, 1624, 200, 200},
    {616, 1624, 200, 200}};
// What stands in for a living tool until its own shader is ready.
constexpr Patch STILLS[THINGS] = {
    {830, 1012, 151, 236}, {987, 1012, 139, 236}, {1132, 1012, 205, 236}, {1343, 1012, 236, 219}, {1585, 1012, 232, 219},
    {1823, 1012, 151, 236}, {830, 1254, 236, 192}, {1072, 1254, 229, 233}, {1307, 1254, 217, 236}, {1530, 1254, 130, 236},
    {1666, 1254, 236, 232}, {830, 1496, 236, 235}, {1072, 1496, 233, 236}, {1311, 1496, 118, 236}, {1435, 1496, 175, 236},
    {1616, 1496, 168, 236}, {1790, 1496, 152, 236}, {830, 1738, 164, 236}, {1000, 1738, 198, 236}, {1204, 1738, 236, 181},
    {1446, 1738, 226, 236}, {1678, 1738, 213, 236}};
