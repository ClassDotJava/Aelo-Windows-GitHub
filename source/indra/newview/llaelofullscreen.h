/** Aelo fullscreen: the setting, F11 and Alt+Enter. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaelowindowmode.h"
#include "llgesturemgr.h"
#include "llmultigesture.h"
#include "llnotificationsutil.h"
#include "llsetkeybinddialog.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llwindow.h"

namespace AeloFullscreen
{
using AeloWindowMode::Mode;

inline bool on() { return AeloWindowMode::current() != Mode::Window; }

// Puts the window in the mode the setting asks for.
inline void apply(bool tell)
{
    LLWindow* window = gViewerWindow ? gViewerWindow->getWindow() : nullptr;
    const Mode mode = AeloWindowMode::fromSetting(gSavedSettings.getS32("AeloWindowMode"));
    if (!window || mode == AeloWindowMode::current()) return;
    const bool entering = !on();
    if (LLCoordScreen spot; entering && !window->getMaximized() && window->getPosition(&spot))
    {
        // Quitting in fullscreen must not lose where the ordinary window was.
        gSavedSettings.setS32("WindowX", spot.mX);
        gSavedSettings.setS32("WindowY", spot.mY);
    }
    if (!AeloWindowMode::set(window, mode))
    {
        LL_WARNS("Window") << "Could not switch to window mode " << int(mode) << LL_ENDL;
        return;
    }
    if (mode == Mode::Window) return;
    gSavedSettings.setS32("AeloWindowModeLast", int(mode));
    if (tell && entering)
        LLNotificationsUtil::add("SystemMessageTip", LLSD().with("MESSAGE", "Press F11 to go back to a window."));
}

// Once, as soon as there is a window.
inline void start()
{
    if (!AeloWindowMode::supported) return;
    gSavedSettings.getControl("AeloWindowMode")->getSignal()->connect(
        [](LLControlVariable*, const LLSD&, const LLSD&) { apply(true); });
    AeloWindowMode::onLeft([] { gSavedSettings.setS32("AeloWindowMode", int(Mode::Window)); });
    apply(false);
}

// F11 or Alt+Enter: into the fullscreen used last, and back.
inline bool key(KEY key, MASK mask, bool repeated)
{
    if (!AeloWindowMode::supported) return false;
    if (!(key == KEY_F11 && mask == MASK_NONE) && !(key == KEY_RETURN && mask == MASK_ALT)) return false;
    if (LLSetKeyBindDialog::isRecording()) return false;
    if (LLGestureMgr::instanceExists())
        for (const auto& [id, gesture] : LLGestureMgr::instance().getActiveGestures())
            if (gesture && gesture->mKey == key && gesture->mMask == mask) return false; // their gesture keeps its key
    if (repeated) return true;
    const Mode last = AeloWindowMode::fromSetting(gSavedSettings.getS32("AeloWindowModeLast"));
    gSavedSettings.setS32("AeloWindowMode", int(on() ? Mode::Window : last == Mode::Window ? Mode::Borderless : last));
    return true;
}
}
