/** Draws the picture of an inventory thing, in the inventory and in the search box. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloitemicons.h"
#include "llaurexaprofiledraw.h"
#include "llrender.h"
#include "llui.h"
#include "llviewerinventory.h"

namespace AeloItemDraw
{
inline AeloItemIcons::Picture pictureOf(const LLViewerInventoryItem* item)
{
    const auto type = item->getType();
    const char* name = LLAssetType::lookup(type);
    const S32 part = type == LLAssetType::AT_SETTINGS ? S32(item->getSettingsType()) :
        type == LLAssetType::AT_CLOTHING || type == LLAssetType::AT_BODYPART ? S32(item->getWearableType()) : -1;
    return AeloItemIcons::pictureOf(name ? name : "", part, item->getInventoryType() == LLInventoryType::IT_SNAPSHOT);
}

// White on the colour of its kind. A folder is its own shape, without a tile.
inline void draw(AeloItemIcons::Picture what, const LLRect& box, const LLColor4& behind, F32 alpha)
{
    using Picture = AeloItemIcons::Picture;
    const U32 tile = AeloItemIcons::faces[size_t(what)].tile;
    const LLColor4 colour(F32(tile >> 16 & 255) / 255.f, F32(tile >> 8 & 255) / 255.f, F32(tile & 255) / 255.f, alpha);
    const bool folder = what == Picture::Folder || what == Picture::FolderOpen;
    if (!folder) AurexaProfileDraw::rounded(box, F32(box.getHeight()) * .27f, colour, colour);
    const std::array<LLColor4, 3> tones = folder ?
        std::array<LLColor4, 3>{colour, LLColor4(colour.mV[0] * .80f, colour.mV[1] * .70f, colour.mV[2] * .55f, alpha), behind % alpha} :
        std::array<LLColor4, 3>{LLColor4::white % alpha, AurexaProfileDraw::mix(colour, LLColor4::white, .62f) % alpha, colour};
    const F32 size = F32(llmin(box.getWidth(), box.getHeight())) * (folder ? 1.f : .74f);
    const F32 left = F32(box.mLeft + box.mRight) * .5f - size * .5f, top = F32(box.mBottom + box.mTop) * .5f + size * .5f;
    const auto scale = LLUI::getScaleFactor();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (const auto& corner : AeloItemIcons::picture(what, size, .75f / llmax(.5f, llmin(scale.mV[VX], scale.mV[VY]))))
    {
        const auto& tone = tones[size_t(corner.tone)];
        gGL.color4f(tone.mV[0], tone.mV[1], tone.mV[2], tone.mV[3] * corner.alpha);
        gGL.vertex2f(left + corner.point.x, top - corner.point.y);
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}
}
