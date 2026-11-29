// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llaeloreplay.h"
#include "llaelophotostudio.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llappviewer.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llclipboard.h"
#include "llcombobox.h"
#include "lldir.h"
#include "llfile.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llgl.h"
#include "llglslshader.h"
#include "lliconctrl.h"
#include "llimagejpeg.h"
#include "llparcel.h"
#include "llprocess.h"
#include "llspinctrl.h"
#include "llstartup.h"
#include "lltextbox.h"
#include "lluicolortable.h"
#include "lluiimage.h"
#include "llviewercontrol.h"
#include "llviewermenu.h"
#include "llviewermenufile.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "workqueue.h"

#include <array>
#include <chrono>
#include <cstring>
#include <deque>
#include <filesystem>
#include <iomanip>
#include <locale>
#include <sstream>

namespace AeloReplay
{
namespace
{
using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;
using Pixels = std::shared_ptr<const std::vector<U8>>;
namespace fs = std::filesystem;

constexpr std::size_t byteLimit = 96u * 1024u * 1024u;
constexpr const char* floaterName = "aelo_replay";
constexpr const char* deniedSetting = "AeloReplayDeniedPlaces";
constexpr const char* encoderSetting = "AeloReplayEncoder";
#if LL_WINDOWS
constexpr const char* encoderFilename = "ffmpeg.exe";
#else
constexpr const char* encoderFilename = "ffmpeg";
#endif

struct Frame
{
    Time time;
    Pixels jpeg;
};

struct CaptureSlot
{
    GLuint pbo = 0;
    GLsync fence = nullptr;
    Time time;
};

struct ExportJob
{
    fs::path folder, destination, encoder;
    bool gif = false, staged = false;
    int fps = 30;
    std::string duration;
};

struct Recorder
{
    bool armed = false, ready = false, encoding = false, exporting = false;
    unsigned generation = 0;
    LLUUID session;
    std::string place, message, exportMessage;
    fs::path lastFile;
    int seconds = 15, width = 1280, height = 720, fps = 30, clipFps = 30;
    KEY key = KEY_F10;
    Stage stage = Stage::World;
    Time now, nextSample;
    std::size_t bytes = 0;
    std::deque<Frame> buffer;
    std::vector<Frame> clip;
    std::array<CaptureSlot, 3> slots;
    GLuint framebuffer = 0, texture = 0;
    GLuint resolveFramebuffer = 0, resolveTexture = 0;
    S32 resolveWidth = 0, resolveHeight = 0;
    ExportJob exportJob;
    LLProcessPtr process;
    bool hardware = false;
};

Recorder& recorder()
{
    static Recorder state;
    return state;
}

std::string pathText(const fs::path& path)
{
    const auto utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}

fs::path bundledEncoder()
{
    const auto path = fsyspath(gDirUtilp->getExecutableDir()) / "aelo-replay" / encoderFilename;
    std::error_code error;
    return path.is_absolute() && fs::is_regular_file(path, error) ? path : fs::path();
}

fs::path exportEncoder()
{
    // Packaged exports work offline and ignore stale paths from another PC.
    auto path = bundledEncoder();
    if (!path.empty()) return path;
    const auto override = gSavedSettings.getString(encoderSetting);
    std::error_code error;
    path = fsyspath(override);
    if (path.is_absolute() && fs::is_regular_file(path, error)) return path;
    // Compatibility with earlier development packages.
    path = fsyspath(gDirUtilp->getExecutableDir()) / encoderFilename;
    return path.is_absolute() && fs::is_regular_file(path, error) ? path : fs::path();
}

std::string currentPlace()
{
    const auto* region = gAgent.getRegion();
    const auto* parcels = LLViewerParcelMgr::getInstance();
    const auto* parcel = parcels->getAgentParcel();
    if (!region || !parcel || parcel->getRegionID() != region->getRegionID() || parcel->getLocalID() <= 0) return {};
    if (!parcels->inAgentParcel(gAgent.getPositionGlobal())) return {};
    return region->getRegionID().asString() + "/" + std::to_string(parcel->getLocalID());
}

bool blockedMode()
{
    auto* photo = LLFloaterReg::findInstance("aelo_photo_studio");
    return AurexaRLV::active() || AeloPhoto::cameraMode() || (photo && photo->isInVisibleChain() && !photo->isMinimized());
}

void resetBuffer(Recorder& state)
{
    ++state.generation;
    state.buffer.clear();
    state.bytes = 0;
    state.ready = false;
    state.nextSample = {};
}

void stop(Recorder& state, std::string reason)
{
    state.armed = false;
    resetBuffer(state);
    state.message = std::move(reason);
}

void releaseBuffers(Recorder& state)
{
    for (auto& slot : state.slots)
    {
        if (slot.fence) glDeleteSync(slot.fence);
        if (slot.pbo) glDeleteBuffers(1, &slot.pbo);
        slot = {};
    }
    if (state.texture) glDeleteTextures(1, &state.texture);
    if (state.framebuffer) glDeleteFramebuffers(1, &state.framebuffer);
    if (state.resolveTexture) glDeleteTextures(1, &state.resolveTexture);
    if (state.resolveFramebuffer) glDeleteFramebuffers(1, &state.resolveFramebuffer);
    state.texture = 0;
    state.framebuffer = 0;
    state.resolveFramebuffer = state.resolveTexture = 0;
    state.resolveWidth = state.resolveHeight = 0;
}

void discardPending(Recorder& state)
{
    for (auto& slot : state.slots)
    {
        if (!slot.fence) continue;
        glDeleteSync(slot.fence);
        slot.fence = nullptr;
        glDeleteBuffers(1, &slot.pbo);
        slot.pbo = 0;
    }
}

bool allocateTarget(GLuint& framebuffer, GLuint& texture, S32 width, S32 height)
{
    GLint boundTexture = 0, unpack = 0;
    GLint boundFramebuffer = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &boundFramebuffer);
    if (!texture) glGenTextures(1, &texture);
    if (!framebuffer) glGenFramebuffers(1, &framebuffer);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(boundTexture));
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    const bool complete = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(boundFramebuffer));
    return complete;
}

void collectFrame(Recorder& state)
{
    if (state.encoding) return;
    auto candidate = state.slots.end();
    for (auto slot = state.slots.begin(); slot != state.slots.end(); ++slot)
    {
        if (slot->fence && (candidate == state.slots.end() || slot->time < candidate->time)) candidate = slot;
    }
    if (candidate == state.slots.end()) return;
    const auto result = glClientWaitSync(candidate->fence, 0, 0);
    if (result == GL_TIMEOUT_EXPIRED) return;
    glDeleteSync(candidate->fence);
    candidate->fence = nullptr;
    if (result == GL_WAIT_FAILED) return;

    const auto main = LL::WorkQueue::getInstance("mainloop");
    const auto worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;

    LLPointer<LLImageRaw> raw = new LLImageRaw(static_cast<U16>(state.width), static_cast<U16>(state.height), 3);
    if (raw->isBufferInvalid()) return;
    GLint pack = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, candidate->pbo);
    const auto* data = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, raw->getDataSize(), GL_MAP_READ_BIT);
    if (data) std::memcpy(raw->getData(), data, static_cast<std::size_t>(raw->getDataSize()));
    const bool copied = data && glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(pack));
    if (!copied) return;

    const auto time = candidate->time;
    const auto generation = state.generation;
    state.encoding = main->postTo(worker, [raw]() -> Pixels
    {
        LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
        jpeg->setEncodeQuality(82);
        if (!jpeg->encode(raw, 0.f)) return {};
        return std::make_shared<const std::vector<U8>>(jpeg->getData(), jpeg->getData() + jpeg->getDataSize());
    }, [time, generation](const Pixels& jpeg)
    {
        auto& active = recorder();
        active.encoding = false;
        if (!jpeg || !active.armed || generation != active.generation) return;
        active.buffer.push_back({time, jpeg});
        active.bytes += jpeg->size();
        while (active.bytes > byteLimit || time - active.buffer.front().time > std::chrono::seconds(active.seconds))
        {
            active.bytes -= active.buffer.front().jpeg->size();
            active.buffer.pop_front();
        }
    });
}

double frameSeconds(const std::vector<Frame>& frames, std::size_t index, int fps)
{
    if (index + 1 >= frames.size()) return 1.0 / fps;
    return std::clamp(std::chrono::duration<double>(frames[index + 1].time - frames[index].time).count(), 1.0 / 120.0, 0.12);
}

void clearSpool(const fs::path& folder)
{
    // The worker writes only regular files directly inside this unique directory.
    std::error_code error;
    const fs::directory_iterator end;
    for (fs::directory_iterator entry(folder, error); !error && entry != end; entry.increment(error))
    {
        if (entry->is_regular_file(error)) fs::remove(entry->path(), error);
    }
    fs::remove(folder, error);
}

std::string stageClip(ExportJob& job, const std::vector<Frame>& frames)
{
    std::error_code error;
    if (!job.encoder.is_absolute() || !fs::is_regular_file(job.encoder, error))
        return "The video exporter is missing from this package. Update Aelo or use the advanced encoder option.";
    if (!fs::create_directory(job.folder, error)) return "Could not create the temporary export folder.";
    job.staged = true;
    llofstream manifest(job.folder / "frames.txt", std::ios::binary);
    manifest.imbue(std::locale::classic());
    manifest << "ffconcat version 1.0\n" << std::fixed << std::setprecision(6);
    std::string lastName;
    double duration = 0.0;
    for (std::size_t i = 0; i < frames.size(); ++i)
    {
        lastName = "frame-" + std::to_string(i) + ".jpg";
        llofstream image(job.folder / lastName, std::ios::binary);
        const auto& jpeg = *frames[i].jpeg;
        image.write(reinterpret_cast<const char*>(jpeg.data()), static_cast<std::streamsize>(jpeg.size()));
        image.close();
        if (!image) return "Could not write replay frames to the temporary folder.";
        const double seconds = frameSeconds(frames, i, job.fps);
        duration += seconds;
        manifest << "file '" << lastName << "'\noption framerate 120\nduration " << seconds << '\n';
    }
    manifest << "file '" << lastName << "'\noption framerate 120\n";
    manifest.close();
    if (!manifest) return "Could not write the replay timeline.";
    std::ostringstream total;
    total.imbue(std::locale::classic());
    total << std::fixed << std::setprecision(6) << duration;
    job.duration = total.str();
    return {};
}

LLProcessPtr runEncoder(const ExportJob& job, bool hardware)
{
    LLProcess::Params params;
    params.executable = pathText(job.encoder);
    params.cwd = pathText(job.folder);
    params.desc = "Aelo Replay export";
    // frames.txt and all names are generated locally. file is the only enabled protocol.
    for (const auto* arg : {"-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-protocol_whitelist",
        "file", "-f", "concat", "-safe", "0", "-i", "frames.txt", "-an", "-t"}) params.args.add(arg);
    params.args.add(job.duration);
    if (job.gif)
    {
        for (const auto* arg : {"-filter_complex", "fps=12,scale=640:-2:flags=lanczos,split[a][b];[a]palettegen[p];[b][p]paletteuse",
            "-loop", "0", "clip.gif"}) params.args.add(arg);
    }
    else
    {
        params.args.add("-r");
        params.args.add(std::to_string(job.fps));
        params.args.add("-c:v");
#if LL_DARWIN
        params.args.add(hardware ? "h264_videotoolbox" : "libx264");
#else
        params.args.add(hardware ? "h264_nvenc" : "libx264");
#endif
        if (!hardware)
        {
            for (const auto* arg : {"-preset", "veryfast", "-crf", "20"}) params.args.add(arg);
        }
        for (const auto* arg : {"-pix_fmt", "yuv420p", "-movflags", "+faststart", "clip.mp4"}) params.args.add(arg);
    }
    return LLProcess::create(params);
}

void finishExport(Recorder& state, bool encoded)
{
    const auto main = LL::WorkQueue::getInstance("mainloop");
    const auto worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    auto job = std::move(state.exportJob);
    const fs::path destination = job.destination;
    const auto session = state.session;
    const bool posted = main->postTo(worker, [job = std::move(job), encoded]()
    {
        std::error_code error;
        const auto output = job.folder / (job.gif ? "clip.gif" : "clip.mp4");
        bool saved = false;
        if (encoded && fs::file_size(output, error) > 0 && !error)
        {
            auto part = job.destination;
            part += ".aelo-" + LLUUID::generateNewID().asString();
            if (fs::copy_file(output, part, error))
            {
                fs::rename(part, job.destination, error);
                saved = !error;
                if (!saved) fs::remove(part, error);
            }
        }
        clearSpool(job.folder);
        return saved;
    }, [destination, encoded, session](bool saved)
    {
        auto& current = recorder();
        current.exporting = false;
        if (session != current.session) return;
        if (saved) current.lastFile = destination;
        current.exportMessage = saved ? "Replay saved locally." : encoded
            ? "Could not save the export to that location." : "The video exporter could not save this clip. Try a shorter range or update Aelo.";
    });
    if (!posted)
    {
        state.exporting = false;
        state.exportMessage = "The replay export queue is unavailable.";
    }
}

void updateEncoder(Recorder& state)
{
    if (!state.process || state.process->isRunning()) return;
    const auto status = state.process->getStatus();
    const bool success = status.mState == LLProcess::EXITED && status.mData == 0;
    state.process.reset();
    if (!success && state.hardware)
    {
        state.hardware = false;
        state.process = runEncoder(state.exportJob, false);
        if (state.process) return;
    }
    finishExport(state, success);
}
}

bool recording() { return recorder().armed; }

void beginFrame()
{
    auto& state = recorder();
    if (state.process) updateEncoder(state);
    if (state.session != gAgent.getSessionID())
    {
        if (state.armed) stop(state, {});
        state.session = gAgent.getSessionID();
        state.clip.clear();
        state.lastFile.clear();
        state.exportMessage.clear();
    }
    if (!state.armed)
    {
        if (state.framebuffer) releaseBuffers(state);
        return;
    }
    if (gDisconnected || state.place != currentPlace() || blockedMode())
    {
        stop(state, "Replay stopped. Confirm recording permission again before restarting.");
        releaseBuffers(state);
        return;
    }
    auto* panel = LLFloaterReg::findInstance(floaterName);
    state.now = Clock::now();
    while (!state.buffer.empty() && state.now - state.buffer.front().time > std::chrono::seconds(state.seconds))
    {
        state.bytes -= state.buffer.front().jpeg->size();
        state.buffer.pop_front();
    }
    state.ready = gViewerWindow->getActive() && gFocusMgr.getAppHasFocus() &&
        LLStartUp::getStartupState() == STATE_STARTED &&
        !gViewerWindow->getShowProgress() &&
        (!gMenuHolder || !gMenuHolder->hasVisibleMenu()) &&
        (!panel || !panel->isInVisibleChain() || panel->isMinimized());
    if (!state.ready)
    {
        discardPending(state);
        return;
    }
    collectFrame(state);
}

void capture(Stage stage)
{
    auto& state = recorder();
    if (!state.ready || state.stage != stage || state.now < state.nextSample) return;
    const auto interval = std::chrono::microseconds(1000000 / state.fps);
    state.nextSample = state.now - state.nextSample < interval ? state.nextSample + interval : state.now + interval;
    const auto slot = std::find_if(state.slots.begin(), state.slots.end(), [](const CaptureSlot& entry) { return !entry.fence; });
    if (slot == state.slots.end()) return;
    if (!state.framebuffer && !allocateTarget(state.framebuffer, state.texture, state.width, state.height))
    {
        releaseBuffers(state);
        stop(state, "The current graphics context could not create a replay capture buffer.");
        return;
    }

    // A completed render pass may intentionally leave the renderer without a shader.
    if (LLGLSLShader::sCurBoundShaderPtr) gGL.flush();
    GLint sourceRead = 0, sourceDraw = 0, pack = 0, alignment = 0, rowLength = 0, skipRows = 0, skipPixels = 0;
    GLint samples = 0;
    GLint viewport[4] = {};
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] < 2 || viewport[3] < 2) return;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &sourceRead);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &sourceDraw);
    glGetIntegerv(GL_SAMPLES, &samples);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_PACK_ROW_LENGTH, &rowLength);
    glGetIntegerv(GL_PACK_SKIP_ROWS, &skipRows);
    glGetIntegerv(GL_PACK_SKIP_PIXELS, &skipPixels);
    const bool scissor = glIsEnabled(GL_SCISSOR_TEST) != GL_FALSE;

    const auto width = std::clamp(viewport[3] * 16 / 9, 1, viewport[2]);
    const auto height = std::clamp(viewport[2] * 9 / 16, 1, viewport[3]);
    auto left = viewport[0] + (viewport[2] - width) / 2;
    auto bottom = viewport[1] + (viewport[3] - height) / 2;
    if (samples > 1 && (state.resolveWidth != width || state.resolveHeight != height))
    {
        if (!allocateTarget(state.resolveFramebuffer, state.resolveTexture, width, height))
        {
            releaseBuffers(state);
            stop(state, "Replay could not resolve the current multisampled frame.");
            return;
        }
        state.resolveWidth = width;
        state.resolveHeight = height;
    }
    if (scissor) glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(sourceDraw));
    if (samples > 1)
    {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, state.resolveFramebuffer);
        glBlitFramebuffer(left, bottom, left + width, bottom + height, 0, 0, width, height,
            GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, state.resolveFramebuffer);
        left = bottom = 0;
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, state.framebuffer);
    glBlitFramebuffer(left, bottom, left + width, bottom + height, 0, 0, state.width, state.height,
        GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, state.framebuffer);
    if (!slot->pbo)
    {
        glGenBuffers(1, &slot->pbo);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot->pbo);
        glBufferData(GL_PIXEL_PACK_BUFFER, state.width * state.height * 3, nullptr, GL_STREAM_READ);
    }
    else glBindBuffer(GL_PIXEL_PACK_BUFFER, slot->pbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glPixelStorei(GL_PACK_SKIP_ROWS, 0);
    glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    glReadPixels(0, 0, state.width, state.height, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    slot->fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    slot->time = state.now;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(pack));
    glPixelStorei(GL_PACK_ALIGNMENT, alignment);
    glPixelStorei(GL_PACK_ROW_LENGTH, rowLength);
    glPixelStorei(GL_PACK_SKIP_ROWS, skipRows);
    glPixelStorei(GL_PACK_SKIP_PIXELS, skipPixels);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(sourceRead));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(sourceDraw));
    if (scissor) glEnable(GL_SCISSOR_TEST);
}

void drawIndicator()
{
    if (!recorder().ready || !gUIProgram.isComplete()) return;
    auto* previous = LLGLSLShader::sCurBoundShaderPtr;
    gUIProgram.bind();
    const auto& colors = LLUIColorTable::instance();
    const S32 top = gViewerWindow->getWindowHeightScaled() - 108;
    gl_rect_2d(18, top + 4, 84, top - 17, colors.getColor("AurexaControl"), true);
    LLFontGL::getFontSansSerifSmall()->renderUTF8("REPLAY", 0, 27, top - 7,
        colors.getColor("AurexaText"), LLFontGL::LEFT, LLFontGL::VCENTER);
    gGL.flush();
    if (previous) previous->bind();
    else gUIProgram.unbind();
}

bool shortcut(KEY key, MASK mask)
{
    if (!recorder().armed || key != recorder().key || mask != (MASK_CONTROL | MASK_SHIFT)) return false;
    auto* floater = LLFloaterReg::showTypedInstance<Floater>(floaterName, LLSD(), true);
    if (floater) floater->getChild<LLButton>("replay_review")->onCommit();
    return true;
}

bool Floater::postBuild()
{
    const auto bind = [this](const char* name, auto callback)
    {
        getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); });
    };
    bind("replay_arm", [this] { arm(); });
    bind("replay_review", [this] { review(); });
    bind("replay_preview", [this] { preview(getChild<LLSpinCtrl>("replay_start")->getValue().asReal()); });
    bind("replay_play", [this]
    {
        mPlaying = !mPlaying;
        if (!mPlaying) return;
        mPlayFrom = getChild<LLSpinCtrl>("replay_start")->getValue().asReal();
        mPlayStarted = mNextPreview = Clock::now();
    });
    bind("replay_mp4", [this] { exportClip(false); });
    bind("replay_gif", [this] { exportClip(true); });
    bind("replay_clear", [this]
    {
        auto& state = recorder();
        state.clip.clear();
        mPlaying = false;
        ++mPreviewTicket;
        getChild<LLIconCtrl>("replay_image")->setVisible(false);
        state.exportMessage = "Cleared the review clip from memory.";
    });
    bind("replay_encoder", []
    {
        LLFilePickerReplyThread::startPicker([](const std::vector<std::string>& files, auto, auto)
        {
            if (files.empty()) return;
            auto& state = recorder();
            const auto path = fsyspath(files.front());
            if (utf8str_tolower(pathText(path.filename())) != encoderFilename || !path.is_absolute())
            {
                state.exportMessage = std::string("Choose the local ") + encoderFilename + " executable.";
                return;
            }
            gSavedSettings.setString(encoderSetting, files.front());
            state.exportMessage = "FFmpeg selected. MP4 and GIF exports are available.";
        }, LLFilePicker::FFLOAD_ALL, false);
    });
    bind("replay_copy", []
    {
        const auto& path = recorder().lastFile;
        if (path.empty()) return;
        const auto text = utf8str_to_wstring(pathText(path));
        LLClipboard::instance().copyToClipboard(text, 0, static_cast<S32>(text.size()));
    });
    bind("replay_folder", []
    {
        const auto& path = recorder().lastFile;
        if (path.empty()) return;
        LLProcess::Params params;
#if LL_WINDOWS
        params.executable = "explorer.exe";
#elif LL_DARWIN
        params.executable = "/usr/bin/open";
#else
        params.executable = "/usr/bin/xdg-open";
#endif
        params.args.add(pathText(path.parent_path()));
        params.attached = false;
        params.autokill = false;
        if (!LLProcess::create(params)) recorder().exportMessage = "Could not open the saved clip folder.";
    });
    bind("replay_deny", []
    {
        auto& state = recorder();
        const auto place = currentPlace();
        if (place.empty()) return;
        auto denied = gSavedPerAccountSettings.getLLSD(deniedSetting);
        if (!denied.isMap()) denied = LLSD::emptyMap();
        if (denied.has(place))
        {
            denied.erase(place);
            state.message = "This place can be recorded again after you confirm permission.";
        }
        else if (denied.size() < 256)
        {
            denied[place] = true;
            stop(state, "Replay is disabled here.");
        }
        else
        {
            state.message = "Your 256-place list is full.";
            return;
        }
        gSavedPerAccountSettings.setLLSD(deniedSetting, denied);
    });
    getChild<LLCheckBoxCtrl>("replay_consent")->setCommitCallback([this](LLUICtrl*, const LLSD& value)
    {
        mConsentPlace = value.asBoolean() ? currentPlace() : std::string();
    });
    getChild<LLComboBox>("replay_seconds")->setValue("15");
    getChild<LLComboBox>("replay_height")->setValue("720");
    getChild<LLComboBox>("replay_fps")->setValue("30");
    getChild<LLComboBox>("replay_layers")->setValue("0");
    getChild<LLComboBox>("replay_key")->setValue("1");
    const bool automatic = !bundledEncoder().empty();
    getChild<LLButton>("replay_encoder")->setVisible(!automatic);
    if (!automatic)
        getChild<LLTextBox>("replay_export_help")->setText(std::string("The video exporter is missing from this package. Update Aelo, or use Advanced encoder to select a local FFmpeg copy."));
    return true;
}

void Floater::arm()
{
    auto& state = recorder();
    if (state.armed)
    {
        stop(state, "Replay stopped. The rolling buffer was cleared.");
        return;
    }
    auto* consent = getChild<LLCheckBoxCtrl>("replay_consent");
    const auto place = currentPlace();
    if (!consent->getValue().asBoolean() || place.empty() || place != mConsentPlace || gDisconnected || blockedMode() ||
        LLStartUp::getStartupState() != STATE_STARTED || gSavedPerAccountSettings.getLLSD(deniedSetting).has(place))
    {
        state.message = "Replay needs recording permission and a loaded, allowed parcel outside Photo Studio and active RLV.";
        return;
    }
    resetBuffer(state);
    if (state.framebuffer) releaseBuffers(state);
    state.seconds = getChild<LLComboBox>("replay_seconds")->getValue().asInteger() == 30 ? 30 : 15;
    state.height = getChild<LLComboBox>("replay_height")->getValue().asInteger() == 1080 ? 1080 : 720;
    state.width = state.height * 16 / 9;
    state.fps = getChild<LLComboBox>("replay_fps")->getValue().asInteger() == 60 ? 60 : 30;
    state.stage = static_cast<Stage>(std::clamp(getChild<LLComboBox>("replay_layers")->getValue().asInteger(), 0, 3));
    state.key = static_cast<KEY>(KEY_F9 + std::clamp(getChild<LLComboBox>("replay_key")->getValue().asInteger(), 0, 2));
    state.place = place;
    state.session = gAgent.getSessionID();
    state.armed = true;
    state.message.clear();
    consent->setValue(false);
    mConsentPlace.clear();
    closeFloater();
}

void Floater::review()
{
    auto& state = recorder();
    if (state.buffer.empty())
    {
        state.exportMessage = "No captured frames yet. Close this window and give Replay a moment to fill.";
        return;
    }
    state.clip.assign(state.buffer.begin(), state.buffer.end());
    state.clipFps = state.fps;
    mPlaying = false;
    ++mPreviewTicket;
    getChild<LLIconCtrl>("replay_image")->setVisible(false);
    double duration = 0;
    for (std::size_t i = 0; i < state.clip.size(); ++i) duration += frameSeconds(state.clip, i, state.clipFps);
    auto* start = getChild<LLSpinCtrl>("replay_start");
    auto* end = getChild<LLSpinCtrl>("replay_end");
    start->setValue(0.f);
    end->setValue(llmax(0.1f, static_cast<F32>(duration)));
    state.exportMessage = llformat("Captured %.1f seconds from %d frames. Adjust the trim before export.",
        duration, static_cast<int>(state.clip.size()));
    preview(0.0);
}

void Floater::preview(double seconds)
{
    const auto& state = recorder();
    const auto main = LL::WorkQueue::getInstance("mainloop");
    const auto worker = LL::WorkQueue::getInstance("General");
    if (state.clip.empty() || mPreviewBusy || !main || !worker) return;
    double cursor = 0.0;
    std::size_t index = 0;
    while (index + 1 < state.clip.size() && cursor + frameSeconds(state.clip, index, state.clipFps) <= seconds)
    {
        cursor += frameSeconds(state.clip, index, state.clipFps);
        ++index;
    }
    const auto handle = getHandle();
    const auto ticket = ++mPreviewTicket;
    const auto session = state.session;
    mPreviewBusy = main->postTo(worker, [bytes = state.clip[index].jpeg]() -> LLPointer<LLImageRaw>
    {
        LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
        auto* encoded = jpeg->allocateData(static_cast<S32>(bytes->size()));
        if (!encoded) return {};
        std::copy(bytes->begin(), bytes->end(), encoded);
        if (!jpeg->updateData()) return {};
        LLPointer<LLImageRaw> image = new LLImageRaw;
        if (!jpeg->decode(image, 0.f) || image->isBufferInvalid() || !image->scale(320, 180)) return {};
        return image;
    }, [handle, ticket, session](const LLPointer<LLImageRaw>& image)
    {
        auto* owner = dynamic_cast<Floater*>(handle.get());
        if (!owner) return;
        owner->mPreviewBusy = false;
        if (ticket != owner->mPreviewTicket || session != gAgent.getSessionID() || image.isNull()) return;
        auto texture = LLViewerTextureManager::getLocalTexture(image.get(), false);
        if (!texture) return;
        auto* icon = owner->getChild<LLIconCtrl>("replay_image");
        icon->setImage(new LLUIImage("aelo-replay-preview", texture.get()));
        icon->setVisible(true);
    });
}

void Floater::exportClip(bool gif)
{
    auto& state = recorder();
    if (state.clip.empty() || state.exporting) return;
    mPlaying = false;
    const double start = getChild<LLSpinCtrl>("replay_start")->getValue().asReal();
    const double end = getChild<LLSpinCtrl>("replay_end")->getValue().asReal();
    if (end <= start)
    {
        state.exportMessage = "The end time must come after the start time.";
        return;
    }
    std::vector<Frame> trimmed;
    double cursor = 0.0;
    for (std::size_t i = 0; i < state.clip.size() && cursor < end; ++i)
    {
        const auto next = cursor + frameSeconds(state.clip, i, state.clipFps);
        if (next > start) trimmed.push_back(state.clip[i]);
        cursor = next;
    }
    if (trimmed.empty())
    {
        state.exportMessage = "The selected range contains no frames.";
        return;
    }
    ExportJob job;
    job.encoder = exportEncoder();
    if (job.encoder.empty())
    {
        state.exportMessage = "The video exporter is missing from this package. Update Aelo or use the advanced encoder option.";
        return;
    }
    job.folder = fsyspath(gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "aelo-replay-" + LLUUID::generateNewID().asString()));
    job.gif = gif;
    job.fps = state.clipFps;
    const std::string extension = gif ? ".gif" : ".mp4";
    const auto session = state.session;
    LLFilePickerReplyThread::startPicker([job, trimmed = std::move(trimmed), extension, session]
        (const std::vector<std::string>& files, auto, auto) mutable
    {
        auto& active = recorder();
        if (files.empty() || active.exporting || session != gAgent.getSessionID()) return;
        const auto main = LL::WorkQueue::getInstance("mainloop");
        const auto worker = LL::WorkQueue::getInstance("General");
        if (!main || !worker) return;
        job.destination = fsyspath(files.front());
        if (utf8str_tolower(pathText(job.destination.extension())) != extension) job.destination += extension;
        active.exportMessage = "Preparing the local export…";
        active.exporting = main->postTo(worker, [job, trimmed]() mutable
        {
            auto error = stageClip(job, trimmed);
            if (!error.empty() && job.staged) clearSpool(job.folder);
            return std::make_pair(std::move(job), std::move(error));
        }, [session](const std::pair<ExportJob, std::string>& result)
        {
            auto& current = recorder();
            if (!result.second.empty())
            {
                current.exporting = false;
                current.exportMessage = result.second;
                return;
            }
            current.exportJob = result.first;
            current.hardware = !current.exportJob.gif;
            current.process = runEncoder(current.exportJob, current.hardware);
            if (!current.process && current.hardware)
            {
                current.hardware = false;
                current.process = runEncoder(current.exportJob, false);
            }
            if (!current.process) finishExport(current, false);
            else if (session == current.session) current.exportMessage = "Encoding replay in the background…";
        });
    }, LLFilePicker::FFSAVE_ALL, "Aelo Replay" + extension);
}

void Floater::onClose(bool appQuitting)
{
    mPlaying = false;
    LLFloater::onClose(appQuitting);
}

void Floater::draw()
{
    auto& state = recorder();
    for (const auto* name : {"replay_seconds", "replay_height", "replay_fps", "replay_layers", "replay_key", "replay_consent"})
        getChild<LLUICtrl>(name)->setEnabled(!state.armed);
    getChild<LLButton>("replay_arm")->setLabel(state.armed ? "Stop replay" : "Enable replay");
    const auto place = currentPlace();
    if (place != mConsentPlace)
    {
        getChild<LLCheckBoxCtrl>("replay_consent")->setValue(false);
        mConsentPlace.clear();
    }
    const bool denied = !place.empty() && gSavedPerAccountSettings.getLLSD(deniedSetting).has(place);
    getChild<LLButton>("replay_deny")->setLabel(denied ? "Allow this place" : "Never record here");
    getChild<LLButton>("replay_deny")->setEnabled(!place.empty());
    getChild<LLButton>("replay_review")->setEnabled(!state.buffer.empty());
    if (mPlaying)
    {
        const auto now = Clock::now();
        const double end = getChild<LLSpinCtrl>("replay_end")->getValue().asReal();
        const double time = mPlayFrom + std::chrono::duration<double>(now - mPlayStarted).count();
        if (time >= end || state.clip.empty()) mPlaying = false;
        else if (now >= mNextPreview && !mPreviewBusy)
        {
            mNextPreview = now + std::chrono::milliseconds(83);
            preview(time);
        }
    }
    getChild<LLButton>("replay_play")->setLabel(mPlaying ? "Pause preview" : "Play preview");
    for (const auto* name : {"replay_play", "replay_preview", "replay_clear", "replay_mp4", "replay_gif"})
        getChild<LLButton>(name)->setEnabled(!state.clip.empty() && !state.exporting);
    getChild<LLButton>("replay_copy")->setEnabled(!state.lastFile.empty());
    getChild<LLButton>("replay_folder")->setEnabled(!state.lastFile.empty());
    getChild<LLTextBox>("replay_status")->setText(state.armed ? "Replay pauses with this window open. Close it to resume capture." : state.message);
    getChild<LLTextBox>("replay_export_status")->setText(state.exportMessage);
    if (state.clip.empty()) getChild<LLIconCtrl>("replay_image")->setVisible(false);
    LLFloater::draw();
}
}
