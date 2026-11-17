/** Original bundled UI sounds. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <array>
#include <string_view>
namespace AurexaThemeClicks {
struct Sound { const char* theme; const char* label; const char* uuid; const char* file; };
inline constexpr std::array<Sound,36> sounds = {{
    {"modern", "Modern", "b5e5205f-8025-514c-a5a7-0097af47f1f4", "01_Modern_Soft_Pop.wav"},
    {"glass", "Glass", "ba347475-ccef-5a81-808e-d33ae8fda0a4", "02_Glass_Crystal_Tap.wav"},
    {"dashboard", "Dark Matte", "0f2472a8-71ba-54e6-9898-2e8760ef3e78", "03_Dark_Matte_Deep_Thock.wav"},
    {"white_matte", "White Matte", "8fc080db-eedd-5c06-9fc1-0440ea2b2a15", "04_White_Matte_Porcelain_Tick.wav"},
    {"kitty", "Hello Kitty", "7279f8ad-1540-52ef-9e22-3b70f86792ed", "05_Hello_Kitty_Sugar_Pop.wav"},
    {"kuromi", "Kuromi", "5d1ed725-87a0-5a53-ac44-c6052250b911", "06_Kuromi_Velvet_Chime.wav"},
    {"y2k", "Y2K", "75b7d1cc-1682-58a6-804c-b6f7a2f5dc51", "07_Y2K_Digital_Blip.wav"},
    {"chrome_hearts", "Chrome Hearts", "26c70b22-92fe-5076-a7c3-6da2247a1d94", "08_Chrome_Hearts_Silver_Clink.wav"},
    {"sims", "Life", "93a49e0a-cdee-55bd-b908-d19320267b67", "09_Sims_Playful_Pluck.wav"},
    {"macos", "Desktop", "07a4ec6a-7ef7-5bf8-93a9-8c57b72201f0", "10_macOS_Soft_Haptic.wav"},
    {"lofi", "Lo-fi Cafe", "64b253f5-9e56-5b11-a7bd-d872665abc6e", "11_Lofi_Cafe_Wood_Tick.wav"},
    {"windows11", "Windows 11 inspired", "12ba1a69-745e-590d-a35a-f604db8b17c1", "12_Windows11_Soft_Tactile.wav"},
    {"pupcore", "Pupcore", "b13e6e32-6118-51b1-81fb-596a8f42a272", "13_pupcore_Soft_Pop.wav"},
    {"cutecore", "Cutecore", "7d065d2f-8e98-5b0c-b7e4-3bd68efc242f", "14_cutecore_Soft_Pop.wav"},
    {"crimson_court", "Crimson Court click", "14a259fa-b447-5ed6-ace4-e55dfcb33d15", "premium_crimson_court_click.wav"},
    {"crimson_court_chat", "Crimson Court message", "32049c9c-d60b-511d-97aa-eddb1d2edb88", "premium_crimson_court_message.wav"},
    {"gothic_eclipse", "Gothic Eclipse click", "7908290d-8c49-5162-87e9-c6ad81815e28", "premium_gothic_eclipse_click.wav"},
    {"gothic_eclipse_chat", "Gothic Eclipse message", "36191eb9-dbf6-5977-bcf6-57aff8c011a6", "premium_gothic_eclipse_message.wav"},
    {"lofi_afterhours", "Lofi Afterhours click", "68721d07-18c2-5c0b-a486-17c6ee484593", "premium_lofi_afterhours_click.wav"},
    {"lofi_afterhours_chat", "Lofi Afterhours message", "4fec5be8-596b-5bd3-85f9-0394e4b6f4f3", "premium_lofi_afterhours_message.wav"},
    {"sakura_daydream", "Sakura Daydream click", "53113fa3-fd15-5461-bf03-eb09b3c1f1d0", "premium_sakura_daydream_click.wav"},
    {"sakura_daydream_chat", "Sakura Daydream message", "9f2ccf22-ef63-54df-924b-ecc98765b7f6", "premium_sakura_daydream_message.wav"},
    {"velvet_senpai", "Velvet Senpai click", "ae8155bc-900f-5de0-9bb1-ddc37161c3fd", "premium_velvet_senpai_click.wav"},
    {"velvet_senpai_chat", "Velvet Senpai message", "19afb80b-2f72-586e-8c9e-e44bbfcc233a", "premium_velvet_senpai_message.wav"},
    {"static_hearts", "Static Hearts click", "711b1c6a-55db-5e87-b0e0-c941903b5060", "premium_static_hearts_click.wav"},
    {"static_hearts_chat", "Static Hearts message", "1515257e-d367-5e45-9a75-9204b936a6cd", "premium_static_hearts_message.wav"},
    {"seaside_reverie", "Seaside Reverie click", "9a664694-b462-5978-9274-c3e656f0b853", "premium_seaside_reverie_click.wav"},
    {"seaside_reverie_chat", "Seaside Reverie message", "7a867eac-0a37-559c-92a3-1692bf626469", "premium_seaside_reverie_message.wav"},
    {"mecha_pulse", "Mecha Pulse click", "b2cf722b-4e86-5f30-822a-1a8f7d449360", "premium_mecha_pulse_click.wav"},
    {"mecha_pulse_chat", "Mecha Pulse message", "f20503ea-1eac-5078-bdd1-fd87f514556d", "premium_mecha_pulse_message.wav"},
    {"moonveil", "Moonveil click", "8349927d-34ac-5bb5-a4b0-b95a321de57b", "premium_moonveil_click.wav"},
    {"moonveil_chat", "Moonveil message", "f572bbd4-20df-52f5-8743-72d247b166f8", "premium_moonveil_message.wav"},
    {"contact_sheet", "Contact Sheet shutter", "41a81394-2db3-4b50-a24d-854041ff362f", "premium_contact_sheet_click.wav"},
    {"contact_sheet_chat", "Contact Sheet paper tick", "480cbd2d-198e-466a-81b3-6d20c4569d9d", "premium_contact_sheet_message.wav"},
    {"deep_current_chat", "Deep Current sonar drop", "c0141e75-9d31-4d3b-b43b-7fb6d171be32", "premium_deep_current_message.wav"},
    {"velvet_hour_chat", "Velvet Hour footlight chime", "e063b82a-7df0-492b-81db-aa8d1cff2d15", "premium_velvet_hour_message.wav"},
}};
inline const Sound& forTheme(std::string_view theme) {
    for (const auto& sound : sounds) if (theme == sound.theme) return sound;
    return sounds.front();
}
}
