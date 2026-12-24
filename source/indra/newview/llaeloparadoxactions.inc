// SPDX-License-Identifier: LGPL-2.1-only
// What the pointer does in PARADOX: the tools on the clock, its hand that cuts
// time and windows, and the way back to where you have been.

// ---------------------------------------------------------------- the hand
void Grasp::toHud(S32& x,S32& y) const
{
    S32 a=0,b=0;
    localPointToScreen(x,y,&a,&b);
    mHud->screenPointToLocal(a,b,&x,&y);
}
bool Grasp::under(S32 x,S32 y,MASK mask)
{
    if(!getParent())return false;
    mAside=true;
    const bool some=getParent()->handleHover(x+getRect().mLeft,y+getRect().mBottom,mask);
    mAside=false;
    return some;
}
// The same click again, for what lies under the hand.
void Grasp::pass(S32 x,S32 y,MASK mask)
{
    S32 a=0,b=0;
    localPointToScreen(x,y,&a,&b);
    const auto& scale=LLUI::getScaleFactor();
    const LLCoordGL at(ll_round(a*scale.mV[VX]),ll_round(b*scale.mV[VY]));
    bool world=false;
    mAside=true;
    for(const bool down:{true,false})gViewerWindow->handleAnyMouseClick(gViewerWindow->getWindow(),at,mask,CLICK_LEFT,down,world);
    mAside=false;
}
bool Grasp::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mAside || !mHud || !mHud->holding())return false;
    S32 a=x,b=y;
    toHud(a,b);
    const bool covered=mHud->coveredAt(a,b);
    mPass=covered || (AeloParadox::scene().hot==Hit() && under(x,y,mask));
    if(!mHud->press(a,b,mPass))return false;
    gFocusMgr.setMouseCapture(this);
    return true;
}
bool Grasp::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mAside || !mHud || !hasMouseCapture())return false;
    S32 a=x,b=y;
    toHud(a,b);
    const bool pass_=mPass;
    mPass=false;
    // Whatever happens now may close this theme, so it lets go first.
    const bool done=mHud->lift(a,b);
    if(hasMouseCapture())gFocusMgr.setMouseCapture(nullptr);
    if(!done && pass_)pass(x,y,mask);
    return true;
}
bool Grasp::handleHover(S32 x,S32 y,MASK)
{
    if(mAside || !mHud || !hasMouseCapture())return false;
    S32 a=x,b=y;
    toHud(a,b);
    mHud->glide(a,b);
    return true;
}
bool Grasp::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mAside || !mHud || !mHud->holding())return false;
    // Time stands still out there: no menu for somebody who is not really there now.
    return !under(x,y,mask);
}
bool Grasp::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(mAside || !mHud || !mHud->holding())return false;
    S32 a=x,b=y;
    toHud(a,b);
    if(mHud->coveredAt(a,b))return false;
    return mHud->wheel(a,b,clicks) || !under(x,y,MASK_NONE);
}
void Grasp::onMouseCaptureLost()
{
    mPass=false;
    if(mHud)mHud->drop();
}
void Grasp::draw(){if(mHud)mHud->drawHand();}

void Hud::hold()
{
    auto& s=scene();
    AeloParadox::Hand at;
    const bool out=usable() && !mStills && AeloParadox::hand(at),mine=s.blade && usable() && !mStills;
    auto* view=static_cast<Grasp*>(mGrasp.get());
    if(out && !view)
    {
        LLView::Params p;
        p.name("Paradox hand");
        p.rect(gViewerWindow->getRootView()->getLocalRect());
        p.follows.flags(FOLLOWS_ALL);
        p.mouse_opaque(false);
        view=new Grasp(p,this);
        gViewerWindow->getRootView()->addChild(view);
        mGrasp=view->getHandle();
    }
    if(view)
    {
        const bool on=out || mine;
        if(on && !view->getVisible())gViewerWindow->getRootView()->sendChildToFront(view);
        if(view->getVisible()!=on)view->setVisible(on);
    }
    // It is the pointer now. Another window of the computer gets the usual one.
    const bool hide=mine && mFocused && !LLModalDialog::activeCount();
    if(hide)
    {
        if(!mHidden || !gViewerWindow->getCursorHidden())gViewerWindow->hideCursor();
        mHidden=true;
    }
    else if(mHidden)
    {
        gViewerWindow->showCursor();
        mHidden=false;
    }
}
void Hud::release()
{
    endVoice();
    Lent::chord.on=false;
    if(auto* view=mGrasp.get())
    {
        if(gFocusMgr.getMouseCapture()==view)gFocusMgr.setMouseCapture(nullptr);
        view->setVisible(false);
    }
    if(mHidden)gViewerWindow->showCursor();
    mHidden=false;
}
void Hud::letGo()
{
    mSlide=None;
    if(mPressing)drop();
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}
bool Hud::coveredAt(S32 x,S32 y) const
{
    S32 a=0,b=0;
    localPointToScreen(x,y,&a,&b);
    const auto lies=[&](const LLView* view){return view && view->isInVisibleChain() && view->calcScreenRect().pointInRect(a,b);};
    if(lies(gFocusMgr.getTopCtrl()))return true;
    if(gFloaterView)for(LLView* child:*gFloaterView->getChildList())if(dynamic_cast<LLFloater*>(child) && lies(child))return true;
    return false;
}

// ---------------------------------------------------------------- pressing
bool Hud::press(S32 x,S32 y,bool covered)
{
    auto& s=scene();
    if(!usable() || !s.down(F32(x),F32(mH-y),covered))return false;
    mPressing=true;
    if(covered)return true;
    const Hit at=s.what(F32(x),F32(mH-y));
    if(at.on!=On::None)AurexaAudio::reserveSignatureClick();
    if(at==Hit{On::Small,Talk-Alerts} && LLVoiceClient::getInstance()->voiceEnabled())mTalking=mLaunch("speak",false);
    return true;
}
bool Hud::lift(S32 x,S32 y)
{
    mPressing=false;
    const bool talked=mTalking;
    endVoice();
    const Act act=scene().up(F32(x),F32(mH-y));
    if(act.what==Act::Click){if(!talked)chosen(act.at);return true;}
    if(act.what==Act::Stroke){slash();return true;}
    return act.what!=Act::Nothing || talked;
}
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mPressing || mSlide!=None)return true;
    const S32 id=hit(x,y);
    if(id!=None)AurexaAudio::reserveSignatureClick();
    if(mSettings && id==None && !mPanel.pointInRect(x,y)){settings();return true;}
    if(mFocused && (id==Size || (id>=Torn && id<=Hue)))
    {
        mButton[id]->setFocus(true);
        if(x>=(id==Size?mSize.from:mFrom)-14.f){mSlide=id;gFocusMgr.setMouseCapture(this);slide(x);}
        return true;
    }
    if(id==None && !mSettings && mFocused && usable())
    {
        auto& s=scene();
        // Whoever has seen it begin before need not wait.
        if(s.intro<1.f && !mStills){s.finish();return true;}
        if(press(x,y,false)){gFocusMgr.setMouseCapture(this);return true;}
    }
    return LLPanel::handleMouseDown(x,y,mask) || (mSettings && mPanel.pointInRect(x,y));
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id==Size){mSize.reset(mNow);sound("tick");return true;}
    if(id>=Torn && id<=Hue)
    {
        if(auto control=gSavedSettings.getControl(valueKey(id)))control->resetToDefault(true);
        sound("tick");
        return true;
    }
    if(id==Place){LLFloaterReg::toggleInstance("world_map");return true;}
    if(!mSettings && usable())
    {
        const Hit at=scene().what(F32(x),F32(mH-y));
        if(at.on==On::Small)
        {
            static constexpr const char* other[]={"notification_well_window","chat_voice","aelo_volume_mixer","aelo_search_everything","aurexa_theme"};
            sound("tick");
            LLFloaterReg::showInstance(other[at.i]);
            return true;
        }
        if(at.on==On::Hub){settings();return true;}
        if(at.on!=On::None)return true;
    }
    return LLPanel::handleRightMouseDown(x,y,mask) || (mSettings && mPanel.pointInRect(x,y));
}
bool Hud::wheel(S32 x,S32 y,S32 clicks)
{
    if(!clicks || mSettings || !usable())return false;
    auto& s=scene();
    const Hit at=s.what(F32(x),F32(mH-y));
    const S32 way=clicks>0?1:-1;
    if(at.on==On::Cut){s.turn(at.i,way);return true;}
    if(at.on==On::Hub || at.on==On::Tool || at.on==On::Coil){s.windBy(clicks);return true;}
    return s.broke || s.blade;
}
bool Hud::key(KEY code,MASK mask,bool)
{
    auto& s=scene();
    const S32 way=code==KEY_LEFT || code==KEY_DOWN?-1:code==KEY_RIGHT || code==KEY_UP?1:0;
    if(way && mask==MASK_NONE && mSettings)
        for(const S32 row:{Torn,Slips,Hue,Size})if(mButton[row]->hasFocus()){nudge(row,way);return true;}
    if(code!=KEY_ESCAPE)return false;
    if(mSlide!=None || mPressing){letGo();return true;}
    if(AeloParadox::flying()){gAgent.teleportCancel();return true;}
    if(mSettings){settings();return true;}
    if(!usable())return false;
    if(!mStills && s.intro<1.f){s.finish();return true;}
    if(s.flight.on)return true;
    if(s.broke){s.mend();return true;}
    if(s.blade || s.openCuts()){s.put();return true;}
    return false;
}

// ---------------------------------------------------------------- cutting
// What the hand may go through: free windows that can be closed. A question
// stays until it is answered.
bool Hud::severs(LLFloater& w)
{
    return !w.isDead() && gFloaterView && w.getParent()==gFloaterView && w.getVisible() && !w.isMinimized() &&
        !w.aeloWorkspaceHidden() && !w.isDependent() && !w.getIsChrome() && w.isCloseable() && !dynamic_cast<LLModalDialog*>(&w);
}
void Hud::slash()
{
    auto& s=scene();
    struct Part {LLHandle<LLFloater> window;LLRect box;bool closes=false,in=false;Point from,to;};
    std::vector<Part> parts;
    // The one in front comes first, and only that one is cut where two overlap.
    if(gFloaterView && !s.broke)for(LLView* child:*gFloaterView->getChildList())
        if(auto* w=dynamic_cast<LLFloater*>(child);w && w->getVisible() && !w->isMinimized())
        {
            LLRect box=w->calcScreenRect();
            const F32 zoom=w->aeloWindowScale();
            box.mRight=box.mLeft+ll_round(box.getWidth()*zoom);box.mBottom=box.mTop-ll_round(box.getHeight()*zoom);
            parts.push_back({w->getHandle(),box,severs(*w)});
        }
    S32 left=0,low=0;
    localPointToScreen(0,0,&left,&low);
    F32 all=0.f,spent=0.f;
    for(size_t i=1;i<s.stroke.size();++i)
    {
        const Point a=scr(s.stroke[i-1].x,s.stroke[i-1].y),b=scr(s.stroke[i].x,s.stroke[i].y);
        const F32 length=std::hypot(b.x-a.x,b.y-a.y);
        const S32 steps=llclamp(S32(length/5.f),1,400);
        all+=length;
        for(S32 j=0;j<=steps;++j)
        {
            const F32 t=F32(j)/steps;
            const Point p{left+mixed(a.x,b.x,t),low+mH-mixed(a.y,b.y,t)};
            for(auto& part:parts)
            {
                if(p.x<=part.box.mLeft || p.x>=part.box.mRight || p.y<=part.box.mBottom || p.y>=part.box.mTop)continue;
                if(!part.in){part.in=true;part.from=p;}
                part.to=p;
                spent+=length/(steps+1);
                break;
            }
        }
    }
    S32 cut=0;
    for(auto& part:parts)
    {
        const F32 x=part.to.x-part.from.x,y=part.to.y-part.from.y,length=std::hypot(x,y);
        auto* w=part.window.get();
        if(!part.in || !part.closes || length<llmin(90.f,.5f*llmin(part.box.getWidth(),part.box.getHeight())) || !w || w->isDead())continue;
        const F32 nx=-y/length,ny=x/length;
        Lent::chord={true,nx,ny,nx*part.from.x+ny*part.from.y};
        w->closeFloater();
        Lent::chord.on=false;
        w=part.window.get();
        if(!w || w->isDead() || !w->getVisible())++cut;
    }
    if(cut)
    {
        mSnipAt=mNow;
        s.jolt=llmax(s.jolt,.45f);
        sound("snip");
    }
    s.slash(all>0.f?spent/all:0.f);
}

// ---------------------------------------------------------------- the tools
const char* Hud::registry(S32 tool)
{
    static constexpr const char* list[]={"aelo_inventory_flow","aelo_outfits","im_container","aelo_people","aelo_photo_studio","places","aurexa_environment",nullptr,
        "world_map",nullptr,"aurexa_theme","aelo_volume_mixer","aelo_search_everything","aelo_graphics","build","aelo_settings"};
    return list[tool];
}
void Hud::open(S32 tool)
{
    // One that is in front already is put away again.
    if(const char* id=registry(tool);id && gFloaterView)
        if(auto* w=LLFloaterReg::findInstance(id);w && w->isInVisibleChain() && !w->isMinimized() && !w->getHost() &&
            gFloaterView->getFrontmost()==w && w->isCloseable()){w->closeFloater();return;}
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
        case Map:LLFloaterReg::showInstance("world_map");break;
        case Profile:LLAvatarActions::showProfile(gAgentID);break;
        case Themes:LLFloaterReg::showInstance("aurexa_theme");break;
        case Mixer:LLFloaterReg::showInstance("aelo_volume_mixer");break;
        case Search:LLFloaterAeloSearchEverything::show();break;
        case Graphics:LLFloaterReg::showInstance("aelo_graphics");break;
        case Build:ok=mLaunch("build",false);break;
        case Settings:LLFloaterReg::showInstance("aelo_settings");break;
        default:return;
    }
    if(!ok)hint("This tool is unavailable");
}
void Hud::chosen(const Hit& at)
{
    switch(at.on)
    {
        case On::Hub:activate(Clock);break;
        case On::Tool:activate(at.i);break;
        case On::Small:activate(Alerts+at.i);break;
        case On::Splinter:visit(at.i,On::Splinter);break;
        case On::Side:visit(at.i,On::Side);break;
        case On::Cut:if(const auto* c=scene().find(at.i))visit(c->slot,On::Cut,at.i);break;
        default:break;
    }
}
// Back to where you were. A cut into this same place in another age leads
// nowhere: it closes again.
void Hud::visit(S32 slot,On from,S32 cut)
{
    auto& s=scene();
    if(mStills && !s.slots[slot].place)return;
    if(!s.slots[slot].place)
    {
        if(from==On::Splinter)s.peek(slot);
        else if(from==On::Cut)s.closeCut(cut);
        else s.mend();
        hint("This is the same place, in another age.","Teleport somewhere, and the place you leave is kept here.",5.f);
        return;
    }
    if(mStills)
    {
        if(Kept::go(slot)==Kept::Going::Yes)return;
        hint("You cannot go there right now.");
        return;
    }
    switch(AeloParadox::depart(slot))
    {
        case Kept::Going::Yes:mUntil=0.;break;
        case Kept::Going::Here:hint("You are here.");break;
        case Kept::Going::Blocked:hint("You cannot leave right now.");break;
        case Kept::Going::Nowhere:hint("You cannot go there right now.");break;
    }
}
void Hud::activate(S32 id)
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !mFocused || !usable())return;
    auto& s=scene();
    if(id<Clock && s.busy())return;
    if(id<Alerts)
    {
        AeloParadox::Scene::struck(s.tools[id],9.f);
        if(id==Moments)
        {
            // All of them at once.
            if(mStills)hint("Time cannot be broken on this computer.","Your last places are in the window Places.",5.f);
            else if(s.broke)s.mend();
            else s.breakNow();
            return;
        }
        sound("select",id%8);
        open(id);
        return;
    }
    if(id<Clock)
    {
        AeloParadox::Scene::struck(s.small[id-Alerts],8.f);
        if(id!=Cog)sound("tick");
    }
    if(id>=Gem && id<Balance){visit(id-Gem,On::Splinter);return;}
    switch(id)
    {
        case Alerts:LLFloaterReg::toggleInstance("notification_well_window");return;
        case Talk:if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;
        case Volume:gSavedSettings.setBOOL("MuteAudio",!gSavedSettings.getBOOL("MuteAudio"));return;
        case Find:LLFloaterAeloSearchEverything::show();return;
        case Cog:case Close:settings();return;
        case Clock:
            if(mStills)hint("The hand stays on the clock on this computer.");
            else if(s.broke)s.mend();
            else if(s.blade)s.put();
            else {if(mSettings)settings();s.take();}
            return;
        case Balance:sound("tick");gSavedSettings.setBOOL("ObscureBalanceInStatusBar",!gSavedSettings.getBOOL("ObscureBalanceInStatusBar"));mReadAt=0.;return;
        case Place:if(AurexaRLV::blocked("showloc") || !mLaunch("places",false))hint("Places unavailable");else sound("tick");return;
        default:break;
    }
    if(id<Choice || id==Size || (id>=Torn && id<=Hue))return;
    if(id==Motion || id==Sound || id==Keep)
    {
        const char* key=id==Motion?"AeloParadoxMotion":id==Sound?"AeloParadoxSounds":"AeloParadoxKeep";
        const bool on=!gSavedSettings.getBOOL(key);
        if(id==Sound && !on)sound("lock");
        gSavedSettings.setBOOL(key,on);
        if(id!=Sound || on)sound("lock");
        if(id==Keep && !on)hint("The pictures of your last places are gone.");
        return;
    }
    settings();
    if(id==List){if(mDirectory)mDirectory();}
    else LLFloaterReg::showInstance(id==Look?"aurexa_theme":"notification_well_window");
}
void Hud::slide(S32 x)
{
    if(mSlide==Size){mSize.slide(x);return;}
    if(mSlide<Torn || mSlide>Hue)return;
    const F32 v=unit((x-mFrom)/llmax(1.f,mTo-mFrom)),was=gSavedSettings.getF32(valueKey(mSlide));
    if(S32(20.f*v)!=S32(20.f*was))sound("tick");
    gSavedSettings.setF32(valueKey(mSlide),v);
}
void Hud::nudge(S32 row,S32 steps)
{
    if(row==Size)mSize.nudge(steps,mNow);
    else gSavedSettings.setF32(valueKey(row),unit(.05f*(ll_round(20.f*gSavedSettings.getF32(valueKey(row)))+steps)));
    sound("tick");
}

// ---------------------------------------------------------------- what is read
void Hud::refresh()
{
    mReadAt=mNow+.45;
    const auto* region=gAgent.getRegion();
    mPlace=AurexaRLV::blocked("showloc")?"Location hidden":region?region->getName():"World";
    // Its clock stands still as long as time does.
    if(mClock.empty() || scene().stopped.to<.5f || mStills)
    {
        LLSD values;values["datetime"]=S32(time_corrected());
        mClock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
            "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
        LLStringUtil::format(mClock,values);
    }
    mCrowd.clear();
    if(region && !AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("shownearby"))
    {
        uuid_vec_t near_by;
        std::vector<LLVector3d> places;
        LLWorld::getInstance()->getAvatars(&near_by,&places,gAgent.getPositionGlobal(),100.f);
        mCrowd=llformat("  ·  %d nearby",S32(std::count_if(near_by.begin(),near_by.end(),[](const LLUUID& id){return id!=gAgentID;})));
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
    if(unread>mUnread)
    {
        mBadge=0.f;
        if(usable() && !scene().busy() && mMotion)
        {
            AeloParadox::Scene::struck(scene().tools[Chat],5.f);
            AeloParadox::Scene::struck(scene().small[0],5.f);
            sound("bell");
        }
    }
    mUnread=unread;
}
// A window appears, or it is gone.
void Hud::windows(bool first)
{
    auto& s=scene();
    bool came=false,went=false;
    for(S32 i=0;i<AeloParadox::TOOLS;++i)
    {
        const char* id=registry(i);
        const bool on=i==Moments?s.broke:id && LLFloaterReg::instanceVisible(id);
        if(i!=Moments){came=came || (on && !mShown[i]);went=went || (!on && mShown[i]);}
        mShown[i]=s.tools[i].open=on;
    }
    if(first || s.busy())return;
    if(came)sound("open");
    else if(went && mNow-mSnipAt>.4)sound("close");
}
// A few words the first time something happens.
void Hud::news()
{
    auto& s=scene();
    if(mNews==s.news)return;
    mNews=s.news;
    using News=AeloParadox::Scene::News;
    const U32 bit=1u<<U32(s.said);
    if(mTold & bit)return;
    mTold|=bit;
    const auto cut=std::find_if(s.cuts.rbegin(),s.cuts.rend(),[](const AeloParadox::Cut& c){return !c.dead;});
    const bool been=cut!=s.cuts.rend() && s.slots[cut->slot].place;
    switch(s.said)
    {
        case News::Stopped:hint("Time stands still.","Drag to cut it open. Click the clock or press Esc, and it runs again.",7.f);break;
        case News::First:
            hint(been?"You have been there.":"This same place, in another age.",
                 been?"Scroll on the cut for another day. Click it to go back.":"Places you teleport away from show up here. Scroll on the cut for another age.",8.f);
            break;
        case News::Second:hint("One more, and the whole screen breaks.",std::string(),5.f);break;
        case News::Broken:hint("Time could not hold.","Every side of the screen is another moment. Click one to go there, or the clock to mend it.",8.f);break;
        default:break;
    }
}

// ---------------------------------------------------------------- where everything is
void Hud::layout()
{
    mBox={};
    auto& s=scene();
    const F32 k=s.k;
    if(usable())
    {
        const auto around=[&](Point p,F32 a,F32 b){return LLRect(ll_round(p.x-a),ll_round(mH-p.y+b),ll_round(p.x+a),ll_round(mH-p.y-b));};
        // The plaque is as wide as its words.
        const F32 title=llmax(19.f*k,13.5f),line=llmax(13.f*k,11.f),money=llmax(16.f*k,12.5f);
        const F32 purse=measure(mBalance,money,Face::Bold)/k+52.f;
        const F32 most=llmax(200.f,llmin(520.f,mW/k-purse-60.f));
        const F32 words=llclamp(llmax(measure(mPlace,title,Face::Bold),measure("Stopped at "+mClock+mCrowd,line,Face::Plain))/k,180.f,most);
        const F32 wide=words+44.f+purse;
        if(std::abs(wide-mWide)>3.f || std::abs(purse-mPurse)>1.f){mWide=wide;mPurse=purse;}
        AeloParadox::plaque(mWide,mPurse);
        const F32 name_=px(14.f);
        for(S32 i=0;i<AeloParadox::TOOLS;++i)s.tools[i].wide=(measure(labels[i],name_,Face::Bold)+1.45f*name_)/k;

        const F32 seen=shown();
        if(seen>.6f)
        {
            const Point corner=clk(14.f,11.f);
            const S32 split=ll_round(corner.x+(mWide-mPurse)*k),top=mH-ll_round(corner.y),low=mH-ll_round(corner.y+62.f*k);
            mBox[Place]=LLRect(ll_round(corner.x),top,split,low);
            mBox[Balance]=LLRect(split,top,ll_round(corner.x+mWide*k),low);
        }
        if(seen>.6f && !s.busy())
        {
            for(S32 i=0;i<AeloParadox::TOOLS;++i)
            {
                const auto& t=s.tools[i];
                // The keyboard reaches all of them: the clock winds itself there.
                if(t.s>-.4f && t.s<AeloParadox::SHOWN-.4f)mBox[i]=around(clk(t.x,t.y),46.f*t.seat.k*k,46.f*t.seat.k*k);
                else mBox[i]=around(clk(s.coX,s.coY),8.f,8.f);
            }
            for(S32 i=0;i<AeloParadox::SMALL;++i)mBox[Alerts+i]=around(clk(s.small[i].x,s.small[i].y),26.f*k,26.f*k);
            mBox[Clock]=around(clk(s.coX,s.coY),AeloParadox::Scene::coR*.24f*k,AeloParadox::Scene::coR*.24f*k);
            if(!mStills)for(S32 i=0;i<AeloParadox::SLOTS;++i)
            {
                const auto& g=s.splinters[i];
                if(g.on>=1.f)mBox[Gem+i]=around(clk(g.x.x,g.seatY),g.w.x*.46f*k,g.w.x*.3f*k);
            }
        }
        // Its own window has a size of its own: see SignatureSize::Line.
        const F32 p=llclamp(mSize.sheet>0.f?mSize.sheet:k,.5f,1.5f);
        const F32 u=mUnit=llclamp(llmin(p,(mH-20.f)/372.f),.80f,1.25f);
        const S32 wide_=llmin(ll_round(326.f*u),mW-24),tall=llmin(ll_round(356.f*u),mH-12),rows_=Count-Choice;
        const S32 left=llmin(ll_round(74.f*k)+4,mW-wide_-12),middle=mH-ll_round(s.small[2].y*k);
        const S32 top=llclamp(middle+tall/2,tall+6,mH-6);
        mPanel=LLRect(left,top,left+wide_,top-tall);
        mFrom=left+142.f*u;mTo=mPanel.mRight-76.f*u;
        mSize.run(mFrom,mTo);
        if(mSettings)
        {
            mBox[Close]=centered(mPanel.mRight-ll_round(24.f*u),top-ll_round(26.f*u),32,32);
            const S32 first=top-ll_round(52.f*u),step=(tall-ll_round(66.f*u))/rows_;
            for(S32 i=0;i<rows_;++i)mBox[Choice+i]=LLRect(left+ll_round(12.f*u),first-i*step,mPanel.mRight-ll_round(12.f*u),first-(i+1)*step);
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

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mOwner!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
        !AeloHudPack::reduceDockMotion() && gSavedSettings.getBOOL("AeloParadoxMotion");
    if(first){sleep();mOwner=gAgentID;mLogin=gAgent.getSessionID();}
    auto& s=scene();
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    if((mPressing || mSlide!=None) && (!mFocused || LLModalDialog::activeCount() || w!=mW || h!=mH))
    {
        letGo();
        if(auto* view=mGrasp.get();view && gFocusMgr.getMouseCapture()==view)gFocusMgr.setMouseCapture(nullptr);
    }
    mW=w;mH=h;
    if(mTalking && (!mFocused || !mPressing || LLModalDialog::activeCount()))endVoice();
    mNow=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mLast=mNow;
    const bool hide=!canRead();
    if(mPrivate!=hide){mPrivate=hide;mReadAt=0.;}
    if(mNow>=mReadAt)refresh();
    mAge+=dt;if(mAge>3600.f)mAge-=3600.f;
    const auto way=gAgent.getTeleportState();
    mAsked=AeloParadox::flying() && (way==LLAgent::TELEPORT_PENDING || way==LLAgent::TELEPORT_START || way==LLAgent::TELEPORT_REQUESTED)?mAsked+dt:0.f;
    mBadge+=dt;mSheet=mMotion?llmin(9.f,mSheet+dt):9.f;
    if(mMotion)mMouth.step(mSettings?1.f:0.f,dt,120.f,21.f);else mMouth.snap(mSettings?1.f:0.f);

    mSize.step(fitOf(mW,mH),mSettings,mSlide==Size,mHot==Size,mNow,dt,mMotion);
    mK=fitOf(mW,mH).now();
    // Without the shaders the paintings hang there instead. They are given a
    // moment to be made first.
    const auto ready=AeloParadox::ready();
    mWaited=ready==AeloParadox::Ready::Waiting?mWaited+llmin(dt,.05f):0.f;
    // Another view of the world may leave no picture to tear, too.
    mUndrawn=ready==AeloParadox::Ready::Yes && !Lent::on()?mUndrawn+llmin(dt,.05f):0.f;
    mStills=ready==AeloParadox::Ready::No || mWaited>20.f || mUndrawn>2.f;
    // A question has to be answered with the usual pointer.
    if(s.blade && LLModalDialog::activeCount())s.put();

    layout();
    mCovered=covered;
    mHot=mSlide!=None?mSlide:covered || !mFocused || mPressing || s.blade?None:hit(mouse.mX,mouse.mY);
    S32 focus=None;
    for(S32 i=0;i<Count;++i)
    {
        const auto* b=mButton[i];
        const bool lit=b && b->getVisible() && b->hasFocus();
        if(lit)focus=i;
        mHover[i]+=((i==mHot || lit?1.f:0.f)-mHover[i])*(mMotion?1.f-std::exp(-dt*15.f):1.f);
    }
    for(S32 i=0;i<3;++i)
    {
        const F32 to=set(i==0?Motion:i==1?Sound:Keep)?1.f:0.f;
        mSwitch[i]+=(to-mSwitch[i])*(mMotion && !first?1.f-std::exp(-dt*14.f):1.f);
    }
    AeloParadox::Input in;
    if(focus!=None && focus<Balance && !mSettings)
    {
        in.focus=focus<Alerts?Hit{On::Tool,focus}:focus<Clock?Hit{On::Small,focus-Alerts}:focus==Clock?Hit{On::Hub,0}:Hit{On::Splinter,focus-Gem};
        if(focus<=Clock)s.named=s.time+2.f;
        if(focus<Alerts && focus!=mFocus)s.bring(focus);
    }
    mFocus=focus;

    const bool voice=LLVoiceClient::getInstance()->voiceEnabled();
    s.small[Talk-Alerts].on=voice;
    s.small[Volume-Alerts].on=!gSavedSettings.getBOOL("MuteAudio");
    if(voice && voiceOn() && gAgentID.notNull())
        s.small[Talk-Alerts].k=llmax(s.small[Talk-Alerts].k,.35f+.6f*unit(3.f*LLVoiceClient::getInstance()->getCurrentPower(gAgentID)));

    static LLCachedControl<F32> torn(gSavedSettings,"AeloParadoxTorn",.6f),slips(gSavedSettings,"AeloParadoxSlips",.5f),hue(gSavedSettings,"AeloParadoxHue",0.f);
    in.x=F32(mouse.mX);in.y=F32(mH-mouse.mY);
    in.covered=covered || !mFocused;in.away=mSettings;in.calm=!mMotion || mStills;
    in.torn=unit(torn);in.slips=unit(slips);in.hue=unit(hue);
    AeloParadox::show(F32(mW),F32(mH),mK,in,dt);
    if(mStills)
    {
        s.blade=false;
        if(s.broke)s.mend();
    }
    if(mStills && ready!=AeloParadox::Ready::Yes)
    {
        // Nothing is torn then. The same things are there, painted.
        if(!s.ready() || s.W!=F32(mW) || s.H!=F32(mH) || std::abs(s.k-mK)>.004f)s.build(F32(mW),F32(mH),mK);
        if(!s.playing){s.calm=true;s.begin();}
        s.step(dt,in);
    }
    windows(first);
    for(const auto& each:s.sounds)sound(each.name,each.index);
    s.sounds.clear();
    news();
    hold();
}
