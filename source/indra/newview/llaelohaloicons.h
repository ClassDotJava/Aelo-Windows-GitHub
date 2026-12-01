/** Halo icon set: one family of 24-unit line icons for the HUD and Inventory. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Paths use AeloRPDraw::icon's "path:" form ("x,y x,y|..." polylines, "cX,Y,R"
 * circles) on a 24x24 grid, drawn with a ~2 unit stroke in the theme's ink. */
#pragma once
#include <string>
#include <string_view>

namespace AeloHaloIcons
{
inline const char* forTool(std::string_view name)
{
    const auto has = [name](std::string_view word) { return name.find(word) != std::string_view::npos; };
    if (has("snapshot") || has("photo")) return "path:3,8 3,19 21,19 21,8 16.5,8 15,5.5 9,5.5 7.5,8 3,8|c12,13,3.5";
    if (has("appearance") || has("outfit") || has("wardrobe")) return "path:9,3.5 12,5.5 15,3.5 20,6.5 18,10.5 16,9.5 16,20.5 8,20.5 8,9.5 6,10.5 4,6.5 9,3.5";
    if (has("environment") || has("sky") || has("weather")) return "path:c12,12,4|12,2.5 12,5|12,19 12,21.5|2.5,12 5,12|19,12 21.5,12|5.3,5.3 7,7|17,17 18.7,18.7|5.3,18.7 7,17|17,7 18.7,5.3";
    if (has("speak") || has("voice")) return "path:9,4 9,13 15,13 15,4 9,4|5.5,11 5.5,12 18.5,12 18.5,11|12,17.5 12,21|8.5,21 15.5,21";
    if (has("chat") || has("conversation") || name == "im") return "path:4,5 20,5 20,16 10,16 5,20 5,16 4,16 4,5";
    if (has("theme")) return "path:c12,12,8.5|c8.5,10,1.2|c12,7.5,1.2|c15.5,10,1.2|12,20.5 12,16 15,14";
    if (has("_ao") || has("animation") || has("pose")) return "path:c12,4.5,2|6,9.5 12,10.5 18,9.5|12,10.5 12,15 9,21|12,15 15,21";
    if (has("gesture")) return "path:8,13 8,5.5 11,5.5 11,11|11,4 14,4 14,11|14,6 17,6 17,14 14,20.5 9,20.5 5,15 6.5,13.5 8,15";
    if (has("build") || has("creator") || has("edit")) return "path:4,8 12,4 20,8 12,12 4,8|4,8 4,16 12,20 20,16 20,8|12,12 12,20";
    if (has("inventory") || has("vault")) return "path:4,8 12,4 20,8 20,17 12,21 4,17 4,8|4,8 12,12 20,8|12,12 12,21";
    if (has("people") || has("friend") || has("contact")) return "path:c9,8,3.5|3,20 3.5,17 6,14.5 9,14 12,14.5 14.5,17 15,20|15.5,4.8 17.5,5.5 18.5,7.5 17.5,10 15.5,11|17.5,14.5 20,17 21,20";
    if (has("search") || has("find")) return "path:c10.5,10.5,6.5|15.5,15.5 20.5,20.5";
    if (has("minimap") || has("map")) return "path:3,6 9,4 15,6 21,4 21,18 15,20 9,18 3,20 3,6|9,4 9,18|15,6 15,20";
    if (has("home")) return "path:4,11 12,4 20,11 20,20 4,20 4,11|10,20 10,15 14,15 14,20";
    if (has("place") || has("landmark") || has("destination")) return "path:12,21 6.5,13.5 6,10 8,5.5 12,3.5 16,5.5 18,10 17.5,13.5 12,21|c12,10,2.3";
    if (has("travel") || has("teleport")) return "path:13,3 5,14 11,14 10,21 19,10 13,10 13,3";
    if (has("bell") || has("notification")) return "path:6,16.5 6,11 8,6.5 12,5 16,6.5 18,11 18,16.5 20,18.5 4,18.5 6,16.5|10,21 14,21";
    if (has("profile") || has("avatar")) return "path:c12,8,4|4.5,20.5 6,16.5 9,14.5 15,14.5 18,16.5 19.5,20.5";
    if (has("mixer") || has("sound") || has("audio")) return "path:6,4 6,20|12,4 12,20|18,4 18,20|4,15 8,15|10,9 14,9|16,13 20,13";
    if (has("setting") || has("preference")) return "path:c12,12,3|12,3 12,6|12,18 12,21|3,12 6,12|18,12 21,12|5.6,5.6 7.8,7.8|16.2,16.2 18.4,18.4|5.6,18.4 7.8,16.2|16.2,7.8 18.4,5.6";
    if (has("download") || has("update")) return "path:12,3 12,15|7,10 12,15 17,10|4,19 20,19";
    if (has("back")) return "path:15,5 8,12 15,19";
    if (has("forward")) return "path:9,5 16,12 9,19";
    if (has("folder")) return "path:3,7 9,7 11,9 21,9 21,19 3,19 3,7";
    if (has("landmark")) return "path:12,21 6.5,13.5 6,10 8,5.5 12,3.5 16,5.5 18,10 17.5,13.5 12,21";
    return "path:c12,12,8";
}

// Inventory rows by asset type name (LLAssetType::lookup) and folders.
inline const char* forItem(std::string_view type, bool folder, bool open)
{
    if (folder) return open ? "path:3,7 9,7 11,9 21,9 19,19 3,19 3,7|3,12 21,12" : "path:3,7 9,7 11,9 21,9 21,19 3,19 3,7";
    if (type == "clothing") return forTool("outfit");
    if (type == "bodypart") return forTool("profile");
    if (type == "landmark") return forTool("place");
    if (type == "animatn" || type == "animation") return "path:6,4 19,12 6,20 6,4";
    if (type == "gesture") return forTool("gesture");
    if (type == "texture" || type == "snapshot") return "path:3,5 21,5 21,19 3,19 3,5|3,16 9,11 13,14 16,12 21,16|c16,9,1.5";
    if (type == "notecard") return "path:6,3 15,3 19,7 19,21 6,21 6,3|15,3 15,7 19,7|9,11 16,11|9,14 16,14|9,17 13,17";
    if (type == "lsltext" || type == "script") return "path:8,7 3,12 8,17|16,7 21,12 16,17|14,5 10,19";
    if (type == "sound") return "path:4,9 8,9 13,5 13,19 8,15 4,15 4,9|16,9 17.5,12 16,15|18.5,6.5 21,12 18.5,17.5";
    if (type == "settings") return forTool("sky");
    if (type == "material") return "path:c12,12,8|c12,12,4";
    return forTool("inventory"); // objects and anything else
}
}
