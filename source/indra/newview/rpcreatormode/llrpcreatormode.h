/** Isolated opt-in creator workspace. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llkeyboard.h"
#include "llrect.h"
#include "llsd.h"
#include <string>
class LLPickInfo;
class LLFloater;
namespace RPCreatorMode
{
bool active();
bool transitionPending();
bool available();
void toggle();
void roleplay();
void leave(bool restoreCamera = true);
void update();
void shutdown();
bool keyDown(KEY key, MASK mask, bool repeated = false);
bool showContext(const LLPickInfo& pick);
void action(const std::string& id);
void classic(bool useClassic = true);
void notify(const std::string& text);
LLRect inspectorBounds();
void registerUI();
}
