/** Premium artwork fitted to the native redesign. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include "llaelopremiumreference.h"

namespace AeloPremiumLayout
{
// Same rounded rectangle and hit box as the ordinary redesign controls.
inline float radius(int width, int height)
{
    return std::min(height > 48 ? 10.f : 8.f, float(std::min(width, height)) * .5f);
}
struct Slices
{
    std::array<float, 4> x, y, u, v;
};
inline Slices frame(int width, int height, const std::array<float, 4>& content,
                    float sourceAspect, bool window = false)
{
    const float cap = std::min(window ? 14.f : radius(width, height),
                               float(std::min(width, height)) * .45f);
    const float uSpan = content[2] - content[0], vSpan = content[3] - content[1];
    const float aspect = std::max(.01f, sourceAspect * uSpan / std::max(.001f, vSpan));
    // Corners are cut from the measured visible art, not its padded square cell.
    // Wide button drawings reserve a quarter of their HEIGHT for a round cap.
    const float sv = window ? .20f : .25f;
    const float su = std::min(.32f, sv / aspect);
    return {{0.f, cap, float(width) - cap, float(width)},
            {0.f, cap, float(height) - cap, float(height)},
            {content[0], content[0] + uSpan * su, content[2] - uSpan * su, content[2]},
            {content[1], content[1] + vSpan * sv, content[3] - vSpan * sv, content[3]}};
}
inline bool icon(int width, int height)
{
    return width <= height * 16 / 10 && height <= width * 16 / 10;
}
struct Strip
{
    float cap = 0.f, sourceCap = 0.f, repeat = 0.f;
};
inline Strip strip(int width, int height, float sourceAspect)
{
    const float cap = std::min(float(height) * 1.25f, float(width) * .28f);
    const float sourceCap = std::min(.28f, 1.25f / std::max(1.f, sourceAspect));
    return {cap, sourceCap, std::max(1.f, float(height) * sourceAspect * (1.f - 2.f * sourceCap))};
}
// All artwork stays outside this label-safe rectangle. Even a 24px control
// keeps its native text space; ornate legacy cap padding is never imposed.
inline std::array<int, 4> content(int width, int height)
{
    const int x = std::min(8, std::max(0, (width - 4) / 2));
    const int y = std::min(4, std::max(0, (height - 4) / 2));
    return {x, y, width - x, height - y};
}
struct DockSpec { std::string_view id; float ratio, joinBottom=.25f, joinTop=.75f; };
inline constexpr std::array dockSpecs{
    DockSpec{"pixel_blush",2.9f,.20f,.80f},
    DockSpec{"mecha_pulse",1.13824885f,0.25878594f,0.61821086f},
    DockSpec{"crimson_court",1.27272727f,0.30351438f,0.64856230f},
    DockSpec{"deep_current",1.46327684f,0.29712460f,0.61661342f},
    DockSpec{"velvet_hour",1.78343949f,0.26198083f,0.60063898f},
    DockSpec{"glasshouse",1.25380711f,0.21725240f,0.26517572f},
    DockSpec{"gothic_eclipse",1.41711230f,0.29712460f,0.61022364f},
    DockSpec{"lofi_afterhours",1.33170732f,0.17571885f,0.73801917f},
    DockSpec{"sakura_daydream",1.38219895f,0.30670927f,0.62460064f},
    DockSpec{"velvet_senpai",1.51445087f,0.34504792f,0.64057508f},
    DockSpec{"static_hearts",1.39548023f,0.22044728f,0.61980831f},
    DockSpec{"seaside_reverie",1.69536424f,0.30031949f,0.56869010f},
    DockSpec{"cozy_breeze",1.14096916f,0.30191693f,0.72683706f},
    DockSpec{"dreem",1.23981900f,0.25239617f,0.56230032f},
    DockSpec{"moonveil",1.69798658f,0.36421725f,0.65495208f},
    DockSpec{"contact_sheet",1.38423645f,0.22364217f,0.67092652f},
    DockSpec{"arcade_cabinet",1.54802260f,0.28434505f,0.65654952f},
    DockSpec{"paper_district",1.56521739f,0.26198083f,0.61661342f},
    DockSpec{"sample_room",1.39195980f,0.25559105f,0.70287540f},
    DockSpec{"night_service",1.44670051f,0.19169329f,0.66134185f},
    DockSpec{"kitty_hotline",1.20675105f,0.12779553f,0.56230032f},
    DockSpec{"chromaforge",1.32984293f,0.31629393f,0.53354633f},
    DockSpec{"lumen_grove",1.43386243f,0.28434505f,0.64856230f},
    DockSpec{"sunstone_relay",1.37837838f,0.27476038f,0.57188498f},
    DockSpec{"ink_mischief",.43674f,.035f,.965f},
    DockSpec{"koi_garden",1.18589744f,.15731293f,.88605442f},
};
inline float dockEndRatio(std::string_view id)
{
    for(const auto& spec:dockSpecs)if(spec.id==id)return spec.ratio;
    return 1.f;
}
inline int dockPadding(int height,std::string_view id)
{
    if(const auto* p=AeloReference::find(id))return AeloReference::dockPadding(*p,height);
    if(id=="pixel_blush")return std::max(12,int(std::ceil(float(height)*2.04f))+4);
    if(id=="contact_sheet")return std::max(12,int(std::ceil(float(height)*.86f)));
    if(id=="sample_room")return std::max(12,int(std::ceil(float(height)*1.18f)));
    if(id=="night_service")return std::max(12,int(std::ceil(float(height)*.73f)));
    // The inner connector is usable background for the first/last key.
    return std::clamp(int(std::ceil(float(height)*dockEndRatio(id)*.62f))+4,12,120);
}
inline std::array<float,2> dockJoin(std::string_view id)
{
    for(const auto& spec:dockSpecs)if(spec.id==id)return {spec.joinBottom,spec.joinTop};
    return {.25f,.75f};
}
struct TopBarSpec { std::string_view id; std::array<float,4> source; std::array<float,2> body; };
inline constexpr std::array topBarSpecs{
    TopBarSpec{"pixel_blush",{0.f,0.f,1.f,1.f},{.22f,.72f}},
    TopBarSpec{"mecha_pulse",{0.00318471f,0.34824281f,0.94904459f,0.55271565f},{0.35143770f,0.54952077f}},
    TopBarSpec{"crimson_court",{0.02547771f,0.40894569f,0.97770701f,0.59744409f},{0.41533546f,0.59424920f}},
    TopBarSpec{"deep_current",{0.00318471f,0.38338658f,0.94585987f,0.62939297f},{0.39616613f,0.61341853f}},
    TopBarSpec{"velvet_hour",{0.04458599f,0.40575080f,0.96496815f,0.59744409f},{0.40894569f,0.59424920f}},
    TopBarSpec{"glasshouse",{0.02866242f,0.42811502f,0.97770701f,0.61341853f},{0.43130990f,0.59744409f}},
    TopBarSpec{"gothic_eclipse",{0.02866242f,0.39297125f,0.98089172f,0.58785942f},{0.41214058f,0.56549521f}},
    TopBarSpec{"lofi_afterhours",{0.02547771f,0.39936102f,0.96815287f,0.58146965f},{0.40255591f,0.57827476f}},
    TopBarSpec{"sakura_daydream",{0.03503185f,0.42172524f,0.97133758f,0.59744409f},{0.42492013f,0.59424920f}},
    TopBarSpec{"velvet_senpai",{0.02866242f,0.41214058f,0.97452229f,0.59105431f},{0.42172524f,0.58146965f}},
    TopBarSpec{"static_hearts",{0.02547771f,0.40894569f,0.96178344f,0.56869010f},{0.41214058f,0.56549521f}},
    TopBarSpec{"seaside_reverie",{0.01592357f,0.39297125f,0.98089172f,0.58785942f},{0.39936102f,0.57507987f}},
    TopBarSpec{"cozy_breeze",{0.03184713f,0.42172524f,0.98089172f,0.61980831f},{0.42811502f,0.60383387f}},
    TopBarSpec{"dreem",{0.02866242f,0.38338658f,0.98089172f,0.56230032f},{0.39297125f,0.55591054f}},
    TopBarSpec{"moonveil",{0.03821656f,0.41214058f,0.95859873f,0.60383387f},{0.41533546f,0.60063898f}},
    TopBarSpec{"contact_sheet",{0.01910828f,0.39936102f,0.97133758f,0.56230032f},{0.40255591f,0.55910543f}},
    TopBarSpec{"arcade_cabinet",{0.02229299f,0.40894569f,0.96178344f,0.61661342f},{0.41214058f,0.61341853f}},
    TopBarSpec{"paper_district",{0.02229299f,0.42172524f,0.97770701f,0.60063898f},{0.42811502f,0.59424920f}},
    TopBarSpec{"sample_room",{0.00955414f,0.39616613f,0.96496815f,0.60063898f},{0.39936102f,0.59744409f}},
    TopBarSpec{"night_service",{0.02866242f,0.41214058f,0.96178344f,0.61022364f},{0.41533546f,0.60702875f}},
    TopBarSpec{"kitty_hotline",{0.02547771f,0.35463259f,0.97770701f,0.62619808f},{0.36102236f,0.55910543f}},
    TopBarSpec{"chromaforge",{0.03821656f,0.42492013f,0.96178344f,0.61661342f},{0.43769968f,0.60063898f}},
    TopBarSpec{"lumen_grove",{0.02866242f,0.41853035f,0.97452229f,0.60383387f},{0.42172524f,0.59744409f}},
    TopBarSpec{"sunstone_relay",{0.01910828f,0.41214058f,0.96178344f,0.58466454f},{0.42172524f,0.58146965f}},
    TopBarSpec{"ink_mischief",{.04232f,.00833f,.95768f,.35000f},{.05417f,.31042f}},
    TopBarSpec{"koi_garden",{0.f,0.f,1.f,.53125f},{.025f,.51f}},
};
inline std::array<float,2> topBarBand(std::string_view id)
{
    for(const auto& spec:topBarSpecs)if(spec.id==id)return {spec.source[1],spec.source[3]};
    return {0.f,1.f};
}
inline const TopBarSpec& topBarSpec(std::string_view id)
{
    for(const auto& spec:topBarSpecs)if(spec.id==id)return spec;
    return topBarSpecs[0];
}
struct HeaderGeometry { int bottom,top,faceBottom,faceTop,margin; };
inline HeaderGeometry headerGeometry(std::string_view id,int height)
{
    if(AeloReference::find(id))return {-12,height+14,0,height,AeloReference::headerMargin};
    if(id=="pixel_blush")return {-18,height+14,4,height-4,40};
    if(id=="contact_sheet")return {-15,height+21,4,height-4,34};
    if(id=="sample_room")return {-9,height+14,0,height,32};
    if(id=="night_service")return {-12,height+26,0,height,40};
    const auto& spec=topBarSpec(id);
    const float span=std::max(.001f,spec.source[3]-spec.source[1]);
    const float centre=(spec.body[0]+spec.body[1])*.5f;
    float scale=float(height+12)/span;
    int bottom=int(std::lround(float(height)*.5f-(centre-spec.source[1])*scale));
    // Art with ornaments standing above the bar (Kitty Hotline's ears and bow)
    // spends its height on them, leaving the painted body shorter than the bar.
    // Size such art by its body, so the rim still wraps the bar's bottom edge.
    if(bottom>-3)
    {
        scale=std::max(scale,float(height+8)/std::max(.001f,spec.body[1]-spec.body[0]));
        bottom=int(std::lround(float(height)*.5f-(centre-spec.source[1])*scale));
    }
    const int top=bottom+int(std::lround(span*scale));
    const int bodyBottom=int(std::lround(float(bottom)+(spec.body[0]-spec.source[1])*scale));
    const int bodyTop=int(std::lround(float(bottom)+(spec.body[1]-spec.source[1])*scale));
    // Keep the bar far enough from the screen edge for whatever rises above it.
    return {bottom,top,std::max(4,bodyBottom+3),std::min(height-4,bodyTop-3),std::max(12,top-height+6)};
}
inline std::array<int,4> topBarFace(int width,int height,std::string_view id)
{
    const auto geometry=headerGeometry(id,height);
    const int inset=std::min(16,std::max(0,(width-4)/2));
    return {inset,geometry.faceBottom,width-inset,geometry.faceTop};
}
} // namespace AeloPremiumLayout
