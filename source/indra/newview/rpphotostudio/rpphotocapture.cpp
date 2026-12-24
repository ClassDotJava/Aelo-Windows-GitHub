/** Photo Studio instant capture and background developing. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "rpphotocapture.h"
#include "rpphotogif.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llimagejpeg.h"
#include "llimagepng.h"
#include "lldir.h"
#include "llfile.h"
#include "llprocess.h"
#include "llviewercontrol.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <new>
#include <set>
#if LL_WINDOWS
#include <windows.h>
#include <shlobj.h>
#endif

namespace RPPhotoCapture
{
namespace
{
namespace fs = std::filesystem;
enum class Phase { Idle, Armed, Reading };
struct Grab
{
    Phase phase = Phase::Idle;
    U64 ticket = 0;
    F64 aspect = 1., armedAt = 0.;
    S32 width = 0, height = 0;
    GLuint pbo = 0;
    std::size_t pboBytes = 0;
    GLsync fence = nullptr;
    GLuint resolveFramebuffer = 0, resolveTexture = 0;
    S32 resolveWidth = 0, resolveHeight = 0;
};
Grab& grab()
{
    static Grab state;
    return state;
}
std::set<std::string>& reserved()
{
    static std::set<std::string> names;
    return names;
}

bool resolveTarget(Grab& s, S32 width, S32 height)
{
    if (s.resolveFramebuffer && s.resolveWidth == width && s.resolveHeight == height) return true;
    GLint boundTexture = 0, unpack = 0, boundFramebuffer = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &boundFramebuffer);
    if (!s.resolveTexture) glGenTextures(1, &s.resolveTexture);
    if (!s.resolveFramebuffer) glGenFramebuffers(1, &s.resolveFramebuffer);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, s.resolveTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(boundTexture));
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s.resolveFramebuffer);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s.resolveTexture, 0);
    const bool complete = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(boundFramebuffer));
    s.resolveWidth = complete ? width : 0;
    s.resolveHeight = complete ? height : 0;
    return complete;
}

// Scale into a bounded canvas; the caller pads it to the texture size.
LLPointer<LLImageRaw> fitted(const LLImageRaw* source, const RPPhotoCapturePolicy::Fit& fit)
{
    if (!source || !fit.valid()) return nullptr;
    LLPointer<LLImageRaw> pixels = new LLImageRaw(static_cast<U16>(fit.width), static_cast<U16>(fit.height), source->getComponents());
    if (pixels->isBufferInvalid()) return nullptr;
    if (fit.width == source->getWidth() && fit.height == source->getHeight())
        std::memcpy(pixels->getData(), source->getData(), static_cast<std::size_t>(std::min(pixels->getDataSize(), source->getDataSize())));
    else
        pixels->copyScaled(source);
    return pixels;
}

// Pads in place without resampling; LLImageGL only accepts power-of-two local textures.
bool pad(LLPointer<LLImageRaw>& pixels, const RPPhotoCapturePolicy::Fit& fit)
{
    if (pixels.isNull()) return false;
    if (!pixels->scale(fit.texture_width, fit.texture_height, false) || pixels->isBufferInvalid())
    {
        pixels = nullptr;
        return false;
    }
    return true;
}

bool writeFile(const U8* data, std::size_t size, const std::string& destination, const std::shared_ptr<std::atomic<bool>>& cancel, std::string& error)
{
    const fs::path target = fsyspath(destination);
    std::error_code code;
    fs::create_directories(target.parent_path(), code);
    if (code)
    {
        error = "The photo folder could not be created.";
        return false;
    }
    fs::path temporary = target;
    temporary += ".aelo-" + LLUUID::generateNewID().asString() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
        out.close();
        if (!out)
        {
            fs::remove(temporary, code);
            error = "The photo could not be written. Check free space and folder permissions.";
            return false;
        }
    }
    // Never replace an existing photo; the name was reserved but another program may have used it.
    if ((cancel && cancel->load()) || fs::exists(target, code))
    {
        fs::remove(temporary, code);
        error = cancel && cancel->load() ? std::string() : "A file with this photo's name already exists.";
        return false;
    }
    fs::rename(temporary, target, code);
    if (code)
    {
        fs::remove(temporary, code);
        error = "The photo could not be moved into its folder.";
        return false;
    }
    return true;
}
}

bool arm(U64 ticket, F64 aspect)
{
    auto& s = grab();
    if (s.phase != Phase::Idle) return false;
    s.phase = Phase::Armed;
    s.ticket = ticket;
    s.aspect = aspect;
    s.armedAt = LLFrameTimer::getElapsedSeconds();
    return true;
}

bool busy() { return grab().phase != Phase::Idle; }
bool owns(U64 ticket)
{
    const auto& s = grab();
    return s.phase != Phase::Idle && s.ticket == ticket;
}

void frame()
{
    auto& s = grab();
    if (s.phase != Phase::Armed) return;
    GLint viewport[4] = {};
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] < 2 || viewport[3] < 2) return;
    const auto box = RPPhotoCapturePolicy::crop(viewport[0], viewport[1], viewport[2], viewport[3], s.aspect);
    if (box.w < 1 || box.h < 1) return;

    // A completed render pass may intentionally leave the renderer without a shader.
    if (LLGLSLShader::sCurBoundShaderPtr) gGL.flush();
    GLint sourceRead = 0, sourceDraw = 0, pack = 0, alignment = 0, rowLength = 0, skipRows = 0, skipPixels = 0, samples = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &sourceRead);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &sourceDraw);
    glGetIntegerv(GL_SAMPLES, &samples);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_PACK_ROW_LENGTH, &rowLength);
    glGetIntegerv(GL_PACK_SKIP_ROWS, &skipRows);
    glGetIntegerv(GL_PACK_SKIP_PIXELS, &skipPixels);
    const bool scissor = glIsEnabled(GL_SCISSOR_TEST) != GL_FALSE;
    if (scissor) glDisable(GL_SCISSOR_TEST);

    S32 left = box.x, bottom = box.y;
    GLuint readFrom = static_cast<GLuint>(sourceDraw);
    bool ok = true;
    if (samples > 1)
    {
        // Multisampled surfaces cannot be read directly; resolve the frame region once.
        ok = resolveTarget(s, box.w, box.h);
        if (ok)
        {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(sourceDraw));
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s.resolveFramebuffer);
            glBlitFramebuffer(left, bottom, left + box.w, bottom + box.h, 0, 0, box.w, box.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            readFrom = s.resolveFramebuffer;
            left = bottom = 0;
        }
    }
    if (ok)
    {
        const std::size_t bytes = static_cast<std::size_t>(box.w) * static_cast<std::size_t>(box.h) * 3u;
        if (!s.pbo) glGenBuffers(1, &s.pbo);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, s.pbo);
        if (s.pboBytes != bytes)
        {
            glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(bytes), nullptr, GL_STREAM_READ);
            s.pboBytes = bytes;
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, readFrom);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glPixelStorei(GL_PACK_ROW_LENGTH, 0);
        glPixelStorei(GL_PACK_SKIP_ROWS, 0);
        glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
        // Asynchronous: the copy lands in the pixel buffer; poll() checks the fence later.
        glReadPixels(left, bottom, box.w, box.h, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        s.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        s.width = box.w;
        s.height = box.h;
        s.phase = s.fence ? Phase::Reading : Phase::Idle;
    }
    else s.phase = Phase::Idle;

    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(pack));
    glPixelStorei(GL_PACK_ALIGNMENT, alignment);
    glPixelStorei(GL_PACK_ROW_LENGTH, rowLength);
    glPixelStorei(GL_PACK_SKIP_ROWS, skipRows);
    glPixelStorei(GL_PACK_SKIP_PIXELS, skipPixels);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(sourceRead));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(sourceDraw));
    if (scissor) glEnable(GL_SCISSOR_TEST);
}

Poll poll(U64& ticket, LLPointer<LLImageRaw>& image)
{
    auto& s = grab();
    if (s.phase == Phase::Idle) return Poll::Idle;
    const F64 age = LLFrameTimer::getElapsedSeconds() - s.armedAt;
    if (s.phase == Phase::Armed)
    {
        // No finished frame arrived (minimized window, teleport screen): let the caller render instead.
        if (age > 2.) { cancel(); return Poll::Failed; }
        return Poll::Waiting;
    }
    const GLenum result = glClientWaitSync(s.fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
    if (result == GL_TIMEOUT_EXPIRED)
    {
        if (age > 4.) { cancel(); return Poll::Failed; }
        return Poll::Waiting;
    }
    glDeleteSync(s.fence);
    s.fence = nullptr;
    s.phase = Phase::Idle;
    if (result == GL_WAIT_FAILED) return Poll::Failed;

    LLPointer<LLImageRaw> raw = new LLImageRaw(static_cast<U16>(s.width), static_cast<U16>(s.height), 3);
    if (raw->isBufferInvalid()) return Poll::Failed;
    const std::size_t bytes = std::min(static_cast<std::size_t>(raw->getDataSize()), s.pboBytes);
    GLint pack = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, s.pbo);
    const auto* data = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(bytes), GL_MAP_READ_BIT);
    if (data) std::memcpy(raw->getData(), data, bytes);
    const bool copied = data && glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(pack));
    if (!copied) return Poll::Failed;
    ticket = s.ticket;
    image = raw;
    return Poll::Ready;
}

void cancel()
{
    auto& s = grab();
    if (s.fence && gGLManager.mInited) glDeleteSync(s.fence);
    s.fence = nullptr;
    s.phase = Phase::Idle;
}

void release()
{
    cancel();
    auto& s = grab();
    if (gGLManager.mInited)
    {
        if (s.pbo) glDeleteBuffers(1, &s.pbo);
        if (s.resolveTexture) glDeleteTextures(1, &s.resolveTexture);
        if (s.resolveFramebuffer) glDeleteFramebuffers(1, &s.resolveFramebuffer);
    }
    s.pbo = s.resolveTexture = s.resolveFramebuffer = 0;
    s.pboBytes = 0;
    s.resolveWidth = s.resolveHeight = 0;
}

LLPointer<LLImageRaw> shrink(const LLImageRaw* source, S32 widest)
{
    if (!source || source->isBufferInvalid() || source->getComponents() < 3) return nullptr;
    const S64 sw = source->getWidth(), sh = source->getHeight(), n = source->getComponents();
    const S64 w = std::max<S64>(2, std::min<S64>(sw, widest)) & ~S64(1), h = std::max<S64>(2, sh * w / sw) & ~S64(1);
    LLPointer<LLImageRaw> out = new LLImageRaw(static_cast<U16>(w), static_cast<U16>(h), 3);
    if (out->isBufferInvalid()) return nullptr;
    const S64 taps = std::clamp<S64>(sw / w, 1, 3);
    const U8* from = source->getData();
    U8* to = out->getData();
    for (S64 y = 0; y < h; ++y) for (S64 x = 0; x < w; ++x, to += 3)
    {
        S32 sum[3] = {};
        for (S64 j = 0; j < taps; ++j)
        {
            const U8* row = from + ((y * taps + j) * 2 + 1) * sh / (2 * h * taps) * sw * n;
            for (S64 i = 0; i < taps; ++i)
            {
                const U8* p = row + ((x * taps + i) * 2 + 1) * sw / (2 * w * taps) * n;
                for (S32 k = 0; k < 3; ++k) sum[k] += p[k];
            }
        }
        for (S32 k = 0; k < 3; ++k) to[k] = static_cast<U8>(sum[k] / S32(taps * taps));
    }
    return out;
}

namespace
{
LLPointer<LLImageRaw> picture(const RPPhotoCard::Picture& card)
{
    if (!card.valid() || card.w > 65535 || card.h > 65535) return nullptr;
    LLPointer<LLImageRaw> out = new LLImageRaw(static_cast<U16>(card.w), static_cast<U16>(card.h), 3);
    if (out->isBufferInvalid() || static_cast<std::size_t>(out->getDataSize()) < card.rgb.size()) return nullptr;
    std::memcpy(out->getData(), card.rgb.data(), card.rgb.size());
    return out;
}
RPPhotoCard::View seen(const LLPointer<LLImageRaw>& raw)
{
    if (raw.isNull() || raw->isBufferInvalid()) return {};
    return {raw->getData(), raw->getWidth(), raw->getHeight(), raw->getComponents()};
}
}

Developed develop(const Job& job)
{
    using namespace RPPhotoCapturePolicy;
    Developed out;
    auto cancelled = [&job]() { return job.cancel && job.cancel->load(); };
    try
    {
        LLPointer<LLImageRaw> photo = job.raw;
        if (!job.loop.empty()) photo = job.loop.front();
        else if (job.strip.size() == 4)
        {
            photo = picture(RPPhotoCard::strip({{seen(job.strip[0]), seen(job.strip[1]), seen(job.strip[2]), seen(job.strip[3])}}, job.labels, job.style));
            if (photo.isNull()) { out.error = "The strip could not be put together."; return out; }
        }
        if (photo.isNull() || photo->isBufferInvalid() || (!job.keepForVault && cancelled())) return out;
        // Only ever downscale the finished frame; larger sizes were rendered at size.
        if (job.width > 0 && job.height > 0 && job.width <= photo->getWidth() && job.height <= photo->getHeight() &&
            (job.width != photo->getWidth() || job.height != photo->getHeight()))
        {
            if (!photo->scale(job.width, job.height, true) || photo->isBufferInvalid())
            {
                out.error = "Not enough memory to resize this photo.";
                return out;
            }
        }
        if (!job.keepForVault && cancelled()) return out;
        if (job.frame != RPPhotoCard::None && photo->getComponents() == 3)
        {
            // The frame goes on the photo itself, which keeps its size. Without memory for it, the plain photo is kept.
            if (auto card = picture(RPPhotoCard::compose(job.frame, seen(photo), job.labels, job.style)); card.notNull()) photo = card;
        }
        // Once the shutter has delivered pixels, the vault can keep the final
        // composed still independently of the session's previews and exports.
        out.photo = photo;
        if (cancelled()) return out;

        // Preview, gallery view and thumbnail, each from the previous smaller image.
        out.previewFit = fit(photo->getWidth(), photo->getHeight(), 2048);
        LLPointer<LLImageRaw> preview = fitted(photo.get(), out.previewFit);
        out.viewFit = fit(out.previewFit.width, out.previewFit.height, 1024);
        LLPointer<LLImageRaw> view = fitted(preview.get(), out.viewFit);
        out.thumbFit = fit(out.viewFit.width, out.viewFit.height, 192);
        LLPointer<LLImageRaw> thumb = fitted(view.get(), out.thumbFit);
        pad(preview, out.previewFit);
        pad(view, out.viewFit);
        pad(thumb, out.thumbFit);
        out.preview = preview;
        out.view = view;
        out.thumb = thumb;
        out.ok = true;
        if (!job.save || job.path.empty() || cancelled()) return out;

        if (!job.loop.empty())
        {
            std::vector<RPPhotoGif::Frame> frames;
            for (const auto& one : job.loop)
                if (one.notNull() && !one->isBufferInvalid() && one->getWidth() == photo->getWidth() && one->getHeight() == photo->getHeight() && one->getComponents() == 3) frames.push_back({one->getData()});
            const auto file = RPPhotoGif::encode(frames, RPPhotoGif::thereAndBack(static_cast<int>(frames.size())), photo->getWidth(), photo->getHeight(), job.hundredths, job.cancel.get());
            if (cancelled()) return out;
            if (file.empty()) { out.error = "This loop could not be made."; return out; }
            out.saved = writeFile(file.data(), file.size(), job.path, job.cancel, out.error);
            if (out.saved) out.path = job.path;
            return out;
        }

        const bool jpeg = photo->getComponents() == 3 && job.path.size() > 4 &&
            (job.path.compare(job.path.size() - 4, 4, ".jpg") == 0 || job.path.compare(job.path.size() - 4, 4, ".JPG") == 0);
        LLPointer<LLImageFormatted> encoded;
        if (jpeg) encoded = new LLImageJPEG(92);
        else encoded = new LLImagePNG;
        if (!encoded->encode(photo.get(), 0.f))
        {
            out.error = "This photo could not be encoded.";
            return out;
        }
        if (cancelled()) return out;
        out.saved = writeFile(encoded->getData(), static_cast<std::size_t>(encoded->getDataSize()), job.path, job.cancel, out.error);
        if (out.saved) out.path = job.path;
    }
    catch (const std::bad_alloc&)
    {
        out.ok = out.ok && out.photo.notNull();
        out.error = "Not enough memory to finish this photo.";
    }
    catch (const std::exception&)
    {
        out.error = "This photo could not be saved.";
    }
    return out;
}

bool write(const LLImageRaw* picture, const std::string& path)
{
    if (!picture || picture->isBufferInvalid() || path.empty()) return false;
    try
    {
        LLPointer<LLImagePNG> file = new LLImagePNG;
        std::string error;
        return file->encode(picture, 0.f) && writeFile(file->getData(), static_cast<std::size_t>(file->getDataSize()), path, nullptr, error);
    }
    catch (const std::exception&)
    {
        return false;
    }
}

std::string defaultFolder()
{
    std::string base;
#if LL_WINDOWS
    PWSTR wide = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures, 0, nullptr, &wide)) && wide) base = ll_convert_wide_to_string(wide);
    if (wide) CoTaskMemFree(wide);
#else
    if (const char* home = getenv("HOME")) base = std::string(home) + "/Pictures";
#endif
    if (base.empty()) base = gDirUtilp->getOSUserDir();
    return gDirUtilp->add(base, "Aelo");
}

std::string folder()
{
    std::string chosen = gSavedSettings.getString("RPPhotoStudioFolder");
    LLStringUtil::trim(chosen);
    return chosen.empty() ? defaultFolder() : chosen;
}

std::string reserve(const std::string& where, const std::string& extension)
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if LL_WINDOWS
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    auto& names = reserved();
    for (int sequence = 1; sequence < 1000; ++sequence)
    {
        const auto name = RPPhotoCapturePolicy::fileName(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
            local.tm_hour, local.tm_min, local.tm_sec, sequence, extension);
        const auto path = gDirUtilp->add(where, name);
        std::error_code code;
        if (names.count(path) || fs::exists(fsyspath(path), code)) continue;
        names.insert(path);
        return path;
    }
    return {};
}

void forget(const std::string& path) { reserved().erase(path); }

bool openFolder(const std::string& path)
{
    if (path.empty()) return false;
    std::error_code code;
    fs::create_directories(fsyspath(path), code);
    LLProcess::Params params;
#if LL_WINDOWS
    params.executable = "explorer.exe";
#elif LL_DARWIN
    params.executable = "/usr/bin/open";
#else
    params.executable = "/usr/bin/xdg-open";
#endif
    params.args.add(path);
    params.attached = false;
    params.autokill = false;
    return bool(LLProcess::create(params));
}
}
