// SPDX-License-Identifier: LGPL-2.1-only
// Wild Card's pocket keeps actual window instances. The viewer still owns
// minimization, focus, drafts, Spaces membership and the restore rectangle.
class Pocket final : public LLPanel, public AeloPocketDrag::Receiver
{
    enum : S32 { Face, Previous, Next, Controls };
    struct Ticket
    {
        LLHandle<LLFloater> window;
        F64 snapshot=-1.;
    };
    struct FaceInfo
    {
        const char* registry;
        const char* label;
        Icon icon;
        bool snapshot;
    };
    // No window titles from the resident, IM participants or service pages.
    // Only a short list of known native windows can contribute image pixels.
    static const FaceInfo* info(LLFloater& window)
    {
        static constexpr FaceInfo list[]={
            {"inventory","Inventory",Icon::Folder,true},
            {"aelo_inventory_window","Inventory",Icon::Folder,true},
            {"aelo_inventory_flow","Inventory",Icon::Folder,true},
            {"aurexa_inventory","Inventory",Icon::Folder,true},
            {"appearance","Outfits",Icon::Outfit,true},
            {"aelo_outfit_catalog","Lookbook",Icon::Lookbook,false},
            {"im_container","Chat",Icon::Chat,false},
            {"nearby_chat","Nearby",Icon::Nearby,false},
            {"people","People",Icon::People,false},
            {"places","Places",Icon::Pin,false},
            {"aelo_go_to","Go to",Icon::Pin,false},
            {"destinations","Discover",Icon::Discover,false},
            {"world_map","Map",Icon::Map,false},
            {"mini_map","Radar",Icon::Minimap,false},
            {"aurexa_home","Home",Icon::Home,false},
            {"aurexa_theme","Themes",Icon::Palette,true},
            {"aurexa_shop","Shop",Icon::Shop,false},
            {"aurexa_graphics","Graphics",Icon::Renderer,true},
            {"aurexa_environment","Sky",Icon::Sky,true},
            {"aurexa_creator","Creator",Icon::Creator,false},
            {"aurexa_ao","AO",Icon::Animation,false},
            {"aurexa_pose","Poses",Icon::Pose,true},
            {"aelo_volume_mixer","Mixer",Icon::Speaker,false},
            {"aelo_settings","Settings",Icon::Settings,false},
            {"preferences","Settings",Icon::Settings,false}
        };
        for(const auto& entry:list)
            if(window.getInstanceName()==entry.registry)return &entry;
        return nullptr;
    }
    static bool live(LLFloater& w)
    {
        return !w.isDead() && gFloaterView && w.getParent()==gFloaterView && w.getVisible() &&
            !w.aeloWorkspaceHidden() && !w.isDependent() && !w.isDocked() && !w.isTornOff() &&
            RPSpaces::Providers::eligible(w) && info(w);
    }
    static bool eligible(LLFloater& w)
    {
        return live(w) && w.isMinimizeable() && w.getCanDrag() && !w.isMinimized();
    }
    static bool privateView()
    {
        return AurexaRLV::blocked("showloc") || AurexaRLV::blocked("shownames") ||
               AurexaRLV::blocked("showinv") || AurexaRLV::blocked("showhovertext");
    }
    static bool canRestore(LLFloater& w)
    {
        const auto* face=info(w);
        if(!face)return false;
        switch(face->icon)
        {
            case Icon::Pin:case Icon::Map:case Icon::Minimap:case Icon::Discover:
                if(AurexaRLV::blocked("showloc"))return false;
                return face->icon!=Icon::Pin || !AurexaRLV::blocked("showinv");
            case Icon::Folder:case Icon::Lookbook:case Icon::Outfit:return !AurexaRLV::blocked("showinv");
            case Icon::People:case Icon::Chat:case Icon::Nearby:return !AurexaRLV::blocked("shownames");
            default:return true;
        }
    }

    Theatre& mArt;
    LLUUID mOwner;
    LLButton* mButton[Controls]{};
    LLRect mZone[Controls]{},mRack,mDrop,mBefore,mSource;
    std::vector<Ticket> mCards;
    LLHandle<LLFloater> mFollowing,mPending,mPressed;
    S32 mPage=0,mBeginX=0,mBeginY=0,mFlickX=0,mFlickY=0,mLift=0,mBack=0;
    bool mActive=false,mCovered=true,mMotion=false,mNight=false,mReady=false,mHot=false,mMini=false;
    F32 mClock=0.f,mFold=-1.f,mTurn=-1.f;
    F64 mDropped=-1.,mStamp=-1.;

    bool available() const
    {
        return mActive && mOwner.notNull() && mOwner==gAgentID && isInVisibleChain() &&
               gFocusMgr.getAppHasFocus() && !gFocusMgr.getTopCtrl() && !LLModalDialog::activeCount() &&
               !RPSpaces::overviewActive();
    }
    LLFloater* item(S32 i) const
    {
        return i>=0 && i<S32(mCards.size())?mCards[i].window.get():nullptr;
    }
    // The shared four-frame cache is owned and released by Origin. Remember
    // only the timestamp of the admitted frame, never a raw render target.
    const AeloMotionRender::Frame* picture(S32 i) const
    {
        auto* w=item(i);
        if(!w || !w->isMinimized() || !live(*w) || mCards[i].snapshot<0. ||
           mOwner!=gAgentID || privateView() || !gFocusMgr.getAppHasFocus())return nullptr;
        for(const auto& frame:AeloMotionRender::frames)
            if(frame.view.get()==w && frame.captured==mCards[i].snapshot && frame.target.isComplete())
                return &frame;
        return nullptr;
    }
    void takePicture()
    {
        if(mReady || mPending.isDead() || AeloUIBlend::capturing)return;
        mReady=true;
        auto* w=mPending.get();
        if(!w || !eligible(*w) || !info(*w)->snapshot || !available() || privateView() ||
           gFocusMgr.getMouseCapture() || RPSpaces::Providers::media(*w) ||
           (AeloBackgroundBudget::admitThumbnail && !AeloBackgroundBudget::admitThumbnail()))return;
        const F64 start=LLTimer::getElapsedSeconds();
        if(const auto* frame=AeloMotionRender::snapshot(*w,w->calcScreenRect(),mDropped,
            [w]{if(gFloaterView)gFloaterView->aeloDrawPreview(w);}))
            mStamp=frame->captured;
        if(AeloBackgroundBudget::recordThumbnail)
            AeloBackgroundBudget::recordThumbnail(LLTimer::getElapsedSeconds()-start);
    }
    void dropWindow()
    {
        const auto handle=mPending;
        mPending.markDead();
        auto* w=handle.get();
        if(!w || !available() || mCovered || gFocusMgr.getMouseCapture() || !eligible(*w) ||
           !canRestore(*w) || pocketCount()>=perPage)return;
        // The drop point is a gesture, not a new resting position.
        if(keep(handle,mStamp,mBefore))mFold=mMotion?mClock:-1.f;
    }
    bool keep(const LLHandle<LLFloater>& handle,F64 stamp,const LLRect& place)
    {
        auto* w=handle.get();
        if(!w)return false;
        screenRectToLocal(w->calcScreenRect(),&mSource);
        mCards.insert(mCards.begin(),Ticket{handle,stamp});
        mPage=0;mTurn=mFold=-1.f;
        w->setMinimized(true);
        w=handle.get();
        if(!w || !w->isMinimized())
        {
            if(!mCards.empty() && mCards.front().window==handle)mCards.erase(mCards.begin());
            return false;
        }
        w->aeloSetLayoutRect(place);
        playSignature("pocket");
        return true;
    }
    void releaseCard()
    {
        mPressed.markDead();mLift=0;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void turnPocket(S32 delta)
    {
        if(!available() || mCovered || pocketCount()<2 || !mPressed.isDead())return;
        mPage=(mPage+pocketCount()+delta)%pocketCount();
        mTurn=mMotion?mClock:-1.f;mFold=-1.f;playSignature("shuffle");
    }
    void layoutRack(S32 bottom,S32 corner,F32 size)
    {
        const S32 width=getRect().getWidth(),height=getRect().getHeight();
        // The corner chip sits above the hand at narrow widths. The pocket
        // occupies the remaining strip below the right-hand notifications.
        const S32 baseY=llmax(corner+36,141);
        const S32 rackBottom=llmax(baseY,width<420?bottom+80:0);
        const S32 room=height-rackBottom-124;
        mMini=room<110;
        mDrop=centered(width/2,ll_round(size*.93f)+4,
                       llmin(width-24,ll_round(size*4.45f)),ll_round(size*1.70f));
        const S32 rackHeight=mMini?34:llmin(room,137);
        // Collapse to a single row on short displays. On very narrow screens
        // lift the rack to clear the walking controls above the hand.
        const S32 x=mMini?width-50:width-66;
        const S32 y=mMini?height-141:rackBottom+(rackHeight+1)/2;
        mRack=centered(x,y,mMini?88:94,rackHeight);
        if(mRack.mBottom<baseY || width<144 ||
           (mRack.mLeft<width/2+92 && mRack.mBottom<=bottom+74))mRack={};
        if(bottom<=8 || mRack.isEmpty())mDrop={};
        std::fill_n(mZone,S32(Controls),LLRect{});
        if(!mCovered && !mRack.isEmpty() && pocketCount())
        {
            const bool several=pocketCount()>1;
            if(mMini)
            {
                mZone[Face]=centered(x,y,several?34:88,34);
                if(several)
                {
                    mZone[Previous]=centered(x-31,y,26,34);
                    mZone[Next]=centered(x+31,y,26,34);
                }
            }
            else
            {
                mZone[Face]=LLRect(mRack.mLeft,mRack.mTop,mRack.mRight,mRack.mBottom+28);
                if(several)
                {
                    mZone[Previous]=centered(x-31,mRack.mBottom+13,30,26);
                    mZone[Next]=centered(x+31,mRack.mBottom+13,30,26);
                }
            }
        }
        for(S32 i=0;i<Controls;++i)
        {
            const bool visible=!mZone[i].isEmpty();
            if(visible && mButton[i]->getRect()!=mZone[i])mButton[i]->setShape(mZone[i]);
            if(mButton[i]->getVisible()!=visible)mButton[i]->setVisible(visible);
        }
    }
    void startPocketDrag(LLFloater& w,S32 x,S32 y) override
    {
        mFollowing.markDead();
        if(mDrop.isEmpty() || !available() || mCovered || !eligible(w) || !canRestore(w) || !mPending.isDead())return;
        mFollowing=w.getHandle();mBefore=w.getRect();mBeginX=x;mBeginY=y;
    }
    bool overHand(S32 x,S32 y) const
    {
        S32 a,b;
        screenPointToLocal(x,y,&a,&b);
        return mDrop.pointInRect(a,b) && llmax(std::abs(x-mBeginX),std::abs(y-mBeginY))>=18;
    }
    void endPocketDrag(LLFloater& w,S32 x,S32 y) override
    {
        const bool started=mFollowing.get()==&w;
        mFollowing.markDead();
        if(!started || !available() || mCovered || !overHand(x,y) || !eligible(w) || pocketCount()>=perPage)return;
        mPending=w.getHandle();mDropped=LLFrameTimer::getElapsedSeconds();
        mReady=false;mStamp=-1.;
    }
    LLRect pocketOrigin(const LLFloater& w) const override
    {
        if(!mActive || mRack.isEmpty() || mOwner!=gAgentID)return {};
        for(const auto& card:mCards)
            if(card.window.get()==&w)
            {
                LLRect result;
                localRectToScreen(mRack,&result);
                return result;
            }
        return {};
    }
    void paintFold(S32 index,const LLRect& target,F32 t)
    {
        // A title can be dragged almost off the bottom of the screen. Lift
        // it through the hand before turning edge-on, then deal the printed
        // back. A private window starts as a face-down card on the hand.
        const auto* frame=picture(index);
        const F32 move=smooth(t),arc=std::sin(F_PI*t),hinge=std::abs(std::cos(F_PI*t));
        const auto& start=frame?mSource:mDrop;
        const F32 rise=68.f+llmax(0.f,-.57f*start.getCenterY());
        const S32 x=ll_round(start.getCenterX()*(1.f-move)+target.getCenterX()*move);
        const S32 y=ll_round(start.getCenterY()*(1.f-move)+target.getCenterY()*move+rise*arc);
        const F32 height=start.getHeight()*(1.f-move)+(target.getHeight()-5.f)*move;
        if(t<.5f && frame)
        {
            const F32 width=(start.getWidth()*(1.f-move)+target.getWidth()*move)*hinge;
            LLRect screen;
            localRectToScreen(centered(x,y,llmax(1,ll_round(width)),llmax(1,ll_round(height))),&screen);
            auto pose=AeloOriginMotion::fit(frame->rect,screen);
            pose.pinch=.24f*arc;pose.bend=.18f*arc;
            pose.alpha=1.f;
            AeloMotionRender::composite(*frame,pose);
            return;
        }
        const F32 h=llmin(height,226.f);
        const Spot folded{F32(x),F32(y),.11f*std::sin(t*F_TWO_PI),h*hinge/CH,h/CH};
        mArt.shade(folded);
        mArt.back(folded,mBack);
    }
    void paintRack()
    {
        const auto& box=mZone[Face];
        if(box.isEmpty() || !item(mPage))return;
        const F32 t=mFold<0.f?1.f:unit((mClock-mFold)/.46f);
        const S32 x=box.getCenterX(),y=box.getCenterY()+mLift;
        const bool lit=mHot || mButton[Face]->hasFocus() || mLift>0;
        const Spot one{0.f,0.f,0.f,1.f,1.f};
        const auto enamel=[&](const LLRect& r,F32 heat)
        {
            const Ink ink;
            ink.plate(one,.5f*(r.mLeft+r.mRight),.5f*(r.mBottom+r.mTop),F32(r.getWidth()),F32(r.getHeight()),.5f*r.getHeight(),
                rgb(0x1a2146),navy,AurexaProfileDraw::mix(brass,bright,heat),1.6f);
        };
        if(mMini)
        {
            enamel(mRack,lit?1.f:0.f);
            if(pocketCount()>1)mark(info(*item(mPage))->icon,one,F32(x),F32(y),18.f,cream);
            else say(pocketName(mPage),one,F32(x),F32(y),box.getWidth()-12.f,12.f,cream);
        }
        else
        {
            const F32 h=box.getHeight()-5.f;
            const F32 turn=mMotion && mTurn>=0.f?unit((mClock-mTurn)/.24f):1.f;
            const F32 flip=std::abs(std::cos(turn*F_PI));
            const F32 k=h/CH*(lit?1.03f:1.f);
            for(S32 j=llmin(2,pocketCount()-1);j>0;--j)
                mArt.back(Spot{F32(x+j*3),F32(y),-.074f*j,h/CH,h/CH},mBack);
            if(t<1.f)paintFold(mPage,box,t);
            else
            {
                Spot c{F32(x),F32(y),0.f,k,k};
                mArt.shade(c,.45f);
                mArt.halo(c,lit?.8f:0.f);
                c.sx*=llmax(.03f,flip);
                if(turn<=.5f || flip<=.7f)mArt.back(c,mBack);
                else
                {
                    // The window itself, small, as the picture on the card.
                    {
                        const Ink ink;
                        ink.box(c,0.f,0.f,CW-7.f,CH-7.f,11.f,mNight?rgb(0x1b2350):rgb(0xfcf4e0),mNight?rgb(0x0c1130):rgb(0xefdfbd));
                    }
                    paintPreview(mPage,centered(x,y+6,ll_round(h*.56f),ll_round(h*.50f)));
                    mArt.frame(c);
                    mArt.nameplate(pocketName(mPage),c,-.5f*CH+17.f,15.f,CW-2.f,27.f);
                }
            }
            const auto foot=centered(x,mRack.mBottom+13,mRack.getWidth(),26);
            enamel(foot,lit?.6f:0.f);
            say(pocketCount()==1?"Pocket":std::to_string(mPage+1)+" / "+std::to_string(pocketCount()),
                one,F32(x),F32(foot.getCenterY()),pocketCount()==1?76.f:40.f,13.f,bright);
        }
        if(pocketCount()>1)
        {
            for(S32 i:{S32(Previous),S32(Next)})
            {
                const auto& b=mZone[i];
                const bool active=mButton[i]->hasFocus() || gFocusMgr.getMouseCapture()==mButton[i];
                if(active)plate(b,10.f,garnet);
                AeloRPDraw::icon(i==Previous?Icon::Back:Icon::Forward,
                    centered(b.getCenterX(),b.getCenterY(),14,14),active?cream:gold);
            }
        }
    }
    Pocket(const LLPanel::Params& p,Theatre& art):LLPanel(p),mArt(art)
    {
        setFollowsAll();
        mButton[Face]=headerHitControl(*this,"Restore pocketed window",[this]{restoreCard(mPage);},false);
        mButton[Previous]=headerHitControl(*this,"Previous pocketed window",[this]{turnPocket(-1);},false);
        mButton[Next]=headerHitControl(*this,"Next pocketed window",[this]{turnPocket(1);},false);
        for(auto* button:mButton)button->setVisible(false);
        mButton[Face]->setToolTip(std::string("Click or flick up to restore · scroll to browse your pocket"));
    }
public:
    // Open windows that may go in a pocket, for the Dealer's Table.
    struct Loose {LLHandle<LLFloater> window;std::string name;Icon icon;};
    std::vector<Loose> loose(S32 most) const
    {
        std::vector<Loose> result;
        if(!available() || !gFloaterView)return result;
        for(auto* child:*gFloaterView->getChildList())
        {
            auto* w=dynamic_cast<LLFloater*>(child);
            if(!w || S32(result.size())>=most || !eligible(*w) || !canRestore(*w))continue;
            result.push_back({w->getHandle(),info(*w)->label,info(*w)->icon});
        }
        return result;
    }
    bool tuck(const LLHandle<LLFloater>& handle)
    {
        auto* w=handle.get();
        return w && available() && !gFocusMgr.getMouseCapture() && eligible(*w) && canRestore(*w) && pocketCount()<perPage &&
            keep(handle,-1.,w->getRect());
    }
    static Pocket* attach(LLPanel& parent,Theatre& art)
    {
        LLPanel::Params p;
        p.name("Wild Card pocket");p.rect(parent.getLocalRect());p.mouse_opaque(false);
        auto* pocket=new Pocket(p,art);
        parent.addChild(pocket);
        return pocket;
    }
    ~Pocket() override
    {
        if(AeloPocketDrag::active==this)AeloPocketDrag::active=nullptr;
    }
    void sleep()
    {
        // Windows remain minimized through the viewer's standard path. As
        // soon as the receiver is gone their normal title bars work again.
        if(AeloPocketDrag::active==this)AeloPocketDrag::active=nullptr;
        releaseCard();
        mFollowing.markDead();mPending.markDead();mOwner.setNull();
        mActive=false;mCovered=true;mCards.clear();mPage=0;mTurn=mFold=-1.f;
        for(auto* button:mButton)button->setVisible(false);
    }
    S32 pocketCount() const {return S32(mCards.size());}
    std::string pocketName(S32 i) const
    {
        auto* w=item(i);
        return w && live(*w) && w->isMinimized()?info(*w)->label:"Window";
    }
    void paintPreview(S32 i,const LLRect& rect)
    {
        auto* w=item(i);
        if(!w || !live(*w) || !w->isMinimized() || rect.isEmpty())return;
        if(const auto* frame=picture(i))
        {
            const F32 scale=llmin(F32(rect.getWidth())/frame->rect.getWidth(),F32(rect.getHeight())/frame->rect.getHeight());
            LLRect screen;
            localRectToScreen(centered(rect.getCenterX(),rect.getCenterY(),
                llmax(1,ll_round(frame->rect.getWidth()*scale)),llmax(1,ll_round(frame->rect.getHeight()*scale))),&screen);
            auto pose=AeloOriginMotion::fit(frame->rect,screen);
            pose.alpha=1.f;
            AeloMotionRender::composite(*frame,pose);
        }
        else
        {
            const S32 d=llmin(44,ll_round(.86f*llmin(rect.getWidth(),rect.getHeight())));
            plate(centered(rect.getCenterX(),rect.getCenterY(),d+2,d+2),.5f*d+1.f,gold);
            plate(centered(rect.getCenterX(),rect.getCenterY(),d,d),.5f*d,garnet);
            AeloRPDraw::icon(info(*w)->icon,centered(rect.getCenterX(),rect.getCenterY(),d*3/5,d*3/5),cream);
        }
    }
    bool restoreCard(S32 i)
    {
        auto* w=item(i);
        if(!available() || !w || !live(*w) || !w->isMinimized() || !canRestore(*w))return false;
        const auto handle=mCards[i].window;
        w->setMinimized(false);
        w=handle.get();
        if(!w || w->isMinimized())return false;
        if(!mMotion)w->finishOriginOpening();
        if(gFloaterView)gFloaterView->adjustToFitScreen(w,false);
        w->setFrontmost(true);
        mCards.erase(std::remove_if(mCards.begin(),mCards.end(),
            [&](const Ticket& card){return card.window==handle;}),mCards.end());
        mPage=llmax(0,llmin(mPage,pocketCount()-1));mFold=-1.f;
        playSignature("flick");
        return true;
    }
    // corner is how far up the controls in the right-hand corner reach.
    void tick(S32 bottom,S32 corner,F32 size,S32 back,bool motion,bool night,bool covered,F32 clock)
    {
        if(mOwner!=gAgentID){sleep();mOwner=gAgentID;}
        mActive=mOwner.notNull();mCovered=covered;mMotion=motion;mClock=clock;mBack=back;mNight=night;
        if(mActive)AeloPocketDrag::active=this;
        if(!motion)mFold=mTurn=-1.f;
        if(!available() || covered)
        {
            releaseCard();mPending.markDead();mFollowing.markDead();
        }
        if(!mFollowing.isDead())
        {
            auto* handle=dynamic_cast<LLView*>(gFocusMgr.getMouseCapture());
            if(!handle || handle->getParent()!=mFollowing.get())mFollowing.markDead();
        }
        if(!mCards.empty() && privateView())for(auto& card:mCards)card.snapshot=-1.;
        mCards.erase(std::remove_if(mCards.begin(),mCards.end(),[](const Ticket& card)
        {
            auto* w=card.window.get();
            return !w || !w->isMinimized() || !live(*w) || !canRestore(*w);
        }),mCards.end());
        mPage=llmax(0,llmin(mPage,pocketCount()-1));
        if(gFocusMgr.getMouseCapture()==this && (!item(mPage) || mPressed.get()!=item(mPage)))releaseCard();
        if(!mPending.isDead())
        {
            const F64 elapsed=LLFrameTimer::getElapsedSeconds()-mDropped;
            if(elapsed>.55)mPending.markDead();
            else if(mReady || elapsed>.12)dropWindow();
        }
        layoutRack(bottom,corner,size);
        S32 x,y;
        LLUI::getInstance()->getMousePositionScreen(&x,&y);
        screenPointToLocal(x,y,&x,&y);
        mHot=!covered && !mZone[Face].isEmpty() && mZone[Face].pointInRect(x,y);
    }
    bool handles(S32 x,S32 y) const
    {
        return !mCovered && pocketCount()>0 && !mRack.isEmpty() && mRack.pointInRect(x,y);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(!handles(x,y) || !available())return false;
        AurexaAudio::reserveSignatureClick();
        if(mZone[Face].pointInRect(x,y) && item(mPage))
        {
            mPressed=mCards[mPage].window;mFlickX=x;mFlickY=y;
            gFocusMgr.setMouseCapture(this);
        }
        else LLPanel::handleMouseDown(x,y,mask);
        return true;
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(gFocusMgr.getMouseCapture()==this)
        {
            const S32 lift=llclamp(getRect().getHeight()-124-mRack.mTop,0,37);
            mLift=mMotion && !mMini?llclamp(y-mFlickY,0,lift):0;
            return true;
        }
        return handles(x,y) && LLPanel::handleHover(x,y,mask);
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(gFocusMgr.getMouseCapture()!=this)return LLPanel::handleMouseUp(x,y,mask);
        const S32 dx=std::abs(x-mFlickX),dy=y-mFlickY;
        const bool play=mPressed.get()==item(mPage) && ((dx<9 && std::abs(dy)<9) || (dy>=23 && dy>dx));
        releaseCard();
        if(play && !mCovered)restoreCard(mPage);
        return true;
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(!handles(x,y))return false;
        if(clicks)turnPocket(clicks>0?1:-1);
        return true;
    }
    void onMouseCaptureLost() override
    {
        mPressed.markDead();mLift=0;LLPanel::onMouseCaptureLost();
    }
    void draw() override
    {
        if(!mActive || mCovered || (mCards.empty() && mFollowing.isDead() && mPending.isDead()) || !available())return;
        if(!mPending.isDead())takePicture();
        if(pocketCount())paintRack();
        if(!mFollowing.isDead())
        {
            S32 x,y;
            LLUI::getInstance()->getMousePositionScreen(&x,&y);
            const bool target=overHand(x,y);
            if(llmax(std::abs(x-mBeginX),std::abs(y-mBeginY))>=18)
            {
                const F32 tx=F32(mDrop.getCenterX()),ty=F32(mDrop.mTop+17);
                {
                    const Ink ink;
                    const Spot one{tx,ty,0.f,1.f,1.f};
                    if(target)ink.box(one,0.f,F32(mDrop.getCenterY())-ty,F32(mDrop.getWidth()),F32(mDrop.getHeight()),24.f,gold%.22f);
                    ink.box(one,0.f,-3.f,230.f,33.f,16.f,LLColor4(0.f,0.f,.01f,.4f));
                    ink.plate(one,0.f,0.f,226.f,31.f,15.f,target?rgb(0xa01b33):rgb(0x1a2146),target?rgb(0x6a0f20):navy,target?bright:brass,1.7f);
                }
                say(pocketCount()>=perPage?"Pocket full":target?"Release to pocket":"Drop on hand to pocket",{tx,ty,0.f,1.f,1.f},0.f,.5f,206.f,14.5f,cream);
            }
        }
        LLPanel::draw();
    }
};
