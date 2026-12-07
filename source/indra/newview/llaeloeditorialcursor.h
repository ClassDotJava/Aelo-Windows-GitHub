/** Contact Sheet charcoal retouch pointer, with an ivory edge and red proof mark. LGPL-2.1-only. */
#pragma once
#include "llaelocursors.h"
#include <array>
#include <cmath>

namespace AeloEditorial
{
inline AeloCursors::GeneratedArtwork cursors()
{
    AeloCursors::GeneratedArtwork out;out.theme="contact_sheet";
    constexpr std::array<std::array<float,2>,7> points{{{3,2},{3,24},{9,19},{14,29},{18,27},{13,17},{22,17}}};
    const auto inside=[&](float x,float y){bool hit=false;std::size_t j=points.size()-1;
        for(std::size_t i=0;i<points.size();j=i++)if((points[i][1]>y)!=(points[j][1]>y)&&
            x<(points[j][0]-points[i][0])*(y-points[i][1])/(points[j][1]-points[i][1])+points[i][0])hit=!hit;
        return hit;};
    for(std::size_t i=0;i<AeloCursors::sizes.size();++i)for(int link=0;link<2;++link)
    {
        auto& frame=link?out.link[i]:out.pointer[i];frame.side=AeloCursors::sizes[i];
        const float scale=float(frame.side)/32.f;frame.hotX=int(3*scale);frame.hotY=int(2*scale);
        frame.rgba.resize(std::size_t(frame.side)*std::size_t(frame.side)*4);
        for(int y=0;y<frame.side;++y)for(int x=0;x<frame.side;++x)
        {
            std::array<float,4> sum{};
            for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx)
            {
                const float px=(float(x)+(float(sx)+.5f)/4.f)/scale,py=(float(y)+(float(sy)+.5f)/4.f)/scale;
                const bool body=inside(px,py),edge=inside(px-.7f,py)||inside(px+.7f,py)||inside(px,py-.7f)||inside(px,py+.7f);
                const float radius=std::hypot(px-22.f,py-7.f);
                const bool proof=(std::abs(radius-3.7f)<.6f)||(std::abs(px-22.f)<.5f&&py>1&&py<13)||
                    (std::abs(py-7.f)<.5f&&px>16&&px<28);
                if(!body&&!edge&&!proof)continue;
                const std::array<float,3> color=proof?std::array{176.f,39.f,39.f}:body?
                    (link?std::array{115.f,47.f,34.f}:std::array{39.f,38.f,33.f}):std::array{250.f,241.f,220.f};
                for(std::size_t c=0;c<3;++c)sum[c]+=color[c];sum[3]+=1;
            }
            const auto at=(std::size_t(y)*std::size_t(frame.side)+std::size_t(x))*4;
            if(sum[3]>0)for(std::size_t c=0;c<3;++c)frame.rgba[at+c]=static_cast<unsigned char>(sum[c]/sum[3]);
            frame.rgba[at+3]=static_cast<unsigned char>(sum[3]*255.f/16.f);
        }
        frame.fingerprint=0x454449544f520000ULL+std::uint64_t(frame.side*2+link);
    }
    return out;
}
}
