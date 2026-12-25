// SPDX-License-Identifier: LGPL-2.1-only
// What CHROMA does: the drops and their necks, the one in your hand, what is
// drunk and poured, the water below, and how it all arrives.

// ---------------------------------------------------------------- colours
LLColor4 Hud::paint(F32 hue,F32 sat,F32 value)
{
    const auto part=[&](F32 n){const F32 k=std::fmod(n+6.f*hue,6.f);return value-value*sat*unit(llmin(k,4.f-k));};
    return LLColor4(part(5.f),part(3.f),part(1.f),1.f);
}
LLColor4 Hud::wet(const LLColor4& c)
{
    const F32 light=.30f*c.mV[0]+.59f*c.mV[1]+.11f*c.mV[2];
    return light<.07f?mix(c,rgb(0x9298aa),.5f*(1.f-light/.07f)):c;
}
// The swatches: what is in the glass, and quiet neighbours of your colour.
LLColor4 Hud::tone(S32 swatch,bool exact) const
{
    const S32 have=S32(mBeads.size());
    if(swatch<have)return exact?mBeads[swatch].exact:mBeads[swatch].c;
    const LLColor4& base=mPigTo;
    const F32 peak=llmax(.01f,llmax(base.mV[0],llmax(base.mV[1],base.mV[2])));
    switch(have?1+swatch-have:swatch)
    {
        case 0:return base;
        case 1:return peak>.92f?mix(base,LLColor4::white,.32f):mix(LLColor4(base.mV[0]/peak,base.mV[1]/peak,base.mV[2]/peak,1.f),LLColor4::white,.055f);
        case 2:return mix(base,rgb(0x251d1b),.68f);
        case 3:return mix(base,rgb(0x0c0d11),.93f);
        default:return mix(base,rgb(0xe8e7ec),.94f);
    }
}
Hud::Found Hud::judge(const AeloTrio::Taste& t) const
{
    Found f;
    f.kind=1;
    if(!t.strong)
    {
        // Ash, white and black have no hue to take out of the world.
        f.plain=true;f.c=f.exact=LLColor4(t.plain[0],t.plain[1],t.plain[2],1.f);
        return f;
    }
    f.slot=slotFor(t.hsv[0]);
    if(f.slot!=None && !mSlots[f.slot].dyed){f.kind=2;f.c=f.exact=mPigTo;return f;}
    // In the glass a colour is as strong as light makes it.
    f.c=f.slot!=None?mSlots[f.slot].dye:paint(t.hsv[0],llmax(.80f,t.hsv[1]),llclamp(1.35f*t.hsv[2],.60f,.90f));
    f.exact=f.slot!=None?f.c:paint(t.hsv[0],t.hsv[1],t.hsv[2]);
    return f;
}
void Hud::colour(const LLColor4& c)
{
    mPigTo=mKnown=c;
    mLevel.hit(3.f);
    if(mFollow){mFollow=false;gSavedSettings.setBOOL("AeloChromaFollow",false);mOutfit.clear();}
    AurexaThemePalette::setChromaColor(c);
}
void Hud::readBeads()
{
    mBeads.clear();
    const LLSD values=gSavedSettings.getLLSD("AeloChromaPearls");
    if(!values.isArray())return;
    for(S32 i=0;i<S32(values.size()) && mBeads.size()<5;++i)
    {
        Bead b;
        b.c=b.exact=rgb(U32(llclamp(values[i].asInteger(),0,0xFFFFFF)));
        b.r.to=17.f;b.age=++mAges;
        if(same(b.c,mPigTo))b.on.snap(1.f);
        mBeads.push_back(b);
    }
}
void Hud::saveBeads() const
{
    LLSD values=LLSD::emptyArray();
    for(const auto& b:mBeads)
        values.append(S32(ll_round(unit(b.c.mV[0])*255.f)<<16|ll_round(unit(b.c.mV[1])*255.f)<<8|ll_round(unit(b.c.mV[2])*255.f)));
    gSavedSettings.setLLSD("AeloChromaPearls",values);
}
// Five fit into the pool. After that the one that has been there longest goes.
void Hud::addBead(const LLColor4& c,const LLColor4& exact)
{
    S32 at=None;
    for(S32 i=0;i<S32(mBeads.size());++i)if(same(mBeads[i].c,c))at=i;
    if(at==None)
    {
        Bead b;
        b.c=c;b.r.to=17.f;
        if(mBeads.size()<5){at=S32(mBeads.size());mBeads.push_back(b);}
        else
        {
            at=0;
            for(S32 i=1;i<5;++i)if(mBeads[i].age<mBeads[at].age)at=i;
            mBeads[at]=b;
        }
        mLater.in(mClock,.25f,[this,at]{stir(bead(at).x,-7.f);});
    }
    mBeads[at].exact=exact;mBeads[at].age=++mAges;
    for(S32 i=0;i<S32(mBeads.size());++i)mBeads[i].on.to=i==at?1.f:0.f;
    mChosen=at;mPage=0;
    saveBeads();
}
void Hud::choose(S32 i)
{
    if(i<0 || i>=S32(mBeads.size()))return;
    for(S32 j=0;j<S32(mBeads.size());++j)mBeads[j].on.to=j==i?1.f:0.f;
    mChosen=i;mPage=0;
    colour(mBeads[i].c);
    for(auto& t:mTool)t.tilt.hit(any(-5.f,5.f));
    sound("pearl",i);stir(bead(i).x,5.f);
    mSpinAt=mClock;
}
// The middle drop comes along with the pointer, or goes back into its place.
void Hud::take(bool on)
{
    if(mDrop==on)return;
    mDrop=on;mHint=Found();mWant=false;
    mLevel.hit(-3.f);mCore.hit(-3.f);mSpinAt=mClock;
    sound(on?"take":"put");
    if(on && !setting("AeloChromaSeen"))hint(setting("AeloChromaWorld")?"Click a colour to drink it. Click something grey to pour one in.":"Click a colour to drink it",6.f);
}
void Hud::pick(F32 x,F32 y)
{
    if(mAct.on || !gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE)return;
    const auto& t=AeloTrio::tasted();
    if(glass() && mHint.kind && mNow-mTastedAt<.4 && apart(t.x,t.y,x,y)<5.f){act(judge(t),x,y);return;}
    // Ask for exactly this spot. It takes a frame or three.
    mWant=true;mWantX=x;mWantY=y;mWantTill=mNow+1.;
    if(!glass()){picker=getHandle();requested=true;}
}
void Hud::taste()
{
    const auto& t=AeloTrio::tasted();
    if(mWant)
    {
        if(t.count!=mTastes && apart(t.x,t.y,mWantX,mWantY)<1.f){mWant=false;act(judge(t),t.x,t.y);}
        else if(mNow>mWantTill){mWant=false;hint("Please pick again");}
        else if(glass())AeloTrio::taste(mWantX,mWantY);
    }
    else if(mDrop && !mAct.on && glass() && mHot==None && !mCovered)
    {
        if(t.count!=mTastes){mHint=judge(t);mTastedAt=mNow;}
        if(mNow>=mNextTaste){AeloTrio::taste(mMouse.mX/mK,(mH-mMouse.mY)/mK);mNextTaste=mNow+.05;}
    }
    if(mNow-mTastedAt>.4 || mHot!=None)mHint=Found();
    mTastes=t.count;
}
void Hud::act(const Found& what,F32 x,F32 y)
{
    if(!what.kind || mAct.on)return;
    if(what.kind==2)pour(what,x,y);
    else drink(what,x,y);
}
// It runs out of everything in the world that has it, and into your glass.
void Hud::drink(const Found& what,F32 x,F32 y)
{
    const LLColor4 c=what.c,exact=what.exact;
    if(what.slot!=None){auto& s=mSlots[what.slot];s.again=true;s.dv=-900.f;}
    else if(!what.plain && setting("AeloChromaWorld") && glass())
    {
        if(mSlots.size()>=5){hint("The glass is full. Give the colours back first.",4.f);sound("none");return;}
        if(mSlots.empty())mHome=mPigTo;
        Slot s;
        F32 sat=0.f,light=0.f;
        exact.calcHSL(&s.hue,&sat,&light);
        // Reds and skin are close to each other: take less around them.
        s.width=s.hue>.93f || s.hue<.14f?.05f:.075f;
        s.x=x;s.y=y;s.from=mClock+.12f;
        mSlots.push_back(s);
    }
    hint(colorName(c)+"   "+hex(c)+(setting("AeloChromaSeen")?"":"   ·   Only on your screen"),setting("AeloChromaSeen")?2.8f:5.f);
    gSavedSettings.setBOOL("AeloChromaSeen",true);
    sound("drink");
    if(!mMotion){colour(c);addBead(c,exact);return;}
    mAct={true,false,mClock,x,y,c};
    mHand.hit(60.f);
    mLater.in(mClock,.45f,[this,c]{colour(c);});
    mLater.in(mClock,.50f,[this]{mLevel.to=.98f;mLevel.hit(4.f);});
    for(S32 i=0;i<6;++i)mLater.in(mClock,.8f+.07f*i,[this,i]{auto& t=mTool[i];t.fill.to=1.f;t.level.to=.55f;t.level.hit(2.f);});
    mLater.in(mClock,1.7f,[this,c,exact]
    {
        bool have=false;
        for(const auto& b:mBeads)have=have || same(b.c,c);
        if(have)addBead(c,exact);
        else mFall={true,mC.x+4.f,mC.y+50.f*mC.z,13.f,60.f,c,exact,Keep};
        for(auto& t:mTool){t.level.to=.16f;t.fill.to=.45f;}
    });
    mLater.in(mClock,1.9f,[this]{mAct.on=false;});
}
// What has lost its colour takes the one in your glass.
void Hud::pour(const Found& what,F32 x,F32 y)
{
    if(what.slot<0 || what.slot>=S32(mSlots.size()))return;
    const S32 at=what.slot;
    auto& s=mSlots[at];
    s.dye=mPigTo;s.dyed=true;s.again=false;s.dv=0.f;s.x=x;s.y=y;
    const std::string was=colorName(paint(s.hue,.85f,.75f));
    hint("Everything that was "+was+" is "+colorName(mPigTo)+" now",3.4f);
    sound("pour");
    if(!mMotion){s.dr=9000.f;return;}
    s.dr=.01f;s.r=llmax(s.r,2600.f);
    mAct={true,true,mClock,x,y,mPigTo};
    mLevel.to=.3f;mLevel.hit(-4.f);
    mLater.in(mClock,.55f,[this,at]{if(at<S32(mSlots.size()))mSlots[at].dv=140.f;sound("land");});
    mLater.in(mClock,1.5f,[this]{mLevel.to=.86f;});
    mLater.in(mClock,1.9f,[this]{mAct.on=false;});
}
void Hud::giveBack()
{
    if(mAct.on)return;
    if(mSlots.empty()){hint("Every colour is in its place");sound("none");return;}
    sound("home");hint("Every colour goes home");
    const auto done=[this]{mSlots.clear();colour(mHome);mLevel.to=.9f;};
    const auto gone=[this]{mBeads.clear();mChosen=mPage=0;saveBeads();};
    if(!mMotion){gone();done();return;}
    for(auto& s:mSlots){s.home=true;s.r=llmin(s.r,1900.f);s.v=-200.f;s.dv=-1200.f;s.dr=llmin(s.dr,1700.f);}
    for(S32 i=0;i<S32(mBeads.size());++i){mBeads[i].r.to=0.f;mLater.in(mClock,.1f*i,[this,x=bead(i).x]{stir(x,-11.f,40.f);});}
    mLater.in(mClock,.7f,gone);
    mLater.in(mClock,1.6f,done);
}

// ---------------------------------------------------------------- the water
F32 Hud::surface(F32 x) const
{
    const F32 f=unit(x/llmax(1.f,wide()))*(WAVES-1);
    const S32 i=llmin(WAVES-2,S32(f));
    return pool()+mixed(mWave[i],mWave[i+1],f-i);
}
void Hud::stir(F32 x,F32 push,F32 width)
{
    if(!mMotion)return;
    const F32 step=wide()/(WAVES-1);
    width=llmax(width,1.3f*step);
    for(S32 i=0;i<WAVES;++i)
        if(const F32 u=(i*step-x)/width;std::abs(u)<3.f)mPush[i]+=60.f*push*std::exp(-u*u);
}
void Hud::drops(const Spot& from,S32 count,const LLColor4& c,F32 force)
{
    if(!mMotion)return;
    for(S32 i=0;i<count && mSplash.size()<12;++i)
        mSplash.push_back({from.x,from.y,any(-160.f,160.f)*force,any(-330.f,-120.f)*force,any(3.5f,7.f),c});
}
// From the world to the glass, or back: a ribbon with a head and a tail.
void Hud::ribbon(std::array<Spot,15>& at,std::array<F32,15>& r) const
{
    const F32 q=mClock-mAct.at;
    const Spot world{mAct.x,mAct.y},a=mAct.pour?Spot{mC.x,mC.y-20.f*mC.z}:world,b=mAct.pour?world:Spot{mC.x,mC.y-10.f*mC.z};
    const F32 l=apart(a.x,a.y,b.x,b.y),head=q/.62f,tail=(q-1.25f)/.6f;
    const Spot m{.5f*(a.x+b.x),llmin(a.y,b.y)-40.f-.16f*l};
    for(S32 i=0;i<15;++i)
    {
        const F32 u=i/14.f,o=1.f-u,w=std::sin(9.f*u-9.f*mT)*7.f*std::sin(F_PI*u);
        at[i]={o*o*a.x+2.f*u*o*m.x+u*u*b.x+.5f*w,o*o*a.y+2.f*u*o*m.y+u*u*b.y+w};
        r[i]=llmax(0.f,(7.5f+3.2f*std::sin(17.f*u-15.f*mT))*ramp(0.f,.12f,head-u)*ramp(0.f,.12f,u-tail+.02f)*(1.15f-.35f*std::sin(F_PI*u)));
    }
}

// ---------------------------------------------------------------- the arrival
// The world has no colour yet. Then one drop falls.
void Hud::arrive()
{
    mArriving=true;mBegun=false;mAge=0.f;
}
void Hud::begin()
{
    mBegun=true;
    mLight=0.f;mWash=0.f;mWashX=mC.x;mWashY=pool();
    mLater.in(mClock,.9f,[this]{mFall={true,mC.x,-40.f,30.f,240.f,mPigTo,mPigTo,Arrive};});
    for(S32 i=0;i<6;++i)mLater.in(mClock,2.35f+.16f*i,[this,i]
    {
        auto& t=mTool[i];
        t.on=true;t.neck.to=11.f;t.r.v=160.f;t.level.hit(4.f);
        sound("press",i);
    });
    mLater.in(mClock,3.1f,[this]{mPills.to=1.f;sound("glass");});
    mLater.in(mClock,4.4f,[this]{mArriving=false;if(!setting("AeloChromaSeen"))hint("Click the drop in the middle and take it along",6.f);});
}
void Hud::finish()
{
    if(mArriving)mLater.clear();
    mArriving=mBegun=mWashing=false;mStood=true;
    if(mFall.then==Arrive)mFall.on=false;
    mWash=4000.f;mPills.to=1.f;mLevel.to=.9f;
    for(auto& t:mTool)t.on=true;
    if(!mMotion)
    {
        mLight=1.f;mPills.snap(1.f);mLevel.snap(.9f);mCore.snap(1.f);mPig=mPigTo;
        for(auto& t:mTool)t.born=1.f;
    }
}
void Hud::follow(F32 dt)
{
    mClock+=dt;mBadge+=dt;
    if(mMotion){mT+=dt;if(mT>7200.f)mT-=7200.f;mFace+=.35f*dt;if(mFace>1600.f)mFace-=1600.f;}
    if(mArriving && !mBegun)
    {
        // Not before the glass and its paintings are there.
        mAge+=dt;
        const auto there=AeloTrio::ready(AeloTrio::CHROMA);
        if(usable() && there==AeloTrio::Ready::Yes)begin();
        else if(mAge>3.f || (usable() && there==AeloTrio::Ready::No))finish();
    }
    mLater.run(mClock);

    const S32 at=mHot>=Drops && mHot<Brand?mHot-Drops:None;
    for(S32 i=0;i<6;++i)
    {
        auto& t=mTool[i];
        const bool lit=at==i || (mButton[Drops+i]->getVisible() && mButton[Drops+i]->hasFocus()),chat=tools[i]==Chat && mNews.unread>0,held=mGrab==Drops+i && mPulled;
        if(lit && !t.was && t.on && !mArriving){sound("focus",i);t.r.hit(30.f);t.tilt.hit(3.f);}
        t.was=lit;
        t.heat.to=lit?1.f:0.f;t.r.to=t.on?lit?49.f:43.f:0.f;
        // Point at one and it fills. Somebody who wrote to you fills Chat.
        if(!mAct.on)
        {
            t.level.to=lit?.92f:chat?.42f:t.open?.24f:0.f;
            t.fill.to=lit?1.f:chat?.8f:.32f;
        }
        if(!held)t.neck.to=!t.on || away(i)?0.f:lit?14.f:10.5f;
        for(auto* s:{&t.x,&t.y,&t.r,&t.level,&t.heat,&t.neck,&t.fill,&t.tilt})s->go(dt,mMotion);
        t.tilt.to=0.f;
        if(t.on)t.born=mMotion?mixed(t.born,1.f,1.f-std::exp(-9.f*dt)):1.f;
    }
    if(const auto now=AurexaThemePalette::chromaColor();!same(now,mKnown))mPigTo=mKnown=now; // somebody else has changed it
    const F32 ease=mMotion?1.f-std::exp(-3.4f*dt):1.f;
    for(S32 k=0;k<3;++k)mPig.mV[k]=mixed(mPig.mV[k],mPigTo.mV[k],ease);
    mPig.mV[3]=1.f;
    mCore.to=mStood?mHot==Core?1.07f:1.f:0.f;
    const bool over=mHot!=None && mHot!=Pool;
    mHand.to=mDrop && !over && !mCovered?mHint.kind?16.f:14.f:0.f;
    for(auto* s:{&mCore,&mLevel,&mTilt,&mHand,&mPills,&mPane,&mSheet})s->go(dt,mMotion);
    mTurn=mMotion?unit(mTurn+5.f*dt):1.f;
    for(auto& b:mBeads){b.r.go(dt,mMotion);b.on.go(dt,mMotion);}

    const size_t typed=mSay->getText().size();
    if(typed!=mTyped){mPill[2].tilt.hit(typed>mTyped?1.4f:-1.4f);mPill[2].level.hit(typed>mTyped?.6f:-.6f);mTyped=typed;}
    const F32 voice=mTalking || LLVoiceClient::getInstance()->voiceEnabled()?unit(3.f*LLVoiceClient::getInstance()->getCurrentPower(gAgentID)):0.f;
    const bool purse=mHot==Purse || mHot==Talk || mHot==Volume || mHot==Alerts;
    const F32 levels[]={mHot==Region?.9f:0.f,mTalking || voice>.02f?.28f+.66f*voice:purse?.9f:0.f,mSay->hasFocus()?.16f+.3f*unit(typed/160.f):mHot==Say?.5f:0.f,mHot==Take?.9f:mDrop?.2f:0.f,mHot==Match?.9f:mOpen && !mSetup?.3f:0.f};
    for(S32 i=0;i<5;++i){mPill[i].level.to=levels[i];mPill[i].level.go(dt,mMotion);mPill[i].tilt.go(dt,mMotion);}
    // As wide as the name of this place needs, and there is room for.
    const F32 half=.5f*wide(),free=llmin(190.f,half-(wide()<724.f?66.f:250.f),half-(wide()<804.f?176.f:280.f));
    mWay+=(llclamp(57.f+.5f*mPen.measure(mNews.place,15.f),100.f,llmax(100.f,free))-mWay)*(mMotion && mStood?1.f-std::exp(-6.f*dt):1.f);
    flow(dt);
}
// Everything that runs, falls and spreads.
void Hud::flow(F32 dt)
{
    mLight=mMotion?mixed(mLight,1.f,1.f-std::exp(-2.5f*dt)):1.f;
    if(mLight>.997f)mLight=1.f;
    if(mWashing){mWash+=dt*(500.f+1.4f*mWash);if(mWash>3200.f){mWash=4000.f;mWashing=false;}}
    const F32 reach=llmax(2700.f,std::hypot(wide(),high())+300.f);
    for(auto& s:mSlots)
    {
        if(!mMotion){s.r=reach;s.dr=s.dyed && !s.again?reach:0.f;if(s.again){s.dyed=s.again=false;}continue;}
        s.v=(s.home?-1.f:1.f)*llmin(2400.f,std::abs(s.v)+1500.f*dt);
        if(mClock>s.from)s.r=llclamp(s.r+s.v*dt,0.f,reach);
        if(!s.dyed)continue;
        if(s.dv!=0.f)
        {
            s.dv+=(s.dv>0.f?1700.f:-1700.f)*dt;
            if(s.again)s.dr=llmin(s.dr,1900.f);
            s.dr=llclamp(s.dr+s.dv*dt,0.f,reach);
        }
        if(s.dr<=0.f && s.dv<0.f){s.dyed=s.again=false;s.dv=0.f;}
    }
    if(mFall.on)
    {
        auto& p=mFall;
        p.v+=1500.f*dt;p.y+=p.v*dt;
        if(const F32 low=surface(p.x);p.y>low)
        {
            const Fall f=p;
            p.on=false;
            stir(f.x,1.3f*f.r,40.f);drops({f.x,low-4.f},f.then==Arrive?0:4,f.c);
            if(f.then==Keep){sound("land");addBead(f.c,f.exact);}
            else if(f.then==Arrive)
            {
                mWashX=f.x;mWashY=low;mWash=1.f;mWashing=true;
                stir(f.x,26.f,60.f);drops({f.x,low-10.f},5,f.c,1.5f);
                sound("fall");
                mLater.in(mClock,.45f,[this]{mStood=true;mLevel.to=.9f;mLevel.hit(3.f);sound("grow");});
            }
            else sound("land");
        }
    }
    for(size_t i=0;i<mSplash.size();)
    {
        auto& s=mSplash[i];
        s.vy+=1100.f*dt;s.x+=s.vx*dt;s.y+=s.vy*dt;
        if(s.y>surface(s.x)+4.f){stir(s.x,.5f*s.r,20.f);sound("ripple",S32(any(0.f,2.99f)));mSplash.erase(mSplash.begin()+S32(i));}
        else ++i;
    }
    mRise=mixed(mRise,4.f*mBeads.size(),mMotion?1.f-std::exp(-2.f*dt):1.f);
    if(!mMotion){mWave.fill(0.f);mPush.fill(0.f);mSplash.clear();return;}
    // One long string of water.
    const F32 step=wide()/(WAVES-1),pull=420.f*(10.f/step)*(10.f/step);
    const S32 steps=llclamp(llceil(dt*std::sqrt(pull)*1.6f),1,12);
    const F32 h=dt/steps,calm=std::exp(-1.5f*h);
    for(S32 n=0;n<steps;++n)
    {
        for(S32 i=0;i<WAVES;++i)
            mPush[i]=calm*(mPush[i]+((mWave[llmax(0,i-1)]+mWave[llmin(WAVES-1,i+1)]-2.f*mWave[i])*pull-5.f*mWave[i])*h);
        for(S32 i=0;i<WAVES;++i)mWave[i]=llclamp(mWave[i]+mPush[i]*h,-30.f,22.f);
    }
}
// A window comes out of the glass and goes back into the water.
void Hud::windows(bool first)
{
    bool came=false,went=false;
    for(S32 i=0;i<6;++i)
    {
        if(tools[i]==ToolCount)continue;
        const bool now=shown(tools[i]);
        if(now!=mTool[i].open && !first)
        {
            came=came || now;went=went || !now;
            F32 x=.5f*wide();
            if(const auto* w=LLFloaterReg::findInstance(registry(tools[i])))x=llclamp(w->getRect().getCenterX()/mK,0.f,wide());
            stir(x,now?-2.f:9.f,now?30.f:40.f);
        }
        mTool[i].open=now;
    }
    if(first || mArriving)return;
    if(came)sound("open");
    else if(went)sound("close");
}
// Rain outside the window, and a slow chord on glasses. For a while after you
// arrive and while you hold the drop, or always, or never.
void Hud::hum()
{
    const S32 room=gSavedSettings.getS32("AeloChromaRoom");
    const bool music=LLViewerMedia::getInstance()->isParcelAudioPlaying() && !setting("MuteMusic");
    const bool on=room>1 || (room==1 && !music && (mDrop || mNow-mSince<150.));
    const F32 gains[]={on?.8f:0.f,on?.55f:0.f};
    AeloTrioHum::play("chroma",2,gains);
}

// ---------------------------------------------------------------- where everything is
Hud::Row Hud::row() const
{
    Row r;
    const F32 room=204.f;       // for five beads beside it
    if(wide()<940.f)r.matchHalf=0.f;
    const F32 rest=16.f+224.f+(r.matchHalf>0.f?16.f+2.f*r.matchHalf:0.f);
    r.sayHalf=llmin(140.f,.5f*(wide()-24.f-room-rest));
    if(r.sayHalf<56.f)r.sayHalf=0.f;
    const F32 total=rest+2.f*r.sayHalf;
    const F32 from=llmax(12.f,llmin(802.f+mX-.5f*total,wide()-room-total));
    r.say=from+r.sayHalf;
    r.take=from+2.f*r.sayHalf+16.f+112.f;
    r.match=r.take+112.f+16.f+r.matchHalf;
    r.bead=from+total+38.f;
    r.step=llclamp((wide()-28.f-r.bead)/4.f,26.f,66.f);
    return r;
}
Hud::Shape Hud::shape(S32 pill) const
{
    const auto r=row();
    const bool tight=wide()<804.f;
    switch(pill)
    {
        case 0:return {799.f+mX,36.f,mWay};
        case 1:return tight?Shape{1506.f+mFar,36.f,76.f}:Shape{1454.f+mFar,36.f,128.f};
        case 2:return {r.say,764.f+mY,r.sayHalf};
        case 3:return {r.take,764.f+mY,112.f};
        default:return {r.match,764.f+mY,r.matchHalf};
    }
}
S32 Hud::hit(S32 px,S32 py) const
{
    if(!usable())return None;
    if(mPane.x>.72f && mOpen)
    {
        for(S32 i=Close;i<Count;++i)if(!mBox[i].isEmpty() && mBox[i].pointInRect(px,py))return i;
        if(on(0.f,0.f,PW,PH).pointInRect(px,py))return Pane;
    }
    const F32 x=px/mK,y=(mH-py)/mK;
    for(S32 i=0;i<S32(mBeads.size());++i)if(const Spot p=bead(i);mBeads[i].r.to>0.f && apart(x,y,p.x,p.y)<llmin(22.f,.5f*row().step+1.f))return Pearl+i;
    if(mStood && apart(x,y,mC.x,mC.y)<54.f*mC.z)return Core;
    for(S32 i=0;i<6;++i)if(const Spot p=spot(i);mTool[i].on && apart(x,y,p.x,p.y)<46.f*mC.z)return Drops+i;
    if(mPills.x>.6f)
    {
        for(const S32 i:{S32(Talk),S32(Volume),S32(Alerts),S32(Purse),S32(Region),S32(Say),S32(Take),S32(Match),S32(Brand)})
            if(!mBox[i].isEmpty() && mBox[i].pointInRect(px,py))return i;
    }
    return y>surface(x)-4.f?S32(Pool):S32(None);
}
void Hud::layout()
{
    mBox={};
    // The window has a size of its own: see SignatureSize::Line.
    const F32 p=llclamp(mSize.sheet>0.f?mSize.sheet:mK,.5f,1.5f),u=mUnit=llclamp(llmin(p,(mH-20.f)/PH),.70f,1.25f);
    mPanelX=llmax(4.f,llmin(mW-34.f*mK-PW*u,mW-PW*u-8.f));mPanelY=llmax(4.f,llmin(84.f*mK,mH-PH*u-8.f));
    mFrom=mPanelX+126.f*u;mTo=mPanelX+(PW-92.f)*u;
    mSize.run(mFrom,mTo);
    const bool here=usable();
    if(here)
    {
        const auto box=[&](F32 x,F32 y,F32 w,F32 h){return LLRect(ll_round((x-w)*mK),mH-ll_round((y-h)*mK),ll_round((x+w)*mK),mH-ll_round((y+h)*mK));};
        if(mStood)mBox[Core]=box(mC.x,mC.y,48.f*mC.z,48.f*mC.z);
        for(S32 i=0;i<6;++i)if(const Spot q=spot(i);mTool[i].on && mTool[i].born>.5f)mBox[Drops+i]=box(q.x,q.y,40.f*mC.z,40.f*mC.z);
        for(S32 i=0;i<S32(mBeads.size());++i)if(mBeads[i].r.to>0.f){const Spot q=bead(i);mBox[Pearl+i]=box(q.x,q.y,llmin(18.f,.5f*row().step),18.f);}
        if(mPills.x>.6f)
        {
            mBox[Brand]=wide()<724.f?box(34.f,37.f,24.f,24.f):box(124.f,37.f,116.f,24.f);
            const auto of=[&](S32 i){const Shape s=shape(i);return s.w>0.f?box(s.x,s.y,s.w,s.h+2.f):LLRect();};
            mBox[Region]=of(0);
            const Shape s=shape(1);
            if(s.w>100.f)mBox[Purse]=box(1378.f+mFar,36.f,52.f,22.f);
            mBox[Talk]=box(1454.f+mFar,36.f,23.f,22.f);mBox[Volume]=box(1502.f+mFar,36.f,23.f,22.f);mBox[Alerts]=box(1552.f+mFar,36.f,25.f,22.f);
            mBox[Say]=of(2);mBox[Take]=of(3);mBox[Match]=of(4);
        }
        if(mOpen)
        {
            mBox[Close]=on(PW-52.f,18.f,32.f,32.f);mBox[Gear]=on(PW-88.f,18.f,32.f,32.f);
            if(mSetup)for(S32 i=0;i<Count-Choice;++i)mBox[Choice+i]=on(16.f,64.f+44.f*i,PW-32.f,43.f);
            else
            {
                for(S32 i=0;i<5;++i)mBox[Swatch+i]=on(24.f+60.8f*i,58.f,60.8f,62.f);
                mBox[Filter]=on(176.f,118.f,152.f,28.f);
                for(S32 i=0;i<4;++i)if(4*mPage+i<mMatches.size())mBox[Card+i]=on(24.f+158.f*(i%2),150.f+118.f*(i/2),146.f,110.f);
                mBox[Apply]=on(24.f,386.f,146.f,36.f);
                if(pages()>1)mBox[More]=on(182.f,386.f,146.f,36.f);
            }
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButton[i];
        const bool on=!mBox[i].isEmpty() && i!=Say && i!=Drops+2; // the line of text and the viewer's own launcher are there already
        if(b->getVisible()!=on)b->setVisible(on);
        if(on && b->getRect()!=mBox[i])b->setShape(mBox[i]);
    }
    const bool say=here && mPills.x>.6f && !mBox[Say].isEmpty();
    if(say)
    {
        const S32 x=mBox[Say].mLeft+ll_round(44.f*mK),y=mBox[Say].getCenterY(),tall=llmax(20,ll_round(30.f*mK));
        const LLRect edit(x,y+tall/2,mBox[Say].mRight-ll_round(14.f*mK),y+tall/2-tall);
        if(mSay->getRect()!=edit)mSay->setShape(edit);
    }
    if(mSay->getVisible()!=say)mSay->setVisible(say);
}
void Hud::letGo()
{
    endVoice();
    if(mGrab>=Drops && mPulled){auto& t=mTool[mGrab-Drops];t.x.to=t.y.to=0.f;}
    mDown=mSlide=mGrab=None;mPulled=mBroken=false;mItem.setNull();
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}
void Hud::onMouseCaptureLost()
{
    endVoice();
    if(mGrab>=Drops && mPulled){auto& t=mTool[mGrab-Drops];t.x.to=t.y.to=0.f;}
    mDown=mSlide=mGrab=None;mPulled=mBroken=false;mItem.setNull();
    LLPanel::onMouseCaptureLost();
}

// ---------------------------------------------------------------- the pins
void Hud::readPins()
{
    const LLSD values=gSavedSettings.getLLSD("AeloChromaPins");
    for(S32 i=0;i<6;++i)
    {
        const LLSD& p=values[names[i]];
        if(!p.isArray() || p.size()!=2)continue;
        const F32 x=F32(p[0].asReal()),y=F32(p[1].asReal());
        if(!std::isfinite(x) || !std::isfinite(y))continue;
        mTool[i].pinned=true;mTool[i].px=unit(x);mTool[i].py=unit(y);
    }
}
void Hud::savePins() const
{
    LLSD values=LLSD::emptyMap();
    for(S32 i=0;i<6;++i)if(mTool[i].pinned)
    {
        LLSD point=LLSD::emptyArray();point.append(mTool[i].px);point.append(mTool[i].py);
        values[names[i]]=point;
    }
    gSavedSettings.setLLSD("AeloChromaPins",values);
}
// Pull one, and it stretches like syrup until the neck lets go.
void Hud::pull(F32 x,F32 y)
{
    const F32 dx=x-mGrabX,dy=y-mGrabY,l=std::hypot(dx,dy);
    if(!mPulled)
    {
        if(l<=7.f)return;
        mPulled=true;sound("stretch");
        if(mGrab==Core)take(true);
    }
    if(mGrab==Core || l<.01f)return;
    const S32 i=mGrab-Drops;
    auto& t=mTool[i];
    const F32 z=mC.z,q=l/z,m=away(i)?l:q<150.f?.86f*l:z*mixed(.86f*q,q,ramp(150.f,200.f,q));
    t.x.snap(dx/l*m);t.y.snap(dy/l*m);
    if(away(i))return;
    t.neck.to=llmax(0.f,13.f-.12f*m/z);
    if(!mBroken && t.neck.to<=.5f){mBroken=true;sound("snap");drops(spot(i),3,wet(mPig));t.r.hit(60.f);mCore.hit(2.f);}
    else if(mBroken && t.neck.to>2.f)mBroken=false;
}
void Hud::dock(S32 i)
{
    auto& t=mTool[i];
    const Spot was=home(i);
    t.pinned=false;
    const Spot is=home(i);
    t.x.x+=was.x-is.x;t.y.x+=was.y-is.y;t.x.to=t.y.to=0.f;
    savePins();
    sound("land");hint("Back with the others");
}
// Let go: it stays where it is when it is far enough away.
void Hud::drop(F32 x,F32 y)
{
    const S32 i=mGrab-Drops;
    auto& t=mTool[i];
    const Spot p=spot(i),was=home(i);
    const bool broken=mBroken,mine=away(i);
    t.x.to=t.y.to=0.f;
    if(apart(p.x,p.y,mC.x,mC.y)<(REACH+44.f)*mC.z)
    {
        if(mine || t.pinned)dock(i);
        else {sound(broken?"land":"let");t.neck.to=11.f;t.r.hit(80.f);mCore.hit(.6f);}
        return;
    }
    bool room=!(mOpen && on(-20.f,-20.f,PW+40.f,PH+40.f).pointInRect(ll_round(x*mK),mH-ll_round(y*mK)));
    for(S32 j=0;j<6;++j)if(j!=i && away(j))if(const Spot o=home(j);apart(o.x,o.y,p.x,p.y)<96.f*mC.z)room=false;
    if(!room){hint("Leave a little room around it");sound("none");return;}
    t.pinned=true;t.px=unit(p.x/wide());t.py=unit(1.f-p.y/high());
    const Spot is=home(i);
    t.x.x+=was.x-is.x;t.y.x+=was.y-is.y;t.r.hit(70.f);
    savePins();
    sound("put");hint("It stays here   ·   Right-click to bring it back");
}
void Hud::resize(S32 way)
{
    const F32 was=llclamp(gSavedSettings.getF32("AeloChromaSize"),.75f,1.5f),to=llclamp(.05f*(ll_round(20.f*was)+way),.75f,1.5f);
    gSavedSettings.setF32("AeloChromaSize",to);
    mGrow.hit(.8f*way);
    for(auto& t:mTool)t.r.hit(24.f*way);
    sound("tick",way>0?3:1);
    hint("Launcher size   "+std::to_string(ll_round(100.f*to))+"%");
}

// ---------------------------------------------------------------- the window
void Hud::show(bool on,bool setup)
{
    if(on && !setup && restricted()){hint("Inventory is unavailable");sound("none");return;}
    if(on && !mOpen)
    {
        // It spreads out of the drop that opened it.
        const Spot from=setup?Spot{90.f,37.f}:spot(0);
        mPaneX=from.x;mPaneY=from.y;mTurn=1.f;
        sound("open");stir(wide()-200.f,-2.f);
    }
    else if(!on && mOpen)
    {
        mPaneX=(mPanelX+.5f*PW*mUnit)/mK;mPaneY=surface(mPaneX)+10.f;
        sound("close");
        mLater.in(mClock,.32f,[this,x=mPaneX]{stir(x,9.f,40.f);});
        mMatches.pause();
        if(mSlide==Size)letGo();
    }
    else if(on && mSetup!=setup){mTurn=0.f;sound("tick",2);}
    mOpen=on;
    if(on)mSetup=setup;
    mPane.to=on?1.f:0.f;
    layout();
}
void Hud::turn(S32 way)
{
    const S32 all=pages();
    if(all<2)return;
    mPage=(mPage+way+all)%all;mTurn=0.f;
    sound("tick",way>0?3:1);
    layout();
}
void Hud::openItem(const LLUUID& item)
{
    if(item.isNull() || restricted() || !mMatches.open(item)){hint("This item is no longer available");sound("none");}
}

// ---------------------------------------------------------------- choosing
void Hud::press(S32 id)
{
    if(id==Core){mCore.hit(-3.f);return;}
    if(id>=Drops && id<Brand)
    {
        const S32 i=id-Drops;
        auto& t=mTool[i];
        t.r.hit(-190.f);t.neck.hit(60.f);t.tilt.hit(8.f);mLevel.hit(-2.f);
        sound("press",i);stir(mC.x,2.f);
        return;
    }
    if(id>=Pearl && id<Close)return;
    const S32 pill=id==Region?0:id>=Purse && id<=Alerts?1:id==Take?3:id==Match?4:None;
    if(pill!=None){mPill[pill].tilt.hit(9.f);mPill[pill].level.hit(3.f);stir(shape(pill).x,1.4f);}
    if(id!=Close && id!=Gear && id!=Take && id!=More && id<Choice)sound("touch",llmax(0,id)%5);
}
void Hud::activate(S32 id,bool keyed)
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !mFocused || !usable())return;
    if(mArriving)finish();
    if(keyed)press(id);
    if(id>=Drops && id<Brand)
    {
        const S32 i=id-Drops;
        if(tools[i]==ToolCount){if(mDirectory)mDirectory();}
        else if(!open(tools[i],mLaunch))hint(std::string(names[i])+" is unavailable now");
        return;
    }
    if(id>=Pearl && id<Close){choose(id-Pearl);return;}
    if(id>=Swatch && id<Filter)
    {
        const S32 i=id-Swatch;
        if(i<S32(mBeads.size()))choose(i);
        else {mChosen=i;mPage=0;sound("tick",i);}
        return;
    }
    if(id>=Card && id<Apply){openItem(mMatches.id(4*mPage+id-Card));return;}
    switch(id)
    {
        case Core:take(!mDrop);return;
        case Take:if(leaking())giveBack();else take(!mDrop);return;
        case Match:case Brand:show(!(mOpen && !mSetup),false);return;
        case Close:show(false,mSetup);return;
        case Gear:show(true,!mSetup);return;
        case Region:if(!open(Places,mLaunch))hint("Places is unavailable now");return;
        case Purse:LLBuyCurrencyHTML::openCurrencyFloater();return;
        case Talk:if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;
        case Volume:LLFloaterReg::toggleInstance("aelo_volume_mixer");return;
        case Alerts:LLFloaterReg::toggleInstance("notification_well_window");return;
        case Filter:mFilter=(mFilter+1)%4;mPage=0;mTurn=0.f;return;
        case More:turn(1);return;
        case Apply:
        {
            const LLColor4 c=tone(mChosen),exact=tone(mChosen,true);
            colour(c);addBead(c,exact);
            mHome=c;
            stir((mPanelX+.5f*PW*mUnit)/mK,7.f,50.f);sound("apply");
            hint("Your colour is "+colorName(c)+" now");
            return;
        }
        case Look:show(false,true);LLFloaterReg::showInstance("aurexa_theme");return;
        case Cherry:mHome=rgb(0x981d34);colour(mHome);for(auto& b:mBeads)b.on.to=same(b.c,mHome)?1.f:0.f;sound("apply");return;
        case Room:gSavedSettings.setS32("AeloChromaRoom",(llclamp(gSavedSettings.getS32("AeloChromaRoom"),0,2)+1)%3);mSince=mNow;sound("tick",2);return;
        case Motion:case Sound:case World:case Follow:
        {
            const char* key=id==Motion?"AeloChromaMotion":id==Sound?"AeloChromaSounds":id==World?"AeloChromaWorld":"AeloChromaFollow";
            const bool on=!setting(key);
            if(id==Follow && on && restricted()){hint("Inventory is unavailable");sound("none");return;}
            if(!on)sound("off");
            gSavedSettings.setBOOL(key,on);
            if(on)sound("on");
            if(id==Follow){mFollow=on;mOutfit.clear();hint(on?"The theme takes its colour from what you wear":"The colour stays as it is");}
            if(id==World && !on && !mAct.on)mSlots.clear();
            return;
        }
        default:return;
    }
}

// ---------------------------------------------------------------- the pointer
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDown!=None || mSlide!=None || mGrab!=None)return true;
    const S32 id=hit(x,y);
    if(!mFocused || !usable())return LLPanel::handleMouseDown(x,y,mask);
    const F32 px=x/mK,py=(mH-y)/mK;
    if(id==None)
    {
        if(mDrop && !mArriving){AurexaAudio::reserveSignatureClick();pick(px,py);return true;}
        // Whoever knows where the drops will be need not wait for them.
        if(mArriving && apart(px,py,mC.x,mC.y)<REACH*mC.z){AurexaAudio::reserveSignatureClick();finish();return true;}
        // Everywhere else the click is for the world, and the water shivers.
        stir(px,1.f);
        return LLPanel::handleMouseDown(x,y,mask);
    }
    AurexaAudio::reserveSignatureClick();
    if(id==Pane)return true;
    if(id==Pool){stir(px,8.f,40.f);sound("ripple",S32(any(0.f,2.99f)));return true;}
    // Whoever has seen it begin before need not wait.
    if(mArriving)finish();
    if(id==Say)
    {
        press(id);
        if(!mSay->getRect().pointInRect(x,y) || !LLPanel::handleMouseDown(x,y,mask))mSay->setFocus(true);
        return true;
    }
    if(mSay->hasFocus())mSay->setFocus(false);
    gFocusMgr.setMouseCapture(this);
    if(id==Size){if(mSize.over(x)){mSlide=Size;mSize.slide(x);}else mDown=Size;return true;}
    if(id<Brand){mGrab=id;mGrabX=px;mGrabY=py;mPulled=mBroken=false;return true;}
    mDown=id;
    if(id>=Card && id<Apply)mItem=mMatches.id(4*mPage+id-Card);
    if(id==Talk && LLVoiceClient::getInstance()->voiceEnabled())mTalking=mLaunch("speak",false);
    press(id);
    return true;
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    const F32 px=x/mK,py=(mH-y)/mK;
    if(mSlide==Size){mSize.slide(x);getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    if(mGrab!=None)
    {
        pull(px,py);
        getWindow()->setCursor(mGrab==Core && mPulled && hit(x,y)==None?UI_CURSOR_PIPETTE:UI_CURSOR_HAND);
        return true;
    }
    if(mDown!=None){getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    const S32 id=hit(x,y);
    if(id==None && mDrop){getWindow()->setCursor(UI_CURSOR_PIPETTE);return true;}
    if(id==Say)return LLPanel::handleHover(x,y,mask) || (getWindow()->setCursor(UI_CURSOR_IBEAM),true);
    if(id>=0){getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    if(id==Pane || id==Pool){getWindow()->setCursor(UI_CURSOR_ARROW);return true;}
    return LLPanel::handleHover(x,y,mask);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    const F32 px=x/mK,py=(mH-y)/mK;
    if(mSlide!=None){letGo();return true;}
    if(mGrab!=None)
    {
        const S32 id=mGrab;
        const bool pulled=mPulled;
        if(pulled && id!=Core)drop(px,py);
        letGo();
        if(!mFocused)return true;
        if(!pulled)
        {
            if(hit(x,y)!=id)return true;
            press(id);
            const AeloAppearance::ScopedWindowOrigin origin(mBox[id]);
            activate(id);
        }
        // Dragged out of the middle and let go over a colour: that is a pick too.
        else if(id==Core)
        {
            if(hit(x,y)==None)pick(px,py);
            else take(false);
        }
        return true;
    }
    if(mDown!=None)
    {
        const S32 id=mDown;
        const LLUUID item=mItem;
        letGo();
        if(hit(x,y)==id)
        {
            const AeloAppearance::ScopedWindowOrigin origin(mBox[id]);
            if(id>=Card && id<Apply)openItem(item);
            else activate(id);
        }
        return true;
    }
    return LLPanel::handleMouseUp(x,y,mask);
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mGrab!=None || mDown!=None || mSlide!=None){letGo();return true;}
    const S32 id=hit(x,y);
    if(id==None && mDrop){take(false);return true;}
    if(id==None || !usable())return LLPanel::handleRightMouseDown(x,y,mask);
    if(id>=Drops && id<Brand)
    {
        const S32 i=id-Drops;
        if(away(i)){dock(i);return true;}
        if(tools[i]==Outfits){press(id);show(!(mOpen && !mSetup),false);return true;}
        // All tools: choose what this HUD holds.
        if(tools[i]==ToolCount){press(id);LLFloaterReg::showInstance("aurexa_toolbar_tools");}
        return true;
    }
    if(id>=Pearl && id<Close)
    {
        const S32 i=id-Pearl;
        choose(i);show(true,false);
        return true;
    }
    switch(id)
    {
        case Core:giveBack();return true;
        case Take:if(mDrop)take(false);return true;
        case Match:show(true,true);return true;
        case Brand:sound("touch",1);LLFloaterReg::showInstance("aurexa_theme");return true;
        case Region:if(!AurexaRLV::blocked("showloc")){press(Region);LLFloaterReg::toggleInstance("world_map");}return true;
        case Purse:press(Purse);gSavedSettings.setBOOL("ObscureBalanceInStatusBar",!setting("ObscureBalanceInStatusBar"));mNews.at=0.;return true;
        case Talk:press(Talk);LLFloaterReg::showInstance("chat_voice");return true;
        case Volume:case Alerts:press(id);activate(id);return true;
        case Say:mLaunch("chat",false);return true;
        case Size:mSize.reset(mNow);sound("tick",2);return true;
        default:return true;
    }
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    const S32 id=hit(x,y);
    if(!clicks || !usable() || id==None)return LLPanel::handleScrollWheel(x,y,clicks);
    const S32 way=clicks>0?-1:1;
    if(id==Size){mSize.nudge(way,mNow);sound("tick",way>0?3:1);return true;}
    if(id==Pane || id>=Close){if(!mSetup)turn(-way);return true;}
    if(id<Brand && !(id>=Drops && away(id-Drops))){resize(way);return true;}
    if(id>=Pearl){choose(llclamp(id-Pearl,0,S32(mBeads.size())-1));return true;}
    return LLPanel::handleScrollWheel(x,y,clicks) || id==Pool;
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mask!=MASK_NONE)return false;
    if(code==KEY_ESCAPE)
    {
        if(mGrab!=None || mSlide!=None || mDown!=None){letGo();return true;}
        if(mWant || mDrop){if(!repeated)take(false);return true;}
        if(mOpen){if(!repeated)show(false,mSetup);return true;}
        if(mArriving){finish();return true;}
        return false;
    }
    if(!gFocusMgr.childHasKeyboardFocus(this) || mSay->hasFocus())return false;
    if(code>='1' && code<='6' && !repeated){activate(Drops+code-'1',true);return true;}
    if(code=='C' && !repeated){activate(Core,true);return true;}
    if(mOpen && !mSetup && (code==KEY_PAGE_UP || code==KEY_PAGE_DOWN)){if(!repeated)turn(code==KEY_PAGE_UP?-1:1);return true;}
    const S32 way=code==KEY_LEFT || code==KEY_DOWN?-1:code==KEY_RIGHT || code==KEY_UP?1:0;
    if(way && mButton[Size]->getVisible() && mButton[Size]->hasFocus()){mSize.nudge(way,mNow);sound("tick",way>0?3:1);return true;}
    return false;
}

// ---------------------------------------------------------------- every frame
void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mOwner!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion() && setting("AeloChromaMotion");
    mNow=LLFrameTimer::getElapsedSeconds();
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    if(first)
    {
        sleep();
        mOwner=gAgentID;mLogin=gAgent.getSessionID();
        mW=w;mH=h;mSince=mNow;mClock=0.f;mTastes=AeloTrio::tasted().count;
        mKnown=mPigTo=mPig=mHome=AurexaThemePalette::chromaColor();
        mFollow=setting("AeloChromaFollow");
        mGrow.snap(llclamp(gSavedSettings.getF32("AeloChromaSize"),.75f,1.5f));
        readPins();readBeads();
    }
    if((mDown!=None || mSlide!=None || mGrab!=None) && (!mFocused || w!=mW || h!=mH || LLModalDialog::activeCount()))letGo();
    if(mTalking && mDown!=Talk)endVoice();
    mW=w;mH=h;
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;

    mSize.step(fitOf(mW,mH),mOpen && mSetup,mSlide==Size,mHot==Size,mNow,dt,mMotion);
    mK=fitOf(mW,mH).now();
    mFar=mW/mK-WIDE;mX=.5f*mFar;mY=mH/mK-HIGH;
    mGrow.to=llclamp(gSavedSettings.getF32("AeloChromaSize"),.75f,1.5f);mGrow.go(dt,mMotion);
    mC=standing(wide(),high(),mGrow.x);
    mPen.look();
    if(first){if(mMotion)arrive();else finish();}

    const auto before=mNews.unread;
    if(mNews.read(mNow,mFocused)>0 && !first && before>=0)
    {
        // A message shakes Chat until one drop falls.
        mBadge=0.f;mTool[1].r.hit(120.f);mTool[1].level.hit(5.f);mTool[1].tilt.hit(8.f);
        drops(spot(1),1,wet(mPig),.6f);sound("press",1);
    }
    if(mNews.changed==mNow && !mNews.hidden){sound(mNews.change>0?"pay":"send");mPill[1].level.hit(5.f);mPill[1].tilt.hit(7.f);}

    if(restricted())
    {
        if(mOpen && !mSetup)show(false,false);
        mMatches.clear();mOutfit.clear();
    }
    else if(mFocused)
    {
        if(mFollow)if(const auto c=mOutfit.tick())
        {
            mPigTo=mKnown=*c;mLevel.hit(3.f);mSpinAt=mClock;
            AurexaThemePalette::setChromaColor(*c);
            for(auto& b:mBeads)b.on.to=same(b.c,*c)?1.f:0.f;
            sound("pearl",2);
        }
        if(mOpen && !mSetup)
        {
            mMatches.tick(tone(mChosen,true),mFilter);
            mPage=llclamp(mPage,0,pages()-1);
        }
    }

    const LLCoordGL old=mMouse;
    mMouse=mouse;mCovered=covered || !mFocused;
    mSheet.to=mNow-mSheetAt<.12?1.f:0.f;
    follow(dt);
    // The pointer moves what it passes, a little.
    if(mMotion && dt>0.f && !mCovered && mGrab==None)
    {
        const F32 ax=old.mX/mK,ay=(mH-old.mY)/mK,bx=mouse.mX/mK,by=(mH-mouse.mY)/mK,vx=llclamp((bx-ax)/dt,-2000.f,2000.f),vy=llclamp((by-ay)/dt,-2000.f,2000.f);
        if(vx!=0.f || vy!=0.f)
        {
            if(std::abs(by-surface(bx))<16.f)stir(bx,llclamp(.12f*(by-ay)+.02f*std::abs(bx-ax),-2.4f,2.4f),20.f);
            for(S32 i=0;i<6;++i)
            {
                const Spot p=spot(i);
                const F32 d=apart(bx,by,p.x,p.y)/mC.z;
                if(d>80.f)continue;
                auto& t=mTool[i];
                t.x.hit(.6f*.02f*vx*(1.f-d/80.f));t.y.hit(.6f*.02f*vy*(1.f-d/80.f));t.tilt.hit(.0006f*vx);
            }
        }
    }
    layout();
    mHot=mSlide!=None?mSlide:mGrab!=None && !(mGrab==Core && mPulled)?mGrab:mDown!=None?mDown:covered || !mFocused?S32(None):hit(mouse.mX,mouse.mY);
    taste();
    for(S32 i=0;i<Count;++i)
    {
        mHover[i].to=mHot==i || (mButton[i]->getVisible() && mButton[i]->hasFocus())?1.f:0.f;
        mHover[i].go(dt,mMotion);
    }
    for(S32 i=0;i<4;++i)
    {
        const F32 to=setting(i==0?"AeloChromaMotion":i==1?"AeloChromaSounds":i==2?"AeloChromaWorld":"AeloChromaFollow")?1.f:0.f;
        mSwitch[i]+=(to-mSwitch[i])*(mMotion && !first?1.f-std::exp(-9.f*dt):1.f);
    }
    windows(first);
    hum();
    world();
    mLast=mNow;
}

// ---------------------------------------------------------------- the picture of the world
void Hud::world()
{
    if(!usable() || (!mStood && !mBegun)){AeloTrio::stop();return;}
    AeloTrio::Show s;
    s.theme=AeloTrio::CHROMA;
    s.width=wide();s.height=high();s.scale=mK;s.time=mT;
    s.noTags=mLight<.6f;
    s.soft=mPane.x>.01f || mSheet.x>.01f;
    const LLColor4 pig=wet(mPig);
    const F32 z=mC.z;
    s.set(0,pool(),mLight,mWash,F32(mBeads.size()));
    s.set(1,mWashX,mWashY,F32(mSlots.size()),mAct.on?1.f:0.f);
    s.set(2,pig.mV[0],pig.mV[1],pig.mV[2]);
    struct Around {F32 l=1e5f,t=1e5f,r=-1e5f,b=-1e5f;void add(F32 x,F32 y,F32 d){l=llmin(l,x-d);t=llmin(t,y-d);r=llmax(r,x+d);b=llmax(b,y+d);}} cluster,all,loose,free;
    const auto put=[&](S32 i,const Spot& p,F32 r,F32 level,const LLColor4& c,F32 tilt=0.f)
    {
        s.set(5+i,p.x,p.y,r,level);s.set(21+i,c.mV[0],c.mV[1],c.mV[2],tilt);
        if(r>=.5f)(i<7?all:free).add(p.x,p.y,r+60.f);
    };
    // The strip with the pills and the pool changes all the time. The rest only
    // where there is glass, unless a colour has left the world.
    const bool everywhere=leaking() || mWash<3000.f || mLight<1.f || mAct.on;
    const F32 core=52.f*mCore.x*z;
    put(0,{mC.x,mC.y},llmax(0.f,core),mLevel.x,pig,mTilt.x);
    if(core>=.5f)cluster.add(mC.x,mC.y,core+46.f);
    for(S32 i=0;i<6;++i)
    {
        const auto& t=mTool[i];
        const Spot p=spot(i);
        const F32 r=llmax(0.f,t.r.x)*z;
        put(i+1,p,r,t.level.x,pig,t.tilt.x);
        if(r<.5f)continue;
        if(away(i)){if(!everywhere)s.only(p.x-r-46.f,p.y-r-46.f,p.x+r+46.f,p.y+r+46.f);}
        else cluster.add(p.x,p.y,r+46.f);
    }
    for(S32 k=0;k<4;++k)
    {
        const auto neck=[&](S32 i){return i>=1 && i<7 && mTool[i-1].r.x>4.f && !away(i-1)?llmax(0.f,mTool[i-1].neck.x)*z:0.f;};
        const auto fill=[&](S32 i){return i>=1 && i<7?mTool[i-1].fill.x:0.f;};
        s.set(37+k,neck(2*k),fill(2*k),neck(2*k+1),fill(2*k+1));
    }
    const F32 mx=mMouse.mX/mK,my=(mH-mMouse.mY)/mK;
    put(7,{mx,my},llmax(0.f,mHand.x),.9f,mBeads.empty()?LLColor4(.8f,.82f,.86f,1.f):pig);
    if(mHand.x>=.5f && !everywhere)s.only(mx-64.f,my-64.f,mx+64.f,my+64.f);
    if(mFall.on){put(8,{mFall.x,mFall.y},mFall.r,1.f,wet(mFall.c));loose.add(mFall.x,mFall.y,mFall.r+46.f);}
    for(S32 i=0;i<llmin(5,S32(mSplash.size()));++i){const auto& p=mSplash[i];put(9+i,{p.x,p.y},p.r,1.f,wet(p.c));loose.add(p.x,p.y,p.r+46.f);}
    if(mAct.on)
    {
        const LLColor4 c=wet(mAct.c);
        s.set(21+14,c.mV[0],c.mV[1],c.mV[2]);
        std::array<Spot,15> at;std::array<F32,15> r;
        ribbon(at,r);
        for(S32 i=0;i<15;++i)s.set(80+i,at[i].x,at[i].y,r[i]);
    }
    s.set(3,all.l,all.t,all.r,all.b);s.set(4,free.l,free.t,free.r,free.b);
    for(S32 i=0;i<S32(mBeads.size());++i)
    {
        const auto& b=mBeads[i];
        const Spot p=bead(i);
        const LLColor4 c=wet(b.c);
        s.set(41+i,p.x,p.y,llmax(0.f,b.r.x),unit(b.on.x));s.set(46+i,c.mV[0],c.mV[1],c.mV[2]);
    }
    const auto pane=[&](S32 i,const Spring& k,const Spot& from,F32 x,F32 y,F32 w,F32 h,F32 corner)
    {
        const F32 e=llclamp(k.x,0.f,1.2f);
        if(e<.01f)return;
        const F32 way=ramp(0.f,.8f,e),g=std::pow(llmin(e,1.1f),1.5f),cx=mixed(from.x,x+.5f*w,way),cy=mixed(from.y,y+.5f*h,way);
        const F32 hw=llmax(4.f,mixed(20.f,.5f*w,g)),hh=llmax(4.f,mixed(20.f,.5f*h,g*(1.f+.06f*std::sin(9.f*e)*(1.f-llmin(1.f,e)))));
        s.set(51+i,cx,cy,hw,hh);s.set(53+i,mixed(20.f,corner,unit(e)),unit(1.6f*e),llmin(9.f,1.6f*std::abs(k.v)));
        if(!everywhere)s.only(cx-hw-52.f,cy-hh-52.f,cx+hw+52.f,cy+hh+52.f);
    };
    pane(0,mPane,{mPaneX,mPaneY},mPanelX/mK,mPanelY/mK,PW*mUnit/mK,PH*mUnit/mK,34.f*mUnit/mK);
    if(!mSheetBox.isEmpty())pane(1,mSheet,spot(2),mSheetBox.mLeft/mK,(mH-mSheetBox.mTop)/mK,mSheetBox.getWidth()/mK,mSheetBox.getHeight()/mK,30.f);
    for(S32 i=0;i<5;++i)
    {
        const Shape p=shape(i);
        const F32 k=p.w>0.f?llclamp(1.4f*mPills.x-.08f*i,0.f,1.04f):0.f;
        s.set(55+i,p.x,p.y,k<.03f?0.f:llmax(p.h,p.w*k),p.h*llmin(1.f,2.5f*k));
        s.set(60+i,mPill[i].level.x,mPill[i].tilt.x);
        if(i<2 && k>=.03f && !everywhere)s.only(p.x-p.w-34.f,0.f,p.x+p.w+34.f,p.y+p.h+34.f);
    }
    for(S32 i=0;i<S32(mSlots.size());++i)
    {
        const auto& t=mSlots[i];
        s.set(65+i,t.hue,t.width,t.r,t.dr);s.set(70+i,t.x,t.y,0.f,t.dyed?1.f:0.f);s.set(75+i,t.dye.mV[0],t.dye.mV[1],t.dye.mV[2]);
    }
    for(S32 k=0;k<WAVES/4;++k)s.set(95+k,mWave[4*k],mWave[4*k+1],mWave[4*k+2],mWave[4*k+3]);
    s.used=95+WAVES/4;
    if(!everywhere)
    {
        s.only(cluster.l,cluster.t,cluster.r,cluster.b);
        s.only(loose.l,loose.t,loose.r,loose.b);
        s.only(0.f,712.f+mY,wide(),high());
    }
    AeloTrio::show(s);
}

// Without the pass there is still one patch of the finished picture to be had.
// It never captures overlays, saves a screenshot, or continuously stalls the GPU.
void Hud::sampleWorld()
{
    if(!mWant || !gViewerWindow || !isInVisibleChain() || !gFocusMgr.getAppHasFocus() || mLogin!=gAgent.getSessionID() || mOwner!=gAgentID ||
       !gAgent.getRegion() || AeloPhoto::cameraMode() || AeloHudPack::active() || LLRender::sNsightDebugSupport)return;
    S32 sx=0,sy=0;
    localPointToScreen(ll_round(mWantX*mK),mH-ll_round(mWantY*mK),&sx,&sy);
    const S32 x=llfloor(F32(sx)*gViewerWindow->getWindowWidthRaw()/llmax(1,gViewerWindow->getWindowWidthScaled()));
    const S32 y=llfloor(F32(sy)*gViewerWindow->getWindowHeightRaw()/llmax(1,gViewerWindow->getWindowHeightScaled()));
    const auto view=gViewerWindow->getWorldViewRectRaw();
    constexpr S32 d=48;
    if(!view.pointInRect(x,y) || view.getWidth()<d || view.getHeight()<d)return;
    const S32 left=llclamp(x-d/2,view.mLeft,view.mRight-d);
    const S32 bottom=llclamp(y-d/2,view.mBottom,view.mTop-d);
    std::array<U8,d*d*4> patch{};
    gGL.flush();
    // Replay can leave a pixel transfer buffer or a padded stride bound.
    // Read into our own tightly packed CPU memory, then restore every setting.
    GLint buffer=0,stride=0,skipX=0,skipY=0,alignment=0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&buffer);
    glGetIntegerv(GL_PACK_ROW_LENGTH,&stride);
    glGetIntegerv(GL_PACK_SKIP_PIXELS,&skipX);
    glGetIntegerv(GL_PACK_SKIP_ROWS,&skipY);
    glGetIntegerv(GL_PACK_ALIGNMENT,&alignment);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    glPixelStorei(GL_PACK_ROW_LENGTH,0);
    glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(left,bottom,d,d,GL_RGBA,GL_UNSIGNED_BYTE,patch.data());
    glPixelStorei(GL_PACK_ALIGNMENT,alignment);
    glPixelStorei(GL_PACK_SKIP_ROWS,skipY);
    glPixelStorei(GL_PACK_SKIP_PIXELS,skipX);
    glPixelStorei(GL_PACK_ROW_LENGTH,stride);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,static_cast<GLuint>(buffer));
    mWant=false;
    act(judge(AeloTrio::judge(patch.data(),d,d,x-left,y-bottom,4.f)),mWantX,mWantY);
}
