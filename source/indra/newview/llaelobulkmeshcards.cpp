#include "llviewerprecompiledheaders.h"
#include "llaelobulkmeshcards.h"
#include "llaurexathemepalette.h"
#include "llfontgl.h"
#include "llrender2dutils.h"
#include "lllocalcliprect.h"
#include "llsdutil.h"
namespace {
S32 cardHeight(S32 viewport){return llclamp(viewport,72,140);}
}
LLAeloMeshCards::LLAeloMeshCards():LLPanel(LLPanel::Params()){setName("mesh_preview_cards");setFollowsAll();}
void LLAeloMeshCards::rows(const LLSD& value){mRows=value;handleScrollWheel(0,0,0);}
bool LLAeloMeshCards::handleScrollWheel(S32,S32,S32 clicks){const S32 cols=llmax(1,getRect().getWidth()/206),rows=(S32(mRows.size())+cols-1)/cols,height=getRect().getHeight();mScroll=llclamp(mScroll+clicks,0,llmax(0,rows-llmax(1,height/cardHeight(height))));return true;}
bool LLAeloMeshCards::handleMouseUp(S32 x,S32 y,MASK){return pick(x,y,false);}
bool LLAeloMeshCards::handleDoubleClick(S32 x,S32 y,MASK){return pick(x,y,true);}
bool LLAeloMeshCards::pick(S32 x,S32 y,bool open)
{
 if(!mPick||!getLocalRect().pointInRect(x,y))return false;
 const S32 width=getRect().getWidth(),cols=llmax(1,width/206);
 const S32 cell=llmax(1,width/cols);
 const S32 height=getRect().getHeight(),rowHeight=cardHeight(height);
 const S32 fromTop=height-1-y;
 const S32 index=(mScroll+fromTop/rowHeight)*cols+llmin(cols-1,x/cell);
 if(index>=S32(mRows.size()))return false;
 const bool check=!open&&fromTop%rowHeight>=8&&fromTop%rowHeight<34&&x%cell>=cell-36;
 mPick(mRows[index]["id"].asUUID(),check,open);
 return true;
}
void LLAeloMeshCards::draw(){
 LLPanel::draw();LLLocalClipRect clip(getLocalRect());const auto& p=AurexaThemePalette::current();auto* font=LLFontGL::getFontSansSerifSmall();const int width=getRect().getWidth(),height=getRect().getHeight(),rowHeight=cardHeight(height),cols=llmax(1,width/206),cell=width/cols,first=mScroll*cols,visible=llmin(12,cols*((height+rowHeight-1)/rowHeight));
 for(S32 i=first;i<mRows.size()&&i<first+visible;++i){const auto& row=mRows[i];const int col=(i-first)%cols,line=(i-first)/cols,x=col*cell+4,y=height-(line+1)*rowHeight,top=y+rowHeight;
  gl_rect_2d(x,top-4,x+cell-8,y+4,row["selected"].asBoolean()?p.accent:p.frame);gl_rect_2d(x+2,top-6,x+cell-10,y+6,p.surface);
  gl_rect_2d(x+cell-35,top-10,x+cell-17,top-28,p.frame);
  if(row["checked"].asBoolean())gl_rect_2d(x+cell-32,top-13,x+cell-20,top-25,p.accent);
  const bool full=rowHeight>=138;
  const auto segments=row["preview"];
  if(full){
   if(segments.isArray()&&segments.size()>0){for(S32 n=0;n<segments.size()&&n<512;++n){const auto& edge=segments[n];gl_line_2d(x+12+ll_round(F32(edge[0].asReal())*70),y+47+ll_round(F32(edge[1].asReal())*70),x+12+ll_round(F32(edge[2].asReal())*70),y+47+ll_round(F32(edge[3].asReal())*70),p.accent);}}
   else{gGL.color4fv(p.accent.mV);gl_circle_2d(F32(x+47),F32(y+80),24,6,false);gl_line_2d(x+23,y+80,x+71,y+80,p.accent);}
  }
  font->renderUTF8(row["name"].asString(),0,F32(x+10),F32(top-18),p.text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,cell-54,nullptr,true);
  const auto state=full?row["state"].asString():row["state"].asString()+" · "+row["fee"].asString();
  font->renderUTF8(state,0,F32(x+(full?92:10)),F32(full?y+94:top-38),p.text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,cell-(full?106:23),nullptr,true);
  if(full)font->renderUTF8(row["fee"].asString(),0,F32(x+92),F32(y+71),p.muted,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,100,nullptr,true);
  if(rowHeight>=94)font->renderUTF8(row["detail"].asString(),0,F32(x+10),F32(y+31),p.muted,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,cell-23,nullptr,true);
  const S32 bar=llmax(1,cell-23);
  gl_rect_2d(x+10,y+20,x+10+bar,y+12,p.frame);gl_rect_2d(x+10,y+20,x+10+ll_round(F32(row["progress"].asReal())*bar),y+12,p.accent);
 }
}
