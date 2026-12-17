/** Sidekick's projected tools. SPDX-License-Identifier: LGPL-2.1-only */
#include "llrptopbar.h"
#include "indra_constants.h"
#include "llaurexaaudio.h"
#include "llaelosidekickcollection.h"
#include "llremoteparcelrequest.h"
#include <memory>

// One transparent floater follows the companion. The five tools share native
// focus and capture, but the only painted surface is the projection itself.
class LLFloaterAeloSidekick::Projection final : public LLPanel
{
    using Entry = AeloSidekickCollection::Entry;
    using Icon = AeloIcons::Icon;
    using Point = LLVector2;
    using Rig = AeloSidekickArt::Flight::Rig;
    using Paint = AeloSidekickArt::Flight::Paint;
    static constexpr S32 maxChoices=8;
    enum Button { Exit, Previous, Next, Primary, Heart, Library, Extra, Smaller, Larger, Postcard,
                  BrowseSlides, FirstChoice, Count=FirstChoice+maxChoices };
    enum Page { Places, Looks, Friends, Camera, Settings };
    struct Studio { const char* title; const char* key; Icon icon; };
    static constexpr std::array<Studio,5> cameras{{
        {"Camera", "camera", Icon::Photo}, {"Lighting", "lighting", Icon::Sky},
        {"Poses", "posing", Icon::Pose}, {"Effects", "effects", Icon::Sparkles},
        {"Shared shoot", "photo_session", Icon::PhotoSession}
    }};
    static constexpr std::array<const char*,3> finishes{{"porcelain","blush","midnight"}};
    static constexpr std::array<const char*,4> lights{{"mint","gold","rose","violet"}};
    LLFloaterAeloSidekick& mOwner;
    std::array<LLButton*,Count> mButtons{};
    Page mPage = Places;
    S32 mIndex = 0;
    S32 mChoice = -1, mPageStart = 0; // highlighted list entry and first displayed row
    bool mFocusChoice = false;
    std::vector<Entry> mSlides;
    std::vector<LLUUID> mAssets, mPins;
    LLUUID mAccount, mConfirm;
    F64 mConfirmUntil=0., mRefresh=0., mChanged=0., mHintUntil=0., mOpened=0., mFrame=0.;
    AeloSidekickArt::Flight::Life mMirror; // the one on the Sidekick page
    std::string mHint;
    bool mRestricted=false;

    static F64 clockTime() { return LLFrameTimer::getElapsedSeconds(); }

    // A resident explicitly asks for a picture. Prefer the inventory thumbnail,
    // then use the same parcel capability as Places. Each request owns a fresh
    // weak observer handle so late replies cannot paint a different slide.
    struct Picture final : LLRemoteParcelInfoObserver
    {
        LLUUID account=gAgentID, region, asset, parcel, picture;
        F64 deadline=clockTime()+12.;
        bool sent=false, failed=false, ready=false;
        U8 flags=0;

        explicit Picture(const LLViewerInventoryItem& item) :
            region(gAgent.getRegion()->getRegionID()),asset(item.getAssetUUID()),picture(item.getThumbnailUUID())
        {
            if (picture.isNull()) gLandmarkList.getAsset(asset);
        }
        ~Picture() override
        {
            if (parcel.notNull() && LLRemoteParcelInfoProcessor::instanceExists())
                LLRemoteParcelInfoProcessor::getInstance()->removeObserver(parcel,this);
        }
        bool valid() const
        {
            return account==gAgentID && gAgent.getRegion() && gAgent.getRegion()->getRegionID()==region &&
                gAgent.getTeleportState()==LLAgent::TELEPORT_NONE && !AurexaRLV::blocked("showloc") &&
                !AurexaRLV::blocked("showinv") && !AurexaRLV::blocked("showworldmap") &&
                ((flags&2) ? gAgent.canAccessAdult() && gAgent.prefersAdult() :
                 !(flags&1) || (gAgent.canAccessMature() && gAgent.prefersMature()));
        }
        void setParcelID(const LLUUID& id) override
        {
            if (id.isNull() || !valid() || clockTime()>=deadline) { failed=true; return; }
            parcel=id;
            auto* processor=LLRemoteParcelInfoProcessor::getInstance();
            processor->addObserver(parcel,this);
            processor->sendParcelInfoRequest(parcel);
        }
        void setErrorStatus(S32,const std::string&) override { failed=true; }
        void processParcelInfo(const LLParcelData& data) override
        {
            if (data.parcel_id!=parcel) return;
            flags=data.flags;
            if (!valid() || data.snapshot_id.isNull()) { failed=true; return; }
            picture=data.snapshot_id;
        }
        LLViewerFetchedTexture* texture()
        {
            if (failed || (!ready && clockTime()>=deadline) || !valid()) { failed=true; return nullptr; }
            if (picture.isNull())
            {
                if (sent || !gLandmarkList.assetExists(asset)) return nullptr;
                auto* mark=gLandmarkList.getAsset(asset);
                if (!mark) { failed=true; return nullptr; }
                LLUUID id;
                LLVector3d global;
                if (!mark->getGlobalPos(global)) return nullptr;
                mark->getRegionID(id);
                const LLVector3 local(F32(std::fmod(global.mdV[VX],F64(REGION_WIDTH_METERS))),
                                      F32(std::fmod(global.mdV[VY],F64(REGION_WIDTH_METERS))),F32(global.mdV[VZ]));
                sent=true;
                const auto url=gAgent.getRegion()->getCapability("RemoteParcelRequest");
                if (!LLRemoteParcelInfoProcessor::getInstance()->requestRegionParcelInfo(
                        url,id,local,global,getObserverHandle())) failed=true;
                return nullptr;
            }
            auto* image=LLViewerTextureManager::getFetchedTexture(picture,FTT_DEFAULT,MIPMAP_YES,LLGLTexture::BOOST_UI);
            if (!image || image->isMissingAsset()) { failed=true; return nullptr; }
            image->addTextureStats(384.f*256.f);
            if (!image->hasGLTexture() || image->getDiscardLevel()<0 ||
                image->getFullWidth()<=0 || image->getFullHeight()<=0) return nullptr;
            ready=true;
            return image;
        }
    };
    std::unique_ptr<Picture> mPicture;
    static LLColor4 rgb(U32 c) { return AeloAppearance::rgb(c); }
    static LLRect box(S32 x,S32 y,S32 w,S32 h)
    {
        return LLRect(x-w/2,y-h/2+h,x-w/2+w,y-h/2);
    }
    bool restricted() const
    {
        if (mPage==Places) return AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv");
        if (mPage==Looks) return AurexaRLV::blocked("showinv");
        return mPage==Friends && AurexaRLV::blocked("shownames");
    }
    bool pinned(const LLUUID& id) const
    {
        return std::find(mPins.begin(),mPins.end(),id)!=mPins.end();
    }
    static bool landmark(const LLViewerInventoryItem* item)
    {
        return item && !item->getIsLinkType() && item->getType()==LLAssetType::AT_LANDMARK &&
            item->getAssetUUID().notNull();
    }
    static bool available(const LLViewerInventoryItem* item)
    {
        if (!landmark(item)) return false;
        const auto trash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
        return trash.isNull() || !gInventory.isObjectDescendentOf(item->getUUID(),trash);
    }
    void landmarks()
    {
        mAssets.clear();
        mPins.clear();
        if (!gInventory.isInventoryUsable()) return;
        const auto add=[&](const LLViewerInventoryItem* item)
        {
            if (!landmark(item) || mSlides.size()>=40) return;
            const auto asset=item->getAssetUUID();
            if (std::find(mAssets.begin(),mAssets.end(),asset)!=mAssets.end()) return;
            mAssets.push_back(asset);
            mSlides.push_back({item->getUUID(),item->getName()});
        };
        const LLSD saved=gSavedPerAccountSettings.getLLSD("AeloSidekickPlaces");
        if (saved.isArray()) for (auto it=saved.beginArray();it!=saved.endArray() && mPins.size()<40;++it)
        {
            const auto id=it->asUUID();
            if (id.isNull() || pinned(id)) continue;
            auto* item=gInventory.getItem(id);
            // Unfetched items remain pinned while inventory is warming up.
            if (item && !available(item)) continue;
            mPins.push_back(id);
            add(item);
        }
        // A short carousel, never a recursive search through the entire account.
        for (const auto kind : {LLFolderType::FT_FAVORITE, LLFolderType::FT_LANDMARK})
        {
            std::vector<LLUUID> folders{gInventory.findCategoryUUIDForType(kind)};
            for (size_t i=0; i<folders.size() && mSlides.size()<40; ++i)
            {
                if (folders[i].isNull()) continue;
                LLInventoryModel::cat_array_t* subs=nullptr;
                LLInventoryModel::item_array_t* items=nullptr;
                gInventory.getDirectDescendentsOf(folders[i],subs,items);
                if (subs) for (const auto& sub:*subs)
                    if (sub && folders.size()<128) folders.push_back(sub->getUUID());
                if (items) for (const auto& item:*items)
                {
                    add(item);
                    if (mSlides.size()>=40) break;
                }
            }
        }
    }
    void clearAction()
    {
        mPicture.reset();
        mConfirm.setNull();
        mChanged=clockTime();
        mHintUntil=0.;
    }
    void refresh()
    {
        const auto id=mSlides.empty() ? LLUUID::null : mSlides[mIndex].id;
        const auto choice=mChoice<0 ? LLUUID::null : mSlides[mChoice].id;
        mRestricted=restricted();
        mSlides.clear();
        mIndex=0;
        mRefresh=clockTime()+3.;
        if (!mRestricted)
        {
            if (mPage==Places) landmarks();
            else if (mPage==Looks) mSlides=AeloSidekickCollection::outfits();
            else if (mPage==Friends) mSlides=AeloSidekickCollection::friendsOnline();
        }
        if (mChoice>=0)
        {
            if (mSlides.size()<2) setPicker(-1);
            else
            {
                // A friend can sign on or off while the list is open.
                const S32 oldRow=mChoice-mPageStart;
                if (oldRow>=0 && oldRow<maxChoices && mButtons[FirstChoice+oldRow]->hasFocus())
                    mFocusChoice=true;
                mChoice=llmin(mChoice,S32(mSlides.size())-1);
                for (S32 i=0;i<S32(mSlides.size());++i)
                    if (mSlides[i].id==choice) { mChoice=i; break; }
            }
        }
        for (S32 i=0; i<S32(mSlides.size()); ++i)
            if (mSlides[i].id==id) { mIndex=i; return; }
        if (id.notNull()) clearAction();
    }
    S32 count() const
    {
        return mPage==Camera ? S32(cameras.size()) : mPage==Settings ? 3 : S32(mSlides.size());
    }
    bool confirming() const
    {
        return mPage==Places && !mSlides.empty() && mSlides[mIndex].id==mConfirm && clockTime()<mConfirmUntil;
    }
    void hint(const std::string& message)
    {
        mConfirm.setNull();
        mHint=message;
        mHintUntil=clockTime()+2.6;
    }
    void open(const std::string& name,const LLSD& key=LLSD())
    {
        mOwner.setVisible(false);
        RPTopBar::launchSidekickWindow(name,key);
    }
    void travel(const Entry& entry)
    {
        const auto asset=mAssets[mIndex];
        auto* item=gInventory.getItem(entry.id);
        if (!gInventory.isInventoryUsable() || !available(item) || item->getAssetUUID()!=asset ||
            item->getName()!=entry.name || !gAgent.getRegion() ||
            gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE || AurexaRLV::blocked("tplm"))
            return hint("Teleport unavailable");
        if (!confirming())
        {
            mConfirm=entry.id;
            mConfirmUntil=clockTime()+5.;
            gLandmarkList.getAsset(asset);
            return;
        }
        clearAction();
        mOwner.setVisible(false);
        AeloSidekickArt::Flight::companion().loop();
        AurexaAudio::playSignature("travel");
        gAgent.teleportViaLandmark(asset);
    }
    void pin(const LLUUID& id)
    {
        const bool remove=pinned(id);
        if (!remove && !available(gInventory.getItem(id))) return hint("Landmark unavailable");
        if (!remove && mPins.size()>=40) return hint("Unpin a place first");
        LLSD saved=LLSD::emptyArray();
        if (!remove) saved.append(id);
        for (const auto& old:mPins) if (old!=id) saved.append(old);
        gSavedPerAccountSettings.setLLSD("AeloSidekickPlaces",saved);
        refresh();
        hint(remove ? "Removed from pins" : "Pinned to Sidekick");
    }
    template<size_t N> void cycle(const char* key,const std::array<const char*,N>& choices)
    {
        const auto value=gSavedSettings.getString(key);
        const auto pos=std::find(choices.begin(),choices.end(),value);
        gSavedSettings.setString(key,choices[pos==choices.end()?0:(pos-choices.begin()+1)%N]);
        mMirror.poke();
        clearAction();
    }
    S32 choiceBottom() const
    {
        // Keep all list rows above the preview action strip, even on a double click.
        const auto& r=getRect();
        return r.getWidth()<350 || r.getHeight()<340 ? 82 : 98;
    }
    S32 choiceRows() const
    {
        return llclamp((getRect().getHeight()-40-choiceBottom())/36,2,maxChoices);
    }
    void setPicker(S32 index)
    {
        clearAction(); // also cancel a pending teleport or place photo
        mChoice=index;
        mFocusChoice=index>=0;
        if (hasFocus() && mButtons[BrowseSlides]->getVisible()) mButtons[BrowseSlides]->setFocus(true);
        for (S32 i=Previous;i<Count;++i)
            if (i!=BrowseSlides) mButtons[i]->setVisible(false);
    }
    void activate(S32 button)
    {
        if (button==Exit || gAgentID!=mAccount || restricted()) { mOwner.setVisible(false); return; }
        if (button==BrowseSlides && mSlides.size()>1) return setPicker(mChoice<0 ? mIndex : -1);
        if (button==Previous || button==Next) return step(button==Previous?-1:1);
        if (mChoice>=0)
        {
            if (button<FirstChoice || !mButtons[button]->getVisible()) return;
            const S32 row=mPageStart+button-FirstChoice;
            if (row<S32(mSlides.size())) mIndex=row;
            return setPicker(-1);
        }
        if (button>=BrowseSlides) return;
        if (mPage==Settings)
        {
            if (button==Library) return open("aelo_settings");
            if (button==Extra)
            {
                gSavedSettings.setF32("AeloSidekickX",-1.f);
                gSavedSettings.setF32("AeloSidekickY",-1.f);
                gSavedSettings.setF32("AeloSidekickSize",1.f);
                return;
            }
            if (button==Smaller || button==Larger)
            {
                const F32 scale=gSavedSettings.getF32("AeloSidekickSize");
                gSavedSettings.setF32("AeloSidekickSize",llclamp(scale+(button==Smaller?-.1f:.1f),.7f,1.4f));
                return;
            }
            if (mIndex==2)
            {
                gSavedSettings.setBOOL("AeloSidekickTalk",!gSavedSettings.getBOOL("AeloSidekickTalk"));
                mMirror.poke();
                return clearAction();
            }
            if (mIndex==0) cycle("AeloSidekickShell",finishes);
            else cycle("AeloSidekickGlow",lights);
            return;
        }
        if (mPage==Camera) return open("aelo_photo_studio",LLSD(cameras[mIndex].key));
        if (button==Extra)
        {
            if (mPage==Friends) return open("im_container",LLSD().with("aelo_tab","all"));
            if (mPage==Looks) return open("aelo_search_everything");
            if (!AurexaRLV::blocked("showworldmap")) return open("world_map");
            return hint("Map unavailable");
        }
        if (button==Library || mSlides.empty())
            return open(mPage==Places?"places":mPage==Looks?"aelo_inventory_flow":"aelo_people");
        const auto entry=mSlides[mIndex];
        if (button==Postcard && mPage==Places)
        {
            const bool back=bool(mPicture);
            clearAction();
            if (back) return;
            auto* item=gInventory.getItem(entry.id);
            if (!gAgent.getRegion() || !available(item) || item->getAssetUUID()!=mAssets[mIndex] ||
                AurexaRLV::blocked("showworldmap")) return hint("Photo unavailable");
            mPicture=std::make_unique<Picture>(*item);
            return;
        }
        if (button==Heart && mPage==Places) return pin(entry.id);
        if (mPage==Places) return travel(entry);
        if (mPage==Looks ? AeloSidekickCollection::wear(entry) : AeloSidekickCollection::message(entry))
            mOwner.setVisible(false);
        else hint(mPage==Looks?"Outfit unavailable":"Friend unavailable");
    }

public:
    explicit Projection(LLFloaterAeloSidekick& owner) : LLPanel(LLPanel::Params()),mOwner(owner)
    {
        setName("sidekick_projection");
        setMouseOpaque(true);
        const char* names[FirstChoice]={"Close projection","Previous","Next","Open","Pin to Sidekick",
            "Full tool","More","Shrink companion","Enlarge companion","Place photo","Browse"};
        for (S32 i=0;i<Count;++i)
        {
            LLButton::Params params;
            const std::string name=i<FirstChoice ? names[i] : "Preview "+std::to_string(i-FirstChoice+1);
            params.name(name); params.label(name); params.tool_tip(name);
            params.tab_stop(true); params.hover_hand_cursor(true);
            auto* button=LLUICtrlFactory::create<LLButton>(params);
            mButtons[i]=button;
            addChild(button);
            button->setVisible(false);
            button->setClickedCallback([this,i](LLUICtrl*,const LLSD&){ activate(i); });
        }
    }
    void onVisibilityChange(bool visible) override
    {
        if (!visible) mPicture.reset();
        else mOpened=clockTime();
        LLPanel::onVisibilityChange(visible);
    }
    void selectPage(const std::string& key)
    {
        mPage=key=="bag"?Looks:key=="people"?Friends:key=="camera"?Camera:key=="settings"?Settings:Places;
        mAccount=gAgentID;
        mChoice=-1;
        mFocusChoice=false;
        mSlides.clear();
        for (auto* button:mButtons) button->setVisible(false);
        clearAction();
        refresh();
        follow();
    }
    void step(S32 direction)
    {
        const S32 n=count();
        if (n<=1) return;
        if (mChoice>=0)
        {
            const S32 rows=choiceRows(), pages=(n+rows-1)/rows;
            const S32 page=(mChoice/rows+pages+direction)%pages;
            mChoice=llmin(page*rows+mChoice%rows,n-1);
            mFocusChoice=true;
            return;
        }
        mIndex=(mIndex+n+direction)%n;
        AurexaAudio::playSignature("slide");
        clearAction();
    }
    bool pickerKey(KEY key,MASK mask)
    {
        if (mask!=MASK_NONE || mChoice<0) return false;
        if (key==KEY_ESCAPE) { setPicker(-1); return true; }
        if (key==KEY_PAGE_UP || key==KEY_PAGE_DOWN) { step(key==KEY_PAGE_UP?-1:1); return true; }
        if (key==KEY_UP || key==KEY_DOWN) mChoice=llclamp(mChoice+(key==KEY_UP?-1:1),0,count()-1);
        else if (key==KEY_HOME || key==KEY_END) mChoice=key==KEY_HOME?0:count()-1;
        else return false;
        mFocusChoice=true;
        return true;
    }
    bool handleKeyHere(KEY key,MASK mask) override
    {
        // LLPanel normally consumes Escape before it reaches the floater.
        return pickerKey(key,mask) || LLPanel::handleKeyHere(key,mask);
    }
    void follow()
    {
        auto* parent=mOwner.getParent();
        const auto screen=RPTopBar::sidekickAnchor();
        if (!parent || screen.isEmpty()) return;
        LLRect bot;
        parent->screenRectToLocal(screen,&bot);
        const S32 w=parent->getRect().getWidth(), h=parent->getRect().getHeight();
        const bool left=bot.getCenterX()<w/2;
        const S32 room=left?w-bot.mRight:bot.mLeft;
        const S32 gap=llclamp((room-320)/6,6,78);
        const S32 width=llmin(w-8,llclamp(room-gap-8,248,552));
        const S32 height=llmin(h-8,llclamp(h-130,232,462));
        if (width<=0 || height<=0) return;
        const S32 x=llclamp(left?bot.mRight+gap:bot.mLeft-gap-width,4,w-width-4);
        const S32 bottom=llmin(60,(h-height)/2);
        const S32 top=llmax(bottom,h-height-72);
        const S32 y=llclamp(bot.getCenterY()-height/4,bottom,top);
        if (mOwner.getRect().getWidth()!=width || mOwner.getRect().getHeight()!=height)
            mOwner.reshape(width,height);
        if (mOwner.getRect().mLeft!=x || mOwner.getRect().mBottom!=y) mOwner.setOrigin(x,y);
        if (getRect()!=mOwner.getLocalRect()) setShape(mOwner.getLocalRect());
    }

private:
    static Rig frame(S32 x,S32 y,F32 scale=1.f)
    {
        Rig rig(LLRect(0,320,320,0),0.f);
        rig.centre=Point(F32(x),F32(y));
        rig.right=Point(scale,0.f);
        rig.up=Point(0.f,scale);
        rig.scale=scale;
        return rig;
    }
    static void label(const std::string& text,S32 x,S32 y,S32 width,S32 size,const LLColor4& ink,bool shade=false)
    {
        const auto* base=LLFontGL::getFontSansSerifBold();
        const auto* font=LLFontGL::scaledWindowFont(base,F32(size)/llmax(1,base->getLineHeight()));
        font->renderUTF8(text,0,F32(x),F32(y),ink,LLFontGL::HCENTER,LLFontGL::VCENTER,
            LLFontGL::NORMAL,shade?LLFontGL::DROP_SHADOW_SOFT:LLFontGL::NO_SHADOW,S32_MAX,llmax(1,width),nullptr,true);
    }
    static void capsule(const LLRect& r,const LLColor4& top,const LLColor4& bottom)
    {
        AurexaProfileDraw::rounded(r,r.getHeight()*.5f,top,bottom);
    }
    bool place(Button id,const LLRect& r,const std::string& title)
    {
        auto* key=mButtons[id];
        if (key->getRect()!=r) key->setShape(r);
        if (!key->getVisible()) key->setVisible(true);
        if (key->getLabelUnselected()!=title) { key->setLabel(title); key->setToolTip(title); }
        return key->hasFocus() || key->hasMouseCapture() || AeloRPDraw::hovered(this,key);
    }
    void outline(Button id,Icon icon,S32 x,S32 y,S32 d,const std::string& title)
    {
        const auto rect=box(x,y,d,d);
        const bool hot=place(id,rect,title);
        bool glass=false;
        {
            using namespace AeloSidekickArt::Flight;
            const Parts parts;
            glass=parts.ready;
            const F32 wide=F32(d)*(mButtons[id]->hasMouseCapture()?.94f:1.f);
            if (glass) parts.disc(Point(F32(x),F32(y)),wide,hot?Kit::glassLit:Kit::glass);
        }
        if (!glass)
        {
            const auto edge=hot?AeloSidekickArt::glow():LLColor4::white;
            capsule(rect,edge,edge);
            const auto face=hot?rgb(0x16465e):rgb(0x223947);
            capsule(box(x,y,d-4,d-4),face,face);
        }
        const S32 glyph=glass?ll_round(d*.48f):d*2/3;
        AeloRPDraw::icon(icon,box(x,y,glyph,glyph),LLColor4::white,2.f);
    }
    void link(Button id,const std::string& text,S32 x,S32 width)
    {
        const auto r=box(x,16,width,28);
        const bool hot=place(id,r,text);
        const auto tone=hot?rgb(0x12516a):rgb(0x122b40)%.84f;
        capsule(r,tone,tone);
        label(text,x,16,width-10,14,hot?AeloSidekickArt::glow():LLColor4::white);
    }
    void enamel(Button id,const std::string& text,const LLRect& r,bool accent=false)
    {
        const bool hot=place(id,r,text);
        const S32 x=r.getCenterX(), y=r.getCenterY(), w=r.getWidth(), h=r.getHeight();
        const S32 lift=mButtons[id]->hasMouseCapture()?-1:hot?2:0;
        const auto amber=rgb(0xff7621), navy=rgb(0x182434);
        bool porcelain=false;
        capsule(box(x,y-4,w,h),rgb(0x06111e)%.40f,rgb(0x06111e)%.22f);
        if (hot)
        {
            const auto halo=frame(x,y+lift);
            const Paint p(halo);
            p.aura({},w*.5f+16.f,h*.5f+16.f,AeloSidekickArt::glow()%.62f);
        }
        {
            using namespace AeloSidekickArt::Flight;
            const Parts parts;
            porcelain=parts.ready;
            const auto tint=hot?rgb(0xe9ffff):LLColor4::white;
            if (porcelain && w>h+8) parts.bar(box(x,y+lift,w,h),accent?Kit::amberPill:Kit::pill,tint);
            else if (porcelain) parts.disc(Point(F32(x),F32(y+lift)),F32(h),Kit::porcelain,tint);
        }
        if (!porcelain)
        {
            capsule(r,rgb(0xfffdf5),rgb(0xba9982));
            const auto face=box(x,y+lift+1,w-2,h-4);
            if (accent) capsule(face,rgb(0xffc855),amber);
            capsule(box(x+(accent?3:0),face.getCenterY(),face.getWidth()-(accent?6:0),face.getHeight()),
                LLColor4::white,hot?rgb(0xcbfbff):rgb(0xeadfd6));
        }
        if (id==Heart)
        {
            const auto rig=frame(x,y+lift,F32(h)/48.f);
            const Paint p(rig);
            const bool filled=pinned(mSlides[mIndex].id);
            Point prev(0.f,4.f);
            for (S32 i=1;i<=40;++i)
            {
                const F32 t=F_TWO_PI*i/40.f, s=std::sin(t);
                const Point v(11.f*s*s*s,.68f*(13.f*std::cos(t)-5.f*std::cos(2*t)-2.f*std::cos(3*t)-std::cos(4*t))+1.f);
                if (filled) { p.vertex({},amber); p.vertex(prev,amber); p.vertex(v,amber); }
                p.line(prev,v,2.1f,filled||hot?amber:navy);
                prev=v;
            }
        }
        else
        {
            const bool arrow=id==Primary && mPage!=Settings && w>=142;
            label(text,x-(arrow?8:0),y+lift+1,w-(arrow?34:10),id==Primary?llmin(h/2,22):20,navy);
            if (arrow)
            {
                const auto rig=frame(r.mRight-22,y+lift+1);
                const Paint p(rig);
                p.line({-6.f,-5.f},{5.f,6.f},2.f,navy);
                p.line({-4.f,6.f},{6.f,6.f},2.f,navy);
                p.line({5.f,6.f},{5.f,-4.f},2.f,navy);
            }
        }
    }
    // Draw from the very same moving socket as the light in the HUD. The
    // source lies outside this floater, so it is never part of its hit area.
    void beam(const LLRect& hero,F32 t,F32 reveal)
    {
        LLRect bot;
        screenRectToLocal(RPTopBar::sidekickAnchor(),&bot);
        const auto rig=frame(hero.getCenterX(),hero.getCenterY());
        const Paint p(rig);
        const auto light=confirming()?rgb(0xffb44a):AeloSidekickArt::glow();
        const Point source=AeloSidekickArt::lens(bot,t)-rig.centre;
        // The cone opens out of the lens.
        const F32 wide=.16f+.84f*AeloSidekickArt::Flight::arrive(reveal);
        const F32 w=hero.getWidth()*.5f*wide,h=hero.getHeight()*.5f*wide;
        const F32 sign=source[VX]<0.f?-1.f:1.f;
        const Point beamEnd(sign*w*.36f,0.f);
        const F32 flicker=.93f+.07f*std::sin(23.f*t)*std::sin(5.3f*t);
        for (S32 i=0;i<12;++i)
        {
            const F32 a=i/12.f;
            const auto end=[&](F32 u){return beamEnd+Point(.40f*sign*w*std::sin(u*F_PI),h*(1.7f*u-.82f));};
            const auto fade=[&](F32 u){return light%(.23f*flicker*reveal*std::sin(F_PI*u));};
            p.vertex(source,light%(.64f*flicker*reveal)); p.vertex(end(a),fade(a)); p.vertex(end(a+1.f/12.f),fade(a+1.f/12.f));
            if (i%3==0) p.line(source,end(a),1.f,light%(.33f*reveal));
            const F32 phase=std::fmod(.58f*t+float(i)*.37f,1.f);
            p.aura(source+(end(a)-source)*phase,2.8f,2.8f,LLColor4::white%(.90f*reveal*std::sin(F_PI*phase)));
        }
        p.aura(source,17.f,17.f,light%.66f);
        // Just enough shade for the picture to stand out, with no edge to see.
        p.aura({0.f,-h*.10f},w*1.02f,h*1.12f,rgb(0x04243d)%.44f);
        p.aura({0.f,-h*.20f},w*1.02f,h*1.05f,light%.22f);
    }
    static LLColor4 mixed(const LLColor4& c) { return AurexaProfileDraw::mix(c,LLColor4::white,.45f); }
    // Every saved place gets its own hour of the day, always the same one, so
    // the islands are easier to tell apart while you flick through them.
    enum Hour { Noon, Golden, Dusk, Moon };
    static Hour hourOf(const std::string& name)
    {
        U32 sum=7;
        for (const char c : name) sum=sum*31+U8(c);
        return Hour((sum>>4)%4);
    }
    static void island(const LLRect& area,F32 t,Hour hour,bool armed)
    {
        // The island is an illustrated landmark symbol. The slide title, pin
        // state and actual travel target come from the resident's inventory.
        const S32 w=llmin(area.getWidth(),area.getHeight()*3/2);
        const auto r=box(area.getCenterX(),area.getCenterY(),w,w*2/3);
        const auto rig=frame(r.getCenterX(),r.getCenterY(),w/320.f);
        // The island floats above its projected ring.
        auto afloat=rig;
        afloat.centre[VY]+=rig.scale*(3.2f*std::sin(1.25f*t)+(armed?4.f:0.f));
        const auto cyan=armed?rgb(0xffb44a):AeloSidekickArt::glow();
        const auto white=LLColor4::white;
        const LLColor4 tints[]={white,rgb(0xffdcb0),rgb(0xd9bdf2),rgb(0x8fa9ee)};
        const auto tint=tints[hour];
        const auto platform=[&](const Paint& p,bool front)
        {
            for (S32 i=0;i<84;++i)
            {
                const F32 a=F_PI*i/84.f+(front?F_PI:0.f);
                const auto at=[](F32 u){return Point(161.f*std::cos(u),-65.f+39.f*std::sin(u));};
                p.line(at(a),at(a+F_PI/84.f),2.f,cyan%.95f);
                const F32 angle=a+t*.25f;
                if ((std::sin(angle)<0.f)==front)
                    p.aura({183.f*std::cos(angle),-62.f+42.f*std::sin(angle)},2.8f,2.2f,white%.91f);
            }
        };
        {
            const Paint p(rig);
            // A sun or a moon hangs behind it and drifts the other way.
            const F32 drift=5.f*std::sin(.31f*t);
            if (hour==Moon)
            {
                const Point at(-92.f+drift,78.f);
                p.aura(at,62.f,62.f,rgb(0xbcd0ff)%.42f);
                p.dome(at,18.f,18.f,rgb(0xffffff),rgb(0xcfdcff),{-5.f,6.f});
                p.dome(at+Point(6.f,-5.f),3.6f,3.2f,rgb(0xb3c3ee)%.7f,rgb(0xb3c3ee)%.4f);
                p.dome(at+Point(-6.f,-7.f),2.4f,2.2f,rgb(0xb3c3ee)%.7f,rgb(0xb3c3ee)%.4f);
                for (S32 i=0;i<16;++i)
                {
                    const F32 a=AeloSidekickArt::Flight::chance(i*3.1f), b=AeloSidekickArt::Flight::chance(i*7.7f+2.f);
                    const F32 twinkle=.45f+.55f*std::sin(t*(1.2f+a)+i);
                    p.aura({-150.f+300.f*a+drift*.5f,42.f+64.f*b},2.6f,2.6f,white%(.9f*llmax(.15f,twinkle)));
                }
            }
            else
            {
                const Point at(hour==Noon?-118.f+drift:126.f+drift,hour==Noon?84.f:hour==Golden?80.f:66.f);
                const auto sun=rgb(hour==Noon?0xfff3c4:hour==Golden?0xffb75c:0xff7f8c);
                const F32 r=hour==Noon?14.f:hour==Golden?20.f:24.f;
                p.aura(at,r*3.6f,r*3.4f,sun%.50f);
                p.dome(at,r,r,AurexaProfileDraw::mix(sun,white,.65f),sun,{-r*.25f,r*.3f});
            }
            p.aura({0.f,-69.f},198.f,62.f,cyan%.69f);
            // Rings of light spread over the projector's floor.
            if (t>0.f) for (S32 k=0;k<3;++k)
            {
                const F32 u=std::fmod(t*(armed?.62f:.26f)+k/3.f,1.f), wide=96.f+92.f*u;
                Point last(wide,-70.f);
                for (S32 i=1;i<=48;++i)
                {
                    const F32 a=F_TWO_PI*i/48.f;
                    const Point next(wide*std::cos(a),-70.f+wide*.235f*std::sin(a));
                    p.line(last,next,1.3f,cyan%(.55f*std::sin(F_PI*u)));
                    last=next;
                }
            }
            platform(p,false);
        }
        if (AeloSidekickArt::Flight::paste(afloat,AeloSidekickArt::island(),Point(160.f,320.f/3.f),tint)) {}
        else AeloRPDraw::icon(Icon::Map,box(r.getCenterX(),r.getCenterY(),w/3,w/3),white,2.f);
        {
            const Paint p(rig);
            platform(p,true);
            // Motes of light rise through the hologram.
            if (t>0.f) for (S32 i=0;i<14;++i)
            {
                const F32 rise=t*(.16f+.05f*(i%4))+i*.273f, u=rise-std::floor(rise);
                const F32 side=2.f*AeloSidekickArt::Flight::chance(std::floor(rise)+i*17.f)-1.f;
                p.aura({158.f*side,-70.f+150.f*u},2.6f,2.6f,mixed(cyan)%(.85f*std::sin(F_PI*u)));
            }
        }
        const Paint p(afloat);
        // Registration points on the 1536 x 1024 plate: water pours at
        // x=1140..1265 from y=475 to y=645. The rest of the island is rigid.
        for (S32 i=0;i<18;++i)
        {
            const F32 fall=std::fmod(t*1.65f+i*.382f,1.f);
            const Point top(78.f+1.46f*i,7.f-33.f*fall);
            p.line(top,top-Point(0.f,6.f),1.4f,white%(.78f*std::sin(F_PI*fall)));
            p.aura({top[VX],-28.f},4.5f,3.f,white%(.62f*fall));
        }
        if (hour>=Dusk)
        {
            // Lamps on in the house, and the pool lit from below.
            const F32 glow=.86f+.14f*std::sin(t*3.1f);
            p.aura({42.f,51.f},30.f,15.f,rgb(0xffc46a)%(.80f*glow));
            p.aura({30.f,50.f},12.f,7.f,rgb(0xfff0c0)%(.85f*glow));
            p.aura({56.f,50.f},12.f,7.f,rgb(0xfff0c0)%(.85f*glow));
            p.aura({92.f,20.f},34.f,9.f,rgb(0x67f5ff)%.48f);
            for (S32 i=0;i<7;++i)
            {
                const F32 a=t*(.35f+.05f*i)+i*2.3f;
                p.aura({-96.f+30.f*i+9.f*std::sin(a),-4.f+12.f*std::sin(a*1.7f+i)},3.f,3.f,rgb(0xffe58a)%(.9f*llmax(0.f,std::sin(t*1.8f+i*1.9f))));
            }
        }
        const F32 pulse=std::fmod(t*(armed?2.2f:.95f),1.f);
        const Point tip(45.f,66.f+(armed?7.f*std::abs(std::sin(7.f*t)):3.f*std::sin(3.f*t)));
        const auto orange=rgb(0xff7421);
        p.aura({45.f,65.f},7.f+18.f*pulse,3.f+5.f*pulse,orange%(1.f-pulse));
        p.vertex(tip,orange); p.vertex(tip+Point(11.f,15.f),orange); p.vertex(tip+Point(-11.f,15.f),orange);
        p.dome(tip+Point(0.f,21.f),12.6f,12.6f,rgb(0xffb346),orange,{-3.f,5.f});
        p.dome(tip+Point(0.f,21.f),6.f,6.f,white,rgb(0xffecd0));
    }
    void destination(const LLRect& area,F32 t)
    {
        if (mPicture && mPicture->asset!=mAssets[mIndex]) mPicture.reset();
        auto* image=mPicture ? mPicture->texture() : nullptr;
        if (mPicture && mPicture->failed) { mPicture.reset(); hint("No place photo available"); }
        const S32 x=area.getCenterX(), y=area.getCenterY();
        const S32 w=area.getWidth(), h=area.getHeight();
        const auto light=AeloSidekickArt::glow();
        if (image)
        {
            const S32 iw=image->getFullWidth(), ih=image->getFullHeight();
            const F32 fit=llmin(F32(w-14)/iw,F32(h-14)/ih);
            const auto rect=box(x,y,llmax(1,ll_round(iw*fit)),llmax(1,ll_round(ih*fit)));
            auto border=rect;
            border.stretch(3);
            const F32 radius=llmin(25.f,.18f*llmin(rect.getWidth(),rect.getHeight()));
            AurexaProfileDraw::rounded(border,radius+3.f,light,LLColor4::white);
            AurexaProfileDraw::rounded(rect,radius,LLColor4::white,LLColor4::white,image,LLRectf(0.f,1.f,1.f,0.f));
            const auto rig=frame(x,rect.mTop+1);
            const Paint p(rig);
            p.aura({.36f*rect.getWidth()*std::sin(1.5f*t),0.f},21.f,5.f,light);
        }
        else island(area,t,hourOf(mSlides[mIndex].name),confirming());
        const std::string text=image?"Back to island":mPicture?"Cancel photo":"Place photo";
        const bool hot=place(Postcard,area,text);
        const S32 b=area.mBottom+12;
        const auto glass=hot?rgb(0x103d52):rgb(0x071f36)%.88f;
        capsule(box(x,b,122,24),glass,glass);
        AeloRPDraw::icon(image?Icon::Back:mPicture?Icon::Close:Icon::Photo,box(x-45,b,16,16),light,1.7f);
        label(text,x+9,b,94,14,hot?light:LLColor4::white);
    }
    void iris(const LLRect& area,F32 t) const
    {
        const S32 cx=area.getCenterX(),cy=area.getCenterY();
        const S32 d=llmin(area.getWidth(),area.getHeight());
        const F32 scale=d/200.f;
        const auto rig=frame(cx,cy,scale);
        const auto light=AeloSidekickArt::glow();
        {
            const Paint p(rig);
            p.aura({},114.f,107.f,light%.46f);
            p.dome({},90.f,90.f,LLColor4::white,rgb(0xbacacb),{-22.f,64.f});
            p.dome({},82.f,82.f,rgb(0x397889),rgb(0x102034));
            const F32 stop=44.f+6.f*std::sin(t*2.f);
            for (S32 i=0;i<9;++i)
            {
                const F32 a=i*F_TWO_PI/9.f+.19f*std::sin(t*2.f);
                const auto at=[](F32 angle,F32 r){return Point(std::cos(angle)*r,std::sin(angle)*r);};
                const Point edge=at(a+.60f,stop);
                p.band(at(a,79.f),at(a+F_TWO_PI/9.f,79.f),edge,at(a+.60f+F_TWO_PI/9.f,stop),
                    rgb(0x3a5c75),rgb(0x132f44));
                p.line(at(a,79.f),edge,1.6f,light%.69f);
            }
            p.dome({},stop,stop,rgb(0x12374d),rgb(0x031222));
            p.aura({50.f*std::cos(t),50.f*std::sin(t)},12.f,12.f,light);
        }
        AeloRPDraw::icon(cameras[mIndex].icon,box(cx,cy,d/4,d/4),LLColor4::white,2.2f);
    }
    std::string title() const
    {
        if (mRestricted) return "Unavailable";
        if (mPage==Settings)
        {
            if (mIndex==2) return gSavedSettings.getBOOL("AeloSidekickTalk") ? "Tells you things" : "Keeps quiet";
            auto value=gSavedSettings.getString(mIndex?"AeloSidekickGlow":"AeloSidekickShell");
            if (!value.empty()) value.front()=LLStringOps::toUpper(value.front());
            return value+(mIndex?" light":" shell");
        }
        if (mPage==Camera) return cameras[mIndex].title;
        if (!mSlides.empty()) return mSlides[mIndex].name;
        if (mPage==Friends) return "No friends online";
        if (!gInventory.isInventoryUsable()) return "Loading inventory";
        return mPage==Places?"No saved places":"No saved looks";
    }
    void heading(S32 x,S32 top,S32 width,bool compact)
    {
        const char* names[]={"P L A C E S","S A V E D   L O O K S","O N L I N E","S T U D I O","S I D E K I C K"};
        const S32 y=top-18, titleY=top-(compact?46:58);
        const auto number=[](S32 n){ return std::string(n<10?"0":"")+std::to_string(n); };
        const std::string counter=count()>0 ? "     "+number(mIndex+1)+" / "+number(count()) : "";
        const std::string caption=clockTime()<mHintUntil?mHint:std::string(names[mPage])+counter;
        const auto headline=title();
        const auto* bold=LLFontGL::getFontSansSerifBold();
        const S32 maxWidth=width-32;
        const S32 size=llmin(compact?26:42,llmax(18,ll_round(F32(bold->getLineHeight())*maxWidth/llmax(1,bold->getWidth(headline)))));
        if (mChoice<0)
        {
            // Shade that follows the words, so it reads as their shadow.
            const F32 half=llmin(F32(maxWidth),F32(bold->getWidth(headline))*size/llmax(1,bold->getLineHeight()))*.5f;
            const auto rig=frame(x,titleY);
            const Paint p(rig);
            p.aura({},half+46.f,size*.95f,rgb(0x07172d)%.66f);
        }
        outline(Exit,Icon::Close,width-17,y,28,"Close projection");
        if (mSlides.size()>1)
        {
            const char* group=mPage==Places?"Places":mPage==Looks?(width<265?"Looks":"Saved looks"):"Friends";
            const bool back=mChoice>=0;
            const auto chip=box(x,y,llmin(212,width-74),28);
            const bool hot=place(BrowseSlides,chip,back?"Back to preview":std::string("Browse ")+group);
            const auto light=AeloSidekickArt::glow();
            capsule(chip,hot?LLColor4::white:light,light%.45f);
            capsule(box(x,y,chip.getWidth()-2,26),hot?rgb(0x14526b):rgb(0x15384d),rgb(0x081e30));
            AeloRPDraw::icon(back?Icon::Back:Icon::Menu,box(chip.mLeft+17,y,16,16),light,1.8f);
            const auto text=back?"Back to preview":clockTime()<mHintUntil?mHint:
                std::string(group)+"   "+std::to_string(mIndex+1)+" / "+std::to_string(count());
            label(text,x+10,y,chip.getWidth()-40,compact?14:16,LLColor4::white);
            if (back) return;
        }
        else
        {
            mButtons[BrowseSlides]->setVisible(false);
            label(caption,x,y,width-76,compact?14:16,LLColor4::white,true);
            if (width>=380) AeloRPDraw::icon(Icon::Sparkles,box(x-114,y,18,18),AeloSidekickArt::glow(),2.f);
        }
        label(headline,x,titleY,maxWidth,size,LLColor4::white,true);
    }
    void picker(S32 x,S32 h,S32 w,F32 t)
    {
        const S32 rows=choiceRows(), page=mChoice/rows, pages=(count()+rows-1)/rows;
        const S32 bottom=choiceBottom(), room=h-40-bottom;
        const S32 pitch=llmin(44,room/rows), top=h-40-(room-pitch*rows)/2;
        const S32 width=llmin(398,w-18);
        mPageStart=page*rows;
        const auto light=AeloSidekickArt::glow();
        const auto amber=rgb(0xffb566);
        const auto* font=LLFontGL::getFontSansSerif();
        for (S32 i=0;i<maxChoices;++i)
        {
            const Button id=Button(FirstChoice+i);
            const S32 index=mPageStart+i;
            auto* button=mButtons[id];
            if (i>=rows || index>=count()) { button->setVisible(false); continue; }
            const auto& entry=mSlides[index];
            const S32 y=top-pitch*i-pitch/2;
            const LLRect r=box(x,y,width,pitch-4);
            const bool active=index==mIndex;
            const bool hover=place(id,r,(active?"Current preview: ":"Preview: ")+entry.name);
            if (mFocusChoice && index==mChoice && mOwner.hasFocus()) button->setFocus(true);
            if (!mFocusChoice && button->hasFocus()) mChoice=index;
            const bool hot=hover || button->hasFocus();
            const auto rim=hot?LLColor4::white:active?amber:light%.52f;
            capsule(r,rim,rim%.64f);
            capsule(box(x,y,width-2,r.getHeight()-2),hot?rgb(0x15516a):rgb(0x173549),rgb(0x081b2d));
            const S32 badge=r.mLeft+20;
            capsule(box(badge,y,28,22),active?amber:rgb(0x082030),active?rgb(0xff9145):rgb(0x112a3b));
            label(std::to_string(index+1),badge,y,26,14,active?rgb(0x141d2b):light);
            font->renderUTF8(entry.name,0,F32(r.mLeft+44),F32(y),LLColor4::white,LLFontGL::LEFT,
                LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,width-80,nullptr,true);
            const bool pinHere=mPage==Places && pinned(entry.id);
            const auto icon=active?Icon::View:pinHere?Icon::Star:Icon::Forward;
            AeloRPDraw::icon(icon,box(r.mRight-19,y,18,18),active||pinHere?amber:light,1.8f);
        }
        mFocusChoice=false;
        const S32 y=bottom/2;
        if (pages>1)
        {
            outline(Previous,Icon::Back,x-78,y,34,"Previous page");
            outline(Next,Icon::Forward,x+78,y,34,"Next page");
        }
        else { mButtons[Previous]->setVisible(false); mButtons[Next]->setVisible(false); }
        capsule(box(x,y,112,34),rgb(0x14394c),rgb(0x081e30));
        const auto range=std::to_string(mPageStart+1)+" – "+std::to_string(llmin(count(),mPageStart+rows));
        label(range+" of "+std::to_string(count()),x,y,104,14,LLColor4::white);
        // A running light marks the visible segment of the collection.
        const auto rig=frame(x,y-16);
        const Paint pen(rig);
        const F32 start=-40.f+80.f*page/pages, span=80.f/pages;
        pen.line({start,0.f},{start+span,0.f},2.f,light);
        pen.aura({start+span*(.5f+.5f*std::sin(t*3.f)),0.f},6.f,3.f,light%.86f);
    }
    void footer(S32 x,S32 y,S32 w,bool compact)
    {
        const bool edit=mPage==Settings;
        const bool saved=mPage==Places && !mSlides.empty();
        const S32 d=compact?36:46;
        const S32 extent=llmin(186,w-16-(edit?2:saved?1:0)*(d+8));
        const S32 mainX=saved?x-d/2-4:x;
        const char* full[]={"All places","Inventory","People","","Settings"};
        const char* other[]={"World map","Search","Messages","","Reset position"};
        std::string action;
        if (edit) action=mIndex==2?(gSavedSettings.getBOOL("AeloSidekickTalk")?"Hush":"Let it talk"):mIndex?"Change light":"Change shell";
        else if (mPage==Camera) action="Open studio";
        else if (mSlides.empty()) action=full[mPage];
        else if (mPage==Places) action=confirming()?"Confirm":"Teleport";
        else action=mPage==Looks?"Wear outfit":"Message";
        enamel(Primary,action,box(mainX,y,extent,d),true);
        if (saved)
            enamel(Heart,pinned(mSlides[mIndex].id)?"Unpin from Sidekick":"Pin to Sidekick",box(mainX+extent/2+d/2+8,y,d,d));
        else mButtons[Heart]->setVisible(false);
        if (edit)
        {
            enamel(Smaller,"−",box(x-extent/2-d/2-8,y,d,d));
            enamel(Larger,"+",box(x+extent/2+d/2+8,y,d,d));
        }
        if (confirming())
        {
            // How long Confirm still counts, running out under the button.
            const S32 left=ll_round((extent-34)*llclamp(F32(mConfirmUntil-clockTime())/5.f,0.f,1.f));
            const LLRect bar=box(mainX,y-d/2-5,left,3);
            if (left>2) AurexaProfileDraw::rounded(bar,1.5f,rgb(0xffc855),rgb(0xff7621));
        }
        if (mPage==Camera) return;
        const S32 span=llmin(126,x-8);
        if (count()>0)
        {
            link(Library,full[mPage],x-span/2-4,span);
            link(Extra,other[mPage],x+span/2+4,span);
        }
        else
        {
            mButtons[Library]->setVisible(false);
            link(Extra,other[mPage],x,span);
        }
    }
public:
    void draw() override
    {
        if (gAgentID.isNull() || mAccount!=gAgentID || !RPTopBar::sidekickVisible() ||
            !AeloNativePremium::isSidekick(AurexaGlass::premiumStyle()))
        {
            mOwner.setVisible(false);
            return;
        }
        follow();
        const auto now=clockTime();
        const bool update=mPage!=Settings && mPage!=Camera && now>=mRefresh && !gFocusMgr.childHasMouseCapture(this);
        if (mRestricted!=restricted() || update) refresh();
        const S32 w=getRect().getWidth(),h=getRect().getHeight(),x=w/2;
        if (w<222 || h<206) { mOwner.setVisible(false); return; }
        const bool compact=w<350 || h<340;
        const bool motion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
            !AeloHudPack::reduceDockMotion() && gFocusMgr.getAppHasFocus();
        const F32 t=motion?F32(now):0.f;
        const F32 reveal=motion?llclamp(F32(now-mOpened)*3.4f,0.f,1.f):1.f;
        // Each new slide is printed from the bottom up by a line of light.
        const F64 printStart=llmax(mChanged,mOpened+.10);
        const F32 print0=motion?llclamp(F32(now-printStart)*2.5f,0.f,1.f):1.f;
        const F32 printed=print0*print0*(3.f-2.f*print0);
        const S32 actionY=(mPage==Camera?0:32)+(compact?24:32);
        const S32 margin=compact?35:48;
        const LLRect hero(margin,h-(compact?65:86),w-margin,actionY+(compact?24:34));
        if (mPage!=Places || mSlides.empty()) mButtons[Postcard]->setVisible(false);
        if (motion) AeloAppearance::premiumArtPainted=true;
        beam(hero,t,reveal);
        if (mChoice>=0)
        {
            heading(x,h,w,compact);
            picker(x,h,w,t);
            return;
        }
        const S32 scan=hero.mBottom-18+ll_round((h-hero.mBottom+18)*printed);
        {
        const LLLocalClipRect clip(LLRect(0,printed<1.f?scan:h,w,0),printed<1.f);
        if (mPage==Settings)
        {
            const S32 d=llmin(hero.getWidth(),hero.getHeight());
            const char* mood=mIndex<2 ? "happy" : gSavedSettings.getBOOL("AeloSidekickTalk") ? "chat" : "sleep";
            mMirror.gaze=Point(.8f*std::sin(t*.8f),.35f*std::sin(t*.53f));
            if (motion) mMirror.step(llclamp(F32(now-mFrame),0.f,.1f),t,Point(),F32(d),mood,false);
            else mMirror.settle(mood,false);
            mFrame=now;
            AeloSidekickArt::drawBot(box(x,hero.getCenterY(),d,d),t,0.f,0.f,mMirror);
            const S32 size=ll_round(gSavedSettings.getF32("AeloSidekickSize")*100.f);
            label(std::to_string(size)+"%",x,hero.mBottom+7,76,14,LLColor4::white,true);
        }
        else if (mPage==Camera) iris(hero,t);
        else if (mSlides.empty())
        {
            const auto icon=mRestricted?Icon::Shield:mPage==Places?Icon::Map:mPage==Looks?Icon::Outfit:Icon::People;
            const S32 d=llmin(78,hero.getHeight()-8);
            AeloRPDraw::icon(icon,box(x,hero.getCenterY(),d,d),LLColor4::white,2.6f);
        }
        else if (mPage==Places) destination(hero,t);
        else AeloSidekickCollection::drawPreview(mSlides[mIndex],mPage==Looks,hero,t);
        }
        if (printed<1.f && printed>0.f)
        {
            const auto rig=frame(x,llmin(scan,hero.mTop));
            const Paint p(rig);
            const F32 reach=hero.getWidth()*.5f, lit=std::sin(F_PI*printed);
            p.aura({},reach,15.f,AeloSidekickArt::glow()%(.8f*lit));
            p.line({-reach,0.f},{reach,0.f},1.8f,LLColor4::white%(.85f*lit));
        }
        heading(x,h,w,compact);
        if (count()>1)
        {
            const S32 d=compact?30:38;
            outline(Previous,Icon::Back,d/2+3,hero.getCenterY(),d,"Previous");
            outline(Next,Icon::Forward,w-d/2-3,hero.getCenterY(),d,"Next");
        }
        else { mButtons[Previous]->setVisible(false); mButtons[Next]->setVisible(false); }
        if (!mRestricted) footer(x,actionY,w,compact);
        else for (S32 i=Primary;i<Count;++i) mButtons[i]->setVisible(false);
    }
};

bool LLFloaterAeloSidekick::postBuild()
{
    setCanDrag(false);
    setBorderVisible(false);
    setBackgroundVisible(false);
    mProjection=new Projection(*this);
    addChild(mProjection);
    mProjection->setShape(getLocalRect());
    return true;
}

void LLFloaterAeloSidekick::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mProjection->selectPage(key.asString());
}

void LLFloaterAeloSidekick::draw()
{
    // Skip generic window paper, borders and title bar. The child covers the
    // local rect, so the projected image and each native hit target coincide.
    if (mProjection) mProjection->draw();
}

bool LLFloaterAeloSidekick::handleScrollWheel(S32,S32,S32 clicks)
{
    if (clicks) mProjection->step(clicks>0?1:-1);
    return true;
}

bool LLFloaterAeloSidekick::handleKeyHere(KEY key,MASK mask)
{
    if (mProjection && mProjection->pickerKey(key,mask)) return true;
    if (mask==MASK_NONE)
    {
        if (key==KEY_ESCAPE) { setVisible(false); return true; }
        if (key==KEY_LEFT || key==KEY_RIGHT) { mProjection->step(key==KEY_LEFT?-1:1); return true; }
    }
    return LLFloater::handleKeyHere(key,mask);
}
