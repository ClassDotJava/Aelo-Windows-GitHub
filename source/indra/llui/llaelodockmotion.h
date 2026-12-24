/** Local animated layers on the illustrated premium docks. LGPL-2.1-only. */
#pragma once
#include "llaelorecordmotion.h"
#include "llaeloinkmischief.h"
#include "llaelokoigarden.h"
#include <string>
#include <string_view>

namespace AeloDockMotion
{
// One UI-thread impulse for the entire painted instrument. Retain the phase
// gained during a tap: adding a bell to the clock would make a rotary dial
// reverse as the bell fades. Retrigger from the current phase and light level.
struct Impulse
{
    double start=-2., offset=0., scratchAtPress=0.;
    float initial=0.f;
    static constexpr double attack=.105, release=.945;
    static double smooth(double x) { return x*x*(3.-2.*x); }
    float strength(double seconds) const
    {
        const double t=seconds-start;
        if(t<0. || t>=attack+release)return 0.f;
        if(t<attack)return float(initial+(1.-initial)*smooth(t/attack));
        return float(1.-smooth((t-attack)/release));
    }
    double advance(double seconds) const
    {
        if(start<0.)return 0.;
        const double t=std::clamp((seconds-start)/(attack+release),0.,1.);
        return offset+.56*smooth(t);
    }
    // A local DJ cue on Lo-Fi only. The platter turns once every four
    // seconds. Pull it back 47 degrees, coast, then catch the beat.
    double scratch(double seconds) const
    {
        const double t=(seconds-start)/.46;
        if(t<0. || t>=1.)return 0.;
        if(t<.23)return scratchAtPress+(-47./90.-scratchAtPress)*smooth(t/.23);
        if(t<.57)return (-47.+9.*smooth((t-.23)/.34))/90.;
        if(t<.83)return (-38.+44.*smooth((t-.57)/.26))/90.;
        return 6./90.*(1.-smooth((t-.83)/.17));
    }
    void trigger(double seconds)
    {
        if(seconds>=start && seconds-start<.065)return; // mouse-down + command dispatch
        initial=strength(seconds);
        offset=advance(seconds);
        scratchAtPress=scratch(seconds);
        start=seconds;
    }
};

// The cap art shares a single motor across all keys. Integrate the eased
// velocity, so a moving needle, fish or reel never jumps back on mouse-out.
// Only changing direction rebases the ramp, including a mid-ramp reversal.
struct Hover
{
    std::string theme;
    double start=0., initial=0., offset=0.;
    bool over=false, enabled=true;

    double rate() const { return over?1./.19:-1./.30; }
    double position(double now) const
    {
        return std::clamp(initial+(now-start)*rate(),0.,1.);
    }
    double advance(double now) const
    {
        // Integral of smoothstep plus any time spent at full speed.
        const auto integral=[](double x){return x*x*x*(1.-.5*x);};
        const double x=position(now);
        const double held=over?std::max(0.,now-start-(1.-initial)/rate()):0.;
        return offset+.42*((integral(x)-integral(initial))/rate()+held);
    }
};
inline Impulse impulse;
inline Hover hover;
inline void setHover(std::string_view id,double now,bool over,bool enabled)
{
    if(id!=hover.theme || now<hover.start || enabled!=hover.enabled)
    {
        hover={};
        hover.theme=id;
        hover.start=now;
        hover.enabled=enabled;
        impulse={};
    }
    if(!enabled || hover.over==over)return;
    hover.offset=hover.advance(now);
    hover.initial=hover.position(now);
    hover.start=now;
    hover.over=over;
}
inline void activate(double seconds) { if(hover.enabled)impulse.trigger(seconds); }
inline float response(double seconds)
{
    const float lift=.56f*float(Impulse::smooth(hover.position(seconds)));
    return lift+(1.f-lift)*impulse.strength(seconds);
}
inline double playback(double seconds) { return seconds+hover.advance(seconds)+impulse.advance(seconds); }
inline double recordPlayback(double seconds) { return playback(seconds)+impulse.scratch(seconds); }
// Fast one-shot details (needle flash, wing flare, CRT wink) use real time.
// The longer lamp response and shared motor above can finish independently.
inline float strikePhase(double now)
{
    return now<impulse.start?1.f:float(std::min(1.,(now-impulse.start)/.46));
}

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

template<class Emit> void draw(Subject subject, const AeloCrafted::Patch& patch, double seconds, Emit emit,
                                bool detailed=true, float action=0.f, float strike=1.f)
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
        // Blink, gasp and smile on a strike. Keep the heart eyes blinking
        // while the pointer rests on the dock, including after that smile.
        const double beat=std::fmod(seconds,4.);
        const int cell=strike<.18f?1:strike<.42f?3:strike<1.f?6:
            action>.35f?(beat<.16?1:2):expression(seconds);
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
            const float bounce=std::max(0.f,1.f-std::abs(x+y*.44f-sweep+39.f)/15.f);
            const float crest=std::max(0.f,1.f-std::abs(x-.32f*y-34.f)/103.f);
            return point(x,y,x,y,std::min(1.f,.88f*band*band+.33f*bounce+.55f*action*crest));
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
