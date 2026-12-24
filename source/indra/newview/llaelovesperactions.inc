// SPDX-License-Identifier: LGPL-2.1-only
// A letter is a view of one live conversation. Opening the real conversation
// is the only way a preview can change its read state.
void Hud::readMail()
{
    mHeld=0;mMail.clear();
    if(mPrivate || !LLIMModel::instanceExists())return;
    for(const auto& [id,session]:LLIMModel::instance().mId2SessionMap)
    {
        if(id.isNull() || !session || session->mParticipantUnreadMessageCount<1)continue;
        const bool group=session->isGroupSessionType();
        if(!group && !session->isP2PSessionType() && !session->isAdHocSessionType())continue;
        const auto& peer=session->mOtherParticipantID;
        if(group && LLMuteList::getInstance()->isMuted(id))continue;
        // No disk history, offers or system notices. Stop at the first real
        // sender, including when they are muted (don't resurrect older text).
        S32 scanned=0;
        for(const auto& msg:session->mMsgs)
        {
            if(++scanned>32)break;
            const auto from=msg["from_id"].asUUID();
            if(msg["is_history"].asBoolean() || msg["is_region_msg"].asBoolean() ||
               from.isNull() || from==gAgentID || !msg.has("message") ||
               msg["from"].asString()==SYSTEM_FROM || msg["from"].asString()==INTERACTIVE_SYSTEM_FROM)continue;
            if(LLMuteList::getInstance()->isMuted(from) || (session->isP2PSessionType() && peer!=from) ||
               !allowsPictureNotice(group?1:0,group?id:from))break;
            const bool held=AeloVesper::holding(id);
            if(held)mHeld+=session->mParticipantUnreadMessageCount;
            if(mReading!=held)break;
            const auto display=AeloFramePolicy::systemDisplay(session->mName.empty()?msg["from"].asString():session->mName);
            const auto preview=AeloFramePolicy::systemDisplay(AeloChatHeads::withoutNoLink(AeloLinkText::readable(msg["message"].asString())));
            mMail.push_back({id,AeloChatHeads::previewLine(display,70),AeloChatHeads::previewLine(preview,100),
                msg["timestamp"].asInteger(),session->mParticipantUnreadMessageCount});
            break;
        }
    }
    std::stable_sort(mMail.begin(),mMail.end(),[](const Thread& a,const Thread& b){
        return a.stamp!=b.stamp?a.stamp>b.stamp:a.unread>b.unread;
    });
}

void Hud::refresh(bool watch)
{
    mReadAt=mNow+.45;
    const auto* region=gAgent.getRegion();
    const auto* parcels=LLViewerParcelMgr::getInstance();
    const bool hide=AurexaRLV::blocked("showloc");
    mPlace=hide?"Location hidden":region?region->getName():"World";
    mParcel=hide || !region || !parcels?"":parcels->getAgentParcelName();
    LLSD values;values["datetime"]=S32(time_corrected());
    mClock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
        "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
    LLStringUtil::format(mClock,values);
    std::string face="[hour, datetime, slt] [min, datetime, slt]";
    LLStringUtil::format(face,values);
    S32 hours=0,minutes=0;
    if(std::sscanf(face.c_str(),"%d%*c%d",&hours,&minutes)==2){mHours=hours+minutes/60.f;mMinutes=F32(minutes);}
    // Never exchange one conversation for another under a held pointer.
    if(!mPrivate)for(S32 i=Letter;i<Close;++i)if(mButton[i]->hasMouseCapture())return;
    // The moth carries down every letter that comes: each conversation on the
    // first page that was not there when the post was last read, or has more
    // unread than it had. A read elsewhere can push an old one onto the page.
    std::vector<std::pair<LLUUID,S32>> known;
    if(watch)for(const auto& m:mMail)known.emplace_back(m.id,m.unread);
    readMail();
    for(S32 i=0;watch && i<mLines && i<S32(mMail.size());++i)
    {
        const auto& item=mMail[i];
        const auto old=std::find_if(known.begin(),known.end(),[&](const auto& k){return k.first==item.id;});
        if(old!=known.end() && item.unread<=old->second)continue;
        // One still waiting or in the air is the same letter. One that comes
        // just as the moth sets out goes with it; the rest wait.
        if(std::any_of(mPost.begin(),mPost.end(),[&](const Parcel& p){return p.id==item.id && p.stage<2;}))continue;
        mPost.push_back({item.id,old==known.end(),mCourier<.5f?1:0,0.f});
    }
}

void Hud::list()
{
    mRows.clear();
    if(mPanel==People && canRead() && LLIMModel::instanceExists())
    {
        std::set<LLUUID> known;
        const auto add=[&](const LLUUID& id,const std::string& label){
            if(!id.isNull() && !label.empty() && known.insert(id).second)
                mRows.push_back({id,AeloFramePolicy::systemDisplay(label),AeloVesper::starred(id)});
        };
        for(const auto& [id,session]:LLIMModel::instance().mId2SessionMap)
        {
            if(!session || id.isNull() || LLMuteList::getInstance()->isMuted(id))continue;
            if(session->isP2PSessionType() && LLMuteList::getInstance()->isMuted(session->mOtherParticipantID))continue;
            add(id,session->mName);
        }
        LLAvatarTracker::buddy_map_t friends;
        LLAvatarTracker::instance().copyBuddyList(friends);
        for(const auto& entry:friends)
        {
            const auto& id=entry.first;
            if(id.isNull() || id==gAgentID || LLAvatarActions::isBlocked(id))continue;
            LLAvatarName name;
            if(LLAvatarNameCache::get(id,&name))
                add(LLIMMgr::computeSessionID(IM_NOTHING_SPECIAL,id),name.getDisplayName());
        }
    }
    if((mPanel==Inventory || mPanel==Outfits) && gInventory.isInventoryUsable() && !AurexaRLV::blocked("showinv"))
    {
        const bool outfits=mPanel==Outfits;
        const auto root=outfits?gInventory.findCategoryUUIDForType(LLFolderType::FT_MY_OUTFITS):gInventory.getRootFolderID();
        const char* key=outfits?"AeloFavoriteOutfits":"AeloVesperFolders";
        std::set<LLUUID> pins;
        if(gSavedPerAccountSettings.controlExists(key))
        {
            const auto ids=gSavedPerAccountSettings.getLLSD(key);
            if(ids.isArray())for(auto i=ids.beginArray();i!=ids.endArray();++i)pins.insert(i->asUUID());
        }
        LLInventoryModel::cat_array_t* folders=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        if(root.notNull())
        {
            if(!gInventory.isCategoryComplete(root))gInventory.fetchDescendentsOf(root);
            gInventory.getDirectDescendentsOf(root,folders,items);
        }
        if(folders)for(const auto& folder:*folders)
        {
            if(!folder || (outfits && folder->getPreferredType()!=LLFolderType::FT_OUTFIT))continue;
            mRows.push_back({folder->getUUID(),folder->getName(),pins.count(folder->getUUID())!=0});
        }
    }
    std::stable_sort(mRows.begin(),mRows.end(),[](const Entry& a,const Entry& b){
        if(a.pinned!=b.pinned)return a.pinned;
        return LLStringUtil::compareInsensitive(a.title,b.title)<0;
    });
    if(mPanel==Light)
    {
        const char* names[]={"Original","Dusk","Silver","Sepia"};
        for(S32 i=0;i<4;++i)mRows.push_back({LLUUID::null,names[i],mLook==i});
    }
    if(mPanel==Settings)
    {
        mRows={{LLUUID::null,"Moth flight",gSavedSettings.getBOOL("AeloVesperMotion")},
               {LLUUID::null,"Vesper sounds",gSavedSettings.getBOOL("AeloVesperSounds")},
               {LLUUID::null,"Size"},{LLUUID::null,"Quiet Circle"},{LLUUID::null,"Themes"},{LLUUID::null,"Notifications"}};
    }
    tips();
}

void Hud::tips()
{
    const char* action=mPanel==Inventory?"Open folder":mPanel==Outfits?"Review outfit":
        mPanel==People?"Add to or remove from Quiet Circle":mPanel==Light?"Preview this look":"Vesper setting";
    for(S32 i=0;i<Pin-Choice;++i)
    {
        mButton[Choice+i]->setToolTip(std::string(mPanel==Settings && mPage+i==SizeRow?SignatureSize::about:action));
        mButton[Pin+i]->setToolTip(std::string(mPanel==Outfits?"Toggle favorite":"Pin or unpin folder"));
    }
}

void Hud::side(S32 panel)
{
    letGo();endVoice();mPanel=mPanel==panel?None:panel;
    mSheetAge=0.f;mPage=0;list();layout();
    if(panel>=Inventory && panel<=Light && overlayOpen())sound("select",panel);
    else sound(overlayOpen()?"open":"close");
    if(overlayOpen())mButton[Close]->setFocus(true);
    else if(gFocusMgr.childHasKeyboardFocus(this))setFocus(false);
}

void Hud::choose(S32 row,bool pin)
{
    if(row<0 || row>=S32(mRows.size()))return;
    const auto item=mRows[row];
    if(mPanel==Settings)
    {
        if(row<2)
        {
            const char* key=row?"AeloVesperSounds":"AeloVesperMotion";
            const bool enabled=!gSavedSettings.getBOOL(key);
            if(row==1 && !enabled)sound("off");
            gSavedSettings.setBOOL(key,enabled);
            if(row==0 || enabled)sound(enabled?"on":"off");
            list();
        }
        else if(row==3)side(People);
        else if(row>SizeRow){side(None);LLFloaterReg::showInstance(row==4?"aurexa_theme":"notification_well_window");}
        return;
    }
    if(mPanel==Light)
    {
        mLook=row;list();sound(row?"select":"reset",row);return;
    }
    if(mPanel==People)
    {
        if(!canRead())return;
        AeloVesper::toggle(item.id);mRows[row].pinned=AeloVesper::starred(item.id);
        sound(mRows[row].pinned?"snap":"off");readMail();return;
    }
    if((mPanel!=Inventory && mPanel!=Outfits) || !gInventory.isInventoryUsable() || AurexaRLV::blocked("showinv"))return;
    const auto* folder=gInventory.getCategory(item.id);
    const bool outfits=mPanel==Outfits;
    const LLUUID root=outfits?gInventory.findCategoryUUIDForType(LLFolderType::FT_MY_OUTFITS):gInventory.getRootFolderID();
    if(!folder || folder->getParentUUID()!=root || folder->getName()!=item.title ||
       (outfits && folder->getPreferredType()!=LLFolderType::FT_OUTFIT))
    {
        list();hint("Folder changed");return;
    }
    if(pin)
    {
        const char* key=outfits?"AeloFavoriteOutfits":"AeloVesperFolders";
        if(!gSavedPerAccountSettings.controlExists(key))return;
        const auto ids=gSavedPerAccountSettings.getLLSD(key);
        LLSD next=LLSD::emptyArray();
        bool remove=false;
        if(ids.isArray())for(auto i=ids.beginArray();i!=ids.endArray();++i)
        {
            if(i->asUUID()==item.id)remove=true;
            else next.append(*i);
        }
        if(!remove)next.append(item.id.asString());
        gSavedPerAccountSettings.setLLSD(key,next);
        mRows[row].pinned=!remove;hint(remove?"Unpinned":"Pinned");sound(remove?"off":"snap");return;
    }
    side(None);
    if(outfits)
    {
        if(!AeloSidekickCollection::wear({item.id,item.title}))hint("Outfit unavailable");
    }
    else LLFloaterReg::showInstance("aelo_inventory_flow",LLSD().with("folder",item.id));
}

void Hud::flip()
{
    if(overlayOpen())side(None);
    mFlying=0;mCourier=9.f;mSealed=true;mPost.clear();
    const auto record=[this]{
        for(S32 i=0;i<mLines && i+mOffset<S32(mMail.size());++i)
        {
            const auto& box=mBox[Letter+i];
            if(!AeloVesper::starred(mMail[i+mOffset].id))
                mFlight[mFlying++]=LLVector2(.5f*(mBox[Mark+i].mLeft+box.mRight),F32(box.getCenterY()));
        }
    };
    if(!mQuiet && !mPrivate)record();
    mReading=false;mOffset=0;
    AeloVesper::hush(!mQuiet);mQuiet=AeloVesper::quiet();readMail();layout();
    mButton[Envelope]->setToolTip(std::string(mQuiet?"Show or hide held messages":"Edit Quiet Circle"));
    if(!mQuiet)record();
    mHung.clear();
    mTransit=0.f;mHitSeal=false;
    sound(mQuiet?"hush":"wake");
}

void Hud::activate(S32 id)
{
    if(mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !mFocused)return;
    if(id>=Inventory && id<=Light){side(id);return;}
    if(id==Brand){side(Settings);return;}
    if(id==Talk){if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");return;}
    if(id==Volume){gSavedSettings.setBOOL("MuteAudio",!gSavedSettings.getBOOL("MuteAudio"));return;}
    if(id==Location)
    {
        if(AurexaRLV::blocked("showloc") || !mLaunch("places",false))hint("Places unavailable");
        else {mSign.push(.3f);sound("travel");}
        return;
    }
    if(id==Moth)
    {
        // Touched, it shakes the dust off. Touched too often, it loses its temper.
        if(!mMotion || mQuiet || mCourier<courierHome || mTransit<rested || mArrive<settles)return;
        mPokes=mNow-mPoked<2.5?mPokes+1:1;mPoked=mNow;
        if(mPokes<4){if(mFlutter>.35f){mFlutter=0.f;sound("needle");}return;}
        mPokes=0;mShriek=mFlutter=0.f;mBlinked=-9.f;mBlinkAt=mTime+2.6f;
        mRope.push(1.1f);mSign.push(.35f);mSnuffer.push(2.2f);
        for(S32 i=0;i<=Tools;++i)mTool[i].push(i%2?1.6f:-1.6f);
        sound("apply");return;
    }
    if(id==Hush){flip();return;}
    if(id==Envelope)
    {
        if(!mQuiet || mPrivate){side(People);return;}
        if(overlayOpen())side(None);
        if(!mLines && !mReading){activate(Conversations);return;}
        mReading=!mReading;mOffset=0;mUnseal=mMotion?0.f:1.f;
        readMail();mHung.clear();sound(mReading?"open":"close");layout();return;
    }
    if(id==Conversations)
    {
        if(!mLaunch("chat",false))LLFloaterReg::showInstance("im_container");
        sound("open");return;
    }
    if(id==Previous || id==Next){mOffset+=id==Previous?-mLines:mLines;mHung.clear();sound("select",1);layout();return;}
    if(id>=Letter && id<Close)
    {
        const S32 index=mOffset+(id-Letter)%3;
        if(!canRead() || index>=S32(mMail.size()) || !LLIMModel::instanceExists())return;
        const auto session=mMail[index].id;
        if(!LLIMModel::instance().findIMSession(session))return;
        if(id>=Mark)
        {
            AeloVesper::toggle(session);sound(AeloVesper::starred(session)?"snap":"off");
            readMail();layout();return;
        }
        if(auto* chat=LLFloaterIMSession::show(session))chat->setFocus(true);
        else LLFloaterReg::showInstance("im_container");
        sound("open");mReadAt=0.;return;
    }
    if(id==Close){side(None);return;}
    if(id==Back || id==Forward){mPage+=id==Back?-mCapacity:mCapacity;layout();tips();sound("select",1);return;}
    if(id>=Choice && id<Brand){choose(mPage+(id-Choice)%(Pin-Choice),id>=Pin);layout();return;}
    if(id==Open)
    {
        const S32 panel=mPanel;side(None);
        if(panel==Settings)mDirectory();
        else if(panel==People)LLFloaterReg::showInstance("aelo_people");
        else if(panel==Light)LLFloaterReg::showInstance("aurexa_environment");
        else if(AurexaRLV::blocked("showinv") || !mLaunch(panel==Inventory?"inventory":"appearance",false))
            hint("This tool is unavailable");
    }
}

void Hud::layout()
{
    const S32 w=mW,h=mH;
    mBox={};
    // The moth, its bar and the rack hang from the top left corner, the watch
    // and the medals from the right one, and the sign from between them.
    const bool stacked=w<540 && h>=310,low=h<310;
    mScale=stageFit(w,h);
    mJewels=llmax(.53f,mScale);
    const auto px=[this](F32 n){return ll_round(n*mScale);};
    mBox[Moth]=centered(px(172),h-px(102),px(236),px(148));
    mBox[Hush]=LLRect(px(308),h-px(48),px(434),h-px(194));
    const S32 medal=llmax(36,px(44)),ax=w-llmax(24,px(38)),ay=h-(stacked?74:low?22:llmax(26,px(46)));
    mBox[Volume]=centered(ax,ay+(low?0:px(5)),medal,medal);
    mBox[Talk]=centered(ax-medal-px(10),ay-(low?0:px(4)),medal,medal);
    const S32 left=px(434)+6,right=stacked?w-8:mBox[Talk].mLeft-(w<820?8:llmax(92,px(118)));
    const S32 span=llmax(1,llmin(right-left,llmax(160,px(400))));
    const S32 cx=stacked?right-span/2:llclamp(w/2,left+span/2,right-(span+1)/2);
    mBox[Location]=centered(cx,h-(low?22:llmax(26,px(46))),span,low?40:llmax(46,px(68)));
    const S32 sky=mBox[Location].mRight+px(26),clear=right-px(26);
    mSpiderX=low || stacked || clear-sky<px(20)?0:(sky+clear)/2;

    // Five hooks on the mantel, and what hangs from each of them.
    const auto jx=[this](F32 n){return ll_round(n*mJewels);};
    mMantel=LLRect(w-jx(412),jx(211),w-jx(12),jx(12));
    constexpr F32 hooks[]={-152.5f,-76.7f,-3.3f,71.7f,146.7f};
    for(S32 i=0;i<=Tools;++i)
    {
        const S32 x=w-ll_round(mJewels*(212.f-hooks[i])),half=llmax(17,S32(35.4f*mJewels));
        mBox[i]=LLRect(x-half,jx(138),x+half,jx(12));
    }
    mBox[Brand]=LLRect(mMantel.mLeft+jx(6),jx(262),mMantel.mLeft+jx(160),jx(212));

    // The heading, three letters, and the envelope for what is held.
    const S32 lx=llmax(8,px(22)),rackWidth=llmin(w-lx-8,llmax(196,px(300)));
    const S32 heading=llmax(30,px(42)),footer=llmax(34,px(48));
    const S32 top=h-px(194);
    S32 floor=6;
    for(S32 i=0;i<=Tools;++i)
        if(mBox[i].mLeft<lx+rackWidth+6)floor=llmax(floor,mMantel.mTop+6);
    const S32 room=top-floor;
    mInline=room<heading+footer;
    mPitch=llmax(42,llmin(llmax(46,px(56)),(room-heading-footer)/3));
    mLines=llclamp((room-heading-footer)/mPitch,0,3);
    if(!mLines || mMail.empty())mOffset=0;
    else mOffset=llclamp(mOffset/mLines,0,(S32(mMail.size())-1)/mLines)*mLines;
    const S32 shown=llmin(mLines,S32(mMail.size())-mOffset);
    mRack=LLRect(lx,top,lx+rackWidth,top-(mInline?34:heading+footer+shown*mPitch));
    if(mInline)
    {
        mBox[Conversations]=LLRect(lx,top,lx+62,top-34);
        mBox[Envelope]=LLRect(lx+64,top,mRack.mRight,top-34);
    }
    else
    {
        // Its ribbon is centred on the moth, and gives way to the word under
        // the candle. The arrows for more letters are on it.
        const S32 center=top-heading/2,arrow=llmax(24,px(28)),edge=ll_round(344.f*mScale-.5f*tag())-2;
        const S32 wide=llmin(rackWidth,llmax(112,px(236))),end=llmin(px(172)+wide/2,edge),from=llmax(lx-4,end-wide);
        mBox[Conversations]=LLRect(from,top,end,top-heading);
        mBox[Hush].mBottom=top-heading;
        const S32 inset=ll_round(.13f*(end-from))+arrow/2-2;
        if(mLines>0 && mOffset>0)mBox[Previous]=centered(from+inset,center,arrow,arrow);
        if(mLines>0 && mOffset+mLines<S32(mMail.size()))mBox[Next]=centered(end-inset,center,arrow,arrow);
        mBox[Envelope]=LLRect(lx,mRack.mBottom+footer,mRack.mRight,mRack.mBottom);
    }
    // In a low, narrow window there is no room left for the plate.
    if(mBox[Brand].mLeft<mRack.mRight && mBox[Brand].mTop>mRack.mBottom)mBox[Brand]=LLRect();
    const S32 indent=llmax(34,px(44));
    for(S32 i=0;i<shown;++i)
    {
        if(awaited(mMail[i+mOffset].id))continue;
        const S32 y=top-heading-i*mPitch;
        mBox[Mark+i]=LLRect(lx,y,lx+indent,y-mPitch+1);
        mBox[Letter+i]=LLRect(lx+indent,y,mRack.mRight,y-mPitch+1);
    }
    mPocket={};
    if(overlayOpen())
    {
        // An open panel has a size of its own, see SignatureSize::Line.
        const F32 d=llmax(.53f,mSize.sheet),u=llclamp(d,.9f,1.2f);
        const S32 head=ll_round(54.f*u),feet=ll_round(50.f*u),most=mPanel==Settings?6:5;
        const S32 pitch=llclamp((h-head-feet-26)/most,28,ll_round(36.f*u));
        mCapacity=llclamp((h-head-feet-26)/pitch,1,most);
        mPage=mRows.empty()?0:llclamp(mPage/mCapacity,0,(S32(mRows.size())-1)/mCapacity)*mCapacity;
        const S32 rows=llmax(1,llmin(mCapacity,S32(mRows.size())-mPage));
        const S32 ph=head+feet+rows*pitch,pw=llmin(ll_round(272.f*u),w-28);
        const S32 base=llmax(12,llmin(h-ph-14,ll_round(211.f*d)+14)),edge=w-(w>570?26:14);
        mPocket=LLRect(edge-pw,base+ph,edge,base);
        const S32 title=mPocket.mTop-ll_round(27.f*u);
        // Clear of the moths in the corners of the frame.
        const S32 middle=mPocket.getCenterX(),half=llmin(ll_round(70.f*u),pw/2-52);
        mBox[Close]=centered(edge-ll_round(50.f*u),title,30,30);
        mBox[Open]=LLRect(middle-half,base+feet-6,middle+half,base+6);
        if(mPage>0)mBox[Back]=centered(middle-half-13,base+feet/2,24,32);
        if(mPage+mCapacity<S32(mRows.size()))mBox[Forward]=centered(middle+half+13,base+feet/2,24,32);
        for(S32 i=0;i<rows && i+mPage<S32(mRows.size());++i)
        {
            const S32 y=mPocket.mTop-head-i*pitch;
            const bool pin=mPanel==Inventory || mPanel==Outfits;
            mBox[Choice+i]=LLRect(mPocket.mLeft+4,y,edge-(pin?44:4),y-pitch);
            if(pin)mBox[Pin+i]=LLRect(edge-44,y,edge-4,y-pitch);
        }
        mSize.run(mPocket.mLeft+68.f*u,edge-72.f*u);
        if(mPocket.mLeft<mBox[Brand].mRight && mPocket.mBottom<mBox[Brand].mTop)mBox[Brand]=LLRect();
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButton[i];if(!b)continue;
        const bool on=!mBox[i].isEmpty() && (!overlayOpen() || (i>=Close && i<Brand) || (i<Tools && mBox[i].mTop<mPocket.mBottom));
        if(b->getVisible()!=on)b->setVisible(on);
        if(on && b->getRect()!=mBox[i])b->setShape(mBox[i]);
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const bool first=fresh || mOwner!=gAgentID || mLogin!=gAgent.getSessionID();
    mFocused=gFocusMgr.getAppHasFocus();
    if(first)
    {
        sleep();mOwner=gAgentID;mLogin=gAgent.getSessionID();AeloVesper::start();
        mButton[Envelope]->setToolTip(std::string("Edit Quiet Circle"));
        sound("arrive");
    }
    mW=getRect().getWidth();mH=getRect().getHeight();
    if(mSizing && (!mFocused || LLModalDialog::activeCount()))letGo();
    if(mTalking && (!mFocused || !mButton[Talk]->hasMouseCapture() || LLModalDialog::activeCount()))endVoice();
    mNow=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mFocused && mLast>0.?llclamp(F32(mNow-mLast),0.f,.1f):0.f;
    mLast=mNow;
    mMotion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
        !AeloHudPack::reduceDockMotion() && gSavedSettings.getBOOL("AeloVesperMotion");
    const bool hide=!canRead();
    if(hide!=mPrivate)
    {
        mPrivate=hide;mReadAt=0.;
        if(hide){mReading=false;mOffset=0;}
        mFlying=0;mCourier=9.f;mSealed=true;mPost.clear();mHung.clear();
        if(mPanel==People)list();
    }
    if((mPanel==Inventory || mPanel==Outfits) && AurexaRLV::blocked("showinv"))side(None);
    const auto age=[&](F32& clock,F32 most){clock=mMotion?llmin(most,clock+dt):most;};
    age(mArrive,99.f);age(mTransit,99.f);age(mCourier,9.f);age(mFlutter,9.f);age(mShriek,9.f);age(mStamp,9.f);age(mSheetAge,9.f);
    if(mMotion)mTime+=dt;
    // Reveal the ink of what was held.
    mUnseal=unit(mUnseal+(mMotion?dt/.42f:1.f));
    if(mNow>=mReadAt)refresh(mMotion && !hide && mReadAt>0. && mTransit>2.25f && mArrive>settles && mLines>0 && mOffset==0 && !overlayOpen());
    // The wax goes on with a snap, except under Hush, which keeps the room quiet.
    if(!mSealed && mCourier>=courierSeal)
    {
        if(mCourier<courierSeal+.3f && !mQuiet)sound("snap");
        mSealed=true;
    }
    if(!mHitSeal && mTransit>stamped)
    {
        if(mMotion && mTransit<1.1f && mQuiet && mFlying>0){sound("snap");mStamp=0.f;}
        mHitSeal=true;
    }
    mSnuffed=mQuiet?mTransit>=snuffed:mTransit<.3f;
    // Keep a temporary look local to this HUD. Reduce motion also bypasses
    // the colour transition, and removing the theme releases the grade.
    constexpr AeloVesper::Grade looks[]={{},{.78f,1.06f,.17f,-.09f},{1.f,1.16f,0.f,-.04f},{.78f,1.08f,.52f,.58f}};
    const auto& target=looks[mLook];
    const auto fade=[dt,this](F32& v,F32 to){
        v=(!mMotion || std::abs(to-v)<.001f)?to:to+(v-to)*std::exp(-dt*9.f);
    };
    fade(mGrade.strength,target.strength);fade(mGrade.contrast,target.contrast);
    fade(mGrade.saturation,target.saturation);fade(mGrade.warmth,target.warmth);
    AeloVesper::preview(mGrade);
    mSize.step(fitOf(mW,mH),overlayOpen(),mSizing,mHot!=None && mHot==sizeLine(),mNow,dt,mMotion);
    layout();
    deliver(dt);
    rehang(dt);
    const S32 hot=mSizing?sizeLine():covered || !mFocused?None:
        !overlayOpen() && mBox[Tools].pointInRect(mouse.mX,mouse.mY)?Tools:hit(mouse.mX,mouse.mY);
    if(hot!=mHot && hot>=0 && !first)
    {
        const F32 way=mouse.mX>=mPointer.mV[VX]?1.f:-1.f;
        if(hot<=Tools)mTool[hot].push(1.5f*way);
        else if(hot==Talk || hot==Volume)mMedal[hot-Talk].push(1.6f*way);
        else if(hot==Location)mSign.push(.22f*way);
        else if(hot==Hush && !mQuiet)mSnuffer.push(1.1f*way);
        if(hot<=Volume || hot==Hush || hot==Brand || (hot>=Letter && hot<Close))sound("focus");
        if(hot>=Letter && hot<Mark)for(auto& h:mHung)if(h.line==hot-Letter)h.sway.push(.22f*way);
    }
    mHot=hot;
    for(S32 i=0;i<Count;++i)
    {
        const auto* b=mButton[i];
        const bool on=i==mHot || (i==Tools && mToolsOver && !covered && !overlayOpen()) || (b && b->getVisible() && b->hasFocus());
        mHover[i]+=((on?1.f:0.f)-mHover[i])*(mMotion?1.f-std::exp(-dt*15.f):1.f);
    }
    stir(dt,!covered && mFocused);
    mPointer=LLVector2(F32(mouse.mX),F32(mouse.mY));
}

// The post: who carries what, and where it is set down.
void Hud::deliver(F32 dt)
{
    // Letters whose line has gone from sight (read, paged away or under a
    // pocket) leave the moth's care, and so do those long since sealed.
    const bool rack=mMotion && rackOut();
    const auto dropped=std::erase_if(mPost,[&](const Parcel& p){return !rack || rowOf(p.id)==None || (p.stage==2 && p.since>5.4f);});
    if(dropped)layout();
    const bool waiting=std::any_of(mPost.begin(),mPost.end(),[](const Parcel& p){return p.stage==0;});
    // Home, the moth takes everything that is waiting in one flight. While
    // more waits it hurries back for it.
    if(waiting && dt>0.f && mCourier>=courierHome && mTransit>2.25f && mShriek>2.f)
    {
        for(auto& p:mPost)if(p.stage==0)p.stage=1;
        mCourier=mDustFrom=0.f;mSealed=false;
        if(!mQuiet)sound("send");
    }
    else if(waiting && mCourier>=courierUp && mCourier<courierHome)mCourier+=.7f*dt;
    // Set down, the letters are sealed one after another.
    F32 turn=0.f;
    for(auto& p:mPost)
    {
        if(p.stage==1 && mCourier>=courierDown)
        {
            p.stage=2;p.since=-turn;turn+=.12f;
            mRope.push(.16f);layout();
        }
        else if(p.stage==2)p.since+=dt;
    }
    // On its way down, and by the letters for the wax, it keeps to the
    // topmost of them and follows that line if newer post pushes it down.
    // If they have all gone it turns for home from wherever it is.
    if(mCourier>=courierUp)return;
    S32 line=None;
    for(const auto& p:mPost)
        if(p.stage==1 || (p.stage==2 && p.since<1.5f))line=line==None?rowOf(p.id):llmin(line,rowOf(p.id));
    if(line==None)
    {
        mFrom=mSeenAt;mFromSize=mSeenWide/(300.f*mScale);mCourier=mDustFrom=courierUp;mSealed=true;
        return;
    }
    const LLVector2 to(mRack.mRight-25.f*mScale,mRack.mTop-llmax(30.f,42.f*mScale)-(line+.5f)*mPitch+9.f*mScale);
    mLand=mCourier<=dt?to:to+(mLand-to)*std::exp(-dt*10.f);
    mFrom=mLand;mFromSize=.36f;
}

void Hud::rehang(F32 dt)
{
    const S32 shown=mPrivate || !rackOut()?0:llclamp(S32(mMail.size())-mOffset,0,mLines);
    // Taken to a new size, they go with the rack at once.
    const bool moved=mHungTop!=mRack.mTop;
    mHungTop=mRack.mTop;
    for(auto& h:mHung)h.line=None;
    for(S32 i=0;i<shown;++i)
    {
        const auto& mail=mMail[i+mOffset];
        const F32 y=F32(mRack.mTop-llmax(30,ll_round(42.f*mScale))-i*mPitch);
        auto at=std::find_if(mHung.begin(),mHung.end(),[&](const Hung& h){return h.id==mail.id && h.gone<0.f;});
        if(at==mHung.end())
        {
            Hung fresh;
            fresh.id=mail.id;fresh.y=fresh.goal=y;fresh.age=mMotion?-.09f*i-llmax(0.f,.7f-mArrive):9.f;
            mHung.push_back(fresh);at=std::prev(mHung.end());
        }
        if(moved)at->y+=y-at->goal;
        at->mail=mail;at->goal=y;at->line=i;
        if(awaited(mail.id))at->age=0.f;
    }
    for(auto& h:mHung)if(h.line==None && h.gone<0.f)
    {
        h.gone=0.f;
        h.burns=std::none_of(mMail.begin(),mMail.end(),[&](const Thread& mail){return mail.id==h.id;});
    }
    // What burns is let go before the rest move up into its place.
    const bool burning=std::any_of(mHung.begin(),mHung.end(),[](const Hung& h){return h.burns && h.gone<.55f;});
    const F32 slow=mMotion?std::exp(-dt*(burning?.8f:9.f)):0.f,foot=mBox[Envelope].isEmpty()?0.f:F32(mBox[Envelope].getCenterY());
    mFoot=mFoot<=0.f || moved || !rackOut()?foot:foot+(mFoot-foot)*(foot<mFoot?(mMotion?std::exp(-dt*11.f):0.f):slow);
    for(auto& h:mHung)
    {
        if(h.gone>=0.f)h.gone+=dt*(h.burns?1.f:4.5f);
        else if(!awaited(h.id))h.age=mMotion?llmin(9.f,h.age+dt):9.f;
        h.y=mMotion?h.goal+(h.y-h.goal)*(h.goal>h.y?slow:std::exp(-dt*11.f)):h.goal;
        if(std::abs(h.y-h.goal)<.3f)h.y=h.goal;
        h.sway.step(0.f,dt,mMotion,64.f,3.2f);
    }
    std::erase_if(mHung,[&](const Hung& h){return h.gone>=(mMotion?1.f:0.f) || (h.gone>=0.f && !rackOut());});
}

// Everything that moves on its own, and what the pointer does to it.
void Hud::stir(F32 dt,bool pointed)
{
    const auto spring=[&](AeloMotion::Spring& s,F32 goal,F32 stiffness,F32 damping)
    {
        if(mMotion)s.step(goal,dt,stiffness,damping);
        else s.snap(goal);
    };
    const auto ease=[&](F32& value,F32 goal,F32 rate){value+=(goal-value)*(mMotion?1.f-std::exp(-dt*rate):1.f);};
    spring(mDusk,mQuiet?1.f:0.f,40.f,11.f);
    spring(mFlame,mSnuffed || (mMotion && mArrive<.8f)?0.f:1.f,mSnuffed?420.f:150.f,mSnuffed?40.f:11.f);
    const bool sealing=std::any_of(mPost.begin(),mPost.end(),[](const Parcel& p){
        return p.stage==2 && p.since>=courierSeal-courierDown && p.since<courierSeal-courierDown+1.2f;});
    const bool filling=mFlying>0 && mTransit<(mQuiet?.8f:.5f);
    spring(mFlap,mReading || filling?1.f:mMotion?llmax(.92f*mHover[Envelope],sealing?.6f:0.f):0.f,190.f,17.f);
    for(S32 i=0;i<=Tools;++i)
    {
        const bool down=i==Tools?!overlayOpen() && mToolsDown:mButton[i]->hasMouseCapture();
        if(down && mPress[i].value<.05f && mPress[i].velocity<1.f)
        {
            mTool[i].push(i==Tools?-2.4f:2.4f);
            for(S32 j=0;j<=Tools;++j)if(j!=i)mTool[j].push((j>i?1.f:-1.f)/(1.f+std::abs(F32(j-i))));
        }
        spring(mPress[i],down?1.f:0.f,900.f,30.f);
        spring(mLift[i],llmax(mHover[i],mPanel==i?1.f:0.f),200.f,19.f);
        mTool[i].step(0.f,dt,mMotion,42.f+5.f*(i%3),1.9f);
    }
    for(auto& medal:mMedal)medal.step(0.f,dt,mMotion,58.f,2.1f);
    mBob.step(0.f,dt,mMotion,74.f,2.4f);
    mRope.step(0.f,dt,mMotion,34.f,2.1f);mSign.step(0.f,dt,mMotion,40.f,2.2f);
    mWatch.step(.035f*drift(.8f*mTime,2.f),dt,mMotion,36.f,1.6f);mSnuffer.step(0.f,dt,mMotion,48.f,1.7f);
    spring(mBarred[0],LLVoiceClient::getInstance()->voiceEnabled()?0.f:1.f,420.f,22.f);
    spring(mBarred[1],gSavedSettings.getBOOL("MuteAudio")?1.f:0.f,420.f,22.f);
    for(S32 i=0;i<S32(mTick.size());++i)
    {
        const bool on=overlayOpen() && mPage+i<S32(mRows.size()) && mRows[mPage+i].pinned;
        ease(mTick[i],on?1.f:0.f,mSheetAge<.05f?200.f:16.f);
    }
    if(!mMotion)
    {
        mReach=0.f;mBeat=0.f;mRage=0.f;mSpider=0.f;
        for(auto* s:{&mHeed,&mRouse,&mSpread,&mGazeX,&mGazeY,&mLean})s->snap(0.f);
        mLids.snap(mQuiet?.5f:1.f);mPupil.snap(1.f);mBlinked=-9.f;
        return;
    }
    // The moth turns toward the pointer, rouses when it comes close, and its
    // eyes never leave it for long.
    const F32 calm=1.f-smooth(mDusk.value),d=llmax(.1f,mScale);
    const F32 mx=(mPointer.mV[VX]-172.f*mScale)/d,my=(mPointer.mV[VY]-(mH-92.f*mScale))/d;
    const F32 reach=std::hypot(mx,my);
    const bool settled=mArrive>settles,home=mCourier>=courierHome && settled,wild=mShriek<1.9f;
    const F32 touch=pointed && home?unit(1.9f-reach/85.f):0.f;
    spring(mRouse,calm*touch,110.f,13.f);
    spring(mHeed,pointed?calm*llclamp(mx/500.f,-1.f,1.f):0.f,50.f,12.f);
    const bool flying=(mArrive>comes && !settled) || mCourier<courierDown-.04f || (mCourier>=courierUp && mCourier<courierHome);
    const bool sitting=mCourier>=courierDown-.04f && mCourier<courierUp;
    const F32 flutter=mFlutter<.95f?1.f-mFlutter/.95f:0.f;
    ease(mReach,flying?1.05f:sitting?.3f:wild?.42f:llmax(.95f*flutter,.10f+.10f*mRouse.value),flying || wild?16.f:7.f);
    mBeat=std::fmod(mBeat+dt*(flying?25.f:sitting?7.f:wild?46.f:flutter>0.f?27.f:1.5f+1.2f*mRouse.value),F_TWO_PI*50.f);
    spring(mSpread,wild?1.25f:sitting?-.35f:.42f*mRouse.value-.3f*smooth(mDusk.value),wild?260.f:70.f,wild?15.f:12.f);
    ease(mRage,mShriek<2.4f?1.f:0.f,mShriek<2.4f?18.f:2.2f);
    if(mCourier-dt<courierHome && mCourier>=courierHome && mCourier<courierHome+.2f)mFlutter=.35f;
    if(mArrive>=settles && mArrive-dt<settles){mFlutter=.25f;mRope.push(.3f);}
    const bool shut=mArrive<settles+.35f;
    spring(mLids,shut?0.f:wild?1.2f:flying?.9f:mQuiet?.46f:.94f+.12f*mRouse.value,wild?600.f:210.f,wild?26.f:20.f);
    spring(mPupil,wild?.42f:mQuiet?1.7f:1.f+1.5f*mRouse.value+.5f*flutter,120.f,14.f);
    if(mTime>=mBlinkAt)
    {
        mBlinked=mTime;
        mBlinkAt=mTime+(roll()<.24f?.32f:2.2f+3.8f*roll());
    }
    if(mTime>=mGlanceAt)
    {
        // A new letter is always worth a look. Left alone, it watches the room.
        F32 gx=mx,gy=my;
        if(sitting || mCourier<.4f){gx=140.f;gy=-190.f;}
        else if(!pointed || (reach>520.f && roll()<.45f)){gx=560.f*(roll()-.35f);gy=-420.f*roll()+60.f;}
        mGlanceX=gx/std::sqrt(gx*gx+26000.f);mGlanceY=gy/std::sqrt(gy*gy+26000.f);
        mGlanceAt=mTime+(reach<240.f?.03f:.09f+.4f*roll());
    }
    spring(mGazeX,mGlanceX,900.f,46.f);spring(mGazeY,mGlanceY,900.f,46.f);
    spring(mLean,wild?1.f:0.f,90.f,7.f);
    // A spider lets itself down now and then, and will not be touched.
    if(mSpiderX>0 && settled)
    {
        const F32 sy=mH-(12.f+150.f*mSpider)*mScale,away=std::hypot(mPointer.mV[VX]-mSpiderX,mPointer.mV[VY]-sy);
        const bool scared=pointed && mSpider>.02f && away<76.f*d;
        if(scared || mShriek<.5f){mSpiderStay=0.f;mSpiderNext=mTime+18.f+20.f*roll();}
        else if(mTime>=mSpiderNext){mSpiderStay=9.f+8.f*roll();mSpiderNext=mTime+34.f+30.f*roll();}
        mSpiderStay=llmax(0.f,mSpiderStay-dt);
        const F32 goal=mSpiderStay>0.f?1.f:0.f;
        // It goes down in short lengths of thread, and up in a hurry.
        const F32 rate=goal>mSpider?.26f*llmax(0.f,std::sin(3.1f*mTime))*unit(4.f*(goal-mSpider)):mShriek<.5f || away<140.f*d?-2.6f:-.36f*unit(3.f*mSpider+.2f);
        mSpider=unit(mSpider+rate*dt);
        if(goal<.5f && mSpider<.01f)mSpider=0.f;
    }
}
