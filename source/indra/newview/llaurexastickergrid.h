/** Virtualized profile sticker thumbnails. Texture fetching/decoding uses viewer workers. */
#pragma once
#include "llaeloscrollfloater.h"
#include <functional>
class LLAurexaStickerGrid final:public LLAeloScrollPanel {
public:
 LLAurexaStickerGrid();void setRows(const LLSD&);void draw() override;
 bool handleMouseDown(S32,S32,MASK) override;bool handleMouseUp(S32,S32,MASK) override;bool handleHover(S32,S32,MASK) override;bool handleScrollWheel(S32,S32,S32) override;
 void onMouseCaptureLost() override;
 std::function<void(const LLSD&)> picked;
private:LLSD mRows;S32 mScroll=0;bool mDragging=false;LLSD mPicked;S32 index(S32,S32) const;
};
