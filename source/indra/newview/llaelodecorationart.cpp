/** Decode original masters off-thread and animate their actual painted mesh. */
#include "llviewerprecompiledheaders.h"
#include "llaelodecorationart.h"
#include "llaeloprofileskin.h"
#include "llaelocollectibles.h"
#include "llaurexaoverhead.h"
#include "llaeloartdownloads.h"
#include "llaelodecorationartdata.h"
#include "llaelobannerdata.h"
#include "llaeloprofileframedata.h"
#include "llaelowhiteleoparddata.h"
#include "llaelodecorationgeometry.h"
#include "llaurexaprofiledraw.h"
#include "llaeloportraitapertures.h"
#include "llaelonametagscenes.h"
#include "llaelonativepremium.h"
#include "llaelonativepixels.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llviewercontrol.h"
#include "llimagepng.h"
#include "lllocalcliprect.h"
#include "llfocusmgr.h"
#include "llfile.h"
#include "lldir.h"
#include "v3math.h"
#include "workqueue.h"
#include <algorithm>
#include <cstring>
#include <map>

namespace AeloDecorationArt {
namespace {
const AeloBannerData::Entry* bannerRecord(std::string_view id){
 if(const auto* entry=AeloWhiteLeopardData::findBanner(id))return entry;
 return AeloBannerData::find(id);
}
const AeloProfileFrames::Scene* profileSceneRecord(std::string_view id){
 if(const auto* entry=AeloWhiteLeopardData::profile(id))return entry;
 return AeloProfileFrameData::find(id);
}
const AeloDecorationData::Entry* artworkRecord(std::string_view id)
{
 if(const auto* entry=AeloWhiteLeopardData::find(id))return entry;
 if(const auto* banner=bannerRecord(id))return &banner->art;
 return AeloDecorationData::find(id);
}
constexpr size_t maxBytes=96u*1024u*1024u;
struct Resource {
 LLPointer<LLViewerTexture> texture;
 F64 used=0.,retry=0.;U64 serial=0;S32 failures=0;
 S32 width=0,height=0,limit=0;F32 u=1.f,v=1.f;size_t bytes=0,reserved=0;bool busy=false;
};
struct Decoded {LLPointer<LLImageRaw> raw;S32 width=0,height=0;};
std::map<std::string,Resource> cache;
U64 serial=0;S32 pending=0;U32 uploadFrame=~U32(0);

Decoded decode(const std::string& path,S32 limit,bool sheet)
{
 llifstream input(path,std::ios::binary|std::ios::ate);if(!input)return {};
 const auto count=input.tellg();if(count<24||count>16*1024*1024)return {};
 std::string bytes(size_t(count),'\0');input.seekg(0);
 if(!input.read(bytes.data(),std::streamsize(count)))return {};
 AeloArtDownloads::unseal(bytes);
 LLPointer<LLImagePNG> png=new LLImagePNG;auto* compressed=png->allocateData(S32(bytes.size()));
 if(!compressed)return {};std::memcpy(compressed,bytes.data(),bytes.size());
 if(!png->updateData()||png->getWidth()<8||png->getHeight()<8||png->getWidth()>4096||png->getHeight()>4096)return {};
 LLPointer<LLImageRaw> raw=new LLImageRaw;
 if(!png->decode(raw.get(),0.f)||raw->getComponents()!=4)return {};
 AeloNativePixels::Image image{raw->getWidth(),raw->getHeight(),{}};
 image.rgba.resize(size_t(image.width)*size_t(image.height)*4);
 const U8* src=raw->getData();
 for(size_t p=0;p<image.rgba.size();p+=4){
  const U32 alpha=src[p+3]>2?U32(src[p+3]):0u;
  for(size_t c=0;c<3;++c)image.rgba[p+c]=U8((U32(src[p+c])*alpha+127u)/255u);
  image.rgba[p+3]=U8(alpha);
 }
 // Small shop thumbnails fit on a half-sized sheet. Average exact blocks
 // on the worker so a reconstruction filter cannot read the adjacent cel.
 if(sheet&&image.width==2*limit&&image.height==2*limit){
  const size_t pitch=size_t(image.width)*4u;
  for(S32 y=0;y<limit;++y)for(S32 x=0;x<limit;++x){
   const size_t from=size_t(2*y)*pitch+size_t(x)*8u;
   const size_t to=(size_t(y)*size_t(limit)+size_t(x))*4u;
   for(size_t c=0;c<4;++c){
    const auto* px=image.rgba.data()+from+c;
    image.rgba[to+c]=U8((U32(px[0])+px[4]+px[pitch]+px[pitch+4]+2u)/4u);
   }
  }
  image.width=image.height=limit;
  image.rgba.resize(size_t(limit)*size_t(limit)*4u);
 }else if(llmax(image.width,image.height)>limit){
  const F32 ratio=F32(limit)/F32(llmax(image.width,image.height));
  image=AeloNativePixels::resize(image,llmax(1,ll_round(image.width*ratio)),llmax(1,ll_round(image.height*ratio)),true);
 }
 if(!AeloNativePixels::valid(image))return {};
 Decoded result;result.width=image.width;result.height=image.height;
 result.raw=new LLImageRaw(U16(image.width),U16(image.height),4);
 if(!result.raw->getData())return {};
 std::memcpy(result.raw->getData(),image.rgba.data(),image.rgba.size());
 result.raw->expandToPowerOfTwo(2048,false);return result;
}

void trim(const std::string& keep,size_t incoming=0)
{
 size_t bytes=incoming;for(const auto& [id,r]:cache)bytes+=r.bytes;
 while(cache.size()>128||bytes>maxBytes){
  auto victim=cache.end();
  for(auto it=cache.begin();it!=cache.end();++it)
   if(it->first!=keep&&!it->second.busy&&(victim==cache.end()||it->second.used<victim->second.used))victim=it;
  if(victim==cache.end())break;
  bytes-=victim->second.bytes;cache.erase(victim);
 }
}

Resource* resource(const AeloDecorationData::Entry& art,S32 pixels)
{
 const std::string id=art.id;auto& slot=cache[id];const F64 now=LLFrameTimer::getElapsedSeconds();slot.used=now;
 const S32 limit=pixels<=128?128:pixels<=256?256:pixels<=512?512:pixels<=1024?1024:2048;
 if(slot.texture&&slot.limit>=limit)return &slot;
 if(slot.busy||pending>=2||now<slot.retry)return slot.texture?&slot:nullptr;
 auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
 if(!main||!worker)return slot.texture?&slot:nullptr;
 // Illustrated sets and legacy masters both load on demand (llaeloartdownloads.h).
 const bool sheet=std::string_view(art.kind)=="studio";
 if(sheet){
  // Crowds can show more sets than fit in the cache. Use bundled posters
  // for the excess until another sheet has been off screen for a moment.
  size_t active=0;
  for(const auto& [key,r]:cache)active+=r.reserved+(now-r.used<.5?r.bytes:0);
  if(active+size_t(limit)*size_t(limit)*4u>maxBytes+slot.bytes){slot.retry=now+.5;return slot.texture?&slot:nullptr;}
 }
 const std::string file=art.file,path=AeloArtDownloads::find(file);
 // Not here yet: the lookup checks the disk, so ask a few times a second
 // while it downloads, not once for every frame drawn.
 if(path.empty()){slot.retry=now+.25;return slot.texture?&slot:nullptr;}
 const U64 request=++serial;slot.serial=request;slot.busy=true;++pending;
 slot.reserved=size_t(limit)*size_t(limit)*4u;
 if(!main->postTo(worker,[path,limit,sheet]{return decode(path,limit,sheet);},[id,file,request,limit,sheet](Decoded decoded){
  --pending;auto found=cache.find(id);if(found==cache.end()||found->second.serial!=request)return;
  auto& r=found->second;r.busy=false;r.reserved=0;
  if(!decoded.raw){AeloArtDownloads::discard(file);r.failures=llmin(6,r.failures+1);r.retry=LLFrameTimer::getElapsedSeconds()+F64(llmin(30,1<<r.failures));return;}
  // Worker completions upload at most one complete texture in any UI frame.
  if(uploadFrame==LLFrameTimer::getFrameCount()){r.retry=LLFrameTimer::getElapsedSeconds()+.1;return;}
  uploadFrame=LLFrameTimer::getFrameCount();
  const size_t baseBytes=size_t(decoded.raw->getWidth())*size_t(decoded.raw->getHeight())*4;
  // A mip chain would mix adjacent cels at small icon sizes.
  const size_t bytes=sheet?baseBytes:baseBytes+(baseBytes+2)/3;
  // An optical-size upgrade keeps the previous texture visible until ready.
  trim(id,bytes-r.bytes);auto texture=LLViewerTextureManager::getLocalTexture(decoded.raw.get(),!sheet);
  if(!texture||!texture->hasGLTexture()){r.retry=LLFrameTimer::getElapsedSeconds()+2.;return;}
  texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(sheet?LLTexUnit::TFO_BILINEAR:LLTexUnit::TFO_TRILINEAR);
  r.texture=texture;r.width=decoded.width;r.height=decoded.height;r.bytes=bytes;r.failures=0;r.limit=limit;
  r.u=F32(decoded.width)/F32(decoded.raw->getWidth());r.v=F32(decoded.height)/F32(decoded.raw->getHeight());
 })){
  --pending;slot.busy=false;slot.reserved=0;slot.retry=now+2.;
 }
 trim(id);return slot.texture?&slot:nullptr;
}
}

bool known(std::string_view id){return AeloCollectibles::find(id)||artworkRecord(id)!=nullptr;}
std::array<S32,4> insets(std::string_view id){
 if(const auto p=AeloCollectibles::find(id)){
  if(p.slot==AeloCollectibles::Slot::Frame)return {52,52,52,52};
  // Leave the right-hand performance clear, even with a portrait and a long name.
  // The plate is painted low in its cell, under whatever stands on it, so the
  // words are centred on the plate and not on the cell.
  if(p.slot==AeloCollectibles::Slot::Name){
   if(std::string_view(p.set->id)=="blush_bonsai")return {12,8,56,5};
   return {12,14,56,3};
  }
  if(p.slot==AeloCollectibles::Slot::Chat)return {22,10,32,10};
  return {};
 }
 if(const auto* entry=artworkRecord(id))return entry->insets;
 return {};
}
bool nameTagLayout(std::string_view id,std::array<S32,4>& padding,std::array<S32,2>& plate){
 if(const auto p=AeloCollectibles::find(id);p&&p.slot==AeloCollectibles::Slot::Name){
  padding=insets(id);plate={AurexaChat::namePlateWidth,AurexaChat::namePlateHeight};return true;
 }
 const auto* art=artworkRecord(id);
 if(!art||std::string_view(art->kind)!="nametag")return false;
 const auto p=AeloDecorationGeometry::nameTagPadding(*art);
 const auto s=AeloDecorationGeometry::nameTagPlate(*art);
 padding={p[0],p[1],p[2],p[3]};plate={s[0],s[1]};
 return true;
}
LLUIImagePtr preview(std::string_view id){
 if(!known(id))return {};
 return LLUI::getUIImage("AeloDecorationV2Preview_"+std::string(id));
}
std::array<S32,2> dimensions(std::string_view id){
 if(const auto p=AeloCollectibles::find(id))return {p.plate().w,p.plate().h};
 if(const auto* entry=artworkRecord(id))return {entry->width,entry->height};
 return {};
}

namespace {
AeloDecorationGeometry::Rect geometry(const LLRect& r){return {r.mLeft,r.mTop,r.mRight,r.mBottom};}
LLRect rectangle(AeloDecorationGeometry::Rect r){return LLRect(r.left,r.top,r.right,r.bottom);}
bool animated(){
 return gSavedSettings.getBOOL("AurexaPremiumMotion")&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&
        !AeloAppearance::tokens.reduceMotion&&gFocusMgr.getAppHasFocus();
}
S32 optical(const AeloDecorationData::Entry& art,const LLRect& box){
 const F32 density=llmax(LLRender::sUIGLScaleFactor.mV[0],LLRender::sUIGLScaleFactor.mV[1]);
 const std::string_view kind=art.kind;
 // Sliced profiles need their full source detail; small portraits/tags do not.
 const S32 pixels=llceil(F32(llmax(box.getWidth(),box.getHeight()))*density*1.25f);
 // Nameplate rims are sliced too: retain enough source detail after compacting.
 return kind=="frame"||kind=="chat"?2048:llclamp(pixels,kind=="nametag"?512:128,2048);
}
struct Picture {LLTexture* texture=nullptr;F32 u=1.f,v=1.f;bool premultiplied=true;LLPointer<LLViewerTexture> resident;};
Picture picture(const AeloDecorationData::Entry& art,const LLRect& box){
 if(auto* image=resource(art,optical(art,box)))return {image->texture.get(),image->u,image->v,true,image->texture};
 // Still downloading: the bundled preview has the same shape, so it stands in
 // (a little soft) until the full picture arrives.
 if(const auto still=preview(art.id);still&&still->getImage().notNull()){
  const auto clip=still->getClipRegion();return {still->getImage().get(),clip.mRight,clip.mTop,false};
 }
 return {};
}

struct BannerPictures { Picture background,subject; };
BannerPictures bannerPictures(const AeloBannerData::Entry& banner,const LLRect& box){
 const auto fallback=picture(banner.art,box);
 if(banner.kind!=AeloBannerScenes::Kind::Moth)return {fallback,{}};
 const AeloDecorationData::Entry plate{"lunar_moth_clean","aurexa/profile-banners-2026/lunar_moth-clean.png","",false,2048,512,{},{},"banner"};
 const AeloDecorationData::Entry subject{"lunar_moth_subject","aurexa/profile-banners-2026/lunar_moth-subject.png","",false,2048,512,{},{},"banner"};
 auto* clean=resource(plate,optical(plate,box));
 const Picture background=clean?Picture{clean->texture.get(),clean->u,clean->v,true,clean->texture}:Picture();
 auto* moth=resource(subject,optical(subject,box));
 // Keep the complete original visible until both layers are ready.
 if(!clean||!moth)return {fallback,{}};
 return {background,{moth->texture.get(),moth->u,moth->v,true,moth->texture}};
}

BannerPictures profilePictures(const AeloDecorationData::Entry& art,const AeloProfileFrames::Scene& scene,const Picture& fallback,S32 pixels){
 bool layered=false;for(const auto& part:scene.parts)layered=layered||part.mode==2;
 if(!layered)return {fallback,{}};
 const std::string id(art.id),cleanKey=id+"_clean",subjectKey=id+"_subject";
 const std::string cleanFile="aurexa/decoration-art-v2/"+id+"-clean.png",subjectFile="aurexa/decoration-art-v2/"+id+"-subject.png";
 const AeloDecorationData::Entry cleanArt{cleanKey.c_str(),cleanFile.c_str(),"",false,art.width,art.height,{},{},art.kind};
 const AeloDecorationData::Entry subjectArt{subjectKey.c_str(),subjectFile.c_str(),"",false,art.width,art.height,{},{},art.kind};
 auto* clean=resource(cleanArt,pixels);
 const Picture plate=clean?Picture{clean->texture.get(),clean->u,clean->v,true,clean->texture}:Picture();
 auto* subject=resource(subjectArt,pixels);
 // Hold the first texture while requesting its companion. Cache trimming may
 // otherwise evict it before this draw finishes on machines with less memory.
 if(!plate.texture||!subject)return {fallback,{}};
 return {plate,{subject->texture.get(),subject->u,subject->v,true,subject->texture}};
}

void bannerScene(const AeloBannerData::Entry& banner,const LLRect& box,const Picture& image,F32 alpha,bool allowMotion=true,const Picture& subject=Picture())
{
 const bool moving=allowMotion&&animated();const F64 now=LLFrameTimer::getElapsedSeconds();
 const auto& activity=banner.activity;
 const auto crop=AeloBannerScenes::cover(F32(box.getWidth()),F32(box.getHeight()),banner.focusX,banner.focusY);
 const F32 width=F32(box.getWidth()),height=F32(box.getHeight()),radius=llmin(14.f,height*.16f);
 const auto point=[&](F32 u,F32 v){return std::array<F32,2>{
  F32(box.mLeft)+(u-crop[0])/(crop[2]-crop[0])*width,
  F32(box.mTop)-(v-crop[1])/(crop[3]-crop[1])*height};};
 const auto inset=[&](F32 y){
  const F32 d=llmax(0.f,radius-llmin(y,height-y));
  return radius-std::sqrt(llmax(0.f,radius*radius-d*d));};
 if(!gGL.getTexUnit(0)->bind(image.texture))return;
 gGL.getTexUnit(0)->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
 gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
 // The camera and mesh stay fixed. Texture flow is confined to explicitly
 // authored cloth, leaves and water; rigid photographic features do not move.
 const S32 columns=width<=384.f?24:48,rows=width<=384.f?12:24;
 std::array<F32,49*25> lights{};bool hasHighlights=false,highlightPass=false;
 for(S32 row=0;row<=rows;++row)for(S32 col=0;col<=columns;++col){
  const F32 y=height*F32(row)/F32(rows),pad=inset(y),x=pad+(width-2.f*pad)*F32(col)/F32(columns);
  const F32 u=crop[0]+x/width*(crop[2]-crop[0]),v=crop[1]+y/height*(crop[3]-crop[1]);
  const F32 light=AeloBannerScenes::shade(activity,now,banner.period,u,v,moving);
  lights[size_t(row*49+col)]=light;hasHighlights=hasHighlights||light>1.f;
 }
 const auto vertex=[&](S32 col,S32 row){
  const F32 y=height*F32(row)/F32(rows),pad=inset(y),x=pad+(width-2.f*pad)*F32(col)/F32(columns);
  const F32 u=crop[0]+x/width*(crop[2]-crop[0]),v=crop[1]+y/height*(crop[3]-crop[1]);
  const F32 light=lights[size_t(row*49+col)];
  const F32 gain=highlightPass?llmax(0.f,light-1.f):llmin(1.f,light);
  gGL.color4f(alpha*gain,alpha*gain,alpha*gain,alpha);
  const auto uv=AeloBannerScenes::surfaceUV(activity,u,v,now,banner.period,moving);
  gGL.texCoord2f(uv[0]*image.u,(1.f-uv[1])*image.v);gGL.vertex2f(F32(box.mLeft)+x,F32(box.mTop)-y);};
 const auto paintSurface=[&]{
  gGL.begin(LLRender::TRIANGLES);
  for(S32 row=0;row<rows;++row)for(S32 col=0;col<columns;++col){
   vertex(col,row);vertex(col,row+1);vertex(col+1,row+1);
   vertex(col,row);vertex(col+1,row+1);vertex(col+1,row);}
  gGL.end();};
 paintSurface();
 if(hasHighlights){
  // LLRender stores vertex colors as clamped bytes. Add the positive light
  // contribution separately so gains above one survive, retaining coverage.
  highlightPass=true;gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE,LLRender::BF_ZERO,LLRender::BF_ONE);paintSurface();
 }
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);
 if(moving){
  const F32 phase=AeloBannerScenes::phase(now,banner.period,true);
  gGL.begin(LLRender::TRIANGLES);
  for(S32 i=0;i<activity.rainCount;++i){
   const auto drop=AeloBannerScenes::rainDrop(activity,now,banner.period,i,true);
   if(drop.alpha<=0.f)continue;
   const auto& area=AeloBannerScenes::valid(activity.rain[1])?activity.rain[size_t(i%2)]:activity.rain[0];
   const auto tip=point(drop.x,drop.y),tail=point(drop.x+.0014f,llmax(area.top,drop.y-.095f));
   const F32 r=llmax(.35f,height*drop.radius);
   const auto rv=[&](F32 x,F32 y,F32 opacity){gGL.color4f(.73f,.83f,.90f,alpha*drop.alpha*opacity);gGL.vertex2f(x,y);};
   rv(tip[0]-r,tip[1],1.f);rv(tip[0]+r,tip[1],1.f);rv(tail[0]+r*.3f,tail[1],0.f);
   rv(tip[0]-r,tip[1],1.f);rv(tail[0]+r*.3f,tail[1],0.f);rv(tail[0]-r*.3f,tail[1],0.f);
  }
  for(S32 i=0;i<activity.petalCount;++i){
   const auto petal=AeloBannerScenes::petal(activity,now,banner.period,i,true);
   const auto pos=point(petal.x,petal.y);const F32 r=llmax(.7f,petal.radius*height);
   const auto pv=[&](F32 u,F32 v,F32 opacity){
    const F32 x=std::cos(petal.angle)*u-std::sin(petal.angle)*v,y=std::sin(petal.angle)*u+std::cos(petal.angle)*v;
    gGL.color4f(.93f,.73f,.80f,alpha*petal.alpha*opacity);gGL.vertex2f(pos[0]+x*r,pos[1]+y*r);};
   pv(-1.f,0.f,.35f);pv(0.f,-.5f,1.f);pv(1.f,0.f,.35f);pv(-1.f,0.f,.35f);pv(1.f,0.f,.35f);pv(0.f,.6f,.8f);
  }
  if(activity.steam[2]>0.f){
   for(S32 strand=0;strand<3;++strand)for(S32 ring=4;ring>0;--ring)for(S32 n=0;n<24;++n){
    const auto sv=[&](S32 step,F32 side){
     const F32 t=F32(step)/24.f,q=F32(ring)/4.f;
     const F32 u=activity.steam[0]+F32(strand-1)*.005f+.012f*std::sin(phase+t*6.f+F32(strand))*t;
     const F32 v=activity.steam[1]-t*activity.steam[2];
     const F32 spread=(.0015f+.004f*t)*q;
     const auto pos=point(u+side*spread,v);
     const F32 opacity=llmax(0.f,.19f*std::sin(t*F_PI)*(.72f+.28f*std::sin(phase-t*4.f+F32(strand)))*(1.f-q*.65f));
     gGL.color4f(.92f,.89f,.84f,alpha*opacity);gGL.vertex2f(pos[0],pos[1]);};
    sv(n,-1.f);sv(n+1,-1.f);sv(n+1,1.f);sv(n,-1.f);sv(n+1,1.f);sv(n,1.f);
   }
  }
  if(activity.mistStrength>0.f){
   const auto& b=activity.mist;
   for(S32 row=0;row<8;++row)for(S32 col=0;col<32;++col){
    const auto mv=[&](S32 c,S32 r){
     const F32 u=F32(c)/32.f,v=F32(r)/8.f,x=b.left+u*(b.right-b.left),y=b.top+v*(b.bottom-b.top);
     const F32 bank=std::exp(-(v-.62f)*(v-.62f)*18.f)*(.58f+.42f*std::sin(u*8.f-phase));
     const F32 opacity=activity.mistStrength*bank*AeloBannerScenes::edge(b,x,y);
     const auto pos=point(x,y);gGL.color4f(.74f,.81f,.86f,alpha*opacity);gGL.vertex2f(pos[0],pos[1]);};
    mv(col,row);mv(col,row+1);mv(col+1,row+1);mv(col,row);mv(col+1,row+1);mv(col+1,row);
   }
  }
  const F32 wake=AeloBannerScenes::displayWake(now,banner.period,true);
  if((activity.displayMode==1&&wake>0.f)||activity.displayMode==2){
   const auto displayVertex=[&](F32 u,F32 v){
    const auto uv=AeloBannerScenes::displayPoint(activity,u,v),pos=point(uv[0],uv[1]);gGL.vertex2f(pos[0],pos[1]);};
   const auto rect=[&](F32 l,F32 t,F32 r,F32 b){
    displayVertex(l,t);displayVertex(l,b);displayVertex(r,b);displayVertex(l,t);displayVertex(r,b);displayVertex(r,t);};
   if(activity.displayMode==1){
    gGL.color4f(.73f,.88f,.80f,alpha*wake*.68f);rect(.025f,.025f,.975f,.975f);
    gGL.color4f(.14f,.25f,.20f,alpha*wake*.85f);
    rect(.28f,.36f,.72f,.39f);rect(.28f,.59f,.72f,.62f);rect(.28f,.36f,.31f,.62f);rect(.69f,.36f,.72f,.62f);
    const auto line=[&](F32 x0,F32 y0,F32 x1,F32 y1){
     constexpr F32 d=.012f;displayVertex(x0,y0-d);displayVertex(x0,y0+d);displayVertex(x1,y1+d);
     displayVertex(x0,y0-d);displayVertex(x1,y1+d);displayVertex(x1,y1-d);};
    line(.30f,.38f,.50f,.50f);line(.50f,.50f,.70f,.38f);rect(.34f,.73f,.66f,.75f);rect(.40f,.79f,.60f,.81f);
   }else{
    const F32 scan=AeloBannerScenes::fract(phase/AeloBannerScenes::tau*2.f);
    gGL.color4f(.73f,.38f,.60f,alpha*.13f*std::sin(scan*F_PI));rect(.03f,scan*.91f+.025f,.97f,scan*.91f+.04f);
   }
  }
  gGL.end();
 }
 if(subject.texture&&gGL.getTexUnit(0)->bind(subject.texture)){
  gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
  for(S32 pass=0;pass<3;++pass){
   gGL.begin(LLRender::TRIANGLES);
   const auto wingVertex=[&](S32 col,S32 row){
    const F32 u=F32(col)/32.f,v=F32(row)/16.f;
    const auto uv=AeloBannerScenes::mothPoint(u,v,now,banner.period,moving),pos=point(uv[0],uv[1]);
    const F32 light=llmin(1.f,AeloBannerScenes::shade(activity,now,banner.period,uv[0],uv[1],moving));
    if(pass<2)gGL.color4f(0.f,0.f,0.f,alpha*.12f);
    else gGL.color4f(alpha*light,alpha*light,alpha*light,alpha);
    gGL.texCoord2f(u*subject.u,(1.f-v)*subject.v);
    const F32 offset=pass<2?F32(2+pass*3)*height/512.f:0.f;
    gGL.vertex2f(pos[0]+offset,pos[1]-offset);
   };
   for(S32 row=0;row<16;++row)for(S32 col=0;col<32;++col){
    wingVertex(col,row);wingVertex(col,row+1);wingVertex(col+1,row+1);
    wingVertex(col,row);wingVertex(col+1,row+1);wingVertex(col+1,row);
   }
   gGL.end();
  }
 }
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
}
}
namespace {
void profileArtwork(const AeloDecorationData::Entry& art,const AeloProfileFrames::Scene& scene,
                    const LLRect& box,const Picture& image,F32 alpha,bool motion,bool complete,
                    const LLVector3* origin=nullptr,const LLVector3* xAxis=nullptr,const LLVector3* yAxis=nullptr,const Picture& subject=Picture())
{
 const F64 now=LLFrameTimer::getElapsedSeconds();const auto& activity=scene.activity;
 const auto layout=AeloProfileFrames::layout(art,{box.mLeft,box.mTop,box.mRight,box.mBottom},scene.fit);
 if(!complete&&layout.scale<=0.f)return;
 const auto point=[&](F32 u,F32 v){return complete?
  std::array<F32,2>{F32(box.mLeft)+u*F32(box.getWidth()),F32(box.mTop)-v*F32(box.getHeight())}:
  AeloProfileFrames::point(layout,u,v);};
 const auto position=[&](F32 x,F32 y){
  if(origin){const auto p=*origin+*xAxis*x+*yAxis*y;gGL.vertex3fv(p.mV);}else gGL.vertex2f(x,y);};
 if(!image.texture)return;
 auto baseScene=scene,subjectScene=scene;
 for(auto& part:baseScene.parts)if(part.mode==2)part={};
 for(auto& part:subjectScene.parts)if(part.mode!=2)part={};
 bool highlights=motion&&activity.waterStrength>0.f;
 for(const auto& lamp:activity.lamps)highlights=highlights||(motion&&lamp.amount>0.f);
 for(S32 layer=0;layer<(subject.texture?2:1);++layer){
 const auto& texture=layer?subject:image;const auto& movingScene=layer?subjectScene:baseScene;
 if(!gGL.getTexUnit(0)->bind(texture.texture))continue;
 gGL.getTexUnit(0)->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
 for(S32 pass=0;pass<(highlights?2:1);++pass){
  const auto sourceBlend=texture.premultiplied?LLRender::BF_ONE:LLRender::BF_SOURCE_ALPHA;
  if(pass==0)gGL.blendFunc(sourceBlend,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
  else gGL.blendFunc(sourceBlend,LLRender::BF_ONE,LLRender::BF_ZERO,LLRender::BF_ONE);
  const auto paint=[&](F32 left,F32 top,F32 right,F32 bottom,F32 u0,F32 v0,F32 u1,F32 v1){
   const S32 columns=llclamp(llceil(std::abs(u1-u0)*24.f),2,24),rows=llclamp(llceil(std::abs(v1-v0)*32.f),2,32);
   const auto vertex=[&](S32 c,S32 r){
    const F32 x=F32(c)/F32(columns),y=F32(r)/F32(rows),u=u0+x*(u1-u0),v=v0+y*(v1-v0);
    const F32 px=left+x*(right-left),py=top+y*(bottom-top);
    const auto logical=complete?std::array<F32,2>{u,v}:AeloProfileFrames::sourcePoint(layout,px,py);
    const auto uv=AeloProfileFrames::sample(movingScene,logical[0],logical[1],now,motion,F32(art.width)/F32(art.height));
    const F32 light=AeloBannerScenes::shade(activity,now,8.f,logical[0],logical[1],motion),gain=pass?llmax(0.f,light-1.f):llmin(1.f,light);
    const F32 color=texture.premultiplied?alpha*gain:gain;
    gGL.color4f(color,color,color,alpha);gGL.texCoord2f(llclamp(u+uv[0]-logical[0],0.f,1.f)*texture.u,(1.f-llclamp(v+uv[1]-logical[1],0.f,1.f))*texture.v);
    position(px,py);
   };
   gGL.begin(LLRender::TRIANGLES);
   for(S32 r=0;r<rows;++r)for(S32 c=0;c<columns;++c){
    vertex(c,r);vertex(c,r+1);vertex(c+1,r+1);vertex(c,r);vertex(c+1,r+1);vertex(c+1,r);
   }
   gGL.end();
  };
  if(complete)paint(F32(box.mLeft),F32(box.mTop),F32(box.mRight),F32(box.mBottom),0.f,0.f,1.f,1.f);
  else AeloProfileFrames::compose(layout,paint,std::string_view(art.kind)!="card");
 }}
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);
 if(motion){
  const F32 phase=AeloBannerScenes::phase(now,8.f,true);
  const auto vertex=[&](F32 u,F32 v){const auto p=point(u,v);position(p[0],p[1]);};
  gGL.begin(LLRender::TRIANGLES);
  for(S32 i=0;i<activity.rainCount;++i){
   const auto drop=AeloBannerScenes::rainDrop(activity,now,8.f,i,true);if(drop.alpha<=0.f)continue;
   const auto& area=AeloBannerScenes::valid(activity.rain[1])?activity.rain[size_t(i%2)]:activity.rain[0];
   const F32 r=.0013f,tail=llmax(area.top,drop.y-.045f);
   const auto rv=[&](F32 u,F32 v,F32 weight){gGL.color4f(.73f,.83f,.90f,alpha*drop.alpha*weight);vertex(u,v);};
   rv(drop.x-r,drop.y,1.f);rv(drop.x+r,drop.y,1.f);rv(drop.x+r*.3f,tail,0.f);
   rv(drop.x-r,drop.y,1.f);rv(drop.x+r*.3f,tail,0.f);rv(drop.x-r*.3f,tail,0.f);
  }
  if(activity.steam[2]>0.f)for(S32 strand=0;strand<3;++strand)for(S32 ring=3;ring>0;--ring){
   const auto sv=[&](S32 step,F32 side){
    const F32 t=F32(step)/20.f,q=F32(ring)/3.f;
    const F32 u=activity.steam[0]+F32(strand-1)*.003f+.009f*std::sin(phase+t*6.f+F32(strand))*t;
    const F32 v=activity.steam[1]-t*activity.steam[2],spread=(.0015f+.003f*t)*q;
    const F32 opacity=llmax(0.f,.19f*std::sin(t*F_PI)*(.72f+.28f*std::sin(phase-t*4.f+F32(strand)))*(1.f-q*.65f));
    gGL.color4f(.92f,.89f,.84f,alpha*opacity);vertex(u+side*spread,v);
   };
   for(S32 n=0;n<20;++n){sv(n,-1.f);sv(n+1,-1.f);sv(n+1,1.f);sv(n,-1.f);sv(n+1,1.f);sv(n,1.f);}
  }
  if(activity.displayMode==1){
   const F32 wake=AeloBannerScenes::displayWake(now,8.f,true);
   const auto dv=[&](F32 u,F32 v){const auto p=AeloBannerScenes::displayPoint(activity,u,v);vertex(p[0],p[1]);};
   const auto rect=[&](F32 l,F32 t,F32 r,F32 b){dv(l,t);dv(l,b);dv(r,b);dv(l,t);dv(r,b);dv(r,t);};
   gGL.color4f(.68f,.84f,.69f,alpha*wake*.60f);rect(.04f,.08f,.96f,.92f);
   gGL.color4f(.12f,.23f,.15f,alpha*wake*.88f);
   rect(.36f,.28f,.64f,.32f);rect(.36f,.68f,.64f,.72f);rect(.36f,.28f,.39f,.72f);rect(.61f,.28f,.64f,.72f);
   rect(.20f,.46f,.29f,.54f);rect(.71f,.46f,.80f,.54f);
  }
  gGL.end();
 }
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
}
}
LLRect nameTagInterior(std::string_view id,const LLRect& outer){
 LLRect body=outer;body.stretch(-7);
 if(AeloCollectibles::find(id))return body;
 const auto* art=artworkRecord(id);
 if(!art||std::string_view(art->kind)!="nametag")return body;
 return rectangle(AeloDecorationGeometry::nameTagInterior(*art,geometry(outer)));
}
LLRect readingRect(std::string_view id,const LLRect& outer,bool topCap,bool bottomCap){
 if(const auto p=AeloCollectibles::find(id)){
  if(p.slot==AeloCollectibles::Slot::Frame){
   LLRect inner=outer;inner.stretch(-AeloCollectibles::frameInset(outer.getWidth(),outer.getHeight()));return inner;
  }
  const auto pad=insets(id);
  const S32 g=p.slot==AeloCollectibles::Slot::Name?AurexaChat::nameArtGutter-2:0;
  return LLRect(outer.mLeft+g+pad[0],outer.mTop-g-(topCap?pad[1]:0),
                outer.mRight-g-pad[2],outer.mBottom+g+(bottomCap?pad[3]:0));
 }
 const auto* art=artworkRecord(id);if(!art)return outer;
 if(const auto* scene=profileSceneRecord(id);scene&&std::string_view(art->kind)=="frame"){
  const auto r=AeloProfileFrames::reading(*art,{outer.mLeft,outer.mTop,outer.mRight,outer.mBottom},scene->fit);return LLRect(r.left,r.top,r.right,r.bottom);
 }
 return rectangle(AeloDecorationGeometry::reading(*art,geometry(outer),topCap,bottomCap));
}
LLRect portraitRect(std::string_view id,const LLRect& outer){
 if(const auto p=AeloCollectibles::find(id);p&&p.slot==AeloCollectibles::Slot::Border){
  const S32 side=ll_round(F32(llmin(outer.getWidth(),outer.getHeight()))*(188.f/256.f));
  const S32 x=outer.mLeft+(outer.getWidth()-side)/2,y=outer.mBottom+(outer.getHeight()-side)/2;
  return LLRect(x,y+side,x+side,y);
 }
 const auto* art=artworkRecord(id);if(!art)return outer;
 return rectangle(AeloDecorationGeometry::borderBounds(*art,geometry(outer)));
}
bool portrait(std::string_view id,const LLRect& box,LLTexture* image,F32 alpha){
 if(const auto p=AeloCollectibles::find(id);p&&p.slot==AeloCollectibles::Slot::Border){
  if(box.isEmpty()||!image||!gGL.getTexUnit(0)->bind(image))return true;
  const F32 radius=F32(llmin(box.getWidth(),box.getHeight()))*(94.f/256.f);
  const F32 x=.5f*F32(box.mLeft+box.mRight),y=.5f*F32(box.mBottom+box.mTop);
  const auto uv=AurexaProfileDraw::cover(image->getWidth(),image->getHeight(),1,1);
  gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,alpha);
  gGL.begin(LLRender::TRIANGLE_FAN);
  const auto point=[&](F32 u,F32 v){
   gGL.texCoord2f(uv.mLeft+.5f*(u+1.f)*uv.getWidth(),uv.mBottom+.5f*(v+1.f)*uv.getHeight());
   gGL.vertex2f(x+radius*u,y+radius*v);
  };
  point(0.f,0.f);
  for(S32 j=0;j<=64;++j){
   const F32 angle=F_PI*F32(j)/32.f;point(std::cos(angle),std::sin(angle));
  }
  gGL.end();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.color4f(1.f,1.f,1.f,1.f);
  return true;
 }
 const auto* shape=AeloWhiteLeopardData::portrait(id);
 if(!shape)shape=AeloPortraitApertures::find(id);
 if(!shape||box.isEmpty())return false;
 // Claim a known opening during texture loading too. Falling back to the
 // whole image widget would briefly paint a square outside the curved rim.
 if(!image||!gGL.getTexUnit(0)->bind(image))return true;
 const auto& b=shape->bounds;
 const F32 sx=F32(box.getWidth())/F32(shape->width),sy=F32(box.getHeight())/F32(shape->height);
 const F32 left=F32(box.mLeft)+F32(b[0])*sx,top=F32(box.mTop)-F32(b[1])*sy;
 const F32 width=F32(b[2]-b[0])*sx,height=F32(b[3]-b[1])*sy;
 // Cover the actual opening, retaining the photo's aspect. The ring's clear
 // contour clips it without cropping ornaments or revealing an outer square.
 const auto uv=AurexaProfileDraw::cover(image->getWidth(),image->getHeight(),ll_round(width),ll_round(height));
 const LLLocalClipRect clip(box);
 gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,alpha);
 gGL.begin(LLRender::TRIANGLES);
 const auto vertex=[&](F32 x,F32 y){
  gGL.texCoord2f(uv.mLeft+(x-left)/width*uv.getWidth(),uv.mTop-(top-y)/height*uv.getHeight());
  gGL.vertex2f(x,y);
 };
 for(S32 i=0;i<shape->count;++i){
  const auto& band=shape->bands[i];
  const F32 x=F32(box.mLeft)+F32(band.left)*sx-1.f,r=F32(box.mLeft)+F32(band.right)*sx+1.f;
  const F32 t=F32(box.mTop)-F32(band.top)*sy,d=F32(box.mTop)-F32(band.bottom)*sy;
  vertex(x,d);vertex(r,d);vertex(r,t);vertex(x,d);vertex(r,t);vertex(x,t);
 }
 gGL.end();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.color4f(1.f,1.f,1.f,1.f);
 return true;
}

namespace {
bool sceneInterior(std::string_view id,const LLRect& box,F32 alpha,
                   const LLVector3* origin,const LLVector3* xAxis,const LLVector3* yAxis,
                   const LLColor4* wash,bool topCap,bool bottomCap)
{
 if(box.isEmpty()||alpha<=0.f)return false;
 if(AeloCollectibles::find(id))return true; // The illustrated plate includes its interior.
 std::string tag(id);if(tag.ends_with("_chat"))tag.replace(tag.size()-5,5,"_nametag");
 const auto* scene=AeloWhiteLeopardData::interior(tag);if(!scene)scene=AeloNameTagScenes::find(tag);if(!scene)return false;
 const std::string key=tag+"_scene";
 const AeloDecorationData::Entry asset{key.c_str(),scene->file,"",false,2048,1024,{},{},"atlas"};
 const F32 density=llmax(LLRender::sUIGLScaleFactor.mV[0],LLRender::sUIGLScaleFactor.mV[1]);
 auto* image=resource(asset,density>1.25f?2048:1024);
 const auto frame=AeloNameTagScenes::playback(LLFrameTimer::getElapsedSeconds(),animated());
 const F32 radius=llmin(8.f,F32(llmin(box.getWidth(),box.getHeight()))*.25f);
 // Paint a complete rounded surface beneath the rim, rather than stopping at
 // its safe text rectangle and leaving empty strips between the two.
 const auto fan=[&](const std::array<F32,4>& uv,F32 weight,bool textured,const LLColor4* tint=nullptr){
  const auto vertex=[&](F32 x,F32 y){
   if(textured){
    const F32 u=(x-F32(box.mLeft))/F32(box.getWidth()),v=(y-F32(box.mBottom))/F32(box.getHeight());
    gGL.texCoord2f((uv[0]+u*(uv[2]-uv[0]))*image->u,(uv[1]+v*(uv[3]-uv[1]))*image->v);
   }
   if(origin){const auto p=*origin+*xAxis*x+*yAxis*y;gGL.vertex3fv(p.mV);}else gGL.vertex2f(x,y);
  };
  if(tint)gGL.color4fv(tint->mV);else gGL.color4f(textured?weight:0.f,textured?weight:0.f,textured?weight:0.f,weight);
  gGL.begin(LLRender::TRIANGLE_FAN);vertex(F32(box.getCenterX()),F32(box.getCenterY()));
  for(S32 corner=0;corner<=4;++corner){
   const S32 q=corner%4;const F32 cornerRadius=((q<2&&!topCap)||(q>=2&&!bottomCap))?0.f:radius;
   const F32 cx=q==0||q==3?F32(box.mRight)-cornerRadius:F32(box.mLeft)+cornerRadius;
   const F32 cy=q<2?F32(box.mTop)-cornerRadius:F32(box.mBottom)+cornerRadius;
   for(S32 n=0;n<=(corner==4?0:8);++n){const F32 angle=(F32(q)*.5f+F32(n)/16.f)*F_PI;vertex(cx+std::cos(angle)*cornerRadius,cy+std::sin(angle)*cornerRadius);}
  }gGL.end();
 };
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);
 fan({},alpha,false);
 if(image){
  gGL.getTexUnit(0)->bind(image->texture.get());
  // The black base owns coverage; the two loop frames add only weighted RGB.
  // This gives a smooth blend at every display rate, including translucent tags.
  gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE,LLRender::BF_ZERO,LLRender::BF_ONE);
  for(S32 n=0;n<2;++n){
   auto uv=AeloNameTagScenes::uv(n?frame.second:frame.first);
   const F32 src=F32(512-2*AeloNameTagScenes::gutter)/F32(128-2*AeloNameTagScenes::gutter),dst=F32(box.getWidth())/F32(box.getHeight());
   if(src>dst){const F32 cut=(uv[2]-uv[0])*(1.f-dst/src)*.5f;uv[0]+=cut;uv[2]-=cut;}
   else {const F32 cut=(uv[3]-uv[1])*(1.f-src/dst)*.5f;uv[1]+=cut;uv[3]-=cut;}
   const F32 weight=alpha*(n?frame.blend:1.f-frame.blend);if(weight>0.f)fan(uv,weight,true);
  }
 }
 if(wash){gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);fan({},0.f,false,wash);}
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
 return true;
}
}
bool interior(std::string_view id,const LLRect& box,F32 alpha,const LLColor4& wash,bool topCap,bool bottomCap){return sceneInterior(id,box,alpha,nullptr,nullptr,nullptr,&wash,topCap,bottomCap);}
bool worldInterior(std::string_view id,const LLRect& box,const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,F32 alpha){
 return sceneInterior(id,box,alpha,&origin,&xAxis,&yAxis,nullptr,true,true);
}

namespace {
// One texture per illustrated surface, bound once per draw.
// World tags use the same compositor, with a billboard basis for the vertices.
bool illustration(std::string_view id,const LLRect& outer,F32 alpha,bool sample,bool allowMotion,
                  bool topCap=true,bool bottomCap=true,const LLVector3* origin=nullptr,
                  const LLVector3* xAxis=nullptr,const LLVector3* yAxis=nullptr)
{
 using AeloCollectibles::Slot;
 const auto product=AeloCollectibles::find(id);
 if(!product||outer.isEmpty())return false;
 if(alpha<=0.f)return true;
 auto panel=outer;
 if(!sample&&product.slot==Slot::Name)panel.stretch(-AurexaChat::nameArtGutter);
 if(panel.isEmpty())return true;
 const auto size=product.plate();
 const F32 w=F32(panel.getWidth()),h=F32(panel.getHeight());
 const bool bundle=product.slot==Slot::Bundle;
 const auto area=sample||bundle||product.slot==Slot::Border
     ? AeloCollectibles::fit(w,h,F32(size.w)/F32(size.h)) : AeloCollectibles::Area{0.f,0.f,w,h};
 const F32 left=F32(panel.mLeft)+area.x,top=F32(panel.mTop)-area.y;
 const bool play=allowMotion&&animated();
 if(bundle){
  // Each layer samples a different atlas. Resolve and finish it before the next bind.
  const F32 k=area.w/720.f;
  const auto layer=[&](const char* suffix,F32 x,F32 y,F32 width,F32 height){
   const LLRect rect(ll_round(left+x*k),ll_round(top-y*k),ll_round(left+(x+width)*k),ll_round(top-(y+height)*k));
   illustration(std::string(product.set->id)+suffix,rect,alpha,true,play,true,true,origin,xAxis,yAxis);
  };
  if(product.set->slots&(1<<static_cast<int>(Slot::Card))){
   layer("_banner",40.f,22.f,640.f,160.f);
   layer("_card",478.f,204.f,202.f,303.f);
   layer("_border",135.f,196.f,208.f,208.f);
   layer("_nametag",40.f,416.f,412.f,103.f);
  }else{
   layer("_banner",40.f,48.f,640.f,160.f);
   layer("_border",36.f,243.f,234.f,234.f);
   layer("_nametag",290.f,311.f,392.f,98.f);
  }
  return true;
 }
 const bool wide=product.slot==Slot::Banner,ring=product.slot==Slot::Border,tag=product.slot==Slot::Name;
 const S32 side=wide?2048:1024;
 const char* file=wide?product.set->scene:ring?product.set->ring:tag?product.set->tag:product.set->file;
 const AeloDecorationData::Entry sheet{file,file,"",false,side,side,{},{},"studio"};
 // Reduced motion can display the authored cover without decoding a film.
 const bool small=sample&&((wide&&area.w<=256.f)||(ring&&area.w<=72.f));
 const auto* atlas=!play&&(sample||wide||ring||tag)?nullptr:resource(sheet,small?side/2:side);
 const auto still=atlas?LLUIImagePtr{}:preview(id);
 LLTexture* texture=atlas?atlas->texture.get():(still?still->getImage().get():nullptr);
 if(!texture||!gGL.getTexUnit(0)->bind(texture))return true;
 if(atlas)gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
 else gGL.setSceneBlendType(LLRender::BT_ALPHA);
 const auto point=[&](F32 x,F32 y,F32 u,F32 v){
  gGL.texCoord2f(u,v);
  if(origin){
   const auto pos=*origin+*xAxis*(left+x)+*yAxis*(top-y);
   gGL.vertex3fv(pos.mV);
  }else gGL.vertex2f(left+x,top-y);
 };
 const auto quad=[&](const AeloCollectibles::Area& dst,F32 u0,F32 v0,F32 u1,F32 v1,F32 opacity){
  if(dst.mirror)std::swap(u0,u1);
  const F32 weight=alpha*opacity,white=atlas?weight:1.f;
  gGL.color4f(white,white,white,weight);
  const F32 l=dst.x,r=dst.x+dst.w,t=dst.y,b=dst.y+dst.h;
  point(l,b,u0,v1);point(r,b,u1,v1);point(r,t,u1,v0);
  point(l,b,u0,v1);point(r,t,u1,v0);point(l,t,u0,v0);
 };
 gGL.begin(LLRender::TRIANGLES);
 if(atlas){
  const F32 unit=1.f/F32(side),halfTexel=.5f/F32(atlas->width);
  AeloCollectibles::compose(product,area.w,area.h,LLFrameTimer::getElapsedSeconds(),play,topCap,bottomCap,
   [&](const AeloCollectibles::Cell& cell,const AeloCollectibles::Area& dest,F32 opacity){
    // Half-texel gutters prevent filtering the neighbouring frame into this one.
    const F32 du=llmin(halfTexel,cell.w*.5f*unit),dv=llmin(halfTexel,cell.h*.5f*unit);
    quad(dest,cell.x*unit+du,1.f-cell.y*unit-dv,
         (cell.x+cell.w)*unit-du,1.f-(cell.y+cell.h)*unit+dv,opacity);
   });
 }else{
  auto uv=still->getClipRegion();
  if(wide){
   const F32 ratio=area.w/(area.h*4.f);
   const F32 dx=uv.getWidth()*.5f*(1.f-llmin(ratio,1.f));
   const F32 dy=uv.getHeight()*.5f*(1.f-llmin(1.f/ratio,1.f));
   uv.mLeft+=dx;uv.mRight-=dx;uv.mTop-=dy;uv.mBottom+=dy;
  }
  if(tag && area.w>4.f*area.h){
   const F32 l=area.h, r=1.5f*area.h;
   const F32 u=uv.mLeft+.25f*uv.getWidth(), v=uv.mLeft+.625f*uv.getWidth();
   quad({0.f,0.f,l,area.h},uv.mLeft,uv.mTop,u,uv.mBottom,1.f);
   quad({l,0.f,area.w-l-r,area.h},u,uv.mTop,v,uv.mBottom,1.f);
   quad({area.w-r,0.f,r,area.h},v,uv.mTop,uv.mRight,uv.mBottom,1.f);
  }else{
   const auto dest=tag?AeloCollectibles::fit(area.w,area.h,4.f):AeloCollectibles::Area{0.f,0.f,area.w,area.h};
   quad(dest,uv.mLeft,uv.mTop,uv.mRight,uv.mBottom,1.f);
  }
 }
 gGL.end();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
 gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
 return true;
}
}
bool bannerPreview(std::string_view id,const LLRect& outer,F32 alpha,bool allowMotion)
{
 if(const auto p=AeloCollectibles::find(id);p&&p.slot==AeloCollectibles::Slot::Banner)
  return illustration(id,outer,alpha,true,allowMotion);
 const auto* banner=bannerRecord(id);if(!banner||outer.isEmpty())return false;
 const F32 scale=llmin(F32(outer.getWidth())/F32(banner->art.width),F32(outer.getHeight())/F32(banner->art.height));
 const S32 width=llmax(1,ll_round(F32(banner->art.width)*scale)),height=llmax(1,ll_round(F32(banner->art.height)*scale));
 const S32 left=outer.mLeft+(outer.getWidth()-width)/2,bottom=outer.mBottom+(outer.getHeight()-height)/2;
 const LLRect fitted(left,bottom+height,left+width,bottom);const LLLocalClipRect clip(outer);
 const auto images=bannerPictures(*banner,fitted);
 if(images.background.texture)bannerScene(*banner,fitted,images.background,alpha,allowMotion,images.subject);
 return true;
}
bool profilePreview(std::string_view id,const LLRect& outer,F32 alpha,bool allowMotion)
{
 if(illustration(id,outer,alpha,true,allowMotion))return true;
 const auto* scene=profileSceneRecord(id);const auto* art=artworkRecord(id);
 if(!scene||!art||outer.isEmpty())return false;
 const F32 scale=llmin(F32(outer.getWidth())/F32(art->width),F32(outer.getHeight())/F32(art->height));
 const S32 width=llmax(1,ll_round(F32(art->width)*scale)),height=llmax(1,ll_round(F32(art->height)*scale));
 const S32 left=outer.mLeft+(outer.getWidth()-width)/2,bottom=outer.mBottom+(outer.getHeight()-height)/2;
 const LLRect fitted(left,bottom+height,left+width,bottom);const LLLocalClipRect clip(outer);
 const F32 density=llmax(LLRender::sUIGLScaleFactor.mV[0],LLRender::sUIGLScaleFactor.mV[1]);
 Picture image;
 // Preview tiles have their own optical budget; twelve small frame previews
 // must not each allocate a full-resolution profile texture.
 const S32 pixels=llceil(F32(llmax(width,height))*density*1.25f);
 if(auto* loaded=resource(*art,pixels))image={loaded->texture.get(),loaded->u,loaded->v,true,loaded->texture};
 else if(const auto still=preview(id);still&&still->getImage().notNull()){
  const auto uv=still->getClipRegion();image={still->getImage().get(),uv.mRight,uv.mTop,false};
 }
 const auto images=profilePictures(*art,*scene,image,pixels);
 if(images.background.texture)profileArtwork(*art,*scene,fitted,images.background,alpha,allowMotion&&animated(),true,nullptr,nullptr,nullptr,images.subject);
 return true;
}
bool draw(std::string_view id,const LLRect& outer,F32 alpha,bool topCap,bool bottomCap)
{
 if(illustration(id,outer,alpha,false,true,topCap,bottomCap))return true;
 const auto* art=artworkRecord(id);if(!art||outer.isEmpty())return false;
 const LLLocalClipRect clip(outer);
 if(const auto* banner=bannerRecord(id)){
  const auto images=bannerPictures(*banner,outer);
  if(images.background.texture)bannerScene(*banner,outer,images.background,alpha,true,images.subject);
  return true;
 }
 const auto image=picture(*art,outer);if(!image.texture)return true;
 if(const auto* scene=profileSceneRecord(id)){
  const bool border=std::string_view(art->kind)=="border";
  const auto images=profilePictures(*art,*scene,image,optical(*art,outer));
  LLRect fitted=border?rectangle(AeloDecorationGeometry::borderBounds(*art,geometry(outer))):outer;
  if(std::string_view(art->kind)=="card")fitted.stretch(6);
  profileArtwork(*art,*scene,fitted,images.background,alpha,animated(),border,nullptr,nullptr,nullptr,images.subject);return true;
 }
 AeloNativePremium::MotionScope material(art->motion,outer,LLFrameTimer::getElapsedSeconds(),animated(),true,art->chat?.35f:.6f);
 if(!gGL.getTexUnit(0)->bind(image.texture))return true;
 gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
 AeloNativePremium::setActiveMotion(nullptr,1.f,1.f); // decorations have no motion map
 AeloDecorationGeometry::compose(*art,geometry(outer),topCap,bottomCap,[&](auto r,F32 u0,F32 v0,F32 u1,F32 v1){
  AeloNativePremium::quad(rectangle(r),u0*image.u,v0*image.v,u1*image.u,v1*image.v,alpha,LLColor4::white,true);
 });
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
 return true;
}
bool world(std::string_view id,const LLRect& outer,const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,F32 alpha)
{
 if(illustration(id,outer,alpha,false,true,true,true,&origin,&xAxis,&yAxis))return true;
 const auto* art=artworkRecord(id);if(!art||outer.isEmpty())return false;
 const auto image=picture(*art,outer);if(!image.texture)return true;
 if(const auto* scene=profileSceneRecord(id)){
  const bool border=std::string_view(art->kind)=="border";
  const auto images=profilePictures(*art,*scene,image,optical(*art,outer));
  profileArtwork(*art,*scene,border?rectangle(AeloDecorationGeometry::borderBounds(*art,geometry(outer))):outer,images.background,alpha,animated(),border,&origin,&xAxis,&yAxis,images.subject);return true;
 }
 const bool motion=animated();
 AeloNativePremium::MotionScope material(art->motion,outer,LLFrameTimer::getElapsedSeconds(),motion,false,.6f);
 if(!gGL.getTexUnit(0)->bind(image.texture))return true;
 gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
 gGL.begin(LLRender::TRIANGLES);
 AeloDecorationGeometry::compose(*art,geometry(outer),true,true,[&](auto r,F32 u0,F32 v0,F32 u1,F32 v1){
  const S32 columns=motion?llclamp(r.width()/32,1,6):1,rows=motion?llclamp(r.height()/24,1,3):1;
  const auto vertex=[&](F32 u,F32 v){
   const F32 x=F32(r.left)+u*F32(r.width()),y=F32(r.bottom)+v*F32(r.height());
   const auto motion=AeloNativePremium::motionAt(x,y);
   const F32 pin=std::sin(F_PI*u)*std::sin(F_PI*v);
   gGL.color4f(alpha*motion.light,alpha*motion.light,alpha*motion.light,alpha);
   gGL.texCoord2f((u0+llclamp(u+motion.du*pin,0.f,1.f)*(u1-u0))*image.u,
                 (v0+llclamp(v+motion.dv*pin,0.f,1.f)*(v1-v0))*image.v);
   const auto p=origin+xAxis*(x+motion.dx)+yAxis*(y+motion.dy);gGL.vertex3fv(p.mV);
  };
  for(S32 row=0;row<rows;++row)for(S32 col=0;col<columns;++col){
   const F32 l=F32(col)/F32(columns),rgt=F32(col+1)/F32(columns),b=F32(row)/F32(rows),t=F32(row+1)/F32(rows);
   vertex(l,b);vertex(rgt,b);vertex(rgt,t);vertex(l,b);vertex(rgt,t);vertex(l,t);
  }
 });
 gGL.end();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
 return true;
}
}

// A profile's own background: the painting itself and what drifts in it.
AeloProfileSkin::Painting AeloProfileSkin::painting(const char* file)
{
 const AeloDecorationData::Entry art{file,file,"",false,1024,724,{},{},"backdrop"};
 const auto* image=AeloDecorationArt::resource(art,1024);
 if(!image||image->width<1||image->height<1)return {};
 // The rest of its texture is empty: half a dot in keeps that off the edges.
 return {image->texture,image->u-.5f*image->u/F32(image->width),image->v-.5f*image->v/F32(image->height),image->width,image->height};
}
void AeloProfileSkin::specks(std::string_view card,const LLRect& area,F32 alpha)
{
 const auto product=AeloCollectibles::find(card);
 if(!product||product.slot!=AeloCollectibles::Slot::Card||alpha<=0.f||area.getWidth()<120||area.getHeight()<120)return;
 const char* file=product.set->file;
 const auto* atlas=AeloDecorationArt::resource({file,file,"",false,1024,1024,{},{},"studio"},1024);
 if(!atlas||!gGL.getTexUnit(0)->bind(atlas->texture.get()))return;
 const std::string_view id=product.set->id;
 const bool fall=product.set->family==3||id=="sumi_dawn"||id=="rainy_day_records"||id=="sugar_flurry";
 const F64 now=AeloDecorationArt::animated()?F64(LLFrameTimer::getElapsedSeconds()):0.;
 const F32 w=F32(area.getWidth()),h=F32(area.getHeight()),half=.5f/F32(atlas->width);
 // The set's own small piece, at its own size, never blown up.
 constexpr AeloCollectibles::Cell cell{916,768,64,64};
 const F32 l=F32(cell.x)/1024.f+half,r=F32(cell.x+cell.w)/1024.f-half,t=1.f-F32(cell.y)/1024.f-half,b=1.f-F32(cell.y+cell.h)/1024.f+half;
 const LLLocalClipRect clip(area);
 gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
 gGL.begin(LLRender::TRIANGLES);
 const S32 count=llclamp(ll_round(w*h/36000.f),4,18);
 for(S32 i=0;i<count;++i){
  // Each takes its own time across, and sways a little on the way.
  const F32 lane=std::fmod(.07f+F32(i)*.618f,1.f),pace=15.f+9.f*std::fmod(F32(i)*.383f,1.f);
  const F32 way=F32(std::fmod(now/F64(pace)+F64(i)*.271,1.)),size=9.f+9.f*std::fmod(F32(i)*.727f,1.f);
  const F32 x=F32(area.mLeft)+lane*w+10.f*std::sin(F_TWO_PI*(way*2.f+lane)),y=F32(area.mBottom)+(fall?1.f-way:way)*h;
  const F32 lit=alpha*.8f*std::sin(F_PI*way),s=.5f*size;
  gGL.color4f(lit,lit,lit,lit);
  const auto at=[&](F32 px,F32 py,F32 u,F32 v){gGL.texCoord2f(u,v);gGL.vertex2f(px,py);};
  at(x-s,y-s,l,b);at(x+s,y-s,r,b);at(x+s,y+s,r,t);
  at(x-s,y-s,l,b);at(x+s,y+s,r,t);at(x-s,y+s,l,t);
 }
 gGL.end();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
 gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
}
