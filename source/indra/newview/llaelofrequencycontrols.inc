// SPDX-License-Identifier: LGPL-2.1-only
void Hud::layout()
{
    mBox.fill(LLRect());mSheet=mTuner=mPlate=mTill=LLRect();
    const S32 w=mW,h=mH;
    if(w<296 || h<250)
    {
        mWheel=mRack=mStrip=mScope=LLRect();
        for(auto* button:mButton)if(button)button->setVisible(false);
        return;
    }
    static LLCachedControl<S32> topScale(gSavedSettings,"AeloHaloHeaderScale",100);
    static LLCachedControl<S32> wheelScale(gSavedSettings,"AeloLeftRailScale",100);
    static LLCachedControl<S32> rackScale(gSavedSettings,"AeloActionBarScale",100);
    const bool stack=w<660;
    const S32 offset=stack?(h<290?32:46):0;
    const S32 pad=llclamp(w/44,8,30);
    const S32 side=llclamp(w/6,118,178);
    const S32 high=h-offset,hh=headerHeight(w,h)-offset;
    // Name left, balance and keys right, and the player between them.
    const S32 rowHeight=stack?llmin(38,offset-2):42,edge=stack?4:llmin(pad,16);
    const S32 y=stack?h-offset/2:h-10-rowHeight/2;
    mPlate=LLRect(edge,y+rowHeight/2,edge+side,y-rowHeight/2);
    mBox[Brand]=mPlate;
    const S32 key=llmin(32,rowHeight-8),sideEnd=w-edge-key/2-12;
    mBox[AllTools]=centered(sideEnd,y,key,key);
    mBox[Alerts]=centered(sideEnd-key-5,y,key,key);
    const S32 money=llmin(90,sideEnd-58-(stack?mPlate.mRight+14:w/2+150));
    if(money>=58)mBox[Wallet]=centered(sideEnd-key*3/2-9-money/2,y,money,key);
    mTill=LLRect((money>=58?mBox[Wallet].mLeft-10:mBox[Alerts].mLeft-12),y+rowHeight/2,w-edge,y-rowHeight/2);
    const S32 room=stack?w-2*edge:2*llmin(w/2-mPlate.mRight,mTill.mLeft-w/2)-20;
    const S32 span=llmin(room,llclamp((w*25/100)*llclamp(topScale(),65,130)/100,stack?260:290,480));
    const S32 tall=llmin(78,hh-(hh>90?18:10)),top=high-(hh>90?10:3);
    mTuner=LLRect(w/2-span/2,top,w/2+span/2,top-tall);
    const S32 knob=llclamp(tall-26,32,50),ky=mTuner.getCenterY(),end=(tall-knob)/2+(tall>66?1:0);
    mBox[PlayTrack]=centered(mTuner.mLeft+end+knob/2,ky,knob,knob);
    mBox[Source]=centered(mTuner.mRight-end-knob/2,ky,knob,knob);
    mScope=LLRect(mTuner.mLeft+2*end+knob+10,top-7,mTuner.mRight-2*end-knob-10,top-tall+7);
    mBox[Region]=LLRect(mScope.mLeft,mScope.mTop,mScope.mRight,mScope.mTop-(tall>66?21:16));
    mBox[Sync]=LLRect(mScope.mRight-llmin(78,mScope.getWidth()/2),mScope.mBottom+(tall>66?18:15),mScope.mRight,mScope.mBottom);

    const S32 base=llmin(llclamp(w/4,176,284),llmax(130,h*41/100));
    const S32 available=h-headerHeight(w,h)-4-pad;
    const S32 limit=llmin((w-2*pad-9)/2,llmax(108,available-8));
    const S32 diameter=llmin(limit,llmax(132,base*llclamp(wheelScale(),65,130)/100));
    const S32 rackWidth=llmin(limit,llmax(143,base*94*llclamp(rackScale(),65,130)/10000));
    const S32 rackHeight=mExpanded?llmin(available,llclamp(rackWidth*89/100,132,llmax(132,h/2))):40;
    mWheel=LLRect(pad,pad+diameter,pad+diameter,pad);
    mRack=LLRect(w-pad-rackWidth,pad+rackHeight,w-pad,pad);
    const S32 cx=mWheel.getCenterX(),cy=mWheel.getCenterY(),chip=llmax(23,diameter*16/100);
    for(S32 i=0;i<8;++i)
    {
        const F32 theta=F32(i)*.7853981634f;
        mBox[i]=centered(cx+ll_round(.381f*diameter*std::sin(theta)),cy+ll_round(.381f*diameter*std::cos(theta)),chip,chip);
    }
    mBox[Spindle]=centered(cx,cy,diameter/3,diameter/3);
    // What the chosen tool is, when there is room beside the platter.
    if(w/2-mWheel.mRight-14>=161+150)
        mBox[Card]=LLRect(mWheel.mRight+9,cy+44,mWheel.mRight+9+llmin(184,w/2-mWheel.mRight-9-161),cy-44);
    const S32 head=mRack.mTop-17;
    mBox[Collapse]=centered(mRack.mRight-26,head,28,28);
    mBox[Talk]=centered(mRack.mRight-55,head,28,28);
    if(mExpanded)
    {
        // One button turns the page on a narrow rack.
        if(rackWidth>=183)mBox[MixTab]=LLRect(mRack.mLeft+12,head+14,mRack.mLeft+12+llmin(58,(rackWidth-88)/2),head-14);
        mBox[PadTab]=rackWidth>=183?LLRect(mBox[MixTab].mRight,head+14,2*mBox[MixTab].mRight-mBox[MixTab].mLeft,head-14):
            LLRect(mRack.mLeft+6,head+15,llmin(mRack.mLeft+68,mBox[Talk].mLeft-2),head-15);
    }
    if(mExpanded && mBank)
    {
        // Two rows of a honeycomb, the lower one half a cell along.
        const LLRect body(mRack.mLeft,mRack.mTop-42,mRack.mRight,mRack.mBottom);
        const F32 step=body.getWidth()/4.5f,tall=llmin(1.38f*step,body.getHeight()/1.80f);
        for(S32 i=0;i<8;++i)
        {
            const F32 px=body.mLeft+step*(.5f+i%4+(i/4?.5f:0.f)),py=body.mTop-(i/4?1.25f:.45f)*tall;
            mBox[Pad+i]=centered(ll_round(px),ll_round(py),ll_round(step)-5,ll_round(.78f*tall));
        }
    }
    else if(mExpanded)
    {
        for(S32 i=0;i<4;++i)
        {
            const S32 left=mRack.mLeft+6+i*(rackWidth-12)/4,right=mRack.mLeft+6+(i+1)*(rackWidth-12)/4;
            mBox[Channel+i]=LLRect(left,pad+42,right,pad+5);
            mBox[Fader+i]=LLRect(left,mRack.mTop-38,right,pad+42);
        }
    }
    const S32 margin=llmax(mBox[Card].isEmpty()?diameter:mBox[Card].mRight-pad,rackWidth)+pad+12;
    const bool above=w-2*margin<242;
    const S32 wide=llmin(370,above?w-2*pad:w-2*margin);
    mNarrow=wide<305;
    const S32 deck=mNarrow?62:92;
    const S32 bottom=above?llmax(mWheel.mTop,mRack.mTop)+4:pad;
    mStrip=LLRect(w/2-wide/2,bottom+deck,w/2+wide/2,bottom);
    if(mStrip.mTop+6<=h-headerHeight(w,h))
    {
        const S32 cap=mNarrow?40:84;
        mBox[Cues]=centered(w/2,bottom+(mNarrow?10:13),llmin(144,wide-2*(mNarrow?40:84)),20);
        mBox[Day]=LLRect(mStrip.mLeft+6,bottom+deck*45/100,mStrip.mLeft+cap+6,bottom+5);
        mBox[Night]=LLRect(mStrip.mRight-cap-6,bottom+deck*45/100,mStrip.mRight-6,bottom+5);
        mBox[Mix]=LLRect(mBox[Day].mRight-(mNarrow?10:26),bottom+deck,mBox[Night].mLeft+(mNarrow?10:26),bottom+(mNarrow?20:26));
    }
    else mStrip=LLRect(); // compact screens can mix in the settings panel
    if(mOpen)
    {
        const S32 panelWidth=llmin(w-20,342),pitch=llmin(36,(h-64)/9);
        mSheet=centered(w/2,h/2,panelWidth,52+9*pitch);
        mBox[Close]=centered(mSheet.mRight-22,mSheet.mTop-21,32,32);
        for(S32 i=0;i<9;++i)
        {
            const S32 line=mSheet.mTop-43-i*pitch;
            mBox[i?CaptureA+i-1:Mix]=LLRect(mSheet.mLeft+10,line,mSheet.mRight-10,line-pitch+1);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* button=mButton[i];if(!button)continue;
        const bool seen=!mBox[i].isEmpty() && (!mOpen || i>=Close || i==Mix);
        if(seen!=button->getVisible())button->setVisible(seen);
        if(seen && button->getRect()!=mBox[i])button->setShape(mBox[i]);
    }
}
void Hud::refresh()
{
    const auto* here=gAgent.getRegion();
    mRegion=AurexaRLV::blocked("showloc")?"Location hidden":here?here->getName():"World";
    mMoney=!gStatusBar || gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?"L$ ••••":
        AeloWallet::shown("L$ "+AeloPayNote::grouped(gStatusBar->getBalance()));
    LLSD format;format["datetime"]=S32(time_corrected());
    mClock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
        "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
    LLStringUtil::format(mClock,format);
    const S32 messages=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
    if(messages>mUnread && mRefresh>0. && !gAgent.isDoNotDisturb())mMessageAt=mNow;
    mUnread=messages;
    const auto* id=LLAvatarIconIDCache::getInstance()->get(gAgentID);
    if(id && *id!=mPicture)
    {
        mPicture=*id;
        mImage=id->notNull()?LLViewerTextureManager::getFetchedTexture(*id,FTT_DEFAULT,true,LLGLTexture::BOOST_UI):nullptr;
    }
    if(mImage)mImage->addTextureStats(8192.f);
    // Music is already on here: the deck plays along with it.
    mStream=LLViewerMedia::getInstance()->isParcelAudioPlaying();
    if(mStream && !mHere && !Beat::playing())
    {
        mHere=true;gSavedSettings.setBOOL("AeloFrequencyHere",true);
    }
    mRefresh=mNow+.45;
}
// Moves what the music moves. Everything here is for the eye only.
void Hud::live(F32 dt,bool fresh)
{
    const auto toward=[this,dt](F32& v,F32 to,F32 rate){v+=(to-v)*(mMotion?1.f-std::exp(-dt*rate):1.f);};
    if(fresh && mMotion)mBoot=0.f;
    mBoot=mMotion?llmin(1.f,mBoot+dt/1.5f):1.f;
    mSpinning=running() || Beat::active;
    // A motor has weight: the platter winds up and runs down.
    toward(mTurn,mSpinning?1.55f:.12f,mSpinning?2.2f:1.1f);
    if(mMotion)
    {
        mTime+=dt;
        mSpin=std::fmod(mSpin-dt*mTurn,F_TWO_PI);
        mArm=std::fmod(mArm-dt*mTurn*1.22f,F_TWO_PI);
    }
    if(mSpinning && mLift<.05f)mGroove=std::fmod(mGroove+dt,sideLength);
    toward(mLift,mSpinning?0.f:1.f,5.f);
    if(!mSpinning && mLift>.95f)mGroove=0.f;
    toward(mPage,mBank?1.f:0.f,14.f);
    // The card lets go of one tool before it shows the next.
    const S32 wanted=mHot>=0 && mHot<8?mHot:mChosen;
    if(mCover!=wanted)
    {
        mOut=mMotion?mOut-dt*11.f:0.f;
        if(mOut<=0.f){mOut=0.f;mCover=wanted;}
    }
    else mOut=mMotion?llmin(1.f,mOut+dt*6.f):1.f;
    if(Beat::active && mLight>.6f && mBeatLow)mStep=(mStep+1)%8;
    mBeatLow=mLight<.35f;
    for(auto& f:mFlash)toward(f,0.f,7.f);
    for(S32 i=0;i<4;++i)
    {
        // Faders run up to where they belong when the console wakes.
        const F32 wake=mBoot>=1.f?1.f:ease((mBoot-.25f-.1f*i)/.45f);
        mShown[i]=mLevel[i]*wake;
        const F32 now=(mMuted[i]?0.f:mShown[i])*(i==1 && Beat::active?.5f+.5f*Beat::level:1.f);
        mPeak[i]=now>=mPeak[i]?now:llmax(now,mPeak[i]-dt*.32f);
    }
}
// Auto mix: a slow, even fade from one sky to the other and back.
void Hud::autoMix()
{
    if(!mAuto || mTween || mGrab==Mix || mNow<mNextMix)return;
    const F32 since=mNextMix>0.?llclamp(F32(mNow-mNextMix)+1.f,0.f,3.f):0.f;
    mNextMix=mNow+1.;
    F32 at=Scene::value()+mWay*since/(60.f*mAuto);
    if(at>=1.f){at=1.f;mWay=-1.f;}
    else if(at<=0.f){at=0.f;mWay=1.f;}
    applyScene(at);
}
void Hud::readPads()
{
    std::stringstream list(gSavedSettings.getString("AeloFrequencyPads"));
    std::string id;
    for(S32 i=0;i<8;++i)
    {
        mPads[i]=i;
        if(std::getline(list,id,','))
            for(S32 k=0;k<padChoices;++k)if(id==padTools[k].id)mPads[i]=k;
        mButton[Pad+i]->setToolTip(llformat("Pad %d · ",i+1)+padTools[mPads[i]].name+" · Right-click for the next tool");
    }
}
void Hud::nextTool(S32 pad)
{
    mPads[pad]=(mPads[pad]+1)%padChoices;
    std::string list;
    for(const S32 k:mPads)list+=(list.empty()?"":",")+std::string(padTools[k].id);
    gSavedSettings.setString("AeloFrequencyPads",list);
    readPads();mFlash[pad]=.6f;
    hint(llformat("Pad %d: ",pad+1)+padTools[mPads[pad]].name);
    sound("select",pad%6);
}
void Hud::press(S32 pad)
{
    mFlash[pad]=1.f;
    sound("select",pad%6);
    if(!mRun(padTools[mPads[pad]].id,false))hint(std::string(padTools[mPads[pad]].name)+" is unavailable");
}
bool Hud::startMusic()
{
    if(!mHere)return Beat::play();
    auto* media=LLViewerMedia::getInstance();
    if(!gAudiop || !media->hasParcelAudio())return false;
    gSavedSettings.setBOOL("AurexaMusicStopped",false);
    if(gAudiop->isInternetStreamPlaying()==LLAudioEngine::AUDIO_PAUSED)gAudiop->pauseInternetStream(false);
    else LLViewerAudio::getInstance()->startInternetStreamWithAutoFade(media->getParcelAudioURL());
    return true;
}
void Hud::stopMusic()
{
    Beat::stop();
    if(!mHere)return;
    gSavedSettings.setBOOL("AurexaMusicStopped",true);
    LLViewerAudio::getInstance()->stopInternetStreamWithAutoFade();
}
void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    if(fresh || mAccount!=gAgentID || mSession!=gAgent.getSessionID())
    {
        sleep();mAccount=gAgentID;mSession=gAgent.getSessionID();
        if(mAccount.notNull())mLoader->setValue(mAccount);
        readPads();
    }
    mExpanded=gSavedSettings.getBOOL("AeloFrequencyMixer");
    mSync=gSavedSettings.getBOOL("AeloFrequencyBeatSync");
    mBank=gSavedSettings.getBOOL("AeloFrequencyPadBank");
    mHere=gSavedSettings.getBOOL("AeloFrequencyHere");
    mNow=LLFrameTimer::getElapsedSeconds();
    mFocused=gFocusMgr.getAppHasFocus();
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    if(!mFocused || w!=mW || h!=mH || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())
    {
        release();stopTalk();
    }
    if(mTalking && !mButton[Talk]->hasMouseCapture())stopTalk();
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mLast=mNow;mMouse=mouse;mW=w;mH=h;
    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    mHeading=RPTopBarPolicy::easedHeading(mHeading,std::atan2(forward.mV[0],forward.mV[1])/DEG_TO_RAD,
                                          fresh || AeloAppearance::tokens.reduceMotion?1.f:1.f-std::exp(-dt*14.f));
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
        !AeloHudPack::reduceDockMotion() && gSavedSettings.getBOOL("AeloFrequencyMotion");
    if(mNow>=mRefresh)refresh();
    const bool hadPreview=Scene::active();
    Scene::update();
    if(hadPreview && !Scene::active())
    {
        mTween=false;
        if(mGrab==Mix)release();
    }
    if(mTween)
    {
        const F32 a=mMotion?llclamp(F32((mNow-mTransition)/.85),0.f,1.f):1.f;
        const F32 t=a*a*(3.f-2.f*a);
        applyScene(mFrom+(mTo-mFrom)*t,mEntering?1.f-t:0.f);
        if(a>=1.f)mTween=false;
    }
    autoMix();
    Beat::update();
    mLight=(mMotion && mSync && mFocused && Beat::active)?llclamp(Beat::pulse,0.f,1.f):0.f;
    AeloNativePremium::SignatureFinish::frequencyLevel=mLight;
    const F32 arc=std::remainder(F32(mChosen)*.7853981634f-mOrbit,6.2831853f);
    mOrbit=std::remainder(mOrbit+arc*(mMotion?1.f-std::exp(-dt*16.f):1.f),6.2831853f);
    if(mOpen)mPanelAge+=mMotion?dt:1.f;
    for(S32 i=0;i<3;i++)
    {
        mLevel[i]=llclamp(gSavedSettings.getF32(volumes[i]),0.f,1.f);
        mMuted[i]=gSavedSettings.getBOOL(mutes[i]);
    }
    mLevel[3]=llclamp(.5f+.5f*std::log2(llmax(.5f,gSavedSettings.getF32("RenderExposure"))),0.f,1.f);
    live(dt,fresh);
    if(mPlace.step(mNow,dt) && !mOpen)sound("arrive");
    layout();
    const auto oldHot=mHot;
    mHot=covered || !mFocused?-1:hit(mouse.mX,mouse.mY);
    if(oldHot!=mHot && mHot>=0 && mHot<8 && mGrab<0 && !fresh)sound("focus");
    for(S32 i=0;i<Count;++i)
    {
        const F32 target=(mHot==i || mGrab==i || (mButton[i] && mButton[i]->getVisible() && mButton[i]->hasFocus()))?1.f:0.f;
        mHeat[i]+=(target-mHeat[i])*(mMotion?1.f-std::exp(-dt*18.f):1.f);
    }
}
void Hud::activate(S32 id)
{
    if(id==Spindle || id==Card)id=mChosen;
    if(id>=0 && id<8)choose(id);
    if(id==Close || id==Brand || id==Cues){showPanel(!mOpen);return;}
    if(id==PlayTrack)
    {
        const bool on=running();
        mRefresh=0.;
        if(on){stopMusic();sound("off");}
        else if(!startMusic())hint(mHere?"There is no music on this land":"Velvet Rain could not start. Check your audio output.");
        else if(gSavedSettings.getBOOL("MuteMusic") || mLevel[1]==0.f)hint("Music volume is muted");
        else sound("needle");
        return;
    }
    if(id==Source)
    {
        // Carry on playing, from the other place.
        const bool on=running();
        mRefresh=0.;
        if(on && !mHere)Beat::stop();
        mHere=!mHere;gSavedSettings.setBOOL("AeloFrequencyHere",mHere);
        if(on && !startMusic())hint("There is no music on this land");
        else hint(mHere?"Playing from this land":"Playing Velvet Rain");
        sound("snap");return;
    }
    if(id==MixTab || id==PadTab)
    {
        mBank=id==PadTab && (!mBox[MixTab].isEmpty() || !mBank);
        gSavedSettings.setBOOL("AeloFrequencyPadBank",mBank);
        if(mBank && !gSavedSettings.getBOOL("AeloFrequencyPadsSeen"))
        {
            gSavedSettings.setBOOL("AeloFrequencyPadsSeen",true);
            hint("Right-click a pad to change its tool");
        }
        layout();sound("select",mBank?3:1);return;
    }
    if(id>=Pad && id<Pad+8){press(id-Pad);return;}
    if(id==Auto)
    {
        mAuto=mAuto==0?5:mAuto==5?15:mAuto==15?30:0;
        mTween=false;mNextMix=0.;mWay=Scene::value()>=.5f?-1.f:1.f;
        sound(mAuto?"on":"off");return;
    }
    if(id==Sync || id==Collapse || id==Motion || id==Sounds)
    {
        const char* pref=id==Sync?"AeloFrequencyBeatSync":id==Collapse?"AeloFrequencyMixer":
                         id==Motion?"AeloFrequencyMotion":"AeloFrequencySounds";
        const bool next=!gSavedSettings.getBOOL(pref);gSavedSettings.setBOOL(pref,next);
        if(id==Sync)
        {
            mSync=next;
            if(next && !mMotion)hint("Enable animations to see beat lighting");
            else if(next && !Beat::active)hint("Press play to see beat lighting");
            else if(next)hint(Beat::playing()?"Following Velvet Rain":"Following parcel music");
        }
        if(id==Collapse){mExpanded=next;layout();}
        sound(next?"on":"off");return;
    }
    if(id>=Channel && id<Channel+4)
    {
        const S32 i=id-Channel;
        if(i==3)adjust(Fader+3,.5f);
        else gSavedSettings.setBOOL(mutes[i],!gSavedSettings.getBOOL(mutes[i]));
        sound("snap");return;
    }
    if(id==Mix || (id>=Fader && id<Fader+4))return;
    if(id==Day || id==Night){glide(id==Night);sound("apply");return;}
    if(id==Restore){endMix();return;}
    if(id==Defaults)
    {
        if(mConfirm<=mNow){hint("Press again to clear both saved skies");mConfirm=mNow+3.;return;}
        mTween=false;Scene::defaults();mConfirm=0.;sound("reset");hint("Original scenes restored");return;
    }
    if(id==CaptureA || id==CaptureB)
    {
        mTween=false;
        if(Scene::capture(id==CaptureB)){sound("apply");hint(id==CaptureA?"Scene A saved":"Scene B saved");}
        else hint("This sky cannot be saved. Check sky permissions.");
        return;
    }
    if(id==Talk){if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;}
    if(mOpen)showPanel(false);
    sound("open");
    const bool hidden=AurexaRLV::blocked("showinv");
    switch(id)
    {
        case Inventory:case Outfits:
            if(hidden || !mRun(id==Inventory?"inventory":"appearance",false))hint("This tool is unavailable");
            break;
        case People:LLFloaterReg::showInstance("aelo_people");break;
        case Chat:if(!mRun("chat",false))LLFloaterReg::showInstance("im_container");break;
        case Places:case Region:
            if(AurexaRLV::blocked("showloc") || hidden || !mRun("places",false))hint("Places unavailable");
            else sound("travel");
            break;
        case Photo:if(!mRun("snapshot",false))hint("Photo unavailable");break;
        case Settings:LLFloaterReg::showInstance("aelo_settings");break;
        case Themes:LLFloaterReg::showInstance("aurexa_theme");break;
        case Directory:mDirectory();break;
        case Wallet:LLBuyCurrencyHTML::openCurrencyFloater();break;
        case Alerts:LLFloaterReg::showInstance("notification_well_window");break;
        default:break;
    }
}
void Hud::adjust(S32 id,F32 value)
{
    const F32 level=llclamp(value,0.f,1.f);
    if(id==Mix){mTween=false;mAuto=0;applyScene(level);return;}
    const S32 channel=id-Fader;
    if(channel<0 || channel>=4)return;
    if(channel==3)
    {
        if(AurexaRLV::blocked("setenv")){hint("Exposure unavailable");return;}
        gSavedSettings.setF32("RenderExposure",std::exp2(level*2.f-1.f));
    }
    else
    {
        if(level>0.f && gSavedSettings.getBOOL(mutes[channel]))gSavedSettings.setBOOL(mutes[channel],false);
        gSavedSettings.setF32(volumes[channel],level);
    }
    mLevel[channel]=level;
}
S32 Hud::hit(S32 x,S32 y) const
{
    // Anywhere on a blade counts, not only its middle.
    const F32 dx=F32(x-mWheel.getCenterX()),dy=F32(y-mWheel.getCenterY()),d=F32(mWheel.getWidth()),r=std::sqrt(dx*dx+dy*dy);
    if(!mOpen && d>0.f && r>.325f*d && r<.5f*d)return (ll_round(std::atan2(dx,dy)/.7853981634f)+8)%8;
    for(S32 i=0;i<Count;++i)if(mButton[i] && mButton[i]->getVisible() && mBox[i].pointInRect(x,y))return i;
    return -1;
}
void Hud::move(S32 x,S32 y)
{
    if(mGrab<0 || mBox[mGrab].isEmpty())return;
    const LLRect& r=mBox[mGrab];
    if(mGrab==Mix)
    {
        const S32 pad=mOpen?59:14;
        adjust(Mix,F32(x-r.mLeft-pad)/llmax(1,r.getWidth()-2*pad));return;
    }
    if(mGrab>=Fader && mGrab<Fader+4)
    {
        adjust(mGrab,F32(y-r.mBottom-10)/llmax(1,r.getHeight()-39));return;
    }
    if(!mDragged && std::abs(x-mPress.mX)+std::abs(y-mPress.mY)<5)return;
    mDragged=true;
    const F32 dx=F32(x-mWheel.getCenterX()),dy=F32(y-mWheel.getCenterY());
    if(dx*dx+dy*dy<64.f)return;
    const F32 a=std::atan2(dx,dy);
    const F32 turn=std::remainder(a-mTheta,6.2831853f);
    mSpin-=turn;mArm-=turn;mTheta=a;
    // Let go and the record keeps some of the push.
    mTurn=llclamp(mTurn+turn*2.f,-9.f,9.f);
    choose(ll_round(a/.7853981634f));
}
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id>=0)AurexaAudio::reserveSignatureClick();
    if(mOpen && !mSheet.pointInRect(x,y)){showPanel(false);return true;}
    const F32 dx=F32(x-mWheel.getCenterX()),dy=F32(y-mWheel.getCenterY());
    const bool wheel=!mOpen && !mWheel.isEmpty() && dx*dx+dy*dy<=.25f*mWheel.getWidth()*mWheel.getWidth();
    if(wheel || id==Mix || (id>=Fader && id<Fader+4))
    {
        mGrab=wheel && id<0?Spindle:id;mDragged=false;mPress=LLCoordGL(x,y);
        mTheta=std::atan2(dx,dy);
        if(mButton[mGrab])mButton[mGrab]->setFocus(true);
        gFocusMgr.setMouseCapture(this);
        if(!wheel){move(x,y);sound("snap");}
        return true;
    }
    return LLPanel::handleMouseDown(x,y,mask) || mOpen || mStrip.pointInRect(x,y) || mRack.pointInRect(x,y) || mTuner.pointInRect(x,y);
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mGrab>=0){move(x,y);return true;}
    return LLPanel::handleHover(x,y,mask) || mOpen || mRack.pointInRect(x,y) || mStrip.pointInRect(x,y) || mTuner.pointInRect(x,y);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mGrab<0)return LLPanel::handleMouseUp(x,y,mask);
    const S32 id=mGrab;move(x,y);release();
    if(mFocused && id<=Spindle && !mDragged && (mBox[id].pointInRect(x,y) || (id<Spindle && hit(x,y)==id)))
    {
        AeloAppearance::ScopedWindowOrigin origin(mBox[id]);activate(id);
    }
    else if(mFocused && id==Spindle && !mDragged)
    {
        // On the grooves: the record itself is the play button.
        const F32 dx=F32(x-mWheel.getCenterX()),dy=F32(y-mWheel.getCenterY()),reach=.31f*mWheel.getWidth();
        if(dx*dx+dy*dy<reach*reach)activate(PlayTrack);
    }
    return true;
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id==Mix || id==Cues)endMix();
    else if(id==Talk)LLFloaterReg::showInstance("chat_voice");
    else if(id==Region && !AurexaRLV::blocked("showloc"))mRun("map",false);
    else if(id==PlayTrack || (id>=Channel && id<Channel+3))LLFloaterReg::toggleInstance("aelo_volume_mixer");
    else if(id==Brand || id==Settings)activate(Themes);
    else if(id==Channel+3)activate(Settings);
    else if(id>=Pad && id<Pad+8)nextTool(id-Pad);
    else if(id==Source)LLFloaterReg::toggleInstance("aelo_volume_mixer");
    else return LLPanel::handleRightMouseDown(x,y,mask) || mOpen;
    return true;
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    const S32 id=hit(x,y);
    if(id==Mix)adjust(id,Scene::value()-.04f*clicks);
    else if(id>=Fader && id<Fader+4)adjust(id,mLevel[id-Fader]-.04f*clicks);
    else if(!mOpen && mWheel.pointInRect(x,y))choose(mChosen+(clicks>0?1:-1));
    else return LLPanel::handleScrollWheel(x,y,clicks) || mOpen;
    return true;
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mask!=MASK_NONE)return false;
    if(code==KEY_ESCAPE && (mOpen || mGrab>=0))
    {
        if(!repeated){if(mGrab>=0)release();else showPanel(false);}return true;
    }
    if(!gFocusMgr.childHasKeyboardFocus(this))return false;
    const S32 direction=(code==KEY_LEFT || code==KEY_DOWN)?-1:(code==KEY_RIGHT || code==KEY_UP)?1:0;
    if(!direction)return false;
    for(S32 i=0;i<Count;++i)
    {
        if(!mButton[i] || !mButton[i]->getVisible() || !mButton[i]->hasFocus())continue;
        if(i==Mix)adjust(i,Scene::value()+.02f*direction);
        else if(i>=Fader && i<Fader+4)adjust(i,mLevel[i-Fader]+.02f*direction);
        else if(i<=Spindle){choose(mChosen+direction);mButton[Spindle]->setFocus(true);}
        else return false;
        return true;
    }
    return false;
}

