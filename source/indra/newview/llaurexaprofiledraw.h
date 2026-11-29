/** Small native profile primitives. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_PROFILE_DRAW_H
#define LL_AUREXA_PROFILE_DRAW_H
#include "llaurexacomponents.h"
#include "llaeloframepolicy.h"
#include "llrect.h"
#include "v4color.h"
#include <array>
#include <cmath>
namespace AurexaProfileDraw {
inline bool densityFits(const LLRect& box, S32 width, S32 height)
{
    const auto scale = LLUI::getScaleFactor();
    return width >= std::ceil(box.getWidth() * scale.mV[VX]) &&
        height >= std::ceil(box.getHeight() * scale.mV[VY]);
}

inline bool profileTrim(const LLRect& box, LLTexture* texture, const LLRectf& uv, F32 alpha)
{
    if (!texture || box.getWidth() < 4 || box.getHeight() < 4 || !gGL.getTexUnit(0)->bind(texture)) return false;

    // Custom uploads may have art across the center. Keep it clear for profile content.
    constexpr F32 sourceBand = .22f;
    // Reserve a real illustrated border, including the lower ornaments. The old
    // 9px lower strip and 28px side cap crushed every design into the same trim.
    const F32 horizontal = llmin(72.f, F32(box.getWidth()) * sourceBand);
    const F32 vertical = llmin(72.f, F32(box.getHeight()) * sourceBand);
    const std::array<F32, 4> x{F32(box.mLeft), box.mLeft + horizontal, box.mRight - horizontal, F32(box.mRight)};
    const std::array<F32, 4> y{F32(box.mBottom), box.mBottom + vertical,
                              box.mTop - vertical, F32(box.mTop)};
    const std::array<F32, 4> stops{0.f, sourceBand, 1.f - sourceBand, 1.f};
    gGL.color4f(1.f, 1.f, 1.f, alpha);
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex = [&](int col, int row) {
        gGL.texCoord2f(uv.mLeft + stops[col] * uv.getWidth(), uv.mBottom + stops[row] * uv.getHeight());
        gGL.vertex2f(x[col], y[row]);
    };
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col)
        {
            if (row == 1 && col == 1) continue;
            vertex(col, row); vertex(col + 1, row); vertex(col + 1, row + 1);
            vertex(col, row); vertex(col + 1, row + 1); vertex(col, row + 1);
        }
    gGL.end();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    return true;
}

enum class FrameLayout { Standard, Compact, Vertical };

inline bool frame(const LLRect& box, LLTexture* texture, const LLRectf& uv,
                  int width, int height, AeloFramePolicy::Frame style, F32 alpha,
                  bool topCap = true, bool bottomCap = true, bool profileBorder = false,
                  FrameLayout layout = FrameLayout::Standard)
{
    if (!texture || box.isEmpty() || !style.fitsSource(width, height)) return false;
    const bool vertical = layout == FrameLayout::Vertical;
    const int aspect = vertical ? 100 * box.getHeight() / box.getWidth() : 100 * box.getWidth() / box.getHeight();
    if (aspect < style.minAspect || aspect > style.maxAspect) return false;
    if (vertical)
    {
        const auto margins = style.margins;
        style.margins = {margins[1], margins[2], margins[3], margins[0]};
        const int sourceWidth = width;
        width = height;
        height = sourceWidth;
    }
    const auto scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    if (sx <= 0.f || sy <= 0.f ||
        (layout == FrameLayout::Standard && llmax(sx, sy) > F32(style.tier) + .01f)) return false;
    const auto origin = gGL.getUITranslation();
    const auto coord = [](int n, F32 offset, F32 factor) { return ll_round((n + offset) * factor); };
    const int left = coord(box.mLeft, origin.mV[VX], sx), right = coord(box.mRight, origin.mV[VX], sx);
    const int bottom = coord(box.mBottom, origin.mV[VY], sy), top = coord(box.mTop, origin.mV[VY], sy);
    AeloFramePolicy::Axis x, y;
    const F32 compactScale = llmin(llmin(sx, sy) * .5f, vertical ?
        F32(right - left) / F32(width) : F32(top - bottom) / F32(height));
    const auto slice = [profileBorder, layout, &style, compactScale](int first, int last, int size, int a, int b,
                                                F32 scale, AeloFramePolicy::Axis& axis)
    {
        if (!profileBorder && layout == FrameLayout::Standard)
            return AeloFramePolicy::sliceAxis(last - first, first, last, size, a, b, axis);
        const F32 ratio = layout == FrameLayout::Standard ? scale / style.tier :
            llmin(compactScale, F32(last - first - 2) / F32(a + b));
        const F32 cap = profileBorder ? llmin(72.f*scale,F32(last-first)*.4f) : F32(last-first);
        const int leading = llmax(1, ll_round(llmin(F32(a)*ratio,cap)));
        const int trailing = llmax(1, ll_round(llmin(F32(b)*ratio,cap)));
        if (leading + trailing >= last - first) return false;
        axis = {{0, a, size - b, size}, {first, first + leading, last - trailing, last}};
        return true;
    };
    if (!slice(left, right, width, style.margins[0], style.margins[2], sx, x) ||
        !slice(bottom, top, height, style.margins[3], style.margins[1], sy, y)) return false;
    if (!bottomCap) y.destination[1] = y.destination[0];
    if (!topCap) y.destination[2] = y.destination[3];
    if (!gGL.getTexUnit(0)->bind(texture)) return false;
    gGL.color4f(1.f, 1.f, 1.f, alpha);
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex = [&](int ix, int iy)
    {
        const F32 s = F32(x.source[ix]) / F32(width), t = F32(y.source[iy]) / F32(height);
        gGL.texCoord2f(uv.mLeft + (vertical ? t : s) * uv.getWidth(),
                       uv.mBottom + (vertical ? 1.f - s : t) * uv.getHeight());
        gGL.vertex2f(F32(x.destination[ix]) / sx - origin.mV[VX],
                     F32(y.destination[iy]) / sy - origin.mV[VY]);
    };
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col)
        {
            if (profileBorder && row == 1 && col == 1) continue;
            if ((!bottomCap && row == 0) || (!topCap && row == 2)) continue;
            vertex(col, row); vertex(col + 1, row); vertex(col + 1, row + 1);
            vertex(col, row); vertex(col + 1, row + 1); vertex(col, row + 1);
        }
    gGL.end();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    return true;
}

inline LLRectf cover(S32 image_width,S32 image_height,S32 width,S32 height)
{
    if (image_width<=0 || image_height<=0 || width<=0 || height<=0) return LLRectf(0.f,1.f,1.f,0.f);
    const F32 ratio=(F32(width)/F32(height))/(F32(image_width)/F32(image_height));
    return ratio<1.f ? LLRectf((1.f-ratio)*.5f,1.f,(1.f+ratio)*.5f,0.f) :
        LLRectf(0.f,(1.f+1.f/ratio)*.5f,1.f,(1.f-1.f/ratio)*.5f);
}
// Map a cover crop into the actual UIImage region, excluding texture padding.
inline LLRectf clippedCover(const LLRectf& clip,S32 image_width,S32 image_height,S32 width,S32 height)
{
    const auto crop=cover(image_width,image_height,width,height);
    return LLRectf(clip.mLeft+crop.mLeft*clip.getWidth(),
                   clip.mBottom+crop.mTop*clip.getHeight(),
                   clip.mLeft+crop.mRight*clip.getWidth(),
                   clip.mBottom+crop.mBottom*clip.getHeight());
}
}
#endif
