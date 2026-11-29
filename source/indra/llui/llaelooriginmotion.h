/** Shared window and popover motion. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llframetimer.h"
#include "llfocusmgr.h"
#include "llui.h"
#include "llview.h"
#include "llaeloshopdesigntokens.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

namespace AeloOriginMotion
{
enum class Style { Scale, Fade, Genie };
enum class Shape { Rectangle, Circle };

struct Anchor
{
    LLRect rect;
    LLHandle<LLView> view;
    Shape shape = Shape::Rectangle;

    LLRect bounds() const
    {
        LLRect result = rect;
        if (const auto* source = view.get(); source && source->isInVisibleChain())
            result = source->calcScreenRect();
        if (shape == Shape::Circle && !result.isEmpty())
        {
            const S32 diameter = std::min(result.getWidth(), result.getHeight());
            const S32 left = result.mLeft + (result.getWidth() - diameter) / 2;
            const S32 bottom = result.mBottom + (result.getHeight() - diameter) / 2;
            return LLRect(left, bottom + diameter, left + diameter, bottom);
        }
        return result;
    }
};

inline bool enabled()
{
    static LLUICachedControl<bool> flag("AeloOriginAnimation", true);
    return flag;
}

inline bool (*suppress)() = nullptr;
inline LLView* alternateFloaterView = nullptr;
inline LLHandle<LLView> externalParent;
inline bool (*externalPointer)(LLView*, S32&, S32&) = nullptr;
// A bounded Overview owns only the windows it presents. Snapshot capture still
// uses their normal native draw; modal/notification windows remain untouched.
inline bool (*overviewOwns)(LLView*) = nullptr;
// Reestablish the overlay group after native keyboard-focus ordering.
inline void (*overviewLayer)() = nullptr;

struct Settings
{
    Style style = Style::Scale;
    float open = AeloShopDesign::openSeconds;
    float close = AeloShopDesign::closeSeconds;
    float stiffness = AeloShopDesign::stiffness;
    float damping = AeloShopDesign::damping;
    float overshoot = AeloShopDesign::overshoot;
    float stagger = AeloShopDesign::staggerSeconds;
    bool shadow = true;
};

inline Settings settings(bool reduced)
{
    if (reduced) return {Style::Fade, AeloShopDesign::reducedSeconds, AeloShopDesign::reducedSeconds, AeloShopDesign::stiffness, AeloShopDesign::damping, 0.f, 0.f, false};
    return {};
}

inline float ease(float t, const Settings& recipe, bool closing)
{
    t = std::clamp(t, 0.f, 1.f);
    if (t == 0.f || t == 1.f) return t;
    if (recipe.style == Style::Fade) return t * t * (3.f - 2.f * t);
    if (closing) return t * t * (2.f - t);

    const float decay = recipe.damping * .5f;
    const float frequency = std::sqrt(std::max(1.f, recipe.stiffness - decay * decay));
    const auto response = [=](float seconds)
    {
        const float phase = seconds * frequency;
        return 1.f - std::exp(-decay * seconds) * (std::cos(phase) + decay / frequency * std::sin(phase));
    };
    constexpr float springTail = AeloShopDesign::springTail;
    return std::clamp(response(t * springTail) / response(springTail), 0.f, 1.f + recipe.overshoot);
}

inline float progress(float from, float to, float elapsed, const Settings& recipe)
{
    return from + (to - from) * ease(elapsed, recipe, to < from);
}

struct Pose
{
    float scaleX = 1.f, scaleY = 1.f, x = 0.f, y = 0.f, alpha = 1.f;
    float pinch = 0.f, bend = 0.f;

    float rowWidth(float v) const { return 1.f - pinch * (1.f - v) * (1.f - v); }
    float rowShift(float v) const { return bend * (1.f - v) * (1.f - v); }

    float xAt(float logicalX, float centerX, float v) const
    {
        return scaleX * (centerX + (logicalX - centerX) * rowWidth(v)) + x + rowShift(v);
    }

    float xFrom(float screenX, float centerX, float v) const
    {
        return centerX + ((screenX - x - rowShift(v)) / scaleX - centerX) / rowWidth(v);
    }
};

inline Pose pose(const LLRect& target, const LLRect& source, float progress, Style style)
{
    if (progress == 1.f || target.isEmpty()) return {};
    Pose result;
    const float p = std::max(0.f, progress);
    result.alpha = style == Style::Fade ? std::min(1.f, p) : std::min(1.f, p * 2.8f);
    if (style == Style::Fade) return result;

    const float width = static_cast<float>(target.getWidth());
    const float height = static_cast<float>(target.getHeight());
    const float centerX = static_cast<float>(target.mLeft) + width * .5f;
    const float centerY = static_cast<float>(target.mBottom) + height * .5f;
    const bool anchored = !source.isEmpty();
    const float anchorX = anchored ? static_cast<float>(source.mLeft + source.mRight) * .5f : centerX;
    const float anchorY = anchored ? static_cast<float>(source.mBottom + source.mTop) * .5f : centerY;
    const float startX = anchored ? static_cast<float>(source.getWidth()) / width : .94f;
    const float startY = anchored ? static_cast<float>(source.getHeight()) / height : .94f;
    result.scaleX = std::max(.005f, startX + (1.f - startX) * p);
    result.scaleY = std::max(.005f, startY + (1.f - startY) * p);
    result.x = (1.f - p) * anchorX + (p - result.scaleX) * centerX;
    result.y = (1.f - p) * anchorY + (p - result.scaleY) * centerY;
    if (style == Style::Genie && anchored && p < 1.f)
    {
        const float curve = std::sin(3.14159265f * p);
        result.pinch = .44f * curve;
        result.bend = std::clamp((anchorX - centerX) * .12f, -width * .18f, width * .18f) * curve;
    }
    return result;
}

inline Anchor currentWidget;
inline Anchor recentWidget;
inline double recentClick = -1.;
inline bool drawing = false;
inline bool adaptive = false;
inline F64 lastInteraction = -1.;
inline const Settings* (*themeSettings)() = nullptr;

inline void updateAdaptive(F32 dt, bool enabled)
{
    static int slow = 0, steady = 0;
    if (!enabled || !gFocusMgr.getAppHasFocus() || (suppress && suppress()))
    {
        slow = steady = 0;
        adaptive = false;
        return;
    }
    slow = dt > .042f ? std::min(slow + 1, 12) : 0;
    steady = dt < .030f ? std::min(steady + 1, 40) : 0;
    if (slow >= 12) adaptive = true;
    if (steady >= 40) adaptive = false;
}

inline int level()
{
    static LLUICachedControl<S32> value("AeloWindowMotionLevel", 2);
    return std::clamp(static_cast<int>(value), 0, 3);
}

inline bool available()
{
    return enabled() && level() > 0 && gFocusMgr.getAppHasFocus() && (!suppress || !suppress());
}

inline bool userReducedMotion()
{
    static LLUICachedControl<bool> reduced("AurexaReducedMotion", false);
    return reduced;
}

inline bool systemMotionLimited(bool systemReduced)
{
    static LLUICachedControl<bool> followSystem("AeloWindowMotionFollowSystem", true);
    return systemReduced && followSystem;
}

inline Settings configuredSettings(bool systemReduced)
{
    if (userReducedMotion() || systemMotionLimited(systemReduced)) return settings(true);
    const Settings* theme = themeSettings ? themeSettings() : nullptr;
    Settings recipe = theme ? *theme : settings(false);
    static LLUICachedControl<S32> style("AeloWindowMotionStyle", 0);
    static LLUICachedControl<F32> speed("AeloWindowMotionSpeed", 1.f);
    const int intensity = level();
    switch (static_cast<S32>(style))
    {
        case 1: recipe.style = Style::Scale; break;
        case 2: recipe.style = Style::Genie; break;
        case 3: recipe.style = Style::Fade; break;
    }
    if (adaptive)
    {
        if (recipe.style == Style::Genie) recipe.style = Style::Scale;
        recipe.shadow = false;
    }
    const float rate = std::clamp(static_cast<float>(speed), .5f, 2.f);
    const float duration = intensity == 1 ? .68f : intensity == 3 ? 1.12f : 1.f;
    recipe.open *= duration / rate;
    recipe.close *= duration / rate;
    if (intensity == 1 || adaptive) recipe.overshoot = 0.f;
    if (intensity != 3 || adaptive) recipe.stagger = 0.f;
    return recipe;
}

class ScopedWidget
{
public:
    explicit ScopedWidget(LLView& view, bool pointer = false, Shape shape = Shape::Rectangle)
        : mPrevious(currentWidget), mActive(enabled() && view.isInVisibleChain())
    {
        if (!mActive) return;
        currentWidget = {view.calcScreenRect(), view.getHandle(), shape};
        if (pointer)
        {
            recentWidget = currentWidget;
            recentClick = LLFrameTimer::getElapsedSeconds();
        }
    }
    ~ScopedWidget() { if (mActive) currentWidget = mPrevious; }
    ScopedWidget(const ScopedWidget&) = delete;
    ScopedWidget& operator=(const ScopedWidget&) = delete;
private:
    Anchor mPrevious;
    bool mActive;
};

struct Launcher
{
    std::string window;
    LLHandle<LLView> view;
};
inline std::vector<Launcher> launchers;

inline void setLauncher(LLView& view, std::string_view window)
{
    const auto handle = view.getHandle();
    launchers.erase(std::remove_if(launchers.begin(), launchers.end(), [&](const Launcher& item)
        { return item.view.isDead() || item.view.get() == &view; }), launchers.end());
    if (!window.empty()) launchers.push_back({std::string(window), handle});
}

inline Anchor launcher(std::string_view window)
{
    for (auto it = launchers.rbegin(); it != launchers.rend(); ++it)
        if (const auto* view = it->view.get(); it->window == window && view && view->isInVisibleChain())
            return {view->calcScreenRect(), it->view};
    return {};
}

inline Anchor bottomDock;
inline std::vector<Launcher> minimizedWindows;

inline void setMinimized(LLView& view, std::string_view window, bool minimized)
{
    minimizedWindows.erase(std::remove_if(minimizedWindows.begin(), minimizedWindows.end(), [&](const Launcher& item)
        { return item.view.isDead() || item.view.get() == &view; }), minimizedWindows.end());
    if (minimized && !window.empty()) minimizedWindows.push_back({std::string(window), view.getHandle()});
}

inline bool hasMinimizedWindow(const LLView* view)
{
    if (minimizedWindows.empty() || !enabled()) return false;
    for (const auto& item : launchers)
        if (item.view.get() == view)
            return std::any_of(minimizedWindows.begin(), minimizedWindows.end(), [&](const Launcher& minimized)
                {
                    const auto* window = minimized.view.get();
                    return minimized.window == item.window && window && window->isInVisibleChain();
                });
    return false;
}

inline Anchor resolve(const LLRect& explicitOrigin, std::string_view window, const LLRect& screen)
{
    if (!explicitOrigin.isEmpty())
    {
        if (explicitOrigin == currentWidget.rect) { recentClick = -1.; return currentWidget; }
        recentClick = -1.;
        return {explicitOrigin, {}};
    }
    if (!currentWidget.rect.isEmpty()) { recentClick = -1.; return currentWidget; }
    if (recentClick >= 0. && LLFrameTimer::getElapsedSeconds() - recentClick <= .5)
    {
        recentClick = -1.;
        if (const auto* view = recentWidget.view.get(); view && view->isInVisibleChain()) return recentWidget;
    }
    if (auto dock = launcher(window); !dock.rect.isEmpty()) return dock;
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionScreen(&x, &y);
    if (screen.pointInRect(x, y)) return {LLRect(x - 14, y + 12, x + 14, y - 12), {}};
    return {};
}
}
