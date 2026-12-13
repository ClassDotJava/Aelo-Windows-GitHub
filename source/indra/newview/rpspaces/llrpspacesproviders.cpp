/** State remains with its native owner, including live conversation drafts. LGPL-2.1-only */
#include "llrpspacesproviders.h"
#include "llfloaterimcontainer.h"
#include "llfolderview.h"
#include "llfolderviewmodelinventory.h"
#include "llimview.h"
#include "llinventorymodel.h"
#include "llinventorypanel.h"
#include "llmediactrl.h"
#include "llmodaldialog.h"
#include "llpanelmaininventory.h"
#include "llscrollcontainer.h"
#include "lltabcontainer.h"
#include "llviewerprecompiledheaders.h"
#include "rpcreatormode/llrpcreatormode.h"
#include <array>

namespace RPSpaces::Providers
{
namespace
{
constexpr std::array tabNames{"inventory filter tabs", "tabs",          "preferences_tabs", "profile_tabs",
                              "appearance_tabs",       "conversations", "creator_tabs"};
LLTabContainer *tabs(LLFloater &window)
{
    std::array<LLView *, 512> stack{};
    std::size_t count = 1, visited = 0;
    stack[0] = &window;
    while (count && visited++ < 512)
    {
        auto *view = stack[--count];
        if (std::find(tabNames.begin(), tabNames.end(), view->getName()) != tabNames.end())
            if (auto *tab = dynamic_cast<LLTabContainer *>(view))
                return tab;
        for (auto *child : *view->getChildList())
        {
            if (count == stack.size())
                return nullptr;
            stack[count++] = child;
        }
    }
    return nullptr;
}
LLPanelMainInventory *inventory(LLFloater &window)
{
    const auto &n = window.getInstanceName();
    if (n != "inventory" && n != "aurexa_inventory" && n != "inventory_secondary")
        return nullptr;
    return window.findChild<LLPanelMainInventory>("panel_main_inventory", true);
}
} // namespace
bool eligible(LLFloater &w)
{
    if (w.getInstanceName() == "build" && RPCreatorMode::active())
        return false;
    if (dynamic_cast<LLModalDialog *>(&w) || w.getIsChrome() || w.getHost())
        return false;
    const auto &name = w.getInstanceName();
    return RPSpacesPolicy::userWindow(name);
}
bool canOpen(const std::string &registry)
{
    // A layout import cannot invoke an upload, payment, editor or arbitrary
    // keyed command. Missing private sessions remain honest placeholders.
    constexpr std::array safe{"inventory",
                              "aelo_inventory_flow",
                              "aurexa_inventory",
                              "people",
                              "preferences",
                              "places",
                              "destinations",
                              "minimap",
                              "aurexa_home",
                              "aurexa_theme",
                              "aurexa_graphics",
                              "aurexa_environment",
                              "aurexa_creator",
                              "nearby_chat",
                              "im_container",
                              "aurexa_shop",
                              "aelo_outfit_catalog",
                              "aelo_go_to",
                              "aurexa_pose",
                              "build"};
    return std::find(safe.begin(), safe.end(), registry) != safe.end();
}
bool supports(LLFloater &w)
{
    return inventory(w) || tabs(w) || w.getInstanceName() == "im_container";
}
bool media(LLFloater &w)
{
    const auto &n = w.getInstanceName();
    if (n.find("media") != std::string::npos || n.find("watch") != std::string::npos || n == "aurexa_shop")
        return true;
    std::array<LLView *, 256> stack{};
    std::size_t count = 1, visited = 0;
    stack[0] = &w;
    while (count)
    {
        if (++visited > 1024)
            return true;
        auto *view = stack[--count];
        if (!view->getVisible())
            continue;
        if (dynamic_cast<LLMediaCtrl *>(view))
            return true;
        for (auto *child : *view->getChildList())
        {
            if (count == stack.size())
                return true;
            stack[count++] = child;
        }
    }
    return false;
}
LLSD capture(LLFloater &window)
{
    LLSD state;
    if (auto *tab = tabs(window))
        if (auto *panel = tab->getCurrentPanel())
            state["tab"] = panel->getName();
    if (auto *conversations = dynamic_cast<LLFloaterIMContainer *>(&window))
        state["conversation"] = conversations->getSelectedSession();
    if (auto *owner = inventory(window))
    {
        state["single_folder"] = owner->isSingleFolderMode();
        state["folder"] = owner->getSingleFolderViewRoot();
        state["view"] = owner->isGalleryViewMode() ? 1 : owner->isCombinationViewMode() ? 2 : 0;
        if (auto *panel = owner->getActivePanel())
        {
            state["selection"] = LLUUID::null;
            const auto selected = panel->getSelectedItems();
            if (!selected.empty())
                if (auto *model =
                        dynamic_cast<LLFolderViewModelItemInventory *>((*selected.begin())->getViewModelItem()))
                    state["selection"] = model->getUUID();
            if (auto *scroll = panel->getScrollableContainer())
                state["scroll_y"] = scroll->getDocPosVertical();
        }
    }
    return state;
}
bool restore(LLFloater &window, const LLSD &state)
{
    bool ready = true;
    if (auto *tab = tabs(window); tab && state["tab"].isString())
    {
        // selectTabByName uses tab labels in this SDK. Resolve the stable panel
        // name first and select its native panel instead of localizing IDs.
        if (auto *panel = tab->getPanelByName(state["tab"].asString()))
            tab->selectTabPanel(panel);
    }
    if (auto *owner = inventory(window))
    {
        if (state["single_folder"].isBoolean() && state["single_folder"].asBoolean() != owner->isSingleFolderMode())
            owner->toggleViewMode();
        if (state["view"].isInteger())
            owner->setViewMode(LLPanelMainInventory::EViewModeType(llclamp(state["view"].asInteger(), 0, 2)));
        const LLUUID folder = state["folder"].asUUID();
        if (state["single_folder"].asBoolean() && folder.notNull())
        {
            if (gInventory.getCategory(folder))
                owner->setSingleFolderViewRoot(folder);
            else
                ready = false;
        }
        if (auto *panel = owner->getActivePanel())
        {
            const LLUUID selection = state["selection"].asUUID();
            if (selection.notNull())
            {
                if (gInventory.getObject(selection))
                    panel->setSelection(selection, false);
                else
                    ready = false;
            }
            else if (state["selection"].isUUID())
                panel->clearSelection();
            // Selection anchors survive asynchronous filter/reflow better than
            // raw scroll offsets; use the native owner after its model is ready.
            if (ready && selection.notNull())
                owner->scrollToInvPanelSelection();
            else if (ready && state["scroll_y"].isInteger())
                if (auto *scroll = panel->getScrollableContainer())
                {
                    const auto viewport = scroll->getContentWindowRect();
                    const S32 height = scroll->getScrolledViewRect().getHeight();
                    const S32 y = llclamp(state["scroll_y"].asInteger(), 0, llmax(0, height - viewport.getHeight()));
                    const S32 x = scroll->getDocPosHorizontal();
                    scroll->scrollToShowRect(
                        LLRect(x, height - y, x + viewport.getWidth(), height - y - viewport.getHeight()));
                }
        }
    }
    if (auto *conversations = dynamic_cast<LLFloaterIMContainer *>(&window);
        conversations && state["conversation"].isUUID())
    {
        const auto id = state["conversation"].asUUID();
        if (id.isNull() || LLIMModel::getInstance()->findIMSession(id))
            conversations->selectConversationPair(id, true, false);
        // Never recreate a closed private session or send a new IM from a layout.
    }
    return ready;
}
std::string hint(LLFloater &window)
{
    if (media(window))
        return "Media preview unavailable";
    if (auto *owner = inventory(window))
    {
        const auto name = owner->getLocalizedRootName();
        return name.empty() ? "Inventory" : name;
    }
    if (window.getInstanceName() == "im_container")
        return "Conversations · drafts stay with this window";
    return supports(window) ? "Tabs stay with this window" : "Layout only";
}
} // namespace RPSpaces::Providers
