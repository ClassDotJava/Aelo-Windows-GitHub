// SPDX-License-Identifier: LGPL-2.1-only
// The Other Side. The session owns three frozen poses of you. Only the explicit
// Leave action requests geometry. No network objects or inventory writes.
void Hud::cancelExposure()
{
    ++mJob;
    mScheduled=false;
    mLoading=None;
    mStudio.reset();
}
void Hud::clearSpirits()
{
    if(sSpiritOwner.get()==this)sSpiritOwner=LLHandle<LLView>();
    if(AeloOriginMotion::haunt.hud.get()==this)AeloOriginMotion::haunt={};
    cancelExposure();
    mSight=false;mBloom=0.f;
    mPlaces.clear();mOnline.clear();mFriendsReady=false;mSocialAt=0.;
    for(auto& d:mDoubles)d=DoubleExposure{};
    mChosen=0;
    mRegion.setNull();
}
// Photo Studio and clean screenshots temporarily hide the HUD. Keep the
// figures in world space, but enforce the session boundary even without tick().
void Hud::guardHiddenSession()
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !gAgent.getRegion() ||
       mRegion!=gAgent.getRegion()->getRegionID() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
       restricted() || AurexaRLV::blocked("showinv") || AeloHudPack::active() ||
       AurexaGlass::premiumStyle()!="ghostlight" || LLStartUp::getStartupState()!=STATE_STARTED)
        clearSpirits();
}
void Hud::renderDoubles()
{
    if(!mDoubles[0].mesh && !mDoubles[1].mesh && !mDoubles[2].mesh)return;
    if(!gAgent.getRegion() || gAgent.getRegion()->getRegionID()!=mRegion ||
       mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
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
void Hud::leaveEcho()
{
    if(mLoading>=0){cancelExposure();hint("Echo cancelled");return;}
    if(!canExpose() || AurexaRLV::blocked("showinv")){hint("Can't leave an echo here");sound("none");return;}
    for(S32 i=0;i<3;++i)
    {
        if(mDoubles[i].mesh)continue;
        show(false,mPage);
        mLoading=i;mJobStart=mNow;mNextAttempt=mNow;
        ++mJob;
        sound("rise",2);
        return;
    }
    hint("Dissolve an echo to free a space");
}
// This runs only on idle. Building a Studio can start an asynchronous outfit
// rebuild. Recheck the session, visibility, and request on every continuation.
void Hud::developEcho()
{
    mScheduled=false;
    if(mLoading<0)return;
    if(!canExpose() || gAgent.getRegion()->getRegionID()!=mRegion || AurexaRLV::blocked("showinv"))
    {
        cancelExposure();
        hint("Echo cancelled");
        return;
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
        hint(why.empty()?std::string("Outfit still loading. Try again in a moment."):why);
        return;
    }
    mChosen=mLoading;
    auto& d=mDoubles[mChosen];
    d=DoubleExposure{};
    d.mesh=std::move(mesh);
    cancelExposure();
    smile(1.6f);tug(1.f,4.f);
    sound("echo");
    hint("Echo "+std::to_string(mChosen+1)+" is here · Step aside to pose with it",5.f);
}
void Hud::readFavorites()
{
    mPlaces.clear();mNextPlace=0.;
    if(AurexaRLV::blocked("showinv") || !gInventory.isInventoryUsable())return;
    const auto folder=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
    if(folder.isNull())return;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    gInventory.collectDescendents(folder,folders,items,false);
    std::set<LLUUID> seen;
    for(const auto& item:items)
    {
        if(mPlaces.size()>=8)break;
        if(!item || item->getType()!=LLAssetType::AT_LANDMARK)continue;
        const auto* mark=gInventory.getItem(item->getLinkedUUID());
        if(!mark || mark->getIsLinkType() || mark->getAssetUUID().isNull() || !seen.insert(mark->getAssetUUID()).second)continue;
        mPlaces.push_back({mark->getUUID(),mark->getAssetUUID(),LLVector3d(),false});
    }
}
void Hud::echoTick(F32 dt)
{
    const auto* region=gAgent.getRegion();
    if(region && mRegion!=region->getRegionID())
    {
        // Figures you left belong to the place you left them in.
        for(auto& d:mDoubles)d=DoubleExposure{};
        if(mLoading>=0)cancelExposure();
        mRegion=region->getRegionID();
    }
    if(mSight && restricted())sight(false,true);
    if(AurexaRLV::blocked("showinv"))
    {
        mPlaces.clear();
        if(mLoading>=0)cancelExposure();
        for(auto& d:mDoubles)if(d.mesh)d=DoubleExposure{};
    }
    mBloom+=((mSight?1.f:0.f)-mBloom)*(mMotion?1.f-std::exp(-6.f*dt):1.f);
    if(mBloom<.001f)mBloom=0.f;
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
        doOnIdleOneTime([handle=getHandle(),ticket=mJob]
        {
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
    if(!mDoubles[mChosen].mesh)for(S32 i=0;i<3;++i)if(mDoubles[i].mesh){mChosen=i;break;}

    const bool quiet=!mMotion || !available() || restricted() || AurexaRLV::blocked("recvim") || gAgent.isDoNotDisturb() || !pictureNotices() || RPTopBar::suppressNotificationPopups();
    if(quiet){mFriendsReady=false;mOnline.clear();}
    else if(mNow>=mSocialAt)
    {
        mSocialAt=mNow+2.;
        // Watch presence transitions locally. A simultaneous logout should not
        // mask a greeting. Never announce names or a login's initial list.
        struct Presence final : LLRelationshipFunctor
        {
            explicit Presence(std::set<LLUUID>& known):online(known){}
            std::set<LLUUID>& online;
            bool arrived=false;
            bool operator()(const LLUUID& id,LLRelationship* buddy) override
            {
                if(buddy && buddy->isOnline()){if(online.insert(id).second)arrived=true;}
                else online.erase(id);
                return true;
            }
        } friends(mOnline);
        auto& tracker=LLAvatarTracker::instance();
        tracker.applyFunctor(friends);
        for(auto it=mOnline.begin();it!=mOnline.end();)if(!tracker.isBuddy(*it))it=mOnline.erase(it);else ++it;
        if(mFriendsReady && friends.arrived)
        {
            // The two at the People tool wave.
            for(const S32 i:{S32(TheFolk),S32(TheKid)}){mGhost[i].wave=mT;mGhost[i].happy=mT+2.f;mGhost[i].sq.hit(5.f);mGhost[i].up=mT+1.4f;}
            sound("hee",1);
        }
        mFriendsReady=true;
    }
}

// ---------------------------------------------------------------- what they see
void Hud::drawSight()
{
    if(!gViewerWindow || restricted())return;
    const auto* camera=LLViewerCamera::getInstance();
    Hold hold(mPen);
    mPen.fade(unit(mBloom));
    const auto project=[&](const LLVector3& p,F32& x,F32& y)
    {
        LLCoordGL screen;
        if((p-camera->getOrigin())*camera->getAtAxis()<.04f || !camera->projectPosAgentToScreen(p,screen,true))return false;
        S32 lx=0,ly=0;
        screenPointToLocal(screen.mX,screen.mY,&lx,&ly);
        x=lx/mK;y=(mH-ly)/mK;
        return true;
    };
    // Three echoes, four shots and up to eight favorite places. Never one label
    // on top of another, nor on the ghosts in front.
    std::array<Area,3+FILMS+8> labels{};
    S32 count=0;
    const F32 upper=96.f,lower=high()-(190.f+(mNow<mUntil?80.f:0.f))*stage();
    const auto mark=[&](const LLVector3d& pos,const std::string& title,Mark sign,const LLColor4& ink,const LLVector3d* focus)
    {
        if(count>=S32(labels.size()))return;
        const LLVector3 point=gAgent.getPosAgentFromGlobal(pos),delta=point-camera->getOrigin();
        const F32 distance=delta.length();
        F32 x=0.f,y=0.f,fx=0.f,fy=0.f;
        const bool aimed=focus && project(gAgent.getPosAgentFromGlobal(*focus),fx,fy);
        const bool there=project(point,x,y);
        S32 side=0;
        if(there && aimed)mPen.line(x,y,fx,fy,1.4f,ink%.54f);
        if(!there)
        {
            if(aimed && distance<.4f){x=fx;y=fy;}
            else
            {
                const F32 angle=std::atan2(-(delta*camera->getLeftAxis()),delta*camera->getAtAxis());
                side=angle<0.f?-1:1;
                x=side<0?14.f:wide()-14.f;y=.45f*high()-std::cos(angle)*.25f*high();
            }
        }
        x=llclamp(x,14.f,wide()-14.f);y=llclamp(y,upper,lower);
        const std::string far_=distance>=1000.f?llformat("%d km",ll_round(distance*.001f)):llformat("%d m",ll_round(distance));
        const std::string name=shortened(title,14.f,150.f)+"  ·  "+far_;
        const F32 w=serifs(name,14.f)+58.f,cx=llclamp(x,.5f*w+8.f,wide()-.5f*w-8.f);
        for(S32 step=0;step<16;++step)
        {
            const F32 cy=y+(step%2?1.f:-1.f)*(28.f+34.f*(step/2));
            if(cy<upper || cy>lower)continue;
            bool clear=true;
            for(S32 j=0;j<count && clear;++j)clear=std::abs(labels[j].y-cy)>=33.f || std::abs(labels[j].x-cx)>=.5f*(w+labels[j].w)+4.f;
            if(!clear)continue;
            labels[count++]={cx,cy,w,30.f};
            if(there){mPen.line(x,y,llclamp(x,cx-.4f*w,cx+.4f*w),cy,1.2f,ink%.6f);Hold g(mPen);mPen.light(true);mPen.glow(x,y,18.f,ink,.8f);}
            mPen.dot(x,y,3.f,ink);
            hexagon(cx-.5f*w,cy-15.f,w,30.f,11.f,rgb(0x0b2038)%.92f,night%.92f,ink,1.3f);
            mPen.icon(sign,cx-.5f*w+20.f,cy,.62f,ink,2.f);
            serif(name,cx+10.f,cy+.5f,14.f,cream,LLFontGL::HCENTER);
            if(side)mPen.stroke(3,[&](S32 i){return Spot{cx+side*(.5f*w-12.f+(i==1?4.f:0.f)),cy+(i-1)*4.f};},1.6f,ink,false);
            break;
        }
    };
    for(S32 i=0;i<3;++i)if(mDoubles[i].mesh)mark(AeloAvatarPhoto::echoPosition(*mDoubles[i].mesh),llformat("Echo %d",i+1),Mark::Echo,mint,nullptr);
    for(S32 i=0;i<S32(mRoll.size());++i)if(mRoll[i].region==mRegion)mark(mRoll[i].camera,llformat("Photo %d",i+1),Mark::Film,cream,&mRoll[i].focus);
    if(!AurexaRLV::blocked("showinv"))
        for(const auto& pin:mPlaces)
        {
            if(!pin.located)continue;
            const auto* item=gInventory.getItem(pin.id);
            if(item && item->getAssetUUID()==pin.asset)mark(pin.point,item->getName(),Mark::Pin,gold,nullptr);
        }
    if(!count && mSight && mNow>=mUntil)label("Leave an echo, take a photo or save a favorite place, and you will see it here",.5f*wide(),124.f,llmin(17.f,.022f*wide()),cream);
}
// An echo goes up in sparks.
void Hud::drawFading()
{
    if(!mMotion || !gViewerWindow || restricted())return;
    auto* camera=LLViewerCamera::getInstance();
    for(const auto& d:mDoubles)
    {
        if(!d.mesh || d.fading<=0.f)continue;
        LLCoordGL pt;
        const LLVector3 base=gAgent.getPosAgentFromGlobal(AeloAvatarPhoto::echoPosition(*d.mesh));
        if((base-camera->getOrigin())*camera->getAtAxis()<.04f || !camera->projectPosAgentToScreen(base,pt,true))continue;
        S32 lx=0,ly=0;
        screenPointToLocal(pt.mX,pt.mY,&lx,&ly);
        const F32 x=lx/mK,y=(mH-ly)/mK,travel=llclamp(480.f/(base-camera->getOrigin()).length(),38.f,180.f);
        Hold hold(mPen);
        mPen.light(true);
        for(S32 i=0;i<29;++i)
        {
            const F32 v=unit((1.f-d.fading-.009f*((i*17)%29))*1.36f);
            if(v<=0.f || v>=1.f)continue;
            const F32 glow=std::sin(v*F_PI),px=x+travel*(.12f+.25f*glow)*std::sin(i*2.4f+v*4.f),py=y-travel*(v*(1.f+(i%6)*.12f)+.17f*std::cos(i*1.4f)),s=6.f+(i%9);
            if(i%5==0)mPen.glow(px,py,30.f,rgb(0x6ef0dc),.5f*glow);
            mPen.mid(Art::Star,px,py,s,1.3f*s,.4f*std::sin(i+4.f*v),glow);
        }
    }
}
