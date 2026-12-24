// SPDX-License-Identifier: LGPL-2.1-only
#include "llaelotypesetprint.inc"

namespace Typeset
{
class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    static constexpr F64 proofDelay=.36;
    // Keep document IDs stable. Saved pins are typed data, never commands.
    enum : S32 { Inventory,Outfits,People,Places,Chat,Photo,Sky,Voice,Find,Alerts,Settings,
                 Profile,Headline,Orb,Margin,Paper,Carbon,Fold,Close,PinTitle,Main,Previous,Next,
                 Row,PinRow=Row+4,Ticket=PinRow+4,Remove=Ticket+4,Count=Remove+4 };
    enum : S32 { Folder=100,Look,Friend,Landmark,Message,Location,Shape,Sound,Motion,Themes,Blocked,Finish };
    static constexpr const char* labels[]={"Inventory","Outfits","People","Places","Chat",
        "Photo","Sky","Voice","Find","Alerts","Settings","Profile","Current place",
        "All tools / Hold to view sculpture","Margin","Paper","Carbon","Fold or unfold HUD",
        "Close page","Pin this tool","Open","Previous","Next"};
    struct Entry
    {
        S32 kind=-1;
        std::string title,sub;
        LLUUID id;
        LLVector3d position;
        Entry()=default;
        Entry(S32 k,std::string name,std::string detail,LLUUID key=LLUUID::null,LLVector3d at=LLVector3d()):
            kind(k),title(std::move(name)),sub(std::move(detail)),id(key),position(at){}
        bool matches(const Entry& b) const
        {
            if(kind!=b.kind || id!=b.id)return false;
            return kind!=Location || (position-b.position).lengthSquared()<4.;
        }
        bool canPin() const
        {
            return (kind>=Inventory && kind<=Profile && kind!=Voice) || (kind>=Folder && kind<=Location);
        }
    };

    Launch mRun;
    std::function<void()> mDirectory;
    std::array<LLButton*,Count> mButtons{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHeat{};
    std::vector<Entry> mItems,mPins;
    LLUUID mAccount;
    LLRect mSheet,mIndex,mDrop,mAll;
    SignatureRest::Part mHead,mSide,mEdge,mFoot;
    // How far the type case of dropped tools reaches under the index.
    mutable S32 mCase=0;
    SignatureRest::Arrival mPlace;
    SignatureRest::Note mNote;
    // How far a block has slid off the sheet. Boxes keep their printed place.
    LLCoordGL slid(S32 i) const
    {
        if(overlayOpen() || mFold)return LLCoordGL(0,0);
        if(i<=Chat)return LLCoordGL(-ll_round((1.f-mSide)*(mIndex.getWidth()-11)),0);
        if(i==Margin || i>=Ticket)return LLCoordGL(ll_round((1.f-mEdge)*(mDrop.getWidth()+14)),0);
        if((i>=Photo && i<=Profile) || i==Paper || i==Carbon || i==Fold)
            return LLCoordGL(0,-ll_round((1.f-mFoot)*(mFloor+mRise*.45f)));
        return LLCoordGL(0,0);
    }
    LLRect shown(S32 i) const
    {
        LLRect r=mBox[i];
        if(r.isEmpty())return r;
        const auto by=slid(i);
        r.translate(by.mX,by.mY);
        return r;
    }
    bool rest(bool covered,bool focused,F64 now,F32 dt);
    void proofNote();
    // A block of stock with the weight of card: a soft shadow on the world.
    void sheet(const LLRect& r) const
    {
        for(S32 k=6;k>0;--k)
        {
            LLRect s(r);
            s.mLeft-=k-2;s.mRight+=k;s.mTop+=k-3;s.mBottom-=k+2;
            gl_rect_2d(s,LLColor4(0.f,0.f,0.f,.055f));
        }
        gl_rect_2d(r,stock);
    }
    S32 mPage=-1,mFirst=0,mLines=4,mShape=0,mHover=-1,mUnread=0;
    S32 mW=0,mH=0,mTop=0,mFloor=0,mRise=0,mX=0,mY=0;
    S32 mGrab=-1,mStartX=0,mStartY=0;
    Entry mHeldEntry;
    bool mDrag=false,mProof=false,mFold=false,mVoice=false,mMotion=false,mHidden=false;
    LLColor4 ink=cream,stock=carbon;
    F32 mClock=0.f,mOpen=1.f,mBearing=0.f,mTide=0.f,mRollerX=0.f;
    F64 mNow=0.,mPressed=0.,mRefresh=0.,mHintUntil=0.;
    std::string mName,mBalance,mRegion,mParcel,mTime,mHint,mRibbon;
    struct Flight {F32 x=0.f,y=0.f,tx=0.f,ty=0.f,start=-5.f;S32 letters=0;} mFlight;

    static bool hidden(S32 kind)
    {
        if(kind==Places && AurexaRLV::blocked("showloc"))return true;
        if((kind==Inventory || kind==Outfits) && AurexaRLV::blocked("showinv"))return true;
        if((kind==Friend || kind==Message) && AurexaRLV::blocked("shownames"))return true;
        if((kind==Location || kind==Landmark) && AurexaRLV::blocked("showloc"))return true;
        return (kind==Folder || kind==Look || kind==Landmark) && AurexaRLV::blocked("showinv");
    }
    static void sound(const char* cue)
    {
        AurexaAudio::reserveSignatureClick();
        AurexaAudio::playSignature(cue);
    }
    void hint(const std::string& text){mHint=text;mHintUntil=mNow+2.4;}
    void stopVoice(){if(mVoice)mRun("speak",true);mVoice=false;}
    bool owner() const {return mAccount.notNull() && mAccount==gAgentID;}
    Entry place() const
    {
        if(hidden(Location) || !gAgent.getRegion())return {};
        return {Location,gAgent.getRegion()->getName(),"Here",LLUUID::null,gAgent.getPositionGlobal()};
    }
    Entry target(S32 i) const
    {
        if(i==Headline)return place();
        if(i==PinTitle)i=mPage;
        if(i>=0 && i<=Profile)return {i,labels[i],"Tool"};
        if(i>=Row && i<Ticket)
        {
            const S32 n=mFirst+(i-Row)%4;
            if(n<S32(mItems.size()))return mItems[n];
        }
        if(i>=Ticket && i<Count && (i-Ticket)%4<S32(mPins.size()))return mPins[(i-Ticket)%4];
        return {};
    }
    S32 slot(const Entry& e) const
    {
        for(S32 i=0;i<S32(mPins.size());++i)if(mPins[i].matches(e))return i;
        return -1;
    }
    void writePins()
    {
        if(!owner())return;
        LLSD pins=LLSD::emptyArray();
        for(const auto& e:mPins)
        {
            LLSD item;
            item["kind"]=e.kind;
            if(e.id.notNull())item["id"]=e.id;
            if(e.kind==Location)
            {
                item["place"]=e.title;
                item["x"]=e.position.mdV[0];item["y"]=e.position.mdV[1];item["z"]=e.position.mdV[2];
            }
            pins.append(item);
        }
        gSavedPerAccountSettings.setLLSD("AeloTypesetMargin",pins);
    }
    void readPins()
    {
        mPins.clear();
        if(!owner())return;
        const auto pins=gSavedPerAccountSettings.getLLSD("AeloTypesetMargin");
        if(!pins.isArray())return;
        for(auto it=pins.beginArray();it!=pins.endArray() && mPins.size()<4;++it)
        {
            const auto& saved=*it;
            if(!saved.isMap() || !saved["kind"].isInteger())continue;
            Entry e;
            e.kind=saved["kind"].asInteger();
            if(!e.canPin())continue;
            if(e.kind==Location)
            {
                e.title=saved["place"].asString();
                e.position=LLVector3d(saved["x"].asReal(),saved["y"].asReal(),saved["z"].asReal());
                if(e.title.empty() || e.title.size()>256 || !std::isfinite(e.position.lengthSquared()))continue;
            }
            else if(e.kind>=Folder)
            {
                e.id=saved["id"].asUUID();
                if(e.id.isNull())continue;
            }
            else e.title=labels[e.kind];
            if(slot(e)<0)mPins.push_back(e);
        }
    }
    void resolvePins()
    {
        for(auto& e:mPins)
        {
            if(hidden(e.kind) || e.kind<Folder || e.kind==Location)continue;
            e.title="Unavailable";
            if(e.kind==Look || e.kind==Folder)
            {
                if(const auto* f=gInventory.getCategory(e.id))e.title=f->getName();
            }
            else if(e.kind==Friend)
            {
                LLAvatarName avatar;
                if(LLAvatarActions::isBlocked(e.id))continue;
                if(LLAvatarNameCache::get(e.id,&avatar))e.title=avatar.getDisplayName();
                else e.title="Friend";
            }
            else if(e.kind==Message)
            {
                e.title="Conversation";
                if(auto* list=LLFloaterIMContainer::findInstance())
                    for(const auto& [id,item]:list->aeloConversations())
                        if(id==e.id && item){e.title=item->getDisplayName();break;}
            }
            else if(e.kind==Landmark)
            {
                if(const auto* item=gInventory.getItem(e.id))e.title=item->getName();
            }
        }
    }
    void pin(Entry e,S32 x,S32 y,bool addOnly=false)
    {
        if(!e.canPin() || !owner())return;
        const S32 n=slot(e);
        if(n>=0)
        {
            if(addOnly){hint("Already in the margin");return;}
            mPins.erase(mPins.begin()+n);
        }
        else
        {
            if(hidden(e.kind))return;
            if(mPins.size()>=4){hint("Remove a pin to make room");return;}
            mPins.push_back(e);
        }
        writePins();sound("pin");
        if(mPage==Margin)populate();
        layout();
        const auto& r=mBox[Ticket+llmax(0,S32(mPins.size())-1)];
        if(n<0 && mMotion && !r.isEmpty())
            mFlight={F32(x),F32(y),F32(r.getCenterX()),F32(r.getCenterY()),mClock,18};
        hint(n<0?"Pinned to the margin":"Pin removed");
    }

    void populate()
    {
        mItems.clear();
        if(mPage==Inventory && !hidden(Folder) && gInventory.isInventoryUsable())
        {
            for(auto kind:{LLFolderType::FT_CLOTHING,LLFolderType::FT_OBJECT,LLFolderType::FT_BODYPART,
                           LLFolderType::FT_SNAPSHOT_CATEGORY,LLFolderType::FT_FAVORITE})
            {
                const auto id=gInventory.findCategoryUUIDForType(kind);
                if(const auto* category=gInventory.getCategory(id))
                    mItems.push_back({Folder,category->getName(),"Folder",id});
            }
        }
        if(mPage==Outfits && !hidden(Look))
            for(const auto& e:AeloSidekickCollection::outfits())
                mItems.push_back({Look,e.name,e.id==LLAppearanceMgr::instance().getBaseOutfitUUID()?"Wearing":"Try outfit",e.id});
        if(mPage==People && !hidden(Friend))
            for(const auto& e:AeloSidekickCollection::friendsOnline())mItems.push_back({Friend,e.name,"Online",e.id});
        if(mPage==Places && !hidden(Location))
        {
            if(gAgent.getRegion())mItems.push_back(place());
            if(!hidden(Landmark) && gInventory.isInventoryUsable())
            {
                const auto parent=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
                LLInventoryModel::cat_array_t* children=nullptr;
                LLInventoryModel::item_array_t* items=nullptr;
                if(parent.notNull())gInventory.getDirectDescendentsOf(parent,children,items);
                if(items)for(const auto& item:*items)
                    if(item && !item->getIsLinkType() && item->getType()==LLAssetType::AT_LANDMARK)
                        mItems.push_back({Landmark,item->getName(),"Landmark",item->getUUID()});
            }
        }
        if(mPage==Chat && !hidden(Message) && LLIMModel::instanceExists())
        {
            auto& model=LLIMModel::instance();
            if(auto* list=LLFloaterIMContainer::findInstance())
                for(const auto& [id,item]:list->aeloConversations())
                    if(item && id.notNull() && model.findIMSession(id))
                    {
                        const S32 unread=model.getNumUnread(id);
                        mItems.push_back({Message,item->getDisplayName(),unread?std::to_string(unread)+" new":"Conversation",id});
                    }
            std::stable_sort(mItems.begin(),mItems.end(),[&](const Entry& a,const Entry& b){
                return model.getNumUnread(a.id)>model.getNumUnread(b.id);
            });
        }
        if(mPage==Settings)
        {
            static constexpr const char* shapes[]={"Orbit","Bloom","Globe"};
            mItems={{Finish,"Edition",gSavedSettings.getBOOL("AeloTypesetPaper")?"Paper":"Carbon"},
                    {Shape,"Sculpture",shapes[mShape]},
                    {Motion,"Animation",gSavedSettings.getBOOL("AeloTypesetMotion")?"On":"Off"},
                    {Sound,"Sound",gSavedSettings.getBOOL("AeloTypesetSounds")?"On":"Off"},
                    {Themes,"Themes & appearance","Open studio"},{Blocked,"Block list","People and objects"},
                    {Margin,"Margin","Manage shortcuts"}};
        }
        if(mPage==Margin)
        {
            mItems=mPins;
            if(gAgent.getRegion() && !hidden(Location) && slot(place())<0)mItems.push_back(place());
            for(S32 i=0;i<=Profile;++i)if(i!=Voice && slot(target(i))<0)mItems.push_back(target(i));
        }
        mFirst=llclamp(mFirst,0,llmax(0,((S32(mItems.size())-1)/mLines)*mLines));
    }

    void turn(S32 page)
    {
        stopVoice();
        mPage=page;mOpen=mMotion?0.f:1.f;mFirst=0;
        mItems.clear();
        if(page>=0)populate();
        layout();
        sound(page<0?"close":"open");
    }
    void launch(Entry e)
    {
        if(!owner() || e.kind<0 || hidden(e.kind)){hint("Unavailable");return;}
        if(e.kind==Finish || e.kind==Shape || e.kind==Motion || e.kind==Sound)
        {
            if(e.kind==Finish)AurexaThemePalette::setTypesetPaper(!gSavedSettings.getBOOL("AeloTypesetPaper"));
            else if(e.kind==Shape){mShape=(mShape+1)%3;gSavedSettings.setS32("AeloTypesetSculpture",mShape);}
            else
            {
                const char* key=e.kind==Motion?"AeloTypesetMotion":"AeloTypesetSounds";
                gSavedSettings.setBOOL(key,!gSavedSettings.getBOOL(key));
            }
            populate();sound("pin");return;
        }
        if(e.kind==Margin){turn(Margin);return;}
        mPage=-1;mItems.clear();layout();
        sound("open");
        switch(e.kind)
        {
            case Inventory:
                if(!hidden(Folder))LLFloaterReg::showInstance("aelo_inventory_flow");
                else hint("Inventory unavailable");
                return;
            case Outfits: if(!mRun("appearance",false))hint("Outfits unavailable");return;
            case People: LLFloaterReg::showInstance("aelo_people");return;
            case Places: LLFloaterReg::showInstance("places");return;
            case Chat: LLFloaterReg::showInstance("im_container");return;
            case Profile: LLAvatarActions::showProfile(gAgentID);return;
            case Photo: if(!mRun("snapshot",false))hint("Photo unavailable");return;
            case Sky: if(!mRun("aurexa_environment",false))hint("Sky unavailable");return;
            case Find: LLFloaterReg::showInstance("aelo_search_everything");return;
            case Alerts: LLFloaterReg::showInstance("notification_well_window");return;
            case Settings: LLFloaterReg::showInstance("aelo_settings");return;
            case Themes: LLFloaterReg::showInstance("aurexa_theme");return;
            case Blocked: if(!mRun("aelo_block_list",false))hint("Block list unavailable");return;
            case Location:
                LLFloaterSidePanelContainer::showPanel("places",LLSD().with("type","remote_place")
                    .with("x",e.position.mdV[0]).with("y",e.position.mdV[1]).with("z",e.position.mdV[2]));
                return;
            case Landmark:
                if(auto* item=gInventory.getItem(e.id);item && item->getType()==LLAssetType::AT_LANDMARK &&
                    item->getParentUUID()==gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE))
                {
                    LLFloaterSidePanelContainer::showPanel("places",LLSD().with("type","landmark").with("id",e.id));
                    return;
                }
                break;
            case Folder:
                if(gInventory.isInventoryUsable() && gInventory.getCategory(e.id))
                {LLFloaterReg::showInstance("aelo_inventory_flow",LLSD().with("folder",e.id));return;}
                break;
            case Look: if(AeloSidekickCollection::wear({e.id,e.title}))return;break;
            case Friend: if(AeloSidekickCollection::message({e.id,e.title}))return;break;
            case Message:
                if(LLIMModel::instanceExists() && LLIMModel::instance().findIMSession(e.id))
                    if(auto* im=LLFloaterIMSession::show(e.id)){im->setFocus(true);return;}
                break;
        }
        hint("Shortcut unavailable");
    }
    void activate(S32 i)
    {
        if(i<0 || i>=Count || mBox[i].isEmpty() || !owner())return;
        if(i==Fold){mFold=!mFold;mPage=-1;stopVoice();sound("fold");layout();return;}
        if(i==Paper || i==Carbon)
        {
            AurexaThemePalette::setTypesetPaper(i==Paper);
            if(mPage==Settings)populate();
            sound("fold");return;
        }
        if(i==Orb){mPage=-1;layout();mDirectory();return;}
        if(i==Close){turn(-1);return;}
        if(i==Next || i==Previous)
        {
            mFirst+=(i==Next?mLines:-mLines);
            mOpen=mMotion?0.f:1.f;
            layout();sound("fold");return;
        }
        if(i==Main){if(mPage==Margin)turn(-1);else launch(target(mPage));return;}
        if(i==PinTitle || (i>=PinRow && i<Ticket) || i>=Remove)
        {pin(target(i),mBox[i].getCenterX(),mBox[i].getCenterY());return;}
        if(hidden(i)){hint("Unavailable");return;}
        if(i<=Chat || i==Margin || i==Settings){turn(i==mPage?-1:i);return;}
        if(i!=Voice)launch(target(i));
    }

    S32 hit(S32 x,S32 y) const
    {
        if(mProof)return -1;
        for(S32 i=Count-1;i>=0;--i)
        {
            if(mPage>=0 && i<Close && mSheet.pointInRect(x,y))return -1;
            if(mButtons[i]->getVisible() && !mBox[i].isEmpty() && shown(i).pointInRect(x,y))return i;
        }
        return -1;
    }
    void layout()
    {
        mBox.fill(LLRect());mSheet=mDrop=mIndex=mAll=LLRect();
        const bool small=mW<560 || mH<480;
        // The masthead is set small until it has news.
        const S32 whole=topHeight(mW,mH);
        const F32 set=overlayOpen() || mFold?1.f:F32(mHead);
        mTop=SignatureRest::blend(llmin(whole,74),whole,set);
        mFloor=mFold?0:small?46:llclamp(mH/10,58,72);
        mRise=small?0:llclamp(mH/9,44,92);
        if(mFold)mBox[Fold]=centered(mW-70,25,122,34);
        else
        {
            const S32 headline=SignatureRest::blend(llmin(mW*2/5,214),llmin(mW*2/5,small?214:314),set);
            mBox[Headline]=LLRect(0,mH,headline,mH-mTop);
            const S32 d=small?54:mTop-8;
            const S32 axis=mW-llmax(d/2+27,54);
            mBox[Orb]=centered(axis,mH-d/2-(small?5:10),d+14,d+(small?6:14));
            mAll=centered(axis,mBox[Orb].mBottom-16,94,28);
            if(set<.55f)mAll=LLRect();
            const S32 width=indexWidth(mW);
            const S32 upper=mH-whole-(small?6:34);
            const S32 lower=mFloor+(small?5:mRise+16);
            const S32 bar=small?0:30;
            const S32 pitch=llclamp((upper-lower-bar)/5,24,mW<800?35:43);
            const S32 ih=bar+5*pitch;
            const S32 start=llmin(upper,(mH+ih)/2);
            mIndex=LLRect(0,start,width,start-ih);
            for(S32 i=0;i<5;++i)
                mBox[i]=LLRect(0,start-bar-i*pitch,width,start-bar-(i+1)*pitch);
            const S32 margin=mW<560?124:154;
            const S32 high=llmin(mH-whole-44,(mH+S32(mPins.size())*38+36)/2);
            const S32 line=llclamp((high-32-mFloor)/4,23,40);
            mDrop=LLRect(mW-margin,high,mW,llmax(mFloor,high-34-line*4));
            mBox[Margin]=LLRect(mDrop.mLeft,high,mW,high-30);
            for(S32 i=0;i<S32(mPins.size());++i)
            {
                const S32 y=high-32-i*line;
                if(y-line<mFloor)break;
                mBox[Ticket+i]=LLRect(mDrop.mLeft,y,mW-26,y-line+3);
                mBox[Remove+i]=LLRect(mW-26,y,mW,y-line+3);
            }
            const S32 name=mW<610?39:llclamp(mW/5,116,189);
            const S32 tones=mW<730?0:155;
            const S32 f=mFloor/2;
            mBox[Profile]=LLRect(0,mFloor,name,0);
            mBox[Fold]=centered(mW-19,f,34,36);
            if(tones)
            {
                mBox[Paper]=centered(mW-153,f,72,36);
                mBox[Carbon]=centered(mW-78,f,74,36);
            }
            const S32 available=mW-name-tones-40;
            const S32 step=llmin(112,available/6);
            const S32 startX=name+(available-6*step)/2;
            for(S32 i=0;i<6;++i)mBox[Photo+i]=centered(startX+i*step+step/2,f,step-1,38);
            if(mPage>=0)
            {
                mLines=mH<350?2:mH<520?3:4;
                mFirst=llclamp((mFirst/mLines)*mLines,0,llmax(0,((S32(mItems.size())-1)/mLines)*mLines));
                const S32 row=llclamp((mH-154)/mLines,32,47);
                const S32 span=llmin(338,mW-14),height=140+mLines*row;
                const bool right=mPage==Margin || mPage==Settings;
                const S32 x=mW<span+width+margin+25?(mW-span)/2:right?mW-span-margin-10:width+12;
                const S32 top=(mH+height)/2;
                mSheet=LLRect(x,top,x+span,top-height);
                mBox[Close]=centered(x+span-22,top-21,32,32);
                if(mPage!=Margin)mBox[PinTitle]=centered(x+span-74,top-21,62,28);
                mBox[Main]=LLRect(x+12,top-42,x+span-12,top-99);
                for(S32 i=0;i<mLines && mFirst+i<S32(mItems.size());++i)
                {
                    const S32 y=top-100-row*i;
                    const bool save=mItems[mFirst+i].canPin();
                    mBox[Row+i]=LLRect(x+12,y,x+span-(save?79:12),y-row);
                    if(save)mBox[PinRow+i]=LLRect(x+span-74,y-3,x+span-12,y-row+3);
                }
                if(mFirst>0)mBox[Previous]=centered(x+span-65,mSheet.mBottom+20,30,30);
                if(mFirst+mLines<S32(mItems.size()))mBox[Next]=centered(x+span-29,mSheet.mBottom+20,30,30);
            }
        }
        for(S32 i=0;i<Count;++i)
        {
            auto* b=mButtons[i];
            const bool active=!mBox[i].isEmpty() && !mProof && (mPage<0 || (i>=Close && i<Ticket) ||
                !mSheet.overlaps(mBox[i]));
            if(active && b->getRect()!=shown(i))b->setShape(shown(i));
            if(b->getVisible()!=active)b->setVisible(active);
            if(active && i>=Row && i<PinRow)
            {
                const auto e=target(i);
                b->setToolTip(e.kind>=Folder?std::string() :e.title);
            }
        }
    }
    void cancel()
    {
        mDrag=mProof=false;mGrab=-1;mHeldEntry=Entry{};
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void updateInfo()
    {
        mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
        LLAvatarName avatar;
        mName=LLAvatarNameCache::get(gAgentID,&avatar)?avatar.getDisplayName():"My profile";
        mBalance=!gStatusBar || gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?"L$ ****":
            AeloWallet::shown("L$ "+std::to_string(gStatusBar->getBalance()));
        mRegion=!mHidden && gAgent.getRegion()?gAgent.getRegion()->getName():"Location hidden";
        const auto* parcel=LLViewerParcelMgr::getInstance()->getAgentParcel();
        mParcel=!mHidden && parcel?parcel->getName():"";
        LLSD format;format["datetime"]=S32(time_corrected());
        mTime=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
            "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
        LLStringUtil::format(mTime,format);
        mRibbon="AELO TYPESET     +    ";
        if(!mHidden)
        {
            const auto& p=gAgent.getPositionAgent();
            // Fixed columns keep the type in register when crossing 99 -> 100.
            mRibbon+=mRegion+"     /     "+llformat("%3d, %3d, %4d",ll_round(p.mV[0]),ll_round(p.mV[1]),ll_round(p.mV[2]))+"       +        ";
        }
        mRibbon+="THE PRESS EDITION     +      ";
        LLStringUtil::toUpper(mRibbon);
        resolvePins();
    }
    void paintTop();
    void paintIndex();
    void paintMargin();
    void paintFooter();
    void paintPage();
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mRun(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            const std::string caption=i<Row?std::string(labels[i]):
                std::string(i<PinRow?"Entry ":i<Ticket?"Pin entry ":i<Remove?"Shortcut ":"Remove shortcut ")+std::to_string((i-Row)%4+1);
            mButtons[i]=headerHitControl(*this,caption,[this,i]{activate(i);},false);
            mButtons[i]->setVisible(false);
        }
        mButtons[Voice]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mVoice=mRun("speak",false);});
        mButtons[Voice]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
    }
    void sleep() override
    {
        cancel();stopVoice();mPage=mHover=-1;mFold=false;mNow=mRefresh=mHintUntil=0.;
        mHeat.fill(0.f);mPins.clear();mItems.clear();mAccount.setNull();mFlight={};
        mClock=mTide=0.f;
    }
    bool overlayOpen() const override {return mPage>=0 || mDrag || mProof;}
    S32 height() const override {return mFold?0:mFloor+mRise/2;}
    LLRect voiceBox() const override {return overlayOpen()?LLRect():mBox[Voice];}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override {return overlayOpen() || mFold?LLRect():mAll;}
    void settings() override {mFold=false;turn(Settings);}
    void drawAllTools(const LLRect& r,bool over,bool down) override
    {
        if(r.isEmpty())return;
        const bool inverse=over || down;
        gl_rect_2d(r,inverse?ink:stock);
        type("All tools",r.mLeft+9,r.getCenterY()-S32(down),65,inverse?stock:ink);
        AeloRPDraw::icon(Icon::Forward,centered(r.mRight-15,r.getCenterY(),14,14),inverse?stock:ink);
        if(over)gl_rect_2d(LLRect(r.mLeft,r.mBottom+2,r.mRight,r.mBottom),flame);
    }
    void drawDirectory(const LLRect& r,const std::string& title) override
    {
        gl_rect_2d(LLRect(r.mLeft+17,r.mTop-15,r.mLeft+27,r.mTop-25),flame);
        type(title,r.mLeft+36,r.mTop-21,r.getWidth()-88,ink,1.14f);
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override
    {
        const auto now=LLFrameTimer::getElapsedSeconds();
        const F32 dt=mNow?llclamp(F32(now-mNow),0.f,.10f):0.f;
        mNow=now;mX=mouse.mX;mY=mouse.mY;
        const S32 w=getRect().getWidth(),h=getRect().getHeight();
        const bool focused=gFocusMgr.getAppHasFocus();
        const bool resize=fresh || w!=mW || h!=mH || mAccount!=gAgentID;
        if(resize || !focused || mAccount!=gAgentID){cancel();stopVoice();}
        if(fresh || mAccount!=gAgentID)
        {
            mAccount=gAgentID;mShape=llclamp(gSavedSettings.getS32("AeloTypesetSculpture"),0,2);
            mPage=-1;mFold=false;mItems.clear();readPins();mRefresh=0.;
        }
        mW=w;mH=h;
        if(mPage>=0 && hidden(mPage)){cancel();turn(-1);}
        if(mHidden!=hidden(Location) || mNow>=mRefresh)
        {
            mHidden=hidden(Location);updateInfo();mRefresh=mNow+.6;
        }
        if(mVoice && gFocusMgr.getMouseCapture()!=mButtons[Voice])stopVoice();
        if(mGrab==Orb && !mProof && now-mPressed>=proofDelay)
        {mProof=true;sound("open");}
        stock=AeloAppearance::typesetPaper?cream:carbon;
        ink=AeloAppearance::typesetPaper?carbon:cream;
        mMotion=focused && !AeloAppearance::tokens.reduceMotion && AeloAppearance::tokens.premiumMotion &&
                gSavedSettings.getBOOL("AeloTypesetMotion");
        if(mMotion)mClock+=dt;
        mOpen=mMotion?llmin(1.f,mOpen+dt*3.35f):1.f;
        if(fresh)
        {
            mPlace.reset();
            for(auto* part:{&mHead,&mSide,&mEdge,&mFoot}){part->reset();part->until=now+4.;}
        }
        if(rest(covered,focused,now,dt) || resize)layout();
        mHover=focused && !covered?hit(mX,mY):-1;
        const F32 blend=mMotion?1.f-std::exp(-dt*17.f):1.f;
        for(S32 i=0;i<Count;++i)
            mHeat[i]+=((mHover==i || mButtons[i]->hasFocus()?1.f:0.f)-mHeat[i])*blend;
        if(resize || mTide<.01f)mRollerX=F32(mX);
        else mRollerX+=(F32(mX)-mRollerX)*blend;
        mTide+=((mY<mFloor+80 && mMotion && !covered?1.f:0.f)-mTide)*blend;
        const bool word=!overlayOpen() && mHover>=0 && ((mHover<=Chat && mSide>.8f) || (mHover>=Photo && mHover<=Settings && mFoot>.8f));
        mNote.step(word?mHover:-1,dt,mMotion);
        const auto f=LLViewerCamera::getInstance()->getAtAxis();
        mBearing=RPTopBarPolicy::easedHeading(mBearing,std::atan2(f.mV[0],f.mV[1])/DEG,fresh?1.f:blend);
    }
    bool key(KEY code,MASK mask,bool repeated) override
    {
        if(mask!=MASK_NONE || code!=KEY_ESCAPE || (!overlayOpen() && !mFold && mGrab<0))return false;
        if(!repeated)
        {
            if(mGrab>=0)cancel();
            else if(mFold)activate(Fold);
            else turn(-1);
        }
        return true;
    }
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        const S32 i=hit(x,y);
        if(i==Orb || i==Headline || (i>=Inventory && i<=Chat) ||
           (i>=Row && i<PinRow && target(i).canPin()))
        {
            mStartX=x;mStartY=y;mGrab=i;mHeldEntry=target(i);mPressed=LLFrameTimer::getElapsedSeconds();
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        if(mPage>=0 && i<0){if(!mSheet.pointInRect(x,y))turn(-1);return true;}
        return LLPanel::handleMouseDown(x,y,mask);
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mGrab>=0)
        {
            if(mGrab!=Orb && mHeldEntry.canPin() && !hidden(mHeldEntry.kind) &&
                (std::abs(x-mStartX)+std::abs(y-mStartY)>6))mDrag=true;
            mX=x;mY=y;return true;
        }
        return LLPanel::handleHover(x,y,mask) || (mPage>=0 && mSheet.pointInRect(x,y));
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(mGrab<0)return LLPanel::handleMouseUp(x,y,mask);
        const S32 i=mGrab;
        const auto e=mHeldEntry;
        const bool dragged=mDrag,proof=mProof;
        cancel();
        if(proof){sound("close");return true;}
        if(dragged){if(mDrop.pointInRect(x,y))pin(e,mStartX,mStartY,true);return true;}
        if(hit(x,y)==i)
        {
            const AeloAppearance::ScopedWindowOrigin origin(mButtons[i]->calcScreenRect());
            activate(i);
        }
        return true;
    }
    void onMouseCaptureLost() override
    {
        mGrab=-1;mDrag=mProof=false;mHeldEntry={};LLPanel::onMouseCaptureLost();stopVoice();
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(mPage<0 || !mSheet.pointInRect(x,y))return LLPanel::handleScrollWheel(x,y,clicks);
        if(clicks!=0)activate(clicks>0?Next:Previous);
        return true;
    }
    void draw() override;
};

void Hud::paintTop()
{
    const auto& mast=mBox[Headline];
    const S32 w=mast.getWidth(),x=w>238?20:10;
    const bool compact=mTop<100;
    sheet(mast);
    {
        Press p;
        p.masthead(w,mH,mTop,F32(x+10),F32(mH-(compact?16:26)),mClock,mMotion?mHeat[Headline]:0.f,stock,ink);
    }
    type("aelo",x+26,mH-(compact?16:26),59,ink,compact?1.14f:1.55f);
    if(w>=175)mono("| TYPESET",x+87,mH-(compact?16:26),w-x-91,ink);
    const S32 y=mH-mTop/2-(compact?1:2),space=w-2*x-14;
    const auto split=mRegion.find(' ');
    const bool duo=split!=std::string::npos && !mHidden && !compact;
    const std::string first=duo?mRegion.substr(0,split):mRegion;
    const std::string rest=duo?mRegion.substr(split):"";
    const auto* bold=LLFontGL::getFontSansSerifBold();
    const auto* italic=LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::ITALIC));
    if(!italic)italic=bold;
    // Steps of type, so a growing line never asks for endless sizes.
    F32 size=1.5f+.185f*F32(ll_round(SignatureRest::unit((mTop-76)/66.f)*10.f));
    S32 lead=0;
    while(true)
    {
        lead=LLFontGL::scaledWindowFont(bold,size)->getWidth(first);
        if(lead+LLFontGL::scaledWindowFont(italic,size)->getWidth(rest)<=space || size<=1.13f)break;
        size-=.15f;
    }
    // The spot colour is printed first and never quite lines up. Pointing at
    // the headline pulls the two plates apart.
    const F32 drift=1.5f+4.f*mHeat[Headline]+(mMotion?.7f*std::sin(mClock*.9f):0.f);
    const S32 dx=ll_round(drift),dy=-ll_round(drift*.7f);
    type(first,x+dx,y+dy,space,flame%.88f,size);
    if(duo)type(rest,x+lead+dx,y+dy,space-lead,flame%.88f,size,false,italic);
    type(first,x,y,space,ink,size);
    if(duo)type(rest,x+lead,y,space-lead,ink,size,false,italic);
    if(!compact)
    {
        // A halftone corner. The roller passes and the dots swell.
        Press tint;
        const F32 roller=std::fmod(mClock,5.f)/5.f*1.8f-.4f;
        for(S32 i=0;i<22;++i)for(S32 j=0;j<9;++j)
        {
            const F32 u=1.f-(i+.5f)/22.f,v=(j+.5f)/9.f,body=u*.9f-v*.85f;
            if(body<=0.f)continue;
            const F32 press=std::exp(-30.f*(1.f-u-roller)*(1.f-u-roller));
            const F32 r=4.4f*body+2.2f*press*body;
            tint.mark(F32(w)-5.f-5.f*i-(j%2?2.5f:0.f),F32(mast.mBottom)+5.f+5.f*j,r,r,AurexaProfileDraw::mix(ink,flame,llmin(1.f,press))%.30f);
        }
    }
    if(mPlace.standing() && mMotion)
    {
        // Fresh off the press: the roller passes over the new headline.
        const F32 roll=mPlace.in(.12f,.95f);
        if(roll<1.f)
        {
            const S32 at=ll_round(F32(w+30)*roll)-15;
            if(at<w)gl_rect_2d(LLRect(llmax(0,at),mH,w,mast.mBottom),stock);
            if(at>-7 && at<w)gl_rect_2d(LLRect(llmax(0,at),mH,llmin(w,at+7),mast.mBottom),flame);
            Press spill;
            for(S32 i=0;i<26;++i)
                spill.mark(F32(at)-6.f-34.f*SignatureRest::chance(i),F32(mast.mBottom)+mTop*SignatureRest::chance(i,1),
                           9.f,9.f,flame%(.75f*(1.f-SignatureRest::chance(i,2))),65+i);
        }
    }
    const S32 jump=ll_round(mHeat[Headline]*3);
    const S32 a=w-x-6+jump,b=y+4+jump;
    gl_line_2d(a-5,b-5,a+4,b+4,ink);
    gl_line_2d(a-2,b+4,a+4,b+4,ink);gl_line_2d(a+4,b-2,a+4,b+4,ink);
    const S32 foot=mast.mBottom+(compact?14:19);
    if(w>240 && !mParcel.empty())
    {
        gl_line_2d(x,foot+14,w-x,foot+14,ink%.3f);
        type(mParcel,x,foot,w-x-130,ink,.94f,false,LLFontGL::getFontSansSerifSmall());
        mono("| "+mTime,w-120,foot,116,ink);
    }
    else mono(mTime,x,foot,w-x-3,ink);

    if(mW/2>w+(compact?48:75))
    {
        const S32 cx=mW/2,cy=mH-32,deg=(ll_round(mBearing)%360+360)%360;
        constexpr const char* points[]={"N","NE","E","SE","S","SW","W","NW"};
        const auto title=std::string(points[((deg+22)/45)%8])+" "+std::to_string(deg)+"°";
        gl_rect_2d(centered(cx,cy,88,21),cream);
        gl_rect_2d(centered(cx-35,cy,5,5),flame);
        mono(title,cx+4,cy,75,carbon,true);
        const S32 reach=llmin(110,cx-w-34);
        const S32 firstTick=S32(std::floor(mBearing/5.f));
        for(S32 i=firstTick-14;i<=firstTick+14;++i)
        {
            const S32 dx=ll_round((i*5.f-mBearing)*1.7f);
            if(std::abs(dx)>reach)continue;
            const S32 h=i%9==0?10:i%3==0?7:4;
            gl_rect_2d(LLRect(cx+dx,cy-16,cx+dx+1,cy-16-h),cream);
            if(i%9==0 && std::abs(dx)>56)
            {
                auto label=points[(i/9%8+8)%8];
                mono(label,cx+dx+1,cy-1,27,carbon,true);mono(label,cx+dx,cy,27,cream,true);
            }
        }
        for(S32 i=0;i<5;++i)gl_line_2d(cx-i,cy-29-i,cx+i,cy-29-i,flame);
    }
    const auto& orb=mBox[Orb];
    {
        Press p;
        const F32 hover=mMotion?mHeat[Orb]:0.f;
        const F32 hold=mMotion && mGrab==Orb?F32((mNow-mPressed)/proofDelay):0.f;
        p.sculpture(orb.getCenterX(),orb.getCenterY(),orb.getWidth()-22+ll_round(3.f*hover),mShape,mClock,cream,false,hover,hold);
    }
    if(mPage>=0 || mDrag)drawAllTools(mAll,false,false);
}

// Four blocks of type, each slid off its own edge of the sheet.
bool Hud::rest(bool covered,bool focused,F64 now,F32 dt)
{
    const bool here=focused && !covered;
    const bool keep=!SignatureRest::allowed() || overlayOpen() || mFold || mGrab>=0 || mArranging;
    const F32 was[]={mHead,mSide,mEdge,mFoot};
    const bool head=here && (SignatureRest::near_(mBox[Headline],mX,mY,mHead>.5f?18:4) ||
        SignatureRest::near_(mBox[Orb],mX,mY,mHead>.5f?46:10));
    const bool side=here && mX>=0 && mX<(mSide>.5f?mIndex.getWidth()+24:22) && mY<mIndex.mTop+26 && mY>mIndex.mBottom-mCase-26;
    const bool edge=here && mX>=mW-(mEdge>.5f?mDrop.getWidth()+24:20) && mY<mDrop.mTop+26 && mY>mDrop.mBottom-26;
    const bool foot=here && mY>=0 && mY<(mFoot>.5f?mFloor+26:20);
    if(mPlace.step(now,dt) && !overlayOpen())sound("arrive");
    mHead.step(head,keep || mPlace.standing(),now,dt,mMotion,1.2f);
    bool called=mSide.step(side,keep,now,dt,mMotion);
    called=mEdge.step(edge,keep,now,dt,mMotion) || called;
    called=mFoot.step(foot,keep || mVoice,now,dt,mMotion) || called;
    if(called)sound("wake");
    return was[0]!=F32(mHead) || was[1]!=F32(mSide) || was[2]!=F32(mEdge) || was[3]!=F32(mFoot);
}
// A margin note in the editor's hand, next to the word it is about.
void Hud::proofNote()
{
    if(mNote.show<.01f || mNote.id<0 || mNote.id>Settings)return;
    const char* line=SignatureRest::about(labels[mNote.id]);
    if(!line)return;
    const std::string words(line);
    const auto* font=LLFontGL::getFontSansSerifSmall();
    const S32 span=font->getWidth(words)+30;
    const auto& r=mBox[mNote.id];
    const bool foot=mNote.id>Chat;
    const S32 x=foot?llclamp(r.getCenterX()-span/2,8,llmax(8,mW-span-8)):mIndex.mRight+16;
    const S32 y=foot?mFloor+27:r.getCenterY();
    const S32 set=ll_round(F32(span)*SignatureRest::ease(mNote.show));
    gl_rect_2d(LLRect(x,y+14,x+set,y-14),stock);
    gl_rect_2d(LLRect(x,y+14,x+3,y-14),flame);
    if(!foot)for(S32 i=0;i<3;++i)gl_rect_2d(centered(x-5-i*4,y,2,2),flame);
    if(mNote.show>.6f)type(words,x+13,y,span-16,ink%mNote.show,.94f,false,font);
}

void Hud::paintIndex()
{
    const S32 w=mIndex.getWidth(),x=w>112?19:8;
    sheet(mIndex);
    if(mIndex.mTop>mBox[0].mTop)
    {
        const S32 y=mIndex.mTop-15;
        gl_rect_2d(centered(x+4,y-1,8,8),flame);
        gl_rect_2d(centered(x+6,y+1,5,5),stock);
        mono("INDEX",x+17,y,w-x-76,ink);
        const F32 contact=std::fmod(mClock*.56f,1.f)*70.f-14.f;
        for(S32 i=0;i<39;++i)
        {
            if(!((0x5dad6c9du>>(i%31))&1u))continue;
            const F32 a=Press::pressure(F32(i)-contact,7.f);
            gl_rect_2d(centered(w-52+i,y,1,10+ll_round(a*6.f)),AurexaProfileDraw::mix(ink,flame,a));
        }
    }
    for(S32 i=0;i<=Chat;++i)
    {
        const auto& r=mBox[i];const S32 y=r.getCenterY();
        const bool selected=mPage==i;
        const F32 a=selected?1.f:mHeat[i];
        const LLColor4 c=selected?stock:ink;
        if(selected)gl_rect_2d(r,ink);
        else
        {
            gl_line_2d(x,r.mTop,w-12,r.mTop,ink%.35f);
            if(a>.01f)gl_rect_2d(r,ink%(.115f*a));
        }
        if(a>.02f)
        {
            const S32 tip=ll_round(F32(w)*a);
            gl_rect_2d(LLRect(0,r.mBottom+2,tip,r.mBottom),flame);
            gl_rect_2d(centered(2,y,4,ll_round(F32(r.getHeight())*a)),flame);
        }
        if(w>112)mono("0"+std::to_string(i+1),x,y+3,22,c%.82f);
        const S32 tx=x+(w>112?25:0);
        type(labels[i],tx,y,w-tx-5,c,w>=165?1.52f:w>112?1.28f:1.f);
        if(i==Chat && mUnread)
        {
            const auto badge=centered(w-19,y,29,17);
            gl_rect_2d(badge,flame);
            type(mUnread>99?"99+":std::to_string(mUnread),badge.getCenterX(),y,27,carbon,.86f,true);
        }
    }
}

void Hud::paintMargin()
{
    const bool hot=mDrop.pointInRect(mX,mY);
    if(mDrag)
    {
        gl_rect_2d(mDrop,hot?ink:stock);
        gl_rect_2d(LLRect(mDrop.mLeft,mDrop.mTop,mDrop.mLeft+3,mDrop.mBottom),flame);
    }
    const auto& label=mBox[Margin];
    const S32 y=label.getCenterY();
    if(!mDrag)
    {
        const S32 left=mW-112;
        gl_rect_2d(LLRect(left,y+12,mW,y-12),stock);
        mono("MARGIN",left+10,y,66,ink);
        gl_rect_2d(centered(mW-12,y,24,24),flame);
        Press press;
        const F32 a=mHeat[Margin]*F_PI_BY_TWO;
        press.mark(F32(mW-12),F32(y),12.f,2.f,carbon,0,a);
        press.mark(F32(mW-12),F32(y),2.f,12.f,carbon,0,a);
    }
    else mono("DROP TO PIN",mW-58,y,108,hot?stock:ink,true);
    if(mDrag)return;
    for(S32 i=0;i<S32(mPins.size());++i)
    {
        const auto& r=mBox[Ticket+i];if(r.isEmpty())continue;
        const auto& end=mBox[Remove+i];
        const F32 pull=mHeat[Ticket+i];
        const bool over=pull>.45f;
        const LLColor4 c=over?stock:ink,bg=over?ink:stock;
        gl_rect_2d(r,bg);gl_rect_2d(end,mHeat[Remove+i]>.4f?flame:bg);
        for(S32 j=0;j<5;++j)
        {
            const S32 left=r.mLeft-5+j-ll_round((5.f-F32(j))*pull);
            gl_rect_2d(LLRect(left,r.mTop-j*3,r.mLeft,r.mTop-j*3-3),bg);
            gl_rect_2d(LLRect(left,r.mBottom+j*3+3,r.mLeft,r.mBottom+j*3),bg);
        }
        const auto& e=mPins[i];
        const S32 cy=r.getCenterY();
        mono(e.kind==Friend?"@":e.kind==Location || e.kind==Landmark?"/":"#",r.mLeft+6,cy,14,c);
        type(hidden(e.kind)?"Hidden":e.title,r.mLeft+21,cy,r.getWidth()-25,c);
        for(S32 j=end.mBottom+2;j<end.mTop;j+=4)gl_line_2d(end.mLeft,j,end.mLeft,j+1,c%.5f);
        AeloRPDraw::icon(Icon::Close,centered(end.getCenterX(),cy,12,12),mHeat[Remove+i]>.4f?carbon:c);
    }
}

void Hud::paintFooter()
{
    gl_rect_2d(LLRect(0,mFloor,mW,0),stock);
    const S32 y=mFloor/2;
    {
        Press p;
        if(mRise>0)p.tide(mW,mFloor,mRise,mClock,mRollerX,mTide,stock,ink,mRibbon);
        const F32 roll=std::fmod(mClock*4.f,16.f)-3.f;
        for(S32 i=0;i<10;++i)
        {
            const F32 imprint=Press::pressure(F32(i)-roll,2.8f);
            const auto pigment=AurexaProfileDraw::mix(ink,flame,imprint);
            for(S32 k=0;k<9;++k)
            {
                const F32 a=F32(k)*.625f+.17f*F32(i)+mClock*1.55f;
                p.mark((mW<610?19.f:34.f)+2.65f*F32(k-4)+F32(i-5)*.7f,F32(y)+2.3f*(F32(i)-4.5f)+
                    2.6f*std::sin(a),3.4f,1.f+.7f*imprint,pigment,0,.42f*std::cos(a));
            }
        }
    }
    const S32 name=mBox[Profile].getWidth();
    if(name>50)
    {
        type(mName,56,y+8,name-60,ink,1.03f);
        mono(mBalance,56,y-10,name-60,ink);
    }
    constexpr Icon icons[]={Icon::Photo,Icon::Sky,Icon::Voice,Icon::Search,Icon::Bell,Icon::Settings};
    for(S32 i=Photo;i<=Settings;++i)
    {
        const auto& r=mBox[i];const S32 w=r.getWidth();
        const F32 heat=i==mPage?1.f:mHeat[i];
        const LLColor4 c=i==mPage?stock:ink;
        if(i==mPage)gl_rect_2d(r,ink);
        else if(heat>.01f)gl_rect_2d(r,ink%(.115f*heat));
        if(heat>.01f)
            gl_rect_2d(LLRect(r.mLeft,r.mBottom+2,r.mLeft+ll_round(F32(w)*heat),r.mBottom),flame);
        const bool caption=w>=83;
        const S32 cx=r.getCenterX()-(caption?(i==Settings?28:21):0);
        const S32 size=llmin(w-4,18+ll_round(2.f*heat));
        if(i==Voice && mVoice)
        {
            for(S32 j=-2;j<=2;++j)
                gl_rect_2d(centered(cx+3*j,y,2,10+ll_round(6*std::sin(mClock*14+j))),flame);
        }
        else AeloRPDraw::icon(icons[i-Photo],centered(cx,y,size,size),c);
        if(caption)type(labels[i],cx+14,y,r.mRight-cx-15,c,.98f);
    }
    for(S32 i=Paper;i<=Carbon;++i)
    {
        const auto& r=mBox[i];if(r.isEmpty())continue;
        const LLColor4 bg=i==Paper?cream:carbon,fg=i==Paper?carbon:cream;
        gl_rect_2d(r,ink%.58f);auto inner=r;inner.stretch(-1);gl_rect_2d(inner,bg);
        const bool active=(i==Paper)==AeloAppearance::typesetPaper;
        AurexaProfileDraw::ellipse(centered(r.mLeft+13,y,11,11),fg);
        if(active)AurexaProfileDraw::ellipse(centered(r.mLeft+13,y,7,7),flame);
        type(labels[i],r.mLeft+22,y,r.getWidth()-23,fg,.91f);
        const F32 heat=active?1.f:mHeat[i];
        if(heat>.01f)gl_rect_2d(LLRect(r.mLeft,y-16,r.mLeft+ll_round(F32(r.getWidth())*heat),y-18),flame);
    }
    AeloRPDraw::icon(Icon::Minimize,centered(mBox[Fold].getCenterX(),y,17,17),ink);
}

void Hud::paintPage()
{
    const S32 x=mSheet.mLeft+14,y=mSheet.mTop,w=mSheet.getWidth()-28;
    LLRect shadow=mSheet;shadow.translate(4,-4);
    gl_rect_2d(shadow,carbon%.6f);gl_rect_2d(mSheet,stock);
    const F32 registration=WildCard::smooth(mOpen);
    const S32 head=x-14+ll_round(F32(w+28)*registration);
    gl_rect_2d(LLRect(x-14,y,head,y-3),flame);
    if(mOpen<1.f)gl_rect_2d(LLRect(llmax(x-14,head-9),y,head,y-6),ink);
    mono(mPage==Margin?"MARGIN / "+std::to_string(mPins.size())+" OF 4":
        mPage==Settings?"TYPESET / EDITION":"TYPESET / INDEX 0"+std::to_string(mPage+1),x,y-21,w-98,ink);
    gl_line_2d(x,y-41,x+w,y-41,ink%.62f);
    const auto small=[&](S32 i,const std::string& title,bool selected=false)
    {
        const auto& r=mBox[i];if(r.isEmpty())return;
        const bool reverse=mHeat[i]>.43f || selected;
        gl_rect_2d(r,reverse?ink:ink%.11f);
        type(title,r.getCenterX(),r.getCenterY(),r.getWidth()-3,reverse?stock:ink,.91f,true);
    };
    small(Close,"×");
    small(PinTitle,slot(target(mPage))<0?"+ Pin":"Unpin",slot(target(mPage))>=0);
    const auto& main=mBox[Main];
    const S32 my=main.getCenterY();
    const auto name=mPage==Settings?"Preferences":mPage==Margin?"Done":labels[mPage];
    type(name,x,my,w-81,ink,mPage==Settings?1.68f:2.05f);
    if(mHeat[Main]>.01f)gl_rect_2d(LLRect(x,my-18,x+ll_round(100.f*mHeat[Main]),my-20),flame);
    // Each chapter is stamped with its own pictogram, overprinted in red.
    constexpr Icon stamps[]={Icon::Folder,Icon::Outfit,Icon::People,Icon::Map,Icon::Chat};
    const auto symbol=mPage<=Chat?stamps[mPage]:mPage==Margin?Icon::Pin:Icon::Settings;
    const S32 strike=ll_round(4.f*std::sin(F_PI*registration));
    const auto stamp=centered(x+w-47,my,30+strike,30+strike);
    AeloRPDraw::icon(symbol,stamp,ink%.55f);
    const S32 gap=ll_round(3.f+8.f*(1.f-registration)-2.f*mHeat[Main]);
    AeloRPDraw::icon(symbol,centered(stamp.getCenterX()-gap,my-2,30+strike,30+strike),flame);
    AeloRPDraw::icon(Icon::Forward,centered(x+w-10+ll_round(3.f*mHeat[Main]),my,16,16),ink);
    if(mItems.empty())type(mPage==People?"No friends online":mPage==Chat?"No open conversations":"No quick links yet",
                          x,my-55,w,ink%.8f);
    for(S32 i=0;i<mLines && i+mFirst<S32(mItems.size());++i)
    {
        const auto& e=mItems[mFirst+i];
        const auto& r=mBox[Row+i];
        const F32 a=WildCard::smooth(1.4f*mOpen-.12f*i);
        const S32 cy=r.getCenterY();
        const bool show= !hidden(e.kind);
        const auto c=ink%(.52f+.48f*a);
        const S32 edge=x+ll_round(F32(w)*a);
        gl_line_2d(x,r.mTop,edge,r.mTop,ink%.32f);
        if(a>0.f && a<1.f)gl_rect_2d(LLRect(llmax(x,edge-10),r.mTop+1,edge,r.mTop-1),flame);
        const F32 heat=mHeat[Row+i];
        if(heat>.02f)
        {
            gl_rect_2d(r,ink%(.1f*heat));
            gl_rect_2d(centered(x-7,cy,3,ll_round(F32(r.getHeight()-5)*heat)),flame);
        }
        type(show?e.title:"Hidden",x+3,cy+7,r.mRight-x-6,c,1.05f);
        mono(show?e.sub:"",x+3,cy-9,r.mRight-x-6,c%.8f);
        const bool pinned=slot(e)>=0;
        small(PinRow+i,pinned?"Unpin":"+ Pin",pinned);
    }
    const S32 by=mSheet.mBottom+20;
    gl_line_2d(x,by+20,x+w,by+20,ink%.6f);
    const bool paged=S32(mItems.size())>mLines;
    mono(paged?"Page "+std::to_string(mFirst/mLines+1)+" / "+std::to_string((S32(mItems.size())+mLines-1)/mLines):
        "Drag to the margin or choose Pin",x,by,w-(paged?76:0),ink);
    small(Previous,"<");small(Next,">");
}

void Hud::draw()
{
    if(!owner() || mW<1 || mH<1)return;
    LLPanel::draw();
    if(mProof)
    {
        gl_rect_2d(getLocalRect(),stock);
        const S32 d=llmax(1,llmin(llmin(mW,mH)*3/4,mH-106));
        {
            Press p;p.sculpture(mW/2,mH/2+16,d,mShape,mClock,ink,true,0.f,0.f);
        }
        mono("TYPESET     /     RELEASE TO RETURN",mW/2,26,mW-16,ink,true);
        return;
    }
    if(mFold)
    {
        auto r=mBox[Fold];
        gl_rect_2d(r,stock);type("Unfold HUD",r.getCenterX(),r.getCenterY(),116,ink,1.f,true);return;
    }
    const auto slide=[&](S32 block,void (Hud::*paint)())
    {
        const auto by=slid(block);
        const AurexaProfileDraw::Placed place(F32(by.mX),F32(by.mY),0.f);
        (this->*paint)();
    };
    slide(Photo,&Hud::paintFooter);
    paintTop();
    if(mSide>.01f || overlayOpen())slide(Inventory,&Hud::paintIndex);
    else gl_rect_2d(LLRect(0,mIndex.mTop,11,mIndex.mBottom),stock);
    slide(Margin,&Hud::paintMargin);
    if(!overlayOpen())proofNote();
    if(mPage>=0 && !mDrag)paintPage();
    if(mDrag)
    {
        const S32 x=llclamp(mX,83,llmax(83,mW-83)),y=llclamp(mY,26,mH-26);
        gl_rect_2d(centered(x,y,164,32),stock);
        type(hidden(mHeldEntry.kind)?"Hidden":mHeldEntry.title,x,y,156,ink,1.f,true);
    }
    if(mMotion && mClock-mFlight.start<.47f)
    {
        Press press;
        for(S32 i=0;i<mFlight.letters;++i)
        {
            const F32 t=WildCard::smooth((mClock-mFlight.start)*3.25f-.026f*i);
            const F32 arc=4.f*t*(1.f-t);
            press.mark(mFlight.x+(mFlight.tx-mFlight.x)*t,mFlight.y+(mFlight.ty-mFlight.y)*t+
                arc*(F32(hashCell(i,3)%100)-20.f),14,14,(i%3?cream:flame)%arc,65+i,t*F_PI);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        if(!mButtons[i]->getVisible() || !mButtons[i]->hasFocus())continue;
        const auto& r=mBox[i];gl_rect_2d(LLRect(r.mLeft,r.mBottom+2,r.mRight,r.mBottom),flame);
    }
    if(mNow<mHintUntil && !mDrag)
    {
        const S32 span=llmin(260,mW-12),y=mFloor+23;
        gl_rect_2d(centered(mW/2,y,span,32),ink);
        type(mHint,mW/2,y,span-8,stock,1.f,true);
    }
}
} // namespace Typeset
