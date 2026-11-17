/** Everyday tools. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include "v3dmath.h"
#include "lluiimage.h"
class LLViewerObject;class LLVOAvatar;
namespace AurexaTools {
void update();void renderGrid();bool gridActive();
bool hideObject(LLViewerObject* object);
LLVector3d snap(const LLVector3d& position,MASK mask);
void beforeAvatar(LLVOAvatar& avatar);bool afterAvatar(LLVOAvatar& avatar);
}
class LLFloaterAurexaTools final:public LLFloater {
public:explicit LLFloaterAurexaTools(const LLSD& key):LLFloater(key){}
bool postBuild() override;void onOpen(const LLSD&) override;void draw() override;
private:
void editEvent();void saveEvent();void loadEventIcon();
LLUUID mAccount;U32 mCatalogSeen=~0U;bool mRefreshing=false;std::string mEventID,mIconID;LLUIImagePtr mIcon;
void refreshPeople();void refreshEvents();void refreshJoints();void setJoint();void notice(const std::string& text);F64 mNext=0.;
};
