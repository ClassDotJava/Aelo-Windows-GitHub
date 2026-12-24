/** Approved premium references: fitted components and local subject motion. LGPL-2.1-only. */
#pragma once
#include "llaelowindowframe.h"
#include "llaelowindowmaterial.h"
#include "llaelocraftedlayout.h"
#include "llaelolivingdock.h"
#include "llaeloreferencematerials.h"
#include "llaeloicons.h"
#include "llaelokoigarden.h"
#include <string_view>

namespace AeloReference
{
struct Crop { int left,top,right,bottom;constexpr int width() const{return right-left;}constexpr int height() const{return bottom-top;} };
struct Profile
{
    const char* id;const char* file;const char* secondary;
    std::array<Crop,7> art;std::array<Crop,13> glyphs;std::array<Crop,7> keyTiles;
    std::uint32_t body,ink,titleInk,header,headerInk,keySource,keyFace,keyInk,accent;
    float leftEnd,rightEnd;bool serif;int kind;
    std::array<float,4> windowStyle;bool headerCrest;
    const char* keyAtlas;
    std::array<std::array<int,2>,7> authoredSizes;
    float gapRatio,titleCenter;
    const char* dockFile;
};
#include "llaelopremiumreferenceprofiles.inc"
static_assert([]{
    for(const auto& p:profiles)
        if(p.kind<0 || std::size_t(p.kind)>=AeloWindowMaterial::details.size())return false;
    return true;
}(),"Each premium frame needs authored window material");
inline const Profile* find(std::string_view id){for(const auto& p:profiles)if(id==p.id)return &p;return nullptr;}
inline const Profile* active=nullptr;
inline bool animateContent=false;
inline int headerBottom=0,headerTop=0;
inline bool enabled(){return active!=nullptr;}
inline const char* fileFor(const Profile& p,int asset)
{
    if(asset==0 && p.dockFile[0])return p.dockFile;
    return p.secondary[0]&&(asset==1||asset==4)?p.secondary:p.file;
}
inline Crop sourceCrop(const Profile& p,int asset)
{
    const auto crop=p.art[std::size_t(asset)];
    return asset==0 && p.dockFile[0]?Crop{0,0,crop.width(),crop.height()}:crop;
}
inline int currentKey=0;
inline bool inHeader(float y){return active&&headerTop>headerBottom&&y>=float(headerBottom)&&y<=float(headerTop);}
inline constexpr int headerCap=54,headerMargin=40,windowHeader=56,dockVerticalPad=16;
inline AeloWindowFrame::Joins windowJoins(const Profile& p)
{
    // These strips clear the photographed subjects on BOTH rims of the master.
    // Keep a single join when the design has a long uninterrupted illustration.
    switch(p.kind)
    {
    case 0: return {.28f,.39f,.76f,.84f,.42f,.65f}; // machine panels
    case 2: return {.25f,.29f,.71f,.75f,.43f,.66f}; // straight turquoise rails either side of the lower shell
    case 4: return {.31f,.54f,1.f,1.f,.44f,.65f};   // flowers beneath the glass
    case 6: return {.22f,.78f,1.f,1.f,.46f,.58f};   // plain notebook stock between rings
    case 7: return {.509f,.546f,1.f,1.f,.47f,.66f}; // unprinted paper between the clouds and mountain
    case 8: return {.35f,.43f,.59f,.67f,.82f,.88f}; // clear both the scroll and the ribbon tip
    case 9: return {.313f,.322f,1.f,1.f,.39f,.66f}; // sunset between the palms, under plain pink paper
    case 10:return {.496f,.543f,1.f,1.f,.36f,.53f}; // pale water and unpainted shoreline
    case 11:return {.367f,.407f,.671f,.711f,.44f,.65f}; // quiet canvas around the centered leaves
    case 12:return {.488f,.548f,1.f,1.f,.44f,.65f}; // flat glaze between the telescope and clouds
    case 13:return {.357f,.395f,.659f,.697f,.44f,.65f}; // black satin clear of moon, clouds and bezel
    case 14:return {.16f,.46f,1.f,1.f,.38f,.65f};   // diagonal arcade marquee
    case 15:return {.21f,.47f,1.f,1.f,.40f,.64f};   // skyline and paper folds
    case 16:return {.29f,.40f,.62f,.70f,.44f,.65f}; // ears, face, heart and LEDs
    case 17:return {.26f,.48f,1.f,1.f,.42f,.67f};   // whole chrome prism
    case 19:return {.20f,.47f,1.f,1.f,.39f,.64f};   // solar instrument at right
    case 20:return {.27f,.44f,.56f,.74f,.38f,.68f}; // keep the three paper punches round
    case 21:return {.34f,.55f,1.f,1.f,.34f,.49f}; // brass waves, lotus and dragonfly
    default:return {.23f,.36f,.62f,.74f,.44f,.65f};
    }
}
inline int headerExtra(int base,bool eligible){return eligible?std::max(0,windowHeader-base):0;}
inline std::array<int,2> dockInsets(const Profile& p,int height)
{
    const auto& a=p.art[0];const float scale=float(height)/float(a.height());
    return {int(std::lround(float(a.width())*p.leftEnd*scale)),int(std::lround(float(a.width())*p.rightEnd*scale))};
}
inline int dockPadding(const Profile& p,int height){const auto ends=dockInsets(p,height);return std::max(ends[0],ends[1]);}
inline float windowFitRatio(const Profile& p,float w,float h)
{
    const float sw=float(p.art[2].width()),sh=float(p.art[2].height());
    const float preferred=float(windowHeader)/(.26f*sh);
    return AeloWindowFrame::fitScale(w,h,sw,sh,preferred,windowJoins(p))/preferred;
}
inline float windowTitleLeft(const Profile& p,float fit=1.f)
{return std::clamp(float(p.art[2].width())*p.windowStyle[0]*float(windowHeader)/(float(p.art[2].height())*.26f)+6.f,48.f,180.f)*fit;}
inline int windowTitleTop(const Profile& p,int lineHeight,float fit=1.f)
{
    // The brass line on Deep Current and the torn edge of the Static Hearts
    // print rise above the baseline used for an uninterrupted title strip.
    const float clearance=p.kind==2?3.f:p.kind==9?8.f:0.f;
    return std::clamp(int(std::lround((float(windowHeader)*p.titleCenter-clearance)*fit-.5f*float(lineHeight))),
                      3,std::max(3,windowHeader-lineHeight-4));
}
using Part=AeloCrafted::Part;using Patch=AeloCrafted::Patch;using Point=AeloCrafted::Point;
using Tint=AeloCrafted::Tint;using Colored=AeloCrafted::Colored;using Vertex=AeloCrafted::Vertex;
// The atlas has two rows per treatment: printed, icon only, and unprinted.
inline Crop authoredCrop(const Profile& p,int index,int variant)
{
    // Koi Garden uses the free eighth cell for its second illustrated camera.
    index=std::clamp(index,0,p.kind==21?7:6);
    const auto size=p.authoredSizes[std::size_t(std::min(index,6))];
    const int x=(index%4)*256+4,y=(std::clamp(variant,0,2)*2+index/4)*160+4;
    return {x,y,x+size[0],y+size[1]};
}
inline Patch authoredFit(Crop source,int width,int height)
{
    const float sw=float(source.width()),sh=float(source.height());
    const float scale=std::min(float(std::max(0,width))/sw,float(std::max(0,height))/sh);
    const float w=scale*sw,h=scale*sh;
    return {6,(float(width)-w)*.5f,(float(height)-h)*.5f,w,h,
        float(source.left),float(source.top),sw,sh};
}
struct KeyWells
{
    unsigned char iconL,iconT,iconR,iconB,labelL,labelT,labelR,labelB;
    std::uint32_t glyphInk,labelInk;
};
#include "llaelopremiumkeywells.inc"
static_assert(keyWells.size()==profiles.size());
struct ActionContent { Crop face,icon,label; std::uint32_t glyphInk,labelInk; };
inline ActionContent actionContent(const Profile* profile,std::string_view theme,int index,
                                  int width,int height,bool labeled)
{
    Patch face{0,0,0,float(width),float(height),0,0,0,0};
    KeyWells wells{15,12,85,56,10,62,90,85,0x392b26u,0x392b26u};
    if(profile)
    {
        index=std::clamp(index,0,6);
        face=authoredFit(authoredCrop(*profile,index,2),width,height);
        wells=keyWells[std::size_t(profile->kind)][std::size_t(index)];
    }
    else if(theme=="pixel_blush")
        wells={18,13,82,56,12,63,88,86,0x54223du,0x54223du};
    else if(theme=="sample_room") // Hardware and tied string above the printed tag.
        wells={17,28,83,61,13,67,87,86,0x322b28u,0x322b28u};
    else if(theme=="night_service")
        wells={17,15,83,56,13,62,87,83,0x33271du,0x33271du};
    const auto project=[&](float l,float t,float r,float b){
        return Crop{int(std::lround(face.x+l*face.w)),int(std::lround(face.y+t*face.h)),
                    int(std::lround(face.x+r*face.w)),int(std::lround(face.y+b*face.h))};
    };
    const float cx=(wells.iconL+wells.iconR)*.005f;
    const float cy=labeled?(wells.iconT+wells.iconB)*.005f:(theme=="sample_room"?.61f:.50f);
    // Fit the square source glyph inside the measured painted area, even if
    // the slot is letterboxed or the player mixes individual command sizes.
    const float side=std::min(face.w*(wells.iconR-wells.iconL)*.01f,
                              face.h*(labeled?(wells.iconB-wells.iconT)*.01f:.58f));
    const float dx=face.w>0.f?side*.5f/face.w:0.f,dy=face.h>0.f?side*.5f/face.h:0.f;
    const float captionX=(wells.labelL+wells.labelR)*.005f;
    const float captionHalf=std::min({.5f*(std::max(.60f,(wells.labelR-wells.labelL)*.01f)),
                                       captionX-.10f,.90f-captionX});
    return {project(0.f,0.f,1.f,1.f),project(cx-dx,cy-dy,cx+dx,cy+dy),
            labeled?project(captionX-captionHalf,wells.labelT*.01f,captionX+captionHalf,wells.labelB*.01f):Crop{},
            wells.glyphInk,wells.labelInk};
}
inline int actionGap(const Profile& p,int height)
{return std::clamp(int(std::lround(float(height)*p.gapRatio)),0,14);}
inline int actionWidth(const Profile& p,int index,int height)
{
    const auto size=p.authoredSizes[std::size_t(std::clamp(index,0,6))];
    return std::max(24,int(std::lround(float(height)*float(size[0])/float(std::max(1,size[1])))));
}
// Light stays on the upper material edge. Keep the printed text and its
// silhouette still, including the shared torn-paper strip in Static Hearts.
struct KeyReflection { float u,v,rx,ry,gain; };
inline KeyReflection keyReflection(const Profile& p,int key,double seconds)
{
    const float phase=float(std::fmod(seconds,12.))*.5235987756f+float(key)*.74f;
    const auto& material=AeloReferenceMaterials::materials[std::size_t(p.kind)];
    const auto r=AeloReferenceMaterials::reflect(material.finish,phase*2.f);
    return {.50f+.59f*r.x,.105f+.045f*r.y,.10f+.11f*r.rx,.04f+.05f*r.ry,r.gain*.73f};
}
using MaterialVertex=AeloWindowMaterial::Sample;
template<class Emit> void trimLight(const Profile& p,Part part,Patch patch,double seconds,Emit emit)
{
    if(part==Part::Window)
    {
        AeloWindowMaterial::light(p.kind,float(p.art[2].width()),float(p.art[2].height()),patch,seconds,emit);
        return;
    }
    const bool rail=part==Part::Rail;
    if(!rail && part!=Part::Field && part!=Part::Utility && part!=Part::Key)return;
    if(patch.w<3.f || patch.h<2.f)return;
    const bool bottom=rail && patch.sy>float(p.art[3].height())*.5f;
    if(rail && patch.sy>0.f && !bottom)return; // One light per painted end cap.
    const bool field=part==Part::Field;
    const bool button=!rail && !field;
    // The upper corner of a round or arched key can be wholly transparent.
    // Relight the top-center strip of its nine-slice, where the bezel exists.
    if(button && (patch.y!=0.f || patch.x<=0.f || patch.w<=patch.h*2.5f))return;
    const auto& material=AeloReferenceMaterials::materials[std::size_t(p.kind)];
    const auto anchor=rail?(bottom?material.bottom:material.top):AeloReferenceMaterials::Anchor{.50f,.45f};
    const float phase=float(std::fmod(seconds,12.))*1.04719755f+(bottom?1.67f:.13f*float(p.kind));
    const auto r=AeloReferenceMaterials::reflect(material.finish,phase);
    const float spread=rail?.29f:.37f;
    const float cx=field?.12f+.067f*r.x:button?.5f+.57f*r.x:anchor.x+spread*r.x;
    const float cy=field?1.5f/patch.h:button?.70f:anchor.y+spread*r.y;
    const float rx=field?std::min(.08f,22.f/patch.w):button?.08f+.14f*r.rx:spread*r.rx;
    const float ry=field?1.45f/patch.h:button?.29f:spread*r.ry;
    const auto sample=[&](float u,float v,float opacity){
        u=std::clamp(u,0.f,1.f);v=std::clamp(v,0.f,1.f);
        return MaterialVertex{patch.x+u*patch.w,patch.y+v*patch.h,patch.sx+u*patch.sw,patch.sy+v*patch.sh,opacity};
    };
    const auto illuminate=[&](float x,float y,float w,float h,float gain){
        const auto center=sample(x,y,gain);
        auto last=sample(x+w,y,0.f);
        for(int i=1;i<=12;++i){
            const float angle=.5235987756f*float(i);
            const auto next=sample(x+w*std::cos(angle),y+h*std::sin(angle),0.f);
            emit(center,last,next);last=next;
        }
    };
    illuminate(cx,cy,rx,ry,r.gain*(field?.65f:1.12f));
    if(!rail)return;
    const float sweep=std::sin(2.f*phase), lift=std::cos(2.f*phase);
    switch(p.kind){
    case 4: // Sunlight crosses the leaded green panes beneath the fixed copper ribs.
        illuminate(.50f+.22f*sweep,.56f+.16f*lift,.18f,.25f,.78f);
        break;
    case 11: // Satin loops at the crown and woven willow at the foot.
        illuminate(.51f+.26f*sweep,bottom?.82f-.13f*lift:.36f-.085f*lift,.19f,.16f,.56f);
        break;
    case 12: // A star catches light as the pearl cloud rolls below it.
        illuminate(bottom?.55f:.77f,bottom?.57f:.32f,.18f,.23f,.52f+.47f*sweep);
        break;
    case 15: // A warm sweep follows the diagonal folded paper and the brass snap.
        illuminate(.32f+.19f*sweep,bottom?.72f+.14f*sweep:.25f-.17f*sweep,.20f,.15f,.62f);
        break;
    case 17: // The two rails of the nickel V reflect in succession.
        illuminate(.49f+.31f*sweep,bottom?.66f-.29f*std::abs(sweep):.19f+.36f*std::abs(sweep),.12f,.23f,.95f);
        break;
    case 19: // Follow the engraved arc of the sunrise and the return on the lower dial.
        illuminate(.50f+.33f*sweep,bottom?.69f+.17f*lift:.60f-.32f*std::abs(lift),.14f,.19f,.97f);
        break;
    }
}
template<class Emit> void chrome(const Profile& p,Part part,int width,int height,Emit emit)
{
    const float w=float(width),h=float(height);if(width<4||height<4)return;
    const auto size=[&](int n){return std::array{float(p.art[std::size_t(n)].width()),float(p.art[std::size_t(n)].height())};};
    if(part==Part::Dock)
    {
        const auto a=size(0);const float sl=a[0]*p.leftEnd,sr=a[0]*p.rightEnd;
        const auto [l,r]=AeloDockFit::ends(w,h*sl/a[1],h*sr/a[1]);
        emit(Patch{0,0,0,l,h,0,0,sl,a[1]});emit(Patch{0,w-r,0,r,h,a[0]-sr,0,sr,a[1]});
        if(!p.dockFile[0] && (p.kind==5||p.kind==18))
        {
            // The master contains architectural/key openings. Repeat only its
            // connecting rim; live keys own their number, spacing and silhouette.
            const auto well=size(2);emit(Patch{2,l,0,w-l-r,h,well[0]*.35f,well[1]*.4f,well[0]*.25f,well[1]*.25f});
            emit(Patch{0,l,0,w-l-r,h*.18f,sl,a[1]*.22f,a[0]-sl-sr,a[1]*.12f});
            emit(Patch{0,l,h*.84f,w-l-r,h*.16f,sl,a[1]*.84f,a[0]-sl-sr,a[1]*.16f});
        }
        else emit(Patch{0,l,0,w-l-r,h,sl,0,a[0]-sl-sr,a[1]});
        return;
    }
    if(part==Part::Header)
    {
        const auto a=size(1);const float cap=std::min(float(headerCap),w*.25f);
        const float sl=std::min(a[0]*.18f,a[1]*1.1f),sr=sl,st=a[1]*.24f,sb=a[1]*.18f;
        const std::array sy{0.f,st,a[1]-sb,a[1]},dy{-14.f,0.f,h,h+12.f};
        const float middle=w-cap*2;
        const float crestWidth=p.headerCrest?std::min(38.f,middle*.45f):0.f;
        const float span=(middle-crestWidth)*.5f;
        // These borders have a continuous silhouette across their rails:
        // separate samples would cut an arch, sprig, fold or neon channel.
        const bool continuous=p.kind==5||p.kind==7||p.kind==9||p.kind==10||p.kind==11||
                              p.kind==14||p.kind==15||p.kind==19||p.kind==20;
        const float leftStart=continuous?sl:a[0]*.30f,rightStart=continuous?a[0]*(p.headerCrest?.58f:.50f):a[0]*.64f;
        const float leftWidth=continuous?a[0]*(p.headerCrest?.42f:.50f)-sl:a[0]*.06f;
        const float rightWidth=continuous?a[0]-sr-rightStart:a[0]*.06f;
        for(int row=0;row<3;++row)
        {
            emit(Patch{1,0,dy[row],cap,dy[row+1]-dy[row],0,sy[row],sl,sy[row+1]-sy[row]});
            emit(Patch{1,cap,dy[row],span,dy[row+1]-dy[row],leftStart,sy[row],leftWidth,sy[row+1]-sy[row]});
            if(crestWidth>0)emit(Patch{1,cap+span,dy[row],crestWidth,dy[row+1]-dy[row],a[0]*.42f,sy[row],a[0]*.16f,sy[row+1]-sy[row]});
            emit(Patch{1,cap+span+crestWidth,dy[row],span,dy[row+1]-dy[row],rightStart,sy[row],rightWidth,sy[row+1]-sy[row]});
            emit(Patch{1,w-cap,dy[row],cap,dy[row+1]-dy[row],a[0]-sr,sy[row],sr,sy[row+1]-sy[row]});
        }
        return;
    }
    if(part==Part::Window)
    {
        const auto a=size(2);
        const auto joins=windowJoins(p);
        const float preferred=float(windowHeader)/(a[1]*.26f);
        if(p.kind==2)
        {
            // The octopus reaches left of the lower shell's right filigree. Their
            // straight strips occupy different columns; keep both subjects in one piece.
            // Equal total join widths give the two bands identical scale even when narrow.
            const AeloWindowFrame::Joins upper{.39f,.47f,1.f,1.f,joins.y0,joins.y1};
            float railStart=0.f,railEnd=0.f,railHeight=0.f;
            for(bool top:{true,false})AeloWindowFrame::draw(w,h,a[0],a[1],preferred,top?upper:joins,
                [&](float x,float y,float dw,float dh,float u,float v,float sw,float sh){
                    if(top!=(y==0.f))return;
                    // A single sample keeps the uninterrupted polished bar's real light gradient.
                    if(top&&std::abs(u-a[0]*upper.x0)<.001f){
                        if(railHeight==0.f)railStart=x;
                        railEnd=x+dw;railHeight=dh;
                    }else emit(Patch{2,x,y,dw,dh,u,v,sw,sh});});
            if(railHeight>0.f)emit(Patch{2,railStart,0,railEnd-railStart,railHeight,
                a[0]*upper.x0,0,a[0]*(upper.x1-upper.x0),a[1]*upper.y0});
            return;
        }
        AeloWindowFrame::draw(w,h,a[0],a[1],preferred,joins,
            [&](float x,float y,float dw,float dh,float u,float v,float sw,float sh){
                emit(Patch{2,x,y,dw,dh,u,v,sw,sh});
            });
        return;
    }
    if(part==Part::Rail)
    {
        if(p.kind==21)
        {
            // Do not tile the wisteria. Stretch just the unadorned bamboo
            // between two unique flower clusters and the bottom leaves.
            const float scale=std::min(w/180.f,h/582.f);
            const float extra=std::max(0.f,h-scale*580.f);
            const float x=(w-180.f*scale)*.5f;
            float y=0.f;
            const auto band=[&](float top,float srcHeight,float length){
                if(length>0.f)emit(Patch{3,x,y,180.f*scale,length,0,top,180.f,srcHeight});
                y+=length;
            };
            band(0,206,206.f*scale);band(206,42,.47f*extra);
            band(248,176,176.f*scale);band(424,72,.53f*extra);
            band(496,198,198.f*scale);
            return;
        }
        const auto a=size(3);const float cap=std::min(h*.18f,w*.85f),src=std::min(a[1]*.2f,a[0]);
        emit(Patch{3,0,0,w,cap,0,0,a[0],src});
        const float step=std::max(12.f,w*1.4f);
        for(float y=cap;y<h-cap;y+=step){const float n=std::min(step,h-cap-y);
            emit(Patch{3,0,y,w,n,0,a[1]*.4f,a[0],a[1]*.2f*n/step});}
        emit(Patch{3,0,h-cap,w,cap,0,a[1]-src,a[0],src});return;
    }
    if(part==Part::Key||part==Part::Utility)
    {
        const auto tile=p.keyTiles[std::size_t(std::clamp(currentKey,0,6))];const auto base=p.art[4];
        const float sx=float(tile.left-base.left),sy=float(tile.top-base.top),sw=float(tile.width()),sh=float(tile.height());
        // On action keys the illustrated contour is the control. Preserve
        // circles, arches, cameos and leaves. Broad text buttons use edge slices.
        if(part==Part::Key&&w<=h*2.0f)
        {
            const float scale=std::min(w/sw,h/sh);
            emit(Patch{4,(w-sw*scale)*.5f,(h-sh*scale)*.5f,sw*scale,sh*scale,sx,sy,sw,sh});
        }
        else AeloCrafted::nine(Patch{4,0,0,w,h,sx,sy,sw,sh},sw*.22f,sh*.22f,sw*.22f,sh*.22f,
            std::min(10.f,w*.25f),std::min(10.f,h*.25f),std::min(10.f,w*.25f),std::min(10.f,h*.25f),emit);
        return;
    }
    const auto a=size(2);emit(Patch{2,0,0,w,h,a[0]*.3f,a[1]*.4f,a[0]*.35f,a[1]*.25f});
}
inline float bell(float value,float center,float radius)
{const float x=(value-center)/radius;return std::abs(x)>=1.f?0.f:std::cos(x*1.570796327f);}
inline bool organic(int kind){return kind==4||kind==7||kind==8||kind==10||kind==11||kind==12||kind==13||kind==15||kind==18;}
template<class Emit> void mesh(const Profile& p,Patch patch,double seconds,bool motion,Emit emit,bool detailed=true,bool window=false)
{
    if (patch.w<=0.f || patch.h<=0.f) return;
    const auto source=p.art[std::size_t(patch.asset)];
    const float aw=float(source.width()), ah=float(source.height());
    const bool left=patch.sx<aw*p.leftEnd-.01f;
    const bool right=patch.sx+patch.sw>aw*(1.f-p.rightEnd)+.01f;
    const float phase=float(std::fmod(seconds,12.))*.5235987756f;
    // The hanging star is painted against clear sky. Cut the charm out of
    // the backing before swinging its rigid photo about the original hook.
    if(motion && p.kind==12 && patch.asset==0 && right && patch.sx<aw*.80f &&
       patch.sx+patch.sw>aw-.1f && patch.sh>ah-.1f){
        const float cut=aw*.956f, top=ah*.220f, bottom=ah*.535f;
        const auto point=[&](float x,float y){return Point{patch.x+(x-patch.sx)*patch.w/patch.sw,
            patch.y+y*patch.h/patch.sh};};
        const auto keep=[&](float x,float y,float r,float b){
            const Point from=point(x,y),to=point(r,b);
            mesh(p,Patch{0,from.x,from.y,to.x-from.x,to.y-from.y,x,y,r-x,b-y},seconds,true,emit,detailed);
        };
        keep(patch.sx,0,cut,ah);keep(cut,0,aw,top);keep(cut,bottom,aw,ah);
        // A short chain accelerates through the bottom of its arc.
        const float angle=.29f*(1.f-std::cos(4.f*phase+.31f*std::sin(phase)));
        const float pivotX=.977f*aw,pivotY=top;
        const auto charm=[&](float x,float y){
            const float dx=x-pivotX,dy=y-pivotY;
            const Point q=point(pivotX+dx*std::cos(angle)-dy*std::sin(angle),
                                pivotY+dx*std::sin(angle)+dy*std::cos(angle));
            return Vertex{q.x,q.y,x,y};
        };
        const auto a=charm(cut,top),b=charm(aw,top),c=charm(aw,bottom),d=charm(cut,bottom);
        emit(a,b,c);emit(a,c,d);
        return;
    }
    bool flexible=false;
    if (motion && patch.asset==0)
    {
        switch (p.kind)
        {
        case 0: case 2: case 10: flexible=left; break;
        case 1: case 3: case 7: case 8: case 12: case 13: case 21: flexible=right; break;
        case 4: case 11: case 15: case 18: flexible=left || right; break;
        default: break;
        }
    }
    const bool outer=(patch.sx<aw*.1f || patch.sx+patch.sw>aw*.9f) && patch.sy<ah*.15f;
    const bool railEnd=patch.sy<ah*.12f || patch.sy+patch.sh>ah*.88f;
    const bool gardenRail=p.kind==21 && patch.asset==3 && patch.sh>100.f;
    const bool gardenWing=p.kind==21 && window && patch.asset==2 && patch.sy>ah*.4f && patch.sx>aw*.5f;
    const bool trim=motion && (gardenRail || gardenWing ||
        (organic(p.kind) && ((patch.asset==1 && outer) || (patch.asset==3 && railEnd))));
    const auto& subjects=AeloWindowMaterial::details[std::size_t(p.kind)];
    const auto containsSoftDetail=[&](const auto& d) {
        return AeloWindowMaterial::flexible(d.finish) && patch.sx<(d.x+d.rx)*aw && patch.sx+patch.sw>(d.x-d.rx)*aw &&
               patch.sy<(d.y+d.ry)*ah && patch.sy+patch.sh>(d.y-d.ry)*ah;
    };
    const auto movingSubjects=motion&&window?AeloWindowMaterial::subjects(p.kind):AeloWindowMaterial::Subjects{};
    const bool authoredFrame=movingSubjects.first.r>0.f;
    if(authoredFrame && (AeloWindowMaterial::touches(patch,movingSubjects.first)||AeloWindowMaterial::touches(patch,movingSubjects.second))){
        AeloWindowMaterial::subjectMesh(p.kind,patch,movingSubjects,float(std::fmod(seconds,12.))*.5235987756f,detailed,emit);
        return;
    }
    const bool softFrame=motion && window && !authoredFrame && (containsSoftDetail(subjects.first)||containsSoftDetail(subjects.second));
    const bool moving=flexible || trim || softFrame;
    const bool plantPanes=flexible && p.kind==4;
    const int columns=moving ? std::clamp(int(patch.w/(detailed?6:12)),plantPanes?(detailed?32:22):(detailed?10:6),detailed?48:24) : 1;
    const int rows=moving ? (detailed?18:10) : 1;
    const float s=std::sin(phase), c=std::cos(phase);
    // Precompute the force once for each flexible cap. The actual influence
    // is masked per vertex below, leaving seams and mounting points rigid.
    const float gust=flexible?std::sin(3.f*phase+.53f*std::sin(phase)+.21f*std::sin(5.f*phase)):0.f;
    const float lag=flexible?std::sin(3.f*phase-.81f+.53f*std::sin(phase)):0.f;
    const auto vertex=[&](int col,int row)
    {
        const float u=float(col)/float(columns),v=float(row)/float(rows);
        const float sx=patch.sx+u*patch.sw, sy=patch.sy+v*patch.sh;
        float px=patch.x+u*patch.w, py=patch.y+v*patch.h;
        // Each patch shares its exact boundary vertices with its neighbors.
        // All samples stay at their original UVs, even during motion.
        if (moving && col>0 && col<columns && row>0 && row<rows)
        {
            const float x=sx/aw, y=sy/ah;
            const auto spot=[&](float cx,float cy,float rx,float ry)
            { return bell(x,cx,rx)*bell(y,cy,ry); };
            if (gardenRail)
            {
                const float sway=std::sin(phase*3.f-2.2f*v+patch.sy*.013f);
                const float sprig=patch.sy>450.f?bell(x,.137f,.126f):bell(x,.828f,.17f);
                px+=sprig*bell(v,.62f,.38f)*sway*std::min(3.8f,patch.w*.064f);
            }
            else if(gardenWing)
            {
                // The gilded wings hinge around the body, never the window.
                const float hinge=spot(.907f,.69f,.089f,.123f);
                const float beat=std::sin(15.f*phase+.7f*std::sin(phase*2.f));
                py+=hinge*beat*std::min(3.f,patch.h*.031f)*std::clamp((.914f-x)*35.f,-1.f,1.f);
            }
            else if (flexible)
            {
                // Distances are fractions of the tray height. Keep glass,
                // stands, hinges and chassis pinned around the soft subjects.
                float dx=0.f,dy=0.f;
                switch (p.kind)
                {
                case 0: // Linear travel of the exposed left piston rod.
                    dx=.031f*std::sin(4.f*phase+.55f*std::sin(4.f*phase))*spot(.107f,.678f,.027f,.068f); break;
                case 1: // Free tails below the rigid wax seal.
                    dx=(.026f*lag+.010f*gust)*spot(.922f,.858f,.030f,.118f); break;
                case 2: // Jellyfish umbrella and tentacles inside the tank.
                    dy=.032f*std::sin(3.f*phase-.36f*gust)*spot(.139f,.459f,.035f,.108f);
                    dx=.044f*std::sin(3.f*phase-6.f*(y-.46f))*spot(.118f,.646f,.039f,.147f); break;
                case 3: // Curtain hem beyond the tieback.
                    dy=(.038f*s+.039f*lag)*spot(.958f,.881f,.045f,.172f);
                    dx=(.019f*c+.021f*gust)*spot(.976f,.845f,.025f,.144f); break;
                case 4: // Bronze glazing bars separate the three fern fronds. Pin each bar and the plant roots.
                {
                    const float wind=.76f*std::sin(2.f*phase+.85f*std::sin(phase))+.24f*gust;
                    if(left){
                        const float leaf=bell(y,.562f,.225f);
                        const float a=bell(x,.096f,.0178f),b=bell(x,.134f,.0118f);
                        dx=leaf*(.062f*a*wind+.041f*b*lag);
                        dy=leaf*(.013f*a*lag+.011f*b*wind);
                    }else{
                        const float flower=spot(.888f,.382f,.025f,.165f);
                        const float side=spot(.912f,.390f,.010f,.110f);
                        dx=.077f*wind*flower+.029f*wind*side;
                        dy=.019f*std::sin(2.f*phase+.85f)*flower;
                    }
                    break;
                }
                case 7: // Flex only the pointed outer wings of the paper crane.
                    dy=-.075f*gust*spot(.950f,.166f,.029f,.235f)
                       +.034f*lag*spot(.985f,.463f,.026f,.083f);
                    dx=.025f*lag*spot(.950f,.166f,.029f,.235f); break;
                case 8: // Velvet ribbon and its lower tail beside the brooch.
                    dy=.051f*lag*spot(.867f,.882f,.030f,.130f)
                       -.047f*gust*spot(.931f,.908f,.033f,.143f);
                    dx=.046f*lag*spot(.939f,.868f,.033f,.143f); break;
                case 10: // Ripple within the water, below the bottle shoulder.
                    dy=.024f*std::sin(2.f*phase-85.f*(x-.126f))*spot(.158f,.616f,.028f,.088f); break;
                case 11: // A gust passes from the rosemary to the thyme and basil. Pots stay on the basket.
                {
                    const float sway=.70f*std::sin(2.f*phase+.66f*std::sin(phase))+.30f*gust;
                    const float herb=std::clamp((.515f-y)/.355f,0.f,1.f);
                    const float rosemary=bell(x,.061f,.055f)*herb;
                    const float thyme=bell(x,.121f,.049f)*std::clamp((.60f-y)/.33f,0.f,1.f);
                    const float basil=bell(x,.177f,.044f)*std::clamp((.51f-y)/.24f,0.f,1.f);
                    dx=.115f*sway*rosemary+.079f*std::sin(2.f*phase-.74f)*thyme
                       +.077f*std::sin(2.f*phase-1.30f)*basil
                       +.099f*std::sin(3.f*phase+4.f*y)*spot(.896f,.170f,.049f,.177f);
                    dy=.036f*std::cos(3.f*phase)*spot(.906f,.091f,.037f,.095f)
                       +.017f*lag*rosemary-.014f*gust*basil;
                    break;
                }
                case 12: // The painted cloud drifts inside the pavilion, under its fixed ribs.
                {
                    const float cloud=spot(.881f,.350f,.032f,.111f);
                    dx=.079f*c*cloud;dy=.056f*s*cloud;
                    break;
                }
                case 13: // Two wing tips with the bat's face and feet anchored.
                    dy=.036f*std::sin(7.f*phase+1.12f*gust)*spot(.973f,.140f,.023f,.103f)
                       -.018f*std::sin(7.f*phase+1.12f*gust-.28f)*spot(.852f,.271f,.022f,.065f); break;
                case 15: // The folded canopy lifts from the shop wall and the tree bends from its trunk.
                    dx=(.054f*std::sin(2.f*phase)+.031f*gust)*spot(.172f,.305f,.031f,.153f);
                    dy=.046f*std::sin(2.f*phase-.5f)*spot(.121f,.679f,.037f,.092f)
                       +.042f*std::sin(3.f*phase+.4f)*spot(.934f,.050f,.013f,.067f); break;
                case 21: // Rock only the floating lotus, inside the right well.
                    dy=.039f*std::sin(phase*3.f-5.f*(y-.343f))*spot(.937f,.343f,.041f,.216f);
                    dx=.019f*std::cos(phase*2.f)*spot(.943f,.426f,.041f,.258f); break;
                case 18: // Fern fronds and flower petals, clear of the terrarium.
                    dx=.054f*gust*spot(.061f,.262f,.026f,.125f)
                       +.037f*lag*spot(.922f,.516f,.023f,.078f); break;
                default: break;
                }
                // End caps can be compressed independently of tray height.
                // Limit travel to the physical scale of the remaining crop
                // and taper before its fixed seam, including at high UI scale.
                const float materialScale=std::min(patch.h,patch.w*ah/patch.sw);
                const float seamX=.48f*std::min(u,1.f-u)*patch.w;
                const float seamY=.48f*std::min(v,1.f-v)*patch.h;
                px+=std::clamp(dx*materialScale,-seamX,seamX);
                py+=std::clamp(dy*materialScale,-seamY,seamY);
            }
            else if (softFrame)
            {
                // Pin the object at its edges and move its actual photographed
                // pixels. A hanging ribbon has more travel than a leaf or paper.
                for(const auto* d:{&subjects.first,&subjects.second})
                {
                    if(!AeloWindowMaterial::flexible(d->finish))continue;
                    const float mask=spot(d->x,d->y,d->rx,d->ry);
                    const float amplitude=std::min(2.3f,d->rx*aw*patch.w/patch.sw*.12f);
                    const float sway=std::sin(phase+float(p.kind)*.5f+(y-d->y)/d->ry);
                    const bool cloth=d->finish==AeloWindowMaterial::Finish::Cloth;
                    px+=mask*amplitude*sway*(cloth?1.f:.58f);
                    py+=mask*amplitude*std::cos(phase+(x-d->x)/d->rx)*.42f;
                }
            }
            else
            {
                if(patch.asset==3 && railEnd){
                    const bool base=patch.sy>ah*.5f;
                    const float beat=std::sin(3.f*phase+(base?1.5f:0.f));
                    if(p.kind==11 && !base){ // Rock the silk loops around the fastened knot.
                        const float loops=bell(u,.27f,.24f)-bell(u,.73f,.24f);
                        py+=patch.h*.085f*beat*loops*bell(v,.49f,.44f);
                    }else if(p.kind==12){ // The two rolled cloud tips breathe at different phases.
                        px+=patch.w*.070f*beat*bell(u,base?.55f:.32f,.35f)*bell(v,.55f,.42f);
                    }else if(p.kind==15){ // The loose paper corner curls along its diagonal crease.
                        py-=patch.h*.084f*beat*bell(u,.27f,.25f)*bell(v,base?.78f:.27f,.24f);
                    }
                }
                if(patch.asset==3 && patch.sy>ah*.5f && (p.kind==7||p.kind==8||p.kind==13))
                {
                    // The weight of the tassel or feather increases toward the
                    // free end; the cord and the metal bezel remain attached.
                    const float free=std::clamp((v-.18f)/.76f,0.f,1.f);
                    const float center=p.kind==8?.51f:p.kind==13?.49f:.52f;
                    px+=patch.w*.067f*std::sin(2.f*phase-.55f*v)*free*free*bell(u,center,.34f);
                }
                const float edge=std::max(bell(x,.045f,.045f),bell(x,.955f,.045f));
                const float tip=patch.asset==3 ? std::max(bell(y,.05f,.05f),bell(y,.95f,.05f)) : bell(y,.08f,.08f);
                px+=s*edge*tip;
                py+=c*edge*tip;
            }
        }
        return Vertex{px,py,std::clamp(sx,0.f,aw),std::clamp(sy,0.f,ah)};
    };
    // The four cells meeting at an interior vertex use exactly the same
    // sample. Carry one scanline forward instead of evaluating it four times.
    std::array<Vertex,49> scanline;
    for(int col=0;col<=columns;++col)scanline[col]=vertex(col,0);
    for (int r=0;r<rows;++r)
    {
        auto d=vertex(0,r+1);
        for (int col=0;col<columns;++col)
        {
            const auto a=scanline[col], b=scanline[col+1], e=vertex(col+1,r+1);
            emit(a,b,e);
            emit(a,e,d);
            scanline[col]=d;
            d=e;
        }
        scanline[columns]=d;
    }
    if(motion && patch.asset==0 && p.kind==17 && right)
    {
        // Mount the original blade pixels on concentric rings, as in a real
        // diaphragm. The outer rail is fixed; the opening changes radius and
        // the blades overlap through a continuous, one-to-one radial mapping.
        constexpr float cx=.9105f,cy=.411f,rx=.0395f,ry=.242f;
        const float drive=std::sin(2.f*phase+.46f*std::sin(phase));
        const int rings=detailed?12:8,steps=detailed?40:28;
        const auto blade=[&](int ring,int step){
            const float r=float(ring)/float(rings),a=float(step)*6.283185307f/float(steps);
            const float radius=r+.72f*drive*r*(1.f-r);
            const float turn=a+.77f*drive*(1.f-r*r);
            return Vertex{patch.x+((cx+rx*radius*std::cos(turn))*aw-patch.sx)*patch.w/patch.sw,
                          patch.y+(cy+ry*radius*std::sin(turn))*ah*patch.h/patch.sh,
                          (cx+rx*r*std::cos(a))*aw,(cy+ry*r*std::sin(a))*ah};
        };
        for(int i=0;i<rings;++i)for(int j=0;j<steps;++j){
            const auto inner=blade(i,j),rimStart=blade(i+1,j),rimEnd=blade(i+1,j+1),innerNext=blade(i,j+1);
            emit(inner,rimStart,rimEnd);if(i)emit(inner,rimEnd,innerNext);
        }
    }
    if(motion && patch.asset==0 && p.kind==19 && right)
    {
        // Compass coordinates on Sunstone's original 1469 × 268 tray. Only the
        // two solid brass hands move. Mirrored dial paper restores the rays
        // under their old position, then the fixed boss occludes the pivot.
        constexpr Point hub{1357.3f,137.f};
        const float angle=1.12f*std::sin(phase+.42f*std::sin(2.f*phase))+.12f*std::sin(3.f*phase);
        const auto projected=[&](Point to,Point from){
            const float tx=to.x*aw/1469.f,ty=to.y*ah/268.f;
            return Vertex{patch.x+(tx-patch.sx)*patch.w/patch.sw,
                          patch.y+(ty-patch.sy)*patch.h/patch.sh,
                          from.x*aw/1469.f,from.y*ah/268.f};
        };
        const auto move=[&](Point q){
            const float x=q.x-hub.x,y=(q.y-hub.y)/.77f;
            return Point{hub.x+x*std::cos(angle)-y*std::sin(angle),
                         hub.y+.77f*(x*std::sin(angle)+y*std::cos(angle))};
        };
        const auto strip=[&](auto shape,bool backing){
            const auto at=[&](Point q){return backing?projected(q,{2.f*hub.x-q.x,q.y}):projected(move(q),q);};
            for(std::size_t i=1;i+1<shape.size();++i)emit(at(shape[0]),at(shape[i]),at(shape[i+1]));
        };
        constexpr std::array<Point,4> upper{{{1355.f,127.f},{1414.f,88.f},{1411.f,96.f},{1367.f,143.f}}};
        constexpr std::array<Point,5> lower{{{1349.f,137.f},{1361.f,144.f},{1328.f,186.f},{1324.f,194.f},{1312.f,189.f}}};
        strip(upper,true);strip(lower,true);strip(upper,false);strip(lower,false);
        const auto center=projected(hub,hub);
        for(int j=0;j<32;++j)
        {
            const auto edge=[&](int k){
                const float a=float(k)*.196349541f;
                const Point q{hub.x+14.8f*std::cos(a),hub.y+15.6f*std::sin(a)};
                return projected(q,q);
            };
            emit(center,edge(j),edge(j+1));
        }
    }
}
namespace DockDetail
{
// These anchors are pixels on the original, uncropped masters. The caller
// maps them through the same two fitted ends used by the underlying paint.
template<class P> void glint(const P& art,Point p,float length,Tint tint)
{
    const float s=length*(.38f+.62f*tint.a);
    art.stroke({p.x-s,p.y},{p.x+s,p.y},2.7f,tint);
    art.stroke({p.x,p.y-.76f*s},{p.x,p.y+.76f*s},3.4f,tint);
    art.glow(p,s*.76f,AeloLivingDock::opacity(tint,.6f));
}

template<class P> void reel(const P& art,Point p,float radius,float angle,Tint tint)
{
    // Overwrite only the toothed hub. Leave the cassette window, spools
    // and printed highlights in the backing untouched.
    const Tint hub{.10f,.05f,.08f,.94f*tint.a};
    art.oval(p,radius,radius,hub,hub,12);
    for(int i=0;i<6;++i)
    {
        const float a=angle+float(i)*AeloLivingDock::turn/6.f;
        const float x=radius*std::cos(a),y=radius*std::sin(a);
        art.stroke({p.x+.52f*x,p.y+.52f*y},{p.x+x,p.y+y},.4f*radius,
                   i?tint:Tint{1.f,1.f,.93f,tint.a});
    }
}

template<class P> void afterhours(const P& art,float phase,float lift,float flash)
{
    // The meter's six lamps run up the slanted side of the tape deck.
    for(float x:{1211.f,1262.f})reel(art,{x,118.f},9.f,4.f*phase,{1.f,.73f,.48f,lift});
    const float level=3.2f+1.5f*std::sin(16.f*phase)+.85f*std::sin(29.f*phase)+2.8f*flash;
    for(int j=0;j<6;++j)
    {
        const float y=138.f-10.f*float(j),x=1322.f-.8f*float(j);
        const float lit=std::clamp(level-float(j),0.f,1.f);
        art.stroke({x,y},{x+27.f,y},5.f,{.24f+.76f*lit,.08f+(j==5?.23f:.6f)*lit,.13f,lift});
    }
    // Follow the painted wisps up from the coffee, fading before the crop.
    for(int strand=0;strand<3;++strand)
    {
        Point last{1432.f,78.f};
        for(int j=1;j<=12;++j)
        {
            const float u=float(j)/12.f;
            const float bend=std::sin(8.f*u-5.f*phase+float(strand)*1.8f);
            const Point next{1432.f+u*(16.f*float(strand-1)+17.f*bend),78.f-63.f*u};
            const float vapor=std::sin(3.141593f*(u-.04f))*(.43f+.19f*bend);
            art.stroke(last,next,3.6f+4.f*u,{1.f,.92f,.82f,lift*vapor});
            last=next;
        }
    }
    art.glow({322,154},20.f,{1.f,.56f,.12f,lift*(.65f+.24f*std::sin(11.f*phase))});
    const float sweep=.5f+.5f*std::sin(4.f*phase);
    const Point arm{331.f-55.f*sweep*sweep,49.f+56.f*sweep};
    art.glow(arm,10.f,{1.f,.95f,.78f,lift*.86f});
    if(flash>.01f)
    {
        glint(art,{261,126},35.f,{1.f,.95f,.77f,flash});
        art.glow({1201,170},30.f,{1.f,.61f,.19f,flash});
    }
}

template<class P> void glasshouse(const P& art,float phase,float lift,float flash)
{
    art.glow({212,104},61.f,{1.f,.74f,.29f,.75f*lift});
    art.glow({1359,94},56.f,{1.f,.84f,.51f,.51f*lift});
    if(flash>.01f)glint(art,{212,104},36.f,{1.f,1.f,.84f,flash});

    // The butterfly lifts from the fern and banks in front of the lantern.
    // Hinge two different lobes on each wing around the body.
    const float flight=3.f*phase,beat=.63f+.37f*std::cos(29.f*phase);
    const Point thorax{91.f+lift*(28.f-41.f*std::cos(flight)),
                       125.f-lift*(36.f+38.f*std::sin(flight))};
    const float bank=-.28f+.49f*std::sin(flight+.6f);
    const float c=std::cos(bank),s=std::sin(bank);
    const auto move=[&](float x,float y){
        return Point{thorax.x+c*x-s*y,thorax.y+s*x+c*y};
    };
    const Tint gold{1.f,.69f,.21f,lift},tip{1.f,.98f,.79f,lift},root{.55f,.23f,.055f,lift};
    art.glow(thorax,32.f,{1.f,.84f,.37f,.51f*lift});
    for(float side:{-beat,beat})
    {
        const Point high=move(29.f*side,-23.f),low=move(26.f*side,8.f);
        const Point crest=move(17.f*side,-20.f),fold=move(23.f*side,-4.f);
        const Point tail=move(17.f*side,21.f),back=move(10.f*side,13.f);
        art.face(thorax,crest,high,root,gold,tip);
        art.face(thorax,high,fold,root,tip,gold);
        art.face(thorax,fold,low,root,gold,tip);
        art.face(thorax,low,back,root,tip,gold);
        art.face(back,low,tail,gold,gold,tip);
        art.stroke(thorax,fold,1.8f,root);
        art.stroke(crest,high,2.5f,tip);
    }
    art.stroke(move(0,-9),move(0,11),4.f,{.29f,.15f,.07f,lift});

    // Unfurl pink side petals within the existing glass cloche, following
    // the sway of the painted stems beneath them.
    const float wind=std::sin(2.f*phase+.85f*std::sin(phase));
    for(Point flower: {Point{1341,95},Point{1369,88},Point{1384,105}})
    {
        flower.x+=wind*(flower.x<1380?11.f:6.f);
        for(float side:{-1.f,1.f})
        {
            const float x=side*(10.f+13.f*lift+5.f*flash);
            const Point outer{flower.x+x,flower.y-14.f+7.f*lift};
            const Point inner{flower.x+.46f*x,flower.y-15.f};
            art.face(flower,outer,inner,{.73f,.21f,.24f,lift},{1.f,.90f,.77f,lift},{1.f,.58f,.58f,lift});
        }
        art.glow(flower,14.f,{1.f,.96f,.76f,.66f*lift});
    }
}

template<class P> void staticHearts(const P& art,float phase,float lift,float flash)
{
    // The viewer cap ends before the master's third LED. Only light the
    // two physical lenses that stay clear of the first live key.
    art.glow({297,134},18.f,{1.f,.21f,.66f,.53f*lift});
    for(int j=0;j<2;++j)
    {
        const float x=289.f+17.f*float(j);
        const float level=.66f+.3f*std::sin(19.f*phase-1.8f*float(j));
        art.stroke({x,149},{x,149.f-(16.f+10.f*float(j))*std::max(flash,level)},
                   8.f,{1.f,.72f,.89f,lift});
    }
    reel(art,{1250.7f,112.2f},11.f,4.f*phase,{.96f,.84f,.86f,lift});
    reel(art,{1333.2f,96.9f},11.f,5.f*phase+.42f,{.96f,.84f,.86f,lift});
    // Walk a pink specular glint along the painted chain links.
    constexpr Point links[]={{1187,178},{1255,189},{1312,176},{1374,141},{1422,68},{1487,125}};
    for(int j=0;j<6;++j)
    {
        const float k=std::max(0.f,std::cos(5.f*phase-.86f*float(j)));
        if(k>.1f)glint(art,links[j],j?17.f:11.f,{1.f,.85f,1.f,lift*k*k*k});
    }
    if(flash>.01f)
    {
        glint(art,{96,42},22.f,{1.f,.85f,1.f,flash});
        glint(art,{265,137},17.f,{1.f,.85f,1.f,flash});
    }
}
}

template<class Emit> void scene(const Profile& p,Part part,int width,int height,double seconds,bool motion,Emit emit,
                                float action=0.f,float strike=1.f)
{
    if (!motion || width<20 || height<20) return;
    if(part==Part::Window){
        if(AeloWindowMaterial::hasInstruments(p.kind))chrome(p,part,width,height,[&](const auto& patch){
            AeloWindowMaterial::instrument(p.kind,patch,seconds,emit);});
        return;
    }
    if(part==Part::Rail)
    {
        if(p.kind==21)AeloKoiGarden::petals(float(width),float(height),seconds,emit);
        return;
    }
    const float w=float(width),h=float(height),time=float(std::fmod(seconds,12.));
    const float phase=time*.5235987756f, pulse=.5f+.5f*std::sin(phase);
    if (part==Part::Header || part==Part::Window)
    {
        const float along=.5f+.5f*std::sin(phase);
        const Tint color{float((p.accent>>16)&255)/255.f,float((p.accent>>8)&255)/255.f,float(p.accent&255)/255.f,.20f};
        AeloCrafted::halo({14.f+(w-28.f)*along,part==Part::Header?-5.f:3.f},5.f,color,emit);
        return;
    }
    if(part!=Part::Dock)return;
    const auto source=p.art[0];
    const float sw=float(source.width()),sh=float(source.height());
    const auto [l,r]=AeloDockFit::ends(w,h*sw*p.leftEnd/sh,h*sw*p.rightEnd/sh);
    const auto map=[&](float x,float y)
    {
        if (x<p.leftEnd) return Point{x/p.leftEnd*l,y*h};
        if (x>1.f-p.rightEnd) return Point{w-r+(x-1.f+p.rightEnd)/p.rightEnd*r,y*h};
        return Point{l+(x-p.leftEnd)/(1.f-p.leftEnd-p.rightEnd)*(w-l-r),y*h};
    };
    if(action>.001f && (p.kind==4 || p.kind==6 || p.kind==9))
    {
        const auto anchor=[&](float x,float y){return map((x-float(source.left))/sw,(y-float(source.top))/sh);};
        const float scale=std::min({h/sh,l/(sw*p.leftEnd),r/(sw*p.rightEnd)});
        const AeloLivingDock::Paint<decltype(anchor),Emit> art{scale,anchor,emit};
        const float lift=std::min(1.f,1.65f*action);
        const float flash=std::clamp(6.75f*strike*(1.f-strike)*(1.f-strike),0.f,1.f);
        if(p.kind==4)DockDetail::glasshouse(art,phase,lift,flash);
        if(p.kind==6)DockDetail::afterhours(art,phase,lift,flash);
        if(p.kind==9)DockDetail::staticHearts(art,phase,lift,flash);
    }
    if(p.kind==6)return; // The vinyl itself is rendered by the turntable atlas.
    if(p.kind==21){AeloKoiGarden::wakes(h,phase,map,emit);return;}
    if (AeloLivingDock::draw(p.kind,phase,time,h,map,emit,action)) return;
    const auto light=[&](float x,float y,float radius,Tint color)
    { AeloCrafted::halo(map(x,y),radius*h,color,emit); };
    const auto line=[&](float x1,float y1,float x2,float y2,float weight,Tint color)
    { AeloCrafted::line(map(x1,y1),map(x2,y2),weight*h,color,emit); };
    const auto paint=[&](float x,float y,Tint color){const auto v=map(x,y);return Colored{v.x,v.y,color};};
    switch (p.kind)
    {
    case 20: // Catch the hand-turned edge of each punched registration hole.
        for (const float x : {.021f, .979f})
        {
            const float angle=phase*3.f+(x<.5f?0.f:2.4f);
            // A small rolling arc follows the grommet lip, the dark hole remains open.
            for(int i=0;i<6;++i)
            {
                const float a=angle-.19f*float(i),b=a-.19f;
                const float u=x+.0071f*std::cos(a),v=.515f+.09f*std::sin(a);
                if(!i)light(u,v,.058f,{.92f,.94f,1.f,.38f+.49f*action});
                line(u,v,x+.0071f*std::cos(b),.515f+.09f*std::sin(b),.017f,
                     {1.f,.96f,.83f,.91f-.14f*float(i)});
            }
        }
        break;
    case 0: // A charge follows the existing tilted coil inside the reactor.
    {
        const auto coil=[](float a){return Point{.823f+.029f*std::cos(a),
            .430f-.058f*std::cos(a)+.032f*std::sin(a)};};
        for(int j=0;j<16;++j)
        {
            const float k=float(j)/16.f,a=4.f*phase-1.48f+k*1.48f;
            const auto from=coil(a),to=coil(a+.095f);
            line(from.x,from.y,to.x,to.y,.031f,{.24f,.97f,1.f,.13f+.65f*k});
            line(from.x,from.y,to.x,to.y,.011f,{.87f,1.f,1.f,.26f+.66f*k});
        }
        for(int j=0;j<3;++j){
            const float k=std::fmod(time/2.f+float(j)/3.f,1.f);
            line(.819f,.602f-.259f*k,.826f,.602f-.259f*k,.011f,
                 {.67f,1.f,1.f,.60f*std::sin(3.14159265f*k)});
        }
        for(int j=0;j<6;++j){
            const float level=std::max(action,.5f+.5f*std::cos(4.f*phase-1.08f*float(j))),y=.580f-.040f*float(j);
            line(.8195f,y,.8255f,y,.025f,{.01f+.72f*level,.28f+.72f*level,
                 .30f+.70f*level,.76f});
        }
        break;
    }
    case 11: // Steam rises from the actual spout, fanning out along the painted vapour.
        for(int strand=0;strand<2;++strand)
        {
            const auto curl=[&](float u){
                const float bend=std::sin(6.8f*u-phase*4.f+float(strand)*1.6f);
                return Point{.858f+.043f*u*u+.016f*u*bend,.402f-u*.368f};
            };
            auto prev=curl(0.f);
            for(int j=1;j<=14;++j)
            {
                const float u=float(j)/14.f;
                const auto next=curl(u);
                const float steam=(.36f+.26f*action)*std::sin(3.14159265f*(u-.035f));
                line(prev.x,prev.y,next.x,next.y,.013f+.021f*u,{1.f,.96f,.89f,steam});
                prev=next;
            }
        }
        break;
    case 4: // Leaves stay behind the glass. Rain tracks down individual panes.
        for (int j=0;j<12;++j)
        {
            constexpr float panes[]{.066f,.072f,.084f,.092f,.100f,.112f,.115f,.131f,.138f,.146f,.155f,.159f};
            const float k=std::fmod(time/(j%2?2.f:3.f)+.381966f*float(j),1.f);
            const float progress=.35f*k+.65f*k*k;
            const float x=panes[j],y=.379f+.421f*progress;
            const float alpha=(.79f+.18f*action)*std::sin(3.14159265f*k);
            line(x+.0013f,y-.065f,x,y,.013f,{.70f,.88f,.89f,.77f*alpha});
            light(x,y,.024f,{.81f,.96f,1.f,alpha});
            line(x,y-.012f,x+.0003f,y+.004f,.014f,{.86f,.98f,1.f,alpha});
        }
        break;
    case 5: // Light cascades around the individual stained-glass petals,
            // leaving the metal leading and outer tracery dark.
        for(int j=0;j<10;++j)
        {
            const float a=-1.57079633f+.62831853f*float(j);
            const float wave=std::max(action*.85f,.5f+.5f*std::cos(3.f*phase-a));
            const float glow=.91f*wave*wave;
            const Tint lightColor{.99f,.63f+.23f*wave,1.f,glow};
            const Tint shadeColor{.12f,.035f,.22f,.60f*(1.f-wave)};
            const float dx=std::cos(a),dy=std::sin(a);
            const auto pane=[&](float distance,float across,float coverage,Tint tint){
                tint.a*=coverage;
                return paint(.098f+.053f*(dx*distance-dy*across),.550f+.325f*(dy*distance+dx*across),tint);
            };
            for(const auto tint:{shadeColor,lightColor}){
                const auto center=pane(.57f,0.f,1.f,tint),inner=pane(.13f,0.f,.10f,tint),outer=pane(.91f,0.f,.11f,tint);
                const auto left=pane(.63f,-.178f,.05f,tint),right=pane(.63f,.178f,.05f,tint);
                emit(center,left,inner);emit(center,outer,left);emit(center,right,outer);emit(center,inner,right);
            }
        }
        break;
    case 9: // The heart CRT scan narrows toward the pointed bottom of the glass.
    {
        const float k=std::fmod(time/4.f,1.f),y=.317f+k*.252f;
        const float cx=.111f,half=.031f-.016f*k;
        line(cx-half,y,cx+half,y,.006f,{.86f,.54f,.92f,.34f*std::sin(3.141593f*k)});
        break;
    }
    case 12: // Pearlescence crosses the crystal; the armillary, spindle and stand stay rigid.
        light(.108f+.010f*std::sin(phase),.390f+.029f*std::cos(phase),
              .094f,{.94f,.82f,1.f,.20f+.15f*pulse});
        break;
    case 13: // Waxing and waning travel across five engraved lunar discs.
        for(int moon=0;moon<5;++moon)
        {
            constexpr float cx[]{.074f,.093f,.123f,.153f,.174f},cy[]{.424f,.296f,.249f,.296f,.424f};
            const float rx=moon==2?.0114f:.0088f,ry=moon==2?.084f:.068f;
            const float sun=phase*2.f+.72f*float(moon-2);
            const float sunX=std::sin(sun),sunZ=std::cos(sun);
            std::array<std::array<Colored,16>,4> rings;
            for(int ring=0;ring<4;++ring){
                const float radius=float(ring)/3.f,z=std::sqrt(std::max(0.f,1.f-radius*radius));
                for(int edge=0;edge<16;++edge){
                    const float angle=float(edge)*.392699082f,x=radius*std::cos(angle),y=radius*std::sin(angle);
                    const float shade=std::clamp(.5f-2.3f*(x*sunX+z*sunZ),0.f,1.f);
                    rings[ring][edge]=paint(cx[moon]+rx*x,cy[moon]+ry*y,{.075f,.065f,.12f,.79f*shade*(1.f-.75f*action)});
                }
            }
            for(int band=0;band<3;++band)for(int edge=0;edge<16;++edge){
                const int next=(edge+1)%16;
                emit(rings[band][edge],rings[band+1][edge],rings[band+1][next]);
                if(band)emit(rings[band][edge],rings[band+1][next],rings[band][next]);
            }
        }
        break;
    case 16: // Three pixel messages use the perspective of the illustrated LCD.
    {
        const auto screen=[&](float x,float y,Tint color){
            const float u=(.0670f+.0180f*y)*(1.f-x)+(.1399f+.0170f*y)*x;
            const float v=(.208f+.319f*y)*(1.f-x)+(.162f+.320f*y)*x;
            return paint(u,v,color);
        };
        const auto box=[&](float l,float t,float r,float b,Tint color){
            const auto a=screen(l,t,color),v=screen(r,t,color),c=screen(r,b,color),d=screen(l,b,color);
            emit(a,v,c);emit(a,c,d);
        };
        box(0,0,1,1,{.30f,.018f,.13f,.95f});
        constexpr std::array<std::array<const char*,7>,3> patterns{{
            {{"11000000011","10100000101","10011111001","10000000001","00101010100","10000100001","01111011110"}},
            {{"11111111111","11000000011","10100000101","10010001001","10001110001","10000000001","11111111111"}},
            {{"00110001100","01111011110","11111111111","11111111111","01111111110","00111111100","00001110000"}}
        }};
        // The next message scans down the LCD one row at a time. On action
        // the keypad chases the signal and the display answers with a heart.
        const int message=int(time/2.f)%3;
        const float scan=std::fmod(time,2.f);
        for(int row=0;row<7;++row){
            const int pose=action>.34f?2:scan<.035f*float(row)?(message+2)%3:message;
            const char* bits=patterns[std::size_t(pose)][std::size_t(row)];
            for(int x=0;x<11;){
                if(bits[x]!='1'){++x;continue;}
                const int first=x++;while(x<11 && bits[x]=='1')++x;
                box(.13f+.068f*float(first),.22f+.095f*float(row),
                    .13f+.068f*float(x)-.010f,.30f+.095f*float(row),{1.f,.69f,.88f,.96f});
            }
        }
        for(int j=0;j<3;++j)
            box(.06f+float(j)*.052f,.17f-.036f*float(j),.09f+float(j)*.052f,.18f,{1.f,.73f,.86f,.91f});
        box(.77f,.08f,.92f,.13f,{1.f,.68f,.86f,.92f});
        for(int row=0;row<3;++row)for(int col=0;col<3;++col)
        {
            const float led=.5f+.5f*std::cos(phase*6.f-.66f*float(row*3+col));
            const float x=.116f+.024f*float(col)+.011f*float(row);
            const float y=.70f-.023f*float(col)+.042f*float(row);
            light(x,y,.042f,{1.f,.92f,.97f,.69f*led*led+.30f*action});
        }
        break;
    }
    default: break;
    }
}
inline int glyph(AeloIcons::Icon id)
{
    constexpr std::array icons{AeloIcons::Icon::Photo,AeloIcons::Icon::Outfit,AeloIcons::Icon::Sky,AeloIcons::Icon::Chat,
        AeloIcons::Icon::Voice,AeloIcons::Icon::Palette,AeloIcons::Icon::Build,AeloIcons::Icon::Home,AeloIcons::Icon::People,
        AeloIcons::Icon::Map,AeloIcons::Icon::Folder,AeloIcons::Icon::Search,AeloIcons::Icon::Settings};
    for(std::size_t i=0;i<icons.size();++i)if(icons[i]==id)return int(i);return -1;
}
inline int authoredIndex(AeloIcons::Icon icon)
{
    if(icon==AeloIcons::Icon::View && active && active->kind==21)return 7;
    if(icon==AeloIcons::Icon::Apps)return 6;
    const int index=glyph(icon);
    return index<7?index:-1;
}
struct KeyScope
{
    int previous;
    explicit KeyScope(AeloIcons::Icon icon):previous(currentKey){currentKey=std::max(0,authoredIndex(icon));}
    ~KeyScope(){currentKey=previous;}
};
using IconPainter=bool(*)(AeloIcons::Icon,float,float,float,float,float,float,float,float,bool);
inline IconPainter paintIcon=nullptr;
}
