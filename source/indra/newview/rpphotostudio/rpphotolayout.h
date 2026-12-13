/** Responsive native camera chrome; no SDK or renderer dependency. LGPL-2.1-only.
 * Rects are {x, y-from-bottom, width, height}. Root-level parts are relative to
 * the Studio surface; children are relative to the part that contains them.
 *
 * The 2026 camera: floating glass over a full-bleed viewfinder. A round exit
 * and a title capsule top left, Keep view and Classic top right, a rail of
 * round tool keys on the right (a strip under the bar on small windows), and
 * a capture deck at the foot: lens chips, the mode carousel, and a dock with
 * the gallery, the shutter and four quick settings. */
#pragma once
#include <algorithm>
#include <array>
namespace RPPhotoStudio
{
struct Rect {int x=0,y=0,w=0,h=0;};
constexpr int kTools=10;
struct Layout
{
    bool compact=false,narrow=false,rail=false;
    // Top strip: round exit, title capsule (its widest), Keep view and Classic
    // inside the right capsule.
    Rect header,brand,classic,exit,keep,actionsCapsule;
    // Tools: round keys on a rail at the right, or a strip under the bar.
    Rect quick;std::array<Rect,kTools> actions{};
    // Capture deck: dock (gallery, shutter, quick settings), modes and lenses.
    Rect bottom,dock,shutter,gallery,timer,guides,aspect,quality,modeRow,lensRow;
    // Head focus: one press locks focus on a head. A labelled key beside the
    // lens chips, or a round key by the shutter when the deck is too narrow.
    Rect focus;bool focusLabelled=false;
    std::array<Rect,4> lenses{};
    std::array<Rect,5> modes{};
    // Short status messages float above the deck.
    Rect status;
    // Glass sheet for poses, Windlight, graphics and the other tool pages.
    Rect drawer,drawerTitle,drawerClose,tabs;
    // Gallery: large photo, this session's filmstrip, save options and actions.
    Rect review,reviewTitle,reviewSurface,filmstrip,folder;
    std::array<Rect,4> reviewOptions{};
    std::array<Rect,4> reviewActions{};
};
inline Layout layout(int w,int h)
{
    Layout p;if(w<1||h<1)return p;
    p.compact=w<900;p.narrow=w<650;p.rail=!p.compact;
    const int m=p.narrow?10:16,key=44,top=m+key+6;

    // Top strip.
    p.header={0,h-top,w,top};
    const int capsuleW=p.narrow?160:212;
    p.exit={m,6,key,key};
    p.actionsCapsule={w-m-capsuleW,6,capsuleW,key};
    const int half=(capsuleW-12)/2;
    p.keep={p.actionsCapsule.x+6,12,half-2,32};
    p.classic={p.actionsCapsule.x+6+half+2,12,half-2,32};
    const int brandX=m+key+8;
    p.brand={brandX,6,std::max(1,p.actionsCapsule.x-8-brandX),key};

    // Capture deck, centred at the foot.
    const int deckW=std::max(1,std::min(600,w-2*m)),dockH=92;
    int y=0;
    p.dock={0,0,deckW,dockH};
    p.shutter={(deckW-76)/2,(dockH-76)/2,76,76};
    p.gallery={18,(dockH-56)/2,56,56};
    {
        const int space=p.shutter.x-(p.gallery.x+p.gallery.w),size=std::clamp(space-12,30,48);
        p.focus={p.gallery.x+p.gallery.w+(space-size)/2,(dockH-size)/2,size,size};
    }
    std::array<Rect*,4> tiles{&p.timer,&p.aspect,&p.quality,&p.guides};
    if(!p.narrow)
    {
        // Quick settings sit in the dock, right of the shutter.
        const int from=p.shutter.x+p.shutter.w+16,avail=std::max(4,deckW-16-from);
        const int tile=std::clamp((avail-18)/4,20,54),gap=6,used=4*tile+3*gap;
        int x=from+std::max(0,(avail-used)/2);
        for(auto* t:tiles){*t={x,(dockH-60)/2,tile,60};x+=tile+gap;}
        y=dockH+10;
    }
    else
    {
        // A row of their own above the dock.
        const int rowW=std::min(deckW,4*68+18),tile=(rowW-18)/4;
        int x=(deckW-rowW)/2;
        for(auto* t:tiles){*t={x,dockH+8,tile,36};x+=tile+6;}
        y=dockH+8+36+8;
    }
    // Mode carousel: one row, or three and two when narrow.
    if(!p.narrow)
    {
        const int mw=std::min(110,deckW/5),rowW=5*mw;
        p.modeRow={(deckW-rowW)/2,y,rowW,28};
        for(int i=0;i<5;++i)p.modes[i]={p.modeRow.x+i*mw,y,mw,28};
        y+=28+8;
    }
    else
    {
        const int mw=std::max(1,std::min(110,(deckW-8)/3));
        p.modeRow={(deckW-3*mw)/2,y,3*mw,60};
        for(int i=0;i<5;++i){const int row=i/3,col=i%3,count=row?2:3;const int x0=(deckW-count*mw)/2;p.modes[i]={x0+col*mw,y+(1-row)*32,mw,28};}
        y+=60+8;
    }
    // Lens chips.
    p.lensRow={(deckW-170)/2,y,170,40};
    for(int i=0;i<4;++i)p.lenses[i]={p.lensRow.x+8+i*40,y+3,34,34};
    if(deckW>=500){p.focusLabelled=true;p.focus={p.lensRow.x+p.lensRow.w+8,y,148,40};}
    y+=40;
    p.bottom={(w-deckW)/2,m,deckW,y};
    const int deckTop=p.bottom.y+p.bottom.h;

    // Tools.
    if(p.rail)
    {
        const int pitch=key+4,railTop=h-top-8;
        const int railX0=w-m;
        // The rail may run beside the deck when the deck leaves room for it.
        const bool clear=p.bottom.x+p.bottom.w+8<=railX0-(key+8);
        const int railBottom=clear?m:deckTop+8,avail=std::max(0,railTop-railBottom);
        const int columns=avail>=kTools*pitch+8?1:2,rows=(kTools+columns-1)/columns;
        const int railW=columns*(key+8),railH=rows*pitch+8;
        p.quick={w-m-railW,std::max(railBottom,railBottom+(avail-railH)/2),railW,railH};
        for(int i=0;i<kTools;++i){const int col=i/rows,row=i%rows;p.actions[i]={4+col*(key+8),railH-4-(row+1)*pitch+2,key,key};}
    }
    else
    {
        const int pitch=key+4,perRow=std::max(1,std::min(kTools,(w-2*m-8)/pitch)),rows=(kTools+perRow-1)/perRow;
        const int stripW=perRow*pitch+8,stripH=rows*pitch+8;
        p.quick={(w-stripW)/2,h-top-6-stripH,stripW,stripH};
        for(int i=0;i<kTools;++i){const int row=i/perRow,col=i%perRow;p.actions[i]={4+col*pitch+2,stripH-4-(row+1)*pitch+2,key,key};}
    }

    // Status pill above the deck, clear of the rail.
    const int statusW=p.rail?std::clamp(2*((p.quick.x-12)-w/2),120,520):std::max(1,std::min(520,w-2*m));
    p.status={(w-statusW)/2,deckTop+8,statusW,32};

    // Glass sheet for tool pages, beside the rail or under the strip.
    const int drawerY=p.status.y+p.status.h+8;
    if(p.rail){const int dw=std::clamp(p.quick.x-24,220,460);p.drawer={p.quick.x-12-dw,drawerY,dw,std::max(80,h-top-8-drawerY)};}
    else{const int dw=std::max(1,std::min(460,w-2*m));p.drawer={w-m-dw,drawerY,dw,std::max(80,p.quick.y-8-drawerY)};}
    p.drawerTitle={16,p.drawer.h-46,std::max(1,p.drawer.w-72),32};
    p.drawerClose={p.drawer.w-46,p.drawer.h-44,32,32};
    p.tabs={8,8,std::max(1,p.drawer.w-16),std::max(1,p.drawer.h-60)};

    // Gallery sheet.
    p.review={m,m,std::max(1,w-2*m),std::max(1,h-top-m-4)};
    const int rw=p.review.w,rh=p.review.h;const bool slim=rw<560;
    p.reviewTitle={20,rh-46,std::max(1,rw-40),30};
    const int cols=slim?2:4,aw=std::max(1,(rw-40-(cols-1)*10)/cols);
    for(int i=0;i<4;++i){const int col=i%cols,row=i/cols;p.reviewActions[i]={20+col*(aw+10),18+(slim?(1-row)*48:0),aw,40};}
    const int actionsTop=slim?106:58;
    for(int i=0;i<4;++i){const int col=i%cols,row=i/cols;p.reviewOptions[i]={20+col*(aw+10),actionsTop+12+(slim?(1-row)*36:0),aw,28};}
    const int optionsTop=actionsTop+12+(slim?64:28);
    p.folder={20,optionsTop+6,std::max(1,rw-40),20};
    const int strip=std::clamp(rh/8,48,88);
    p.filmstrip={20,p.folder.y+p.folder.h+10,std::max(1,rw-40),strip};
    const int surfaceY=p.filmstrip.y+strip+10;
    p.reviewSurface={20,surfaceY,std::max(1,rw-40),std::max(1,p.reviewTitle.y-10-surfaceY)};
    return p;
}
}
