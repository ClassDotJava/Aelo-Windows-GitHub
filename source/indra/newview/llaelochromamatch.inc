// SPDX-License-Identifier: LGPL-2.1-only
// Included inside Chroma. All inventory and viewer texture access stays on the
// main thread. Reduced color signatures live only for this account/session.
namespace MatchDetail
{
inline bool allowed()
{
    return gAgentID.notNull() && gAgent.getSessionID().notNull() &&
           gInventory.isInventoryUsable() && !AurexaRLV::blocked("showinv");
}

// Legacy product packages sometimes carry the vendor picture beside the
// object. Require an explicit catalog label, so e.g. a UV map or a HUD
// texture cannot stand in for the product itself.
inline bool vendorPhoto(const LLViewerInventoryItem& image)
{
    if(image.getActualType()!=LLAssetType::AT_TEXTURE)return false;
    std::string label=image.getName();
    LLStringUtil::toLower(label);
    for(auto& ch:label)if(ch<'a' || ch>'z')ch=' ';
    label=" "+label+" ";
    for(const auto* token:{" vendor "," preview "," advert "," advertisement "," ad "})
        if(label.find(token)!=std::string::npos)return true;
    return false;
}

// Oklab lets us compare lightness separately from chroma. The input picker
// and the decoded inventory images both provide display-space sRGB.
struct Lab
{
    F32 l=0.f, a=0.f, b=0.f;
    static Lab from(const LLColor4& color)
    {
        auto linear=[](F32 v){return v<=.04045f ? v/12.92f : std::pow((v+.055f)/1.055f,2.4f);};
        const F32 red=linear(color.mV[0]),green=linear(color.mV[1]),blue=linear(color.mV[2]);
        const F32 x=std::cbrt(.41222147f*red+.53633254f*green+.05144599f*blue);
        const F32 y=std::cbrt(.21190350f*red+.68069955f*green+.10739696f*blue);
        const F32 z=std::cbrt(.08830246f*red+.28171884f*green+.62997870f*blue);
        return {.21045426f*x+.79361779f*y-.00407205f*z,
               1.97799850f*x-2.42859221f*y+.45059371f*z,
                .02590404f*x+.78277177f*y-.80867577f*z};
    }
    F32 difference(const Lab& other) const
    {
        const F32 dl=l-other.l, da=a-other.a, db=b-other.b;
        return .62f*dl*dl+da*da+db*db;
    }
};

struct Swatches
{
    struct Tone { Lab lab; F32 penalty; };
    std::array<Tone,10> tones{};
    S32 count=0;
    LLColor4 primary;

    F32 score(const Lab& target) const
    {
        F32 best=1.f;
        for(S32 i=0;i<count;++i)
            best=llmin(best,target.difference(tones[i].lab)+tones[i].penalty);
        return best;
    }

    static Swatches sample(const LLImageRaw* image)
    {
        Swatches result;
        LLImageDataSharedLock lock(image);
        if(!image || image->isBufferInvalid())return result;
        const auto* pixels=image->getData();
        const S32 width=image->getWidth(), height=image->getHeight(), channels=image->getComponents();
        if(!pixels || !width || !height || channels<1 || channels>4 ||
           S64(width)*height*channels>image->getDataSize())return result;

        // The pale product backdrop is often the biggest area in a thumbnail.
        // Estimate it from the perimeter, suppress it when a subject is present
        // and keep secondary colors without matching single-pixel decorations.
        struct Bin {S32 mass=0, edge=0, r=0, g=0, b=0;};
        std::array<Bin,512> bins{};
        constexpr S32 side=24;
        S32 total=0;
        for(S32 y=0;y<side;++y) for(S32 x=0;x<side;++x)
        {
            const S32 v=(2*y+1)*height/(2*side), u=(2*x+1)*width/(2*side);
            const auto* pixel=pixels+(v*width+u)*channels;
            const S32 alpha=channels==2 || channels==4 ? pixel[channels-1] : 255;
            if(alpha<64)continue;
            const S32 r=pixel[0], g=channels>=3 ? pixel[1] : r, b=channels>=3 ? pixel[2] : r;
            auto& bin=bins[(r>>5)*64+(g>>5)*8+(b>>5)];
            const S32 margin=llmin(llmin(x,side-1-x),llmin(y,side-1-y));
            const S32 weight=alpha*(1+llmin(4,margin));
            if(margin==0)++bin.edge;
            bin.mass+=weight; bin.r+=weight*r; bin.g+=weight*g; bin.b+=weight*b;
            total+=weight;
        }
        if(!total)return result;
        S32 foreground=0;
        for(const auto& bin:bins)if(bin.edge<14)foreground+=bin.mass;
        std::array<const Bin*,10> best{};
        for(const auto& bin:bins)
        {
            if(!bin.mass || bin.mass*100<total || (foreground*16>total && bin.edge>=14))continue;
            const Bin* candidate=&bin;
            for(auto& slot:best)
            {
                if(!slot || slot->mass<candidate->mass)std::swap(slot,candidate);
                if(!candidate)break;
            }
        }
        for(const auto* bin:best)
        {
            if(!bin)break;
            const F32 scale=1.f/(255.f*bin->mass);
            const LLColor4 rgb_(bin->r*scale,bin->g*scale,bin->b*scale,1.f);
            const F32 weight=F32(bin->mass)/best.front()->mass;
            if(!result.count)result.primary=rgb_;
            result.tones[result.count++]={Lab::from(rgb_),.003f*(1.f-weight)};
        }
        return result;
    }
};

struct Picture
{
    LLUUID asset, localFolder;

    LLViewerFetchedTexture* texture() const
    {
        if(asset.isNull())return nullptr;
        if(localFolder.notNull())
        {
            const auto path=gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT,
                "aelo_outfit_pictures",localFolder.asString()+".png");
            if(path.empty())return nullptr;
            return LLViewerTextureManager::getFetchedTextureFromUrl("file://"+path,FTT_LOCAL_FILE,true,
                LLGLTexture::BOOST_THUMBNAIL,LLViewerTexture::FETCHED_TEXTURE,0,0,asset);
        }
        return LLViewerTextureManager::getFetchedTexture(asset,FTT_DEFAULT,true,LLGLTexture::BOOST_THUMBNAIL);
    }
};

// Match the local PNG overrides in Outfits as well as SL gallery thumbnails.
// Keep file I/O off the main loop. A late reply cannot target another account.
class LocalPictures
{
    using Catalog=std::map<LLUUID,LLUUID>;
    struct State { Catalog photos; bool busy=false, changed=false; };
    std::shared_ptr<State> mState;
    F64 mCheckAt=0.;
public:
    bool refresh(F64 now)
    {
        if(!mState)mState=std::make_shared<State>();
        const bool changed=mState->changed;
        mState->changed=false;
        if(mState->busy || now<mCheckAt)return changed;
        mCheckAt=now+20.;
        const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
        const auto directory=gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT,"aelo_outfit_pictures");
        if(!main || !worker || directory.empty())return changed;
        const auto delimiter=gDirUtilp->getDirDelimiter();
        const std::weak_ptr<State> owner=mState;
        mState->busy=main->postTo(worker,[directory,delimiter]
        {
            auto files=std::make_shared<Catalog>();
            if(!LLFile::isdir(directory))return files;
            LLDirIterator iterator(directory,"*.png");
            std::string filename;
            while(iterator.next(filename))
            {
                LLUUID id;
                if(filename.size()!=40 || !id.set(filename.substr(0,36),false) || id.isNull())continue;
                llstat stamp{};
                const auto path=directory+delimiter+filename;
                if(LLFile::stat(path,&stamp)!=0 || stamp.st_size<=0 || stamp.st_size>16*1024*1024)continue;
                (*files)[id].generate(path+"#"+std::to_string(stamp.st_mtime)+"#"+std::to_string(stamp.st_size));
            }
            return files;
        },[owner](const std::shared_ptr<Catalog>& files)
        {
            if(const auto state=owner.lock())
            {
                state->busy=false;
                state->changed=state->photos!=*files;
                state->photos.swap(*files);
            }
        });
        return changed;
    }

    Picture outfit(const LLViewerInventoryCategory& folder,const LLUUID& linked) const
    {
        const auto file=mState->photos.find(folder.getUUID());
        if(file!=mState->photos.end())return {file->second,folder.getUUID()};
        const auto& asset=folder.getThumbnailUUID();
        return {asset.notNull()?asset:linked,LLUUID::null};
    }
};

// Poll the viewer's own asynchronous thumbnail fetches. No callback retains
// the HUD, and no readback or mutation of a world material is needed.
struct Probe
{
    LLPointer<LLViewerFetchedTexture> image;
    F64 deadline=0.;

    void start(const Picture& source,F64 now)
    {
        image=source.texture();
        deadline=now+12.;
        if(image.notNull() && !image->isMissingAsset())
        {
            image->addTextureStats(96.f*96.f);
            if(!image->hasSavedRawImage() || image->getSavedRawImageLevel()>1)image->forceToSaveRawImage(1,2.f);
        }
    }
    bool ready(F64 now,Swatches& colors) const
    {
        if(image.isNull() || image->isMissingAsset())return true;
        if(auto* raw=image->getSavedRawImage(); raw && (now>=deadline || image->getSavedRawImageLevel()<=1 ||
            llmin(raw->getWidth(),raw->getHeight())>=48))
        {
            colors=Swatches::sample(raw);
            return true;
        }
        image->addTextureStats(96.f*96.f);
        return now>=deadline;
    }
};
} // namespace MatchDetail

class MatchIndex
{
    using Picture=MatchDetail::Picture;
    using Swatches=MatchDetail::Swatches;
    struct Item { LLUUID id; Picture picture; S32 kind; };
    struct Hit { Item item; F32 score; };
    struct Pending { Item item; MatchDetail::Probe probe; };
    struct Folder
    {
        LLUUID id;
        size_t child=0, item=0;
        S32 types=0;
        LLUUID photo;
        bool multiple=false;
        explicit Folder(const LLUUID& uuid):id(uuid){}
    };

    // LLInventoryModel may delete its observers before the HUD is destroyed.
    struct Watch final : LLInventoryObserver
    {
        struct Signal { Watch* owner=nullptr; bool dirty=false; };
        std::shared_ptr<Signal> signal=std::make_shared<Signal>();
        Watch(){signal->owner=this;}
        ~Watch() override{signal->owner=nullptr;}
        void changed(U32 mask) override
        {
            if(mask&(ADD|REMOVE|STRUCTURE|INTERNAL|REBUILD))signal->dirty=true;
        }
    };
    std::shared_ptr<Watch::Signal> mSignal;
    LLUUID mUser,mSession,mRoot,mTrash;
    MatchDetail::LocalPictures mPictures;
    MatchDetail::Lab mTarget;
    S32 mFilter=-1;
    F64 mNextStart=0.,mRefreshAt=0.;
    size_t mNext=0,mScore=0,mCount=0;
    bool mReadAny=false;
    std::deque<Folder> mFolders;
    std::deque<Item> mItems;
    std::vector<Hit> mHits;
    std::vector<Pending> mPending;
    std::map<LLUUID,Swatches> mCache;
    std::deque<LLUUID> mOldest;
    std::string mState;

    bool accepts(const Item& item) const {return !mFilter || (item.kind & (1<<mFilter))!=0;}
    bool active() const
    {
        return mSession==gAgent.getSessionID() && mUser==gAgentID && MatchDetail::allowed();
    }
    bool present(const LLUUID& uuid) const
    {
        return uuid.notNull() && gInventory.isObjectDescendentOf(uuid,mRoot) &&
            (mTrash.isNull() || !gInventory.isObjectDescendentOf(uuid,mTrash));
    }
    void restart(F64 now)
    {
        mRefreshAt=now+4.;
        mSignal->dirty=false;
        mTrash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
        mFolders.clear(); mItems.clear(); mHits.clear(); mPending.clear();
        mNext=mScore=mCount=0;
        mReadAny=false;
        mFolders.emplace_back(mRoot);
    }

    // Keep only UUIDs and offsets between frames. Arrivals may resize the
    // viewer's item vectors during a scan. The observer queues a fresh pass.
    void scan(const LLTimer& budget)
    {
        S32 steps=0;
        while(!mFolders.empty() && steps<1400 && budget.getElapsedTimeF32()<.0007f)
        {
            ++steps;
            auto& work=mFolders.front();
            auto* folder=gInventory.getCategory(work.id);
            if(!folder){mFolders.pop_front();continue;}
            const auto kind=folder->getPreferredType();
            LLInventoryModel::cat_array_t* folders=nullptr;
            LLInventoryModel::item_array_t* items=nullptr;
            gInventory.getDirectDescendentsOf(work.id,folders,items);
            while(folders && work.child<folders->size() && steps<1400)
            {
                ++steps;
                const auto& child=(*folders)[work.child++];
                if(!child)continue;
                const auto type=child->getPreferredType();
                if(type==LLFolderType::FT_TRASH || type==LLFolderType::FT_CURRENT_OUTFIT ||
                   type==LLFolderType::FT_MARKETPLACE_LISTINGS)continue;
                mFolders.emplace_back(child->getUUID());
                if((steps&31)==0 && budget.getElapsedTimeF32()>=.0007f)return;
            }
            while(items && work.item<items->size() && steps<1400)
            {
                if((++steps&31)==0 && budget.getElapsedTimeF32()>=.0007f)return;
                const auto& item=(*items)[work.item++];
                if(!item)continue;
                if(kind==LLFolderType::FT_OUTFIT)
                {
                    // Older outfit galleries use links to snapshots.
                    const auto* linked=item->getLinkedItem();
                    const auto* image=linked ? linked : item.get();
                    if(work.photo.isNull() && image->getActualType()==LLAssetType::AT_TEXTURE)
                        work.photo=image->getAssetUUID();
                    continue;
                }
                const auto type=item->getActualType();
                if(type==LLAssetType::AT_TEXTURE && kind==LLFolderType::FT_NONE &&
                   !work.multiple && folder->getThumbnailUUID().isNull() && MatchDetail::vendorPhoto(*item))
                {
                    // Many vendor cards are textures with no secondary
                    // thumbnail. Use their displayable asset in that case.
                    const auto& photo=item->getThumbnailUUID().notNull()?
                        item->getThumbnailUUID():item->getAssetUUID();
                    if(work.photo.notNull() && photo.notNull() && work.photo!=photo)work.multiple=true;
                    else if(photo.notNull())work.photo=photo;
                }
                if(type!=LLAssetType::AT_CLOTHING && type!=LLAssetType::AT_OBJECT)continue;
                const S32 mask=1<<(type==LLAssetType::AT_CLOTHING?1:2);
                const auto& thumbnail=item->getThumbnailUUID();
                if(thumbnail.notNull())mItems.push_back({item->getUUID(),{thumbnail,LLUUID::null},mask});
                else work.types|=mask;
            }
            if(steps>=1400)break;
            if(kind==LLFolderType::FT_OUTFIT)
            {
                const auto cover=mPictures.outfit(*folder,work.photo);
                if(cover.asset.notNull())mItems.push_back({work.id,cover,1<<3});
            }
            else if(kind==LLFolderType::FT_NONE && work.types)
            {
                // A product cover represents the folder, not each unpictured item.
                const auto& thumbnail=folder->getThumbnailUUID();
                const auto& photo=thumbnail.notNull()?thumbnail:work.photo;
                if(!work.multiple && photo.notNull())mItems.push_back({work.id,{photo,LLUUID::null},work.types});
            }
            mFolders.pop_front();
        }
    }

    void rank(const Item& item,const Swatches& colors)
    {
        if(!colors.count || !accepts(item))return;
        mReadAny=true;
        const F32 score=colors.score(mTarget);
        if(score>.0196f || (mHits.size()==64 && score>=mHits.back().score))return;
        for(const auto& hit:mHits)if(hit.item.picture.asset==item.picture.asset)return;
        if(!present(item.id))return;
        const auto at=std::upper_bound(mHits.begin(),mHits.end(),score,
            [](F32 value,const Hit& hit){return value<hit.score;});
        mHits.insert(at,{item,score});
        if(mHits.size()>64)mHits.pop_back();
    }

    void load(F64 now)
    {
        // Bound outstanding reads and start at most ten new assets per second.
        for(auto it=mPending.begin();it!=mPending.end();++it)
        {
            Swatches colors;
            if(!it->probe.ready(now,colors))continue;
            const auto& asset=it->item.picture.asset;
            if(colors.count)
            {
                if(mCache.size()>=8192){mCache.erase(mOldest.front());mOldest.pop_front();}
                mCache.emplace(asset,colors);
                mOldest.push_back(asset);
                rank(it->item,colors);
            }
            mPending.erase(it);
            break;
        }
        if(now<mNextStart || mPending.size()>=4)return;
        for(S32 step=0;mNext<mItems.size() && step<480;++step)
        {
            const auto& item=mItems[mNext++];
            if(!accepts(item) || mCache.count(item.picture.asset))continue;
            if(std::any_of(mPending.begin(),mPending.end(),[&](const Pending& p)
                {return p.item.picture.asset==item.picture.asset;}))continue;
            if(!present(item.id))continue;
            mPending.push_back({item,{}});
            mPending.back().probe.start(item.picture,now);
            mNextStart=now+.10;
            break;
        }
    }

public:
    MatchIndex()=default;
    MatchIndex(const MatchIndex&)=delete;
    MatchIndex& operator=(const MatchIndex&)=delete;
    ~MatchIndex(){clear();}

    void pause()
    {
        mPending.clear();
        mNext=0;
    }
    void clear()
    {
        if(mSignal && mSignal->owner && gInventory.containsObserver(mSignal->owner))
        {
            auto* watch=mSignal->owner;
            gInventory.removeObserver(watch);
            delete watch;
        }
        mSignal.reset();
        mPictures={}; mSession.setNull(); mUser.setNull(); mRoot.setNull();
        mPending.clear(); mHits.clear(); mCache.clear(); mOldest.clear();
        mItems.clear(); mFolders.clear(); mState.clear();
        mFilter=-1; mNextStart=0.; mNext=mScore=mCount=0;
    }
    void tick(const LLColor4& target,S32 filter=0)
    {
        if(!MatchDetail::allowed())
        {
            clear();
            mState=AurexaRLV::blocked("showinv")?"Inventory unavailable":"Waiting for inventory";
            return;
        }
        const F64 now=LLFrameTimer::getElapsedSeconds();
        if(!mSignal || !mSignal->owner || mUser!=gAgentID || mSession!=gAgent.getSessionID() ||
           mRoot!=gInventory.getRootFolderID())
        {
            clear();
            mUser=gAgentID; mSession=gAgent.getSessionID(); mRoot=gInventory.getRootFolderID();
            auto* watch=new Watch;
            mSignal=watch->signal;
            gInventory.addObserver(watch);
            restart(now);
        }
        if(mPictures.refresh(now) || (mSignal->dirty && mFolders.empty() && now>=mRefreshAt))
            restart(now);
        const auto color=MatchDetail::Lab::from(target);
        filter=llclamp(filter,0,3);
        if(mFilter!=filter || mTarget.difference(color)>.000001f)
        {
            if(mFilter!=filter)mPending.clear();
            mNext=0;
            mFilter=filter; mTarget=color; mScore=mCount=0; mHits.clear(); mReadAny=false;
        }
        LLTimer budget;
        scan(budget);
        for(S32 step=0;mScore<mItems.size() && step<520 && budget.getElapsedTimeF32()<.00115f;++step)
        {
            const auto& item=mItems[mScore++];
            if(!accepts(item))continue;
            ++mCount;
            const auto it=mCache.find(item.picture.asset);
            if(it!=mCache.end())rank(item,it->second);
        }
        load(now);
        if(!mFolders.empty() || mScore<mItems.size())mState="Checking inventory";
        else if(!mPending.empty() || mNext<mItems.size())mState="Matching thumbnails";
        else if(!mCount)mState="No thumbnails available";
        else if(!mReadAny)mState="Photos unavailable · reopen to retry";
        else if(mHits.empty())mState="No close colors found";
        else mState=std::to_string(mHits.size())+(mHits.size()==1?" match":" matches");
    }
    S32 size() const {return S32(mHits.size());}
    std::string status() const {return mState;}
    LLUUID id(S32 index) const
    {
        if(index<0 || index>=size() || !active())return LLUUID::null;
        const auto uuid=mHits[index].item.id;
        return present(uuid)?uuid:LLUUID::null;
    }
    std::string name(S32 index) const
    {
        const auto uuid=id(index);
        const auto* obj=uuid.notNull()?gInventory.getObject(uuid):nullptr;
        return obj?obj->getName():std::string{};
    }
    bool draw(S32 index,const LLRect& box) const
    {
        if(id(index).isNull() || box.isEmpty())return false;
        auto* image=mHits[index].item.picture.texture();
        if(!image || image->isMissingAsset())return false;
        image->addTextureStats(F32(box.getWidth()*box.getHeight()));
        const S32 w=image->getFullWidth(), h=image->getFullHeight();
        if(!image->hasGLTexture() || image->getDiscardLevel()<0 || w<=0 || h<=0)return false;
        const F32 scale=llmin(F32(box.getWidth())/w,F32(box.getHeight())/h);
        LLRect fit;
        fit.setCenterAndSize(box.getCenterX(),box.getCenterY(),llmax(1,ll_round(scale*w)),llmax(1,ll_round(scale*h)));
        AurexaProfileDraw::rounded(fit,8.f,LLColor4::white,LLColor4::white,image);
        return true;
    }
    bool open(const LLUUID& uuid) const
    {
        if(!active() || !present(uuid) || !gInventory.getObject(uuid))return false;
        show_item_original(uuid);
        return true;
    }
};

// Follow the worn outfit, never the background under the avatar. Wait for
// attachment churn to settle, then emit just one color for the new look.
class OutfitWatch
{
    using Picture=MatchDetail::Picture;
    using Garments=std::map<LLUUID,LLUUID>;
    LLUUID mSession,mUser,mBase;
    MatchDetail::LocalPictures mPictures;
    Garments mWorn;
    LLUUID mCover;
    std::vector<Picture> mQueue;
    MatchDetail::Probe mRead;
    std::string mStatus;
    F64 mCheckAt=0.,mSettleAt=0.;
    bool mFirst=true;

    Picture cover(const LLUUID& base) const
    {
        const auto* folder=base.notNull()?gInventory.getCategory(base):nullptr;
        if(!folder)return {};
        LLUUID linked;
        if(folder->getThumbnailUUID().isNull())
        {
            LLInventoryModel::cat_array_t* folders=nullptr;
            LLInventoryModel::item_array_t* links=nullptr;
            gInventory.getDirectDescendentsOf(base,folders,links);
            if(links)for(const auto& link:*links)
            {
                if(!link)continue;
                const auto* original=link->getLinkedItem();
                const auto* item=original?original:link.get();
                if(item->getActualType()!=LLAssetType::AT_TEXTURE)continue;
                linked=item->getAssetUUID();
                break;
            }
        }
        return mPictures.outfit(*folder,linked);
    }

    void inspect(F64 now)
    {
        auto& appearance=LLAppearanceMgr::instance();
        const auto base=appearance.getBaseOutfitUUID();
        const auto photo=cover(base);
        LLInventoryModel::cat_array_t* folders=nullptr;
        LLInventoryModel::item_array_t* links=nullptr;
        gInventory.getDirectDescendentsOf(appearance.getCOF(),folders,links);
        Garments current;
        if(links)for(const auto& link:*links)
        {
            if(!link)continue;
            const auto* original=link->getLinkedItem();
            const auto* item=original?original:link.get();
            const auto type=item->getActualType();
            if(type!=LLAssetType::AT_CLOTHING && type!=LLAssetType::AT_OBJECT)continue;
            if(type==LLAssetType::AT_CLOTHING && (item->getWearableType()==LLWearableType::WT_ALPHA ||
               item->getWearableType()==LLWearableType::WT_PHYSICS))continue;
            auto thumbnail=item->getThumbnailUUID();
            if(thumbnail.isNull())
                if(const auto* parent=gInventory.getCategory(item->getParentUUID());
                   parent && parent->getPreferredType()==LLFolderType::FT_NONE)thumbnail=parent->getThumbnailUUID();
            current.emplace(item->getUUID(),thumbnail);
        }
        if(!mFirst && current==mWorn && base==mBase && photo.asset==mCover)return;
        mQueue.clear();
        mRead={};
        const auto add=[&](const Picture& candidate)
        {
            if(candidate.asset.isNull() || mQueue.size()>=5)return;
            for(const auto& p:mQueue)if(p.asset==candidate.asset)return;
            mQueue.push_back(candidate);
        };
        if(mFirst || mBase!=base || photo.asset!=mCover)add(photo);
        for(const auto& [id,picture]:current)
        {
            const auto old=mWorn.find(id);
            if(old==mWorn.end() || old->second!=picture)add({picture,LLUUID::null});
        }
        add(photo);
        for(const auto& [id,picture]:current)add({picture,LLUUID::null});
        mWorn.swap(current); mBase=base; mCover=photo.asset;
        mFirst=false;
        mSettleAt=now+1.;
        mStatus="Waiting for outfit";
    }

public:
    void clear(){*this=OutfitWatch{};}
    std::string status() const {return mStatus;}

    std::optional<LLColor4> tick()
    {
        if(!MatchDetail::allowed())
        {
            clear();
            mStatus="Inventory unavailable";
            return {};
        }
        if(mSession!=gAgent.getSessionID() || mUser!=gAgentID)
        {
            clear();
            mSession=gAgent.getSessionID();
            mUser=gAgentID;
        }
        const F64 now=LLFrameTimer::getElapsedSeconds();
        if(now<mCheckAt)return {};
        mCheckAt=now+.5;
        if(LLAppearanceMgr::instance().isOutfitLocked() || LLAppearanceMgr::instance().getCOF().isNull())
        {
            // Saving or cancelling an outfit can briefly lock it without
            // changing any links. Preserve the last completed status then.
            if(mFirst || mSettleAt>0.)mStatus="Waiting for outfit";
            return {};
        }
        mPictures.refresh(now);
        inspect(now);
        if(mSettleAt<=0. || now<mSettleAt)return {};
        if(mQueue.empty())
        {
            mSettleAt=0.;
            mStatus="No outfit thumbnail";
            return {};
        }
        // A broken attachment can remain in the COF after a failed rez.
        // A stable outfit thumbnail is still usable once link changes stop.
        if(now<mSettleAt+8. && !AeloAvatarPhoto::outfitSettled())return {};
        if(mRead.image.isNull())mRead.start(mQueue.front(),now);
        mStatus="Reading outfit colors";
        MatchDetail::Swatches colors;
        if(!mRead.ready(now,colors))return {};
        mRead={};
        mQueue.erase(mQueue.begin());
        if(!colors.count)return {};
        mSettleAt=0.;
        mStatus="Following outfit";
        mQueue.clear();
        return colors.primary;
    }
};
