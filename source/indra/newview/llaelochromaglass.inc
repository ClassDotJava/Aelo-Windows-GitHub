// SPDX-License-Identifier: LGPL-2.1-only
// How CHROMA looks: what is written and painted on the glass. The glass itself
// comes from interface/aelochroma.glsl; drawPlain() stands in for it.

static const LLColor4 ink=LLColor4::white,silver(1.f,1.f,1.f,.76f),night=rgb(0x121116);

void Hud::glyph(Glyph sign,F32 x,F32 y,F32 size,const LLColor4& tone)
{
    const Spot p=mPen.at(x,y);
    const S32 d=llmax(9,ll_round(size*mPen.size()));
    if(mPen.faded()*tone.mV[3]>.01f)AeloRPDraw::icon(sign,centered(ll_round(p.x),ll_round(p.y),d,d),tone%(tone.mV[3]*mPen.faded()));
    mPen.again();
}
// Sixteen pictures of one drop that turns. Row 0 is the metal ring of the
// middle, row 1 the drop.
void Hud::pose(S32 row,F32 frame,F32 x,F32 y,F32 size,F32 a)
{
    const F32 i=16.f*fraction(frame/16.f);
    const S32 n=S32(i)%16;
    const F32 k=i-std::floor(i);
    constexpr F32 inset=1.2f/1024.f,low=1.2f/512.f;
    for(S32 j=0;j<2;++j)
    {
        const S32 f=(n+j)%16;
        // The next one comes in over this one, so the drop never thins out.
        mPen.part(Art::Poses,.125f*(f%8)+inset,.25f*(2*row+(f>>3))+low,.125f-2.f*inset,.25f-2.f*low,x-.5f*size,y-.5f*size,size,size,j?a*k:a);
    }
}
void Hud::frame(F32 x,F32 y,F32 w,F32 h,F32 r,F32 thick,const LLColor4& c)
{
    r=llmin(r,.5f*llmin(w,h));
    constexpr S32 each=6;
    mPen.stroke(4*(each+1),[&](S32 i)
    {
        const S32 k=i/(each+1);
        const F32 a=F_PI_BY_TWO*(k+F32(i%(each+1))/each)-F_PI;
        return Spot{(k==0 || k==3?x+r:x+w-r)+r*std::cos(a),(k<2?y+r:y+h-r)+r*std::sin(a)};
    },thick,c,true);
}
// The name of a color, and how it is written.
void Hud::chip(F32 x,F32 y,const std::string& words,const std::string& more,const LLColor4& c)
{
    const F32 a=mPen.measure(words,14.5f),b=mPen.measure(more,12.5f,false),w=a+b+64.f;
    x=llclamp(x,.5f*w+8.f,llmax(.5f*w+8.f,wide()-.5f*w-8.f));y=llmax(24.f,y);
    mPen.shade(x,y+3.f,.62f*w,30.f,LLColor4::black,.5f);
    mPen.round(x-.5f*w,y-17.f,w,34.f,17.f,night%.88f);
    frame(x-.5f*w,y-17.f,w,34.f,17.f,1.f,ink%.4f);
    mPen.dot(x-.5f*w+18.f,y,9.f,c);
    mPen.ring(x-.5f*w+18.f,y,9.f,1.f,ink);
    mPen.text(words,x-.5f*w+35.f,y+.5f,14.5f,ink);
    mPen.text(more,x+.5f*w-14.f,y+.5f,12.5f,silver,LLFontGL::RIGHT,false);
}

// ---------------------------------------------------------------- glass without the pass
void Hud::orb(F32 x,F32 y,F32 r,F32 level,F32 tilt,const LLColor4& c,F32 phase)
{
    if(r<2.f)return;
    mPen.shade(x,y+.16f*r,1.36f*r,1.32f*r,LLColor4::black,.42f);
    mPen.dot(x,y,r,rgb(0x15151b)%.72f);
    const F32 in=.93f*r,top=in*(1.f-2.f*unit(level));
    if(level>.02f)
    {
        const LLColor4 light=mix(c,ink,.24f),deep=mix(c,LLColor4::black,.42f);
        mPen.mesh(18,5,[&](F32 u,F32 v)
        {
            const F32 a=in*(2.f*u-1.f),half=std::sqrt(llmax(0.f,in*in-a*a));
            const F32 s=llclamp(top+a*tilt+.045f*r*std::sin(7.f*u+3.f*mT+phase),-half,half);
            return Spot{x+a,y+mixed(s,half,v)};
        },[&](F32,F32 v){return mix(light,deep,v)%.94f;});
    }
    mPen.ring(x,y,r-.8f,1.5f,ink%.55f);
    mPen.arc(x,y,.84f*r,.84f*r,-2.6f,-1.9f,.055f*r+.8f,ink%.75f);
    mPen.arc(x,y,.86f*r,.86f*r,.5f,1.15f,.03f*r+.6f,ink%.35f);
}
void Hud::slab(F32 x,F32 y,F32 w,F32 h,F32 r,F32 level,const LLColor4& c)
{
    mPen.shade(x+.5f*w,y+.5f*h+10.f,.62f*w,.6f*h,LLColor4::black,.6f);
    mPen.round(x,y,w,h,r,mix(rgb(0x1b1a21),c,.10f+.1f*level)%.95f,mix(rgb(0x0f0e13),c,.26f+.2f*level)%.96f);
    frame(x+1.f,y+1.f,w-2.f,h-2.f,r-1.f,1.6f,ink%.5f);
    mPen.wash(x+r,y+3.f,w-2.f*r,1.2f,ink%.0f,ink%.45f,true);
}
void Hud::tube(F32 x,F32 y,F32 w,F32 h,F32 level,F32 heat)
{
    if(w<h || h<1.f)return;
    const LLColor4 c=wet(mPig);
    mPen.shade(x,y+4.f,1.16f*w,1.9f*h,LLColor4::black,.4f);
    mPen.round(x-w,y-h,2.f*w,2.f*h,h,rgb(0x17171d)%.78f,rgb(0x0e0e13)%.82f);
    if(level>.02f)mPen.round(x-w+2.f,y+h-2.f-(2.f*h-4.f)*unit(level),2.f*w-4.f,(2.f*h-4.f)*unit(level),h,mix(c,ink,.12f)%.85f,mix(c,LLColor4::black,.35f)%.9f);
    frame(x-w,y-h,2.f*w,2.f*h,h,1.2f,ink%(.42f+.3f*heat));
}
void Hud::drawPlain()
{
    const LLColor4 c=wet(mPig);
    // The pool.
    const F32 low=high()+2.f;
    mPen.mesh(WAVES-1,3,[&](F32 u,F32 v){const F32 x=u*wide();return Spot{x,mixed(surface(x),low,v)};},[&](F32,F32 v){return mix(mix(c,ink,.16f),mix(c,LLColor4::black,.6f),v)%.93f;});
    mPen.stroke(WAVES,[&](S32 i){const F32 x=wide()*i/(WAVES-1);return Spot{x,surface(x)};},1.6f,ink%.6f);
    for(S32 i=0;i<S32(mBeads.size());++i)
    {
        const Spot p=bead(i);
        if(mBeads[i].on.x>.02f)mPen.ring(p.x,p.y,mBeads[i].r.x+4.f,1.6f,ink%unit(mBeads[i].on.x));
        orb(p.x,p.y,mBeads[i].r.x,1.f,0.f,wet(mBeads[i].c),F32(i));
    }
    for(S32 i=0;i<5;++i)
    {
        const Shape s=shape(i);
        const F32 k=s.w>0.f?llclamp(1.4f*mPills.x-.08f*i,0.f,1.04f):0.f;
        if(k>.05f)tube(s.x,s.y,llmax(s.h,s.w*k),s.h*llmin(1.f,2.5f*k),mPill[i].level.x,0.f);
    }
    // Syrup between the drops.
    const F32 z=mC.z;
    if(mCore.x>.05f)for(S32 i=0;i<6;++i)
    {
        const auto& t=mTool[i];
        if(t.r.x<4.f || t.neck.x<.6f || away(i))continue;
        const Spot p=spot(i);
        const F32 thick=2.f*t.neck.x*z;
        mPen.stroke(9,[&](S32 j){const F32 u=j/8.f;return Spot{mixed(mC.x,p.x,u),mixed(mC.y,p.y,u)};},thick,rgb(0x1a1a21)%.9f,false,[](S32 j){const F32 u=std::abs(j/4.f-1.f);return .8f+1.3f*u*u;});
        mPen.stroke(9,[&](S32 j){const F32 u=j/8.f;return Spot{mixed(mC.x,p.x,u),mixed(mC.y,p.y,u)};},.6f*thick*unit(t.fill.x),c%.9f,false,[](S32 j){const F32 u=std::abs(j/4.f-1.f);return .8f+1.1f*u*u;});
    }
    orb(mC.x,mC.y,52.f*llmax(0.f,mCore.x)*z,mLevel.x,mTilt.x,c,0.f);
    for(S32 i=0;i<6;++i)
    {
        const auto& t=mTool[i];
        const Spot p=spot(i);
        orb(p.x,p.y,llmax(0.f,t.r.x)*z,t.level.x,t.tilt.x,c,1.3f*i+1.f);
    }
    if(mFall.on)orb(mFall.x,mFall.y,mFall.r,1.f,0.f,wet(mFall.c),0.f);
    for(const auto& s:mSplash)mPen.dot(s.x,s.y,s.r,wet(s.c));
    if(mAct.on)
    {
        std::array<Spot,15> at;std::array<F32,15> r;
        ribbon(at,r);
        mPen.stroke(15,[&](S32 i){return at[i];},2.f,wet(mAct.c),false,[&](S32 i){return r[i];});
    }
}

// ---------------------------------------------------------------- what is written on it
void Hud::drawTools()
{
    const F32 z=mC.z;
    for(S32 i=0;i<6;++i)
    {
        const auto& t=mTool[i];
        const F32 a=unit((t.r.x-20.f)/20.f);
        if(a<=0.f)continue;
        const Spot p=spot(i);
        const F32 heat=unit(t.heat.x),s=z*(1.f+.10f*heat);
        Hold hold(mPen);
        mPen.fade(a);
        mPen.shade(p.x,p.y+2.f*z,30.f*z,26.f*z,LLColor4::black,.34f);
        mPen.icon(marks[i],p.x,p.y-7.f*z,1.15f*s,ink,1.35f);
        mPen.text(names[i],p.x,p.y+18.f*z,12.f*z*(1.f+.06f*heat),ink,LLFontGL::HCENTER,true,78.f*z);
        if(tools[i]!=Chat || mNews.unread<1)continue;
        const std::string words=mNews.unread>99?std::string("99+"):std::to_string(mNews.unread);
        const F32 come=mMotion?1.f+.9f*std::exp(-7.f*mBadge)*std::cos(16.f*mBadge):1.f,w=llmax(18.f,mPen.measure(words,11.f)+10.f);
        mPen.translate(p.x+30.f*z,p.y-30.f*z);mPen.scale(come);
        mPen.round(-.5f*w,-9.f,w,18.f,9.f,ink);
        mPen.text(words,0.f,.3f,11.f,rgb(0x17171c),LLFontGL::HCENTER);
    }
    if(const F32 k=unit(mCore.x);k>.05f)
    {
        pose(0,7.f*mFace,mC.x,mC.y,104.f*mCore.x*z,k);
        const F32 since=mClock-mSpinAt,left=1.f-since;
        pose(1,mMotion && since<1.f?16.f*(1.f-left*left*left):0.f,mC.x,mC.y-(mDrop?2.f*z:0.f),(mDrop?34.f:56.f)*mCore.x*z,k*(mDrop?.55f:1.f));
    }
}
void Hud::drawPills()
{
    const F32 a=unit(2.f*(mPills.x-.5f));
    if(a<=0.f)return;
    Hold hold(mPen);
    mPen.fade(a);
    {
        const F32 heat=unit(mHover[Brand].x);
        mPen.shade(wide()<724.f?34.f:124.f,38.f,wide()<724.f?40.f:150.f,34.f,LLColor4::black,.30f);
        pose(1,1.2f*mT+4.f*heat,34.f,37.f,46.f+4.f*heat);
        if(wide()>=724.f)
        {
            mPen.text("aelo",62.f,36.f,25.f,ink);
            mPen.box(128.f,24.f,1.f,25.f,ink%.55f);
            // Letters that stand apart from each other.
            F32 x=142.f;
            for(const char* s="CHROMA";*s;++s){const std::string one(1,*s);mPen.text(one,x,37.f,15.f,ink,LLFontGL::LEFT,false);x+=mPen.measure(one,15.f,false)+5.f;}
        }
    }
    {
        const Shape s=shape(0);
        const F32 l=s.x-s.w,r=s.x+s.w;
        mPen.icon(Mark::Door,l+41.f,s.y,.85f,ink,1.6f);
        mPen.text(shortened(mNews.place,15.f,2.f*s.w-110.f),l+61.f,s.y+.5f,15.f,ink);
        const F32 drop_=1.5f*unit(mHover[Region].x);
        mPen.stroke(3,[&](S32 i){return Spot{r-45.f+5.f*i,s.y+(i==1?3.f:-2.f)+drop_};},1.5f,ink);
        mPen.shade(s.x,s.y+35.f,62.f,17.f,LLColor4::black,.55f);
        mPen.text(mNews.clock,s.x,s.y+34.f,12.5f,ink%.92f,LLFontGL::HCENTER);
    }
    {
        const Shape s=shape(1);
        if(!mBox[Purse].isEmpty())
        {
            mPen.text(mNews.balance,1346.f+mFar,36.5f,14.5f,ink,LLFontGL::LEFT,true,78.f);
            const F32 since=F32(mNow-mNews.changed);
            if(since<2.f && !mNews.hidden && mNews.change)
                mPen.text((mNews.change>0?"+":"-")+News::grouped(std::abs(mNews.change)),1372.f+mFar,68.f+14.f*since,15.f,ink%(1.f-.5f*since),LLFontGL::HCENTER);
            mPen.box(1430.f+mFar,26.f,1.f,20.f,ink%.4f);
        }
        for(const F32 x:{1478.f,1526.f})mPen.box(x+mFar,26.f,1.f,20.f,ink%.4f);
        const bool voice=LLVoiceClient::getInstance()->voiceEnabled();
        const auto sign=[&](Mark mark,F32 x,S32 id,F32 on){mPen.icon(mark,x+mFar,s.y,.85f+.12f*mHover[id].x-(mDown==id?.08f:0.f),ink%on,1.65f);};
        sign(voice?Mark::Mic:Mark::Off,1454.f,Talk,voice?1.f:.62f);
        sign(Mark::Note,1502.f,Volume,1.f);
        sign(Mark::Bell,1552.f,Alerts,1.f);
    }
    if(const Shape s=shape(2);s.w>0.f)mPen.icon(Mark::Mail,s.x-s.w+26.f,s.y,.8f,ink,1.6f);
    const Shape take=shape(3);
    mPen.text(leaking()?"Give colours back":mDrop?"Put the drop back":"Take the drop",take.x,take.y+.5f,14.5f,ink,LLFontGL::HCENTER,true,2.f*take.w-24.f);
    if(const Shape s=shape(4);s.w>0.f)mPen.text("Style Match",s.x,s.y+.5f,14.5f,ink,LLFontGL::HCENTER);
}
void Hud::drawBeads()
{
    for(S32 i=0;i<S32(mBeads.size());++i)
    {
        if(mHot!=Pearl+i && !(mButton[Pearl+i]->getVisible() && mButton[Pearl+i]->hasFocus()))continue;
        const Spot p=bead(i);
        chip(p.x,p.y-46.f,colorName(mBeads[i].c),hex(mBeads[i].c),mBeads[i].c);
    }
}

// ---------------------------------------------------------------- the window
void Hud::drawPane()
{
    if(mPane.x<.01f)return;
    const F32 seen=ramp(.72f,.98f,mPane.x);
    mPen.start(mUnit,F32(mH),mPanelX,mPanelY);
    if(!glass())
    {
        Hold hold(mPen);
        const F32 e=unit(mPane.x);
        mPen.fade(ramp(.05f,.6f,e));
        mPen.translate(.5f*PW,.5f*PH);mPen.scale(.7f+.3f*e);mPen.translate(-.5f*PW,-.5f*PH);
        slab(0.f,0.f,PW,PH,34.f,.5f,wet(mPig));
    }
    if(seen>.01f)
    {
        Hold hold(mPen);
        mPen.fade(seen);
        const F32 s=mixed(.94f,1.f,llmin(1.03f,mPane.x));
        mPen.translate(.5f*PW,.5f*PH);mPen.scale(s);mPen.translate(-.5f*PW,-.5f*PH);
        mPen.text(mSetup?"Chroma":"Style Match",26.f,34.f,21.f,ink,LLFontGL::LEFT,false);
        mPen.icon(Mark::X,PW-36.f,34.f,1.f+.2f*mHover[Close].x,ink,1.6f);
        mPen.icon(mSetup?Mark::Undo:Mark::Gear,PW-72.f,34.f,.92f+.14f*mHover[Gear].x,ink%.9f,1.5f);
        mPen.box(26.f,54.f,PW-52.f,1.f,ink%.28f);
        mPen.fade(ramp(0.f,1.f,mTurn));
        if(mTurn<1.f)mPen.translate(0.f,8.f*(1.f-mTurn));
        if(mSetup)drawSettings();
        else drawMatches();
    }
    mPen.finish();
}
void Hud::drawMatches()
{
    const S32 have=S32(mBeads.size());
    for(S32 i=0;i<5;++i)
    {
        const LLColor4 c=wet(tone(i));
        const F32 heat=unit(mHover[Swatch+i].x),x=54.4f+60.8f*i,y=89.f,r=22.f+2.f*heat-(mDown==Swatch+i?3.f:0.f);
        Hold hold(mPen);
        mPen.translate(x,y);mPen.rotate(.45f);
        if(mChosen==i)
            mPen.stroke(40,[&](S32 j){const F32 a=F_TWO_PI*j/40.f;return Spot{(.92f*r+4.f)*std::cos(a),(1.08f*r+4.f)*std::sin(a)};},1.6f,ink,true);
        const LLColor4 light(unit(1.7f*c.mV[0]+.12f),unit(1.7f*c.mV[1]+.12f),unit(1.7f*c.mV[2]+.12f),1.f),deep(.45f*c.mV[0],.45f*c.mV[1],.45f*c.mV[2],1.f);
        // A ball of glass: bright where the light comes in, deep at the rim.
        mPen.oval(0.f,0.f,.92f*r,1.08f*r,deep);
        mPen.oval(-.05f*r,-.06f*r,.80f*r,.94f*r,mix(deep,c,.62f));
        mPen.oval(-.09f*r,-.12f*r,.66f*r,.78f*r,c);
        mPen.shade(-.24f*r,-.36f*r,.62f*r,.62f*r,light,.85f);
        mPen.rotate(-1.05f);
        mPen.oval(-.05f*r,-.60f*r,.23f*r,.11f*r,ink,.78f);
    }
    const S32 low=mChosen<have?mChosen:None;
    mPen.text(low!=None?"Taken from the world":have?"Goes well with it":"From your colour",26.f,132.f,13.5f,silver,LLFontGL::LEFT,false,140.f);
    mPen.text(filters[llclamp(mFilter,0,3)],PW-40.f,132.f,13.5f,mix(silver,ink,mHover[Filter].x),LLFontGL::RIGHT,false,122.f);
    mPen.stroke(3,[&](S32 i){return Spot{PW-34.f+4.f*i,(i==1?134.5f:130.5f)+1.5f*mHover[Filter].x};},1.5f,mix(silver,ink,mHover[Filter].x));

    S32 seen=0;
    for(S32 i=0;i<4;++i)
    {
        const S32 at=4*mPage+i;
        if(mBox[Card+i].isEmpty() || mMatches.id(at).isNull())continue;
        ++seen;
        const F32 heat=unit(mHover[Card+i].x),x=24.f+158.f*(i%2),y=150.f+118.f*(i/2);
        mPen.round(x,y,146.f,86.f,14.f,rgb(0xd6d6de)%.94f,rgb(0x9696a2)%.94f);
        {
            Hold hold(mPen);
            mPen.translate(x+73.f,y+43.f);mPen.scale(1.f+.07f*heat-(mDown==Card+i?.05f:0.f));
            const Spot a=mPen.at(-58.f,-37.f),b=mPen.at(58.f,37.f);
            if(mPen.faded()>.9f)
            {
                // Its own picture, or a hanger until that has come.
                const LLRect box(ll_round(a.x),ll_round(a.y),ll_round(b.x),ll_round(b.y));
                const bool drawn=mMatches.draw(at,box);
                mPen.again();
                if(!drawn)mPen.icon(Mark::Coat,0.f,0.f,1.5f,rgb(0x3c3c46)%.6f,1.3f);
            }
        }
        if(heat>.02f)frame(x+1.f,y+1.f,144.f,84.f,13.f,2.f,ink%(.85f*heat));
        mPen.text(shortened(mMatches.name(at),13.f,140.f),x+73.f,y+99.f,13.f,ink,LLFontGL::HCENTER,false);
    }
    if(!seen)
    {
        // Still looking: the drop turns.
        pose(1,mMotion?5.f*mT:0.f,.5f*PW,236.f,64.f,.9f);
        const std::string words=mMatches.status();
        mPen.text(words.empty()?std::string("Looking through your inventory"):words,.5f*PW,292.f,14.f,ink,LLFontGL::HCENTER,false,PW-56.f);
    }
    for(S32 i=0;i<2;++i)
    {
        const S32 id=i?More:Apply;
        if(mBox[id].isEmpty())continue;
        const F32 heat=unit(mHover[id].x),w=146.f;
        Hold hold(mPen);
        mPen.translate(97.f+158.f*i,404.f);mPen.scale(1.f+.02f*heat-(mDown==id?.04f:0.f));
        if(!i)
        {
            mPen.round(-.5f*w,-18.f,w,36.f,18.f,ink,rgb(0xd4d4dd));
            mPen.wash(-.5f*w+16.f,0.f,w-32.f,14.f,rgb(0xcfcfd8)%.7f,rgb(0xf4f4f8)%.7f);
        }
        else {mPen.round(-.5f*w,-18.f,w,36.f,18.f,ink%(.10f+.14f*heat));frame(-.5f*w,-18.f,w,36.f,18.f,1.f,ink%.4f);}
        mPen.text(i?llformat("More   %d / %d",mPage+1,pages()):std::string("Apply palette"),0.f,.5f,14.f,i?ink:rgb(0x17171c),LLFontGL::HCENTER);
    }
}
void Hud::drawSettings()
{
    const LLColor4 c=wet(mPig);
    const F32 right=PW-28.f;
    for(S32 i=0;i<Count-Choice;++i)
    {
        const S32 id=Choice+i;
        const F32 y=64.f+44.f*i,mid=y+21.5f,heat=unit(mHover[id].x);
        if(heat>.01f)
        {
            // The row fills from below, like everything here.
            mPen.round(16.f,y+42.f-41.f*heat,PW-32.f,41.f*heat,12.f,mix(c,ink,.10f)%(.62f*heat),c%(.28f*heat),true);
        }
        mPen.text(rows[i],26.f,mid,14.5f,ink,LLFontGL::LEFT,true,id==Size?92.f:id==Room?168.f:210.f);
        const S32 flip=id==Motion?0:id==Sound?1:id==World?2:id==Follow?3:None;
        if(flip!=None)
        {
            const F32 on=unit(mSwitch[flip]),x=right-46.f,at=mixed(x+11.f,x+35.f,on);
            mPen.round(x,mid-11.f,46.f,22.f,11.f,ink%.12f);
            if(on>.02f)mPen.round(x+2.f,mid-9.f,llmax(18.f,at-x+7.f),18.f,9.f,mix(c,ink,.25f)%on,mix(c,LLColor4::black,.2f)%on);
            frame(x,mid-11.f,46.f,22.f,11.f,1.f,ink%(.4f+.3f*heat));
            mPen.dot(at,mid,7.5f+.8f*heat,ink);
            continue;
        }
        if(id==Size)
        {
            const F32 x0=(mFrom-mPanelX)/mUnit,x1=(mTo-mPanelX)/mUnit,x=(mSize.handle()-mPanelX)/mUnit;
            mPen.round(x0-10.f,mid-8.f,x1-x0+20.f,16.f,8.f,ink%.12f);
            mPen.round(x0-9.f,mid-7.f,llmax(14.f,x-x0+9.f),14.f,7.f,mix(c,ink,.3f),mix(c,LLColor4::black,.25f));
            frame(x0-10.f,mid-8.f,x1-x0+20.f,16.f,8.f,1.f,ink%.4f);
            pose(0,.09f*x+4.f*mT,x,mid,40.f+5.f*heat);
            mPen.dot(x,mid,9.f,rgb(0x5d5e68));mPen.shade(x-2.5f,mid-3.f,9.f,9.f,ink,.95f);
            mPen.text(mSize.words(),right,mid,13.5f,silver,LLFontGL::RIGHT);
            continue;
        }
        const S32 room=llclamp(gSavedSettings.getS32("AeloChromaRoom"),0,2);
        const std::string value=id==Room?std::string(room==0?"Never":room==1?"When you arrive":"Always"):id==Cherry?std::string("Cherry"):std::string("Open");
        if(id==Cherry){mPen.dot(right-8.f,mid,8.f,rgb(0x981d34));mPen.ring(right-8.f,mid,8.f,1.f,ink%.7f);}
        mPen.text(value,id==Cherry?right-24.f:right,mid,13.5f,mix(silver,ink,heat),LLFontGL::RIGHT,false,130.f);
    }
}

// ---------------------------------------------------------------- in your hand
void Hud::drawHand()
{
    if(mHand.x<6.f)return;
    const F32 x=mMouse.mX/mK,y=(mH-mMouse.mY)/mK;
    if(!glass())orb(x,y,mHand.x,.9f,0.f,wet(mPig),0.f);
    if(!mHint.kind || mAct.on)return;
    mPen.ring(x,y,mHand.x+5.f,1.4f,ink);
    chip(x+(x>wide()-268.f?-112.f:112.f),y-4.f,(mHint.kind==1?"Drink ":"Pour ")+colorName(mHint.c),hex(mHint.c),mHint.c);
}
void Hud::drawNote()
{
    if(mNow>=mUntil || mNote.empty())return;
    const F32 seen=mMotion?ramp(0.f,.18f,F32(mNow-mNoteAt))*ramp(0.f,.35f,F32(mUntil-mNow)):1.f;
    const F32 free=wide()-24.f,w=llmin(free,mPen.measure(mNote,15.f)+48.f),after=mC.x+REACH*mC.z+14.f+.5f*w;
    // Over the pills, and beside the drops when there is room for that.
    const F32 x=llclamp(llmax(799.f+mX,after),.5f*w+12.f,llmax(.5f*w+12.f,wide()-.5f*w-12.f)),y=706.f+mY+8.f*(1.f-seen);
    Hold hold(mPen);
    mPen.fade(seen);
    mPen.shade(x,y+3.f,.6f*w,34.f,LLColor4::black,.5f);
    mPen.round(x-.5f*w,y-19.f,w,38.f,19.f,night%.90f);
    mPen.wash(x-.5f*w+22.f,y+16.f,w-44.f,1.6f,wet(mPig)%.2f,wet(mPig),true);
    frame(x-.5f*w,y-19.f,w,38.f,19.f,1.f,ink%.42f);
    mPen.text(mNote,x,y+.5f,15.f,ink,LLFontGL::HCENTER,true,w-32.f);
}

// ---------------------------------------------------------------- the list of every tool
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    if(!usable())return LLRect();
    const S32 low=ll_round(150.f*mK),from=leftOf(mW,mH),to=rightOf(),left=to-from>=span+24?from+(to-from-span)/2:(mW-span)/2;
    const S32 top_=mH-headerHeight(mW,mH)-14;
    if(left<12 || low+tall>top_)return LLRect();
    const S32 top=llmin(top_,low+tall+(top_-low-tall)/2);
    return LLRect(left,top,left+span,top-tall);
}
void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    // The glass behind it comes with the next picture: see world().
    const F32 x=box.mLeft-14.f,y=mH-box.mTop-10.f,w=box.getWidth()+28.f,h=box.getHeight()+24.f;
    if(mNow-mSheetAt>.2)mSheet.snap(mMotion?0.f:1.f);
    mSheetAt=mNow;mSheetBox=LLRect(ll_round(x),mH-ll_round(y),ll_round(x+w),mH-ll_round(y+h));
    mPen.start(1.f,F32(mH));
    if(!glass())slab(x,y,w,h,30.f,.5f,wet(mPig));
    // Quiet behind the names of the tools.
    else mPen.round(x+8.f,y+8.f,w-16.f,h-16.f,24.f,rgb(0x0d0c11)%.34f);
    mPen.icon(Mark::All,x+36.f,y+31.f,.95f,ink,1.6f);
    mPen.text(title,x+58.f,y+32.f,18.f,ink,LLFontGL::LEFT,false,w-120.f);
    mPen.finish();
}

// ---------------------------------------------------------------- tools somebody added
// More drops of the same glass, budded off the middle. They sit on rings round
// its open side.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(!usable() || !mStood || mPills.x<.6f || overlayOpen())return;
    const F32 cx=mC.x*mK,cy=mH-mC.y*mK;
    const S32 d=llclamp(ll_round(46.f*mC.z*mK),28,52);
    for(S32 ring=0;ring<3 && S32(seats.size())<places;++ring)
    {
        const F32 r=(REACH+12.f)*mC.z*mK+.5f*d+ring*(d+7),step=(d+7)/r;
        for(S32 k=0;S32(seats.size())<places;++k)
        {
            // Straight out first, then one above and one below.
            const F32 a=((k+1)/2)*step*(k%2?1.f:-1.f);
            if(std::abs(a)>1.15f)break;
            const auto seat=centered(ll_round(cx+r*std::cos(a)),ll_round(cy+r*std::sin(a)),d,d);
            bool free=seat.mRight<=mW-8 && seat.mBottom>=ll_round(100.f*mK) && seat.mTop<=mH-ll_round(70.f*mK);
            for(S32 i=0;i<6 && free;++i)
                if(away(i))if(const Spot p=home(i);std::hypot(p.x*mK-seat.getCenterX(),mH-p.y*mK-seat.getCenterY())<48.f*mC.z*mK+.5f*d)free=false;
            if(free)seats.push_back(seat);
        }
    }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph sign,const AeloToolSeat::Face& face)
{
    // It buds off, wobbles like jelly and settles. The colour it carried out
    // drains away, and comes back while you point at it.
    const F32 t=mMotion && AeloToolSeat::arriving(face)?face.age:9.f,fly=face.carried?1.f:ramp(0.f,.5f,t);
    const F32 seen=face.held?.28f:face.open?(face.target?.9f:.45f):1.f,heat=face.target?1.f:unit(face.heat);
    const F32 level=face.open?(face.target?.5f:0.f):unit(.9f*heat+(t<1.8f?1.f-t/1.8f:0.f)+(face.carried?1.f:0.f));
    const F32 d=F32(seat.getWidth()),sway=mMotion && !face.carried?std::sin(1.9f*mT+1.28f*face.rank)*.018f*d:0.f;
    const F32 x=mixed(mC.x*mK,.5f*(seat.mLeft+seat.mRight),fly),y=mixed(mC.y*mK,mH-.5f*(seat.mTop+seat.mBottom),fly)+sway;
    const F32 r=.5f*d*(.35f+.65f*fly)*(1.f+.07f*heat+(t<1.3f?.10f*std::sin(16.f*t)*(1.f-t/1.3f):0.f)-(face.down?.06f:0.f));
    mPen.start(1.f,F32(mH));
    {
        Hold hold(mPen);
        mPen.fade(seen*unit(3.f*fly));
        orb(x,y,r,level,t<1.8f?.5f*std::sin(9.f*t)*(1.f-t/1.8f):0.f,wet(mPig),F32(face.rank));
        if(face.open)mPen.icon(Mark::Plus,x,y,.034f*r*1.3f,ink,1.6f);
        else glyph(sign,x,y,.96f*r,ink);
    }
    mPen.finish();
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mOwner!=gAgentID)return;
    mPen.start(mK,F32(mH));
    if(!mPen.ready()){mPen.finish();return;}
    if(!glass() && (mStood || mBegun))drawPlain();
    drawTools();
    drawPills();
    mPen.finish();
    if(mSay->getVisible())drawChild(mSay);
    drawPane();
    mPen.start(mK,F32(mH));
    drawBeads();
    drawNote();
    drawHand();
    mPen.finish();
}
