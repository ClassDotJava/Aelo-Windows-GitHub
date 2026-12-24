// SPDX-License-Identifier: LGPL-2.1-only
// The drawer reads small, live indexes. Opening a category never fetches
// the contents of a message or scans the entire inventory.
void Hud::refresh()
{
    mRefresh=mNow+.65;
    const auto* region=gAgent.getRegion();
    const auto* parcels=LLViewerParcelMgr::getInstance();
    const bool hide=AurexaRLV::blocked("showloc");
    mPlace=hide?"Location hidden":region?region->getName():"World";
    mParcel=hide || !region || !parcels?"":parcels->getAgentParcelName();
    mMoney=!gStatusBar || gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?"L$ ••••":
        AeloWallet::shown("L$ "+AeloPayNote::grouped(gStatusBar->getBalance()));
    // The wells behind these lines are exactly as long as the lines.
    mPlaceRoom=llceil(llmax(wide(mPlace,14.5f,true),wide(mParcel,11.8f,false)));
    mMoneyRoom=llceil(wide(mMoney,12.5f,true));
    mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
    const auto* id=LLAvatarIconIDCache::getInstance()->get(gAgentID);
    if(id && mPhoto!=*id)
    {
        mPhoto=*id;
        mPortrait=id->notNull()?LLViewerTextureManager::getFetchedTexture(*id,FTT_DEFAULT,true,LLGLTexture::BOOST_UI):nullptr;
    }
    if(mPortrait)mPortrait->addTextureStats(8192.f);
    if(!mQuiet && !mFold && !instrument(mPage) && mPage!=Tools && mPage!=Shots)
    {
        // Never retarget a held row when a new conversation or outfit arrives.
        // Clearing private data takes priority over preserving an active click.
        if(!mPrivate)
        {
            for(S32 i=Row;i<Earlier;++i)if(mButton[i]->hasMouseCapture())return;
        }
        rebuild();
    }
}

void Hud::rebuild()
{
    mItems.clear();
    const bool hidden=AurexaRLV::blocked("shownames");
    const bool canRead=gInventory.isInventoryUsable() && !AurexaRLV::blocked("showinv");
    if(mPage==Inventory)
    {
        mItems.emplace_back("Saved outfits","Favorites first","looks",Glyph::Outfit);
        mItems.emplace_back("Camera shots","Saved framing","shots",Glyph::Image);
        mItems.emplace_back("Photo Vault","Local photos","vault",Glyph::Photo);
        mItems.emplace_back("Landmarks","Favorites and places","places",Glyph::Pin);
        mItems.emplace_back("Friends","Online now","friends",Glyph::People);
    }
    else if(mPage==Outfits && canRead)
    {
        const auto root=gInventory.findCategoryUUIDForType(LLFolderType::FT_MY_OUTFITS);
        LLInventoryModel::cat_array_t* folders=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        if(root.notNull())
        {
            if(!gInventory.isCategoryComplete(root))gInventory.fetchDescendentsOf(root);
            gInventory.getDirectDescendentsOf(root,folders,items);
        }
        const auto current=LLAppearanceMgr::instance().getBaseOutfitUUID();
        std::set<LLUUID> favorites;
        if(gSavedPerAccountSettings.controlExists("AeloFavoriteOutfits"))
        {
            const auto ids=gSavedPerAccountSettings.getLLSD("AeloFavoriteOutfits");
            if(ids.isArray())for(auto i=ids.beginArray();i!=ids.endArray();++i)favorites.insert(i->asUUID());
        }
        if(folders)for(const auto& f:*folders)
            if(f && f->getPreferredType()==LLFolderType::FT_OUTFIT)
            {
                const bool fav=favorites.count(f->getUUID())!=0;
                mItems.emplace_back(f->getName(),f->getUUID()==current?"Wearing":fav?"Favorite":"Saved look",
                    "wear",fav?Glyph::Star:Glyph::Outfit,f->getUUID(),f->getThumbnailUUID());
            }
    }
    else if(mPage==Places && canRead && !AurexaRLV::blocked("showloc"))
    {
        std::set<LLUUID> seen;
        for(const auto type:{LLFolderType::FT_FAVORITE,LLFolderType::FT_LANDMARK})
        {
            std::vector<LLUUID> dirs{gInventory.findCategoryUUIDForType(type)};
            for(size_t k=0;k<dirs.size() && mItems.size()<120;++k)
            {
                if(dirs[k].isNull())continue;
                LLInventoryModel::cat_array_t* folders=nullptr;
                LLInventoryModel::item_array_t* items=nullptr;
                gInventory.getDirectDescendentsOf(dirs[k],folders,items);
                if(folders)for(const auto& sub:*folders)if(sub && dirs.size()<128)dirs.push_back(sub->getUUID());
                if(items)for(const auto& i:*items)
                {
                    if(!i || i->getType()!=LLAssetType::AT_LANDMARK || i->getAssetUUID().isNull()
                       || !seen.insert(i->getAssetUUID()).second)continue;
                    mItems.emplace_back(i->getName(),type==LLFolderType::FT_FAVORITE?"Favorite":"Landmark","visit",Glyph::Pin,i->getUUID());
                    mItems.back().asset=i->getAssetUUID();
                    if(mItems.size()>=120)break;
                }
            }
        }
    }
    else if(mPage==People && !hidden)
    {
        LLAvatarTracker::buddy_map_t buddies;
        LLAvatarTracker::instance().copyBuddyList(buddies);
        for(const auto& entry:buddies)
        {
            if(!entry.second || !entry.second->isOnline() || entry.first==gAgentID || LLAvatarActions::isBlocked(entry.first))continue;
            LLAvatarName a;
            mItems.emplace_back(LLAvatarNameCache::get(entry.first,&a)?a.getDisplayName():"Online friend","Online","im",Glyph::Profile,entry.first);
        }
    }
    else if(mPage==Chat && !mLocal && !hidden && LLIMModel::instanceExists())
    {
        auto& model=LLIMModel::instance();
        if(auto* container=LLFloaterIMContainer::findInstance())
        {
            for(const auto& [id,item]:container->aeloConversations())
            {
                if(!item || id.isNull() || !model.findIMSession(id))continue;
                const S32 n=model.getNumUnread(id);
                mItems.emplace_back(item->getDisplayName(),n>0?llformat("%d unread",n):"Conversation","thread",Glyph::Chat,id);
            }
            std::stable_sort(mItems.begin(),mItems.end(),[&](const Item& a,const Item& b)
                {return model.getNumUnread(a.id)>model.getNumUnread(b.id);});
        }
    }
    else if(mPage==Alerts)
    {
        mItems.emplace_back("Notifications","Open notification center","notifications",Glyph::Bell);
        mItems.emplace_back("Messages",llformat("%d unread",mUnread),"messages",Glyph::Chat);
        mItems.emplace_back("Sound","Adjust MONO feedback","sound",Glyph::Speaker);
    }
    else if(mPage==Profile)
    {
        LLAvatarName name;
        const std::string title=!hidden && LLAvatarNameCache::get(gAgentID,&name)?name.getDisplayName():"My profile";
        mItems.emplace_back(title,mMoney,"profile",Glyph::Profile,gAgentID,hidden?LLUUID::null:mPhoto);
        if(!AurexaRLV::blocked("showloc"))mItems.emplace_back(mPlace,mParcel,"places",Glyph::Pin);
        mItems.emplace_back("Saved outfits","Favorites first","looks",Glyph::Outfit);
        mItems.emplace_back("Themes","Change appearance","themes",Glyph::Palette);
        mItems.emplace_back("Preferences","Viewer settings","settings",Glyph::Sliders);
        mItems.emplace_back("Photo Studio","Capture this view","snapshot",Glyph::Photo);
        mItems.emplace_back("Photo Vault","Local photos","vault",Glyph::Image);
    }
    if(mPage==Outfits || mPage==People)
        std::sort(mItems.begin(),mItems.end(),[](const Item& a,const Item& b){
            if((a.icon==Glyph::Star)!=(b.icon==Glyph::Star))return a.icon==Glyph::Star;
            const S32 order=LLStringUtil::compareInsensitive(a.name,b.name);
            return order ? order<0 : a.id<b.id;
        });
    // Scrolling a large wardrobe must not keep every fetched texture alive.
    mCovers.resize(mItems.size());
    for(S32 i=0;i<S32(mCovers.size());++i)
        if(i<mPageStart || i>=mPageStart+mAxis || mItems[i].image.isNull())mCovers[i]=nullptr;
}

void Hud::choose(S32 index)
{
    if(mPage==Tools){if(index>=0 && index<Tools)change(PageId(index));return;}
    if(mPage==Shots)
    {
        if(!Glide::load(index))problem();else {mNeedSample=true;mConfirm=-1;}
        return;
    }
    if(index<0 || index>=S32(mItems.size()))return;
    const auto item=mItems[index];
    if(item.command=="im" || item.command=="thread")
    {
        if(AurexaRLV::blocked("shownames"))return;
        if(item.command=="im")
        {
            if(!AeloSidekickCollection::message({item.id,item.name}))hint("Conversation unavailable");
            return;
        }
        if(!LLIMModel::instanceExists() || !LLIMModel::instance().findIMSession(item.id))return hint("Conversation unavailable");
        if(auto* chat=LLFloaterIMSession::show(item.id))chat->setFocus(true);
        else LLFloaterReg::showInstance("im_container");
        return;
    }
    if(item.command=="wear" || item.command=="visit")
    {
        if(!gInventory.isInventoryUsable() || AurexaRLV::blocked("showinv"))return;
        if(item.command=="wear")
        {
            if(LLAppearanceMgr::instance().getBaseOutfitUUID()==item.id)return hint("Already wearing this outfit");
            // Use the wardrobe confirmation and recheck locks on acceptance.
            if(!AeloSidekickCollection::wear({item.id,item.name}))return hint("Outfit unavailable");
        }
        else
        {
            if(AurexaRLV::blocked("showloc") || AurexaRLV::blocked("tplm") ||
                (gAgent.isSitting() && AurexaRLV::blocked("unsit")))return hint("Teleport restricted");
            if(gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
                LLViewerParcelMgr::getInstance()->getTeleportInProgress())return hint("Teleport in progress");
            const auto* landmark=gInventory.getItem(item.id);
            if(!landmark || landmark->getType()!=LLAssetType::AT_LANDMARK || landmark->getAssetUUID().isNull() ||
               landmark->getName()!=item.name || gInventory.isObjectDescendentOf(item.id,
                   gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH)))return hint("Landmark unavailable");
            const LLUUID asset=landmark->getAssetUUID();
            if(!confirm(Places,"Press again to visit "+item.name,asset))return;
            gAgent.teleportViaLandmark(asset);
        }
        mUntil=0.;return;
    }
    launch(item.command);
}

void Hud::launch(const std::string& command)
{
    if(command=="friends")change(People);
    else if(command=="looks")change(Outfits);
    else if(command=="places")change(Places);
    else if(command=="shots")change(Shots);
    else if(command=="sound")change(Sound);
    else if(command=="messages"){mLocal=false;change(Chat);}
    else if(command=="themes")LLFloaterReg::showInstance("aurexa_theme");
    else if(command=="settings")LLFloaterReg::showInstance("aelo_settings");
    else if(command=="profile")LLAvatarActions::showProfile(gAgentID);
    else if(command=="notifications")LLFloaterReg::showInstance("notification_well_window");
    else if(command=="people")LLFloaterReg::showInstance("aelo_people");
    else if(command=="nearby")LLFloaterReg::showInstance("aurexa_nearby");
    else if((command=="vault" || command=="inventory" || command=="appearance") && AurexaRLV::blocked("showinv"))hint("Inventory unavailable");
    else if(command=="vault")LLFloaterReg::showInstance("aelo_inventory_flow",LLSD().with("photo_vault",true));
    else if(command=="map" && AurexaRLV::blocked("showloc"))hint("Location hidden");
    else if(!mRun(command,false))hint("This tool is unavailable here");
}

void Hud::sendNearby()
{
    if(!mSay->getVisible() || !mLocal || mPage!=Chat || mQuiet || mFold || mSession!=gAgent.getSessionID())return;
    std::string text=mSay->getText();LLStringUtil::trim(text);
    if(text.empty()){mSay->setFocus(true);return;}
    mSay->clear();mOffset=0;
    AeloNearbyRibbon::say(text);
    sound(AeloMono::Send);
}

void Hud::favorite(S32 index)
{
    if(index<0 || index>=S32(mItems.size()) || mSession!=gAgent.getSessionID() ||
       AurexaRLV::blocked("showinv") || !gSavedPerAccountSettings.controlExists("AeloFavoriteOutfits"))return;
    const LLUUID id=mItems[index].id;
    auto* folder=gInventory.getCategory(id);
    if(!folder || folder->getPreferredType()!=LLFolderType::FT_OUTFIT)return;
    const LLSD old=gSavedPerAccountSettings.getLLSD("AeloFavoriteOutfits");
    LLSD list=LLSD::emptyArray();
    bool present=false;
    if(old.isArray())for(auto i=old.beginArray();i!=old.endArray();++i)
    {
        if(i->asString()==id.asString())present=true;
        else list.append(*i);
    }
    if(!present)list.append(id.asString());
    gSavedPerAccountSettings.setLLSD("AeloFavoriteOutfits",list);
    mLook=id;rebuild();
    for(S32 i=0;i<S32(mItems.size());++i)if(mItems[i].id==id){mPageStart=i-i%llmax(1,mAxis);break;}
}

void Hud::browserLayout()
{
    mMax=0;mRowBox=LLRect();mRowStep=0;mRowSide=1;
    const S32 x=mInner.mLeft,r=mInner.mRight,w=r-x,b=mInner.mBottom;
    S32 t=mInner.mTop;
    const S32 foot=llclamp(mInner.getHeight()/9,32,44);
    if(mPage==Chat)
    {
        put(Mode,LLRect(x,t,x+w/2,t-31),"Nearby");
        put(Mode+1,LLRect(x+w/2,t,r,t-31),"Messages");
        t-=40;
        if(mLocal)
        {
            put(Action,LLRect(r-40,b+foot,r,b),"Send to nearby chat");
            // What was said and does not fit is a turn of the wheel away.
            mMax=llmax(0,mTalk-(t+2-(b+foot+8)));
            mOffset=llclamp(mOffset,0,mMax);
            return;
        }
    }
    const S32 h=t-b;
    if(mPage==Tools)
    {
        const S32 split=x+w/2;
        put(Action,LLRect(x,b+foot,split-3,b),"Themes");
        put(Full,LLRect(split+3,b+foot,r,b),"More tools");
        // Tiles keep their shape on a tall display.
        const S32 room=llmin(h-foot-7,4*(w*2/5));
        for(S32 i=0;i<Tools;++i)
        {
            const S32 col=i%3,row=i/3;
            put(Row+i,LLRect(x+col*(w+6)/3,t-row*room/4,x+(col+1)*(w+6)/3-6,t-(row+1)*room/4+6),titles[i]);
        }
        return;
    }
    const char* command=mPage==Shots?(Glide::playing()?"Pause Glide":"Glide through shots"):
        mPage==Outfits?"All outfits":mPage==Inventory?"Open inventory":mPage==Places?"World map":
        mPage==People?"Friends and groups":mPage==Chat?"Open conversations":mPage==Profile?"Open profile":"All notifications";
    const bool shots=mPage==Shots;
    const bool looks=mPage==Outfits && !mItems.empty() && h>=196;
    // The compact header uses two lines. Leave four usable shot rows even
    // on short windows by moving both speed controls onto the footer.
    const bool inlineSpeed=shots && h<200;
    put(Action,LLRect(x,b+foot,r-(inlineSpeed?82:0),b),command);
    const S32 n=shots?Glide::count():S32(mItems.size());
    const S32 room=h-foot-10;
    // A taller display shows more rows and cards instead of longer ones.
    const S32 lines=llclamp(ll_round(F32(room)/(w/2+48)),2,6),deep=llmin(room/lines,w/2+84);
    const bool paging=!shots && n>(looks?2*lines:llclamp(room/54,1,12));
    const S32 rows=room-(paging || (shots && !inlineSpeed)?45:0);
    mAxis=shots?4:looks?2*lines:llclamp(rows/54,1,12);
    mPageStart=paging?llclamp(mPageStart,0,llmax(0,n-(looks?1:mAxis))):0;
    if(mPage==Outfits)
    {
        if(mLook.notNull())
        {
            const auto last=mItems.begin()+llmin(mPageStart+mAxis,n);
            const auto found=std::find_if(mItems.begin()+mPageStart,last,[&](const Item& item){return item.id==mLook;});
            if(found==last)mLook.setNull();
            else put(Action,mBox[Action],found->detail=="Wearing"?"Currently wearing":"Wear "+found->name);
        }
        if(looks && paging)put(Action,LLRect(x,b+foot,r-80,b),mTips[Action]);
    }
    // With room for it, every shot shows its whole picture.
    const S32 dy=shots && rows>=4*132?llmin(rows/4,174):llclamp(rows/mAxis,28,63);
    for(S32 i=0;i<mAxis && mPageStart+i<n;++i)
    {
        const S32 y=t-i*dy;
        LLRect item(x,y,r-(shots?64:0),y-dy+6);
        if(looks)
        {
            const S32 col=i%2,row=i/2;
            item=LLRect(x+col*(w+8)/2,t-row*deep,x+(col+1)*(w+8)/2-8,t-(row+1)*deep+7);
            put(Earlier+i,LLRect(item.mLeft,item.mTop,item.mLeft+30,item.mTop-28),"Toggle favorite");
        }
        if(!i){mRowBox=item;mRowStep=looks?deep:dy;mRowSide=looks?2:1;}
        if(shots)
        {
            put(Row+i,item,"Recall framing · Right-click to replace");
            if(i>0)put(Earlier+i,centered(r-47,item.getCenterY(),29,item.getHeight()),"Move shot earlier");
            put(DeleteShot+i,centered(r-14,item.getCenterY(),28,item.getHeight()),"Remove shot");
        }
        else
        {
            const S32 index=mPageStart+i;
            const auto& entry=mItems[index];
            put(Row+i,item,entry.name);
            auto& cover=mCovers[index];
            if(entry.image.isNull())cover=nullptr;
            else if(!cover || cover->getID()!=entry.image)
                cover=LLViewerTextureManager::getFetchedTexture(entry.image,FTT_DEFAULT,true,LLGLTexture::BOOST_UI);
            if(cover)cover->addTextureStats(looks?16384.f:4096.f);
        }
    }
    if(paging || shots)
    {
        const S32 y=inlineSpeed || looks?b+foot/2:b+foot+27;
        const S32 buttonHeight=inlineSpeed || looks?llmin(34,foot):34;
        if(shots || mPageStart>0)put(Prev,centered(r-58,y,34,buttonHeight),shots?"Shorter Glide":"Previous");
        if(shots || mPageStart+mAxis<n)put(Next,centered(r-17,y,34,buttonHeight),shots?"Longer Glide":"Next");
    }
}
