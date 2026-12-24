// SPDX-License-Identifier: LGPL-2.1-only
// MONO in motion. The parts of one camera share one feel: they glide, pass
// their mark by a hair and hold still. A press never waits for any of this.
void Glider::step(F32 goal,F32 dt,bool motion,F32 pull,F32 drag)
{
    if(!motion || !placed){at=goal;speed=0.f;placed=true;return;}
    drag*=std::sqrt(pull);
    for(F32 left=dt;left>0.f;left-=.008f)
    {
        const F32 h=llmin(left,.008f);
        speed+=((goal-at)*pull-speed*drag)*h;
        at+=speed*h;
    }
    if(std::abs(goal-at)<.002f && std::abs(speed)<.03f){at=goal;speed=0.f;}
}

// Everything that has to start from a still picture.
void Hud::begin()
{
    for(auto* g:{&mHide,&mSlide,&mOut,&mRailAt,&mRailWide,&mTab,&mNoteAt,&mNoteUp,&mNoteWide,&mRoll,&mRise,&mScroll})*g=Glider{};
    mRest.reset();
    mNote=SignatureRest::Note{};
    mBirth=0.f;mTurn=-.22f;mTurnSide=-1.f;mSaved=9.f;
    mToast=mPeek=mGone=mLogoHeat=0.f;
    mSeenPage=-1;mSeenStart=0;mNoted=-1;mBubbles.clear();mHeard=0;
    mKeys=false;mUsed=-1;mStill=LLCoordGL(-9999,-9999);mListen=0.;mGrow.fill(0.f);mPush.fill(0.f);mShift.fill(0.f);
    // Let the camera open before it names the place.
    mSign.look=LLFrameTimer::getElapsedSeconds()+(mSign.name.empty()?.7:0.);
}

// 0 in place, 1 out of the picture. Pieces come in one after another.
F32 Hud::away(F32 from) const
{
    return llmax(mGone,mMotion?1.f-SignatureRest::ease((mBirth-from)/.62f):0.f);
}
// What a page turn still has to show of row i.
F32 Hud::shown(S32 i) const
{
    return mMotion?SignatureRest::ease((mTurn-.026f*i)/.28f):1.f;
}

// Off unless somebody turned it on. Then the whole camera steps back together
// and leaves the picture alone until the pointer comes to an edge.
void Hud::rest(bool covered,F32 dt)
{
    const S32 x=mMouse.mX,y=mMouse.mY;
    const bool busy=mQuiet || mVoice || mPlaying || mGrab>=0 || mSay->hasFocus() || (mKeys && hasFocus()) ||
        mNow<mUntil || mNow<mDesk || mBirth<1.2f;
    const bool inside=!covered && x>=0 && y>=0 && x<mW && y<mH;
    const bool called=inside && (mRest>.5f?ownsInput(x,y):x<6 || y<6 || y>=mH-6);
    if(mRest.step(called,!SignatureRest::allowed() || busy,mNow,dt,mMotion,2.4f))sound(AeloMono::Open);
}

void Hud::live(bool covered,F32 dt)
{
    mBirth=mMotion?llmin(9.f,mBirth+dt):9.f;
    mTurn=mMotion?llmin(9.f,mTurn+dt):9.f;
    mSaved=mMotion?llmin(9.f,mSaved+dt):9.f;
    mHide.step(mQuiet?1.f:0.f,dt,mMotion,170.f,2.f);
    mSlide.step(mFold?0.f:1.f,dt,mMotion,230.f,2.f);
    rest(covered,dt);
    mGone=llclamp(llmax(F32(mHide),1.f-F32(mRest)),0.f,1.f);
    if(mSign.step(mNow,dt) && !mQuiet && gFocusMgr.getAppHasFocus())sound(AeloMono::Arrive);

    // The sun and the moon of this region light the rim of the frame.
    if(mNow>=mSkyAt)
    {
        mSkyAt=mNow+.5;
        const LLVector3 sun=LLEnvironment::instance().getSunDirection(),moon=LLEnvironment::instance().getMoonDirection();
        const bool day=sun.mV[VZ]>-.08f;
        const LLVector3& body=day?sun:moon;
        mSunAt=std::atan2(body.mV[VX],body.mV[VY])*RAD_TO_DEG;
        mSunUp=body.isFinite()?SignatureRest::unit(body.mV[VZ]*5.f+.4f)*(day?1.f:.45f):0.f;
        if(!std::isfinite(mSunAt))mSunAt=0.f;
    }
    const F32 k=mMotion?1.f-std::exp(-dt*6.f):1.f;
    mLight=RPTopBarPolicy::easedHeading(mLight,mSunAt-mAngle,mFresh?1.f:k);
    mGleam+=(mSunUp-mGleam)*(mFresh?1.f:k);
}

// After the layout, so everything glides to where it belongs now.
void Hud::settle(F32 dt)
{
    const auto approach=[&](F32& x,F32 target,F32 rate){x+=(target-x)*(mMotion?1.f-std::exp(-rate*dt):1.f);};
    // A key that was just used needs no explanation.
    if(mHot!=mUsed && mGrab<0)mUsed=-1;
    // Nor does one that only slid under a pointer that has not moved since.
    if(std::abs(mMouse.mX-mStill.mX)+std::abs(mMouse.mY-mStill.mY)>5)mStill=LLCoordGL(-9999,-9999);
    const bool tell=mHot>=0 && mHot!=mUsed && mStill.mX<-999 && mGrab<0 && (mGone<.5f || mQuiet) && noted(mHot);
    mNote.step(tell?mHot:-1,dt,mMotion);
    if(mNote.show>0.f && mNote.id>=0)
    {
        if(mNoted!=mNote.id){mNoted=mNote.id;mNoteTurn=0.f;tells(mNoted,mNoteName,mNoteLine);}
        mNoteTurn+=dt;
        const F32 wide_=llceil(wide(mNoteName,12.f,true)+(mNoteLine.empty()?0.f:9.f+wide(mNoteLine,12.f,false)))+30.f;
        F32 x=0.f,y=0.f;
        const auto& r=mBox[mNoted];
        if(!r.isEmpty())
        {
            x=F32(r.getCenterX());
            y=F32(mNoted>=Play && mNoted<=Save?mBar.mTop+21:r.mBottom-18);
            if(mNoted<Region)y=F32(mStage.mTop-9);
            if(mNoted>=Dial && !mCompact)
            {
                // Beside the drawer, so a hint never lies on what it is about.
                x=mDrawer.mRight+wide_*.5f+9.f;y=F32(r.getCenterY());
            }
        }
        else {x=mNoteAt;y=mNoteUp;}
        x=llclamp(x,wide_*.5f+8.f,llmax(wide_*.5f+8.f,mW-wide_*.5f-8.f));
        mNoteAt.step(x,dt,mMotion);mNoteUp.step(y,dt,mMotion);mNoteWide.step(wide_,dt,mMotion);
    }
    else {mNoted=-1;mNoteAt.placed=mNoteUp.placed=mNoteWide.placed=false;}
    // One quiet tick for each new key under the pointer.
    if(mHot!=mLastHot)
    {
        if(mHot>=0 && mHot!=Film && !mFresh && mBirth>1.f && mGrab<0 && mNow>=mNextTick){sound(AeloMono::Hover);mNextTick=mNow+.075;}
        mLastHot=mHot;
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool down=mGrab==i || mButton[i]->hasMouseCapture();
        approach(mHeat[i],mHot==i || down || (mKeys && mButton[i]->getVisible() && mButton[i]->hasFocus())?1.f:0.f,18.f);
        approach(mPush[i],down?1.f:0.f,down?55.f:17.f);
    }
    approach(mLogoHeat,mLogoOver?1.f:0.f,14.f);
    approach(mPlay,mPlaying?1.f:0.f,20.f);
    mLogoOver=false;
    approach(mToast,mNow<mUntil?1.f:0.f,mNow<mUntil?16.f:11.f);
    approach(mBeat,0.f,5.f);
    const bool peeking=mHot==Film && mGrab<0 && mGone<.5f;
    if(peeking)mPeekX=F32(mMouse.mX);
    approach(mPeek,peeking?1.f:0.f,15.f);
    const bool on[]={gSavedSettings.getBOOL(mPage==Prefs?"AeloMonoMotion":mPage==Sound?"AeloMonoSounds":"AeloMonoGrid"),
                     gSavedSettings.getBOOL("AeloMonoFilm")};
    for(S32 i=0;i<2;++i)
    {
        // A page opens with its knobs already in place.
        const bool still=mSeenPage!=mPage;
        const F32 side=on[i]?1.f:0.f,at=instrument(mPage)?fraction(meter(i)):0.f;
        if(still){mFlip[i]=side;mRail[i]=at;}
        approach(mFlip[i],side,20.f);
        if(mGrab==Meter+i)mRail[i]=at;else approach(mRail[i],at,20.f);
    }
    if(mSeenPage!=mPage || mSeenParam!=param()){mCountUp=fraction(param());mSeenParam=param();}
    if(mGrab==Ruler || mGrab==Dial || mGrab==World)mCountUp=fraction(param());else approach(mCountUp,fraction(param()),17.f);
    if(mSeenPage!=mPage)mTab.placed=false;
    mTab.step(F32(choice()),dt,mMotion);
    mRise.step(0.f,dt,mMotion,260.f,2.f);
    // A list rolls from where it stood. What a press hits is already in place.
    if(mSeenPage!=mPage)mRoll=Glider{};
    else if(mMotion && mPageStart!=mSeenStart && mRowStep>0)
    {
        const F32 page=F32((mAxis+mRowSide-1)/mRowSide);
        mRoll.at=llclamp(mRoll.at-F32(mPageStart-mSeenStart)/mRowSide,-page,page);
        mRoll.placed=true;
    }
    mRoll.step(0.f,dt,mMotion,260.f,2.f);
    for(auto& row:mShift){approach(row,0.f,15.f);if(std::abs(row)<.003f)row=0.f;}
    mSeenPage=mPage;mSeenStart=mPageStart;
}

// Which of the keys side by side is down.
S32 Hud::choice() const
{
    if(mPage==Chat)return mLocal?0:1;
    if(mPage==Prefs)return AeloAppearance::monoFinish;
    if(mPage==Light)return value(Colour)==0.f?1:value(Warmth)>25.f?2:0;
    return value(Lens)<39.f?0:value(Lens)<72.f?1:2;
}

bool Hud::noted(S32 id) const
{
    if(id<0 || id>=Count)return false;
    if(id<Rail+7)return true;
    if(id>=Earlier)return mPage==Shots || mPage==Outfits;
    if(id>=Row)
    {
        if(mPage==Shots)return true;
        // A name that does not fit is the only thing a row leaves to say.
        const S32 index=mPageStart+id-Row;
        if(mPage==Tools || index<0 || index>=S32(mItems.size()))return false;
        const bool card=mPage==Outfits && !mBox[Earlier].isEmpty();
        return card?wide(mItems[index].name,11.8f,mLook==mItems[index].id)>mBox[id].getWidth()-12
                   :wide(mItems[index].name,13.f,true)>mBox[id].getWidth()-82;
    }
    switch(id)
    {
        case Film:case Nearby:case Ruler:case Mode:case Mode+1:case Mode+2:case Meter:case Meter+1:
        case Option:case Option+1:case Full:return false;
        case Action:return mPage==Chat?mLocal:wide(mTips[Action],12.5f,true)>mBox[Action].getWidth()-4;
        default:return true;
    }
}

// What a key is called and what it does, in a few words.
void Hud::tells(S32 id,std::string& name,std::string& line) const
{
    static constexpr const char* about[]={"Frame, focus and save a view","Warmth, colour and mood","Find, sort and wear your things",
        "Try on and save your looks","Your messages and nearby chat","Friends, groups and who is near you","Every tool in one place"};
    name.clear();line.clear();
    const auto say=[&](const char* a,const char* b){name=a;line=b;};
    if(id<Rail+7)
    {
        const bool open=!mFold && mPage==sections[id];
        say(titles[sections[id]],open?"Press again to fold the panel":about[id]);
        return;
    }
    if(id>=DeleteShot){say("Remove","Press twice to delete this shot");return;}
    if(id>=Earlier)
    {
        if(mPage==Shots)say("Move earlier","");
        else say("Favorite","Keeps this look at the top");
        return;
    }
    if(id>=Row)
    {
        if(mPage==Shots)say("Go to this view","Right-click twice to replace it");
        else if(mPageStart+id-Row<S32(mItems.size()))name=mItems[mPageStart+id-Row].name;
        return;
    }
    switch(id)
    {
        case Mic:
            if(LLVoiceClient::getInstance()->voiceEnabled())say("Talk","Hold to speak · Right-click for voice settings");
            else say("Talk","Voice is off in preferences");
            break;
        case Audio:say("Sound","MONO clicks · Right-click for every volume");break;
        case Bell:say("Alerts","What happened while you were busy");if(mUnread)line=llformat("%d unread",mUnread);break;
        case Settings:say("MONO settings","Right-click to change the theme");break;
        case User:say("Profile","You, your places and your looks");break;
        case Region:say("Places","Right-click for the world map");break;
        case Money:say("Balance","Press to buy L$");break;
        case Quiet:if(mQuiet)say("Show MONO","Esc works too");else say("Hide MONO","Esc brings it back");break;
        case Play:if(mPlaying)say("Pause","Stay at this view");else say("Glide","Fly through your shots · Right-click to put the film away");break;
        case OpenShots:say("Shots","Reorder, replace or remove them");break;
        case Save:say("Save shot","Keeps this view · Right-click for Photo Studio");break;
        case Back:say("Back","");break;
        case Undo:say("Reset","Only this panel");break;
        case Close:say("Fold panel","");break;
        case Dial:case Cycle:say("Adjust","Drag or scroll · Press for the next control");break;
        case Prev:if(mPage==Shots)say("Shorter Glide","");else say("Previous","");break;
        case Next:if(mPage==Shots)say("Longer Glide","");else say("Next","");break;
        case Action:if(mPage==Chat)say("Send","People near you will see it");else name=mTips[Action];break;
        default:break;
    }
}

// ---------------------------------------------------------------- material
// Corner by corner around a rounded box, from one distance to another.
template<class Ink> void Hud::band(const LLRect& r,F32 radius,F32 inner,F32 outer,const Ink& ink)
{
    if(r.isEmpty())return;
    constexpr S32 step=6,quarter=AurexaProfileDraw::circleSegments/4,corners=quarter/step+1;
    const auto& circle=AurexaProfileDraw::unitCircle();
    radius=llclamp(radius,0.f,llmin(r.getWidth(),r.getHeight())*.5f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for(S32 i=0;i<=corners*4;++i)
    {
        const S32 k=i%(corners*4),corner=k/corners;
        const auto& v=circle[corner*quarter+(k%corners)*step];
        const F32 nx=v.mV[VX],ny=v.mV[VY];
        const F32 x=(corner==0 || corner==3?r.mRight-radius:r.mLeft+radius)+nx*radius;
        const F32 y=(corner<2?r.mTop-radius:r.mBottom+radius)+ny*radius;
        const std::pair<LLColor4,LLColor4> c=ink(x,y);
        gGL.color4fv(c.first.mV);gGL.vertex2f(x+nx*inner,y+ny*inner);
        gGL.color4fv(c.second.mV);gGL.vertex2f(x+nx*outer,y+ny*outer);
    }
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
// One colour running out into another, from the top of a box to its foot.
void Hud::fade(const LLRect& r,const LLColor4& top,const LLColor4& foot)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.color4fv(top.mV);gGL.vertex2i(r.mLeft,r.mTop);gGL.vertex2i(r.mRight,r.mTop);
    gGL.color4fv(foot.mV);gGL.vertex2i(r.mLeft,r.mBottom);gGL.vertex2i(r.mRight,r.mBottom);
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
// The soft shadow of something that stands in front of the picture.
void Hud::lift(LLRect r,F32 radius,F32 strength) const
{
    r.translate(0,-4);
    const LLColor4 dark=LLColor4(0.f,0.f,0.f,1.f);
    band(r,radius,-6.f,6.f,[&](F32,F32){return std::make_pair(dark%(.34f*strength),dark%(.15f*strength));});
    band(r,radius,6.f,26.f,[&](F32,F32){return std::make_pair(dark%(.15f*strength),dark%0.f);});
}
// A machined edge catches the studio light along the top and loses it below.
void Hud::plate(LLRect r,F32 radius,const LLColor4& fill,F32 heat) const
{
    if(r.isEmpty())return;
    rounded(r,radius,mix(fill,white,.15f+.14f*heat),mix(fill,white,.045f+.05f*heat));
    r.stretch(-1);
    rounded(r,radius-1.f,fill,fill);
}

// The frame is a real edge around the picture. Its bevel shines where the
// region's sun stands, so turning the camera sends the light around it.
void Hud::paintRim(F32 show) const
{
    const auto& r=mStage;
    if(show<.01f || r.getWidth()<60 || r.getHeight()<60)return;
    const F32 a=mLight*DEG_TO_RAD,dx=std::sin(a),dy=std::cos(a);
    const F32 w=r.getWidth()*.5f,h=r.getHeight()*.5f,cx=r.mLeft+w,cy=r.mBottom+h;
    const F32 reach=llmin(std::abs(dx)>.0001f?w/std::abs(dx):1.e6f,std::abs(dy)>.0001f?h/std::abs(dy):1.e6f);
    const F32 lx=cx+dx*reach,ly=cy+dy*reach,spread=llclamp((w+h)*.34f,90.f,300.f);
    const auto& circle=AurexaProfileDraw::unitCircle();
    constexpr S32 quarter=AurexaProfileDraw::circleSegments/4;
    constexpr F32 radius=23.f;
    const auto light=[&](F32 x,F32 y,F32 ny)
    {
        const F32 d=((x-lx)*(x-lx)+(y-ly)*(y-ly))/(spread*spread);
        return show*(.075f+.05f*llmax(0.f,-ny)+.80f*mGleam*std::exp(-d));
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for(S32 layer=0;layer<2;++layer)
    {
        // A bright hairline, then its faint reflection one pixel inside.
        const F32 in=layer?3.6f:1.15f,out=layer?1.15f:-.35f,k=layer?.22f:1.f;
        gGL.begin(LLRender::TRIANGLE_STRIP);
        const auto put=[&](F32 x,F32 y,F32 nx,F32 ny)
        {
            const F32 v=light(x,y,ny)*k;
            gGL.color4fv((needle%v).mV);gGL.vertex2f(x-nx*out,y-ny*out);
            gGL.color4fv((needle%(layer?0.f:v*.55f)).mV);gGL.vertex2f(x-nx*in,y-ny*in);
        };
        constexpr S32 cuts=14;
        for(S32 side=0;side<=4;++side)
        {
            const S32 q=side%4;
            const F32 ox=q==0 || q==3?r.mRight-radius:r.mLeft+radius,oy=q<2?r.mTop-radius:r.mBottom+radius;
            if(side)
            {
                // Along the straight edge from the corner before this one.
                const S32 p=side-1;
                const F32 px=p==0 || p==3?r.mRight-radius:r.mLeft+radius,py=p<2?r.mTop-radius:r.mBottom+radius;
                const auto& n=circle[side*quarter];
                for(S32 i=1;i<cuts;++i)
                {
                    const F32 u=F32(i)/cuts;
                    put(px+(ox-px)*u+n.mV[VX]*radius,py+(oy-py)*u+n.mV[VY]*radius,n.mV[VX],n.mV[VY]);
                }
            }
            for(S32 i=0;i<=quarter;i+=6)
            {
                const auto& n=circle[q*quarter+i];
                put(ox+n.mV[VX]*radius,oy+n.mV[VY]*radius,n.mV[VX],n.mV[VY]);
                if(side==4)break;
            }
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// ---------------------------------------------------------------- moments
// Seven blades close over the picture for a moment when a shot is kept.
void Hud::paintIris() const
{
    constexpr F32 length=.44f;
    if(!mMotion || mSaved>=length || mStage.isEmpty())return;
    const F32 u=mSaved/length,shut=std::pow(std::sin(F_PI*std::sqrt(u)),.75f);
    const F32 w=F32(mStage.getWidth()),h=F32(mStage.getHeight());
    const F32 cx=mStage.mLeft+w*.5f,cy=mStage.mBottom+h*.5f,outer=std::sqrt(w*w+h*h)*.62f;
    const F32 hole=SignatureRest::blend(outer,llmin(w,h)*.20f,shut),turn=1.25f*shut;
    constexpr S32 blades=7;
    LLLocalClipRect clip(mStage);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    std::array<LLVector2,blades+1> in,out;
    for(S32 i=0;i<=blades;++i)
    {
        const F32 a=i*F_TWO_PI/blades+turn;
        in[i]=LLVector2(std::cos(a),std::sin(a));
        // Each blade swings about a pin on the rim, so its edge runs on past the hole.
        const F32 b=a+.95f;
        out[i]=LLVector2(std::cos(b),std::sin(b));
    }
    gGL.begin(LLRender::TRIANGLES);
    const auto at=[&](const LLVector2& v,F32 r,const LLColor4& c){gGL.color4fv(c.mV);gGL.vertex2f(cx+v.mV[VX]*r,cy+v.mV[VY]*r);};
    const F32 far_=outer*1.6f,alpha=SignatureRest::unit(shut*5.f);
    for(S32 i=0;i<blades;++i)
    {
        const F32 sheen=.05f+.05f*in[i].mV[VY];
        const auto edge=mix(graphite,white,sheen+.05f)%alpha,back=mix(graphite,white,llmax(0.f,sheen-.02f))%alpha;
        at(in[i],hole,edge);at(in[i+1],hole,edge);at(out[i+1],far_,back);
        at(in[i],hole,edge);at(out[i+1],far_,back);at(out[i],far_,back);
    }
    for(S32 i=0;i<blades;++i)
    {
        const LLVector2 a=in[i]*hole,b=out[i]*far_,along=b-a;
        const F32 n=1.f/llmax(.001f,std::sqrt(along.mV[VX]*along.mV[VX]+along.mV[VY]*along.mV[VY]));
        const LLVector2 side(-along.mV[VY]*n*.8f,along.mV[VX]*n*.8f);
        const auto line=white%(.30f*alpha),gone=white%(.05f*alpha);
        const auto v=[&](const LLVector2& p,F32 k,const LLColor4& c){gGL.color4fv(c.mV);gGL.vertex2f(cx+p.mV[VX]+side.mV[VX]*k,cy+p.mV[VY]+side.mV[VY]*k);};
        v(a,-1.f,line);v(a,1.f,line);v(b,1.f,gone);v(a,-1.f,line);v(b,1.f,gone);v(b,-1.f,gone);
    }
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}

// The new picture flies from the frame to its place on the film.
void Hud::paintKeep()
{
    constexpr F32 from=.20f,length=.52f;
    if(!mMotion || mSaved<from || mSaved>=from+length || mBox[Film].isEmpty())return;
    const S32 shot=Glide::selected();
    if(shot<0 || shot>=Glide::count() || mPrivate || !mReady[mSlots[shot]])return;
    const F32 u=SignatureRest::unit((mSaved-from)/length),k=u*u*(3.f-2.f*u);
    const auto& f=mBox[Film];
    const F32 x0=F32(mStage.getCenterX()),y0=F32(mStage.getCenterY()),w0=llmin(mStage.getWidth()*.40f,430.f);
    const F32 x1=f.mLeft+3.f+shot*(f.getWidth()-6.f)/llmax(1,Glide::count()-1),y1=F32(f.getCenterY());
    const F32 w=SignatureRest::blend(w0,40.f,k),x=SignatureRest::blend(x0,x1,k),y=SignatureRest::blend(y0,y1,k)+std::sin(F_PI*k)*46.f;
    const LLRect picture=centered(ll_round(x),ll_round(y),ll_round(w),ll_round(w*.5625f));
    LLRect paper=picture;paper.stretch(llmax(2,ll_round(w*.016f)));
    lift(paper,6.f,.9f);
    box(paper,5.f,white);
    mini(0.f,picture,1.f,shot);
}

// Rest on the film to see what is there before going there.
void Hud::paintPeek()
{
    if(mPeek<.02f || mBox[Film].isEmpty())return;
    const auto& f=mBox[Film];
    const F32 at=SignatureRest::unit((mPeekX-f.mLeft)/llmax(1,f.getWidth()));
    F32 gap=1.f;
    const bool picture=!mPrivate && nearest(at,gap)>=0 && gap<.11f;
    const S32 w=picture?168:64,h=picture?118:28;
    const S32 x=llclamp(ll_round(mPeekX),llmax(mStage.mLeft+w/2+6,w/2+6),llmax(w/2+6,mStage.mRight-w/2-6));
    const LLRect card=centered(x,mBar.mTop+10+h/2-ll_round(8.f*(1.f-mPeek)),w,h);
    lift(card,13.f,mPeek);
    rounded(card,13.f,mix(mSurface,white,.22f)%mPeek,mix(mSurface,white,.07f)%mPeek);
    LLRect inner=card;inner.stretch(-1);
    box(inner,12.f,mBase%(.97f*mPeek));
    const S32 y=card.mBottom+13;
    if(picture)mini(at,LLRect(card.mLeft+4,card.mTop-4,card.mRight-4,card.mTop-94),mPeek,-1,9.f);
    const F32 shot=at*(Glide::count()-1);
    const bool key=Glide::count()>1 && std::abs(shot-ll_round(shot))<.09f;
    const std::string time=llformat("%.1fs",value(Speed)*at);
    if(!picture){center(time,card,11.6f,white%mPeek,true);return;}
    label(key?llformat("Shot %02d",ll_round(shot)+1):"Glide",card.mLeft+10,y,90,11.f,white%mPeek,true);
    label(time,card.mRight-10,y,50,11.f,ash%mPeek,false,LLFontGL::RIGHT);
}

// A name is found the way MONO finds a frame. The playhead runs along the
// ruler, and each letter comes into focus as it passes.
bool Hud::naming() const
{
    return mSign.standing() && !(mQuiet && mGone>.5f) && !(mCompact && !mFold) &&
        mStage.getWidth()>=420 && mStage.getHeight()>=330 && !AurexaRLV::blocked("showloc");
}
// The house lights go down for a title, so it reads on snow and on night.
void Hud::paintDusk() const
{
    if(!naming())return;
    const F32 a=.50f*mSign.fade()*(mMotion?mSign.in(0.f,.6f):1.f);
    const S32 full=llmin(mStage.getHeight(),390),hold=full*52/100;
    constexpr S32 steps=12;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for(S32 i=0;i<=steps+1;++i)
    {
        const F32 u=llmax(0.f,F32(i-1)/steps),y=i?mStage.mTop-hold-(full-hold)*u:F32(mStage.mTop);
        const F32 k=1.f-u*u*(3.f-2.f*u);
        gGL.color4fv((graphite%(a*k)).mV);
        gGL.vertex2f(F32(mStage.mLeft),y);gGL.vertex2f(F32(mStage.mRight),y);
    }
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
void Hud::paintSign()
{
    if(!naming())return;
    const bool still=!mMotion;
    const F32 t=mSign.age,a=mSign.fade(),x=F32(mStage.getCenterX()),y=F32(mStage.mTop)-126.f;
    const F32 room=mStage.getWidth()-90.f;
    F32 px=46.f,total=wide(mSign.name,px,false);
    if(total>room){px=llmax(20.f,px*room/total);total=wide(mSign.name,px,false);}
    const F32 u=still?1.f:SignatureRest::unit((t-.18f)/1.05f),run=u*u*(3.f-2.f*u);
    const F32 open=still?1.f:mSign.in(.02f,.5f);
    const F32 half=(llmin(total,room)*.5f+34.f)*open,head=SignatureRest::blend(x-half,x+half,run);
    // Letters, each with its own focus.
    LLWString words=utf8str_to_wstring(mSign.name);
    F32 at=x-total*.5f;
    const F32 ratio=total/llmax(1.f,letters(words,px));
    for(std::size_t i=0;i<words.size();++i)
    {
        const std::string one=wstring_to_utf8str(words.substr(i,1));
        const F32 w=wide(one,px,false)*ratio,mid=at+w*.5f;
        at+=w;
        if(one==" ")continue;
        const F32 focus=SignatureRest::unit((head-mid)/46.f+.35f),blur=(1.f-focus)*(1.f-focus);
        const F32 ink=a*open*(.10f+.90f*focus);
        if(blur>.02f)
        {
            const F32 r=1.2f+6.5f*blur;
            for(S32 k=0;k<5;++k)
            {
                const F32 b=k*F_TWO_PI/5.f+.4f;
                letter(one,mid+r*std::cos(b),y+r*std::sin(b),px*(1.f+.05f*blur),white%(ink*.24f*llmin(1.f,blur*3.f)));
            }
        }
        if(focus>.5f)letter(one,mid,y-1.5f,px,graphite%(.30f*a*focus));
        letter(one,mid,y,px,white%(ink*(1.f-.8f*blur)));
    }
    // The ruler and its playhead.
    const F32 base=y-px*.5f-17.f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const S32 ticks=S32(half/6.f);
    for(S32 i=-ticks;i<=ticks;++i)
    {
        const F32 tx=x+i*6.f,d=(tx-head)/17.f,near_=std::exp(-d*d)*(still?0.f:1.f-.75f*SignatureRest::unit((t-1.3f)/.5f));
        const F32 edge=SignatureRest::unit((half-std::abs(tx-x))/60.f);
        notch(tx,base,(i%5?2.2f:4.2f)+8.f*near_,1.f,white%(a*edge*((tx<=head?.82f:.30f)+.18f*near_)));
    }
    notch(head,base,14.f,2.f,needle%(a*open));
    gl_rect_2d(LLRect(ll_round(head)-3,ll_round(base)+16,ll_round(head)+3,ll_round(base)+12),needle%(a*open));
    const F32 under=still?1.f:mSign.in(.95f,.55f);
    if(!mSign.detail.empty())
    {
        const S32 dy=ll_round(base-27.f-7.f*(1.f-under));
        label(mSign.detail,ll_round(x),dy-1,ll_round(room),15.f,graphite%(.45f*a*under),false,LLFontGL::HCENTER);
        label(mSign.detail,ll_round(x),dy,ll_round(room),15.f,white%(.92f*a*under),false,LLFontGL::HCENTER);
    }
}

// One dark slip that moves from key to key. Its mark points at the key.
void Hud::paintNote()
{
    const F32 a=mNote.show;
    if(a<.02f || mNoted<0 || mBox[mNoted].isEmpty())return;
    const bool up=mNoted>=Play && mNoted<=Save,beside=mNoted>=Dial && !mCompact;
    const F32 slide=5.f*(1.f-a);
    const S32 x=ll_round(F32(mNoteAt)-(beside?slide:0.f)),y=ll_round(F32(mNoteUp)+(beside?0.f:up?-slide:slide));
    const LLRect slip=centered(x,y,ll_round(F32(mNoteWide)),29);
    lift(slip,14.f,.8f*a);
    rounded(slip,14.5f,mix(graphite,white,.25f)%a,mix(graphite,white,.10f)%a);
    LLRect inner=slip;inner.stretch(-1);
    box(inner,13.5f,mix(mBase,mSurface,.6f)%a);
    const auto& key=mBox[mNoted];
    if(beside)gl_rect_2d(LLRect(slip.mLeft+5,y+5,slip.mLeft+7,y-5),needle%a);
    else
    {
        const S32 mark=llclamp(key.getCenterX(),slip.mLeft+14,slip.mRight-14);
        const S32 top=up?slip.mBottom+3:slip.mTop-1;
        gl_rect_2d(LLRect(mark-5,top,mark+5,top-2),needle%a);
    }
    const F32 ink=a*SignatureRest::unit(mNoteTurn/.11f+(mMotion?0.f:1.f));
    LLLocalClipRect clip(inner);
    const F32 one=wide(mNoteName,12.f,true),all=one+(mNoteLine.empty()?0.f:9.f+wide(mNoteLine,12.f,false));
    const S32 l=ll_round(x-all*.5f)+(beside?2:0);
    label(mNoteName,l,y,ll_round(one)+8,12.f,white%ink,true);
    if(!mNoteLine.empty())label(mNoteLine,l+ll_round(one+9.f),y,ll_round(all-one)+6,12.f,ash%ink);
}

void Hud::paintToast()
{
    if(mToast<.02f || mHint.empty())return;
    const F32 a=mToast;
    const S32 w=llmin(mW-24,llceil(wide(mHint,12.6f,false))+52);
    const bool bar=!mBar.isEmpty() && mGone<.5f;
    const S32 mid=mStage.getWidth()>w+28 && !mCompact?mStage.getCenterX():mW/2;
    // Above the hints of the bar, and above the film picture if that is up.
    const S32 y=(bar?mBar.mTop+64+ll_round(84.f*mPeek):llmax(84,mH/5))-ll_round(9.f*(1.f-a));
    const LLRect toast=centered(mid,y,w,37);
    lift(toast,18.f,a);
    rounded(toast,18.5f,mix(graphite,white,.25f)%a,mix(graphite,white,.10f)%a);
    LLRect inner=toast;inner.stretch(-1);
    box(inner,17.5f,graphite%(.97f*a));
    dot(toast.mLeft+20,y,6,needle%a);
    label(mHint,toast.mLeft+33,y,w-44,12.6f,white%a);
}

// Keyboard users see where they are. A pointer does not need a second ring.
void Hud::paintFocus() const
{
    if(!mKeys || mGone>.5f)return;
    for(S32 i=0;i<Count;++i)
        if(mButton[i]->getVisible() && mButton[i]->hasFocus() && !mBox[i].isEmpty())
        {
            const auto& r=mBox[i];
            const F32 radius=i>=Dial && i<=Ruler?10.f:llmin(llmin(r.getWidth(),r.getHeight())*.5f,18.f);
            band(r,radius,-.4f,1.8f,[](F32,F32){return std::make_pair(needle,needle);});
        }
}

// ---------------------------------------------------------------- letters
// A thin upright with soft ends, at any height.
void Hud::notch(F32 x,F32 y,F32 half,F32 thick,const LLColor4& ink)
{
    const F32 l=x-thick*.5f,r=x+thick*.5f,fade=llmin(.9f,half);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for(const auto [at,k]:{std::pair<F32,F32>{half+.5f,0.f},{half-fade+.5f,1.f},{fade-half-.5f,1.f},{-half-.5f,0.f}})
    {
        gGL.color4fv((ink%k).mV);gGL.vertex2f(l,y+at);gGL.vertex2f(r,y+at);
    }
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
F32 Hud::wide(const std::string& s,F32 px,bool bold)
{
    F32 scale=1.f;
    const auto* font=face(px,bold,scale);
    return font && !s.empty()?F32(font->getWidth(s))*scale:0.f;
}
F32 Hud::letters(const LLWString& words,F32 px)
{
    F32 all=0.f;
    for(std::size_t i=0;i<words.size();++i)all+=wide(wstring_to_utf8str(words.substr(i,1)),px,false);
    return all;
}
// One letter at a place between pixels.
void Hud::letter(const std::string& one,F32 x,F32 y,F32 px,const LLColor4& ink)
{
    if(ink.mV[3]<.005f)return;
    F32 scale=1.f;
    const auto* font=face(px,false,scale);
    if(!font)return;
    const AurexaProfileDraw::Placed transform(x,y,0.f,scale,scale);
    font->render(utf8str_to_wstring(one),0,0.f,0.f,ink,LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
}
