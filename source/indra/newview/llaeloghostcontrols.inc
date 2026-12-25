// SPDX-License-Identifier: LGPL-2.1-only
// What GHOSTLIGHT does: the lantern, the rope, the boards your world is cut
// into, the scene change, and how it all begins.

void Hud::reset()
{
    static constexpr F32 springs[PARTS][3]={
        {0.f,6.f,.95f},{0.f,6.f,.75f},{0.f,6.f,.8f},{0.f,3.f,1.f},{0.f,5.f,.7f},{0.f,8.f,.5f},{0.f,5.f,.85f},{0.f,4.2f,.95f},{0.f,7.f,.62f},{0.f,6.f,.62f},
        {0.f,5.f,1.f},{0.f,6.f,.7f},{0.f,3.f,1.f},{0.f,3.4f,.72f},{0.f,4.f,.6f},{0.f,3.6f,.8f},{0.f,3.6f,.8f},{0.f,3.2f,.55f},{0.f,5.f,.9f},{0.f,5.f,.9f},
        {0.f,2.4f,1.f},{0.f,2.2f,1.f},{0.f,3.f,1.f},{0.f,5.f,.8f},{1.f,9.f,.8f},{0.f,7.f,.13f},{.5f*WIDE,12.f,.72f},{HOMEY,12.f,.72f},{0.f,8.f,.8f},{0.f,12.f,.6f},{1470.f,14.f,.35f},{150.f,13.f,.42f}};
    for(S32 i=0;i<PARTS;++i)mGo[i]=Spring(springs[i][0],springs[i][1],springs[i][2]);
    for(auto& s:mShake)s=Spring(0.f,9.f,.10f);
    for(auto& s:mDial)s=Spring(0.f,14.f,.6f);
    for(auto& b:mBeam)b=Beam();
    for(auto& p:mPiece)p=Prop_();
    static constexpr S32 body[]={3,0,2,5,4,1,3,0,4,5,2,0},notes[]={-7,-5,-3,0,2,4,5,7,9,12,17,12};
    for(S32 i=0;i<12;++i)
    {
        auto& g=mGhost[i];
        g=Ghost();
        g.i=i;g.body=body[i];g.note=notes[i];
        g.hx=i<10?.5f*WIDE+(SHELL[i]-.5f)*APRON:.5f*WIDE;
        g.h=i==10?54.f:i==11?66.f:92.f;
        g.ph=1.7f*i;g.blink=any(0.f,3.f);
        g.x.snap(g.hx);g.y.snap(900.f);
    }
    for(auto& s:mSpirit)s=Spirit();
}
void Hud::sleep()
{
    letGo();
    AeloTrio::stop();AeloTrioHum::stop();
    if(shutter.get()==this)shutter=LLHandle<LLView>();
    mExposure=Exposure();
    clearSpirits();
    mRoll.clear();mFlight.clear();mPaper.clear();mLater.clear();mNews.forget();
    mSay->clear();mSay->setVisible(false);
    reset();
    mCarry=mSight=mShow=mBusy=mFinale=mCompose=mFraming=mLines=mHeld=mGone=mSlept=false;
    mArriving=mBegun=mOpen=false;
    mView=Plainly;mPage=Spirits;mSelected=0;mHot=None;mAimed=None;
    mTime=.35f;mBright=.5f;mMist=0.f;mPushed=mFlash=mDance=0.f;mShotAt=-9.f;
    mLast=mUntil=0.;mSheetAt=-9.;mTyped=0;
    for(auto& s:mHover)s.snap(0.f);
    mPane.snap(0.f);mTilt.snap(0.f);
    mOwner.setNull();mLogin.setNull();
    for(auto* button:mButton)if(button)button->setVisible(false);
}
// Mouselook and the camera show the world as it is. Your doubles stay.
bool Hud::pauseForMode()
{
    letGo();
    if(mBusy || mArriving)finish();
    if(mView!=Plainly)endLook();
    if(mFraming)endFrame();
    if(mCarry)putBack(true);
    if(mSight)sight(false,true);
    if(mShow)endShow(true);
    AeloTrio::stop();AeloTrioHum::stop();
    if(AeloOriginMotion::haunt.hud.get()==this)AeloOriginMotion::haunt={};
    mExposure=Exposure();mLast=0.;
    return true;
}
void Hud::letGo()
{
    endVoice();
    if(mGrab>=Crew && mGrab<Lamp && mHeld)mGhost[mGrab-Crew].mode=Home;
    mDown=mSlide=mGrab=None;mHeld=false;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}
void Hud::onMouseCaptureLost()
{
    endVoice();
    if(mGrab>=Crew && mGrab<Lamp && mHeld)mGhost[mGrab-Crew].mode=Home;
    mDown=mSlide=mGrab=None;mHeld=false;
    LLPanel::onMouseCaptureLost();
}

// ---------------------------------------------------------------- the lantern
void Hud::sing(Ghost& g,F32 lasts)
{
    g.mo.to=1.f;g.sing=mT+lasts;
    if(g.i<10)sound("sing",g.i);
}
void Hud::lift()
{
    if(mCarry || mBusy || mFraming)return;
    if(!glass()){hint("The lantern needs the viewer's own shaders");sound("none");return;}
    if(mShow)endShow(true);
    if(mSight)sight(false,true);
    mCarry=true;
    mGo[Dark].to=1.f;mGo[Shine].to=1.f;mGo[Reach].w=6.f;mGo[Reach].to=300.f;
    mPushed=0.f;
    sound("lift");mGo[Swing].hit(2.4f);
    const Spot at=lampAt();
    mWispX=at.x;mWispY=at.y;
    mLater.in(mClock,.12f,[this]{sound("gasp");for(S32 i=0;i<10;++i){mGhost[i].wide=mT+1.4f;mGhost[i].sq.hit(any(3.f,5.f));}});
    if(mView!=Revealed)hint(found()<6?"Some of the shadows belong to nobody. Look for two small eyes, and click to take a picture.":"One lamp in the dark · Scroll to hold it nearer or further",7.f);
}
void Hud::putBack(bool quiet)
{
    if(!mCarry)return;
    mCarry=false;
    if(mView==Revealed)mView=Plainly;
    if(!quiet)sound("home");
    mGo[Shine].to=0.f;mPushed=0.f;
    if(!mSight){mGo[Dark].to=0.f;mGo[Reach].to=0.f;}
    mGo[Swing].hit(-1.6f);
    if(!quiet)mLater.in(mClock,.2f,[this]{smile(1.f);});
}
void Hud::sight(bool on,bool quiet)
{
    if(mSight==on)return;
    if(on && (restricted() || !gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE)){hint("Spirit Sight is unavailable here");sound("none");return;}
    mSight=on;
    mGo[Seeing].w=on?2.6f:5.f;mGo[Seeing].to=on?1.f:0.f;
    if(on)
    {
        if(mShow)endShow(true);
        mGo[Dark].to=1.f;readFavorites();
        if(!quiet){sound("sight");hint("Spirit Sight · Your echoes, your shots and your favorite places",4.f);}
    }
    else
    {
        mPlaces.clear();
        mGo[Dark].to=mCarry?1.f:0.f;mGo[Reach].to=mCarry?300.f:0.f;
        if(!quiet)sound("gone");
    }
}
bool Hud::lampOn(F32 x,F32 y,F32 more) const
{
    const Spot at=lampAt();
    return mSight || (mGo[Dark].x>.5f && apart(x,y,at.x,at.y)<.92f*mGo[Reach].x+more);
}
S32 Hud::aimedAt(F32 x,F32 y) const
{
    S32 best=None;F32 closest=1e9f;
    for(S32 i=0;i<6;++i)
    {
        const auto& s=mSpirit[i];
        if(!s.here || s.h<16.f)continue;
        if(mShow?!s.found:!lampOn(s.x,s.y-.5f*s.h,.3f*s.h))continue;
        if(std::abs(x-s.x)>llmax(22.f,.48f*s.h) || y>s.y+12.f || y<s.y-1.05f*s.h)continue;
        // Somebody you have not met yet is worth more than somebody in front of them.
        if(const F32 far_=s.away+(s.found && !mShow?1000.f:0.f);far_<closest){closest=far_;best=i;}
    }
    return best;
}
// One picture of what is there right now. It becomes a print when the finished
// frame has been read: see expose().
void Hud::photo(F32 x,F32 y)
{
    if(mT-mShotAt<.9f || mExposure.on || mBusy)return;
    if(!canExpose() && !restricted()){hint("Come back to the world to take a picture");return;}
    mShotAt=mT;
    const S32 i=aimedAt(x,y);
    Exposure e;
    e.on=true;e.until=mNow+1.;e.spirit=i;
    if(i!=None)
    {
        const auto& s=mSpirit[i];
        e.h=llclamp(1.12f*s.h,120.f,.9f*high());e.w=1.36f*e.h;e.x=s.x;e.y=s.y-.5f*s.h;
        mSpirit[i].bow.hit(3.4f);
    }
    else {e.h=.52f*high();e.w=1.36f*e.h;e.x=x;e.y=y;}
    e.w=llmin(e.w,wide());e.h=llmin(e.h,high());
    e.x=llclamp(e.x-.5f*e.w,0.f,wide()-e.w);e.y=llclamp(e.y-.5f*e.h,0.f,high()-e.h);
    sound("shutter");mGo[Swing].hit(3.f);
    mExposure=e;shutter=getHandle();
}

// ---------------------------------------------------------------- the world, cut along its own distances
void Hud::spreadOut(bool on,F32 x,F32 y,F32 speed)
{
    mWaveX=x;mWaveY=y;
    mGo[Wave].w=speed;mGo[Wave].to=on?reach():0.f;
}
void Hud::startShow(bool quiet)
{
    if(mShow || (mBusy && !quiet))return;
    if(!glass()){hint("The stage needs the viewer's own shaders");sound("none");return;}
    if(mCarry)putBack(true);
    if(mSight)sight(false,true);
    if(mView!=Plainly)endLook();
    mGo[Many].to=0.f;
    mShow=true;
    mGo[Dark].snap(0.f);
    spreadOut(true,mGo[RopeX].x,mGo[RopeY].x);
    mGo[Spread].to=1.f;mGo[Spread].hit(3.f);
    mGo[Foot].to=1.f;mGo[Shown].to=1.f;mGo[Ring].to=1.f;mGo[Top].to=0.f;
    sound("cloth");
    mLater.in(mClock,.5f,[this]{if(!mShow)return;mGo[Hang].to=1.f;sound("creak",1);for(auto& s:mShake)s.hit(any(-2.f,2.f));});
    for(S32 i=0;i<3;++i)mLater.in(mClock,.9f+.25f*i,[this,i]{if(!mShow)return;mBeam[i].a.to=1.f;sound("spot",i);});
    if(quiet)return;
    mLater.in(mClock,.7f,[this]{sound("yay");});
    hint(found()?"Your world is a stage set · Pull the moon, the star and the clouds · Click to take a picture":"Your world is a stage set · The ones you photograph will perform here",7.f);
}
void Hud::endShow(bool quick)
{
    if(!mShow)return;
    mShow=false;
    const Spot at=quick?lampAt():Spot{mGo[RopeX].x,mGo[RopeY].x};
    spreadOut(false,at.x,at.y,quick?6.f:3.2f);
    mGo[Spread].to=0.f;
    mLater.in(mClock,quick?.5f:1.f,[this]{if(!mShow)mGo[Foot].to=0.f;});
    mGo[Shown].to=0.f;mGo[Hang].to=0.f;mGo[Top].to=1.f;mGo[Bows].to=0.f;
    for(auto& b:mBeam)b.a.to=0.f;
    sound("rise",1);
    mLater.in(mClock,.8f,[this]{if(!mShow)mGo[Ring].to=0.f;});
}
void Hud::strike()
{
    static constexpr struct {S32 part;F32 at;} order[]={{Front,0.f},{Wings,.24f},{Middle,.52f},{SkyCloth,.86f}};
    for(S32 i=0;i<4;++i)mLater.in(mClock,order[i].at,[this,i]{auto& s=mGo[order[i].part];s.w=2.6f;s.to=1.f;sound("rise",i);if(i==3)sound("cloth",1);});
}
void Hud::raise(F32 from)
{
    static constexpr struct {S32 part;F32 at;S32 shake;} order[]={{SkyCloth,0.f,3},{Middle,.75f,2},{Wings,1.35f,1},{Front,1.9f,0}};
    for(S32 i=0;i<4;++i)mLater.in(mClock,from+order[i].at,[this,i]
    {
        auto& s=mGo[order[i].part];
        s.w=3.6f;s.to=0.f;
        if(i)sound("creak",i);else sound("cloth",2);
        mLater.in(mClock,.62f,[this,i]{mShake[order[i].shake].hit(i?2.6f:1.2f);sound("land",i);});
    });
    haul(from,2.7f);
}
// Six of them pull it up.
void Hud::haul(F32 from,F32 lasts)
{
    static constexpr S32 who[]={0,2,4,5,7,9};
    static constexpr F32 at[]={92.f,330.f,610.f,985.f,1270.f,1500.f};
    for(S32 k=0;k<6;++k)
    {
        mLater.in(mClock,llmax(0.f,from-.35f+.07f*k),[this,k]
        {
            auto& g=mGhost[who[k]];
            if(g.mode!=Home || !g.on)return;
            g.mode=Haul;g.rx=.5f*wide()+(at[k]-.5f*WIDE)*llmin(1.f,wide()/WIDE);g.sq.hit(4.f);
        });
        mLater.in(mClock,from+lasts+.09f*k,[this,k]{auto& g=mGhost[who[k]];if(g.mode==Haul){g.mode=Home;g.happy=mT+1.4f;}});
    }
}
void Hud::confetti(S32 count,F32 x,F32 y)
{
    if(!mMotion)return;
    static const LLColor4 colours[]={rgb(0xff8a80),rgb(0xffd98a),rgb(0xb4ffec),rgb(0xfff4d8),rgb(0x7fd8d0)};
    for(S32 i=0;i<count && mPaper.size()<220;++i)
        mPaper.push_back({x>=0.f?x+any(-40.f,40.f):any(0.f,wide()),x>=0.f?y+any(-20.f,20.f):any(-420.f,-20.f),any(-40.f,40.f),any(70.f,150.f),any(0.f,F_TWO_PI),any(2.f,6.f),colours[S32(any(0.f,4.99f))]});
}
// You leave: the old place comes down. The lamp stays on.
void Hud::travel()
{
    if(mBusy || mArriving)finish();
    if(mView!=Plainly)endLook();
    if(mFraming)endFrame();
    if(mCarry)putBack(true);
    if(mSight)sight(false,true);
    if(mShow)endShow(true);
    mExposure=Exposure();
    for(auto& s:mSpirit)s.placed=false;
    cancelExposure();
    if(!mMotion || !glass() || !setting("AeloGhostlightScenes"))return;
    mBusy=true;
    spreadOut(true,.5f*wide(),.5f*high(),5.f);
    mGo[Top].to=0.f;mGo[Spread].to=1.f;mGo[Lonely].to=1.f;mGo[Foot].to=0.f;
    sound("cloth");
    haul(.35f,1.1f);strike();
}
// And the new one is built around you.
void Hud::arrived()
{
    for(auto& s:mSpirit)s.placed=false;
    if(!mBusy)return;
    mLater.clear();
    for(auto& g:mGhost)if(g.mode==Haul)g.mode=Home;
    for(const S32 part:{SkyCloth,Middle,Wings,Front})mGo[part].snap(1.f);
    spreadOut(true,.5f*wide(),.5f*high());mGo[Wave].snap(reach());
    mGo[Spread].snap(1.f);mGo[Lonely].to=1.f;
    raise(.35f);
    mLater.in(mClock,2.75f,[this]{mGo[Foot].to=1.f;sound("spot",1);});
    mLater.in(mClock,3.3f,[this]
    {
        mGo[Lonely].to=0.f;spreadOut(false,.5f*wide(),.5f*high(),2.9f);mGo[Spread].to=0.f;mGo[Top].to=1.f;
        sound("found");smile(1.4f);tug(1.f,4.f);
    });
    mLater.in(mClock,4.3f,[this]{mGo[Foot].to=0.f;mBusy=false;});
}
// All six on film. They sing, and they dance around you.
void Hud::opening()
{
    if(mBusy || mFraming || !glass()){if(!glass())hint("The stage needs the viewer's own shaders");return;}
    if(mOpen)show(false,mPage);
    if(mView!=Plainly)endLook();
    mBusy=mFinale=true;
    mGo[Shut].to=1.f;mGo[Top].to=0.f;sound("cloth");
    mLater.in(mClock,.4f,[this]{sound("yay");});
    mLater.in(mClock,1.5f,[this]
    {
        if(mCarry)putBack(true);
        sight(false,true);
        mShow=false;startShow(true);
        mGo[Wave].snap(reach());mGo[Ring].snap(1.f);mGo[Shown].snap(1.f);mDance=0.f;mGo[Foot].snap(0.f);mGo[Foot].to=1.f;
    });
    mLater.in(mClock,2.6f,[this]{sound("sigh",2);});
    mLater.in(mClock,3.6f,[this]{mGo[Shut].to=0.f;sound("cloth",2);});
    mLater.in(mClock,17.f,[this]{mGo[Bows].to=1.f;confetti(150);sound("clap");});
    mLater.in(mClock,18.6f,[this]{mGo[Bows].to=0.f;});
    mLater.in(mClock,19.4f,[this]{mGo[Bows].to=1.f;confetti(90);});
    mLater.in(mClock,20.8f,[this]{mGo[Bows].to=0.f;});
    mLater.in(mClock,22.f,[this]{mGo[Shut].to=1.f;sound("cloth");});
    mLater.in(mClock,23.6f,[this]
    {
        endShow(true);
        mGo[Wave].snap(0.f);mGo[Ring].snap(0.f);mGo[Shut].to=0.f;
        mBusy=mFinale=false;
        sound("cloth",1);hint("They are part of your show now · Pull the rope whenever you want them back",6.f);
    });
}

// ---------------------------------------------------------------- the arrival
// An empty stage. One lamp is always left on, for the ghosts.
void Hud::arrive()
{
    mArriving=true;mBegun=false;mAge=0.f;
}
void Hud::begin()
{
    mBegun=mBusy=true;
    for(const S32 part:{SkyCloth,Middle,Wings,Front,Spread})mGo[part].snap(1.f);
    mWaveX=.5f*wide();mWaveY=.5f*high();mGo[Wave].snap(reach());
    for(const S32 part:{Foot,Lit,Top,Rise})mGo[part].snap(0.f);
    mLater.in(mClock,.3f,[this]{mGo[Rise].to=1.f;sound("creak");});
    mLater.in(mClock,1.0f,[this]{mGo[Lit].to=1.f;mGo[Lonely].to=1.f;sound("arrive");mGhost[11].wide=mT+.8f;mGhost[11].sq.hit(4.f);});
    mLater.in(mClock,1.8f,[this]{mGhost[11].happy=mT+1.5f;sound("hee");});
    for(S32 i=0;i<10;++i)mLater.in(mClock,2.0f+.12f*i,[this,i]{auto& g=mGhost[i];g.on=true;g.sq.hit(5.f);sing(g,.4f);});
    mLater.in(mClock,3.3f,[this]{sound("yay");smile(1.f);});
    raise(3.4f);
    mLater.in(mClock,6.1f,[this]{mGo[Foot].to=1.f;mBeam[1].a.to=1.f;sound("spot");});
    mLater.in(mClock,6.9f,[this]{mGo[Lonely].to=0.f;spreadOut(false,.5f*wide(),.5f*high(),2.4f);mGo[Spread].to=0.f;mBeam[1].a.to=0.f;mGo[Top].to=1.f;sound("sigh");});
    mLater.in(mClock,8.2f,[this]
    {
        mGo[Foot].to=0.f;mArriving=mBusy=false;
        if(!found())hint("The ten in front are your tools. Lift the lantern to look for the other six.",7.f);
    });
}
// Everything where it belongs, whatever was going on.
void Hud::finish()
{
    mLater.clear();
    const bool world=mGo[Wave].to>3.f || mGo[Wave].x>3.f;
    mArriving=mBegun=mBusy=mFinale=mShow=false;
    for(const S32 part:{SkyCloth,Middle,Wings,Front,Spread,Foot,Hang,Shut,Bows,Lonely,Shown,Ring})mGo[part].to=0.f;
    if(world)spreadOut(false,.5f*wide(),.5f*high(),6.f);
    for(auto& b:mBeam)b.a.to=0.f;
    mGo[Lit].to=mGo[Top].to=mGo[Rise].to=1.f;
    for(S32 i=0;i<10;++i)
    {
        auto& g=mGhost[i];
        if(g.mode==Haul)g.mode=Home;
        if(!g.on && mMotion)mLater.in(mClock,.05f*i,[this,i]{mGhost[i].on=true;mGhost[i].sq.hit(4.f);});
        else g.on=true;
    }
    if(!mMotion)
    {
        for(auto& s:mGo)s.snap(s.to);
        mGo[Hold_].snap(1.f);
    }
}

// ---------------------------------------------------------------- Frame Shot
Hud::Area Hud::framing(F32 aspect) const
{
    if(aspect<=0.f)return {0.f,0.f,wide(),high()};
    const F32 top=128.f,low=86.f,room=llmax(80.f,high()-top-low),most=llmax(80.f,wide()-180.f);
    F32 h=room,w=h*aspect;
    if(w>most){w=most;h=w/aspect;}
    return {.5f*(wide()-w),top+.5f*(room-h),w,h};
}
void Hud::frameShot(bool stay)
{
    if(mBusy)return;
    if(mFraming){if(mCompose && !stay)return;if(!stay)endFrame();else mCompose=true;return;}
    if(!canExpose()){hint(restricted()?"Pictures are unavailable here":"Come back to the world to take a picture");sound("none");return;}
    if(mCarry && mView!=Revealed)putBack(true);
    if(mOpen)show(false,mPage);
    mFraming=true;mCompose=stay;
    mGo[Frame].to=1.f;mGo[Rise].to=0.f;mGo[Top].to=0.f;
    sound("cloth");
    if(stay)return;
    const auto shoot=[this]
    {
        if(!mFraming || mCompose)return;
        const Area f=framing(aspectOf(mFormat));
        mExposure={true,f.x,f.y,f.w,f.h,None,mFormat,mNow+1.};shutter=getHandle();sound("shutter");
    };
    mLater.in(mClock,mMotion?1.5f:.3f,shoot);
    mLater.in(mClock,mMotion?2.3f:.8f,[this]{if(!mCompose)endFrame();});
}
void Hud::endFrame()
{
    if(!mFraming)return;
    mFraming=mCompose=false;
    if(mView==Matched)mView=Plainly;
    if(mSlide==Blend)letGo();
    mGo[Frame].to=0.f;mGo[Rise].to=1.f;mGo[Top].to=mShow?0.f:1.f;
    sound("cloth",1);
}
void Hud::dial(S32 i)
{
    mDial[i].hit(9.f);sound("dial",i);
    if(i==0)sight(!mSight);
    else if(i==1)
    {
        const bool on=mGo[Many].to<.5f;
        if(on && !glass()){hint("Time Echo needs the viewer's own shaders");sound("none");return;}
        if(on && mShow)endShow(true);
        mGo[Many].to=on?1.f:0.f;
        sound(on?"echo":"gone");hint(on?"Time Echo · Everywhere you stood a moment ago":"Only one of you again");
    }
    else if(i==2){if(mFraming)endFrame();else frameShot(false);}
    else show(!(mOpen && mPage!=Setup),mPage!=Setup?mPage:S32(Spirits)); // where you left it
}

// ---------------------------------------------------------------- pieces of cardboard sky
F32 Hud::pieceWide(S32 i) const
{
    static constexpr const Sprite* all[]={&Art::Moon,&Art::Cloud,&Art::Drift,&Art::Bright,&Art::Comet,&Art::Bird};
    return pieceTall(i)*all[i]->w/all[i]->h;
}
Spot Hud::pieceAt(S32 i) const
{
    const F32 k=llmin(1.f,wide()/WIDE),since=mT-mPiece[i].fly;
    const auto x=[&](F32 at){return .5f*wide()+(at-.5f*WIDE)*k;};
    Spot p;
    switch(i)
    {
        case 0:p={x(1190.f),mixed(292.f,132.f,mTime)};break;
        case 1:p={x(mixed(214.f,560.f,mMist)),176.f};break;
        case 2:p={x(mixed(1390.f,1010.f,mMist)),348.f};break;
        case 3:p={x(640.f),mixed(250.f,112.f,mBright)};break;
        case 4:p={x(930.f),196.f};break;
        default:p={x(799.f+430.f*std::sin(.42f*mT)),268.f+16.f*std::sin(1.7f*mT)};break;
    }
    // The comet leaves on one side and comes back from the other.
    if(since<1.6f)p.x-=1500.f*unit(since/1.5f);
    else if(since<3.2f)p.x+=900.f*(1.f-ramp(1.6f,3.2f,since));
    p.x+=mPiece[i].px.x;p.y+=mPiece[i].py.x-(1.f-mGo[Hang].x)*(520.f+40.f*i);
    return p;
}
void Hud::piece(S32 i)
{
    if(i==4){if(mT-mPiece[4].fly>3.3f){mPiece[4].fly=mT;sound("comet");const Spot p=pieceAt(4);confetti(46,p.x,p.y);}}
    else if(i==5){mPiece[5].swing.hit(7.f);sound("eek");}
}

// ---------------------------------------------------------------- choosing
void Hud::press(S32 id)
{
    if(id>=Crew && id<Lamp)
    {
        auto& g=mGhost[id-Crew];
        g.sq.hit(-5.f);g.mo.to=1.f;g.sing=mT+.45f;g.dream=0.f;
        sound("press",id-Crew);
        return;
    }
    if(id==Lamp){mGo[Swing].hit(1.2f);return;}
    if(id>=Dial && id<Word)return;
    if(id>=Print && id<Close){mSpirit[id-Print].swing.hit(5.f);sound("touch",(id-Print)%5);return;}
    if(id==Rope || (id>=Piece && id<Print)){sound("creak",id%4);return;}
    if(id==Close || id==Gear || id>=Choice)return;
    sound("touch",llmax(0,id)%5);
}
void Hud::activate(S32 id,bool keyed)
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !mFocused || !usable())return;
    if(mArriving || mFinale || (mBusy && id!=Lamp && id!=Rope && id<Print))finish();
    if(keyed)press(id);
    if(id>=Crew && id<Lamp)
    {
        const S32 i=id-Crew;
        if(tools[i]==ToolCount){if(mDirectory)mDirectory();}
        else if(!open(tools[i],mLaunch)){hint(std::string(names[i])+" is unavailable now");mGhost[i].wide=mT+.8f;}
        return;
    }
    if(id>=Dial && id<Word){dial(id-Dial);return;}
    if(id>=Piece && id<Print)
    {
        const S32 i=id-Piece;
        // Without a pointer: one notch at a time, and round again.
        if(keyed && i<4){F32& v=i==0?mTime:i==3?mBright:mMist;v=v>.94f?0.f:llmin(1.f,v+.25f);mPiece[i].swing.hit(3.f);sound("tick",ll_round(v*4.f));}
        else piece(i);
        return;
    }
    if(id>=Print && id<Close){show(true,Spirits);return;}
    if(id>=Tab && id<Card){show(true,id-Tab);return;}
    if(id>=Card && id<Gala)
    {
        const S32 i=id-Card;
        auto& s=mSpirit[i];
        if(!s.found){hint(std::string(hints[i][0])+" "+hints[i][1]+" · Lift the lantern to look for them");return;}
        // They come when you call, and stand beside you for a picture.
        const auto& me=AeloTrio::seen();
        if(me.feet.z==0. && me.feet.x==0.){hint("Turn the camera to yourself first");return;}
        const F32 side=i%2?1.25f:-1.25f;
        s.at={me.feet.x+mAcross.mV[VX]*side+mAhead.mV[VX]*.35f,me.feet.y+mAcross.mV[VY]*side+mAhead.mV[VY]*.35f,me.feet.z};
        s.placed=true;s.bow.hit(3.f);s.lost=mNow;sound("sigh",i);
        show(false,mPage);
        if(!mShow && !mCarry && !mSight)lift();
        hint(std::string(performers[i])+" is standing next to you");
        return;
    }
    if(id>=Shot && id<Reveal){if(id-Shot<S32(mRoll.size()))mSelected=id-Shot;layout();return;}
    if(id>=Double && id<Fade){if(mDoubles[id-Double].mesh)mChosen=id-Double;layout();return;}
    switch(id)
    {
        case Lamp:if(mBusy){finish();return;}if(mCarry)putBack();else if(mSight)sight(false);else lift();return;
        case Rope:if(mBusy){finish();return;}mPulledOnce=true;if(mShow)endShow();else startShow();return;
        case Word:show(!mOpen,mOpen?mPage:S32(Setup));return;
        case Region:if(!open(Places,mLaunch))hint("Places is unavailable now");return;
        case Purse:LLBuyCurrencyHTML::openCurrencyFloater();return;
        case Talk:if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;
        case Volume:LLFloaterReg::toggleInstance("aelo_volume_mixer");return;
        case Alerts:LLFloaterReg::toggleInstance("notification_well_window");return;
        case Close:show(false,mPage);return;
        case Gear:show(true,mPage==Setup?S32(Spirits):S32(Setup));return;
        case Gala:if(found()==6)opening();return;
        case Frame_:show(false,mPage);frameShot(true);return;
        case Reveal:look(Revealed);return;
        case Compare:look(Compared);return;
        case Match:if(mCompose){mView=mView==Matched?S32(Plainly):S32(Matched);if(mView==Matched && selected()){if(selected()->format!=None)mFormat=selected()->format;}layout();}else look(Matched);return;
        case Discard:if(selected()){mRoll.erase(mRoll.begin()+mSelected);mSelected=llmax(0,llmin(mSelected,S32(mRoll.size())-1));sound("gone");layout();}return;
        case Studio:show(false,mPage);if(!mLaunch("snapshot",false))hint("Photo Studio is unavailable now");return;
        case Leave:leaveEcho();return;
        case Fade:mDoubles[mChosen].solid=false;mDoubles[mChosen].opacity=.54f;return;
        case Solid:if(auto& d=mDoubles[mChosen];d.mesh && d.fading<=0.f){d.solid=!d.solid;sound(d.solid?"on":"off");}return;
        case Dissolve:if(auto& d=mDoubles[mChosen];d.mesh && d.fading<=0.f){d.fading=1.f;show(false,mPage);sound("gone");}return;
        case Other:show(false,mPage);sight(!mSight);return;
        case Format:mFormat=(mFormat+1)%5;sound("tick",mFormat);return;
        case Grid:mLines=!mLines;return;
        case Blend:mBlend=.45f;return;
        case Done:endFrame();return;
        case Take:
        {
            if(mExposure.on || mT-mShotAt<.6f)return;
            mShotAt=mT;
            const Area f=framing(aspectOf(mFormat));
            mExposure={true,f.x,f.y,f.w,f.h,None,mFormat,mNow+1.};shutter=getHandle();sound("shutter");
            return;
        }
        case Look:show(false,mPage);LLFloaterReg::showInstance("aurexa_theme");return;
        case Session:show(false,mPage);if(!mLaunch("aelo_photo_session",false))hint("Photo sessions are unavailable now");return;
        case Again:
            gSavedSettings.setS32("AeloGhostlightFound",0);
            for(auto& s:mSpirit){s.found=s.placed=false;s.image=nullptr;s.glow.to=0.f;s.see=0.f;}
            sound("gone");hint("They are hiding again · Lift the lantern");
            return;
        case Music:gSavedSettings.setS32("AeloGhostlightMusic",(llclamp(gSavedSettings.getS32("AeloGhostlightMusic"),0,2)+1)%3);mSince=mNow;sound("tick",2);return;
        case Motion:case Sound:case Scenes:case Pins:case Grain:
        {
            const char* key=id==Motion?"AeloGhostlightMotion":id==Sound?"AeloGhostlightSounds":id==Scenes?"AeloGhostlightScenes":id==Pins?"AeloGhostlightPins":"AeloGhostlightGrain";
            const bool on=!setting(key);
            if(!on)sound("off");
            gSavedSettings.setBOOL(key,on);
            if(on)sound("on");
            return;
        }
        default:return;
    }
}

// ---------------------------------------------------------------- the pointer
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDown!=None || mSlide!=None || mGrab!=None)return true;
    if(!mFocused || !usable())return LLPanel::handleMouseDown(x,y,mask);
    const S32 id=hit(x,y);
    const F32 px=x/mK,py=(mH-y)/mK;
    mStirred=mT;
    if(mView==Compared){AurexaAudio::reserveSignatureClick();endLook();return true;}
    if(mFraming && !mCompose){AurexaAudio::reserveSignatureClick();return true;}
    if(mFinale){AurexaAudio::reserveSignatureClick();finish();return true;}
    if(id==None)
    {
        // Whoever has seen it begin before need not wait.
        if(mBusy){finish();return LLPanel::handleMouseDown(x,y,mask);}
        if((mCarry || mSight || mShow) && !(mask&(MASK_ALT|MASK_CONTROL))){AurexaAudio::reserveSignatureClick();photo(px,py);return true;}
        mGhost[11].sq.hit(2.f);
        return LLPanel::handleMouseDown(x,y,mask);
    }
    AurexaAudio::reserveSignatureClick();
    if(id==Pane)return true;
    if(id==Say)
    {
        press(id);
        if(!mSay->getRect().pointInRect(x,y) || !LLPanel::handleMouseDown(x,y,mask))mSay->setFocus(true);
        return true;
    }
    if(mSay->hasFocus())mSay->setFocus(false);
    gFocusMgr.setMouseCapture(this);
    if(id==Size){if(mSize.over(x)){mSlide=Size;mSize.slide(x);}else mDown=Size;return true;}
    if(id==Blend){mSlide=Blend;blendAt(x);return true;}
    if(id==Fade){mSlide=Fade;fadeAt(x);return true;}
    press(id);
    if((id>=Crew && id<Lamp) || id==Rope || (id>=Piece && id<Print))
    {
        mGrab=id;mGrabX=px;mGrabY=py;mHeld=false;
        if(id==Rope)mRopeBy=py-mGo[RopeY].x;
        else if(id>=Piece){const auto& p=mPiece[id-Piece];mPieceX=px-p.px.x;mPieceY=py-p.py.x;piece(id-Piece);}
        return true;
    }
    mDown=id;
    if(id==Talk && LLVoiceClient::getInstance()->voiceEnabled())mTalking=mLaunch("speak",false);
    return true;
}
void Hud::drag(F32 x,F32 y)
{
    if(mGrab>=Piece && mGrab<Print)
    {
        const S32 i=mGrab-Piece;
        if(i>3)return;
        auto& p=mPiece[i];
        const F32 k=llmin(1.f,wide()/WIDE),at=.5f*WIDE+(x-.5f*wide())/k;
        F32& v=i==0?mTime:i==3?mBright:mMist;
        const F32 to=unit(i==0?1.f-(y-132.f)/160.f:i==3?1.f-(y-112.f)/138.f:i==2?1.f-(at-1010.f)/380.f:(at-214.f)/346.f);
        if(S32(to*24.f)!=S32(v*24.f))sound("tick",llclamp(S32(to*5.f),0,4));
        v=to;
        p.swing.hit(llclamp(.0016f*mVX,-.4f,.4f));
        if(i==0 || i==3)p.px.snap(llclamp(x-mPieceX,-90.f,90.f));else p.py.snap(llclamp(y-mPieceY,-50.f,60.f));
        return;
    }
    if(mGrab>=Crew && mGrab<Lamp && !mHeld && apart(x,y,mGrabX,mGrabY)>9.f)
    {
        mHeld=true;
        auto& g=mGhost[mGrab-Crew];
        g.popped=g.mode==Perch;g.mode=Grab;g.wide=mT+9.f;
        sound("eek");
    }
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mSlide!=None)
    {
        if(mSlide==Size)mSize.slide(x);else if(mSlide==Blend)blendAt(x);else fadeAt(x);
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    if(mGrab!=None){drag(x/mK,(mH-y)/mK);getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    if(mDown!=None){getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    if(mView==Compared){getWindow()->setCursor(UI_CURSOR_SIZEWE);return true;}
    const S32 id=hit(x,y);
    if(id==Say)return LLPanel::handleHover(x,y,mask) || (getWindow()->setCursor(UI_CURSOR_IBEAM),true);
    if(id>=0){getWindow()->setCursor(UI_CURSOR_HAND);return true;}
    if(id==Pane || ((mCarry || mSight || mShow) && !mBusy && !(mask&(MASK_ALT|MASK_CONTROL)))){getWindow()->setCursor(UI_CURSOR_ARROW);return true;}
    return LLPanel::handleHover(x,y,mask);
}
void Hud::letRope()
{
    const F32 pulled=(mGo[RopeY].x-150.f)/150.f;
    if(pulled>.55f && !mBusy)
    {
        mPulledOnce=true;
        if(mShow)endShow();else startShow();
        mGo[RopeY].hit(-900.f);
    }
    else
    {
        if(mShow)spreadOut(true,mWaveX,mWaveY,4.f);
        else if(!mBusy)
        {
            mGo[Wave].to=0.f;mGo[Spread].to=0.f;
            mLater.in(mClock,.7f,[this]{if(!mShow && !mBusy && mGrab!=Rope)mGo[Foot].to=0.f;});
        }
        sound("boing");
    }
    mGo[Foot].w=3.f;
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mSlide!=None){letGo();return true;}
    if(mGrab!=None)
    {
        const S32 id=mGrab;
        const bool held=mHeld;
        mHeld=false;
        letGo();
        if(!mFocused)return true;
        if(id==Rope){letRope();return true;}
        if(id>=Piece)return true;
        auto& g=mGhost[id-Crew];
        if(held)
        {
            // Off it goes.
            g.mode=Fly;g.free=mT;g.vx=llclamp(mVX,-1500.f,1500.f);g.vy=llclamp(mVY,-1300.f,1300.f);
            sound("whee",S32(any(0.f,2.99f)));
            return true;
        }
        if(hit(x,y)==id)
        {
            const AeloAppearance::ScopedWindowOrigin origin(mBox[id]);
            activate(id);
        }
        return true;
    }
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
    return LLPanel::handleMouseUp(x,y,mask);
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mGrab!=None || mDown!=None || mSlide!=None){letGo();return true;}
    if(!usable())return LLPanel::handleRightMouseDown(x,y,mask);
    const S32 id=hit(x,y);
    if(mView==Compared){endLook();return true;}
    if(id==None)
    {
        if(mCarry){putBack();return true;}
        if(mSight){sight(false);return true;}
        return LLPanel::handleRightMouseDown(x,y,mask);
    }
    if(id>=Crew && id<Lamp)
    {
        const S32 i=id-Crew;
        press(id);
        // All tools: choose what this HUD holds.
        if(tools[i]==ToolCount)LLFloaterReg::showInstance("aurexa_toolbar_tools");
        else if(tools[i]==Camera)show(true,Photos);
        else if(tools[i]==Places && !AurexaRLV::blocked("showloc"))LLFloaterReg::toggleInstance("world_map");
        else {mGhost[i].wide=mT+.7f;mGhost[i].sq.hit(9.f);sound("hee",i%2);}
        return true;
    }
    switch(id)
    {
        case Lamp:press(id);if(mCarry)putBack();else sight(!mSight);return true;
        case Rope:press(id);activate(Rope);return true;
        case Dial+2:if(mFraming)endFrame();else {mDial[2].hit(9.f);frameShot(true);}return true;
        case Dial+3:show(true,Photos);return true;
        case Word:sound("touch",1);LLFloaterReg::showInstance("aurexa_theme");return true;
        case Region:if(!AurexaRLV::blocked("showloc")){press(Region);LLFloaterReg::toggleInstance("world_map");}return true;
        case Purse:press(Purse);gSavedSettings.setBOOL("ObscureBalanceInStatusBar",!setting("ObscureBalanceInStatusBar"));mNews.at=0.;return true;
        case Talk:press(Talk);LLFloaterReg::showInstance("chat_voice");return true;
        case Volume:case Alerts:press(id);activate(id);return true;
        case Say:mLaunch("chat",false);return true;
        case Size:mSize.reset(mNow);sound("tick",2);return true;
        case Piece:LLFloaterReg::showInstance("aurexa_environment");return true;
        case Piece+1:case Piece+2:mMist=0.f;sound("tick");return true;
        case Piece+3:mBright=.5f;sound("tick",2);return true;
        default:return true;
    }
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(!clicks || !usable())return LLPanel::handleScrollWheel(x,y,clicks);
    const S32 id=hit(x,y),way=clicks>0?-1:1;
    mStirred=mT;
    if(id==Size){mSize.nudge(way,mNow);sound("tick",way>0?3:1);return true;}
    if(id==Dial+2 || id==Format){mFormat=(mFormat+(way>0?1:4))%5;sound("tick",mFormat);hint(std::string("Frame Shot · ")+formatName(mFormat));return true;}
    if(id==Blend){mBlend=llclamp(mBlend+.08f*way,.08f,.88f);sound("tick",S32(mBlend*5.f));return true;}
    if(id==Fade){auto& d=mDoubles[mChosen];d.solid=false;d.opacity=llclamp(d.opacity+.06f*way,.1f,1.f);sound("tick",S32(d.opacity*4.f));return true;}
    if(id==Pane || id>=Close)return true;
    if(id>=Piece && id<Print)
    {
        const S32 i=id-Piece;
        if(i<4){F32& v=i==0?mTime:i==3?mBright:mMist;v=unit(v+.06f*way);mPiece[i].swing.hit(.5f*way);sound("tick",llclamp(S32(v*5.f),0,4));}
        return true;
    }
    if(id>=Crew && id<Lamp)
    {
        // They sing one after the other.
        mWheel=(mWheel+way+10)%10;
        auto& g=mGhost[mWheel];
        g.sq.hit(4.f);g.up=mT+.7f;sing(g,.4f);
        return true;
    }
    if(id==None && mCarry){mPushed=llclamp(mPushed+.08f*way,-.42f,.42f);sound("tick",llclamp(S32((mPushed+.42f)*5.f),0,4));return true;}
    if(id==None && mShow && !mBusy){mTime=unit(mTime+.06f*way);sound("tick",llclamp(S32(mTime*5.f),0,4));return true;}
    return LLPanel::handleScrollWheel(x,y,clicks);
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mask!=MASK_NONE)return false;
    if(code==KEY_ESCAPE)
    {
        if(mGrab!=None || mSlide!=None || mDown!=None){letGo();return true;}
        if(repeated)return mFraming || mOpen || mCarry || mSight || mShow || mBusy || mView!=Plainly;
        if(mFraming){endFrame();return true;}
        if(mView!=Plainly){endLook();return true;}
        if(mOpen){show(false,mPage);return true;}
        if(mBusy || mArriving){finish();return true;}
        if(mCarry){putBack();return true;}
        if(mSight){sight(false);return true;}
        if(mShow){endShow();return true;}
        if(mLoading>=0){cancelExposure();hint("Echo cancelled");return true;}
        return false;
    }
    if(!gFocusMgr.childHasKeyboardFocus(this) || mSay->hasFocus())return false;
    if(code>='0' && code<='9' && !repeated){activate(Crew+(code=='0'?9:code-'1'),true);return true;}
    if(code=='L' && !repeated){activate(Lamp,true);return true;}
    if(code=='R' && !repeated){activate(Rope,true);return true;}
    const S32 way=code==KEY_LEFT || code==KEY_DOWN?-1:code==KEY_RIGHT || code==KEY_UP?1:0;
    if(way && mButton[Size]->getVisible() && mButton[Size]->hasFocus()){mSize.nudge(way,mNow);sound("tick",way>0?3:1);return true;}
    if(way && mButton[Blend]->getVisible() && mButton[Blend]->hasFocus()){mBlend=llclamp(mBlend+.05f*way,.08f,.88f);return true;}
    if(way && mButton[Fade]->getVisible() && mButton[Fade]->hasFocus()){auto& d=mDoubles[mChosen];d.solid=false;d.opacity=llclamp(d.opacity+.05f*way,.1f,1.f);return true;}
    return false;
}

// ---------------------------------------------------------------- where everything is
S32 Hud::hit(S32 px,S32 py) const
{
    if(!usable())return None;
    const auto in=[&](S32 id){return !mBox[id].isEmpty() && mBox[id].pointInRect(px,py);};
    if(mCompose)
    {
        for(const S32 id:{S32(Format),S32(Take),S32(Grid),S32(Match),S32(Blend),S32(Done)})if(in(id))return id;
        return Pane;
    }
    if(mFraming)return None;
    if(mOpen && mPane.x>.8f)
    {
        for(S32 i=Close;i<Count;++i)if(in(i))return i;
        if(on(-19.f,-62.f,PW+38.f,PH+80.f).pointInRect(px,py))return Pane;
    }
    if(mGo[Shut].x>.5f)return None;
    const F32 x=px/mK,y=(mH-py)/mK,z=stage();
    for(S32 i=Dial;i<Word;++i)if(in(i))return i;
    if(std::abs(x-mGo[RopeX].x)<30.f && y>74.f && y<mGo[RopeY].x+92.f)return Rope;
    if(!mCarry && std::abs(x-mGo[LampX].x)<44.f*z && y>mGo[LampY].x-4.f && y<mGo[LampY].x+LAMP*z)return Lamp;
    if(mShow && mGo[Hang].x>.7f)
    {
        // Where two of them hang over each other, the one whose middle is closer.
        S32 piece=None;F32 least=1.f;
        for(S32 i=0;i<6;++i)
        {
            const Spot p=pieceAt(i);
            const F32 off=llmax(std::abs(x-p.x)/(.5f*pieceWide(i)),std::abs(y-p.y)/(.5f*pieceTall(i)));
            if(off<least){least=off;piece=Piece+i;}
        }
        if(piece!=None)return piece;
    }
    S32 best=None;F32 closest=1e9f;
    for(S32 i=0;i<10;++i)
    {
        const auto& g=mGhost[i];
        if(!g.on || g.y.x>high()+20.f)continue;
        if(const F32 d=apart(x,y,g.x.x,g.y.x-6.f);d<48.f*z*llmin(1.f,g.z.x) && d<closest){closest=d;best=Crew+i;}
    }
    if(best!=None)return best;
    for(S32 i=0;i<10;++i)if(mGhost[i].on && in(Crew+i))return Crew+i;
    if(mCarry && apart(x,y,bx(.5f*WIDE),by(HOMEY)+80.f*z)<60.f*z)return Lamp;
    for(const S32 id:{S32(Talk),S32(Volume),S32(Alerts),S32(Purse),S32(Region),S32(Word),S32(Say)})if(in(id))return id;
    for(S32 i=Print;i<Close;++i)if(in(i))return i;
    return None;
}
void Hud::layout()
{
    mBox={};
    const F32 z=stage();
    if(usable())
    {
        const auto box=[&](F32 x,F32 y,F32 w,F32 h){return LLRect(ll_round(x*mK),mH-ll_round(y*mK),ll_round((x+w)*mK),mH-ll_round((y+h)*mK));};
        if(!mFraming && mGo[Rise].x>.6f)
        {
            for(S32 i=0;i<10;++i)if(mGhost[i].on){const F32 x=bx(mGhost[i].hx);mBox[Crew+i]=box(x-36.f*z,by(EDGE)-96.f*z,72.f*z,high()-by(EDGE)+90.f*z);}
            mBox[Lamp]=box(bx(.5f*WIDE)-44.f*z,by(HOMEY),88.f*z,LAMP*z);
        }
        if(!mFraming)mBox[Rope]=box(mGo[RopeX].x-30.f,82.f,60.f,mGo[RopeY].x+8.f);
        if(mGo[Top].x>.6f && !mFraming)
        {
            for(S32 i=0;i<4;++i){const Spot p=dialAt(i);mBox[Dial+i]=box(p.x-29.f,p.y-29.f,58.f,58.f);}
            if(wordy())mBox[Word]=box(12.f,8.f,268.f,78.f);
            if(timely())mBox[Region]=box(.5f*wide()-165.f,2.f,330.f,86.f);
            mBox[Purse]=box(1326.f+mFar,12.f,126.f,58.f);
            for(S32 i=0;i<3;++i)mBox[Talk+i]=box(1451.f+30.f*i+mFar,20.f,30.f,42.f);
            const Spot p=plate();
            mBox[Say]=box(p.x,p.y,222.f,40.f);
            if(lined())for(S32 i=0;i<6;++i)if(mSpirit[i].found){const Spot h=hookAt(i);mBox[Print+i]=box(h.x-30.f,h.y-2.f,60.f,60.f);}
        }
        if(mShow && mGo[Hang].x>.7f && !mFraming)
            for(S32 i=0;i<6;++i){const Spot p=pieceAt(i);const F32 w=pieceWide(i),h=pieceTall(i);mBox[Piece+i]=box(p.x-.5f*w,p.y-.5f*h,w,h);}
        if(mCompose)
        {
            // On the cloth below the picture.
            const Area f=framing(aspectOf(mFormat));
            const F32 y=aspectOf(mFormat)>0.f?f.y+f.h+llmax(6.f,.5f*(high()-f.y-f.h-38.f)):high()-54.f,wide_[]={112.f,132.f,76.f,96.f,76.f};
            const bool can=selected()!=nullptr,mix_=mView==Matched && can;
            F32 total=112.f+132.f+76.f+76.f+30.f+(can?106.f:0.f)+(mix_?176.f:0.f),x=.5f*(wide()-total);
            const F32 k=llmin(1.f,(wide()-16.f)/total);
            x=.5f*(wide()-total*k);
            for(const S32 id:{S32(Format),S32(Take),S32(Grid),S32(Match),S32(Blend),S32(Done)})
            {
                if((id==Match && !can) || (id==Blend && !mix_))continue;
                const F32 w=(id==Format?wide_[0]:id==Take?wide_[1]:id==Grid?wide_[2]:id==Match?wide_[3]:id==Blend?166.f:wide_[4])*k;
                mBox[id]=box(x,y,w,38.f);x+=w+10.f*k;
            }
        }
        layoutPane();
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButton[i];
        const bool on=!mBox[i].isEmpty() && i!=Say && i!=Crew+1; // the line of text and the viewer's own launcher are there already
        if(b->getVisible()!=on)b->setVisible(on);
        if(on && b->getRect()!=mBox[i])b->setShape(mBox[i]);
    }
    const bool say=!mBox[Say].isEmpty() && mGo[Dark].x<.6f;
    if(say)
    {
        const S32 x=mBox[Say].mLeft+ll_round(24.f*mK),y=mBox[Say].getCenterY(),tall=llmax(20,ll_round(28.f*mK));
        const LLRect edit(x,y+tall/2,mBox[Say].mRight-ll_round(46.f*mK),y+tall/2-tall);
        if(mSay->getRect()!=edit)
        {
            mSay->setShape(edit);
            // Its letters do not get smaller with the HUD.
            const std::string words="Say something…";
            mSay->setLabel(LLStringExplicit(LLFontGL::getFontSansSerif()->getWidth(words)+8<edit.getWidth()?words:std::string("Say…")));
        }
    }
    if(mSay->getVisible()!=say)mSay->setVisible(say);
}

// ---------------------------------------------------------------- every frame
void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mOwner!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion() && setting("AeloGhostlightMotion");
    mNow=LLFrameTimer::getElapsedSeconds();
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    if(first)
    {
        const auto kept=mDoubles; // figures you left are not lost when the HUD comes back in the same place
        const LLUUID where=mRegion,was=mLogin;
        sleep();
        mOwner=gAgentID;mLogin=gAgent.getSessionID();
        mW=w;mH=h;mSince=mNow;mClock=mT=0.f;mStirred=0.f;
        if(was.notNull() && was==mLogin && gAgent.getRegion() && gAgent.getRegion()->getRegionID()==where){mDoubles=kept;mRegion=where;}
        const S32 bits=gSavedSettings.getS32("AeloGhostlightFound");
        for(S32 i=0;i<6;++i)if(bits>>i&1){mSpirit[i].found=true;mSpirit[i].glow.snap(1.f);}
    }
    sSpiritOwner=getHandle();
    if((mDown!=None || mSlide!=None || mGrab!=None) && (!mFocused || w!=mW || h!=mH || LLModalDialog::activeCount()))letGo();
    if(mTalking && mDown!=Talk)endVoice();
    const bool resized=w!=mW || h!=mH;
    mW=w;mH=h;
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;

    mSize.step(fitOf(mW,mH),mOpen && mPage==Setup,mSlide==Size,mHot==Size,mNow,dt,mMotion);
    const F32 before=mK;
    mK=fitOf(mW,mH).now();
    mFar=mW/mK-WIDE;mX=.5f*mFar;mY=mH/mK-HIGH;
    if(first || resized || before!=mK)
    {
        for(S32 i=0;i<12;++i)mGhost[i].x.snap(i<10?bx(mGhost[i].hx):bx(.5f*WIDE));
        if(first)for(auto& g:mGhost)g.y.snap(high()+90.f);
        mGo[RopeX].snap(1470.f+mFar);
        if(!mCarry){mGo[LampX].snap(bx(.5f*WIDE));mGo[LampY].snap(by(HOMEY));}
    }
    mPen.look();
    if(first){if(mMotion)arrive();else finish();}

    // The old place is gone, or the new one is there.
    const bool gone=!gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE;
    if(gone!=mGone && !first){mGone=gone;if(gone)travel();else arrived();}
    mGone=gone;
    if(restricted() && (!mRoll.empty() || mSight || mView!=Plainly || mFraming))
    {
        if(mFraming)endFrame();
        endLook();sight(false,true);
        mRoll.clear();mSelected=0;
        for(auto& s:mSpirit)s.image=nullptr;
    }

    const S32 fresh_=mNews.read(mNow,mFocused);
    if(fresh_>0 && !first)
    {
        // The postman waves.
        auto& g=mGhost[5];
        g.wave=mT;g.sq.hit(7.f);g.happy=mT+1.6f;g.up=mT+1.2f;sing(g,.5f);
    }
    if(mNews.changed==mNow && !mNews.hidden){sound(mNews.change>0?"pay":"send");mGhost[0].happy=mT+1.f;}

    const F32 x=mouse.mX/mK,y=(mH-mouse.mY)/mK;
    if(dt>0.f)
    {
        const F32 share=1.f-std::exp(-24.f*dt);
        mVX=mixed(mVX,llclamp((x-mPX)/dt,-4000.f,4000.f),share);mVY=mixed(mVY,llclamp((y-mPY)/dt,-4000.f,4000.f),share);
    }
    if(std::abs(x-mPX)+std::abs(y-mPY)>1.f)mStirred=mT;
    mPX=x;mPY=y;mMouse=mouse;mCovered=covered || !mFocused;
    if(mGrab!=None && mFocused)drag(x,y);
    follow(dt);
    windows(first);
    layout();
    mHot=mSlide!=None?mSlide:mGrab!=None?mGrab:mDown!=None?mDown:mCovered?S32(None):hit(mouse.mX,mouse.mY);
    for(S32 i=0;i<Count;++i)
    {
        mHover[i].to=mHot==i || (mButton[i]->getVisible() && mButton[i]->hasFocus())?1.f:0.f;
        mHover[i].go(dt,mMotion);
    }
    static constexpr const char* keys[]={"AeloGhostlightMotion","AeloGhostlightSounds","","AeloGhostlightScenes","AeloGhostlightPins","AeloGhostlightGrain"};
    for(S32 i=0;i<6;++i)
    {
        const F32 to=*keys[i] && setting(keys[i])?1.f:0.f;
        mSwitch[i]+=(to-mSwitch[i])*(mMotion && !first?1.f-std::exp(-9.f*dt):1.f);
    }
    hauntWindows();
    hum();
    world();
    if(mExposure.on && mNow>mExposure.until){mExposure=Exposure();hint("Please try again");}
    mLast=mNow;
}
void Hud::follow(F32 dt)
{
    mClock+=dt;mDance+=dt;
    if(mMotion){mT+=dt;}
    else mT+=dt; // smiles and naps have an end, also when nothing sways
    if(mArriving && !mBegun)
    {
        mAge+=dt;
        const auto there=AeloTrio::ready(AeloTrio::GHOSTLIGHT);
        if(usable() && there==AeloTrio::Ready::Yes)begin();
        else if(mAge>3.f || (usable() && there==AeloTrio::Ready::No))finish();
    }
    mLater.run(mClock);
    mGo[Hold_].to=mCarry?.82f:1.f;mGo[Nearer].to=mPushed;
    mGo[LookX].to=mCovered?0.f:llclamp((mPX-.5f*wide())/(.5f*wide()),-1.f,1.f);
    mGo[LookY].to=mCovered?0.f:llclamp((mPY-.525f*high())/(.525f*high()),-1.f,1.f);
    mGo[Swing].to=0.f;
    lampTick(dt);
    ropeTick(dt);
    for(S32 i=0;i<PARTS;++i)mGo[i].go(dt,mMotion);
    mGo[Wave].x=llclamp(mGo[Wave].x,0.f,reach());
    if(std::abs(mGo[Swing].x)>.55f){mGo[Swing].x=mGo[Swing].x>0.f?.55f:-.55f;mGo[Swing].v*=-.2f;}
    for(auto& s:mShake){s.to=0.f;s.go(dt,mMotion);s.x=llclamp(s.x,-.5f,.5f);}
    for(S32 i=0;i<4;++i){mDial[i].to=mHot==Dial+i?1.f:0.f;mDial[i].go(dt,mMotion);}
    for(S32 i=0;i<6;++i)
    {
        auto& p=mPiece[i];
        p.swing.to=0.f;p.swing.go(dt,mMotion);
        if(mGrab!=Piece+i){p.px.to=p.py.to=0.f;p.px.go(dt,mMotion);p.py.go(dt,mMotion);}
    }
    mFlash=llmax(0.f,mFlash*std::exp(-5.5f*dt)-.04f*dt);
    place(dt);
    crew(dt);
    echoTick(dt);

    // What the pointer passes sways a little.
    if(mMotion && !mCovered && mGrab==None && dt>0.f)
    {
        if(lined() && mGo[Top].x>.6f)for(S32 i=0;i<6;++i)if(const Spot p=hookAt(i);mSpirit[i].found && std::abs(mPX-p.x)<34.f && std::abs(mPY-p.y-30.f)<34.f)mSpirit[i].swing.hit(llclamp(.0006f*mVX,-.5f,.5f));
        if(mShow)
        {
            for(S32 i=0;i<6;++i)if(const Spot p=pieceAt(i);std::abs(mPX-p.x)<60.f && std::abs(mPY-p.y)<46.f)mPiece[i].swing.hit(llclamp(.0003f*mVX,-.2f,.2f));
            const F32 k=mPX/wide();
            const S32 board=k<.2f || k>.8f?0:k<.35f || k>.65f?1:None;
            if(board!=None && mPY>120.f && mPY<.84f*high())mShake[board].hit(llclamp(.0003f*mVX,-.2f,.2f));
        }
        if(!mCarry && std::abs(mPX-bx(.5f*WIDE))<50.f && mPY>by(HOMEY) && mPY<by(HOMEY)+LAMP)mGo[Swing].hit(llclamp(.00016f*mVX,-.1f,.1f));
    }

    // Three lights: one on your pointer, one on you, one on whoever is on.
    const auto& me=AeloTrio::seen();
    mBeam[0].x.to=mCovered?.5f*wide():mPX;mBeam[0].y.to=llclamp(mPY+90.f,.72f*high(),.94f*high());
    mBeam[1].x.to=me.here?me.x:.5f*wide();mBeam[1].y.to=me.here?llclamp(me.y-4.f,.5f*high(),.98f*high()):.82f*high();
    S32 star=None;
    for(S32 i=0;i<6;++i)if(const S32 j=(S32(.12f*mDance)+i)%6;mSpirit[j].found && mSpirit[j].here){star=j;break;}
    mBeam[2].x.to=star!=None?mSpirit[star].x:.5f*wide()+420.f*std::sin(.6f*mT);mBeam[2].y.to=star!=None?mSpirit[star].y:.86f*high();
    for(auto& b:mBeam){b.x.go(dt,mMotion);b.y.go(dt,mMotion);b.a.go(dt,mMotion);}

    for(size_t i=0;i<mPaper.size();)
    {
        auto& p=mPaper[i];
        p.vx*=std::exp(-.5f*dt);p.x+=(p.vx+34.f*std::sin(3.f*mT+p.p))*dt;p.y+=p.v*dt;p.p+=5.f*dt;
        if(p.y>high()+10.f){mPaper[i]=mPaper.back();mPaper.pop_back();}else ++i;
    }
    for(size_t i=0;i<mFlight.size();)
    {
        auto& p=mFlight[i];
        p.t+=mMotion?dt:9.f;
        if(p.t<2.55f){++i;continue;}
        if(p.spirit!=None){auto& s=mSpirit[p.spirit];s.image=p.image;s.aspect=p.aspect;s.swing.hit(4.f);sound("tick",4);}
        mFlight.erase(mFlight.begin()+S32(i));
    }
    // Whoever is in the light under your pointer.
    const bool looking=(mCarry || mSight || mShow) && !mBusy && mHot==None && !mCovered && mGrab==None;
    const S32 aim=looking?aimedAt(mPX,mPY):S32(None);
    if(aim!=None && aim!=mAimed && !mShow)sound("sigh",aim);
    mAimed=aim;mGo[Aim].to=aim!=None?1.f:0.f;
    if(const size_t typed=mSay->getText().size();typed!=mTyped){if(typed>mTyped){auto& g=mGhost[S32(typed%10)];g.mo.to=1.f;g.sing=mT+.14f;}mTyped=typed;}
    mPane.go(dt,mMotion);
    mTilt.to=0.f;mTilt.go(dt,mMotion);
    mTurn=mMotion?unit(mTurn+5.f*dt):1.f;
}
void Hud::lampTick(F32 dt)
{
    auto &x=mGo[LampX],&y=mGo[LampY];
    if(mCarry)
    {
        x.w=y.w=12.f;
        if(!mCovered && (mHot==None || mHot==Lamp))
        {
            x.to=mPX+(mPX<220.f?92.f:-92.f);
            y.to=llclamp(mPY-64.f,-20.f,high())-LAMP*lampSize()*.60f;
        }
        mGo[Swing].hit((x.to-x.x)*dt*-.32f);
        return;
    }
    x.to=bx(.5f*WIDE);y.to=by(HOMEY);
    x.w=y.w=mGo[Rise].x<.98f?60.f:12.f;
}
void Hud::ropeTick(F32)
{
    auto &x=mGo[RopeX],&y=mGo[RopeY];
    const F32 home=1470.f+mFar;
    if(mGrab!=Rope){y.to=150.f;x.to=home+(mMotion?2.f*std::sin(.9f*mT):0.f);return;}
    // The further you pull, the harder it gets.
    const F32 to=llclamp(mPY-mRopeBy,140.f,330.f),over=llmax(0.f,to-150.f);
    y.to=150.f+180.f*(1.f-std::exp(-over/150.f));
    x.to=llclamp(mPX,home-50.f,home+50.f);
    if(!mBusy && !mShow && glass())
    {
        mWaveX=x.x;mWaveY=y.x;mGo[Wave].w=9.f;mGo[Wave].to=llmax(0.f,y.x-162.f)*5.2f;
        const bool some=mGo[Wave].to>4.f;
        if(some){if(mCarry)putBack(true);if(mSight)sight(false,true);mGo[Dark].to=0.f;}
        mGo[Spread].to=.7f;mGo[Foot].w=9.f;mGo[Foot].to=some?1.f:0.f;
    }
    else if(mShow && !mBusy){mWaveX=x.x;mWaveY=y.x;mGo[Wave].w=9.f;mGo[Wave].to=reach()-llmax(0.f,y.x-162.f)*8.f;}
    if(std::abs(y.x-mRopeLast)>13.f){mRopeLast=y.x;sound("creak",S32(any(0.f,3.99f)));}
}

// ---------------------------------------------------------------- the picture of the world
void Hud::world()
{
    if(!usable() || (mArriving && !mBegun)){AeloTrio::stop();return;}
    AeloTrio::Show s;
    s.theme=AeloTrio::GHOSTLIGHT;
    s.width=wide();s.height=high();s.scale=mK;s.time=mMotion?mT:0.f;
    const Spot lamp=lampAt();
    const F32 dark=unit(mGo[Dark].x),wave=mGo[Wave].x,many=llclamp(mGo[Many].x,0.f,1.15f),mist=llclamp(mMist+.12f*unit(mGo[Spread].x),0.f,1.f);
    const F32 flicker=mMotion?1.f+.02f*std::sin(11.f*mT)+.02f*std::sin(17.3f*mT):1.f;
    const bool set=wave>3.f,mood=std::abs(mBright-.5f)>.004f || std::abs(mTime-.35f)>.004f || mMist>.004f;
    s.set(0,dark,llmax(0.f,mGo[Reach].x),lamp.x,lamp.y);
    s.set(1,mGo[Nearer].x,llclamp(mGo[Shine].x,0.f,1.2f)*flicker,many,mFlash);
    s.set(2,mFlashX,mFlashY,unit(mGo[Seeing].x),wave);
    s.set(3,mWaveX,mWaveY,mGo[Spread].x,llclamp(mGo[Foot].x,0.f,1.1f));
    s.set(4,mGo[Front].x,mGo[Wings].x,mGo[Middle].x,mGo[SkyCloth].x);
    s.set(5,mShake[0].x,mShake[1].x,mShake[2].x,mShake[3].x);
    s.set(6,mGo[LookX].x,mGo[LookY].x,mGo[Lonely].x,unit(mGo[Lit].x)*(1.f-dark));
    s.set(7,mBright,mTime,set || mMist>.004f?mist:0.f);
    for(S32 i=0;i<3;++i)s.set(8+i,mBeam[i].x.x,mBeam[i].y.x,0.f,llmax(0.f,mBeam[i].a.x)*unit(mGo[Foot].x));
    const auto& me=AeloTrio::seen();
    const F32 ring=unit(mGo[Ring].x);
    s.spots=6;s.to=23;
    for(S32 i=0;i<6;++i)
    {
        const auto& p=mSpirit[i];
        const F32 a0=i*F_TWO_PI/6.f+.40f*mDance,a=a0-.42f*std::cos(a0),lit=.86f+.14f*std::sin(2.1f*mT+2.f*i);
        F32 there=0.f;
        if(set)
        {
            there=p.found?unit(mGo[Shown].x):0.f;
            // Nobody dances in front of your face.
            if(me.here){const F32 w=.5f*me.tall;there*=1.f-.80f*ring*unit((p.y-me.y)/14.f)*std::exp(-(p.x-me.x)*(p.x-me.x)/(w*w+1.f));}
        }
        else there=p.see*lit;
        const F32 facing=ring>.5f?(std::sin(a)<0.f?-1.f:1.f):i==0 && std::sin(.35f*mT)<0.f?-1.f:1.f;
        const F32 lean=.035f*std::sin(.9f*mT+1.7f*i)+.22f*p.bow.x+.09f*ring*std::sin(2.05f*mDance+i)+.42f*ring*mGo[Bows].x;
        s.set(11+i,p.placed || ring>.001f?TALL[i]:0.f,unit(there),lean,facing);
        const F32 eyes=set || p.found || !p.placed?0.f:dark*llmax(0.f,1.5f*std::sin(1.1f*mT+2.4f*i)-.3f)*.85f*(std::sin(3.1f*mT+5.f*i)>-.96f?1.f:0.f);
        s.set(17+i,llmax(0.f,p.glow.x),eyes,mSight || !p.placed?0.f:1.f);
        s.spot[i]=p.now;
    }
    s.set(29,mAcross.mV[VX],mAcross.mV[VY],F32(me.feet.z));
    s.used=30;
    s.soft=s.depth=dark>.003f || set || many>.01f;
    s.noTags=dark>.4f || set || mFraming || mExposure.on;
    if(!s.soft && !mood && mFlash<.004f)s.only(lamp.x-290.f,lamp.y-290.f,lamp.x+290.f,lamp.y+290.f);
    AeloTrio::show(s);
}
// A music box and crickets while the house is empty; the other side by
// lamplight; and all of them together on opening night.
void Hud::hum()
{
    const S32 when=gSavedSettings.getS32("AeloGhostlightMusic");
    const bool music=LLViewerMedia::getInstance()->isParcelAudioPlaying() && !setting("MuteMusic");
    const bool on=when>1 || (when==1 && !music && (mCarry || mSight || mShow || mBusy || mNow-mSince<150.));
    const F32 dark=unit(mGo[Dark].x),stage_=unit(mGo[Wave].x/1500.f);
    const bool gala=mFinale && mShow && mGo[Shut].to<.5f;
    const F32 gains[]={on && !mFinale?.7f*(mShow?1.2f:mixed(.34f,.70f,dark))*(mBusy && !mShow?.35f:1.f):0.f,on?.8f*dark:0.f,on?.9f*(1.f-dark)*(1.f-.8f*stage_):0.f,on && gala?1.f:0.f};
    AeloTrioHum::play("ghostlight",4,gains);
}
