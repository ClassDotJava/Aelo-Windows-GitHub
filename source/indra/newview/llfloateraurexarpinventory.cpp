/** Native, viewport-bounded Wardrobe & Vault browser. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloappearance.h"
#include "llaurexainventoryactivate.h"
#include "llfloateraurexarpinventory.h"
#include "llaurexarp.h"
#include "llaurexarpfood.h"

#include "llaurexarpinventoryindex.h"
#include "llaurexainventoryfetch.h"
#include "llaurexarpinventorynav.h"
#include "llaurexathemepalette.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llavatarname.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcallbacklist.h"
#include "llclipboard.h"
#include "llcombobox.h"
#include "lldate.h"
#include "lldir.h"
#include "llfloaterreg.h"
#include "llfloatersidepanelcontainer.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llfocusmgr.h"
#include "llinventoryicon.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llinventoryobserver.h"
#include "llsdutil.h"
#include "llsdserialize.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llscrollbar.h"
#include "llscrolllistctrl.h"
#include "llsliderctrl.h"
#include "lltextbox.h"
#include "lltooltip.h"
#include "lltooldraganddrop.h"
#include "lltoolbarview.h"
#include "llrptopbar.h"
#include "llui.h"
#include "lluiimage.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewertexture.h"
#include "workqueue.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <sstream>
#include <optional>
#include <iterator>
#include <type_traits>
#include <unordered_set>

namespace
{
constexpr const char* vaultName = "aurexa_rp_inventory";
constexpr S32 scrollWidth = 16;
constexpr size_t captureLimit = 192;
constexpr size_t deltaLimit = 8192;
constexpr S32 sectionHeight = 28;
constexpr const char* vaultState = "AurexaWardrobeVaultState";
constexpr const char* tidyState = "AurexaWardrobeVaultTidyState";
constexpr size_t maxTags=120000;
struct CreatorName
{
    std::string name;
    F64 first=0., next=0.;
};
std::unordered_map<LLUUID,CreatorName> creatorNames;
U64 creatorRevision=0;

bool excludedFolder(LLFolderType::EType type)
{
    return type == LLFolderType::FT_TRASH || type == LLFolderType::FT_CURRENT_OUTFIT
        || type == LLFolderType::FT_OUTBOX || type == LLFolderType::FT_MARKETPLACE_LISTINGS;
}

std::string creatorName(const LLUUID& creator,bool request=false)
{
    if (creator.isNull()) return {};
    if (!request)
    {
        const auto found=creatorNames.find(creator);
        return found==creatorNames.end()?std::string():found->second.name;
    }
    const auto now=LLFrameTimer::getTotalSeconds();
    if (creatorNames.size()>=20000 && !creatorNames.count(creator)) return {};
    auto& cached=creatorNames.try_emplace(creator,CreatorName{{},now,now}).first->second;
    if (cached.name.empty() && now>=cached.next)
    {
        LLAvatarName name;
        if (LLAvatarNameCache::get(creator,&name))
        {
            cached.name=name.getDisplayName();
            if (!cached.name.empty()) ++creatorRevision;
        }
        cached.next=now+(now-cached.first<8. ? 1. : 30.);
    }
    return cached.name;
}

std::string creatorName(const LLViewerInventoryItem& item) { return creatorName(item.getCreatorUUID()); }

std::string middleLabel(const LLFontGL* font,const std::string& value,S32 width)
{
    if (width<=0 || font->getWidth(value)<=width) return value;
    const auto name=utf8str_to_wstring(value);
    for (auto size=std::min<size_t>(name.size(),64);size>2;--size)
    {
        const auto head=size/2,tail=size-head;
        const auto shown=wstring_to_utf8str(name.substr(0,head))+"…"+wstring_to_utf8str(name.substr(name.size()-tail));
        if (font->getWidth(shown)<=width) return shown;
    }
    return "…";
}

std::vector<LLUUID> folderPath(LLUUID folder)
{
    std::vector<LLUUID> path;
    const auto root = gInventory.getRootFolderID();
    while (folder.notNull() && path.size()<128)
    {
        const auto* category = gInventory.getCategory(folder);
        if (!category || excludedFolder(category->getPreferredType())) break;
        path.push_back(folder);
        if (folder == root) break;
        folder = category->getParentUUID();
    }
    if (path.empty() || path.back()!=root) return {};
    std::reverse(path.begin(),path.end());
    return path;
}

std::string pathLabel(const LLUUID& folder)
{
    std::string result;
    for (const auto& id : folderPath(folder))
    {
        const auto* category = gInventory.getCategory(id);
        if (!category) continue;
        if (!result.empty()) result += " / ";
        result += category->getName();
    }
    return result;
}

std::string permissions(const LLViewerInventoryItem& item)
{
    const auto mask = item.getPermissions().getMaskOwner();
    return std::string(mask & PERM_COPY ? "Copy" : "No copy")
        + (mask & PERM_MODIFY ? "  ·  Modify" : "  ·  No modify")
        + (mask & PERM_TRANSFER ? "  ·  Transfer" : "  ·  No transfer");
}

void text(const LLFontGL* font, const std::string& value, S32 x, S32 y, S32 width, const LLColor4& color)
{
    if (width <= 0) return;
    font->renderUTF8(value,0,F32(x),F32(y),color,LLFontGL::LEFT,LLFontGL::BASELINE,
        LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,width,nullptr,true);
}

void thumbnail(const LLViewerInventoryItem& item, const LLRect& bounds, const LLColor4& accent)
{
    if (const auto id = item.getThumbnailUUID(); id.notNull())
    {
        auto* image = LLViewerTextureManager::getFetchedTexture(id, FTT_DEFAULT);
        if (image && !image->isMissingAsset())
        {
            image->addTextureStats(F32(bounds.getWidth() * bounds.getHeight()));
            const auto width = image->getWidth();
            const auto height = image->getHeight();
            if (width >= 20 && height >= 20 && image->getDiscardLevel() >= 0)
            {
                const F32 scale = std::min({1.f,F32(bounds.getWidth()) / width,F32(bounds.getHeight()) / height});
                const S32 drawnWidth = llmax(1,ll_round(width * scale));
                const S32 drawnHeight = llmax(1,ll_round(height * scale));
                gl_draw_scaled_image(bounds.mLeft + (bounds.getWidth() - drawnWidth) / 2,
                    bounds.mBottom + (bounds.getHeight() - drawnHeight) / 2,drawnWidth,drawnHeight,image);
                return;
            }
        }
    }
    const auto icon = LLInventoryIcon::getIcon(item.getType(),item.getInventoryType(),item.getFlags());
    if (icon.notNull())
    {
        const S32 size = std::min({bounds.getWidth(),bounds.getHeight(),46});
        icon->draw(bounds.mLeft+(bounds.getWidth()-size)/2,bounds.mBottom+(bounds.getHeight()-size)/2,size,size,accent);
    }
}

class VaultCards final : public LLPanel
{
public:
    struct Params : public LLInitParam::Block<Params, LLPanel::Params> {};
    explicit VaultCards(const Params& params) : LLPanel(params) {}

    enum class Kind { None, Item, Folder, Section, Variant, Variants };
    struct Hit { LLUUID id; Kind kind = Kind::None; size_t index = 0; bool chevron = false; };

    bool postBuild() override
    {
        LLScrollbar::Params params;
        params.name = "inventory_scroll";
        params.orientation = LLScrollbar::VERTICAL;
        params.doc_size = 0;
        params.doc_pos = 0;
        params.page_size = 1;
        params.step_size = 42;
        mScroll = LLUICtrlFactory::create<LLScrollbar>(params);
        addChild(mScroll);
        return true;
    }

    void setTree() { mTree = true; mLayoutDirty = true; }
    void setResults(std::shared_ptr<const RPInventory::Matches> results)
    {
        mResults = std::move(results);
        mPaths.clear();
        mLayoutDirty = true;
    }
    void setList(bool list) { mList = list; resetScroll(); }
    void setSpacing(S32 value) { mGap = value; mLayoutDirty = true; }
    void setSize(S32 value) { mSize = value; mLayoutDirty = true; }
    void resetScroll() { mLayoutDirty = true; if (mScroll) mScroll->setDocPos(0); }
    void onClick(std::function<void(const Hit&,MASK,bool)> callback) { mClick = std::move(callback); }
    void onDrop(std::function<void(S32,S32)> callback) { mDrop = std::move(callback); }
    void onInventoryDrag(std::function<void()> callback) { mInventoryDrag = std::move(callback); }
    void onContext(std::function<void(const Hit&)> callback) { mContext = std::move(callback); }
    void onMarquee(std::function<void(const std::vector<LLUUID>&,MASK)> callback) { mSelectArea=std::move(callback); }
    void select(const LLUUID& id) { mFocus = id; }
    void setSelection(const std::unordered_set<LLUUID>& ids) { mSelection = ids; }
    std::shared_ptr<const RPInventory::Matches> results() const { return mResults; }
    void requestReveal(const LLUUID& id) { mRevealItem=id; }

    Hit at(S32 x,S32 y)
    {
        layout();
        if (!mScroll || !mResults || x<0 || x>=mWidth-scrollWidth || y<0 || y>=mHeight) return {};
        const S32 document = mHeight-y+mScroll->getDocPos()-1;
        if (mTree)
        {
            const size_t index = document/sectionHeight;
            if (index>=mResults->tree.size()) return {};
            const auto& row=mResults->tree[index];
            return {row.id,Kind::Folder,index,row.expandable && x<28+S32(std::min(8u,row.depth))*13};
        }
        if (y>=mHeight-sectionHeight)
            if (const auto* first=blockAt(mScroll->getDocPos()); first && first->kind==Kind::Item && first->section!=noSection)
                return {mResults->sections[first->section].folder.id,Kind::Section,first->section,true};
        const auto* block = blockAt(document);
        if (!block) return {};
        if (block->kind==Kind::Section) return {mResults->sections[block->first].folder.id,Kind::Section,block->first,true};
        const S32 col=x/mColumnWidth, yInBlock=document-block->top;
        const auto offset=size_t(yInBlock/mRowHeight)*mColumns+col;
        if (col>=mColumns || offset>=block->count || x%mColumnWidth>=mColumnWidth-mGap
            || yInBlock%mRowHeight>=mRowHeight-mGap) return {};
        const auto index=block->first+offset;
        if (block->kind==Kind::Folder) return {mResults->childFolders[index].id,Kind::Folder,index,false};
        const auto id=mResults->items[index];
        if (const auto found=mResults->products.find(id);found!=mResults->products.end() && found->second.count>1)
        {
            const auto& variants=found->second.variants;
            const S32 withinY=yInBlock%mRowHeight;
            const S32 cardHeight=mRowHeight-mGap;
            if (withinY>=cardHeight-22 && withinY<cardHeight-4 && x%mColumnWidth>=10)
            {
                const S32 step=llmax(1,(mColumnWidth-mGap-20)/4);
                const auto chip=size_t((x%mColumnWidth-10)/step);
                if (chip<3 && chip<variants.size()) return {variants[chip].first,Kind::Variant,index,false};
            }
            return {id,Kind::Variants,index,false};
        }
        return {id,Kind::Item,index,false};
    }

    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if (LLPanel::handleScrollWheel(x,y,clicks)) return true;
        return mScroll && mScroll->setDocPos(mScroll->getDocPos()+clicks*48);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if (LLPanel::handleMouseDown(x,y,mask)) return true;
        const auto hit=at(x,y);
        if (hit.kind==Kind::None)
        {
            if (mTree || !mSelectArea || x<0 || x>=mWidth-scrollWidth || y<0 || y>=mHeight) return false;
            setFocus(true);
            mPressX=mDragX=x;
            mPressY=mDragY=y;
            mMarquee=true;
            mDragging=false;
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        setFocus(true);
        mFocus=hit.id;
        if (mClick) mClick(hit,mask,false);
        if (!mTree && (hit.kind==Kind::Item || hit.kind==Kind::Variant) &&
            ((mask==MASK_NONE && mDrop) || (mask==MASK_ALT && mInventoryDrag)))
        {
            mPressX=x; mPressY=y; mDragging=false;
            mNativeDrag=mask==MASK_ALT;
            gFocusMgr.setMouseCapture(this);
        }
        return true;
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if (gFocusMgr.getMouseCapture()==this)
        {
            mDragX=llclamp(x,0,mWidth-scrollWidth);
            mDragY=llclamp(y,0,mHeight);
            mDragging=mDragging || std::abs(x-mPressX)>5 || std::abs(y-mPressY)>5;
            if (mDragging && mNativeDrag)
            {
                gFocusMgr.setMouseCapture(nullptr);
                mInventoryDrag();
                return true;
            }
        }
        mHover=at(x,y).id;
        return LLPanel::handleHover(x,y,mask) || mHover.notNull();
    }
    void onMouseLeave(S32 x,S32 y,MASK mask) override
    {
        mHover.setNull();
        LLPanel::onMouseLeave(x,y,mask);
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if (gFocusMgr.getMouseCapture()!=this) return LLPanel::handleMouseUp(x,y,mask);
        const bool drop=mDragging, marquee=mMarquee;
        gFocusMgr.setMouseCapture(nullptr);
        if (marquee && mSelectArea) mSelectArea(drop?areaItems():std::vector<LLUUID>(),mask);
        else if (drop && mDrop)
        {
            S32 screenX=0,screenY=0;
            localPointToScreen(x,y,&screenX,&screenY);
            mDrop(screenX,screenY);
        }
        return true;
    }
    void onMouseCaptureLost() override { mDragging=mMarquee=mNativeDrag=false; }
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override
    {
        const auto hit=at(x,y);
        if (hit.kind==Kind::None) return LLPanel::handleDoubleClick(x,y,mask);
        if (mClick) mClick(hit,mask,true);
        return true;
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override
    {
        const auto hit=at(x,y);
        if (hit.kind!=Kind::Item || !mContext) return LLPanel::handleRightMouseDown(x,y,mask);
        mContext(hit);
        return true;
    }
    bool handleToolTip(S32 x,S32 y,MASK mask) override
    {
        const auto hit=at(x,y);
        if (hit.kind==Kind::Item || hit.kind==Kind::Variant || hit.kind==Kind::Variants)
            if (const auto* item=gInventory.getItem(hit.id))
            {
                std::string tip = item->getName()+"\n"+permissions(*item)+"\n"+pathLabel(item->getParentUUID());
                const auto action = RPInventory::activationHint(hit.id);
                if (!action.empty()) tip += "\n" + action;
                LLToolTipMgr::instance().show(tip);
                return true;
            }
        if (hit.kind==Kind::Folder)
            if (const auto* folder=gInventory.getCategory(hit.id))
            {
                LLToolTipMgr::instance().show(pathLabel(folder->getUUID()));
                return true;
            }
        return LLPanel::handleToolTip(x,y,mask);
    }

    bool handleKeyHere(KEY key,MASK mask) override
    {
        if (mask!=MASK_NONE || !mResults || !mScroll) return LLPanel::handleKeyHere(key,mask);
        if (mTree && !mResults->tree.empty())
        {
            const auto& rows=mResults->tree;
            const auto found=std::find_if(rows.begin(),rows.end(),[this](const auto& row){return row.id==mFocus;});
            S32 row=found==rows.end()?0:static_cast<S32>(found-rows.begin());
            if (key==KEY_UP) --row;
            else if (key==KEY_DOWN) ++row;
            else if (key!=KEY_RETURN && key!=KEY_LEFT && key!=KEY_RIGHT) return LLPanel::handleKeyHere(key,mask);
            row=llclamp(row,0,S32(rows.size())-1);
            mFocus=rows[row].id;
            revealY(row*sectionHeight,sectionHeight);
            if (mClick && (key==KEY_RETURN || (key==KEY_LEFT && rows[row].open) || (key==KEY_RIGHT && !rows[row].open)))
                mClick({mFocus,Kind::Folder,size_t(row),key!=KEY_RETURN},MASK_NONE,true);
            return true;
        }
        if (key==KEY_RETURN && mFocus.notNull() && gInventory.getCategory(mFocus))
        {
            if (mClick) mClick({mFocus,Kind::Folder},MASK_NONE,true);
            return true;
        }
        const auto& items=mResults->items;
        if (items.empty()) return LLPanel::handleKeyHere(key,mask);
        const auto found=std::find(items.begin(),items.end(),mFocus);
        S32 index=found==items.end()?0:static_cast<S32>(found-items.begin());
        if (key==KEY_LEFT) --index;
        else if (key==KEY_RIGHT) ++index;
        else if (key==KEY_UP) index-=mColumns;
        else if (key==KEY_DOWN) index+=mColumns;
        else if (key==KEY_HOME) index=0;
        else if (key==KEY_END) index=S32(items.size())-1;
        else return LLPanel::handleKeyHere(key,mask);
        index=llclamp(index,0,S32(items.size())-1);
        mFocus=items[index];
        for (const auto& block : mBlocks)
            if (block.kind==Kind::Item && size_t(index)>=block.first && size_t(index)<block.first+block.count)
            {
                revealY(block.top+S32((index-block.first)/mColumns)*mRowHeight,mRowHeight);
                break;
            }
        const auto product=mResults->products.find(mFocus);
        const auto kind=product!=mResults->products.end() && product->second.count>1?Kind::Variants:Kind::Item;
        if (mClick) mClick({mFocus,kind,size_t(index)},MASK_NONE,false);
        return true;
    }

    void revealFolder(const LLUUID& id)
    {
        mRevealFolder=id;
    }

    void draw() override
    {
        layout();
        if (mTree && mRevealFolder.notNull() && mResults)
        {
            const auto& rows=mResults->tree;
            const auto found=std::find_if(rows.begin(),rows.end(),[this](const auto& row){return row.id==mRevealFolder;});
            if (found!=rows.end())
            {
                revealY(S32(found-rows.begin())*sectionHeight,sectionHeight);
                mRevealFolder.setNull();
            }
        }
        if (mRevealItem.notNull() && mResults && !mTree)
        {
            const auto found=std::find(mResults->items.begin(),mResults->items.end(),mRevealItem);
            if (found!=mResults->items.end())
            {
                const auto index=static_cast<size_t>(found-mResults->items.begin());
                for (const auto& block : mBlocks)
                    if (block.kind==Kind::Item && index>=block.first && index<block.first+block.count)
                    {
                        revealY(block.top+S32((index-block.first)/mColumns)*mRowHeight,mRowHeight);
                        break;
                    }
                mRevealItem.setNull();
            }
        }
        if (mScroll && mResults && mHeight>0)
        {
            const LLLocalClipRect clip(LLRect(0,mHeight,mWidth-scrollWidth,0));
            const auto& palette=AurexaThemePalette::current();
            static LLCachedControl<bool> reducedMotion(gSavedSettings,"AurexaReducedMotion");
            mLoadingTone=reducedMotion ? .18f :
                .18f+.12f*F32(std::sin(LLFrameTimer::getTotalSeconds()*5.));
            const S32 scroll=mScroll->getDocPos();
            if (mTree)
            {
                const auto& rows=mResults->tree;
                for (size_t i=scroll/sectionHeight; i<rows.size() && S32(i)*sectionHeight<scroll+mHeight; ++i)
                    drawFolderRow(rows[i],mHeight+scroll-S32(i)*sectionHeight,palette,true);
            }
            else
            {
                const Block* first=blockAt(scroll);
                const RPInventory::FolderRow* sticky=nullptr;
                if (first && first->kind==Kind::Item && first->section!=noSection)
                    sticky=&mResults->sections[first->section].folder;
                for (auto block=first; block && block!=mBlocks.data()+mBlocks.size() && block->top<scroll+mHeight; ++block)
                {
                    if (block->kind==Kind::Section)
                    {
                        drawFolderRow(mResults->sections[block->first].folder,mHeight+scroll-block->top,palette,false);
                        continue;
                    }
                    const S32 firstRow=llmax(0,(scroll-block->top)/mRowHeight);
                    for (size_t offset=size_t(firstRow)*mColumns; offset<block->count; ++offset)
                    {
                        const S32 document=block->top+S32(offset/mColumns)*mRowHeight;
                        if (document>=scroll+mHeight) break;
                        const S32 left=S32(offset%mColumns)*mColumnWidth;
                        const S32 top=mHeight+scroll-document;
                        drawTile(block->kind,block->first+offset,left,top,palette);
                    }
                }
                if (sticky) drawFolderRow(*sticky,mHeight,palette,false);
                if (mBlocks.empty())
                    text(LLFontGL::getFontSansSerif(),!mResults->scoped || mResults->folderLoaded?"No matching items":"Loading folder…",
                        10,mHeight-27,mWidth-scrollWidth-20,palette.muted);
                if (mMarquee && mDragging)
                {
                    auto outline=palette.accent;
                    outline.mV[3]=.18f;
                    gl_rect_2d(dragRect(),outline);
                    gl_rect_2d(dragRect(),palette.accent,false);
                }
            }
        }
        LLPanel::draw();
    }
private:
    static constexpr size_t noSection=size_t(-1);
    struct Block { Kind kind; size_t first,count,section; S32 top,height; };

    LLRect dragRect() const
    {
        return LLRect(llmin(mPressX,mDragX),llmax(mPressY,mDragY),llmax(mPressX,mDragX),llmin(mPressY,mDragY));
    }

    std::vector<LLUUID> areaItems() const
    {
        std::vector<LLUUID> ids;
        if (!mResults || !mScroll) return ids;
        const auto area=dragRect();
        const S32 origin=mHeight+mScroll->getDocPos();
        const S32 firstY=origin-area.mTop, lastY=origin-area.mBottom;
        for (auto block=blockAt(firstY); block && block!=mBlocks.data()+mBlocks.size() && block->top<=lastY; ++block)
        {
            if (block->kind!=Kind::Item) continue;
            const size_t start=size_t(llmax(0,(firstY-block->top)/mRowHeight))*mColumns;
            for (size_t i=start;i<block->count && ids.size()<500;++i)
            {
                const S32 y=block->top+S32(i/mColumns)*mRowHeight;
                if (y>lastY) break;
                const S32 x=S32(i%mColumns)*mColumnWidth;
                const LLRect bounds(x,origin-y,x+mColumnWidth-mGap,origin-y-mRowHeight+mGap);
                if (bounds.overlaps(area))
                {
                    const auto id=mResults->items[block->first+i];
                    const auto product=mResults->products.find(id);
                    if (product==mResults->products.end() || product->second.count==1) ids.push_back(id);
                }
            }
        }
        return ids;
    }

    const Block* blockAt(S32 y) const
    {
        const auto it=std::upper_bound(mBlocks.begin(),mBlocks.end(),y,[](S32 value,const Block& block){return value<block.top;});
        if (it==mBlocks.begin()) return nullptr;
        const auto& block=*std::prev(it);
        return y<block.top+block.height?&block:nullptr;
    }
    void revealY(S32 top,S32 height)
    {
        layout();
        const S32 scroll=mScroll->getDocPos();
        if (top<scroll) mScroll->setDocPos(top);
        else if (top+height>scroll+mHeight) mScroll->setDocPos(top+height-mHeight);
    }
    void layout()
    {
        if (!mScroll) return;
        const S32 width=getRect().getWidth(),height=getRect().getHeight();
        if (!mLayoutDirty && width==mWidth && height==mHeight) return;
        mWidth=width; mHeight=height; mLayoutDirty=false;
        const S32 usable=llmax(1,width-scrollWidth);
        mColumns=mList?1:llmax(1,usable/mSize);
        mColumnWidth=llmax(1,usable/mColumns);
        mRowHeight=(mList?54:mSize+23)+mGap;
        mBlocks.clear();
        S32 document=0;
        const auto append=[&](Kind kind,size_t first,size_t count,size_t section)
        {
            if (!count) return;
            const S32 size=kind==Kind::Section?sectionHeight:S32((count+mColumns-1)/mColumns)*mRowHeight;
            mBlocks.push_back({kind,first,count,section,document,size});
            document+=size;
        };
        if (mResults)
        {
            if (mTree) document=S32(mResults->tree.size())*sectionHeight;
            else if (!mResults->sections.empty())
                for (size_t i=0;i<mResults->sections.size();++i)
                {
                    const auto& section=mResults->sections[i];
                    append(Kind::Section,i,1,i);
                    append(Kind::Item,section.first,section.count,i);
                }
            else
            {
                append(Kind::Folder,0,mResults->childFolders.size(),noSection);
                append(Kind::Item,0,mResults->items.size(),noSection);
            }
        }
        const LLRect rect(usable,height,width,0);
        if (mScroll->getRect()!=rect)
        {
            mScroll->reshape(rect.getWidth(),rect.getHeight());
            mScroll->setRect(rect);
        }
        mScroll->setPageSize(height);
        mScroll->setDocSize(document);
        mScroll->setVisible(document>height);
    }
    void drawFolderRow(const RPInventory::FolderRow& row,S32 top,const AurexaThemePalette::Palette& palette,bool tree)
    {
        const auto* folder=gInventory.getCategory(row.id);
        if (!folder) return;
        const S32 left=std::min(8u,row.depth)*13+6;
        const S32 right=mWidth-scrollWidth;
        if (AeloAppearance::enabled())
        {
            const F32 tint = mFocus == row.id ? .19f : mHover == row.id ? .12f : .035f;
            AeloAppearance::shape(LLRect(2, top - 1, right - 2, top - sectionHeight + 1),
                6.f, AurexaProfileDraw::mix(palette.surface, palette.accent, tint));
        }
        else gl_rect_2d(0,top,right,top-sectionHeight,(mFocus==row.id||mHover==row.id)?palette.frame:palette.surface);
        const auto* font=LLFontGL::getFontSansSerifSmall();
        if (row.expandable) text(font,row.open?"▾":"▸",left,top-17,16,palette.accent);
        const auto image=LLUI::getUIImage("Inv_FolderClosed");
        if (image.notNull()) image->draw(left+15,top-21,14,14,palette.accent);
        const S32 nameWidth=right-left-72;
        text(font,middleLabel(font,row.label.empty()?folder->getName():row.label,nameWidth),
            left+33,top-17,nameWidth,palette.text);
        if (row.loaded) text(font,std::to_string(row.count),right-36,top-17,34,palette.muted);
        else gl_rect_2d(right-31,top-10,right-10,top-17,lerp(palette.frame,palette.accent,mLoadingTone));
        if (!tree) gl_rect_2d(0,top-sectionHeight+1,right,top-sectionHeight,palette.frame);
    }
    void drawTile(Kind kind,size_t index,S32 x,S32 top,const AurexaThemePalette::Palette& palette)
    {
        const S32 width=mColumnWidth-mGap,bottom=top-mRowHeight+mGap;
        const LLUUID id=kind==Kind::Folder?mResults->childFolders[index].id:mResults->items[index];
        const bool selected=mSelection.count(id)||mFocus==id;
        const auto card=LLUI::getUIImage("Rounded_Rect");
        const auto& edge=(selected||mHover==id)?palette.accent:palette.frame;
        if (AeloAppearance::enabled())
        {
            LLRect box(x, top, x + width, bottom);
            AeloAppearance::shape(box, 12.f, edge);
            box.stretch(selected ? -2 : -1);
            AeloAppearance::shape(box, 11.f, AurexaProfileDraw::mix(palette.surface, palette.accent,
                selected ? .14f : mHover == id ? .075f : .025f));
        }
        else if (card.notNull())
        {
            card->drawSolid(x,bottom,width,top-bottom,edge);
            card->drawSolid(x+1,bottom+1,width-2,top-bottom-2,palette.surface);
        }
        else gl_rect_2d(x,top,x+width,bottom,palette.surface);
        const auto* regular=LLFontGL::getFontSansSerif();
        const auto* small=LLFontGL::getFontSansSerifSmall();
        if (kind==Kind::Folder)
        {
            const auto* folder=gInventory.getCategory(id);
            if (!folder) return;
            const auto image=LLUI::getUIImage("Inv_FolderClosed");
            const S32 iconSize=mList?24:44;
            const auto sample=mResults->folderSamples.find(id);
            if (!mList && sample!=mResults->folderSamples.end() && sample->second.front().notNull())
            {
                const S32 tile=std::max(16,std::min((width-28)/2,(top-bottom-57)/2));
                const S32 left=x+(width-tile*2-4)/2;
                for (size_t i=0;i<sample->second.size();++i)
                    if (const auto* item=gInventory.getItem(sample->second[i]))
                    {
                        const S32 tx=left+S32(i%2)*(tile+4);
                        const S32 ty=top-8-S32(i/2)*(tile+4);
                        gl_rect_2d(tx,ty,tx+tile,ty-tile,palette.frame);
                        thumbnail(*item,LLRect(tx+2,ty-2,tx+tile-2,ty-tile+2),palette.accent);
                    }
            }
            else if (image.notNull()) image->draw(x+(mList?10:(width-iconSize)/2),
                mList?bottom+13:top-iconSize-25,iconSize,iconSize,palette.accent);
            const auto& row=mResults->childFolders[index];
            text(regular,row.label.empty()?folder->getName():row.label,x+(mList?45:10),
                mList?top-19:bottom+44,width-(mList?55:20),palette.text);
            text(small,row.loaded?std::to_string(row.count)+" entries":"Loading…",x+(mList?45:10),
                mList?top-37:bottom+25,width-(mList?55:20),palette.muted);
            return;
        }
        const auto* item=gInventory.getItem(id);
        if (!item || !item->isFinished()) return;
        const S32 bodyLeft=x+(mList?51:10),bodyWidth=width-(mList?61:20);
        const S32 nameY=mList?top-17:bottom+57;
        const LLRect art=mList?LLRect(x+9,top-7,x+41,bottom+7):LLRect(x+8,top-8,x+width-8,bottom+74);
        if (!mList)
        {
            auto fill=palette.fills[size_t(static_cast<U32>(item->getType()))%palette.fills.size()];
            fill.mV[VALPHA]=.18f;
            gl_rect_2d(art,fill);
        }
        const auto preview=mResults->previews.find(id);
        const auto* artwork=preview==mResults->previews.end()?item:gInventory.getItem(preview->second);
        thumbnail(artwork?*artwork:*item,art,palette.accent);
        const auto product=mResults->products.find(id);
        const bool grouped=product!=mResults->products.end() && product->second.count>1;
        const auto& nameText=grouped?product->second.name:item->getName();
        const auto name=utf8str_to_wstring(nameText);
        if (mList || regular->getWidth(nameText)<=bodyWidth)
            text(regular,nameText,bodyLeft,nameY,bodyWidth,palette.text);
        else
        {
            size_t head=std::min(name.size(),size_t(64));
            while (head>1 && regular->getWidth(wstring_to_utf8str(name.substr(0,head)))>bodyWidth) --head;
            const auto remainder=name.size()-head;
            size_t tail=std::min(remainder,size_t(64));
            while (tail>1 && regular->getWidth("…"+wstring_to_utf8str(name.substr(name.size()-tail)))>bodyWidth) --tail;
            text(regular,wstring_to_utf8str(name.substr(0,head)),bodyLeft,nameY,bodyWidth,palette.text);
            text(regular,(tail<remainder?"…":std::string())+wstring_to_utf8str(name.substr(name.size()-tail)),
                bodyLeft,nameY-15,bodyWidth,palette.text);
        }
        if (AurexaRP::active())
            if (const auto food=AurexaRPFood::ruleForItem(item->getUUID());food.isMap())
            {
                std::string tag=food["drink"].asBoolean()?"Drink":"Food";
                if (food["servings"].asInteger()>1) tag+=" \xC2\xB7 "+std::to_string(AurexaRPFood::servingsLeft(food));
                const S32 w=small->getWidth(tag)+12;
                const LLRect pill(art.mLeft+3,art.mTop-3,art.mLeft+3+w,art.mTop-19);
                const bool ready=AurexaRPFood::canEat(food);
                LLColor4 tone=ready?palette.accent:palette.muted;
                tone.mV[VALPHA]=.9f;
                gl_rect_2d(pill,tone);
                text(small,tag,pill.mLeft+6,pill.mBottom+3,w,LLColor4::white);
            }
        auto creator=creatorName(*item);
        if (creator.empty())
            if (const auto brand=mResults->brands.find(id);brand!=mResults->brands.end()) creator=brand->second;
        const S32 creatorY=mList?top-34:bottom+26;
        if (!mList || !grouped) text(small,creator,bodyLeft,creatorY,bodyWidth,palette.muted);
        if (!mList && item->getThumbnailUUID().isNull() && !creator.empty())
            text(small,wstring_to_utf8str(utf8str_to_wstring(creator).substr(0,1)),art.mLeft+5,art.mBottom+6,20,palette.text);
        if (grouped)
        {
            const auto& variants=product->second.variants;
            const S32 step=llmax(1,(width-20)/4);
            for (size_t i=0;i<std::min<size_t>(variants.size(),4);++i)
            {
                const S32 left=x+10+S32(i)*step;
                gl_rect_2d(left,bottom+22,left+step-3,bottom+4,palette.frame);
                const auto label=i==3?"+"+std::to_string(variants.size()-3):variants[i].second;
                text(small,label,left+3,bottom+9,step-7,palette.text);
            }
        }
        else if (!mList)
        {
            const auto mask=item->getPermissions().getMaskOwner();
            const auto lock=LLUI::getUIImage("Lock");
            S32 left=bodyLeft;
            for (const auto& [permission,caption] : {std::pair{PERM_COPY,"C"},std::pair{PERM_MODIFY,"M"},std::pair{PERM_TRANSFER,"T"}})
                if (!(mask&permission))
                {
                    if (lock.notNull()) lock->draw(left,bottom+5,9,10,palette.muted);
                    text(small,caption,left+10,bottom+6,9,palette.muted);
                    left+=19;
                }
        }
        if (mResults->showPaths && !grouped)
        {
            if (mPaths.size()>=1024) mPaths.clear();
            const auto folder=item->getParentUUID();
            auto it=mPaths.find(folder);
            if (it==mPaths.end()) it=mPaths.emplace(folder,pathLabel(folder)).first;
            text(small,it->second,bodyLeft+(mList?0:44),mList?bottom+4:bottom+10,
                bodyWidth-(mList?0:44),palette.muted);
        }
        if (selected||mHover==id) text(small,selected?"☑":"☐",x+width-21,top-17,18,palette.accent);
    }

    LLScrollbar* mScroll=nullptr;
    S32 mSize=158,mGap=16,mColumns=1,mColumnWidth=1,mRowHeight=178,mWidth=0,mHeight=0,mPressX=0,mPressY=0;
    S32 mDragX=0,mDragY=0;
    F32 mLoadingTone=.18f;
    bool mList=false,mTree=false,mLayoutDirty=true,mDragging=false,mMarquee=false,mNativeDrag=false;
    LLUUID mFocus,mHover,mRevealItem,mRevealFolder;
    std::unordered_set<LLUUID> mSelection;
    std::unordered_map<LLUUID,std::string> mPaths;
    std::vector<Block> mBlocks;
    std::function<void(const Hit&,MASK,bool)> mClick;
    std::function<void(S32,S32)> mDrop;
    std::function<void()> mInventoryDrag;
    std::function<void(const Hit&)> mContext;
    std::function<void(const std::vector<LLUUID>&,MASK)> mSelectArea;
    std::shared_ptr<const RPInventory::Matches> mResults;
};

// XUI keys registrations by the parameter block's type, including during startup.
static_assert(!std::is_same_v<VaultCards::Params, LLPanel::Params>);
LLDefaultChildRegistry::Register<VaultCards> cardsFactory("aurexa_rp_inventory_cards");

class VaultPreview final : public LLPanel
{
public:
    struct Params : public LLInitParam::Block<Params, LLPanel::Params> {};
    explicit VaultPreview(const Params& params) : LLPanel(params) {}
    void select(const LLUUID& id) { mItem=id; }
    void draw() override
    {
        if (const auto* item=gInventory.getItem(mItem))
        {
            const auto palette=AurexaThemePalette::current();
            LLRect bounds(0,getRect().getHeight(),getRect().getWidth(),0);
            gl_rect_2d(bounds,palette.surface);
            bounds.stretch(-4);
            thumbnail(*item,bounds,palette.text);
        }
        LLPanel::draw();
    }
private:
    LLUUID mItem;
};

static_assert(!std::is_same_v<VaultPreview::Params,LLPanel::Params>);
LLDefaultChildRegistry::Register<VaultPreview> previewFactory("aurexa_vault_preview");

class VaultProgress final : public LLPanel
{
public:
    struct Params : public LLInitParam::Block<Params,LLPanel::Params> {};
    explicit VaultProgress(const Params& params) : LLPanel(params) {}
    void update(S32 progress) { mPercent=llclamp(progress,0,100); }
    void draw() override
    {
        const auto& palette=AurexaThemePalette::current();
        const auto arc=[](S32 last,const LLColor4& color)
        {
            for (S32 i=0;i<last;++i)
            {
                const F32 a=F32(i)*F_TWO_PI/36.f, b=F32(i+1)*F_TWO_PI/36.f;
                gl_line_2d(18+ll_round(13.f*std::sin(a)),19+ll_round(13.f*std::cos(a)),
                    18+ll_round(13.f*std::sin(b)),19+ll_round(13.f*std::cos(b)),color);
            }
        };
        arc(36,palette.frame);
        arc(ll_round(.36f*mPercent),palette.accent);
        const auto* font=LLFontGL::getFontSansSerifSmall();
        text(font,"Backlog  ·  "+std::to_string(mPercent)+"%",39,15,getRect().getWidth()-39,palette.muted);
        LLPanel::draw();
    }
private:
    S32 mPercent=0;
};
LLDefaultChildRegistry::Register<VaultProgress> progressFactory("aurexa_vault_progress");
}

class LLFloaterAurexaRPInventory::Session final : public LLInventoryObserver
{
public:
    explicit Session(LLFloaterAurexaRPInventory& floater) : mFloater(floater) {}
    ~Session() override { if (mObserved) gInventory.removeObserver(this); }

    void open()
    {
        if (mOwner != gAgent.getID()) reset();
        if (!mObserved)
        {
            gInventory.addObserver(this);
            mObserved = true;
        }
        mStarted = true;
        if (!mIdle)
        {
            mIdle=true;
            const auto handle=mFloater.getHandle();
            doOnIdleRepeating([handle]
            {
                auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
                if (!floater || !floater->mSession) return true;
                if (!LLFloaterAurexaRPInventory::available()) return false;
                auto& session=*floater->mSession;
                if (floater->getVisible() || session.mTidy.autopilot || !session.mSeeded || session.mSaveAt>0.
                    || !session.mTagWork.empty() || session.mTagUndo || !floater->mBatch.moves.empty()
                    || floater->mCreatingFolder)
                {
                    session.tick();
                    floater->tickBatch();
                }
                return false;
            });
        }
    }

    void changed(U32 mask) override
    {
        if (!(mask & (LABEL | INTERNAL | ADD | REMOVE | STRUCTURE | REBUILD)) || !mStarted
            || mOwner != gAgent.getID()) return;
        const auto inbox=mCollection==RPInventory::Collection::Inbox && (mask & (ADD | STRUCTURE))?
            gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX):LLUUID::null;
        bool refreshInbox=false;
        for (const auto& id : gInventory.getChangedIDs())
        {
            if (mDirty.size() >= deltaLimit)
            {
                mRebuild = true;
                break;
            }
            mDirty.insert(id);
            if (mReconciled && (mask & (ADD | CREATE | UPDATE_CREATE)) && !mSeenItems.count(id)
                && mPossibleArrival.size()<deltaLimit)
                mPossibleArrival[id]=bool(mask & (CREATE | UPDATE_CREATE));
            const auto known = mKnownFolders.find(id);
            const auto* folder = gInventory.getCategory(id);
            if (inbox.notNull() && folder && (id==inbox || gInventory.isObjectDescendentOf(id,inbox)))
                refreshInbox=true;
            if (folder && (mask & LABEL)) mNavigationDirty=true;
            if (known != mKnownFolders.end() && (!folder || known->second != folder->getParentUUID()))
                mRebuild = true;
            if (!folder || id == gInventory.getRootFolderID()) continue;
            if (known == mKnownFolders.end() && mFolders.empty() && (mask & (ADD | STRUCTURE)))
                mRebuild = true;
        }
        if (refreshInbox) mInboxFetch.open(inbox,LLFrameTimer::getTotalSeconds());
        if (mRebuild) mRebuildAt = LLFrameTimer::getTotalSeconds()+.6;
    }

    void queryChanged()
    {
        ++mQueryGeneration;
        mPublish = true;
        mQueryAt = LLFrameTimer::getTotalSeconds()+.12;
    }
    void searchChanged()
    {
        mFacetPage=0;
        queryChanged();
    }

    void destination(RPInventory::Collection collection)
    {
        if (mCollection==RPInventory::Collection::Inbox && collection!=mCollection) acknowledgeInbox();
        mSmart=RPInventory::SmartView::None;
        mFacet.clear();
        mProductOnly.clear();
        mCollection=collection;
        if (collection==RPInventory::Collection::Inbox)
        {
            mRefreshInbox=true;
            mFloater.getChild<LLComboBox>("type_filter")->setCurrentByIndex(0);
            mFloater.getChild<LLComboBox>("perm_filter")->setCurrentByIndex(0);
            mFloater.getChild<LLButton>("date_filter")->setToggleState(false);
        }
        if (collection==RPInventory::Collection::All) mVisited=true;
        if (collection==RPInventory::Collection::All && mNav.current().isNull()) mNav.open(mRoot);
        changedView();
    }

    void openFolder(const LLUUID& id)
    {
        if (folderPath(id).empty()) return;
        mNav.open(id);
        destination(RPInventory::Collection::All);
    }

    void back(bool forward)
    {
        if ((forward?mNav.forward():mNav.back())) destination(RPInventory::Collection::All);
    }
    void up()
    {
        if (!mProductOnly.empty()) { mProductOnly.clear(); changedView(); return; }
        if (!mFacet.empty()) { mFacet.clear(); changedView(); return; }
        const auto* folder=gInventory.getCategory(mNav.current());
        if (folder && folder->getUUID()!=mRoot) openFolder(folder->getParentUUID());
    }
    void openCrumb(size_t index)
    {
        if (index<mCrumbs.size()) openFolder(mCrumbs[index]);
    }
    void toggleFolder(const LLUUID& id)
    {
        if (id==mRoot) return;
        if (!mNav.expanded.erase(id)) mNav.expanded.insert(id);
        saveState();
        queryChanged();
    }
    void setMode(RPInventory::Mode mode)
    {
        if (mode==RPInventory::Mode::Flow && mMode!=mode)
        {
            mFlowAll=true;
            mFlowOverrides.clear();
        }
        mMode=mode;
        if (mCollection!=RPInventory::Collection::All) destination(RPInventory::Collection::All);
        else
        {
            mFloater.getChild<VaultCards>("cards")->resetScroll();
            updateNavigation();
            saveState();
            queryChanged();
        }
    }
    void toggleFlow(const LLUUID& id)
    {
        if (!mFlowOverrides.erase(id)) mFlowOverrides.insert(id);
        queryChanged();
    }
    void expandFlow()
    {
        mFlowAll=!mFlowAll;
        mFlowOverrides.clear();
        updateNavigation();
        queryChanged();
    }
    void toggleFavorite()
    {
        const auto selected=mFloater.selection();
        if (selected.empty()) return;
        const bool remove=std::all_of(selected.begin(),selected.end(),[this](const auto& id){return mFavorites.count(id);});
        for (const auto& id : selected)
        {
            if (remove) mFavorites.erase(id);
            else if (mFavorites.size()<4096) mFavorites.insert(id);
        }
        saveState();
        queryChanged();
        mFloater.refreshDetails(mFloater.mSelected);
    }
    bool favorite(const LLUUID& id) const { return mFavorites.count(id); }
    S32 railWidth() const { return mTidy.rail; }
    LLUUID currentFolder() const { return mSmart==RPInventory::SmartView::None && mCollection==RPInventory::Collection::All?mNav.current():LLUUID::null; }
    void setRail(S32 width) { mTidy.rail=llclamp(width,168,226); mFloater.resizeRail(mTidy.rail); saveSoon(); }
    void setCollapse(bool enabled) { mTidy.collapse=enabled; saveSoon(); queryChanged(); }
    void smart(RPInventory::SmartView view)
    {
        mSmart=view;
        mFacet.clear();
        mProductOnly.clear();
        mFacetPage=0;
        mCollection=RPInventory::Collection::All;
        changedView();
    }
    void showProduct(std::string key)
    {
        smart(RPInventory::SmartView::Product);
        mProductOnly=std::move(key);
        updateNavigation();
        queryChanged();
    }
    void selectFacet(const std::string& facet)
    {
        if (facet.empty()) return;
        mFacet=facet;
        mFloater.getChild<LLLineEditor>("search")->setText(std::string());
        mFloater.clearSelection();
        queryChanged();
    }
    void pageFacets(bool forward)
    {
        if (forward) ++mFacetPage;
        else if (mFacetPage) --mFacetPage;
        const auto results=mFloater.getChild<VaultCards>("cards")->results();
        if (results) showFacets(*results);
    }

    void openTidy(const LLUUID& folder={},bool tagsFirst=false);
    void closeTidy();
    void beginReview(bool quick);
    void cleanup();
    void present();
    void approve(bool skip);
    void chooseTarget(bool rule);
    bool pickTarget(const LLUUID& folder);
    void toggleDetails() { mDetails=!mDetails; present(); }
    void refreshReview()
    {
        if (mStage!=Stage::Review || mFolderWork || !mFloater.mBatch.moves.empty() || !mTagWork.empty()) return;
        if (const auto* current=group()) mRefocusGroup=current->key;
        mScan.reset();
        mNeedScan=true;
        mGroupCursor=0;
        mTidyNotice.clear();
        mRefreshReview=false;
        queryChanged();
        present();
    }
    void useSaved();
    void requestAutorun();
    void stopAutorun() { finishAutorun(true); }
    bool autorunActive() const { return mAutorun.has_value(); }
    void history(bool rules);
    void undo(S32 index=-1);
    void setAutopilot(bool enabled)
    {
        if (!mJournalReady) return;
        mTidy.autopilot=enabled;
        if (!enabled) mAutoItems.clear();
        saveSoon();
    }
    void editRule(bool add,bool pause);
    void transferRules(bool paste);
    void editPatterns();
    void recordMoves(bool complete);
    void showFiledFolder()
    {
        if (mLastFiled.notNull()) openFolder(mLastFiled);
    }
    void flushOnClose();
    void checkpoint()
    {
        const auto now=LLFrameTimer::getTotalSeconds();
        if (now>=mCheckpointAt)
        {
            mCheckpointAt=now+5.;
            saveSoon();
        }
    }
    std::string tags(const LLUUID& id) const
    {
        const auto found=mTags.find(id);
        return found==mTags.end()?std::string():found->second;
    }
    void setTags(const std::vector<LLUUID>& ids,std::string value)
    {
        LLStringUtil::trim(value);
        for (const auto& id : ids)
        {
            if (!gInventory.getItem(id)) continue;
            putTag(id,value);
        }
        saveState();
        saveSoon();
        queryChanged();
        mFloater.refreshDetails(mFloater.mSelected);
    }
    void acknowledgeInbox()
    {
        if (mCollection!=RPInventory::Collection::Inbox || mUnread.empty()) return;
        mUnread.clear();
        saveState();
        queryChanged();
    }

    void saveState()
    {
        if (mOwner.isNull() || mOwner!=gAgent.getID() || mRoot.isNull()) return;
        LLSD state;
        state["root"]=mRoot;
        state["folder"]=mVisited?mNav.current():LLUUID::null;
        state["mode"]=static_cast<S32>(mMode);
        state["drawer"]=mFloater.mDrawerVisible;
        state["tags"]=mSavedTags;
        const auto saveIDs=[&](const char* key,const auto& ids,size_t limit)
        {
            auto& list=state[key];
            list=LLSD::emptyArray();
            for (const auto& id : ids)
            {
                if (size_t(list.size())>=limit) break;
                list.append(id);
            }
        };
        saveIDs("expanded",mNav.expanded,4096);
        saveIDs("favorites",mFavorites,4096);
        saveIDs("unread",mUnread,4096);
        saveIDs("pending",mPending,4096);
        gSavedPerAccountSettings.setLLSD(vaultState,state);
    }

    void tick()
    {
        if (mOwner != gAgent.getID()) reset();
        const F64 now = LLFrameTimer::getTotalSeconds();
        if (mOwner.isNull() || !gInventory.isInventoryUsable())
        {
            tickFolder(now);
            showTidyProgress(now);
            return;
        }
        const auto root = gInventory.getRootFolderID();
        if (root.isNull()) return;
        if (mRoot.notNull() && mRoot != root) reset();
        auto& fetch = LLInventoryModelBackgroundFetch::instance();
        if (!mSeeded)
        {
            if (!fetch.inventoryFetchStarted()) fetch.start(root,true);
            restoreState(root);
            seed(root);
        }
        flushTidy(now);
        if (mCollection==RPInventory::Collection::Inbox)
        {
            const auto inbox=gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX);
            if (inbox.notNull() && mRefreshInbox)
            {
                mInboxFetch.open(inbox,now,true);
                mRefreshInbox=false;
            }
            else if (mRefreshInbox && now>=mNextInboxRootRequest)
            {
                if (mNextInboxRootRequest==0. || !gInventory.isCategoryComplete(root))
                {
                    fetch.scheduleFolderFetch(root,true);
                    mNextInboxRootRequest=now+8.;
                }
                else
                {
                    mRefreshInbox=false;
                    mPublish=true;
                }
            }
            const bool pending=mInboxFetch.pending();
            mInboxFetch.tick(now);
            if (pending && !mInboxFetch.pending()) mPublish=true;
        }
        tickFolder(now);
        showTidyProgress(now);
        tickTags();
        tickAutomatic(now);
        if (!mFloater.getVisible() && !mTidy.autopilot) return;
        if (now >= mNextCreator)
        {
            mNextCreator = now + .5;
            const auto steps=std::min<size_t>(12,mCreatorQueue.size());
            for (size_t i=0;i<steps;++i)
            {
                const auto id=mCreatorQueue.front();
                mCreatorQueue.pop_front();
                if (creatorName(id,true).empty())
                    if (const auto found=creatorNames.find(id);found!=creatorNames.end() && now-found->second.first<20.)
                        mCreatorQueue.push_back(id);
            }
            if (mCreatorRevision!=creatorRevision)
            {
                mCreatorRevision=creatorRevision;
                const auto search=mFloater.getChild<LLLineEditor>("search")->getText();
                if (mSmart==RPInventory::SmartView::Creator || search.find("creator:")!=std::string::npos
                    || mFloater.getChild<LLComboBox>("sort")->getValue().asInteger()==2)
                    mPublish=true;
            }
            if (const auto* item = mFloater.mSelection.size()==1?gInventory.getItem(mFloater.mSelected):nullptr)
                if (const auto name=creatorName(*item);!name.empty()) mFloater.getChild<LLTextBox>("item_creator")->setText(name);
        }
        if (mBusy) return;
        if (mRebuild && !mAutorun && mFolders.empty() && now >= mRebuildAt)
        {
            if (mReconciled && mNav.current().notNull() && folderPath(mNav.current()).empty())
            {
                mNav.reset(root);
                changedView();
            }
            seed(root);
        }
        if (!mReconciled && fetch.inventoryFetchCompleted() && fetch.isBulkFetchProcessingComplete() && mFolders.empty())
        {
            mReconciled = true;
            if (mNav.current().notNull() && folderPath(mNav.current()).empty())
            {
                mNav.reset(root);
                updateNavigation();
            }
            seed(root);
        }

        std::vector<RPInventory::Entry> entries;
        std::vector<RPInventory::Folder> folders;
        std::vector<LLUUID> removed;
        capture(root,entries,folders,removed);
        const bool updated = !entries.empty() || !folders.empty() || !removed.empty();
        mPublish = mPublish || updated || readyToScan();
        const bool publish = mPublish && now >= mQueryAt && now >= mNextPublish
            && !mAutorun && mFloater.mBatch.moves.empty() && mTagWork.empty()
            && (mFloater.getVisible() || mNeedScan);
        if (!updated && !publish) return;
        auto main = LL::WorkQueue::getInstance("mainloop");
        auto worker = LL::WorkQueue::getInstance("General");
        if (!main || !worker) { mRebuild = true; return; }
        const auto query = publish ? currentQuery() : RPInventory::Query{};
        const auto handle = mFloater.getHandle();
        const auto index = mIndex;
        const auto generation = mQueryGeneration;
        const auto owner = mOwner;
        mBusy = true;
        if (!main->postTo(worker,[index, entries=std::move(entries), folders=std::move(folders), removed=std::move(removed), query, publish]() mutable
        {
            index->update(std::move(entries),std::move(folders),removed);
            return publish ? std::make_shared<RPInventory::Matches>(index->search(query)) : nullptr;
        },[handle,index,generation,owner](const std::shared_ptr<RPInventory::Matches>& result)
        {
            auto* floater = dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (!floater || !floater->mSession || gAgent.getID() != owner) return;
            auto& session = *floater->mSession;
            if (session.mIndex != index) return;
            session.mBusy = false;
            if (result && generation == session.mQueryGeneration) session.show(result);
        }))
        {
            mBusy = false;
            mRebuild = true;
            return;
        }
        if (publish)
        {
            mPublish = false;
            mNextPublish = now + (mFolders.empty() ? .13 : .32);
        }
    }

private:
    struct Folder
    {
        LLUUID id;
        size_t folderOffset = 0, itemOffset = 0;
        bool inbox = false;
    };
    void reset()
    {
        mOwner = gAgent.getID();
        mRoot.setNull();
        mIndex = std::make_shared<RPInventory::Index>();
        mFolders.clear(); mDirty.clear(); mKnownFolders.clear();
        mNav.reset(LLUUID::null); mNav.expanded.clear();
        mPossibleArrival.clear(); mUnread.clear(); mPending.clear(); mFavorites.clear(); mFlowOverrides.clear();
        mInboxFetch={};
        mRefreshInbox=false;
        mNextInboxRootRequest=0.;
        mTags.clear();
        mSavedTags=LLSD::emptyMap();
        mSeenItems.clear(); mSeenCreators.clear(); mCreatorQueue.clear(); mAutoItems.clear();
        mTidy={}; mScan.reset(); mTagWork.clear(); mTagBatch={};
        mNeedScan=mAutoReview=mSaveRunning=mTagUndo=false; mSaveAt=0.;
        mJournalReady=true;
        mJournalPath.clear();
        ++mSaveGeneration;
        mStage=Stage::Closed; mSmart=RPInventory::SmartView::None; mFacet.clear(); mProductOnly.clear();
        mRulePick.clear(); mRuleLabel.clear(); mPickGroup=false;
        mVisited=false;
        mReveal.setNull();
        mFloater.mLastBatch={};
        mFloater.mReview={};
        mFloater.mBatch={};
        mFloater.mOperationStatus.clear();
        mFloater.mCreatingFolder=false;
        ++mFloater.mFolderRequest;
        mFolderWork.reset();
        mAutorun.reset();
        mUnconfirmedCreates.clear();
        mTidyNotice.clear();
        mLastFiled.setNull();
        mFloater.getChild<LLPanel>("review")->setVisible(false);
        mFloater.getChild<LLPanel>("tidy_panel")->setVisible(false);
        mFloater.setDrawer(true);
        mCollection=RPInventory::Collection::Recent;
        mFlowAll=false;
        mBusy = mSeeded = mReconciled = mRebuild = false;
        mPublish = true;
        mNextPublish = mQueryAt = mNextCreator = 0.;
        mFloater.getChild<VaultCards>("cards")->setResults({});
        mFloater.getChild<VaultCards>("folder_tree")->setResults({});
        mFloater.getChild<LLTextBox>("status")->setText(std::string("Loading inventory…"));
        mFloater.getChild<LLButton>("inbox")->setLabel(std::string("Inbox"));
        mFloater.clearSelection();
        mFloater.refreshDetails(LLUUID::null);
    }
    void seed(const LLUUID& root)
    {
        mRoot = root;
        mIndex = std::make_shared<RPInventory::Index>();
        mKnownFolders.clear(); mFolders.clear(); mDirty.clear();
        const auto* category = gInventory.getCategory(root);
        mKnownFolders.emplace(root,category ? category->getParentUUID() : LLUUID::null);
        mFolders.push_back({root});
        mSeeded = mPublish = true;
        mRebuild = false;
        updateNavigation();
    }
    void restoreState(const LLUUID& root)
    {
        const auto state=gSavedPerAccountSettings.getLLSD(vaultState);
        auto folder=root;
        mMode=RPInventory::Mode::Explorer;
        if (state["root"].asUUID()==root)
        {
            const auto saved=state["folder"].asUUID();
            if (saved.notNull()) { folder=saved; mCollection=RPInventory::Collection::All; mVisited=true; }
            mMode=static_cast<RPInventory::Mode>(llclamp(state["mode"].asInteger(),0,2));
            const auto load=[&](const char* key,auto& target,size_t limit)
            {
                for (const auto& value : llsd::inArray(state[key]))
                {
                    if (target.size()>=limit) break;
                    if (const auto id=value.asUUID();id.notNull()) target.insert(id);
                }
            };
            load("expanded",mNav.expanded,4096);
            load("favorites",mFavorites,4096);
            load("unread",mUnread,4096);
            if (state.has("pending")) load("pending",mPending,4096);
            else mPending=mUnread;
            for (const auto& [key,value] : llsd::inMap(state["tags"]))
            {
                if (mTags.size()>=maxTags) break;
                const LLUUID id(key);
                if (id.notNull()) putTag(id,utf8str_truncate(value.asString(),128));
            }
            if (state.has("drawer")) mFloater.setDrawer(state["drawer"].asBoolean());
        }
        loadTidy(root);
        mNav.reset(folder);
    }
    void changedView()
    {
        if (mStage!=Stage::Closed && !mPickGroup && mRulePick.empty()) closeTidy();
        mFloater.mReview={};
        mFloater.getChild<LLPanel>("review")->setVisible(false);
        if (mFloater.mBatch.moves.empty() && !mFloater.mCreatingFolder) mFloater.mOperationStatus.clear();
        mFloater.getChild<LLLineEditor>("search")->setText(std::string());
        mFloater.getChild<VaultCards>("cards")->resetScroll();
        mFloater.clearSelection();
        updateNavigation();
        saveState();
        queryChanged();
    }
    void updateNavigation()
    {
        const auto path=folderPath(mNav.current());
        if (currentFolder().notNull())
            for (const auto& id : path) if (mNav.expanded.size()<4096) mNav.expanded.insert(id);
        mCrumbs=path;
        if (mCrumbs.size()>3) mCrumbs={path.front(),path[path.size()-2],path.back()};
        for (size_t i=0;i<3;++i)
        {
            auto* button=mFloater.getChild<LLButton>("crumb"+std::to_string(i));
            const auto* folder=i<mCrumbs.size()?gInventory.getCategory(mCrumbs[i]):nullptr;
            button->setVisible(folder!=nullptr && currentFolder().notNull());
            if (folder) button->setLabel(folder->getName());
        }
        mFloater.getChild<LLButton>("back")->setEnabled(mNav.canBack());
        mFloater.getChild<LLButton>("forward")->setEnabled(mNav.canForward());
        mFloater.getChild<LLButton>("up")->setEnabled(!mProductOnly.empty() || !mFacet.empty() || (path.size()>1 && currentFolder().notNull()));
        mFloater.getChild<VaultCards>("folder_tree")->select(mCollection==RPInventory::Collection::All?mNav.current():LLUUID::null);
        mFloater.getChild<LLButton>("flow_all")->setVisible(mMode==RPInventory::Mode::Flow && mCollection==RPInventory::Collection::All);
        mFloater.getChild<LLButton>("flow_all")->setLabel(mFlowAll?"Collapse all":"Expand all");
        mFloater.getChild<LLComboBox>("browse_mode")->setCurrentByIndex(static_cast<S32>(mMode));
    }
    void addItem(const LLViewerInventoryItem& item, bool inbox,
        std::vector<RPInventory::Entry>& entries)
    {
        if (!item.isFinished()) return;
        const auto& permissions=item.getPermissions();
        const auto mask=permissions.getMaskOwner();
        const auto* type = LLAssetType::lookup(item.getType());
        entries.push_back({item.getUUID(),item.getParentUUID(),item.getCreatorUUID(),item.getName(),type ? type : "",
            item.getCreationDate(),inbox,bool(mask & PERM_COPY),bool(mask & PERM_MODIFY),bool(mask & PERM_TRANSFER)});
        auto& entry=entries.back();
        entry.asset=item.getAssetUUID();
        entry.thumbnail=item.getThumbnailUUID();
        entry.link=item.getIsLinkType();
        entry.target=item.getLinkedUUID();
        entry.broken=entry.link && entry.target.notNull() && !gInventory.getObject(entry.target);
        entry.permissions=U64(mask)*1099511628211ULL ^ U64(permissions.getMaskGroup())*16777619ULL
            ^ U64(permissions.getMaskEveryone())*31ULL ^ U64(permissions.getMaskNextOwner());
        if (entry.creator.notNull() && mSeenCreators.size()<20000 && mSeenCreators.insert(entry.creator).second)
            mCreatorQueue.push_back(entry.creator);
        const bool newItem=mSeenItems.insert(item.getUUID()).second;
        const auto arrival=mPossibleArrival.find(item.getUUID());
        if (arrival!=mPossibleArrival.end())
        {
            if (newItem && (inbox || arrival->second))
            {
                if (mPending.size()<4096 && mPending.insert(item.getUUID()).second)
                {
                    mUnread.insert(item.getUUID());
                    mArrivalChanged=true;
                    if (mTidy.autopilot && mAutoItems.size()<deltaLimit)
                        mAutoItems.push_back({item.getUUID(),item.getParentUUID(),{},false,{},item.getName()});
                }
            }
            mPossibleArrival.erase(arrival);
        }
    }
    void capture(const LLUUID& root,std::vector<RPInventory::Entry>& entries,
        std::vector<RPInventory::Folder>& folders,std::vector<LLUUID>& removed)
    {
        using Clock = std::chrono::steady_clock;
        const auto deadline = Clock::now()+std::chrono::milliseconds(2);
        size_t steps = 0;
        while (!mDirty.empty() && steps < captureLimit/2 && Clock::now() < deadline)
        {
            ++steps;
            const auto id = *mDirty.begin();
            mDirty.erase(id);
            const auto* item = gInventory.getItem(id);
            if (!item)
            {
                if (const auto* folder=gInventory.getCategory(id); folder && mKnownFolders.count(id))
                    folders.push_back({id,folder->getParentUUID(),folder->getName(),gInventory.isCategoryComplete(id),
                        folder->getPreferredType()==LLFolderType::FT_NONE});
                else
                {
                    removed.push_back(id);
                    mPossibleArrival.erase(id);
                    if (mPending.erase(id)) { mUnread.erase(id); mArrivalChanged=true; }
                }
                continue;
            }
            auto parent = item->getParentUUID();
            bool inbox = false, valid = true;
            for (S32 depth=0; parent != root && depth<128; ++depth)
            {
                const auto* category = gInventory.getCategory(parent);
                if (!category || excludedFolder(category->getPreferredType())) { valid=false; break; }
                inbox = inbox || category->getPreferredType() == LLFolderType::FT_INBOX;
                parent = category->getParentUUID();
            }
            if (valid && parent == root && item->isFinished()) addItem(*item,inbox,entries);
            else removed.push_back(id);
        }
        while (!mFolders.empty() && steps < captureLimit && Clock::now() < deadline)
        {
            ++steps;
            auto& cursor = mFolders.front();
            if (cursor.itemOffset==0 && cursor.folderOffset==0)
                if (const auto* folder=gInventory.getCategory(cursor.id))
                    folders.push_back({cursor.id,folder->getParentUUID(),folder->getName(),gInventory.isCategoryComplete(cursor.id),
                        folder->getPreferredType()==LLFolderType::FT_NONE});
            LLInventoryModel::cat_array_t* categories = nullptr;
            LLInventoryModel::item_array_t* items = nullptr;
            gInventory.getDirectDescendentsOf(cursor.id,categories,items);
            if (items && cursor.itemOffset < items->size())
            {
                const auto& item = (*items)[cursor.itemOffset++];
                if (item.notNull()) addItem(*item,cursor.inbox,entries);
                continue;
            }
            if (categories && cursor.folderOffset < categories->size())
            {
                const auto& folder = (*categories)[cursor.folderOffset++];
                if (folder.notNull() && !excludedFolder(folder->getPreferredType())
                    && mKnownFolders.emplace(folder->getUUID(),folder->getParentUUID()).second)
                    mFolders.push_back({folder->getUUID(),0,0,
                        cursor.inbox || folder->getPreferredType() == LLFolderType::FT_INBOX});
                continue;
            }
            mFolders.pop_front();
        }
        if (mArrivalChanged)
        {
            mArrivalChanged=false;
            saveState();
        }
    }
    bool readyToScan() const
    {
        return mNeedScan && mJournalReady && (mCleanup || mReconciled) && mFolders.empty() && mDirty.empty()
            && (!mTidyInbox || (!mRefreshInbox && !mInboxFetch.pending()));
    }
    RPInventory::Query currentQuery()
    {
        RPInventory::Query query;
        query.text = mFloater.getChild<LLLineEditor>("search")->getText();
        const auto type=mFloater.getChild<LLComboBox>("type_filter")->getValue().asString();
        const auto permission=mFloater.getChild<LLComboBox>("perm_filter")->getValue().asString();
        if (!type.empty()) query.text+=" type:"+type;
        if (!permission.empty()) query.text+=" perm:"+permission;
        if (mFloater.getChild<LLButton>("date_filter")->getToggleState()) query.text+=" date:week";
        query.root=mRoot;
        query.folder=mNav.current();
        query.collection=mCollection;
        query.mode=mMode;
        query.sort=static_cast<RPInventory::Sort>(llclamp(mFloater.getChild<LLComboBox>("sort")->getValue().asInteger(),0,3));
        if (mCollection==RPInventory::Collection::Recent && query.sort==RPInventory::Sort::Name) query.sort=RPInventory::Sort::Date;
        query.descending=mFloater.getChild<LLButton>("sort_direction")->getToggleState();
        query.expanded=mNav.expanded;
        query.flowAll=mFlowAll;
        query.flowOverrides=mFlowOverrides;
        query.favorites=mFavorites;
        query.unread=mUnread;
        query.pending=mPending;
        if (query.text.find("tag:")!=std::string::npos) query.tags=mTags;
        for (const auto& [id,creator] : creatorNames)
            if (!creator.name.empty())
            {
                query.creators.emplace(id,creator.name);
            }
        query.recentSince = std::time(nullptr) - 7*24*60*60;
        query.smart=mSmart;
        query.facet=mFacet;
        query.productOnly=mProductOnly;
        query.patterns=mTidy.patterns;
        query.collapse=mTidy.collapse && mProductOnly.empty();
        const bool scan=readyToScan();
        query.tidy=scan && !mCleanup;
        query.cleanup=scan && mCleanup;
        query.tidyFolder=mTidyFolder;
        query.complete=mReconciled && mFolders.empty();
        query.tidyInbox=mTidyInbox && !mCleanup;
        return query;
    }
    void show(const std::shared_ptr<RPInventory::Matches>& result)
    {
        auto* cards = mFloater.getChild<VaultCards>("cards");
        cards->setResults(result);
        auto* facets=mFloater.getChild<LLScrollListCtrl>("smart_facets");
        const bool hasFacets=mSmart!=RPInventory::SmartView::None && mSmart!=RPInventory::SmartView::Product && mFacet.empty();
        facets->setVisible(hasFacets);
        mFloater.getChild<LLPanel>("facet_pages")->setVisible(hasFacets);
        cards->setVisible(!hasFacets);
        if (hasFacets) showFacets(*result);
        if (result->scannedReady && mNeedScan)
        {
            mScan=result;
            mNeedScan=false;
            if (!mRefocusGroup.empty())
            {
                const auto found=std::find_if(result->tidyGroups.begin(),result->tidyGroups.end(),
                    [this](const auto& row){return row.key==mRefocusGroup;});
                if (found!=result->tidyGroups.end()) mGroupCursor=found-result->tidyGroups.begin();
                mRefocusGroup.clear();
            }
            if (mStage==Stage::Review) advance();
            else present();
        }
        auto* tree=mFloater.getChild<VaultCards>("folder_tree");
        tree->setResults(result);
        if (mCollection==RPInventory::Collection::All && mReveal!=mNav.current())
        {
            tree->revealFolder(mNav.current());
            mReveal=mNav.current();
        }
        if (mCollection==RPInventory::Collection::All && (mCrumbs.empty() || mNavigationDirty))
        {
            mNavigationDirty=false;
            updateNavigation();
        }
        std::erase_if(mFloater.mSelection,[](const auto& id){return !gInventory.getItem(id);});
        cards->setSelection(mFloater.mSelection);
        const bool loading = !mReconciled || !mFolders.empty()
            || (mCollection==RPInventory::Collection::Inbox && (mInboxFetch.pending() || mRefreshInbox));
        mFloater.setIndexStatus(result->items.size(),result->indexed,loading);
        mFloater.getChild<LLButton>("inbox")->setLabel(result->inbox && mCollection!=RPInventory::Collection::Inbox
            ?"Inbox · new":std::string("Inbox"));
        if (mFloater.mSelected.notNull())
            mFloater.refreshDetails(mFloater.mSelection.count(mFloater.mSelected)?mFloater.mSelected:
                (mFloater.mSelection.empty()?LLUUID::null:*mFloater.mSelection.begin()));
        else mFloater.refreshDetails(LLUUID::null);
    }
    void showFacets(const RPInventory::Matches& result)
    {
        constexpr size_t pageSize=120;
        const auto total=result.facets.size();
        mFacetPage=std::min(mFacetPage,total?(total-1)/pageSize:0);
        auto* rows=mFloater.getChild<LLScrollListCtrl>("smart_facets");
        rows->deleteAllItems();
        const auto start=mFacetPage*pageSize;
        const auto end=std::min(total,start+pageSize);
        for (auto i=start;i<end;++i)
        {
            const auto& facet=result.facets[i];
            LLSD row;
            row["value"]=facet.key;
            row["columns"].append(LLSD().with("column","label").with("value",facet.label));
            row["columns"].append(LLSD().with("column","owner").with("value",facet.subtitle));
            row["columns"].append(LLSD().with("column","count").with("value",std::to_string(facet.count)));
            rows->addElement(row);
        }
        mFloater.getChild<LLButton>("facet_previous")->setEnabled(mFacetPage>0);
        mFloater.getChild<LLButton>("facet_next")->setEnabled(end<total);
        mFloater.getChild<LLTextBox>("facet_count")->setText(total?
            llformat("%u–%u of %u groups",U32(start+1),U32(end),U32(total)):"No matching groups");
    }
    enum class Stage { Closed, Summary, Review, Rules, History };
    void putTag(const LLUUID& id,const std::string& value)
    {
        if (value.empty()) { mTags.erase(id); mSavedTags.erase(id.asString()); }
        else if (mTags.size()<maxTags || mTags.count(id))
        {
            mTags[id]=value;
            mSavedTags[id.asString()]=value;
        }
    }
    void saveSoon() { mSaveAt=LLFrameTimer::getTotalSeconds()+.65; }
    void flushTidy(F64 now);
    void loadTidy(const LLUUID& root);
    void editPattern(bool fits);
    void notifyUndo(const LLUUID& id,const std::string& message);
    void tickTags();
    void tickAutomatic(F64 now);
    void advance();
    void startApproved(RPInventory::MovePlan plan,const LLUUID& target,
        const std::string& label,const std::string& rule,const std::string& review);
    struct FolderWork
    {
        enum class Phase { Find, Creating, Recover };
        RPInventory::MovePlan plan;
        std::vector<std::string> path;
        LLUUID parent, created;
        std::string label, rule, review;
        size_t part=0;
        F64 deadline=0.;
        Phase phase=Phase::Find;
        bool fetched=false;
    };
    void tickFolder(F64 now);
    void finishFolder(const std::string& reason);
    void showTidyProgress(F64 now);
    void finishAutorun(bool stopped);
    void collectAutorunMoves();
    RPInventory::ProductName classify(const LLViewerInventoryItem& item) const;
    const RPInventory::SmartGroup* group() const;
    std::string reviewKey(const RPInventory::SmartGroup& group) const;
    std::string reviewStamp(const RPInventory::SmartGroup& group) const;
    LLFloaterAurexaRPInventory& mFloater;
    std::shared_ptr<RPInventory::Index> mIndex = std::make_shared<RPInventory::Index>();
    std::deque<Folder> mFolders;
    RPInventory::Navigation mNav;
    std::vector<LLUUID> mCrumbs;
    RPInventory::Collection mCollection=RPInventory::Collection::Recent;
    RPInventory::Mode mMode=RPInventory::Mode::Explorer;
    std::unordered_set<LLUUID> mDirty,mUnread,mPending,mFavorites,mFlowOverrides,mSeenItems,mSeenCreators;
    AurexaInventory::SubtreeFetch mInboxFetch;
    bool mRefreshInbox=false;
    F64 mNextInboxRootRequest=0.;
    std::unordered_map<LLUUID,bool> mPossibleArrival;
    std::unordered_map<LLUUID,LLUUID> mKnownFolders;
    std::unordered_map<LLUUID,std::string> mTags;
    LLSD mSavedTags=LLSD::emptyMap();
    std::deque<LLUUID> mCreatorQueue;
    std::deque<RPInventory::Move> mAutoItems;
    RPInventory::TidyState mTidy;
    std::shared_ptr<const RPInventory::Matches> mScan;
    RPInventory::SmartView mSmart=RPInventory::SmartView::None;
    Stage mStage=Stage::Closed;
    std::string mFacet,mProductOnly,mRulePick,mRuleLabel;
    std::string mJournalPath;
    std::optional<FolderWork> mFolderWork;
    struct Autorun
    {
        std::vector<size_t> groups;
        size_t next=0, skipped=0, failed=0, already=0;
        RPInventory::TidyHistory undo;
    };
    std::optional<Autorun> mAutorun;
    std::unordered_map<std::string,F64> mUnconfirmedCreates;
    std::string mTidyNotice,mRefocusGroup;
    bool mRefreshReview=false;
    LLUUID mLastFiled;
    F64 mFolderPoll=0.,mTidyProgressAt=0.;
    std::unordered_map<std::string,LLUUID> mSavedReviewTargets;
    LLUUID mTidyFolder,mTidyTarget;
    std::vector<RPInventory::Move> mTagWork;
    RPInventory::TidyHistory mTagBatch;
    std::string mTagText,mTagReview;
    size_t mTagNext=0,mGroupCursor=0,mFacetPage=0;
    S32 mTidyMode=0;
    F64 mSaveAt=0.,mAutoAt=0.,mQuickUntil=0.,mCheckpointAt=0.;
    bool mIdle=false,mNeedScan=false,mCleanup=false,mDetails=false,mPickGroup=false,mSaveRunning=false,mAutoReview=false,mTidyInbox=false;
    LLUUID mOwner,mRoot,mReveal;
    U64 mQueryGeneration = 0, mCreatorRevision=0, mSaveGeneration=0;
    bool mTagUndo=false,mJournalReady=true;
    F64 mNextPublish = 0., mQueryAt = 0., mRebuildAt = 0., mNextCreator = 0.;
    bool mStarted = false, mObserved = false, mBusy = false, mSeeded = false, mReconciled = false;
    bool mPublish = true, mRebuild = false, mFlowAll = false, mArrivalChanged = false, mVisited=false;
    bool mNavigationDirty=false;
};

void LLFloaterAurexaRPInventory::Session::openTidy(const LLUUID& folder,bool tagsFirst)
{
    closeTidy();
    mTidyFolder=folder;
    mTidyInbox=folder.isNull() && mCollection==RPInventory::Collection::Inbox;
    mTidyMode=tagsFirst?1:0;
    mFloater.getChild<LLComboBox>("tidy_mode")->setCurrentByIndex(mTidyMode);
    mStage=Stage::Summary;
    mNeedScan=true;
    mCleanup=false;
    mScan.reset();
    queryChanged();
    present();
}

void LLFloaterAurexaRPInventory::Session::closeTidy()
{
    mStage=Stage::Closed;
    if (mAutorun) finishAutorun(true);
    if (mFolderWork)
    {
        mFolderWork.reset();
        mFloater.mCreatingFolder=false;
        ++mFloater.mFolderRequest;
    }
    mNeedScan=mPickGroup=mAutoReview=false;
    mRulePick.clear();
    mRuleLabel.clear();
    mTidyTarget.setNull();
    mTidyNotice.clear();
    mRefocusGroup.clear();
    mRefreshReview=false;
    mScan.reset();
    mFloater.getChild<LLPanel>("tidy_panel")->setVisible(false);
}

void LLFloaterAurexaRPInventory::Session::cleanup()
{
    mCleanup=mNeedScan=true;
    mStage=Stage::Review;
    mTidyMode=3;
    mQuickUntil=0.;
    mGroupCursor=0;
    mScan.reset();
    queryChanged();
    present();
}

void LLFloaterAurexaRPInventory::Session::beginReview(bool quick)
{
    if (!mScan) return;
    mTidyMode=mFloater.getChild<LLComboBox>("tidy_mode")->getValue().asInteger();
    if (mTidyMode==0)
    {
        closeTidy();
        smart(RPInventory::SmartView::Product);
        return;
    }
    mStage=Stage::Review;
    mGroupCursor=0;
    mQuickUntil=quick?LLFrameTimer::getTotalSeconds()+600.:0.;
    mAutoReview=false;
    advance();
}

const RPInventory::SmartGroup* LLFloaterAurexaRPInventory::Session::group() const
{
    return mScan && mGroupCursor<mScan->tidyGroups.size()?&mScan->tidyGroups[mGroupCursor]:nullptr;
}

std::string LLFloaterAurexaRPInventory::Session::reviewKey(const RPInventory::SmartGroup& row) const
{
    return std::to_string(mTidyMode)+"/"+mTidyFolder.asString()+"/"+row.key;
}

std::string LLFloaterAurexaRPInventory::Session::reviewStamp(const RPInventory::SmartGroup& row) const
{
    return std::to_string(row.signature);
}

void LLFloaterAurexaRPInventory::Session::advance()
{
    mTidyTarget.setNull();
    mPickGroup=mDetails=mRefreshReview=false;
    for (auto* row=group();row;row=group())
    {
        const auto found=mTidy.reviewed.find(reviewKey(*row));
        const auto stamp=reviewStamp(*row);
        if (found==mTidy.reviewed.end() || (found->second!=stamp && found->second!="skip/"+stamp)) break;
        ++mGroupCursor;
    }
    present();
}

void LLFloaterAurexaRPInventory::Session::present()
{
    auto* panel=mFloater.getChild<LLPanel>("tidy_panel");
    panel->setVisible(mStage!=Stage::Closed);
    if (mStage==Stage::Closed) return;
    mFloater.getChild<LLPanel>("overflow_panel")->setVisible(false);
    mFloater.getChild<LLPanel>("view_panel")->setVisible(false);
    auto* rows=mFloater.getChild<LLScrollListCtrl>("tidy_rows");
    const auto previous=rows->getValue();
    rows->deleteAllItems();
    auto add=[rows](const LLSD& key,const std::string& name,const std::string& detail)
    {
        LLSD row;
        row["value"]=key;
        row["columns"].append(LLSD().with("column","name").with("value",name));
        row["columns"].append(LLSD().with("column","detail").with("value",detail));
        rows->addElement(row);
    };
    auto visible=[this](bool show,std::initializer_list<const char*> names)
    {
        for (auto name : names) mFloater.getChild<LLUICtrl>(name)->setVisible(show);
    };
    const bool summary=mStage==Stage::Summary, review=mStage==Stage::Review;
    const bool rules=mStage==Stage::Rules, history=mStage==Stage::History;
    visible(summary,{"tidy_mode","tidy_preview","tidy_quick","tidy_cleanup","tidy_autorun"});
    visible(review && group() && !mAutorun,{"tidy_group_approve","tidy_group_skip","tidy_group_details"});
    visible(review && group() && mTidyMode==2 && !mAutorun,{"tidy_group_change","tidy_group_auto"});
    auto* reviewSort=mFloater.getChild<LLButton>("tidy_autorun_review");
    reviewSort->setVisible(review && group() && mTidyMode==2 && !mAutorun);
    reviewSort->setEnabled(!mAutoReview && !mPickGroup && !mFolderWork && mFloater.mBatch.moves.empty());
    visible(review && mAutorun,{"tidy_stop_autorun"});
    visible(rules,{"tidy_autopilot","tidy_rule_pause","tidy_rule_edit","tidy_rule_add","tidy_rule_export","tidy_rule_import"});
    visible(history,{"tidy_undo"});
    rows->setVisible(rules || history || (review && mDetails));
    std::string heading,copy;
    if (summary)
    {
        const auto choice=mFloater.getChild<LLComboBox>("tidy_mode")->getValue().asInteger();
        mFloater.getChild<LLButton>("tidy_preview")->setLabel(choice==0?"Browse virtual groups":"Review groups");
        mFloater.getChild<LLButton>("tidy_quick")->setVisible(choice!=0);
        heading=mTidyInbox?"Tidy Inbox":mTidyFolder.isNull()?"Smart Tidy":"Tidy this folder";
        copy=mScan?llformat("%u items scanned · %u already filed · %u eligible to sort\n%u inventory links stay where they are.",
            U32(mScan->scanned),U32(mScan->organized),U32(mScan->grouped),U32(mScan->scanned-mScan->organized-mScan->grouped))
            :!mReconciled?"Waiting for the inventory to finish loading…":"Scanning your inventory…";
        if (!mTidyNotice.empty()) copy+="\n"+mTidyNotice;
        for (const auto* name : {"tidy_preview","tidy_quick","tidy_cleanup","tidy_autorun"})
            mFloater.getChild<LLButton>(name)->setEnabled(bool(mScan));
    }
    if (review)
    {
        heading=mAutorun?"Auto-sorting":mCleanup?"Cleanup suggestions":mQuickUntil>0.?"10-minute tidy":"Review groups";
        if (const auto* row=group())
        {
            heading+="  ·  "+std::to_string(mAutorun?mAutorun->next:mGroupCursor+1)+" of "+
                std::to_string(mAutorun?mAutorun->groups.size():mScan->tidyGroups.size());
            const auto target=mTidyTarget.notNull()?pathLabel(mTidyTarget):
                std::string("My Inventory / Wardrobe & Vault / ")+row->type+" / "+(mAutorun&&row->mixedBrand?"Needs review":row->brand);
            const auto action=mTidyMode==3?"Move group to Trash":mTidyMode==1?"Add private tags":"Move group";
            const bool mixed=row->mixedBrand && mTidyMode==2 && mTidyTarget.isNull() && !mAutorun;
            mFloater.getChild<LLButton>("tidy_group_approve")->setLabel(mFloater.mCreatingFolder?"Preparing folder…":
                row->splitOnly?"Open folder":mixed?"Choose a folder":action);
            mFloater.getChild<LLButton>("tidy_group_approve")->setEnabled(mFloater.mBatch.moves.empty()
                && !mFloater.mCreatingFolder && mTagWork.empty() && !mPickGroup);
            const auto rule=mTidy.rules.find(row->key);
            mFloater.getChild<LLButton>("tidy_group_auto")->setVisible(!mAutorun && mTidyMode==2 && row->high
                && rule!=mTidy.rules.end() && !rule->second.paused && RPInventory::ordinaryDestination(rule->second.folder));
            mFloater.getChild<LLButton>("tidy_group_auto")->setEnabled(!mAutoReview && !mFloater.mCreatingFolder && mFloater.mBatch.moves.empty());
            mFloater.getChild<LLButton>("tidy_group_change")->setLabel(mPickGroup?"Cancel picking":"Change folder");
            mFloater.getChild<LLButton>("tidy_group_change")->setEnabled(!mFloater.mCreatingFolder && mFloater.mBatch.moves.empty());
            mFloater.getChild<LLButton>("tidy_group_skip")->setEnabled(!mFloater.mCreatingFolder && mFloater.mBatch.moves.empty() && mTagWork.empty());
            copy=llformat("%s · %u entries · %u products\n",row->title.c_str(),U32(row->members.size()),U32(row->products));
            if (!row->subtitle.empty()) copy+=row->subtitle+" · ";
            copy+=mCleanup?(row->splitOnly?"Split suggestion":"Review before moving to Trash"):
                row->high?"High confidence":"Review suggested";
            if (mTidyMode==2) copy+=mixed?"\nChoose where to file this group.":"\nFiling to "+target;
            if (mTidyMode==1) copy+="\nPrivate tags → "+row->brand+", "+row->type+(row->fit.empty()?"":", "+row->fit);
            if (mPickGroup) copy+="\nChoose a personal destination in the folder tree.";
            else if (mixed)
                copy+="\nMore than one creator uses this brand. Choose this group's folder.";
            if (mAutoReview) copy+="\nExact saved matches are being filed. Close to pause.";
            if (mDetails)
            {
                size_t shown=0;
                for (const auto& move : row->members)
                {
                    if (shown++==80) break;
                    const auto* item=gInventory.getObject(move.item);
                    add(move.item,item?item->getName():move.name,pathLabel(move.from));
                }
                if (row->members.size()>80) add(LLSD(),"Preview shows the first 80 entries","Approval covers the full group");
            }
        }
        else copy=mNeedScan?"Updating the inventory scan…":"Review complete. Applied groups are available in History.";
    }
    if (rules)
    {
        heading="Autopilot & rules";
        copy="Autopilot is opt-in. It files exact matches to approved groups into their saved folder. Other arrivals wait in Inbox. Copied rules can be pasted back as paused rules.";
        mFloater.getChild<LLUICtrl>("tidy_autopilot")->setValue(mTidy.autopilot);
        for (const auto& [key,rule] : mTidy.rules)
            add(key,rule.label,(rule.paused?"Paused · ":"Active · ")+pathLabel(rule.folder));
        rows->setSelectedByValue(previous,true);
    }
    if (history)
    {
        heading="History";
        copy="Undo restores eligible entries to the original location. Entries changed since a move are skipped.";
        for (size_t i=mTidy.history.size();i>0;--i)
        {
            const auto& entry=mTidy.history[i-1];
            add(S32(i-1),entry.label,std::to_string(entry.plan.moves.size()+entry.tags.size())+
                (entry.undone?" entries · undo requested":" entries"));
        }
        rows->setSelectedByValue(previous,true);
    }
    mFloater.getChild<LLTextBox>("tidy_title")->setText(heading);
    mFloater.getChild<LLTextBox>("tidy_summary")->setText(copy);
    mFloater.getChild<LLTextBox>("tidy_progress_text")->setVisible(review);
    mFloater.getChild<LLButton>("tidy_show_filed")->setVisible(review && mLastFiled.notNull()
        && gInventory.getCategory(mLastFiled) && !mAutorun && mFloater.mBatch.moves.empty() && !mFloater.mCreatingFolder && !mPickGroup);
    mFloater.getChild<LLButton>("tidy_refresh_review")->setVisible(review && mRefreshReview && !mAutorun
        && mFloater.mBatch.moves.empty() && !mFloater.mCreatingFolder && !mPickGroup);
    showTidyProgress(LLFrameTimer::getTotalSeconds());
    if (mAutorun)
        mFloater.getChild<VaultProgress>("tidy_progress")->update(S32(100*mAutorun->next/mAutorun->groups.size()));
    else if (mScan && !mCleanup)
    {
        size_t done=mScan->organized,total=mScan->organized;
        for (const auto& group : mScan->tidyGroups)
        {
            total+=group.members.size();
            const auto found=mTidy.reviewed.find(reviewKey(group));
            if (found!=mTidy.reviewed.end() && found->second==reviewStamp(group)) done+=group.members.size();
        }
        mFloater.getChild<VaultProgress>("tidy_progress")->update(total?S32(100*done/total):0);
    }
}

void LLFloaterAurexaRPInventory::Session::approve(bool skip)
{
    const auto* row=group();
    if (mStage!=Stage::Review || !row || !mFloater.mBatch.moves.empty() || mFloater.mCreatingFolder
        || !mTagWork.empty() || mTagUndo || (!skip && mPickGroup)) return;
    mTidyNotice.clear();
    if (mQuickUntil>0. && LLFrameTimer::getTotalSeconds()>=mQuickUntil)
    {
        mQuickUntil=0.;
        mAutoReview=false;
        mFloater.mOperationStatus="10-minute tidy paused. Resume review when ready.";
        closeTidy();
        return;
    }
    const auto key=reviewKey(*row), stamp=reviewStamp(*row);
    if (skip || row->splitOnly)
    {
        const auto folder=row->splitOnly && !row->members.empty()?row->members.front().item:LLUUID::null;
        if (mTidy.reviewed.size()>=4096) mTidy.reviewed.erase(mTidy.reviewed.begin());
        mTidy.reviewed[key]="skip/"+stamp;
        saveSoon();
        ++mGroupCursor;
        if (!skip && folder.notNull()) openFolder(folder);
        else advance();
        return;
    }
    const auto review=mAutorun?std::string():key+"\r"+stamp;
    if (row->mixedBrand && mTidyMode==2 && mTidyTarget.isNull() && !mAutorun)
    {
        chooseTarget(false);
        return;
    }
    if (mTidyMode==1)
    {
        mTagText=row->brand+", "+row->type+(row->fit.empty()?"":", "+row->fit);
        mTagWork=row->members;
        mTagNext=0;
        mTagBatch={};
        mTagBatch.label="Tagged "+row->title;
        mTagBatch.review=key;
        mTagReview=review;
        present();
        return;
    }
    RPInventory::MovePlan plan{mOwner,mRoot,row->members,0,mCleanup};
    const auto label=mCleanup?row->title:"Filed "+row->title;
    const auto rule=row->high && !mCleanup && !mAutorun?row->key:std::string();
    if (mCleanup || mTidyTarget.notNull())
    {
        const auto target=mCleanup?gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH):mTidyTarget;
        startApproved(std::move(plan),target,label,rule,review);
        return;
    }
    mFloater.mCreatingFolder=true;
    ++mFloater.mFolderRequest;
    mFolderWork.emplace();
    auto& work=*mFolderWork;
    work.plan=std::move(plan);
    work.path={"Wardrobe & Vault",row->type,mAutorun&&row->mixedBrand?"Needs review":row->brand};
    for (auto& name : work.path) LLInventoryObject::correctInventoryName(name);
    work.parent=mRoot;
    work.label=label;
    work.rule=rule;
    work.review=review;
    mFolderPoll=0.;
    work.deadline=LLFrameTimer::getTotalSeconds()+18.;
    mTidyNotice="Checking the destination…";
    present();
}

void LLFloaterAurexaRPInventory::Session::finishFolder(const std::string& reason)
{
    if (mAutorun && mFolderWork)
    {
        mAutorun->skipped+=mFolderWork->plan.moves.size();
        ++mAutorun->failed;
    }
    mFolderWork.reset();
    ++mFloater.mFolderRequest;
    mFloater.mCreatingFolder=false;
    mAutoReview=false;
    mTidyNotice=reason;
    mFloater.mOperationStatus=reason;
    mFloater.setIndexStatus(mFloater.mMatches,mFloater.mIndexed,mFloater.mIndexLoading);
    present();
}

void LLFloaterAurexaRPInventory::Session::tickFolder(F64 now)
{
    if (!mFolderWork || now<mFolderPoll) return;
    mFolderPoll=now+.25;
    auto& work=*mFolderWork;
    if (work.plan.owner!=gAgent.getID() || work.plan.root!=gInventory.getRootFolderID())
    {
        finishFolder("The inventory account changed. Review this group again.");
        return;
    }
    if (!gAgent.getRegion() || !gInventory.isInventoryUsable())
    {
        mTidyNotice="Waiting for your region connection…";
        if (now>=work.deadline) finishFolder("Region connection unavailable. Try again when connected.");
        return;
    }
    if (work.part==work.path.size())
    {
        auto ready=std::move(work);
        mFolderWork.reset();
        mFloater.mCreatingFolder=false;
        startApproved(std::move(ready.plan),ready.parent,ready.label,ready.rule,ready.review);
        return;
    }
    const auto& name=work.path[work.part];
    const auto* parent=gInventory.getCategory(work.parent);
    if (name.empty() || !parent || parent->getOwnerID()!=mOwner
        || (work.parent!=mRoot && !RPInventory::ordinaryDestination(work.parent)))
    {
        finishFolder("Part of the destination is unavailable. Choose another folder or retry.");
        return;
    }
    if (work.phase==FolderWork::Phase::Creating && now<work.deadline) return;
    if (work.phase==FolderWork::Phase::Creating)
    {
        ++mFloater.mFolderRequest;
        work.phase=FolderWork::Phase::Recover;
        work.deadline=now+12.;
        work.fetched=false;
    }
    const auto key=RPInventory::normalized(name);
    const auto createKey=work.parent.asString()+"/"+key;
    const auto advancePart=[&](const LLUUID& id)
    {
        mUnconfirmedCreates.erase(createKey);
        work.parent=id;
        work.created.setNull();
        ++work.part;
        work.phase=FolderWork::Phase::Find;
        work.fetched=false;
        work.deadline=now+18.;
        mFolderPoll=now;
    };
    if (work.created.notNull())
    {
        const auto* created=gInventory.getCategory(work.created);
        if (created && created->getParentUUID()==work.parent && created->getName()==name
            && RPInventory::ordinaryDestination(work.created))
        {
            advancePart(work.created);
            return;
        }
    }

    LLInventoryModel::cat_array_t* folders=nullptr;
    LLInventoryModel::item_array_t* items=nullptr;
    gInventory.getDirectDescendentsOf(work.parent,folders,items);
    LLUUID found;
    if (folders)
        for (const auto& child : *folders)
            if (child && RPInventory::normalized(child->getName())==key)
            {
                if (found.notNull())
                {
                    finishFolder("More than one folder is named “"+name+"”. Use Change folder to pick one.");
                    return;
                }
                found=child->getUUID();
            }
    if (found.notNull())
    {
        if (!RPInventory::ordinaryDestination(found))
        {
            finishFolder("“"+name+"” is a protected or unavailable folder. Use Change folder.");
            return;
        }
        advancePart(found);
        return;
    }

    if (const auto pending=mUnconfirmedCreates.find(createKey);
        work.phase==FolderWork::Phase::Find && pending!=mUnconfirmedCreates.end() && now<pending->second)
    {
        work.phase=FolderWork::Phase::Recover;
        work.deadline=std::min(now+12.,pending->second);
    }
    if (work.phase==FolderWork::Phase::Recover || !gInventory.isCategoryComplete(work.parent))
    {
        const bool recovering=work.phase==FolderWork::Phase::Recover;
        mTidyNotice=recovering?"Checking whether Second Life created “"+name+"”…":
            "Loading “"+parent->getName()+"” before creating “"+name+"”…";
        if (now>=work.deadline)
        {
            finishFolder(recovering?"Second Life hasn’t confirmed “"+name+"”. Try again or use Change folder.":
                "“"+parent->getName()+"” is still syncing. Try again or use Change folder.");
            return;
        }
        if (!work.fetched)
        {
            work.fetched=true;
            LLInventoryModelBackgroundFetch::instance().scheduleFolderFetch(work.parent,true);
        }
        return;
    }

    work.phase=FolderWork::Phase::Creating;
    work.deadline=now+20.;
    if (mUnconfirmedCreates.size()>=128)
        std::erase_if(mUnconfirmedCreates,[now](const auto& pair){return now>=pair.second;});
    mUnconfirmedCreates[createKey]=now+45.;
    mTidyNotice="Creating “"+name+"”…";
    const auto handle=mFloater.getHandle();
    const auto request=++mFloater.mFolderRequest;
    gInventory.createNewCategory(work.parent,LLFolderType::FT_NONE,name,[handle,request](const LLUUID& id)
    {
        auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
        if (!floater || !floater->mSession || floater->mFolderRequest!=request) return;
        auto& session=*floater->mSession;
        if (!session.mFolderWork) return;
        auto& work=*session.mFolderWork;
        work.created=id;
        work.phase=FolderWork::Phase::Recover;
        work.fetched=false;
        work.deadline=LLFrameTimer::getTotalSeconds()+12.;
    });
}

void LLFloaterAurexaRPInventory::Session::showTidyProgress(F64 now)
{
    if (mStage!=Stage::Review || now<mTidyProgressAt) return;
    mTidyProgressAt=now+.25;
    auto message=mTidyNotice;
    if (mNeedScan) message="Updating the inventory scan…";
    if (!mFloater.mBatch.moves.empty())
        message=llformat("%s %u of %u checked · %u %s",mFloater.mUndoing?"Undoing…":"Working…",
            U32(mFloater.mNextMove),U32(mFloater.mBatch.moves.size()),U32(mFloater.mMoved),
            mFloater.mUndoing?"restored":"moved");
    else if (!mTagWork.empty())
        message=llformat("Applying tags… %u of %u checked",U32(mTagNext),U32(mTagWork.size()));
    if (mAutorun)
        message=llformat("%u filed so far · %u skipped. ",U32(mAutorun->undo.plan.moves.size()+
            (mFloater.mBatch.moves.empty()?0:mFloater.mMoved)),
            U32(mAutorun->skipped))+message;
    mFloater.getChild<LLTextBox>("tidy_progress_text")->setText(message);
}


void LLFloaterAurexaRPInventory::Session::startApproved(RPInventory::MovePlan plan,const LLUUID& target,
    const std::string& label,const std::string& rule,const std::string& review)
{
    if (target.isNull() || (!plan.trash && !RPInventory::ordinaryDestination(target)))
    {
        if (mAutorun) {mAutorun->skipped+=plan.moves.size();++mAutorun->failed;}
        mAutoReview=false;
        mTidyNotice=plan.trash?"Trash is unavailable. Try again once inventory reconnects.":
            "This destination is unavailable. Use Change folder to pick a personal folder.";
        mFloater.mOperationStatus=mTidyNotice;
        mFloater.setIndexStatus(mFloater.mMatches,mFloater.mIndexed,mFloater.mIndexLoading);
        present();
        return;
    }
    if (plan.moves.empty()) return;
    for (auto& move : plan.moves) move.to=target;
    mFloater.mBatchLabel=label;
    mFloater.mBatchRule=rule;
    mFloater.mBatchReview=review;
    mFloater.startBatch(std::move(plan),false);
    if (mStage==Stage::Review) present();
}

void LLFloaterAurexaRPInventory::Session::chooseTarget(bool rule)
{
    if (!rule && group())
    {
        mPickGroup=!mPickGroup;
        mTidyNotice.clear();
        present();
    }
}

bool LLFloaterAurexaRPInventory::Session::pickTarget(const LLUUID& folder)
{
    if (!mPickGroup && mRulePick.empty()) return false;
    if (!RPInventory::ordinaryDestination(folder))
    {
        mTidyNotice="Choose a regular folder you own.";
        mFloater.mOperationStatus=mTidyNotice;
        mFloater.setIndexStatus(mFloater.mMatches,mFloater.mIndexed,mFloater.mIndexLoading);
        return true;
    }
    if (mPickGroup)
    {
        mTidyTarget=folder;
        mPickGroup=false;
        mTidyNotice.clear();
        present();
    }
    else
    {
        if (mTidy.rules.size()<2048 || mTidy.rules.count(mRulePick))
            mTidy.rules[mRulePick]={mRuleLabel,folder,false};
        mRulePick.clear();
        mRuleLabel.clear();
        saveSoon();
        history(true);
    }
    return true;
}

void LLFloaterAurexaRPInventory::Session::useSaved()
{
    if (mStage!=Stage::Review || mTidyMode!=2 || !mScan || !mFloater.mBatch.moves.empty()) return;
    std::unordered_map<std::string,LLUUID> targets;
    std::string preview;
    for (size_t i=mGroupCursor;i<mScan->tidyGroups.size() && targets.size()<8;++i)
    {
        const auto& row=mScan->tidyGroups[i];
        const auto rule=mTidy.rules.find(row.key);
        if (!row.high || rule==mTidy.rules.end() || rule->second.paused
            || !RPInventory::ordinaryDestination(rule->second.folder)) break;
        targets.emplace(row.key,rule->second.folder);
        preview+="\n"+row.title+" · "+std::to_string(row.members.size())+" → "+pathLabel(rule->second.folder);
    }
    if (targets.empty())
    {
        mFloater.mOperationStatus="This group has no active exact match. Review it manually.";
        mFloater.setIndexStatus(mFloater.mMatches,mFloater.mIndexed,mFloater.mIndexLoading);
        return;
    }
    const auto handle=mFloater.getHandle();
    const auto owner=mOwner;
    const auto scan=mScan;
    const auto cursor=mGroupCursor;
    LLNotificationsUtil::add("AurexaVaultSavedReview",LLSD().with("PREVIEW",preview),LLSD(),
        [handle,owner,scan,cursor,targets=std::move(targets)](const LLSD& notification,const LLSD& response)
        {
            auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (!floater || !floater->mSession || owner!=gAgent.getID()
                || LLNotificationsUtil::getSelectedOption(notification,response)!=0) return;
            auto& session=*floater->mSession;
            if (session.mScan!=scan || session.mGroupCursor!=cursor || session.mStage!=Stage::Review) return;
            session.mSavedReviewTargets=targets;
            session.mAutoReview=true;
            session.present();
        });
}

void LLFloaterAurexaRPInventory::Session::requestAutorun()
{
    const bool fromReview=mStage==Stage::Review && mTidyMode==2 && !mCleanup;
    if ((mStage!=Stage::Summary && !fromReview) || !mScan || mAutorun || mFolderWork || mAutoReview
        || mPickGroup || !mFloater.mBatch.moves.empty()
        || !mFloater.mReview.moves.empty() || !mTagWork.empty() || mTagUndo) return;
    std::vector<size_t> groups;
    const size_t first=fromReview?mGroupCursor:0;
    size_t items=0, left=0, suggested=0;
    for (size_t i=first;i<mScan->tidyGroups.size();++i)
    {
        const auto& row=mScan->tidyGroups[i];
        const auto key="2/"+mTidyFolder.asString()+"/"+row.key;
        const auto decision=mTidy.reviewed.find(key);
        const auto stamp=reviewStamp(row);
        if (decision!=mTidy.reviewed.end() && (decision->second==stamp || decision->second=="skip/"+stamp)) continue;
        if (row.splitOnly || row.members.empty() || row.type.empty() || row.brand.empty()
            || (fromReview && i==first && mTidyTarget.notNull())
            || row.members.size()>RPInventory::tidyHistoryRowLimit-items)
        {
            left+=row.members.size();
            continue;
        }
        groups.push_back(i);
        items+=row.members.size();
        if (!row.high) ++suggested;
    }
    if (groups.empty())
    {
        mTidyNotice=fromReview?"No remaining groups have an automatic destination. Choose a folder or skip the group.":
            "No eligible items remain in this scope.";
        present();
        return;
    }
    const auto handle=mFloater.getHandle();
    const auto owner=mOwner, root=mRoot;
    const auto scan=mScan;
    const auto stage=mStage;
    const auto target=mTidyTarget;
    LLSD substitutions;
    substitutions["ITEMS"]=std::to_string(items);
    substitutions["GROUPS"]=std::to_string(groups.size());
    substitutions["REVIEW"]=std::to_string(left);
    substitutions["SUGGESTED"]=std::to_string(suggested);
    LLNotificationsUtil::add("AurexaVaultAutorunReview",substitutions,LLSD(),
        [handle,owner,root,scan,stage,first,target,groups=std::move(groups),left](const LLSD& notification,const LLSD& response) mutable
        {
            auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (!floater || !floater->mSession || owner!=gAgent.getID() || root!=gInventory.getRootFolderID()
                || LLNotificationsUtil::getSelectedOption(notification,response)!=0) return;
            auto& session=*floater->mSession;
            if (session.mStage!=stage || session.mScan!=scan || session.mAutorun || session.mAutoReview || session.mPickGroup
                || (stage==Stage::Review && (session.mTidyMode!=2 || session.mCleanup || session.mGroupCursor!=first
                    || session.mTidyTarget!=target))
                || !floater->mBatch.moves.empty() || !floater->mReview.moves.empty()
                || session.mFolderWork || !session.mTagWork.empty() || session.mTagUndo) return;
            floater->clearSelection();
            session.mAutorun.emplace();
            auto& run=*session.mAutorun;
            run.groups=std::move(groups);
            run.undo.label="Auto-sort";
            run.undo.plan.owner=owner;
            run.undo.plan.root=root;
            session.mStage=Stage::Review;
            session.mTidyMode=2;
            session.mCleanup=session.mAutoReview=session.mPickGroup=session.mDetails=false;
            session.mQuickUntil=0.;
            session.mGroupCursor=run.groups.front();
            session.mTidyTarget.setNull();
            session.mTidyNotice=left?"Preparing the first group. "+std::to_string(left)+" entries are set aside for review.":
                "Preparing the first group…";
            session.present();
        });
}

void LLFloaterAurexaRPInventory::Session::collectAutorunMoves()
{
    auto& run=*mAutorun;
    auto& batch=mFloater.mLastBatch;
    auto& moves=run.undo.plan.moves;
    for (const auto& move : batch.moves)
    {
        mUnread.erase(move.item);
        mPending.erase(move.item);
    }
    if (!batch.moves.empty()) mLastFiled=batch.moves.front().to;
    moves.insert(moves.end(),std::make_move_iterator(batch.moves.begin()),std::make_move_iterator(batch.moves.end()));
    batch={};
    run.skipped+=mFloater.mSkipped;
    run.already+=mFloater.mAlreadyThere;
    if (mSaveAt<=0.) saveSoon();
}

void LLFloaterAurexaRPInventory::Session::finishAutorun(bool stopped)
{
    if (!mAutorun) return;
    if (mFolderWork)
    {
        mFolderWork.reset();
        ++mFloater.mFolderRequest;
        mFloater.mCreatingFolder=false;
    }
    if (!mFloater.mBatch.moves.empty())
    {
        collectAutorunMoves();
        mFloater.mBatch={};
        mFloater.mBatchLabel.clear();
        mFloater.mBatchRule.clear();
        mFloater.mBatchReview.clear();
    }
    auto run=std::move(*mAutorun);
    mAutorun.reset();
    const auto moved=run.undo.plan.moves.size();
    mTidyNotice=stopped?"Auto-sort stopped. ":"Auto-sort finished. ";
    mTidyNotice+=std::to_string(moved)+" filed";
    if (run.already) mTidyNotice+=" · "+std::to_string(run.already)+" already there";
    if (run.skipped) mTidyNotice+=" · "+std::to_string(run.skipped)+" skipped";
    if (run.failed) mTidyNotice+=" · "+std::to_string(run.failed)+" destinations need review";
    mTidyNotice+=".";
    mFloater.mOperationStatus=mTidyNotice;
    if (moved)
    {
        mTidy.record(std::move(run.undo));
        notifyUndo(mTidy.history.back().id,mTidyNotice);
        saveState();
        saveSoon();
    }
    mFloater.setIndexStatus(mFloater.mMatches,mFloater.mIndexed,mFloater.mIndexLoading);
    if (mStage==Stage::Review)
    {
        mGroupCursor=mScan?mScan->tidyGroups.size():0;
        mRefreshReview=true;
        present();
    }
}

void LLFloaterAurexaRPInventory::Session::history(bool rules)
{
    if (!mJournalReady || mAutorun) return;
    if (mPickGroup) mPickGroup=false;
    mAutoReview=mNeedScan=false;
    mStage=rules?Stage::Rules:Stage::History;
    present();
}

void LLFloaterAurexaRPInventory::Session::undo(S32 index)
{
    if (!mJournalReady || mAutorun || !mFloater.mBatch.moves.empty() || mFloater.mCreatingFolder || !mTagWork.empty() || mTagUndo) return;
    if (index<0)
    {
        index=S32(mTidy.history.size())-1;
        while (index>=0 && mTidy.history[index].undone) --index;
    }
    if (index<0 || size_t(index)>=mTidy.history.size() || mTidy.history[index].undone) return;
    auto& batch=mTidy.history[index];
    batch.undone=true;
    if (const auto rule=mTidy.rules.find(batch.rule);rule!=mTidy.rules.end()) rule->second.paused=true;
    mTidy.reviewed.erase(batch.review);
    saveSoon();
    if (!batch.tags.empty())
    {
        mTagBatch=batch;
        mTagNext=0;
        mTagUndo=true;
        return;
    }
    mFloater.startBatch(batch.plan,true);
    if (mStage==Stage::History) present();
}

void LLFloaterAurexaRPInventory::Session::editRule(bool add,bool pause)
{
    const auto selected=mFloater.getChild<LLScrollListCtrl>("tidy_rows")->getValue().asString();
    const auto found=mTidy.rules.find(selected);
    if (add)
    {
        const auto* item=gInventory.getItem(mFloater.mSelected);
        if (item)
        {
            const auto name=classify(*item);
            mRulePick=name.groupKey(item->getCreatorUUID());
            mRuleLabel=name.brand+" · "+name.type+(name.fit.empty()?"":" · "+name.fit);
        }
    }
    else if (found!=mTidy.rules.end())
    {
        if (pause) { found->second.paused=!found->second.paused; saveSoon(); present(); return; }
        mRulePick=found->first;
        mRuleLabel=found->second.label;
    }
    if (mRulePick.empty())
    {
        mFloater.mOperationStatus="Select a rule or a clearly named item first.";
        mFloater.setIndexStatus(mFloater.mMatches,mFloater.mIndexed,mFloater.mIndexLoading);
        return;
    }
    mStage=Stage::Closed;
    mFloater.getChild<LLPanel>("tidy_panel")->setVisible(false);
    mFloater.mOperationStatus="Choose the corrected destination in the folder tree.";
    mFloater.setIndexStatus(mFloater.mMatches,mFloater.mIndexed,mFloater.mIndexLoading);
}

void LLFloaterAurexaRPInventory::Session::transferRules(bool paste)
{
    if (paste)
    {
        LLWString raw;
        LLSD data;
        if (!LLClipboard::instance().pasteFromClipboard(raw) || raw.size()>256*1024) return;
        const auto bytes=wstring_to_utf8str(raw);
        std::istringstream input(bytes);
        const bool imported=LLSDSerialize::fromNotation(data,input,bytes.size())>0 && mTidy.importRules(data,false);
        mFloater.mOperationStatus=imported?"Rules imported and paused. Review their destinations before enabling.":"Clipboard does not contain valid Vault rules.";
        if (imported) saveSoon();
    }
    else
    {
        std::ostringstream out;
        LLSDSerialize::toNotation(mTidy.exportRules(),out);
        const auto value=utf8str_to_wstring(out.str());
        LLClipboard::instance().copyToClipboard(value,0,S32(value.size()));
        mFloater.mOperationStatus="Vault rules copied to clipboard.";
    }
    mFloater.setIndexStatus(mFloater.mMatches,mFloater.mIndexed,mFloater.mIndexLoading);
    present();
}

void LLFloaterAurexaRPInventory::Session::editPatterns()
{
    if (!mJournalReady) return;
    const auto handle=mFloater.getHandle();
    const auto owner=mOwner;
    LLNotificationsUtil::add("AurexaVaultPatternKind",LLSD(),LLSD(),
        [handle,owner](const LLSD& notification,const LLSD& response)
        {
            auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (!floater || !floater->mSession || owner!=gAgent.getID()) return;
            const auto selected=LLNotificationsUtil::getSelectedOption(notification,response);
            if (selected==0 || selected==1) floater->mSession->editPattern(selected==0);
        });
}

void LLFloaterAurexaRPInventory::Session::editPattern(bool fits)
{
    const auto handle=mFloater.getHandle();
    const auto owner=mOwner;
    auto subs=LLSD().with("KIND",fits?"Body fits":"Sizes and colors")
        .with("PATTERNS",RPInventory::patternText(fits?mTidy.patterns.fits:mTidy.patterns.variants));
    LLNotificationsUtil::add("AurexaVaultPatterns",subs,LLSD(),
        [handle,owner,fits](const LLSD& notification,const LLSD& response)
        {
            auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (!floater || !floater->mSession || owner!=gAgent.getID()
                || LLNotificationsUtil::getSelectedOption(notification,response)!=0) return;
            auto& session=*floater->mSession;
            auto& dictionary=fits?session.mTidy.patterns.fits:session.mTidy.patterns.variants;
            dictionary=RPInventory::patternTokens(response["message"].asString());
            for (auto& [key,rule] : session.mTidy.rules) rule.paused=true;
            session.closeTidy();
            session.saveSoon();
            session.queryChanged();
        });
}

RPInventory::ProductName LLFloaterAurexaRPInventory::Session::classify(const LLViewerInventoryItem& item) const
{
    const auto* type=LLAssetType::lookup(item.getType());
    std::string folder;
    auto id=item.getParentUUID();
    for (int i=0;i<12 && id.notNull();++i)
    {
        const auto* category=gInventory.getCategory(id);
        if (!category) break;
        const auto name=category->getName();
        const bool brand=RPInventory::classifyProduct(name,{},{},mTidy.patterns).explicitBrand;
        if (folder.empty() || brand) folder=name;
        if (brand) break;
        id=category->getParentUUID();
    }
    return RPInventory::classifyProduct(item.getName(),folder,type?type:"",mTidy.patterns);
}

void LLFloaterAurexaRPInventory::Session::tickAutomatic(F64 now)
{
    if (!mJournalReady || now<mAutoAt || !mFloater.mBatch.moves.empty() || mFloater.mCreatingFolder
        || !mTagWork.empty() || mTagUndo || !mFloater.mReview.moves.empty() || mPickGroup || !mRulePick.empty()) return;
    mAutoAt=now+(mAutorun?.08:.5);
    if (mAutorun)
    {
        if (!gAgent.getRegion())
        {
            mTidyNotice="Waiting for your region connection…";
            return;
        }
        auto& run=*mAutorun;
        if (run.next==run.groups.size()) { finishAutorun(false); return; }
        mGroupCursor=run.groups[run.next++];
        mTidyTarget.setNull();
        approve(false);
        return;
    }
    if (mAutoReview && mStage==Stage::Review)
    {
        if (const auto* row=group();row && row->high)
        {
            const auto rule=mTidy.rules.find(row->key);
            const auto approved=mSavedReviewTargets.find(row->key);
            if (approved!=mSavedReviewTargets.end() && rule!=mTidy.rules.end() && !rule->second.paused
                && approved->second==rule->second.folder && RPInventory::ordinaryDestination(rule->second.folder))
            {
                mTidyTarget=rule->second.folder;
                mSavedReviewTargets.erase(approved);
                approve(false);
                return;
            }
        }
        mAutoReview=false;
        present();
    }
    if (!mTidy.autopilot || mAutoItems.empty()) return;
    const auto steps=std::min<size_t>(32,mAutoItems.size());
    std::string key,label;
    LLUUID destination;
    RPInventory::MovePlan plan{mOwner,mRoot,{},0,false};
    for (size_t i=0;i<steps;++i)
    {
        auto arrival=std::move(mAutoItems.front());
        mAutoItems.pop_front();
        const auto id=arrival.item;
        const auto* item=gInventory.getItem(id);
        if (!item || item->getIsLinkType() || !mPending.count(id)
            || item->getParentUUID()!=arrival.from || item->getName()!=arrival.name) continue;
        const auto name=classify(*item);
        const auto match=name.groupKey(item->getCreatorUUID());
        const auto rule=mTidy.rules.find(match);
        if (rule==mTidy.rules.end() || rule->second.paused || !RPInventory::ordinaryDestination(rule->second.folder)
            || item->getParentUUID()==rule->second.folder) continue;
        if (!key.empty() && key!=match)
        {
            mAutoItems.push_back(std::move(arrival));
            continue;
        }
        key=match;
        destination=rule->second.folder;
        label="Autopilot · "+rule->second.label;
        arrival.to=destination;
        plan.moves.push_back(std::move(arrival));
    }
    if (!plan.moves.empty()) startApproved(std::move(plan),destination,label,key,{});
}

void LLFloaterAurexaRPInventory::Session::tickTags()
{
    if (mTagUndo)
    {
        for (int i=0;i<96 && mTagNext<mTagBatch.tags.size();++i,++mTagNext)
        {
            const auto& change=mTagBatch.tags[mTagNext];
            if (gInventory.getItem(change.item) && tags(change.item)==change.after) putTag(change.item,change.before);
        }
        if (mTagNext<mTagBatch.tags.size()) return;
        mTagUndo=false;
        mTagBatch={};
        saveState();
        queryChanged();
        if (mStage==Stage::History) present();
    }
    if (mTagWork.empty()) return;
    const auto additions=RPInventory::patternTokens(mTagText);
    for (int i=0;i<96 && mTagNext<mTagWork.size();++i,++mTagNext)
    {
        const auto& move=mTagWork[mTagNext];
        const auto* item=gInventory.getItem(move.item);
        if (!item || item->getParentUUID()!=move.from || item->getName()!=move.name) continue;
        const auto before=tags(move.item);
        auto after=before;
        const auto existing=RPInventory::patternTokens(before);
        for (const auto& tag : additions)
            if (std::find(existing.begin(),existing.end(),tag)==existing.end())
            {
                const auto appended=after.empty()?tag:after+", "+tag;
                if (utf8str_truncate(appended,128)==appended) after=appended;
            }
        if (after==before) continue;
        putTag(move.item,after);
        if (tags(move.item)==after) mTagBatch.tags.push_back({move.item,before,after});
    }
    if (mTagNext<mTagWork.size()) { if (!mTagBatch.tags.empty()) checkpoint(); return; }
    const auto count=mTagBatch.tags.size();
    mTidy.record(std::move(mTagBatch));
    if (count) notifyUndo(mTidy.history.back().id,"Added private tags to "+std::to_string(count)+" items.");
    const auto split=mTagReview.find('\r');
    if (split!=std::string::npos)
    {
        if (mTidy.reviewed.size()>=4096) mTidy.reviewed.erase(mTidy.reviewed.begin());
        mTidy.reviewed[mTagReview.substr(0,split)]=mTagReview.substr(split+1);
    }
    mTagWork.clear();
    saveSoon();
    saveState();
    queryChanged();
    if (mStage==Stage::Review) advance();
}

void LLFloaterAurexaRPInventory::Session::recordMoves(bool complete)
{
    if (mFloater.mUndoing) { if (mStage==Stage::History) present(); return; }
    auto label=std::exchange(mFloater.mBatchLabel,{});
    auto rule=std::exchange(mFloater.mBatchRule,{});
    const auto review=std::exchange(mFloater.mBatchReview,{});
    auto& applied=mFloater.mLastBatch;
    if (mAutorun)
    {
        collectAutorunMoves();
        return;
    }
    const bool automatic=label.starts_with("Autopilot · ");
    const auto split=review.find('\r');
    if (split!=std::string::npos && complete && mFloater.mSkipped==0)
    {
        if (mTidy.reviewed.size()>=4096) mTidy.reviewed.erase(mTidy.reviewed.begin());
        mTidy.reviewed[review.substr(0,split)]=review.substr(split+1);
    }
    if (!applied.moves.empty())
    {
        if (!rule.empty() && !automatic && (mTidy.rules.size()<2048 || mTidy.rules.count(rule)))
            mTidy.rules[rule]={label,applied.moves.front().to,false};
        for (const auto& move : applied.moves) { mUnread.erase(move.item); mPending.erase(move.item); }
        RPInventory::TidyHistory history;
        history.label=label.empty()?(applied.trash?"Moved to Trash":"Moved items"):label;
        history.rule=std::move(rule);
        history.review=review.substr(0,split);
        history.plan=std::move(applied);
        const auto count=history.plan.moves.size();
        const auto destination=history.plan.moves.front().to;
        if (!history.plan.trash) mLastFiled=destination;
        mTidy.record(std::move(history));
        const auto verb=automatic?"Filed ":"Moved ";
        notifyUndo(mTidy.history.back().id,verb+std::to_string(count)+" entries to "+pathLabel(destination)+".");
        saveState();
    }
    applied={};
    saveSoon();
    if (mStage==Stage::Review && split!=std::string::npos && complete)
    {
        mTidyNotice=mFloater.mOperationStatus;
        if (mFloater.mSkipped==0) advance();
        else
        {
            mAutoReview=false;
            mRefreshReview=true;
            present();
        }
    }
    else if (mStage==Stage::History) present();
}

void LLFloaterAurexaRPInventory::Session::notifyUndo(const LLUUID& id,const std::string& message)
{
    const auto handle=mFloater.getHandle();
    const auto owner=mOwner;
    LLNotificationsUtil::add("AurexaVaultFiled",LLSD().with("MESSAGE",message),LLSD(),
        [handle,owner,id](const LLSD& notification,const LLSD& response)
        {
            auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (!floater || !floater->mSession || owner!=gAgent.getID()
                || LLNotificationsUtil::getSelectedOption(notification,response)!=0) return;
            auto& session=*floater->mSession;
            const auto& batches=session.mTidy.history;
            for (size_t i=0;i<batches.size();++i) if (batches[i].id==id) {session.undo(S32(i)); break;}
        });
}

void LLFloaterAurexaRPInventory::Session::flushTidy(F64 now)
{
    if (mSaveAt<=0. || now<mSaveAt || mSaveRunning || !mJournalReady || mRoot.isNull() || mOwner!=gAgent.getID()) return;
    auto main=LL::WorkQueue::getInstance("mainloop");
    auto worker=LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    const auto handle=mFloater.getHandle();
    const auto owner=mOwner, root=mRoot;
    const auto generation=++mSaveGeneration;
    const auto path=mJournalPath;
    const auto revision=LLDate::now().secondsSinceEpoch();
    const auto tags=mSavedTags;
    auto state=mTidy;
    if (mAutorun)
    {
        auto checkpoint=mAutorun->undo;
        const auto& applied=mFloater.mLastBatch.moves;
        checkpoint.plan.moves.insert(checkpoint.plan.moves.end(),applied.begin(),applied.end());
        state.record(std::move(checkpoint));
    }
    else if (!mFloater.mUndoing && !mFloater.mBatch.moves.empty() && !mFloater.mLastBatch.moves.empty())
    {
        RPInventory::TidyHistory checkpoint;
        checkpoint.label="Interrupted batch · "+mFloater.mBatchLabel;
        checkpoint.plan=mFloater.mLastBatch;
        state.record(std::move(checkpoint));
    }
    if (!mTagUndo && !mTagWork.empty() && !mTagBatch.tags.empty()) state.record(mTagBatch);
    mSaveRunning=true;
    if (main->postTo(worker,[state=std::move(state),owner,root,path,revision,tags]
        {
            auto saved=state.save(owner,root);
            saved["revision"]=revision;
            saved["tag_data"]=tags;
            RPInventory::writeTidyJournal(path,saved);
            return saved;
        },
        [handle,owner,root,generation](const LLSD& saved)
        {
            auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (!floater || !floater->mSession || owner!=gAgent.getID()) return;
            auto& session=*floater->mSession;
            if (session.mRoot!=root || session.mSaveGeneration!=generation) return;
            session.mSaveRunning=false;
            gSavedPerAccountSettings.setLLSD(tidyState,saved);
        })) mSaveAt=0.;
    else mSaveRunning=false;
}

void LLFloaterAurexaRPInventory::Session::loadTidy(const LLUUID& root)
{
    const auto settings=gSavedPerAccountSettings.getLLSD(tidyState);
    auto apply=[this,root](const LLSD& saved)
    {
        mTidy.load(saved,mOwner,root);
        mFloater.resizeRail(mTidy.rail);
        mFloater.getChild<LLUICtrl>("group_variants")->setValue(mTidy.collapse);
        mFloater.getChild<LLUICtrl>("rail_width")->setValue(mTidy.rail);
        queryChanged();
    };
    apply(settings);
    mJournalPath=gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT,"aurexa-vault-tidy.llsd");
    if (mJournalPath.empty() || mJournalPath=="aurexa-vault-tidy.llsd") { mJournalPath.clear(); return; }
    auto main=LL::WorkQueue::getInstance("mainloop");
    auto worker=LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    const auto handle=mFloater.getHandle();
    const auto owner=mOwner;
    const auto path=mJournalPath;
    mJournalReady=false;
    if (!main->postTo(worker,[path]{return RPInventory::readTidyJournal(path);},
        [handle,owner,root,settings,apply](const LLSD& file)
        {
            auto* floater=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (!floater || !floater->mSession || owner!=gAgent.getID()) return;
            auto& session=*floater->mSession;
            if (session.mRoot!=root) return;
            session.mJournalReady=true;
            if (file["owner"].asUUID()==owner && file["root"].asUUID()==root
                && file["revision"].asReal()>settings["revision"].asReal() && session.mSaveAt<=0.)
            {
                apply(file);
                if (file["tag_data"].isMap())
                {
                    session.mTags.clear();
                    session.mSavedTags=file["tag_data"];
                    for (const auto& [key,value] : llsd::inMap(session.mSavedTags))
                    {
                        if (session.mTags.size()>=maxTags) break;
                        const LLUUID id(key);
                        if (id.notNull()) session.mTags[id]=value.asString();
                    }
                }
                gSavedPerAccountSettings.setLLSD(tidyState,file);
            }
        })) mJournalReady=true;
}

void LLFloaterAurexaRPInventory::Session::flushOnClose()
{
    if (mOwner==gAgent.getID() && mRoot.notNull() && (mSaveAt>0. || mSaveRunning))
    {
        if (!mTagUndo && !mTagWork.empty() && !mTagBatch.tags.empty())
            mTidy.record(std::move(mTagBatch));
        ++mSaveGeneration;
        mSaveRunning=false;
        mSaveAt=0.;
        auto saved=mTidy.save(mOwner,mRoot);
        saved["revision"]=LLDate::now().secondsSinceEpoch();
        saved["tag_data"]=mSavedTags;
        gSavedPerAccountSettings.setLLSD(tidyState,saved);
    }
}

LLFloaterAurexaRPInventory::LLFloaterAurexaRPInventory(const LLSD& key) : LLFloater(key) {}
LLFloaterAurexaRPInventory::~LLFloaterAurexaRPInventory() = default;

bool LLFloaterAurexaRPInventory::available()
{
    // Archived for now: Classic inventory (with Sort inventory) is the one inventory.
    // The window stays in the code; AeloWardrobeVaultArchived brings it back.
    static LLCachedControl<bool> enabled(gSavedSettings,"AurexaWardrobeVaultEnabled");
    static LLCachedControl<bool> archived(gSavedSettings,"AeloWardrobeVaultArchived",true);
    return enabled && !archived;
}

void LLFloaterAurexaRPInventory::startAutopilot()
{
    if (!available()) return;
    const auto owner=gAgent.getID(),root=gInventory.getRootFolderID();
    if (owner.isNull() || root.isNull()) return;
    const auto start=[owner,root](const LLSD& state)
    {
        if (owner!=gAgent.getID() || root!=gInventory.getRootFolderID() || !available()
            || !state["autopilot"].asBoolean() || state["owner"].asUUID()!=owner || state["root"].asUUID()!=root) return;
        if (auto* vault=dynamic_cast<LLFloaterAurexaRPInventory*>(LLFloaterReg::getInstance(vaultName)))
            if (vault->mSession) vault->mSession->open();
    };
    const auto saved=gSavedPerAccountSettings.getLLSD(tidyState);
    if (saved["autopilot"].asBoolean()) { start(saved); return; }
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT,"aurexa-vault-tidy.llsd");
    if (path.empty() || path=="aurexa-vault-tidy.llsd") return;
    auto main=LL::WorkQueue::getInstance("mainloop");
    auto worker=LL::WorkQueue::getInstance("General");
    if (main && worker)
        main->postTo(worker,[path]{return RPInventory::readTidyJournal(path);},[start,saved](const LLSD& file)
        {
            if (file["revision"].asReal()>saved["revision"].asReal()) start(file);
        });
}

bool LLFloaterAurexaRPInventory::showFromClassic(LLFloater& classic)
{
    if (!available()) return false;
    auto* vault = dynamic_cast<LLFloaterAurexaRPInventory*>(LLFloaterReg::showInstance(vaultName));
    if (!vault || !vault->getVisible()) return false;
    vault->mClassic = classic.getHandle();
    classic.setVisible(false);
    return true;
}

bool LLFloaterAurexaRPInventory::postBuild()
{
    mSession=std::make_unique<Session>(*this);
    auto* cards=getChild<VaultCards>("cards");
    auto* tree=getChild<VaultCards>("folder_tree");
    tree->setTree();
    auto button=[this](const char* name,auto callback)
    {
        getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*,const LLSD&){callback();});
    };
    auto changed=[this,cards]()
    {
        cards->resetScroll();
        clearSelection();
        mSession->queryChanged();
    };
    getChild<LLLineEditor>("search")->setKeystrokeCallback([](LLLineEditor*,void* data)
    {
        auto* self=static_cast<LLFloaterAurexaRPInventory*>(data);
        self->getChild<VaultCards>("cards")->resetScroll();
        self->clearSelection();
        self->mSession->searchChanged();
    },this);
    for (const auto* name : {"type_filter","perm_filter","sort"})
    {
        auto* control=getChild<LLComboBox>(name);
        control->setCurrentByIndex(0);
        control->setCommitCallback([changed](LLUICtrl*,const LLSD&){changed();});
    }
    button("sort_direction",changed);
    button("date_filter",changed);
    const auto prefix=[this](const char* value)
    {
        auto* editor=getChild<LLLineEditor>("search");
        auto search=editor->getText();
        if (!search.empty() && search.back()!=' ') search+=" ";
        editor->setText(search+value);
        editor->setFocus(true);
        editor->setCursorToEnd();
    };
    button("creator_filter",[prefix]{prefix("creator:");});
    button("tag_filter",[prefix]{prefix("tag:");});
    button("tags_rail",[prefix]{prefix("tag:");});
    button("creators_rail",[prefix]{prefix("creator:");});
    auto* collections=getChild<LLComboBox>("collections");
    collections->setCurrentByIndex(0);
    collections->setCommitCallback([this,collections](LLUICtrl*,const LLSD& value)
    {
        const auto selected=value.asInteger();
        if (selected>=11 && selected<=14) mSession->smart(static_cast<RPInventory::SmartView>(selected-10));
        else if (selected==4 || selected==5) mSession->destination(static_cast<RPInventory::Collection>(selected));
        collections->setCurrentByIndex(0);
    });
    auto* facets=getChild<LLScrollListCtrl>("smart_facets");
    facets->setCommitOnSelectionChange(true);
    facets->setCommitCallback([this](LLUICtrl*,const LLSD& value){mSession->selectFacet(value.asString());});
    button("facet_previous",[this]{mSession->pageFacets(false);});
    button("facet_next",[this]{mSession->pageFacets(true);});
    getChild<LLUICtrl>("group_variants")->setCommitCallback([this](LLUICtrl*,const LLSD& value){mSession->setCollapse(value.asBoolean());});
    getChild<LLUICtrl>("rail_width")->setCommitCallback([this](LLUICtrl*,const LLSD& value){mSession->setRail(value.asInteger());});
    button("smart_tidy",[this]{mSession->openTidy();});
    button("tidy_folder",[this]{mSession->openTidy(mSession->currentFolder());});
    button("tag_folder",[this]{mSession->openTidy(mSession->currentFolder(),true);});
    button("tidy_close",[this]{mSession->closeTidy();});
    button("tidy_preview",[this]{mSession->beginReview(false);});
    button("tidy_autorun",[this]{mSession->requestAutorun();});
    button("tidy_autorun_review",[this]{mSession->requestAutorun();});
    button("tidy_stop_autorun",[this]{mSession->stopAutorun();});
    getChild<LLComboBox>("tidy_mode")->setCommitCallback([this](LLUICtrl*,const LLSD&){mSession->present();});
    button("tidy_quick",[this]{mSession->beginReview(true);});
    button("tidy_cleanup",[this]{mSession->cleanup();});
    button("tidy_group_approve",[this]{mSession->approve(false);});
    button("tidy_group_skip",[this]{mSession->approve(true);});
    button("tidy_group_change",[this]{mSession->chooseTarget(false);});
    button("tidy_group_details",[this]{mSession->toggleDetails();});
    button("tidy_group_auto",[this]{mSession->useSaved();});
    button("tidy_show_filed",[this]{mSession->showFiledFolder();});
    button("tidy_refresh_review",[this]{mSession->refreshReview();});
    button("tidy_history",[this]{mSession->history(false);});
    button("tidy_rules",[this]{mSession->history(true);});
    button("tidy_patterns",[this]
    {
        getChild<LLPanel>("overflow_panel")->setVisible(false);
        mSession->editPatterns();
    });
    button("tidy_rule_pause",[this]{mSession->editRule(false,true);});
    button("tidy_rule_edit",[this]{mSession->editRule(false,false);});
    button("tidy_rule_add",[this]{mSession->editRule(true,false);});
    button("tidy_rule_export",[this]{mSession->transferRules(false);});
    button("tidy_rule_import",[this]{mSession->transferRules(true);});
    getChild<LLUICtrl>("tidy_autopilot")->setCommitCallback([this](LLUICtrl*,const LLSD& value)
    {
        mSession->setAutopilot(value.asBoolean());
    });
    button("tidy_undo",[this]
    {
        auto* rows=getChild<LLScrollListCtrl>("tidy_rows");
        if (rows->getFirstSelected()) mSession->undo(rows->getValue().asInteger());
    });
    button("view_all_variants",[this]
    {
        if (!mExpandedProduct.empty()) mSession->showProduct(mExpandedProduct);
    });
    button("wear_folder",[this]
    {
        const auto folder=mSession->currentFolder();
        if (folder.isNull() || !gInventory.isCategoryComplete(folder)) return;
        LLInventoryModel::cat_array_t* folders=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        gInventory.getDirectDescendentsOf(folder,folders,items);
        if (!items) return;
        uuid_vec_t wearables;
        std::unordered_set<int> slots;
        for (const auto& item : *items)
        {
            if (!item || !item->isFinished() || item->getInventoryType()!=LLInventoryType::IT_WEARABLE) continue;
            const auto slot=item->getWearableType();
            if (!slots.insert(slot).second)
            {
                mOperationStatus="Several variants share a wearable slot. Choose the pieces you want to wear.";
                setIndexStatus(mMatches,mIndexed,mIndexLoading);
                return;
            }
            wearables.push_back(item->getUUID());
        }
        if (wearables.empty()) return;
        const auto owner=gAgent.getID();
        LLNotificationsUtil::add("AurexaVaultWearFolder",LLSD().with("COUNT",S32(wearables.size())),LLSD(),
            [wearables=std::move(wearables),owner,folder](const LLSD& notification,const LLSD& response)
            {
                if (LLNotificationsUtil::getSelectedOption(notification,response)!=0 || gAgent.getID()!=owner) return;
                for (const auto& id : wearables)
                {
                    const auto* item=gInventory.getItem(id);
                    if (!item || item->getParentUUID()!=folder) return;
                }
                LLAppearanceMgr::instance().wearItemsOnAvatar(wearables,true,false);
            });
    });
    getChild<LLComboBox>("variant_picker")->setCommitCallback([this,cards](LLUICtrl*,const LLSD& value)
    {
        const auto id=value.asUUID();
        if (id.isNull() || !gInventory.getItem(id)) return;
        mSelection={id};
        mAnchor=id;
        cards->setSelection(mSelection);
        refreshDetails(id);
        setIndexStatus(mMatches,mIndexed,mIndexLoading);
    });
    getChild<LLComboBox>("browse_mode")->setCommitCallback([this](LLUICtrl*,const LLSD& value)
    {
        mSession->setMode(static_cast<RPInventory::Mode>(llclamp(value.asInteger(),0,2)));
    });
    button("flow_all",[this]{mSession->expandFlow();});
    button("back",[this]{mSession->back(false);});
    button("forward",[this]{mSession->back(true);});
    button("up",[this]{mSession->up();});
    for (size_t i=0;i<3;++i)
        button(("crumb"+std::to_string(i)).c_str(),[this,i]{mSession->openCrumb(i);});
    button("recent",[this]{mSession->destination(RPInventory::Collection::Recent);});
    button("favorites",[this]{mSession->destination(RPInventory::Collection::Favorites);});
    button("inbox",[this]{mSession->destination(RPInventory::Collection::Inbox);});
    button("inbox_read",[this]
    {
        getChild<LLPanel>("overflow_panel")->setVisible(false);
        mSession->acknowledgeInbox();
    });
    button("backlog",[this]
    {
        getChild<LLPanel>("overflow_panel")->setVisible(false);
        mSession->destination(RPInventory::Collection::Inbox);
        mSession->openTidy();
    });

    tree->onClick([this](const VaultCards::Hit& hit,MASK,bool)
    {
        if (hit.kind!=VaultCards::Kind::Folder) return;
        if (hit.chevron) mSession->toggleFolder(hit.id);
        else if (mSession->pickTarget(hit.id)) return;
        else if (mPickingMove) requestMove(hit.id,false);
        else mSession->openFolder(hit.id);
    });
    cards->onClick([this,cards](const VaultCards::Hit& hit,MASK mask,bool activate)
    {
        getChild<LLPanel>("view_panel")->setVisible(false);
        getChild<LLPanel>("overflow_panel")->setVisible(false);
        getChild<LLPanel>("item_menu")->setVisible(false);
        if (hit.kind==VaultCards::Kind::Folder)
        {
            if (mPickingMove) requestMove(hit.id,false);
            else if (activate)
            {
                if (!RPInventory::activateItem(hit.id, mask)) mSession->openFolder(hit.id);
            }
            else
            {
                clearSelection();
                cards->select(hit.id);
            }
            return;
        }
        if (hit.kind==VaultCards::Kind::Section)
        {
            if (hit.chevron || activate) mSession->toggleFlow(hit.id);
            return;
        }
        if (hit.kind==VaultCards::Kind::Variants || hit.kind==VaultCards::Kind::Variant)
        {
            const auto result=cards->results();
            if (result && hit.index<result->items.size())
                showVariants(result->items[hit.index],hit.kind==VaultCards::Kind::Variant?hit.id:LLUUID::null);
            return;
        }
        if (hit.kind!=VaultCards::Kind::Item || !gInventory.getItem(hit.id))
        {
            clearSelection();
            return;
        }
        if (activate && !mPickingMove && RPInventory::activateItem(hit.id, mask, selection())) return;
        if ((mask & MASK_SHIFT) && mAnchor.notNull())
        {
            const auto result=cards->results();
            const auto anchor=std::find(result->items.begin(),result->items.end(),mAnchor);
            if (anchor!=result->items.end())
            {
                if (!(mask & MASK_CONTROL)) mSelection.clear();
                const size_t offset=std::distance(result->items.begin(),anchor);
                const auto last=std::max(offset,hit.index);
                for (size_t i=std::min(offset,hit.index);i<=last && mSelection.size()<500;++i)
                    mSelection.insert(result->items[i]);
            }
        }
        else if (mask & MASK_CONTROL)
        {
            if (!mSelection.erase(hit.id) && mSelection.size()<500) mSelection.insert(hit.id);
            mAnchor=hit.id;
        }
        else
        {
            if (!mSelection.count(hit.id)) mSelection={hit.id};
            mAnchor=hit.id;
        }
        getChild<LLComboBox>("variant_picker")->setVisible(false);
        getChild<LLButton>("view_all_variants")->setVisible(false);
        if (mSelection.empty() && !(mask & MASK_CONTROL)) mSelection.insert(hit.id);
        cards->setSelection(mSelection);
        refreshDetails(mSelection.count(hit.id)?hit.id:(mSelection.empty()?LLUUID::null:*mSelection.begin()));
        setIndexStatus(mMatches,mIndexed,mIndexLoading);
    });
    cards->onMarquee([this,cards](const std::vector<LLUUID>& ids,MASK mask)
    {
        if (!(mask & (MASK_CONTROL | MASK_SHIFT))) mSelection.clear();
        for (const auto& id : ids)
        {
            if (mSelection.size()>=500) break;
            if (gInventory.getItem(id)) mSelection.insert(id);
        }
        mAnchor=mSelection.empty()?LLUUID::null:*mSelection.begin();
        cards->setSelection(mSelection);
        refreshDetails(mAnchor);
        setIndexStatus(mMatches,mIndexed,mIndexLoading);
    });
    cards->onContext([this,cards](const VaultCards::Hit& hit)
    {
        if (hit.kind!=VaultCards::Kind::Item) return;
        if (!mSelection.count(hit.id)) mSelection={hit.id};
        mAnchor=hit.id;
        cards->setSelection(mSelection);
        refreshDetails(hit.id);
        setIndexStatus(mMatches,mIndexed,mIndexLoading);
        getChild<LLPanel>("item_menu")->setVisible(true);
    });
    cards->onDrop([this,cards,tree](S32 x,S32 y)
    {
        for (auto* target : {tree,cards})
        {
            S32 localX,localY;
            target->screenPointToLocal(x,y,&localX,&localY);
            if (!target->pointInView(localX,localY)) continue;
            const auto hit=target->at(localX,localY);
            if (hit.kind==VaultCards::Kind::Folder || hit.kind==VaultCards::Kind::Section)
                requestMove(hit.id,false);
            return;
        }
    });
    const bool outfit_tools = gSavedSettings.getBOOL("AeloOutfitDragTools");
    getChildView("edit_outfit")->setVisible(outfit_tools);
    button("edit_outfit",[] {
        LLFloaterSidePanelContainer::showPanel("appearance", LLSD().with("type", "edit_outfit"));
    });
    if (outfit_tools)
        cards->onInventoryDrag([this] {
            const auto root = gInventory.getRootFolderID();
            const auto trash = gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
            uuid_vec_t ids;
            std::vector<EDragAndDropType> types;
            for (const auto& id : mSelection)
            {
                const auto* item = gInventory.getItem(id);
                if (!item || !gInventory.isObjectDescendentOf(id, root) ||
                    (trash.notNull() && gInventory.isObjectDescendentOf(id, trash))) return;
                EDragAndDropType type;
                switch (item->getType())
                {
                case LLAssetType::AT_CLOTHING: type = DAD_CLOTHING; break;
                case LLAssetType::AT_BODYPART: type = DAD_BODYPART; break;
                case LLAssetType::AT_OBJECT: type = DAD_OBJECT; break;
                default:
                    getChild<LLTextBox>("status")->setText(LLStringExplicit("Select clothing, a body part, or an attachment to drag."));
                    return;
                }
                ids.push_back(id);
                types.push_back(item->getIsLinkType() ? DAD_LINK : type);
            }
            if (!ids.empty())
                LLToolDragAndDrop::instance().beginMultiDrag(types, ids, LLToolDragAndDrop::SOURCE_AGENT);
        });

    const auto togglePanel=[this](const char* name,const char* other)
    {
        auto* panel=getChild<LLPanel>(name);
        getChild<LLPanel>(other)->setVisible(false);
        panel->setVisible(!panel->getVisible());
    };
    button("view_options",[togglePanel]{togglePanel("view_panel","overflow_panel");});
    button("overflow",[togglePanel]{togglePanel("overflow_panel","view_panel");});
    button("drawer_toggle",[this]{setDrawer(!mDrawerVisible);mSession->saveState();});
    const auto setView=[this,cards](int mode)
    {
        cards->setList(mode==1);
        getChild<LLButton>("grid_view")->setToggleState(mode==0);
        getChild<LLButton>("list_view")->setToggleState(mode==1);
        getChild<LLButton>("large_view")->setToggleState(mode==2);
        auto* size=getChild<LLComboBox>("size");
        if (mode==2) size->setCurrentByIndex(3);
        else if (size->getCurrentIndex()==3) size->setCurrentByIndex(1);
        cards->setSize(size->getValue().asInteger());
    };
    button("grid_view",[setView]{setView(0);});
    button("list_view",[setView]{setView(1);});
    button("large_view",[setView]{setView(2);});
    auto* size=getChild<LLComboBox>("size");
    size->setCurrentByIndex(1);
    size->setCommitCallback([cards](LLUICtrl*,const LLSD& value){cards->setSize(value.asInteger());});
    auto* density=getChild<LLComboBox>("density");
    density->setCurrentByIndex(0);
    density->setCommitCallback([cards](LLUICtrl*,const LLSD& value){cards->setSpacing(value.asInteger());});
    setView(0);
    cards->setSpacing(density->getValue().asInteger());
    button("classic",[this]
    {
        getChild<LLPanel>("overflow_panel")->setVisible(false);
        auto* classic=mClassic.get();
        if (classic) classic->setVisibleAndFrontmost(true);
        else classic=LLFloaterReg::showInstance("aurexa_inventory");
        if (classic && classic->getVisible()) closeFloater();
    });
    button("show_folder",[this,cards]
    {
        const auto id=mSelected;
        if (const auto* item=gInventory.getItem(id))
        {
            mSession->openFolder(item->getParentUUID());
            mAnchor=id;
            mSelection={id};
            cards->setSelection(mSelection);
            cards->requestReveal(id);
            refreshDetails(id);
        }
    });
    const auto action=[&](const char* name,auto callback)
    {
        button(name,callback);
        button(("context_"+std::string(name)).c_str(),[this,callback]
        {
            getChild<LLPanel>("item_menu")->setVisible(false);
            callback();
        });
    };
    button("context_eat",[this]
    {
        getChild<LLPanel>("item_menu")->setVisible(false);
        AurexaRPFood::eatItem(mSelected);
    });
    action("wear",[this]{wearSelection(false);});
    action("add_wear",[this]{wearSelection(true);});
    action("favorite",[this]{mSession->toggleFavorite();});
    action("rename",[this]{renameSelection();});
    action("tag",[this]{editTags();});
    action("properties",[this]{if (mSelection.size()==1) show_item_profile(mSelected);});
    action("copy_link",[this]
    {
        if (mSelection.size()!=1 || !gInventory.getItem(mSelected)) return;
        const auto link=utf8str_to_wstring("secondlife:///app/inventory/"+mSelected.asString()+"/select");
        LLClipboard::instance().copyToClipboard(link,0,static_cast<S32>(link.size()));
    });
    action("move",[this]
    {
        if (mSelection.empty() || !mBatch.moves.empty()) return;
        mPickingMove=true;
        mOperationStatus="Choose a destination in the folder tree · Esc to cancel";
        setIndexStatus(mMatches,mIndexed,mIndexLoading);
    });
    action("trash",[this]{requestMove(gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH),true);});
    button("review_cancel",[this]
    {
        mReview={};
            getChild<LLPanel>("review")->setVisible(false);
        setIndexStatus(mMatches,mIndexed,mIndexLoading);
    });
    button("review_confirm",[this]
    {
        getChild<LLPanel>("review")->setVisible(false);
        auto plan=std::move(mReview);
        mReview={};
        startBatch(std::move(plan),false);
    });
    button("undo",[this]
    {
        mSession->undo();
    });
    mReady=true;
    mCompactLayouts=gSavedSettings.getBOOL("AurexaCompactWindows");
    if (mCompactLayouts)
    {
        setResizeLimits(740, 624);
        reshape(1000, 670);
    }
    setDrawer(true);
    clearSelection();
    return true;
}

void LLFloaterAurexaRPInventory::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    fitToolbar();
    if (available()) mSession->open();
    else setVisible(false);
}

void LLFloaterAurexaRPInventory::onClose(bool appQuitting)
{
    if (!mBatch.moves.empty() && (!mUndoing || appQuitting))
    {
        mBatch={};
        mSession->recordMoves(false);
        mOperationStatus="Stopped sorting. Changes already made can be undone.";
    }
    mReview={};
    mCreatingFolder=false;
    ++mFolderRequest;
    mPickingMove=false;
    mSession->closeTidy();
    for (const auto* name : {"review","view_panel","overflow_panel","item_menu"})
        getChild<LLPanel>(name)->setVisible(false);
    mSession->saveState();
    if (appQuitting) mSession->flushOnClose();
    LLFloater::onClose(appQuitting);
}

bool LLFloaterAurexaRPInventory::handleKeyHere(KEY key,MASK mask)
{
    if (mask==MASK_ALT)
    {
        if (key==KEY_LEFT || key==KEY_RIGHT) {mSession->back(key==KEY_RIGHT);return true;}
        if (key==KEY_UP) {mSession->up();return true;}
    }
    if (key==KEY_BACKSPACE && mask==MASK_NONE && !getChild<LLLineEditor>("search")->hasFocus())
    {
        mSession->back(false);
        return true;
    }
    if (key==KEY_ESCAPE && mask==MASK_NONE)
    {
        if (getChild<LLPanel>("tidy_panel")->getVisible())
        {
            mSession->closeTidy();
            return true;
        }
        for (const auto* name : {"review","item_menu","view_panel","overflow_panel"})
        {
            auto* panel=getChild<LLPanel>(name);
            if (!panel->getVisible()) continue;
            panel->setVisible(false);
            mReview={};
                    setIndexStatus(mMatches,mIndexed,mIndexLoading);
            return true;
        }
        if (mPickingMove)
        {
            mPickingMove=false;
            mOperationStatus.clear();
            setIndexStatus(mMatches,mIndexed,mIndexLoading);
            return true;
        }
    }
    return LLFloater::handleKeyHere(key,mask);
}

void LLFloaterAurexaRPInventory::reshape(S32 width,S32 height,bool calledFromParent)
{
    LLFloater::reshape(width,height,calledFromParent);
    if (!mReady) return;
    if (mCompactLayouts) layoutCompactControls();
    setDrawer(mDrawerVisible);
}

void LLFloaterAurexaRPInventory::layoutCompactControls()
{
    const S32 width = getRect().getWidth();
    const S32 first_crumb = 121;
    const S32 crumbs_right = getChild<LLButton>("view_options")->getRect().mLeft - 8;
    const S32 gap = 5;
    const S32 crumb_width = llclamp((crumbs_right - first_crumb - 2 * gap) / 3, 1, 120);
    for (S32 i = 0; i < 3; ++i)
    {
        auto* crumb = getChild<LLButton>("crumb" + std::to_string(i));
        const LLRect rect = crumb->getRect();
        crumb->setShape(LLRect(first_crumb + i * (crumb_width + gap), rect.mTop,
            first_crumb + i * (crumb_width + gap) + crumb_width, rect.mBottom));
    }

    // Keep the confirmation and Tidy actions within reach even with a wide folder rail.
    const S32 content_left = getChild<LLView>("cards")->getRect().mLeft;
    const S32 overlay_left = width < 960 ? 16 : content_left;
    for (const auto* name : {"review", "tidy_panel"})
    {
        auto* panel = getChild<LLPanel>(name);
        const LLRect rect = panel->getRect();
        panel->setShape(LLRect(overlay_left, rect.mTop, width - 18, rect.mBottom));
    }
}

void LLFloaterAurexaRPInventory::setDrawer(bool visible)
{
    mDrawerVisible=visible;
    auto* drawer=getChild<LLPanel>("drawer");
    drawer->setVisible(visible);
    auto* cards=getChild<VaultCards>("cards");
    const auto rect=cards->getRect();
    const S32 right=visible?drawer->getRect().mLeft-16:getRect().getWidth()-18;
    cards->reshape(llmax(1,right-rect.mLeft),rect.getHeight());
    auto* facets=getChild<LLScrollListCtrl>("smart_facets");
    facets->reshape(llmax(1,right-rect.mLeft),facets->getRect().getHeight());
    auto* pages=getChild<LLPanel>("facet_pages");
    pages->reshape(llmax(1,right-rect.mLeft),pages->getRect().getHeight());
}

void LLFloaterAurexaRPInventory::resizeRail(S32 width)
{
    auto* rail=getChild<LLPanel>("rail");
    const S32 delta=width-rail->getRect().getWidth();
    if (!delta) return;
    for (const auto* name : {"rail","favorites","recent","inbox","folder_tree","collections","tidy_progress"})
    {
        auto* view=getChild<LLView>(name);
        view->reshape(view->getRect().getWidth()+delta,view->getRect().getHeight());
    }
    auto shift = [this, delta](const char* name)
    {
        auto* view=getChild<LLView>(name);
        view->translate(delta,0);
        view->reshape(view->getRect().getWidth()-delta,view->getRect().getHeight());
    };
    for (const auto* name : {"cards", "smart_facets", "facet_pages", "search"}) shift(name);
    if (mCompactLayouts) layoutCompactControls();
    else
    {
        shift("review");
        shift("tidy_panel");
    }
    setDrawer(mDrawerVisible);
}

void LLFloaterAurexaRPInventory::showVariants(const LLUUID& representative,const LLUUID& selected)
{
    const auto result=getChild<VaultCards>("cards")->results();
    if (!result) return;
    const auto product=result->products.find(representative);
    if (product==result->products.end()) return;
    clearSelection();
    mExpandedProduct=product->second.key;
    if (!mDrawerVisible) setDrawer(true);
    auto* picker=getChild<LLComboBox>("variant_picker");
    picker->removeall();
    picker->add("Variants ("+std::to_string(product->second.count)+")",LLSD());
    size_t count=0;
    for (const auto& [id,label] : product->second.variants)
    {
        if (count++==120) break;
        if (const auto* item=gInventory.getItem(id)) picker->add(label+" · "+item->getName(),id);
    }
    picker->setCurrentByIndex(0);
    picker->setVisible(true);
    getChild<LLButton>("view_all_variants")->setVisible(true);
    if (selected.notNull() && gInventory.getItem(selected))
    {
        mSelection={selected};
        mAnchor=selected;
        getChild<VaultCards>("cards")->setSelection(mSelection);
        picker->setValue(selected);
        refreshDetails(selected);
        getChild<VaultCards>("cards")->select(representative);
    }
    else
    {
        getChild<LLTextBox>("drawer_title")->setText(std::string("PRODUCT"));
        getChild<LLTextBox>("item_name")->setText(product->second.name);
        getChild<LLTextBox>("item_creator")->setText(product->second.brand);
        getChild<VaultPreview>("item_image")->select(representative);
    }
    setIndexStatus(mMatches,mIndexed,mIndexLoading);
}

void LLFloaterAurexaRPInventory::fitToolbar()
{
    if (!gFloaterView) return;
    if (RPTopBar::presented())
    {
        const S32 bottom = RPTopBar::actionHeight();
        const S32 space = gFloaterView->getRect().getHeight() - bottom - 12;
        if (space >= getMinHeight() && getRect().getHeight() > space)
            reshape(getRect().getWidth(), space);
        gFloaterView->adjustToFitScreen(this, false, true);
        if (space >= getMinHeight() && getRect().mBottom < bottom)
            setOrigin(getRect().mLeft, bottom);
        return;
    }
    if (gToolBarView)
    {
        const auto* toolbar=gToolBarView->getBottomToolbar();
        if (toolbar && toolbar->getVisible())
        {
            LLRect available,bar;
            gFloaterView->localRectToScreen(gFloaterView->getLocalRect(),&available);
            toolbar->localRectToScreen(toolbar->getLocalRect(),&bar);
            const S32 space=available.mTop-llmax(available.mBottom,bar.mTop)-12;
            if (space>=getMinHeight() && getRect().getHeight()>space) reshape(getRect().getWidth(),space);
        }
    }
    gFloaterView->adjustToFitScreen(this,false,true);
}

std::vector<LLUUID> LLFloaterAurexaRPInventory::selection() const
{
    std::vector<LLUUID> ids(mSelection.begin(),mSelection.end());
    std::sort(ids.begin(),ids.end());
    return ids;
}

void LLFloaterAurexaRPInventory::clearSelection()
{
    mSelection.clear();
    mAnchor.setNull();
    mExpandedProduct.clear();
    getChild<LLComboBox>("variant_picker")->setVisible(false);
    getChild<LLButton>("view_all_variants")->setVisible(false);
    getChild<VaultCards>("cards")->setSelection(mSelection);
    getChild<LLPanel>("item_menu")->setVisible(false);
    refreshDetails(LLUUID::null);
    setIndexStatus(mMatches,mIndexed,mIndexLoading);
}

void LLFloaterAurexaRPInventory::setIndexStatus(size_t matches,size_t indexed,bool loading)
{
    mMatches=matches;
    mIndexed=indexed;
    mIndexLoading=loading;
    auto* status=getChild<LLTextBox>("status");
    if (!mOperationStatus.empty()) status->setText(mOperationStatus);
    else status->setText(llformat("%u items  ·  %u selected  ·  %s %u",
        static_cast<U32>(matches),static_cast<U32>(mSelection.size()),loading?"Indexing":"Indexed",static_cast<U32>(indexed)));
    const bool idle=mBatch.moves.empty() && !mCreatingFolder && mReview.moves.empty();
    getChild<LLButton>("undo")->setVisible(false);
    for (const auto* name : {"move","trash","copy_link"})
        getChild<LLButton>(name)->setVisible(!mSelection.empty());
    getChild<LLButton>("move")->setEnabled(idle && !mSelection.empty());
    getChild<LLButton>("trash")->setEnabled(idle && !mSelection.empty());
    getChild<LLButton>("copy_link")->setEnabled(mSelection.size()==1);
}

void LLFloaterAurexaRPInventory::wearSelection(bool add)
{
    auto ids=selection();
    std::erase_if(ids,[](const LLUUID& id)
    {
        const auto* item=gInventory.getItem(id);
        return !item || !item->isFinished() || (item->getType()!=LLAssetType::AT_OBJECT
            && item->getType()!=LLAssetType::AT_BODYPART && item->getType()!=LLAssetType::AT_CLOTHING);
    });
    if (!ids.empty()) LLAppearanceMgr::instance().wearItemsOnAvatar(ids,true,!add);
}

void LLFloaterAurexaRPInventory::requestMove(const LLUUID& folder,bool trash)
{
    if (!mBatch.moves.empty() || mCreatingFolder || mSession->autorunActive()) return;
    mPickingMove=false;
    mOperationStatus.clear();
    reviewMove(RPInventory::planMove(selection(),folder,trash));
}

void LLFloaterAurexaRPInventory::reviewMove(RPInventory::MovePlan plan)
{
    mReview=std::move(plan);
    if (mReview.moves.empty())
    {
            getChild<LLPanel>("review")->setVisible(false);
        mOperationStatus="No eligible changes for this destination.";
        setIndexStatus(mMatches,mIndexed,mIndexLoading);
        return;
    }
    auto* list=getChild<LLScrollListCtrl>("review_items");
    list->clearRows();
    for (const auto& move : mReview.moves)
    {
        const auto* item=gInventory.getItem(move.item);
        LLSD row;
        row["value"]=move.item;
        row["columns"].append(LLSD().with("column","name").with("value",item?item->getName():std::string("Unavailable")));
        row["columns"].append(LLSD().with("column","from").with("value",pathLabel(move.from)));
        row["columns"].append(LLSD().with("column","to").with("value",pathLabel(move.to)));
        list->addElement(row);
    }
    getChild<LLTextBox>("review_title")->setText(llformat("%s %u items · %u skipped\nReview the changes before confirming.",
        mReview.trash?"Move to Trash":"Move",static_cast<U32>(mReview.moves.size()),static_cast<U32>(mReview.skipped)));
    getChild<LLPanel>("review")->setVisible(true);
    setIndexStatus(mMatches,mIndexed,mIndexLoading);
}

void LLFloaterAurexaRPInventory::startBatch(RPInventory::MovePlan plan,bool undo)
{
    if (plan.moves.empty() || !mBatch.moves.empty()) return;
    mBatch=std::move(plan);
    mBatchDestination=undo?std::string():pathLabel(mBatch.moves.front().to);
    if (!undo) mLastBatch={mBatch.owner,mBatch.root,{},0,mBatch.trash};
    else mLastBatch={};
    mUndoing=undo;
    mNextMove=mMoved=mAlreadyThere=0;
    mSkipped=mBatch.skipped;
    mNextBatchAt=0.;
    mOperationStatus=undo?"Undoing moves…":"Moving items…";
    setIndexStatus(mMatches,mIndexed,mIndexLoading);
}

void LLFloaterAurexaRPInventory::tickBatch()
{
    const auto now=LLFrameTimer::getTotalSeconds();
    if (mBatch.moves.empty() || now<mNextBatchAt) return;
    mNextBatchAt=now+.05;
    auto limit=std::min<size_t>(5,mBatch.moves.size()-mNextMove);
    std::string problem;
    if (!gAgent.getRegion() || !gInventory.isInventoryUsable())
        problem="Inventory connection interrupted.";
    else if (!mUndoing && pathLabel(mBatch.moves.front().to)!=mBatchDestination)
        problem="The destination changed. Review the folder before retrying.";
    if (!problem.empty())
    {
        mSkipped+=mBatch.moves.size()-mNextMove;
        mNextMove=mBatch.moves.size();
        limit=0;
    }
    if (limit && mBatch.trash && !mUndoing && !RPInventory::trashCapacity(limit))
    {
        if (limit>1 && RPInventory::trashCapacity(1)) limit=1;
        else
        {
            problem="Trash is full or still loading.";
            mSkipped+=mBatch.moves.size()-mNextMove;
            mNextMove=mBatch.moves.size();
            limit=0;
        }
    }
    for (size_t i=0;i<limit && mNextMove<mBatch.moves.size();++i,++mNextMove)
    {
        const auto& move=mBatch.moves[mNextMove];
        if (!mUndoing && !mBatch.trash && !move.category)
            if (const auto* item=gInventory.getItem(move.item);item && item->getParentUUID()==move.to)
            {
                ++mAlreadyThere;
                continue;
            }
        if (!RPInventory::applyMove(mBatch,move,mUndoing,true)) {++mSkipped;continue;}
        ++mMoved;
        if (!mUndoing) mLastBatch.moves.push_back(move);
    }
    if (mNextMove<mBatch.moves.size())
    {
        if (!mUndoing && !mLastBatch.moves.empty()) mSession->checkpoint();
        return;
    }
    mBatch={};
    mOperationStatus=llformat("%s %u",mUndoing?"Restored":"Moved",U32(mMoved));
    if (mAlreadyThere) mOperationStatus+=llformat(" · %u already there",U32(mAlreadyThere));
    if (mSkipped) mOperationStatus+=llformat(" · %u skipped",U32(mSkipped));
    if (!problem.empty()) mOperationStatus+=". "+problem;
    else if (mSkipped) mOperationStatus+=". Skipped entries changed or were unavailable.";
    mSession->recordMoves(true);
    setIndexStatus(mMatches,mIndexed,mIndexLoading);
}

void LLFloaterAurexaRPInventory::renameSelection()
{
    const auto* item=mSelection.size()==1?gInventory.getItem(mSelected):nullptr;
    if (!RPInventory::canRename(item)) return;
    const auto id=mSelected;
    const auto owner=gAgent.getID();
    const auto previous=item->getName();
    LLNotificationsUtil::add("AurexaVaultRename",LLSD().with("NAME",previous),LLSD(),
        [id,owner,previous](const LLSD& notification,const LLSD& response)
        {
            if (LLNotificationsUtil::getSelectedOption(notification,response)!=0 || gAgent.getID()!=owner) return;
            const auto* current=gInventory.getItem(id);
            if (!RPInventory::canRename(current) || current->getName()!=previous) return;
            auto name=response["message"].asString();
            LLStringUtil::trim(name);
            if (!name.empty() && name!=previous)
            {
                LLInventoryObject::correctInventoryName(name);
                if (!name.empty()) update_inventory_item(id,LLSD().with("name",name),nullptr);
            }
        });
}

void LLFloaterAurexaRPInventory::editTags()
{
    if (mSelection.empty()) return;
    const auto ids=selection();
    const auto owner=gAgent.getID();
    const auto handle=getHandle();
    const auto old=ids.size()==1?mSession->tags(ids.front()):std::string();
    LLNotificationsUtil::add("AurexaVaultTags",LLSD().with("TAGS",old),LLSD(),
        [ids,owner,handle](const LLSD& notification,const LLSD& response)
        {
            if (LLNotificationsUtil::getSelectedOption(notification,response)!=0 || gAgent.getID()!=owner) return;
            auto* self=dynamic_cast<LLFloaterAurexaRPInventory*>(handle.get());
            if (self) self->mSession->setTags(ids,utf8str_truncate(response["message"].asString(),128));
        });
}

void LLFloaterAurexaRPInventory::refreshDetails(const LLUUID& id)
{
    mSelected=id;
    getChild<VaultCards>("cards")->select(id);
    const bool multi=mSelection.size()>1;
    const auto* item=!multi && id.notNull()?gInventory.getItem(id):nullptr;
    const auto folderId=(!item && !multi && !getChild<LLComboBox>("variant_picker")->getVisible())?mSession->currentFolder():LLUUID::null;
    const auto* folder=folderId.notNull()?gInventory.getCategory(folderId):nullptr;
    const auto result=getChild<VaultCards>("cards")->results();
    if (!item && !multi && getChild<LLComboBox>("variant_picker")->getVisible()) return;
    getChild<LLTextBox>("drawer_title")->setText(folder?std::string("FOLDER SUMMARY"):std::string("DETAILS"));
    getChild<LLTextBox>("item_name")->setText(multi?llformat("%u items selected",static_cast<U32>(mSelection.size()))
        :item?item->getName():std::string("Select an item"));
    getChild<LLTextBox>("item_creator")->setText(item?creatorName(*item):std::string());
    getChild<LLTextBox>("item_permissions")->setText(item?permissions(*item):std::string());
    getChild<LLTextBox>("item_folder")->setText(item?pathLabel(item->getParentUUID()):std::string());
    getChild<LLTextBox>("item_description")->setText(item?item->getDescription():std::string());
    getChild<LLTextBox>("item_date")->setText(item && item->getCreationDate()>0
        ? LLDate(F64(item->getCreationDate())).asString().substr(0,10):std::string());
    getChild<LLTextBox>("item_tags")->setText(item?mSession->tags(id):std::string());
    getChild<VaultPreview>("item_image")->select(item?id:LLUUID::null);
    getChild<LLButton>("favorite")->setLabel(item && mSession->favorite(id)?"Unfavorite":"Favorite");
    const bool actions=multi || item;
    for (const auto* name : {"wear","add_wear","favorite","tag"})
    {
        getChild<LLButton>(name)->setEnabled(actions);
        getChild<LLButton>(name)->setVisible(!folder);
        getChild<LLButton>("context_"+std::string(name))->setEnabled(actions);
    }
    // Labelled food can be eaten from here; greyed out while it rests.
    {
        const auto food=AurexaRP::active()&&item&&!multi?AurexaRPFood::ruleForItem(id):LLSD();
        auto* eat=getChild<LLButton>("context_eat");
        eat->setVisible(food.isMap());
        std::string why;
        eat->setEnabled(food.isMap()&&AurexaRPFood::canEat(food,&why));
        eat->setLabel(food.isMap()?(why.empty()?std::string(food["drink"].asBoolean()?"Drink":"Eat"):
            std::string(food["drink"].asBoolean()?"Drink":"Eat")+" \xC2\xB7 "+utf8str_tolower(why)):std::string("Eat"));
    }
    for (const auto* name : {"properties","rename","copy_link","move","trash"})
    {
        const std::string action=name;
        const bool enabled=action=="rename"?RPInventory::canRename(item):
            (action=="move" || action=="trash")?actions:item!=nullptr;
        getChild<LLButton>("context_"+action)->setEnabled(enabled);
        if (action=="properties" || action=="rename")
        {
            getChild<LLButton>(action)->setEnabled(enabled);
            getChild<LLButton>(action)->setVisible(!folder);
        }
    }
    getChild<LLButton>("show_folder")->setEnabled(item!=nullptr);
    for (const auto* name : {"tidy_folder","wear_folder","tag_folder"}) getChild<LLButton>(name)->setVisible(folder!=nullptr);
    if (folder)
    {
        const auto row=result?std::find_if(result->tree.begin(),result->tree.end(),[&](const auto& r){return r.id==folderId;}):
            std::vector<RPInventory::FolderRow>::const_iterator{};
        const bool found=result && row!=result->tree.end();
        getChild<LLTextBox>("item_name")->setText(found && !row->label.empty()?row->label:folder->getName());
        getChild<LLTextBox>("item_folder")->setText(pathLabel(folderId));
        if (found) getChild<LLTextBox>("item_permissions")->setText(std::to_string(row->count)+" entries");
        if (result && result->latest>0)
            getChild<LLTextBox>("item_date")->setText("Last added "+LLDate(F64(result->latest)).asString().substr(0,10));
    }
}

void LLFloaterAurexaRPInventory::draw()
{
    if (!available())
    {
        closeFloater();
        return;
    }
    LLFloater::draw();
}

