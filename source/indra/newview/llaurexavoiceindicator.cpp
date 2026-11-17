#include "llviewerprecompiledheaders.h"
#include "llaurexavoiceindicator.h"
#include "llaurexavoiceindicatorpolicy.h"
#include "llaurexathemepalette.h"
#include "llviewercontrol.h"
#include "llpanel.h"
#include "llfontgl.h"
#include "llrender2dutils.h"
F32 AurexaVoiceIndicator::scale(bool self){static LLCachedControl<F32> own(gSavedPerAccountSettings,"AurexaVoiceSelfScale",1.f),others(gSavedPerAccountSettings,"AurexaVoiceOthersScale",1.f);return F32(AurexaVoiceIndicatorPolicy::scale(self,own,others));}
namespace {
class VoiceScalePreview final:public LLPanel {
public:
 // XUI keys widget names by the exact Params type. Inheriting LLPanel::Params
 // would bind "panel" and this preview to one key and crash during startup.
 struct Params:public LLInitParam::Block<Params,LLPanel::Params> {};
 explicit VoiceScalePreview(const Params& p):LLPanel(p){}
 void draw() override{
  LLPanel::draw();const auto& p=AurexaThemePalette::current();auto* font=LLFontGL::getFontSansSerifSmall();
  for(int i=0;i<2;++i){const F32 scale=AurexaVoiceIndicator::scale(i==0),x=F32(getRect().getWidth())*(i==0?.25f:.75f),y=76;
   gGL.color4fv(p.frame.mV);gl_circle_2d(x,y,scale*13,24,true);gGL.color4fv(p.accent.mV);gl_circle_2d(x,y,scale*10,24,true);
   font->renderUTF8(std::string(i==0?"Your avatar  ":"Other people  ")+llformat("%.0f%%",scale*100),0,x,18.f,p.text,LLFontGL::HCENTER,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
  }
 }
};
LLDefaultChildRegistry::Register<VoiceScalePreview> preview("aurexa_voice_scale_preview");
}
