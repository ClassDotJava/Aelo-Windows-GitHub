#pragma once
#include "llpanel.h"
#include <functional>
class LLAeloMeshCards final:public LLPanel {
public:
 LLAeloMeshCards();
 void rows(const LLSD& value);
 void setPick(std::function<void(const LLUUID&,bool,bool)> callback){mPick=std::move(callback);}
 void draw() override;
 bool handleScrollWheel(S32,S32,S32) override;
 bool handleMouseUp(S32,S32,MASK) override;
 bool handleDoubleClick(S32,S32,MASK) override;
private:
 bool pick(S32,S32,bool);
 LLSD mRows;
 S32 mScroll=0;
 std::function<void(const LLUUID&,bool,bool)> mPick;
};
