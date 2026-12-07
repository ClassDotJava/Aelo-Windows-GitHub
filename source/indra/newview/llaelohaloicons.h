/** Halo compatibility facade for the shared layout icons. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloicons.h"
namespace AeloHaloIcons
{
inline constexpr AeloIcons::Icon forTool(std::string_view command)
{
    const auto icon = AeloIcons::forTool(command);
    return icon == AeloIcons::Icon::None ? AeloIcons::Icon::Apps : icon;
}
inline constexpr AeloIcons::Icon forItem(std::string_view type, bool folder, bool open)
{
    return AeloIcons::forItem(type, folder, open);
}
}
