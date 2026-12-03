/** Aelo glyph ink. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

// No viewer/UI dependencies. Font-atlas alpha is the mask; this only changes
// foreground ink and subtle accents, never glyph positions, layout or data.
namespace AurexaTextFX {
enum class Kind { None, Crimson, Eclipse, Lofi, Sakura, Velvet, Static, Water, Mecha, Moonveil, ContactSheet,
    Bioluminescent, Footlights, Arcade, Paper, Stitch, NightService, KittyHotline };
struct Settings {
    Kind kind=Kind::None;
    float time=0.f, strength=1.f;
    bool motion=false, dark=true;
    float phase=0.f;
    float unitsPerPixel=1.f;
};
// Share the effect, clock and pattern across chat surfaces. Adapt only ink
// contrast to the actual backdrop, without adding an embossed outline.
inline Settings chatSettings(Settings value, bool surfaceDark){
    value.dark=surfaceDark;
    return value;
}
// A character owns its pattern. Font size, DPI, line wrapping, alignment and
// window/world position must not select a different part of the animation.
inline Settings glyphSettings(Settings value, int codepoint, float lineHeight){
    value.phase=float(codepoint%257)*.731f;
    value.unitsPerPixel=16.f/std::max(1.f,lineHeight);
    return value;
}
inline Settings& settings(){static thread_local Settings value;return value;}
using DraftStyle = Settings (*)(bool dark);
inline DraftStyle draftStyleProvider = nullptr;
inline Settings draftStyle(bool dark){return draftStyleProvider ? draftStyleProvider(dark) : Settings{};}
inline bool& glyphs(){static thread_local bool value=false;return value;}
struct Scope {
    Settings previous;
    explicit Scope(const Settings& value):previous(settings()){settings()=value;}
    ~Scope(){settings()=previous;}
    Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
};
struct GlyphScope {
    bool previous;
    explicit GlyphScope(bool value):previous(glyphs()){glyphs()=value;}
    ~GlyphScope(){glyphs()=previous;}
    GlyphScope(const GlyphScope&)=delete;GlyphScope& operator=(const GlyphScope&)=delete;
};
inline bool active(){return glyphs() && settings().kind!=Kind::None;}
// The native retained UI buffer must repaint while a visible UI text segment
// animates. Only UI segments mark this; world name tags do not dirty the UI.
inline bool uiAnimation=false;
inline void markUIAnimation(){if(active() && settings().motion && settings().strength>0.f)uiAnimation=true;}
inline bool consumeUIAnimation(){const bool value=uiAnimation;uiAnimation=false;return value;}
inline float clamp(float v){return std::max(0.f,std::min(1.f,v));}
inline Kind kind(std::string_view style){
    if(style=="crimson_court")return Kind::Crimson;
    if(style=="gothic_eclipse")return Kind::Eclipse;
    if(style=="lofi_afterhours")return Kind::Lofi;
    if(style=="sakura_daydream")return Kind::Sakura;
    if(style=="velvet_senpai")return Kind::Velvet;
    if(style=="static_hearts")return Kind::Static;
    if(style=="seaside_reverie")return Kind::Water;
    if(style=="contact_sheet")return Kind::ContactSheet;
    if(style=="moonveil" || style=="white_leopard")return Kind::Moonveil;
    if(style=="mecha_pulse")return Kind::Mecha;
    if(style=="deep_current")return Kind::Bioluminescent;
    if(style=="velvet_hour")return Kind::Footlights;
    if(style=="arcade_cabinet")return Kind::Arcade;
    if(style=="paper_district")return Kind::Paper;
    if(style=="sample_room")return Kind::Stitch;
    if(style=="night_service")return Kind::NightService;
    if(style=="kitty_hotline")return Kind::KittyHotline;
    return Kind::None;
}
inline Kind equippedKind(std::string_view id){
    constexpr std::string_view suffix="_text_effect";
    if(id.size()<suffix.size() || id.substr(id.size()-suffix.size())!=suffix)return Kind::None;
    return kind(id.substr(0,id.size()-suffix.size()));
}
inline Settings make(std::string_view style,float time,float strength,bool motion,bool dark){
    return {kind(style),time,clamp(strength),motion,dark};
}
inline float wave(float v){return .5f+.5f*std::sin(v);}
inline float peak(float v){v=clamp(v);v*=v;v*=v;return v*v;}
inline float silk(float v){const float n=wave(v);return n*n*(3.f-2.f*n);}
inline float glint(float x,float y,float t){
 const float cx=std::floor(x/13.f),cy=std::floor(y/11.f);
 const float dx=std::abs(x-cx*13.f-6.5f),dy=std::abs(y-cy*11.f-5.5f);
 const float cross=std::max(clamp(1.f-dx/.9f)*clamp(1.f-dy/4.f),clamp(1.f-dx/4.f)*clamp(1.f-dy/.9f));
 return cross*peak(wave(t*2.2f+cx*2.39f+cy*1.73f));
}
using RGB=std::array<float,3>;
inline RGB ink(const Settings& s,float x,float y){
    // Local glyph coordinates: wrapping/moving a window does not swim the ink.
    const float t=s.motion?s.time:0.f;
    RGB base=s.dark?RGB{.89f,.91f,.98f}:RGB{.12f,.18f,.25f};
    RGB shine=s.dark?RGB{1.f,1.f,1.f}:RGB{.04f,.12f,.20f};
    float amount=0.f;
    switch(s.kind){
    case Kind::Crimson:
        base=s.dark?RGB{1.f,.44f,.49f}:RGB{.60f,.04f,.12f};
        shine=s.dark?RGB{1.f,.79f,.70f}:RGB{.40f,.02f,.08f};
        amount=.68f*silk(x*.19f+y*.31f-t*.9f)+.27f*peak(wave(x*.29f-y*.17f-t*1.2f));break;
    case Kind::Eclipse:
        base=s.dark?RGB{.79f,.74f,1.f}:RGB{.28f,.16f,.43f};
        amount=clamp(.42f*silk(x*.11f-y*.2f-t*.7f)+.58f*glint(x,y,t*.65f));break;
    case Kind::Lofi:
        base=s.dark?RGB{.96f,.82f,.65f}:RGB{.34f,.20f,.11f};
        shine=s.dark?RGB{1.f,.97f,.84f}:RGB{.22f,.12f,.08f};
        amount=.56f*silk(x*.08f+y*.27f-t*.65f);break;
    case Kind::Sakura:
        base=s.dark?RGB{1.f,.69f,.83f}:RGB{.48f,.13f,.31f};
        shine=s.dark?RGB{1.f,.96f,.88f}:RGB{.27f,.05f,.24f};
        amount=.70f*silk(x*.24f+y*.42f+t*.9f)+.18f*glint(x,y,t*.6f);break;
    case Kind::Velvet:
        base=s.dark?RGB{1.f,.71f,.94f}:RGB{.45f,.12f,.38f};
        amount=clamp(.64f*silk(x*.14f-y*.22f-t*.8f)+.36f*glint(x+3.f,y+2.f,t*.7f));break;
    case Kind::Static:
        base=s.dark?RGB{.78f,.95f,.64f}:RGB{.16f,.28f,.10f};
        amount=.65f*silk(y*.55f-t*1.3f)*(.55f+.45f*wave(x*.31f+t*.7f));break;
    case Kind::Water:
        base=s.dark?RGB{.57f,.86f,1.f}:RGB{.03f,.28f,.37f};
        shine=s.dark?RGB{.94f,1.f,1.f}:RGB{.02f,.12f,.23f};
        amount=.86f*silk(y*.43f+std::sin(x*.21f-t*.65f)*1.5f-t*1.05f);break;
    case Kind::Mecha:
        base=s.dark?RGB{.48f,.94f,.89f}:RGB{.04f,.27f,.30f};
        amount=.86f*silk(x*.16f-y*.33f-t*1.35f);break;
    case Kind::Moonveil:
        base=s.dark?RGB{.92f,.92f,.92f}:RGB{.16f,.16f,.16f};
        shine=s.dark?RGB{1.f,1.f,1.f}:RGB{.40f,.40f,.40f};
        amount=.64f*silk(x*.075f+y*.13f-t*.5f)+.25f*glint(x,y,t*.5f);break;
    case Kind::ContactSheet:
        base=s.dark?RGB{.98f,.92f,.82f}:RGB{.09f,.08f,.08f};
        shine=s.dark?RGB{1.f,.65f,.55f}:RGB{.49f,.09f,.08f};
        amount=.63f*silk(x*.10f+y*.22f-t*.85f);break;
    case Kind::Bioluminescent:
        base=s.dark?RGB{.49f,.86f,1.f}:RGB{.10f,.27f,.49f};
        shine=s.dark?RGB{.94f,.87f,1.f}:RGB{.27f,.16f,.46f};
        amount=.86f*silk(x*.12f+y*.46f+1.4f*std::sin(x*.18f-t*.75f)-t*1.1f);
        break;
    case Kind::Footlights:
        base=s.dark?RGB{1.f,.76f,.52f}:RGB{.43f,.14f,.16f};
        shine=s.dark?RGB{1.f,.98f,.84f}:RGB{.42f,.25f,.07f};
        amount=.78f*silk(x*.16f-y*.32f-t*1.1f)+.20f*glint(x,y,t*.7f);
        break;
    case Kind::Arcade:
        base=s.dark?RGB{.52f,.98f,1.f}:RGB{.20f,.16f,.43f};
        shine=s.dark?RGB{1.f,.67f,.89f}:RGB{.44f,.08f,.31f};
        amount=.89f*silk(x*.13f-y*.37f-t*1.4f);
        break;
    case Kind::Paper:
        base=s.dark?RGB{1.f,.91f,.73f}:RGB{.12f,.25f,.62f};
        shine=s.dark?RGB{1.f,.57f,.44f}:RGB{.59f,.15f,.09f};
        amount=.84f*silk(x*.08f+y*.34f-t*.9f);
        break;
    case Kind::Stitch:
        base=s.dark?RGB{.98f,.90f,.72f}:RGB{.25f,.20f,.17f};
        shine=s.dark?RGB{.94f,.67f,.44f}:RGB{.55f,.18f,.12f};
        amount=.76f*silk(x*.256f-y*.32f-t*.95f);
        break;
    case Kind::NightService:
        base=s.dark?RGB{.98f,.94f,.84f}:RGB{.16f,.18f,.23f};
        shine=s.dark?RGB{1.f,.76f,.34f}:RGB{.47f,.24f,.04f};
        amount=.85f*silk(x*.087f+y*.18f-t*1.05f);
        break;
    case Kind::KittyHotline:
        base=s.dark?RGB{1.f,.73f,.87f}:RGB{.52f,.08f,.32f};
        shine=s.dark?RGB{1.f,.97f,.99f}:RGB{.70f,.07f,.34f};
        amount=clamp(.74f*silk(x*.18f+y*.35f-t*.9f)+.26f*glint(x+2.f,y,t*.65f));
        break;
    case Kind::None:break;
    }
    amount=clamp(amount)*clamp(s.strength);
    for(int i=0;i<3;++i)base[i]+=(shine[i]-base[i])*amount;
    return base;
}
inline RGB glyphInk(const Settings& s,float x,float y){
    const float nx=x*s.unitsPerPixel,ny=y*s.unitsPerPixel;
    auto rgb=ink(s,s.phase+nx,ny);
    if(s.motion && s.kind!=Kind::None && s.strength>0.f){
        // A visible travelling sheen, including on silver/monochrome recipes.
        // Keep the equipped hue; a tiny near-white interpolation looked static
        // on small chat glyphs, on a light paper surface.
        const bool scan=s.kind==Kind::Static || s.kind==Kind::Mecha || s.kind==Kind::Arcade;
        const float pass=silk((scan?ny*.65f:nx*.31f+ny*.19f)-s.time*(scan?2.8f:1.9f)+s.phase*.13f);
        const float shade=1.f-(s.dark?.18f:.12f)*clamp(s.strength)*(1.f-pass);
        for(auto& channel:rgb)channel*=shade;
    }
    return rgb;
}
// Accents are separate from the font atlas and stay within six screen pixels.
struct AuraVertex { float x,y; RGB rgb; float alpha; };
constexpr int MaxAuraParticles=24,MaxAuraVertices=MaxAuraParticles*72;
struct AuraMesh { std::array<AuraVertex,MaxAuraVertices> vertices; int count=0,particles=0; };
inline void appendAura(AuraMesh& mesh,const Settings& s,float left,float top,float right,float bottom,float opacity,int index){
 if(s.kind==Kind::None || !s.motion || s.strength<=0.f || opacity<=0.f || right<=left || top<=bottom || mesh.particles>=MaxAuraParticles)return;
 const float clipLeft=left-6.f,clipRight=right+6.f,clipBottom=bottom-6.f,clipTop=top+6.f;
 if(s.kind==Kind::ContactSheet){
  const float pass=std::fmod(s.time+float(index)*.035f,4.f);
  if(pass>.82f)return;
  const float end=left+(right-left)*clamp(pass*7.f);
  const float alpha=clamp(opacity)*clamp(s.strength)*clamp((.82f-pass)*4.f);
  const RGB red=s.dark?RGB{1.f,.34f,.39f}:RGB{.68f,.10f,.13f};
  const float y=bottom-1.f;
  for(const auto& point:std::array<std::array<float,2>,6>{{
      {left,y},{end,y},{end,y-1.f},{left,y},{end,y-1.f},{left,y-1.f}}})
   mesh.vertices[mesh.count++]={point[0],point[1],red,alpha};
  ++mesh.particles;
  return;
 }
 if(index%3!=0)return;
 const float seed=float(index)*2.39996f+s.phase*.071f;
 const float pulse=wave(s.time*1.8f+seed);
 const float alpha=clamp(opacity)*clamp(s.strength)*.75f*pulse*pulse;
 if(alpha<.025f)return;
 const float radius=1.1f+wave(seed)*1.3f;
 const float cx=left+(right-left)*(.25f+.5f*wave(seed));
 const float cy=(index%2==0?top:bottom)+(index%2==0?1.f:-1.f)*(1.f+1.5f*wave(s.time+seed));
 const RGB rgb=glyphInk(s,0.f,top-bottom);
 const auto put=[&](float x,float y,float a){mesh.vertices[mesh.count++]={std::max(clipLeft,std::min(clipRight,x)),std::max(clipBottom,std::min(clipTop,y)),rgb,a};};
 const auto triangle=[&](float x0,float y0,float x1,float y1,float x2,float y2,float a){put(x0,y0,a);put(x1,y1,a*.65f);put(x2,y2,a*.65f);};
 if(s.kind==Kind::Moonveil){
  for(int n=0;n<12;++n){const float a=.5f+float(n)*.43f,b=a+.43f;
   const float inner=radius*.67f;
   triangle(cx+std::cos(a)*radius,cy+std::sin(a)*radius,cx+std::cos(b)*radius,cy+std::sin(b)*radius,cx+std::cos(a)*inner,cy+std::sin(a)*inner,alpha);
  }
 }else if(s.kind==Kind::Water || s.kind==Kind::Bioluminescent){
  for(int n=0;n<12;++n){const float a=float(n)*.5235987756f,b=float(n+1)*.5235987756f;
   const float outer=radius*(.7f+.3f*pulse),inner=outer*.62f;
   triangle(cx+std::cos(a)*outer,cy+std::sin(a)*outer,cx+std::cos(b)*outer,cy+std::sin(b)*outer,cx+std::cos(a)*inner,cy+std::sin(a)*inner,alpha);
   triangle(cx+std::cos(b)*outer,cy+std::sin(b)*outer,cx+std::cos(b)*inner,cy+std::sin(b)*inner,cx+std::cos(a)*inner,cy+std::sin(a)*inner,alpha);
  }
 }else if(s.kind==Kind::Paper){
  triangle(cx-radius,cy-radius*.35f,cx+radius,cy,cx-radius*.4f,cy+radius*.6f,alpha);
 }else if(s.kind==Kind::Stitch){
  triangle(cx-radius,cy-.45f,cx+radius,cy+.15f,cx+radius,cy+.85f,alpha);
  triangle(cx-radius,cy-.45f,cx+radius,cy+.85f,cx-radius,cy+.25f,alpha);
 }else if(s.kind==Kind::Static || s.kind==Kind::Mecha || s.kind==Kind::Arcade){
  const float w=s.kind==Kind::Static?radius:radius*.45f,h=s.kind==Kind::Static?.35f:radius;
  triangle(cx-w,cy-h,cx+w,cy-h,cx+w,cy+h,alpha);triangle(cx-w,cy-h,cx+w,cy+h,cx-w,cy+h,alpha);
 }else{
  const int points=(s.kind==Kind::Sakura||s.kind==Kind::Velvet)?10:(s.kind==Kind::Lofi?6:(s.kind==Kind::Crimson?4:8));
  const bool sparkle=s.kind==Kind::Eclipse || s.kind==Kind::Velvet || s.kind==Kind::Footlights;
  const float rotation=s.kind==Kind::Sakura?s.time*.45f+seed:0.f;
  for(int n=0;n<points;++n){
   const float a=float(n)*6.283185307f/float(points)+rotation,b=float(n+1)*6.283185307f/float(points)+rotation;
   const float r0=sparkle?(n%2==0?radius:radius*.22f):radius;
   const float r1=sparkle?(n%2==0?radius*.22f:radius):radius;
   const float squash=s.kind==Kind::Crimson?1.4f:(s.kind==Kind::Sakura?.55f:1.f);
   triangle(cx,cy,cx+std::cos(a)*r0*.75f,cy+std::sin(a)*r0*squash,cx+std::cos(b)*r1*.75f,cy+std::sin(b)*r1*squash,alpha);
  }
 }
 ++mesh.particles;
}

constexpr int Columns=6,Rows=4;
constexpr int MaxQuadsPerGlyph=Columns*Rows*2; // synthetic bold has two fills
}
