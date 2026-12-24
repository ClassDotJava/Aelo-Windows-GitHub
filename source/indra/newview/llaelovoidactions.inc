// SPDX-License-Identifier: LGPL-2.1-only
// What the pointer does in VOID: the tools it throws at your screen, the dial
// that breaks and heals it, and the hole that eats your windows and your world.

// ---------------------------------------------------------------- the hole
// Windows that may fall in: free ones that can be closed. A dependent goes
// where its owner goes, and a question stays until it is answered.
bool Hud::eats(LLFloater& w)
{
    return !w.isDead() && gFloaterView && w.getParent()==gFloaterView && w.getVisible() && !w.isMinimized() &&
        !w.aeloWorkspaceHidden() && !w.isDependent() && !w.getIsChrome() && w.isCloseable() && !dynamic_cast<LLModalDialog*>(&w);
}
void Hud::take()
{
    if(!gFloaterView)return;
    std::vector<LLFloater*> list;
    for(LLView* child:*gFloaterView->getChildList())
        if(auto* w=dynamic_cast<LLFloater*>(child);w && eats(*w))list.push_back(w);
    Lent::pulling=true;
    for(auto* w:list){mTaken.push_back(w->getHandle());w->aeloHideToLauncher();}
    Lent::pulling=false;
}
void Hud::reopen()
{
    if(mTaken.empty())return;
    const auto list=std::move(mTaken);
    mTaken.clear();
    Lent::gave=LLFrameTimer::getElapsedSeconds();
    // The one that was in front comes last, so it is in front again.
    for(auto i=list.rbegin();i!=list.rend();++i)
        if(auto* w=i->get();w && !w->isDead() && w->aeloWorkspaceHidden())w->setVisibleAndFrontmost(false);
}
// One click takes everything, the next gives it back.
void Hud::feed()
{
    auto& s=scene();
    if(mStills)
    {
        if(mTaken.empty())take();else reopen();
        return;
    }
    if(s.eat>0.f && s.eat<1.f)return;
    if(!s.eating)take();
    s.swallow();
}
S32 Hud::thingFor(const std::string& name)
{
    using namespace AeloVoid;
    static constexpr std::pair<const char*,Thing> known[]={
        {"inventory",BAG},{"appearance",COAT},{"outfit",COAT},{"im_",MAIL},{"chat",MAIL},{"nearby",MAIL},{"people",FOLK},{"group",FOLK},
        {"snapshot",LENS},{"photo",LENS},{"places",DOOR},{"destination",DOOR},{"environment",MOON},{"world_map",MAP},{"profile",FACE},
        {"theme",AeloVoid::MASK},{"mixer",SONG},{"music",SONG},{"search",SEEK},{"graphics",GEM},{"build",BUILD},{"settings",GEAR},{"preferences",GEAR}};
    for(const auto& [part,thing]:known)if(name.find(part)!=std::string::npos)return thing;
    return ALL;
}
// A window let go over the hole falls in and drifts there as a piece of glass.
void Hud::sink(LLFloater& w)
{
    if(!eats(w))return;
    if(mPieces.size()>=6)rise(0);
    const auto& s=scene();
    Piece p;
    p.window=w.getHandle();
    p.name=!w.getShortTitle().empty()?w.getShortTitle():w.getTitle();
    p.thing=thingFor(w.getInstanceName());
    p.x=s.holeX.x;p.y=s.holeY.x;p.seed=2.7f*F32(mPieces.size())+.6f*F32(p.thing);
    if(p.name.empty())p.name=p.thing<=AeloVoid::ALL?labels[p.thing-AeloVoid::BAG]:p.thing>=AeloVoid::MAP?more[p.thing-AeloVoid::MAP]:"Window";
    Lent::pulling=true;w.aeloHideToLauncher();Lent::pulling=false;
    scene().holeKick=1.f;
    sound("sink");
    hint(p.name+" fell in.","Click the piece over the hole to get it back.",4.f);
    mPieces.push_back(std::move(p));
}
void Hud::rise(S32 i)
{
    if(i<0 || i>=S32(mPieces.size()))return;
    const auto window=mPieces[i].window;
    mPieces.erase(mPieces.begin()+i);
    if(auto* w=window.get();w && !w->isDead() && w->aeloWorkspaceHidden())
    {
        Lent::gave=LLFrameTimer::getElapsedSeconds();
        w->setVisibleAndFrontmost(true);
        scene().holeKick=.7f;
    }
}
void Hud::pieces(F32 dt)
{
    const auto& s=scene();
    // Opened some other way, it is no longer in there.
    mPieces.erase(std::remove_if(mPieces.begin(),mPieces.end(),[](const Piece& p){auto* w=p.window.get();return !w || w->isDead() || !w->aeloWorkspaceHidden();}),mPieces.end());
    for(S32 i=0;i<S32(mPieces.size());++i)
    {
        auto& p=mPieces[i];
        const F32 side=i%2?1.f:-1.f;
        const Point to=s.dock(799.f+side*(250.f+92.f*(i/2)),630.f+16.f*(i/2)+(mMotion?5.f*std::sin(.8f*mAge+p.seed):0.f));
        const F32 follow=mMotion?1.f-std::exp(-3.4f*dt):1.f;
        p.x+=(to.x-p.x)*follow;p.y+=(to.y-p.y)*follow;
        if(mMotion)p.size.step(1.f,dt,64.f,12.f);else p.size.snap(1.f);
    }
}

// ---------------------------------------------------------------- the dial
void Hud::grip(S32 y)
{
    auto& s=scene();
    s.level=s.want=s.dialAt(mH-F32(y));
}
void Hud::setLevel(F32 to,bool keep)
{
    auto& s=scene();
    if(s.eat>0.f && s.eat<1.f)return;
    to=unit(to);
    if(to<.06f)to=0.f;
    else if(std::abs(to-AeloVoid::Scene::USUAL)<.026f)to=AeloVoid::Scene::USUAL;
    else if(to>.94f)to=1.f;
    s.want=to;
    // A healed view is for now. The interface is there again next time.
    if(keep && to>=.12f && !s.eating)gSavedSettings.setF32("AeloVoidBroken",to);
}
void Hud::letGo()
{
    if(mGripped)scene().want=scene().level;
    mGripped=mSizing=false;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mSizing){mSize.slide(x);letGo();sound("tick");return true;}
    if(!mGripped)return LLPanel::handleMouseUp(x,y,mask);
    grip(y);
    letGo();
    const F32 to=scene().level;
    setLevel(std::abs(to-AeloVoid::Scene::USUAL)<.07f?AeloVoid::Scene::USUAL:to,true);
    if(scene().want<=0.f && mGripAt>0.f)
        hint("Healed. The whole interface is gone.","Pull the star up to break your view open again.",6.f);
    return true;
}

// ---------------------------------------------------------------- the tools
const char* Hud::registry(S32 tool)
{
    static constexpr const char* list[]={"aelo_inventory_flow","aelo_outfits","im_container","aelo_people","aelo_photo_studio","places","aurexa_environment"};
    return list[tool];
}
void Hud::open(S32 tool)
{
    bool ok=true;
    switch(tool)
    {
        case Inventory:ok=!AurexaRLV::blocked("showinv") && mLaunch("inventory",false);break;
        case Outfits:ok=mLaunch("appearance",false);break;
        case Chat:if(!mLaunch("chat",false))LLFloaterReg::showInstance("im_container");break;
        case People:LLFloaterReg::showInstance("aelo_people");break;
        case Camera:ok=mLaunch("snapshot",false);break;
        case Places:ok=!AurexaRLV::blocked("showloc") && mLaunch("places",false);break;
        case Sky:LLFloaterReg::showInstance("aurexa_environment");break;
        default:return;
    }
    if(!ok)hint("This tool is unavailable");
}
void Hud::openMore(S32 which)
{
    bool ok=true;
    switch(AeloVoid::MAP+which)
    {
        case AeloVoid::MAP:LLFloaterReg::toggleInstance("world_map");break;
        case AeloVoid::FACE:LLAvatarActions::showProfile(gAgentID);break;
        case AeloVoid::MASK:LLFloaterReg::showInstance("aurexa_theme");break;
        case AeloVoid::SONG:LLFloaterReg::showInstance("aelo_volume_mixer");break;
        case AeloVoid::SEEK:LLFloaterAeloSearchEverything::show();break;
        case AeloVoid::GEM:LLFloaterReg::showInstance("aelo_graphics");break;
        case AeloVoid::BUILD:ok=mLaunch("build",false);break;
        case AeloVoid::GEAR:LLFloaterReg::showInstance("aelo_settings");break;
        default:return;
    }
    if(!ok)hint("This tool is unavailable");
}
void Hud::toggleFan(bool on)
{
    if(mFan==on)return;
    letGo();mSettings=false;mFan=on;mSheet=0.f;mGo=None;
    if(on)
    {
        auto& s=scene();
        layout();
        s.hit(F32(mPanel.getCenterX()),F32(mH-mPanel.getCenterY()),.7f,240.f);
        sound("shatter");
    }
    else sound("mend");
    layout();
}
void Hud::activate(S32 id)
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !mFocused || !usable())return;
    auto& s=scene();
    if(id<Tools)
    {
        sound("select",id);
        // The void throws it at your screen, and that is what breaks it. A
        // window that is there already only comes forward.
        if(mStills || LLFloaterReg::instanceVisible(registry(id))){s.tools[id].size.v+=5.f;s.tools[id].k=1.f;open(id);return;}
        if(mThrown[id])return;
        const auto* window=LLFloaterReg::findInstance(registry(id));
        LLRect to=window?window->calcScreenRect():LLRect();
        if(to.isEmpty() || !getLocalRect().overlaps(to))
        {
            const F32 side=id<4?.30f:.70f;
            to=LLRect(ll_round(side*mW)-10,ll_round(.62f*mH)+10,ll_round(side*mW)+10,ll_round(.62f*mH)-10);
        }
        mThrown[id]=true;
        s.launch(id,{F32(to.getCenterX()),F32(mH-to.getCenterY())});
        return;
    }
    if(id>=Alerts && id<=Cog)
    {
        auto& t=s.small[id-Alerts];
        t.size.v+=5.f;t.k=1.f;t.turn.v+=id==Cog?10.f:6.f;
    }
    if(id>=Kept && id<More){rise(id-Kept);return;}
    if(id>=More && id<List)
    {
        Lent::kick[AeloVoid::MAP+id-More]=1.f;
        sound("select",id-More);
        mGo=id-More;mGoAt=mNow+(mMotion?.22:0.);
        return;
    }
    switch(id)
    {
        case Alerts:sound("tick");LLFloaterReg::showInstance("notification_well_window");return;
        case Talk:if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;
        case Volume:sound("tick");gSavedSettings.setBOOL("MuteAudio",!gSavedSettings.getBOOL("MuteAudio"));return;
        case Find:sound("tick");LLFloaterAeloSearchEverything::show();return;
        case Cog:case Close:if(id==Close && mFan)toggleFan(false);else settings();return;
        case Balance:sound("tick");gSavedSettings.setBOOL("ObscureBalanceInStatusBar",!gSavedSettings.getBOOL("ObscureBalanceInStatusBar"));mReadAt=0.;return;
        case Place:if(AurexaRLV::blocked("showloc") || !mLaunch("places",false))hint("Places unavailable");else sound("tick");return;
        case Hole:feed();return;
        // Reached with the keyboard: between the usual and a healed view.
        case Star:setLevel(s.want>.05f?0.f:AeloVoid::Scene::USUAL,true);return;
        case Word:
            if(s.eating || s.eat>0.f)return;
            mApplied=false;mLetters.velocity+=9.f;
            if(mMotion)s.begin();
            return;
        case List:toggleFan(false);if(mDirectory)mDirectory();return;
        default:break;
    }
    if(id<Choice || id==Size)return;
    const S32 row=id-Choice;
    if(row<2)
    {
        const char* key=row?"AeloVoidSounds":"AeloVoidMotion";
        const bool on=!gSavedSettings.getBOOL(key);
        if(row && !on)sound("mend");
        gSavedSettings.setBOOL(key,on);
        if(on || !row)sound("tick");
        return;
    }
    settings();
    LLFloaterReg::showInstance(row==3?"aurexa_theme":"notification_well_window");
}

// ---------------------------------------------------------------- what is read
void Hud::refresh()
{
    mReadAt=mNow+.45;
    auto& s=scene();
    const auto* region=gAgent.getRegion();
    mPlace=AurexaRLV::blocked("showloc")?"Location hidden":region?region->getName():"World";
    LLSD values;values["datetime"]=S32(time_corrected());
    mClock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
        "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
    LLStringUtil::format(mClock,values);
    if(region && !AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("shownearby"))
    {
        uuid_vec_t near_by;
        std::vector<LLVector3d> places;
        LLWorld::getInstance()->getAvatars(&near_by,&places,gAgent.getPositionGlobal(),100.f);
        const S32 others=S32(std::count_if(near_by.begin(),near_by.end(),[](const LLUUID& id){return id!=gAgentID;}));
        mClock+=llformat("  ·  %d nearby",others);
    }
    if(gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar"))
    {
        // Group the thousands: L$ 4,828.
        std::string digits=std::to_string(std::abs(gStatusBar->getBalance()));
        for(S32 at=S32(digits.size())-3;at>0;at-=3)digits.insert(size_t(at),",");
        mBalance=AeloWallet::shown((gStatusBar->getBalance()<0?"L$ -":"L$ ")+digits);
    }
    else mBalance="L$ ••••";
    // Count only live, unmuted conversations, and none while notices are private.
    S32 unread=0;
    if(!mPrivate && LLIMModel::instanceExists())
        for(const auto& [id,session]:LLIMModel::instance().mId2SessionMap)
        {
            if(id.isNull() || !session || LLMuteList::getInstance()->isMuted(id))continue;
            if(session->isP2PSessionType() && LLMuteList::getInstance()->isMuted(session->mOtherParticipantID))continue;
            unread+=llmax(0,session->mParticipantUnreadMessageCount);
        }
    // Somebody wrote: it knocks on the glass from the other side.
    if(unread>mUnread)
    {
        mBadge=0.f;
        if(usable() && s.intro>=1.f && mMotion)s.knock(Chat);
    }
    mUnread=unread;
    for(S32 i=0;i<Tools;++i)s.tools[i].open=LLFloaterReg::instanceVisible(registry(i));
    s.windows=0;
    if(gFloaterView)for(LLView* child:*gFloaterView->getChildList())if(child->getVisible())++s.windows;
}
// A few words the first time something happens. The world being gone is worth
// them every time.
void Hud::news()
{
    auto& s=scene();
    if(mNews==s.news)return;
    mNews=s.news;
    using News=AeloVoid::Scene::News;
    const U32 bit=1u<<U32(s.said);
    const bool again=mTold & bit;
    if(s.said!=News::Alone && (again || mNow<mQuiet))return;
    mTold|=bit;
    switch(s.said)
    {
        case News::Alone:hint("Your world is gone, and only for you.","Everybody else is still standing in it. Click the black hole to get it back.",again?4.f:8.f);break;
        case News::Breaking:hint("Your view breaks away, the sky first.","Let go of the star anywhere.",5.f);break;
        case News::OnlyYou:hint("Only you, the last piece of ground, and something that has noticed you.",std::string(),5.f);break;
        case News::Seen:hint("Hold still over the hole and it notices you.",std::string(),4.f);break;
        default:break;
    }
}

// ---------------------------------------------------------------- where everything is
void Hud::layout()
{
    mBox={};mPanel=LLRect();
    const auto& s=scene();
    const F32 k=s.k;
    const auto box=[&](Point p,F32 a,F32 b){return LLRect(ll_round(p.x-a),ll_round(mH-p.y+b),ll_round(p.x+a),ll_round(mH-p.y-b));};
    if(usable())
    {
        const bool words=shown()>.6f,still=!(s.eat>0.f && s.eat<1.f);
        if(words)
        {
            for(S32 i=0;i<=Tools;++i)mBox[i]=box(s.dock(s.tools[i].hx,768.f),52.f*k,64.f*k);
            for(S32 i=0;i<AeloVoid::SMALL;++i)mBox[Alerts+i]=box({s.small[i].x,s.small[i].y},26.f*k,26.f*k);
            const Point corner=s.left(0.f,0.f),coin{s.coinX,s.coinY};
            mBox[Word]=LLRect(0,mH-ll_round(corner.y),ll_round(222.f*k),mH-ll_round(80.f*k));
            mBox[Balance]=LLRect(ll_round(coin.x-26.f*k),mH-ll_round(coin.y-24.f*k),
                ll_round(coin.x+26.f*k+measure(mBalance,px(15.5f),Face::Bold)),mH-ll_round(coin.y+24.f*k));
            const F32 wide=llmin(150.f*k,.5f*measure(mPlace,px(19.f),Face::Bold)+14.f*k);
            mBox[Place]=box(s.top(799.f,40.f),llmax(wide,96.f*k),27.f*k);
            mBox[Hole]=box({s.holeX.x,s.holeY.x},s.holeW.x*.25f,s.holeW.x*.25f);
        }
        if(!mStills && s.intro>=1.f && still)
        {
            const F32 r=llmax(15.f,26.f*k);
            mBox[Star]=box(s.star(s.level),r,r);
        }
        if(words)for(S32 i=0;i<S32(mPieces.size());++i)mBox[Kept+i]=box({mPieces[i].x,mPieces[i].y},llmax(20.f,34.f*k),llmax(18.f,30.f*k));

        // Its own two windows have a size of their own: see SignatureSize::Line.
        const F32 p=llclamp(mSize.sheet>0.f?mSize.sheet:k,.5f,1.5f);
        if(mSettings)
        {
            const F32 u=mUnit=llclamp(llmin(p,(mH-24.f)/330.f),.92f,1.25f);
            const S32 wide=llmin(ll_round(290.f*u),mW-24),tall=llmin(ll_round(276.f*u),mH-16);
            const S32 right=llmax(wide+12,mW-ll_round(llmax(40.f,78.f*k))),top=llclamp(mH-ll_round(92.f*k),tall+8,mH-8);
            mPanel=LLRect(right-wide,top,right,top-tall);
            mBox[Close]=centered(mPanel.mRight-ll_round(20.f*u),top-ll_round(20.f*u),32,32);
            const S32 first=top-ll_round(50.f*u),step=(tall-ll_round(62.f*u))/(Count-Choice);
            for(S32 i=0;i<Count-Choice;++i)
                mBox[Choice+i]=LLRect(mPanel.mLeft+ll_round(12.f*u),first-i*step,mPanel.mRight-ll_round(12.f*u),first-(i+1)*step);
            mSize.run(mPanel.mLeft+86.f*u,mPanel.mRight-74.f*u);
        }
        else
        {
            // Planned even while it is closed: the tool is thrown at its middle.
            const F32 u=llclamp(llmin(p,llmin((mW-36.f)/580.f,(mH-150.f*k-44.f)/384.f)),.5f,1.25f);
            const S32 wide=ll_round(580.f*u),tall=ll_round(384.f*u);
            const S32 low=llmax(ll_round(172.f*k),llmin(ll_round(.55f*(mH-tall)),mH-tall-24));
            const S32 left=(mW-wide)/2;
            mPanel=LLRect(left,low+tall,left+wide,low);
            if(mFan)
            {
                mUnit=u;
                mBox[Close]=centered(mPanel.mRight-ll_round(24.f*u),mPanel.mTop-ll_round(24.f*u),ll_round(32.f*llmax(.8f,u)),ll_round(32.f*llmax(.8f,u)));
                for(S32 i=0;i<AeloVoid::MORE;++i)
                    mBox[More+i]=centered(left+ll_round((290.f+(i%4-1.5f)*138.f)*u),mPanel.mTop-ll_round((116.f+(i/4)*136.f)*u),ll_round(124.f*u),ll_round(130.f*u));
                mBox[List]=centered(left+wide/2,mPanel.mBottom+ll_round(28.f*u),ll_round(190.f*llmax(.8f,u)),ll_round(30.f*llmax(.8f,u)));
            }
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButton[i];if(!b)continue;
        const bool on=!mBox[i].isEmpty() && (mFan?i>=More && i<=Close:mSettings?i>=Close:i<More);
        if(b->getVisible()!=on)b->setVisible(on);
        if(on && b->getRect()!=mBox[i])b->setShape(mBox[i]);
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mOwner!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
        !AeloHudPack::reduceDockMotion() && gSavedSettings.getBOOL("AeloVoidMotion");
    if(first){sleep();mOwner=gAgentID;mLogin=gAgent.getSessionID();}
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    if((mGripped || mSizing) && (!mFocused || LLModalDialog::activeCount() || w!=mW || h!=mH))letGo();
    mW=w;mH=h;
    if(mTalking && (!mFocused || !mButton[Talk]->hasMouseCapture() || LLModalDialog::activeCount()))endVoice();
    mNow=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mLast=mNow;
    const bool hide=!canRead();
    if(mPrivate!=hide){mPrivate=hide;mReadAt=0.;}
    if(mNow>=mReadAt)refresh();
    mAge+=dt;if(mAge>3600.f)mAge-=3600.f;
    mBadge+=dt;mSheet=mMotion?llmin(9.f,mSheet+dt):9.f;

    mSize.step(fitOf(mW,mH),mSettings,mSizing,mHot==Size,mNow,dt,mMotion);
    mK=fitOf(mW,mH).now();
    auto& s=scene();
    // Without the shaders the paintings hang there instead. They are given a
    // moment to be made first.
    const auto ready=AeloVoid::ready();
    mWaited=ready==AeloVoid::Ready::Waiting?mWaited+llmin(dt,.05f):0.f;
    mStills=ready==AeloVoid::Ready::No || mWaited>20.f;

    // The world has to be there before you can go anywhere in it.
    if((s.eating || s.eat>0.f) && gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE)s.restoreNow();
    if(!mTaken.empty() && !mStills && !s.eating && s.eat<.62f)reopen();

    // A window in the hand, and where it is let go.
    if(auto* handle=dynamic_cast<LLDragHandle*>(gFocusMgr.getMouseCapture()))
    {
        auto* w=gFloaterView?gFloaterView->getParentFloater(handle):nullptr;
        mDragged=w?w->getHandle():LLHandle<LLFloater>();
    }
    else if(!mDragged.isDead())
    {
        auto* w=mDragged.get();
        mDragged=LLHandle<LLFloater>();
        if(w && mFocused && usable() && shown()>.6f && !(s.eat>0.f) && overHole(mouse.mX,mouse.mY,.30f))sink(*w);
    }
    const bool carrying=!mDragged.isDead(),feeding=carrying && usable() && !(s.eat>0.f) && overHole(mouse.mX,mouse.mY,.30f);

    pieces(dt);
    layout();
    const S32 hot=mGripped?Star:mSizing?Size:covered || !mFocused || carrying?None:
        !panel() && mBox[Tools].pointInRect(mouse.mX,mouse.mY)?Tools:hit(mouse.mX,mouse.mY);
    if(hot!=mHot && hot!=None && !first)
    {
        if(hot<=Tools)sound("focus",hot);
        else if(hot>=More && hot<List)sound("focus",hot-More);
        else if(hot==Hole)sound("look");
        else sound("tick");
    }
    mHot=hot;
    for(S32 i=0;i<Count;++i)
    {
        const auto* b=mButton[i];
        const bool over=i==mHot || (b && b->getVisible() && b->hasFocus() && !(i==Hole && s.eating));
        mHover[i]+=((over?1.f:0.f)-mHover[i])*(mMotion?1.f-std::exp(-dt*15.f):1.f);
    }
    if(mMotion)mLetters.step(mHot==Word?0.f:1.f,dt,49.f,7.f);else mLetters.snap(mHot==Word?0.f:1.f);
    for(S32 i=0;i<AeloVoid::MORE;++i)
    {
        Lent::heat[AeloVoid::MAP+i]=mFan?unit(mHover[More+i]):0.f;
        F32& k=Lent::kick[AeloVoid::MAP+i];
        k=llmax(0.f,k-1.5f*dt);
        // Asked for a little early, so they are there when the window opens.
        if(mFan || mHot==Tools || mThrown[Tools])Lent::asked[AeloVoid::MAP+i]=mNow;
    }
    const bool voice=LLVoiceClient::getInstance()->voiceEnabled();
    s.small[Talk-Alerts].on=voice;
    s.small[Volume-Alerts].on=!gSavedSettings.getBOOL("MuteAudio");
    if(voice && voiceOn() && gAgentID.notNull())
        s.small[Talk-Alerts].k=llmax(s.small[Talk-Alerts].k,.35f+.6f*unit(3.f*LLVoiceClient::getInstance()->getCurrentPower(gAgentID)));
    s.tools[Tools].open=mFan;

    AeloVoid::Input in;
    in.x=F32(mouse.mX);in.y=F32(mH-mouse.mY);
    in.tool=!panel() && mHot>=0 && mHot<=Tools?mHot:-1;
    in.trinket=mHot>=Alerts && mHot<=Cog?mHot-Alerts:-1;
    in.hole=mHot==Hole || feeding;in.word=mHot==Word;
    in.dragging=carrying;in.gripped=mGripped;in.calm=!mMotion;in.covered=covered || panel();
    AeloVoid::show(F32(mW),F32(mH),mK,in,dt);
    if(mStills)
    {
        // Nothing is broken then. The same things happen, painted.
        if(!s.ready() || s.W!=F32(mW) || s.H!=F32(mH) || std::abs(s.k-mK)>.004f)s.build(F32(mW),F32(mH),mK);
        if(!s.playing){s.calm=true;s.begin();}
        in.calm=true;
        s.step(dt,in);
    }
    if(!mApplied && usable() && s.intro>=1.f)
    {
        mApplied=true;
        // How broken you left it.
        mQuiet=mNow+2.5;
        if(!mStills)s.want=llclamp(gSavedSettings.getF32("AeloVoidBroken"),.12f,1.f);
    }
    for(const auto& each:s.sounds)sound(each.name,each.index);
    s.sounds.clear();
    news();
    // What was thrown has reached the glass.
    for(S32 i=0;i<=Tools;++i)if(mThrown[i] && (s.landed(i) || s.calm))
    {
        mThrown[i]=false;
        if(!mFocused)continue;
        if(i==Tools)toggleFan(true);
        else {sound("shatter");open(i);}
    }
    if(mGo!=None && mNow>=mGoAt)
    {
        const S32 which=mGo;
        toggleFan(false);
        openMore(which);
    }
}
