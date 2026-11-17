#include "llviewerprecompiledheaders.h"
#include "llaurexastickergrid.h"
#include "llaurexastickers.h"
#include "llaurexathemepalette.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
LLAurexaStickerGrid::LLAurexaStickerGrid():LLPanel(LLPanel::Params()){setName("sticker_thumbnail_grid");setFollowsAll();}
void LLAurexaStickerGrid::setRows(const LLSD& rows){mRows=rows;mScroll=0;}
S32 LLAurexaStickerGrid::index(S32 x,S32 y) const{const S32 cols=llmax(1,getRect().getWidth()/104);if(x<0||y<0||x>=getRect().getWidth()||y>=getRect().getHeight())return -1;const S32 i=(mScroll+(getRect().getHeight()-1-y)/124)*cols+x/104;return i<mRows.size()?i:-1;}
void LLAurexaStickerGrid::draw(){
 LLPanel::draw();LLLocalClipRect clip(getLocalRect());const auto& p=AurexaThemePalette::current();const S32 cols=llmax(1,getRect().getWidth()/104),visible=llmin(12,(getRect().getHeight()+123)/124);
 auto* font=LLFontGL::getFontSansSerifSmall();
 for(S32 row=0;row<visible;++row)for(S32 col=0;col<cols;++col){
  const S32 i=(mScroll+row)*cols+col;if(i>=mRows.size())break;const auto& entry=mRows[i];const S32 x=col*104,y=getRect().getHeight()-(row+1)*124;
  gl_rect_2d(x+3,y+120,x+101,y+4,p.frame);gl_rect_2d(x+5,y+118,x+99,y+6,p.surface);
  // The texture-fetch/decode workers cache atlas mipmaps. Only visible poster
  // cells are requested; scrolling never decodes an entire library on this thread.
  if(auto image=AurexaStickers::image(entry["id"].asString(),false,entry["variant"].asInteger()))image->draw(x+13,y+34,78,78,LLColor4::white%(entry["owned"].asBoolean()?1.f:.38f));
  font->renderUTF8(entry["name"].asString(),0,F32(x+8),F32(y+22),p.text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,88,nullptr,true);
  font->renderUTF8(entry["owned"].asBoolean()?"Owned":"Locked · Shop",0,F32(x+8),F32(y+9),p.muted,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,88,nullptr,true);
 }
 if(mRows.size()==0)font->renderUTF8("No stickers match these filters.",0,12.f,F32(getRect().getHeight()-28),p.muted,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
}
bool LLAurexaStickerGrid::handleMouseDown(S32 x,S32 y,MASK){const S32 i=index(x,y);if(i<0)return true;mPicked=mRows[i];if(picked)picked(mPicked);if(mPicked["owned"].asBoolean()){mDragging=true;gFocusMgr.setMouseCapture(this);AurexaStickers::preview(mPicked,this,x,y);}return true;}
bool LLAurexaStickerGrid::handleHover(S32 x,S32 y,MASK mask){if(mDragging){AurexaStickers::preview(mPicked,this,x,y);return true;}return LLPanel::handleHover(x,y,mask);}
bool LLAurexaStickerGrid::handleMouseUp(S32 x,S32 y,MASK){if(mDragging){AurexaStickers::preview(mPicked,this,x,y);AurexaStickers::dropPreview();mDragging=false;if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);}return true;}
bool LLAurexaStickerGrid::handleScrollWheel(S32,S32,S32 clicks){const S32 cols=llmax(1,getRect().getWidth()/104),visible=llmax(1,getRect().getHeight()/124),rows=(S32(mRows.size())+cols-1)/cols;mScroll=llclamp(mScroll+clicks,0,llmax(0,rows-visible));return true;}
void LLAurexaStickerGrid::onMouseCaptureLost(){mDragging=false;AurexaStickers::cancelPreview();}
