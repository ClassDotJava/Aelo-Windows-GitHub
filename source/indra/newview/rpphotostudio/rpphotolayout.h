/** Responsive native camera chrome; no SDK or renderer dependency. LGPL-2.1-only.
 * Rects are {x, y-from-bottom, width, height}. Root-level parts are relative to
 * the Studio surface; children are relative to the part that contains them.
 *
 * Photo mode: the picture fills the window and smoked glass floats over its
 * edges. Exit and the place top left, quick keys top right, and short messages
 * between them. The camera sits in the middle of the foot: the five ways to
 * shoot over the lens dial, the shutter and the last photos. Looks run on film
 * to its left, the tools stand down the left side, and their page has the whole
 * right side. Small windows stack the same parts. */
#pragma once
#include <algorithm>
#include <array>
namespace RPPhotoStudio
{
struct Rect {int x=0,y=0,w=0,h=0;};
constexpr int kTools=8;
constexpr int kModes=5;
constexpr int kQuick=8;
struct Layout
{
    bool compact=false,narrow=false,rail=false,labelled=false;
    // Top: exit and place, ways to shoot, quick keys.
    Rect title,exit,modeBar,quickBar;
    std::array<Rect,kModes> modes{};
    std::array<Rect,kQuick> quicks{};
    // Tools: a rail at the left, or a strip above the film.
    Rect tools;std::array<Rect,kTools> actions{};
    // Looks on a strip of film; no height when the window is too short for it.
    Rect film;
    // Lens dial, shutter and last photos.
    Rect bottom,dial,shutter,gallery;
    // Short status messages float above the film.
    Rect status;
    // Glass sheet for every tool's page.
    Rect drawer,drawerTitle,drawerClose,tabs;
    // Gallery: large photo, this session's filmstrip, save options and actions.
    Rect review,reviewTitle,reviewVault,reviewSurface,filmstrip,folder;
    std::array<Rect,4> reviewOptions{};
    std::array<Rect,4> reviewActions{};
};
// classic: an older, wider page is open in the drawer.
inline Layout layout(int w,int h,bool classic=false)
{
    Layout p;if(w<1||h<1)return p;
    p.compact=w<1040||h<600;p.narrow=w<650;p.rail=!p.compact;p.labelled=false;
    const int m=p.narrow?10:16,top=h-m;

    // Quick keys, then whatever is left of the top for exit and place.
    const int key=std::clamp((w-2*m-46-8-12)/kQuick,30,42),quickW=kQuick*key+12;
    p.quickBar={w-m-quickW,top-44,quickW,44};
    for(int i=0;i<kQuick;++i)p.quicks[size_t(i)]={6+i*key,3,key,38};
    const int barW=std::min(358,w-2*m),seg=(barW-8)/kModes;
    constexpr int deckH=108,statusH=32;
    int below;
    if(p.rail)
    {
        // The place leaves the middle of the top free for short messages.
        p.title={m,top-46,std::max(46,std::min(270,p.quickBar.x-m-12-144)),46};
        below=top-46;
    }
    else
    {
        p.title={m,top-46,std::max(46,std::min(270,p.quickBar.x-m-8)),46};
        p.modeBar={(w-barW)/2,top-46-8-40,barW,40};
        below=p.modeBar.y;
    }
    p.exit={6,6,34,34};

    // The camera: shutter in the middle, the ways to shoot right above it.
    int above;
    if(p.rail)
    {
        p.bottom={(w-barW)/2,m,barW,deckH};
        p.dial={16,12,84,84};p.shutter={(barW-84)/2,12,84,84};p.gallery={barW-16-72,12,72,84};
        p.modeBar={(w-barW)/2,m+deckH+8,barW,40};
        // Looks on film, from the edge up to the camera.
        p.film={m,m,std::min(1100,p.bottom.x-12-m),deckH};
        above=m+deckH;
    }
    else
    {
        const int deckW=std::min(336,w-2*m);
        p.bottom={(w-deckW)/2,m,deckW,100};
        p.dial={10,8,84,84};p.shutter={(deckW-76)/2,12,76,76};p.gallery={deckW-12-64,12,64,76};
        above=m+100;
        if(h>=620){p.film={m,above+8,w-2*m,88};above+=8+88;}
    }
    for(int i=0;i<kModes;++i)p.modes[size_t(i)]={4+i*seg,4,seg,p.modeBar.h-8};

    // Tools.
    if(p.rail)
    {
        const int space=below-10-(above+10),item=std::clamp((space-12)/kTools,34,58);
        p.labelled=item>=46;
        const int railW=p.labelled?74:54,railH=item*kTools+12;
        p.tools={m,above+10+std::max(0,(space-railH)/2),railW,railH};
        for(int i=0;i<kTools;++i)p.actions[size_t(i)]={6,railH-6-(i+1)*item+1,railW-12,item-2};
    }
    else
    {
        // The narrowest windows have no room for a gap between the keys.
        const int pitch=std::min(52,(w-2*m-8)/kTools),gap=pitch<38?0:1,stripW=pitch*kTools+8;
        p.tools={(w-stripW)/2,above+8,stripW,48};above+=8+48;
        for(int i=0;i<kTools;++i)p.actions[size_t(i)]={4+i*pitch+gap,4,pitch-2*gap,40};
    }

    // Glass sheet for the tools' pages.
    const int sheetW=std::min(classic?432:348,w-2*m);
    if(p.rail)
    {
        // The page takes the whole side where it clears the camera, and stops above it where it does not.
        const int sheetX=w-m-sheetW,foot=sheetX>=p.bottom.x+p.bottom.w+12?m:p.modeBar.y+p.modeBar.h+10;
        p.drawer={sheetX,foot,sheetW,std::max(80,p.quickBar.y-10-foot)};
        const int from=p.title.x+p.title.w+12,to=p.quickBar.x-12,sw=std::clamp(to-from,120,520);
        p.status={std::clamp((w-sw)/2,from,std::max(from,to-sw)),top-44+(44-statusH)/2,sw,statusH};
    }
    else
    {
        const int sw=std::max(1,std::min(520,w-2*m));
        p.status={(w-sw)/2,above+8,sw,statusH};
        const int y=p.status.y+statusH+8;
        p.drawer={w-m-sheetW,y,sheetW,std::max(80,below-8-y)};
    }
    p.drawerTitle={18,p.drawer.h-46,std::max(1,p.drawer.w-76),32};
    p.drawerClose={p.drawer.w-48,p.drawer.h-46,34,34};
    p.tabs={8,8,std::max(1,p.drawer.w-16),std::max(1,p.drawer.h-60)};

    // Gallery sheet.
    p.review={m,m,std::max(1,w-2*m),std::max(1,top-46-10-m)};
    const int rw=p.review.w,rh=p.review.h;const bool slim=rw<560;
    const int vaultW=slim?108:136;
    p.reviewVault={rw-20-vaultW,rh-46,vaultW,30};
    p.reviewTitle={20,rh-46,std::max(1,p.reviewVault.x-32),30};
    const int cols=slim?2:4,aw=std::max(1,(rw-40-(cols-1)*10)/cols);
    for(int i=0;i<4;++i){const int col=i%cols,row=i/cols;p.reviewActions[size_t(i)]={20+col*(aw+10),18+(slim?(1-row)*48:0),aw,40};}
    const int actionsTop=slim?106:58;
    for(int i=0;i<4;++i){const int col=i%cols,row=i/cols;p.reviewOptions[size_t(i)]={20+col*(aw+10),actionsTop+12+(slim?(1-row)*36:0),aw,28};}
    const int optionsTop=actionsTop+12+(slim?64:28);
    p.folder={20,optionsTop+6,std::max(1,rw-40),20};
    const int strip=std::clamp(rh/8,48,88);
    p.filmstrip={20,p.folder.y+p.folder.h+10,std::max(1,rw-40),strip};
    const int surfaceY=p.filmstrip.y+strip+10;
    p.reviewSurface={20,surfaceY,std::max(1,rw-40),std::max(1,p.reviewTitle.y-10-surfaceY)};
    return p;
}

// The lens dial has two parts: the middle sets the lens, and the ring round it
// turns the camera itself.
enum class DialPart {None,Lens,Ring};
inline DialPart dialPart(int dx,int dy,int radius)
{
    const int away=dx*dx+dy*dy,lens=radius*2/3,ring=radius+9;
    return away<=lens*lens?DialPart::Lens:away<=ring*ring?DialPart::Ring:DialPart::None;
}
// A drag from the ring, as an angle: about 130 points for a quarter turn.
inline float dialTurn(int points){return float(points)*.012f;}
// Tilt moves in steps of five degrees, as far as a picture lying on its side.
inline float dialTilt(float degrees,int steps)
{
    if(!(degrees>=-360.f&&degrees<=360.f))degrees=0.f;
    const float to=float(int(degrees/5.f+(degrees<0.f?-.5f:.5f))+steps)*5.f;
    return std::clamp(to,-90.f,90.f);
}
}
