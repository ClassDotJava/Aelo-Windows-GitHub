/** Authored Sample Room and Night Service chrome, fitting and scene motion. LGPL-2.1-only. */
#pragma once
#include "llaelowindowframe.h"
#include "llaelodockfit.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace AeloCrafted
{
enum class Theme { None, SampleRoom, NightService };
inline Theme active=Theme::None;
inline bool animateContent=false;
inline int headerBottom=0,headerTop=0;
inline bool inHeader(float y) { return headerTop>headerBottom&&y>=float(headerBottom)&&y<=float(headerTop); }
inline constexpr Theme theme(std::string_view id)
{ return id=="sample_room"?Theme::SampleRoom:id=="night_service"?Theme::NightService:Theme::None; }
inline bool enabled() { return active!=Theme::None; }
inline constexpr std::uint32_t keyInk=0x292724;
struct Asset { const char* file;std::array<int,4> crop; };
inline constexpr std::array sampleAssets{
    Asset{"aurexa/crafted-themes/sample-room-dock.png",{5,145,2168,555}},
    Asset{"aurexa/crafted-themes/sample-room-chrome.png",{22,0,1753,193}},
    Asset{"aurexa/crafted-themes/sample-room-chrome.png",{3,202,1222,882}},
    Asset{"aurexa/crafted-themes/sample-room-chrome.png",{1244,201,1445,885}},
    Asset{"aurexa/crafted-themes/sample-room-chrome.png",{1455,285,1754,812}},
    Asset{"aurexa/native-premium-v1/sample_room-compass-v2.png",{10,80,2164,642}}};
inline constexpr std::array nightAssets{
    Asset{"aurexa/crafted-themes/night-service-dock.png",{15,117,2165,584}},
    Asset{"aurexa/crafted-themes/night-service-chrome.png",{20,4,1754,240}},
    Asset{"aurexa/crafted-themes/night-service-chrome.png",{2,252,1268,866}},
    Asset{"aurexa/crafted-themes/night-service-chrome.png",{1270,248,1507,868}},
    Asset{"aurexa/crafted-themes/night-service-chrome.png",{1512,675,1768,846}},
    Asset{"aurexa/native-premium-v1/night_service-compass-v2.png",{16,108,2156,586}}};
inline const auto& assets(Theme t) { return t==Theme::SampleRoom?sampleAssets:nightAssets; }
enum class Part { Dock, Header, Window, Rail, Key, Utility, Field, Panel, Message, Compass };
struct Patch { int asset;float x,y,w,h,sx,sy,sw,sh;bool rotated=false; };
struct Vertex { float x,y,u,v; };
struct Point { float x,y; };
struct Tint { float r,g,b,a; };
struct Colored { float x,y;Tint color; };
inline constexpr int headerCap(Theme t) { return t==Theme::SampleRoom?48:44; }
inline constexpr int headerMargin(Theme t) { return t==Theme::SampleRoom?32:40; }
inline constexpr int windowHeader(Theme t) { return t==Theme::SampleRoom?58:52; }
inline AeloWindowFrame::Joins windowJoins(Theme t)
{
    return t==Theme::SampleRoom?AeloWindowFrame::Joins{.45f,.70f,1.f,1.f,.43f,.56f}:
                                AeloWindowFrame::Joins{.28f,.39f,.61f,.72f,.38f,.68f};
}
inline float windowScale(Theme t,float w,float h)
{
    const auto c=assets(t)[2].crop;
    return AeloWindowFrame::fitScale(w,h,float(c[2]-c[0]),float(c[3]-c[1]),
        windowHeader(t)/(t==Theme::SampleRoom?135.f:82.f),windowJoins(t));
}
// Sample Room's window title is sewn to a leather label. These are the label in the
// window artwork's own pixels: the room for words, its middle, and its plain part.
namespace TitleLabel
{
inline constexpr float left=146.f,right=467.f,middle=87.f,stitched=72.f;
inline constexpr float plainFrom=300.f,plainTo=440.f,capTo=512.f,top=28.f,bottom=152.f;
}
// How much wider than drawn the label is, for a title that needs it. Set by the
// window just before it paints itself.
inline float titleGrowth=0.f;
inline int headerExtra(Theme t,int base,bool eligible)
{ return eligible?std::max(0,windowHeader(t)-base):0; }
inline std::array<int,2> dockInsets(Theme t,int h)
{
    const auto crop=assets(t)[0].crop;
    const double scale=double(h)/(crop[3]-crop[1]);
    const bool sample=t==Theme::SampleRoom;
    return {int(std::lround(scale*(sample?540:330))),int(std::lround(scale*(sample?355:250)))};
}
inline constexpr int dockVerticalPad(Theme t) { return t==Theme::SampleRoom?12:18; }
template<class Emit> void nightHeaderLamps(float width,float height,Emit emit)
{
    // The location sign has two canopy lamps. Shorter account and alert
    // plaques have one centred lamp in the approved station design.
    if(width>=8.f*height){emit(width*.23f);emit(width*.77f);}
    else emit(width*.5f);
}
template<class Emit> void nine(Patch p,float sl,float st,float sr,float sb,float dl,float dt,float dr,float db,Emit emit)
{
    dl=std::min(dl,p.w*.3f);dr=std::min(dr,p.w*.3f);dt=std::min(dt,p.h*.42f);db=std::min(db,p.h*.3f);
    const std::array sx{p.sx,p.sx+sl,p.sx+p.sw-sr,p.sx+p.sw},sy{p.sy,p.sy+st,p.sy+p.sh-sb,p.sy+p.sh};
    const std::array dx{p.x,p.x+dl,p.x+p.w-dr,p.x+p.w},dy{p.y,p.y+dt,p.y+p.h-db,p.y+p.h};
    for(int r=0;r<3;++r)for(int c=0;c<3;++c)if(dx[c+1]>dx[c]&&dy[r+1]>dy[r])
        emit(Patch{p.asset,dx[c],dy[r],dx[c+1]-dx[c],dy[r+1]-dy[r],sx[c],sy[r],sx[c+1]-sx[c],sy[r+1]-sy[r]});
}
template<class Emit> void chrome(Theme t,Part part,int width,int height,Emit emit)
{
    const float w=float(width),h=float(height);if(w<4||h<4||t==Theme::None)return;
    const auto& art=assets(t);const auto dimensions=[&](int i){const auto c=art[std::size_t(i)].crop;return std::array{float(c[2]-c[0]),float(c[3]-c[1])};};
    const bool sample=t==Theme::SampleRoom;
    if(part==Part::Dock)
    {
        const auto d=dimensions(0);const auto caps=dockInsets(t,height);
        const auto [l,r]=AeloDockFit::ends(w,float(caps[0]),float(caps[1]));
        const float sl=sample?540.f:330.f,sr=sample?355.f:250.f;
        emit(Patch{0,0,0,l,h,0,0,sl,d[1]});emit(Patch{0,l,0,w-l-r,h,sl,0,d[0]-sl-sr,d[1]});
        emit(Patch{0,w-r,0,r,h,d[0]-sr,0,sr,d[1]});return;
    }
    if(part==Part::Header)
    {
        const auto d=dimensions(1);
        const float top=sample?14.f:26.f,full=h+top+(sample?9.f:12.f),scale=full/d[1];
        if(sample)
        {
            // Preserve the complete spring clips and the turned rose lining.
            // A strip of sixteen stitches resizes the empty linen between them.
            const float left=std::min(w*.32f,200.f*scale),right=std::min(w*.38f,288.f*scale);
            const float span=w-left-right;
            const int repeats=std::max(1,int(std::lround(span/(252.f*scale))));
            emit(Patch{1,0,-top,left,full,0,0,200,d[1]});
            for(int i=0;i<repeats;++i)
                emit(Patch{1,left+float(i)*span/float(repeats),-top,span/float(repeats),full,484,0,252,d[1]});
            emit(Patch{1,w-right,-top,right,full,d[0]-288.f,0,288,d[1]});
            return;
        }
        const float cap=std::min(w*.15f,66.f*scale),lamp=std::min(w*.19f,158.f*scale);
        emit(Patch{1,0,-top,cap,full,0,0,66,d[1]});
        float previous=cap;
        const auto rail=[&](float end)
        {
            if(end>previous)emit(Patch{1,previous,-top,end-previous,full,398,0,282,d[1]});
        };
        nightHeaderLamps(w,h,[&](float x){
            rail(x-lamp*.5f);
            emit(Patch{1,x-lamp*.5f,-top,lamp,full,789,0,158,d[1]});
            previous=x+lamp*.5f;
        });
        rail(w-cap);
        emit(Patch{1,w-cap,-top,cap,full,d[0]-66.f,0,66,d[1]});
        // Set the warm timetable stock inside the photographed bronze bevel.
        const float inset=std::min(w*.1f,44.f*scale),y=94.f*scale-top,stockHeight=90.f*scale;
        const float step=std::max(12.f,2.f*stockHeight);
        for(float x=inset;x<w-inset;x+=step)
        {
            const float n=std::min(step,w-inset-x);
            emit(Patch{4,x,y,n,stockHeight,45,45,160.f*n/step,80});
        }
        return;
    }
    if(part==Part::Window)
    {
        const auto d=dimensions(2);
        // Sample Room has an asymmetrical leather tag. Night Service has a
        // central enamel plaque with fasteners at either end.
        AeloWindowFrame::draw(w,h,d[0],d[1],float(windowHeader(t))/(sample?135.f:82.f),windowJoins(t),
            [&](float x,float y,float dw,float dh,float u,float v,float sw,float sh){
                emit(Patch{2,x,y,dw,dh,u,v,sw,sh});
            });
        if(sample&&titleGrowth>=1.f)
        {
            // Carry the plain leather on at its own stitch, then finish with the real end.
            namespace Label=TitleLabel;
            const float scale=windowScale(t,w,h),from=Label::plainTo*scale,y=Label::top*scale,tall=(Label::bottom-Label::top)*scale;
            const float piece=(Label::plainTo-Label::plainFrom)*scale;
            for(float x=0.f;x<titleGrowth;x+=piece)
            {
                const float n=std::min(piece,titleGrowth-x);
                emit(Patch{2,from+x,y,n,tall,Label::plainTo-n/scale,Label::top,n/scale,Label::bottom-Label::top});
            }
            emit(Patch{2,from+titleGrowth,y,(Label::capTo-Label::plainTo)*scale,tall,Label::plainTo,Label::top,
                Label::capTo-Label::plainTo,Label::bottom-Label::top});
        }
        return;
    }
    if(part==Part::Rail)
    {
        const auto d=dimensions(3);const float top=std::min(32.f,h*.2f),bottom=std::min(30.f,h*.2f),tile=std::max(12.f,w*.8f);
        emit(Patch{3,0,0,w,top,0,0,d[0],sample?120.f:112.f});
        for(float y=top;y<h-bottom;y+=tile){const float n=std::min(tile,h-bottom-y);
            emit(Patch{3,0,y,w,n,0,sample?220.f:250.f,d[0],160.f*n/tile});}
        emit(Patch{3,0,h-bottom,w,bottom,0,d[1]-120,d[0],120});return;
    }
    if(part==Part::Key)
    {
        const auto d=dimensions(4);
        if(sample)
        {
            // Preserve the eyelet independently of the blank tag body.
            const float top=std::min(24.f,h*.40f),foot=std::min(9.f,h*.2f);
            const float eye=std::min(10.f,w*.17f);
            const std::array sx{0.f,100.f,125.f,175.f,200.f,d[0]},dx{0.f,w*.5f-eye,w*.5f-eye*.5f,w*.5f+eye*.5f,w*.5f+eye,w};
            const std::array sy{0.f,150.f,d[1]-50,d[1]},dy{0.f,top,h-foot,h};
            for(int row=0;row<3;++row)for(int col=0;col<5;++col)
                emit(Patch{4,dx[col],dy[row],dx[col+1]-dx[col],dy[row+1]-dy[row],sx[col],sy[row],sx[col+1]-sx[col],sy[row+1]-sy[row]});
        }
        else nine({4,0,0,w,h,0,0,d[0],d[1]},40,35,40,35,9,7,9,7,emit);
        return;
    }
    if(part==Part::Utility)
    {
        const auto d=dimensions(4);
        if(sample)
        {
            // Turn the real hanging tag on its side for short utility labels.
            // Its eyelet and clipped point stay at a fixed optical size.
            const float left=std::min(24.f,w*.25f),right=std::min(9.f,w*.2f),edge=std::min(6.f,h*.22f);
            const std::array sx{0.f,150.f,d[1]-50.f,d[1]},sy{0.f,45.f,d[0]-45.f,d[0]};
            const std::array dx{0.f,left,w-right,w},dy{0.f,edge,h-edge,h};
            for(int r=0;r<3;++r)for(int c=0;c<3;++c)
                emit(Patch{4,dx[c],dy[r],dx[c+1]-dx[c],dy[r+1]-dy[r],d[0]-sy[r+1],sx[c],sy[r+1]-sy[r],sx[c+1]-sx[c],true});
        }
        else nine({4,0,0,w,h,0,0,d[0],d[1]},40,35,40,35,9,7,9,7,emit);
        return;
    }
    if(part==Part::Compass)
    {
        const auto d=dimensions(5);const float scale=std::min(w/d[0],h/d[1]);
        emit(Patch{5,(w-d[0]*scale)*.5f,(h-d[1]*scale)*.5f,d[0]*scale,d[1]*scale,0,0,d[0],d[1]});return;
    }
    // Nested panes and fields retain quiet material wells, without repeating
    // the whole decorative window or shrinking its title rail around a label.
    const bool paper=sample||part==Part::Utility;
    emit(Patch{paper&& !sample?4:2,0,0,w,h,paper&&!sample?45.f:sample?220.f:180.f,
        paper&&!sample?45.f:sample?260.f:160.f,paper&&!sample?160.f:600.f,paper&&!sample?80.f:250.f});
}
template<class Emit> void mesh(Theme t,Patch p,double seconds,bool motion,Emit emit)
{
    if(p.w<=0||p.h<=0)return;
    const bool sample=t==Theme::SampleRoom;
    const bool looseDock=p.asset==0&&((p.sx+p.sw>1800.f&&p.sy<300.f)||(p.sx<1450.f&&p.sx+p.sw>900.f&&p.sy<90.f));
    const bool looseWindow=p.asset==2&&((p.sx<55.f&&p.sy<541.f&&p.sy+p.sh>146.f)||
        (p.sy+p.sh>610.f&&(p.sx<100.f||p.sx+p.sw>1100.f)));
    const bool cloth=sample&&motion&&(looseDock||(p.asset==1&&p.sx+p.sw>1450.f&&p.sy+p.sh>120.f)||
        looseWindow||(p.asset==3&&p.sy+p.sh>610.f));
    const int columns=cloth?24:1,rows=cloth?12:1;
    const auto vertex=[&](int col,int row){const float u=float(col)/float(columns),v=float(row)/float(rows);
        const float sx=p.sx+(p.rotated?1.f-v:u)*p.sw,sy=p.sy+(p.rotated?u:v)*p.sh;float dx=0,dy=0;
        if(cloth)
        {
            const float phase=float(std::fmod(seconds,12.))*6.2831853f/6.f;
            // Local loose cloth and thread tips; the paper well, scissors,
            // pins and every live control remain still.
            if(p.asset==0&&sx>1800.f&&sx<1982.f&&sy<300.f)
                dy=std::sin(phase)*1.95f*std::sin((sx-1800.f)/182.f*3.14159265f)*std::sin(sy/300.f*3.14159265f);
            if(p.asset==0&&sx>900.f&&sx<1450.f&&sy<90.f)dy=std::sin(phase*.5f)*1.95f*std::sin((sx-900.f)/550.f*3.14159265f)*std::max(0.f,1.f-sy/90.f);
            if(p.asset==1&&sx>1450.f&&sy>120.f)dy=std::sin(phase*.5f)*std::clamp((sy-120.f)/73.f,0.f,1.f);
            if(p.asset==2&&sy>610.f&&(sx<100.f||sx>1100.f))dy=std::sin(phase*.5f)*.9f*std::clamp((sy-610.f)/70.f,0.f,1.f);
            if(p.asset==2&&sx<55.f&&sy>146.f&&sy<541.f)
                dx=1.9f*std::sin(phase*.5f+sy*.005f)*(1.f-sx/55.f)*std::sin((sy-146.f)/395.f*3.14159265f);
            if(p.asset==3&&sy>610.f)dx=std::sin(phase*.5f)*1.2f*std::clamp((sy-610.f)/74.f,0.f,1.f);
        }
        return Vertex{p.x+u*p.w+dx,p.y+v*p.h+dy,sx,sy};};
    for(int r=0;r<rows;++r)for(int c=0;c<columns;++c){const auto a=vertex(c,r),b=vertex(c+1,r),d=vertex(c,r+1),e=vertex(c+1,r+1);emit(a,b,e);emit(a,e,d);}
}
template<class Emit> void triangle(Point a,Point b,Point c,Tint color,Emit emit)
{ emit(Colored{a.x,a.y,color},Colored{b.x,b.y,color},Colored{c.x,c.y,color}); }
template<class Emit> void line(Point a,Point b,float width,Tint color,Emit emit)
{
    const float length=std::hypot(b.x-a.x,b.y-a.y);if(length<.0001f)return;
    const float x=(b.y-a.y)/length*width*.5f,y=(a.x-b.x)/length*width*.5f;
    triangle({a.x+x,a.y+y},{b.x+x,b.y+y},{b.x-x,b.y-y},color,emit);
    triangle({a.x+x,a.y+y},{b.x-x,b.y-y},{a.x-x,a.y-y},color,emit);
}
template<class Emit> void halo(Point p,float radius,Tint color,Emit emit)
{
    for(int i=0;i<20;++i){const float a=float(i)*6.2831853f/20.f,b=float(i+1)*6.2831853f/20.f;
        auto fade=color;fade.a=0;
        emit(Colored{p.x,p.y,color},Colored{p.x+std::cos(a)*radius,p.y+std::sin(a)*radius,fade},
            Colored{p.x+std::cos(b)*radius,p.y+std::sin(b)*radius,fade});}
}
template<class Emit> void controlTrim(Theme t,Part part,int width,int height,bool selected,bool pressed,float hover,Emit emit)
{
    if(width<6||height<6)return;
    const float w=float(width),h=float(height);
    const auto outline=[&](float inset,Tint color){
        line({inset,inset},{w-inset,inset},1,color,emit);line({w-inset,inset},{w-inset,h-inset},1,color,emit);
        line({w-inset,h-inset},{inset,h-inset},1,color,emit);line({inset,h-inset},{inset,inset},1,color,emit);};
    if(part==Part::Field)outline(1,t==Theme::SampleRoom?Tint{.36f,.30f,.27f,.6f}:Tint{.7f,.71f,.69f,.6f});
    if(selected||pressed||hover>.03f)
    {
        const float alpha=selected?.9f:pressed?.75f:.5f*hover;
        outline(2,t==Theme::SampleRoom?Tint{.64f,.35f,.39f,alpha}:Tint{.96f,.65f,.19f,alpha});
    }
}
// This is the actual bounded native scene painter, also exported by fixtures.
// All scene effects sit on their authored subjects, never over live content.
template<class Emit> void scene(Theme t,Part part,int width,int height,double seconds,bool motion,Emit emit)
{
    if(!motion||t==Theme::None||width<20||height<20)return;
    const float w=float(width),h=float(height),time=float(std::fmod(seconds,12.));
    if(t==Theme::SampleRoom)
    {
        if(part==Part::Rail){const float top=std::min(32.f,h*.2f),scale=std::min(w/201.f,top/120.f);
            const float angle=time*1.04719755f;
            halo({w*114.f/201.f+3.f*scale*std::cos(angle),top*20.f/120.f+2.f*scale*std::sin(angle)},
                std::clamp(12.f*scale,2.f,4.f),{1.f,.88f,.66f,.43f+.32f*std::cos(angle)},emit);return;}
        if(part!=Part::Dock)return;
        const auto cap=dockInsets(t,height);const float right=AeloDockFit::ends(w,float(cap[0]),float(cap[1]))[1];
        const auto map=[&](float x,float y){return Point{w-right+(x-1808.f)/355.f*right,y/410.f*h};};
        // Stitch through the pinned swatch. The real spool and its printed threads stay rigid.
        const float progress=.5f-.5f*std::cos(time*1.04719755f);
        const float x=1852.f+86.f*progress,y=171.f-23.f*progress;
        const float lift=std::sin(time*3.14159265f);
        const auto tip=map(x,y),eye=map(x+13.f+6.f*lift,y-40.f-20.f*lift);
        for(int i=0;i<5;++i){const float u=float(i)*.2f;
            if(u<progress)line(map(1852+86*u,171-23*u),map(1859+86*u,169-23*u),1.05f,{.44f,.17f,.22f,.86f},emit);}
        Point previous=eye;
        for(int i=1;i<=12;++i){const float u=float(i)/12.f;
            const auto next=map(x+13.f+6.f*lift+35.f*u,y-40.f-20.f*lift+10.f*u-21.f*std::sin(u*3.14159265f));
            line(previous,next,.95f,{.67f,.28f,.34f,.85f},emit);previous=next;}
        line(eye,tip,1.3f,{.34f,.27f,.22f,.9f},emit);
        line(eye,{eye.x*.3f+tip.x*.7f,eye.y*.3f+tip.y*.7f},.85f,{1.f,.94f,.79f,.98f},emit);
        return;
    }
    if(part==Part::Dock)
    {
        const auto cap=dockInsets(t,height);const auto [left,right]=AeloDockFit::ends(w,float(cap[0]),float(cap[1]));
        const auto map=[&](float x,float y){return Point{x<330?x/330.f*left:x>1900?w-right+(x-1900.f)/250.f*right:left+(x-330.f)/1570.f*(w-left-right),y/467.f*h};};
        const auto glow=[&](float x,float y,float radius,float seed){const float slow=.5f+.5f*std::cos(time*1.04719755f-seed);
            halo(map(x,y),radius/467.f*h,{1.f,.61f,.20f,.12f+.56f*slow},emit);};
        glow(128,332,46,0);glow(218,332,46,.5f);glow(2034,264,58,2);
        for(float x:{473.f,1080.f,1695.f})glow(x,75,42,x*.01f);
        // Rain and passing shadows are clipped to the photographed panes.
        for(const auto pane:{std::array{115.f,252.f,25.f,48.f},std::array{164.f,249.f,22.f,49.f},
                std::array{207.f,250.f,30.f,50.f},std::array{1994.f,249.f,70.f,75.f}})
        {
            for(int i=0;i<9;++i){const float px=pane[0]+3.f+std::fmod(float(i)*13.7f,pane[2]-6.f);
                const float fall=std::fmod(time/12.f*float(5+i%3)+float(i)*.137f,1.f);
                const float py=pane[1]+fall*pane[3];
                line(map(px,py),map(px-1.8f,std::min(py+14.f,pane[1]+pane[3])),.85f,{.77f,.85f,.90f,.52f*std::sin(fall*3.14159265f)},emit);}
            const float pass=.5f-.5f*std::cos(time*1.04719755f);
            const float x=pane[0]+pass*pane[2];
            const float r=std::min(x+11.f,pane[0]+pane[2]);
            triangle(map(x,pane[1]),map(r,pane[1]),map(r,pane[1]+pane[3]),{.03f,.05f,.07f,.22f},emit);
        }
        // The clock’s original hour/minute hands remain legible beneath the sweeping second hand.
        const float angle=time*.5235987756f-1.570796327f;
        const auto axle=map(1990,106),tip=map(1990.f+35.f*std::cos(angle),106.f+35.f*std::sin(angle));
        line(axle,tip,std::clamp(h/64.f,.85f,1.6f),{.46f,.12f,.075f,.94f},emit);
        halo(axle,1.25f,{.94f,.72f,.38f,.95f},emit);
        // Steam originates at the train/platform drain, outside the button well.
        for(int i=0;i<5;++i){const float progress=std::fmod(time*.1666667f+float(i)*.2f,1.f);
            const auto p=map(232.f-progress*75.f,408.f-progress*95.f);
            halo(p,(13.f+progress*24.f)/467.f*h,{.81f,.81f,.76f,std::sin(progress*3.14159265f)*.38f},emit);}
    }
    else if(part==Part::Header)
    {
        const float scale=(h+38.f)/236.f;
        nightHeaderLamps(w,h,[&](float x){
            halo({x,61.f*scale-26.f},21.f*scale,
                 {1.f,.62f,.22f,.18f+.08f*std::sin(time*.5235988f+x)},emit);
        });
    }
    else if(part==Part::Rail)
    {
        // Mount each glow on a photographed bulb, including partial last repeats on short rails.
        chrome(t,part,width,height,[&](Patch p){
            for(auto lamp:{Point{118,85},Point{44,279},Point{193,279},Point{44,387},Point{193,387},Point{44,505},Point{193,505}}){
                if(lamp.y<p.sy||lamp.y>=p.sy+p.sh)continue;
                const Point at{p.x+lamp.x/237.f*p.w,p.y+(lamp.y-p.sy)/p.sh*p.h};
                const float power=.5f+.5f*std::cos(time*1.04719755f-at.y*.042f);
                halo(at,std::clamp(w*.081f,2.f,7.f),{1.f,.63f,.22f,.18f+.50f*power},emit);}});
    }
    else if(part==Part::Compass)
    {
        halo({w*.11f,h*.38f},h*.18f,{1.f,.61f,.2f,.18f+.1f*std::sin(time*.5235988f)},emit);
    }
}
}
