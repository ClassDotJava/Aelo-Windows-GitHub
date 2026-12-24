#include "llviewerprecompiledheaders.h"
#include "llaurexastickergrid.h"
#include "llaurexastickers.h"
#include "llaurexathemepalette.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "llui.h"
namespace
{
constexpr S32 rowHeight = 124, tileWidth = 104, gutter = 12;
struct StickerGrid
{
    S32 columns, maximum, cell;
    StickerGrid(const LLRect& box, S32 count)
    {
        // Share the gutter across the columns so the 416px library still fits four.
        columns = llmax(1, box.getWidth() / tileWidth);
        const S32 rows = (count + columns - 1) / columns;
        maximum = llmax(0, rows - llmax(1, box.getHeight() / rowHeight));
        cell = llclamp((box.getWidth() - (maximum ? gutter : 0)) / columns, 1, tileWidth);
    }
};
}

LLAurexaStickerGrid::LLAurexaStickerGrid():LLAeloScrollPanel(LLPanel::Params()){setName("sticker_thumbnail_grid");setFollowsAll();}
void LLAurexaStickerGrid::setRows(const LLSD& rows)
{
    if (isScrolling()) gFocusMgr.setMouseCapture(nullptr);
    clearScrollBars();
    mRows = rows;
    mScroll = 0;
}
S32 LLAurexaStickerGrid::index(S32 x,S32 y) const
{
    const StickerGrid grid(getRect(), S32(mRows.size()));
    if (!getLocalRect().pointInRect(x, y) || x >= grid.columns * grid.cell) return -1;
    const S32 row = (getRect().getHeight() - 1 - y) / rowHeight;
    const S32 i = (mScroll + row) * grid.columns + x / grid.cell;
    return i < S32(mRows.size()) ? i : -1;
}
void LLAurexaStickerGrid::draw(){
 LLPanel::draw();LLLocalClipRect clip(getLocalRect());const auto& p=AurexaThemePalette::current();
 clearScrollBars();
 const StickerGrid grid(getRect(), S32(mRows.size()));
 mScroll = llclamp(mScroll, 0, grid.maximum);
 const S32 visible = (getRect().getHeight() + rowHeight - 1) / rowHeight;
 const S32 labelWidth = llclamp(grid.cell - 13, 1, 88);
 S32 mx = 0, my = 0;
 LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
 const S32 preview = mDragging || isScrolling() ? -1 : index(mx, my);
 auto* font=LLFontGL::getFontSansSerifSmall();
 for(S32 row=0;row<visible;++row)for(S32 col=0;col<grid.columns;++col){
  const S32 i=(mScroll+row)*grid.columns+col;if(i>=mRows.size())break;const auto& entry=mRows[i];const S32 x=col*grid.cell,y=getRect().getHeight()-(row+1)*rowHeight;
  gl_rect_2d(x+3,y+120,x+grid.cell-3,y+4,p.frame);gl_rect_2d(x+5,y+118,x+grid.cell-5,y+6,p.surface);
  // Preview just the hovered design. The atlas sampler also handles reduced motion.
  if(auto image=AurexaStickers::image(entry["id"].asString(), i == preview, entry["variant"].asInteger()))
   image->draw(x+(grid.cell-78)/2,y+34,78,78,LLColor4::white%(entry["owned"].asBoolean()||i==preview?1.f:.38f));
  font->renderUTF8(entry["name"].asString(),0,F32(x+8),F32(y+22),p.text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,labelWidth,nullptr,true);
  font->renderUTF8(entry["owned"].asBoolean()?"Owned":"Locked · Shop",0,F32(x+8),F32(y+9),p.muted,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,labelWidth,nullptr,true);
 }
 if(mRows.size()==0)font->renderUTF8("No stickers match these filters.",0,12.f,F32(getRect().getHeight()-28),p.muted,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
 scrollBar(getLocalRect(), getRect().getWidth() - gutter / 2, grid.maximum, mScroll, p.text, nullptr, rowHeight);
}
bool LLAurexaStickerGrid::handleMouseDown(S32 x,S32 y,MASK)
{
    if (grabScrollBar(x, y)) return true;
    const S32 i = index(x, y);
    if (i < 0) return true;
    mPicked = mRows[i];
    if (picked) picked(mPicked);
    if (mPicked["owned"].asBoolean())
    {
        mDragging = true;
        gFocusMgr.setMouseCapture(this);
        AurexaStickers::preview(mPicked, this, x, y);
    }
    return true;
}
bool LLAurexaStickerGrid::handleHover(S32 x,S32 y,MASK mask)
{
    if (!mDragging) return LLAeloScrollPanel::handleHover(x, y, mask);
    AurexaStickers::preview(mPicked, this, x, y);
    return true;
}
bool LLAurexaStickerGrid::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if (isScrolling()) return LLAeloScrollPanel::handleMouseUp(x, y, mask);
    if (mDragging)
    {
        AurexaStickers::preview(mPicked, this, x, y);
        AurexaStickers::dropPreview();
        mDragging = false;
        if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    }
    return true;
}
bool LLAurexaStickerGrid::handleScrollWheel(S32,S32,S32 clicks)
{
    if (isScrolling() || mDragging) return true;
    const StickerGrid grid(getRect(), S32(mRows.size()));
    const S32 next = llclamp(mScroll + clicks, 0, grid.maximum);
    if (next == mScroll) return false; // Let the surrounding studio scroll at either end.
    mScroll = next;
    return true;
}
void LLAurexaStickerGrid::onMouseCaptureLost()
{
    if (mDragging) AurexaStickers::cancelPreview();
    mDragging = false;
    LLAeloScrollPanel::onMouseCaptureLost();
}
