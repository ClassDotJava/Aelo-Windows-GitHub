/** Material highlights on the original illustrated controls. LGPL-2.1-only. */
#pragma once
#include <array>
#include <cmath>
#include <string_view>

namespace AeloReferenceMaterials
{
enum class Finish { Circuit, Gilt, Glass, Satin, Leaf, Paper, Opal, Enamel, Stitch };
struct Anchor { float x,y; };
struct Material { std::string_view id; Finish finish; Anchor top,bottom; };
// The two anchors are measured in the top and bottom painted rail caps.
inline constexpr std::array materials{
    Material{"mecha_pulse",Finish::Circuit,{.88f,.66f},{.61f,.70f}},
    Material{"crimson_court",Finish::Gilt,{.50f,.52f},{.50f,.71f}},
    Material{"deep_current",Finish::Glass,{.31f,.69f},{.54f,.55f}},
    Material{"velvet_hour",Finish::Satin,{.50f,.48f},{.51f,.49f}},
    Material{"glasshouse",Finish::Glass,{.60f,.63f},{.49f,.47f}},
    Material{"gothic_eclipse",Finish::Glass,{.50f,.78f},{.52f,.40f}},
    Material{"lofi_afterhours",Finish::Stitch,{.28f,.25f},{.30f,.76f}},
    Material{"sakura_daydream",Finish::Paper,{.58f,.51f},{.51f,.64f}},
    Material{"velvet_senpai",Finish::Satin,{.64f,.60f},{.50f,.62f}},
    Material{"static_hearts",Finish::Circuit,{.56f,.47f},{.46f,.59f}},
    Material{"seaside_reverie",Finish::Stitch,{.31f,.49f},{.44f,.38f}},
    Material{"cozy_breeze",Finish::Satin,{.48f,.42f},{.57f,.69f}},
    Material{"dreem",Finish::Opal,{.79f,.42f},{.70f,.26f}},
    Material{"moonveil",Finish::Opal,{.49f,.43f},{.49f,.47f}},
    Material{"arcade_cabinet",Finish::Circuit,{.57f,.33f},{.52f,.60f}},
    Material{"paper_district",Finish::Paper,{.35f,.40f},{.55f,.66f}},
    Material{"kitty_hotline",Finish::Enamel,{.48f,.43f},{.49f,.59f}},
    Material{"chromaforge",Finish::Glass,{.62f,.33f},{.74f,.59f}},
    Material{"lumen_grove",Finish::Leaf,{.49f,.38f},{.77f,.43f}},
    Material{"sunstone_relay",Finish::Gilt,{.51f,.47f},{.50f,.64f}},
    Material{"ink_mischief",Finish::Gilt,{.50f,.041f},{.50f,.950f}},
    Material{"koi_garden",Finish::Enamel,{.32f,.13f},{.26f,.88f}}
};
struct Reflection { float x,y,rx,ry,gain; };
// Local coordinates in one motif. Metallic sweeps cross the bevel,
// indicators sequence, and turning fabric changes sheen across a fold.
inline Reflection reflect(Finish f,float phase)
{
    const float a=std::sin(phase),b=std::cos(phase);
    switch(f){
    case Finish::Circuit:return {.34f*std::sin(2.f*phase),0,.34f,.26f,.36f+.32f*std::cos(3.f*phase)};
    case Finish::Gilt:   return {.57f*a,-.21f*a,.37f,.61f,.39f+.18f*b};
    case Finish::Glass:  return {.44f*a,.25f*b,.52f,.38f,.42f+.20f*std::cos(2.f*phase)};
    case Finish::Satin:  return {.50f*a,.13f*b,.56f,.39f,.32f+.11f*b};
    case Finish::Leaf:   return {.46f*a,-.34f*a,.39f,.58f,.32f+.23f*b};
    case Finish::Paper:  return {-.34f*a,.28f*a,.65f,.33f,.24f+.15f*b};
    case Finish::Opal:   return {.42f*a,.40f*b,.51f,.52f,.41f+.20f*std::sin(2.f*phase)};
    case Finish::Enamel: return {.55f*a,-.36f*a,.37f,.51f,.38f+.20f*b};
    case Finish::Stitch: return {.35f*a,-.35f*a,.30f,.59f,.29f+.13f*b};
    }
    return {};
}
}
