/** What has just arrived in the inventory. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloarrivals.h"
#include "llapp.h"
#include "llcoros.h"
#include "lldir.h"
#include "lleventtimer.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llinventoryobserver.h"
#include "lltimer.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "workqueue.h"
#include <map>
#include <set>

namespace AeloArrivals
{
namespace
{
Book book;
U32 changes = 1;
bool dirty = false, scanned = false;
F64 nextSave = 0.;
std::set<LLUUID> delivered; // folders that came before the book was ready
std::vector<LLUUID> waiting;  // folders the first reading still has to visit
size_t total = 0, found = 0;
// A box hands over a folder, but not what is in it: that is only known once
// the folder has been asked for. Each is kept here until it has answered,
// with the time to give up on it (0 until it is first asked for).
std::map<LLUUID, F64> unread;

Id plain(const LLUUID& id)
{
    Id out;
    std::memcpy(out.data(), id.mData, out.size());
    return out;
}
std::string file() { return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo_new_things.bin"); }

// Links only point at things, and the viewer makes calling cards by itself.
bool counts(const LLViewerInventoryItem* item)
{
    return item && !item->getIsLinkType() && item->getType() != LLAssetType::AT_CALLINGCARD;
}
bool mine(const LLUUID& id) { return gInventory.isObjectDescendentOf(id, gInventory.getRootFolderID()); }

// Bulk packets have no dedicated observer flag. Mark only the coroutine
// dispatching one, so an interleaved AIS fetch cannot inherit the delivery.
LLCoros::coro::id bulkSender;
struct BulkScope
{
    LLCoros::coro::id previous = std::exchange(bulkSender, LLCoros::get_self());
    ~BulkScope() { bulkSender = previous; }
};

bool inDelivery(const LLViewerInventoryItem* item)
{
    LLUUID at = item->getParentUUID();
    for (S32 step = 0; at.notNull() && step < 60; ++step)
    {
        if (delivered.count(at)) return true;
        const auto* folder = gInventory.getCategory(at);
        at = folder ? folder->getParentUUID() : LLUUID::null;
    }
    return false;
}

void note(const LLViewerInventoryItem* item, bool arrived)
{
    if (book.knows(plain(item->getUUID()))) return;
    if (book.add(plain(item->getUUID()), arrived, time_corrected(), item->getCreationDate())) ++changes;
    dirty = true;
}

struct Watch final : public LLInventoryObserver
{
    void changed(U32 mask) override
    {
        if (!(mask & ADD)) return;
        const auto& added = gInventory.getAddedIDs();
        if (added.empty()) return;
        if (mask != ALL)
            for (const auto& id : added)
                if (const auto* folder = gInventory.getCategory(id);
                    folder && folder->getVersion() == LLViewerInventoryCategory::VERSION_UNKNOWN && mine(id))
                    unread.emplace(id, 0.);
        // Background inventory fetches can notify us with no message reader.
        // CREATE alone also occurs on AIS sync. ALL is the startup refresh.
        const bool handed = !book.ready() && mask != ALL &&
            ((mask & UPDATE_CREATE) || bulkSender == LLCoros::get_self());
        // Folders first: what is inside a new one is new as well.
        if (handed)
            for (const auto& id : added) if (gInventory.getCategory(id)) delivered.insert(id);
        if (!book.ready() && !handed && delivered.empty()) return;
        for (const auto& id : added)
        {
            const auto* item = gInventory.getItem(id);
            if (!counts(item) || !mine(id)) continue;
            if (book.ready()) note(item, true);
            else if (handed || inDelivery(item)) note(item, true);
        }
    }
};

// Asks for what is inside the folders that came. The things in them, and any
// folders in those, then reach Watch by themselves. Asking again while a
// folder is on its way does nothing, so this also tries again when one fails.
// Only after the login has loaded everything: until then that does the asking.
void readFolders()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    S32 asked = 0;
    for (auto it = unread.begin(); it != unread.end() && asked < 20;)
    {
        auto* folder = gInventory.getCategory(it->first);
        if (!folder || folder->getVersion() != LLViewerInventoryCategory::VERSION_UNKNOWN || (it->second > 0. && now > it->second))
        {
            it = unread.erase(it);
            continue;
        }
        if (it->second <= 0.) it->second = now + 600.;
        if (folder->fetch()) ++asked;
        ++it;
    }
}

// Reads everything you own once, a little at a time, after it has all loaded.
void scan()
{
    if (waiting.empty() && total == 0) waiting.push_back(gInventory.getRootFolderID());
    LLTimer timer;
    while (!waiting.empty())
    {
        const LLUUID folder = waiting.back();
        waiting.pop_back();
        LLInventoryModel::cat_array_t* folders = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        gInventory.getDirectDescendentsOf(folder, folders, items);
        if (folders) for (const auto& each : *folders) if (each) waiting.push_back(each->getUUID());
        if (items)
            for (const auto& each : *items)
                if (counts(each.get()))
                {
                    ++total;
                    if (!book.knows(plain(each->getUUID()))) { ++found; note(each.get(), book.ready()); }
                }
        if (timer.getElapsedTimeF32() > .002f) return;
    }
    scanned = true;
    book.finish(total, found, time_corrected());
    delivered.clear();
    dirty = true;
    ++changes;
}

// Nothing stays new for good, also while the viewer is open all day.
void leave()
{
    static LLCachedControl<U32> hours(gSavedSettings, "AeloInventoryNewHours", 24);
    static F64 next = 0.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < next) return;
    next = now + 20.;
    book.keepFor(std::int64_t(hours()) * hour);
    if (book.tidy(time_corrected())) { dirty = true; ++changes; }
}

void save()
{
    dirty = false;
    nextSave = LLFrameTimer::getElapsedSeconds() + 60.;
    const auto write = [path = file(), data = book.write(time_corrected())]
    {
        // Written beside the old one first, so it is never left half done.
        const std::string fresh = path + ".new";
        {
            llofstream out(fresh, std::ios::binary | std::ios::trunc);
            out.write(data.data(), std::streamsize(data.size()));
            out.flush();
            if (!out.good()) return;
        }
        LLFile::remove(path, ENOENT);
        LLFile::rename(fresh, path);
    };
    const auto worker = LL::WorkQueue::getInstance("General");
    if (!worker || !worker->post(write)) write();
}
}

void processBulkUpdate(LLMessageSystem* message, void** data)
{
    const BulkScope scope;
    LLInventoryModel::processBulkUpdateInventory(message, data);
}

void start()
{
    static bool started = false;
    if (started) return;
    started = true;
    for (const auto& path : {file(), file() + ".new"})
    {
        llifstream in(path, std::ios::binary);
        if (in.is_open() && book.read(std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()))) break;
    }
    leave();
    gInventory.addObserver(new Watch);
    LLEventTimer::run_every(.1f, []
    {
        if (LLApp::isExiting() || !gInventory.isInventoryUsable()) return;
        leave();
        if (scanned && !unread.empty()) readFolders();
        if (!scanned) { if (LLInventoryModelBackgroundFetch::instance().isEverythingFetched()) scan(); }
        else if (dirty && LLFrameTimer::getElapsedSeconds() > nextSave) save();
    });
}

std::int64_t when(const LLUUID& id) { return book.when(plain(id), time_corrected()); }
std::uint32_t serial() { return changes; }
void clear() { book.clear(); dirty = true; ++changes; }
}
