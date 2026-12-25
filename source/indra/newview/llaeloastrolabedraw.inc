// SPDX-License-Identifier: LGPL-2.1-only
// How MERIDIAN looks: enamel in the colours of the hour, turned gold, and light
// that runs along it. The rails are painted once; what moves is drawn here.

void Hud::glyph(Glyph mark,F32 x,F32 y,F32 size,const LLColor4& c)
{
    mPen.again();
    const Spot p=mPen.at(x,y);
    const S32 d=llmax(9,ll_round(size*mPen.size()));
    if(mPen.faded()*c.mV[3]>.01f)AeloRPDraw::icon(mark,centered(ll_round(p.x),ll_round(p.y),d,d),c%(c.mV[3]*mPen.faded()));
    mPen.again();
}
// The serif has one weight. A second impression beside the first makes it a bold one.
void Hud::heading(const std::string& words,F32 x,F32 y,F32 px,const LLColor4& c,LLFontGL::HAlign align,F32 room)
{
    const F32 step=px<16.f?0.f:1.f/llmax(.5f,LLUI::getScaleFactor().mV[VX]*mPen.size());
    mPen.text(words,x,y,px,c,align,true,room,Type::Serif);
    if(step>0.f)mPen.text(words,align==LLFontGL::RIGHT?x-step:x+step,y,px,c,align,true,room,Type::Serif);
}
void Hud::jewel(F32 x,F32 y,F32 r,F32 a)
{
    const F32 b=.5f+.5f*std::sin(1.9f*mT+.02f*x);
    mPen.glow(x,y,r*(2.3f+.4f*b),rgb(0xffe2a0),(.4f+.22f*b)*a);
    star(x,y,1.16f*r,bronze,a);star(x,y,r,bright,a);star(x,y,.55f*r,ivory,a);
}
// The sun, and after dusk a shadow that slides over it until the moon is left.
void Hud::sun(F32 x,F32 y,F32 r,F32 a)
{
    if(a<.01f)return;
    const F32 n=ramp(0.f,1.f,tone().night);
    Hold hold(mPen);
    mPen.fade(a);mPen.translate(x,y);
    if(n<.98f)for(S32 i=0;i<12;++i)
    {
        const F32 b=F_TWO_PI*i/12.f+.12f*mT,c=std::cos(b),s=std::sin(b),l=r*(i%2?1.54f:1.74f);
        mPen.line(c*r*1.28f,s*r*1.28f,c*l,s*l,llmax(1.f,.11f*r),rgb(0xffbf57)%(1.f-n));
    }
    const LLColor4 high=mix(rgb(0xfff6d8),rgb(0xf6fbff),n),low_=mix(rgb(0xffbf57),rgb(0xc8e2fb),n);
    const auto of=[&](F32,F32 q){return mix(high,low_,unit(.5f+.5f*q/r));};
    constexpr S32 steps=36;
    if(n<.02f){mPen.fill(steps,[&](S32 i){const F32 b=F_TWO_PI*i/steps;return Spot{r*std::cos(b),r*std::sin(b)};},0.f,0.f,of);return;}
    // What a round shadow leaves of it, from horn to horn.
    const F32 off=(2.f-1.42f*n)*r;
    const auto edge=[&](F32 u,bool inner){const F32 y0=r*std::sin(F_PI*(u-.5f)),w=std::sqrt(llmax(0.f,r*r-y0*y0));return Spot{inner?llmin(w,off-w):-w,y0};};
    mPen.rotate(.61f);
    mPen.mesh(24,1,[&](F32 u,F32 v){return edge(u,v>.5f);},[&](F32 u,F32){return of(0.f,r*std::sin(F_PI*(u-.5f)));});
    for(const bool inner:{false,true})mPen.stroke(25,[&](S32 i){return edge(i/24.f,inner);},.9f,mix(high,low_,.4f));
}
// Two lobes of light that go round an edge.
void Hud::gleam(S32 cut,F32 r,F32 thick,F32 a,F32 strong)
{
    mPen.light(true);
    for(S32 lobe=0;lobe<2;++lobe)
    {
        const F32 mid=a+lobe*F_PI,most=(lobe?.6f:1.f)*strong;
        mPen.mesh(8,2,[&](F32 u,F32 v){const F32 b=mid+(u-.5f)*.92f,q=(cut<0?r:contour(cut,b)*r)+(v-.5f)*thick;return Spot{q*std::cos(b),q*std::sin(b)};},
            [&](F32 u,F32 v){return ivory%(most*(1.f-std::abs(2.f*u-1.f))*(1.f-std::abs(2.f*v-1.f)));});
    }
    mPen.light(false);
}
void Hud::enamelled(S32 cut,F32 r)
{
    const auto& p=tone();
    const Sprite& s=*Art::FACES[cut];
    const F32 w=s.w*r/Art::UNIT,h=s.h*r/Art::UNIT;
    mPen.lay(s,4,6,[&](F32 u,F32 v){return Spot{(u-.5f)*w,(v-.5f)*h};},[](F32 u,F32 v){return Spot{u,v};},[&](F32 u,F32 v)
    {
        LLColor4 c=v<.55f?mix(mTone.top,p.raised,v/.55f):mix(p.raised,p.shade,(v-.55f)/.45f);
        c=mix(c,mTone.haze,.42f*unit(1.f-std::hypot(u-.5f,v-.95f)/.6f));
        c.mV[3]=1.f;
        return c;
    });
}
void Hud::plate(F32 x,F32 y,F32 half,F32 tall,F32 over,F32 on,F32 a)
{
    if(a<.01f)return;
    const auto& p=tone();
    const F32 h=.5f*tall,t=llmin(.28f*half,.78f*h);
    const Spot k[]={{x-half,y},{x-half+t,y-h},{x+half-t,y-h},{x+half,y},{x+half-t,y+h},{x-half+t,y+h}};
    Hold hold(mPen);
    mPen.fade(a);
    mPen.shade(x,y+4.f,half+9.f,h+11.f,rgb(0x000000),.42f);
    const LLColor4 high=mix(p.raised,p.accent,.08f*over+.12f*on),deep=mix(p.face,p.accent,.10f*over+.16f*on);
    const auto at=[&](S32 i){return k[i];};
    mPen.fill(6,at,x,y,[&](F32,F32 q){auto c=mix(high,deep,unit((q-y+h)/tall));c.mV[3]=1.f;return c;});
    mPen.stroke(6,at,1.3f,mix(p.rim,bright,.35f+.3f*over),true);
    // A glint goes along the upper edge.
    const F32 g=.5f+.5f*std::sin(.7f*mT+.03f*x),l=2.f*(half-t);
    for(S32 i=0;i<4;++i){const F32 from=llclamp(x-half+t+l*(g-.10f+.05f*i),x-half+t,x+half-t),to=llmin(x+half-t,from+.05f*l);mPen.line(from,y-h,to,y-h,1.4f,ivory%(i==1 || i==2?.95f:.45f));}
    const auto tip=mix(gilt,bright,.5f);
    const F32 r=3.4f+2.4f*llmax(over,on);
    star(x-half-1.f,y,r*1.4f,tip);star(x+half+1.f,y,r*1.4f,tip);
}
void Hud::count(S32 n,F32 x,F32 y,F32 a)
{
    if(n<1 || a<.02f)return;
    const std::string words=n>99?std::string("99+"):std::to_string(n);
    const F32 r=10.5f,wide=llmax(2.f*r,mPen.measure(words,12.5f)+11.f),b=.5f+.5f*std::sin(2.6f*mT);
    Hold hold(mPen);
    mPen.fade(a);
    mPen.glow(x,y,20.f+5.f*b,rgb(0xfb9942),.6f);
    mPen.round(x-.5f*wide,y-r,wide,2.f*r,r,rgb(0xfffaf0));
    mPen.round(x-.5f*wide+1.5f,y-r+1.5f,wide-3.f,2.f*r-3.f,r-1.5f,rgb(0xc4550f));
    mPen.text(words,x,y+.5f,12.5f,LLColor4::white,LLFontGL::HCENTER);
}

// ---------------------------------------------------------------- a medallion
// What stands on the enamel comes alive while you point at it.
void Hud::sign(S32 id,F32 r,F32 o,F32 on)
{
    const auto& p=tone();
    const auto& m=mMedal[id];
    const F32 t=mT,k=m.r/34.f,pop=llclamp(m.pop.x,.5f,1.6f),grow=1.f+.12f*o;
    F32 x=0.f,y=0.f,turn_=0.f,sx=1.f,sy=1.f;
    const Sprite* art=nullptr;
    enum Move {Hop,Swing,Bounce,Fly,Door,Look_,Spin,Wag,Beat,Ring,Search_,Fold,Still} move=Still;
    static constexpr const Sprite* signs[]={&Art::SignBag,&Art::SignCoat,&Art::SignFolk,&Art::SignMail,&Art::SignDoor,&Art::SignLens,&Art::SignMoon,&Art::SignLook,&Art::SignNote,&Art::SignAll,
        &Art::SignBag,&Art::SignFolk,&Art::SignFind,&Art::SignMap,&Art::SignMic,&Art::SignSpeak,&Art::SignNote,&Art::SignGear};
    static constexpr Move moves[]={Hop,Swing,Bounce,Fly,Door,Look_,Spin,Wag,Beat,Spin,Hop,Bounce,Search_,Fold,Beat,Beat,Beat,Spin};
    if(id<Hour){art=signs[id];move=moves[id];}
    else if(id==Bell){art=&Art::SignBell;move=Ring;}
    switch(move)
    {
        case Hop:y=-4.f*std::abs(std::sin(7.f*t))*o;turn_=.07f*std::sin(7.f*t)*o;break;
        case Swing:turn_=.16f*std::sin(4.4f*t)*o;break;
        case Bounce:y=-3.4f*std::abs(std::sin(6.f*t))*o;sx=1.f+.05f*std::sin(6.f*t)*o;break;
        case Fly:y=-4.f*o+2.4f*std::sin(6.f*t)*o;turn_=(-.12f+.05f*std::sin(6.f*t))*o;break;
        case Door:y=-8.f*std::abs(std::sin(5.4f*t))*o;sy=1.f-.10f*o*llmax(0.f,std::cos(10.8f*t));break;
        case Look_:turn_=(-.1f+.05f*std::sin(3.f*t))*o;break;
        case Spin:turn_=o*std::fmod(1.f*t,F_TWO_PI);if(o<1.f && turn_>F_PI)turn_=(turn_/llmax(o,.01f)-F_TWO_PI)*o;break;
        case Wag:turn_=.2f*std::sin(3.4f*t)*o;break;
        case Beat:sx=1.f+.10f*std::abs(std::sin(8.f*t))*o;sy=1.f+.10f*std::abs(std::sin(8.f*t+.6f))*o;break;
        case Ring:turn_=.24f*std::sin(11.f*t)*o;break;
        case Search_:x=3.f*std::cos(5.f*t)*o;y=3.f*std::sin(5.f*t)*o;break;
        case Fold:sx=1.f-.12f*std::abs(std::sin(3.f*t))*o;break;
        default:break;
    }
    if(!mMotion)x=y=turn_=0.f,sx=sy=1.f;
    Hold hold(mPen);
    mPen.translate(x*k+m.tx.x*o*3.4f*k,y*k+m.ty.x*o*3.4f*k-1.6f*o*k);
    if(turn_!=0.f)mPen.rotate(turn_);
    mPen.scale(sx*pop*grow,sy*(2.f-pop)*grow);
    if(id==Me)
    {
        mPen.again();
        const Spot q=mPen.at(0.f,0.f);
        const S32 d=ll_round(1.62f*r*mPen.size());
        AeloAvatarPortrait::draw(gAgentID,std::string(),centered(ll_round(q.x),ll_round(q.y),d,d),mPen.faded());
        mPen.again();
    }
    else if(art)
    {
        const F32 z=m.r*1.10f/llmax(art->w,art->h),w=art->w*z,h=art->h*z,dy=1.4f+2.4f*o,dx=-2.f*m.tx.x*o;
        for(const F32 f:{0.f,1.1f})mPen.img(*art,-.5f*w+dx+f*.4f,-.5f*h+dy+f,w,h,.34f,p.light || on>.6f?rgb(0x28180a):rgb(0x000000));
        mPen.img(*art,-.5f*w,-.5f*h,w,h);
        if(id==Snd+1 && setting("MuteAudio")){mPen.line(-10.f,-10.f,10.f,10.f,5.f,ivory);mPen.line(-10.f,-10.f,10.f,10.f,3.f,rgb(0xa12c1a));}
    }
    else
    {
        static constexpr Mark tops[]={Mark::Back,Mark::Fwd,Mark::Find,Mark::Heart};
        const Mark mark=id>=Top?tops[id-Top]:id==Hour+6 && mode()==Clock::Tour?Mark::Stop:hours[id-Hour].mark;
        mPen.icon(mark,0.f,mark==Mark::Rise || mark==Mark::Sink?1.5f:0.f,m.r/17.5f,on>.5f?rgb(0x3a1e0a):mix(p.ink,p.accent,o),1.9f);
    }
}
void Hud::medal(S32 id)
{
    const auto& m=mMedal[id];
    F32 al=0.f;
    const Spot at=place(m,al);
    if(al<.02f)return;
    const auto& p=tone();
    const F32 o=unit(m.over.x),on=llclamp(m.on.x,0.f,1.1f),st=mMotion?mT-m.struck:9.f,ring=st<.6f?.10f*std::exp(-6.5f*st)*std::sin(19.f*st):0.f;
    const F32 r=m.r*(1.f+.07f*o-.10f*m.down.x+ring)*(.6f+.4f*al);
    Hold hold(mPen);
    mPen.fade(al);mPen.translate(at.x,at.y);
    const auto edge=[&](F32 k){return [&m,k](S32 i){const F32 a=F_TWO_PI*i/60.f,q=contour(m.cut,a)*k;return Spot{q*std::cos(a),q*std::sin(a)};};};
    if(st<.7f)
    {
        for(const F32 late:{0.f,.09f})
        {
            const F32 k=(st-late)/(.7f-late);
            if(k<0.f)continue;
            mPen.stroke(60,edge(r*(1.05f+(late>0.f?.62f:1.05f)*land(k))),.6f+3.f*(1.f-k),(late>0.f?mTone.glow:ivory)%((1.f-k)*(1.f-k)),true);
        }
        mPen.glow(0.f,0.f,2.2f*r,rgb(0xfffae2),.9f*unit(1.f-st/.24f));
    }
    if(o+on>.02f)mPen.glow(0.f,0.f,r*(1.75f+.10f*std::sin(2.1f*mT)),mTone.glow,.42f*o+.36f*unit(on));
    // Rays, like the strokes on the rails.
    if(const F32 out=llmax(o,unit(on));out>.02f)
    {
        const LLColor4 c=(p.light?mix(p.rim,p.gold,.3f):bright)%out;
        for(S32 i=0;i<16;++i)
        {
            const F32 a=F_TWO_PI*i/16.f+(on>o?.18f*mT:F_PI*.25f*(1.f-o)),q=contour(m.cut,a)*r*1.07f,l=(i%4==0?7.f:i%2==0?4.f:2.2f)*out*m.r/30.f,x=std::cos(a),y=std::sin(a);
            mPen.line(x*q,y*q,x*(q+l),y*(q+l),i%4==0?1.6f:.9f,c);
        }
    }
    mPen.shade(0.f,.24f*r,1.42f*r,1.42f*r,rgb(0x000000),.62f);
    enamelled(m.cut,r);
    const Sprite& bezel=*Art::BEZELS[m.cut];
    if(on>.01f)
    {
        // Gold runs out from the middle, over the enamel.
        const Sprite& lit_=*Art::LITS[m.cut];
        const F32 w=lit_.w*r/Art::UNIT,h=lit_.h*r/Art::UNIT;
        if(on>=.98f)mPen.img(lit_,-.5f*w,-.5f*h,w,h);
        else
        {
            const F32 reach=1.3f*r*on;
            const auto to=[&](F32 u,F32 v){const F32 a=F_TWO_PI*u,q=llmin(contour(m.cut,a)*r*.95f,reach)*v;return Spot{q*std::cos(a),q*std::sin(a)};};
            mPen.lay(lit_,40,1,to,[&](F32 u,F32 v){const Spot q=to(u,v);return Spot{unit(.5f+q.x/w),unit(.5f+q.y/h)};},[](F32,F32){return LLColor4::white;});
            mPen.ring(0.f,0.f,llmin(.86f*r,reach),1.6f,ivory%unit(2.f-2.f*on));
        }
    }
    if(const F32 en=mT-m.entered;mMotion && en>=0.f && en<.62f)
    {
        // Light passes over it when you come.
        const F32 w=-1.6f+3.2f*ramp(0.f,1.f,en/.62f);
        mPen.mesh(28,5,[&](F32 u,F32 v){const F32 a=F_TWO_PI*u,q=contour(m.cut,a)*r*.84f*v;return Spot{q*std::cos(a),q*std::sin(a)};},
            [&](F32 u,F32 v){const F32 a=F_TWO_PI*u-.42f,q=contour(m.cut,F_TWO_PI*u)*v*std::cos(a);return LLColor4::white%((p.light?.85f:.5f)*llmax(0.f,1.f-std::abs(q-w)/.42f));});
    }
    mPen.img(bezel,-.5f*bezel.w*r/Art::UNIT,-.5f*bezel.h*r/Art::UNIT,bezel.w*r/Art::UNIT,bezel.h*r/Art::UNIT);
    gleam(m.cut,.95f*r,.16f*r,.45f*mT+.012f*m.x+2.6f*o,.85f);
    sign(id,r,o,unit(on));
    if(o>.02f)
    {
        const F32 a=2.6f*mT+.02f*m.x;
        for(S32 i=9;i>=0;--i)
        {
            const F32 b=a-.15f*i,q=contour(m.cut,b)*r,x=q*std::cos(b),y=q*std::sin(b);
            if(i)mPen.dot(x,y,1.5f*(1.f-i/12.6f),ivory,o*(1.f-i/9.f)*.8f);
            else{mPen.glow(x,y,11.f,rgb(0xfff0be),.9f*o);star(x,y,7.4f*o,ivory);}
        }
    }
    if(st<.9f)for(S32 i=0;i<14;++i)
    {
        const F32 a=2.4f*i+m.x,z=1.05f*r+land(st/.9f)*(20.f+2.f*((i*37)%17)),f=1.f-st/.9f;
        star(std::cos(a)*z,std::sin(a)*z+36.f*st*st,(i%3?3.f:5.4f)*f+.5f,mix(bright,ivory,.4f),f);
    }
}

// ---------------------------------------------------------------- what they stand on
void Hud::drawEnamel()
{
    const auto& p=tone();
    Hold hold(mPen);
    mPen.translate(0.f,hidden(false)-(1.f-land(1.6f*mShown))*130.f);
    const F32 h=Art::Enamel.h/F32(Art::Enamel.w),c=cx();
    const auto sheet=[&](S32 cols,const auto& to,F32 tall,F32 x0,F32 wide)
    {
        // Its shadow, itself, and the pattern in it.
        mPen.mesh(cols,2,[&](F32 u,F32 v){const Spot q=to(u,1.f);return Spot{q.x,q.y+18.f*v};},[](F32,F32 v){return rgb(0x000000)%(.40f*(1.f-v)*(1.f-v));});
        const LLColor4 deep=mix(p.face,mTone.haze,p.light?.18f:.26f);
        mPen.mesh(cols,2,to,[&](F32 u,F32 v){auto q=mix(p.raised,deep,unit(to(u,v).y/tall));q.mV[3]=1.f;return q;});
        mPen.lay(Art::Enamel,cols,2,to,[&](F32 u,F32 v){const Spot q=to(u,v);return Spot{unit((q.x-x0)/wide),unit((q.y+4.f)/(wide*h))};},[&](F32,F32){return LLColor4::white%(p.light?.55f:.62f);});
    };
    sheet(64,[&](F32 u,F32 v){const F32 k=2.f*u-1.f;return Spot{c+k*Span,v*drop(k)};},Deep,c-Span,2.f*Span);
    for(const bool east:{false,true})
        sheet(32,[&](F32 u,F32 v){const F32 x=216.f*u;return Spot{east?right()-x:x,v*leaf(u)};},98.f,east?right()-300.f:0.f,300.f);
    mPen.light(true);
    mPen.glow(c,.9f*Deep,1.3f*Deep,mTone.glow,.16f);
    mPen.light(false);
}
void Hud::drawGold()
{
    const F32 sh=land(1.25f*mShown),c=cx(),top=hidden(false),under=hidden(true);
    // The rails are laid from the middle outwards.
    const F32 f=unit(Span*1.04f*sh/441.f),g=unit((630.f*sh-50.f)/550.f);
    if(f>.01f)for(const F32 s:{-1.f,1.f})mPen.part(Art::Canopy,0.f,0.f,f,1.f,c,top,s*441.f*f,150.f);
    if(g>.01f)for(const F32 s:{-1.f,1.f})mPen.part(Art::Wing,0.f,0.f,g,1.f,c+50.f*s,low()-190.f+under,s*550.f*g,140.f);
    const F32 reach=390.f*sh;
    for(const bool east:{false,true})
        mPen.bend(Art::Fan,sh<1.f?16:1,sh<1.f?12:1,LLColor4::white,[&](F32 u,F32 v){return Spot{east?right()-300.f*u:300.f*u,220.f*v+top};},
            [&](F32 u,F32 v){return sh>=1.f?1.f:unit((reach-std::hypot(300.f*u,220.f*v))/24.f);});
}
void Hud::drawLights()
{
    const F32 al=unit(3.f*mShown-2.f)*unit((mOut.x-.9f)*10.f);
    if(al<.01f)return;
    const F32 c=cx(),slow=mMotion?1.f:0.f;
    // Shooting lights run along the fine rails.
    const auto comet=[&](const auto& at,F32 run,F32 tail,F32 a)
    {
        if(a<.02f)return;
        for(S32 i=14;i>0;--i){const Spot q=at(unit(run-tail*i/14.f));const F32 k=1.f-i/14.f;mPen.dot(q.x,q.y,1.4f,ivory,a*k*k*.9f);}
        const Spot q=at(run);
        mPen.glow(q.x,q.y,15.f,rgb(0xfff0be),.8f*a);star(q.x,q.y,7.4f,ivory,a);
    };
    const auto fan=[&](bool east,F32 u){const F32 a=-.12f+1.86f*u,x=.5f*Pitch+10.f+(3.f*Pitch+7.f)*std::sin(a);return Spot{east?right()-x:x,98.f+(1.32f*Pitch+7.f)*std::cos(a)};};
    if(mMotion)
    {
        for(const F32 s:{-1.f,1.f})
        {
            const F32 run=fraction(.095f*mT*slow+(s>0.f?.35f:.1f));
            comet([&](F32 u){return Spot{along(s,u),low()-bow(u)};},run,.12f,al*ramp(0.f,.12f,llmin(run,1.f-run)));
        }
        for(const bool east:{false,true})
        {
            const F32 run=fraction(.11f*mT*slow+(east?.45f:0.f));
            comet([&](F32 u){return fan(east,u);},run,.16f,al*ramp(0.f,.12f,llmin(run,1.f-run)));
        }
    }
    for(const F32 s:{-1.f,1.f})
    {
        const F32 x=along(s,1.f),y=low()-rise(1.f);
        jewel(x,y,11.f+7.f*wave(Wings,x,y),al);
        jewel(c+s*Span,8.f,9.f,al);
    }
    // A strike runs along its rail as light.
    mPen.light(true);
    const auto shine=[&](S32 lane,F32 x,F32 y,F32 r){if(const F32 k=wave(lane,x,y);k>.05f)mPen.glow(x,y,r,rgb(0xffe8aa),.5f*k);};
    if(mT-mWave[Wings].t<1.35f)for(const F32 s:{-1.f,1.f})for(S32 i=0;i<40;++i){const F32 u=i/39.f;shine(Wings,along(s,u),low()-rise(u),20.f);}
    if(mT-mWave[Lip].t<1.35f)for(S32 i=0;i<60;++i){const F32 u=i/29.5f-1.f;shine(Lip,c+u*Span,drop(u),18.f);}
    for(const bool east:{false,true})if(mT-mWave[east?East:West].t<1.35f)for(S32 i=0;i<24;++i){const Spot q=fan(east,i/23.f);shine(east?East:West,q.x,q.y,16.f);}
    mPen.light(false);
    // The lantern goes to whatever you point at.
    if(mLantA.x>.02f)
    {
        const F32 u=unit((std::abs(mLantX.x)-WingFrom)/WingSpan),x=along(mLantX.x<0.f?-1.f:1.f,u),y=low()-bow(u);
        mPen.glow(x,y,24.f,rgb(0xffe296),.8f*mLantA.x);star(x,y,10.f*mLantA.x,ivory,unit(mLantA.x));
    }
    // The sun rides the lip of the chart and lights each hour in turn.
    const F32 u=lipAt(mHour),seen=unit((.97f-std::abs(u))*14.f)*al,x=c+u*Span,y=drop(u)+5.f*(1.f-u*u);
    mPen.glow(x,y,46.f,mTone.glow,.75f*seen);
    sun(x,y,mGrab==TheLip?11.5f:9.5f,seen);
}

// ---------------------------------------------------------------- the watch
void Hud::drawWatch()
{
    const auto& p=tone();
    const F32 sh=land(1.8f*mShown),o=unit(mWatch.x),hd=mHeld.x,wake=unit(mWake.x),R=Radius,ri=R*Art::HOLE;
    if(sh<.01f || mOut.x<.02f)return;
    Hold hold(mPen);
    mPen.fade(unit(1.5f*sh));
    mPen.translate(cx(),watchY()+(1.f-mOut.x)*230.f+(1.f-sh)*60.f);
    mPen.scale(1.f+.03f*hd);
    mPen.shade(0.f,8.f,1.42f*R,1.42f*R,rgb(0x000000),.55f);
    if(const F32 k=llmax(o,wake);k>.01f)
    {
        mPen.glow(0.f,0.f,1.75f*R,mTone.glow,.5f*k);
        for(S32 i=0;i<48;++i)
        {
            const F32 a=F_TWO_PI*i/48.f+.05f*mT,l=(i%4==0?15.f:i%2?5.f:8.f)*k,x=std::sin(a),y=-std::cos(a);
            mPen.line(x*(R+3.f),y*(R+3.f),x*(R+3.f+l),y*(R+3.f+l),i%4==0?1.7f:.9f,ivory%(k*(i%2?.5f:.95f)));
        }
    }
    // Four painted hours laid over each other.
    const auto round=[&](F32 u,F32 v){const F32 a=F_TWO_PI*u;return Spot{(ri+1.f)*v*std::cos(a),(ri+1.f)*v*std::sin(a)};};
    F32 sum=0.f;
    for(S32 i=0;i<4;++i)
    {
        const F32 w=mTone.weight[i];
        if(w<.004f)continue;
        sum+=w;
        mPen.lay(*Art::DIALS[i+(mDial?4:0)],48,1,round,[](F32 u,F32 v){const F32 a=F_TWO_PI*u;return Spot{.5f+.5f*v*std::cos(a),.5f+.5f*v*std::sin(a)};},[&](F32,F32){return LLColor4::white%(w/sum);});
    }
    const F32 c=Above::course(mHour),wl=mDial?.051f*ri:-.076f*ri,lx=ri*(-.55f+c),ly=wl-ri*(.10f+.74f*std::sin(F_PI*c)),se=unit(llmin(c,1.f-c)*16.f);
    mPen.glow(lx,ly,.5f*ri,mTone.glow,.62f*se);
    if(std::hypot(lx,ly)<ri-9.f)sun(lx,ly,10.f,se);
    if(p.night>.2f)for(S32 i=0;i<16;++i)
    {
        const F32 a=.9f+((i*47)%31)/31.f*1.7f,d=ri*(.4f+.5f*((i*29)%17)/17.f);
        mPen.dot(d*std::cos(a),-d*std::sin(a),1.f,ivory,p.night*(.35f+.6f*(.5f+.5f*std::sin(1.6f*mT+2.7f*i))));
    }
    for(S32 i=0;i<15;++i)
    {
        const F32 u=i/15.f,w=std::sin(1.7f*mT+2.31f*i),m=lx*(1.f-.35f*u)+(3.f+7.f*u)*std::sin(.9f*mT+4.7f*i),h=4.f+9.f*u+3.f*w,y=wl+2.f+.5f*u*ri,a=llmax(0.f,se*(1.f-u)*(.62f+.3f*w));
        if(std::abs(m)+h>std::sqrt(llmax(0.f,ri*ri-y*y)))continue;
        mPen.wash(m-h,y,h,1.2f,ivory%0.f,ivory%a,true);mPen.wash(m,y,h,1.2f,ivory%a,ivory%0.f,true);
    }
    mPen.mid(Art::Boat,-3.f+20.f*std::sin(.18f*mT),wl+4.f+.8f*std::sin(2.1f*mT),22.f*Art::Boat.w/Art::Boat.h,22.f,.05f*std::sin(2.1f*mT+.7f));
    if(p.night<.9f && mMotion)
    {
        const F32 k=fraction(.05f*mT+.2f),a=unit(llmin(k,1.f-k)*9.f)*(1.f-p.night);
        for(S32 i=0;i<3;++i)
        {
            const F32 u=-38.f+72.f*k-8.f*i,v=-30.f-5.f*std::cos(k*F_TWO_PI)+3.f*i,b=std::sin(5.2f*mT+1.5f*i);
            const Spot q[]={{u-5.f,v-2.f*b},{u-2.f,v-1.2f},{u,v},{u+2.f,v-1.2f},{u+5.f,v-2.f*b}};
            if(std::hypot(u,v)<ri-7.f)mPen.stroke(5,[&](S32 j){return q[j];},1.f,rgb(0x12222c)%a);
        }
    }
    // The lower half goes dark, for the hour in numbers.
    const auto deep=mix(mTone.zenith,LLColor4::black,.6f);
    mPen.mesh(20,6,[&](F32 u,F32 v){const F32 y=ri*mixed(.16f,.999f,v);return Spot{(2.f*u-1.f)*std::sqrt(llmax(0.f,ri*ri-y*y)),y};},[&](F32,F32 v){return deep%(.90f*ramp(0.f,.62f,v));});
    heading(told(mHour),0.f,.52f*ri,25.f,rgb(0xfff7df),LLFontGL::HCENTER,0.f);
    if(gSavedSettings.getBOOL("Use24HourClock"))
    {
        star(0.f,.79f*ri,4.4f,bright);
        for(const F32 s:{-1.f,1.f})mPen.wash(s>0.f?5.f:-24.f,.79f*ri-.5f,19.f,1.f,bright%(s>0.f?1.f:0.f),bright%(s>0.f?0.f:1.f),true);
    }
    else mPen.text(Hours::wrap(mHour)<12.f?"AM":"PM",0.f,.80f*ri,11.f,bright,LLFontGL::HCENTER);
    // Glass.
    mPen.mesh(28,1,[&](F32 u,F32 v)
    {
        const F32 a=mixed(-F_PI,.25f,u),x=std::cos(a),y=std::sin(a),ox=.16f*ri,oy=.34f*ri,b=x*ox+y*oy,inner=llclamp(b+std::sqrt(llmax(0.f,b*b-(ox*ox+oy*oy)+1.04f*ri*ri)),0.f,ri);
        const F32 q=mixed(ri,inner,v);
        return Spot{q*x,q*y};
    },[&](F32 u,F32 v){return LLColor4::white%(.32f*(1.f-u)*(1.f-.4f*v));});
    const F32 D=R*Art::CASE,H=D*Art::Case.h/Art::Case.w;
    mPen.img(Art::Case,-.5f*D,-.5f*H,D,H);
    gleam(-1,.945f*R,12.f,.5f*mT,.85f);gleam(-1,ri+2.f,5.f,.5f*mT,.8f);
    // The hand, with a stone that burns by day and shines like ice at night.
    const F32 a=F_TWO_PI*Hours::wrap(mHour)/24.f,dx=std::sin(a),dy=-std::cos(a),hr=.83f*R,hx=dx*hr,hy=dy*hr,gs=7.6f+1.6f*o+1.4f*hd;
    const auto gem=mix(rgb(0xff8a2c),rgb(0x4ff0ff),p.night);
    mPen.glow(hx,hy,3.6f*gs,gem,.85f);
    {
        const Spot q[]={{dx*(ri-4.f),dy*(ri-4.f)},{hx-dy*5.f,hy+dx*5.f},{hx+dy*5.f,hy-dx*5.f}};
        mPen.fill(3,[&](S32 i){return q[i];},(q[0].x+q[1].x+q[2].x)/3.f,(q[0].y+q[1].y+q[2].y)/3.f,[&](F32,F32){return bright;});
    }
    mPen.dot(hx,hy,gs+2.f,ivory);mPen.dot(hx,hy,gs,rgb(0x091124));
    mPen.dot(hx,hy,gs-1.4f,mix(gem,LLColor4::black,.4f));mPen.dot(hx-.8f,hy-1.f,.72f*(gs-1.4f),gem);mPen.glow(hx-2.f,hy-3.f,.8f*gs,ivory,.9f);
    star(hx-1.6f,hy-2.f,4.4f+std::sin(2.6f*mT),LLColor4::white);
    if(const F32 st=mT-mStruck;mMotion && st>=0.f && st<.8f)
    {
        const F32 k=st/.8f,out=land(k),f=(1.f-k)*(1.f-k);
        mPen.ring(0.f,0.f,ri*(.12f+.86f*out),4.f-3.f*k,ivory%f);mPen.ring(0.f,0.f,R+46.f*out,5.f-4.f*k,ivory%f);
        for(S32 i=0;i<26;++i){const F32 b=2.4f*i,d=R+out*(30.f+3.f*((i*37)%17));star(std::cos(b)*d,std::sin(b)*d,i%3?3.4f:6.2f,bright,f);}
    }
}

// ---------------------------------------------------------------- who is near you
void Hud::drawChart()
{
    const auto& p=tone();
    const F32 sh=land(2.2f*mShown-.8f),al=sh*unit(mOut.x);
    if(al<.02f)return;
    const Spot at=chart();
    const F32 R=chartR,r=.86f*R,down_=hidden(true)+(1.f-sh)*20.f;
    {
        Hold hold(mPen);
        mPen.fade(al);mPen.translate(at.x,at.y+down_);
        mPen.shade(0.f,7.f,1.36f*R,1.36f*R,rgb(0x000000),.5f);
        enamelled(0,R);
        const auto round=[&](F32 u,F32 v){const F32 a=F_TWO_PI*u;return Spot{r*v*std::cos(a),r*v*std::sin(a)};};
        const F32 drift=.15f+.1f*std::sin(mHeading*DEG_TO_RAD);
        mPen.lay(Art::Enamel,40,1,round,[&](F32 u,F32 v){const Spot q=round(u,v);return Spot{drift+.25f+q.x/360.f,.45f+q.y/203.f};},[&](F32,F32){return LLColor4::white%(p.light?.4f:.6f);});
        // Where you look.
        const F32 a=(mHeading-90.f)*DEG_TO_RAD;
        mPen.mesh(14,3,[&](F32 u,F32 v){const F32 b=a+mixed(-.44f,.44f,u);return Spot{r*v*std::cos(b),r*v*std::sin(b)};},[&](F32,F32 v){return mTone.glow%mixed(.75f,.06f,v);});
        mPen.ring(0.f,0.f,.46f*r,1.f,p.rim%.75f);mPen.ring(0.f,0.f,.76f*r,1.f,p.rim%.75f);
        if(mMotion){const F32 w=fraction(.2f*mT);mPen.ring(0.f,0.f,r*(.1f+.88f*w),1.f,(p.light?p.rim:p.gold)%(.6f*(1.f-w)));}
        for(S32 i=0;i<72;++i)
        {
            const F32 b=F_TWO_PI*i/72.f,l=i%18==0?9.f:i%6==0?6.f:3.4f,x=std::sin(b),y=-std::cos(b);
            mPen.line(x*r,y*r,x*(r-l),y*(r-l),i%18==0?1.6f:.8f,(i%6?p.rim:p.accent)%(i%6?.7f:1.f));
        }
        const F32 w=Art::Bezel0.w*R/Art::UNIT,h=Art::Bezel0.h*R/Art::UNIT;
        mPen.img(Art::Bezel0,-.5f*w,-.5f*h,w,h);
        for(S32 i=0;i<4;++i)jewel(std::sin(i*F_PI_BY_TWO)*(R-3.f),-std::cos(i*F_PI_BY_TWO)*(R-3.f),i?6.5f:9.f,.9f);
        heading("N",0.f,-r+17.f,14.f,p.ink,LLFontGL::HCENTER,0.f);
        const F32 hx=std::cos(a)*(R-4.f),hy=std::sin(a)*(R-4.f);
        mPen.glow(hx,hy,14.f,mTone.glow,.95f);mPen.dot(hx,hy,4.4f,p.accent);mPen.dot(hx,hy,2.2f,ivory);
        // Faint lines join people who stand close together.
        for(size_t i=0;i<mStars.size();++i)
        {
            const Star* link=nullptr;
            F32 best=30.f;
            for(size_t j=0;j<i;++j)if(const F32 d=apart(mStars[i].ax,mStars[i].ay,mStars[j].ax,mStars[j].ay);d<best){best=d;link=&mStars[j];}
            if(link)mPen.line(mStars[i].ax,mStars[i].ay,link->ax,link->ay,.9f,(p.light?p.accent:p.gold)%(.5f*llmin(mStars[i].seen,link->seen)));
        }
        for(size_t i=0;i<mStars.size();++i)
        {
            const auto& s=mStars[i];
            const F32 o=unit(s.over.x),b=mMotion?std::sin(2.2f*mT+i):0.f;
            mPen.glow(s.ax,s.ay,(s.friendly?13.f:9.f)*(1.f+.12f*b+.6f*o),s.friendly?rgb(0xffdc8c):mTone.glow,((s.friendly?.7f:.4f)+.3f*o)*s.seen);
            if(s.friendly || o>.02f)mPen.ring(s.ax,s.ay,7.2f+2.f*o,1.1f,mix(p.rim,p.gold,.4f)%((s.friendly?.95f:o)*s.seen));
            star(s.ax,s.ay,(s.friendly?7.6f:6.2f)+.6f*b+2.4f*o,s.friendly?p.accent:p.ink,s.seen);
        }
        mPen.dot(0.f,0.f,7.f,mix(p.rim,p.gold,.5f));mPen.dot(0.f,0.f,5.4f,p.shade);star(0.f,0.f,6.2f+.4f*std::sin(2.f*mT),p.accent);
    }
    for(const auto& s:mStars)
    {
        const F32 o=unit(s.over.x);
        if(o<.1f)continue;
        LLAvatarName name;
        const std::string words=shortened(LLAvatarNameCache::get(s.id,&name)?name.getDisplayName():std::string("Someone"),14.f,170.f)+" · "+std::to_string(ll_round(s.away))+" m";
        const F32 half=.5f*mPen.measure(words,14.f)+22.f,x=llmin(at.x+s.ax,right()-half-8.f),y=at.y-R-26.f;
        plate(x,y,half,28.f,1.f,0.f,o*al);
        mPen.text(words,x,y+.5f,14.f,p.ink%(o*al),LLFontGL::HCENTER);
    }
}

// ---------------------------------------------------------------- the words
void Hud::drawWords()
{
    const auto& p=tone();
    const F32 al=unit(2.4f*mShown-1.2f)*unit(2.f*mOut.x-1.f);
    if(al<.02f)return;
    Hold hold(mPen);
    mPen.fade(al);mPen.translate(0.f,hidden(false));
    const F32 c=cx();
    heading(shortened(mNews.place,23.f,278.f),c,23.f,23.f,mix(p.ink,p.accent,mHover[Place].x),LLFontGL::HCENTER,270.f);
    std::string under=mParcel.empty()?std::string():shortened(mParcel,13.f,170.f);
    if(!AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("shownearby"))
    {
        if(!under.empty())under+="  ·  ";
        under+=mNews.nearby==0?std::string("Nobody near"):mNews.nearby==1?std::string("1 person near"):llformat("%d people near",mNews.nearby);
    }
    mPen.text(under,c,44.f,13.f,mix(p.ink,p.face,.12f),LLFontGL::HCENTER,true,280.f);
    // The heading, on a bowed rule.
    constexpr F32 ext=160.f,gap=ext/52.f;
    const F32 whole=std::floor(mHeading/5.f)*5.f;
    for(S32 d=-60;d<=60;d+=5)
    {
        const F32 x=(d-(mHeading-whole))*gap,a=std::abs(x);
        if(a<42.f || a>ext)continue;
        const bool major=(d+S32(whole)+360)%15==0;
        const F32 y=69.f-9.f*x*x/ext/ext,e=ramp(0.f,1.f,(ext-a)/26.f)*ramp(0.f,1.f,(a-40.f)/9.f);
        mPen.line(c+x,y,c+x,y-(major?8.f:4.4f),major?1.2f:.8f,p.accent%(e*(major?.95f:.55f)));
    }
    static constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
    const S32 deg=ll_round(mHeading)%360;
    mPen.text(llformat("%s  %03d°",winds[S32((mHeading+22.5f)/45.f)%8],deg),c,65.f,13.5f,p.accent,LLFontGL::HCENTER);
    const F32 home=mHover[Home].x,quiet_=.10f;
    heading("Meridian",99.f,28.f,20.f,mix(p.ink,p.accent,home),LLFontGL::LEFT,104.f);
    if(home>.02f)mPen.wash(99.f,40.f,78.f*unit(home),1.4f,p.accent,p.accent%0.f,true);
    mPen.text(mNews.balance,99.f,53.f,14.f,mix(mix(p.ink,p.face,quiet_),p.accent,mHover[Wallet].x),LLFontGL::LEFT,true,108.f);
    heading(mNews.clock,right()-99.f,28.f,16.f,mix(p.ink,p.accent,mHover[Now].x),LLFontGL::RIGHT,116.f);
    mPen.text(mFps>0?llformat("%d fps",mFps):std::string("…"),right()-99.f,53.f,14.f,mix(mix(p.ink,p.face,quiet_),p.accent,mHover[Frames].x),LLFontGL::RIGHT);
    // Land for sale, and a way out of restrictions, hang below the lip.
    F32 y=155.f;
    const auto tag=[&](S32 id,const std::string& words){const F32 o=unit(mHover[id].x);plate(c,y,100.f,26.f,o,0.f);mPen.text(words,c,y+.5f,13.5f,mix(p.ink,p.accent,o),LLFontGL::HCENTER,true,170.f);y+=30.f;};
    if(mSale>=0)tag(Sale,"For sale · L$ "+News::grouped(mSale));
    if(mFree)tag(Free,"Release restrictions");
    if(const F32 u=(mT-mMoneyAt)/3.f;u>=0.f && u<1.f)
    {
        heading(mMoney,208.f,59.5f-16.f*u,19.f,rgb(0x000000)%(.6f*(1.f-u*u)),LLFontGL::LEFT,0.f);
        heading(mMoney,207.f,58.f-16.f*u,19.f,(mMoney[0]=='+'?rgb(0xffe1a0):rgb(0xffb9a0))%(1.f-u*u),LLFontGL::LEFT,0.f);
    }
}
// Quiet: only the sun, on a thin golden bow.
void Hud::drawSliver()
{
    const F32 k=unit(1.f-2.f*mOut.x)*(mQuiet?1.f:0.f);
    if(k<.01f)return;
    const auto& p=tone();
    const F32 c=cx();
    const auto low_=[](F32 u){return 40.f-38.f*u*u;};
    Hold hold(mPen);
    mPen.fade(k);
    mPen.mesh(32,2,[&](F32 u,F32 v){const F32 q=2.f*u-1.f;return Spot{c+190.f*q,v*low_(q)};},[&](F32,F32 v){auto q=mix(p.raised,p.face,v);q.mV[3]=1.f;return q;});
    mPen.stroke(41,[&](S32 i){const F32 u=i/20.f-1.f;return Spot{c+190.f*u,low_(u)};},2.4f,bright);
    heading(shortened(mNews.place,18.f,230.f),c,16.f,18.f,mix(p.ink,p.accent,mHover[Sliver].x),LLFontGL::HCENTER,230.f);
    const F32 u=llclamp((Hours::wrap(mHour)-12.f)/12.5f,-.97f,.97f);
    mPen.glow(c+190.f*u,low_(u),26.f,mTone.glow,.7f);
    sun(c+190.f*u,low_(u),7.f,1.f);
}
void Hud::drawPlates()
{
    const auto& p=tone();
    for(S32 i=0;i<Nav;++i)
    {
        const auto& m=mMedal[Key+i];
        F32 a=0.f;
        const Spot q=place(m,a);
        if(a<.05f)continue;
        const F32 o=unit(m.over.x),on=unit(m.on.x);
        plate(q.x,q.y+m.r+13.f,.5f*mPen.measure(names[i],13.5f)+15.f,21.f,o,on,a);
        mPen.text(names[i],q.x,q.y+m.r+13.5f,13.5f,(on>.5f?p.accent:p.ink)%a,LLFontGL::HCENTER);
        if(i==3)count(mNews.unread,q.x+.74f*m.r,q.y-.72f*m.r,a);
    }
    {
        F32 a=0.f;
        const Spot q=place(mMedal[Bell],a);
        count(mNotices,q.x-24.f,q.y+20.f,a);
    }
    // The small ones say their name when you point at them.
    for(S32 i=Nav;i<Medals;++i)
    {
        const auto& m=mMedal[i];
        if(m.over.x<.3f)continue;
        F32 a=0.f;
        const Spot q=place(m,a);
        static constexpr const char* small[]={"Inventory","People","Search","World map","Hold to talk","Mute all sound","Music and sounds","Settings"};
        static constexpr const char* tops[]={"Back","Forward","Search everything","Favorite this place","Your profile","Notifications"};
        std::string words=i<Hour?std::string(small[i-Nav]):i<Top?std::string(hours[i-Hour].name)+" · "+hours[i-Hour].tip:std::string(tops[i-Top]);
        if(i==Top || i==Top+1)
        {
            // Say where that is.
            auto* history=LLTeleportHistory::getInstance();
            const S32 to=history->getCurrentItemIndex()+(i==Top?-1:1);
            if(to>=0 && to<S32(history->getItems().size()) && !AurexaRLV::blocked("showloc"))words+=" · "+shortened(history->getItems()[to].getTitle(),14.f,190.f);
        }
        else if(i==Top+3 && mHeart)words="Remove from your favorites";
        const F32 half=.5f*mPen.measure(words,14.f)+20.f,x=llclamp(q.x,half+10.f,right()-half-10.f),y=q.y+m.r+(i>=Hour && i<Top?27.f:24.f),e=unit(1.6f*m.over.x-.5f)*a;
        plate(x,y,half,27.f,1.f,0.f,e);
        mPen.text(words,x,y+.5f,14.f,p.ink%e,LLFontGL::HCENTER);
    }
}
// The name of a new place is let down from behind the chart.
void Hud::drawLetDown()
{
    const F32 u=mT-mSignAt;
    if(u<0.f || u>4.6f || mSignName.empty() || mOut.x<.9f)return;
    const auto& p=tone();
    const F32 half=llmax(170.f,.5f*SignaturePiece::measure(mSignName,31.f,Type::Serif)+54.f);
    const F32 y=mMotion?68.f+58.f*(land(u/.7f)-ramp(3.9f,4.6f,u))+(u<1.4f?std::sin(9.f*u)*6.f*std::exp(-3.f*u):0.f):126.f;
    Hold hold(mPen);
    if(!mMotion)mPen.fade(ramp(0.f,.3f,u)*(1.f-ramp(4.2f,4.6f,u)));
    mPen.translate(cx(),y);
    if(mMotion)mPen.rotate(.012f*std::sin(5.f*u)*std::exp(-.8f*u));
    for(const F32 k:{-1.f,1.f})mPen.line(.6f*k*half,-90.f,.6f*k*half,10.f,2.f,gilt);
    const F32 tall=mSignRoom.empty()?48.f:62.f;
    plate(0.f,38.f,half,tall,1.f,0.f);
    heading(mSignName,0.f,mSignRoom.empty()?38.f:30.f,31.f,p.ink,LLFontGL::HCENTER,2.f*half-60.f);
    mPen.text(shortened(mSignRoom,13.5f,2.f*half-70.f),0.f,54.f,13.5f,p.accent,LLFontGL::HCENTER);
}
// Your voice goes out from you in rings.
void Hud::drawVoice()
{
    if(mTalk.x<.02f || !mMotion)return;
    const auto& s=AeloTrio::seen();
    const bool here=AeloTrio::active(AeloTrio::MERIDIAN) && s.here;
    const F32 x=here?s.x:cx(),y=here?s.y-.8f*s.tall:.52f*low();
    for(S32 i=0;i<4;++i)
    {
        const F32 u=fraction(.5f*mT+.25f*i),r=46.f+210.f*u;
        const LLColor4 c=(tone().night>.5f?mTone.glow:bright)%(mTalk.x*(1.f-u));
        mPen.ring(x,y,r,2.4f*(1.f-u)+.6f,c);
        for(S32 j=0;j<24;++j){const F32 a=F_TWO_PI*j/24.f+u,l=j%6?4.f:10.f;mPen.line(x+std::cos(a)*r,y+std::sin(a)*r,x+std::cos(a)*(r+l),y+std::sin(a)*(r+l),1.4f,c);}
    }
}
void Hud::drawMeteors()
{
    for(const auto& m:mMeteors)
    {
        F32 a=1.f;
        const Spot to=m.to==Wallet?Spot{150.f,56.f}:place(mMedal[m.to],a);
        const auto at=[&](F32 k){k=unit(k);const F32 e=k*k*(1.6f-.6f*k);return Spot{mixed(m.x,to.x,e)+60.f*std::sin(k*F_PI),mixed(m.y,to.y,k*k)};};
        const F32 u=(mT-m.t)/m.lasts;
        for(S32 j=26;j>0;--j){const Spot q=at(u-.011f*j);const F32 z=1.f-j/26.f;mPen.dot(q.x,q.y,.6f+3.f*z,mix(rgb(0xffaa50),ivory,z),z*z);}
        const Spot q=at(u);
        mPen.glow(q.x,q.y,42.f,rgb(0xffe8aa),.95f);star(q.x,q.y,15.f,ivory);
    }
}
void Hud::drawNote()
{
    if(mNow>=mUntil || mNote.empty())return;
    const F32 seen=mMotion?ramp(0.f,.2f,F32(mNow-mNoteAt))*ramp(0.f,.35f,F32(mUntil-mNow)):1.f,half=.5f*mPen.measure(mNote,15.5f)+38.f,y=mQuiet?78.f:low()-226.f;
    plate(cx(),y+6.f*(1.f-seen),half,36.f,.5f,0.f,seen);
    mPen.text(mNote,cx(),y+.5f+6.f*(1.f-seen),15.5f,tone().ink%seen,LLFontGL::HCENTER);
}

// ---------------------------------------------------------------- enamel in a golden frame, with the hour in its lid
void Hud::frame(F32 x,F32 y,F32 w,F32 h,const std::string& title)
{
    const auto& p=tone();
    mPen.shade(x+.5f*w,y+.5f*h+10.f,.66f*w,.62f*h,rgb(0x000000),.6f);
    mPen.round(x,y,w,h,7.f,p.raised,p.face);
    const F32 across=1.9f*w,tall=across*Art::Enamel.h/Art::Enamel.w;
    mPen.part(Art::Enamel,.05f,0.f,w/across,llmin(1.f,(h-96.f)/tall),x,y+94.f,w,llmin(h-96.f,tall),p.light?.36f:.42f);
    F32 sum=0.f;
    for(S32 i=0;i<4;++i)
    {
        const F32 k=mTone.weight[i];
        if(k<.004f)continue;
        sum+=k;
        const Sprite& s=*Art::LIDS[i+(mDial?4:0)];
        const F32 part=llmin(1.f,90.f/(w-10.f)*s.w/s.h);
        mPen.part(s,0.f,llmax(0.f,.8f-.8f*part),1.f,part,x+5.f,y+5.f,w-10.f,90.f,k/sum);
    }
    const F32 c=Above::course(mHour),lx=x+24.f+(w-48.f)*c,ly=y+72.f-48.f*std::sin(F_PI*c);
    mPen.glow(lx,ly,46.f,mTone.glow,.6f);sun(lx,ly,9.f,1.f);
    mPen.wash(x+5.f,y+40.f,w-10.f,55.f,night_%0.f,night_%.62f);
    const auto edge=[&](F32 in,F32 r){return [=](S32 i){const S32 k=i/5;const F32 a=F_PI_BY_TWO*(k+(i%5)/4.f)-F_PI,ax=k==0 || k==3?x+in+r:x+w-in-r,ay=k<2?y+in+r:y+h-in-r;return Spot{ax+r*std::cos(a),ay+r*std::sin(a)};};};
    mPen.stroke(20,edge(0.f,7.f),5.f,bronze,true);mPen.stroke(20,edge(0.f,7.f),2.6f,gilt,true);
    mPen.stroke(20,edge(5.f,4.f),1.f,(p.light?p.rim:gilt)%.75f,true);
    // Light goes round the frame.
    {
        const F32 round=2.f*(w+h),at=fraction(.07f*mT)*round;
        const auto spot=[&](F32 d){d=std::fmod(d+round,round);return d<w?Spot{x+d,y}:d<w+h?Spot{x+w,y+d-w}:d<2.f*w+h?Spot{x+2.f*w+h-d,y+h}:Spot{x,y+round-d};};
        mPen.light(true);
        for(S32 i=0;i<12;++i){const Spot a=spot(at+7.f*i),b=spot(at+7.f*i+7.f);if(a.x==b.x || a.y==b.y)mPen.line(a.x,a.y,b.x,b.y,2.4f,ivory%std::sin(F_PI*(i+.5f)/12.f));}
        mPen.light(false);
    }
    mPen.box(x+5.f,y+95.f,w-10.f,1.6f,gilt);
    for(const F32 s:{1.f,-1.f})
    {
        const F32 bx=s>0.f?x+5.f:x+w-5.f,by=y+h-5.f;
        for(const F32 k:{14.f,19.f})mPen.stroke(9,[&](S32 i){const F32 a=-F_PI_BY_TWO*i/8.f;return Spot{bx+s*k*std::cos(a),by+k*std::sin(a)};},1.f,(p.light?p.rim:gilt)%.9f);
        star(bx+8.f*s,by-8.f,4.6f,mix(gilt,bright,.5f));
    }
    const F32 tall_=118.f*Art::Crest.h/Art::Crest.w;
    mPen.img(Art::Crest,x+.5f*w-59.f,y-tall_+5.f,118.f,tall_);
    plate(x+.5f*w,y+95.f,llmax(82.f,.5f*SignaturePiece::measure(title,20.f,Type::Serif)+34.f),33.f,.6f,0.f);
    heading(title,x+.5f*w,y+95.5f,20.f,p.ink,LLFontGL::HCENTER,w-90.f);
}
void Hud::drawSettings()
{
    const auto& p=tone();
    const F32 open_=unit(mMouth.x);
    mPen.start(mUnit,F32(mH),mPanelX,mPanelY);
    Hold hold(mPen);
    mPen.fade(ramp(.05f,.7f,open_));
    if(mMotion)mPen.translate(0.f,-26.f*(1.f-mMouth.x));
    frame(0.f,0.f,mPanelW,mPanelH,"Meridian");
    {
        const F32 o=unit(mHover[Close].x);
        Hold turned(mPen);
        mPen.translate(mPanelW-27.f,27.f);
        mPen.dot(0.f,0.f,12.5f+1.5f*o,rgb(0x081228),.86f);mPen.ring(0.f,0.f,12.5f+1.5f*o,1.3f,bright);
        mPen.rotate(1.57f*o);
        mPen.icon(Mark::X,0.f,0.f,.78f,rgb(0xfff6dc),2.2f);
    }
    constexpr F32 each=31.f;
    const F32 right_=mPanelW-28.f;
    for(S32 i=0;i<Count-Choice;++i)
    {
        const S32 id=Choice+i;
        const F32 y=126.f+each*i,mid=y+.5f*each-.5f,o=unit(mHover[id].x);
        mPen.round(14.f,y,mPanelW-28.f,each-3.f,5.f,mix(p.raised,LLColor4::white,p.light?.45f+.4f*o:.05f+.08f*o)%.92f);
        if(o>.02f)star(19.f+2.f*o,mid-1.f,6.4f*o,p.accent,o);
        mPen.text(rows[i],28.f+3.f*o,mid-1.f,14.f,p.ink,LLFontGL::LEFT,true,id==Size?96.f:id==Air?190.f:228.f);
        if(id>=Motion && id<=People)
        {
            // A small bow with the sun on it: low, or high in the day.
            const F32 on=unit(mSwitch[i]),x0=right_-46.f,x1=right_,x=mixed(x0+7.f,x1-7.f,on);
            const auto rail=[&](F32 q){const F32 u=(q-x0)/(x1-x0);return mid+4.f-9.f*4.f*u*(1.f-u);};
            mPen.stroke(17,[&](S32 j){const F32 q=mixed(x0,x1,j/16.f);return Spot{q,rail(q)};},2.6f,mix(p.rim,p.light?rgb(0x125853):gilt,on)%(.5f+.5f*on));
            mPen.glow(x,rail(x),15.f,rgb(0xffd682),.75f*on);
            mPen.dot(x,rail(x),7.6f,rgb(0x091124));mPen.ring(x,rail(x),7.6f,1.4f,mix(p.rim,bright,on));
            star(x,rail(x),5.6f,mix(p.muted,bright,on),.35f+.65f*on);
            continue;
        }
        if(id==Size)
        {
            const F32 x0=(mFrom-mPanelX)/mUnit,x1=(mTo-mPanelX)/mUnit,x=(mSize.handle()-mPanelX)/mUnit;
            const auto rail=[&](F32 q){return mid+3.f-6.f*std::sin(F_PI*(q-x0)/(x1-x0));};
            mPen.stroke(25,[&](S32 j){const F32 q=mixed(x0,x1,j/24.f);return Spot{q,rail(q)};},4.f,p.rim%.45f);
            mPen.stroke(25,[&](S32 j){const F32 q=mixed(x0,x,j/24.f);return Spot{q,rail(q)};},4.f,p.light?rgb(0x125853):gilt);
            for(S32 j=0;j<=12;++j){const F32 q=mixed(x0,x1,j/12.f);mPen.line(q,rail(q)+5.f,q,rail(q)+(j%6?7.5f:9.5f),.8f,p.rim%.8f);}
            mPen.glow(x,rail(x),24.f+8.f*o,rgb(0xffd682),.6f);
            mPen.dot(x,rail(x),10.f+o,rgb(0x091124));mPen.ring(x,rail(x),10.f+o,1.6f,bright);star(x,rail(x),7.6f,bright);
            mPen.text(mSize.words(),right_,mid-1.f,13.5f,p.accent,LLFontGL::RIGHT);
            continue;
        }
        const S32 air=gSavedSettings.getS32("AeloMeridianAir");
        const std::string value=id==Air?std::string(air<1?"Never":air==1?"At times":"Always"):id==Quiet?std::string("Hide it all"):id==Back?std::string(Above::active()?"Back":"You see it"):std::string("Open");
        mPen.text(value,right_,mid-1.f,13.5f,mix(p.muted,p.accent,o),LLFontGL::RIGHT,true,110.f);
    }
    mPen.finish();
}

// ---------------------------------------------------------------- the list of every tool
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    if(!usable())return LLRect();
    const S32 low_=ll_round(208.f*mK),left=(mW-span)/2,high=mH-ll_round(122.f*mK)-62;
    if(left<12)return LLRect();
    if(low_+tall<=high){const S32 top=low_+tall+(high-low_-tall)/2;return LLRect(left,top,left+span,top-tall);}
    // Not enough room between the chart and the watch: it lies over the watch.
    const S32 top=llmin(high,mH-72);
    return top-tall<10?LLRect():LLRect(left,top,left+span,top-tall);
}
void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    mPen.start(1.f,F32(mH));
    const F32 y=mH-box.mTop-74.f;
    frame(box.mLeft-14.f,y,box.getWidth()+28.f,mH-box.mBottom+14.f-y,title);
    mPen.finish();
}

// ---------------------------------------------------------------- tools somebody added
// Small medallions between the large ones, on the fine rail; more hang down the sides.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(mSettings || !usable() || mOut.x<.6f || !mOpened)return;
    const S32 size=ll_round(40.f*llmax(.8f,mK));
    const auto put=[&](F32 x,F32 y){seats.push_back(centered(ll_round(x*mK),mH-ll_round(y*mK),size,size));};
    for(S32 i=0;i<places;++i)
    {
        if(i<8)
        {
            const S32 k=i/2;
            const F32 off=198.5f+93.f*k;
            put(cx()+(i%2?off:-off),low()-rise((off-WingFrom)/WingSpan)-52.f);
            continue;
        }
        const S32 k=(i-8)/2;
        const F32 y=246.f+50.f*k;
        if(y>low()-(right()>1530.f?220.f:420.f))break;
        put((i-8)%2?right()-36.f:36.f,y);
    }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph mark,const AeloToolSeat::Face& face)
{
    // It lands, and rings like a bell.
    const F32 come_=mMotion?AeloToolSeat::press(face,.42f):1.f,ring=mMotion?AeloToolSeat::ringing(face,.9f):0.f;
    const F32 seen=face.held?.28f:face.open && !face.target?.6f:1.f,heat=face.target?1.f:unit(face.heat);
    const auto& p=tone();
    mPen.start(1.f,F32(mH));
    {
        Hold hold(mPen);
        const F32 r=.46f*seat.getWidth()*come_*(1.f+.08f*heat-(face.down?.08f:0.f));
        mPen.fade(seen);
        mPen.translate(.5f*(seat.mLeft+seat.mRight),mH-.5f*(seat.mTop+seat.mBottom));
        if(mMotion && !face.held)mPen.rotate(.18f*ring*std::sin(24.f*face.age));
        mPen.shade(0.f,.24f*r,1.42f*r,1.42f*r,rgb(0x000000),.6f);
        mPen.glow(0.f,0.f,1.8f*r,mTone.glow,.10f+.45f*heat+.5f*ring);
        enamelled(0,r);
        const F32 w=Art::Bezel0.w*r/Art::UNIT,h=Art::Bezel0.h*r/Art::UNIT;
        mPen.img(Art::Bezel0,-.5f*w,-.5f*h,w,h);
        gleam(0,.95f*r,.18f*r,.45f*mT+.02f*seat.mLeft,.8f);
        if(face.open)mPen.icon(Mark::Plus,0.f,0.f,.05f*r,p.ink,1.8f);
        else glyph(mark,0.f,0.f,.96f*r,mix(p.ink,p.accent,heat));
    }
    mPen.finish();
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mOwner!=gAgentID)return;
    mPen.start(mK,F32(mH));
    if(!mPen.ready()){mPen.finish();return;}
    drawVoice();
    if(mShown>0.f && mOut.x>.004f)
    {
        const F32 dark=.34f*unit(mOut.x)*unit(2.f*mShown);
        mPen.wash(0.f,low()-190.f,right(),190.f,night_%0.f,night_%dark);
        drawLetDown();
        drawEnamel();
        drawGold();
        drawLights();
        drawWords();
        for(S32 i=Nav;i<Medals;++i)medal(i);
        for(S32 i=0;i<Nav;++i)medal(i);
        drawWatch();
        drawChart();
        drawPlates();
    }
    drawSliver();
    drawNote();
    if(mSettings || mMouth.x>.02f){drawSettings();mPen.start(mK,F32(mH));}
    drawMeteors();
    mPen.finish();
}
