// SPDX-License-Identifier: LGPL-2.1-only
// PAPERCRAFT's paper work: the passport with its three stops, airmail, and the
// five bookmarks of the crane. Nothing here travels, sends or shares by itself.

LLUUID Hud::participant(const LLUUID& id) const
{
    if(!letters() || id.isNull())return LLUUID::null;
    auto* session=LLIMModel::instance().findIMSession(id);
    if(!session || !session->isP2P() || session->mOtherParticipantID.isNull() ||
       LLAvatarActions::isBlocked(session->mOtherParticipantID))return LLUUID::null;
    return session->mOtherParticipantID;
}
const LLViewerInventoryItem* Hud::landmark(const Stop& stop) const
{
    if(!places() || stop.id.isNull())return nullptr;
    const auto* item=gInventory.getItem(stop.id);
    if(!item || item->getIsLinkType() || item->getType()!=LLAssetType::AT_LANDMARK ||
        item->getAssetUUID().isNull() || (stop.asset.notNull() && item->getAssetUUID()!=stop.asset))return nullptr;
    const auto trash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
    if(trash.notNull() && gInventory.isObjectDescendentOf(stop.id,trash))return nullptr;
    return item;
}
bool Hud::point(S32 i,LLVector3d& at) const
{
    if(i<0 || i>=S32(mRoute.size()) || !landmark(mRoute[i]))return false;
    auto* mark=gLandmarkList.getAsset(mRoute[i].asset);
    return mark && mark->getGlobalPos(at) && at.length()>1.;
}
// Only the user's own inventory references and the length of the stamped
// prefix survive logout. Region names, coordinates and letters do not.
void Hud::save()
{
    if(!owner())return;
    LLSD value;
    value["owner"]=mOwner;
    value["stamped"]=mDone;
    for(const auto& stop:mRoute)value["stops"].append(LLSD().with("item",stop.id).with("asset",stop.asset));
    gSavedPerAccountSettings.setLLSD(storeKey,value);
}
void Hud::load()
{
    stopGuide();mOwner=gAgentID;mRoute.clear();mDone=0;mPending.setNull();
    if(!owner()){mOwner.setNull();return;}
    const LLSD data=gSavedPerAccountSettings.getLLSD(storeKey);
    if(data["owner"].asUUID()!=mOwner || !data["stops"].isArray())return;
    for(S32 i=0;i<llmin(stops,S32(data["stops"].size()));++i)
    {
        const auto row=data["stops"][i];
        Stop stop{row["item"].asUUID(),row["asset"].asUUID()};
        if(stop.id.isNull() || stop.asset.isNull())break;
        mRoute.push_back(stop);
    }
    mDone=llclamp(data["stamped"].asInteger(),0,S32(mRoute.size()));
}
void Hud::filterItems()
{
    mQuery=mEditor->getText();
    auto key=mQuery;LLStringUtil::trim(key);LLStringUtil::toLower(key);
    mMatches.clear();mFirst=0;
    for(S32 i=0;i<S32(mItems.size());++i)
    {
        if(!key.empty())
        {
            auto value=mItems[i].name;LLStringUtil::toLower(value);
            if(value.find(key)==std::string::npos)continue;
        }
        mMatches.push_back(i);
    }
}
void Hud::collect()
{
    mItems.clear();
    if((mPage==Page::Choose || mPage==Page::Draft) && places())
    {
        // Restrict the scan to the two local landmark trees on opening
        // the picker. Favorites come first and may link into Landmarks.
        std::set<LLUUID> seen;
        const S32 reserved=mPage==Page::Draft?mDone:S32(mRoute.size());
        for(S32 i=0;i<reserved;++i)seen.insert(mRoute[i].id);
        for(const auto type:{LLFolderType::FT_FAVORITE,LLFolderType::FT_LANDMARK})
        {
            const auto folder=gInventory.findCategoryUUIDForType(type);
            if(folder.isNull())continue;
            LLInventoryModel::cat_array_t folders;
            LLInventoryModel::item_array_t items;
            gInventory.collectDescendents(folder,folders,items,false);
            const S32 first=S32(mItems.size());
            for(const auto& item:items)
            {
                if(!item || item->getType()!=LLAssetType::AT_LANDMARK)continue;
                const auto id=item->getLinkedUUID();
                if(seen.insert(id).second)
                    if(const auto* obj=landmark({id,LLUUID::null}))mItems.push_back({id,obj->getName()});
            }
            if(mPage==Page::Choose)std::sort(mItems.begin()+first,mItems.end(),[](const Item& a,const Item& b){return a.name<b.name;});
        }
    }
    else if(mPage==Page::Inbox && letters())
    {
        if(auto* list=LLFloaterIMContainer::findInstance())
            for(const auto& [id,item]:list->aeloConversations())
                if(item && participant(id).notNull())mItems.push_back({id,item->getDisplayName()});
        auto& model=LLIMModel::instance();
        std::stable_sort(mItems.begin(),mItems.end(),[&](const Item& a,const Item& b)
            {return model.getNumUnread(a.id)>model.getNumUnread(b.id);});
    }
}
void Hud::deal()
{
    // Sample without replacement. The draft owns no persistent data.
    // Completed stops keep their stamps even when redrawing the trip.
    const auto last=mDone<S32(mDraft.size())?mDraft[mDone].id:LLUUID::null;
    mDraft.assign(mRoute.begin(),mRoute.begin()+mDone);
    S32 remaining=S32(mItems.size());
    while(remaining>0 && S32(mDraft.size())<stops)
    {
        S32 pick=ll_rand(remaining);
        if(remaining>1 && S32(mDraft.size())==mDone && mItems[pick].id==last)
            pick=(pick+1)%remaining;
        const auto id=mItems[pick].id;
        --remaining;
        if(pick!=remaining)std::swap(mItems[pick],mItems[remaining]);
        const auto* item=landmark({id,LLUUID::null});
        if(!item)continue;
        const auto asset=item->getAssetUUID();
        if(std::none_of(mDraft.begin(),mDraft.end(),[&](const Stop& stop){return stop.asset==asset;}))
            mDraft.push_back({id,asset});
    }
    if(S32(mDraft.size())==mDone)
    {
        turn(Page::Trail);
        return hint("Add a new landmark in Places first");
    }
    mPageAt=mT;
}
void Hud::toggleGuide()
{
    if(!places() || mDone>=S32(mRoute.size()) || !landmark(mRoute[mDone]))
        return hint("Choose a landmark first");
    if(mGuiding==mRoute[mDone].id)
    {
        stopGuide();sound("off");return;
    }
    stopGuide();
    mGuiding=mRoute[mDone].id;mLocated=false;mFindUntil=mNow+25.;
    turn(Page::World);sound("travel");
    burst(cx(),.86f*low(),10);
    hint("Follow the petals and the needle · stamp within 12 m");
}
// Only guide the explicitly selected stop. Closing a trail, changing the
// itinerary or revoking location access never advances to another target.
void Hud::trackGuide()
{
    if(mGuiding.isNull())return;
    const bool quick=mShortcut.id.notNull();
    if(quick)
    {
        if(!landmark(mShortcut))return stopGuide();
    }
    else if(mDone>=S32(mRoute.size()) || mGuiding!=mRoute[mDone].id || !landmark(mRoute[mDone]))
        return stopGuide();
    if(!mLocated && mNow>=mCheckAt)
    {
        if(quick)
        {
            auto* mark=gLandmarkList.getAsset(mShortcut.asset);
            mLocated=mark && mark->getGlobalPos(mWaypoint) && mWaypoint.length()>1.;
        }
        else mLocated=point(mDone,mWaypoint);
        if(!mLocated && mNow>=mFindUntil)
        {
            stopGuide();
            return hint("Could not locate that stop. Check it in Places.");
        }
    }
    if(!mLocated)return;
    const auto diff=mWaypoint-gAgent.getPositionGlobal();
    const auto& forward=LLViewerCamera::getInstance()->getAtAxis();
    mBearing=std::atan2(forward.mV[VX],forward.mV[VY])-F32(std::atan2(diff.mdV[VX],diff.mdV[VY]));
    mMeters=F32(diff.length());
    mLevel=F32(diff.mdV[VZ]);
    if(mMeters<=12.f && mPage==Page::World && !mTrip.on && mPending.isNull() && gFocusMgr.getAppHasFocus() &&
        gAgent.getTeleportState()==LLAgent::TELEPORT_NONE && !LLViewerParcelMgr::getInstance()->getTeleportInProgress())
    {
        // A quick guide never earns a passport stamp or edits the route.
        stopGuide();
        if(quick){sound("stamp");mFoxy.happy=mT+1.4f;hint("You’ve reached your bookmark");}
        else stamp();
    }
}
// Saved favorites first. One may itself be a link to an item in Landmarks, so
// the same place counts once by its asset.
S32 Hud::gather(std::array<Stop,bookmarks>& into) const
{
    S32 count=0;
    into.fill(Stop{});
    if(!places())return 0;
    std::set<LLUUID> seen;
    for(const auto type:{LLFolderType::FT_FAVORITE,LLFolderType::FT_LANDMARK})
    {
        if(count==bookmarks)break;
        const auto folder=gInventory.findCategoryUUIDForType(type);
        if(folder.isNull())continue;
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t items;
        gInventory.collectDescendents(folder,folders,items,false);
        for(const auto& entry:items)
        {
            if(!entry || entry->getType()!=LLAssetType::AT_LANDMARK)continue;
            const LLUUID id=entry->getLinkedUUID();
            const auto* item=landmark({id,LLUUID::null});
            if(!item || !seen.insert(item->getAssetUUID()).second)continue;
            into[count++]={id,item->getAssetUUID()};
            if(count==bookmarks)break;
        }
    }
    return count;
}
void Hud::quickFold()
{
    if(mPage==Page::Fold)return openPage(Page::World);
    if(mShortcut.id.notNull())
    {
        stopGuide();sound("off");return hint("Walking guide stopped");
    }
    if(!places())return hint("Landmarks unavailable");
    if(mPending.notNull())return hint("Waiting for your arrival");
    std::array<Stop,bookmarks> found{};
    const S32 count=gather(found);
    if(!count)
    {
        openPage(Page::Trail);
        return hint("Save a landmark in Places to use Quick Fold");
    }
    stopVoice();
    turn(Page::Fold);
    mFavorites=found;mChoices=count;mChoice=-1;
    const Spot from=tab();
    mBirdX.snap(from.x);mBirdY.snap(from.y-30.f);
    sound("fan");
    for(S32 i=0;i<count;++i)mLater.in(mT,.1f+.07f*i,[this,i]{if(mPage==Page::Fold)sound("pop",i);});
    mFoxy.look=mT+2.f;mFoxy.asleep=false;
}
void Hud::followBookmark(S32 index)
{
    if(mPage!=Page::Fold || index<0 || index>=mChoices)return;
    const auto target=mFavorites[index];
    if(!landmark(target) || mPending.notNull())
    {
        openPage(Page::World);return hint("Bookmark unavailable");
    }
    stopGuide();
    mShortcut=target;mGuiding=target.id;mFindUntil=mNow+25.;
    mGliders.push_back({mBirdX.x,mBirdY.x,stageX(),ribbonY()-20.f,mT,.89f,None});
    turn(Page::World);sound("travel");
    burst(cx(),.86f*low(),10);
    mFoxy.happy=mT+1.6f;
    hint("Follow the petals and the needle · Stop guide ends it");
}
void Hud::stamp()
{
    ++mDone;save();mStamped=mT;sound("stamp");
    mFoxy.happy=mT+1.6f;mFoxy.hop.hit(150.f);
    hint(mDone==S32(mRoute.size())?"Passport stamped · trail complete":"Passport stamped · open the trail for the next stop");
}
// Says why, when you cannot leave now.
bool Hud::mayTravel()
{
    if(AurexaRLV::blocked("tplm") || (gAgent.isSitting() && AurexaRLV::blocked("unsit"))){hint("Teleport restricted");return false;}
    if(mPending.notNull() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
       LLViewerParcelMgr::getInstance()->getTeleportInProgress()){hint("Teleport in progress");return false;}
    return true;
}
void Hud::travel()
{
    if(!places() || mDone>=S32(mRoute.size()) || !landmark(mRoute[mDone]))return hint("Choose an available landmark first");
    if(!mayTravel())return;
    if(!point(mDone,mTarget))return hint("Locating this landmark. Try again in a moment.");
    if(mNow>=mConfirm){mConfirm=mNow+6.;sound("select",2);return;}
    mPending=mRoute[mDone].id;mDeparted=mNow;
    const auto asset=mRoute[mDone].asset;
    turn(Page::World);sound("stamp");
    gAgent.teleportViaLandmark(asset);
}
// Behind the page: the first press lifts a card and asks, the second one flies.
void Hud::chooseCard(S32 index)
{
    if(!mPeel || index<0 || index>=mCards)return;
    const auto target=mCard[index];
    if(!landmark(target))return hint("Bookmark unavailable");
    if(index==mHere){unpeel();return;}
    if(!mayTravel())return;
    mCardOver[index].hit(6.f);
    if(mAsked!=index || mNow>=mConfirm){mAsked=index;mConfirm=mNow+6.;sound("select",index);return;}
    mAsked=-1;mConfirm=0.;
    stopGuide();
    sound("stamp");
    gAgent.teleportViaLandmark(target.asset);
}
void Hud::arrive(const LLVector3d& at)
{
    const auto id=mPending;mPending.setNull();
    if(id.isNull() || !places() || mDone>=S32(mRoute.size()) || id!=mRoute[mDone].id ||
        !landmark(mRoute[mDone]) || LLFrameTimer::getElapsedSeconds()-mDeparted>180.)return;
    // A region may redirect arrivals. Do not stamp an unrelated trip.
    if((at-mTarget).length()>64.)return hint("Landed too far from the stop to stamp it");
    stopGuide();stamp();
}
void Hud::resolveLinks()
{
    if(!mLinks || !places())return;
    for(S32 i=0;i<S32(mRoute.size());++i)
    {
        LLVector3d at;
        if(!mLinks->urls[i].empty())continue;
        // Region lookup owns one pending request per region. Serialize
        // lookups so two landmarks in one town can share a destination.
        if(mLinks->requested[i] || !point(i,at))return;
        mLinks->requested[i]=true;
        std::weak_ptr<Links> draft=mLinks;
        LLLandmarkActions::getSLURLfromPosGlobal(at,[draft,i](std::string& url){
            if(auto links=draft.lock())links->urls[i]=url;
        });
    }
}
void Hud::post()
{
    if(mRecipient.isNull() || participant(mSession)!=mRecipient)return hint("Open this conversation again");
    std::string message=mEditor->getText();LLStringUtil::trim(message);
    if(mLinks)
    {
        if(!places() || mRoute.empty())return hint("Route sharing unavailable");
        message+=message.empty()?"Paper Trail":"\nPaper Trail";
        for(S32 i=0;i<S32(mRoute.size());++i)
        {
            if(!landmark(mRoute[i]) || mLinks->urls[i].empty())return hint("Still locating a stop. Check your landmarks.");
            message+="\n"+std::to_string(i+1)+". "+mLinks->urls[i];
        }
    }
    if(message.empty())return hint("Write a note or attach a trail");
    if(message.size()>950)return hint("Shorten the note or remove the trail");
    // Only an explicit Send note click reaches the viewer's usual IM
    // pipeline. Opening the recipient or hitting Enter never sends.
    auto* chat=LLFloaterIMSession::findInstance(mSession);
    if(!chat)chat=LLFloaterIMSession::show(mSession);
    if(!chat || participant(mSession)!=mRecipient)return hint("Conversation unavailable");
    chat->sendMsg(message);
    // The letter folds itself and leaves over the roofs.
    mGliders.push_back({cx(),.45f*low(),right()+120.f,-60.f,mT,1.3f,None});
    turn(Page::World);sound("send");
    hint("Airmail handed to Messages");
}
void Hud::turn(Page next)
{
    if(next!=Page::Fold)
    {
        if(mPage==Page::Fold && gFocusMgr.childHasKeyboardFocus(this))gFocusMgr.setKeyboardFocus(nullptr);
        mFavorites.fill(Stop{});mChoices=0;mChoice=-1;mHolding=false;
    }
    const bool write=next==Page::Letter,wasPicker=picker(),wasBook=book();
    if(!write)
    {
        if(mEditor->hasFocus())mEditor->setFocus(false);
        mEditor->setText(std::string());mSession.setNull();mRecipient.setNull();mLinks.reset();
    }
    else if(wasPicker)mEditor->setText(std::string());
    if(next!=Page::Inbox && !write)mAttach=false;
    mPage=next;mFirst=0;mConfirm=0.;mUntil=0.;mCheckAt=0.;
    mDraft.clear();mMatches.clear();mQuery.clear();
    if(!write)collect();
    if(picker())filterItems();
    // It opens from its middle; from then on only a leaf turns.
    if(book() && !wasBook)mBook.x=mBook.v=0.f;
    mBook.to=book()?1.f:0.f;
    if(!mMotion)mBook.snap(mBook.to);
    mPageAt=mT;
    mWrite=write || picker();
    if(mWrite)mEditor->setLabel(LLStringExplicit(write?"Write a note":next==Page::Choose?"Find a landmark":"Find a conversation"));
    else mEditor->setVisible(false);
    layout();
}
void Hud::openPage(Page next)
{
    if(next==Page::Choose || next==Page::Trail || next==Page::Draft || next==Page::Stamps)
    {
        if(!places())return hint("Landmarks unavailable");
        if(mPending.notNull())return hint("Waiting for your arrival");
    }
    if(next==Page::Letter && !letters())return hint("Airmail unavailable");
    sound(next==Page::World?"close":book()?"flip":"book");
    turn(next);
    if(next==Page::Draft)deal();
}
// What the buttons in the journal do.
void Hud::bookAction(S32 id)
{
    if(id==Close)return openPage(mPage==Page::Draft?Page::Trail:Page::World);
    if(id==Prev || id==Next)
    {
        mFirst=llmax(0,mFirst+(id==Prev?-lines:lines));mPageAt=mT;sound("flip");layout();return;
    }
    const S32 i=id-Row;
    if(i>=0 && i<lines)sound("select",i%5);
    if(mPage==Page::Letter)
    {
        if(id==Primary)return post();
        if(id==Secondary)return openPage(Page::Inbox);
        if(id==Tertiary && places() && !mRoute.empty())
        {
            if(mLinks)mLinks.reset();else mLinks=std::make_shared<Links>();
            mAttach=bool(mLinks);
            sound(mLinks?"fold":"unfold");resolveLinks();
        }
        return;
    }
    if(picker())
    {
        if(mPage==Page::Inbox)
        {
            if(id==Primary)return floater("im_container");
            if(id==Secondary){if(!AurexaRLV::blocked("shownames"))floater("aelo_people");return;}
        }
        else
        {
            if(id==Primary)return openPage(Page::Trail);
            if(id==Secondary)return floater("places");
        }
        if(id==Tertiary)return openPage(mPage);
        if(mQuery!=mEditor->getText()){filterItems();layout();return;}
        if(i<0 || i+mFirst>=S32(mMatches.size()))return;
        const auto selected=mItems[mMatches[i+mFirst]].id;
        if(mPage==Page::Inbox)
        {
            mRecipient=participant(selected);
            if(mRecipient.isNull())return hint("Conversation unavailable");
            mSession=selected;
            if(mAttach && places() && !mRoute.empty())mLinks=std::make_shared<Links>();
            return openPage(Page::Letter);
        }
        const auto* obj=landmark({selected,LLUUID::null});
        if(!obj || S32(mRoute.size())>=stops)return hint("Stop unavailable");
        mRoute.push_back({selected,obj->getAssetUUID()});save();return openPage(Page::Trail);
    }
    if(!places() || mPending.notNull())return;
    if(mPage==Page::Draft)
    {
        if(id==Secondary)return openPage(Page::Trail);
        if(id==Tertiary){sound("fan");return deal();}
        if(id!=Primary || S32(mDraft.size())<=mDone)return;
        for(S32 j=mDone;j<S32(mDraft.size());++j)
            if(!landmark(mDraft[j]))return hint("A stop changed. Shuffle the route again.");
        mRoute=mDraft;save();turn(Page::Trail);sound("stamp");
        return hint("Trip saved to your passport");
    }
    if(id==Guide && mPage==Page::Trail)return toggleGuide();
    if(id==Shuffle && mDone<stops)return openPage(Page::Draft);
    if(id==Tertiary){mAttach=true;return openPage(Page::Inbox);}
    if(mPage==Page::Stamps)
    {
        if(id==Primary)return openPage(Page::Trail);
        if(id==Secondary)
        {
            if(mConfirm<=mNow){mConfirm=mNow+6.;return;}
            mDone=0;mRoute.clear();save();openPage(Page::Trail);
        }
        return;
    }
    if(id==Secondary)return openPage(Page::Stamps);
    if(id==Primary)
    {
        if(mDone<S32(mRoute.size()))return travel();
        if(mDone<stops)return openPage(Page::Choose);
        return openPage(Page::Stamps);
    }
    if(id>=Unpin)
    {
        const S32 slot=id-Unpin;
        if(slot<mDone || slot>=S32(mRoute.size()))return;
        mRoute.erase(mRoute.begin()+slot);save();turn(Page::Trail);sound("fold");
        return;
    }
    if(i<0 || i>=stops || i<mDone)return;
    if(i<S32(mRoute.size()))
    {
        if(i==mDone)return toggleGuide();
        std::rotate(mRoute.begin()+mDone,mRoute.begin()+i,mRoute.begin()+i+1);
        save();turn(Page::Trail);hint("Moved to the next stop");
    }
    else openPage(Page::Choose);
}
