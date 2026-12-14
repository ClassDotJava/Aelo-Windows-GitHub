/** What each inventory thing is: a picture, a colour and a plain word.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * Every kind has its own shape on its own colour, and the colour goes by
 * family: clothes pink, the body peach, things blue, places red, and so on.
 * Plain C++, so it can be drawn and tested without the viewer. */
#pragma once
#include "llaelotileicons.h"
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace AeloItemIcons
{
enum class Picture
{
    Folder, FolderOpen,
    Shirt, Jacket, Undershirt, Trousers, Underpants, Skirt, Shoes, Socks, Gloves, Alpha, Tattoo, Universal, Physics,
    Shape, Skin, Hair, Eyes,
    Object, Mesh, Landmark, Notecard, Script, Texture, Photo, Sound, Animation, Gesture, CallingCard, Sky, Water, DayCycle, Material, Broken,
    Group, Person, Web, Tool, Setting, // the rest of what the search box finds
    Count
};
struct Face { const char* word; std::uint32_t tile; };
inline constexpr std::array<Face, std::size_t(Picture::Count)> faces{{
    {"Folder", 0xF2B33D}, {"Folder", 0xF2B33D},
    {"Shirt", 0xD9468C}, {"Jacket", 0xD9468C}, {"Undershirt", 0xD9468C}, {"Trousers", 0xD9468C}, {"Underpants", 0xD9468C}, {"Skirt", 0xD9468C},
    {"Shoes", 0xD9468C}, {"Socks", 0xD9468C}, {"Gloves", 0xD9468C}, {"Alpha mask", 0x7A6A86}, {"Tattoo", 0xA8407E}, {"Universal", 0xA8407E}, {"Physics", 0xA8407E},
    {"Shape", 0xC2683A}, {"Skin", 0xC2683A}, {"Hair", 0xC2683A}, {"Eyes", 0xC2683A},
    {"Object", 0x2F6FDE}, {"Mesh", 0x2F6FDE}, {"Landmark", 0xD93A3A}, {"Notecard", 0x4F6B8C}, {"Script", 0x2C7F57}, {"Texture", 0x7B4FD6}, {"Photo", 0x9A45C4},
    {"Sound", 0x0E8A93}, {"Animation", 0xCF5A12}, {"Gesture", 0xB97406}, {"Calling card", 0x1F8FB0}, {"Sky", 0x2B86D1}, {"Water", 0x1777B8}, {"Day cycle", 0x46539E},
    {"Material", 0x5A6472}, {"Broken link", 0x8A5560},
    {"Group", 0x2E8468}, {"Person", 0x1F8FB0}, {"Web page", 0x2F6FDE}, {"Tool", 0x6B57C9}, {"Setting", 0x5A6472},
}};

// From the viewer's own names for a thing: its asset type, what kind of
// wearable or setting it is (-1 when it is neither), and whether it is a photo.
inline constexpr Picture pictureOf(std::string_view type, int part, bool photo)
{
    constexpr Picture worn[] = {Picture::Shape, Picture::Skin, Picture::Hair, Picture::Eyes, Picture::Shirt, Picture::Trousers, Picture::Shoes,
        Picture::Socks, Picture::Jacket, Picture::Gloves, Picture::Undershirt, Picture::Underpants, Picture::Skirt, Picture::Alpha, Picture::Tattoo,
        Picture::Physics, Picture::Universal};
    if (type == "clothing" || type == "bodypart")
        return part >= 0 && part < int(std::size(worn)) ? worn[part] : type == "clothing" ? Picture::Shirt : Picture::Shape;
    if (type == "settings") return part == 1 ? Picture::Water : part == 2 ? Picture::DayCycle : Picture::Sky;
    if (type == "texture" || type == "snapshot") return photo || type == "snapshot" ? Picture::Photo : Picture::Texture;
    if (type == "landmark") return Picture::Landmark;
    if (type == "notecard") return Picture::Notecard;
    if (type == "lsltext" || type == "lslbyte" || type == "script") return Picture::Script;
    if (type == "sound") return Picture::Sound;
    if (type == "animatn" || type == "animation") return Picture::Animation;
    if (type == "gesture") return Picture::Gesture;
    if (type == "callcard") return Picture::CallingCard;
    if (type == "material") return Picture::Material;
    if (type == "mesh") return Picture::Mesh;
    if (type == "link" || type == "link_f") return Picture::Broken;
    if (type == "category") return Picture::Folder;
    return Picture::Object;
}

using Shape = AeloTileIcons::Kind;
using AeloTileIcons::Tone;
struct Layer { Picture picture; Shape kind; float width; const char* path; };
inline constexpr Layer layers[] = {
#include "llaeloitemicons.inc"
};

// Triangles for a size, in its own units with y down. Kept after the first time.
inline const std::vector<AeloTileIcons::Corner>& picture(Picture what, float size, float feather)
{
    struct Kept { float size = 0.f, feather = 0.f; std::vector<AeloTileIcons::Corner> corners; };
    static std::array<std::array<Kept, 3>, std::size_t(Picture::Count)> all;
    static std::array<std::size_t, std::size_t(Picture::Count)> next{};
    const auto index = std::size_t(what) < all.size() ? std::size_t(what) : 0;
    for (const auto& one : all[index]) if (one.size == size && one.feather == feather) return one.corners;
    auto& one = all[index][next[index]++ % 3];
    one = {size, feather, {}};
    const float scale = size / 24.f;
    for (const auto& layer : layers)
    {
        if (layer.picture != what) continue;
        const auto tone = layer.kind == Shape::Solid || layer.kind == Shape::SolidLine ? Tone::Solid :
            layer.kind == Shape::Soft || layer.kind == Shape::SoftLine ? Tone::Soft : Tone::Cut;
        const auto shape = AeloIconGeometry::parse(layer.path);
        if (layer.width > 0.f)
            AeloIconGeometry::mesh(shape, scale, std::max(1.f, layer.width * scale), feather, [&](auto a, auto b, auto c)
                { for (const auto& corner : {a, b, c}) one.corners.push_back({corner.point, corner.alpha, tone}); });
        else for (const auto& contour : shape)
        {
            auto points = contour.points;
            for (auto& point : points) point = point * scale;
            AeloTileIcons::fill(points, feather, [&](AeloIconGeometry::Point a, float x, AeloIconGeometry::Point b, float y, AeloIconGeometry::Point c, float z)
                { one.corners.push_back({a, x, tone}); one.corners.push_back({b, y, tone}); one.corners.push_back({c, z, tone}); });
        }
    }
    return one.corners;
}
}
