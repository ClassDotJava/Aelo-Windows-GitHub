/** Optional, contextual beginner hints. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_HELP_TEXT_H
#define LL_AUREXA_HELP_TEXT_H
#include <string>
namespace AurexaHelpText
{
inline bool scope(const std::string& name)
{
    return name == "toolbar_left" || name == "toolbar_right" || name == "toolbar_bottom" ||
        name == "aurexa_inventory" || name == "aurexa_nearby" || name == "aurexa_theme";
}
inline const char* hint(const std::string& context, const std::string& control)
{
    struct Hint { const char* context; const char* control; const char* text; };
    const std::string group = context == "toolbar_left" || context == "toolbar_right" || context == "toolbar_bottom" ? "dock" : context;
    static const Hint hints[] = {
        {"dock", "inventory", "Find your items in Inventory. Open a creator folder to see its contents, then select an item to see available actions."},
        {"dock", "chat", "Conversations contains private messages and chat history. Nearby chat is public to avatars within range."},
        {"dock", "move", "Open movement controls to walk or fly. Click the world before using movement keys so you do not type into a text field."},
        {"dock", "view", "Open camera controls to orbit, pan or zoom your view. Moving the camera does not move your avatar."},
        {"dock", "map", "Search for places on the world map. Teleport changes your location; opening the map does not."},
        {"dock", "people", "Find friends and nearby people. Select someone to see the available profile and messaging actions."},
        {"dock", "appearance", "Manage what your avatar is wearing and save outfits so you can return to a look later."},
        {"dock", "preferences", "Adjust graphics, sound and other viewer settings. Change a little at a time to find what works for your computer."},
        {"dock", "aurexa_home", "The dashboard brings your most-used viewer tools together. Open a tool, then return to the world whenever you are ready."},
        {"dock", "aurexa_theme", "Choose a surface style and accent color. Tooltips and help panels follow the same theme."},
        {"dock", "aurexa_nearby", "Type a public message to people around you. Check the chat range before sending."},
        {"dock", "aurexa_environment", "Preview a different sky or lighting preset. Region lighting and your personal view can be different."},
        {"dock", "aurexa_ao", "AO means Animation Override. Open this panel to manage the animations used for standing, walking and other movement."},
        {"dock", "aurexa_ao_settings", "Choose the animations for your AO set before enabling it. Animation assets must be available in your inventory."},
        {"aurexa_inventory", "all_folders", "Browse creator folders. Clear the search and filters if an item seems missing."},
        {"aurexa_inventory", "clothing", "Open the Clothing system folder. Some clothes are objects in other creator folders; this shortcut does not move them."},
        {"aurexa_inventory", "received", "Find Marketplace deliveries here. Follow the creator instructions if your purchase needs unpacking."},
        {"aurexa_inventory", "outfits", "Manage worn items and save outfits. Add keeps attachments at the same point; Wear may replace them."},
        {"aurexa_inventory", "guide", "Show the inventory instructions below. Open Help > Aelo Beginner Guide for dressing lessons."},
        {"aurexa_nearby", "message", "Nearby chat is public, not a private message. Enter sends; Shift+Enter whispers; Ctrl+Enter shouts."},
        {"aurexa_nearby", "range", "Choose how far your nearby message can be heard. Shout reaches farther than normal speech; whisper reaches less far."},
        {"aurexa_nearby", "history", "Open chat history to review nearby conversation and other messages."},
        {"aurexa_theme", "accent", "Choose your own accent color. Text and selection colors adapt for readability."},
        {"aurexa_theme", "glass_opacity", "Increase opacity when world scenery makes panels difficult to read."},
        {"aurexa_theme", "beginner_guide", "Open short lessons and turn extra beginner hover tips on or off. Your place in the guide is remembered."}
    };
    for (const auto& item : hints)
        if (group == item.context && control == item.control) return item.text;
    return "";
}
inline std::string append(const std::string& original, const std::string& extra, bool enabled)
{
    if (!enabled || extra.empty()) return original;
    return original + (original.empty() ? "" : "\n\n") + "Beginner tip: " + extra;
}
}
#endif
