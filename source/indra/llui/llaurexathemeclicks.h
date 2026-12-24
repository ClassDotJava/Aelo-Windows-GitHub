/** Original bundled UI sounds. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <array>
#include <string>
#include <string_view>
namespace AurexaThemeClicks {
struct Sound {
    const char* theme;
    const char* label;
    const char* uuid;
    const char* file;
    const char* playback = uuid;

    static constexpr std::string_view messageSuffix = "_chat";
    bool isMessage() const { return std::string_view(theme).ends_with(messageSuffix); }
};
inline constexpr auto sounds = std::to_array<Sound>({
    {"modern", "Modern", "b5e5205f-8025-514c-a5a7-0097af47f1f4", "01_Modern_Soft_Pop.wav"},
    {"glass", "Glass", "ba347475-ccef-5a81-808e-d33ae8fda0a4", "02_Glass_Crystal_Tap.wav"},
    {"dashboard", "Dark Matte", "0f2472a8-71ba-54e6-9898-2e8760ef3e78", "03_Dark_Matte_Deep_Thock.wav"},
    {"white_matte", "White Matte", "8fc080db-eedd-5c06-9fc1-0440ea2b2a15", "04_White_Matte_Porcelain_Tick.wav"},
    {"y2k", "Y2K", "75b7d1cc-1682-58a6-804c-b6f7a2f5dc51", "07_Y2K_Digital_Blip.wav"},
    {"sims", "Life", "93a49e0a-cdee-55bd-b908-d19320267b67", "09_Sims_Playful_Pluck.wav"},
    {"macos", "Desktop", "07a4ec6a-7ef7-5bf8-93a9-8c57b72201f0", "10_macOS_Soft_Haptic.wav"},
    {"lofi", "Lo-fi Cafe", "64b253f5-9e56-5b11-a7bd-d872665abc6e", "11_Lofi_Cafe_Wood_Tick.wav"},
    {"windows11", "Windows 11 inspired", "12ba1a69-745e-590d-a35a-f604db8b17c1", "12_Windows11_Soft_Tactile.wav"},
    {"pupcore", "Pupcore", "b13e6e32-6118-51b1-81fb-596a8f42a272", "13_pupcore_Soft_Pop.wav"},
    {"cutecore", "Cutecore", "7d065d2f-8e98-5b0c-b7e4-3bd68efc242f", "14_cutecore_Soft_Pop.wav"},
#include "llaelopremiumsounds.inc"
});
inline const Sound* find(std::string_view theme) {
    for (const auto& sound : sounds) if (theme == sound.theme) return &sound;
    return nullptr;
}
// Manual choices bypass the theme's own feedback switch.
inline const char* soundSwitch(std::string_view theme) {
    if (theme == "rift") return "AeloRiftSounds";
    if (theme == "wildcard") return "AeloWildCardSounds";
    if (theme == "graffiti") return "AeloGraffitiSounds";
    if (theme == "switchboard") return "AeloSwitchboardSounds";
    if (theme == "papercraft") return "AeloPapercraftSounds";
    if (theme == "ghostlight") return "AeloGhostlightSounds";
    if (theme == "typeset") return "AeloTypesetSounds";
    if (theme == "drift") return "AeloDriftSounds";
    if (theme == "frequency") return "AeloFrequencySounds";
    if (theme == "murmur") return "AeloMurmurSounds";
    if (theme == "thorn") return "AeloThornSounds";
    if (theme == "vesper") return "AeloVesperSounds";
    if (theme == "seam") return "AeloSeamSounds";
    if (theme == "void") return "AeloVoidSounds";
    if (theme == "paradox") return "AeloParadoxSounds";
    if (theme == "mono") return "AeloMonoSounds";
    if (theme == "chroma") return "AeloChromaSounds";
    if (theme == "sidekick") return "AeloSidekickSounds";
    if (theme == "trace") return "AeloTraceSounds";
    if (theme == "meridian") return "AeloMeridianSounds";
    if (theme == "isoline" || theme == "isoline_dark") return "AeloIsolineSounds";
    if (theme == "koi_garden") return "AeloKoiGardenSounds";
    return nullptr;
}
// The message cue for a theme. Themes without their own use this one.
inline constexpr std::string_view defaultMessage = "glasshouse_chat";
inline const Sound* messageFor(std::string_view theme) {
    const auto* own = find(std::string(theme) + std::string(Sound::messageSuffix));
    return own ? own : find(defaultMessage);
}
inline const Sound& forTheme(std::string_view theme) {
    const auto* sound = find(theme);
    return sound ? *sound : sounds.front();
}
// A saved picker choice is stable across releases. New PCM uses a distinct
// decoded-cache UUID so an upgraded viewer hears the new sound immediately.
inline const Sound* clickForChoice(std::string_view selected) {
    for (const auto& sound : sounds) {
        if (selected != sound.uuid) continue;
        if (!sound.isMessage()) return &sound;
        // Earlier click pickers also offered message cues. Use the matching theme's click.
        std::string_view theme = sound.theme;
        theme.remove_suffix(Sound::messageSuffix.size());
        return find(theme);
    }
    return nullptr;
}
}
