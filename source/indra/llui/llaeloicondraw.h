/** Native adapter for the shared layout icon mesh. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloicongeometry.h"
#include "llaelopixelblushdraw.h"
#include "llaeloeditoriallayout.h"
#include "llaeloeditorialicons.h"
#include "llaelocraftedlayout.h"
#include "llaelopremiumreference.h"
#include "llrender.h"
#include "llui.h"
#include "v4color.h"

namespace AeloIconDraw
{
inline void draw(AeloIcons::Icon icon, const LLRect& bounds, const LLColor4& ink, bool contrast = false, bool animate = true)
{
    const float size = static_cast<float>(std::min(bounds.getWidth(), bounds.getHeight()));
    if (size < 4.f || icon == AeloIcons::Icon::None || ink.mV[3] <= 0.f) return;
    if (AeloPixelBlush::active) { AeloPixelBlush::drawIcon(icon,bounds,ink,contrast,animate); return; }
    const float left = .5f * static_cast<float>(bounds.mLeft + bounds.mRight) - size * .5f;
    const float top = .5f * static_cast<float>(bounds.mTop + bounds.mBottom) + size * .5f;
    if(AeloReference::active&&AeloReference::paintIcon&&AeloReference::paintIcon(icon,left,top-size,size,size,ink.mV[0],ink.mV[1],ink.mV[2],ink.mV[3],animate))return;
    const auto dpi = LLUI::getScaleFactor();
    const float feather = .75f / std::max(.5f, std::min(dpi.mV[0], dpi.mV[1]));
    if(AeloEditorial::active||AeloCrafted::enabled())
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.begin(LLRender::TRIANGLES);
        const bool painted=AeloEditorialIcons::paint(icon,size,feather,[&](auto a,auto b,auto c,bool paper){
            for(const auto& v:{a,b,c}){gGL.color4f(paper?.95f:ink.mV[0],paper?.90f:ink.mV[1],paper?.80f:ink.mV[2],ink.mV[3]*v.alpha);
                gGL.vertex2f(left+v.point.x,top-v.point.y);}});
        gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);if(painted)return;
    }
    // Editorial tools use a heavier charcoal cut, like ink on a paper mount.
    const auto& vertices = AeloIconGeometry::paintMesh(icon, size,
        AeloIcons::stroke(size, contrast) * (AeloEditorial::active ? 1.45f : 1.f), feather);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex = [&](const AeloIconGeometry::Vertex& v) {
        gGL.color4f(ink.mV[0], ink.mV[1], ink.mV[2], ink.mV[3] * v.alpha);
        gGL.vertex2f(left + v.point.x, top - v.point.y);
    };
    for (const auto& point : vertices) vertex(point);
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}
}
