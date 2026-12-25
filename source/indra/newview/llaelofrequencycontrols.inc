// SPDX-License-Identifier: LGPL-2.1-only
// What FREQUENCY does: the blades and their parts of the song, the record that
// is held and let go, the sun on its dome, the mixer, and how it all arrives.

// ---------------------------------------------------------------- the strings
F32 Hud::along(S32 i,F32 x) const
{
    const auto& l=mLeaf[i];
    const Spot from=tip(i),m=desk();
    const F32 end=m.x+30.f,u=unit((x-from.x)/(end-from.x)),f=i-3.5f,bow=std::sin(u*F_PI);
    const F32 low=812.f+mY+3.1f*f,into=m.y+mixed(mixed(120.f+22.f*i,80.f+12.f*i+44.f*(i/4),unit(mRows.x)),12.f+4.f*i,unit(mFold.x)); // four to a row of pads
    F32 y=mixed(mixed(from.y,low,ramp(0.f,.24f,u)),into,ramp(.80f,1.f,u));
    y+=std::sin(u*F_PI*(5.f+.8f*i)-mT*(5.f+.7f*i))*(1.2f+13.f*l.level)*bow*(1.f+2.4f*mWind)+std::sin(9.f*u-1.1f*mT+i)*5.f*bow;
    if(const F32 d=mT-l.pluckAt;l.pluck!=0.f && d<2.2f)
    {
        const F32 z=(x-l.pluckX)/(120.f+700.f*d);
        y+=l.pluck*std::exp(-3.4f*d-z*z)*std::cos(31.f*d);
    }
    return y;
}
S32 Hud::stringAt(F32 x,F32 y,F32 most) const
{
    if(!roomy() || x<wheel().x+reach+10.f || x>desk().x)return None;
    S32 best=None;
    for(S32 i=0;i<8;++i)if(const F32 d=std::abs(along(i,x)-y);mLeaf[i].in && d<most){most=d;best=i;}
    return best;
}

// ---------------------------------------------------------------- where everything is
S32 Hud::hit(S32 px,S32 py) const
{
    if(mSettings)
    {
        for(S32 i=Close;i<Count;++i)if(!mBox[i].isEmpty() && mBox[i].pointInRect(px,py))return i;
        return None;
    }
    if(!usable())return None;
    const F32 x=px/mK,y=(mH-py)/mK;
    if(y<84.f && mTop.x>.6f)
    {
        for(const S32 i:{S32(Wallet),S32(Alerts),S32(Talk),S32(Brand)})if(!mBox[i].isEmpty() && mBox[i].pointInRect(px,py))return i;
        if(apart(x,y,646.f+mX,52.f)<30.f)return PlayTrack;
        if(apart(x,y,952.f+mX,52.f)<30.f)return Source;
        if(std::abs(x-799.f-mX)<200.f)return Region;
        return None;
    }
    const Spot c=wheel();
    const F32 d=apart(x,y,c.x,c.y);
    if(d<.46f*disc)return Hub;
    if(d<disc+3.f)return Record;
    if(d<reach+14.f)
    {
        // Anywhere on a blade counts, not only its middle.
        const F32 a=std::atan2(y-c.y,x-c.x);
        S32 best=None;F32 most=21.f*DEG_TO_RAD;
        for(S32 i=0;i<8;++i)if(const F32 q=std::abs(std::remainder(angle(i)-a,F_TWO_PI));mLeaf[i].in && q<most){most=q;best=i;}
        if(best!=None)return Blade+best;
    }
    if(!roomy())return None;
    if(mDome.x>.6f)
    {
        const Spot s=sun(),o=dome();
        if(apart(x,y,s.x,s.y)<28.f || (std::abs(x-o.x)<163.f && y>o.y-112.f && y<o.y+6.f))return Dome;
    }
    const Spot m=desk();
    if(mPanel.x<.6f || x<m.x || x>m.x+432.f || y<m.y-6.f)return None;
    if(y<m.y+46.f)
    {
        for(S32 i=0;i<3;++i)if(!mBox[Tab+i].isEmpty() && mBox[Tab+i].pointInRect(px,py))return Tab+i;
        return x>m.x+394.f?S32(Fold):S32(None);
    }
    if(mFold.x>.4f)return None;
    if(mTab==0)
    {
        const S32 i=llclamp(S32((x-m.x-12.f)/102.f),0,3);
        return y<m.y+240.f?Fader+i:y<m.y+300.f?Channel+i:S32(None);
    }
    for(S32 i=0;i<8;++i)if(const Spot p=pad(i);std::abs(x-p.x)<47.f && std::abs(y-p.y)<40.f)return Pad+i;
    return None;
}
void Hud::layout()
{
    mBox={};
    if(usable())
    {
        const auto box=[&](F32 x,F32 y,F32 w,F32 h){return LLRect(ll_round(x*mK),mH-ll_round(y*mK),ll_round((x+w)*mK),mH-ll_round((y+h)*mK));};
        const auto round=[&](const Spot& p,F32 r){return box(p.x-r,p.y-r,2.f*r,2.f*r);};
        const F32 wide=mW/mK;
        for(S32 i=0;i<8;++i)if(mLeaf[i].in)mBox[Blade+i]=round(face(i),31.f);
        mBox[Hub]=round(wheel(),48.f);
        const Spot c=wheel();
        mBox[Record]=round({c.x,c.y+90.f},22.f);
        if(mTop.x>.6f)
        {
            if(wide>880.f){mBox[Brand]=box(14.f,10.f,222.f,53.f);mBox[Wallet]=box(1372.f+mFar,16.f,108.f,42.f);}
            mBox[Alerts]=round({1502.f+mFar,38.f},19.f);mBox[Talk]=round({1548.f+mFar,38.f},19.f);
            mBox[PlayTrack]=round({646.f+mX,53.f},26.f);mBox[Source]=round({952.f+mX,53.f},26.f);
            mBox[Region]=box(690.f+mX,18.f,218.f,72.f);
        }
        if(roomy())
        {
            const Spot o=dome(),m=desk();
            if(mDome.x>.6f)mBox[Dome]=box(o.x-150.f,o.y-100.f,300.f,100.f);
            if(mPanel.x>.6f)
            {
                static constexpr F32 at[]={12.f,82.f,150.f,214.f};
                for(S32 i=0;i<3;++i)mBox[Tab+i]=box(m.x+at[i],m.y,at[i+1]-at[i],44.f);
                mBox[Fold]=box(m.x+394.f,m.y+4.f,36.f,36.f);
                if(mFold.x<.4f)
                {
                    if(mTab==0)for(S32 i=0;i<4;++i)
                    {
                        mBox[Fader+i]=box(m.x+12.f+102.f*i,m.y+50.f,98.f,190.f);
                        mBox[Channel+i]=box(m.x+12.f+102.f*i,m.y+240.f,98.f,58.f);
                    }
                    else for(S32 i=0;i<8;++i){const Spot p=pad(i);mBox[Pad+i]=box(p.x-47.f,p.y-40.f,94.f,80.f);}
                }
            }
        }
        // The settings have a size of their own: see SignatureSize::Line.
        constexpr F32 across=344.f,each=32.f,high=62.f+each*(Count-Choice)+12.f;
        const F32 p=llclamp(mSize.sheet>0.f?mSize.sheet:mK,.5f,1.5f),u=mUnit=llclamp(llmin(p,(mH-20.f)/high),.70f,1.25f);
        mPanelW=across;mPanelH=high;
        mPanelX=llmin(14.f*mK,mW-across*u-8.f);mPanelY=llmin(70.f*mK,llmax(4.f,mH-high*u-8.f));
        const auto on=[&](F32 x,F32 y,F32 w,F32 h){return LLRect(ll_round(mPanelX+x*u),mH-ll_round(mPanelY+y*u),ll_round(mPanelX+(x+w)*u),mH-ll_round(mPanelY+(y+h)*u));};
        mFrom=mPanelX+132.f*u;mTo=mPanelX+(across-74.f)*u;
        mSize.run(mFrom,mTo);
        if(mSettings)
        {
            mBox[Close]=on(across-44.f,10.f,34.f,34.f);
            for(S32 i=0;i<Count-Choice;++i)mBox[Choice+i]=on(12.f,60.f+each*i,across-24.f,each-1.f);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButton[i];if(!b)continue;
        const bool on=!mBox[i].isEmpty() && (mSettings?i>=Close:i<Close);
        if(b->getVisible()!=on)b->setVisible(on);
        if(on && b->getRect()!=mBox[i])b->setShape(mBox[i]);
    }
}
void Hud::letGo()
{
    endVoice();
    mDown=mSlide=None;mHolding=mKeyed=false;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}

// ---------------------------------------------------------------- the pads
void Hud::readPads()
{
    std::stringstream list(gSavedSettings.getString("AeloFrequencyPads"));
    std::string id;
    for(S32 i=0;i<8;++i)
    {
        mPads[i]=i;
        if(std::getline(list,id,','))for(S32 k=0;k<padChoices;++k)if(id==padTools[k].id)mPads[i]=k;
    }
}
void Hud::nextPad(S32 pad)
{
    mPads[pad]=(mPads[pad]+1)%padChoices;
    std::string list;
    for(const S32 k:mPads)list+=(list.empty()?"":",")+std::string(padTools[k].id);
    gSavedSettings.setString("AeloFrequencyPads",list);
    mFlash[pad]=.7f;
    hint(llformat("Pad %d: ",pad+1)+padTools[mPads[pad]].name);
    sound("tick",2);
}

// ---------------------------------------------------------------- the blades
void Hud::choose(S32 i,bool quiet)
{
    i=(i+8)%8;
    if(mChosen==i)return;
    mChosen=i;
    mButton[Hub]->setToolTip(std::string("Open ")+names[i]);
    if(!quiet)sound("focus",i);
}
// A blade gives way, springs back, and its string rings.
void Hud::press(S32 id)
{
    if(id==Hub)id=Blade+mChosen;
    if(id<Hub)
    {
        auto& l=mLeaf[id];
        choose(id,true);
        l.size.hit(-7.f);l.out.hit(14.f);
        strum(id,mX+any(500.f,760.f),46.f);
        sound("select",id);
        return;
    }
    if(id>=Pad && id<Close){mFlash[id-Pad]=1.f;sound(mTab==2?"press":"tick",(id-Pad)%4);return;}
    if(id<Close && id!=Dome && id!=Talk && (id<Fader || id>=Pad))sound("press",id%4);
}
void Hud::mute(S32 i)
{
    auto& l=mLeaf[i];
    l.on=!l.on;
    sound(l.on?"on":"off");
    strum(i,700.f+mX,l.on?40.f:-26.f);l.size.hit(-5.f);
    hint(std::string(names[i])+": "+roles[i]+(l.on?" is back":" is out"));
}

// ---------------------------------------------------------------- the record
void Hud::hold()
{
    mHolding=true;mHeld=0.f;
    sound("scratch",0);
    Beat::windUp();
}
void Hud::drop(F32 power)
{
    mHolding=mKeyed=false;mHeld=0.f;mWind=0.f;Beat::hand.wind=0.f;
    mPower=power;mBright=.55f*power;mShake=mMotion?1.2f*power:0.f;mSince=0.f;
    mRibs.to=1.f;mRibLeft=TURNED;mLift=power>.4f?TURNED:0.f;
    for(S32 i=0;i<8;++i)
    {
        auto& l=mLeaf[i];
        l.out.hit(60.f*power);l.tilt.hit((i%2?3.f:-3.f)*power);l.size.hit(-9.f*power);
        strum(i,mX+any(300.f,1000.f),70.f*power);
    }
    for(auto& f:mFader)f.at.hit(any(2.f,5.f)*power);
    // The song starts again on the beat you let go.
    if(Beat::playing())Beat::again();
    else if(!mHere && gSavedSettings.getS32("AeloFrequencySong")>0 && !setting("MuteMusic"))
    {
        gSavedSettings.setBOOL("AeloFrequencyStopped",false);
        if(Beat::play()){mByHand=true;mNeedle.to=1.f;}
    }
    sound("drop",power>.8f?2:power>.45f?1:0);
    // The world as it is now is kept, and the other sky runs out over it.
    mAuto=0;mFlip=true;mFlipFor=0.f;
    const bool drawn=mMotion && setting("AeloFrequencyWorld") && AeloTrio::ready(AeloTrio::FREQUENCY)==AeloTrio::Ready::Yes;
    if(drawn)AeloTrio::hold();
    mRing=drawn?0.f:-1.f;mRingPower=.55f+.75f*power;
}
bool Hud::toSky(F32 golden)
{
    if(Scene::set(1.f-unit(golden),mWeight)){mSet=golden;return true;}
    if(mSet>-2.f)hint("The sky cannot change now. Close any open sky editor.");
    mSet=-3.f;mWeight=0.f;mAuto=0;
    return false;
}

// ---------------------------------------------------------------- the music
bool Hud::startMusic()
{
    if(!mHere)return Beat::play();
    auto* media=LLViewerMedia::getInstance();
    if(!gAudiop || !media->hasParcelAudio())return false;
    gSavedSettings.setBOOL("AurexaMusicStopped",false);
    if(gAudiop->isInternetStreamPlaying()==LLAudioEngine::AUDIO_PAUSED)gAudiop->pauseInternetStream(false);
    else LLViewerAudio::getInstance()->startInternetStreamWithAutoFade(media->getParcelAudioURL());
    mStream=true;
    return true;
}
void Hud::stopMusic()
{
    Beat::stop();
    if(!mHere)return;
    gSavedSettings.setBOOL("AurexaMusicStopped",true);
    LLViewerAudio::getInstance()->stopInternetStreamWithAutoFade();
    mStream=false;
}
void Hud::music(F32 dt)
{
    const bool own=Beat::playing(),on=running();
    mSync=setting("AeloFrequencyBeatSync");
    for(S32 i=0;i<8;++i)
    {
        auto& l=mLeaf[i];
        const F32 want=l.in && l.on && on?(mSolo==None || mSolo==i?1.f:.22f):0.f;
        l.gain+=(want-l.gain)*(1.f-std::exp(-dt*9.f));
        Beat::hand.gains[i]=l.gain;
    }
    if(own)
    {
        mLift=llmax(0.f,mLift-dt);
        // By itself it plays for about two minutes, and then the needle goes up.
        if(!mByHand && gSavedSettings.getS32("AeloFrequencySong")==1 && !mHolding)mSince+=dt;
        const F32 rest=mByHand?1.f:unit((8.f*TURNED-mSince)/5.f);
        if(rest<1.f)for(auto& g:Beat::hand.gains)g*=rest;
        if(rest<=0.f){Beat::stop();sound("needle");}
    }
    Beat::hand.wind=mWind;
    Beat::hand.lift=unit(mLift/1.2f)*(mSolo==None?1.f:.22f);
    Beat::hand.crackle=own && mNeedle.x>.5f?.5f:0.f;
    Beat::update();
    // Its own song knows its beats; any other music is listened to.
    const F32 was=mBeat;
    mBeat*=std::exp(-6.5f*dt);
    if(Beat::active && mSync)
    {
        if(own)
        {
            const S32 bar=S32(Beat::where()/Beat::Beat);
            if(bar!=mBar && mLeaf[0].in && mLeaf[0].on)mBeat=1.f;
            mBar=bar;
        }
        else mBeat=llmax(mBeat,unit(Beat::pulse));
    }
    if(!mMotion)mBeat=0.f;
    if(mBeat>was)mBeat=llmin(1.f,mBeat);
    for(S32 i=0;i<8;++i)
    {
        auto& l=mLeaf[i];
        const F32 idle=mMotion && l.in?.05f+.04f*std::sin(.8f*mT+1.7f*i):0.f;
        const F32 heard=Beat::active && mSync && mMotion?unit(Beat::parts[i]*(mSolo==i?1.25f:1.f)):0.f;
        l.level+=(llmax(idle,heard)-l.level)*(1.f-std::exp(-dt*22.f));
    }
    AeloNativePremium::SignatureFinish::frequencyLevel=mSync && mMotion?unit(.6f*mBeat+.5f*mLeaf[7].level):0.f;
}

// ---------------------------------------------------------------- the arrival
// A needle and the dark. Then the song puts the deck together, blade by blade.
void Hud::arrive()
{
    mArriving=true;mAge=0.f;
    mLight=0.f;mLightTo=.10f;
    for(auto& l:mLeaf){l=Leaf();l.in=false;}
    mPanel.snap(0.f);mDome.snap(0.f);mTop.snap(0.f);mNeedle.snap(0.f);mRibs.snap(0.f);mRate.snap(0.f);
    sound("arrive");
    const S32 song=gSavedSettings.getS32("AeloFrequencySong");
    mSinging=song>0 && !mStream && setting("AeloFrequencySounds") && !setting("AeloFrequencyStopped") && !setting("MuteMusic") && !setting("MuteAudio") &&
        gSavedSettings.getF32("AudioLevelMusic")>.01f && gSavedSettings.getF32("AudioLevelMaster")>.01f;
    if(mSinging){mHere=false;gSavedSettings.setBOOL("AeloFrequencyHere",false);}
}
void Hud::finish()
{
    mArriving=false;
    for(auto& l:mLeaf){if(!l.in)l.out.snap(0.f);l.in=true;}
    mPanel.to=mDome.to=mTop.to=1.f;mLightTo=1.f;
    if(!mMotion){mPanel.snap(1.f);mDome.snap(1.f);mTop.snap(1.f);mLight=1.f;}
    mNeedle.to=running()?1.f:0.f;
}
void Hud::follow(F32 dt)
{
    mT+=dt;if(mT>7200.f){mT-=7200.f;for(auto& l:mLeaf)l.pluckAt=-99.f;}
    mAge+=dt;
    if(mArriving)
    {
        if(mAge>.15f)mNeedle.to=1.f;
        if(mSinging && mAge>.45f && !Beat::playing() && !Beat::play())mSinging=false;
        // It goes by the song itself. Without one it goes by the clock.
        const F32 at=!mSinging?mAge-1.f:Beat::active?Beat::where():mAge>4.f?mAge-4.f:-1.f;
        if(at>=0.f && mRibs.to<.5f){mRibs.to=1.f;mRibLeft=TURNED;mTop.to=1.f;}
        for(S32 i=0;i<8;++i)
        {
            auto& l=mLeaf[i];
            if(l.in || at<.06f+i*Beat::Beat)continue;
            l.in=true;l.out.x=-90.f;l.out.v=0.f;l.tilt.x=-.8f;
            strum(i,600.f+mX,50.f);sound("blade",i);
            mLightTo=.14f+.86f*(i+1)/8.f;
        }
        if(at>4.f*Beat::Beat)mDome.to=1.f;
        if(at>6.f*Beat::Beat)mPanel.to=1.f;
        if(at>8.f*Beat::Beat)finish();
    }
    // Without the pass nothing gets dark, so nothing has to wait for light.
    mLight+=(mLightTo-mLight)*(1.f-std::exp(-2.2f*dt));
    if(mLight>.997f)mLight=1.f;

    if(mHolding)
    {
        mHeld+=dt;
        mWind+=(unit((mHeld-.12f)/2.4f)-mWind)*(1.f-std::exp(-7.f*dt));
        if(mKeyed && mHeld>1.5f)drop(.65f);
    }
    else mWind*=std::exp(-9.f*dt);
    const bool on=running();
    if(!mArriving)mNeedle.to=on || mHolding?1.f:0.f;
    mRate.to=mHolding?.34f:on?1.f:.08f;mRate.go(dt,mMotion);
    if(mMotion){mSpin+=dt*(2.1f*mRate.x+mScratch);if(std::abs(mSpin)>4.f*F_PI)mSpin=std::remainder(mSpin,4.f*F_PI);}
    mScratch*=std::exp(-3.5f*dt);mShake*=std::exp(-3.5f*dt);mBright=llmax(0.f,mBright-2.2f*dt*llmax(.25f,mPower));

    // The point of the blade: alone for as long as you stay on it.
    const S32 at=mHot>=Blade && mHot<Hub?mHot:None;
    mSoloFor=at!=None && at==mFocus?mSoloFor+dt:0.f;
    if(at!=None && at!=mFocus)
    {
        choose(at,true);
        if(!mArriving){sound("focus",at);strum(at,560.f+mX,18.f);}
    }
    mFocus=at;
    mSolo=at!=None && mSoloFor>.22f && !mCovered?at:None;
    for(S32 i=0;i<8;++i)
    {
        auto& l=mLeaf[i];
        const bool lit=at==i || (mButton[Blade+i]->getVisible() && mButton[Blade+i]->hasFocus());
        l.heat.to=lit?1.f:0.f;l.heat.go(dt,mMotion);
        l.out.to=lit?11.f:l.open?5.f:0.f;l.out.go(dt,mMotion);
        l.size.to=mDown==Blade+i?.95f:1.f;l.size.go(dt,mMotion);
        l.tilt.go(dt,mMotion);
        mFlash[i]*=std::exp(-6.f*dt);
    }
    if(mRing>=0.f)
    {
        mRing+=dt*(1500.f+.9f*mRing);mRingPower*=std::exp(-.9f*dt);
        if(mRing>2100.f*llmax(1.f,mW/mK/WIDE)){mRing=-1.f;AeloTrio::letGo();}
    }
    if(mRibs.to>.5f && (mRibLeft-=dt)<0.f && !mHolding)mRibs.to=0.f;
    mRibs.go(dt,mMotion);
    for(auto* s:{&mNeedle,&mPanel,&mDome,&mTop,&mFold,&mRows})s->go(dt,mMotion);
    if(mMotion)mMouth.go(dt,true);else mMouth.snap(mMouth.to);
    light();
}
// The sun, the moon, and the sky outside. For you only.
void Hud::light()
{
    const bool was=Scene::active();
    Scene::update();
    if(was && !Scene::active()){mAuto=0;mWeight=0.f;mSet=-1.f;mSky.to=outside();}
    if(mFlip)
    {
        // Not before the picture of the old sky is kept.
        mFlipFor+=llmax(.001f,F32(mNow-mLast));
        if(mRing>=0.f && !AeloTrio::held() && mFlipFor<.25f){mRing=0.f;return;}
        mFlip=false;mWeight=0.f;
        const F32 to=mSky.to>.5f?0.f:1.f;
        mSet=-1.f;
        if(toSky(to))
        {
            mSky.snap(to);
            hint(Scene::custom(to<.5f)?"Your own sky, for you only":to>.5f?"Golden hour, for you only":"Midnight, for you only");
        }
        return;
    }
    if(mAuto && mSlide!=Dome && mNow>=mNextMix)
    {
        // A slow fade from one sky to the other, and back.
        const F32 since=mNextMix>0.?llclamp(F32(mNow-mNextMix)+1.f,0.f,3.f):0.f;
        mNextMix=mNow+1.;
        F32 to=mSky.to+mWay*since/(60.f*mAuto);
        if(to>=1.f){to=1.f;mWay=-1.f;}
        else if(to<=0.f){to=0.f;mWay=1.f;}
        mSky.to=to;
    }
}
void Hud::windows(bool first)
{
    bool came=false,went=false;
    for(S32 i=0;i<7;++i)
    {
        const bool on=shown(tools[i]);
        came=came || (on && !mLeaf[i].open);went=went || (!on && mLeaf[i].open);
        if(on!=mLeaf[i].open && !first)strum(i,mX+any(500.f,1000.f),on?24.f:-16.f);
        mLeaf[i].open=on;
    }
    if(first || mArriving)return;
    if(came)sound("open");
    else if(went)sound("close");
}

// ---------------------------------------------------------------- the world outside
void Hud::world() const
{
    const bool still=mRibs.x<.004f && mWind<.003f && mRing<0.f && mLight>=1.f && mBright<=0.f;
    if(!mMotion || !setting("AeloFrequencyWorld") || !usable() || (still && !mFlip)){if(!mFlip)AeloTrio::stop();return;}
    AeloTrio::Show s;
    s.theme=AeloTrio::FREQUENCY;
    s.width=mW/mK;s.height=mH/mK;s.scale=mK;s.time=mT;
    s.depth=true;s.noTags=mLight<.8f || mWind>.3f || (mRing>=0.f && mRing<900.f);
    const Spot c=wheel();
    s.set(0,mRibs.x,mWind,mBeat*(.35f+.65f*unit(mRibs.x)),mLight);
    s.set(1,mBright,llmax(0.f,mRing),mRing>=0.f?mRingPower:0.f,mRing>=0.f && AeloTrio::held()?1.f:0.f);
    s.set(2,c.x,c.y,unit(mSky.x),1.f);
    s.set(3,mLeaf[0].level,mLeaf[1].level,mLeaf[2].level,mLeaf[3].level);
    s.set(4,mLeaf[4].level,mLeaf[5].level,mLeaf[6].level,mLeaf[7].level);
    s.used=5;
    AeloTrio::show(s);
}

// ---------------------------------------------------------------- sliding
void Hud::change(S32 id,F32 value)
{
    const F32 level=unit(value);
    if(id==Dome)
    {
        mAuto=0;
        if(S32(16.f*level)!=S32(16.f*mSky.to))sound("tick",llclamp(S32(5.f*level),0,4));
        if(!Scene::active() && mWeight<=0.f)mWeight=1.f;
        mSky.to=level;mSet=llmax(mSet,-1.f);
        return;
    }
    const S32 i=id-Fader;
    if(i<0 || i>3)return;
    const F32 was=mFader[i].at.to;
    if(i==3)
    {
        if(AurexaRLV::blocked("setenv")){hint("Exposure unavailable");return;}
        gSavedSettings.setF32("RenderExposure",std::exp2(2.f*level-1.f));
    }
    else
    {
        if(level>0.f && setting(mutes[i]))gSavedSettings.setBOOL(mutes[i],false);
        gSavedSettings.setF32(volumes[i],level);
    }
    mFader[i].at.to=level;
    if(S32(24.f*level)!=S32(24.f*was))sound("tick",llclamp(S32(5.f*level),0,4));
}
void Hud::slide(S32 px,S32 py)
{
    const F32 x=px/mK,y=(mH-py)/mK;
    if(mSlide==Size)mSize.slide(px);
    else if(mSlide==Dome)
    {
        const Spot o=dome();
        const F32 dy=o.y-10.f-y,dx=x-o.x;
        F32 a=std::atan2(llmax(0.f,dy)/74.f,dx/128.f);
        change(Dome,((F_PI-a)/F_PI-.14f)/.72f);
    }
    else if(mSlide>=Fader && mSlide<Channel)change(mSlide,(desk().y+250.f-y)/160.f);
}
void Hud::nudge(S32 id,S32 steps)
{
    if(id==Size){mSize.nudge(steps,mNow);sound("tick",steps>0?3:1);}
    else if(id==Dome)change(id,mSky.to+.08f*steps);
    else if(id>=Fader && id<Channel)change(id,.05f*(ll_round(20.f*mFader[id-Fader].at.to)+steps));
}

// ---------------------------------------------------------------- choosing
void Hud::activate(S32 id,bool keyed)
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !mFocused || !usable())return;
    if(keyed && id<Close)press(id);
    if(id==Hub)id=Blade+mChosen;
    if(id<Hub)
    {
        if(tools[id]==ToolCount){if(mDirectory)mDirectory();}
        else if(!open(tools[id],mLaunch))hint(std::string(names[id])+" is unavailable now");
        return;
    }
    switch(id)
    {
        case Record:if(keyed && !mHolding){hold();mKeyed=true;}return;
        case Dome:if(keyed)change(Dome,mSky.to>.5f?0.f:1.f);return;
        case Brand:case Close:settings();return;
        case Region:if(!open(Places,mLaunch))hint("Places is unavailable now");return;
        case Wallet:LLBuyCurrencyHTML::openCurrencyFloater();return;
        case Alerts:LLFloaterReg::toggleInstance("notification_well_window");return;
        case Talk:if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;
        case PlayTrack:
        {
            const bool on=running();
            mByHand=true;mSince=0.f;
            if(!mHere)gSavedSettings.setBOOL("AeloFrequencyStopped",on);
            if(on){stopMusic();sound("needle");}
            else if(!startMusic())hint(mHere?"There is no music on this land":"Velvet Rain could not start. Check your sound output.");
            else if(setting("MuteMusic") || gSavedSettings.getF32("AudioLevelMusic")<=0.f)hint("Your music volume is off");
            else sound("needle");
            return;
        }
        case Source:
        {
            // Carry on playing, from the other place.
            const bool on=running();
            if(on && !mHere)Beat::stop();
            mHere=!mHere;mByHand=true;
            gSavedSettings.setBOOL("AeloFrequencyHere",mHere);
            if(on && !startMusic())hint("There is no music on this land");
            else hint(mHere?"The deck follows the music here":"The deck plays Velvet Rain");
            return;
        }
        case Tab:case Tab+1:case Tab+2:
            mTab=id-Tab;
            gSavedSettings.setBOOL("AeloFrequencyPadBank",mTab==2);
            if(!setting("AeloFrequencyMixer"))gSavedSettings.setBOOL("AeloFrequencyMixer",true);
            if(mTab==2 && !setting("AeloFrequencyPadsSeen"))
            {
                gSavedSettings.setBOOL("AeloFrequencyPadsSeen",true);
                hint("Right-click a pad to change its tool");
            }
            return;
        case Fold:gSavedSettings.setBOOL("AeloFrequencyMixer",!setting("AeloFrequencyMixer"));return;
        case Look:settings();LLFloaterReg::showInstance("aurexa_theme");return;
        case Size:return;
        default:break;
    }
    if(id>=Channel && id<Pad)
    {
        const S32 i=id-Channel;
        if(i==3)change(Fader+3,.5f);
        else gSavedSettings.setBOOL(mutes[i],!setting(mutes[i]));
        sound("tick",i==3 || setting(mutes[llmin(i,2)])?1:3);
        return;
    }
    if(id>=Pad && id<Close)
    {
        const S32 i=id-Pad;
        if(mTab==1)mute(i);
        else if(!mLaunch(padTools[mPads[i]].id,false))hint(std::string(padTools[mPads[i]].name)+" is unavailable now");
        return;
    }
    switch(id)
    {
        case Motion:case Sound:case Sync:case World:
        {
            const char* key=id==Motion?"AeloFrequencyMotion":id==Sound?"AeloFrequencySounds":id==Sync?"AeloFrequencyBeatSync":"AeloFrequencyWorld";
            const bool on=!setting(key);
            if(!on)sound("tick",1);
            gSavedSettings.setBOOL(key,on);
            if(on)sound("tick",3);
            if(id==World && !on)AeloTrio::stop();
            return;
        }
        case Song:
        {
            const S32 next=(gSavedSettings.getS32("AeloFrequencySong")+1)%3;
            gSavedSettings.setS32("AeloFrequencySong",next);
            if(next==0 && !mByHand)Beat::stop();
            mSince=0.f;sound("tick",1+next);
            return;
        }
        case Auto:
            mAuto=mAuto==0?5:mAuto==5?15:mAuto==15?30:0;
            mNextMix=0.;mWay=mSky.to>=.5f?-1.f:1.f;
            if(mAuto && !Scene::active())mWeight=1.f;
            if(mAuto)mSet=-1.f;
            sound("tick",mAuto?3:1);
            return;
        case KeepDay:case KeepNight:
            if(Scene::capture(id==KeepNight)){sound("on");hint(id==KeepDay?"The sun now brings this sky":"The moon now brings this sky");}
            else hint("This sky cannot be kept");
            return;
        case Restore:mAuto=0;mWeight=0.f;Scene::reset();mSet=-1.f;mSky.to=outside();sound("off");hint("This is the sky here again");return;
        case Defaults:
            if(mConfirm<=mNow){hint("Press again to clear both of your own skies");mConfirm=mNow+3.;return;}
            mAuto=0;mWeight=0.f;Scene::defaults();mSet=-1.f;mSky.to=outside();mConfirm=0.;sound("off");hint("Golden hour and Midnight are back");
            return;
        default:return;
    }
}

// ---------------------------------------------------------------- the pointer
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDown!=None || mSlide!=None || mHolding)return true;
    const S32 id=hit(x,y);
    if(id!=None)AurexaAudio::reserveSignatureClick();
    if(mSettings)
    {
        const LLRect sheet(ll_round(mPanelX),mH-ll_round(mPanelY),ll_round(mPanelX+mPanelW*mUnit),mH-ll_round(mPanelY+mPanelH*mUnit));
        if(!sheet.pointInRect(x,y)){settings();return true;}
        if(id==Size && mFocused)
        {
            mButton[Size]->setFocus(true);
            if(mSize.over(x)){mSlide=Size;gFocusMgr.setMouseCapture(this);slide(x,y);}
            return true;
        }
        LLPanel::handleMouseDown(x,y,mask);
        return true;
    }
    if(!mFocused || !usable())return LLPanel::handleMouseDown(x,y,mask);
    if(id==None)
    {
        const F32 px=x/mK,py=(mH-y)/mK;
        // A string can be plucked. Everywhere else the click is for the world.
        if(const S32 i=stringAt(px,py,6.f);i!=None){strum(i,px,34.f);sound("pluck",i);return true;}
        const Spot m=desk(),c=wheel();
        const bool deck=apart(px,py,c.x,c.y)<reach+14.f || (roomy() && mPanel.x>.6f && px>m.x && px<m.x+432.f && py>m.y);
        return deck || LLPanel::handleMouseDown(x,y,mask);
    }
    // Whoever has seen it begin before need not wait.
    if(mArriving)finish();
    gFocusMgr.setMouseCapture(this);
    if(id==Record){hold();return true;}
    if(id==Dome || (id>=Fader && id<Channel)){mSlide=id;slide(x,y);return true;}
    mDown=id;
    if(id==Talk && LLVoiceClient::getInstance()->voiceEnabled())mTalking=mLaunch("speak",false);
    press(id);
    return true;
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mHolding)
    {
        const F32 held=mHeld;
        letGo();
        if(held>=.3f)drop(llclamp(held/2.4f,.25f,1.f));
        else {mScratch=6.f;sound("scratch",1);}
        return true;
    }
    if(mSlide!=None){letGo();return true;}
    if(mDown!=None)
    {
        const S32 id=mDown;
        letGo();
        if(hit(x,y)==id)
        {
            const AeloAppearance::ScopedWindowOrigin origin(mBox[id]);
            activate(id);
        }
        return true;
    }
    return LLPanel::handleMouseUp(x,y,mask) || mSettings;
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mSlide!=None){slide(x,y);getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    if(mHolding || mDown!=None){getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    if(hit(x,y)!=None){getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    return LLPanel::handleHover(x,y,mask) || mSettings;
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id==None || !usable())return LLPanel::handleRightMouseDown(x,y,mask) || mSettings;
    if(id<Hub){mute(id);return true;}
    if(id>=Pad && id<Close){if(mTab==1)mute(id-Pad);else nextPad(id-Pad);return true;}
    if(id>=Fader && id<Pad)
    {
        sound("press",1);
        LLFloaterReg::showInstance(id==Fader+3 || id==Channel+3?"aelo_graphics":"aelo_volume_mixer");
        return true;
    }
    switch(id)
    {
        case Hub:mute(mChosen);return true;
        case Record:activate(PlayTrack);return true;
        case Dome:activate(Restore);return true;
        case Brand:sound("press",1);LLFloaterReg::showInstance("aurexa_theme");return true;
        case Region:if(!AurexaRLV::blocked("showloc")){sound("press",1);LLFloaterReg::toggleInstance("world_map");}return true;
        case PlayTrack:case Source:sound("press",1);LLFloaterReg::toggleInstance("aelo_volume_mixer");return true;
        case Wallet:sound("press",1);gSavedSettings.setBOOL("ObscureBalanceInStatusBar",!setting("ObscureBalanceInStatusBar"));mNews.at=0.;return true;
        case Alerts:activate(Alerts);return true;
        case Talk:sound("press",1);LLFloaterReg::showInstance("chat_voice");return true;
        case Size:mSize.reset(mNow);sound("tick",2);return true;
        default:return true;
    }
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    const S32 id=hit(x,y);
    if(!clicks || id==None || !usable())return LLPanel::handleScrollWheel(x,y,clicks) || mSettings;
    const S32 way=clicks>0?1:-1;
    if(id==Size){nudge(id,-way);return true;}
    if(mSettings)return true;
    if(id<=Record)
    {
        choose(mChosen+way);
        mScratch=5.f*way;
        strum(mChosen,620.f+mX,24.f);mLeaf[mChosen].out.hit(16.f);
        return true;
    }
    if(id==Dome || (id>=Fader && id<Channel)){nudge(id,-way);return true;}
    return LLPanel::handleScrollWheel(x,y,clicks);
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mask!=MASK_NONE)return false;
    if(code==KEY_ESCAPE)
    {
        if(mHolding || mSlide!=None || mDown!=None){letGo();return true;}
        if(mSettings){if(!repeated)settings();return true;}
        if(mArriving){finish();return true;}
        return false;
    }
    if(!gFocusMgr.childHasKeyboardFocus(this))return false;
    if(code>='1' && code<='8' && !mSettings && !repeated){activate(Blade+code-'1',true);return true;}
    const S32 way=code==KEY_LEFT || code==KEY_DOWN?-1:code==KEY_RIGHT || code==KEY_UP?1:0;
    if(!way)return false;
    for(S32 i=0;i<Count;++i)
    {
        if(!mButton[i]->getVisible() || !mButton[i]->hasFocus())continue;
        if(i==Size || i==Dome || (i>=Fader && i<Channel)){nudge(i,way);return true;}
        if(i<Hub){choose(i+way);mButton[Blade+mChosen]->setFocus(true);return true;}
        if(i==Hub){choose(mChosen+way);return true;}
        return false;
    }
    return false;
}

// ---------------------------------------------------------------- every frame
void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mOwner!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion() && setting("AeloFrequencyMotion");
    mNow=LLFrameTimer::getElapsedSeconds();
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    if(first)
    {
        sleep();
        mOwner=gAgentID;mLogin=gAgent.getSessionID();
        mW=w;mH=h;
        readPads();
        mTab=setting("AeloFrequencyPadBank")?2:0;
        mHere=setting("AeloFrequencyHere");
        mStream=LLViewerMedia::getInstance()->isParcelAudioPlaying();
        // The dome shows the sky you stand under.
        mSky.snap(outside());
        mFold.snap(setting("AeloFrequencyMixer")?0.f:1.f);
    }
    if((mDown!=None || mSlide!=None || mHolding) && (!mFocused || w!=mW || h!=mH || LLModalDialog::activeCount()))letGo();
    if(mTalking && mDown!=Talk)endVoice();
    mW=w;mH=h;
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;

    mSize.step(fitOf(mW,mH),mSettings,mSlide==Size,mHot==Size,mNow,dt,mMotion);
    mK=fitOf(mW,mH).now();
    mFar=mW/mK-WIDE;mX=.5f*mFar;mY=mH/mK-HIGH;
    mPen.look();
    if(first)
    {
        if(mMotion && usable())arrive();
        else finish();
    }

    const auto before=mNews.unread;
    if(mNews.read(mNow,mFocused)>0 && !first && before>=0)
    {
        mBadge=0.f;mLeaf[3].size.hit(-6.f);
        strum(3,mX+700.f,40.f);sound("select",3);
    }
    if(mNews.changed==mNow && !mNews.hidden)sound(mNews.change>0?"pay":"send");
    mBadge+=dt;
    // Music that starts on this land goes before a song nobody asked for.
    const bool stream=LLViewerMedia::getInstance()->isParcelAudioPlaying();
    if(stream && !mStream && !mHere && !mByHand)
    {
        Beat::stop();mHere=true;
        gSavedSettings.setBOOL("AeloFrequencyHere",true);
    }
    mStream=stream;

    for(S32 i=0;i<4;++i)
    {
        const F32 level=i<3?gSavedSettings.getF32(volumes[i]):.5f+.5f*std::log2(llmax(.5f,gSavedSettings.getF32("RenderExposure")));
        mFader[i].muted=i<3 && setting(mutes[i]);
        mFader[i].at.to=unit(level);mFader[i].at.go(dt,mMotion);
        mFader[i].heat.to=mHot==Fader+i || mSlide==Fader+i || mButton[Fader+i]->hasFocus()?1.f:0.f;mFader[i].heat.go(dt,mMotion);
    }
    mFold.to=setting("AeloFrequencyMixer")?0.f:1.f;
    mMouth.to=mSettings?1.f:0.f;
    mRows.to=mTab?1.f:0.f;
    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    mHeading=std::atan2(forward.mV[0],forward.mV[1]);

    const LLCoordGL old=mMouse;
    mMouse=mouse;mCovered=covered;
    follow(dt);
    mSky.go(dt,mMotion);
    if(mSlide==Dome || mAuto || mWeight>0.f || (Scene::active() && mSet>=0.f && std::abs(mSky.x-mSet)>.002f))
    {
        mWeight=llmax(0.f,mWeight-dt/.85f);
        if(mSet>-2.f && (std::abs(mSky.x-mSet)>.002f || mWeight>0.f))toSky(unit(mSky.x));
    }
    music(dt);
    layout();
    // The pointer brushes the strings on its way.
    if(mMotion && !covered && !mSettings && mDown==None && mSlide==None && !first)
    {
        const F32 ax=old.mX/mK,ay=(mH-old.mY)/mK,bx=mouse.mX/mK,by=(mH-mouse.mY)/mK;
        if(ay!=by && roomy() && llmax(ay,by)>640.f+mY && bx>wheel().x+reach+10.f && bx<desk().x)
            for(S32 i=0;i<8;++i)
                if(mLeaf[i].in && (ay-along(i,ax))*(by-along(i,bx))<0.f && mT-mLeaf[i].pluckAt>.12f)strum(i,bx,llclamp(.8f*(by-ay),-20.f,20.f));
    }
    mHot=mSlide!=None?mSlide:mHolding?S32(Record):mDown!=None?mDown:covered || !mFocused?S32(None):hit(mouse.mX,mouse.mY);
    for(S32 i=0;i<Count;++i)
    {
        mHover[i].to=mHot==i || (mButton[i]->getVisible() && mButton[i]->hasFocus())?1.f:0.f;
        mHover[i].go(dt,mMotion);
    }
    for(S32 i=0;i<4;++i)
    {
        const F32 to=setting(i==0?"AeloFrequencyMotion":i==1?"AeloFrequencySounds":i==2?"AeloFrequencyBeatSync":"AeloFrequencyWorld")?1.f:0.f;
        mSwitch[i]+=(to-mSwitch[i])*(mMotion && !first?1.f-std::exp(-14.f*dt):1.f);
    }
    windows(first);
    world();
    mLast=mNow;
}
