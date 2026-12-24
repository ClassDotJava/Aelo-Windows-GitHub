// SPDX-License-Identifier: LGPL-2.1-only
// Included inside Rift. The trail is a session cache. Only explicit saves
// go into the resident's account settings, never into the shared HUD layout.
// The map is a page of RIFT's star atlas: deep sky, the galaxy, a chart with an orbit for every place shown,
// and the chart's own sheets, lenses and bars of light for everything you can press.
struct Stop
{
    std::string title,region;
    LLVector3d position;
    LLUUID picture,item,asset;
    F64 seen=0.;
    S32 visits=1;

    bool positioned() const
    {
        return position.isFinite() && position.mdV[VX]>0. && position.mdV[VY]>0. &&
               position.mdV[VX]<4294967295. && position.mdV[VY]<4294967295. &&
               std::abs(position.mdV[VZ])<10000000.;
    }
    bool usable() const {return !title.empty() && (item.notNull()?asset.notNull():positioned());}
    bool same(const Stop& b) const
    {
        if(item.notNull() || b.item.notNull())return item.notNull() && item==b.item;
        return (position-b.position).length()<5.;
    }
    LLSD encode() const
    {
        LLSD row;
        row["title"]=title;row["region"]=region;row["at"]=ll_sd_from_vector3d(position);
        row["picture"]=picture;row["seen"]=seen;row["item"]=item;row["asset"]=asset;
        return row;
    }
    static Stop decode(const LLSD& row)
    {
        Stop p;
        if(!row.isMap())return p;
        p.title=row["title"].asString();p.region=row["region"].asString();
        if(row["at"].isArray() && row["at"].size()==3)p.position=ll_vector3d_from_sd(row["at"]);
        p.picture=row["picture"].asUUID();p.seen=row["seen"].asReal();
        p.item=row["item"].asUUID();p.asset=row["asset"].asUUID();
        if(!std::isfinite(p.seen) || p.seen<0.)p.seen=0.;
        return p;
    }
};
using Stops=std::vector<Stop>;
struct Route {std::string name; Stops stops;};

class Starfall final : public LLPanel
{
    enum : S32 {Trail,Planets,Holes,Routes,Home,Exit,Prev,More,Fly,Keep,Append,SaveTrail,
                RouteLeft,RouteRight,Drop,Cancel,Submit,Less,Extra,TracePath,Anchor,Pick,Target=Pick+6};
    enum class Form {None,CopyTrail,AddStop,Delete,Sketch};
    static constexpr S32 perPage=6,maxStops=96,maxPlanets=384,maxRoutes=48;
    static constexpr const char* titles[]={"Trail","Planets","Wormholes","Routes","Home","Close Starfall",
        "Previous page","Next page","Teleport","Save planet","Add to route","Save trail",
        "Previous route","Next route","Delete route","Cancel","Save","Previous choice","Next choice","Draw a route","Save your current location"};
    static constexpr const char* storeKey="AeloRiftStarfall";
    std::array<LLButton*,Target> mButton{};
    std::array<LLRect,Target> mZone{};
    std::array<F32,Target> mOver{};
    LLLineEditor* mRouteName=nullptr;
    Sheet mBodies{{"aurexa/signature/rift-planets.png"},16,16};
    Sheet mDeep{{"aurexa/signature/rift-starfall-sky.png"},1,1};
    Sheet mPaper{{"aurexa/signature/rift-atlas-chart.png"},1,1};
    Sheet mCrest{{"aurexa/signature/rift-nexus.png"},4,16};
    std::function<void()> mBack;
    LLUUID mOwner;
    Stop mOrigin,mCatch,mHome;
    Stops mSketch,mSaved,mTrail,mVisits,mList;
    std::vector<Route> mRoutes;
    Form mForm=Form::None;
    S32 mTab=Trail,mRoute=0,mChoice=0,mIndex=0,mFirst=0,mHot=-1,mPreview=-1;
    S32 mW=0,mH=0,mMouseX=-1000,mMouseY=0;
    LLRect mMap,mSide,mDialog,mComet;
    S32 mBurstX=0,mBurstY=0,mNextStop=-1,mFlightStop=-1;
    F32 mBurst=-1.f,mOrbitStart=-1.f;
    F64 mFlightStart=0.;
    std::string mFlightRoute;
    bool mDrawing=false,mStroke=false,mMotion=true,mStack=false,mQueued=false,mChoosingHome=false;
    S32 mStrokeX=0,mStrokeY=0;
    F32 mLife=0.f,mTime=0.f,mOpened=0.f,mCatchTime=-1.f,mReady=-1.f;
    F64 mNow=0.,mStarted=0.,mConfirm=0.,mUntil=0.,mLastHover=-1.,mNextPreview=0.;
    std::string mNote;
    boost::signals2::scoped_connection mSuccess,mFailure,mPurge;
    static bool allowed() {return gAgentID.notNull() && gAgent.getRegion() && !AurexaRLV::blocked("showloc");}
    bool valid() const {return mOwner==gAgentID && allowed();}
    static bool inventory() {return !AurexaRLV::blocked("showinv") && gInventory.isInventoryUsable();}
    static bool landmark(const Stop& p)
    {
        if(!inventory() || p.item.isNull())return false;
        const auto* obj=gInventory.getItem(p.item);
        const auto trash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
        return obj && !obj->getIsLinkType() && obj->getType()==LLAssetType::AT_LANDMARK &&
               obj->getAssetUUID()==p.asset && p.asset.notNull() &&
               (trash.isNull() || !gInventory.isObjectDescendentOf(p.item,trash));
    }
    static bool visibleStop(const Stop& p) {return p.item.isNull() || landmark(p);}
    static Stop here(const LLVector3d& at)
    {
        Stop p;
        if(!allowed())return p;
        auto* parcels=LLViewerParcelMgr::getInstance();
        p.region=gAgent.getRegion()->getName();
        p.title=parcels->getAgentParcelName();
        if(p.title.empty())p.title=p.region;
        if(const auto* parcel=parcels->getAgentParcel())p.picture=parcel->getSnapshotID();
        p.position=at;p.seen=LLDate::now().secondsSinceEpoch();
        return p;
    }
    void resetFlight()
    {
        mOrigin={};mCatch={};mQueued=false;mOrbitStart=mBurst=mCatchTime=mReady=-1.f;mNextStop=-1;
    }
    void forget()
    {
        resetFlight();mFlightStop=-1;mFlightRoute.clear();
        mTrail.clear();mVisits.clear();mList.clear();mConfirm=0.;mNote.clear();
    }
    void load()
    {
        forget();mSaved.clear();mRoutes.clear();mOwner=gAgentID;mRoute=0;
        if(!valid())return;
        const LLSD record=gSavedPerAccountSettings.getLLSD(storeKey);
        if(record["owner"].asUUID()!=mOwner)return;
        const auto read=[](const LLSD& list,S32 limit,Stops& into){
            if(!list.isArray())return;
            for(S32 i=0;i<llmin(limit,S32(list.size()));++i)
            {
                const Stop p=Stop::decode(list[i]);
                if(p.usable())into.push_back(p);
            }
        };
        read(record["planets"],maxPlanets,mSaved);
        const LLSD& routes=record["routes"];
        if(!routes.isArray())return;
        for(S32 i=0;i<llmin(maxRoutes,S32(routes.size()));++i)
        {
            Route group{routes[i]["name"].asString(),{}};
            read(routes[i]["stops"],maxStops,group.stops);
            if(!group.name.empty() && !group.stops.empty())mRoutes.push_back(std::move(group));
        }
    }
    void persist()
    {
        if(!valid())return;
        LLSD record;
        record["owner"]=mOwner;
        for(const auto& p:mSaved)record["planets"].append(p.encode());
        for(const auto& group:mRoutes)
        {
            LLSD row;
            row["name"]=group.name;
            for(const auto& p:group.stops)row["stops"].append(p.encode());
            record["routes"].append(row);
        }
        gSavedPerAccountSettings.setLLSD(storeKey,record);
    }
    void arrive(const LLVector3d& at)
    {
        const Stop from=mOrigin;mOrigin={};
        const S32 step=mFlightStop;mFlightStop=-1;
        if(!valid() || !from.usable() || LLFrameTimer::getElapsedSeconds()-mStarted>180.)return;
        Stop to=here(at);
        if(!to.usable() || (to.position-from.position).length()<.5)return;
        mTrail.insert(mTrail.begin(),from);
        if(mTrail.size()>size_t(maxStops))mTrail.pop_back();
        // Group small landing offsets, but keep different shops in one region distinct.
        const auto old=std::find_if(mVisits.begin(),mVisits.end(),[&](const Stop& p){
            return p.region==to.region && p.title==to.title && (p.position-to.position).length()<32.;
        });
        if(old!=mVisits.end()){to.visits=old->visits+1;mVisits.erase(old);}
        mVisits.insert(mVisits.begin(),to);
        if(mVisits.size()>size_t(maxStops))mVisits.pop_back();
        // Resume a route only after the simulator acknowledges a successful hop.
        // No further travel is issued without another explicit confirmation.
        if(step>=0 && mRoute<S32(mRoutes.size()) && mRoutes[mRoute].name==mFlightRoute &&
           step<S32(mRoutes[mRoute].stops.size()))
            mNextStop=step;
        mCatch=from;mQueued=true;mCatchTime=mReady=-1.f;
    }
    void note(const std::string& s){mNote=s;mUntil=mNow+2.7;}
    S32 saved(const Stop& place) const
    {
        for(S32 i=0;i<S32(mSaved.size());++i)if(mSaved[i].same(place))return i;
        return -1;
    }
    bool save(const Stop& p)
    {
        if(!valid() || !p.usable() || !visibleStop(p))return false;
        const S32 i=saved(p);
        if(i>=0)mSaved[i]=p;
        else if(mSaved.size()<size_t(maxPlanets))mSaved.insert(mSaved.begin(),p);
        else return false;
        persist();playSignature("catch");return true;
    }
    void favorites()
    {
        if(!inventory())return;
        const auto folder=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
        if(folder.isNull())return;
        LLInventoryModel::cat_array_t* sub=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        gInventory.getDirectDescendentsOf(folder,sub,items);
        if(!items)return;
        for(const auto& item:*items)
        {
            if(!item || item->getType()!=LLAssetType::AT_LANDMARK)continue;
            const auto* obj=item->getIsLinkType()?gInventory.getItem(item->getLinkedUUID()):item.get();
            if(!obj)continue;
            Stop p;
            p.item=obj->getUUID();p.asset=obj->getAssetUUID();p.title=obj->getName();
            p.picture=obj->getThumbnailUUID();
            if(p.usable() && landmark(p) && saved(p)<0)mList.push_back(p);
        }
    }
    void rebuildStops(S32 select=0)
    {
        mList.clear();mConfirm=0.;mChoosingHome=false;mPreview=-1;mOrbitStart=-1.f;
        if(!valid())return;
        if(mTab==Trail)
        {
            mList=mTrail;
            // Older trips are read in place from the viewer's own history.
            const auto& archive=LLTeleportHistoryStorage::getInstance()->getItems();
            for(auto it=archive.rbegin();it!=archive.rend() && mList.size()<size_t(maxStops);++it)
            {
                Stop p;p.position=it->mGlobalPos;p.title=it->mTitle;p.seen=it->mDate.secondsSinceEpoch();
                if(!p.usable() || (p.position-gAgent.getPositionGlobal()).length()<5.)continue;
                if(std::none_of(mList.begin(),mList.end(),[&](const Stop& q){return p.same(q);}))mList.push_back(p);
            }
        }
        if(mTab==Planets){mList=mSaved;favorites();}
        if(mTab==Holes)
        {
            mList=mVisits;
            std::stable_sort(mList.begin(),mList.end(),[](const Stop& a,const Stop& b){return a.visits>b.visits;});
        }
        if(mTab==Routes && !mRoutes.empty())
        {
            mRoute=llclamp(mRoute,0,S32(mRoutes.size())-1);
            mList=mRoutes[mRoute].stops;
        }
        mIndex=llclamp(select,0,llmax(0,S32(mList.size())-1));mFirst=mIndex/perPage*perPage;
        mOpened=mTime;layout();
    }
    // Resolve just the inspected landmark. No per-frame inventory scan and
    // no callbacks retaining the HUD if the user closes it during a fetch.
    void updatePreview()
    {
        if(mDrawing || mForm!=Form::None || mNextPreview>mNow)return;
        const bool hover=mPreview>=0 && !pending();
        const S32 i=hover?mPreview:mIndex;
        if((!hover && mChoosingHome) || i<0 || i>=S32(mList.size()))return;
        auto& p=mList[i];
        if(!visibleStop(p))return;
        mNextPreview=mNow+.4;
        if(p.item.notNull() && !p.positioned())
        {
            auto* lm=gLandmarkList.getAsset(p.asset);
            LLVector3d at;
            if(!lm || !lm->getGlobalPos(at))return;
            p.position=at;
        }
        if(!p.positioned())return;
        const auto nearby=[&](const LLVector3d& at){return (p.position-at).length()<16.;};
        for(const auto* stops:{&mVisits,&mTrail})
            for(const auto& place:*stops)
                if(nearby(place.position))
                {
                    p.seen=llmax(p.seen,place.seen);
                    if(p.picture.isNull())p.picture=place.picture;
                    if(p.region.empty())p.region=place.region;
                    break;
                }
        const auto& archive=LLTeleportHistoryStorage::getInstance()->getItems();
        for(auto it=archive.rbegin();it!=archive.rend() && it->mDate.secondsSinceEpoch()>p.seen;++it)
            if(nearby(it->mGlobalPos)){p.seen=it->mDate.secondsSinceEpoch();break;}
    }
    const Stop* selected() const
    {
        if(mChoosingHome)return &mHome;
        return mIndex<S32(mList.size())?&mList[mIndex]:nullptr;
    }
    S32 count() const {return llmin(perPage,S32(mList.size())-mFirst);}
    bool pending() const {return mConfirm>mNow;}
    void travel()
    {
        const auto* target=selected();
        if(!target || !valid() || !visibleStop(*target) || (!mChoosingHome && !target->usable()))
            return note("Destination unavailable");
        const bool lm=mChoosingHome || target->item.notNull();
        if(AurexaRLV::blocked(lm?"tplm":"tploc") || (gAgent.isSitting() && AurexaRLV::blocked("unsit")))return note("Teleport restricted");
        if(gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE || LLViewerParcelMgr::getInstance()->getTeleportInProgress())
            return note("Teleport in progress");
        if(!pending()){mConfirm=mNow+5.;playSignature("select",2);return;}
        const Stop place=*target;
        const bool home=mChoosingHome;
        mFlightStop=-1;
        if(!home && mTab==Routes && mRoute<S32(mRoutes.size()))
        {
            mFlightRoute=mRoutes[mRoute].name;
            mFlightStop=mIndex+1;mFlightStart=mNow;
        }
        mBack();
        if(home)gAgent.teleportHome();
        else if(lm)gAgent.teleportViaLandmark(place.asset);
        else gAgent.teleportViaLocation(place.position);
    }
    void form(Form next)
    {
        mForm=next;mConfirm=0.;mNote.clear();
        mChoice=next==Form::CopyTrail?llmin(maxStops,llmin(S32(mList.size()),mTrail.empty()?perPage:S32(mTrail.size()))):0;
        const bool naming=next==Form::AddStop || next==Form::CopyTrail || next==Form::Sketch;
        if(naming)mRouteName->setText(std::string());
        else if(mRouteName->hasFocus())mRouteName->setFocus(false);
        layout();
        if(naming)mRouteName->setFocus(true);
    }
    void submit()
    {
        if(!valid() || mForm==Form::None)return;
        if(mForm==Form::Delete)
        {
            if(!mRoutes.empty())mRoutes.erase(mRoutes.begin()+mRoute);
            mRoute=0;persist();form(Form::None);rebuildStops();playSignature("back");return;
        }
        Stops stops;
        if(mForm==Form::Sketch)stops=mSketch;
        else if(mForm==Form::CopyTrail)
        {
            if(mChoice<=0 || mChoice>S32(mList.size()))return;
            for(S32 n=mChoice;n>0;--n)stops.push_back(mList[n-1]);
        }
        else if(selected() && visibleStop(*selected()))stops.push_back(*selected());
        if(stops.empty())return note("Choose an available stop");
        if(mForm==Form::AddStop && mChoice>0)
        {
            auto& group=mRoutes[mChoice-1];
            if(group.stops.size()>=size_t(maxStops))return note("Route is full");
            group.stops.push_back(stops.front());mRoute=mChoice-1;
        }
        else
        {
            if(mRoutes.size()>=size_t(maxRoutes))return note("Route library is full");
            std::string name=mRouteName->getText();LLStringUtil::trim(name);
            if(name.empty())return note("Name your route");
            if(std::any_of(mRoutes.begin(),mRoutes.end(),[&](const Route& g){return g.name==name;}))
                return note("That name is already in use");
            mRoutes.push_back({name,std::move(stops)});mRoute=S32(mRoutes.size())-1;
        }
        mSketch.clear();mDrawing=false;persist();mTab=Routes;form(Form::None);rebuildStops(S32(mRoutes[mRoute].stops.size())-1);
        playSignature("catch");note("Constellation saved");
    }
    void endStroke()
    {
        mStroke=false;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void trace(S32 id)
    {
        if(id<Pick || id>=Pick+count() || mSketch.size()>=size_t(maxStops))return;
        const auto& p=mList[mFirst+id-Pick];
        if(!visibleStop(p) || (!mSketch.empty() && mSketch.back().same(p)))return;
        mSketch.push_back(p);
        playSignature("select",S32(mSketch.size()-1)%6);
    }
    // Pointer events can span several targets at low frame rates. Follow the
    // segment in order and keep the drag origin separate from the hover cursor.
    void followStroke(S32 x,S32 y)
    {
        const S32 dx=x-mStrokeX,dy=y-mStrokeY;
        const S32 steps=llclamp((llmax(std::abs(dx),std::abs(dy))+5)/6,1,2048);
        for(S32 i=1;i<=steps;++i)
            trace(hit(mStrokeX+ll_round(F32(dx)*i/steps),mStrokeY+ll_round(F32(dy)*i/steps)));
        mStrokeX=mMouseX=x;mStrokeY=mMouseY=y;
    }
    void flip(S32 delta)
    {
        if(mList.empty() || mForm!=Form::None || mStroke)return;
        const S32 pages=(S32(mList.size())+perPage-1)/perPage;
        if(pages<=1)return;
        mIndex=mFirst=((mFirst/perPage+delta+pages)%pages)*perPage;
        mPreview=-1;mChoosingHome=false;mConfirm=0.;mOpened=mTime;mOrbitStart=-1.f;playSignature("shift");layout();
    }
    void cancel()
    {
        if(mForm!=Form::None)form(Form::None);
        else if(mDrawing){endStroke();mDrawing=false;mSketch.clear();layout();}
        else if(pending())mConfirm=0.;
        else mBack();
        playSignature("back");
    }
    void selectAction(S32 id)
    {
        if(!getVisible() || !valid() || id<0 || id>=Target || mZone[id].isEmpty())return;
        mNote.clear();
        if(id==Exit || id==Cancel)return cancel();
        if(id==Submit && mForm!=Form::None)return submit();
        if(id==Fly)return travel();
        mConfirm=0.;mPreview=-1;mOrbitStart=-1.f;
        if(id<Home){mTab=id;rebuildStops();playSignature("shift");return;}
        if(id==Prev || id==More)return flip(id==Prev?-1:1);
        if(id==Anchor)
        {
            if(gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE || LLViewerParcelMgr::getInstance()->getTeleportInProgress())
                return note("Wait for arrival");
            const Stop now=here(gAgent.getPositionGlobal());
            if(!now.usable())return note("Location unavailable");
            const bool known=saved(now)>=0;
            if(!save(now))return note("Planet library full");
            rebuildStops(saved(now));
            mOrbitStart=mTime;
            note(known?"Planet updated":"Saved to Planets");
            return;
        }
        if(id==TracePath)
        {
            mDrawing=true;mChoosingHome=false;mSketch.clear();layout();playSignature("starmap");return;
        }
        if(id>=Pick)
        {
            if(mDrawing)return trace(id);
            mIndex=mFirst+id-Pick;mChoosingHome=false;playSignature("select",id-Pick);
        }
        else if(id==Home){mChoosingHome=!mChoosingHome;playSignature("select",0);}
        else if(id==Submit && mDrawing)
        {
            if(mSketch.empty())return note("Connect at least one stop");
            return form(Form::Sketch);
        }
        else if(id==Drop)return form(Form::Delete);
        else if(id==Append)return form(Form::AddStop);
        else if(id==SaveTrail)return form(Form::CopyTrail);
        else if(id==RouteLeft || id==RouteRight)
        {
            const S32 n=S32(mRoutes.size());
            if(n>0){mRoute=(mRoute+n+(id==RouteRight?1:-1))%n;rebuildStops();}
            return;
        }
        else if(id==Keep && selected())
        {
            const Stop p=*selected();
            if(mTab==Routes)
            {
                auto& stops=mRoutes[mRoute].stops;
                if(stops.size()==1)return form(Form::Delete);
                stops.erase(stops.begin()+mIndex);persist();rebuildStops(mIndex);return;
            }
            const S32 index=saved(p);
            if(index>=0)
            {
                mSaved.erase(mSaved.begin()+index);persist();playSignature("back");
                if(mTab==Planets)rebuildStops(mIndex);
                note("Removed from saved planets");
            }
            else note(save(p)?"Saved to Planets":"Unable to save planet");
        }
        else if(id==Less || id==Extra)
        {
            const S32 step=id==Extra?1:-1;
            if(mForm==Form::CopyTrail)mChoice=llclamp(mChoice+step,1,S32(mList.size()));
            else if(mForm==Form::AddStop)
            {
                const S32 n=S32(mRoutes.size())+1;
                mChoice=(mChoice+n+step)%n;
            }
            else if(mDrawing && !mSketch.empty())mSketch.pop_back();
            playSignature("select",0);
        }
        layout();
    }
    S32 hit(S32 x,S32 y) const
    {
        for(S32 i=0;i<Target;++i)if(!mZone[i].isEmpty() && mZone[i].pointInRect(x,y))return i;
        return -1;
    }
    LLRect node(S32 i) const
    {
        constexpr F32 xs[]={.15f,.325f,.59f,.835f,.63f,.30f},ys[]={.60f,.79f,.735f,.535f,.25f,.28f};
        const S32 w=mMap.getWidth(),h=mMap.getHeight();
        const bool grid=h<190 || w<430;
        const S32 x=mMap.mLeft+(grid?(2*(i%3)+1)*w/6:ll_round(w*xs[i]));
        const S32 y=mMap.mBottom+(grid?(i<3?3:1)*h/4:ll_round(h*ys[i]));
        return centered(x,y,llmin(120,w/(grid?4:6)),llmin(88,grid?(h-8)/2:3*h/10));
    }
    bool centralAnchor() const {return mMap.getWidth()>=430 && mMap.getHeight()>=380;}
    S32 lensRadius() const {return ll_round(.053f*llmin(mMap.getWidth(),mMap.getHeight()));}
    void layout()
    {
        mZone.fill(LLRect());
        mStack=mW<800 || mH<520;
        mMap=LLRect(12,mH-(mStack?91:108),mStack?mW-12:mW-328,mStack?119:74);
        const S32 cx=mW/2,cy=mH/2,l=mMap.mLeft,r=mMap.mRight;
        // The sheet is as tall as what it says, so the sky stays open under it.
        mSide=mStack?LLRect(10,112,mW-10,48):LLRect(mW-314,mH-110,mW-24,llmax(75,mH-658));
        const bool naming=mForm==Form::CopyTrail || mForm==Form::Sketch || (mForm==Form::AddStop && mChoice==0);
        if(!naming && mRouteName->hasFocus())mRouteName->setFocus(false);
        mRouteName->setVisible(naming);
        if(mForm!=Form::None)
        {
            const S32 w=llmin(388,mW-22);
            mDialog=centered(cx,cy,w,252);
            if(naming)mRouteName->setShape(centered(cx,cy-17,w-46,36));
            if(mForm==Form::CopyTrail || (mForm==Form::AddStop && !mRoutes.empty()))
            {
                mZone[Less]=centered(cx-w/2+40,cy+39,38,38);
                mZone[Extra]=centered(cx+w/2-40,cy+39,38,38);
            }
            mZone[Cancel]=centered(cx-w/4+9,cy-89,w/2-26,38);
            mZone[Submit]=centered(cx+w/4-9,cy-89,w/2-26,38);
        }
        else
        {
            const S32 pitch=llmin(119,(mW-12)/4);
            for(S32 i=0;i<4;++i)mZone[i]=centered((mStack?cx-2*pitch:20)+i*pitch+pitch/2,mH-(mStack?67:78),pitch-3,36);
            if(!mDrawing)mZone[Home]=centered(mW-110,mH-26,94,40);
            mZone[Exit]=centered(mW-33,mH-26,43,40);
            for(S32 i=0;i<count();++i)mZone[Pick+i]=node(i);
            const S32 base=mStack?23:38;
            if(S32(mList.size())>perPage)
            {
                mZone[Prev]=centered(l+17,base,34,36);
                mZone[More]=centered(l+85,base,34,36);
            }
            if(mDrawing)
            {
                const S32 buttonWidth=llmin(112,(r-l-110)/3);
                for(S32 i=0;i<3;++i)
                    mZone[i==0?Submit:i==1?Less:Cancel]=centered(r-buttonWidth/2-i*buttonWidth,base,buttonWidth-3,36);
            }
            else
            {
                const S32 width=llmin(135,(r-l-106)/2);
                mZone[TracePath]=centered(r-width/2,base,width-3,36);
                if(mTab==Planets)
                {
                    // The centre of the lens doubles as the current position.
                    // On short maps keep its hit box out of the six-star grid.
                    const S32 x=mMap.getCenterX(),y=mMap.getCenterY(),rad=lensRadius();
                    mZone[Anchor]=centralAnchor()?LLRect(x-49,y+rad+8,x+49,y-rad-28):
                        centered(r-width*3/2,base,width-3,36);
                }
                if(mTab==Trail && !mList.empty())mZone[SaveTrail]=centered(r-width*3/2,base,width-3,36);
                if(mTab==Routes && !mRoutes.empty())
                {
                    const S32 at=mW<630?74:cx;
                    mZone[RouteLeft]=centered(at-49,mH-25,34,36);
                    mZone[RouteRight]=centered(at+49,mH-25,34,36);
                    mZone[Drop]=centered(at,mH-25,60,32);
                }
                if(selected())
                {
                    const S32 mid=mSide.getCenterX();
                    if(mStack)
                    {
                        const S32 w=llmin(132,(mW-30)/3);
                        mZone[Fly]=centered(mW-14-w/2,80,w,43);
                        if(!mChoosingHome)
                        {
                            mZone[Keep]=centered(15+w/2,65,w-4,30);
                            mZone[Append]=centered(15+w*3/2,65,w-4,30);
                        }
                    }
                    else
                    {
                        mZone[Fly]=centered(mid,mSide.mBottom+43,246,44);
                        if(!mChoosingHome)
                        {
                            mZone[Keep]=centered(mid-64,mSide.mBottom+96,118,38);
                            mZone[Append]=centered(mid+64,mSide.mBottom+96,118,38);
                        }
                    }
                }
            }
        }
        for(S32 i=0;i<Target;++i)
        {
            const auto& box=mZone[i];
            if(!box.isEmpty() && mButton[i]->getRect()!=box)mButton[i]->setShape(box);
            if(mButton[i]->getVisible()!=!box.isEmpty())mButton[i]->setVisible(!box.isEmpty());
        }
    }
    const LLColor4 frost=rgb(0x9CEEFF),dawn=rgb(0xFFBF97),sky=rgb(0x050616),well=rgb(0x10122A);
    // A bar of night under a hairline, where a whole sheet of the chart would be too much.
    static void glass(const LLRect& box,F32 r,const LLColor4& c)
    {
        AurexaProfileDraw::rounded(box,r,Chart::lilac%.46f,Chart::iris%.2f);
        AurexaProfileDraw::rounded(Chart::inner(box,1),llmax(1.f,r-1.f),c,AurexaProfileDraw::mix(c,Chart::abyss,.45f));
    }
    static S32 inkWidth(const std::string& words,F32 scale)
    {
        return ll_round(LLFontGL::getFontSansSerifBold()->getWidthF32(words)*scale);
    }
    // The corners of a plate, marked the way a chart marks them.
    static void brackets(const LLRect& r,S32 reach,const LLColor4& c)
    {
        for(S32 i=0;i<4;++i)
        {
            const S32 x=i%2?r.mRight:r.mLeft,y=i/2?r.mBottom:r.mTop,sx=i%2?-1:1,sy=i/2?1:-1;
            gl_rect_2d(llmin(x,x+reach*sx),y+(sy>0?2:0),llmax(x,x+reach*sx),y-(sy>0?0:2),c);
            gl_rect_2d(x-(sx>0?0:2),llmax(y,y+reach*sy),x+(sx>0?2:0),llmin(y,y+reach*sy),c);
        }
    }
    // The winged crystal that rests on the head of a sheet.
    void crest(S32 x,S32 top,F32 width)
    {
        mCrest.batch([&](auto quad){quad(S32(std::fmod(mTime,3.2f)*20.f)%64,F32(x),F32(top)+2.f,width,width*.25f,LLColor4::white);});
    }
    // A wide key is a bar of light, a small one is a lens.
    void keycap(S32 id,const std::string& label,bool bright=false)
    {
        const auto& b=mZone[id];
        if(b.isEmpty())return;
        const F32 hot=mOver[id];
        const bool down=gFocusMgr.getMouseCapture()==mButton[id];
        const bool round=b.getWidth()<=46;
        if(round)Chart::lens(F32(b.getCenterX()),F32(b.getCenterY()),llmin(b.getWidth(),b.getHeight())*.5f-3.f,hot,Chart::lilac,mTime);
        else Chart::pill(b,bright,hot,down,mTime,mButton[id]->hasFocus());
        textAt(label,b.getCenterX(),b.getCenterY()-(down?1:0),b.getWidth()-8,bright && !round?Chart::abyss:ink,
               round?1.15f:b.getWidth()<90?.88f:1.f,true,true);
    }
    void body(S32 kind,S32 x,S32 y,F32 size,F32 phase=0.f)
    {
        const F32 speed=kind>=6?14.f:8.f;
        mBodies.at(kind*32+S32(std::fmod(mTime*speed+phase,32.f)),F32(x),F32(y),size,LLColor4::white);
    }
    S32 kindAt(S32 index) const
    {
        if(mTab==Holes)return 6;
        if(mTab==Trail)return 7;
        return 1+index%5;
    }
    std::string when(F64 seen) const
    {
        if(seen<=0.)return "No recent visit";
        const F64 elapsed=llmax(0.,LLDate::now().secondsSinceEpoch()-seen);
        if(elapsed<60.)return "Just visited";
        if(elapsed<3600.)return std::to_string(S32(elapsed/60.))+" min ago";
        if(elapsed<86400.)return std::to_string(S32(elapsed/3600.))+" h ago";
        return std::to_string(S32(elapsed/86400.))+" d ago";
    }
    // What a place says under its name on the map.
    std::string hint(const Stop& p,bool shown) const
    {
        if(!shown)return {};
        if(mTab==Holes)return std::to_string(p.visits)+(p.visits==1?" arrival":" arrivals");
        if(mTab==Planets && p.item.notNull())return "Landmark";
        if(mTab==Planets || p.seen<=0.)return p.region;
        return when(p.seen);
    }
    // How much there is on this page of the atlas.
    std::string tally() const
    {
        if(mDrawing)return "Connect the stops in order";
        const S32 n=mTab==Routes?S32(mRoutes.size()):S32(mList.size());
        if(n<=0)return "Nothing here yet";
        const char* one=mTab==Trail?" recent place":mTab==Planets?" saved place":mTab==Holes?" place visited":" route";
        const char* many=mTab==Trail?" recent places":mTab==Planets?" saved places":mTab==Holes?" places visited":" routes";
        return std::to_string(n)+(n==1?one:many);
    }
    void drawDetail()
    {
        const S32 x=mSide.getCenterX(),y=mSide.getCenterY(),left=mSide.mLeft+22,t=mSide.mTop,w=mSide.getWidth()-44;
        if(mStack)glass(mSide,13.f,well%.95f);
        else
        {
            Chart::paper(mPaper,mSide,mTime,mDrawing?dawn:Chart::lilac,.3f);
            crest(x,t,llmin(188.f,mSide.getWidth()*.66f));
        }
        if(mDrawing)
        {
            textAt("Drawing a route",x,mStack?y+12:t-40,w,dawn,1.14f,true,true);
            textAt(std::to_string(mSketch.size())+" stops  ·  Drag or tap in order",x,mStack?y-11:t-66,w,ink,1.f,true,true);
            if(!mStack)
            {
                Chart::ray(F32(x),F32(t-85),w*.5f,dawn%.7f,mTime);
                const S32 first=llmax(0,S32(mSketch.size())-(mSide.getHeight()-126)/36);
                for(S32 j=first;j<S32(mSketch.size());++j)
                {
                    const S32 line=t-112-36*(j-first);
                    if(j>first)gl_rect_2d(left+9,line+27,left+10,line+10,dawn%.45f);
                    Finish::diamond(left+9,line,9,dawn);
                    textAt(std::to_string(j+1),left+9,line,18,sky,.8f,true,true);
                    textAt(visibleStop(mSketch[j])?mSketch[j].title:"Unavailable",left+30,line,w-30,ink);
                }
            }
            return;
        }
        const bool hovering=mPreview>=0 && mPreview<S32(mList.size()) && !pending();
        const Stop* stop=hovering?&mList[mPreview]:selected();
        if(!stop)
        {
            const char* empty=mTab==Trail?"Your next trip starts here":mTab==Planets?"Save here or catch a shooting star":
                              mTab==Holes?"Teleport to discover wormholes":"Draw a route from your trail";
            if(!mStack)
            {
                haze(F32(x),F32(y+36),104.f,104.f,Chart::amethyst%.34f);
                orbitLine(F32(x),F32(y+36),88.f,88.f,0,mTime*.35f,2.4f,Chart::lilac%.55f);
                body(mTab==Holes?6:2,x,y+36,142.f);
            }
            textAt(empty,x,y-(mStack?0:65),w,soft,1.f,true,true);return;
        }
        const bool home=mChoosingHome && !hovering;
        const bool ok=visibleStop(*stop);
        const S32 index=hovering?mPreview:mIndex;
        const std::string name=ok?stop->title:"Unavailable";
        const bool route=mTab==Routes && !mRoutes.empty() && !home;
        std::string subtitle=home?"Your home point":route?mRoutes[mRoute].name:
            mTab==Holes?std::to_string(stop->visits)+" arrivals this session":stop->item.notNull()?"Landmark":stop->region;
        // A place the viewer's own history remembers has no region to show, so the sheet says which page it is on.
        if(subtitle.empty())subtitle=mTab==Trail?"On your trail":mTab==Planets?"Saved place":mTab==Holes?"Wormhole":"Route stop";
        const S32 picH=llclamp(mSide.getHeight()-292,90,200);
        const LLRect photo=mStack?LLRect(mSide.mLeft+6,t-6,mSide.mLeft+52,t-30):LLRect(left,t-34,left+w,t-34-picH);
        bool real=false;
        if(!mStack)Chart::well(photo,mTime);
        if(ok && !home && stop->picture.notNull())
        {
            auto* image=LLViewerTextureManager::getFetchedTexture(stop->picture,FTT_DEFAULT,true,LLGLTexture::BOOST_UI);
            if(image)
            {
                image->addTextureStats(F32(photo.getWidth()*photo.getHeight()));
                if(image->hasGLTexture() && image->getFullWidth()>0 && image->getFullHeight()>0)
                {
                    const auto clip=AurexaProfileDraw::clippedCover(LLRectf(0.f,1.f,1.f,0.f),
                        image->getFullWidth(),image->getFullHeight(),photo.getWidth(),photo.getHeight());
                    AurexaProfileDraw::rounded(mStack?photo:Chart::inner(photo,1),mStack?5.f:3.f,LLColor4::white,LLColor4::white,image,clip);
                    real=true;
                }
            }
        }
        if(real && !mStack)brackets(photo,10,frost%.9f);
        if(!real)
        {
            if(mStack)glass(photo,10.f,sky);
            if(ok)body(home?0:kindAt(index),photo.getCenterX(),photo.getCenterY(),mStack?26.f:F32(llmin(picH,w)-16),F32(index%32));
        }
        const std::string time=ok?when(stop->seen):"";
        if(mStack)
        {
            const S32 end=mZone[Fly].mLeft;
            textAt(name,mSide.mLeft+58,t-16,mW>535?225:end-mSide.mLeft-62,ink,.95f,true);
            if(mW>535)textAt(time,mSide.mLeft+290,t-17,end-mSide.mLeft-294,soft,.9f);
        }
        else
        {
            const S32 below=photo.mBottom;
            LLStringUtil::toUpper(subtitle);
            textAt(ok?subtitle:"",left,below-22,w,frost,.84f,true);
            textAt(name,left,below-49,w,ink,1.35f,true);
            if(mSide.getHeight()<430)textAt(time,left,below-78,w,soft,1.f);
            else
            {
                Chart::rule(F32(left),F32(below-70),F32(w),Chart::lilac%.6f,mTime);
                S32 line=below-93;
                const auto fact=[&](const char* what,const std::string& value)
                {
                    if(value.empty() || line<mSide.mBottom+128)return;
                    Finish::diamond(left+4,line,3,frost);
                    textAt(what,left+16,line,86,soft,.92f);
                    textAt(value,left+104,line,w-104,ink,.96f,true);
                    line-=25;
                };
                if(ok && stop->seen>0.)fact("Last visit",time);
                if(route)fact("Stop",std::to_string(index+1)+" of "+std::to_string(mList.size()));
                if(ok && stop->positioned())
                {
                    const auto& xyz=stop->position.mdV;
                    fact("Position",std::to_string(S32(std::fmod(xyz[0],256.)))+", "+
                        std::to_string(S32(std::fmod(xyz[1],256.)))+", "+std::to_string(ll_round(F32(xyz[2]))));
                }
            }
        }
        const auto* p=selected();
        if(p)
        {
            keycap(Keep,mTab==Routes?"Remove":saved(*p)>=0?"Unsave":"Save planet");
            keycap(Append,"+ Route");
            keycap(Fly,pending()?"Confirm":mChoosingHome?"Go home":"Teleport",true);
        }
    }
    // The chart laid over the galaxy: a graduated rim, the hours of the sky and the ring where the map begins.
    void drawChart(F32 cx,F32 cy,F32 rx,F32 ry)
    {
        const auto line=Chart::lilac;
        {
            CrystalCut marks(mTime);
            for(S32 i=0;i<24;++i)
            {
                const F32 a=i*F_TWO_PI/24.f,u=std::cos(a),v=std::sin(a);
                const F32 x1=cx+rx*.9f*u,y1=cy+ry*.9f*v;
                const auto tip=line%(i%6?.13f:.26f);
                marks.face(cx+rx*.3f*u,cy+ry*.3f*v,x1-v*.8f,y1+u*.8f,x1+v*.8f,y1-u*.8f,line%0.f,tip,tip);
            }
            for(S32 i=0;i<120;++i)
            {
                const F32 a=i*F_TWO_PI/120.f,u=std::cos(a),v=std::sin(a);
                const F32 from=i%10==0?.9f:i%5==0?.912f:.92f;
                const F32 x0=cx+rx*from*u,y0=cy+ry*from*v,x1=cx+rx*.935f*u,y1=cy+ry*.935f*v;
                const F32 nx=-v*.7f,ny=u*.7f;
                const auto c=i%10==0?Chart::ice%.8f:line%.45f;
                marks.face(x0-nx,y0-ny,x0+nx,y0+ny,x1+nx,y1+ny,c,c,c);
                marks.face(x0-nx,y0-ny,x1+nx,y1+ny,x1-nx,y1-ny,c,c,c);
            }
        }
        orbitLine(cx,cy,rx*.935f,ry*.935f,0,0,F_TWO_PI,line%.55f);
        orbitLine(cx,cy,rx*.955f,ry*.955f,0,0,F_TWO_PI,line%.22f);
        orbitLine(cx,cy,rx*.3f,ry*.3f,0,0,F_TWO_PI,line%.2f);
        // Two lights travel the rim, as they do round the dial that opened the map.
        const F32 turn=mTime*.11f;
        orbitLine(cx,cy,rx*.945f,ry*.945f,0,turn,.55f,Chart::ice);
        orbitLine(cx,cy,rx*.945f,ry*.945f,0,turn+F_PI,.36f,dawn);
        for(S32 i=0;i<4;++i)
        {
            const F32 a=i*F_PI*.5f;
            Chart::starCut(cx+rx*.945f*std::cos(a),cy+ry*.945f*std::sin(a),i%2?6.f:8.f,.35f,mTime,i%2?Chart::lilac:Chart::ice);
        }
    }
    void drawMap()
    {
        const S32 cx=mMap.getCenterX(),cy=mMap.getCenterY(),w=mMap.getWidth(),h=mMap.getHeight();
        galaxySky(F32(cx),F32(cy),F32(w),F32(h),mTime,mMotion?F32(mMouseX):-1.e6f,mMotion?F32(mMouseY):-1.e6f);
        const bool tiny=h<190 || w<430;
        // With room to spare a planet is larger and says one thing more under its name.
        const bool roomy=!tiny && w>=760 && h>=520;
        const F32 rx=w*.5f,ry=h*.5f;
        if(!tiny)
        {
            drawChart(F32(cx),F32(cy),rx,ry);
            brackets(mMap,14,Chart::lilac%.5f);
        }
        const S32 lift=tiny?5:roomy?13:9;
        if(!mZone[Anchor].isEmpty())
        {
            if(centralAnchor())
            {
                const S32 r=lensRadius(),at=cy-r-13;
                const F32 heat=mOver[Anchor];
                if(heat>.01f)orbitLine(F32(cx),F32(cy),F32(r+5),F32(r+5),0,mTime*1.7f,F_TWO_PI*heat,frost%heat);
                Chart::chip(centered(cx,at,98,24),heat,frost);
                textAt("+ Save here",cx,at,94,heat>.2f?ink:frost,.92f,true,true);
            }
            else keycap(Anchor,"Save here");
        }
        const auto connect=[&](S32 a,S32 b,F32 phase)
        {
            const auto start=node(a),end=node(b);
            starThread(start.getCenterX(),start.getCenterY()+lift,end.getCenterX(),end.getCenterY()+lift,phase,.85f);
        };
        if(mDrawing)
        {
            S32 last=-1;
            for(S32 j=0;j<S32(mSketch.size());++j)
            {
                S32 hereIndex=-1;
                for(S32 i=0;i<count();++i)if(mList[mFirst+i].same(mSketch[j])){hereIndex=i;break;}
                if(last>=0 && hereIndex>=0)connect(last,hereIndex,mTime*.77f+.31f*j);
                last=hereIndex;
            }
            if(last>=0 && mMap.pointInRect(mMouseX,mMouseY))
                starThread(node(last).getCenterX(),node(last).getCenterY()+lift,mMouseX,mMouseY,mTime*1.2f,.7f);
        }
        else if(mTab==Trail || mTab==Routes)
            for(S32 i=1;i<count();++i)connect(i-1,i,mTime*.63f+i*.19f);
        for(S32 i=0;i<count();++i)
        {
            const S32 index=mFirst+i;
            const auto& place=mList[index];
            const auto box=node(i);
            const S32 x=box.getCenterX(),y=box.getCenterY();
            // The number on a planet is its place in the route, or in the route being drawn.
            S32 order=mTab==Routes && !mDrawing?index+1:0;
            bool picked=!mDrawing && index==mIndex && !mChoosingHome;
            if(mDrawing)
                for(S32 j=0;j<S32(mSketch.size());++j)
                    if(mSketch[j].same(place)){picked=true;order=j+1;break;}
            const bool shown=visibleStop(place);
            const F32 heat=mOver[Pick+i];
            const F32 lit=llmax(heat,picked?1.f:0.f);
            const F32 rise=mMotion?TraceCity::ease((mTime-mOpened-.032f*i)/.32f):1.f;
            const F32 most=tiny?llclamp(F32(box.getHeight())-11.f,10.f,44.f):roomy?96.f:87.f;
            const F32 size=llmin(most,llmin(box.getWidth()*.89f,F32(box.getHeight())+(roomy?8.f:0.f)))*(1.f+.1f*heat);
            const auto color=picked?dawn:i%2?glow:frost;
            const F32 r=size*.54f;
            const S32 py=y+lift;
            const F32 nodeX=F32(x),nodeY=F32(py);
            if(!tiny)
            {
                // Its orbit: the ring of the chart this place rides, bright where the planet is.
                const F32 dx=(nodeX-cx)/rx,dy=(nodeY-cy)/ry,rho=std::sqrt(dx*dx+dy*dy);
                orbitLine(F32(cx),F32(cy),rx*rho,ry*rho,0,0,F_TWO_PI,color%(.14f+.26f*lit));
                if(lit>.02f)orbitLine(F32(cx),F32(cy),rx*rho,ry*rho,0,std::atan2(dy,dx)-.55f*lit,1.1f*lit,color%lit);
                haze(nodeX,nodeY,size*.76f,size*.76f,sky%.72f);
            }
            haze(nodeX,nodeY,size*.97f,size*.97f,color%(.15f+.22f*heat));
            if(!tiny)orbitLine(nodeX,nodeY,r,r,0,0,F_TWO_PI,color%(.22f+.2f*heat));
            if(picked || heat>.08f)
            {
                const F32 a=mTime*.8f+i*2.2f;
                orbitLine(nodeX,nodeY,r+3,r+3,0,a,4.95f,color%.85f);
                orbitLine(nodeX,nodeY,r+6,r+6,0,a+3.f,1.18f,color%.63f);
                CrystalCut star(mTime);
                star.flare(x+(r+3)*std::cos(a),py+(r+3)*std::sin(a),5.f);
            }
            if(mTab==Trail && !tiny)
            {
                CrystalCut tail(mTime);
                for(S32 j=0;j<22;++j)
                {
                    const F32 f=std::fmod(.43f*mTime+.051f*j+.13f*i,1.f);
                    tail.flare(x+f*size*.79f,py+f*(.14f*size+f*.28f*size)+std::sin(2.f*j)*2.f,2.7f*(1.f-f));
                }
            }
            if(mTab==Planets && picked && mMotion && mOrbitStart>=0.f && mTime-mOrbitStart<.72f && centralAnchor())
            {
                const F32 u=TraceCity::ease((mTime-mOrbitStart)/.72f),arc=std::sin(u*F_PI);
                const S32 px=cx+ll_round((x-cx)*u+arc*38.f);
                const S32 ty=cy+ll_round((py-cy)*u+arc*53.f);
                starThread(cx,cy,px,ty,u,arc);
                body(kindAt(index),px,ty,size*(.16f+.84f*u),F32(7*i));
            }
            else body(kindAt(index),x,py,size*(.3f+.7f*rise),F32(7*i));
            // Its name is on a capsule of night, so it reads over the brightest arm of the galaxy.
            const std::string name=shown?place.title:"Unavailable";
            const F32 scale=tiny?.83f:.97f;
            const S32 label=y-box.getHeight()/2+(roomy?-2:3);
            const S32 space=llmin(box.getWidth()+18,w/4);
            const LLRect tag=centered(x,label,llmin(space+16,inkWidth(name,scale)+26),tiny?18:22);
            AurexaProfileDraw::rounded(tag,tag.getHeight()*.5f,color%(.3f+.55f*lit),color%(.14f+.3f*lit));
            AurexaProfileDraw::rounded(Chart::inner(tag,1),tag.getHeight()*.5f-1.f,sky%.88f,Chart::depth%.88f);
            textAt(name,x,label,tag.getWidth()-14,picked?dawn:ink,scale,true,true);
            if(roomy)
            {
                const std::string more=hint(place,shown);
                textAt(more,x+1,label-21,space+40,sky,.84f,false,true);
                textAt(more,x,label-20,space+40,soft,.84f,false,true);
            }
            if(order>0 && !tiny)
            {
                const S32 bx=x-ll_round(r*.76f),by=py+ll_round(r*.76f);
                Finish::diamond(bx,by,12,sky);
                Finish::diamond(bx,by,10,color);
                if(!picked)Finish::diamond(bx,by,8,sky);
                textAt(std::to_string(order),bx,by,18,picked?sky:color,.82f,true,true);
            }
        }
    }
    void drawForm()
    {
        const S32 x=mW/2,y=mH/2,w=mDialog.getWidth();
        gl_rect_2d(getLocalRect(),sky%.89f);
        Chart::paper(mPaper,mDialog,mTime,Chart::lilac,.45f);
        crest(x,mDialog.mTop,llmin(176.f,w*.5f));
        const bool erase=mForm==Form::Delete,copy=mForm==Form::CopyTrail,add=mForm==Form::AddStop;
        textAt(erase?"Delete route?":copy?"Save travel trail":add?"Add a stop":"Save constellation",x,y+89,w-30,ink,1.33f,true,true);
        const std::string detail=erase?mRoutes[mRoute].name:copy?std::to_string(mChoice)+" latest departures":
            add?(mChoice?mRoutes[mChoice-1].name:"New route"):std::to_string(mSketch.size())+" stops in drawing order";
        textAt(detail,x,y+39,w-132,frost,1.f,true,true);
        if(erase)textAt("Saved planets will stay in your galaxy.",x,y-10,w-32,soft,1.f,false,true);
        if(copy)textAt("Oldest to newest",x,y+11,w-20,soft,.9f,false,true);
        keycap(Less,"‹");keycap(Extra,"›");keycap(Cancel,"Cancel");
        keycap(Submit,erase?"Delete":add && mChoice?"Add stop":"Save",true);
    }
public:
    Starfall(const LLPanel::Params& p,std::function<void()> back):LLPanel(p),mBack(std::move(back))
    {
        setFollowsAll();
        setFocusRoot(true);
        for(S32 i=0;i<Target;++i)
        {
            const std::string title=i<Pick?titles[i]:"Destination "+std::to_string(i-Pick+1);
            mButton[i]=headerHitControl(*this,title,[this,i]{selectAction(i);},false);
            mButton[i]->setVisible(false);
        }
        LLLineEditor::Params field;
        field.name("Starfall route name");
        field.max_length.bytes(80);
        field.commit_on_focus_lost(false);
        field.font(LLFontGL::getFontSansSerif());
        mRouteName=LLUICtrlFactory::create<LLLineEditor>(field);
        mRouteName->setLabel(LLStringExplicit("Name your route"));
        mRouteName->setVisible(false);
        mRouteName->setCommitCallback([this](LLUICtrl*,const LLSD&){if(mRouteName->getVisible())submit();});
        addChild(mRouteName);
        setVisible(false);
        auto* parcels=LLViewerParcelMgr::getInstance();
        mSuccess=parcels->setTeleportFinishedCallback([this](const LLVector3d& dest,const bool&){arrive(dest);});
        mFailure=parcels->setTeleportFailedCallback([this](){mOrigin={};mFlightStop=-1;});
        mPurge=LLTeleportHistoryStorage::getInstance()->setHistoryChangedCallback([this](S32){
            if(LLTeleportHistoryStorage::getInstance()->getItems().empty())
            {
                forget();
                if(getVisible())mBack();
            }
        });
    }
    void suspendFlight()
    {
        if(getVisible())leave();
        resetFlight();mFlightStop=-1;
    }
    void depart()
    {
        resetFlight();
        if(!valid() || LLStartUp::getStartupState()!=STATE_STARTED)return;
        mOrigin=here(gAgent.getPositionGlobal());mStarted=LLFrameTimer::getElapsedSeconds();
        if(mStarted-mFlightStart>5.)mFlightStop=-1;
        if(gSavedSettings.getBOOL("AeloPortalSound"))playSignature("warp");
    }
    void enter()
    {
        if(mOwner!=gAgentID)load();
        if(!valid())return;
        mHome={};mHome.title="Home";
        if(gAgent.getHomePosGlobal(&mHome.position))
            for(const auto& p:mVisits)if(p.same(mHome)){mHome.seen=p.seen;break;}
        mTab=Trail;mForm=Form::None;mDrawing=false;mSketch.clear();mNote.clear();
        mW=getRect().getWidth();mH=getRect().getHeight();
        setVisible(true);
        if(mNextStop>=0 && mRoute<S32(mRoutes.size()) && mRoutes[mRoute].name==mFlightRoute)
        {
            mTab=Routes;rebuildStops(mNextStop);
            note("Next stop  ·  "+std::to_string(mIndex+1)+" of "+std::to_string(mList.size()));
        }
        else
        {
            rebuildStops();
            if(mList.empty()){mTab=Planets;rebuildStops();}
        }
        mNextStop=-1;playSignature("starmap");
    }
    void leave()
    {
        endStroke();if(mRouteName->hasFocus())mRouteName->setFocus(false);
        mRouteName->setVisible(false);mRouteName->setText(std::string());
        mForm=Form::None;mSketch.clear();mDrawing=false;mList.clear();mChoosingHome=false;
        mHot=mPreview=-1;mOver.fill(0.f);mNote.clear();setVisible(false);
    }
    void tick(const LLCoordGL& mouse,bool covered,bool motion,F32 delta)
    {
        mNow=LLFrameTimer::getElapsedSeconds();
        if(gAgentID.isNull() || AurexaRLV::blocked("showloc"))
        {
            if(getVisible())mBack();
            if(mOwner.notNull()){forget();mOwner.setNull();mSaved.clear();mRoutes.clear();}
            return;
        }
        // A region may be temporarily absent during a simulator handoff.
        if(!gAgent.getRegion())return;
        if(mOwner!=gAgentID){if(getVisible())mBack();load();}
        mMotion=motion;
        const bool focused=gFocusMgr.getAppHasFocus() && !LLModalDialog::activeCount();
        if(focused)
        {
            mLife+=delta;
            if(motion)mTime+=delta;
        }
        if(mQueued && focused && !AeloPortal::active() && gAgent.getTeleportState()==LLAgent::TELEPORT_NONE)
        {
            if(getVisible())mBack();
            mQueued=false;mReady=mLife+.32f;
            if(gSavedSettings.getBOOL("AeloPortalSound"))welcome();
        }
        if(mReady>=0.f && mLife>=mReady)
        {
            mReady=-1.f;mCatchTime=mLife;playSignature("comet");
        }
        if(!getVisible())return;
        if(!focused && mStroke)endStroke();
        if(mW!=getRect().getWidth() || mH!=getRect().getHeight())
        {
            mW=getRect().getWidth();mH=getRect().getHeight();endStroke();layout();
        }
        mMouseX=focused && !covered?mouse.mX:-1000;mMouseY=mouse.mY;
        const S32 hot=hit(mMouseX,mMouseY);
        if(hot!=mHot && hot>=0 && mNow-mLastHover>.16){playSignature("focus");mLastHover=mNow;}
        mHot=hot;mPreview=hot>=Pick?mFirst+hot-Pick:-1;
        if(focused)updatePreview();
        const F32 blend=motion?1.f-std::exp(-15.f*delta):1.f;
        for(S32 i=0;i<Target;++i)
            mOver[i]+=((i==mHot || mButton[i]->hasFocus()?1.f:0.f)-mOver[i])*blend;
    }
    LLRect cometBox(S32 w,S32 h,S32 cx,S32 cy,S32 radius)
    {
        if(mCatchTime<0.f || mLife-mCatchTime>7.f || !valid())return {};
        const F32 age=mLife-mCatchTime;
        const F32 catchX=llmin(w*.46f,llmax(30.f,F32(cx-radius-(radius>=110?75:53))));
        const F32 catchY=llmin(h*.69f,F32(h-115));
        const F32 t=mMotion?TraceCity::ease(age/1.25f):1.f;
        const F32 end=mMotion?TraceCity::ease((age-6.f)/1.f):0.f;
        mComet=centered(ll_round((.06f*w+(catchX-.06f*w)*t)*(1.f-end)+cx*end),
                        ll_round((catchY+.16f*h*(1.f-t))*(1.f-end)+cy*end),48,48);
        LLRect target=mComet;
        if(age<6.f || !mMotion)
        {
            const S32 anchor=llclamp(mComet.getCenterX(),54,llmax(54,w-54));
            target.mLeft=llmin(target.mLeft,anchor-50);
            target.mRight=llmax(target.mRight,anchor+50);
            target.mBottom-=23;
        }
        return target;
    }
    void paintComet(const LLRect& b,S32 w,S32 h,F32 hot)
    {
        if(!valid())return;
        if(mMotion && mBurst>=0.f && mLife-mBurst<.68f)
        {
            const F32 u=(mLife-mBurst)/.68f,fade=1.f-u;
            const F32 r=TraceCity::ease(u)*68.f;
            haze(F32(mBurstX),F32(mBurstY),80.f,80.f,glow%(.48f*fade));
            orbitLine(F32(mBurstX),F32(mBurstY),r,r,0,0,F_TWO_PI,dawn%fade);
            CrystalCut sparks(mTime);
            for(S32 j=0;j<32;++j)
            {
                const F32 angle=j*2.4f+u*.61f,d=r*(.63f+.18f*(j%4));
                sparks.flare(mBurstX+std::cos(angle)*d,mBurstY+std::sin(angle)*d,fade*(j%4?3.f:9.f));
            }
        }
        if(b.isEmpty())return;
        const S32 x=mComet.getCenterX(),y=mComet.getCenterY();
        const F32 age=mLife-mCatchTime;
        haze(F32(x),F32(y),62.f,54.f,rgb(0x341D52)%.86f);
        if(mMotion)
        {
            CrystalCut tail(mTime);
            for(S32 i=0;i<106;++i)
            {
                const F32 f=std::fmod(i*.618f+age*.53f,1.f),k=1.f-f;
                const F32 u=x-f*llmin(255.f,w*.3f),v=y+f*h*.075f+f*f*32.f+6.f*f*std::sin(i*3.7f+age);
                tail.face(u,v+1.f,u-13.f,v+3.f,u,v-1.f,dawn%k,glow%0.f,frost%k);
                if(i%4==0)tail.flare(u,v,3.f*k);
            }
            tail.flare(F32(x),F32(y),25.f+6.f*std::sin(5.f*mTime));
        }
        body(7,x,y,53.f+hot*9.f);
        if(age<6.f || !mMotion)
        {
            const S32 at=llclamp(x,54,llmax(54,w-54));
            haze(F32(at),F32(y-33),98.f,20.f,sky);
            caption("Catch star",at,y-33,162,.96f);
        }
    }
    std::string catchStar()
    {
        if(!valid() || mCatchTime<0.f || mLife-mCatchTime>7.f)return "Star has passed";
        mCatchTime=-1.f;
        if(!save(mCatch))return "Planet library full";
        mBurst=mLife;mBurstX=mComet.getCenterX();mBurstY=mComet.getCenterY();
        return "Planet saved · "+mCatch.title;
    }
    bool key(KEY key,MASK mask,bool repeat)
    {
        if(mask!=MASK_NONE)return false;
        if(key==KEY_ESCAPE){if(!repeat)cancel();return true;}
        if(mRouteName->hasFocus())return false;
        if(key==KEY_RETURN && !repeat)
        {
            if(mForm!=Form::None)submit();
            else if(mDrawing)selectAction(Submit);
            else if(selected())travel();
            return true;
        }
        if(mForm!=Form::None)return false;
        if(key>='1' && key<'1'+count()){if(!repeat)selectAction(Pick+key-'1');return true;}
        if(key==KEY_LEFT || key==KEY_RIGHT){flip(key==KEY_LEFT?-1:1);return true;}
        return false;
    }
    bool handleScrollWheel(S32,S32,S32 delta) override
    {
        if(delta)flip(delta>0?1:-1);
        return true;
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        const S32 id=hit(x,y);
        if(id>=0)AurexaAudio::reserveSignatureClick();
        if(mDrawing && mForm==Form::None && mMap.pointInRect(x,y))
        {
            mStroke=true;gFocusMgr.setMouseCapture(this);trace(id);
            mStrokeX=mMouseX=x;mStrokeY=mMouseY=y;return true;
        }
        LLPanel::handleMouseDown(x,y,mask);return true;
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mStroke)followStroke(x,y);
        else LLPanel::handleHover(x,y,mask);
        return true;
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(mStroke){followStroke(x,y);endStroke();}
        else LLPanel::handleMouseUp(x,y,mask);
        return true;
    }
    void onMouseCaptureLost() override {mStroke=false;LLPanel::onMouseCaptureLost();}
    void draw() override
    {
        if(!valid())return;
        gl_rect_2d(getLocalRect(),sky%(AeloAppearance::tokens.reduceTransparency?1.f:.965f));
        // Deep sky fills the window whatever its shape: the picture is two wide and one high.
        mDeep.batch([&](auto quad){quad(0,mW*.5f,mH*.5f,llmax(F32(mW),2.f*mH),llmax(F32(mH),.5f*mW),LLColor4::white%.6f);});
        drawMap();
        const bool route=mTab==Routes && !mRoutes.empty() && !mDrawing;
        if(!route || mW>=630)
        {
            body(7,30,mH-26,40);
            textAt("S T A R F A L L",56,mH-(mStack?26:21),190,ink,1.12f,true);
            if(!mStack)
            {
                textAt(tally(),56,mH-40,210,soft,.86f);
                Chart::rule(56.f,F32(mH-52),190.f,Chart::lilac%.6f,mTime);
            }
        }
        if(route)
        {
            keycap(RouteLeft,"‹");keycap(RouteRight,"›");keycap(Drop,"Delete");
            if(mW>800)textAt(mRoutes[mRoute].name,mW/2+85,mH-25,mW/2-260,frost,1.04f,true);
        }
        if(!mDrawing)
        {
            const auto& b=mZone[Home];
            const F32 heat=llmax(mOver[Home],mChoosingHome?1.f:0.f);
            Chart::chip(Chart::inner(b,3),heat,mChoosingHome?dawn:Chart::lilac);
            body(0,b.mLeft+23,b.getCenterY(),30);
            textAt("Home",b.mLeft+42,b.getCenterY(),46,mChoosingHome || mHot==Home?dawn:ink,.96f,true);
        }
        keycap(Exit,"×");
        for(S32 i=0;i<4;++i)
        {
            const auto& b=mZone[i];
            if(b.isEmpty())continue;
            const bool on=i==mTab,pictured=b.getWidth()>=96;
            const F32 heat=mOver[i];
            if(on || heat>.03f)Chart::chip(Chart::inner(b,2),on?llmax(.5f,heat):.6f*heat,on?frost:Chart::lilac);
            if(pictured)
            {
                // Each page of the atlas wears what it keeps: a comet, a planet, a wormhole, a constellation.
                if(i==Routes)Chart::starCut(F32(b.mLeft+19),F32(b.getCenterY()),7.f,on?.8f:.2f,mTime,on?frost:Chart::lilac);
                else body(i==Trail?7:i==Planets?2:6,b.mLeft+19,b.getCenterY(),22.f,F32(5*i));
            }
            textAt(titles[i],b.getCenterX()+(pictured?10:0),b.getCenterY(),b.getWidth()-(pictured?36:3),on?frost:mHot==i?ink:soft,
                   mW<430?.85f:1.01f,true,true);
            if(on)Chart::ray(F32(b.getCenterX()),F32(b.mBottom),b.getWidth()*.42f,frost,mTime);
        }
        drawDetail();
        if(!mZone[Prev].isEmpty())
        {
            keycap(Prev,"‹");keycap(More,"›");
            caption(std::to_string(mFirst/perPage+1),mZone[Prev].getCenterX()+34,mZone[Prev].getCenterY(),30);
        }
        if(mDrawing)
        {
            keycap(Cancel,"Cancel");keycap(Less,"Undo");keycap(Submit,"Done",true);
        }
        else{keycap(TracePath,"Draw route",true);keycap(SaveTrail,"Save trail");}
        if(mForm!=Form::None)drawForm();
        if(mRouteName->getVisible())
        {
            // The name is written in a well of the sheet.
            LLRect field=mRouteName->getRect();field.stretch(4);
            glass(field,9.f,sky);
        }
        if(!mNote.empty() && mUntil>mNow)
        {
            const S32 x=mForm==Form::None?mMap.getCenterX():mW/2;
            const S32 y=mForm==Form::None?(mMap.getHeight()>=380?mMap.mTop-13:mMap.getCenterY()):mH/2-52;
            const LLRect r=centered(x,y,llmin(mW-24,llmax(180,inkWidth(mNote,.97f)+52)),28);
            haze(F32(x),F32(y),r.getWidth()*.6f,26.f,sky%.8f);
            glass(r,14.f,sky);
            Chart::starCut(F32(r.mLeft+15),F32(y),5.f,.6f,mTime,dawn);
            textAt(mNote,x+6,y,r.getWidth()-40,dawn,.97f,true,true);
        }
        LLPanel::draw();
    }
};
