// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelologinportrait.h"
#include "llaurexarlv.h"
#include "rprigpreview/llrprigavatarsnapshot.h"
#include "rprigpreview/llrprigbodycomposition.h"
#include "rprigpreview/llrprigrenderer.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llavatarnamecache.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llimagepng.h"
#include "llinventorymodel.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewerjointattachment.h"
#include "llviewernetwork.h"
#include "llviewerregion.h"
#include "llvoavatarself.h"
#include "workqueue.h"
#include <array>
#include <cstring>
#include <cmath>
#include <limits>

using namespace RPRigPreview;

namespace AeloLoginPortrait
{
// The frame clock as plain seconds (the timer itself returns a unit type).
static F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

namespace
{
constexpr int pictureWidth = 360, pictureHeight = 480;
constexpr F64 firstDelay = 40., interval = 600., afterOutfit = 25., textureWait = 20.;
constexpr S32 maxAccounts = 64;

enum class Step { Idle, Standard, Building, Textures, Reading, Frames, FrameRead, Saving };

struct State
{
    LLUUID session;
    Step step = Step::Idle;
    U64 ticket = 0;
    F64 due = 0., deadline = 0., nextNote = 0.;
    S32 outfitVersion = -1;
    Rig standard, rig;
    Renderer renderer;
    LLPointer<LLImageRaw> still, sheet; // the picture and its living frames, while they are recorded
    int frame = 0;
};
// Kept for the whole run and never destroyed: its GL objects are released
// after every picture, and must not be touched after the window closes.
State& state()
{
    static State* value = new State;
    return *value;
}

std::string folder()
{
    return gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, "aelo_portraits");
}

std::string fileFor(const std::string& user_key)
{
    LLUUID id;
    id.generate("aelo-portrait:" + user_key);
    return gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, "aelo_portraits", id.asString() + ".png");
}

std::string motionFor(const std::string& user_key)
{
    // ".motion2": recorded with the smoother wave and the upright flight.
    // Sheets from before are left unused and re-recorded on the next login.
    auto path = fileFor(user_key);
    return path.substr(0, path.size() - 4) + ".motion2.png";
}

std::string oldMotionFor(const std::string& user_key)
{
    auto path = fileFor(user_key);
    return path.substr(0, path.size() - 4) + ".motion.png";
}

bool liveEnabled()
{
    return gSavedSettings.getBOOL("AeloLoginLivePortraits");
}

// Copies one recorded frame into its cell on the sheet.
void place(LLImageRaw& sheet, const LLImageRaw& frame, int index)
{
    if (frame.getWidth() != Sheet::frameWidth || frame.getHeight() != Sheet::frameHeight || frame.getComponents() != 4) return;
    const int column = index % Sheet::columns, row = index / Sheet::columns;
    const std::size_t stride = std::size_t(Sheet::width) * 4, line = std::size_t(Sheet::frameWidth) * 4;
    for (int y = 0; y < Sheet::frameHeight; ++y)
        std::memcpy(sheet.getData() + (std::size_t(row * Sheet::frameHeight + y) * stride + std::size_t(column) * line),
                    frame.getData() + std::size_t(y) * line, line);
}

bool enabled()
{
    return gSavedSettings.getBOOL("AeloLoginPortraits");
}

// The stock body with your mesh body, head, hands and feet standing in for the
// parts they cover, then everything else you wear. Same composition as the
// outfit recorder, so both pictures agree.
ImportedModel compose(ImportedModel system, ImportedModel declared, ImportedModel worn, Rig rig, Rig baseline, const LLSD& choices)
{
    BodyPolicy::Mask standard{};
    constexpr std::array<const char*, 6> fields{"standard_head", "standard_torso", "standard_left_hand", "standard_right_hand", "standard_left_foot", "standard_right_foot"};
    for (std::size_t i = 0; i < fields.size(); ++i) standard[i] = choices[fields[i]].asBoolean();
    if (choices["standard_feet"].asBoolean()) standard[4] = standard[5] = true;
    if (choices["standard_extremities"].asBoolean()) standard[2] = standard[3] = standard[4] = standard[5] = true;
    const auto mask = BodyPolicy::declaredReplacements(coverage(system, baseline), coverage(declared, rig), standard);
    for (std::size_t i = 0; i < system.surfaces.size(); ++i) filterParts(system.surfaces[i], baseline, i == 0 ? 0 : 1, mask);
    std::erase_if(system.surfaces, [](const auto& surface) { return surface.indices.empty(); });
    system.surfaces.insert(system.surfaces.end(), std::make_move_iterator(declared.surfaces.begin()), std::make_move_iterator(declared.surfaces.end()));
    // Frame the body only: a far-off attachment must not push the camera away.
    const std::size_t framed = system.surfaces.size();
    system.surfaces.insert(system.surfaces.end(), std::make_move_iterator(worn.surfaces.begin()), std::make_move_iterator(worn.surfaces.end()));
    std::vector<JointPose> pose;
    rig.sample(Motion::Stand, Hand::Both, 0.f, pose);
    system.boundsMin = glm::vec3(std::numeric_limits<float>::max());
    system.boundsMax = glm::vec3(std::numeric_limits<float>::lowest());
    const std::size_t count = framed > 0 ? framed : system.surfaces.size();
    for (std::size_t s = 0; s < count; ++s)
    {
        const auto& surface = system.surfaces[s];
        for (const auto& vertex : surface.vertices)
        {
            glm::vec3 point(0.f);
            float sum = 0.f;
            for (const auto packed : vertex.weights)
            {
                const auto index = static_cast<std::size_t>(packed);
                const float weight = packed - std::floor(packed);
                if (weight <= 0.f || index >= surface.skin.size()) continue;
                const auto& bone = surface.skin[index];
                const auto matrix = bone.joint < 0 ? bone.inverseBind : pose[bone.joint].matrix * bone.inverseBind;
                point += glm::vec3(matrix * glm::vec4(vertex.position, 1.f)) * weight;
                sum += weight;
            }
            point = sum > 0.f ? point / sum : vertex.position;
            system.boundsMin = glm::min(system.boundsMin, point);
            system.boundsMax = glm::max(system.boundsMax, point);
        }
    }
    return system;
}

void stop(F64 retryIn)
{
    auto& s = state();
    ++s.ticket;
    s.renderer.cancelPixels();
    s.renderer.release();
    s.still = nullptr;
    s.sheet = nullptr;
    s.step = Step::Idle;
    s.due = secondsNow() + retryIn;
}

S32 outfitVersion()
{
    const auto* cof = gInventory.getCategory(LLAppearanceMgr::instance().getCOF());
    return cof ? cof->getVersion() : -1;
}

bool attachmentsSettled()
{
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t links;
    gInventory.collectDescendents(LLAppearanceMgr::instance().getCOF(), folders, links, LLInventoryModel::EXCLUDE_TRASH);
    U32 worn = 0, attached = 0;
    for (const auto& link : links) if (link && link->getType() == LLAssetType::AT_OBJECT) ++worn;
    for (const auto& [point, attachment] : gAgentAvatarp->mAttachmentPoints)
        if (attachment) attached += U32(attachment->mAttachedObjects.size());
    return attached >= worn;
}

// Last-seen details: refreshed every minute, so the card is right however you leave.
void note(const std::string& user_key)
{
    auto& s = state();
    const F64 now = secondsNow();
    if (now < s.nextNote) return;
    s.nextNote = now + 60.;
    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (!all.isMap()) all = LLSD::emptyMap();
    LLSD entry = all[user_key];
    if (!entry.isMap()) entry = LLSD::emptyMap();
    LLAvatarName name;
    if (LLAvatarNameCache::get(gAgentID, &name))
    {
        entry["name"] = name.getDisplayName();
        entry["user"] = name.getUserName();
    }
    if (const auto* region = gAgent.getRegion()) entry["region"] = region->getName();
    entry["time"] = LLDate::now().secondsSinceEpoch();
    entry["grid"] = LLGridManager::getInstance()->getGrid();
    entry["agent"] = gAgentID;
    all[user_key] = entry;
    // Keep the list small: drop the account seen longest ago.
    while (all.size() > maxAccounts)
    {
        std::string oldest;
        F64 when = std::numeric_limits<F64>::max();
        for (auto it = all.beginMap(); it != all.endMap(); ++it)
            if (it->second["time"].asReal() < when) { when = it->second["time"].asReal(); oldest = it->first; }
        if (oldest.empty() || oldest == user_key) break;
        LLFile::remove(fileFor(oldest));
        LLFile::remove(motionFor(oldest));
        LLFile::remove(oldMotionFor(oldest));
        all.erase(oldest);
    }
    gSavedSettings.setLLSD("AeloLoginAccounts", all);
}

void build()
{
    auto& s = state();
    s.rig = s.standard;
    if (!s.rig.captureSelf(s.standard, true)) { stop(30.); return; }
    auto system = standardBody(s.standard, true);
    if (system.surfaces.empty()) { stop(30.); return; }
    SnapshotPolicy::Counts used;
    for (const auto& surface : system.surfaces)
        if (!SnapshotPolicy::reserve(used, SnapshotPolicy::perOutfit, {surface.vertices.size(), surface.indices.size(), 1}))
        { stop(interval); return; }
    ImportedModel worn, declared;
    const auto reference = coverage(system, s.standard);
    const auto outfit = LLAppearanceMgr::instance().getBaseOutfitUUID();
    const auto choices = gSavedPerAccountSettings.getLLSD("AeloRigPreviewBodyParts")[outfit.asString()];
    const auto isBody = [&choices](const LLUUID& item)
    {
        for (const auto* field : {"part_head", "part_body", "part_hands", "part_feet"})
            if (choices[field].asUUID() == item) return true;
        return false;
    };
    for (const auto& item : listSelfMeshes())
    {
        auto model = captureSelfMesh(s.rig, item.item, true, SnapshotPolicy::remaining(SnapshotPolicy::perOutfit, used));
        // Still arriving: try the whole picture again later. Unreadable: leave it out.
        if (!model.error.empty())
        {
            if (model.error.find("loading") != std::string::npos || model.error.find("still drawing") != std::string::npos)
            { stop(30.); return; }
            continue;
        }
        auto trial = used;
        bool fits = true;
        for (const auto& surface : model.surfaces)
            if (!SnapshotPolicy::reserve(trial, SnapshotPolicy::perOutfit, {surface.vertices.size(), surface.indices.size(), 1})) { fits = false; break; }
        if (!fits) continue;
        used = trial;
        auto& destination = isBody(item.item) || bodyPartKind(reference, coverage(model, s.rig)) >= 0 ? declared : worn;
        destination.surfaces.insert(destination.surfaces.end(), std::make_move_iterator(model.surfaces.begin()), std::make_move_iterator(model.surfaces.end()));
        destination.hidden.insert(destination.hidden.end(), std::make_move_iterator(model.hidden.begin()), std::make_move_iterator(model.hidden.end()));
    }
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) { stop(interval); return; }
    const auto ticket = s.ticket;
    const auto session = s.session;
    s.step = Step::Building;
    if (!main->postTo(worker, [system = std::move(system), declared = std::move(declared), worn = std::move(worn), rig = s.rig, baseline = s.standard, choices]() mutable
        { return compose(std::move(system), std::move(declared), std::move(worn), rig, baseline, choices); },
        [ticket, session](ImportedModel scene)
        {
            auto& s = state();
            if (s.ticket != ticket || session != gAgent.getSessionID()) return;
            auto& r = s.renderer;
            r.useBakedSkin = true;
            r.skeleton = false;
            r.showBody = false;
            r.showModel = true;
            r.overlayWorn = true;
            r.background = Background::Transparent;
            r.lighting = Lighting::Studio;
            if (!r.setModel(scene)) { stop(interval); return; }
            r.framePortrait();
            r.texturesPending(); // start fetching everything now
            s.step = Step::Textures;
            s.deadline = secondsNow() + textureWait;
        })) stop(interval);
}

bool writePNG(const LLPointer<LLImageRaw>& raw, const std::string& target)
{
    LLPointer<LLImagePNG> png = new LLImagePNG;
    const auto temporary = target + ".tmp";
    if (!png->encode(raw, 0.f) || !png->save(temporary)) { LLFile::remove(temporary); return false; }
    LLFile::remove(target);
    return LLFile::rename(temporary, target) == 0;
}

struct Saved { bool picture = false, frames = false; };

// Saves the picture and, when there is one, its sheet of living frames. A
// picture saved without frames removes the old sheet, which showed another look.
void save(const LLPointer<LLImageRaw>& raw, const LLPointer<LLImageRaw>& sheet, const std::string& user_key)
{
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    auto& s = state();
    if (!main || !worker || raw.isNull()) { stop(interval); return; }
    const auto ticket = s.ticket;
    const auto target = fileFor(user_key), motion = motionFor(user_key);
    const auto dir = folder();
    s.step = Step::Saving;
    if (!main->postTo(worker, [raw, sheet, target, motion, dir]
        {
            if (!LLFile::isdir(dir)) LLFile::mkdir(dir);
            Saved saved;
            saved.picture = writePNG(raw, target);
            if (saved.picture && sheet.notNull()) saved.frames = writePNG(sheet, motion);
            if (!saved.frames) LLFile::remove(motion);
            return saved;
        },
        [ticket, user_key](Saved saved)
        {
            auto& s = state();
            if (s.ticket != ticket) return;
            if (saved.picture)
            {
                LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
                if (all.isMap() && all.has(user_key))
                {
                    const F64 now = LLDate::now().secondsSinceEpoch();
                    all[user_key]["picture"] = now;
                    if (saved.frames) all[user_key]["motion"] = now;
                    else all[user_key].erase("motion");
                    gSavedSettings.setLLSD("AeloLoginAccounts", all);
                }
            }
            stop(interval);
        })) stop(interval);
}
}

void refreshSoon()
{
    auto& s = state();
    if (s.step == Step::Idle) s.due = llmin(s.due, secondsNow() + afterOutfit);
}

void update()
{
    if (LLStartUp::getStartupState() != STATE_STARTED || !gAgent.getRegion()) return;
    auto& s = state();
    const F64 now = secondsNow();
    if (s.session != gAgent.getSessionID())
    {
        stop(firstDelay);
        s.session = gAgent.getSessionID();
        s.outfitVersion = -1;
        s.nextNote = 0.;
    }
    const auto user_key = LLStartUp::getUserId();
    if (user_key.empty()) return;
    note(user_key);
    if (!enabled()) { if (s.step != Step::Idle) stop(interval); return; }
    if (!isAgentAvatarValid() || !gAgentAvatarp->isFullyLoaded()) return;

    // A new outfit: picture it once it has settled.
    if (const S32 version = outfitVersion(); version != s.outfitVersion)
    {
        if (s.outfitVersion >= 0) refreshSoon();
        s.outfitVersion = version;
    }

    switch (s.step)
    {
    case Step::Idle:
        if (now < s.due) return;
        // Local only, but stay out of the way of RLV restrictions and heavy frames.
        if (AurexaRLV::active() || LLFrameTimer::getFrameDeltaTimeF32() > .1f) { s.due = now + 30.; return; }
        if (!attachmentsSettled()) { s.due = now + 20.; return; }
        if (s.standard.joints().empty())
        {
            const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
            if (!main || !worker) { s.due = now + interval; return; }
            const auto ticket = ++s.ticket;
            s.step = Step::Standard;
            if (!main->postTo(worker, [] { Rig rig; rig.loadStandard(); return rig; }, [ticket](Rig rig)
                {
                    auto& s = state();
                    if (s.ticket != ticket) return;
                    s.standard = std::move(rig);
                    s.step = Step::Idle;
                    s.due = s.standard.joints().empty() ? secondsNow() + interval : 0.;
                })) stop(interval);
            return;
        }
        ++s.ticket;
        build();
        return;
    case Step::Textures:
        if (s.renderer.texturesPending() > 0 && now < s.deadline) return;
        if (!s.renderer.draw(pictureWidth, pictureHeight, s.rig, Motion::Stand, Hand::Both, 0.f, false, true) ||
            !s.renderer.queuePixels())
        { stop(interval); return; }
        s.step = Step::Reading;
        s.deadline = now + 5.;
        return;
    case Step::Reading:
    {
        bool failed = false;
        auto raw = s.renderer.collectPixels(failed);
        if (failed || (raw.isNull() && now > s.deadline)) { stop(interval); return; }
        if (raw.isNull()) return;
        if (!liveEnabled()) { save(raw, nullptr, user_key); return; }
        // Then the living frames, one at a time, from the same scene.
        s.still = raw;
        s.sheet = new LLImageRaw(static_cast<U16>(Sheet::width), static_cast<U16>(Sheet::height), 4);
        if (s.sheet->isBufferInvalid()) { save(s.still, nullptr, user_key); return; }
        s.sheet->clear(0, 0, 0, 0);
        s.frame = 0;
        s.step = Step::Frames;
        return;
    }
    case Step::Frames:
    {
        const bool idle = s.frame < Sheet::idleFrames, flight = s.frame >= Sheet::flightStart;
        const float phase = idle ? float(s.frame) / Sheet::idleFrames :
                            flight ? float(s.frame - Sheet::flightStart) / Sheet::flightFrames :
                                   float(s.frame - Sheet::idleFrames) / (Sheet::waveFrames - 1);
        // The flight is seen from behind, heading into the loading screen's horizon.
        // Pulled back to the whole figure, feet included.
        if (s.frame == Sheet::flightStart)
        {
            s.renderer.turn((F_PI - .32f) / F_TWO_PI);
            s.renderer.zoom(3);         // 1.8 -> about 2.5 model radii
            s.renderer.pan(0.f, 52.7f); // centre down from the chest to mid-body
        }
        s.renderer.invalidate();
        if (!s.renderer.draw(Sheet::frameWidth, Sheet::frameHeight, s.rig, idle ? Motion::Idle : flight ? Motion::Fly : Motion::Wave, Hand::Both, phase, false, true) ||
            !s.renderer.queuePixels())
        { save(s.still, nullptr, user_key); return; }
        s.step = Step::FrameRead;
        s.deadline = now + 5.;
        return;
    }
    case Step::FrameRead:
    {
        bool failed = false;
        auto raw = s.renderer.collectPixels(failed);
        if (failed || (raw.isNull() && now > s.deadline)) { save(s.still, nullptr, user_key); return; }
        if (raw.isNull()) return;
        place(*s.sheet, *raw, s.frame);
        if (++s.frame >= Sheet::frames) save(s.still, s.sheet, user_key);
        else s.step = Step::Frames;
        return;
    }
    default:
        return;
    }
}

std::string pictureFile(const std::string& user_key)
{
    const auto path = fileFor(user_key);
    return LLFile::isfile(path) ? path : std::string();
}

LLSD accounts()
{
    const LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    return all.isMap() ? all : LLSD::emptyMap();
}

std::string motionFile(const std::string& user_key)
{
    const auto path = motionFor(user_key);
    return LLFile::isfile(path) ? path : std::string();
}

void forget(const std::string& user_key)
{
    LLFile::remove(fileFor(user_key));
    LLFile::remove(motionFor(user_key));
    LLFile::remove(oldMotionFor(user_key));
    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (all.isMap() && all.has(user_key))
    {
        all.erase(user_key);
        gSavedSettings.setLLSD("AeloLoginAccounts", all);
    }
}
}
