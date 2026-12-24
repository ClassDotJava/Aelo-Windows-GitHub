// SPDX-License-Identifier: LGPL-2.1-only
// Moonfold. A folding fan and a fox compass built from individual paper cuts.
// Trips, route sharing and teleports always require explicit confirmation.
namespace Papercraft
{
using AeloAppearance::rgb;
using AurexaAudio::playSignature;
using Icon=AeloIcons::Icon;
using WildCard::label;
using WildCard::plate;

constexpr const char* storeKey="AeloPapercraftPassport";
constexpr S32 stops=3,lines=6,bookmarks=5;
const auto ink=rgb(0x172744),rust=rgb(0xa13324),cream=rgb(0xfff1d5),teal=rgb(0x214162),bronze=rgb(0x774327),gold=rgb(0xefbc66);
enum KeyId : S32
{
    Account,Region,Sky,Talk,Search,Alerts,Mail,Passport,Inventory,Outfits,People,Photo,Chat,
    Themes,Places,Mixer,Settings,Options,Map,Pocket,Flip,
    Quick,Close,Prev,Next,Primary,Secondary,Tertiary,Shuffle,Guide,Row,Unpin=Row+lines,Count=Unpin+stops
};
enum class Page {World,Trail,Draft,Choose,Stamps,Inbox,Letter,Tools,Fold};
constexpr const char* names[]={
    "My profile","Find a destination","Sky & lighting","Hold to talk · right-click for voice settings",
    "Search everything","Notifications",
    "Airmail · conversations","Passport stamps","Inventory","Outfits","People","Photo Studio","Open conversations",
    "Themes & appearance","Places","Volume mixer","Viewer settings","Papercraft settings",
    "Paper Trails · plan a trip or start the fox compass","Fold or unfold the fan",
    "Turn the fan · click or drag up to choose a tool · right-click for Themes",
    "Quick Fold · tap or pull the crane for walking directions · tap again to stop",
    "Close journal","Previous page","Next page","Primary","Secondary","More",
    "Preview a trip from your saved landmarks","Show or stop walking directions to the next stop"
};
static_assert(sizeof(names)/sizeof(names[0])==Row);

struct Leaf { Icon icon; const char* caption; };
constexpr Leaf leaves[]={
    {Icon::Folder,"Inventory"},{Icon::Outfit,"Outfits"},{Icon::People,"People"},{Icon::Photo,"Photo"},{Icon::Chat,"Chat"},
    {Icon::Palette,"Themes"},{Icon::Pin,"Places"},{Icon::Speaker,"Volume"},{Icon::Sliders,"Settings"},{Icon::Star,"Paper FX"}
};
static_assert(Themes-Inventory==5 && Options-Themes==4 && sizeof(leaves)/sizeof(leaves[0])==10);

struct Piece {S32 x,y,w,h;};
constexpr Piece stage{0,0,800,600},scroll{0,608,800,180},hanko{808,216,600,180},mountain{808,408,600,180},
    maskArt{0,808,285,216},eyes{0,1040,285,216},tail{300,808,286,235},body{600,808,185,180},
    ribs{1416,0,300,1000},tab{808,0,600,192},litTab{808,900,600,192},hinge{1188,600,224,128},
    journal{0,1280,1300,744},ticket{1320,1540,460,120},compass{1320,1670,150,150},
    petal{1500,1670,125,125},spark{1640,1670,100,100};
constexpr Piece lamps[]={{808,600,180,280},{998,600,180,280}};
constexpr Piece stamps[]={{1320,1280,210,210},{1550,1280,210,210},{1780,1280,210,210}};
constexpr Piece craneBody{1730,0,304,196},farWing{1730,428,260,168},nearWing{1730,216,260,200},
    quickTag{295,1060,500,196},bookmark{1320,1848,700,186},ribbon{808,1104,600,160};

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    struct Stop { LLUUID id,asset; };
    struct Item { LLUUID id; std::string name; };
    struct Links
    {
        std::array<std::string,stops> urls{};
        std::array<bool,stops> requested{};
    };
    SignatureAtlas mAtlas{"aurexa/signature/papercraft-moon.png"};
    Launch mRun;
    std::array<LLButton*,Count> mButtons{};
    std::array<LLRect,Count> mBoxes{};
    std::array<F32,Count> mHeat{};
    LLLineEditor* mEditor=nullptr;
    Page mPage=Page::World;
    LLRect mBook,mTheatre,mFan,mTicket;
    S32 mWidth=0,mHeight=0,mBottom=0,mHovered=-1,mUnread=0,mFirst=0,mDone=0;
    bool mVoice=false,mMotion=true,mAttach=false,mFolded=false;
    bool mReverse=false,mTurning=false,mStacked=false;
    S32 mLandscape=2;
    F32 mTurned=-10.f,mToolsHeat=0.f;
    SignatureRest::Part mSky,mFox,mHand;
    SignatureRest::Arrival mPlace;
    SignatureRest::Note mNote;
    S32 mPull=0,mGrabX=0,mGrabY=0;
    F64 mNow=0.,mStatusAt=0.,mCheckAt=0.,mConfirm=0.,mDeparted=0.,mUntil=0.,mFindUntil=0.;
    F32 mClock=0.f,mSpread=0.f,mOpened=0.f,mFlew=-10.f,mStamped=-10.f,mReceived=-10.f;
    std::string mTime,mName,mNotice,mQuery;
    LLUUID mOwner,mSession,mRecipient,mPending;
    std::vector<Stop> mRoute,mDraft;
    std::vector<Item> mItems;
    std::vector<S32> mMatches;
    std::shared_ptr<Links> mLinks;
    LLVector3d mTarget,mWaypoint;
    LLUUID mGuiding;
    F32 mBearing=0.f,mMeters=0.f,mLevel=0.f;
    bool mLocated=false;
    // The crane carries one temporary waypoint, never a passport entry.
    std::array<Stop,bookmarks> mFavorites{};
    Stop mShortcut{};
    S32 mChoices=0,mChoice=-1,mCursorX=0,mCursorY=0;
    LLRect mPreview,mQuickTab;
    bool mHolding=false;
    F32 mGaze=0.f,mFlight=-10.f,mOriginX=0.f,mOriginY=0.f;
    F32 mBirdX=0.f,mBirdY=0.f;
    boost::signals2::scoped_connection mSuccess,mFailure,mPurge;

    void sound(const char* cue,S32 index=0) const
    {
        if(gSavedSettings.getBOOL("AeloPapercraftSounds"))playSignature(cue,index);
    }
    void hint(const std::string& text){mNotice=text;mUntil=mNow+3.;}
    void stopVoice(){if(mVoice)mRun("speak",true);mVoice=false;}
    bool owner() const {return mOwner.notNull() && mOwner==gAgentID && gAgent.getRegion();}
    bool places() const
    {
        return owner() && !AurexaRLV::blocked("showloc") && !AurexaRLV::blocked("showinv") && gInventory.isInventoryUsable();
    }
    bool letters() const
    {
        return owner() && LLIMModel::instanceExists() && !AurexaRLV::blocked("shownames") &&
               !AurexaRLV::blocked("sendim") && !AurexaRLV::blocked("startim");
    }
    LLUUID participant(const LLUUID& id) const
    {
        if(!letters() || id.isNull())return LLUUID::null;
        auto* session=LLIMModel::instance().findIMSession(id);
        if(!session || !session->isP2P() || session->mOtherParticipantID.isNull() ||
           LLAvatarActions::isBlocked(session->mOtherParticipantID))return LLUUID::null;
        return session->mOtherParticipantID;
    }
    const LLViewerInventoryItem* landmark(const Stop& stop) const
    {
        if(!places() || stop.id.isNull())return nullptr;
        const auto* item=gInventory.getItem(stop.id);
        if(!item || item->getIsLinkType() || item->getType()!=LLAssetType::AT_LANDMARK ||
            item->getAssetUUID().isNull() || (stop.asset.notNull() && item->getAssetUUID()!=stop.asset))return nullptr;
        const auto trash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
        if(trash.notNull() && gInventory.isObjectDescendentOf(stop.id,trash))return nullptr;
        return item;
    }
    bool point(S32 i,LLVector3d& at) const
    {
        if(i<0 || i>=S32(mRoute.size()) || !landmark(mRoute[i]))return false;
        auto* mark=gLandmarkList.getAsset(mRoute[i].asset);
        return mark && mark->getGlobalPos(at) && at.length()>1.;
    }
    // Only the user's own inventory references and the length of the stamped
    // prefix survive logout. Region names, coordinates and letters do not.
    void save()
    {
        if(!owner())return;
        LLSD value;
        value["owner"]=mOwner;
        value["stamped"]=mDone;
        for(const auto& stop:mRoute)value["stops"].append(LLSD().with("item",stop.id).with("asset",stop.asset));
        gSavedPerAccountSettings.setLLSD(storeKey,value);
    }
    void load()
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
    bool picker() const {return mPage==Page::Choose || mPage==Page::Inbox;}
    void filterItems()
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
    void collect()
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
    void deal()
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
        mOpened=mClock;
    }
    void stopGuide()
    {
        mGuiding.setNull();mLocated=false;mShortcut={};mFlight=-10.f;
    }
    void toggleGuide()
    {
        if(!places() || mDone>=S32(mRoute.size()) || !landmark(mRoute[mDone]))
            return hint("Choose a landmark first");
        if(mGuiding==mRoute[mDone].id)
        {
            stopGuide();sound("off");return;
        }
        stopGuide();
        mGuiding=mRoute[mDone].id;mLocated=false;mFindUntil=mNow+25.;
        turn(Page::World);sound("flight");
        hint("Follow the fox compass · stamp within 12 m");
    }
    // Only guide the explicitly selected stop. Closing a trail, changing the
    // itinerary or revoking location access never advances to another target.
    void trackGuide()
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
        if(mMeters<=12.f && mPage==Page::World && mPending.isNull() && gFocusMgr.getAppHasFocus() &&
            gAgent.getTeleportState()==LLAgent::TELEPORT_NONE && !LLViewerParcelMgr::getInstance()->getTeleportInProgress())
        {
            // A quick guide never earns a passport stamp or edits the route.
            const F32 flight=mFlight;
            stopGuide();
            if(quick){mFlight=flight;sound("stamp");hint("You’ve reached your bookmark");}
            else stamp();
        }
    }
    S32 choiceAt(S32 x,S32 y) const
    {
        for(S32 i=0;i<mChoices;++i)
            if(mBoxes[Row+i].pointInRect(x,y))return i;
        return -1;
    }
    void quickFold()
    {
        if(mPage==Page::Fold)return open(Page::World);
        if(mShortcut.id.notNull())
        {
            stopGuide();sound("off");return hint("Walking guide stopped");
        }
        if(!places())return hint("Landmarks unavailable");
        if(mPending.notNull())return hint("Waiting for your arrival");
        // Resolve links only when opened. A saved favorite may itself be a
        // link to an item in Landmarks, so deduplicate by asset.
        std::set<LLUUID> seen;
        mChoices=0;
        for(const auto type:{LLFolderType::FT_FAVORITE,LLFolderType::FT_LANDMARK})
        {
            if(mChoices==bookmarks)break;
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
                mFavorites[mChoices++]={id,item->getAssetUUID()};
                if(mChoices==bookmarks)break;
            }
        }
        if(!mChoices)
        {
            open(Page::Trail);
            return hint("Save a landmark in Places to use Quick Fold");
        }
        stopVoice();mChoice=-1;
        sound("fold");turn(Page::Fold);
        mBirdX=F32(mQuickTab.getCenterX()-18);mBirdY=F32(mQuickTab.getCenterY()+(mStacked?29:39));
    }
    void followBookmark(S32 index)
    {
        if(mPage!=Page::Fold || index<0 || index>=mChoices)return;
        const auto target=mFavorites[index];
        if(!landmark(target) || mPending.notNull())
        {
            open(Page::World);return hint("Bookmark unavailable");
        }
        stopGuide();
        mShortcut=target;mGuiding=target.id;mFindUntil=mNow+25.;
        mOriginX=mBirdX;mOriginY=mBirdY;mFlight=mMotion?mClock:-10.f;
        turn(Page::World);sound("flight");
        hint("Follow the fox compass · tap Stop to end directions");
    }
    void stamp()
    {
        ++mDone;save();mStamped=mClock;sound("stamp");
        hint(mDone==S32(mRoute.size())?"Passport stamped · trail complete":"Passport stamped · open the fox for the next stop");
    }
    void travel()
    {
        if(!places() || mDone>=S32(mRoute.size()) || !landmark(mRoute[mDone]))return hint("Choose an available landmark first");
        if(AurexaRLV::blocked("tplm") || (gAgent.isSitting() && AurexaRLV::blocked("unsit")))return hint("Teleport restricted");
        if(mPending.notNull() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
           LLViewerParcelMgr::getInstance()->getTeleportInProgress())return hint("Teleport in progress");
        if(!point(mDone,mTarget))return hint("Locating this landmark. Try again in a moment.");
        if(mNow>=mConfirm){mConfirm=mNow+6.;sound("select",2);return;}
        mPending=mRoute[mDone].id;mDeparted=mNow;
        const auto asset=mRoute[mDone].asset;
        turn(Page::World);sound("travel");
        gAgent.teleportViaLandmark(asset);
    }
    void arrive(const LLVector3d& at)
    {
        const auto id=mPending;mPending.setNull();
        if(id.isNull() || !places() || mDone>=S32(mRoute.size()) || id!=mRoute[mDone].id ||
            !landmark(mRoute[mDone]) || LLFrameTimer::getElapsedSeconds()-mDeparted>180.)return;
        // A region may redirect arrivals. Do not stamp an unrelated trip.
        if((at-mTarget).length()>64.)return hint("Landed too far from the stop to stamp it");
        stopGuide();stamp();
    }
    void resolveLinks()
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
    void post()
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
        turn(Page::World);mFlew=mClock;sound("flight");
        hint("Airmail handed to Messages");
    }
    void turn(Page next)
    {
        if(next!=Page::Fold)
        {
            if(mPage==Page::Fold && gFocusMgr.childHasKeyboardFocus(this))gFocusMgr.setKeyboardFocus(nullptr);
            mFavorites.fill(Stop{});mChoices=0;mChoice=-1;
            if(mHolding)cancelPull();
        }
        const bool write=next==Page::Letter;
        const bool wasPicker=picker();
        if(!write)
        {
            if(mEditor->hasFocus())mEditor->setFocus(false);
            mEditor->setText(std::string());mSession.setNull();mRecipient.setNull();mLinks.reset();
        }
        else if(wasPicker)mEditor->setText(std::string());
        if(next!=Page::Inbox && !write)mAttach=false;
        mPage=next;mOpened=mClock;mFirst=0;mConfirm=0.;mNotice.clear();mCheckAt=0.;
        mDraft.clear();mMatches.clear();mQuery.clear();
        if(!write)collect();
        if(picker())filterItems();
        mEditor->setVisible(write || picker());
        if(write || picker())mEditor->setLabel(LLStringExplicit(write?"Write a note":next==Page::Choose?"Find a landmark":"Find a conversation"));
        setMouseOpaque(next!=Page::World);
        layout();
        if(write || picker())mEditor->setFocus(true);
    }
    void open(Page next)
    {
        if(next==Page::Choose || next==Page::Trail || next==Page::Draft || next==Page::Stamps)
        {
            if(!places())return hint("Landmarks unavailable");
            if(mPending.notNull())return hint("Waiting for your arrival");
        }
        if(next==Page::Letter && !letters())return hint("Airmail unavailable");
        sound(next==Page::World?"close":mPage==Page::World?"open":"fold");
        turn(next);
        if(next==Page::Draft)deal();
    }
    void launch(const std::string& name)
    {
        turn(Page::World);
        if(!mRun(name,false))return hint("Tool unavailable");
        sound("open");
    }
    void floater(const std::string& name)
    {
        if(name=="places" && !places())return hint("Landmarks unavailable");
        turn(Page::World);
        auto* opened=LLFloaterReg::showInstance(name);
        if(name=="im_container")
        {
            if(auto* chats=dynamic_cast<LLFloaterIMContainer*>(opened))chats->showAeloList(false);
        }
        sound("open");
    }
    void activate(S32 id)
    {
        if(!owner() || id<0 || id>=Count || mBoxes[id].isEmpty())return;
        if(id==Quick)return quickFold();
        if(mPage==Page::Fold)return followBookmark(id-Row);
        if(!overlayOpen())
        {
            switch(id)
            {
            case Account:
                if(!AurexaRLV::blocked("shownames")){LLAvatarActions::showProfile(gAgentID);sound("open");}
                return;
            case Region: if(!AurexaRLV::blocked("showloc"))launch("aelo_go_to");return;
            case Sky:return launch("aurexa_environment");
            case Talk: if(!LLVoiceClient::getInstance()->voiceEnabled())floater("chat_voice");return;
            case Search:return floater("aelo_search_everything");
            case Alerts:return floater("notification_well_window");
            case Themes:return floater("aurexa_theme");
            case Places:return floater("places");
            case Mixer:return floater("aelo_volume_mixer");
            case Settings:return floater("aelo_settings");
            case Options:return settings();
            case Mail:return open(Page::Inbox);
            case Passport:return open(Page::Stamps);
            case Inventory:if(!AurexaRLV::blocked("showinv"))floater("aelo_inventory_flow");return;
            case Outfits:if(!AurexaRLV::blocked("showinv"))floater("aelo_outfits");return;
            case People:if(!AurexaRLV::blocked("shownames"))floater("aelo_people");return;
            case Photo:return launch("snapshot");
            case Map:return open(Page::Trail);
            case Chat:return floater("im_container");
            case Flip:return flipFan();
            case Pocket:
                mFolded=!mFolded;
                mTurned=-10.f;
                if(!mMotion)mSpread=mFolded?0.f:1.f;
                sound(mFolded?"fold":"open");layout();return;
            default:return;
            }
        }
        if(id==Close)return open(mPage==Page::Draft?Page::Trail:Page::World);
        if(id==Prev || id==Next)
        {
            mFirst=llmax(0,mFirst+(id==Prev?-lines:lines));sound("fold");layout();return;
        }
        const S32 i=id-Row;
        if(i>=0 && i<lines)sound("select",i);
        if(mPage==Page::Tools)
        {
            if(id==Primary)return floater("aelo_settings");
            if(id==Secondary)return floater("aurexa_theme");
            if(id==Tertiary)return floater("aelo_search_everything");
            if(i==0 || i==1)
            {
                const char* keyName=i?"AeloPapercraftMotion":"AeloPapercraftSounds";
                const bool next=!gSavedSettings.getBOOL(keyName);
                if(!next)sound("off");
                gSavedSettings.setBOOL(keyName,next);
                if(next)sound("on");
            }
            if(i==2)floater("aelo_volume_mixer");
            if(i==3)floater("notification_well_window");
            if(i==4)floater("places");
            if(i==5)floater("im_container");
            return;
        }
        if(mPage==Page::Letter)
        {
            if(id==Primary)return post();
            if(id==Secondary)return open(Page::Inbox);
            if(id==Tertiary && places() && !mRoute.empty())
            {
                if(mLinks)mLinks.reset();else mLinks=std::make_shared<Links>();
                mAttach=bool(mLinks);
                sound("fold");resolveLinks();
            }
            return;
        }
        if(mPage==Page::Inbox || mPage==Page::Choose)
        {
            if(mPage==Page::Inbox)
            {
                if(id==Primary)return floater("im_container");
                if(id==Secondary){if(!AurexaRLV::blocked("shownames"))floater("aelo_people");return;}
            }
            else
            {
                if(id==Primary)return open(Page::Trail);
                if(id==Secondary)return floater("places");
            }
            if(id==Tertiary)return open(mPage);
            if(mQuery!=mEditor->getText()){filterItems();layout();return;}
            if(i<0 || i+mFirst>=S32(mMatches.size()))return;
            const auto selected=mItems[mMatches[i+mFirst]].id;
            if(mPage==Page::Inbox)
            {
                mRecipient=participant(selected);
                if(mRecipient.isNull())return hint("Conversation unavailable");
                mSession=selected;
                if(mAttach && places() && !mRoute.empty())mLinks=std::make_shared<Links>();
                return open(Page::Letter);
            }
            const auto* obj=landmark({selected,LLUUID::null});
            if(!obj || S32(mRoute.size())>=stops)return hint("Stop unavailable");
            mRoute.push_back({selected,obj->getAssetUUID()});save();return open(Page::Trail);
        }
        if(!places() || mPending.notNull())return;
        if(mPage==Page::Draft)
        {
            if(id==Secondary)return open(Page::Trail);
            if(id==Tertiary){sound("fold");return deal();}
            if(id!=Primary || S32(mDraft.size())<=mDone)return;
            for(S32 j=mDone;j<S32(mDraft.size());++j)
                if(!landmark(mDraft[j]))return hint("A stop changed. Shuffle the route again.");
            mRoute=mDraft;save();turn(Page::Trail);sound("stamp");
            return hint("Trip saved to your passport");
        }
        if(id==Guide && mPage==Page::Trail)return toggleGuide();
        if(id==Shuffle && mDone<stops)return open(Page::Draft);
        if(id==Tertiary){mAttach=true;return open(Page::Inbox);}
        if(mPage==Page::Stamps)
        {
            if(id==Primary)return open(Page::Trail);
            if(id==Secondary)
            {
                if(mConfirm<=mNow){mConfirm=mNow+6.;return;}
                mDone=0;mRoute.clear();save();open(Page::Trail);
            }
            return;
        }
        if(id==Secondary)return open(Page::Stamps);
        if(id==Primary)
        {
            if(mDone<S32(mRoute.size()))return travel();
            if(mDone<stops)return open(Page::Choose);
            return open(Page::Stamps);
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
        else open(Page::Choose);
    }

    S32 routeStep() const {return llclamp((mBook.getHeight()-164)/3,30,54);}
    S32 routeY(S32 index) const {return mBook.mTop-87-index*routeStep();}
    S32 firstLeaf() const {return mReverse?Themes:Inventory;}
    F32 leafTurn(S32 index) const
    {
        return mMotion?WildCard::smooth((mClock-mTurned-.025f*(4-index))/.23f):1.f;
    }
    S32 leafAt(S32 x,S32 y) const
    {
        if(mFolded || mSpread<.97f || overlayOpen())return -1;
        for(S32 id=firstLeaf();id<firstLeaf()+5;++id)
            if(mBoxes[id].pointInRect(x,y))return id;
        return -1;
    }
    void flipFan(bool audible=true)
    {
        const bool folded=mFolded;
        mFolded=false;
        mReverse=!mReverse;
        mTurned=mMotion && !folded?mClock:-10.f;
        if(!mMotion)mSpread=1.f;
        if(audible)sound("fold");
        layout();
    }
    void layout()
    {
        mBoxes.fill(LLRect());
        const S32 w=mWidth,h=mHeight;
        // A lantern is tied to each of the two pennants. The two seals sit
        // in the flowers on the location plaque and share its reading line.
        const S32 wing=llclamp(w*29/100,135,224),lamp=wing/5,aw=wing-lamp;
        // The pennants are drawn up over the edge while nobody needs them.
        const S32 top=h-5+rr((1.f-mSky)*92.f),base=top-llmax(38,aw*3/10);
        mBoxes[Account]=LLRect(8,top,8+aw,base);
        mBoxes[Talk]=LLRect(8+aw,top,8+wing,top-lamp*14/9);
        mBoxes[Alerts]=LLRect(w-8-wing,top,w-8-aw,top-lamp*14/9);
        mTicket=LLRect(w-8-aw,top,w-8,base);
        const S32 tw=w<466?160:llmin(252,w-2*wing-36);
        const S32 y=h-(w<466?51:4),edge=tw/5;
        const LLRect plaque(w/2-tw/2,y,w/2+(tw+1)/2,y-tw*3/10);
        mBoxes[Region]=LLRect(plaque.mLeft+edge,y,plaque.mRight-edge,plaque.mBottom);
        mBoxes[Search]=LLRect(plaque.mLeft,y,mBoxes[Region].mLeft,y-edge);
        mBoxes[Sky]=LLRect(mBoxes[Region].mRight,y,plaque.mRight,y-edge);
        // The little stage folds down to a corner and rises again.
        const S32 paperW=rr(llclamp(llmin(w/4,h*2/5),139,260)*SignatureRest::blend(.60f,1.f,mFox));
        const S32 sunk=rr((1.f-mFox)*170.f);
        mTheatre=centered(w-10-paperW/2,10+paperW*3/8,paperW,paperW*3/4);
        mBoxes[Map]=mTheatre;
        const S32 bandWidth=llmax(68,rr(.385f*paperW));
        const S32 bandHeight=llmax(24,rr(.124f*paperW));
        for(S32 i=0;i<2;++i)mBoxes[Mail+i]=centered(mTheatre.getCenterX()+(i?1:-1)*(bandWidth/2+1),
            mTheatre.mBottom+rr(.084f*paperW),bandWidth,bandHeight);
        mBoxes[Map].mBottom=mBoxes[Mail].mTop;
        const S32 craneW=llclamp(w/7,125,146);
        mStacked=w<466;
        mQuickTab=mStacked?centered(mTheatre.getCenterX(),mTheatre.mTop+24-sunk,120,46):
            centered(mTheatre.mLeft-(craneW+1)/2-1,llmax(60,mTheatre.getCenterY()+3)-sunk,craneW,craneW*2/5);
        mBoxes[Quick]=mQuickTab;
        // The folded crane above the label is part of the handle too.
        if(!overlayOpen())mBoxes[Quick].mTop=mQuickTab.getCenterY()+(mStacked?60:97);
        // The moving leaves grow from one hinge. Adjacent click rows meet at
        // the same crease so the lower leaf never steals a neighbour's hit.
        const S32 stride=llclamp((h-116)/6,29,46);
        const S32 fw=llclamp(llmin(w/2-10,rr(stride*3.68f)),124,166);
        const S32 cap=h-(mStacked?105:84);
        mFan=centered(fw/2,llmin(h/2+6,cap-5*stride/2),fw,5*stride);
        for(S32 i=0;i<5;++i)
        {
            const S32 offset=1+(2-std::abs(i-2))*fw/16;
            mBoxes[firstLeaf()+i]=LLRect(0,mFan.mTop-i*stride,fw+offset,mFan.mTop-(i+1)*stride);
        }
        const S32 dy=llmin(39,stride+2);
        const S32 fy=mFan.getCenterY()-rr((mFan.getHeight()/2+dy/2+3)*WildCard::smooth(mSpread));
        const S32 fold=llclamp(fw*2/5,54,66);
        mBoxes[Pocket]=centered(fold/2+3,fy,fold,dy);
        mBoxes[Flip]=centered(fold+3+llmax(42,(fw-fold)/2),fy,llmax(84,fw-fold),dy);
        mBottom=52;
        const S32 bookW=llmin(w-24,668),bookH=llmin(h-20,368);
        const S32 cx=w/2,cy=h/2;
        mBook=centered(cx,cy,bookW,bookH);
        if(mPage==Page::Fold)
        {
            // A rising arc with separated click rows. On narrow windows take
            // the longer left edge, leaving room for the actual name preview.
            constexpr S32 dx[]={90,225,323,381,399};
            constexpr S32 rise[]={389,337,269,193,111};
            const bool compact=w<820 || h<610;
            const S32 step=llclamp((h-147)/4,30,59);
            const S32 pageY=llmax(rr(.62f*F32(h)),mQuickTab.mTop+61);
            const S32 column=llmin(w/2,mQuickTab.mLeft-3);
            mPreview=compact?centered(3*w/4,pageY,llmin(w/2-18,253),105):
                centered(mTheatre.getCenterX()-22,mTheatre.getCenterY()+226,256,108);
            for(S32 i=0;i<mChoices;++i)
            {
                const S32 slot=(bookmarks-mChoices)/2+i;
                mBoxes[Row+i]=compact?
                    centered(column/2+rr(15.f*std::cos(F32(slot)*1.1f)),h/2+(2-slot)*step,
                             llmin(210,column-33),llmin(50,step-2)):
                    centered(mTheatre.getCenterX()-dx[slot],mTheatre.getCenterY()+rise[slot],210,50);
            }
        }
        else if(overlayOpen())
        {
            const S32 x=cx+bookW/4;
            mBoxes[Close]=centered(mBook.mRight-33,mBook.mTop-32,32,32);
            const S32 step=(bookW-32)/3;
            mBoxes[Primary]=centered(cx+step,mBook.mBottom+38,step-8,36);
            mBoxes[Secondary]=centered(cx-step,mBook.mBottom+38,step-8,36);
            const bool trail=mPage==Page::Trail || mPage==Page::Stamps;
            if(!((trail || mPage==Page::Letter) && mRoute.empty()))
                mBoxes[Tertiary]=centered(cx,mBook.mBottom+38,step-8,36);
            if(mPage==Page::Stamps && mRoute.empty())mBoxes[Secondary]=LLRect();
            if(picker() || mPage==Page::Letter)
            {
                const auto input=picker()?centered(x,mBook.mTop-69,bookW/2-44,30):centered(x,cy+42,bookW/2-48,38);
                if(mEditor->getRect()!=input)mEditor->setShape(input);
            }
            if(mPage==Page::Trail)
            {
                const S32 half=bookW/2-44;
                const bool guide=mDone<S32(mRoute.size());
                const S32 tabWidth=guide?half/2-3:llmin(182,half);
                if(mDone<stops)mBoxes[Shuffle]=centered(cx-bookW/4-(guide?half/4:0),mBook.mBottom+85,tabWidth,32);
                if(guide)mBoxes[Guide]=centered(cx-bookW/4+half/4,mBook.mBottom+85,tabWidth,32);
                for(S32 i=mDone;i<llmin(stops,S32(mRoute.size())+1);++i)
                {
                    const bool filled=i<S32(mRoute.size());
                    mBoxes[Row+i]=centered(x-(filled?20:0),routeY(i),bookW/2-(filled?84:44),routeStep()-6);
                    if(filled)mBoxes[Unpin+i]=centered(mBook.mRight-40,routeY(i),34,routeStep()-6);
                }
            }
            else if(picker() || mPage==Page::Tools)
            {
                const S32 length=mPage==Page::Tools?lines:S32(mMatches.size());
                const S32 start=mBook.mTop-(picker()?89:62);
                const S32 pitch=llmin(39,(start-mBook.mBottom-61)/lines);
                for(S32 i=0;i<lines && i+mFirst<length;++i)mBoxes[Row+i]=centered(x,start-pitch/2-i*pitch,bookW/2-44,pitch-3);
                if(mFirst>0)mBoxes[Prev]=centered(cx-bookW/4-70,mBook.mBottom+89,34,30);
                if(mFirst+lines<length)mBoxes[Next]=centered(cx-bookW/4+70,mBook.mBottom+89,34,30);
            }
        }
        for(S32 i=0;i<Count;++i)
        {
            const bool leaf=i>=Inventory && i<=Options;
            const bool visible=!mBoxes[i].isEmpty() && (((i>=Close)==overlayOpen()) || (mPage==Page::Fold && i==Quick)) &&
                (!leaf || (!mFolded && mSpread>=.97f && leafTurn(i-firstLeaf())>=.5f));
            if(visible && mButtons[i]->getRect()!=mBoxes[i])mButtons[i]->setShape(mBoxes[i]);
            if(visible!=mButtons[i]->getVisible())mButtons[i]->setVisible(visible);
        }
    }
    static S32 rr(F32 n){return S32(std::round(n));}
    void cut(const Piece& s,const LLRect& r,F32 a=1.f,F32 angle=0.f)
    {
        if(r.isEmpty() || a<=.003f)return;
        // Paper on paper: each cut piece throws its own small shadow.
        if(a>.35f && r.getWidth()>=34 && r.getHeight()>=12)
            mAtlas.shade(r,s.x,s.y,s.w,s.h,llclamp(r.getWidth()/46,2,5),.85f*a,angle);
        mAtlas.draw(r,s.x,s.y,s.w,s.h,a,angle);
    }
    void art(const Piece& s,F32 x,F32 y,F32 w,F32 angle=0.f,F32 alpha=1.f)
    {
        cut(s,centered(rr(x),rr(y),rr(w),rr(w*s.h/s.w)),alpha,angle);
    }
    void dot(F32 x,F32 y,F32 size,const LLColor4& color)
    {
        AurexaProfileDraw::ellipse(centered(rr(x),rr(y),rr(size),rr(size)),color);
    }
    void lantern(S32 id,Icon icon,bool lit)
    {
        const auto& b=mBoxes[id];
        const F32 heat=mHeat[id],turn=id==Talk?1.f:-1.f;
        const F32 lean=mMotion?.057f*std::sin(2.53f*mClock+turn)+turn*.095f*heat:0.f;
        const S32 x=b.getCenterX(),h=b.getHeight();
        const S32 lift=mMotion?rr(3.f*heat):0;
        const S32 cx=x+rr(.48f*h*std::sin(lean)),cy=b.getCenterY()-lift;
        const S32 tie=id==Talk?mBoxes[Account].mRight-6:mTicket.mLeft+6;
        gl_line_2d(tie,b.mTop-6,x,b.mTop-1,ink);
        gl_line_2d(tie,b.mTop-5,x,b.mTop,gold);
        gl_line_2d(x,b.mTop,x,b.mTop-lift-5,gold);
        dot(F32(x),F32(b.mTop),5.f,bronze);
        dot(F32(x),F32(b.mTop),3.f,gold);
        if(mMotion)
        {
            // A candle inside, never quite still.
            const F32 flame=.74f+.16f*std::sin(mClock*5.3f+turn)+.10f*std::sin(mClock*11.7f+2.f*turn);
            SignatureRest::glow(F32(cx),F32(cy),b.getWidth()*1.25f,h*.80f,(lit?rgb(0xff8a3c):rgb(0x7fb2ff))%(flame*(lit?.52f:.24f)+.2f*heat));
        }
        cut(lamps[lit?1:0],centered(cx,cy,b.getWidth(),h),1.f,lean);
        const S32 ix=cx-rr(lean*h*.08f),iy=cy+h/12;
        const S32 size=llclamp(b.getWidth()*45/100,14,20)-(mButtons[id]->hasMouseCapture()?1:0);
        if(heat>.01f)
            dot(F32(ix),F32(iy),F32(b.getWidth())*.55f,gold%(.20f*heat));
        AeloRPDraw::icon(icon,centered(ix,iy,size,size),cream);
        if(id==Talk && !lit)gl_line_2d(ix-size/2,iy+size/2,ix+size/2,iy-size/2,cream);
        if(heat>.15f)art(spark,F32(cx)+b.getWidth()*.35f,F32(cy)+h*.25f,12.f*heat,lean);
    }
    void drawTop()
    {
        const auto& card=mBoxes[Account];
        const S32 aw=card.getWidth(),x=card.mLeft+aw/4,y=card.getCenterY();
        cut(hanko,card);
        const bool hidden=AurexaRLV::blocked("shownames");
        label(hidden?"My profile":mName,x,y+7,aw*54/100,mHeat[Account]>.3f?gold:cream,aw<139?.87f:1.f,true,true);
        label(gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?
              AeloWallet::shown("L$ "+std::to_string(gStatusBar->getBalance())):"L$ ••••",x,y-7,aw*54/100,gold,.88f,true);
        lantern(Talk,Icon::Voice,voiceOn());
        if(!overlayOpen())lantern(Alerts,Icon::Bell,true);
        const auto& region=mBoxes[Region];
        const LLRect plaque(mBoxes[Search].mLeft,region.mTop,mBoxes[Sky].mRight,region.mBottom);
        const S32 cx=region.getCenterX(),rw=plaque.getWidth();
        garland(F32(mBoxes[Talk].mRight)+4.f,F32(mBoxes[Account].mTop)-10.f,F32(plaque.mLeft)+4.f,F32(plaque.mTop)-9.f,1);
        garland(F32(plaque.mRight)-4.f,F32(plaque.mTop)-9.f,F32(mBoxes[Alerts].mLeft)-4.f,F32(mTicket.mTop)-10.f,3);
        cut(mountain,plaque);
        if(mMotion)mAtlas.sheen(plaque,mountain.x,mountain.y,mountain.w,mountain.h,SignatureRest::pass(mClock,9.f),.34f);
        const auto location=gAgent.getRegion() && !AurexaRLV::blocked("showloc")?gAgent.getRegion()->getName():"Location hidden";
        label(location,cx,region.mTop-rr(rw*.076f),region.getWidth()-4,mHeat[Region]>.3f?gold:cream,rw<190?.94f:1.17f,false,true);
        if(rw>=186)label(mTime,cx,region.mTop-rr(rw*.155f),region.getWidth()-6,gold,.89f);
        for(const S32 id:{Search,Sky})
        {
            const auto& box=mBoxes[id];
            const S32 mid=box.getCenterX()+(id==Search?1:-1)*rw/40;
            const S32 iy=box.getCenterY()+rw/60;
            const S32 size=llclamp(rw/8,22,30)-(mButtons[id]->hasMouseCapture()?2:0);
            dot(F32(mid),F32(iy),F32(size),gold);
            dot(F32(mid),F32(iy),F32(size-2),mHeat[id]>.35f?rust:ink);
            AeloRPDraw::icon(id==Search?Icon::Search:Icon::Sky,centered(mid,iy,size-8,size-8),cream);
        }
    }
    void drawFan()
    {
        const F32 spread=WildCard::smooth(mSpread);
        const S32 w=mFan.getWidth(),stride=mFan.getHeight()/5;
        const S32 height=rr((mFan.getHeight()+22)*spread);
        if(height>2)cut(ribs,centered(rr(.12f*height),mFan.getCenterY(),rr(.3f*height),height),spread);
        for(S32 i=0;i<5;++i)
        {
            const S32 id=firstLeaf()+i;
            const auto& key=mBoxes[id];
            const F32 amount=WildCard::smooth((mSpread-.065f*i)/.74f);
            if(amount<.01f)continue;
            // Roll up from the hinge, one rib at a time. Change the ink
            // on the hidden side only as the leaf passes through edge-on.
            const F32 phase=leafTurn(i);
            const F32 edge=std::abs(std::cos(F_PI*phase));
            const bool back=phase<.5f?!mReverse:mReverse;
            const auto& leaf=leaves[(back?5:0)+i];
            const F32 hot=mHeat[id],lift=std::sin(amount*F_PI);
            const S32 push=mMotion?rr(13*hot+5*lift-58*(1.f-amount)):0;
            F32 part=0.f;
            for(S32 k=0;k<5;++k)if(k!=i)part+=(k<i?-1.f:1.f)*mHeat[firstLeaf()+k]*(std::abs(k-i)==1?1.f:.45f);
            const F32 air=mMotion?.010f*std::sin(mClock*1.5f+.8f*i):0.f;
            const S32 x=key.mRight-w/2+push-rr(1.6f*F32((i-2)*(i-2)));
            const S32 y=mFan.getCenterY()+rr((2-i)*stride*amount+part*F32(stride)*.11f);
            const F32 angle=(2-i)*(.042f+.22f*(1.f-amount))*(1.f-.55f*hot)+air-.11f*std::sin(F_PI*phase);
            const auto paper=centered(x,y,w,llmax(2,rr(1.17f*stride*edge)));
            if(hot>.01f)
            {
                LLRect lip=paper;lip.translate(2,-3);
                cut(litTab,lip,amount*hot,angle);
            }
            cut(back?quickTag:tab,paper,amount,angle);
            if(amount<.78f || edge<.58f || back!=mReverse)continue;
            const S32 size=llmin(20,rr(.13f*w));
            // The print turns with its leaf.
            const AurexaProfileDraw::Placed print_(F32(x),F32(y),angle*RAD_TO_DEG);
            const S32 left=-rr(w*.30f),base=2,iy=2;
            if(hot>.01f && mMotion)SignatureRest::glow(F32(left),F32(iy),26.f,24.f,gold%(.42f*hot));
            if(back)
            {
                dot(F32(left),F32(iy),F32(size+9),gold);
                dot(F32(left),F32(iy),F32(size+7),hot>.25f?rust:teal);
            }
            AeloRPDraw::icon(leaf.icon,centered(left,iy,size,size),hot>.25f?gold:cream);
            label(leaf.caption,rr(.066f*w),base,rr(.48f*w),
                  back?(hot>.25f?gold:cream):(hot>.25f?rust:ink),w<144?.9f:1.f,false,true);
            if(id==Chat && mUnread>0)
            {
                const F32 stamp=mMotion?WildCard::unit(1.f-3.f*(mClock-mReceived)):0.f;
                const S32 diameter=(mUnread>9?26:21)+rr(7.f*stamp);
                const S32 seal=w/2-w/8;
                dot(F32(seal),F32(base),F32(diameter+2),gold);
                dot(F32(seal),F32(base),F32(diameter),rust);
                label(mUnread>99?"99+":std::to_string(mUnread),seal,base,diameter-1,cream,.87f);
            }
            else if(hot>.15f)art(spark,F32(w)*.36f,F32(base),hot*15.f,mMotion?mClock*1.2f:0.f);
        }
        const auto& toggle=mBoxes[Pocket];
        cut(hinge,toggle);
        label(mFolded?"Open":mHand.out(mNow)?"Fold":"Tools",toggle.getCenterX()-6,toggle.getCenterY()+2,toggle.getWidth()-16,ink,.91f);
        if(mHeat[Pocket]>.15f)art(spark,F32(toggle.mRight-13),F32(toggle.getCenterY()+1),13.f*mHeat[Pocket]);
        const auto& flip=mBoxes[Flip];
        cut(quickTag,flip);
        const bool armed=mTurning && leafAt(mCursorX,mCursorY)>=0;
        label(armed?"Release":mReverse?"Back":"Themes +",flip.getCenterX()+1,flip.getCenterY()+1,flip.getWidth()-13,
              armed || mHeat[Flip]>.25f?gold:cream,flip.getWidth()<90?.83f:.92f,false,true);
    }
    // The hinge of the tail is low on the left. Move its centre around that
    // fixed point while rotating it, then draw the breast over the joint.
    void theatre(const LLRect& scene,bool world)
    {
        const F32 s=scene.getWidth()/800.f;
        const F32 x=F32(scene.mLeft),y=F32(scene.mTop);
        const F32 hot=world && mMotion?mHeat[Map]:0.f;
        const F32 t=mMotion?mClock:0.f;
        const F32 focus=world && mMotion?mGaze:0.f;
        const F32 attention=world && mMotion?(mPage==Page::Fold?1.f:mHeat[Quick]):0.f;
        const F32 catchBeat=world && mMotion?std::sin(F_PI*WildCard::unit((t-mFlight-.68f)*3.4f)):0.f;
        const F32 wag=.17f*std::sin(t*2.51327f)+.23f*hot+.18f*attention*std::sin(8.f*t);
        const F32 rise=5*std::sin(2.51327f*t)+15*hot+14*attention-26*catchBeat;
        const F32 tilt=.063f*std::sin(t*1.25664f)+.16f*hot+.09f*focus+.095f*attention;
        // Moonlight spills round the little theatre and breathes slowly.
        if(mMotion)SignatureRest::glow(x+400.f*s,y-210.f*s,470.f*s,400.f*s,rgb(0xffd58a)%(.36f+.08f*std::sin(t*1.3f)+.16f*hot));
        cut(stage,scene);
        if(mMotion)SignatureRest::glow(x+400.f*s,y-170.f*s,210.f*s,170.f*s,rgb(0xfff0c4)%(.26f+.07f*std::sin(t*1.3f)));
        if(world)sky(x,y,s,t);
        art(tail,x+(443+116*std::cos(wag)-74*std::sin(wag))*s,
            y-(371-116*std::sin(wag)-74*std::cos(wag))*s,286*s,wag);
        art(body,x+402*s,y-(368-rise*.49f)*s,185*s);
        const bool blink=mMotion && (std::fmod(t+.9f,2.5f)<.135f || catchBeat>.82f);
        art(blink?eyes:maskArt,x+(397-59*std::sin(tilt)-11*focus)*s,y-(234-rise)*s,285*s,tilt);
        if(attention>.01f)
            art(spark,x+521*s,y-(131-rise)*s,(24.f+13.f*std::sin(t*6.f))*s,tilt,attention);
        for(S32 i=0;i<7;++i)
        {
            const F32 u=std::fmod(.2f*t+i/7.f,1.f);
            const F32 opacity=std::sin(u*3.14159f);
            art(i%2?petal:spark,x+((i%2?138.f:655.f)+57*std::cos(6.28318f*u+i))*s,
                y-(340-194*u)*s,(22+24*opacity)*s,4*u,opacity);
        }
        art(scroll,x+400*s,y-471*s,800*s);
        if(mMotion)mAtlas.sheen(centered(rr(x+400*s),rr(y-471*s),rr(800*s),rr(180*s)),scroll.x,scroll.y,scroll.w,scroll.h,SignatureRest::pass(mClock,9.f,.45f),.22f);
        const bool guiding=world && mGuiding.notNull() && places();
        const S32 cx=scene.getCenterX(),ty=rr(y-463*s);
        const bool small=scene.getWidth()<182;
        const F32 scale=small?.78f:world?1.f:1.1f;
        if(guiding && mLocated)
        {
            const std::string distance=mMeters<1000.f?std::to_string(rr(mMeters))+" m":std::to_string(rr(mMeters*.001f))+" km";
            const std::string level=std::abs(mLevel)<10.f || small?"":mLevel>0?"  ↑":"  ↓";
            art(compass,x+221*s,y-460*s,132*s,mBearing);
            label(distance+level,cx+rr(51*s),ty,rr(316*s),ink,scale,false,true);
        }
        else
        {
            const auto caption=guiding?"Locating…":!world?"Moonfold":mHeat[Map]>.45f?"Open trail":"Paper Trails";
            label(caption,cx,ty,rr(452*s),ink,scale,false,true);
        }
        if(world)
        {
            const auto count=mUnread>0?" "+(mUnread>99?std::string("99+"):std::to_string(mUnread)):std::string();
            label("Mail"+(small?"":count),rr(x+247*s),rr(y-529*s),rr(224*s),cream,scale);
            label("Stamps",rr(x+553*s),rr(y-529*s),rr(224*s),cream,scale);
            for(S32 i=0;i<2;++i)if(mHeat[Mail+i]>.01f)
            {
                const auto& b=mBoxes[Mail+i];
                plate(centered(b.getCenterX(),b.mBottom+5,rr(132*s*mHeat[Mail+i]),2),1.f,gold);
            }
        }
        else
        {
            label("Paper",rr(x+250*s),rr(y-530*s),rr(195*s),cream,scale);
            label("Trails",rr(x+550*s),rr(y-530*s),rr(195*s),cream,scale);
        }
    }
    // Behind the fox: the hour of the day, birds over the moon, and fireflies
    // once the sun is down. All of it stays inside the painted arch.
    void sky(F32 x,F32 y,F32 s,F32 t)
    {
        if(!mMotion)return;
        // dusk, noon, night, evening, dawn
        constexpr U32 hours[]={0xff9a5c,0xfff2c4,0x8fb0ff,0xc59bff,0xffc2a0};
        const auto tone=rgb(hours[llclamp(mLandscape,0,4)]);
        SignatureRest::glow(x+400.f*s,y-175.f*s,250.f*s,190.f*s,tone%(.30f+.06f*std::sin(t*.8f)));
        for(S32 i=0;i<2;++i)
        {
            const F32 u=std::fmod(t/(13.f+4.f*i)+.45f*i,1.f),fade=std::sin(F_PI*u);
            if(fade>.05f)crane(x+(225.f+350.f*u)*s,y-(95.f+45.f*i-38.f*fade)*s,(58.f-12.f*i)*s*(.6f+.4f*fade),.12f-.24f*u,true);
        }
        const bool dark=mLandscape==2 || mLandscape==3;
        for(S32 i=0;i<(dark?10:5);++i)
        {
            const F32 a=t*(.35f+.2f*SignatureRest::chance(i))+6.f*SignatureRest::chance(i,1);
            const F32 px=x+(170.f+460.f*SignatureRest::chance(i,2)+34.f*std::sin(a))*s,py=y-(250.f+150.f*SignatureRest::chance(i,3)+26.f*std::cos(1.3f*a))*s;
            const F32 blink=std::pow(.5f+.5f*std::sin(t*1.9f+4.f*i),3.f);
            SignatureRest::glow(px,py,26.f*s,26.f*s,(dark?rgb(0xe8ff9c):rgb(0xffe3a0))%(.85f*blink));
        }
    }
    // Paper flags and candles on a string between the pennants and the plaque.
    void garland(F32 x0,F32 y0,F32 x1,F32 y1,S32 seed)
    {
        const F32 wide=x1-x0;
        if(wide<96.f)return;
        const S32 flags=llclamp(S32(wide/21.f),4,26);
        const F32 sag=llmin(30.f,wide*.085f),breeze=mMotion?mClock:0.f;
        const auto at=[&](F32 u)
        {
            const F32 swing=1.8f*std::sin(breeze*1.1f+seed)*std::sin(F_PI*u);
            return std::pair<F32,F32>(x0+wide*u+swing,y0+(y1-y0)*u-4.f*sag*u*(1.f-u));
        };
        const LLColor4 inks[]={rust,teal,gold,cream,rgb(0x3f7f78)};
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        for(S32 pass=0;pass<2;++pass)
        {
            gGL.begin(LLRender::TRIANGLES);
            for(S32 i=0;i<flags;++i)
            {
                if(i%5==2)continue;
                const auto a=at((i+.5f)/flags);
                const F32 turn=.20f*std::sin(breeze*2.2f-.6f*i+seed)+.05f,w=6.4f,h=13.f;
                const F32 dx=h*std::sin(turn),dy=h*std::cos(turn),ox=pass?0.f:1.6f,oy=pass?0.f:-2.6f;
                const auto& paint=inks[(i*3+seed)%5];
                // Folded down the middle: one half catches the light.
                for(S32 half=0;half<2;++half)
                {
                    const auto tone=pass?AurexaProfileDraw::mix(paint,half?ink:cream,half?.16f:.20f):LLColor4(.02f,.03f,.08f,.30f);
                    gGL.color4fv(tone.mV);
                    gGL.vertex2f(a.first+ox,a.second+oy);
                    gGL.vertex2f(a.first+ox+(half?w:-w),a.second+oy);
                    gGL.vertex2f(a.first+ox+dx,a.second+oy-dy);
                }
            }
            gGL.end();
        }
        gGL.begin(LLRender::LINE_STRIP);
        gGL.color4fv(bronze.mV);
        for(S32 i=0;i<=40;++i){const auto a=at(i/40.f);gGL.vertex2f(a.first,a.second);}
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        for(S32 i=2;i<flags;i+=5)
        {
            const auto a=at((i+.5f)/flags);
            const F32 flame=.72f+.18f*std::sin(breeze*5.7f+i*1.7f+seed);
            SignatureRest::glow(a.first,a.second-9.f,21.f,21.f,rgb(0xffa74f)%(.62f*flame));
            cut(lamps[i%2],centered(rr(a.first),rr(a.second)-10,14,21),1.f,.10f*std::sin(breeze*2.f+i));
        }
    }
    // A letter arrives: it is folded into a bird that flies to the mailbox.
    void post_()
    {
        const F32 u=(mClock-mReceived)/1.9f;
        if(!mMotion || mReceived<0.f || u<=0.f || u>=1.f || overlayOpen())return;
        const auto& box=mBoxes[Mail];
        const F32 k=WildCard::smooth(u),x0=-40.f,y0=mHeight*.62f,x1=F32(box.getCenterX()),y1=F32(box.mTop+16);
        const F32 x=x0+(x1-x0)*k,y=y0+(y1-y0)*k+mHeight*.17f*std::sin(F_PI*k);
        for(S32 i=1;i<9;++i)
        {
            const F32 b=llmax(0.f,k-.022f*i);
            art(i%2?petal:spark,x0+(x1-x0)*b,y0+(y1-y0)*b+mHeight*.17f*std::sin(F_PI*b)-8.f,9.f-.7f*i,b*9.f+i,1.f-i/9.f);
        }
        crane(x,y,74.f-26.f*k,.22f*std::cos(F_PI*k),true);
    }
    void drawGuide()
    {
        auto area=mTheatre;
        if(mMotion)area.translate(-mPull,rr(3*mHeat[Map])+mPull);
        theatre(area,true);
        if(!mMotion || overlayOpen())return;
        const bool incoming=mReceived>mFlew;
        const F32 t=(mClock-(incoming?mReceived:mFlew))/1.32f;
        if(t>=0.f && t<=1.f)
        {
            // A trail of cherry blossoms marks new or outgoing mail.
            const auto& b=mBoxes[Mail];
            for(S32 i=0;i<8;++i)
            {
                const F32 stageTime=llclamp(1.5f*t-i*.07f,0.f,1.f);
                const F32 u=incoming?1.f-stageTime:stageTime;
                art(petal,b.getCenterX()-160*u+27*std::sin(u*6.28f),b.getCenterY()+mHeight*.45f*u,
                    25.f-i*1.6f,u*5.f,std::sin(u*3.14159f));
            }
        }
        if(mClock-mStamped<2.f && mDone>0 && places())
        {
            const F32 dt=mClock-mStamped;
            art(stamps[mDone-1],F32(area.getCenterX()),F32(area.mTop+16),
                59+36*llmax(0.f,1.f-dt*4.f),-.18f,WildCard::unit(2.f-dt));
        }
    }
    // Both tips swing around a shared paper crease. The individual folds
    // foreshorten as the wings close, while the beak stays level.
    void crane(F32 x,F32 y,F32 width,F32 bank,bool flying)
    {
        const F32 phase=mMotion?mClock*F_TWO_PI*(flying?2.4f:.8f):0.f;
        const F32 k=width/304.f;
        const auto wing=[&](const Piece& src,F32 pivotX,F32 pivotY,F32 beat,F32 offset)
        {
            const F32 turn=bank+offset+.21f*beat;
            const F32 fold=.72f+.26f*beat;
            const F32 dx=(.5f*F32(src.w)-pivotX)*k,dy=(pivotY-.5f*F32(src.h))*k*fold;
            const S32 wx=rr(x+dx*std::cos(turn)-dy*std::sin(turn));
            const S32 wy=rr(y+dx*std::sin(turn)+dy*std::cos(turn));
            cut(src,centered(wx,wy,rr(k*F32(src.w)),rr(k*F32(src.h)*fold)),1.f,turn);
        };
        wing(farWing,32.f,140.f,std::sin(phase+.53f),.41f);
        art(craneBody,x-10.f*k*(std::cos(bank)+std::sin(bank)),
            y+10.f*k*(std::cos(bank)-std::sin(bank)),width,bank);
        wing(nearWing,33.f,174.f,std::sin(phase),-.17f);
    }
    void drawFold()
    {
        const auto& tag=mQuickTab;
        const bool choosing=mPage==Page::Fold;
        const bool guiding=mShortcut.id.notNull();
        const F32 t=mMotion?mClock:0.f;
        const F32 hot=mMotion?mHeat[Quick]:0.f;
        const S32 tx=tag.getCenterX(),ty=tag.getCenterY();
        const F32 homeX=F32(tx)-18.f,homeY=F32(ty)+(mStacked?29.f:39.f);
        const F32 elapsed=mMotion?mClock-mOpened:2.f;
        const S32 active=choosing && mChoice>=0 && mChoice<mChoices?mChoice:-1;
        const F32 idleY=homeY+4.f*std::sin(2.51327f*t)+7.f*hot;
        F32 birdX=homeX,birdY=idleY,bank=.075f*std::sin(t*2.51327f);
        F32 size=mStacked?45.f:llmin(78.f,F32(tag.getWidth())*.48f)+9.f*hot;
        std::string preview;
        if(choosing)
        {
            for(S32 i=0;i<mChoices;++i)
            {
                const auto& row=mBoxes[Row+i];
                const F32 u=WildCard::smooth((elapsed-.043f*F32(i))/.32f);
                if(u<=.001f)continue;
                const bool selected=active==i;
                const F32 heat=selected?1.f:0.f;
                const F32 lift=mMotion?mHeat[Row+i]*4.f:0.f;
                const S32 x=rr(homeX+(F32(row.getCenterX())-homeX)*u-49.f*std::sin(F_PI*u));
                const S32 y=rr(homeY+(F32(row.getCenterY())-homeY)*u+lift);
                const S32 w=rr(F32(row.getWidth())*(.24f+.76f*u));
                const S32 h=rr(F32(row.getHeight())*(.13f+.87f*u));
                const F32 a=(1.f-u)*(.69f-.13f*F32(i))+.013f*std::sin(2.51327f*t+F32(i));
                const auto* obj=landmark(mFavorites[i]);
                const std::string name=obj?obj->getName():"Unavailable";
                if(selected)preview=name;
                if(selected && u>.85f)
                    plate(centered(x,y-3,w-22,h-3),7.f,rust);
                cut(bookmark,centered(x,y,w,h),u,a);
                if(u<.74f)continue;
                const S32 inset=x-rr(.31f*F32(w));
                art(Piece{1730,610+128*i,304,118},F32(inset),F32(y),F32(w)*.29f,a,u);
                label(name,x+rr(.071f*F32(w)),y+1,rr(.44f*F32(w)),selected?rust:ink,
                    w<166?.8f:.93f,false,true);
                if(selected)art(spark,F32(inset+19),F32(y)+8.f,13.f+3.f*heat,bank);
            }
            const S32 x=mPreview.getCenterX(),y=mPreview.getCenterY(),w=mPreview.getWidth();
            const bool small=w<209;
            const auto backing=centered(x,y,w,small?84:100);
            plate(backing,10.f,ink%.95f);
            cut(ribbon,centered(x,y+23,w,42));
            label(active>=0?preview:"Quick Fold",x,y+23,w-48,cream,small?.86f:1.1f,false,true);
            label(active>=0?(mHolding?"Release to guide":"Click for directions"):small?"Pick a place":"Choose a saved place",
                  x,y-6,w-14,gold,small?.82f:.99f);
            label(small?"Esc to close":"Walking guide only  ·  Esc to close",x,y-26,w-14,cream,small?.8f:.9f);
            birdX=mBirdX;birdY=mBirdY;size=60.f;bank=.12f;
        }
        const F32 flight=mMotion?WildCard::unit((mClock-mFlight)/.89f):1.f;
        const bool returning=flight<1.f && !choosing;
        if(returning)
        {
            const F32 u=WildCard::smooth(flight);
            birdX=mOriginX+(F32(mTheatre.getCenterX()-24)-mOriginX)*u;
            birdY=mOriginY+(F32(mTheatre.getCenterY()+53)-mOriginY)*u+91.f*std::sin(F_PI*u);
            size=64.f+23.f*std::sin(F_PI*u);
            bank=.6f*(1.f-2.f*u);
        }
        if((choosing && (active>=0 || mHolding)) || returning)
        {
            for(S32 i=1;i<16;++i)
            {
                const F32 v=F32(i)/16.f;
                const F32 px=homeX+(birdX-homeX)*v-57.f*std::sin(F_PI*v);
                const F32 py=homeY+(birdY-homeY)*v;
                const F32 pulse=.55f+.45f*std::sin(t*F_TWO_PI-14.f*v);
                if(i%4)dot(px,py,2.f+pulse*2.f,gold);
                else art(petal,px,py,9.f+pulse*7.f,t+v*5.f);
            }
        }
        cut(quickTag,tag);
        label(choosing?"Cancel":guiding?"Stop guide":"Quick Fold",tx+5,ty+1,tag.getWidth()-49,cream,.98f,false,true);
        if(!guiding || returning)crane(birdX,birdY,size,bank,choosing || returning);
        else art(compass,homeX,idleY,46.f,mLocated?mBearing:bank);
    }
    void button(S32 id,const std::string& text)
    {
        const auto& r=mBoxes[id];
        if(r.isEmpty())return;
        const bool hot=mHeat[id]>.3f || mButtons[id]->hasFocus();
        const bool solid=hot || id==Primary || id==Guide;
        const bool chip=id>=Unpin || id==Close || id==Prev || id==Next;
        if(!chip && !solid)cut(ticket,r);
        else plate(r,3.f,hot?rust:solid?teal:rgb(0xeed5a4));
        label(text,r.getCenterX(),r.getCenterY(),r.getWidth()-8,solid?cream:ink);
    }
    void drawBook()
    {
        const S32 w=mBook.getWidth(),cx=mBook.getCenterX(),cy=mBook.getCenterY(),top=mBook.mTop;
        const S32 left=cx-w/4,right=cx+w/4,space=w/2-46;
        gl_rect_2d(getLocalRect(),rgb(0x1d1921)%.43f);
        plate(centered(cx,cy-7,w+6,mBook.getHeight()+4),4.f,ink%.39f);
        cut(journal,mBook);
        const bool tools=mPage==Page::Tools,choosing=mPage==Page::Choose,letter=mPage==Page::Letter;
        const bool trail=mPage==Page::Trail,passport=mPage==Page::Stamps,draft=mPage==Page::Draft;
        const std::string title=trail?"Paper Trails":draft?"Surprise trip":choosing?"Pick a landmark":passport?"Passport":
            tools?"Papercraft":letter?"Write a letter":"Airmail";
        label(title,left,top-37,space,ink,1.37f,false,true);
        button(Close,"×");
        const S32 illustration=llmin(space,llmax(92,(mBook.getHeight()-168)*4/3));
        const auto spread=centered(left,cy+23,illustration,illustration*3/4);
        if(trail || passport || draft)
        {
            const auto& trip=draft?mDraft:mRoute;
            const S32 n=S32(trip.size());
            theatre(spread,false);
            if(trail && mDone<stops)
            {
                button(Shuffle,w<520?"Shuffle":"Surprise me");
                if(mDone<n)button(Guide,mGuiding==mRoute[mDone].id?"Stop guide":"Guide me");
            }
            else label(draft?"From your saved landmarks":passport?"Collect a stamp at each stop":"Trail complete",
                       left,mBook.mBottom+85,space,bronze,.92f);
            const auto heading=draft?"Trip preview":passport?"My travel stamps":mConfirm>mNow?"Confirm teleport?":"My itinerary";
            label(heading,right-10,top-36,space-44,rust,1.1f,false,true);
            for(S32 i=0;i<stops;++i)
            {
                const auto* item=i<n?landmark(trip[i]):nullptr;
                const S32 y=routeY(i);
                if(passport || i<mDone)
                {
                    const S32 size=routeStep()-5+((mMotion && i==mDone-1)?rr(17*llclamp(1.f-(mClock-mStamped)*4,0.f,1.f)):0);
                    art(stamps[i],F32(cx+48),F32(y),F32(size),.1f*(i-1),i<mDone?1.f:.27f);
                    label(item?item->getName():i<n?"Unavailable":"Open stop",cx+78,y,space-60,i<mDone?teal:bronze,1.f,true);
                }
                else if(draft && i<n)
                {
                    // Individual tickets tumble from the spine and settle in
                    // order. Only their printed labels remain on the page.
                    const F32 t=mMotion?WildCard::smooth((mClock-mOpened-.09f*(i-mDone))*4.5f):1.f;
                    const S32 x=right-rr(24*(1.f-t));
                    cut(ticket,centered(x,y,space,routeStep()-6),t,.088f*(1.f-t));
                    dot(F32(x-space/2+20),F32(y),22.f,teal%t);
                    label(std::to_string(i+1),x-space/2+20,y,16,cream%t);
                    label(item?item->getName():"Unavailable",x-space/2+38,y,space-51,ink%t,1.f,true);
                }
                else if(trail && i<=n)
                {
                    if(i==n)button(Row+i,"+ Add stop");
                    else
                    {
                        const auto& r=mBoxes[Row+i];
                        const bool lit=mHeat[Row+i]>.3f || mButtons[Row+i]->hasFocus();
                        plate(r,3.f,lit?rust:i==mDone?teal:rgb(0xf4ddb5));
                        label(std::to_string(i+1)+". "+(item?item->getName():"Unavailable"),r.mLeft+9,y,r.getWidth()-18,
                              lit || i==mDone?cream:ink,1.f,true);
                        button(Unpin+i,"×");
                    }
                }
            }
            const auto help=draft?(mDone<S32(mRoute.size())?"Replaces unvisited stops only":"Keep to save. Fly when ready."):
                passport?std::to_string(mDone)+" of 3 stamps":mDone+1<n?"Click a later stop to visit it next":
                mDone<n?"Guide within 12 m or teleport":"Choose up to three landmarks";
            label(help,right,mBook.mBottom+85,space,bronze,.9f);
            if(draft)
            {
                button(Primary,"Keep trip");button(Secondary,"Cancel");button(Tertiary,"Shuffle again");
                return;
            }
            button(Primary,passport?"Paper Trails":mConfirm>mNow?"Confirm teleport":mDone<n?"Fly to stop "+std::to_string(mDone+1):
                  n==stops?"View stamps":"Choose landmark");
            button(Secondary,passport?(mConfirm>mNow?"Clear trail & stamps":"Reset trail"):"Passport");
            button(Tertiary,"Mail trail");
            return;
        }
        theatre(spread,false);
        if(letter)
        {
            std::string to;
            for(const auto& item:mItems)if(item.id==mSession)to=item.name;
            label("To "+to,right,top-73,space,ink,1.14f,false,true);
            label(mLinks?"Sharing landmark links":"No locations attached",right,cy-5,space,bronze);
            if(mLinks)
                for(S32 i=0;i<S32(mRoute.size());++i)
                {
                    const auto* obj=landmark(mRoute[i]);
                    label(obj?obj->getName()+(mLinks->urls[i].empty()?" · locating":""):"Unavailable",right,cy-33-22*i,space,teal,.94f);
                }
            button(Primary,"Send note");button(Secondary,"Back to mail");button(Tertiary,mLinks?"Detach trail":"Attach trail");
            return;
        }
        if(tools)
        {
            label("Preferences",right-8,top-36,space-44,bronze);
            const std::string rows[]={std::string("Paper sounds   ·   ")+(gSavedSettings.getBOOL("AeloPapercraftSounds")?"On":"Off"),
                std::string("Animation   ·   ")+(mMotion?"On":"Off"),"Volume mixer","Notifications","Landmarks","All conversations"};
            for(S32 i=0;i<lines;++i)button(Row+i,rows[i]);
            button(Primary,"Settings");button(Secondary,"Themes");button(Tertiary,"Search");
            return;
        }
        label(choosing?"Favorites & landmarks":mAttach?"Choose a recipient":"Direct conversations",right-10,top-33,space-46,bronze);
        if(mMatches.empty())label(!mItems.empty()?"No matches":choosing?"No more landmarks found":"Start a chat in People",right,cy,space,ink);
        for(S32 i=0;i<lines && i+mFirst<S32(mMatches.size());++i)button(Row+i,mItems[mMatches[i+mFirst]].name);
        if(S32(mMatches.size())>lines)
        {
            button(Prev,"‹");button(Next,"›");
            label(std::to_string(1+mFirst/lines)+" / "+std::to_string((S32(mMatches.size())+lines-1)/lines),left,mBook.mBottom+89,98,ink);
        }
        button(Primary,choosing?"Back to trail":"All chats");button(Secondary,choosing?"Places":"People");button(Tertiary,"Refresh");
    }

public:
    Hud(const LLPanel::Params& p,Launch launch):SignaturePanel(p),mRun(std::move(launch))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            const std::string name=i<Row?names[i]:i>=Unpin?"Remove stop "+std::to_string(i-Unpin+1):"Choice "+std::to_string(i-Row+1);
            mButtons[i]=headerHitControl(*this,name,[this,i]{activate(i);},false);
            if(i>=Close && i<Unpin && i!=Shuffle && i!=Guide)mButtons[i]->setToolTip(std::string());
            mButtons[i]->setVisible(false);
        }
        mButtons[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mVoice=mRun("speak",false);});
        mButtons[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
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
            if(overlayOpen())turn(Page::World);
        });
    }
    void cancelPull()
    {
        mHolding=false;mTurning=false;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
        mPull=0;
    }
    void onMouseCaptureLost() override
    {
        mHolding=false;mTurning=false;mPull=0;
        LLPanel::onMouseCaptureLost();
    }
    bool pauseForMode() override
    {
        cancelPull();stopVoice();turn(Page::World);
        mNow=0.;mHovered=-1;mHeat.fill(0.f);
        return true;
    }
    void sleep() override
    {
        cancelPull();stopVoice();stopGuide();mPending.setNull();turn(Page::World);
        mNow=0.;mHovered=-1;mHeat.fill(0.f);mFlew=mStamped=mReceived=-10.f;
    }
    void settings() override {open(overlayOpen() && mPage==Page::Tools?Page::World:Page::Tools);}
    bool overlayOpen() const override {return mPage!=Page::World;}
    S32 height() const override {return mBottom;}
    LLRect voiceBox() const override {return overlayOpen() || mSky<.06f?LLRect():mBoxes[Talk];}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override
    {
        return overlayOpen() || mSky<.06f?LLRect():mTicket;
    }
    void drawDirectory(const LLRect& box,const std::string& title) override
    {
        // Match the time of day stamped on the ticket that opened this page.
        const S32 x=box.mLeft+44,y=box.mTop-23;
        art(Piece{1730,610+128*mLandscape,304,118},F32(x),F32(y),60.f);
        label(title,x+38,y,box.getWidth()-132,ink,1.06f,true,true);
        for(S32 u=box.mLeft+15;u<box.mRight-18;u+=9)
            gl_line_2d(u,box.mBottom+6,u+4,box.mBottom+6,bronze%.55f);
    }
    void drawAllTools(const LLRect& box,bool over,bool down) override
    {
        if(overlayOpen() || box.isEmpty())return;
        const S32 w=box.getWidth(),y=box.getCenterY();
        const bool compact=w<144;
        const F32 heat=over?1.f:mToolsHeat;
        cut(bookmark,box);
        // The ticket carries a different woodcut for dawn, noon, evening
        // and moonlight, synchronized with the SLT printed on the mountain.
        const S32 x=box.mLeft+rr(.21f*w);
        art(Piece{1730,610+128*mLandscape,304,118},F32(x),F32(y),.31f*w);
        if(mMotion)
        {
            const F32 t=mClock*2.25f;
            art(spark,F32(x)+.084f*w,F32(y)+.024f*w,7.f+3.f*std::sin(t)+3.f*heat,.25f*t);
        }
        label(compact?"Tools":"All tools",box.mLeft+rr(.565f*w),y,rr(.36f*w),over?rust:ink,
              compact?.88f:1.f,false,true);
        const S32 seal=box.mLeft+rr(.827f*w),size=llclamp(w/6,20,30)-(down?2:0);
        dot(F32(seal),F32(y),F32(size),gold);
        dot(F32(seal),F32(y),F32(size-2),over?rust:teal);
        AeloRPDraw::icon(Icon::Apps,centered(seal,y,size-8,size-8),cream);
    }
    bool key(KEY code,MASK mask,bool repeated) override
    {
        if(mTurning && code==KEY_ESCAPE)
        {
            cancelPull();
            flipFan();
            return true;
        }
        if(mask!=MASK_NONE || !overlayOpen())return false;
        if(code==KEY_ESCAPE){if(!repeated)open(mPage==Page::Draft?Page::Trail:Page::World);return true;}
        if(mPage==Page::Fold && mChoices>0)
        {
            if(gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this))return false;
            if(code==KEY_UP || code==KEY_LEFT || code==KEY_DOWN || code==KEY_RIGHT)
            {
                const bool backwards=code==KEY_UP || code==KEY_LEFT;
                mChoice=mChoice<0?(backwards?mChoices-1:0):(mChoice+mChoices+(backwards?-1:1))%mChoices;
                sound("select",mChoice);
                return true;
            }
            if(code==KEY_RETURN && mChoice>=0)
            {
                if(!repeated)followBookmark(mChoice);
                return true;
            }
            return false;
        }
        if(!mEditor->hasFocus() && (code==KEY_LEFT || code==KEY_RIGHT))
        {
            const S32 id=code==KEY_LEFT?Prev:Next;
            if(!mBoxes[id].isEmpty()){if(!repeated)activate(id);return true;}
        }
        return false;
    }
    bool handleKeyHere(KEY code,MASK mask) override
    {
        return key(code,mask,false) || LLPanel::handleKeyHere(code,mask);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(!overlayOpen() && owner() && mBoxes[Flip].pointInRect(x,y))
        {
            // Tap to leave the second face showing. With a held click
            // sweep up the open fan to pick one leaf and turn back.
            mGrabX=x;mGrabY=y;
            flipFan();
            mTurning=true;
            mButtons[Flip]->setFocus(true);
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        if(!overlayOpen() && mBoxes[Quick].pointInRect(x,y))
        {
            quickFold();
            if(mPage==Page::Fold)
            {
                mHolding=true;mGrabX=x;mGrabY=y;mCursorX=x;mCursorY=y;
                mButtons[Quick]->setFocus(true);gFocusMgr.setMouseCapture(this);
            }
            return true;
        }
        if(mPage==Page::Fold)
        {
            if(mBoxes[Quick].pointInRect(x,y) || choiceAt(x,y)<0){open(Page::World);return true;}
            return LLPanel::handleMouseDown(x,y,mask);
        }
        if(!overlayOpen() && mBoxes[Map].pointInRect(x,y))
        {
            mGrabX=x;mGrabY=y;mPull=0;gFocusMgr.setMouseCapture(this);return true;
        }
        if(overlayOpen() && !mBook.pointInRect(x,y)){open(Page::World);return true;}
        return LLPanel::handleMouseDown(x,y,mask);
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(!overlayOpen() && !mTurning && mBoxes[Flip].pointInRect(x,y))
        {
            floater("aurexa_theme");return true;
        }
        if(!overlayOpen() && mBoxes[Talk].pointInRect(x,y))
        {
            stopVoice();floater("chat_voice");return true;
        }
        return LLPanel::handleRightMouseDown(x,y,mask);
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(clicks && !mTurning && !gFocusMgr.getMouseCapture() && owner() && leafAt(x,y)>=0)
        {
            if((clicks>0)!=mReverse)flipFan();
            return true;
        }
        return LLPanel::handleScrollWheel(x,y,clicks);
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(gFocusMgr.getMouseCapture()!=this)return LLPanel::handleHover(x,y,mask);
        if(mTurning)return true;
        if(mHolding){mChoice=choiceAt(x,y);return true;}
        mPull=llclamp((mGrabX-x+y-mGrabY)/2,0,40);return true;
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(gFocusMgr.getMouseCapture()!=this)return LLPanel::handleMouseUp(x,y,mask);
        if(mTurning)
        {
            const S32 id=leafAt(x,y);
            const bool moved=std::abs(mGrabX-x)>8 || std::abs(mGrabY-y)>8;
            cancelPull();
            if(!moved || mBoxes[Flip].pointInRect(x,y))return true;
            if(id>=0)activate(id);
            flipFan(id<0);
            return true;
        }
        if(mHolding)
        {
            const S32 index=choiceAt(x,y);
            cancelPull();
            if(index>=0)followBookmark(index);
            else if(!mBoxes[Quick].pointInRect(x,y) && (std::abs(mGrabX-x)>8 || std::abs(mGrabY-y)>8))
                open(Page::World);
            return true;
        }
        const bool pulled=mPull>=10 || mBoxes[Map].pointInRect(x,y);
        cancelPull();if(pulled)open(Page::Trail);return true;
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override
    {
        const F64 now=LLFrameTimer::getElapsedSeconds();
        const F32 dt=mNow>0.?llclamp(F32(now-mNow),0.f,.075f):0.f;
        mNow=now;
        const bool focused=gFocusMgr.getAppHasFocus();
        if(!focused || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount() ||
           mWidth!=getRect().getWidth() || mHeight!=getRect().getHeight())
        {
            stopVoice();cancelPull();
            if(mPage==Page::Fold)turn(Page::World);
        }
        if(mVoice && gFocusMgr.getMouseCapture()!=mButtons[Talk])stopVoice();
        if(gFocusMgr.getMouseCapture()!=this)mPull=0;
        mWidth=getRect().getWidth();mHeight=getRect().getHeight();
        mMotion=gSavedSettings.getBOOL("AeloPapercraftMotion") && AeloAppearance::tokens.premiumMotion &&
                !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
        if(mMotion && focused)mClock+=dt;
        if(!mMotion)mFlight=mFlew=mReceived=mStamped=mTurned=-10.f;
        if(fresh || (mOwner!=gAgentID && (mOwner.notNull() || gAgent.getRegion())))
        {
            cancelPull();load();mSpread=0.f;mFolded=mReverse=false;mStatusAt=0.;mUnread=0;mName.clear();
            mTurned=-10.f;mToolsHeat=0.f;
            turn(Page::World);
        }
        if(fresh){mSky.reset();mFox.reset();mHand.reset();mPlace.reset();mSky.until=mFox.until=mHand.until=now+4.;}
        rest(mouse,covered,focused,now,dt);
        const bool closed=mFolded || !mHand.out(now);
        if(!mMotion)mSpread=closed?0.f:1.f;
        else if(focused)mSpread=WildCard::unit(mSpread+dt*(closed?-3.3f:2.6f));
        if(mPending.notNull() && now-mDeparted>180.)mPending.setNull();
        if(((mPage==Page::Trail || mPage==Page::Draft || mPage==Page::Choose || mPage==Page::Stamps || mPage==Page::Fold || mLinks) && !places()) ||
           (mPage==Page::Letter && (mRecipient.isNull() || participant(mSession)!=mRecipient)) ||
           (mPage==Page::Inbox && !mItems.empty() && !letters()))turn(Page::World);
        if(picker() && mEditor->getText()!=mQuery)filterItems();
        trackGuide();
        if(now>=mCheckAt)
        {
            mCheckAt=now+.5;
            if(mPage==Page::Letter)resolveLinks();
            if(mPage==Page::Trail && mDone<S32(mRoute.size()) && mGuiding.isNull()){LLVector3d at;point(mDone,at);}
        }
        if(mStatusAt<=now)
        {
            LLSD args;args["datetime"]=S32(time_corrected());
            mTime=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
                "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
            LLStringUtil::format(mTime,args);
            std::string hour="[hour, datetime, slt]";
            LLStringUtil::format(hour,args);
            S32 slt=0;
            if(LLStringUtil::convertToS32(hour,slt))
                mLandscape=slt<5?2:slt<9?4:slt<16?1:slt<19?0:slt<22?3:2;
            LLAvatarName avatar;
            mName=owner() && LLAvatarNameCache::get(gAgentID,&avatar)?avatar.getDisplayName():"My profile";
            const S32 unread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
            if(mMotion && mStatusAt>0. && unread>mUnread && !overlayOpen())mReceived=mClock;
            mUnread=unread;mStatusAt=now+1.;
        }
        layout();
        if(focused)
        {
            const F32 target=!overlayOpen() && !covered && mTicket.pointInRect(mouse.mX,mouse.mY)?1.f:0.f;
            mToolsHeat+=(target-mToolsHeat)*(mMotion?1.f-std::exp(-17.f*dt):1.f);
        }
        if(mPage==Page::Fold && !covered && (mHolding || mouse.mX!=mCursorX || mouse.mY!=mCursorY))
            mChoice=choiceAt(mouse.mX,mouse.mY);
        mCursorX=mouse.mX;mCursorY=mouse.mY;
        if(mPage==Page::Fold)
        {
            const bool selected=mChoice>=0 && mChoice<mChoices;
            const F32 tx=selected?F32(mBoxes[Row+mChoice].mLeft+19):
                mHolding?F32(mCursorX-25):F32(mQuickTab.getCenterX()-18);
            const F32 ty=selected?F32(mBoxes[Row+mChoice].mTop+9):
                mHolding?F32(mCursorY+27):F32(mQuickTab.getCenterY()+(mStacked?29:39));
            const F32 follow=mMotion?1.f-std::exp(-20.f*dt):1.f;
            mBirdX+=(llclamp(tx,39.f,F32(llmax(40,mWidth-42)))-mBirdX)*follow;
            mBirdY+=(llclamp(ty,36.f,F32(llmax(38,mHeight-54)))-mBirdY)*follow;
        }
        const F32 gaze=llclamp(F32(mTheatre.getCenterX()-mCursorX)/165.f,-1.f,1.f);
        mGaze+=((mMotion && !covered?gaze:0.f)-mGaze)*(mMotion?1.f-std::exp(-9.f*dt):1.f);
        S32 hover=-1;
        for(S32 i=0;i<Count;++i)
        {
            const bool over=mButtons[i]->getVisible() && !covered && focused && mBoxes[i].pointInRect(mouse.mX,mouse.mY);
            if(over)hover=i;
            const F32 target=over || (mButtons[i]->getVisible() && mButtons[i]->hasFocus())?1.f:0.f;
            if(focused)mHeat[i]+=(target-mHeat[i])*(mMotion?1.f-std::exp(-18.f*dt):1.f);
        }
        if(mHovered!=hover && hover>=0 && !fresh)sound("focus");
        mHovered=hover;
        mNote.step(!overlayOpen() && mSpread>=.97f && !mTurning && hover>=Inventory && hover<=Options?hover:-1,dt,mMotion);
    }
    void rest(const LLCoordGL& mouse,bool covered,bool focused,F64 now,F32 dt)
    {
        const S32 x=mouse.mX,y=mouse.mY;
        const bool here=focused && !covered;
        const bool keep=!SignatureRest::allowed() || overlayOpen() || mHolding || mTurning;
        const LLRect plaque(mBoxes[Search].mLeft,mHeight,mBoxes[Sky].mRight,mBoxes[Region].mBottom);
        const bool sky=here && (y>=mHeight-(mSky>.5f?86:6) || SignatureRest::near_(plaque,x,y,12));
        const bool fox=here && (SignatureRest::near_(mTheatre,x,y,mFox>.5f?26:12) || (mFox>.5f && SignatureRest::near_(mBoxes[Quick],x,y,18)));
        const bool wide=mSpread>.5f;
        const bool hand=here && ((wide && SignatureRest::near_(mFan,x,y,26)) || SignatureRest::near_(mBoxes[Pocket],x,y,wide?16:26) ||
            SignatureRest::near_(mBoxes[Flip],x,y,wide?16:26) || (x>=0 && x<5));
        mSky.step(sky,keep || mVoice,now,dt,mMotion);
        mFox.step(fox,keep || mGuiding.notNull(),now,dt,mMotion,1.5f);
        if(mHand.step(hand,keep,now,dt,mMotion,1.5f) && !mFolded)sound("wake");
        if(mPlace.step(now,dt) && !overlayOpen())sound("arrive");
    }
    // A paper banner opens from its middle under the moon, with petals falling
    // past it and a crane crossing above.
    void banner()
    {
        if(!mPlace.standing())return;
        const F32 fade=mPlace.fade(),open=mPlace.in(0.f,.55f);
        const auto* base=LLFontGL::getFontSansSerifBold();
        const S32 room=llmin(mWidth-36,620);
        F32 size=2.1f;
        while(size>1.1f && LLFontGL::scaledWindowFont(base,size)->getWidth(mPlace.name)>room*7/10)size-=.15f;
        const S32 words=LLFontGL::scaledWindowFont(base,size)->getWidth(mPlace.name);
        const S32 wide=llmin(room,llmax(300,words+llmax(150,words/2))),tall=llclamp(wide*180/800+14,82,124);
        const S32 cx=mWidth/2,cy=mBoxes[Region].mBottom-tall/2-18;
        const F32 sway=mMotion?.010f*std::sin(mClock*2.1f):0.f;
        for(S32 i=0;i<11 && mMotion;++i)
        {
            const F32 u=std::fmod(mPlace.age*(.22f+.10f*SignatureRest::chance(i))+SignatureRest::chance(i,1),1.f);
            const F32 px=cx+(SignatureRest::chance(i,2)-.5f)*wide*1.25f+22.f*std::sin(F_TWO_PI*u+i);
            art(i%3?petal:spark,px,cy+tall*.9f-u*tall*2.3f,10.f+9.f*SignatureRest::chance(i,3),5.f*u+i,std::sin(F_PI*u)*fade*open);
        }
        cut(scroll,centered(cx,cy,rr(wide*(.16f+.84f*open)),tall),fade*SignatureRest::unit(open*3.f),sway);
        const F32 text=mPlace.in(.30f,.45f)*fade;
        if(text>.01f)
        {
            label(mPlace.name,cx,cy+rr(tall*.17f+9.f*(1.f-text)),wide*7/10,ink%text,size,false,true);
            label(mPlace.detail,cx,cy-rr(tall*.09f)-rr(9.f*(1.f-text)),wide*6/10,bronze%text,.98f,false,true);
        }
        const F32 fly=SignatureRest::unit((mPlace.age-.15f)/2.5f);
        if(mMotion && fly>0.f && fly<1.f)
            crane(cx-.75f*wide+1.5f*wide*fly,F32(cy)+tall*.62f+26.f*std::sin(F_PI*fly),64.f,.10f-.22f*fly,true);
    }
    // A slip of paper beside the leaf you are holding.
    void leafNote()
    {
        if(mNote.show<.01f || mNote.id<Inventory || mNote.id>Options)return;
        const char* line=SignatureRest::about(names[mNote.id]);
        if(!line)return;
        const F32 a=mNote.show;
        const std::string words(line);
        const S32 span=LLFontGL::getFontSansSerifBold()->getWidth(words)+64;
        const auto& leaf=mBoxes[mNote.id];
        const S32 x=leaf.mRight+26+span/2-rr(16.f*(1.f-a)),y=leaf.getCenterY();
        if(x+span/2>mWidth-8)return;
        cut(ticket,centered(x,y,span,42),a);
        label(words,x,y,span-34,ink%a,.98f,false,true);
    }
    void draw() override
    {
        drawTop();
        drawFan();
        if(!overlayOpen()){banner();leafNote();post_();}
        if(mPage==Page::Fold)gl_rect_2d(getLocalRect(),ink%.39f);
        drawGuide();
        if(mPage==Page::Fold || !overlayOpen())drawFold();
        else drawBook();
        if(!mNotice.empty() && mUntil>mNow)
        {
            const S32 y=overlayOpen()?(mBook.mBottom>=44?mBook.mBottom-22:mBook.getCenterY()):llmin(mHeight-92,mBottom+28);
            const S32 width=llmin(mWidth-24,412);
            plate(centered(mWidth/2,y,width,30),5.f,teal);
            label(mNotice,mWidth/2,y,width-12,cream);
        }
        LLPanel::draw();
    }
};
} // namespace Papercraft

