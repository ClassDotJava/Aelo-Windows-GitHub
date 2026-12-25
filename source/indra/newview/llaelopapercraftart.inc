// SPDX-License-Identifier: LGPL-2.1-only
// Where the paintings lie: sheet, left, top, width, height. Written by design/signature-duo-2026/native/pack.py.
constexpr Sprite Blossom{0, 1810, 529, 62, 60};
constexpr Sprite Card0{0, 8, 955, 300, 284};
constexpr Sprite Card1{0, 316, 741, 300, 293};
constexpr Sprite Card2{0, 1162, 735, 300, 294};
constexpr Sprite Card3{0, 1470, 735, 300, 294};
constexpr Sprite Card4{0, 624, 765, 300, 285};
constexpr Sprite Cast{0, 805, 1058, 96, 96};
constexpr Sprite Cloud{1, 1532, 1115, 470, 199};
constexpr Sprite Crane{0, 1459, 1037, 240, 157};
constexpr Sprite Cream{0, 1162, 620, 372, 107};
constexpr Sprite Depth{1, 8, 1115, 1000, 524};
constexpr Sprite Disc{0, 1405, 1397, 128, 128};
constexpr Sprite Fox0{0, 1529, 1202, 124, 187};
constexpr Sprite Fox1{0, 1707, 1059, 151, 205};
constexpr Sprite Fox2{0, 1389, 1202, 132, 186};
constexpr Sprite Fox3{0, 8, 1247, 159, 149};
constexpr Sprite Fox4{0, 805, 1174, 192, 173};
constexpr Sprite Fox5{0, 1810, 319, 200, 202};
constexpr Sprite Fox6{0, 1005, 1174, 189, 163};
constexpr Sprite Fox7{0, 1922, 529, 116, 194};
constexpr Sprite Head0{1, 1576, 855, 440, 89};
constexpr Sprite Head1{1, 1576, 952, 440, 88};
constexpr Sprite Head2{1, 1532, 1322, 440, 88};
constexpr Sprite Hills{1, 8, 855, 1560, 252};
constexpr Sprite Land{1, 8, 8, 1600, 839};
constexpr Sprite Lantern{0, 1866, 1059, 120, 197};
constexpr Sprite Moon{0, 1202, 1201, 179, 180};
constexpr Sprite Navy{0, 486, 634, 372, 99};
constexpr Sprite NavyPaper{0, 8, 647, 300, 300};
constexpr Sprite Page{0, 8, 8, 860, 500};
constexpr Sprite Pennant{0, 8, 516, 470, 123};
constexpr Sprite Petal{0, 316, 647, 50, 60};
constexpr Sprite Plane{0, 932, 923, 200, 114};
constexpr Sprite Plaque{0, 1162, 405, 640, 207};
constexpr Sprite Puff{1, 1616, 8, 200, 79};
constexpr Sprite Ribbon{0, 486, 516, 382, 110};
constexpr Sprite Ribs{0, 876, 8, 278, 749};
constexpr Sprite Run0{0, 932, 765, 218, 150};
constexpr Sprite Run1{0, 316, 1042, 239, 153};
constexpr Sprite Run2{0, 932, 1037, 260, 129};
constexpr Sprite Run3{0, 1790, 8, 247, 151};
constexpr Sprite Run4{0, 1778, 735, 253, 157};
constexpr Sprite Run5{0, 1200, 1037, 251, 156};
constexpr Sprite Run6{0, 563, 1058, 234, 158};
constexpr Sprite Run7{0, 1778, 900, 253, 151};
constexpr Sprite Rust{0, 1542, 620, 372, 107};
constexpr Sprite RustPaper{1, 1016, 1115, 508, 508};
constexpr Sprite Seal{0, 831, 1355, 140, 142};
constexpr Sprite Soft{0, 1269, 1396, 128, 128};
constexpr Sprite Stage{0, 1162, 8, 620, 389};
constexpr Sprite Tag{0, 316, 1203, 190, 64};
constexpr Sprite ToyAll{0, 514, 1224, 163, 144};
constexpr Sprite ToyBag{0, 326, 1275, 138, 145};
constexpr Sprite ToyCoat{0, 1866, 1264, 159, 144};
constexpr Sprite ToyDoor{0, 175, 1275, 143, 144};
constexpr Sprite ToyFolk{0, 1005, 1345, 140, 144};
constexpr Sprite ToyLens{0, 685, 1355, 138, 144};
constexpr Sprite ToyLook{0, 1661, 1272, 144, 144};
constexpr Sprite ToyMail{0, 1790, 167, 248, 144};
constexpr Sprite ToyMoon{0, 1153, 1389, 108, 144};
constexpr Sprite ToyNote{0, 472, 1376, 113, 144};
constexpr Sprite ToyPole{0, 2018, 319, 19, 110};
constexpr Sprite White{0, 1880, 529, 24, 24};
constexpr Sprite White2{1, 1824, 8, 24, 24};
constexpr const Sprite* FOXS[8] = {&Fox0, &Fox1, &Fox2, &Fox3, &Fox4, &Fox5, &Fox6, &Fox7};
constexpr const Sprite* RUNS[8] = {&Run0, &Run1, &Run2, &Run3, &Run4, &Run5, &Run6, &Run7};
constexpr const Sprite* CARDS[5] = {&Card0, &Card1, &Card2, &Card3, &Card4};
constexpr const Sprite* HEADS[3] = {&Head0, &Head1, &Head2};
constexpr const Sprite* TOYS[10] = {&ToyBag, &ToyCoat, &ToyFolk, &ToyLens, &ToyMail, &ToyLook, &ToyDoor, &ToyNote, &ToyMoon, &ToyAll};
constexpr Spot FOX_AT[8] = {{2.9f, 0.f}, {-1.6f, 1.6f}, {0.3f, 1.6f}, {-3.6f, 5.2f}, {3.9f, 10.4f}, {0.f, 0.5f}, {-5.2f, 10.9f}, {-7.3f, 0.f}}, RUN_AT[8] = {{-8.1f, 1.7f}, {-12.5f, 2.9f}, {-1.7f, 33.6f}, {-8.7f, 0.f}, {-6.7f, 0.f}, {-5.5f, 2.3f}, {-13.3f, 4.1f}, {-12.5f, 10.4f}};
// The sheet your screen is, in the pieces its creases make of it: the corners from
// the middle of it, and the folds each piece goes through (which one, and where to).
struct Fold {S32 step;F32 x,y;};
struct Piece {S32 corners;Spot at[4];S32 folds;Fold fold[2];S32 side;};
constexpr S32 PIECES = 16;
constexpr Piece SHEET[PIECES] = {
    {4, {{547.922f, 104.f}, {-212.555f, 419.f}, {-799.f, 419.f}, {-799.f, 104.f}}, 0, {{0, 0.f, 0.f}}, 1},
    {4, {{799.f, 0.f}, {547.922f, 104.f}, {-799.f, 104.f}, {-799.f, 0.f}}, 0, {{0, 0.f, 0.f}}, 1},
    {4, {{547.922f, -104.f}, {799.f, 0.f}, {-799.f, 0.f}, {-799.f, -104.f}}, 0, {{0, 0.f, 0.f}}, -1},
    {4, {{-799.f, -419.f}, {-212.555f, -419.f}, {547.922f, -104.f}, {-799.f, -104.f}}, 0, {{0, 0.f, 0.f}}, -1},
    {4, {{232.922f, -419.f}, {380.f, -419.f}, {799.f, 0.f}, {547.922f, -104.f}}, 1, {{1, 0.382683f, -0.92388f}}, -1},
    {3, {{-212.555f, -419.f}, {232.922f, -419.f}, {547.922f, -104.f}}, 1, {{1, 0.382683f, -0.92388f}}, -1},
    {3, {{232.922f, 419.f}, {-212.555f, 419.f}, {547.922f, 104.f}}, 1, {{1, 0.382683f, 0.92388f}}, 1},
    {4, {{799.f, 0.f}, {380.f, 419.f}, {232.922f, 419.f}, {547.922f, 104.f}}, 1, {{1, 0.382683f, 0.92388f}}, 1},
    {4, {{695.f, -419.f}, {799.f, -419.f}, {799.f, 0.f}, {695.f, -251.078f}}, 1, {{0, 0.707107f, -0.707107f}}, -1},
    {3, {{625.445f, -419.f}, {695.f, -419.f}, {695.f, -251.078f}}, 1, {{0, 0.707107f, -0.707107f}}, -1},
    {4, {{380.f, -419.f}, {527.078f, -419.f}, {695.f, -251.078f}, {799.f, 0.f}}, 2, {{0, 0.707107f, -0.707107f}, {1, 0.382683f, -0.92388f}}, -1},
    {3, {{527.078f, -419.f}, {625.445f, -419.f}, {695.f, -251.078f}}, 2, {{0, 0.707107f, -0.707107f}, {1, 0.382683f, -0.92388f}}, -1},
    {3, {{695.f, 419.f}, {625.445f, 419.f}, {695.f, 251.078f}}, 1, {{0, 0.707107f, 0.707107f}}, 1},
    {4, {{799.f, 0.f}, {799.f, 419.f}, {695.f, 419.f}, {695.f, 251.078f}}, 1, {{0, 0.707107f, 0.707107f}}, 1},
    {3, {{695.f, 251.078f}, {625.445f, 419.f}, {527.078f, 419.f}}, 2, {{0, 0.707107f, 0.707107f}, {1, 0.382683f, 0.92388f}}, 1},
    {4, {{799.f, 0.f}, {695.f, 251.078f}, {527.078f, 419.f}, {380.f, 419.f}}, 2, {{0, 0.707107f, 0.707107f}, {1, 0.382683f, 0.92388f}}, 1}};
