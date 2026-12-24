/** Aelo premium ornaments. Native, bounded UI effects. LGPL-2.1-only. */
#pragma once
#include "llui.h"
#include "llaelopremiumatelier.h"
#include "llaeloappearance.h"
#include "llaelomeridianpalette.h"
#include "llaelopremiumreference.h"
#include "llaurexaatelier.h"
#include "lllocalcliprect.h"
#include "lluiimage.h"
#include "llrender2dutils.h"
#include <cmath>
#include <string>
namespace AurexaPremium {
inline bool geometric(const std::string& s){return s=="isoline"||s=="isoline_dark"||s=="meridian"||s=="sidekick"||s=="trace"||s=="rift"||s=="wildcard"||s=="graffiti"||s=="switchboard"||s=="papercraft"||s=="ghostlight"||s=="typeset"||s=="drift"||s=="chroma"||s=="frequency"||s=="mono"||s=="murmur"||s=="thorn"||s=="vesper"||s=="seam"||s=="void"||s=="paradox";}
inline bool light(const std::string& s){
 if(const auto* profile=AeloAtelier::find(s))return profile->light;
 if(s=="meridian")return AeloNativePremium::Meridian::palette().light;
 if(s=="papercraft")return true;
 if(s=="wildcard")return !AeloAppearance::wildCardDark;
 if(s=="typeset")return AeloAppearance::typesetPaper;
 if(geometric(s))return s=="isoline"||s=="sidekick"||s=="drift"||s=="paradox";
 if(const auto* p=AeloReference::find(s)){
  // Determine the reading surface from the painted paper and its ink. A
  // material can use its own dark ink (e.g. jade) on a light window.
  constexpr auto brightness=[](U32 rgb){
   return 299u*((rgb>>16)&255u)+587u*((rgb>>8)&255u)+114u*(rgb&255u);
  };
  return brightness(p->body)>brightness(p->ink);
 }
 return s=="sample_room" || s=="pixel_blush" || s=="contact_sheet" || s=="kitty_hotline" || AeloCoastal::supported(s) || s=="sakura_daydream" || s=="seaside_reverie" || s=="macos";
}
inline LLColor4 accent(const std::string& s){
 if(s=="murmur")return AeloAppearance::rgb(0xE85A40);
 if(s=="thorn")return AeloAppearance::rgb(0xEC4A4D);
 if(s=="vesper")return AeloAppearance::rgb(0xBDAFD8);
 if(s=="seam")return AeloAppearance::rgb(0xDE6060);
 if(s=="void")return AeloAppearance::rgb(0xB49AFF);
 if(s=="paradox")return AeloAppearance::rgb(0x6A4FD0);
 if(s=="mono")return AeloAppearance::rgb(0xECEDFF);
 if(s=="frequency")return AeloAppearance::rgb(0x61E6FF);
 if(s=="chroma")return AeloAppearance::chromaAccent();
 if(s=="trace")return AeloAppearance::traceSignal(AeloAppearance::traceSignalIndex);
 if(s=="sidekick")return AeloAppearance::rgb(0x174EA9);
 if(s=="meridian")return AeloNativePremium::Meridian::palette().accent;
 if(const auto* theme=AeloAppearance::findTheme(AeloAppearance::collectionThemes,s))
  return AeloAppearance::rgb(light(s)?theme->lightAccent:theme->darkAccent);
 if(s=="roleplay_survival")return AurexaRPStyle::accentColor;
 if(s=="glasshouse")return AeloGlasshouse::brass();
 if(const auto style=AeloPremiumScenes::style(s); style!=AeloPremiumScenes::Style::None)return AeloPremiumScenes::materials(style).accent;
 if(s=="contact_sheet")return AeloContactSheet::accent();
 if(s=="moonveil")return AeloMoonveil::accent();
 if(AeloCoastal::supported(s))return AeloCoastal::accent(s);
 if(s=="macos")return LLColor4(.12f,.38f,.76f,1.f);
 if(s=="crimson_court")return LLColor4(.90f,.72f,.53f,1.f);
 if(s=="lofi_afterhours")return LLColor4(.90f,.72f,.52f,1.f);
 if(s=="sakura_daydream")return LLColor4(.65f,.31f,.47f,1.f);
 if(s=="velvet_senpai")return LLColor4(1.f,.68f,.81f,1.f);
 if(s=="static_hearts")return LLColor4(.76f,.91f,.52f,1.f);
 if(s=="seaside_reverie")return LLColor4(.22f,.49f,.54f,1.f);
 if(s=="mecha_pulse")return LLColor4(.42f,.90f,.87f,1.f);
 return LLColor4(.75f,.70f,.94f,1.f);
}
inline LLColor4 ink(const std::string& s){
 if(s=="sidekick")return AeloAppearance::rgb(0x14263E);
 if(s=="meridian")return AeloNativePremium::Meridian::palette().ink;
 if(const auto* theme=AeloAppearance::findTheme(AeloAppearance::collectionThemes,s))
  return AeloAppearance::rgb(light(s)?theme->lightInk:theme->darkInk);
 if(s=="roleplay_survival")return AurexaRPStyle::inkColor;
 if(s=="glasshouse")return AeloGlasshouse::ink();
 if(const auto style=AeloPremiumScenes::style(s); style!=AeloPremiumScenes::Style::None)return AeloPremiumScenes::materials(style).ink;
 if(s=="contact_sheet")return AeloContactSheet::ink();
 if(s=="moonveil")return AeloMoonveil::ink();
 return light(s)?LLColor4(.10f,.10f,.16f,1.f):LLColor4(.97f,.96f,1.f,1.f);
}
inline LLColor4 textInk(const std::string& s,F32 age,F32 strength,bool motion){
 LLColor4 color=ink(s);
 if(geometric(s))return color;
 if(s=="moonveil"&&motion){const F32 pulse=.5f+.5f*std::sin(age*1.6f);for(S32 i=0;i<3;++i)color.mV[i]=.90f+.08f*pulse*llclamp(strength,0.f,1.f);return color;}
 if(AeloCoastal::supported(s))return color;
 if(!motion || age<0.f || age>=6.f)return color;
 const F32 pace=s=="lofi_afterhours"||s=="deep_current"?2.f:s=="mecha_pulse"?7.f:s=="velvet_hour"?2.8f:4.f;
 const F32 wave=(.5f+.5f*std::sin(age*pace))*(1.f-age/6.f)*llclamp(strength,0.f,1.f);
 const LLColor4 tint=accent(s);
 for(S32 i=0;i<3;++i)color.mV[i]+=(tint.mV[i]-color.mV[i])*wave*(light(s)?.3f:.65f);
 return color;
}
// Decorations occupy a reserved gutter, not the text. No per-frame allocation,
// randomness or asset requests; the UI image cache owns these local sprites.
inline void ornament(const std::string& s,const LLRect& rect,F32 age,F32 intensity,bool motion,F32 alpha=1.f){
 if(geometric(s))return;
 if(s=="roleplay_survival"){AurexaRPStyle::edge(rect,age,motion,alpha*intensity);return;}
 if(s=="contact_sheet"){if(age>=0.f&&age<2.f)AeloContactSheet::proofMark(rect,age,motion,alpha*intensity);return;}
 if(s=="moonveil"){AeloMoonveil::edge(rect,age,motion,alpha*intensity);return;}
 if(AeloCoastal::supported(s)){AeloCoastal::edge(s,rect,age,motion && age>=0.f && age<6.f,alpha*intensity);return;}
 if(s.empty() || s=="macos" || rect.getWidth()<24 || rect.getHeight()<20)return;
 LLUIImagePtr sprite=LLUI::getUIImage("AurexaEffect69_"+s);if(!sprite)return;
 const bool live=motion && age>=0.f && age<6.f;
 const F32 t=live?age:0.f;
 const S32 count=live?4:1;
 const F32 fade=live?llmin(1.f,(6.f-age)*.7f):.5f;
 for(S32 i=0;i<count;++i){
  const F32 phase=t*(s=="lofi_afterhours"?.45f:s=="mecha_pulse"?1.5f:.8f)+F32(i)*1.57f;
  S32 x=rect.mRight-12,y=rect.mBottom+12;
  if(live){
   const F32 travel=F32(llmax(1,rect.getHeight()-26));
   const F32 cycle=std::fmod(t*.24f+F32(i)*.23f,1.f);
   y=rect.mBottom+13+ll_round(travel*(s=="sakura_daydream"||s=="crimson_court"?1.f-cycle:cycle));
   x+=ll_round(std::sin(phase)*3.f);
   if(s=="static_hearts" || s=="mecha_pulse")x=rect.mRight-12+(int(t*8.f+F32(i))%3-1)*2;
  }
  const S32 half=s=="mecha_pulse"?6:5;
  sprite->draw(LLRect(x-half,y+half,x+half,y-half),accent(s) % (alpha*llclamp(intensity,0.f,1.f)*fade));
 }
 // Theme-specific edge sweep never crosses the letters.
 if(live){
  const F32 phase=std::fmod(t*(s=="mecha_pulse"?.55f:.28f),1.f);
  const S32 x=rect.mLeft+12+ll_round(F32(llmax(1,rect.getWidth()-48))*phase);
  const S32 w=s=="static_hearts"?8:18;
  gl_rect_2d(LLRect(x,rect.mBottom+3,llmin(rect.mRight-12,x+w),rect.mBottom+2),accent(s)%(alpha*intensity*fade*.8f));
 }
}
// 0.73 native theme identities. Fixed buffers; no off-screen blur passes.
inline F32 cycle(F32 t){return t-std::floor(t);}
inline LLColor4 surface(const std::string& s,bool raised=false){
 if(s=="murmur")return AeloAppearance::rgb(raised?0x222223:0x111112);
 if(s=="thorn")return AeloAppearance::rgb(raised?0x1D1A1B:0x0B0A0B);
 if(s=="vesper")return AeloAppearance::rgb(raised?0x1E1B23:0x0C0B0F);
 if(s=="seam")return AeloAppearance::rgb(raised?0x211E1F:0x0D0C0D);
 if(s=="void")return AeloAppearance::rgb(raised?0x17102A:0x07040F);
 if(s=="paradox")return AeloAppearance::rgb(raised?0xFFFFFF:0xF7F4FE);
 if(s=="mono")return AeloAppearance::monoSurface(raised);
 if(s=="frequency")return AeloAppearance::rgb(raised?0x232A35:0x10141C);
 if(s=="chroma")return AeloAppearance::chromaSurface(raised);
 if(s=="drift" && raised)return AeloAppearance::rgb(0xFFFFFF);
 if(s=="typeset" && raised)return AeloAppearance::rgb(light(s)?0xFCFBF6:0x1E1E1D);
 if(s=="trace")return AeloAppearance::traceSurface(raised);
 if(s=="sidekick")return AeloAppearance::rgb(raised ? 0xFFFFFF : 0xF5F8FC);
 if(s=="meridian"){const auto& p=AeloNativePremium::Meridian::palette();return raised?p.raised:p.face;}
 if(const auto* theme=AeloAppearance::findTheme(AeloAppearance::collectionThemes,s)){
  const auto base=AeloAppearance::rgb(light(s)?theme->light:theme->dark);
  return raised?AurexaProfileDraw::mix(base,ink(s),.045f):base;
 }
 if(s=="roleplay_survival")return raised?AurexaRPStyle::raisedColor:AurexaRPStyle::surfaceColor;
 if(s=="glasshouse")return AeloGlasshouse::surface(raised);
 if(const auto style=AeloPremiumScenes::style(s); style!=AeloPremiumScenes::Style::None){
  const auto m=AeloPremiumScenes::materials(style);
  return raised?m.raised:m.surface;
 }
 if(s=="contact_sheet")return AeloContactSheet::surface(raised);
 if(s=="moonveil")return AeloMoonveil::surface(raised);
 if(AeloCoastal::supported(s))return AeloCoastal::surface(s,raised);
 if(s=="macos")return raised?LLColor4(.86f,.95f,1.f,1.f):LLColor4(.80f,.91f,.96f,.96f);
 if(s=="crimson_court")return raised?LLColor4(.27f,.09f,.14f,1.f):LLColor4(.105f,.045f,.07f,1.f);
 if(s=="gothic_eclipse")return raised?LLColor4(.16f,.14f,.25f,1.f):LLColor4(.065f,.065f,.115f,1.f);
 if(s=="lofi_afterhours")return raised?LLColor4(.28f,.22f,.18f,1.f):LLColor4(.13f,.105f,.09f,1.f);
 if(s=="sakura_daydream")return raised?LLColor4(.98f,.86f,.90f,1.f):LLColor4(.99f,.95f,.94f,1.f);
 if(s=="velvet_senpai")return raised?LLColor4(.29f,.15f,.28f,1.f):LLColor4(.13f,.075f,.16f,1.f);
 if(s=="static_hearts")return raised?LLColor4(.16f,.19f,.16f,1.f):LLColor4(.065f,.075f,.065f,1.f);
 if(s=="seaside_reverie")return raised?LLColor4(.79f,.93f,.91f,1.f):LLColor4(.93f,.98f,.96f,1.f);
 return raised?LLColor4(.055f,.18f,.22f,1.f):LLColor4(.025f,.065f,.09f,1.f);
}
struct Point {S32 x,y;};
inline void line(S32 x,S32 y,S32 u,S32 v,const LLColor4& c){gl_line_2d(x,y,u,v,c);}
inline void ring(S32 x,S32 y,S32 radius,const LLColor4& c){
 for(S32 j=0;j<24;++j){const F32 a=F32(j)*.2617993878f,b=a+.2617993878f;
 line(x+ll_round(F32(radius)*std::cos(a)),y+ll_round(F32(radius)*std::sin(a)),x+ll_round(F32(radius)*std::cos(b)),y+ll_round(F32(radius)*std::sin(b)),c);}
}
inline void silhouette(const std::string& s,const LLRect& b,const LLColor4& c,bool fill,bool dock=false){
 if(s=="roleplay_survival"){AurexaMacOS::rounded(b,6.f,c,fill);return;}
 if(s=="contact_sheet"){gl_rect_2d(b,c,fill);return;}
 if(s=="moonveil"){AeloMoonveil::roundBox(b,dock?18.f:22.f,c,fill);return;}
 if(AeloCoastal::supported(s)){AeloCoastal::shape(s,b,c,fill,dock);return;}
 if(s=="macos"){AurexaMacOS::rounded(b,dock?12.f:8.f,c,fill);return;}
 if(b.getWidth()<4||b.getHeight()<4)return;
 Point p[32];S32 n=0;const S32 l=b.mLeft,r=b.mRight,t=b.mTop,d=b.mBottom;
 const S32 k=llmin(10,llmin(b.getWidth(),b.getHeight())/3),cx=(l+r)/2,cy=(t+d)/2;
 if(dock && s=="lofi_afterhours"){
  for(S32 i=0;i<32;++i){const F32 a=F32(i)*.1963495408f;p[n++]={cx+ll_round(F32(b.getWidth())*.5f*std::cos(a)),cy+ll_round(F32(b.getHeight())*.5f*std::sin(a))};}
 }else if(dock && s=="gothic_eclipse"){
  p[n++]={l+k,t};p[n++]={r-k,t};p[n++]={r,t-k};p[n++]={r,d+k};p[n++]={cx,d};p[n++]={l,d+k};p[n++]={l,t-k};
 }else if(s=="gothic_eclipse"){
  p[n++]={l,t-k};p[n++]={l+k,t};p[n++]={r-k,t};p[n++]={r,t-k};p[n++]={r,d+3};p[n++]={r-3,d};p[n++]={l+3,d};p[n++]={l,d+3};
 }else if(s=="mecha_pulse"){
  p[n++]={l,t};p[n++]={r-k*2,t};p[n++]={r,t-k};p[n++]={r,d};p[n++]={l+k*2,d};p[n++]={l,d+k};
 }else if(s=="static_hearts"){
  p[n++]={l+4,t};p[n++]={r,t};p[n++]={r-4,d};p[n++]={l,d};
 }else if(s=="crimson_court"){
  p[n++]={l+k,t};p[n++]={r-k,t};p[n++]={r,t-k};p[n++]={r,d+k};p[n++]={r-k,d};p[n++]={l+k,d};p[n++]={l,d+k};p[n++]={l,t-k};
 }else{
  for(S32 corner=0;corner<4;++corner){
   S32 radius=s=="lofi_afterhours"?3:s=="velvet_senpai"?llmin(18,b.getHeight()/2):s=="seaside_reverie"?llmin(22,b.getHeight()/2):((corner==0||corner==2)?llmin(16,b.getHeight()/2):4);
   radius=llmin(radius,b.getWidth()/2);
   const F32 x=F32(corner<2?r-radius:l+radius),y=F32(corner==0||corner==3?t-radius:d+radius);
   for(S32 j=0;j<=5;++j){const F32 a=(F32(corner)*90.f+F32(j)*18.f)*.0174532925f;
    p[n++]={ll_round(x+F32(radius)*std::sin(a)),ll_round(y+F32(radius)*std::cos(a))};}
  }
 }
 for(S32 i=0;i<n;++i){const auto& a=p[i];const auto& z=p[(i+1)%n];
  if(fill)gl_triangle_2d(cx,cy,a.x,a.y,z.x,z.y,c,true);else line(a.x,a.y,z.x,z.y,c);}
}
inline void panel(const std::string& s,const LLRect& box,F32 alpha,bool card=false){
 if(s=="roleplay_survival"){AurexaRPStyle::pane(box,alpha,card);return;}
 if(s=="glasshouse"){AeloGlasshouse::pane(box,alpha,card);return;}
 if(const auto style=AeloPremiumScenes::style(s); style!=AeloPremiumScenes::Style::None){
  AeloPremiumScenes::pane(box,style,alpha);return;
 }
 if(s=="contact_sheet"){AeloContactSheet::pane(box,alpha,card);return;}
 if(s=="moonveil"){AeloMoonveil::pane(box,alpha,card);return;}
 if(AeloCoastal::supported(s)){AeloCoastal::pane(s,box,alpha,card);return;}
 if(s=="macos"){AurexaMacOS::pane(box,alpha,card);return;}
 LLRect b=box;b.stretch(-2);silhouette(s,b,surface(s,card)%alpha,true);
 silhouette(s,b,accent(s)%(alpha*(card?.20f:.50f)),false);
 if(!card && b.getWidth()>=120 && b.getHeight()>=60 && AurexaAtelier::draw(s,"Frame",box,alpha))return;
 if(card||b.getWidth()<120||b.getHeight()<60)return;
 const auto c=accent(s)%(alpha*.45f);const S32 l=b.mLeft+8,r=b.mRight-8,t=b.mTop-5,d=b.mBottom+5;
 if(s=="crimson_court"){line(l,t,r,t,c);line(l,d,r,d,c);line(l+2,t-2,l+2,d+2,c%.4f);line(r-2,t-2,r-2,d+2,c%.4f);}
 else if(s=="gothic_eclipse"){for(S32 x:{l+12,r-12}){line(x-9,t-5,x,t,c);line(x,t,x+9,t-5,c);line(x-9,t-5,x-9,t-13,c);line(x+9,t-5,x+9,t-13,c);}}
 else if(s=="lofi_afterhours"){line(l,t,r,t,c);for(S32 x:{l,r})gl_rect_2d(LLRect(x-1,d+2,x+2,d-1),c);}
 else if(s=="sakura_daydream"){line(l,t,l+36,t,c);line(r-36,d,r,d,c);}
 else if(s=="velvet_senpai"){line(l+24,t,r-24,t,c);line(l+24,d,r-24,d,c);}
 else if(s=="static_hearts"){for(S32 i=0;i<7;++i)line(l+i*5,t,l+i*5+3,t-4,c);line(r-48,d,r,d,c);}
 else if(s=="seaside_reverie"){line(l+18,d,r-18,d,c);}
 else{line(l,t,l+42,t,c);line(l+42,t,l+48,t-4,c);line(r-48,d,r,d,c);for(S32 i=0;i<4;++i)line(r-i*5,t-2,r-i*5-2,t-5,c);}
}
inline void buttonSurface(const std::string& s,const LLRect& box,F32 alpha,bool selected,bool pressed,F32 hover,bool dock=false){
 if(s=="roleplay_survival"){AurexaRPStyle::button(box,alpha,selected,pressed,hover);return;}
 if(s=="glasshouse"){AeloGlasshouse::button(box,alpha,selected,pressed,hover);return;}
 if(const auto style=AeloPremiumScenes::style(s); style!=AeloPremiumScenes::Style::None){
  AeloPremiumScenes::button(box,style,alpha,selected,pressed,hover,dock);return;
 }
 if(s=="contact_sheet"){AeloContactSheet::button(box,alpha,selected,pressed,hover,dock);return;}
 if(s=="moonveil"){AeloMoonveil::button(box,alpha,selected,pressed,hover,dock);return;}
 if(AeloCoastal::supported(s)){AeloCoastal::button(s,box,alpha,selected,pressed,hover,dock);return;}
 if(s=="macos"){AurexaMacOS::button(box,alpha,selected,pressed,hover,dock);return;}
 LLRect b=box;b.stretch(-2);LLColor4 fill=surface(s,true);const auto tint=accent(s);
 const F32 mix=pressed?.22f:selected?.16f:hover*.09f;
 for(S32 i=0;i<3;++i)fill.mV[i]+=(tint.mV[i]-fill.mV[i])*mix;
 if(!AurexaAtelier::supported(s)){silhouette(s,b,fill%alpha,true,dock);silhouette(s,b,tint%(alpha*(selected?1.f:.4f+hover*.3f)),false,dock);}
 AurexaAtelier::draw(s,dock?"Tile":"Button",b,alpha*(pressed?.78f:selected?1.f:.90f+.10f*hover));
 if(selected){const S32 x=(b.mLeft+b.mRight)/2;gl_rect_2d(LLRect(x-6,b.mBottom+4,x+6,b.mBottom+2),tint%alpha);}
 if(dock&&s=="lofi_afterhours" && !AurexaAtelier::supported(s))ring((b.mLeft+b.mRight)/2,(b.mTop+b.mBottom)/2,llmin(b.getWidth(),b.getHeight())/2-4,tint%(alpha*.22f));
 if(s=="lofi_afterhours"&&!dock)line(b.mLeft+4,b.mBottom+2,b.mRight-4,b.mBottom+2,tint%(alpha*.3f));
}
// Animation travels along reserved edges, never over the label or icon center.
inline void buttonAccent(const std::string& s,const LLRect& box,F32 phase,bool motion,F32 alpha){
 if(geometric(s))return;
 if(s=="roleplay_survival"){AurexaRPStyle::edge(box,phase,motion,alpha);return;}
 if(s=="contact_sheet")return;
 if(s=="moonveil"){AeloMoonveil::controlMotion(box,phase,motion,alpha);return;}
 if(AeloCoastal::supported(s)){AeloCoastal::edge(s,box,phase,motion,alpha);return;}
 if(s=="macos" || box.getWidth()<24||box.getHeight()<20)return;
 const F32 t=motion?phase:0.f;const auto c=accent(s)%alpha;const S32 l=box.mLeft+7,r=box.mRight-7,y=box.mBottom+5;
 const F32 u=cycle(t*(s=="lofi_afterhours"?.07f:s=="mecha_pulse"?.2f:.11f));
 if(motion && s!="macos") {
  if(auto motif=LLUI::getUIImage("AurexaEffect69_"+s)) {
   const F32 drift=cycle(t*(s=="mecha_pulse"?.24f:s=="lofi_afterhours"?.07f:.12f));
   const S32 x=l+ll_round(F32(r-l)*drift),yy=box.mBottom+4;
   motif->draw(LLRect(x-3,yy+3,x+3,yy-3),c%(.35f+.45f*std::sin(drift*3.14159265f)));
  }
 }
 if(s=="gothic_eclipse"){
  const S32 x=l+ll_round(F32(r-l)*(.5f+.5f*std::sin(t*.7f)));line(x-3,y,x,y+2,c%.65f);line(x,y+2,x+3,y,c%.65f);line(l,box.mTop-5,l+8,box.mTop-5,c%.4f);
 }else if(s=="crimson_court"){
  const S32 x=l+ll_round(F32(r-l)*u);const F32 f=.3f+.4f*std::sin(u*3.14159265f);line(l,y,r,y,c%.22f);line(llmax(l,x-6),y,llmin(r,x+6),y,c%f);
 }else if(s=="lofi_afterhours"){
  for(S32 i=0;i<5;++i){const S32 h=1+ll_round(2.f*(.5f+.5f*std::sin(t*1.4f+F32(i))));gl_rect_2d(LLRect(l+i*4,y+h,l+i*4+2,y),c%.65f);}
 }else if(s=="sakura_daydream"){
  for(S32 i=0;i<2;++i){const F32 v=cycle(u+F32(i)*.5f);const S32 x=l+ll_round(F32(r-l)*v),yy=y+ll_round(std::sin(v*6.2831853f)*2.f);gl_triangle_2d(x-3,yy,x,yy+2,x+3,yy,c%(.65f*std::sin(v*3.14159265f)),true);}
 }else if(s=="velvet_senpai"){
  const S32 x=l+ll_round(F32(r-l)*(.5f+.5f*std::sin(t*.9f)));line(x-3,y+2,x,y-1,c%.7f);line(x,y-1,x+3,y+2,c%.7f);
 }else if(s=="static_hearts"){
  const S32 x=l+ll_round(F32(r-l)*u);for(S32 i=0;i<3;++i)line(llmax(l,x-i*4),y+i%2,llmin(r,x+2-i*4),y+i%2,c%.65f);
 }else if(s=="seaside_reverie"){
  for(S32 i=0;i<12;++i){const F32 a=F32(i)/12.f,b=F32(i+1)/12.f;line(l+ll_round(F32(r-l)*a),y+ll_round(2.f*std::sin(a*6.2831853f+t)),l+ll_round(F32(r-l)*b),y+ll_round(2.f*std::sin(b*6.2831853f+t)),c%.45f);}
 }else{
  for(S32 i=0;i<3;++i){const F32 v=cycle(u+F32(i)/3.f);const S32 x=l+ll_round(F32(r-l)*v);gl_rect_2d(LLRect(x,y+1,llmin(r,x+3),y-1),c%.8f);}
 }
}
inline void frame(const std::string& s,const LLRect& box,F32 seconds,bool motion,F32 alpha,bool compact=false,bool base=true){
 if(geometric(s))return;
 if(s=="roleplay_survival"){AurexaRPStyle::edge(box,seconds,motion,alpha);return;}
 if(s=="glasshouse"){
  if(base) AeloGlasshouse::foliage(box,alpha);
  return;
 }
 if(AeloPremiumScenes::style(s)!=AeloPremiumScenes::Style::None)return;
 if(s=="contact_sheet"){if(base)AeloContactSheet::frame(box,alpha);return;}
 if(s=="moonveil"){if(base)AeloMoonveil::frame(box,seconds,motion,alpha);else AeloMoonveil::edge(box,seconds,motion,alpha);return;}
 if(s=="macos"){if(base)AurexaMacOS::component("Frame",box,alpha);return;}
 if(box.getWidth()<20||box.getHeight()<20)return;
 LLRect b=box;b.stretch(-3);
 if(base && !AurexaAtelier::draw(s,"Frame",box,alpha)){silhouette(s,b,accent(s)%(alpha*.65f),false);if(s=="crimson_court"||s=="gothic_eclipse"){LLRect inner=b;inner.stretch(-3);silhouette(s,inner,accent(s)%(alpha*.22f),false);}}
 buttonAccent(s,LLRect(b.mLeft,b.mBottom+20,b.mRight,b.mBottom),seconds,motion,alpha);
 if(!compact&&s=="lofi_afterhours"){
  ring(b.mRight-10,b.mTop-10,5,accent(s)%(alpha*.65f));const F32 a=motion?seconds*.8f:0.f;
  line(b.mRight-10,b.mTop-10,b.mRight-10+ll_round(4.f*std::cos(a)),b.mTop-10+ll_round(4.f*std::sin(a)),accent(s)%alpha);}
}
inline void dockAccent(const std::string& s,const LLRect& box,F32 phase,bool motion,bool selected,F32 alpha){
 if(s=="contact_sheet"||s=="glasshouse"||AeloPremiumScenes::style(s)!=AeloPremiumScenes::Style::None)return;
 buttonAccent(s,box,phase,motion,alpha*.8f);if(selected){const S32 x=(box.mLeft+box.mRight)/2;line(x-5,box.mBottom+2,x+5,box.mBottom+2,accent(s)%alpha);}
}
inline void illustration(const std::string& s,const LLRect& box,F32 alpha){
 if(geometric(s))return;
 if(s=="roleplay_survival"||s=="moonveil"||s=="contact_sheet"||AeloPremiumScenes::style(s)!=AeloPremiumScenes::Style::None)return;
 if(AeloCoastal::supported(s))return; // Keep reading areas free of illustrations.
 const S32 height=llmin(112,box.getHeight()-12);if(height<24)return;
 const S32 width=height/2;
 if(auto art=LLUI::getUIImage("AurexaOrnament69_"+s))art->draw(LLRect(box.mRight-width-4,box.mTop-6,box.mRight-4,box.mTop-6-height),accent(s)%alpha);
}
inline void bubble(const std::string& s,const LLRect& box,F32 age,bool own,bool motion,F32 intensity,F32 alpha=1.f,
                   bool topCap=true,bool bottomCap=true){
 // Move joined edges outside the clip so the artwork meets flush. Keep
 // the animated accents within the original bounds of each message.
 constexpr S32 capOutset=24;
 LLRect frameBox=box;
 if(!topCap)frameBox.mTop+=capOutset;
 if(!bottomCap)frameBox.mBottom-=capOutset;
 const LLLocalClipRect clip(box);
 if(const auto scene=AeloPremiumScenes::style(s);scene!=AeloPremiumScenes::Style::None){
  AeloPremiumScenes::chatBubble(box,frameBox,scene,age,own,motion,intensity,alpha);return;
 }
 if(s=="contact_sheet"){
  AeloContactSheet::pane(frameBox,alpha,own);
  ornament(s,box,age,own?intensity:.55f,motion,alpha);
  return;
 }
 // Chat is a short reading surface, never a squashed window/profile frame.
 // Keep the pack's material and native detail in a reserved edge gutter.
 panel(s,frameBox,alpha,true);
 frame(s,box,age,own&&motion,alpha*.5f,true,false);
 if(box.getWidth()>40){
  const LLLocalClipRect gutter(LLRect(box.mRight-14,box.mTop,box.mRight,box.mBottom));
  ornament(s,box,age,own?intensity:.35f,own&&motion,alpha);
 }
}
}
