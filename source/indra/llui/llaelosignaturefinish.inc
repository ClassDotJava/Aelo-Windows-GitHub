// SPDX-License-Identifier: LGPL-2.1-only
// Window materials for the Signature HUDs. UI coordinates stay fixed.
namespace SignatureFinish
{
using Isoline::Paper;
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
inline bool riftMotion=true, cardMotion=true, worldMotion=true;
// Written by the Frequency HUD on the UI thread. No mixer thread touches window state.
inline F32 frequencyLevel=0.f;
inline bool moves(const Paper& p)
{
    return p.world!=Paper::World::None?worldMotion:p.rift?riftMotion:cardMotion;
}

// The crew's paints. They run there and back, so yellow never meets cyan and
// the wall stays free of green.
inline LLColor4 wetPaint(F32 u)
{
    static const std::array paints{rgb(0xFFE11A),rgb(0xFF8A24),rgb(0xFF3D9A),rgb(0xA05CFF),rgb(0x22D3F5)};
    constexpr S32 last=S32(paints.size())-1;
    u=(1.f-std::abs(2.f*(u-std::floor(u))-1.f))*last;
    const S32 i=llmin(S32(u),last-1);
    return mix(paints[i],paints[i+1],u-i);
}

inline Paper paper(std::string_view id)
{
    const bool dark=AeloAppearance::wildCardDark;
    Paper p(isWorld(id)?id!="papercraft" && id!="drift" && id!="paradox":isRift(id) || dark);
    if(id=="murmur")
    {
        p.world=Paper::World::Murmur;
        p.face=rgb(0x111112); p.raised=rgb(0x222223);
        p.ink=rgb(0xF2EEE5); p.muted=rgb(0xBFBBB4); p.rule=rgb(0x57534F);
        return p;
    }
    if(id=="thorn")
    {
        p.world=Paper::World::Thorn;
        p.face=rgb(0x0B0A0B); p.raised=rgb(0x1D1A1B);
        p.ink=rgb(0xF1E9DC); p.muted=rgb(0xC4BAAC); p.rule=rgb(0x5A5049);
        return p;
    }
    if(id=="vesper")
    {
        p.world=Paper::World::Vesper;
        p.face=rgb(0x0C0B0F); p.raised=rgb(0x1E1B23);
        p.ink=rgb(0xEFECF1); p.muted=rgb(0xBFB9C6); p.rule=rgb(0x55505D);
        return p;
    }
    if(id=="void")
    {
        p.world=Paper::World::Void;
        p.face=rgb(0x07040F); p.raised=rgb(0x17102A);
        p.ink=rgb(0xF4F0FC); p.muted=rgb(0xBDB4D4); p.rule=rgb(0x574C78);
        return p;
    }
    if(id=="paradox")
    {
        p.world=Paper::World::Paradox;
        p.face=rgb(0xF7F4FE); p.raised=rgb(0xFFFFFF);
        p.ink=rgb(0x1F1747); p.muted=rgb(0x5B4F8C); p.rule=rgb(0xB7A8EC);
        return p;
    }
    if(id=="seam")
    {
        p.world=Paper::World::Seam;
        p.face=rgb(0x0D0C0D); p.raised=rgb(0x211E1F);
        p.ink=rgb(0xF0ECE4); p.muted=rgb(0xC2BBB2); p.rule=rgb(0x5B5450);
        return p;
    }
    if(id=="mono")
    {
        p.world=Paper::World::Mono;
        p.face=AeloAppearance::monoSurface(false); p.raised=AeloAppearance::monoSurface(true);
        p.ink=rgb(0xF9F9FA); p.muted=rgb(0xB1B2B4);
        p.rule=mix(p.face,p.ink,.17f);
        return p;
    }
    if(id=="frequency")
    {
        p.world=Paper::World::Frequency;
        p.face=rgb(0x10141C); p.raised=rgb(0x232A35);
        p.ink=rgb(0xF4F8FF); p.muted=rgb(0xBAC5DB); p.rule=rgb(0x536580);
        return p;
    }
    if(id=="chroma")
    {
        p.world=Paper::World::Chroma;
        p.face=AeloAppearance::chromaSurface(false); p.raised=AeloAppearance::chromaSurface(true);
        p.ink=rgb(0xFFF9FB); p.muted=rgb(0xD6D1DA);
        p.rule=mix(rgb(0x8D909B),AeloAppearance::chromaPigment,.20f);
        return p;
    }
    if(id=="drift")
    {
        p.world=Paper::World::Drift;
        p.face=rgb(0xF6F6F7);p.ink=rgb(0x101012);p.raised=rgb(0xFFFFFF);
        p.rule=rgb(0xD9DBE3);p.muted=rgb(0x62656F);
        return p;
    }
    if(id=="typeset")
    {
        const bool light=AeloAppearance::typesetPaper;
        p.world=Paper::World::Typeset;
        p.face=rgb(light?0xF2F0E7:0x151514);p.ink=rgb(light?0x191A18:0xF2F0E6);
        p.raised=rgb(light?0xFCFBF6:0x1E1E1D);p.rule=rgb(light?0xB8B7AE:0x50504C);
        p.muted=rgb(light?0x5C5B53:0xBDBCB1);
        return p;
    }
    if(id=="graffiti")
    {
        p.world=Paper::World::Graffiti;
        p.face=rgb(0x14121A);p.ink=rgb(0xFFFAF2);p.raised=rgb(0x25212F);
        p.rule=rgb(0xDCD6E4);p.muted=rgb(0xC9C2D2);
        return p;
    }
    if(id=="switchboard")
    {
        p.world=Paper::World::Switchboard;
        p.face=rgb(0x17130F);p.ink=rgb(0xFFF0D6);p.raised=rgb(0x2C241C);
        p.rule=rgb(0xC4935A);p.muted=rgb(0xCDBFA6);
        return p;
    }
    if(id=="papercraft")
    {
        p.world=Paper::World::Papercraft;
        p.face=rgb(0xFFF1D5);p.ink=rgb(0x172744);p.raised=rgb(0xFFFAE9);
        p.rule=rgb(0xA26534);p.muted=rgb(0x684C43);
        return p;
    }
    if(id=="ghostlight")
    {
        p.world=Paper::World::Ghostlight;
        p.face=rgb(0x081E2B);p.ink=rgb(0xF2FFFA);p.raised=rgb(0x12374B);
        p.rule=rgb(0xEBCA87);p.muted=rgb(0xB5D6DA);
        return p;
    }
    p.rift=isRift(id);
    p.wildCard=isWildCard(id);
    p.face=rgb(p.rift?0x17152B:dark?0x10142C:0xFFF6E3);
    p.ink=rgb(p.rift?0xF7F5FF:dark?0xFFF3D8:0x241A15);
    p.raised=rgb(p.rift?0x211D39:dark?0x1D2450:0xFFFBEF);
    p.rule=rgb(p.rift?0x746998:dark?0xA88445:0xB99862);
    p.muted=rgb(p.rift?0xC1BBD9:dark?0xD5C7B0:0x665441);
    return p;
}
inline LLColor4 accent(const Paper& p)
{
    if(p.world==Paper::World::Murmur)return rgb(0xE85A40);
    if(p.world==Paper::World::Thorn)return rgb(0xEC4A4D);
    if(p.world==Paper::World::Vesper)return rgb(0xBDAFD8);
    if(p.world==Paper::World::Seam)return rgb(0xDE6060);
    if(p.world==Paper::World::Void)return rgb(0xB49AFF);
    if(p.world==Paper::World::Paradox)return rgb(0x6A4FD0);
    if(p.world==Paper::World::Mono)return rgb(0xECEDFF);
    if(p.world==Paper::World::Frequency)return rgb(0x61E6FF);
    if(p.world==Paper::World::Chroma)return AeloAppearance::chromaAccent();
    if(p.world==Paper::World::Drift)return rgb(0x235FF4);
    if(p.world==Paper::World::Graffiti)return rgb(0xFF3D9A);
    if(p.world==Paper::World::Switchboard)return rgb(0xFFB048);
    if(p.world==Paper::World::Papercraft)return rgb(0xB33520);
    if(p.world==Paper::World::Ghostlight)return rgb(0x97F5E9);
    if(p.world==Paper::World::Typeset)return rgb(AeloAppearance::typesetPaper?0xB33310:0xFF7143);
    return rgb(p.rift?0xCEB9FF:AeloAppearance::wildCardDark?0xF0C478:0x932130);
}
// Opposite bevels remain the same size as the window is resized.
inline void bevel(const LLRect& r,F32 cut,const LLColor4& top,const LLColor4& bottom)
{
    const F32 l=F32(r.mLeft),t=F32(r.mTop),b=F32(r.mBottom),e=F32(r.mRight);
    cut=llmin(cut,.35f*llmin(r.getWidth(),r.getHeight()));
    const AurexaProfileDraw::EdgePoint corners[]={
        {l,b,-.71f,-.71f},{e-cut,b,.38f,-.92f},{e,b+cut,.92f,-.38f},
        {e,t,.71f,.71f},{l+cut,t,-.38f,.92f},{l,t-cut,-.92f,.38f}};
    AurexaProfileDraw::fillContour(r,top,bottom,6,[&](S32 i){return corners[i];});
}
inline bool nightEdition(const Paper& p)
{
    return p.world==Paper::World::Murmur || p.world==Paper::World::Thorn || p.world==Paper::World::Vesper ||
           p.world==Paper::World::Seam || p.world==Paper::World::Void || p.world==Paper::World::Paradox;
}
inline F32 nightRadius(const Paper& p)
{
    return p.world==Paper::World::Murmur?3.f:p.world==Paper::World::Vesper?4.f:p.world==Paper::World::Paradox?10.f:5.f;
}

// Seam's hardware is blackened steel with a polished upper edge.
namespace SeamHardware
{
inline void bezel(const LLRect& box,F32 radius,const LLColor4& rim,const LLColor4& heel,
                  const LLColor4& top,const LLColor4& foot,F32 alpha,bool focus=false)
{
    if(box.isEmpty() || alpha<=0.f)return;
    const S32 size=llmin(box.getWidth(),box.getHeight());
    const S32 inset=focus && size>=16?2:1;
    radius=llclamp(radius,0.f,.5f*size);
    // Fade the underlying edge faster than its inset so a disabled key
    // never brightens as the silver underneath starts to show through.
    AurexaProfileDraw::rounded(box,radius,rim%(alpha*alpha),heel%(alpha*alpha));
    LLRect inside(box);
    inside.stretch(-inset);
    if(!inside.isEmpty())
        AurexaProfileDraw::rounded(inside,llmax(0.f,radius-inset),top%alpha,foot%alpha);
}

// The two halves of a tiny zip meet under a travelling highlight. Use
// only the bottom three pixels, away from the caret and printed label.
inline void teeth(const LLRect& box,F32 reach,const LLColor4& metal,const LLColor4& glint,F32 alpha)
{
    if(box.getWidth()<60 || box.getHeight()<22 || alpha<=.01f || AeloAppearance::tokens.increaseContrast)return;
    const F32 x=F32(box.mRight-26),y=F32(box.mBottom);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<6;++i)
    {
        const F32 at=x+3.f*i,progress=5.f*reach-i;
        const F32 lit=llmax(0.f,1.f-std::abs(progress)*.66f);
        const F32 gap=llclamp(.5f-progress,0.f,1.f);
        const F32 top=y+2.5f+(i%2?-.5f:.5f)*gap;
        const auto tint=mix(metal,glint,lit)%alpha;
        gGL.color4fv(tint.mV);
        gGL.vertex2f(at,top);gGL.vertex2f(at,top-2.f);gGL.vertex2f(at+2.f,top);
        gGL.vertex2f(at+2.f,top);gGL.vertex2f(at,top-2.f);gGL.vertex2f(at+2.f,top-2.f);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

}

inline void plate(const Paper& p,const LLRect& box,const LLColor4& line,const LLColor4& fill,
                  F32 alpha,F32 size=7.f)
{
    if(box.isEmpty())return;
    if(nightEdition(p))size=llmin(size,nightRadius(p));
    if(p.world==Paper::World::Seam)
        return SeamHardware::bezel(box,size,mix(line,p.ink,.16f),line,mix(fill,p.ink,.022f),fill,alpha);
    if(p.world==Paper::World::Chroma || p.world==Paper::World::Frequency)
    {
        const F32 radius=llmin(size,.5f*llmin(box.getWidth(),box.getHeight()));
        AurexaProfileDraw::rounded(box,radius,mix(line,p.ink,.24f)%alpha,mix(line,p.face,.35f)%alpha);
        LLRect inner(box);inner.stretch(-1);
        if(!inner.isEmpty())AurexaProfileDraw::rounded(inner,llmax(0.f,radius-1.f),
            mix(fill,p.ink,.046f)%alpha,fill%alpha);
        return;
    }
    if(p.world==Paper::World::Drift || p.world==Paper::World::Mono)
        return Isoline::plate(box,size,line%alpha,fill%alpha);
    if(p.world==Paper::World::Typeset)
    {
        gl_rect_2d(box,line%alpha);
        LLRect inner(box);inner.stretch(-1);
        if(!inner.isEmpty())gl_rect_2d(inner,fill%alpha);
        return;
    }
    if(p.world==Paper::World::Switchboard || p.world==Paper::World::Ghostlight)
    {
        const bool exchange=p.world==Paper::World::Switchboard;
        const F32 radius=exchange?llmin(size,5.f):size;
        const auto shadow=exchange?rgb(0x553420):rgb(0x18667B);
        AurexaProfileDraw::rounded(box,radius,mix(line,p.ink,.14f)%alpha,mix(line,shadow,.65f)%alpha);
        LLRect inner(box);inner.stretch(-1);
        if(!inner.isEmpty())
            AurexaProfileDraw::rounded(inner,radius-1.f,mix(fill,accent(p),.035f)%alpha,fill%alpha);
        return;
    }
    if(p.world==Paper::World::Papercraft)size=llmin(size,2.f);
    if(p.rift || p.world==Paper::World::Thorn)
    {
        bevel(box,size,mix(line,rgb(0xDDEAFF),.24f)%alpha,line%alpha);
        LLRect inner(box);inner.stretch(-1);
        if(!inner.isEmpty())bevel(inner,size-.5f,mix(fill,p.ink,.028f)%alpha,fill%alpha);
    }
    else Isoline::plate(box,size,line%alpha,fill%alpha);
}

// Reflect a narrow line of light off a pool of color inside each corner.
// The same path fits the launcher and resizable windows. The chrome follows
// the actual radius, so the two tails taper along the straight edges.
inline void chromaRim(const LLRect& box,F32 radius,F32 phase,F32 alpha)
{
    radius=llmin(radius,.5f*llmin(box.getWidth(),box.getHeight()));
    if(radius<4.f || alpha<=0.f)return;
    const auto& circle=AurexaProfileDraw::unitCircle();
    const auto pearl=rgb(0xFAFAFF), pigment=AeloAppearance::chromaPigment;
    const auto shade=mix(pigment,rgb(0x100D19),.55f), silver=mix(pigment,pearl,.64f);
    const F32 tailX=llmin(146.f,(box.getWidth()-2.f*radius)*.53f);
    const F32 tailY=llmin(112.f,(box.getHeight()-2.f*radius)*.43f);
    const F32 depth=llmin(6.f,radius*.34f);
    constexpr S32 arc=16, tail=16;
    constexpr S32 length=arc+2*tail;
    struct Sample { F32 x,y,nx,ny,width; LLColor4 light; };
    std::array<Sample,length+1> path;
    const auto glintOf=[&](const Sample& s){return .35f+.65f*llmin(1.f,s.width/llmax(1.f,depth));};
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for(F32 sign:{1.f,-1.f})
    {
        const F32 x=sign>0?F32(box.mLeft):F32(box.mRight);
        const F32 y=sign>0?F32(box.mTop):F32(box.mBottom);
        const F32 peak=.5f+.20f*std::sin(phase+sign), half=radius*F_PI*.25f;
        for(S32 i=0;i<=length;++i)
        {
            const auto& n=circle[llclamp(i-tail,0,arc)*(AurexaProfileDraw::circleSegments/4/arc)];
            const F32 nx=sign*n.mV[VX], ny=-sign*n.mV[VY], u=F32(i)/length;
            const F32 dx=tailX*llmax(0,i-tail-arc)/tail,dy=tailY*llmax(0,tail-i)/tail;
            const F32 falloff=4.f*u*(1.f-u);
            // The light travels by distance, so it keeps its shape around the short bend.
            const F32 bend=F32(llclamp(i-tail,0,arc))/arc*2.f-1.f;
            const F32 along=.5f+.5f*(bend*half+dx-dy)/(half+(i<tail+arc/2?tailY:tailX));
            const F32 d=(along-peak)*7.f, glint=1.f/(1.f+d*d);
            const F32 width=depth*falloff*falloff*(.42f+.82f*glint+.22f*std::sin(F_TWO_PI*along-phase));
            path[i]={x+sign*(radius+dx)-nx*radius,y-sign*(radius+dy)-ny*radius,nx,ny,width,
                     mix(silver,pearl,glint)%(alpha*falloff)};
        }
        // Every edge fades over a full pixel and no stripe gets thinner than one,
        // so the tails stay smooth on screens that do not smooth lines themselves.
        for(S32 band=0;band<5;++band)
        {
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for(const auto& s:path)
            {
                const auto put=[&](F32 offset,const LLColor4& tint)
                {
                    gGL.color4fv(tint.mV);
                    gGL.vertex2f(s.x+s.nx*offset,s.y+s.ny*offset);
                };
                const F32 a=s.light.mV[3];
                const F32 one=.5f,two=1.8f+.28f*s.width,three=3.f+s.width,four=4.2f+s.width;
                if(band==0) { put(-.7f,s.light%0.f); put(one,s.light); }
                if(band==1) { put(one,s.light); put(two,shade%(.9f*a)); }
                if(band==2) { put(two,shade%(.9f*a)); put(three,pigment%(.85f*a)); }
                if(band==3) { put(three,pigment%(.85f*a)); put(four,s.light%(.55f*glintOf(s))); }
                if(band==4) { put(four,s.light%(.55f*glintOf(s))); put(four+1.6f,pearl%0.f); }
            }
            gGL.end();
        }
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

#include "llaelochromaliquid.inc"

namespace Liquid
{
inline LLColor4 stock(){return dye(AeloAppearance::chromaPigment);}
// A field keeps a still, opaque face for the words. Focus lets the color in.
inline void field(const Paper& p,const LLRect& r,F32 focus,F32 alpha)
{
    const F32 radius=llmin(16.f,r.getHeight()*.5f);
    plate(p,r,mix(p.rule,accent(p),focus),p.raised,alpha,radius);
    tide(r,radius,stock(),(.09f+.08f*focus)*llmin(60,r.getHeight()),Isoline::phase(worldMotion),alpha*(.35f+.55f*focus));
}
// A slider is a tube with a drop riding on the end of its liquid.
inline void slider(const Paper& p,const LLRect& box,bool across,F32 from,F32 to,F32 place,F32 knob,F32 lift,F32 alpha)
{
    const F32 middle=.5f*(from+to),x=across?middle:.5f*(box.mLeft+box.mRight),y=across?.5f*(box.mTop+box.mBottom):middle;
    const AurexaProfileDraw::Placed along(x,y,across?0.f:90.f,1.f,1.f);
    const F32 half=.5f*(to-from),at=place-middle,thin=llmin(3.6f,.6f*knob),time=Isoline::phase(worldMotion);
    Body tube;tube.time=time;tube.add(0.f,thin+1.f,half);
    const Outline whole(tube);
    glass(tube,whole,mix(p.raised,p.ink,.08f),p.face,alpha,.12f);
    const auto wet=mix(stock(),rgb(0xFFFCFA),.14f);
    if(at+half>2.f)
    {
        Body full;full.time=time;full.ripple=time!=0.f?.03f+.05f*lift:0.f;full.add(.5f*(at-half),thin,.5f*(at+half),1.f);
        pour(full,Outline(full),wet,alpha);
    }
    shine(tube,whole,wet,.75f*alpha,lift);
    Body drop;drop.time=time;drop.add(at,knob*(1.f+.16f*lift),0.f,.62f+.5f*lift);
    vessel(drop,mix(p.raised,p.ink,.16f),p.raised,wet,alpha,.5f+.5f*lift);
}
}

inline void diamond(S32 x,S32 y,S32 size,const LLColor4& color)
{
    const LLRect box(x-size,y+size,x+size,y-size);
    const AurexaProfileDraw::EdgePoint tips[]={{F32(x),F32(y-size),0,-1},{F32(x+size),F32(y),1,0},
        {F32(x),F32(y+size),0,1},{F32(x-size),F32(y),-1,0}};
    AurexaProfileDraw::fillContour(box,color,color,4,[&](S32 i){return tips[i];});
}
// Small title ornaments use the clear span between the title and controls.
// Each facet is drawn at UI resolution, including on high-DPI displays.
inline void ornament(const Paper& p,F32 cx,F32 cy,S32 header,F32 time,F32 alpha)
{
    const F32 unit=llmin(1.f,(header-5.f)/18.f);
    const auto point=[&](F32 x,F32 y){gGL.vertex2f(cx+unit*x,cy+unit*y);};
    const auto tint=[&](const LLColor4& color){gGL.color4fv((color%alpha).mV);};
    const auto oval=[&](F32 x,F32 y,F32 rx,F32 ry)
    {
        const auto& ring=AurexaProfileDraw::unitCircle();
        constexpr S32 stride=AurexaProfileDraw::circleSegments/16;
        for(S32 i=0;i<AurexaProfileDraw::circleSegments;i+=stride)
        {
            point(x,y);
            point(x+rx*ring[i].mV[VX],y+ry*ring[i].mV[VY]);
            point(x+rx*ring[i+stride].mV[VX],y+ry*ring[i+stride].mV[VY]);
        }
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    if(p.world==Paper::World::Drift)
    {
        // The same scalloped studio stamp as the launcher. The light turns
        // under a stationary mark so the title and controls stay still.
        const F32 u=std::cos(time),v=std::sin(time);
        const auto blue=accent(p),sky=rgb(0xADC6FF);
        const auto rim=[&](S32 i)
        {
            const F32 a=F_TWO_PI*i/48.f;
            const F32 x=std::cos(a),y=std::sin(a),radius=8.1f+.55f*std::cos(8.f*a);
            tint(mix(blue,sky,.44f+.43f*(u*y-v*x)));
            point(radius*x,radius*y);
        };
        for(S32 i=0;i<48;++i)
        {
            tint(blue);point(0,0);rim(i);rim(i+1);
        }
        tint(p.raised);
        for(F32 sign:{-1.f,1.f})
        {
            point(-4,sign*2.2f);point(-2.8f,sign*3.5f);point(.8f,0);
            point(-4,sign*2.2f);point(.8f,0);point(-1.7f,0);
        }
        point(.7f,-3.f);point(4.7f,-3.f);point(4.7f,-1.3f);
        point(.7f,-3.f);point(4.7f,-1.3f);point(.7f,-1.3f);
    }
    else if(p.world==Paper::World::Typeset)
    {
        // Eighteen strokes of a printer's rosette. Advance by a single tooth
        // between idle beats, so the proof mark rests perfectly registered.
        const F32 beat=F32(std::fmod(time/F_TWO_PI*2.f,1.f));
        const F32 k=llclamp((beat-.68f)/.32f,0.f,1.f);
        const F32 turn=k*k*(3.f-2.f*k);
        tint(rgb(0xFC5528));
        for(S32 i=0;i<18;++i)
        {
            const F32 a=(i+turn)*(F_TWO_PI/18.f);
            const F32 c=std::cos(a),s=std::sin(a);
            const auto dot=[&](F32 u,F32 v){point(u*c-v*s,u*s+v*c);};
            dot(0,-.66f);dot(8.4f,-.66f);dot(8.4f,.66f);
            dot(0,-.66f);dot(8.4f,.66f);dot(0,.66f);
        }
    }
    else if(p.world==Paper::World::Graffiti)
    {
        // A tilted aerosol can. Each fleck leaves the nozzle on its own arc.
        tint(p.ink);point(-10,-6);point(-3,-8);point(0,3);
        point(-10,-6);point(0,3);point(-7,5);
        tint(accent(p));point(-9,-5);point(-4,-6);point(-1,2);
        point(-9,-5);point(-1,2);point(-6,3);
        tint(p.face);point(-8,-3);point(-3,1);point(-4,-3);
        tint(p.rule);point(-7,5);point(0,3);point(-2,7);
        tint(p.ink);oval(-2,7,1.9f,1.2f);
        for(S32 i=0;i<7;++i)
        {
            const F32 progress=time*1.35f+.38f*F32(i);
            const F32 u=progress-std::floor(progress);
            const F32 drift=.95f*F32(i)-3.4f;
            tint(wetPaint(.2f*i)%(1.f-u*u));
            oval(1.f+13.f*u,6.5f+drift*u-9.f*u*u,1.2f-u*.7f,1.f-u*.4f);
        }
    }
    else if(p.world==Paper::World::Switchboard)
    {
        // Two brass jacks joined by a slack red cord. The lamps pass the call along.
        const auto cord=rgb(0xD23A2E);
        const F32 sag=5.f+.6f*std::sin(2.f*time);
        for(S32 i=0;i<3;++i)
        {
            const F32 x=6.f*F32(i-1);
            const F32 bulb=llmax(0.f,std::cos(2.f*time-F32(i)*F_TWO_PI/3.f));
            tint(rgb(0xFFAB36)%(.35f*bulb));oval(x,5.5f,3.4f,3.4f);
            tint(mix(rgb(0x80522D),rgb(0xFFDB77),bulb));oval(x,5.5f,1.8f,1.8f);
            tint(p.ink);oval(x-.45f,6.f,.55f,.55f);
        }
        for(F32 side:{-1.f,1.f})
        {
            const F32 x=side*9.f;
            tint(p.rule);oval(x,-1.f,3.8f,3.8f);
            tint(p.face);oval(x,-1.f,2.7f,2.7f);
            tint(cord);oval(x,-1.f,1.5f,1.5f);
            for(S32 i=0;i<6;++i)
            {
                const F32 u=F32(i)/6.f,v=F32(i+1)/6.f;
                const F32 a=sag*(u*u-1.f),b=sag*(v*v-1.f);
                point(x*u,a);point(x*u,a-2.f);point(x*v,b);
                point(x*v,b);point(x*u,a-2.f);point(x*v,b-2.f);
            }
        }
    }
    else if(p.world==Paper::World::Papercraft)
    {
        // The two wings hinge at the same crease as the crane on the fan.
        const F32 flap=std::cos(time*3.2f);
        tint(p.rule);point(-4,-1);point(4,0);point(6,4.f+4.f*flap);
        tint(p.ink);point(-5,-3);point(-10,6);point(-1,0);
        point(-10,6);point(-8,4);point(-14,2);
        tint(accent(p));point(-5,-3);point(14,4);point(4,-4);
        tint(rgb(0xE66E42));point(-5,-3);point(4,-4);point(-1,2);
        tint(p.ink);point(-2,1);point(5,-1);point(9,-5.f-4.f*flap);
        tint(accent(p));point(-2,1);point(1,-5);point(9,-5.f-4.f*flap);
    }
    else if(p.world==Paper::World::Ghostlight)
    {
        // A tiny Wisp floats under the lantern hood. At rest both eyes stay open.
        const F32 lift=std::sin(2.f*time)-.5f;
        const F32 eye=1.5f-1.2f*std::pow(llmax(0.f,-std::cos(1.5f*time)),48.f);
        const auto mist=accent(p);
        tint(mist%.14f);oval(0,lift,8.5f,7.f);
        tint(p.rule);point(-7,6);point(7,6);point(0,9);
        tint(mist);point(-3,lift-3);point(4,lift-3);point(5,lift-7);
        oval(0,lift,5.8f,5.2f);
        tint(mix(mist,p.ink,.73f));oval(0,lift+.5f,5.35f,4.5f);
        for(F32 s:{-1.f,1.f})
        {
            tint(p.face);oval(s*2.f,lift+.4f,.92f,eye);
            tint(rgb(0xFFAFBF));oval(s*3.5f,lift-1.f,1.f,.65f);
            const F32 x=10.5f*s,y=2.f*std::sin(2.f*time+s),shine=2.3f+.9f*std::cos(3.f*time+s);
            tint(mist);point(x-1.5f,y);point(x,y-shine);point(x+1.5f,y);
            point(x-1.5f,y);point(x+1.5f,y);point(x,y+shine);
        }
    }
    else if(p.rift)
    {
        // Rotating bipyramid. Faces turn around a fixed vertical spine.
        const F32 spin=.5f*time;
        const auto violet=rgb(0x9162F8),aqua=rgb(0x96F5FF);
        for(S32 i=0;i<6;++i)
        {
            const F32 a=spin+F_TWO_PI*i/6.f,b=a+F_TWO_PI/6.f;
            const F32 ax=7.f*std::cos(a),bx=7.f*std::cos(b);
            if(bx<=ax)continue;
            const F32 ay=2.4f*std::sin(a),by=2.4f*std::sin(b);
            const F32 light=.5f+.5f*std::cos((a+b)*.5f+1.4f);
            const auto face=mix(violet,aqua,light*light);
            tint(rgb(0xF3EEFF));point(0,9);
            tint(face);point(ax,ay);
            tint(mix(p.face,face,.68f));point(bx,by);
            tint(rgb(0x634BCB));point(0,-9);
            tint(mix(p.face,face,.54f));point(bx,by);
            tint(mix(face,p.ink,.36f));point(ax,ay);
        }
    }
    else
    {
        // Printed backs fan open in sequence beneath a garnet diamond.
        const bool dark=AeloAppearance::wildCardDark;
        const auto stock=dark?rgb(0x262328):rgb(0xFFF7E4);
        const auto gold=dark?rgb(0xF0C884):rgb(0x976D35);
        for(S32 side:{-1,1,0})
        {
            const F32 tilt=side*(.37f+.12f*std::sin(time*2.f+.42f*side));
            const F32 c=std::cos(tilt),s=std::sin(tilt);
            const auto card=[&](F32 x,F32 y)
            {
                point(x*c+(y+6.f)*s+side*3.f,y*c-x*s-(side?1.f:0.f));
            };
            const auto sheet=[&](F32 w,F32 h,const LLColor4& ink)
            {
                tint(ink);
                card(-w,-h);card(w,-h);card(w,h);
                card(-w,-h);card(w,h);card(-w,h);
            };
            sheet(5.5f,7.6f,gold);
            sheet(4.45f,6.55f,side?mix(stock,gold,.3f):stock);
            tint(side?gold:dark?rgb(0xFF7B76):rgb(0xAB2134));
            card(0,4);card(-2.6f,0);card(0,-4);
            card(0,4);card(0,-4);card(2.6f,0);
        }
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

inline void edge(const Paper& p,const LLRect& r,F32 time,F32 alpha)
{
    if(p.world==Paper::World::Drift || p.world==Paper::World::Chroma || p.world==Paper::World::Frequency || p.world==Paper::World::Mono)return;
    if(r.getWidth()<60 || r.getHeight()<9)return;
    const F32 t=moves(p)?time:0.f;
    if(p.world==Paper::World::Typeset)
    {
        // Print the lead rule in one flat spot colour. Keep this mark in the
        // first three rows even on the smallest draggable utility window.
        const S32 end=r.mLeft+llclamp(r.getWidth()/5,24,150);
        gl_rect_2d(r.mLeft,r.mTop,end,r.mTop-3,rgb(0xFC5528)%alpha);
        return;
    }
    const S32 y=r.mTop-1,from=r.mLeft+12,wide=r.getWidth()-24;
    const auto light=p.world!=Paper::World::None?accent(p):p.rift?rgb(0xD8F7FF):rgb(0xF8D684);
    // Each theme lights its top edge in its own way. One pixel, outside the
    // reading area, and the clock comes back to where it started.
    const F32 seconds=t*6.f/F_TWO_PI;
    const auto dash=[&](F32 a,F32 b,const LLColor4& c)
    {
        const S32 x0=llmax(from,from+ll_round(a)),x1=llmin(from+wide,from+ll_round(b));
        if(x1>x0)gl_rect_2d(x0,y+1,x1,y,c);
    };
    if(p.world==Paper::World::Graffiti)
    {
        // Wet beads of every paint run along the keyline.
        const S32 count=llclamp(wide/70,2,8);
        for(S32 i=0;i<count;++i)
        {
            F32 u=seconds/6.f+F32(i)/count;
            u-=std::floor(u);
            const F32 x=u*wide,fade=alpha*llmin(1.f,10.f*u*(1.f-u));
            const auto wet=wetPaint(.2f*i);
            dash(x-14.f,x,wet%(.5f*fade));dash(x,x+5.f,wet%fade);
        }
    }
    else if(p.world==Paper::World::Switchboard)
    {
        // Lamps along the board answer one after another.
        const S32 count=llclamp(wide/46,3,12);
        for(S32 i=0;i<count;++i)
        {
            const F32 x=wide*(i+.5f)/count,lit=std::pow(.5f+.5f*std::cos(2.f*t-i*F_TWO_PI/count),6.f);
            dash(x-3.f,x+4.f,p.rule%(.35f*alpha));
            dash(x-3.f,x+4.f,rgb(0xFFD684)%(lit*alpha));
        }
    }
    else if(p.world==Paper::World::Papercraft)
    {
        // A cutting line. The blade goes along it, dash by dash.
        const F32 blade=.5f-.5f*std::cos(.5f*t);
        for(S32 x=0;x+5<wide;x+=10)
        {
            const F32 near_=llmax(0.f,1.f-std::abs(F32(x)/wide-blade)*wide/44.f);
            dash(F32(x),F32(x+5),mix(p.rule,light,near_)%(alpha*(.22f+.78f*near_)));
        }
    }
    else if(p.world==Paper::World::Ghostlight)
    {
        // Two lights leave the middle, reach the corners and come home.
        const F32 away=.5f-.5f*std::cos(t);
        for(F32 side:{-1.f,1.f})for(S32 i=0;i<7;++i)
        {
            const F32 x=.5f*wide+side*(away*(.5f*wide-6.f)-5.f*i*std::sin(t));
            dash(x-2.f,x+3.f,light%(alpha*(1.f-i/7.f)*.8f));
        }
    }
    else if(p.rift)
    {
        // A comet, always the same way round.
        F32 u=seconds/4.f;
        u-=std::floor(u);
        const F32 x=u*(wide+90.f);
        for(S32 i=0;i<15;++i)dash(x-6.f*(i+1),x-6.f*i,mix(light,rgb(0x9162F8),i/15.f)%(alpha*(1.f-i/15.f)));
    }
    else
    {
        // Foil catches the light once as you pass.
        F32 u=seconds/4.f;
        u-=std::floor(u);
        const F32 x=u*u*(3.f-2.f*u)*(wide+120.f)-60.f;
        for(S32 i=-10;i<=10;++i)dash(x+i*5.f-2.5f,x+i*5.f+2.5f,light%(alpha*(1.f-std::abs(i)/11.f)));
    }
}
// Vesper, Thorn and Murmur frames are drawn in llaelonightwindows.inc.
// The dark Signatures: drawn in llaelonightwindows.inc.
namespace Night
{
inline void key(const Paper& p,const LLRect& r,bool solid,bool focus,F32 down,F32 lit,F32 opacity);
inline void field(const Paper& p,const LLRect& r,F32 focus,F32 alpha);
inline void row(const Paper& p,const LLRect& r,F32 hover,F32 chosen,F32 alpha);
inline void slider(const Paper& p,const LLRect& box,bool across,F32 from,F32 to,F32 place,F32 size,F32 hot,F32 alpha);
}
// Void's are in llaelovoidwindows.inc.
namespace Hollow
{
inline void window(const Paper& p,const LLRect& r,F32 alpha,bool animate);
inline void card(const Paper& p,const LLRect& r,F32 alpha,F32 heat);
inline void header(const Paper& p,const LLRect& r,S32 band,F32 alpha);
inline void key(const Paper& p,const LLRect& r,bool solid,bool focus,F32 down,F32 lit,F32 opacity);
inline void row(const Paper& p,const LLRect& r,F32 hover,F32 chosen,F32 alpha);
inline void field(const Paper& p,const LLRect& r,F32 focus,F32 alpha);
inline void slider(const Paper& p,const LLRect& box,bool across,F32 from,F32 to,F32 place,F32 size,F32 hot,F32 alpha);
}
// Paradox's are in llaeloparadoxwindows.inc.
namespace Rupture
{
inline void window(const Paper& p,const LLRect& r,F32 alpha,bool animate);
inline void card(const Paper& p,const LLRect& r,F32 alpha,F32 heat);
inline void header(const Paper& p,const LLRect& r,S32 band,F32 alpha);
inline void key(const Paper& p,const LLRect& r,bool solid,bool focus,F32 down,F32 lit,F32 opacity);
inline void row(const Paper& p,const LLRect& r,F32 hover,F32 chosen,F32 alpha);
inline void field(const Paper& p,const LLRect& r,F32 focus,F32 alpha);
inline void slider(const Paper& p,const LLRect& box,bool across,F32 from,F32 to,F32 place,F32 size,F32 hot,F32 alpha);
}
inline void nightCard(const Paper& p,const LLRect& r,F32 alpha,F32 heat=0.f);
inline void nightWindow(const Paper& p,const LLRect& r,F32 alpha,bool animate);
inline void nightHeader(const Paper& p,const LLRect& r,S32 header,F32 alpha);
inline void window(const Paper& p,const LLRect& r,F32 alpha,bool animate=true)
{
    if(r.isEmpty() || alpha<=0.f)return;
    if(nightEdition(p))return nightWindow(p,r,alpha,animate);
    if(p.world==Paper::World::Mono)
    {
        // The same uninterrupted matte surface as the MONO drawer. The
        // hairline remains a single logical pixel at every window size.
        const F32 radius=llclamp(.06f*llmin(r.getWidth(),r.getHeight()),9.f,22.f);
        plate(p,r,mix(p.face,p.ink,.13f),p.face,alpha,radius);
        return;
    }
    if(p.world==Paper::World::Frequency)
    {
        plate(p,r,p.rule,p.face,alpha,14.f);
        if(r.getWidth()<76 || r.getHeight()<44)return;
        // Inset signal strip. The moving reflection never passes under the controls.
        const F32 t=Isoline::phase(animate && moves(p));
        const S32 w=llmin(288,r.getWidth()-48),l=r.mLeft+(r.getWidth()-w)/2;
        const F32 sweep=.5f+.45f*std::sin(t);
        for(S32 i=0;i<32;++i)
        {
            const F32 u=F32(i)/31.f, d=u-sweep;
            const F32 brightness=.21f+.66f/(1.f+96.f*d*d);
            const auto c=mix(accent(p),rgb(0xAD90FF),u);
            gl_rect_2d(l+w*i/32,r.mBottom+3,l+w*(i+1)/32,r.mBottom+2,c%(brightness*alpha));
        }
        return;
    }
    if(p.world==Paper::World::Chroma)
    {
        constexpr F32 radius=18.f;
        plate(p,r,p.rule,p.face,alpha,radius);
        // Your color stands in the foot of the window and never quite rests.
        if(r.getHeight()>=44)
            Liquid::tide(r,radius,Liquid::dye(AeloAppearance::chromaPigment),llclamp(.05f*r.getHeight(),5.f,14.f),
                Isoline::phase(animate && moves(p)),.92f*alpha);
        chromaRim(r,radius,Isoline::phase(animate && moves(p)),alpha);
        return;
    }
    if(p.world==Paper::World::Drift)
    {
        // Keep the reading surface matte. Let the light move at the foot
        // of the sheet without changing the contrast of text and controls.
        const F32 t=Isoline::phase(animate && moves(p));
        const F32 radius=llmin(16.f,.5f*llmin(r.getWidth(),r.getHeight()));
        AurexaProfileDraw::rounded(r,radius,p.raised%alpha,p.rule%alpha);
        LLRect inner(r);inner.stretch(-1);
        const auto wash=mix(rgb(0xE6E3FF),rgb(0xDBEDFF),.5f+.5f*std::sin(t));
        if(!inner.isEmpty())AurexaProfileDraw::rounded(inner,llmax(0.f,radius-1.f),p.face%alpha,mix(p.face,wash,.56f)%alpha);
        return;
    }
    plate(p,r,p.rule,p.face,alpha,p.rift?12.f:10.f);
    if(p.world==Paper::World::Typeset)
    {
        edge(p,r,0.f,alpha);
        return;
    }
    const F32 t=Isoline::phase(animate && moves(p));
    if(r.getWidth()>=112 && r.getHeight()>=64)
    {
        const auto metal=p.rift?rgb(0xA596FF):p.rule;
        const S32 y=r.mBottom+4,cx=r.getCenterX();
        // Hairline rails sit inside the bottom margin, clear of resize handles.
        gl_rect_2d(r.mLeft+15,y+1,cx-10,y,metal%(.45f*alpha));
        gl_rect_2d(cx+10,y+1,r.mRight-15,y,metal%(.45f*alpha));
        diamond(cx,y,3,accent(p)%alpha);
        for(S32 sign:{-1,1})
        {
            const S32 side=sign<0?r.mLeft+2:r.mRight-3;
            const S32 height=llmin(52,r.getHeight()/4);
            if(p.rift)
            {
                // A pair of light pulses travels up the crystal cuts.
                const S32 track=ll_round((.5f+.5f*std::sin(2.f*t+.7f*sign))*(height-6));
                const S32 at=sign<0?r.mBottom+12+track:r.mTop-12-track;
                gl_rect_2d(side,at+5,side+1,at-5,metal%(.55f*alpha));
                gl_rect_2d(side,at+2,side+1,at-2,rgb(0xCCF6FF)%alpha);
            }
            else
            {
                gl_rect_2d(side,r.mTop-10,side+1,r.mTop-10-height,metal%(.38f*alpha));
                gl_rect_2d(side,r.mBottom+10+height,side+1,r.mBottom+10,metal%(.38f*alpha));
            }
            diamond(cx+sign*7,y,1,metal%alpha);
        }
    }
    if(t!=0.f)edge(p,r,t,alpha);
}
// Drawn in llaelosignaturetitles.inc. open and rouse are the seconds since the
// window appeared and since it last came forward, shown how far it is in front.
inline void title(const Paper& p,const LLRect& r,S32 header,F32 wordsTo,F32 keys,bool front,F32 alpha,
                  F32 open,F32 rouse,F32 shown);
inline void source(const LLRect& r,S32 header,F32 wordsTo,F32 keys,F32 alpha,F32 open,F32 rouse,F32 shown);
inline void companion(const LLRect& r,S32 header,F32 wordsTo,F32 keys,F32 alpha,F32 open,F32 rouse,F32 shown);
inline void button(const Paper& p,const LLRect& r,bool solid,bool focus,F32 down,F32 heat,F32 alpha,bool rim)
{
    const F32 lit=llclamp(heat+.45f*down,0.f,1.f);
    const auto foil=accent(p);
    if(!rim && !solid && !focus && lit<.01f)return;
    if(nightEdition(p))return Night::key(p,r,solid,focus,down,lit,alpha*((rim||solid||focus)?1.f:lit));
    if(p.world==Paper::World::Mono)
    {
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto fill=solid?mix(p.ink,foil,lit):mix(p.raised,p.ink,.085f*lit+.045f*down);
        const auto line=focus?(solid?p.muted:foil):solid?fill:mix(fill,p.ink,.035f+.11f*lit);
        return plate(p,r,line,fill,opacity,llmin(22.f,.5f*r.getHeight()));
    }
    if(p.world==Paper::World::Frequency)
    {
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto fill=solid?mix(foil,p.ink,.18f+.40f*lit):mix(p.raised,foil,.14f*lit);
        const auto line=focus?p.ink:solid?foil:mix(p.rule,foil,lit);
        plate(p,r,line,fill,opacity,llmin(11.f,.34f*r.getHeight()));
        if(lit>.02f && r.getWidth()>=36 && r.getHeight()>=22)
        {
            const auto light=solid?p.face:foil;
            const S32 pos=r.mLeft+9+ll_round((r.getWidth()-18)*lit);
            gl_rect_2d(pos-3,r.mBottom+4,pos+3,r.mBottom+2,light%(lit*opacity));
        }
        return;
    }
    if(p.world==Paper::World::Chroma)
    {
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        if(r.getHeight()>72 || r.getHeight()>r.getWidth()+4)
        {
            // A tile is too big for a tube: the color rises inside its frame.
            plate(p,r,focus?p.ink:solid?foil:mix(p.rule,foil,lit),solid?mix(p.ink,foil,.58f*lit):p.raised,opacity,14.f);
            if(!solid)Liquid::tide(r,14.f,Liquid::dye(AeloAppearance::chromaPigment),(.34f*lit+(focus?.12f:0.f))*r.getHeight(),Isoline::phase(moves(p)),opacity);
            return;
        }
        // A button is a glass tube. It fills as you reach for it and is full when pressed.
        Liquid::Body tube(r,solid?.88f+.14f*lit:llmax(focus?.17f:0.f,1.02f*lit));
        tube.time=Isoline::phase(moves(p));
        tube.ripple=tube.time!=0.f && r.getHeight()>15?.030f*lit:0.f;
        const auto liquid=solid?mix(p.ink,foil,.34f+.30f*lit):Liquid::dye(AeloAppearance::chromaPigment);
        const auto top=solid?mix(p.raised,foil,.62f):mix(p.raised,p.ink,.05f+.05f*lit),low=solid?mix(p.raised,foil,.42f):mix(p.raised,p.face,.45f);
        Liquid::vessel(tube,top,low,liquid,opacity,focus?1.f:.6f*lit,solid?0.f:lit*lit);
        return;
    }
    if(p.world==Paper::World::Drift)
    {
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto fill=solid?mix(p.ink,foil,lit):mix(p.raised,rgb(0xE9EFFF),lit);
        const auto line=focus?(solid?p.ink:foil):solid?fill:mix(p.rule,rgb(0xADC6FF),lit);
        return plate(p,r,line,fill,opacity,r.getHeight()*.5f);
    }
    if(p.world==Paper::World::Typeset)
    {
        if(r.isEmpty())return;
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto line=focus?foil:solid?p.ink:mix(p.rule,p.ink,lit);
        const auto fill=solid?mix(p.ink,p.face,.1f*down):mix(p.raised,p.ink,.08f*lit+.06f*down);
        plate(p,r,line,fill,opacity);
        if((focus || lit>.01f) && r.getWidth()>14 && r.getHeight()>=12)
        {
            const S32 end=r.mLeft+ll_round(r.getWidth()*(focus?1.f:lit));
            if(end>r.mLeft)gl_rect_2d(r.mLeft,r.mBottom+2,end,r.mBottom,rgb(0xFC5528)%opacity);
        }
        return;
    }
    if(p.world==Paper::World::Graffiti)
    {
        // A sticker with a white keyline. Paint runs along its foot under the
        // pointer and hangs there in a drop.
        if(r.isEmpty())return;
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto edge=focus?p.ink:solid?mix(foil,p.ink,.55f):mix(p.rule,foil,lit);
        const auto top=solid?mix(foil,p.ink,.16f):mix(p.raised,foil,.10f*lit);
        const auto foot=solid?mix(foil,p.face,.06f):mix(p.raised,p.face,.45f);
        AurexaProfileDraw::rounded(r,6.f,edge%opacity,mix(edge,p.face,focus?0.f:.22f)%opacity);
        LLRect inset(r);
        inset.stretch(focus && llmin(r.getWidth(),r.getHeight())>=16?-2:-1);
        if(inset.isEmpty())return;
        AurexaProfileDraw::rounded(inset,5.f,mix(top,foot,down)%opacity,mix(foot,top,down)%opacity);
        if(lit<.01f || inset.getWidth()<38 || inset.getHeight()<17)return;
        const S32 x=inset.mLeft+6,y=inset.mBottom+4,stop=x+ll_round(F32(inset.getWidth()-12)*lit);
        const auto paint=(solid?p.face:foil)%opacity;
        gl_rect_2d(x,y,stop,y-2,paint);
        gl_rect_2d(stop-3,y,stop,y-2-ll_round(2.f*lit),paint);
        return;
    }
    if(p.world==Paper::World::Papercraft)
    {
        if(r.isEmpty())return;
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto edge=focus?p.ink:mix(p.rule,foil,lit);
        const auto lip=solid?mix(foil,p.face,.025f):mix(p.raised,p.rule,.11f*lit);
        const auto foot=solid?foil:mix(p.raised,rgb(0xF2C484),.34f);
        const F32 corner=3.f+2.f*lit;
        bevel(r,corner,edge%opacity,mix(edge,p.face,focus?0.f:.38f)%opacity);
        LLRect inset(r);
        const S32 pad=focus && llmin(r.getWidth(),r.getHeight())>=16?2:1;
        inset.stretch(-pad);
        if(inset.isEmpty())return;
        bevel(inset,corner-1.f,mix(lip,foot,down)%opacity,mix(foot,lip,down)%opacity);
        if(inset.getWidth()<38 || inset.getHeight()<17)return;
        // Turn back a corner, keeping the text, icon and hit box still.
        const F32 x=F32(inset.mRight),y=F32(inset.mBottom);
        const F32 fold=6.f+lit*2.f-down;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4fv(((solid?p.face:p.rule)%opacity).mV);
        gGL.vertex2f(x-fold,y);gGL.vertex2f(x,y+fold);gGL.vertex2f(x-fold,y+fold);
        gGL.color4fv((rgb(0xF8CB81)%opacity).mV);
        gGL.vertex2f(x-fold,y);gGL.vertex2f(x,y+fold);gGL.vertex2f(x-fold*.73f,y+fold*.72f);
        gGL.end();
        return;
    }
    if(p.world==Paper::World::Switchboard || p.world==Paper::World::Ghostlight)
    {
        if(r.isEmpty())return;
        const bool exchange=p.world==Paper::World::Switchboard;
        const F32 radius=exchange?5.f:10.f;
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto bezel=exchange?mix(p.rule,foil,lit):mix(foil,p.rule,lit);
        const auto edgeColor=focus?(exchange?foil:p.rule):mix(p.face,bezel,.65f+.35f*lit);
        const auto low=exchange?rgb(0x603F25):rgb(0x1D687A);
        AurexaProfileDraw::rounded(r,radius,mix(edgeColor,p.ink,.19f)%opacity,
            (focus?edgeColor:mix(edgeColor,low,.52f))%opacity);
        LLRect inner(r);
        const S32 inset=focus && llmin(r.getWidth(),r.getHeight())>=16?2:1;
        inner.stretch(-inset);
        if(inner.isEmpty())return;

        // Ivory keys seated in walnut, or mint glass catching light from below.
        // The label uses the dark face ink on selected keys and stays anchored.
        const auto cap=exchange?p.ink:foil;
        const auto crown=solid?mix(cap,rgb(0xFFFFFF),.35f):mix(p.raised,foil,.04f+.09f*lit);
        const auto foot=solid?mix(cap,exchange?p.rule:rgb(0x43C3D0),.65f):mix(p.raised,p.face,.35f);
        const auto upper=exchange?crown:foot,lower=exchange?foot:crown;
        AurexaProfileDraw::rounded(inner,radius-F32(inset),mix(upper,lower,down)%opacity,
            mix(lower,upper,down)%opacity);
        if(r.getWidth()>36 && r.getHeight()>=20 && lit>.02f)
        {
            const S32 mid=r.getCenterX(),half=ll_round((F32(r.getWidth())*.5f-11.f)*lit);
            const S32 y=exchange?r.mTop-4:r.mBottom+3;
            const auto glow=solid?p.face:exchange?rgb(0xFFCE73):foil;
            gl_rect_2d(mid-half,y+1,mid+half+1,y,glow%(.52f*lit*opacity));
            if(exchange)
            {
                gl_rect_2d(mid-half-1,y+2,mid-half+2,y-1,glow%(.7f*lit*opacity));
                gl_rect_2d(mid+half-1,y+2,mid+half+2,y-1,glow%(.7f*lit*opacity));
            }
            else diamond(mid,y,2,glow%(.9f*lit*opacity));
        }
        return;
    }
    const auto fill=solid?mix(foil,p.ink,.16f*lit):mix(p.raised,foil,.13f*lit);
    plate(p,r,focus?foil:mix(p.rule,foil,lit),fill,alpha,p.rift?6.f:8.f);
    if(lit>.02f && r.getWidth()>36 && r.getHeight()>=20)
    {
        const S32 middle=r.getCenterX();
        const S32 half=ll_round((r.getWidth()*.5f-10.f)*lit);
        const auto edgeInk=solid?p.face:p.rift?rgb(0xCFF2FF):p.rule;
        const S32 y=down>.35f?r.mBottom+2:r.mTop-3;
        gl_rect_2d(middle-half,y+1,middle+half,y,edgeInk%(.72f*lit*alpha));
    }
}
inline void draw(const Paper& p,Surface role,const LLRect& r,F32 alpha,F32 hover,bool animate)
{
    switch(role)
    {
        case Surface::Window:return window(p,r,alpha,animate);
        case Surface::TopBar: case Surface::Compass:
        case Surface::Dock: case Surface::VerticalDock:
            // The Night HUDs draw their own bars; keep the frames for windows.
            if(nightEdition(p))return plate(p,r,mix(p.rule,p.ink,.12f),p.face,alpha,nightRadius(p));
            return window(p,r,alpha,animate);
        case Surface::Panel: case Surface::Chat:return plate(p,r,p.rule,p.raised,alpha);
        case Surface::Field: case Surface::FieldFocused:
            if(nightEdition(p))return Night::field(p,r,role==Surface::FieldFocused?1.f:0.f,alpha);
            if(p.world==Paper::World::Chroma)return Liquid::field(p,r,role==Surface::FieldFocused?1.f:0.f,alpha);
            if(p.world==Paper::World::Drift || p.world==Paper::World::Mono)
                return plate(p,r,role==Surface::FieldFocused?accent(p):p.rule,p.raised,alpha,llmin(16.f,r.getHeight()*.5f));
            return plate(p,r,role==Surface::FieldFocused?accent(p):p.rule,p.face,alpha);
        default:break;
    }
    button(p,r,false,role==Surface::Selected||role==Surface::UtilitySelected,
           role==Surface::Pressed||role==Surface::UtilityPressed?1.f:0.f,hover,alpha,true);
}
}
