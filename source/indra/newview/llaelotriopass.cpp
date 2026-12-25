// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llaelotriopass.h"
#include "llaelophotostudio.h"
#include "llaelosidekickart.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llenvironment.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "lljoint.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "llui.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewerdisplay.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llworld.h"
#include "pipeline.h"

extern bool gCubeSnapshot;
extern bool gSnapshot;

#include <glm/gtc/type_ptr.hpp>

namespace AeloTrio
{
namespace
{
const char* const NAMES[THEMES] = {"Frequency", "Chroma", "Ghostlight", "Meridian", "Papercraft"};
const char* const FILES[THEMES] = {"interface/aelofrequency.glsl", "interface/aelochroma.glsl", "interface/aeloghostlight.glsl",
    "interface/aelomeridian.glsl", "interface/aelopapercraft.glsl"};
// A sheet of paintings the shader reads from, if it does.
const char* const SHEETS[THEMES] = {nullptr, "aurexa/signature/chroma-pool.png", "aurexa/signature/ghostlight-set.png",
    "aurexa/signature/meridian-sky.png", "aurexa/signature/papercraft-stage.png"};
enum Kind { COPY, SOFT, SCENE, KINDS }; // a picture onto another; the distances half as large; everything
struct Made { LLGLSLShader kinds[KINDS]; bool done = false, failed = false; };
struct State
{
    Made made[THEMES];
    int level = 1;
    bool loaded = false;
    Show now;
    S32 shown = -100;   // the frame the HUD last asked in
    S32 drawn = -100;   // and the one it was last drawn in
    LLRenderTarget picture, distance, kept;
    bool want = false, have = false;
    Seen seen;
    // One small patch of the picture on its way to us. Nobody waits for it.
    struct Asked { GLuint buffer = 0; GLsync fence = nullptr; bool want = false; F32 x = 0.f, y = 0.f, wx = 0.f, wy = 0.f, apart = 4.f; S32 w = 0, h = 0, cx = 0, cy = 0; } asked;
    Taste taste;
    AeloSidekickArt::Flight::Plate art[THEMES] = {{"aurexa/signature/frequency-booth.png"}, {"aurexa/signature/chroma-pool.png"}, {"aurexa/signature/ghostlight-set.png"},
        {"aurexa/signature/meridian-sky.png"}, {"aurexa/signature/papercraft-stage.png"}};
};
// Never destroyed: release() lets go of its graphics objects well before exit.
State& state() { static State* all = new State; return *all; }

const LLStaticHashedString uView("uView"), uSize("uSize"), uV("uV"), uBack("uBack"), uEye("uEye"), uFeet("uFeet"), uYou("uYou"), uMore("uMore");

bool mainPass()
{
    return !gCubeSnapshot && !LLPipeline::sShadowRender && !LLPipeline::sReflectionRender && !LLPipeline::sImpostorRender &&
        !LLPipeline::sRenderingHUDs && gPipeline.mRT == &gPipeline.mMainRT && !gPipeline.mHeroProbeManager.isMirrorPass() &&
        LLViewerCamera::sCurCameraID == LLViewerCamera::CAMERA_WORLD;
}
bool wanted() { return S32(LLFrameTimer::getFrameCount()) - state().shown <= 3 && !gUseWireframe && !AeloPhoto::cameraMode(); }

void prepare(Theme theme)
{
    State& s = state();
    Made& m = s.made[theme];
    if (!s.loaded || m.done || m.failed) return;
    // The viewer keeps finished shaders. The text of this one is part of the key.
    llifstream file(LLViewerShaderMgr::instance()->getShaderDirPrefix() + "1/" + FILES[theme], std::ios::in | std::ios::binary);
    std::uint32_t key = 2166136261u;
    for (std::istreambuf_iterator<char> at(file), end; at != end; ++at) key = (key ^ static_cast<unsigned char>(*at)) * 16777619u;
    for (S32 i = 0; i < KINDS; ++i)
    {
        LLGLSLShader& p = m.kinds[i];
        p.mName = std::string("Aelo ") + NAMES[theme] + (i == COPY ? " copy" : i == SOFT ? " distance" : " world");
        p.mShaderFiles = {{FILES[theme], GL_VERTEX_SHADER}, {FILES[theme], GL_FRAGMENT_SHADER}};
        p.mShaderLevel = s.level;
        p.clearPermutations();
        p.addPermutation("TRIO_KIND", std::to_string(i));
        p.addPermutation("TRIO_SOURCE", std::to_string(key));
        if (p.createShader()) continue;
        for (LLGLSLShader& each : m.kinds) if (each.mProgramObject) each.unload();
        m.failed = true;
        LL_WARNS("Aelo") << NAMES[theme] << " cannot be drawn on this machine" << LL_ENDL;
        return;
    }
    m.done = true;
}

void releaseTargets()
{
    State& s = state();
    s.picture.release(); s.distance.release(); s.kept.release();
    s.want = s.have = false;
}
bool sized(LLRenderTarget& t, U32 w, U32 h, U32 format, bool mips)
{
    if (t.isComplete() && t.getWidth() == w && t.getHeight() == h) return true;
    t.release();
    return t.allocate(w, h, format, false, LLTexUnit::TT_TEXTURE, mips ? LLTexUnit::TMG_AUTO : LLTexUnit::TMG_NONE);
}
void triangle() { gPipeline.mScreenTriangleVB->setBuffer(); glDrawArrays(GL_TRIANGLES, 0, 3); }

glm::mat4 lens()
{
    // The one the picture was really drawn through; see llaelophotofx.cpp.
    const glm::mat4 drawn = get_current_projection();
    if (std::abs(drawn[2][3] + 1.f) < .001f && drawn[1][1] > 0.f && std::isfinite(drawn[2][2])) return drawn;
    return glm::make_mat4((const F32*)LLViewerCamera::instance().getProjection().mMatrix);
}
struct Body { LLVector3 feet; F32 size = 0.f; };
Body bodyNow()
{
    Body body;
    if (!isAgentAvatarValid() || gAgentAvatarp->isDead() || gAgentCamera.cameraMouselook()) return body;
    auto* pelvis = gAgentAvatarp->getJoint("mPelvis");
    if (!pelvis) return body;
    const LLVector3 at = pelvis->getWorldPosition();
    const F32 size = llclamp(gAgentAvatarp->mBodySize.mV[VZ] / 1.9f, .25f, 4.f);
    F32 lowest = at.mV[VZ] - .4f * size;
    for (const char* name : {"mAnkleLeft", "mAnkleRight", "mToeLeft", "mToeRight"})
        if (auto* joint = gAgentAvatarp->getJoint(name)) lowest = llmin(lowest, joint->getWorldPosition().mV[VZ] - .05f * size);
    if (!at.isFinite() || !std::isfinite(lowest)) return body;
    body.feet.set(at.mV[VX], at.mV[VY], lowest);
    body.size = size;
    return body;
}

struct View { F32 left, top, width, height, px; };
void forget(State::Asked& a)
{
    if (a.fence) glDeleteSync(a.fence);
    if (a.buffer) glDeleteBuffers(1, &a.buffer);
    a = State::Asked();
}
void sip(LLRenderTarget& source, const View& v)
{
    State& s = state();
    State::Asked& a = s.asked;
    if (!a.want && !a.fence) return;
    // Something else may have left a buffer or a stride behind.
    GLint buffer = 0, stride = 0, skipX = 0, skipY = 0, alignment = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &buffer);
    if (a.fence)
    {
        const GLenum done = glClientWaitSync(a.fence, 0, 0);
        if (done == GL_TIMEOUT_EXPIRED) return;
        glDeleteSync(a.fence); a.fence = nullptr;
        if (done != GL_WAIT_FAILED)
        {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, a.buffer);
            if (const void* pixels = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, a.w * a.h * 4, GL_MAP_READ_BIT))
            {
                const S32 count = s.taste.count + 1;
                s.taste = judge(static_cast<const U8*>(pixels), a.w, a.h, a.cx, a.cy, a.apart);
                s.taste.count = count; s.taste.x = a.x; s.taste.y = a.y;
                glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            }
            glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(buffer));
        }
    }
    if (!a.want) return;
    a.want = false;
    const S32 w = S32(source.getWidth()), h = S32(source.getHeight()), side = llmin(llclamp(S32(36.f / v.px) + 3, 9, 160), llmin(w, h));
    const S32 x = llfloor((a.wx - v.left) / v.width * F32(w)), y = llfloor((1.f - (a.wy - v.top) / v.height) * F32(h));
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    const S32 left = llclamp(x - side / 2, 0, w - side), low = llclamp(y - side / 2, 0, h - side);
    a.x = a.wx; a.y = a.wy; a.w = a.h = side; a.cx = x - left; a.cy = y - low; a.apart = 4.f / v.px;
    glGetIntegerv(GL_PACK_ROW_LENGTH, &stride); glGetIntegerv(GL_PACK_SKIP_PIXELS, &skipX); glGetIntegerv(GL_PACK_SKIP_ROWS, &skipY); glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
    if (!a.buffer) glGenBuffers(1, &a.buffer);
    source.bindTarget();
    glBindBuffer(GL_PIXEL_PACK_BUFFER, a.buffer);
    glBufferData(GL_PIXEL_PACK_BUFFER, side * side * 4, nullptr, GL_STREAM_READ);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0); glPixelStorei(GL_PACK_SKIP_PIXELS, 0); glPixelStorei(GL_PACK_SKIP_ROWS, 0); glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(left, low, side, side, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glPixelStorei(GL_PACK_ALIGNMENT, alignment); glPixelStorei(GL_PACK_SKIP_ROWS, skipY); glPixelStorei(GL_PACK_SKIP_PIXELS, skipX); glPixelStorei(GL_PACK_ROW_LENGTH, stride);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(buffer));
    source.flush();
    a.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
}
// One spot of the region on the plan. metre: how many units one metre has there.
bool land(const glm::mat4& project, const View& v, const Show::Spot& at, F32* to)
{
    const LLVector3 p = gAgent.getPosAgentFromGlobal(LLVector3d(at.x, at.y, at.z));
    const glm::vec4 here = project * glm::vec4(p.mV[0], p.mV[1], p.mV[2], 1.f), above = project * glm::vec4(p.mV[0], p.mV[1], p.mV[2] + 1.f, 1.f);
    if (!p.isFinite() || here.w < .3f || above.w < .05f) { to[0] = to[1] = to[2] = to[3] = 0.f; return false; }
    to[0] = v.left + (here.x / here.w * .5f + .5f) * v.width;
    to[1] = v.top + (.5f - here.y / here.w * .5f) * v.height;
    // As tall as something that faces you, however far you look down on it.
    to[2] = std::abs(lens()[1][1]) / here.w * .5f * v.height;
    to[3] = here.w;
    return true;
}
View viewNow(const Show& now, U32 h)
{
    const auto& scale = LLUI::getScaleFactor();
    const LLRect world = gViewerWindow->getWorldViewRectRaw();
    const F32 k = llmax(.05f, now.scale), H = now.height * k;
    const F32 width = llmax(1.f, F32(world.getWidth()) / scale.mV[VX]), height = llmax(1.f, F32(world.getHeight()) / scale.mV[VY]);
    return {F32(world.mLeft) / scale.mV[VX] / k, (H - F32(world.mTop) / scale.mV[VY]) / k, width / k, height / k, height / (k * F32(llmax(1u, h)))};
}
glm::mat4 projection() { return lens() * glm::make_mat4((const F32*)LLViewerCamera::instance().getModelview().mMatrix); }
struct Eye { glm::mat4 back; LLVector3 at; Body body; F32 far_; };
void common(LLGLSLShader& p, const View& v, const Eye& eye)
{
    const State& s = state();
    p.uniform4f(uView, v.left, v.top, v.width, v.height);
    p.uniform4f(uSize, s.now.width, s.now.height, v.px, s.now.time);
    p.uniform4fv(uV, U32(s.now.used), &s.now.v[0][0]);
    p.uniformMatrix4fv(uBack, 1, GL_FALSE, glm::value_ptr(eye.back));
    p.uniform4f(uEye, eye.at.mV[0], eye.at.mV[1], eye.at.mV[2], eye.far_);
    p.uniform4f(uFeet, eye.body.feet.mV[0], eye.body.feet.mV[1], eye.body.feet.mV[2], eye.body.size);
    p.uniform4f(uYou, s.seen.x, s.seen.y, s.seen.tall, s.seen.here ? 1.f : 0.f);
    p.uniform4f(uMore, s.seen.horizon, s.have ? 1.f : 0.f, s.seen.sunX, s.seen.sunY);
}
void copy(LLGLSLShader& p, LLRenderTarget& from, LLRenderTarget& to)
{
    to.bindTarget();
    p.bind();
    p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &from, false, LLTexUnit::TFO_BILINEAR);
    triangle();
    p.unbind();
    to.flush();
}

bool draw(LLRenderTarget& source, LLRenderTarget& target)
{
    State& s = state();
    Made& m = s.made[s.now.theme];
    const U32 w = source.getWidth(), h = source.getHeight();
    const LLUIImagePtr art = SHEETS[s.now.theme] ? s.art[s.now.theme].get() : LLUIImagePtr();
    if (!w || !h || (SHEETS[s.now.theme] && art.isNull())) return false;

    const View view = viewNow(s.now, h);

    // Where you, the horizon and the sun are in the picture.
    const glm::mat4 project = projection();
    Eye eye{glm::inverse(project), LLViewerCamera::getInstance()->getOrigin(), bodyNow(), 4.f};
    s.seen = Seen();
    const auto place = [&](const glm::vec4& p, F32& x, F32& y) { x = view.left + (p.x / p.w * .5f + .5f) * view.width; y = view.top + (.5f - p.y / p.w * .5f) * view.height; };
    if (eye.body.size > 0.f)
    {
        const LLVector3& f = eye.body.feet;
        const glm::vec4 foot = project * glm::vec4(f.mV[0], f.mV[1], f.mV[2], 1.f), crown = project * glm::vec4(f.mV[0], f.mV[1], f.mV[2] + 1.95f * eye.body.size, 1.f);
        eye.far_ = llclamp(dist_vec(eye.at, f + LLVector3(0.f, 0.f, eye.body.size)), .8f, 60.f);
        const LLVector3d stands = gAgent.getPosGlobalFromAgent(f);
        s.seen.feet = {stands.mdV[VX], stands.mdV[VY], stands.mdV[VZ]};
        s.seen.size = eye.body.size;
        if (foot.w > .05f && crown.w > .05f)
        {
            place(foot, s.seen.x, s.seen.y);
            s.seen.tall = llclamp(std::abs(crown.y / crown.w - foot.y / foot.w) * .5f * view.height, 10.f, 4.f * view.height);
            s.seen.here = true;
            s.seen.away = eye.far_;
        }
    }
    LLVector3 look = LLViewerCamera::getInstance()->getAtAxis();
    look.mV[VZ] = 0.f;
    if (look.normalize() > .02f)
    {
        F32 x = 0.f;
        const LLVector3 there = eye.at + look * 4000.f;
        if (const glm::vec4 p = project * glm::vec4(there.mV[0], there.mV[1], there.mV[2], 1.f); p.w > .05f) place(p, x, s.seen.horizon);
    }
    s.seen.horizon = llclamp(s.seen.horizon, view.top - 2.f * view.height, view.top + 3.f * view.height);
    const LLVector3 sun = LLEnvironment::instance().getLightDirection();
    if (sun.isFinite() && sun.magVecSquared() > .1f)
    {
        const LLVector3 there = eye.at + sun * 4000.f;
        if (const glm::vec4 p = project * glm::vec4(there.mV[0], there.mV[1], there.mV[2], 1.f); p.w > .05f) { place(p, s.seen.sunX, s.seen.sunY); s.seen.sun = true; }
    }

    for (S32 i = 0; i < s.now.spots; ++i) land(project, view, s.now.spot[i], s.now.v[s.now.to + i]);

    gGL.flush();
    LLVertexBuffer::unbind();
    LLGLDepthTest noDepth(GL_FALSE, GL_FALSE);
    LLGLDisable noCull(GL_CULL_FACE), noScissor(GL_SCISSOR_TEST), noStencil(GL_STENCIL_TEST), noBlend(GL_BLEND);
    gGL.setColorMask(true, true);

    if (s.want && sized(s.kept, w, h, GL_RGB10_A2, s.now.mips)) { copy(m.kinds[COPY], source, s.kept); s.have = true; }
    s.want = false;
    const bool soft = s.now.soft && sized(s.picture, llmax(16u, w / 2), llmax(16u, h / 2), GL_RGB10_A2, true);
    if (soft) copy(m.kinds[COPY], source, s.picture);
    const bool deep = s.now.depth && sized(s.distance, llmax(16u, w / 2), llmax(16u, h / 2), GL_RGBA16F, true);
    if (deep)
    {
        LLGLSLShader& p = m.kinds[SOFT];
        s.distance.bindTarget();
        p.bind(); common(p, view, eye);
        p.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gPipeline.mRT->deferredScreen, true, LLTexUnit::TFO_POINT);
        triangle();
        p.unbind();
        s.distance.flush();
    }

    sip(source, view);

    target.bindTarget();
    if (s.now.boxes > 0)
    {
        LLGLSLShader& whole = m.kinds[COPY];
        whole.bind();
        whole.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source, false, LLTexUnit::TFO_BILINEAR);
        triangle();
        whole.unbind();
    }
    LLGLSLShader& p = m.kinds[SCENE];
    p.bind(); common(p, view, eye);
    p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source, false, LLTexUnit::TFO_BILINEAR);
    p.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gPipeline.mRT->deferredScreen, true, LLTexUnit::TFO_POINT);
    if (soft) p.bindTexture(LLShaderMgr::DEFERRED_EMISSIVE, &s.picture, false, LLTexUnit::TFO_TRILINEAR);
    if (deep) p.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &s.distance, false, LLTexUnit::TFO_TRILINEAR);
    p.bindTexture(LLShaderMgr::DEFERRED_PROJECTION, s.have ? &s.kept : &source, false, s.have && s.now.mips ? LLTexUnit::TFO_TRILINEAR : LLTexUnit::TFO_BILINEAR);
    if (art.notNull())
        if (const S32 channel = p.getTextureChannel(LLShaderMgr::DEFERRED_BLOOM); channel >= 0) gGL.getTexUnit(channel)->bind(art->getImage().get());
    if (s.now.boxes > 0)
    {
        // Everywhere else the picture stays as it is.
        glEnable(GL_SCISSOR_TEST);
        for (S32 i = 0; i < s.now.boxes; ++i)
        {
            const F32* b = s.now.box[i];
            const S32 x0 = llclamp(llfloor((b[0] - view.left) / view.width * F32(w)), 0, S32(w)), x1 = llclamp(llceil((b[2] - view.left) / view.width * F32(w)), 0, S32(w));
            const S32 y0 = llclamp(llfloor((1.f - (b[3] - view.top) / view.height) * F32(h)), 0, S32(h)), y1 = llclamp(llceil((1.f - (b[1] - view.top) / view.height) * F32(h)), 0, S32(h));
            if (x1 <= x0 || y1 <= y0) continue;
            glScissor(x0, y0, x1 - x0, y1 - y0);
            triangle();
        }
        glDisable(GL_SCISSOR_TEST);
    }
    else triangle();
    p.unbind();
    target.flush();
    LLVertexBuffer::unbind();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    s.drawn = S32(LLFrameTimer::getFrameCount());
    return true;
}
} // namespace

void show(const Show& what)
{
    State& s = state();
    if (s.now.theme != what.theme) { s.want = s.have = false; }
    s.now = what;
    s.now.used = llclamp(what.used, 1, VALUES);
    s.now.spots = what.to >= 0 && what.to + what.spots <= VALUES ? llclamp(what.spots, 0, S32(std::size(what.spot))) : 0;
    s.shown = S32(LLFrameTimer::getFrameCount());
}
Ready ready(Theme theme)
{
    const Made& m = state().made[theme];
    return m.failed ? Ready::No : m.done ? Ready::Yes : Ready::Waiting;
}
bool active(Theme theme) { const State& s = state(); return s.now.theme == theme && wanted() && S32(LLFrameTimer::getFrameCount()) - s.drawn <= 3; }
bool flying() { const State& s = state(); return s.now.trip && active(s.now.theme); }
bool hidesTags() { const State& s = state(); return s.now.noTags && active(s.now.theme); }
// See-through surfaces write their distance too, so nothing lies in front of a glass wall it is behind.
bool wantsDepth() { const State& s = state(); return s.now.depth && wanted() && s.made[s.now.theme].done; }
const Seen& seen() { return state().seen; }
bool project(const Show::Spot& at, F32& x, F32& y, F32& metre, F32& away)
{
    F32 to[4] = {};
    const bool there = gViewerWindow && land(projection(), viewNow(state().now, 1), at, to);
    x = to[0]; y = to[1]; metre = to[2]; away = to[3];
    return there;
}
bool floorAt(F32 x, F32 y, F32 reach, Show::Spot& at)
{
    const Show& now = state().now;
    if (!gViewerWindow || !gAgent.getRegion() || !std::isfinite(x) || !std::isfinite(y)) return false;
    const LLVector3 eye = LLViewerCamera::getInstance()->getOrigin();
    LLVector3 way = gViewerWindow->mouseDirectionGlobal(ll_round(x * now.scale), ll_round((now.height - y) * now.scale));
    if (!eye.isFinite() || !way.isFinite() || way.normalize() < .5f) return false;
    // The land first, then whatever stands or lies in front of it.
    F32 best = reach;
    LLVector3 found, up;
    auto* world = LLWorld::getInstance();
    for (F32 t = 1.f, last = 0.f; t <= reach; last = t, t += llmax(.25f, .06f * t))
    {
        const LLVector3 p = eye + way * t;
        if (p.mV[VZ] > world->resolveLandHeightAgent(p)) continue;
        F32 lo = last, hi = t;
        for (S32 i = 0; i < 12; ++i) { const F32 m = .5f * (lo + hi); const LLVector3 q = eye + way * m; (q.mV[VZ] > world->resolveLandHeightAgent(q) ? lo : hi) = m; }
        best = hi; found = eye + way * hi;
        up = world->resolveLandNormalGlobal(gAgent.getPosGlobalFromAgent(found));
        break;
    }
    const LLVector3 end = eye + way * best;
    LLVector4a from, to, hit, normal;
    from.load3(eye.mV); to.load3(end.mV); normal.clear();
    S32 face = -1;
    if (auto* object = gPipeline.lineSegmentIntersectInWorld(from, to, false, false, true, false, &face, nullptr, nullptr, &hit, nullptr, &normal))
    {
        if (object->isAvatar() || object->isAttachment()) return false; // nobody stands on somebody's head
        found.set(hit.getF32ptr()); up.set(normal.getF32ptr());
    }
    const F32 away = (found - eye).length();
    if (!found.isFinite() || found.isNull() || up.normalize() < .5f || up.mV[VZ] < .75f || away < 2.2f || away > reach) return false;
    if (found.mV[VZ] < gAgent.getRegion()->getWaterHeight() - .1f && eye.mV[VZ] > gAgent.getRegion()->getWaterHeight()) return false; // or under water
    const LLVector3d global = gAgent.getPosGlobalFromAgent(found);
    at.x = global.mdV[VX]; at.y = global.mdV[VY]; at.z = global.mdV[VZ];
    return true;
}
void hold() { state().want = true; }
bool held() { return state().have; }
void letGo() { State& s = state(); s.want = s.have = false; }
void taste(F32 x, F32 y) { State::Asked& a = state().asked; a.want = true; a.wx = x; a.wy = y; }
const Taste& tasted() { return state().taste; }
Taste judge(const unsigned char* pixels, S32 width, S32 height, S32 x, S32 y, F32 apart)
{
    Taste t;
    const auto at = [&](S32 px, S32 py) { return pixels + 4 * (llclamp(py, 0, height - 1) * width + llclamp(px, 0, width - 1)); };
    for (S32 k = 0; k < 9; ++k) for (S32 c = 0; c < 3; ++c) t.plain[c] += at(x + k % 3 - 1, y + k / 3 - 1)[c] / (9.f * 255.f);
    // The strongest colour close by counts, so nobody has to hit a thin thing exactly.
    F32 most = 0.f;
    for (S32 j = -4; j <= 4; ++j) for (S32 i = -4; i <= 4; ++i)
    {
        const U8* p = at(x + ll_round(i * apart), y + ll_round(j * apart));
        const F32 r = p[0] / 255.f, g = p[1] / 255.f, b = p[2] / 255.f, high = llmax(r, llmax(g, b)), d = high - llmin(r, llmin(g, b)), sat = high > 0.f ? d / high : 0.f;
        const F32 weight = sat * sat * std::sqrt(high) * std::exp(-F32(i * i + j * j) / 14.f);
        if (sat <= .34f || high <= .07f || weight <= most) continue;
        most = weight; t.strong = true;
        const F32 hue = high == r ? (g - b) / d + (g < b ? 6.f : 0.f) : high == g ? (b - r) / d + 2.f : (r - g) / d + 4.f;
        t.hsv[0] = hue / 6.f; t.hsv[1] = sat; t.hsv[2] = high;
    }
    return t;
}

bool render(LLRenderTarget& source, LLRenderTarget& target)
{
    State& s = state();
    if (!wanted() || !mainPass() || gPipeline.mScreenTriangleVB.isNull() || AeloPhoto::mattePass() || AeloPhoto::gradingCutout())
    {
        if ((s.picture.isComplete() || s.distance.isComplete() || s.kept.isComplete()) && !wanted() && !gSnapshot && mainPass()) releaseTargets();
        return false;
    }
    // A picture of the world without the interface shows the world.
    if (gSnapshot)
    {
        if (LLViewerCamera::getInstance()->getZoomFactor() > 1.001f || !gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI)) return false;
    }
    else prepare(s.now.theme);
    if (!s.made[s.now.theme].done) return false;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    LL_PROFILE_GPU_ZONE("Aelo Signature world");
    return draw(source, target);
}
void loadShaders(int level)
{
    State& s = state();
    for (Made& m : s.made)
    {
        for (LLGLSLShader& p : m.kinds) if (p.mProgramObject) p.unload();
        m.done = m.failed = false;
    }
    s.level = level;
    s.loaded = level > 0;
}
void stop() { State& s = state(); s.shown = -100; s.want = s.have = s.asked.want = false; }
void release() { releaseTargets(); forget(state().asked); }
}
