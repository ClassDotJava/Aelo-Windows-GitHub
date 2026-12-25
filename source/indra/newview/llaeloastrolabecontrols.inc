// SPDX-License-Identifier: LGPL-2.1-only
// What MERIDIAN does: the medallions on their golden rails, the watch that is
// turned and the sky that turns with it, the people in the star chart, mail and
// money that fall as stars, and how it all arrives.

// ---------------------------------------------------------------- the plan
F32 Hud::contour(S32 cut,F32 a)
{
    const F32 f=fraction(a/F_TWO_PI)*Art::ROUND;
    const S32 i=S32(f)%Art::ROUND;
    return mixed(Art::CUT[cut][i],Art::CUT[cut][(i+1)%Art::ROUND],f-std::floor(f));
}
void Hud::set()
{
    const auto put=[&](S32 id,F32 x,F32 y,F32 r,S32 cut,S32 lane,S32 order){auto& m=mMedal[id];m.x=x;m.y=y;m.r=r;m.cut=cut;m.lane=lane;m.order=order;};
    for(S32 i=0;i<10;++i)
    {
        const S32 k=i<5?4-i:i-5;
        const F32 off=152.f+93.f*k;
        put(Key+i,cx()+(i<5?-off:off),low()-rise((off-WingFrom)/WingSpan),34.f,k%2?2:1,Wings,k);
    }
    for(S32 i=0;i<4;++i)
    {
        put(Nav+i,41.f+Pitch*i,quarter(i/3.f),25.f,0,West,i);
        put(Snd+i,right()-41.f-Pitch*i,quarter(i/3.f),25.f,0,East,i);
        static constexpr F32 at[]={-164.f,164.f,-206.f,206.f};
        put(Top+i,cx()+at[i],29.f,15.5f,0,Lip,2);
    }
    for(S32 i=0;i<7;++i){const F32 u=.3f*(i-3);put(Hour+i,cx()+u*Span,drop(u)+5.f*(1.f-u*u),19.f,0,Lip,std::abs(i-3));}
    put(Me,51.f,48.f,31.f,0,West,0);
    put(Bell,right()-51.f,48.f,31.f,0,East,0);
}
F32 Hud::wave(S32 lane,F32 x,F32 y) const
{
    const auto& w=mWave[lane];
    const F32 a=mT-w.t;
    if(a>1.35f || a<0.f)return 0.f;
    const F32 z=(apart(x,y,w.x,w.y)-18.f-560.f*a)/46.f;
    return std::exp(-z*z)*unit((1.35f-a)*1.6f);
}
void Hud::everywhere()
{
    strike(West,0.f,0.f);strike(East,right(),0.f);strike(Lip,cx(),0.f);strike(Wings,cx(),watchY());
}
Spot Hud::place(const Medal& m,F32& alpha) const
{
    const F32 u=up(m),l=wave(m.lane,m.x,m.y);
    const bool below=m.lane==Wings;
    alpha=u*unit(mOut.x);
    return {m.x,m.y+(below?12.f:-10.f)*(1.f-u)-(below?6.f:-4.f)*l+hidden(below)};
}

// ---------------------------------------------------------------- the hours
std::string Hud::told(F32 hour)
{
    const S32 m=S32(Hours::wrap(hour)*60.f+.01f)%1440,h=m/60;
    if(gSavedSettings.getBOOL("Use24HourClock"))return llformat("%02d:%02d",h,m%60);
    return llformat("%d:%02d",h%12?h%12:12,m%60);
}
namespace
{
// Where on the lip of the chart the sun stands at an hour: each of the four lies on its own key.
constexpr F32 lipHours[]={0.f,6.25f,12.5f,18.7f,23.25f,24.f},lipSpots[]={-.97f,-.3f,0.f,.3f,.6f,.97f};
}
F32 Hud::lipAt(F32 hour) const
{
    const F32 h=Hours::wrap(hour);
    S32 i=1;
    while(i<5 && h>lipHours[i])++i;
    return mixed(lipSpots[i-1],lipSpots[i],(h-lipHours[i-1])/(lipHours[i]-lipHours[i-1]));
}
F32 Hud::hourAtLip(F32 u) const
{
    u=llclamp(u,-.96f,.96f);
    S32 i=1;
    while(i<5 && u>lipSpots[i])++i;
    return mixed(lipHours[i-1],lipHours[i],(u-lipSpots[i-1])/(lipSpots[i]-lipSpots[i-1]));
}
F32 Hud::heading() const
{
    const auto ahead=LLViewerCamera::getInstance()->getAtAxis();
    return std::atan2(ahead.mV[VY],ahead.mV[VX]);
}
F32 Hud::goal() const
{
    switch(mode())
    {
        case Clock::Region:return mT<mLandUntil?mLandHour:Clock::regionHour();
        case Clock::Fixed:{const F32 h=gSavedSettings.getF32("AeloMeridianHour");return std::isfinite(h)?Hours::wrap(h):18.7f;}
        case Clock::Tour:return mHour;
        default:return Clock::deviceHour();
    }
}
void Hud::sweep(F32 to,F32 lasts,bool soft)
{
    F32 k=Hours::wrap(to-mHour);
    if(k>12.f)k-=24.f;
    if(!mMotion || std::abs(k)<.01f){mSweep.on=false;mHour=Hours::wrap(mHour+k);return;}
    mSweep={true,soft,false,mHour,mHour+k,mT,soft?lasts:lasts*llclamp(.45f+std::abs(k)/14.f,.5f,2.4f)};
}
void Hud::keep()
{
    Clock::setHour(mHour,false);
    mModeSeen=Clock::Fixed;mFixedSeen=gSavedSettings.getF32("AeloMeridianHour");
}
void Hud::take()
{
    mSweep.on=false;mActed=true;
    if(mode()!=Clock::Fixed)keep();
}
void Hud::release()
{
    mActed=false;mBefore=0.f;
    if(!Above::active())return;
    mLandHour=Above::underneath();mLandUntil=mT+6.f;
    Above::reset(mMotion);mWasLit=false;
}
void Hud::choose(S32 i)
{
    const auto& h=hours[i];
    if(h.mode==Clock::Tour)
    {
        if(mode()==Clock::Tour){Clock::setHour(mHour,false);sound("off");hint("The sky stays where it is");return;}
        if(!mMotion){hint("Turn on Motion to see a whole day go by");sound("none");return;}
        if(AurexaRLV::blocked("setenv"))hint("The sky cannot change now, but the watch can");
        else hint("A whole day in one go · Press it again to stop it where it is",4.f);
        Clock::setMode(Clock::Tour);sound("lift");
        return;
    }
    if(h.mode==Clock::Fixed){Clock::setHour(h.hour,false);mActed=true;return;}
    release();
    Clock::setMode(h.mode);
    sweep(goal());
    mModeSeen=h.mode;
    hint(h.mode==Clock::Region?"The hour of this land, and its own sky":"Your own clock, and the sky of this land");
}
void Hud::turn(F32 steps)
{
    const F32 from=mSweep.on && mSweep.soft?mSweep.to:mHour;
    take();
    if(!mMotion){mHour=Hours::wrap(from+.6f*steps);keep();return;}
    mSweep={true,true,false,mHour,from+.6f*steps,mT,.35f};
}
// Ticks, noon and midnight, and the sun as it comes and goes.
void Hud::bells(F32 before)
{
    const bool day=mode()==Clock::Tour;
    if(mGrab==Nothing && !mSweep.on && !day)return;
    const auto passed=[&](F32 at,F32 each){return std::floor((before-at)/each)!=std::floor((mHour-at)/each);};
    if(passed(0.f,day?1.f:.25f) && mT-mTickAt>(mGrab!=Nothing?.035f:.07f)){mTickAt=mT;sound("tick",S32(std::floor(4.f*Hours::wrap(mHour)))%5);}
    if(std::abs(mHour-before)>3.f || mSweep.trip)return;
    if(passed(0.f,12.f) && mT-mNoon>.9f)
    {
        const F32 n=Hours::wrap(mHour);
        const bool midnight=n<6.f || n>18.f;
        mNoon=mStruck=mT;everywhere();
        sound(midnight?"midnight":"noon");
    }
    if(passed(6.f,24.f) && mT-mSunAt>1.2f){mSunAt=mT;sound("sunrise");}
    if(passed(19.5f,24.f) && mT-mSunAt>1.2f){mSunAt=mT;sound("moonrise");}
}
void Hud::hold(F32 dt)
{
    // Your hand turns it between two frames, so the bells start from the last one.
    const F32 before=mHeard;
    const S32 now=mode();
    const F32 saved=gSavedSettings.getF32("AeloMeridianHour");
    if(mModeSeen<0){mModeSeen=now;mFixedSeen=saved;}
    // An hour was chosen: on a key here, or in the observatory.
    else if(mGrab==Nothing && !(mSweep.on && mSweep.soft) && (now!=mModeSeen || (now==Clock::Fixed && std::abs(saved-mFixedSeen)>.0005f)))
    {
        mModeSeen=now;mFixedSeen=saved;
        if(now>=Clock::Fixed)mActed=true;else release();
        if(now!=Clock::Tour)sweep(goal());else mSweep.on=false;
    }
    if(mSweep.on)
    {
        const F32 u=unit((mT-mSweep.t)/mSweep.lasts),e=mSweep.trip?mixed(u,ramp(0.f,1.f,u),.7f):ramp(0.f,1.f,u);
        mHour=mixed(mSweep.from,mSweep.to,e);
        if(!mSweep.soft)mWake.to=u<.86f?1.f:0.f;
        if(u>=1.f)
        {
            mSweep.on=false;
            if(mSweep.soft)keep();
            else{mStruck=mT;strike(Wings,cx(),watchY());if(!mSweep.trip)sound("row",2);}
        }
    }
    else if(mGrab==Nothing)
    {
        if(now==Clock::Tour){if(mFocused)mHour+=1.15f*dt;mWake.to=.8f;}
        else{mHour=goal();mWake.to=0.f;}
    }
    bells(before);
    mSweep.trip=mSweep.trip && mSweep.on;
    if(mGrab==Nothing && !mSweep.on)mHour=Hours::wrap(mHour);
    mHeard=mHour;
    Clock::lead(mHour);
}
// The sky outside goes with the watch, for you only, from the moment you turn it.
void Hud::sky(F32 dt)
{
    const bool was=Above::active();
    Above::update();
    const auto* region=gAgent.getRegion();
    const LLUUID here=region?region->getRegionID():LLUUID::null;
    if(was && !Above::active())
    {
        // Another land: the hour comes along. A sky editor goes first.
        if(here==mRegion && here.notNull()){mActed=false;hint("The sky of this land is back");}
        else {mBefore=0.f;mLit=-99.f;}
    }
    mRegion=here;
    const bool want=mActed && mode()>=Clock::Fixed && setting("AeloMeridianSky") && !mGone && region && usable();
    if(!want)
    {
        if(Above::active()){mLandHour=Above::underneath();mLandUntil=mT+6.f;Above::reset(mMotion);}
        mWasLit=false;
        return;
    }
    if(!Above::active())
    {
        if(!mWasLit)mBefore=mMotion?1.f:0.f;
        mAim=heading();mLit=-99.f;
    }
    if(mBefore>0.f)mBefore=llmax(0.f,mBefore-dt/1.1f);
    if(Above::active() && mBefore<=0.f && std::abs(mLit-mHour)<.0015f)return;
    if(Above::set(mHour,mAim,Clock::regionHour(),mBefore)){mLit=mBefore>0.f?-99.f:mHour;mWasLit=true;return;}
    mActed=mWasLit=false;
    hint(AurexaRLV::blocked("setenv")?"The sky cannot be changed here":"Close the open sky editor to turn the sky");
}
// Only the sky lies behind the pointer, and the sun is there.
bool Hud::sunFree(S32 px,S32 py) const
{
    if(!mMotion || !setting("AeloMeridianWorld") || !setting("AeloMeridianSky") || !AeloTrio::active(AeloTrio::MERIDIAN) || AurexaRLV::blocked("setenv"))return false;
    const auto& s=AeloTrio::seen();
    if(!s.sun || apart(px/mK,(mH-py)/mK,s.sunX,s.sunY)>40.f)return false;
    S32 x=0,y=0;
    localPointToScreen(px,py,&x,&y);
    LLVector3d ground;
    return !gViewerWindow->cursorIntersect(x,y,512.f,nullptr,-1,false,false,true,false) && !gViewerWindow->mousePointOnLandGlobal(x,y,&ground);
}

// ---------------------------------------------------------------- where everything is
bool Hud::lit(S32 id) const
{
    if(id<Nav)return tools[id]!=ToolCount && shown(tools[id]);
    if(id<Snd)return shown(navs[id-Nav]);
    if(id==Snd)return mTalking || LLVoiceClient::getInstance()->getUserPTTState();
    if(id==Snd+1)return setting("MuteAudio");
    if(id<Hour)return shown(id==Snd+2?Mixer:Settings);
    if(id<Top)
    {
        const auto& h=hours[id-Hour];
        return h.mode==mode() && (h.mode!=Clock::Fixed || std::abs(gSavedSettings.getF32("AeloMeridianHour")-h.hour)<.03f) && !(h.mode==Clock::Fixed && mGrab!=Nothing);
    }
    if(id==Top+2)return shown(Search);
    if(id==Top+3)return mHeart;
    return id==Bell && LLFloaterReg::instanceVisible("notification_well_window");
}
S32 Hud::starAt(F32 x,F32 y) const
{
    S32 best=None;
    F32 most=15.f;
    const Spot c=chart();
    for(S32 i=0;i<S32(mStars.size());++i)if(const F32 d=apart(x-c.x,y-c.y,mStars[i].ax,mStars[i].ay);d<most){most=d;best=i;}
    return best;
}
S32 Hud::hit(S32 px,S32 py) const
{
    if(mSettings)
    {
        for(S32 i=Close;i<Count;++i)if(!mBox[i].isEmpty() && mBox[i].pointInRect(px,py))return i;
        return None;
    }
    if(!usable())return None;
    const F32 x=px/mK,y=(mH-py)/mK;
    if(mOut.x<.6f)return !mBox[Sliver].isEmpty() && mBox[Sliver].pointInRect(px,py)?S32(Sliver):S32(None);
    for(S32 i=0;i<Medals;++i)
    {
        const auto& m=mMedal[i];
        F32 a=0.f;
        const Spot p=place(m,a);
        if(a<.6f)continue;
        if(apart(x,y,p.x,p.y)<m.r+3.f || (i<Nav && std::abs(x-p.x)<m.r+8.f && y>p.y && y<p.y+m.r+26.f))return i;
    }
    if(const F32 d=apart(x,y,cx(),watchY());d<Radius+8.f)return d<.60f*Radius?S32(Middle):S32(Rim);
    if(const Spot c=chart();apart(x,y,c.x,c.y)<chartR+4.f)return Chart;
    for(const S32 i:{S32(Home),S32(Wallet),S32(Now),S32(Frames),S32(Place),S32(Sale),S32(Free)})if(!mBox[i].isEmpty() && mBox[i].pointInRect(px,py))return i;
    return None;
}
// The enamel lies over the world: a click on it is not for what is behind.
bool Hud::body(F32 x,F32 y) const
{
    if(mOut.x<.6f)return false;
    if(const F32 u=(x-cx())/Span;std::abs(u)<1.f && y<drop(u)+4.f)return true;
    for(const F32 d:{x,right()-x})if(d>=0.f && d<216.f && y<leaf(d/216.f))return true;
    return false;
}
void Hud::layout()
{
    mBox={};
    set();
    if(usable())
    {
        const auto box=[&](F32 x,F32 y,F32 w,F32 h){return LLRect(ll_round(x*mK),mH-ll_round(y*mK),ll_round((x+w)*mK),mH-ll_round((y+h)*mK));};
        const auto round=[&](F32 x,F32 y,F32 r){return box(x-r,y-r,2.f*r,2.f*r);};
        if(mQuiet)mBox[Sliver]=box(cx()-190.f,0.f,380.f,42.f);
        else if(mOpened)
        {
            for(S32 i=0;i<Medals;++i)mBox[i]=round(mMedal[i].x,mMedal[i].y,mMedal[i].r);
            mBox[Home]=box(90.f,12.f,112.f,30.f);mBox[Wallet]=box(90.f,43.f,112.f,22.f);
            mBox[Now]=box(right()-216.f,12.f,124.f,30.f);mBox[Frames]=box(right()-190.f,43.f,98.f,22.f);
            mBox[Place]=box(cx()-140.f,6.f,280.f,48.f);
            mBox[Rim]=round(cx(),watchY(),Radius);mBox[Middle]=round(cx(),watchY(),.5f*Radius);
            const Spot c=chart();
            mBox[Chart]=round(c.x,c.y,chartR);
            F32 y=142.f;
            if(mSale>=0){mBox[Sale]=box(cx()-100.f,y,200.f,26.f);y+=30.f;}
            if(mFree)mBox[Free]=box(cx()-100.f,y,200.f,26.f);
        }
        // The settings have a size of their own: see SignatureSize::Line.
        constexpr F32 across=348.f,each=31.f,high=126.f+each*(Count-Choice)+18.f;
        const F32 p=llclamp(mSize.sheet>0.f?mSize.sheet:mK,.5f,1.5f),u=mUnit=llclamp(llmin(p,(mH-52.f)/high),.60f,1.25f);
        mPanelW=across;mPanelH=high;
        mPanelX=llclamp(mW-(across+42.f)*u,8.f,llmax(8.f,mW-across*u-8.f));
        mPanelY=llclamp(166.f*mK,42.f*u,llmax(42.f*u,mH-high*u-10.f));
        const auto on=[&](F32 x,F32 y,F32 w,F32 h){return LLRect(ll_round(mPanelX+x*u),mH-ll_round(mPanelY+y*u),ll_round(mPanelX+(x+w)*u),mH-ll_round(mPanelY+(y+h)*u));};
        mFrom=mPanelX+136.f*u;mTo=mPanelX+(across-78.f)*u;
        mSize.run(mFrom,mTo);
        if(mSettings)
        {
            mBox[Close]=on(across-42.f,12.f,30.f,30.f);
            for(S32 i=0;i<Count-Choice;++i)mBox[Choice+i]=on(14.f,126.f+each*i,across-28.f,each-1.f);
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
    if(mGrab!=Nothing && mGrab!=TheMiddle)keep();
    mDown=None;mGrab=Nothing;mSlide=false;mHeld.to=0.f;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}
void Hud::onMouseCaptureLost()
{
    if(mGrab!=Nothing && mGrab!=TheMiddle)keep();
    mDown=None;mGrab=Nothing;mSlide=false;mHeld.to=0.f;
    endVoice();
    LLPanel::onMouseCaptureLost();
}

// ---------------------------------------------------------------- coming and going
void Hud::sleep()
{
    letGo();
    AeloTrio::stop();AeloTrioHum::stop();Above::reset();
    mNews.forget();mLater.clear();mStars.clear();mMeteors.clear();mSaved.clear();
    mSettings=mActed=mWasLit=mGone=mArriving=mOpened=mQuiet=mHeart=mFree=mSunHot=false;
    mHot=mStar=None;mSale=mModeSeen=-1;mNotices=0;
    mLast=mUntil=mReadAt=mSurveyAt=mHoldHeart=0.;
    mT=mShown=mFlash=mBefore=mOnSun=0.f;mPort=-1.f;mLit=mSignAt=mMoneyAt=-99.f;mStruck=mNoon=mTickAt=mSunAt=mLandUntil=-9.f;
    mSweep=Sweep();mWave={};
    for(auto& m:mMedal)m=Medal();
    for(auto& s:mHover)s.snap(0.f);
    mWake.snap(0.f);mOut.snap(1.f);mMouth.snap(0.f);mTalk.snap(0.f);mLantA.snap(0.f);mWatch.snap(0.f);mHeld.snap(0.f);
    mOwner.setNull();mLogin.setNull();mRegion.setNull();
    set();
    for(auto* button:mButton)if(button)button->setVisible(false);
}
// Mouselook and the camera show the world as it is. The sky you turned stays.
bool Hud::pauseForMode()
{
    letGo();if(mArriving)finish();
    AeloTrio::stop();AeloTrioHum::stop();
    mMeteors.clear();
    mLast=0.;mSettings=false;mMouth.snap(0.f);mPort=-1.f;
    return true;
}
// Midnight. Then somebody winds the watch.
void Hud::arrive()
{
    mArriving=true;mOpened=false;mShown=0.f;
    const F32 to=goal();
    mHour=mHeard=.2f;mWake.snap(1.f);
    F32 k=Hours::wrap(to-.2f);
    if(k<5.f)k+=24.f;
    mSweep={true,false,true,.2f,.2f+k,mT+.35f,4.4f};
    sound("arrive");
    mLater.in(mT,1.3f,[this]{mOpened=true;sound("open");sound("row",0);});
    mLater.in(mT,5.f,[this]{mArriving=false;mSignName=mNews.place;mSignRoom=mParcel;mSignAt=mT;sound("sign");});
}
void Hud::finish()
{
    mArriving=false;mOpened=true;mShown=1.f;
    mLater.clear();mSweep.on=mSweep.trip=false;
    mHour=mHeard=goal();mWake.to=0.f;
}
void Hud::leave()
{
    if(mArriving)finish();
    letGo();mSettings=false;
    mGoneAt=mT;mSignAt=-99.f;
    if(!mMotion)return;
    if(setting("AeloMeridianWorld") && AeloTrio::ready(AeloTrio::MERIDIAN)==AeloTrio::Ready::Yes)AeloTrio::hold();
    sound("travel");
}
void Hud::come()
{
    mReadAt=mSurveyAt=0.;mNews.at=0.;
    mStars.clear();
    read();mNews.read(mNow,mFocused);
    const auto* region=gAgent.getRegion();
    mDial=region?region->getRegionID().mData[3]&1:0;
    mSignName=mNews.place;mSignRoom=mParcel;mSignAt=mT+.35f;
    mPort=mMotion && AeloTrio::held()?0.f:-1.f;mPortFor=0.f;
    mStruck=mT;everywhere();
    sound("land");
    mLater.in(mT,.5f,[this]{sound("sign");});
}
void Hud::quiet(bool on)
{
    if(mQuiet==on)return;
    mQuiet=on;mOut.to=on?0.f:1.f;
    if(!mMotion)mOut.snap(mOut.to);
    sound(on?"sleep":"wake");
    if(on)hint("Quiet · Press the sun at the top to bring everything back",4.f);
}

// ---------------------------------------------------------------- what is going on
void Hud::read()
{
    if(mNow<mReadAt)return;
    mReadAt=mNow+.5;
    const bool secret=AurexaRLV::blocked("showloc");
    auto* parcels=LLViewerParcelMgr::getInstance();
    mParcel=secret?std::string():parcels->getAgentParcelName();
    const auto* parcel=parcels->getAgentParcel();
    mSale=!secret && LLAeloLandEstate::available() && parcel && parcel->getLocalID()>0 && parcel->getForSale()?parcel->getSalePrice():-1;
    mFree=AurexaRLV::active();
    mFps=ll_round(F32(LLTrace::get_frame_recording().getPeriodMeanPerSec(LLStatViewer::FPS)));
    mNotices=0;
    if(auto channel=LLNotifications::instance().getChannel("Unique"))
    {
        const bool center=RPTopBar::notificationCenter();
        channel->forEachNotification([&](const LLNotificationPtr& notice)
        {
            if(!notice || !notice->isActive() || LLNotificationsUI::LLHandlerUtil::isCompletedTeleportOffer(notice))return;
            const S32 group=noticeCategory(lowercase(notice->getName()));
            if(group==0 || (center && (noticePreference(group)>=3 || RPTopBar::isNoticeRead(notice->getID()))))return;
            ++mNotices;
        });
    }
    // Whether this place is one of your favorites.
    mSaved.clear();
    if(const auto folder=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);folder.notNull() && gAgent.getRegion() && !secret)
    {
        LLInventoryModel::cat_array_t categories;
        LLInventoryModel::item_array_t items;
        gInventory.collectDescendents(folder,categories,items,LLInventoryModel::EXCLUDE_TRASH);
        for(const auto& item:items)
        {
            if(!item || item->getType()!=LLAssetType::AT_LANDMARK)continue;
            LLVector3d global;
            if(auto* landmark=gLandmarkList.getAsset(item->getAssetUUID());landmark && landmark->getGlobalPos(global) &&
                LLWorld::getInstance()->getRegionFromPosGlobal(global)==gAgent.getRegion() && parcels->inAgentParcel(global))mSaved.push_back(item);
        }
    }
    // Right after a click, the click counts until the inventory catches up.
    if(mNow>=mHoldHeart)mHeart=!mSaved.empty();
    else if(mHeart==!mSaved.empty())mHoldHeart=0.;
}
void Hud::heart()
{
    if(AurexaRLV::blocked("showloc")){hint("Location hidden");return;}
    if(mNow<mHoldHeart)return;
    if(mHeart)
    {
        // Into the trash, so it can be brought back from there.
        for(const auto& item:mSaved)gInventory.removeItem(item->getUUID());
        mHeart=false;sound("off");hint("Removed from your favorites");
    }
    else
    {
        const auto folder=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
        if(folder.isNull() || !gAgent.getRegion()){hint("Your favorites are not ready yet");return;}
        LLLandmarkActions::createLandmarkHere(mParcel.empty()?mNews.place:mParcel,mNews.place,folder);
        mHeart=true;sound("on");hint("Saved to your favorites");
    }
    mHoldHeart=mNow+8.;
}
// The people near you form a constellation with north at the top. Distances
// are logarithmic, so that a small group stays readable beside a far friend.
void Hud::survey(F32 dt)
{
    if(!setting("AeloMeridianPeople") || AurexaRLV::blocked("showminimap") || AurexaRLV::blocked("showloc") || AurexaRLV::blocked("shownames"))
    {
        mStars.clear();mSurveyAt=0.;
        return;
    }
    if(mNow>=mSurveyAt)
    {
        mSurveyAt=mNow+.2;
        const auto before=std::exchange(mStars,{});
        uuid_vec_t ids;
        std::vector<LLVector3d> spots;
        const LLVector3d here=gAgent.getPositionGlobal();
        LLWorld::getInstance()->getAvatars(&ids,&spots,here,512.f);
        for(size_t i=0;i<ids.size() && i<spots.size();++i)
        {
            if(ids[i]==gAgentID || LLMuteList::getInstance()->isMuted(ids[i]))continue;
            const auto offset=spots[i]-here;
            const F32 away=F32(offset.length());
            if(!std::isfinite(away))continue;
            // Beyond the reach of chat only friends who let you see them on the map.
            const auto* buddy=LLAvatarTracker::instance().getBuddyInfo(ids[i]);
            if(away>96.f && !(buddy && buddy->isRightGrantedFrom(LLRelationship::GRANT_MAP_LOCATION)))continue;
            const F32 dx=F32(offset.mdV[VX]),dy=F32(offset.mdV[VY]),r=(13.f+(chartR-32.f)*std::log1p(away)/std::log(513.f))/llmax(.01f,std::hypot(dx,dy));
            Star s;
            s.id=ids[i];s.x=s.ax=dx*r;s.y=s.ay=-dy*r;s.away=away;s.friendly=buddy!=nullptr;
            for(const auto& old:before)if(old.id==s.id){s.ax=old.ax;s.ay=old.ay;s.seen=old.seen;s.over=old.over;}
            mStars.push_back(s);
        }
        std::sort(mStars.begin(),mStars.end(),[](const Star& a,const Star& b){return a.friendly!=b.friendly?a.friendly:a.away<b.away;});
        size_t kept=0;
        for(size_t i=0;i<mStars.size() && kept<18;++i)
        {
            const auto close=[&](const Star& k){return apart(mStars[i].x,mStars[i].y,k.x,k.y)<10.f;};
            if(std::any_of(mStars.begin(),mStars.begin()+S32(kept),close))continue;
            if(kept!=i)mStars[kept]=mStars[i];
            ++kept;
        }
        mStars.resize(kept);
    }
    const F32 step=mMotion?1.f-std::exp(-7.f*dt):1.f;
    for(S32 i=0;i<S32(mStars.size());++i)
    {
        auto& s=mStars[i];
        s.ax+=(s.x-s.ax)*step;s.ay+=(s.y-s.ay)*step;s.seen+=(1.f-s.seen)*step;
        s.over.to=mStar==i?1.f:0.f;s.over.go(dt,mMotion);
    }
}
// Mail falls as a star, and so does money.
void Hud::fall(S32 to,S32 money)
{
    if(!mMotion || mQuiet || mGone || !mOpened)
    {
        if(to==Wallet){mMoney=(money>0?"+":"-")+News::grouped(std::abs(money));mMoneyAt=mT;sound(money>0?"pay":"send");}
        else sound("mail");
        return;
    }
    if(mMeteors.size()>4)return;
    Meteor m;
    m.t=mT;m.to=to;m.money=money;
    m.x=to==Wallet?cx()-99.f:cx()+531.f;
    mMeteors.push_back(m);
    sound("fall");
}

// ---------------------------------------------------------------- the world outside
void Hud::world()
{
    if(mMotion && mPort>=0.f)
    {
        mPortFor+=llmax(0.f,F32(mNow-mLast));
        const F32 u=unit(mPortFor/1.5f);
        mPort=mixed(8.f,1.15f*std::hypot(.5f*right(),low()),u*u*(.35f+.65f*u));
        if(u>=1.f){mPort=-1.f;AeloTrio::letGo();}
    }
    if(!mMotion || !setting("AeloMeridianWorld") || !usable() || mQuiet){AeloTrio::stop();mPort=-1.f;return;}
    // The picture of the place you leave is looked after from the moment you go.
    const bool kept=AeloTrio::held();
    const auto& seen=AeloTrio::seen();
    const bool drawn=AeloTrio::active(AeloTrio::MERIDIAN);
    const F32 wake=llclamp(mWake.x,0.f,1.2f),R=mixed(176.f,330.f,wake);
    const bool there=drawn && seen.sun && seen.sunX>-R && seen.sunX<right()+R && seen.sunY>-R && seen.sunY<low()+R;
    const F32 dt=llclamp(F32(mNow-mLast),0.f,.1f);
    mOnSun+=((there?1.f:0.f)-mOnSun)*(1.f-std::exp(-6.f*dt));
    const F32 spin=mAngle/24.f*2.f*F_TWO_PI+.02f*mT;
    AeloTrio::Show s;
    s.theme=AeloTrio::MERIDIAN;
    s.width=mW/mK;s.height=mH/mK;s.scale=mK;s.time=mT;
    const F32 lit=Above::active()?mTone.weight[3]:LLEnvironment::instance().getIsSunUp()?0.f:1.f;
    const F32 noon=mT-mNoon,beam=noon<.9f?std::exp(-4.4f*noon):0.f;
    const F32 stars=lit*llmax(Above::active()?.8f:0.f,unit(wake));
    const F32 rest=mixed(.40f,.95f,unit(wake))*mOnSun*unit(2.f*mShown);
    s.set(0,seen.sunX,seen.sunY,R,rest);
    s.set(1,cx(),seen.horizon+60.f,mixed(560.f,760.f,wake),(there?.62f:.92f)*unit(wake));
    s.set(2,lit,stars,beam,mFlash);
    s.set(3,cx(),.40f*low(),llmax(0.f,mPort),mPort>=0.f && kept?1.f:0.f);
    s.set(4,spin,cx(),seen.horizon,unit(wake));
    s.used=5;
    // Nothing but a ring round the sun: only that part of the picture is drawn.
    if(wake<.02f && stars<.01f && beam<=.01f && mFlash<=0.f && mPort<0.f)
    {
        if(rest>.01f)s.only(seen.sunX-R-4.f,seen.sunY-R-4.f,seen.sunX+R+4.f,seen.sunY+R+4.f);
        else s.only(0.f,0.f,4.f,4.f); // it still says where the sun is
    }
    AeloTrio::show(s);
}
void Hud::hum() const
{
    const S32 air=gSavedSettings.getS32("AeloMeridianAir");
    const bool music=LLViewerMedia::getInstance()->isParcelAudioPlaying() && !setting("MuteMusic");
    // By itself it can be heard while you turn the watch, and for a while after.
    const bool on=!mGone && (air>1 || (air==1 && !music && (mT<90.f || mActed)));
    const auto* w=mTone.weight;
    const F32 gains[]={on?.45f*(w[0]+.7f*w[2]+.5f*w[1]):0.f,on?.5f*(w[3]+.4f*w[1]):0.f,air>0?.5f*unit(mWake.x):0.f};
    AeloTrioHum::play("meridian",3,gains);
}

// ---------------------------------------------------------------- choosing
void Hud::press(S32 id)
{
    if(id>=Medals)return;
    auto& m=mMedal[id];
    m.struck=mT;m.pop.hit(5.f);
    strike(m.lane,m.x,m.y);
    if(id<Nav)sound("row",id%5);
    else if(id>=Hour && id<Top)sound("chime");
    else sound("select");
}
void Hud::activate(S32 id,bool keyed)
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !mFocused || !usable())return;
    if(mArriving)finish();
    if(keyed)press(id);
    const auto go=[&](S32 tool){if(!open(tool,mLaunch))hint(std::string(TOOL_NAMES[tool])+" is unavailable now");};
    if(id<Nav){if(tools[id]==ToolCount){if(mDirectory)mDirectory();}else go(tools[id]);return;}
    if(id<Snd){go(navs[id-Nav]);return;}
    if(id>=Hour && id<Top){choose(id-Hour);return;}
    switch(id)
    {
        case Snd:if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;
        case Snd+1:
        {
            const bool off=!setting("MuteAudio");
            gSavedSettings.setBOOL("MuteAudio",off);
            hint(off?"All sound is off":"Sound is back");
            return;
        }
        case Snd+2:go(Mixer);return;
        case Snd+3:go(Settings);return;
        case Top:case Top+1:
        {
            auto* history=LLTeleportHistory::getInstance();
            const S32 at=history->getCurrentItemIndex();
            const bool can=id==Top?at>0:at+1<S32(history->getItems().size());
            if(!can){hint(id==Top?"There is no place before this one":"There is no place after this one");sound("none");return;}
            id==Top?history->goBack():history->goForward();
            return;
        }
        case Top+2:go(Search);return;
        case Top+3:heart();return;
        case Me:go(Profile);return;
        case Bell:LLFloaterReg::toggleInstance("notification_well_window");return;
        case Home:LLFloaterReg::showInstance("aurexa_home");return;
        case Place:go(Places);return;
        case Wallet:LLBuyCurrencyHTML::openCurrencyFloater();return;
        case Now:go(Sky);return;
        case Frames:go(Graphics);return;
        case Rim:return;
        case Middle:choose(0);sound("home");return;
        case Chart:
            if(AurexaRLV::blocked("showminimap") || AurexaRLV::blocked("showloc")){hint("The map is hidden here");return;}
            LLFloaterReg::toggleInstanceOrBringToFront("mini_map");
            return;
        case Sale:LLFloaterReg::showInstance("aelo_land_estate");return;
        case Free:AurexaRLV::release();return;
        case Sliver:quiet(false);return;
        case Close:settings();return;
        case Quiet:settings();quiet(true);return;
        case Back:choose(1);sound("home");return;
        case Look:settings();LLFloaterReg::showInstance("aurexa_theme");return;
        case Air:
        {
            const S32 next=(gSavedSettings.getS32("AeloMeridianAir")+1)%3;
            gSavedSettings.setS32("AeloMeridianAir",next);
            sound("tick",1+next);
            return;
        }
        case Motion:case Sound:case World:case Turn:case People:
        {
            static constexpr const char* keys[]={"AeloMeridianMotion","AeloMeridianSounds","AeloMeridianWorld","AeloMeridianSky","AeloMeridianPeople"};
            const char* key=keys[id-Motion];
            const bool on=!setting(key);
            if(!on)sound("off");
            gSavedSettings.setBOOL(key,on);
            if(on)sound("on");
            if(id==World && !on)AeloTrio::stop();
            if(id==Sound && !on)AeloTrioHum::stop();
            return;
        }
        default:return;
    }
}

// ---------------------------------------------------------------- the pointer
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDown!=None || mGrab!=Nothing || mSlide)return true;
    const S32 id=hit(x,y);
    if(id!=None)AurexaAudio::reserveSignatureClick();
    if(mSettings)
    {
        const LLRect sheet(ll_round(mPanelX),mH-ll_round(mPanelY-40.f*mUnit),ll_round(mPanelX+mPanelW*mUnit),mH-ll_round(mPanelY+mPanelH*mUnit));
        if(!sheet.pointInRect(x,y)){settings();return true;}
        if(id==Size && mFocused)
        {
            mButton[Size]->setFocus(true);
            if(mSize.over(x)){mSlide=true;gFocusMgr.setMouseCapture(this);mSize.slide(x);}
            return true;
        }
        LLPanel::handleMouseDown(x,y,mask);
        return true;
    }
    if(!mFocused || !usable())return LLPanel::handleMouseDown(x,y,mask);
    const F32 px=x/mK,py=(mH-y)/mK;
    if(mArriving && (id!=None || body(px,py)))finish();
    const auto grab=[&](S32 what)
    {
        AurexaAudio::reserveSignatureClick();
        gFocusMgr.setMouseCapture(this);
        mGrab=what;mTurned=0.f;mPressX=mGrabX=px;mPressY=py;mAngle=0.f;mHeld.to=1.f;
        mGrabX=Hours::wrap(std::atan2(px-cx(),watchY()-py)*24.f/F_TWO_PI);
        sound("grab");
        if(what!=TheMiddle){take();mWake.to=1.f;sound("lift");}
    };
    if(id==Rim || id==Middle){mButton[Rim]->setFocus(true);grab(id==Rim?TheRim:TheMiddle);return true;}
    if(id==None || id==Place)
    {
        const F32 u=lipAt(mHour);
        if(mOut.x>.9f && std::abs(u)<.93f && apart(px,py,cx()+u*Span,drop(u)+5.f*(1.f-u*u))<14.f){grab(TheLip);return true;}
    }
    if(id==None)
    {
        if(!body(px,py) && sunFree(x,y)){grab(TheSun);mGrabX=px;return true;}
        return body(px,py) || LLPanel::handleMouseDown(x,y,mask);
    }
    gFocusMgr.setMouseCapture(this);
    mDown=id;
    if(id<Medals)mMedal[id].down.to=1.f;
    if(id==Snd && LLVoiceClient::getInstance()->voiceEnabled()){mTalking=mLaunch("speak",false);press(id);}
    else sound("press");
    return true;
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mSlide){letGo();return true;}
    if(mGrab!=Nothing)
    {
        const bool middle=mGrab==TheMiddle;
        letGo();
        mWake.to=0.f;mStruck=mT;strike(Wings,cx(),watchY());
        if(middle){choose(0);sound("home");}
        else
        {
            sound("letgo");
            if(!setting("AeloMeridianSeen")){gSavedSettings.setBOOL("AeloMeridianSeen",true);hint("The middle of the watch brings back your own clock and the sky of this land",5.f);}
        }
        return true;
    }
    if(mDown!=None)
    {
        const S32 id=mDown;
        const bool talked=mTalking;
        letGo();
        if(hit(x,y)==id && !talked)
        {
            const AeloAppearance::ScopedWindowOrigin origin(mBox[id]);
            // A star in the chart is somebody.
            if(id==Chart)
            {
                const S32 star=starAt(x/mK,(mH-y)/mK);
                if(star!=None && !LLMuteList::getInstance()->isMuted(mStars[star].id))
                {
                    sound("star",star%7);
                    LLPanelPeopleMenus::gNearbyPeopleContextMenu.show(this,uuid_vec_t{mStars[star].id},x,y+18);
                    return true;
                }
                strike(Wings,x/mK,(mH-y)/mK);sound("chart");
            }
            press(id);
            activate(id);
        }
        return true;
    }
    return LLPanel::handleMouseUp(x,y,mask) || mSettings;
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    const auto hand=[&](ECursorType c){getWindow()->setCursor(c);return true;};
    if(mSlide){mSize.slide(x);return hand(UI_CURSOR_HAND);}
    const F32 px=x/mK,py=(mH-y)/mK;
    if(mGrab!=Nothing)
    {
        if(mGrab==TheSun)
        {
            // The sun goes where the hand goes: as far as that is in the sky.
            const F32 reach=2.f*std::atan(std::tan(.5f*LLViewerCamera::getInstance()->getView())*LLViewerCamera::getInstance()->getAspect());
            const F32 d=(px-mGrabX)/right()*reach/(124.f*DEG_TO_RAD);
            mGrabX=px;
            mHour+=d*(Above::night(mHour)?11.1f:12.9f);mTurned+=std::abs(d);
        }
        else if(mGrab==TheLip)
        {
            F32 d=hourAtLip((px-cx())/Span)-Hours::wrap(mHour);
            mHour+=d;mTurned+=std::abs(d);
        }
        else
        {
            const F32 a=Hours::wrap(std::atan2(px-cx(),watchY()-py)*24.f/F_TWO_PI);
            F32 d=a-mGrabX;
            if(d>12.f)d-=24.f;
            if(d<-12.f)d+=24.f;
            if(mGrab==TheMiddle && apart(px,py,mPressX,mPressY)>14.f){mGrab=TheRim;take();mWake.to=1.f;sound("lift");}
            if(mGrab==TheRim && apart(px,py,cx(),watchY())>10.f){mHour+=d;mTurned+=std::abs(d);}
            mGrabX=a;
        }
        return hand(UI_CURSOR_HAND);
    }
    if(mDown!=None || hit(x,y)!=None)return hand(UI_CURSOR_HAND);
    if(!mSettings && usable() && !body(px,py))
    {
        if(mT-mSunCheck>.2f || mT<mSunCheck){mSunCheck=mT;mSunHot=sunFree(x,y);}
        if(mSunHot)return hand(UI_CURSOR_HAND);
    }
    else mSunHot=false;
    return LLPanel::handleHover(x,y,mask) || mSettings;
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id==None || !usable())return LLPanel::handleRightMouseDown(x,y,mask) || mSettings;
    if(id<Medals)press(id);
    switch(id)
    {
        case Nav+3:LLFloaterReg::toggleInstanceOrBringToFront("mini_map");return true;
        case Snd:LLFloaterReg::showInstance("chat_voice");return true;
        case Snd+1:case Snd+2:LLFloaterReg::showInstance("aelo_volume_mixer");return true;
        case Snd+3:settings();return true;
        case Place:if(!open(Map,mLaunch))hint("The map is unavailable now");return true;
        case Wallet:gSavedSettings.setBOOL("ObscureBalanceInStatusBar",!setting("ObscureBalanceInStatusBar"));mNews.at=0.;return true;
        case Rim:case Middle:choose(1);sound("home");return true;
        case Chart:
            if(const S32 star=starAt(x/mK,(mH-y)/mK);star!=None && !LLMuteList::getInstance()->isMuted(mStars[star].id))
            {
                LLPanelPeopleMenus::gNearbyPeopleContextMenu.show(this,uuid_vec_t{mStars[star].id},x,y+18);
                return true;
            }
            activate(People);
            return true;
        case Size:mSize.reset(mNow);sound("tick",2);return true;
        default:return true;
    }
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    const S32 id=hit(x,y);
    if(!clicks || id==None || !usable())return LLPanel::handleScrollWheel(x,y,clicks) || mSettings;
    const S32 way=clicks>0?1:-1;
    if(id==Size){mSize.nudge(-way,mNow);sound("tick",way<0?3:1);return true;}
    if(mSettings)return true;
    if(id==Rim || id==Middle || (id>=Hour && id<Top)){turn(F32(-way));return true;}
    return LLPanel::handleScrollWheel(x,y,clicks);
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mask!=MASK_NONE)return false;
    if(code==KEY_ESCAPE)
    {
        if(mGrab!=Nothing || mDown!=None || mSlide){letGo();return true;}
        if(mSettings){if(!repeated)settings();return true;}
        if(mArriving){finish();return true;}
        if(mQuiet){if(!repeated)quiet(false);return true;}
        return false;
    }
    if(!gFocusMgr.childHasKeyboardFocus(this))return false;
    if(code>='1' && code<='7' && !mSettings && !mQuiet && !repeated){activate(Hour+code-'1',true);return true;}
    if((code=='q' || code=='Q') && !mSettings && !repeated){quiet(!mQuiet);return true;}
    const S32 way=code==KEY_LEFT || code==KEY_DOWN?-1:code==KEY_RIGHT || code==KEY_UP?1:0;
    if(!way)return false;
    if(mButton[Size]->getVisible() && mButton[Size]->hasFocus()){mSize.nudge(way,mNow);sound("tick",way>0?3:1);return true;}
    if(mSettings)return false;
    for(const S32 i:{S32(Rim),S32(Middle)})if(mButton[i]->getVisible() && mButton[i]->hasFocus()){turn(F32(way));return true;}
    for(S32 i=0;i<Medals;++i)
    {
        if(!mButton[i]->getVisible() || !mButton[i]->hasFocus())continue;
        const S32 from=i<Nav?Key:i<Snd?Nav:i<Hour?Snd:i<Top?Hour:i<Me?Top:Me,to=i<Nav?Nav:i<Snd?Snd:i<Hour?Hour:i<Top?Top:i<Me?Me:Medals;
        mButton[from+(i-from+way+to-from)%(to-from)]->setFocus(true);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- every frame
void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mOwner!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion() && setting("AeloMeridianMotion");
    mNow=LLFrameTimer::getElapsedSeconds();
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    if(first)
    {
        sleep();
        mOwner=gAgentID;mLogin=gAgent.getSessionID();
        mW=w;mH=h;
        const auto* region=gAgent.getRegion();
        mRegion=region?region->getRegionID():LLUUID::null;
        mDial=region?mRegion.mData[3]&1:0;
    }
    if((mDown!=None || mGrab!=Nothing || mSlide) && (!mFocused || w!=mW || h!=mH || LLModalDialog::activeCount()))letGo();
    if(mTalking && mDown!=Snd)endVoice();
    mW=w;mH=h;
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mT+=dt;
    mSize.step(fitOf(mW,mH),mSettings,mSlide,mHot==Size,mNow,dt,mMotion);
    mK=unitOf(mW,mH);
    mFar=mW/mK-WIDE;mX=.5f*mFar;mY=mH/mK-HIGH;
    mPen.look();
    if(first)
    {
        read();mNews.read(mNow,mFocused);
        if(mMotion && usable())arrive();
        else finish();
    }
    mLater.run(mT);

    // The old place is gone, or the new one is there.
    const bool gone=!gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE;
    if(gone!=mGone && !first){mGone=gone;gone?leave():come();}
    mGone=gone;

    const auto before=mNews.unread;
    if(mNews.read(mNow,mFocused)>0 && !first && before>=0)fall(Key+3,0);
    if(mNews.changed==mNow && !mNews.hidden)fall(Wallet,mNews.change);
    if(!mGone)read();

    hold(dt);
    Above::weights(mHour,mTone.weight);
    {
        const auto& p=tone();
        const F32 dawn=unit(1.f-std::abs(6.4f-p.hour)/3.9f),noon=unit(1.f-std::abs(12.4f-p.hour)/5.9f);
        mTone.haze=mix(mix(mix(rgb(0xe0714a),rgb(0xf39a92),dawn),rgb(0x4fb9b5),ramp(0.f,1.f,noon)),rgb(0x2b6a96),p.night);
        mTone.glow=mix(rgb(0xffd079),rgb(0xbfe4ff),p.night);
        mTone.zenith=mix(p.sky,rgb(0x0d2650),.62f*p.night);
        mTone.top=mix(p.raised,LLColor4::white,p.light?.25f:.10f);
        for(auto* c:{&mTone.haze,&mTone.glow,&mTone.zenith,&mTone.top})c->mV[3]=1.f;
    }
    mAngle=mHour;
    sky(dt);

    if(mOpened && mShown<1.f)mShown=mMotion?llmin(1.f,mShown+dt/1.9f):1.f;
    mFlash=llmax(0.f,mFlash-3.f*dt);
    if(mGone && mMotion)mWake.to=1.f;
    mOut.to=mQuiet?0.f:1.f;mMouth.to=mSettings?1.f:0.f;
    mTalk.to=mTalking || LLVoiceClient::getInstance()->getUserPTTState()?1.f:0.f;
    mWatch.to=mHot==Rim || mHot==Middle || mGrab!=Nothing || (mButton[Rim]->getVisible() && mButton[Rim]->hasFocus())?1.f:0.f;
    for(auto* s:{&mWake,&mOut,&mWatch,&mHeld,&mTalk})s->go(dt,mMotion);
    if(mMotion)mMouth.go(dt,true);else mMouth.snap(mMouth.to);
    const auto ahead=LLViewerCamera::getInstance()->getAtAxis();
    mHeading=std::atan2(ahead.mV[VX],ahead.mV[VY])*RAD_TO_DEG;
    if(mHeading<0.f)mHeading+=360.f;

    mMouse=mouse;mCovered=covered;
    layout();
    const S32 was=mHot,star=mStar;
    const bool free=!covered && mFocused && mGrab==Nothing;
    mHot=mSlide?S32(Size):mDown!=None?mDown:free?hit(mouse.mX,mouse.mY):S32(None);
    mStar=mHot==Chart && mDown==None?starAt(mouse.mX/mK,(mH-mouse.mY)/mK):S32(None);
    survey(dt);
    if(mHot!=was && mHot!=None && mDown==None && !first && !mSettings && mOut.x>.9f)
    {
        if(mHot<Medals)
        {
            mMedal[mHot].entered=mT;
            if(mHot<Nav)sound("focus",mHot);else sound("graze",(mHot-Nav)%7);
        }
        else if(mHot==Rim)sound("touch");
    }
    if(mStar!=None && mStar!=star)sound("star",mStar%7);
    const F32 px=mouse.mX/mK,py=(mH-mouse.mY)/mK;
    for(S32 i=0;i<Medals;++i)
    {
        auto& m=mMedal[i];
        const bool over=mHot==i || (mButton[i]->getVisible() && mButton[i]->hasFocus());
        m.over.to=over && !mSettings?1.f:0.f;m.on.to=lit(i)?1.f:0.f;m.down.to=mDown==i?1.f:0.f;
        if(mHot==i){m.tx.to=llclamp((px-m.x)/m.r,-1.f,1.f);m.ty.to=llclamp((py-m.y)/m.r,-1.f,1.f);}
        if(first && !mArriving)m.on.snap(m.on.to);
        for(auto* s:{&m.over,&m.on,&m.down,&m.pop,&m.tx,&m.ty})s->go(dt,mMotion);
    }
    const bool lantern=mHot>=Key && mHot<Nav;
    mLantA.to=lantern?1.f:0.f;
    if(lantern)mLantX.to=mMedal[mHot].x-cx();
    mLantA.go(dt,mMotion);mLantX.go(dt,mMotion);
    for(S32 i=0;i<Count;++i)
    {
        mHover[i].to=mHot==i || (mButton[i]->getVisible() && mButton[i]->hasFocus())?1.f:0.f;
        mHover[i].go(dt,mMotion);
    }
    static constexpr const char* keys[]={"AeloMeridianMotion","AeloMeridianSounds","AeloMeridianWorld","AeloMeridianSky","AeloMeridianPeople"};
    for(S32 i=0;i<5;++i){const F32 to=setting(keys[i])?1.f:0.f;mSwitch[i]+=(to-mSwitch[i])*(mMotion && !first?1.f-std::exp(-14.f*dt):1.f);}
    // A star that has fallen strikes what it was for.
    for(size_t i=0;i<mMeteors.size();)
    {
        const auto m=mMeteors[i];
        if(mT-m.t<m.lasts){++i;continue;}
        mMeteors.erase(mMeteors.begin()+S32(i));
        if(m.to==Wallet)
        {
            mMoney=(m.money>0?"+":"-")+News::grouped(std::abs(m.money));mMoneyAt=mT;
            strike(West,120.f,50.f);sound(m.money>0?"pay":"send");
        }
        else{auto& k=mMedal[m.to];k.struck=mT;k.pop.hit(7.f);strike(k.lane,k.x,k.y);sound("mail");}
    }
    if(mT>7200.f)
    {
        // Time starts again, before the numbers get too large to be fine.
        mT-=7200.f;
        for(auto& m:mMedal)m.struck=m.entered=-9.f;
        for(auto& q:mWave)q.t=-9.f;
        for(auto& l:mLater.list)l.at-=7200.f;
        for(auto& m:mMeteors)m.t-=7200.f;
        mSweep.t-=7200.f;mStruck=mNoon=mTickAt=mSunAt=mSunCheck=mLandUntil=-9.f;mSignAt=mMoneyAt=-99.f;
    }
    world();
    hum();
    mLast=mNow;
}
