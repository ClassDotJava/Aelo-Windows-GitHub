/** Pointer handling for Aelo windows that paint their own lists.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llfloater.h"
#include "llfocusmgr.h"
#include "llwindow.h"
#include "llaelomotionmath.h"
#include "llaurexaprofiledraw.h"
#include <functional>
#include <type_traits>
#include <vector>

template<class Base>
class LLAeloScrollView : public Base
{
public:
    using Base::Base;

    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (isScrolling())
        {
            moveThumb(y);
            this->getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
        if (!scrollHidden() && barAt(x, y))
        {
            this->getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
        return Base::handleHover(x, y, mask);
    }

    bool handleMouseUp(S32 x, S32 y, MASK mask) override
    {
        if (!isScrolling()) return Base::handleMouseUp(x, y, mask);
        moveThumb(y);
        gFocusMgr.setMouseCapture(nullptr);
        return true;
    }

    void onMouseCaptureLost() override
    {
        mHeldBar = nullptr;
        Base::onMouseCaptureLost();
    }

    bool handleKeyHere(KEY key, MASK mask) override
    {
        if (!isScrolling()) return Base::handleKeyHere(key, mask);
        if (key == KEY_ESCAPE) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }

protected:
    // Rebuild the hit regions with the rows on every draw. Identify a pane
    // by its persistent scroll offset, even when a neighbouring pane vanishes.
    void clearScrollBars() { mBars.clear(); }
    bool isScrolling() { return mHeldBar && this->hasMouseCapture(); }

    template<class Offset>
    void scrollBar(const LLRect& view, S32 center, S32 maximum, Offset& offset, const LLColor4& ink,
                   AeloMotion::Spring* shown = nullptr, S32 step = 1, bool fromBottom = false)
    {
        const S32 height = view.getHeight();
        if (maximum <= 0 || height < 2) return;
        const S32 length = llmin(height - 1, llmax(28, ll_round(F32(height) * F32(height) /
            (F32(height) + F32(maximum) * F32(step)))));
        const S32 travel = height - length;
        const S32 current = llclamp(ll_round(shown ? shown->value : F32(offset)), 0, maximum);
        const S32 position = fromBottom ? maximum - current : current;
        const S32 top = view.mTop - ll_round(F32(travel) * F32(position) / F32(maximum));
        // Keep the visible bar slim, but make the entire gutter grabbable.
        const LLRect track(center - 6, view.mTop, center + 6, view.mBottom);
        const LLRect thumb(track.mLeft, top, track.mRight, top - length);
        mBars.push_back({&offset, track, thumb, maximum, current, fromBottom, [&offset, shown](S32 value)
        {
            offset = Offset(value);
            if (shown) shown->snap(F32(value));
        }});
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        const bool held = mHeldBar == &offset;
        const bool hot = held || track.pointInRect(x, y);
        const S32 half = hot ? 3 : 2;
        const LLColor4 color = ink % (held ? .68f : hot ? .48f : .28f);
        AurexaProfileDraw::rounded(LLRect(center - half, top, center + half, top - length), F32(half), color, color);
    }

    // Offer presses here before dispatching row actions underneath a gutter.
    bool grabScrollBar(S32 x, S32 y)
    {
        if (scrollHidden()) return false;
        const Bar* bar = barAt(x, y);
        if (!bar) return false;
        const bool onThumb = bar->thumb.pointInRect(x, y);
        mHeldBar = bar->key;
        mGrab = onThumb ? bar->thumb.mTop - y : bar->thumb.getHeight() / 2;
        mLastY = y;
        // Stop any in-flight wheel easing at the position the user sees.
        if (onThumb) bar->set(bar->current);
        else positionThumb(*bar, y);
        this->setFocus(true);
        gFocusMgr.setMouseCapture(this);
        return true;
    }

private:
    bool scrollHidden() const
    {
        if constexpr (std::is_base_of_v<LLFloater, Base>) return this->isMinimized();
        else return false;
    }

    struct Bar
    {
        const void* key;
        LLRect track, thumb;
        S32 maximum, current;
        bool fromBottom;
        std::function<void(S32)> set;
    };

    const Bar* barAt(S32 x, S32 y) const
    {
        for (const auto& bar : mBars)
            if (bar.track.pointInRect(x, y)) return &bar;
        return nullptr;
    }

    void positionThumb(const Bar& bar, S32 y)
    {
        const S32 travel = bar.track.getHeight() - bar.thumb.getHeight();
        const S32 distance = llclamp(bar.track.mTop - y - mGrab, 0, travel);
        const S32 amount = ll_round(F32(distance) * F32(bar.maximum) / F32(travel));
        bar.set(bar.fromBottom ? bar.maximum - amount : amount);
    }

    void moveThumb(S32 y)
    {
        if (y == mLastY) return;
        mLastY = y;
        for (const auto& bar : mBars)
            if (bar.key == mHeldBar) { positionThumb(bar, y); return; }
    }

    std::vector<Bar> mBars;
    const void* mHeldBar = nullptr;
    S32 mGrab = 0, mLastY = 0;
};

using LLAeloScrollPanel = LLAeloScrollView<LLPanel>;

class LLAeloScrollFloater : public LLAeloScrollView<LLFloater>
{
public:
    using LLAeloScrollView<LLFloater>::LLAeloScrollView;

    bool handleMouseDown(S32 x, S32 y, MASK mask) override
    {
        // LLFloater's drag handle covers its entire background. Let native
        // children (editors, resize grips, etc.) work everywhere, but only
        // let a press on the title strip start moving the window.
        if (isMinimized() || y >= getRect().getHeight() - getHeaderHeight())
            return LLFloater::handleMouseDown(x, y, mask);
        const bool movable = getCanDrag();
        if (movable) setCanDrag(false);
        LLFloater::handleMouseDown(x, y, mask);
        if (movable) setCanDrag(true);
        return true;
    }

    void onClose(bool quitting) override
    {
        if (isScrolling()) gFocusMgr.setMouseCapture(nullptr);
        clearScrollBars();
        LLFloater::onClose(quitting);
    }
};
