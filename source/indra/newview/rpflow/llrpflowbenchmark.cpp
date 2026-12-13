/** Reproducible user-started native camera runs, using the flycam owner. LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrpflowbenchmark.h"
#include "llrpflowpath.h"
#include "llrpflow.h"
#include "rpspaces/llrpspacesxml.h"
#include "rpmodemanager/llrpmodemanager.h"
#include "llaeloflycam.h"
#include "llaelophotostudio.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llfile.h"
#include "llfilepicker.h"
#include "llviewermenufile.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llmodaldialog.h"
#include "llsdserialize.h"
#include "llsdutil_math.h"
#include "llstartup.h"
#include "llviewerregion.h"
#include "workqueue.h"
#include <memory>
#include <sstream>
#include <filesystem>

namespace RPFlow::Benchmark
{
namespace
{
std::filesystem::path nativePath(const std::string &value)
{
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
}

struct Session
{
    std::shared_ptr<RPFlowPath::Path> path = std::make_shared<RPFlowPath::Path>();
    LLUUID account, session, region;
    std::string regionName;
    F64 started = 0., next = 0.;
    std::size_t cursor = 0;
    bool playing = false, workWindows = false, opened = false, ownTrace = false, wasFlycam = false;
    LLAgentCamera::PhotoView camera;
    LLSD flycam;
    RPModeManager::Snapshot windows;
    std::array<LLHandle<LLFloater>, 2> created;
};
struct Loaded
{
    std::shared_ptr<RPFlowPath::Path> path;
    std::string region, error;
};
std::unique_ptr<Session> session;
std::shared_ptr<RPFlowPath::Path> ready;
std::string readyRegion, message;
LLUUID readyOwner;
unsigned generation = 0;
bool allowed()
{
    return LLStartUp::getStartupState() == STATE_STARTED && gAgent.getRegion() &&
           gAgent.getTeleportState() == LLAgent::TELEPORT_NONE && !AeloPhoto::cameraMode() &&
           !AurexaRLV::active() && !gAgentCamera.cameraMouselook() && gFocusMgr.getAppHasFocus() &&
           LLModalDialog::activeCount() == 0;
}
void identify(Session &s)
{
    s.account = gAgent.getID();
    s.session = gAgent.getSessionID();
    s.region = gAgent.getRegion()->getRegionID();
    s.regionName = gAgent.getRegion()->getName();
    s.started = LLTimer::getElapsedSeconds();
}
bool same(const Session &s)
{
    return s.account == gAgent.getID() && s.session == gAgent.getSessionID() && gAgent.getRegion() &&
           s.region == gAgent.getRegion()->getRegionID();
}
RPFlowPath::Point sample(F64 time)
{
    const auto p = AeloFlycam::sampleFrame();
    RPFlowPath::Point out;
    out.time = time;
    for (std::size_t n = 0; n < 3; ++n)
        out.position[n] = p.position.mdV[n];
    out.yaw = p.yaw;
    out.pitch = p.pitch;
    out.roll = p.roll;
    out.fov = p.fov;
    out.focus = p.focusDistance;
    return out;
}
LLSD encode(const RPFlowPath::Path &path, const std::string &region)
{
    LLSD data;
    data["schema"] = "aelo-camera-path-1";
    data["region_name"] = region;
    data["points"] = LLSD::emptyArray();
    for (std::size_t n = 0; n < path.count; ++n)
    {
        const auto &p = path.points[n];
        LLSD row;
        row["time"] = p.time;
        row["position"] = LLSD::emptyArray();
        for (auto value : p.position)
            row["position"].append(value);
        row["yaw"] = p.yaw;
        row["pitch"] = p.pitch;
        row["roll"] = p.roll;
        row["fov"] = p.fov;
        row["focus"] = p.focus;
        data["points"].append(row);
    }
    return data;
}
Loaded load(const std::string &filename)
{
    Loaded result;
    llifstream file(nativePath(filename), std::ios::binary | std::ios::ate);
    if (!file)
    {
        result.error = "Could not open the camera path.";
        return result;
    }
    const auto length = file.tellg();
    if (length <= 0 || length > std::streamoff(RPSpacesPolicy::maxFileBytes))
    {
        result.error = "Camera path exceeds 1 MiB.";
        return result;
    }
    file.seekg(0);
    std::string bytes(std::size_t(length), '\0');
    if (!file.read(bytes.data(), std::streamsize(length)) || !RPSpacesPolicy::xmlEnvelope(bytes))
    {
        result.error = "Invalid camera path XML.";
        return result;
    }
    LLSD data;
    std::istringstream input(bytes);
    if (LLSDSerialize::fromXML(data, input, false) < 0 || data["schema"].asString() != "aelo-camera-path-1" ||
        !data["region_name"].isString() || data["region_name"].asString().size() > 256 ||
        !data["points"].isArray() || data["points"].size() < 2 ||
        data["points"].size() > S32(RPFlowPath::capacity))
    {
        result.error = "Invalid camera path format.";
        return result;
    }
    auto path = std::make_shared<RPFlowPath::Path>();
    for (S32 n = 0; n < data["points"].size(); ++n)
    {
        const auto &row = data["points"][n];
        RPFlowPath::Point point;
        const auto &pos = row["position"];
        if (!pos.isArray() || pos.size() != 3)
        {
            result.error = "Invalid camera point.";
            return result;
        }
        for (const auto *key : {"time", "yaw", "pitch", "roll", "fov", "focus"})
            if (!row[key].isReal())
            {
                result.error = "Camera values must be finite numbers.";
                return result;
            }
        for (S32 axis = 0; axis < 3; ++axis)
        {
            if (!pos[axis].isReal())
            {
                result.error = "Invalid camera position.";
                return result;
            }
            point.position[std::size_t(axis)] = pos[axis].asReal();
        }
        point.time = row["time"].asReal();
        point.yaw = row["yaw"].asReal();
        point.pitch = row["pitch"].asReal();
        point.roll = row["roll"].asReal();
        point.fov = row["fov"].asReal();
        point.focus = row["focus"].asReal();
        if (!RPFlowPath::valid(point) || (n == 0 && point.time != 0.) ||
            (n > 0 && point.time <= path->points[std::size_t(n - 1)].time))
        {
            result.error = "Camera points are invalid or out of order.";
            return result;
        }
        path->points[path->count++] = point;
    }
    result.path = path;
    result.region = data["region_name"].asString();
    return result;
}
void beginPlay(std::shared_ptr<RPFlowPath::Path> path, const std::string &region, bool work)
{
    if (!allowed() || region != gAgent.getRegion()->getName())
    {
        message =
            "Visit the recorded region and finish Photo Studio or camera restrictions before replaying.";
        return;
    }
    stop();
    auto s = std::make_unique<Session>();
    identify(*s);
    s->path = std::move(path);
    s->playing = true;
    s->workWindows = work;
    s->camera = gAgentCamera.capturePhotoView();
    s->wasFlycam = AeloFlycam::active();
    if (s->wasFlycam)
        s->flycam = AeloFlycam::capture();
    s->windows.captureUI();
    if (!AeloFlycam::start(false, true))
    {
        message = "The native camera owner could not start the path.";
        return;
    }
    s->ownTrace = !tracing();
    if (s->ownTrace)
        startTrace();
    session = std::move(s);
    if (auto *ui = LLFloaterReg::findInstance("aelo_flow"))
        ui->closeFloater();
    message = "Replaying the local camera path. Escape stops and restores the camera.";
}
} // namespace
bool active()
{
    return session != nullptr;
}
std::string status()
{
    return message;
}
void record()
{
    if (!allowed())
    {
        message =
            "Finish Photo Studio, camera restrictions or the current modal before recording a local path.";
        return;
    }
    stop();
    session = std::make_unique<Session>();
    identify(*session);
    session->path->points[session->path->count++] = sample(0.);
    session->next = session->started + .1;
    message = "Recording a local camera path (up to 60 seconds). Move the camera normally, then choose Stop.";
}
void stop()
{
    ++generation;
    if (!session)
        return;
    auto ended = std::move(session);
    if (!ended->playing)
    {
        ready = ended->path;
        readyRegion = ended->regionName;
        readyOwner = ended->session;
        message = "Camera path recorded. Save it locally before starting another path.";
        return;
    }
    if (same(*ended))
    {
        if (!AeloPhoto::cameraMode())
        {
            AeloFlycam::stop(false);
            if (!AurexaRLV::active() && !gAgentCamera.cameraMouselook())
            {
                if (ended->wasFlycam)
                    AeloFlycam::restore(ended->flycam);
                else
                    gAgentCamera.restorePhotoView(ended->camera);
            }
        }
        if (ended->workWindows)
        {
            ended->windows.restoreUI();
            for (auto &h : ended->created)
                if (auto *w = h.get())
                    w->setVisible(false);
        }
    }
    if (ended->ownTrace && tracing())
        stopTrace();
    message = "Path ended. Compare repeated matched runs; no performance result has been assumed.";
}
void update()
{
    if (ready && readyOwner != gAgent.getSessionID())
    {
        ready.reset();
        readyRegion.clear();
        readyOwner.setNull();
    }
    if (!session)
        return;
    if (!same(*session) || !allowed() || (session->playing && !AeloFlycam::active()))
    {
        stop();
        message = "Path stopped after its camera, region or session context changed.";
        return;
    }
    const auto now = F64(LLTimer::getElapsedSeconds());
    const auto elapsed = now - session->started;
    if (!session->playing)
    {
        if (now >= session->next)
        {
            session->next = now + .1;
            if (session->path->count == RPFlowPath::capacity || elapsed > 60.)
            {
                stop();
                return;
            }
            const auto point = sample(elapsed);
            if (!RPFlowPath::valid(point))
            {
                stop();
                message = "Path recording stopped at an unsupported camera pose.";
                return;
            }
            session->path->points[session->path->count++] = point;
        }
        return;
    }
    if (elapsed > session->path->points[session->path->count - 1].time)
    {
        stop();
        return;
    }
    const auto p = RPFlowPath::sample(*session->path, elapsed, session->cursor);
    AeloFlycam::CameraFrame frame;
    frame.position = LLVector3d(p.position[0], p.position[1], p.position[2]);
    frame.yaw = F32(p.yaw);
    frame.pitch = F32(p.pitch);
    frame.roll = F32(p.roll);
    frame.fov = F32(p.fov);
    frame.focusDistance = F32(p.focus);
    if (!AeloFlycam::applyFrame(frame))
    {
        stop();
        message = "The native camera constrained this path; this run is not a matched benchmark.";
        return;
    }
    if (session->workWindows && !session->opened && elapsed >= 5.)
    {
        session->opened = true;
        const char *names[] = {"aelo_inventory_flow", "im_container"};
        for (std::size_t n = 0; n < 2; ++n)
        {
            const bool existing = LLFloaterReg::findInstance(names[n]) != nullptr;
            auto *w = LLFloaterReg::showInstance(names[n]);
            if (w && !existing)
                session->created[n] = w->getHandle();
        }
    }
}
void save()
{
    if (!ready || ready->count < 2 || readyOwner != gAgent.getSessionID())
    {
        message = "Record at least two camera points first.";
        return;
    }
    const auto path = ready;
    const auto region = readyRegion;
    const auto owner = gAgent.getSessionID();
    LLFilePickerReplyThread::startPicker(
        [path, region, owner](const std::vector<std::string> &files, auto, auto) {
            if (files.empty() || owner != gAgent.getSessionID())
                return;
            auto main = LL::WorkQueue::getInstance("mainloop"),
                 worker = LL::WorkQueue::getInstance("General");
            if (!main || !worker)
            {
                message = "Background storage is unavailable.";
                return;
            }
            const auto filename = files.front();
            if (!main->postTo(
                    worker,
                    [path, region, filename] {
                        std::ostringstream bytes;
                        LLSDSerialize::toPrettyXML(encode(*path, region), bytes);
                        const auto text = bytes.str();
                        if (text.size() > RPSpacesPolicy::maxFileBytes)
                            return false;
                        llofstream out(nativePath(filename), std::ios::binary | std::ios::trunc);
                        out.write(text.data(), std::streamsize(text.size()));
                        out.flush();
                        return out.good();
                    },
                    [owner](bool ok) {
                        if (owner == gAgent.getSessionID())
                            message = ok ? "Local camera path saved. It contains the region name and camera "
                                           "positions; no avatar identifiers."
                                         : "Could not save the camera path.";
                    }))
                message = "Could not queue the camera path save.";
        },
        LLFilePicker::FFSAVE_XML, "Aelo-camera-path.xml");
}
void play(bool work)
{
    if (!allowed())
    {
        message = "The native camera is unavailable in this situation.";
        return;
    }
    const auto request = ++generation;
    const auto owner = gAgent.getSessionID();
    LLFilePickerReplyThread::startPicker(
        [request, owner, work](const std::vector<std::string> &files, auto, auto) {
            if (files.empty() || request != generation || owner != gAgent.getSessionID())
                return;
            auto main = LL::WorkQueue::getInstance("mainloop"),
                 worker = LL::WorkQueue::getInstance("General");
            if (!main || !worker)
            {
                message = "Background storage is unavailable.";
                return;
            }
            if (!main->postTo(
                    worker, [filename = files.front()] { return load(filename); },
                    [request, owner, work](Loaded result) {
                        if (request != generation || owner != gAgent.getSessionID())
                            return;
                        if (!result.path)
                        {
                            message = result.error;
                            return;
                        }
                        beginPlay(std::move(result.path), result.region, work);
                    }))
                message = "Could not queue the camera path read.";
        },
        LLFilePicker::FFLOAD_XML, false);
}
void shutdown()
{
    if (session && session->playing && same(*session) && !AeloPhoto::cameraMode())
        AeloFlycam::stop(false);
    session.reset();
    ready.reset();
    readyRegion.clear();
    readyOwner.setNull();
    message.clear();
    ++generation;
}
} // namespace RPFlow::Benchmark
