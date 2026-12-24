/** What each of Aelo's own tools is for, in one short line. SPDX-License-Identifier: LGPL-2.1-only
 *
 * The dock says this when you point at a tool, under its name. Second Life's
 * own tools bring their lines with them. One line per tool of
 * RPToolCatalog::tools (llrptoolcatalog.h): plain words, no full stop. */
#pragma once

#include <string_view>
#include <utility>

namespace RPToolCatalog
{
inline constexpr const char* about(std::string_view id)
{
    constexpr std::pair<std::string_view, const char*> lines[] = {
        {"aelo_spaces", "See every open window at once and switch between them"},
        {"aelo_flow", "Keep the world smooth in busy places"},
        {"aurexa_home", "Your shortcuts, looks and collection in one place"},
        {"aurexa_theme", "Change how everything looks"},
        {"aurexa_ao_settings", "Your own walks, stands and sits"},
        {"aurexa_login_background", "Choose the picture you log in to"},
        {"aurexa_sounds", "Pick the sounds of clicks and messages"},
        {"aurexa_dock", "Arrange and resize the parts of your HUD"},
        {"aurexa_help", "Short guides to Aelo"},
        {"aelo_inventory_sort", "Put loose items into the right folders"},
        {"aelo_wear_favorites", "Your starred things in a small window, a click from worn"},
        {"aurexa_onboarding", "A short tour of the viewer"},
        {"aelo_switch_accounts", "Change to another saved account"},
        {"aelo_shoe_contact", "Set your shoes right on the floor"},
        {"aurexa_avatar_tools", "Adjust eyes, neck, ankles and other joints"},
        {"aelo_accessory_motion", "Let hair, jewelry and clothes move with you"},
        {"preferences", "Everything you can change"},
        {"aurexa_rlv", "See what scripts may restrict, and release it"},
        {"aelo_go_to", "Type or paste a place and go there"},
        {"aelo_land_estate", "Your parcel, its region, rent and access"},
        {"places", "Landmarks and places you have been"},
        {"destinations", "Discover places to visit"},
        {"minimap", "Who and what is around you"},
        {"profile", "What others see about you"},
        {"snapshot", "Frame, light and save a picture"},
        {"aelo_lookat", "See who looks where, and hide where you look"},
        {"aelo_photo_session", "Take pictures together"},
        {"aelo_weather", "Rain, snow and fog around you"},
        {"aurexa_pose", "Bend joints and save a pose"},
        {"aelo_pose_stand", "Stand still while you fit what you wear"},
        {"aelo_flycam", "Fly the camera wherever you like"},
        {"aurexa_camera_motion", "Smooth camera moves that follow your subject"},
        {"aelo_smart_camera", "A camera that stays clear of walls"},
        {"aelo_dollhouse", "Look into your home from above and click to walk"},
        {"aelo_body_motion", "Feet that stand on stairs and slopes"},
        {"aurexa_environment", "Sun, clouds and water, just for you"},
        {"aurexa_graphics", "Looks and speed for your computer"},
        {"aurexa_experience", "Color, lens and film looks for the world"},
        {"aurexa_sparkles", "Light that dances on your jewelry"},
        {"snapshot_native", "Second Life's own camera window"},
        {"aurexa_creator", "Creator tools with a short guide for each"},
        {"aelo_creator_mode", "Fit, texture and pack whole outfits"},
        {"aelo_upload_model", "Bring in a mesh from your computer"},
        {"aelo_upload_image", "Bring in a picture to use as a texture"},
        {"aelo_upload_sound", "Bring in a short sound"},
        {"aelo_upload_animation", "Bring in a movement or a pose"},
        {"aelo_upload_material", "Bring in a ready-made material"},
        {"aelo_upload_multiple", "Bring in many files at once"},
        {"aelo_bulk_mesh", "Bring in many meshes at once"},
        {"aurexa_live_preview", "See your Blender work in the world as you make it"},
        {"aurexa_shape_import", "Load a body shape from a file"},
        {"aurexa_packer", "Check a product, then box it up"},
        {"aurexa_decorate", "Furniture projects, top view and the grid"},
        {"build", "Make and edit objects"},
        {"aelo_surface_placement", "Set objects flush on floors and walls"},
        {"aurexa_rp_inventory", "Your inventory as cards, with tags"},
        {"classic_inventory", "Find, sort and wear your things"},
        {"rp_setup", "Needs, food, zones and parties"},
        {"aurexa_roleplay", "Switch needs and roleplay on or off"},
        {"aurexa_rp_hud", "Your needs at a glance"},
        {"appearance", "Try on and save your looks"},
        {"aelo_outfit_catalog", "Flip through your outfits like a lookbook"},
        {"chat", "Your messages and groups"},
        {"nearby_chat", "What people around you have said"},
        {"aelo_friends_only", "Show only your friends around you"},
        {"aelo_whos_nearby", "Everyone around you, with volume and mute"},
        {"aelo_block_list", "People and objects you have blocked"},
        {"people", "Friends, groups and who is near you"},
        {"reporter", "Tell Second Life about a problem"},
        {"marketplace", "Shop for anything in Second Life"},
        {"aelo_together", "Go places as a group"},
        {"aelo_watch_together", "Watch a video with friends"},
        {"rp_activity", "Choose what friends see you doing"},
        {"notification_well_window", "What happened while you were busy"},
        {"aelo_now_playing", "Show the song you are listening to"},
        {"aelo_volume_mixer", "Every sound on its own slider"},
        {"rp_creator_stores", "Find creators and follow their stores"},
        {"rp_store_editor", "Design the page of your own store"},
        {"aurexa_shop", "Themes, badges and decorations"},
        {"aurexa_stickers", "Put stickers on your profile"},
        {"aelo_events", "Your events, with reminders"},
        {"voice_controls", "Your microphone and who you hear"},
        {"aurexa_overhead", "Speech bubbles and name tags"},
    };
    for (const auto& [name, line] : lines)
        if (name == id) return line;
    return nullptr;
}
}
