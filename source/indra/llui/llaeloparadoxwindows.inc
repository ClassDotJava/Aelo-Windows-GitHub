// SPDX-License-Identifier: LGPL-2.1-only
// Paradox's windows. A window is a slit torn into the picture, with thin film
// curling round it and mother of pearl inside, drawn by the scene itself (see
// llaeloparadoxshare.h). What lies on it is clear: white glass, a rim that goes
// through all the colours of a soap bubble, dark ink. A slider is a strand of
// that film whose holes have opened as far as the pearl has come. Without the
// scene (the HUD is hidden, or the machine cannot draw it) the same shapes lie
// on plain pearl.
namespace SignatureFinish
{
namespace Rupture
{
namespace Lent=AeloParadoxShare;
inline const LLColor4 ink=rgb(0x1F1747),soft=rgb(0x5B4F8C),iris=rgb(0x8F79E6),violet=rgb(0x5B43CF),rose=rgb(0xA2358F),cast=rgb(0x2B1E61),clear_=rgb(0xFDFBFF);

inline F32 clock(bool live)
{
    return live && Isoline::phase(true)!=0.f?(Lent::on()?Lent::time:Isoline::phase(true)*6.f/F_TWO_PI):0.f;
}
// The colours of thin film, from one end to the other.
inline LLColor4 film(F32 u)
{
    static const std::array<LLColor4,5> tones{rgb(0xD8CCFF),rgb(0xFFD2EA),rgb(0xFFF0D8),rgb(0xCCF6EE),rgb(0xC9DCFF)};
    static constexpr F32 at[]={0.f,.34f,.62f,.82f,1.f};
    u=unit(u);
    S32 i=0;
    while(i<3 && u>at[i+1])++i;
    return mix(tones[i],tones[i+1],unit((u-at[i])/(at[i+1]-at[i])));
}
// The same, there and back, stronger: for edges.
inline LLColor4 bubble(F32 u)
{
    static const std::array<LLColor4,5> tones{rgb(0x9A83F2),rgb(0xF08CC4),rgb(0xF4BE7E),rgb(0x72D6C6),rgb(0x82A4F6)};
    u=(u-std::floor(u))*5.f;
    const S32 i=llmin(4,S32(u));
    return mix(tones[i],tones[(i+1)%5],u-i);
}
struct Box { F32 l,b,e,t,r; };
inline Box box(const LLRect& r,F32 radius,F32 inset=0.f)
{
    const Box b{r.mLeft+inset,r.mBottom+inset,r.mRight-inset,r.mTop-inset,0.f};
    return {b.l,b.b,b.e,b.t,llmax(0.f,llmin(radius,.5f*llmin(b.e-b.l,b.t-b.b)))};
}
// A clear plate with round corners. tone(u,v): from the left, from below.
template<class Tone> void pane(const Box& s,const Tone& tone)
{
    constexpr S32 arc=5,wide=10,count=2*arc+wide;
    if(s.e<=s.l || s.t<=s.b)return;
    std::array<std::array<F32,2>,count+1> at; // where a column is, and how far its ends are drawn in
    for(S32 i=0;i<=count;++i)
    {
        const S32 k=i<=arc?i:i>=count-arc?count-i:-1;
        if(k<0){at[i]={s.l+s.r+(s.e-s.l-2.f*s.r)*F32(i-arc)/wide,0.f};continue;}
        const F32 a=F_PI_BY_TWO*k/arc,x=s.r*(1.f-std::cos(a)),y=s.r*(1.f-std::sin(a));
        at[i]={i<=arc?s.l+x:s.e-x,y};
    }
    static constexpr F32 rows[]={0.f,.58f,1.f};
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<count;++i)for(S32 j=0;j<2;++j)
    {
        const auto spot=[&](S32 m,S32 n)
        {
            const F32 low=s.b+at[m][1],high=s.t-at[m][1];
            put(at[m][0],low+(high-low)*rows[n],tone((at[m][0]-s.l)/(s.e-s.l),rows[n]));
        };
        spot(i,j);spot(i+1,j);spot(i+1,j+1);
        spot(i,j);spot(i+1,j+1);spot(i,j+1);
    }
    gGL.end();
}
// The line round it. tone(u): once round, from the upper left.
template<class Tone> void rim(const Box& s,F32 half,const Tone& tone)
{
    constexpr S32 arc=6,edge=4,count=4*(arc+edge);
    if(s.e<=s.l || s.t<=s.b)return;
    std::array<std::array<F32,2>,count> at;
    const F32 cx[]={s.e-s.r,s.e-s.r,s.l+s.r,s.l+s.r},cy[]={s.t-s.r,s.b+s.r,s.b+s.r,s.t-s.r};
    S32 n=0;
    for(S32 c=0;c<4;++c)
    {
        for(S32 i=0;i<arc;++i)
        {
            const F32 a=F_PI_BY_TWO*(1.f-c-F32(i)/(arc-1));
            at[n++]={cx[c]+s.r*std::cos(a),cy[c]+s.r*std::sin(a)};
        }
        const F32 a=-F_PI_BY_TWO*c,x=cx[c]+s.r*std::cos(a),y=cy[c]+s.r*std::sin(a),q=cx[(c+1)%4]+s.r*std::cos(a),w=cy[(c+1)%4]+s.r*std::sin(a);
        for(S32 i=1;i<=edge;++i)at[n++]={x+(q-x)*i/(edge+1),y+(w-y)*i/(edge+1)};
    }
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<n;++i)
    {
        const auto &a=at[i],&b=at[(i+1)%n];
        Hollow::crack(a[0],a[1],b[0],b[1],half,half,tone(F32(i)/n),tone(F32(i+1)/n));
    }
    gGL.end();
}
inline void shadow(const LLRect& r,F32 reach,F32 drop,F32 strength)
{
    Hollow::veil(r.mLeft+.35f*reach,r.mBottom-drop+.35f*reach,r.mRight-.35f*reach,r.mTop-drop-.35f*reach,reach,cast%strength);
}
// A living tool, drawn this frame by the scene. False until it exists.
inline bool living(S32 which,F32 x,F32 y,F32 wide,F32 alpha,F32 turn=0.f)
{
    if(which<0 || which>=Lent::Living || !Lent::on() || !Lent::living || !Lent::alive[which])return false;
    const auto& c=Lent::cells[which];
    const F32 h=.5f*wide,co=h*std::cos(turn),si=h*std::sin(turn);
    auto* unit_=gGL.getTexUnit(0);
    unit_->bindManual(LLTexUnit::TT_TEXTURE,Lent::living);
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    gGL.color4f(alpha,alpha,alpha,alpha);
    gGL.begin(LLRender::TRIANGLES);
    const auto at=[&](F32 a,F32 b,F32 u,F32 v){gGL.texCoord2f(u,v);gGL.vertex2f(x+a*co-b*si,y+a*si+b*co);};
    at(-1.f,-1.f,c.left,c.bottom);at(1.f,-1.f,c.right,c.bottom);at(1.f,1.f,c.right,c.top);
    at(-1.f,-1.f,c.left,c.bottom);at(1.f,1.f,c.right,c.top);at(-1.f,1.f,c.left,c.top);
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    unit_->unbind(LLTexUnit::TT_TEXTURE);
    return true;
}

// ---------------------------------------------------------------- Surfaces
// Where windows were a moment ago. The slit stretches from there to where they are.
struct Trail { S32 w=0,h=0; F32 x=0.f,y=0.f; F64 at=-1.; };
inline std::array<Trail,12> trails;
inline Trail& follow(S32 w,S32 h,F32 x,F32 y)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    Trail *best=nullptr,*old=&trails.front();
    F32 least=420.f;
    for(auto& t:trails)
    {
        if(t.at<old->at)old=&t;
        const F32 d=std::hypot(t.x-x,t.y-y);
        if(t.w==w && t.h==h && now-t.at<.3 && d<least){least=d;best=&t;}
    }
    if(!best){*old={w,h,x,y,now};return *old;}
    const F32 k=1.f-std::exp(-F32(now-best->at)/.085f);
    best->x+=(x-best->x)*k;best->y+=(y-best->y)*k;best->at=now;
    if(std::hypot(best->x-x,best->y-y)<.4f){best->x=x;best->y=y;}
    return *best;
}
// The opening itself. False: the scene cannot draw it now.
inline bool slit(const LLRect& r,F32 torn,F32 alpha,F32 strands,bool drags)
{
    if(!Lent::on())return false;
    const auto origin=gGL.getUITranslation();
    const auto& seen=AeloAppearance::windowTransform;
    Lent::Slit o;
    o.left=seen.x(origin.mV[VX]+r.mLeft);o.bottom=seen.y(origin.mV[VY]+r.mBottom);
    o.width=seen.scale*r.getWidth();o.height=seen.yScale()*r.getHeight();
    o.torn=torn;o.alpha=alpha;o.seed=Lent::numberOf(ll_round(o.width),ll_round(o.height));o.strands=strands;
    if(AeloAppearance::tokens.increaseContrast)o.world=0.f;
    if(drags && !Lent::calm && !AeloUIBlend::capturing)
    {
        const auto& was=follow(r.getWidth(),r.getHeight(),o.left,o.bottom);
        o.lagX=was.x-o.left;o.lagY=was.y-o.bottom;
        const F32 l=std::hypot(o.lagX,o.lagY);
        if(l>190.f){o.lagX*=190.f/l;o.lagY*=190.f/l;}
    }
    return Lent::slit(o);
}
inline void pearl(const LLRect& r,F32 radius,F32 alpha,F32 t)
{
    const Box s=box(r,radius,.5f);
    Isoline::plain();
    pane(s,[&](F32 u,F32 v){return mix(mix(rgb(0xF6F2FF),film(.6f*u+.4f*(1.f-v)),.30f),clear_,.35f+.45f*v)%alpha;});
    rim(s,1.5f,[&](F32 u){return mix(bubble(1.6f*u+.03f*t),clear_,.12f)%(.95f*alpha);});
    rim(box(r,radius-1.6f,2.4f),.3f,[&](F32){return LLColor4::white%(.9f*alpha);});
}
inline void window(const Paper& p,const LLRect& r,F32 alpha,bool animate)
{
    const bool large=r.getWidth()>=150 && r.getHeight()>=90;
    // Its picture is being taken to open or close with; the opening itself is drawn live.
    if(Lent::bare){Lent::bare=false;return;}
    Isoline::plain();
    if(!AeloUIBlend::capturing)shadow(r,large?34.f:14.f,large?9.f:4.f,.26f*alpha);
    if(large && slit(r,26.f,alpha,AeloUIBlend::capturing?0.f:1.f,true)){gGL.color4f(1.f,1.f,1.f,1.f);return;}
    pearl(r,large?18.f:11.f,alpha,clock(animate && moves(p)));
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// Menus, tips and notices: a small clear plate.
inline void card(const Paper&,const LLRect& r,F32 alpha,F32 heat)
{
    const F32 radius=llmin(12.f,.32f*llmin(r.getWidth(),r.getHeight()));
    const Box s=box(r,radius,.5f);
    Isoline::plain();
    shadow(r,11.f,3.f,.30f*alpha);
    pane(s,[&](F32 u,F32 v){return mix(clear_,film(.7f*u+.3f*(1.f-v)),.16f+.12f*heat)%(.98f*alpha);});
    rim(s,.65f+.35f*heat,[&](F32 u){return mix(mix(bubble(1.4f*u),iris,.45f),rose,heat)%alpha;});
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// Under a title a single thread of film. Light runs along it.
inline void header(const Paper& p,const LLRect& r,S32 band,F32 alpha)
{
    const F32 l=F32(r.mLeft)+14.f,e=F32(r.mRight)-14.f,y=F32(r.mTop-band);
    if(e-l<40.f)return;
    const F32 t=clock(moves(p)),run=t!=0.f?std::fmod(t*.14f,1.5f)-.25f:-1.f;
    constexpr S32 count=28;
    Isoline::plain();
    gGL.begin(LLRender::TRIANGLES);
    const auto tone=[&](F32 k)
    {
        const F32 lit=llmax(0.f,1.f-std::abs(k-run)*6.f);
        return mix(bubble(1.2f*k-.03f*t),violet,.18f+.3f*lit)%((.42f+.5f*lit)*unit(7.f*llmin(k,1.f-k))*alpha);
    };
    for(S32 i=0;i<count;++i)
    {
        const F32 a=F32(i)/count,b=F32(i+1)/count;
        Hollow::crack(l+(e-l)*a,y,l+(e-l)*b,y,.45f,.45f,tone(a),tone(b));
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// Beside the title: two strands of film that cross where a small clock hangs.
// It spins when its window comes forward, and trembles while time stands still.
inline void title(const Scene& s)
{
    if(s.width()<46.f)return;
    const F32 born=s.live?ease(s.open/.7f):1.f,wake=s.live?1.f-ease(unit(s.rouse/1.3f)):0.f;
    const F32 r=llmin(1.02f*s.half,.22f*s.width())*(.4f+.6f*born),x=Night::centre(s,llmin(.42f*s.width(),62.f)),y=s.mid;
    Isoline::plain();
    gGL.begin(LLRender::TRIANGLES);
    for(const F32 side:{-1.f,1.f})
    {
        const F32 reach=llmin(side<0.f?x-s.l:s.e-x,104.f)*born;
        if(reach<1.6f*r)continue;
        for(S32 strand=0;strand<2;++strand)
        {
            F32 ax=0.f,ay=0.f;
            for(S32 i=0;i<=16;++i)
            {
                const F32 k=i/16.f,bx=x+side*(1.05f*r+(reach-1.05f*r)*k),by=y+std::sin(5.4f*k+strand*F_PI+(s.live?F_TWO_PI*s.time/5.f*side:0.f))*.55f*s.half*(.25f+k)*(1.f-.55f*k);
                if(i)
                {
                    const auto c=mix(bubble(.16f*strand+.8f*k),iris,.25f);
                    const F32 a=s.alpha*(1.f-k)*(.85f+.15f*wake);
                    Hollow::crack(ax,ay,bx,by,1.5f*(1.06f-k),1.5f*(1.f-k),c%(a+.05f*s.alpha),c%a);
                }
                ax=bx;ay=by;
            }
        }
    }
    gGL.end();
    disc(x,y-.8f,1.34f*r,1.34f*r,cast%(.30f*s.alpha),cast%0.f);
    disc(x,y,1.05f*r,violet%s.alpha);
    disc(x,y,.90f*r,.90f*r,clear_%s.alpha,film(.34f+.3f*wake)%s.alpha);
    const F32 minutes=(s.live?(Lent::stopped?.8f+.03f*std::sin(40.f*s.time):F_TWO_PI*s.time/6.f):.8f)+7.f*wake*wake,hours=minutes/12.f-1.1f;
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<4;++i)
    {
        const F32 a=i*F_PI_BY_TWO,c=std::cos(a),n=std::sin(a);
        Hollow::crack(x+c*.66f*r,y+n*.66f*r,x+c*.80f*r,y+n*.80f*r,.3f,.3f,iris%s.alpha,iris%s.alpha);
    }
    Hollow::crack(x,y,x+std::sin(hours)*.42f*r,y+std::cos(hours)*.42f*r,.75f,.4f,ink%s.alpha,ink%s.alpha);
    Hollow::crack(x,y,x+std::sin(minutes)*.72f*r,y+std::cos(minutes)*.72f*r,.6f,.2f,rose%s.alpha,rose%s.alpha);
    gGL.end();
}

// ---------------------------------------------------------------- Controls
inline F32 corner(const LLRect& r) { return llmin(11.f,.42f*llmin(r.getWidth(),r.getHeight())); }
// Lit from inside in all colours: what is chosen, and what you reach for.
inline void lit(const Box& s,F32 alpha,F32 line)
{
    pane(s,[&](F32 u,F32 v){return mix(film(.75f*u+.25f*(1.f-v)),LLColor4::white,v>.9f?.82f:v>.5f?.10f:.22f)%alpha;});
    rim(s,line,[&](F32){return iris%alpha;});
}
inline void key(const Paper& p,const LLRect& r,bool solid,bool focus,F32 down,F32 lit_,F32 opacity)
{
    if(r.isEmpty() || opacity<=0.f)return;
    const bool contrast=AeloAppearance::tokens.increaseContrast;
    const Box s=box(r,corner(r),.6f);
    Isoline::plain();
    if(solid)
    {
        if(lit_>.02f)shadow(r,8.f,1.f,.30f*lit_*opacity);
        const auto a=mix(violet,rgb(0x6D54E6),lit_),b=mix(rgb(0x8D2F93),rgb(0xB23A9D),lit_);
        pane(s,[&](F32 u,F32 v){return mix(mix(a,b,.7f*u+.3f*(1.f-v)),cast,.30f*down)%opacity;});
        rim(s,focus?1.f:.5f,[&](F32){return LLColor4::white%((focus?1.f:.82f)*opacity);});
    }
    else
    {
        pane(s,[&](F32 u,F32 v){return mix(mix(LLColor4::white,mix(rgb(0xEFE9FF),film(u),.35f*lit_),1.f-v),iris,.24f*down)%((contrast?1.f:.96f)*opacity);});
        rim(s,focus?1.f:.5f+.25f*lit_,[&](F32){return mix(contrast?violet:rgb(0xA99BDC),rgb(0x7A5CF0),llmax(lit_,focus?1.f:0.f))%opacity;});
    }
    const F32 w=F32(r.getWidth()),h=F32(r.getHeight());
    // Reached for, the colours of a bubble run over it once.
    if(w>30.f && h>15.f && lit_>.02f && lit_<.98f && moves(p))
    {
        const F32 x=s.l+(w+36.f)*lit_-18.f,a=.42f*std::sin(F_PI*lit_)*opacity;
        gGL.begin(LLRender::TRIANGLES);
        for(S32 i=0;i<6;++i)
        {
            const F32 u=llclamp(x-18.f+6.f*i,s.l+s.r*.4f,s.e-s.r*.4f),v=llclamp(x-12.f+6.f*i,s.l+s.r*.4f,s.e-s.r*.4f);
            const auto c=bubble(.17f*i)%(a*std::sin(F_PI*i/6.f)),d=bubble(.17f*(i+1))%(a*std::sin(F_PI*(i+1)/6.f));
            put(u,s.b+1.2f,c);put(v,s.b+1.2f,d);put(v,s.t-1.2f,d);
            put(u,s.b+1.2f,c);put(v,s.t-1.2f,d);put(u,s.t-1.2f,c);
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void row(const Paper&,const LLRect& r,F32 hover,F32 chosen,F32 alpha)
{
    if(r.isEmpty() || llmax(hover,chosen)<.01f)return;
    const Box s=box(r,llmin(9.f,.32f*r.getHeight()),.6f);
    Isoline::plain();
    const F32 h=hover*(1.f-chosen);
    if(h>.01f)
    {
        pane(s,[&](F32,F32){return rgb(0x967AFF)%(.17f*h*alpha);});
        rim(s,.4f,[&](F32){return rgb(0x7E60EC)%(.75f*h*alpha);});
    }
    if(chosen>.01f)lit(s,chosen*alpha,.5f+.2f*hover);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void field(const Paper&,const LLRect& r,F32 focus,F32 alpha)
{
    if(r.isEmpty())return;
    const bool contrast=AeloAppearance::tokens.increaseContrast;
    const Box s=box(r,llmin(9.f,.36f*llmin(r.getWidth(),r.getHeight())),.6f);
    Isoline::plain();
    pane(s,[&](F32,F32){return LLColor4::white%((contrast?1.f:.80f+.16f*focus)*alpha);});
    rim(s,.5f+.3f*focus,[&](F32){return mix(contrast?violet:rgb(0xA99BDC),rgb(0x7A5CF0),focus)%alpha;});
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// A strand of film. Its holes have opened as far as the pearl has come.
inline void slider(const Paper&,const LLRect& box_,bool across,F32 from,F32 to,F32 place,F32 size,F32 hot,F32 alpha)
{
    const F32 mid=F32(across?box_.getCenterY():box_.getCenterX())+.5f,length=to-from;
    if(length<4.f)return;
    const F32 half=llmin(3.6f,.62f*size);
    const auto strand=[&](F32 a,F32 b,const LLColor4& c)
    {
        if(b<=a)return;
        const Box s=across?Box{a,mid-half,b,mid+half,half}:Box{mid-half,a,mid+half,b,half};
        pane({s.l,s.b,s.e,s.t,llmin(half,.5f*llmin(s.e-s.l,s.t-s.b))},[&](F32,F32){return c;});
    };
    Isoline::plain();
    strand(from-half,to+half,mix(rgb(0xD9D0F4),violet,.10f)%alpha);
    strand(from-half,place,rgb(0x8E78EC)%alpha);
    const S32 count=llclamp(S32(length/8.f),4,40);
    for(S32 i=0;i<count;++i)
    {
        const F32 at=from+length*(i+.5f)/count,j=F32((i*7919)%13)/13.f;
        if(at>place-size && at<place+size+1.f)continue;
        const bool on=at<place;
        static const std::array<LLColor4,3> holes{rgb(0xFFD9EE),rgb(0xD9FFF6),LLColor4(1.f,1.f,1.f,1.f)};
        const F32 r=(on?.42f+.20f*j:.24f+.14f*j)*half;
        disc(across?at:mid+(j-.5f)*1.1f,across?mid+(j-.5f)*1.1f:at,r+.35f,(on?holes[i%3]:rgb(0x7A60D6)%.45f)%((on?1.f:.45f)*alpha));
    }
    const F32 x=across?place:mid,y=across?mid:place,r=size*(1.18f+.16f*hot);
    disc(x,y-.8f,1.55f*r,1.55f*r,violet%((.36f+.22f*hot)*alpha),violet%0.f);
    disc(x,y,r+.6f,violet%alpha);
    disc(x,y,r-.7f,r-.7f,mix(film(.34f),LLColor4::white,.45f)%alpha,mix(film(.95f),iris,.22f)%alpha);
    disc(x-.30f*r,y+.34f*r,.24f*r,LLColor4::white%alpha);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
}
}
