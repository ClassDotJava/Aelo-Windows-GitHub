/** Fit illustrated window frames using quiet bands of the original material. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace AeloWindowFrame
{
// Normalized coordinates of two plain horizontal joins and one vertical join.
// A zero-width second join keeps all material to the right of the first together.
struct Joins { float x0, x1, x2, x3, y0, y1; };

inline float fitScale(float w,float h,float sw,float sh,float preferred,Joins j)
{
    const float fixedX=1.f-(j.x1-j.x0)-(j.x3-j.x2);
    const float fixedY=1.f-(j.y1-j.y0);
    return std::min({preferred,w*.96f/(sw*fixedX),h*.96f/(sh*fixedY)});
}

// Lay the unaltered artwork at one scale. Repeat the straight connecting trim at
// its original pitch. The last tile samples only the material it actually needs.
template<class Emit> void draw(float w,float h,float sw,float sh,float preferred,Joins j,Emit emit)
{
    if(w<=0||h<=0)return;
    const float scale=fitScale(w,h,sw,sh,preferred,j);
    const std::array sx{0.f,sw*j.x0,sw*j.x1,sw*j.x2,sw*j.x3,sw};
    const std::array sy{0.f,sh*j.y0,sh*j.y1,sh};
    const float stockX=(sx[2]-sx[1])+(sx[4]-sx[3]);
    const float slack=w-(sw-stockX)*scale;
    const float first=slack*(sx[2]-sx[1])/stockX;
    const float mid=sx[1]*scale+first;
    const std::array dx{0.f,sx[1]*scale,mid,mid+(sx[3]-sx[2])*scale,w-(sw-sx[4])*scale,w};
    const std::array dy{0.f,sy[1]*scale,h-(sh-sy[2])*scale,h};
    for(int r=0;r<3;++r)for(int c=0;c<5;++c)
    {
        const float srcW=sx[c+1]-sx[c],srcH=sy[r+1]-sy[r];
        const float width=dx[c+1]-dx[c],height=dy[r+1]-dy[r];
        if(srcW<=0.f||srcH<=0.f||width<=.001f||height<=.001f)continue;
        const bool extendX=(c==1||c==3),extendY=(r==1);
        if(extendX&&extendY)
        {
            // In the open reading well, crop paper or fabric grain uniformly.
            const float cover=std::max(width/srcW,height/srcH);
            const float u=width/cover,v=height/cover;
            emit(dx[c],dy[r],width,height,sx[c]+(srcW-u)*.5f,sy[r]+(srcH-v)*.5f,u,v);
            continue;
        }
        // Bound draw cost for unusually wide and shallow windows. Only plain
        // joining material can reach this cap; every illustrated region stays 1:1.
        const int nx=extendX?std::clamp(int(std::ceil(width/(srcW*scale))),1,12):1;
        const int ny=extendY?std::clamp(int(std::ceil(height/(srcH*scale))),1,12):1;
        const float stepX=extendX?std::max(srcW*scale,width/12.f):width;
        const float stepY=extendY?std::max(srcH*scale,height/12.f):height;
        for(int iy=0;iy<ny;++iy)for(int ix=0;ix<nx;++ix)
        {
            const float x=ix*stepX,y=iy*stepY;
            const float dw=std::min(stepX,width-x),dh=std::min(stepY,height-y);
            if(dw>.001f&&dh>.001f)
                emit(dx[c]+x,dy[r]+y,dw,dh,sx[c],sy[r],srcW*(dw/stepX),srcH*(dh/stepY));
        }
    }
}
}
