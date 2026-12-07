/** Needle/thread and amber railway pointer artwork, native 32/64/128px. LGPL-2.1-only. */
#pragma once
#include "llaelocursors.h"
#include "llaelocraftedlayout.h"

namespace AeloCrafted
{
inline AeloCursors::GeneratedArtwork cursors(Theme material)
{
    AeloCursors::GeneratedArtwork result;const bool sample=material==Theme::SampleRoom;
    result.theme=sample?"sample_room":"night_service";
    constexpr std::array<std::array<float,2>,7> polygon{{{3,2},{3,24},{9,19},{14,29},{18,27},{13,17},{22,17}}};
    const auto inside=[&](float x,float y){bool hit=false;std::size_t j=polygon.size()-1;
        for(std::size_t i=0;i<polygon.size();j=i++)if((polygon[i][1]>y)!=(polygon[j][1]>y)&&
            x<(polygon[j][0]-polygon[i][0])*(y-polygon[i][1])/(polygon[j][1]-polygon[i][1])+polygon[i][0])hit=!hit;
        return hit;};
    for(std::size_t i=0;i<AeloCursors::sizes.size();++i)for(int link=0;link<2;++link)
    {
        auto& frame=link?result.link[i]:result.pointer[i];frame.side=AeloCursors::sizes[i];
        const float scale=float(frame.side)/32.f;frame.hotX=int(3*scale);frame.hotY=int(2*scale);
        frame.rgba.resize(std::size_t(frame.side)*std::size_t(frame.side)*4);
        for(int y=0;y<frame.side;++y)for(int x=0;x<frame.side;++x)
        {
            std::array<float,4> total{};
            for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx)
            {
                const float px=(float(x)+(float(sx)+.5f)/4.f)/scale,py=(float(y)+(float(sy)+.5f)/4.f)/scale;
                const bool body=inside(px,py),edge=inside(px-.75f,py)||inside(px+.75f,py)||inside(px,py-.75f)||inside(px,py+.75f);
                const float radius=std::hypot(px-22.f,py-22.f);
                const bool detail=sample?std::abs(radius-3.1f)<.65f:radius<2.7f;
                if(!body&&!edge&&!detail)continue;
                const std::array<float,3> ink=sample?std::array{42.f,38.f,35.f}:std::array{18.f,29.f,40.f};
                const std::array<float,3> accent=sample?std::array{174.f,112.f,119.f}:std::array{231.f,171.f,66.f};
                const auto color=(detail||(body&&link))?accent:body?ink:std::array{249.f,238.f,217.f};
                for(std::size_t c=0;c<3;++c)total[c]+=color[c];total[3]+=1;
            }
            const auto at=(std::size_t(y)*std::size_t(frame.side)+std::size_t(x))*4;
            if(total[3]>0)for(std::size_t c=0;c<3;++c)frame.rgba[at+c]=static_cast<unsigned char>(total[c]/total[3]);
            frame.rgba[at+3]=static_cast<unsigned char>(total[3]*255.f/16.f);
        }
        frame.fingerprint=(sample?0x53414D504C450000ULL:0x4E49474854000000ULL)+std::uint64_t(frame.side*2+link);
    }
    return result;
}
}
