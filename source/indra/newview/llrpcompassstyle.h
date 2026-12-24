/** Theme artwork for the Orbit compass. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <array>
#include <string_view>

namespace RPCompassStyle
{
enum class Track { Straight, Arc, Steps, Dots, Split, Film };
enum class Ornament { Bars, Diamond, Petal, Stars, Wave, Dial, Stitches, Moon, Brackets,
    Fold, Glass, Rings, Cross, Plumbob, Traffic, Grid, Paw, Heart, Sprocket };

struct Design
{
    std::string_view theme;
    // Depth below the top of the compass at each x coordinate, in percent.
    std::array<int, 11> roof;
    std::array<int, 11> floor;
    Track track;
    Ornament ornament;
    bool curved = false;
    int widthPercent = 100;
};

inline constexpr std::array stations{0, 6, 15, 25, 36, 50, 64, 75, 85, 94, 100};

inline constexpr std::array designs{
    Design{"dashboard", {18, 6, 6, 6, 6, 6, 6, 6, 6, 6, 18},
        {65, 79, 81, 91, 91, 91, 91, 91, 81, 79, 65}, Track::Straight, Ornament::Brackets},
    Design{"white_matte", {8, 3, 3, 5, 5, 5, 5, 5, 5, 17, 34},
        {80, 91, 94, 94, 94, 94, 94, 94, 94, 86, 53}, Track::Split, Ornament::Fold, false, 92},
    Design{"modern", {28, 16, 8, 8, 3, 3, 3, 8, 8, 16, 28},
        {57, 74, 80, 86, 92, 92, 92, 86, 80, 74, 57}, Track::Straight, Ornament::Bars, false, 87},
    Design{"glass", {37, 17, 8, 6, 5, 3, 5, 6, 8, 17, 37},
        {55, 76, 86, 91, 94, 96, 94, 91, 86, 76, 55}, Track::Dots, Ornament::Glass, true},
    Design{"y2k", {31, 14, 7, 10, 6, 3, 3, 4, 5, 12, 26},
        {73, 89, 98, 96, 91, 89, 92, 96, 94, 80, 60}, Track::Arc, Ornament::Rings, true},
    Design{"sims", {29, 16, 6, 6, 6, 2, 6, 6, 6, 16, 29},
        {60, 70, 76, 87, 91, 100, 91, 87, 76, 70, 60}, Track::Steps, Ornament::Plumbob, false, 84},
    Design{"macos", {38, 13, 4, 3, 3, 3, 3, 3, 4, 13, 38},
        {65, 83, 90, 90, 90, 90, 90, 90, 90, 83, 65}, Track::Dots, Ornament::Traffic, true, 77},
    Design{"lofi", {15, 9, 9, 4, 4, 4, 4, 4, 4, 5, 13},
        {79, 85, 91, 93, 93, 93, 93, 93, 90, 90, 78}, Track::Straight, Ornament::Stitches, false, 93},
    Design{"windows11", {23, 8, 8, 8, 5, 5, 5, 5, 7, 8, 23},
        {67, 79, 81, 88, 91, 91, 91, 88, 81, 79, 67}, Track::Split, Ornament::Grid, true},
    Design{"pupcore", {40, 15, 6, 7, 4, 4, 4, 7, 6, 15, 40},
        {67, 87, 92, 95, 97, 99, 97, 95, 92, 87, 67}, Track::Dots, Ornament::Paw, true, 105},
    Design{"cutecore", {29, 6, 6, 5, 5, 5, 5, 5, 6, 6, 29},
        {61, 86, 91, 91, 97, 97, 97, 91, 91, 86, 61}, Track::Split, Ornament::Heart, false, 98},
    Design{"crimson_court", {9, 15, 21, 6, 9, 2, 9, 6, 21, 15, 9},
        {43, 69, 78, 88, 92, 100, 92, 88, 78, 69, 43}, Track::Arc, Ornament::Diamond},
    Design{"gothic_eclipse", {19, 10, 21, 11, 6, 2, 6, 11, 21, 10, 19},
        {71, 80, 76, 95, 88, 100, 88, 95, 76, 80, 71}, Track::Arc, Ornament::Cross},
    Design{"lofi_afterhours", {23, 8, 7, 7, 4, 4, 4, 7, 7, 8, 23},
        {70, 82, 82, 89, 96, 96, 96, 89, 82, 82, 70}, Track::Film, Ornament::Dial},
    Design{"sakura_daydream", {29, 12, 18, 6, 10, 3, 10, 6, 18, 12, 29},
        {54, 76, 85, 92, 88, 99, 88, 92, 85, 76, 54}, Track::Arc, Ornament::Petal, true, 95},
    Design{"velvet_senpai", {6, 8, 19, 10, 6, 4, 6, 10, 19, 8, 6},
        {78, 90, 80, 92, 96, 98, 96, 92, 80, 90, 78}, Track::Arc, Ornament::Heart, true},
    Design{"static_hearts", {27, 4, 17, 4, 7, 7, 7, 4, 17, 4, 27},
        {48, 79, 73, 95, 88, 97, 88, 95, 73, 79, 48}, Track::Steps, Ornament::Heart},
    Design{"seaside_reverie", {33, 23, 10, 3, 3, 10, 7, 4, 4, 13, 28},
        {60, 70, 85, 95, 94, 91, 95, 99, 89, 80, 55}, Track::Arc, Ornament::Wave, true},
    Design{"mecha_pulse", {24, 7, 7, 17, 5, 5, 5, 17, 7, 7, 24},
        {74, 74, 85, 85, 97, 97, 97, 85, 85, 74, 74}, Track::Steps, Ornament::Brackets},
    Design{"cozy_breeze", {34, 15, 7, 7, 11, 5, 11, 7, 7, 15, 34},
        {55, 77, 86, 91, 98, 95, 98, 91, 86, 77, 55}, Track::Dots, Ornament::Stitches, true, 88},
    Design{"dreem", {42, 14, 4, 6, 3, 6, 4, 9, 8, 17, 34},
        {61, 81, 91, 91, 97, 100, 98, 92, 88, 76, 50}, Track::Dots, Ornament::Stars, true},
    Design{"moonveil", {9, 16, 20, 9, 5, 5, 5, 9, 20, 16, 9},
        {25, 45, 70, 85, 94, 99, 94, 85, 70, 45, 25}, Track::Arc, Ornament::Moon, true},
    Design{"glasshouse", {48, 38, 28, 13, 5, 1, 5, 13, 28, 38, 48},
        {74, 87, 92, 94, 96, 96, 96, 94, 92, 87, 74}, Track::Arc, Ornament::Glass, true, 112},
    Design{"deep_current", {35, 19, 9, 6, 6, 6, 6, 6, 9, 19, 35},
        {65, 80, 88, 91, 96, 96, 96, 91, 88, 80, 65}, Track::Arc, Ornament::Wave, true, 123},
    Design{"velvet_hour", {27, 24, 13, 10, 5, 2, 5, 10, 13, 24, 27},
        {68, 82, 83, 91, 98, 100, 98, 91, 83, 82, 68}, Track::Split, Ornament::Diamond, false, 121},
    Design{"night_drive", {38, 20, 10, 10, 4, 4, 4, 10, 10, 20, 38},
        {68, 80, 90, 95, 95, 90, 95, 95, 90, 80, 68}, Track::Split, Ornament::Dial, false, 115},
    Design{"porcelain", {32, 18, 9, 15, 7, 3, 7, 15, 9, 18, 32},
        {69, 84, 90, 86, 94, 97, 94, 86, 90, 84, 69}, Track::Dots, Ornament::Petal, true, 101},
    Design{"contact_sheet", {15, 6, 6, 11, 6, 6, 6, 11, 6, 6, 15},
        {75, 94, 94, 88, 94, 94, 94, 88, 94, 94, 75}, Track::Film, Ornament::Sprocket},
    Design{"frost", {31, 13, 7, 5, 4, 4, 4, 5, 7, 13, 31},
        {57, 74, 84, 87, 91, 95, 91, 87, 84, 74, 57}, Track::Dots, Ornament::Glass, true, 99},
    Design{"midnight", {44, 19, 12, 8, 5, 3, 5, 8, 12, 19, 44},
        {55, 70, 81, 88, 92, 94, 92, 88, 81, 70, 55}, Track::Arc, Ornament::Stars, true, 107},
    Design{"graphite", {26, 7, 7, 7, 4, 4, 4, 7, 7, 7, 26},
        {64, 85, 89, 89, 94, 94, 94, 89, 89, 85, 64}, Track::Steps, Ornament::Bars, false, 94},
    Design{"sunset", {25, 17, 8, 5, 5, 5, 5, 5, 8, 17, 25},
        {59, 75, 84, 89, 94, 96, 94, 89, 84, 75, 59}, Track::Straight, Ornament::Dial, true, 104},
    Design{"mint", {31, 17, 11, 7, 5, 3, 5, 7, 11, 17, 31},
        {65, 78, 85, 93, 92, 89, 92, 93, 85, 78, 65}, Track::Arc, Ornament::Petal, true, 97},
    Design{"paper", {8, 4, 4, 4, 4, 4, 4, 4, 4, 4, 8},
        {91, 91, 89, 94, 94, 94, 94, 94, 89, 91, 91}, Track::Split, Ornament::Fold, false, 89},
    Design{"ribbon", {28, 18, 8, 9, 12, 5, 12, 9, 8, 18, 28},
        {58, 76, 87, 86, 90, 97, 90, 86, 87, 76, 58}, Track::Dots, Ornament::Stitches, true, 103},
    Design{"nightshade", {12, 4, 20, 12, 6, 4, 6, 12, 20, 4, 12},
        {58, 71, 82, 90, 93, 99, 93, 90, 82, 71, 58}, Track::Steps, Ornament::Moon, false, 105},
    Design{"sterling", {35, 17, 7, 7, 7, 4, 7, 7, 7, 17, 35},
        {60, 77, 88, 88, 91, 95, 91, 88, 88, 77, 60}, Track::Split, Ornament::Diamond, false, 96},
    Design{"arcade_cabinet", {30, 14, 6, 6, 6, 6, 6, 6, 6, 14, 30},
        {62, 78, 86, 92, 92, 92, 92, 92, 86, 78, 62}, Track::Steps, Ornament::Grid, false, 104},
    Design{"pixel_blush", {30, 12, 12, 7, 7, 3, 7, 7, 12, 12, 30},
        {70, 86, 86, 93, 93, 97, 93, 93, 86, 86, 70}, Track::Steps, Ornament::Heart, false, 100},
    Design{"ink_mischief", {12, 5, 5, 5, 5, 5, 5, 5, 5, 5, 12},
        {88, 95, 95, 95, 95, 95, 95, 95, 95, 95, 88}, Track::Split, Ornament::Fold, false, 96},
    Design{"koi_garden", {39, 9, 4, 4, 4, 4, 4, 4, 4, 9, 39},
        {61, 91, 96, 96, 96, 96, 96, 96, 96, 91, 61}, Track::Arc, Ornament::Wave, true, 102},
    Design{"paper_district", {10, 5, 5, 5, 5, 5, 5, 5, 5, 5, 10},
        {88, 90, 92, 93, 93, 93, 93, 93, 92, 90, 88}, Track::Split, Ornament::Fold, false, 96},
    Design{"sample_room", {12, 6, 6, 6, 6, 6, 6, 6, 6, 6, 12},
        {86, 90, 91, 92, 92, 92, 92, 92, 91, 90, 86}, Track::Film, Ornament::Sprocket, false, 98},
    Design{"night_service", {24, 12, 7, 6, 6, 4, 6, 6, 7, 12, 24},
        {64, 79, 87, 91, 93, 95, 93, 91, 87, 79, 64}, Track::Straight, Ornament::Dial, true, 106},
    Design{"kitty_hotline", {30, 16, 8, 7, 6, 3, 6, 7, 8, 16, 30},
        {62, 77, 86, 90, 94, 97, 94, 90, 86, 77, 62}, Track::Dots, Ornament::Heart, true, 108},
    Design{"chromaforge", {26, 10, 7, 7, 7, 5, 7, 7, 7, 10, 26},
        {63, 80, 88, 90, 92, 96, 92, 90, 88, 80, 63}, Track::Arc, Ornament::Diamond, false, 110},
    Design{"lumen_grove", {33, 18, 10, 6, 5, 4, 5, 6, 10, 18, 33},
        {61, 76, 85, 92, 94, 96, 94, 92, 85, 76, 61}, Track::Arc, Ornament::Petal, true, 112},
    Design{"sunstone_relay", {22, 11, 6, 6, 6, 6, 6, 6, 6, 11, 22},
        {66, 81, 88, 91, 93, 93, 93, 91, 88, 81, 66}, Track::Straight, Ornament::Rings, false, 102},
    Design{"aelo_midnight", {16, 7, 5, 5, 5, 5, 5, 5, 5, 7, 16},
        {72, 86, 90, 91, 91, 91, 91, 91, 90, 86, 72}, Track::Straight, Ornament::Diamond, true, 92},
    Design{"aelo_daylight", {16, 7, 5, 5, 5, 4, 5, 5, 5, 7, 16},
        {72, 86, 90, 91, 91, 92, 91, 91, 90, 86, 72}, Track::Straight, Ornament::Diamond, true, 92},
    // Compact outlines for layouts that request the ordinary compass instead
    // of the Signature HUD. Preserve the center band for both place labels.
    Design{"rift", {33, 13, 13, 7, 7, 2, 7, 7, 13, 13, 33},
        {67, 87, 87, 93, 93, 98, 93, 93, 87, 87, 67}, Track::Steps, Ornament::Diamond, true, 94},
    Design{"wildcard", {25, 12, 8, 6, 5, 3, 5, 6, 8, 12, 25},
        {75, 88, 92, 94, 95, 97, 95, 94, 92, 88, 75}, Track::Arc, Ornament::Rings, true, 96},
    Design{"graffiti", {31,13,16,7,9,3,7,5,11,12,26},
        {73,87,87,95,92,96,92,94,85,89,70}, Track::Steps, Ornament::Brackets, false, 96},
    Design{"switchboard", {24,9,7,7,7,7,7,7,7,9,24},
        {76,91,93,93,93,93,93,93,93,91,76}, Track::Dots, Ornament::Dial, true, 97},
    Design{"papercraft", {32,19,15,9,4,2,4,9,15,19,32},
        {68,81,85,91,96,98,96,91,85,81,68}, Track::Arc, Ornament::Diamond, true, 97},
    Design{"ghostlight", {37,21,11,8,5,2,5,8,11,21,37},
        {63,79,89,92,95,98,95,92,89,79,63}, Track::Arc, Ornament::Rings, true, 96},
    Design{"drift", {34,12,7,7,7,7,7,7,7,12,34},
        {66,88,93,93,93,93,93,93,93,88,66}, Track::Dots, Ornament::Grid, true, 97},
    Design{"chroma", {36,11,7,7,7,7,7,7,7,11,36},
        {64,89,93,93,93,93,93,93,93,89,64}, Track::Arc, Ornament::Rings, true, 97},
    Design{"murmur", {22,11,8,8,8,5,8,8,8,11,22},
        {78,89,92,92,92,95,92,92,92,89,78}, Track::Straight, Ornament::Stitches, true, 96},
    Design{"thorn", {22,11,8,8,8,5,8,8,8,11,22},
        {78,89,92,92,92,95,92,92,92,89,78}, Track::Split, Ornament::Diamond, true, 96},
    Design{"vesper", {22,11,8,8,8,5,8,8,8,11,22},
        {78,89,92,92,92,95,92,92,92,89,78}, Track::Arc, Ornament::Moon, true, 96},
    Design{"seam", {22,11,8,8,8,5,8,8,8,11,22},
        {78,89,92,92,92,95,92,92,92,89,78}, Track::Straight, Ornament::Stitches, true, 96},
    Design{"void", {30,14,8,6,5,4,5,6,8,14,30},
        {70,86,92,94,95,96,95,94,92,86,70}, Track::Arc, Ornament::Rings, true, 96},
    Design{"paradox", {26,13,9,7,6,5,6,7,9,13,26},
        {74,87,91,93,94,95,94,93,91,87,74}, Track::Arc, Ornament::Rings, true, 96},
    Design{"mono", {37,13,7,7,7,7,7,7,7,13,37},
        {63,87,93,93,93,93,93,93,93,87,63}, Track::Straight, Ornament::Dial, true, 97},
    Design{"frequency", {29,12,9,9,9,5,9,9,9,12,29},
        {71,88,91,91,91,95,91,91,91,88,71}, Track::Split, Ornament::Bars, true, 96},
    Design{"typeset", {14,7,7,7,7,7,7,7,7,7,14},
        {86,93,93,93,93,93,93,93,93,93,86}, Track::Straight, Ornament::Brackets, true, 97},
    Design{"trace", {32, 16, 16, 6, 6, 4, 4, 4, 9, 9, 22},
        {71, 86, 86, 92, 92, 96, 96, 91, 91, 78, 59}, Track::Steps, Ornament::Brackets, false, 98},
    Design{"sidekick", {36, 18, 8, 4, 4, 4, 4, 4, 8, 18, 36},
        {64, 82, 92, 96, 96, 96, 96, 96, 92, 82, 64}, Track::Dots, Ornament::Dial, true, 94},
    Design{"meridian", {33, 23, 15, 9, 5, 2, 5, 9, 15, 23, 33},
        {69, 80, 89, 92, 93, 96, 93, 92, 89, 80, 69}, Track::Arc, Ornament::Stars, true},
    Design{"isoline", {21, 11, 7, 6, 6, 6, 6, 6, 7, 11, 21},
        {79, 89, 93, 94, 94, 94, 94, 94, 93, 89, 79}, Track::Straight, Ornament::Grid, true, 96},
    Design{"isoline_dark", {22, 12, 8, 7, 7, 7, 7, 7, 8, 12, 22},
        {78, 88, 92, 93, 93, 93, 93, 93, 92, 88, 78}, Track::Straight, Ornament::Grid, true, 96},
};

inline constexpr const Design& forTheme(std::string_view theme)
{
    for (const auto& design : designs)
        if (theme == design.theme) return design;
    return designs.front();
}

inline constexpr float depthAt(const Design& design, const std::array<int, 11>& side, float x)
{
    for (std::size_t i = 1; i < stations.size(); ++i)
    {
        if (x > float(stations[i])) continue;
        const float t = (x - float(stations[i - 1])) / float(stations[i] - stations[i - 1]);
        const float blend = design.curved ? t * t * (3.f - 2.f * t) : t;
        return float(side[i - 1]) + blend * float(side[i] - side[i - 1]);
    }
    return float(side.back());
}
}
