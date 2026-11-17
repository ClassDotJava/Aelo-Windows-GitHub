#pragma once
#include "llpanel.h"
class LLAeloMeshCards final:public LLPanel {
public:LLAeloMeshCards();void rows(const LLSD& value){mRows=value;}void draw() override;
 bool handleScrollWheel(S32,S32,S32) override;
private:LLSD mRows;S32 mScroll=0;
};
