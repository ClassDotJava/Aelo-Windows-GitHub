// SPDX-License-Identifier: LGPL-2.1-only
// The flap's zipper, its pins and the controls it holds.
// Keep arc lengths in the designer's units. Gathering affects the horizontal
// coordinate and tangent, never the spacing of teeth along the cloth.
Hud::Spot Hud::at(F32 u) const
{
    if(mPath.size()<2)return {0.f,0.f,0.f,-1.f};
    const F32 d=unit(u)*mLength;
    size_t i=1;
    while(i+1<mPath.size() && mPath[i].d<d)++i;
    const auto& a=mPath[i-1];
    const auto& b=mPath[i];
    const F32 k=(d-a.d)/llmax(.01f,b.d-a.d);
    const F32 scale=gather()*mScale,dx=(b.x-a.x)*scale,dy=(a.y-b.y)*mDrop;
    const F32 length=llmax(.001f,std::sqrt(dx*dx+dy*dy));
    return {a.x*scale+dx*k,F32(mH)-a.y*mDrop+dy*k,dx/length,dy/length};
}

// Where the grip would be at this point of the stroke, including the fold.
Hud::Spot Hud::gripAt(F32 u) const
{
    auto p=at(u);
    p.x*=(.058f+.942f*unit(u))/gather();
    return p;
}

void Hud::buildPath()
{
    mPathW=mW;mPathH=mH;mPath.clear();
    const auto put=[&](F32 x,F32 y){
        F32 d=0.f;
        if(!mPath.empty())
        {
            const auto& p=mPath.back();
            const F32 dx=x-p.x,dy=y-p.y;
            d=p.d+std::sqrt(dx*dx+dy*dy);
        }
        mPath.push_back({x,y,d});
    };
    put(390.f,14.f);put(390.f,438.f);
    for(S32 i=1;i<=48;++i)
    {
        const F32 u=i/48.f,v=1.f-u;
        put(390.f*v*v*(v+3.f*u)+1008.f*v*u*u+200.f*u*u*u,
            440.f*v*v*v+1812.f*v*v*u+1824.f*v*u*u+609.f*u*u*u);
    }
    for(S32 x=194;x>=44;x-=5)put(F32(x),609.f+(200.f-x)*.018f);
    mLength=mPath.back().d;
}

// A hand following the zipper must follow the moving edge as well as its
// curve. Project on the grip's own trajectory, including the turn at the hem.
F32 Hud::project(F32 x,F32 y) const
{
    F32 distance=1.e30f,best=0.f;
    const auto grip=[&](const Point& p){
        return Point{p.x*(.058f+.942f*p.d/mLength)*mScale,F32(mH)-p.y*mDrop,p.d};
    };
    auto a=grip(mPath.front());
    for(size_t i=1;i<mPath.size();++i)
    {
        const auto b=grip(mPath[i]);
        const F32 dx=b.x-a.x,dy=b.y-a.y;
        const F32 k=unit(((x-a.x)*dx+(y-a.y)*dy)/llmax(.001f,dx*dx+dy*dy));
        const F32 ex=x-a.x-dx*k,ey=y-a.y-dy*k,dist=ex*ex+ey*ey;
        if(dist<distance){distance=dist;best=(a.d+k*(b.d-a.d))/mLength;}
        a=b;
    }
    return best;
}

void Hud::drag(S32 x,S32 y)
{
    const F32 dx=F32(x-mPress.mX),dy=F32(y-mPress.mY);
    if(!mDragging && dx*dx+dy*dy<16.f)return;
    if(!mDragging){mDragging=true;if(mMotion)sound("needle");}
    const auto start=gripAt(mPressAt);
    mShown=1.f-project(start.x+dx,start.y+dy);
}

void Hud::letGo()
{
    mHolding=mDragging=mSampling=mSizing=mScrubbing=mCompare=false;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}

bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mSampling)
    {
        moveSwatch(x,y);
        // Beside the eye, or on the samples that came out over it.
        const bool inside=mScrubbing?(x>=0 && x<mW && y>=0 && y>mPress.mY-108 && y<llmax(mPress.mY+108,swatchY()+62)):
            mBox[Look].pointInRect(x,y);
        endSwatch(inside && mFocused && mOwner==gAgentID && mLogin==gAgent.getSessionID() && !LLModalDialog::activeCount());
        return true;
    }
    if(mSizing){mSize.slide(x);letGo();sound("snap");return true;}
    if(!mHolding)return LLPanel::handleMouseUp(x,y,mask);
    drag(x,y);
    const bool pulled=mDragging;
    const F32 start=(1.f-mPressAt)/llmax(.01f,1.f-closedAt());
    const bool close=pulled?(std::abs(mShown-start)>.16f?mShown>start:mShown>.5f):!mZipped;
    letGo();
    if(mFocused && mOwner==gAgentID && mLogin==gAgent.getSessionID() && !LLModalDialog::activeCount())
        zip(close);
    return true;
}

void Hud::readPins()
{
    mPins={true,true,false,true,false,false};
    if(!gSavedPerAccountSettings.controlExists("AeloSeamPins"))return;
    const auto ids=gSavedPerAccountSettings.getLLSD("AeloSeamPins");
    if(!ids.isArray())return;
    mPins.fill(false);
    for(auto i=ids.beginArray();i!=ids.endArray();++i)
        for(S32 j=0;j<Rows;++j)if(i->asString()==keys[j])mPins[j]=true;
}

void Hud::writePins()
{
    if(!gSavedPerAccountSettings.controlExists("AeloSeamPins"))return;
    LLSD ids=LLSD::emptyArray();
    for(S32 j=0;j<Rows;++j)if(mPins[j])ids.append(keys[j]);
    gSavedPerAccountSettings.setLLSD("AeloSeamPins",ids);
}

void Hud::refresh()
{
    mReadAt=mNow+.45;
    const auto* region=gAgent.getRegion();
    mPlace=AurexaRLV::blocked("showloc")?"Location hidden":region?region->getName():"World";
    LLSD values;values["datetime"]=S32(time_corrected());
    mClock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
        "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
    LLStringUtil::format(mClock,values);
    if(gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar"))
    {
        // Group the thousands: L$ 4,828.
        std::string digits=std::to_string(std::abs(gStatusBar->getBalance()));
        for(S32 at=S32(digits.size())-3;at>0;at-=3)digits.insert(size_t(at),",");
        mBalance=AeloWallet::shown((gStatusBar->getBalance()<0?"L$ -":"L$ ")+digits);
    }
    else mBalance="L$ ••••";
    const F32 rate=F32(LLTrace::get_frame_recording().getPeriodMeanPerSec(LLStatViewer::FPS));
    mRate=std::isfinite(rate) && rate>0.f?std::to_string(ll_round(rate))+" FPS":"";
    // Count only live, unmuted conversations, and none while notices are private.
    S32 unread=0;
    if(!mPrivate && LLIMModel::instanceExists())
        for(const auto& [id,session]:LLIMModel::instance().mId2SessionMap)
        {
            if(id.isNull() || !session || LLMuteList::getInstance()->isMuted(id))continue;
            if(session->isP2PSessionType() && LLMuteList::getInstance()->isMuted(session->mOtherParticipantID))continue;
            unread+=llmax(0,session->mParticipantUnreadMessageCount);
        }
    if(unread>mUnread)mBadge=0.f;
    mUnread=unread;
}

void Hud::playUnzip()
{
    if(mUnzipPlayed)return;
    mUnzipPlayed=true;
    sound("open");
    // Keep the teeth responsive on quick reversals without layering cries.
    if(mNow>=mNextUnleash)
    {
        sound("unleash");
        mNextUnleash=mNow+1.45;
    }
}

void Hud::zip(bool up)
{
    if(mZipped==up)return;
    mZipped=up;
    gSavedSettings.setBOOL("AeloSeamZipped",up);
    // The slider sets off with a tug on the pull and the run of teeth sounds.
    mSwing.velocity+=up?2.2f:-2.2f;
    if(up)sound("close");
    else playUnzip();
    if(mMotion && (mShown==0.f || mShown==1.f))sound("needle");
}

void Hud::pickLook(S32 look)
{
    mLook=llclamp(look,0,lookCount-1);
    gSavedSettings.setS32("AeloSeamLook",mLook);
    mFlash=0.f;
    sound(mLook?"apply":"reset");
}

// Slide out a tailor's sample book from the moon dial. The live preview
// never writes settings. Only a tap or a deliberate release stores a look.
void Hud::beginSwatch(S32 x,S32 y)
{
    mButton[Look]->setFocus(true);
    mPress=LLCoordGL(x,y);mPressedAt=mNow;
    mAnchor=F32(llclamp(x,156,mW-37));
    mSample=mLook;mCompare=mScrubbing=false;mSampling=true;
    gFocusMgr.setMouseCapture(this);
}

void Hud::moveSwatch(S32 x,S32)
{
    if(!mSampling || (!mScrubbing && mPress.mX-x<6))return;
    const S32 next=llclamp(ll_round((swatchStart()-x)/swatchPitch()),0,lookCount-1);
    if(!mScrubbing || mSample!=next)
    {
        mFlash=0.f;
        sound("select",next);
    }
    mScrubbing=true;mCompare=false;mSample=next;
}

void Hud::endSwatch(bool keep)
{
    const bool tap=!mScrubbing && !mCompare && mNow-mPressedAt<.24;
    const bool commit=keep && (tap || mScrubbing);
    const S32 next=tap?cycle():mSample;
    letGo();
    if(commit)pickLook(next);
}

void Hud::open(S32 tool)
{
    bool ok=true;
    switch(tool)
    {
        case Inventory: ok=!AurexaRLV::blocked("showinv") && mLaunch("inventory",false);break;
        case Outfits: ok=mLaunch("appearance",false);break;
        case Photo: ok=mLaunch("snapshot",false);break;
        case Chat: if(!mLaunch("chat",false))LLFloaterReg::showInstance("im_container");break;
        case People: LLFloaterReg::showInstance("aelo_people");break;
        case Light: LLFloaterReg::showInstance("aurexa_environment");break;
        default: return;
    }
    if(!ok)hint("This tool is unavailable");
    else sound("select",tool);
}

void Hud::activate(S32 id)
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !mFocused)return;
    if(id>=Inventory && id<Tools){open(id);return;}
    if(id>=Pin && id<Pull)
    {
        const S32 tool=id-Pin;
        mPins[tool]=!mPins[tool];mPinAge[tool]=0.f;writePins();
        hint(std::string(mPins[tool]?"Pinned ":"Unpinned ")+names[tool]);
        sound(mPins[tool]?"on":"off");return;
    }
    if(id==Pull){mUnzipPlayed=false;zip(!mZipped);return;}
    if(id==Place)
    {
        if(AurexaRLV::blocked("showloc") || !mLaunch("places",false))hint("Places unavailable");
        else sound("travel");
        return;
    }
    if(id==Compass){LLFloaterReg::toggleInstance("world_map");sound("select",7);return;}
    if(id==Talk){if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;}
    if(id==Volume){gSavedSettings.setBOOL("MuteAudio",!gSavedSettings.getBOOL("MuteAudio"));return;}
    if(id==Shot){if(!mLaunch("snapshot_native",false))hint("Snapshots unavailable");else sound("snap");return;}
    if(id==Look){pickLook(cycle());return;}
    if(id==Rose){mAside=true;settings();return;}
    if(id>=Stud && id<Close){open(mStudTool[id-Stud]);return;}
    if(id==Close){settings();return;}
    if(id>=Choice)
    {
        const S32 row=id-Choice;
        if(row<2)
        {
            const char* key=row?"AeloSeamSounds":"AeloSeamMotion";
            const bool enabled=!gSavedSettings.getBOOL(key);
            if(row==1 && !enabled)sound("off");
            gSavedSettings.setBOOL(key,enabled);
            if(row==0 || enabled)sound(enabled?"on":"off");
        }
        else if(id!=Size)
        {
            settings();
            LLFloaterReg::showInstance(row==3?"aurexa_theme":"notification_well_window");
        }
    }
}

// A patch answers together with the name sewn on its lower edge.
LLRect Hud::patchBox(S32 i) const
{
    const auto& p=patches[i];
    const F32 k=patchScale(),fold=gather(),x=p.x*fold*mScale,y=mH-p.y*mDrop;
    const F32 a=.47f*p.wide*k*fold,b=.47f*p.wide*k*p.art->h/p.art->w;
    return LLRect(ll_round(x-a),ll_round(y+b),ll_round(x+a),ll_round(y-b-15.f*k));
}

// Its safety pin goes through a corner and takes the click there.
LLRect Hud::pinBox(S32 i) const
{
    const auto& p=patches[i];
    const F32 k=patchScale(),fold=gather(),x=(p.x*mScale+p.pinX*k)*fold,y=mH-p.y*mDrop-p.pinY*k,r=13.5f*k;
    return LLRect(ll_round(x-r),ll_round(y+r),ll_round(x+r),ll_round(y-r));
}

void Hud::layout()
{
    const S32 w=mW,h=mH;
    const F32 s=mScale=scaleFor(w,h);
    mDrop=llmin(s,h/704.f);
    if(w!=mPathW || h!=mPathH)buildPath();
    mBox={};
    const auto slider=at(sliderAt());
    const F32 sx=slider.x,sy=slider.y,rs=rowScale(),k=pullScale();
    if(rowAlpha(0.f)>=.68f)
    {
        for(S32 i=0;i<=Tools;++i)
        {
            mBox[i]=patchBox(i);
            if(i<Tools)mBox[Pin+i]=pinBox(i);
        }
        const F32 x=40.f*gather()*s,y=h-548.f*mDrop,r=patchScale();
        mBox[Rose]=LLRect(ll_round(x-22.f*r),ll_round(y+26.f*r),ll_round(x+22.f*r),ll_round(y-26.f*r));
    }
    // A pinned tool slides onto the closed teeth as the denim contracts. The
    // launcher remains on the very last place even when nothing is pinned.
    mStuds=0;
    if(mShown>.92f)
    {
        for(S32 i=0;i<Rows;++i)if(mPins[i])mStudTool[mStuds++]=i;
        for(S32 i=0;i<=mStuds;++i)
        {
            const F32 x=387.f*gather()*s,y=rowY(i==mStuds?Tools:mStudTool[i]);
            mBox[i==mStuds?Tools:Stud+i]=LLRect(llmax(0,ll_round(x-20.f*rs)),ll_round(y+25.f*mDrop),
                ll_round(x+25.f*rs),ll_round(y-25.f*mDrop));
        }
    }
    const F32 gripEnd=mShown>.92f?llmax(sx+24.f*s,112.f*rs):mShown<.1f?172.f*rs:sx+27.f*s;
    mBox[Pull]=LLRect(llmax(0,ll_round(sx-26.f*s)),llmin(h,ll_round(sy+15.f*k)),
        llmin(w-4,ll_round(gripEnd)),llmax(0,ll_round(sy-92.f*k)));
    const bool stack=narrow(w);
    if(stack)
    {
        const S32 edge=w-4,step=llclamp((edge-ll_round(404.f*s))/4,22,36);
        for(S32 i=0;i<4;++i)mBox[Compass+i]=centered(edge-3*step-step/2+i*step,h-60,step,32);
        mBox[Place]=LLRect(llmax(ll_round(404.f*s),edge-166),h-3,edge,h-42);
        mLeather=LLRect(mBox[Place].mLeft-4,h+6,w+6,h-79);
    }
    else
    {
        const S32 cy=h-ll_round(46.f*s),right=w-ll_round(10.f*s);
        mLeather=LLRect(llmax(ll_round(410.f*s),w-ll_round(482.f*s)),h-ll_round(8.f*s),right,h-ll_round(84.f*s));
        mBox[Compass]=centered(mLeather.mLeft+ll_round(37.f*s),cy,ll_round(54.f*s),ll_round(54.f*s));
        for(S32 i=0;i<3;++i)
            mBox[Talk+i]=centered(right-ll_round((133.f-49.f*i)*s),cy,ll_round(47.f*s),ll_round(47.f*s));
        mBox[Place]=LLRect(mLeather.mLeft+ll_round(68.f*s),h-ll_round(18.f*s),right-ll_round(160.f*s),h-ll_round(74.f*s));
    }
    mBox[Look]=smallDial()?LLRect(w-78,84,w-10,10):
        LLRect(w-ll_round(252.f*scaleFor(w,h)),llmin(h-headerHeight(w,h)-4,ll_round(172.f*scaleFor(w,h))),w,0);
    mPocket={};
    if(mSettings)
    {
        // The pocket is sewn beside the flap it was opened from, or under the
        // leather when there is no room or Split light asked for it.
        // It has a size of its own, see SignatureSize::Line.
        const F32 p=mSize.sheet,u=llclamp(llmin(p,h/620.f),.9f,1.25f);
        const S32 wide=llmin(ll_round(258.f*u),w-22),tall=llmin(ll_round(247.f*u),h-14),beside=ll_round((400.f*gather()+12.f)*p)+ll_round(18.f*u);
        const bool aside=mAside && beside+wide+12<=w;
        const S32 left=aside?beside:w-12-wide,top=llclamp(h-(aside?ll_round(26.f*u):12+(stack?102:ll_round(105.f*p))),tall+4,h-8);
        mPocket=LLRect(left,top,left+wide,top-tall);
        mBox[Close]=centered(mPocket.mRight-ll_round(22.f*u),top-ll_round(19.f*u),32,32);
        const S32 first=top-ll_round(68.f*u),step=(tall-ll_round(80.f*u))/(Count-Choice);
        for(S32 i=0;i<Count-Choice;++i)
            mBox[Choice+i]=LLRect(left+ll_round(14.f*u),first-i*step,mPocket.mRight-ll_round(14.f*u),first-(i+1)*step);
        mSize.run(left+72.f*u,mPocket.mRight-72.f*u);
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButton[i];if(!b)continue;
        const bool on=!mBox[i].isEmpty() && (!mSettings || i>=Close || (i<Stud && !mBox[i].overlaps(mPocket)));
        if(on && !b->getVisible() && i>=Stud && i<Close)
            b->setToolTip(std::string(names[mStudTool[i-Stud]]));
        if(b->getVisible()!=on)b->setVisible(on);
        if(on && b->getRect()!=mBox[i])b->setShape(mBox[i]);
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mOwner!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
        !AeloHudPack::reduceDockMotion() && gSavedSettings.getBOOL("AeloSeamMotion");
    if(first)
    {
        sleep();mOwner=gAgentID;mLogin=gAgent.getSessionID();AeloVesper::start();
        readPins();
        for(S32 i=0;i<Rows;++i)mTurn[i].snap(mPins[i]?1.f:0.f);
        mZipped=gSavedSettings.getBOOL("AeloSeamZipped");
        mLook=mBladeLook=llclamp(gSavedSettings.getS32("AeloSeamLook"),0,lookCount-1);
        mPrevious=mLook;
        // It comes on closed. An open jacket is unzipped in front of you.
        mShown=mZipped || mMotion?1.f:0.f;mGather.snap(mShown);
        mDial.snap(.6f-F_TWO_PI*(mLook-1)/3.f);
        const auto ahead=LLViewerCamera::getInstance()->getAtAxis();
        mNeedle.snap(std::atan2(ahead.mV[VX],ahead.mV[VY]));
        sound("arrive");
    }
    mW=getRect().getWidth();mH=getRect().getHeight();
    const bool resized=mW!=mPathW || mH!=mPathH;
    if((mHolding || mSampling || mSizing) && (!mFocused || LLModalDialog::activeCount() || resized))letGo();
    if(resized || !mFocused)mRibbon=0.f;
    if(mTalking && (!mFocused || !mButton[Talk]->hasMouseCapture() || LLModalDialog::activeCount()))endVoice();
    mNow=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mLast=mNow;
    const bool hide=!canRead();
    if(mPrivate!=hide){mPrivate=hide;mReadAt=0.;}
    if(mNow>=mReadAt)refresh();
    mArrive=mMotion?llmin(99.f,mArrive+dt):99.f;
    // The sprung fold and tab have different inertia. A hand on the pull
    // overrides the fold spring. Letting go continues from that exact width.
    const F32 target=mZipped || mArrive<.42f?1.f:0.f;
    const F32 before=mGather.value;
    if(mMotion && !mZipped && !mHolding && mArrive>=.42f && mArrive-dt<.42f)playUnzip();
    mKnock+=dt;
    if(mHolding)mGather.snap(mShown);
    else if(!mMotion)mGather.snap(target);
    else mGather.step(target,dt,30.f,8.5f);
    const F32 shown=mShown;
    mShown=unit(mGather.value);
    if(mMotion)
    {
        mSwing.velocity+=(before-mGather.value)*55.f;
        if(mShown==target && unit(before)!=target && mKnock>.4f && std::abs(mGather.velocity)>.1f){sound("snap");mKnock=0.f;}
    }
    // How fast the slider runs, for the sparks it strikes from the teeth.
    const F32 rush=dt>.001f && mMotion?std::abs(shown-mShown)/dt:0.f;
    mRush+=(unit(rush*.8f)-mRush)*(1.f-std::exp(-dt*16.f));
    mFlash+=dt;mBadge+=dt;
    if(mLook!=mBladeLook)
    {
        mPrevious=mBladeLook;mBladeLook=mLook;mBlade=0.f;
        if(mMotion)mWind+=5.f;
    }
    else mBlade+=dt;
    if(!mFocused || !mMotion || mSampling)mBlade=9.f;
    for(auto& age:mPinAge)age+=dt;
    // The pocket's rows arrive one after another inside this time (see drawPocket).
    mSheet=mMotion?llmin(9.f,mSheet+dt):9.f;
    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    mHeading=std::atan2(forward.mV[VX],forward.mV[VY]);
    if(mSampling && !mScrubbing && !mCompare && mNow-mPressedAt>=.24)
    {
        mCompare=true;mSample=0;
        sound("focus");
    }
    const bool pullOut=mSampling && (mScrubbing || mCompare);
    mRibbon=mMotion?unit(mRibbon+dt*(pullOut?5.f:-7.f)):(pullOut?1.f:0.f);
    const F32 goal=F_PI*2.f*(1-shownLook())/3.f+.6f;
    if(mMotion)
    {
        // The iris overshoots its look a little and settles. The needle has
        // weight: it swings to north the short way round.
        const auto rotate=[dt](AeloMotion::Spring& spring,F32 heading,F32 stiffness,F32 damping)
        {
            const F32 diff=heading-spring.value;
            spring.value=heading-std::atan2(std::sin(diff),std::cos(diff));
            spring.step(heading,dt,stiffness,damping);
        };
        rotate(mDial,goal,70.f,11.f);
        rotate(mNeedle,mHeading,94.f,11.f);
        const F32 voice=voiceOn() && gAgentID.notNull()?unit(LLVoiceClient::getInstance()->getCurrentPower(gAgentID)*3.5f):0.f;
        mLevel+=(voice-mLevel)*(1.f-std::exp(-dt*14.f));
    }
    else {mDial.snap(goal);mNeedle.snap(mHeading);mLevel=voiceOn()?.6f:0.f;}
    // Grade the live scene on opposite sides of the moving light. Samples
    // and reduced motion always use just the selected grade.
    mGrade=looks[shownLook()].grade;
    mSize.step(fitOf(mW,mH),mSettings,mSizing,mHot==Size,mNow,dt,mMotion);
    layout();
    if(mBlade<1.15f)AeloVesper::previewSplit(looks[mPrevious].grade,mGrade,threshold(),mBlade/1.15f);
    else AeloVesper::preview(mGrade);
    const S32 hot=mHolding?Pull:mSampling?Look:mSizing?Size:covered || !mFocused?None:
        !mSettings && mBox[Tools].pointInRect(mouse.mX,mouse.mY)?Tools:hit(mouse.mX,mouse.mY);
    if(hot!=mHot && hot>=0 && hot<=Rose && !first)
    {
        sound("focus");
        const F32 way=mouse.mX>=mMouseX?1.f:-1.f;
        if(hot>=Place && hot<=Shot){mBelt.push(.30f*way);mLinks.push(1.3f*way);}
    }
    mHot=hot;
    mMouseX=F32(mouse.mX);mMouseY=F32(mouse.mY);
    mPointing=mFocused && !covered && !mSettings;
    for(S32 i=0;i<Count;++i)
    {
        const auto* b=mButton[i];
        const bool over=i==mHot || (b && b->getVisible() && b->hasFocus());
        mHover[i]+=((over?1.f:0.f)-mHover[i])*(mMotion?1.f-std::exp(-dt*15.f):1.f);
    }
    survey();
    swing(dt);
}

// Everything that swings, springs or is sewn. The being minds itself.
void Hud::swing(F32 dt)
{
    being(dt);
    const bool muted=gSavedSettings.getBOOL("MuteAudio");
    for(S32 i=0;i<=Tools;++i)
    {
        const bool on=mHot==i || (i<Tools && mHot==Pin+i) || (mHot>=Stud && mHot<Close && mStudTool[mHot-Stud]==i);
        const bool held=mButton[i] && mButton[i]->hasMouseCapture();
        if(mMotion)
        {
            mLift[i].step(on?1.f:0.f,dt,240.f,15.f);
            mPushed[i].step(held?1.f:0.f,dt,420.f,24.f);
            mSew[i]=unit(mSew[i]+dt*(on?2.6f:-5.f));
        }
        else {mLift[i].snap(on?1.f:0.f);mPushed[i].snap(held?1.f:0.f);mSew[i]=on?1.f:0.f;}
        if(i==Tools)break;
        const F32 pin=mPins[i]?1.f:0.f;
        if(mMotion)mTurn[i].step(pin,dt,230.f,11.f);
        else mTurn[i].snap(pin);
    }
    const bool shut[]={!voiceOn(),muted};
    const bool want[]={gSavedSettings.getBOOL("AeloSeamMotion"),gSavedSettings.getBOOL("AeloSeamSounds")};
    for(S32 i=0;i<2;++i)
    {
        if(mMotion)mBarred[i].step(shut[i]?1.f:0.f,dt,260.f,17.f);
        else mBarred[i].snap(shut[i]?1.f:0.f);
        // The pins on the settings close when what they stand for is on.
        if(mMotion)mSwitch[i].step(want[i]?1.f:0.f,dt,230.f,12.f);
        else mSwitch[i].snap(want[i]?1.f:0.f);
    }
    if(!mMotion)
    {
        mSwing.snap(0.f);mCharm=mBelt=mLinks=Swing{};mAge=mWind=0.f;
        for(auto& letter:mLetter)letter.snap(0.f);
        return;
    }
    mAge+=dt;if(mAge>3600.f)mAge-=3600.f;
    for(auto& letter:mLetter)letter.step(0.f,dt,190.f,7.f);
    mWind*=std::exp(-.8f*dt);
    mSwing.step(0.f,dt,34.f,3.2f);
    // The claw hangs from the coffin and is always a little late.
    const F32 hang=pullAngle(ringAt().x,mSwing.value);
    mCharm.step(1.25f*hang,dt,true,58.f,2.6f);
    mBelt.step(0.f,dt,true,52.f,3.0f);
    mLinks.step(0.f,dt,true,30.f,1.3f);
}
