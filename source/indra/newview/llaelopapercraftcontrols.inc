// SPDX-License-Identifier: LGPL-2.1-only
// What PAPERCRAFT does: the fan of ten leaves, the fox, the corner of your
// screen that can be lifted, and the plane it becomes when you travel.

Hud::Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
    SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
{
    setFollowsAll();setFocusRoot(true);
    static constexpr const char* tips[]={"Fold or open the fan","Turn the fan over · Right-click for themes","Quick Fold · Press or pull for your bookmarks",
        "Paper Trails","Airmail","Passport and stamps","The fox","Search everything","Settings · Right-click for Papercraft's own","Places · Right-click for the world map",
        "Your profile","Buy L$ · Right-click to hide or show your balance","All tools","Hold to talk · Right-click for voice settings","Notifications",
        "Pull or press: look behind your screen","Bring everything back"};
    static_assert(std::size(tips)==Slip-Hinge);
    for(S32 i=0;i<Count;++i)
    {
        const std::string name=i<Hinge?std::string(names[i]):i<Slip?std::string(tips[i-Hinge]):i<Card?"Bookmark "+std::to_string(i-Slip+1):
            i<Close?"Place "+std::to_string(i-Card+1):i==Close?std::string("Close"):i==Shut?std::string("Fold the page back"):
            i==Shuffle?std::string("Surprise me"):i==Guide?std::string("Guide me"):i>=Unpin && i<Shut?"Remove stop "+std::to_string(i-Unpin+1):
            i==Size?std::string(SignatureSize::about):i>=Choice?std::string(rows[i-Choice]):i>=Row?"Choice "+std::to_string(i-Row+1):std::string("Page button");
        auto* button=headerHitControl(*this,name,[this,i]{activate(i,true);},false);
        // The strips of paper say it already, or the button itself does.
        if((i>=Slip && i<Close) || (i>Close && i<Unpin && i!=Shuffle && i!=Guide))button->setToolTip(std::string());
        button->setVisible(false);mButton[i]=button;
        mHover[i]=Spring(0.f,13.f,.6f);
    }
    for(auto& s:mCardUp)s=Spring(0.f,9.f,.45f);
    for(auto& s:mCardOver)s=Spring(0.f,12.f,.55f);
    LLLineEditor::Params field;
    field.name("Airmail note");field.max_length.bytes(400);
    field.commit_on_focus_lost(false);field.font(LLFontGL::getFontSansSerif());
    mEditor=LLUICtrlFactory::create<LLLineEditor>(field);
    mEditor->setLabel(LLStringExplicit("Write a note"));mEditor->setVisible(false);addChild(mEditor);
    auto* parcels=LLViewerParcelMgr::getInstance();
    mSuccess=parcels->setTeleportFinishedCallback([this](const LLVector3d& at,const bool&){arrive(at);});
    mFailure=parcels->setTeleportFailedCallback([this](){mPending.setNull();});
    mPurge=LLTeleportHistoryStorage::getInstance()->setHistoryChangedCallback([this](S32){
        if(!owner() || !LLTeleportHistoryStorage::getInstance()->getItems().empty())return;
        stopGuide();mPending.setNull();mDone=0;save();
        if(book())turn(Page::World);
    });
}

// ---------------------------------------------------------------- the plan
Spot Hud::slip(S32 i) const
{
    static constexpr F32 dx[]={100.f,236.f,336.f,404.f,426.f},rise[]={392.f,338.f,266.f,186.f,104.f};
    const S32 k=llclamp((bookmarks-mChoices)/2+i,0,bookmarks-1);
    return {stageX()-40.f-dx[k],ribbonY()-40.f-.98f*rise[k]*llmin(1.f,low()/700.f)};
}
Spot Hud::card(S32 i,F32& size,F32& turn) const
{
    static constexpr F32 at[][3]={{668.f,196.f,-.05f},{452.f,238.f,.03f},{226.f,196.f,-.02f},{388.f,470.f,.03f},{158.f,454.f,-.04f}};
    size=196.f;turn=at[i][2];
    return {right()-at[i][0],at[i][1]*low()/HIGH};
}
Spot Hud::lamp(S32 i) const
{
    constexpr F32 rope=67.f;
    const F32 a=mLamp[i].swing.x;
    return {(i?right()-336.f:326.f)+std::sin(a)*rope,topY()+std::cos(a)*rope};
}
Hud::LeafPose Hud::leafPose(S32 i) const
{
    LeafPose l;
    const F32 k=F32(i-2),phase=turnOf(i);
    l.open=smooth((llclamp(mFan.x,0.f,1.06f)-.065f*i)/.74f);
    l.edge=std::abs(std::cos(F_PI*phase));
    l.back=phase<.5f?!mReverse:mReverse;
    l.toy=(l.back?5:0)+i;
    l.hot=mToy[l.toy].up.x;
    F32 part=0.f;
    for(S32 j=0;j<5;++j)if(j!=i)part+=(j<i?-1.f:1.f)*mToy[(mReverse?5:0)+j].up.x*(std::abs(j-i)==1?1.f:.45f);
    l.x=.5f*FanW-14.f+(2.f-std::abs(k))*8.f+16.f*l.hot+6.f*std::sin(l.open*F_PI)-74.f*(1.f-l.open);
    l.y=fanY()+k*Stride*l.open-part*Stride*.12f;
    l.turn=k*(.045f+.24f*(1.f-l.open))*(1.f-.6f*unit(l.hot))+(mMotion?.010f*std::sin(1.5f*mT+.8f*i):0.f)+.12f*std::sin(F_PI*phase)+.06f*mGust.x;
    return l;
}
F32 Hud::foxY() const
{
    const F32 home=unit(mFoxy.home.x);
    return mixed(low()-26.f,ribbonY()-8.f,home)-llmax(0.f,mFoxy.hop.x)-70.f*std::sin(home*F_PI)+(1.f-unit(mStage.x))*260.f*home;
}
F32 Hud::uncovered(F32 x,F32 y) const
{
    const Spot at=hand();
    const F32 dx=right()-at.x,dy=-at.y,l=std::hypot(dx,dy);
    if(l<3.f)return -999.f;
    return ((x-.5f*(right()+at.x))*dx+(y-.5f*at.y)*dy)/l;
}

// ---------------------------------------------------------------- where everything is
void Hud::layout()
{
    mBox.fill(LLRect());
    const auto on=[&](F32 x0,F32 y0,F32 k,F32 x,F32 y,F32 w,F32 h){return LLRect(ll_round(x0+x*k),mH-ll_round(y0+y*k),ll_round(x0+(x+w)*k),mH-ll_round(y0+(y+h)*k));};
    const auto box=[&](F32 x,F32 y,F32 w,F32 h){return on(0.f,0.f,mK,x,y,w,h);};
    const auto middle=[&](F32 x,F32 y,F32 w,F32 h){return box(x-.5f*w,y-.5f*h,w,h);};
    // The journal is as large as it can be and still be turned.
    mBookK=llclamp(llmin(mK,(mW-24.f)/700.f,(mH-24.f)/404.f),.5f,1.5f);
    mBookX=.5f*(mW-700.f*mBookK);mBookY=.47f*(mH-404.f*mBookK);
    // The settings have a size of their own: see SignatureSize::Line.
    {
        constexpr F32 across=356.f,each=31.f,high=122.f+each*(Count-Choice)+20.f;
        const F32 p=llclamp(mSize.sheet>0.f?mSize.sheet:mK,.5f,1.5f),u=mUnit=llclamp(llmin(p,(mH-60.f)/high),.60f,1.25f);
        mPanelW=across;mPanelH=high;
        mPanelX=llclamp((cx()+172.f)*mK-.5f*across*u,8.f,llmax(8.f,mW-across*u-8.f));
        mPanelY=llclamp(120.f*mK,42.f*u,llmax(42.f*u,mH-high*u-10.f));
        mSize.run(mPanelX+136.f*u,mPanelX+(across-78.f)*u);
        if(mSettings && usable())
        {
            mBox[Close]=on(mPanelX,mPanelY,u,across-44.f,12.f,30.f,30.f);
            for(S32 i=0;i<Count-Choice;++i)mBox[Choice+i]=on(mPanelX,mPanelY,u,14.f,122.f+each*i,across-28.f,each-1.f);
        }
    }
    if(!usable() || mSettings || mTrip.on || mArriving){}
    else if(mQuiet)mBox[Wake]=box(cx()-110.f,0.f,220.f,34.f);
    else if(mPeel)
    {
        F32 size=0.f,turn=0.f;
        for(S32 i=0;i<mCards;++i)
            if(const Spot c=card(i,size,turn);mCardUp[i].x>.5f && uncovered(c.x,c.y)>60.f)mBox[Card+i]=middle(c.x,c.y+8.f,206.f,232.f);
        mBox[Shut]=box(0.f,0.f,right(),low());
    }
    else if(mPage==Page::Fold)
    {
        const Spot t=tab();
        for(S32 i=0;i<mChoices;++i){const Spot s=slip(i);mBox[Slip+i]=middle(s.x,s.y,248.f,66.f);}
        mBox[Quick]=middle(t.x,t.y,168.f,50.f);
    }
    else if(book())
    {
        const auto at=[&](F32 x,F32 y,F32 w,F32 h){return on(mBookX,mBookY,mBookK,x,y,w,h);};
        constexpr F32 X=384.f,W=282.f;
        const bool letter=mPage==Page::Letter,passport=mPage==Page::Stamps,trail=mPage==Page::Trail;
        mBox[Close]=at(646.f,20.f,32.f,32.f);
        mBox[Primary]=at(X,282.f,W,38.f);
        const bool two=!((trail || passport || letter) && mRoute.empty()),reset=!(passport && mRoute.empty());
        if(reset)mBox[Secondary]=at(X,326.f,two?.5f*W-4.f:W,36.f);
        if(two)mBox[Tertiary]=at(X+.5f*W+4.f,326.f,.5f*W-4.f,36.f);
        if(trail)
        {
            const bool guide=mDone<S32(mRoute.size()),more=mDone<stops;
            if(more)mBox[Shuffle]=at(34.f,320.f,guide?137.f:W,38.f);
            if(guide)mBox[Guide]=at(more?179.f:34.f,320.f,more?137.f:W,38.f);
            for(S32 i=mDone;i<llmin(stops,S32(mRoute.size())+1);++i)
            {
                const bool filled=i<S32(mRoute.size());
                mBox[Row+i]=at(X,72.f+56.f*i,filled?W-40.f:W,48.f);
                if(filled)mBox[Unpin+i]=at(X+W-34.f,72.f+56.f*i,34.f,48.f);
            }
        }
        else if(picker())
        {
            const S32 length=S32(mMatches.size());
            for(S32 i=0;i<lines && i+mFirst<length;++i)mBox[Row+i]=at(X,100.f+29.f*i,W,27.f);
            if(mFirst>0)mBox[Prev]=at(84.f,320.f,42.f,36.f);
            if(mFirst+lines<length)mBox[Next]=at(224.f,320.f,42.f,36.f);
        }
        const LLRect field=picker()?at(X,62.f,W-44.f,31.f):at(X,88.f,W,34.f);
        if(mWrite && mEditor->getRect()!=field)mEditor->setShape(field);
    }
    else
    {
        if(corner())mBox[Ear]=box(right()-76.f,0.f,76.f,76.f);
        if(mTop.x>.5f)
        {
            mBox[Me]=box(8.f,8.f,268.f,34.f);mBox[Wallet]=box(62.f,43.f,190.f,24.f);
            mBox[Clock]=box(right()-292.f,8.f,206.f,56.f);
            mBox[Find]=middle(cx()-172.f,44.f,46.f,46.f);mBox[Gear]=middle(cx()+172.f,44.f,46.f,46.f);
            mBox[Place]=box(cx()-120.f,0.f,240.f,74.f);
            for(S32 i=0;i<2;++i){const Spot l=lamp(i);mBox[Talk+i]=middle(l.x,l.y,60.f,96.f);}
        }
        if(mFan.x>.8f)for(S32 i=0;i<5;++i)
            if(turnOf(i)>=.5f)mBox[Leaf+(mReverse?5:0)+i]=box(0.f,fanY()+(i-2.5f)*Stride,FanW-14.f+(2.f-std::abs(i-2.f))*8.f+14.f,Stride);
        if(mTags.x>.5f){const F32 y=hingeY();mBox[Hinge]=box(0.f,y-20.f,97.f,40.f);mBox[Flip]=box(98.f,y-20.f,126.f,40.f);}
        if(mStage.x>.5f)
        {
            const Spot t=tab();
            mBox[Quick]=box(t.x-84.f,t.y-86.f,168.f,110.f);
            mBox[Trail]=middle(stageX(),ribbonY()+2.f,338.f,58.f);
            mBox[Post]=box(stageX()-146.f,ribbonY()+32.f,145.f,40.f);mBox[Album]=box(stageX()+1.f,ribbonY()+32.f,145.f,40.f);
        }
        mBox[Pet]=box(mFoxy.x-74.f,foxY()-146.f,148.f,146.f);
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButton[i];if(!b)continue;
        const bool shown_=!mBox[i].isEmpty();
        if(b->getVisible()!=shown_)b->setVisible(shown_);
        if(shown_ && b->getRect()!=mBox[i])b->setShape(mBox[i]);
    }
    const bool write=mWrite && book() && !mSettings && usable() && mBook.x>.96f;
    if(mEditor->getVisible()!=write)mEditor->setVisible(write);
}
S32 Hud::hit(S32 x,S32 y) const
{
    const auto at=[&](S32 i){return !mBox[i].isEmpty() && mBox[i].pointInRect(x,y);};
    if(mSettings)
    {
        if(at(Close))return Close;
        for(S32 i=Choice;i<Count;++i)if(at(i))return i;
        return None;
    }
    if(!usable() || mTrip.on || mArriving)return None;
    const F32 px=x/mK,py=(mH-y)/mK;
    if(mQuiet)return at(Wake)?S32(Wake):S32(None);
    if(mPeel)
    {
        for(S32 i=0;i<mCards;++i)if(at(Card+i))return Card+i;
        return uncovered(px,py)<0.f?S32(Shut):S32(None);
    }
    if(mPage==Page::Fold)
    {
        for(S32 i=0;i<mChoices;++i)if(at(Slip+i))return Slip+i;
        return at(Quick)?S32(Quick):S32(None);
    }
    if(book())
    {
        for(S32 i=Close;i<Shut;++i)if(at(i))return i;
        return None;
    }
    if(at(Ear) && right()-px+py<104.f)return Ear;
    for(const S32 i:{S32(Find),S32(Gear),S32(Talk),S32(Bell),S32(Place),S32(Wallet),S32(Me),S32(Clock),S32(Hinge),S32(Flip),S32(Quick),S32(Post),S32(Album)})if(at(i))return i;
    if(at(Trail) && std::abs(py-ribbonY()-2.f)<24.f)return Trail;
    if(at(Pet))return Pet;
    for(S32 i=Leaf;i<Hinge;++i)if(at(i))return i;
    // The little stage opens the trails too, as it always did.
    if(mStage.x>.5f && std::abs(px-stageX())<148.f && py>ribbonY()-160.f && py<ribbonY())return Trail;
    return None;
}
// Paper lies over the world: a click on it is not for what is behind.
bool Hud::body(F32 x,F32 y) const
{
    if(mTop.x>.5f && ((y<72.f && (x<284.f || (x>right()-292.f && x<right()-80.f))) || (std::abs(x-cx())<200.f && y<84.f)))return true;
    if(mFan.x>.5f && x<FanW && std::abs(y-fanY())<2.5f*Stride)return true;
    return mStage.x>.5f && std::abs(x-stageX())<152.f && y>ribbonY()-180.f;
}
void Hud::letGo()
{
    stopVoice();
    if(mGrab!=Nothing && !mPeel){mHandX.to=right();mHandY.to=0.f;}
    mDown=None;mGrab=Nothing;mSlide=mHolding=mTurning=false;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}
void Hud::onMouseCaptureLost()
{
    mDown=None;mGrab=Nothing;mSlide=mHolding=mTurning=false;
    stopVoice();
    LLPanel::onMouseCaptureLost();
}

// ---------------------------------------------------------------- the fan
void Hud::flipFan(bool audible)
{
    if(mMotion && mT-mTurned<.7f && audible)return;
    if(mFan.to<.5f)mFanned=true;
    mReverse=!mReverse;mTurned=mMotion?mT:-9.f;
    mGust.hit(4.f);
    if(audible)sound("fan",mReverse?1:0);
    if(audible && mMotion)for(S32 i=0;i<5;++i)mLater.in(mT,.10f+.065f*i,[this,i]{sound("focus",i+(mReverse?5:0));});
    layout();
}
void Hud::foldFan(bool open_)
{
    mFanned=open_;
    sound("fan",open_?0:1);
    mLater.in(mT,.05f,[this,open_]{sound(open_?"unfold":"fold");});
}
void Hud::quiet(bool on)
{
    if(mQuiet==on)return;
    if(on){if(mPeel)unpeel(true);if(mPage!=Page::World)turn(Page::World);}
    mQuiet=on;
    sound(on?"sleep":"wake");
    if(on)hint("Folded away · Press the crane at the top to bring everything back",4.f);
    else mCome=mT-.2f;
}

// ---------------------------------------------------------------- the fox
void Hud::burst(F32 x,F32 y,S32 count)
{
    if(!mMotion)return;
    for(S32 i=0;i<count && mBits.size()<90;++i)
    {
        const F32 a=any(0.f,F_TWO_PI),s=any(70.f,230.f);
        mBits.push_back({x,y,std::cos(a)*s,std::sin(a)*s-120.f,any(0.f,F_TWO_PI),any(-6.f,6.f),mT,any(.8f,1.5f),any(11.f,20.f),i%3!=0});
    }
}
void Hud::wind(F32 x,F32 y,F32 strong)
{
    for(auto& p:mPetals)
    {
        const F32 d=apart(x,y,p.x,p.y);
        if(d>=260.f)continue;
        const F32 f=(1.f-d/260.f)*strong;
        p.vx+=420.f*f*(p.x-x)/(d+20.f)+.12f*strong*mPaceX;p.vy+=420.f*f*(p.y-y)/(d+20.f)+.10f*strong*mPaceY;
    }
}
void Hud::foxTo(F32 x,std::function<void()> then)
{
    mFoxy.to=x;mFoxy.then=std::move(then);mFoxy.asleep=false;mFoxy.idle=0.f;
    if(!mMotion)mFoxy.x=x;
}
void Hud::foxHome()
{
    foxTo(stageX(),[this]
    {
        mFoxy.home.to=1.f;sound("pop",5);
        mLater.in(mT,.3f,[this]{mFoxy.happy=mT+1.4f;burst(stageX(),ribbonY()-90.f,6);sound("yip",3);});
    });
}
void Hud::pet()
{
    auto& f=mFoxy;
    ++f.petted;f.happy=mT+1.7f;f.asleep=false;f.idle=0.f;f.hop.hit(170.f);
    sound("yip",f.petted%4);
    burst(f.x,foxY()-90.f,8);
    if(f.petted%3 || !mMotion || f.home.to<.5f)return;
    // It can leave its theatre.
    mLater.in(mT,.5f,[this]
    {
        if(away() || mFoxy.home.to<.5f)return;
        mFoxy.home.to=0.f;mFoxy.hop.hit(150.f);sound("yip",1);burst(stageX(),ribbonY()-60.f,7);
        mLater.in(mT,.4f,[this]
        {
            foxTo(.263f*right(),[this]
            {
                mFoxy.happy=mT+1.f;sound("yip",2);
                mLater.in(mT,1.f,[this]{foxHome();});
            });
        });
    });
}
void Hud::fox(F32 dt)
{
    auto& f=mFoxy;
    if(f.home.to>.5f && !f.flies)f.to=stageX();
    const F32 d=f.to-f.x;
    const bool runs=mMotion && std::abs(d)>8.f;
    if(mMotion && f.flies && mTrip.on)
    {
        // It keeps up with the plane, on the spot.
        f.v+=(llclamp(3.4f*d,-640.f,640.f)-f.v)*(1.f-std::exp(-7.f*dt));
        f.dir=1.f;f.idle=0.f;
        f.frame=std::fmod(f.frame+520.f*dt/34.f,800.f);
    }
    else if(runs)
    {
        f.dir=d>0.f?1.f:-1.f;
        f.v+=(f.dir*llclamp(3.4f*std::abs(d),140.f,640.f)-f.v)*(1.f-std::exp(-7.f*dt));
        const F32 was=f.frame;
        f.frame+=std::abs(f.v)*dt/34.f;
        if(std::floor(f.frame/4.f)!=std::floor(was/4.f))sound("paw",S32(f.frame/4.f)%3);
        if(f.frame>800.f)f.frame-=800.f;
        f.idle=0.f;
    }
    else
    {
        if(std::abs(f.v)>30.f)f.squash.hit(-3.f);
        f.v*=std::exp(-14.f*dt);
        if(!mMotion){f.x=f.to;f.v=0.f;}
        if(f.then){const auto then=std::exchange(f.then,nullptr);then();}
        f.idle+=dt;
    }
    f.x+=f.v*dt;
    for(auto* s:{&f.hop,&f.squash,&f.home})s->go(dt,mMotion);
    if(runs || !mMotion || mTrip.on)return;
    const bool close=!mCovered && apart(mPointX,mPointY,f.x,foxY()-60.f)<150.f;
    if(close && f.asleep){f.asleep=false;f.idle=0.f;f.look=mT+1.4f;sound("yip",0);}
    else if(close)f.idle=llmin(f.idle,7.f);
    if(f.asleep)return;
    if(f.idle>17.f && mPage!=Page::Fold && !mPeel)f.asleep=true;
    else if(f.idle>8.f && mT-f.howl>40.f && !away() && !LLEnvironment::instance().getIsSunUp()){f.howl=mT;sound("howl");}
}
// Petals, sparks and paper planes.
void Hud::air(F32 dt)
{
    if(!mMotion || !setting("AeloPapercraftPetals"))mPetals.clear();
    else if(mPetals.empty())
        for(S32 i=0;i<22;++i)mPetals.push_back({any(0.f,right()),any(0.f,low()),any(.5f,1.25f),any(0.f,F_TWO_PI),any(0.f,F_TWO_PI),any(14.f,30.f)});
    for(auto& p:mPetals)
    {
        p.p+=1.7f*dt;p.q+=1.1f*dt;
        if(p.p>F_TWO_PI*8.f)p.p-=F_TWO_PI*8.f;
        if(p.q>F_TWO_PI*8.f)p.q-=F_TWO_PI*8.f;
        const F32 slow=std::exp(-1.4f*dt);
        p.vx*=slow;p.vy*=slow;
        p.x+=(.8f*p.v+16.f*std::sin(p.p)+p.vx-(mTrip.on?.9f*mPace:0.f))*dt*p.z;
        p.y+=(p.v+9.f*std::cos(p.q)+p.vy)*dt*p.z;
        if(p.x>right()+30.f)p.x=-30.f;
        if(p.x<-40.f)p.x=right()+30.f;
        if(p.y>low()+30.f){p.y=-30.f;p.x=any(0.f,right());}
        if(p.y<-50.f)p.y=low();
    }
    for(auto& b:mBits)
    {
        b.vy+=240.f*dt;b.vx*=std::exp(-1.6f*dt);
        b.x+=b.vx*dt;b.y+=b.vy*dt;b.r+=b.w*dt;
    }
    mBits.erase(std::remove_if(mBits.begin(),mBits.end(),[&](const Bit& b){return mT-b.t>b.lasts;}),mBits.end());
    for(size_t i=0;i<mGliders.size();)
    {
        const auto g=mGliders[i];
        if(mMotion && mT-g.t<g.lasts){++i;continue;}
        mGliders.erase(mGliders.begin()+S32(i));
        // It unfolds again where it lands.
        if(g.toy>=0){auto& t=mToy[g.toy];t.away=false;t.pop.x=.2f;t.pop.to=1.f;t.up.hit(5.f);sound("focus",g.toy);}
    }
}

// ---------------------------------------------------------------- what is going on
void Hud::read()
{
    if(mNow<mReadAt)return;
    mReadAt=mNow+1.;
    mFps=ll_round(F32(LLTrace::get_frame_recording().getPeriodMeanPerSec(LLStatViewer::FPS)));
    LLAvatarName avatar;
    mName=owner() && LLAvatarNameCache::get(gAgentID,&avatar)?avatar.getDisplayName():"My profile";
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
}
// The artwork stays out. Whoever asked for it to step back gets that.
void Hud::rest(const LLCoordGL& mouse,bool covered,F32 dt)
{
    const F32 x=mPointX,y=mPointY;
    const bool here=mFocused && !covered && mouse.mX>=0 && mouse.mY>=0 && mouse.mX<=mW && mouse.mY<=mH;
    const bool keep=!SignatureRest::allowed() || overlayOpen() || mHolding || mTurning || mSettings;
    const bool top=here && y<(mTop.x>.5f?96.f:7.f);
    const bool stage=here && ((mStage.x>.5f && x>stageX()-340.f && y>low()-300.f) || (x>right()-330.f && y>low()-8.f));
    const bool hand=here && ((mFan.x>.5f && x<FanW+40.f && std::abs(y-fanY())<Stride*2.5f+70.f) || x<5.f || (mTags.x>.5f && x<230.f && std::abs(y-hingeY())<26.f));
    mSky.step(top,keep || mVoice,mNow,dt,mMotion);
    mFox.step(stage,keep || mGuiding.notNull(),mNow,dt,mMotion,1.5f);
    if(mPalm.step(hand,keep,mNow,dt,mMotion,1.5f) && mFanned)sound("wake");
}
// A letter folds itself into a crane and flies to the box under the fox.
void Hud::mail()
{
    if(!mMotion || away() || mStage.x<.5f){sound("bell");mLamp[1].swing.hit(3.f);return;}
    mPostAt=mT;sound("fold");
    mLater.in(mT,.12f,[this]{sound("fly",0);});
    mLater.in(mT,1.75f,[this]{mFoxy.asleep=false;mFoxy.look=mT+1.f;mFoxy.hop.hit(150.f);});
    mLater.in(mT,1.95f,[this]
    {
        auto& toy=mToy[4];
        toy.up.hit(7.f);toy.tilt.hit(5.f);
        mLamp[1].swing.hit(3.f);mFoxy.happy=mT+1.5f;
        sound("yip",1);sound("graze",3);burst(stageX()-60.f,low()-60.f,9);
    });
}
void Hud::paid(S32 change)
{
    mMoney=(change>0?"+":"-")+News::grouped(std::abs(change));
    if(change<0 || !mMotion || away()){mPaidAt=mT;sound(change>0?"pay":"fly",1);return;}
    // A crane brings it.
    mCrane=mT;sound("fly",1);
    mLater.in(mT,1.75f,[this]{mPaidAt=mT;mGust.hit(2.f);sound("pay");burst(150.f,70.f,6);});
}

// ---------------------------------------------------------------- behind the page
bool Hud::corner() const {return mMotion && setting("AeloPapercraftWorld") && AeloTrio::active(AeloTrio::PAPERCRAFT);}
void Hud::peel()
{
    if(mTrip.on || mArriving)return;
    const bool before=mPeel;
    if(mPage!=Page::World)turn(Page::World);
    mPeel=true;mSettings=false;
    mHandX.w=mHandY.w=6.2f;
    // Far enough that every card stands clear of the fold.
    mHandX.to=150.f*right()/WIDE;mHandY.to=low()-10.f;
    if(before)return;
    sound("peel");
    mCards=gather(mCard);mHere=mAsked=-1;mConfirm=0.;
    if(auto* parcels=LLViewerParcelMgr::getInstance();gAgent.getRegion())for(S32 i=0;i<mCards;++i)
    {
        LLVector3d at;
        auto* mark=gLandmarkList.getAsset(mCard[i].asset);
        if(mark && mark->getGlobalPos(at) && LLWorld::getInstance()->getRegionFromPosGlobal(at)==gAgent.getRegion() && parcels->inAgentParcel(at)){mHere=i;break;}
    }
    for(S32 i=0;i<bookmarks;++i)
    {
        mCardUp[i].snap(0.f);mCardOver[i].snap(0.f);
        if(i<mCards)mLater.in(mT,.28f+.09f*i,[this,i]{if(mPeel){mCardUp[i].to=1.f;sound("pop",i);}});
    }
}
void Hud::unpeel(bool fast)
{
    if(!fast && (mPeel || mGrab!=Nothing))sound("curl");
    if(mPeel)mCome=mT-.2f;
    mPeel=false;mAsked=-1;
    mHandX.w=mHandY.w=fast?13.f:9.f;
    mHandX.to=right();mHandY.to=0.f;
    for(auto& s:mCardUp)s.to=0.f;
}

// ---------------------------------------------------------------- coming and going
void Hud::sleep()
{
    letGo();
    AeloTrio::stop();AeloTrioHum::stop();
    stopGuide();mPending.setNull();turn(Page::World);
    mNews.forget();mLater.clear();mPetals.clear();mBits.clear();mGliders.clear();
    mSettings=mQuiet=mPeel=mGone=mArriving=mReverse=false;mFanned=true;
    mHot=None;mNotices=mCards=0;mHere=mAsked=-1;
    mLast=mUntil=mReadAt=0.;mNote.clear();mMoney.clear();
    mT=mFade=mFlash=mScroll=mPace=mAge=0.f;mTurned=mPageAt=mRub=-9.f;mCome=0.f;mCrane=mPostAt=mPaidAt=mStamped=-99.f;
    mTrip=Trip();mFoxy=Fox();
    for(auto& t:mToy)t=Toy();
    for(auto& l:mLamp)l=Lamp();
    for(auto& s:mHover)s.snap(0.f);
    for(auto& s:mCardUp)s.snap(0.f);
    for(auto* s:{&mFan,&mStage,&mTop,&mGust,&mTags,&mTalk,&mMouth,&mFold,&mBook})s->snap(0.f);
    mHandX.snap(right());mHandY.snap(0.f);
    mSky.reset();mFox.reset();mPalm.reset();mArrival.reset();mTold=SignatureRest::Note();
    mWho.setNull();mLogin.setNull();
    for(auto* button:mButton)if(button)button->setVisible(false);
}
// Mouselook and the camera show the world as it is.
bool Hud::pauseForMode()
{
    letGo();
    if(mTrip.on)finishTrip();
    if(mPeel)unpeel(true);
    if(mPage!=Page::World)turn(Page::World);
    mHandX.snap(right());mHandY.snap(0.f);
    AeloTrio::stop();AeloTrioHum::stop();
    mBits.clear();mGliders.clear();
    mLast=0.;mSettings=false;mMouth.snap(0.f);mFade=0.f;
    return true;
}
// Your screen flies in as a paper plane and opens on the world.
void Hud::begin()
{
    mArriving=false;
    if(mMotion && setting("AeloPapercraftFlight") && !mGone)
    {
        mTrip=Trip();
        mTrip.on=mTrip.first=mTrip.landed=true;mTrip.t=FOLD+.2f;mTrip.mixed_=1.f;
        mFade=1.f;
        mHandX.snap(right());mHandY.snap(0.f);
        sound("arrive");
        return;
    }
    mFoxy.x=mFoxy.to=stageX();mFoxy.home.snap(1.f);
    if(mMotion)sound("arrive");
    assemble();
}
void Hud::leave()
{
    if(mArriving)begin();
    letGo();mSettings=false;
    if(mPage!=Page::World)turn(Page::World);
    mArrival.age=SignatureRest::Arrival::stay;
    // On the way in, another way out: it folds again from where it is.
    const bool again=mTrip.on;
    unpeel(true);
    if(!mMotion || !setting("AeloPapercraftFlight") || AeloTrio::ready(AeloTrio::PAPERCRAFT)!=AeloTrio::Ready::Yes)
    {
        mTrip=Trip();
        if(mMotion)sound("travel");
        return;
    }
    if(again && !mTrip.opening){mTrip.landed=false;mTrip.rate=1.f;return;}
    mTrip=Trip();
    mTrip.on=true;mTrip.t=lifted()>.05f?-.42f:-.10f;
    AeloTrio::hold();
    mBits.clear();mGliders.clear();mFoxy.asleep=false;mFoxy.then=nullptr;
    sound("flight");
}
void Hud::come()
{
    mReadAt=0.;mNews.at=0.;mNews.read(mNow,mFocused);read();
    mArrival.look=0.;
    if(mTrip.on){mTrip.landed=true;return;}
    AeloTrio::letGo();
    mFade=mMotion?.6f:1.f;
    sound("arrive");
    if(mMotion){mStage.snap(0.f);mTop.snap(0.f);mFan.snap(0.f);assemble();}
}
void Hud::finishTrip()
{
    mTrip=Trip();
    AeloTrio::letGo();
    mHandX.snap(right());mHandY.snap(0.f);
    mScroll=mPace=0.f;
    mFoxy.flies=false;mFoxy.then=nullptr;mFoxy.v=0.f;mFoxy.home.snap(0.f);mFoxy.x=mFoxy.to=.475f*right();
    mStage.snap(0.f);mTop.snap(0.f);mFan.snap(0.f);mTags.snap(0.f);
    sound("pop",0);
    assemble();
}
// The pieces come back one after another.
void Hud::assemble()
{
    mCome=mT;mReverse=false;mTurned=-9.f;
    mLater.in(mT,.2f,[this]{if(!away())sound("unfold");});
    mLater.in(mT,.35f,[this]{if(!away())sound("fan",0);});
    for(S32 i=0;i<10;++i)
    {
        mToy[i].pop.snap(mMotion?0.f:1.f);
        mLater.in(mT,.67f+.08f*(i%5),[this,i]{mToy[i].pop.to=1.f;if(i<5 && !away())sound("pop",i);});
    }
    mLater.in(mT,.55f,[this]{for(auto& l:mLamp)l.swing.hit(any(-3.f,3.f));if(!away())sound("lantern");});
    if(mFoxy.home.to<.5f)mLater.in(mT,.5f,[this]{if(!mTrip.on)foxHome();});
}
void Hud::trip(F32 dt)
{
    auto& f=mTrip;
    if(!f.on)return;
    // Nothing to show it with: the usual sign for travelling does it.
    if(!mMotion || AeloTrio::ready(AeloTrio::PAPERCRAFT)!=AeloTrio::Ready::Yes){finishTrip();return;}
    // Once you are there, nobody wants to wait.
    if(f.landed && !f.first && f.rate<1.5f && !f.opening)f.rate=1.5f;
    if(f.opening)f.rate=1.f;
    dt*=f.rate;
    const F32 was=f.t;
    f.t+=dt;
    const auto passed=[&](F32 at){return was<at && f.t>=at;};
    if(f.t<0.f)return;
    static constexpr F32 creases[]={.24f,.52f,.92f,1.18f,1.55f};
    for(S32 i=0;i<5;++i)if(passed(creases[i]))sound("fold");
    if(passed(FOLD+.05f) || (f.first && !mFoxy.flies))
    {
        // It runs after its own screen.
        mFoxy.home.snap(0.f);mFoxy.x=-160.f;mFoxy.to=.475f*right();mFoxy.v=520.f;mFoxy.flies=true;mFoxy.asleep=false;
    }
    if(f.t<FOLD)return;
    // It loops the loop once in a while, until the place is there.
    if(f.trick>=0.f){f.trick+=dt;if(f.trick>1.25f){f.trick=-1.f;f.lap=0.f;}}
    else if(!f.opening)
    {
        f.lap+=dt;
        if(f.lap>(f.looped?5.f:.75f) && !f.landed){f.trick=0.f;f.looped=true;sound("fly",0);}
    }
    if(f.landed)
    {
        f.quietFor+=dt;
        if(f.quietFor>.25f)f.mixed_=llmin(1.f,f.mixed_+dt/.6f);
    }
    if(!f.opening && f.landed && f.t>=FOLD+1.f && f.mixed_>=1.f && f.trick<0.f)
    {
        f.opening=true;f.open=0.f;mFoxy.to=right()+300.f;
        for(const F32 at:{.3f,.75f,1.2f})mLater.in(mT,at,[this]{if(mTrip.on)sound("unfold");});
    }
    if(f.opening && (f.open+=dt)>=OPEN)finishTrip();
}
Hud::Pose Hud::pose() const
{
    Pose o;
    const F32 u=llmax(0.f,mTrip.t),p=mTrip.opening?1.f-unit(mTrip.open/OPEN):unit(u/FOLD),fl=ramp(.55f,1.f,p),q=llmax(0.f,mTrip.trick);
    o.p=p;
    o.a[0]=ramp(.10f,.42f,p);o.a[1]=ramp(.38f,.70f,p);o.a[2]=ramp(.66f,.94f,p);
    o.z=ramp(.02f,.34f,p)*760.f+ramp(.58f,1.f,p)*3300.f;
    o.x=(60.f*std::sin(1.7f*u)-60.f)*fl;
    o.y=(-150.f+110.f*std::sin(2.6f*u)-420.f*std::sin(unit((q-.15f)/1.1f)*F_PI))*fl;
    o.roll=(1.02f+.12f*std::sin(2.1f*u))*fl+ramp(.2f,1.2f,q)*F_TWO_PI;
    o.yaw=(-.42f+.10f*std::sin(1.3f*u))*fl;
    o.pitch=(-.16f+.10f*std::cos(2.6f*u)-.24f*std::sin(unit(q/1.1f)*F_TWO_PI))*fl;
    return o;
}
// Each piece of the sheet stays flat, so a pixel finds its place on the paper
// with three lines of numbers: the inverse of the way the piece is thrown on
// the screen.
void Hud::folds(AeloTrio::Show& s,const Pose& at) const
{
    struct V {F32 x,y,z;};
    const F32 cr=std::cos(at.roll),sr=std::sin(at.roll),cy=std::cos(at.yaw),sy=std::sin(at.yaw),cp=std::cos(at.pitch),sp=std::sin(at.pitch);
    const F32 flat=llmax(at.a[0],at.a[1],at.a[2],llmin(1.f,at.z/900.f));
    const auto placed=[&](const Art::Piece& p,const Spot& uv)
    {
        // Paper has a thickness: what is folded over lies on top of the rest.
        constexpr F32 thick=1.2f;
        F32 x=uv.x,y=uv.y,h=0.f;
        for(S32 k=0;k<p.folds;++k)
        {
            const auto& f=p.fold[k];
            const F32 an=at.a[f.step]*F_PI,c=std::cos(an),n=std::sin(an),e=(x-799.f)*f.x+y*f.y,axis=(f.step?1.5f:.5f)*thick,e2=e*c-(h-axis)*n;
            h=e*n+(h-axis)*c+axis;x+=(e2-e)*f.x;y+=(e2-e)*f.y;
        }
        if(at.a[2]>0.f)
        {
            const F32 f=1.42f*at.a[2],d=.20f*at.a[2],ay=std::abs(y);
            if(ay>=KEEL-.0001f){y=p.side*(KEEL*std::cos(f)+(ay-KEEL)*std::cos(d)-h*std::sin(d));h=h*std::cos(d)+(ay-KEEL)*std::sin(d);}
            else{y=p.side*(ay*std::cos(f)-h*std::sin(f));h=h*std::cos(f)-(KEEL-ay)*std::sin(f);}
        }
        const F32 z=-h,y1=y*cr-z*sr,z1=y*sr+z*cr,x2=x*cy+z1*sy,z2=z1*cy-x*sy;
        return V{x2*cp-y1*sp+at.x,x2*sp+y1*cp+at.y,z2+at.z};
    };
    for(S32 i=0;i<Art::PIECES;++i)
    {
        const auto& p=Art::SHEET[i];
        const S32 to=8+3*i;
        s.set(to+2,0.f,0.f,0.f,0.f);
        const V a=placed(p,p.at[0]),b=placed(p,p.at[1]),c=placed(p,p.at[2]);
        const F32 u1=p.at[1].x-p.at[0].x,v1=p.at[1].y-p.at[0].y,u2=p.at[2].x-p.at[0].x,v2=p.at[2].y-p.at[0].y,area=u1*v2-u2*v1;
        if(std::abs(area)<1.f)continue;
        const V e1{b.x-a.x,b.y-a.y,b.z-a.z},e2{c.x-a.x,c.y-a.y,c.z-a.z};
        const V U{(e1.x*v2-e2.x*v1)/area,(e1.y*v2-e2.y*v1)/area,(e1.z*v2-e2.z*v1)/area},W{(e2.x*u1-e1.x*u2)/area,(e2.y*u1-e1.y*u2)/area,(e2.z*u1-e1.z*u2)/area};
        const V O{a.x-U.x*p.at[0].x-W.x*p.at[0].y,a.y-U.y*p.at[0].x-W.y*p.at[0].y,a.z-U.z*p.at[0].x-W.z*p.at[0].y};
        const F32 m[3][3]={{U.x,W.x,O.x},{U.y,W.y,O.y},{U.z/FOCAL,W.z/FOCAL,1.f+O.z/FOCAL}};
        const F32 c0=m[1][1]*m[2][2]-m[1][2]*m[2][1],c1=m[1][2]*m[2][0]-m[1][0]*m[2][2],c2=m[1][0]*m[2][1]-m[1][1]*m[2][0];
        const F32 det=m[0][0]*c0+m[0][1]*c1+m[0][2]*c2;
        if(std::abs(det)<.002f)continue; // seen from the edge
        const F32 k=1.f/det;
        V n{e1.y*e2.z-e1.z*e2.y,e1.z*e2.x-e1.x*e2.z,e1.x*e2.y-e1.y*e2.x};
        const F32 l=llmax(.0001f,std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z))*(n.z>0.f?-1.f:1.f);
        const F32 light=mixed(1.f,.50f+.72f*llmax(0.f,(-.38f*n.x-.62f*n.y-.68f*n.z)/l),flat);
        s.set(to,c0*k,(m[0][2]*m[2][1]-m[0][1]*m[2][2])*k,(m[0][1]*m[1][2]-m[0][2]*m[1][1])*k,light);
        s.set(to+1,c1*k,(m[0][0]*m[2][2]-m[0][2]*m[2][0])*k,(m[0][2]*m[1][0]-m[0][0]*m[1][2])*k,det>0.f?1.f:0.f);
        s.set(to+2,c2*k,(m[0][1]*m[2][0]-m[0][0]*m[2][1])*k,(m[0][0]*m[1][1]-m[0][1]*m[1][0])*k,1.f);
    }
}

// ---------------------------------------------------------------- the screen itself
void Hud::world()
{
    const bool lift=setting("AeloPapercraftWorld") && !mQuiet;
    if(!mMotion || !usable() || !(lift || mTrip.on))
    {
        AeloTrio::stop();
        return;
    }
    // The picture of the place you leave is looked after from the moment you go.
    const bool kept=AeloTrio::held();
    AeloTrio::Show s;
    s.theme=AeloTrio::PAPERCRAFT;
    s.width=mW/mK;s.height=mH/mK;s.scale=mK;s.time=mT;
    s.soft=true;s.mips=s.trip=mTrip.on;
    const Spot held=hand();
    s.set(0,held.x,held.y,lifted());
    s.set(1,mScroll,mLeanX.x,mLeanY.x,mFlash);
    if(mTrip.on && mTrip.t>=0.f)
    {
        const auto p=pose();
        const F32 sx=right()/WIDE,sy=low()/HIGH,w=(FOCAL+p.z)/FOCAL;
        s.set(2,1.f,kept?mTrip.mixed_:1.f,llmax(p.a[0],p.a[1],p.a[2],llmin(1.f,p.z/900.f)));
        s.set(3,cx()+(p.x/w+30.f)*sx,.5f*low()+(p.y/w+mixed(60.f,190.f,ramp(.7f,1.f,p.p)))*sy,ramp(.75f,1.f,p.p));
        s.set(4,sx,sy,cx(),.5f*low());
        folds(s,p);
        s.used=8+3*Art::PIECES;
    }
    else
    {
        s.used=5;
        const F32 e=std::hypot(held.x-right(),held.y);
        // Only the small corner is different: the rest of the picture is left alone.
        if(e<150.f && !mTrip.on)
        {
            const F32 far_=1.5f*llmax(right()-held.x,held.y)+44.f;
            s.only(right()-far_,0.f,right(),far_);
        }
    }
    AeloTrio::show(s);
}
void Hud::hum() const
{
    const S32 air_=gSavedSettings.getS32("AeloPapercraftAir");
    const bool music=LLViewerMedia::getInstance()->isParcelAudioPlaying() && !setting("MuteMusic");
    // By itself it can be heard for a while after you came, and behind the page.
    const F32 k=lifted();
    const bool on=!mTrip.on && !mGone && (air_>1 || (air_==1 && !music && (mAge<90.f || k>.2f)));
    const bool sun=LLEnvironment::instance().getIsSunUp();
    const F32 gains[]={on?(sun?.42f:.14f)*(1.f-.85f*k):0.f,on?(k>.2f?.6f*k:0.f)+(sun?.0f:.34f)*(1.f-k):0.f};
    AeloTrioHum::play("papercraft",2,gains);
}

// ---------------------------------------------------------------- choosing
void Hud::floater(const char* name)
{
    if(std::string_view(name)=="places" && !places())return hint("Landmarks unavailable");
    if(mPage!=Page::World)turn(Page::World);
    LLFloaterReg::showInstance(name);
}
void Hud::go(S32 tool)
{
    if(!open(tool,mLaunch)){hint(std::string(TOOL_NAMES[tool])+" is unavailable now");sound("none");}
}
void Hud::press(S32 id)
{
    if(id<Hinge){auto& t=mToy[id];t.up.hit(9.f);t.tilt.hit(id%2?4.f:-4.f);sound("row",id%5);return;}
    mHover[id].hit(5.f);
    switch(id)
    {
        case Bell:sound("bell");mLamp[1].swing.hit(4.f);return;
        case Talk:sound("lantern");mLamp[0].swing.hit(3.f);return;
        case Find:case Gear:case Place:case Me:case Wallet:case Clock:sound("select",(id-Find)%5);return;
        default:return;
    }
}
void Hud::settings()
{
    if(!usable())return;
    if(mTrip.on || mArriving)return;
    mSettings=!mSettings;
    if(mSettings){if(mPeel)unpeel(true);if(mPage!=Page::World)turn(Page::World);if(mQuiet)quiet(false);}
    mMouth.to=mSettings?1.f:0.f;
    sound(mSettings?"open":"close");
    layout();
}
void Hud::activate(S32 id,bool keyed)
{
    if(mLogin!=gAgent.getSessionID() || !mFocused || !usable() || mTrip.on || mArriving)return;
    if(keyed)press(id);
    if(id<Hinge){if(tools[id]==ToolCount){if(mDirectory)mDirectory();}else go(tools[id]);return;}
    if(id>=Slip && id<Card)return followBookmark(id-Slip);
    if(id>=Card && id<Close)return chooseCard(id-Card);
    if(id==Close && mSettings)return settings();
    if(id>=Close && id<Shut)
    {
        // Another page of the same journal: the button that was pressed may be gone.
        if(book())bookAction(id);
        return;
    }
    switch(id)
    {
        case Hinge:foldFan(!mFanned);return;
        case Flip:flipFan();return;
        case Quick:quickFold();return;
        case Trail:openPage(Page::Trail);return;
        case Post:openPage(Page::Inbox);return;
        case Album:openPage(Page::Stamps);return;
        case Pet:pet();return;
        case Find:go(Search);return;
        case Gear:go(Settings);return;
        case Place:go(Places);return;
        case Me:go(Profile);return;
        case Wallet:LLBuyCurrencyHTML::openCurrencyFloater();return;
        case Clock:if(mDirectory)mDirectory();return;
        case Talk:if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;
        case Bell:LLFloaterReg::toggleInstance("notification_well_window");return;
        case Ear:peel();return;
        case Shut:unpeel();return;
        case Wake:quiet(false);return;
        case Quiet:settings();quiet(true);return;
        case Look:settings();LLFloaterReg::showInstance("aurexa_theme");return;
        case Air:
        {
            const S32 next=(gSavedSettings.getS32("AeloPapercraftAir")+1)%3;
            gSavedSettings.setS32("AeloPapercraftAir",next);
            sound("tick",1+next);
            return;
        }
        case Motion:case Sound:case Corner:case Flight:case Petals:
        {
            const char* key=keys[id-Motion];
            const bool on=!setting(key);
            if(!on)sound("off");
            gSavedSettings.setBOOL(key,on);
            if(on)sound("on");
            if(id==Sound && !on)AeloTrioHum::stop();
            return;
        }
        default:return;
    }
}

// ---------------------------------------------------------------- the pointer
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDown!=None || mGrab!=Nothing || mSlide || mHolding || mTurning)return true;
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
    // The whole screen is in the air. Once you are there, a click opens it at once.
    if(mTrip.on){if(mTrip.landed)finishTrip();return true;}
    const F32 px=x/mK,py=(mH-y)/mK;
    const auto take=[&]{AurexaAudio::reserveSignatureClick();gFocusMgr.setMouseCapture(this);mPressX=px;mPressY=py;mPulled=0.f;};
    if(book())
    {
        const LLRect sheet(ll_round(mBookX),mH-ll_round(mBookY),ll_round(mBookX+700.f*mBookK),mH-ll_round(mBookY+404.f*mBookK));
        if(!sheet.pointInRect(x,y)){openPage(Page::World);return true;}
        LLPanel::handleMouseDown(x,y,mask);
        return true;
    }
    if(mPage==Page::Fold && id<Slip){openPage(Page::World);return true;}
    if(id==None)
    {
        if(mPeel)return true;
        if(body(px,py))return true;
        wind(px,py,1.f);
        return LLPanel::handleMouseDown(x,y,mask);
    }
    take();
    switch(id)
    {
        case Ear:mGrab=TheEar;mHandX.w=mHandY.w=13.f;sound("curl");return true;
        case Shut:mGrab=ThePage;mStartX=mHandX.x;mStartY=mHandY.x;return true;
        case Quick:
            quickFold();
            if(mPage==Page::Fold){mHolding=true;mButton[Quick]->setFocus(true);}
            else gFocusMgr.setMouseCapture(nullptr);
            return true;
        case Flip:
            // Press to leave the other side showing. Held, it turns back on the leaf you let go on.
            if(!mFanned){foldFan(true);gFocusMgr.setMouseCapture(nullptr);return true;}
            mButton[Flip]->setFocus(true);
            flipFan();mTurning=true;
            return true;
        case Talk:
            mDown=id;press(id);
            if(LLVoiceClient::getInstance()->voiceEnabled())mVoice=mLaunch("speak",false);
            return true;
        default:mDown=id;sound("press");return true;
    }
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mSlide){letGo();return true;}
    const S32 over=hit(x,y);
    if(mTurning)
    {
        const bool moved=mPulled>8.f/mK;
        letGo();
        if(moved && over>=Leaf && over<Hinge)
        {
            const AeloAppearance::ScopedWindowOrigin origin(mBox[over]);
            press(over);activate(over);
            flipFan(false);
        }
        else if(moved && over!=Flip)flipFan();
        return true;
    }
    if(mHolding)
    {
        const F32 pulled=mPulled;
        letGo();
        if(over>=Slip && over<Card)followBookmark(over-Slip);
        else if(over!=Quick && pulled>40.f)openPage(Page::World);
        return true;
    }
    if(mGrab!=Nothing)
    {
        const bool page=mGrab==ThePage;
        const F32 far_=std::hypot(mHandX.to-right(),mHandY.to);
        const bool pressed=mPulled<8.f;
        mGrab=Nothing;letGo();
        if(page)pressed || far_<=620.f?unpeel():peel();
        else pressed || far_>330.f?peel():unpeel();
        return true;
    }
    if(mDown!=None)
    {
        const S32 id=mDown;
        const bool talked=mVoice;
        letGo();
        if(over==id && !talked)
        {
            const AeloAppearance::ScopedWindowOrigin origin(mBox[id]);
            if(id!=Talk)press(id);
            activate(id);
        }
        return true;
    }
    return LLPanel::handleMouseUp(x,y,mask) || mSettings || book() || mPeel;
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    const auto hand=[&](ECursorType c){getWindow()->setCursor(c);return true;};
    if(mSlide){mSize.slide(x);return hand(UI_CURSOR_HAND);}
    const F32 px=x/mK,py=(mH-y)/mK;
    if(mDown!=None || mGrab!=Nothing || mHolding || mTurning)mPulled=llmax(mPulled,apart(px,py,mPressX,mPressY));
    if(mGrab!=Nothing)
    {
        const F32 tx=mGrab==ThePage?mStartX+px-mPressX:llmin(px,right()-6.f),ty=mGrab==ThePage?mStartY+py-mPressY:llmax(py,6.f);
        mHandX.to=llclamp(tx,.094f*right(),right()-8.f);mHandY.to=llclamp(ty,8.f,1.2f*low());
        if(mPulled>8.f && std::hypot(mPaceX,mPaceY)>500.f && mT-mRub>.4f){mRub=mT;sound("rub",mRubbed++%2);}
        return hand(UI_CURSOR_HAND);
    }
    if(mDown!=None || mHolding || mTurning)return hand(UI_CURSOR_HAND);
    if(mTrip.on)return hand(UI_CURSOR_ARROW);
    const S32 id=hit(x,y);
    if(book())
    {
        const bool field=LLPanel::handleHover(x,y,mask);
        return id!=None?hand(UI_CURSOR_HAND):field || hand(UI_CURSOR_ARROW);
    }
    if(id!=None)return hand(UI_CURSOR_HAND);
    if(mPeel)return hand(UI_CURSOR_ARROW);
    return LLPanel::handleHover(x,y,mask) || mSettings;
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id==None || !usable() || book())return LLPanel::handleRightMouseDown(x,y,mask) || overlayOpen();
    switch(id)
    {
        case Flip:press(id);LLFloaterReg::showInstance("aurexa_theme");return true;
        case Talk:stopVoice();press(id);LLFloaterReg::showInstance("chat_voice");return true;
        case Gear:press(id);settings();return true;
        case Place:press(id);go(Map);return true;
        case Wallet:gSavedSettings.setBOOL("ObscureBalanceInStatusBar",!setting("ObscureBalanceInStatusBar"));mNews.at=0.;return true;
        case Size:mSize.reset(mNow);sound("tick",2);return true;
        case Shut:unpeel();return true;
        default:return true;
    }
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    const S32 id=hit(x,y);
    if(!clicks || id==None || !usable())return LLPanel::handleScrollWheel(x,y,clicks) || overlayOpen();
    const S32 way=clicks>0?1:-1;
    if(id==Size){mSize.nudge(-way,mNow);sound("tick",way<0?3:1);return true;}
    if(mSettings)return true;
    if(gFocusMgr.getMouseCapture())return true;
    if(id<Hinge || id==Flip){if((clicks>0)!=mReverse)flipFan();return true;}
    if(id==Ear && clicks<0){peel();return true;}
    if(mPeel){if(clicks>0)unpeel();return true;}
    if(book()){const S32 to=clicks>0?Next:Prev;if(!mBox[to].isEmpty())bookAction(to);return true;}
    return LLPanel::handleScrollWheel(x,y,clicks);
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mask!=MASK_NONE)return false;
    if(code==KEY_ESCAPE)
    {
        if(mTurning){letGo();flipFan(false);return true;}
        if(mGrab!=Nothing || mDown!=None || mSlide){letGo();return true;}
        if(repeated)return overlayOpen();
        if(mSettings){settings();return true;}
        if(mTrip.on && mTrip.landed){finishTrip();return true;}
        if(mPeel){unpeel();return true;}
        if(mPage!=Page::World){openPage(mPage==Page::Draft?Page::Trail:Page::World);return true;}
        if(mQuiet){quiet(false);return true;}
        return false;
    }
    const S32 way=code==KEY_LEFT || code==KEY_UP?-1:code==KEY_RIGHT || code==KEY_DOWN?1:0;
    if(mPage==Page::Fold && mChoices>0)
    {
        if(gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this))return false;
        if(way)
        {
            mChoice=mChoice<0?(way<0?mChoices-1:0):(mChoice+mChoices+way)%mChoices;
            sound("select",mChoice);
            return true;
        }
        if(code==KEY_RETURN && mChoice>=0){if(!repeated)followBookmark(mChoice);return true;}
        return false;
    }
    if(book())
    {
        if(mEditor->hasFocus() || (code!=KEY_LEFT && code!=KEY_RIGHT))return false;
        const S32 id=code==KEY_LEFT?Prev:Next;
        if(mBox[id].isEmpty())return false;
        if(!repeated)bookAction(id);
        return true;
    }
    if(!gFocusMgr.childHasKeyboardFocus(this))return false;
    if(!mSettings && !repeated && !mTrip.on)
    {
        if(code=='q' || code=='Q'){quiet(!mQuiet);return true;}
        if((code=='f' || code=='F') && !mPeel && !mQuiet){mFanned?flipFan():foldFan(true);return true;}
    }
    if(!way)return false;
    if(mButton[Size]->getVisible() && mButton[Size]->hasFocus()){mSize.nudge(way,mNow);sound("tick",way>0?3:1);return true;}
    if(mSettings)return false;
    for(S32 i=0;i<Hinge;++i)
    {
        if(!mButton[i]->getVisible() || !mButton[i]->hasFocus())continue;
        const S32 side=i/5*5;
        mButton[side+(i-side+way+5)%5]->setFocus(true);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- every frame
void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mWho!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion() && setting("AeloPapercraftMotion");
    mNow=LLFrameTimer::getElapsedSeconds();
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    if(first)
    {
        sleep();
        mWho=gAgentID;mLogin=gAgent.getSessionID();
        mW=w;mH=h;
        load();
        mSky.until=mFox.until=mPalm.until=mNow+4.;
        mArriving=true;
    }
    else if(mOwner!=gAgentID && gAgent.getRegion())load();
    const bool changed=w!=mW || h!=mH;
    if((mDown!=None || mGrab!=Nothing || mSlide || mHolding || mTurning) && (!mFocused || changed || LLModalDialog::activeCount()))letGo();
    if(mPage==Page::Fold && (!mFocused || changed || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount()))turn(Page::World);
    if(mVoice && mDown!=Talk)stopVoice();
    const F32 edge=right();
    mW=w;mH=h;
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mT+=dt;mAge+=dt;
    mSize.step(fitOf(mW,mH),mSettings,mSlide,mHot==Size,mNow,dt,mMotion);
    mK=unitOf(mW,mH);
    mFar=mW/mK-WIDE;mY=mH/mK-HIGH;
    // What hangs on the right edge goes with it.
    if(const F32 by=right()-edge;std::abs(by)>.01f)
    {
        mHandX.x+=by;mHandX.to+=by;
        if(mFoxy.home.to>.5f){mFoxy.x+=by;mFoxy.to+=by;}
        mBirdX.x+=by;mBirdX.to+=by;
    }
    mPen.look();
    {
        const F32 x=mouse.mX/mK,y=(mH-mouse.mY)/mK,k=dt>0.f?1.f/dt:0.f;
        mPaceX=llclamp((x-mPointX)*k,-3000.f,3000.f);mPaceY=llclamp((y-mPointY)*k,-3000.f,3000.f);
        mPointX=x;mPointY=y;
    }
    mMouse=mouse;mCovered=covered;
    if(first){read();mNews.read(mNow,mFocused);}
    // It waits a moment for its paper, so that it can fly in.
    if(mArriving && usable() && (!mMotion || !setting("AeloPapercraftFlight") || AeloTrio::ready(AeloTrio::PAPERCRAFT)==AeloTrio::Ready::Yes || mT>2.5f))
    {
        if(AeloTrio::ready(AeloTrio::PAPERCRAFT)!=AeloTrio::Ready::Yes){mFoxy.x=mFoxy.to=stageX();mFoxy.home.snap(1.f);mArriving=false;assemble();}
        else begin();
    }
    mLater.run(mT);

    // The old place is gone, or the new one is there.
    const bool gone=!gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE;
    if(gone!=mGone && !first){mGone=gone;gone?leave():come();}
    mGone=gone;
    trip(dt);

    // The passport and the letters look after themselves, and close when they may not be seen.
    if(mPending.notNull() && mNow-mDeparted>180.)mPending.setNull();
    if(((mPage==Page::Trail || mPage==Page::Draft || mPage==Page::Choose || mPage==Page::Stamps || mPage==Page::Fold || mLinks) && !places()) ||
       (mPage==Page::Letter && (mRecipient.isNull() || participant(mSession)!=mRecipient)) ||
       (mPage==Page::Inbox && !mItems.empty() && !letters()))turn(Page::World);
    if(mPeel && !places() && mCards){mCards=0;mCard.fill(Stop{});}
    if(picker() && mEditor->getText()!=mQuery)filterItems();
    trackGuide();
    if(mNow>=mCheckAt)
    {
        mCheckAt=mNow+.5;
        if(mPage==Page::Letter)resolveLinks();
        if(mPage==Page::Trail && mDone<S32(mRoute.size()) && mGuiding.isNull()){LLVector3d at;point(mDone,at);}
    }

    const auto before=mNews.unread;
    if(mNews.read(mNow,mFocused)>0 && !first && before>=0)mail();
    if(mNews.changed==mNow && !mNews.hidden)paid(mNews.change);
    if(!mGone)read();
    rest(mouse,covered,dt);

    // The big pieces.
    const F32 back=mMotion?mT-mCome:9.f;
    const bool in=!away();
    mStage.to=!away() && back>.2f && mFox.out(mNow)?1.f:0.f;
    mFan.to=in && back>.35f && mFanned && mPalm.out(mNow)?1.f:0.f;
    mTags.to=in && back>.35f && mPalm.out(mNow)?1.f:0.f;
    mTop.to=!away() && back>.55f && mSky.out(mNow)?1.f:0.f;
    mFold.to=mPage==Page::Fold?1.f:0.f;
    mTalk.to=mVoice || LLVoiceClient::getInstance()->getUserPTTState()?1.f:0.f;
    mMouth.to=mSettings?1.f:0.f;
    if(!mFocused)mLeanX.to=mLeanY.to=0.f;
    else{mLeanX.to=llclamp(2.f*mPointX/right()-1.f,-1.f,1.f);mLeanY.to=llclamp(2.f*mPointY/low()-1.f,-1.f,1.f);}
    for(auto* s:{&mStage,&mFan,&mTags,&mTop,&mGust,&mFold,&mBook,&mTalk,&mLeanX,&mLeanY,&mBirdX,&mBirdY,&mMouth})s->go(dt,mMotion);

    // The corner breathes until somebody takes it.
    layout();
    const S32 was=mHot;
    const bool free=!covered && mFocused && mGrab==Nothing;
    mHot=mSlide?S32(Size):mDown!=None?mDown:free?hit(mouse.mX,mouse.mY):S32(None);
    if(!mTrip.on && !mPeel && mGrab==Nothing)
    {
        const F32 e=!corner() || mQuiet || mArriving || back<.3f?0.f:mHot==Ear?86.f:58.f+4.f*std::sin(1.7f*mT);
        mHandX.to=right()-e;mHandY.to=e;
    }
    for(auto* s:{&mHandX,&mHandY})s->go(dt,mMotion);
    const bool passes=mTrip.on && mTrip.t>1.6f && !(mTrip.opening && mTrip.open>.6f);
    mPace+=((passes?560.f:mPeel?10.f:0.f)-mPace)*(1.f-std::exp(-2.4f*dt));
    mScroll+=mPace*dt;
    mFlash=llmax(0.f,mFlash-3.f*dt);mFade=llmax(0.f,mFade-dt/.55f);

    if(mHot!=was && mHot!=None && mDown==None && !first && !mTurning)
    {
        if(mHot<Hinge)
        {
            sound("focus",mHot);
            mToy[mHot].tilt.hit(any(3.f,5.f)*(mHot%2?1.f:-1.f));mToy[mHot].rate=9.f;
            if(mHot==0 || mHot==2)mFoxy.look=mT+1.f;
        }
        else if(mHot>=Slip && mHot<Card)sound("select",mHot-Slip);
        else if(mHot>=Card && mHot<Close){sound("graze",mHot-Card);mCardOver[mHot-Card].hit(3.f);}
        else if(mHot>=Row && mHot<Shut)sound("tick",(mHot-Row)%5);
        else if(mHot!=Shut && mHot<Close)sound("graze",(mHot-Hinge)%8);
    }
    if(mPage==Page::Fold)
    {
        if(!covered && (mHolding || mPaceX!=0.f || mPaceY!=0.f))mChoice=mHot>=Slip && mHot<Card?mHot-Slip:-1;
        // The crane sits down on the slip you mean.
        const Spot s=mChoice>=0 && mChoice<mChoices?slip(mChoice):mHolding && mPulled>40.f?Spot{mPointX+30.f,mPointY-20.f}:slip(llmin(mChoices/2,llmax(0,mChoices-1)));
        mBirdX.to=s.x-85.f;mBirdY.to=s.y-25.f;
    }
    for(S32 i=0;i<10;++i)
    {
        auto& t=mToy[i];
        const bool over=mHot==Leaf+i || (mButton[Leaf+i]->getVisible() && mButton[Leaf+i]->hasFocus());
        t.up.to=over && !mSettings?1.f:0.f;
        t.rate+=((over?8.f:.9f)-t.rate)*(1.f-std::exp(-2.f*dt));
        if(mMotion)t.spin=std::fmod(t.spin+t.rate*dt,F_TWO_PI);
        const bool out_=tools[i]!=ToolCount && shown(tools[i]);
        if(out_)
        {
            t.away=true;
            if(auto* window=LLFloaterReg::findInstance(registry(tools[i])))
            {
                const LLRect r=window->calcScreenRect();
                t.from={r.getCenterX()/mK,(mH-r.getCenterY())/mK};
            }
        }
        else if(t.away && std::none_of(mGliders.begin(),mGliders.end(),[i](const Glider& g){return g.toy==i;}))
        {
            // Its window closed: it comes home as a paper plane.
            const LeafPose l=leafPose(i%5);
            if(mMotion && !away() && l.toy==i && l.open>.7f){mGliders.push_back({t.from.x,t.from.y,l.x-.305f*FanW,l.y-10.f,mT,.62f,i});sound("fly",1);}
            else {t.away=false;t.pop.to=1.f;}
        }
        if(t.away)t.pop.to=0.f;
        else if(first)t.pop.to=1.f;
        for(auto* s:{&t.up,&t.tilt,&t.pop})s->go(dt,mMotion);
    }
    for(S32 i=0;i<2;++i)
    {
        auto& l=mLamp[i];
        const Spot at=lamp(i);
        if(mFocused && !covered && std::abs(mPointX-at.x)<33.f && std::abs(mPointY-at.y)<54.f)l.swing.hit(llclamp(.0016f*mPaceX,-.5f,.5f));
        if(mMotion)l.swing.hit(.24f*dt*std::sin(.9f*mT+3.f*i));
        l.up.to=mHot==Talk+i || (mButton[Talk+i]->getVisible() && mButton[Talk+i]->hasFocus())?1.f:0.f;
        l.swing.go(dt,mMotion);l.up.go(dt,mMotion);
        if(!mMotion)l.swing.snap(0.f);
    }
    if(mMotion && mFocused && !covered)
    {
        const F32 speed=std::hypot(mPaceX,mPaceY);
        if(mPointX<FanW && std::abs(mPointY-fanY())<200.f && speed>300.f)mGust.hit(llclamp(.0006f*mPaceY,-.4f,.4f));
        if(speed>900.f)wind(mPointX,mPointY,.25f);
    }
    for(S32 i=0;i<bookmarks;++i)
    {
        mCardOver[i].to=mHot==Card+i || mAsked==i || (mButton[Card+i]->getVisible() && mButton[Card+i]->hasFocus())?1.f:0.f;
        mCardUp[i].go(dt,mMotion);mCardOver[i].go(dt,mMotion);
    }
    if(mAsked>=0 && mNow>=mConfirm)mAsked=-1;
    for(S32 i=0;i<Count;++i)
    {
        const bool chosen=i>=Slip && i<Card && mChoice==i-Slip;
        mHover[i].to=mHot==i || chosen || (mButton[i]->getVisible() && mButton[i]->hasFocus())?1.f:0.f;
        mHover[i].go(dt,mMotion);
    }
    for(S32 i=0;i<5;++i){const F32 to=setting(keys[i])?1.f:0.f;mSwitch[i]+=(to-mSwitch[i])*(mMotion && !first?1.f-std::exp(-14.f*dt):1.f);}
    fox(dt);
    air(dt);
    mTold.step(!overlayOpen() && mFan.x>.97f && !mTurning && mHot>=Leaf && mHot<Hinge && mDown==None?mHot:-1,dt,mMotion);
    // The sign of the place unrolls when the paper lies still again.
    if(!mTrip.on && !mArriving && !mGone && back>.9f && mArrival.step(mNow,dt) && !overlayOpen())sound("travel");
    if(mT>7200.f)
    {
        // Time starts again, before the numbers get too large to be fine.
        mT-=7200.f;
        for(auto& l:mLater.list)l.at-=7200.f;
        for(auto& b:mBits)b.t-=7200.f;
        for(auto& g:mGliders)g.t-=7200.f;
        for(F32* at:{&mFoxy.look,&mFoxy.happy,&mFoxy.howl,&mCome,&mStamped,&mPaidAt,&mPostAt,&mCrane})*at=llmax(-99.f,*at-7200.f);
        mTurned=mPageAt=mRub=-9.f;
    }
    world();
    hum();
    mLast=mNow;
}
