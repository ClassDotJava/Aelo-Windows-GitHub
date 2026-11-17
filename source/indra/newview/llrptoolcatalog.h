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
    Tool{"aurexa_home", "Aelo Home", Group::Everyday, "dashboard shortcuts"},
    Tool{"aurexa_theme", "Themes & Appearance", Group::Everyday, "aelo studio skins dark light premium"},
    Tool{"aurexa_ao_settings", "Animation Overrider (AO)", Group::Everyday, "typing firestorm import movement"},
    Tool{"aurexa_login_background", "Login Background", Group::Everyday, "startup backdrop"},
    Tool{"aurexa_sounds", "Interface Sounds", Group::Everyday, "click audio feedback"},
    Tool{"aurexa_dock", "Dock & Layout", Group::Everyday, "orbit classic scale compass size"},
    Tool{"aurexa_help", "Viewer Help", Group::Everyday, "onboarding tour basics"},
    Tool{"aurexa_onboarding", "Welcome Tour", Group::Everyday, "onboarding setup tutorial", "aurexa_onboarding", "Command_Destinations_Icon"},
    Tool{"aelo_switch_accounts", "Switch Accounts", Group::Everyday, "saved logins switch avatar account", "aelo_switch_accounts", "Command_Profile_Icon"},
    Tool{"aurexa_avatar_tools", "Avatar & Shoe Contact", Group::Everyday, "rigged shoes ground snap ankle joints", "aurexa_avatar_tools", "Command_Move_Icon"},
    Tool{"preferences", "Preferences", Group::Everyday, "settings accessibility reduced motion"},
    Tool{"aurexa_rlv", "RLV Controls", Group::Everyday, "script restrictions safeword release"},
    Tool{"aelo_go_to", "Go to", Group::Everyday, "teleport history slurl bookmark landmark", "aelo_go_to", "Command_Places_Icon"},
    Tool{"aelo_land_estate", "Land & Estate", Group::Everyday, "parcel buy land rent pass region", "aelo_land_estate", "Command_Places_Icon"},
    Tool{"places", "Places & Landmarks", Group::Everyday, "bookmarks teleport history landmarks"},
    Tool{"destinations", "Destinations Guide", Group::Everyday, "discover explore locations"},
    Tool{"minimap", "Mini-map", Group::Everyday, "nearby map navigation"},
    Tool{"profile", "My Profile", Group::Everyday, "account profile portrait"},
    Tool{"snapshot", "Snapshot Studio", Group::Camera, "photo mode transparent png export scenes grid"},
    Tool{"aurexa_pose", "Pose Studio", Group::Camera, "poser joints gizmo avatar", "aurexa_pose"},
    Tool{"aelo_pose_stand", "Pose Stand", Group::Camera, "firestorm t-pose fitting attachment animation"},
    Tool{"aelo_flycam", "Flycam", Group::Camera, "free camera controller keyboard wasd"},
    Tool{"aurexa_camera_motion", "Camera Motion", Group::Camera, "smooth orbit roll dolly"},
    Tool{"aurexa_environment", "Sky & Lighting", Group::Camera, "windlight eep water sky day cycle"},
    Tool{"aurexa_graphics", "Cinematic Graphics", Group::Camera, "shadows sharpness depth of field sliders"},
    Tool{"aurexa_experience", "Experience Studio", Group::Camera, "lut color lab lenses post processing", "aurexa_experience", "Icon_Color_Palette"},
    Tool{"aurexa_sparkles", "Sparkles", Group::Camera, "jewelry glints gems"},
    Tool{"snapshot_native", "Standard Snapshot", Group::Camera, "classic photo", "snapshot", "Command_Snapshot_Icon"},
    Tool{"aurexa_creator", "Creator Workspace", Group::Create, "layout workbench tools"},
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
    Tool{"aurexa_decorate", "Build & Decorate", Group::Create, "placement grid align snap", "aurexa_decorate", "Command_Build_Icon"},
    Tool{"build", "Build Tools", Group::Create, "edit studio objects attachments rez"},
    Tool{"aurexa_rp_inventory", "Wardrobe & Vault", Group::Roleplay, "smart tidy auto sort received items inbox tags", "aurexa_rp_inventory", "Command_Inventory_Icon"},
    Tool{"classic_inventory", "Classic Inventory", Group::Roleplay, "folders received items", "aurexa_inventory", "Command_Inventory_Icon"},
    Tool{"rp_setup", "Roleplay Settings", Group::Roleplay, "rp needs setup food drink bed shower zones closet party", "aurexa_roleplay", "Command_Preferences_Icon"},
    Tool{"aurexa_roleplay", "Toggle Roleplay Mode", Group::Roleplay, "rp needs enable disable"},
    Tool{"aurexa_rp_hud", "Roleplay HUD", Group::Roleplay, "rp needs food status", "aurexa_rp_hud"},
    Tool{"appearance", "Outfits & Appearance", Group::Roleplay, "wear edit outfit clothes"},
    Tool{"chat", "Conversations", Group::Social, "friends groups chat messages"},
    Tool{"nearby_chat", "Nearby Chat", Group::Social, "local chat history transcript", "nearby_chat", "Command_Chat_Icon"},
    Tool{"people", "People & Groups", Group::Social, "friends groups notices block mute list"},
    Tool{"reporter", "Report Abuse", Group::Social, "report safety support"},
    Tool{"marketplace", "Second Life Marketplace", Group::Social, "shop buy marketplace"},
    Tool{"aelo_watch_together", "Watch Together", Group::Social, "tv movie video youtube twitch", "aelo_watch_together", "Play_Off"},
    Tool{"rp_activity", "Edit Profile Activity", Group::Social, "activity card status discord allow list", "rp_activity", "Command_Profile_Icon"},
    Tool{"notification_well_window", "Notification History", Group::Social, "alerts notification center notices IM offers wallet", "notification_well_window", "Command_Chat_Icon"},
    Tool{"aelo_now_playing", "Spotify & Now Playing", Group::Social, "music playback spotify"},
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
