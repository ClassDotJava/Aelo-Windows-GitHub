/** Aelo Premium Atelier. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <array>
#include <string_view>

namespace AeloAtelier
{
struct Profile
{
    std::string_view id;
    const char* label;
    unsigned body, ink, accent, frame, muted, barInk, material, primary, onPrimary;
    int radius;
    bool light;
};
inline constexpr std::array profiles{
    Profile{"noir_studio","NOIR STUDIO",0x17181B,0xFAFAFA,0xFFC376,0x55565A,0xADB0B5,0xFAFAFA,0x18191C,0xE4E3E1,0x111214,9,false},
    Profile{"aura","AURA",0xF5F3FF,0x27243F,0x7054BE,0xC6BCEE,0x67617A,0x27243F,0xFCF4FF,0x735CC5,0xFFFFFF,22,true},
    Profile{"oxblood","OXBLOOD",0x220B13,0xFFF3F1,0xFF9AA7,0xBF8289,0xD7B7BF,0xFFF3F1,0x460C1B,0x9D0E2B,0xFFFFFF,11,false},
    Profile{"archive","ARCHIVE",0xF3EBD5,0x30271D,0x9A4429,0xB79A70,0x6D5A44,0xF5E6C8,0x362A21,0x71432A,0xFFF9EE,5,true},
    Profile{"afterimage","AFTERIMAGE",0x12122C,0xF8F9FF,0x8CE7FF,0x7374AD,0xB2B2D7,0xF8F9FF,0x171438,0x8ACCFF,0x130F27,6,false},
    Profile{"milk_and_honey","MILK AND HONEY",0xFFF9E8,0x432914,0xA5530C,0xE6AA59,0x785733,0x432914,0xFFF4D9,0xFFBB39,0x482709,19,true},
    Profile{"titanium","TITANIUM",0xE4E7EB,0x171B21,0xAE3506,0x88919C,0x515763,0x171B21,0xE0E2E5,0x292D32,0xFFFFFF,7,true},
    Profile{"blush_index","BLUSH INDEX",0xFFF6F9,0x4D2336,0xB43B6A,0xDB97B2,0x865B6B,0x61283D,0xFFE1EC,0xB73566,0xFFFFFF,14,true},
};
inline constexpr const Profile* find(std::string_view id)
{
    for (const auto& p : profiles) if (id == p.id) return &p;
    return nullptr;
}
inline const Profile* active = nullptr;
enum Sheet { Banner, Left, Right, Crest, Badge, Dock, Rail, Bar, Keys, Folders, Count };
struct Grid { const char* file; int columns, rows, width, height; };
inline constexpr std::array<Grid, Count> sheets{{
    {"banner",4,16,2048,2048}, {"left",8,8,1024,1024}, {"right",8,8,1024,1024},
    {"crest",8,8,1024,512}, {"badge",8,8,1024,1024}, {"dock",1,1,1024,128},
    {"rail",1,1,128,512}, {"bar",1,1,1024,128}, {"keys",8,8,1024,1024},
    {"folders",6,1,768,128}
}};
}
