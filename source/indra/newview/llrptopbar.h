/** Orbit HUD integration. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llkeyboard.h"
#include "llrect.h"
#include "llsd.h"
#include "llrphudlayout.h"

#include <string>
#include <string_view>

class LLView;
class LLUUID;

namespace RPTopBar
{
bool enabled();
bool presented();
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
LLView* voiceAnchor();
int actionHeight();
LLRect bottomLeftBounds();
LLRect toastBounds();
bool notificationCenter();
bool suppressNotificationPopups();
void noticeTyping(const LLUUID& session, const LLUUID& sender, bool typing);
int nativeToastLimit();
int nativeToastPreference(const std::string& name);
bool hasPictureNotice(const LLUUID& notification);
bool isNoticeRead(const LLUUID& notification);
void setToastOverflow(int count, int screenBottom);
void playPopupSound();
const char* inventoryFloater();
bool keyDown(KEY key, MASK mask, bool repeated);
bool keyUp(KEY key, MASK mask);
void shutdown();
}
