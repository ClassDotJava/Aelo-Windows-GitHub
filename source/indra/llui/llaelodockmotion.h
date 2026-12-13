/** Local animated layers on the illustrated premium docks. LGPL-2.1-only. */
#pragma once
#include "llaelorecordmotion.h"
#include "llaeloinkmischief.h"
#include "llaelokoigarden.h"
#include <string_view>

namespace AeloDockMotion
{
enum class Subject { None, Record, HeartDisplay, GiltLion, InkCourier, Koi };
struct Atlas { Subject subject; const char* file; int width, height; };
inline Atlas atlas(std::string_view id)
{
    if (id == "koi_garden")
        return {Subject::Koi, "aurexa/premium-reference-2026/koi_garden-subject.png", 128, 128};
    if (id == AeloRecordMotion::themeId)
        return {Subject::Record, AeloRecordMotion::atlasFile, AeloRecordMotion::atlasWidth, AeloRecordMotion::atlasHeight};
    if (id == "static_hearts")
        return {Subject::HeartDisplay, "aurexa/premium-reference-2026/static_hearts-subject.png", 512, 256};
    if (id == "crimson_court")
        return {Subject::GiltLion, "aurexa/premium-reference-2026/crimson_court-subject.png", 256, 256};
    // The courier is placed on the live Chat key, not on the static tray.
    if (id == AeloInkMischief::id)
        return {Subject::InkCourier, AeloInkMischief::courierFile, AeloInkMischief::width, AeloInkMischief::height};
    return {Subject::None, nullptr, 0, 0};
}
struct Vertex { float x,y,u,v,opacity; };

// Hold each expression long enough to read. Two short raster interruptions
// separate the longer poses without moving the CRT or its phosphor outline.
inline int expression(double seconds)
{
    const double t = std::fmod(seconds,12.);
    constexpr struct { double end; int cell; } cues[] = {
        {1.25,0},{1.44,1},{2.,0},{2.65,4},{3.25,7},{3.38,5},
        {4.9,2},{5.08,1},{6.15,2},{6.3,5},{7.55,3},{7.72,1},
        {8.65,6},{9.13,4},{9.62,7},{10.65,6},{10.85,1},{12.,0}};
    for (const auto& cue : cues) if (t < cue.end) return cue.cell;
    return 0;
}

template<class Emit> void draw(Subject subject, const AeloCrafted::Patch& patch, double seconds, Emit emit, bool detailed=true)
{
    if (patch.asset!=0 || patch.sx!=0.f || patch.sy!=0.f || patch.sw<=0.f || patch.sh<=0.f) return;
    const auto point=[&](float x,float y,float u,float v,float opacity) {
        return Vertex{patch.x+x*patch.w/patch.sw,patch.y+y*patch.h/patch.sh,u,v,opacity};
    };
    if (subject==Subject::Koi)
    {
        const float phase=AeloKoiGarden::phase(seconds);
        const auto corner=[&](float u,float v){
            const auto p=AeloKoiGarden::swim(u,v,phase);
            return point(p.x,p.y,u,v,1.f);
        };
        // Keep a filtering gutter around the fins, excluding the empty
        // corners of the atlas so even a tight turn stays inside this well.
        const int strips=detailed?14:7;
        for(int i=0;i<strips;++i)
        {
            const float y=10.f+94.f*float(i)/float(strips);
            const float bottom=10.f+94.f*float(i+1)/float(strips);
            const auto a=corner(8.f,y),b=corner(116.f,y);
            const auto c=corner(116.f,bottom),d=corner(8.f,bottom);
            emit(a,b,c);emit(a,c,d);
        }
    }
    else if (subject==Subject::Record)
    {
        const auto layer=[](AeloCrafted::Vertex v){ return Vertex{v.x,v.y,v.u,v.v,1.f}; };
        AeloRecordMotion::draw(patch,seconds,[&](auto a,auto b,auto c){emit(layer(a),layer(b),layer(c));},detailed);
    }
    else if (subject==Subject::HeartDisplay)
    {
        const int cell=expression(seconds);
        // Cell zero is the photographed original, already present in the tray.
        if (cell==0) return;
        const float u=float((cell%4)*128+8), v=float((cell/4)*128+8);
        const auto a=point(129,63,u,v,1), b=point(229,63,u+100,v,1);
        const auto c=point(229,133,u+100,v+70,1), d=point(129,133,u,v+70,1);
        emit(a,b,c); emit(a,c,d);
    }
    else if (subject==Subject::GiltLion)
    {
        // The atlas contains only lit gold relief. Interpolate a diagonal
        // light through the mane and shield while the carved silhouette holds.
        const float sweep=float(std::fmod(seconds,4.)/4.)*540.f-85.f;
        const auto facet=[&](int col,int row) {
            const float x=float(col)*16.f, y=float(row)*16.f;
            const float distance=std::abs(x+y*.44f-sweep);
            const float band=std::max(0.f,1.f-distance/47.f);
            return point(x,y,x,y,.82f*band*band);
        };
        const int step=detailed?1:2;
        for(int row=0;row<16;row+=step) for(int col=0;col<16;col+=step)
        {
            const auto a=facet(col,row), b=facet(col+step,row);
            const auto c=facet(col+step,row+step), d=facet(col,row+step);
            if(a.opacity+b.opacity+c.opacity+d.opacity>0.f){emit(a,b,c);emit(a,c,d);}
        }
    }
}
}
