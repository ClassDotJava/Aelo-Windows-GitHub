/** Decode artwork off-thread; upload bounded complete theme sets on main. */
#include "llviewerprecompiledheaders.h"
#include "llaelonativepremiumloader.h"
#include "llaelonativepremium.h"
#include "llaelonativepixels.h"
#include "llaeloartdownloads.h"
#include "llnotificationsutil.h"
#include "llstartup.h"
#include "llaelonativecursorpixels.h"
#include "llaelopixelblushcursor.h"
#include "llaeloeditorialcursor.h"
#include "llaelocraftedcursor.h"
#include "llaelopremiumreferencepixels.h"
#include "llaurexaglass.h"
#include "llimagepng.h"
#include "llviewertexture.h"
#include "lldir.h"
#include "llfile.h"
#include "llviewercontrol.h"
#include "llviewershadermgr.h"
#include "llglslshader.h"
#include <cmath>
#include "workqueue.h"
#include <cstring>
#include <memory>
#include <atomic>
#include <set>

namespace AeloNativePremium
{
namespace
{
std::string requested;
U64 generation=0;
U32 uploadFrame=~U32(0);
bool decoding=false;
S32 failedAttempts=0;
F64 nextRetry=0.;
struct Decoded
{
    struct Original { LLPointer<LLImageRaw> raw;S32 width=0,height=0,fullWidth=0,fullHeight=0;LLColor4 average=LLColor4::black,darkPatch=LLColor4::black,lightPatch=LLColor4::black; };
    std::array<Original,AeloAtelier::Count> atelier;
    // Motion maps (optional): one per sheet tile, and for the compass and dock originals.
    struct Map { LLPointer<LLImageRaw> raw;S32 width=0,height=0; };
    std::array<Map,16> tileMaps;
    std::array<Map,3> originalMaps;
    std::array<LLPointer<LLImageRaw>,16> tiles;
    std::array<S32,16> width{},height{};
    std::array<std::array<F32,4>,16> content{};
    std::array<std::vector<std::array<F32,2>>,4> outlines;
    std::array<std::array<LLPointer<LLImageRaw>,buttonSizes.size()>,4> buttons;
    std::array<Original,3> originals;
    std::array<Original,4> pixelChrome;
    bool pixelBlush=false;
    std::array<Original,4> editorial;
    bool contactEditorial=false;
    std::array<Original,6> crafted;
    bool craftedTheme=false;
    std::array<Original,6> reference;
    Original headerCards;
    Original authoredKeys;
    Original dockLayers;
    bool referenceTheme=false;
    AeloCursors::GeneratedArtwork cursor;
    bool valid=false;
    std::string error;
    // Pictures this theme needs that are not on disk yet, and ones that are
    // but no longer read as pictures (llaeloartdownloads.h).
    std::vector<std::string> missing,unreadable;
};
struct Upload
{
    Decoded decoded;
    Artwork result;
    std::string id;
    U64 generation=0;
    S32 next=0;
};
std::unique_ptr<Upload> pending;
struct Resident { Artwork art;AeloCursors::GeneratedArtwork cursor; };
// One previous complete theme makes back-and-forth selection immediate. Never
// display it under a different ID, and never retain an unbounded theme cache.
Resident previous;
std::shared_ptr<std::atomic<bool>> decodeCancelled;
void failLoad(const std::string& id,const std::string& reason)
{
    pending.reset();decoding=false;artworkLoadFailed=true;
    failedAttempts=llmin(failedAttempts+1,6);
    const S32 delay=llmin(30,1<<(failedAttempts-1));
    nextRetry=LLFrameTimer::getElapsedSeconds()+F64(delay);
    LL_WARNS("AeloTheme")<<"Native artwork load failed for "<<id<<": "<<reason
        <<"; retry in "<<delay<<"s"<<LL_ENDL;
}
void cancelDecode()
{
    if(decodeCancelled)decodeCancelled->store(true,std::memory_order_relaxed);
    decodeCancelled.reset();
}
// Premium art is not in the installer: it downloads the first time its theme is
// picked. A worker only looks at the disk. A picture that is not here yet, or
// that no longer reads, is noted so the main thread can fetch it and decode again.
struct ArtNotes { std::vector<std::string> missing,unreadable; };
thread_local ArtNotes* artNotes=nullptr;
std::string artPath(const std::string& name)
{
    auto path=AeloArtDownloads::local(name);
    if(!path.empty())return path;
    if(artNotes&&AeloArtDownloads::listed(name))artNotes->missing.push_back(name);
    return gDirUtilp->getExpandedFilename(LL_PATH_SKINS,"default","textures",name);
}
void artUnreadable(const std::string& name)
{
    if(artNotes&&AeloArtDownloads::listed(name))artNotes->unreadable.push_back(name);
}
Decoded::Original readOriginal(const std::string& name,const std::array<int,4>& crop,bool material,std::string& error,U32 alphaFloor=2,LLPointer<LLImageRaw>* sharedSource=nullptr)
{
    if(name.empty())return {};
    const auto fail=[&](const char* reason){error=name+": "+reason;return Decoded::Original{};};
    const auto damaged=[&](const char* reason){artUnreadable(name);return fail(reason);};
    LLPointer<LLImageRaw> decoded=sharedSource?*sharedSource:nullptr;
    if(!decoded)
    {
    const auto path=artPath(name);
    llifstream input(path,std::ios::binary|std::ios::ate);
    if(!input)return fail("could not open PNG");
    const auto count=input.tellg();
    if(count<24||count>16*1024*1024)return damaged("PNG byte size outside budget");
    std::string bytes(size_t(count),'\0');input.seekg(0);
    if(!input.read(bytes.data(),std::streamsize(count)))return damaged("could not read complete PNG");
    AeloArtDownloads::unseal(bytes);
    LLPointer<LLImagePNG> png=new LLImagePNG;
    auto* compressed=png->allocateData(S32(bytes.size()));if(!compressed)return fail("compressed allocation failed");
    std::memcpy(compressed,bytes.data(),bytes.size());
    if(!png->updateData()||png->getWidth()<8||png->getHeight()<8||png->getWidth()>4096||png->getHeight()>4096)return damaged("invalid PNG header or dimensions");
    decoded=new LLImageRaw;
    if(!png->decode(decoded.get(),0.f)||(decoded->getComponents()!=3&&decoded->getComponents()!=4))return damaged("RGB/RGBA PNG decode failed");
    if(sharedSource)*sharedSource=decoded;
    }
    const S32 components=decoded->getComponents();
    const S32 fullW=decoded->getWidth(),fullH=decoded->getHeight();
    const bool cropped=crop[2]>crop[0]&&crop[3]>crop[1];
    const S32 left=cropped?llclamp(crop[0],0,fullW-1):0,top=cropped?llclamp(crop[1],0,fullH-1):0;
    const S32 right=cropped?llclamp(crop[2],left+1,fullW):fullW,bottom=cropped?llclamp(crop[3],top+1,fullH):fullH;
    AeloNativePixels::Image image{right-left,bottom-top,{}};
    image.rgba.resize(size_t(image.width)*size_t(image.height)*4);
    const auto* source=decoded->getData();
    for(S32 y=0;y<image.height;++y)for(S32 x=0;x<image.width;++x)
    {
        const size_t src=(size_t(fullH-bottom+y)*size_t(fullW)+size_t(left+x))*size_t(components);
        const size_t dst=(size_t(y)*size_t(image.width)+size_t(x))*4;
        const U32 original=components==3?255u:U32(source[src+3]);
        const U32 alpha=original<=alphaFloor?0u:alphaFloor>2?(original-alphaFloor)*255u/(255u-alphaFloor):original;
        for(size_t channel=0;channel<3;++channel)image.rgba[dst+channel]=U8((U32(source[src+channel])*alpha+127u)/255u);
        image.rgba[dst+3]=U8(alpha);
    }
    const S32 budget=material?512:2048;
    if(llmax(image.width,image.height)>budget)
    {
        const F32 scale=F32(budget)/F32(llmax(image.width,image.height));
        image=AeloNativePixels::resize(image,llmax(1,ll_round(F32(image.width)*scale)),llmax(1,ll_round(F32(image.height)*scale)),true);
    }
    if(!AeloNativePixels::valid(image))return fail("material/artwork resample returned an invalid buffer");
    Decoded::Original result;
    result.width=image.width;result.height=image.height;result.fullWidth=fullW;result.fullHeight=fullH;
    std::array<F64,3> sums{};F64 alphaSum=0.;
    std::array<std::array<F64,4>,64> patches{};
    for(size_t pixel=0;pixel<image.rgba.size();pixel+=4)
    {
        alphaSum+=F64(image.rgba[pixel+3]);
        for(size_t channel=0;channel<3;++channel)sums[channel]+=F64(image.rgba[pixel+channel]);
        const size_t position=pixel/4;
        const size_t patch=(position/size_t(image.width))*8/size_t(image.height)*8+
            (position%size_t(image.width))*8/size_t(image.width);
        for(size_t channel=0;channel<4;++channel)patches[patch][channel]+=F64(image.rgba[pixel+channel]);
    }
    if(alphaSum>0.)result.average=LLColor4(F32(sums[0]/alphaSum),F32(sums[1]/alphaSum),F32(sums[2]/alphaSum),1.f);
    F64 darkest=2.,lightest=-1.;
    for(const auto& patch:patches)if(patch[3]>0.)
    {
        const LLColor4 color(F32(patch[0]/patch[3]),F32(patch[1]/patch[3]),F32(patch[2]/patch[3]),1.f);
        const F64 value=.2126*color.mV[0]+.7152*color.mV[1]+.0722*color.mV[2];
        if(value<darkest){darkest=value;result.darkPatch=color;}
        if(value>lightest){lightest=value;result.lightPatch=color;}
    }
    result.raw=new LLImageRaw(U16(image.width),U16(image.height),4);
    if(!result.raw->getData())return fail("raw allocation failed");
    std::memcpy(result.raw->getData(),image.rgba.data(),image.rgba.size());
    result.raw->expandToPowerOfTwo(2048,false);
    return result;
}
// A motion map is data, not artwork: exact values, no premultiplying, no
// resampling. Missing maps are fine; the theme keeps its existing motion.
LLPointer<LLImageRaw> readMotionMap(const std::string& name)
{
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_SKINS,"default","textures","aurexa/native-premium-motion/"+name);
    if(!LLFile::isfile(path))return nullptr;
    llifstream input(path,std::ios::binary|std::ios::ate);
    if(!input)return nullptr;
    const auto count=input.tellg();
    if(count<24||count>8*1024*1024)return nullptr;
    std::string bytes(size_t(count),'\0');input.seekg(0);
    if(!input.read(bytes.data(),std::streamsize(count)))return nullptr;
    LLPointer<LLImagePNG> png=new LLImagePNG;
    auto* compressed=png->allocateData(S32(bytes.size()));if(!compressed)return nullptr;
    std::memcpy(compressed,bytes.data(),bytes.size());
    if(!png->updateData()||png->getWidth()<8||png->getHeight()<8||png->getWidth()>2048||png->getHeight()>2048)return nullptr;
    LLPointer<LLImageRaw> decoded=new LLImageRaw;
    if(!png->decode(decoded.get(),0.f)||decoded->getComponents()<3)return nullptr;
    return decoded;
}
// Cut a region out of a map (rows run bottom-up, like the art) and pad it to a
// power of two, keeping its real size for the UV extent.
Decoded::Map cutMotionMap(const LLImageRaw& map,S32 left,S32 bottom,S32 width,S32 height)
{
    Decoded::Map result;
    const S32 mapW=map.getWidth(),mapH=map.getHeight(),components=map.getComponents();
    left=llclamp(left,0,mapW-1);bottom=llclamp(bottom,0,mapH-1);
    width=llclamp(width,1,mapW-left);height=llclamp(height,1,mapH-bottom);
    result.raw=new LLImageRaw(U16(width),U16(height),4);
    auto* target=result.raw->getData();
    if(!target){result.raw=nullptr;return result;}
    const auto* source=map.getData();
    for(S32 y=0;y<height;++y)for(S32 x=0;x<width;++x)
    {
        const size_t src=(size_t(bottom+y)*size_t(mapW)+size_t(left+x))*size_t(components);
        const size_t dst=(size_t(y)*size_t(width)+size_t(x))*4;
        for(size_t c=0;c<3;++c)target[dst+c]=source[src+c];
        target[dst+3]=255;
    }
    result.width=width;result.height=height;
    result.raw->expandToPowerOfTwo(1024,false);
    return result;
}
Decoded::Map readOriginalMotionMap(const Decoded::Original& art, const std::string& name,
                                  const std::array<int,4>& crop)
{
    if (!art.raw || art.fullWidth <= 0 || art.fullHeight <= 0) return {};
    const auto map = readMotionMap(name);
    if (!map) return {};

    const F32 scaleX = F32(map->getWidth()) / F32(art.fullWidth);
    const F32 scaleY = F32(map->getHeight()) / F32(art.fullHeight);
    const bool cropped = crop[2] > crop[0] && crop[3] > crop[1];
    const S32 left = cropped ? crop[0] : 0;
    const S32 top = cropped ? crop[1] : 0;
    const S32 right = cropped ? crop[2] : art.fullWidth;
    const S32 bottom = cropped ? crop[3] : art.fullHeight;
    return cutMotionMap(*map, ll_round(F32(left) * scaleX), ll_round(F32(art.fullHeight - bottom) * scaleY),
                        llmax(1, ll_round(F32(right - left) * scaleX)), llmax(1, ll_round(F32(bottom - top) * scaleY)));
}
void readHeaderCards(Decoded& result,const std::string& id)
{
    const auto* theme=AeloReferenceHeader::find(id);
    if(!theme)return;
    std::string error;
    auto cards=readOriginal(theme->file,{0,0,0,0},false,error);
    if(cards.raw && cards.width==theme->atlasWidth && cards.height==theme->atlasHeight){
        result.headerCards=std::move(cards);
    }
    else LL_WARNS("AeloTheme")<<id<<" using the original top bar; could not load "<<theme->file<<": "<<error<<LL_ENDL;
}
Decoded read(const std::string& path,const std::string& id,const std::shared_ptr<std::atomic<bool>>& stop)
{
    const auto fail=[&](const char* reason){Decoded result;result.error=path+": "+reason;return result;};
    const auto damaged=[&](const char* reason){artUnreadable(path);return fail(reason);};
    if(stop->load(std::memory_order_relaxed))return {};
    if(AeloAtelier::find(id))
    {
        Decoded result;
        for(std::size_t i=0;i<result.atelier.size();++i)
        {
            if(stop->load(std::memory_order_relaxed))return {};
            const auto& sheet=AeloAtelier::sheets[i];
            const auto file="aurexa/premium-atelier/"+id+"/"+sheet.file+".png";
            auto& image=result.atelier[i];
            image=readOriginal(file,{0,0,0,0},false,result.error);
            if(!image.raw)return result;
            if(image.width!=sheet.width || image.height!=sheet.height)
            {
                result.error=file+": unexpected animation grid dimensions";
                return result;
            }
        }
        const auto& badge=result.atelier[AeloAtelier::Badge].raw;
        result.cursor=AeloNativePixels::atelierCursors(id,badge->getData(),badge->getWidth(),badge->getHeight());
        result.valid=true;
        return result;
    }
    if(const auto* profile=AeloReference::find(id))
    {
        Decoded result;result.referenceTheme=true;LLPointer<LLImageRaw> master,controls;
        for(std::size_t i=0;i<result.reference.size();++i)
        {
            if(stop->load(std::memory_order_relaxed))return {};
            if(i==1)readHeaderCards(result,id);
            const auto c=AeloReference::sourceCrop(*profile,int(i));
            const bool secondary=profile->secondary[0]&&(i==1||i==4);
            const bool separateDock=i==0 && profile->dockFile[0];
            auto* shared=separateDock?nullptr:secondary?&controls:&master;
            result.reference[i]=readOriginal(AeloReference::fileFor(*profile,int(i)),{c.left,c.top,c.right,c.bottom},false,result.error,16,shared);
            if(separateDock && (!result.reference[i].raw || result.reference[i].fullWidth!=c.width() ||
                                result.reference[i].fullHeight!=c.height()))
            {
                LL_WARNS("AeloTheme")<<id<<" using the master dock crop for "<<profile->dockFile<<LL_ENDL;
                result.error.clear();
                const auto base=profile->art[0];
                result.reference[i]=readOriginal(profile->file,{base.left,base.top,base.right,base.bottom},
                    false,result.error,16,&master);
            }
            if(!result.reference[i].raw){
                if(i==1 && result.headerCards.raw){result.error.clear();continue;}
                return result;
            }
            auto* pixels=result.reference[i].raw->getData();
            const std::size_t count=std::size_t(result.reference[i].raw->getWidth())*std::size_t(result.reference[i].raw->getHeight())*4;
            if(i<5)AeloReferencePixels::cleanFringe(pixels,result.reference[i].raw->getWidth(),result.reference[i].raw->getHeight(),i==4?64:1024);
            if(i==5)AeloReferencePixels::glyphMask(pixels,count);
            if(i==4&&!profile->secondary[0])AeloReferencePixels::keyMaterial(pixels,count,*profile);
        }
        const auto& c=profile->art[6];auto cursor=readOriginal(profile->file,{c.left,c.top,c.right,c.bottom},false,result.error,16,&master);
        if(!cursor.raw)return result;
        AeloNativePixels::Image pointer{cursor.width,cursor.height,{}};pointer.rgba.resize(std::size_t(pointer.width)*std::size_t(pointer.height)*4);
        for(S32 y=0;y<pointer.height;++y)std::memcpy(pointer.rgba.data()+std::size_t(y)*std::size_t(pointer.width)*4,
            cursor.raw->getData()+std::size_t(y)*std::size_t(cursor.raw->getWidth())*4,std::size_t(pointer.width)*4);
        const AeloNativePixels::Tip tip{id.c_str(),0.,0.};result.cursor=AeloNativePixels::cursors(pointer,id,&tip);
        if(result.cursor.theme.empty()){result.error="reference cursor has no visible pointer";return result;}
        if(id=="koi_garden")
        {
            std::string optionalError;
            auto wings=readOriginal(profile->file,{160,904,672,1032},false,optionalError,16,&master);
            if(wings.raw && wings.width==512 && wings.height==128 && wings.raw->getWidth()==512)
            {
                const auto* pixels=wings.raw->getData();
                AeloNativePixels::dragonflyPoses(result.cursor,{512,128,{pixels,pixels+512*128*4}});
            }
        }
        const auto* original=AeloNativeOriginals::find(id);if(!original)return fail("missing approved compass registration");
        if (stop->load(std::memory_order_relaxed)) return {};
        std::string keyError;
        result.authoredKeys=readOriginal(profile->keyAtlas,{0,0,0,0},false,keyError);
        if (result.authoredKeys.width != 1024 || result.authoredKeys.height != 1024)
        {
            LL_WARNS("AeloTheme") << id << " using live button artwork; invalid reference key atlas: " << keyError << LL_ENDL;
            result.authoredKeys = {};
        }
        const auto dockAtlas = AeloDockMotion::atlas(id);
        if (dockAtlas.file)
        {
            std::string error;
            auto layers = readOriginal(dockAtlas.file, {0,0,0,0}, false, error);
            if (layers.width == dockAtlas.width && layers.height == dockAtlas.height)
                result.dockLayers = std::move(layers);
            else
                LL_WARNS("AeloTheme") << id << " using the static dock; invalid animation layers: " << error << LL_ENDL;
        }
        result.originals[0]=readOriginal(original->compass,original->compassCrop,false,result.error);
        result.originalMaps[0]=readOriginalMotionMap(result.originals[0], id+"-compass.png", original->compassCrop);
        result.valid=bool(result.originals[0].raw);return result;
    }
    if(const auto material=AeloCrafted::theme(id);material!=AeloCrafted::Theme::None)
    {
        Decoded result;result.craftedTheme=true;const auto& art=AeloCrafted::assets(material);
        for(std::size_t i=0;i<art.size();++i)
        {
            if(stop->load(std::memory_order_relaxed))return {};
            result.crafted[i]=readOriginal(art[i].file,art[i].crop,false,result.error,i==5?2:16);
            if(!result.crafted[i].raw)return result;
        }
        readHeaderCards(result,id);
        result.cursor=AeloCrafted::cursors(material);result.valid=true;return result;
    }
    if(id=="contact_sheet")
    {
        Decoded result;result.contactEditorial=true;
        for(std::size_t i=0;i<result.editorial.size();++i)
        {
            if(stop->load(std::memory_order_relaxed))return {};
            const auto& asset=AeloEditorial::assets[i];
            result.editorial[i]=readOriginal(asset.file,asset.crop,false,result.error);
            if(!result.editorial[i].raw)return result;
        }
        readHeaderCards(result,id);
        result.cursor=AeloEditorial::cursors();result.valid=true;return result;
    }
    if(id=="pixel_blush")
    {
        Decoded result;result.pixelBlush=true;
        for(std::size_t i=0;i<result.pixelChrome.size();++i)
        {
            if(stop->load(std::memory_order_relaxed))return {};
            result.pixelChrome[i]=readOriginal("aurexa/pixel-blush/chrome.png",AeloPixelBlush::chromeCrops[i],false,result.error);
            if(!result.pixelChrome[i].raw)return result;
        }
        readHeaderCards(result,id);
        result.cursor=AeloPixelBlush::cursors();result.valid=true;return result;
    }
    llifstream input(artPath(path),std::ios::binary|std::ios::ate);
    if(!input)return fail("could not open master PNG");
    const auto count=input.tellg();
    if(count<24||count>8*1024*1024)return damaged("master PNG byte size outside budget");
    std::string bytes(size_t(count),'\0');
    input.seekg(0);
    if(!input.read(bytes.data(),std::streamsize(count)))return damaged("could not read master PNG");
    AeloArtDownloads::unseal(bytes);
    LLPointer<LLImagePNG> png=new LLImagePNG;
    auto* data=png->allocateData(S32(bytes.size()));
    if(!data)return fail("master compressed allocation failed");
    std::memcpy(data,bytes.data(),bytes.size());
    if(!png->updateData()||png->getWidth()<256||png->getWidth()>2048||
        png->getWidth()!=png->getHeight())return damaged("invalid master PNG header or dimensions");
    LLPointer<LLImageRaw> master=new LLImageRaw;
    if(!png->decode(master.get(),0.f)||master->getComponents()!=4)return damaged("master RGBA decode failed");
    const S32 width=master->getWidth(),height=master->getHeight();
    Decoded result;
    const bool hazy=id=="sakura_daydream"||id=="sample_room"||id=="glasshouse";
    for(S32 index=0;index<16;++index)
    {
        if(stop->load(std::memory_order_relaxed))return {};
        const S32 column=index%4,row=3-index/4;
        const S32 left=column*width/4,bottom=row*height/4;
        const S32 w=(column+1)*width/4-left,h=(row+1)*height/4-bottom;
        auto& tile=result.tiles[size_t(index)];
        tile=new LLImageRaw(U16(w),U16(h),4);
        auto* target=tile->getData();
        if(!target)return {};
        const auto* source=master->getData();
        for(S32 y=0;y<h;++y)for(S32 x=0;x<w;++x)
        {
            const auto src=size_t(((bottom+y)*width+left+x)*4),dst=size_t((y*w+x)*4);
            // Generated transparent PNGs can carry a faint studio haze. Remove
            // it before alpha-correct sampling so no square matte follows a key.
            const U32 value=U32(source[src+3]);
            U32 alpha=value<=16?0u:(value-16u)*255u/239u;
            // Some sheets also carry a heavier grey haze: Sakura Daydream's
            // cloud, Sample Room's fog and Glasshouse's smudged button glass.
            // It reads as dirty smoke, so fade faint grey pixels out. Painted
            // rims are nearly opaque and keep every pixel.
            if(hazy&&alpha&&alpha<200)
            {
                const U32 r=source[src],g=source[src+1],b=source[src+2];
                const U32 top=llmax(r,llmax(g,b)),low=llmin(r,llmin(g,b));
                if((top-low)*100<=top*14)
                {
                    const F32 t=llclamp((F32(alpha)-110.f)/80.f,0.f,1.f);
                    alpha=U32(F32(alpha)*t*t*(3.f-2.f*t));
                }
            }
            for(S32 channel=0;channel<3;++channel)
                target[dst+size_t(channel)]=U8((U32(source[src+size_t(channel)])*alpha+127)/255);
            target[dst+3]=U8(alpha);
        }
        AeloNativePixels::Image original{w,h,std::vector<unsigned char>(target,target+size_t(w)*size_t(h)*4)};
        // End caps are single illustrated objects; discard isolated atlas
        // spill outside them. The connecting body's separate rails stay intact.
        if(index==4||index==5||(index>=8&&index<=10)||index==13||index==14)
        {
            AeloNativePixels::cleanOrnament(original);
            std::memcpy(target,original.rgba.data(),original.rgba.size());
        }
        result.content[size_t(index)]=AeloNativePixels::bounds(original);
        if(index<4)
        {
            result.outlines[size_t(index)]=AeloNativePixels::outline(original);
            for(size_t size=0;size<buttonSizes.size();++size)
            {
                if(stop->load(std::memory_order_relaxed))return {};
                const S32 pixels=buttonSizes[size];
                const auto small=AeloNativePixels::resize(original,pixels,pixels,true);
                if(small.rgba.empty())return {};
                auto& image=result.buttons[size_t(index)][size];
                image=new LLImageRaw(U16(pixels),U16(pixels),4);
                if(!image->getData())return {};
                std::memcpy(image->getData(),small.rgba.data(),small.rgba.size());
                image->expandToPowerOfTwo(256,false);
            }
            // Retain the full original frame as the high-DPI fallback. The old
            // 256-pixel ceiling discarded source detail from these 313/314px cells.
            result.width[size_t(index)]=w;result.height[size_t(index)]=h;
            tile->expandToPowerOfTwo(512,false);
        }
        else
        {
            result.width[size_t(index)]=w;result.height[size_t(index)]=h;
            tile->expandToPowerOfTwo(512,false);
        }

        // Non-control ornaments retain independent alpha-correct mip chains.
    }
    if(const auto map=readMotionMap(id+".png"))
    {
        // The same 4x4 cut as the artwork, in the map's own pixels.
        const S32 mapW=map->getWidth(),mapH=map->getHeight();
        for(S32 index=0;index<16;++index)
        {
            const S32 column=index%4,row=3-index/4;
            const S32 left=column*mapW/4,bottom=row*mapH/4;
            result.tileMaps[size_t(index)]=cutMotionMap(*map,left,bottom,(column+1)*mapW/4-left,(row+1)*mapH/4-bottom);
        }
    }
    if(const auto* original=AeloNativeOriginals::find(id))
    {
        if(stop->load(std::memory_order_relaxed))return {};
        result.originals[0]=readOriginal(original->compass,original->compassCrop,false,result.error);
        result.originals[1]=readOriginal(original->material,original->materialCrop,true,result.error);
        result.originals[2]=readOriginal(original->dock,original->dockCrop,false,result.error);
        if(!result.originals[1].raw||!result.originals[2].raw||
            (original->compass[0]&&!result.originals[0].raw))return result;
        // Compass and dock maps cover the whole source PNG; crop them the way
        // the artwork is cropped (crops are top-down; map rows are bottom-up).
        result.originalMaps[0]=readOriginalMotionMap(result.originals[0], id+"-compass.png", original->compassCrop);
        result.originalMaps[2]=readOriginalMotionMap(result.originals[2], id+"-dock.png", original->dockCrop);
    }
    // GUI tile 15 is now the redesigned icon key, not a cursor. Preserve the
    // established cursor artwork from the original master instead of turning
    // the pointer into a square button when this new set is selected.
    const auto oldName="aurexa/native-premium-v1/"+id+".png";
    auto legacy=readOriginal(oldName,{0,0,0,0},false,result.error);
    if(!legacy.raw)return result;
    const S32 left=3*legacy.width/4,bottom=0,w=legacy.width-left,h=legacy.height/4;
    AeloNativePixels::Image cursor{w,h,std::vector<unsigned char>(size_t(w)*size_t(h)*4)};
    const auto* cursorBytes=legacy.raw->getData();const S32 stride=legacy.raw->getWidth();
    for(S32 y=0;y<h;++y)for(S32 x=0;x<w;++x)
    {
        const size_t src=(size_t(bottom+y)*size_t(stride)+size_t(left+x))*4;
        const size_t dst=(size_t(y)*size_t(w)+size_t(x))*4;
        for(size_t c=0;c<4;++c)cursor.rgba[dst+c]=cursorBytes[src+c];
        if(id=="paper_district")
        {
            const U32 oldAlpha=cursor.rgba[dst+3];
            const U32 nextAlpha=oldAlpha<=208?0u:llmin(255u,(oldAlpha-208u)*255u/36u);
            for(size_t c=0;c<3;++c)cursor.rgba[dst+c]=oldAlpha?U8(U32(cursor.rgba[dst+c])*nextAlpha/oldAlpha):0;
            cursor.rgba[dst+3]=U8(nextAlpha);
        }
    }
    result.cursor=AeloNativePixels::cursors(cursor,id);
    result.valid=true;
    return result;
}
void upload(const std::string& id)
{
    if(!pending)return;
    if(pending->generation!=generation||pending->id!=id){pending.reset();return;}
    const U32 frame=LLFrameTimer::getFrameCount();
    if(frame==uploadFrame)return;
    uploadFrame=frame;
    if(AeloAtelier::find(id))
    {
        // Upload one sheet per frame. Never generate mips across animation cells.
        const auto i=std::size_t(pending->next++);
        auto& image=pending->decoded.atelier[i];
        auto texture=LLViewerTextureManager::getLocalTexture(image.raw.get(),false);
        if(!texture || !texture->hasGLTexture()){failLoad(id,"could not upload Atelier art");return;}
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);
        texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
        auto& picture=pending->result.atelier[i];
        picture.texture=texture.get();
        picture.usedU=F32(image.width)/F32(image.raw->getWidth());
        picture.usedV=F32(image.height)/F32(image.raw->getHeight());
        image.raw=nullptr;
        if(i+1<pending->result.atelier.size())return;
        pending->result.id=id;
        pending->result.texture=pending->result.atelier[AeloAtelier::Banner].texture;
        AeloCursors::publishGenerated(std::move(pending->decoded.cursor));
        pending->result.motion=artwork.motion;
        pending->result.readyAt=LLFrameTimer::getElapsedSeconds();
        artwork=std::move(pending->result);
        pending.reset();
        artworkLoadFailed=false;failedAttempts=0;nextRetry=0.;
        AeloAppearance::premiumArtPainted=true;
        return;
    }
    if(pending->decoded.headerCards.raw){
        auto& raw=pending->decoded.headerCards;
        auto texture=LLViewerTextureManager::getLocalTexture(raw.raw.get(),!pending->decoded.pixelBlush);
        if(texture && texture->hasGLTexture()){
            texture->setAddressMode(LLTexUnit::TAM_CLAMP);
            texture->setFilteringOption(pending->decoded.pixelBlush ? LLTexUnit::TFO_POINT : LLTexUnit::TFO_TRILINEAR);
            auto& picture=pending->result.reference[1];
            picture.texture=texture.get();
            picture.usedU=F32(raw.width)/F32(raw.raw->getWidth());
            picture.usedV=F32(raw.height)/F32(raw.raw->getHeight());
            pending->result.hasHeaderCards=true;
        }
        else LL_WARNS("AeloTheme")<<id<<" could not upload its illustrated header; using the original bar"<<LL_ENDL;
        raw.raw=nullptr;
        return;
    }
    if(pending->decoded.referenceTheme)
    {
        const auto i = std::size_t(pending->next++);
        const auto compassIndex = pending->result.reference.size();
        const auto keysIndex = compassIndex + 1;
        const auto dockLayerIndex = keysIndex + (pending->decoded.authoredKeys.raw ? 1u : 0u);
        const auto& map = pending->decoded.originalMaps[0];
        if (i <= compassIndex)
        {
            const auto& raw = i == compassIndex ? pending->decoded.originals[0] : pending->decoded.reference[i];
            if(i==1 && (pending->result.hasHeaderCards || !raw.raw))return;
            const bool glyphs = i == 5;
            auto texture = LLViewerTextureManager::getLocalTexture(raw.raw.get(), !glyphs);
            if (!texture || !texture->hasGLTexture()) {
                if(i!=1)failLoad(id,"could not upload premium reference artwork");
                return;
            }
            texture->setAddressMode(LLTexUnit::TAM_CLAMP);
            texture->setFilteringOption(glyphs ? LLTexUnit::TFO_BILINEAR : LLTexUnit::TFO_TRILINEAR);
            auto& picture = i == compassIndex ? pending->result.originals[0] : pending->result.reference[i];
            picture.texture = texture.get();
            picture.usedU = F32(raw.width) / F32(raw.raw->getWidth());
            picture.usedV = F32(raw.height) / F32(raw.raw->getHeight());
            picture.aspect = F32(raw.width) / F32(raw.height);
            if (i < compassIndex || pending->decoded.authoredKeys.raw || pending->decoded.dockLayers.raw || map.raw) return;
        }
        else if ((i == keysIndex && pending->decoded.authoredKeys.raw) ||
                 (i == dockLayerIndex && pending->decoded.dockLayers.raw))
        {
            const bool dockLayer = i == dockLayerIndex;
            const auto& layer = dockLayer ? pending->decoded.dockLayers : pending->decoded.authoredKeys;
            auto texture = LLViewerTextureManager::getLocalTexture(layer.raw.get(), true);
            if (texture && texture->hasGLTexture())
            {
                texture->setAddressMode(LLTexUnit::TAM_CLAMP);
                texture->setFilteringOption(LLTexUnit::TFO_TRILINEAR);
                auto& picture = dockLayer ? pending->result.dockLayers : pending->result.authoredKeys;
                if (dockLayer) pending->result.dockAtlas = AeloDockMotion::atlas(id);
                picture.texture = texture.get();
                picture.usedU = 1.f;
                picture.usedV = 1.f;
                picture.aspect = F32(layer.width) / F32(layer.height);
            }
            if ((!dockLayer && pending->decoded.dockLayers.raw) || map.raw) return;
        }
        else if (map.raw)
        {
            auto texture = LLViewerTextureManager::getLocalTexture(map.raw.get(), false);
            if (texture && texture->hasGLTexture())
            {
                texture->setAddressMode(LLTexUnit::TAM_CLAMP);
                texture->setFilteringOption(LLTexUnit::TFO_POINT);
                auto& sample = pending->result.originals[0].motionMap;
                sample.texture = texture.get();
                sample.usedU = F32(map.width) / F32(map.raw->getWidth());
                sample.usedV = F32(map.height) / F32(map.raw->getHeight());
            }
        }
        pending->result.id = id;
        pending->result.motion = artwork.motion;
        pending->result.texture = pending->result.reference[0].texture;
        AeloCursors::publishGenerated(std::move(pending->decoded.cursor));
        artwork = std::move(pending->result);
        pending.reset();
        artworkLoadFailed = false;
        return;
    }
    if(pending->decoded.craftedTheme)
    {
        const auto i=std::size_t(pending->next++);const auto& raw=pending->decoded.crafted[i];
        auto texture=LLViewerTextureManager::getLocalTexture(raw.raw.get(),true);
        if(!texture||!texture->hasGLTexture()){failLoad(id,"could not upload crafted theme artwork");return;}
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(LLTexUnit::TFO_TRILINEAR);
        auto& picture=pending->result.crafted[i];picture.texture=texture.get();
        picture.usedU=F32(raw.width)/F32(raw.raw->getWidth());picture.usedV=F32(raw.height)/F32(raw.raw->getHeight());picture.aspect=F32(raw.width)/F32(raw.height);
        if(pending->next==S32(AeloCrafted::sampleAssets.size()))
        {
            pending->result.id=id;pending->result.motion=artwork.motion;pending->result.texture=pending->result.crafted[0].texture;
            AeloCursors::publishGenerated(std::move(pending->decoded.cursor));artwork=std::move(pending->result);pending.reset();artworkLoadFailed=false;
        }
        return;
    }
    if(pending->decoded.contactEditorial)
    {
        // One upload per frame, with no partially mixed old/new theme on screen.
        const auto i=std::size_t(pending->next++);const auto& source=pending->decoded.editorial[i];
        auto texture=LLViewerTextureManager::getLocalTexture(source.raw.get(),true);
        if(!texture||!texture->hasGLTexture()){failLoad(id,"could not upload editorial artwork");return;}
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(LLTexUnit::TFO_TRILINEAR);
        auto& picture=pending->result.editorial[i];picture.texture=texture.get();
        picture.usedU=F32(source.width)/F32(source.raw->getWidth());picture.usedV=F32(source.height)/F32(source.raw->getHeight());
        picture.aspect=F32(source.width)/F32(source.height);
        if(pending->next==S32(AeloEditorial::assets.size()))
        {
            pending->result.id=id;pending->result.motion=artwork.motion;pending->result.texture=pending->result.editorial[0].texture;
            AeloCursors::publishGenerated(std::move(pending->decoded.cursor));
            artwork=std::move(pending->result);pending.reset();artworkLoadFailed=false;
        }
        return;
    }
    if(pending->decoded.pixelBlush)
    {
        // One isolated strip per frame, then publish the complete set atomically.
        const std::size_t i=std::size_t(pending->next++);
        const auto& source=pending->decoded.pixelChrome[i];
        auto texture=LLViewerTextureManager::getLocalTexture(source.raw.get(),false);
        if(!texture||!texture->hasGLTexture()){failLoad(id,"could not upload Pixel Blush chrome");return;}
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(LLTexUnit::TFO_POINT);
        auto& image=pending->result.pixelChrome[i];image.texture=texture.get();
        image.usedU=F32(source.width)/F32(source.raw->getWidth());image.usedV=F32(source.height)/F32(source.raw->getHeight());
        image.aspect=F32(source.width)/F32(source.height);
        if(pending->next==4)
        {
            pending->result.id=id;pending->result.motion=artwork.motion;
            pending->result.texture=pending->result.pixelChrome[0].texture;
            AeloCursors::publishGenerated(std::move(pending->decoded.cursor));
            artwork=std::move(pending->result);pending.reset();artworkLoadFailed=false;
        }
        return;
    }
    constexpr S32 uploadsPerFrame=4;
    constexpr S32 extraSizes=S32(buttonSizes.size());
    constexpr S32 atlasUploads=16+4*extraSizes;
    constexpr S32 mapUploads=16+3;
    constexpr S32 uploadsTotal=atlasUploads+3+mapUploads;
    for(S32 count=0;count<uploadsPerFrame&&pending->next<uploadsTotal;++count)
    {
        const S32 part=pending->next++;
        if(part>=atlasUploads+3)
        {
            // Motion maps: nearest filtering, so material classes never blend.
            const size_t slot=size_t(part-atlasUploads-3);
            const auto& map=slot<16?pending->decoded.tileMaps[slot]:pending->decoded.originalMaps[slot-16];
            if(!map.raw)continue;
            auto texture=LLViewerTextureManager::getLocalTexture(map.raw.get(),false);
            if(!texture||!texture->hasGLTexture())continue; // optional: the art still shows
            texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(LLTexUnit::TFO_POINT);
            Sample sample;sample.texture=texture.get();sample.pixels=llmin(map.width,map.height);
            sample.usedU=F32(map.width)/F32(map.raw->getWidth());sample.usedV=F32(map.height)/F32(map.raw->getHeight());
            if(slot<16)pending->result.tiles[slot].motionMap=sample;
            else pending->result.originals[slot-16].motionMap=sample;
            continue;
        }
        if(part>=atlasUploads)
        {
            const size_t original=size_t(part-atlasUploads);
            const auto& raw=pending->decoded.originals[original];
            if(!raw.raw)continue;
            auto texture=LLViewerTextureManager::getLocalTexture(raw.raw.get(),true);
            if(!texture||!texture->hasGLTexture()){failLoad(id,"could not upload compass/material/dock texture");return;}
            texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(LLTexUnit::TFO_TRILINEAR);
            auto& image=pending->result.originals[original];image.texture=texture.get();
            image.usedU=F32(raw.width)/F32(raw.raw->getWidth());image.usedV=F32(raw.height)/F32(raw.raw->getHeight());
            image.aspect=F32(raw.width)/F32(raw.height);image.average=raw.average;
            image.darkPatch=raw.darkPatch;image.lightPatch=raw.lightPatch;continue;
        }
        const size_t index=part<16?size_t(part):size_t((part-16)/extraSizes);
        const size_t size=part<16?buttonSizes.size()-1:size_t((part-16)%extraSizes);
        const auto& raw=part<16?pending->decoded.tiles[index]:pending->decoded.buttons[index][size];
        const bool mipmap=part<16&&index>=4;
        auto texture=LLViewerTextureManager::getLocalTexture(raw.get(),mipmap);
        if(!texture||!texture->hasGLTexture())
        {
            failLoad(id,"could not upload master/control texture");return;
        }
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);
        texture->setFilteringOption(mipmap?LLTexUnit::TFO_TRILINEAR:LLTexUnit::TFO_BILINEAR);
        auto& tile=pending->result.tiles[index];
        Sample sample;
        sample.texture=texture.get();
        sample.pixels=part<16?llmin(pending->decoded.width[index],pending->decoded.height[index]):buttonSizes[size];
        sample.usedU=F32(part<16?pending->decoded.width[index]:buttonSizes[size])/F32(raw->getWidth());
        sample.usedV=F32(part<16?pending->decoded.height[index]:buttonSizes[size])/F32(raw->getHeight());
        if(part<16)
        {
            static_cast<Sample&>(tile)=sample;
            tile.content=pending->decoded.content[index];
            tile.aspect=F32(pending->decoded.width[index])/F32(pending->decoded.height[index]);
            if(index<4)tile.outline=std::move(pending->decoded.outlines[index]);
        }
        if(part>=16)tile.controls[size]=sample;
    }
    if(pending->next==uploadsTotal)
    {
        pending->result.texture=pending->result.tiles[0].texture;
        pending->result.id=id;pending->result.motion=artwork.motion;pending->result.guiV2=true;
        pending->result.readyAt=LLFrameTimer::getElapsedSeconds();
        if(!pending->decoded.cursor.theme.empty())AeloCursors::publishGenerated(std::move(pending->decoded.cursor));
        artwork=std::move(pending->result);pending.reset();
        AeloAppearance::premiumArtPainted=true;
        artworkLoadFailed=false;failedAttempts=0;nextRetry=0.;
        LL_INFOS("AeloTheme")<<"Native artwork ready: "<<id<<"; motion="<<artwork.motion
            <<" premium="<<AeloAppearance::tokens.premiumMotion
            <<" reduced="<<AeloAppearance::tokens.reduceMotion
            <<" focused="<<gFocusMgr.getAppHasFocus()<<LL_ENDL;
    }
}
}
// The UI shader reads the bound artwork's motion map (uiF.glsl).
bool beginMotionMap(LLTexture* map,const std::array<F32,4>& scaleAndExtent,F32 strength)
{
    if(!map||LLGLSLShader::sCurBoundShaderPtr!=&gUIProgram)return false;
    static const LLStaticHashedString sampler("aeloMotionMap"),motion("aeloMotion"),art("aeloMotionArt");
    gGL.flush();
    gGL.getTexUnit(1)->bind(map);
    gGL.getTexUnit(0)->activate();
    gUIProgram.uniform1i(sampler,1);
    const F32 seconds=F32(std::fmod(LLFrameTimer::getElapsedSeconds(),3600.));
    gUIProgram.uniform4f(motion,seconds,1.f,scaleAndExtent[0],scaleAndExtent[1]);
    gUIProgram.uniform4f(art,scaleAndExtent[2],scaleAndExtent[3],strength,0.f);
    return true;
}
void endMotionMap()
{
    static const LLStaticHashedString motion("aeloMotion");
    gGL.flush();
    gUIProgram.uniform4f(motion,0.f,0.f,0.f,0.f);
    gGL.getTexUnit(1)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.getTexUnit(0)->activate();
}
namespace
{
// Every picture read() opens for a theme, so the ones not here yet download
// together before the first decode. read() notes any that this list misses.
std::vector<std::string> artFor(const std::string& id)
{
    std::vector<std::string> files;
    const auto add=[&files](const char* name){if(name&&name[0])files.emplace_back(name);};
    const auto headerCards=[&]{if(const auto* header=AeloReferenceHeader::find(id))add(header->file);};
    if(AeloAtelier::find(id))
    {
        files.push_back("aurexa/premium-atelier/"+id+"/backdrop.png");  // the login screen's
        for(const auto& sheet:AeloAtelier::sheets)files.push_back("aurexa/premium-atelier/"+id+"/"+sheet.file+".png");
        return files;
    }
    if(const auto* profile=AeloReference::find(id))
    {
        headerCards();
        for(int i=0;i<6;++i)add(AeloReference::fileFor(*profile,i));
        add(profile->file);add(profile->keyAtlas);add(AeloDockMotion::atlas(id).file);
        if(const auto* original=AeloNativeOriginals::find(id))add(original->compass);
        return files;
    }
    if(const auto material=AeloCrafted::theme(id);material!=AeloCrafted::Theme::None)
    {
        for(const auto& art:AeloCrafted::assets(material))add(art.file);
        headerCards();
        return files;
    }
    if(id=="contact_sheet")
    {
        for(const auto& asset:AeloEditorial::assets)add(asset.file);
        headerCards();
        return files;
    }
    if(id=="pixel_blush"){headerCards();return files;}
    files.push_back("aurexa/native-premium-gui-v2/"+id+".png");
    files.push_back("aurexa/native-premium-v1/"+id+".png");
    if(const auto* original=AeloNativeOriginals::find(id)){add(original->compass);add(original->material);add(original->dock);}
    return files;
}
std::string artAsked,artExtraFor;
std::vector<std::string> artExtra;
std::set<std::string> artRepaired;
bool artStuckTold=false;
void tellWait(const std::string& id,bool stuck)
{
    if(LLStartUp::getStartupState()<STATE_STARTED)return;
    if(artAsked!=id)
    {
        artAsked=id;artStuckTold=false;
        LLNotificationsUtil::add("SystemMessageTip",LLSD().with("MESSAGE","Getting this theme's artwork. It shows in a moment."));
    }
    if(stuck&&!artStuckTold)
    {
        artStuckTold=true;
        LLNotificationsUtil::add("SystemMessageTip",LLSD().with("MESSAGE","This theme's artwork can't download right now. Aelo keeps trying while you're online."));
    }
}
// The theme keeps its plain look and update() asks again in a moment. This is
// a wait, not a failed load, so it never backs off.
void waitForArt(const std::string& id,bool stuck)
{
    artworkLoadFailed=true;nextRetry=LLFrameTimer::getElapsedSeconds()+.25;
    tellWait(id,stuck);
}
bool artHere(const std::string& id)
{
    auto files=artFor(id);
    if(artExtraFor==id)files.insert(files.end(),artExtra.begin(),artExtra.end());
    bool stuck=false;
    if(AeloArtDownloads::have(files,nullptr,&stuck))return true;
    waitForArt(id,stuck);
    return false;
}
}
void reload()
{
    AeloAtelier::active=nullptr;
    ++generation;requested.clear();cancelDecode();pending.reset();previous={};artwork={};AeloCursors::clearGenerated();
    decoding=false;artworkLoadFailed=false;failedAttempts=0;nextRetry=0.;
}
void update()
{
    if(!motionMapHooks.begin)motionMapHooks={&beginMotionMap,&endMotionMap};
    const bool motion=AeloAppearance::tokens.premiumMotion&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&
        !AeloAppearance::tokens.reduceMotion&&gFocusMgr.getAppHasFocus();
    // A paused Classic UI can have no pending animation frame. Repaint once
    // when focus or motion settings change so the visible surfaces can resume.
    if((artwork.texture || isSignature(artwork.id)) && artwork.motion!=motion)AeloAppearance::premiumArtPainted=true;
    artwork.motion=motion;
    const auto id=AurexaGlass::premiumStyle();
    // The phone's body is one picture. Fetch it early, so it is here before
    // the phone is first opened.
    static F64 phoneLook=0.;
    if(const F64 now=LLFrameTimer::getElapsedSeconds();phoneLook>=0.&&now>=phoneLook&&LLStartUp::getStartupState()>=STATE_STARTED)
        phoneLook=AeloArtDownloads::find("aurexa/phone/phone.png").empty()?now+3.:-1.;
    AeloCursors::updateDragonfly(LLFrameTimer::getElapsedSeconds(),motion);
    if(id=="koi_garden")
    {
        static LLCachedControl<bool> water(gSavedSettings,"AeloKoiWaterRipples",true);
        static LLCachedControl<bool> petals(gSavedSettings,"AeloKoiPetalDrift",true);
        AeloKoiGarden::waterRipples=water;
        AeloKoiGarden::petalDrift=petals;
    }
    AeloAtelier::active=AeloAtelier::find(id);
    AeloReferenceHeader::active=AeloReferenceHeader::find(id);
    AeloReferenceHeader::animateContent=AeloReferenceHeader::active && artwork.motion;
    AeloPixelBlush::active=id=="pixel_blush";
    AeloEditorial::active=id=="contact_sheet";
    AeloEditorial::animateContent=AeloEditorial::active&&artwork.motion;
    AeloCrafted::active=AeloCrafted::theme(id);AeloCrafted::animateContent=AeloCrafted::enabled()&&artwork.motion;
    AeloReference::active=AeloReference::find(id);AeloReference::animateContent=AeloReference::enabled()&&artwork.motion;
    AeloReference::paintIcon=&referenceIcon;
    AeloPixelBlush::animateContent=AeloPixelBlush::active&&artwork.motion;
    // Signature chrome is drawn from geometry. Clear the previous atlas and cancel
    // async work exactly once on entry, including a change of finish.
    if(isSignature(id))
    {
        if(id!=requested)
        {
            requested=id;++generation;cancelDecode();pending.reset();decoding=false;
            if(artwork.texture)previous={std::move(artwork),AeloCursors::generatedArtwork};
            artwork={};artwork.id=id;artwork.motion=motion;
            artwork.readyAt=LLFrameTimer::getElapsedSeconds();
            artworkLoadFailed=false;failedAttempts=0;nextRetry=0.;artAsked.clear();
            if (isMeridian(id)) AeloCursors::publishGenerated(AeloCursors::meridianNeedle());
            else if (isSidekick(id)) AeloCursors::publishGenerated(AeloCursors::sidekickPointer());
            else if (isTrace(id)) AeloCursors::publishGenerated(AeloCursors::tracePointer());
            else if (isRift(id)) AeloCursors::publishGenerated(AeloCursors::riftPointer());
            else if (isWildCard(id)) AeloCursors::publishGenerated(AeloCursors::wildCardPointer());
            else if (id=="graffiti") AeloCursors::publishGenerated(AeloCursors::graffitiPointer());
            else if (id=="switchboard") AeloCursors::publishGenerated(AeloCursors::switchboardPointer());
            else if (id=="papercraft") AeloCursors::publishGenerated(AeloCursors::papercraftPointer());
            else if (id=="ghostlight") AeloCursors::publishGenerated(AeloCursors::ghostlightPointer());
            else if (id=="typeset") AeloCursors::publishGenerated(AeloCursors::typesetPointer());
            else if (id=="drift") AeloCursors::publishGenerated(AeloCursors::driftPointer());
            else if (id=="murmur") AeloCursors::publishGenerated(AeloCursors::murmurPointer());
            else if (id=="thorn") AeloCursors::publishGenerated(AeloCursors::thornPointer());
            else if (id=="vesper") AeloCursors::publishGenerated(AeloCursors::vesperPointer());
            else if (id=="seam") AeloCursors::publishGenerated(AeloCursors::seamPointer());
            else if (id=="void") AeloCursors::publishGenerated(AeloCursors::voidPointer());
            else if (id=="paradox") AeloCursors::publishGenerated(AeloCursors::paradoxPointer());
            else if (id=="mono") AeloCursors::publishGenerated(AeloCursors::monoPointer());
            else if (id=="frequency") AeloCursors::publishGenerated(AeloCursors::frequencyPointer());
            else if (id=="chroma") AeloCursors::publishGenerated(AeloCursors::chromaPointer());
            else AeloCursors::clearGenerated();
            AeloAppearance::premiumArtPainted=true;
        }
        // Its paintings may still have to download. The ordinary dock stays
        // up until they are all here (Orbit::tick in llrptopbar.cpp).
        bool stuck=false;
        if(!AeloArtDownloads::signatureHere(id,&stuck))tellWait(id,stuck);
        return;
    }
    if(id==requested)
    {
        upload(id);
        if(!artworkLoadFailed||pending||decoding||LLFrameTimer::getElapsedSeconds()<nextRetry)return;
    }
    else
    {
        if(artwork.texture)AeloAppearance::premiumArtPainted=true;
        artworkLoadFailed=false;failedAttempts=0;nextRetry=0.;
        artAsked.clear();  // A new pick: say so again if its art has to download.
    }
    if(id.empty()||!find(id))
    {
        requested=id;++generation;cancelDecode();pending.reset();decoding=false;
        if(artwork.texture)previous={std::move(artwork),AeloCursors::generatedArtwork};
        artwork={};AeloCursors::clearGenerated();return;
    }
    auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
    if(!main||!worker)return;
    const auto current=++generation;
    requested=id;cancelDecode();pending.reset();decoding=false;
    Resident next;
    if(previous.art.id==id)next=std::move(previous);
    if(artwork.texture)previous={std::move(artwork),AeloCursors::generatedArtwork};
    artwork={};AeloCursors::clearGenerated();
    if(next.art.texture)
    {
        artwork=std::move(next.art);artwork.readyAt=LLFrameTimer::getElapsedSeconds();
        artworkLoadFailed=false;failedAttempts=0;nextRetry=0.;
        artwork.motion=motion;
        AeloAppearance::premiumArtPainted=true;
        AeloCursors::publishGenerated(std::move(next.cursor));return;
    }
    // Art that is not installed downloads the first time its theme is picked
    // (llaeloartdownloads.h). The theme keeps its plain look until every
    // picture is here, then decodes as usual.
    if(!artHere(id))return;
    AeloCursors::beginGenerated(id);
    const auto stop=std::make_shared<std::atomic<bool>>(false);decodeCancelled=stop;
    const std::string master="aurexa/native-premium-gui-v2/"+id+".png";
    decoding=true;
    if(!main->postTo(worker,[master,id,stop]{
        ArtNotes notes;artNotes=&notes;
        auto decoded=read(master,id,stop);
        artNotes=nullptr;decoded.missing=std::move(notes.missing);decoded.unreadable=std::move(notes.unreadable);
        return decoded;
    },[current,id](Decoded decoded){
        if(current!=generation||id!=requested||id!=AurexaGlass::premiumStyle())return;
        decoding=false;
        // A downloaded picture that no longer reads (a damaged disk, say) is
        // fetched again, once.
        for(const auto& name:decoded.unreadable)
            if(artRepaired.insert(name).second)decoded.missing.push_back(name);
        if(!decoded.missing.empty())
        {
            // read() needs a picture that is not on disk: one artFor() did not
            // name, or one just dropped. Fetch it, wait for it with the rest, and
            // decode again: never show a theme with a piece missing.
            if(artExtraFor!=id){artExtraFor=id;artExtra.clear();}
            artExtra.insert(artExtra.end(),decoded.missing.begin(),decoded.missing.end());
            for(const auto& name:decoded.missing)AeloArtDownloads::discard(name);
            AeloArtDownloads::have(decoded.missing);
            waitForArt(id,false);
            return;
        }
        if(!decoded.valid){failLoad(id,decoded.error.empty()?"incomplete artwork decode":decoded.error);return;}
        pending=std::make_unique<Upload>();
        pending->decoded=std::move(decoded);pending->id=id;pending->generation=current;
    }))failLoad(id,"worker queue did not accept the decode job");
}
}
