// SPDX-License-Identifier: LGPL-2.1-only
// The Other Side. The session owns three frozen poses. Only the explicit
// Leave action requests geometry. No network objects or inventory writes.
void Hud::cancelExposure()
{
    ++mJob;
    mScheduled=false;
    mLoading=-1;
    mStudio.reset();
}

void Hud::suspendSpirits()
{
    if(AeloOriginMotion::haunt.hud.get()==this)AeloOriginMotion::haunt={};
    cancelExposure();
    mSight=false;mSightBloom=0.f;mHolding=mDensityDrag=false;
    mPlaces.clear();
    mMailBeat=mFriendBeat=mRest=mChase=0.f;
    mOnline.clear();mFriendsReady=mHasUnread=false;mSocialAt=0.;mLastMove=mNow;
}

void Hud::clearSpirits()
{
    if(sSpiritOwner.get()==this)sSpiritOwner=LLHandle<LLView>();
    suspendSpirits();
    for(auto& d:mDoubles)d=DoubleExposure{};
    mChosen=0;
    mSpiritRegion.setNull();
}

// Photo Studio and clean screenshots temporarily hide the HUD. Keep the
// figures in world space, but enforce the session boundary even without tick().
void Hud::guardHiddenSession()
{
    if(mUser!=gAgentID || mSession!=gAgent.getSessionID() || !gAgent.getRegion() ||
       mSpiritRegion!=gAgent.getRegion()->getRegionID() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
       restricted() || AurexaRLV::blocked("showinv") || AeloHudPack::active() ||
       AurexaGlass::premiumStyle()!="ghostlight" || LLStartUp::getStartupState()!=STATE_STARTED)
        clearSpirits();
}

F32 Hud::sightStrength() const
{
    return mSightBloom>0.f && mSession==gAgent.getSessionID() && !restricted() &&
           gAgent.getRegion() && mSpiritRegion==gAgent.getRegion()->getRegionID() ? mSightBloom*.61f:0.f;
}

void Hud::renderDoubles()
{
    if(!mDoubles[0].mesh && !mDoubles[1].mesh && !mDoubles[2].mesh)return;
    if(!gAgent.getRegion() || gAgent.getRegion()->getRegionID()!=mSpiritRegion ||
       mUser!=gAgentID || mSession!=gAgent.getSessionID() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
       restricted() || AurexaRLV::blocked("showinv") || AurexaGlass::premiumStyle()!="ghostlight")return;
    const LLVector3d eye=gAgent.getPosGlobalFromAgent(LLViewerCamera::getInstance()->getOrigin());
    // No allocations per world pass. Farther translucent figures go first.
    std::array<S32,3> order{0,1,2};
    std::array<F64,3> distance{};
    for(S32 i=0;i<3;++i)
        if(mDoubles[i].mesh)distance[i]=(AeloAvatarPhoto::echoPosition(*mDoubles[i].mesh)-eye).length();
    std::sort(order.begin(),order.end(),[&](S32 i,S32 j){return distance[i]>distance[j];});
    const auto mode=gGL.getMatrixMode();
    gGL.flush();
    gGL.matrixMode(LLRender::MM_PROJECTION);gGL.pushMatrix();gGL.loadMatrix(gGLProjection);
    gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.pushMatrix();gGL.loadMatrix(gGLModelView);
    for(const S32 i:order)
    {
        const auto& d=mDoubles[i];
        if(!d.mesh || distance[i]>128.)continue;
        const F32 opacity=(d.solid?1.f:d.opacity)*(d.fading>0.f?d.fading:1.f);
        AeloAvatarPhoto::drawEcho(*d.mesh,opacity);
    }
    gGL.flush();
    gGL.matrixMode(LLRender::MM_PROJECTION);gGL.popMatrix();
    gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.popMatrix();
    gGL.matrixMode(mode);
}

// This runs only on idle. Building a Studio can start an asynchronous outfit
// rebuild. Recheck the session, visibility, and request on every continuation.
void Hud::developEcho()
{
    mScheduled=false;
    if(mLoading<0)return;
    if(!canExpose() || gAgent.getRegion()->getRegionID()!=mSpiritRegion || AurexaRLV::blocked("showinv"))
    {
        cancelExposure();
        return hint("Echo cancelled");
    }
    const F64 now=LLFrameTimer::getElapsedSeconds();
    std::string why;
    std::shared_ptr<AeloAvatarPhoto::Echo> mesh;
    if(AeloAvatarPhoto::available(&why) && AeloAvatarPhoto::outfitSettled())
    {
        if(!mStudio)mStudio=std::make_unique<AeloAvatarPhoto::Studio>();
        if(mStudio->open() && AeloAvatarPhoto::texturesReady(mJobStart))
            mesh=AeloAvatarPhoto::freezeEcho(why);
    }
    if(!mesh)
    {
        if(now-mJobStart<13.){mNextAttempt=now+.18;return;}
        cancelExposure();
        return hint(why.empty()?"Outfit still loading. Try again in a moment.":why);
    }
    mChosen=mLoading;
    auto& d=mDoubles[mChosen];
    d=DoubleExposure{};
    d.mesh=std::move(mesh);
    cancelExposure();
    mFriendBeat=1.f;
    playSignature("echo");
    hint("Echo "+std::to_string(mChosen+1)+" is here · Move to pose beside it");
}

void Hud::setSight(bool on)
{
    if(on && (!canExpose() || mQuiet))return hint("Return to the world for Spirit Sight");
    if(mSight==on)return;
    mSight=on;
    mPlaces.clear();
    if(on)
    {
        mHintUntil=0.;
        mNextPlace=0.;
        if(!AurexaRLV::blocked("showinv") && gInventory.isInventoryUsable())
        {
            const auto folder=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
            if(folder.notNull())
            {
                LLInventoryModel::cat_array_t folders;
                LLInventoryModel::item_array_t items;
                gInventory.collectDescendents(folder,folders,items,false);
                std::set<LLUUID> seen;
                for(const auto& item:items)
                {
                    if(mPlaces.size()>=8)break;
                    if(!item || item->getType()!=LLAssetType::AT_LANDMARK)continue;
                    const auto* mark=gInventory.getItem(item->getLinkedUUID());
                    if(!mark || mark->getIsLinkType() || mark->getAssetUUID().isNull() ||
                       !seen.insert(mark->getAssetUUID()).second)continue;
                    mPlaces.push_back({mark->getUUID(),mark->getAssetUUID(),LLVector3d(),false});
                }
            }
        }
    }
    playSignature(on?"lantern":"off");
    layout();
}

void Hud::releaseWisp()
{
    if(!mHolding)return;
    mHolding=false;
    if(mSight)setSight(false);
}

void Hud::densityAt(S32 x)
{
    auto& d=mDoubles[mChosen];
    const auto& r=mBox[Density];
    if(!d.mesh || r.isEmpty())return;
    d.opacity=.1f+.9f*llclamp(F32(x-r.mLeft-13)/llmax(1,r.getWidth()-26),0.f,1.f);
    d.solid=false;
}

void Hud::spiritAction(S32 id)
{
    if(id==Sight)
    {
        if(mPage==Page::Spirits)page(Page::World);
        setSight(!mSight);
        return;
    }
    if(id==Wisp)return page(Page::Spirits);
    if(mPage!=Page::Spirits)return;
    if(id==LeaveDouble)
    {
        if(mLoading>=0){cancelExposure();return hint("Echo cancelled");}
        if(!canExpose() || AurexaRLV::blocked("showinv"))return hint("Can't leave an echo here");
        for(S32 i=0;i<3;++i)
        {
            if(mDoubles[i].mesh)continue;
            page(Page::World);
            mLoading=i;mJobStart=mNow;mNextAttempt=mNow;
            ++mJob;
            playSignature("lantern");
            return;
        }
        return hint("Dissolve an echo to free a space");
    }
    if(id>=SpiritOne && id<=SpiritThree)
    {
        if(mDoubles[id-SpiritOne].mesh)
        {
            mChosen=id-SpiritOne;
            playSignature("select",mChosen);layout();
        }
        return;
    }
    auto& d=mDoubles[mChosen];
    if(!d.mesh || d.fading>0.f)return;
    if(id==Solid)
    {
        d.solid=!d.solid;
        playSignature(d.solid?"on":"off");
    }
    else if(id==Density){d.solid=false;d.opacity=.54f;}
    else if(id==Dissolve)
    {
        d.fading=1.f;
        page(Page::World);
        playSignature("lantern");
    }
}

void Hud::spiritTick(F32 dt,bool moved,bool covered)
{
    if(mHolding && gFocusMgr.getMouseCapture()!=this)releaseWisp();
    if(mHolding && !mSight && mNow-mDownAt>=.36 && !restricted())setSight(true);
    if(mSight && (!available() || restricted()))setSight(false);
    if(AurexaRLV::blocked("showinv"))
    {
        mPlaces.clear();
        if(mLoading>=0)cancelExposure();
        for(auto& d:mDoubles)if(d.mesh)d=DoubleExposure{};
    }
    const F32 gain=mMotion?1.f-std::exp(-dt*13.f):1.f;
    mSightBloom+=((mSight?1.f:0.f)-mSightBloom)*gain;
    if(mSightBloom<.001f)mSightBloom=0.f;
    if(mSight && mNow>=mNextPlace)
    {
        mNextPlace=mNow+.6;
        for(auto& pin:mPlaces)
        {
            if(pin.located)continue;
            auto* mark=gLandmarkList.getAsset(pin.asset);
            pin.located=mark && mark->getGlobalPos(pin.point) && pin.point.length()>1.;
        }
    }
    if(mLoading>=0 && !mScheduled && mNow>=mNextAttempt)
    {
        mScheduled=true;
        doOnIdleOneTime([handle=getHandle(),ticket=mJob]{
            auto* hud=dynamic_cast<Hud*>(handle.get());
            if(hud && hud->mJob==ticket)hud->developEcho();
        });
    }
    for(auto& d:mDoubles)
        if(d.fading>0.f)
        {
            d.fading=mMotion?d.fading-dt/1.06f:0.f;
            if(d.fading<=0.f)d=DoubleExposure{};
        }
    if(!mDoubles[mChosen].mesh)
        for(S32 i=0;i<3;++i)if(mDoubles[i].mesh){mChosen=i;break;}
    const LLVector3d position=gAgent.getPositionGlobal();
    if(moved || mHolding || overlayOpen() || mQuiet || mSight || mLoading>=0 ||
       mLastMove<=0. || (position-mRestPoint).length()>.15)
    {
        mLastMove=mNow;
        mRestPoint=position;
    }
    const bool asleep=mMotion && mNow-mLastMove>18. && mMailBeat<=0.f && mFriendBeat<=0.f;
    mRest+=((asleep?1.f:0.f)-mRest)*gain;
    const bool nearby=mMouseX>mW/2-280 && mMouseX<mW/2+280 && mMouseY>100 && mMouseY<250;
    mChase+=((nearby && mMotion && !covered && !asleep && !mHolding?1.f:0.f)-mChase)*gain;
    mMailBeat=llmax(0.f,mMailBeat-dt*.5f);
    mFriendBeat=llmax(0.f,mFriendBeat-dt*.66f);
    const bool privateMode=!mMotion || !available() || restricted() || AurexaRLV::blocked("recvim") ||
        gAgent.isDoNotDisturb() || !pictureNotices() || RPTopBar::suppressNotificationPopups();
    if(privateMode){mHasUnread=mFriendsReady=false;mOnline.clear();mMailBeat=mFriendBeat=0.f;}
    else if(mNow>=mSocialAt)
    {
        mSocialAt=mNow+2.;
        // Watch presence transitions locally. A simultaneous logout should
        // not mask a greeting. Never announce names or a login's initial list.
        struct Presence final : LLRelationshipFunctor
        {
            explicit Presence(std::set<LLUUID>& known):online(known){}
            std::set<LLUUID>& online;
            bool arrived=false;
            bool operator()(const LLUUID& id,LLRelationship* buddy) override
            {
                if(buddy && buddy->isOnline())
                {
                    if(online.insert(id).second)arrived=true;
                }
                else online.erase(id);
                return true;
            }
        } buddyScan(mOnline);
        auto& tracker=LLAvatarTracker::instance();
        tracker.applyFunctor(buddyScan);
        for(auto it=mOnline.begin();it!=mOnline.end();)
            if(!tracker.isBuddy(*it))it=mOnline.erase(it);else ++it;
        if(mFriendsReady && buddyScan.arrived)mFriendBeat=1.f;
        mFriendsReady=true;
    }
}


// Each lantern has a stable identity. Removing the middle exposure never
// renumbers the other two or changes their opacity.
void Hud::spiritLayout()
{
    const S32 w=llmin(476,mW-20),h=llmin(388,mH-52),x=mW/2;
    mPanel=centered(x,mH/2,w,h);
    const auto at=[&](S32 y){return mPanel.mTop-y*h/388;};
    const S32 key=llmin(38,h/10),half=(w-58)/2,pitch=(w-38)/3;
    mBox[Back]=centered(mPanel.mRight-28,at(27),32,32);
    mBox[LeaveDouble]=centered(x,at(81),w-48,key);
    for(S32 i=0;i<3;++i)
        if(mDoubles[i].mesh)
            mBox[SpiritOne+i]=centered(x+(i-1)*pitch,at(162),pitch-6,108*h/388);
    if(mDoubles[mChosen].mesh && mDoubles[mChosen].fading<=0.f)
    {
        mBox[Density]=centered(x,at(252),w-44,llmin(32,h/12));
        mBox[Solid]=centered(x-(half+10)/2,at(294),half,key);
        mBox[Dissolve]=centered(x+(half+10)/2,at(294),half,key);
    }
    mBox[Cues]=centered(x-(half+10)/2,at(350),half,key);
    mBox[Sight]=centered(x+(half+10)/2,at(350),half,key);
}

void Hud::spiritDrawer()
{
    const S32 x=mPanel.getCenterX(),w=mPanel.getWidth(),h=mPanel.getHeight();
    const auto at=[&](S32 y){return mPanel.mTop-y*h/388;};
    const F32 t=mMotion?mTime:0.f;
    gl_rect_2d(getLocalRect(),fade(ebony,.48f*mReveal));
    shade(x,mPanel.getCenterY()-12,w*2,h*2);
    peek();
    AurexaProfileDraw::rounded(mPanel,16.f,brass,rgb(0x875334));
    auto inner=mPanel;inner.stretch(-2);
    AurexaProfileDraw::rounded(inner,14.f,rgb(0x113749),rgb(0x061923));
    for(S32 y:{at(52),at(323)})
    {
        const S32 length=ll_round((w/2-19)*mReveal*(2.f-mReveal));
        gl_rect_2d(centered(x,y,length*2,1),fade(brass,.53f));
        for(S32 side:{-1,1})sparkle(x+side*length,y,12,.9f);
    }
    const S32 emblem=mPanel.mLeft+29;
    light(emblem,at(26),64,.72f);
    phantom(emblem,at(26),llmin(42,h/9),.65f,true);
    lettering("The Other Side",x,at(27),w-102,ivory,w<375?1.f:1.36f);
    button(Back,"");
    const bool full=mDoubles[0].mesh && mDoubles[1].mesh && mDoubles[2].mesh;
    button(LeaveDouble,mLoading>=0?"Cancel developing":full?"All three lanterns are full":"Leave an Echo",!full);
    const S32 pitch=(w-38)/3;
    const S32 jar=llmin(52,llmin(h/7,(pitch-8)*2/3));
    for(S32 i=0;i<3;++i)
    {
        const S32 cx=x+(i-1)*pitch;
        const auto& d=mDoubles[i];
        const bool occupied=bool(d.mesh),lit=occupied && i==mChosen;
        const F32 heat=mHeat[SpiritOne+i];
        const F32 sway=mMotion?std::sin(t*2.3f+i*1.95f):0.f;
        const S32 y=at(150)+ll_round(heat*4.f);
        const auto glass=centered(cx,y,jar,jar*3/2);
        if(lit || heat>.01f)
        {
            light(cx,y,jar*2,lit?.76f:heat*.42f);
            gl_rect_2d(centered(cx,at(215),pitch*2/3,2),fade(mint,lit?.88f:heat*.42f));
        }
        mAtlas.draw(glass,0,0,400,600,occupied?1.f:.46f);
        if(occupied)
        {
            phantom(cx,y-3+ll_round(sway*3.f),jar*3/4,heat,lit);
            sparkle(cx+jar/3,y+jar/4,12,.74f+.22f*sway);
        }
        else if(mLoading==i)sparkle(cx,y,18+ll_round(sway*5.f),1.f);
        mAtlas.draw(glass,400,0,400,600,occupied?1.f:.58f);
        text(occupied?titles[SpiritOne+i]:mLoading==i?"Developing":"Empty",cx,at(200),pitch-6,
             lit?mint:occupied?ivory:fade(ivory,.66f),.98f,occupied);
    }
    const auto& d=mDoubles[mChosen];
    const auto& r=mBox[Density];
    if(!r.isEmpty())
    {
        const F32 amount=d.solid?1.f:d.opacity;
        const S32 cy=r.getCenterY(),left=r.mLeft+13,right=r.mRight-13;
        const S32 pin=left+ll_round((right-left)*(amount-.1f)/.9f);
        text("Echo "+std::to_string(mChosen+1)+"   ·   Opacity "+std::to_string(ll_round(amount*100.f))+"%",
             x,at(231),w-40,ivory,.96f,false);
        gl_rect_2d(LLRect(left,cy+1,right,cy-2),fade(brass,.44f));
        gl_rect_2d(LLRect(left,cy+1,pin,cy-2),mint);
        light(pin,cy,44,.72f);
        AurexaProfileDraw::rounded(centered(pin,cy,14,14),7.f,ivory,mint);
        if(mButton[Density]->hasFocus())gl_rect_2d(r,fade(mint,.64f),false);
        button(Solid,d.solid?"Return to spirit":"Make solid",d.solid);
        button(Dissolve,"Dissolve");
    }
    else
    {
        text(mLoading>=0?"Hold your pose while Wisp works":"Leave a pose, then move beside it",x,at(245),w-32,ivory);
        text("Your echoes appear only in your view and photos.",x,at(273),w-26,mint,.94f,false);
        text("They fade when you leave this region.",x,at(296),w-26,mint,.94f,false);
    }
    button(Cues,"Frame shot");
    button(Sight,"Spirit Sight");
}


void Hud::sightOverlay()
{
    if(!gViewerWindow || mW<160 || mH<180 || restricted())return;
    const F32 t=mMotion?mTime:0.f;
    gl_rect_2d(getLocalRect(),fade(ebony,.18f*mSightBloom));
    for(S32 i=0;i<27;++i)
    {
        const F32 u=std::fmod(i*.618034f+t*(.032f+.006f*(i%4)),1.f);
        const F32 intensity=std::sin(u*F_PI)*mSightBloom;
        const S32 x=ll_round(mW*((i*71)%113)/113.f+14.f*std::sin(u*7.f+i)),y=ll_round(u*mH);
        light(x,y,22+i%19,.41f*intensity);
        sparkle(x,y,7+i%5,.89f*intensity);
    }
    shade(mW/2,mH-41,llmin(425,mW),96);
    lettering("Spirit Sight",mW/2,mH-37,mW-32,ivory,1.4f);
    const auto* camera=LLViewerCamera::getInstance();
    const auto project=[&](const LLVector3& p,S32& x,S32& y)
    {
        LLCoordGL screen;
        if((p-camera->getOrigin())*camera->getAtAxis()<.04f ||
           !camera->projectPosAgentToScreen(p,screen,true))return false;
        screenPointToLocal(screen.mX,screen.mY,&x,&y);
        return true;
    };
    // Three doubles, four photo angles and up to eight favorite places.
    // Never put a label under the lens, or on top of another label.
    std::array<LLRect,3+capacity+8> labels{};
    S32 count=0;
    const auto mark=[&](const LLVector3d& pos,const std::string& title,const LLColor4& ink,const LLVector3d* focus)
    {
        const LLVector3 point=gAgent.getPosAgentFromGlobal(pos);
        const LLVector3 delta=point-camera->getOrigin();
        const F32 distance=delta.length();
        S32 x=0,y=0,fx=0,fy=0;
        const bool aimed=focus && project(gAgent.getPosAgentFromGlobal(*focus),fx,fy);
        const bool visible=project(point,x,y);
        std::string name=title;
        if(visible && aimed)
        {
            gl_line_2d(x,y,fx,fy,fade(ink,.54f));
            sparkle(fx,fy,14,.9f);
        }
        if(!visible)
        {
            if(focus && distance<.4f && aimed){x=fx;y=fy;}
            else
            {
                const F32 angle=std::atan2(-(delta*camera->getLeftAxis()),delta*camera->getAtAxis());
                const S32 side=angle<0.f?-1:1;
                x=side<0?12:mW-12;
                y=ll_round(mH*.5f+std::cos(angle)*(mH*.5f-100.f));
                if(side<0)name="< "+name;else name+=" >";
            }
        }
        x=llclamp(x,12,mW-12);y=llclamp(y,84,mH-78);
        const F32 pulse=.78f+.21f*std::sin(t*3.5f+count);
        light(x,y,50,pulse);
        sparkle(x,y,18,pulse);
        gl_rect_2d(centered(x,y,5,5),ink);
        if(distance>=1000.f)name+="  "+std::to_string(ll_round(distance*.001f))+" km";
        else name+="  "+std::to_string(ll_round(distance))+" m";
        const S32 width=llmin(mW-14,llclamp(LLFontGL::getFontSansSerifSmall()->getWidth(name)+26,92,202));
        const S32 cx=llclamp(x,width/2+6,mW-width/2-6);
        for(S32 step=0;step<16;++step)
        {
            const S32 cy=y+(step%2?-1:1)*(25+30*(step/2));
            if(cy<88 || cy>mH-78)continue;
            const LLRect r=centered(cx,cy,width,26);
            bool clear=true;
            for(S32 j=0;j<count;++j)
                if(std::abs(labels[j].getCenterY()-cy)<30 &&
                    std::abs(labels[j].getCenterX()-cx)<(width+labels[j].getWidth())/2+4){clear=false;break;}
            if(!clear)continue;
            labels[count++]=r;
            gl_line_2d(x,y,cx,cy,fade(ink,.46f));
            AurexaProfileDraw::rounded(r,9.f,fade(ebony,.96f),rgb(0x04131e));
            text(name,cx,cy,width-10,ink,1.f,false);
            break;
        }
    };
    for(S32 i=0;i<3;++i)
        if(mDoubles[i].mesh)
            mark(AeloAvatarPhoto::echoPosition(*mDoubles[i].mesh),titles[SpiritOne+i],mint,nullptr);
    for(S32 i=0;i<S32(mRoll.size());++i)
    {
        const auto& shot=mRoll[i];
        if(shot.region==mSpiritRegion)mark(shot.camera,"Shot "+std::to_string(i+1),ivory,&shot.focus);
    }
    if(!AurexaRLV::blocked("showinv"))
        for(const auto& pin:mPlaces)
        {
            if(!pin.located)continue;
            const auto* item=gInventory.getItem(pin.id);
            if(item && item->getAssetUUID()==pin.asset)
                mark(pin.point,item->getName(),brass,nullptr);
        }
    if(!count)
    {
        shade(mW/2,mH/2,llmin(mW,580),94);
        text("Leave an echo, take a photo or save a favorite",mW/2,mH/2,mW-32,ivory,1.f,false);
    }
    button(Sight,mHolding?"Release to return":"Leave Spirit Sight",true);
}

void Hud::spiritEffects()
{
    if(mLoading>=0 || (!mQuiet && mHover==Wisp && !mHolding && mHintUntil<=mNow && mNow-mArrived>.22))
    {
        const auto msg=mLoading>=0?"Hold your pose while Wisp develops your echo":"Click for echoes   ·   Hold for Spirit Sight";
        const S32 y=llmin(mH-40,mFloor+23);
        shade(mW/2,y,llmin(540,mW),74);
        text(msg,mW/2,y,mW-24,ivory,.97f,false);
    }
    if(!mMotion || !gViewerWindow || restricted())return;
    for(const auto& d:mDoubles)
    {
        if(!d.mesh || d.fading<=0.f)continue;
        LLCoordGL pt;
        const LLVector3 base=gAgent.getPosAgentFromGlobal(AeloAvatarPhoto::echoPosition(*d.mesh));
        auto* camera=LLViewerCamera::getInstance();
        if((base-camera->getOrigin())*camera->getAtAxis()<.04f ||
           !camera->projectPosAgentToScreen(base,pt,true))continue;
        S32 x=0,y=0;
        screenPointToLocal(pt.mX,pt.mY,&x,&y);
        const F32 travel=llclamp(480.f/(base-camera->getOrigin()).length(),38.f,180.f);
        for(S32 i=0;i<29;++i)
        {
            const F32 v=llclamp((1.f-d.fading-.009f*((i*17)%29))*1.36f,0.f,1.f);
            if(v<=0.f || v>=1.f)continue;
            const F32 glow=std::sin(v*F_PI);
            const S32 sx=x+ll_round(travel*(.12f+.25f*glow)*std::sin(i*2.4f+v*4.f));
            const S32 sy=y+ll_round(travel*(v*(1.f+F32(i%6)*.12f)+.17f*std::cos(i*1.4f)));
            if(i%5==0)light(sx,sy,39,glow*.6f);
            if(i==0 || i==15)phantom(sx,sy,llmax(1,ll_round(31.f*glow)),glow,true);
            else sparkle(sx,sy,9+i%9,glow);
        }
    }
}
