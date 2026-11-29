/** Original Aelo cursor selection. LGPL-2.1-only. */
#pragma once

#include "llwindow.h"
#include <array>
#include <string>
#include <string_view>
#include <vector>
#include <cstdint>
#include <utility>

namespace AeloCursors
{
enum class Style { Viewer, Aelo, Frosted, Rose };
struct Design
{
    ECursorType type;
    const char* name;
    const wchar_t* resource;
    int x, y;
};

inline constexpr std::array designs{
    Design{UI_CURSOR_ARROW, "pointer", L"AELO_POINTER", 5, 3},
    Design{UI_CURSOR_HAND, "hand", L"AELO_HAND", 14, 4},
    Design{UI_CURSOR_TOOLPAN, "grab", L"AELO_GRAB", 16, 15},
    Design{UI_CURSOR_TOOLGRAB, "grabbing", L"AELO_GRABBING", 16, 15},
    Design{UI_CURSOR_IBEAM, "text", L"AELO_TEXT", 16, 16},
    Design{UI_CURSOR_SIZEWE, "sizewe", L"AELO_SIZEWE", 16, 16},
    Design{UI_CURSOR_SIZENS, "sizens", L"AELO_SIZENS", 16, 16},
    Design{UI_CURSOR_SIZENWSE, "sizenwse", L"AELO_SIZENWSE", 16, 16},
    Design{UI_CURSOR_SIZENESW, "sizenesw", L"AELO_SIZENESW", 16, 16},
    Design{UI_CURSOR_ARROW, "frost_pointer", L"AELO_FROST_POINTER", 5, 3},
    Design{UI_CURSOR_HAND, "frost_hand", L"AELO_FROST_HAND", 14, 4},
    Design{UI_CURSOR_ARROW, "rose_pointer", L"AELO_ROSE_POINTER", 5, 3},
    Design{UI_CURSOR_HAND, "rose_hand", L"AELO_ROSE_HAND", 14, 4},
};

inline Style style = Style::Viewer;
inline constexpr std::array<int, 3> sizes{32, 64, 128};
inline constexpr std::size_t themedDesigns = 9;
inline constexpr std::array<std::string_view, 39> themePacks{
    "dashboard", "white_matte", "modern", "glass", "kitty", "kuromi", "y2k",
    "chrome_hearts", "sims", "macos", "lofi", "windows11", "pupcore", "cutecore",
    "night_drive", "porcelain", "crimson_court", "gothic_eclipse", "lofi_afterhours",
    "sakura_daydream", "velvet_senpai", "static_hearts", "seaside_reverie", "mecha_pulse",
    "cozy_breeze", "dreem", "moonveil", "contact_sheet", "glasshouse", "deep_current", "velvet_hour", "arcade_cabinet",
    "paper_district", "sample_room", "night_service", "kitty_hotline",
    "chromaforge", "lumen_grove", "sunstone_relay",
};
inline constexpr std::size_t designCount = designs.size() + themePacks.size() * themedDesigns;
inline constexpr std::size_t firstThemeStyle = std::size_t(Style::Rose) + 1;

inline Style select(int preference, std::string_view theme)
{
    if (preference >= 1 && preference <= 4) return Style(preference - 1);
    for (std::size_t i = 0; i < themePacks.size(); ++i)
        if (themePacks[i] == theme) return Style(firstThemeStyle + i);
    return Style::Aelo;
}

struct PixelCursor
{
    int side=0,hotX=0,hotY=0;
    // Premultiplied RGBA, top row first, suitable for native alpha cursors.
    std::vector<unsigned char> rgba;
    std::uint64_t fingerprint=0;
};
struct GeneratedArtwork
{
    std::string theme;
    std::array<PixelCursor,sizes.size()> pointer,link;
};
inline GeneratedArtwork generatedArtwork;
inline std::string pendingGeneratedTheme;
inline std::uint64_t generatedRevision=0;
inline void clearGenerated()
{
    if(generatedArtwork.theme.empty()&&pendingGeneratedTheme.empty())return;
    generatedArtwork={};pendingGeneratedTheme.clear();++generatedRevision;
}
inline void beginGenerated(const std::string& theme)
{
    generatedArtwork={};pendingGeneratedTheme=theme;++generatedRevision;
}
inline bool waitingForGenerated(Style selected)
{
    return !pendingGeneratedTheme.empty()&&selected==select(0,pendingGeneratedTheme);
}
inline void publishGenerated(GeneratedArtwork value)
{
    generatedArtwork=std::move(value);pendingGeneratedTheme.clear();++generatedRevision;
}
inline const PixelCursor* generatedFor(ECursorType cursor,Style selected,size_t size)
{
    if(generatedArtwork.theme.empty()||selected!=select(0,generatedArtwork.theme)||size>=sizes.size())return nullptr;
    const auto* frame=cursor==UI_CURSOR_HAND?&generatedArtwork.link[size]:
        cursor==UI_CURSOR_ARROW||cursor==UI_CURSOR_WORKING?&generatedArtwork.pointer[size]:nullptr;
    return frame&&!frame->rgba.empty()?frame:nullptr;
}

inline size_t designFor(ECursorType cursor, Style selected)
{
    if (selected == Style::Viewer) return designCount;
    // Inventory/media work often keeps the arrow in its working state. That
    // state must retain the chosen theme instead of reverting to the OS arrow.
    if(cursor==UI_CURSOR_WORKING)cursor=UI_CURSOR_ARROW;
    if (selected == Style::Frosted || selected == Style::Rose)
    {
        const size_t offset = selected == Style::Frosted ? 9 : 11;
        if (cursor == UI_CURSOR_ARROW) return offset;
        if (cursor == UI_CURSOR_HAND) return offset + 1;
    }
    const auto styleIndex = std::size_t(selected);
    for (size_t i = 0; i < themedDesigns; ++i)
        if (designs[i].type == cursor)
            return styleIndex < firstThemeStyle ? i :
                designs.size() + (styleIndex - firstThemeStyle) * themedDesigns + i;
    return designCount;
}

inline const Design& baseDesign(std::size_t index)
{
    return designs[index < designs.size() ? index : (index - designs.size()) % themedDesigns];
}

inline std::string assetName(std::size_t index)
{
    if (index < designs.size()) return designs[index].name;
    return std::string(themePacks[(index - designs.size()) / themedDesigns]) + "_" + baseDesign(index).name;
}
}
