#pragma once
#include "llaeloscrollfloater.h"
#include <functional>
class LLAeloMeshCards final:public LLAeloScrollPanel {
public:
 LLAeloMeshCards();
 void rows(const LLSD& value);
 void setPick(std::function<void(const LLUUID&,bool,bool)> callback){mPick=std::move(callback);}
 void draw() override;
 bool handleScrollWheel(S32,S32,S32) override;
 bool handleMouseDown(S32,S32,MASK) override;
 bool handleMouseUp(S32,S32,MASK) override;
 bool handleDoubleClick(S32,S32,MASK) override;
private:
 bool pick(S32,S32,bool);
 LLSD mRows;
 S32 mScroll=0;
 bool mCardPressed=false;
 std::function<void(const LLUUID&,bool,bool)> mPick;
};
