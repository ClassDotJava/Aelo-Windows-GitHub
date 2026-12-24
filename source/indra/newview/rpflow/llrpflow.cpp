/** Local, bounded, effective-only Flow runtime and native trace collector. LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrpflow.h"
#include "llrpflowbenchmark.h"
#include "llaelorealism.h"
#include "llaelobackgroundbudget.h"
#include "llaelophotostudio.h"
#include "llaeloreplay.h"
#include "llaurexarp.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llcallingcard.h"
#include "llface.h"
#include "lldrawable.h"
#include "llfile.h"
#include "llfilepicker.h"
#include "llviewermenufile.h"
#include "llfloaterimsessiontab.h"
#include "llimview.h"
#include "llfocusmgr.h"
#include "llnotificationsutil.h"
#include "llperfstats.h"
#include "llselectmgr.h"
#include "llstartup.h"
#include "lltexturefetch.h"
#include "llviewercontrol.h"
#include "llviewerdisplay.h"
#include "llviewerobject.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llviewerregion.h"
#include "llvoavatar.h"
#include "workqueue.h"
#include "llaeloinventorysearch.h"
#include <memory>
#include <unordered_set>
#include <sstream>
#include <iomanip>
#include <filesystem>

// Owned by the native snapshot renderer in llviewerdisplay.cpp.
extern bool gSnapshot;

namespace RPFlow
{
namespace
{
std::filesystem::path nativePath(const std::string &value)
{
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
}

struct Texture
{
    LLUUID id;
    Priority priority = Priority::Ordinary;
    F64 until = 0., queuedAt = 0.;
    U32 frame = ~U32(0);
};
struct Avatar
{
    LLUUID id;
    RPFlowPolicy::Crowd crowd;
    F64 used = 0.;
    U32 counted = ~U32(0);
};
struct Runtime
{
    RPFlowPolicy::FrameBudget budget;
    std::array<Texture, 1024> textures;
    std::array<Avatar, 512> avatars;
    LLUUID account, session, region, interaction, picked;
    F64 pickedAt = 0., pressureAt = -1., lastConfig = 0.;
    bool suspended = false;
    unsigned crowdChanges = 0;
    double foregroundInventoryMs = 0.;
    bool inventoryForeground = false;
    std::string exclusions;
};
struct Meter
{
    RPFlowPolicy::Ring<1024> ring;
    RPFlowPolicy::Sample current;
    std::array<unsigned, RPFlowPolicy::taskCount> depth{};
    double started = 0., foreground = 0., lastForeground = 8., lastBackground = 0., ownMs = 0.;
    unsigned epoch = 0;
    U32 frame = 0;
};
struct Trace
{
    RPFlowPolicy::Ring<16384> frames;
};
std::unique_ptr<Runtime> runtime;
std::unique_ptr<Meter> meter;
std::unique_ptr<Trace> trace;
unsigned epoch = 0;
bool notice = false, calibrating = false;
F64 calibrationAt = 0., calibrationSum = 0.;
unsigned calibrationCount = 0;
RPFlowPolicy::Preset requested()
{
    static LLCachedControl<bool> flag(gSavedSettings, "RPFlowEnabled", false);
    static LLCachedControl<U32> setting(gSavedSettings, "RPFlowPreset", 1);
    return !flag() ? RPFlowPolicy::Preset::Off : RPFlowPolicy::Preset(llclamp(U32(setting), 0u, 2u));
}
bool world()
{
    return LLStartUp::getStartupState() == STATE_STARTED && gAgent.getID().notNull() && gAgent.getRegion();
}
void unhook()
{
    AeloBackgroundBudget::admitThumbnail = nullptr;
    AeloBackgroundBudget::inventorySeconds = nullptr;
    AeloBackgroundBudget::recordThumbnail = nullptr;
    AeloBackgroundBudget::recordInventory = nullptr;
}
Texture *texture(const LLUUID &id)
{
    if (!runtime)
        return nullptr;
    const auto hash = id.getCRC32();
    for (U32 n = 0; n < 16; ++n)
    {
        auto &slot = runtime->textures[(hash + n) & 1023u];
        if (slot.id == id)
            return &slot;
        if (slot.id.isNull() || slot.until < LLTimer::getElapsedSeconds() - 5.)
        {
            slot = {};
            slot.id = id;
            return &slot;
        }
    }
    return nullptr;
}
// What is selected, gathered once a frame. Searching the selection again for
// every face of every texture made the viewer lag whenever anything was selected.
const std::unordered_set<const LLViewerObject*>& selectedObjects()
{
    static std::unordered_set<const LLViewerObject*> objects;
    static U32 gathered = U32_MAX;
    const U32 frame = LLFrameTimer::getFrameCount();
    if (gathered != frame)
    {
        gathered = frame;
        objects.clear();
        auto selection = LLSelectMgr::getInstance()->getSelection();
        for (auto it = selection->begin(); it != selection->end(); ++it)
            if (auto *object = (*it)->getObject())
                objects.insert(object);
    }
    return objects;
}
Priority classify(LLViewerFetchedTexture &image)
{
    const auto boost = image.getBoostLevel();
    if (boost == LLGLTexture::BOOST_AVATAR_SELF || boost == LLGLTexture::BOOST_AVATAR_BAKED_SELF)
        return Priority::Self;
    if (boost == LLGLTexture::BOOST_SELECTED || boost == LLGLTexture::BOOST_PREVIEW ||
        boost == LLGLTexture::BOOST_UI || boost == LLGLTexture::BOOST_HUD)
        return Priority::Focus;
    if (auto *cached = texture(image.getID()); cached && meter && cached->frame == meter->frame)
        return cached->priority;
    RPFlowPolicy::Demand demand;
    unsigned checked = 0;
    const auto &selected = selectedObjects();
    for (U32 channel = 0; channel < LLRender::NUM_TEXTURE_CHANNELS && checked < 8; ++channel)
    {
        const S32 count = image.getNumFaces(channel);
        const auto *faces = image.getFaceList(channel);
        if (!faces)
            continue;
        for (S32 n = 0; n < count && checked < 8; ++n, ++checked)
        {
            auto *face = (*faces)[std::size_t(n)];
            auto *object = face ? face->getViewerObject() : nullptr;
            if (!object)
                continue;
            demand.visible |= face->getDrawable() && face->getDrawable()->isVisible();
            auto *avatar = object->getAvatar();
            demand.self |= object->getID() == gAgent.getID() || (avatar && avatar->isSelf());
            auto *root = object->getRootEdit();
            demand.focus |= !selected.empty() && (selected.count(object) || (root && selected.count(root)));
            demand.interaction |= runtime && ((object->getID() == runtime->interaction) ||
                                              (root && root->getID() == runtime->interaction));
            if (demand.self)
                break;
        }
    }
    auto p = RPFlowPolicy::priority(demand);
    const F64 now = LLTimer::getElapsedSeconds();
    if (auto *cached = texture(image.getID()))
    {
        if (p >= Priority::Visible)
        {
            cached->priority = p;
            cached->until = now + (p >= Priority::Interaction ? 2. : .5);
        }
        else if (now < cached->until)
            p = cached->priority;
        else
            cached->priority = p;
        if (meter)
            cached->frame = meter->frame;
    }
    return p;
}
bool protect(LLVOAvatar &avatar)
{
    if (avatar.isSelf() || avatar.isControlAvatar() || capturing())
        return true;
    if ((avatar.getPositionAgent() - gAgent.getPositionAgent()).lengthSquared() < 400.f)
        return true;
    if (selectedObjects().count(&avatar))
        return true;
    if (runtime && avatar.getID() == runtime->interaction)
        return true;
    static LLCachedControl<bool> friends(gSavedSettings, "RPFlowProtectFriends", true);
    return friends && LLAvatarTracker::instance().isBuddy(avatar.getID());
}
bool thumbnail()
{
    return admit(Task::Thumbnail, Priority::Ordinary, .15);
}
double inventory(double native, bool interactive)
{
    if (!enabled() || capturing()) return native;
    runtime->inventoryForeground = interactive;
    if (interactive)
        return AeloInventorySearch::foregroundSeconds(native, runtime->foregroundInventoryMs);
    return allowance(Task::Inventory, native);
}
void inventoryCost(double seconds)
{
    if (runtime && runtime->inventoryForeground)
    {
        runtime->foregroundInventoryMs += seconds * 1000.;
        runtime->inventoryForeground = false;
    }
    if (meter)
    {
        meter->current.taskMs[std::size_t(Task::Inventory)] += seconds * 1000.;
        if (enabled())
            runtime->budget.charge(Task::Inventory, seconds * 1000.);
    }
}
void thumbnailCost(double seconds)
{
    if (meter)
    {
        meter->current.taskMs[std::size_t(Task::Thumbnail)] += seconds * 1000.;
        if (enabled())
            runtime->budget.charge(Task::Thumbnail, seconds * 1000.);
    }
}
void start(F64 now)
{
    const bool active = requested() != RPFlowPolicy::Preset::Off && world();
    if (!active && runtime)
    {
        unhook();
        runtime.reset();
    }
    if (!active && !trace && !calibrating)
    {
        meter.reset();
        return;
    }
    if (!meter)
    {
        meter = std::make_unique<Meter>();
        meter->epoch = ++epoch;
    }
    auto &m = *meter;
    m.started = now;
    m.current = {};
    m.depth.fill(0);
    m.ownMs = 0.;
    ++m.frame;
    if (active && !runtime)
    {
        runtime = std::make_unique<Runtime>();
        runtime->account = gAgent.getID();
        runtime->session = gAgent.getSessionID();
        runtime->region = gAgent.getRegion()->getRegionID();
        AeloRealism::resetPressure();
    }
    if (!runtime)
        return;
    auto &r = *runtime;
    if (r.account != gAgent.getID() || r.session != gAgent.getSessionID() ||
        r.region != gAgent.getRegion()->getRegionID())
    {
        r = Runtime();
        r.account = gAgent.getID();
        r.session = gAgent.getSessionID();
        r.region = gAgent.getRegion()->getRegionID();
        m.epoch = ++epoch;
        AeloRealism::resetPressure();
    }
    static LLCachedControl<std::string> excluded(gSavedSettings, "RPFlowExcludedRegions", "");
    static LLCachedControl<bool> excludeCreator(gSavedSettings, "RPFlowExcludeCreator", false),
        excludeRP(gSavedSettings, "RPFlowExcludeRoleplay", false);
    r.suspended = (excludeCreator && RPCreatorMode::active()) || (excludeRP && AurexaRP::active());
    const auto &list = excluded();
    const auto &region = gAgent.getRegion()->getName();
    if (!list.empty())
    {
        std::size_t from = 0;
        while (from <= list.size())
        {
            auto to = list.find(';', from);
            if (to == std::string::npos)
                to = list.size();
            const std::string_view part(list.data() + from, to - from);
            if (part == region)
                r.suspended = true;
            if (to == list.size())
                break;
            from = to + 1;
        }
    }
    r.interaction.setNull();
    if (auto *focus = dynamic_cast<LLView *>(gFocusMgr.getKeyboardFocus()))
        if (auto *im = focus->getParentByType<LLFloaterIMSessionTab>())
            r.interaction = LLIMModel::getInstance()->getOtherParticipantID(im->getKey().asUUID());
    const auto target =
        gViewerWindow ? gViewerWindow->getLastPick().getObject() : LLPointer<LLViewerObject>();
    if (target && target->getID() != r.picked)
    {
        r.picked = target->getID();
        r.pickedAt = now;
    }
    if (r.interaction.isNull() && target && now - r.pickedAt < 5.)
        r.interaction = target->getID();
    const auto pressure = AeloRealism::pressure();
    if (pressure.overloaded)
    {
        if (r.pressureAt < 0.)
            r.pressureAt = now;
    }
    else
        r.pressureAt = -1.;
    static LLCachedControl<F32> cap(gSavedSettings, "RPFlowWorkCapMs", 3.f);
    const auto mode = r.suspended ? RPFlowPolicy::Preset::Off : requested();
    r.budget.begin(mode, now, targetFPS(), std::max(0., m.lastForeground - m.lastBackground), double(cap()),
                   gTeleportDisplay || capturing(), AeloReplay::recording());
    r.crowdChanges = 0;
    r.foregroundInventoryMs = 0.;
    r.inventoryForeground = false;
    if (enabled())
    {
        AeloBackgroundBudget::admitThumbnail = thumbnail;
        AeloBackgroundBudget::inventorySeconds = inventory;
        AeloBackgroundBudget::recordThumbnail = thumbnailCost;
        AeloBackgroundBudget::recordInventory = inventoryCost;
    }
    else
        unhook();
}
void finish(F64 now)
{
    if (!meter)
        return;
    auto &m = *meter;
    m.current.wallMs = (now - m.started) * 1000.;
    m.current.flowMs = m.ownMs;
    m.current.valid =
        world() && gFocusMgr.getAppHasFocus() && m.current.wallMs > 0. && std::isfinite(m.current.wallMs);
    const auto data = AeloRealism::currentTimings();
    if (data.available && !data.paused && data.gpuMs[0] > 0.f && now - data.sampledAt < .5)
    {
        m.current.gpuMs = data.gpuMs[0];
        m.current.renderCpuMs = data.cpuMs;
    }
    if (auto *fetch = LLAppViewer::getTextureFetch())
        m.current.textureQueue = fetch->getNumRequests();
    if (runtime)
    {
        m.current.deferred = runtime->budget.deferred;
        m.lastBackground = runtime->budget.spentMs;
        if (runtime->budget.failed)
        {
            fail("Flow rejected an invalid scheduling measurement.");
        }
    }
    if (m.foreground > 0.)
        m.lastForeground = m.lastForeground * .9 + m.foreground * .1;
    m.foreground = 0.;
    m.ring.push(m.current);
    if (trace)
        trace->frames.push(m.current);
    if (enabled() && m.current.valid && !capturing())
        AeloRealism::observeFrame(now, F32(m.current.wallMs), targetFPS());
    if (calibrating && m.current.valid)
    {
        calibrationSum += m.current.wallMs;
        ++calibrationCount;
    }
    if (calibrating && now - calibrationAt >= 5.)
    {
        if (calibrationCount >= 30)
        {
            const double average = calibrationSum / double(calibrationCount);
            gSavedSettings.setF32("RPFlowWorkCapMs", F32(std::clamp(average * .15, .5, 4.)));
        }
        calibrating = false;
    }
    // Include admission/classification, observer finalization and ring copies.
    // GPU query collection is shared by both traced Off/On runs and is measured
    // separately through the required collector-only parity run.
    m.current.flowMs = m.ownMs + (F64(LLTimer::getElapsedSeconds()) - now) * 1000.;
    m.ring.newest().flowMs = m.current.flowMs;
    if (trace)
        trace->frames.newest().flowMs = m.current.flowMs;
    if (!runtime && !trace && !calibrating)
        meter.reset();
}
} // namespace
bool enabled()
{
    return runtime && requested() != RPFlowPolicy::Preset::Off && !runtime->suspended;
}
bool observing()
{
    return meter != nullptr;
}
unsigned targetFPS()
{
    if (LLPerfStats::tunables.userAutoTuneEnabled && LLPerfStats::tunables.userTargetFPS > 0)
        return std::clamp(LLPerfStats::tunables.userTargetFPS, 24u, 240u);
    static LLCachedControl<bool> governor(gSavedSettings, "AeloRealismGovernor", false);
    static LLCachedControl<U32> realism(gSavedSettings, "AeloRealismTargetFPS", 60),
        flow(gSavedSettings, "RPFlowTargetFPS", 60);
    return std::clamp(governor() ? realism() : flow(), 24u, 240u);
}
bool effectsAllowed()
{
    return enabled() && runtime->pressureAt >= 0. && LLTimer::getElapsedSeconds() - runtime->pressureAt >= 5.;
}
bool capturing()
{
    return gSnapshot || AeloPhoto::cameraMode();
}
Frame::Frame()
{
    if (requested() == RPFlowPolicy::Preset::Off && !trace && !runtime && !calibrating)
        return;
    mStarted = LLTimer::getElapsedSeconds();
    start(mStarted);
    mActive = observing();
    if (mActive)
        meter->ownMs += (LLTimer::getElapsedSeconds() - mStarted) * 1000.;
}
Frame::~Frame()
{
    if (mActive)
        finish(LLTimer::getElapsedSeconds());
}
Scope::Scope(Task task, bool background, U64 bytes) : mTask(task), mBackground(background), mBytes(bytes)
{
    if (!meter)
        return;
    const auto index = std::size_t(task);
    if (index >= RPFlowPolicy::taskCount)
        return;
    const F64 begin = LLTimer::getElapsedSeconds();
    mEpoch = meter->epoch;
    mOwner = meter->depth[index]++ == 0;
    if (mOwner)
        mStarted = begin;
    recordOwnCost(F64(LLTimer::getElapsedSeconds()) - begin);
}
Scope::~Scope()
{
    if (!meter || mEpoch != meter->epoch)
        return;
    const auto index = std::size_t(mTask);
    if (index >= RPFlowPolicy::taskCount)
        return;
    if (meter->depth[index])
        --meter->depth[index];
    if (!mOwner)
        return;
    const F64 begin = LLTimer::getElapsedSeconds();
    const double ms = (begin - mStarted) * 1000.;
    meter->current.taskMs[index] += ms;
    if (mBackground && enabled())
        runtime->budget.charge(mTask, ms, mBytes);
    recordOwnCost(F64(LLTimer::getElapsedSeconds()) - begin);
}
void recordOwnCost(double seconds)
{
    if (meter)
        meter->ownMs += std::max(0., seconds) * 1000.;
}
OwnedScope::OwnedScope()
{
    if (meter)
        mStarted = LLTimer::getElapsedSeconds();
}
OwnedScope::~OwnedScope()
{
    if (mStarted > 0.)
        recordOwnCost(F64(LLTimer::getElapsedSeconds()) - mStarted);
}
void foregroundComplete()
{
    if (meter)
        meter->foreground = (LLTimer::getElapsedSeconds() - meter->started) * 1000.;
}
bool admit(Task task, Priority priority, double estimateMs, U64 bytes)
{
    if (!enabled() || capturing())
        return true;
    const F64 begin = LLTimer::getElapsedSeconds();
    const bool result = runtime->budget.admit(task, priority, estimateMs, bytes, begin);
    if (meter)
        meter->ownMs += (LLTimer::getElapsedSeconds() - begin) * 1000.;
    return result;
}
double allowance(Task task, double nativeSeconds)
{
    if (!enabled() || capturing())
        return nativeSeconds;
    if (!admit(task, Priority::Ordinary, .1))
        return 0.;
    return std::min(nativeSeconds,
                    std::max(.0001, runtime->budget.remaining(LLTimer::getElapsedSeconds()) * .001));
}
void queueDepth(Task task, S32 count)
{
    if (!meter)
        return;
    if (task == Task::Mesh)
        meter->current.meshQueue = count;
    if (task == Task::TextureFetch)
        meter->current.textureQueue = count;
}
float texturePriority(LLViewerFetchedTexture &image, float native)
{
    if (!enabled() || native <= 0.f)
        return native;
    const F64 begin = LLTimer::getElapsedSeconds();
    const auto p = classify(image);
    const auto result = RPFlowPolicy::fetchPriority(native, p);
    if (meter)
        meter->ownMs += (LLTimer::getElapsedSeconds() - begin) * 1000.;
    return result;
}
Priority demand(LLViewerFetchedTexture &image)
{
    if (!enabled())
        return Priority::Ordinary;
    OwnedScope cost;
    return classify(image);
}
int uploadRank(LLViewerFetchedTexture &image)
{
    if (!enabled())
        return 0;
    OwnedScope cost;
    const F64 now = LLTimer::getElapsedSeconds();
    auto *slot = texture(image.getID());
    if (slot && slot->queuedAt <= 0.)
        slot->queuedAt = now;
    if (slot && now - slot->queuedAt >= 2.)
        return int(Priority::Aged);
    return int(classify(image));
}
void uploaded(LLViewerFetchedTexture &image)
{
    if (enabled())
        if (auto *slot = texture(image.getID()))
            slot->queuedAt = 0.;
}
float impostorFactor(LLVOAvatar &avatar, float native, bool userAllows)
{
    if (!enabled() || !userAllows)
        return native;
    const F64 begin = LLTimer::getElapsedSeconds();
    const auto hash = avatar.getID().getCRC32();
    Avatar *cell = nullptr;
    for (U32 n = 0; n < 16; ++n)
    {
        auto &slot = runtime->avatars[(hash + n) & 511u];
        if (slot.id == avatar.getID())
        {
            cell = &slot;
            break;
        }
        if (slot.id.isNull() || begin - slot.used > 10.)
        {
            slot = {};
            slot.id = avatar.getID();
            cell = &slot;
            break;
        }
    }
    if (!cell)
        return native;
    cell->used = begin;
    static LLCachedControl<U32> strength(gSavedSettings, "RPFlowCrowdStrength", 1);
    const bool protectedSubject = protect(avatar) || strength() == 0;
    const auto previous = cell->crowd;
    int tier = cell->crowd.update(begin, AeloRealism::pressure().overloaded, protectedSubject);
    if (tier != previous.tier && !protectedSubject)
    {
        if (runtime->crowdChanges >= 2)
        {
            cell->crowd = previous;
            tier = previous.tier;
        }
        else
            ++runtime->crowdChanges;
    }
    if (meter && cell->counted != meter->frame)
    {
        cell->counted = meter->frame;
        if (tier == 1)
            ++meter->current.crowdTier1;
        if (tier == 2)
            ++meter->current.crowdTier2;
    }
    const float result = native * (tier == 2 ? (strength() > 1 ? .60f : .72f) : tier == 1 ? .88f : 1.f);
    if (meter)
        meter->ownMs += (LLTimer::getElapsedSeconds() - begin) * 1000.;
    return result;
}
void setPreset(unsigned value)
{
    gSavedSettings.setU32("RPFlowPreset", std::min(value, 2u));
    gSavedSettings.setBOOL("RPFlowEnabled", value != 0);
    notice = false;
}
void fail(const std::string &reason)
{
    unhook();
    runtime.reset();
    gSavedSettings.setBOOL("RPFlowEnabled", false);
    if (!notice)
    {
        notice = true;
        LLNotificationsUtil::add(
            "GenericAlert",
            LLSD().with("MESSAGE",
                        reason + " Flow was turned off; your saved graphics settings were not changed."));
    }
}
void update()
{
    OwnedScope cost;
    if (runtime &&
        (!world() || runtime->account != gAgent.getID() || runtime->session != gAgent.getSessionID()))
    {
        unhook();
        runtime.reset();
    }
    Benchmark::update();
    updateUI();
}
void shutdown()
{
    Benchmark::shutdown();
    unhook();
    runtime.reset();
    meter.reset();
    trace.reset();
    calibrating = false;
    AeloRealism::resetPressure();
    ++epoch;
    updateUI();
}
const RPFlowPolicy::Ring<1024> *measurements()
{
    return meter ? &meter->ring : nullptr;
}
std::string status()
{
    if (calibrating)
        return "Learning this scene";
    if (!runtime)
        return "Off";
    if (runtime->suspended)
        return "Paused in this situation";
    if (!meter || meter->ring.count < 8)
        return "Measuring";
    const auto &s = meter->current;
    if (s.crowdTier1 || s.crowdTier2)
        return "Balancing crowd";
    bool overdue = false;
    const F64 now = LLTimer::getElapsedSeconds();
    for (double t : runtime->budget.waitingSince)
        overdue |= t > 0. && now - t > 2.;
    if (overdue)
        return "Catching up";
    if (s.textureQueue > 0 || s.meshQueue > 0)
        return "Loading surroundings";
    return s.valid && !AeloRealism::pressure().overloaded ? "Smooth" : "Measuring";
}
std::string details()
{
    if (!meter || meter->ring.count == 0)
        return "No native frame samples yet.";
    const auto &s = meter->ring.at(meter->ring.count - 1);
    std::ostringstream out;
    out << std::fixed << std::setprecision(2) << "Full frame " << s.wallMs << " ms · Flow " << s.flowMs
        << " ms\n";
    if (s.gpuMs >= 0)
        out << "World GPU " << s.gpuMs << " ms · Render CPU " << s.renderCpuMs << " ms\n";
    else
        out << "GPU/render query unavailable\n";
    out << "Effective target " << targetFPS() << " FPS · Texture requests " << s.textureQueue
        << " · Mesh completions ";
    if (s.meshQueue >= 0)
        out << s.meshQueue;
    else
        out << "unavailable";
    out << "\nCrowd tiers " << s.crowdTier1 << " / " << s.crowdTier2 << " · Deferred ";
    unsigned deferred = 0;
    for (auto n : s.deferred)
        deferred += n;
    out << deferred << "\n";
    for (std::size_t n = 0; n < RPFlowPolicy::taskCount; ++n)
        out << RPFlowPolicy::taskNames[n] << ' ' << s.taskMs[n] << " ms  ";
    out << "\nTask scopes can overlap; they are not additive. Native limits remain authoritative.";
    return out.str();
}
void startTrace()
{
    if (!trace)
    {
        trace = std::make_unique<Trace>();
        notice = false;
    }
}
bool tracing()
{
    return trace != nullptr;
}
void stopTrace()
{
    if (!trace)
        return;
    auto data = std::shared_ptr<Trace>(trace.release());
    const LLUUID session = gAgent.getSessionID();
    LLFilePickerReplyThread::startPicker(
        [data, session](const std::vector<std::string> &files, auto, auto) {
            if (files.empty() || session != gAgent.getSessionID())
                return;
            auto main = LL::WorkQueue::getInstance("mainloop"),
                 worker = LL::WorkQueue::getInstance("General");
            if (!main || !worker)
                return;
            const auto path = files.front();
            main->postTo(
                worker,
                [data, path] {
                    llofstream out(nativePath(path), std::ios::binary | std::ios::trunc);
                    if (!out)
                        return false;
                    out << "# "
                           "aelo-flow-1\nframe,wall_ms,flow_ms,gpu_ms,render_cpu_ms,texture_queue,mesh_"
                           "completions,crowd_tier1,crowd_tier2,valid";
                    for (const auto *name : RPFlowPolicy::taskNames)
                        out << ',' << name << "_ms";
                    out << '\n' << std::setprecision(8);
                    for (std::size_t n = 0; n < data->frames.count; ++n)
                    {
                        const auto &s = data->frames.at(n);
                        out << n << ',' << s.wallMs << ',' << s.flowMs << ',' << s.gpuMs << ','
                            << s.renderCpuMs << ',' << s.textureQueue << ',' << s.meshQueue << ','
                            << s.crowdTier1 << ',' << s.crowdTier2 << ',' << int(s.valid);
                        for (double ms : s.taskMs)
                            out << ',' << ms;
                        out << '\n';
                    }
                    out.flush();
                    return out.good();
                },
                [session](bool ok) {
                    if (session == gAgent.getSessionID())
                        LLNotificationsUtil::add(
                            "GenericAlert",
                            LLSD().with("MESSAGE",
                                        ok ? std::string("Local native trace saved. Nothing was sent to "
                                                         "Aelo; use the paired-run tools to analyze it.")
                                           : std::string("The trace could not be saved.")));
                });
        },
        LLFilePicker::FFSAVE_ALL, "Aelo-flow.csv");
}
void calibrate()
{
    calibrating = true;
    calibrationAt = LLTimer::getElapsedSeconds();
    calibrationSum = 0.;
    calibrationCount = 0;
}
void resetCalibration()
{
    calibrating = false;
    gSavedSettings.setF32("RPFlowWorkCapMs", 3.f);
}
} // namespace RPFlow
