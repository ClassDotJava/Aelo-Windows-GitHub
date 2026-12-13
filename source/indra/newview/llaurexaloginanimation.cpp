/** Cached original vector layers over the collection's own poster artwork. */
#include "llviewerprecompiledheaders.h"
#include "llaurexaloginanimation.h"
#include "llaurexaloginanimationpolicy.h"
#include "llaurexathemepalette.h"
#include "llaurexaglass.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llrender2dutils.h"
#include "lluiimage.h"
#include <array>
namespace {
AurexaLoginAnimationPolicy::Clock animationClock;F32 elapsed=0;int rate=15;
struct Vertex{F32 x,y;LLColor4 color;};std::array<Vertex,3072> vertices;size_t count=0;
F32 previous=-1,posterStart=0.f;S32 oldWidth=0,oldHeight=0;std::string oldStyle,posterName;LLUIImagePtr poster;
bool safeAlias(const std::string& name){return !name.empty()&&name.size()<=96&&name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==std::string::npos;}
void tri(F32 x,F32 y,F32 xx,F32 yy,F32 xxx,F32 yyy,const LLColor4& color){if(count+3>vertices.size())return;vertices[count++]={x,y,color};vertices[count++]={xx,yy,color};vertices[count++]={xxx,yyy,color};}
void diamond(F32 x,F32 y,F32 r,const LLColor4& c){tri(x-r,y,x,y+r,x+r,y,c);tri(x-r,y,x+r,y,x,y-r,c);}
void ring(F32 x,F32 y,F32 radius,F32 width,const LLColor4& color){for(int i=0;i<24;++i){const F32 a=F_TWO_PI*i/24,b=F_TWO_PI*(i+1)/24;const F32 ax=std::cos(a),ay=std::sin(a),bx=std::cos(b),by=std::sin(b);tri(x+ax*radius,y+ay*radius,x+bx*radius,y+by*radius,x+ax*(radius-width),y+ay*(radius-width),color);tri(x+bx*radius,y+by*radius,x+bx*(radius-width),y+by*(radius-width),x+ax*(radius-width),y+ay*(radius-width),color);}}
}
bool AurexaLoginAnimation::enabled(){return gSavedSettings.getBOOL("AurexaLoginAnimate")&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&!gSavedSettings.getBOOL("AurexaLoginLowPower")&&gSavedSettings.getU32("RenderQualityPerformance")>1&&gSavedSettings.getBOOL("AurexaPremiumMotion");}
void AurexaLoginAnimation::update(){const auto settings=AurexaThemePalette::login();rate=llclamp(settings["max_fps"].isInteger()?settings["max_fps"].asInteger():15,1,15);elapsed=F32(animationClock.update(LLFrameTimer::getElapsedSeconds(),gFocusMgr.getAppHasFocus()&&gViewerWindow&&gViewerWindow->getActive(),enabled(),rate));}
F32 AurexaLoginAnimation::time(){return elapsed;}
LLRect AurexaLoginAnimation::logo(const LLRect& rect){LLRect result=rect;if(enabled()&&AurexaThemePalette::key()!="contact_sheet"){const S32 grow=ll_round(F32(rect.getWidth())*.02f*(.5f+.5f*std::sin(elapsed*1.3f)));result.stretch(grow);}return result;}
LLSD AurexaLoginAnimation::audio(){
 if(AurexaThemePalette::key()=="koi_garden"&&!gSavedSettings.getBOOL("AeloKoiGardenSounds"))return LLSD();
 const auto key=AurexaThemePalette::key();const auto value=AurexaThemePalette::login()["audio"];if(key.empty()||key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=std::string::npos||value["asset"].asString()!="aurexa_audio/login_"+key+".wav"||!LLUUID::validate(value["uuid"].asString()))return LLSD();return value;
}
bool AurexaLoginAnimation::draw(const LLRect& rect){
 const auto settings=AurexaThemePalette::login();if(!settings.isMap()||rect.getWidth()<1||rect.getHeight()<1)return false;
 const auto& palette=AurexaThemePalette::current();const auto alias=settings["poster"].asString();
 if(posterName!=alias){posterName=alias;posterStart=elapsed;poster=safeAlias(alias)?LLUI::getUIImage(alias):LLUIImagePtr();}
 if(!poster)poster=AurexaGlass::loginImage("Backdrop");
 const S32 width=rect.getWidth(),height=rect.getHeight();const bool motion=enabled();
 gl_rect_2d(rect,palette.surface);
 const auto style=AurexaThemePalette::key();
 if(poster&&AeloNativePremium::backdrop(style,poster->getImage(),poster->getClipRegion(),
     F32(poster->getWidth())/F32(llmax(1,poster->getHeight())),rect,1.f,motion))
 {
  if(motion)drawMotif(rect);
  return true;
 }
 if(style=="contact_sheet"){
  if(poster){
   const F32 aspect=F32(poster->getWidth())/llmax(1,poster->getHeight());
   const S32 h=ll_round(llmax(F32(width)/aspect,F32(height))),w=ll_round(h*aspect);
   const S32 x=(width-w)/2,y=(height-h)/2;
   poster->draw(x,y,w,h,LLColor4::white);
   const F32 proofAge=elapsed-posterStart;
   if(motion&&proofAge<1.35f){
    const LLRect proof(llclamp(x+ll_round(.317f*w),0,width),llclamp(y+ll_round(.974f*h),0,height),
                       llclamp(x+ll_round(.572f*w),0,width),llclamp(y+ll_round(.466f*h),0,height));
    if(proof.getWidth()>0&&proof.getHeight()>0){
     const F32 focus=llclamp(1.f-proofAge/1.35f,0.f,1.f);
     gl_rect_2d(proof,palette.surface%(focus*.42f));
     AeloContactSheet::frame(proof,focus);
    }
   }
  }
  return true;
 }
 if(poster){const F32 aspect=F32(poster->getWidth())/llmax(1,poster->getHeight());const F32 scale=llmax(F32(width)/aspect,F32(height))*(motion?1.04f:1.f);const S32 w=ll_round(scale*aspect),h=ll_round(scale);const S32 x=(width-w)/2+(motion?ll_round(width*.009f*std::sin(elapsed*.18f)):0),y=(height-h)/2+(motion?ll_round(height*.009f*std::cos(elapsed*.15f)):0);poster->draw(x,y,w,h,LLColor4::white);}
 if(motion)drawMotif(rect);
 return true;
}
void AurexaLoginAnimation::drawMotif(const LLRect& rect){
 const auto& palette=AurexaThemePalette::current();
 const auto style=AurexaThemePalette::key();
 if(AeloNativePremium::scene(style,rect,.72f,AeloNativePremium::artwork.motion?
     F32(std::fmod(LLFrameTimer::getElapsedSeconds(),120.)):0.f))return;
 if(const auto scene=AeloPremiumScenes::style(style);scene!=AeloPremiumScenes::Style::None){
  AeloPremiumScenes::home(rect,scene,.88f,AeloPremiumScenes::motionTime()>0.f?elapsed:0.f);
  return;
 }
 const S32 width=rect.getWidth(),height=rect.getHeight();
 if(previous!=elapsed||oldWidth!=width||oldHeight!=height||oldStyle!=style){
  previous=elapsed;oldWidth=width;oldHeight=height;oldStyle=style;count=0;
  const F32 w=F32(width),h=F32(height);const auto accent=palette.accent;
  // Every collection retains its own poster, palette and distinct choreography.
  for(int i=0;i<18;++i){const F32 seed=F32(i)*2.399963f,pace=.12f+F32(i%5)*.03f,x=w*(.04f+.48f*F32(std::fmod(i*.618033+elapsed*.008,1.))),y=h*(.08f+.84f*F32(std::fmod(i*.381966+elapsed*pace*.02,1.))),r=3.f+F32(i%4)*2.f;const LLColor4 c=accent%(.10f+.12f*F32(.5+.5*std::sin(elapsed*.7+seed)));
   if(style=="gothic_eclipse"||style=="moonveil"){const F32 flap=4.f+3.f*std::sin(elapsed*2.f+seed);tri(x-r*2,y+flap,x,y,x-r,y-r,c);tri(x+r*2,y+flap,x+r,y-r,x,y,c);}
   else if(style=="seaside_reverie")ring(x,y,r*1.6f,1.2f,c);
   else if(style=="mecha_pulse"){tri(x,y,x+36,y,x+36,y+2,c);tri(x,y,x+36,y+2,x,y+2,c);tri(x+34,y,x+36,y+28,x+34,y+28,c);diamond(x+35,y+28,3,c);}
   else if(style=="cozy_breeze"||style=="sakura_daydream"){tri(x-r,y,x+r,y+4,x,y+r*2,c);tri(x-r,y,x,y-r*2,x+r,y+4,c);}
   else if(style=="velvet_senpai"){tri(x-r,y+r,x,y,x+r,y+r,c);tri(x-r,y+r,x+r,y+r,x,y-r,c);}
   else if(style=="static_hearts"){const F32 shift=std::sin(elapsed*3+seed)>0?0.f:8.f;diamond(x+shift,y,r,c);}
   else if(style=="dreem"){diamond(x,y,r*.65f,c);tri(x-r*2,y,x+r*2,y,x,y+1,c);}
   else if(style=="crimson_court"){diamond(x,y,r*.6f,c);diamond(x,y+8,r*.25f,accent%.12f);}
   else if(style=="glasshouse")
   {
    const F32 dropX = w * (.12f + .78f * std::fmod(F32(i) * .618034f, 1.f));
    const F32 dropY = h * (1.f - std::fmod(F32(i) * .19f + elapsed * .16f, 1.f));
    tri(dropX, dropY, dropX + 1.f, dropY, dropX + 1.f, dropY + 12.f + r, LLColor4(.61f,.83f,.72f,.18f));
   }
   else if(style=="contact_sheet"){const F32 a=.07f*w+.43f*w*std::fmod(i*.13f+elapsed*.025f,1.f);const F32 b=.23f*h+(i%6)*.031f*h;tri(a,b,a+8,b,a+8,b+3,c);tri(a,b,a+8,b+3,a,b+3,c);}
   else if(style=="lofi_afterhours"){ring(x,y,r*1.25f,1.f,c);tri(x,y,x+r*3.f,y,x,y+1.f,c);}
   else diamond(x,y,r*.35f,c);
  }
  if(style=="moonveil")ring(w*.28f,h*.57f,llmin(w,h)*.23f,1.f,palette.accent%.08f);
 }
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.begin(LLRender::TRIANGLES);for(size_t i=0;i<count;++i){gGL.color4fv(vertices[i].color.mV);gGL.vertex2f(vertices[i].x,vertices[i].y);}gGL.end();
}
