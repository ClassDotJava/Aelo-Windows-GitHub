// SPDX-License-Identifier: LGPL-2.1-only
// The part of PARADOX that is read: dark ink on clear plates, a rim that goes
// through all the colours of a soap bubble, and the hand while it is loose.

inline void begin(){AeloNativePremium::Isoline::plain();gGL.begin(LLRender::TRIANGLES);}
inline void end(){gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);}
inline Rupture::Box plate(F32 x,F32 y,F32 wide,F32 tall,F32 radius)
{
    return {x-.5f*wide,y-.5f*tall,x+.5f*wide,y+.5f*tall,llmin(radius,.5f*llmin(wide,tall))};
}
inline void cast(const Rupture::Box& b,F32 reach,F32 strength)
{
    AeloNativePremium::SignatureFinish::Hollow::veil(b.l+.5f*reach,b.b+.5f*reach-1.5f,b.e-.5f*reach,b.t-.5f*reach-1.5f,reach,Rupture::cast%strength);
}
// One painting off the sheet. Its middle goes to x, y, from the bottom left.
inline void picture(SignatureAtlas& art,const Art::Patch& c,F32 x,F32 y,F32 wide,F32 turn,const LLColor4& tint)
{
    SignaturePiece::put(art,{c.x,c.y,c.w,c.h,.5f,.5f,0,0,0,0,0.f},{x,y,wide,turn},tint);
}

// ---------------------------------------------------------------- words
void Hud::write(const std::string& words,Point at,F32 size,const LLColor4& tone,Face face,LLFontGL::HAlign align,F32 room) const
{
    if(room<2.f || words.empty() || tone.mV[3]<.005f)return;
    F32 drawn=16.f;
    const auto* font=SignaturePiece::type(face,size,drawn);
    if(!font){font=LLFontGL::getFontSansSerif();drawn=13.33f;}
    const F32 k=size/drawn;
    const auto grid=LLUI::getScaleFactor();
    const F32 x=std::round(at.x*grid.mV[VX])/grid.mV[VX],y=std::round((mH-at.y)*grid.mV[VY])/grid.mV[VY];
    const AurexaProfileDraw::Placed placed(x,y,0.f,k,k);
    print(utf8str_to_wstring(words),0,0,tone,llceil(room/k),1.f,align,font,true);
}
// What something is called. Reached for, it fills with colour.
void Hud::name(const std::string& words,Point at,F32 size,F32 heat,F32 alpha) const
{
    if(alpha<.01f)return;
    heat=unit(heat);
    const F32 grow=1.f+.05f*heat,wide=(measure(words,size,Face::Bold)+1.45f*size)*grow,tall=1.79f*size*grow;
    const auto box=plate(at.x,mH-at.y,wide,tall,.64f*size);
    AeloNativePremium::Isoline::plain();
    cast(box,(.42f+.25f*heat)*size,(.30f+.16f*heat)*alpha);
    Rupture::pane(box,[&](F32 u,F32 v){return mix(rgb(0xfcfaff)%.95f,mix(violet,plum,.72f*u+.28f*(1.f-v)),heat)%alpha;});
    Rupture::rim(box,.35f+.2f*heat,[&](F32){return mix(rgb(0xa694ec),LLColor4::white,heat)%alpha;});
    write(words,at,size*grow,mix(ink,LLColor4::white,heat)%alpha,Face::Bold);
}
// What something does.
void Hud::tip(const std::string& words,Point at,F32 alpha) const
{
    if(alpha<.01f || words.empty())return;
    const F32 size=px(13.5f),wide=measure(words,size,Face::Bold)+1.5f*size,tall=2.05f*size;
    const F32 x=llclamp(at.x,.5f*wide+6.f,llmax(.5f*wide+6.f,mW-.5f*wide-6.f)),y=llclamp(at.y,.5f*tall+4.f,mH-.5f*tall-4.f);
    const auto box=plate(x,mH-y,wide,tall,.7f*size);
    AeloNativePremium::Isoline::plain();
    cast(box,.6f*size,.36f*alpha);
    Rupture::lit(box,alpha,.6f);
    write(words,{x,y},size,ink%alpha,Face::Bold);
}
void Hud::badge(S32 count,Point at,F32 alpha) const
{
    if(count<=0 || alpha<.01f)return;
    // It drops into its place and rings.
    const F32 come=mMotion?SignaturePiece::land(mBadge/.7f):1.f,k=llmax(.80f,scene().k)*(1.f+.8f*(1.f-come)),y=mH-at.y;
    const auto word=count>99?std::string("99+"):std::to_string(count);
    const F32 size=12.f*k,wide=llmax(20.f*k,measure(word,size,Face::Bold)+11.f*k);
    const auto box=plate(at.x,y,wide,20.f*k,10.f*k);
    AeloNativePremium::Isoline::plain();
    cast(box,7.f*k,.34f*alpha);
    Rupture::pane(box,[&](F32 u,F32){return mix(alarm,rgb(0xb0288f),u)%alpha;});
    Rupture::rim(box,.55f,[&](F32){return LLColor4::white%alpha;});
    write(word,at,size,LLColor4::white%alpha,Face::Bold);
}

// ---------------------------------------------------------------- where you are
// The opening behind these words is torn by the scene itself.
void Hud::drawPlaque(F32 alpha) const
{
    if(alpha<.01f)return;
    const auto& s=scene();
    const F32 k=s.k,left=34.f*k,room=(mWide-mPurse-30.f)*k,edge=(14.f+mWide-mPurse)*k;
    const F32 title=fitted(mPlace,llmax(19.f*k,13.5f),Face::Bold,room,.62f);
    write(mPlace,{left,33.f*k},title,mix(ink,violet,mHover[Place])%alpha,Face::Bold,LLFontGL::LEFT,room);
    const bool stands=s.stopped.to>.5f && !mStills;
    const std::string line=(stands?"Stopped at ":"")+mClock+mCrowd;
    write(line,{left,55.f*k},fitted(line,llmax(13.f*k,11.f),Face::Plain,room,.7f),(stands?rose:soft)%alpha,Face::Plain,LLFontGL::LEFT,room);
    begin();
    Finish::Hollow::crack(edge,mH-27.f*k,edge,mH-57.f*k,.1f,.1f,rgb(0x6e54d6)%(.42f*alpha),rgb(0x6e54d6)%(.42f*alpha));
    end();
    write(mBalance,{edge+34.f*k,42.5f*k},llmax(16.f*k,12.5f),mix(ink,violet,mHover[Balance])%alpha,Face::Bold,LLFontGL::LEFT);
}
// The names come out around the clock when you come near, like its hours.
void Hud::drawNames(F32 alpha)
{
    const auto& s=scene();
    if(s.busy() || s.grow<1.f)return;
    // In a small window they make room for what the middle says.
    const F32 size=px(14.f),close=unit(s.close.x)*(s.k<.64f?1.f-unit(2.f*s.hub.lit.x):1.f);
    const auto of=[&](S32 i){return clk(s.nameAt(s.tools[i]).x,s.nameAt(s.tools[i]).y);};
    S32 hot=None;
    for(S32 i=0;i<AeloParadox::TOOLS;++i)
    {
        const auto& t=s.tools[i];
        const F32 lit=unit(t.lit.x);
        if(lit>.02f && (hot==None || lit>unit(s.tools[hot].lit.x)))hot=i;
        if(t.s<-.4f || t.s>=7.6f || lit>=.98f)continue;
        const F32 seen=alpha*close*ramp(t.s,-.4f,.1f)*ramp(7.6f-t.s,0.f,.5f);
        name(labels[i],of(i),size,lit,seen);
    }
    if(hot!=None)name(labels[hot],of(hot),size,s.tools[hot].lit.x,alpha*unit(1.6f*s.tools[hot].lit.x));
    // New messages: on Chat while it is on the outer turn, else on the bell.
    const auto& chat=s.tools[Chat];
    if(chat.s>-.4f && chat.s<7.6f)badge(mUnread,clk(chat.x+30.f*chat.seat.k,chat.y-28.f*chat.seat.k),alpha);
    else badge(mUnread,clk(s.small[0].x+17.f,s.small[0].y-16.f),alpha);
}
// The times you see through splinters, cuts and the broken screen.
void Hud::drawPlaces(F32 alpha) const
{
    const auto& s=scene();
    if(mStills || s.busy())return;
    const auto words=[&](S32 slot){const auto when=whenOf(slot);return when.empty()?nameOf(slot):nameOf(slot)+"  ·  "+when;};
    for(S32 i=0;i<AeloParadox::SLOTS;++i)
    {
        const auto& g=s.splinters[i];
        const F32 lit=unit(g.lit.x);
        if(lit>.02f)tip(words(i),clk(g.x.x,g.y-g.w.x*(1.f+.95f*lit)*.30f-20.f),alpha*lit);
    }
    for(const auto& c:s.cuts)
        if(const F32 lit=unit(c.lit.x);lit>.02f && !c.dead)tip(words(c.slot),clk(s.hx,s.hy-44.f),alpha*lit);
    if(!s.broke)return;
    const F32 seen=alpha*(mMotion?ramp(s.time-s.brokenAt,.55f,1.05f):1.f);
    for(S32 i=0;i<AeloParadox::SLOTS;++i)
    {
        const bool hot=s.hot==Hit{On::Side,i};
        const Point p=s.seatOf(i);
        name(words(i),scr(p.x,p.y),px(14.f)*(hot?1.12f:1.f),hot?1.f:0.f,seen);
    }
}
void Hud::drawTips(F32 alpha) const
{
    const auto& s=scene();
    if(s.busy() || !s.stroke.empty())return;
    const F32 hub=unit(s.hub.lit.x);
    if(hub>.02f && !mStills)tip(s.broke || s.blade?"Put the hand back":"Take the hand off the clock",clk(s.coX,s.coY-50.f),alpha*hub);
    for(S32 i=0;i<AeloParadox::SMALL;++i)
    {
        const auto& t=s.small[i];
        const F32 lit=llmax(unit(t.lit.x),i==Find-Alerts && mOver && !s.blade?1.f:0.f);
        if(lit<.02f)continue;
        const std::string words=i==Volume-Alerts?(t.on?"Mute sound":"Unmute sound"):i==Talk-Alerts && !t.on?"Voice is off · Click to set it up":tips[i];
        const F32 size=px(13.5f);
        tip(words,{(t.x+34.f)*s.k+.5f*(measure(words,size,Face::Bold)+1.5f*size),t.y*s.k},alpha*lit);
    }
}
void Hud::drawNote() const
{
    if(mUntil<=mNow || mNote.empty())return;
    const auto& s=scene();
    const F32 since=F32(mNow-mSince),a=unit(F32(mUntil-mNow)*2.5f)*(mMotion?ramp(since,0.f,.3f):1.f);
    const F32 most=llmin(mW-24.f,720.f),top=fitted(mNote,px(16.f),Face::Bold,most-36.f,.6f),low=fitted(mMore,px(13.5f),Face::Plain,most-36.f,.6f);
    const F32 wide=llmax(measure(mNote,top,Face::Bold),mMore.empty()?0.f:measure(mMore,low,Face::Plain))+36.f;
    // Its own window lies over it where there is no room for both.
    if(mSettings && .5f*(mW-wide)<mPanel.mRight+8.f)return;
    const F32 tall=(mMore.empty()?1.f:2.35f)*top+20.f;
    // It lies over the tear, where no splinter comes.
    const F32 y=mH-196.f*s.k-.5f*tall+(mMotion?14.f*(1.f-SignaturePiece::land(since/.7f)):0.f),x=.5f*mW;
    const auto box=plate(x,mH-y,wide,tall,15.f);
    AeloNativePremium::Isoline::plain();
    cast(box,14.f,.34f*a);
    const F32 t=mMotion?.05f*mAge:0.f;
    Rupture::pane(box,[&](F32 u,F32 v){return mix(Rupture::clear_,Rupture::film(.7f*u+.3f*(1.f-v)),.22f)%(.97f*a);});
    Rupture::rim(box,.8f,[&](F32 u){return mix(Rupture::bubble(1.4f*u+t),Rupture::iris,.35f)%a;});
    const F32 first=mMore.empty()?y:y-.62f*top;
    write(mNote,{x,first},top,ink%a,Face::Bold,LLFontGL::HCENTER,wide);
    if(!mMore.empty())write(mMore,{x,first+1.42f*top},low,soft%a,Face::Plain,LLFontGL::HCENTER,wide);
}

// ---------------------------------------------------------------- the hand
void Hud::drawHand()
{
    AeloParadox::Hand h;
    if(!usable() || mStills || !AeloParadox::hand(h))return;
    const auto& s=scene();
    const F32 k=s.k,x=h.x,y=mH-h.y;
    // Windows lie over the picture, and the cut goes through them too.
    if(s.stroke.size()>1)
    {
        begin();
        for(std::size_t i=1;i<s.stroke.size();++i)
        {
            const Point a=scr(s.stroke[i-1].x,s.stroke[i-1].y),b=scr(s.stroke[i].x,s.stroke[i].y);
            const F32 u=F32(i)/s.stroke.size(),v=F32(i-1)/s.stroke.size();
            Finish::Hollow::crack(a.x,mH-a.y,b.x,mH-b.y,2.6f*k*v,2.6f*k*u,Rupture::bubble(1.3f*v)%.75f,Rupture::bubble(1.3f*u)%.75f);
        }
        for(std::size_t i=1;i<s.stroke.size();++i)
        {
            const Point a=scr(s.stroke[i-1].x,s.stroke[i-1].y),b=scr(s.stroke[i].x,s.stroke[i].y);
            Finish::Hollow::crack(a.x,mH-a.y,b.x,mH-b.y,.5f*k,.5f*k,LLColor4::white,LLColor4::white);
        }
        end();
    }
    // The light it leaves behind.
    if(mMotion && s.trail.size()>1)
    {
        const SignaturePiece::Bright bright;
        begin();
        for(std::size_t i=1;i<s.trail.size();++i)
        {
            const auto &p=s.trail[i-1],&q=s.trail[i];
            const F32 f=1.f-(s.time-p.t)/.26f,g=1.f-(s.time-q.t)/.26f;
            if(g<=0.f)continue;
            const Point a=scr(p.x,p.y),b=scr(q.x,q.y);
            const LLColor4 tone(1.f,.84f,1.f,1.f);
            Finish::Hollow::crack(a.x,mH-a.y,b.x,mH-b.y,8.f*k*llmax(0.f,f),8.f*k*g,tone%(.42f*llmax(0.f,f)),tone%(.42f*g));
        }
        end();
    }
    const auto blade=[&](F32 turn,F32 dx,F32 dy,const LLColor4& tint)
    {
        const F32 half=.5f*h.length;
        picture(mArt,Art::BLADE,x-std::sin(turn)*half+dx,y-std::cos(turn)*half+dy,h.length*Art::BLADE.w/Art::BLADE.h,-turn,tint);
    };
    blade(h.turn,3.f*k,-5.f*k,LLColor4(.10f,.05f,.28f,.34f));
    // Turned fast, it is in a few times at once.
    if(const F32 quick=unit(std::abs(s.spin));mMotion && quick>.02f)
    {
        static const LLColor4 was[]={{.80f,.95f,1.f,1.f},{1.f,.80f,1.f,1.f},{1.f,.90f,1.f,1.f}};
        for(S32 i=3;i>0;--i)blade(h.turn-s.spin*i*.055f,0.f,0.f,was[i-1]%(.16f*(4-i)*quick));
    }
    blade(h.turn,0.f,0.f,LLColor4::white);
    const F32 r=(20.f+(s.stroke.empty()?0.f:26.f))*k,out=unit(s.out.x);
    SignatureRest::glow(x,y,1.5f*r,1.5f*r,LLColor4(1.f,.92f,1.f,.6f*out));
    {
        const SignaturePiece::Bright bright;
        begin();
        const F32 spin=mMotion?.6f*mAge:.3f;
        for(S32 i=0;i<4;++i)
        {
            const F32 a=spin+i*F_PI_BY_TWO,l=(i%2?11.f:17.f)*k;
            Finish::Hollow::crack(x,y,x+l*std::cos(a),y+l*std::sin(a),1.7f*k,0.f,LLColor4::white%(.9f*out),LLColor4::white%0.f);
        }
        end();
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// ---------------------------------------------------------------- without the scene
// The same things in the same places, as they were painted.
void Hud::drawStills()
{
    const auto& s=scene();
    const F32 k=s.k;
    const Point hub=clk(s.coX,s.coY);
    const auto put=[&](S32 thing,Point at,F32 size,F32 seen)
    {
        const auto& c=Art::STILLS[thing];
        picture(mArt,c,at.x,mH-at.y,size*c.w/llmax(c.w,c.h),0.f,LLColor4(1.f,1.f,1.f,seen));
    };
    const LLRect bar(ll_round(14.f*k),mH-ll_round(11.f*k),ll_round((14.f+mWide)*k),mH-ll_round(73.f*k));
    AeloNativePremium::Isoline::plain();
    Rupture::shadow(bar,16.f,5.f,.26f);
    Rupture::pearl(bar,16.f*k,1.f,0.f);
    picture(mSpace,Art::RING,hub.x,mH-hub.y,2.32f*AeloParadox::Scene::coR*k,0.f,LLColor4::white);
    // The clock goes, even here.
    const F32 minutes=F_TWO_PI*F32(S32(time_corrected())%3600)/3600.f,hours=F_TWO_PI*F32((S32(time_corrected())-28800)%43200)/43200.f;
    const auto hand=[&](F32 turn,F32 reach)
    {
        const F32 l=reach/Art::HUB,to=reach-.5f*l;
        picture(mArt,Art::BLADE,hub.x+std::sin(turn)*to,mH-hub.y+std::cos(turn)*to,l*Art::BLADE.w/Art::BLADE.h,-turn,LLColor4::white);
    };
    hand(hours,.50f*AeloParadox::Scene::coR*k);
    hand(minutes,.80f*AeloParadox::Scene::coR*k);
    for(S32 i=AeloParadox::TOOLS-1;i>=0;--i)
    {
        const auto& t=s.tools[i];
        if(t.s>-.4f && t.s<AeloParadox::SHOWN-.4f)put(t.thing,clk(t.x,t.y),92.f*t.seat.k*k*(1.f+.10f*unit(t.lit.x)),1.f);
    }
    for(const auto& t:s.small)put(t.thing,clk(t.x,t.y),40.f*k*(1.f+.10f*unit(t.lit.x)),t.on?1.f:.45f);
    put(AeloParadox::COIN,clk(14.f+mWide-mPurse+17.f,42.5f),26.f*k,1.f);
}

// ---------------------------------------------------------------- its own window
void Hud::drawSettings()
{
    const auto paper=Finish::paper("paradox");
    // While it closes there is nothing on it any more.
    const F32 u=mUnit,open=unit(mMouth.value),read=!mSettings?0.f:mMotion?ramp(open,.62f,.98f):1.f;
    const F32 left=F32(mPanel.mLeft),top=F32(mH-mPanel.mTop);
    if(Lent::on() && !mStills)
    {
        // It tears open beside the cog.
        AeloNativePremium::Isoline::plain();
        Rupture::shadow(mPanel,30.f,8.f,.26f*ramp(open,.5f,1.f));
        const auto origin=gGL.getUITranslation();
        Lent::Slit o;
        o.left=origin.mV[VX]+mPanel.mLeft;o.bottom=origin.mV[VY]+mPanel.mBottom;
        o.width=F32(mPanel.getWidth());o.height=F32(mPanel.getHeight());
        o.open=llmax(.02f,open);o.torn=22.f;o.seed=Lent::numberOf(mPanel.getWidth(),mPanel.getHeight());o.strands=read;
        if(AeloAppearance::tokens.increaseContrast)o.world=0.f;
        if(!Lent::slit(o))Rupture::pearl(mPanel,18.f,open,0.f);
        gGL.color4f(1.f,1.f,1.f,1.f);
    }
    else Rupture::window(paper,mPanel,open,false);
    if(read<.01f)return;
    write("Paradox",{left+22.f*u,top+27.f*u},18.f*u,ink%read,Face::Bold,LLFontGL::LEFT);
    {
        const auto& box=mBox[Close];
        const F32 heat=unit(mHover[Close]),x=F32(box.getCenterX()),y=F32(box.getCenterY()),r=(4.8f+.7f*heat)*llmax(.85f,u);
        Rupture::key(paper,LLRect(ll_round(x-12.f*u),ll_round(y+12.f*u),ll_round(x+12.f*u),ll_round(y-12.f*u)),false,mButton[Close] && mButton[Close]->hasFocus(),0.f,heat,read);
        begin();
        for(const F32 way:{-1.f,1.f})Finish::Hollow::crack(x-r,y-way*r,x+r,y+way*r,.45f,.45f,mix(ink,plum,heat)%read,mix(ink,plum,heat)%read);
        end();
    }
    for(S32 i=0;i<Count-Choice;++i)
    {
        const S32 id=Choice+i;
        const auto& box=mBox[id];
        const F32 heat=unit(mHover[id]),seen=read*(mMotion?ramp(open,.55f+.03f*i,.72f+.028f*i):1.f);
        const F32 y=F32(mH-box.getCenterY()),l=box.mLeft+11.f*u,r=box.mRight-11.f*u,small=12.5f*u;
        LLRect lying=box;lying.stretch(0,-1);
        Rupture::row(paper,lying,heat,0.f,seen);
        write(rows[i],{l,y},13.5f*u,ink%seen,Face::Bold,LLFontGL::LEFT);
        if(id==Motion || id==Sound || id==Keep)
        {
            // A strand with one hole that opens when it is on.
            const F32 on=unit(mSwitch[id==Motion?0:id==Sound?1:2]),x=r-17.f*u,c=F32(box.getCenterY()),q=8.f*u;
            const auto bed=plate(x,c,34.f*u,2.f*q,q);
            AeloNativePremium::Isoline::plain();
            Rupture::pane(bed,[&](F32 a,F32){return mix(rgb(0xd9d0f4),mix(rgb(0x8e78ec),plum,.55f*a),on)%seen;});
            Rupture::rim(bed,.35f,[&](F32){return mix(rgb(0xa99bdc),violet,llmax(on,heat))%seen;});
            const F32 at=x+mixed(-9.f,9.f,on)*u,s=(5.4f+.6f*heat)*u;
            Finish::disc(at,c-.6f,1.35f*s,1.35f*s,Rupture::cast%(.36f*seen),Rupture::cast%0.f);
            Finish::disc(at,c,s,s,LLColor4::white%seen,mix(LLColor4::white,Rupture::film(.34f),on)%seen);
            write(set(id)?"On":"Off",{r-42.f*u,y},small,(set(id)?ink:soft)%seen,Face::Plain,LLFontGL::RIGHT);
        }
        else if(id==Size)
        {
            Rupture::slider(paper,box,true,mSize.from,mSize.to,mSize.handle(),6.2f*u,mSlide==Size?1.f:heat,seen);
            write(mSize.words(),{r,y},small,soft%seen,Face::Plain,LLFontGL::RIGHT);
        }
        else if(id>=Torn && id<=Hue)
        {
            const F32 v=unit(gSavedSettings.getF32(valueKey(id)));
            Rupture::slider(paper,box,true,mFrom,mTo,mixed(mFrom,mTo,v),6.2f*u,mSlide==id?1.f:heat,seen);
            write(v<.005f?std::string("None"):llformat("%d%%",ll_round(100.f*v)),{r,y},small,soft%seen,Face::Plain,LLFontGL::RIGHT);
        }
        else
        {
            const F32 x=r-5.f*u+2.f*heat,c=F32(box.getCenterY()),q=4.4f*u;
            const auto tone=mix(Rupture::iris,plum,heat)%seen;
            begin();
            Finish::Hollow::crack(x-.6f*q,c+q,x+.4f*q,c,.45f,.45f,tone,tone);
            Finish::Hollow::crack(x+.4f*q,c,x-.6f*q,c-q,.45f,.45f,tone,tone);
            end();
        }
    }
}
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    // Over the tear, between the small tools and the clock if it fits there.
    const S32 low=ll_round(158.f*mK),from=leftOf(mW,mH),to=rightOf(mW,mH);
    const S32 left=to-from>=span+24?from+(to-from-span)/2:(mW-span)/2;
    if(left<24 || low+tall+58>mH-8)return LLRect();
    const S32 top=llmin(mH-58-8,low+tall+(mH-58-8-low-tall)/2);
    return LLRect(left,top,left+span,top-tall);
}
void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    Rupture::window(Finish::paper("paradox"),LLRect(box.mLeft-12,llmin(mH-6,box.mTop+44),box.mRight+12,box.mBottom-12),1.f,mMotion);
    write(title,{box.mLeft+8.f,mH-box.mTop-22.f},17.f,ink,Face::Bold,LLFontGL::LEFT,F32(box.getWidth()-60));
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

// ---------------------------------------------------------------- tools somebody added
// Clear drops in a row beside the plaque, in as many rows as they need.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(mSettings || !usable() || shown()<.6f || scene().busy())return;
    const F32 k=llmax(.82f,scene().k);
    const S32 size=ll_round(44.f*k),step=size+7,from=ll_round((14.f+mWide)*scene().k)+16;
    const bool beside=(mW-14-from)/step>=3;
    const S32 left=beside?from:ll_round(74.f*scene().k),across=llmax(1,(mW-14-left)/step);
    const S32 top=beside?ll_round(42.f*scene().k):ll_round(84.f*scene().k)+size/2;
    for(S32 i=0;i<places;++i)
    {
        const S32 y=mH-top-(i/across)*step;
        if(y<mH/2)break;
        seats.push_back(centered(left+size/2+step*(i%across),y,size,size));
    }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph glyph,const AeloToolSeat::Face& face)
{
    // It lands, and rings once.
    const F32 land=mMotion?AeloToolSeat::press(face,.42f):1.f,ring=mMotion?AeloToolSeat::ringing(face,.9f):0.f;
    const F32 seen=(face.held?.28f:face.open && !face.target?.60f:1.f)*(face.carried?1.f:shown()),heat=face.target?1.f:unit(face.heat);
    const F32 x=.5f*(seat.mLeft+seat.mRight),y=.5f*(seat.mBottom+seat.mTop)+(mMotion && !face.held?1.2f*std::sin(.9f*mAge+.07f*seat.mLeft):0.f);
    const F32 grow=land*(1.f+.08f*heat-(face.down?.07f:0.f)),half=.5f*seat.getWidth()*grow;
    const auto box=plate(x,y,2.f*half,2.f*half,.72f*half);
    AeloNativePremium::Isoline::plain();
    cast(box,10.f,(.30f+.14f*heat)*seen);
    Rupture::pane(box,[&](F32 u,F32 v){return mix(Rupture::clear_,Rupture::film(.7f*u+.3f*(1.f-v)),.30f+.45f*llmax(heat,ring*ring))%(.96f*seen);});
    Rupture::rim(box,.7f+.4f*heat,[&](F32 u){return mix(Rupture::bubble(1.4f*u+.3f*ring),Rupture::iris,.35f)%seen;});
    if(face.open)
    {
        begin();
        Finish::Hollow::crack(x-.3f*half,y,x+.3f*half,y,.5f,.5f,violet%seen,violet%seen);
        Finish::Hollow::crack(x,y-.3f*half,x,y+.3f*half,.5f,.5f,violet%seen,violet%seen);
        end();
    }
    else
    {
        const S32 size=ll_round(1.05f*half);
        AeloRPDraw::icon(glyph,centered(ll_round(x),ll_round(y),size,size),mix(ink,plum,heat)%seen);
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mOwner!=gAgentID || !usable())return;
    const F32 alpha=shown();
    if(mStills)drawStills();
    if(alpha>.01f)
    {
        drawPlaque(alpha);
        drawNames(alpha);
        drawPlaces(alpha);
        drawTips(alpha);
    }
    drawNote();
    // On the way there is no other screen, so nothing else says how to turn back.
    if(mAsked>1.f)tip("Press Esc to stay here",{.5f*mW,mH-54.f*scene().k},unit(2.f*(mAsked-1.f)));
    if(mSettings || mMouth.value>.02f)drawSettings();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
