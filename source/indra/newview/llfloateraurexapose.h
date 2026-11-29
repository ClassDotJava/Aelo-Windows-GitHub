/** Aelo Pose Studio. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_FLOATER_AUREXA_POSE_H
#define LL_FLOATER_AUREXA_POSE_H
#include "llfloater.h"
#include "v3math.h"
class LLFloaterAurexaPose final : public LLFloater {
public:
 explicit LLFloaterAurexaPose(const LLSD& key):LLFloater(key){}
 ~LLFloaterAurexaPose() override;
 bool postBuild() override;
 void onOpen(const LLSD&) override;
 void onClose(bool) override;
 void draw() override;
 bool handleKeyHere(KEY key, MASK mask) override;
private:
 void targets();void bones();void saved();void controls();void file(bool importing);void end();
 LLHandle<LLView> mOverlay;
 std::string mSelected,mGroup,mSearch;
 LLUUID mTarget;
 LLVector3 mDisplayed;
 bool mSliderTransaction=false, mPositioned=false;
};
#endif
