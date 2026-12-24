/** Layout for original illustrated decorations, in top-left pixel coordinates.
 *  SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaelocollectiondata.h"
#include <algorithm>
#include <cmath>

namespace AeloCollectibles
{
enum class Slot { Banner, Border, Card, Frame, Name, Chat, Bundle };
struct Product
{
    const Set* set = nullptr;
    Slot slot = Slot::Banner;
    explicit operator bool() const { return set != nullptr; }
    Cell plate() const { return slot==Slot::Bundle ? Cell{0,0,720,540} : plates[static_cast<int>(slot)]; }
};

inline Product find(std::string_view id)
{
    const auto split = id.rfind('_');
    if (split == std::string_view::npos) return {};
    const auto name = id.substr(0, split);
    const auto suffix = id.substr(split+1);
    constexpr std::array<std::string_view,7> kinds{"banner","border","card","frame","nametag","chat","bundle"};
    const auto kind = std::find(kinds.begin(), kinds.end(), suffix);
    if (kind==kinds.end()) return {};
    const auto pos = std::lower_bound(collections.begin(),collections.end(),name,
        [](const Set& s, std::string_view key){ return std::string_view(s.id)<key; });
    const int index = int(kind-kinds.begin());
    if (pos==collections.end() || name!=pos->id || !(pos->slots & (1<<index))) return {};
    return { &*pos,static_cast<Slot>(index) };
}

struct Area { float x,y,w,h; bool mirror=false; };
inline Area fit(float w,float h,float ratio)
{
    const float width=std::min(w,h*ratio),height=width/ratio;
    return { (w-width)*.5f, (h-height)*.5f, width, height };
}

inline int frameInset(int w,int h)
{
    return std::min(54,std::max(0,int(std::lround(std::min(float(w)/208.f,float(h)/312.f)*50.f))));
}

// One batch per visible product. The centre of each rail is quiet by design.
// Corners keep one scale. Grouped chat rows lose only the two joining caps.
template<typename Emit>
void compose(const Product& art,float width,float height,double time,bool play,bool top,bool bottom,Emit emit)
{
    if (!art || width<=0.f || height<=0.f || art.slot==Slot::Bundle) return;
    const double offset = play ? std::fmod(time,4.)*.25 : .375;
    const float t=float(offset);
    const int n=std::clamp(int(offset*48.),0,47);
    // A complete cel keeps the scene's shadows, foreground masks and actor in sync.
    if (art.slot==Slot::Border)
    {
        emit(Cell{144*(n%7),144*(n/7),144,144},fit(width,height,1.f),1.f);
        return;
    }
    if (art.slot==Slot::Name)
    {
        // Keep the hand-drawn ends at one scale. A wider plate extends only
        // the quiet writing area between them. At 4:1 draw one seamless cel.
        const int x=256*(n%4), y=64*(n/4);
        if (width<=height*4.f)
        {
            emit(Cell{x,y,256,64},fit(width,height,4.f),1.f);
            return;
        }
        const float l=height, r=height*1.5f;
        emit(Cell{x,y,64,64},Area{0.f,0.f,l,height},1.f);
        emit(Cell{x+64,y,96,64},Area{l,0.f,width-l-r,height},1.f);
        emit(Cell{x+160,y,96,64},Area{width-r,0.f,r,height},1.f);
        return;
    }
    if (art.slot==Slot::Banner)
    {
        const float k=std::max(width/512.f,height/128.f);
        const int w=std::clamp(int(std::lround(width/k)),1,512);
        const int h=std::clamp(int(std::lround(height/k)),1,128);
        emit(Cell{512*(n%4)+(512-w)/2,128*(n/4)+(128-h)/2,w,h},Area{0.f,0.f,width,height},1.f);
        return;
    }
    const int family=art.set->family;
    const std::string_view name(art.set->id);
    const auto sine=[](float a){ return std::sin(6.28318530718f*a); };
    const auto wave=[&](float a){ return .5f+.5f*sine(a); };
    const Cell crest{2+62*(n%16),504+62*(n/16),60,60};
    constexpr Cell shine{844,768,64,64},speck{916,768,64,64};
    const Cell actor{2+102*(n%10),1+100*(n/10),100,100};
    const auto item=[&](const Cell& sprite,float x,float y,float size,float opacity=1.f){
        size=std::min({size,width,height});
        x=std::clamp(x,.5f*size,width-.5f*size);
        y=std::clamp(y,.5f*size,height-.5f*size);
        if (size>0.f && opacity>0.f) emit(sprite,Area{x-size*.5f,y-size*.5f,size,size},opacity);
    };
    const Cell src=art.plate();
    const bool frame=art.slot==Slot::Frame,chat=art.slot==Slot::Chat;
    const float scale=std::min(width/float(src.w),height/float(src.h));
    if (frame || chat)
    {
        const float f=std::min(scale,frame?1.08f:.77f);
        const int left=frame?56:58, upper=frame?110:38;
        const float dx=left*f,dy=upper*f;
        const int u[]={0,left,src.w-left,src.w}, v[]={0,upper,src.h-upper,src.h};
        const float x[]={0.f,dx,width-dx,width},y[]={0.f,top?dy:0.f,bottom?height-dy:height,height};
        for(int row=0;row<3;++row) for(int col=0;col<3;++col)
        {
            if ((frame&&col==1&&row==1) || y[row+1]<=y[row] || x[col+1]<=x[col]) continue;
            // The centre ornaments on a profile frame must never be stretched.
            if (frame && col==1 && row!=1)
            {
                const float d=std::min(86.f*f,width*.48f), cx=(width-d)*.5f;
                const int yy=src.y+v[row],h=v[row+1]-v[row];
                const float yh=y[row+1]-y[row];
                if (cx>dx) emit(Cell{src.x+56,yy,3,h},Area{dx,y[row],cx-dx,yh},1.f);
                emit(Cell{src.x+61,yy,86,h},Area{cx,y[row],d,yh},1.f);
                if (cx>dx) emit(Cell{src.x+149,yy,3,h},Area{cx+d,y[row],cx-dx,yh},1.f);
                continue;
            }
            emit(Cell{src.x+u[col],src.y+v[row],u[col+1]-u[col],v[row+1]-v[row]},
                 Area{x[col],y[row],x[col+1]-x[col],y[row+1]-y[row]},1.f);
        }
        if (frame)
        {
            item(actor,25.f*f,height-30.f*f,48.f*f);
            item(crest,width-25.f*f,26.f*f,34.f*f);
            for(int j=0;j<6;++j){
                const float q=std::fmod(t+float(j)/6.f,1.f);
                item(speck,j%2?width-12.f*f:12.f*f,44.f*f+(height-87.f*f)*q,
                     (11.f+4.f*sine(t*2.f+j*.35f))*f,sine(.5f*q));
            }
            item(shine,width*.5f,18.f*f,(12.f+16.f*wave(t*3.f))*f);
        }
        else
        {
            const float d=39.f*f;
            if (bottom) item(actor,width-d*.51f,height-d*.52f,d);
            if (top) {
                item(crest,18.f*f,22.f*f,24.f*f);
                item(speck,width-23.f*f,(13.f+5.f*sine(t))*f,14.f*f);
            }
            if (bottom) item(shine,17.f*f,height-28.f*f,(6.f+17.f*wave(3.f*t))*f);
        }
        return;
    }
    // Keep the card vignette seated on its lower edge at any aspect ratio.
    const float cover=std::max(width/src.w,height/src.h);
    const int w=std::clamp(int(std::lround(width/cover)),1,src.w);
    const int h=std::clamp(int(std::lround(height/cover)),1,src.h);
    emit(Cell{src.x+(src.w-w)/2,src.y+(src.h-h)/2,w,h},Area{0.f,0.f,width,height},1.f);
    for(int j=0;j<7;++j){
        const float u=std::fmod(t+j*.383f,1.f);
        const float x=(.07f+std::fmod(j*.619f,1.f)*.86f+.04f*sine(u+j*.34f))*width;
        const bool fall=family==3 || name=="sumi_dawn" || name=="rainy_day_records" || name=="sugar_flurry";
        item(speck,x,(fall?u:1.f-u)*height,(10.f+18.f*wave(j*.29f+t))*scale,.86f*sine(.5f*u));
    }
    item(actor,width*.736f,height*.788f,110.f*scale);
}
}
