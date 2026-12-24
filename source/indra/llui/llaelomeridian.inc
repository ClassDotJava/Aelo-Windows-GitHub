// SPDX-License-Identifier: LGPL-2.1-only
// Included inside AeloNativePremium. MERIDIAN: enamel set in chased gold, the
// instruments of an observatory and the sky of the hour. Every line, disc and
// facet here has a soft, one pixel edge, so fine engraving stays fine.
namespace Meridian
{
using AurexaProfileDraw::mix;
using AeloAppearance::rgb;

// The theme's own clock. It stops while the viewer is in the background, so
// nothing jumps when you come back, and is zero when motion is off.
inline F32 seconds(bool animate=true)
{
    if (!animate || !artwork.motion || !AeloAppearance::tokens.premiumMotion || AeloAppearance::tokens.reduceMotion) return 0.f;
    static F64 last=0.,told=0.;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    if (gFocusMgr.getAppHasFocus())
    {
        told=std::fmod(told+llclamp(now-last,0.,.25),600.);
        AeloAppearance::premiumArtPainted=true;
    }
    last=now;
    return F32(told);
}

inline F32 part(F32 v) { return llclamp(v,0.f,1.f); }
inline F32 soft(F32 v) { v=part(v); return v*v*(3.f-2.f*v); }
inline F32 land(F32 v) { v=1.f-part(v); return 1.f-v*v*v; }
inline F32 bump(F32 v) { return std::exp(-v*v); }

inline bool motionEnabled()
{
    return artwork.motion && AeloAppearance::tokens.premiumMotion &&
        !AeloAppearance::tokens.reduceMotion && gFocusMgr.getAppHasFocus();
}

inline F32 glide(const void* who,AeloFluid::Part channel,F32 target,AeloFluid::Feel feel)
{
    return motionEnabled() ? AeloFluid::follow(who,channel,target,feel) : target;
}

// Keep the strike location through the entire spark trail, independently of
// the shorter ripple on mouse-down. Times are in seconds, 9 means settled.
struct Beat { F32 entered=9.f, struck=9.f, x=.5f, y=.5f; };
struct BeatState
{
    Beat age;
    unsigned frame=0;
    bool hot=false,held=false,on=false;
};
inline BeatState& beatState(const void* who)
{
    static std::unordered_map<const void*,BeatState> all;
    static unsigned swept=0;
    const unsigned frame=AeloWindowMotion::clock.frame;
    if (all.size()>256 && frame-swept>60)
    {
        swept=frame;
        for (auto each=all.begin();each!=all.end();)
            if (frame-each->second.frame>AeloFluid::rest) each=all.erase(each);
            else ++each;
    }
    auto& k=all[who];
    if (frame-k.frame>AeloFluid::rest) k={};
    return k;
}

// Called on a successful activation, even if no draw occurred between down
// and up. Keyboard activation lights the center of the control.
inline void strike(const void* who,F32 x=.5f,F32 y=.5f)
{
    if (!isMeridian(artwork.id) || !motionEnabled()) return;
    auto& k=beatState(who);
    k.frame=AeloWindowMotion::clock.frame;
    k.held=false;
    k.age.struck=0.f;
    k.age.x=part(x);
    k.age.y=part(y);
}

inline Beat beat(const void* who,bool hot,bool held,bool on)
{
    if (!motionEnabled()) return {};
    auto& k=beatState(who);
    const auto& clock=AeloWindowMotion::clock;
    if (k.frame && k.frame!=clock.frame)
    {
        k.age.entered=llmin(9.f,k.age.entered+clock.seconds);
        k.age.struck=llmin(9.f,k.age.struck+clock.seconds);
        if (hot && !k.hot) k.age.entered=0.f;
        // The two draggable dials handle releases outside LLButton.
        if ((k.held && !held && hot) || (on && !k.on && k.age.struck>.7f))
        {
            k.age.struck=0.f;
            k.age.x=k.age.y=.5f;
        }
    }
    k.hot=hot; k.held=held; k.on=on; k.frame=clock.frame;
    return k.age;
}

// The air of this hour, the same for a title bar, the clock and the chart.
struct Air { LLColor4 zenith, haze, glow, ivory; F32 noon; };
inline const Air& air()
{
    static Air now;
    static F32 hour=-1.f;
    const auto& p=palette();
    if (p.hour==hour) return now;
    hour=p.hour;
    now.noon=part(1.f-std::abs(12.4f-hour)/5.9f);
    const F32 dawn=part(1.f-std::abs(6.4f-hour)/3.9f);
    const auto warm=mix(rgb(0xe0714a),rgb(0xf39a92),dawn);
    now.haze=mix(mix(warm,rgb(0x4fb9b5),soft(now.noon)),rgb(0x2b6a96),p.night);
    now.zenith=mix(p.sky,rgb(0x0d2650),.62f*p.night);
    now.glow=mix(rgb(0xffd079),rgb(0xbfe4ff),p.night);
    now.ivory=rgb(0xfff9ea);
    return now;
}

inline void tint(const LLColor4& c) { gGL.color4f(c.mV[0],c.mV[1],c.mV[2],c.mV[3]); }
inline void plain() { gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE); }
inline void done() { gGL.end(); gGL.color4f(1.f,1.f,1.f,1.f); }

// The four paintings, and how far the second has come in over the first.
struct Phase { S32 from; F32 to; };
inline Phase phase(F32 hour)
{
    if (hour>=6.25f && hour<12.5f) return {0,soft((hour-6.25f)/4.2f)};
    if (hour>=12.5f && hour<18.7f) return {1,soft((hour-15.f)/3.7f)};
    if (hour>=18.7f && hour<23.25f) return {2,soft((hour-18.7f)/3.05f)};
    return {3,soft(((hour<12.f?hour+24.f:hour)-28.2f)/2.05f)};
}

// One soft line inside an open batch of triangles.
inline void soft(F32 x,F32 y,F32 u,F32 v,const LLColor4& a,const LLColor4& b,F32 half=.4f)
{
    const F32 dx=u-x,dy=v-y,length=std::sqrt(dx*dx+dy*dy);
    if (length<.01f) return;
    const F32 edge=half+.75f,nx=-dy/length*edge,ny=dx/length*edge,rim=half>.8f?.16f:0.f;
    for (const F32 way : {-1.f,1.f})
    {
        const F32 ax=x+way*nx,ay=y+way*ny;
        tint(a); gGL.vertex2f(x,y); tint(b); gGL.vertex2f(u,v); tint(a%rim); gGL.vertex2f(ax,ay);
        tint(b); gGL.vertex2f(u,v); tint(a%rim); gGL.vertex2f(ax,ay); tint(b%rim); gGL.vertex2f(u+way*nx,v+way*ny);
    }
}

// Collects small soft-edged shapes into one batch of triangles.
struct Pen
{
    Pen() { plain(); gGL.begin(LLRender::TRIANGLES); }
    ~Pen() { done(); }
    Pen(const Pen&)=delete;
    Pen& operator=(const Pen&)=delete;

    void dot(F32 x,F32 y,const LLColor4& c) const { tint(c); gGL.vertex2f(x,y); }
    void tri(F32 x,F32 y,const LLColor4& a,F32 u,F32 v,const LLColor4& b,F32 s,F32 t,const LLColor4& c) const
    {
        dot(x,y,a); dot(u,v,b); dot(s,t,c);
    }
    void line(F32 x,F32 y,F32 u,F32 v,const LLColor4& a,const LLColor4& b,F32 half=.4f) const
    {
        soft(x,y,u,v,a,b,half);
    }
    void line(F32 x,F32 y,F32 u,F32 v,const LLColor4& c,F32 half=.4f) const { line(x,y,u,v,c,c,half); }
    // A disc placed to a fraction of a pixel, so it can glide.
    void disc(F32 x,F32 y,F32 r,const LLColor4& top,const LLColor4& bottom) const
    {
        if (r<.3f) return;
        const auto& wheel=AurexaProfileDraw::unitCircle();
        const S32 step=r>26.f?3:r>7.f?6:12;
        const auto middle=mix(bottom,top,.5f);
        for (S32 i=0;i<AurexaProfileDraw::circleSegments;i+=step)
        {
            const auto &a=wheel[i],&b=wheel[i+step];
            const F32 ax=a.mV[VX],ay=a.mV[VY],bx=b.mV[VX],by=b.mV[VY];
            const auto ca=mix(bottom,top,.5f+.5f*ay),cb=mix(bottom,top,.5f+.5f*by);
            const F32 in=llmax(0.f,r-.4f),out=r+.6f;
            tri(x,y,middle,x+in*ax,y+in*ay,ca,x+in*bx,y+in*by,cb);
            tri(x+in*ax,y+in*ay,ca,x+in*bx,y+in*by,cb,x+out*ax,y+out*ay,ca%0.f);
            tri(x+in*bx,y+in*by,cb,x+out*ax,y+out*ay,ca%0.f,x+out*bx,y+out*by,cb%0.f);
        }
    }
    void disc(F32 x,F32 y,F32 r,const LLColor4& c) const { disc(x,y,r,c,c); }
    // Light that falls away smoothly and leaves no rim.
    void halo(F32 x,F32 y,F32 r,const LLColor4& c) const
    {
        if (r<1.f || c.mV[3]<.004f) return;
        static constexpr std::array<std::array<F32,2>,5> fall{{{0.f,1.f},{.22f,.72f},{.46f,.32f},{.72f,.09f},{1.f,0.f}}};
        const auto& wheel=AurexaProfileDraw::unitCircle();
        const S32 step=r>40.f?6:12;
        for (S32 i=0;i<AurexaProfileDraw::circleSegments;i+=step)
        {
            const auto &a=wheel[i],&b=wheel[i+step];
            for (size_t k=1;k<fall.size();++k)
            {
                const F32 in=r*fall[k-1][0],out=r*fall[k][0];
                const auto ci=c%fall[k-1][1],co=c%fall[k][1];
                if (k>1) tri(x+in*a.mV[VX],y+in*a.mV[VY],ci,x+in*b.mV[VX],y+in*b.mV[VY],ci,x+out*a.mV[VX],y+out*a.mV[VY],co);
                tri(x+in*b.mV[VX],y+in*b.mV[VY],ci,x+out*a.mV[VX],y+out*a.mV[VY],co,x+out*b.mV[VX],y+out*b.mV[VY],co);
            }
        }
    }
    void ring(F32 x,F32 y,F32 w,F32 h,const LLColor4& c,F32 half=.4f,F32 turn=0.f) const
    {
        const auto& wheel=AurexaProfileDraw::unitCircle();
        const S32 step=llmax(w,h)>30.f?3:6;
        const F32 ct=std::cos(turn),st=std::sin(turn);
        F32 lastX=x+w*ct,lastY=y+w*st;
        for (S32 i=step;i<=AurexaProfileDraw::circleSegments;i+=step)
        {
            const F32 a=w*wheel[i].mV[VX],b=h*wheel[i].mV[VY];
            const F32 nextX=x+a*ct-b*st,nextY=y+a*st+b*ct;
            line(lastX,lastY,nextX,nextY,c,half);
            lastX=nextX;
            lastY=nextY;
        }
    }
    // A cut stone: four points, each with a lit and a shaded side.
    void stone(F32 x,F32 y,F32 r,const LLColor4& lit,const LLColor4& low,const LLColor4& edge) const
    {
        const F32 in=r*(r<5.5f?.40f:.30f);
        for (S32 pass=0;pass<2;++pass)
            for (S32 k=0;k<4;++k)
            {
                const F32 ax=k==1?1.f:k==3?-1.f:0.f,ay=k==0?1.f:k==2?-1.f:0.f,grow=pass?0.f:1.1f;
                for (const F32 w : {-1.f,1.f})
                {
                    const F32 nx=(ax+w*ay)*(in+grow),ny=(ay-w*ax)*(in+grow);
                    const auto c=pass ? ((nx*-.5f+ny>0.f)?lit:low) : edge;
                    tri(x,y,c,x+ax*(r*(ax==0.f?1.f:.86f)+grow*1.6f),y+ay*(r+grow*1.6f),pass?c:edge%.25f,x+nx,y+ny,c);
                }
            }
        disc(x,y,r*.17f,lit);
    }
    // A glint with four fine points.
    void glint(F32 x,F32 y,F32 r,const LLColor4& c) const
    {
        if (r<.5f) return;
        const auto out=c%0.f;
        for (const F32 a : {-1.f,1.f}) for (const F32 b : {-1.f,1.f})
        {
            const F32 nx=x+a*r*.16f,ny=y+b*r*.16f;
            tri(x,y,c,x+a*r*.86f,y,out,nx,ny,c%.7f);
            tri(x,y,c,x,y+b*r,out,nx,ny,c%.7f);
        }
        halo(x,y,r*.62f,c%.75f);
    }
};

// A soft ribbon through any number of points, each with its own colour.
template<class Where,class Tone>
inline void ribbon(S32 count,const Where& where,const Tone& tone,F32 half)
{
    if (count<2) return;
    count=llmin(count,900);
    const F32 edge=half+.75f;
    plain();
    for (const F32 way : {-1.f,1.f})
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i=0;i<count;++i)
        {
            const std::array<F32,2> here=where(i),a=where(llmax(0,i-1)),b=where(llmin(count-1,i+1));
            F32 nx=a[1]-b[1],ny=b[0]-a[0];
            const F32 length=llmax(.01f,std::sqrt(nx*nx+ny*ny));
            nx*=way*edge/length; ny*=way*edge/length;
            const LLColor4 c=tone(i);
            tint(c); gGL.vertex2f(here[0],here[1]);
            tint(c%(half>.8f?.16f:0.f)); gGL.vertex2f(here[0]+nx,here[1]+ny);
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

inline void stroke(F32 x,F32 y,F32 u,F32 v,const LLColor4& c,F32 half=.35f) { Pen().line(x,y,u,v,c,half); }
inline void star(F32 x,F32 y,F32 radius,const LLColor4& c) { Pen().glint(x,y,radius,c); }
inline void orb(F32 x,F32 y,F32 radius,const LLColor4& top,const LLColor4& bottom) { Pen().disc(x,y,radius,top,bottom); }
inline void halo(F32 x,F32 y,F32 radius,const LLColor4& c) { Pen().halo(x,y,radius,c); }
inline void ring(F32 x,F32 y,F32 w,F32 h,const LLColor4& c,F32 turn=0.f) { Pen().ring(x,y,w,h,c,.4f,turn); }

// The sun by day. After dusk a shadow slides over it until the moon is left.
// bloom is how far its light reaches, rays how far its points are out.
inline void luminary(F32 x,F32 y,F32 r,F32 alpha,F32 bloom=1.f,F32 rays=0.f,F32 turn=0.f)
{
    if (r<1.f || alpha<.01f) return;
    const auto& p=palette();
    const auto& a=air();
    const F32 night=soft(p.night);
    const auto lit=mix(rgb(0xfff6d8),rgb(0xf6fbff),night),low=mix(rgb(0xffbf57),rgb(0xc8e2fb),night);
    {
        const Pen pen;
        pen.halo(x,y,r*(2.6f+1.5f*bloom),a.glow%(alpha*(.30f+.24f*bloom)));
        if (const F32 day=(1.f-night)*part(rays); day>.02f)
            for (S32 i=0;i<12;++i)
            {
                const F32 angle=turn+F_TWO_PI*F32(i)/12.f,dx=std::cos(angle),dy=std::sin(angle);
                const F32 from=r*1.28f,to=from+r*(i%2?.26f:.46f)*day;
                pen.line(x+dx*from,y+dy*from,x+dx*to,y+dy*to,low%(alpha*day),r>9.f?.7f:.45f);
            }
        pen.disc(x,y,r,mix(lit,low,.10f)%(alpha*(1.f-.86f*night)),low%(alpha*(1.f-.86f*night)));
    }
    if (night<.02f) return;
    // The lit limb. Both tips stay on the edge of the disc.
    const F32 apart=2.f-1.42f*night,ct=.82f,st=-.57f;
    const auto at=[&](F32 u,F32 v) { return std::array<F32,2>{x+r*(ct*u-st*v),y+r*(st*u+ct*v)}; };
    constexpr S32 n=40;
    plain();
    for (S32 band=0;band<3;++band)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i=0;i<=n;++i)
        {
            const F32 angle=F_PI*F32(i)/n-F_PI_BY_TWO,v=std::sin(angle),half=std::cos(angle);
            const F32 inner=llmax(-half,llmin(half,apart-half)),blur=.8f/r;
            const auto paint=mix(low,lit,.5f+.5f*v)%(alpha*part(night*3.f));
            const auto far_=band==0?at(-half-blur*half,v*(1.f+blur)):band==1?at(-half,v):at(inner,v);
            const auto near_=band==0?at(-half,v):band==1?at(inner,v):at(inner+blur*part((inner+half)*4.f),v);
            tint(band==0?paint%0.f:paint); gGL.vertex2f(far_[0],far_[1]);
            tint(band==2?paint%0.f:paint); gGL.vertex2f(near_[0],near_[1]);
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// Gold struck from a control: stars and dust fly out, slow down and fall.
inline void sparks(F32 x,F32 y,F32 from,F32 reach,F32 age,F32 force,S32 count)
{
    const F32 k=age/.68f;
    if (k<0.f || k>=1.f || force<=0.f) return;
    const auto& p=palette();
    const F32 out=land(k*1.12f),left=1.f-k,fade=part(left*2.2f)*part(force);
    const auto hot=mix(p.gold,rgb(0xfffdf2),.55f*left);
    const Pen pen;
    for (S32 i=0;i<count;++i)
    {
        const F32 odd=F32((i*37)%11)/10.f,a=F_TWO_PI*(F32(i)+.35f*odd)/F32(count),dx=std::cos(a),dy=std::sin(a);
        const F32 far_=from+reach*(.45f+.65f*odd)*out*force,fall=reach*.42f*k*k;
        const F32 u=x+dx*far_,v=y+dy*far_-fall,tail=reach*.30f*left;
        pen.line(u-dx*tail,v-dy*tail+fall*.25f,u,v,hot%0.f,hot%fade,.45f);
        if (i%2) pen.disc(u,v,.5f+1.1f*left,hot%fade);
        else pen.stone(u,v,1.f+4.2f*left*(.7f+.3f*odd),rgb(0xfffdf2)%fade,p.gold%fade,p.rim%(.5f*fade));
    }
}

// A point on the edge of a rounded box, going round from the middle of its top.
inline std::array<F32,2> around(const LLRect& box,F32 radius,F32 u)
{
    const F32 w=.5f*box.getWidth(),h=.5f*box.getHeight(),r=llclamp(radius,.1f,llmin(w,h));
    const F32 x=.5f*(box.mLeft+box.mRight),y=.5f*(box.mTop+box.mBottom);
    const F32 flat=2.f*(w-r),tall=2.f*(h-r),arc=r*F_PI_BY_TWO;
    F32 at=(u-std::floor(u))*2.f*(flat+tall+2.f*arc)+.5f*flat;
    for (S32 side=0;side<5;++side)
    {
        // Right along the top, then down, left and up, each with its corner.
        const F32 run=side%2?tall:flat,dx=side%4==0?1.f:side==2?-1.f:0.f,dy=side==1?-1.f:side==3?1.f:0.f;
        const F32 nx=-dy,ny=dx; // outwards
        const F32 ox=x+nx*w-dx*.5f*run*(side%2?0.f:1.f),oy=y+ny*h-dy*.5f*run*(side%2?1.f:0.f);
        if (at<=run) return {ox+dx*at,oy+dy*at};
        at-=run;
        if (at<=arc)
        {
            const F32 a=at/r,cx=ox+dx*run-nx*r,cy=oy+dy*run-ny*r;
            return {cx+r*(nx*std::cos(a)+dx*std::sin(a)),cy+r*(ny*std::cos(a)+dy*std::sin(a))};
        }
        at-=arc;
    }
    return {x,y+h};
}

// Metal turns from rim to polish as the light crosses it.
inline LLColor4 metal(F32 shine) { const auto& p=palette(); return mix(p.rim,p.light?mix(p.gold,p.spark,.35f):p.spark,part(shine)); }
// Enamel in a gold setting: a bright edge, a dark seat and a fine inner line.
inline void plate(const LLRect& box,F32 radius,F32 alpha=1.f)
{
    if (box.isEmpty()) return;
    const auto& p=palette();
    const S32 side=llmin(box.getWidth(),box.getHeight());
    radius=llmin(radius,.5f*F32(side));
    AurexaProfileDraw::rounded(box,radius,metal(p.light?.45f:.75f)%alpha,p.rim%alpha);
    LLRect well(box); well.stretch(-1);
    if (well.isEmpty()) return;
    AurexaProfileDraw::rounded(well,llmax(0.f,radius-1.f),p.raised%alpha,mix(p.face,p.shade,.55f)%alpha);
    if (side<34) return;
    well.stretch(-2);
    AurexaProfileDraw::rounded(well,llmax(0.f,radius-3.f),mix(p.face,p.rim,.40f)%alpha,mix(p.face,p.rim,.55f)%alpha);
    well.stretch(-1);
    AurexaProfileDraw::rounded(well,llmax(0.f,radius-4.f),p.raised%alpha,mix(p.face,p.shade,.35f)%alpha);
}
// The light passing along a top edge.
inline void gleam(F32 left,F32 right,F32 y,F32 t,F32 alpha)
{
    const F32 wide=right-left;
    if (wide<60.f || t<=0.f) return;
    const auto& a=air();
    const F32 reach=llmin(90.f,wide*.22f),centre=left-reach+(wide+2.f*reach)*soft(std::fmod(t*.105f,1.f)*1.35f);
    ribbon(25,[&](S32 i){ return std::array<F32,2>{llclamp(centre+reach*(F32(i)/12.f-1.f),left,right),y}; },
        [&](S32 i){ return a.glow%(alpha*.85f*bump((F32(i)/12.f-1.f)*2.1f)); },.45f);
}
// Fine divisions and a travelling star at the foot of a bar.
inline void inlay(const LLRect& box,F32 t,F32 alpha)
{
    const F32 w=F32(box.getWidth());
    if (w<80.f) return;
    const auto& p=palette();
    const F32 y=F32(box.mBottom)+4.f,r=llmin(58.f,w*.20f),x=F32(box.getCenterX());
    const Pen pen;
    for (S32 i=-20;i<=20;++i)
    {
        const F32 u=F32(i)/20.f;
        pen.line(x+u*r,y,x+u*r,y+(i%5==0?4.5f:2.2f),p.accent%(alpha*(1.f-std::abs(u))*.8f),.25f);
    }
    const F32 at=x+std::sin(t*.78f)*r*.68f;
    pen.halo(at,y+2.f,9.f,p.gold%(.5f*alpha));
    pen.stone(at,y+2.f,4.4f,p.light?p.accent%alpha:p.spark%alpha,p.rim%alpha,p.face%0.f);
}

// A small clock: the ring is the day, and the light on it is the hour.
inline void dial(const LLRect& box,F32 t,F32 alpha=1.f)
{
    const S32 d=llmin(box.getWidth(),box.getHeight());
    if (d<8) return;
    const auto& p=palette();
    const auto& a=air();
    const F32 s=F32(d)/100.f,x=F32(box.getCenterX()),y=F32(box.getCenterY());
    const bool label=d>=63;
    {
        const Pen pen;
        pen.disc(x,y,49.5f*s,mix(p.rim,p.gold,.55f)%alpha,p.rim%alpha);
        pen.disc(x,y,49.5f*s-1.f,p.raised%alpha,p.face%alpha);
        pen.disc(x,y,39.f*s,a.zenith%alpha,mix(a.zenith,a.haze,.72f)%alpha);
        const S32 ticks=d<52?12:24;
        for (S32 i=0;i<ticks;++i)
        {
            const F32 angle=i*F_TWO_PI/ticks,dx=s*std::sin(angle),dy=s*std::cos(angle);
            const bool major=i%(ticks/4)==0;
            pen.line(x+dx*(major?41.6f:42.6f),y+dy*(major?41.6f:42.6f),x+dx*46.f,y+dy*46.f,(major?p.accent:p.muted)%(alpha*(major?.95f:.5f)),.3f);
        }
    }
    const F32 cy=label?y+12.f*s:y;
    luminary(x,cy,(label?9.f:13.f)*s,alpha,1.f,1.f,t*.12f);
    const F32 angle=F_TWO_PI*p.hour/24.f,px=x+44.f*s*std::sin(angle),py=y+44.f*s*std::cos(angle);
    {
        const Pen pen;
        pen.halo(px,py,11.f*s,a.glow%(.6f*alpha));
        pen.disc(px,py,llmax(1.6f,3.8f*s),p.face%alpha);
        pen.disc(px,py,llmax(1.f,2.9f*s),p.accent%alpha);
    }
    if (!label) return;
    const S32 minute=llclamp(S32(std::floor(p.hour*60.f+.0005f)),0,1439);
    const std::string value=llformat("%02d:%02d",minute/60,minute%60);
    const LLFontGL* font=d>=90?LLFontGL::getFontSansSerifBold():LLFontGL::getFontSansSerifSmall();
    if (font && font->getWidth(value)<=d*.65f)
        font->renderUTF8(value,0,x,y-13.f*s,a.ivory%alpha,LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
}

// Chased feathers of gold between the clock and the tray.
inline void fins(const LLRect& clock,F32 t,F32 alpha=1.f)
{
    if (clock.isEmpty()) return;
    const auto& p=palette();
    const F32 x=F32(clock.getCenterX()),y=F32(clock.getCenterY()),r=.5f*llmin(clock.getWidth(),clock.getHeight());
    for (const F32 dir : {-1.f,1.f})
        for (S32 j=-3;j<=3;++j)
        {
            const F32 lift=F32(j)*.132f,reach=1.375f-.055f*F32(std::abs(j));
            const auto at=[&](S32 i) {
                const F32 u=F32(i)/16.f;
                return std::array<F32,2>{x+r*dir*(.79f+(reach-.79f)*u),y+r*(lift*(1.f+.36f*u)+(.13f+.075f*p.night)*u*u)-r*.04f*(1.f-u)}; };
            for (S32 side=0;side<2;++side)
            {
                plain(); gGL.begin(LLRender::TRIANGLE_STRIP);
                for (S32 i=0;i<=16;++i)
                {
                    const F32 u=F32(i)/16.f,half=r*.055f*(1.f-u)+.5f;
                    const auto q=at(i);
                    const auto c=metal((side?.30f:.85f)*(.5f+.5f*std::cos(5.f*u-2.7f*t+lift)));
                    tint(c%alpha); gGL.vertex2f(q[0],q[1]);
                    tint(c%(alpha*.12f)); gGL.vertex2f(q[0],q[1]+(side?-1.f:1.f)*half);
                }
                done();
            }
            ribbon(17,at,[&](S32 i){ return metal(.6f+.4f*std::cos(5.f*F32(i)/16.f-2.7f*t+lift))%(alpha*(1.f-.5f*F32(i)/16.f)); },.3f);
        }
}
inline void tray(const LLRect& box,const LLRect& clock,F32 t,F32 alpha=1.f)
{
    if (box.isEmpty()) return;
    const auto& p=palette();
    const F32 radius=.5f*box.getHeight(),y=F32(box.getCenterY());
    plate(box,radius,alpha);
    gleam(box.mLeft+radius,box.mRight-radius,F32(box.mTop)-.5f,t,alpha);
    {
        const Pen pen;
        for (const F32 edge : {F32(box.mLeft)+2.f,F32(box.mRight)-2.f})
        {
            pen.halo(edge,y,14.f,p.gold%(.35f*alpha));
            pen.stone(edge,y,llmin(9.f,box.getHeight()*.2f),p.spark%alpha,p.rim%alpha,p.shade%alpha);
        }
    }
    fins(clock,t,alpha);
}
inline const LLFontGL* titleFace(S32 header)
{
    const auto* font=LLFontGL::getFont(LLFontDescriptor("AurexaCafe",header>=26?"Large":"Medium",LLFontGL::BOLD));
    return font && font->getLineHeight()+2<=header ? font : LLFontGL::getFontSansSerifBold();
}

// Windows are cases: engraved corners, each with a small stone, and a jewel
// on the top edge that the light passes through.
inline void casework(const LLRect& box,F32 t,F32 alpha)
{
    const auto& p=palette();
    plate(box,15.f,alpha);
    if (box.getWidth()<106 || box.getHeight()<52) return;
    gleam(box.mLeft+16.f,box.mRight-16.f,F32(box.mTop)-.5f,t,alpha);
    const F32 run=llmin(F32(box.getWidth())*.24f,86.f),rise=llmin(F32(box.getHeight())*.24f,64.f);
    for (const F32 h : {-1.f,1.f}) for (const F32 v : {-1.f,1.f})
    {
        const F32 x=h>0.f?box.mLeft+3.5f:box.mRight-3.5f,y=v>0.f?box.mBottom+3.5f:box.mTop-3.5f;
        // Straight, round the corner, straight: one tapering stroke of gold.
        ribbon(31,[&](S32 i) {
            if (i<=8) return std::array<F32,2>{x,y+v*(rise+(12.f-rise)*F32(i)/8.f)};
            if (i>=22) return std::array<F32,2>{x+h*(12.f+(run-12.f)*F32(i-22)/8.f),y};
            const F32 a=F_PI_BY_TWO*F32(i-8)/14.f;
            return std::array<F32,2>{x+h*12.f*(1.f-std::cos(a)),y+v*12.f*(1.f-std::sin(a))}; },
            [&](S32 i) { const F32 u=std::abs(F32(i)-15.f)/15.f; return metal(.45f+.55f*std::sin(t*.9f+u*4.f+h+v))%(alpha*(1.f-u*u)); },.55f);
        const Pen pen;
        const F32 sx=x+6.2f*h,sy=y+6.2f*v;
        pen.halo(sx,sy,7.f,p.gold%(alpha*(.20f+.14f*std::sin(1.6f*t+v*h))));
        pen.stone(sx,sy,3.6f+.4f*std::sin(1.6f*t+v*h),p.light?p.accent%alpha:p.spark%alpha,p.rim%alpha,p.face%0.f);
    }
    if (box.getWidth()<190) return;
    const F32 x=F32(box.getCenterX()),y=F32(box.mTop)-1.5f;
    const Pen pen;
    for (const F32 dir : {-1.f,1.f})
    {
        pen.line(x+dir*54.f,y,x+dir*7.f,y-3.f,p.rim%0.f,metal(.6f)%alpha,.45f);
        pen.line(x+dir*30.f,y-3.2f,x+dir*7.f,y-3.4f,p.rim%0.f,p.rim%alpha,.25f);
    }
    pen.halo(x,y-2.5f,11.f,p.gold%(alpha*(.34f+.14f*std::sin(t*1.4f))));
    pen.stone(x,y-2.5f,5.6f,p.spark%alpha,p.rim%alpha,p.shade%alpha);
}

// The title bar opens onto the hour outside. The sun comes up behind the hills
// when a window opens, stays high while it is yours and sinks when it is not.
inline void horizon(const LLRect& box,S32 header,F32 wordsTo,F32 keys,F32 shown,F32 open,F32 t,F32 alpha)
{
    const auto& p=palette();
    const auto& a=air();
    const F32 base=F32(box.mTop-header)+.5f,top=F32(box.mTop)-1.f,tall=top-base;
    const F32 left=F32(box.mLeft)+1.f,right=F32(box.mRight)-1.f;
    const F32 to=llmin(right-11.f,keys-5.f),from=llmax(wordsTo+14.f,to-llmin(310.f,header*9.f)),wide=to-from;
    const F32 rise=land((open-.10f)/.95f);
    F32 sunX=(left+right)*.5f;
    if (wide>44.f && tall>9.f)
    {
        sunX=from+wide*.63f;
        // A taller bar lets its sky go more slowly.
        const F32 out=llmin(llmax(26.f,tall*.9f),wide*.24f);
        const auto seen=[&](F32 x){ return soft((x-from)/llmin(70.f,wide*.42f))*soft((to-x)/out); };
        const F32 strength=alpha*(.50f+.50f*shown)*rise;
        const S32 count=llclamp(S32(wide/5.f),10,90)+1;
        const auto xAt=[&](S32 i){ return from+wide*F32(i)/F32(count-1); };
        const auto upper=mix(p.face,a.zenith,p.light?.30f:.55f),lower=mix(p.face,a.haze,p.light?.46f:.62f);
        const auto field=[&](const auto& low,const auto& high,const LLColor4& bottom,const LLColor4& crown) {
            plain(); gGL.begin(LLRender::TRIANGLE_STRIP);
            for (S32 i=0;i<count;++i)
            {
                const F32 x=xAt(i),fade=strength*seen(x);
                tint(crown%fade); gGL.vertex2f(x,high(x));
                tint(bottom%fade); gGL.vertex2f(x,low(x));
            }
            done();
        };
        const auto floor_=[&](F32){ return base; };
        const F32 middle=base+tall*.5f;
        const auto between=mix(lower,upper,.40f);
        field([&](F32){ return middle; },[&](F32){ return top; },between,upper);
        field(floor_,[&](F32){ return middle; },lower,between);
        const F32 r=llmin(6.6f,tall*.25f);
        const F32 sunY=base+llmax(r*.9f,tall*(-.12f+(.30f+.38f*shown)*rise));
        luminary(sunX,sunY,r,strength,.55f+.45f*shown,.8f*shown*p.light,t*.10f);
        if (p.night>.25f)
        {
            const Pen pen;
            for (S32 i=0;i<7;++i)
            {
                const F32 x=from+wide*(.20f+.107f*i+.02f*std::sin(i*5.f)),y=base+tall*(.58f+.32f*std::sin(i*2.7f+.6f)*.9f);
                if (std::abs(x-sunX)<14.f) continue;
                pen.disc(x,llmin(top-2.f,y),.65f,a.ivory%(strength*p.night*seen(x)*(.45f+.35f*std::sin(t*1.1f+i*2.2f))));
            }
        }
        // By day three birds cross the sky, wings beating in turn.
        if (p.night<.4f && t>0.f)
        {
            plain(); gGL.begin(LLRender::LINES);
            for (S32 i=0;i<3;++i)
            {
                const F32 u=t/30.f-.035f*i,x=from+wide*(u-std::floor(u)),y=base+tall*(.74f-.07f*i+.05f*std::sin(t*.7f+i));
                const F32 beat=1.f+1.4f*std::sin(t*5.f+1.9f*i),reach=3.4f-.4f*i;
                tint(p.ink%(strength*.62f*seen(x)*(1.f-p.night)));
                gGL.vertex2f(x-reach,y+beat); gGL.vertex2f(x,y); gGL.vertex2f(x,y); gGL.vertex2f(x+reach,y+beat);
            }
            done();
        }
        // Three hills, each nearer and darker, that slide up past one another.
        const F32 own=F32(header)*.7f+wide*.013f;
        for (S32 k=0;k<3;++k)
        {
            const F32 up_=land((open-.06f*k)/.7f);
            const auto hill=[&](F32 x) {
                const F32 u=x*(.030f+.010f*k)+own+k*2.4f;
                const F32 shape=.50f+.26f*std::sin(u)+.15f*std::sin(u*2.3f+1.1f)+(k==0?.10f*std::sin(u*4.7f):0.f);
                return base+tall*up_*llmax(.03f,(.54f-.14f*k)*shape);
            };
            const auto paint=mix(mix(p.face,a.haze,p.light?.58f:.50f),mix(p.face,a.zenith,p.light?.82f:.45f),.30f+.34f*k);
            field(floor_,hill,mix(paint,lower,.28f),paint);
        }
    }
    // The ground line runs the width of the window and glows under the sun.
    const F32 drawn=left+(right-left)*land(open/.6f);
    const auto edge=mix(p.rule,p.accent,.12f+.18f*shown);
    const S32 n=llclamp(S32((right-left)/12.f),8,160)+1;
    ribbon(n,[&](S32 i){ return std::array<F32,2>{left+(right-left)*F32(i)/F32(n-1),base}; },[&](S32 i) {
        const F32 x=left+(right-left)*F32(i)/F32(n-1);
        const F32 heat=llmax(bump((x-sunX)/(40.f+60.f*shown))*(.35f+.5f*shown),open<.8f?bump((x-drawn)/40.f):0.f);
        return mix(edge,mix(p.light?p.rim:a.glow,a.glow,.35f),heat)%(alpha*part((drawn-x)/14.f+.02f)*part(llmin(x-left,right-x)/10.f+.15f));
    },.42f);
    if (right-left<150.f) return;
    // A vernier is cut under the line, densest beneath the sun, and a stone
    // rides along it to wherever the light is.
    const F32 reach=llmin(92.f,(right-left)*.30f)*land(open),at=llclamp(sunX+reach*.55f*std::sin(t*.42f),left+14.f,right-14.f);
    const Pen pen;
    for (S32 i=-18;i<=18;++i)
    {
        const F32 x=sunX+reach*F32(i)/18.f;
        if (x<left+12.f || x>right-12.f) continue;
        pen.line(x,base-1.f,x,base-(i%6==0?5.f:2.8f),metal(p.light?.1f:.7f)%(alpha*(.35f+.5f*shown)*(1.f-std::abs(F32(i))/19.f)),.25f);
    }
    pen.halo(at,base,9.f,a.glow%(alpha*.55f*shown));
    pen.stone(at,base,4.2f,(p.light?p.accent:p.spark)%(alpha*(.45f+.55f*shown)),p.rim%(alpha*(.45f+.55f*shown)),p.face%0.f);
}

inline void draw(Surface role,const LLRect& box,F32 alpha,F32 hover,bool animate)
{
    const auto& p=palette();
    const S32 width=box.getWidth(),height=box.getHeight();
    const F32 h=F32(height);
    switch(role)
    {
    case Surface::Window:
        casework(box,seconds(animate),alpha);
        return;
    case Surface::Compass:
    case Surface::TopBar:
        plate(box,h*.5f,alpha);
        if (height>=32) inlay(box,seconds(animate),alpha);
        return;
    case Surface::Dock:
        tray(box,LLRect(),seconds(animate),alpha);
        return;
    case Surface::VerticalDock:
        plate(box,F32(width)*.5f,alpha);
        if (height>70)
        {
            const F32 t=seconds(animate),x=F32(box.getCenterX());
            const Pen pen;
            for (const F32 y : {F32(box.mBottom)+3.f,F32(box.mTop)-3.f})
                pen.stone(x,y,6.f+.6f*std::sin(2.f*t),p.spark%alpha,p.rim%alpha,p.shade%alpha);
        }
        return;
    case Surface::Panel:
    case Surface::Chat: plate(box,role==Surface::Chat?13.f:9.f,alpha);return;
    case Surface::Field:
    case Surface::FieldFocused:
        plate(box,llmin(10.f,h*.34f),alpha);return;
    default: break;
    }
    const bool down=role==Surface::Pressed||role==Surface::UtilityPressed;
    const bool on=role==Surface::Selected||role==Surface::UtilitySelected;
    const F32 amount=down?.22f:on?.17f:part(hover)*.12f;
    if (amount<=0.f) return;
    // Light gathers at the foot of a key, as it does before sunrise.
    AurexaProfileDraw::rounded(box,llmin(12.f,h*.40f),mix(p.face,p.accent,amount*.6f)%alpha,mix(p.face,p.accent,amount*1.25f)%alpha);
}
}
