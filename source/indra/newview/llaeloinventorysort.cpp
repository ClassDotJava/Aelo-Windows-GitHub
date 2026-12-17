// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloinventorysort.h"

#include "llagent.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llfloateraurexarp.h"
#include "llframetimer.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llinventoryobserver.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llstartup.h"
#include "llui.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include <map>
#include <memory>

namespace AeloInventorySort
{
namespace
{
const std::string sortedName = "Sorted";
const std::string rulesSetting = "AeloInventorySortRules";

F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }
LLUUID inbox() { return gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX); }
bool sortableParent(const LLUUID& parent) { return parent.notNull() && (parent == gInventory.getRootFolderID() || parent == inbox()); }

LLUUID childFolder(const LLUUID& parent, const std::string& name)
{
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(parent, folders, items);
    if (folders)
        for (const auto& folder : *folders)
            if (folder && folder->getName() == name && folder->getPreferredType() == LLFolderType::FT_NONE) return folder->getUUID();
    return LLUUID::null;
}
LLUUID sortedFolder() { return childFolder(gInventory.getRootFolderID(), sortedName); }

// Your own folders by lower-case name (outside the trash, no system folders).
class FoldersOnly final : public LLInventoryCollectFunctor
{
public:
    bool operator()(LLInventoryCategory* cat, LLInventoryItem*) override
    {
        return cat && cat->getPreferredType() == LLFolderType::FT_NONE;
    }
};
std::map<std::string, LLUUID> yourFolders()
{
    std::map<std::string, LLUUID> out;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    FoldersOnly only;
    gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, only);
    for (const auto& folder : folders)
        if (folder) out.emplace(lower(folder->getName()), folder->getUUID());
    return out;
}

void count(const LLViewerInventoryItem* item, Counts& counts)
{
    if (!item || item->getIsLinkType()) return;
    switch (item->getType())
    {
    case LLAssetType::AT_CLOTHING: ++counts.clothing; break;
    case LLAssetType::AT_BODYPART: ++counts.bodypart; break;
    case LLAssetType::AT_OBJECT: ++counts.object; break;
    case LLAssetType::AT_ANIMATION: ++counts.animation; break;
    case LLAssetType::AT_GESTURE: ++counts.gesture; break;
    case LLAssetType::AT_LANDMARK: ++counts.landmark; break;
    case LLAssetType::AT_TEXTURE: ++counts.texture; break;
    case LLAssetType::AT_NOTECARD: ++counts.notecard; break;
    case LLAssetType::AT_LSL_TEXT: ++counts.script; break;
    case LLAssetType::AT_SOUND: ++counts.sound; break;
    default: ++counts.other; break;
    }
}

// Rules and (when a rule needs them) your folders, looked up once per scan.
struct Context
{
    std::vector<Rule> rules;
    std::map<std::string, LLUUID> folders;
    bool foldersLoaded = false;
    const std::map<std::string, LLUUID>& yours()
    {
        if (!foldersLoaded) { folders = yourFolders(); foldersLoaded = true; }
        return folders;
    }
};

// Fills in where a proposal goes: your rules first, then the built-in rules.
void place(Proposal& out, const Counts& counts, const std::vector<std::string>& itemNames, Context& context)
{
    const Rule* rule = firstRule(context.rules, out.name);
    if (!rule && itemNames.size() >= 2)
    {
        // A folder whose items mostly carry your tag ("[AV] Kayla top", "[AV] Kayla skirt").
        for (const auto& candidate : context.rules)
        {
            const auto hits = std::count_if(itemNames.begin(), itemNames.end(),
                [&candidate](const std::string& item) { return ruleMatches(candidate.match, item); });
            if (!candidate.folder.empty() && size_t(hits) * 2 >= itemNames.size()) { rule = &candidate; break; }
        }
    }
    if (rule)
    {
        out.rule = true;
        out.sure = true;
        out.destination = rule->folder;
        out.why = "your rule \xE2\x80\x9C" + rule->match + "\xE2\x80\x9D";
        const auto& yours = context.yours();
        const auto found = yours.find(lower(rule->folder));
        if (found != yours.end() && found->second != out.id && !gInventory.isObjectDescendentOf(found->second, out.id))
            out.target = found->second;
        return;
    }
    const Decision decision = decide(out.name, counts, itemNames);
    out.bucket = decision.bucket;
    out.sure = decision.sure;
    out.destination = folderName(decision.bucket);
    out.why = decision.why;
}

// One proposal for a top-level thing, or false when it should stay put.
bool propose(const LLUUID& id, Proposal& out, bool& loading, Context& context)
{
    loading = false;
    if (const auto* folder = gInventory.getCategory(id))
    {
        if (folder->getOwnerID() != gAgent.getID() || folder->getPreferredType() != LLFolderType::FT_NONE ||
            !sortableParent(folder->getParentUUID()) || id == sortedFolder()) return false;
        // A folder your rules send things into is a destination, not something to sort.
        const std::string name = lower(folder->getName());
        for (const auto& rule : context.rules)
            if (lower(rule.folder) == name) return false;
        if (!gInventory.isCategoryComplete(id))
        {
            LLInventoryModelBackgroundFetch::instance().start(id);
            loading = true;
            return false;
        }
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t items;
        gInventory.collectDescendents(id, folders, items, LLInventoryModel::EXCLUDE_TRASH);
        Counts counts;
        std::vector<std::string> itemNames;
        for (const auto& item : items)
        {
            count(item.get(), counts);
            if (item && !item->getIsLinkType() && itemNames.size() < 200) itemNames.push_back(item->getName());
        }
        if (counts.total() == 0) return false; // empty folders stay
        out = Proposal{};
        out.id = id;
        out.from = folder->getParentUUID();
        out.folder = true;
        out.name = folder->getName();
        place(out, counts, itemNames, context);
        return true;
    }
    const auto* item = gInventory.getItem(id);
    if (!item || !item->isFinished() || item->getIsLinkType() || item->getPermissions().getOwner() != gAgent.getID() ||
        !sortableParent(item->getParentUUID())) return false;
    Counts counts;
    count(item, counts);
    out = Proposal{};
    out.id = id;
    out.from = item->getParentUUID();
    out.name = item->getName();
    place(out, counts, {}, context);
    return true;
}

struct Record { LLUUID id, from, to; bool folder = false; };
std::vector<Record> lastSort;

bool move(const LLUUID& id, bool isFolder, const LLUUID& from, const LLUUID& to)
{
    if (to.isNull() || !gInventory.getCategory(to)) return false;
    if (isFolder)
    {
        auto* folder = gInventory.getCategory(id);
        if (!folder || folder->getParentUUID() != from || folder->getPreferredType() != LLFolderType::FT_NONE ||
            to == id || gInventory.isObjectDescendentOf(to, id)) return false;
        gInventory.changeCategoryParent(folder, to, false);
        folder = gInventory.getCategory(id);
        return folder && folder->getParentUUID() == to;
    }
    auto* item = gInventory.getItem(id);
    if (!item || item->getParentUUID() != from) return false;
    gInventory.changeItemParent(item, to, false);
    item = gInventory.getItem(id);
    return item && item->getParentUUID() == to;
}

// Makes (or finds) Sorted and the folders the moves need, then moves.
struct Job
{
    std::vector<Proposal> moves;
    std::map<std::string, LLUUID> folders; // by destination, inside Sorted
    LLUUID sorted;
    int pending = 0;
    std::function<void(int, int)> done;
};

void finish(const std::shared_ptr<Job>& job)
{
    int moved = 0, skipped = 0;
    std::vector<Record> records;
    for (const auto& proposal : job->moves)
    {
        LLUUID to = proposal.target;
        if (to.isNull())
            if (const auto folder = job->folders.find(proposal.destination); folder != job->folders.end()) to = folder->second;
        if (!move(proposal.id, proposal.folder, proposal.from, to)) { ++skipped; continue; }
        records.push_back({proposal.id, proposal.from, to, proposal.folder});
        ++moved;
    }
    if (moved) lastSort = std::move(records);
    if (job->done) job->done(moved, skipped);
}

void makeFolders(const std::shared_ptr<Job>& job)
{
    for (const auto& proposal : job->moves)
    {
        if (proposal.target.notNull() || job->folders.count(proposal.destination)) continue;
        const std::string name = proposal.destination;
        const LLUUID found = childFolder(job->sorted, name);
        job->folders[name] = found;
        if (found.notNull()) continue;
        ++job->pending;
        gInventory.createNewCategory(job->sorted, LLFolderType::FT_NONE, name, [job, name](const LLUUID& id)
        {
            job->folders[name] = id;
            if (--job->pending == 0) finish(job);
        });
    }
    if (job->pending == 0) finish(job);
}

// New deliveries waiting to settle before they are filed.
class Watcher final : public LLInventoryObserver
{
public:
    void changed(U32 mask) override
    {
        if (!(mask & LLInventoryObserver::ADD)) return;
        for (const auto& id : gInventory.getAddedIDs())
        {
            const auto* object = gInventory.getObject(id);
            if (object && sortableParent(object->getParentUUID())) waiting[id] = secondsNow();
        }
    }
    std::map<LLUUID, F64> waiting;
};
Watcher* watcher = nullptr;
F64 nextCheck = 0.;
}

std::string where(const Proposal& proposal)
{
    return proposal.target.notNull() ? proposal.destination : sortedName + " \xE2\x80\xBA " + proposal.destination;
}

std::vector<Folder> folders()
{
    std::vector<Folder> out;
    LLInventoryModel::cat_array_t found;
    LLInventoryModel::item_array_t items;
    FoldersOnly only;
    const LLUUID root = gInventory.getRootFolderID();
    gInventory.collectDescendentsIf(root, found, items, LLInventoryModel::EXCLUDE_TRASH, only);
    for (const auto& folder : found)
    {
        if (!folder || folder->getOwnerID() != gAgent.getID()) continue;
        const auto* parent = folder->getParentUUID() == root ? nullptr : gInventory.getCategory(folder->getParentUUID());
        out.push_back({folder->getUUID(), folder->getName(), parent ? parent->getName() : std::string()});
    }
    return out;
}

bool holds(const LLUUID& folder, const LLUUID& inside)
{
    return folder == inside || gInventory.isObjectDescendentOf(inside, folder);
}

std::vector<Rule> rules()
{
    std::vector<Rule> out;
    if (!gSavedPerAccountSettings.controlExists(rulesSetting)) return out;
    const LLSD saved = gSavedPerAccountSettings.getLLSD(rulesSetting);
    if (!saved.isArray()) return out;
    for (LLSD::array_const_iterator it = saved.beginArray(); it != saved.endArray(); ++it)
    {
        Rule rule{(*it)["match"].asString(), (*it)["folder"].asString()};
        if (!rule.match.empty() && !rule.folder.empty()) out.push_back(rule);
    }
    return out;
}

void setRules(const std::vector<Rule>& list)
{
    if (!gSavedPerAccountSettings.controlExists(rulesSetting)) return;
    LLSD saved = LLSD::emptyArray();
    for (const auto& rule : list)
    {
        LLSD entry;
        entry["match"] = rule.match;
        entry["folder"] = rule.folder;
        saved.append(entry);
    }
    gSavedPerAccountSettings.setLLSD(rulesSetting, saved);
}

std::vector<Proposal> scan(size_t& loading)
{
    loading = 0;
    std::vector<Proposal> out;
    if (!gInventory.isInventoryUsable()) return out;
    Context context;
    context.rules = rules();
    for (const auto& parent : {gInventory.getRootFolderID(), inbox()})
    {
        if (parent.isNull()) continue;
        LLInventoryModel::cat_array_t* folders = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        gInventory.getDirectDescendentsOf(parent, folders, items);
        const std::string from = parent == inbox() ? "Received Items" : "Top level";
        const auto add = [&](const LLUUID& id)
        {
            Proposal proposal;
            bool waiting = false;
            if (propose(id, proposal, waiting, context)) { proposal.fromName = from; out.push_back(proposal); }
            if (waiting) ++loading;
        };
        if (folders) for (const auto& folder : *folders) if (folder) add(folder->getUUID());
        if (items) for (const auto& item : *items) if (item) add(item->getUUID());
    }
    return out;
}

void apply(const std::vector<Proposal>& chosen, std::function<void(int, int)> done)
{
    auto job = std::make_shared<Job>();
    job->moves = chosen;
    job->done = std::move(done);
    if (chosen.empty() || !gInventory.isInventoryUsable()) { if (job->done) job->done(0, int(chosen.size())); return; }
    const bool needsSorted = std::any_of(chosen.begin(), chosen.end(), [](const Proposal& p) { return p.target.isNull(); });
    if (!needsSorted) { finish(job); return; }
    job->sorted = sortedFolder();
    if (job->sorted.notNull()) { makeFolders(job); return; }
    gInventory.createNewCategory(gInventory.getRootFolderID(), LLFolderType::FT_NONE, sortedName, [job](const LLUUID& id)
    {
        job->sorted = id;
        if (id.isNull()) { if (job->done) job->done(0, int(job->moves.size())); return; }
        makeFolders(job);
    });
}

bool canUndo() { return !lastSort.empty(); }

int undo()
{
    int restored = 0;
    for (auto it = lastSort.rbegin(); it != lastSort.rend(); ++it)
        if (gInventory.getCategory(it->from) && move(it->id, it->folder, it->to, it->from)) ++restored;
    lastSort.clear();
    return restored;
}

void update()
{
    if (LLStartUp::getStartupState() != STATE_STARTED || !gInventory.isInventoryUsable()) return;
    if (!watcher) { watcher = new Watcher; gInventory.addObserver(watcher); }
    const F64 now = secondsNow();
    if (now < nextCheck) return;
    nextCheck = now + 2.;
    static LLCachedControl<bool> automatic(gSavedSettings, "AeloInventoryAutoFile", false);
    if (!automatic()) { watcher->waiting.clear(); return; }
    if (watcher->waiting.empty()) return;
    Context context;
    context.rules = rules();
    std::vector<Proposal> ready;
    for (auto it = watcher->waiting.begin(); it != watcher->waiting.end();)
    {
        // Give unpackers and multi-part deliveries time to finish arriving.
        if (now - it->second < 12.) { ++it; continue; }
        Proposal proposal;
        bool loading = false;
        const auto* object = gInventory.getObject(it->first);
        // Things you make yourself (a new folder, a new notecard) stay where you put them.
        const auto* item = gInventory.getItem(it->first);
        const bool yours = (item && item->getCreatorUUID() == gAgent.getID()) ||
            (object && gInventory.getCategory(it->first) && object->getName() == "New Folder");
        // Only sure decisions are filed on their own; the rest wait for you in the window.
        if (!yours && propose(it->first, proposal, loading, context) && proposal.sure) ready.push_back(proposal);
        if (loading && now - it->second < 120.) { ++it; continue; }
        it = watcher->waiting.erase(it);
    }
    if (ready.empty()) return;
    AeloInventorySort::apply(ready, [ready](int moved, int)
    {
        if (!moved) return;
        LLSD args;
        args["MESSAGE"] = moved == 1 ? "Filed \"" + ready.front().name + "\" into " + where(ready.front()) + "."
                                     : "Filed " + std::to_string(moved) + " new deliveries.";
        LLNotificationsUtil::add("SystemMessageTip", args);
    });
}
}

// ---- Review window --------------------------------------------------------
// Drawn in code: a header with counts, destination chips that filter the list,
// rows with a tick, the destination pill and why it goes there, your rules, and
// the footer actions. The line editors, the auto-file tick and the buttons are
// real controls placed by layout().

namespace
{
using AeloInventorySort::Proposal;
constexpr S32 rowHeight = 48, ruleRow = 28, footer = 64;

LLColor4 toneFor(const Proposal& p, const AeloRPDraw::Colors& c)
{
    if (p.chosen) return c.accent;
    if (p.rule) return c.good;
    if (!p.sure) return c.warn;
    static const std::array<LLColor4, AeloInventorySort::bucketCount> hues{{
        {.93f, .45f, .62f, 1.f}, {.62f, .48f, .95f, 1.f}, {.96f, .60f, .26f, 1.f}, {.22f, .74f, .72f, 1.f},
        {.92f, .74f, .26f, 1.f}, {.40f, .62f, .98f, 1.f}, {.52f, .70f, .95f, 1.f}, {.58f, .76f, .38f, 1.f},
        {.34f, .70f, .54f, 1.f}, {.84f, .52f, .86f, 1.f}, {.62f, .64f, .74f, 1.f}, {.80f, .60f, .42f, 1.f},
        {.70f, .70f, .72f, 1.f}, {.60f, .60f, .66f, 1.f}}};
    return hues[size_t(p.bucket)];
}

LLColor4 blend(const LLColor4& a, const LLColor4& b, F32 t)
{
    return LLColor4(a.mV[0] + (b.mV[0] - a.mV[0]) * t, a.mV[1] + (b.mV[1] - a.mV[1]) * t, a.mV[2] + (b.mV[2] - a.mV[2]) * t, 1.f);
}

std::string trimmed(const std::string& text)
{
    const auto first = text.find_first_not_of(" \t"), last = text.find_last_not_of(" \t");
    return first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
}

void checkbox(const LLRect& box, bool on, const AeloRPDraw::Colors& c)
{
    if (on)
    {
        AurexaProfileDraw::rounded(box, 5.f, c.accent, c.accent);
        AeloRPDraw::icon("path:6,12 10,16 18,8", LLRect(box.mLeft + 1, box.mTop - 1, box.mRight - 1, box.mBottom + 1), c.light ? LLColor4::white : c.surface, 2.2f);
        return;
    }
    AurexaProfileDraw::rounded(box, 5.f, c.text % .35f, c.text % .35f);
    LLRect hole = box;
    hole.stretch(-2);
    AurexaProfileDraw::rounded(hole, 3.5f, c.surface, c.surface);
}

void pill(const LLRect& box, const std::string& label, const LLColor4& tone, const AeloRPDraw::Colors& c, bool dot = true, S32 room = 0)
{
    AurexaProfileDraw::rounded(box, F32(box.getHeight()) * .5f, tone % .17f, tone % .17f);
    S32 x = box.mLeft + 10;
    if (dot)
    {
        AurexaProfileDraw::ellipse(LLRect(x, box.getCenterY() + 4, x + 8, box.getCenterY() - 4), tone);
        x += 14;
    }
    AeloRPDraw::text(label, x, box.getCenterY(), blend(tone, c.text, c.light ? .45f : .12f), true, box.mRight - x - 8 - room);
}
}

bool LLFloaterAeloInventorySort::postBuild()
{
    getChild<LLButton>("rescan")->setClickedCallback([this](LLUICtrl*, const LLSD&) { rescan(); });
    getChild<LLButton>("rule_add")->setClickedCallback([this](LLUICtrl*, const LLSD&) { addRule(); });
    getChild<LLLineEditor>("rule_folder")->setCommitCallback([this](LLUICtrl*, const LLSD&) { addRule(); });
    // Enter takes the first folder the typed words found.
    getChild<LLLineEditor>("dest_folder")->setCommitCallback([this](LLUICtrl*, const LLSD&)
    {
        const std::string typed = trimmed(getChild<LLLineEditor>("dest_folder")->getText());
        if (typed.empty() || mSelected.empty()) return;
        if (mHasPlace && mPlacesFor == typed) { const Place place = mFirstPlace; send(place.name, place.target); }
    });
    getChild<LLButton>("apply")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mBusy) return;
        std::vector<Proposal> chosen;
        for (size_t i = 0; i < mProposals.size(); ++i)
            if (mTicked[i]) chosen.push_back(mProposals[i]);
        select({});
        if (chosen.empty()) { status("Tick the things you want sorted."); return; }
        mBusy = true;
        status("Sorting\xE2\x80\xA6");
        const auto handle = getHandle();
        AeloInventorySort::apply(chosen, [handle](int moved, int skipped)
        {
            auto* self = dynamic_cast<LLFloaterAeloInventorySort*>(handle.get());
            if (!self) return;
            self->mBusy = false;
            self->rescan();
            self->status("Sorted " + std::to_string(moved) + (moved == 1 ? " thing." : " things.") +
                (skipped ? " " + std::to_string(skipped) + " had moved or changed and were left alone." : std::string()));
        });
    });
    getChild<LLButton>("undo")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const int restored = AeloInventorySort::undo();
        rescan();
        status(restored ? "Put " + std::to_string(restored) + " things back where they were." : "Nothing to undo.");
    });
    return true;
}

void LLFloaterAeloInventorySort::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    rescan();
}

void LLFloaterAeloInventorySort::rescan()
{
    // What you ticked or unticked yourself stays that way.
    std::map<LLUUID, bool> kept;
    for (size_t i = 0; i < mProposals.size(); ++i)
        if (mTicked[i] != mProposals[i].sure) kept[mProposals[i].id] = mTicked[i];
    mFoldersLoaded = false;
    mPlaces.clear();
    mSameFor.clear();
    mRules = AeloInventorySort::rules();
    mProposals = AeloInventorySort::scan(mLoading);
    for (auto& p : mProposals) choose(p);
    // Sure things first, grouped by where they go; the unsure ones last.
    std::stable_sort(mProposals.begin(), mProposals.end(), [](const Proposal& a, const Proposal& b)
    {
        if (a.sure != b.sure) return a.sure;
        if (a.rule != b.rule) return a.rule;
        const std::string wa = AeloInventorySort::where(a), wb = AeloInventorySort::where(b);
        if (wa != wb) return wa < wb;
        return AeloInventorySort::lower(a.name) < AeloInventorySort::lower(b.name);
    });
    mTicked.assign(mProposals.size(), false);
    for (size_t i = 0; i < mProposals.size(); ++i)
    {
        const auto own = kept.find(mProposals[i].id);
        mTicked[i] = own == kept.end() ? mProposals[i].sure : own->second;
    }
    std::set<LLUUID> still;
    for (const auto& p : mProposals) if (mSelected.count(p.id)) still.insert(p.id);
    select(still);
    if (!mFilter.empty() && shown().empty()) mFilter.clear();
    mScroll = 0;
}

void LLFloaterAeloInventorySort::status(const std::string& text)
{
    mStatus = text;
    mStatusAt = LLFrameTimer::getTotalSeconds();
}

std::vector<size_t> LLFloaterAeloInventorySort::shown() const
{
    std::vector<size_t> out;
    for (size_t i = 0; i < mProposals.size(); ++i)
    {
        const auto& p = mProposals[i];
        if (mFilter.empty() || (mFilter == "?" ? !p.sure : p.sure && AeloInventorySort::where(p) == mFilter)) out.push_back(i);
    }
    return out;
}

void LLFloaterAeloInventorySort::addRule()
{
    auto* matchEditor = getChild<LLLineEditor>("rule_match");
    auto* folderEditor = getChild<LLLineEditor>("rule_folder");
    const std::string match = trimmed(matchEditor->getText()), folder = trimmed(folderEditor->getText());
    if (match.empty()) { status("Type the words or tags to look for, like doux, stealthic or [AV]."); matchEditor->setFocus(true); return; }
    if (folder.empty()) { status("Type the folder these should go into, like Hair."); folderEditor->setFocus(true); return; }
    auto list = AeloInventorySort::rules();
    const auto same = std::find_if(list.begin(), list.end(),
        [&match](const AeloInventorySort::Rule& r) { return AeloInventorySort::lower(r.match) == AeloInventorySort::lower(match); });
    if (same != list.end()) same->folder = folder;
    else list.push_back({match, folder});
    AeloInventorySort::setRules(list);
    matchEditor->setText(LLStringUtil::null);
    folderEditor->setText(LLStringUtil::null);
    rescan();
    status("Rule saved: names with " + match + " go to " + folder + ".");
}

void LLFloaterAeloInventorySort::layout()
{
    const S32 W = getRect().getWidth();
    const auto place = [this](const char* name, const LLRect& box)
    {
        if (auto* view = findChild<LLView>(name); view && view->getRect() != box) view->setShape(box);
    };
    // Footer: the auto-file tick on the left, the actions on the right.
    const S32 by = 16, bh = 34;
    const LLRect apply(W - 16 - 160, by + bh, W - 16, by);
    const LLRect rescanBox(apply.mLeft - 8 - 108, by + bh, apply.mLeft - 8, by);
    const LLRect undoBox(rescanBox.mLeft - 8 - 84, by + bh, rescanBox.mLeft - 8, by);
    place("apply", apply);
    place("rescan", rescanBox);
    place("undo", undoBox);
    place("auto_file", LLRect(16, by + bh / 2 + 12, std::max(60, undoBox.mLeft - 12), by + bh / 2 - 12));
    // Rules card: title, then the editors row, then the rules.
    // Always as tall, so the list stays still when the folders take its place.
    const bool moving = !mSelected.empty();
    const S32 cardTop = footer + 8 + 92 + 3 * ruleRow;
    mRulesCard = LLRect(14, cardTop, W - 14, footer + 8);
    for (const char* name : {"rule_match", "rule_folder", "rule_add"})
        if (auto* view = findChild<LLView>(name); view && view->getVisible() == moving) view->setVisible(!moving);
    if (auto* view = findChild<LLView>("dest_folder"); view && view->getVisible() != moving) view->setVisible(moving);
    place("dest_folder", LLRect(28, cardTop - 33, W - 28, cardTop - 61));
    const S32 eTop = cardTop - 34, addW = 92, arrowW = 30;
    const S32 avail = (W - 14 - 14) - 14 - addW - 10 - arrowW - 14;
    const S32 matchW = avail * 55 / 100;
    place("rule_match", LLRect(28, eTop, 28 + matchW, eTop - 28));
    place("rule_folder", LLRect(28 + matchW + arrowW, eTop, 28 + avail + arrowW, eTop - 28));
    place("rule_add", LLRect(W - 28 - addW, eTop, W - 28, eTop - 28));
}

void LLFloaterAeloInventorySort::draw()
{
    if (isMinimized()) { LLFloater::draw(); return; }
    layout();
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    mList = LLRect(14, H - 104, W - 14, mRulesCard.mTop + 10);

    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face = c.surface, rim = c.rim;
        face.mV[VALPHA] = .98f;
        rim.mV[VALPHA] = 1.f;
        AurexaProfileDraw::rounded(getLocalRect(), 14.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 13.f, face, face);
    }
    gl_rect_2d(1, H - 60, W - 1, H - 61, c.text % .08f);
    gl_rect_2d(1, footer, W - 1, footer - 1, c.text % .08f);
    AeloRPDraw::card(mList, false, 12.f);
    AeloRPDraw::card(mRulesCard, false, 12.f);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - 40, H - 16, W - 12, H - 44);
        if (close->getRect() != box) close->setShape(box);
    }
    LLFloater::draw();
    mHits.clear();
    clearScrollBars();

    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    const auto hit = [this](const LLRect& box, std::function<void()> fn) { mHits.push_back({box, std::move(fn)}); };

    // Header: what it is and what it found (or what just happened).
    size_t sure = 0, unsure = 0, ticked = 0;
    for (size_t i = 0; i < mProposals.size(); ++i)
    {
        (mProposals[i].sure ? sure : unsure) += 1;
        if (mTicked[i]) ++ticked;
    }
    AeloRPDraw::icon("path:4,6 20,6|4,12 15,12|4,18 10,18|17,15 17,21|14,18 17,21 20,18", LLRect(18, H - 18, 40, H - 40), c.accent);
    AeloRPDraw::text("Sort inventory", 50, H - 23, c.text, true, W - 120, 0, false);
    std::string sub;
    if (!mStatus.empty() && LLFrameTimer::getTotalSeconds() - mStatusAt < 8.) sub = mStatus;
    else if (mProposals.empty()) sub = "Your top level and Received Items are tidy.";
    else
    {
        sub = std::to_string(sure) + " ready to file";
        if (unsure) sub += " \xC2\xB7 " + std::to_string(unsure) + " not sure";
        if (mSelected.empty() && !mLoading) sub += " \xC2\xB7 click things to change where they go";
        if (mLoading) sub += " \xC2\xB7 " + std::to_string(mLoading) + " folders still loading";
    }
    AeloRPDraw::text(sub, 50, H - 43, c.muted, false, W - 110);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }

    // Chips: All, each destination, Not sure. A click filters the list.
    {
        std::vector<std::pair<std::string, int>> chips{{"", int(mProposals.size())}};
        std::map<std::string, int> byWhere;
        for (const auto& p : mProposals) if (p.sure) ++byWhere[AeloInventorySort::where(p)];
        std::vector<std::pair<std::string, int>> sorted(byWhere.begin(), byWhere.end());
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        chips.insert(chips.end(), sorted.begin(), sorted.end());
        if (unsure) chips.push_back({"?", int(unsure)});

        const S32 cy = H - 82, tickW = 92;
        S32 x = 16;
        for (const auto& [key, count] : chips)
        {
            std::string label = key.empty() ? "All" : key == "?" ? "Not sure" : key;
            const std::string prefix = "Sorted \xE2\x80\xBA ";
            if (label.compare(0, prefix.size(), prefix) == 0) label = label.substr(prefix.size());
            label += "  " + std::to_string(count);
            const S32 w = AeloRPDraw::textWidth(label, true) + 24;
            if (x + w > W - 16 - tickW) break;
            const LLRect box(x, cy + 13, x + w, cy - 13);
            const bool on = mFilter == key, over = box.pointInRect(mx, my);
            const LLColor4 tone = key == "?" ? c.warn : c.accent;
            const LLColor4 fill = on ? tone % .22f : c.text % (over ? .1f : .05f);
            AurexaProfileDraw::rounded(box, 13.f, fill, fill);
            AeloRPDraw::text(label, box.getCenterX(), cy, on ? blend(tone, c.text, c.light ? .4f : .1f) : c.text, true, w - 12, 1);
            hit(box, [this, key = key]() { mFilter = key; mScroll = 0; });
            x += w + 6;
        }
        // Tick or untick everything shown.
        const auto list = shown();
        const bool all = !list.empty() && std::all_of(list.begin(), list.end(), [this](size_t i) { return bool(mTicked[i]); });
        const LLRect box(W - 16 - tickW, cy + 13, W - 16, cy - 13);
        if (box.pointInRect(mx, my)) AurexaProfileDraw::rounded(box, 13.f, c.text % .07f, c.text % .07f);
        AeloRPDraw::text(all ? "Untick all" : "Tick all", box.getCenterX(), cy, c.accent, true, tickW - 8, 1);
        hit(box, [this, list, all]() { for (size_t i : list) mTicked[i] = !all; });
    }

    // The list.
    {
        const auto list = shown();
        LLRect inner = mList;
        inner.stretch(-4);
        const S32 contentH = S32(list.size()) * rowHeight + 8;
        mScroll = std::clamp(mScroll, 0, std::max(0, contentH - inner.getHeight()));
        if (list.empty())
        {
            AeloRPDraw::icon("path:4,13 9,18 20,6", LLRect(mList.getCenterX() - 14, mList.getCenterY() + 34, mList.getCenterX() + 14, mList.getCenterY() + 6), c.good, 2.f);
            AeloRPDraw::text(mProposals.empty() ? "Nothing to sort" : "Nothing here", mList.getCenterX(), mList.getCenterY() - 10, c.text, true, mList.getWidth() - 40, 1, false);
            AeloRPDraw::text("New deliveries and loose things at the top of your inventory show up here.", mList.getCenterX(),
                mList.getCenterY() - 32, c.muted, false, mList.getWidth() - 40, 1);
        }
        LLLocalClipRect clip(inner);
        for (size_t n = 0; n < list.size(); ++n)
        {
            const S32 top = inner.mTop - 4 - S32(n) * rowHeight + mScroll;
            if (top - rowHeight > inner.mTop || top < inner.mBottom) { if (top < inner.mBottom) break; continue; }
            const size_t i = list[n];
            const Proposal& p = mProposals[i];
            const LLRect row(inner.mLeft + 4, top, inner.mRight - 10, top - rowHeight + 4);
            LLRect visible = row;
            visible.intersectWith(inner);
            const bool over = visible.pointInRect(mx, my);
            const bool chosen = mSelected.count(p.id) > 0;
            if (chosen)
            {
                AurexaProfileDraw::rounded(row, 10.f, c.accent % .17f, c.accent % .17f);
                AurexaProfileDraw::rounded(LLRect(row.mLeft, row.mTop - 8, row.mLeft + 3, row.mBottom + 8), 1.5f, c.accent, c.accent);
            }
            else if (over) AurexaProfileDraw::rounded(row, 10.f, c.text % .05f, c.text % .05f);
            const S32 cy = row.getCenterY();

            // Tick: whether it is sorted at all.
            const LLRect tick(row.mLeft + 10, cy + 9, row.mLeft + 28, cy - 9);
            checkbox(tick, mTicked[i], c);
            LLRect tickHit(row.mLeft, row.mTop, row.mLeft + 36, row.mBottom);
            tickHit.intersectWith(inner);
            hit(tickHit, [this, i]() { mTicked[i] = !mTicked[i]; });
            // Folder or item.
            const LLColor4 tone = toneFor(p, c);
            const LLRect glyph(row.mLeft + 40, cy + 11, row.mLeft + 62, cy - 11);
            AeloRPDraw::icon(p.folder ? "path:3,7 3,19 21,19 21,9 11,9 9,6 3,6 3,7" : "path:4,4 12,4 20,12 12,20 4,12 4,4|8,8 9,8",
                glyph, c.muted);

            // Where it goes.
            const std::string to = p.sure ? AeloInventorySort::where(p) : std::string("Choose a folder");
            const S32 pw = std::min(AeloRPDraw::textWidth(to, true) + 50, 250);
            const LLRect pillBox(row.mRight - 10 - pw, cy + 12, row.mRight - 10, cy - 12);
            LLRect pillHit = pillBox;
            pillHit.intersectWith(inner);
            const bool overPill = pillHit.pointInRect(mx, my);
            if (overPill) AurexaProfileDraw::rounded(pillBox, 12.f, tone % .16f, tone % .16f);
            pill(pillBox, to, tone, c, true, 16);
            AeloRPDraw::icon("path:6,9 12,15 18,9", LLRect(pillBox.mRight - 22, cy + 6, pillBox.mRight - 10, cy - 6), blend(tone, c.text, .3f), 2.2f);
            // The pill changes this one, or everything selected when it is part of that.
            hit(pillHit, [this, i]()
            {
                if (mBusy) return;
                const LLUUID id = mProposals[i].id;
                if (!mSelected.count(id)) select({id});
                mAnchor = id;
                layout(); // shows the field before it takes the keyboard
                getChild<LLLineEditor>("dest_folder")->setFocus(true);
            });
            const S32 textRight = pillBox.mLeft - 12;
            const S32 tx = row.mLeft + 72;
            AeloRPDraw::text(p.name, tx, cy + 8, c.text, true, textRight - tx);
            const std::string detail = p.fromName + " \xC2\xB7 " +
                (p.chosen ? p.why : p.sure ? "by " + p.why : std::string("click it and pick where it goes"));
            AeloRPDraw::text(detail, tx, cy - 10, c.muted, false, textRight - tx);
            hit(visible, [this, i]() { pick(i, (mMask & MASK_SHIFT) != 0); });
        }
        const LLRect track(inner.mLeft, inner.mTop - 4, inner.mRight, inner.mBottom + 4);
        scrollBar(track, inner.mRight - 4, contentH - inner.getHeight(), mScroll, c.text);
    }

    // Your rules, or where the selected things should go.
    if (!mSelected.empty()) drawMove(mx, my);
    else
    {
        const LLRect& card = mRulesCard;
        AeloRPDraw::text("MY RULES", card.mLeft + 14, card.mTop - 17, c.muted, true, 120);
        AeloRPDraw::text("Checked before everything else. Separate words with commas; tags like [AV] match anywhere.",
            card.mRight - 14, card.mTop - 17, c.muted, false, card.getWidth() - 140, 2);
        if (auto* matchEditor = findChild<LLView>("rule_match"))
            AeloRPDraw::text("\xE2\x86\x92", matchEditor->getRect().mRight + 15, matchEditor->getRect().getCenterY(), c.muted, true, 24, 1, false);
        AeloRPDraw::primary(this, getChild<LLButton>("rule_add"), "Add rule");

        const S32 rowsTop = card.mTop - 72;
        const S32 visible = std::clamp(S32(mRules.size()), 1, 3);
        mRuleScroll = std::clamp(mRuleScroll, 0, std::max(0, S32(mRules.size()) - 3));
        if (mRules.empty())
            AeloRPDraw::text("No rules yet. For example: doux, stealthic \xE2\x86\x92 Hair   or   [AV] \xE2\x86\x92 Avatar",
                card.mLeft + 14, rowsTop - ruleRow / 2, c.muted, false, card.getWidth() - 28);
        for (S32 r = 0; r < visible && mRuleScroll + r < S32(mRules.size()); ++r)
        {
            const size_t index = size_t(mRuleScroll + r);
            const auto& rule = mRules[index];
            const S32 cy = rowsTop - r * ruleRow - ruleRow / 2;
            const LLRect row(card.mLeft + 8, cy + 13, card.mRight - 8, cy - 13);
            if (row.pointInRect(mx, my)) AurexaProfileDraw::rounded(row, 8.f, c.text % .05f, c.text % .05f);
            // The terms as small pills.
            S32 x = card.mLeft + 14;
            const S32 limit = card.getCenterX() + 40;
            size_t start = 0;
            while (start <= rule.match.size() && x < limit)
            {
                const size_t end = std::min(rule.match.find(',', start), rule.match.size());
                const std::string term = trimmed(rule.match.substr(start, end - start));
                start = end + 1;
                if (term.empty()) continue;
                const S32 w = std::min(AeloRPDraw::textWidth(term, true) + 18, limit - x);
                if (w < 24) break;
                const LLRect box(x, cy + 11, x + w, cy - 11);
                AurexaProfileDraw::rounded(box, 11.f, c.accent % .14f, c.accent % .14f);
                AeloRPDraw::text(term, box.getCenterX(), cy, c.text, true, w - 10, 1);
                x += w + 5;
            }
            AeloRPDraw::text("\xE2\x86\x92", limit + 18, cy, c.muted, true, 20, 1, false);
            const S32 fx = limit + 36;
            AeloRPDraw::icon("path:3,7 3,19 21,19 21,9 11,9 9,6 3,6 3,7", LLRect(fx, cy + 8, fx + 16, cy - 8), c.good);
            const int matches = int(std::count_if(mProposals.begin(), mProposals.end(),
                [&rule](const Proposal& p) { return p.rule && p.destination == rule.folder; }));
            const std::string count = matches ? std::to_string(matches) + " now" : std::string();
            AeloRPDraw::text(rule.folder, fx + 22, cy, c.text, true, card.mRight - 70 - fx - 22 - 50);
            if (!count.empty()) AeloRPDraw::text(count, card.mRight - 52, cy, c.muted, false, 60, 2);
            const LLRect remove(card.mRight - 42, cy + 11, card.mRight - 20, cy - 11);
            if (remove.pointInRect(mx, my)) AurexaProfileDraw::rounded(remove, 6.f, c.bad % .18f, c.bad % .18f);
            AeloRPDraw::icon("close", LLRect(remove.getCenterX() - 6, remove.getCenterY() + 6, remove.getCenterX() + 6, remove.getCenterY() - 6),
                remove.pointInRect(mx, my) ? c.bad : c.muted, 1.75f);
            hit(remove, [this, index]()
            {
                auto list = AeloInventorySort::rules();
                if (index >= list.size()) return;
                const std::string gone = list[index].match;
                list.erase(list.begin() + S32(index));
                AeloInventorySort::setRules(list);
                rescan();
                status("Removed the rule for " + gone + ".");
            });
        }
        if (mRules.size() > 3)
        {
            const LLRect track(card.mLeft, rowsTop, card.mRight, rowsTop - 3 * ruleRow);
            scrollBar(track, card.mRight - 8, S32(mRules.size()) - 3, mRuleScroll, c.text, nullptr, ruleRow);
            AeloRPDraw::text(std::to_string(mRuleScroll + 1) + "\xE2\x80\x93" + std::to_string(std::min<S32>(mRuleScroll + 3, S32(mRules.size()))) +
                " of " + std::to_string(mRules.size()) + " \xC2\xB7 scroll for more", card.mRight - 14, card.mBottom + 10, c.muted, false, 200, 2);
        }
    }

    // Footer.
    auto* undo = getChild<LLButton>("undo");
    auto* apply = getChild<LLButton>("apply");
    undo->setEnabled(!mBusy && AeloInventorySort::canUndo());
    apply->setEnabled(!mBusy && ticked > 0);
    AeloRPDraw::outlined(this, undo, "Undo");
    AeloRPDraw::outlined(this, getChild<LLButton>("rescan"), "Scan again");
    AeloRPDraw::primary(this, apply, mBusy ? std::string("Sorting\xE2\x80\xA6") : ticked ? "Sort " + std::to_string(ticked) + (ticked == 1 ? " thing" : " things")
                                                                              : std::string("Nothing ticked"));
}

// "Move 2 things to": takes the place of the rules while something is selected.
// One click on a folder and every selected thing goes there.
void LLFloaterAeloInventorySort::drawMove(S32 mx, S32 my)
{
    using namespace AeloInventorySort;
    const auto c = AeloRPDraw::colors();
    const LLRect& card = mRulesCard;
    const auto hit = [this](const LLRect& box, std::function<void()> fn) { mHits.push_back({box, std::move(fn)}); };
    std::vector<size_t> picked;
    std::vector<std::string> terms;
    bool changed = false;
    for (size_t i = 0; i < mProposals.size(); ++i)
    {
        if (!mSelected.count(mProposals[i].id)) continue;
        picked.push_back(i);
        changed |= mProposals[i].chosen;
        if (terms.size() > 4) continue; // too mixed to make one rule of
        const std::string term = suggestion(mProposals[i].name);
        if (!term.empty() && std::none_of(terms.begin(), terms.end(), [&term](const std::string& t) { return lower(t) == lower(term); })) terms.push_back(term);
    }
    if (picked.empty()) return;
    const auto link = [&](const std::string& label, S32& right, S32 y, std::function<void()> fn)
    {
        const S32 w = AeloRPDraw::textWidth(label, true) + 18;
        const LLRect box(right - w, y + 12, right, y - 12);
        if (box.pointInRect(mx, my)) AurexaProfileDraw::rounded(box, 12.f, c.accent % .14f, c.accent % .14f);
        AeloRPDraw::text(label, box.getCenterX(), y, c.accent, true, w - 8, 1);
        hit(box, std::move(fn));
        right = box.mLeft - 4;
    };

    // What is selected, and quick ways to select more or let go.
    const S32 ty = card.mTop - 17;
    S32 right = card.mRight - 8;
    link("Cancel", right, ty, [this]() { select({}); });
    const auto list = shown();
    if (picked.size() < list.size())
        link("Select all " + std::to_string(list.size()), right, ty, [this, list]()
        {
            std::set<LLUUID> all;
            for (size_t i : list) all.insert(mProposals[i].id);
            select(all);
        });
    if (terms.size() == 1)
    {
        // The rest from the same store or with the same tag.
        if (mSameFor != terms.front())
        {
            mSameFor = terms.front();
            mSame.clear();
            for (const auto& p : mProposals) if (ruleMatches(mSameFor, p.name)) mSame.insert(p.id);
        }
        std::set<LLUUID> same = mSelected;
        same.insert(mSame.begin(), mSame.end());
        if (same.size() > picked.size())
            link("+ " + std::to_string(same.size() - picked.size()) + " more with " + terms.front(), right, ty, [this, same]() { select(same); });
    }
    const std::string title = picked.size() == 1 ? "Move \xE2\x80\x9C" + mProposals[picked.front()].name + "\xE2\x80\x9D to"
                                                 : "Move " + std::to_string(picked.size()) + " things to";
    AeloRPDraw::text(title, card.mLeft + 14, ty, c.text, true, right - card.mLeft - 24);

    // The folders: the usual ones, or whatever the typed words find.
    const std::string query = trimmed(getChild<LLLineEditor>("dest_folder")->getText());
    if (mPlacesFor != query || mPlaces.empty())
    {
        mPlacesFor = query;
        mPlaces.clear();
        const auto add = [this](const std::string& label, const std::string& name, const LLUUID& target, S32 bucket)
        {
            for (const auto& place : mPlaces) if (place.target == target && lower(place.name) == lower(name)) return;
            mPlaces.push_back({label, name, target, bucket});
        };
        if (query.empty())
        {
            for (S32 i = 0; i < bucketCount; ++i) add(folderName(Bucket(i)), folderName(Bucket(i)), LLUUID::null, i);
            for (const auto& p : mProposals) if (p.target.notNull()) add(p.destination, p.destination, p.target, -1);
        }
        else
        {
            if (!mFoldersLoaded) { mFolders = AeloInventorySort::folders(); mFoldersLoaded = true; }
            struct Found { S32 rank; Place place; };
            std::vector<Found> found;
            bool exact = false;
            for (S32 i = 0; i < bucketCount; ++i)
                if (const S32 rank = matchRank(folderName(Bucket(i)), query))
                {
                    found.push_back({rank, {folderName(Bucket(i)), folderName(Bucket(i)), LLUUID::null, i}});
                    exact |= rank == 4;
                }
            for (const auto& folder : mFolders)
                if (const S32 rank = matchRank(folder.name, query))
                {
                    found.push_back({rank, {folder.parent.empty() ? folder.name : folder.name + "  in " + folder.parent, folder.name, folder.id, -1}});
                    exact |= rank == 4;
                }
            std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b)
            {
                return a.rank != b.rank ? a.rank > b.rank : a.place.name.size() < b.place.name.size();
            });
            for (const auto& f : found) { add(f.place.label, f.place.name, f.place.target, f.place.bucket); if (mPlaces.size() >= 24) break; }
            if (!exact)
            {
                const Place fresh{"+ New folder \xE2\x80\x9C" + query + "\xE2\x80\x9D", query, LLUUID::null, -1};
                mPlaces.insert(mPlaces.begin() + std::min<size_t>(mPlaces.size(), 3), fresh);
            }
        }
    }
    const S32 first = card.mTop - 79;
    S32 x = card.mLeft + 14, row = 0;
    bool any = false;
    for (const auto& place : mPlaces)
    {
        // Never a folder that is itself being moved, or anything inside it.
        const bool inside = place.target.notNull() && std::any_of(picked.begin(), picked.end(), [&](size_t i)
            { return mProposals[i].folder && holds(mProposals[i].id, place.target); });
        if (inside) continue;
        const S32 w = std::min(AeloRPDraw::textWidth(place.label, true) + 36, 300);
        if (x + w > card.mRight - 14) { x = card.mLeft + 14; if (++row == 3) break; }
        const S32 y = first - row * 28;
        const LLRect box(x, y + 12, x + w, y - 12);
        const bool here = std::all_of(picked.begin(), picked.end(), [&](size_t i)
        {
            const auto& p = mProposals[i];
            return p.sure && p.target == place.target && lower(p.destination) == lower(place.name);
        });
        Proposal look;
        look.bucket = place.bucket < 0 ? Bucket::Other : Bucket(place.bucket);
        const LLColor4 tone = place.bucket < 0 ? c.accent : toneFor(look, c);
        const F32 fill = box.pointInRect(mx, my) ? .34f : here ? .26f : .13f;
        AurexaProfileDraw::rounded(box, 12.f, tone % fill, tone % fill);
        AurexaProfileDraw::ellipse(LLRect(x + 10, y + 4, x + 18, y - 4), tone);
        AeloRPDraw::text(place.label, x + 24, y, blend(tone, c.text, c.light ? .7f : .35f), true, w - 32);
        if (here) gl_rect_2d(LLRect(x + 24, y - 9, x + w - 12, y - 10), tone % .8f, true);
        hit(box, [this, place]() { send(place.name, place.target); });
        if (!any) { any = true; mFirstPlace = place; }
        x += w + 6;
    }
    mHasPlace = any;

    // Remember it, so the next ones go there on their own.
    const S32 by = card.mBottom + 15;
    right = card.mRight - 8;
    if (changed) link("Use Aelo's suggestion again", right, by, [this]()
    {
        for (const auto& id : mSelected) mChoices.erase(id);
        select({});
        rescan();
        status("Back to the suggested folder.");
    });
    if (!terms.empty() && terms.size() <= 4)
    {
        std::string words = terms.front();
        for (size_t i = 1; i < terms.size(); ++i) words += ", " + terms[i];
        const LLRect tick(card.mLeft + 16, by + 8, card.mLeft + 32, by - 8);
        checkbox(tick, mRemember, c);
        const std::string label = "From now on, put everything with " + words + " there too";
        const S32 wide = std::min(AeloRPDraw::textWidth(label, false) + 4, right - tick.mRight - 20);
        AeloRPDraw::text(label, tick.mRight + 9, by, mRemember ? c.text : c.muted, false, wide);
        hit(LLRect(card.mLeft + 8, by + 13, tick.mRight + 9 + wide, by - 13), [this]() { mRemember = !mRemember; });
        mTerms = words;
    }
    else mTerms.clear();
}

void LLFloaterAeloInventorySort::select(const std::set<LLUUID>& ids)
{
    const bool was = !mSelected.empty();
    mSelected = ids;
    if (ids.empty() || !was)
    {
        // Each new selection starts with a clean field and no rule.
        mRemember = false;
        getChild<LLLineEditor>("dest_folder")->setText(LLStringUtil::null);
    }
}

// A click on a thing selects it or lets it go; Shift takes everything between.
void LLFloaterAeloInventorySort::pick(size_t index, bool range)
{
    if (mBusy || index >= mProposals.size()) return;
    setFocus(true);
    auto next = mSelected;
    const LLUUID id = mProposals[index].id;
    const auto list = shown();
    const auto at = [this, &list](const LLUUID& wanted)
    {
        return std::find_if(list.begin(), list.end(), [&](size_t i) { return mProposals[i].id == wanted; });
    };
    auto from = at(mAnchor), to = at(id);
    if (range && from != list.end() && to != list.end())
    {
        if (to < from) std::swap(from, to);
        for (auto it = from; it <= to; ++it) next.insert(mProposals[*it].id);
    }
    else if (!next.erase(id)) next.insert(id);
    mAnchor = id;
    select(next);
}

// Your choice for everything selected. It stays through later scans.
void LLFloaterAeloInventorySort::send(const std::string& folder, const LLUUID& target)
{
    if (mBusy || mSelected.empty()) return;
    const auto ids = mSelected;
    const std::string terms = mRemember ? mTerms : std::string();
    for (const auto& id : ids) mChoices[id] = {folder, target};
    for (size_t i = 0; i < mProposals.size(); ++i)
        if (ids.count(mProposals[i].id)) { choose(mProposals[i]); mTicked[i] = true; }
    select({});
    std::string said = ids.size() == 1 ? "It goes to " : std::to_string(ids.size()) + " things go to ";
    said += folder;
    if (!terms.empty())
    {
        auto list = AeloInventorySort::rules();
        AeloInventorySort::remember(list, terms, folder);
        AeloInventorySort::setRules(list);
        rescan();
        said += ", and so will everything with " + terms;
    }
    if (!mFilter.empty() && shown().empty()) mFilter.clear();
    status(said + ". Press Sort when you are ready.");
}

void LLFloaterAeloInventorySort::choose(Proposal& p) const
{
    const auto found = mChoices.find(p.id);
    if (found == mChoices.end()) return;
    p.destination = found->second.folder;
    p.target = found->second.target;
    p.bucket = AeloInventorySort::Bucket::Other;
    for (S32 i = 0; i < AeloInventorySort::bucketCount; ++i)
        if (p.destination == AeloInventorySort::folderName(AeloInventorySort::Bucket(i))) p.bucket = AeloInventorySort::Bucket(i);
    p.rule = false;
    p.sure = p.chosen = true;
    p.why = "your choice";
}

bool LLFloaterAeloInventorySort::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    mMask = mask;
    for (const auto& hit : mHits)
        if (hit.box.pointInRect(x, y))
        {
            const auto fn = hit.fn;
            fn();
            return true;
        }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloInventorySort::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (mList.pointInRect(x, y)) { mScroll += clicks * rowHeight; return true; }
    if (mSelected.empty() && mRulesCard.pointInRect(x, y) && mRules.size() > 3) { mRuleScroll += clicks; return true; }
    return LLFloater::handleScrollWheel(x, y, clicks);
}

bool LLFloaterAeloInventorySort::handleKeyHere(KEY key, MASK mask)
{
    if (isMinimized() || isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    if (key == KEY_ESCAPE && mask == MASK_NONE && !mSelected.empty()) { select({}); return true; }
    if (key == 'A' && mask == MASK_CONTROL && !mBusy)
    {
        std::set<LLUUID> all;
        for (size_t i : shown()) all.insert(mProposals[i].id);
        select(all);
        return true;
    }
    return LLAeloScrollFloater::handleKeyHere(key, mask);
}
