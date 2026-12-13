/** Measured artwork and live controls for premium three-part headers. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include "llaeloreferencematerials.h"

namespace AeloReferenceHeader
{
enum class Role { Account, Place, Alerts };
struct Rect {
    int left,top,right,bottom;
    constexpr int width() const { return right-left; }
    constexpr int height() const { return bottom-top; }
};
struct Fit { Rect primary{}, secondary{}, search{}, compass{}, portrait{}; };
struct Band { int left,right; };
struct Crest { int left,peak,right,depth; };
struct Card {
    Rect source,atlas; int cutLeft,cutRight; Fit wells; int gleamX,gleamY,gleamRadius;
    std::array<Band,5> fixed{}; // Printed glyphs or ornaments between the illustrated ends.
    int fieldSpan=0; // Optional width reserved in the live Place inlay.
    int trimPeriod=0; // Length of a complete repeat in the clear material, in atlas pixels.
    Crest crest{};
    int rigidWidth() const {
        int result=cutLeft+atlas.width()-cutRight;
        for(const auto b:fixed) {
            if(b.right==0)break;
            result+=b.right-b.left;
        }
        return result;
    }
};
struct Theme {
    const char* id; const char* file; int atlasWidth,atlasHeight;
    std::uint32_t ink,searchInk;
    std::array<Card,3> cards;
    std::array<Rect,3> painted; // Card-local pixels that actually contribute visible artwork.
};
#include "llaeloreferenceheaders.inc"
#include "llaelolegacyreferenceheaders.inc"
inline const Theme* active=nullptr;
inline bool animateContent=false;
inline constexpr std::string_view koiGarden="koi_garden";

inline const Theme* find(std::string_view id)
{
    for (const auto& theme:themes) if (theme.id==id) return &theme;
    for (const auto& theme:legacyThemes) if (theme.id==id) return &theme;
    return nullptr;
}
inline const Card& card(const Theme& theme,Role role) { return theme.cards[static_cast<std::size_t>(role)]; }

// Square samples on the four header atlases that predate the dedicated
// instrument textures. Orbit sets one into the circular mount beside the bearing.
inline constexpr Rect orbitMotif(std::string_view id)
{
    if(id==koiGarden)       return {57,14,167,124};      // the gilded portrait pond
    if(id=="pixel_blush")   return {48,26,136,114};      // handheld mascot
    if(id=="contact_sheet") return {1074,36,1178,140};   // printed compass
    if(id=="sample_room")   return {352,12,416,76};      // tailor's pin
    if(id=="night_service") return {200,10,264,74};      // station signal
    return {};
}

struct Axis {
    float width,start,end,sourceWidth,cutLeft,cutRight,rigidScale,fillScale;
    const std::array<Band,5>& fixed;
    float position(float x) const {
        if (x<=cutLeft) return x*start/cutLeft;
        if (x<cutRight) {
            float rigid=0;
            for(const auto b:fixed) {
                if(b.right==0 || x<=b.left)break;
                rigid+=std::min(x,float(b.right))-b.left;
            }
            return start+rigid*rigidScale+(x-cutLeft-rigid)*fillScale;
        }
        return end+(x-cutRight)*(width-end)/(sourceWidth-cutRight);
    }
};
inline float capShare(const Card& c)
{
    return std::max(.66f,float(c.rigidWidth())/float(c.atlas.width()));
}
inline Axis axis(const Card& c,int width,int height)
{
    const float w=float(std::max(0,width)), original=float(c.atlas.width());
    const float left=float(c.cutLeft),right=float(c.cutRight);
    // Narrow windows reserve a central reading area while retaining both
    // illustrated ends. At the reference aspect every source pixel is 1:1.
    const float rigid=float(c.rigidWidth());
    float scale=std::min(float(std::max(0,height))/float(c.atlas.height()),w*capShare(c)/rigid);
    if (c.fieldSpan>0 && w>c.fieldSpan && original>c.wells.search.width())
        scale=std::min(scale,(w-c.fieldSpan)/(original-c.wells.search.width()));
    return {w,left*scale,w-(original-right)*scale,original,left,right,scale,(w-rigid*scale)/(original-rigid),c.fixed};
}
inline Fit layout(const Theme& theme,Role role,int width,int height)
{
    const auto& c=card(theme,role);
    const Axis fit=axis(c,width,height);
    const auto map=[&](Rect r)->Rect {
        if(r.width()<=0 || r.height()<=0 || width<=0 || height<=0) return {};
        const float sy=float(height)/float(c.atlas.height());
        return {int(std::lround(fit.position(float(r.left)))),int(std::lround(float(r.top)*sy)),
                int(std::lround(fit.position(float(r.right)))),int(std::lround(float(r.bottom)*sy))};
    };
    return {map(c.wells.primary), map(c.wells.secondary), map(c.wells.search), map(c.wells.compass),map(c.wells.portrait)};
}
inline Rect haloFootprint(int viewportWidth,int viewportHeight,float scale=1.f)
{
    if(viewportWidth<32 || viewportHeight<32)return {};
    scale=std::isfinite(scale)?std::clamp(scale,.65f,1.30f):1.f;
    const int mediumHeight=std::clamp(std::min(viewportHeight/10,viewportWidth/12),54,100);
    const int mediumWidth=std::clamp(int(std::lround(.76*viewportWidth)),900,1440);
    // Even the smallest illustrated card has two live lines of type.
    const int height=std::min(viewportHeight*3/4,std::max(46,int(std::lround(.90f*mediumHeight*scale))));
    // Keep room for the largest artwork's soft edge even when the slider is at maximum.
    const int sideMargin=std::min(viewportWidth/10,5+int(std::ceil(.36f*mediumHeight)));
    const int width=std::min(viewportWidth-2*sideMargin,int(std::lround(mediumWidth*scale)));
    const int left=(viewportWidth-width)/2,top=3+int(std::ceil(.11f*height));
    return {left,top,left+width,top+height};
}
inline std::array<Rect,3> haloCards(const Theme& theme,int viewportWidth,int viewportHeight,float scale=1.f)
{
    std::array<Rect,3> boxes{};
    const Rect target=haloFootprint(viewportWidth,viewportHeight,scale);
    if(target.width()<=0 || target.height()<=0)return boxes;
    const auto originalInk=[&](std::size_t i){
        const auto p=theme.painted[i],s=theme.cards[i].source;
        return Rect{s.left+p.left,s.top+p.top,s.left+p.right,s.top+p.bottom};
    };
    Rect extent=originalInk(0);
    for(std::size_t i=1;i<boxes.size();++i){
        const Rect r=originalInk(i);
        extent={std::min(extent.left,r.left),std::min(extent.top,r.top),
                std::max(extent.right,r.right),std::max(extent.bottom,r.bottom)};
    }
    const float sx=float(target.width())/extent.width(),sy=float(target.height())/extent.height();
    const auto x=[&](int v){return target.left+int(std::lround((v-extent.left)*sx));};
    const auto y=[&](int v){return target.top+int(std::lround((v-extent.top)*sy));};
    for(std::size_t i=0;i<boxes.size();++i){
        const auto& c=theme.cards[i];
        const Rect ink=originalInk(i),p=theme.painted[i];
        const int left=x(ink.left),right=x(ink.right),top=y(c.source.top),bottom=y(c.source.bottom);
        const int leftPad=p.left,rightPad=c.atlas.width()-p.right;
        const int caps=c.rigidWidth();
        // Invert axis() for the two transparent gutters. This keeps an end cap's
        // original aspect even when a narrow viewport compresses the middle band.
        const float share=capShare(c);
        const float capScale=std::min(float(bottom-top)/c.atlas.height(),
                                      float(right-left)*share/(caps-(leftPad+rightPad)*share));
        boxes[i]={left-int(std::lround(leftPad*capScale)),top,
                  right+int(std::lround(rightPad*capScale)),bottom};
    }
    return boxes;
}
inline Rect paintedBounds(const Theme& theme,std::size_t i,Rect box)
{
    const auto& c=theme.cards[i];
    const auto p=theme.painted[i];
    const auto fit=axis(c,box.width(),box.height());
    const auto x=[&](int v){return box.left+int(std::lround(fit.position(float(v))));};
    const auto y=[&](int v){return box.top+int(std::lround(float(v)*box.height()/c.atlas.height()));};
    return {x(p.left),y(p.top),x(p.right),y(p.bottom)};
}
// Emit atlas pixels and destination pixels in top-down coordinates. Keeping
// full-height strips preserves the silhouette and the original transparent edge.
template<class Emit> void strips(const Theme& theme,Role role,int width,int height,Emit emit)
{
    if(width<=0 || height<=0)return;
    const auto& c=card(theme,role);
    const Axis fit=axis(c,width,height);
    float previous=0.f,left=0.f;
    const auto sliceTo=[&](float u,bool clear=false){
        const float right=fit.position(u);
        // Extend the unprinted rail by whole bulbs, film perforations or
        // lace scallops. Keep all lettering, end pieces and emblems unique.
        if(clear && c.trimPeriod>0 && u>previous && right>left && fit.rigidScale>0.f)
        {
            const float pitch=float(c.trimPeriod);
            const int sourceCount=std::max(1,int(std::lround((u-previous)/pitch)));
            const int count=std::clamp(int(std::lround((right-left)/(fit.rigidScale*pitch))),1,64);
            for(int n=0;n<count;)
            {
                const int span=std::min(sourceCount,count-n);
                const float a=left+(right-left)*float(n)/count;
                const float z=left+(right-left)*float(n+span)/count;
                const float end=previous+(u-previous)*float(span)/sourceCount;
                emit(a,z,c.atlas.left+previous,c.atlas.left+end,float(c.atlas.top),float(c.atlas.bottom));
                n+=span;
            }
        }
        else if(right>left)emit(left,right,c.atlas.left+previous,c.atlas.left+u,float(c.atlas.top),float(c.atlas.bottom));
        previous=u;left=right;
    };
    sliceTo(fit.cutLeft);
    for(const auto b:c.fixed){
        if(b.right==0)break;
        sliceTo(float(b.left),true);sliceTo(float(b.right));
    }
    sliceTo(fit.cutRight,true);sliceTo(fit.sourceWidth);
}
struct Vertex { float x,y,u,v,opacity; };
// Free ends on the original masthead painting. The two sides of each region
// stay attached to the frame; its center travels with the petal, fold or cloud.
struct Bend { float left,center,right,top,bottom,travel; };
inline Bend ornament(const Theme& theme,Role role)
{
    const std::string_view id=theme.id;
    const auto i=static_cast<unsigned>(role);
    if(id=="cozy_breeze"){
        constexpr Bend b[]={{.005f,.090f,.196f,.04f,.96f,.130f},{.008f,.057f,.102f,.08f,.92f,.085f},{.807f,.909f,.996f,.20f,.97f,-.135f}};
        return b[i]; // flowers around the portrait, ribbon tail, sprays beside alerts
    }
    if(id=="glasshouse"){
        constexpr Bend b[]={{.000f,.072f,.158f,.12f,.87f,.150f},{},{.742f,.872f,.997f,.10f,.96f,-.155f}};
        return b[i]; // leafy sprigs on the two outer panels; the iron canopy is rigid
    }
    if(id=="dreem"){
        constexpr Bend b[]={{.005f,.120f,.292f,.56f,.98f,.132f},{.713f,.780f,.842f,.64f,.98f,-.09f},{.720f,.861f,.994f,.49f,.97f,-.155f}};
        return b[i]; // the lower banks of lilac clouds roll beneath the fixed stars
    }
    if(id=="paper_district"){
        constexpr Bend b[]={{.756f,.864f,.986f,.28f,.98f,-.11f},{.012f,.049f,.100f,.20f,.96f,.095f},{.672f,.738f,.818f,.45f,.99f,-.11f}};
        return b[i]; // cut-paper leaves and the folded outer corner of the map
    }
    if(id==koiGarden){
        // Hold the edge trim in place. Only the outer petals on the two lotus
        // blooms move. Both start beyond the widest live text well.
        constexpr Bend b[]={{.767f,.858f,.953f,.325f,.759f,.063f},{},{.707f,.816f,.939f,.275f,.850f,-.076f}};
        return b[i];
    }
    return {};
}
inline constexpr std::array<float,6> bendWeights{0.f,.66f,1.f,.78f,.40f,0.f};
inline float bendTravel(Bend b,Role role,double seconds)
{
    const float phase=float(std::fmod(seconds,12.))*.5235987756f+float(role)*1.22f;
    return b.travel*(.76f*std::sin(3.f*phase)+.24f*std::sin(5.f*phase));
}
template<class Emit> void geometry(const Theme& theme,Role role,int width,int height,double seconds,bool motion,Emit emit,
                                   int landscape=-1)
{
    if(width<=0||height<=0)return;
    const auto& c=card(theme,role);
    const auto b=motion?ornament(theme,role):Bend{};
    const auto quad=[&](Vertex a,Vertex d,Vertex e,Vertex f){emit(a,d,e);emit(a,e,f);};
    if(motion && landscape>=0 && role==Role::Place && std::string_view(theme.id)=="ink_mischief")
    {
        // A postcard slides into register on arrival. Move the sun and island
        // together, easing into the sky before the pin and live place name.
        const float t=std::clamp(float(landscape)/12.f,0.f,1.f);
        const float travel=-14.f*(1.f-t)*(1.f-t);
        const auto fit=axis(c,width,height);
        const float w=float(c.atlas.width()), h=float(c.atlas.height());
        const auto x=[&](float v){return (v-c.source.left)*w/float(c.source.width());};
        const auto y=[&](float v){return (v-c.source.top)*h/float(c.source.height());};
        const float l=x(466),r=x(726),top=y(24),bottom=y(104);
        const auto sample=[&](float u,float v){
            const float wx=std::clamp(std::min(u-l,r-u)/(x(486)-l),0.f,1.f);
            const float wy=std::clamp(std::min(v-top,bottom-v)/(y(31)-top),0.f,1.f);
            return Vertex{fit.position(u+wx*wy*travel),v*float(height)/h,c.atlas.left+u,c.atlas.top+v,1.f};
        };
        const std::array<float,6> rows{0.f,top,y(31),y(97),bottom,h};
        strips(theme,role,width,height,[&](float,float,float u,float v,float,float){
            const float a=u-c.atlas.left,z=v-c.atlas.left;
            float from=a;
            for(float to:{l,x(486),x(706),r,z})
            {
                if(to<=from || to>z)continue;
                for(std::size_t i=1;i<rows.size();++i)
                    quad(sample(from,rows[i-1]),sample(from,rows[i]),sample(to,rows[i]),sample(to,rows[i-1]));
                from=to;
            }
        });
        return;
    }
    if(b.travel==0.f){
        strips(theme,role,width,height,[&](float l,float r,float u,float v,float top,float bottom){
            const float h=float(height);
            // Some approved silhouettes run flush against the top of the
            // source sheet. Give the top seam its natural arc without dropping
            // any texels, moving the reading well or exceeding the card bounds.
            const auto edge=c.crest;
            const float a=float(c.atlas.left+edge.left), z=float(c.atlas.left+edge.right);
            if (edge.depth>0 && u<a && z<v)
            {
                const float peak=float(c.atlas.left+edge.peak);
                const float shoulder=float(edge.depth);
                const float sy=h/(bottom-top), seam=shoulder*3.f;
                const auto point=[&](float s,float y,float inset) {
                    return Vertex{l+(s-u)*(r-l)/(v-u),(y+inset)*sy,s,top+y,1.f};
                };
                float prev=u,drop=0.f;
                const auto panel=[&](float s,float inset){
                    quad(point(prev,0,drop),point(prev,seam,0),point(s,seam,0),point(s,0,inset));
                    prev=s;drop=inset;
                };
                panel(std::max(u,a-2.f*shoulder),0.f);
                for (int n=-5;n<=5;++n)
                {
                    const float t=float(n)/5.f;
                    panel(peak+t*(t<0?peak-a:z-peak),shoulder*t*t);
                }
                panel(std::min(v,z+2.f*shoulder),0.f);
                panel(v,0.f);
                quad(point(u,seam,0),{l,h,u,bottom,1},{r,h,v,bottom,1},point(v,seam,0));
                return;
            }
            quad({l,0,u,top,1},{l,h,u,bottom,1},{r,h,v,bottom,1},{r,0,v,top,1});});
        return;
    }
    const auto fit=axis(c,width,height);
    const float w=fit.sourceWidth,h=float(c.atlas.height());
    const float l=w*b.left,mid=w*b.center,r=w*b.right,top=h*b.top,bottom=h*b.bottom;
    const float travel=std::clamp(bendTravel(b,role,seconds)*h,-.52f*(mid-l),.52f*(r-mid));
    std::array<float,7> xs{0.f,fit.cutLeft,fit.cutRight,w,l,mid,r};
    std::sort(xs.begin(),xs.end());
    const auto row=[&](float y,float weight,float x){
        const float influence=std::clamp(x<=mid?(x-l)/(mid-l):(r-x)/(r-mid),0.f,1.f);
        return Vertex{fit.position(x+weight*travel*influence),y*float(height)/h,c.atlas.left+x,c.atlas.top+y,1.f};
    };
    for(std::size_t i=1;i<xs.size();++i){
        const float x0=xs[i-1],x1=xs[i];
        if(x1<=x0)continue;
        const auto band=[&](float a,float z,float p,float q){
            quad(row(a,p,x0),row(z,q,x0),row(z,q,x1),row(a,p,x1));};
        if(x1<=l || x0>=r){band(0,h,0,0);continue;}
        band(0,top,0,0);
        constexpr float steps=float(bendWeights.size()-1);
        for(std::size_t n=1;n<bendWeights.size();++n)
            band(top+(bottom-top)*float(n-1)/steps,top+(bottom-top)*float(n)/steps,bendWeights[n-1],bendWeights[n]);
        band(bottom,h,0,0);
    }
}
// Moving subjects occupy their own cells below the three stationary cards.
// Project their anchors through the *fitted* instrument plate, so a longer
// control well never stretches the swimming fish, pointer or drifting petals.
template<class Emit> void garden(const Theme& theme,Role role,int width,int height,double seconds,
                                 float heading,bool motion,bool ripples,bool petals,Emit emit)
{
    if (width<=0 || height<=0 || std::string_view(theme.id)!=koiGarden) return;
    const Card& c=card(theme,role);
    const auto mapping=axis(c,width,height);
    const float sy=float(height)/c.atlas.height(),sx=mapping.rigidScale;
    const float phase=motion?float(std::fmod(seconds,12.))*.5235987756f:0.f;
    const auto x=[&](float px){return mapping.position(px-c.source.left);};
    const auto y=[&](float py){return sy*(py-c.source.top);};
    const auto panel=[&](auto a,auto b,auto d,auto e){emit(a,b,d);emit(a,d,e);};
    const auto cell=[&](Rect uv,float cx,float cy,float w,float h,float angle,float opacity) {
        const float co=std::cos(angle),sn=std::sin(angle);
        const auto point=[&](float a,float b) {
            return Vertex{cx+a*w*co-b*h*sn,cy+a*w*sn+b*h*co,
                uv.left+(a+.5f)*uv.width(),uv.top+(b+.5f)*uv.height(),opacity};
        };
        panel(point(-.5f,-.5f),point(-.5f,.5f),point(.5f,.5f),point(.5f,-.5f));
    };
    const auto ring=[&](float cx,float cy,float size,float progress) {
        if(!motion || !ripples)return;
        const float u=progress-std::floor(progress);
        const float diameter=size*(.23f+.75f*u);
        cell({428,164,504,204},cx,cy,diameter,.42f*diameter,0.f,.7f*std::sin(3.14159265f*u));
    };
    if(role==Role::Account && motion)
    {
        // The original curled fish makes two circuits of its portrait pond.
        // Its head holds course while the caudal fin sweeps side to side.
        const float cx=x(178.f),cy=y(65.5f);
        cell({4,164,112,272},cx,cy,108.f*sx,108.f*sy,0.f,1.f);
        const float spin=-2.f*phase+.09f*std::sin(4.f*phase);
        const float co=std::cos(spin),sn=std::sin(spin);
        const float flick=4.7f*std::sin(19.f*phase);
        const auto point=[&](float a,float b) {
            const float tail=std::clamp((37.f-b)/37.f,0.f,1.f);
            const float u=(a-54.f)*.88f+tail*tail*flick;
            const float v=(b-53.f)*.88f;
            return Vertex{cx+sx*(co*u-sn*v),cy+sy*(sn*u+co*v),120.f+a,164.f+b,1.f};
        };
        // Tighten the transparent shoulders of the tail cell. The fins stay
        // inside the bezel even as the body turns diagonally across the pond.
        const auto left=[](float row){return row>78.f?24.f:std::max(0.f,33.f-row);};
        const auto right=[](float row){return row>78.f?78.f:std::min(100.f,63.f+row);};
        float last=0.f;
        for(float row:{12.f,24.f,37.f,78.f,96.f}) {
            panel(point(left(last),last),point(left(row),row),point(right(row),row),point(right(last),last));
            last=row;
        }
        ring(x(166.f),y(59.f),60.f*sx,phase*.47746483f);
    }
    if(role==Role::Place)
    {
        // Real heading remains live even when decoration motion is paused.
        cell({336,164,392,220},x(1153.f),y(67.f),56.f*sx,56.f*sx,heading,1.f);
        const float along=motion?phase*.15915494f:.28f;
        const float progress=along-std::floor(along);
        const float fade=std::min({1.f,progress*12.f,(1.f-progress)*12.f});
        const float cy=y(96.f+1.8f*std::sin(6.f*phase));
        const float cx=x(1042.f)+(x(707.f)-x(1042.f))*progress;
        const float size=std::min(sx,sy);
        const float wave=4.f*std::sin(17.f*phase);
        const auto point=[&](float a,float b) {
            const float tail=std::clamp((a-55.f)/45.f,0.f,1.f);
            return Vertex{cx+size*.56f*(a-50.f),cy+size*(.41f*(b-34.f)+wave*tail*tail),
                228.f+a,164.f+b,fade};
        };
        float last=0.f;
        for(float col:{55.f,78.f,100.f}) {
            panel(point(last,0),point(last,68),point(col,68),point(col,0));last=col;
        }
        ring(x(764.f),y(34.f),43.f*size,phase*.63661977f+.43f);
        ring(x(958.f),y(96.f),61.f*size,phase*.47746483f+.15f);
    }
    if (role==Role::Alerts && motion && petals)
    {
        const float elapsed=phase*.47746483f;
        const float t=elapsed-std::floor(elapsed);
        cell({400,164,420,195},x(1539.f-76.f*t),y(85.f+8.f*t+2.f*std::sin(10.f*phase)),
             9.f*sx,14.f*sx,5.f*phase,std::min({1.f,t*7.f,(1.f-t)*6.f}));
    }
}
template<class Emit> void light(const Theme& theme,Role role,int width,int height,double seconds,Emit emit)
{
    if(width<=0 || height<=0) return;
    const auto& c=card(theme,role);
    const auto fit=axis(c,width,height);
    const float phase=float(std::fmod(seconds,12.))*.5235987756f+float(role)*1.7f;
    const float radius=float(c.gleamRadius);
    float cx=float(c.gleamX)+radius*.42f*std::sin(phase*2.f),cy=float(c.gleamY);
    float rx=radius,ry=radius*.7f,gain=.16f+.14f*std::cos(phase*2.f);
    const std::string_view id=theme.id;
    if(id=="pixel_blush"){
        // Follow the pixel ribbon's folds in whole steps; its knot stays still.
        cx+=std::round(radius*.31f*std::sin(phase*3.f));cy-=std::round(radius*.12f*std::cos(phase*3.f));
        rx=.58f*radius;ry=.42f*radius;gain=.44f+.33f*std::cos(phase*3.f);
    }else if(id=="contact_sheet"||id=="sample_room"){
        // The photographed clip is a narrow bent wire; the tailor's pin has a round metal head.
        const bool clip=id=="contact_sheet";
        const float angle=phase*(clip?2.f:3.f);
        cx=float(c.gleamX)+radius*(clip?.35f:.29f)*std::cos(angle);
        cy=float(c.gleamY)+radius*(clip?.55f:.25f)*std::sin(angle);
        rx=radius*(clip?.44f:.62f);ry=radius*(clip?.78f:.58f);gain=.49f+.24f*std::cos(angle);
    }else if(id=="night_service"){
        cx=float(c.gleamX);cy=float(c.gleamY);rx=radius*1.25f;ry=radius*1.35f;
        gain=.52f+.28f*std::cos(phase*3.f)+.075f*std::sin(phase*11.f);
    }else for(const auto& material:AeloReferenceMaterials::materials)
        if(material.id==theme.id)
        {
            const auto r=AeloReferenceMaterials::reflect(material.finish,phase*2.f);
            cx=float(c.gleamX)+radius*r.x;cy=float(c.gleamY)+radius*r.y;
            rx=radius*(.48f+r.rx);ry=radius*(.38f+r.ry);gain=r.gain;
            break;
        }
    const auto sample=[&](float x,float y,float a){
        x=std::clamp(x,0.f,float(c.atlas.width()));y=std::clamp(y,0.f,float(c.atlas.height()));
        return Vertex{fit.position(x),y*float(height)/float(c.atlas.height()),float(c.atlas.left)+x,float(c.atlas.top)+y,a};
    };
    const auto pool=[&](float x,float strength){
        const auto center=sample(x,cy,strength);
        auto previous=sample(x+rx,cy,0.f);
        for(int i=1;i<=12;++i){
            const float a=float(i)*.5235987756f;
            const auto next=sample(x+rx*std::cos(a),cy+ry*std::sin(a),0.f);
            emit(center,previous,next);previous=next;}
    };
    pool(cx,gain);
    const float w=float(c.atlas.width()),h=float(c.atlas.height());
    const auto accent=[&](float x,float y,float sx,float sy,float power){
        cy=h*y;rx=w*sx;ry=h*sy;pool(w*x,power);
    };
    const bool place=role==Role::Place,alerts=role==Role::Alerts;
    const float sweep=std::sin(phase*3.f),lift=std::cos(phase*3.f);
    if(id=="sunstone_relay"){
        // Grazing sunlight travels around the brass sun and its outer calibrations.
        const float hub=place?.835f:alerts?.879f:.097f, horizontal=place?.044f:.048f;
        accent(hub+horizontal*sweep,.50f+.258f*lift,.035f,.18f,.95f);
        accent(hub-horizontal*sweep,.50f-.258f*lift,.020f,.11f,.57f);
    }else if(id=="chromaforge"){
        // Two specular edges cross the opposing facets of the crystal end tips.
        const float l=place?.041f:.079f,r=place?.959f:alerts?.885f:.930f;
        accent(l+.021f*sweep,.48f-.185f*sweep,.023f,.22f,.97f);
        accent(r-.024f*sweep,.51f+.22f*sweep,.041f,.20f,.80f+.16f*lift);
    }else if(id=="dreem"){
        const float star=place?.075f:alerts?.122f:.110f;
        accent(star,.40f,.038f,.21f,.57f+.48f*sweep);
        accent(place?.950f:.899f,.52f,.033f,.17f,.52f-.46f*sweep);
    }else if(id=="paper_district"){
        // A bank of windows lights up across the map; the paint on the houses stays fixed.
        if(place){
            accent(.210f,.34f,.042f,.12f,.55f+.47f*sweep);
            accent(.301f,.37f,.037f,.11f,.50f+.46f*std::sin(phase*3.f-1.7f));
        }else accent(alerts?.900f:.095f,.56f,.035f,.18f,.49f+.45f*sweep);
    }else if(id=="cozy_breeze" || id=="glasshouse"){
        const bool greenhouse=id=="glasshouse";
        if(place && greenhouse){
            // Light passes through the curved glazing above the location and search fields.
            accent(.470f+.24f*sweep,.275f,.062f,.095f,.85f);
        }else{
            const float tip=place?.072f:alerts?.900f:.090f;
            accent(tip+.031f*sweep,.55f-.17f*lift,.044f,.18f,.46f+.22f*sweep);
        }
    }
    if(id=="night_service"&&role==Role::Place)
        pool(184.f,.52f+.29f*std::cos(phase*3.f+1.3f)+.055f*std::sin(phase*9.f));
}
}
