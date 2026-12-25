// SPDX-License-Identifier: LGPL-2.1-only
// Where the paintings lie: sheet, left, top, width, height. Written by design/signature-duo-2026/native/pack.py.
constexpr Sprite Astrolabe{1, 8, 456, 1024, 1024};
constexpr Sprite Bezel0{0, 426, 804, 202, 204};
constexpr Sprite Bezel1{0, 444, 578, 198, 218};
constexpr Sprite Bezel2{0, 8, 578, 210, 217};
constexpr Sprite Boat{0, 1162, 1091, 100, 116};
constexpr Sprite Canopy{0, 1016, 240, 706, 240};
constexpr Sprite Case{0, 1016, 488, 460, 463};
constexpr Sprite Crest{0, 1730, 240, 300, 96};
constexpr Sprite Dial0{1, 1614, 8, 240, 240};
constexpr Sprite Dial1{1, 1614, 256, 240, 240};
constexpr Sprite Dial2{1, 1608, 504, 240, 240};
constexpr Sprite Dial3{1, 1608, 752, 240, 240};
constexpr Sprite Dial4{1, 1608, 1000, 240, 240};
constexpr Sprite Dial5{1, 1608, 1248, 240, 240};
constexpr Sprite Dial6{1, 576, 1488, 240, 240};
constexpr Sprite Dial7{1, 1608, 1496, 240, 240};
constexpr Sprite Disc{0, 1815, 1060, 128, 128};
constexpr Sprite Enamel{0, 8, 8, 1000, 562};
constexpr Sprite Face0{0, 636, 804, 202, 204};
constexpr Sprite Face1{0, 650, 578, 198, 218};
constexpr Sprite Face2{0, 226, 578, 210, 217};
constexpr Sprite Fan{0, 1484, 488, 480, 352};
constexpr Sprite Heavens{1, 8, 8, 1598, 440};
constexpr Sprite Lid0{1, 1040, 456, 560, 158};
constexpr Sprite Lid1{1, 1040, 622, 560, 158};
constexpr Sprite Lid2{1, 1040, 788, 560, 158};
constexpr Sprite Lid3{1, 1040, 954, 560, 158};
constexpr Sprite Lid4{1, 1040, 1120, 560, 158};
constexpr Sprite Lid5{1, 1040, 1286, 560, 158};
constexpr Sprite Lid6{1, 1040, 1452, 560, 158};
constexpr Sprite Lid7{1, 8, 1488, 560, 158};
constexpr Sprite Lit0{0, 1484, 848, 199, 201};
constexpr Sprite Lit1{0, 223, 803, 195, 215};
constexpr Sprite Lit2{0, 8, 803, 207, 214};
constexpr Sprite Ring{0, 1839, 848, 176, 60};
constexpr Sprite SignAll{0, 1730, 344, 150, 144};
constexpr Sprite SignBag{0, 1839, 916, 150, 136};
constexpr Sprite SignBell{0, 1320, 959, 123, 150};
constexpr Sprite SignClock{0, 707, 1016, 113, 150};
constexpr Sprite SignCoat{0, 283, 1026, 91, 150};
constexpr Sprite SignDoor{0, 8, 1025, 109, 150};
constexpr Sprite SignFind{0, 1904, 8, 133, 150};
constexpr Sprite SignFolk{0, 1004, 959, 150, 133};
constexpr Sprite SignGear{0, 856, 578, 150, 149};
constexpr Sprite SignGlobe{0, 584, 1016, 115, 150};
constexpr Sprite SignHeart{0, 1888, 344, 150, 141};
constexpr Sprite SignLens{0, 828, 1039, 150, 95};
constexpr Sprite SignLook{0, 1162, 959, 150, 124};
constexpr Sprite SignMail{0, 125, 1026, 150, 104};
constexpr Sprite SignMap{0, 426, 1016, 150, 120};
constexpr Sprite SignMic{0, 1451, 1057, 87, 150};
constexpr Sprite SignMoon{0, 1691, 848, 140, 150};
constexpr Sprite SignNote{0, 1691, 1006, 116, 150};
constexpr Sprite SignSpeak{0, 846, 893, 150, 138};
constexpr Sprite SignTune{0, 856, 735, 141, 150};
constexpr Sprite Soft{0, 1546, 1057, 128, 128};
constexpr Sprite Star{0, 986, 1100, 96, 96};
constexpr Sprite White{0, 1904, 166, 24, 24};
constexpr Sprite White2{1, 1862, 8, 24, 24};
constexpr Sprite Wing{0, 1016, 8, 880, 224};
constexpr const Sprite* BEZELS[3] = {&Bezel0, &Bezel1, &Bezel2};
constexpr const Sprite* FACES[3] = {&Face0, &Face1, &Face2};
constexpr const Sprite* LITS[3] = {&Lit0, &Lit1, &Lit2};
constexpr const Sprite* DIALS[8] = {&Dial0, &Dial1, &Dial2, &Dial3, &Dial4, &Dial5, &Dial6, &Dial7};
constexpr const Sprite* LIDS[8] = {&Lid0, &Lid1, &Lid2, &Lid3, &Lid4, &Lid5, &Lid6, &Lid7};
// How many pixels one unit of radius has in the settings' paintings, how wide the
// watch's case is in radii, and how much of it is glass.
constexpr F32 UNIT = 101.25f, CASE = 2.24962f, HOLE = 0.666f;
// The outline of the three settings: its radius all the way round, from the right and clockwise.
constexpr S32 ROUND = 120;
constexpr F32 CUT[3][ROUND] = {
    {0.9827f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9778f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9926f, 0.9926f, 0.9975f, 0.9975f, 0.9926f, 0.9975f, 0.9975f, 0.9926f, 0.9926f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9778f, 0.9827f, 0.9778f, 0.9827f, 0.9827f, 0.9827f, 0.9778f, 0.9827f, 0.9827f, 0.9778f, 0.9778f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9877f, 0.9827f, 0.9827f, 0.9827f, 0.9877f, 0.9827f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9926f, 0.9926f, 0.9926f, 0.9926f, 0.9926f, 0.9926f, 0.9926f, 0.9926f, 0.9926f, 0.9877f, 0.9877f, 0.9926f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9877f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9778f, 0.9827f, 0.9827f, 0.9827f, 0.9827f, 0.9778f, 0.9778f, 0.9827f, 0.9827f, 0.9778f, 0.9778f, 0.9827f, 0.9827f},
    {0.9531f, 0.9531f, 0.9531f, 0.9531f, 0.9531f, 0.9531f, 0.9531f, 0.9531f, 0.958f, 0.963f, 0.963f, 0.963f, 0.963f, 0.963f, 0.9679f, 0.9679f, 0.9679f, 0.9679f, 0.963f, 0.963f, 0.963f, 0.963f, 0.958f, 0.9679f, 0.9679f, 0.9728f, 0.9827f, 0.9975f, 1.017f, 1.037f, 1.057f, 1.037f, 1.017f, 0.9975f, 0.9827f, 0.9728f, 0.9679f, 0.9679f, 0.963f, 0.9679f, 0.9679f, 0.9679f, 0.9679f, 0.9679f, 0.9679f, 0.9679f, 0.9728f, 0.9679f, 0.9679f, 0.9679f, 0.963f, 0.963f, 0.958f, 0.9531f, 0.9531f, 0.9481f, 0.9481f, 0.9481f, 0.9531f, 0.9531f, 0.958f, 0.963f, 0.9679f, 0.9728f, 0.9827f, 0.9877f, 1.002f, 1.017f, 1.042f, 1.062f, 1.081f, 1.096f, 1.106f, 1.111f, 1.106f, 1.086f, 1.067f, 1.047f, 1.017f, 0.9975f, 0.9827f, 0.9679f, 0.958f, 0.958f, 0.958f, 0.963f, 0.9728f, 0.9827f, 1.007f, 1.032f, 1.062f, 1.037f, 1.007f, 0.9877f, 0.9778f, 0.9679f, 0.963f, 0.963f, 0.963f, 0.9728f, 0.9827f, 1.002f, 1.022f, 1.047f, 1.072f, 1.096f, 1.106f, 1.116f, 1.106f, 1.106f, 1.086f, 1.062f, 1.042f, 1.017f, 1.002f, 0.9926f, 0.9827f, 0.9728f, 0.9679f, 0.963f},
    {1.022f, 1.017f, 1.007f, 0.9877f, 0.958f, 0.9284f, 0.9086f, 0.884f, 0.8642f, 0.8494f, 0.8395f, 0.8296f, 0.8247f, 0.8198f, 0.8148f, 0.8099f, 0.8198f, 0.8198f, 0.8247f, 0.8346f, 0.8444f, 0.8593f, 0.8741f, 0.8938f, 0.9185f, 0.9481f, 0.9778f, 1.012f, 1.032f, 1.052f, 1.057f, 1.047f, 1.032f, 1.012f, 0.9778f, 0.9481f, 0.9185f, 0.8938f, 0.8741f, 0.8593f, 0.8444f, 0.8346f, 0.8247f, 0.8198f, 0.8198f, 0.8099f, 0.8148f, 0.8198f, 0.8247f, 0.8296f, 0.8395f, 0.8543f, 0.8691f, 0.884f, 0.9086f, 0.9333f, 0.963f, 0.9877f, 1.002f, 1.012f, 1.017f, 1.017f, 1.007f, 0.9926f, 0.9679f, 0.9432f, 0.9136f, 0.8938f, 0.8741f, 0.8593f, 0.8444f, 0.8346f, 0.8247f, 0.8198f, 0.8198f, 0.8198f, 0.8198f, 0.8198f, 0.8247f, 0.8346f, 0.8444f, 0.8593f, 0.8741f, 0.8938f, 0.9185f, 0.9432f, 0.9778f, 1.012f, 1.032f, 1.047f, 1.057f, 1.052f, 1.037f, 1.022f, 0.9827f, 0.958f, 0.9284f, 0.9037f, 0.8889f, 0.8691f, 0.8543f, 0.8444f, 0.8346f, 0.8247f, 0.8247f, 0.8247f, 0.8247f, 0.8247f, 0.8296f, 0.8346f, 0.8494f, 0.8642f, 0.879f, 0.8988f, 0.9185f, 0.9432f, 0.9728f, 0.9926f, 1.012f, 1.022f}};
