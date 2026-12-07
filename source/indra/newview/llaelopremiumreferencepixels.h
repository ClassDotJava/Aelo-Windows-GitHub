/** Native material finishing for authored key/glyph surfaces. LGPL-2.1-only. */
#pragma once
#include "llaelonativepixels.h"
#include "llaelopremiumreference.h"

namespace AeloReferencePixels
{
inline void cleanFringe(unsigned char* data,int width,int height,std::size_t minimum=64)
{
    // Neighboring atlas cells can leave a few detached edge pixels inside a
    // padded crop. Keep substantial authored islands, including all seven
    // Arcade keys; discard only tiny disconnected fragments and retain AA.
    const auto count=std::size_t(width)*std::size_t(height);
    std::vector<unsigned char> seen(count),keep(count);std::vector<int> queue;
    for(std::size_t seed=0;seed<count;++seed)
    {
        if(seen[seed]||data[seed*4+3]<96)continue;
        queue.clear();queue.push_back(int(seed));seen[seed]=1;
        for(std::size_t next=0;next<queue.size();++next){const int x=queue[next]%width,y=queue[next]/width;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){const int xx=x+dx,yy=y+dy;
                if(xx<0||yy<0||xx>=width||yy>=height)continue;const auto at=std::size_t(yy)*std::size_t(width)+std::size_t(xx);
                if(!seen[at]&&data[at*4+3]>=96){seen[at]=1;queue.push_back(int(at));}}}
        if(queue.size()<minimum)continue;
        for(int pixel:queue){const int x=pixel%width,y=pixel/width;
            for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx){const int xx=x+dx,yy=y+dy;
                if(xx>=0&&yy>=0&&xx<width&&yy<height)keep[std::size_t(yy)*std::size_t(width)+std::size_t(xx)]=1;}}
    }
    for(std::size_t at=0;at<count;++at)if(!keep[at])for(std::size_t c=0;c<4;++c)data[at*4+c]=0;
}
inline std::array<float,3> rgb(std::uint32_t c)
{return {float((c>>16)&255)/255.f,float((c>>8)&255)/255.f,float(c&255)/255.f};}
inline void keyMaterial(unsigned char* data,std::size_t count,const AeloReference::Profile& p)
{
    const auto source=rgb(p.keySource),target=rgb(p.keyFace);
    const float reference=std::max(.025f,source[0]*.2126f+source[1]*.7152f+source[2]*.0722f);
    for(std::size_t at=0;at+3<count;at+=4)
    {
        const float alpha=float(data[at+3])/255.f;if(alpha<=.001f)continue;
        std::array<float,3> color{};float distance=0;
        for(std::size_t c=0;c<3;++c){color[c]=float(data[at+c])/255.f/alpha;const float delta=color[c]-source[c];distance+=delta*delta;}
        const float t=std::clamp((.19f-std::sqrt(distance))/.12f,0.f,1.f);
        const float weight=t*t*(3.f-2.f*t),light=std::pow(std::max(.005f,(color[0]*.2126f+color[1]*.7152f+color[2]*.0722f)/reference),.38f);
        // Change only the quiet face material. The original sculpted border,
        // subject detail, alpha silhouette and lighting remain authored art.
        for(std::size_t c=0;c<3;++c)data[at+c]=static_cast<unsigned char>(std::clamp((color[c]*(1.f-weight)+target[c]*light*weight)*alpha*255.f,0.f,255.f));
    }
}
inline void glyphMask(unsigned char* data,std::size_t count)
{
    // Retain the engraved interior of dimensional glyphs. A solid alpha mask
    // would turn a camera and its lens into an indistinguishable black blob.
    float low=1.f,high=0.f;double total=0.;std::size_t visible=0;
    for(std::size_t at=0;at+3<count;at+=4)if(data[at+3]>160){const float a=float(data[at+3]);
        const float l=(data[at]*.2126f+data[at+1]*.7152f+data[at+2]*.0722f)/a;
        low=std::min(low,l);high=std::max(high,l);total+=l;++visible;}
    const bool engraved=visible&&total/double(visible)>.35&&high-low>.25f;
    for(std::size_t at=0;at+3<count;at+=4){float alpha=float(data[at+3]);
        if(engraved&&alpha>0){const float l=(data[at]*.2126f+data[at+1]*.7152f+data[at+2]*.0722f)/alpha;
            alpha*=std::clamp((high-l)/std::max(.1f,high-low),.03f,1.f);}
        const auto value=static_cast<unsigned char>(alpha);for(std::size_t c=0;c<4;++c)data[at+c]=value;}
}
}
