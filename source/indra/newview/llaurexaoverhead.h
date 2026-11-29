/** Shared screen-space geometry for avatar badges and speech bubbles.
 * SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_OVERHEAD_H
#define LL_AUREXA_OVERHEAD_H
#include <algorithm>
#include <array>
namespace AurexaChat
{
// Keep camera zoom from turning outlined labels into dark silhouettes.
// Visibility cutoffs remain unchanged; time-based fading is applied separately.
inline float angularOpacity(float apparent_angle, bool stable)
{
    if (apparent_angle<=2.f) return 0.f;
    return stable ? 1.f : std::clamp((apparent_angle-2.f)/3.f,0.f,1.f);
}
// A short screen-space arrival, with full text visible from the first frame.
inline float arrivalOffset(float seconds, bool reduced)
{
    if (reduced) return 0.f;
    const float remaining=1.f-std::clamp(seconds/.32f,0.f,1.f);
    return 10.f*remaining*remaining*remaining;
}
inline float arrivalAlpha(float seconds){return std::clamp(seconds/.16f,0.f,1.f);}
struct OverheadLayout
{
    float name_width=0, name_height=0;
    float speech_width=0, speech_height=0, speech_bottom=0;
    float width=0, height=0;
};
// One compact portrait/text layout for both sizing and billboard drawing.
inline constexpr int namePortraitPixels=32, namePortraitBorder=3, namePortraitGap=8;
inline constexpr int namePortraitAdvance=namePortraitPixels+2*namePortraitBorder+namePortraitGap;
struct NameTagContent
{
    float left,bottom,right,top,text_center,portrait_left,portrait_bottom;
};
inline NameTagContent nameTagContent(float left,float bottom,float width,float height,
                                    const std::array<int,4>& padding,bool portrait)
{
    NameTagContent r{};
    r.left=left+padding[0];r.right=left+width-padding[2];
    r.bottom=bottom+padding[3];r.top=bottom+height-padding[1];
    r.text_center=(r.left+r.right+(portrait?float(namePortraitAdvance):0.f))*.5f;
    r.portrait_left=r.left+namePortraitBorder;
    r.portrait_bottom=(r.bottom+r.top-float(namePortraitPixels))*.5f;
    return r;
}
inline OverheadLayout overheadLayout(float name_width, float name_height,
                                    float speech_width, float speech_height, float gap,
                                    const std::array<int,4>& padding={12,8,12,8})
{
    OverheadLayout r;
    if (name_height>0)
    {
        r.name_width=std::max(80.f,name_width+padding[0]+padding[2]);
        r.name_height=name_height+padding[1]+padding[3];
    }
    if (speech_height>0)
    {
        r.speech_width=std::max(116.f,speech_width+28.f);
        r.speech_height=speech_height+24.f;
        // Seven pixels of pointer, then clear air before the badge.
        r.speech_bottom=r.name_height+(name_height>0 ? std::clamp(gap,12.f,36.f) : 8.f);
    }
    r.width=std::max(r.name_width,r.speech_width);
    r.height=std::max(r.name_height,r.speech_bottom+r.speech_height);
    return r;
}
}
#endif
