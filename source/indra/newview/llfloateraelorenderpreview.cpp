// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llfloateraelorenderpreview.h"
#include "llaelorenderpacing.h"
#include "llaelomaterialize.h"
#include "llaeloglitchskin.h"
#include "llaelophotofx.h"
#include "llrptopbar.h"
#include "llagent.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llfloaterreg.h"
#include "lliconctrl.h"
#include "llimage.h"
#include "llgl.h"
#include "llglheaders.h"
#include "llimagegl.h"
#include "llmemory.h"  // LLMemory::getAvailableMemKB
#include "llvertexbuffer.h"  // LLVertexBuffer::getBytesAllocated
#include "llrender.h"
#include "llfontgl.h"
#include "llpanel.h"
#include "llselectmgr.h"
#include "lltextbox.h"
#include "lltextureentry.h"
#include "llthread.h"  // on_main_thread
#include "lluiimage.h"
#include "llviewertexture.h"
#include "llviewertextureanim.h"
#include "llviewertexturelist.h"  // LLTextureKey, held in Snapshot::callbacks
#include "llviewercontrol.h"
#include "llvovolume.h"
#include "llvolume.h"
#include "workqueue.h"
#include "../llaelorender/include/aelo_renderer.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <iterator>
#include <map>
#include <set>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <system_error>
#include <thread>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#ifndef AELO_RUST_RENDERER
#define AELO_RUST_RENDERER 0
#endif

#if AELO_RUST_RENDERER
#include "llaeloaccessorymotion.h"
#include "llaelochainmodel.h"
#include "llavatarjointmesh.h"
#include "llfetchedgltfmaterial.h"
#include "llmaterial.h"
#include "indra_constants.h"
#include "llcontrolavatar.h"
#include "llavatarappearancedefines.h"
#include "lldrawable.h"
#include "llface.h"
#include "llenvironment.h"
#include "llmodel.h"
#include "llpolymesh.h"
#include "llsettingssky.h"
#include "llsettingswater.h"
#include "llsurface.h"
#include "llviewerobjectlist.h"
#include "llvlcomposition.h"
#include "llgltfmateriallist.h"
#include "llviewercamera.h"
#include "llviewerregion.h"
#include "llworld.h"
#include "llviewerjointattachment.h"
#include "llvoavatarself.h"
#include "llappviewer.h"
#include "llglslshader.h"
#include "llrender2dutils.h"
#include "llstartup.h"
#include "llviewerwindow.h"
#include "pipeline.h"
#include "llviewerpartsim.h"
#include "llviewerpartsource.h"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/type_ptr.hpp"
#endif

namespace AeloRenderer
{
// Rust is switched off for now. It only gets textures by copying them back
// out of OpenGL, so it loads slower and looks plainer than OpenGL. It comes
// back once it loads textures itself, the way a Vulkan-only viewer does.
bool paused() { return AELO_RUST_RENDERER != 0; }
bool available() { return AELO_RUST_RENDERER != 0 && !paused(); }
bool enabled()
{
    return available() && gSavedSettings.controlExists("AeloRustRendererEnabled") &&
        gSavedSettings.getBOOL("AeloRustRendererEnabled");
}
void openSettings() { LLFloaterReg::showInstance("aelo_settings", LLSD("renderer"), true); }
}

namespace
{
// The preview is drawn at the pixel size of its box on screen, so it stays
// sharp at any window size. These bound it; Rust's limit is 2048 a side.
constexpr U32 PREVIEW_MIN = 64, PREVIEW_MAX = 2048;
#if AELO_RUST_RENDERER
struct SurfaceTexture
{
    LLPointer<LLViewerFetchedTexture> source;
    // A texture drawn on the graphics card instead of downloaded, such as your
    // skin while you edit your shape or outfit: read straight back from it.
    LLPointer<LLViewerTexture> drawn;
    LLUUID id;
    // Shared, so a fresh capture can reuse pixels an earlier one already read.
    std::shared_ptr<const std::vector<U8>> rgba;
    U32 width = 0, height = 0;
    bool resolved = false;
    U32 alpha_flags = 0;
    U32 edge = AELO_RENDERER_MAX_TEXTURE_EXTENT; // largest edge kept, by distance
    // The edge it should reach: its own size, capped by `edge`. 0 until known.
    // Pixels smaller than this keep loading; `resolved` means they got there.
    U32 wanted = 0;
    // Main view: a shared stand-in for a texture not in yet, swapped for the
    // real one when it arrives (see touchUp).
    bool placeholder = false;
    bool media = false; // web media playing on a face
    U32 tried = 0; // the size a touch-up last read it at, so the same copy is not read again
    std::chrono::steady_clock::time_point asked; // when a touch-up may ask the viewer to load it again
};
// A sharper copy of one texture of the scene Rust has, sent with a frame.
struct TouchUp { U32 slot = 0, width = 0, height = 0; std::shared_ptr<const std::vector<U8>> rgba; };
// One section of a flexible prim's path, in the prim's own space: where it
// sits and how it turns, then how wide it is (see LLVolume::generate).
struct FlexFrame { glm::mat4 place{1.f}; glm::vec2 scale{1.f}; };
struct BoneSource
{
    LLUUID avatar, object;
    bool accessory = false;
    bool sway = false; // a worn necklace that swings: see AeloAccessoryMotion
    // A flexible prim: its sections as captured, one bone each.
    std::vector<FlexFrame> flexi;
    S32 system_mesh = -1;
    U32 base = 0, count = 0;
    std::vector<std::string> names;
    std::vector<glm::mat4> inverse_bind;
    // Joints found by name once, then reused every frame while the same
    // avatar is around (looking them up by name each frame is slow in crowds).
    mutable LLPointer<LLVOAvatar> joints_of; // held, so its joints stay valid
    mutable std::vector<LLJoint*> joints;
};
struct Snapshot
{
    std::vector<AeloRenderVertex> vertices;
    std::vector<U32> indices;
    std::vector<AeloRenderDraw> draws;
    std::vector<SurfaceTexture> textures;
    std::vector<AeloRenderInfluence> influences;
    bool has_media = false; // web media plays on a face: refreshed now and then
    std::vector<AeloRenderBone> bones;
    std::vector<BoneSource> bone_sources;
    std::map<std::string, std::pair<U32, U32>> shared_palettes; // skin binding -> bone base, count
    glm::mat4 normalization{1.f};
    bool world = false, truncated = false;
    std::size_t avatars = 0;
    std::set<LLUUID> included_avatars;
    std::size_t outfit = 0; // what those avatars wore when captured; see outfitSignature
    unsigned int motion = 0; // which worn items swung when captured
    int sample_gem = -1; // wearer-local sample at the time we captured the avatar
    std::vector<LLUUID> object_ids; // every object captured, to notice edits
    std::vector<LLUUID> arrivals; // first usable geometry, consumed only on presentation
    std::set<LLUUID> followed; // objects whose bones follow them every frame: moving them needs no new capture
    std::size_t mover_bones = 0; // bones given to scripted movers (doors, lifts)
    std::map<LLUUID, std::size_t> places; // where each still object was when captured; see objectPlace
    // Each captured model and how many points it had: the viewer swaps in
    // finer models as you come closer, and a capture follows.
    std::vector<std::pair<LLUUID, U32>> detail;
    std::size_t placement = 0; // where those objects were and how they looked; see placeSignature
    AeloRenderEnvironment environment{};
    LLVector3 eye, target, up;
    LLVector3 captured_from; // camera position when captured
    F32 fov = .785398163f;
    LLLoadedCallbackEntry::source_callback_list_t callbacks;
    std::size_t texture_bytes = 0, missing_textures = 0;
    std::size_t soft_textures = 0; // on show below their full sharpness, still loading
    // Textures still to read from the viewer, a few each frame (see continueTextureReads).
    std::vector<std::size_t> unread;
    std::size_t unread_at = 0;
    // Pictures being copied back from the graphics card, collected once
    // done; nothing waits for them (see startShownRead). Main thread only.
    struct ShownRead
    {
        std::size_t index = 0;
        GLuint buffer = 0;
        GLsync fence = nullptr;
        S32 width = 0, height = 0, components = 4;
        bool then_load = false; // short of the wanted size: ask the viewer for a sharper copy after
    };
    std::vector<ShownRead> reading;
    std::size_t reading_bytes = 0;
    ~Snapshot()
    {
        // Normally let go of in stopTextureReads; OpenGL may only be called here on the main thread.
        if (!reading.empty() && on_main_thread())
            for (auto& read : reading) { glDeleteSync(read.fence); glDeleteBuffers(1, &read.buffer); }
    }
    bool sealed = false;
    bool harvest_only = false; // a touch-up: reads what the viewer holds, asks it to load nothing
    bool keep_missing = false; // missing textures keep a stand-in slot (main view)
    bool needs_fill = false; // a touch-up changed which parts of a surface are clear: capture again
    std::string error;
    std::size_t objects = 0, skipped = 0;
    std::set<std::size_t> needs_texture; // draws that must not show without their texture
    std::vector<std::size_t> waiting_bakes; // indices into the sealed draws; cleared on first pixels
    // Local lights seen while capturing: camera distance, then position xyz,
    // radius, linear colour rgb and falloff, in metres.
    std::vector<std::pair<F32, std::array<F32, 17>>> lights; // then the way a projector points and its cone,
    // its picture's up direction, its ambiance and its picture (a texture index, -1 for none)
    // Particle pictures: scene texture by id (listed on first use), how many
    // were taken in, and whether a particle on show wants one not in yet.
    std::map<LLUUID, U32> picture_ids;
    bool pictures_listed = false, new_pictures = false;
    std::size_t particle_pictures = 0;
};
struct TextureRead { std::weak_ptr<Snapshot> scene; std::size_t index; };

// Video memory OpenGL leaves Rust, in MB. OpenGL keeps its own copy of
// every texture, its own pictures and the desktop's on the same card, so on
// a 4 GB card a fixed 3 GB of textures and a full world of shapes pushed
// both past it: frames froze, Rust's device was lost, and pictures could
// come out as coloured garbage.
F32 spareVideoMemory()
{
    const F32 card = F32(gGLManager.mVRAM); // 0 when unknown
    if (card <= 0.f) return 1536.f;
    // OpenGL's own texture target, as llviewertexture.cpp works it out...
    const F32 target = std::max(1024.f, card / 2.f) * .8f;
    // ...or what it holds now, if more: it runs past its target in busy
    // places. Overfilling the card makes it shuffle memory until Windows
    // resets it, and that takes the whole viewer down. (Its pictures and
    // the desktop are the 768 MB below; doubling this tally as
    // llviewertexture.cpp does left Rust too little to show anything.)
    const F32 holding = F32(F64(LLImageGL::getTextureBytesAllocated() + LLVertexBuffer::getBytesAllocated()) / 1048576.0);
    const F32 opengl = std::max(target, holding);
    return std::max(card - opengl - 768.f, 512.f); // less OpenGL's pictures and the desktop
}
// Whether Rust packs textures small on the card (BC1/BC3): -1 until its
// first context is made, then 0 or 1.
std::atomic<int> gRustPacksTextures{-1};
bool rustPacksTextures() { return gRustPacksTextures.load(std::memory_order_relaxed) > 0; }
// Two fifths of it for textures; shapes take a sixth twice over (a new
// place loads beside the one on show), and Rust's pictures the rest.
// Packed, textures take a quarter of the card's room or less, so half as
// many again fit. The viewer still holds each one whole while it is on
// show, so the extra stays within a quarter of the computer's spare memory.
std::size_t textureBudget()
{
    const F32 most = F32(AELO_RENDERER_MAX_TEXTURE_BYTES >> 20);
    F32 megabytes = spareVideoMemory() * .4f;
    // Counted as whole pixels: packed, the card holds three times as many.
    if (rustPacksTextures())
        megabytes = std::min(megabytes * 3.f, megabytes + F32(LLMemory::getAvailableMemKB().value()) / 1024.f * .5f);
    return std::size_t(llclamp(megabytes, 384.f, most)) << 20;
}
// Points a world capture may hold: about 64 bytes each with their share of
// triangles. Nearest things are captured first, so only the farthest go.
std::size_t worldVertexBudget()
{
    const F32 megabytes = llclamp(spareVideoMemory() / 6.f, 96.f, 1024.f);
    return std::min<std::size_t>(AELO_RENDERER_MAX_VERTICES, std::size_t(megabytes * 1048576.f / 64.f));
}
// Cards with room for less than 1.5 GB of Rust textures keep 1024 pixels
// for most surfaces: four times as many textures fit, and up close it is
// hardly seen.
U32 usualTexture()
{
    return textureBudget() >= (std::size_t(1536) << 20) ? AELO_RENDERER_MAX_TEXTURE_EXTENT : 1024u;
}
// The sharpest any texture is kept. Packed, with room for 1 GB of textures,
// the nearest surfaces get full 2048 pixels (see textureEdge).
U32 largestTexture()
{
    return rustPacksTextures() && textureBudget() >= (std::size_t(1024) << 20) ? AELO_RENDERER_MAX_TEXTURE_EXTENT : usualTexture();
}
// Video memory for Rust's pictures: above 100% size they need over twice as
// much, more than cards under 6 GB can spare beside OpenGL.
F32 largestPictureScale()
{
    return gGLManager.mVRAM > 0 && gGLManager.mVRAM < 6144 ? 1.f : 2.f;
}

void copyTexture(Snapshot& scene, SurfaceTexture& texture, LLImageRaw* raw)
{
    if (!raw || raw->isBufferInvalid()) return;
    const S32 components = raw->getComponents();
    if (components < 1 || components > 4 || raw->getWidth() <= 0 || raw->getHeight() <= 0) return;
    const auto source_bytes = static_cast<std::size_t>(raw->getWidth()) * static_cast<std::size_t>(raw->getHeight()) * static_cast<std::size_t>(components);
    if (raw->getDataSize() < 0 || static_cast<std::size_t>(raw->getDataSize()) < source_bytes) return;
    F32 edge = F32(std::min<U32>(texture.edge, largestTexture()));
    const std::size_t held = texture.rgba ? texture.rgba->size() : 0;
    // Near the video memory budget: a smaller copy rather than none, down to
    // 64 pixels; past that it is left out rather than fail the capture.
    const std::size_t budget = textureBudget(), room = budget > scene.texture_bytes - held ? budget - (scene.texture_bytes - held) : 0;
    const auto bytes_at = [&](F32 side) {
        const F32 scale = std::min(1.f, side / F32(std::max(raw->getWidth(), raw->getHeight())));
        return std::size_t(std::max(1, S32(F32(raw->getWidth()) * scale))) * std::size_t(std::max(1, S32(F32(raw->getHeight()) * scale))) * 4;
    };
    // Never left out: past the budget a 64-pixel copy (16 KB) still shows
    // the surface's colours instead of plain white.
    while (edge > 64.f && bytes_at(edge) > room) edge *= .5f;
    const F32 reduction = std::min(1.f, edge / F32(std::max(raw->getWidth(), raw->getHeight())));
    const S32 width = std::max(1, S32(F32(raw->getWidth()) * reduction));
    const S32 height = std::max(1, S32(F32(raw->getHeight()) * reduction));
    const auto bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    // A sharper copy of a texture replaces the softer one it already has.
    if (held >= bytes && texture.rgba) return;
    // Already the wanted size: read straight from it, without a scaled copy.
    LLPointer<LLImageRaw> resized = raw;
    if (width != raw->getWidth() || height != raw->getHeight())
    {
        resized = new LLImageRaw(U16(width), U16(height), S8(components));
        if (resized->isBufferInvalid()) throw std::runtime_error("Could not allocate a preview texture.");
        resized->copyScaled(raw);
        if (resized->isBufferInvalid()) throw std::runtime_error("Could not scale a preview texture.");
    }
    auto pixels = std::make_shared<std::vector<U8>>(bytes);
    const auto* source = resized->getData();
    bool transparent = false, fractional = false;
    std::size_t soft = 0, seen = 0; // pixels well between clear and solid; pixels not clear
    for (std::size_t pixel = 0; pixel < bytes / 4; ++pixel)
    {
        const auto* value = source + pixel * static_cast<std::size_t>(components);
        auto* destination = pixels->data() + pixel * 4;
        destination[0] = value[0]; destination[1] = components >= 3 ? value[1] : value[0];
        destination[2] = components >= 3 ? value[2] : value[0];
        destination[3] = components == 2 ? value[1] : components == 4 ? value[3] : 255;
        transparent |= destination[3] != 255;
        fractional |= destination[3] != 0 && destination[3] != 255;
        soft += destination[3] >= 16 && destination[3] <= 239;
        seen += destination[3] >= 16;
    }
    texture.rgba = std::move(pixels);
    texture.width = U32(width); texture.height = U32(height);
    // Leaves, fences and lace are clear or solid with only soft edges: both
    // flags say a cut-out would look the same (see sealTextures). Hair,
    // glass, makeup and tattoos, with much in between where they show,
    // stay blended.
    const bool mostly_sharp = seen > 0 && soft * 10 < seen;
    texture.alpha_flags = fractional ? (mostly_sharp ? AELO_RENDERER_ALPHA_BLEND | AELO_RENDERER_ALPHA_MASK : AELO_RENDERER_ALPHA_BLEND)
                                     : transparent ? AELO_RENDERER_ALPHA_MASK : 0;
    // Done once it is as sharp as wanted; a lower level that arrived first is
    // shown meanwhile and replaced when the sharper one comes in.
    const U32 wanted = texture.wanted ? texture.wanted : U32(edge);
    texture.resolved = reduction < 1.f || U32(std::max(width, height)) >= wanted;
    scene.texture_bytes = scene.texture_bytes - held + bytes;
}

void textureLoaded(bool success, LLViewerFetchedTexture* source, LLImageRaw* raw, LLImageRaw*, S32, bool final, void* userdata)
{
    auto* read = static_cast<TextureRead*>(userdata);
    if (auto scene = read->scene.lock(); scene && !scene->sealed && read->index < scene->textures.size())
    {
        auto& texture = scene->textures[read->index];
        // Its real size is known once it starts arriving: small textures are
        // done at their own size, not at the distance cap.
        if (source)
        {
            const S32 full = std::max(source->getFullWidth(), source->getFullHeight());
            if (full > 0) texture.wanted = std::min<U32>(std::min<U32>(texture.edge, largestTexture()), U32(full));
        }
        try { if (!texture.resolved && success && raw) copyTexture(*scene, texture, raw); } // sharper levels replace softer ones
        catch (const std::exception& error) { scene->error = error.what(); texture.resolved = true; }
        if (final) texture.resolved = true;
    }
    if (final) delete read;
}

// Most of a room is already on the graphics card, so its pictures are copied
// from there rather than decoded again: at the smallest level that still
// covers the wanted size, into a buffer the card fills on its own time. The
// viewer never waits for it (a plain read-back makes it wait for everything
// the card still has to draw); finishShownReads collects it a frame or two
// later. False when this picture cannot be read that way.
constexpr std::size_t MOST_READING_BYTES = std::size_t(64) << 20;
bool startShownRead(Snapshot& scene, std::size_t index, LLViewerTexture& source, bool then_load)
{
    const auto& texture = scene.textures[index];
    if (!source.hasGLTexture()) return false;
    const LLImageGL* gl = source.getGLTexture();
    if (!gl || gl->getTexName() == 0 || gl->getTarget() != LLTexUnit::TT_TEXTURE || gl->getFormatType() != GL_UNSIGNED_BYTE)
        return false;
    const S32 components = gl->getComponents();
    // Read back as red-green-blue order whatever order it went up in (web
    // media goes up blue-green-red); OpenGL swaps it on the way.
    if (components != 3 && components != 4) return false;
    const S32 wanted = S32(std::min<U32>(texture.edge, largestTexture()));
    const S32 held = gl->getDiscardLevel();
    if (held < 0) return false;
    S32 level = held;
    while (level < gl->getMaxDiscardLevel() && std::max(gl->getWidth(level + 1), gl->getHeight(level + 1)) >= wanted) ++level;
    // The card counts its levels from the size the viewer holds now, not
    // from the full size: reading by the full-size count fetched a level
    // that was not there and gave rainbow or dark leftovers.
    S32 gl_level = level - held;
    gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE, gl->getTexName());
    const auto on_card = [&](S32 at, S32 w, S32 h) {
        GLint gl_width = 0, gl_height = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, at, GL_TEXTURE_WIDTH, &gl_width);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, at, GL_TEXTURE_HEIGHT, &gl_height);
        return w > 0 && h > 0 && gl_width == w && gl_height == h;
    };
    // The smaller level is not on the card (no mipmaps yet): the size held
    // is read instead and scaled down after (see copyTexture).
    if (!on_card(gl_level, gl->getWidth(level), gl->getHeight(level))) { level = held; gl_level = 0; }
    const S32 width = gl->getWidth(level), height = gl->getHeight(level);
    if (width > 2048 || height > 2048 || !on_card(gl_level, width, height))
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        return false;
    }
    const std::size_t bytes = std::size_t(width) * std::size_t(height) * std::size_t(components);
    Snapshot::ShownRead read;
    read.index = index; read.width = width; read.height = height; read.components = components; read.then_load = then_load;
    glGenBuffers(1, &read.buffer);
    if (!read.buffer) { gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE); return false; }
    while (glGetError() != GL_NO_ERROR) {}
    glBindBuffer(GL_PIXEL_PACK_BUFFER, read.buffer);
    glBufferData(GL_PIXEL_PACK_BUFFER, GLsizeiptr(bytes), nullptr, GL_STREAM_READ);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, gl_level, components == 4 ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    // Nothing copied: never take the empty buffer as pixels.
    if (glGetError() != GL_NO_ERROR) { glDeleteBuffers(1, &read.buffer); return false; }
    read.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    if (!read.fence) { glDeleteBuffers(1, &read.buffer); return false; }
    scene.reading.push_back(read);
    scene.reading_bytes += bytes;
    return true;
}

void requestLoad(const std::shared_ptr<Snapshot>& scene, std::size_t index);

// Takes in the copies the graphics card has finished. With wait, waits for
// each (the preview's one-off capture); otherwise only takes finished ones.
void finishShownReads(const std::shared_ptr<Snapshot>& scene, bool wait)
{
    auto& reading = scene->reading;
    for (std::size_t i = 0; i < reading.size();)
    {
        auto read = reading[i];
        const GLenum state = glClientWaitSync(read.fence, GL_SYNC_FLUSH_COMMANDS_BIT, wait ? GLuint64(1000000000) : 0);
        if (state == GL_TIMEOUT_EXPIRED && !wait) { ++i; continue; }
        reading.erase(reading.begin() + std::ptrdiff_t(i));
        const std::size_t bytes = std::size_t(read.width) * std::size_t(read.height) * std::size_t(read.components);
        scene->reading_bytes -= std::min(scene->reading_bytes, bytes);
        auto& texture = scene->textures[read.index];
        if (state != GL_WAIT_FAILED && state != GL_TIMEOUT_EXPIRED && !scene->sealed)
        {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, read.buffer);
            if (const void* pixels = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, GLsizeiptr(bytes), GL_MAP_READ_BIT))
            {
                try
                {
                    LLPointer<LLImageRaw> copy = new LLImageRaw(U16(read.width), U16(read.height), S8(read.components));
                    if (!copy->isBufferInvalid())
                    {
                        std::memcpy(copy->getData(), pixels, bytes);
                        copyTexture(*scene, texture, copy);
                    }
                }
                catch (const std::exception& error) { scene->error = error.what(); texture.resolved = true; }
                glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            }
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        }
        glDeleteSync(read.fence);
        glDeleteBuffers(1, &read.buffer);
        if (scene->sealed || texture.resolved) continue;
        // Short of the wanted size: the viewer loads a sharper copy.
        if (read.then_load && texture.source) requestLoad(scene, read.index);
        else texture.resolved = true;
    }
}

// One texture's pixels from what the viewer already has: pixels it kept, the
// picture on the graphics card, or else a load request answered later.
void readOneTexture(const std::shared_ptr<Snapshot>& scene, std::size_t index)
{
    auto& texture = scene->textures[index];
    auto* source = texture.source.get();
    if (!source)
    {
        if (!texture.drawn || !startShownRead(*scene, index, *texture.drawn, false)) texture.resolved = true;
        return;
    }
    auto* raw = source->getSavedRawImage();
    if (!raw && source->isRawImageValid()) raw = source->getRawImage();
    if (raw) copyTexture(*scene, texture, raw);
    if (texture.resolved || startShownRead(*scene, index, *source, true)) return;
    requestLoad(scene, index);
}

// Asks the viewer to load the texture at the wanted size; textureLoaded takes it in.
void requestLoad(const std::shared_ptr<Snapshot>& scene, std::size_t index)
{
    auto& texture = scene->textures[index];
    auto* source = texture.source.get();
    if (!source || scene->harvest_only) { texture.resolved = true; return; }
    S32 discard = 0;
    S32 extent = std::max(source->getFullWidth(), source->getFullHeight());
    while (extent > S32(std::min<U32>(texture.edge, largestTexture()))) { extent /= 2; ++discard; }
    auto read = std::make_unique<TextureRead>(TextureRead{scene, index});
    source->setLoadedCallback(textureLoaded, discard, true, false, read.get(), &scene->callbacks);
    read.release();
}

// `earlier` is the capture on show, if any: its pixels are shared instead of
// read again, so refreshing the scene while walking costs the main view little.
// The rest are only listed here; continueTextureReads reads them a few at a
// time, since copying hundreds of pictures back from the graphics card at
// once stalls the viewer for most of a second.
void startTextureReads(const std::shared_ptr<Snapshot>& scene, const Snapshot* earlier = nullptr)
{
    std::map<LLUUID, const SurfaceTexture*> kept;
    if (earlier) for (const auto& texture : earlier->textures) if (texture.rgba && !texture.placeholder) kept.emplace(texture.id, &texture);
    scene->unread.clear(); scene->unread_at = 0;
    for (std::size_t index = 0; index < scene->textures.size(); ++index)
    {
        auto& texture = scene->textures[index];
        auto* source = texture.source.get();
        if (source)
        {
            const U32 cap = std::min<U32>(texture.edge, largestTexture());
            const S32 full = std::max(source->getFullWidth(), source->getFullHeight());
            texture.wanted = full > 0 ? std::min<U32>(cap, U32(full)) : cap;
        }
        // Only pixels that reached full sharpness are shared; soft ones load again.
        if (const auto found = kept.find(texture.id); source && found != kept.end() && found->second->resolved &&
            std::max(found->second->width, found->second->height) >= texture.wanted &&
            scene->texture_bytes + found->second->rgba->size() <= textureBudget())
        {
            const auto& same = *found->second;
            texture.rgba = same.rgba; texture.width = same.width; texture.height = same.height;
            texture.alpha_flags = same.alpha_flags; texture.resolved = true;
            scene->texture_bytes += same.rgba->size();
            continue;
        }
        // Still soft on show: those pixels are the start, so a texture that
        // has not come in again by the deadline never falls back to white.
        // A sharper copy replaces them (see copyTexture).
        if (const auto found = kept.find(texture.id); source && found != kept.end() &&
            scene->texture_bytes + found->second->rgba->size() <= textureBudget())
        {
            const auto& same = *found->second;
            texture.rgba = same.rgba; texture.width = same.width; texture.height = same.height;
            texture.alpha_flags = same.alpha_flags;
            scene->texture_bytes += same.rgba->size();
        }
        scene->unread.push_back(index);
    }
}

// Reads listed textures until the time is up; true once none are left and
// every copy from the graphics card is in. With no time limit (the
// preview's one-off capture) it waits for those copies.
bool continueTextureReads(const std::shared_ptr<Snapshot>& scene, std::chrono::steady_clock::time_point until)
{
    const bool wait = until == std::chrono::steady_clock::time_point::max();
    finishShownReads(scene, false);
    while (scene->unread_at < scene->unread.size())
    {
        if (std::chrono::steady_clock::now() >= until) return false;
        // Enough copies on their way: the rest go next frame.
        if (scene->reading_bytes >= MOST_READING_BYTES)
        {
            if (!wait) return false;
            finishShownReads(scene, true);
        }
        readOneTexture(scene, scene->unread[scene->unread_at++]);
    }
    if (wait) finishShownReads(scene, true);
    return scene->reading.empty();
}

void stopTextureReads(Snapshot& scene)
{
    for (auto& read : scene.reading) { glDeleteSync(read.fence); glDeleteBuffers(1, &read.buffer); }
    scene.reading.clear(); scene.reading_bytes = 0;
    scene.sealed = true;
    LLLoadedCallbackEntry::cleanUpCallbackList(&scene.callbacks);
    for (auto& texture : scene.textures) { texture.source = nullptr; texture.drawn = nullptr; }
}

void sealTextures(Snapshot& scene)
{
    stopTextureReads(scene);
    const bool auto_mask = !gSavedSettings.controlExists("RenderAutoMaskAlphaDeferred") || gSavedSettings.getBOOL("RenderAutoMaskAlphaDeferred");
    // Whether a draw bends with a skeleton (an avatar, what it wears, animesh).
    const auto bends = [&scene](const AeloRenderDraw& draw) {
        if (draw.index_count == 0 || draw.first_index >= scene.indices.size()) return false;
        const U32 point = scene.indices[draw.first_index];
        if (point >= scene.influences.size()) return false;
        const auto& weights = scene.influences[point].weights;
        return weights[0] + weights[1] + weights[2] + weights[3] > 0.f;
    };
    // A single shared texel holds every missing colour slot. Wearable draws
    // mark only the slots still missing at seal time for the procedural weave.
    static const auto loading = std::make_shared<const std::vector<U8>>(std::vector<U8>{128, 128, 128, 255});
    std::vector<SurfaceTexture> available;
    std::vector<U32> mapping(scene.textures.size(), AELO_RENDERER_NO_TEXTURE);
    std::vector<bool> standing_in(scene.textures.size(), false);
    for (std::size_t index = 0; index < scene.textures.size(); ++index)
    {
        auto& texture = scene.textures[index];
        if (!texture.rgba || texture.rgba->empty())
        {
            ++scene.missing_textures;
            if (!scene.keep_missing) continue;
            // The main view keeps a slot for it and swaps the real one in later.
            texture.rgba = loading; texture.width = texture.height = 1; texture.alpha_flags = 0;
            texture.resolved = false; texture.placeholder = true;
            scene.texture_bytes += loading->size();
            standing_in[index] = true;
        }
        else if (!texture.resolved) ++scene.soft_textures;
        mapping[index] = static_cast<U32>(available.size());
        available.push_back(std::move(texture));
    }
    scene.textures = std::move(available);
    // Only colour textures take a stand-in. Bumps, shine, glow and
    // projector pictures go without until a new capture.
    const auto real = [&](U32 slot) {
        return slot < mapping.size() && !standing_in[slot] ? mapping[slot] : AELO_RENDERER_NO_TEXTURE;
    };
    // Drop draws that are only right with their texture (the built-in body).
    std::vector<AeloRenderDraw> kept;
    for (std::size_t index = 0; index < scene.draws.size(); ++index)
    {
        const auto& draw = scene.draws[index];
        const bool lost = draw.texture_index == AELO_RENDERER_NO_TEXTURE || real(draw.texture_index) == AELO_RENDERER_NO_TEXTURE;
        if (scene.needs_texture.count(index) && lost) { ++scene.skipped; continue; }
        kept.push_back(draw);
    }
    scene.draws = std::move(kept);
    scene.needs_texture.clear();
    if (scene.environment.enabled)
        for (auto& picture : scene.environment.projector_textures)
            if (picture != AELO_RENDERER_NO_TEXTURE) picture = real(picture);
    for (auto& draw : scene.draws)
    {
        if (draw.texture_index != AELO_RENDERER_NO_TEXTURE) draw.texture_index = mapping.at(draw.texture_index);
        if (draw.flags & AELO_RENDERER_BAKE_PENDING)
        {
            // A draw still awaiting its bake UUID uses the shared default
            // slot. Its next scene capture supplies the actual texture ID.
            const bool awaiting_id = draw.texture_index != AELO_RENDERER_NO_TEXTURE &&
                scene.textures[draw.texture_index].id == IMG_DEFAULT;
            if (!awaiting_id && draw.texture_index != AELO_RENDERER_NO_TEXTURE &&
                scene.textures[draw.texture_index].placeholder)
                scene.waiting_bakes.push_back(static_cast<std::size_t>(&draw - scene.draws.data()));
            else if (!awaiting_id) draw.flags &= ~AELO_RENDERER_BAKE_PENDING;
        }
        for (U32* slot : {&draw.normal_texture, &draw.specular_texture, &draw.emissive_texture})
            if (*slot != AELO_RENDERER_NO_TEXTURE) *slot = real(*slot);
        // A material that sets its own alpha mode wins over the texture's pixels.
        const bool decided = (draw.flags & (AELO_RENDERER_OPAQUE | AELO_RENDERER_ALPHA_MASK)) != 0;
        if (draw.texture_index != AELO_RENDERER_NO_TEXTURE && !decided)
        {
            const U32 alpha = scene.textures[draw.texture_index].alpha_flags;
            // As OpenGL does with "Use alpha masks where appropriate": a solid
            // face whose texture is only clear or solid is drawn as a
            // cut-out, with the solid surfaces, instead of blended and sorted.
            // Never on avatars: skin, makeup and tattoo layers need their soft blend.
            const bool cut_out = auto_mask && (alpha & AELO_RENDERER_ALPHA_MASK) && !bends(draw);
            if ((draw.flags & AELO_RENDERER_ALPHA_BLEND) || ((alpha & AELO_RENDERER_ALPHA_BLEND) && !cut_out))
                draw.flags = (draw.flags & ~AELO_RENDERER_ALPHA_MASK) | AELO_RENDERER_ALPHA_BLEND;
            else draw.flags |= alpha & AELO_RENDERER_ALPHA_MASK;
        }
        if (draw.flags & AELO_RENDERER_ALPHA_BLEND) draw.flags &= ~AELO_RENDERER_ALPHA_MASK;
    }
}
struct Context
{
    uint64_t handle = 0;
    U64 uploaded = 0;
    // Windows draws straight into a picture OpenGL shares; anything that goes
    // wrong turns this off and frames are copied out instead.
#if LL_WINDOWS
    std::atomic<bool> try_share{true};
#else
    std::atomic<bool> try_share{false};
#endif
    std::array<U32, 2> share_size{}; // worker thread only
    bool depth_failed = false; // worker thread only: a picture tall enough for depth was refused
    ~Context() { if (handle) aelo_renderer_destroy(handle); }
};
struct Job
{
    std::atomic<bool> done{false};
    std::atomic<bool> cancelled{false};
    std::string error, adapter;
    std::vector<U8> pixels; // bottom row first, ready for the shown texture
    U32 width = 0, height = 0;
    F32 milliseconds = 0.f; // time Rust took to draw the frame
    F32 whole_ms = 0.f; // from starting on the frame until it could be shown
    // The graphics card's time for recent frames: the whole frame, then
    // shadows, reflections, scene, corner shading, see-through, finishing.
    std::array<F32, 7> gpu{};
    bool timed = false;
    bool shared = false; // drawn into the shared picture, no pixels copied
    bool fresh_share = false; // share holds new handles for OpenGL to import
    AeloRenderShare share{};
    std::string share_note; // why sharing was turned off
#if LL_WINDOWS
    ~Job() { if (fresh_share) { CloseHandle(share.memory); CloseHandle(share.ready); if (share.read) CloseHandle(share.read); } }
#endif
};

#if LL_WINDOWS
// OpenGL names for sharing pictures (EXT_external_objects); older OpenGL
// headers do not have them.
#ifndef GL_UUID_SIZE_EXT
#define GL_UUID_SIZE_EXT 16
#endif
#ifndef GL_TEXTURE_TILING_EXT
#define GL_TEXTURE_TILING_EXT 0x9580
#endif
#ifndef GL_DEDICATED_MEMORY_OBJECT_EXT
#define GL_DEDICATED_MEMORY_OBJECT_EXT 0x9581
#endif
#ifndef GL_OPTIMAL_TILING_EXT
#define GL_OPTIMAL_TILING_EXT 0x9584
#endif
#ifndef GL_HANDLE_TYPE_OPAQUE_WIN32_EXT
#define GL_HANDLE_TYPE_OPAQUE_WIN32_EXT 0x9587
#endif
#ifndef GL_LAYOUT_TRANSFER_DST_EXT
#define GL_LAYOUT_TRANSFER_DST_EXT 0x9593
#endif
#ifndef GL_DEVICE_UUID_EXT
#define GL_DEVICE_UUID_EXT 0x9597
#endif

// The picture Rust draws into, imported into OpenGL once: no pixels cross
// the CPU. Main thread only.
class SharedPicture
{
public:
    ~SharedPicture() { drop(); }
    bool ready() const { return mTexture.notNull(); }
    LLViewerTexture* texture() const { return mTexture.get(); }

    // Lets go of the picture, as after Rust's device was lost: nothing of it
    // is drawn or waited on again.
    void release() { drop(); }

    // Takes the handles in share and always closes them.
    bool import(const AeloRenderShare& share, std::string& why)
    {
        drop();
        const bool made = importHandles(share, why);
        CloseHandle(share.memory);
        CloseHandle(share.ready);
        if (share.read) CloseHandle(share.read);
        if (!made) drop();
        return made;
    }

    // Once per shared frame: OpenGL waits for Rust's copy before reading.
    void frameDrawn()
    {
        const GLuint name = mTexture->getGLTexture()->getTexName();
        const GLenum layout = GL_LAYOUT_TRANSFER_DST_EXT;
        functions().waitSemaphore(mReady, 0, nullptr, 1, &name, &layout);
    }

    // OpenGL tells Rust on the graphics card that it has read the picture,
    // so Rust's next frame waits there instead of anyone waiting on the CPU.
    bool canSignal() const { return mRead != 0; }
    void signalRead()
    {
        if (!mRead || mSignalled) return;
        const GLuint name = mTexture->getGLTexture()->getTexName();
        const GLenum layout = GL_LAYOUT_TRANSFER_DST_EXT;
        functions().signalSemaphore(mRead, 0, nullptr, 1, &name, &layout);
        glFlush(); // Rust may only wait on a signal that has been sent
        mSignalled = true;
    }
    // True once per signal: the next shared frame waits on it (AFTER_READ).
    bool takeSignal() { const bool sent = mSignalled; mSignalled = false; return sent; }

    // Marks the end of this frame's drawing of the picture...
    void markRead()
    {
        if (mFence) glDeleteSync(mFence);
        mFence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }
    // ...so Rust only overwrites it once OpenGL has finished reading it.
    // Never waits: false means "not yet, try next frame".
    bool doneReading()
    {
        if (!mFence) return true;
        const GLenum state = glClientWaitSync(mFence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
        if (state == GL_TIMEOUT_EXPIRED) return false;
        glDeleteSync(mFence);
        mFence = nullptr;
        return true;
    }
    void finishReading()
    {
        if (!mFence) return;
        glClientWaitSync(mFence, GL_SYNC_FLUSH_COMMANDS_BIT, 20000000); // 20 ms at most
        glDeleteSync(mFence);
        mFence = nullptr;
    }

private:
    struct Functions
    {
        bool complete = false;
        void (APIENTRY* createMemory)(GLsizei, GLuint*) = nullptr;
        void (APIENTRY* deleteMemory)(GLsizei, const GLuint*) = nullptr;
        void (APIENTRY* memoryParameter)(GLuint, GLenum, const GLint*) = nullptr;
        void (APIENTRY* importMemory)(GLuint, GLuint64, GLenum, void*) = nullptr;
        void (APIENTRY* storage)(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLuint, GLuint64) = nullptr;
        void (APIENTRY* makeSemaphore)(GLsizei, GLuint*) = nullptr;
        void (APIENTRY* deleteSemaphore)(GLsizei, const GLuint*) = nullptr;
        void (APIENTRY* importSemaphore)(GLuint, GLenum, void*) = nullptr;
        void (APIENTRY* waitSemaphore)(GLuint, GLuint, const GLuint*, GLuint, const GLuint*, const GLenum*) = nullptr;
        void (APIENTRY* signalSemaphore)(GLuint, GLuint, const GLuint*, GLuint, const GLuint*, const GLenum*) = nullptr;
        void (APIENTRY* deviceId)(GLenum, GLuint, GLubyte*) = nullptr;
    };
    static const Functions& functions()
    {
        static const Functions loaded = []
        {
            Functions f;
            const auto& names = gGLManager.mGLExtensions;
            if (!names.count("GL_EXT_memory_object") || !names.count("GL_EXT_memory_object_win32") ||
                !names.count("GL_EXT_semaphore") || !names.count("GL_EXT_semaphore_win32"))
                return f;
            const auto load = [](auto& target, const char* name) { target = reinterpret_cast<std::decay_t<decltype(target)>>(wglGetProcAddress(name)); return target != nullptr; };
            f.complete = load(f.createMemory, "glCreateMemoryObjectsEXT") && load(f.deleteMemory, "glDeleteMemoryObjectsEXT") &&
                load(f.memoryParameter, "glMemoryObjectParameterivEXT") && load(f.importMemory, "glImportMemoryWin32HandleEXT") &&
                load(f.storage, "glTexStorageMem2DEXT") && load(f.makeSemaphore, "glGenSemaphoresEXT") &&
                load(f.deleteSemaphore, "glDeleteSemaphoresEXT") && load(f.importSemaphore, "glImportSemaphoreWin32HandleEXT") &&
                load(f.waitSemaphore, "glWaitSemaphoreEXT") && load(f.signalSemaphore, "glSignalSemaphoreEXT") &&
                load(f.deviceId, "glGetUnsignedBytei_vEXT");
            return f;
        }();
        return loaded;
    }

    bool importHandles(const AeloRenderShare& share, std::string& why)
    {
        const Functions& gl = functions();
        if (!gl.complete) { why = "this OpenGL driver cannot import shared pictures"; return false; }
        GLubyte uuid[GL_UUID_SIZE_EXT]{};
        gl.deviceId(GL_DEVICE_UUID_EXT, 0, uuid);
        if (!std::equal(uuid, uuid + GL_UUID_SIZE_EXT, share.device_uuid)) { why = "OpenGL runs on a different graphics card"; return false; }
        while (glGetError() != GL_NO_ERROR) {}
        const GLint dedicated = GL_TRUE;
        gl.createMemory(1, &mMemory);
        gl.memoryParameter(mMemory, GL_DEDICATED_MEMORY_OBJECT_EXT, &dedicated);
        gl.importMemory(mMemory, share.memory_size, GL_HANDLE_TYPE_OPAQUE_WIN32_EXT, share.memory);
        glGenTextures(1, &mName);
        gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE, mName);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_TILING_EXT, GL_OPTIMAL_TILING_EXT);
        gl.storage(GL_TEXTURE_2D, 1, GL_RGBA8, GLsizei(share.width), GLsizei(share.height), mMemory, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gl.makeSemaphore(1, &mReady);
        gl.importSemaphore(mReady, GL_HANDLE_TYPE_OPAQUE_WIN32_EXT, share.ready);
        if (share.read)
        {
            gl.makeSemaphore(1, &mRead);
            gl.importSemaphore(mRead, GL_HANDLE_TYPE_OPAQUE_WIN32_EXT, share.read);
        }
        if (glGetError() != GL_NO_ERROR) { why = "OpenGL could not import the shared picture"; return false; }
        mTexture = LLViewerTextureManager::getLocalTexture(share.width, share.height, 4, false, true);
        if (!mTexture || !mTexture->getGLTexture()) { mTexture = nullptr; why = "the shared picture has no viewer texture"; return false; }
        mTexture->getGLTexture()->syncTexName(mName);
        mTexture->setAddressMode(LLTexUnit::TAM_CLAMP);
        mTexture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
        return true;
    }

    void drop()
    {
        finishReading();
        const Functions& gl = functions();
        // The texture name is deleted here, not by whoever still holds the
        // viewer texture, so nothing reads it after its memory is gone.
        if (mTexture && mTexture->getGLTexture()) mTexture->getGLTexture()->setTexName(0);
        mTexture = nullptr;
        if (mName) { glDeleteTextures(1, &mName); mName = 0; }
        if (mMemory) { gl.deleteMemory(1, &mMemory); mMemory = 0; }
        if (mReady) { gl.deleteSemaphore(1, &mReady); mReady = 0; }
        if (mRead) { gl.deleteSemaphore(1, &mRead); mRead = 0; }
        mSignalled = false;
    }

    LLPointer<LLViewerTexture> mTexture;
    GLuint mName = 0, mMemory = 0, mReady = 0, mRead = 0;
    bool mSignalled = false; // a read signal Rust has not waited on yet
    GLsync mFence = nullptr;
};
#endif

// Viewer textures are a power of two on each side: the smallest one that
// holds the frame. Only the drawn corner of it is shown.
U32 textureSide(U32 side)
{
    U32 result = PREVIEW_MIN;
    while (result < side) result *= 2;
    return result;
}

#include "llaelorendercapture.inc"

// Faces from earlier captures, so a refresh only re-reads what changed: same
// shape, place, colour and texture placement means the same vertices. Not for
// rigged or flexible objects, which move on their own. Main thread only.
struct FaceKey
{
    const void* volume = nullptr;
    const void* positions = nullptr;
    S32 vertices = 0, indices = 0;
    std::array<F32, 18> place{}; // position, rotation, scale, then texture placement
    std::array<F32, 6> look{};   // colour, planar mapping, spare
    // Sculpts and meshes can finish loading into the same memory: a sample of
    // the shape itself, and the sculpt's detail, tell a changed shape apart.
    U64 shape = 0;
    S32 sculpt = 0;
    bool operator==(const FaceKey& o) const
    {
        return volume == o.volume && positions == o.positions && vertices == o.vertices &&
            indices == o.indices && place == o.place && look == o.look && shape == o.shape && sculpt == o.sculpt;
    }
};
struct CachedFace
{
    FaceKey key;
    std::vector<AeloRenderVertex> vertices;
    std::vector<U32> indices; // from the face's first vertex
    U32 used = 0;
};
struct FaceCache
{
    std::map<std::pair<LLUUID, S32>, CachedFace> faces;
    U32 capture = 0;
    std::size_t vertices = 0;
};
FaceCache& faceCache()
{
    static FaceCache cache;
    return cache;
}
// Faces no capture has used lately are let go; a very large cache is cleared.
void trimFaceCache()
{
    auto& cache = faceCache();
    for (auto it = cache.faces.begin(); it != cache.faces.end();)
    {
        if (it->second.used + 2 < cache.capture)
        { cache.vertices -= it->second.vertices.size(); it = cache.faces.erase(it); }
        else ++it;
    }
    if (cache.vertices > 6000000) { cache.faces.clear(); cache.vertices = 0; }
}

// A capture in progress. World refreshes run it a few milliseconds per frame,
// so collecting a whole room never stalls the main view.
struct CaptureWork
{
    std::shared_ptr<Snapshot> scene = std::make_shared<Snapshot>();
    std::vector<LLPointer<LLViewerObject>> pending; // held, so nothing is freed mid-capture
    std::set<LLUUID> seen;
    std::map<LLUUID, U32> textures;
    bool world = false;
    F32 ground = 48.f; // metres of terrain around the camera
};

CaptureWork beginCapture(const std::vector<LLViewerObject*>& objects, bool world)
{
    CaptureWork work;
    work.world = world;
    work.scene->world = world;
    work.scene->environment.struct_size = static_cast<U32>(sizeof(AeloRenderEnvironment)); work.scene->environment.abi_version = AELO_RENDERER_ABI;
    for (auto* object : objects) work.pending.emplace_back(object);
    ++faceCache().capture;
    return work;
}

U32 volumePoints(const LLVolume& volume);

// Captures objects until the time runs out; true once none are left.
bool captureSome(CaptureWork& work, std::chrono::steady_clock::time_point until)
{
    auto& scene = work.scene;
    auto& pending = work.pending;
    auto& seen = work.seen;
    auto& textures = work.textures;
    const bool world = work.world;
    const std::size_t most_points = worldVertexBudget();
    const std::size_t most_corners = std::min<std::size_t>(AELO_RENDERER_MAX_INDICES, most_points * 3);
    while (!pending.empty())
    {
        if (std::chrono::steady_clock::now() >= until) return false;
        const LLPointer<LLViewerObject> held = pending.back(); pending.pop_back();
        auto* object = held.get();
        if (!object || object->isDead() || !seen.insert(object->getID()).second) continue;
        if (seen.size() > 65536) { scene->truncated = true; pending.clear(); break; }
        for (const auto& child : object->getChildren()) pending.push_back(child);
        if (auto* avatar = dynamic_cast<LLVOAvatar*>(object))
        {
            // Avatars hidden from the Develop menu stay out, with what they wear.
            if (world && !(shownTypes() & SHOW_AVATARS)) { ++scene->skipped; continue; }
            // Past the avatar complexity limit (or set to show that way): a
            // plain figure without attachments, as the viewer shows it.
            const bool jelly = world && avatar->isVisuallyMuted();
            // Nearest first: everyone in view, up to a crowd of 64.
            if (!avatar->mIsDummy && scene->avatars < 64u) appendAvatar(*scene, *avatar, textures, jelly);
            else ++scene->skipped;
            if (jelly) continue;
            for (const auto& [point,attachment]:avatar->mAttachmentPoints)
                if (attachment && !attachment->getIsHUDAttachment())
                    for (const auto& attached:attachment->mAttachedObjects) if (attached) pending.push_back(attached.get());
            continue;
        }
        auto* mesh = dynamic_cast<LLVOVolume*>(object);
        if (!mesh || !mesh->mDrawable || mesh->isHUDAttachment() ||
            !mesh->getVolume() || (mesh->isMesh() && !mesh->getVolume()->isMeshAssetLoaded()))
        { ++scene->skipped; continue; }
        if (world && mesh->getAvatar() && scene->included_avatars.count(mesh->getAvatar()->getID()) == 0)
        { ++scene->skipped; continue; }
        // Objects hidden from the Develop menu (what avatars wear stays with them).
        if (world && !mesh->isAttachment() && !(shownTypes() & SHOW_OBJECTS)) { ++scene->skipped; continue; }
        const auto scale = mesh->getScale();
        for (S32 axis = 0; axis < 3; ++axis)
            if (!std::isfinite(scale.mV[axis]) || std::abs(scale.mV[axis]) < 1e-7f)
                throw std::runtime_error("An object has an invalid scale. Capture a different selection.");
        const auto before = scene->vertices.size();
        const auto* volume = mesh->getVolume();
        const F32 distance = world ? (mesh->getPositionAgent() - LLViewerCamera::getInstance()->getOrigin()).length() : 0.f;
        const auto palette = volumePalette(*scene, *mesh);
        if (mesh->isRiggedMesh() && palette.count == 0) { ++scene->skipped; continue; }
        scene->detail.emplace_back(mesh->getID(), volumePoints(*volume));
        for (S32 face = 0; face < volume->getNumVolumeFaces(); ++face)
        {
            const auto& geometry = volume->getVolumeFace(face);
            const auto* entry = mesh->getTE(face);
            if (!entry || geometry.mNumVertices <= 0 || geometry.mNumIndices <= 0 ||
                !geometry.mPositions || !geometry.mIndices) { ++scene->skipped; continue; }
            const auto color = entry->getColor();
            auto* gltf = dynamic_cast<LLFetchedGLTFMaterial*>(entry->getGLTFRenderMaterial());
            if (!gltf && color.mV[3] < .001f)
            { ++scene->skipped; continue; }
            // A world capture holds what the card has room for (see
            // worldVertexBudget), less room for the ground and water.
            if (geometry.mNumIndices % 3 != 0 ||
                scene->vertices.size() + static_cast<std::size_t>(geometry.mNumVertices) > (world ? most_points - 2500u : std::size_t(AELO_RENDERER_MAX_VERTICES)) ||
                scene->indices.size() + static_cast<std::size_t>(geometry.mNumIndices) > (world ? most_corners - 13900u : std::size_t(AELO_RENDERER_MAX_INDICES)))
            { scene->truncated = true; ++scene->skipped; continue; }
            if (scene->draws.size() >= AELO_RENDERER_MAX_DRAWS)
            { scene->truncated = true; ++scene->skipped; continue; }
            // Bakes on Mesh faces name a placeholder; the viewer draws the wearer's
            // baked skin in its place, so the preview does the same.
            LLViewerTexture* face_image = mesh->getTEImage(U8(face));
            const bool baked = LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::isBakedImageId(entry->getID());
            if (baked) face_image = mesh->getBakedTextureForMagicId(entry->getID());
            // Web media playing on the face shows its current picture.
            if (entry->hasMedia() && face < mesh->mDrawable->getNumFaces())
                if (const LLFace* shown = mesh->mDrawable->getFace(face))
                    if (LLViewerTexture* playing = shown->getTexture(); playing && playing->getType() == LLViewerTexture::MEDIA_TEXTURE)
                    { face_image = playing; scene->has_media = true; }
            const U32 edge = textureEdge(*scene, distance);
            // Bumps, shine and glow only matter up close; far surfaces keep
            // their texture slots for colour.
            const bool detail = !world || distance < 20.f;
            const auto fetched = [&](LLViewerTexture* image)
            { return surfaceTexture(*scene, image, textures, edge); };
            LLVector4a scale_vector;
            scale_vector.load3(scale.mV);
            AeloRenderDraw draw = aelo_renderer_draw(static_cast<U32>(scene->indices.size()), U32(geometry.mNumIndices), AELO_RENDERER_NO_TEXTURE, 0);
            LLColor4 face_color = color;
            // Where the base texture sits; normal and shine maps get their own
            // placement measured from it. Planar faces project their position.
            UvPlace place;
            bool planar = false;
            if (gltf)
            {
                // PBR: base colour, normal, occlusion-roughness-metal and glow maps.
                draw.flags = AELO_RENDERER_PBR;
                draw.texture_index = fetched(gltf->mBaseColorTexture.get());
                if (detail)
                {
                    draw.normal_texture = fetched(gltf->mNormalTexture.get());
                    draw.specular_texture = fetched(gltf->mMetallicRoughnessTexture.get());
                    draw.emissive_texture = fetched(gltf->mEmissiveTexture.get());
                }
                draw.surface[0] = llclamp(gltf->mMetallicFactor, 0.f, 1.f);
                draw.surface[1] = llclamp(gltf->mRoughnessFactor, 0.f, 1.f);
                for (S32 i = 0; i < 3; ++i)
                {
                    draw.emissive[i] = llclamp(gltf->mEmissiveColor.mV[i], 0.f, 16.f);
                    face_color.mV[i] = std::pow(llclamp(gltf->mBaseColor.mV[i], 0.f, 1.f), 1.f / 2.2f);
                }
                face_color.mV[3] = llclamp(gltf->mBaseColor.mV[3], 0.f, 1.f);
                if (gltf->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_OPAQUE) draw.flags |= AELO_RENDERER_OPAQUE;
                else if (gltf->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_BLEND) draw.flags |= AELO_RENDERER_ALPHA_BLEND;
                else { draw.flags |= AELO_RENDERER_ALPHA_MASK; draw.surface[3] = llclamp(gltf->mAlphaCutoff, .001f, 1.f); }
                place = gltfPlace(gltf->mTextureTransform[LLGLTFMaterial::GLTF_TEXTURE_INFO_BASE_COLOR]);
                storeDetailPlace(draw.detail_uv, place, gltfPlace(gltf->mTextureTransform[LLGLTFMaterial::GLTF_TEXTURE_INFO_NORMAL]));
                storeDetailPlace(draw.detail_uv + 6, place, gltfPlace(gltf->mTextureTransform[LLGLTFMaterial::GLTF_TEXTURE_INFO_METALLIC_ROUGHNESS]));
                storeDetailPlace(draw.detail_uv + 12, place, gltfPlace(gltf->mTextureTransform[LLGLTFMaterial::GLTF_TEXTURE_INFO_EMISSIVE]));
            }
            else
            {
                draw.texture_index = fetched(face_image);
                if (entry->getFullbright()) draw.flags |= AELO_RENDERER_FULLBRIGHT;
                place = legacyPlace(entry->getRotation(), entry->getScaleS(), entry->getScaleT(), entry->getOffsetS(), entry->getOffsetT());
                planar = entry->getTexGen() == LLTextureEntry::TEX_GEN_PLANAR;
                // Texture animation plays in Rust on the face's raw UVs, so
                // the maps below are placed from those.
                const LLViewerTextureAnim* motion = mesh->mTextureAnimp;
                const bool animated = motion && (motion->mMode & LLTextureAnim::ON) && (motion->mFace < 0 || motion->mFace == face);
                const UvPlace detail_base = animated ? UvPlace() : place;
                // Legacy materials: normal and specular maps, shine and alpha mode.
                if (const LLMaterial* legacy = entry->getMaterialParams().get())
                {
                    if (detail && legacy->getNormalID().notNull()) draw.normal_texture = fetched(mesh->getTENormalMap(U8(face)));
                    if (detail && legacy->getSpecularID().notNull()) draw.specular_texture = fetched(mesh->getTESpecularMap(U8(face)));
                    // Normal and specular maps have their own repeats, offset and rotation.
                    storeDetailPlace(draw.detail_uv, detail_base, legacyPlace(legacy->getNormalRotation(),
                        legacy->getNormalRepeatX(), legacy->getNormalRepeatY(), legacy->getNormalOffsetX(), legacy->getNormalOffsetY()));
                    storeDetailPlace(draw.detail_uv + 6, detail_base, legacyPlace(legacy->getSpecularRotation(),
                        legacy->getSpecularRepeatX(), legacy->getSpecularRepeatY(), legacy->getSpecularOffsetX(), legacy->getSpecularOffsetY()));
                    const LLColor4U shine = legacy->getSpecularLightColor();
                    for (S32 i = 0; i < 3; ++i) draw.specular[i] = shine.mV[i] / 255.f;
                    draw.specular[3] = legacy->getSpecularLightExponent() / 255.f;
                    draw.surface[2] = legacy->getEnvironmentIntensity() / 255.f;
                    switch (legacy->getDiffuseAlphaMode())
                    {
                    case LLMaterial::DIFFUSE_ALPHA_MODE_NONE: draw.flags |= AELO_RENDERER_OPAQUE; break;
                    // Emissive mask: texture alpha marks the parts shown at full brightness.
                    case LLMaterial::DIFFUSE_ALPHA_MODE_EMISSIVE: draw.flags |= AELO_RENDERER_OPAQUE | AELO_RENDERER_EMISSIVE_MASK; break;
                    case LLMaterial::DIFFUSE_ALPHA_MODE_MASK:
                        draw.flags |= AELO_RENDERER_ALPHA_MASK;
                        draw.surface[3] = llmax(legacy->getAlphaMaskCutoff() / 255.f, .001f);
                        break;
                    case LLMaterial::DIFFUSE_ALPHA_MODE_BLEND: draw.flags |= AELO_RENDERER_ALPHA_BLEND; break;
                    default: break;
                    }
                }
                else if (const U8 shiny = entry->getShiny())
                {
                    // Old-style Shininess (low, medium, high): a white mirror
                    // sheen of the room around it, like glass and polished floors.
                    for (S32 i = 0; i < 3; ++i) draw.specular[i] = 1.f;
                    draw.specular[3] = .35f + .15f * F32(shiny);
                    draw.surface[2] = .25f * F32(shiny);
                }
                if (animated)
                {
                    const F32 values[12] = {F32(motion->mMode), F32(motion->mSizeX), F32(motion->mSizeY), motion->mStart,
                        motion->mLength, motion->mRate, entry->getRotation(), entry->getScaleS(), entry->getScaleT(),
                        entry->getOffsetS(), entry->getOffsetT(), 0.f};
                    for (S32 i = 0; i < 12; ++i) draw.animation[i] = std::isfinite(values[i]) ? llclamp(values[i], -60000.f, 60000.f) : 0.f;
                    place = UvPlace();
                }
            }
            // Second Life Glow: the surface bleeds soft light around itself.
            draw.emissive[3] = std::isfinite(entry->getGlow()) ? llclamp(entry->getGlow(), 0.f, 1.f) : 0.f;
            if (face_color.mV[3] < .001f) { ++scene->skipped; continue; }
            if (face_color.mV[3] < .999f) draw.flags |= AELO_RENDERER_ALPHA_BLEND;
            if (draw.flags & AELO_RENDERER_ALPHA_BLEND) draw.flags &= ~AELO_RENDERER_ALPHA_MASK;
            // Tag the draw, never the texture. The same image may also be
            // used by a wall, a projector, or a normal map. Leave native
            // invisible faces and the system avatar's alpha cuts alone.
            if (world && (baked || mesh->isAttachment()) && draw.texture_index != AELO_RENDERER_NO_TEXTURE)
            {
                const auto& base_image = scene->textures[draw.texture_index];
                const bool awaiting_id = baked && !gltf && base_image.id == IMG_DEFAULT &&
                    AeloMaterialize::waitingForBakeId(*mesh, entry->getID());
                if (awaiting_id || (!base_image.media && base_image.id != IMG_INVISIBLE && base_image.id != IMG_DEFAULT_AVATAR &&
                    base_image.id != IMG_DEFAULT && base_image.source && !base_image.source->isMissingAsset()))
                    draw.flags |= AELO_RENDERER_BAKE_PENDING;
            }
            scene->draws.push_back(draw);
            const U32 base = static_cast<U32>(scene->vertices.size());
            const std::size_t first_index = scene->indices.size();
            // An unchanged face from an earlier capture is copied, not re-read.
            const bool cacheable = palette.count == 0 && !mesh->isFlexible();
            FaceKey key;
            CachedFace* cached = nullptr;
            if (cacheable)
            {
                key.volume = volume; key.positions = geometry.mPositions;
                key.vertices = geometry.mNumVertices; key.indices = geometry.mNumIndices;
                const LLVector3 at = mesh->getRenderPosition();
                const LLQuaternion turn = mesh->getRenderRotation();
                for (S32 i = 0; i < 3; ++i) { key.place[i] = at.mV[i]; key.place[7 + i] = scale.mV[i]; }
                for (S32 i = 0; i < 4; ++i) { key.place[3 + i] = turn.mQ[i]; key.look[i] = face_color.mV[i]; }
                std::copy(place.m.begin(), place.m.end(), key.place.begin() + 10);
                key.place[16] = mesh->isVolumeGlobal() ? 1.f : 0.f;
                key.look[4] = planar ? 1.f : 0.f;
                key.sculpt = volume->getSculptLevel();
                // Up to 64 positions and indices spread over the face.
                U64 shape = 1469598103934665603ull;
                const auto mix = [&shape](U32 value) { shape = (shape ^ value) * 1099511628211ull; };
                const S32 step = std::max(1, geometry.mNumVertices / 64);
                for (S32 i = 0; i < geometry.mNumVertices; i += step)
                {
                    const F32* point = geometry.mPositions[i].getF32ptr();
                    for (S32 axis = 0; axis < 3; ++axis) { U32 bits; std::memcpy(&bits, point + axis, 4); mix(bits); }
                }
                const S32 index_step = std::max(1, geometry.mNumIndices / 64);
                for (S32 i = 0; i < geometry.mNumIndices; i += index_step) mix(geometry.mIndices[i]);
                key.shape = shape;
                cached = &faceCache().faces[{object->getID(), face}];
                if (cached->key == key && !cached->vertices.empty())
                {
                    scene->vertices.insert(scene->vertices.end(), cached->vertices.begin(), cached->vertices.end());
                    scene->influences.resize(scene->vertices.size());
                    for (const U32 index : cached->indices) scene->indices.push_back(base + index);
                    cached->used = faceCache().capture;
                    continue;
                }
            }
            // One badly made face is left out on its own; it never stops the capture.
            bool broken = false;
            for (S32 index = 0; index < geometry.mNumVertices && !broken; ++index)
            {
                auto position = mesh->volumePositionToAgent(LLVector3(geometry.mPositions[index].getF32ptr()));
                auto normal = geometry.mNormals ? mesh->volumeDirectionToAgent(LLVector3(geometry.mNormals[index].getF32ptr())) : LLVector3(0.f, 0.f, 1.f);
                AeloRenderInfluence influence{};
                if (palette.count)
                {
                    const auto point = palette.bind * glm::vec4(glm::make_vec3(geometry.mPositions[index].getF32ptr()), 1.f);
                    const auto direction = palette.normal * (geometry.mNormals ? glm::make_vec3(geometry.mNormals[index].getF32ptr()) : glm::vec3(0.f,0.f,1.f));
                    position = LLVector3(point.x,point.y,point.z); normal = LLVector3(direction.x,direction.y,direction.z);
                    influence = meshInfluence(geometry.mWeights ? geometry.mWeights[index].getF32ptr() : nullptr, palette.base, palette.count, mesh->isRiggedMesh());
                    if (!palette.sections.empty()) influence.joints[0] = palette.base + nearestSection(palette.sections, point);
                    if (palette.sway)
                    {
                        const auto held = AeloAccessoryMotion::swayOf(*mesh, LLVector3(point.x, point.y, point.z));
                        for (S32 k = 0; k < 4; ++k)
                        {
                            influence.joints[k] = palette.base + held.bones[k];
                            influence.weights[k] = held.weights[k];
                        }
                    }
                }
                normal.normalize();
                AeloRenderVertex vertex{};
                for (S32 axis = 0; axis < 3; ++axis)
                {
                    if (!std::isfinite(position.mV[axis]) || std::abs(position.mV[axis]) > 1000000.f || !std::isfinite(normal.mV[axis]))
                        broken = true;
                    vertex.position[axis] = position.mV[axis];
                    vertex.normal[axis] = normal.mV[axis];
                }
                std::copy_n(face_color.mV, 4, vertex.color);
                if (planar)
                {
                    // Planar mapping, as the viewer does it: the face's own position
                    // (scaled with the object) projected onto a plane facing its normal.
                    LLVector4a point = geometry.mPositions[index];
                    if (!mesh->isVolumeGlobal()) point.mul(scale_vector);
                    LLVector4a facing;
                    if (geometry.mNormals) facing = geometry.mNormals[index]; else facing.set(0.f, 0.f, 1.f);
                    F32 s = 0.f, t = 0.f;
                    planarCoordinates(facing, point, s, t);
                    place.apply(s, t, vertex.uv[0], vertex.uv[1]);
                }
                else if (geometry.mTexCoords)
                {
                    const auto uv = geometry.mTexCoords[index];
                    place.apply(uv.mV[0], uv.mV[1], vertex.uv[0], vertex.uv[1]);
                }
                if (!std::isfinite(vertex.uv[0]) || !std::isfinite(vertex.uv[1])) { vertex.uv[0] = vertex.uv[1] = 0.f; }
                scene->vertices.push_back(vertex);
                scene->influences.push_back(influence);
            }
            for (S32 index = 0; index < geometry.mNumIndices; ++index)
            {
                if (broken || geometry.mIndices[index] >= geometry.mNumVertices) { broken = true; break; }
                scene->indices.push_back(base + geometry.mIndices[index]);
            }
            if (broken)
            {
                scene->vertices.resize(base); scene->influences.resize(base);
                scene->indices.resize(first_index); scene->draws.pop_back();
                ++scene->skipped;
            }
            else if (cached)
            {
                auto& cache = faceCache();
                cache.vertices -= cached->vertices.size();
                cached->key = key;
                cached->vertices.assign(scene->vertices.begin() + base, scene->vertices.end());
                cached->indices.clear();
                for (std::size_t i = first_index; i < scene->indices.size(); ++i) cached->indices.push_back(scene->indices[i] - base);
                cached->used = cache.capture;
                cache.vertices += cached->vertices.size();
            }
        }
        if (scene->vertices.size() != before)
        {
            ++scene->objects;
            if (world && mesh->awaitingFirstDisplay()) scene->arrivals.push_back(mesh->getID());
        }
        // Lamps and fixtures light the room around them.
        if (world && mesh->getIsLight() && mesh->getLightRadius() > 0.f)
        {
            const auto at = mesh->getPositionAgent();
            const auto tone = mesh->getLightLinearColor();
            // Projectors shine down their own -Z axis, within their field of view.
            LLVector3 way(0.f, 0.f, 0.f), up(0.f, 0.f, 0.f);
            F32 cone = 0.f, ambiance = 0.f, picture = -1.f;
            if (mesh->isLightSpotlight())
            {
                way = LLVector3(0.f, 0.f, -1.f) * mesh->getRenderRotation();
                way.normalize();
                cone = llclamp(std::cos(llclamp(mesh->getSpotLightParams().mV[0], .01f, 3.f) * .5f), .01f, 1.f);
                // The picture it throws: its top along the projector's own Y axis.
                up = LLVector3(0.f, 1.f, 0.f) * mesh->getRenderRotation();
                up.normalize();
                ambiance = llclamp(mesh->getSpotLightParams().mV[2], 0.f, 1.f);
                if (LLViewerTexture* image = mesh->getLightTexture())
                    if (const U32 index = surfaceTexture(*scene, image, textures, 512u); index != AELO_RENDERER_NO_TEXTURE)
                        picture = F32(index);
            }
            scene->lights.push_back({distance, {at.mV[0], at.mV[1], at.mV[2], mesh->getLightRadius(),
                tone.mV[0], tone.mV[1], tone.mV[2], mesh->getLightFalloff(), way.mV[0], way.mV[1], way.mV[2], cone,
                up.mV[0], up.mV[1], up.mV[2], ambiance, picture}});
        }
    }
    return true;
}

// The middle of world captures, in agent coordinates. It stays put while the
// camera stays within 128 m of it, so a refreshed capture uses the same scene
// units as the one on show: the frames after a swap still line up with the
// earlier picture. (Centring each capture on the camera moved everything by
// however far the camera had come, and the smoothing broke for a frame each
// time a refresh came in while looking around.) Kept as a global position,
// so crossing into another region keeps it too.
LLVector3 worldCentre(const LLVector3& camera)
{
    static LLVector3d centre;
    static bool placed = false;
    const LLVector3d here = gAgent.getPosGlobalFromAgent(camera);
    if (!placed || dist_vec(here, centre) > 128.0)
    {
        centre = here;
        placed = true;
    }
    return gAgent.getPosAgentFromGlobal(centre);
}

// Terrain, placement in scene units and the last clean-up, once every object is in.
std::shared_ptr<Snapshot> finishCapture(CaptureWork& work)
{
    trimFaceCache();
    auto scene = work.scene;
    scene->object_ids.assign(work.seen.begin(), work.seen.end());
    scene->captured_from = LLViewerCamera::getInstance()->getOrigin();
    const bool world = work.world;
    if (world) appendTerrain(*scene, work.textures, work.ground);
    if (scene->indices.empty()) throw std::runtime_error("No supported loaded geometry was found. Try an avatar or nearby scene.");
    float low[3] = {FLT_MAX, FLT_MAX, FLT_MAX}, high[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    // The world is framed around the camera, not by its bounds: measuring
    // every posed point of a whole region would stall the viewer for nothing.
    for (std::size_t i = 0; !world && i < scene->vertices.size(); ++i)
    {
        const auto point = skinnedPosition(*scene, i);
        for (S32 axis = 0; axis < 3; ++axis)
        { low[axis] = std::min(low[axis], point[axis]); high[axis] = std::max(high[axis], point[axis]); }
    }
    float center[3]; float radius_squared = 0.f;
    for (S32 axis = 0; axis < 3; ++axis)
    { center[axis] = (low[axis] + high[axis]) * .5f; const auto half = (high[axis] - low[axis]) * .5f; radius_squared += half * half; }
    const float radius = world ? 32.f : std::max(std::sqrt(radius_squared), .001f);
    if (world) std::copy_n(worldCentre(LLViewerCamera::getInstance()->getOrigin()).mV,3,center);
    scene->normalization = glm::scale(glm::mat4(1.f),glm::vec3(1.f/radius)) * glm::translate(glm::mat4(1.f),-glm::make_vec3(center));
    for (std::size_t i = 0; i < scene->vertices.size(); ++i)
        if (std::all_of(std::begin(scene->influences[i].weights),std::end(scene->influences[i].weights),[](F32 v) { return v == 0.f; }))
            for (S32 axis = 0; axis < 3; ++axis) scene->vertices[i].position[axis] = (scene->vertices[i].position[axis] - center[axis]) / radius;
    for (auto& bone : scene->bones) storeBone(bone,scene->normalization * glm::make_mat4(bone.transform));
    // Last guard before Rust: colours and texture coordinates from content can
    // hold stray values. Settle them here so one odd surface can't fail the scene.
    for (auto& vertex : scene->vertices)
    {
        for (auto& channel : vertex.color) channel = std::isfinite(channel) ? llclamp(channel, 0.f, 1.f) : 1.f;
        for (auto& coordinate : vertex.uv) coordinate = std::isfinite(coordinate) ? llclamp(coordinate, -100000.f, 100000.f) : 0.f;
        if (!std::all_of(std::begin(vertex.normal), std::end(vertex.normal), [](F32 v) { return std::isfinite(v); }))
        { vertex.normal[0] = 0.f; vertex.normal[1] = 0.f; vertex.normal[2] = 1.f; }
    }
    if (world) captureParticlePictures(*scene, work.textures);
    if (world) captureEnvironment(*scene);
    captureTone(scene->environment);
    return scene;
}

std::shared_ptr<Snapshot> captureObjects(const std::vector<LLViewerObject*>& objects, bool world = false)
{
    auto work = beginCapture(objects, world);
    captureSome(work, std::chrono::steady_clock::time_point::max());
    return finishCapture(work);
}

std::shared_ptr<Snapshot> captureSelection()
{
    auto selection = LLSelectMgr::getInstance()->getSelection();
    std::vector<LLViewerObject*> pending;
    if (selection) for (auto it = selection->begin(); it != selection->end(); ++it)
        if (auto* object = (*it)->getObject()) pending.push_back(object);
    if (pending.empty()) throw std::runtime_error("Select objects or choose Capture avatar / Capture world.");
    return captureObjects(pending);
}

// Metres captured all around the camera, whichever way it faces.
constexpr F32 WORLD_AROUND = 24.f;
// all_around (the main view): everything within draw distance, whichever
// way the camera faces, so turning never shows gaps.
CaptureWork beginWorld(bool all_around = false)
{
    const auto* view = LLViewerCamera::getInstance();
    const auto camera = view->getOrigin();
    std::vector<LLViewerObject*> objects;
    const S32 count = std::min(gObjectList.getNumObjects(), 65536);
    for (S32 i = 0; i < count; ++i)
    {
        auto* object = gObjectList.getObject(i);
        // Attachments come in with their avatar, so they are never counted twice.
        if (!object || object->isDead() || object->isHUDAttachment() || object->isAttachment()) continue;
        const F32 reach = object->isAvatar() ? 2.f : object->getScale().length() * .5f;
        const F32 away = (object->getPositionAgent() - camera).length();
        // Out to the viewer's draw distance (the scene reaches 512 m).
        if (away > reach + llclamp(view->getFar(), 96.f, 512.f)) continue;
        // Everything within reach all around, so turning or walking in the
        // live preview still shows the room. Further out, only what the camera
        // faces: objects behind it or too small to cover a pixel eat the budget.
        const bool own = isAgentAvatarValid() && object == gAgentAvatarp.get();
        const bool around = away < WORLD_AROUND + reach;
        if (!own && !around && !all_around && !view->sphereInFrustum(object->getPositionAgent(), reach + .5f)) continue;
        if (!own && away > 8.f && reach / away < .003f) continue;
        objects.push_back(object);
    }
    // Capture the nearest surfaces first, so the room around you fills the budget
    // before distant avatars do. Your own avatar always comes first. Objects are
    // popped from the back, so the nearest go last in the list.
    const auto gap = [&](const LLViewerObject* object) {
        if (isAgentAvatarValid() && object == gAgentAvatarp.get()) return -1.f;
        const F32 reach = object->isAvatar() ? 1.f : object->getScale().length() * .5f;
        return std::max(0.f, (object->getPositionAgent() - camera).length() - reach);
    };
    std::stable_sort(objects.begin(),objects.end(),[&](const auto* a,const auto* b) { return gap(a) > gap(b); });
    auto work = beginCapture(objects, true);
    if (all_around) work.ground = llclamp(view->getFar(), 96.f, 512.f);
    work.scene->truncated = gObjectList.getNumObjects() > count;
    return work;
}

std::shared_ptr<Snapshot> captureWorld()
{
    auto work = beginWorld();
    captureSome(work, std::chrono::steady_clock::time_point::max());
    return finishCapture(work);
}

// A fingerprint of what the captured avatars wear: their skin and baked
// textures, shape sliders, every attachment, and whether each attachment's
// mesh has loaded.
// It changes when someone changes outfit, so Live can pick that up.
std::size_t outfitSignature(const Snapshot& scene, bool captured = false)
{
    std::size_t hash = 1469598103934665603ull;
    const auto mix = [&hash](std::size_t value) { hash = (hash ^ value) * 1099511628211ull; };
    for (const auto& id : scene.included_avatars)
    {
        auto* avatar = dynamic_cast<LLVOAvatar*>(gObjectList.findObject(id));
        if (!avatar || avatar->isDead()) { mix(0); continue; }
        // Crossing the avatar complexity limit, either way.
        mix(avatar->isVisuallyMuted() ? 2 : 1);
        // Keep the captured choice if the wearer switched gems or removed
        // the sample while this capture was waiting for its textures.
        if (avatar->isSelf())
        {
            const int gem = captured ? scene.sample_gem : AeloAccessoryMotion::sampleGem();
            mix(static_cast<std::size_t>(gem + 1)); // hidden = 0, gems = 1..3
            mix(captured ? scene.motion : AeloAccessoryMotion::motionKey());
        }
        for (U8 te = 0; te < avatar->getNumTEs(); ++te)
            if (const auto* entry = avatar->getTE(te)) mix(std::hash<LLUUID>{}(entry->getID()));
        // Shape sliders (height, body fat, face...). Expressions and other
        // animated values are left out, or Live would recapture nonstop.
        for (auto* param = avatar->getFirstVisualParam(); param; param = avatar->getNextVisualParam())
            if (param->getGroup() == VISUAL_PARAM_GROUP_TWEAKABLE)
                mix(std::size_t(S64(param->getID())) * 31 + std::size_t(S64(std::llround(param->getWeight() * 100.f))));
        for (const auto& [point, attachment] : avatar->mAttachmentPoints)
        {
            if (!attachment || attachment->getIsHUDAttachment()) continue;
            for (const auto& attached : attachment->mAttachedObjects)
            {
                if (!attached) continue;
                std::vector<LLViewerObject*> parts{attached.get()};
                for (const auto& child : attached->getChildren()) parts.push_back(child.get());
                for (const auto* part : parts)
                {
                    if (!part) continue;
                    mix(std::hash<LLUUID>{}(part->getID()));
                    const auto* volume = part->getVolumeConst();
                    mix(volume && volume->isMeshAssetLoaded() ? 2 : 1);
                }
            }
        }
    }
    return hash;
}

// A fingerprint of the captured objects that hold still: where they are, their
// size and turn, and each face's texture and colour. It changes when an object
// is moved, resized, retextured, recoloured or deleted. Objects on the move or
// spinning are left out until they settle, and avatars and attachments are
// covered by outfitSignature and live poses.
std::size_t placeSignature(const Snapshot& scene)
{
    std::size_t hash = 1469598103934665603ull;
    const auto mix = [&hash](std::size_t value) { hash = (hash ^ value) * 1099511628211ull; };
    const auto mix_number = [&mix](F64 value, F64 step) { mix(std::size_t(S64(std::llround(value / step)))); };
    // Hiding or showing avatars, objects, ground or water (Develop menu).
    mix(shownTypes());
    for (const auto& id : scene.object_ids)
    {
        auto* object = gObjectList.findObject(id);
        if (!object || object->isDead()) { mix(0); continue; }
        if (object->isAvatar() || object->isAttachment()) continue;
        if (!object->getVelocity().isExactlyZero() || !object->getAngularVelocity().isExactlyZero()) continue;
        // Objects that follow themselves every frame (doors, lifts) may
        // move freely; only their look counts here.
        if (!scene.followed.count(id))
        {
            const LLVector3d place = object->getPositionGlobal();
            for (S32 axis = 0; axis < 3; ++axis) mix_number(place.mdV[axis], .01);
            const LLVector3 scale = object->getScale();
            for (S32 axis = 0; axis < 3; ++axis) mix_number(scale.mV[axis], .001);
            const LLQuaternion turn = object->getRotation();
            for (S32 axis = 0; axis < 4; ++axis) mix_number(turn.mQ[axis], .001);
        }
        for (U8 te = 0; te < object->getNumTEs(); ++te)
            if (const auto* entry = object->getTE(te))
            {
                mix(std::hash<LLUUID>{}(entry->getID()));
                for (S32 channel = 0; channel < 4; ++channel) mix_number(entry->getColor().mV[channel], .004);
            }
    }
    return hash;
}

std::size_t placeSignature(const Snapshot& scene);
void rememberLook(Snapshot& scene);

// How many points a model has in all its faces: more at a finer detail level.
U32 volumePoints(const LLVolume& volume)
{
    U32 points = 0;
    for (S32 face = 0; face < volume.getNumVolumeFaces(); ++face)
        points += U32(std::max(volume.getVolumeFace(face).mNumVertices, 0));
    return points;
}

// Whether the viewer now holds a clearly finer model of something captured
// coarser (you came closer, or its full model finished loading).
bool finerDetail(const Snapshot& scene)
{
    for (const auto& [id, captured] : scene.detail)
    {
        const auto* mesh = dynamic_cast<const LLVOVolume*>(gObjectList.findObject(id));
        if (!mesh || mesh->isDead()) continue;
        const auto* volume = mesh->getVolumeConst();
        if (!volume || (mesh->isMesh() && !volume->isMeshAssetLoaded())) continue;
        if (volumePoints(*volume) > captured + captured / 4 + 64) return true;
    }
    return false;
}

// A scene that keeps itself up to date: the preview's Live mode and the main
// view both use it. New captures load in the background while the current
// one stays on show.
struct LiveScene
{
    U64 revision = 0;
    std::shared_ptr<Snapshot> scene;
    bool waiting = false; // a first capture's textures are loading
    std::shared_ptr<Snapshot> next;
    std::chrono::steady_clock::time_point next_deadline, captured_time;
    LLVector3 captured_at, captured_facing;
    S32 fills = 0; // quick follow-up captures for textures that were still loading
    S32 edit_wait = 2; // seconds between captures for edits; doubles while things keep changing
    std::unique_ptr<CaptureWork> building; // a world refresh being collected, a little per frame
    S32 mode = -1; // last capture: 0 selection, 1 avatar, 2 world
    std::chrono::steady_clock::time_point outfit_checked;
    U32 check_turn = 0; // which of the three checks is next (see refreshLive)
    bool all_around = false; // capture everything within draw distance (main view)
    bool swaps_textures = false; // sharper textures swap into the scene on show (main view; see touchUp)
};

void rememberCapture(LiveScene& state)
{
    const auto* camera = LLViewerCamera::getInstance();
    state.captured_at = camera->getOrigin(); state.captured_facing = camera->getAtAxis();
    state.captured_time = std::chrono::steady_clock::now();
}

// While a world capture follows the camera, walking somewhere new or turning
// to face another way loads a fresh capture in the background. The old one
// stays on show until the new one's textures are in.
void refreshLive(LiveScene& state)
{
    const auto now = std::chrono::steady_clock::now();
    if (state.next)
    {
        // Its textures come in a few milliseconds' worth per frame; the
        // wait for ones still loading starts once all are asked for.
        if (state.next->unread_at < state.next->unread.size() || !state.next->reading.empty())
        {
            if (!continueTextureReads(state.next, now + std::chrono::milliseconds(state.scene ? 2 : 16))) return;
            // The first picture shows soon; textures still on their way come
            // in with the quick follow-up two seconds later.
            state.next_deadline = now + (state.scene ? std::chrono::milliseconds(2000) : std::chrono::milliseconds(750));
        }
        const bool ready = std::all_of(state.next->textures.begin(), state.next->textures.end(),
            [](const SurfaceTexture& texture) { return texture.resolved; });
        if (!ready && state.next->error.empty() && now < state.next_deadline) return;
        auto next = std::move(state.next);
        try
        {
            next->keep_missing = state.swaps_textures;
            sealTextures(*next);
            if (!next->error.empty() || next->indices.empty()) return;
            if (state.scene) stopTextureReads(*state.scene);
            state.scene = std::move(next);
            ++state.revision;
            // Shapes first: textures still loading come in with a quick follow-up.
            if (state.scene->missing_textures == 0 && state.scene->soft_textures == 0) state.fills = 0;
        }
        catch (const std::exception&) { stopTextureReads(*next); }
        return;
    }
    if (state.building)
    {
        // About 2 ms of collecting per frame keeps the main view smooth. The
        // first capture has nothing of Rust's on show yet (OpenGL still
        // draws the world), so it takes more and arrives sooner.
        try
        {
            const auto slice = std::chrono::milliseconds(state.scene ? 2 : 16);
            if (!captureSome(*state.building, now + slice)) return;
            auto candidate = finishCapture(*state.building);
            rememberLook(*candidate);
            state.building.reset();
            startTextureReads(candidate, state.scene.get());
            state.next = std::move(candidate);
            // New objects show after two seconds at most, even if some textures
            // are still on their way.
            state.next_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        }
        catch (const std::exception&) { state.building.reset(); } // nothing new to add; try again after the next move
        return;
    }
    if (!state.scene || state.waiting || now - state.captured_time < std::chrono::seconds(2)) return;
    // World captures follow the camera; avatar captures follow your outfit.
    const bool world = state.scene->world, avatar = state.mode == 1;
    if (!world && !avatar) return;
    // Outfit changes, object edits and finer models: each checked twice a
    // second. Every check walks the whole place, so they take turns; all in
    // one frame made that frame late.
    bool dressed = false, edited = false, finer = false;
    if (now - state.outfit_checked >= std::chrono::milliseconds(167))
    {
        state.outfit_checked = now;
        switch (state.check_turn++ % 3)
        {
        case 0:
            dressed = outfitSignature(*state.scene) != state.scene->outfit;
            break;
        case 1:
            edited = world && placeSignature(*state.scene) != state.scene->placement;
            if (edited) noteMovers(*state.scene);
            break;
        default:
            finer = finerDetail(*state.scene);
        }
    }
    const auto* camera = LLViewerCamera::getInstance();
    // An all-around capture only needs refreshing once its far edge comes near.
    const bool walked = world && (camera->getOrigin() - state.captured_at).length() > (state.all_around ? 32.f : 8.f);
    const bool turned = world && !state.all_around && camera->getAtAxis() * state.captured_facing < .6f; // about 50 degrees
    // Textures still loading: two quick follow-ups 2 s apart, then every 10 s
    // while any are missing, or every 20 s while some are only soft, for a
    // few minutes. Each one captures the whole place again, which in a busy
    // place costs the viewer and the graphics card a stutter.
    const bool missing = state.scene->missing_textures > 0;
    // The main view swaps textures in as they arrive instead; it captures
    // again only when one changes which parts of a surface are clear.
    const bool loading = state.swaps_textures ? state.scene->needs_fill : missing || state.scene->soft_textures > 0;
    const auto since = now - state.captured_time;
    // The main view: a texture whose clear parts changed is captured again
    // soon, however many captures came before (it happens once per texture);
    // textures still missing after 20 s get a capture that asks for them.
    const bool fill = state.swaps_textures
        ? (state.scene->needs_fill && since >= std::chrono::seconds(4)) || (missing && state.fills < 6 && since >= std::chrono::seconds(20))
        : loading && (state.fills < 2 || (state.fills < 20 && since >= std::chrono::seconds(missing ? 10 : 20)));
    // Signs that change colour or picture over and over (shops, clubs):
    // each change waits twice as long as the last, up to 30 s.
    if (edited && since < std::chrono::seconds(state.edit_wait)) edited = false;
    // Web media keeps changing: its faces get a fresh picture every ten seconds.
    const bool media = world && !state.swaps_textures && state.scene->has_media && now - state.captured_time >= std::chrono::seconds(10);
    // A particle shows a picture the scene has not taken in yet.
    const bool pictures = world && state.scene->new_pictures && now - state.captured_time >= std::chrono::seconds(4);
    if (!walked && !turned && !fill && !dressed && !edited && !media && !finer && !pictures)
    {
        // Calm for a while: edits are picked up quickly again.
        if (since >= std::chrono::seconds(30)) state.edit_wait = 2;
        return;
    }
    if (avatar && !isAgentAvatarValid()) return;
    state.edit_wait = edited ? std::min(state.edit_wait * 2, 30) : state.edit_wait;
    state.fills = walked || turned || dressed || edited || media || finer || pictures ? 0 : state.fills + 1;
    rememberCapture(state);
    state.building = std::make_unique<CaptureWork>(world ? beginWorld(state.all_around) : beginCapture({gAgentAvatarp.get()}, false));
}

// What one frame needs besides the scene; copied to the worker thread.
struct FrameInputs
{
    U64 revision = 0;
    F32 yaw = 0.f;
    std::vector<AeloRenderBone> bones;
    bool follow = false;
    std::array<F32, 10> view{}; // eye, target, up, vertical field of view
    AeloRenderEnvironment picture{};
    std::array<U32, 2> size{};
    AeloRenderEnvironment sky{};
    bool swap = false; // the scene was staged in the background: swap it in instead of uploading
    bool depth = false; // also send the depth, below the frame in the shared picture (main view)
    bool after_read = false; // OpenGL signalled that it read the last picture: Rust waits on the GPU
    std::vector<AeloRenderParticle> particles; // where the viewer has them now (main view)
    std::vector<AeloRenderRibbon> ribbons; // particle ribbons, the same way
    bool readback = false; // pixels back to the caller, never into the shared picture (photos)
    S32 frames = 1; // frames drawn in a row, so smoothing settles (photos)
};

// World frames' clip range in Rust units; the main view turns depth back into metres with it.
constexpr F32 WORLD_NEAR = .003125f, WORLD_FAR = 16.f;

// Draws one frame on a worker thread. Used by the preview and the main view.
void runFrame(const std::shared_ptr<Job>& job, const std::shared_ptr<Context>& context, const std::shared_ptr<Snapshot>& scene, const FrameInputs& in)
{
    const U64 revision = in.revision; const F32 yaw = in.yaw; const auto& bones = in.bones; const bool follow = in.follow;
    const auto& view = in.view; const auto& picture = in.picture; const auto& size = in.size; const auto& sky = in.sky;
    const auto began = std::chrono::steady_clock::now();
    try
    {
        // A submitted GPU call cannot be interrupted safely; cancellation
        // prevents subsequent work and the released window discards its result.
        const auto cancelled = [&] { return job->cancelled.load(std::memory_order_acquire); };
        if (cancelled()) { job->done.store(true, std::memory_order_release); return; }
        char error[2048]{};
        auto check = [&error](S32 result) { if (result != 0) throw std::runtime_error(error[0] ? error : "Rust renderer failed."); };
        if (aelo_renderer_abi_version() != AELO_RENDERER_ABI) throw std::runtime_error("Rust renderer ABI mismatch.");
        if (!context->handle)
        {
            check(aelo_renderer_create(0, &context->handle, error, sizeof(error)));
            gRustPacksTextures.store(aelo_renderer_compresses_textures(context->handle) == 1 ? 1 : 0, std::memory_order_relaxed);
        }
        if (cancelled()) { job->done.store(true, std::memory_order_release); return; }
        const bool fresh = context->uploaded != revision;
        if (fresh && in.swap)
        {
            // Built on another thread while earlier frames kept drawing.
            check(aelo_renderer_swap(context->handle, error, sizeof(error)));
            context->uploaded = revision;
        }
        else if (fresh)
        {
            std::vector<AeloRenderTexture> textures;
            for (const auto& texture : scene->textures)
                textures.push_back({texture.width, texture.height, texture.rgba->data(), texture.rgba->size()});
            AeloRenderScene input{static_cast<U32>(sizeof(AeloRenderScene)), AELO_RENDERER_ABI,
                scene->vertices.data(), scene->vertices.size(), scene->indices.data(), scene->indices.size(),
                textures.data(), textures.size(), scene->draws.data(), scene->draws.size()};
            check(aelo_renderer_upload(context->handle, &input, error, sizeof(error)));
            context->uploaded = revision;
        }
        if (cancelled()) { job->done.store(true, std::memory_order_release); return; }
        if (!bones.empty())
        {
            AeloRenderSkin skin{static_cast<U32>(sizeof(AeloRenderSkin)), AELO_RENDERER_ABI,
                fresh ? scene->influences.data() : nullptr, fresh ? scene->influences.size() : 0, bones.data(),bones.size()};
            check(aelo_renderer_set_skin(context->handle,&skin,error,sizeof(error)));
        }
        if (cancelled()) { job->done.store(true, std::memory_order_release); return; }
        auto environment = sky;
        std::copy_n(picture.quality,4,environment.quality); std::copy_n(picture.lighting,4,environment.lighting);
        std::copy_n(picture.finish,4,environment.finish);
        environment.options = picture.options;
        environment.parameters[0] = F32(std::fmod(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(),86400.0));
        check(aelo_renderer_set_environment(context->handle,&environment,error,sizeof(error)));
        check(aelo_renderer_set_particles(context->handle,in.particles.data(),in.particles.size(),error,sizeof(error)));
        check(aelo_renderer_set_ribbons(context->handle,in.ribbons.data(),in.ribbons.size(),error,sizeof(error)));
        if (cancelled()) { job->done.store(true, std::memory_order_release); return; }
        job->width = size[0]; job->height = size[1];
        // Share the picture with OpenGL when possible. The shared picture is a
        // power of two on each side and only grows, so resizing rarely remakes it.
        // The main view's picture is twice as tall: Rust puts the depth below the frame.
        const bool with_depth = in.depth && !context->depth_failed && size[1] * 2 <= AELO_RENDERER_MAX_EXTENT;
        const U32 rows = with_depth ? size[1] * 2 : size[1];
        if (!in.readback && context->try_share.load(std::memory_order_acquire) &&
            (context->share_size[0] < size[0] || context->share_size[1] < rows))
        {
            AeloRenderShare share{};
            share.struct_size = static_cast<U32>(sizeof(share)); share.abi_version = AELO_RENDERER_ABI;
            share.width = std::max(textureSide(size[0]), context->share_size[0]);
            share.height = std::max(textureSide(rows), context->share_size[1]);
            bool made = aelo_renderer_share(context->handle, &share, error, sizeof(error)) == 0;
            if (!made && with_depth)
            {
                // Too tall for this card: share without depth rather than not at all.
                context->depth_failed = true;
                error[0] = 0;
                share.height = std::max(textureSide(size[1]), context->share_size[1]);
                made = aelo_renderer_share(context->handle, &share, error, sizeof(error)) == 0;
            }
            if (made)
            {
                job->share = share; job->fresh_share = true;
                context->share_size = {share.width, share.height};
            }
            else
            {
                context->try_share.store(false, std::memory_order_release);
                job->share_note = error;
                error[0] = 0;
            }
        }
        job->shared = !in.readback && context->try_share.load(std::memory_order_acquire) &&
            context->share_size[0] >= size[0] && context->share_size[1] >= size[1];
        if (!job->shared) job->pixels.resize(std::size_t(size[0]) * size[1] * 4);
        AeloRenderFrame frame{};
        frame.struct_size = static_cast<U32>(sizeof(frame)); frame.abi_version = AELO_RENDERER_ABI;
        frame.width = size[0]; frame.height = size[1];
        // Straight into texture order: no scaling or flipping afterwards.
        frame.flags = job->shared ? AELO_RENDERER_TO_SHARE : AELO_RENDERER_BOTTOM_FIRST;
        // A new shared picture has its own semaphores: the old signal does not apply.
        if (job->shared && in.after_read && !job->fresh_share) frame.flags |= AELO_RENDERER_AFTER_READ;
        frame.eye[0] = std::cos(yaw) * 3.1f; frame.eye[1] = std::sin(yaw) * 3.1f; frame.eye[2] = 1.4f;
        frame.up[2] = 1.f; frame.fov_y_radians = .785398163f;
        frame.near_clip = .01f; frame.far_clip = 20.f;
        frame.background[0] = .075f; frame.background[1] = .085f; frame.background[2] = .11f; frame.background[3] = 1.f;
        if (scene->world)
        {
            std::copy_n(scene->eye.mV,3,frame.eye); std::copy_n(scene->target.mV,3,frame.target); std::copy_n(scene->up.mV,3,frame.up);
            frame.fov_y_radians = scene->fov; frame.near_clip = WORLD_NEAR; frame.far_clip = WORLD_FAR;
            if (follow)
            {
                std::copy_n(view.data(),3,frame.eye); std::copy_n(view.data()+3,3,frame.target);
                std::copy_n(view.data()+6,3,frame.up); frame.fov_y_radians = llclamp(view[9],.1f,3.f);
            }
        }
        if (!job->shared) { frame.rgba = job->pixels.data(); frame.rgba_capacity = job->pixels.size(); }
        const auto drawn = std::chrono::steady_clock::now();
        for (S32 drawn_frames = 0; drawn_frames < std::max(1, in.frames) && !cancelled(); ++drawn_frames)
            check(aelo_renderer_render(context->handle, &frame, error, sizeof(error)));
        job->milliseconds = std::chrono::duration<F32, std::milli>(std::chrono::steady_clock::now() - drawn).count();
        job->timed = aelo_renderer_gpu_times(context->handle, job->gpu.data(), job->gpu.size()) == 0;
        char name[256]{};
        if (aelo_renderer_adapter(context->handle, name, sizeof(name)) == 0) job->adapter = name;
    }
    catch (const std::exception& error) { job->error = error.what(); }
    catch (...) { job->error = "Rust renderer stopped. OpenGL remains active."; }
    job->whole_ms = std::chrono::duration<F32, std::milli>(std::chrono::steady_clock::now() - began).count();
    job->done.store(true, std::memory_order_release);
}

// Records what a fresh capture saw, so Live can tell when it has changed.
void rememberLook(Snapshot& scene)
{
    scene.outfit = outfitSignature(scene, true);
    if (!scene.world) return;
    scene.placement = placeSignature(scene);
    scene.places.clear();
    for (const auto& id : scene.object_ids)
    {
        const auto* object = gObjectList.findObject(id);
        if (!object || object->isDead() || object->isAvatar() || object->isAttachment() || scene.followed.count(id)) continue;
        if (!object->getVelocity().isExactlyZero() || !object->getAngularVelocity().isExactlyZero()) continue;
        scene.places.emplace(id, objectPlace(*object));
    }
}
#endif
}

struct LLFloaterAeloRenderPreview::State
#if AELO_RUST_RENDERER
    : LiveScene
#endif
{
    LLUUID session;
    F32 yaw = -.8f;
#if AELO_RUST_RENDERER
    std::shared_ptr<Context> context;
    std::shared_ptr<Job> job;
    std::chrono::steady_clock::time_point next_frame;
    std::chrono::steady_clock::time_point frame_started;
    std::chrono::steady_clock::time_point texture_deadline;
    LLPointer<LLViewerTexture> shown; // one texture, refreshed in place each frame
    std::array<U32, 2> shown_size{}; // the part of it the picture covers
    bool shown_shared = false; // the image box shows the shared picture
    std::string share_note; // why frames are copied instead of shared
#if LL_WINDOWS
    SharedPicture shared;
#endif
    std::array<U32, 2> size{}; // screen pixels of the last frame asked for
    std::array<F32, 12> picture{}; // picture options of the last frame drawn
#endif
};

LLFloaterAeloRenderPreview::LLFloaterAeloRenderPreview(const LLSD& key) : LLFloater(key), mState(std::make_unique<State>()) {}
LLFloaterAeloRenderPreview::~LLFloaterAeloRenderPreview()
{
    mPreferenceConnection.disconnect();
#if AELO_RUST_RENDERER
    if (mState->job) mState->job->cancelled.store(true, std::memory_order_release);
    if (mState->scene) stopTextureReads(*mState->scene);
    if (mState->next) stopTextureReads(*mState->next);
#endif
}
void LLFloaterAeloRenderPreview::status(const std::string& text) { getChild<LLTextBox>("status")->setText(text); }

bool LLFloaterAeloRenderPreview::postBuild()
{
    getChild<LLButton>("capture")->setClickedCallback([this](LLUICtrl*, const LLSD&) { capture(); });
    getChild<LLButton>("capture_avatar")->setClickedCallback([this](LLUICtrl*, const LLSD&) { capture(1); });
    getChild<LLButton>("capture_world")->setClickedCallback([this](LLUICtrl*, const LLSD&) { capture(2); });
    getChild<LLButton>("orbit_left")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mState->yaw -= .4f; render(); });
    getChild<LLButton>("orbit_right")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mState->yaw += .4f; render(); });
    getChild<LLButton>("release")->setClickedCallback([this](LLUICtrl*, const LLSD&) { release(); });
#if AELO_RUST_RENDERER
    getChild<LLComboBox>("look_preset")->setCommitCallback([](LLUICtrl* control, const LLSD&)
        { applyPicturePreset(control->getValue().asString()); });
#endif
    mState->session = gAgent.getSessionID();
    if (auto preference = gSavedSettings.getControl("AeloRustRendererEnabled"))
        mPreferenceConnection = preference->getSignal()->connect(
            [this](LLControlVariable*, const LLSD&, const LLSD&) { updateAvailability(); });
    updateAvailability();
    return true;
}

void LLFloaterAeloRenderPreview::updateAvailability()
{
    mEnabled = AeloRenderer::enabled();
    if (!mEnabled) release();
    getChild<LLButton>("capture")->setEnabled(mEnabled);
    getChild<LLButton>("capture_avatar")->setEnabled(mEnabled);
    getChild<LLButton>("capture_world")->setEnabled(mEnabled);
    getChild<LLCheckBoxCtrl>("live_pose")->setEnabled(mEnabled);
    getChild<LLButton>("orbit_left")->setEnabled(false);
    getChild<LLButton>("orbit_right")->setEnabled(false);
    status(!AeloRenderer::available() ? "Rust preview is not included in this build. The live world uses OpenGL." :
        mEnabled ? "Rust preview is on. Capture an avatar, selection or nearby world. The live world uses OpenGL." :
        "Rust preview is off. Turn it on in Preferences > Renderer, or use the renderer icon on the HUD.");
}

void LLFloaterAeloRenderPreview::capture(S32 mode)
{
#if AELO_RUST_RENDERER
    if (!AeloRenderer::enabled()) { updateAvailability(); return; }
    if (mState->job) return;
    try
    {
        std::shared_ptr<Snapshot> candidate;
        if (mode == 2) candidate = captureWorld();
        else if (mode == 1)
        {
            if (!isAgentAvatarValid()) throw std::runtime_error("Your avatar is still loading.");
            candidate = captureObjects({gAgentAvatarp.get()});
        }
        else candidate = captureSelection();
        rememberLook(*candidate);
        // A new capture starts a fresh renderer, so it finds its own brightness;
        // Live refreshes keep theirs and never re-focus.
        if (!mState->job) mState->context.reset();
        mState->mode = mode;
        if (mState->scene) stopTextureReads(*mState->scene);
        if (mState->next) { stopTextureReads(*mState->next); mState->next.reset(); }
        mState->building.reset();
        rememberCapture();
        mState->scene = std::move(candidate);
        ++mState->revision;
        getChild<LLIconCtrl>("rust_image")->setVisible(false);
        mState->waiting = true;
        mState->texture_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(12);
        startTextureReads(mState->scene);
        continueTextureReads(mState->scene, std::chrono::steady_clock::time_point::max());
        status("Loading textures through the viewer's asset pipeline...");
    }
    catch (const std::exception& error)
    {
        if (mState->waiting && mState->scene)
        { stopTextureReads(*mState->scene); mState->scene.reset(); }
        mState->waiting = false;
        status(error.what());
    }
#endif
    (void)mode;
}

void LLFloaterAeloRenderPreview::rememberCapture()
{
#if AELO_RUST_RENDERER
    ::rememberCapture(*mState);
#endif
}

// While Live follows the camera through a world capture, walking somewhere
// new or turning to face another way loads a fresh capture in the background.
// The old one stays on show until the new one's textures are in.
void LLFloaterAeloRenderPreview::refreshWorld()
{
#if AELO_RUST_RENDERER
    refreshLive(*mState);
#endif
}

std::array<U32, 2> LLFloaterAeloRenderPreview::previewSize() const
{
    // The box's size in real screen pixels, so one drawn pixel is one shown pixel.
    const LLRect bounds = getChild<LLView>("image_bounds")->getRect();
    const auto& scale = LLUI::getScaleFactor();
    const auto side = [](F32 pixels) { return llclamp(U32(std::lround(pixels)), PREVIEW_MIN, PREVIEW_MAX); };
    return {side(F32(bounds.getWidth()) * scale.mV[0]), side(F32(bounds.getHeight()) * scale.mV[1])};
}

void LLFloaterAeloRenderPreview::render()
{
#if AELO_RUST_RENDERER
    if (!AeloRenderer::enabled()) { updateAvailability(); return; }
    if (!mState->scene || mState->job || mState->waiting) return;
    if (!mState->context) mState->context = std::make_shared<Context>();
#if LL_WINDOWS
    // Rust may overwrite the shared picture only once OpenGL has drawn it.
    mState->shared.finishReading();
#endif
    auto job = std::make_shared<Job>();
    const auto context = mState->context;
    const auto scene = mState->scene;
    const auto bones = currentBones(*scene);
    const U64 revision = mState->revision;
    const F32 yaw = mState->yaw;
    // Live world previews follow the main camera, in the scene's own units.
    const bool follow = scene->world && getChild<LLCheckBoxCtrl>("live_pose")->get();
    std::array<F32, 10> view{};
    if (follow)
    {
        const auto* camera = LLViewerCamera::getInstance();
        const auto place = [&](const LLVector3& point) { return scene->normalization * glm::vec4(point.mV[0], point.mV[1], point.mV[2], 1.f); };
        const auto eye = place(camera->getOrigin()), target = place(camera->getOrigin() + camera->getAtAxis() * 10.f);
        view = {eye.x, eye.y, eye.z, target.x, target.y, target.z,
            camera->getUpAxis().mV[0], camera->getUpAxis().mV[1], camera->getUpAxis().mV[2], camera->getView()};
    }
    mState->frame_started = std::chrono::steady_clock::now();
    // Picture options are read for every frame, so the sliders apply at once.
    AeloRenderEnvironment picture{};
    pictureOptions(picture);
    std::copy_n(picture.quality,4,mState->picture.begin()); std::copy_n(picture.lighting,4,mState->picture.begin()+4);
    std::copy_n(picture.finish,4,mState->picture.begin()+8);
    const std::array<U32, 2> size = previewSize();
    mState->size = size;
    // Live previews read the main view's sky and look afresh for every frame.
    AeloRenderEnvironment sky = scene->environment;
    if (getChild<LLCheckBoxCtrl>("live_pose")->get())
    {
        if (scene->world) captureSky(sky);
        captureTone(sky);
    }
    if (!getChild<LLCheckBoxCtrl>("live_pose")->get()) status("Rendering the captured scene in Rust. The live world remains on OpenGL.");
    try
    {
        const auto worker = LL::WorkQueue::getInstance("General");
        if (!worker) { status("The preview worker is unavailable. Try again after sign-in."); return; }
        FrameInputs inputs;
        inputs.revision = revision; inputs.yaw = yaw; inputs.bones = bones; inputs.follow = follow;
        inputs.view = view; inputs.picture = picture; inputs.size = size; inputs.sky = sky;
        const bool posted = worker->tryPost([job, context, scene, inputs] { runFrame(job, context, scene, inputs); });
        if (posted) mState->job = std::move(job);
        else status("The preview worker is busy. Try capturing again in a moment.");
    }
    catch (const std::exception& error) { status(error.what()); }
#endif
}

void LLFloaterAeloRenderPreview::release()
{
#if AELO_RUST_RENDERER
    if (mState->job) mState->job->cancelled.store(true, std::memory_order_release);
    if (mState->scene) stopTextureReads(*mState->scene);
    if (mState->next) stopTextureReads(*mState->next);
#endif
    getChild<LLIconCtrl>("rust_image")->setImage(LLUIImagePtr());
    getChild<LLIconCtrl>("rust_image")->setVisible(false);
    mState = std::make_unique<State>();
    mState->session = gAgent.getSessionID();
    status("Preview released. OpenGL is active.");
}

void LLFloaterAeloRenderPreview::onClose(bool app_quitting)
{
    release();
    LLFloater::onClose(app_quitting);
}

void LLFloaterAeloRenderPreview::draw()
{
    if (mState->session != gAgent.getSessionID()) release();
    if (mEnabled != AeloRenderer::enabled()) updateAvailability();
#if AELO_RUST_RENDERER
    if (mState->waiting && mState->scene)
    {
        const bool ready = std::all_of(mState->scene->textures.begin(), mState->scene->textures.end(),
            [](const SurfaceTexture& texture) { return texture.resolved; });
        if (ready || !mState->scene->error.empty() || std::chrono::steady_clock::now() >= mState->texture_deadline)
        {
            mState->waiting = false;
            try
            {
                sealTextures(*mState->scene);
                if (mState->scene->error.empty()) render();
                else { status(mState->scene->error); mState->scene.reset(); }
            }
            catch (const std::exception& error)
            { stopTextureReads(*mState->scene); mState->scene.reset(); status(error.what()); }
        }
    }
    if (mState->job && mState->job->done.load(std::memory_order_acquire))
    {
        const auto job = std::move(mState->job);
        // Up to 30 frames a second, counted from when the frame was asked for.
        mState->next_frame = std::max(std::chrono::steady_clock::now(), mState->frame_started + std::chrono::milliseconds(33));
        if (!job->error.empty()) { status(job->error); mState->context.reset(); getChild<LLCheckBoxCtrl>("live_pose")->set(false); }
        else
        {
            const U32 width = job->width, height = job->height;
            if (!job->share_note.empty()) mState->share_note = job->share_note;
            LLPointer<LLViewerTexture> texture;
            std::string frame_note;
            bool redraw = false;
            if (job->shared)
            {
#if LL_WINDOWS
                // A new shared picture: OpenGL imports it once and keeps it.
                if (job->fresh_share)
                {
                    getChild<LLIconCtrl>("rust_image")->setImage(LLUIImagePtr());
                    mState->shown_shared = false;
                    job->fresh_share = false; // import closes the handles
                    std::string why;
                    if (!mState->shared.import(job->share, why))
                    {
                        mState->context->try_share.store(false, std::memory_order_release);
                        mState->share_note = why;
                    }
                }
                if (mState->shared.ready())
                {
                    mState->shared.frameDrawn();
                    texture = mState->shared.texture();
                    if (!mState->shown_shared || mState->shown_size != std::array<U32, 2>{width, height})
                    {
                        // Rust's top row is OpenGL's t = 0, so the picture is shown flipped.
                        LLPointer<LLUIImage> image = new LLUIImage("aelo-rust-preview", texture.get());
                        image->setClipRegion(LLRectf(0.f, 0.f, F32(width) / F32(texture->getFullWidth()), F32(height) / F32(texture->getFullHeight())));
                        getChild<LLIconCtrl>("rust_image")->setImage(image);
                        mState->shown_size = {width, height};
                        mState->shown_shared = true;
                    }
                }
#endif
                // Sharing failed: draw this frame again the copied way.
                if (!texture) { redraw = true; mState->size = {}; mState->next_frame = std::chrono::steady_clock::now(); }
            }
            else
            {
                if (mState->shown_shared) { mState->shown_size = {0, 0}; mState->shown_shared = false; }
                // The first frame makes the texture; later frames only refresh its pixels.
                // The frame fills the texture's lower-left corner; only that part is shown.
                texture = mState->shown;
                if (texture && texture->getGLTexture() && (texture->getFullWidth() < S32(width) || texture->getFullHeight() < S32(height)))
                    texture = nullptr; // the box grew past the texture: make a bigger one
                if (texture && texture->getGLTexture())
                {
                    texture->getGLTexture()->setSubImage(job->pixels.data(), S32(width), S32(height), 0, 0, S32(width), S32(height));
                    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
                }
                else
                {
                    const U32 side_x = textureSide(width), side_y = textureSide(height);
                    LLPointer<LLImageRaw> raw = new LLImageRaw(U16(side_x), U16(side_y), 4);
                    if (!raw->isBufferInvalid())
                    {
                        U8* data = raw->getData();
                        std::fill_n(data, std::size_t(side_x) * side_y * 4, U8(0));
                        for (U32 y = 0; y < height; ++y)
                            std::copy_n(job->pixels.data() + std::size_t(y) * width * 4, std::size_t(width) * 4, data + std::size_t(y) * side_x * 4);
                    }
                    texture = raw->isBufferInvalid() ? LLPointer<LLViewerTexture>() : LLViewerTextureManager::getLocalTexture(raw.get(), false);
                    if (texture && !texture->hasGLTexture()) texture = nullptr;
                    if (texture) texture->setAddressMode(LLTexUnit::TAM_CLAMP);
                    mState->shown = texture;
                    mState->shown_size = {0, 0};
                }
                if (texture && mState->shown_size != std::array<U32, 2>{width, height})
                {
                    LLPointer<LLUIImage> image = new LLUIImage("aelo-rust-preview", texture.get());
                    image->setClipRegion(LLRectf(0.f, F32(height) / F32(texture->getFullHeight()), F32(width) / F32(texture->getFullWidth()), 0.f));
                    getChild<LLIconCtrl>("rust_image")->setImage(image);
                    mState->shown_size = {width, height};
                }
                if (texture)
                {
                    // What Rust drew: the colour at the centre and how much of the frame differs
                    // from its corner, so a blank frame can be told apart from a display fault.
                    const auto pixel = [&](U32 x, U32 y) { const U8* p = job->pixels.data() + (std::size_t(y) * width + x) * 4; return std::array<U8,3>{p[0], p[1], p[2]}; };
                    const auto corner = pixel(0, height - 1), centre = pixel(width / 2, height / 2);
                    std::size_t varied = 0;
                    for (U32 y = 0; y < height; y += 4) for (U32 x = 0; x < width; x += 4) varied += pixel(x, y) != corner;
                    const auto rgb = [](const std::array<U8,3>& c) { return std::to_string(c[0]) + "," + std::to_string(c[1]) + "," + std::to_string(c[2]); };
                    frame_note = " Frame: centre " + rgb(centre) + ", corner " + rgb(corner) + ", " +
                        std::to_string(varied * 100 / (((width + 3) / 4) * ((height + 3) / 4))) + "% drawn.";
                }
            }
            if (texture)
            {
                getChild<LLIconCtrl>("rust_image")->setVisible(true);
                const std::string share_note = mState->share_note.empty() ? std::string() : " Copied: " + mState->share_note + ".";
                const auto see_through = std::count_if(mState->scene->draws.begin(), mState->scene->draws.end(),
                    [](const AeloRenderDraw& draw) { return (draw.flags & AELO_RENDERER_ALPHA_BLEND) != 0; });
                const auto glowing = std::count_if(mState->scene->draws.begin(), mState->scene->draws.end(),
                    [](const AeloRenderDraw& draw) { return draw.emissive[3] > 0.f; });
                const S32 speed = S32(job->milliseconds + .5f);
                status(job->adapter + " | " + std::to_string(width) + "x" + std::to_string(height) + " | Frame " + std::to_string(speed) + " ms" +
                    (speed > 0 ? " (" + std::to_string(std::min(999, 1000 / speed)) + " fps)" : std::string()) + " | " +
                    std::to_string(mState->scene->objects) + " objects, " +
                    std::to_string(mState->scene->indices.size() / 3) + " triangles, " + std::to_string(mState->scene->bones.size()) + " bones, " +
                    std::to_string(mState->scene->textures.size()) + " textures. Missing textures: " + std::to_string(mState->scene->missing_textures) +
                    ". See-through: " + std::to_string(see_through) + ", glowing: " + std::to_string(glowing) +
                    ". Skipped: " + std::to_string(mState->scene->skipped) + (mState->scene->truncated ? ". Budget reached." : ".") + frame_note + (job->shared ? " Shared with OpenGL, no copy." : share_note) +
                    (mState->next ? " Adding nearby objects..." : ""));
            }
            else if (!redraw) status("Could not display the Rust preview image.");
        }
    }
    const bool busy = bool(mState->job) || mState->waiting;
    getChild<LLButton>("capture")->setEnabled(mEnabled && !busy);
    getChild<LLButton>("capture_avatar")->setEnabled(mEnabled && !busy);
    getChild<LLButton>("capture_world")->setEnabled(mEnabled && !busy);
    getChild<LLCheckBoxCtrl>("live_pose")->setEnabled(mEnabled && bool(mState->scene) && (!mState->scene->bones.empty() || mState->scene->world));
    const bool can_orbit = mEnabled && bool(mState->scene) && !mState->scene->world && !busy;
    if (mEnabled && mState->scene && getChild<LLCheckBoxCtrl>("live_pose")->get() && !isMinimized()) refreshWorld();
    if (mEnabled && !busy && mState->scene && getChild<LLCheckBoxCtrl>("live_pose")->get() &&
        std::chrono::steady_clock::now()>=mState->next_frame && !isMinimized()) render();
    else if (mEnabled && !busy && mState->scene && !isMinimized())
    {
        // A still preview redraws when a picture option changes.
        AeloRenderEnvironment picture{};
        pictureOptions(picture);
        std::array<F32, 12> now{};
        std::copy_n(picture.quality,4,now.begin()); std::copy_n(picture.lighting,4,now.begin()+4); std::copy_n(picture.finish,4,now.begin()+8);
        if (now != mState->picture || previewSize() != mState->size) render();
    }
#else
    const bool can_orbit = false;
#endif
    getChild<LLButton>("orbit_left")->setEnabled(can_orbit);
    getChild<LLButton>("orbit_right")->setEnabled(can_orbit);
    // The picture fills its box; it is drawn at the box's own shape and size.
    getChild<LLIconCtrl>("rust_image")->setShape(getChild<LLView>("image_bounds")->getRect());
    LLFloater::draw();
#if AELO_RUST_RENDERER && LL_WINDOWS
    if (mState->shown_shared) mState->shared.markRead();
#endif
}

// ---------------------------------------------------------------------------
// The main view. The same engine as the preview, without its window: a live
// world scene that follows the camera, drawn at the world view's own size and
// shown in place of OpenGL's world. Any failure hands the world back to OpenGL.
namespace
{
#if AELO_RUST_RENDERER
struct MainViewState : LiveScene
{
    LLUUID session;
    std::shared_ptr<Context> context;
    std::shared_ptr<Job> job;
#if LL_WINDOWS
    SharedPicture shared;
#endif
    LLPointer<LLViewerTexture> copied; // the copy path's texture, refreshed in place
    LLPointer<LLViewerTexture> shown; // what draw() puts on screen; null hands the world to OpenGL
    LLRectf uv; // the part of shown that holds the frame
    bool shown_shared = false;
    LLVector3 scene_at; // where the scene on show was captured
    LLVector3 shown_at; // where the scene of the frame being drawn was captured
    F32 posted_scale = 1.f, shown_scale = 1.f; // Rust units per metre: frame being drawn, frame on show
    std::array<U32, 2> frame_size{}; // the shown frame's size inside the shared picture
    bool unsignalled = false; // the frame on show has not yet told Rust it was read
    // Automatic picture size: a share of the chosen render scale that drops
    // when Rust falls behind the target frame rate and climbs back after.
    F32 auto_scale = 1.f;
    F32 average_ms = 0.f; // time between Rust frames on show, smoothed
    F32 render_ms = 0.f; // time Rust's own thread spends handing a frame over, smoothed
    std::array<F32, 7> gpu{}; // the graphics card's time, as Job::gpu
    bool timed = false;
    AeloRenderPacing::Pacer pacer; // how long to wait for the next picture
    // What the log says about smoothness, every 20 seconds (see logSpeed).
    std::chrono::steady_clock::time_point log_started, last_drawn;
    S32 frames_drawn = 0, frames_repeated = 0, frames_slow = 0;
    F32 slowest_ms = 0.f, viewer_ms = 0.f, waited_ms = 0.f;
    bool fresh_picture = false; // a new picture went on show since the last draw
    std::chrono::steady_clock::time_point last_shown, scale_changed;
    F32 before_step_ms = 0.f; // frame time just before the last step down; 0 once judged
    F32 before_step_scale = 1.f; // the share before that step, to go back to
    std::chrono::steady_clock::time_point no_help_until; // a smaller picture did not help: leave it
    S32 no_help_seconds = 30; // how long, doubling each time it does not help again
    // Since when Rust has been steadily behind or ahead; a moment of either
    // (a texture loading, a quiet sky) never changes the size.
    std::chrono::steady_clock::time_point behind_since, ahead_since;
    S32 failures = 0;
    std::chrono::steady_clock::time_point retry_after;
    bool context_ready = false; // a frame finished on this context, so Rust holds a scene
    // The scene Rust has on show; refreshes load beside it and swap in.
    std::shared_ptr<Snapshot> drawing;
    U64 drawing_revision = 0;
    U64 presented_revision = 0;
    std::shared_ptr<Job> stage_job; // a refresh loading in the background
    std::shared_ptr<Snapshot> stage_scene;
    U64 stage_revision = 0;
    std::shared_ptr<Context> stage_context;
    std::shared_ptr<Snapshot> staged; // loaded and waiting for the next frame
    U64 staged_revision = 0;
    bool uploading = false; // a frame is loading the scene whole: its textures stay as they are
    // Touch-ups (see touchUp): sharper copies being read for the scene on
    // show, the slot each belongs to, and those read and waiting for a frame.
    std::shared_ptr<Snapshot> touch_reads;
    std::vector<U32> touch_slots;
    std::vector<TouchUp> touch_ups;
    const Snapshot* touch_ups_of = nullptr;
    std::shared_ptr<Job> touch_job; // touch-ups going to Rust on their own thread
    std::vector<std::shared_ptr<const std::vector<U8>>> touch_taken; // pixels of each touch read already sent
    std::chrono::steady_clock::time_point touch_started;
    const Snapshot* touch_round_of = nullptr; // the scene a touch round reads for
    std::chrono::steady_clock::time_point touch_checked, media_checked;
};

// Rust work running on the main view's own threads. At exit the viewer waits
// a moment for it, so nothing is still drawing while the program closes.
std::atomic<int> gMainViewBusy{0};
struct MainViewExitWait
{
    ~MainViewExitWait()
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (gMainViewBusy.load(std::memory_order_acquire) > 0 && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
};
struct MainViewWork
{
    MainViewWork() { static MainViewExitWait waits_at_exit; gMainViewBusy.fetch_add(1, std::memory_order_acq_rel); }
    ~MainViewWork() { gMainViewBusy.fetch_sub(1, std::memory_order_acq_rel); }
};

// The main view's own frame thread. The viewer's shared worker can be a
// single thread busy with other jobs; frames queued behind them would arrive
// late. One frame is in flight at a time, so this holds at most one job.
class FrameThread
{
public:
    bool post(std::function<void()> work)
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (!mStarted)
        {
            try { std::thread([this] { run(); }).detach(); }
            catch (const std::system_error&) { return false; }
            mStarted = true;
        }
        mNext = std::move(work);
        mWake.notify_one();
        return true;
    }
    // Waits until nothing is running or queued, or until the given time.
    void settle(std::chrono::steady_clock::time_point until)
    {
        std::unique_lock<std::mutex> lock(mMutex);
        mSettled.wait_until(lock, until, [this] { return !mBusy && !mNext; });
    }
private:
    void run()
    {
        for (;;)
        {
            std::function<void()> work;
            {
                std::unique_lock<std::mutex> lock(mMutex);
                mWake.wait(lock, [this] { return bool(mNext); });
                work = std::move(mNext);
                mNext = nullptr;
                mBusy = true;
            }
            {
                MainViewWork busy;
                work();
            }
            {
                std::lock_guard<std::mutex> lock(mMutex);
                mBusy = false;
            }
            mSettled.notify_all();
        }
    }
    std::mutex mMutex;
    std::condition_variable mWake, mSettled;
    std::function<void()> mNext;
    bool mStarted = false, mBusy = false;
};

// Never destroyed: the thread waits on it for the whole run.
FrameThread& frameThread()
{
    static auto* thread = new FrameThread();
    return *thread;
}

// Loads a refreshed scene on its own thread while frames keep drawing the
// old one, so walking somewhere new never pauses the main view.
void runStage(const std::shared_ptr<Job>& job, const std::shared_ptr<Context>& context, const std::shared_ptr<Snapshot>& scene)
{
    try
    {
        if (!job->cancelled.load(std::memory_order_acquire))
        {
            char error[2048]{};
            std::vector<AeloRenderTexture> textures;
            for (const auto& texture : scene->textures)
                textures.push_back({texture.width, texture.height, texture.rgba->data(), texture.rgba->size()});
            AeloRenderScene input{static_cast<U32>(sizeof(AeloRenderScene)), AELO_RENDERER_ABI,
                scene->vertices.data(), scene->vertices.size(), scene->indices.data(), scene->indices.size(),
                textures.data(), textures.size(), scene->draws.data(), scene->draws.size()};
            if (aelo_renderer_stage(context->handle, &input, error, sizeof(error)) != 0)
                job->error = error[0] ? error : "Rust renderer failed to load the scene.";
        }
    }
    catch (const std::exception& error) { job->error = error.what(); }
    catch (...) { job->error = "Rust renderer failed to load the scene."; }
    job->done.store(true, std::memory_order_release);
}

// Starts loading the newest captured scene beside the one on show.
void postStage(MainViewState& v)
{
    if (v.stage_job || v.touch_job || !v.context_ready || !v.drawing || !v.scene) return;
    if (v.revision == v.drawing_revision || (v.staged && v.staged_revision == v.revision)) return;
    auto job = std::make_shared<Job>();
    const auto context = v.context;
    const auto scene = v.scene;
    try { std::thread([job, context, scene] { MainViewWork busy; runStage(job, context, scene); }).detach(); }
    catch (const std::system_error&) { v.drawing.reset(); return; } // no thread: the next frame uploads instead
    v.stage_job = std::move(job);
    v.stage_scene = scene; v.stage_revision = v.revision; v.stage_context = context;
}

// Draws the picture with its depth. Never destroyed at exit, when OpenGL is gone.
LLGLSLShader& mainViewProgram()
{
    static auto* program = new LLGLSLShader();
    return *program;
}

// Kept for the whole run and never destroyed at exit, when OpenGL is gone.
std::unique_ptr<MainViewState>& mainView()
{
    static auto* state = new std::unique_ptr<MainViewState>();
    return *state;
}

bool mainViewWanted()
{
    static LLCachedControl<bool> wanted(gSavedSettings, "AeloRustMainView", false);
    // Photo mode's effects and lamps work on the standard picture, so it shows there.
    return wanted && !AeloPhotoFX::open() && AeloRenderer::enabled() && !gDisconnected && !LLApp::isExiting() &&
        LLStartUp::getStartupState() >= STATE_STARTED && isAgentAvatarValid();
}

// The frame Rust just finished goes on show.
void showFrame(MainViewState& v, Job& job)
{
    const U32 width = job.width, height = job.height;
    if (job.shared)
    {
#if LL_WINDOWS
        if (job.fresh_share)
        {
            if (v.shown_shared) v.shown = nullptr;
            job.fresh_share = false; // import closes the handles
            std::string why;
            if (!v.shared.import(job.share, why))
            {
                v.context->try_share.store(false, std::memory_order_release);
                LL_INFOS("AeloRust") << "Main view copies frames: " << why << LL_ENDL;
            }
        }
        if (v.shared.ready())
        {
            v.shared.frameDrawn();
            v.shown = v.shared.texture();
            v.frame_size = {width, height};
            // Rust's top row is OpenGL's t = 0.
            v.uv = LLRectf(0.f, 0.f, F32(width) / F32(v.shown->getFullWidth()), F32(height) / F32(v.shown->getFullHeight()));
            v.shown_shared = true;
            v.unsignalled = true; // one read signal for this frame, after its first draw
        }
#endif
        return; // without a shared picture, the next frame takes the copy path
    }
    if (!job.share_note.empty()) LL_INFOS("AeloRust") << "Main view copies frames: " << job.share_note << LL_ENDL;
    LLPointer<LLViewerTexture> texture = v.copied;
    if (texture && (!texture->getGLTexture() || texture->getFullWidth() < S32(width) || texture->getFullHeight() < S32(height)))
        texture = nullptr;
    if (texture)
    {
        texture->getGLTexture()->setSubImage(job.pixels.data(), S32(width), S32(height), 0, 0, S32(width), S32(height));
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    else
    {
        const U32 side_x = textureSide(width), side_y = textureSide(height);
        LLPointer<LLImageRaw> raw = new LLImageRaw(U16(side_x), U16(side_y), 4);
        if (raw->isBufferInvalid()) return;
        U8* data = raw->getData();
        std::fill_n(data, std::size_t(side_x) * side_y * 4, U8(0));
        for (U32 y = 0; y < height; ++y)
            std::copy_n(job.pixels.data() + std::size_t(y) * width * 4, std::size_t(width) * 4, data + std::size_t(y) * side_x * 4);
        texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
        if (!texture || !texture->hasGLTexture()) return;
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);
        v.copied = texture;
    }
    v.shown = texture;
    // Copied frames come bottom row first.
    v.uv = LLRectf(0.f, F32(height) / F32(texture->getFullHeight()), F32(width) / F32(texture->getFullWidth()), 0.f);
    v.shown_shared = false;
}

// Asks the worker for the next frame from where the camera is now.
bool replacesWorldNow(const MainViewState& v);

// Times Rust's frames and adjusts the automatic picture size.
void measureFrame(MainViewState& v, std::chrono::steady_clock::time_point now)
{
    using namespace std::chrono;
    const F32 gap = duration<F32, std::milli>(now - v.last_shown).count();
    v.last_shown = now;
    if (gap <= 0.f || gap > 500.f) return; // a pause or the first frame
    v.average_ms = v.average_ms > 0.f ? v.average_ms * .9f + gap * .1f : gap;
    static LLCachedControl<bool> automatic(gSavedSettings, "AeloRustMainViewAutoScale", true);
    static LLCachedControl<F32> target_fps(gSavedSettings, "AeloRustMainViewTargetFps", 60.f);
    if (!automatic) { v.auto_scale = 1.f; return; }
    const F32 target_ms = 1000.f / llclamp(F32(target_fps), 15.f, 240.f);
    // Any slow frame counts, even when the viewer is as slow: both share the
    // graphics card, so a smaller picture often helps both. When it does
    // not, the step is undone below.
    const bool behind = v.average_ms > target_ms * 1.15f;
    const bool ahead = v.average_ms < target_ms * .8f;
    // Steps are in real picture size. A size above 100% drops straight to
    // 100% (it costs about twice as much) and stops there. It never goes
    // below the size chosen, or below 100%: a smaller picture looks softer
    // than OpenGL's, and slow frames usually come from the viewer itself.
    static LLCachedControl<F32> chosen_scale(gSavedSettings, "AeloRustPreviewScale", 1.f);
    const F32 chosen = std::min(llclamp(F32(chosen_scale), .5f, 2.f), largestPictureScale());
    const F32 now_size = chosen * v.auto_scale;
    const F32 lowest = std::min(chosen, 1.f);
    const F32 smaller = now_size > 1.01f ? 1.f : std::max(lowest, now_size - .1f);
    const F32 larger = now_size < .99f ? std::min(1.f, now_size + .1f) : chosen;
    // Cost grows with the pixel count; only step up when the larger picture
    // should still keep the target.
    const F32 larger_ms = v.average_ms * (larger * larger) / (now_size * now_size);
    const steady_clock::time_point never{};
    if (!behind) v.behind_since = never;
    else if (v.behind_since == never) v.behind_since = now;
    if (!ahead) v.ahead_since = never;
    else if (v.ahead_since == never) v.ahead_since = now;
    // Rust keeps the steady picture across a size change, but steps stay
    // rare: down after 2 s of being behind all along, up after 5 s ahead.
    const bool steadily_behind = behind && now - v.behind_since > seconds(2);
    const bool steadily_ahead = ahead && now - v.ahead_since > seconds(5);
    const auto since = now - v.scale_changed;
    // A step down that did not make frames at least 8% faster is undone, and
    // the picture stays sharp for a while: something else is holding it back.
    if (v.before_step_ms > 0.f && since > milliseconds(1500))
    {
        if (v.average_ms > v.before_step_ms * .92f)
        {
            v.auto_scale = v.before_step_scale;
            v.scale_changed = now;
            // Something else holds frames back (the viewer itself): try
            // again less and less often, so the picture rarely changes.
            v.no_help_until = now + seconds(v.no_help_seconds);
            v.no_help_seconds = std::min(v.no_help_seconds * 2, 480);
        }
        else v.no_help_seconds = 30;
        v.before_step_ms = 0.f;
        return;
    }
    // Never below 100%, or below the size chosen when that is smaller.
    if (steadily_behind && smaller < now_size - .01f && since > milliseconds(1500) && now >= v.no_help_until)
    {
        v.before_step_ms = v.average_ms;
        v.before_step_scale = v.auto_scale;
        v.auto_scale = smaller / chosen;
        v.scale_changed = now;
        v.behind_since = never;
    }
    else if (steadily_ahead && larger > now_size + .01f && larger_ms < target_ms && since > seconds(4))
    {
        v.auto_scale = std::min(1.f, larger / chosen);
        v.scale_changed = now;
        v.ahead_since = never;
    }
}

// Every 20 seconds the log gets one line on how smooth the main view was, so
// "it feels laggy" can be looked up afterwards: how often an old picture was
// shown again, and how many viewer frames took far longer than the others.
void logSpeed(MainViewState& v, std::chrono::steady_clock::time_point now)
{
    using namespace std::chrono;
    const F32 gap = duration<F32, std::milli>(now - v.last_drawn).count();
    v.last_drawn = now;
    const bool fresh = v.fresh_picture;
    v.fresh_picture = false;
    if (v.log_started == steady_clock::time_point{} || gap > 1000.f)
    {
        // The first frame, or back from a pause (minimised, a loading screen).
        v.log_started = now; v.frames_drawn = v.frames_repeated = v.frames_slow = 0;
        v.slowest_ms = v.waited_ms = 0.f;
        return;
    }
    if (v.viewer_ms > 0.f && gap > v.viewer_ms * 1.8f) ++v.frames_slow;
    v.viewer_ms = v.viewer_ms > 0.f ? v.viewer_ms * .95f + gap * .05f : gap;
    v.slowest_ms = std::max(v.slowest_ms, gap);
    ++v.frames_drawn;
    if (!fresh) ++v.frames_repeated;
    const F32 seconds_on = duration<F32>(now - v.log_started).count();
    if (seconds_on < 20.f) return;
    LL_INFOS("AeloRust") << llformat("Main view: viewer %.0f fps, world %.0f fps, repeated %d of %d, slow frames %d, slowest %.0f ms, "
        "picture ready in %.1f ms (card %.1f: shadows %.1f reflect %.1f scene %.1f corners %.1f glass %.1f finish %.1f), waited %.1f ms a frame, size %ux%u at %.0f%%, %d draws%s",
        v.frames_drawn / seconds_on, (v.frames_drawn - v.frames_repeated) / seconds_on, v.frames_repeated, v.frames_drawn, v.frames_slow, v.slowest_ms,
        v.pacer.drawing, v.gpu[0], v.gpu[1], v.gpu[2], v.gpu[3], v.gpu[4], v.gpu[5], v.gpu[6], v.waited_ms / F32(v.frames_drawn),
        v.frame_size[0], v.frame_size[1], v.auto_scale * 100.f, v.drawing ? S32(v.drawing->draws.size()) : 0,
        v.building || v.next ? ", loading a refresh" : "") << LL_ENDL;
    v.log_started = now; v.frames_drawn = v.frames_repeated = v.frames_slow = 0;
    v.slowest_ms = v.waited_ms = 0.f;
}

// from_draw: OpenGL has just drawn (and signalled reading) the picture on show.
// What the main view's frames show besides their size: the world as the
// viewer has it now, seen from its camera, with the chosen picture options.
void describeFrame(Snapshot& scene, FrameInputs& in)
{
    in.bones = currentBones(scene);
    in.particles = currentParticles(scene, in.ribbons);
    in.follow = true;
    const auto* camera = LLViewerCamera::getInstance();
    const auto place = [&](const LLVector3& point) { return scene.normalization * glm::vec4(point.mV[0], point.mV[1], point.mV[2], 1.f); };
    const auto eye = place(camera->getOrigin()), target = place(camera->getOrigin() + camera->getAtAxis() * 10.f);
    in.view = {eye.x, eye.y, eye.z, target.x, target.y, target.z,
        camera->getUpAxis().mV[0], camera->getUpAxis().mV[1], camera->getUpAxis().mV[2], camera->getView()};
    pictureOptions(in.picture);
    in.sky = scene.environment;
    captureSky(in.sky);
    captureTone(in.sky);
}

void postFrame(MainViewState& v, bool from_draw)
{
    (void)from_draw;
#if LL_WINDOWS
    // Rust may overwrite the shared picture only once OpenGL has read it.
    // With the read signal, the picture on show asks for the next frame right
    // after OpenGL draws it, and Rust waits for that on the graphics card.
    if (v.shown_shared && v.shared.canSignal() && !from_draw && replacesWorldNow(v)) return;
    // Without it: a fence, checked without waiting; not done yet, ask next frame.
    if (!v.shared.canSignal() && !v.shared.doneReading()) return;
#endif
    if (!v.context)
    {
        v.context = std::make_shared<Context>();
        v.context_ready = false; v.drawing.reset(); v.staged.reset();
    }
    // A staged refresh swaps in; otherwise keep drawing the scene Rust has.
    // The very first scene (or one that failed to stage) uploads directly.
    FrameInputs in;
    if (v.staged) { v.drawing = std::move(v.staged); v.drawing_revision = v.staged_revision; in.swap = true; }
    else if (!v.drawing) { v.drawing = v.scene; v.drawing_revision = v.revision; v.uploading = true; }
    const auto scene = v.drawing;
    v.shown_at = scene->captured_from;
    v.posted_scale = glm::length(glm::vec3(scene->normalization[0]));
    in.depth = true;
#if LL_WINDOWS
    in.after_read = v.shared.takeSignal();
#endif
    in.revision = v.drawing_revision;
    describeFrame(*scene, in);
    // Main view only. Photo readback and preview leave the weave disabled.
    in.sky.parameters[3] = F32(AeloMaterialize::bakeLoadingMode());
    {
        // The colour of the code on skin that waits for its picture.
        static LLCachedControl<LLColor4> chosen(gSavedSettings, "AeloSkinGlitchColor");
        const LLColor4 colour = chosen();
        in.sky.curve[2] = in.sky.parameters[3] > 0.f ? AeloGlitchSkin::packed(colour.mV) : 0.f;
    }
    in.picture.quality[0] = std::max(.5f, in.picture.quality[0] * v.auto_scale);
    const LLRect world = gViewerWindow->getWorldViewRectRaw();
    const auto side = [](S32 pixels) { return llclamp(U32(std::max(pixels, 1)), PREVIEW_MIN, U32(AELO_RENDERER_MAX_EXTENT)); };
    in.size = {side(world.getWidth()), side(world.getHeight())};
    auto job = std::make_shared<Job>();
    const auto context = v.context;
    if (frameThread().post([job, context, scene, in] { runFrame(job, context, scene, in); })) v.job = std::move(job);
}

// Textures still loading, or not in at all, when the scene on show was
// captured stream in one by one: each goes to Rust as soon as the viewer
// has it, instead of capturing and loading the whole place again. A round
// starts once a second while nothing else loads: textures the viewer now
// holds sharper are copied from the card, and those it does not hold are
// asked for (at most every five seconds each); a round ends when all are
// in, or after six seconds. Web media gets a fresh picture every ten
// seconds the same way.
void touchUp(MainViewState& v, std::chrono::steady_clock::time_point now)
{
    // A round keeps going while a new capture is collected beside it: only
    // a different scene on show (or Rust loading one whole) ends it.
    if (v.touch_reads && (v.touch_round_of != v.drawing.get() || v.uploading || !v.context_ready))
    {
        stopTextureReads(*v.touch_reads);
        v.touch_reads.reset();
    }
    if (!v.context_ready || v.uploading || !v.drawing) return;
    auto& scene = *v.drawing;
    if (!v.touch_reads)
    {
        // New rounds only for the newest capture, once Rust has it on show.
        const bool newest = v.drawing == v.scene && v.drawing_revision == v.revision && !v.staged && !v.stage_job;
        if (!newest || v.touch_job || now - v.touch_checked < std::chrono::seconds(1)) return;
        v.touch_checked = now;
        const bool media_due = scene.has_media && now - v.media_checked >= std::chrono::seconds(10);
        if (media_due) v.media_checked = now;
        auto reads = std::make_shared<Snapshot>();
        reads->texture_bytes = scene.texture_bytes;
        std::vector<U32> slots;
        for (U32 slot = 0; slot < U32(scene.textures.size()); ++slot)
        {
            auto& shown = scene.textures[slot];
            SurfaceTexture copy;
            copy.id = shown.id; copy.edge = shown.edge; copy.wanted = shown.wanted;
            if (shown.media)
            {
                if (!media_due) continue;
                copy.drawn = LLViewerTextureManager::findMediaTexture(shown.id);
                if (copy.drawn.isNull()) continue;
                // A new picture, not a sharper one: always taken.
                reads->texture_bytes -= std::min(reads->texture_bytes, shown.rgba ? shown.rgba->size() : std::size_t(0));
            }
            else
            {
                if (shown.resolved) continue;
                // The viewer's own copy of it: the sharpest on the card, or
                // one it has not loaded yet.
                std::vector<LLViewerFetchedTexture*> found;
                LLViewerTextureManager::findFetchedTextures(shown.id, found);
                LLViewerFetchedTexture* best = nullptr;
                S32 best_side = -1;
                for (auto* each : found)
                {
                    if (!each) continue;
                    const S32 side = each->hasGLTexture() ? std::max(each->getWidth(), each->getHeight()) : 0;
                    if (side > best_side) { best = each; best_side = side; }
                }
                if (!best) continue;
                const U32 cap = std::min<U32>(shown.wanted ? shown.wanted : shown.edge, largestTexture());
                const U32 side = std::min<U32>(U32(std::max(best_side, 0)), cap);
                const bool sharper = side > std::max(shown.width, shown.height) && side > shown.tried;
                if (!sharper && now < shown.asked) continue;
                shown.tried = std::max(shown.tried, side);
                shown.asked = now + std::chrono::seconds(5);
                // Keeps our pixels: copyTexture only replaces them with sharper ones.
                copy.source = best; copy.rgba = shown.rgba; copy.width = shown.width; copy.height = shown.height;
                copy.alpha_flags = shown.alpha_flags;
            }
            reads->unread.push_back(reads->textures.size());
            reads->textures.push_back(std::move(copy));
            slots.push_back(slot);
        }
        if (reads->textures.empty()) return;
        v.touch_taken.assign(reads->textures.size(), nullptr);
        v.touch_reads = std::move(reads);
        v.touch_slots = std::move(slots);
        v.touch_started = now;
        v.touch_round_of = v.drawing.get();
    }
    auto& reads = *v.touch_reads;
    continueTextureReads(v.touch_reads, now + std::chrono::milliseconds(2));
    // Whatever arrived since the last frame goes to Rust now.
    if (v.touch_ups_of != v.drawing.get()) v.touch_ups.clear();
    v.touch_ups_of = v.drawing.get();
    bool replaced_placeholder = false;
    for (std::size_t i = 0; i < reads.textures.size(); ++i)
    {
        const auto& fresh = reads.textures[i];
        auto& shown = scene.textures[v.touch_slots[i]];
        if (!fresh.rgba || fresh.rgba->empty() || fresh.rgba == v.touch_taken[i]) continue;
        if (fresh.rgba == shown.rgba)
        {
            // Nothing new; it may have reached its full size meanwhile.
            if (fresh.resolved && !shown.resolved && !shown.media)
            {
                shown.resolved = true;
                scene.soft_textures -= std::min<std::size_t>(scene.soft_textures, 1);
            }
            if (fresh.resolved) v.touch_taken[i] = fresh.rgba;
            continue;
        }
        v.touch_taken[i] = fresh.rgba;
        if (!shown.media && !shown.placeholder && std::max(fresh.width, fresh.height) <= std::max(shown.width, shown.height)) continue;
        // Its clear parts change how the surface is drawn (blended, cut out
        // or solid), which only a new capture sorts out. Rust keeps the old
        // picture until then, but the pixels are kept here, so that capture
        // takes them over instead of loading them again (startTextureReads).
        const bool redraw = fresh.alpha_flags != shown.alpha_flags;
        if (redraw) scene.needs_fill = true;
        if (shown.placeholder)
        {
            shown.placeholder = false;
            replaced_placeholder = true;
            scene.missing_textures -= std::min<std::size_t>(scene.missing_textures, 1);
            if (!fresh.resolved) ++scene.soft_textures;
        }
        else if (!shown.media && fresh.resolved && !shown.resolved)
            scene.soft_textures -= std::min<std::size_t>(scene.soft_textures, 1);
        scene.texture_bytes = scene.texture_bytes - std::min(scene.texture_bytes, shown.rgba ? shown.rgba->size() : std::size_t(0)) + fresh.rgba->size();
        shown.rgba = fresh.rgba; shown.width = fresh.width; shown.height = fresh.height;
        shown.resolved = shown.media || fresh.resolved;
        shown.alpha_flags = fresh.alpha_flags;
        if (!redraw) v.touch_ups.push_back({v.touch_slots[i], shown.width, shown.height, shown.rgba});
    }
    // A context reset can upload this same snapshot again. Keep its CPU
    // copy in step with the GPU's first replacement, even for 1x1 bakes.
    if (replaced_placeholder)
    {
        std::erase_if(scene.waiting_bakes, [&](std::size_t index) {
            auto& draw = scene.draws[index];
            if (scene.textures[draw.texture_index].placeholder) return false;
            draw.flags &= ~AELO_RENDERER_BAKE_PENDING;
            return true;
        });
    }
    const bool all_in = reads.unread_at >= reads.unread.size() && reads.reading.empty() &&
        std::all_of(reads.textures.begin(), reads.textures.end(), [](const SurfaceTexture& texture) { return texture.resolved; });
    if (all_in || now - v.touch_started > std::chrono::seconds(6))
    {
        stopTextureReads(reads);
        v.touch_reads.reset();
    }
}

// Sends touch-ups to Rust on their own thread: packing a large texture
// small takes a while, and frames keep drawing meanwhile. Only into the
// scene Rust has on show, so no refresh loads while it runs (see postStage).
void postTouchUps(MainViewState& v)
{
    if (v.touch_job || v.touch_ups.empty()) return;
    if (v.touch_ups_of != v.drawing.get()) { v.touch_ups.clear(); return; } // a new scene brings its own
    if (!v.context || !v.context_ready || v.uploading || v.stage_job || v.staged) return;
    auto job = std::make_shared<Job>();
    const auto context = v.context;
    const auto ups = std::make_shared<std::vector<TouchUp>>(std::move(v.touch_ups));
    v.touch_ups.clear();
    const std::size_t count = v.drawing->textures.size();
    try
    {
        std::thread([job, context, ups, count] {
            MainViewWork busy;
            std::vector<U32> slots;
            std::vector<AeloRenderTexture> pictures;
            for (const auto& up : *ups)
            {
                slots.push_back(up.slot);
                pictures.push_back({up.width, up.height, up.rgba->data(), up.rgba->size()});
            }
            char error[2048]{};
            if (!job->cancelled.load(std::memory_order_acquire) &&
                aelo_renderer_replace_textures(context->handle, slots.data(), pictures.data(), pictures.size(), count, error, sizeof(error)) != 0)
                job->error = error[0] ? error : "Rust could not swap textures.";
            job->done.store(true, std::memory_order_release);
        }).detach();
    }
    catch (const std::system_error&) { return; } // the softer pictures stay
    v.touch_job = std::move(job);
}

// Puts a frame Rust has finished on show. Checked at the start of the
// viewer's frame and again just before it draws: a frame finishing in
// between shows straight away instead of a whole viewer frame later.
void takeFinished(MainViewState& v, std::chrono::steady_clock::time_point now)
{
    if (v.job && v.job->done.load(std::memory_order_acquire))
    {
        const auto job = std::move(v.job);
        if (!job->error.empty())
        {
            // OpenGL takes the world back; Rust tries again a little later.
            LL_WARNS("AeloRust") << "Main view stopped: " << job->error << LL_ENDL;
            v.shown = nullptr; v.shown_shared = false; v.unsignalled = false; v.context.reset(); v.context_ready = false;
            v.uploading = false; v.touch_ups.clear();
#if LL_WINDOWS
            v.shared.release(); // it belonged to the failed device
#endif
            v.failures = std::min(v.failures + 1, 5);
            v.retry_after = now + std::chrono::seconds(1 << v.failures);
            // The graphics card was reset or Rust's device is gone: starting
            // again would load everything onto the card again and could
            // reset it again. OpenGL keeps the world until Rust is switched
            // off and on.
            const auto says = [&job](const char* words) { return job->error.find(words) != std::string::npos; };
            if (says("lost") || says("Lost") || says("Validation Error") || says("contained panic") || says("is invalid") || says("successful submission"))
            {
                LL_WARNS("AeloRust") << "Rust stays off until it is switched on again." << LL_ENDL;
                v.retry_after = now + std::chrono::hours(24);
            }
        }
        else
        {
            // Loading a whole scene says nothing about how long a picture takes.
            if (!v.uploading) v.pacer.finished(job->whole_ms);
            v.fresh_picture = true;
            v.failures = 0; v.context_ready = true; v.uploading = false; showFrame(v, *job); v.scene_at = v.shown_at; v.shown_scale = v.posted_scale;
            // Capturing and staging can take seconds. Start only when this scene is shown.
            if (v.shown && v.drawing && v.presented_revision != v.drawing_revision)
            {
                v.presented_revision = v.drawing_revision;
                AeloMaterialize::rustSceneReady();
                for (const auto& id : v.drawing->arrivals)
                    if (auto* object = dynamic_cast<LLVOVolume*>(gObjectList.findObject(id)))
                        AeloMaterialize::volumeReady(*object);
            }
            measureFrame(v, now);
            v.render_ms = v.render_ms > 0.f ? v.render_ms * .9f + job->milliseconds * .1f : job->milliseconds;
            if (job->timed) { v.gpu = job->gpu; v.timed = true; }
        }
    }
}

bool replacesWorldNow(const MainViewState& v)
{
    if (v.shown.isNull() || !mainViewWanted() || !v.scene) return false;
    // Far from where the scene was captured (a teleport): OpenGL shows the
    // world until the new place has been captured.
    return (LLViewerCamera::getInstance()->getOrigin() - v.scene_at).length() < 160.f;
}
#endif
}

namespace AeloRenderer::MainView
{
void loadShader(int level)
{
#if AELO_RUST_RENDERER
    auto& program = mainViewProgram();
    program.unload();
    program.mName = "Aelo Rust main view";
    program.mShaderFiles = {{"interface/uiV.glsl", GL_VERTEX_SHADER},
                            {"interface/aeloRustWorldF.glsl", GL_FRAGMENT_SHADER}};
    program.mShaderLevel = level;
    if (!program.createShader()) program.unload(); // the plain picture still shows, without depth
#else
    (void)level;
#endif
}

void shutdown()
{
#if AELO_RUST_RENDERER
    auto& holder = mainView();
    if (!holder) return;
    if (holder->job) holder->job->cancelled.store(true, std::memory_order_release);
    if (holder->stage_job) holder->stage_job->cancelled.store(true, std::memory_order_release);
    if (holder->touch_job) holder->touch_job->cancelled.store(true, std::memory_order_release);
    if (holder->scene) stopTextureReads(*holder->scene);
    if (holder->next) stopTextureReads(*holder->next);
    if (holder->touch_reads) stopTextureReads(*holder->touch_reads);
    holder.reset();
#endif
}

void update()
{
#if AELO_RUST_RENDERER
    auto& holder = mainView();
    if (!mainViewWanted()) { shutdown(); return; }
    if (holder && holder->session != gAgent.getSessionID()) shutdown();
    if (!holder)
    {
        holder = std::make_unique<MainViewState>();
        holder->session = gAgent.getSessionID(); holder->mode = 2; holder->all_around = true; holder->swaps_textures = true;
    }
    auto& v = *holder;
    const auto now = std::chrono::steady_clock::now();
    takeFinished(v, now);
    if (v.stage_job && v.stage_job->done.load(std::memory_order_acquire))
    {
        const auto job = std::move(v.stage_job);
        if (!job->error.empty())
        {
            // Fall back to loading the newest scene with the next frame.
            LL_WARNS("AeloRust") << "Main view refresh failed to load: " << job->error << LL_ENDL;
            if (v.stage_context == v.context) v.drawing.reset();
        }
        else if (v.stage_context == v.context) { v.staged = v.stage_scene; v.staged_revision = v.stage_revision; }
        v.stage_scene.reset(); v.stage_context.reset();
    }
    if (v.touch_job && v.touch_job->done.load(std::memory_order_acquire))
    {
        // On failure the softer pictures stay; a new capture brings them later.
        if (!v.touch_job->error.empty()) LL_WARNS("AeloRust") << "Main view touch-up: " << v.touch_job->error << LL_ENDL;
        v.touch_job.reset();
    }
    if (now < v.retry_after) return;
    try
    {
        // The world scene: a first capture, then the same background refreshes as Live.
        if (!v.scene && !v.next && !v.building)
        {
            rememberCapture(v);
            v.building = std::make_unique<CaptureWork>(beginWorld(true));
        }
        refreshLive(v);
        touchUp(v, now);
        // Nothing to show yet (an empty or failed capture): look again in a second.
        if (!v.scene && !v.next && !v.building) v.retry_after = now + std::chrono::seconds(1);
        // A teleport: start capturing the new place straight away.
        if (v.scene && !v.building && !v.next && (LLViewerCamera::getInstance()->getOrigin() - v.captured_at).length() > 160.f)
        {
            rememberCapture(v);
            v.building = std::make_unique<CaptureWork>(beginWorld(true));
        }
    }
    catch (const std::exception& error)
    {
        v.building.reset();
        LL_WARNS("AeloRust") << "Main view capture failed: " << error.what() << LL_ENDL;
        v.retry_after = now + std::chrono::seconds(2);
    }
    postTouchUps(v);
    postStage(v);
    if (!v.job && v.scene && !v.scene->indices.empty()) postFrame(v, false);
#endif
}

bool active()
{
#if AELO_RUST_RENDERER
    return mainView() != nullptr;
#else
    return false;
#endif
}

bool replacesWorld()
{
#if AELO_RUST_RENDERER
    const auto& holder = mainView();
    return holder && replacesWorldNow(*holder);
#else
    return false;
#endif
}

#if AELO_RUST_RENDERER
// One Rust picture for a photo: drawn at the photo's own size, 8 frames in a
// row so smoothing settles, read back bottom row first (as OpenGL reads a
// photo). crop is the photo's share of the view's height.
bool photoPixels(U32 width, U32 height, F32 crop, std::vector<U8>& rgba)
{
    if (!replacesWorld() || width < 1 || height < 1 ||
        width > AELO_RENDERER_MAX_EXTENT || height > AELO_RENDERER_MAX_EXTENT || !(crop > 0.f && crop <= 1.f)) return false;
    auto& v = *mainView();
    // One graphics context draws one thing at a time: the frame on its way
    // finishes (and shows) first.
    const auto finished = [](const Job& job, std::chrono::seconds patience)
    {
        const auto until = std::chrono::steady_clock::now() + patience;
        while (!job.done.load(std::memory_order_acquire))
        {
            if (std::chrono::steady_clock::now() > until) return false;
            LLAppViewer::instance()->pingMainloopTimeout("AeloRustSnapshot");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return true;
    };
    if (v.job && !finished(*v.job, std::chrono::seconds(5))) return false;
    takeFinished(v, std::chrono::steady_clock::now());
    if (!v.context || !v.context_ready || !v.drawing || v.drawing->indices.empty() || !replacesWorldNow(v)) return false;
    const auto scene = v.drawing;
    FrameInputs in;
    in.revision = v.drawing_revision;
    describeFrame(*scene, in);
    // A photo cropped to a shorter shape than the window sees the same
    // middle of the view.
    in.view[9] = 2.f * std::atan(std::tan(in.view[9] * .5f) * crop);
    in.picture.quality[0] = 1.f;
    in.size = {width, height};
    in.readback = true;
    in.frames = 8;
    auto job = std::make_shared<Job>();
    const auto context = v.context;
    if (!frameThread().post([job, context, scene, in] { runFrame(job, context, scene, in); })) return false;
    if (!finished(*job, std::chrono::seconds(30)))
    {
        // Too slow: the main view waits for it as for any frame, and OpenGL takes the photo.
        v.job = std::move(job);
        return false;
    }
    if (!job->error.empty() || job->shared || job->width != width || job->height != height ||
        job->pixels.size() != std::size_t(width) * height * 4)
    {
        if (!job->error.empty()) LL_WARNS("AeloRust") << "Rust photo failed: " << job->error << LL_ENDL;
        return false;
    }
    rgba = std::move(job->pixels);
    return true;
}

// A photo with the interface or HUDs: the Rust picture of the whole view,
// drawn under them a piece at a time (see drawPhoto).
struct PhotoPicture { LLPointer<LLViewerTexture> texture; LLRectf uv; };
PhotoPicture& photoPicture()
{
    static auto* picture = new PhotoPicture(); // never destroyed at exit, when OpenGL is gone
    return *picture;
}
#endif

bool snapshot(U32 width, U32 height, F32 crop, U8* rgb)
{
#if AELO_RUST_RENDERER
    std::vector<U8> rgba;
    if (!rgb || !photoPixels(width, height, crop, rgba)) return false;
    for (std::size_t i = 0, count = std::size_t(width) * height; i < count; ++i)
        std::copy_n(rgba.data() + i * 4, 3, rgb + i * 3);
    return true;
#else
    (void)width; (void)height; (void)crop; (void)rgb;
    return false;
#endif
}

bool beginPhoto(U32 width, U32 height)
{
#if AELO_RUST_RENDERER
    endPhoto();
    // Larger than Rust draws: the same view with fewer pixels, stretched.
    const U32 largest = std::max(width, height);
    if (largest > AELO_RENDERER_MAX_EXTENT)
    {
        width = std::max(1u, U32(U64(width) * AELO_RENDERER_MAX_EXTENT / largest));
        height = std::max(1u, U32(U64(height) * AELO_RENDERER_MAX_EXTENT / largest));
    }
    std::vector<U8> rgba;
    if (!photoPixels(width, height, 1.f, rgba)) return false;
    const U32 side_x = textureSide(width), side_y = textureSide(height);
    LLPointer<LLImageRaw> raw = new LLImageRaw(U16(side_x), U16(side_y), 4);
    if (raw->isBufferInvalid()) return false;
    U8* data = raw->getData();
    std::fill_n(data, std::size_t(side_x) * side_y * 4, U8(0));
    for (U32 y = 0; y < height; ++y)
        std::copy_n(rgba.data() + std::size_t(y) * width * 4, std::size_t(width) * 4, data + std::size_t(y) * side_x * 4);
    LLPointer<LLViewerTexture> texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
    if (!texture || !texture->hasGLTexture()) return false;
    texture->setAddressMode(LLTexUnit::TAM_CLAMP);
    auto& photo = photoPicture();
    photo.texture = texture;
    // Bottom row first.
    photo.uv = LLRectf(0.f, F32(height) / F32(side_y), F32(width) / F32(side_x), 0.f);
    return true;
#else
    (void)width; (void)height;
    return false;
#endif
}

bool photoReady()
{
#if AELO_RUST_RENDERER
    return photoPicture().texture.notNull();
#else
    return false;
#endif
}

void drawPhoto(F32 zoom, int subfield)
{
#if AELO_RUST_RENDERER
    const auto& photo = photoPicture();
    if (photo.texture.isNull()) return;
    // A photo larger than the window is drawn a window at a time; this piece
    // is the part of the view the camera shows now (LLViewerCamera's zoom:
    // columns left to right, rows bottom to top).
    F32 left = 0.f, right = 1.f, bottom = 0.f, top = 1.f;
    if (zoom > 1.f)
    {
        const S32 across = S32(std::ceil(zoom));
        const S32 row = subfield / across, column = subfield - row * across;
        left = F32(column) / zoom; right = F32(column + 1) / zoom;
        bottom = F32(row) / zoom; top = F32(row + 1) / zoom;
    }
    const F32 wide = photo.uv.mRight, tall = photo.uv.mTop;
    const LLRectf uv(wide * left, tall * top, wide * right, tall * bottom);
    const LLRect world = gViewerWindow->getWorldViewRectRaw();
    gGL.pushMatrix();
    gViewerWindow->setup2DRender();
    {
        LLGLDepthTest depth(GL_FALSE, GL_FALSE);
        LLGLDisable blend(GL_BLEND);
        gUIProgram.bind();
        gl_draw_scaled_image(world.mLeft, world.mBottom, world.getWidth(), world.getHeight(), photo.texture.get(), LLColor4::white, uv);
        gUIProgram.unbind();
    }
    gViewerWindow->setup3DRender();
    gGL.popMatrix();
#else
    (void)zoom; (void)subfield;
#endif
}

void endPhoto()
{
#if AELO_RUST_RENDERER
    photoPicture().texture = nullptr;
#endif
}

void draw()
{
#if AELO_RUST_RENDERER
    if (!replacesWorld()) return;
    auto& v = *mainView();
    // The picture on its way was asked for a whole viewer frame ago. Waiting
    // for the rest of it moves the world in even steps; showing the old one
    // again would not. Never while a scene loads whole, which takes seconds.
    const F32 patience = v.pacer.patience();
    if (patience > 0.f && v.job && v.context_ready && !v.uploading)
    {
        const auto asked = std::chrono::steady_clock::now();
        frameThread().settle(asked + std::chrono::microseconds(S64(patience * 1000.f)));
        v.waited_ms += std::chrono::duration<F32, std::milli>(std::chrono::steady_clock::now() - asked).count();
    }
    takeFinished(v, std::chrono::steady_clock::now());
    // A failed frame hands the world back to OpenGL.
    if (!replacesWorldNow(v)) return;
    const LLRect world = gViewerWindow->getWorldViewRectRaw();
    // The 3D projection name tags and outlines use, for turning Rust's depth into OpenGL's.
    const glm::mat4 projection = get_current_projection();
    gGL.pushMatrix();
    gViewerWindow->setup2DRender();
    if (mainViewProgram().isComplete() && v.shown_shared)
    {
        // The picture and its depth in one pass: overlays drawn later hide behind walls.
        const bool has_depth = v.frame_size[1] > 0 && U32(v.shown->getFullHeight()) >= v.frame_size[1] * 2;
        LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_ALWAYS);
        LLGLDisable blend(GL_BLEND);
        auto& program = mainViewProgram();
        program.bind();
        program.uniform4f(LLStaticHashedString("aeloRustDepth"), WORLD_NEAR, WORLD_FAR, std::max(v.shown_scale, 1e-6f), F32(v.frame_size[1]));
        program.uniform4f(LLStaticHashedString("aeloRustProjection"), projection[2][2], projection[3][2], has_depth ? 1.f : 0.f, RPTopBar::spiritSight());
        const S32 channel = program.bindTexture(LLShaderMgr::DIFFUSE_MAP, v.shown.get());
        gGL.begin(LLRender::TRIANGLE_STRIP);
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
        const auto& uv = v.uv;
        // Window pixels, like the plain picture below.
        gGL.texCoord2f(uv.mLeft, uv.mBottom); gGL.vertex2i(world.mLeft, world.mBottom);
        gGL.texCoord2f(uv.mRight, uv.mBottom); gGL.vertex2i(world.mRight, world.mBottom);
        gGL.texCoord2f(uv.mLeft, uv.mTop); gGL.vertex2i(world.mLeft, world.mTop);
        gGL.texCoord2f(uv.mRight, uv.mTop); gGL.vertex2i(world.mRight, world.mTop);
        gGL.end();
        gGL.flush();
        if (channel >= 0) gGL.getTexUnit(channel)->unbind(LLTexUnit::TT_TEXTURE);
        program.unbind();
    }
    else
    {
        LLGLDepthTest depth(GL_FALSE, GL_FALSE);
        LLGLDisable blend(GL_BLEND);
        gUIProgram.bind();
        gl_draw_scaled_image(world.mLeft, world.mBottom, world.getWidth(), world.getHeight(), v.shown.get(), LLColor4::white, v.uv);
        gUIProgram.unbind();
    }
    // Read shared depth before the interop signal releases this picture to Rust.
    const bool depthAvailable = v.shown_shared && mainViewProgram().isComplete() &&
        v.frame_size[1] > 0 && U32(v.shown->getFullHeight()) >= v.frame_size[1] * 2;
    AeloMaterialize::dissolveFrame(true, depthAvailable ? v.shown.get() : nullptr,
        int(v.frame_size[0]), int(v.frame_size[1]), WORLD_NEAR, WORLD_FAR, std::max(v.shown_scale, 1e-6f));
    // Speed readout (Preferences): Rust's own frame rate, not the viewer's.
    static LLCachedControl<bool> stats(gSavedSettings, "AeloRustMainViewStats", false);
    if (stats && v.average_ms > 0.f)
    {
        LLGLDepthTest no_depth(GL_FALSE, GL_FALSE);
        // Letters are see-through around their shapes: without blending each
        // one shows as a solid block.
        LLGLEnable blend(GL_BLEND);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        AeloRenderEnvironment look{};
        pictureOptions(look);
        const F32 scale = std::max(.5f, look.quality[0] * v.auto_scale);
        // Where the time goes: the graphics card's share stage by stage, Rust's
        // own thread, and the viewer's frame around it.
        std::vector<std::string> lines{llformat("Rust %.0f fps  %.1f ms  picture %.0f%%%s", 1000.f / v.average_ms, v.average_ms,
            scale * 100.f, v.auto_scale < 1.f ? " (auto)" : "")};
        // Short lines: the corner beside the top bar is narrow.
        if (v.timed)
        {
            lines.push_back(llformat("graphics card %.1f ms", v.gpu[0]));
            lines.push_back(llformat("shadows %.1f  reflect %.1f  scene %.1f", v.gpu[1], v.gpu[2], v.gpu[3]));
            lines.push_back(llformat("corners %.1f  glass %.1f  finish %.1f", v.gpu[4], v.gpu[5], v.gpu[6]));
        }
        lines.push_back(llformat("Rust thread %.1f ms  viewer %.1f ms", v.render_ms, 1000.f * F32(gFrameIntervalSeconds.value())));
        gUIProgram.bind();
        LLFontGL* font = LLFontGL::getFontSansSerif();
        F32 top = F32(world.mTop - 14);
        for (const auto& line : lines)
        {
            font->renderUTF8(line, 0, F32(world.mLeft + 14), top, LLColor4::white,
                LLFontGL::LEFT, LLFontGL::TOP, LLFontGL::NORMAL, LLFontGL::DROP_SHADOW);
            top -= font->getLineHeight() + 2.f;
        }
        gUIProgram.unbind();
    }
    gViewerWindow->setup3DRender();
    gGL.popMatrix();
#if LL_WINDOWS
    // Rust may draw the next frame once OpenGL has finished with this one:
    // signalled on the graphics card, or fenced where that is unavailable.
    if (v.shown_shared)
    {
        // Exactly one signal per Rust frame: a second one before Rust has
        // waited would be lost, and Rust would then wait for it forever.
        if (v.shared.canSignal()) { if (v.unsignalled) { v.shared.signalRead(); v.unsignalled = false; } }
        else v.shared.markRead();
    }
#endif
    logSpeed(v, std::chrono::steady_clock::now());
    // Ask for the next frame now, not next viewer frame: Rust starts at once.
    if (!v.job && v.scene && !v.scene->indices.empty()) postFrame(v, true);
#endif
}
}
