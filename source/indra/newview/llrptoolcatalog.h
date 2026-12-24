/** Shortcuts shown in Orbit's tool browser and dock editor. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <array>
#include <string_view>

namespace RPToolCatalog
{
enum class Group { All, Overflow, Everyday, Camera, Create, Roleplay, Social };

struct Section
{
    Group group;
    const char* title;
};

inline constexpr std::array sections{
    Section{Group::Overflow, "Dock overflow"},
    Section{Group::Everyday, "Everyday & appearance"},
    Section{Group::Camera, "Camera & graphics"},
    Section{Group::Create, "Creator tools & building"},
    Section{Group::Roleplay, "Roleplay & inventory"},
    Section{Group::Social, "Social & Decoration Shop"},
    Section{Group::All, "Browse all commands"},
};

struct Tool
{
    const char* id;
    const char* title;
    Group group;
    const char* keywords;
    const char* floater = nullptr;
    const char* icon = "Command_Avatar_Icon";
    const char* menuItem = nullptr;
    const char* menuAction = nullptr;
    const char* menuEnable = nullptr;
};

inline constexpr std::array tools{
    Tool{"aelo_spaces", "Spaces / Window Overview", Group::Everyday, "windows layout workspace overview arrange pin switch", "aelo_spaces", "Command_Inventory_Icon"},
    Tool{"aelo_flow", "Flow / Smoothness", Group::Camera, "frame budget streaming crowd performance smooth loading", "aelo_flow", "Command_Preferences_Icon"},
    Tool{"aurexa_home", "Aelo Home", Group::Everyday, "dashboard shortcuts"},
    Tool{"aurexa_theme", "Themes & Appearance", Group::Everyday, "aelo studio themes and appearance change themes switch themes skins dark light premium signature"},
    Tool{"aurexa_ao_settings", "Animation Overrider (AO)", Group::Everyday, "typing firestorm import movement"},
    Tool{"aurexa_login_background", "Login Background", Group::Everyday, "startup backdrop"},
    Tool{"aurexa_sounds", "Interface Sounds", Group::Everyday, "click audio feedback"},
    Tool{"aurexa_dock", "Dock & Layout", Group::Everyday, "orbit classic scale compass size"},
    Tool{"aurexa_help", "Viewer Help", Group::Everyday, "onboarding tour basics"},
    Tool{"aelo_inventory_sort", "Sort inventory", Group::Everyday, "sort tidy organize organise auto file folders received items clean up", "aelo_inventory_sort", "Command_Inventory_Icon"},
    Tool{"aelo_wear_favorites", "Wearable favorites", Group::Everyday, "favorites favourites stars starred quick wear outfit clothes small window", "aelo_wear_favorites", "Command_Appearance_Icon"},
    Tool{"aurexa_onboarding", "Welcome Tour", Group::Everyday, "onboarding setup tutorial", "aurexa_onboarding", "Command_Destinations_Icon"},
    Tool{"aelo_switch_accounts", "Switch Accounts", Group::Everyday, "saved logins switch avatar account", "aelo_switch_accounts", "Command_Profile_Icon"},
    Tool{"aelo_shoe_contact", "Shoe Contact", Group::Everyday, "shoe detection footwear rigged shoes hover height ground snap feet", "aelo_shoe_contact", "Command_Move_Icon"},
    Tool{"aurexa_avatar_tools", "Avatar Joint Tools", Group::Everyday, "skeleton eye neck ankle joints", "aurexa_avatar_tools", "Command_Appearance_Icon"},
    Tool{"aelo_accessory_motion", "Hair, jewelry and clothes motion", Group::Everyday, "clothing skirt dress coat fabric cloth flexi necklace pendant chain jewelry hair dreads braids curls wind physics swing accessory accessories appearance motion", "aelo_accessory_motion", "Command_Appearance_Icon"},
    Tool{"preferences", "Preferences", Group::Everyday, "settings accessibility reduced motion"},
    Tool{"aurexa_rlv", "RLV Controls", Group::Everyday, "script restrictions safeword release"},
    Tool{"aelo_go_to", "Go to", Group::Everyday, "teleport history slurl bookmark landmark", "aelo_go_to", "Command_Places_Icon"},
    Tool{"aelo_land_estate", "Land & Estate", Group::Everyday, "parcel buy land rent pass region", "aelo_land_estate", "Command_Places_Icon"},
    Tool{"places", "Places & Landmarks", Group::Everyday, "bookmarks teleport history landmarks"},
    Tool{"destinations", "Destinations Guide", Group::Everyday, "discover explore locations"},
    Tool{"minimap", "Mini-map", Group::Everyday, "nearby map navigation"},
    Tool{"profile", "My Profile", Group::Everyday, "account profile portrait"},
    Tool{"snapshot", "Snapshot Studio", Group::Camera, "photo mode transparent png export scenes grid"},
    Tool{"aelo_lookat", "Look at", Group::Social, "privacy lookat look at who is looking at me head turn markers beacons", "aelo_lookat", "Command_People_Icon"},
    Tool{"aelo_photo_session", "Shared Photo Sessions", Group::Camera, "friends group photography camera follow countdown posing", "aelo_photo_session", "Command_Snapshot_Icon"},
    Tool{"aelo_weather", "Weather Studio", Group::Camera, "rain snow fog mist wet surfaces wind local photography", "aelo_weather", "Command_Environments_Icon"},
    Tool{"aurexa_pose", "Pose Studio", Group::Camera, "poser joints gizmo avatar", "aurexa_pose"},
    Tool{"aelo_pose_stand", "Pose Stand", Group::Camera, "firestorm t-pose fitting attachment animation"},
    Tool{"aelo_flycam", "Flycam", Group::Camera, "free camera controller keyboard wasd"},
    Tool{"aurexa_camera_motion", "Camera Motion", Group::Camera, "smooth orbit roll dolly"},
    Tool{"aelo_smart_camera", "Smart Camera", Group::Camera, "shoulder over the shoulder walls indoor ceiling preset walking sitting driving free look follow", "aelo_smart_camera", "Command_View_Icon"},
    Tool{"aelo_dollhouse", "Dollhouse", Group::Camera, "sims life sim view from above roof off click to walk run home isometric", "aelo_dollhouse", "Command_View_Icon"},
    Tool{"aelo_body_motion", "Aelo Motion", Group::Camera, "feet ground stairs slopes ik legs foot sliding planted walking avatar animation motion", "aelo_body_motion", "Command_Avatar_Icon"},
    Tool{"aurexa_environment", "Sky & Lighting", Group::Camera, "windlight eep water sky day cycle"},
    Tool{"aurexa_graphics", "Cinematic Graphics", Group::Camera, "shadows sharpness depth of field sliders"},
    Tool{"aurexa_experience", "Experience Studio", Group::Camera, "lut color lab lenses post processing", "aurexa_experience", "Icon_Color_Palette"},
    Tool{"aurexa_sparkles", "Sparkles", Group::Camera, "jewelry glints gems"},
    Tool{"snapshot_native", "Standard Snapshot", Group::Camera, "classic photo", "snapshot", "Command_Snapshot_Icon"},
    Tool{"aurexa_creator", "Creator Workspace", Group::Create, "layout workbench tools"},
    Tool{"aelo_creator_mode", "Creator Mode", Group::Create, "builder texturer clothing mode workspace Ctrl Alt E", nullptr, "Command_Build_Icon", nullptr, "RPCreatorMode.Toggle", "RPCreatorMode.Available"},
    Tool{"aelo_upload_model", "Upload Model", Group::Create, "normal single mesh upload dae", nullptr, "Inv_Mesh", "Upload Model", "File.UploadModel", "File.EnableUploadModel"},
    Tool{"aelo_upload_image", "Upload Image", Group::Create, "normal single image upload texture", nullptr, "Inv_Texture", "Upload Image", "File.UploadImage", "File.EnableUpload"},
    Tool{"aelo_upload_sound", "Upload Sound", Group::Create, "normal single audio upload wav", nullptr, "Inv_Sound", "Upload Sound", "File.UploadSound", "File.EnableUpload"},
    Tool{"aelo_upload_animation", "Upload Animation", Group::Create, "normal single animation upload bvh", nullptr, "Inv_Animation", "Upload Animation", "File.UploadAnim", "File.EnableUpload"},
    Tool{"aelo_upload_material", "Upload Material", Group::Create, "normal single material upload pbr gltf", nullptr, "Inv_Material", "Upload Material", "File.UploadMaterial", "File.EnableUploadMaterial"},
    Tool{"aelo_upload_multiple", "Upload Multiple Files", Group::Create, "normal native bulk upload folders textures sounds animations", nullptr, "Inv_Texture", "Bulk Upload", "File.UploadBulk"},
    Tool{"aelo_bulk_mesh", "Bulk Mesh Upload", Group::Create, "batch model dae gltf", "aelo_bulk_mesh", "Inv_Mesh"},
    Tool{"aurexa_live_preview", "Blender Live Preview", Group::Create, "stream mesh armature bones", "aurexa_live_preview", "Command_View_Icon"},
    Tool{"aurexa_shape_import", "Import Shape XML", Group::Create, "wearable shape import", "aurexa_shape_import", "Command_Appearance_Icon"},
    Tool{"aurexa_packer", "Product Packer", Group::Create, "box vendor inventory package"},
    Tool{"aurexa_decorate", "Decorator Mode", Group::Create, "decorate furniture projects placement grid top view align snap layout", "aelo_decorator", "Command_Build_Icon"},
    Tool{"build", "Build Tools", Group::Create, "edit studio objects attachments rez"},
    Tool{"aelo_surface_placement", "Smart Surface Placement", Group::Create, "align snap wall floor surface ghost preview furniture", "aelo_surface_placement", "Command_Build_Icon"},
    Tool{"aurexa_rp_inventory", "Wardrobe & Vault", Group::Roleplay, "smart tidy auto sort received items inbox tags", "aurexa_rp_inventory", "Command_Inventory_Icon"},
    Tool{"classic_inventory", "Inventory", Group::Roleplay, "folders received items", "aelo_inventory_flow", "Command_Inventory_Icon"},
    Tool{"rp_setup", "Roleplay Settings", Group::Roleplay, "rp needs setup food drink bed shower zones closet party", "aurexa_roleplay", "Command_Preferences_Icon"},
    Tool{"aurexa_roleplay", "Toggle Roleplay Mode", Group::Roleplay, "rp needs enable disable"},
    Tool{"aurexa_rp_hud", "Roleplay HUD", Group::Roleplay, "rp needs food status", "aurexa_rp_hud"},
    Tool{"appearance", "Outfits & Appearance", Group::Roleplay, "wear edit outfit clothes"},
    Tool{"aelo_outfit_catalog", "Outfit Catalog", Group::Roleplay, "outfits lookbook fashion spin favorites", "aelo_outfit_catalog", "Command_Appearance_Icon"},
    Tool{"chat", "Conversations", Group::Social, "friends groups chat messages"},
    Tool{"nearby_chat", "Nearby Chat", Group::Social, "local chat history transcript", "nearby_chat", "Command_Chat_Icon"},
    Tool{"aelo_friends_only", "Friends only", Group::Social, "hide everyone strangers avatars show render only my friends inworld in-world alone", nullptr, "Command_People_Icon", nullptr, "AeloFriendsOnly.Toggle"},
    Tool{"aelo_whos_nearby", "Who's Nearby", Group::Social, "nearby people around me who is here radar list volume mute", nullptr, "Command_People_Icon", nullptr, "AeloNearby.Show"},
    Tool{"aelo_block_list", "Block list", Group::Social, "blocked people objects groups muted mute list unblock unmute blocklist", nullptr, "Command_People_Icon", "Block List", "AeloBlocked.Show"},
    Tool{"people", "People & Groups", Group::Social, "friends groups notices"},
    Tool{"reporter", "Report Abuse", Group::Social, "report safety support"},
    Tool{"marketplace", "Second Life Marketplace", Group::Social, "shop buy marketplace"},
    Tool{"aelo_together", "Aelo Together", Group::Social, "party friends group invite follow leader hang out together", "aelo_together", "Command_People_Icon"},
    Tool{"aelo_watch_together", "Watch Together", Group::Social, "tv movie video youtube twitch", "aelo_watch_together", "Play_Off"},
    Tool{"rp_activity", "Edit Profile Activity", Group::Social, "activity card status discord allow list", "rp_activity", "Command_Profile_Icon"},
    Tool{"notification_well_window", "Notification History", Group::Social, "alerts notification center notices IM offers wallet", "notification_well_window", "Command_Chat_Icon"},
    Tool{"aelo_now_playing", "Spotify & Now Playing", Group::Social, "music playback spotify"},
    Tool{"aelo_volume_mixer", "Music, media & volume", Group::Social, "music radio stream dj parcel media volume mute sound"},
    Tool{"rp_creator_stores", "Creator Stores", Group::Social, "shop stores directory creators favorites following", "rp_creator_stores", "Command_Inventory_Icon"},
    Tool{"rp_store_editor", "Store Studio", Group::Create, "creator storefront builder branding design editor", "rp_store_editor", "Command_Build_Icon"},
    Tool{"aurexa_shop", "Decoration Shop", Group::Social, "creator stores themes badges nametag shop marketplace"},
    Tool{"aurexa_stickers", "Profile Stickers", Group::Social, "decorate profile stickers", "aurexa_stickers", "Command_Gestures_Icon"},
    Tool{"aelo_events", "Events", Group::Social, "schedule calendar reminders", "aurexa_tools", "Command_Places_Icon"},
    Tool{"voice_controls", "Voice Controls", Group::Social, "mic microphone mute voice", "chat_voice", "Command_Speak_Icon"},
    Tool{"aurexa_overhead", "Overhead Chat & Nametags", Group::Social, "speech bubbles name tags mic scale"},
};

inline constexpr const Tool* find(std::string_view id)
{
    for (const auto& tool : tools)
        if (id == tool.id) return &tool;
    return nullptr;
}

inline constexpr const Tool* findMenuItem(std::string_view name)
{
    for (const auto& tool : tools)
        if (tool.menuItem && name == tool.menuItem) return &tool;
    return nullptr;
}
}
