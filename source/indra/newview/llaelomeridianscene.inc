// SPDX-License-Identifier: LGPL-2.1-only
// Included by llrptopbar.cpp and Home. The instruments of MERIDIAN's HUD and
// nothing else: no tools, people, settings or hit testing. Medallions hang on
// chased gold rails. Light runs along the rails, and turns in every bezel.
namespace MeridianScene
{
namespace M = AeloNativePremium::Meridian;
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Point = std::array<F32,2>;
using M::land;
using M::part;
using M::soft;

inline LLColor4 dark(F32 alpha) { return LLColor4(0.f,0.f,0.f,alpha); }

// A shadow that falls away from one side of a path.
template<class Where>
void shade(S32 count,const Where& where,F32 reach,F32 alpha)
{
    M::plain(); gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i=0;i<count;++i)
    {
        const Point here=where(i),a=where(llmax(0,i-1)),b=where(llmin(count-1,i+1));
        F32 nx=a[1]-b[1],ny=b[0]-a[0];
        const F32 length=llmax(.01f,std::sqrt(nx*nx+ny*ny));
        M::tint(dark(alpha)); gGL.vertex2f(here[0],here[1]);
        M::tint(dark(0.f)); gGL.vertex2f(here[0]+nx*reach/length,here[1]+ny*reach/length);
    }
    M::done();
}

// A strike on one medallion runs along its rail and lifts the others as it goes by.
struct Wave
{
    F32 x=0.f,y=0.f,age=9.f,force=0.f;
    F32 at(F32 u,F32 v) const
    {
        if (age>1.25f) return 0.f;
        return force*M::bump((std::hypot(u-x,v-y)-18.f-520.f*age)/44.f)*part((1.25f-age)*1.6f);
    }
    void hear(F32 u,F32 v,F32 struck,F32 strength) { if (struck<age) { x=u; y=v; age=struck; force=strength; } }
};
enum Lane : size_t { West, East, Canopy, Dock, Lanes };
// What each rail heard last frame.
inline std::array<Wave,Lanes>& waves() { static std::array<Wave,Lanes> all; return all; }

// A rail of turned gold: a bright wire on either side of a hollow, with a
// light that runs along it. pass is where the light is, thick the half width
// at each point and drawn how far the rail has been laid.
template<class Where,class Thick>
void rail(S32 count,const Where& where,const Thick& thick,F32 pass,F32 drawn,F32 alpha=1.f,const Wave& wave={})
{
    const auto& p=M::palette();
    const auto total=static_cast<size_t>(count);
    std::vector<Point> mid(total),across(total);
    for (S32 i=0;i<count;++i) mid[size_t(i)]=where(i);
    for (S32 i=0;i<count;++i)
    {
        const auto &a=mid[size_t(llmax(0,i-1))],&b=mid[size_t(llmin(count-1,i+1))];
        const F32 nx=a[1]-b[1],ny=b[0]-a[0],length=llmax(.01f,std::sqrt(nx*nx+ny*ny));
        across[size_t(i)]={nx/length,ny/length};
    }
    const auto at=[&](S32 i,F32 k) {
        const F32 h=thick(i)*k;
        return Point{mid[size_t(i)][0]+across[size_t(i)][0]*h,mid[size_t(i)][1]+across[size_t(i)][1]*h}; };
    const auto seen=[&](S32 i) { return alpha*part((drawn-F32(i)/F32(count-1))*14.f); };
    const auto shine=[&](S32 i) {
        const F32 u=F32(i)/F32(count-1);
        return M::bump((u-pass)/.09f)+.22f+.16f*std::cos(u*23.f)+1.4f*wave.at(mid[size_t(i)][0],mid[size_t(i)][1]); };
    const F32 sign=across[size_t(count/2)][1]<0.f?1.f:-1.f;
    M::ribbon(count,[&](S32 i){ auto q=at(i,0.f); q[1]-=2.4f; return q; },[&](S32 i){ return dark(.22f*seen(i)); },2.4f);
    // The hollow.
    M::plain(); gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i=0;i<count;++i)
    {
        const auto a=at(i,-sign),b=at(i,sign);
        M::tint(mix(p.rim,p.light?p.gold:p.shade,.35f)%(.92f*seen(i))); gGL.vertex2f(a[0],a[1]);
        M::tint(mix(p.rim,dark(1.f),.28f)%(.92f*seen(i))); gGL.vertex2f(b[0],b[1]);
    }
    M::done();
    M::ribbon(count,[&](S32 i){ return at(i,sign); },[&](S32 i){ return mix(p.rim,p.spark,.10f+.55f*shine(i))%seen(i); },.55f);
    M::ribbon(count,[&](S32 i){ return at(i,-sign); },[&](S32 i){ return mix(p.gold,p.spark,.25f+shine(i))%seen(i); },.6f);
    M::ribbon(count,[&](S32 i){ return at(i,0.f); },[&](S32 i){ return mix(p.gold,rgb(0xfffdf2),.2f+shine(i))%(.9f*seen(i)); },.42f);
    if (wave.age<1.25f) // the strike itself, brighter than any polish
        M::ribbon(count,[&](S32 i){ return at(i,0.f); },[&](S32 i){ return mix(p.gold,rgb(0xfffdf2),.6f)%(.85f*seen(i)*part(wave.at(mid[size_t(i)][0],mid[size_t(i)][1]))); },2.6f);
}

inline void jewel(F32 x,F32 y,F32 r,F32 t,F32 alpha=1.f)
{
    const auto& p=M::palette();
    const F32 beat=.5f+.5f*std::sin(t*1.9f+x*.02f);
    const M::Pen pen;
    pen.halo(x,y,r*(2.1f+.4f*beat),mix(p.gold,p.spark,.5f)%((.30f+.22f*beat)*alpha));
    pen.stone(x,y,r,mix(p.spark,rgb(0xffffff),.35f*beat)%alpha,p.rim%alpha,p.shade%(.8f*alpha));
}
// A falling star that runs along a path and leaves a tail.
template<class Where>
void comet(const Where& where,F32 u,F32 tail,F32 size,F32 alpha)
{
    const auto& p=M::palette();
    M::ribbon(19,[&](S32 i){ return where(part(u-tail*(1.f-F32(i)/18.f))); },
        [&](S32 i){ const F32 k=F32(i)/18.f; return p.spark%(alpha*k*k); },.7f);
    const auto q=where(part(u));
    const M::Pen pen;
    pen.halo(q[0],q[1],size*2.6f,p.spark%(.75f*alpha));
    pen.stone(q[0],q[1],size,rgb(0xfffdf2)%alpha,p.gold%alpha,p.rim%(.5f*alpha));
}

// Three cuts of medallion. They alternate along the dock like charms.
enum class Cut { Round, Lozenge, Crown };
inline Point contour(Cut cut,S32 i,F32 radius)
{
    const auto& q=AurexaProfileDraw::unitCircle()[size_t(i)];
    const F32 u=q.mV[VX],v=q.mV[VY],v2=v*v;
    if (cut==Cut::Round) return {u*radius,v*radius};
    if (cut==Cut::Crown)
    {
        const F32 k=.97f+.20f*v2*v2;
        return {u*radius*k*(1.f-.14f*v),v*radius*k};
    }
    const F32 flank=1.f-4.f*v2*(1.f-v2),k=.92f+.23f*flank*flank;
    return {u*radius*k,v*radius*k};
}
struct Touch { F32 over=0.f,on=0.f,down=0.f; bool focus=false; F32 alpha=1.f,entered=9.f,struck=9.f,force=1.f; };
// An icon jumps a little as its medallion is let go.
inline S32 pop(const Touch& k,S32 size)
{
    if (k.struck>.6f) return 0;
    return ll_round(size*.30f*k.force*std::exp(-7.f*k.struck)*std::sin(17.f*k.struck));
}

// Gold bezel, dark seat, enamel dome. Pointed at, the bezel turns to meet the
// light, four points come out of it, a gleam crosses the enamel and a star
// begins to circle the rim. Pressed, it sinks. Let go, it rings: light and
// sparks fly out, and if it is now chosen its colour floods from the middle.
inline LLColor4 medal(F32 x,F32 y,F32 r,Cut cut,const Touch& k,F32 t)
{
    const auto& p=M::palette();
    const auto& air=M::air();
    const F32 a=k.alpha,over=part(k.over),on=part(k.on);
    const F32 ring=k.struck<.6f?.10f*k.force*std::exp(-6.5f*k.struck)*std::sin(19.f*k.struck):0.f;
    const F32 grow=r*(1.f+.06f*over-.10f*k.down+ring);
    const F32 wide=llclamp(grow*.135f,1.8f,3.4f),turn=t*.45f+x*.012f+over*2.6f;
    {
        const M::Pen pen;
        if (k.struck<.62f)
        {
            // Two rings of light leave the bezel, the second one slower.
            for (const F32 late : {0.f,.09f})
            {
                const F32 q=(k.struck-late)/(.62f-late);
                if (q<0.f) continue;
                const F32 out=M::land(q),fade=(1.f-q)*(1.f-q)*a*part(k.force);
                const auto tone=late>0.f?mix(p.accent,air.glow,.5f):mix(p.gold,rgb(0xfffdf2),.7f);
                Point last=contour(cut,0,grow*(1.05f+(late>0.f?.62f:1.f)*out*k.force));
                for (S32 i=4;i<=AurexaProfileDraw::circleSegments;i+=4)
                {
                    const auto next=contour(cut,i,grow*(1.05f+(late>0.f?.62f:1.f)*out*k.force));
                    pen.line(x+last[0],y+last[1],x+next[0],y+next[1],tone%fade,.4f+2.2f*(1.f-q));
                    last=next;
                }
            }
            pen.halo(x,y,grow*2.1f,rgb(0xfffdf2)%(a*part(k.force)*part(1.f-k.struck/.22f)));
        }
        if (over+on>.01f)
            pen.halo(x,y,grow*(1.55f+.10f*std::sin(t*2.1f)),mix(p.gold,air.glow,.45f)%(a*(.42f*over+.40f*on)));
        // Four long points and eight short ones open from behind the bezel.
        if (const F32 out=llmax(over,on); out>.02f)
            for (S32 i=0;i<16;++i)
            {
                const F32 angle=F_TWO_PI*F32(i)/16.f+(on>over?t*.18f:F_PI*.25f*(1.f-over)),dx=std::cos(angle),dy=std::sin(angle);
                const F32 base=grow*(cut==Cut::Round?1.06f:1.13f),reach=(i%4==0?5.5f:i%2==0?3.2f:1.7f)*out;
                pen.line(x+dx*base,y+dy*base,x+dx*(base+reach),y+dy*(base+reach),mix(p.gold,p.spark,.5f)%(a*out),p.gold%0.f,i%4==0?.7f:.35f);
            }
    }
    const auto& wheel=AurexaProfileDraw::unitCircle();
    const F32 dx=std::cos(turn),dy=std::sin(turn);
    const auto polish=[&](S32 i) {
        const F32 light=std::abs(wheel[size_t(i)].mV[VX]*dx+wheel[size_t(i)].mV[VY]*dy),h=light*light*light*light;
        return mix(mix(p.rim,p.gold,.30f+.25f*wheel[size_t(i)].mV[VY]),rgb(0xfffbe9),.82f*h); };
    const auto enamel=[&](F32 v) {
        const auto rest=mix(mix(p.shade,p.raised,.5f+.5f*v),p.light?p.gold:air.haze,.16f*over);
        const auto sunk=mix(rest,mix(p.shade,dark(1.f),.22f*part(v)),.75f*k.down);
        return on>.995f?mix(mix(p.accent,v>0.f?air.ivory:p.shade,.10f*std::abs(v)),dark(1.f),.18f*k.down):sunk; };
    const auto seat=mix(p.rim,dark(1.f),p.light?.35f:.55f);
    struct Step { F32 r,y; S32 kind; F32 alpha; };
    const Step steps[]={{grow+6.f,-3.f,0,0.f},{grow-.5f,-1.f,0,.34f},{grow+.7f,0.f,1,0.f},{grow-.2f,0.f,1,1.f},{grow-wide*.6f,0.f,2,1.f},
        {grow-wide-.5f,0.f,3,1.f},{grow-wide-1.5f,0.f,4,1.f},{0.f,0.f,4,1.f}};
    M::plain(); gGL.begin(LLRender::TRIANGLES);
    const S32 stride=r>30.f?4:r>19.f?6:8;
    for (size_t n=1;n<std::size(steps);++n)
    {
        if (n==2) continue; // the shadow ends beneath the bezel
        for (S32 i=0;i<AurexaProfileDraw::circleSegments;i+=stride)
        {
            const auto put=[&](const Step& s,S32 j) {
                const auto q=contour(cut,j,s.r);
                const F32 v=wheel[size_t(j)].mV[VY];
                const auto c=s.kind==0?dark(1.f):s.kind==1?polish(j):s.kind==2?mix(polish(j),p.rim,.55f):s.kind==3?seat:enamel(s.r<1.f?0.f:v);
                M::tint(c%(s.alpha*a)); gGL.vertex2f(x+q[0],y+q[1]+s.y); };
            const S32 j=i+stride;
            put(steps[n-1],i); put(steps[n-1],j); put(steps[n],i);
            if (n+1<std::size(steps)) { put(steps[n-1],j); put(steps[n],i); put(steps[n],j); }
        }
    }
    M::done();
    const F32 dome=grow-wide-1.6f;
    {
        const M::Pen pen;
        if (on>.01f && on<=.995f)
        {
            // Colour floods from the middle and has a bright front.
            const auto tide=[&](S32 i,F32 size){ return contour(cut,i,dome*size); };
            for (S32 i=0;i<AurexaProfileDraw::circleSegments;i+=6)
            {
                const auto q=tide(i,on),n=tide(i+6,on);
                const auto tone=mix(p.accent,air.ivory,.08f);
                pen.tri(x,y,p.accent%a,x+q[0],y+q[1],tone%a,x+n[0],y+n[1],tone%a);
                pen.line(x+q[0],y+q[1],x+n[0],y+n[1],mix(p.gold,rgb(0xfffdf2),.5f)%(a*part(2.f-2.f*on)),.8f);
            }
        }
        if (k.entered<.62f)
        {
            // The gleam: a slanted band of light, cut to the shape of the dome.
            const F32 q=M::soft(k.entered/.62f),where=-1.5f+3.f*q,size=dome*(cut==Cut::Round?.97f:.84f);
            for (S32 i=-5;i<=5;++i)
            {
                const F32 off=where+i*.075f,half=1.f-off*off;
                if (half<=0.f) continue;
                const F32 h=size*std::sqrt(half),mx=x+size*off*.906f,my=y-size*off*.423f;
                pen.line(mx-.423f*h,my-.906f*h,mx+.423f*h,my+.906f*h,rgb(0xffffff)%(a*(p.light?.62f:.34f)*(1.f-std::abs(i)/6.f)),size*.026f);
            }
        }
    }
    {
        // One engraved line inside, and the window's light on the dome.
        const M::Pen pen;
        Point last=contour(cut,0,grow*.74f);
        const S32 fine=cut==Cut::Round?12:8;
        for (S32 i=fine;i<=AurexaProfileDraw::circleSegments;i+=fine)
        {
            const auto next=contour(cut,i,grow*.74f);
            pen.line(x+last[0],y+last[1],x+next[0],y+next[1],mix(p.rim,on>.5f?air.ivory:p.gold,.35f)%(a*(.42f+.3f*over)),.2f);
            last=next;
        }
        last=contour(cut,18,grow-wide-2.4f);
        for (S32 i=28;i<=78;i+=10)
        {
            const auto next=contour(cut,i,grow-wide-2.4f);
            const F32 u=F32(i-48)/30.f;
            pen.line(x+last[0],y+last[1],x+next[0],y+next[1],rgb(0xffffff)%(a*(p.light?.85f:.38f)*part(1.f-u*u)),.35f);
            last=next;
        }
        if (over>.02f && t>0.f)
        {
            // The star that circles the rim, and the light it leaves behind.
            const F32 lap=std::fmod(t*.42f+x*.003f,1.f)*AurexaProfileDraw::circleSegments;
            const S32 all=AurexaProfileDraw::circleSegments;
            const auto rim=[&](F32 back) {
                const F32 at=std::fmod(lap-back+2.f*all,F32(all));
                const S32 i=S32(at);
                const auto q=contour(cut,i,grow-.2f),n=contour(cut,(i+1)%all,grow-.2f);
                const F32 f=at-i;
                return Point{x+q[0]+(n[0]-q[0])*f,y+q[1]+(n[1]-q[1])*f}; };
            const auto head=rim(0.f);
            auto from=head;
            for (S32 i=1;i<=12;++i)
            {
                const auto to=rim(i*all*.026f);
                const F32 fade=a*over*(1.f-i/12.f);
                pen.line(from[0],from[1],to[0],to[1],rgb(0xfffdf2)%fade,.95f);
                from=to;
            }
            pen.halo(head[0],head[1],8.f,air.glow%(.9f*a*over));
            pen.stone(head[0],head[1],4.6f*over,rgb(0xfffdf2)%(a*over),p.gold%(a*over),p.rim%(.7f*a*over));
        }
        if (k.focus) pen.ring(x,y,grow*1.14f+2.f,grow*1.14f+2.f,p.light?p.accent%a:p.spark%a,.75f);
    }
    M::sparks(x,y,grow*1.02f,grow*1.25f,k.struck,k.force*a,r>19.f?16:12);
    return mix(mix(p.ink,p.accent,over),p.face,part(on*1.6f-.3f))%a;
}

// A pointed plate for a name, hung under its medallion.
inline void nameplate(F32 x,F32 y,F32 half,F32 tall,F32 over,F32 on,F32 alpha)
{
    over=part(over);
    const auto& p=M::palette();
    const F32 h=tall*.5f+.9f,tip=llmin(half*.28f,h*.72f);
    const std::array<Point,7> edge{{{-half,0.f},{-half+tip,h},{half-tip,h},{half,0.f},{half-tip,-h},{-half+tip,-h},{-half,0.f}}};
    const auto top=mix(p.raised,p.accent,.10f*over+.14f*on)%alpha,foot=mix(p.face,p.accent,.14f*over+.18f*on)%alpha;
    const M::Pen pen;
    for (size_t i=1;i<edge.size();++i)
        pen.line(x+edge[i-1][0],y+edge[i-1][1]-1.6f,x+edge[i][0],y+edge[i][1]-1.6f,dark(.20f*alpha),1.8f);
    for (size_t i=1;i<edge.size();++i)
    {
        const auto &a=edge[i-1],&b=edge[i];
        const auto ca=a[1]>0.f?top:a[1]<0.f?foot:mix(top,foot,.5f),cb=b[1]>0.f?top:b[1]<0.f?foot:mix(top,foot,.5f);
        pen.tri(x,y,mix(top,foot,.5f),x+a[0],y+a[1],ca,x+b[0],y+b[1],cb);
    }
    for (size_t i=1;i<edge.size();++i)
    {
        const auto &a=edge[i-1],&b=edge[i];
        const F32 up=i<4?.75f:.1f;
        pen.line(x+a[0],y+a[1],x+b[0],y+b[1],M::metal(p.light?up*.5f:up+.4f*over)%alpha,.45f);
    }
    const F32 lit=llmax(over,on);
    if (lit<.01f) return;
    const F32 reach=(half-tip-1.f)*lit;
    const auto tone=on>over?p.accent:mix(p.gold,rgb(0xfffdf2),p.light?.1f:.5f);
    pen.line(x-reach,y-h,x,y-h,tone%0.f,tone%(alpha*lit),.9f);
    pen.line(x,y-h,x+reach,y-h,tone%(alpha*lit),tone%0.f,.9f);
    for (const F32 side : {-1.f,1.f})
    {
        pen.halo(x+side*(half+1.f),y,6.f*lit,p.gold%(.5f*alpha*lit));
        pen.stone(x+side*(half+1.f),y,3.6f*lit,p.spark%(alpha*lit),p.rim%(alpha*lit),p.shade%(.5f*alpha*lit));
    }
}

// The hanging sky chart. Its lip is the day and the hours are set on it.
struct Arch
{
    S32 cx,top,span,depth;
    F32 drop(F32 u) const { return 7.f+(depth-7.f)*(1.f-u*u); }
    static F32 station(S32 step) { return .3f*F32(step-3); }
    S32 stationY(S32 step) const { const F32 u=station(step); return ll_round(top-drop(u)-5.f*(1.f-u*u)); }
    static F32 day(F32 hour)
    {
        // Each station stands where the sun is at that hour.
        static constexpr std::array<Point,6> path{{{0.f,-.97f},{6.25f,-.3f},{12.5f,0.f},{18.7f,.3f},{23.25f,.6f},{24.f,.97f}}};
        size_t i=1;
        while (i+1<path.size() && hour>path[i][0]) ++i;
        const F32 f=(hour-path[i-1][0])/(path[i][0]-path[i-1][0]);
        return path[i-1][1]+(path[i][1]-path[i-1][1])*f;
    }
};
inline Arch arch(S32 width,S32 top,S32 percent)
{
    const S32 side=llclamp(width/2-183,218,305);
    return {width/2,top,llmin(width/2-side-5,percent*4),llclamp((percent*87+50)/100,86,105)};
}
inline void canopy(const Arch& a,F32 shown,F32 t)
{
    const auto& p=M::palette();
    const auto& air=M::air();
    constexpr S32 count=113;
    const auto u=[](S32 i){ return 2.f*F32(i)/F32(count-1)-1.f; };
    const auto lip=[&](S32 i){ return Point{a.cx+u(i)*a.span,a.top-a.drop(u(i))}; };
    shade(count,[&](S32 i){ auto q=lip(i); q[1]-=8.f*(1.f-u(i)*u(i)); return q; },-15.f,.26f);
    for (S32 band=0;band<2;++band)
    {
        M::plain(); gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i=0;i<count;++i)
        {
            const auto q=lip(i);
            const F32 far_=part((std::abs(u(i))-.45f)*1.5f);
            const auto crown=mix(p.raised,air.haze,.10f*far_),foot=mix(mix(p.face,p.shade,.5f),air.haze,.30f*far_);
            const F32 middle=a.top-(a.top-q[1])*.55f;
            M::tint(band?mix(crown,foot,.35f):crown); gGL.vertex2f(q[0],band?middle:F32(a.top));
            M::tint(band?foot:mix(crown,foot,.35f)); gGL.vertex2f(q[0],band?q[1]:middle);
        }
        M::done();
    }
    const F32 laid=land(shown)*1.06f;
    {
        const M::Pen pen;
        // The outer sky has its stars, day and night.
        for (S32 side=-1;side<=1;side+=2)
            for (S32 i=0;i<9;++i)
            {
                const F32 v=side*(.60f+F32((i*13)%17)*.021f),d=6.f+(a.drop(v)-16.f)*F32((i*5)%9)/9.f;
                const F32 beat=.5f+.5f*std::sin(1.7f*t+i*9.6f);
                const auto tone=p.light?mix(p.rim,p.gold,.4f):p.spark;
                if (i%3==0) pen.halo(a.cx+v*a.span,a.top-d,5.f+3.f*beat,tone%(.45f*beat*shown));
                pen.glint(a.cx+v*a.span,a.top-d,(i%3==0?3.4f:1.7f)*(.7f+.4f*beat),tone%((.5f+.5f*beat)*shown));
            }
        // Divisions cut into the enamel just inside the lip.
        for (S32 i=-72;i<=72;++i)
        {
            const F32 v=F32(i)/74.f,x=a.cx+v*a.span,y=a.top-a.drop(v)+3.5f,edge=part((laid-std::abs(v))*9.f);
            const bool major=i%6==0;
            pen.line(x,y,x,y+(major?7.f:3.4f),mix(p.rim,p.accent,major?.7f:.15f)%(edge*(major?.85f:.55f)),.25f);
        }
        pen.halo(F32(a.cx),F32(a.top-a.depth),a.depth*1.1f,air.glow%(.10f*shown));
    }
    // Two rails carry the hours. The second hangs a little lower in the middle.
    const F32 pass=std::fmod(t*.075f,1.f)*1.5f-.25f;
    const auto outer=[&](S32 i){ auto q=lip(i); q[1]-=9.f*(1.f-u(i)*u(i)); return q; };
    const auto laidAt=[&](F32 v){ return part((laid-std::abs(v))*9.f); };
    M::ribbon(count,outer,[&](S32 i){ return mix(p.rim,p.spark,.25f+M::bump((F32(i)/(count-1)-pass)/.07f))%laidAt(u(i)); },.5f);
    M::ribbon(count,[&](S32 i){ auto q=lip(i); q[1]-=12.5f*(1.f-u(i)*u(i)); return q; },[&](S32 i){ return mix(p.rim,p.gold,.6f)%(.6f*laidAt(u(i))); },.3f);
    rail(count,lip,[&](S32 i){ return 2.3f-1.2f*u(i)*u(i); },pass,2.f,M::soft(shown*2.f),waves()[Canopy]);

    // The sun is set on the rail behind the hours, so it lights each in turn.
    const F32 day=Arch::day(p.hour),here=-.97f+(day+.97f)*land(shown),fade=part((.97f-std::abs(day))*14.f);
    const F32 sunY=a.top-a.drop(here)-5.f*(1.f-here*here);
    M::luminary(a.cx+here*a.span,sunY,8.5f,fade*part(shown*3.f),1.35f+.08f*std::sin(t*1.1f),1.3f,t*.12f);
    for (const F32 side : {-1.f,1.f}) jewel(a.cx+side*a.span,a.top-8.f,8.f,t,shown);
}

// Sunrise and sunset: the same half sun, on its way up or down.
inline void halfSun(F32 x,F32 y,bool rising,const LLColor4& ink)
{
    const M::Pen pen;
    Point last{x+4.6f,y-2.f};
    for (S32 i=1;i<=12;++i)
    {
        const F32 a=F_PI*F32(i)/12.f;
        const Point next{x+4.6f*std::cos(a),y-2.f+4.6f*std::sin(a)};
        pen.line(last[0],last[1],next[0],next[1],ink,.45f);
        last=next;
    }
    pen.line(x-8.f,y-2.f,x+8.f,y-2.f,ink,.45f);
    pen.line(x-4.7f,y-5.4f,x+4.7f,y-5.4f,ink,.45f);
    const F32 tip=rising?9.f:5.f,tail=rising?5.f:9.f,wing=rising?-2.f:2.f;
    pen.line(x,y+tail,x,y+tip,ink,.45f);
    pen.line(x,y+tip,x-2.2f,y+tip+wing,ink,.45f);
    pen.line(x,y+tip,x+2.2f,y+tip+wing,ink,.45f);
}

// The heading, as marks that slide past under the name.
inline void bearings(const Arch& a,S32 rule,F32 heading)
{
    const auto& p=M::palette();
    const F32 extent=F32(llmin(a.span/2,165)),gap=extent/52.f,whole=std::floor(heading/5.f)*5.f;
    const M::Pen pen;
    for (S32 d=-60;d<=60;d+=5)
    {
        const F32 x=(F32(d)-(heading-whole))*gap,away=std::abs(x);
        if (away<40.f || away>extent) continue;
        const bool major=(d+S32(whole))%15==0;
        const F32 base=rule-2.f+9.f*x*x/(extent*extent),seen=soft((extent-away)/26.f)*soft((away-38.f)/9.f);
        pen.line(a.cx+x,base,a.cx+x,base+(major?7.5f:4.f),p.accent%(seen*(major?.95f:.6f)),major?.45f:.25f);
    }
}

// The quiet end of calm mode: one bow of gold with the sun still on it.
inline void sliver(S32 cx,S32 top,S32 half,F32 t)
{
    const auto& p=M::palette();
    constexpr S32 count=65;
    const auto lip=[&](S32 i){ const F32 u=2.f*F32(i)/F32(count-1)-1.f; return Point{cx+u*half,top-39.f+37.f*u*u}; };
    shade(count,lip,-9.f,.22f);
    M::plain(); gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i=0;i<count;++i)
    {
        const auto q=lip(i);
        M::tint(p.raised); gGL.vertex2f(q[0],F32(top));
        M::tint(p.face); gGL.vertex2f(q[0],q[1]);
    }
    M::done();
    rail(count,lip,[&](S32){ return 1.7f; },std::fmod(t*.1f,1.f)*1.6f-.3f,2.f);
    const F32 u=Arch::day(p.hour);
    M::luminary(cx+u*half,top-39.f+37.f*u*u,5.4f,part((.97f-std::abs(u))*14.f),1.1f,1.2f,t*.12f);
}

// A leaf of enamel in each corner, and the sunburst behind your portrait.
inline void leaf(F32 w,F32 top,bool east,F32 portrait,F32 over,F32 shown,F32 t)
{
    const auto& p=M::palette();
    const auto& air=M::air();
    constexpr S32 count=73;
    const auto x=[&](F32 v){ return east?w-v:v; };
    const auto edge=[&](S32 i) {
        const F32 u=F32(i)/F32(count-1),d=llmax(0.f,(u-.8f)/.2f);
        return Point{x(u*212.f),top-82.f-15.f*std::sin(u*F_PI*1.37f)+64.f*d*d}; };
    shade(count,[&](S32 i){ auto q=edge(i); q[1]-=2.f; return q; },east?14.f:-14.f,.24f);
    M::plain(); gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i=0;i<count;++i)
    {
        const auto q=edge(i);
        M::tint(p.raised); gGL.vertex2f(q[0],top);
        M::tint(mix(p.face,p.shade,.45f)); gGL.vertex2f(q[0],q[1]);
    }
    M::done();
    const F32 ox=x(51.f),oy=top-48.f,r=portrait*.5f;
    {
        const M::Pen pen;
        pen.halo(ox,oy,r*2.1f,mix(p.gold,air.glow,.4f)%(((p.light?.55f:.34f)+.35f*over)*shown));
        // Long and short rays, breathing slowly as the burst turns.
        for (S32 i=0;i<60;++i)
        {
            const F32 a=F_TWO_PI*F32(i)/60.f+t*.035f*(east?-1.f:1.f),dx=std::cos(a),dy=std::sin(a);
            const bool major=i%5==0;
            const F32 from=r+(major?5.f:6.5f),to=from+(major?9.5f+1.6f*std::sin(t*1.3f+i)+5.f*over:(i%5==2||i%5==3?3.2f:5.f)+2.5f*over)*land(shown);
            if (oy+dy*to>top-1.f) continue;
            pen.line(ox+dx*from,oy+dy*from,ox+dx*to,oy+dy*to,mix(p.rim,p.gold,major?.5f:.2f),mix(p.rim,p.gold,.5f)%.25f,major?.75f:.35f);
        }
        pen.ring(ox,oy,r+4.3f,r+4.3f,mix(p.rim,p.gold,.35f),.35f);
    }
    rail(count,edge,[&](S32 i){ return 2.2f-1.3f*F32(i)/F32(count-1); },std::fmod(t*.07f+(east?.5f:0.f),1.f)*1.6f-.3f,land(shown)*1.1f);
    const F32 a=t*.42f+(east?3.14f:0.f);
    if (const F32 u=ox+std::cos(a)*(r+5.f),v=oy+std::sin(a)*(r+5.f); v<top-5.f)
    {
        const M::Pen pen;
        pen.halo(u,v,9.f,p.gold%(.6f*shown));
        pen.stone(u,v,4.4f,(p.light?p.accent:p.spark)%shown,p.rim%shown,p.face%0.f);
    }
}
// The bezel goes over the edge of the picture.
inline void bezel(F32 x,F32 y,F32 r,F32 t)
{
    const auto& p=M::palette();
    const M::Pen pen;
    pen.ring(x,y,r-.6f,r-.6f,mix(p.rim,dark(1.f),.45f),.5f);
    const auto& wheel=AurexaProfileDraw::unitCircle();
    const F32 dx=std::cos(t*.5f),dy=std::sin(t*.5f);
    for (S32 i=0;i<AurexaProfileDraw::circleSegments;i+=3)
    {
        const auto &a=wheel[size_t(i)],&b=wheel[size_t(i+3)];
        const F32 light=std::abs(a.mV[VX]*dx+a.mV[VY]*dy),h=light*light*light;
        pen.line(x+a.mV[VX]*(r+1.2f),y+a.mV[VY]*(r+1.2f),x+b.mV[VX]*(r+1.2f),y+b.mV[VY]*(r+1.2f),
            mix(mix(p.rim,p.gold,.4f),rgb(0xfffbe9),.85f*h),1.1f);
    }
}

// The tools by each corner stand on a quarter circle.
struct Quarter
{
    static constexpr F32 shelf=98.f;
    S32 start,pitch;
    F32 down(F32 u) const { return shelf+pitch*1.32f*std::sqrt(llmax(0.f,1.f-u*u)); }
    S32 x(S32 seat) const { return start+pitch*seat; }
    Point at(F32 angle,F32 out=0.f) const // from the screen's edge and its top
    {
        return {start+(3.f*pitch+out)*std::sin(angle),shelf+(1.32f*pitch+out)*std::cos(angle)};
    }
    F32 angle(S32 seat) const { return std::asin(F32(seat)/3.f); }
};
inline Quarter quarter(S32 width,S32 nominal)
{
    const S32 room=llmin(304,width/2-184),pitch=llclamp(nominal,46,(room-18)/4);
    return {pitch/2+10,pitch};
}
inline void fan(const Quarter& q,F32 w,F32 top,bool east,F32 shown,F32 t)
{
    const auto& p=M::palette();
    const auto set=[&](const Point& v){ return Point{east?w-v[0]:v[0],top-v[1]}; };
    const auto arc=[&](F32 u,F32 out=0.f){ return set(q.at(-.12f+1.86f*u,out)); };
    constexpr S32 count=65;
    const F32 drawn=land(shown*1.2f-.2f)*1.1f;
    rail(count,[&](S32 i){ return arc(F32(i)/(count-1)); },[&](S32 i){ const F32 u=F32(i)/(count-1); return .5f+1.9f*std::sqrt(llmax(0.f,4.f*u*(1.f-u))); },
        std::fmod(t*.08f+(east?.4f:0.f),1.f)*1.6f-.3f,drawn,1.f,waves()[east?East:West]);
    {
        const M::Pen pen;
        for (S32 i=2;i<62;++i)
        {
            const F32 u=F32(i)/64.f,edge=part((drawn-u)*12.f)*part(llmin(u,1.f-u)*12.f);
            const auto a=arc(u,5.f),b=arc(u,i%5==0?12.f:8.f);
            pen.line(a[0],a[1],b[0],b[1],(p.light?p.gold:p.spark)%(edge*(i%5==0?.95f:.65f)),.3f);
        }
    }
    M::ribbon(count,[&](S32 i){ return arc(F32(i)/(count-1),5.f); },[&](S32 i){ const F32 u=F32(i)/(count-1); return mix(p.gold,p.spark,.5f)%(.7f*part((drawn-u)*12.f)*part(llmin(u,1.f-u)*9.f)); },.3f);
    if (t>0.f)
    {
        const F32 run=std::fmod(t*.11f+(east?.45f:0.f),1.f);
        comet([&](F32 u){ return arc(u,5.f); },run,.16f,5.f,shown*soft(llmin(run,1.f-run)*8.f));
    }
}

// One wing of the dock. The rail swings up from the clock to a star, and a
// sextant's scale is drawn above it.
struct Wing
{
    F32 cx,side,start,span,base,rise;
    F32 height(F32 u) const { return base+rise*(1.f-std::sqrt(llmax(0.f,1.f-.90f*u*u)))/.68377223f; }
    F32 x(F32 u) const { return cx+side*(start+span*u); }
    F32 along(F32 pos) const { return llclamp((std::abs(pos-cx)-start)/span,0.f,1.f); }
    S32 seat(S32 pos) const { return ll_round(height(along(F32(pos)))); }
    F32 bow(F32 u,F32 s) const { return height(u)+llmin(46.f*s,.14f*span)*4.f*u*(1.f-u); }
};
inline Wing wing(const LLRect& clock,const LLRect& tray,S32 tallest,S32 band,F32 scale,S32 side)
{
    // At a compact width keep the high outer tips, but reduce the climb for a
    // short wing with very few tools. Both sides stay registered to the dial.
    const F32 cx=F32(clock.getCenterX()),start=clock.getWidth()*.336f,distance=side<0?cx-tray.mLeft:tray.mRight-cx;
    const F32 span=llmax(1.f,distance-start-ll_round(13.f*scale));
    const F32 base=llmax(llmax(46.f*scale,F32(clock.getCenterY())*.72f),.5f*tallest+band+9.f);
    return {cx,F32(side),start,span,base,llmin(88.f*scale,.26f*span)};
}
inline void sweep(const Wing& w,F32 s,F32 shown,F32 t)
{
    const auto& p=M::palette();
    const S32 count=llclamp(ll_round(w.span/4.f),28,170)+1;
    const auto lift=[](F32 u){ return 4.f*u*(1.f-u); };
    const F32 drawn=land(shown)*1.1f,pass=std::fmod(t*.085f+(w.side>0.f?.5f:0.f),1.f)*1.5f-.25f;
    const auto bow=[&](F32 u){ return Point{w.x(u),w.bow(u,s)}; };
    // The scale: a fine wire with divisions that stand square to it.
    M::ribbon(count,[&](S32 i){ return bow(F32(i)/(count-1)); },[&](S32 i){ const F32 u=F32(i)/(count-1); return mix(p.gold,p.spark,.35f+M::bump((u-pass)/.08f))%part((drawn-u)*12.f); },.5f);
    M::ribbon(count,[&](S32 i){ const F32 u=F32(i)/(count-1); auto q=bow(u); q[1]-=4.5f*s*lift(u); return q; },
        [&](S32 i){ const F32 u=F32(i)/(count-1); return mix(p.rim,p.gold,.5f)%(.75f*part((drawn-u)*12.f)); },.35f);
    {
        const M::Pen pen;
        const S32 n=llmax(8,ll_round(w.span/(6.f*s)));
        for (S32 i=1;i<n;++i)
        {
            const F32 u=F32(i)/n;
            const auto q=bow(u);
            const F32 slope=(w.bow(llmin(1.f,u+.005f),s)-w.bow(llmax(0.f,u-.005f),s))/(.01f*w.span);
            const F32 tick=s*(i%5==0?7.f:3.6f)*(1.f+1.1f*waves()[Dock].at(q[0],w.height(u)))/std::sqrt(1.f+slope*slope);
            pen.line(q[0],q[1],q[0]-w.side*slope*tick,q[1]+tick,(p.light&&i%5?p.gold:p.spark)%(part((drawn-u)*12.f)*(i%5==0?1.f:.75f)),i%5==0?.45f:.28f);
        }
    }
    rail(count,[&](S32 i){ const F32 u=F32(i)/(count-1); return Point{w.x(u),w.height(u)}; },
        [&](S32 i){ return s*(.9f+3.3f*lift(F32(i)/(count-1))); },pass,drawn,1.f,waves()[Dock]);
    if (t>0.f)
    {
        const F32 run=std::fmod(t*.095f+(w.side>0.f?.35f:0.f),1.f);
        comet(bow,run,.12f,5.6f*s,shown*soft(llmin(run,1.f-run)*9.f));
    }
    const F32 end=part(shown*2.f-1.f),rung=part(waves()[Dock].at(w.x(1.f),w.height(1.f)));
    jewel(w.x(1.f),w.height(1.f),(10.f+1.2f*std::sin(t*1.6f+w.side)+6.f*rung)*s,t,end);
}
// The light that goes to whatever you point at.
inline void lantern(F32 x,F32 y,F32 amount)
{
    if (amount<.01f) return;
    const auto& air=M::air();
    const auto& p=M::palette();
    const M::Pen pen;
    pen.halo(x,y,17.f,air.glow%(.75f*amount));
    pen.stone(x,y,6.5f*(.5f+.5f*amount),rgb(0xfffdf2)%amount,p.gold%amount,p.rim%(.6f*amount));
}

// The chart of who is near, on an enamel dial.
inline void chart(F32 x,F32 y,F32 r,F32 heading,F32 t)
{
    const auto& p=M::palette();
    const auto& air=M::air();
    const F32 a=heading*DEG_TO_RAD,in=r-7.f;
    {
        const M::Pen pen;
        for (S32 k=0;k<5;++k) pen.disc(x,y-2.5f,r+.5f+2.4f*k,dark(.064f));
        pen.disc(x,y,r,mix(p.rim,p.gold,.45f),p.rim);
        pen.disc(x,y,r-3.2f,mix(p.rim,dark(1.f),.35f));
        pen.disc(x,y,r-4.f,p.raised,mix(p.face,p.shade,.6f));
    }
    bezel(x,y,r-2.6f,t);
    // A beam opens ahead of you, brightest where you stand.
    M::plain(); gGL.begin(LLRender::TRIANGLES);
    const auto beam=p.light?mix(p.gold,air.glow,.4f):air.glow;
    for (S32 i=0;i<16;++i)
    {
        const F32 u=F32(i)/8.f-1.f,v=F32(i+1)/8.f-1.f,m=(u+v)*.5f;
        M::tint(beam%(.70f*(1.f-m*m))); gGL.vertex2f(x,y);
        M::tint(beam%(.08f*(1.f-u*u))); gGL.vertex2f(x+in*std::sin(a+u*.44f),y+in*std::cos(a+u*.44f));
        M::tint(beam%(.08f*(1.f-v*v))); gGL.vertex2f(x+in*std::sin(a+v*.44f),y+in*std::cos(a+v*.44f));
    }
    M::done();
    const M::Pen pen;
    pen.ring(x,y,in*.46f,in*.46f,mix(p.rim,p.gold,.3f)%.75f,.4f);
    pen.ring(x,y,in*.76f,in*.76f,p.rim%.38f,.25f);
    for (S32 i=0;i<8;++i) // a fine wind rose
    {
        const F32 turn=F_PI*.25f*i,dx=std::sin(turn),dy=std::cos(turn);
        pen.line(x+dx*in*.12f,y+dy*in*.12f,x+dx*in*(i%2?.30f:.42f),y+dy*in*(i%2?.30f:.42f),p.rim%.6f,p.rim%0.f,i%2?.25f:.5f);
    }
    if (t>0.f)
    {
        const F32 wave=std::fmod(t*.20f,1.f);
        pen.ring(x,y,in*(.1f+.88f*wave),in*(.1f+.88f*wave),p.gold%(.55f*(1.f-wave)*part(wave*6.f)),.5f);
    }
    for (S32 i=3;i<70;++i)
    {
        const F32 turn=i*F_TWO_PI/72.f,dx=std::sin(turn),dy=std::cos(turn),deep=i%18==0?8.f:i%6==0?6.f:3.2f;
        pen.line(x+dx*in,y+dy*in,x+dx*(in-deep),y+dy*(in-deep),(i%6?mix(p.rim,p.muted,.4f)%.75f:p.accent),i%18==0?.6f:.28f);
    }
    for (S32 i=1;i<4;++i)
        pen.stone(x+(r-2.f)*std::sin(F_PI_BY_TWO*i),y+(r-2.f)*std::cos(F_PI_BY_TWO*i),5.2f,p.spark,p.rim,p.shade);
    pen.stone(x,y+r-2.f,6.4f,p.spark,p.rim,p.shade);
    const F32 hx=x+(r-2.f)*std::sin(a),hy=y+(r-2.f)*std::cos(a);
    pen.halo(hx,hy,12.f,air.glow%.95f);
    pen.disc(hx,hy,3.8f,p.accent);
    pen.disc(hx,hy,2.f,air.ivory);
}
// People are stars on the chart. Friends are larger, gold-ringed ones.
inline void person(F32 x,F32 y,bool friendly,F32 over,F32 beat,F32 alpha)
{
    const auto& p=M::palette();
    const auto tone=friendly?p.accent:p.ink;
    const M::Pen pen;
    pen.halo(x,y,(friendly?11.f:8.f)*(1.f+.12f*beat+.5f*over),(friendly?p.gold:tone)%((friendly?.65f:.26f)*alpha));
    if (friendly || over>.01f) pen.ring(x,y,6.2f+over,6.2f+over,mix(p.rim,p.gold,.4f)%(alpha*(friendly?.9f:over)),.4f);
    pen.stone(x,y,(friendly?4.9f:4.2f)+.5f*beat+1.6f*over,tone%alpha,mix(tone,p.rim,.45f)%alpha,p.face%(.6f*alpha));
}
inline void you(F32 x,F32 y,F32 t)
{
    const auto& p=M::palette();
    const M::Pen pen;
    pen.disc(x,y,6.f,mix(p.rim,p.gold,.5f));
    pen.disc(x,y,4.8f,p.shade);
    pen.stone(x,y,4.f+.3f*std::sin(t*2.f),p.accent,mix(p.accent,p.rim,.4f),p.shade);
}

// The clock: the painted lake under glass, in a turned gold case with a ring
// of night-blue enamel. The ring is the day and its stone is the hour, so
// turning it turns the sky inside.
inline void watch(const LLRect& box,F32 over,F32 held,F32 t,F32 struck=9.f,F32 force=1.f)
{
    const S32 d=llmin(box.getWidth(),box.getHeight());
    if (d<8) return;
    if (d<68) { M::dial(box,t); return; }
    const auto& p=M::palette();
    const auto& air=M::air();
    const F32 s=d/128.f,x=F32(box.getCenterX()),y=F32(box.getCenterY()),inner=47.f*s;
    {
        const M::Pen pen;
        for (S32 k=0;k<5;++k) pen.disc(x,y-3.f*s,(62.5f+3.f*k)*s,dark(.072f));
        if (over>.01f)
        {
            pen.halo(x,y,92.f*s,air.glow%(.55f*over));
            for (S32 i=0;i<24;++i)
            {
                const F32 a=F_TWO_PI*i/24.f+t*.05f,dx=std::sin(a),dy=std::cos(a),reach=(i%2?4.f:8.f)*over*s;
                pen.line(x+dx*64.f*s,y+dy*64.f*s,x+dx*(64.f*s+reach),y+dy*(64.f*s+reach),p.spark%over,p.gold%0.f,.6f*s);
            }
        }
    }
    static constexpr std::array<const char*,4> names{"AeloMeridianDial_dawn","AeloMeridianDial_day","AeloMeridianDial_dusk","AeloMeridianDial_night"};
    const S32 r=ll_round(inner);
    const LLRect scene(box.getCenterX()-r,box.getCenterY()+r,box.getCenterX()+r,box.getCenterY()-r);
    AurexaProfileDraw::rounded(scene,F32(r),air.zenith,air.haze);
    const auto paintings=M::phase(p.hour);
    const auto show=[&](S32 index,F32 alpha)
    {
        if (alpha<.004f) return;
        const auto art=LLUI::getUIImage(names[size_t(index)]);
        if (art.isNull() || art->getImage().isNull()) return;
        const auto tone=LLColor4::white%alpha;
        AurexaProfileDraw::rounded(scene,F32(r),tone,tone,art->getImage().get());
    };
    show(paintings.from,1.f);
    show((paintings.from+1)%4,paintings.to);

    // The sun climbs from the western hills and sinks by the observatory; the
    // moon takes the same road at night.
    const bool night=p.hour<6.f || p.hour>=18.9f;
    const F32 course=part(night?std::fmod(p.hour+24.f-18.9f,24.f)/11.1f:(p.hour-6.f)/12.9f);
    const F32 lake=y-.248f*inner,sunX=x+inner*(-.50f+.90f*course);
    const F32 sunY=lake+inner*(.12f+.72f*std::sin(F_PI*course)),seen=part(llmin(course,1.f-course)*16.f);
    M::luminary(sunX,sunY,7.2f*s,seen,1.2f+.08f*std::sin(t*1.2f),1.1f,t*.12f);
    {
        const M::Pen pen;
        if (p.night>.2f)
            for (S32 i=0;i<14;++i)
            {
                const F32 a=.95f+F32((i*47)%31)/31.f*1.65f,q=inner*(.42f+.5f*F32((i*29)%17)/17.f),beat=.5f+.5f*std::sin(t*1.6f+i*2.7f);
                pen.disc(x+q*std::cos(a),y+q*std::sin(a),.7f*s,air.ivory%(p.night*(.35f+.6f*beat)));
            }
        // Light on the water, broken by small waves.
        const auto shine=[&](F32 mid,F32 deep,F32 half,const LLColor4& c) {
            pen.line(mid-half,deep,mid,deep,c%0.f,c,.4f*s+.1f);
            pen.line(mid,deep,mid+half,deep,c,c%0.f,.4f*s+.1f); };
        for (S32 i=0;i<14;++i)
        {
            const F32 u=F32(i)/14.f,wave=std::sin(t*1.7f+i*2.31f);
            shine(sunX*(1.f-.35f*u)+x*.35f*u+(2.f+5.f*u)*s*std::sin(t*.9f+i*4.7f),lake-(1.5f+22.f*u)*s,(2.6f+6.f*u+2.f*wave)*s,air.ivory%(seen*(1.f-u)*(.62f+.3f*wave)));
        }
        // Each sail pivots at the mast foot as the hull crosses the sun path.
        const F32 bx=x+(-2.f+15.f*std::sin(t*.18f))*s,by=lake-9.f*s+.6f*s*std::sin(t*2.1f),lean=1.1f*s*std::sin(t*2.1f+.7f);
        const auto hull=mix(air.zenith,LLColor4::black,.6f),linen=rgb(0xfffae7),warm=mix(p.gold,rgb(0x8fe6ff),p.night);
        const F32 hx=bx+lean,hy=by+15.f*s;
        pen.tri(hx,hy,linen,bx-6.2f*s,by+1.6f*s,mix(linen,air.glow,.5f),bx-.5f*s,by+1.2f*s,linen);
        pen.tri(hx+.6f*s,hy-3.f*s,warm,bx+.9f*s,by+1.3f*s,linen,bx+5.2f*s,by+1.5f*s,warm);
        pen.line(hx,hy,bx-6.2f*s,by+1.6f*s,linen%.8f,.15f);
        pen.line(bx,by,hx,hy+.8f*s,hull,.35f*s);
        pen.tri(bx-7.4f*s,by+.3f*s,hull,bx+7.4f*s,by+.3f*s,hull,bx-5.f*s,by-2.2f*s,hull);
        pen.tri(bx+7.4f*s,by+.3f*s,hull,bx-5.f*s,by-2.2f*s,hull,bx+5.f*s,by-2.2f*s,hull);
        pen.line(bx-7.4f*s,by+.4f*s,bx+7.4f*s,by+.4f*s,p.gold,.3f*s);
        shine(bx,by-4.2f*s,8.f*s,linen%.6f);
        shine(bx+lean,by-6.6f*s,5.f*s,linen%.4f);
        // Birds go over in the daytime.
        if (p.night<.9f && t>0.f)
        {
            const F32 cycle=std::fmod(t*.05f+.2f,1.f),strength=part(llmin(cycle,1.f-cycle)*9.f)*(1.f-p.night);
            for (S32 i=0;i<3;++i)
            {
                const F32 u=x+(-27.f+52.f*cycle-6.f*i)*s,v=y+(21.f+4.f*std::cos(cycle*F_TWO_PI)-2.2f*i)*s,beat=std::sin(t*5.2f+1.5f*i);
                for (const F32 w : {-1.f,1.f})
                {
                    pen.line(u,v,u+w*1.9f*s,v+.9f*s,hull%strength,.25f*s+.1f);
                    pen.line(u+w*1.9f*s,v+.9f*s,u+w*4.f*s,v+1.4f*beat*s,hull%strength,hull%(.3f*strength),.2f*s+.1f);
                }
            }
        }
        // A shadow at the foot of the picture, for the time.
        for (S32 k=0;k<4;++k) pen.halo(x,y-29.f*s,(34.f+5.f*k)*s,mix(air.zenith,LLColor4::black,.7f)%.34f);
    }

    // The case, turned from one profile: coin edge, polished rim, enamel, lip.
    const auto bronze=mix(rgb(0x864822),p.rim,.40f),bright=mix(rgb(0xffdc8c),p.spark,.55f),edge=rgb(0x091124);
    const auto midnight=mix(edge,p.sky,.30f),noon=mix(rgb(0x165260),p.rim,.22f);
    struct Step { F32 r,spec; LLColor4 ink; };
    const Step profile[]={{64.f,0.f,edge%0.f},{63.f,.10f,edge},{62.2f,.62f,over>.5f?p.spark:bronze},{60.4f,.95f,bright},{59.4f,.35f,edge},{58.6f,.9f,bronze},
        {57.4f,.30f,bright},{56.7f,0.f,edge},{48.4f,0.f,edge},{47.9f,.9f,bright},{46.6f,.28f,bronze},{45.7f,.10f,edge},{44.6f,0.f,edge%0.f}};
    const auto& wheel=AurexaProfileDraw::unitCircle();
    const F32 ray=t*.5f;
    M::plain(); gGL.begin(LLRender::TRIANGLES);
    for (size_t k=1;k<std::size(profile);++k)
        for (S32 j=0;j<AurexaProfileDraw::circleSegments;j+=2)
        {
            const auto put=[&](size_t step,S32 i) {
                const auto& cut=profile[step];
                const F32 u=wheel[size_t(i)].mV[VX],v=wheel[size_t(i)].mV[VY];
                const F32 light=std::abs(u*std::cos(ray)+v*std::sin(ray)),h=light*light*light*light*light;
                const auto shine=mix(bronze,bright,part(.30f+.22f*v+.75f*h+.15f*over+(step<4?.14f*((i/2)%2?1.f:-1.f):0.f)));
                M::tint(step==7||step==8?mix(midnight,noon,(v*-.5f+.5f)*(step==7?.35f:.8f)):mix(cut.ink,shine,cut.spec));
                gGL.vertex2f(x+u*cut.r*s,y+v*cut.r*s); };
            put(k-1,j); put(k-1,j+2); put(k,j);
            put(k-1,j+2); put(k,j); put(k,j+2);
        }
    M::done();
    const auto ivory=rgb(0xfff3cc);
    {
        const M::Pen pen;
        for (S32 i=0;i<96;++i)
        {
            const F32 a=F_TWO_PI*i/96.f,dx=std::sin(a),dy=std::cos(a),length=i%4?2.2f:5.2f;
            if (i%8) pen.line(x+dx*55.8f*s,y+dy*55.8f*s,x+dx*(55.8f-length)*s,y+dy*(55.8f-length)*s,ivory%(i%4?.5f:.9f),(i%4?.22f:.4f)*s+.05f);
        }
        for (S32 i=0;i<12;++i)
        {
            // Twelve cut markers, the quarters larger.
            const F32 a=F_TWO_PI*i/12.f,dx=std::sin(a),dy=std::cos(a),half=(i%3?1.4f:2.7f)*s,in=(i%3?49.6f:47.6f)*s,out=(i%3?55.8f:57.2f)*s,mid=52.5f*s;
            for (const F32 w : {-1.f,1.f})
                pen.tri(x+dx*out,y+dy*out,w<0.f?ivory:bright,x+dx*mid-w*dy*half,y+dy*mid+w*dx*half,w<0.f?bright:bronze,x+dx*in,y+dy*in,w<0.f?ivory:bronze);
            pen.line(x+dx*in,y+dy*in,x+dx*out,y+dy*out,ivory%.5f,.15f);
        }
        // Glass: one soft reflection across the top of the picture.
        for (S32 i=0;i<14;++i)
        {
            const F32 a=2.45f-1.5f*F32(i)/14.f,b=a-1.5f/14.f,u=(F32(i)-6.5f)/7.f;
            pen.line(x+42.5f*s*std::cos(a),y+42.5f*s*std::sin(a),x+42.5f*s*std::cos(b),y+42.5f*s*std::sin(b),rgb(0xffffff)%(.30f*part(1.f-u*u)),1.1f*s);
        }
        // The hour: a pointer, and a stone that takes the colour of the sky.
        const F32 a=F_TWO_PI*p.hour/24.f,dx=std::sin(a),dy=std::cos(a),hx=x+dx*52.5f*s,hy=y+dy*52.5f*s,size=(4.7f+.9f*over+.5f*held)*s;
        const auto gem=mix(rgb(0xff8a2c),rgb(0x4ff0ff),p.night);
        pen.halo(hx,hy,size*3.4f,gem%(.85f+.15f*over));
        pen.tri(x+dx*41.f*s,y+dy*41.f*s,bright,hx-dy*3.2f*s,hy+dx*3.2f*s,bright,hx+dy*3.2f*s,hy-dx*3.2f*s,bronze);
        pen.disc(hx,hy,size+1.3f*s,ivory,bronze);
        pen.disc(hx,hy,size,edge);
        pen.disc(hx,hy,size-.9f*s,ivory,gem);
        pen.glint(hx-1.f*s,hy+1.f*s,(2.6f+.7f*std::sin(t*2.6f))*s,LLColor4::white);
        if (struck<.75f)
        {
            // Let go, a ring crosses the water and another leaves the case.
            const F32 q=struck/.75f,out=M::land(q),fade=(1.f-q)*(1.f-q)*part(force);
            pen.ring(x,y,inner*(.12f+.86f*out),inner*(.12f+.86f*out),ivory%fade,(2.6f-2.f*q)*s);
            pen.ring(x,y,(64.f+30.f*out)*s,(64.f+30.f*out)*s,mix(p.gold,ivory,.6f)%fade,(3.f-2.4f*q)*s);
            pen.halo(hx,hy,size*(5.f+3.f*out),gem%fade);
        }
        // A flourish under the time.
        for (const F32 w : {-1.f,1.f}) pen.line(x+w*4.f*s,y-38.6f*s,x+w*17.f*s,y-38.6f*s,p.gold,p.gold%0.f,.35f*s);
        pen.stone(x,y-38.6f*s,2.6f*s,p.spark,p.gold,p.gold%0.f);
    }
    M::sparks(x,y,64.f*s,46.f*s,struck,force,24);
    const S32 minute=llclamp(S32(std::floor(p.hour*60.f+.0005f)),0,1439);
    const std::string value=llformat("%02d:%02d",minute/60,minute%60);
    const auto* face=LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD));
    if (!face) face=LLFontGL::getFontSansSerifBold();
    face=LLFontGL::scaledWindowFont(face,18.f*s/llmax(1,face->getLineHeight()));
    const F32 baseline=F32(ll_round(y-28.f*s));
    face->renderUTF8(value,0,x+1.f,baseline-1.f,dark(.55f),LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,S32_MAX,nullptr,true);
    face->renderUTF8(value,0,x,baseline,rgb(0xfff7df),LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,S32_MAX,nullptr,true);
}
}
