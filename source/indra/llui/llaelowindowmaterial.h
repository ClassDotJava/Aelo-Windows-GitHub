/** Local light and movement on the illustrated window masters. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "llaelocraftedlayout.h"

namespace AeloWindowMaterial
{
enum class Finish { Metal, Lamp, Water, Cloth, Leaves, Paper, Screen, Star };
struct Detail { float x,y,rx,ry; Finish finish; };
struct Pair { Detail first,second; };
using F=Finish;
// Coordinates are relative to each frame crop, including its transparent margin.
inline constexpr std::array details{
    Pair{{.104f,.164f,.051f,.050f,F::Lamp},{.887f,.937f,.063f,.038f,F::Metal}}, // Mecha: indicators and vent
    Pair{{.507f,.092f,.068f,.074f,F::Metal},{.048f,.225f,.050f,.152f,F::Metal}}, // Crimson: crown and gilt carving
    Pair{{.831f,.102f,.130f,.066f,F::Water},{.507f,.935f,.061f,.052f,F::Water}}, // Deep Current: octopus arms and inlaid shell
    Pair{{.102f,.177f,.103f,.119f,F::Cloth},{.495f,.121f,.075f,.065f,F::Metal}}, // Velvet Hour: curtain and masks
    Pair{{.144f,.164f,.079f,.086f,F::Leaves},{.936f,.160f,.052f,.082f,F::Water}}, // Glasshouse: cluster and leaded glass
    Pair{{.049f,.166f,.031f,.090f,F::Star},{.947f,.160f,.035f,.093f,F::Star}}, // Gothic Eclipse: two amethysts
    Pair{{.091f,.117f,.045f,.077f,F::Paper},{.036f,.725f,.024f,.043f,F::Metal}}, // Lo-Fi: headphone tab and notebook ring
    Pair{{.066f,.115f,.065f,.080f,F::Leaves},{.805f,.149f,.102f,.051f,F::Paper}}, // Sakura: blossom branch and mountain print
    Pair{{.042f,.448f,.041f,.262f,F::Cloth},{.156f,.120f,.101f,.080f,F::Cloth}}, // Velvet Senpai: bow tail and loops
    Pair{{.747f,.078f,.142f,.059f,F::Screen},{.578f,.934f,.106f,.051f,F::Screen}}, // Static Hearts: halftone face and film
    Pair{{.891f,.159f,.080f,.047f,F::Water},{.947f,.812f,.041f,.152f,F::Leaves}}, // Seaside: tide and seaweed
    Pair{{.070f,.133f,.060f,.098f,F::Leaves},{.513f,.947f,.056f,.042f,F::Leaves}}, // Cozy Breeze: flower and leaf sprig
    Pair{{.172f,.113f,.052f,.063f,F::Star},{.903f,.164f,.076f,.060f,F::Water}}, // Dreem: star and cloud
    Pair{{.154f,.101f,.097f,.073f,F::Star},{.511f,.961f,.068f,.033f,F::Metal}}, // Moonveil: moon and silver clasp
    Pair{{.100f,.140f,.045f,.058f,F::Lamp},{.868f,.113f,.079f,.068f,F::Screen}}, // Arcade: pixel ship and printed screen
    Pair{{.040f,.202f,.033f,.108f,F::Paper},{.801f,.132f,.113f,.059f,F::Lamp}}, // Paper District: folded corner and skyline
    Pair{{.208f,.073f,.049f,.055f,F::Lamp},{.836f,.186f,.048f,.033f,F::Lamp}}, // Kitty Hotline: ear and status LEDs
    Pair{{.707f,.135f,.085f,.073f,F::Metal},{.067f,.177f,.042f,.058f,F::Metal}}, // Chromaforge: prism and nickel bevel
    Pair{{.092f,.111f,.088f,.102f,F::Leaves},{.927f,.147f,.065f,.096f,F::Leaves}}, // Lumen Grove: leaves and blossoms
    Pair{{.796f,.143f,.090f,.071f,F::Metal},{.052f,.123f,.036f,.072f,F::Lamp}}, // Sunstone: astrolabe and amber corner
    Pair{{.086f,.041f,.027f,.040f,F::Metal},{.924f,.041f,.027f,.040f,F::Metal}}, // Ink: brass registration pins
    Pair{{.14f,.16f,.112f,.068f,F::Metal},{.895f,.715f,.073f,.092f,F::Metal}} // Koi: brass waves and dragonfly
};

inline bool flexible(F f){return f==F::Cloth || f==F::Leaves || f==F::Paper || f==F::Water;}

// Measured in the original, unscaled frame crops. Only these parts of the six
// illustrations receive a denser mesh. A slider, scrollbar or title is never a subject.
struct Bounds { float l,t,r,b; };
struct Subjects { Bounds first,second; };
inline Subjects subjects(int kind)
{
    switch(kind){
    case 4:  return {{73,20,219,111},{0,0,0,0}};             // hydrangea and its leafy stem
    case 11: return {{0,0,140,139},{420,361,574,419}};     // daisy branch, separate lower sprig
    case 12: return {{41,0,250,100},{790,365,985,459}};    // telescope barrel and clouds in the lower corner
    case 15: return {{0,0,111,95},{806,342,925,438}};     // loose ends of the orange folds
    case 17: return {{662,16,790,83},{0,0,0,0}};           // glass between two diagonal steel guides
    case 19: return {{854,30,904,73},{0,0,0,0}};           // little orbiting moon in the astrolabe
    default: return {};
    }
}
template<class Patch> bool touches(const Patch& p,Bounds b)
{return b.r>b.l && p.sx<b.r && p.sx+p.sw>b.l && p.sy<b.b && p.sy+p.sh>b.t;}

using Vector=AeloCrafted::Point;
inline float ramp(float t){t=std::clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);}
inline float oval(float x,float y,float cx,float cy,float rx,float ry)
{
    const float u=(x-cx)/rx,v=(y-cy)/ry;
    return ramp(1.f-u*u-v*v);
}
inline float capsule(float x,float y,Vector a,Vector b,float radius)
{
    const float dx=b.x-a.x,dy=b.y-a.y;
    const float t=std::clamp(((x-a.x)*dx+(y-a.y)*dy)/(dx*dx+dy*dy),0.f,1.f);
    return oval(x,y,a.x+t*dx,a.y+t*dy,radius,radius);
}
inline Vector turn(float x,float y,Vector pivot,float radians,float coverage)
{
    const float c=std::cos(radians)-1.f,s=std::sin(radians),u=x-pivot.x,v=y-pivot.y;
    return {(c*u-s*v)*coverage,(s*u+c*v)*coverage};
}
struct Beat
{
    float gust{},counter{},breath{};
    Beat()=default;
    explicit Beat(float p):gust(std::sin(3.f*p)+.14f*std::sin(5.f*p)),
        counter(std::sin(3.f*p-1.05f)),breath(std::sin(2.f*p+.4f)){}
};
inline Vector displacement(int kind,float x,float y,const Beat& beat)
{
    if(kind==4){
        // The stem is planted against the sill. The heavy flower and lighter side leaves
        // respond at different moments; the leadwork and brass screws remain absolutely still.
        const float head=std::max(oval(x,y,154,52,51,36),capsule(x,y,{133,109},{147,64},9));
        const float left=std::max(oval(x,y,108,83,29,17),oval(x,y,106,56,15,16));
        const float right=oval(x,y,184,91,34,17);
        const auto stem=turn(x,y,{134,109},.169f*beat.gust,head);
        const auto leaf=turn(x,y,{133,102},-.145f*beat.counter,left*(1.f-head));
        const auto tip=turn(x,y,{147,101},.15f*beat.counter,right*(1.f-head));
        return {stem.x+leaf.x+tip.x,stem.y+leaf.y+tip.y};
    }
    if(kind==11){
        if(y>350){const float mask=std::max({oval(x,y,493,389,13,27),oval(x,y,459,391,39,17),oval(x,y,530,391,41,17)});
            return turn(x,y,{495,409},.24f*beat.counter,mask);}
        const float crook=capsule(x,y,{43,85},{91,36},10);
        const float leaf=std::max({oval(x,y,95,37,43,29),oval(x,y,88,73,25,15),oval(x,y,53,113,17,20),oval(x,y,20,89,20,14)});
        const float flower=oval(x,y,58,42,29,27);
        auto d=turn(x,y,{42,86},.154f*beat.gust,std::max({flower,leaf,crook}));
        d.y-=flower*2.7f*beat.counter;
        return d;
    }
    if(kind==12){
        if(y>365){
            const float outer=oval(x,y,941,400,36,32),curl=oval(x,y,901,423,49,30);
            return {9.f*outer*beat.breath-5.f*curl*beat.counter,
                -6.5f*curl*beat.breath+4.f*outer*beat.counter};
        }
        // Track the sky with the telescope, hinging only the tube at the joint on the tripod.
        const float tube=std::max(capsule(x,y,{106,69},{181,24},14),oval(x,y,186,20,20,21));
        if(tube>0)return turn(x,y,{142,66},.205f*beat.breath,tube);
        const bool left=x<128;const float cx=left?82.f:221.f,cy=left?45.f:66.f;
        const float star=oval(x,y,cx,cy,27,32),pulse=.19f*(left?beat.counter:beat.gust);
        return {(x-cx)*star*pulse,(y-cy)*star*pulse};
    }
    if(kind==15){
        if(y<130){const float fold=capsule(x,y,{9,79},{57,27},23)*ramp((89.f-x)/68.f)*ramp((y-5.f)/42.f);
            return {8.f*beat.gust*fold,-11.f*beat.breath*fold};}
        const float fold=capsule(x,y,{837,423},{908,366},25)*ramp((907.f-x)/68.f);
        return {7.f*beat.counter*fold,-10.f*beat.gust*fold};
    }
    if(kind==17){
        // Slide the photographed spectrum along the optical insert. Its beveled lips and
        // the bolted outer plate stay registered, even on a narrow window.
        const float v=(y-20.f)/60.f,u=(x-(728.f-62.f*v))/57.f;
        if(u<=0||v<=0||u>=1||v>=1)return {};
        const float glass=std::sin(u*3.14159265f)*std::sin(v*3.14159265f);
        return {10.f*glass*beat.gust,-2.2f*glass*beat.counter};
    }
    if(kind==19){
        const float mask=oval(x,y,880,50,24,22);
        // Rotate the small moon and its satellite around their own inscribed epicycle.
        return turn(x,y,{880,50},.66f*beat.breath,mask);
    }
    return {};
}

inline bool hasInstruments(int kind){return kind==15||kind==17||kind==19;}

// Cut a small deformable area out of a fitted panel. A reading well can span
// hundreds of pixels; it still takes two triangles. Every boundary stays pinned.
template<class Patch,class Emit>
void subjectMesh(int kind,const Patch& p,Subjects moving,float phase,bool detailed,Emit emit)
{
    const auto cuts=[](float lo,float hi,float l0,float r0,float l1,float r1){
        std::array<float,6> points{lo,hi,std::clamp(l0,lo,hi),std::clamp(r0,lo,hi),
            std::clamp(l1,lo,hi),std::clamp(r1,lo,hi)};
        std::sort(points.begin(),points.end());return points;};
    const auto xs=cuts(p.sx,p.sx+p.sw,moving.first.l,moving.first.r,moving.second.l,moving.second.r);
    const auto ys=cuts(p.sy,p.sy+p.sh,moving.first.t,moving.first.b,moving.second.t,moving.second.b);
    const float scaleX=p.w/p.sw,scaleY=p.h/p.sh,pitch=detailed?5.f:8.f;
    // The leaves and folds narrow to a few pixels at their tips. Limit their
    // travel there so both triangles on a tip remain front-facing throughout the loop.
    const float travel=kind==4?.69f:kind==11?.62f:kind==12||kind==15?.65f:1.f;
    const Beat beat(phase);
    for(std::size_t j=1;j<ys.size();++j)for(std::size_t i=1;i<xs.size();++i){
        const float l=xs[i-1],r=xs[i],top=ys[j-1],b=ys[j];
        if(r-l<.001f||b-top<.001f)continue;
        const auto inside=[&](Bounds box){return l>=box.l&&r<=box.r&&top>=box.t&&b<=box.b;};
        const bool deform=inside(moving.first)||inside(moving.second);
        const int nx=deform?std::clamp(int(std::ceil((r-l)/pitch)),3,54):1;
        const int ny=deform?std::clamp(int(std::ceil((b-top)/pitch)),3,34):1;
        const auto point=[&](int col,int row){
            const float u=l+(r-l)*float(col)/float(nx),v=top+(b-top)*float(row)/float(ny);
            auto dx=0.f,dy=0.f;
            if(deform&&col&&row&&col<nx&&row<ny){
                const auto delta=displacement(kind,u,v,beat);
                const float mx=.65f*std::min(u-l,r-u),my=.65f*std::min(v-top,b-v);
                dx=travel*std::clamp(delta.x,-mx,mx);dy=travel*std::clamp(delta.y,-my,my);
            }
            return AeloCrafted::Vertex{p.x+(u-p.sx+dx)*scaleX,p.y+(v-p.sy+dy)*scaleY,u,v};
        };
        for(int row=0;row<ny;++row){
            auto a=point(0,row),d=point(0,row+1);
            for(int col=1;col<=nx;++col){const auto h=point(col,row),k=point(col,row+1);
                emit(a,h,k);emit(a,k,d);a=h;d=k;}
        }
    }
}

template<class Patch,class Emit>
void instrument(int kind,const Patch& patch,double seconds,Emit emit)
{
    using AeloCrafted::Tint;
    const auto contains=[&](float x,float y){return x>=patch.sx&&x<patch.sx+patch.sw&&y>=patch.sy&&y<patch.sy+patch.sh;};
    const auto map=[&](float x,float y){return Vector{patch.x+(x-patch.sx)*patch.w/patch.sw,patch.y+(y-patch.sy)*patch.h/patch.sh};};
    const auto scale=std::min(patch.w/patch.sw,patch.h/patch.sh);
    const float phase=float(std::fmod(seconds,12.))*.5235987756f;
    if(kind==15){
        // The light comes on behind each painted arch, leaving its printed mullions intact.
        constexpr std::array doors{Vector{731,84},Vector{740,84},Vector{750,84},Vector{779,72},Vector{806,88}};
        for(std::size_t i=0;i<doors.size();++i){const auto door=doors[i];if(!contains(door.x,door.y))continue;
            const float glow=ramp((std::sin(phase*2.f-float(i)*.75f)+.42f)/1.15f);
            const Tint warm{1.f,.70f,.28f,.87f*glow};
            const float hw=i==3?2.5f:2.f,h=i==3?4.f:5.5f;
            const auto a=map(door.x-hw,door.y-h),b=map(door.x+hw,door.y-h),c=map(door.x+hw,door.y+h),d=map(door.x-hw,door.y+h);
            AeloCrafted::triangle(a,b,c,warm,emit);AeloCrafted::triangle(a,c,d,warm,emit);
            AeloCrafted::triangle(a,map(door.x,door.y-h-2.f),b,warm,emit);}
    }else if(kind==17){
        if(!contains(725,49))return;
        // The reflected line separates into violet, cyan and gold within the angled glass.
        const float u=.50f+.34f*std::sin(phase*2.f);
        const auto glass=[&](float s,float t){return map(728.f-62.f*t+57.f*s,20.f+60.f*t);};
        constexpr std::array colors{Tint{.70f,.43f,1.f,.65f},Tint{.59f,.87f,1.f,.72f},Tint{1.f,.83f,.66f,.49f}};
        for(std::size_t i=0;i<colors.size();++i){const float mid=u+(float(i)-1.f)*.072f;
            const auto a=glass(mid-.028f,.06f),b=glass(mid+.027f,.06f),c=glass(mid+.044f,.94f),d=glass(mid-.045f,.94f);
            AeloCrafted::triangle(a,b,c,colors[i],emit);AeloCrafted::triangle(a,c,d,colors[i],emit);}
    }else if(kind==19){
        // The tracker follows the shallow projected brass orbit. Its tail fades in the direction of travel.
        const float sweep=phase*2.f;
        const auto trace=[&](float t){const float u=std::sin(t)*.86f;return Vector{795.f+117.f*u,24.f+54.f*u*u};};
        const auto bead=trace(sweep);if(!contains(bead.x,bead.y))return;
        for(int n=9;n>0;--n){const auto a=trace(sweep-.023f*float(n)),b=trace(sweep-.023f*float(n-1));
            AeloCrafted::line(map(a.x,a.y),map(b.x,b.y),std::max(.85f,3.f*scale),{1.f,.66f,.16f,1.f-float(n)/10.f},emit);}
        const auto center=map(bead.x,bead.y);
        AeloCrafted::halo(center,std::max(2.f,10.f*scale),{1.f,.60f,.12f,.8f},emit);
        AeloCrafted::halo(center,std::max(1.2f,4.8f*scale),{1.f,.96f,.70f,1.f},emit);
    }
}

struct Sample { float x,y,u,v,opacity; };
template<class Patch,class Emit>
void reflection(const Patch& patch,float x,float y,float rx,float ry,float gain,Emit& emit)
{
    const float l=std::max(x-rx,patch.sx),r=std::min(x+rx,patch.sx+patch.sw);
    const float top=std::max(y-ry,patch.sy),bottom=std::min(y+ry,patch.sy+patch.sh);
    if(l>=r || top>=bottom || gain<=0.f)return;
    const auto vertex=[&](int col,int row){
        const float u=l+(r-l)*float(col)/4.f,v=top+(bottom-top)*float(row)/4.f;
        const float nx=(u-x)/rx,ny=(v-y)/ry;
        const float weight=std::max(0.f,1.f-nx*nx-ny*ny);
        return Sample{patch.x+patch.w*(u-patch.sx)/patch.sw,patch.y+patch.h*(v-patch.sy)/patch.sh,u,v,gain*weight*weight};
    };
    for(int row=0;row<4;++row)for(int col=0;col<4;++col){
        const auto a=vertex(col,row),b=vertex(col+1,row),c=vertex(col+1,row+1),d=vertex(col,row+1);
        emit(a,b,c);emit(a,c,d);
    }
}
template<class Patch,class Emit>
void light(int kind,float sw,float sh,const Patch& patch,double seconds,Emit emit)
{
    const auto& pair=details[std::size_t(kind)];
    const float phase=float(std::fmod(seconds,12.))*0.523598776f;
    if(kind==4){
        // Uneven sunlight through the three separate lower greenhouse panes.
        // The bronze mullions, corner screw and painted border stay fixed.
        constexpr std::array panes{Vector{942,426},Vector{970,416},Vector{995,398}};
        for(std::size_t i=0;i<panes.size();++i){
            const float sunlight=ramp(.44f+.63f*std::sin(phase*3.f-float(i)));
            reflection(patch,panes[i].x,panes[i].y,11.f,10.f,.94f*sunlight,emit);
        }
    }else if(kind==17){
        // The polished lower lip receives the reflected spectrum from the upper prism.
        reflection(patch,875.f+91.f*std::sin(phase*2.f),416.f,43.f,7.f,.88f,emit);
    }else if(kind==19){
        // Solar glint passing through the copper seam and onto its bottom elbow.
        reflection(patch,911.f+86.f*std::sin(phase*2.f-.35f),413.f,35.f,5.f,1.24f,emit);
    }
    for(const auto* d:{&pair.first,&pair.second})
    {
        const float beat=phase+float(kind)*.53f+(d==&pair.first?0.f:1.8f);
        float x=d->x,y=d->y,rx=d->rx,ry=d->ry,gain=0.f;
        switch(d->finish)
        {
        case F::Metal: x+=rx*.68f*std::sin(beat);rx*=.30f;gain=.61f;break;
        case F::Water: x+=rx*.48f*std::sin(2.f*beat);y+=ry*.24f*std::cos(beat);rx*=.52f;ry*=.49f;gain=.46f;break;
        case F::Cloth: x+=rx*.37f*std::sin(beat);rx*=.55f;gain=.19f+.14f*std::cos(2.f*beat);break;
        case F::Leaves: x+=rx*.32f*std::sin(beat);ry*=.65f;gain=.16f+.14f*std::sin(2.f*beat);break;
        case F::Paper: y+=ry*.36f*std::cos(beat);ry*=.42f;gain=.14f+.10f*std::sin(beat);break;
        case F::Lamp: x+=rx*.56f*std::sin(beat);rx*=.48f;gain=.35f+.32f*std::cos(3.f*beat);break;
        case F::Screen: y+=ry*.72f*std::sin(2.f*beat);ry*=.29f;gain=.34f+.20f*std::sin(beat);break;
        case F::Star: rx*=.66f;gain=.29f+.28f*std::cos(2.f*beat);break;
        }
        reflection(patch,x*sw,y*sh,rx*sw,ry*sh,gain,emit);
    }
}
}
