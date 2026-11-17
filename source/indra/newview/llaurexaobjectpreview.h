/** Actual loaded-object geometry preview. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llpanel.h"
#include "lluuid.h"
#include "llpointer.h"
#include "llframetimer.h"
class LLAurexaPreviewTexture;
class LLAurexaObjectPreview final : public LLPanel
{
public:
    struct Params : public LLInitParam::Block<Params,LLPanel::Params> {};
    LLAurexaObjectPreview(const Params& p);
    ~LLAurexaObjectPreview() override;
    void setItem(const LLUUID& id);
    void resetView();
    std::string status() const;
    void draw() override;
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override;
private:
    void loadObject();
    LLUUID mItem;
    LLPointer<LLAurexaPreviewTexture> mPreview;
    LLFrameTimer mRetry;
    S32 mX=0,mY=0;
    std::string mStatus;
};
