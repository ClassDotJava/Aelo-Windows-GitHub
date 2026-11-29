// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include <algorithm>
#include <cstddef>
#include <string_view>
namespace RPStoreBuilder::Policy
{
constexpr std::size_t gpuBudget=64u*1024u*1024u;
constexpr std::size_t decodeBudget=40u*1024u*1024u;
constexpr int pageLimit=24,blockLimit=32,stickerLimit=24;
inline constexpr int power2(int value){int result=1;while(result<value&&result<8192)result*=2;return result;}
struct Strip{int bottom,content,height,gutter;};
inline constexpr Strip strip(int height,int bottom)
{
    if((height&(height-1))==0&&height<=2048)return {0,height,height,0};
    const int content=std::min(2046,height-bottom);
    return {bottom,content,power2(content+2),1};
}
inline constexpr std::size_t uploadBytes(int width,int height)
{
    if(width<=0||height<=0||width>8192||height>8192)return gpuBudget+1;
    std::size_t result=0;for(int y=0;y<height;){const auto tile=strip(height,y);result+=std::size_t(power2(width))*tile.height*4;y+=tile.content;}
    return result;
}
inline constexpr int sourceRow(Strip tile,int row,int height){return std::clamp(tile.bottom+row-tile.gutter,0,height-1);}
struct Point{float x,y;};
// Clip before rotation, without allocating during a draw. Eight vertices allow
// the two horizontal cuts of a triangle, including vertices on either boundary.
inline int clipTriangle(const Point (&triangle)[3],float bottom,float top,Point (&out)[8])
{
    Point work[8];int count=3;std::copy(triangle,triangle+3,out);
    for(int plane=0;plane<2;++plane)
    {
        const float edge=plane?top:bottom;int next=0;
        for(int i=0;i<count;++i)
        {
            const auto a=out[i],b=out[(i+1)%count];
            const bool ai=plane?a.y<=edge:a.y>=edge,bi=plane?b.y<=edge:b.y>=edge;
            if(ai)work[next++]=a;
            if(ai!=bi){const float t=(edge-a.y)/(b.y-a.y);work[next++]={a.x+(b.x-a.x)*t,edge};}
        }
        count=next;std::copy(work,work+count,out);
    }
    return count;
}
inline bool asset(std::string_view value)
{
    return value.size()==32&&std::all_of(value.begin(),value.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
inline bool store(std::string_view value){return value.size()==22&&value.substr(0,6)=="store_"&&std::all_of(value.begin()+6,value.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
inline constexpr int columns(int width){return std::clamp((width-32+16)/(250+16),1,4);}
struct Grid{int columns,cell,width,height;};
inline constexpr Grid grid(int width,int count=pageLimit)
{
    const int cols=columns(width),cell=std::max(1,(width-32-16*(cols-1))/cols);
    return {cols,cell,width,32+((std::clamp(count,0,pageLimit)+cols-1)/cols)*282};
}
inline bool enoughPixels(int actualWidth,int requestedWidth,float scale)
{return actualWidth>0&&requestedWidth>0&&scale>0.f&&float(actualWidth)+.5f>=float(requestedWidth)*scale;}
}
