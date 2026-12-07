/** Contact Sheet: fitted photographic paper, film and camera subjects. LGPL-2.1-only. */
#pragma once
#include "llaelowindowframe.h"
#include "llaelodockfit.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace AeloEditorial
{
inline bool active=false;
inline bool animateContent=false;
inline double shutterAt=-100.;
inline constexpr int headerCap=44;
inline constexpr AeloWindowFrame::Joins windowJoins{580.f/1420.f,662.f/1420.f,811.f/1420.f,901.f/1420.f,.44f,.68f};
inline float windowScale(float w,float h){return AeloWindowFrame::fitScale(w,h,1420.f,946.f,80.f/226.f,windowJoins);}
struct Asset { const char* file; std::array<int,4> crop; };
inline constexpr std::array assets{
    Asset{"aurexa/contact-editorial/envelope.png",{12,64,1432,1010}},
    Asset{"aurexa/native-premium-v1/contact_sheet-compass-v2.png",{18,88,2135,618}},
    Asset{"aurexa/native-premium-v1/contact_sheet-dock-v3.png",{0,140,2172,548}},
    Asset{"aurexa/contact-editorial/prints.png",{0,0,1536,1024}}};
enum class Part { Window, ChatWindow, Message, Dock, Rail, Header, Button, Field, Card };
struct Patch { int asset;float x,y,w,h,sx,sy,sw,sh; bool rotated=false,flipY=false; };
struct Vertex { float x,y,u,v; };
inline std::array<int,2> dockInsets(int h) { return {int(std::lround(h*368./408.)),int(std::lround(h*364./408.))}; }
inline int headerExtra(int base,bool eligible) { return eligible?std::max(0,80-base):0; }
inline int cardsHeight(int width,int available,bool searching,bool singleFolder)
{ return !searching&&!singleFolder&&width>=460&&available>=270?std::clamp((width-60)/5+28,104,154):0; }
template<class Emit> void nine(int a,float w,float h,float sw,float sh,float sl,float st,float sr,float sb,
    float dl,float dt,float dr,float db,Emit emit,float x=0,float y=0)
{
    dl=std::min(dl,w*.42f);dr=std::min(dr,w*.25f);dt=std::min(dt,h*.4f);db=std::min(db,h*.25f);
    const std::array sx{0.f,sl,sw-sr,sw},sy{0.f,st,sh-sb,sh};
    const std::array dx{x,x+dl,x+w-dr,x+w},dy{y,y+dt,y+h-db,y+h};
    for(int r=0;r<3;++r)for(int c=0;c<3;++c)
        emit(Patch{a,dx[c],dy[r],dx[c+1]-dx[c],dy[r+1]-dy[r],sx[c],sy[r],sx[c+1]-sx[c],sy[r+1]-sy[r]});
}
// Every patch uses source coordinates in the unmodified photographic assets.
template<class Emit> void chrome(Part part,int width,int height,Emit emit)
{
    const float w=float(width),h=float(height);
    if(w<4||h<4)return;
    if(part==Part::Window)
    {
        AeloWindowFrame::draw(w,h,1420.f,946.f,80.f/226.f,windowJoins,
            [&](float x,float y,float dw,float dh,float u,float v,float sw,float sh){
                emit(Patch{0,x,y,dw,dh,u,v,sw,sh});
            });
        return;
    }
    if(part==Part::ChatWindow||part==Part::Message)
    {
        // Use the envelope's lower paper edges, without its flap, for conversations.
        const float cap=part==Part::ChatWindow?16.f:9.f;
        const std::array sx{0.f,120.f,1300.f,1420.f},sy{840.f,946.f,840.f,946.f};
        const std::array dx{0.f,cap,w-cap,w},dy{0.f,cap,h-cap,h};
        for(int r=0;r<3;++r)for(int c=0;c<3;++c)
            emit(Patch{0,dx[c],dy[r],dx[c+1]-dx[c],dy[r+1]-dy[r],sx[c],r==1?302.f:sy[r],sx[c+1]-sx[c],r==1?538.f:106.f,false,r==0});
        if(part==Part::ChatWindow)emit(Patch{0,12,3,std::min(250.f,w*.65f),55,90,2,480,170});
        return;
    }
    if(part==Part::Dock)
    {
        const auto caps=dockInsets(height);const auto [l,r]=AeloDockFit::ends(w,float(caps[0]),float(caps[1]));
        emit(Patch{2,0,0,l,h,0,0,368,408});
        emit(Patch{2,l,0,w-l-r,h,368,0,1440,408});
        emit(Patch{2,w-r,0,r,h,1808,0,364,408});return;
    }
    if(part==Part::Header)
    {
        // Keep both entire brass clips, the paper fan and the rolled film.
        // Repeat six actual film perforations at their photographed pitch.
        const float full=h+36,scale=full/530.f;
        const float left=std::min(w*.34f,450.f*scale),right=std::min(w*.34f,417.f*scale);
        const float span=w-left-right;
        const int repeats=std::max(1,int(std::lround(span/(282.f*scale))));
        emit(Patch{1,0,-21,left,full,0,0,450,530});
        for(int i=0;i<repeats;++i)
        {
            const float x=left+float(i)*span/float(repeats);
            emit(Patch{1,x,-21,span/float(repeats),full,594,0,282,530});
        }
        emit(Patch{1,w-right,-21,right,full,1700,0,417,530});return;
    }
    if(part==Part::Rail)
    {
        // A continuous upright film sleeve. Sprockets keep their physical size.
        const float rim=std::clamp(w*.12f,5.f,9.f),end=std::min(16.f,h*.1f);
        emit(Patch{3,0,0,w,h,58,493,940,142});
        emit(Patch{0,rim,end,w-2*rim,h-2*end,200,350,800,400});
        for(float y=end;y<h-end;y+=18){const float n=std::min(18.f,h-end-y);
            emit(Patch{3,0,y,rim,n,66,494,38,18,true});
            emit(Patch{3,w-rim,y,rim,n,66,494,38,18,true});}
        // Clip and folded paper tip are isolated, not stretched with the rail.
        emit(Patch{1,w*.18f,-16,w*.64f,32,272,0,120,170});
        emit(Patch{1,0,h-25,w,34,1810,275,210,225});return;
    }
    if(part==Part::Button||part==Part::Card)
    {
        // The key is sampled inside the actual paper mount, excluding the studio backdrop.
        const float cap=std::min(8.f,h*.22f);
        const std::array sx{1083.f,1100.f,1438.f,1456.f},sy{516.f,533.f,596.f,614.f};
        const std::array dx{0.f,cap,w-cap,w},dy{0.f,cap,h-cap,h};
        for(int r=0;r<3;++r)for(int c=0;c<3;++c)
            emit(Patch{3,dx[c],dy[r],dx[c+1]-dx[c],dy[r+1]-dy[r],sx[c],sy[r],sx[c+1]-sx[c],sy[r+1]-sy[r]});
        return;
    }
    emit(Patch{0,0,0,w,h,240,420,720,240});
}
inline constexpr std::array<std::array<int,4>,5> prints{{
    {40,708,300,964},{348,708,594,964},{645,708,894,964},{945,708,1192,964},{1244,708,1496,964}}};
template<class Emit> void mesh(Patch p,double seconds,bool motion,Emit emit)
{
    if(p.w<=0||p.h<=0)return;
    const bool paper=motion&&p.asset==0&&p.sy+p.sh>830.f&&(p.sx<140.f||p.sx+p.sw>1280.f);
    const bool film=motion&&p.asset==1&&p.sx+p.sw>450.f&&p.sx<1700.f;
    // The film feed is uniform along a row. Its central strip only needs
    // vertical subdivisions where the perforations pass beneath the paper.
    const int cols=paper?16:film&&(p.sx<450.f||p.sx+p.sw>1700.f)?32:1,rows=paper?12:film?40:1;
    const auto v=[&](int x,int y){const float u=float(x)/float(cols),t=float(y)/float(rows);
        float sx=p.sx+(p.rotated?t:u)*p.sw;const float v=p.rotated?1.f-u:t;
        const float sy=p.sy+(p.flipY?1.f-v:v)*p.sh;
        float lift=0.f;
        // A sheet's lower corners lift locally; the reading well and header stay still.
        if(paper&&sy>830.f){const float edge=std::max(0.f,1.f-std::min(sx,1420.f-sx)/140.f);
            lift=std::sin(float(std::fmod(seconds,8.))*6.2831853f/8.f)*edge*std::clamp((sy-830.f)/116.f,0.f,1.f)*1.8f;}
        // Advance the real film perforations under stationary paper and clips.
        if(film&&sx>450&&sx<1700&&((sy>78&&sy<127)||(sy>435&&sy<490)))
            sx+=float(std::fmod(seconds*6.,48.));
        if(motion&&p.rotated&&p.asset==3)sx+=float(std::fmod(seconds*4.,36.));
        return Vertex{p.x+u*p.w,p.y+t*p.h-lift,sx,sy};};
    for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){const auto a=v(x,y),b=v(x+1,y),c=v(x+1,y+1),d=v(x,y+1);emit(a,b,c);emit(a,c,d);}
}
}
