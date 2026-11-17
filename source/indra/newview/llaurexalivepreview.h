/** Local Blender preview. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_LIVE_PREVIEW_H
#define LL_AUREXA_LIVE_PREVIEW_H
#include "llfloater.h"
#include "llframetimer.h"
namespace AurexaLivePreview {void render();}
class LLFloaterAurexaLivePreview final:public LLFloater {
public:
 explicit LLFloaterAurexaLivePreview(const LLSD& key):LLFloater(key){}
 ~LLFloaterAurexaLivePreview() override;
 bool postBuild() override;
 void onOpen(const LLSD&) override;
 void onClose(bool) override;
 void draw() override;
private:
 static void idle(void* data);
 void connect();void clear() override;void poll();void place();void acknowledge();
 bool mConnected=false,mPaused=false,mAnimation=false,mOwnPose=false,mReading=false;
 F64 mLastAnimation=0.;U32 mPoseGeneration=0,mReadGeneration=0;
 std::string mPath,mStatus="Send a mesh from Blender, then choose its preview.aurx file.",mRevision;
 LLFrameTimer mPoll,mHeartbeat;
};
#endif
