// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelofacecam.h"

#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "lleventcoro.h"
#include "llfloateraelorenderpreview.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llimagejpeg.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llspatialpartition.h"
#include "llstartup.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerdisplay.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llworld.h"
#include "pipeline.h"
#include "bufferarray.h"
#include "workqueue.h"
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

extern bool gCubeSnapshot;
extern bool gSnapshot;
void display_cube_face();

namespace AeloFaceCam
{
namespace
{
// The picture stands upright, as a phone is held. Both sides are powers of
// two: the viewer makes a texture of nothing else, and the other viewer
// makes one of each picture that arrives.
constexpr U32 Wide = 256, Tall = 512;
constexpr F32 Lens = 60.f * DEG_TO_RAD;       // top to bottom, about what a phone's own camera sees
constexpr F32 Reach = 128.f;                  // metres of the world behind you
constexpr F32 ShadowEdge = 768.f;             // its sun shadows, so they stay soft on you
// How far the camera stands for a face, half of you and all of you (for an
// avatar 1.9 m tall), and how far down from your head toward your hips it aims.
constexpr F32 Away[] = {.78f, 1.3f, 2.2f}, Down[] = {.12f, .55f, 1.f};
constexpr F64 PhoneQuiet = .75;               // the phone stopped saying a call is on
constexpr F64 TheirsFresh = 3.;               // their picture is live this long after it came
constexpr size_t MostBytes = 40 * 1024;       // one picture, each way
constexpr char Mark[] = "AFC1";

using Bytes = std::shared_ptr<const std::vector<U8>>;

// Three things the shot needs are kept private by the viewer: where the
// window draws the world, which pass the reflection probes are on, and how
// far they dim the lamps around you. An explicit instantiation may name a
// private member, so these hand out the three members without a change to
// headers that nearly every file includes.
template <typename Tag, typename Tag::type Member>
struct Opened
{
    friend typename Tag::type opened(Tag) { return Member; }
};
struct WorldRect
{
    typedef LLRect LLViewerWindow::* type;
    friend type opened(WorldRect);
};
struct RadiancePass
{
    typedef bool LLReflectionMapManager::* type;
    friend type opened(RadiancePass);
};
struct LampScale
{
    typedef F32 LLReflectionMapManager::* type;
    friend type opened(LampScale);
};
template struct Opened<WorldRect, &LLViewerWindow::mWorldViewRectRaw>;
template struct Opened<RadiancePass, &LLReflectionMapManager::mRadiancePass>;
template struct Opened<LampScale, &LLReflectionMapManager::mLightScale>;

// A picture on its way from the graphics card.
struct Slot
{
    GLuint buffer = 0;
    GLsync fence = nullptr;
    U32 width = 0, height = 0;
};

struct Camera
{
    // What the phone last said.
    LLUUID other;
    bool on = false, watching = false, connected = false;
    bool rear = false;                   // flipped: it looks the way you do
    S32 framing = 0;
    F64 toldAt = -100.;
    S32 untold = 0;                      // frames drawn since then

    // The pictures.
    LLPipeline::RenderTargetPack pack;   // the scene, as the pipeline draws it
    LLRenderTarget picture;              // the finished picture: what you see and what is sent
    Slot slots[2];
    bool developed = false, shooting = false, encoding = false;
    bool resting = false;                // on, with nobody looking at its picture just now
    S32 sinceShot = 0, quality = 60;
    F64 shotAt = -100., readAt = -100., usedAt = -100.;
    F64 blockedAt = -1.;                 // since when no picture could be taken; below zero while one can
    F64 refusedAt = -100.;               // when the graphics card last had no room for the pictures

    // Where the camera is.
    LLVector3 focus, toward;
    F32 distance = 1.f;
    bool placed = false;
    F64 placedAt = 0.;
};

// The pictures going out and coming in.
struct Link
{
    LLUUID other;                        // who the exchange runs for
    U32 turn = 0;                        // a new call takes a new turn, and the old exchange ends
    bool running = false;
    Bytes out;                           // your newest picture, not sent yet
    U32 sent = 0, have = 0;              // yours sent so far; the number of their newest one here
    F64 pace = .12;                      // seconds between pictures, as the service asks
    LLPointer<LLViewerTexture> theirs;
    F32 theirShape = .5f;                // their picture's width over its height, as it was sent
    F64 theirAt = -100.;
    F64 retryAt = 0.;                    // an exchange that stopped is not begun again before this
    bool theirCamera = false, theyAnswer = false, theyWatch = false, decoding = false;
    const char* trouble = "";
};

// Neither is ever destroyed: quitting does not wait for them.
Camera& camera() { static Camera* c = new Camera; return *c; }
Link& link() { static Link* l = new Link; return *l; }

bool allowed()
{
    static LLCachedControl<bool> video(gSavedSettings, "AeloFaceCallVideo", true);
    return video();
}

// Whether a call is on, as far as the phone has said lately. One long frame
// is the viewer being busy, not the phone put away: the phone has gone quiet
// when frames were drawn without a word from it, or after a good while.
bool calling(const Camera& c, F64 now)
{
    const F64 quiet = now - c.toldAt;
    return c.other.notNull() && allowed() && (quiet < PhoneQuiet || (c.untold < 4 && quiet < 6.));
}

// Whether a picture of you can be taken this frame.
bool able()
{
    return LLPipeline::sRenderDeferred && !gSnapshot && !gCubeSnapshot && !gTeleportDisplay && !gRestoreGL && !gDisconnected &&
        LLStartUp::getStartupState() == STATE_STARTED && !LLApp::isExiting() && !LLAppViewer::instance()->logoutRequestSent() &&
        gViewerWindow && gPipeline.mRT == &gPipeline.mMainRT && !LLPipeline::sShadowRender && !LLPipeline::sReflectionRender &&
        // In mouselook the viewer does not draw you, and under the Rust picture OpenGL does not draw the world.
        isAgentAvatarValid() && !gAgentCamera.cameraMouselook() && !AeloRenderer::MainView::replacesWorld();
}

void drop(Slot& slot)
{
    if (slot.fence) glDeleteSync(slot.fence);
    if (slot.buffer) glDeleteBuffers(1, &slot.buffer);
    slot = Slot();
}

bool allocate(Camera& c)
{
    // Its sun shadows follow the shadow setting, which may change during a call.
    const bool shadows = LLPipeline::RenderShadowDetail > 0;
    if (c.pack.screen.isComplete() && c.pack.deferredScreen.isComplete() && c.picture.isComplete() &&
        c.pack.shadow[0].isComplete() == shadows && c.pack.shadow[1].isComplete() == shadows) return true;
    release();
    // As the pipeline makes its mirror's pictures: marked as a side view, so
    // the size is kept as asked and nothing of the main view is made again.
    LLPipeline::RenderTargetPack* const main = gPipeline.mRT;
    gCubeSnapshot = true;
    gPipeline.mRT = &c.pack;
    bool made = gPipeline.allocateScreenBufferInternal(Wide, Tall);
    if (made && shadows) made = gPipeline.allocateShadowBuffer(U32(ShadowEdge), U32(ShadowEdge));
    gPipeline.mRT = main;
    gCubeSnapshot = false;
    made = made && c.pack.screen.isComplete() &&
        c.picture.allocate(c.pack.screen.getWidth(), c.pack.screen.getHeight(), GL_RGBA);
    if (!made) release();
    return made;
}

// How many metres the way from one point to another is clear of the land
// and of what is built on it. Nobody's avatar or attachments count.
F32 clearWay(const LLVector3& from, const LLVector3& to)
{
    LLVector4a start, end;
    start.load3(from.mV);
    end.load3(to.mV);
    for (LLViewerRegion* region : LLWorld::getInstance()->getRegionList())
    {
        if (!region) continue;
        for (const U32 kind : {U32(LLViewerRegion::PARTITION_VOLUME), U32(LLViewerRegion::PARTITION_TERRAIN)})
        {
            LLSpatialPartition* part = region->getSpatialPartition(kind);
            if (!part) continue;
            S32 face = -1;
            LLVector4a at;
            if (part->lineSegmentIntersect(start, end, false, false, true, false, &face, &at)) end = at;
        }
    }
    LLVector4a way;
    way.setSub(end, start);
    return way.getLength3().getF32();
}

// Puts the camera in front of your face, a little above it, as a phone held
// at arm's length. It follows your head and turns with you, gently, and
// comes closer rather than stand behind a wall.
bool place(Camera& c, F64 now, LLVector3& eye, LLVector3& aim)
{
    LLVOAvatarSelf* me = gAgentAvatarp;
    if (!me->mHeadp || !me->mPelvisp) return false;
    const S32 framing = llclamp(c.framing, 0, 2);
    const F32 scale = llclamp(me->mBodySize.mV[VZ] / 1.9f, .35f, 3.f);
    const LLVector3 head = me->mHeadp->getWorldPosition();
    const LLVector3 point = c.rear ? head : lerp(head, me->mPelvisp->getWorldPosition(), Down[framing]);
    // Where your face points; never so steep that the picture would tip over.
    LLVector3 facing = LLVector3::x_axis * me->mHeadp->getWorldRotation();
    facing.mV[VZ] = llclamp(facing.mV[VZ], -.35f, .6f);
    if (LLVector3(facing.mV[VX], facing.mV[VY], 0.f).length() < .2f)
    {
        facing = LLVector3::x_axis * me->getRenderRotation();
        facing.mV[VZ] = 0.f;
    }
    if (facing.normalize() < .01f) facing = LLVector3::x_axis;

    const bool fresh = !c.placed || now - c.placedAt > 1. || (point - c.focus).lengthSquared() > 9.f;
    const F32 passed = F32(llclamp(now - c.placedAt, 0., .5));
    c.focus = fresh ? point : lerp(c.focus, point, 1.f - std::exp(-passed / .12f));
    c.toward = fresh ? facing : lerp(c.toward, facing, 1.f - std::exp(-passed / .45f));
    if (c.toward.normalize() < .01f) c.toward = facing;
    if (c.rear)
    {
        // Flipped, the phone looks the way you do from just clear of your
        // face, and stops short of a wall you stand against.
        const F32 held = .32f * scale;
        const F32 open = clearWay(c.focus, c.focus + c.toward * (held + .2f));
        c.distance = llmax(.04f, llmin(held, open - .12f));
        c.placed = true;
        c.placedAt = now;
        eye = c.focus + c.toward * c.distance;
        aim = eye + c.toward * 8.f;
        return true;
    }

    LLVector3 way = c.toward * Away[framing] + LLVector3::z_axis * (Away[framing] * .1f);
    const F32 length = way.normalize() * scale;
    // The check starts clear of your own head.
    const F32 skip = llmin(.25f * scale, length * .4f);
    const F32 open = skip + clearWay(c.focus + way * skip, c.focus + way * length);
    const F32 room = llmax(llmin(length, open - .15f), skip + .05f);
    // It is pulled in at once and let out slowly.
    c.distance = fresh || room < c.distance ? room : c.distance + (room - c.distance) * (1.f - std::exp(-passed / .35f));
    c.placed = true;
    c.placedAt = now;
    eye = c.focus + way * c.distance;
    aim = c.focus;
    return true;
}

// Draws the scene from the camera into the pack, the way the viewer draws a
// mirror's view (see LLViewerWindow::cubeSnapshot), then gives it the colours
// of the main view.
void shoot(Camera& c, const LLVector3& eye, const LLVector3& aim)
{
    LLViewerCamera* view = LLViewerCamera::getInstance();
    const LLViewerCamera kept = LLViewerCamera::instance();
    const glm::mat4 projection = get_current_projection(), modelview = get_current_modelview();
    const S32 occlusion = LLPipeline::sUseOcclusion;
    const bool swaps = gDisplaySwapBuffers, huds = LLPipeline::sShowHUDAttachments;
    const bool interface = gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI);
    LLRect& world = gViewerWindow->*opened(WorldRect());
    const LLRect window = world;
    bool& radiance = gPipeline.mReflectionMapManager.*opened(RadiancePass());
    const bool pass = radiance;
    F32& lamps = gPipeline.mReflectionMapManager.*opened(LampScale());
    const F32 dimmed = lamps;
    LLPipeline::RenderTargetPack* const main = gPipeline.mRT;
    const S32 width = S32(c.pack.screen.getWidth()), height = S32(c.pack.screen.getHeight());

    LLPipeline::sUseOcclusion = 0;
    view->setAspect(F32(width) / F32(height));
    view->setViewNoBroadcast(Lens);
    view->setOrigin(eye);
    view->setNear(.05f);
    view->lookAt(eye, aim, LLVector3::z_axis);
    gPipeline.pushRenderTypeMask();
    if (interface) LLPipeline::toggleRenderDebugFeature(LLPipeline::RENDER_DEBUG_FEATURE_UI);
    LLPipeline::sShowHUDAttachments = false;
    world.set(0, height, width, 0);

    gDisplaySwapBuffers = false;
    // The probes light the scene as they light the main view, whichever pass
    // they are on, and the lamps around you shine as they do there.
    radiance = true;
    lamps = 1.f;
    c.shooting = true;
    gCubeSnapshot = true;
    gPipeline.mRT = &c.pack;
    display_cube_face();
    {
        // The scene is in linear light; this is the main view's own last step.
        LLGLDepthTest depth(GL_FALSE, GL_FALSE);
        LLGLDisable blend(GL_BLEND);
        LLGLDisable cull(GL_CULL_FACE);
        gGL.setColorMask(true, true);
        static LLCachedControl<bool> hdr(gSavedSettings, "RenderHDREnabled", true);
        if (gGLManager.mGLVersion > 4.05f && hdr()) gPipeline.tonemap(&c.pack.screen, &c.picture, true);
        else gPipeline.gammaCorrect(&c.pack.screen, &c.picture);
        LLVertexBuffer::unbind();
    }
    gPipeline.mRT = main;
    gCubeSnapshot = false;
    c.shooting = false;
    radiance = pass;
    lamps = dimmed;
    gDisplaySwapBuffers = swaps;

    if (interface && !gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI))
        LLPipeline::toggleRenderDebugFeature(LLPipeline::RENDER_DEBUG_FEATURE_UI);
    gPipeline.popRenderTypeMask();
    LLPipeline::sShowHUDAttachments = huds;
    gPipeline.resetDrawOrders();
    world = window;
    *view = kept;
    set_current_modelview(modelview);
    set_current_projection(projection);
    gViewerWindow->setup3DViewport();
    LLPipeline::sUseOcclusion = occlusion;
}

// The picture is made solid (the scene keeps its glow there) and, when one
// is due to be sent, a copy starts on its way off the graphics card.
void finish(Camera& c, bool copy)
{
    c.picture.bindTarget();
    gGL.setColorMask(false, true);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    c.picture.clear(GL_COLOR_BUFFER_BIT);
    gGL.setColorMask(true, true);
    glClearColor(0.f, 0.f, 0.f, 0.f);
    Slot* slot = nullptr;
    for (Slot& each : c.slots) if (!each.fence && !slot) slot = &each;
    if (copy && slot)
    {
        const U32 width = c.picture.getWidth(), height = c.picture.getHeight();
        GLint bound = 0, alignment = 4, rowLength = 0, skipRows = 0, skipPixels = 0;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &bound);
        glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
        glGetIntegerv(GL_PACK_ROW_LENGTH, &rowLength);
        glGetIntegerv(GL_PACK_SKIP_ROWS, &skipRows);
        glGetIntegerv(GL_PACK_SKIP_PIXELS, &skipPixels);
        if (slot->buffer && (slot->width != width || slot->height != height)) drop(*slot);
        if (!slot->buffer)
        {
            glGenBuffers(1, &slot->buffer);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, slot->buffer);
            glBufferData(GL_PIXEL_PACK_BUFFER, GLsizeiptr(width) * height * 3, nullptr, GL_STREAM_READ);
            slot->width = width;
            slot->height = height;
        }
        else glBindBuffer(GL_PIXEL_PACK_BUFFER, slot->buffer);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glPixelStorei(GL_PACK_ROW_LENGTH, 0);
        glPixelStorei(GL_PACK_SKIP_ROWS, 0);
        glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
        glReadPixels(0, 0, GLsizei(width), GLsizei(height), GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        slot->fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(bound));
        glPixelStorei(GL_PACK_ALIGNMENT, alignment);
        glPixelStorei(GL_PACK_ROW_LENGTH, rowLength);
        glPixelStorei(GL_PACK_SKIP_ROWS, skipRows);
        glPixelStorei(GL_PACK_SKIP_PIXELS, skipPixels);
    }
    c.picture.flush();
}

// Copies that have arrived are packed as JPEG on a worker thread, one at a
// time, and handed to the link. The quality follows the size, so a busy
// scene does not send much more than a plain one.
void collect(Camera& c)
{
    for (Slot& slot : c.slots)
    {
        if (!slot.fence) continue;
        const GLenum state = glClientWaitSync(slot.fence, 0, 0);
        if (state == GL_TIMEOUT_EXPIRED) continue;
        glDeleteSync(slot.fence);
        slot.fence = nullptr;
        if (state == GL_WAIT_FAILED || c.encoding) continue;
        const auto main = LL::WorkQueue::getInstance("mainloop");
        const auto worker = LL::WorkQueue::getInstance("General");
        if (!main || !worker) continue;
        LLPointer<LLImageRaw> raw = new LLImageRaw(U16(slot.width), U16(slot.height), 3);
        if (raw->isBufferInvalid()) continue;
        GLint bound = 0;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &bound);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
        const void* data = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, raw->getDataSize(), GL_MAP_READ_BIT);
        if (data) std::memcpy(raw->getData(), data, size_t(raw->getDataSize()));
        const bool copied = data && glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(bound));
        if (!copied) continue;
        const S32 quality = c.quality;
        const U32 turn = link().turn;
        c.encoding = main->postTo(worker, [raw, quality]() -> Bytes
        {
            LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
            jpeg->setEncodeQuality(quality);
            if (!jpeg->encode(raw, 0.f) || jpeg->getDataSize() <= 0) return {};
            return std::make_shared<const std::vector<U8>>(jpeg->getData(), jpeg->getData() + jpeg->getDataSize());
        }, [turn](const Bytes& jpeg)
        {
            Camera& c = camera();
            c.encoding = false;
            if (!jpeg) return;
            if (jpeg->size() > 18 * 1024) c.quality = llmax(34, c.quality - 6);
            else if (jpeg->size() < 11 * 1024) c.quality = llmin(72, c.quality + 3);
            if (link().turn == turn && jpeg->size() <= MostBytes) link().out = jpeg;
        });
    }
}

// Fills (0, 0) to (width, height) with the middle of a picture whose width
// is shape times its height.
void cover(F32 shape, S32 width, S32 height, F32 alpha, bool mirrored)
{
    F32 across = 1.f, up = 1.f;
    const F32 place = F32(width) / F32(height);
    if (place > shape) up = shape / place;
    else across = place / shape;
    const F32 left = .5f - across * .5f, right = .5f + across * .5f, bottom = .5f - up * .5f, top = .5f + up * .5f;
    const F32 u0 = mirrored ? right : left, u1 = mirrored ? left : right, w = F32(width), h = F32(height);
    gGL.color4f(1.f, 1.f, 1.f, alpha);
    gGL.begin(LLRender::TRIANGLES);
    gGL.texCoord2f(u0, bottom); gGL.vertex2f(0.f, 0.f);
    gGL.texCoord2f(u1, bottom); gGL.vertex2f(w, 0.f);
    gGL.texCoord2f(u1, top);    gGL.vertex2f(w, h);
    gGL.texCoord2f(u0, bottom); gGL.vertex2f(0.f, 0.f);
    gGL.texCoord2f(u1, top);    gGL.vertex2f(w, h);
    gGL.texCoord2f(u0, top);    gGL.vertex2f(0.f, h);
    gGL.end();
    gGL.flush();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// ---------------------------------------------------------------- the link
void put32(U8* at, U32 value)
{
    for (S32 i = 0; i < 4; ++i) at[i] = U8(value >> (8 * i));
}
U32 get32(const U8* at)
{
    return U32(at[0]) | U32(at[1]) << 8 | U32(at[2]) << 16 | U32(at[3]) << 24;
}

// One of their pictures, opened.
struct Opening
{
    LLPointer<LLImageRaw> image;
    F32 shape = .5f;
};

// One of their pictures becomes the texture the phone draws.
void show(U32 turn, const Bytes& bytes)
{
    const auto main = LL::WorkQueue::getInstance("mainloop");
    const auto worker = LL::WorkQueue::getInstance("General");
    Link& l = link();
    if (l.decoding || !main || !worker) return;
    l.decoding = main->postTo(worker, [bytes]() -> Opening
    {
        LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
        U8* packed = jpeg->allocateData(S32(bytes->size()));
        if (!packed) return {};
        std::memcpy(packed, bytes->data(), bytes->size());
        // The picture came from another computer: its size is checked before it is opened.
        if (!jpeg->updateData() || jpeg->getComponents() != 3 || jpeg->getWidth() < 16 || jpeg->getWidth() > 640 ||
            jpeg->getHeight() < 16 || jpeg->getHeight() > 720) return {};
        Opening got;
        got.image = new LLImageRaw;
        if (!jpeg->decode(got.image, 0.f) || got.image->isBufferInvalid() || got.image->getComponents() != 3 ||
            got.image->getWidth() < 16 || got.image->getHeight() < 16) return {};
        got.shape = F32(got.image->getWidth()) / F32(got.image->getHeight());
        // A texture's sides are powers of two. Aelo's own pictures already are;
        // one of another size is fitted to that, and drawn in its own shape.
        if (!got.image->scale(S32(Wide), S32(Tall)) || got.image->isBufferInvalid()) return {};
        return got;
    }, [turn](const Opening& got)
    {
        const LLPointer<LLImageRaw>& image = got.image;
        Link& l = link();
        l.decoding = false;
        if (l.turn != turn || image.isNull()) return;
        if (l.theirs.isNull() || !l.theirs->hasGLTexture() || l.theirs->getWidth() != image->getWidth() ||
            l.theirs->getHeight() != image->getHeight() ||
            !l.theirs->setSubImage(image.get(), 0, 0, image->getWidth(), image->getHeight()))
        {
            l.theirs = LLViewerTextureManager::getLocalTexture(image.get(), false);
            if (l.theirs.isNull() || !l.theirs->hasGLTexture()) { l.theirs = nullptr; return; }
            l.theirs->setAddressMode(LLTexUnit::TAM_CLAMP);
            l.theirs->setFilteringOption(LLTexUnit::TFO_BILINEAR);
        }
        l.theirShape = llclamp(got.shape, .2f, 5.f);
        l.theirAt = LLFrameTimer::getElapsedSeconds();
    });
}

// Sends your newest picture and takes theirs, over and over, for as long as
// the phone says the call is on. Each send asks the service for their newest
// picture in return, so the two of you keep the same pace.
void exchange(U32 turn, LLUUID other, std::string address, std::string token)
{
    auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("AeloFaceCall", LLCore::HttpRequest::DEFAULT_POLICY_ID);
    auto request = std::make_shared<LLCore::HttpRequest>();
    auto headers = std::make_shared<LLCore::HttpHeaders>();
    headers->append("Content-Type", "application/octet-stream");
    headers->append("Accept", "application/octet-stream");
    headers->append("Authorization", "Bearer " + token);
    auto options = std::make_shared<LLCore::HttpOptions>();
    options->setTimeout(8);
    options->setTransferTimeout(8);
    options->setRetries(0);
    options->setUseRetryAfter(false);
    options->setSSLVerifyPeer(true);
    options->setSSLVerifyHost(true);
    options->setFollowRedirects(false);

    F32 wait = 0.f;
    S32 failures = 0;
    while (true)
    {
        if (wait > 0.f) llcoro::suspendUntilTimeout(wait);
        Link& l = link();
        Camera& c = camera();
        F64 now = LLFrameTimer::getElapsedSeconds();
        if (l.turn != turn) break;
        // The phone was put away, or video was switched off: one last word
        // tells them your camera is off, so they are not left waiting for it.
        const bool leaving = !calling(c, now) || !c.connected || c.other != other;

        // Your camera counts as on only while pictures of you can be taken,
        // and a picture is sent only while they are looking.
        const bool filming = !leaving && c.on && (c.blockedAt < 0. || now - c.blockedAt < 2.);
        const Bytes frame = filming && l.theyWatch ? l.out : Bytes();
        l.out.reset();
        U8 head[32] = {};
        std::memcpy(head, Mark, 4);
        std::memcpy(head + 4, other.mData, UUID_BYTES);
        put32(head + 20, frame ? l.sent + 1 : 0);
        put32(head + 24, l.have);
        head[28] = U8((filming ? 1 : 0) | (!leaving && c.watching ? 2 : 0));
        LLCore::BufferArray::ptr_t body(new LLCore::BufferArray);
        body->append(head, sizeof(head));
        if (frame) body->append(frame->data(), frame->size());

        const F64 asked = now;
        const LLSD result = adapter->postRawAndSuspend(request, address + "/v1/face-call/frame", body, options, headers);
        // Much may have changed while it was away.
        Link& after = link();
        if (after.turn != turn || leaving) break;
        now = LLFrameTimer::getElapsedSeconds();
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        const LLSD::Binary& reply = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
        if (!status || reply.size() < 12 || std::memcmp(reply.data(), Mark, 4) != 0)
        {
            const S32 code = status.isHttpStatus() ? S32(status.getType()) : 0;
            after.theyAnswer = after.theyWatch = false;
            // Signed out, or one of you does not want the other: nothing more is sent for this call.
            if (code == 401 || code == 403)
            {
                after.trouble = code == 401 ? "Sign in to Aelo to share your camera" : "Video is off for this call";
                after.retryAt = now + (code == 401 ? 20. : 3600.);
                break;
            }
            // A service that does not pass pictures on (an older one): the
            // call goes on as it did before there was video, with no word of it.
            if (code == 400 || code == 404 || code == 405 || code == 413 || code == 415)
            {
                after.trouble = "";
                after.retryAt = now + 600.;
                break;
            }
            ++failures;
            if (code == 429)
            {
                // Two others were being served at that moment: again shortly.
                after.trouble = failures > 6 ? "Video is busy right now" : "";
                wait = .25f + .07f * F32(failures % 5);
            }
            else if (code == 503)
            {
                // The service has video switched off, or has no room for more callers.
                after.trouble = "Video is busy right now";
                wait = llmin(60.f, 6.f * F32(1 << llmin(failures - 1, 4)));
            }
            else
            {
                after.trouble = failures > 2 ? "Video is reconnecting" : "";
                wait = llmin(8.f, .5f * F32(1 << llmin(failures, 4)));
            }
            continue;
        }
        failures = 0;
        after.trouble = "";
        if (frame) ++after.sent;
        const U32 number = get32(reply.data() + 4);
        after.pace = llclamp(F64(U32(reply[8]) | U32(reply[9]) << 8) / 1000., .06, 2.);
        after.theirCamera = (reply[10] & 1) != 0;
        after.theyAnswer = (reply[10] & 2) != 0;
        after.theyWatch = (reply[10] & 4) != 0;
        if (number && number != after.have && reply.size() > 12 && reply.size() - 12 <= MostBytes && !after.decoding)
        {
            after.have = number;
            show(turn, std::make_shared<const std::vector<U8>>(reply.begin() + 12, reply.end()));
        }
        wait = F32(llmax(.02, after.pace - (now - asked)));
    }
    Link& l = link();
    if (l.turn != turn) return;
    l.running = false;
    l.theyAnswer = l.theyWatch = false;
}

void start(Link& l, const LLUUID& other)
{
    const std::string address = AurexaShopAPI::endpoint(), token = AurexaShopAccount::token();
    // Begun again with the same person, their last picture stays until the next one comes.
    const bool again = l.other == other;
    ++l.turn;
    l.other = other;
    l.out.reset();
    l.sent = l.have = 0;
    if (!again)
    {
        l.theirs = nullptr;
        l.theirAt = -100.;
    }
    l.theirCamera = l.theyAnswer = l.theyWatch = false;
    l.trouble = "";
    l.running = !address.empty() && !token.empty() && token.size() <= 256 && token.find_first_of("\r\n") == std::string::npos;
    if (!l.running)
    {
        l.trouble = "Sign in to Aelo to share your camera";
        l.retryAt = LLFrameTimer::getElapsedSeconds() + 10.;
        return;
    }
    const U32 turn = l.turn;
    LLCoros::instance().launch("AeloFaceCall", [turn, other, address, token]()
    {
        try { exchange(turn, other, address, token); }
        catch (const LLCoros::Stop&) { throw; }
        catch (const std::exception&)
        {
            Link& l = link();
            if (l.turn != turn) return;
            l.running = false;
            l.theyAnswer = l.theyWatch = false;
            l.retryAt = LLFrameTimer::getElapsedSeconds() + 10.;
        }
    });
}
}

void call(const LLUUID& other, bool on, S32 framing, bool watching, bool connected)
{
    Camera& c = camera();
    Link& l = link();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (other.isNull()) { hangUp(); return; }
    c.on = on;
    c.framing = framing;
    c.watching = watching;
    c.connected = connected;
    c.toldAt = now;
    c.untold = 0;
    if (c.other != other)
    {
        c.other = other;
        c.placed = false;
        c.developed = false;
    }
    if (l.other != other) l.retryAt = 0.;
    if (connected && allowed() && (l.other != other || !l.running) && now >= l.retryAt) start(l, other);
}

void flip(bool rear)
{
    Camera& c = camera();
    if (c.rear == rear) return;
    c.rear = rear;
    // It starts afresh on the other side, with no old picture of the first.
    c.placed = false;
    c.developed = false;
}

void hangUp()
{
    Camera& c = camera();
    Link& l = link();
    c.other.setNull();
    c.toldAt = -100.;
    c.connected = false;
    c.placed = c.developed = false;
    ++l.turn;
    l.other.setNull();
    l.running = false;
    l.out.reset();
    l.theirs = nullptr;
    l.theirAt = -100.;
    l.theirCamera = l.theyAnswer = l.theyWatch = false;
    l.trouble = "";
    l.retryAt = 0.;
}

void film()
{
    Camera& c = camera();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (c.untold < 1000) ++c.untold;
    if (c.slots[0].fence || c.slots[1].fence) collect(c);
    // Nobody is filmed for nobody: you see the picture on the call's screen, or they do.
    c.resting = calling(c, now) && c.on && !(c.watching || link().theyWatch);
    if (!calling(c, now) || !c.on || c.resting)
    {
        c.developed = false;
        c.placed = false;
        c.blockedAt = -1.;
        // Some time after a call, what it kept on the graphics card is let go.
        if (c.picture.isComplete() && now - c.usedAt > 20.) release();
        return;
    }
    c.usedAt = now;
    // A picture costs about half of what the main view does, so one is taken
    // on every third frame at most, and no more than twelve times a second;
    // at once, though, when the last one is a second old.
    if ((++c.sinceShot < 3 && now - c.shotAt < 1.) || now - c.shotAt < 1. / 12.) return;
    LLVector3 eye, aim;
    bool can = able() && now - c.refusedAt >= 2.;
    if (can && !allocate(c))
    {
        // The graphics card had no room for the pictures: it is not asked again at once.
        c.refusedAt = now;
        can = false;
    }
    if (!can || !place(c, now, eye, aim))
    {
        // In mouselook, say. Two seconds of this and they are told your camera is off.
        if (c.blockedAt < 0.) c.blockedAt = now;
        return;
    }
    c.blockedAt = -1.;
    c.sinceShot = 0;
    c.shotAt = now;
    shoot(c, eye, aim);
    // A copy leaves for the other viewer as often as the service takes them.
    const bool due = link().running && link().theyWatch && !link().out && !c.encoding && now - c.readAt >= link().pace * .9;
    if (due) c.readAt = now;
    finish(c, due);
    c.developed = true;
}

F32 reach()
{
    return camera().shooting ? llmin(Reach, llmax(32.f, gAgentCamera.mDrawDistance)) : 0.f;
}

void release()
{
    Camera& c = camera();
    c.pack.screen.release();
    c.pack.deferredScreen.release();
    c.pack.deferredLight.release();
    for (LLRenderTarget& shadow : c.pack.shadow) shadow.release();
    c.picture.release();
    for (Slot& slot : c.slots) drop(slot);
    c.developed = false;
}

bool drawYou(S32 width, S32 height, F32 alpha)
{
    Camera& c = camera();
    if (width < 8 || height < 8 || !c.developed || !c.picture.isComplete() ||
        LLFrameTimer::getElapsedSeconds() - c.shotAt > 1.5) return false;
    gGL.flush();
    gGL.getTexUnit(0)->bind(&c.picture);
    gGL.getTexUnit(0)->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
    gGL.getTexUnit(0)->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
    cover(F32(c.picture.getWidth()) / F32(llmax(1U, c.picture.getHeight())), width, height, alpha, !c.rear);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    return true;
}

bool drawThem(S32 width, S32 height, F32 alpha)
{
    Link& l = link();
    if (width < 8 || height < 8 || l.theirs.isNull() || !l.theirs->hasGLTexture() ||
        LLFrameTimer::getElapsedSeconds() - l.theirAt > TheirsFresh) return false;
    gGL.flush();
    gGL.getTexUnit(0)->bind(l.theirs.get());
    cover(l.theirShape, width, height, alpha, false);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    return true;
}

bool themHere()
{
    const Link& l = link();
    return l.running && l.theyAnswer;
}

bool themOff()
{
    return themHere() && !link().theirCamera;
}

const char* trouble()
{
    return link().trouble;
}
}
