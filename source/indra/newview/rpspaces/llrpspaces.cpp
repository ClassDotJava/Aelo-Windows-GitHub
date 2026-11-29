/** Shared native window ownership, local Spaces and reversible transactions. LGPL-2.1-only */
#include "llrpspaces.h"
#include "llaeloappearance.h"
#include "llaelonativepremium.h"
#include "llaelophotostudio.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llaurexarp.h"
#include "llaurexashop.h"
#include "llaurexatheme.h"
#include "lldir.h"
#include "llfilepicker.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llmodaldialog.h"
#include "llnotificationsutil.h"
#include "llrpspacesoverview.h"
#include "llrpspacesproviders.h"
#include "llrpspacesstore.h"
#include "llrptopbar.h"
#include "llsdutil.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewermenufile.h"
#include "llviewerprecompiledheaders.h"
#include "llviewerregion.h"
#include "llviewerwindow.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "rpmodemanager/llrpmodemanager.h"
#include <map>
#include <memory>
#include <set>

namespace RPSpaces
{
namespace
{
struct Runtime
{
    Document doc = defaults();
    RPModeManager::Snapshot original, rollback, preparation;
    LLUUID account, session, region;
    std::string path, status = "Loading your local spaces…", pending, rollbackSpace;
    std::vector<std::pair<std::string, LLSD>> restoring;
    bool loaded = false, saving = false, dirty = false, edited = false, restoreOnLoad = false;
    F64 committedAt = -1., retryAt = 0., cornerAt = -1., pendingAt = 0.;
    bool cornerArmed = true;
    LLRect lastArea;
    std::map<std::string, LLRect> applied;
    std::string preparing, previousTheme, targetTheme, previousNativeTheme;
    bool previousCreator = false, previousRP = false, previousPremium = false, rollbackPending = false;
    int demoStep = -1;
    F64 demoAt = 0.;
    unsigned epoch = 0;
};
std::unique_ptr<Runtime> runtime;
unsigned generation = 0;
const std::string noMessage;
Overview *overview()
{
    return LLFloaterReg::findTypedInstance<Overview>("aelo_spaces");
}
bool context(unsigned epoch)
{
    return runtime && runtime->epoch == epoch && runtime->account == gAgent.getID() &&
           runtime->session == gAgent.getSessionID();
}
bool owns(LLView *view)
{
    if (!overviewActive() || !runtime)
        return false;
    for (const auto &item : runtime->doc.instances)
        if (item.handle.get() == view)
            return true;
    return false;
}
void presentOverview()
{
    if (overviewActive())
        if (auto *ui = overview())
            ui->raiseLayer();
}
void persist();
void ensure()
{
    if (runtime || !enabled() || gAgent.getID().isNull() || LLStartUp::getStartupState() != STATE_STARTED)
        return;
    runtime = std::make_unique<Runtime>();
    auto &r = *runtime;
    r.epoch = ++generation;
    r.account = gAgent.getID();
    r.session = gAgent.getSessionID();
    if (gAgent.getRegion())
        r.region = gAgent.getRegion()->getRegionID();
    r.original.captureUI();
    r.restoring.reserve(RPSpacesPolicy::maxWindows);
    r.path = gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo-spaces.xml");
    const unsigned epoch = r.epoch;
    Store::read(r.path, false, [epoch](bool ok, Document doc, std::string error) {
        if (!context(epoch))
            return;
        auto &current = *runtime;
        // A resident can start arranging windows before disk completion. Never
        // overwrite that edit with a delayed load.
        if (ok && !current.edited)
        {
            current.doc = std::move(doc);
            current.restoreOnLoad = gSavedSettings.getBOOL("RPSpacesRestoreOnLogin");
        }
        current.loaded = true;
        current.status = ok ? (error.empty() ? "Spaces stay on this account and computer." : error)
                            : "Choose a preset or save your current arrangement.";
        if (auto *ui = overview())
            ui->rebuild();
        if (current.dirty)
            persist();
    });
}
void changed()
{
    if (!runtime)
        return;
    runtime->dirty = runtime->edited = true;
    if (auto *ui = overview())
        ui->rebuild();
    persist();
}
void persist()
{
    if (!runtime || !runtime->loaded || runtime->saving || !runtime->dirty)
        return;
    auto &r = *runtime;
    r.saving = true;
    r.dirty = false;
    const unsigned epoch = r.epoch;
    Store::write(r.path, serialize(r.doc), [epoch](bool ok, std::string error) {
        if (!context(epoch))
            return;
        runtime->saving = false;
        if (!ok)
        {
            runtime->dirty = true;
            message(error);
            return;
        }
        if (runtime->dirty)
            persist();
    });
}
Instance *track(LLFloater &window)
{
    auto &d = runtime->doc;
    for (auto &i : d.instances)
        if (i.handle.get() == &window)
            return &i;
    for (auto &i : d.instances)
        if (i.handle.isDead() && i.registry == window.getInstanceName() &&
            LLFloaterReg::findInstance(i.registry, i.key) == &window)
        {
            i.handle = window.getHandle();
            i.title = window.getCurrentTitle();
            i.layoutOnly = !Providers::supports(window);
            return &i;
        }
    if (d.instances.size() >= RPSpacesPolicy::maxInstances)
        return nullptr;
    std::string id;
    do
    {
        id = "window-" + std::to_string(++d.serial);
    } while (findInstance(d, id));
    d.instances.push_back({id, window.getInstanceName(), window.getCurrentTitle(), window.getKey(), window.getHandle(),
                           false, !Providers::supports(window)});
    return &d.instances.back();
}
Member member(Instance &instance, LLFloater &window)
{
    const auto box = window.aeloLayoutRect(), area = safeArea();
    Member result;
    result.instance = instance.id;
    result.normal = RPSpacesPolicy::normalize({box.mLeft, box.mBottom, box.mRight, box.mTop},
                                              {area.mLeft, area.mBottom, area.mRight, area.mTop});
    result.state = Providers::capture(window);
    result.minimized = window.isMinimized();
    result.docked = window.isDocked();
    result.scale = F32(window.aeloViewPercent()) * .01f;
    instance.sharedState = result.state;
    return result;
}
void captureCurrent(bool all)
{
    auto *space = current();
    if (!space || !gFloaterView)
        return;
    refreshWindows();
    auto &d = runtime->doc;
    for (auto &instance : d.instances)
    {
        auto *window = instance.handle.get();
        if (!window || !window->getVisible() || window->aeloWorkspaceHidden() || !Providers::eligible(*window))
            continue;
        auto found = std::find_if(space->windows.begin(), space->windows.end(),
                                  [&](const Member &w) { return w.instance == instance.id; });
        if (found != space->windows.end())
        {
            const bool shared = found->shared;
            const auto normal = found->normal;
            const auto prior = runtime->applied.find(instance.id);
            const bool unchanged = prior != runtime->applied.end() && prior->second == (window->aeloLayoutRect());
            *found = member(instance, *window);
            found->shared = shared;
            if (unchanged)
                found->normal = normal;
        }
        else if (all && space->windows.size() < RPSpacesPolicy::maxWindows)
            space->windows.push_back(member(instance, *window));
    }
}
void initializePreset(Space &space)
{
    if (!space.windows.empty() || space.id == "play")
        return;
    std::vector<const char *> names;
    if (space.id == "social")
        names = {"im_container", "people", "aurexa_nearby"};
    else if (space.id == "shopping")
        names = {"aurexa_inventory", "aurexa_shop", "aelo_outfit_catalog"};
    // Creator Mode owns its inspector and tool rail; do not also put a second
    // full-screen creator window over that workspace.
    else if (space.id == "creating")
        return;
    if (names.empty())
        return;
    auto &d = runtime->doc;
    for (std::size_t n = 0; n < names.size(); ++n)
    {
        std::string id;
        do
        {
            id = "window-" + std::to_string(++d.serial);
        } while (findInstance(d, id));
        // Presets create only an intent. Resolve registered native windows in
        // preparation; never invoke payments, network upload or empty editors.
        d.instances.push_back({id, names[n], names[n], LLSD(), {}, false, true});
        Member m;
        m.instance = id;
        m.normal = {double(n) / double(names.size()), 0., 1. / double(names.size()), 1.};
        space.windows.push_back(m);
    }
}
void reflow()
{
    if (!runtime)
        return;
    auto *space = current();
    if (!space)
        return;
    const auto area = safeArea();
    const RPSpacesPolicy::Bounds bounds{area.mLeft, area.mBottom, area.mRight, area.mTop};
    RPModeManager::Snapshot next;
    next.captureUI();
    std::vector<RPSpacesPolicy::Placement> moving;
    std::vector<std::size_t> indices;
    std::vector<RPSpacesPolicy::Bounds> pinned;
    for (std::size_t n = 0; n < next.windows().size(); ++n)
    {
        auto &state = next.windows()[n];
        auto *w = state.handle.get();
        if (!w || !state.visible || state.minimized || !Providers::eligible(*w))
            continue;
        auto *instance = track(*w);
        if (!instance)
            continue;
        const auto found = std::find_if(space->windows.begin(), space->windows.end(),
                                        [&](const Member &member) { return member.instance == instance->id; });
        const auto b = state.rect;
        const auto normal = found == space->windows.end() || instance->pinned
                                ? RPSpacesPolicy::normalize({b.mLeft, b.mBottom, b.mRight, b.mTop}, bounds)
                                : found->normal;
        RPSpacesPolicy::Placement place{normal, w->getMinWidth(), w->getMinHeight(), {}};
        if (!RPSpacesPolicy::resolve(place, bounds))
        {
            message("A window cannot fit this display at its native minimum. Open Overview to minimize or "
                    "unpin it.");
            return;
        }
        if (instance->pinned)
        {
            pinned.push_back(place.rect);
            state.rect = LLRect(place.rect.left, place.rect.top, place.rect.right, place.rect.bottom);
        }
        else
        {
            moving.push_back(place);
            indices.push_back(n);
        }
    }
    if (!(pinned.empty() ? RPSpacesPolicy::solve(moving, bounds) : RPSpacesPolicy::solvePinned(moving, pinned, bounds)))
    {
        message("This display needs a more compact arrangement. Overview remains available; live contents "
                "and modes were kept.");
        return;
    }
    for (std::size_t n = 0; n < moving.size(); ++n)
    {
        const auto b = moving[n].rect;
        next.windows()[indices[n]].rect = LLRect(b.left, b.top, b.right, b.bottom);
    }
    // A display/HUD change arranges geometry only. Do not restore an old folder,
    // conversation, theme or mode over work the resident is currently doing.
    next.restoreUI(false, true);
    for (const auto &state : next.windows())
        if (auto *w = state.handle.get(); w && Providers::eligible(*w))
            if (auto *instance = track(*w))
                runtime->applied[instance->id] = w->aeloLayoutRect();
}
bool commit(const std::string &id)
{
    if (!runtime || !available())
        return false;
    auto &r = *runtime;
    auto *target = findSpace(r.doc, id);
    if (!target)
        return false;
    initializePreset(*target);
    if (target->theme != "inherit" &&
        (!AeloNativePremium::migrated(target->theme) || !AurexaShop::ownsTheme(target->theme)))
    {
        message("This space's local theme is unavailable. Choose Inherit theme in Edit space.");
        return false;
    }
    RPModeManager::Snapshot outgoing;
    outgoing.captureUI();
    std::vector<RPSpacesPolicy::Placement> places;
    std::vector<LLFloater *> windows;
    std::vector<Member *> members;
    places.reserve(target->windows.size());
    windows.reserve(target->windows.size());
    members.reserve(target->windows.size());
    std::vector<LLHandle<LLFloater>> prepared;
    for (auto &entry : target->windows)
    {
        auto *instance = findInstance(r.doc, entry.instance);
        if (!instance)
            continue;
        if (instance->pinned && instance->handle.get())
            continue;
        LLFloater *window = instance->handle.get();
        if (!window)
        {
            window = LLFloaterReg::findInstance(instance->registry, instance->key);
            if (!window && Providers::canOpen(instance->registry))
            {
                window = LLFloaterReg::getInstance(instance->registry, instance->key);
                if (window)
                    prepared.push_back(window->getHandle());
            }
            if (window)
                instance->handle = window->getHandle();
        }
        if (!window)
            continue; // Closed editors/private sessions remain Layout only, never recreated blank.
        if (!Providers::eligible(*window))
            continue;
        windows.push_back(window);
        members.push_back(&entry);
        places.push_back({entry.normal,
                          entry.minimized ? 1 : window->getMinWidth(),
                          entry.minimized ? 1 : window->getMinHeight(),
                          {}});
    }
    const auto area = safeArea();
    const RPSpacesPolicy::Bounds bounds{area.mLeft, area.mBottom, area.mRight, area.mTop};
    std::vector<RPSpacesPolicy::Bounds> pinned;
    for (const auto &i : r.doc.instances)
        if (i.pinned)
            if (auto *w = i.handle.get(); w && !w->isMinimized())
            {
                const auto b = w->getRect();
                RPSpacesPolicy::Placement p{RPSpacesPolicy::normalize({b.mLeft, b.mBottom, b.mRight, b.mTop}, bounds),
                                            w->getMinWidth(),
                                            w->getMinHeight(),
                                            {}};
                if (!RPSpacesPolicy::resolve(p, bounds))
                {
                    message("A pinned window does not fit this display. Resize or unpin it before switching.");
                    return false;
                }
                pinned.push_back(p.rect);
            }
    std::vector<RPSpacesPolicy::Placement> readable;
    std::vector<std::size_t> indices;
    for (std::size_t n = 0; n < places.size(); ++n)
    {
        if (members[n]->minimized)
            RPSpacesPolicy::resolve(places[n], bounds);
        else
        {
            readable.push_back(places[n]);
            indices.push_back(n);
        }
    }
    if (!(pinned.empty() ? RPSpacesPolicy::solve(readable, bounds)
                         : RPSpacesPolicy::solvePinned(readable, pinned, bounds)))
    {
        for (const auto &h : prepared)
            if (auto *w = h.get())
                w->setVisible(false);
        if (readable.size() <= 1)
        {
            message("A window or pinned arrangement cannot fit at this scale. Resize or unpin it; your "
                    "current arrangement was kept.");
            return false;
        }
        const auto epoch = r.epoch;
        LLNotificationsUtil::add(
            "GenericAlertYesCancel",
            LLSD().with("MESSAGE", "These windows do not fit at this scale. Use a compact arrangement with the first "
                                   "window open and the others minimized? Cancel keeps the current arrangement."),
            LLSD(), [epoch, id](const LLSD &note, const LLSD &response) {
                if (context(epoch) && LLNotificationsUtil::getSelectedOption(note, response) == 0)
                {
                    if (auto *s = findSpace(runtime->doc, id))
                    {
                        for (std::size_t n = 0; n < s->windows.size(); ++n)
                        {
                            s->windows[n].minimized = n != 0;
                            if (n == 0)
                                s->windows[n].normal = {0., 0., 1., 1.};
                        }
                        if (auto *ui = overview())
                            ui->closeFloater();
                        commit(id);
                    }
                }
                return false;
            });
        message("Choose a compact arrangement or cancel to keep your current windows.");
        return false;
    }
    for (std::size_t n = 0; n < readable.size(); ++n)
        places[indices[n]] = readable[n];
    // Resolve mode prompts before hiding or moving outgoing windows. The native
    // owner retains its own transaction and dirty-note confirmation.
    if (target->mode == "creator" && !RPCreatorMode::active())
    {
        RPCreatorMode::toggle();
        if (!RPCreatorMode::active() || RPCreatorMode::transitionPending())
        {
            r.pending = id;
            r.pendingAt = LLFrameTimer::getElapsedSeconds();
            message("Finish the Creator Mode confirmation to switch spaces.");
            return false;
        }
    }
    else if (target->mode == "roleplay" && RPCreatorMode::active())
    {
        RPCreatorMode::roleplay();
        if (RPCreatorMode::active() || RPCreatorMode::transitionPending())
        {
            r.pending = id;
            r.pendingAt = LLFrameTimer::getElapsedSeconds();
            message("Finish the mode confirmation to switch spaces.");
            return false;
        }
    }
    else if (target->mode == "roleplay" && !AurexaRP::enabled())
        AurexaRP::setEnabled(true);
    r.pending.clear();
    r.rollback = r.preparing == id ? r.preparation : outgoing;
    r.rollbackSpace = r.doc.selected;
    r.preparing.clear();
    auto next = outgoing;
    // The owner's single engine commits all geometry/visibility in this viewer
    // turn. Only workspace members are hidden; modal/notification state survives.
    for (auto &state : next.windows())
        if (auto *w = state.handle.get(); w && Providers::eligible(*w))
        {
            auto *instance = track(*w);
            state.visible = instance && instance->pinned;
            if (instance && instance->pinned)
            {
                const auto b = state.rect;
                RPSpacesPolicy::Placement p{RPSpacesPolicy::normalize({b.mLeft, b.mBottom, b.mRight, b.mTop}, bounds),
                                            w->getMinWidth(),
                                            w->getMinHeight(),
                                            {}};
                if (RPSpacesPolicy::resolve(p, bounds))
                    state.rect = LLRect(p.rect.left, p.rect.top, p.rect.right, p.rect.bottom);
            }
        }
    if (target->theme != "inherit")
    {
        AurexaShop::applyTheme(target->theme);
        if (gSavedSettings.getString("AurexaActivePremiumTheme") != target->theme)
        {
            r.pending = id;
            cancelSwitch();
            message("That theme is busy or unavailable. The layout change was cancelled.");
            return false;
        }
        r.targetTheme = target->theme;
    }
    else
        r.targetTheme.clear();
    r.restoring.clear();
    r.applied.clear();
    for (std::size_t n = 0; n < windows.size(); ++n)
    {
        auto *window = windows[n];
        const auto &entry = *members[n];
        const auto box = places[n].rect;
        window->aeloSetViewPercent(ll_round(entry.scale * 100.f));
        auto found = std::find_if(next.windows().begin(), next.windows().end(),
                                  [&](const auto &w) { return w.handle.get() == window; });
        RPModeManager::Snapshot::Window state{window->getHandle(), LLRect(box.left, box.top, box.right, box.bottom),
                                              true, entry.minimized, entry.docked};
        if (found == next.windows().end())
            next.windows().push_back(state);
        else
            *found = state;
        auto *instance = findInstance(r.doc, entry.instance);
        const LLSD stateData = entry.shared && instance ? instance->sharedState : entry.state;
        if (!Providers::restore(*window, stateData))
            r.restoring.emplace_back(entry.instance, stateData);
    }
    next.restoreUI(false, true);
    r.doc.selected = id;
    r.committedAt = LLFrameTimer::getElapsedSeconds();
    for (auto *window : windows)
        if (!window->isMinimized())
        {
            window->setFocus(true);
            break;
        }
    r.lastArea = safeArea();
    for (std::size_t n = 0; n < windows.size(); ++n)
        r.applied[members[n]->instance] = windows[n]->aeloLayoutRect();
    r.status = target->name + " · Mode: " + (target->mode == "none" ? "unchanged" : target->mode) +
               " · Theme: " + target->theme;
    changed();
    return true;
}
} // namespace
bool enabled()
{
    static LLCachedControl<bool> value(gSavedSettings, "RPSpacesEnabled", false);
    return value;
}
bool available()
{
    return gAgent.getID().notNull() && gAgent.getRegion() && LLStartUp::getStartupState() == STATE_STARTED &&
           !gAgentCamera.cameraMouselook() && !AeloPhoto::cameraMode() && !gFocusMgr.getMouseCapture() &&
           LLModalDialog::activeCount() == 0 && !RPCreatorMode::transitionPending();
}
bool overviewActive()
{
    auto *ui = overview();
    return enabled() && ui && ui->getVisible();
}
Document *document()
{
    ensure();
    return runtime ? &runtime->doc : nullptr;
}
Space *current()
{
    return runtime ? findSpace(runtime->doc, runtime->doc.selected) : nullptr;
}
const std::string &message()
{
    return runtime ? runtime->status : noMessage;
}
void message(const std::string &value)
{
    if (runtime)
        runtime->status = value;
}
LLRect safeArea()
{
    LLRect area = gFloaterView ? gFloaterView->getSnapRect() : LLRect();
    area.stretch(-24);
    area = RPTopBar::workspaceBounds(area);
    static LLCachedControl<bool> switcher(gSavedSettings, "RPSpacesSwitcher", true);
    if (enabled() && switcher())
        area.mBottom = llmax(area.mBottom, RPTopBar::actionHeight() + 54);
    return area;
}
void refreshWindows()
{
    if (!runtime || !gFloaterView)
        return;
    auto &d = runtime->doc;
    d.instances.erase(std::remove_if(d.instances.begin(), d.instances.end(),
                                     [](const Instance &i) { return !RPSpacesPolicy::userWindow(i.registry); }),
                      d.instances.end());
    for (auto &space : d.spaces)
        space.windows.erase(std::remove_if(space.windows.begin(), space.windows.end(),
                                           [&](const Member &m) { return !findInstance(d, m.instance); }),
                            space.windows.end());
    for (auto *view : *gFloaterView->getChildList())
        if (auto *w = dynamic_cast<LLFloater *>(view);
            w && Providers::eligible(*w) && (w->getVisible() || w->isMinimized()))
            track(*w);
}
void toggle()
{
    if (!available())
    {
        if (runtime)
            message("Finish the current modal, drag or Photo Studio session before opening Overview.");
        return;
    }
    LLFloaterReg::toggleInstance("aelo_spaces");
}
void saveCurrent()
{
    ensure();
    if (!runtime || !available())
        return;
    runtime->applied.clear();
    captureCurrent(true);
    message("Current arrangement saved on this account and computer.");
    changed();
}
bool select(const std::string &id)
{
    ensure();
    if (!runtime || !available())
        return false;
    auto &r = *runtime;
    r.demoStep = -1;
    captureCurrent(true);
    r.committedAt = -1.;
    r.rollbackPending = false;
    r.targetTheme.clear();
    r.pending.clear();
    r.preparing = id;
    r.preparation.captureUI();
    r.previousCreator = RPCreatorMode::active();
    r.previousRP = AurexaRP::enabled();
    r.previousTheme = gSavedSettings.getString("AurexaActivePremiumTheme");
    r.previousNativeTheme = gSavedPerAccountSettings.getString("AeloNativeThemeSelection");
    r.previousPremium = gSavedPerAccountSettings.getBOOL("AurexaUsePremiumTheme");
    return commit(id);
}
void cancelSwitch()
{
    if (!runtime)
        return;
    auto &r = *runtime;
    if (!r.pending.empty())
    {
        r.rollback = r.preparation;
        r.rollbackSpace = r.doc.selected;
        r.preparing.clear();
        r.rollbackPending = true;
    }
    else if (r.committedAt >= 0. && LLFrameTimer::getElapsedSeconds() - r.committedAt < 1.)
        r.rollbackPending = true;
    r.pending.clear();
    r.restoring.clear();
    if (r.rollbackPending)
    {
        message("Cancelling the space switch through its native mode owner…");
        if (RPCreatorMode::active() != r.previousCreator)
        {
            if (r.previousCreator)
                RPCreatorMode::toggle();
            else
                RPCreatorMode::leave(false);
        }
    }
}
bool cancelInteraction()
{
    if (!runtime || overviewActive() || !available())
        return false;
    if (runtime->demoStep >= 0)
    {
        cancelDemo();
        message("Spaces demo cancelled.");
        return true;
    }
    if (runtime->rollbackPending)
        return true;
    if (runtime->committedAt < 0. || F64(LLFrameTimer::getElapsedSeconds()) - runtime->committedAt >= 1.)
        return false;
    cancelSwitch();
    return true;
}
void cancelDemo()
{
    if (runtime)
        runtime->demoStep = -1;
}
void runDemo()
{
    ensure();
    if (!runtime || !available())
        return;
    refreshWindows();
    auto &r = *runtime;
    const auto *shopping = findSpace(r.doc, "shopping");
    unsigned count = 0;
    for (const auto &i : r.doc.instances)
        if (auto *w = i.handle.get(); w && w->getVisible() && !w->aeloWorkspaceHidden() && !w->isMinimized())
            ++count;
    if (count < 12 || !shopping || shopping->mode != "none" || shopping->theme != "inherit")
    {
        message("For the native demo, open twelve real windows and keep Shopping's mode/theme set to "
                "inherit. No substitute content will be created.");
        LLFloaterReg::showInstance("aelo_spaces");
        return;
    }
    if (auto *ui = overview())
        ui->closeFloater();
    r.demoStep = 0;
    r.demoAt = LLFrameTimer::getElapsedSeconds() + 1.;
    message("Spaces demo: crowded desktop, Overview, then your Shopping arrangement. Escape stops.");
}
void update()
{
    if (!enabled())
    {
        updateUI();
        if (runtime)
        {
            if (context(runtime->epoch))
                captureCurrent(true);
            for (auto &item : runtime->doc.instances)
                if (auto *w = item.handle.get(); w && w->aeloWorkspaceHidden())
                    w->setVisible(true);
            if (runtime->original.sameSession())
                runtime->original.restoreUI();
            shutdown(false);
        }
        return;
    }
    ensure();
    if (!runtime)
        return;
    auto &r = *runtime;
    if (r.account != gAgent.getID() || r.session != gAgent.getSessionID())
    {
        shutdown(false);
        return;
    }
    updateUI();
    const LLUUID region = gAgent.getRegion() ? gAgent.getRegion()->getRegionID() : LLUUID::null;
    if (r.region != region)
    {
        r.region = region;
        r.demoStep = -1;
        r.pending.clear();
        r.preparing.clear();
        r.rollbackPending = false;
        r.committedAt = -1.;
        r.restoring.clear();
        if (auto *ui = overview())
            ui->setVisible(false);
        AeloOriginMotion::overviewOwns = nullptr;
        AeloOriginMotion::overviewLayer = nullptr;
    }
    if (overviewActive() && (gAgentCamera.cameraMouselook() || AeloPhoto::cameraMode() || LLModalDialog::activeCount()))
    {
        if (auto *ui = overview())
            ui->closeFloater();
    }
    AeloOriginMotion::overviewOwns = overviewActive() ? owns : nullptr;
    AeloOriginMotion::overviewLayer = overviewActive() ? presentOverview : nullptr;
    if (!overviewActive())
        if (auto *ui = overview())
            ui->release(true);
    if (r.restoreOnLoad && available())
    {
        r.restoreOnLoad = false;
        commit(r.doc.selected);
    }
    if (!r.pending.empty() && available() && !RPCreatorMode::transitionPending())
    {
        const auto *space = findSpace(r.doc, r.pending);
        if (space && ((space->mode == "creator" && RPCreatorMode::active()) ||
                      (space->mode == "roleplay" && !RPCreatorMode::active())))
        {
            const auto id = r.pending;
            r.pending.clear();
            commit(id);
        }
        else
        {
            r.pending.clear();
            message("The mode change was cancelled. Your space is unchanged.");
        }
    }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (r.demoStep >= 0 && now >= r.demoAt && available())
    {
        if (r.demoStep == 0)
        {
            LLFloaterReg::showInstance("aelo_spaces");
            r.demoStep = 1;
            r.demoAt = now + 2.;
        }
        else
        {
            r.demoStep = -1;
            if (select("shopping"))
            {
                if (auto *ui = overview())
                    ui->closeFloater();
                message("Native Spaces demo finished in Shopping. No timing result was inferred.");
            }
        }
    }
    if (r.rollbackPending && !RPCreatorMode::transitionPending() && available())
    {
        r.rollbackPending = false;
        if (RPCreatorMode::active() != r.previousCreator)
        {
            message("The native mode owner kept its current mode. Your space was not changed again.");
            return;
        }
        if (AurexaRP::enabled() != r.previousRP)
            AurexaRP::setEnabled(r.previousRP);
        if (!r.targetTheme.empty() && gSavedSettings.getString("AurexaActivePremiumTheme") == r.targetTheme)
        {
            gSavedPerAccountSettings.setString("AeloNativeThemeSelection", r.previousNativeTheme);
            gSavedPerAccountSettings.setBOOL("AurexaUsePremiumTheme", r.previousPremium);
            gSavedSettings.setString("AurexaActivePremiumTheme", r.previousTheme);
            AurexaTheme::apply();
        }
        r.rollback.restoreUI(false, true);
        r.doc.selected = r.rollbackSpace;
        r.committedAt = -1.;
        r.lastArea = safeArea();
        message("Space switch cancelled.");
        changed();
        return;
    }
    if (!r.pending.empty() && now - r.pendingAt > 120.)
    {
        r.pending.clear();
        message("Space switch timed out. Your current arrangement was kept.");
    }
    const auto area = safeArea();
    if (r.lastArea.isEmpty())
        r.lastArea = area;
    else if (area != r.lastArea && available() && !overviewActive() && r.pending.empty() && now - r.committedAt > 1.)
    {
        r.lastArea = area;
        reflow();
    }
    if (!r.restoring.empty() && now >= r.retryAt)
    {
        r.retryAt = now + .25;
        for (auto it = r.restoring.begin(); it != r.restoring.end();)
        {
            auto *i = findInstance(r.doc, it->first);
            auto *w = i ? i->handle.get() : nullptr;
            if (!w || Providers::restore(*w, it->second) || now - r.committedAt > 30.)
                it = r.restoring.erase(it);
            else
                ++it;
        }
    }
    static LLCachedControl<bool> corner(gSavedSettings, "RPSpacesHotCorner", false);
    if (corner && gViewerWindow)
    {
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(gFloaterView, &x, &y);
        const auto area = gFloaterView->getLocalRect();
        const bool inside = x <= 8 && y >= area.mTop - 8;
        if (!inside)
        {
            r.cornerAt = -1.;
            r.cornerArmed = true;
        }
        else if (r.cornerArmed && available() && !overviewActive())
        {
            if (r.cornerAt < 0.)
                r.cornerAt = now;
            if (now - r.cornerAt >= .65)
            {
                r.cornerArmed = false;
                toggle();
            }
        }
        else
            r.cornerAt = -1.;
    }
}
void releaseGL()
{
    AeloOriginMotion::overviewOwns = nullptr;
    AeloOriginMotion::overviewLayer = nullptr;
    if (auto *ui = overview())
    {
        ui->release();
        ui->setVisible(false);
    }
}
void shutdown(bool capture)
{
    if (LLFloaterReg::findInstance("aelo_spaces_switcher"))
        LLFloaterReg::destroyInstance("aelo_spaces_switcher");
    AeloOriginMotion::overviewOwns = nullptr;
    AeloOriginMotion::overviewLayer = nullptr;
    if (auto *ui = overview())
    {
        ui->release(true);
        ui->setVisible(false);
    }
    if (runtime && runtime->loaded)
    {
        if (capture && context(runtime->epoch))
            captureCurrent(true);
        Store::write(runtime->path, serialize(runtime->doc), [](bool, std::string) {});
    }
    ++generation;
    runtime.reset();
}
void create(const std::string &name)
{
    ensure();
    if (!runtime || name.empty() || name.size() > 60 || runtime->doc.spaces.size() >= RPSpacesPolicy::maxSpaces)
        return;
    captureCurrent(true);
    Space space;
    do
    {
        space.id = "space-" + std::to_string(++runtime->doc.serial);
    } while (findSpace(runtime->doc, space.id));
    space.name = name;
    if (auto *source = current())
        space.windows = source->windows;
    runtime->doc.spaces.push_back(space);
    runtime->doc.selected = space.id;
    changed();
}
void duplicate()
{
    if (auto *s = current())
    {
        const auto name = s->name + " copy";
        create(name.substr(0, 60));
    }
}
void rename(const std::string &name)
{
    if (auto *s = current(); s && !name.empty() && name.size() <= 60)
    {
        s->name = name;
        changed();
    }
}
void edit(const std::string &name, const std::string &icon, const std::string &color, const std::string &mode,
          bool bindTheme)
{
    auto *s = current();
    if (!s || name.empty() || name.size() > 60 || icon.size() > 24 || color.size() > 24)
        return;
    if (mode != "none" && mode != "creator" && mode != "roleplay")
        return;
    s->name = name;
    s->icon = icon;
    s->color = color;
    s->mode = mode;
    s->theme = bindTheme ? gSavedSettings.getString("AurexaActivePremiumTheme") : "inherit";
    if (s->theme.empty() || !AeloNativePremium::migrated(s->theme))
        s->theme = "inherit";
    changed();
}
void erase()
{
    if (!runtime || runtime->doc.spaces.size() <= 1)
        return;
    const auto epoch = runtime->epoch;
    const auto id = runtime->doc.selected;
    LLNotificationsUtil::add(
        "GenericAlertYesCancel",
        LLSD().with("MESSAGE", "Delete this saved space? Its windows, drafts and inventory items will stay intact."),
        LLSD(), [epoch, id](const LLSD &note, const LLSD &response) {
            if (context(epoch) && LLNotificationsUtil::getSelectedOption(note, response) == 0)
            {
                auto &list = runtime->doc.spaces;
                list.erase(std::remove_if(list.begin(), list.end(), [&](const Space &s) { return s.id == id; }),
                           list.end());
                if (runtime->doc.selected == id)
                    runtime->doc.selected = list.front().id;
                changed();
            }
            return false;
        });
}
void reorderSpace(int direction)
{
    if (!runtime)
        return;
    auto &list = runtime->doc.spaces;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].id == runtime->doc.selected)
        {
            const auto n = S32(i) + direction;
            if (n >= 0 && n < S32(list.size()))
            {
                std::swap(list[i], list[std::size_t(n)]);
                changed();
            }
            return;
        }
}
void pin(const std::string &id)
{
    if (runtime)
        if (auto *i = findInstance(runtime->doc, id))
        {
            i->pinned = !i->pinned;
            changed();
        }
}
void minimize(const std::string &id)
{
    if (runtime)
        if (auto *i = findInstance(runtime->doc, id))
            if (auto *w = i->handle.get())
            {
                w->setMinimized(!w->isMinimized());
                changed();
            }
}
void close(const std::string &id)
{
    if (runtime)
        if (auto *i = findInstance(runtime->doc, id))
            if (auto *w = i->handle.get())
            {
                if (w->aeloWorkspaceHidden())
                    w->setVisible(true);
                w->closeFloater();
            }
}
void activate(const std::string &id, const LLRect &card)
{
    if (!runtime)
        return;
    auto *i = findInstance(runtime->doc, id);
    if (!i)
        return;
    auto *w = i->handle.get();
    if (!w && Providers::canOpen(i->registry))
    {
        w = LLFloaterReg::getInstance(i->registry, i->key);
        if (w)
            i->handle = w->getHandle();
    }
    if (!w)
    {
        message("That editor or private session has closed. Open it normally to recover its native contents.");
        return;
    }
    if (auto *ui = overview())
        ui->closeFloater();
    w->setMinimized(false);
    w->setVisible(true);
    if (gFloaterView)
        gFloaterView->adjustToFitScreen(w, false);
    w->setFrontmost(true);
    w->setFocus(true);
    if (!card.isEmpty())
        w->aeloAnimateFrom(card);
}
void membership(const std::string &id, const std::string &target, bool move, bool shared)
{
    if (!runtime)
        return;
    auto *instance = findInstance(runtime->doc, id);
    auto *space = findSpace(runtime->doc, target);
    if (!instance || !space || space->windows.size() >= RPSpacesPolicy::maxWindows)
        return;
    Member value;
    value.instance = id;
    value.shared = shared;
    if (auto *w = instance->handle.get())
        value = member(*instance, *w);
    value.shared = shared;
    if (move)
        for (auto &s : runtime->doc.spaces)
            s.windows.erase(
                std::remove_if(s.windows.begin(), s.windows.end(), [&](const Member &m) { return m.instance == id; }),
                s.windows.end());
    if (std::none_of(space->windows.begin(), space->windows.end(), [&](const Member &m) { return m.instance == id; }))
        space->windows.push_back(value);
    changed();
}
void reorderWindow(const std::string &id, std::size_t index)
{
    if (!runtime || index >= runtime->doc.instances.size())
        return;
    auto &list = runtime->doc.instances;
    auto i = std::find_if(list.begin(), list.end(), [&](const Instance &item) { return item.id == id; });
    if (i == list.end())
        return;
    auto copy = *i;
    list.erase(i);
    list.insert(list.begin() + std::ptrdiff_t(std::min(index, list.size())), std::move(copy));
    changed();
}
void exportCurrent()
{
    if (!runtime)
        return;
    captureCurrent(true);
    const auto data = serialize(runtime->doc, true, runtime->doc.selected);
    const auto epoch = runtime->epoch;
    LLFilePickerReplyThread::startPicker(
        [data, epoch](const std::vector<std::string> &files, auto, auto) {
            if (files.empty() || !context(epoch))
                return;
            Store::write(
                files.front(), data,
                [epoch](bool ok, std::string error) {
                    if (context(epoch))
                        message(ok ? "Layout and tabs exported. Private targets, selections and images "
                                     "stayed on this account."
                                   : error);
                },
                false);
        },
        LLFilePicker::FFSAVE_XML, "Aelo-space.xml");
}
void importFile()
{
    ensure();
    if (!runtime)
        return;
    const auto epoch = runtime->epoch;
    LLFilePickerReplyThread::startPicker(
        [epoch](const std::vector<std::string> &files, auto, auto) {
            if (files.empty() || !context(epoch))
                return;
            Store::read(files.front(), true, [epoch](bool ok, Document imported, std::string error) {
                if (!context(epoch))
                    return;
                if (!ok)
                {
                    message(error);
                    return;
                }
                auto &d = runtime->doc;
                if (d.spaces.size() + imported.spaces.size() > RPSpacesPolicy::maxSpaces ||
                    d.instances.size() + imported.instances.size() > RPSpacesPolicy::maxInstances)
                {
                    message("This import exceeds the local space/window limit.");
                    return;
                }
                std::map<std::string, std::string> mapping;
                for (auto &i : imported.instances)
                {
                    const auto old = i.id;
                    do
                    {
                        i.id = "window-" + std::to_string(++d.serial);
                    } while (findInstance(d, i.id));
                    mapping[old] = i.id;
                    d.instances.push_back(std::move(i));
                }
                for (auto &s : imported.spaces)
                {
                    do
                    {
                        s.id = "space-" + std::to_string(++d.serial);
                    } while (findSpace(d, s.id));
                    for (auto &w : s.windows)
                        w.instance = mapping[w.instance];
                    d.spaces.push_back(std::move(s));
                }
                message("Imported layout and tabs. Select the space to review its visible mode/theme binding.");
                changed();
            });
        },
        LLFilePicker::FFLOAD_XML, false);
}
} // namespace RPSpaces
