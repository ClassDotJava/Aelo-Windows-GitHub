/** Charcoal silhouettes for Contact Sheet's paper keys. LGPL-2.1-only. */
#pragma once
#include "llaeloicongeometry.h"

namespace AeloEditorialIcons
{
using AeloIcons::Icon;
struct Cut { Icon icon;const char* path;bool paper=false; };
inline constexpr std::array cuts{
    Cut{Icon::Photo,"M3 7H7L9 4H15L17 7H21V20H3Z"},
    Cut{Icon::Photo,"M18 13C18 16.3 15.3 19 12 19S6 16.3 6 13S8.7 7 12 7S18 9.7 18 13Z",true},
    Cut{Icon::Photo,"M16 13C16 15.2 14.2 17 12 17S8 15.2 8 13S9.8 9 12 9S16 10.8 16 13Z"},
    Cut{Icon::Outfit,"M10 2H14V6L19 8L17 12L15 13L16 21H8L9 13L7 12L5 8L10 6Z"},
    Cut{Icon::Home,"M2 11L12 2L22 11L20 13L18 11V22H6V11L4 13Z"},
    Cut{Icon::Home,"M10 14H14V22H10Z",true},
    Cut{Icon::Profile,"M17 7C17 9.8 14.8 12 12 12S7 9.8 7 7S9.2 2 12 2S17 4.2 17 7ZM3 22V19Q3 13 12 13Q21 13 21 19V22Z"},
    Cut{Icon::People,"M17 7C17 9.8 14.8 12 12 12S7 9.8 7 7S9.2 2 12 2S17 4.2 17 7ZM3 22V19Q3 13 12 13Q21 13 21 19V22Z"},
    Cut{Icon::Groups,"M10 7C10 9.2 8.2 11 6 11S2 9.2 2 7S3.8 3 6 3S10 4.8 10 7ZM22 7C22 9.2 20.2 11 18 11S14 9.2 14 7S15.8 3 18 3S22 4.8 22 7ZM1 21V17Q1 13 6 13Q11 13 11 17V21ZM13 21V17Q13 13 18 13Q23 13 23 17V21Z"},
    Cut{Icon::Pin,"M20 9C20 15 12 23 12 23S4 15 4 9S7.6 1 12 1S20 4.6 20 9Z"},
    Cut{Icon::Pin,"M15 9C15 10.7 13.7 12 12 12S9 10.7 9 9S10.3 6 12 6S15 7.3 15 9Z",true},
    Cut{Icon::Voice,"M9 3Q12 0 15 3V12Q12 16 9 12Z M11 17H13V21H17V23H7V21H11Z"},
    Cut{Icon::Palette,"M2 5L18 2V18L2 21Z M6 7H15V14H6Z M20 5H23V22H7V20H20Z"},
    Cut{Icon::Sky,"M2 17Q0 12 5 11Q5 5 11 6Q15 2 18 8Q24 7 23 14Q25 19 19 20H5Q1 20 2 17Z"},
    Cut{Icon::Build,"M3 2L8 5V9L21 20L18 23L6 11H3L1 7Z M22 2L20 8L16 10L5 23L1 20L14 8L15 3Z"},
    Cut{Icon::Settings,"M9 1H15L16 5L20 4L23 9L20 12L23 15L20 20L16 19L15 23H9L8 19L4 20L1 15L4 12L1 9L4 4L8 5Z"},
    Cut{Icon::Settings,"M17 12C17 14.8 14.8 17 12 17S7 14.8 7 12S9.2 7 12 7S17 9.2 17 12Z",true}};

template<class Emit> bool paint(Icon icon,float size,float feather,Emit emit)
{
    static const auto shapes=[] {std::array<AeloIconGeometry::Geometry,cuts.size()> out;
        for(std::size_t i=0;i<cuts.size();++i)out[i]=AeloIconGeometry::parse(cuts[i].path);return out;}();
    bool found=false;const float scale=size/24.f;
    for(std::size_t i=0;i<cuts.size();++i)if(cuts[i].icon==icon)
    {
        found=true;const auto& shape=shapes[i];const bool paper=cuts[i].paper;
        for(const auto& contour:shape)if(contour.points.size()>2)
        {
            // These authored silhouettes have a visible central kernel.
            AeloIconGeometry::Point centre{};for(const auto p:contour.points)centre=centre+p;
            centre=centre*(1.f/float(contour.points.size()));
            for(std::size_t j=0;j<contour.points.size();++j)
                emit(AeloIconGeometry::Vertex{centre*scale,1},
                    AeloIconGeometry::Vertex{contour.points[j]*scale,1},
                    AeloIconGeometry::Vertex{contour.points[(j+1)%contour.points.size()]*scale,1},paper);
        }
        AeloIconGeometry::mesh(shape,scale,.35f,feather,[&](auto a,auto b,auto c){emit(a,b,c,paper);});
    }
    return found;
}
}
