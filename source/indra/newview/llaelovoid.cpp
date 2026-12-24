// SPDX-License-Identifier: LGPL-2.1-only
// Void, drawn. See llaelovoid.h. Two shader files draw all of it:
// interface/aelovoid.glsl and, for the living tools, interface/aelovoidthing.glsl.
#include "llviewerprecompiledheaders.h"

#include "llaelovoid.h"
#include "llaelovoidaside.h"
#include "llaelovoidshare.h"
#include "llaelophotostudio.h"
#include "llaelosidekickart.h"
#include "llaurexaglass.h"
#include "llaurexavisibility.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "lljoint.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerdisplay.h"
#include "llviewerjointattachment.h"
#include "llviewerobject.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "pipeline.h"

extern bool gCubeSnapshot;
extern bool gSnapshot;

#include <glm/gtc/type_ptr.hpp>

namespace AeloVoid
{
#include "llaelovoidart.inc"

namespace
{
enum Kind { NONE, CLOUDS, STARS, SPRITE, EYE, PUT, PANE, LIMB, COPY, MASKED, PERSON, CLEAN, GROUND, KINDS };
const char* const NAMES[KINDS] = {"", "clouds", "stars", "sprite", "eye", "put", "pane", "limb", "copy", "mask", "person", "clean", "ground"};
constexpr S32 CELL = 256, ACROSS = 5, MESH = 1024, BONES = 32;

// A texture that holds numbers.
struct Numbers
{
    U32 name = 0;
    S32 w = 0, h = 0;
    void put(const float* from, S32 width, S32 height)
    {
        gGL.flush();
        if (!name) LLImageGL::generateTextures(1, &name);
        gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE, name);
        if (w == width && h == height) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_FLOAT, from);
        else
        {
            w = width; h = height;
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, w, h, 0, GL_RGBA, GL_FLOAT, from);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    // Corners of a mesh, two texels each, in rows of MESH.
    void mesh(std::vector<float> corners)
    {
        const S32 rows = llmax(1, S32((corners.size() / 4 + MESH - 1) / MESH));
        corners.resize(size_t(rows) * MESH * 4, 0.f);
        put(corners.data(), MESH, rows);
    }
    void drop() { if (name) LLImageGL::deleteTextures(1, &name); name = 0; w = h = 0; }
};

struct State
{
    Scene scene;
    LLGLSLShader kinds[KINDS], things[THINGS];
    int level = 1;
    bool loaded = false;       // the viewer's shaders are there, so ours can be made
    int next = CLOUDS;         // the kind to make now
    int made = 0;              // all KINDS once they can be drawn with
    bool failed = false;
    U8 thing[THINGS] = {};     // 0 not yet, 1 ready, 2 cannot be made here, 3 resting: see Aside::REST
    F64 madeAt = 0., toolAt = 0., thingAt[THINGS] = {};
    std::string source, thingSource;
    // Made by the helper: see llaelovoidaside.h. The tools come after the kinds.
    bool asked = false, helped = false;
    std::map<int, Aside::Made> parts;

    AeloSidekickArt::Flight::Plate spaceArt{"aurexa/signature/void-space.png"}, thingArt{"aurexa/signature/void.png"};
    Numbers glassMesh, glassTable, crumbMesh, crumbTable, spriteMesh, limbs;
    S32 whole = 0, stripAt = 0, strip = 0; // corners of the broken and of the bending sprite
    bool newGlass = true;

    U32 layer = 0, layerColour = 0, layerDepth = 0, width = 0, height = 0;
    LLRenderTarget soft, space, flat, sheet, mask, clean;
    bool kept = false;         // the world as it was is in clean
    U32 beat = 0;
    S32 drawnSize[THINGS] = {};

    S32 shown = -100;          // the frame the HUD last asked in
    F32 ground = 0.f, fresh = 0.f;
    // Where you stand in the picture; the next step of the scene reads it.
    bool feet = false;
    F32 feetX = 0.f, feetY = 0.f, tall = 200.f;
    F32 heading = 0.f, sway = 0.f;
    bool stood = false;
    bool hidden = false;       // we asked for you to be alone
};
// Never destroyed: release() lets go of its graphics objects well before exit.
State& state() { static State* all = new State; return *all; }

namespace U
{
#define AELO_VOID_UNIFORM(name) const LLStaticHashedString name(#name)
AELO_VOID_UNIFORM(uView); AELO_VOID_UNIFORM(uSize); AELO_VOID_UNIFORM(uHead); AELO_VOID_UNIFORM(uSpace); AELO_VOID_UNIFORM(uAt);
AELO_VOID_UNIFORM(uHow); AELO_VOID_UNIFORM(uBend); AELO_VOID_UNIFORM(uCut); AELO_VOID_UNIFORM(uTint); AELO_VOID_UNIFORM(uWide);
AELO_VOID_UNIFORM(uMode); AELO_VOID_UNIFORM(uShut); AELO_VOID_UNIFORM(uLook); AELO_VOID_UNIFORM(uPower); AELO_VOID_UNIFORM(uEye);
AELO_VOID_UNIFORM(uPull); AELO_VOID_UNIFORM(uFlash); AELO_VOID_UNIFORM(uClean); AELO_VOID_UNIFORM(uFirst); AELO_VOID_UNIFORM(uSun);
AELO_VOID_UNIFORM(uBack); AELO_VOID_UNIFORM(uBones); AELO_VOID_UNIFORM(uBoneA); AELO_VOID_UNIFORM(uBoneB); AELO_VOID_UNIFORM(uFloor);
AELO_VOID_UNIFORM(uBox); AELO_VOID_UNIFORM(uPx); AELO_VOID_UNIFORM(uFeet); AELO_VOID_UNIFORM(uScale);
const LLStaticHashedString sT("T"), sHover("h"), sKick("k"), sSeed("sd"), sPx("px"), sSpin("spin"), sLook("m"), sZero("zz");
#undef AELO_VOID_UNIFORM
}

bool mainPass()
{
    return !gCubeSnapshot && !LLPipeline::sShadowRender && !LLPipeline::sReflectionRender && !LLPipeline::sImpostorRender &&
        !LLPipeline::sRenderingHUDs && gPipeline.mRT == &gPipeline.mMainRT && !gPipeline.mHeroProbeManager.isMirrorPass() &&
        LLViewerCamera::sCurCameraID == LLViewerCamera::CAMERA_WORLD;
}
bool wanted() { return S32(LLFrameTimer::getFrameCount()) - state().shown <= 3 && !gUseWireframe && !AeloPhoto::cameraMode(); }

// ---------------------------------------------------------------- shaders
std::string bodyOf(const char* name)
{
    llifstream file(LLViewerShaderMgr::instance()->getShaderDirPrefix() + "1/interface/" + name, std::ios::in | std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}
std::string keyOf(const std::string& body)
{
    std::uint32_t key = 2166136261u;
    for (const char byte : body) key = (key ^ static_cast<unsigned char>(byte)) * 16777619u;
    return std::to_string(key);
}
// Asks the helper for all of it, once: first what the scene is drawn with, then
// the hole and the tools, the ones in the small window last.
void askAside()
{
    State& s = state();
    if (s.asked || !s.loaded || s.failed) return;
    s.asked = true;
    // Finished ones go through the viewer's own store of them.
    if (!LLShaderMgr::instance()->mShaderCacheEnabled || LLShaderMgr::instance()->mShaderCacheDir.empty()) return;
    const std::string scene = bodyOf("aelovoid.glsl"), tools = bodyOf("aelovoidthing.glsl");
    if (scene.empty() || tools.empty()) return;
    const std::string version = gGLManager.mGLSLVersionMinor >= 20 ? "#version 420\n" : "#version 400\n";
    std::vector<Aside::Part> parts;
    const auto add = [&](int index, const char* which, int number, const std::string& body)
    {
        const std::string rest = std::string("#define ") + which + " " + std::to_string(number) + "\n" + body;
        parts.push_back({index, version + "#define VERTEX_SHADER 1\n" + rest, version + "#define FRAGMENT_SHADER 1\n" + rest});
    };
    for (int i = CLOUDS; i < KINDS; ++i) add(i, "VOID_KIND", i, scene);
    for (int i = 0; i < THINGS; ++i) add(KINDS + i, "VOID_THING", i, tools);
    s.helped = Aside::begin(std::move(parts));
}
// Puts a finished one where the viewer looks for those it has saved.
void lend(LLGLSLShader& program, int index)
{
    const auto part = state().parts.find(index);
    if (part == state().parts.end() || part->second.bytes.empty()) return;
    LLShaderMgr& store = *LLShaderMgr::instance();
    const LLUUID key = program.hash();
    llofstream file(gDirUtilp->add(store.mShaderCacheDir, key.asString() + ".shaderbin"), std::ios::out | std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(part->second.bytes.data()), std::streamsize(part->second.bytes.size()));
    file.close();
    if (!file) return;
    LLShaderMgr::ProgramBinaryData info;
    info.mBinaryLength = GLsizei(part->second.bytes.size());
    info.mBinaryFormat = part->second.format;
    info.mLastUsedTime = F32(LLTimer::getTotalSeconds());
    store.mShaderBinaryCache.insert_or_assign(key, info);
}
bool make(LLGLSLShader& program, const std::string& name, const char* file, const char* which, int number, const std::string& source, int index)
{
    program.mName = "Aelo Void " + name;
    program.mShaderFiles = {{file, GL_VERTEX_SHADER}, {file, GL_FRAGMENT_SHADER}};
    program.mShaderLevel = state().level;
    program.clearPermutations();
    program.addPermutation(which, std::to_string(number));
    program.addPermutation("VOID_SOURCE", source);
    lend(program, index);
    if (program.createShader()) return true;
    program.unload();
    return false;
}
// First the parts that draw the scene. Then one living tool at a time: until its
// own is ready a painting stands in for it.
void prepareShaders()
{
    State& s = state();
    if (!s.loaded || s.failed) return;
    askAside();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const bool helped = s.helped && !Aside::broken();
    if (helped) for (Aside::Made& each : Aside::take()) { const int index = each.index; s.parts[index] = std::move(each); }
    if (s.source.empty()) { s.source = keyOf(bodyOf("aelovoid.glsl")); s.thingSource = keyOf(bodyOf("aelovoidthing.glsl")); }
    // One in each frame as they come from the helper. Without it, all at once.
    while (s.next < KINDS)
    {
        if (helped && !s.parts.count(s.next)) return;
        if (!make(s.kinds[s.next], NAMES[s.next], "interface/aelovoid.glsl", "VOID_KIND", s.next, s.source, s.next))
        {
            for (LLGLSLShader& each : s.kinds) if (each.mProgramObject) each.unload();
            s.failed = true;
            LL_WARNS("Aelo") << "Void cannot be drawn on this machine: " << NAMES[s.next] << LL_ENDL;
            return;
        }
        ++s.next;
        s.madeAt = now;
        if (helped) return;
    }
    if (s.made < KINDS && now - s.madeAt >= Aside::REST) s.made = KINDS;
    for (int i = 0; i < THINGS; ++i)
        if (s.thing[i] == 3 && now - s.thingAt[i] >= Aside::REST) s.thing[i] = 1;
    if (s.made < KINDS || now - s.toolAt < .12) return;
    for (int i = 0; i < THINGS; ++i)
        if (!s.thing[i] && (helped ? s.parts.count(KINDS + i) > 0 : i <= COIN || now - AeloVoidShare::asked[i] < 1.))
        {
            s.thing[i] = make(s.things[i], "tool " + std::to_string(i), "interface/aelovoidthing.glsl", "VOID_THING", i, s.thingSource, KINDS + i) ? 3 : 2;
            s.thingAt[i] = s.toolAt = now;
            return;
        }
}

// ---------------------------------------------------------------- targets and meshes
void releaseLayer()
{
    State& s = state();
    if (s.layer) glDeleteFramebuffers(1, &s.layer);
    if (s.layerColour) glDeleteRenderbuffers(1, &s.layerColour);
    if (s.layerDepth) glDeleteRenderbuffers(1, &s.layerDepth);
    s.layer = s.layerColour = s.layerDepth = s.width = s.height = 0;
    for (LLRenderTarget* t : {&s.soft, &s.space, &s.flat, &s.mask, &s.clean}) t->release();
    s.kept = false;
    AeloVoidShare::space = AeloVoidShare::picture = 0;
}
bool prepareLayer(U32 width, U32 height)
{
    State& s = state();
    if (!width || !height) return false;
    if (!s.sheet.isComplete())
    {
        if (!s.sheet.allocate(CELL * ACROSS, CELL * ACROSS, GL_RGBA8)) return false;
        s.sheet.bindTarget();
        glClearColor(0.f, 0.f, 0.f, 0.f);
        s.sheet.clear(GL_COLOR_BUFFER_BIT);
        s.sheet.flush();
        for (S32& size : s.drawnSize) size = 0;
        for (bool& a : AeloVoidShare::alive) a = false;
    }
    if (s.layer && s.width == width && s.height == height) return true;
    releaseLayer();
    // Ten bits a colour: the darks of space show steps in eight.
    const S32 samples = llclamp(gGLManager.mMaxSamples, 0, U64(width) * height > 2300000ull ? 2 : 4);
    glGenFramebuffers(1, &s.layer);
    glGenRenderbuffers(1, &s.layerColour);
    glGenRenderbuffers(1, &s.layerDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, s.layerColour);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGB10_A2, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, s.layerDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, s.layer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s.layerColour);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s.layerDepth);
    const bool whole = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const U32 w2 = llmax(16u, width / 2), h2 = llmax(16u, height / 2);
    if (!whole || !s.soft.allocate(w2, h2, GL_RGBA8) || !s.space.allocate(width, height, GL_RGB10_A2) || !s.flat.allocate(width, height, GL_RGB10_A2) ||
        !s.mask.allocate(w2, h2, GL_RGBA8) || !s.clean.allocate(w2, h2, GL_RGBA8))
    {
        releaseLayer();
        return false;
    }
    s.width = width; s.height = height;
    return true;
}
// The sprite that can come apart, and the one that bends as it swims.
void buildSprites()
{
    State& s = state();
    if (s.spriteMesh.name) return;
    std::vector<float> corners;
    const auto put = [&corners](float x, float y, float edge, Point c, const float* r)
    { for (float n : {x, y, edge, c.x, c.y, r[0], r[1], r[2]}) corners.push_back(n); };
    Chance r(9u);
    for (const Shape& p : shatter({{-50, -50}, {50, -50}, {50, 50}, {-50, 50}}, {{10, 60, 60, 20}}, [](float, Point) { return 22.f; }, r, 1.5f))
    {
        const Point m = middleOf(p);
        const float z[3] = {r(), r(), r()};
        const Point c{m.x * .01f, m.y * .01f};
        for (size_t i = 0; i < p.size(); ++i)
        {
            const Point a = p[i], b = p[(i + 1) % p.size()];
            const float h = std::abs((a.x - m.x) * (b.y - a.y) - (a.y - m.y) * (b.x - a.x)) / llmax(.001f, AeloVoid::length(b.x - a.x, b.y - a.y));
            put(c.x, c.y, h * .01f, c, z); put(a.x * .01f, a.y * .01f, 0.f, c, z); put(b.x * .01f, b.y * .01f, 0.f, c, z);
        }
    }
    s.whole = S32(corners.size() / 8);
    s.stripAt = s.whole;
    const float none[3] = {};
    for (int x = 0; x < 60; ++x)
        for (const auto& [u, v] : {std::pair{0, 0}, {1, 0}, {0, 1}, {1, 0}, {1, 1}, {0, 1}})
        {
            const Point at{(x + u) / 60.f - .5f, v - .5f};
            put(at.x, at.y, 1.f, {at.x, at.y}, none);
        }
    s.strip = S32(corners.size() / 8) - s.stripAt;
    s.spriteMesh.mesh(std::move(corners));
}

// ---------------------------------------------------------------- small helpers
void triangle() { gPipeline.mScreenTriangleVB->setBuffer(); glDrawArrays(GL_TRIANGLES, 0, 3); }
void corners(S32 first, S32 count) { gPipeline.mScreenTriangleVB->setBuffer(); glDrawArrays(GL_TRIANGLES, first, count); }
void bindRaw(LLGLSLShader& program, S32 where, U32 name)
{
    const S32 channel = program.getTextureChannel(where);
    if (channel >= 0) gGL.getTexUnit(channel)->bindManual(LLTexUnit::TT_TEXTURE, name);
}
bool bindArt(LLGLSLShader& program, const LLUIImagePtr& art)
{
    const S32 channel = program.getTextureChannel(LLShaderMgr::DEFERRED_DIFFUSE);
    return channel >= 0 && art && gGL.getTexUnit(channel)->bind(art->getImage().get());
}
void premultiplied() { gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA); }

struct View { F32 left, top, width, height, W, H, fit, time; };
View view;
void common(LLGLSLShader& p)
{
    const Scene& c = state().scene;
    p.uniform4f(U::uView, view.left, view.top, view.width, view.height);
    p.uniform4f(U::uSize, view.W, view.H, view.fit, view.time);
    p.uniform2f(U::uHead, c.headX, c.headY);
}
void cut(LLGLSLShader& p, const LLStaticHashedString& name, const Cut& c)
{
    p.uniform4f(name, F32(c.x) / SHEET, 1.f - F32(c.y + c.h) / SHEET, F32(c.w) / SHEET, F32(c.h) / SHEET);
}

struct Look { F32 turn = 0.f, broken = 0.f, seed = 0.f, side = .85f, bend = 0.f, phase = 0.f, alpha = 1.f, mode = 0.f; LLVector3 tint{1.f, 1.f, 1.f}; };
void sprite(const Cut& c, F32 x, F32 y, F32 w, F32 h, const Look& o = Look())
{
    State& s = state();
    LLGLSLShader& p = s.kinds[SPRITE];
    p.uniform4f(U::uAt, x, y, w, h);
    p.uniform4f(U::uHow, o.turn, o.broken, s.scene.calm ? 1.f : s.scene.time + o.seed, o.side);
    p.uniform2f(U::uBend, o.bend, o.phase);
    p.uniform4f(U::uTint, o.tint.mV[0], o.tint.mV[1], o.tint.mV[2], o.alpha);
    p.uniform1f(U::uWide, w);
    p.uniform1f(U::uMode, o.mode);
    if (o.mode < .5f) cut(p, U::uCut, c);
    if (o.bend != 0.f) corners(s.stripAt, s.strip);
    else corners(0, s.whole);
}
void halo(F32 x, F32 y, F32 r, const LLVector3& colour, F32 alpha)
{
    Look o; o.mode = 1.f; o.tint = colour; o.alpha = alpha;
    sprite(COSMOS, x, y, 2.f * r, 2.f * r, o);
}
void shade(F32 x, F32 y, F32 w, F32 h, F32 alpha)
{
    Look o; o.mode = 2.f; o.tint.clear(); o.alpha = alpha;
    sprite(COSMOS, x, y, w, h, o);
}

// ---------------------------------------------------------------- the living tools
struct Live { F32 hover = 0.f, kick = 0.f, seed = 0.f, spin = 0.f, lookX = 0.f, lookY = 0.f, time = 0.f; bool now = false; };
void liven(Thing which, F32 size, const Live& o, const LLUIImagePtr& art)
{
    State& s = state();
    if (s.thing[which] != 1) return;
    const S32 px = llclamp(ll_round(size), 24, CELL);
    // Resting ones move every other frame.
    if (s.drawnSize[which] == px && !o.now && ((s.beat + U32(which)) & 1)) return;
    LLGLSLShader& p = s.things[which];
    p.bind();
    if (!bindArt(p, art)) { p.unbind(); return; }
    s.drawnSize[which] = px;
    const S32 x = S32(which) % ACROSS * CELL, y = S32(which) / ACROSS * CELL;
    glViewport(x, y, px, px);
    cut(p, U::uSpace, COSMOS);
    p.uniform1f(U::sT, o.time); p.uniform1f(U::sHover, llclamp(o.hover, 0.f, 1.15f)); p.uniform1f(U::sKick, llmax(0.f, o.kick));
    p.uniform1f(U::sSeed, o.seed); p.uniform1f(U::sPx, 3.4f / px); p.uniform1f(U::sSpin, o.spin);
    p.uniform2f(U::sLook, o.lookX, o.lookY); p.uniform1i(U::sZero, 0);
    triangle();
    p.unbind();
    const F32 side = F32(CELL * ACROSS);
    AeloVoidShare::cells[which] = {(x + .5f) / side, (y + .5f) / side, (x + px - .5f) / side, (y + px - .5f) / side};
    AeloVoidShare::alive[which] = true;
}
void liveAll(F32 pixels, const LLUIImagePtr& art)
{
    State& s = state();
    const Scene& c = s.scene;
    const F32 t = c.calm ? 2.f : c.time;
    ++s.beat;
    LLGLDisable noBlend(GL_BLEND);
    s.sheet.bindTarget();
    const auto aim = [&](Live& o, Point at)
    {
        if (c.calm) return;
        o.lookX = llclamp(c.headX * 1.6f - (at.x / c.W - .5f) * 3.f, -1.f, 1.f);
        o.lookY = llclamp(c.headY * 1.3f - (at.y / c.H - .5f) * 2.f, -1.f, 1.f);
    };
    if (c.level > .05f)
    {
        Live o; o.time = t + c.gulp * 2.f; o.hover = c.holeLit.x; o.kick = c.holeKick * c.holeKick; o.now = c.holeLit.to > .9f || c.holeKick > 0.f || c.eat > 0.f;
        aim(o, {c.holeX.x, c.holeY.x});
        liven(HOLE, c.holeW.x * 1.1f * pixels, o, art);
        for (const Tool& q : c.tools)
        {
            Live v; v.time = t; v.hover = llmax(q.lit.x, q.open ? .5f : 0.f, q.fly >= 0.f ? 1.f : 0.f); v.kick = q.k * q.k; v.seed = q.seed; v.spin = q.turn.x * .2f;
            v.now = q.lit.x > .03f || q.k > 0.f || q.fly >= 0.f;
            aim(v, c.dock(q.x, q.y));
            liven(q.thing, 190.f * c.k * pixels, v, art);
        }
        for (const Trinket& q : c.small)
        {
            Live v; v.time = t; v.hover = q.lit.x; v.kick = q.k * q.k; v.seed = q.x * .01f; v.spin = q.turn.x * .1f; v.now = q.lit.x > .03f || q.k > 0.f;
            aim(v, {q.x, q.y});
            liven(q.thing, 86.f * c.k * pixels, v, art);
        }
        Live v; v.time = t * .7f;
        liven(COIN, 60.f * c.k * pixels, v, art);
    }
    // Whatever a window shows beside its title or on its keys.
    const F64 now = LLFrameTimer::getElapsedSeconds();
    for (int i = MAP; i < THINGS; ++i)
        if (now - AeloVoidShare::asked[i] < .5) { Live v; v.time = t; v.seed = F32(i) * 2.3f; v.hover = .2f + AeloVoidShare::heat[i]; v.kick = AeloVoidShare::kick[i]; v.now = AeloVoidShare::heat[i] > .03f || AeloVoidShare::kick[i] > 0.f; liven(Thing(i), 166.f * c.k * pixels, v, art); }
    s.sheet.flush();
}
// One out of the sheet, or its painting while the living one is on its way.
void lay(Thing which, F32 x, F32 y, F32 w, const LLVector3& tint, F32 alpha, F32 turn = 0.f, F32 dir = 0.f, F32 along = 1.f, F32 across = 1.f, const LLUIImagePtr& art = nullptr)
{
    State& s = state();
    LLGLSLShader& p = s.kinds[PUT];
    p.bind();
    common(p);
    if (AeloVoidShare::alive[which])
    {
        bindRaw(p, LLShaderMgr::DEFERRED_DIFFUSE, s.sheet.getTexture());
        const auto& c = AeloVoidShare::cells[which];
        p.uniform4f(U::uCut, c.left, c.bottom, c.right - c.left, c.top - c.bottom);
        p.uniform4f(U::uAt, x, y, w, w);
    }
    else if (which == HOLE || !art) { p.unbind(); return; }
    else
    {
        p.unbind();
        LLGLSLShader& q = s.kinds[SPRITE];
        q.bind(); common(q); bindArt(q, art); bindRaw(q, LLShaderMgr::DEFERRED_NOISE, s.spriteMesh.name);
        const Cut& c = STILLS[which];
        const F32 size = w / 1.72f, tall = llmin(1.f, F32(c.w) / F32(c.h));
        Look o; o.turn = turn; o.alpha = alpha; o.tint = tint * 1.2f; o.broken = .12f;
        sprite(c, x, y, size * lerp(tall, 1.f, .12f), size * lerp(tall, 1.f, .12f) * F32(c.h) / F32(c.w), o);
        q.unbind();
        return;
    }
    p.uniform4f(U::uHow, dir, turn - dir, along, across);
    p.uniform4f(U::uTint, tint.mV[0], tint.mV[1], tint.mV[2], alpha);
    gPipeline.mScreenTriangleVB->setBuffer();
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    p.unbind();
}

// ---------------------------------------------------------------- behind the glass
void drawSpace(const LLUIImagePtr& spaceArt, const LLUIImagePtr& thingArt)
{
    State& s = state();
    const Scene& c = s.scene;
    const F32 t = c.calm ? 0.f : c.time;
    if ((s.beat & 1) || c.level > .9f || s.fresh < 2.f)
    {
        LLGLDisable noBlend(GL_BLEND);
        LLGLSLShader& p = s.kinds[CLOUDS];
        s.soft.bindTarget();
        p.bind(); common(p); bindArt(p, spaceArt);
        cut(p, U::uSpace, COSMOS);
        triangle();
        p.unbind();
        s.soft.flush();
    }
    s.space.bindTarget();
    {
        LLGLDisable noBlend(GL_BLEND);
        LLGLSLShader& p = s.kinds[STARS];
        p.bind(); common(p); p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.soft, false, LLTexUnit::TFO_BILINEAR);
        triangle();
        p.unbind();
    }
    LLGLEnable blend(GL_BLEND);
    premultiplied();
    LLGLSLShader& p = s.kinds[SPRITE];
    const auto drift = [&](F32 x, F32 y, F32 d, F32 q) { return c.space(x + c.headX * -60.f * d + std::sin(t * .07f * q + x) * 14.f * d, y + c.headY * -36.f * d + std::cos(t * .09f * q + y) * 10.f * d); };
    p.bind(); common(p); bindRaw(p, LLShaderMgr::DEFERRED_NOISE, s.spriteMesh.name);
    if (bindArt(p, thingArt))
        for (size_t i = 0; i < RELICS.size(); ++i)
        {
            const Drift& r = RELICS[i];
            const Point at = drift(r.x, r.y, r.d, 1.f);
            Look o;
            o.turn = r.r + std::sin(t * .11f + r.x) * .05f + r.s * std::sin(t * .1f + r.y);
            if (r.d < .7f) o.tint.set(.80f, .78f, .95f);
            const Cut& q = RELIC_CUTS[i];
            sprite(q, at.x, at.y, r.w * c.fit, r.w * c.fit * F32(q.h) / F32(q.w), o);
        }
    if (bindArt(p, spaceArt))
    {
        const Point w = c.space(c.whaleX + c.headX * -46.f, c.whaleY + c.headY * -28.f + std::sin(t * .25f) * 12.f);
        halo(w.x - 148.f * c.fit, w.y, 640.f * c.fit, LLVector3(.10f, .05f, .20f), .55f);
        Look o; o.bend = 46.f * c.fit; o.phase = c.whalePhase; o.tint.set(1.02f, .98f, 1.14f);
        sprite(WHALE, w.x, w.y, 1480.f * c.fit, 1480.f * c.fit * F32(WHALE.h) / F32(WHALE.w), o);
    }
    if (c.eyePower.x > .01f)
    {
        p.unbind();
        LLGLSLShader& e = s.kinds[EYE];
        e.bind(); common(e); bindArt(e, spaceArt); bindRaw(e, LLShaderMgr::DEFERRED_NOISE, s.spriteMesh.name);
        cut(e, U::uCut, EYE_OPEN); cut(e, U::uShut, EYE_SHUT);
        e.uniform4f(U::uAt, c.eyeX + c.headX * -20.f * c.fit, c.eyeY + c.headY * -12.f * c.fit, c.eyeW, c.eyeW / 1.778f);
        e.uniform4f(U::uHow, 0.f, 0.f, 0.f, 1.f); e.uniform2f(U::uBend, 0.f, 0.f);
        e.uniform4f(U::uLook, c.gazeX.x, c.gazeY.x, llclamp(c.eyeOpen.x, 0.f, 1.f), c.eyeWide.x);
        e.uniform1f(U::uPower, llclamp(c.eyePower.x, 0.f, 1.f));
        corners(0, s.whole);
        e.unbind();
        p.bind(); common(p); bindRaw(p, LLShaderMgr::DEFERRED_NOISE, s.spriteMesh.name);
    }
    if (bindArt(p, thingArt))
        for (size_t i = 0; i < c.rocks.size(); ++i)
        {
            const Rock& r = c.rocks[i];
            const Point at = drift(r.x, r.y, r.d, 1.6f);
            Look o; o.turn = r.r + t * r.s * .25f; o.tint.set(1.15f, 1.1f, 1.25f);
            const Cut& q = ROCK_CUTS[i];
            sprite(q, at.x, at.y, r.w * c.fit, r.w * c.fit * F32(q.h) / F32(q.w), o);
        }
    p.unbind();
    const F32 a = ramp(c.level, .06f, .22f) * (c.calm ? 1.f : ramp(c.intro, .30f, .60f));
    const F32 k = (1.f + .10f * c.holeLit.x + .16f * c.holeKick) * (1.f - ramp(c.gulp, 1.5f, 1.85f)) * lerp(.2f, 1.f, c.calm ? 1.f : landing(ramp(c.intro, .30f, .62f)));
    if (a > 0.f && k > .02f) lay(HOLE, c.holeX.x, c.holeY.x, c.holeW.x * k, LLVector3(1.f, 1.f, 1.f), a);
    s.space.flush();
}

void drawLimbs(S32 first, S32 count, const LLUIImagePtr& spaceArt)
{
    State& s = state();
    LLGLSLShader& p = s.kinds[LIMB];
    p.bind(); common(p);
    if (bindArt(p, spaceArt))
    {
        bindRaw(p, LLShaderMgr::DEFERRED_NOISE, s.limbs.name);
        cut(p, U::uSpace, COSMOS);
        p.uniform2f(U::uSun, s.scene.holeX.x, s.scene.holeY.x);
        p.uniform1i(U::uFirst, first);
        gPipeline.mScreenTriangleVB->setBuffer();
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, BEADS * 2, count);
    }
    p.unbind();
}

void drawTools(const LLUIImagePtr& art, bool flying)
{
    State& s = state();
    const Scene& c = s.scene;
    const F32 hud = ramp(c.level, .10f, .22f), t = c.calm ? 0.f : c.time;
    if (hud <= 0.f) return;
    const auto near_ = [&](Point p) { const F32 d = AeloVoid::length(p.x - c.holeX.x, p.y - c.holeY.x) / c.fit; return c.gulp > 0.f ? ramp(c.gulp, d / 1500.f, .75f + d / 1100.f) : 0.f; };
    const auto glow = [&](F32 x, F32 y, F32 r, F32 a, F32 dark, F32 w, F32 h)
    {
        LLGLSLShader& p = s.kinds[SPRITE];
        p.bind(); common(p); bindRaw(p, LLShaderMgr::DEFERRED_NOISE, s.spriteMesh.name);
        if (dark > 0.f) shade(x, y, w, h, dark);
        halo(x, y, r, LLVector3(.34f, .16f, .90f), a);
        p.unbind();
    };
    for (size_t i = 0; i < c.tools.size(); ++i)
    {
        const Tool& q = c.tools[i];
        if ((q.fly >= 0.f) != flying) continue;
        const F32 own = q.thing == COAT ? 1.04f : q.thing == DOOR ? .96f : q.thing == ALL ? .94f : 1.f;
        Point at = c.dock(q.x, q.y);
        F32 a = hud * ramp(q.in) * (1.f - llclamp(q.deep.x, 0.f, 1.f)), k = 1.f - .75f * llclamp(q.deep.x, 0.f, 1.f), turn = 0.f;
        if (flying)
        {
            const F32 f = llmin(1.f, q.fly), e = f * f * (1.4f - .4f * f);
            at = {lerp(q.from.x, q.to.x, e), lerp(q.from.y, q.to.y, e) - std::sin(F_PI * f) * 70.f * c.k};
            a = 1.f; k = lerp(1.f, 2.3f, e); turn = e * 2.2f * (i < 4 ? -1.f : 1.f);
        }
        if (a <= 0.f) continue;
        const F32 D = 96.f * c.k * own * q.size.x * k, f = std::sin(t * .9f + q.seed) * 4.f * c.k, e = near_(at);
        Swallowed z{at.x, at.y + f, 0.f, 1.f, 1.f, 1.f};
        if (e > 0.f) z = c.sucked(at.x, at.y + f, e);
        else glow(at.x, at.y + f, D * .86f, (.10f + .55f * q.lit.x) * a, .86f * a, D * 2.2f, D * 1.9f);
        const F32 dim = .22f * llclamp(q.lit.x, 0.f, 1.f);
        lay(q.thing, z.x, z.y, D * 1.72f * z.scale, LLVector3(1.32f - dim, 1.28f - dim, 1.38f - dim), a * (1.f - ramp(e, .9f, .99f)),
            std::sin(t * .42f + q.seed) * .05f + q.turn.x * .10f + e * 2.f + turn, z.dir, z.along, z.across, art);
    }
    if (flying) return;
    for (const Trinket& q : c.small)
    {
        const F32 f = std::sin(t * .8f + q.x) * 1.6f * c.k, e = near_({q.x, q.y});
        Swallowed z{q.x, q.y + f, 0.f, 1.f, 1.f, 1.f};
        if (e > 0.f) z = c.sucked(q.x, q.y + f, e);
        else glow(q.x, q.y + f, 30.f * c.k, (.2f + .7f * q.lit.x) * hud, 0.f, 0.f, 0.f);
        lay(q.thing, z.x, z.y, 78.f * c.k * q.size.x * z.scale, LLVector3(1.7f, 1.62f, 1.8f), hud * (q.on ? 1.f : .45f) * (1.f - ramp(e, .9f, .99f)),
            q.turn.x * .4f + e * 2.f, z.dir, z.along, z.across, art);
    }
    const F32 e = near_({c.coinX, c.coinY});
    Swallowed z{c.coinX, c.coinY, 0.f, 1.f, 1.f, 1.f};
    if (e > 0.f) z = c.sucked(c.coinX, c.coinY, e);
    lay(COIN, z.x, z.y, 56.f * c.k * z.scale, LLVector3(1.6f, 1.55f, 1.7f), hud * (1.f - ramp(e, .9f, .99f)), e * 2.f, z.dir, z.along, z.across, art);
}

void drawGlass(const Pane& pane, const Numbers& mesh, const Numbers& table, LLRenderTarget& source, bool world)
{
    State& s = state();
    const Scene& c = s.scene;
    LLGLSLShader& p = s.kinds[PANE];
    p.bind(); common(p);
    p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source, false, LLTexUnit::TFO_BILINEAR);
    p.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &s.clean, false, LLTexUnit::TFO_BILINEAR);
    bindRaw(p, LLShaderMgr::DEFERRED_NOISE, mesh.name);
    bindRaw(p, LLShaderMgr::DEFERRED_LIGHT, table.name);
    const Point eye = c.space(799.f + c.headX * 30.f, 980.f);
    p.uniform4f(U::uEye, eye.x, eye.y, 1500.f * c.fit, 7000.f * c.fit);
    const F32 pull = c.calm || !world ? 0.f : .92f * ramp(c.eat, 0.f, .20f) * (1.f - ramp(c.eat, .80f, 1.f));
    p.uniform4f(U::uPull, c.holeX.x, c.holeY.x, pull, lerp(120.f, 560.f, ramp(c.eat, 0.f, .55f)) * c.fit);
    p.uniform1f(U::uFlash, world ? c.flash * .22f : 0.f);
    p.uniform1f(U::uClean, s.kept ? 1.f : 0.f);
    corners(0, pane.cornerCount());
    p.unbind();
}

// ---------------------------------------------------------------- you
struct Body
{
    std::array<F32, BONES * 4> a{}, b{};
    S32 count = 0;
    F32 floor = 0.f, size = 1.f;
    LLVector3 foot;
    bool ok = false;
};
bool bodyOf(Body& body)
{
    if (!isAgentAvatarValid() || gAgentAvatarp->isDead() || gAgentCamera.cameraMouselook()) return false;
    LLVOAvatarSelf* avatar = gAgentAvatarp.get();
    const auto at = [avatar](const char* name, LLVector3& out)
    {
        auto* joint = avatar->getJoint(name);
        if (!joint) return false;
        out = joint->getWorldPosition();
        return out.isFinite();
    };
    LLVector3 pelvis, chest, neck, head;
    if (!at("mPelvis", pelvis) || !at("mChest", chest) || !at("mNeck", neck) || !at("mHead", head)) return false;
    const F32 size = llclamp(avatar->mBodySize.mV[VZ] / 1.9f, .25f, 4.f);
    const auto bone = [&](const LLVector3& p, const LLVector3& q, F32 rp, F32 rq)
    {
        if (body.count >= BONES) return;
        const size_t i = size_t(body.count++) * 4;
        for (int k = 0; k < 3; ++k) { body.a[i + k] = p.mV[k]; body.b[i + k] = q.mV[k]; }
        body.a[i + 3] = rp * size; body.b[i + 3] = rq * size;
    };
    bone(pelvis, chest, .27f, .28f);
    bone(chest, neck, .28f, .24f);
    LLVector3 up = head - neck;
    if (up.normalize() < .001f) up.set(0.f, 0.f, 1.f);
    bone(head - up * .02f * size, head + up * .16f * size, .24f, .25f);
    F32 lowest = pelvis.mV[VZ] - .4f * size;
    LLVector3 shoulders[2], knees[2];
    bool arms = true, legs = true;
    for (int side = 0; side < 2; ++side)
    {
        const std::string end = side ? "Right" : "Left";
        LLVector3 a, b, c, d;
        if (at(("mShoulder" + end).c_str(), a) && at(("mElbow" + end).c_str(), b) && at(("mWrist" + end).c_str(), c))
        {
            shoulders[side] = a;
            bone(a, b, .16f, .13f); bone(b, c, .13f, .11f);
            if (at(("mHandMiddle3" + end).c_str(), d)) bone(c, d, .11f, .09f);
        }
        else arms = false;
        if (at(("mHip" + end).c_str(), a) && at(("mKnee" + end).c_str(), b) && at(("mAnkle" + end).c_str(), c))
        {
            knees[side] = b;
            bone(a, b, .20f, .16f); bone(b, c, .16f, .13f);
            lowest = llmin(lowest, c.mV[VZ] - .06f * size);
            if (at(("mToe" + end).c_str(), d)) { bone(c, d, .13f, .11f); lowest = llmin(lowest, d.mV[VZ] - .03f * size); }
        }
        else legs = false;
    }
    if (arms) bone(shoulders[0], shoulders[1], .17f, .17f);
    if (legs) bone(pelvis, (knees[0] + knees[1]) * .5f, .28f, .27f);
    // Hats, bags and wings that are not part of the body's own mesh.
    for (const auto& [id, point] : avatar->mAttachmentPoints)
    {
        if (!point || point->getIsHUDAttachment()) continue;
        for (const auto& object : point->mAttachedObjects)
        {
            if (object.isNull() || object->isDead() || object->isRiggedMesh()) continue;
            const F32 reach = object->getScale().length() * .5f;
            const LLVector3 middle = object->getRenderPosition();
            if (reach > .12f * size && reach < 2.f * size && middle.isFinite()) bone(middle, middle, reach / size, reach / size);
        }
    }
    body.floor = lowest;
    body.size = size;
    body.foot.set(pelvis.mV[VX], pelvis.mV[VY], lowest);
    return body.ok = true;
}
glm::mat4 lens()
{
    // The one the picture was really drawn through; see llaelophotofx.cpp.
    const glm::mat4 drawn = get_current_projection();
    if (std::abs(drawn[2][3] + 1.f) < .001f && drawn[1][1] > 0.f && std::isfinite(drawn[2][2])) return drawn;
    return glm::make_mat4((const F32*)LLViewerCamera::instance().getProjection().mMatrix);
}

// The whole pass.
bool draw(LLRenderTarget& source, LLRenderTarget& target)
{
    State& s = state();
    Scene& c = s.scene;
    const LLUIImagePtr spaceArt = s.spaceArt.get(), thingArt = s.thingArt.get();
    if (spaceArt.isNull() || thingArt.isNull() || !c.ready() || !prepareLayer(source.getWidth(), source.getHeight())) return false;

    const auto& scale = LLUI::getScaleFactor();
    const LLRect world = gViewerWindow->getWorldViewRectRaw();
    view = {F32(world.mLeft) / scale.mV[VX], c.H - F32(world.mTop) / scale.mV[VY], llmax(1.f, F32(world.getWidth()) / scale.mV[VX]),
            llmax(1.f, F32(world.getHeight()) / scale.mV[VY]), c.W, c.H, c.fit, (c.calm ? 0.f : c.time) + 20.f};
    const F32 pixels = F32(source.getHeight()) / view.height;

    // Where you are in the picture.
    const glm::mat4 glass = lens(), project = glass * glm::make_mat4((const F32*)LLViewerCamera::instance().getModelview().mMatrix), back = glm::inverse(project);
    Body body;
    const bool here = bodyOf(body);
    glm::vec4 box(1.f, 1.f, 0.f, 0.f);
    s.feet = false;
    if (here)
    {
        const auto onto = [&](const LLVector3& p, glm::vec4& q) { q = project * glm::vec4(p.mV[0], p.mV[1], p.mV[2], 1.f); return q.w > .05f; };
        const F32 wideX = std::abs(glass[0][0]) * .5f, wideY = std::abs(glass[1][1]) * .5f;
        bool everywhere = false;
        for (S32 i = 0; i < body.count; ++i)
            for (const auto* end : {&body.a, &body.b})
            {
                const F32* p = &(*end)[size_t(i) * 4];
                glm::vec4 q;
                onto(LLVector3(p), q);
                if (q.w < p[3] * 1.5f + .05f) { everywhere = true; continue; }
                const glm::vec2 at(q.x / q.w * .5f + .5f, q.y / q.w * .5f + .5f), reach(wideX * p[3] * 1.3f / (q.w - p[3]), wideY * p[3] * 1.3f / (q.w - p[3]));
                box = glm::vec4(llmin(box.x, at.x - reach.x), llmin(box.y, at.y - reach.y), llmax(box.z, at.x + reach.x), llmax(box.w, at.y + reach.y));
            }
        if (everywhere) box = glm::vec4(0.f, 0.f, 1.f, 1.f);
        glm::vec4 foot, crown;
        if (onto(body.foot, foot) && onto(body.foot + LLVector3(0.f, 0.f, 1.95f * body.size), crown))
        {
            s.feetX = view.left + (foot.x / foot.w * .5f + .5f) * view.width;
            s.feetY = view.top + (.5f - foot.y / foot.w * .5f) * view.height;
            s.tall = llclamp(std::abs(crown.y / crown.w - foot.y / foot.w) * .5f * view.height, 20.f, 4.f * view.height);
            s.feet = s.feetX > -200.f && s.feetX < c.W + 200.f && s.feetY > 0.f && s.feetY < c.H * 1.6f;
        }
    }
    const bool solitary = AurexaVisibility::solitary();
    const bool person = here && (c.level > .27f || c.eat > 0.f || solitary);

    gGL.flush();
    LLVertexBuffer::unbind();
    LLGLDepthTest noDepth(GL_FALSE, GL_FALSE);
    LLGLDisable noCull(GL_CULL_FACE), noScissor(GL_SCISSOR_TEST), noStencil(GL_STENCIL_TEST);
    gGL.setColorMask(true, true);

    buildSprites();
    if (s.newGlass) { s.glassMesh.mesh(c.glass.corners); s.crumbMesh.mesh(c.crumbs.corners); s.newGlass = false; }
    s.glassTable.put(c.glass.table.data(), c.glass.count(), 4);
    s.crumbTable.put(c.crumbs.table.data(), c.crumbs.count(), 4);
    s.limbs.put(c.limbs.data(), 64, LIMBS * 3);

    if (person)
    {
        LLGLDisable noBlend(GL_BLEND);
        LLGLSLShader& m = s.kinds[MASKED];
        s.mask.bindTarget();
        m.bind(); common(m);
        m.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gPipeline.mRT->deferredScreen, true, LLTexUnit::TFO_POINT);
        m.uniformMatrix4fv(U::uBack, 1, GL_FALSE, glm::value_ptr(back));
        m.uniform1i(U::uBones, solitary ? 0 : body.count);
        m.uniform4fv(U::uBoneA, BONES, body.a.data());
        m.uniform4fv(U::uBoneB, BONES, body.b.data());
        m.uniform1f(U::uFloor, body.floor);
        m.uniform4f(U::uBox, box.x, box.y, box.z, box.w);
        triangle();
        m.unbind();
        s.mask.flush();
        // The world without you, for the pieces of it that fly. Once it is
        // gone the last one is all that is left of it.
        if (!solitary && !c.alone)
        {
            LLGLSLShader& w = s.kinds[CLEAN];
            s.clean.bindTarget();
            w.bind(); common(w);
            w.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source, false, LLTexUnit::TFO_BILINEAR);
            w.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &s.mask, false, LLTexUnit::TFO_BILINEAR);
            w.uniform2f(U::uPx, 1.f / s.clean.getWidth(), 1.f / s.clean.getHeight());
            w.uniform4f(U::uBox, box.x, box.y, box.z, box.w);
            triangle();
            w.unbind();
            s.clean.flush();
            s.kept = true;
        }
    }
    else if (!solitary) s.kept = false;

    liveAll(pixels, spaceArt);
    drawSpace(spaceArt, thingArt);
    s.fresh += 1.f;

    // Everything in front of space, with smooth edges whatever the viewer's setting is.
    glBindFramebuffer(GL_FRAMEBUFFER, s.layer);
    glViewport(0, 0, s.width, s.height);
    {
        LLGLEnable smooth(GL_MULTISAMPLE);
        {
            LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_ALWAYS);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        {
            LLGLDisable noBlend(GL_BLEND);
            LLGLSLShader& p = s.kinds[COPY];
            p.bind(); common(p);
            p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.space, false, LLTexUnit::TFO_POINT);
            triangle();
            p.unbind();
        }
        {
            LLGLEnable blend(GL_BLEND);
            premultiplied();
            drawLimbs(0, TOOLS, spaceArt);
            drawTools(thingArt, false);
            drawLimbs(TOOLS, TOOLS, spaceArt);
        }
        {
            LLGLDisable noBlend(GL_BLEND);
            LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_LEQUAL);
            drawGlass(c.glass, s.glassMesh, s.glassTable, source, true);
            drawGlass(c.crumbs, s.crumbMesh, s.crumbTable, source, false);
        }
        LLGLEnable blend(GL_BLEND);
        premultiplied();
        // The last ground there is, and you on it.
        s.ground = llclamp(s.ground + (solitary && c.alone ? .06f : -.10f), 0.f, 1.f);
        if (here && s.ground > 0.f && solitary)
        {
            LLGLSLShader& p = s.kinds[GROUND];
            p.bind(); common(p);
            if (bindArt(p, spaceArt))
            {
                cut(p, U::uSpace, COSMOS);
                p.uniformMatrix4fv(U::uBack, 1, GL_FALSE, glm::value_ptr(back));
                p.uniform3f(U::uFeet, body.foot.mV[VX], body.foot.mV[VY], body.foot.mV[VZ]);
                p.uniform1f(U::uScale, body.size);
                p.uniform1f(U::uPower, ramp(s.ground));
                triangle();
            }
            p.unbind();
        }
        if (person)
        {
            LLGLSLShader& p = s.kinds[PERSON];
            p.bind(); common(p);
            p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source, false, LLTexUnit::TFO_BILINEAR);
            p.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &s.mask, false, LLTexUnit::TFO_BILINEAR);
            p.uniform2f(U::uPx, .5f / s.mask.getWidth(), .5f / s.mask.getHeight());
            p.uniform4f(U::uTint, 1.f, 1.f, 1.f, solitary ? 1.f : llmax(ramp(c.level, .27f, .34f), ramp(c.eat, 0.f, .08f)));
            triangle();
            p.unbind();
        }
        drawLimbs(TOOLS * 2, 5, spaceArt);
        drawTools(thingArt, true);
    }
    LLVertexBuffer::unbind();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);

    // Its many samples become one picture, and that is the new finished one.
    s.flat.bindTarget();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, s.layer);
    glBlitFramebuffer(0, 0, s.width, s.height, 0, 0, s.width, s.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    s.flat.flush();
    {
        LLGLDisable noBlend(GL_BLEND);
        LLGLSLShader& p = s.kinds[COPY];
        target.bindTarget();
        p.bind(); common(p);
        p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.flat, false, LLTexUnit::TFO_POINT);
        triangle();
        p.unbind();
        target.flush();
    }
    // Windows read these with soft edges.
    for (LLRenderTarget* t : {&s.space, &s.flat})
    {
        gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE, t->getTexture());
        gGL.getTexUnit(0)->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }

    namespace Lent = AeloVoidShare;
    Lent::space = s.space.getTexture(); Lent::picture = s.flat.getTexture(); Lent::living = s.sheet.getTexture();
    Lent::left = view.left; Lent::bottom = c.H - view.top - view.height; Lent::width = view.width; Lent::height = view.height;
    Lent::holeX = c.holeX.x; Lent::holeY = c.H - c.holeY.x; Lent::holeSize = c.holeW.x;
    Lent::level = c.level; Lent::time = c.time; Lent::calm = c.calm;
    Lent::drawn = LLFrameTimer::getElapsedSeconds();
    return true;
}
} // namespace

Scene& scene() { return state().scene; }

void loadShaders(int level)
{
    State& s = state();
#if !LL_DARWIN
    if (!glDrawArraysInstanced) { s.loaded = false; s.failed = true; return; }
#endif
    // Made later, and only for residents who use the theme: see prepareShaders().
    for (LLGLSLShader& each : s.kinds) if (each.mProgramObject) each.unload();
    for (LLGLSLShader& each : s.things) if (each.mProgramObject) each.unload();
    for (U8& each : s.thing) each = 0;
    s.level = level; s.next = CLOUDS; s.made = 0; s.failed = false; s.loaded = true;
    // Worn already: by the time you have logged in, they are ready.
    if (AurexaGlass::premiumStyle() == "void") askAside();
}

Ready ready()
{
    const State& s = state();
    return s.failed ? Ready::No : s.made == KINDS ? Ready::Yes : Ready::Waiting;
}

bool active() { return wanted() && AeloVoidShare::on() && state().made == KINDS; }
bool hidesTags() { return active() && (state().scene.eat > .02f || state().scene.level > .55f); }
bool wantsDepth() { return wanted() && state().made == KINDS && (state().scene.level > .27f || state().scene.eat > 0.f); }

void show(F32 width, F32 height, F32 scale, Input input, F32 dt)
{
    State& s = state();
    s.shown = S32(LLFrameTimer::getFrameCount());
    Scene& c = s.scene;
    if (width < 64.f || height < 64.f || s.made != KINDS) return;
    // A new pane for a new window, but not while its edge is still being pulled.
    static F32 waitW = 0.f, waitH = 0.f, waitK = 0.f;
    static F64 since = 0.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (waitW != width || waitH != height || std::abs(waitK - scale) > .004f) { waitW = width; waitH = height; waitK = scale; since = now; }
    if (!c.ready() || ((c.W != width || c.H != height || std::abs(c.k - scale) > .004f) && now - since > .20))
    {
        c.build(width, height, scale);
        s.newGlass = true; s.kept = false;
    }
    if (!c.playing) { c.calm = input.calm; c.begin(); }
    input.feet = s.feet; input.feetX = s.feetX; input.feetY = s.feetY; input.tall = s.tall;
    // Space moves behind the glass as you look round.
    const LLVector3& at = LLViewerCamera::getInstance()->getAtAxis();
    const F32 heading = std::atan2(at.mV[VY], at.mV[VX]);
    if (s.stood && dt > 0.f)
    {
        F32 turned = heading - s.heading;
        if (turned > F_PI) turned -= F_TWO_PI; else if (turned < -F_PI) turned += F_TWO_PI;
        s.sway += (llclamp(-turned / dt * .8f, -1.2f, 1.2f) - s.sway) * (1.f - std::exp(-dt * 5.f));
    }
    s.heading = heading; s.stood = true;
    input.sway = s.sway;
    c.step(dt, input);
    if (s.hidden && !AurexaVisibility::solitary())
    {
        // Something else asked for the world, so the pieces of it come back.
        s.hidden = false;
        c.give();
    }
    else if (s.hidden != c.alone) { s.hidden = c.alone; AurexaVisibility::solitude(c.alone); }
}

bool render(LLRenderTarget& source, LLRenderTarget& target)
{
    State& s = state();
    if (!wanted() || !mainPass() || gPipeline.mScreenTriangleVB.isNull() || AeloPhoto::mattePass() || AeloPhoto::gradingCutout())
    {
        if (s.layer && !wanted() && !gSnapshot && mainPass()) releaseLayer();
        return false;
    }
    // A picture of the world without the interface shows the world. Only when
    // there is no world left does it show the void you are standing in.
    if (gSnapshot)
    {
        if (LLViewerCamera::getInstance()->getZoomFactor() > 1.001f) return false;
        if (!gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI) && !s.scene.alone) return false;
    }
    else prepareShaders();
    if (s.made != KINDS || (s.scene.level <= 0.f && s.scene.flash <= 0.f && s.scene.eat <= 0.f && s.scene.intro >= 1.f && !AeloVoidShare::space)) return false;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    LL_PROFILE_GPU_ZONE("Aelo Void");
    return draw(source, target);
}

void stop()
{
    State& s = state();
    s.shown = -100;
    s.scene.restoreNow();
    s.scene.playing = false;
    s.stood = false;
    if (s.hidden) AurexaVisibility::solitude(false);
    s.hidden = false;
}

void release()
{
    State& s = state();
    releaseLayer();
    s.sheet.release();
    for (Numbers* n : {&s.glassMesh, &s.glassTable, &s.crumbMesh, &s.crumbTable, &s.spriteMesh, &s.limbs}) n->drop();
    s.newGlass = true;
    AeloVoidShare::living = 0;
    for (bool& a : AeloVoidShare::alive) a = false;
}
} // namespace AeloVoid
