/** Decode artwork off-thread; upload bounded complete theme sets on main. */
#include "llviewerprecompiledheaders.h"
#include "llaelonativepremiumloader.h"
#include "llaelonativepremium.h"
#include "llaelonativepixels.h"
#include "llaelonativecursorpixels.h"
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
    AeloCursors::GeneratedArtwork cursor;
    bool valid=false;
    std::string error;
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
Decoded::Original readOriginal(const std::string& name,const std::array<int,4>& crop,bool material,std::string& error)
{
    if(name.empty())return {};
    const auto fail=[&](const char* reason){error=name+": "+reason;return Decoded::Original{};};
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_SKINS,"default","textures",name);
    llifstream input(path,std::ios::binary|std::ios::ate);
    if(!input)return fail("could not open PNG");
    const auto count=input.tellg();
    if(count<24||count>16*1024*1024)return fail("PNG byte size outside budget");
    std::string bytes(size_t(count),'\0');input.seekg(0);
    if(!input.read(bytes.data(),std::streamsize(count)))return fail("could not read complete PNG");
    LLPointer<LLImagePNG> png=new LLImagePNG;
    auto* compressed=png->allocateData(S32(bytes.size()));if(!compressed)return fail("compressed allocation failed");
    std::memcpy(compressed,bytes.data(),bytes.size());
    if(!png->updateData()||png->getWidth()<8||png->getHeight()<8||png->getWidth()>4096||png->getHeight()>4096)return fail("invalid PNG header or dimensions");
    LLPointer<LLImageRaw> decoded=new LLImageRaw;
    if(!png->decode(decoded.get(),0.f)||(decoded->getComponents()!=3&&decoded->getComponents()!=4))return fail("RGB/RGBA PNG decode failed");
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
        const U32 alpha=components==3?255u:source[src+3]>2?U32(source[src+3]):0u;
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
Decoded read(const std::string& path,const std::string& id,const std::shared_ptr<std::atomic<bool>>& stop)
{
    const auto fail=[&](const char* reason){Decoded result;result.error=path+": "+reason;return result;};
    if(stop->load(std::memory_order_relaxed))return {};
    llifstream input(path,std::ios::binary|std::ios::ate);
    if(!input)return fail("could not open master PNG");
    const auto count=input.tellg();
    if(count<24||count>8*1024*1024)return fail("master PNG byte size outside budget");
    std::string bytes(size_t(count),'\0');
    input.seekg(0);
    if(!input.read(bytes.data(),std::streamsize(count)))return fail("could not read master PNG");
    LLPointer<LLImagePNG> png=new LLImagePNG;
    auto* data=png->allocateData(S32(bytes.size()));
    if(!data)return fail("master compressed allocation failed");
    std::memcpy(data,bytes.data(),bytes.size());
    if(!png->updateData()||png->getWidth()<256||png->getWidth()>2048||
        png->getWidth()!=png->getHeight())return fail("invalid master PNG header or dimensions");
    LLPointer<LLImageRaw> master=new LLImageRaw;
    if(!png->decode(master.get(),0.f)||master->getComponents()!=4)return fail("master RGBA decode failed");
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
        const auto cropMap=[&](size_t slot,const std::string& name,const std::array<int,4>& crop)
        {
            const auto& art=result.originals[slot];
            const auto map=art.raw?readMotionMap(name):nullptr;
            if(!map||art.fullWidth<=0||art.fullHeight<=0)return;
            const F32 sx=F32(map->getWidth())/F32(art.fullWidth),sy=F32(map->getHeight())/F32(art.fullHeight);
            const bool cropped=crop[2]>crop[0]&&crop[3]>crop[1];
            const S32 left=cropped?crop[0]:0,top=cropped?crop[1]:0;
            const S32 right=cropped?crop[2]:art.fullWidth,bottom=cropped?crop[3]:art.fullHeight;
            result.originalMaps[slot]=cutMotionMap(*map,ll_round(F32(left)*sx),ll_round(F32(art.fullHeight-bottom)*sy),
                llmax(1,ll_round(F32(right-left)*sx)),llmax(1,ll_round(F32(bottom-top)*sy)));
        };
        cropMap(0,id+"-compass.png",original->compassCrop);
        cropMap(2,id+"-dock.png",original->dockCrop);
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
void reload()
{
    ++generation;requested.clear();cancelDecode();pending.reset();previous={};artwork={};AeloCursors::clearGenerated();
    decoding=false;artworkLoadFailed=false;failedAttempts=0;nextRetry=0.;
}
void update()
{
    if(!motionMapHooks.begin)motionMapHooks={&beginMotionMap,&endMotionMap};
    artwork.motion=AeloAppearance::tokens.premiumMotion&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&
        !AeloAppearance::tokens.reduceMotion&&gFocusMgr.getAppHasFocus();
    const auto id=AurexaGlass::premiumStyle();
    if(id==requested)
    {
        upload(id);
        if(!artworkLoadFailed||pending||decoding||LLFrameTimer::getElapsedSeconds()<nextRetry)return;
    }
    else {artworkLoadFailed=false;failedAttempts=0;nextRetry=0.;}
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
        artwork.motion=AeloAppearance::tokens.premiumMotion&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&
            !AeloAppearance::tokens.reduceMotion&&gFocusMgr.getAppHasFocus();
        AeloCursors::publishGenerated(std::move(next.cursor));return;
    }
    AeloCursors::beginGenerated(id);
    const auto stop=std::make_shared<std::atomic<bool>>(false);decodeCancelled=stop;
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_SKINS,"default","textures",
        "aurexa/native-premium-gui-v2/"+id+".png");
    decoding=true;
    if(!main->postTo(worker,[path,id,stop]{return read(path,id,stop);},[current,id](Decoded decoded){
        if(current!=generation||id!=requested||id!=AurexaGlass::premiumStyle())return;
        decoding=false;
        if(!decoded.valid){failLoad(id,decoded.error.empty()?"incomplete artwork decode":decoded.error);return;}
        pending=std::make_unique<Upload>();
        pending->decoded=std::move(decoded);pending->id=id;pending->generation=current;
    }))failLoad(id,"worker queue did not accept the decode job");
}
}
