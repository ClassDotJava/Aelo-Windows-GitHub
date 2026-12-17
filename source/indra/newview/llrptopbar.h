/** Orbit HUD integration. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llcoord.h"
#include "llkeyboard.h"
#include "llrect.h"
#include "llsd.h"
#include "llrphudlayout.h"

#include <memory>
#include <string>
#include <string_view>

class LLView;
class LLUUID;

namespace RPTopBar
{
bool enabled();
bool presented();
bool openTrace();
bool openSignatureHome();
bool riftActive();
void riftDeparture();
bool armTrace(const LLCoordGL& pos);
bool releaseTraceTap(const LLCoordGL& pos,bool worldRelease);
// Project the Sidekick window from the same screen-space box as the HUD lens.
bool sidekickVisible();
LLRect sidekickAnchor();
// Reveal a folded companion and open its Places projection if active.
bool openSidekick();
void launchSidekickWindow(const std::string& name,const LLSD& key);
enum class ToolDock { Left = 1, Right, Action, Overflow };
const char* dockKey(ToolDock dock);
const char* dockLabel(ToolDock dock);
const char* reservedToolDock(std::string_view name);
LLSD toolLayout();
std::string toolProfile();
void selectToolProfile(const std::string& profile);
void loadTools();
unsigned toolRevision();
bool placeTool(const std::string& name, ToolDock dock, int rank = -1);
bool removeTool(const std::string& name);
void resetTools(ToolDock dock, bool all);
bool undoTools(bool redo);
int dockSize(ToolDock dock);
void resizeDock(ToolDock dock, int size);
void resetDockSizes();
int partSize(RPHudLayout::Part part);
void resizePart(RPHudLayout::Part part, int size);
LLSD sizableButtons();
void resizeButton(const std::string& id, int size);
int visibleTools(ToolDock dock);
bool previewToolDrop(int screenX, int screenY);
void clearToolDrop();
bool dropTool(const std::string& name, int screenX, int screenY);
void update(LLView* root, LLView* status, LLView* mini_location, LLView* chiclets, bool ui_visible);
LLView* notificationAnchor();
// True while the top bar shows the Roleplay controls (Label objects, Pause needs).
bool roleplayControlsInBar();
LLView* voiceAnchor();
// A top bar or rail control by id (see Orbit::anchor), or null when not shown.
LLView* anchor(const std::string& id);
int actionHeight();
// Width kept for Halo notification cards on the right; 0 when Halo is off.
int noticeColumn();
LLRect workspaceBounds(LLRect nativeArea);
LLRect bottomLeftBounds();
LLRect toastBounds();
// Native top-aligned notifications use this lane when a Signature world is active.
LLRect worldToastBounds();
// The Ghostlight HUD owns the doubles. Neither render path retains avatar data.
void drawSpiritDoubles();
// Fulfil an explicit eyedropper click after tone mapping and before HUDs.
void sampleChroma();
F32 spiritSight();
bool notificationCenter();
bool suppressNotificationPopups();
void noticeTyping(const LLUUID& session, const LLUUID& sender, bool typing);
int nativeToastLimit();
int nativeToastPreference(const std::string& name);
bool hasPictureNotice(const LLUUID& notification);
bool isNoticeRead(const LLUUID& notification);
// Halo shows this notice as its own card: the old-style popup stays hidden.
bool haloShowsNotice(const std::shared_ptr<class LLNotification>& notification);
void setToastOverflow(int count, int screenBottom);
void playPopupSound();
const char* inventoryFloater();
bool keyDown(KEY key, MASK mask, bool repeated);
bool keyUp(KEY key, MASK mask);
void shutdown();
}
