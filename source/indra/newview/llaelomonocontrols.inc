// SPDX-License-Identifier: LGPL-2.1-only
Hud::Hud(const LLPanel::Params& p,Launch launchCommand,std::function<void()> directory)
    : SignaturePanel(p),mRun(std::move(launchCommand)),mDirectory(std::move(directory))
{
    setFollowsAll();
    setFocusRoot(true);
    LLAvatarIconCtrl::Params portrait;
    portrait.name("MONO profile cache");portrait.visible(false);portrait.mouse_opaque(false);
    mLoader=LLUICtrlFactory::create<LLAvatarIconCtrl>(portrait);
    addChild(mLoader);
    LLLineEditor::Params say;
    say.name("MONO nearby chat");say.max_length.bytes(1023);say.commit_on_focus_lost(false);
    say.font(LLFontGL::getFontSansSerif());say.draw_focus_border(false);say.border.border_thickness(0);
    say.text_color(LLUIColor(white));say.cursor_color(LLUIColor(white));say.text_tentative_color(LLUIColor(ash));
    say.background_image(LLUI::getUIImage("AurexaTransparent"));
    say.background_image_focused(LLUI::getUIImage("AurexaTransparent"));
    say.background_image_disabled(LLUI::getUIImage("AurexaTransparent"));
    mSay=LLUICtrlFactory::create<LLLineEditor>(say);
    mSay->setLabel(LLStringExplicit("Say something nearby"));
    mSay->setCommitCallback([this](LLUICtrl*,const LLSD&){sendNearby();});
    mSay->setVisible(false);addChild(mSay);
    for(S32 i=0;i<Count;++i)
    {
        mButton[i]=headerHitControl(*this,llformat("mono_control_%d",i),[this,i]{activate(i);},false);
        mButton[i]->setToolTip(std::string()); // MONO says it itself, in one slip.
        mButton[i]->setVisible(false);
    }
    mButton[Mic]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){
        if(LLVoiceClient::getInstance()->voiceEnabled())mVoice=mRun("speak",false);
        else hint("Voice is off in preferences");
    });
    mButton[Mic]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopTalk();});
}

void Hud::put(S32 id,LLRect r,const std::string& tip)
{
    if(r.isEmpty())return;
    mBox[id]=r;
    if(mTips[id]!=tip)mTips[id]=tip;
}

void Hud::layout(F32 dt)
{
    mBox.fill(LLRect());
    mLogo=mBar=mDrawer=mCapsule=LLRect();
    mHead=mW<580?94:mW<900 || mH<610?56:70;
    mCompact=mW<720;
    const S32 gap=mW<840?6:10;
    mPane=llclamp(mW*3/10,246,321);
    mPane=llmin(mPane,llmax(210,mW-2*gap));
    mPad=llclamp(mPane/5-37,16,27);
    const S32 width=mPane+gap;
    // Out of the picture, the frame opens and every part leaves over its own edge.
    const F32 open=away(0.f),down=away(.16f);
    mLeft=gap+ll_round(width*llclamp(F32(mSlide),0.f,1.f)*(1.f-away(.08f)));
    using SignatureRest::blend;
    // The picture always starts right beside the drawer, wherever that is.
    const S32 worldLeft=(mCompact?0:mLeft-gap)+blend(gap,0,open);
    mStage=LLRect(worldLeft,blend(mH-mHead,mH,open),blend(mW-gap,mW,open),blend(gap,0,open));
    if(mGone<1.f)
    {
        const bool narrow=mW<580;
        const S32 rise=ll_round(open*(mHead+9));
        const S32 mid=mH-(narrow?23:mHead/2)+rise;
        const S32 d=mW<760?33:39;
        const S32 logoW=mW<790 && !narrow?38:124;
        mLogo=LLRect(12,mid+21,12+logoW,mid-21);
        const S32 right=mW-(mW<830?8:18);
        for(S32 i=0;i<5;++i)
        {
            const S32 id=Mic+i;
            static const char* tips[]={"Hold to talk · Right-click for voice settings","Sound · Right-click for volume controls",
                "Notifications","MONO settings · Right-click for themes","My profile"};
            put(id,centered(right-(5-i)*d+d/2,mid,d,40),tips[i]);
        }
        const S32 low=narrow?8:mLogo.mRight+6,high=narrow?mW-8:mBox[Mic].mLeft-6;
        const S32 extra=high-low>=337?54:0;
        const S32 step=llclamp((high-low-extra-8)/7,24,45);
        const S32 line=narrow?mH-69+rise:mid;
        // The name of the open section unfolds while the last one folds. All
        // seven keys stay centred, with or without an open section.
        S32 active=-1;
        F32 grown=0.f;
        for(S32 i=0;i<7;++i)
        {
            const bool selected=!mFold && sections[i]==mPage;
            if(selected)active=i;
            mGrow[i]+=((selected?1.f:0.f)-mGrow[i])*(!mMotion || mFresh?1.f:1.f-std::exp(-dt*19.f));
            if(std::abs(mGrow[i]-(selected?1.f:0.f))<.002f)mGrow[i]=selected?1.f:0.f;
            grown+=mGrow[i];
        }
        const F32 span=step*7.f+extra*grown+8.f;
        F32 x=llmax(F32(low),llmin((mW-span)*.5f,high-span));
        mCapsule=LLRect(ll_round(x),line+23,ll_round(x+span),line-23);
        x+=4.f;
        for(S32 i=0;i<7;++i)
        {
            const F32 w=step+extra*mGrow[i];
            put(Rail+i,LLRect(ll_round(x),line+19,ll_round(x+w),line-19),titles[sections[i]]);
            x+=w;
        }
        if(active>=0)
        {
            if(mRailWide<1.f)mRailAt.placed=false;
            mRailAt.step(.5f*(mBox[active].mLeft+mBox[active].mRight),dt,mMotion && !mFresh,520.f);
            mRailWide.step(F32(mBox[active].getWidth()),dt,mMotion && !mFresh,520.f);
        }
        else mRailWide.step(0.f,dt,mMotion && !mFresh,520.f,2.f);
        if(mSlide>.002f)
        {
            const S32 edge=mLeft-gap;
            mDrawer=LLRect(edge-mPane,mStage.mTop,edge,gap+llclamp(mH/12,44,61));
            put(Nearby,LLRect(mDrawer.mLeft,mDrawer.mBottom-8,edge,gap),mPage==Chat && mLocal?"Open full chat":"Nearby chat");
            const S32 top=mDrawer.mTop-(mH<610?25:43);
            put(Close,centered(edge-mPad-16,top,34,34),"Fold panel");
            if(mPage==Camera || mPage==Sound || mPage==Prefs)
                put(Undo,centered(edge-mPad-54,top,34,34),"Reset this panel");
            // The page sets the lens. This opens the camera that takes the picture.
            if(mPage==Camera)put(Action,centered(edge-mPad-92,top,34,34),"Open the camera");
            if(mPage>=Places && mPage!=Tools)put(Back,centered(mDrawer.mLeft+mPad+9,top,28,34),"Back");
            mInner=LLRect(mDrawer.mLeft+mPad,top-29,edge-mPad,mDrawer.mBottom+(mH<540?8:llmin(24,mPad)));
            const bool talk=mPage==Chat && mLocal;
            if(talk)listen();
            if(instrument(mPage))drawerLayout();else browserLayout();
            if(talk)mScroll.step(F32(mOffset),dt,mMotion && !mFresh,300.f,2.f);else mScroll=Glider{};
        }
        if(!mCompact || mFold)
        {
            const S32 y=mStage.mTop-39;
            mPlaceWide.step(F32(llmin(mPlaceRoom+64,llmin(264,mStage.getWidth()/2-20))),dt,mMotion && !mFresh,300.f,2.f);
            mMoneyWide.step(F32(llmin(mMoneyRoom+22,mStage.getWidth()/3)),dt,mMotion && !mFresh,300.f,2.f);
            put(Region,LLRect(worldLeft+16,y+21,worldLeft+16+ll_round(F32(mPlaceWide)),y-21),"Places · Right-click for world map");
            if(mStage.getWidth()>354)put(Money,LLRect(mStage.mRight-62-ll_round(F32(mMoneyWide)),y+21,mStage.mRight-62,y-21),"Buy L$");
            const S32 l=worldLeft+llmin(18,mStage.getWidth()/35),r=mStage.mRight-llmin(18,mStage.getWidth()/35);
            const S32 h=mH<615?54:66;
            // The film can be put away. The pages about pictures still bring it.
            static LLCachedControl<bool> kept(gSavedSettings,"AeloMonoFilm",true);
            const bool out=kept || (!mFold && (mPage==Camera || mPage==Shots));
            mOut.step(out?1.f:0.f,dt,mMotion && !mFresh,230.f,2.f);
            const F32 shown=llclamp(F32(mOut),0.f,1.f);
            mFloor=0;
            if(shown>.01f)
            {
                mBar=LLRect(l,gap+12+h,r,gap+12);
                if(out)mFloor=mBar.mTop;
                mBar.translate(0,-ll_round(llmax(down,1.f-shown)*(mBar.mTop+26)));
                if(shown>.5f)
                {
                    const S32 cy=mBar.getCenterY(),playW=mBar.getWidth()>=480?119:54;
                    const S32 shutter=mBar.getWidth()<505?48:124;
                    put(Play,LLRect(l+6,cy+23,l+playW,cy-23),"Play or pause Glide");
                    put(Save,centered(r-shutter/2-8,cy,shutter,46),"Save this camera view to Glide · Right-click for Photo Studio");
                    put(OpenShots,centered(mBox[Save].mLeft-30,cy,40,42),"Manage saved shots");
                    put(Film,LLRect(mBox[Play].mRight+7,cy+22,mBox[OpenShots].mLeft-9,cy-22),"Drag to scrub through shots");
                }
            }
        }
        else mFloor=0;
    }
    if(mQuiet || (mGone<1.f && (!mCompact || mFold)))
        put(Quiet,centered(mW-gap-40,mStage.mTop-blend(39,33,open),42,42),mQuiet?"Show MONO":"Hide MONO");
    const bool composer=!mFold && mGone<.5f && mLocal && mPage==Chat && !mBox[Action].isEmpty();
    if(composer)
    {
        auto r=mBox[Action];r.mLeft=mInner.mLeft+12;r.mRight=mBox[Action].mLeft-4;
        r.mTop-=4;r.mBottom+=4;
        if(mSay->getRect()!=r)mSay->setShape(r);
    }
    else if(mSay->hasFocus())mSay->setFocus(false);
    if(mSay->getVisible()!=composer)mSay->setVisible(composer);
    for(S32 i=0;i<Count;++i)
    {
        auto* button=mButton[i];
        // A part on its way out has no keys any more.
        const bool there=!mBox[i].isEmpty() && (i<Nearby || !mFold) && (mGone<.5f || (i==Quiet && mQuiet));
        if(button->getVisible()!=there)button->setVisible(there);
        if(there && button->getRect()!=mBox[i])button->setShape(mBox[i]);
    }
}

void Hud::drawerLayout()
{
    const S32 x=mInner.mLeft,r=mInner.mRight,w=r-x;
    const S32 space=llmax(288,mInner.getHeight());
    mMax=space-mInner.getHeight();
    mOffset=llclamp(mOffset,0,mMax);
    const S32 top=mInner.mTop+mOffset;
    // A taller display gives the dial air. On a small display the dial and
    // ticks shrink first and the text and slider handles stay usable.
    const S32 pitch=llclamp((space-75)/6,39,78);
    const S32 bottom=top-space;
    const S32 footer=mPage==Sound || mPage==Prefs?82:40;
    const S32 meters=mPage==Prefs?1:2;
    const S32 tabs=mPage==Sound?0:(space<350?38:48);
    const S32 spare=space-footer-meters*pitch-tabs;
    const S32 track=top-llmax(46,spare-46);
    // The room every page has for the metal, so it stays where it is while
    // one figure turns into the next.
    const S32 room=llmin(top-track-2,llmax(44,space-(space<350?126:136)-2*pitch));
    const char* use="Drag horizontally or scroll to adjust · Click to cycle";
    mTall=room>=270;
    if(mTall)
    {
        // With this much height the metal takes the whole width and the number
        // stands right over its ruler.
        const S32 words=llclamp(room/4,84,108);
        const S32 size=llmin(w,room-words-8,264);
        const S32 high=top-(room-words-size)/2,left=(x+r-size)/2;
        put(Dial,LLRect(left,high,left+size,high-size),use);
        put(Cycle,LLRect(x-6,track+2+words,r,track+2),"Switch control");
    }
    else
    {
        const S32 size=llclamp(llmin(w*56/100,room),36,168);
        const S32 high=top-(room-size)/2;
        put(Dial,LLRect(r-size,high,r,high-size),use);
        put(Cycle,LLRect(x-6,top,r-size,top-room),"Switch control");
    }
    put(Ruler,LLRect(x,track,r,track-40),ranges[param()].title);
    S32 y=track-44;
    if(tabs)
    {
        const char* choices[][3]={{"Wide","Standard","Portrait"},{"Neutral","Noir","Amber"},{"","",""},{"Charcoal","Graphite","Night"}};
        for(S32 i=0;i<3;++i)put(Mode+i,LLRect(x+i*w/3,y,x+(i+1)*w/3,y-llmin(38,tabs-3)),choices[groupFor(mPage)][i]);
        y-=tabs;
    }
    for(S32 i=0;i<meters;++i)
    {
        const S32 mid=y-pitch/2;
        put(Meter+i,LLRect(x,mid+pitch/2-1,r,mid-pitch/2+1),ranges[meter(i)].title);
        y-=pitch;
    }
    if(mPage==Camera || mPage==Light)
        put(Option,LLRect(x,bottom+36,r,bottom),mPage==Camera?"Grid lines":"Original light");
    else
    {
        put(Option,LLRect(x,bottom+81,r,bottom+44),mPage==Sound?"Interface sounds":"Motion");
        put(Option+1,LLRect(x,bottom+37,r,bottom),mPage==Sound?"Test click":"Glide film");
    }
    if(mMax>0)
        for(S32 i=Dial;i<=Option+1;++i)
        {
            if(mBox[i].isEmpty())continue;
            mBox[i].intersectWith(mInner);
            // No slivers: a control that is nearly out of sight waits for the wheel.
            if(mBox[i].getHeight()<22)mBox[i]=LLRect();
        }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    if(fresh || mUser!=gAgentID || mSession!=gAgent.getSessionID())
    {
        sleep();
        mUser=gAgentID;mSession=gAgent.getSessionID();
        if(mUser.notNull())mLoader->setValue(mUser);
        mFold=gSavedSettings.getBOOL("AeloMonoFolded");
        mPage=mLastPage=Camera;
        mSelected={Lens,Warmth,Level,Size};
        mShape=0.f;mPop=0.f;mFresh=true;
        begin();
    }
    mNow=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mLast=mNow;
    mW=getRect().getWidth();mH=getRect().getHeight();
    mMouse=mouse;
    const bool focused=gFocusMgr.getAppHasFocus();
    if(!focused){release();stopTalk();}
    if(mVoice && !mButton[Mic]->hasMouseCapture())stopTalk();
    static LLCachedControl<bool> motion(gSavedSettings,"AeloMonoMotion",true);
    mMotion=focused && AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
        !AeloHudPack::reduceDockMotion() && motion;
    const auto approach=[&](F32& x,F32 target,F32 rate){x+=(target-x)*(mMotion?1.f-std::exp(-rate*dt):1.f);};
    if(mMotion)mTime+=dt;
    mBase=AeloAppearance::monoBase();mSurface=AeloAppearance::monoSurface(false);mRaised=AeloAppearance::monoSurface(true);
    Glide::tick(true);
    if(mPlaying!=Glide::playing() || Glide::transitioning())mNeedSample=true;
    mPlaying=Glide::playing();
    if(mPlaying && mNow>=mNextSample)mNeedSample=true;
    const auto* region=gAgent.getRegion();
    const bool hidden=AurexaRLV::blocked("showloc") || AurexaRLV::blocked("shownames") || AurexaRLV::blocked("showinv");
    if(hidden!=mPrivate || !region || region->getRegionID()!=mRegionID)
    {
        clearFilm();mPrivate=hidden;mRefresh=0.;
        mRegionID=region?region->getRegionID():LLUUID::null;
        mNeedSample=!hidden && region;
    }
    if(mNeedSample && !mPrivate && !mQuiet && focused)sampler=getHandle();
    if(mNow>=mRefresh)refresh();
    const auto f=LLViewerCamera::getInstance()->getAtAxis();
    mAngle=RPTopBarPolicy::easedHeading(mAngle,std::atan2(f.mV[0],f.mV[1])*RAD_TO_DEG,
        !mMotion || mFresh?1.f:1.f-std::exp(-dt*14.f));
    live(covered,dt);
    approach(mPop,1.f,17.f);
    approach(mFlash,0.f,7.f);
    approach(mDial,fraction(param()),16.f);
    approach(mShape,F32(groupFor(mPage)),7.f);
    layout(dt);
    mHot=covered?-1:hit(mouse.mX,mouse.mY);
    settle(dt);
    mFresh=false;
}

void Hud::stopTalk()
{
    if(mVoice)mRun("speak",true);
    mVoice=false;
}
void Hud::release()
{
    mGrab=-1;
    if(hasMouseCapture())gFocusMgr.setMouseCapture(nullptr);
}
void Hud::sleep()
{
    release();stopTalk();
    mSay->clear();mSay->setVisible(false);mLocal=true;mLook.setNull();
    Glide::release();
    clearFilm();
    AeloMono::releaseLustre();
    mItems.clear();mCovers.clear();
    mUser.setNull();mSession.setNull();mRegionID.setNull();mPhoto.setNull();mPortrait=nullptr;
    mQuiet=mPlaying=false;mLast=mRefresh=mUntil=0.;
    mPageStart=0;mConfirm=-1;
    mBubbles.clear();mHeard=0;mListen=0.;
    mHeat.fill(0.f);
    for(auto* button:mButton)button->setVisible(false);
}

void Hud::fold(bool folded)
{
    release();
    mFold=folded;
    if(folded)mConfirm=-1;
    gSavedSettings.setBOOL("AeloMonoFolded",folded);
    if(folded)gFocusMgr.releaseFocusIfNeeded(this);
}
void Hud::quiet(bool on)
{
    release();stopTalk();mQuiet=on;
    mRest.reset();
    if(on)gFocusMgr.releaseFocusIfNeeded(this);
}
void Hud::change(PageId page)
{
    release();
    if(mQuiet)quiet(false);
    // A page comes in from the side its key is on. Pages behind a key lie to the right.
    const auto place=[](PageId p)
    {
        for(S32 i=0;i<7;++i)if(sections[i]==p)return i;
        return 7+S32(p);
    };
    if(page!=mPage || mFold)
    {
        mTurnSide=mFold?-1.f:place(page)>=place(mPage)?1.f:-1.f;
        mTurn=mFold?-.10f:0.f;
        mPop=mMotion?0.f:1.f;
    }
    if(page!=mPage)mLastPage=mPage;
    mPage=page;mOffset=0;
    mPageStart=0;mConfirm=-1;
    fold(false);rebuild();
}
void Hud::reset()
{
    if(mPage==Camera){Glide::reset(false);gSavedSettings.setBOOL("AeloMonoGrid",false);}
    if(mPage==Light)Glide::reset(true);
    if(mPage==Sound || mPage==Prefs)gSavedSettings.setBOOL("AeloMonoSounds",true);
    if(mPage==Prefs)gSavedSettings.setBOOL("AeloMonoFilm",true);
    if(mPage==Sound)
    {
        gSavedSettings.setS32("AeloMonoLevel",27);gSavedSettings.setS32("AeloMonoPitch",0);
        gSavedSettings.setS32("AeloMonoDecay",72);
    }
    if(mPage==Prefs)
    {
        gSavedSettings.setS32("AeloMonoSize",100);gSavedSettings.setBOOL("AeloMonoMotion",true);
        Glide::set("speed",4.f);AurexaThemePalette::setMonoFinish(1);
    }
    const S32 g=groupFor(mPage);
    mSelected[g]=Param(3*g);mNeedSample=true;
}
Param Hud::meter(S32 slot) const
{
    const S32 first=3*groupFor(mPage);
    S32 k=first+slot;
    return Param(k>=param()?k+1:k);
}
F32 Hud::value(Param k) const
{
    const auto& r=ranges[k];
    const F32 v=k>=Level && k<=Size?F32(gSavedSettings.getS32(r.key)):Glide::get(r.key);
    return llclamp(v,r.low,r.high);
}
F32 Hud::fraction(Param k) const
{
    const auto& r=ranges[k];return (value(k)-r.low)/(r.high-r.low);
}
std::string Hud::number(Param k,bool units,F32 v)
{
    std::string s=k==Exposure?llformat("%+.1f",v):k==Speed?llformat("%.1f",v):llformat("%d",ll_round(v));
    if(units)s+=ranges[k].unit;
    return s;
}
void Hud::adjust(Param k,F32 v)
{
    const auto& r=ranges[k];
    const F32 next=llclamp(ll_round(v/r.step)*r.step,r.low,r.high);
    if(std::fabs(next-value(k))<.0001f)return;
    if(k>=Level && k<=Size)gSavedSettings.setS32(r.key,ll_round(next));
    else
    {
        Glide::set(r.key,next);
        if(k!=Speed && !Glide::notice().empty())problem();
        if(k!=Speed)mNeedSample=true;
    }
    if(mNow-mLastCue>.078){sound(AeloMono::Adjust);mLastCue=mNow;}
}
void Hud::select(Param k)
{
    mSelected[groupFor(mPage)]=k;
    mPop=mMotion?.3f:1.f;
}
void Hud::play()
{
    if(!Glide::play() && !Glide::notice().empty())problem();
}
void Hud::seek(F32 t)
{
    if(!Glide::seek(llclamp(t,0.f,1.f)))problem();
    else if(mNow>=mNextSample)mNeedSample=true;
}
bool Hud::confirm(S32 action,const std::string& message,const LLUUID& id)
{
    if(mConfirm==action && mConfirmID==id && mNow<mConfirmUntil){mConfirm=-1;return true;}
    mConfirm=action;mConfirmID=id;mConfirmUntil=mNow+4.;
    hint(message);return false;
}

void Hud::activate(S32 id)
{
    if(id<0 || id>=Count || !mButton[id]->getVisible())return;
    // A slot can refer to a different shot after reordering the strip.
    if(mPage==Shots && id!=mConfirm)mConfirm=-1;
    const bool knob=(id==Option && mPage!=Light) || (id==Option+1 && mPage==Prefs);
    const bool folds=id==Close || (id<Mic && !mFold && mPage==sections[id]);
    if(folds || (id==Quiet && !mQuiet))sound(AeloMono::Close);
    else if((id==Quiet || id<Mic) && (mQuiet || mFold))sound(AeloMono::Open);
    else if(id!=Mic && id!=Save && !knob && !(id==Option+1 && mPage==Sound))sound();
    if(id<Mic)
    {
        if(!mFold && mPage==sections[id])fold(true);else change(sections[id]);
        return;
    }
    if(id>=Mode && id<Mode+3)
    {
        if(mPage==Chat)
        {
            mLocal=id==Mode;mPageStart=0;rebuild();
            return;
        }
        if(mPage==Prefs)AurexaThemePalette::setMonoFinish(id-Mode);
        else
        {
            Glide::preset(id-Mode,mPage==Light);mNeedSample=true;
            if(!Glide::notice().empty())problem();
        }
        return;
    }
    if(id>=Meter && id<Meter+2){select(meter(id-Meter));return;}
    if(id>=Row && id<Earlier)
    {
        const S32 index=mPageStart+id-Row;
        if(mPage==Outfits && index<S32(mItems.size()))mLook=mItems[index].id;
        else choose(index);
        return;
    }
    if(id>=Earlier)
    {
        if(mPage==Outfits){favorite(mPageStart+id-Earlier);return;}
        if(id<DeleteShot)
        {
            const S32 index=id-Earlier;
            if(index>0 && Glide::earlier(index))
            {
                std::swap(mSlots[index],mSlots[index-1]);resetStrip();mConfirm=-1;
                // The two rows trade places where you can see it.
                if(mMotion){mShift[index-1]=1.f;mShift[index]=-1.f;}
            }
            else problem();
        }
        else if(confirm(id,"Press again to remove this shot") && Glide::remove(id-DeleteShot))
        {
            forgetShot(id-DeleteShot);resetStrip();mPageStart=0;hint("Shot removed");
            if(mMotion)for(S32 i=id-DeleteShot;i<capacity;++i)mShift[i]=1.f;
        }
        return;
    }
    switch(id)
    {
        case Audio:change(Sound);break;
        case Bell:change(Alerts);break;
        case Settings:change(Prefs);break;
        case User:change(Profile);break;
        case Region:change(Places);break;
        case Money:LLBuyCurrencyHTML::openCurrencyFloater();break;
        case Quiet:quiet(!mQuiet);break;
        case OpenShots:change(Shots);break;
        case Play:play();break;
        case Save:
        {
            S32 evicted=-1;
            if(Glide::count()==capacity)
                for(S32 i=0;i<capacity;++i)if(Glide::isDefault(i)){evicted=i;break;}
            if(Glide::save())
            {
                if(evicted>=0)forgetShot(evicted);
                resetStrip();mFlash=1.f;mSaved=0.f;mConfirm=-1;
                sound(AeloMono::Shutter);hint(llformat("Shot %02d saved to Glide",Glide::selected()+1));
            }
            else {problem();change(Shots);}
            break;
        }
        case Nearby:
            if(mPage==Chat && mLocal)launch("nearby");
            else {mLocal=true;change(Chat);}
            break;
        case Back:change(mLastPage>=Places && mLastPage!=Tools?Tools:mLastPage);break;
        case Close:fold(true);break;
        case Undo:reset();break;
        case Dial:case Cycle:
        {
            const S32 first=groupFor(mPage)*3;
            select(Param(first+(param()-first+1)%(mPage==Prefs?2:3)));break;
        }
        case Option:
            if(mPage==Light)Glide::reset(true);
            else
            {
                const char* name=mPage==Prefs?"AeloMonoMotion":mPage==Sound?"AeloMonoSounds":"AeloMonoGrid";
                const bool on=!gSavedSettings.getBOOL(name);
                // The last thing the sound switch does is be heard.
                if(!on)sound(AeloMono::Off);
                gSavedSettings.setBOOL(name,on);
                if(on)sound(AeloMono::On);
            }
            break;
        case Option+1:
            if(mPage==Prefs)
            {
                const bool on=!gSavedSettings.getBOOL("AeloMonoFilm");
                gSavedSettings.setBOOL("AeloMonoFilm",on);
                sound(on?AeloMono::On:AeloMono::Off);
            }
            else if(gSavedSettings.getBOOL("AeloMonoSounds") && value(Level)>0)sound(AeloMono::Preview);
            else hint("Enable interface sounds and raise click volume to listen");
            break;
        case Prev:case Next:
            if(mPage==Shots)adjust(Speed,value(Speed)+(id==Prev?-.5f:.5f));
            else mPageStart=llmax(0,mPageStart+(id==Prev?-mAxis:mAxis));
            break;
        case Full:mDirectory();break;
        case Action:
            if(mPage==Chat && mLocal)sendNearby();
            else if(mPage==Camera)launch("snapshot");
            else if(mPage==Outfits && mLook.notNull())
            {
                for(S32 i=mPageStart;i<llmin(mPageStart+mAxis,S32(mItems.size()));++i)
                    if(mItems[i].id==mLook){choose(i);break;}
            }
            else if(mPage==Shots)play();
            else if(mPage==Tools)launch("themes");
            else launch(mPage==Inventory?"inventory":mPage==Outfits?"appearance":mPage==Chat?"chat":
                        mPage==People?"people":mPage==Places?"map":mPage==Alerts?"notifications":"profile");
            break;
    }
}
S32 Hud::hit(S32 x,S32 y) const
{
    for(S32 i=Count-1;i>=0;--i)
        if(mButton[i]->getVisible() && mBox[i].pointInRect(x,y))return i;
    return -1;
}
bool Hud::ownsInput(S32 x,S32 y) const
{
    return hit(x,y)>=0 || (mGone<.5f && (y>=mH-mHead || mDrawer.pointInRect(x,y) || mBar.pointInRect(x,y)
        || (!mCompact && x<mStage.mLeft) || y<mStage.mBottom || x>=mStage.mRight));
}
void Hud::move(S32 x,S32 y)
{
    if(mGrab<0)return;
    if(mGrab==World || mGrab==Dial)
    {
        const S32 dx=x-mPress.mX,dy=y-mPress.mY;
        // Pick one axis for the entire gesture. Small vertical deviations
        // while reframing must never change the lens, exposure or grade.
        if(!mHeld)
        {
            if(llmax(std::abs(dx),std::abs(dy))<3)return;
            if(mGrab==World && std::abs(dx)>std::abs(dy))mDrag=Pan;
            mHeld=true;
        }
        if(mDrag==Pan)adjust(Pan,mPan+dx/llmax(1.f,mStage.getWidth()*.0038f));
        else
        {
            const auto& r=ranges[mDrag];
            const F32 delta=mGrab==World?dy/llclamp(mStage.getHeight()*.73f,1.f,325.f):dx/174.f;
            adjust(mDrag,mAt+(r.high-r.low)*delta);
        }
        return;
    }
    const auto& r=ranges[mDrag];
    const auto& rail=mBox[mGrab];
    const S32 pad=mGrab==Film?0:5;
    const F32 f=llclamp(F32(x-rail.mLeft-pad)/llmax(1,rail.getWidth()-2*pad),0.f,1.f);
    if(mGrab==Film)seek(f);
    else adjust(mDrag,r.low+(r.high-r.low)*f);
}
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    S32 id=hit(x,y);
    mKeys=false;mUsed=id;mStill=LLCoordGL(x,y);
    if(id>=0)AurexaAudio::reserveSignatureClick();
    const bool meterTrack=(id==Meter || id==Meter+1) && y<=mBox[id].getCenterY()+2;
    if(id<0 && !ownsInput(x,y) && !mQuiet && mask==MASK_SHIFT && mStage.pointInRect(x,y)
       && (mPage==Camera || mPage==Light))id=World;
    if(id==Ruler || id==Dial || id==Film || id==World || meterTrack)
    {
        mDrag=meterTrack?meter(id-Meter):param();mPress=LLCoordGL(x,y);
        mGrab=id;mHeld=false;mAt=value(mDrag);mPan=value(Pan);
        if(id!=World)mButton[id]->setFocus(true);
        gFocusMgr.setMouseCapture(this);move(x,y);return true;
    }
    return LLPanel::handleMouseDown(x,y,mask) || ownsInput(x,y);
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mGrab>=0)
    {
        move(x,y);
        getWindow()->setCursor(mGrab!=World?UI_CURSOR_SIZEWE:!mHeld?UI_CURSOR_SIZEALL:
            mDrag==Pan?UI_CURSOR_SIZEWE:UI_CURSOR_SIZENS);
        return true;
    }
    return LLPanel::handleHover(x,y,mask) || ownsInput(x,y);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mGrab>=0)
    {
        const S32 was=mGrab;move(x,y);release();
        if(was==Dial && !mHeld)activate(Dial);
        else if(was!=Film || !mPrivate)mNeedSample=true;
        return true;
    }
    return LLPanel::handleMouseUp(x,y,mask) || ownsInput(x,y);
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id==Mic)LLFloaterReg::showInstance("chat_voice");
    else if(id==Audio)LLFloaterReg::toggleInstance("aelo_volume_mixer");
    else if(id==Settings)launch("themes");
    else if(id==Region)launch("map");
    else if(id==Save || id==Rail)launch("snapshot");
    else if(id==Play || id==Film || id==OpenShots)
    {
        // Out of the way for good. The pages about pictures still bring it.
        gSavedSettings.setBOOL("AeloMonoFilm",false);
        sound(AeloMono::Close);hint("Glide film put away · MONO settings brings it back");
    }
    else if(id==Rail+1)launch("aurexa_environment");
    else if(id==Rail+2)launch("inventory");
    else if(id==Rail+3)launch("appearance");
    else if(id==Rail+4)launch("chat");
    else if(id==Rail+5)launch("people");
    else if(mPage==Shots && id>=Row && id<Earlier)
    {
        if(confirm(id,"Right-click again to replace this view"))
        {
            if(Glide::replace(mPageStart+id-Row))
            {sound(AeloMono::Shutter);mSaved=0.f;mReady[mSlots[id-Row]]=false;resetStrip();hint("Shot updated");}
            else problem();
        }
    }
    else return LLPanel::handleRightMouseDown(x,y,mask) || ownsInput(x,y);
    return true;
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    const S32 id=hit(x,y);
    if(id==Film)seek(Glide::frame()-clicks*.025f);
    else if(id==Ruler || id==Dial || id==Meter || id==Meter+1)
    {
        const Param k=id>=Meter?meter(id-Meter):param();
        adjust(k,value(k)-clicks*ranges[k].step);
    }
    // Nearby chat stands at its newest line, so the wheel goes back in time.
    else if(mDrawer.pointInRect(x,y) && mMax>0)mOffset=llclamp(mOffset+clicks*(mPage==Chat?-44:32),0,mMax);
    else if(mDrawer.pointInRect(x,y) && mPage!=Tools && !instrument(mPage) && mPage!=Shots && !(mPage==Chat && mLocal))
    {
        // Cards move by a whole row, so each look keeps its column.
        const S32 last=S32(mItems.size())-mAxis;
        mPageStart=llclamp(mPageStart+clicks*mRowSide,0,llmax(0,last+(last%mRowSide)));
    }
    else return ownsInput(x,y);
    return true;
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(code==KEY_TAB)mKeys=true;
    if(mask!=MASK_NONE || !getVisible())return false;
    if(mSay->hasFocus())
    {
        if(code!=KEY_ESCAPE)return false;
        mSay->setFocus(false);return true;
    }
    if(code==KEY_ESCAPE && !repeated && (hasFocus() || mQuiet || mGrab>=0 || Glide::playing()))
    {
        release();
        if(mQuiet)quiet(false);
        else if(Glide::playing())Glide::stop();
        else if(Glide::engaged()){Glide::release();hint("Live camera restored");}
        else fold(true);
        return true;
    }
    if(!hasFocus() || (code!=KEY_LEFT && code!=KEY_RIGHT))return false;
    const S32 sign=code==KEY_LEFT?-1:1;
    if(mButton[Film]->hasFocus())seek(Glide::frame()+sign*.02f);
    else if(instrument(mPage) && (mButton[Dial]->hasFocus() || mButton[Ruler]->hasFocus() ||
        mButton[Meter]->hasFocus() || mButton[Meter+1]->hasFocus()))
    {
        const Param k=mButton[Meter]->hasFocus()?meter(0):mButton[Meter+1]->hasFocus()?meter(1):param();
        adjust(k,value(k)+sign*ranges[k].step);
    }
    else return false;
    return true;
}
