/** Hold right click to look around. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelorightlook.h"
#include "llaelorightlookpolicy.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llcallbacklist.h"
#include "llfocusmgr.h"
#include "lltool.h"
#include "llui.h"
#include "llviewercontrol.h"
#include "llviewerjoystick.h"
#include "llviewerwindow.h"
#include "llwindow.h"

namespace AeloRightLook
{
namespace
{
namespace Policy = AeloRightLookPolicy;
bool replaying = false;

// The press turned out to be a plain click: hand it on as if it had just happened.
void click(LLCoordGL raw, MASK mask)
{
    if (!gViewerWindow) return;
    replaying = true;
    gViewerWindow->handleRightMouseDown(gViewerWindow->getWindow(), raw, mask);
    gViewerWindow->handleRightMouseUp(gViewerWindow->getWindow(), raw, mask);
    replaying = false;
}

// Holds the mouse from the press until the button comes up.
class Hold final : public LLTool
{
public:
    Hold() : LLTool("aelo_right_look") {}

    void begin(const LLCoordGL& raw, S32 x, S32 y, MASK mask)
    {
        mRaw = raw;
        mX = x;
        mY = y;
        mMask = mask;
        mHeld = true;
        mTurning = mFreed = false;
        setMouseCapture(true);
    }

    bool turning() const { return mTurning; }

    bool handleHover(S32 x, S32 y, MASK) override
    {
        if (!mHeld) return false;
        if (!mTurning)
        {
            gViewerWindow->setCursor(UI_CURSOR_ARROW);
            if (!Policy::dragged(x - mX, y - mY)) return true;
            mTurning = true;
            mMode = Policy::start(gAgent.getVelocity().length());
            gViewerWindow->hideCursor();
            gViewerWindow->getWindow()->setMouseClipping(true);
        }
        const S32 dx = gViewerWindow->getCurrentMouseDX(), dy = gViewerWindow->getCurrentMouseDY();
        if (dx || dy)
        {
            const bool follows = gAgentCamera.getFocusOnAvatar();
            mMode = Policy::next(mMode, follows, mFreed);
            if (mMode == Policy::Mode::Look && follows)
            {
                // The camera lets go of you and turns about your head.
                gAgentCamera.unlockView();
                mFreed = true;
            }
            const S32 wide = gViewerWindow->getWorldViewWidthScaled();
            gAgentCamera.cameraOrbitAround(Policy::radians(dx, wide));
            gAgentCamera.cameraOrbitOver(Policy::radians(dy, wide));
            gViewerWindow->moveCursorToCenter();
        }
        return true;
    }

    bool handleRightMouseUp(S32, S32, MASK) override
    {
        const bool plain = mHeld && !mTurning;
        const LLCoordGL raw = mRaw;
        const MASK mask = mMask;
        setMouseCapture(false); // puts the pointer back through onMouseCaptureLost
        // After this event has unwound, so the menu opens from a clean start.
        if (plain) doOnIdleOneTime([raw, mask] { click(raw, mask); });
        return true;
    }

    // The other buttons wait until the look is over; the wheel still zooms.
    bool handleMouseDown(S32, S32, MASK) override { return true; }
    bool handleMouseUp(S32, S32, MASK) override { return true; }
    bool handleRightMouseDown(S32, S32, MASK) override { return true; }
    bool handleScrollWheel(S32, S32, S32 clicks) override
    {
        gAgentCamera.handleScrollWheel(clicks);
        return true;
    }

    void onMouseCaptureLost() override
    {
        if (mTurning && gViewerWindow)
        {
            gViewerWindow->getWindow()->setMouseClipping(false);
            LLUI::getInstance()->setMousePositionScreen(mX, mY);
            gViewerWindow->showCursor();
        }
        mHeld = mTurning = mFreed = false;
    }

private:
    LLCoordGL mRaw;
    S32 mX = 0, mY = 0;
    MASK mMask = MASK_NONE;
    bool mHeld = false, mTurning = false, mFreed = false;
    Policy::Mode mMode = Policy::Mode::Look;
};

Hold& hold()
{
    static Hold* only = new Hold; // kept until the viewer exits, so quitting never waits on it
    return *only;
}
}

bool press(const LLCoordGL& raw, S32 x, S32 y, MASK mask)
{
    static LLCachedControl<bool> wanted(gSavedSettings, "AeloRightClickLook", false);
    if (replaying || !wanted() || mask != MASK_NONE || !gViewerWindow || !gAgent.isInitialized()) return false;
    // Mouselook and editing your look use the right button their own way.
    if (gAgentCamera.cameraMouselook() || gAgentCamera.getCameraMode() == CAMERA_MODE_CUSTOMIZE_AVATAR) return false;
    if (LLViewerJoystick::getInstance()->getOverrideCamera() || gFocusMgr.getMouseCapture()) return false;
    hold().begin(raw, x, y, mask);
    return true;
}

bool looking() { return hold().turning(); }
}
