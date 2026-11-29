/** Everyday tools. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include "v3dmath.h"
#include "lluiimage.h"
class LLViewerObject;class LLVOAvatar;
namespace AurexaTools {
void update();void renderGrid();bool gridActive();
bool hideObject(LLViewerObject* object);
// Near clip that slices the roof off while looking down in build mode or
// over the decoration grid; the standard value otherwise.
F32 cutawayNear(F32 standard);
// Look straight down at the decoration grid with its roof cut away.
bool gridTopView();
// The first surface you can actually see under the pointer: it skips what the
// roof cut or object hiding removes (a hidden roof still answers normal picks)
// and people. False when only sky is under the pointer.
bool visiblePointUnderMouse(S32 x, S32 y, LLVector3d& point);
void setGridTopView(bool on);
// The decoration grid's box, for the grid panel.
bool gridBox(LLVector3d& lo, LLVector3d& hi); // false when there is no box here
void beginGridDraw();                          // drag corner to corner on the floor
bool gridDrawing();
void clearGrid();
void setGridHeight(F64 metres);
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
