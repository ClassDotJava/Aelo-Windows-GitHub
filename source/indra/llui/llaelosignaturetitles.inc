// SPDX-License-Identifier: LGPL-2.1-only
// The title bars of the Signature windows. Each theme plays a small scene of
// its own between the window's name and its buttons. It plays only in the
// window in front, and holds a finished pose in the others and at rest.
namespace SignatureFinish
{
using Isoline::bend;
using Isoline::ease;
using Isoline::put;
using Isoline::unit;

// The free span of a title bar and how far its scene has come.
struct Scene
{
    const Paper& p;
    F32 l,e,mid,half;       // ends, middle height and half height
    F32 time,alpha;         // seconds, 0..120, at rest always the same pose
    F32 open,rouse,shown;   // arrived, came to the front, is in front
    bool live;
    F32 axis=0.f;           // the middle of the window, under the crest of its frame
    F32 width() const { return e-l; }
    F32 wave(F32 seconds,F32 from=0.f) const { return std::sin(F_TWO_PI*time/seconds+from); }
};
inline void disc(F32 x,F32 y,F32 rx,F32 ry,const LLColor4& in,const LLColor4& out)
{
    const auto& ring=AurexaProfileDraw::unitCircle();
    constexpr S32 stride=AurexaProfileDraw::circleSegments/24;
    gGL.begin(LLRender::TRIANGLE_FAN);
    put(x,y,in);
    for(S32 i=0;i<=AurexaProfileDraw::circleSegments;i+=stride)put(x+rx*ring[i].mV[VX],y+ry*ring[i].mV[VY],out);
    gGL.end();
}
inline void disc(F32 x,F32 y,F32 r,const LLColor4& c) { disc(x,y,r,r,c,c); }
// A quadrilateral from four corners, with a lighter or darker second side.
inline void quad(const std::array<std::array<F32,2>,4>& at,const LLColor4& a,const LLColor4& b)
{
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i:{0,1,2,0,2,3})put(at[i][0],at[i][1],i<2?a:b);
    gGL.end();
}
// A bar that never leaves the scene's span.
inline void bar(const Scene& s,F32 x0,F32 x1,F32 y0,F32 y1,const LLColor4& c)
{
    x0=llmax(x0,s.l);x1=llmin(x1,s.e);
    if(x1>x0)quad({{{x0,y0},{x1,y0},{x1,y1},{x0,y1}}},c,c);
}

// A miniature Glide timeline lives in the space left by the title.
// The playhead glides past fixed marks and raises only the nearest ticks.
inline void monoTimeline(const Scene& s)
{
    const F32 span=llmin(170.f,s.width()-12.f),left=s.e-span-6.f;
    // It winds up from the start whenever the window comes forward.
    const F32 pos=(s.live?.5f-.46f*s.wave(6.f,F_PI*.5f):.5f)*(s.live?ease(unit(s.rouse/.75f)):1.f);
    const F32 head=left+pos*span;
    const S32 count=llmax(2,S32(span/5.f));
    for(S32 i=0;i<=count;++i)
    {
        const F32 x=left+span*F32(i)/count;
        const F32 d=(x-head)/11.f,light=1.f/(1.f+d*d);
        // The marks stand up one after another while the window arrives.
        const F32 grown=s.live?ease(unit((s.open-.10f-.34f*F32(i)/count)/.34f)):1.f;
        const F32 h=((i%5?1.4f:2.8f)+s.half*.30f*light)*grown;
        const auto ink=mix(s.p.muted,s.p.ink,light);
        bar(s,x-.55f,x+.55f,s.mid-h,s.mid+h,ink%(s.alpha*(x<head?.7f:.35f)));
    }
    bar(s,head-.9f,head+.9f,s.mid-s.half, s.mid+s.half,accent(s.p)%s.alpha);
    disc(head,s.mid,2.55f,s.p.face%s.alpha);
    disc(head,s.mid,1.7f,accent(s.p)%s.alpha);
}

// A narrow stereo signal runs through the playhead. Keep the meter out of
// the title and window controls even when the window is resized mid-beat.
inline void equalizer(const Scene& s)
{
    const F32 beat=s.live?frequencyLevel:0.f;
    const F32 width=llmin(340.f,s.width()),left=s.l+.5f*(s.width()-width);
    const S32 count=llmax(2,S32(width/4.f));
    for(S32 i=0;i<count;++i)
    {
        const F32 u=(i+.5f)/count, x=left+u*width;
        const F32 fade=std::sin(F_PI*u);
        const F32 sample=std::abs(s.wave(2.f,u*47.f)+.6f*s.wave(1.5f,u*151.f));
        const F32 height=s.half*llmin(1.f,.10f+fade*(.14f+.35f*sample+.24f*beat));
        const auto c=mix(rgb(0x61E6FF),rgb(0xB29AFF),u);
        bar(s,x-1.f,x+1.f,s.mid-height,s.mid+height,c%(s.alpha*(.18f+.82f*fade)));
    }
    const F32 head=left+.5f*width;
    bar(s,head-1.f,head+1.f,s.mid-s.half,s.mid+s.half,rgb(0xFFBB74)%s.alpha);
}

// A drop peels off one pool and is absorbed by the other. Blend squared
// cross-sections so the neck narrows smoothly and can split into two arcs.
inline void capillary(const Scene& s)
{
    const F32 r=llmin(s.half*.90f,s.width()/7.8f);
    const F32 end=s.e-1.14f*r, start=end-5.5f*r;
    const F32 u=.5f+.5f*s.wave(5.f), bead=start+u*(end-start);
    const F32 light=.19f*s.wave(5.f,1.57f);
    const auto pearl=rgb(0xFFFCFF), pigment=AeloAppearance::chromaPigment;
    const auto shade=mix(pigment,rgb(0x0A0A12),.61f), glow=mix(pigment,pearl,.48f);
    const auto join=[](F32 a,F32 b)
    {
        const F32 k=llmax(0.f,.68f-std::abs(a-b));
        return llmax(a,b)+k*k/(4.f*.68f);
    };
    // Each strip runs from silver to pigment and back to a hairline glint.
    for(S32 band=0;band<4;++band)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(S32 i=0;i<=80;++i)
        {
            const F32 x=start+r*(7.5f*i/80.f-1.f);
            const auto cap=[&](F32 cx,F32 volume)
            {
                const F32 d=(x-cx)/r;
                return volume-d*d;
            };
            const F32 h2=join(join(cap(start,.83f-.24f*u),cap(end,.59f+.24f*u)),cap(bead,.21f));
            const F32 h=r*std::sqrt(llmax(h2,0.f)),a=s.alpha*unit(h);
            const F32 cospec=std::cos(F_TWO_PI*(x-start)/(2.75f*r)+light*4.f);
            const auto spec=mix(glow,pearl,.65f+.34f*cospec);
            const auto at=[&](F32 dy,const LLColor4& ink){put(x,s.mid+dy*h,ink%a);};
            if(band==0){at(-1.f,glow);at(-.65f,pigment);}
            if(band==1){at(-.65f,pigment);at(.29f+light,shade);}
            if(band==2){at(.29f+light,shade);at(.68f+light,spec);}
            if(band==3){at(.68f+light,spec);at(1.f,pigment);}
        }
        gGL.end();
    }
}

// Drift: a reel of little cards. The one in front leaves, the next moves up.
inline void reel(const Scene& s)
{
    static const std::array tones{0x285EFFu,0xFF8A3Cu,0x15161Cu,0x8FB4FFu,0xB49BFFu,0x4FD0C0u};
    const F32 tall=s.half*2.f, wide=tall*.80f, step=wide*.74f;
    const S32 count=llmin(6,S32((s.width()-wide)/step)+1);
    const F32 beat=s.time/3.f, whole=std::floor(beat), gone=ease((beat-whole-.70f)/.30f);
    const F32 start=s.e-wide*.6f-step*F32(count-1);
    for(S32 k=count;k>=0;--k)
    {
        const F32 d=F32(k)-gone, come=ease((s.open-.06f*k)/.5f);
        const F32 a=s.alpha*come*(d<0.f?1.f+d:unit(F32(count)-d));
        if(a<.02f)continue;
        const F32 size=1.f-.085f*llmax(0.f,d);
        const Isoline::Spot c{start+d*step*(.98f-.03f*d)+(1.f-come)*18.f,s.mid+(d<0.f?-d*4.f:0.f)};
        const AurexaProfileDraw::Placed lean(c[0],c[1],-5.f+2.4f*d,size,size);
        const S32 w=ll_round(wide*.5f),h=ll_round(tall*.5f);
        const auto tone=rgb(tones[(S32(whole)+k)%S32(tones.size())]);
        AurexaProfileDraw::rounded(LLRect(-w-1,h,w+1,-h-2),4.f,rgb(0x263451)%(.14f*a),rgb(0x263451)%(.14f*a));
        AurexaProfileDraw::rounded(LLRect(-w,h,w,-h),3.5f,s.p.raised%a,s.p.raised%a);
        AurexaProfileDraw::rounded(LLRect(-w+2,h-2,w-2,-h+6),2.f,mix(tone,s.p.raised,.34f)%a,tone%a);
        gl_rect_2d(-w+2,-h+4,w-6,-h+3,s.p.rule%a);
    }
}

// Typeset: a halftone ramp. The roller passes over it and presses the dots.
inline void halftone(const Scene& s)
{
    const F32 end=s.e-47.f, from=llmax(s.l,end-190.f), pitch=4.5f;
    const S32 rows=llclamp(S32(s.half*2.f/pitch),2,5), columns=S32((end-from)/pitch);
    const F32 roller=s.live?std::fmod(s.time,6.f)/2.2f:9.f;
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<columns;++i)
    {
        const F32 u=(i+.5f)/llmax(1.f,F32(columns)), x=from+(i+.5f)*pitch;
        if(u>ease(s.open/.75f))break;
        const F32 press=std::exp(-60.f*(u-roller)*(u-roller));
        const auto ink=mix(s.p.ink,rgb(0xFC5528),unit(1.3f*press))%(s.alpha*(.42f+.40f*s.shown));
        for(S32 j=0;j<rows;++j)
        {
            const F32 y=s.mid+(j-.5f*(rows-1))*pitch, at=x+(j%2?.5f*pitch:0.f);
            const F32 r=.35f+1.75f*u*u+.8f*press;
            for(const auto& way:{std::array<F32,4>{-1,0,0,1},std::array<F32,4>{0,1,1,0},std::array<F32,4>{1,0,0,-1},std::array<F32,4>{0,-1,-1,0}})
            {
                put(at,y,ink);put(at+r*way[0],y+r*way[1],ink);put(at+r*way[2],y+r*way[3],ink);
            }
        }
    }
    gGL.end();
}

// Graffiti: one fat line is sprayed along the bar. It stays wet: it shines,
// drips, and gets a fresh coat whenever its window comes to the front.
inline void sprayLine(const Scene& s)
{
    const F32 wide=llmin(250.f,s.width()-8.f), l=.5f*(s.l+s.e-wide);
    const F32 head=s.live?ease(unit(s.open/.8f)):1.f, coat=s.live && s.open>1.2f?unit(s.rouse/.9f):1.f;
    const auto black=rgb(0x07060A), white=rgb(0xFFFFFF);
    const F32 drift=s.live?s.time/60.f:0.f;
    const auto middle=[&](F32 u){return s.mid+s.half*(.29f+.17f*std::sin(u*8.2f+.6f));};
    const auto fat=[&](F32 u){return s.half*(.36f+.07f*std::sin(u*13.f+2.f)+.04f*std::sin(u*31.f))*std::sqrt(unit(14.f*u)*unit(14.f*(1.f-u)));};
    const S32 count=llclamp(S32(wide/4.f),12,64);
    const auto line=[&](F32 more,auto&& tint)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(S32 i=0;i<=count;++i)
        {
            const F32 u=head*i/count, x=l+wide*u, y=middle(u), h=fat(u);
            const F32 r=h>.01f?h+more:0.f;
            const auto c=tint(u)%s.alpha;
            put(x,y+r,c);put(x,y-r,c);
        }
        gGL.end();
    };
    // Five drops, each on its own clock. They hang, run and dry.
    struct Drop { F32 u,wait,far_; };
    constexpr Drop drops[]={{.13f,0.f,.80f},{.30f,4.6f,.55f},{.49f,2.1f,1.f},{.67f,7.3f,.62f},{.86f,5.2f,.88f}};
    const auto hang=[&](const Drop& d,F32 more,const LLColor4& c)
    {
        if(d.u>head)return;
        const F32 clock=s.live?std::fmod(s.time+d.wait,10.f):6.f;
        const F32 run=ease(unit(clock/4.5f))*(1.f-ease(unit((clock-8.6f)/1.4f)));
        const F32 x=l+wide*d.u, y=middle(d.u)-.6f*fat(d.u), foot=s.mid-s.half+2.6f;
        const F32 end=y-(y-foot)*d.far_*run, r=1.55f+more;
        bar(s,x-r,x+r,end,y,c%s.alpha);
        disc(x,end,r+.35f,c%s.alpha);
    };
    const auto each=[&](F32 more,const LLColor4* one)
    {
        for(const auto& d:drops)hang(d,more,one?*one:wetPaint(.8f*d.u+drift));
    };
    each(2.f,&white);line(2.f,[&](F32){return white;});
    each(1.f,&black);line(1.f,[&](F32){return black;});
    each(0.f,nullptr);
    line(0.f,[&](F32 u)
    {
        const F32 fresh=coat<1.f?1.f-unit(std::abs(u-coat)*7.f):0.f;
        return mix(wetPaint(.8f*u+drift),white,.75f*fresh);
    });
    // Light lies along the top of the wet paint, and a glint goes over it.
    const F32 glint=s.live?std::fmod(s.time/5.f,1.f)*1.5f-.25f:.3f;
    Isoline::trace(count,[&](S32 i)
    {
        const F32 u=head*i/(count-1);
        return Isoline::Spot{l+wide*u,middle(u)+.45f*fat(u)};
    },[&](S32 i)
    {
        const F32 u=head*i/(count-1);
        return white%(s.alpha*unit(10.f*u)*unit(10.f*(1.f-u))*(.28f+.62f*unit(1.f-std::abs(u-glint)*9.f)));
    },1.1f);
    // Overspray settles around it; the nozzle spits more while it works.
    for(S32 i=0;i<11;++i)
    {
        const F32 u=.04f+.092f*i, n=std::sin(i*12.9898f)*43758.547f, k=n-std::floor(n);
        if(u>head)continue;
        disc(l+wide*u,s.mid+s.half*(i%2?.62f+.36f*k:-.42f-.5f*k),.7f+.9f*k,wetPaint(.8f*u+.37f*i)%(s.alpha*.9f));
    }
    const F32 at=head<1.f?head:coat<1.f?coat:-1.f;
    if(at>=0.f)
        for(S32 i=0;i<12;++i)
        {
            const F32 a=i*2.4f+at*31.f, r=s.half*(.35f+.65f*std::abs(std::sin(i*1.7f+at*19.f)));
            const F32 x=l+wide*at+r*std::cos(a);
            if(x>s.l && x<s.e)disc(x,s.mid+.3f*s.half+.7f*r*std::sin(a),.9f,wetPaint(.8f*at+drift)%(.8f*s.alpha));
        }
}

// Switchboard: the window in front is the one that is plugged in.
inline void patch(const Scene& s)
{
    const auto brass=s.p.rule, cord=rgb(0xD23A2E);
    const F32 from=llmax(s.l+7.f,s.e-230.f), to=s.e-7.f, wide=to-from;
    const F32 plug=s.live || s.shown>0.f?bend(s.shown):0.f;
    const F32 x=from+wide*(.46f+.54f*plug), y=s.mid-(1.f-plug)*(s.half-1.f);
    const F32 sag=s.half*(1.25f-.25f*plug)+.6f*s.wave(6.f);
    const auto at=[&](F32 u){return Isoline::Spot{from+(x-from)*u,s.mid+(y-s.mid)*u*u-4.f*sag*u*(1.f-u)*.82f};};
    for(F32 jack:{from,to})
    {
        disc(jack,s.mid,5.5f,mix(brass,s.p.ink,.25f)%s.alpha);
        disc(jack,s.mid,4.2f,mix(brass,rgb(0x3A2410),.5f)%s.alpha);
        disc(jack,s.mid,2.7f,s.p.face%s.alpha);
    }
    constexpr S32 count=34;
    Isoline::trace(count,[&](S32 i){auto v=at(F32(i)/(count-1));v[1]-=1.2f;return v;},[&](S32){return rgb(0x070504)%(.60f*s.alpha);},1.6f);
    Isoline::trace(count,[&](S32 i){return at(F32(i)/(count-1));},[&](S32){return mix(cord,s.p.face,.22f)%s.alpha;},1.35f);
    // Two threads of the braid cross the light in turn.
    constexpr S32 threads=88;
    Isoline::trace(threads,[&](S32 i){auto v=at(F32(i)/(threads-1));v[1]+=.5f;return v;},
        [&](S32 i){return mix(cord,s.p.ink,i%4<2?.62f:.10f)%((i%4<2?.75f:.25f)*s.alpha);},.45f);
    // The call itself runs along the cord.
    if(s.live && plug>.98f)
        for(S32 k=0;k<3;++k)
        {
            const F32 u=std::fmod(s.time/2.f+k/3.f,1.f);
            const auto v=at(u);
            const auto light=rgb(0xFFD684)%(s.alpha*unit(8.f*u*(1.f-u)));
            disc(v[0],v[1],5.f,5.f,light%.55f,light%0.f);
            disc(v[0],v[1],1.6f,light);
        }
    const auto end=at(1.f);
    bar(s,end[0]-7.f,end[0]-1.f,end[1]-2.4f,end[1]+2.4f,mix(cord,s.p.face,.25f)%s.alpha);
    bar(s,end[0]-1.f,end[0]+3.f,end[1]-1.2f,end[1]+1.2f,mix(brass,s.p.ink,.45f)%s.alpha);
    // A lamp over the far jack lights when the line is open.
    const F32 lamp=plug*(.78f+.22f*s.wave(3.f));
    if(to-from>70.f)
    {
        disc(to-15.f,s.mid+2.f,7.f,7.f,rgb(0xFFAB36)%(.45f*lamp*s.alpha),rgb(0xFFAB36)%0.f);
        disc(to-15.f,s.mid+2.f,2.4f,mix(rgb(0x6E4526),rgb(0xFFE08A),lamp)%s.alpha);
    }
}

// Papercraft: a line of paper flags with a crane resting at its end.
inline void bunting(const Scene& s)
{
    const F32 to=s.e-30.f, from=llmax(s.l,to-250.f), wide=to-from;
    const S32 flags=llmax(2,S32(wide/13.f));
    const F32 top=s.mid+s.half-1.f, sag=s.half*.55f;
    const auto line=[&](F32 u){return Isoline::Spot{from+wide*u,top-4.f*sag*u*(1.f-u)};};
    static const std::array tones{0xB33520u,0x27406Bu,0xE2A13Cu,0x3F7F78u};
    for(S32 i=0;i<flags;++i)
    {
        const F32 u=(i+.5f)/flags, down=Isoline::settle((s.open-.035f*i)/.5f);
        if(s.open<.035f*i)continue;
        const auto a=line(u);
        const F32 swing=.20f*s.wave(3.f,-.62f*i)+.45f*unit(1.f-s.rouse)*std::sin(9.f*s.rouse-.5f*i);
        const F32 w=4.6f, h=s.half*1.15f*down, dx=h*std::sin(swing), dy=h*std::cos(swing);
        const auto tone=rgb(tones[i%S32(tones.size())]);
        gGL.begin(LLRender::TRIANGLES);
        // Folded down the middle, so one side catches the light.
        for(const auto& c:{mix(tone,rgb(0xFFFFFF),.20f),mix(tone,s.p.ink,.12f)})
        {
            const F32 side=c.mV[0]>tone.mV[0]-.02f && c.mV[2]>tone.mV[2]-.02f?-w:w;
            put(a[0],a[1],c%s.alpha);put(a[0]+side,a[1],c%s.alpha);put(a[0]+dx,a[1]-dy,c%s.alpha);
        }
        gGL.end();
    }
    Isoline::trace(30,[&](S32 i){return line(i/29.f);},[&](S32 i){return s.p.rule%(s.alpha*unit((ease(s.open/.5f)-i/29.f)*8.f));},.5f);
    ornament(s.p,s.e-13.f,s.mid+(s.live?1.2f*s.wave(4.f):0.f),ll_round(s.half*2.f+8.f),s.live?F_TWO_PI*s.time/6.f:.9f,s.alpha);
}

// Ghostlight: the wisp wanders down the hall, and the lights it passes wake.
inline void haunt(const Scene& s)
{
    const F32 from=llmax(s.l+10.f,s.e-240.f), to=s.e-12.f, centre=.5f*(from+to), far_=.5f*(to-from);
    const auto where=[&](F32 t){return Isoline::Spot{centre+far_*std::sin(F_TWO_PI*t/12.f)*.96f,s.mid+s.half*.22f*std::sin(F_TWO_PI*t/3.f)};};
    const auto mist=accent(s.p), gold=s.p.rule;
    const auto ghost=s.live?where(s.time):Isoline::Spot{centre,s.mid};
    const S32 lights=llclamp(S32((to-from)/22.f),2,11);
    for(S32 i=0;i<lights;++i)
    {
        const F32 x=from+(to-from)*(i+.5f)/lights, d=(x-ghost[0])/26.f;
        const F32 lit=unit(std::exp(-d*d)+.18f+.10f*s.wave(4.f,1.9f*i))*ease((s.open-.04f*i)/.5f);
        const F32 y=s.mid+(i%2?-.42f:.46f)*s.half;
        disc(x,y,6.f,6.f,gold%(.42f*lit*s.alpha),gold%0.f);
        diamond(ll_round(x),ll_round(y),lit>.55f?2:1,mix(gold,s.p.ink,lit)%(s.alpha*(.35f+.65f*lit)));
    }
    if(s.live)
        for(S32 k=14;k>0;--k)
        {
            const auto v=where(s.time-.055f*k);
            const F32 size=s.half*.55f*(1.f-k/17.f);
            disc(v[0],v[1]-1.f,size,size,mist%(.16f*(1.f-k/15.f)*s.alpha),mist%0.f);
        }
    ornament(s.p,ghost[0],ghost[1],ll_round(s.half*2.f+6.f),s.live?F_TWO_PI*s.time/6.f:0.f,s.alpha);
}

// Rift: worlds going round the crystal, in front of it and behind it.
inline void orrery(const Scene& s)
{
    const F32 x=.5f*(s.l+s.e), rx=llmin(s.width()*.46f,118.f), ry=s.half*.82f, grown=ease(s.open/.8f);
    const auto violet=rgb(0x9162F8), aqua=rgb(0x96F5FF), rose=rgb(0xFF9DC6);
    for(S32 i=0;i<14;++i)
    {
        const F32 u=std::fmod(.618034f*i+.13f,1.f), v=std::fmod(.414214f*i+.37f,1.f);
        const F32 glint=.25f+.75f*std::pow(.5f+.5f*s.wave(4.f,2.3f*i),3.f);
        const F32 px=s.l+s.width()*u, py=s.mid+(v*2.f-1.f)*s.half, r=.6f+.5f*glint;
        bar(s,px-r,px+r,py-r*.35f,py+r*.35f,s.p.ink%(.6f*glint*s.alpha));
        bar(s,px-r*.35f,px+r*.35f,py-r,py+r,s.p.ink%(.6f*glint*s.alpha));
    }
    const std::array<F32,3> size{1.f,.72f,.46f};
    const auto path=[&](S32 ring,F32 a){return Isoline::Spot{x+rx*size[ring]*grown*std::cos(a),s.mid+ry*size[ring]*std::sin(a)+.12f*ry*std::cos(a)};};
    const auto half=[&](bool near_)
    {
        for(S32 ring=0;ring<3;++ring)
            Isoline::trace(25,[&](S32 i){return path(ring,(near_?F_PI:0.f)+F_PI*i/24.f);},[&](S32 i)
            {return mix(violet,aqua,ring*.5f)%(s.alpha*(near_?.75f:.34f)*(.55f+.45f*std::sin(F_PI*i/24.f)));},.35f);
        for(S32 ring=0;ring<3;++ring)
        {
            const F32 a=F_TWO_PI*(s.time/(12.f-ring*(ring==1?6.f:4.f))+.31f*ring)+.6f;
            const F32 turned=std::fmod(a,F_TWO_PI);
            if((turned>F_PI)!=near_)continue;
            const auto v=path(ring,a);
            const auto tone=ring==0?aqua:ring==1?rose:rgb(0xFFD489);
            const F32 r=(near_?2.9f:2.1f)-.35f*ring;
            disc(v[0],v[1],r*2.6f,r*2.6f,tone%(.30f*s.alpha),tone%0.f);
            disc(v[0]-.2f*r,v[1]+.2f*r,r,r,mix(tone,s.p.ink,.5f)%s.alpha,mix(tone,violet,.35f)%s.alpha);
        }
    };
    half(false);
    ornament(s.p,x,s.mid,ll_round(s.half*2.f+6.f),F_TWO_PI*s.time/6.f,s.alpha);
    half(true);
    // Coming to the front sends a star across.
    const F32 fly=s.rouse/.9f;
    if(fly<1.f)
    {
        const F32 nose=s.l+(s.width()+60.f)*bend(fly), y=s.mid+s.half*(.7f-1.1f*fly);
        for(S32 k=0;k<12;++k)bar(s,nose-5.f*(k+1),nose-5.f*k,y+.45f*k-.7f,y+.45f*k+.7f,mix(s.p.ink,aqua,k/12.f)%(s.alpha*(1.f-k/12.f)));
    }
}

// Wild Card: a hand is dealt across the bar, and a riffle turns it over.
inline void riffle(const Scene& s)
{
    const bool dark=AeloAppearance::wildCardDark;
    const auto stock=dark?rgb(0x2B2830):rgb(0xFFFBF0), gold=dark?rgb(0xF0C884):rgb(0x976D35);
    const auto red=dark?rgb(0xFF7B76):rgb(0xAB2134), black=dark?rgb(0xF3E6CB):rgb(0x241A15);
    // The court's backs are midnight blue whichever way the faces are printed.
    const auto back=rgb(0x1C2A66), night=rgb(0x0B1030), brass=rgb(0xE0B45A);
    constexpr S32 cards=9;
    const F32 tall=s.half*.90f, wide=tall*.70f, x=.5f*(s.l+s.e);
    const F32 gap=llmin((s.width()-wide*2.f)/(cards-1),wide*(1.05f+.75f*s.shown));
    for(S32 i=0;i<cards;++i)
    {
        const F32 d=F32(i)-.5f*(cards-1), dealt=Isoline::settle((s.open-.045f*i)/.42f);
        if(s.open<.045f*i)continue;
        // Every six seconds, and whenever the window comes forward.
        const F32 clock=s.live?std::fmod(s.time,6.f)-.11f*i-1.6f:-1.f, came=s.rouse-.05f*i;
        const F32 turn=bend(clock/.55f)-bend((clock-2.2f)/.55f)+(came>0.f && came<.7f?std::sin(F_PI*came/.7f):0.f);
        const F32 k=std::cos(F_PI*unit(turn)), lift=std::sin(F_PI*unit(turn))*s.half*.35f;
        const F32 angle=-d*.075f, c=std::cos(angle), n=std::sin(angle);
        const F32 cx=x+d*gap*dealt, cy=s.mid-.11f*d*d*(s.half/9.f)+lift+.4f*s.wave(6.f,.7f*i);
        const auto at=[&](F32 u,F32 v){u*=llmax(.08f,std::abs(k));return std::array<F32,2>{cx+u*c-v*n,cy+u*n+v*c};};
        const auto sheet=[&](F32 w,F32 h,const LLColor4& a,const LLColor4& b){quad({{at(-w,h),at(w,h),at(w,-h),at(-w,-h)}},a%s.alpha,b%s.alpha);};
        const bool face=k>0.f;
        sheet(wide+1.f,tall+1.f,gold,mix(gold,black,.35f));
        sheet(wide,tall,face?stock:back,face?mix(stock,gold,.10f):night);
        if(!face)
        {
            sheet(wide-1.8f,tall-1.8f,brass,mix(brass,night,.3f));
            sheet(wide-2.8f,tall-2.8f,back,night);
            // The moon on every back: a gold disc with a bite out of it.
            const auto moon=at(0.f,0.f),bite=at(wide*.16f,wide*.10f);
            const F32 thin=llmax(.08f,std::abs(k)),r=wide*.34f;
            disc(moon[0],moon[1],r*thin,r,brass%s.alpha,brass%s.alpha);
            disc(bite[0],bite[1],r*.86f*thin,r*.86f,back%s.alpha,back%s.alpha);
            continue;
        }
        const auto suit=i%2?red:black;
        const F32 r=wide*.50f;
        const auto a=at(0,r*1.25f),b=at(r,0),e=at(0,-r*1.25f),f=at(-r,0);
        gGL.begin(LLRender::TRIANGLES);
        for(const auto& v:{a,b,e,a,e,f})put(v[0],v[1],suit%s.alpha);
        gGL.end();
    }
}

// The front window carries a small continuation of the active HUD. All
// strokes scale about the title's baseline and stop short of its buttons.
namespace Night
{
// The four dark Signatures: in llaelonightwindows.inc, with the rest of their paint.
inline void watch(const Scene& s);
inline void vesperChain(const Scene& s);
inline void seamZipper(const Scene& s);
inline void roost(const Scene& s);
}
namespace Hollow { inline void title(const Scene& s); }
namespace Rupture { inline void title(const Scene& s); }

inline void title(const Paper& p,const LLRect& r,S32 header,F32 wordsTo,F32 keys,bool front,F32 alpha,
                  F32 open,F32 rouse,F32 shown)
{
    const S32 y=r.mTop-header;
    if(nightEdition(p))nightHeader(p,r,header,alpha);
    else gl_rect_2d(r.mLeft+3,y+1,r.mRight-3,y,p.rule%(.6f*alpha));
    const S32 l=llmax(r.mLeft+10,ll_round(wordsTo)+12),e=llmin(r.mRight-16,ll_round(keys)-10);
    if(e-l<55 || header<16)return;
    const bool live=front && moves(p) && Isoline::phase(true)!=0.f;
    const F32 seconds=live?Isoline::phase(true)*6.f/F_TWO_PI:0.f;
    const Scene s{p,F32(l),F32(e),F32(y)+header*.5f,llclamp((header-9)*.5f,4.f,11.f),seconds,
                  alpha*(.62f+.38f*shown),open,rouse,shown,live,F32(r.getCenterX())};
    Isoline::plain();
    switch(p.world)
    {
        case Paper::World::Murmur: Night::roost(s);break;
        case Paper::World::Thorn: Night::watch(s);break;
        case Paper::World::Vesper: Night::vesperChain(s);break;
        case Paper::World::Seam: Night::seamZipper(s);break;
        case Paper::World::Void: Hollow::title(s);break;
        case Paper::World::Paradox: Rupture::title(s);break;
        case Paper::World::Mono: monoTimeline(s);break;
        case Paper::World::Frequency: equalizer(s);break;
        case Paper::World::Chroma: capillary(s);break;
        case Paper::World::Drift: reel(s);break;
        case Paper::World::Typeset:
        {
            halftone(s);
            // The printer's colophon closes the line.
            const S32 h=ll_round(s.half*.62f),mid=ll_round(s.mid);
            S32 at=e-24;
            for(S32 width:{1,2,1,1,3,1,2,1})
            {
                gl_rect_2d(at-width,mid+h,at,mid-h,p.muted%(.85f*s.alpha));
                at-=width+2;
            }
            ornament(p,F32(e-9),F32(mid),header,seconds*F_TWO_PI/6.f,s.alpha);
            break;
        }
        case Paper::World::Graffiti: sprayLine(s);break;
        case Paper::World::Switchboard: patch(s);break;
        case Paper::World::Papercraft: bunting(s);break;
        case Paper::World::Ghostlight: haunt(s);break;
        default: if(p.rift)orrery(s);else riffle(s);
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// TRACE: a few lines of code being written. Now and then, and whenever the
// window comes forward, the signal slips and the lines split into colours.
inline void source(const LLRect& r,S32 header,F32 wordsTo,F32 keys,F32 alpha,F32 open,F32 rouse,F32 shown)
{
    const S32 right=llmin(r.mRight-10,ll_round(keys)-11), left=llmax(right-230,llmax(r.mLeft+130,ll_round(wordsTo)+34));
    if(header<19 || right-left<60 || shown<.01f)return;
    const bool live=TraceStyle::moving && Isoline::phase(true)!=0.f;
    const F32 seconds=live?Isoline::phase(true)*6.f/F_TWO_PI:3.f;
    const auto mint=TraceStyle::accent();
    const std::array tones{rgb(0xc5a4ff),rgb(0x83ccff),mint,rgb(0xffb889),rgb(0xaab6c6)};
    // A new line every second and a half. Eighty of them fill the clock.
    const F32 beat=seconds/1.5f;
    const S32 newest=S32(beat), mid=r.mTop-header/2;
    const F32 typed=live?unit((beat-newest)/.62f):1.f;
    const bool slip=live && (std::fmod(seconds,6.f)>5.72f || rouse<.30f || open<.34f);
    const S32 jolt=S32(seconds*18.f);
    for(S32 row=0;row<3;++row)
    {
        const S32 line=((newest-row)%80+80)%80, y=mid-5+row*5;
        const F32 written=(row?1.f:typed)*ease(open/.6f);
        const F32 a=alpha*shown*(.86f-.20f*row);
        const S32 limit=left+ll_round((right-left)*written);
        S32 x=left+(line%4)*9, shift=0;
        if(slip && (jolt+row*7)%3)shift=((jolt*31+row*17)%13)-6;
        for(S32 k=0;k<9 && x<limit;++k)
        {
            const S32 wide=6+(line*37+k*53)%23, to=llmin(x+wide,limit);
            if((line+k)%7==6)break;
            const auto& tone=tones[(line*5+k*3)%S32(tones.size())];
            if(shift)
            {
                gl_rect_2d(llmax(left,x+shift-3),y+1,llmin(right,to+shift-3),y-1,rgb(0x00e5ff)%(.75f*a));
                gl_rect_2d(llmax(left,x+shift+3),y+1,llmin(right,to+shift+3),y-1,rgb(0xff2d78)%(.75f*a));
            }
            gl_rect_2d(llmax(left,x+shift),y+1,llmin(right,to+shift),y-1,tone%a);
            x+=wide+4;
        }
        if(!row && (typed<1.f || std::fmod(seconds,1.f)<.55f))
        {
            const S32 at=llmin(right-3,llmax(left,llmin(x,limit)+2));
            gl_rect_2d(at,y+2,at+3,y-2,mint%a);
        }
    }
}

// Sidekick: the companion itself patrols the bar. It leans into its turns,
// blinks, and is pleased when its window comes to the front.
inline void companion(const LLRect& r,S32 header,F32 wordsTo,F32 keys,F32 alpha,F32 open,F32 rouse,F32 shown)
{
    const F32 right=llmin(F32(r.mRight)-14.f,keys-12.f), left=llmax(right-210.f,llmax(F32(r.mLeft)+12.f,wordsTo+14.f));
    if(right-left<46.f || header<20)return;
    const F32 t=Isoline::phase(shown>.5f), far_=.5f*(right-left)-16.f, centre=.5f*(left+right);
    const bool live=t!=0.f;
    // Two legs of six seconds each, parked by the buttons when behind.
    const F32 along=live?std::sin(.5f*t):.86f, speed=live?std::cos(.5f*t):0.f;
    const F32 in=Isoline::settle(open/.7f), y=F32(r.mTop)-header*.5f-.5f+(live?1.1f*std::sin(2.f*t):0.f)+(1.f-in)*12.f;
    const F32 x=centre+far_*along*shown+(right-16.f-centre)*(1.f-shown);
    const F32 a=alpha*unit(in*1.4f)*(.70f+.30f*shown);
    const auto glow=mix(rgb(0xB2CADF),Sidekick::emitter(),shown);
    Isoline::plain();
    for(S32 k=1;k<9 && live;++k)
    {
        // Sparks of light left behind on the way.
        const F32 back=.5f*t-.12f*k, u=centre+far_*std::sin(back);
        disc(u,y-4.f+1.5f*std::sin(back*9.f+k),2.2f-.2f*k,glow%(.55f*a*std::abs(speed)*(1.f-k/9.f)));
    }
    const AurexaProfileDraw::Placed lean(x,y,-13.f*speed,1.f,1.f);
    Isoline::plain();
    disc(0.f,-9.f,9.f,2.4f,glow%(.50f*a),glow%0.f);
    gl_rect_2d(0,10,1,7,rgb(0x7D97B8)%a);
    disc(.5f,10.3f,1.6f,mix(Sidekick::amber(),rgb(0xFFFFFF),.35f+.35f*std::sin(3.f*t))%a);
    AurexaProfileDraw::rounded(LLRect(-15,8,15,-8),7.5f,rgb(0xFFFFFF)%a,rgb(0xC9DAEE)%a);
    AurexaProfileDraw::rounded(LLRect(-17,3,-14,-3),1.5f,Sidekick::amber()%a,Sidekick::amber()%a);
    AurexaProfileDraw::rounded(LLRect(14,3,17,-3),1.5f,Sidekick::amber()%a,Sidekick::amber()%a);
    AurexaProfileDraw::rounded(LLRect(-12,6,12,-6),5.5f,rgb(0x143358)%a,rgb(0x081A30)%a);
    const F32 look=2.6f*speed, blink=1.f-std::pow(llmax(0.f,std::sin(t+.8f)),90.f);
    const bool glad=rouse>.05f && rouse<1.05f;
    Isoline::plain();
    for(F32 side:{-4.8f,4.8f})
    {
        const F32 at=look+side;
        if(glad)
            Isoline::trace(9,[&](S32 i){const F32 u=i/4.f-1.f;return Isoline::Spot{at+2.7f*u,-1.2f+3.f*(1.f-u*u)};},[&](S32){return glow%a;},.8f);
        else disc(at,0.f,1.9f,.5f+2.7f*blink,glow%a,glow%a);
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}
}
