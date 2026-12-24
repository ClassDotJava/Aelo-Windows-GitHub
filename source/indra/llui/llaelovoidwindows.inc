// SPDX-License-Identifier: LGPL-2.1-only
// Void's windows. A window is a place where the glass of your screen is broken:
// the same space goes on behind every one of them, splinters of your view stand
// round its rim, and something on the other side holds on to it with long black
// fingers. Buttons are slabs of glass, a slider is a crack with a small hole in
// it. llaelovoidshare.h says where the pictures come from; without them (the
// HUD is hidden, or the machine cannot draw it) the same shapes lie on black.
namespace SignatureFinish
{
namespace Hollow
{
namespace Lent=AeloVoidShare;
inline const LLColor4 frost=rgb(0xF6F0FF),violet=rgb(0x9A63FF),deep=rgb(0x2A1650),pitch=rgb(0x03010A);

inline F32 roll(S32 i,S32 k=0)
{
    const F32 v=std::sin(F32(i)*12.9898f+F32(k)*78.233f)*43758.547f;
    return v-std::floor(v);
}
inline F32 clock(bool live)
{
    return live && Isoline::phase(true)!=0.f?(Lent::on()?Lent::time:Isoline::phase(true)*6.f/F_TWO_PI):0.f;
}
// Every place of the interface has one place in the pictures, whichever window it is in.
struct Behind
{
    F32 ax=0.f,bx=0.f,ay=0.f,by=0.f;
    bool on=false;
    Behind()
    {
        on=Lent::on();
        if(!on)return;
        const auto origin=gGL.getUITranslation();
        const auto& seen=AeloAppearance::windowTransform;
        ax=seen.scale/Lent::width;bx=(seen.x(origin.mV[VX])-Lent::left)/Lent::width;
        ay=seen.yScale()/Lent::height;by=(seen.y(origin.mV[VY])-Lent::bottom)/Lent::height;
    }
    // px and py are how far beside itself the picture is seen, as through a splinter.
    void put(F32 x,F32 y,const LLColor4& c,F32 px=0.f,F32 py=0.f) const
    {
        gGL.color4fv(c.mV);gGL.texCoord2f(ax*(x+px)+bx,ay*(y+py)+by);gGL.vertex2f(x,y);
    }
};
// A living tool, drawn this frame by the scene. False until it exists.
inline bool living(S32 which,F32 x,F32 y,F32 wide,F32 alpha,F32 turn=0.f,const LLColor4& tint=LLColor4::white)
{
    if(which<0 || which>=Lent::Living)return false;
    Lent::asked[which]=LLFrameTimer::getElapsedSeconds();
    if(!Lent::on() || !Lent::living || !Lent::alive[which])return false;
    const auto& c=Lent::cells[which];
    const F32 h=.5f*wide,co=h*std::cos(turn),si=h*std::sin(turn);
    auto* unit=gGL.getTexUnit(0);
    unit->bindManual(LLTexUnit::TT_TEXTURE,Lent::living);
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    gGL.color4f(tint.mV[0]*alpha,tint.mV[1]*alpha,tint.mV[2]*alpha,alpha);
    gGL.begin(LLRender::TRIANGLES);
    const auto at=[&](F32 a,F32 b,F32 u,F32 v){gGL.texCoord2f(u,v);gGL.vertex2f(x+a*co-b*si,y+a*si+b*co);};
    at(-1.f,-1.f,c.left,c.bottom);at(1.f,-1.f,c.right,c.bottom);at(1.f,1.f,c.right,c.top);
    at(-1.f,-1.f,c.left,c.bottom);at(1.f,1.f,c.right,c.top);at(-1.f,1.f,c.left,c.top);
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    unit->unbind(LLTexUnit::TT_TEXTURE);
    return true;
}
// The small black hole, painted where the living one cannot be.
inline void hole(F32 x,F32 y,F32 wide,F32 alpha,F32 turn,F32 heat)
{
    if(living(Lent::Hole,x,y,wide,alpha,turn))return;
    Isoline::plain();
    const F32 r=.5f*wide;
    disc(x,y,r*1.05f,r*.62f,violet%((.40f+.3f*heat)*alpha),violet%0.f);
    disc(x,y,r*.72f,r*.26f,frost%(.9f*alpha),violet%0.f);
    disc(x,y,r*.27f,r*.27f,pitch%alpha,pitch%alpha);
}
// A line with soft sides from one place to another.
inline void crack(F32 ax,F32 ay,F32 bx,F32 by,F32 from,F32 to,const LLColor4& a,const LLColor4& b)
{
    const F32 dx=bx-ax,dy=by-ay,l=llmax(.01f,std::sqrt(dx*dx+dy*dy)),nx=-dy/l,ny=dx/l;
    const auto side=[&](F32 s)
    {
        const F32 p=s*(from+.8f),q=s*(to+.8f);
        put(ax,ay,a);put(ax+nx*p,ay+ny*p,a%0.f);put(bx+nx*q,by+ny*q,b%0.f);
        put(ax,ay,a);put(bx+nx*q,by+ny*q,b%0.f);put(bx,by,b);
    };
    side(1.f);side(-1.f);
}
// A dark that ends softly. Words are read on it.
inline void veil(F32 l,F32 b,F32 e,F32 t,F32 soft,const LLColor4& c)
{
    const F32 X[]={l-soft,l,e,e+soft},Y[]={b-soft,b,t,t+soft};
    const auto tone=[&](S32 i,S32 j){return i%3 && j%3?c:c%0.f;};
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<3;++i)for(S32 j=0;j<3;++j)
    {
        const bool turned=(i==0)!=(j==0) && (i!=1 && j!=1);
        const auto at=[&](S32 m,S32 n){put(X[m],Y[n],tone(m,n));};
        if(turned){at(i,j);at(i+1,j);at(i,j+1);at(i+1,j);at(i+1,j+1);at(i,j+1);}
        else {at(i,j);at(i+1,j);at(i+1,j+1);at(i,j);at(i+1,j+1);at(i,j+1);}
    }
    gGL.end();
}

// ---------------------------------------------------------------- The broken rim
// Where the hole ends, and how far out the splinter there still shows. Places
// are counted from the corners, so the rim keeps still while a window is pulled.
struct Tooth { F32 x,y,nx,ny,ox,oy; S32 seed; };
struct Rim
{
    std::array<Tooth,300> at;
    S32 count=0;
    Rim(const LLRect& r,F32 gap,F32 reach)
    {
        const F32 l=F32(r.mLeft),b=F32(r.mBottom),w=F32(r.getWidth()),h=F32(r.getHeight());
        const F32 step=llmax(27.f,2.f*(w+h)/200.f);
        const auto add=[&](F32 x,F32 y,F32 nx,F32 ny,S32 seed,F32 more=1.f)
        {
            if(count>=S32(at.size()))return;
            const F32 in=gap*(.22f+.78f*roll(seed,1))*more,out=in+reach*(.45f+.55f*roll(seed,2))*more,lean=(roll(seed,3)-.5f)*16.f;
            at[count++]={x+nx*in,y+ny*in,nx,ny,x+nx*out-ny*lean,y+ny*out+nx*lean,seed};
        };
        // One side after another, clockwise from the lower left.
        struct Side { F32 x,y,dx,dy,nx,ny,length; };
        const Side sides[]={{l,b,0.f,1.f,-1.f,0.f,h},{l,b+h,1.f,0.f,0.f,1.f,w},{l+w,b+h,0.f,-1.f,1.f,0.f,h},{l+w,b,-1.f,0.f,0.f,-1.f,w}};
        for(S32 k=0;k<4;++k)
        {
            const auto& s=sides[k];
            const auto& last=sides[(k+3)%4];
            add(s.x,s.y,.72f*(s.nx+last.nx),.72f*(s.ny+last.ny),900+k*7,.9f);
            const S32 half=llmax(0,S32((.5f*s.length-.35f*step)/step));
            const auto one=[&](F32 d,S32 seed){add(s.x+s.dx*d,s.y+s.dy*d,s.nx,s.ny,seed);};
            for(S32 i=1;i<=half;++i)one((i+.55f*(roll(i,k)-.5f))*step,i*4+k);
            if(s.length>1.6f*step)one(.5f*s.length,777+k);
            for(S32 i=half;i>=1;--i)one(s.length-(i+.55f*(roll(i,k+9)-.5f))*step,i*4+k+2000);
        }
    }
    const Tooth& next(S32 i) const { return at[(i+1)%count]; }
};
// Space, as far as the rim goes.
inline void open(const LLRect& r,const Rim& rim,const LLColor4& bare,F32 alpha)
{
    const Behind space;
    const F32 x=.5f*(r.mLeft+r.mRight),y=.5f*(r.mBottom+r.mTop);
    if(space.on)gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE,Lent::space);
    else Isoline::plain();
    const auto tone=(space.on?LLColor4::white:bare)%alpha;
    const auto at=[&](F32 a,F32 b){if(space.on)space.put(a,b,tone);else put(a,b,tone);};
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<rim.count;++i)
    {
        const auto &a=rim.at[i],&b=rim.next(i);
        at(x,y);at(b.x,b.y);at(a.x,a.y);
    }
    gGL.end();
    Isoline::plain();
}
// What is left of your view round the hole: every splinter shows it a little
// beside itself, its broken edge catches the light, and cracks run out of it.
inline void splinters(const Rim& rim,F32 t,F32 alpha,F32 thick)
{
    const Behind view;
    if(view.on)
    {
        gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE,Lent::picture);
        gGL.begin(LLRender::TRIANGLES);
        for(S32 i=0;i<rim.count;++i)
        {
            const auto &a=rim.at[i],&b=rim.next(i);
            const F32 px=(roll(a.seed,4)-.5f)*26.f,py=(roll(a.seed,5)-.5f)*26.f,v=.80f+.34f*roll(a.seed,6);
            const LLColor4 near_(v,.96f*v,llmin(1.f,1.10f*v),.94f*alpha),gone(v,.96f*v,v,0.f);
            const bool turned=roll(a.seed,7)>.5f;
            const auto in=[&](const Tooth& k){view.put(k.x,k.y,near_,px,py);};
            const auto out=[&](const Tooth& k){view.put(k.ox,k.oy,gone,px,py);};
            if(turned){in(a);in(b);out(b);in(a);out(b);out(a);}
            else {in(a);in(b);out(a);in(b);out(b);out(a);}
        }
        gGL.end();
        Isoline::plain();
    }
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<rim.count;++i)
    {
        const auto &a=rim.at[i],&b=rim.next(i);
        F32 nx=a.y-b.y,ny=b.x-a.x;
        const F32 l=llmax(.01f,std::sqrt(nx*nx+ny*ny));
        nx/=l;ny/=l;
        // Outside is where the splinter is. Its cut face looks into the hole.
        if(nx*a.nx+ny*a.ny>0.f){nx=-nx;ny=-ny;}
        const F32 lit=.30f+.70f*llmax(0.f,-.45f*nx-.89f*ny),deepness=thick*(.55f+.9f*roll(a.seed,8));
        const auto bright=mix(violet,frost,.35f+.65f*lit)%((.40f+.55f*lit)*alpha),low=mix(pitch,violet,.35f*lit)%(.55f*alpha);
        const F32 ax=a.x+nx*deepness,ay=a.y+ny*deepness,bx=b.x+nx*deepness,by=b.y+ny*deepness;
        put(a.x,a.y,bright);put(b.x,b.y,bright);put(bx,by,low);
        put(a.x,a.y,bright);put(bx,by,low);put(ax,ay,low);
        // Violet out of the hole lies on the first part of it.
        const F32 sx=nx*(deepness+13.f),sy=ny*(deepness+13.f);
        put(ax,ay,violet%(.20f*alpha));put(bx,by,violet%(.20f*alpha));put(b.x+sx,b.y+sy,violet%0.f);
        put(ax,ay,violet%(.20f*alpha));put(b.x+sx,b.y+sy,violet%0.f);put(a.x+sx,a.y+sy,violet%0.f);
        crack(a.x,a.y,b.x,b.y,.35f,.35f,frost%((.45f+.5f*lit)*alpha),frost%((.45f+.5f*lit)*alpha));
        // The crack that made it runs on into the glass, some with a branch.
        const F32 far_=1.f+.5f*roll(a.seed,9),ex=a.x+(a.ox-a.x)*far_,ey=a.y+(a.oy-a.y)*far_;
        crack(a.x,a.y,ex,ey,.45f,.05f,frost%(.66f*alpha),frost%0.f);
        if(roll(a.seed,10)>.62f)
        {
            const F32 mx=.5f*(a.x+ex),my=.5f*(a.y+ey),side=roll(a.seed,11)>.5f?1.f:-1.f;
            crack(mx,my,mx+.45f*(ex-a.x)-side*.6f*(ey-a.y),my+.45f*(ey-a.y)+side*.6f*(ex-a.x),.3f,.05f,frost%(.36f*alpha),frost%0.f);
        }
    }
    gGL.end();
    // Now and then one of the points catches a star.
    if(t!=0.f)for(S32 k=0;k<3;++k)
    {
        const F32 q=t*.31f+k*.37f,u=q-std::floor(q);
        const auto& a=rim.at[(S32(std::floor(q))*37+k*53)%rim.count];
        Night::glint(a.x,a.y,8.f+5.f*roll(a.seed),frost,.9f*alpha*std::pow(std::sin(F_PI*u),6.f));
    }
}

// ---------------------------------------------------------------- What holds on to it
// Four long fingers over the left rim and four over the right. They drum, and
// they let go where the pointer comes close.
inline void fingers(const LLRect& r,F32 t,F32 alpha)
{
    if(r.getWidth()<250 || r.getHeight()<230)return;
    S32 mx=0,my=0;
    LLUI::getInstance()->getMousePositionScreen(&mx,&my);
    const auto origin=gGL.getUITranslation();
    const F32 w=F32(r.getWidth()),h=F32(r.getHeight()),x=F32(mx)-origin.mV[VX]-r.mLeft,y=F32(my)-origin.mV[VY]-r.mBottom;
    constexpr S32 joints=15;
    static constexpr F32 lengths[]={45.f,60.f,57.f,40.f};
    struct Row { F32 x,y,nx,ny,wide,seen; };
    std::array<Row,joints> rows;
    gGL.begin(LLRender::TRIANGLES);
    for(S32 hand=0;hand<2;++hand)
    {
        const F32 out=hand?1.f:-1.f,at=hand?.64f:.34f,root=hand?w:0.f,middle=h*at;
        const F32 dx=x-root-out*18.f,dy=y-middle,g=ease(unit((std::sqrt(dx*dx+dy*dy)-44.f)/46.f));
        if(g<.03f)continue;
        for(S32 q=0;q<4;++q)
        {
            const F32 length=.90f*lengths[q],tap=t!=0.f?std::pow(llmax(0.f,std::sin(t*1.9f-q*.42f+at*5.f)),18.f)*9.f:0.f;
            const F32 by=middle-(q-1.5f)*19.f;
            for(S32 j=0;j<joints;++j)
            {
                const F32 s=F32(j)/(joints-1),e=44.f+(-length*g-44.f)*s,bend=s>.62f?(s-.62f)/.38f:0.f;
                const F32 px=-out*(e+bend*bend*length*.30f*g);
                Row& k=rows[j];
                k.x=r.mLeft+root+px;
                k.y=r.mBottom+by-(q-1.5f)*7.f*s+std::sin(F_PI*s)*(9.f+tap)-bend*bend*(17.f+4.f*q);
                const F32 knuckle=1.9f*std::exp(-std::pow((s-.40f)/.06f,2.f))+1.5f*std::exp(-std::pow((s-.68f)/.05f,2.f));
                k.wide=.82f*((s>.86f?5.2f-4.5f*(s-.86f)/.14f:7.4f-2.2f*s/.86f)+knuckle);
                k.seen=unit(3.f*g)*(1.f-ease(unit((-out*px-4.f)/30.f)))*alpha;
            }
            for(S32 j=0;j<joints;++j)
            {
                const Row &a=rows[llmax(0,j-1)],&b=rows[llmin(joints-1,j+1)];
                const F32 vx=b.x-a.x,vy=b.y-a.y,l=llmax(.01f,std::sqrt(vx*vx+vy*vy));
                rows[j].nx=-vy/l;rows[j].ny=vx/l;
                if(rows[j].ny<0.f){rows[j].nx=-rows[j].nx;rows[j].ny=-rows[j].ny;}
            }
            // Black, with the light of the hole along its upper side.
            static constexpr F32 across[]={-1.f,-.80f,-.1f,.62f,.90f,1.f};
            const LLColor4 tones[]={pitch%0.f,mix(pitch,violet,.22f),pitch,mix(pitch,deep,.8f),mix(violet,frost,.55f),frost%0.f};
            for(S32 j=0;j+1<joints;++j)for(S32 c=0;c<5;++c)
            {
                const auto spot=[&](const Row& k,S32 n)
                {
                    const F32 u=across[n]*k.wide;
                    put(k.x+k.nx*u,k.y+k.ny*u,tones[n]%(tones[n].mV[VALPHA]*k.seen));
                };
                spot(rows[j],c);spot(rows[j+1],c);spot(rows[j+1],c+1);
                spot(rows[j],c);spot(rows[j+1],c+1);spot(rows[j],c+1);
            }
        }
    }
    gGL.end();
}

// ---------------------------------------------------------------- Surfaces
inline F32 shade() { return AeloAppearance::tokens.increaseContrast?.95f:.76f; }
inline void window(const Paper& p,const LLRect& r,F32 alpha,bool animate)
{
    const F32 t=clock(animate && moves(p));
    const bool large=r.getWidth()>=150 && r.getHeight()>=90;
    const Rim rim(r,large?15.f:6.f,large?27.f:11.f);
    Isoline::plain();
    veil(F32(r.mLeft)-6.f,F32(r.mBottom)-10.f,F32(r.mRight)+6.f,F32(r.mTop)+3.f,large?26.f:10.f,pitch%(.46f*alpha));
    open(r,rim,p.face,alpha);
    veil(F32(r.mLeft)+3.f,F32(r.mBottom)+3.f,F32(r.mRight)-3.f,F32(r.mTop)-3.f,large?9.f:5.f,LLColor4(.012f,.004f,.030f,shade()*alpha));
    splinters(rim,t,alpha,large?4.2f:2.2f);
    if(large)fingers(r,t,alpha);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// Menus, tips and notices: a small piece knocked out of the glass.
inline void card(const Paper& p,const LLRect& r,F32 alpha,F32 heat)
{
    const Rim rim(r,3.5f,7.f);
    Isoline::plain();
    veil(F32(r.mLeft),F32(r.mBottom)-4.f,F32(r.mRight),F32(r.mTop),9.f,pitch%(.52f*alpha));
    open(r,rim,p.face,alpha);
    veil(F32(r.mLeft)+1.f,F32(r.mBottom)+1.f,F32(r.mRight)-1.f,F32(r.mTop)-1.f,3.f,LLColor4(.012f,.004f,.030f,llmax(.88f,shade())*alpha));
    gGL.begin(LLRender::TRIANGLES);
    const auto line=mix(mix(violet,frost,.55f),accent(p),heat);
    for(S32 i=0;i<rim.count;++i)
    {
        const auto &a=rim.at[i],&b=rim.next(i);
        const F32 lit=.42f+.5f*roll(a.seed,8);
        crack(a.x,a.y,b.x,b.y,.4f+.4f*heat,.4f+.4f*heat,line%(lit*alpha),line%(lit*alpha));
        if(roll(a.seed,9)>.45f)crack(a.x,a.y,a.ox,a.oy,.3f,.05f,frost%(.5f*alpha),frost%0.f);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// The crack under a title. Light runs along it.
inline void header(const Paper& p,const LLRect& r,S32 band,F32 alpha)
{
    const F32 l=F32(r.mLeft)+6.f,e=F32(r.mRight)-6.f,y=F32(r.mTop-band),top=F32(r.mTop)-4.f;
    if(e-l<40.f || top<=y)return;
    Isoline::plain();
    quad({{{l,top},{e,top},{e,y},{l,y}}},deep%0.f,deep%(.42f*alpha));
    const F32 t=clock(moves(p)),run=t!=0.f?std::fmod(t*.16f,1.4f)-.2f:-1.f;
    const S32 count=llclamp(S32((e-l)/34.f),2,60);
    gGL.begin(LLRender::TRIANGLES);
    F32 ax=l,ay=y;
    for(S32 i=1;i<=count;++i)
    {
        const F32 k=F32(i)/count,bx=l+(e-l)*k+(i<count?(roll(i,21)-.5f)*14.f:0.f),by=y+(i<count?(roll(i,22)-.5f)*4.6f:0.f);
        const F32 lit=llmax(0.f,1.f-std::abs(k-run)*7.f),ends=llmin(1.f,5.f*llmin(k,1.f-k)+.15f);
        const auto tone=mix(mix(violet,frost,.35f),frost,lit)%((.40f+.55f*lit)*ends*alpha);
        crack(ax,ay-1.6f,bx,by-1.6f,.6f,.6f,pitch%(.7f*ends*alpha),pitch%(.7f*ends*alpha));
        crack(ax,ay,bx,by,.35f+.5f*lit,.35f+.5f*lit,tone,tone);
        ax=bx;ay=by;
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// Beside the title: the crack that let it in, and a hole in the middle of it.
// It wakes when its window comes forward.
inline void title(const Scene& s)
{
    if(s.width()<46.f)return;
    const F32 born=s.live?ease(s.open/.7f):1.f,wake=s.live?1.f-ease(unit(s.rouse/1.4f)):0.f;
    const F32 size=llmin(3.3f*s.half,.5f*s.width())*(.35f+.65f*born)*(1.f+.16f*wake),x=Night::centre(s,llmin(.42f*s.width(),62.f)),y=s.mid;
    Isoline::plain();
    gGL.begin(LLRender::TRIANGLES);
    for(const F32 side:{-1.f,1.f})
    {
        const F32 reach=llmin(side<0.f?x-s.l:s.e-x,96.f)*born;
        F32 ax=x+side*.30f*size,ay=y;
        for(S32 i=1;i<=6 && reach>.4f*size;++i)
        {
            const F32 k=i/6.f,bx=x+side*(.30f*size+(reach-.30f*size)*k),by=y+(roll(i,side>0.f?31:32)-.5f)*1.15f*s.half*(1.f-.6f*k);
            // Light falls in along it.
            const F32 flow=s.live?std::pow(.5f+.5f*s.wave(3.f,F_TWO_PI*k),4.f):.3f;
            const auto a=mix(violet,frost,.4f+.6f*flow)%((.75f*(1.f-k)+.12f+.2f*wake)*s.alpha);
            crack(ax,ay,bx,by,1.f-.75f*(k-1.f/6.f),1.f-.75f*k,a,a%(a.mV[VALPHA]*.7f));
            if(i%2)crack(bx,by,bx+side*(6.f+5.f*roll(i,33)),by+(roll(i,34)>.5f?1.f:-1.f)*(3.f+.4f*s.half),.4f,.05f,a%(.6f*a.mV[VALPHA]),a%0.f);
            ax=bx;ay=by;
        }
    }
    gGL.end();
    disc(x,y,.62f*size,.62f*size,pitch%(.7f*s.alpha),pitch%0.f);
    hole(x,y,1.5f*size,s.alpha,.35f*wake,wake);
}

// ---------------------------------------------------------------- Controls
// A slab of glass with corners that were broken, not cut. The same key always has the same ones.
struct Slab { std::array<std::array<F32,2>,8> at; };
inline Slab slab(const LLRect& r,F32 rough,F32 inset=0.f)
{
    const F32 l=r.mLeft+inset,e=r.mRight-inset,b=r.mBottom+inset,t=r.mTop-inset,w=e-l,h=t-b;
    const S32 seed=r.getWidth()*7+r.getHeight()*13;
    rough=llmin(rough,.20f*llmin(w,h));
    const auto j=[&](S32 k){return rough*roll(seed,k);};
    return {{{{l+j(1),t-.6f*j(2)},{l+w*(.34f+.3f*roll(seed,3)),t+.18f*rough},{e-.5f*j(4),t-.7f*j(5)},{e,b+h*(.38f+.28f*roll(seed,6))},
        {e-j(7),b+.4f*j(8)},{l+w*(.3f+.4f*roll(seed,9)),b-.12f*rough},{l+.6f*j(10),b+.6f*j(11)},{l,b+h*(.4f+.22f*roll(seed,12))}}}};
}
inline void fill(const Slab& s,const LLColor4& top,const LLColor4& low)
{
    F32 high=s.at[0][1],deepest=high;
    for(const auto& v:s.at){high=llmax(high,v[1]);deepest=llmin(deepest,v[1]);}
    const auto tone=[&](F32 y){return mix(low,top,(y-deepest)/llmax(.01f,high-deepest));};
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=1;i<7;++i)for(S32 k:{0,i,i+1}){const auto& v=s.at[k];LLColor4 c=tone(v[1]);c.mV[VALPHA]=top.mV[VALPHA]+(low.mV[VALPHA]-top.mV[VALPHA])*(high-v[1])/llmax(.01f,high-deepest);put(v[0],v[1],c);}
    gGL.end();
}
// Its edge: bright where it looks up, violet where it looks down.
inline void edges(const Slab& s,F32 half,const LLColor4& high,const LLColor4& low)
{
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<8;++i)
    {
        const auto &a=s.at[i],&b=s.at[(i+1)%8];
        const F32 dx=b[0]-a[0],dy=b[1]-a[1],l=llmax(.01f,std::sqrt(dx*dx+dy*dy)),up=unit(.5f+.5f*(.35f*-dy/l*-1.f+.94f*dx/l));
        LLColor4 c=mix(low,high,up);
        c.mV[VALPHA]=low.mV[VALPHA]+(high.mV[VALPHA]-low.mV[VALPHA])*up;
        crack(a[0],a[1],b[0],b[1],half,half,c,c);
    }
    gGL.end();
}
inline void key(const Paper& p,const LLRect& r,bool solid,bool focus,F32 down,F32 lit,F32 opacity)
{
    if(r.isEmpty() || opacity<=0.f)return;
    const bool contrast=AeloAppearance::tokens.increaseContrast;
    const Slab s=slab(r,5.f,.5f);
    Isoline::plain();
    if(solid)
    {
        fill(s,mix(frost,violet,.10f+.10f*down)%opacity,mix(frost,violet,.40f-.22f*lit+.1f*down)%opacity);
        edges(s,.5f,LLColor4::white%opacity,violet%(.9f*opacity));
    }
    else
    {
        // You see into it: dark, with the light of the hole coming up from below.
        fill(s,mix(mix(p.raised,frost,.07f+.06f*lit),pitch,.5f*down)%((contrast?1.f:.90f)*opacity),mix(mix(p.face,deep,.75f),violet,.42f*lit)%(.94f*opacity));
        edges(s,focus?1.f:.4f+.25f*lit,mix(frost,accent(p),focus?.35f:0.f)%((contrast || focus?1.f:.55f+.45f*lit)*opacity),
              mix(violet,frost,.25f+.4f*lit)%((contrast || focus?1.f:.45f+.4f*lit)*opacity));
    }
    const F32 w=F32(r.getWidth()),h=F32(r.getHeight());
    if(w<30.f || h<15.f)return;
    // Pressed, it cracks where it was struck. Reached for, light runs over it once.
    gGL.begin(LLRender::TRIANGLES);
    const auto line=solid?deep:frost;
    if(down>.02f)
    {
        const F32 x=r.mLeft+w*.5f,y=r.mBottom+h*.5f;
        for(S32 i=0;i<7;++i)
        {
            const F32 a=F_TWO_PI*(i+.6f*roll(i,41))/7.f,reach=(.55f+.45f*roll(i,42))*down;
            const F32 ex=x+std::cos(a)*reach*w*.48f,ey=y+std::sin(a)*reach*h*.46f,mx=.5f*(x+ex)+(roll(i,43)-.5f)*6.f,my=.5f*(y+ey)+(roll(i,44)-.5f)*4.f;
            crack(x,y,mx,my,.5f,.35f,line%(.55f*down*opacity),line%(.5f*down*opacity));
            crack(mx,my,ex,ey,.35f,.05f,line%(.5f*down*opacity),line%0.f);
        }
    }
    if(lit>.02f && lit<.98f && !solid)
    {
        const F32 x=r.mLeft-10.f+(w+20.f)*lit,a=.30f*std::sin(F_PI*lit)*opacity;
        const F32 l=llclamp(x-7.f,F32(r.mLeft)+4.f,F32(r.mRight)-4.f),e=llclamp(x+7.f,F32(r.mLeft)+4.f,F32(r.mRight)-4.f);
        const F32 b=r.mBottom+2.f,t=r.mTop-2.f;
        put(l,b,frost%0.f);put(.5f*(l+e),b,frost%a);put(.5f*(l+e),t,frost%a);put(l,b,frost%0.f);put(.5f*(l+e),t,frost%a);put(l,t,frost%0.f);
        put(.5f*(l+e),b,frost%a);put(e,b,frost%0.f);put(e,t,frost%0.f);put(.5f*(l+e),b,frost%a);put(e,t,frost%0.f);put(.5f*(l+e),t,frost%a);
    }
    gGL.end();
    // One small star on the main key.
    if(solid && w>64.f && h>17.f)Night::glint(F32(r.mLeft)+10.5f,F32(r.getCenterY()),5.f+2.f*lit,deep,.9f*opacity);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void row(const Paper& p,const LLRect& r,F32 hover,F32 chosen,F32 alpha)
{
    const F32 lit=llmax(hover,chosen);
    if(r.isEmpty() || lit<.01f)return;
    const Slab s=slab(r,4.f,.5f);
    Isoline::plain();
    fill(s,mix(violet%(.17f*hover),violet%.52f,chosen)%((.17f*hover*(1.f-chosen)+.46f*chosen)*alpha),deep%((.30f*hover*(1.f-chosen)+.72f*chosen)*alpha));
    edges(s,.3f,frost%((.42f*hover*(1.f-chosen)+.85f*chosen)*alpha),violet%((.35f*hover*(1.f-chosen)+.7f*chosen)*alpha));
    // The chosen one is split where it begins.
    if(chosen>.01f)
    {
        const F32 l=F32(r.mLeft),b=F32(r.mBottom),h=F32(r.getHeight());
        gGL.begin(LLRender::TRIANGLES);
        put(l,b+.12f*h,accent(p)%(chosen*alpha));put(l+3.6f,b+.55f*h,frost%(chosen*alpha));put(l,b+.92f*h,accent(p)%(chosen*alpha));
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void field(const Paper& p,const LLRect& r,F32 focus,F32 alpha)
{
    if(r.isEmpty())return;
    const bool contrast=AeloAppearance::tokens.increaseContrast;
    const Slab s=slab(r,3.f,.5f);
    Isoline::plain();
    fill(s,pitch%(.92f*alpha),mix(pitch,deep,.45f+.3f*focus)%(.86f*alpha));
    edges(s,.3f+.4f*focus,mix(mix(violet,frost,.2f),frost,focus)%((contrast?1.f:.42f+.55f*focus)*alpha),mix(violet,frost,.35f+.5f*focus)%((contrast?1.f:.62f+.38f*focus)*alpha));
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// The line is a crack. It is lit as far as the hole has come along it.
inline void slider(const Paper& p,const LLRect& box,bool across,F32 from,F32 to,F32 place,F32 size,F32 hot,F32 alpha)
{
    const F32 mid=F32(across?box.getCenterY():box.getCenterX())+.5f,length=to-from;
    if(length<4.f)return;
    const S32 count=llclamp(S32(length/13.f),2,90);
    const auto line=[&](F32 a,F32 ka,F32 b,F32 kb,F32 half,const LLColor4& c)
    {
        if(across)crack(a,mid+ka,b,mid+kb,half,half,c,c);
        else crack(mid+ka,a,mid+kb,b,half,half,c,c);
    };
    const auto off=[&](S32 i){return i<=0 || i>=count?0.f:(roll(i,51)-.5f)*3.6f;};
    Isoline::plain();
    gGL.begin(LLRender::TRIANGLES);
    for(S32 pass=0;pass<2;++pass)for(S32 i=0;i<count;++i)
    {
        const F32 a=from+length*i/count,b=from+length*(i+1)/count;
        if(!pass)
        {
            line(a,off(i),b,off(i+1),1.7f,pitch%(.85f*alpha));
            line(a,off(i),b,off(i+1),.35f,mix(p.muted,violet,.35f)%(.75f*alpha));
        }
        else if(a<place)
        {
            const F32 k=unit((place-a)/(b-a)),e=a+(b-a)*k,oe=off(i)+(off(i+1)-off(i))*k;
            line(a,off(i),e,oe,2.6f,violet%(.45f*alpha));
            line(a,off(i),e,oe,.8f,frost%alpha);
        }
    }
    gGL.end();
    const F32 x=across?place:mid,y=across?mid:place;
    disc(x,y,1.5f*size,1.5f*size,pitch%(.9f*alpha),pitch%0.f);
    hole(x,y,size*(6.0f+1.2f*hot),alpha,.6f*hot,hot);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
}
}
