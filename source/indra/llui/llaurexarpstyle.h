/** Swappable local RP presentation; ordinary themes are untouched. LGPL-2.1-only. */
#pragma once
#include "llaurexamacos.h"
namespace AurexaRPStyle {
inline LLColor4 surfaceColor(.055f,.065f,.060f,1),raisedColor(.095f,.12f,.10f,1),accentColor(.65f,.79f,.52f,1),inkColor(.94f,.96f,.9f,1),mutedColor(.65f,.7f,.63f,1);
inline void pane(const LLRect& rect,F32 alpha,bool raised=false){LLRect b=rect;b.stretch(-2);AurexaMacOS::rounded(b,6.f,(raised?raisedColor:surfaceColor)%alpha,true);AurexaMacOS::rounded(b,6.f,accentColor%(alpha*.25f),false);if(b.getWidth()>180&&b.getHeight()>70)gl_line_2d(b.mLeft+12,b.mTop-7,b.mRight-12,b.mTop-7,accentColor%(alpha*.45f));}
inline void button(const LLRect& rect,F32 alpha,bool selected,bool pressed,F32 hover){LLRect b=rect;b.stretch(-2);LLColor4 fill=raisedColor;if(selected)for(int n=0;n<3;++n)fill.mV[n]+=.045f;for(int n=0;n<3;++n)fill.mV[n]=llclamp(fill.mV[n]+(pressed?-.04f:hover*.04f),0.f,1.f);AurexaMacOS::rounded(b,5.f,fill%alpha,true);AurexaMacOS::rounded(b,5.f,accentColor%(alpha*(selected?.9f:.4f)),false);}
inline void edge(const LLRect& rect,F32 time,bool motion,F32 alpha){if(rect.getWidth()<60)return;const F32 pulse=motion?.6f+.25f*std::sin(time*.9f):.75f;gl_line_2d(rect.mLeft+8,rect.mBottom+3,rect.mRight-8,rect.mBottom+3,accentColor%(alpha*pulse));}
inline void component(const std::string& part,const LLRect& rect,F32 alpha){if(part=="Cradle")pane(rect,alpha);else if(part=="Frame"){LLRect b=rect;b.stretch(-2);AurexaMacOS::rounded(b,6.f,accentColor%(alpha*.4f),false);}else button(rect,alpha,false,false,0.f);}
}
