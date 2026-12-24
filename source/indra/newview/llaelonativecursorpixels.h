/** Extract the generated pointer art, not a substitute vector. LGPL-2.1-only. */
#pragma once
#include "llaelonativepixels.h"
#include "llaelocursors.h"
#include "llaelopremiumatelier.h"
#include <limits>

namespace AeloNativePixels
{
struct Tip { const char* theme;double x,y; };
inline constexpr std::array cursorTips{
    Tip{"mecha_pulse",.21,.13},Tip{"crimson_court",.50,.08},Tip{"deep_current",.23,.15},
    Tip{"velvet_hour",.50,.20},Tip{"glasshouse",.50,.13},Tip{"gothic_eclipse",.28,.14},
    Tip{"lofi_afterhours",.20,.20},Tip{"sakura_daydream",.26,.20},Tip{"velvet_senpai",.29,.00},
    Tip{"static_hearts",.25,.17},Tip{"seaside_reverie",.50,.24},Tip{"cozy_breeze",.27,.15},
    Tip{"dreem",.30,.17},Tip{"moonveil",.23,.14},Tip{"contact_sheet",.28,.14},
    Tip{"arcade_cabinet",.20,.17},Tip{"paper_district",.70,.42},Tip{"sample_room",.26,.18},
    Tip{"night_service",.50,.755},Tip{"kitty_hotline",.23,.18},Tip{"chromaforge",.26,.16},
    Tip{"lumen_grove",.24,.13},Tip{"sunstone_relay",.30,.19}};

inline void fingerprint(AeloCursors::PixelCursor& cursor)
{
    std::uint64_t hash=14695981039346656037ull;
    for(const auto value:{cursor.side,cursor.hotX,cursor.hotY}){hash^=std::uint64_t(value);hash*=1099511628211ull;}
    for(const auto value:cursor.rgba){hash^=value;hash*=1099511628211ull;}
    cursor.fingerprint=hash;
}

// The same nib and 3,2 hotspot as the crafted pointers. The illustration
// sits clear of the tip and changes pose on a link, with no timer or extra
// OS cursor handles. Decode both poses once, before the badge sheet uploads.
inline AeloCursors::GeneratedArtwork atelierCursors(const std::string& theme,
    const unsigned char* atlas,int width,int height)
{
    const auto* profile=AeloAtelier::find(theme);
    constexpr auto grid=AeloAtelier::sheets[AeloAtelier::Badge];
    constexpr int cell=grid.width/grid.columns;
    static_assert(cell==grid.height/grid.rows);
    if(!profile||!atlas||width!=grid.width||height!=grid.height)return {};

    const auto arrow=[profile](float x,float y,bool link)->unsigned
    {
        // signaturePointer supplies coordinates relative to the tip.
        static constexpr std::array<std::array<float,2>,7> shape{{
            {0,0},{0,22},{6,17},{11,27},{15,25},{10,15},{19,15}}};
        const auto inside=[](float px,float py){
            bool hit=false;
            for(std::size_t i=0,j=shape.size()-1;i<shape.size();j=i++)
            {
                const auto& a=shape[i];
                const auto& b=shape[j];
                if((a[1]>py)!=(b[1]>py)&&px<(b[0]-a[0])*(py-a[1])/(b[1]-a[1])+a[0])
                    hit=!hit;
            }
            return hit;
        };
        if(inside(x,y))return link?profile->accent:profile->ink;
        if(inside(x-.9f,y)||inside(x+.9f,y)||inside(x,y-.9f)||inside(x,y+.9f))
            return profile->body;
        return 0u;
    };
    auto result=AeloCursors::signaturePointer(theme.c_str(),0,arrow);
    for(bool link:{false,true})
    {
        // Atlas coordinates run from the top left, LLImageRaw from the bottom.
        // Crop first so no neighboring animation frame can bleed into the art.
        const int top=link?height/2:0;
        Image pose{cell,cell,std::vector<unsigned char>(cell*cell*4)};
        for(int y=0;y<cell;++y)
            std::copy_n(atlas+std::size_t(height-top-cell+y)*width*4,cell*4,
                        pose.rgba.data()+std::size_t(y)*cell*4);
        for(auto& frame:link?result.link:result.pointer)
        {
            const int side=frame.side/2;
            const auto badge=resize(pose,side,side,true);
            if(!valid(badge))return {};
            for(int y=0;y<side;++y)for(int x=0;x<side;++x)
            {
                const auto* src=badge.rgba.data()+(std::size_t(side-1-y)*side+x)*4;
                auto* dst=frame.rgba.data()+(std::size_t(y)*frame.side+side+x)*4;
                for(int c=0;c<4;++c)
                    dst[c]=static_cast<unsigned char>(src[c]+(dst[c]*(255-src[3])+127)/255);
            }
            fingerprint(frame);
        }
    }
    return result;
}

inline AeloCursors::GeneratedArtwork cursors(const Image& source,const std::string& theme,const Tip* overrideTip=nullptr)
{
    AeloCursors::GeneratedArtwork result;
    const Tip* tip=overrideTip;
    if(!tip)for(const auto& candidate:cursorTips)if(theme==candidate.theme){tip=&candidate;break;}
    if(!tip||source.rgba.empty())return result;
    const int wantedX=int(std::lround(tip->x*source.width)),wantedY=source.height-1-int(std::lround(tip->y*source.height));
    int seed=-1;double distance=std::numeric_limits<double>::max();
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x)
    {
        const int index=y*source.width+x;
        if(source.rgba[size_t(index)*4+3]<96)continue;
        const double dx=double(x-wantedX),dy=double(y-wantedY),value=dx*dx+dy*dy;
        if(value<distance){distance=value;seed=index;}
    }
    if(seed<0)return result;
    // Follow the actual pointer component. This excludes an adjacent sprite's
    // fringe, and the hotspot snaps to its visible tip instead of empty space.
    std::vector<unsigned char> visited(size_t(source.width)*size_t(source.height));
    std::vector<int> queue{seed};visited[size_t(seed)]=1;
    int left=seed%source.width,right=left,bottom=seed/source.width,top=bottom;
    for(size_t next=0;next<queue.size();++next)
    {
        const int x=queue[next]%source.width,y=queue[next]/source.width;
        left=std::min(left,x);right=std::max(right,x);bottom=std::min(bottom,y);top=std::max(top,y);
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
        {
            const int xx=x+dx,yy=y+dy;
            if(xx<0||yy<0||xx>=source.width||yy>=source.height)continue;
            const size_t index=size_t(yy)*size_t(source.width)+size_t(xx);
            if(!visited[index]&&source.rgba[index*4+3]>=96){visited[index]=1;queue.push_back(int(index));}
        }
    }
    left=std::max(0,left-6);right=std::min(source.width-1,right+6);
    bottom=std::max(0,bottom-6);top=std::min(source.height-1,top+6);
    Image crop{right-left+1,top-bottom+1,{}};
    crop.rgba.resize(size_t(crop.width)*size_t(crop.height)*4);
    for(int y=0;y<crop.height;++y)for(int x=0;x<crop.width;++x)for(size_t channel=0;channel<4;++channel)
        crop.rgba[(size_t(y)*size_t(crop.width)+size_t(x))*4+channel]=source.rgba[(size_t(y+bottom)*size_t(source.width)+size_t(x+left))*4+channel];
    result.theme=theme;
    for(size_t size=0;size<AeloCursors::sizes.size();++size)
    {
        const int side=AeloCursors::sizes[size],padding=side/16;
        const double scale=double(side-padding*2)/std::max(crop.width,crop.height);
        const int width=std::max(1,int(std::lround(crop.width*scale))),height=std::max(1,int(std::lround(crop.height*scale)));
        const auto art=resize(crop,width,height,true);
        auto& cursor=result.pointer[size];cursor.side=side;
        cursor.rgba.resize(size_t(side)*size_t(side)*4);
        const int offsetX=(side-width)/2,offsetY=(side-height)/2;
        for(int y=0;y<height;++y)for(int x=0;x<width;++x)for(size_t channel=0;channel<4;++channel)
            cursor.rgba[(size_t(side-1-offsetY-y)*size_t(side)+size_t(offsetX+x))*4+channel]=art.rgba[(size_t(y)*size_t(width)+size_t(x))*4+channel];
        cursor.hotX=std::clamp(offsetX+int(std::lround((seed%source.width-left+.5)*scale-.5)),0,side-1);
        cursor.hotY=std::clamp(side-1-offsetY-int(std::lround((seed/source.width-bottom+.5)*scale-.5)),0,side-1);
        fingerprint(cursor);
        auto& link=result.link[size];link=cursor;
        // A small semantic hand badge retains the same generated pointer and
        // its exact hotspot while making clickable targets distinguishable.
        constexpr std::array<unsigned char,8> hand{0x18,0x18,0x18,0x7e,0xfe,0x7e,0x3c,0x38};
        const int unit=side/32,badge=8*unit,bx=side-badge-unit,by=side-badge-unit;
        const auto paint=[&](int x,int y,unsigned char value){
            if(x<0||y<0||x>=side||y>=side)return;
            const size_t pixel=(size_t(y)*size_t(side)+size_t(x))*4;
            for(size_t channel=0;channel<3;++channel)link.rgba[pixel+channel]=value;
            link.rgba[pixel+3]=255;
        };
        for(int y=0;y<badge;++y)for(int x=0;x<badge;++x)
            if(hand[size_t(y/unit)]&(0x80u>>unsigned(x/unit)))
                for(int dy=-unit;dy<=unit;++dy)for(int dx=-unit;dx<=unit;++dx)paint(bx+x+dx,by+y+dy,24);
        for(int y=0;y<badge;++y)for(int x=0;x<badge;++x)
            if(hand[size_t(y/unit)]&(0x80u>>unsigned(x/unit)))paint(bx+x,by+y,250);
        fingerprint(link);
    }
    return result;
}

// Extract the three folded wing positions once on the artwork worker. Use
// the static gilded insect if a damaged strip would change the click point.
inline void dragonflyPoses(AeloCursors::GeneratedArtwork& result,const Image& strip)
{
    constexpr int side=128;
    if(strip.width!=side*4||strip.height!=side||!valid(strip))return;
    std::vector<AeloCursors::CursorPose> poses;
    const Tip tip{"koi_garden",0.,0.};
    for(std::size_t pose=1;pose<=AeloCursors::dragonflyPoses;++pose)
    {
        Image cel{side,side,{}};
        cel.rgba.reserve(side*side*4);
        for(std::size_t y=0;y<side;++y)
        {
            const auto* row=strip.rgba.data()+(y*std::size_t(strip.width)+pose*side)*4;
            cel.rgba.insert(cel.rgba.end(),row,row+side*4);
        }
        auto art=cursors(cel,result.theme,&tip);
        if(art.theme.empty())return;
        for(std::size_t i=0;i<AeloCursors::sizes.size();++i)
            if(art.pointer[i].hotX!=result.pointer[i].hotX||art.pointer[i].hotY!=result.pointer[i].hotY)return;
        poses.push_back({std::move(art.pointer),std::move(art.link)});
    }
    result.poses=std::move(poses);
}
}
