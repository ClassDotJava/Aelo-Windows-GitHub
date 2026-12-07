/** Pixel Blush pointer and link cursor; exact integer scaling. LGPL-2.1-only. */
#pragma once
#include "llaelocursors.h"
#include "llaelopixelblushart.h"

namespace AeloPixelBlush
{
inline AeloCursors::GeneratedArtwork cursors()
{
    AeloCursors::GeneratedArtwork result;result.theme="pixel_blush";
    for(std::size_t i=0;i<AeloCursors::sizes.size();++i)for(int link=0;link<2;++link)
    {
        auto& frame=link?result.link[i]:result.pointer[i];
        frame.side=AeloCursors::sizes[i];const int scale=frame.side/32;
        frame.hotX=3*scale;frame.hotY=2*scale;
        frame.rgba.resize(std::size_t(frame.side*frame.side*4));
        const auto emit=[&](Rect r){for(int y=r.y*scale;y<(r.y+r.h)*scale;++y)for(int x=r.x*scale;x<(r.x+r.w)*scale;++x){
            if(x<0||y<0||x>=frame.side||y>=frame.side)continue;
            const auto at=std::size_t((y*frame.side+x)*4);frame.rgba[at]=static_cast<unsigned char>((r.color>>16)&255);
            frame.rgba[at+1]=static_cast<unsigned char>((r.color>>8)&255);frame.rgba[at+2]=static_cast<unsigned char>(r.color&255);frame.rgba[at+3]=255;
        }};
        // Tip is always at the hotspot; decoration is behind the actionable point.
        for(int y=0;y<18;++y){const int width=std::min(12,y/2+1);emit(Rect{3,2+y,width,1,ink});
            if(y>2&&width>2)emit(Rect{4,2+y,width-2,1,link?cream:pink});}
        emit(Rect{8,17,3,8,ink});emit(Rect{9,18,1,6,pink});
        sprite(bow(),11,11,1,emit);if(link)sprite(berry(),14,10,1,emit);
        // Include the size/role in the native cursor cache key.
        frame.fingerprint=0x504958454C000000ULL+std::uint64_t(frame.side*2+link);
    }
    return result;
}
}
