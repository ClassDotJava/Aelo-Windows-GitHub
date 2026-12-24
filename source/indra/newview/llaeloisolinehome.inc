/** Native Isoline dashboard. SPDX-License-Identifier: LGPL-2.1-only */
#include "llaeloavatarportrait.h"
#include "llaelosearcheverything.h"
#include "llappearancemgr.h"
#include "llcallingcard.h"
#include "llconversationmodel.h"
#include "llfloaterimcontainer.h"
#include "llfocusmgr.h"
#include "llimview.h"
#include "lllandmark.h"
#include "lllandmarklist.h"
#include "lllocalcliprect.h"
#include "llsurface.h"
#include "lltimer.h"
#include "llviewerstats.h"
#include <cmath>

namespace
{
class AeloIsolineHome final : public LLPanel
{
    using Icon = AeloIcons::Icon;
    struct Point { F32 x, y; };
    struct Entry
    {
        LLUUID id, person;
        std::string name, detail;
        S32 unread = 0;
    };

    enum Key
    {
        Overview, World, Places, Inventory, Outfits, People, Messages, Creator, Themes, Settings,
        Profile, Search, White, Dark, Notices, Pause, Compass, Enter, Items, Looks, Friends,
        AllPlaces, AllMessages, Place1, Place2, Place3, Chat1, Chat2, Chat3, Count
    };

    struct Colors { LLColor4 canvas, paper, ink, muted, rule; };
    static LLColor4 rgb(U32 hex)
    {
        return LLColor4(F32(hex>>16)/255.f,F32((hex>>8)&255)/255.f,F32(hex&255)/255.f,1.f);
    }
    static Colors palette(bool dark)
    {
        const AeloNativePremium::Isoline::Paper page(dark);
        return {page.raised,page.face,page.ink,page.muted,page.rule};
    }

    LLFloaterAurexaHome& mOwner;
    std::array<LLButton*, Count> mKeys{};
    std::vector<Entry> mLandmarks, mMessages;
    std::array<std::string, 3> mCounts;
    std::string mResident, mBalance, mClock, mPerf;
    LLUUID mRegion, mAccount, mConfirm, mLook;
    U32 mFolders=0;
    S32 mUnread=0;
    bool mHaveStats=false;
    F32 mSheet=0.f, mTwist=0.f, mBeacon=0.f, mWipe=1.f;
    F64 mLast = 0., mNext = 0., mNextLand = 0., mConfirmUntil = 0.;
    F32 mTime = 0.f, mAngle = 0.f, mTarget = 0.f, mTravel = 0.f, mArrival = 0.f;
    S32 mDrag = 0, mPreview = -1;
    bool mPaused = false, mDark = false, mAnimate = false, mTraveling = false;
    LLRect mMap;
    Point mRoute{};
    Colors mColors = palette(false);
    const LLColor4 mSignal = rgb(0xed4d26);
    static constexpr S32 samples = 32;
    std::array<F32, (samples+1)*(samples+1)> mLand{};
    bool mReady = false;

public:
    explicit AeloIsolineHome(LLFloaterAurexaHome& owner)
        : LLPanel(LLPanel::Params()), mOwner(owner)
    {
        setName("isoline_home");
        setMouseOpaque(true);
        setFocusRoot(true);
        static constexpr std::array<const char*,Count> labels = {
            "Overview · reset orientation", "World view", "Places", "Inventory", "Outfits",
            "People", "Messages", "Creator Workspace", "Themes", "Settings", "Your profile",
            "Search Aelo", "White", "Dark", "Notifications", "Pause motion", "Rotate map 45°",
            "Enter world", "Inventory items", "Saved looks", "Online friends", "All landmarks",
            "All messages", "First landmark", "Second landmark", "Third landmark",
            "First conversation", "Second conversation", "Third conversation"
        };
        for (S32 i=0; i<Count; ++i)
        {
            LLButton::Params params;
            params.name(labels[i]); params.label(labels[i]); params.tool_tip(labels[i]);
            params.tab_stop(true); params.hover_hand_cursor(true);
            auto* button=LLUICtrlFactory::create<LLButton>(params);
            mKeys[i]=button;
            addChild(button);
            button->setClickedCallback([this,i](LLUICtrl*,const LLSD&){ activate(i); });
        }
    }

    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if (mMap.pointInRect(x,y) && !inside(Compass,x,y) && !inside(Enter,x,y))
        {
            mDrag=x;
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        return LLPanel::handleMouseDown(x,y,mask);
    }

    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if (!hasMouseCapture()) return LLPanel::handleHover(x,y,mask);
        mTarget+=F32(x-mDrag)*F_TWO_PI/llmax(1,mMap.getWidth());
        mAngle=mTarget;
        mDrag=x;
        return true;
    }

    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if (!hasMouseCapture()) return LLPanel::handleMouseUp(x,y,mask);
        gFocusMgr.setMouseCapture(nullptr);
        return true;
    }

    void draw() override
    {
        const LLRect area=getLocalRect();
        if (area.getWidth()<360 || area.getHeight()<290) return;
        const F64 now=LLFrameTimer::getElapsedSeconds();
        const F32 dt=F32(llclamp(now-mLast,0.,.05));
        mLast=now;
        const bool motion=AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion;
        mAnimate=motion && !mPaused && gFocusMgr.getAppHasFocus();
        if (mAnimate)
        {
            AeloAppearance::premiumArtPainted=true;
            mTime+=dt;
            mSheet=llmax(0.f,mSheet-1.35f*dt);
            mTwist=llmax(0.f,mTwist-dt);
            mBeacon=llmax(0.f,mBeacon-.85f*dt);
            mWipe=llmin(1.f,mWipe+dt*2.3f);
            mAngle+=(mTarget-mAngle)*(1.f-std::exp(-dt*12.f));
            mArrival=llmin(1.f,mArrival+dt*1.5f);
        }
        const bool preview=!AurexaGlass::previewTheme.empty();
        if (!preview) mPreview=-1;
        const bool dark=mPreview>=0 ? mPreview==1 : AurexaGlass::premiumStyle()=="isoline_dark";
        if (mAnimate && mHaveStats && dark!=mDark) mWipe=0.f;
        if (!mAnimate) mWipe=1.f;
        mDark=dark;
        mColors=palette(mDark);
        if (mAccount!=gAgentID)
        {
            mAccount=gAgentID;
            mHaveStats=false;
            mSheet=mTwist=mBeacon=0.f;
            mWipe=1.f;
            mNext=mNextLand=0.;
            mConfirm.setNull();
            mLandmarks.clear();
            mMessages.clear();
            mTraveling=false;
        }
        LLViewerRegion* region=gAgent.getRegion();
        const LLUUID id=region ? region->getRegionID() : LLUUID::null;
        if (mRegion!=id)
        {
            mRegion=id;
            mNext=mNextLand=0.;
            mArrival=mAnimate ? 0.f : 1.f;
            mReady=false;
            mConfirm.setNull();
        }
        // Don't reorder a conversation or landmark between mouse down and up.
        const bool held=gFocusMgr.childHasMouseCapture(this);
        if (mFolders!=LLFloaterAeloInventoryFlow::folderOpenSerial)
        {
            mFolders=LLFloaterAeloInventoryFlow::folderOpenSerial;
            if (mAnimate && mHaveStats) mSheet=1.f;
        }
        if (now>=mNext && !held)
        {
            refreshData();
            mNext=now+1.;
        }
        if (now>=mNextLand && !held)
        {
            sampleLand(region);
            if (mConfirm.isNull()) refreshLandmarks();
            mNextLand=now+(mReady ? 5. : 1.);
        }
        if (now>mConfirmUntil) mConfirm.setNull();
        if (mTraveling)
        {
            if (gAgent.getTeleportState()==LLAgent::TELEPORT_NONE) mTraveling=false;
            else if (mAnimate) mTravel=llmin(1.f,mTravel+dt);
        }
        mKeys[Pause]->setEnabled(motion);
        const LLLocalClipRect clip(area);
        const S32 width=area.getWidth(),height=area.getHeight();
        const S32 left=width<740 ? 56 : width<930 ? 146 : 174;
        const S32 top=height-(height<490 ? 42 : 54);
        const S32 lists=llclamp(ll_round(top*.30f),88,184);
        const S32 stats=llclamp(ll_round(top*.21f),68,125);
        mMap=LLRect(left,top,width,lists+stats);
        gl_rect_2d(area,mColors.paper);
        header(width,height,left,top);
        navigation(left,top);
        terrain(region);
        metrics(left,width,lists,stats);
        entries(left,width,lists);
        // Native LLButtons provide keyboard, capture and tooltip behavior.
        // All visuals use those exact hit rectangles, including keyboard focus.
        for (auto* button:mKeys)
            if (button->getVisible() && button->hasFocus())
            {
                LLRect focus=button->getRect();
                focus.stretch(-2);
                gl_rect_2d(focus,mColors.muted,false);
            }
        gGL.color4f(1.f,1.f,1.f,1.f);
    }

private:
    bool inside(S32 i,S32 x,S32 y) const
    {
        return mKeys[i]->getVisible() && mKeys[i]->getRect().pointInRect(x,y);
    }

    void activate(S32 key)
    {
        if (!AeloNativePremium::isIsoline(AurexaGlass::premiumStyle()) || mAccount!=gAgentID) return;
        switch (key)
        {
        case Overview: mTarget=0.f; if (!mAnimate) mAngle=0.f; break;
        case World: case Enter: mOwner.closeFloater(); break;
        case Places: case AllPlaces: LLFloaterReg::showInstance("places"); break;
        case Inventory: case Items: LLFloaterReg::showInstance("aelo_inventory_flow"); break;
        case Outfits: case Looks: LLFloaterReg::showInstance("appearance"); break;
        case People: case Friends: LLFloaterReg::showInstance("aelo_people"); break;
        case Messages: case AllMessages: LLFloaterReg::showInstance("im_container"); break;
        case Creator: LLFloaterReg::showInstance("aurexa_creator"); break;
        case Themes: LLFloaterReg::showInstance("aurexa_theme"); break;
        case Settings: LLFloaterReg::showInstance("aelo_settings"); break;
        case Profile: LLAvatarActions::showProfile(gAgentID); break;
        case Search: LLFloaterAeloSearchEverything::show(); break;
        case White: case Dark:
            if (!AurexaGlass::previewTheme.empty()) mPreview=key==Dark ? 1 : 0;
            else if (mDark!=(key==Dark) && AurexaShop::ownsTheme("isoline"))
                AurexaShop::applyTheme(key==Dark ? "isoline_dark" : "isoline");
            break;
        case Notices: LLFloaterReg::showInstance("notification_well_window"); break;
        case Pause:
            mPaused=!mPaused;
            mKeys[Pause]->setToolTip(std::string(mPaused ? "Resume motion" : "Pause motion"));
            break;
        case Compass:
            mTarget+=F_PI*.25f;
            if (!mAnimate) mAngle=mTarget;
            break;
        default:
            if (key>=Place1 && key<=Place3 && size_t(key-Place1)<mLandmarks.size())
                travel(mLandmarks[key-Place1]);
            if (key>=Chat1 && key<=Chat3 && size_t(key-Chat1)<mMessages.size())
                if (auto* container=LLFloaterIMContainer::getInstance())
                    container->showConversation(mMessages[key-Chat1].id);
            break;
        }
    }

    void travel(const Entry& entry)
    {
        const auto* item=gInventory.getItem(entry.id);
        if (!item || item->getType()!=LLAssetType::AT_LANDMARK || item->getAssetUUID().isNull() ||
            item->getAssetUUID()!=entry.person ||
            !gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE) return;
        const F64 now=LLFrameTimer::getElapsedSeconds();
        if (entry.id!=mConfirm || now>=mConfirmUntil)
        {
            mConfirm=entry.id;
            mConfirmUntil=now+5.;
            gLandmarkList.getAsset(item->getAssetUUID());
            return;
        }
        mConfirm.setNull();
        const LLUUID asset=item->getAssetUUID();
        LLVector3d point;
        auto* mark=gLandmarkList.getAsset(asset);
        mTraveling=mark && mark->getGlobalPos(point);
        if (mTraveling)
        {
            const auto delta=point-gAgent.getPositionGlobal();
            const F64 distance=llmax(1.,std::hypot(delta.mdV[VX],delta.mdV[VY]));
            mRoute={F32(delta.mdV[VX]/distance),F32(delta.mdV[VY]/distance)};
            mTravel=0.f;
        }
        // The agent performs the normal platform and RLV checks. The map pin
        // stays bound to the actual position, including a cancelled teleport.
        gAgent.teleportViaLandmark(asset);
    }

    static std::string number(S32 value)
    {
        std::string result=std::to_string(value);
        for (S32 i=S32(result.size())-3; i>0; i-=3) result.insert(size_t(i),",");
        return result;
    }

    void refreshData()
    {
        LLAvatarName avatar;
        mResident=LLAvatarNameCache::get(gAgentID,&avatar) ? avatar.getDisplayName() : "My profile";
        mBalance=!gStatusBar || gSavedSettings.getBOOL("ObscureBalanceInStatusBar")
            ? "L$ ••••" : AeloWallet::shown("L$ "+number(gStatusBar->getBalance()));
        LLSD time;
        time["datetime"]=S32(time_corrected());
        mClock=gSavedSettings.getBOOL("Use24HourClock") ? "[hour, datetime, slt]:[min, datetime, slt] SLT"
              : "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
        LLStringUtil::format(mClock,time);
        auto& recording=LLTrace::get_frame_recording();
        const F32 fps=F32(recording.getPeriodMeanPerSec(LLStatViewer::FPS));
        const F32 ping=F32(recording.getPeriodMean(LLStatViewer::SIM_PING).value());
        mPerf=std::isfinite(fps) && fps>0.f ? std::to_string(ll_round(fps))+" FPS" : "";
        if (std::isfinite(ping) && ping>0.f && !mPerf.empty())
            mPerf+="  /  "+std::to_string(ll_round(ping))+" ms";
        mCounts[0]=gInventory.isInventoryUsable() ? number(gInventory.getItemCount()) : "—";
        mCounts[1]="—";
        const LLUUID outfit=gInventory.findCategoryUUIDForType(LLFolderType::FT_MY_OUTFITS);
        if (outfit.notNull())
        {
            LLInventoryModel::cat_array_t* folders=nullptr;
            LLInventoryModel::item_array_t* items=nullptr;
            gInventory.getDirectDescendentsOf(outfit,folders,items);
            if (folders) mCounts[1]=number(S32(std::count_if(folders->begin(),folders->end(),
                [](const auto& f){return f && f->getPreferredType()==LLFolderType::FT_OUTFIT;})));
        }
        LLAvatarTracker::buddy_map_t buddies;
        LLAvatarTracker::instance().copyBuddyList(buddies);
        mCounts[2]=number(S32(std::count_if(buddies.begin(),buddies.end(),
            [](const auto& pair){return pair.second && pair.second->isOnline();})));

        // Never fetch message bodies or change read state from the dashboard.
        const LLUUID look=gInventory.isInventoryUsable() ? LLAppearanceMgr::instance().getBaseOutfitUUID() : LLUUID::null;
        if (mAnimate && mHaveStats && look.notNull() && look!=mLook) mTwist=1.f;
        mLook=look;
        S32 unread=0;
        mMessages.clear();
        if (auto* container=LLFloaterIMContainer::findInstance())
        {
            for (const auto& [id,item]:container->aeloConversations())
            {
                if (!item || id.isNull()) continue;
                Entry row;
                row.id=id;
                row.name=item->getDisplayName();
                if (LLIMModel::instanceExists())
                {
                    auto* model=LLIMModel::getInstance();
                    row.unread=model->getNumUnread(id);
                    unread+=llmax(0,row.unread);
                    if (item->getType()==LLConversationItem::CONV_SESSION_1_ON_1)
                        row.person=model->getOtherParticipantID(id);
                }
                row.detail=row.unread>0 ? number(row.unread)+" unread" : row.person.notNull() ? "Direct message" : "Conversation";
                mMessages.push_back(row);
            }
            std::stable_sort(mMessages.begin(),mMessages.end(),[](const Entry& a,const Entry& b){return a.unread>b.unread;});
            if (mMessages.size()>3) mMessages.resize(3);
        }
        if (mAnimate && mHaveStats && unread>mUnread) mBeacon=1.f;
        mUnread=unread;
        mHaveStats=true;
    }

    void refreshLandmarks()
    {
        mLandmarks.clear();
        // Favourites first. Walk only the two landmark branches and stop as
        // soon as three entries are available, even in very large inventories.
        for (const auto kind : {LLFolderType::FT_FAVORITE, LLFolderType::FT_LANDMARK})
        {
            std::vector<LLUUID> folders{gInventory.findCategoryUUIDForType(kind)};
            for (size_t f=0; f<folders.size() && f<128; ++f)
            {
                if (folders[f].isNull()) continue;
                LLInventoryModel::cat_array_t* subs=nullptr;
                LLInventoryModel::item_array_t* items=nullptr;
                gInventory.getDirectDescendentsOf(folders[f],subs,items);
                if (subs) for (const auto& sub:*subs)
                    if (sub && folders.size()<128) folders.push_back(sub->getUUID());
                if (items) for (const auto& item:*items)
                {
                    if (!item || item->getType()!=LLAssetType::AT_LANDMARK || item->getAssetUUID().isNull()) continue;
                    const auto asset=item->getAssetUUID();
                    if (std::any_of(mLandmarks.begin(),mLandmarks.end(),[&](const Entry& e){return e.person==asset;})) continue;
                    mLandmarks.push_back({item->getUUID(),asset,item->getName(),
                        kind==LLFolderType::FT_FAVORITE ? "Favorite" : "Landmark",0});
                    if (mLandmarks.size()==3) return;
                }
            }
        }
    }

    void sampleLand(LLViewerRegion* region)
    {
        mReady=false;
        if (!region || region->getWidth()<=0.f || !region->getLand().hasZData()) return;
        const auto& land=region->getLand();
        const F32 step=(region->getWidth()-.01f)/samples;
        F32 low=F32_MAX,high=-F32_MAX;
        for (S32 y=0; y<=samples; ++y)
            for (S32 x=0; x<=samples; ++x)
            {
                const F32 h=land.resolveHeightRegion(step*x,step*y);
                if (!std::isfinite(h)) return;
                mLand[y*(samples+1)+x]=h;
                low=llmin(low,h); high=llmax(high,h);
            }
        const F32 range=llmax(4.f,high-low);
        for (F32& h:mLand) h=(h-low)/range;
        mReady=true;
    }

    // Lines are batched by drawing, so the renderer can flush between pairs.
    static void pen(const LLColor4& ink)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::LINES);
        gGL.color4fv(ink.mV);
    }
    static void line(Point a,Point b) { gGL.vertex2f(a.x,a.y); gGL.vertex2f(b.x,b.y); }
    static void endPen() { gGL.end(); gGL.color4f(1.f,1.f,1.f,1.f); }
    template<class Fn> static void curve(S32 n,const Fn& project)
    {
        auto last=project(0.f);
        for (S32 i=1; i<=n; ++i)
        {
            const auto p=project(F32(i)/n);
            line(last,p);
            last=p;
        }
    }
    static LLRect square(S32 x,S32 y,S32 r) { return LLRect(x-r,y+r,x+r,y-r); }
    static void dot(F32 x,F32 y,S32 r,const LLColor4& ink)
    {
        AurexaProfileDraw::ellipse(square(ll_round(x),ll_round(y),r),ink);
    }
    static void fill(LLRect box,const LLColor4& color,F32 radius=7.f)
    {
        AurexaProfileDraw::rounded(box,radius,color,color);
    }
    static void display(const std::string& label,S32 x,S32 y,S32 width,S32 size,const LLColor4& ink)
    {
        const auto* base=LLFontGL::getFontSansSerifBold();
        const auto* face=LLFontGL::scaledWindowFont(base,F32(size)/llmax(1,base->getLineHeight()));
        face->renderUTF8(label,0,F32(x),F32(y),ink,LLFontGL::LEFT,LLFontGL::VCENTER,
            LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,width,nullptr,true);
    }
    bool place(S32 key,const LLRect& area)
    {
        auto* button=mKeys[key];
        if (button->getRect()!=area) button->setShape(area);
        if (!button->getVisible()) button->setVisible(true);
        return button->hasMouseCapture() || button->hasFocus() || AeloRPDraw::hovered(this,button);
    }

    void header(S32 width,S32 height,S32 left,S32 top)
    {
        const auto& p=mColors;
        const S32 mid=(height+top)/2;
        const bool slim=width<770;
        const S32 x=left<100 ? left/2 : 26;
        AeloNativePremium::Isoline::mark(square(x,mid,16),p.ink,mTime);
        if (left>100)
        {
            display("aelo",46,mid,50,22,p.ink);
            AeloRPDraw::text("ISOLINE",96,mid,p.muted,true,left-98);
        }
        AeloRPDraw::text("World",left+18,mid,p.muted,false,50);
        AeloRPDraw::icon(Icon::Forward,square(left+66,mid,7),p.muted);
        AeloRPDraw::text("Overview",left+83,mid,p.ink,true,80);
        const S32 sw=slim ? 40 : 78, start=width-94-2*sw;
        const LLRect search(llmax(left+166,start-222),mid+16,start-16,mid-16);
        fill(search,place(Search,search)?p.rule:p.canvas,16.f);
        AeloRPDraw::icon(Icon::Search,square(search.mLeft+17,mid,8),p.muted);
        if (search.getWidth()>110)
            AeloRPDraw::text("Search Aelo",search.mLeft+33,mid,p.muted,false,search.getWidth()-38);
        fill(LLRect(start-3,mid+18,start+2*sw+3,mid-18),p.canvas,18.f);
        for (S32 i=0; i<2; ++i)
        {
            const S32 l=start+i*sw;
            const LLRect rect(l,mid+15,l+sw,mid-15);
            const bool hot=place(White+i,rect),selected=(i==1)==mDark;
            if (hot || selected) fill(rect,selected?p.ink:p.rule,15.f);
            const auto color=selected?p.paper:p.ink;
            AeloRPDraw::icon(i ? Icon::Moon : Icon::Sky,square(l+(slim?20:16),mid,8),color);
            if (!slim) AeloRPDraw::text(i?"Dark":"White",l+30,mid,color,true,sw-32);
        }
        for (S32 i=0; i<2; ++i)
        {
            const S32 center=width-63+i*37;
            const auto rect=square(center,mid,16);
            const bool hot=place(Notices+i,rect);
            fill(rect,hot?p.rule:p.canvas,16.f);
            const Icon icon=i==0 ? Icon::Bell : (mPaused||!mKeys[Pause]->getEnabled()) ? Icon::Play : Icon::Pause;
            AeloRPDraw::icon(icon,square(center,mid,9),mKeys[Notices+i]->getEnabled()?p.ink:p.muted);
        }
        gl_rect_2d(LLRect(0,top,width,top-1),p.rule);
    }

    void navigation(S32 left,S32 top)
    {
        const auto& p=mColors;
        const bool slim=left<100,labels=top>=500 && !slim;
        const S32 step=llmin(40,(top-(labels?144:76))/10);
        S32 y=top-(labels?41:10);
        if (labels) AeloRPDraw::text("WORKSPACE",17,top-22,p.muted,true,left-25);
        static constexpr std::array<Icon,10> icons={Icon::Apps,Icon::Web,Icon::Map,Icon::Build,Icon::Outfit,
            Icon::People,Icon::Chat,Icon::Creator,Icon::Palette,Icon::Sliders};
        static constexpr std::array<const char*,10> names={"Overview","World view","Places","Inventory","Outfits",
            "People","Messages","Creator","Themes","Settings"};
        for (S32 i=Overview; i<=Settings; ++i)
        {
            if (i==People && labels)
            {
                AeloRPDraw::text("SOCIAL",17,y-16,p.muted,true,left-25);
                y-=34;
            }
            if (i==Creator) y=60+step*3;
            const LLRect rect(9,y,left-9,y-step+2);
            const bool hot=place(i,rect);
            if (i==Overview || hot) fill(rect,i==Overview?p.ink:p.canvas);
            const auto color=i==Overview?p.paper:p.ink;
            AeloRPDraw::icon(icons[i],square(28,rect.getCenterY(),9),color);
            if (!slim) AeloRPDraw::text(names[i],49,rect.getCenterY(),color,i==Overview,left-61);
            y-=step;
        }
        const LLRect profile(1,55,left-1,1);
        if (place(Profile,profile)) fill(profile,p.canvas);
        AeloAvatarPortrait::draw(gAgentID,mResident,square(28,28,15));
        if (!slim)
        {
            AeloRPDraw::text(mResident,51,36,p.ink,true,left-59);
            AeloRPDraw::text(mBalance,51,19,p.muted,false,left-59);
        }
        gl_rect_2d(LLRect(0,56,left,55),p.rule);
        gl_rect_2d(LLRect(left-1,getRect().getHeight(),left,0),p.rule);
    }

    F32 elevation(F32 x,F32 y) const
    {
        x=llclamp(x,0.f,1.f)*samples;
        y=llclamp(y,0.f,1.f)*samples;
        const S32 ix=llmin(S32(x),samples-1),iy=llmin(S32(y),samples-1);
        const S32 a=iy*(samples+1)+ix,b=a+samples+1;
        const F32 low=mLand[a]+(x-ix)*(mLand[a+1]-mLand[a]);
        const F32 high=mLand[b]+(x-ix)*(mLand[b+1]-mLand[b]);
        return low+(y-iy)*(high-low);
    }

    void terrain(LLViewerRegion* region)
    {
        const auto& p=mColors;
        const LLRect& box=mMap;
        const LLLocalClipRect clip(box);
        const F32 w=F32(box.getWidth()),h=F32(box.getHeight());
        const S32 left=box.mLeft+20,top=box.mTop-20;
        const LLVector3 pos=region ? region->getPosRegionFromGlobal(gAgent.getPositionGlobal()) : LLVector3::zero;
        const F32 scale=region ? llmax(1.f,region->getWidth()) : 1.f;
        const F32 angle=mAngle+.064f*std::sin(mTime*.63f);
        const F32 ca=std::cos(angle),sa=std::sin(angle);
        gl_rect_2d(box,p.canvas);
        if (mWipe<1.f)
        {
            // The finish propagates from the switch through the map paper.
            // Redraw labels afterwards so their contrast never drops.
            const F32 cx=F32(mKeys[mDark?Dark:White]->getRect().getCenterX());
            const F32 cy=F32(box.mTop);
            const F32 radius=std::hypot(llmax(cx-box.mLeft,box.mRight-cx),h)*mWipe;
            const F32 fade=1.f-mWipe;
            for (S32 i=0;i<3;++i)
            {
                const F32 r=radius-9.f*i;
                if (r<=0.f) continue;
                pen(p.ink%(fade*(.36f-.09f*i)));
                curve(88,[&](F32 v){return Point{cx+r*std::cos(F_PI*v),cy-r*std::sin(F_PI*v)};});
                endPen();
            }
        }
        pen(p.ink%.1f);
        for (S32 y=box.mBottom+10; y<box.mTop; y+=20)
            for (S32 x=box.mLeft+10; x<box.mRight; x+=20)
                line({F32(x),F32(y)},{F32(x+1),F32(y)});
        endPen();

        // Sample in region coordinates around the resident. Front-to-back
        // horizon clipping keeps occluded wire lines off the nearer slopes.
        constexpr S32 cols=64,rows=30;
        std::array<F32,cols+1> horizon{};
        horizon.fill(-1.f);
        Point pin{};
        const F32 sweep=std::fmod(mTime*.27f,1.f);
        pen(p.ink);
        for (S32 j=0; j<=rows; ++j)
        {
            const F32 v=F32(j)/rows,d=v-.4f;
            const F32 phase=.52f*llmax(0.f,1.f-std::abs(sweep-v)*24.f);
            Point last{};
            bool previous=false;
            for (S32 i=0; i<=cols; ++i)
            {
                const F32 u=F32(i)/cols,k=u-.625f-.2f*d;
                const F32 x=pos.mV[VX]/scale+k*ca+d*sa,y=pos.mV[VY]/scale+d*ca-k*sa;
                const F32 slope=mReady ? elevation(x,y) :
                    (.46f+.2f*std::cos(k*11.f+mTime*.65f)+.15f*std::cos(d*8.f-k*3.f));
                const F32 height=.07f+.43f*v+.33f*slope*(.3f+.7f*mArrival);
                const Point pt{box.mLeft+u*w,box.mBottom+h*height};
                const F32 underLabel=llclamp((.59f-u)*10.f,0.f,1.f)*llclamp((height-.34f)*6.f,0.f,1.f);
                const F32 opacity=(1.f-.84f*underLabel)*llclamp((u-.11f)*2.2f,.03f,1.f)*
                    llclamp(.20f+.34f*std::sin(v*F_PI)+phase,.16f,.95f);
                const bool outside=mReady && (x<0 || y<0 || x>1 || y>1);
                gGL.color4fv((p.ink%(outside?opacity*.28f:opacity)).mV);
                const bool visible=pt.y>horizon[i];
                if (visible && previous) line(last,pt);
                if (visible && horizon[i]>=0.f) line({pt.x,horizon[i]},pt);
                horizon[i]=llmax(pt.y,horizon[i]);
                if (j==12 && i==40) pin=pt;
                last=pt;
                previous=visible;
            }
        }
        endPen();
        if (region)
        {
            pen(mSignal);
            if (mTraveling)
            {
                const F32 dx=(mRoute.x*ca-mRoute.y*sa)*w*.30f;
                const F32 dy=(mRoute.y*ca+mRoute.x*sa)*h*.24f;
                curve(32,[&](F32 v){const F32 t=v*mTravel;
                    return Point{pin.x+t*dx,pin.y+dy*t+t*(1.f-t)*.9f*h};});
            }
            for (S32 i=0; i<2; ++i)
            {
                const F32 t=std::fmod(mTime*.7f+i*.5f,1.f);
                gGL.color4fv((mSignal%(1.f-t)).mV);
                curve(44,[&](F32 v){return Point{pin.x+(8.f+31.f*t)*std::cos(v*F_TWO_PI),
                    pin.y+(3.f+10.f*t)*std::sin(v*F_TWO_PI)};});
            }
            const F32 tip=llmin(F32(box.mTop-11),pin.y+llmin(43.f,h*.2f));
            gGL.color4fv(mSignal.mV);
            line(pin,{pin.x,tip});
            endPen();
            dot(pin.x,pin.y,4,mSignal);
            dot(pin.x,tip,9,p.paper); dot(pin.x,tip,7,mSignal); dot(pin.x,tip,2,p.paper);
        }
        const S32 center=box.mRight-46,cy=box.mTop-42;
        const bool turn=place(Compass,square(center,cy,31));
        dot(F32(center),F32(cy),28,turn?p.rule:p.paper);
        const auto north=[&](F32 t,F32 r){return Point{center-r*std::sin(t),cy+r*std::cos(t)};};
        pen(p.muted);
        for (S32 i=0; i<48; ++i)
        {
            const F32 t=angle+F_TWO_PI*i/48.f;
            line(north(t,i%4==0 ? 20.f : 23.f),north(t,26.f));
        }
        gGL.color4fv(p.ink.mV);
        line(north(angle,-10.f),north(angle,16.f));
        line(north(angle-.5f,9.f),north(angle,16.f));
        line(north(angle+.5f,9.f),north(angle,16.f));
        endPen();
        const auto n=north(angle,27.f);
        dot(n.x,n.y,3,mSignal);

        const S32 labelWidth=ll_round(w*.52f);
        const S32 baseline=top-(h<170.f?21:32);
        dot(F32(left+4),F32(top),4,region?rgb(0x28a67b):p.muted);
        AeloRPDraw::text("CURRENT REGION",left+16,top,p.muted,true,labelWidth-16);
        display(region?region->getName():"Connecting…",left,baseline,labelWidth,h<170.f?22:w<680.f?31:39,p.ink);
        const S32 coords=baseline-(h<170.f?19:30);
        const auto where=region ? llformat("%d, %d, %d   ·   ",ll_round(pos.mV[VX]),ll_round(pos.mV[VY]),ll_round(pos.mV[VZ])) : std::string();
        AeloRPDraw::icon(Icon::Pin,square(left+7,coords,7),p.muted);
        AeloRPDraw::text(where+mClock,left+19,coords,p.muted,false,labelWidth-19);
        const LLRect enter(left,box.mBottom+48,left+126,box.mBottom+13);
        fill(enter,place(Enter,enter)?p.muted:p.ink,18.f);
        AeloRPDraw::text("Enter world",left+15,enter.getCenterY(),p.paper,true,85);
        AeloRPDraw::icon(Icon::Forward,square(enter.mRight-17,enter.getCenterY(),8),p.paper);
        if (!mPerf.empty())
        {
            const LLRect meter(box.mRight-151,box.mBottom+38,box.mRight-12,box.mBottom+12);
            fill(meter,p.paper%.9f,6.f);
            AeloRPDraw::text(mPerf,meter.getCenterX(),meter.getCenterY(),p.muted,false,129,1);
        }
    }

    void sculpture(S32 index,F32 x,F32 y,F32 radius)
    {
        const F32 t=mTime*.55f;
        const auto& p=mColors;
        if (index==0)
        {
            for (S32 layer=0; layer<6; ++layer)
            {
                const F32 angle=t*.42f+.72f+layer*.045f;
                const F32 lift=(layer-2.5f)*radius*(.24f+.044f*std::sin(t*2.f))+
                    (layer==5?.22f*radius*std::sin(F_PI*mSheet):0.f);
                const auto sheet=[&](F32 a,F32 b){
                    return Point{x+.65f*radius*(a*std::cos(angle)-b*std::sin(angle)),
                        y+lift+.24f*radius*(b*std::cos(angle)+a*std::sin(angle))};};
                gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
                gGL.begin(LLRender::TRIANGLE_FAN);
                gGL.color4fv(p.paper.mV);
                for (const Point& a:{sheet(-1,-1),sheet(1,-1),sheet(1,1),sheet(-1,1)}) gGL.vertex2f(a.x,a.y);
                gGL.end();
                pen(p.ink%.50f);
                for (S32 j=-5; j<=5; ++j)
                {
                    const F32 u=j*.2f;
                    line(sheet(-1,u),sheet(1,u)); line(sheet(u,-1),sheet(u,1));
                }
                endPen();
            }
        }
        else if (index==1)
        {
            const auto fold=[&](F32 u,F32 v){
                const F32 a=(u-.5f)*1.78f,turn=v*F_TWO_PI+.9f*std::sin(3.f*a+t)+1.4f*a*std::sin(F_PI*mTwist);
                const F32 b=(.49f+.29f*a*a)*(1.f+.17f*std::sin(5.f*turn+2.f*a+t*2.f));
                return Point{x+radius*(b*std::cos(turn)+.22f*std::sin(3.3f*u+t)),
                    y+radius*(.78f*a+.32f*b*std::sin(turn)+.08f*std::cos(turn*2.f+t+a*3.f))};};
            pen(p.ink%.59f);
            for (S32 j=0; j<=14; ++j)
            {
                const F32 a=j/14.f;
                curve(40,[&](F32 v){return fold(a,v);});
                if (j) for (S32 rib=0; rib<12; ++rib) line(fold(a,rib/12.f),fold(a-1.f/14.f,rib/12.f));
            }
            endPen();
        }
        else
        {
            pen(p.ink%.54f);
            for (S32 i=0; i<15; ++i)
            {
                const F32 axis=std::cos(i*F_PI/15.f+t*.58f+.5f);
                curve(40,[&](F32 v){
                    const F32 a=radius*.86f*std::sin(v*F_TWO_PI)*axis,b=radius*.86f*std::cos(v*F_TWO_PI);
                    return Point{x+.89f*a+.456f*b,y+.89f*b-.456f*a};});
            }
            const auto orbit=[&](F32 a){return Point{x+radius*1.1f*std::cos(a),
                y+radius*(.36f*std::sin(a)-.39f*std::cos(a))};};
            curve(48,[&](F32 a){return orbit(a*F_TWO_PI);});
            endPen();
            for (S32 j=0; j<3; ++j)
            {
                const auto center=orbit(t+j*F_TWO_PI/3.f);
                if (!j && mBeacon>0.f)
                    dot(center.x,center.y,5+ll_round(7.f*(1.f-mBeacon)),mSignal%(.45f*mBeacon));
                dot(center.x,center.y,4,p.paper); dot(center.x,center.y,3,j?p.ink:mSignal);
            }
        }
    }

    void metrics(S32 left,S32 width,S32 bottom,S32 height)
    {
        static constexpr std::array<const char*,3> headings={"Inventory","Outfits","People"};
        static constexpr std::array<const char*,3> captions={"Items","Saved looks","Online friends"};
        const auto& p=mColors;
        for (S32 i=0; i<3; ++i)
        {
            const S32 l=left+(width-left)*i/3,r=left+(width-left)*(i+1)/3;
            const LLRect area(l,bottom+height,r,bottom);
            const bool hot=place(Items+i,area);
            if (hot) gl_rect_2d(area,p.canvas);
            const bool narrow=r-l<190;
            const S32 pad=narrow?9:17,cap=area.mTop-17;
            const F32 radius=llmin(F32(r-l)*.18f,F32(height-26)*.42f)*(hot && mAnimate?1.06f:1.f);
            const S32 available=r-l-pad-ll_round(2.4f*radius)-10;
            AeloRPDraw::text(headings[i],l+pad,cap,p.ink,true,r-l-2*pad-18,0,narrow);
            AeloRPDraw::icon(Icon::Forward,square(r-pad-6,cap,7),p.muted);
            sculpture(i,r-1.17f*radius-9.f,bottom+.5f*(height-22),radius);
            const S32 size=available<85 ? 17 : available<110 ? 21 : 26;
            display(mCounts[i],l+pad,bottom+(height-10)/2,available,size,p.ink);
            if (height>=83) AeloRPDraw::text(captions[i],l+pad,bottom+17,p.muted,false,available);
            if (i) gl_rect_2d(LLRect(l,bottom+height,l+1,bottom),p.rule);
        }
        gl_rect_2d(LLRect(left,bottom+height,width,bottom+height-1),p.rule);
        gl_rect_2d(LLRect(left,bottom+1,width,bottom),p.rule);
    }

    void entries(S32 left,S32 width,S32 height)
    {
        const auto& p=mColors;
        const S32 middle=left+(width-left)*53/100;
        gl_rect_2d(LLRect(middle,height,middle+1,0),p.rule);
        for (S32 group=0; group<2; ++group)
        {
            const auto& data=group?mMessages:mLandmarks;
            const S32 l=(group?middle:left)+14,r=(group?width:middle)-14;
            const S32 key=group?Chat1:Place1;
            const S32 y=height-19;
            const LLRect all(r-76,height-4,r,y-14);
            const bool show=place(group?AllMessages:AllPlaces,all);
            if (show) fill(all,p.canvas);
            AeloRPDraw::text(group?"Messages":"Landmarks",l,y,p.ink,true,r-l-78,0,false);
            AeloRPDraw::text("View all",r-22,y,p.muted,false,50,2);
            AeloRPDraw::icon(Icon::Forward,square(r-10,y,7),p.muted);
            if (data.empty()) AeloRPDraw::text(group?"No open conversations":"No saved landmarks",l,y-38,p.muted,false,r-l);
            const S32 rows=llclamp((height-38)/38,1,3),stride=(height-38)/rows;
            for (S32 j=0; j<3; ++j)
            {
                if (j>=rows || size_t(j)>=data.size()) { mKeys[key+j]->setVisible(false); continue; }
                const Entry& item=data[j];
                const S32 top=height-36-j*stride,mid=top-stride/2;
                const LLRect row(l,top,r,top-stride);
                const bool hot=place(key+j,row),confirm=!group && mConfirm==item.id;
                if (hot || confirm) fill(row,p.canvas);
                if (j) gl_rect_2d(LLRect(l,top,r,top-1),p.rule);
                const auto portrait=square(l+18,mid,14);
                if (group && item.person.notNull()) AeloAvatarPortrait::draw(item.person,item.name,portrait);
                else
                {
                    fill(portrait,p.rule,group?14.f:5.f);
                    AeloRPDraw::icon(group?Icon::Chat:Icon::Map,square(l+18,mid,9),p.ink);
                }
                const S32 room=r-l-78;
                AeloRPDraw::text(item.name,l+42,mid+8,p.ink,true,room);
                AeloRPDraw::text(confirm?"Confirm teleport":item.detail,l+42,mid-8,p.muted,confirm,room);
                fill(square(r-15,mid,13),hot||confirm?p.ink:p.canvas,13.f);
                AeloRPDraw::icon(Icon::Forward,square(r-15,mid,7),hot||confirm?p.paper:p.ink);
            }
        }
    }
};
}
