/** Pixel Blush reference artwork, fitted without stretching its subjects. LGPL-2.1-only. */
#pragma once
#include "llaelowindowframe.h"
#include "llaelodockfit.h"
#include "llaelopixelblushart.h"

namespace AeloPixelBlush
{
// Top-origin source crops in the unmodified transparent production sheet.
inline constexpr std::array<std::array<int,4>,4> chromeCrops{{
    {174,0,2002,230},{224,228,1948,404},{160,402,2006,636},{168,640,2006,724}}};
inline constexpr int frameInset=8,headerCap=54,headerMargin=40;
// Both joins sit on uninterrupted straight pink rails, before the corner fittings.
inline constexpr int dockLeftCut=335,dockRightCut=1396,dockWidth=1828,dockHeight=230;
struct Patch { int asset,x,y,w,h,sx,sy,sw,sh; bool rotated=false,flipY=false; };
struct Vertex { float x,y,u,v; };
template<class Emit> void mesh(Patch p,double seconds,bool motion,Emit emit)
{
    if(p.w<=0||p.h<=0)return;
    const auto touches=[&](int x,int y,int w,int h){return p.sx<x+w&&p.sx+p.sw>x&&p.sy<y+h&&p.sy+p.sh>y;};
    const bool moving=motion&&((p.asset==0&&(touches(1512,0,316,177)||touches(2,60,100,170)))||
        (p.asset==1&&touches(760,0,200,84))||(p.asset==2&&touches(6,0,170,138))||
        (p.asset==3&&(touches(0,0,100,84)||touches(1738,0,100,84))));
    const int cols=moving?std::clamp(p.w/10,6,40):1,rows=moving?8:1;
    const auto vertex=[&](int col,int row){
        const float u=float(col)/float(cols),v=float(row)/float(rows);
        const float sx=float(p.sx)+(p.rotated?v:u)*float(p.sw);
        const float sourceV=p.rotated?1.f-u:v;
        const float sy=float(p.sy)+(p.flipY?1.f-sourceV:sourceV)*float(p.sh);
        float x=float(p.x)+u*float(p.w),y=float(p.y)+v*float(p.h);
        if(moving)
        {
            const auto bell=[](float value,float lo,float hi){return std::sin(std::clamp((value-lo)/(hi-lo),0.f,1.f)*3.14159265f);};
            const float phase=float(std::fmod(seconds,12.))*6.2831853f;
            // Only the illustrated subjects breathe/swing. The frame, keys and text never move.
            if(p.asset==0&&sx>1512.f&&sy<177.f)
                y-=std::round(std::sin(phase/4.f)*2.4f*bell(sx,1512.f,1828.f)*bell(sy,0.f,177.f));
            if(p.asset==0&&sx<102.f&&sy>60.f)
                x+=std::round(std::sin(phase/3.f)*2.1f*bell(sx,2.f,102.f)*bell(sy,60.f,230.f));
            if(p.asset==1&&sx>760.f&&sx<960.f&&sy<84.f)
                y+=std::round(std::sin(phase/3.f)*1.8f*bell(sx,760.f,960.f)*bell(sy,0.f,84.f));
            if(p.asset==2&&sx<176.f&&sy<138.f)
            {
                // The knot is stitched in place; the long left satin tail flicks below it.
                const float freeEnd=bell(sx,6.f,90.f)*bell(sy,51.f,138.f);
                x+=std::round(std::sin(phase/3.f)*2.8f*freeEnd);
                y-=std::round((1.f-std::cos(phase/3.f))*.8f*freeEnd);
            }
            if(p.asset==3&&(sx<100.f||sx>1738.f))
                y+=std::round(std::sin(phase/3.f)*1.8f*bell(std::fmod(sx,100.f),0.f,100.f)*bell(sy,0.f,84.f));
        }
        return Vertex{x,y,sx,sy};
    };
    for(int row=0;row<rows;++row)for(int col=0;col<cols;++col)
    {const auto a=vertex(col,row),b=vertex(col+1,row),c=vertex(col+1,row+1),d=vertex(col,row+1);emit(a,b,c);emit(a,c,d);}
}
template<class Emit> void nine(int asset,int w,int h,int sw,int sh,int sl,int st,int sr,int sb,
    int dl,int dt,int dr,int db,Emit emit,int x=0,int y=0)
{
    dl=std::min(dl,w/3);dr=std::min(dr,w/3);dt=std::min(dt,h/3);db=std::min(db,h/3);
    const std::array xs{0,sl,sw-sr,sw},ys{0,st,sh-sb,sh};
    const std::array xd{x,x+dl,x+w-dr,x+w},yd{y,y+dt,y+h-db,y+h};
    for(int row=0;row<3;++row)for(int col=0;col<3;++col)
        emit(Patch{asset,xd[col],yd[row],xd[col+1]-xd[col],yd[row+1]-yd[row],
            xs[col],ys[row],xs[col+1]-xs[col],ys[row+1]-ys[row]});
}
inline std::array<int,2> consoleInsets(int height)
{
    // Screen/charm and bunny/cushion are different widths in the approved artwork.
    return {int(std::lround(double(height)*dockLeftCut/dockHeight)),
        int(std::lround(double(height)*(dockWidth-dockRightCut)/dockHeight))};
}
template<class Emit> void viewport(int w,int h,Emit emit)
{
    // The lace surround is artwork only; it never captures mouse input.
    for(int x=frameInset+12;x<w-frameInset-12;x+=34){const int n=std::min(34,w-frameInset-12-x);
        emit(Patch{1,x,frameInset,n,12,500,135,100*n/34,41});
        emit(Patch{1,x,h-frameInset-12,n,12,500,135,100*n/34,41});}
    for(int y=frameInset+12;y<h-frameInset-12;y+=34){const int n=std::min(34,h-frameInset-12-y);
        emit(Patch{1,frameInset,y,12,n,500,135,100*n/34,41,true});
        emit(Patch{1,w-frameInset-12,y,12,n,500,135,100*n/34,41,true});}
    for(int x:{frameInset,w-frameInset-58})for(int y:{frameInset+12,h-frameInset-42})
        // Compact HUDs put the profile shortcut in the upper corner.
        if(y!=frameInset+12||(w>=1200&&h>=480))emit(Patch{1,x,y,58,28,778,0,174,84});
}
template<class Emit> bool chrome(Surface role,int w,int h,Emit emit)
{
    if(w<4||h<4)return false;
    if(role==Surface::Dock)
    {
        const auto ends=consoleInsets(h);const auto caps=AeloDockFit::ends(float(w),float(ends[0]),float(ends[1]));
        const int l=int(std::lround(caps[0])),r=int(std::lround(caps[1]));
        emit(Patch{0,0,0,l,h,0,0,dockLeftCut,dockHeight});
        emit(Patch{0,l,0,w-l-r,h,dockLeftCut,0,dockRightCut-dockLeftCut,dockHeight});
        emit(Patch{0,w-r,0,r,h,dockRightCut,0,dockWidth-dockRightCut,dockHeight});return true;
    }
    if(role==Surface::TopBar)
    {
        // The lace valleys in the painted ribbon are 61 source pixels apart.
        // Fit complete scallops between the two berry caps at every bar width.
        const int full=h+32;
        const float scale=float(full)/176.f;
        const int cap=std::min(w/3,int(std::lround(194.f*scale)));
        const int span=w-2*cap;
        const int repeats=std::max(1,int(std::lround(float(span)/(61.f*scale))));
        emit(Patch{1,0,-14,cap,full,0,0,194,176});
        for(int i=0;i<repeats;++i)
        {
            const int left=cap+i*span/repeats,right=cap+(i+1)*span/repeats;
            if(right>left)emit(Patch{1,left,-14,right-left,full,498,0,61,176});
        }
        emit(Patch{1,w-cap,-14,cap,full,1530,0,194,176});
        const int bow=std::min(58,w/4);
        emit(Patch{1,(w-bow)/2,-14,bow,bow*84/174,778,0,174,84});return true;
    }
    if(role==Surface::Compass)
    {
        // The live reading well remains within y=0..h. Bow and lace sit outside it.
        const int full=h+32;
        const int cap=std::min(headerCap,w/4),tile=std::max(12,int(std::lround(float(full)*100.f/176.f)));
        emit(Patch{1,0,-14,cap,full,0,0,180,176});
        for(int x=cap;x<w-cap;x+=tile){const int n=std::min(tile,w-cap-x);
            emit(Patch{1,x,-14,n,full,500,0,100*n/tile,176});}
        emit(Patch{1,w-cap,-14,cap,full,1544,0,180,176});
        // The central bow is its own sprite. It never gets squeezed with the center strip.
        const int bw=std::min(58,w/4),bh=bw*84/174;
        emit(Patch{1,(w-bw)/2,-14,bw,bh,778,0,174,84});return true;
    }
    if(role==Surface::Window||role==Surface::Chat)
    {
        AeloWindowFrame::draw(float(w+10),float(h+10),1846.f,234.f,50.f/142.f,
            {.13f,.85f,1.f,1.f,.62f,.79f},
            [&](float x,float y,float dw,float dh,float u,float v,float sw,float sh){
                const auto px=[](float n){return int(std::lround(n));};
                const int width=px(x+dw)-px(x),height=px(y+dh)-px(y);
                if(width>0 && height>0)
                    emit(Patch{2,px(x)-5,px(y)-5,width,height,px(u),px(v),
                        std::max(1,px(u+sw)-px(u)),std::max(1,px(v+sh)-px(v))});
            });
        return true;
    }
    if(role==Surface::VerticalDock)
    {
        if(w<20||h<60)return false;
        // Build the upright frame from its actual cream well and rounded pink
        // edging. A stretched horizontal ribbon leaves dark disconnected bars.
        const int bw=std::min({w-4,62,((h-10)/3)*174/84}),bh=std::max(1,bw*84/174);
        const int top=std::max(1,bh-4),bottom=h-top,edgeW=std::min(8,w/4),cornerH=std::min(10,(bottom-top)/3);
        emit(Patch{2,edgeW,top,w-edgeW*2,bottom-top,300,148,400,42});
        emit(Patch{2,0,top,edgeW,cornerH,22,190,60,44,false,true});
        emit(Patch{2,w-edgeW,top,edgeW,cornerH,1786,190,60,44,false,true});
        emit(Patch{2,edgeW,top,w-edgeW*2,cornerH,300,190,400,44,false,true});
        emit(Patch{2,0,top+cornerH,edgeW,bottom-top-cornerH*2,22,148,60,42});
        emit(Patch{2,w-edgeW,top+cornerH,edgeW,bottom-top-cornerH*2,1786,148,60,42});
        emit(Patch{2,0,bottom-cornerH,edgeW,cornerH,22,190,60,44});
        emit(Patch{2,w-edgeW,bottom-cornerH,edgeW,cornerH,1786,190,60,44});
        emit(Patch{2,edgeW,bottom-cornerH,w-edgeW*2,cornerH,300,190,400,44});
        emit(Patch{1,(w-bw)/2,top-bh+5,bw,bh,778,0,174,84});
        emit(Patch{1,(w-bw)/2,bottom-5,bw,bh,778,0,174,84});return true;
    }
    return false;
}
}
