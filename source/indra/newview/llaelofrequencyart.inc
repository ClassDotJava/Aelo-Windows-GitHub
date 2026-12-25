// SPDX-License-Identifier: LGPL-2.1-only
// Where the paintings lie: sheet, left, top, width, height. Written by design/signature-trio-2026/native/pack.py.
constexpr Sprite Bar{0, 1250, 1201, 605, 109};
constexpr Sprite Blade0{0, 10, 986, 303, 205};
constexpr Sprite Blade1{0, 1005, 666, 311, 227};
constexpr Sprite Blade2{0, 562, 666, 214, 302};
constexpr Sprite Blade3{0, 1622, 10, 231, 314};
constexpr Sprite Blade4{0, 1645, 666, 309, 210};
constexpr Sprite Blade5{0, 1326, 666, 309, 227};
constexpr Sprite Blade6{0, 786, 666, 209, 294};
constexpr Sprite Blade7{0, 10, 666, 226, 310};
constexpr Sprite Column{0, 660, 10, 157, 505};
constexpr Sprite Disc{0, 974, 1201, 128, 128};
constexpr Sprite Dome{0, 1077, 986, 481, 157};
constexpr Sprite Gem0{0, 10, 1342, 150, 68};
constexpr Sprite Gem1{0, 170, 1342, 150, 68};
constexpr Sprite Gem2{0, 330, 1342, 150, 68};
constexpr Sprite Gem3{0, 490, 1342, 150, 68};
constexpr Sprite Hub{0, 246, 666, 306, 306};
constexpr Sprite Knob{0, 1865, 1201, 96, 96};
constexpr Sprite Lean{0, 10, 1201, 540, 131};
constexpr Sprite Moon{0, 1112, 1201, 128, 128};
constexpr Sprite Needle{0, 1425, 10, 187, 371};
constexpr Sprite Note{0, 323, 986, 744, 194};
constexpr Sprite Panel{0, 827, 10, 588, 497};
constexpr Sprite Pick{0, 560, 1201, 128, 129};
constexpr Sprite Record{0, 10, 10, 640, 646};
constexpr Sprite Soft{0, 836, 1201, 128, 128};
constexpr Sprite Sun{0, 698, 1201, 128, 129};
constexpr Sprite White{0, 1040, 1342, 24, 24};
constexpr Sprite Word{0, 650, 1342, 380, 67};
constexpr const Sprite* BLADES[8] = {&Blade0, &Blade1, &Blade2, &Blade3, &Blade4, &Blade5, &Blade6, &Blade7};
constexpr const Sprite* GEMS[4] = {&Gem0, &Gem1, &Gem2, &Gem3};
// Each blade, measured in the wheel's radius: left, top, width, height, and the middle of its face.
constexpr F32 SEAT[8][6] = {{-0.3558f, -1.0051f, 0.7023f, 0.4756f, -0.0447f, -0.7929f}, {0.1551f, -0.8583f, 0.7227f, 0.5276f, 0.521f, -0.5878f}, {0.5081f, -0.3511f, 0.4979f, 0.7023f, 0.7819f, -0.0422f}, {0.3186f, 0.1672f, 0.5369f, 0.7283f, 0.5765f, 0.5289f}, {-0.3837f, 0.5183f, 0.7171f, 0.4868f, 0.0167f, 0.7859f}, {-0.8927f, 0.3158f, 0.7171f, 0.5276f, -0.5416f, 0.5719f}, {-1.0079f, -0.3437f, 0.4849f, 0.6837f, -0.793f, 0.0375f}, {-0.863f, -0.8806f, 0.5239f, 0.719f, -0.5958f, -0.5266f}};
