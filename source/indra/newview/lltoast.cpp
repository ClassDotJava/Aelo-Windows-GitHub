/**
 * @file lltoast.cpp
 * @brief This class implements a placeholder for any notification panel.
 *
 * $LicenseInfo:firstyear=2000&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h" // must be first include

#include "lltoast.h"

#include "llbutton.h"
#include "llaurexacomponents.h"
#include "llaeloappearance.h"
#include "llaurexaglass.h"
#include "llrptopbar.h"
#include "lluicolortable.h"
#include "llfocusmgr.h"
#include "llnotifications.h"
#include "llviewercontrol.h"
#include "llframetimer.h"
#include "llrender.h"
#include <unordered_map>
#include <functional>
#include "llbutton.h"

namespace
{
// Notification cards slide in from the lane's edge and glide to their new
// place when the stack changes, instead of appearing and jumping. This only
// offsets drawing: layout, hit areas and native callbacks are unchanged.
struct ToastMotion
{
    F64 shown = -1., moved = -1.;
    U64 frame = 0;
    S32 bottom = 0;
    F32 from = 0.f;
};
std::unordered_map<const LLNotificationsUI::LLToast*, ToastMotion> toastMotion;

F32 toastEase(F64 elapsed, F64 duration)
{
    const F32 left = 1.f - llclamp(F32(elapsed / duration), 0.f, 1.f);
    return 1.f - left * left * left;
}

struct ToastSlide { F32 x = 0.f, y = 0.f; };
ToastSlide toastSlide(const LLNotificationsUI::LLToast* toast)
{
    static LLCachedControl<bool> reduced(gSavedSettings, "AurexaReducedMotion", false);
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const U64 frame = LLFrameTimer::getFrameCount();
    auto& motion = toastMotion[toast];
    const S32 bottom = toast->getRect().mBottom;
    F32 y = motion.moved < 0. ? 0.f : motion.from * (1.f - toastEase(now - motion.moved, .18));
    if (motion.shown < 0. || frame - motion.frame > 1)
    {
        // First draw, or back on screen after being hidden: arrive again.
        motion.shown = now;
        motion.moved = -1.;
        y = 0.f;
    }
    else if (bottom != motion.bottom)
    {
        // Continue from where the card is drawn now, so interrupted moves stay smooth.
        motion.from = F32(motion.bottom - bottom) + y;
        motion.moved = now;
        y = motion.from;
    }
    motion.bottom = bottom;
    motion.frame = frame;
    if (reduced()) return {};
    return {16.f * (1.f - toastEase(now - motion.shown, .20)), y};
}
}

using namespace LLNotificationsUI;
std::list<LLToast*> LLToast::sModalToastsList;

//--------------------------------------------------------------------------
LLToastLifeTimer::LLToastLifeTimer(LLToast* toast, F32 period)
    : mToast(toast),
      LLEventTimer(period)
{
}

/*virtual*/
bool LLToastLifeTimer::tick()
{
    if (mEventTimer.hasExpired())
    {
        mToast->expire();
    }
    return false;
}

void LLToastLifeTimer::stop()
{
    mEventTimer.stop();
}

void LLToastLifeTimer::start()
{
    mEventTimer.start();
}

void LLToastLifeTimer::restart()
{
    mEventTimer.reset();
}

bool LLToastLifeTimer::getStarted()
{
    return mEventTimer.getStarted();
}

void LLToastLifeTimer::setPeriod(F32 period)
{
    mPeriod = period;
}

F32 LLToastLifeTimer::getRemainingTimeF32()
{
    F32 et = mEventTimer.getElapsedTimeF32();
    if (!getStarted() || et > mPeriod) return 0.0f;
    return mPeriod - et;
}

//--------------------------------------------------------------------------
LLToast::Params::Params()
:   can_fade("can_fade", true),
    can_be_stored("can_be_stored", true),
    is_modal("is_modal", false),
    is_tip("is_tip", false),
    enable_hide_btn("enable_hide_btn", true),
    force_show("force_show", false),
    force_store("force_store", false),
    fading_time_secs("fading_time_secs", (F32)gSavedSettings.getS32("ToastFadingTime")),
    lifetime_secs("lifetime_secs", (F32)gSavedSettings.getS32("NotificationToastLifeTime"))
{};

LLToast::LLToast(const LLToast::Params& p)
:   LLModalDialog(LLSD(), p.is_modal),
    mToastLifetime(p.lifetime_secs),
    mToastFadingTime(p.fading_time_secs),
    mNotificationID(p.notif_id),
    mSessionID(p.session_id),
    mCanFade(p.can_fade),
    mCanBeStored(p.can_be_stored),
    mHideBtnEnabled(p.enable_hide_btn),
    mHideBtn(NULL),
    mPanel(NULL),
    mNotification(p.notification),
    mIsHidden(false),
    mHideBtnPressed(false),
    mIsTip(p.is_tip),
    mWrapperPanel(NULL),
    mIsFading(false),
    mIsHovered(false)
{
    mTimer = std::make_unique<LLToastLifeTimer>(this, p.lifetime_secs);

    buildFromFile("panel_toast.xml");

    setCanDrag(false);

    mWrapperPanel = getChild<LLPanel>("wrapper_panel");

    setBackgroundOpaque(true); // *TODO: obsolete
    updateTransparency();

    if(p.panel())
    {
        insertPanel(p.panel);
    }

    if(mHideBtnEnabled)
    {
        mHideBtn = getChild<LLButton>("hide_btn");
        mHideBtn->setClickedCallback(boost::bind(&LLToast::hide,this));
    }

    // init callbacks if present
    if (p.on_delete_toast() != nullptr)
    {
        mOnDeleteToastSignal.connect(p.on_delete_toast());
    }

    if (isModal())
    {
        sModalToastsList.push_front(this);
    }
}

void LLToast::reshape(S32 width, S32 height, bool called_from_parent)
{
    // We shouldn't  use reshape from LLModalDialog since it changes toasts position.
    // Toasts position should be controlled only by toast screen channel, see LLScreenChannelBase.
    // see EXT-8044
    LLFloater::reshape(width, height, called_from_parent);
}

//--------------------------------------------------------------------------
bool LLToast::postBuild()
{
    if(!mCanFade)
    {
        mTimer->stop();
    }

    return true;
}

//--------------------------------------------------------------------------
void LLToast::setHideButtonEnabled(bool enabled)
{
    if(mHideBtn)
        mHideBtn->setEnabled(enabled);
}

//--------------------------------------------------------------------------
LLToast::~LLToast()
{
    toastMotion.erase(this);
    if(LLApp::isQuitting())
    {
        mOnFadeSignal.disconnect_all_slots();
        mOnDeleteToastSignal.disconnect_all_slots();
        mOnToastDestroyedSignal.disconnect_all_slots();
        mOnToastHoverSignal.disconnect_all_slots();
        mToastMouseEnterSignal.disconnect_all_slots();
        mToastMouseLeaveSignal.disconnect_all_slots();
    }
    else
    {
        mOnToastDestroyedSignal(this);
    }

    if (isModal())
    {
        std::list<LLToast*>::iterator iter = std::find(sModalToastsList.begin(), sModalToastsList.end(), this);
        if (iter != sModalToastsList.end())
        {
            sModalToastsList.erase(iter);
        }
    }
}

//--------------------------------------------------------------------------
void LLToast::hide()
{
    if (!mIsHidden)
    {
        setVisible(false);
        setFading(false);
        mTimer->stop();
        mIsHidden = true;
        mOnFadeSignal(this);
    }
}

/*virtual*/
void LLToast::setFocus(bool b)
{
    if (b
        && !hasFocus()
        && mPanel
        && mWrapperPanel
        && !mWrapperPanel->getChildList()->empty())
    {
        LLModalDialog::setFocus(true);
        // mostly for buttons
        mPanel->setFocus(true);
    }
    else
    {
        LLModalDialog::setFocus(b);
    }
}

void LLToast::onFocusLost()
{
    if(mWrapperPanel && !isBackgroundVisible())
    {
        // Lets make wrapper panel behave like a floater
        updateTransparency();
    }
}

void LLToast::onFocusReceived()
{
    if(mWrapperPanel && !isBackgroundVisible())
    {
        // Lets make wrapper panel behave like a floater
        updateTransparency();
    }
}

void LLToast::setLifetime(S32 seconds)
{
    mToastLifetime = (F32)seconds;
}

void LLToast::setFadingTime(S32 seconds)
{
    mToastFadingTime = (F32)seconds;
}

void LLToast::closeToast()
{
    mOnDeleteToastSignal(this);

    setSoundFlags(SILENT);

    closeFloater();
}

S32 LLToast::getTopPad()
{
    if(mWrapperPanel)
    {
        return getRect().getHeight() - mWrapperPanel->getRect().getHeight();
    }
    return 0;
}

S32 LLToast::getRightPad()
{
    if(mWrapperPanel)
    {
        return getRect().getWidth() - mWrapperPanel->getRect().getWidth();
    }
    return 0;
}

//--------------------------------------------------------------------------
void LLToast::setCanFade(bool can_fade)
{
    mCanFade = can_fade;
    if(!mCanFade)
    {
        mTimer->stop();
    }
}

//--------------------------------------------------------------------------
void LLToast::expire()
{
    if (mCanFade)
    {
        if (mIsFading)
        {
            // Fade timer expired. Time to hide.
            hide();
        }
        else
        {
            // "Life" time has ended. Time to fade.
            setFading(true);
            mTimer->restart();
        }
    }
}

void LLToast::setFading(bool transparent)
{
    mIsFading = transparent;
    updateTransparency();

    if (transparent)
    {
        mTimer->setPeriod(mToastFadingTime);
    }
    else
    {
        mTimer->setPeriod(mToastLifetime);
    }
}

F32 LLToast::getTimeLeftToLive()
{
    F32 time_to_live = mTimer->getRemainingTimeF32();

    if (!mIsFading)
    {
        time_to_live += mToastFadingTime;
    }

    return time_to_live;
}
//--------------------------------------------------------------------------

void LLToast::reshapeToPanel()
{
    LLPanel* panel = getPanel();
    if(!panel)
        return;

    LLRect panel_rect = panel->getLocalRect();
    panel->setShape(panel_rect);

    LLRect toast_rect = getRect();

    toast_rect.setLeftTopAndSize(toast_rect.mLeft, toast_rect.mTop,
        panel_rect.getWidth() + getRightPad(), panel_rect.getHeight() + getTopPad());
    setShape(toast_rect);
}

void LLToast::insertPanel(LLPanel* panel)
{
    mPanel = panel;
    if (panel && mNotification && !isModal())
    {
        // Notification forms list the affirmative action first (Accept, Join,
        // OK). Give that one the theme's main-button look.
        LLButton* first = nullptr;
        const std::function<void(const LLView*)> scan = [&](const LLView* view)
        {
            for (auto* child : *view->getChildList())
            {
                if (auto* button = dynamic_cast<LLButton*>(child))
                {
                    if (button->getRect().getWidth() >= 40 && !button->getLabelUnselected().empty() &&
                        (!first || button->calcScreenRect().mLeft < first->calcScreenRect().mLeft))
                        first = button;
                }
                else scan(child);
            }
        };
        scan(panel);
        if (first) first->setAeloAppearanceRole("primary");
    }
    mWrapperPanel->addChild(panel);
    reshapeToPanel();
}

//--------------------------------------------------------------------------
void LLToast::draw()
{
    if (AeloAppearance::enabled() && mWrapperPanel && mNotification && !isModal())
    {
        const auto slide = toastSlide(this);
        LLUI::pushMatrix();
        LLUI::translate(std::round(slide.x), std::round(slide.y));
        AeloAppearance::surface(mWrapperPanel->getRect(), AeloAppearance::Material::Toast, getCurrentTransparency());
        const bool showBackground = mWrapperPanel->isBackgroundVisible();
        const bool panelBackground = mPanel && mPanel->isBackgroundVisible();
        mWrapperPanel->setBackgroundVisible(false);
        if (mPanel) mPanel->setBackgroundVisible(false);
        LLFloater::draw();
        mWrapperPanel->setBackgroundVisible(showBackground);
        if (mPanel) mPanel->setBackgroundVisible(panelBackground);
        LLUI::popMatrix();
        return;
    }
    if (const auto isoline = AurexaGlass::isoline(this); isoline && mWrapperPanel && mNotification && !isModal())
    {
        // A card with a ridge for its top edge. Its own panels stay clear, so
        // the words and buttons sit straight on it.
        const auto slide = toastSlide(this);
        LLUI::pushMatrix();
        LLUI::translate(std::round(slide.x), std::round(slide.y));
        const F32 opacity = getCurrentTransparency();
        const auto box = mWrapperPanel->getRect();
        AeloStandard::shadow(box, 11.f, opacity);
        AeloNativePremium::Isoline::crest(this, box, 11.f, 9.f, *isoline, opacity,
            mNotification->getPriority() >= NOTIFICATION_PRIORITY_HIGH ? 1.f : 0.f);
        if (isoline->world == AeloNativePremium::Isoline::Paper::World::Chroma && mCanFade && mToastLifetime > 0.f && !mIsHovered)
        {
            // A passing notice drains as its time runs out. One that waits for
            // an answer keeps the level every Chroma window has.
            namespace Finish = AeloNativePremium::SignatureFinish;
            const F32 left = llclamp(getTimeLeftToLive() / mToastLifetime, 0.f, 1.f);
            Finish::Liquid::tide(box, 18.f, Finish::Liquid::stock(), .30f * left * box.getHeight(),
                AeloNativePremium::Isoline::phase(Finish::worldMotion), .55f * opacity);
        }
        const bool showBackground = mWrapperPanel->isBackgroundVisible();
        const bool panelBackground = mPanel && mPanel->isBackgroundVisible();
        mWrapperPanel->setBackgroundVisible(false);
        if (mPanel) mPanel->setBackgroundVisible(false);
        LLFloater::draw();
        mWrapperPanel->setBackgroundVisible(showBackground);
        if (mPanel) mPanel->setBackgroundVisible(panelBackground);
        LLUI::popMatrix();
        return;
    }
    if (mWrapperPanel && mNotification && !isModal() && RPTopBar::notificationCenter() && RPTopBar::presented())
    {
        static const LLUIColor surface = LLUIColorTable::instance().getColor("AurexaOrbitSurface");
        static const LLUIColor frame = LLUIColorTable::instance().getColor("AurexaOrbitFrame");
        static const LLUIColor accent = LLUIColorTable::instance().getColor("AurexaOrbitAccent");
        const auto slide = toastSlide(this);
        LLUI::pushMatrix();
        LLUI::translate(std::round(slide.x), std::round(slide.y));
        const F32 opacity = getCurrentTransparency();
        const auto box = mWrapperPanel->getRect();
        const auto outline = AurexaProfileDraw::mix(frame.get(), accent.get(), .23f);
        LLRect shadow = box;
        shadow.translate(0, -2);
        AurexaProfileDraw::rounded(shadow, 11.f, outline % (.18f * opacity), outline % (.10f * opacity));
        AurexaProfileDraw::rounded(box, 11.f, outline % opacity, surface.get() % opacity);
        const bool showBackground = mWrapperPanel->isBackgroundVisible();
        const bool panelBackground = mPanel && mPanel->isBackgroundVisible();
        mWrapperPanel->setBackgroundVisible(false);
        if (mPanel) mPanel->setBackgroundVisible(false);
        LLFloater::draw();
        mWrapperPanel->setBackgroundVisible(showBackground);
        if (mPanel) mPanel->setBackgroundVisible(panelBackground);
        LLUI::popMatrix();
        return;
    }
    if (isModal() && mWrapperPanel)
    {
        // A question in the middle of the screen: a soft, round shadow under its card.
        static const LLUIColor shade = LLUIColorTable::instance().getColor("ColorDropShadow");
        const F32 alpha = getCurrentTransparency();
        for (S32 grow = 12; grow > 0; grow -= 3)
        {
            LLRect shadow = mWrapperPanel->getRect();
            shadow.stretch(grow);
            shadow.translate(0, -3);
            const LLColor4 tone = shade.get() % (.10f * alpha);
            AurexaProfileDraw::rounded(shadow, 10.f + grow, tone, tone);
        }
    }
    LLFloater::draw();

    if(!isBackgroundVisible())
    {
        // Floater background is invisible, lets make wrapper panel look like a
        // floater - draw shadow.
        drawShadow(mWrapperPanel);

        // Shadow will probably overlap close button, lets redraw the button
        if(mHideBtn)
        {
            drawChild(mHideBtn);
        }
    }
}

//--------------------------------------------------------------------------
void LLToast::setVisible(bool show)
{
    if(mIsHidden)
    {
        // this toast is invisible after fade until its ScreenChannel will allow it
        //
        // (EXT-1849) according to this bug a toast can be resurrected from
        // invisible state if it faded during a teleportation
        // then it fades a second time and causes a crash
        return;
    }

    if (show && getVisible())
    {
        return;
    }

    if(show)
    {
        if(!mTimer->getStarted() && mCanFade)
        {
            mTimer->start();
        }
    }
    else
    {
        //hide "hide" button in case toast was hidden without mouse_leave
        if(mHideBtn)
            mHideBtn->setVisible(show);
    }
    LLModalDialog::setVisible(show);
    if (mPanel
        && !mPanel->isDead()
        && mWrapperPanel
        && !mWrapperPanel->getChildList()->empty()
        // LLInspectToast can take over, but LLToast still appears to act like a data storage
        && mPanel->getParent() == mWrapperPanel
        )
    {
        mPanel->setVisible(show);
    }
}

void LLToast::updateHoveredState()
{
    if (!mWrapperPanel)
    {
        // Shouldn't be happening.
        // mWrapperPanel should have been inited in the constructor
        // This needs to be figured out and fixed
        llassert(false);
        return;
    }
    S32 x, y;
    LLUI::getInstance()->getMousePositionScreen(&x, &y);

    LLRect panel_rc = mWrapperPanel->calcScreenRect();
    LLRect button_rc;
    if(mHideBtn)
    {
        button_rc = mHideBtn->calcScreenRect();
    }

    if (!panel_rc.pointInRect(x, y) && !button_rc.pointInRect(x, y))
    {
        // mouse is not over this toast
        mIsHovered = false;
    }
    else
    {
        bool is_overlapped_by_other_floater = false;

        const child_list_t* child_list = gFloaterView->getChildList();

        // find this toast in gFloaterView child list to check whether any floater
        // with higher Z-order is visible under the mouse pointer overlapping this toast
        child_list_const_reverse_iter_t r_iter = std::find(child_list->rbegin(), child_list->rend(), this);
        if (r_iter != child_list->rend())
        {
            // skip this toast and proceed to views above in Z-order
            for (++r_iter; r_iter != child_list->rend(); ++r_iter)
            {
                LLView* view = *r_iter;
                is_overlapped_by_other_floater = view->isInVisibleChain() && view->calcScreenRect().pointInRect(x, y);
                if (is_overlapped_by_other_floater)
                {
                    break;
                }
            }
        }

        mIsHovered = !is_overlapped_by_other_floater;
    }

    LLToastLifeTimer* timer = getTimer();

    if (timer)
    {
        // Started timer means the mouse had left the toast previously.
        // If toast is hovered in the current frame we should handle
        // a mouse enter event.
        if(timer->getStarted() && mIsHovered)
        {
            mOnToastHoverSignal(this, MOUSE_ENTER);

            updateTransparency();

            //toasts fading is management by Screen Channel

            sendChildToFront(mHideBtn);
            if(mHideBtn && mHideBtn->getEnabled())
            {
                mHideBtn->setVisible(true);
            }

            mToastMouseEnterSignal(this, getValue());
        }
        // Stopped timer means the mouse had entered the toast previously.
        // If the toast is not hovered in the current frame we should handle
        // a mouse leave event.
        else if(!timer->getStarted() && !mIsHovered)
        {
            mOnToastHoverSignal(this, MOUSE_LEAVE);

            updateTransparency();

            //toasts fading is management by Screen Channel

            if(mHideBtn && mHideBtn->getEnabled())
            {
                if( mHideBtnPressed )
                {
                    mHideBtnPressed = false;
                    return;
                }
                mHideBtn->setVisible(false);
            }

            mToastMouseLeaveSignal(this, getValue());
        }
    }
}

void LLToast::setBackgroundOpaque(bool b)
{
    if(mWrapperPanel && !isBackgroundVisible())
    {
        mWrapperPanel->setBackgroundOpaque(b);
    }
    else
    {
        LLModalDialog::setBackgroundOpaque(b);
    }
}

void LLToast::updateTransparency()
{
    ETypeTransparency transparency_type;

    if (mCanFade)
    {
        // Notification toasts (including IM/chat toasts) change their transparency on hover.
        if (isHovered())
        {
            transparency_type = TT_ACTIVE;
        }
        else
        {
            transparency_type = mIsFading ? TT_FADING : TT_INACTIVE;
        }
    }
    else
    {
        // Transparency of alert toasts depends on focus.
        transparency_type = hasFocus() ? TT_ACTIVE : TT_INACTIVE;
    }

    LLFloater::updateTransparency(transparency_type);
}

void LLNotificationsUI::LLToast::stopTimer()
{
    if(mCanFade)
    {
        setFading(false);
        mTimer->stop();
    }
}

void LLNotificationsUI::LLToast::startTimer()
{
    if(mCanFade)
    {
        setFading(false);
        mTimer->start();
    }
}

//--------------------------------------------------------------------------

bool LLToast::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if(mHideBtn && mHideBtn->getEnabled())
    {
        mHideBtnPressed = mHideBtn->getRect().pointInRect(x, y);
    }

    return LLModalDialog::handleMouseDown(x, y, mask);
}

//--------------------------------------------------------------------------
bool LLToast::isNotificationValid()
{
    if(mNotification)
    {
        return !mNotification->isCancelled();
    }
    return false;
}

//--------------------------------------------------------------------------

S32 LLToast::notifyParent(const LLSD& info)
{
    if (info.has("action") && "hide_toast" == info["action"].asString())
    {
        hide();
        return 1;
    }

    return LLModalDialog::notifyParent(info);
}

//static
void LLToast::updateClass()
{
    for (auto& toast : LLInstanceTracker<LLToast>::instance_snapshot())
    {
        toast.updateHoveredState();
    }
}

// static
void LLToast::cleanupToasts()
{
    LLInstanceTracker<LLToast>::instance_snapshot().deleteAll();
}

