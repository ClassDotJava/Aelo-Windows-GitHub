/** Sidekick's saved looks and online friends. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloicondraw.h"
#include "llaelosidekickart.h"
#include "llaurexaprofiledraw.h"
#include "llaurexarlv.h"
#include "llaurexarpwardrobe.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llavataractions.h"
#include "llavatariconctrl.h"
#include "llavatarnamecache.h"
#include "llavatarpropertiesprocessor.h"
#include "llcallingcard.h"
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "llnotificationsutil.h"
#include "llstring.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewertexture.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

namespace AeloSidekickCollection
{
struct Entry
{
    LLUUID id;
    std::string name;
};

namespace Detail
{
constexpr size_t limit = 40;
inline bool alphabetic(const Entry& a,const Entry& b)
{
    const S32 order = LLStringUtil::compareInsensitive(a.name,b.name);
    return order ? order < 0 : a.id < b.id;
}

inline LLUUID root()
{
    if (gAgentID.isNull() || !gInventory.isInventoryUsable() || AurexaRLV::blocked("showinv"))
        return LLUUID::null;
    return gInventory.findCategoryUUIDForType(LLFolderType::FT_MY_OUTFITS);
}

inline LLViewerInventoryCategory* savedFolder(const LLUUID& id)
{
    const auto parent = root();
    if (parent.isNull() || id.isNull()) return nullptr;
    auto* folder = gInventory.getCategory(id);
    return folder && folder->getParentUUID()==parent && folder->getPreferredType()==LLFolderType::FT_OUTFIT
        ? folder : nullptr;
}

inline bool canWear(const LLUUID& id)
{
    return savedFolder(id) && !AurexaRLV::blocked("addoutfit") && !AurexaRLV::blocked("remoutfit") &&
        !AurexaRLV::blocked("attach") && !AurexaRLV::blocked("detach") &&
        !LLAppearanceMgr::instance().isOutfitLocked() && LLAppearanceMgr::instance().getCanReplaceCOF(id) &&
        AurexaRPWardrobe::allowAll();
}

inline bool namesVisible()
{
    return gAgentID.notNull() && !AurexaRLV::blocked("shownames");
}

inline bool online(const LLUUID& id)
{
    return namesVisible() && id.notNull() && id!=gAgentID && LLAvatarTracker::instance().isBuddyOnline(id) &&
        !LLAvatarActions::isBlocked(id);
}
} // namespace Detail

inline std::vector<Entry> outfits()
{
    std::vector<Entry> result;
    const LLUUID parent = Detail::root();
    if (parent.isNull()) return result;
    if (!gInventory.isCategoryComplete(parent)) gInventory.fetchDescendentsOf(parent);
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(parent,folders,items);
    if (!folders) return result;
    for (const auto& folder : *folders)
        if (folder && folder->getPreferredType()==LLFolderType::FT_OUTFIT)
            result.push_back({folder->getUUID(),folder->getName()});

    // Match the wardrobe's order, including favourites beyond the first page.
    std::set<LLUUID> favourites;
    if (gSavedPerAccountSettings.controlExists("AeloFavoriteOutfits"))
    {
        const LLSD ids = gSavedPerAccountSettings.getLLSD("AeloFavoriteOutfits");
        if (ids.isArray()) for (auto it=ids.beginArray();it!=ids.endArray();++it)
            favourites.insert(it->asUUID());
    }
    const auto current = LLAppearanceMgr::instance().getBaseOutfitUUID();
    const auto rank = [&](const LLUUID& id) { return id==current ? 0 : favourites.count(id) ? 1 : 2; };
    const auto count = std::min(result.size(),Detail::limit);
    std::partial_sort(result.begin(),result.begin()+count,result.end(),[&](const Entry& a,const Entry& b)
    {
        const int l=rank(a.id), r=rank(b.id);
        return l==r ? Detail::alphabetic(a,b) : l<r;
    });
    result.resize(count);
    return result;
}

inline std::vector<Entry> friendsOnline()
{
    std::vector<Entry> result;
    if (!Detail::namesVisible()) return result;
    LLAvatarTracker::buddy_map_t buddies;
    LLAvatarTracker::instance().copyBuddyList(buddies);
    for (const auto& [id,relationship] : buddies)
    {
        if (!relationship || !relationship->isOnline() || id==gAgentID || LLAvatarActions::isBlocked(id)) continue;
        LLAvatarName name;
        result.push_back({id,LLAvatarNameCache::get(id,&name) ? name.getDisplayName() : "Online friend"});
        if (result.size()==Detail::limit) break;
    }
    std::sort(result.begin(),result.end(),Detail::alphabetic);
    return result;
}

// True means the normal inventory confirmation opened. A stale confirmation
// cannot replace the look on another account or bypass a newly applied lock.
inline bool wear(const Entry& entry)
{
    const auto id = entry.id;
    if (!Detail::canWear(id)) return false;
    const LLUUID account = gAgentID;
    const auto name = gInventory.getCategory(id)->getName();
    LLNotificationsUtil::add("AurexaInventoryActionConfirm",
        LLSD().with("MESSAGE","Replace your current outfit with " + name + "?"),LLSD(),
        [account,id,name](const LLSD& notification,const LLSD& response)
        {
            if (LLNotificationsUtil::getSelectedOption(notification,response)!=0 || account!=gAgentID) return;
            if (Detail::canWear(id) && gInventory.getCategory(id)->getName()==name)
                LLAppearanceMgr::instance().replaceCurrentOutfit(id);
        });
    return true;
}

inline bool message(const Entry& entry)
{
    if (!Detail::online(entry.id) || AurexaRLV::blocked("startim") || AurexaRLV::blocked("sendim")) return false;
    LLAvatarActions::startIM(entry.id);
    return true;
}

namespace Detail
{
// Use the viewer's icon cache. A cold cache needs only one observer for the
// current slide. No profile requests are issued for the other 39 cards.
class Portrait final : public LLAvatarPropertiesObserver
{
    LLUUID mAgent, mPending;
    F64 mRequested = -60.;
public:
    LLUUID lookup(const LLUUID& id)
    {
        if (const auto* cached=LLAvatarIconIDCache::getInstance()->get(id)) return *cached;
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (!LLAvatarPropertiesProcessor::instanceExists() ||
            (mAgent==gAgentID && now-mRequested < (id==mPending ? 30. : .35))) return LLUUID::null;
        auto* processor = LLAvatarPropertiesProcessor::getInstance();
        if (mPending.notNull()) processor->removeObserver(mPending,this);
        mAgent = gAgentID;
        mPending = id;
        mRequested = now;
        processor->addObserver(id,this);
        processor->sendAvatarPropertiesRequest(id);
        return LLUUID::null;
    }

    void processProperties(void* data,EAvatarProcessorType type) override
    {
        if (!data || (type!=APT_PROPERTIES && type!=APT_PROPERTIES_LEGACY)) return;
        const auto* avatar = static_cast<const LLAvatarData*>(data);
        if (avatar->avatar_id!=mPending) return;
        LLAvatarPropertiesProcessor::getInstance()->removeObserver(mPending,this);
        if (gAgentID==mAgent && namesVisible())
            LLAvatarIconIDCache::getInstance()->add(mPending,avatar->image_id);
        mPending.setNull();
    }
};

// Most outfits store a thumbnail on the folder. Older outfits use a link
// to a snapshot in that folder. Never scan the rest of the inventory.
inline LLUUID thumbnail(LLViewerInventoryCategory* folder)
{
    if (folder->getThumbnailUUID().notNull()) return folder->getThumbnailUUID();
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(folder->getUUID(),folders,items);
    if (items) for (const auto& item : *items)
    {
        if (!item) continue;
        const auto* linked = item->getLinkedItem();
        const auto* photo = linked ? linked : item.get();
        if (photo->getActualType()==LLAssetType::AT_TEXTURE) return photo->getAssetUUID();
    }
    return LLUUID::null;
}

inline LLViewerFetchedTexture* lookImage(LLViewerInventoryCategory* folder)
{
    // Aelo's local outfit pictures take precedence over inventory thumbnails.
    // Recheck only the selected file. The viewer decodes images asynchronously.
    static LLUUID owner, selected, fileKey, asset;
    static std::string url;
    static F64 next = 0.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (owner!=gAgentID || selected!=folder->getUUID() || now>=next)
    {
        owner=gAgentID;
        selected=folder->getUUID();
        next=now+3.;
        if (!gInventory.isCategoryComplete(selected)) gInventory.fetchDescendentsOf(selected);
        asset=thumbnail(folder);
        url.clear();
        const std::string path=gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT,
            "aelo_outfit_pictures",selected.asString()+".png");
        llstat status{};
        if (!path.empty() && LLFile::stat(path,&status)==0 && status.st_size>0)
        {
            url="file://"+path;
            fileKey.generate(url+"#"+std::to_string(status.st_mtime));
        }
    }
    if (!url.empty())
    {
        auto* local=LLViewerTextureManager::getFetchedTextureFromUrl(url,FTT_LOCAL_FILE,MIPMAP_YES,
            LLGLTexture::BOOST_UI,LLViewerTexture::FETCHED_TEXTURE,0,0,fileKey);
        if (local && !local->isMissingAsset()) return local;
    }
    return asset.notNull() ? LLViewerTextureManager::getFetchedTexture(asset,FTT_DEFAULT,MIPMAP_YES,
        LLGLTexture::BOOST_UI) : nullptr;
}

inline bool showPhoto(LLViewerFetchedTexture* texture,const LLRect& rect)
{
    if (!texture) return false;
    texture->addTextureStats(F32(rect.getWidth()*rect.getHeight()));
    const S32 width=texture->getFullWidth(), height=texture->getFullHeight();
    if (width<=0 || height<=0 || texture->getDiscardLevel()<0 || !texture->hasGLTexture()) return false;
    const bool local=texture->getUrl().compare(0,7,"file://")==0;
    const S32 w=local ? texture->getOriginalWidth() : width;
    const S32 h=local ? texture->getOriginalHeight() : height;
    const LLRectf clip(0.f,F32(h)/height,F32(w)/width,0.f);
    AurexaProfileDraw::rounded(rect,.5f*rect.getWidth(),LLColor4::white,LLColor4::white,texture,
        AurexaProfileDraw::clippedCover(clip,w,h,rect.getWidth(),rect.getHeight()));
    return true;
}
} // namespace Detail

inline void drawPreview(const Entry& entry,bool isOutfit,const LLRect& box,F32 time)
{
    if (box.getWidth()<30 || box.getHeight()<24) return;
    LLViewerFetchedTexture* texture = nullptr;
    if (isOutfit)
    {
        auto* folder=Detail::savedFolder(entry.id);
        if (!folder) return;
        texture=Detail::lookImage(folder);
    }
    else
    {
        if (!Detail::online(entry.id)) return;
        static Detail::Portrait portrait;
        const auto asset=portrait.lookup(entry.id);
        if (asset.notNull()) texture=LLViewerTextureManager::getFetchedTexture(asset,FTT_DEFAULT,MIPMAP_YES,
            LLGLTexture::BOOST_UI);
    }
    if (time>0.f) AeloAppearance::premiumArtPainted=true;
    using AeloAppearance::rgb;
    using AeloSidekickArt::Flight::Paint;
    using AeloSidekickArt::Flight::Point;
    using AeloSidekickArt::Flight::Rig;
    using AurexaProfileDraw::mix;
    const auto glow=AeloSidekickArt::glow();
    const F32 lift=8.f+3.f*std::sin(time*2.4f);
    const F32 scale=llmin(box.getWidth()/300.f,box.getHeight()/176.f);
    const S32 cx=box.getCenterX(), cy=box.getCenterY()+ll_round(lift*scale);
    const S32 r=llmax(4,ll_round(61.f*scale));
    const LLRect photo(cx-r,cy+r,cx+r,cy-r);
    Rig frame(box,0.f);
    frame.centre=Point(F32(cx),F32(box.getCenterY()));
    frame.scale=scale;
    frame.right=Point(scale,0.f);
    frame.up=Point(0.f,scale);
    {
        const Paint p(frame);
        const Point base(0.f,-62.f);
        p.aura(base,136.f,22.f,glow%.48f);
        p.aura({0.f,lift},92.f,79.f,glow%.62f);
        const auto& unit=AurexaProfileDraw::unitCircle();
        const auto ring=[&](Point centre,F32 rx,F32 ry,F32 spin,F32 width)
        {
            Point prev=centre+Point(rx,0.f);
            const Point beam(std::cos(spin),std::sin(spin));
            for (S32 i=4;i<=AurexaProfileDraw::circleSegments;i+=4)
            {
                const Point u=unit[size_t(i)], next=centre+Point(u[VX]*rx,u[VY]*ry);
                const F32 shine=std::pow(llmax(0.f,beam*u),6.f);
                p.line(prev,next,width,mix(glow,LLColor4::white,shine)%(.34f+.66f*shine));
                prev=next;
            }
            const Point light=centre+Point(beam[VX]*rx,beam[VY]*ry);
            p.aura(light,10.f,7.f,glow%.86f);
            p.dome(light,2.6f,2.6f,LLColor4::white,glow);
        };
        ring(base,114.f,17.f,time*1.8f,1.7f);
        ring(base,81.f,10.f,-time*2.3f+2.4f,1.4f);
        ring({0.f,lift},68.f,68.f,time*.91f+.67f,1.9f);
    }
    LLRect rim=photo;
    rim.stretch(llmax(1,ll_round(scale*2.f)));
    AurexaProfileDraw::ellipse(rim,LLColor4::white,glow);
    AurexaProfileDraw::ellipse(photo,rgb(0x104854),rgb(0x0c213e));
    if (!Detail::showPhoto(texture,photo))
    {
        const S32 a=ll_round(.61f*r);
        const LLRect icon(cx-a,cy+a,cx+a,cy-a);
        const LLColor4 light=mix(glow,LLColor4::white,.55f+.32f*std::sin(3.f*time));
        AeloIconDraw::draw(isOutfit ? AeloIcons::Icon::Outfit : AeloIcons::Icon::People,icon,light,false,false);
    }
}
} // namespace AeloSidekickCollection
