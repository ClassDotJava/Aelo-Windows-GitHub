/** Entitlements come from shop responses; edits are local until saved. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexastickers.h"
#include "llaelohudpack.h"
#include "llaurexaprofiledraw.h"
#include "llaurexastickergrid.h"
#include "llaurexastickerhistory.h"
#include "llaurexathemepalette.h"
#include "lllineeditor.h"
#include "llscrollcontainer.h"
#include "llclipboard.h"
#include "llsdjson.h"
#include "workqueue.h"
#include <algorithm>
#include <array>
#include <set>
#include "llaurexashop.h"
#include "llaurexarp.h"
#include "llagent.h"
#include "llviewercontrol.h"
#include "llviewertexturelist.h"
#include "llframetimer.h"
#include "llfloaterreg.h"
#include "llavataractions.h"
#include "llfocusmgr.h"
#include "lllocalcliprect.h"
#include "llui.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "llspinctrl.h"
#include "llscrolllistctrl.h"
#include "lltextbox.h"
#include "llsdutil.h"
#include "lldir.h"
#include "llrender2dutils.h"
#include <limits>
#include <map>

std::array<LLRect,AurexaStickers::placementLimit> AurexaStickers::bannerZones(const LLRect& banner)
{
 std::array<LLRect,placementLimit> result{};
 constexpr S32 columns=6, gap=6, side=12, top=8, portraitOverlap=28;
 const S32 size=llmin(48,(banner.getWidth()-2*side-(columns-1)*gap)/columns,
                       (banner.getHeight()-portraitOverlap-top-gap)/2);
 if(size<20)return result;
 for(S32 row=0;row<2;++row){
  const S32 upper=banner.mTop-top-row*(size+gap);
  for(S32 col=0;col<columns;++col){
   const S32 left=col<columns/2 ? banner.mLeft+side+col*(size+gap)
      : banner.mRight-side-size-(columns-1-col)*(size+gap);
   result[row*columns+col]=LLRect(left,upper,left+size,upper-size);
  }
 }
 return result;
}

namespace {
using AurexaStickers::placementLimit;
using AurexaStickers::freePlacementLimit;
struct StickerPosition {
 F32 x=0.f,y=0.f;
 S32 size=0;
 F32 rotation=0.f;
};
using StickerPositions=std::array<StickerPosition,freePlacementLimit>;

void fitStickerPositions(std::span<StickerPosition> positions, std::span<const LLRect> zones)
{
 if(zones.empty())return;
 std::array<bool,placementLimit> used{};
 for(auto& sticker:positions){
  const F32 angle=sticker.rotation*DEG_TO_RAD;
  const F32 span=std::abs(std::sin(angle))+std::abs(std::cos(angle));
  F32 nearest=std::numeric_limits<F32>::max();
  S32 bestSize=0;
  size_t best=used.size();
  for(size_t i=0;i<zones.size()&&i<used.size();++i){
   if(used[i])continue;
   const auto& zone=zones[i];
   const S32 fit=llfloor((llmin(zone.getWidth(),zone.getHeight())-4)/span);
   if(fit<16)continue;
   const F32 dx=sticker.x-zone.getCenterX(),dy=sticker.y-zone.getCenterY();
   const F32 distance=dx*dx+dy*dy;
   if(distance>=nearest)continue;
   nearest=distance;best=i;bestSize=fit;
  }
  if(best==used.size())sticker.size=0;
  else{
   used[best]=true;
   sticker.x=F32(zones[best].getCenterX());
   sticker.y=F32(zones[best].getCenterY());
   sticker.size=llmin(sticker.size,bestSize);
  }
 }
}

void fitStickerToProfile(StickerPosition& sticker,const LLRect& box)
{
  if(box.getWidth()<=0||box.getHeight()<=0){sticker.size=0;return;}

  const F32 angle=sticker.rotation*DEG_TO_RAD;
  const F32 span=std::abs(std::sin(angle))+std::abs(std::cos(angle));
  // Fit the rotated illustration, not only its center. Do not rewrite saved
  // normalized coordinates when a profile is resized or shown at another DPI.
  sticker.size=llmin(sticker.size,llfloor(llmin(box.getWidth(),box.getHeight())/span));
  const F32 radius=F32(sticker.size)*span*.5f;
  sticker.x=llclamp(sticker.x,radius,F32(box.getWidth())-radius);
  sticker.y=llclamp(sticker.y,radius,F32(box.getHeight())-radius);

}

StickerPositions stickerPositions(const LLSD& entries,const LLRect& box,std::span<const LLRect> zones)
{
 StickerPositions positions{};
 const auto count=std::min(entries.size(),positions.size());
 for(std::size_t i=0;i<count;++i){
  const auto& row=entries[i];
  positions[i]={F32(llclamp(row["x"].asReal(),0.,1.))*box.getWidth(),
                F32(llclamp(row["y"].asReal(),0.,1.))*box.getHeight(),
                llclamp(row["size"].asInteger(),16,128),F32(llclamp(row["rotation"].asReal(),-180.,180.))};
 }
 fitStickerPositions(std::span(positions).first(count),zones);
 if(zones.empty())for(auto& sticker:std::span(positions).first(count))fitStickerToProfile(sticker,box);
 return positions;
}

std::map<std::string,LLSD> metadata,local;LLSD owned=LLSD::emptyArray(),draft=LLSD::emptyArray(),original=LLSD::emptyArray();
// The shop builds its list in the same turn as registerItems. Recognize
// native listings while the worker reads the bundled atlas definitions.
// Never load image paths, atlas geometry or ownership from this set.
std::set<std::string> pendingNativeIDs;
LLUUID account,session;bool edit=false,busy=false,dragging=false,verified=false;S32 selected=-1,revision=0;U64 generation=0,libraryGeneration=0;F32 offsetX=0,offsetY=0;std::string message="Connect Decoration Shop to load your sticker collection.",pendingItem;
LLHandle<LLView> dragView,profileView;
std::array<LLRect,placementLimit> editorZones;
size_t editorZoneCount=0;
std::array<LLRect,16> editorProtection;
size_t editorProtectionCount=0;
bool shopSupportsLayers=false;
bool modernEditor(){return AurexaStickers::freePlacement()&&shopSupportsLayers;}
S32 editorLimit(){return S32(modernEditor()?freePlacementLimit:placementLimit);}
StickerPositions dragPositions;
std::span<const LLRect> activeEditorZones(){return std::span(editorZones).first(editorZoneCount);}
bool inEditorZone(S32 x,S32 y){
 const auto zones=activeEditorZones();
 return zones.empty()||std::any_of(zones.begin(),zones.end(),[=](const LLRect& zone){return zone.pointInRect(x,y);});
}
AurexaStickerHistory<LLSD> history;std::set<LLUUID> chosen;LLSD dragBefore,ghost;int dragMode=0;F32 dragX=0,dragY=0;
bool chosenRow(const LLSD& row){return chosen.count(row["id"].asUUID())!=0;}
void remember(){history.remember(draft);}
void chooseOnly(S32 index){chosen.clear();selected=index;if(index>=0&&index<draft.size())chosen.insert(draft[index]["id"].asUUID());}
void recent(const std::string& item){LLSD list=LLSD::emptyArray();list.append(item);for(const auto& id:llsd::inArray(gSavedPerAccountSettings.getLLSD("AurexaStickerRecent")))if(id.asString()!=item&&list.size()<16)list.append(id);gSavedPerAccountSettings.setLLSD("AurexaStickerRecent",list);}
bool contains(const LLSD& values,const std::string& id){for(const auto& value:llsd::inArray(values))if(value.asString()==id)return true;return false;}
struct Loaded {LLUIImagePtr image,source;F64 touched=0,stats=0;};std::map<std::string,Loaded> cache;
bool safe(const std::string& id){return !id.empty()&&id.size()<=96&&id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")==std::string::npos;}
bool mine(const std::string& item){for(const auto& v:llsd::inArray(owned))if(v["id"].asString()==item)return true;return false;}
void endDrag(){if(dragging&&gFocusMgr.getMouseCapture()==dragView.get())gFocusMgr.setMouseCapture(nullptr);dragging=false;dragView=LLHandle<LLView>();}
bool current(){return edit&&account==gAgent.getID()&&session==gAgent.getSessionID();}
bool layoutValid(const LLSD& rows){
 if(!rows.isArray()||rows.size()>S32(freePlacementLimit))return false;
 std::array<LLUUID,freePlacementLimit> ids;
 size_t used=0;
 for(const auto& row:llsd::inArray(rows)){
  const auto id=row["id"].asUUID();
  if(!row.isMap()||id.isNull()||std::find(ids.begin(),ids.begin()+used,id)!=ids.begin()+used||!safe(row["item"].asString()))return false;
  ids[used++]=id;
  for(const char* key:{"x","y","size","rotation"}){const auto value=row[key];const double n=value.asReal(),lo=std::string(key)=="size"?16.:std::string(key)=="rotation"?-180.:0.,hi=std::string(key)=="size"?128.:std::string(key)=="rotation"?180.:1.;if((!value.isInteger()&&!value.isReal())||!std::isfinite(n)||n<lo||n>hi)return false;}
  if(row.has("variant")&&(!row["variant"].isInteger()||row["variant"].asInteger()<0||row["variant"].asInteger()>2))return false;
  for(const char* key:{"flip_x","flip_y"})if(row.has(key)&&!row[key].isBoolean())return false;
  if(row.has("layer")&&row["layer"].asString()!="behind"&&row["layer"].asString()!="top")return false;
  if(row.has("opacity")){
   const auto value=row["opacity"]; const F64 opacity=value.asReal();
   if((!value.isReal()&&!value.isInteger())||!std::isfinite(opacity)||opacity<0.||opacity>1.)return false;
  }
 }return true;
}

const LLSD& editableRows(const LLSD& result)
{
 return AurexaStickers::freePlacement()&&result["placements_v2"].isArray()?
     result["placements_v2"]:result["placements"];
}

std::size_t visibleStickerPieces(const LLRect& area,std::span<const LLRect> protection,std::span<LLRect> out)
{
 std::array<LLRect,80> next;
 out[0]=area;
 std::size_t count=1;
 for(const auto& protectedRect:protection){
  std::size_t remaining=0;
  for(const auto& rect:out.first(count)){
   LLRect cut=rect;
   cut.intersectWith(protectedRect);
   if(cut.isEmpty()){if(remaining==next.size())return 0;next[remaining++]=rect;continue;}
   const std::array<LLRect,4> pieces{{
    {rect.mLeft,rect.mTop,cut.mLeft,rect.mBottom},
    {cut.mRight,rect.mTop,rect.mRight,rect.mBottom},
    {cut.mLeft,rect.mTop,cut.mRight,cut.mTop},
    {cut.mLeft,cut.mBottom,cut.mRight,rect.mBottom}}};
   for(const auto& piece:pieces)if(!piece.isEmpty()){
    if(remaining==next.size())return 0;
    next[remaining++]=piece;
   }
  }
  std::copy_n(next.begin(),remaining,out.begin());
  count=remaining;
  if(!count)break;
 }
 return count;
}

}
bool AurexaStickers::freePlacement()
{
 static LLCachedControl<bool> enabled(gSavedSettings,"AeloFreeProfileStickers",true);
 return enabled;
}
void AurexaStickers::registerItems(const LLSD& entries){
 ++libraryGeneration;
 static bool localLoaded=false,pending=false;static LLSD waiting;
 if(!localLoaded)for(const auto& row:llsd::inArray(entries)){
  if(waiting.size()>=2048)break;
  if(row["kind"].asString()!="sticker")continue;
  waiting.append(row);
  const auto id=row["id"].asString();
  if(row["native_sticker"].asBoolean() && !row["custom"].asBoolean() &&
     !id.starts_with("custom_") && safe(id))pendingNativeIDs.insert(id);
 }
 if(!localLoaded&&!pending){
  auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
  if(main&&worker){
   const auto file=gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,"aurexa_stickers.json");
   pending=true;
   if(!main->postTo(worker,[file](){return AurexaRP::readJSON(file);},[](const LLSD& rows){
    pending=false;
    localLoaded=true;
    for(const auto& row:llsd::inArray(rows))if(safe(row["id"].asString())){
     const auto id=row["id"].asString();
     local[id]=row;
     metadata[id]=row;
    }
    pendingNativeIDs.clear();
    const auto saved=waiting;
    waiting=LLSD::emptyArray();
    registerItems(saved);
   }))pending=false;
  }
 }
 for(const auto& row:llsd::inArray(entries)){
  const auto id=row["id"].asString();if(row["kind"].asString()!="sticker"||!safe(id))continue;
  if(local.count(id)){metadata[id]=local[id];metadata[id]["name"]=row["name"];continue;}
  const auto hash=row["asset"].asString();
  const auto collection=row["collection"].asString();
  const bool themed=AeloHudPack::remoteCollection(collection) && id.starts_with(collection+"_sticker_") && row["premium"].asBoolean();
  if((!id.starts_with("custom_")&&!themed)||hash.size()!=64||hash.find_first_not_of("0123456789abcdef")!=std::string::npos)continue;
  const int frames=row["frames"].asInteger();if(frames<1||frames>16||!std::isfinite(row["fps"].asReal())||row["fps"].asReal()<1||row["fps"].asReal()>12)continue;
  if(metadata.size()<2048||metadata.count(id))metadata[id]=row;
 }
}
bool AurexaStickers::isSticker(const std::string& item){return metadata.count(item)!=0 || pendingNativeIDs.count(item)!=0;}
LLUIImagePtr AurexaStickers::image(const std::string& id,bool animate,int variant){
 auto found=metadata.find(id);if(found==metadata.end())return LLUIImagePtr();const auto& item=found->second;const bool native=local.count(id)!=0;const auto key=native?id:AurexaShop::stickerAssetURL(item["asset"].asString());if(key.empty())return LLUIImagePtr();
 auto loaded=cache.find(key);if(loaded==cache.end()){
  if(cache.size()>=64){auto oldest=std::min_element(cache.begin(),cache.end(),[](const auto& a,const auto& b){return a.second.touched<b.second.touched;});cache.erase(oldest);}
  Loaded v;
  if(native){
   v.source=LLUI::getUIImage("AurexaSticker_"+id);
   if(!v.source)return LLUIImagePtr();
   v.image=new LLUIImage(id,v.source->getImage());
  }else{
   auto* texture=LLViewerTextureManager::getFetchedTextureFromUrl(key,FTT_DEFAULT,false,LLGLTexture::BOOST_UI);
   if(!texture)return LLUIImagePtr();
   v.image=new LLUIImage(key,LLPointer<LLTexture>(texture));
  }
  loaded=cache.emplace(key,v).first;
 }
 auto& v=loaded->second;const F64 now=LLFrameTimer::getElapsedSeconds();v.touched=now;const int frames=llclamp(item["frames"].asInteger(),1,16);const int variants=native?llclamp(item["variants"].asInteger(),1,3):1;const int cols=native?item["atlas_cols"].asInteger():(frames==1?1:4),rows=native?item["atlas_rows"].asInteger():(frames==1?1:4);if(cols<1||rows<1)return LLUIImagePtr();
 const bool motion=animate&&gFocusMgr.getAppHasFocus()&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&
  (!item["premium"].asBoolean()||gSavedSettings.getBOOL("AurexaPremiumMotion"));
 const int frame=motion?int(std::fmod(now*llclamp(item["fps"].asReal(),1.,12.),F64(frames))):0;
 // The atlas crop is finalized asynchronously when the local texture loads.
 // Keep that live rectangle separate from the changing cell on the draw image.
 const LLRectf clip=v.source?v.source->getClipRegion():LLRectf(0,1,1,0);
 const int cell=llclamp(variant,0,variants-1)*frames+frame;
 if(cell/cols>=rows || clip.getWidth()<=0.f || clip.getHeight()<=0.f)return LLUIImagePtr();
 const F32 w=clip.getWidth()/cols,h=clip.getHeight()/rows;
 // LLUIImage may have cached zero dimensions before the first decode.
 const auto atlas=v.image->getImage();
 const F32 dx=llmin(w*.125f,.5f/llmax(1,atlas->getWidth(0)));
 const F32 dy=llmin(h*.125f,.5f/llmax(1,atlas->getHeight(0)));
 const LLRectf next(clip.mLeft+(cell%cols)*w+dx,clip.mTop-(cell/cols)*h-dy,
                    clip.mLeft+(cell%cols+1)*w-dx,clip.mTop-(cell/cols+1)*h+dy);
 // Most redraws are between cels. Preserve the display list until the
 // selected cell changes or the deferred source finishes decoding.
 const LLRectf& previous=v.image->getClipRegion();
 if(previous.mLeft!=next.mLeft || previous.mRight!=next.mRight ||
    previous.mBottom!=next.mBottom || previous.mTop!=next.mTop ||
    v.image->getWidth()<=0 || v.image->getHeight()<=0)
  v.image->setClipRegion(next);
 if(now>=v.stats){v.stats=now+.5;if(auto* texture=dynamic_cast<LLViewerFetchedTexture*>(atlas.get()))texture->addTextureStats(F32(cols)*F32(rows)*256.f*256.f);}
 return v.image;
}
LLSD AurexaStickers::items(){return current()?owned:LLSD();}LLSD AurexaStickers::placements(){return current()?draft:LLSD();}LLSD AurexaStickers::selection(){return current()&&selected>=0&&selected<draft.size()?draft[selected]:LLSD();}std::string AurexaStickers::status(){return message;}bool AurexaStickers::editing(){return current();}
bool AurexaStickers::waiting(){return current()&&busy;}bool AurexaStickers::ready(){return current()&&verified;}bool AurexaStickers::unsaved(){return ready()&&!llsd_equals(draft,original);}
void AurexaStickers::open(const std::string& item){LLFloaterReg::showInstance("aurexa_stickers",LLSD(item));LLAvatarActions::showProfile(gAgent.getID());}
void AurexaStickers::begin(const std::string& item){pendingItem=item;load();}
void AurexaStickers::load(){
 account=gAgent.getID();session=gAgent.getSessionID();edit=true;busy=true;verified=false;shopSupportsLayers=false;endDrag();owned=draft=original=LLSD::emptyArray();selected=-1;chosen.clear();history.clear();revision=0;const auto owner=account,token=session;const U64 serial=++generation;message="Loading your sticker collection…";
 AurexaShop::loadStickers([owner,token,serial](LLSD result){if(serial!=generation||gAgent.getID()!=owner||gAgent.getSessionID()!=token)return;busy=false;if(result.has("error")){message=result["error"].asString();return;}if(!layoutValid(editableRows(result))||!result["revision"].isInteger()||result["revision"].asInteger()<0){message="The shop returned an invalid sticker layout. Reload your collection.";return;}if(result["avatar"].asString()!=owner.asString()){message="Reconnect the avatar currently signed in to this viewer.";return;}verified=true;shopSupportsLayers=result["placements_v2"].isArray();owned=result["items"];registerItems(result["catalog"]);registerItems(owned);original=draft=editableRows(result);revision=result["revision"].asInteger();chooseOnly(draft.size()?0:-1);history.clear();message="Drag a thumbnail onto your profile. Ctrl-click placed stickers to select a group; corner and top handles resize and rotate.";if(!pendingItem.empty()){const auto item=pendingItem;pendingItem.clear();add(item);}});
}
void AurexaStickers::save(){if(!current()||busy||!verified)return;busy=true;endDrag();const U64 serial=++generation;const auto owner=account,token=session;message="Saving sticker positions…";AurexaShop::saveStickers(draft,revision,modernEditor(),[owner,token,serial](LLSD result){if(serial!=generation||gAgent.getID()!=owner||gAgent.getSessionID()!=token)return;busy=false;if(result.has("error")){message=result["error"].asString();return;}if(!layoutValid(editableRows(result))||!result["revision"].isInteger()||result["revision"].asInteger()<0){message="The shop returned an invalid sticker layout. Reload your collection.";return;}if(result["avatar"].asString()!=owner.asString()){message="Reconnect the avatar currently signed in to this viewer.";return;}original=draft=editableRows(result);revision=result["revision"].asInteger();message="Sticker layout saved. Other viewers see it when your profile refreshes.";});}
void AurexaStickers::discard(){if(!current()||busy)return;endDrag();draft=original;chooseOnly(draft.size()?0:-1);history.clear();message="Unsaved sticker changes discarded.";}
void AurexaStickers::close(){endDrag();edit=false;verified=false;++generation;owned=draft=original=LLSD::emptyArray();selected=-1;busy=false;chosen.clear();history.clear();ghost=LLSD();profileView=LLHandle<LLView>();editorZoneCount=0;}
void AurexaStickers::add(const std::string& item,int variant){
 if(!current()||busy||!verified||!mine(item)){message="Buy this sticker pack in Decoration Shop or its creator store first.";return;}
 if(draft.size()>=editorLimit()){message="Use at most "+std::to_string(editorLimit())+" profile stickers.";return;}remember();
 LLSD row;row["id"]=LLUUID::generateNewID();row["item"]=item;row["x"]=.75;row["y"]=.72;row["size"]=96;row["rotation"]=0.;row["flip_x"]=row["flip_y"]=false;row["variant"]=llclamp(variant,0,local.count(item)?llmax(0,metadata[item]["variants"].asInteger()-1):0);
 if(modernEditor()){row["layer"]="top";row["opacity"]=1.;}
 draft.append(row);chooseOnly(S32(draft.size())-1);recent(item);message=editorZoneCount?"Sticker added. Drag into a banner spot or adjust it with the size and rotation fields.":"Sticker added. Drag the center to move, corner to resize, or top handle to rotate.";
}
void AurexaStickers::select(S32 index){if(index>=-1&&index<draft.size())chooseOnly(index);}
void AurexaStickers::change(const LLSD& values){
 if(!current()||busy||selected<0||selected>=draft.size())return;remember();const auto before=draft[selected];
 for(S32 i=0;i<draft.size();++i)if(chosenRow(draft[i])){
  auto& row=draft[i];for(const char* key:{"x","y","size","rotation"})if(values.has(key)&&std::isfinite(values[key].asReal())){
   const F64 value=values[key].asReal(),delta=value-before[key].asReal();
   if(std::string(key)=="size")row[key]=std::clamp(row[key].asReal()*value/llmax(16.,before[key].asReal()),16.,128.);
   else row[key]=std::clamp(row[key].asReal()+delta,std::string(key)=="rotation"?-180.:0.,std::string(key)=="rotation"?180.:1.);
  }
  if(modernEditor()) {
   if(values.has("layer")&&(values["layer"].asString()=="behind"||values["layer"].asString()=="top"))row["layer"]=values["layer"];
   if(values.has("opacity")&&std::isfinite(values["opacity"].asReal()))row["opacity"]=llclamp(values["opacity"].asReal(),0.,1.);
  }
  if(values.has("variant"))row["variant"]=llclamp(values["variant"].asInteger(),0,local.count(row["item"].asString())?llmax(0,metadata[row["item"].asString()]["variants"].asInteger()-1):0);
 }
}
void AurexaStickers::remove(){if(!current()||busy||chosen.empty())return;remember();for(S32 i=S32(draft.size())-1;i>=0;--i)if(chosenRow(draft[i]))draft.erase(i);chooseOnly(draft.size()?0:-1);}
void AurexaStickers::layer(int direction){
 if(!current()||busy||chosen.empty())return;remember();
 if(direction>0){for(S32 i=S32(draft.size())-2;i>=0;--i)if(chosenRow(draft[i])&&!chosenRow(draft[i+1])){LLSD row=draft[i];draft[i]=draft[i+1];draft[i+1]=row;}}
 else for(S32 i=1;i<draft.size();++i)if(chosenRow(draft[i])&&!chosenRow(draft[i-1])){LLSD row=draft[i];draft[i]=draft[i-1];draft[i-1]=row;}
 for(S32 i=0;i<draft.size();++i)if(chosenRow(draft[i])){selected=i;break;}
}
LLSD AurexaStickers::library(const std::string& search,const std::string& category){
 LLSD result=LLSD::emptyArray();std::string query=search;LLStringUtil::toLower(query);
 const auto favorites=gSavedPerAccountSettings.getLLSD("AurexaStickerFavorites"),recents=gSavedPerAccountSettings.getLLSD("AurexaStickerRecent");
 for(const auto& pair:metadata){const auto& item=pair.second;std::string name=item["name"].asString();std::string haystack=name+" "+pair.first;LLStringUtil::toLower(haystack);if(!query.empty()&&haystack.find(query)==std::string::npos)continue;
  const bool ownedItem=mine(pair.first),animated=item["frames"].asInteger()>1,custom=pair.first.rfind("custom_",0)==0;
  if((category=="owned"&&!ownedItem)||(category=="locked"&&ownedItem)||(category=="animated"&&!animated)||(category=="static"&&animated)||(category=="creator"&&!custom)||(category=="themes"&&custom)||(category=="favorites"&&!contains(favorites,pair.first))||(category=="recent"&&!contains(recents,pair.first)))continue;
  const S32 variants=llclamp(item["variants"].asInteger(),1,3);for(S32 i=0;i<variants;++i){LLSD row=item;row["id"]=pair.first;row["name"]=name+(variants>1?" · "+std::to_string(i+1):"");row["variant"]=i;row["owned"]=ownedItem;result.append(row);}
 }return result;
}
void AurexaStickers::favorite(const std::string& id){if(!current()||!safe(id))return;const auto old=gSavedPerAccountSettings.getLLSD("AurexaStickerFavorites");LLSD next=LLSD::emptyArray();for(const auto& value:llsd::inArray(old))if(value.asString()!=id&&next.size()<128)next.append(value);if(!contains(old,id))next.append(id);gSavedPerAccountSettings.setLLSD("AurexaStickerFavorites",next);}
void AurexaStickers::undo(){if(current()&&!busy&&history.undo(draft)){endDrag();chooseOnly(draft.size()?0:-1);message="Edit undone.";}}
void AurexaStickers::redo(){if(current()&&!busy&&history.redo(draft)){endDrag();chooseOnly(draft.size()?0:-1);message="Edit restored.";}}
void AurexaStickers::flip(bool horizontal){if(!current()||busy||chosen.empty())return;remember();for(S32 i=0;i<draft.size();++i)if(chosenRow(draft[i])){const char* key=horizontal?"flip_x":"flip_y";draft[i][key]=!draft[i][key].asBoolean();}}
void AurexaStickers::copy(){if(!current()||chosen.empty())return;LLSD payload;payload["format"]="aelo-profile-stickers/1";payload["placements"]=LLSD::emptyArray();for(const auto& row:llsd::inArray(draft))if(chosenRow(row))payload["placements"].append(row);const auto wide=utf8str_to_wstring(boost::json::serialize(LlsdToJson(payload)));LLClipboard::instance().copyToClipboard(wide,0,S32(wide.size()));message="Selected stickers copied.";}
void AurexaStickers::paste(){
 if(!current()||busy||!verified)return;LLWString wide;if(!LLClipboard::instance().pasteFromClipboard(wide)||wide.size()>32768)return;
 boost::system::error_code error;const auto json=boost::json::parse(wstring_to_utf8str(wide),error);if(error){message="Clipboard is not a sticker layout.";return;}const LLSD payload=LlsdFromJson(json),rows=payload["placements"];
 if(payload["format"].asString()!="aelo-profile-stickers/1"||!rows.isArray()||rows.size()<1||rows.size()+draft.size()>editorLimit()){message="Paste a compatible layout within the profile sticker limit.";return;}
 LLSD clean=LLSD::emptyArray();for(const auto& value:llsd::inArray(rows)){
  const auto id=value["item"].asString();if(!mine(id)){message="Every pasted sticker must be owned by this avatar.";return;}LLSD row;row["id"]=LLUUID::generateNewID();row["item"]=id;
  for(const char* key:{"x","y","size","rotation"}){const F64 n=value[key].asReal();if((!value[key].isReal()&&!value[key].isInteger())||!std::isfinite(n)){message="Invalid pasted transform.";return;}row[key]=std::clamp(n,std::string(key)=="size"?16.:std::string(key)=="rotation"?-180.:0.,std::string(key)=="size"?128.:std::string(key)=="rotation"?180.:1.);}
  row["x"]=llmin(1.,row["x"].asReal()+.03);row["y"]=llmax(0.,row["y"].asReal()-.03);row["variant"]=llclamp(value["variant"].asInteger(),0,local.count(id)?llmax(0,metadata[id]["variants"].asInteger()-1):0);row["flip_x"]=value["flip_x"].asBoolean();row["flip_y"]=value["flip_y"].asBoolean();
  if(modernEditor()){row["layer"]=value["layer"].asString()=="top"?"top":"behind";
   row["opacity"]=value.has("opacity")&&std::isfinite(value["opacity"].asReal())?llclamp(value["opacity"].asReal(),0.,1.):1.;}
  clean.append(row);
 }
 remember();chosen.clear();for(const auto& row:llsd::inArray(clean)){draft.append(row);chosen.insert(row["id"].asUUID());}selected=S32(draft.size())-1;message="Stickers pasted as a selected group.";
}
void AurexaStickers::preview(const LLSD& item,LLView* source,S32 x,S32 y){
 ghost=LLSD();auto* target=profileView.get();if(!current()||busy||!target||!source||!target->isInVisibleChain()||!mine(item["id"].asString()))return;
 if(draft.size()>=editorLimit()){message="Use at most "+std::to_string(editorLimit())+" profile stickers.";return;}
 S32 px=0,py=0;source->localPointToOtherView(x,y,&px,&py,target);const auto box=target->getLocalRect();if(!box.pointInRect(px,py))return;
 if(!inEditorZone(px,py)){message="Drop the sticker inside a marked banner spot.";return;}
 ghost["item"]=item["id"];ghost["variant"]=item["variant"];ghost["size"]=96;ghost["x"]=F64(px)/llmax(1,box.getWidth());ghost["y"]=F64(py)/llmax(1,box.getHeight());
}
void AurexaStickers::dropPreview(){if(!ghost.isMap())return;const auto value=ghost;ghost=LLSD();const auto count=draft.size();add(value["item"].asString(),value["variant"].asInteger());if(draft.size()>count){draft[selected]["x"]=value["x"];draft[selected]["y"]=value["y"];}}
void AurexaStickers::cancelPreview(){ghost=LLSD();}
void AurexaStickers::clearEditorTarget(LLView* panel){
 if(profileView.get()!=panel)return;
 if(dragging&&dragView.get()==panel){history.remember(dragBefore);endDrag();}
 profileView=LLHandle<LLView>();editorZoneCount=editorProtectionCount=0;ghost=LLSD();
}
void AurexaStickers::draw(const LLUUID& avatar,LLView* panel,std::span<const LLRect> safeZones,Layer layer,
                         std::span<const LLRect> protectedAreas){
 if(dragging&&gFocusMgr.getMouseCapture()!=dragView.get()){history.remember(dragBefore);endDrag();}
 if(!panel||avatar.isNull()||!gSavedSettings.getBOOL("AurexaProfileDecorations"))return;
 const bool own=avatar==gAgent.getID()&&current();
 const bool bounded=!safeZones.empty();
 const auto box=panel->getLocalRect();
 LLLocalClipRect clip(box);
 if(own&&layer!=Layer::Behind){
  profileView=panel->getHandle();
  editorZoneCount=llmin(safeZones.size(),editorZones.size());
  std::copy_n(safeZones.begin(),editorZoneCount,editorZones.begin());
  editorProtectionCount=std::min(protectedAreas.size(),editorProtection.size());
  std::copy_n(protectedAreas.begin(),editorProtectionCount,editorProtection.begin());
  const auto marker=AurexaThemePalette::current().accent%.50f;
  for(const auto& zone:safeZones)if(!zone.isEmpty())gl_rect_2d(zone,marker,false);
 }
 auto entries=own?draft:AurexaShop::profileStickers(avatar);
 if(!layoutValid(entries))return;
 if(own&&ghost.isMap()&&entries.size()<editorLimit())entries.append(ghost);
 const auto positions=stickerPositions(entries,box,safeZones);
 for(S32 i=0;i<entries.size();++i){
  const auto& [x,y,size,rotation]=positions[i];
  if(size<16)continue;
  const auto& row=entries[i];
  const auto id=row["item"].asString();
  const bool top=row["layer"].asString()=="top";
  if((layer==Layer::Top&&!top)||(layer==Layer::Behind&&top))continue;
  // The profile placement limit bounds sampling work. Let the whole layout
  // play together, including placements beyond the twelve legacy slots.
  const auto art=image(id,true,row["variant"].asInteger());if(!art)continue;
  const F32 opacity=row.has("opacity")?F32(row["opacity"].asReal()):1.f;
  const auto scale=LLUI::getScaleFactor();
  const auto origin=gGL.getUITranslation();
  const auto snap=[](F32 position,F32 offset,F32 f){return std::round((position+offset)*f)/f-offset;};
  const auto drawSticker=[&]{
  gGL.pushMatrix();gGL.translatef(snap(x,origin.mV[VX],scale.mV[VX]),snap(y,origin.mV[VY],scale.mV[VY]),0);
  gGL.rotatef(rotation,0,0,1);gGL.pushMatrix();gGL.scalef(row["flip_x"].asBoolean()?-1.f:1.f,row["flip_y"].asBoolean()?-1.f:1.f,1);
  const LLRect target(-size/2,size/2,size/2,-size/2);
  static LLCachedControl<bool> sharp(gSavedSettings,"AeloSafeThemeFrames",true);
  // The UV guard trims half a texel per edge. Count that pixel when
  // comparing a 256px cell with a 128px placement on a 2x display.
  if(!sharp||AurexaProfileDraw::densityFits(target,art->getWidth()+1,art->getHeight()+1))
   art->draw(target,LLColor4::white%(opacity*(i>=draft.size()&&own?.55f:1.f)));
  else if(art->getWidth()>0&&art->getHeight()>0){
   const auto& theme=AurexaThemePalette::current();
   AurexaProfileDraw::rounded(target,8.f,AurexaProfileDraw::mix(theme.surface,theme.frame,.3f)%opacity,theme.surface%opacity);
   gl_line_2d(-size/4,0,size/4,0,theme.accent%opacity);
   gl_line_2d(0,-size/4,0,size/4,theme.accent%opacity);
  }
  gGL.popMatrix();
  if(own&&chosenRow(row)){
   const auto color=AurexaThemePalette::current().accent;
   gl_rect_2d(-size/2-1,size/2+1,size/2+1,-size/2-1,color,false);
   if(!bounded){gl_rect_2d(size/2-4,size/2+4,size/2+4,size/2-4,color);gl_line_2d(0,size/2,0,size/2+16,color);gGL.color4fv(color.mV);gl_circle_2d(0,F32(size/2+16),4,12,true);}
  }
  gGL.popMatrix();
  };
  if(layer==Layer::Top){
   const S32 radius=llceil(size*.71f)+24;
   LLRect extent(llfloor(x)-radius,llceil(y)+radius,llceil(x)+radius,llfloor(y)-radius);
   extent.intersectWith(box);
   if(extent.isEmpty())continue;
   std::array<LLRect,80> pieces;
   const auto count=visibleStickerPieces(extent,protectedAreas,pieces);
   for(const auto& piece:std::span(pieces).first(count)){
    const LLLocalClipRect stickerClip(piece);
    drawSticker();
   }
  }
  else drawSticker();
 }
}
bool AurexaStickers::mouseDown(const LLUUID& avatar,LLView* panel,S32 x,S32 y,MASK mask){
 if(!current()||busy||avatar!=account||profileView.get()!=panel||!gSavedSettings.getBOOL("AurexaProfileDecorations"))return false;
 if(!(mask&MASK_CONTROL)&&std::any_of(editorProtection.begin(),editorProtection.begin()+editorProtectionCount,
       [=](const LLRect& piece){return piece.pointInRect(x,y);}))return false;
 const auto zones=activeEditorZones();
 const auto positions=stickerPositions(draft,panel->getLocalRect(),zones);
 for(S32 i=S32(draft.size())-1;i>=0;--i){
  const auto& row=draft[i];
  const auto& [cx,cy,size,rotation]=positions[i];
  if(size<16)continue;
  const F32 angle=rotation*DEG_TO_RAD,dx=x-cx,dy=y-cy;
  const F32 lx=std::cos(angle)*dx+std::sin(angle)*dy,ly=-std::sin(angle)*dx+std::cos(angle)*dy,half=size*.5f;
  const bool handles=zones.empty()&&chosenRow(row);
  const bool resize=handles&&std::abs(lx-half)<=7&&std::abs(ly-half)<=7,rotate=handles&&std::abs(lx)<=8&&std::abs(ly-half-16)<=8;
  if(resize||rotate||(std::abs(lx)<=half&&std::abs(ly)<=half)){
   if(mask&MASK_CONTROL){const auto id=row["id"].asUUID();if(chosen.count(id))chosen.erase(id);else chosen.insert(id);selected=chosen.empty()?-1:i;if(selected>=0&&!chosenRow(row))for(S32 k=0;k<draft.size();++k)if(chosenRow(draft[k])){selected=k;break;}return true;}
   if(!chosenRow(row))chooseOnly(i);selected=i;offsetX=dx;offsetY=dy;dragX=F32(x);dragY=F32(y);dragMode=resize?1:rotate?2:0;dragBefore=draft;dragPositions=positions;dragging=true;dragView=panel->getHandle();gFocusMgr.setMouseCapture(panel);return true;
  }
 }return false;
}
bool AurexaStickers::hover(LLView* panel,S32 x,S32 y){
 if(!current()||!dragging||dragView.get()!=panel||selected<0)return false;
 if(!inEditorZone(x,y))return true;
 const auto box=panel->getLocalRect();const auto anchor=dragBefore[selected];const F32 cx=F32(anchor["x"].asReal())*box.getWidth(),cy=F32(anchor["y"].asReal())*box.getHeight();
 const F64 scale=2.*std::hypot(x-cx,y-cy)/std::sqrt(2.)/llmax(16.,anchor["size"].asReal());const F64 rotation=std::atan2(y-cy,x-cx)*RAD_TO_DEG-90.-anchor["rotation"].asReal();
 for(S32 i=0;i<draft.size();++i)if(chosenRow(draft[i])){
  if(dragMode==0){
   const auto& start=dragPositions[i];
   draft[i]["x"]=std::clamp((F64(start.x)+x-dragX)/llmax(1,box.getWidth()),0.,1.);
   draft[i]["y"]=std::clamp((F64(start.y)+y-dragY)/llmax(1,box.getHeight()),0.,1.);
  }
  else if(dragMode==1)draft[i]["size"]=std::clamp(dragBefore[i]["size"].asReal()*scale,16.,128.);
  else draft[i]["rotation"]=std::remainder(dragBefore[i]["rotation"].asReal()+rotation,360.);
 }
 return true;
}
bool AurexaStickers::mouseUp(LLView* panel){if(!dragging||dragView.get()!=panel)return false;history.remember(dragBefore);endDrag();return true;}

void LLFloaterAurexaStickers::filter(){if(mGrid)mGrid->setRows(AurexaStickers::library(getChild<LLLineEditor>("search")->getText(),getChild<LLComboBox>("category")->getValue().asString()));}
void LLFloaterAurexaStickers::refresh(){
 auto* packs=getChild<LLComboBox>("packs");const auto pack=packs->getValue();packs->removeall();for(const auto& pair:metadata)packs->add(pair.second["name"].asString()+(mine(pair.first)?"":" · locked"),pair.first);packs->setValue(pack);if(packs->getValue().asString().empty()&&!metadata.empty())packs->setValue(metadata.begin()->first);
 auto* list=getChild<LLScrollListCtrl>("placements");list->deleteAllItems();const auto rows=AurexaStickers::placements();for(S32 i=0;i<rows.size();++i){LLSD row;row["value"]=i;const auto id=rows[i]["item"].asString();row["columns"][0]["column"]="name";row["columns"][0]["value"]=metadata.count(id)?metadata[id]["name"]:LLSD(id);row["columns"][1]["column"]="design";row["columns"][1]["value"]=rows[i]["variant"].asInteger()+1;auto* added=list->addElement(row);if(added&&chosenRow(rows[i]))added->setSelected(true);}
}
void LLFloaterAurexaStickers::fields()
{
 const auto row=AurexaStickers::selection();
 for(const char* key:{"x","y","size","rotation"}){
  auto* control=getChild<LLSpinCtrl>(key);
  control->setEnabled(row.isMap());
  if(row.isMap())control->setValue(row[key]);
 }
 auto* opacity=getChild<LLSpinCtrl>("opacity");
 opacity->setEnabled(modernEditor()&&row.isMap());
 if(row.isMap()){
  getChild<LLComboBox>("variant")->setValue(row["variant"].asString());
  opacity->setValue(row.has("opacity")?row["opacity"].asReal():1.);
 }
}
bool LLFloaterAurexaStickers::handleKeyHere(KEY key,MASK mask)
{
 const auto* field=dynamic_cast<const LLUICtrl*>(gFocusMgr.getKeyboardFocus());
 if(mask==MASK_CONTROL&&(key=='Z'||key=='Y')&&(!field||!field->acceptsTextInput())){
  if(key=='Z')AurexaStickers::undo();else AurexaStickers::redo();
  refresh();fields();return true;
 }
 return LLFloater::handleKeyHere(key,mask);
}
bool LLFloaterAurexaStickers::postBuild(){
 auto* host=getChild<LLPanel>("library_host");mGrid=new LLAurexaStickerGrid();mGrid->setRect(host->getLocalRect());host->addChild(mGrid);
 mGrid->picked=[this](const LLSD& row){AurexaStickers::select(-1);getChild<LLComboBox>("packs")->setValue(row["id"]);getChild<LLComboBox>("variant")->setValue(row["variant"].asString());};
 getChild<LLLineEditor>("search")->setKeystrokeCallback([this](LLLineEditor*,void*){mSearchAt=LLFrameTimer::getElapsedSeconds()+.15;},nullptr);
 getChild<LLComboBox>("category")->setValue("all");getChild<LLComboBox>("category")->setCommitCallback([this](LLUICtrl*,const LLSD&){filter();});
 getChild<LLButton>("favorite")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaStickers::favorite(getChild<LLComboBox>("packs")->getValue().asString());filter();});
 for(const auto& action:std::vector<std::pair<const char*,void(*)()>>{{"undo",AurexaStickers::undo},{"redo",AurexaStickers::redo},{"copy",AurexaStickers::copy},{"paste",AurexaStickers::paste}})getChild<LLButton>(action.first)->setClickedCallback([this,fn=action.second](LLUICtrl*,const LLSD&){fn();refresh();fields();});
 getChild<LLButton>("flip_x")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaStickers::flip(true);});getChild<LLButton>("flip_y")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaStickers::flip(false);});
 getChild<LLButton>("add")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaStickers::add(getChild<LLComboBox>("packs")->getValue().asString(),getChild<LLComboBox>("variant")->getValue().asInteger());refresh();fields();filter();});
 getChild<LLButton>("remove")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaStickers::remove();refresh();fields();});
 getChild<LLButton>("save")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaStickers::save();});getChild<LLButton>("discard")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaStickers::discard();refresh();fields();});
 getChild<LLButton>("reload")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaStickers::load();});getChild<LLButton>("shop")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_shop");});
 getChild<LLButton>("front")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaStickers::layer(1);refresh();});getChild<LLButton>("back")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaStickers::layer(-1);refresh();});
 getChild<LLScrollListCtrl>("placements")->setCommitCallback([this](LLUICtrl*,const LLSD&){chosen.clear();selected=-1;for(auto* row:getChild<LLScrollListCtrl>("placements")->getAllSelected()){const S32 index=row->getValue().asInteger();if(index>=0&&index<draft.size()){chosen.insert(draft[index]["id"].asUUID());selected=index;}}fields();});
 getChild<LLComboBox>("packs")->setCommitCallback([](LLUICtrl*,const LLSD&){AurexaStickers::select(-1);});
 for(const char* key:{"x","y","size","rotation","opacity"})getChild<LLSpinCtrl>(key)->setCommitCallback([key](LLUICtrl* control,const LLSD&){LLSD value;value[key]=control->getValue();AurexaStickers::change(value);});
 getChild<LLComboBox>("variant")->setValue("0");getChild<LLComboBox>("variant")->setCommitCallback([this](LLUICtrl* control,const LLSD&){LLSD value;value["variant"]=control->getValue().asInteger();AurexaStickers::change(value);refresh();});return true;
}
void LLFloaterAurexaStickers::onOpen(const LLSD& key){LLFloater::onOpen(key);mSignature.clear();mFilter.clear();AurexaStickers::begin(key.isString()?key.asString():"");}
void LLFloaterAurexaStickers::onClose(bool quitting){if(gFocusMgr.getMouseCapture()==mGrid)gFocusMgr.setMouseCapture(nullptr);AurexaStickers::close();LLFloater::onClose(quitting);}
void LLFloaterAurexaStickers::draw(){
 if(!AurexaStickers::editing()){closeFloater();return;}std::string signature;for(const auto& item:llsd::inArray(AurexaStickers::items()))signature+=item["id"].asString();for(const auto& row:llsd::inArray(AurexaStickers::placements()))signature+=row["id"].asString()+row["item"].asString()+row["variant"].asString()+(chosenRow(row)?"selected":"");signature+=std::to_string(libraryGeneration);if(signature!=mSignature){mSignature=signature;refresh();}
 const auto filterKey=getChild<LLLineEditor>("search")->getText()+"/"+getChild<LLComboBox>("category")->getValue().asString()+"/"+std::to_string(libraryGeneration);if(filterKey!=mFilter&&LLFrameTimer::getElapsedSeconds()>=mSearchAt){mFilter=filterKey;filter();}
 auto* focused=dynamic_cast<LLUICtrl*>(gFocusMgr.getKeyboardFocus());if(!focused||!focused->isInVisibleChain()||!focused->acceptsTextInput())fields();getChild<LLTextBox>("status")->setText(AurexaStickers::status());LLFloater::draw();const auto selection=AurexaStickers::selection();const auto id=selection.isMap()?selection["item"].asString():getChild<LLComboBox>("packs")->getValue().asString();const int variant=selection.isMap()?selection["variant"].asInteger():getChild<LLComboBox>("variant")->getValue().asInteger();
 if(auto art=AurexaStickers::image(id,true,variant)){auto* preview=getChild<LLPanel>("preview");LLRect bounds;preview->localRectToOtherView(preview->getLocalRect(),&bounds,this);auto* scroll=getChild<LLScrollContainer>("sticker_studio_scroll");LLRect visible;scroll->localRectToOtherView(scroll->getContentWindowRect(),&visible,this);LLLocalClipRect clip(visible);art->draw(bounds,LLColor4::white);}
}
