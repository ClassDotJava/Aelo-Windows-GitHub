// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llaurexarpinventorybatch.h"
#include "llagent.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "llfolderviewitem.h"
#include "llfolderviewmodelinventory.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "llinventorypanel.h"
#include "lllineeditor.h"
#include "llnotificationsutil.h"
#include "llpanel.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llsdutil.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewermenufile.h"
#include "llfile.h"
#include "workqueue.h"

#include <deque>
#include <cctype>
#include <unordered_set>

namespace AeloPackaging
{
struct Entry
{
    LLUUID id;
    std::string name, path;
    U32 permission = 0;
    bool folder = false, complete = true, link = false, empty = false, notecard = false;
};

struct Issue { LLUUID id; std::string title, detail; };
struct Report
{
    std::vector<Issue> issues;
    std::vector<LLUUID> demos;
    std::string text;
};

inline bool token(std::string_view source, std::string_view word)
{
    const auto letter = [](unsigned char c) { return std::isalnum(c) != 0; };
    std::size_t next = 0;
    while ((next = source.find(word, next)) != std::string_view::npos)
    {
        const auto end = next + word.size();
        if ((!next || !letter(source[next - 1])) && (end == source.size() || !letter(source[end]))) return true;
        next = end;
    }
    return false;
}

inline std::string permissions(const Entry& item)
{
    if (item.folder) return "Folder";
    if (!item.complete || item.link) return "Unknown";
    return std::string(item.permission & PERM_COPY ? "Copy" : "No copy") + " · " +
        (item.permission & PERM_MODIFY ? "Modify" : "No modify") + " · " +
        (item.permission & PERM_TRANSFER ? "Transfer" : "No transfer");
}

inline Report check(const std::vector<Entry>& entries, const std::string& mode, bool truncated)
{
    Report report;
    std::unordered_set<std::string> names;
    std::array<bool, 5> fits{};
    constexpr std::array<std::string_view, 5> sizes{"xs", "s", "m", "l", "xl"};
    bool notecard = false, hud = false, demoPresent = false;
    const auto add = [&](const Entry& item, std::string title)
    { report.issues.push_back({item.id, std::move(title), item.path + item.name}); };
    for (const auto& item : entries)
    {
        auto name = item.name;
        LLStringUtil::toLower(name);
        auto path = item.path;
        LLStringUtil::toLower(path);
        if (!names.insert(path + name).second) add(item, "Duplicate name in this folder");
        if (!item.complete) { add(item, "Inventory data still loading"); continue; }
        if (item.folder)
        {
            if (item.empty) add(item, "Empty folder");
            continue;
        }
        if (item.link) { add(item, "Inventory link in delivery"); continue; }
        if (name.empty() || name == "object" || name.starts_with("untitled")) add(item, "Give this item a product name");
        notecard |= item.notecard;
        if (item.notecard) continue;
        hud |= token(name, "hud");
        const bool demo = token(name, "demo");
        demoPresent |= demo;
        if (demo && mode != "demo" && !token(path, "demo"))
        {
            add(item, "Demo in the full package");
            report.demos.push_back(item.id);
        }
        if (demo && mode != "demo") continue;
        if ((mode == "fatpack" || mode == "body" || mode == "hud" || mode == "decor") && !(item.permission & PERM_COPY))
            add(item, "Template expects a copyable item");
        if (mode == "decor" && !(item.permission & PERM_MODIFY)) add(item, "Decor template expects Modify");
        for (std::size_t i = 0; i < fits.size(); ++i) fits[i] |= token(name, sizes[i]);
    }
    const auto missing = [&](std::string value)
        { report.issues.push_back({{}, std::move(value), "Review your delivery draft"}); };
    if (truncated) missing("Only part of the package could be checked");
    if (!notecard && mode != "single") missing("Instructions or unpacker could not be verified");
    if (mode == "hud" && !hud) missing("HUD could not be verified by name");
    if (mode == "demo" && !demoPresent) missing("Demo label could not be verified");
    if (mode == "body" && std::count(fits.begin(), fits.end(), true) < 2) missing("Review the body-fit variants");
    if (mode == "fatpack")
        for (std::size_t i = 0; i < fits.size(); ++i)
            if (!fits[i])
            {
                auto size = std::string(sizes[i]);
                LLStringUtil::toUpper(size);
                missing("Size " + size + " could not be verified");
            }
    report.text = "Product Packaging checklist\n" + std::to_string(entries.size()) + " draft entries\n\n";
    for (const auto& issue : report.issues) report.text += issue.title + " - " + issue.detail + '\n';
    if (report.issues.empty()) report.text += "No checks flagged.\n";
    report.text += "\nBuyer preview\n";
    for (const auto& entry : entries) report.text += entry.path + entry.name + "  [" + permissions(entry) + "]\n";
    return report;
}

class Panel final : public LLPanel
{
public:
    explicit Panel(const LLPanel::Params& params) : LLPanel(params) {}
    static void addTab(LLTabContainer& tabs)
    {
        if (!gSavedSettings.getBOOL("AeloPackagingAssistant")) return;
        auto panel = std::make_unique<Panel>(LLPanel::Params());
        if (!panel->buildFromFile("panel_aelo_packaging.xml")) return;
        tabs.addTabPanel(LLTabContainer::TabPanelParams().panel(panel.release()).label("Packaging"));
    }

    bool postBuild() override
    {
        const auto click = [this](const char* name, auto callback)
        { getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); }); };
        click("pack_selected", [this]
        {
            useFolder(inventorySelection());
        });
        click("pack_inventory", [] { LLInventoryPanel::getActiveInventoryPanel(true); });
        click("pack_add", [this] { addToDraft(inventorySelection()); });
        click("pack_scan", [this] {
            if (mFolder.isNull()) { status("Choose the delivery folder first."); return; }
            getChild<LLTabContainer>("pack_views")->selectTabByName("pack_checks");
            startScan();
        });
        click("pack_find", [this] { findItem(); });
        click("pack_review", [this] { planMoves(); });
        click("pack_back", [this] { mShowingPlan = false; mPage = 0; render(); });
        click("pack_apply", [this] { apply(); });
        click("pack_undo", [this] { undo(); });
        click("pack_export", [this] { exportReport(); });
        click("pack_next", [this] { ++mPage; render(); });
        click("pack_prev", [this] { if (mPage) --mPage; render(); });
        getChild<LLTabContainer>("pack_views")->setCommitCallback([this](LLUICtrl*, const LLSD&){mPage = 0; render();});
        getChild<LLComboBox>("pack_template")->setCommitCallback([this](LLUICtrl*, const LLSD&){if (mFolder.notNull()) startScan();});
        for (const char* name : {"pack_draft_rows", "pack_check_rows", "pack_buyer_rows"})
            getChild<LLScrollListCtrl>(name)->setDoubleClickCallback([this] { findItem(); });
        getChild<LLTabContainer>("pack_views")->selectTabByName("pack_builder");
        getChild<LLComboBox>("pack_template")->setValue("fatpack");
        mBuilt = true;
        render();
        return true;
    }

    bool handleDragAndDrop(S32, S32, MASK, bool drop, EDragAndDropType type, void* data,
                           EAcceptance* accept, std::string& tooltip) override
    {
        *accept = ACCEPT_NO;
        if (!data || !gInventory.isInventoryUsable()) return true;
        if (type == DAD_CATEGORY)
        {
            const auto* folder = static_cast<const LLInventoryCategory*>(data);
            if (!RPInventory::ordinaryDestination(folder->getUUID())) return true;
            *accept = ACCEPT_YES_COPY_SINGLE;
            if (drop) useFolder(folder->getUUID());
        }
        else if (mFolder.notNull() && type > DAD_NONE && type < DAD_COUNT && type != DAD_ROOT_CATEGORY && type != DAD_LINK)
        {
            const auto* item = static_cast<const LLInventoryItem*>(data);
            const auto* known = gInventory.getItem(item->getUUID());
            if (!known || known->getIsLinkType() || known->getPermissions().getOwner() != gAgent.getID() ||
                !gInventory.isObjectDescendentOf(known->getUUID(), gInventory.getRootFolderID())) return true;
            *accept = ACCEPT_YES_COPY_SINGLE;
            tooltip = "Add to the draft for review";
            if (drop) addToDraft(known->getUUID());
        }
        return true;
    }

    void draw() override
    {
        if (!sameSession())
        {
            mAccount = gAgent.getID();
            mSession = gAgent.getSessionID();
            ++mGeneration;
            mFolder.setNull();
            mEntries.clear();
            mAdded.clear();
            mPending.clear();
            mUndo.clear();
            mPlans.clear();
            mPlanRows.clear();
            mDemoSources.clear();
            mShowingPlan = false;
            mCompletionNote.clear();
            mReport = {};
            mBusy = false;
            loadUndo();
            render();
        }
        if (!mPending.empty()) scanSlice();
        LLPanel::draw();
    }

private:
    struct Folder { LLUUID id; std::string path; std::size_t item = 0, child = 0; bool started = false, requested = false; };
    struct Applied { RPInventory::MovePlan plan; RPInventory::Move move; };
    static constexpr std::size_t scanLimit = 5000, pageSize = 100;
    void status(const std::string& message) { getChild<LLTextBox>("pack_status")->setText(message); }
    bool sameSession() const { return mAccount == gAgent.getID() && mSession == gAgent.getSessionID(); }

    LLUUID inventorySelection() const
    {
        const auto* panel = LLInventoryPanel::getActiveInventoryPanel(false);
        if (!panel) return {};
        const auto selections = panel->getSelectedItems();
        if (selections.size() != 1) return {};
        const auto* row = dynamic_cast<const LLFolderViewModelItemInventory*>((*selections.begin())->getViewModelItem());
        return row ? row->getUUID() : LLUUID::null;
    }

    std::string_view view() const
    {
        const auto* panel = getChild<LLTabContainer>("pack_views")->getCurrentPanel();
        if (!panel) return "pack_builder";
        return panel->getName() == "pack_buyer" ? "pack_buyer" :
            panel->getName() == "pack_checks" ? "pack_checks" : "pack_builder";
    }

    LLScrollListCtrl* rows() const
    {
        const auto mode = view();
        return getChild<LLScrollListCtrl>(mode == "pack_checks" ? "pack_check_rows" :
            mode == "pack_buyer" ? "pack_buyer_rows" : "pack_draft_rows");
    }

    void findItem()
    {
        const auto* row = rows()->getFirstSelected();
        if (!row) { status("Select a package item or check first."); return; }
        if (row->getUUID().isNull())
        {
            LLInventoryPanel::getActiveInventoryPanel(true);
            getChild<LLTabContainer>("pack_views")->selectTabByName("pack_builder");
            status("Select the missing item in Inventory, then choose Add selected item.");
            return;
        }
        if (auto* panel = LLInventoryPanel::getActiveInventoryPanel(true)) panel->setSelection(row->getUUID(), true);
    }

    void addToDraft(const LLUUID& id)
    {
        const auto* item = gInventory.getItem(id);
        if (mBusy || mFolder.isNull() || !item || item->getIsLinkType() ||
            item->getPermissions().getOwner() != gAgent.getID() ||
            !gInventory.isObjectDescendentOf(id, gInventory.getRootFolderID()))
        {
            status("Choose a delivery folder and an owned inventory item to add.");
            return;
        }
        if (gInventory.isObjectDescendentOf(id, mFolder) || mAdded.contains(id))
        {
            status("This item is already in the draft.");
            return;
        }
        if (mAdded.size() >= 500) { status("The draft can hold 500 additions."); return; }
        mAdded.insert(id);
        startScan();
    }

    void useFolder(const LLUUID& id)
    {
        if (mBusy && mShowingPlan) return;
        if (!RPInventory::ordinaryDestination(id)) { status("Choose an ordinary folder you own."); return; }
        mCompletionNote.clear();
        mFolder = id;
        mAdded.clear();
        startScan();
    }

    void startScan()
    {
        if (mBusy && mShowingPlan) return;
        if (!RPInventory::ordinaryDestination(mFolder)) { status("Choose a loaded inventory folder you own."); return; }
        const auto* folder = gInventory.getCategory(mFolder);
        getChild<LLTextBox>("pack_folder")->setText(folder->getName());
        ++mGeneration;
        mPage = 0;
        mEntries.clear();
        mReport = {};
        mPlans.clear();
        mPlanRows.clear();
        mDemoSources.clear();
        mShowingPlan = false;
        mDemoFolder.setNull();
        mPending.clear();
        mPending.push_back({mFolder, {}});
        mBusy = true;
        mPartial = false;
        mFetchUntil = LLFrameTimer::getElapsedSeconds() + 20.;
        status("Loading the delivery folder and running checks…");
        render();
    }

    void scanSlice()
    {
        std::size_t waiting = 0;
        for (int budget = 0; budget < 100 && !mPending.empty() && waiting < mPending.size(); ++budget)
        {
            if (mEntries.size() >= scanLimit || mPending.size() >= scanLimit)
            {
                mPartial = true;
                mPending.clear();
                break;
            }
            auto& folder = mPending.front();
            const auto* category = gInventory.getCategory(folder.id);
            if (!category || !RPInventory::ordinaryDestination(folder.id)) { mPending.pop_front(); continue; }
            const bool complete = gInventory.isCategoryComplete(folder.id);
            if (!folder.started && !complete && LLFrameTimer::getElapsedSeconds() < mFetchUntil)
            {
                if (!folder.requested)
                {
                    gInventory.fetchDescendentsOf(folder.id);
                    folder.requested = true;
                }
                auto pending = std::move(folder);
                mPending.pop_front();
                mPending.push_back(std::move(pending));
                ++waiting;
                continue;
            }
            waiting = 0;
            LLInventoryModel::cat_array_t* categories = nullptr;
            LLInventoryModel::item_array_t* items = nullptr;
            gInventory.getDirectDescendentsOf(folder.id, categories, items);
            if (!folder.started)
            {
                folder.started = true;
                const bool empty = (!categories || categories->empty()) && (!items || items->empty());
                mPartial |= !complete;
                if (folder.id != mFolder) mEntries.push_back({folder.id, category->getName(), folder.path, 0, true, complete, false, empty});
            }
            if (items && folder.item < items->size())
            {
                if (const auto& item = (*items)[folder.item++]; item && item->getPermissions().getOwner() == mAccount)
                    addItem(*item, folder.path + (folder.id == mFolder ? "" : category->getName() + " / "));
                continue;
            }
            if (categories && folder.child < categories->size())
            {
                const auto child = (*categories)[folder.child++];
                if (child && child->getUUID() != folder.id && folder.path.size() < 1000)
                {
                    if (folder.id == mFolder && LLStringUtil::compareInsensitive(child->getName(), "Demo") == 0)
                        mDemoFolder = child->getUUID();
                    mPending.push_back({child->getUUID(), folder.path + (folder.id == mFolder ? "" : category->getName() + " / ")});
                }
                else mPartial = true;
                continue;
            }
            mPending.pop_front();
        }
        if (!mPending.empty()) return;
        for (const auto& id : mAdded)
        {
            const auto* item = gInventory.getItem(id);
            if (item && item->getPermissions().getOwner() == mAccount &&
                !gInventory.isObjectDescendentOf(id, mFolder) && mEntries.size() < scanLimit) addItem(*item, {});
        }
        const auto main = LL::WorkQueue::getInstance("mainloop");
        const auto worker = LL::WorkQueue::getInstance("General");
        const auto handle = getHandle();
        const auto mode = getChild<LLComboBox>("pack_template")->getValue().asString();
        const auto ticket = mGeneration;
        if (!main || !worker || !main->postTo(worker, [entries = mEntries, mode, incomplete = mPartial]
            { return check(entries, mode, incomplete); }, [handle, ticket](const Report& report)
            {
                auto* panel = dynamic_cast<Panel*>(handle.get());
                if (!panel || panel->mGeneration != ticket || !panel->sameSession()) return;
                panel->mReport = report;
                panel->mBusy = false;
                const auto notes = std::exchange(panel->mCompletionNote, {});
                panel->status((notes.empty() ? "" : notes + " ") +
                    llformat("%zu entries · %zu checks to review", panel->mEntries.size(), report.issues.size()) +
                    (panel->mPartial ? " · Some inventory is still loading." : ""));
                panel->render();
            })) { mBusy = false; status("Checks are busy. Try Scan again."); render(); }
    }

    void addItem(const LLViewerInventoryItem& item, const std::string& path)
    {
        const auto& perms = item.getPermissions();
        mEntries.push_back({item.getUUID(), item.getName(), path, perms.getMaskNextOwner() & perms.getMaskOwner(),
            false, item.isFinished(), item.getIsLinkType(), false, item.getType() == LLAssetType::AT_NOTECARD});
    }

    void render()
    {
        if (!mBuilt) return;
        auto* list = rows();
        list->deleteAllItems();
        const auto mode = view();
        const bool checks = mode == "pack_checks";
        const bool dryRun = checks && mShowingPlan;
        const bool buyer = mode == "pack_buyer";
        const auto lines = dryRun ? mPlanRows.size() : checks ? mReport.issues.size() : mEntries.size();
        const auto maxPage = lines ? (lines - 1) / pageSize : 0;
        mPage = std::min(mPage, maxPage);
        for (std::size_t i = mPage * pageSize; i < std::min(lines, (mPage + 1) * pageSize); ++i)
        {
            LLSD row;
            const auto add = [&](const LLUUID& id, const std::string& name, const std::string& detail)
            {
                row["value"] = id;
                row["columns"][0]["column"] = "item";
                row["columns"][0]["value"] = name;
                row["columns"][1]["column"] = "detail";
                row["columns"][1]["value"] = detail;
            };
            if (dryRun) add({}, mPlanRows[i].first, mPlanRows[i].second);
            else if (checks) add(mReport.issues[i].id, mReport.issues[i].title, mReport.issues[i].detail);
            else
            {
                const auto& entry = mEntries[i];
                add(entry.id, entry.path + entry.name, buyer ? permissions(entry) :
                    entry.folder ? "Folder" : mAdded.contains(entry.id) ? "Draft addition" : "Item");
            }
            list->addElement(row);
        }
        getChild<LLButton>("pack_next")->setEnabled(mPage < maxPage);
        getChild<LLButton>("pack_prev")->setEnabled(mPage > 0);
        getChild<LLTextBox>("pack_check_title")->setText(std::string(mShowingPlan ? "Dry run" : "Review before uploading"));
        getChild<LLTextBox>("pack_check_count")->setText(mBusy ? "Checking…" : mReport.text.empty() ? "Choose a delivery folder" :
            llformat("%zu checks need attention", mReport.issues.size()));
        const auto* folder = gInventory.getCategory(mFolder);
        getChild<LLTextBox>("pack_buyer_name")->setText(folder ? folder->getName() : "Choose a delivery folder");
        getChild<LLTextBox>("pack_buyer_template")->setText(getChild<LLComboBox>("pack_template")->getSimple());
        getChild<LLButton>("pack_review")->setVisible(!mShowingPlan);
        getChild<LLButton>("pack_review")->setEnabled(!mBusy && !mPartial && (!mAdded.empty() || !mReport.demos.empty()));
        getChild<LLButton>("pack_find")->setVisible(!mShowingPlan);
        getChild<LLButton>("pack_back")->setVisible(mShowingPlan);
        getChild<LLButton>("pack_apply")->setVisible(mShowingPlan);
        getChild<LLButton>("pack_apply")->setLabel(llformat("Confirm %zu changes", mPlanRows.size()));
        getChild<LLButton>("pack_apply")->setEnabled(!mBusy && (!mPlans.empty() || !mDemoSources.empty()));
        getChild<LLButton>("pack_undo")->setEnabled(!mBusy && !mUndo.empty());
        getChild<LLButton>("pack_export")->setEnabled(!mReport.text.empty());
    }

    void planMoves()
    {
        mPlans.clear();
        mPlanRows.clear();
        mDemoSources.clear();
        if (mBusy || mPartial || !sameSession()) return;
        ++mGeneration;
        const auto plan = [this](const std::vector<LLUUID>& ids, const LLUUID& folder)
        {
            if (ids.empty()) return;
            auto result = RPInventory::planMove(ids, folder, false);
            const auto* category = gInventory.getCategory(folder);
            for (auto& move : result.moves)
                if (const auto* item = gInventory.getItem(move.item); item && category)
                {
                    move.name = item->getName();
                    mPlanRows.emplace_back(move.name, "Move to " + category->getName());
                }
            if (!result.moves.empty()) mPlans.push_back(std::move(result));
        };
        std::vector<LLUUID> additions;
        for (const auto& id : mAdded)
            if (std::find(mReport.demos.begin(), mReport.demos.end(), id) == mReport.demos.end()) additions.push_back(id);
        plan(additions, mFolder);
        if (mDemoFolder.notNull()) plan(mReport.demos, mDemoFolder);
        else if (!mReport.demos.empty())
        {
            for (const auto& id : mReport.demos)
                if (const auto* item = gInventory.getItem(id))
                    mDemoSources.emplace_back(id, item->getParentUUID());
            if (!mDemoSources.empty()) mPlanRows.emplace_back("Demo", "Create this folder in the delivery folder");
            for (const auto& [id, source] : mDemoSources)
                if (const auto* item = gInventory.getItem(id)) mPlanRows.emplace_back(item->getName(), "Move to Demo");
        }
        mPage = 0;
        mShowingPlan = true;
        status(mPlanRows.empty() ? "No eligible changes to apply." : "Review the proposed inventory changes, then confirm.");
        render();
    }

    void apply()
    {
        if (mBusy || (mPlans.empty() && mDemoSources.empty())) return;
        const auto handle = getHandle();
        const auto ticket = mGeneration;
        LLSD args;
        args["MESSAGE"] = "Apply these packaging changes to Inventory? Packaging can undo the moves. A Demo folder created by this run stays in Inventory.";
        LLNotificationsUtil::add("GenericAlertYesCancel", args, LLSD(), [handle, ticket](const LLSD& notice, const LLSD& response)
        {
            auto* panel = dynamic_cast<Panel*>(handle.get());
            if (!panel || panel->mGeneration != ticket || !panel->sameSession() ||
                LLNotificationsUtil::getSelectedOption(notice, response) != 0) return false;
            panel->prepareDemo();
            return false;
        });
    }

    void prepareDemo()
    {
        if (mBusy || !sameSession()) return;
        if (mDemoSources.empty()) { applyConfirmed(); return; }
        if (!RPInventory::ordinaryDestination(mFolder) || !gInventory.isCategoryComplete(mFolder))
        {
            status("The delivery folder changed. Run checks again.");
            return;
        }
        LLInventoryModel::cat_array_t* folders = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        gInventory.getDirectDescendentsOf(mFolder, folders, items);
        if (folders)
            for (const auto& folder : *folders)
                if (folder && LLStringUtil::compareInsensitive(folder->getName(), "Demo") == 0)
                {
                    finishDemo(folder->getUUID());
                    return;
                }
        const auto handle = getHandle();
        const auto ticket = ++mGeneration;
        mBusy = true;
        status("Creating the Demo folder…");
        render();
        gInventory.createNewCategory(mFolder, LLFolderType::FT_NONE, "Demo", [handle, ticket](const LLUUID& created)
        {
            auto* self = dynamic_cast<Panel*>(handle.get());
            if (!self || self->mGeneration != ticket || !self->sameSession()) return;
            self->mBusy = false;
            self->finishDemo(created);
        });
    }

    void finishDemo(const LLUUID& folder)
    {
        const auto* category = gInventory.getCategory(folder);
        if (!category || category->getParentUUID() != mFolder || !RPInventory::ordinaryDestination(folder))
        {
            status("The Demo folder could not be verified. No moves were applied.");
            render();
            return;
        }
        std::vector<LLUUID> ids;
        for (const auto& [id, source] : mDemoSources)
            if (const auto* item = gInventory.getItem(id); item && item->getParentUUID() == source) ids.push_back(id);
        auto plan = RPInventory::planMove(ids, folder, false);
        if (!plan.moves.empty()) mPlans.push_back(std::move(plan));
        mDemoSources.clear();
        applyConfirmed();
    }

    void applyConfirmed()
    {
        std::vector<Applied> moved;
        std::size_t failed = 0;
        for (const auto& plan : mPlans)
        {
            auto basis = plan;
            basis.moves.clear();
            for (const auto& move : plan.moves)
            {
                if (RPInventory::applyMove(plan, move, false))
                {
                    moved.push_back({basis, move});
                    mAdded.erase(move.item);
                }
                else ++failed;
            }
        }
        mPlans.clear();
        mPlanRows.clear();
        mShowingPlan = false;
        const auto applied = moved.size();
        if (!moved.empty())
        {
            mUndo = std::move(moved);
            saveUndo();
        }
        ++mGeneration;
        refreshAfterMove(llformat("%zu moves applied · %zu skipped.", applied, failed));
    }

    void undo()
    {
        if (mBusy || !sameSession()) return;
        ++mGeneration;
        std::size_t restored = 0;
        std::erase_if(mUndo, [&restored](const Applied& entry)
        {
            if (!RPInventory::applyMove(entry.plan, entry.move, true)) return false;
            ++restored;
            return true;
        });
        saveUndo();
        refreshAfterMove(llformat("%zu moves undone · %zu still need review.", restored, mUndo.size()));
    }

    void refreshAfterMove(const std::string& note)
    {
        if (!RPInventory::ordinaryDestination(mFolder))
        {
            status(note);
            render();
            return;
        }
        mCompletionNote = note;
        startScan();
    }

    void saveUndo() const
    {
        if (mAccount.isNull() || mAccount != gAgent.getID()) return;
        LLSD journal = LLSD::emptyArray();
        for (const auto& entry : mUndo)
        {
            LLSD row;
            row["item"] = entry.move.item;
            row["from"] = entry.move.from;
            row["to"] = entry.move.to;
            row["root"] = entry.plan.root;
            journal.append(row);
        }
        gSavedPerAccountSettings.setLLSD("AeloPackagingUndo", journal);
    }

    void loadUndo()
    {
        if (mAccount.isNull()) return;
        const auto journal = gSavedPerAccountSettings.getLLSD("AeloPackagingUndo");
        if (!journal.isArray() || journal.size() > 1000) return;
        for (const auto& row : llsd::inArray(journal))
        {
            const LLUUID item = row["item"].asUUID(), from = row["from"].asUUID(), to = row["to"].asUUID();
            if (item.isNull() || from.isNull() || to.isNull()) continue;
            mUndo.push_back({{mAccount, row["root"].asUUID(), {}, 0, false}, {item, from, to}});
        }
    }

    void exportReport()
    {
        LLFilePickerReplyThread::startPicker([text = mReport.text](const std::vector<std::string>& paths, auto, auto)
        {
            if (paths.empty() || text.empty()) return;
            if (const auto worker = LL::WorkQueue::getInstance("General")) worker->tryPost([path = paths.front(), text]
            {
                llofstream file(fsyspath(path), std::ios::binary);
                file.write(text.data(), static_cast<std::streamsize>(text.size()));
            });
        }, LLFilePicker::FFSAVE_ALL, "packaging-checklist.txt");
    }

    LLUUID mAccount, mSession, mFolder, mDemoFolder;
    U64 mGeneration = 0;
    std::size_t mPage = 0;
    bool mBuilt = false, mBusy = false, mPartial = false, mShowingPlan = false;
    F64 mFetchUntil = 0.;
    std::deque<Folder> mPending;
    std::unordered_set<LLUUID> mAdded;
    std::vector<Entry> mEntries;
    Report mReport;
    std::vector<RPInventory::MovePlan> mPlans;
    std::vector<std::pair<std::string, std::string>> mPlanRows;
    std::vector<std::pair<LLUUID, LLUUID>> mDemoSources;
    std::vector<Applied> mUndo;
    std::string mCompletionNote;
};
}
