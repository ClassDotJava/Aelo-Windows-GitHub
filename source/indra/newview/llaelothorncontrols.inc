// SPDX-License-Identifier: LGPL-2.1-only
Hud::Hud(const LLPanel::Params& p,Launch run,std::function<void()> directory)
: SignaturePanel(p),mRun(std::move(run)),mDirectory(std::move(directory))
{
    setFollowsAll();setFocusRoot(true);
    LLLineEditor::Params say;
    say.name("Thorn nearby chat");say.max_length.bytes(1023);say.commit_on_focus_lost(false);
    say.font(LLFontGL::getFontSansSerif());say.draw_focus_border(false);say.border.border_thickness(0);
    say.text_color(LLUIColor(bone));say.cursor_color(LLUIColor(bone));say.text_tentative_color(LLUIColor(mist));
    say.background_image(LLUI::getUIImage("AurexaTransparent"));
    say.background_image_focused(LLUI::getUIImage("AurexaTransparent"));
    say.background_image_disabled(LLUI::getUIImage("AurexaTransparent"));
    mSay=LLUICtrlFactory::create<LLLineEditor>(say);
    mSay->setLabel(LLStringExplicit("Say something nearby"));
    mSay->setCommitCallback([this](LLUICtrl*,const LLSD&){send();});
    mSay->setVisible(false);addChild(mSay);
    for(S32 i=0;i<Count;++i)
    {
        if(i==Tools)continue; // Orbit owns the real All tools control.
        mButton[i]=headerHitControl(*this,tips[i],[this,i]{activate(i);},false);
        mButton[i]->setVisible(false);
    }
    mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){
        if(LLVoiceClient::getInstance()->voiceEnabled())mTalking=mRun("speak",false);
    });
    mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopTalk();});
}

void Hud::release()
{
    mGrab=-1;
    if(hasMouseCapture())gFocusMgr.setMouseCapture(nullptr);
}
void Hud::stopTalk()
{
    if(mTalking)mRun("speak",true);
    mTalking=false;
}
void Hud::sleep()
{
    release();stopTalk();resetCamera();clearFilm();
    mSheet=mHot=-1;mPage=0;mPrivate=false;
    mUser.setNull();mSession.setNull();mRegion.setNull();
    mLast=mUntil=mRefresh=0.;mOpen=mTime=mPanelAge=mGazeX=mGazeY=0.f;mRipple=-9.f;mRippleKey=-1;
    mHeat.fill(0.f);mChosen={1.f,0.f,0.f};
    // Arriving, everything comes down out of the dark. The eye opens last.
    mArrive=mGlanceX=mGlanceY=mStill=mBeatPhase=mPulse=0.f;
    mBlinked=-9.f;mBlinkAt=2.2f;mGlanceAt=0.f;mBeat=0;mTwice=false;
    mJudged=-9.f;mScrubbing=false;mToolsDown=false;
    mFix=mWide=mScowl=mBlaze=mSeen=mHeld=mWrath=0.f;
    mStruck=mLashed=mLooked=-9.f;mOnEye=mArmed=false;
    mPupil.snap(.36f);mLid.snap(0.f);
    for(auto* spring:{&mLookX,&mLookY,&mTwang,&mBristle,&mDread,&mShutter,&mFlip})spring->snap(0.f);
    mNail[0].snap(LLVoiceClient::getInstance()->voiceEnabled()?0.f:1.f);
    mNail[1].snap(gSavedSettings.getBOOL("MuteAudio")?1.f:0.f);
    mKeys.fill({});mChains=mSign={};
    for(auto& spring:mLift)spring.snap(0.f);
    for(auto& spring:mSink)spring.snap(0.f);
    for(S32 i=0;i<3;++i)mBarb[i].snap(mChosen[i]);
    mEntries.clear();mSay->clear();mSay->setVisible(false);
    for(auto* button:mButton)if(button)button->setVisible(false);
}

void Hud::refresh()
{
    mRefresh=mNow+.6;
    const auto* here=gAgent.getRegion();
    mPlace=AurexaRLV::blocked("showloc")?"Location hidden":here?here->getName():"World";
    LLSD format;format["datetime"]=S32(time_corrected());
    mClock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
        "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
    LLStringUtil::format(mClock,format);
    if(mEntries.empty() && (mSheet==Inventory || mSheet==Outfits))populate();
}

void Hud::populate()
{
    mEntries.clear();
    if(!live() || !gInventory.isInventoryUsable() || AurexaRLV::blocked("showinv") ||
       (mSheet!=Inventory && mSheet!=Outfits))return;
    const bool looks=mSheet==Outfits;
    std::set<LLUUID> seen;
    auto append=[&](const LLUUID& id)
    {
        if(id.isNull() || !seen.insert(id).second)return;
        if(looks)
        {
            if(const auto* item=AeloSidekickCollection::Detail::savedFolder(id))
                mEntries.push_back({id,item->getName()});
        }
        else if(const auto* item=gInventory.getItem(id))
            mEntries.push_back({id,item->getName()});
    };
    for(const auto& id:mPins[looks])append(id);
    if(looks)
    {
        for(const auto& item:AeloSidekickCollection::outfits())append(item.id);
    }
    else
    {
        // The small worn collection is sufficient for a stylist. Never walk
        // the user's entire inventory on the UI thread.
        LLInventoryModel::cat_array_t* folders=nullptr;
        LLInventoryModel::item_array_t* links=nullptr;
        const auto root=LLAppearanceMgr::instance().getCOF();
        if(root.notNull())gInventory.getDirectDescendentsOf(root,folders,links);
        if(links)for(const auto& link:*links)
        {
            if(!link)continue;
            const auto* item=link->getLinkedItem();
            if(!item)item=link.get();
            const auto type=item->getActualType();
            if(type==LLAssetType::AT_CLOTHING || type==LLAssetType::AT_OBJECT)append(item->getUUID());
        }
    }
    mPage=llmin(mPage,llmax(0,S32(mEntries.size())-1)/3);
}

void Hud::choose(S32 index,bool pin)
{
    if(!live() || AurexaRLV::blocked("showinv") || index<0 || index>=S32(mEntries.size()) ||
       (mSheet!=Inventory && mSheet!=Outfits))return;
    const auto entry=mEntries[index];
    const bool looks=mSheet==Outfits;
    auto& pins=mPins[looks];
    const auto at=std::find(pins.begin(),pins.end(),entry.id);
    if(pin && at!=pins.end())
    {
        pins.erase(at);save();sound("off");return;
    }
    const bool missing=looks ? !AeloSidekickCollection::Detail::savedFolder(entry.id) : !gInventory.getItem(entry.id);
    if(missing)
    {
        hint("This item is no longer available");populate();return;
    }
    if(pin)
    {
        if(pins.size()>=3)pins.erase(pins.begin());
        pins.push_back(entry.id);save();sound("snap");
        hint("Pinned for the next take");
        return;
    }
    if(looks)
    {
        if(entry.id==LLAppearanceMgr::instance().getBaseOutfitUUID()){hint("Already wearing this outfit");return;}
        if(!AeloSidekickCollection::wear(entry)){hint("Cannot wear this outfit here");return;}
    }
    else LLFloaterReg::showInstance("aelo_inventory_flow",LLSD().with("select",entry.id));
    show(-1);
}

void Hud::send()
{
    if(!live() || mClean || mSheet!=Chat || !mSay->getVisible())return;
    std::string line=mSay->getText();LLStringUtil::trim(line);
    if(line.empty()){mSay->setFocus(true);return;}
    mSay->clear();
    AeloNearbyRibbon::say(line);
    sound("send");
}

void Hud::show(S32 page)
{
    release();stopTalk();
    if(mSay->hasFocus())mSay->setFocus(false);
    mSheet=page;mPage=0;mPanelAge=0.f;mEntries.clear();
    if(page==Inventory || page==Outfits)populate();
    if(page==Light || page==Lens)
    {
        seek(F32(mShot),true);
        if(page==Lens && mComposed)hint("Drag the scene to frame this shot");
    }
    if(!mClean)sound(page<0?"close":"open");
    layout();
}

void Hud::launch(S32 id)
{
    if(mSheet>=0)show(-1);
    if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv")){hint("Inventory unavailable");return;}
    switch(id)
    {
        case Inventory:case Outfits:
            if(!mRun(id==Inventory?"inventory":"appearance",false))hint("Window unavailable");
            break;
        case Chat:if(!mRun("chat",false))LLFloaterReg::showInstance("im_container");break;
        case Nearby:LLFloaterReg::showInstance("aurexa_nearby");break;
        case People:LLFloaterReg::showInstance("aelo_people");break;
        case Lens:if(!mRun("snapshot",false))hint("Photo Studio unavailable");break;
        case Light:if(!mRun("aurexa_environment",false))hint("Lighting unavailable");break;
        case Themes:LLFloaterReg::showInstance("aurexa_theme");break;
        case Prefs:LLFloaterReg::showInstance("aelo_settings");break;
        case Tools:mDirectory();break;
        case Region:
            if(AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv") || !mRun("places",false))
                hint("Places unavailable");
            break;
        default:return;
    }
}

// A touch on the eye. It flinches and blazes, and its temper rises.
void Hud::provoke()
{
    if(!mMotion)return;
    mWrath=llmin(3.f,mWrath+1.f);
    mStruck=mTime;
    mArmed=mWrath>=1.6f;
    mTwang.velocity=llmin(48.f,mTwang.velocity+16.f+7.f*mWrath);
    mChains.push((roll(++mBeat)<.5f?-1.f:1.f)*(1.6f+.8f*mWrath));mSign.push(.3f*mWrath);
}

void Hud::activate(S32 id)
{
    if(!live() || (mClean && id!=Leave))return;
    // A press strikes the crown and it rings. Play strikes hardest.
    if(id==Play)provoke();
    else if(mMotion && id<=Tools)
    {
        mRipple=mTime;mRippleKey=id;
        mTwang.velocity=llmin(48.f,mTwang.velocity+5.f);
        mChains.push(id<=Chat?-.5f:.5f);
        if(id==Lens)mShutter.velocity=15.f;
    }
    if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv"))
    {
        hint("Inventory unavailable");
        return;
    }
    if(id<=Lens || id==Brand){show(mSheet==id?-1:id);return;}
    if(id>=Wide && id<=Detail){seek(F32(id-Wide),false);return;}
    if(id>=Row && id<Prev){choose(3*mPage+(id-Row)%3,id>=Pin);return;}
    switch(id)
    {
        case Talk:if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;
        case Audio:
        {
            const bool mute=!gSavedSettings.getBOOL("MuteAudio");
            if(mute)sound("off");
            gSavedSettings.setBOOL("MuteAudio",mute);
            if(!mute)sound("on");
            hint(mute?"Sound muted":"Sound on");
            break;
        }
        case Leave:leave();break;
        case Clean:mClean=true;show(-1);sound("close");break;
        case Preview:case Play:play();break;
        case Duration:
            if(mPlaying)leave();
            if(mMotion)mFlip.snap(-F_PI);
            mSeconds=mSeconds==9?3:mSeconds+3;save();sound("select",mSeconds/3-1);break;
        case Back:case Close:show(-1);break;
        case Full:launch(mSheet);break;
        case Prev:case Next:
            mPage=llclamp(mPage+(id==Next?1:-1),0,llmax(0,S32(mEntries.size())-1)/3);
            sound("select",mPage%8);layout();break;
        case Send:send();break;
        case Size:break;
        case Motion:case Sounds:
        {
            const char* name=id==Motion?"AeloThornMotion":"AeloThornSounds";
            const bool on=!gSavedSettings.getBOOL(name);
            if(!on)sound("off");
            gSavedSettings.setBOOL(name,on);
            if(on)sound("on");
            break;
        }
        case Reset:
            mShots[mShot]=defaults[mShot];seek(F32(mShot),true);
            save();sound("reset");break;
        case Restore:
            std::copy_n(defaults,3,mShots.begin());mSeconds=6;
            resetCamera();save();hint("Original shots restored");sound("reset");break;
        default:launch(id);break;
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mUser!=gAgentID || mSession!=gAgent.getSessionID();
    if(first)
    {
        sleep();mUser=gAgentID;mSession=gAgent.getSessionID();read();
        if(live())sound("arrive");
    }
    mNow=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mLast=mNow;
    const bool focus=gFocusMgr.getAppHasFocus();
    if(!focus || getRect().getWidth()!=mW || getRect().getHeight()!=mH ||
       LLModalDialog::activeCount() || gFocusMgr.getTopCtrl()){release();stopTalk();}
    if(mTalking && !mButton[Talk]->hasMouseCapture())stopTalk();
    mW=getRect().getWidth();mH=getRect().getHeight();
    const auto* region=gAgent.getRegion();
    const bool hidden=AurexaRLV::blocked("showloc") || AurexaRLV::blocked("shownames") || AurexaRLV::blocked("showinv");
    if(!live() || !region || region->getRegionID()!=mRegion || mPrivate!=hidden)
    {
        clearFilm();mRefresh=0.;mPrivate=hidden;
        mRegion=region?region->getRegionID():LLUUID::null;
        if(mComposed)resetCamera();
    }
    if(!focus && mComposed)resetCamera();
    if((mSheet==Inventory || mSheet==Outfits) && AurexaRLV::blocked("showinv"))mEntries.clear();
    mMotion=focus && AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
        !AeloHudPack::reduceDockMotion() && gSavedSettings.getBOOL("AeloThornMotion");
    mTime+=mMotion?dt:0.f;mPanelAge+=mMotion?dt:1.f;mArrive=mMotion?mArrive+dt:99.f;
    if(mNow>=mRefresh)refresh();
    advance();
    if(!mPrivate && focus && !mComposed && !mClean && mSheet<0 && mNow>=mNextSample)sampler=getHandle();
    // Touched, the eye answers first. Hide only on explicit request.
    mOpen=mMotion?llclamp(mOpen+(mClean?-1.f:1.f)*dt*2.6f,0.f,1.f):mClean?0.f:1.f;
    mSize.step(fitOf(mW,mH),mSheet>=0,mGrab==Size,mHot==Size,mNow,dt,mMotion);
    layout();
    auto approach=[&](F32& value,F32 goal,F32 rate){value+=(goal-value)*(mMotion?1.f-std::exp(-dt*rate):1.f);};
    auto spring=[&](AeloMotion::Spring& s,F32 goal,F32 stiffness,F32 damping)
    {
        if(mMotion)s.step(goal,dt,stiffness,damping);
        else s.snap(goal);
    };
    const auto previous=mHot;
    mHot=mGrab==Size || mGrab==Adjust?mGrab:covered || !focus?-1:hit(mouse.mX,mouse.mY);
    if(previous!=mHot && mHot>=0 && mHot<=Detail && mGrab<0 && !first)sound("focus");
    const S32 hoverCut=mHot>=Wide && mHot<=Detail?mHot-Wide:-1;
    const bool pulling=mGrab==Play || mGrab==Wire;
    for(S32 i=0;i<Count;++i)
    {
        const bool hot=(!pulling && mHot==i) || mSheet==i || mGrab==i ||
            (mButton[i] && mButton[i]->getVisible() && mButton[i]->hasFocus());
        approach(mHeat[i],hot?1.f:0.f,19.f);
        if(i<=Tools)
        {
            // A key rises with a little overshoot, sinks fast under a press
            // and springs back up past its rest.
            const bool down=i==Tools?mToolsDown:mButton[i]->hasMouseCapture();
            spring(mLift[i],hot?1.f:0.f,220.f,24.f);
            spring(mSink[i],down?1.f:0.f,1100.f,30.f);
        }
    }
    for(S32 i=0;i<3;++i)
    {
        spring(mBarb[i],i==mShot?1.f:0.f,150.f,13.f);
        mChosen[i]=llclamp(mBarb[i].value,0.f,1.f);
    }
    // What is silent has a bone thorn driven through it.
    spring(mNail[0],LLVoiceClient::getInstance()->voiceEnabled()?0.f:1.f,420.f,19.f);
    spring(mNail[1],gSavedSettings.getBOOL("MuteAudio")?1.f:0.f,420.f,19.f);
    spring(mShutter,0.f,170.f,9.f);spring(mFlip,0.f,64.f,9.f);
    approach(mToggle[0],gSavedSettings.getBOOL("AeloThornMotion")?1.f:0.f,11.f);
    approach(mToggle[1],gSavedSettings.getBOOL("AeloThornSounds")?1.f:0.f,11.f);
    // Everything on a chain has a weight of its own.
    if(mMotion && previous!=mHot)
    {
        if(mHot==Tools)for(S32 i=0;i<3;++i)mKeys[i].push((i%2?-1.f:1.f)*(1.2f+.5f*i));
        if(mHot==Region)mSign.push(mouse.mX<mW/2?.34f:-.34f);
    }
    for(S32 i=0;i<3;++i)mKeys[i].step(.035f*drift(.9f*mTime,F32(2*i)),dt,mMotion,52.f+9.f*i,1.5f);
    mChains.step(.02f*drift(.7f*mTime,3.f),dt,mMotion,30.f,1.3f);
    mSign.step(.004f*drift(.6f*mTime,5.f),dt,mMotion,38.f,1.9f);
    mSway=mMotion?drift(.55f*mTime,1.f):0.f;
    if(mMotion)mQuill+=1.5f*dt*unit(mLift[Chat].value);
    if(!mMotion)
    {
        mJudged=mStruck=mLashed=mLooked=mBlinked=mRipple=-9.f;
        mWrath=mPulse=0.f;mArmed=false;mRippleKey=-1;
    }
    const bool watching=mMotion && !covered && !mClean;
    const bool tool=mHot>=Inventory && mHot<=Tools;
    if(!watching || mouse.mX!=mMouseX || mouse.mY!=mMouseY)mStill=0.f;
    else mStill+=dt;
    mMouseX=mouse.mX;mMouseY=mouse.mY;
    const F32 since=mTime-mStruck,s=scale();
    const F32 px=F32(mouse.mX-mW/2)/s,py=F32(mEye-mouse.mY)/s;
    const bool onEye=watching && !pulling && mHot==Play && px*px/8100.f+py*py/1600.f<1.f;
    if(mOnEye && !onEye && !pulling && since>3.f)mLooked=mTime+.3f;
    mHeld=onEye?mHeld+dt:0.f;mOnEye=onEye;
    mFix=watching && !tool && !onEye && !pulling?ease((mStill-1.f)/.9f):0.f;
    if(since>5.f)mWrath=llmax(0.f,mWrath-dt/3.f);
    const bool angry=mWrath>=1.6f && since<5.5f;
    const bool locked=onEye || mFix>.5f || since<3.f;
    if(locked || since<3.5f)mBlinkAt=llmax(mBlinkAt,mTime+.7f);
    if(mMotion && !pulling && mTime>=mBlinkAt)
    {
        mBlinked=mTime;mTwice=!mTwice && roll(++mBeat)<.25f;
        mBlinkAt=mTime+(mTwice?.29f:2.35f+3.2f*roll(++mBeat));
    }
    if(mMotion)
    {
        mBeatPhase=std::fmod(mBeatPhase+dt*(1.f+1.2f*mDread.value+mWrath/6.f),1.15f);
        const F32 a=mBeatPhase/.07f,b=(mBeatPhase-.26f)/.08f;
        mPulse=llmax(std::exp(-a*a),.6f*std::exp(-b*b));
    }
    // A click steals a glance. While playing, follow each cut unless the
    // pointer holds the eye's attention. Sample at saccade intervals.
    if(mMotion && (mTime>=mGlanceAt || pulling))
    {
        F32 dx=px,dy=py;
        S32 target=-1;
        if(!locked && mTime-mRipple<1.4f && mRipple>mJudged)target=mRippleKey;
        else if(!locked && (mTime-mJudged<1.5f || mPlaying || hoverCut>=0))target=Wide+(hoverCut>=0?hoverCut:mShot);
        if(mGrab==Wire)target=Wide+mShot;
        if(mGrab==Play){dx=(mSlide-1.f)*390.f;dy=-230.f;}
        else if(target>=0 && !mBox[target].isEmpty())
        {
            dx=(mBox[target].getCenterX()-mW/2)/s;dy=(mEye-mBox[target].getCenterY())/s;
        }
        else if(!watching){dx=300.f*std::sin(.5f*mTime);dy=-200.f+120.f*std::cos(.37f*mTime);}
        mGlanceX=9.5f*dx/std::sqrt(dx*dx+40000.f)+(mFix>.5f?1.1f*(roll(++mBeat)-.5f):0.f);
        mGlanceY=6.5f*dy/std::sqrt(dy*dy+28900.f);
        mGlanceAt=mTime+(locked?.04f:.08f+.15f*roll(++mBeat));
    }
    spring(mLookX,mMotion?mGlanceX:0.f,1100.f,50.f);
    spring(mLookY,mMotion?mGlanceY:0.f,1100.f,50.f);
    mGazeX=mLookX.value;mGazeY=mLookY.value;
    const F32 drink=llclamp(.06f+(mHeld-.55f)*.42f,.06f,1.05f);
    const bool active=tool || mPlaying || pulling;
    spring(mPupil,since<.9f?1.25f:angry?.06f:onEye?drink:active?.8f:.36f-.26f*mFix+.06f*mPulse,150.f,15.f);
    spring(mLid,mClean || mArrive<1.15f?0.f:onEye?1.08f:since<1.2f?1.1f:angry?.62f:active?1.f:.9f-.2f*mFix,240.f,22.f);
    mWide=llclamp(mLid.value,0.f,1.1f);
    approach(mScowl,angry && since>.9f?1.f:.5f*mFix,8.f);
    approach(mBlaze,since<.14f?0.f:since<1.7f?1.f:angry?.7f:onEye?.4f:0.f,8.f);
    spring(mDread,onEye?.9f:llmax(.45f*mFix,since<4.f?.3f+.18f*mWrath:0.f),26.f,9.f);
    approach(mSeen,watching?llmax(mFix,.7f*mDread.value,since<4.f?.85f:0.f):0.f,7.f);
    spring(mBristle,llmax(onEye?.7f:0.f,mWrath/3.f,since<1.f?1.f:0.f,.3f*mFix),130.f,10.f);
    if(mArmed && since>5.5f)mArmed=false;
    if(mArmed && watching && since>.18f && px*px+py*py>22500.f && mouse.mY>dockHeight(mW,mH)+12)
    {
        mArmed=false;mLashed=mTime;
    }
    spring(mTwang,0.f,520.f,5.5f);
}

#include "llaelothornlayout.inc"
