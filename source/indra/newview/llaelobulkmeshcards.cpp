#include "llviewerprecompiledheaders.h"
#include "llaelobulkmeshcards.h"
#include "llaurexathemepalette.h"
#include "llfontgl.h"
#include "llrender2dutils.h"
#include "lllocalcliprect.h"
#include "llsdutil.h"
LLAeloMeshCards::LLAeloMeshCards():LLPanel(LLPanel::Params()){setName("mesh_preview_cards");setFollowsAll();}
bool LLAeloMeshCards::handleScrollWheel(S32,S32,S32 clicks){const S32 cols=llmax(1,getRect().getWidth()/206),rows=(S32(mRows.size())+cols-1)/cols;mScroll=llclamp(mScroll+clicks,0,llmax(0,rows-llmax(1,getRect().getHeight()/140)));return true;}
void LLAeloMeshCards::draw(){
 LLPanel::draw();LLLocalClipRect clip(getLocalRect());const auto& p=AurexaThemePalette::current();auto* font=LLFontGL::getFontSansSerifSmall();const int width=getRect().getWidth(),height=getRect().getHeight(),cols=llmax(1,width/206),cell=width/cols,first=mScroll*cols,visible=llmin(12,cols*((height+139)/140));
 for(S32 i=first;i<mRows.size()&&i<first+visible;++i){const auto& row=mRows[i];const int col=(i-first)%cols,line=(i-first)/cols,x=col*cell+4,y=height-(line+1)*140;
  gl_rect_2d(x,y+136,x+cell-8,y+4,p.frame);gl_rect_2d(x+2,y+134,x+cell-10,y+6,p.surface);
  const auto segments=row["preview"];if(segments.isArray()&&segments.size()>0){for(S32 n=0;n<segments.size()&&n<512;++n){const auto& edge=segments[n];gl_line_2d(x+12+ll_round(F32(edge[0].asReal())*70),y+47+ll_round(F32(edge[1].asReal())*70),x+12+ll_round(F32(edge[2].asReal())*70),y+47+ll_round(F32(edge[3].asReal())*70),p.accent);}}
  else{gGL.color4fv(p.accent.mV);gl_circle_2d(F32(x+47),F32(y+80),24,6,false);gl_line_2d(x+23,y+80,x+71,y+80,p.accent);}
  font->renderUTF8(row["name"].asString(),0,F32(x+10),F32(y+122),p.text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,180,nullptr,true);
  font->renderUTF8(row["state"].asString(),0,F32(x+92),F32(y+94),p.text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,100,nullptr,true);
  font->renderUTF8(row["fee"].asString(),0,F32(x+92),F32(y+71),p.muted,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,100,nullptr,true);
  font->renderUTF8(row["detail"].asString(),0,F32(x+10),F32(y+31),p.muted,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,180,nullptr,true);
  gl_rect_2d(x+10,y+20,x+192,y+12,p.frame);gl_rect_2d(x+10,y+20,x+10+ll_round(F32(row["progress"].asReal())*182),y+12,p.accent);
 }
}
