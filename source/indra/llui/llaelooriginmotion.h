/** Shared window and popover motion. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelofloaterredirect.h"
#include "llframetimer.h"
#include "llfocusmgr.h"
#include "llui.h"
#include "llview.h"
#include "llaeloshopdesigntokens.h"
#include "llaelowindowmotion.h"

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

using Pose = AeloWindowMotion::Pose;
using AeloWindowMotion::Feel;
using AeloWindowMotion::Kind;

// Only an active Ghostlight HUD can paint over the native window compositor.
// A weak handle keeps the UI library independent of the viewer's artwork.
struct HauntedWindows
{
    enum class Phase { Pull, Release, Spirit };
    LLHandle<LLView> hud, pulling;
    void (*paint)(LLView&, Phase, const LLRect&, F32) = nullptr;
    unsigned tick = 0, flight = 0;
    bool moving = false;

    bool live() const
    {
        const auto* owner = hud.get();
        return paint && owner && AeloWindowMotion::clock.frame - tick <= 1u && owner->isInVisibleChain();
    }
    bool animated() const { return moving && live() && gFocusMgr.getAppHasFocus(); }
    bool flying() const
    {
        return animated() && AeloWindowMotion::clock.frame - flight <= 1u && !pulling.isDead();
    }
    void draw(Phase phase, const LLRect& screen, F32 progress) const
    {
        if (!live() || (phase != Phase::Spirit && !animated())) return;
        paint(*hud.get(), phase, screen, progress);
    }
};
inline HauntedWindows haunt;

inline AeloWindowMotion::Box box(const LLRect& rect)
{
    return {static_cast<float>(rect.mLeft), static_cast<float>(rect.mBottom),
        static_cast<float>(rect.getWidth()), static_cast<float>(rect.getHeight())};
}

// Fits a picture of one rectangle into another exactly. Overview cards use it.
inline Pose fit(const LLRect& target, const LLRect& source)
{
    return AeloWindowMotion::pose(box(target), box(source), 0.f, Kind::Morph, {});
}

// A theme's times become spring rates: the motion is visually over in that time.
inline Feel feel(const Settings& recipe, int intensity)
{
    Feel result;
    result.open = std::clamp(6.2f / std::max(.05f, recipe.open), 10.f, 80.f);
    result.close = std::clamp(6.2f / std::max(.05f, recipe.close), 14.f, 100.f);
    result.still = recipe.style == Style::Fade;
    result.bend = recipe.style == Style::Genie ? .34f : 0.f;
    result.depth = intensity == 1 ? .025f : intensity == 3 ? .08f : .05f;
    result.travel = intensity == 1 ? 8.f : intensity == 3 ? 30.f : 18.f;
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
    const float rate = std::clamp(static_cast<float>(speed), .5f, 2.f);
    const float duration = intensity == 3 ? 1.12f : 1.f;
    recipe.open *= duration / rate;
    recipe.close *= duration / rate;
    return recipe;
}

inline Feel configuredFeel(bool systemReduced) { return feel(configuredSettings(systemReduced), level()); }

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

// A button set up for a replaced window opens its replacement.
inline bool opens(std::string_view button, std::string_view window)
{
    if (button == window) return true;
    const auto* moved = AeloFloaterRedirect::find(button);
    return moved && moved->name == window;
}

inline Anchor launcher(std::string_view window)
{
    for (auto it = launchers.rbegin(); it != launchers.rend(); ++it)
        if (const auto* view = it->view.get(); opens(it->window, window) && view && view->isInVisibleChain())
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
