/** Native premium artwork. Original assets; SPDX-License-Identifier: LGPL-2.1-only. */
#pragma once
#include "llaurexacomponents.h"
#include "llaeloappearance.h"
#include "llaelomeridianpalette.h"
#include "llfontgl.h"
#include "llformat.h"
#include "llaelonativeoriginals.h"
#include "llaelopremiumlayout.h"
#include "llaelonativemotion.h"
#include "llaelopixelblushlayout.h"
#include "llaelocraftedlayout.h"
#include "llaelolegacyscenemotion.h"
#include "llaelopremiumreference.h"
#include "llaelopremiumatelier.h"
#include "llaelodockmotion.h"
#include "llaelofluid.h"
#include "llaelokoigarden.h"
#include "llaeloreferenceheader.h"
#include "llframetimer.h"
#include "llaelovoidshare.h"
#include "llaeloparadoxshare.h"
#include "lllocalcliprect.h"
#include "llpointer.h"
#include "llimagegl.h"
#include "lltexture.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace AeloNativePremium
{
enum class Surface { Button, Hover, Pressed, Selected, Dock, VerticalDock, Compass, Window, Panel, Chat, Close, Minimize,
    Utility, UtilityHover, UtilityPressed, UtilitySelected, Field, FieldFocused, TopBar };
struct Theme { const char* id; const char* name; const char* purchase; };
inline constexpr std::array themes{
    Theme{"rift","RIFT","rift_theme"},
    Theme{"wildcard","Wild Card","wildcard_theme"},
    Theme{"graffiti","Graffiti","graffiti_theme"},
    Theme{"switchboard","Switchboard","switchboard_theme"},
    Theme{"papercraft","Papercraft","papercraft_theme"},
    Theme{"ghostlight","Ghostlight","ghostlight_theme"},
    Theme{"typeset","TYPESET","typeset_theme"},
    Theme{"drift","Drift","drift_theme"},
    Theme{"murmur","Murmur","murmur_theme"},
    Theme{"thorn","Thorn","thorn_theme"},
    Theme{"vesper","Vesper","vesper_theme"},
    Theme{"seam","Seam","seam_theme"},
    Theme{"void","VOID","void_theme"},
    Theme{"paradox","Paradox","paradox_theme"},
    Theme{"mono","MONO","mono_theme"},
    Theme{"frequency","Frequency","frequency_theme"},
    Theme{"chroma","CHROMA","chroma_theme"},
    Theme{"trace","TRACE","trace_theme"},
    Theme{"sidekick","SIDEKICK","sidekick_theme"},
    Theme{"meridian","MERIDIAN","meridian_theme"},
    // White is the default when opening this one purchase from the shop.
    Theme{"isoline","ISOLINE White","isoline_theme"},
    Theme{"isoline_dark","ISOLINE Dark","isoline_theme"},
    Theme{"mecha_pulse","Mecha Pulse","mecha_pulse_theme"},
    Theme{"crimson_court","Crimson Court","crimson_court_theme"},
    Theme{"deep_current","Deep Current","deep_current_theme"},
    Theme{"velvet_hour","Velvet Hour","velvet_hour_theme"},
    Theme{"glasshouse","Glasshouse","glasshouse_theme"},
    Theme{"gothic_eclipse","Gothic Eclipse","gothic_eclipse_theme"},
    Theme{"lofi_afterhours","Lo-fi Afterhours","lofi_afterhours_theme"},
    Theme{"sakura_daydream","Sakura Daydream","sakura_daydream_theme"},
    Theme{"velvet_senpai","Velvet Senpai","velvet_senpai_theme"},
    Theme{"static_hearts","Static Hearts","static_hearts_theme"},
    Theme{"seaside_reverie","Seaside Reverie","seaside_reverie_theme"},
    Theme{"cozy_breeze","Cozy Breeze","cozy_breeze_theme"},
    Theme{"dreem","Dreem","dreem_theme"},
    Theme{"moonveil","Moonveil","moonveil_theme"},
    Theme{"contact_sheet","Contact Sheet","contact_sheet_theme"},
    Theme{"arcade_cabinet","Arcade Cabinet","hudpack_arcade_cabinet"},
    Theme{"paper_district","Paper District","hudpack_paper_district"},
    Theme{"sample_room","Sample Room","hudpack_sample_room"},
    Theme{"night_service","Night Service","hudpack_night_service"},
    Theme{"kitty_hotline","Kitty Hotline","hudpack_kitty_hotline"},
    Theme{"chromaforge","Chromaforge","hudpack_chromaforge"},
    Theme{"lumen_grove","Lumen Grove","hudpack_lumen_grove"},
    Theme{"sunstone_relay","Sunstone Relay","hudpack_sunstone_relay"},
    Theme{"pixel_blush","Pixel Blush","hudpack_pixel_blush"},
    Theme{"ink_mischief","Ink & Mischief","hudpack_ink_mischief"},
    Theme{"noir_studio","Noir Studio","hudpack_noir_studio"},
    Theme{"aura","Aura","hudpack_aura"},
    Theme{"oxblood","Oxblood","hudpack_oxblood"},
    Theme{"archive","Archive","hudpack_archive"},
    Theme{"afterimage","Afterimage","hudpack_afterimage"},
    Theme{"milk_and_honey","Milk and Honey","hudpack_milk_and_honey"},
    Theme{"titanium","Titanium","hudpack_titanium"},
    Theme{"blush_index","Blush Index","hudpack_blush_index"},
    Theme{"koi_garden","Koi Garden","hudpack_koi_garden"}};

inline const Theme* find(std::string_view id)
{
    for(const auto& theme:themes)if(id==theme.id)return &theme;
    return nullptr;
}
inline const Theme* purchasedAs(std::string_view id)
{
    for(const auto& theme:themes)if(id==theme.purchase)return &theme;
    return nullptr;
}
inline constexpr bool isIsoline(std::string_view id)
{
    return id == "isoline" || id == "isoline_dark";
}
inline constexpr bool isMeridian(std::string_view id) { return id == "meridian"; }
inline constexpr bool isSidekick(std::string_view id) { return id == "sidekick"; }
inline constexpr bool isTrace(std::string_view id) { return id == "trace"; }
inline constexpr bool isRift(std::string_view id) { return id=="rift"; }
inline constexpr bool isWildCard(std::string_view id) { return id=="wildcard"; }
inline constexpr bool isWorld(std::string_view id)
{
    return id=="graffiti" || id=="switchboard" || id=="papercraft" || id=="ghostlight" || id=="typeset" || id=="drift" || id=="chroma" || id=="frequency" || id=="mono" ||
           id=="murmur" || id=="thorn" || id=="vesper" || id=="seam" || id=="void" || id=="paradox";
}
inline constexpr bool customFinish(std::string_view id) { return isRift(id) || isWildCard(id) || isWorld(id); }
inline constexpr bool isSignature(std::string_view id) { return customFinish(id) || isIsoline(id) || isMeridian(id) || isSidekick(id) || isTrace(id); }
inline bool illustratedDockKeys()
{
    return AeloReference::enabled() || AeloPixelBlush::active || AeloEditorial::active || AeloCrafted::enabled();
}
inline const Theme* signaturePurchase(std::string_view purchase)
{
    const auto* theme = purchasedAs(purchase);
    return theme && isSignature(theme->id) ? theme : nullptr;
}
// Window rims sit on the outside of the window: the painted band lies over
// the window's edge and beyond it, never over its contents. Callers that
// capture a window (the open animation) widen their capture by this much.
inline constexpr S32 windowRimOutset = 9;
// The painted corners and crests of the dark Signatures stand this far outside their windows.
inline constexpr S32 darkRimOutset = 28;
// Void's splinters stand further out, and its fingers reach over them.
inline constexpr S32 voidRimOutset = 54;
// Paradox's film curls out this far.
inline constexpr S32 paradoxRimOutset = 40;
inline S32 windowOutset(std::string_view id)
{
    if (id == "thorn" || id == "vesper" || id == "seam" || id == "murmur") return darkRimOutset;
    if (id == "void") return voidRimOutset;
    if (id == "paradox") return paradoxRimOutset;
    return find(id) ? windowRimOutset : 0;
}
inline bool migrated(std::string_view id)
{
    const auto* theme=find(id);return theme&&std::string_view(theme->purchase).starts_with("hudpack_");
}
inline bool localSelection(std::string_view id)
{
    return isSignature(id) || migrated(id);
}

inline constexpr std::array<S32,13> buttonSizes{24,32,40,48,56,64,80,96,112,128,160,192,256};
// Space outside the live keys belongs to the sculpted dock end ornaments.
inline S32 dockEndGutter(S32 height,std::string_view id={})
{
    if(isMeridian(id))return 6;
    if(isSignature(id))return 2;
    // Keys can use the quiet inner connector of each cap. Reserve only the
    // outer subject, rather than adding a second empty spacer after the art.
    return AeloPremiumLayout::dockPadding(height,id);
}
struct Sample
{
    LLPointer<LLTexture> texture;
    F32 usedU=1.f,usedV=1.f;
    S32 pixels=0;
};
struct Picture:Sample
{
    // Which parts of this artwork move, and how (design/native-premium-2026/
    // motion-maps). Same layout as the picture; empty when the theme has none.
    Sample motionMap;
    std::array<F32,4> content{0.f,0.f,1.f,1.f};
    F32 aspect=1.f;
    LLColor4 average=LLColor4::black;
    LLColor4 darkPatch=LLColor4::black,lightPatch=LLColor4::black;
};
struct Tile:Picture
{
    std::array<Sample,buttonSizes.size()> controls;
    std::vector<std::array<F32,2>> outline;
};
struct Artwork
{
    std::array<Picture,AeloAtelier::Count> atelier;
    std::array<Picture,6> reference;
    Picture authoredKeys;
    Picture dockLayers;
    AeloDockMotion::Atlas dockAtlas{};
    bool hasHeaderCards=false;
    std::array<Picture,6> crafted;
    std::array<Picture,4> editorial;
    std::array<Picture,4> pixelChrome;
    std::array<Tile,16> tiles;
    // Original authored compass, opaque material well, and full dock frame.
    std::array<Picture,3> originals;
    // A readiness handle retained for existing consumers. Controls have optical
    // sizes; other ornaments have isolated mips. No neighboring art is sampled.
    LLPointer<LLTexture> texture;
    std::string id;
    bool motion=true;
    bool guiV2=true;
    F64 readyAt=0.;
};
// Only the active artwork is held here. The viewer thread swaps complete loads.
inline Artwork artwork;
#include "llaelomeridian.inc"
#include "llaeloisoline.inc"
#include "llaelosidekick.inc"
#include "llaelotracestyle.inc"
#include "llaelosignaturefinish.inc"
#include "llaeloisolineland.inc"
#include "llaelosignaturetitles.inc"
#include "llaelonightwindows.inc"
#include "llaelovoidwindows.inc"
#include "llaeloparadoxwindows.inc"
inline bool artworkLoadFailed=false;

struct CompassSpec { const char* id;F32 wings,wingHeight,trim,crest,roundness; };
inline constexpr std::array compassSpecs{
    CompassSpec{"mecha_pulse",.19f,.72f,.10f,.18f,.12f},
    CompassSpec{"rift",.17f,.73f,.06f,.16f,.07f},
    CompassSpec{"wildcard",.17f,.73f,.06f,.15f,.19f},
    CompassSpec{"graffiti",.17f,.73f,.06f,.15f,.19f},
    CompassSpec{"switchboard",.17f,.73f,.06f,.15f,.19f},
    CompassSpec{"papercraft",.17f,.73f,.06f,.15f,.19f},
    CompassSpec{"ghostlight",.17f,.73f,.06f,.15f,.19f},
    CompassSpec{"typeset",.16f,.69f,.06f,.14f,.19f},
    CompassSpec{"drift",.16f,.70f,.05f,.14f,.10f},
    CompassSpec{"murmur",.14f,.72f,.06f,.12f,.08f},
    CompassSpec{"thorn",.14f,.72f,.06f,.12f,.08f},
    CompassSpec{"vesper",.14f,.72f,.06f,.12f,.08f},
    CompassSpec{"seam",.14f,.72f,.06f,.12f,.08f},
    CompassSpec{"void",.14f,.72f,.06f,.12f,.08f},
    CompassSpec{"paradox",.14f,.72f,.06f,.12f,.08f},
    CompassSpec{"mono",.14f,.72f,.06f,.12f,.08f},
    CompassSpec{"frequency",.16f,.70f,.05f,.14f,.10f},
    CompassSpec{"chroma",.16f,.70f,.05f,.14f,.10f},
    CompassSpec{"trace",.16f,.70f,.05f,.14f,.10f},
    CompassSpec{"sidekick",.16f,.70f,.05f,.14f,.10f},
    CompassSpec{"meridian",.16f,.70f,.05f,.14f,.10f},
    CompassSpec{"isoline",.16f,.70f,.05f,.14f,.10f},
    CompassSpec{"isoline_dark",.16f,.70f,.05f,.14f,.10f},
    CompassSpec{"crimson_court",.22f,.84f,.085f,.21f,.30f},
    CompassSpec{"deep_current",.22f,.68f,.10f,.19f,.48f},
    CompassSpec{"velvet_hour",.21f,.78f,.075f,.22f,.42f},
    CompassSpec{"glasshouse",.22f,.88f,.085f,.20f,.38f},
    CompassSpec{"gothic_eclipse",.23f,.82f,.08f,.23f,.19f},
    CompassSpec{"lofi_afterhours",.19f,.67f,.075f,.18f,.34f},
    CompassSpec{"sakura_daydream",.22f,.80f,.075f,.21f,.46f},
    CompassSpec{"velvet_senpai",.22f,.78f,.07f,.22f,.45f},
    CompassSpec{"static_hearts",.21f,.78f,.08f,.20f,.28f},
    CompassSpec{"seaside_reverie",.22f,.69f,.09f,.20f,.48f},
    CompassSpec{"cozy_breeze",.21f,.80f,.08f,.20f,.44f},
    CompassSpec{"dreem",.22f,.79f,.07f,.21f,.46f},
    CompassSpec{"moonveil",.23f,.84f,.07f,.20f,.43f},
    CompassSpec{"contact_sheet",.18f,.75f,.10f,.17f,.06f},
    CompassSpec{"arcade_cabinet",.20f,.80f,.11f,.20f,.12f},
    CompassSpec{"paper_district",.20f,.74f,.085f,.18f,.12f},
    CompassSpec{"sample_room",.20f,.76f,.09f,.19f,.10f},
    CompassSpec{"night_service",.19f,.72f,.09f,.18f,.16f},
    CompassSpec{"kitty_hotline",.22f,.81f,.07f,.23f,.48f},
    CompassSpec{"chromaforge",.20f,.78f,.10f,.20f,.19f},
    CompassSpec{"lumen_grove",.23f,.86f,.08f,.21f,.44f},
    CompassSpec{"sunstone_relay",.21f,.78f,.10f,.20f,.24f},
    CompassSpec{"pixel_blush",.18f,.78f,.06f,.16f,.08f},
    CompassSpec{"ink_mischief",.17f,.80f,.07f,.15f,.12f},
    CompassSpec{"noir_studio",.16f,.88f,.08f,.12f,.12f},
    CompassSpec{"aura",.16f,.88f,.08f,.12f,.12f},
    CompassSpec{"oxblood",.16f,.88f,.08f,.12f,.12f},
    CompassSpec{"archive",.16f,.88f,.08f,.12f,.12f},
    CompassSpec{"afterimage",.16f,.88f,.08f,.12f,.12f},
    CompassSpec{"milk_and_honey",.16f,.88f,.08f,.12f,.12f},
    CompassSpec{"titanium",.16f,.88f,.08f,.12f,.12f},
    CompassSpec{"blush_index",.16f,.88f,.08f,.12f,.12f},
    CompassSpec{"koi_garden",.18f,.80f,.07f,.18f,.12f}};
inline const CompassSpec& compassSpec(std::string_view id)
{
    for(const auto& spec:compassSpecs)if(id==spec.id)return spec;
    return compassSpecs[0];
}
struct CompassLayout { LLRect body,text,leftWing,rightWing,crest,topTrim,bottomTrim;F32 radius=0.f; };
inline CompassLayout compassLayout(std::string_view id,const LLRect& box)
{
    const auto& spec=compassSpec(id);const S32 h=box.getHeight(),w=box.getWidth();
    const bool compact=w>=h*7;
    const F32 scale=F32(h)/(compact?32.f:88.f);
    const S32 pad=llmax(2,ll_round(6.f*scale)),trim=llmax(2,ll_round(F32(h)*spec.trim));
    const S32 wing=llmin(ll_round(F32(w)*spec.wings),ll_round(F32(h)*1.2f));
    const S32 wingH=llmin(h-pad*2,ll_round(F32(h)*spec.wingHeight));
    CompassLayout layout;
    layout.body=LLRect(box.mLeft+pad,box.mTop-pad-trim/2,box.mRight-pad,box.mBottom+pad+trim/2);
    layout.radius=F32(h)*spec.roundness;
    layout.leftWing=LLRect(box.mLeft,box.getCenterY()+(wingH+1)/2,box.mLeft+wing,box.getCenterY()-wingH/2);
    layout.rightWing=LLRect(box.mRight-wing,layout.leftWing.mTop,box.mRight,layout.leftWing.mBottom);
    const S32 railInset=llmax(pad,wing/2);
    layout.topTrim=LLRect(box.mLeft+railInset,box.mTop-pad,box.mRight-railInset,box.mTop-pad-trim);
    layout.bottomTrim=LLRect(layout.topTrim.mLeft,box.mBottom+pad+trim,layout.topTrim.mRight,box.mBottom+pad);
    const S32 crest=llmax(6,ll_round(F32(h)*spec.crest));
    layout.crest=LLRect(box.getCenterX()-crest,box.mBottom+crest+pad,box.getCenterX()+crest,box.mBottom+pad);
    if(compact)layout.crest=LLRect(box.getCenterX()-h/2,box.mTop-pad,box.getCenterX()+h/2,box.mBottom+pad);
    layout.text=LLRect(box.mLeft+wing+pad,box.mTop-llmax(5,ll_round(10.f*scale)),
        box.mRight-wing-pad,box.mBottom+llmax(10,ll_round(16.f*scale)));
    if(const auto* original=AeloNativeOriginals::find(id);original&&original->compassAspect>0.f)
    {
        const S32 width=llmin(w,ll_round(F32(h)*original->compassAspect));
        const S32 height=llmin(h,ll_round(F32(w)/original->compassAspect));
        layout.body=LLRect(box.getCenterX()-width/2,box.getCenterY()+(height+1)/2,
            box.getCenterX()+(width+1)/2,box.getCenterY()-height/2);
        // The postcard skyline reaches the left third of the sky. Reserve
        // both islands and the lower waterline for the painted landscape.
        const bool postcard=id=="ink_mischief";
        const S32 margin=width*(postcard?33:21)/100;
        layout.text=LLRect(layout.body.mLeft+margin,layout.body.mTop-llmax(3,postcard?height*14/100:height/5),
            layout.body.mRight-margin,layout.body.mBottom+llmax(3,postcard?height/4:height/12));
    }
    return layout;
}

inline const AeloNativeOriginals::Art* compassWarp=nullptr;
inline LLRect compassWarpBox;
struct MotionContext
{
    const AeloNativeMotion::Profile* profile=nullptr;
    LLRect box;
    F32 phase=0.f,gain=1.f;
    bool detailed=true,stationary=false;
};
inline MotionContext motionContext;
struct MotionScope
{
    MotionContext previous;
    MotionScope(std::string_view id,const LLRect& box,F64 now,bool enabled,bool detailed,F32 gain):previous(motionContext)
    {
        const auto* profile=enabled?AeloNativeMotion::find(id):nullptr;
        const F32 phase=profile?F32(std::fmod(now,F64(profile->period))/F64(profile->period))*F_TWO_PI:0.f;
        motionContext={profile,box,phase,gain,detailed};
    }
    ~MotionScope(){motionContext=previous;}
};
inline AeloNativeMotion::Point motionAt(F32 x,F32 y)
{
    if(!motionContext.profile||motionContext.box.isEmpty())return {};
    return AeloNativeMotion::sample(*motionContext.profile,motionContext.phase,
        llclamp((x-F32(motionContext.box.mLeft))/F32(motionContext.box.getWidth()),0.f,1.f),
        llclamp((y-F32(motionContext.box.mBottom))/F32(motionContext.box.getHeight()),0.f,1.f),motionContext.gain);
}
inline F32 compassDepth(const AeloNativeOriginals::Art& art,const std::array<int,11>& edge,F32 percent)
{
    constexpr std::array<S32,11> stations{0,6,15,25,36,50,64,75,85,94,100};
    for(size_t i=1;i<stations.size();++i)if(percent<=F32(stations[i]))
    {
        F32 t=(percent-F32(stations[i-1]))/F32(stations[i]-stations[i-1]);
        if(art.curved)t=t*t*(3.f-2.f*t);
        return F32(edge[i-1])+t*F32(edge[i]-edge[i-1]);
    }
    return F32(edge.back());
}
inline void artVertex(F32 x,F32 y,const AeloNativeMotion::Point* supplied=nullptr)
{
    const auto motion=supplied?*supplied:motionAt(x,y);
    if(compassWarp&&!compassWarpBox.isEmpty())
    {
        const F32 percent=llclamp((x-F32(compassWarpBox.mLeft))/F32(compassWarpBox.getWidth())*100.f,0.f,100.f);
        const F32 roof=F32(compassWarpBox.mTop)-F32(compassWarpBox.getHeight())*.01f*compassDepth(*compassWarp,compassWarp->roof,percent);
        const F32 floor=F32(compassWarpBox.mTop)-F32(compassWarpBox.getHeight())*.01f*compassDepth(*compassWarp,compassWarp->floor,percent);
        y=floor+(y-F32(compassWarpBox.mBottom))/F32(compassWarpBox.getHeight())*(roof-floor);
    }
    gGL.vertex2f(x+(motionContext.stationary?0.f:motion.dx),y+(motionContext.stationary?0.f:motion.dy));
}

// Motion maps. The viewer's UI shader (uiF.glsl) reads the bound artwork's
// map so only the parts that should move do: water flows, flames flicker,
// shells shimmer, plants sway. Frames, rims and text wells stay still. The
// viewer installs these hooks; llui never touches its shader directly.
struct MotionMapHooks
{
    bool (*begin)(LLTexture* map,const std::array<F32,4>& scaleAndExtent,F32 strength)=nullptr;
    void (*end)()=nullptr;
};
inline MotionMapHooks motionMapHooks;
inline const Sample* activeMotion=nullptr;
inline F32 activeUsedU=1.f,activeUsedV=1.f;
inline void setActiveMotion(const Sample* map,F32 usedU,F32 usedV)
{
    activeMotion=map&&map->texture?map:nullptr;activeUsedU=usedU;activeUsedV=usedV;
}
struct MotionMapDraw
{
    bool on=false;
    MotionMapDraw()
    {
        if(!activeMotion||!artwork.motion||!motionMapHooks.begin||activeUsedU<=0.f||activeUsedV<=0.f)return;
        // Art UV -> map UV, and the art's own UV extent (the picture spans 0..used).
        on=motionMapHooks.begin(activeMotion->texture.get(),{activeMotion->usedU/activeUsedU,activeMotion->usedV/activeUsedV,
            activeUsedU,activeUsedV},motionContext.detailed?1.f:.6f);
    }
    ~MotionMapDraw(){if(on&&motionMapHooks.end)motionMapHooks.end();}
    MotionMapDraw(const MotionMapDraw&)=delete;
    MotionMapDraw& operator=(const MotionMapDraw&)=delete;
};

inline void quad(const LLRect& box,F32 u0,F32 v0,F32 u1,F32 v1,F32 alpha,const LLColor4& tint=LLColor4::white,bool flow=false)
{
    if(box.isEmpty())return;
    const MotionMapDraw motionMap;
    // The isolated textures contain premultiplied alpha, including their mips.
    gGL.begin(LLRender::TRIANGLES);
    // Subdivide only visible artwork, never the widgets or their text. The
    // reduced-effects path keeps material motion with a smaller fixed mesh.
    // A fixed small bezel still needs an interior vertex: a one-cell mesh has
    // only pinned corners and would silently lose all material UV animation.
    const S32 minimum=flow&&motionContext.stationary&&artwork.guiV2?2:1;
    const S32 columns=motionContext.profile?llclamp(box.getWidth()/(motionContext.detailed?24:48),minimum,12):1;
    const S32 rows=motionContext.profile?llclamp(box.getHeight()/24,minimum,motionContext.detailed?4:2):1;
    const auto vertex=[&](F32 u,F32 v){
        const F32 x=F32(box.mLeft)+u*F32(box.getWidth()),y=F32(box.mBottom)+v*F32(box.getHeight());
        const auto motion=motionAt(x,y);
        gGL.color4f(tint.mV[0]*alpha*motion.light,tint.mV[1]*alpha*motion.light,
            tint.mV[2]*alpha*motion.light,tint.mV[3]*alpha);
        const F32 flowWeight=motionContext.stationary&&!artwork.guiV2?1.f:std::sin(F_PI*u)*std::sin(F_PI*v);
        const F32 du=flow?(motion.du+(motionContext.stationary?motion.dx/F32(box.getWidth()):0.f))*flowWeight:0.f;
        const F32 dv=flow?(motion.dv+(motionContext.stationary?motion.dy/F32(box.getHeight()):0.f))*flowWeight:0.f;
        gGL.texCoord2f(u0+llclamp(u+du,0.f,1.f)*(u1-u0),v0+llclamp(v+dv,0.f,1.f)*(v1-v0));
        artVertex(x,y,&motion);
    };
    for(S32 row=0;row<rows;++row)for(S32 column=0;column<columns;++column)
    {
        const F32 left=F32(column)/F32(columns),right=F32(column+1)/F32(columns);
        const F32 bottom=F32(row)/F32(rows),top=F32(row+1)/F32(rows);
        vertex(left,bottom);vertex(right,bottom);vertex(right,top);
        vertex(left,bottom);vertex(right,top);vertex(left,top);
    }
    gGL.end();
}
inline const Sample& bindCell(S32 index,F32 logicalPixels=0.f)
{
    const auto& tile=artwork.tiles[size_t(index)];
    const Sample* selected=&tile;
    if(index<4&&logicalPixels>0.f)
    {
        const F32 scale=llmax(LLRender::sUIGLScaleFactor.mV[0],LLRender::sUIGLScaleFactor.mV[1]);
        // Reserve the 12% Orbit hover enlargement before choosing a source.
        // Keep the same sharper optical sample throughout the transition.
        const F32 wanted=logicalPixels*llmax(.25f,scale)*1.3f;
        for(const auto& candidate:tile.controls)
        {
            if(!candidate.texture)continue;
            if(F32(candidate.pixels)>=wanted){selected=&candidate;break;}
        }
    }
    gGL.getTexUnit(0)->bind(selected->texture.get());
    setActiveMotion(&tile.motionMap,selected->usedU,selected->usedV);
    return *selected;
}
inline LLRect fittedCell(S32 index,const LLRect& box)
{
    const auto& tile=artwork.tiles[size_t(index)];
    const F32 aspect=tile.aspect*(tile.content[2]-tile.content[0])/(tile.content[3]-tile.content[1]);
    const S32 width=llmin(box.getWidth(),ll_round(F32(box.getHeight())*aspect));
    const S32 height=llmin(box.getHeight(),ll_round(F32(box.getWidth())/aspect));
    return LLRect(box.getCenterX()-width/2,box.getCenterY()+(height+1)/2,
        box.getCenterX()+(width+1)/2,box.getCenterY()-height/2);
}
inline void fitted(S32 index,const LLRect& box,F32 alpha)
{
    const auto& sample=bindCell(index);const auto& c=artwork.tiles[size_t(index)].content;
    quad(fittedCell(index,box),c[0]*sample.usedU,c[1]*sample.usedV,c[2]*sample.usedU,c[3]*sample.usedV,alpha);
}
inline void trim(S32 index,const LLRect& box,F32 alpha)
{
    if(box.isEmpty())return;
    const auto& sample=bindCell(index);const auto& tile=artwork.tiles[size_t(index)];const auto& c=tile.content;
    const F32 aspect=tile.aspect*(c[2]-c[0])/(c[3]-c[1]);
    const S32 natural=llmax(4,ll_round(F32(box.getHeight())*aspect));
    // Repeat the horizontal strip at its original aspect, cropping the final
    // repeat. Never pull a square button bezel across the compass or dock.
    for(S32 left=box.mLeft;left<box.mRight;left+=natural)
    {
        const S32 right=llmin(left+natural,box.mRight);
        const F32 fraction=F32(right-left)/F32(natural);
        quad(LLRect(left,box.mTop,right,box.mBottom),c[0]*sample.usedU,c[1]*sample.usedV,
            (c[0]+(c[2]-c[0])*fraction)*sample.usedU,c[3]*sample.usedV,alpha);
    }
}
struct FrameCaps { S32 x,bottom,top;bool icon; };
inline FrameCaps frameCaps(const LLRect& box,S32 corner)
{
    const S32 shortest=llmin(box.getWidth(),box.getHeight());
    const bool icon=shortest<=96&&box.getWidth()*10<=box.getHeight()*16&&box.getHeight()*10<=box.getWidth()*16;
    return {icon?ll_round(F32(box.getWidth())*.26f):llmin(corner,ll_round(F32(shortest)*.30f)),
        icon?ll_round(F32(box.getHeight())*.28f):llmin(corner,ll_round(F32(shortest)*.30f)),
        icon?ll_round(F32(box.getHeight())*.32f):llmin(corner,ll_round(F32(shortest)*.34f)),icon};
}
// Composite controls must reserve the same sculpted caps as their renderer.
inline LLRect controlContentRect(const LLRect& box)
{
    if(artwork.guiV2)
    {
        const auto c=AeloPremiumLayout::content(box.getWidth(),box.getHeight());
        return LLRect(box.mLeft+c[0],box.mBottom+c[3],box.mLeft+c[2],box.mBottom+c[1]);
    }
    const auto caps=frameCaps(box,llmax(8,ll_round(F32(box.getHeight())*.34f)));
    constexpr S32 guard=4; // Bounded material motion must not touch live content.
    return LLRect(box.mLeft+caps.x+guard,box.mTop-caps.top-guard,
        box.mRight-caps.x-guard,box.mBottom+caps.bottom+guard);
}
inline void picture(const Picture& art,const LLRect& box,F32 alpha)
{
    if(!art.texture||box.isEmpty())return;
    gGL.getTexUnit(0)->bind(art.texture.get());
    setActiveMotion(&art.motionMap,art.usedU,art.usedV);
    quad(box,0.f,0.f,art.usedU,art.usedV,alpha,LLColor4::white,true);
}
inline std::array<F32,4> coverUV(const Picture& art,const LLRect& box)
{
    const F32 aspect=F32(box.getWidth())/F32(llmax(1,box.getHeight()));
    const F32 width=llmin(1.f,aspect/art.aspect),height=llmin(1.f,art.aspect/aspect);
    return {(.5f-width/2.f)*art.usedU,(.5f-height/2.f)*art.usedV,
        (.5f+width/2.f)*art.usedU,(.5f+height/2.f)*art.usedV};
}
inline void widePicture(const Picture& art,const LLRect& box,F32 alpha)
{
    if(!art.texture||box.isEmpty())return;
    gGL.getTexUnit(0)->bind(art.texture.get());
    setActiveMotion(&art.motionMap,art.usedU,art.usedV);
    const F32 natural=F32(box.getHeight())*art.aspect;
    const S32 cap=llmin(box.getWidth()/4,ll_round(natural*.25f));
    const S32 center=llmin(box.getWidth()/4,ll_round(natural*.16f));
    const std::array<S32,6> x{box.mLeft,box.mLeft+cap,box.getCenterX()-center/2,
        box.getCenterX()+(center+1)/2,box.mRight-cap,box.mRight};
    constexpr std::array<F32,6> u{0.f,.25f,.42f,.58f,.75f,1.f};
    for(S32 part=0;part<5;++part)
    {
        if(part==1||part==3)
        {
            const S32 repeat=llmax(2,ll_round(natural*(u[size_t(part+1)]-u[size_t(part)])));
            for(S32 left=x[size_t(part)];left<x[size_t(part+1)];left+=repeat)
            {
                const S32 right=llmin(left+repeat,x[size_t(part+1)]);
                const F32 end=u[size_t(part)]+(u[size_t(part+1)]-u[size_t(part)])*F32(right-left)/F32(repeat);
                quad(LLRect(left,box.mTop,right,box.mBottom),u[size_t(part)]*art.usedU,0.f,end*art.usedU,art.usedV,alpha);
            }
        }
        else quad(LLRect(x[size_t(part)],box.mTop,x[size_t(part+1)],box.mBottom),
            u[size_t(part)]*art.usedU,0.f,u[size_t(part+1)]*art.usedU,art.usedV,alpha);
    }
}
inline void integratedDockPicture(const Picture& art,const LLRect& box,F32 alpha)
{
    if(!art.texture||box.isEmpty())return;
    // One authored object and a continuous UV field: no repeated middle strips,
    // extra rectangular backing, separate end sprites or seams between pieces.
    gGL.getTexUnit(0)->bind(art.texture.get());
    setActiveMotion(&art.motionMap,art.usedU,art.usedV);
    const MotionMapDraw motionMap;
    const F32 width=F32(box.getWidth()),height=F32(box.getHeight());
    const F32 cap=llmin(width/3.f,height*art.aspect*.12f),capFraction=cap/width;
    const S32 columns=llclamp(box.getWidth()/(motionContext.detailed?20:40),6,32);
    const S32 rows=motionContext.detailed?4:2;
    const auto vertex=[&](F32 u,F32 v){
        const F32 x=F32(box.mLeft)+u*width,y=F32(box.mBottom)+v*height;
        const auto motion=motionAt(x,y);
        const F32 sourceU=u<capFraction?u/capFraction*.12f:
            u>1.f-capFraction?1.f-(1.f-u)/capFraction*.12f:
            .12f+(u-capFraction)/(1.f-2.f*capFraction)*.76f;
        const F32 flow=std::sin(F_PI*u)*std::sin(F_PI*v);
        gGL.color4f(alpha*motion.light,alpha*motion.light,alpha*motion.light,alpha);
        gGL.texCoord2f(llclamp(sourceU+motion.du*flow,0.f,1.f)*art.usedU,
            llclamp(v+motion.dv*flow,0.f,1.f)*art.usedV);
        artVertex(x,y,&motion);
    };
    gGL.begin(LLRender::TRIANGLES);
    for(S32 row=0;row<rows;++row)for(S32 column=0;column<columns;++column)
    {
        const F32 left=F32(column)/F32(columns),right=F32(column+1)/F32(columns);
        const F32 bottom=F32(row)/F32(rows),top=F32(row+1)/F32(rows);
        vertex(left,bottom);vertex(right,bottom);vertex(right,top);
        vertex(left,bottom);vertex(right,top);vertex(left,top);
    }
    gGL.end();
}
inline void koiBackdrop(const LLRect& box,const LLRectf& clip,F32 alpha)
{
    // Use the static cover projection outside the painted pond. Inside it,
    // sample the four fish individually, leaving the surrounding scene fixed.
    const AeloKoiGarden::Pond view(F32(box.getWidth()),F32(box.getHeight()));
    const F32 phase=AeloKoiGarden::phase(LLFrameTimer::getElapsedSeconds());
    constexpr std::array<F32,22> rows{0,380,388,394,398,402,408,424,436,442,448,454,460,466,472,478,484,490,496,504,512,648};
    gGL.color4f(alpha,alpha,alpha,alpha);
    const auto vertex=[&](F32 x,F32 y) {
        const auto p=view.screen(x,y);
        const auto uv=AeloKoiGarden::samplePond(x,y,phase);
        gGL.texCoord2f(clip.mLeft+clip.getWidth()*uv.x/1152.f,clip.mTop-clip.getHeight()*uv.y/648.f);
        gGL.vertex2f(F32(box.mLeft)+p.x,F32(box.mTop)-p.y);
    };
    for(std::size_t i=1;i<rows.size();++i)
    {
        const F32 y0=llmax(rows[i-1],view.top),y1=llmin(rows[i],648.f-view.top);
        if(y1<=y0)continue;
        gGL.begin(LLRender::TRIANGLE_STRIP);
        vertex(view.left,y0);vertex(view.left,y1);
        if(y0<512.f && y1>380.f)
        {
            for(F32 x=624.f;x<1152.f-view.left;x+=12.f)
            {
                if(x>888.f && x<996.f)continue;
                vertex(x,y0);vertex(x,y1);
            }
        }
        vertex(1152.f-view.left,y0);vertex(1152.f-view.left,y1);
        gGL.end();
    }
}
inline bool backdrop(std::string_view id,LLTexture* texture,const LLRectf& clip,F32 sourceAspect,
                     const LLRect& box,F32 alpha,bool animate)
{
    if(!find(id)||!texture||box.isEmpty())return false;
    animate=animate&&gFocusMgr.getAppHasFocus()&&AeloAppearance::tokens.premiumMotion&&!AeloAppearance::tokens.reduceMotion;
    const bool paintedPond=id=="koi_garden";
    if(paintedPond)sourceAspect=1152.f/648.f;
    if(isSignature(id))sourceAspect=1600.f/900.f;
    // Keep the paper and garden paintings registered to their moving subjects.
    const bool flow=animate&&!paintedPond&&id!="ink_mischief"&&!isSignature(id);
    const F32 targetAspect=F32(box.getWidth())/F32(box.getHeight());
    const F32 spanX=llmin(1.f,targetAspect/sourceAspect)*(flow?.98f:1.f);
    const F32 spanY=llmin(1.f,sourceAspect/targetAspect)*(flow?.98f:1.f);
    const F32 u0=clip.mLeft+(.5f-spanX/2.f)*clip.getWidth(),u1=clip.mLeft+(.5f+spanX/2.f)*clip.getWidth();
    const F32 v0=clip.mBottom+(.5f-spanY/2.f)*clip.getHeight(),v1=clip.mBottom+(.5f+spanY/2.f)*clip.getHeight();
    MotionScope motion(id,box,LLFrameTimer::getElapsedSeconds(),flow,true,2.f);
    motionContext.stationary=true; // Material flows inside a fixed wallpaper viewport.
    gGL.getTexUnit(0)->bind(texture);
    setActiveMotion(nullptr,1.f,1.f);
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    if(paintedPond&&animate)koiBackdrop(box,clip,alpha);
    else quad(box,u0,v0,u1,v1,alpha,LLColor4::white,true);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);return true;
}
inline void controlBacking(S32 index,const LLRect& box,const LLColor4& color,F32 /*time*/=0.f)
{
    const auto& points=artwork.tiles[size_t(index)].outline;
    if(points.size()<3)return;
    const auto caps=frameCaps(box,llmax(8,ll_round(F32(box.getHeight())*(compassWarp ? .30f : .34f))));
    const auto map=[](F32 value,F32 length,F32 lo,F32 hi,F32 first,F32 last){
        if(value<lo)return value/lo*first;
        if(value>hi)return length-(1.f-value)/(1.f-hi)*last;
        return first+(value-lo)/(hi-lo)*(length-first-last);};
    const auto& material=artwork.originals[1];
    const auto uv=coverUV(material,box);
    const std::array<F32,2> center{.5f,.5f};
    const auto vertex=[&](const std::array<F32,2>& point,bool textured=false){
        const F32 x=map(point[0],F32(box.getWidth()),.26f,.74f,F32(caps.x),F32(caps.x));
        const F32 y=map(point[1],F32(box.getHeight()),.28f,.68f,F32(caps.bottom),F32(caps.top));
        const auto motion=motionAt(F32(box.mLeft)+x,F32(box.mBottom)+y);
        if(textured)
        {
            const F32 flow=std::sin(F_PI*point[0])*std::sin(F_PI*point[1]);
            const F32 alpha=color.mV[3];
            gGL.color4f(alpha*motion.light,alpha*motion.light,alpha*motion.light,alpha);
            gGL.texCoord2f(uv[0]+llclamp(x/F32(box.getWidth())+motion.du*flow,0.f,1.f)*(uv[2]-uv[0]),
                uv[1]+llclamp(y/F32(box.getHeight())+motion.dv*flow,0.f,1.f)*(uv[3]-uv[1]));
        }
        artVertex(F32(box.mLeft)+x,F32(box.mBottom)+y,&motion);};
    const auto fan=[&](bool textured=false){
        for(size_t i=0;i<points.size();++i){vertex(center,textured);vertex(points[i],textured);vertex(points[(i+1)%points.size()],textured);}
    };
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLES);
    fan();
    gGL.end();
    if(material.texture)
    {
        gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
        gGL.getTexUnit(0)->bind(material.texture.get());
        const F32 alpha=color.mV[3];gGL.color4f(alpha,alpha,alpha,alpha);
        gGL.begin(LLRender::TRIANGLES);
        fan(true);
        gGL.end();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        // A small theme-token veil keeps live glyphs readable while retaining
        // the original glass, fabric, water or paper artwork beneath them.
        static LLColor4 lastAverage,lastDark,lastLight,lastFace,lastInk;
        static F32 veil=.18f;
        const auto& ink=AeloAppearance::tokens.ink;
        const LLColor4 face(color.mV[0],color.mV[1],color.mV[2],1.f);
        if(lastAverage!=material.average||lastDark!=material.darkPatch||lastLight!=material.lightPatch||lastFace!=face||lastInk!=ink)
        {
            lastAverage=material.average;lastDark=material.darkPatch;lastLight=material.lightPatch;lastFace=face;lastInk=ink;veil=.18f;
            while(veil<1.f&&llmin(AeloAppearance::contrast(ink,AurexaProfileDraw::mix(material.darkPatch,face,veil)),
                AeloAppearance::contrast(ink,AurexaProfileDraw::mix(material.lightPatch,face,veil)))<4.5f)veil=llmin(1.f,veil+.10f);
        }
        gGL.color4f(color.mV[0],color.mV[1],color.mV[2],color.mV[3]*veil);
        gGL.begin(LLRender::TRIANGLES);
        fan();
        gGL.end();
    }
}
inline void cell(S32 index,const LLRect& box,F32 alpha)
{
    const auto& tile=bindCell(index);
    constexpr F32 gutter=.006f;
    quad(box,gutter*tile.usedU,gutter*tile.usedV,(1.f-gutter)*tile.usedU,(1.f-gutter)*tile.usedV,alpha);
}

inline void rail(const Sample& tile,S32 left,S32 right,S32 center,S32 thickness,F32 alpha,const LLColor4& tint)
{
    if(right<=left)return;
    // Turn the bezel's straight side into a connecting rail. Repeat short
    // sections so neither carved grain nor metal highlights are pulled across
    // a long text button. The crown is drawn separately over the join.
    const S32 natural=llmax(4,ll_round(F32(thickness)*.40f/.17f));
    const S32 count=llclamp((right-left+natural-1)/natural,1,24);
    gGL.color4f(tint.mV[0]*alpha,tint.mV[1]*alpha,tint.mV[2]*alpha,tint.mV[3]*alpha);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 part=0;part<count;++part)
    {
        const S32 x0=left+(right-left)*part/count,x1=left+(right-left)*(part+1)/count;
        const S32 y0=center-thickness/2,y1=y0+thickness;
        const std::array<S32,4> x{x0,x1,x1,x0},y{y0,y0,y1,y1};
        const std::array<F32,4> u{.04f*tile.usedU,.04f*tile.usedU,.21f*tile.usedU,.21f*tile.usedU};
        const std::array<F32,4> v{.68f*tile.usedV,.28f*tile.usedV,.28f*tile.usedV,.68f*tile.usedV};
        for(const S32 vertex:{0,1,2,0,2,3}){
            const auto motion=motionAt(F32(x[vertex]),F32(y[vertex]));
            gGL.color4f(tint.mV[0]*alpha*motion.light,tint.mV[1]*alpha*motion.light,
                tint.mV[2]*alpha*motion.light,tint.mV[3]*alpha);
            gGL.texCoord2f(u[vertex],v[vertex]);artVertex(F32(x[vertex]),F32(y[vertex]),&motion);
        }
    }
    gGL.end();
}

// Border-only nine-slice: generated centers never cover live text or controls.
// Corners keep device-independent proportions instead of stretching a bitmap.
inline void border(S32 index,const LLRect& box,S32 corner,F32 alpha,const LLColor4& tint=LLColor4::white,bool quiet=false,
                   bool toEdge=false)
{
    if(box.getWidth()<8||box.getHeight()<8)return;
    constexpr F32 inset=.006f;
    const auto caps=quiet?FrameCaps{corner,corner,corner,false}:frameCaps(box,corner);
    const bool icon=caps.icon;
    // Large square bezels retain their full sculpted proportions. Wide labels
    // use normal-sized end caps and an unstretched central crown/jewel.
    const S32 capX=caps.x,capTop=caps.top,capBottom=caps.bottom;
    const F32 sourcePixels=llmax(F32(capX)/.26f,llmax(F32(capTop)/.32f,F32(capBottom)/.28f));
    const auto& tile=bindCell(index,sourcePixels);
    // Window rims sit on the window's outer edge. Generated bezels carry a
    // transparent margin; slicing the full canvas drew the painted rim several
    // pixels inside the window, over its own surface. Slice the measured opaque
    // art instead, keeping the authored cap proportions within that region.
    std::array<F32,4> c{inset,inset,1.f-inset,1.f-inset};
    bool remap=false;
    if(toEdge)
    {
        const auto& content=artwork.tiles[size_t(index)].content;
        remap=content[2]-content[0]>.2f&&content[3]-content[1]>.2f;
        if(remap)c=content;
    }
    // Buttons and docks keep their existing fixed slice fractions exactly.
    const auto spanU=[&](F32 f){return (remap?c[0]+(c[2]-c[0])*f:f)*tile.usedU;};
    const auto spanV=[&](F32 f){return (remap?c[1]+(c[3]-c[1])*f:f)*tile.usedV;};
    const std::array<F32,4> u{c[0]*tile.usedU,spanU(.26f),spanU(.74f),c[2]*tile.usedU};
    const std::array<F32,4> v{c[1]*tile.usedV,spanV(.28f),spanV(.68f),c[3]*tile.usedV};
    const std::array<S32,4> x{box.mLeft,box.mLeft+capX,box.mRight-capX,box.mRight};
    const std::array<S32,4> y{box.mBottom,box.mBottom+capBottom,box.mTop-capTop,box.mTop};
    if(!icon)
    {
        rail(tile,x[1],x[2],box.mTop-capTop/2,quiet?1:llclamp(capTop/2,2,6),alpha,tint);
        rail(tile,x[1],x[2],box.mBottom+capBottom/2,quiet?1:llclamp(capBottom/2,2,6),alpha,tint);
    }
    for(S32 row=0;row<3;++row)for(S32 column=0;column<3;++column)
    {
        if(row==1&&column==1)continue;
        if(quiet&&column==1)continue; // Utility labels have no crown crossing their text well.
        if(compassWarp&&row==2&&column==1)continue; // Live bearing labels own this gap; the crest has its own slot.
        LLRect target(x[column],y[row+1],x[column+1],y[row]);
        if(!icon&&column==1)
        {
            // Fill the join with a quiet edge; fit the illustrated centerpiece
            // to its source aspect rather than stretching it across the label.
            const S32 width=llmin(target.getWidth(),ll_round(F32(target.getHeight())*.48f/(row==0?.28f:.32f)));
            target.mLeft=box.getCenterX()-width/2;target.mRight=target.mLeft+width;
        }
        quad(target,u[column],v[row],u[column+1],v[row+1],alpha,tint);
    }
}

struct ControlFinish { LLColor4 face,edge,top;F32 trim;S32 inset; };
inline ControlFinish controlFinish(Surface role,const LLColor4& surface,const LLColor4& ink,
                                  const LLColor4& accent,F32 hover)
{
    const bool field=role==Surface::Field||role==Surface::FieldFocused;
    const bool focused=role==Surface::FieldFocused||role==Surface::UtilitySelected;
    const bool pressed=role==Surface::UtilityPressed;
    const F32 emphasis=llclamp(hover,0.f,1.f);
    LLColor4 face=AurexaProfileDraw::mix(surface,field?ink:accent,
        field?.018f:focused?.16f:pressed?.11f:.025f+.055f*emphasis);
    // The same ink is used for utility labels in every state. Limit the tint
    // against that ink, rather than letting an accent turn a light field dark.
    for(S32 i=0;i<12&&AeloAppearance::contrast(ink,face)<4.5f;++i)
        face=AurexaProfileDraw::mix(face,surface,.35f);
    face.mV[3]=1.f;
    auto edge=focused?AeloAppearance::readable(accent,face,3.f):
        AurexaProfileDraw::mix(face,ink,pressed?.34f:.22f+.12f*emphasis);
    edge.mV[3]=1.f;
    auto top=AurexaProfileDraw::mix(face,ink,pressed?0.f:.018f+.012f*emphasis);
    if(AeloAppearance::contrast(ink,top)<4.5f)top=face;
    return {face,edge,top,field?0.f:.30f+.20f*emphasis,focused?2:1};
}

inline void quietControl(Surface role,const LLRect& box,F32 alpha,const LLColor4& surface,
                         const LLColor4& accent,F32 hover,F32 radius,bool ready)
{
    const auto finish=controlFinish(role,surface,AeloAppearance::tokens.ink,accent,hover);
    AurexaProfileDraw::rounded(box,radius,finish.edge%alpha,finish.edge%alpha);
    LLRect inner(box);inner.stretch(-finish.inset);
    if(!inner.isEmpty())AurexaProfileDraw::rounded(inner,llmax(0.f,radius-F32(finish.inset)),
        finish.top%alpha,finish.face%alpha);
    if(ready&&finish.trim>0.f&&box.getWidth()>=64&&box.getHeight()>=22)
    {
        // A fine slice of this theme's actual illustrated trim, with all live
        // text in a quiet opaque well. Full sculpted keys remain on the HUD.
        const S32 cap=llclamp(ll_round(F32(box.getHeight())*.14f),3,5);
        gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
        border(0,box,cap,alpha*finish.trim,LLColor4::white,true);
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
}

enum class Motion { Flap, Ripple, Rotate, Float, Steam, Pulse, Train, Paper, Cloth };
inline Motion motionFor(std::string_view id)
{
    if(id=="glasshouse"||id=="gothic_eclipse"||id=="moonveil"||id=="sakura_daydream"||id=="cozy_breeze")return Motion::Flap;
    if(id=="deep_current"||id=="seaside_reverie"||id=="chromaforge"||id=="velvet_hour"||id=="velvet_senpai")return Motion::Ripple;
    if(id=="contact_sheet"||id=="paper_district")return Motion::Paper;
    if(id=="sample_room")return Motion::Cloth;
    if(id=="mecha_pulse"||id=="arcade_cabinet"||id=="sunstone_relay")return Motion::Rotate;
    if(id=="lofi_afterhours")return Motion::Steam;
    if(id=="night_service")return Motion::Train;
    if(id=="kitty_hotline"||id=="static_hearts"||id=="crimson_court"||id=="lumen_grove")return Motion::Pulse;
    return Motion::Float;
}

// Animate only the original motif's vertices. Frame corners and live text never
// shift. A fixed mesh needs no allocations, render targets or network requests.
inline void motif(S32 index,const LLRect& available,F32 alpha,F32 time,std::string_view id)
{
    if(time<=0.f){fitted(index,available,alpha);return;}
    const LLRect box=fittedCell(index,available);
    const auto motion=motionFor(id);
    const F32 phase=time*F_TWO_PI/(motion==Motion::Flap?4.f:motion==Motion::Rotate?12.f:6.f)+F32(index)*.8f;
    const auto& tile=bindCell(index);
    const auto& content=artwork.tiles[size_t(index)].content;
    const auto vertex=[&](F32 x,F32 y){
        F32 px=(x-.5f)*F32(box.getWidth()),py=(y-.5f)*F32(box.getHeight());
        if(motion==Motion::Flap)px*=.76f+.24f*std::cos(phase);
        else if(motion==Motion::Ripple)px+=std::sin(phase+y*5.f)*y*F32(box.getWidth())*.025f;
        else if(motion==Motion::Steam){px+=std::sin(phase+y*7.f)*y*y*F32(box.getWidth())*.035f;py+=y*y*2.f*std::sin(phase*.5f);}
        else if(motion==Motion::Paper){py+=3.f*std::sin(phase+x*F_TWO_PI)*x*x;px+=.8f*std::sin(phase-y*F_TWO_PI)*y*y;}
        else if(motion==Motion::Cloth){py+=2.f*std::sin(phase+x*F_TWO_PI)*y*y;px+=.6f*std::sin(phase-y*F_TWO_PI);}
        else if(motion==Motion::Rotate){const F32 angle=.065f*std::sin(phase);const F32 xx=px;px=xx*std::cos(angle)-py*std::sin(angle);py=xx*std::sin(angle)+py*std::cos(angle);}
        else if(motion==Motion::Train)px+=F32(box.getWidth())*.025f*std::sin(phase*.5f);
        else if(motion==Motion::Float)py+=2.f*std::sin(phase*.5f);
        else {const F32 pulse=1.f+.025f*std::sin(phase);px*=pulse;py*=pulse;}
        gGL.texCoord2f((content[0]+x*(content[2]-content[0]))*tile.usedU,
            (content[1]+y*(content[3]-content[1]))*tile.usedV);
        gGL.vertex2f(F32(box.getCenterX())+px,F32(box.getCenterY())+py);
    };
    gGL.color4f(alpha,alpha,alpha,alpha);
    gGL.begin(LLRender::TRIANGLES);
    constexpr S32 mesh=6;
    for(S32 y=0;y<mesh;++y)for(S32 x=0;x<mesh;++x){
        const F32 u=F32(x)/mesh,v=F32(y)/mesh,uu=F32(x+1)/mesh,vv=F32(y+1)/mesh;
        vertex(u,v);vertex(uu,v);vertex(uu,vv);vertex(u,v);vertex(uu,vv);vertex(u,vv);
    }
    gGL.end();
}
inline void dockEnds(std::string_view id,const LLRect& box,F32 alpha,F32 time,bool vertical)
{
    const auto* original=AeloNativeOriginals::find(id);
    if(!original||!original->nativeDockEnds)return;
    const S32 end=dockEndGutter(vertical?box.getWidth():box.getHeight(),id);
    // Original sculpted end assets, rather than empty legacy tray outlines.
    // Vertical rails keep lamps, fabric and paper ornaments upright.
    if(vertical)
    {
        motif(4,LLRect(box.mLeft+2,box.mTop-2,box.mRight-2,box.mTop-end),alpha,time,id);
        motif(5,LLRect(box.mLeft+2,box.mBottom+end,box.mRight-2,box.mBottom+2),alpha,time,id);
    }
    else
    {
        motif(4,LLRect(box.mLeft+2,box.mTop-2,box.mLeft+end,box.mBottom+2),alpha,time,id);
        motif(5,LLRect(box.mRight-end,box.mTop-2,box.mRight-2,box.mBottom+2),alpha,time,id);
    }
}

// Fresh GUI atlas: measured rounded frames, connected dock pieces and a
// dedicated top-bar strip. Live widgets own the same rectangles as free themes.
inline void guiEmblem(S32 index,const LLRect& box,F32 alpha,const LLColor4& tint=LLColor4::white)
{
    if(box.isEmpty())return;
    const auto& art=artwork.tiles[size_t(index)];const auto& c=art.content;const auto& sample=bindCell(index);
    const F32 aspect=art.aspect*(c[2]-c[0])/llmax(.001f,c[3]-c[1]);
    const S32 width=llmin(box.getWidth(),llmax(1,ll_round(F32(box.getHeight())*aspect)));
    const S32 height=llmin(box.getHeight(),llmax(1,ll_round(F32(width)/aspect)));
    const S32 left=box.getCenterX()-width/2,bottom=box.getCenterY()-height/2;
    quad(LLRect(left,bottom+height,left+width,bottom),c[0]*sample.usedU,c[1]*sample.usedV,
         c[2]*sample.usedU,c[3]*sample.usedV,alpha,tint,true);
}
inline void guiFrame(S32 index,const LLRect& box,F32 alpha,const LLColor4& tint=LLColor4::white)
{
    if(box.getWidth()<4||box.getHeight()<4)return;
    if(index>=1&&index<=3&&AeloPremiumLayout::icon(box.getWidth(),box.getHeight()))index=15;
    const auto& art=artwork.tiles[size_t(index)];
    if(index>=11)
    {
        // An icon/close bezel is a complete small object. Fit it uniformly;
        // slicing its crown would leave cut ears and isolated ornament chips.
        guiEmblem(index,box,alpha,tint);
        return;
    }
    const auto layout=AeloPremiumLayout::frame(box.getWidth(),box.getHeight(),art.content,art.aspect,index==0);
    const F32 sourceCap=llmax(.001f,layout.v[1]-layout.v[0]);
    const auto& sample=bindCell(index,layout.y[1]/sourceCap);
    for(S32 row=0;row<3;++row)for(S32 column=0;column<3;++column)
    {
        if(row==1&&column==1)continue;
        const LLRect part(box.mLeft+ll_round(layout.x[size_t(column)]),box.mBottom+ll_round(layout.y[size_t(row+1)]),
            box.mLeft+ll_round(layout.x[size_t(column+1)]),box.mBottom+ll_round(layout.y[size_t(row)]));
        const F32 u0=layout.u[size_t(column)],u1=layout.u[size_t(column+1)];
        const F32 v0=layout.v[size_t(row)],v1=layout.v[size_t(row+1)];
        if(column==1)
        {
            // The crown/bow/reactor stays at its natural aspect in the middle.
            // Repeat a quiet connecting section beside it instead of pulling
            // a recognizable ornament across a 1000px window or long button.
            const F32 span=u1-u0,mid=(u0+u1)*.5f;
            const F32 crestU=index==0?0.f:span*.55f;
            const S32 crestW=index==0?0:llmin(part.getWidth(),llmax(1,ll_round(F32(part.getHeight())*art.aspect*crestU/llmax(.001f,v1-v0))));
            const S32 cl=part.getCenterX()-crestW/2,cr=cl+crestW;
            const F32 ru0=mid-span*.08f,ru1=mid+span*.08f;
            // The lower rail is the quiet connector for sculpted window/icon
            // crowns. Never repeat a fragment of an ear, bow or side crest.
            const bool lowerRail=index==0;
            const F32 rv0=lowerRail?layout.v[0]:v0,rv1=lowerRail?layout.v[1]:v1;
            const S32 natural=llmax(1,ll_round(F32(part.getHeight())*art.aspect*(ru1-ru0)/llmax(.001f,v1-v0)));
            for(const auto& range:std::array<std::array<S32,2>,2>{{{part.mLeft,cl},{cr,part.mRight}}})
            {
                const S32 count=llclamp((range[1]-range[0]+natural-1)/natural,1,24);
                for(S32 n=0;n<count;++n)
                    quad(LLRect(range[0]+(range[1]-range[0])*n/count,part.mTop,range[0]+(range[1]-range[0])*(n+1)/count,part.mBottom),
                        ru0*sample.usedU,(lowerRail&&row==2?rv1:rv0)*sample.usedV,
                        ru1*sample.usedU,(lowerRail&&row==2?rv0:rv1)*sample.usedV,alpha,tint,true);
            }
            if(crestU>0.f)quad(LLRect(cl,part.mTop,cr,part.mBottom),(mid-crestU*.5f)*sample.usedU,v0*sample.usedV,
                (mid+crestU*.5f)*sample.usedU,v1*sample.usedV,alpha,tint,true);
        }
        else if(row==1)
        {
            const F32 middle=(v0+v1)*.5f,quiet0=middle-(v1-v0)*.175f,quiet1=middle+(v1-v0)*.175f;
            const S32 natural=llmax(1,ll_round(F32(part.getWidth())*(quiet1-quiet0)/llmax(.001f,art.aspect*(u1-u0))));
            const S32 count=llclamp((part.getHeight()+natural-1)/natural,1,24);
            for(S32 n=0;n<count;++n)
                quad(LLRect(part.mLeft,part.mBottom+part.getHeight()*(n+1)/count,part.mRight,part.mBottom+part.getHeight()*n/count),
                    u0*sample.usedU,quiet0*sample.usedV,u1*sample.usedU,quiet1*sample.usedV,alpha,tint,true);
        }
        else if(index==0&&row==2)
            quad(part,u0*sample.usedU,layout.v[1]*sample.usedV,u1*sample.usedU,layout.v[0]*sample.usedV,alpha,tint,true);
        else quad(part,u0*sample.usedU,v0*sample.usedV,u1*sample.usedU,v1*sample.usedV,alpha,tint,true);
    }
    if(index==0)
    {
        const auto& crest=artwork.tiles[10];const auto& c=crest.content;const auto& crestSample=bindCell(10);
        const F32 aspect=crest.aspect*(c[2]-c[0])/llmax(.001f,c[3]-c[1]);
        const S32 width=llmin(36,llmax(1,ll_round(22.f*aspect))),height=llmax(1,ll_round(F32(width)/aspect));
        const S32 left=box.getCenterX()-width/2;
        quad(LLRect(left,box.mTop+3,left+width,box.mTop+3-height),c[0]*crestSample.usedU,c[1]*crestSample.usedV,
             c[2]*crestSample.usedU,c[3]*crestSample.usedV,alpha,tint,true);
    }
}
inline void guiStrip(S32 index,const LLRect& box,F32 alpha)
{
    if(box.isEmpty())return;
    const auto& art=artwork.tiles[size_t(index)];
    const auto c=AeloPremiumLayout::topBarSpec(artwork.id).source;
    const F32 aspect=art.aspect*(c[2]-c[0])/llmax(.001f,c[3]-c[1]);
    const auto plan=AeloPremiumLayout::strip(box.getWidth(),box.getHeight(),aspect);
    const S32 cap=ll_round(plan.cap);const auto& sample=bindCell(index);
    const F32 u0=c[0]*sample.usedU,u1=(c[0]+(c[2]-c[0])*plan.sourceCap)*sample.usedU;
    const F32 u2=(c[2]-(c[2]-c[0])*plan.sourceCap)*sample.usedU,u3=c[2]*sample.usedU;
    const F32 v0=c[1]*sample.usedV,v1=c[3]*sample.usedV;
    quad(LLRect(box.mLeft,box.mTop,box.mLeft+cap,box.mBottom),u0,v0,u1,v1,alpha,LLColor4::white,true);
    quad(LLRect(box.mRight-cap,box.mTop,box.mRight,box.mBottom),u2,v0,u3,v1,alpha,LLColor4::white,true);
    const S32 step=llmax(1,ll_round(plan.repeat));
    for(S32 x=box.mLeft+cap;x<box.mRight-cap;x+=step)
    {
        const S32 right=llmin(x+step,box.mRight-cap);
        const F32 end=u1+(u2-u1)*F32(right-x)/F32(step);
        quad(LLRect(x,box.mTop,right,box.mBottom),u1,v0,end,v1,alpha,LLColor4::white,true);
    }
}
inline void guiDock(const LLRect& box,F32 alpha)
{
    const auto& left=artwork.tiles[4];const auto& right=artwork.tiles[5];const auto& body=artwork.tiles[6];
    // Use one scale for the three authored pieces. Only the plain connecting
    // body repeats; shells, bows, lamps and fabric caps keep their proportions.
    const auto extent=[](const Tile& tile){return 2.f*llmax(.5f-tile.content[1],tile.content[3]-.5f);};
    const F32 unit=F32(box.getHeight())/llmax(.1f,llmax(extent(left),extent(right)));
    const S32 lw=llmin(box.getWidth()/3,ll_round(unit*(left.content[2]-left.content[0])*left.aspect));
    const S32 rw=llmin(box.getWidth()/3,ll_round(unit*(right.content[2]-right.content[0])*right.aspect));
    const auto part=[&](S32 index,S32 x,S32 width){
        const auto& art=artwork.tiles[size_t(index)];const auto& c=art.content;const auto& sample=bindCell(index);
        const S32 bottom=box.getCenterY()+ll_round((c[1]-.5f)*unit),top=box.getCenterY()+ll_round((c[3]-.5f)*unit);
        quad(LLRect(x,top,x+width,bottom),c[0]*sample.usedU,c[1]*sample.usedV,c[2]*sample.usedU,c[3]*sample.usedV,alpha,LLColor4::white,true);
    };
    const auto join=AeloPremiumLayout::dockJoin(artwork.id);
    const S32 middleTop=box.getCenterY()+ll_round((join[1]-.5f)*unit);
    const S32 middleBottom=box.getCenterY()+ll_round((join[0]-.5f)*unit);
    const S32 step=llmax(1,ll_round(F32(middleTop-middleBottom)*body.aspect*
        (body.content[2]-body.content[0])/llmax(.001f,body.content[3]-body.content[1])));
    const auto& sample=bindCell(6);const auto& c=body.content;
    for(S32 x=box.mLeft+lw;x<box.mRight-rw;x+=step)
    {
        const S32 end=llmin(x+step,box.mRight-rw);
        quad(LLRect(x,middleTop,end,middleBottom),c[0]*sample.usedU,c[1]*sample.usedV,
            (c[0]+(c[2]-c[0])*F32(end-x)/F32(step))*sample.usedU,c[3]*sample.usedV,alpha,LLColor4::white,true);
    }
    part(4,box.mLeft,lw);part(5,box.mRight-rw,rw);
}
inline bool guiSurface(Surface role,const LLRect& box,F32 alpha,const LLColor4& surface,
                       const LLColor4& accent,F32 hover,bool ready)
{
    const bool dock=role==Surface::Dock||role==Surface::VerticalDock;
    const bool window=role==Surface::Window||role==Surface::Chat;
    const bool field=role==Surface::Field||role==Surface::FieldFocused;
    const bool selected=role==Surface::Selected||role==Surface::UtilitySelected||role==Surface::FieldFocused;
    const bool pressed=role==Surface::Pressed||role==Surface::UtilityPressed;
    const F32 radius=window||role==Surface::Panel||role==Surface::TopBar?12.f:AeloPremiumLayout::radius(box.getWidth(),box.getHeight());
    if(!dock&&!(role==Surface::TopBar&&ready))
    {
        const auto quiet=controlFinish(field?role:selected?Surface::UtilitySelected:pressed?Surface::UtilityPressed:Surface::Utility,
                                      surface,AeloAppearance::tokens.ink,accent,hover);
        const LLColor4 face=window||role==Surface::Panel||role==Surface::TopBar?surface:quiet.face;
        AurexaProfileDraw::rounded(box,radius,(window?face:quiet.edge)%alpha,(window?face:quiet.edge)%alpha);
        const S32 inset=window||role==Surface::Panel||role==Surface::TopBar?1:quiet.inset;
        LLRect inner(box);inner.stretch(-inset);
        if(!inner.isEmpty())AurexaProfileDraw::rounded(inner,llmax(0.f,radius-F32(inset)),face%alpha,face%alpha);
    }
    // Toolbar keys and main actions wear the theme's own sculpted bezel around
    // the quiet well drawn above: one bezel per state (sheet pieces 1-3, or the
    // square key bezel for icon keys), never stacked. The well, the label and
    // the hit box are unchanged. Tabs, inputs, utility and window-control keys
    // keep the clean native rounded controls.
    const bool illustrated=role==Surface::Button||role==Surface::Hover||role==Surface::Pressed||role==Surface::Selected;
    if(ready&&illustrated&&box.getWidth()>=16&&box.getHeight()>=16)
    {
        const bool wasStationary=motionContext.stationary;
        motionContext.stationary=true; // material moves inside; the bezel never shifts
        gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
        const S32 piece=role==Surface::Pressed||role==Surface::Selected?3:role==Surface::Hover||hover>.15f?2:1;
        guiFrame(piece,box,alpha);
        motionContext.stationary=wasStationary;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);
    }
    // Premium art belongs to the surrounding chrome. Buttons, tabs, inputs
    // and window-control keys use the same clean native rounded controls.
    if(ready&&(window||dock||role==Surface::TopBar))
    {
        const bool wasStationary=motionContext.stationary;
        // Material/lighting moves inside fixed control geometry. Neighboring
        // labels, border joins and hit targets never bob or shimmer apart.
        motionContext.stationary=!dock;
        gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
        if(role==Surface::TopBar)
        {
            // The illustrated rim surrounds the OUTSIDE of the bar. Its live
            // rectangle stays fully clear; no artwork sits under its controls.
            const auto geometry=AeloPremiumLayout::headerGeometry(artwork.id,box.getHeight());
            const LLRect rim(box.mLeft-6,box.mBottom+geometry.top,box.mRight+6,box.mBottom+geometry.bottom);
            guiStrip(7,rim,alpha);
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);
            const auto face=AeloPremiumLayout::topBarFace(box.getWidth(),box.getHeight(),artwork.id);
            const LLRect well(box.mLeft+face[0],box.mBottom+face[3],box.mLeft+face[2],box.mBottom+face[1]);
            AurexaProfileDraw::rounded(well,7.f,surface%alpha,surface%alpha);
            gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
            guiEmblem(8,LLRect(box.mLeft-4,box.mBottom+9,box.mLeft+38,box.mBottom-15),alpha);
            guiEmblem(9,LLRect(box.mRight-38,box.mBottom+9,box.mRight+4,box.mBottom-15),alpha);
        }
        else if(role==Surface::Dock)guiDock(box,alpha);
        else if(role==Surface::VerticalDock)
        {
            const AurexaProfileDraw::Placed upright(F32(box.getCenterX()),F32(box.getCenterY()),90.f);
            const LLRect horizontal(-box.getHeight()/2,(box.getWidth()+1)/2,(box.getHeight()+1)/2,-box.getWidth()/2);
            MotionScope horizontalMotion(artwork.id,horizontal,LLFrameTimer::getElapsedSeconds(),artwork.motion,motionContext.detailed,1.f);
            guiDock(horizontal,alpha);
        }
        else if(window)
        {
            LLRect rim(box);if(role==Surface::Window)rim.stretch(4);
            guiFrame(0,rim,alpha);
        }
        motionContext.stationary=wasStationary;
    }
    else if(dock)AurexaProfileDraw::rounded(box,radius,surface%alpha,surface%alpha);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);return true;
}

inline void pixelPatch(AeloPixelBlush::Patch p,const LLRect& box,F32 alpha)
{
    if(p.w<=0||p.h<=0)return;
    const auto& image=artwork.pixelChrome[std::size_t(p.asset)];
    if(!image.texture)return;
    const auto crop=AeloPixelBlush::chromeCrops[std::size_t(p.asset)];
    const F32 sw=F32(crop[2]-crop[0]),sh=F32(crop[3]-crop[1]);
    gGL.getTexUnit(0)->bind(image.texture.get());
    gGL.color4f(alpha,alpha,alpha,alpha);gGL.begin(LLRender::TRIANGLES);
    AeloPixelBlush::mesh(p,LLFrameTimer::getElapsedSeconds(),artwork.motion&&
        AeloAppearance::tokens.premiumMotion&&!AeloAppearance::tokens.reduceMotion,
        [&](auto a,auto b,auto c){for(const auto v:{a,b,c}){
            gGL.texCoord2f(v.u/sw*image.usedU,(1.f-v.v/sh)*image.usedV);
            gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);}});
    gGL.end();
}
inline void pixelViewport(const LLRect& box,F32 alpha=1.f)
{
    if(!AeloPixelBlush::active||artwork.id!="pixel_blush"||!artwork.pixelChrome[0].texture)return;
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    AeloPixelBlush::viewport(box.getWidth(),box.getHeight(),[&](auto p){pixelPatch(p,box,alpha);});
    gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void editorialPatch(AeloEditorial::Patch p,const LLRect& box,F32 alpha,bool motion)
{
    if(p.w<=0||p.h<=0)return;
    const auto index=std::size_t(p.asset);const auto& image=artwork.editorial[index];
    if(!image.texture)return;
    const auto crop=AeloEditorial::assets[index].crop;
    const F32 w=F32(crop[2]-crop[0]),h=F32(crop[3]-crop[1]);
    gGL.getTexUnit(0)->bind(image.texture.get());gGL.color4f(alpha,alpha,alpha,alpha);
    gGL.begin(LLRender::TRIANGLES);
    AeloEditorial::mesh(p,LLFrameTimer::getElapsedSeconds(),motion,[&](auto a,auto b,auto c){for(const auto v:{a,b,c}){
        gGL.texCoord2f(v.u/w*image.usedU,(1.f-v.v/h)*image.usedV);
        gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);}});
    gGL.end();
}
inline void legacyScene(std::string_view id,bool window,const LLRect& box,F32 alpha,bool motion)
{
    if(!motion||alpha<=0.f)return;
    AeloAppearance::premiumArtPainted=true;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.begin(LLRender::TRIANGLES);
    const auto emit=[&](auto a,auto b,auto c){for(const auto v:{a,b,c}){
        gGL.color4f(v.color.r,v.color.g,v.color.b,v.color.a*alpha);
        gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);}};
    if(window)AeloLegacyScene::window(id,box.getWidth(),box.getHeight(),now,true,emit);
    else
    {
        const F64 elapsed=now-AeloEditorial::shutterAt,clock=AeloDockMotion::playback(now);
        AeloLegacyScene::dock(id,box.getWidth(),box.getHeight(),clock,true,emit,clock-elapsed,AeloDockMotion::response(now));
    }
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void legacyActionKey(std::string_view id,const LLRect& box,F32 alpha)
{
    if(!artwork.motion||alpha<=0.f)return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.begin(LLRender::TRIANGLES);
    AeloLegacyScene::key(id,box.getWidth(),box.getHeight(),LLFrameTimer::getElapsedSeconds(),true,[&](auto a,auto b,auto c){
        for(const auto v:{a,b,c}){gGL.color4f(v.color.r,v.color.g,v.color.b,v.color.a*alpha);
            gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);}},box.mLeft+box.mBottom);
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
inline bool editorialSurface(AeloEditorial::Part part,const LLRect& box,F32 alpha,bool /*detailed*/=true)
{
    if(artwork.id!="contact_sheet"||!artwork.editorial[0].texture)return false;
    const bool motion=AeloEditorial::animateContent&&artwork.motion;
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    AeloEditorial::chrome(part,box.getWidth(),box.getHeight(),[&](auto p){editorialPatch(p,box,alpha,motion);});
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    if(part==AeloEditorial::Part::Dock||part==AeloEditorial::Part::Window)
        legacyScene("contact_sheet",part==AeloEditorial::Part::Window,box,alpha,motion);
    gGL.color4f(1.f,1.f,1.f,1.f);return true;
}
inline LLColor4 referenceInk(std::uint32_t color,F32 alpha=1.f)
{auto ink=AeloAppearance::rgb(color);ink.mV[3]=alpha;return ink;}
inline LLColor4 referenceKeyInk(F32 alpha=1.f)
{return AeloReference::active?referenceInk(AeloReference::active->keyInk,alpha):AeloAppearance::tokens.ink%alpha;}
inline bool orbitDialArt(const LLRect& box,F32 alpha=1.f)
{
    const auto* theme=AeloReferenceHeader::active;
    if(!theme || box.isEmpty() || artwork.id!=theme->id || !artwork.hasHeaderCards)return false;
    const auto region=AeloReferenceHeader::orbitMotif(theme->id);
    const auto& image=artwork.reference[1];
    if(region.width()<=0 || !image.texture)return false;
    const F32 u=image.usedU/F32(theme->atlasWidth),v=image.usedV/F32(theme->atlasHeight);
    const LLRectf uv(F32(region.left)*u,image.usedV-F32(region.top)*v,
                     F32(region.right)*u,image.usedV-F32(region.bottom)*v);
    const auto tint=LLColor4::white%alpha;
    AurexaProfileDraw::rounded(box,.5f*F32(llmin(box.getWidth(),box.getHeight())),tint,tint,image.texture.get(),uv);
    return true;
}
inline bool hasReferenceKey(AeloIcons::Icon icon)
{
    return AeloReference::active && artwork.id==AeloReference::active->id &&
        artwork.authoredKeys.texture && AeloReference::authoredIndex(icon)>=0;
}
inline bool drawReferenceKey(const LLRect& box,int index,int variant,F32 alpha,F32 materialLight)
{
    const auto* profile=AeloReference::active;
    const auto& picture=artwork.authoredKeys;
    if(!profile || artwork.id!=profile->id || !picture.texture || box.isEmpty())return false;
    const auto crop=AeloReference::authoredCrop(*profile,index,variant);
    const auto face=AeloReference::authoredFit(crop,box.getWidth(),box.getHeight());
    const F32 left=F32(box.mLeft)+face.x,top=F32(box.mTop)-face.y;
    const F32 right=left+face.w,bottom=top-face.h;
    const F32 u0=F32(crop.left)/1024.f*picture.usedU,u1=F32(crop.right)/1024.f*picture.usedU;
    const F32 v0=(1.f-F32(crop.top)/1024.f)*picture.usedV,v1=(1.f-F32(crop.bottom)/1024.f)*picture.usedV;
    gGL.getTexUnit(0)->bind(picture.texture.get());
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    const F32 tint=alpha*std::min(1.f,materialLight);
    gGL.color4f(tint,tint,tint,alpha);
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex=[](F32 x,F32 y,F32 u,F32 v){gGL.texCoord2f(u,v);gGL.vertex2f(x,y);};
    vertex(left,top,u0,v0);vertex(left,bottom,u0,v1);vertex(right,bottom,u1,v1);
    vertex(left,top,u0,v0);vertex(right,bottom,u1,v1);vertex(right,top,u1,v0);
    gGL.end();
    if(artwork.motion && AeloReference::animateContent)
    {
        const F64 now=LLFrameTimer::getElapsedSeconds();
        const auto glint=AeloReference::keyReflection(*profile,index,AeloDockMotion::playback(now));
        const F32 gain=(glint.gain+.13f*AeloDockMotion::response(now))*tint;
        // Sample the original pigments and alpha. A moving light cannot
        // fill the transparent corners of an arch or a round porthole.
        const auto point=[&](F32 u,F32 v){
            vertex(left+u*face.w,top-v*face.h,u0+u*(u1-u0),v0+v*(v1-v0));
        };
        constexpr std::array<std::array<F32,2>,4> rim{{{-1,0},{0,1},{1,0},{0,-1}}};
        gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE);
        gGL.begin(LLRender::TRIANGLES);
        // Vertex colors saturate at white. Put excess light in the existing
        // reflection pass, masked by the same premultiplied painted silhouette.
        if (materialLight>1.f)
        {
            const F32 exposure=(materialLight-1.f)*alpha;
            gGL.color4f(exposure,exposure,exposure,0.f);
            point(0.f,0.f);point(0.f,1.f);point(1.f,1.f);
            point(0.f,0.f);point(1.f,1.f);point(1.f,0.f);
        }
        for(std::size_t i=0;i<rim.size();++i)
        {
            gGL.color4f(gain,gain,gain,0.f);point(glint.u,glint.v);
            gGL.color4f(0.f,0.f,0.f,0.f);
            for(auto j:{i,(i+1)%rim.size()})
                point(glint.u+rim[j][0]*glint.rx,glint.v+rim[j][1]*glint.ry);
        }
        gGL.end();
    }
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);
    return true;
}
inline bool referenceAuthoredKey(const LLRect& box,AeloIcons::Icon icon,F32 alpha,bool caption=true,F32 materialLight=1.f)
{
    const int index=AeloReference::authoredIndex(icon);
    return index>=0 && drawReferenceKey(box,index,caption?0:1,alpha,materialLight);
}
inline bool referenceBlankKey(const LLRect& box,AeloIcons::Icon icon,F32 alpha,F32 materialLight=1.f)
{return drawReferenceKey(box,std::max(0,AeloReference::authoredIndex(icon)),2,alpha,materialLight);}
// Keep the VU faces fixed. Replace just the printed hand with a sample of
// the adjacent dial, then pivot the original ink from its pin. The two hands
// follow the same beat with a slight stereo lag.
template<class Emit>
inline void haloMeterHand(const AeloReferenceHeader::Theme& theme,AeloReferenceHeader::Role role,
                          int width,int height,F64 seconds,Emit emit)
{
    const bool left=role==AeloReferenceHeader::Role::Account;
    const auto& c=AeloReferenceHeader::card(theme,role);
    const auto fit=AeloReferenceHeader::axis(c,width,height);
    const F32 phase=F32(std::fmod(seconds,12.))*.52359878f+(left?0.f:.14f);
    const F32 angle=.29f+.29f*std::sin(phase*13.f)+.13f*std::sin(phase*7.f)+.08f*std::sin(phase*21.f);
    const F32 x=left?439.f:1590.5f,y=left?76.f:69.f;
    const F32 original=left?447.f:1598.5f;
    const auto vertex=[&](F32 px,F32 py,F32 u,F32 v){
        return AeloReferenceHeader::Vertex{fit.position(px-c.atlas.left),(py-c.atlas.top)*F32(height)/c.atlas.height(),u,v,1.f};
    };
    const auto patch=[&](F32 tipX,F32 tipY,F32 offset,F32 half) {
        const auto a=vertex(x-half,y,x+offset-1.8f,y);
        const auto b=vertex(x+half,y,x+offset+1.8f,y);
        const auto d=vertex(tipX-half,tipY,original+offset-1.8f,y-18.f);
        const auto e=vertex(tipX+half,tipY,original+offset+1.8f,y-18.f);
        emit(a,b,e);emit(a,e,d);
    };
    patch(original,y-18.f,4.5f,2.2f);
    patch(x+20.f*std::sin(angle),y-20.f*std::cos(angle),0.f,2.f);
}

// Additional light cues in the fitted Halo painting. Anchors are measured in
// the actual header atlas. Sample the original pigments through the same cap
// mapping as the artwork, keeping its transparent silhouette intact.
template<class Emit>
inline void haloHeaderLights(const AeloReferenceHeader::Theme& theme,AeloReferenceHeader::Role role,
                             int width,int height,F64 seconds,Emit emit)
{
    const auto& c=AeloReferenceHeader::card(theme,role);
    const auto fit=AeloReferenceHeader::axis(c,width,height);
    const auto sample=[&](F32 u,F32 v,F32 amount) {
        u=std::clamp(u,F32(c.atlas.left),F32(c.atlas.right));
        v=std::clamp(v,F32(c.atlas.top),F32(c.atlas.bottom));
        return AeloReferenceHeader::Vertex{fit.position(u-c.atlas.left),(v-c.atlas.top)*F32(height)/c.atlas.height(),u,v,amount};
    };
    const auto glow=[&](F32 u,F32 v,F32 rx,F32 ry,F32 strength) {
        if(strength<.015f)return;
        constexpr F32 d=.70710678f;
        constexpr F32 rim[][2]={{d,d},{0,1},{-d,d},{-1,0},{-d,-d},{0,-1},{d,-d},{1,0}};
        const auto center=sample(u,v,strength);
        auto previous=sample(u+rx,v,0.f);
        for(const auto& pt:rim)
        {
            const auto next=sample(u+pt[0]*rx,v+pt[1]*ry,0.f);
            emit(center,previous,next);previous=next;
        }
    };
    const std::string_view id=theme.id;
    const bool place=role==AeloReferenceHeader::Role::Place, alerts=role==AeloReferenceHeader::Role::Alerts;
    const F32 phase=F32(std::fmod(seconds,12.))*.52359878f;
    const F32 turn=phase*3.f+F32(role)*.87f, sweep=std::sin(turn), lift=std::cos(turn);
    const auto step=[&](int index) {
        const F32 weight=.5f+.5f*std::cos(phase*6.f-F32(index)*1.24f);
        return weight*weight*weight;
    };
    if(id=="mecha_pulse")
    {
        // The cyan and red indicator slashes illuminate in sequence.
        for(int i=0;i<(place?3:4);++i)
            glow((place?1077.f:alerts?1576.f:348.f)+(place?11.f:alerts?10.f:9.f)*F32(i),
                 place?33.f:alerts?92.f:105.f,8.f,9.f,.94f*step(i));
    }
    else if(id=="velvet_hour")
    {
        // Chase the bulbs on the rigid caps and wallet. The middle trim
        // repeats to fit the strip, so never sample a moving bulb from it.
        constexpr F32 banks[][6]={{334,357,378,382,360,336},{649,669,692,1287,1173,1150},
                                   {1450,1472,1496,1637,1618,1600}};
        const auto& bulbs=banks[static_cast<unsigned>(role)];
        for(int i=0;i<3;++i)
        {
            glow(bulbs[i],place?32.f:alerts?19.f:27.f,11.f,10.f,.81f*step(i));
            glow(bulbs[i+3],place?101.f:alerts?92.f:99.f,11.f,10.f,.81f*step(i+2));
        }
    }
    else if(id=="gothic_eclipse" && place)
    {
        // Trace the five painted phases of the moon in the arched canopy.
        for(int i=0;i<5;++i)
            glow(911.f+F32(i-2)*24.f,i==0||i==4?26.f:21.f,14.f,13.f,.69f*step(i));
    }
    else if(id=="crimson_court" && place)
    {
        glow(877.f+27.f*sweep,24.f-6.f*lift,17.f,14.f,.76f);
        glow(573.f,66.f,31.f,28.f,.32f+.28f*lift);
    }
    else if(id=="deep_current")
    {
        // Caustics travel up the coloured shell inlays, clear of the dial.
        glow((place?532.f:alerts?1398.f:438.f)+11.f*sweep,56.f+21.f*lift,15.f,25.f,.76f);
        glow((place?1300.f:alerts?1657.f:29.f)-8.f*sweep,57.f-19.f*lift,17.f,18.f,.49f);
    }
    else if(id=="kitty_hotline")
    {
        if(place)for(int i=0;i<3;++i)glow(898.f+21.f*F32(i),28.f,13.f,12.f,.87f*step(i));
        else if(alerts)
        {
            glow(1614.f,92.f,10.f,10.f,.74f*step(0));glow(1629.f,92.f,10.f,10.f,.74f*step(1));
            glow(1629.f,71.f,10.f,10.f,.74f*step(2));
        }
        else glow(440.f+11.f*sweep,74.f-9.f*sweep,9.f,17.f,.65f);
    }
    else if(id=="moonveil")
    {
        // Moonlight rolls along the lower silver ribbon towards its pearl.
        glow((place?746.f:alerts?1436.f:219.f)+42.f*sweep,98.f+5.f*lift,26.f,12.f,.70f);
    }
    else if(id=="seaside_reverie" && place)
    {
        glow(624.f,45.f,12.f,11.f,.88f*step(0));
        glow(655.f+42.f*sweep,99.f+3.f*lift,26.f,6.f,.32f+.20f*lift);
    }
    else if(id=="lumen_grove")
    {
        glow(place?523.f:alerts?1689.f:420.f,70.f,19.f,25.f,.35f+.27f*lift+.07f*std::sin(7.f*phase));
        if(alerts)glow(1388.f,72.f,20.f,26.f,.35f-.28f*lift);
    }
    else if(id=="arcade_cabinet")
    {
        if(alerts)
        {
            glow(1614.f,71.f,18.f,18.f,.67f*step(0));glow(1647.f,76.f,18.f,18.f,.67f*step(2));
        }
        else glow(place?588.f:434.f,place?59.f:71.f,place?32.f:18.f,20.f,.79f*step(1));
    }
    else if(id=="static_hearts")
    {
        if(place)glow(1158.f+39.f*sweep,29.f,24.f,12.f,.81f);
        else glow(alerts?1745.f:418.f,alerts?53.f:74.f,24.f,26.f,.70f*step(0)+.43f*step(1));
    }
    else if(id=="velvet_senpai" || id=="sakura_daydream")
    {
        const bool rose=id=="velvet_senpai";
        const F32 x=rose?(place?882.f:alerts?1660.f:108.f):(place?561.f:alerts?1687.f:68.f);
        const F32 y=rose?(place?22.f:alerts?62.f:49.f):(place?35.f:alerts?29.f:27.f);
        glow(x+10.f*sweep,y+8.f*lift,12.f,16.f,.52f+.19f*lift);
    }
    else if(id=="pixel_blush")
    {
        if(place)
        {
            glow(658.f,73.f,11.f,11.f,.85f*step(0));glow(981.f,73.f,11.f,11.f,.85f*step(2));
        }
        else glow(alerts?1183.f:312.f,alerts?27.f:74.f,18.f,17.f,.54f*step(1));
    }
    else if(id=="contact_sheet" && place)
    {
        for(int i=0;i<4;++i)glow(485.f+19.f*F32(i),142.f,14.f,8.f,.83f*step(i));
    }
    else if(id=="sample_room")
        glow((place?1136.f:alerts?1480.f:407.f)+7.f*sweep,119.f-10.f*sweep,11.f,16.f,.39f);
    else if(id=="ink_mischief" && place)
    {
        // Reflected flecks on the band of blue water below the sky and keys.
        glow(517.f+52.f*sweep,109.f,34.f,5.f,.38f+.19f*lift);
        glow(810.f-45.f*sweep,106.f,42.f,6.f,.37f-.16f*lift);
    }
}

inline bool referenceHeader(const LLRect& box,AeloReferenceHeader::Role role,F32 alpha=1.f,int landscape=-1,
                            const AeloReferenceHeader::Theme* fit=nullptr)
{
    const auto* theme=fit ? fit : AeloReferenceHeader::active;
    if (box.isEmpty() || !artwork.hasHeaderCards || !theme || artwork.id != theme->id) return false;
    const auto& texture=artwork.reference[1];
    if (!texture.texture) return false;
    gGL.getTexUnit(0)->bind(texture.texture.get());
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    gGL.color4f(alpha,alpha,alpha,alpha);
    gGL.begin(LLRender::TRIANGLES);
    const bool moving=artwork.motion && AeloReferenceHeader::animateContent && alpha>0.f;
    if(moving)AeloAppearance::premiumArtPainted=true;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const F64 seconds=moving?AeloDockMotion::playback(now):now;
    const F32 reflection=alpha*(1.f+.28f*AeloDockMotion::response(now));
    const auto paint=[&](auto a,auto b,auto c){
        for(const auto v:{a,b,c}){
            gGL.texCoord2f(v.u/F32(theme->atlasWidth)*texture.usedU,(1.f-v.v/F32(theme->atlasHeight))*texture.usedV);
            gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);
        }
    };
    AeloReferenceHeader::geometry(*theme,role,box.getWidth(),box.getHeight(),seconds,moving,paint,landscape);
    if(fit && moving && role!=AeloReferenceHeader::Role::Place && std::string_view(theme->id)=="lofi_afterhours")
        haloMeterHand(*theme,role,box.getWidth(),box.getHeight(),seconds,paint);
    gGL.end();
    if(moving){
        gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE);
        gGL.begin(LLRender::TRIANGLES);
        const auto illuminate=[&](auto a,auto b,auto c){
            for(const auto& v:{a,b,c}){
                const F32 gain=v.opacity*reflection;
                gGL.color4f(gain,gain,gain,0.f);
                gGL.texCoord2f(v.u/F32(theme->atlasWidth)*texture.usedU,(1.f-v.v/F32(theme->atlasHeight))*texture.usedV);
                gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);
            }
        };
        AeloReferenceHeader::light(*theme,role,box.getWidth(),box.getHeight(),seconds,illuminate);
        if(fit)haloHeaderLights(*theme,role,box.getWidth(),box.getHeight(),seconds,illuminate);
        gGL.end();
    }
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);
    return true;
}
inline bool referenceSurface(const AeloReference::Profile& p,AeloReference::Part part,const LLRect& box,F32 alpha,bool detailed=true,F32 materialLight=1.f)
{
    if(artwork.id!=p.id||!artwork.reference[0].texture)return false;
    const bool motion=AeloReference::animateContent&&artwork.motion;
    if(motion && alpha>0.f)AeloAppearance::premiumArtPainted=true;
    using ReferencePart=AeloReference::Part;
    if(part==ReferencePart::Header && referenceHeader(box,AeloReferenceHeader::Role::Place,alpha))return true;
    if(part==ReferencePart::Header && !artwork.reference[1].texture)return false;
    if(part==ReferencePart::Window && !artwork.reference[2].texture)return false;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const bool movingDock=motion && part==ReferencePart::Dock;
    const F64 seconds=movingDock?AeloDockMotion::playback(now):now;
    const F32 impulse=movingDock?AeloDockMotion::response(now):0.f;
    const F32 strike=movingDock?AeloDockMotion::strikePhase(now):1.f;
    if(part==ReferencePart::Key && box.getWidth()<=2*box.getHeight() &&
        drawReferenceKey(box,AeloReference::currentKey,2,alpha,materialLight))return true;
    if(part==ReferencePart::Window||part==ReferencePart::Message||part==ReferencePart::Panel||part==ReferencePart::Field||part==ReferencePart::Header)
    {
        LLRect well(box);
        if(part==ReferencePart::Window){well.stretch(-24);well.mTop=box.mTop-AeloReference::windowHeader;}
        if(part==ReferencePart::Header){well.mLeft+=AeloReference::headerCap;well.mRight-=AeloReference::headerCap;}
        if(!well.isEmpty())gl_rect_2d(well,referenceInk(part==ReferencePart::Header?p.header:p.body,alpha));
    }
    const bool windowFrame=part==ReferencePart::Window;
    const F32 color=alpha*materialLight;
    const auto vertex=[&](const auto& v,int asset){
        const auto& picture=artwork.reference[std::size_t(asset)];
        const auto& crop=p.art[std::size_t(asset)];
        gGL.texCoord2f(v.u/F32(crop.width())*picture.usedU,(1.f-v.v/F32(crop.height()))*picture.usedV);
        gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);
    };
    const auto paintLight=[&](const auto& patch,bool& lit){
        AeloReference::trimLight(p,part,patch,seconds,[&](auto a,auto b,auto d){
            if(!lit){lit=true;gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE);gGL.begin(LLRender::TRIANGLES);}
            for(const auto& v:{a,b,d}){
                const F32 gain=v.opacity*color;
                gGL.color4f(gain,gain,gain,0.f);vertex(v,patch.asset);
            }
        });
    };
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    if(windowFrame)
    {
        // All frame pieces are on one texture, including repeated pieces of trim.
        // Submit the complete frame in one batch, followed by its local highlights.
        gGL.getTexUnit(0)->bind(artwork.reference[2].texture.get());
        gGL.color4f(color,color,color,alpha);gGL.begin(LLRender::TRIANGLES);
    }
    AeloReference::chrome(p,part,box.getWidth(),box.getHeight(),[&](auto patch){
        if(!windowFrame)
        {
            gGL.getTexUnit(0)->bind(artwork.reference[std::size_t(patch.asset)].texture.get());
            gGL.color4f(color,color,color,alpha);gGL.begin(LLRender::TRIANGLES);
        }
        AeloReference::mesh(p,patch,seconds,motion,[&](auto a,auto b,auto d){
            vertex(a,patch.asset);vertex(b,patch.asset);vertex(d,patch.asset);
        },detailed,windowFrame);
        if(windowFrame)return;
        gGL.end();
        if(motion)
        {
            bool lit=false;paintLight(patch,lit);
            if(lit){gGL.end();gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);}
        }
        if (part == ReferencePart::Dock && patch.asset == 0 && patch.sx == 0.f &&
            (motion || artwork.dockAtlas.subject==AeloDockMotion::Subject::Koi) &&
            artwork.dockLayers.texture && artwork.dockAtlas.subject!=AeloDockMotion::Subject::InkCourier)
        {
            const auto& atlas = artwork.dockAtlas;
            gGL.getTexUnit(0)->bind(artwork.dockLayers.texture.get());
            gGL.begin(LLRender::TRIANGLES);
            const F64 clock=atlas.subject==AeloDockMotion::Subject::Record?AeloDockMotion::recordPlayback(now):seconds;
            AeloDockMotion::draw(atlas.subject, patch, motion?clock:0., [&](auto a, auto b, auto c) {
                for (const auto v : {a, b, c})
                {
                    gGL.color4f(color*v.opacity,color*v.opacity,color*v.opacity,alpha*v.opacity);
                    gGL.texCoord2f(v.u / F32(atlas.width), 1.f - v.v / F32(atlas.height));
                    gGL.vertex2f(F32(box.mLeft) + v.x, F32(box.mTop) - v.y);
                }
            }, detailed, impulse, strike);
            gGL.end();
        }
    });
    if(windowFrame)
    {
        gGL.end();
        bool lit=false;
        if(motion)AeloReference::chrome(p,part,box.getWidth(),box.getHeight(),[&](auto patch){paintLight(patch,lit);});
        if(lit)gGL.end();
    }
    gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.begin(LLRender::TRIANGLES);
    AeloReference::scene(p,part,box.getWidth(),box.getHeight(),seconds,motion,[&](auto a,auto b,auto d){for(auto v:{a,b,d}){
        gGL.color4f(v.color.r,v.color.g,v.color.b,v.color.a*alpha);gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);}},impulse,strike);gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);return true;
}
inline bool referenceIcon(AeloIcons::Icon icon,float left,float bottom,float width,float height,float red,float green,float blue,float alpha,bool animate)
{
    const auto* p=AeloReference::active;
    int index=AeloReference::glyph(icon);
    if (p && p->kind==21)
    {
        if(icon==AeloIcons::Icon::View)index=7;
        else if(icon==AeloIcons::Icon::Apps)index=12;
        else if(icon==AeloIcons::Icon::Home || icon==AeloIcons::Icon::Settings)return false;
    }
    if(!p||index<0||artwork.id!=p->id||!artwork.reference[5].texture)return false;
    const auto g=p->glyphs[std::size_t(index)],bounds=p->art[5];const auto& picture=artwork.reference[5];
    const F32 scale=llmin(width/F32(g.width()),height/F32(g.height()));
    const F32 w=F32(g.width())*scale,h=F32(g.height())*scale;
    const F32 hop=animate&&AeloReference::animateContent&&p->kind==14?std::floor(.8f+.8f*std::sin(F32(LLFrameTimer::getElapsedSeconds())*3.f+F32(index))):0.f;
    const F32 x=left+(width-w)*.5f,y=bottom+(height-h)*.5f+hop;
    const F32 u0=F32(g.left-bounds.left)/F32(bounds.width())*picture.usedU,u1=F32(g.right-bounds.left)/F32(bounds.width())*picture.usedU;
    const F32 v0=(1.f-F32(g.bottom-bounds.top)/F32(bounds.height()))*picture.usedV,v1=(1.f-F32(g.top-bounds.top)/F32(bounds.height()))*picture.usedV;
    gGL.getTexUnit(0)->bind(picture.texture.get());gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    gGL.color4f(red*alpha,green*alpha,blue*alpha,alpha);gGL.begin(LLRender::TRIANGLES);
    const auto vertex=[&](F32 xx,F32 yy,F32 u,F32 v){gGL.texCoord2f(u,v);gGL.vertex2f(xx,yy);};
    vertex(x,y,u0,v0);vertex(x+w,y,u1,v0);vertex(x+w,y+h,u1,v1);
    vertex(x,y,u0,v0);vertex(x+w,y+h,u1,v1);vertex(x,y+h,u0,v1);gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);return true;
}
inline LLColor4 craftedKeyInk(F32 alpha=1.f) { return LLColor4(.16f,.15f,.14f,alpha); }
inline void craftedPatch(AeloCrafted::Theme t,AeloCrafted::Patch p,const LLRect& box,F32 alpha,bool motion)
{
    if(p.w<=0||p.h<=0)return;
    const auto index=std::size_t(p.asset);const auto& picture=artwork.crafted[index];if(!picture.texture)return;
    const auto crop=AeloCrafted::assets(t)[index].crop;const F32 w=F32(crop[2]-crop[0]),h=F32(crop[3]-crop[1]);
    gGL.getTexUnit(0)->bind(picture.texture.get());gGL.color4f(alpha,alpha,alpha,alpha);gGL.begin(LLRender::TRIANGLES);
    AeloCrafted::mesh(t,p,LLFrameTimer::getElapsedSeconds(),motion,[&](auto a,auto b,auto c){for(auto v:{a,b,c}){
        gGL.texCoord2f(v.u/w*picture.usedU,(1.f-v.v/h)*picture.usedV);gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);}});gGL.end();
}
inline bool craftedSurface(AeloCrafted::Theme t,AeloCrafted::Part part,const LLRect& box,F32 alpha,bool /*detailed*/=true)
{
    if(t==AeloCrafted::Theme::None||AeloCrafted::theme(artwork.id)!=t||!artwork.crafted[0].texture)return false;
    // Adaptive HUD detail must not silently freeze the resident's chosen art.
    // These bounded scenes honor the actual premium/reduced-motion/focus flags.
    const bool motion=AeloCrafted::animateContent&&artwork.motion;
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    AeloCrafted::chrome(t,part,box.getWidth(),box.getHeight(),[&](auto p){craftedPatch(t,p,box,alpha,motion);});
    if(part==AeloCrafted::Part::Dock)
    {
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        legacyScene(artwork.id,false,box,alpha,motion);
        gGL.color4f(1.f,1.f,1.f,1.f);
        return true;
    }
    gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.begin(LLRender::TRIANGLES);
    AeloCrafted::scene(t,part,box.getWidth(),box.getHeight(),LLFrameTimer::getElapsedSeconds(),motion,[&](auto a,auto b,auto c){for(auto v:{a,b,c}){
        gGL.color4f(v.color.r,v.color.g,v.color.b,v.color.a*alpha);gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);}});gGL.end();
    if(part==AeloCrafted::Part::Window)legacyScene(artwork.id,true,box,alpha,motion);
    gGL.color4f(1.f,1.f,1.f,1.f);return true;
}
inline bool editorialWindow(const LLRect& box,F32 alpha,bool chat,bool header=true,F32 frameScale=1.f)
{
    const auto paint=[&](const LLRect& bounds){
        if(AeloReference::active)return referenceSurface(*AeloReference::active,header?AeloReference::Part::Window:AeloReference::Part::Message,bounds,alpha);
        if(AeloCrafted::enabled())return craftedSurface(AeloCrafted::active,header?AeloCrafted::Part::Window:AeloCrafted::Part::Message,bounds,alpha);
        return AeloEditorial::active&&editorialSurface(!header?AeloEditorial::Part::Message:
            chat?AeloEditorial::Part::ChatWindow:AeloEditorial::Part::Window,bounds,alpha);};
    if(!header||frameScale>=1.f||box.isEmpty())return paint(box);
    // The compact title consumes its existing native height. Fit the same illustrated
    // shell at that scale without resizing or transforming any interactive children.
    const S32 w=llmax(1,ll_round(F32(box.getWidth())/frameScale));
    const S32 h=llmax(1,ll_round(F32(box.getHeight())/frameScale));
    const AurexaProfileDraw::Placed fitted(F32(box.mLeft),F32(box.mBottom),0.f,
        F32(box.getWidth())/F32(w),F32(box.getHeight())/F32(h));
    return paint(LLRect(0,h,w,0));
}
inline void editorialCompassRose(const LLRect& box,F32 heading)
{
    if(!AeloEditorial::active)return;
    const F32 x=F32(box.getCenterX()),y=F32(box.getCenterY()),radius=F32(box.getWidth())*.5f;
    AurexaProfileDraw::ellipse(box,LLColor4(.43f,.34f,.23f,1.f));LLRect paper(box);paper.stretch(-2);
    AurexaProfileDraw::ellipse(paper,LLColor4(.94f,.88f,.76f,1.f));
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.color4f(.24f,.22f,.18f,1.f);gGL.begin(LLRender::LINES);
    for(S32 i=0;i<32;++i){const F32 a=F32(i)*F_TWO_PI/32.f,r=radius-(i%4?5.f:9.f);
        gGL.vertex2f(x+std::cos(a)*r,y+std::sin(a)*r);gGL.vertex2f(x+std::cos(a)*(radius-3),y+std::sin(a)*(radius-3));}
    gGL.end();gGL.begin(LLRender::TRIANGLES);
    const F32 north=(90.f+heading)*F_PI/180.f;
    for(S32 i=0;i<4;++i){const F32 a=north+F32(i)*(F_PI*.5f);
        gGL.vertex2f(x+std::cos(a)*radius*.68f,y+std::sin(a)*radius*.68f);
        gGL.vertex2f(x+std::cos(a+(F_PI*.5f))*radius*.16f,y+std::sin(a+(F_PI*.5f))*radius*.16f);
        gGL.vertex2f(x,y);}gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void editorialCard(S32 index,const LLRect& box,F32 alpha)
{
    if(index<0||index>=5||!editorialSurface(AeloEditorial::Part::Card,box,alpha))return;
    const auto crop=AeloEditorial::prints[std::size_t(index)];
    const S32 size=llmin(box.getWidth()-12,box.getHeight()-30);
    if(size<=0)return;
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    editorialPatch({3,F32((box.getWidth()-size)/2),6,F32(size),F32(size),F32(crop[0]),F32(crop[1]),
        F32(crop[2]-crop[0]),F32(crop[3]-crop[1])},box,alpha,false);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);gGL.color4f(1.f,1.f,1.f,1.f);
}
#include "llaelopremiumatelier.inc"
inline bool draw(std::string_view id,Surface role,const LLRect& box,F32 alpha,
                 const LLColor4& surface,const LLColor4& accent,F32 hover=0.f,bool animate=true)
{
    if(const auto* p=AeloAtelier::find(id); p && !box.isEmpty())return Atelier::draw(*p,role,box,alpha,hover);
    if(!find(id)||box.isEmpty())return false;
    if (customFinish(id))
    {
        SignatureFinish::draw(SignatureFinish::paper(id),role,box,alpha,hover,animate);
        return true;
    }
    if (isTrace(id))
    {
        TraceStyle::draw(role,box,alpha,hover,animate);
        return true;
    }
    if (isSidekick(id))
    {
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        Sidekick::draw(role,box,alpha,hover,animate);
        return true;
    }
    if (isMeridian(id))
    {
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        Meridian::draw(role,box,alpha,hover,animate);
        return true;
    }
    if (isIsoline(id))
    {
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        Isoline::draw(id,role,box,alpha,hover,animate);
        return true;
    }
    if(artwork.id==id && artwork.motion && alpha>0.f)AeloAppearance::premiumArtPainted=true;
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    if(const auto* p=AeloReference::find(id);p&&role!=Surface::Compass)
    {
        using Part=AeloReference::Part;
        const bool field=role==Surface::Field||role==Surface::FieldFocused;
        const bool utility=role==Surface::Utility||role==Surface::UtilityHover||role==Surface::UtilityPressed||role==Surface::UtilitySelected;
        const Part part=role==Surface::Dock?Part::Dock:role==Surface::VerticalDock?Part::Rail:role==Surface::TopBar?Part::Header:
            role==Surface::Window?Part::Window:role==Surface::Chat?Part::Message:role==Surface::Panel?Part::Panel:field?Part::Field:utility?Part::Utility:Part::Key;
        const bool key = part == Part::Key || part == Part::Utility;
        const bool pressed = role == Surface::Pressed || role == Surface::UtilityPressed;
        const F32 materialLight = key ? (pressed ? .78f : 1.f - .12f * llclamp(hover, 0.f, 1.f)) : 1.f;
        if(!referenceSurface(*p,part,box,alpha,animate,materialLight))gl_rect_2d(box,referenceInk(key?p->keyFace:part==Part::Header?p->header:p->body,alpha));
        const bool selected=role==Surface::Selected||role==Surface::UtilitySelected||role==Surface::FieldFocused;
        if(field)
        {
            LLRect line(box);line.stretch(-2);gl_rect_2d(line,referenceInk(selected?p->accent:p->ink,alpha*(selected?.9f:.4f)),false);
        }
        else if (selected && key && box.getHeight() >= 12)
        {
            const S32 halfWidth = llclamp(box.getWidth() / 7, 2, 10);
            const S32 center = box.getCenterX(), bottom = box.mBottom + 3;
            gl_rect_2d(center - halfWidth, bottom + 2, center + halfWidth, bottom, referenceInk(p->keyInk, alpha));
        }
        return true;
    }
    if(const auto material=AeloCrafted::theme(id);material!=AeloCrafted::Theme::None)
    {
        using Part=AeloCrafted::Part;
        const bool field=role==Surface::Field||role==Surface::FieldFocused;
        const bool utility=role==Surface::Utility||role==Surface::UtilityHover||role==Surface::UtilityPressed||role==Surface::UtilitySelected;
        const Part part=role==Surface::Dock?Part::Dock:role==Surface::VerticalDock?Part::Rail:role==Surface::TopBar?Part::Header:
            role==Surface::Window?Part::Window:role==Surface::Chat?Part::Message:role==Surface::Compass?Part::Compass:
            role==Surface::Panel?Part::Panel:field?Part::Field:utility?Part::Utility:Part::Key;
        if(!craftedSurface(material,part,box,alpha,animate))
            gl_rect_2d(box,(part==Part::Key||part==Part::Utility||part==Part::Header)?LLColor4(.94f,.89f,.81f,alpha):surface%alpha);
        else if(part==Part::Key)legacyActionKey(id,box,alpha);
        const bool selected=role==Surface::Selected||role==Surface::UtilitySelected||role==Surface::FieldFocused;
        const bool pressed=role==Surface::Pressed||role==Surface::UtilityPressed;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.begin(LLRender::TRIANGLES);
        AeloCrafted::controlTrim(material,part,box.getWidth(),box.getHeight(),selected,pressed,hover,[&](auto a,auto b,auto c){for(auto v:{a,b,c}){
            gGL.color4f(v.color.r,v.color.g,v.color.b,v.color.a*alpha);gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);}});gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);return true;
    }
    if(id=="contact_sheet")
    {
        using Part=AeloEditorial::Part;
        const Part part=role==Surface::Dock?Part::Dock:role==Surface::VerticalDock?Part::Rail:
            role==Surface::TopBar||role==Surface::Compass?Part::Header:role==Surface::Window?Part::Window:
            role==Surface::Chat?Part::Message:role==Surface::Panel?Part::Field:
            role==Surface::Field||role==Surface::FieldFocused?Part::Field:Part::Button;
        if(!editorialSurface(part,box,alpha,animate))
            gl_rect_2d(box,LLColor4(.95f,.90f,.80f,alpha));
        else if(role==Surface::Button||role==Surface::Hover||role==Surface::Pressed||role==Surface::Selected)
            legacyActionKey(id,box,alpha);
        const bool field=role==Surface::Field||role==Surface::FieldFocused;
        const bool focus=role==Surface::Selected||role==Surface::UtilitySelected||role==Surface::FieldFocused;
        const bool pressed=role==Surface::Pressed||role==Surface::UtilityPressed;
        if(field){LLRect rim(box);rim.stretch(-1);gl_rect_2d(rim,LLColor4(.35f,.29f,.23f,alpha*.6f),false);}
        if(focus||hover>.05f||pressed){LLRect line(box);line.stretch(-3);
            gl_rect_2d(line.mLeft,line.mBottom+2,line.mRight,line.mBottom,LLColor4(.66f,.13f,.13f,alpha*(focus?.9f:.45f)));}
        gGL.color4f(1.f,1.f,1.f,1.f);return true;
    }
    if(id=="pixel_blush")
    {
        static_assert(int(Surface::TopBar)==int(AeloPixelBlush::Surface::TopBar));
        if(artwork.id==id&&artwork.pixelChrome[0].texture)
        {
            gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
            const bool painted=AeloPixelBlush::chrome(static_cast<AeloPixelBlush::Surface>(role),box.getWidth(),box.getHeight(),
                [&](AeloPixelBlush::Patch p){pixelPatch(p,box,alpha);});
            gGL.setSceneBlendType(LLRender::BT_ALPHA);
            if(painted&&(role==Surface::Dock||role==Surface::Window||role==Surface::Chat))
                legacyScene(id,role!=Surface::Dock,box,alpha,AeloPixelBlush::animateContent&&artwork.motion);
            gGL.color4f(1.f,1.f,1.f,1.f);
            if(painted)return true;
        }
        return AeloPixelBlush::draw(static_cast<AeloPixelBlush::Surface>(role),box,alpha,
            artwork.motion&&AeloAppearance::tokens.premiumMotion&&!AeloAppearance::tokens.reduceMotion);
    }
    const bool ready=id==artwork.id&&artwork.texture;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const F32 artworkAlpha=ready&&artwork.motion?alpha*llclamp(F32((now-artwork.readyAt)/.16),0.f,1.f):alpha;
    const F32 time=artwork.motion?F32(std::fmod(now,24.)):0.f;
    const F32 pulse=.5f+.5f*std::sin(time*F_TWO_PI/8.f);
    const bool dock=role==Surface::Dock||role==Surface::VerticalDock;
    const bool window=role==Surface::Window||role==Surface::Chat;
    // Adaptive effects select mesh detail; the resident's animation preference
    // controls whether artwork moves. Poor FPS must not silently freeze a theme.
    MotionScope motion(id,box,now,ready&&artwork.motion,animate,dock||role==Surface::Compass?1.25f:window?1.f:.65f);
    if(role!=Surface::Compass&&(artwork.guiV2||role==Surface::TopBar))
        return guiSurface(role,box,ready&&(dock||window||role==Surface::TopBar)?artworkAlpha:alpha,surface,accent,hover,ready);
    const F32 radius=id=="paper_district"||id=="contact_sheet"||id=="sample_room"?2.f:
        id=="mecha_pulse"||id=="chromaforge"||id=="sunstone_relay"?4.f:10.f;
    if(role==Surface::Panel)
    {
        // Nested reading areas are surfaces, not another decorated window.
        LLColor4 face(surface);face.mV[3]=1.f;
        AurexaProfileDraw::rounded(box,radius,face%alpha,face%alpha);
        return true;
    }
    if(role==Surface::Utility||role==Surface::UtilityHover||role==Surface::UtilityPressed||
       role==Surface::UtilitySelected||role==Surface::Field||role==Surface::FieldFocused)
    {
        quietControl(role,box,alpha,surface,accent,hover,llmin(radius,6.f),ready);
        return true;
    }
    LLRect artBox(box);
    // Keep neighboring dock keys separate. The illustration owns this box;
    // enlarging every key made frames overlap and read as a blurry stack.
    // Hover changes the light on one bezel. Stacking the generated Hover image
    // over the base added its opaque halo and a second, differently shaped rim.
    const S32 state=role==Surface::Pressed?2:role==Surface::Selected?3:0;
    if(role==Surface::Compass&&!ready)
    {
        // Claim the surface while its authored image loads. A generic box here
        // made the retired compass appear to flash before the actual artwork.
    }
    else if(window)
    {
        if(role==Surface::Window)
        {
            // The rim goes on the outside edge, and a soft falloff beneath it
            // makes the frame read as a raised, slightly puffed border.
            artBox.stretch(windowRimOutset);
            for(S32 ring=4;ring>=1;--ring)
            {
                LLRect halo(artBox);halo.stretch(ring);
                const LLColor4 shade=LLColor4::black%(alpha*.035f*F32(5-ring));
                AurexaProfileDraw::rounded(halo,radius+F32(windowRimOutset+ring),shade,shade);
            }
        }
        LLColor4 face(surface);face.mV[3]=1.f;
        AurexaProfileDraw::rounded(box,radius,face%alpha,face%alpha);
    }
    else if(!dock&&ready&&role!=Surface::Compass&&role!=Surface::Close&&role!=Surface::Minimize)
    {
        LLRect well(box);well.stretch(-1);
        controlBacking(state,well,surface%artworkAlpha,time);
    }
    // Claim native surfaces while loading. Falling through here painted the
    // retired theme first and replaced it one control at a time afterwards.
    if(!ready)
    {
        // A real loading failure must not leave the resident with bare glyphs.
        // This readable temporary surface never invokes retired theme artwork.
        if(artworkLoadFailed&&!window)
        {
            const LLRect fallback=role==Surface::Compass?compassLayout(id,box).body:box;
            AurexaProfileDraw::rounded(fallback,radius,surface%alpha,surface%alpha);
        }
        gGL.color4f(1.f,1.f,1.f,1.f);return true;
    }
    alpha=artworkAlpha;
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    if(role==Surface::Close||role==Surface::Minimize)fitted(role==Surface::Close?11:12,box,alpha);
    else if(role==Surface::Compass)
    {
        const auto layout=compassLayout(id,box);
        if(artwork.originals[0].texture)picture(artwork.originals[0],layout.body,alpha);
        else
        {
            // Retain each original compass silhouette and its substantial
            // illustrated bezel; there is no shared thin capsule replacement.
            compassWarp=AeloNativeOriginals::find(id);compassWarpBox=box;
            controlBacking(0,box,surface%alpha,time);
            gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
            border(0,box,ll_round(F32(box.getHeight())*.30f),alpha);
            compassWarp=nullptr;
            motif(8,layout.leftWing,alpha,time,id);motif(9,layout.rightWing,alpha,time,id);
            motif(10,layout.crest,alpha,time,id);
        }
    }
    else
    {
        const S32 cap=window?26:dock?18:llmax(8,ll_round(F32(box.getHeight())*.34f));
        if(!dock)
        {
            if(window)
            {
                LLRect artShadow(artBox);artShadow.translate(0,-1);
                border(0,artShadow,cap,alpha*.45f,LLColor4::black,false,role==Surface::Window);
            }
            const F32 feedback=role==Surface::Pressed?-.06f:role==Surface::Selected?.12f:.14f*llclamp(hover,0.f,1.f);
            const F32 light=window?1.f:1.f+feedback;
            border(window?0:state,artBox,cap,alpha,LLColor4(light,light,light,1.f),false,role==Surface::Window);
        }
        if(dock)
        {
            const auto* original=AeloNativeOriginals::find(id);
            if(role==Surface::VerticalDock)
            {
                const AurexaProfileDraw::Placed upright(F32(box.getCenterX()),F32(box.getCenterY()),90.f);
                const LLRect horizontal(-box.getHeight()/2,(box.getWidth()+1)/2,(box.getHeight()+1)/2,-box.getWidth()/2);
                MotionScope horizontalMotion(id,horizontal,now,artwork.motion,animate,1.25f);
                if(original&&original->integratedDock)integratedDockPicture(artwork.originals[2],horizontal,alpha);
                else
                {
                    controlBacking(0,horizontal,surface%alpha,time);
                    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
                    if(original&&original->dockIllustrated)widePicture(artwork.originals[2],horizontal,alpha);
                    else border(0,horizontal,llmax(8,ll_round(F32(box.getWidth())*.34f)),alpha);
                }
            }
            else
            {
                if(original&&original->integratedDock)integratedDockPicture(artwork.originals[2],box,alpha);
                else
                {
                    controlBacking(0,box,surface%alpha,time);
                    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
                    if(original&&original->dockIllustrated)widePicture(artwork.originals[2],box,alpha);
                    else border(0,box,llmax(8,ll_round(F32(box.getHeight())*.34f)),alpha);
                }
            }
            dockEnds(id,box,alpha,time,role==Surface::VerticalDock);
        }
        if(window&&role!=Surface::Chat&&box.getWidth()>280&&box.getHeight()>160)
        {
            const S32 size=llmin(56,box.getWidth()/8);
            motif(13,LLRect(box.mLeft+6,box.mBottom+size+6,box.mLeft+size+6,box.mBottom+6),alpha*.84f,time,id);
            motif(14,LLRect(box.mRight-size-6,box.mBottom+size+6,box.mRight-6,box.mBottom+6),alpha*(.84f+.10f*pulse),time,id);
        }
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    // Motion is applied to the painted material/ornament mesh above, rather
    // than an unrelated dot traveling over otherwise static artwork.
    gGL.color4f(1.f,1.f,1.f,1.f);return true;
}

// A pair of sealed envelopes glide across the sky on the home screen. The
// paper and its folds share a local origin, so the seal follows the bank.
inline void courierLetters(const LLRect& box,F32 alpha,F32 time)
{
    if(box.getWidth()<280||box.getHeight()<180||time<=0.f)return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    for(S32 i=0;i<2;++i)
    {
        const F32 u=std::fmod(time/(i?15.f:12.f)+(i?.72f:.16f),1.f);
        const F32 phase=F_TWO_PI*u;
        const F32 x=F32(box.mLeft)+F32(box.getWidth())*(.03f+.94f*u);
        const F32 y=F32(box.mTop)-F32(box.getHeight())*
            ((i?.22f:.13f)+.05f*std::cos(phase)+.018f*std::sin(phase*3.f));
        const F32 angle=14.f*std::sin(phase)-8.f*std::cos(phase*3.f);
        const F32 scale=llclamp(F32(box.getHeight())/720.f,.70f,1.45f)*(i?.80f:1.f);
        const F32 opacity=alpha*llclamp(llmin(u,1.f-u)*8.f,0.f,1.f);
        const AurexaProfileDraw::Placed place(x,y,angle,scale,scale);
        const auto ink=AeloAppearance::rgb(0x272223)%opacity;
        gl_rect_2d(-12,8,12,-8,ink);
        gl_rect_2d(-11,7,11,-7,AeloAppearance::rgb(0xF2E2C8)%opacity);
        gGL.color4fv(ink.mV);
        gGL.begin(LLRender::LINES);
        for(F32 side:{-11.f,11.f})
        {
            gGL.vertex2f(side,7.f);gGL.vertex2f(0.f,-1.f);
            gGL.vertex2f(side,-7.f);gGL.vertex2f(2.f*side/11.f,0.f);
        }
        gGL.end();
        AurexaProfileDraw::ellipse(LLRect(-2,1,2,-3),AeloAppearance::rgb(0xC33924)%opacity);
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

inline bool scene(std::string_view id,const LLRect& box,F32 alpha,F32 time)
{
    if(!find(id)||box.isEmpty())return false;
    if(const auto* material=AeloAtelier::find(id))
    {
        if(Atelier::ready(*material) && box.getWidth()>=400 && box.getHeight()>=240)
        {
            const S32 size=llclamp(box.getHeight()/9,40,116);
            Atelier::sprite(AeloAtelier::Badge,Atelier::rect(box.mRight-size,box.mTop-size,size,size),alpha);
        }
        return true;
    }
    if(customFinish(id))
    {
        SignatureFinish::edge(SignatureFinish::paper(id),box,time,alpha);
        return true;
    }
    if(isTrace(id))
    {
        TraceStyle::pulse(box,time,alpha);
        return true;
    }
    if(isSidekick(id))
    {
        Sidekick::sunlight(box,time,alpha);
        return true;
    }
    if(isMeridian(id))
    {
        const F32 t=Meridian::seconds();
        if(t>0.f)
        {
            const F32 scale=llmax(F32(box.getWidth())/1600.f,F32(box.getHeight())/900.f);
            for(S32 i=0;i<24;++i)
            {
                const F32 x=box.getCenterX()+scale*((i*373)%1360-680);
                const F32 y=box.getCenterY()+scale*(105+(i*107)%308);
                if(x<box.mLeft+5 || x>box.mRight-5 || y>box.mTop-5) continue;
                const F32 glow=.5f+.5f*std::sin(t*(1.35f+.13f*(i%5))+i*3.4f);
                Meridian::star(x,y,scale*(1.f+glow*2.7f),LLColor4(1.f,.9f,.69f,glow*.8f));
            }
        }
        return true;
    }
    if(isIsoline(id))
    {
        if(!artwork.motion||!gFocusMgr.getAppHasFocus()||!AeloAppearance::tokens.premiumMotion||AeloAppearance::tokens.reduceMotion)return true;
        // Match the poster's cover crop so the pulses start at the survey pin.
        const F32 scale=llmax(F32(box.getWidth())/1600.f,F32(box.getHeight())/900.f);
        const F32 x=F32(box.getCenterX())+234.5f*scale;
        const F32 y=F32(box.getCenterY())+(id=="isoline"?137.f:139.f)*scale;
        LLLocalClipRect clip(box);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        AeloAppearance::premiumArtPainted=true;
        for(S32 i=0;i<2;++i)
        {
            const F32 phase=std::fmod(time*.55f+F32(i)*.5f,1.f);
            const F32 r=(11.f+phase*55.f)*scale;
            gGL.color4f(.93f,.30f,.15f,.82f*alpha*std::sin(phase*F_PI));
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for(S32 k=0;k<=AurexaProfileDraw::circleSegments;k+=4)
            {
                const auto& v=AurexaProfileDraw::unitCircle()[k];
                gGL.vertex2f(x+r*v.mV[VX],y+.34f*r*v.mV[VY]);
                gGL.vertex2f(x+(r+1.5f)*v.mV[VX],y+(.34f*r+1.f)*v.mV[VY]);
            }
            gGL.end();
        }
        gGL.color4f(1.f,1.f,1.f,1.f);
        return true;
    }
    if(id=="koi_garden")
    {
        if(!artwork.motion||!gFocusMgr.getAppHasFocus()||!AeloAppearance::tokens.premiumMotion||AeloAppearance::tokens.reduceMotion)return true;
        // Cover cropping can put the garden lanterns outside a narrow window.
        LLLocalClipRect pondClip(box);
        const AeloKoiGarden::Pond view(F32(box.getWidth()),F32(box.getHeight()));
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        gGL.begin(LLRender::TRIANGLES);
        AeloKoiGarden::gardenLight(view,time,[&](auto a,auto b,auto c){
            for(const auto& v:{a,b,c})
            {
                gGL.color4f(v.color.r,v.color.g,v.color.b,v.color.a*alpha);
                gGL.vertex2f(F32(box.mLeft)+v.x,F32(box.mTop)-v.y);
            }
        });
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        return true;
    }
    if(id=="ink_mischief")
    {
        if(gFocusMgr.getAppHasFocus()&&AeloAppearance::tokens.premiumMotion&&!AeloAppearance::tokens.reduceMotion)
            courierLetters(box,alpha,time);
        return true;
    }
    if(id!=artwork.id||!artwork.texture)return true;
    if(artwork.motion)alpha*=llclamp(F32((LLFrameTimer::getElapsedSeconds()-artwork.readyAt)/.16),0.f,1.f);
    const S32 size=llclamp(box.getHeight()/5,48,180);
    const S32 x=box.mLeft+box.getWidth()/5,y=box.mBottom+box.getHeight()/4;
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    motif(13,LLRect(x-size/2,y+size/2,x+size/2,y-size/2),alpha,time,id);
    const S32 xx=box.mLeft+box.getWidth()*2/5,yy=box.mBottom+box.getHeight()*3/4;
    motif(14,LLRect(xx-size/2,yy+size/2,xx+size/2,yy-size/2),alpha*.75f,time,id);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);return true;
}
}
