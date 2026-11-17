/** Aelo workspace layout policy. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_LAYOUT_H
#define LL_AUREXA_LAYOUT_H
#include <string>
#include <algorithm>
#include <array>
namespace AurexaLayout
{
inline bool independent(const std::string& style) { return style == "roleplay_survival" || style == "moonveil" || style == "contact_sheet" || style == "sims" || style == "macos" || style == "lofi" || style == "windows11" || style == "pupcore" || style == "cutecore"; }
inline std::string toolbarFile(const std::string& style)
{
    return independent(style) ? "toolbars-aurexa-" + style + ".xml" : "toolbars.xml";
}
// Pixel translation from the centered panel, clamped to available toolbar space.
// 0=left, 1=right, 2=bottom. macOS and other themes retain native centering.
struct Offset { int x = 0; int y = 0; };
inline Offset offset(const std::string& style, int side, int width, int height,
                     int left, int bottom, int panel_width, int panel_height)
{
    Offset result;
    if (style == "moonveil")
    {
        if (side == 0) result.y = std::max(0, height - panel_height - 28) - bottom;
        return result;
    }
    if (style == "lofi")
    {
        if (side == 2) result.x = std::max(0, std::min(20, width - panel_width)) - left;
        else result.y = std::max(0, height - panel_height - 20) - bottom;
        return result;
    }
    if (style != "sims") return result;
    if (side == 0) result.y = std::max(0, std::min(12, height - panel_height)) - bottom;
    if (side == 1) result.y = std::max(0, height - panel_height - 12) - bottom;
    if (side == 2) result.x = std::max(0, width - panel_width - 12) - left;
    return result;
}
struct HomeControl { const char* name; int left, top, width, height; };
inline const std::array<HomeControl, 20>& lifeHome()
{
    static const std::array<HomeControl, 20> controls = {{
        {"brand", 24, 42, 142, 30},
        {"resident_name", 190, 44, 420, 26},
        {"region_name", 640, 42, 260, 30},
        {"collection_search", 24, 98, 530, 34},
        {"search_go", 564, 98, 80, 34},
        {"return_world", 660, 98, 240, 34},
        {"open_collection", 24, 152, 210, 44},
        {"open_outfits", 246, 152, 210, 44},
        {"open_ao", 468, 152, 210, 44},
        {"open_chat", 690, 152, 210, 44},
        {"open_people", 24, 208, 210, 44},
        {"open_map", 246, 208, 210, 44},
        {"open_theme", 468, 208, 210, 44},
        {"open_settings", 690, 208, 210, 44},
        {"quick_nearby", 24, 270, 280, 40},
        {"quick_sky", 316, 270, 280, 40},
        {"quick_graphics", 608, 270, 292, 40},
        {"balance_label", 24, 331, 120, 18},
        {"balance_value", 154, 325, 240, 30},
        {"brand_footer", 610, 331, 290, 18}
    }};
    return controls;
}
inline const std::array<HomeControl, 27>& lofiHome()
{
    static const std::array<HomeControl, 27> controls = {{
        {"brand", 24, 42, 400, 30},
        {"workspace_caption", 24, 80, 500, 20},
        {"return_world", 650, 44, 206, 34},
        {"region_name", 24, 110, 390, 26},
        {"resident_name", 440, 110, 416, 26},
        {"greeting", 24, 150, 832, 44},
        {"collection_search", 24, 214, 650, 34},
        {"search_go", 690, 214, 166, 34},
        {"collection_card", 24, 286, 268, 240},
        {"collection_title", 40, 306, 236, 30},
        {"quick_collection", 40, 350, 236, 34},
        {"quick_outfits", 40, 396, 236, 34},
        {"open_ao", 40, 442, 236, 34},
        {"world_card", 306, 286, 268, 240},
        {"world_heading", 322, 306, 236, 30},
        {"quick_sky", 322, 350, 236, 34},
        {"quick_graphics", 322, 396, 236, 34},
        {"open_map", 322, 442, 236, 34},
        {"social_card", 588, 286, 268, 240},
        {"social_heading", 604, 306, 236, 30},
        {"quick_nearby", 604, 350, 236, 34},
        {"quick_chat", 604, 396, 236, 34},
        {"open_people", 604, 442, 236, 34},
        {"open_creator", 24, 550, 268, 34},
        {"open_theme", 306, 550, 268, 34},
        {"open_settings", 588, 550, 268, 34},
        {"brand_footer", 24, 594, 832, 18}
    }};
    return controls;
}

inline const std::array<HomeControl, 27>& pupcoreHome()
{
    static const std::array<HomeControl, 27> controls = {{
        {"brand", 24, 42, 400, 30},
        {"workspace_caption", 24, 80, 500, 20},
        {"return_world", 650, 44, 206, 34},
        {"region_name", 24, 110, 390, 26},
        {"resident_name", 440, 110, 416, 26},
        {"greeting", 24, 150, 832, 44},
        {"collection_search", 24, 214, 650, 34},
        {"search_go", 690, 214, 166, 34},
        {"collection_card", 24, 280, 292, 248},
        {"collection_title", 42, 300, 250, 30},
        {"quick_collection", 42, 348, 256, 36},
        {"quick_outfits", 42, 398, 256, 36},
        {"open_ao", 42, 448, 256, 36},
        {"world_card", 334, 280, 522, 116},
        {"world_heading", 352, 294, 480, 28},
        {"quick_sky", 352, 340, 150, 36},
        {"quick_graphics", 516, 340, 158, 36},
        {"open_map", 688, 340, 150, 36},
        {"social_card", 334, 412, 522, 116},
        {"social_heading", 352, 426, 480, 28},
        {"quick_nearby", 352, 472, 150, 36},
        {"quick_chat", 516, 472, 158, 36},
        {"open_people", 688, 472, 150, 36},
        {"open_creator", 24, 550, 268, 34},
        {"open_theme", 306, 550, 268, 34},
        {"open_settings", 588, 550, 268, 34},
        {"brand_footer", 24, 594, 832, 18},
    }};
    return controls;
}
inline const std::array<HomeControl, 27>& cutecoreHome()
{
    static const std::array<HomeControl, 27> controls = {{
        {"brand", 24, 42, 400, 30},
        {"workspace_caption", 24, 80, 500, 20},
        {"return_world", 650, 44, 206, 34},
        {"region_name", 24, 110, 390, 26},
        {"resident_name", 440, 110, 416, 26},
        {"greeting", 24, 150, 832, 44},
        {"collection_search", 24, 214, 650, 34},
        {"search_go", 690, 214, 166, 34},
        {"collection_card", 24, 280, 832, 76},
        {"collection_title", 42, 303, 180, 30},
        {"quick_collection", 240, 300, 190, 36},
        {"quick_outfits", 444, 300, 190, 36},
        {"open_ao", 648, 300, 190, 36},
        {"world_card", 24, 364, 832, 76},
        {"world_heading", 42, 387, 180, 30},
        {"quick_sky", 240, 384, 190, 36},
        {"quick_graphics", 444, 384, 190, 36},
        {"open_map", 648, 384, 190, 36},
        {"social_card", 24, 448, 832, 76},
        {"social_heading", 42, 471, 180, 30},
        {"quick_nearby", 240, 468, 190, 36},
        {"quick_chat", 444, 468, 190, 36},
        {"open_people", 648, 468, 190, 36},
        {"open_creator", 24, 550, 268, 34},
        {"open_theme", 306, 550, 268, 34},
        {"open_settings", 588, 550, 268, 34},
        {"brand_footer", 24, 594, 832, 18},
    }};
    return controls;
}

}
#endif
