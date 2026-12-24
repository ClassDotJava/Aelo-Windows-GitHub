// SPDX-License-Identifier: LGPL-2.1-only
// Paradox, drawn. See llaeloparadox.h. Two shader files draw all of it:
// interface/aeloparadox.glsl and, for the living tools, interface/aeloparadoxthing.glsl.
#include "llviewerprecompiledheaders.h"

#include "llaeloparadox.h"
#include "llaeloparadoxplaces.h"
#include "llaeloparadoxshare.h"
#include "llaelophotostudio.h"
#include "llaelosidekickart.h"
#include "llaelovoidaside.h"
#include "llaurexaglass.h"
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
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "pipeline.h"

extern bool gCubeSnapshot;
extern bool gSnapshot;

#include <glm/gtc/type_ptr.hpp>

namespace AeloParadox
{
#include "llaeloparadoxart.inc"

namespace Aside = AeloVoid::Aside;
namespace Lent = AeloParadoxShare;

namespace
{
enum Kind { NONE, COPY, DEPTH, KEEP, FLY, HOLE, SHADE, SHARD, CRACK, POP, RIP, SLIT, GEM, TEAR, RIBBON, SPRITE, KINDS };
const char* const NAMES[KINDS] = {"", "copy", "depth", "keep", "fly", "hole", "shade", "shard", "crack", "pop", "rip", "slit", "gem", "tear", "ribbon", "sprite"};
constexpr S32 CELL = 256, ACROSS = 5, MESH = 1024;
constexpr int OURS = 100; // our parts count from here at the helper
static_assert(THINGS == Lent::Living);
static_assert(THINGS <= ACROSS * ACROSS);

// A texture that holds numbers.
struct Numbers
{
    U32 name = 0;
    S32 w = 0, h = 0;
    void put(const float* from, S32 width, S32 height, bool soft = false)
    {
        gGL.flush();
        if (!name) LLImageGL::generateTextures(1, &name);
        gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE, name);
        if (w == width && h == height) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_FLOAT, from);
        else
        {
            w = width; h = height;
            glTexImage2D(GL_TEXTURE_2D, 0, soft ? GL_RGBA16F : GL_RGBA32F, w, h, 0, GL_RGBA, GL_FLOAT, from);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, soft ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, soft ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    // Any number of them, in rows of MESH.
    void rows(std::vector<float>& numbers)
    {
        const S32 count = llmax(1, S32((numbers.size() / 4 + MESH - 1) / MESH));
        // It only ever grows, so it is not made anew in each frame.
        const S32 tall = llmax(count, h);
        numbers.resize(size_t(tall) * MESH * 4, 0.f);
        put(numbers.data(), MESH, tall);
    }
    void drop() { if (name) LLImageGL::deleteTextures(1, &name); name = 0; w = h = 0; }
};

// Many small things, sorted by what they are painted with.
enum class Sheet { Art, Space, Living };
struct Run { Sheet sheet; S32 first, count; };
struct Swarm
{
    std::vector<float> data;
    std::vector<Run> runs;
    void clear() { data.clear(); runs.clear(); }
    void add(Sheet sheet, F32 x, F32 y, F32 w, F32 h, F32 turn, F32 side, F32 left, F32 top, const LLColor4& c, F32 across, F32 down, F32 mode, F32 how)
    {
        const S32 at = S32(data.size() / 16);
        if (runs.empty() || runs.back().sheet != sheet || fresh) { runs.push_back({sheet, at, 0}); fresh = false; }
        ++runs.back().count;
        for (const F32 n : {x, y, w, h, turn, side, left, top, c.mV[0], c.mV[1], c.mV[2], c.mV[3], across, down, mode, how}) data.push_back(n);
    }
    size_t cut() { fresh = true; return runs.size(); }
    bool fresh = true;
};

struct View { F32 left, top, width, height, W, H, px, time, mx, my, lookX, lookY, unit; };
struct State
{
    Scene scene;
    LLGLSLShader kinds[KINDS], things[THINGS];
    int level = 1;
    bool loaded = false;       // the viewer's shaders are there, so ours can be made
    int next = COPY;           // the kind to make now
    int made = 0;              // all KINDS once they can be drawn with
    bool failed = false;
    U8 thing[THINGS] = {};     // 0 not yet, 1 ready, 2 cannot be made here, 3 resting: see Aside::REST
    F64 madeAt = 0., toolAt = 0., thingAt[THINGS] = {};
    std::string source, thingSource;
    // Made by the helper: see llaelovoidaside.h. The tools come after the kinds.
    bool asked = false, helped = false;
    std::map<int, Aside::Made> parts;

    AeloSidekickArt::Flight::Plate spaceArt{"aurexa/signature/paradox-space.png"}, sheetArt{"aurexa/signature/paradox.png"}, filmArt{"aurexa/signature/paradox-film.png"};
    Numbers mesh, table, way, swarmTable;
    S32 cornerCount = 0;
    Swarm swarm;
    LLRenderTarget picture, distance, sheet;
    U32 width = 0, height = 0;
    bool have = false;         // there is a picture that can be held
    U32 beat = 0;
    S32 drawnSize[THINGS] = {};
    View screen{}, hud{};
    F32 fall = 0.f, shares[Places::CELLS * 4] = {};

    S32 shown = -100;          // the frame the HUD last asked in
    F32 plaque = 372.f, purse = 108.f, looked = 0.f, still = 0.f;
    LLVector3 eye, look;
    // Where you stand in the picture; the next step of the scene reads it.
    bool here = false;
    F32 hereX = 0.f, hereY = 0.f, tall = 314.f;
    // A teleport.
    bool going = false, began = false;
    F64 goingAt = 0.;
    F32 hours = 0.f, minutes = 0.f; // where the hands of the clock point
};
// Never destroyed: release() lets go of its graphics objects well before exit.
State& state() { static State* all = new State; return *all; }

namespace U
{
#define AELO_PARADOX_UNIFORM(name) const LLStaticHashedString name(#name)
AELO_PARADOX_UNIFORM(uView); AELO_PARADOX_UNIFORM(uSize); AELO_PARADOX_UNIFORM(uMouse); AELO_PARADOX_UNIFORM(uMore); AELO_PARADOX_UNIFORM(uAt);
AELO_PARADOX_UNIFORM(uHow); AELO_PARADOX_UNIFORM(uBack); AELO_PARADOX_UNIFORM(uEye); AELO_PARADOX_UNIFORM(uFeet); AELO_PARADOX_UNIFORM(uBase);
AELO_PARADOX_UNIFORM(uLast); AELO_PARADOX_UNIFORM(uAges); AELO_PARADOX_UNIFORM(uAge); AELO_PARADOX_UNIFORM(uPath); AELO_PARADOX_UNIFORM(uRip);
AELO_PARADOX_UNIFORM(uBox); AELO_PARADOX_UNIFORM(uLag); AELO_PARADOX_UNIFORM(uCut); AELO_PARADOX_UNIFORM(uTint); AELO_PARADOX_UNIFORM(uGem);
AELO_PARADOX_UNIFORM(uTear); AELO_PARADOX_UNIFORM(uClock); AELO_PARADOX_UNIFORM(uHot); AELO_PARADOX_UNIFORM(uWave); AELO_PARADOX_UNIFORM(uFirst);
AELO_PARADOX_UNIFORM(uBetween); AELO_PARADOX_UNIFORM(uMosaic); AELO_PARADOX_UNIFORM(uRing); AELO_PARADOX_UNIFORM(uCell); AELO_PARADOX_UNIFORM(uHub);
const LLStaticHashedString sT("T0"), sHover("h"), sKick("k"), sSeed("sd"), sPx("px"), sSpin("spin"), sBroken("br"), sLook("m"), sZero("zz");
#undef AELO_PARADOX_UNIFORM
}

bool mainPass()
{
    return !gCubeSnapshot && !LLPipeline::sShadowRender && !LLPipeline::sReflectionRender && !LLPipeline::sImpostorRender &&
        !LLPipeline::sRenderingHUDs && gPipeline.mRT == &gPipeline.mMainRT && !gPipeline.mHeroProbeManager.isMirrorPass() &&
        LLViewerCamera::sCurCameraID == LLViewerCamera::CAMERA_WORLD;
}
// On the way to another region the HUD can miss a few frames.
bool wanted() { return S32(LLFrameTimer::getFrameCount()) - state().shown <= (state().scene.flight.on ? 45 : 3) && !gUseWireframe && !AeloPhoto::cameraMode(); }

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
// Asks the helper for all of it, once: first what the scene is drawn with, then the tools.
void askAside()
{
    State& s = state();
    if (s.asked || !s.loaded || s.failed) return;
    s.asked = true;
    // Finished ones go through the viewer's own store of them.
    if (!LLShaderMgr::instance()->mShaderCacheEnabled || LLShaderMgr::instance()->mShaderCacheDir.empty()) return;
    const std::string scene = bodyOf("aeloparadox.glsl"), tools = bodyOf("aeloparadoxthing.glsl");
    if (scene.empty() || tools.empty()) return;
    const std::string version = gGLManager.mGLSLVersionMinor >= 20 ? "#version 420\n" : "#version 400\n";
    std::vector<Aside::Part> parts;
    const auto add = [&](int index, const char* which, int number, const std::string& body)
    {
        const std::string rest = std::string("#define ") + which + " " + std::to_string(number) + "\n" + body;
        parts.push_back({OURS + index, version + "#define VERTEX_SHADER 1\n" + rest, version + "#define FRAGMENT_SHADER 1\n" + rest});
    };
    for (int i = COPY; i < KINDS; ++i) add(i, "PARADOX_KIND", i, scene);
    for (int i = 0; i < THINGS; ++i) add(KINDS + i, "PARADOX_THING", i + 1, tools);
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
    program.mName = "Aelo Paradox " + name;
    program.mShaderFiles = {{file, GL_VERTEX_SHADER}, {file, GL_FRAGMENT_SHADER}};
    program.mShaderLevel = state().level;
    program.clearPermutations();
    program.addPermutation(which, std::to_string(number));
    program.addPermutation("PARADOX_SOURCE", source);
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
    if (helped) for (Aside::Made& each : Aside::take(OURS, OURS + 100)) { const int index = each.index - OURS; s.parts[index] = std::move(each); }
    if (s.source.empty()) { s.source = keyOf(bodyOf("aeloparadox.glsl")); s.thingSource = keyOf(bodyOf("aeloparadoxthing.glsl")); }
    // One in each frame as they come from the helper. Without it, all at once.
    while (s.next < KINDS)
    {
        if (helped && !s.parts.count(s.next)) return;
        if (!make(s.kinds[s.next], NAMES[s.next], "interface/aeloparadox.glsl", "PARADOX_KIND", s.next, s.source, s.next))
        {
            for (LLGLSLShader& each : s.kinds) if (each.mProgramObject) each.unload();
            s.failed = true;
            LL_WARNS("Aelo") << "Paradox cannot be drawn on this machine: " << NAMES[s.next] << LL_ENDL;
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
        if (!s.thing[i] && (!helped || s.parts.count(KINDS + i) > 0))
        {
            s.thing[i] = make(s.things[i], "tool " + std::to_string(i), "interface/aeloparadoxthing.glsl", "PARADOX_THING", i + 1, s.thingSource, KINDS + i) ? 3 : 2;
            s.thingAt[i] = s.toolAt = now;
            return;
        }
}

// ---------------------------------------------------------------- targets
void releaseTargets()
{
    State& s = state();
    s.picture.release(); s.distance.release();
    s.width = s.height = 0;
    s.have = false;
    Lent::slit = nullptr;
}
bool prepareTargets(U32 width, U32 height)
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
        for (bool& a : Lent::alive) a = false;
    }
    if (!Places::prepare(width, height)) return false;
    if (s.width == width && s.height == height) return true;
    releaseTargets();
    // Both with smaller ones of themselves: the old ages look at those.
    if (!s.picture.allocate(width, height, GL_RGB10_A2, false, LLTexUnit::TT_TEXTURE, LLTexUnit::TMG_AUTO) ||
        !s.distance.allocate(llmax(16u, width / 2), llmax(16u, height / 2), GL_RGBA16F, false, LLTexUnit::TT_TEXTURE, LLTexUnit::TMG_AUTO))
    {
        releaseTargets();
        return false;
    }
    s.width = width; s.height = height;
    return true;
}

// ---------------------------------------------------------------- small helpers
void triangle() { gPipeline.mScreenTriangleVB->setBuffer(); glDrawArrays(GL_TRIANGLES, 0, 3); }
void corners(S32 count) { gPipeline.mScreenTriangleVB->setBuffer(); glDrawArrays(GL_TRIANGLES, 0, count); }
void strip() { gPipeline.mScreenTriangleVB->setBuffer(); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); }
void rect(LLGLSLShader& p, F32 x, F32 y, F32 w, F32 h) { if (w <= 0.f || h <= 0.f) return; p.uniform4f(U::uAt, x, y, w, h); strip(); }
void bindRaw(LLGLSLShader& program, S32 where, U32 name)
{
    const S32 channel = program.getTextureChannel(where);
    if (channel >= 0) gGL.getTexUnit(channel)->bindManual(LLTexUnit::TT_TEXTURE, name);
}
void bindArt(LLGLSLShader& program, S32 where, const LLUIImagePtr& art, bool wrap = false)
{
    const S32 channel = program.getTextureChannel(where);
    if (channel < 0 || art.isNull() || !gGL.getTexUnit(channel)->bind(art->getImage().get())) return;
    if (wrap) gGL.getTexUnit(channel)->setTextureAddressMode(LLTexUnit::TAM_WRAP);
}
void premultiplied() { gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA); }
void common(LLGLSLShader& p, const View& v)
{
    State& s = state();
    p.uniform4f(U::uView, v.left, v.top, v.width, v.height);
    p.uniform4f(U::uSize, v.W, v.H, v.px, v.time);
    p.uniform4f(U::uMouse, v.mx, v.my, v.lookX, v.lookY);
    p.uniform4f(U::uMore, s.fall, s.scene.hue, std::log2(.8333f / v.px), 0.f);
}
void cut(LLGLSLShader& p, const LLStaticHashedString& name, const Patch& c)
{
    p.uniform4f(name, F32(c.x) / SHEET, 1.f - F32(c.y + c.h) / SHEET, F32(c.w) / SHEET, F32(c.h) / SHEET);
}
// Everything needed to see this place at another time.
void lookBack(LLGLSLShader& p, const View& v)
{
    State& s = state();
    p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.picture, false, LLTexUnit::TFO_TRILINEAR);
    p.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &s.distance, false, LLTexUnit::TFO_TRILINEAR);
    p.bindTexture(LLShaderMgr::DEFERRED_PROJECTION, &Places::sheet(), false, LLTexUnit::TFO_TRILINEAR);
    p.uniform4fv(U::uCell, Places::CELLS, s.shares);
    const F32 k = s.screen.unit / v.unit;
    p.uniform2f(U::uHub, s.scene.hole.x * k, s.scene.hole.y * k);
}
void sheets(LLGLSLShader& p, const LLUIImagePtr& space, const LLUIImagePtr& film)
{
    bindArt(p, LLShaderMgr::DEFERRED_BLOOM, space);
    bindArt(p, LLShaderMgr::DEFERRED_EMISSIVE, film, true);
    cut(p, U::uBetween, BETWEEN); cut(p, U::uMosaic, MOSAIC); cut(p, U::uRing, RING);
}

// ---------------------------------------------------------------- the living tools
struct LiveNow { F32 hover = 0.f, kick = 0.f, seed = 0.f, spin = 0.f, lookX = 0.f, lookY = 0.f, time = 0.f, broken = 0.f; bool now = false; U32 every = 3; };
void liven(Thing which, F32 size, const LiveNow& o, const LLUIImagePtr& art)
{
    State& s = state();
    if (s.thing[which] != 1) return;
    const S32 px = llclamp((ll_round(size) + 13) / 14 * 14, 28, CELL);
    // Resting ones move a little less often.
    if (s.drawnSize[which] == px && !o.now && (s.beat + U32(which)) % o.every) return;
    LLGLSLShader& p = s.things[which];
    p.bind();
    bindArt(p, LLShaderMgr::DEFERRED_DIFFUSE, art);
    s.drawnSize[which] = px;
    const S32 x = S32(which) % ACROSS * CELL, y = S32(which) / ACROSS * CELL;
    glViewport(x, y, px, px);
    cut(p, U::uMosaic, MOSAIC);
    p.uniform1f(U::sT, o.time + o.seed); p.uniform1f(U::sHover, llclamp(o.hover, 0.f, 1.15f)); p.uniform1f(U::sKick, llmax(0.f, o.kick));
    p.uniform1f(U::sSeed, o.seed); p.uniform1f(U::sPx, 3.4f / px); p.uniform1f(U::sSpin, o.spin); p.uniform1f(U::sBroken, llmax(0.f, o.broken));
    p.uniform2f(U::sLook, o.lookX, o.lookY); p.uniform1i(U::sZero, 0);
    triangle();
    p.unbind();
    const F32 side = F32(CELL * ACROSS);
    Lent::cells[which] = {(x + .5f) / side, (y + .5f) / side, (x + px - .5f) / side, (y + px - .5f) / side};
    Lent::alive[which] = true;
}
void liveAll(F32 pixels, const LLUIImagePtr& art)
{
    State& s = state();
    const Scene& c = s.scene;
    const F32 t = c.calm ? 3.2f : s.screen.time;
    ++s.beat;
    LLGLDisable noBlend(GL_BLEND);
    s.sheet.bindTarget();
    const bool moving = std::abs(c.wind.v) > .15f || c.flight.on;
    const auto one = [&](const Live& m, Thing which, F32 x, F32 y, F32 size, F32 more, U32 every)
    {
        LiveNow o;
        o.time = t; o.seed = m.seed; o.hover = llclamp(m.lit.x + more, 0.f, 1.f); o.kick = m.k * m.k; o.spin = m.turn.x * .2f;
        o.broken = c.calm ? llmin(.3f, m.broken.x) : m.broken.x;
        if (!c.calm) { o.lookX = llclamp((c.hx - x) / 520.f, -1.f, 1.f); o.lookY = llclamp((c.hy - y) / 420.f, -1.f, 1.f); }
        o.now = m.lit.x > .03f || m.k > 0.f; o.every = every;
        liven(which, size * c.k * pixels, o, art);
    };
    if (c.grow > 0.f)
        for (const Tool& m : c.tools) one(m, m.thing, m.x, m.y, m.s < SHOWN ? 162.f * llmax(.5f, m.seat.k) : 84.f, m.open ? .45f : 0.f, moving ? 6 : m.s < SHOWN ? 3 : 7);
    if (c.edge > 0.f)
    {
        for (const Trinket& m : c.small) one(m, m.thing, m.x, m.y, 84.f, 0.f, moving ? 9 : 5);
        Live coin;
        coin.broken.snap(0.f);
        one(coin, COIN, c.hx, c.hy, 58.f, 0.f, 5);
    }
    s.sheet.flush();
}

// ---------------------------------------------------------------- the small things
const LLColor4 WHITE(1.f, 1.f, 1.f, 1.f);
LLColor4 tone(F32 r, F32 g, F32 b, F32 a) { return LLColor4(r, g, b, a); }
void glow(F32 x, F32 y, F32 r, F32 red, F32 green, F32 blue, F32 a) { state().swarm.add(Sheet::Art, x, y, 2.f * r, 2.f * r, 0.f, 1.f, 0.f, 0.f, tone(red, green, blue, a), 1.f, 1.f, 2.f, 0.f); }
void star(F32 x, F32 y, F32 w, F32 turn, F32 red, F32 green, F32 blue, F32 a) { state().swarm.add(Sheet::Art, x, y, w, w, turn, 1.f, 0.f, 0.f, tone(red, green, blue, a), 1.f, 1.f, 4.f, 0.f); }
void shade(F32 x, F32 y, F32 w, F32 h, F32 a, F32 power) { state().swarm.add(Sheet::Art, x, y, w, h, 0.f, 1.f, 0.f, 0.f, tone(.17f, .12f, .38f, a), 1.f, 1.f, 3.f, power); }
void painted(Sheet sheet, const Patch& c, F32 x, F32 y, F32 w, F32 h, F32 turn, const LLColor4& tint, F32 px)
{
    state().swarm.add(sheet, x, y, w, h, turn, 1.f, F32(c.x) / SHEET, 1.f - F32(c.y) / SHEET, tint, F32(c.w) / SHEET, -F32(c.h) / SHEET, 0.f, llmax(0.f, std::log2(F32(c.w) * px / llmax(w, .01f))));
}
// A tool out of the living sheet, or its painting while the living one is on its way.
void tool(Thing which, F32 x, F32 y, F32 w, F32 turn, const LLColor4& tint, F32 flat, F32 px)
{
    if (tint.mV[3] < .004f || w < .5f) return;
    if (Lent::alive[which])
    {
        const auto& c = Lent::cells[which];
        state().swarm.add(Sheet::Living, x, y, w, w, turn, 1.f, c.left, c.top, tint, c.right - c.left, c.bottom - c.top, 5.f, flat);
        return;
    }
    const Patch& c = STILLS[which];
    const F32 size = w * .60f, k = size / F32(llmax(c.w, c.h));
    painted(Sheet::Art, c, x, y, c.w * k, c.h * k, turn, tint, px);
}
// The long hand is a blade. x, y is where its point is.
void blade(F32 x, F32 y, F32 turn, F32 h, const LLColor4& tint, F32 px)
{
    painted(Sheet::Art, BLADE, x - std::sin(turn) * h * .5f, y + std::cos(turn) * h * .5f, h * BLADE.w / BLADE.h, h, turn, tint, px);
}

struct Pass { F32 a, r, z, s, w; int n; bool ribbon; };
struct Floating { F32 a, r, s, w, p, z; int n; };
struct Mote { F32 x, y, s, v, a, c; };
struct Air
{
    std::array<Pass, 62> pass;
    std::array<Floating, 46> hang;
    std::array<Mote, 44> dust;
    Air()
    {
        Chance r(771u);
        for (int i = 0; i < int(pass.size()); ++i) { Pass& p = pass[size_t(i)]; p.a = r() * TURN; p.r = .5f + .9f * r(); p.z = r(); p.n = i % 16 < 10 ? i % 16 : 12 + i % 4; p.s = .7f + .9f * r(); p.w = (r() - .5f) * 5.f; p.ribbon = i % 5 == 0; }
        for (int i = 0; i < int(hang.size()); ++i) { Floating& p = hang[size_t(i)]; p.a = r() * TURN; p.r = 260.f + 640.f * r(); p.n = i % 7 < 5 ? i % 12 : 12 + i % 4; const F32 q = r(); p.s = 18.f + 44.f * q * q; p.w = (r() - .5f) * .5f; p.p = r() * 9.f; p.z = .3f + r(); }
        for (Mote& p : dust) { p.x = r(); p.y = r(); p.s = 4.f + 9.f * r() * r(); p.v = .4f + r(); p.a = r() * 9.f; p.c = r(); }
    }
};
const Air& air() { static const Air all; return all; }
// Where something we pass is: how close it is, how large, and where.
std::array<F32, 4> passed(const Scene& c, const Pass& p)
{
    F32 d = std::fmod(p.z + c.Z * .42f, 1.f);
    if (d < 0.f) d += 1.f;
    const F32 q = 1.f / (1.05f - d);
    return {d, q, c.hole.x + std::cos(p.a) * p.r * 62.f * q, c.hole.y + std::sin(p.a) * p.r * 48.f * q};
}
// Glass, clocks and rings of time that we pass on the way.
void addPassing()
{
    const Scene& c = state().scene;
    const View& v = state().screen;
    const F32 k = c.rush;
    if (k <= .02f) return;
    const F32 n0 = std::floor(c.Z);
    for (int i = 0; i < 3; ++i)
    {
        const F32 e = c.Z - n0 - F32(i), R = -210.f + 1750.f * std::pow(llmax(e + k * (i ? 1.f : .35f), 0.f), 1.35f);
        if (n0 + i >= F32(c.last()) || R < 30.f || R > 2100.f) continue;
        const F32 w = R * 2.10f;
        painted(Sheet::Space, RING, c.hole.x, c.hole.y, w, w / 1.22f, (n0 + i) * 1.3f + v.time * .5f, tone(1.f, 1.f, 1.f, k * ramp(R, 30.f, 160.f) * ramp(R, 1900.f, 800.f)), v.px);
    }
    for (const Pass& p : air().pass)
    {
        if (p.ribbon) continue;
        const auto [d, q, x, y] = passed(c, p);
        const F32 s = 13.f * q * p.s;
        painted(Sheet::Art, PART_CUTS[p.n], x, y, s, s, p.a + p.w * (v.time * .5f + d), tone(1.f, 1.f, 1.f, k * ramp(d, .02f, .25f) * ramp(d, 1.f, .95f)), v.px);
    }
}
// Glass that hangs in the air while time is shattered.
void addHanging()
{
    const Scene& c = state().scene;
    const View& v = state().screen;
    const F32 k = c.wide.x * (1.f - hold(c.burst * 2.f));
    if (k <= .02f) return;
    const F32 toHud = state().screen.unit / state().hud.unit;
    for (const Floating& q : air().hang)
    {
        const F32 g = 1.f - std::exp(-llmax(0.f, c.time - c.brokenAt) * (1.6f + q.z)), R = q.r * g;
        const F32 x = c.me.x + std::cos(q.a) * R + c.lookX * q.z * 2.f, y = c.me.y + std::sin(q.a) * R * .56f + c.lookY * q.z * 2.f + std::sin(v.time * .5f + q.p) * 5.f;
        if (y > c.sh * .823f || AeloParadox::length(x * toHud - c.coX, y * toHud - c.coY) < Scene::coR * 1.6f) continue;
        const F32 s = q.s * (.6f + .6f * q.z), dx = x - c.sx, dy = y - c.sy, f = std::exp(-(dx * dx + dy * dy) / 9000.f) * 30.f, dd = AeloParadox::length(dx, dy) + 1.f;
        painted(Sheet::Art, PART_CUTS[q.n], x + dx / dd * f, y + dy / dd * f, s, s, q.p + q.w * v.time, tone(1.f, 1.f, 1.f, hold(k)), v.px);
    }
}
// The blow itself: one ring of light that runs out over everything.
void addBlow()
{
    const Scene& c = state().scene;
    const F32 b = c.burst;
    if (b <= 0.f || b >= 1.f) return;
    const F32 e = 1.f - std::pow(1.f - b, 2.2f), w = 160.f + 2700.f * e, a = std::pow(1.f - b, 1.4f);
    static constexpr F32 rings[3][4] = {{1.f, 1.2f, 1.15f, 1.25f}, {.86f, 1.15f, .85f, 1.05f}, {.72f, .80f, 1.05f, 1.2f}};
    for (const auto& r : rings) painted(Sheet::Space, RING, c.hole.x, c.hole.y, w * r[0], w * r[0] / 1.22f, r[0] * 9.f + b * 2.f, tone(r[1], r[2], r[3], a * r[0]), 1.f);
    glow(c.hole.x, c.hole.y, 900.f * (1.f - b) + 200.f, 1.1f, 1.02f, 1.15f, a * .9f);
}
// Small clear bubbles come up out of the tears.
void addDust()
{
    const Scene& c = state().scene;
    const View& v = state().hud;
    const F32 k = hold(c.edge), rate = 1.f - hold(c.stopped.x);
    if (k <= 0.f) return;
    static F32 risen = 0.f;
    if (!c.calm) risen += state().looked * (rate * .9f + .1f);
    for (const Mote& p : air().dust)
    {
        F32 h = std::fmod(p.y - risen * .030f * p.v + 1000.f, 1.f);
        const F32 at = p.x * v.W, ax = std::abs(p.x - .5f) * 2.f, y = v.H + 8.f - (1.f - h) * blend(130.f, 360.f, ax * ax), x = at + std::sin(v.time * .6f + p.a) * 12.f;
        const F32 a = ramp(h, 1.f, .9f) * ramp(h, 0.f, .45f) * k;
        const LLColor4 t = p.c < .33f ? tone(.92f, .80f, 1.05f, a * .75f) : p.c < .66f ? tone(1.05f, .82f, .95f, a * .75f) : tone(.80f, 1.02f, 1.05f, a * .75f);
        state().swarm.add(Sheet::Art, x, y, p.s, p.s, 0.f, 1.f, 0.f, 0.f, t, 1.f, 1.f, 1.f, 1.f);
    }
}
struct OnClock { F32 x, y, turn, length, grown; };
OnClock onClock()
{
    const State& s = state();
    const Scene& c = s.scene;
    const F32 k = ramp(c.grow, .4f, 1.f), l = Scene::coR * .80f, sway = c.stopped.x > .5f && !c.calm ? std::sin(c.time * 40.f) * .004f : 0.f;
    const F32 a = s.minutes + sway - (1.f - k) * 7.f;
    return {c.coX + std::sin(a) * l, c.coY - std::cos(a) * l, a, l / HUB, k};
}
void addCoil()
{
    State& s = state();
    const Scene& c = s.scene;
    const View& v = s.hud;
    const F32 g = c.grow, R = Scene::coR;
    if (g <= 0.f) return;
    struct Shown { F32 s; const Tool* m; bool own; };
    std::vector<Shown> show;
    for (const Tool& m : c.tools)
        for (const F32 o : {-16.f, 0.f, 16.f})
        {
            const F32 at = m.s + o;
            if (at < -1.f || at > 23.4f || (o < 0.f && c.roll)) continue;
            show.push_back({at, &m, o == 0.f});
        }
    std::sort(show.begin(), show.end(), [](const Shown& a, const Shown& b) { return a.s > b.s; });
    const auto clear = [g](F32 q) { return hold((q + 1.f) * 1.8f) * ramp(18.5f - q, 0.f, 4.f) * ramp(g * 30.f - q, 0.f, 3.f); };
    for (const Shown& q : show)
    {
        if (q.s > 13.f) continue;
        const Seat p = c.spot(q.s);
        shade(p.x, p.y + 5.f * p.k, 128.f * p.k, 112.f * p.k, .20f * clear(q.s), 1.5f);
    }
    bool hands = false;
    const auto both = [&]
    {
        hands = true;
        const F32 l = R * .47f, k = ramp(g, .5f, 1.f), a = s.hours;
        blade(c.coX + std::sin(a) * l + 2.f, c.coY - std::cos(a) * l + 4.f, a, l / HUB, tone(.10f, .05f, .28f, k * .5f), v.px);
        blade(c.coX + std::sin(a) * l, c.coY - std::cos(a) * l, a, l / HUB, tone(1.f, 1.f, 1.f, k), v.px);
        const OnClock h = onClock();
        if (c.out.x > .002f || h.grown <= 0.f) return;
        blade(h.x + 2.f, h.y + 4.f, h.turn, h.length * blend(.3f, 1.f, h.grown), tone(.10f, .05f, .28f, h.grown * .55f), v.px);
        blade(h.x, h.y, h.turn, h.length * blend(.3f, 1.f, h.grown), tone(1.f, 1.f, 1.f, h.grown), v.px);
    };
    for (const Shown& q : show)
    {
        if (!hands && q.s < 7.6f) both();
        const Tool& m = *q.m;
        const Seat p = q.own ? m.seat : c.spot(q.s);
        const F32 w = 150.f * p.k * (q.own ? m.size.x : 1.f), a = clear(q.s), y = p.y - (q.own ? 7.f * m.lit.x : 0.f);
        const F32 r = (c.calm ? 0.f : std::sin(v.time * .42f + m.seed) * .04f) + m.turn.x * .06f - c.wind.v * .012f;
        if (q.own)
        {
            // What is about to be, and what just was.
            tool(m.thing, p.x, y - 3.f, w * (1.05f + .16f * (1.f - m.soon.x)), r, tone(1.35f, .75f, 1.f, .55f * m.soon.x * (1.f - m.lit.x)), 1.f, v.px);
            tool(m.thing, p.x, y, w * (1.f + .30f * (1.f - m.past)), r, tone(.70f, .90f, 1.25f, .50f * m.past * (1.f - m.lit.x)), 1.f, v.px);
        }
        if (std::abs(c.wind.v) > 1.2f && !c.calm && q.s < 14.f)
            for (int i = 2; i > 0; --i)
            {
                const Seat e = c.spot(llmax(-1.f, q.s + c.wind.v * .030f * i));
                tool(m.thing, e.x, e.y, 150.f * e.k, r, i == 2 ? tone(1.15f, .75f, 1.f, a * .20f) : tone(.7f, .95f, 1.2f, a * .40f), .7f, v.px);
            }
        const F32 light = 1.f + (q.own ? .08f * m.lit.x : 0.f);
        tool(m.thing, p.x, y, w, r, tone(light, light, light, a), 0.f, v.px);
    }
    if (!hands) both();
    // Its middle: here time comes out.
    const F32 hk = c.blade ? 1.f : c.hub.lit.x;
    glow(c.coX, c.coY, 26.f + 16.f * hk + 20.f * c.hub.k, 1.1f, .9f, 1.2f, .55f * ramp(g, .4f, 1.f));
    if (hk > .02f) star(c.coX, c.coY, 70.f + 30.f * hk, v.time * .5f, 1.15f, 1.f, 1.25f, .8f * hk);
}
void addSmall()
{
    const Scene& c = state().scene;
    const View& v = state().hud;
    const F32 e = ramp(c.edge, .12f, .34f), o = ramp(c.bar(), .85f, 1.f);
    for (const Trinket& t : c.small)
    {
        tool(t.thing, t.x, t.y, 66.f * (1.f + .3f * (1.f - t.past)), 0.f, tone(.7f, .9f, 1.25f, .5f * e * t.past * (1.f - t.lit.x)), 1.f, v.px);
        tool(t.thing, t.x + 4.f * t.lit.x, t.y, 62.f * t.size.x, t.turn.x * .3f, tone(1.f, 1.f, 1.f, e * (t.on ? 1.f : .45f)), 0.f, v.px);
    }
    tool(COIN, 14.f + state().plaque - state().purse + 17.f, 42.5f, 42.f, 0.f, tone(1.f, 1.f, 1.f, o), 0.f, v.px);
}
void drawSwarm(size_t from, size_t to, const View& v, const LLUIImagePtr& space, const LLUIImagePtr& art)
{
    State& s = state();
    if (from >= to) return;
    LLGLSLShader& p = s.kinds[SPRITE];
    p.bind(); common(p, v);
    bindRaw(p, LLShaderMgr::DEFERRED_NOISE, s.swarmTable.name);
    for (size_t i = from; i < to; ++i)
    {
        const Run& r = s.swarm.runs[i];
        if (r.sheet == Sheet::Living) p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.sheet, false, LLTexUnit::TFO_BILINEAR);
        else bindArt(p, LLShaderMgr::DEFERRED_DIFFUSE, r.sheet == Sheet::Space ? space : art);
        p.uniform1i(U::uFirst, r.first);
        gPipeline.mScreenTriangleVB->setBuffer();
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, r.count);
    }
    p.unbind();
}

// ---------------------------------------------------------------- larger things
void ribbon(LLGLSLShader& p, const View& v, int which, F32 seed, F32 x, F32 y, F32 turn, F32 len, F32 alpha, bool mirror, F32 wave)
{
    const Patch& q = RIB_CUTS[which];
    const F32 h = len * q.h / q.w;
    const bool calm = state().scene.calm;
    cut(p, U::uCut, q);
    p.uniform4f(U::uHow, turn, mirror ? -1.f : 1.f, 0.f, 0.f);
    p.uniform4f(U::uWave, calm ? .4f : wave, 4.6f, calm ? 0.f : 1.5f, seed);
    p.uniform4f(U::uTint, 0.f, 0.f, llmax(0.f, std::log2(q.w * v.px / llmax(len, .01f))), alpha);
    rect(p, x, y, len, h * 1.36f);
}
void drawPassingRibbons(const LLUIImagePtr& art)
{
    State& s = state();
    const Scene& c = s.scene;
    if (c.rush <= .02f) return;
    LLGLSLShader& p = s.kinds[RIBBON];
    p.bind(); common(p, s.screen); bindArt(p, LLShaderMgr::DEFERRED_DIFFUSE, art);
    int i = 0;
    for (const Pass& each : air().pass)
    {
        if (each.ribbon)
        {
            const auto [d, q, x, y] = passed(c, each);
            ribbon(p, s.screen, i % 6, i * .37f, x, y, each.a, 54.f * q * (1.f + .5f * c.rush), c.rush * ramp(d, .02f, .30f) * ramp(d, 1.f, .93f), false, .7f);
        }
        ++i;
    }
    p.unbind();
}
void drawRibbons(const LLUIImagePtr& art)
{
    State& s = state();
    const Scene& c = s.scene;
    const View& v = s.hud;
    if (c.edge <= .02f) return;
    LLGLSLShader& p = s.kinds[RIBBON];
    p.bind(); common(p, v); bindArt(p, LLShaderMgr::DEFERRED_DIFFUSE, art);
    static constexpr F32 late[5] = {1.1f, .6f, .2f, 2.2f, 4.f};
    const F32 toHud = s.screen.unit / v.unit;
    for (int i = 0; i < int(c.ribbons.size()); ++i)
    {
        const Ribbon& r = c.ribbons[size_t(i)];
        const F32 e = i > 4 ? ramp(c.grow * 2.2f - 1.2f - (i - 5) * .05f) : ramp(c.edge * 5.f - late[i]);
        if (e <= .01f) continue;
        const F32 dx = v.mx - r.x, dy = v.my - r.y, close = std::exp(-(dx * dx + dy * dy) / 52000.f), own = 1.f + .3f * ((i * 7) % 5) / 5.f;
        const F32 sway = c.calm ? 0.f : std::sin(v.time * .5f * own + i * 2.f) * .10f + close * .16f * std::sin(v.time * 2.4f + i);
        ribbon(p, v, r.n, i * .37f, r.x + v.lookX * .6f + c.shakeX * toHud, r.y + v.lookY * .6f + c.shakeY * toHud, r.r + sway,
               r.l * e * (1.f + .16f * c.wide.x + .22f * r.push) * (.75f + .25f * c.torn_()), ramp(e, 0.f, .3f), r.m, r.w * (1.f + close + r.push));
    }
    p.unbind();
}
void drawFlight(const LLUIImagePtr& space, const LLUIImagePtr& film)
{
    State& s = state();
    const Scene& c = s.scene;
    LLGLSLShader& p = s.kinds[FLY];
    LLGLDisable noBlend(GL_BLEND);
    p.bind(); common(p, s.screen); lookBack(p, s.screen); sheets(p, space, film);
    std::array<int, 20> ages{};
    const int first = c.agesFrom(ages);
    std::array<F32, 20> numbers{};
    for (size_t i = 0; i < 20; ++i) numbers[i] = F32(ages[i]);
    p.uniform4f(U::uHow, c.Z, c.rush, c.rush, hold(c.flash));
    p.uniform1i(U::uBase, first);
    p.uniform1i(U::uLast, c.last());
    p.uniform4fv(U::uAges, 5, numbers.data());
    rect(p, 0.f, 0.f, s.screen.W, s.screen.H);
    p.unbind();
}
void drawPieces(const LLUIImagePtr& space, size_t hangFrom, size_t hangTo, const LLUIImagePtr& art)
{
    State& s = state();
    const Scene& c = s.scene;
    const View& v = s.screen;
    const bool cracks = c.time - c.crackAt < 3.f;
    for (const Kind kind : {HOLE, SHADE, SHARD, CRACK})
    {
        if ((kind == HOLE && c.flight.on) || (kind == CRACK && !cracks)) continue;
        LLGLSLShader& p = s.kinds[kind];
        p.bind(); common(p, v);
        bindRaw(p, LLShaderMgr::DEFERRED_NOISE, s.mesh.name);
        bindRaw(p, LLShaderMgr::DEFERRED_LIGHT, s.table.name);
        if (kind == SHARD) lookBack(p, v);
        if (kind == HOLE || kind == SHARD)
        {
            bindArt(p, LLShaderMgr::DEFERRED_BLOOM, space);
            cut(p, U::uBetween, BETWEEN); cut(p, U::uMosaic, MOSAIC);
        }
        corners(s.cornerCount);
        p.unbind();
    }
    drawSwarm(hangFrom, hangTo, v, space, art);
}
void drawPops(const LLUIImagePtr& space, const LLUIImagePtr& film)
{
    State& s = state();
    if (s.scene.pops.empty()) return;
    LLGLSLShader& p = s.kinds[POP];
    p.bind(); common(p, s.screen); lookBack(p, s.screen); sheets(p, space, film);
    for (const Pop& each : s.scene.pops)
    {
        if (each.open.x <= .01f) continue;
        p.uniform4f(U::uHow, each.x, each.y, each.r, each.open.x);
        p.uniform1i(U::uAge, each.age);
        const F32 e = each.r * 1.35f + 44.f;
        rect(p, each.x - e, each.y - e, 2.f * e, 2.f * e);
    }
    p.unbind();
}
void drawCuts(const LLUIImagePtr& space, const LLUIImagePtr& film)
{
    State& s = state();
    const Scene& c = s.scene;
    if (c.cuts.empty() && c.stroke.size() < 2) return;
    LLGLSLShader& p = s.kinds[RIP];
    p.bind(); common(p, s.screen); lookBack(p, s.screen); sheets(p, space, film);
    const auto one = [&](const std::array<float, KNOTS * 4>& path, int n, F32 open, F32 hot, F32 wide, F32 seed, int age, int before, F32 turned)
    {
        F32 l = 1.e9f, t = 1.e9f, r = -1.e9f, b = -1.e9f;
        for (int i = 0; i < n; ++i) { const float* q = &path[size_t(i) * 4]; l = llmin(l, q[0]); r = llmax(r, q[0]); t = llmin(t, q[1]); b = llmax(b, q[1]); }
        const F32 e = wide * 1.3f + 130.f;
        l = llmax(0.f, l - e); t = llmax(0.f, t - e); r = llmin(s.screen.W, r + e); b = llmin(s.screen.H, b + e);
        p.uniform4fv(U::uPath, KNOTS, path.data());
        p.uniform4f(U::uHow, llmax(open, .004f), hot, wide * (1.f + .22f * hot), seed);
        p.uniform4f(U::uRip, F32(n), F32(age), F32(before), turned);
        rect(p, l, t, r - l, b - t);
    };
    for (const Cut& q : c.cuts)
        if (q.open.x > .004f) one(q.path, q.n, hold(q.open.x, 0.f, 1.25f), q.lit.x, q.wide, q.seed, c.slots[size_t(q.slot)].age, c.slots[size_t(q.before)].age, q.turned.x);
    if (c.stroke.size() > 1)
    {
        F32 all = 0.f;
        for (size_t i = 1; i < c.stroke.size(); ++i) all += between(c.stroke[i], c.stroke[i - 1]);
        std::array<float, KNOTS * 4> path{};
        const int n = int(hold(round_(all / 50.f), 2.f, F32(KNOTS)));
        Scene::lay(c.stroke, all, n, path);
        one(path, n, .045f, 0.f, 60.f, 1.f, c.slots[0].age, c.slots[0].age, 1.f);
    }
    p.unbind();
}
void drawTear(const LLUIImagePtr& space, const LLUIImagePtr& film)
{
    State& s = state();
    const Scene& c = s.scene;
    const View& v = s.hud;
    if (c.edge <= 0.f && c.grow <= 0.f) return;
    LLGLSLShader& p = s.kinds[TEAR];
    p.bind(); common(p, v); sheets(p, space, film);
    p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.picture, false, LLTexUnit::TFO_TRILINEAR);
    bindRaw(p, LLShaderMgr::DEFERRED_NOISE, s.way.name);
    const F32 pull = c.flight.on || c.broke || (c.burst > 0.f && c.burst < 1.f) ? 0.f :
        ramp(c.grow, .3f, 1.f) * (1.f - hold(c.wide.x * 3.f)) * (c.calm ? .6f : .85f + .15f * std::sin(v.time * .7f));
    p.uniform4f(U::uHow, c.edge * 1.06f, c.grow, blend(.45f, 1.25f, c.torn), c.wind.x);
    p.uniform4f(U::uTear, pull, hold(c.stopped.x), c.roll ? -c.wind.x : -2.f, 0.f);
    const F32 R = Scene::coR;
    p.uniform4f(U::uClock, c.coX, c.coY, R, 0.f);
    const Tool* hot = nullptr;
    for (const Tool& m : c.tools) if (m.lit.x > .02f && (!hot || m.lit.x > hot->lit.x)) hot = &m;
    if (hot) p.uniform4f(U::uHot, hot->seat.x, hot->y, 46.f * hot->seat.k * (.86f + .14f * hot->lit.x), hold(hot->lit.x));
    else p.uniform4f(U::uHot, 0.f, 0.f, 0.f, 0.f);
    const F32 x = c.coX - R * 2.15f, y = c.coY - R * 2.15f;
    if (c.edge > 0.f)
    {
        const F32 side = llmin(150.f, llmax(0.f, x));
        rect(p, 0.f, 70.f, side, v.H - 70.f);
        rect(p, side, v.H - 178.f, x - side, 178.f);
    }
    rect(p, llmax(0.f, x), llmax(0.f, y), v.W - llmax(0.f, x), v.H - llmax(0.f, y));
    p.unbind();
}
// Where you have been: splinters in the tear, the newest next to the clock.
void drawSplinters(const LLUIImagePtr& space)
{
    State& s = state();
    const Scene& c = s.scene;
    const View& v = s.hud;
    if (c.edge <= 0.f) return;
    LLGLSLShader& p = s.kinds[GEM];
    p.bind(); common(p, v); lookBack(p, v);
    bindArt(p, LLShaderMgr::DEFERRED_BLOOM, space);
    cut(p, U::uBetween, BETWEEN); cut(p, U::uMosaic, MOSAIC);
    std::array<int, SLOTS> order{0, 1, 2, 3, 4};
    std::sort(order.begin(), order.end(), [&c](int a, int b) { return c.splinters[size_t(a)].lit.x < c.splinters[size_t(b)].lit.x; });
    for (const int i : order)
    {
        const Splinter& g = c.splinters[size_t(i)];
        const F32 a = ramp(g.on), l = g.lit.x, w = g.w.x * (1.f + .95f * l) * blend(1.5f, 1.f, a), h = w * .60f, x = g.x.x + v.lookX * .5f, y = g.y;
        if (a <= .01f) continue;
        const int age = c.slots[size_t(i)].age;
        p.uniform4f(U::uBox, x, y, w, h);
        p.uniform4f(U::uHow, (c.calm ? 0.f : std::sin(v.time * .5f + g.seed * 2.f) * .025f) * (1.f - l), g.seed + age * 1.7f, l, a);
        p.uniform4f(U::uGem, g.flash, 520.f / llmax(1.f, w) * v.W / 1598.f, F32(age), 0.f);
        rect(p, x - w * .62f - 34.f, y - h * .62f - 34.f, w * 1.24f + 68.f, h * 1.24f + 68.f);
    }
    p.unbind();
}
void drawSlit(const View& v, const Lent::Slit& o, F32 left, F32 top, F32 wide, F32 tall)
{
    State& s = state();
    LLGLSLShader& p = s.kinds[SLIT];
    p.bind(); common(p, v); sheets(p, s.spaceArt.get(), s.filmArt.get());
    p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.picture, false, LLTexUnit::TFO_TRILINEAR);
    p.uniform4f(U::uBox, left, top, wide, tall);
    p.uniform4f(U::uHow, o.open, o.torn, o.kick, o.seed);
    p.uniform4f(U::uLag, o.lagX, o.lagY, o.shiftX, o.shiftY);
    p.uniform4f(U::uCut, o.nx, o.ny, o.d, o.side);
    p.uniform4f(U::uTint, o.alpha, o.world, 0.f, 0.f);
    const F32 e = o.torn + 14.f;
    rect(p, o.shiftX + left - e + llmin(0.f, o.lagX), o.shiftY + top - e + llmin(0.f, o.lagY), wide + 2.f * e + std::abs(o.lagX), tall + 2.f * e + std::abs(o.lagY));
    p.unbind();
}
// Torn film hangs from three corners of a window and comes after when it is dragged.
void drawStrands(const View& v, const Lent::Slit& o, F32 left, F32 top, F32 wide, F32 tall)
{
    State& s = state();
    const LLUIImagePtr art = s.sheetArt.get();
    if (art.isNull() || wide < 60.f || tall < 50.f) return;
    struct Strand { F32 x, y, length, turn, late; int which; };
    const Strand strands[3] = {{4.f, tall - 16.f, 150.f, 2.52f, .55f, 4}, {wide - 4.f, tall - 22.f, 176.f, .52f, .8f, int(o.seed * 3.f) % 2 ? 0 : 3}, {wide - 10.f, 12.f, 118.f, -.62f, .4f, 1}};
    LLGLSLShader& p = s.kinds[RIBBON];
    p.bind(); common(p, v); bindArt(p, LLShaderMgr::DEFERRED_DIFFUSE, art);
    const F32 pulled = llmin(1.f, std::hypot(o.lagX, o.lagY) / 90.f), way = std::atan2(o.lagY, o.lagX), size = ramp(llmin(wide, tall), 90.f, 300.f) * .4f + .6f;
    for (int i = 0; i < 3; ++i)
    {
        const Strand& a = strands[i];
        F32 turn = a.turn + (s.scene.calm ? 0.f : std::sin(v.time * .8f + i * 2.3f + o.seed) * .10f);
        turn += std::remainder(way - turn, 2.f * F_PI) * pulled * .8f;
        ribbon(p, v, a.which, o.seed + i * 1.7f, left + a.x + o.lagX * a.late, top + a.y + o.lagY * a.late, turn,
               a.length * size * (.92f + .16f * std::sin(o.seed * 3.1f + i)) * o.strands * (1.f + .7f * pulled + .2f * o.kick), ramp(o.strands, 0.f, .4f) * o.alpha, false, 1.f + 1.5f * pulled);
    }
    p.unbind();
}
// The same for a window, while the interface is being drawn.
bool windowSlit(const Lent::Slit& o)
{
    State& s = state();
    if (s.made != KINDS || !s.have || !s.picture.isComplete() || gPipeline.mScreenTriangleVB.isNull()) return false;
    gGL.flush();
    LLVertexBuffer::unbind();
    GLint port[4] = {};
    glGetIntegerv(GL_VIEWPORT, port);
    const LLRect world = gViewerWindow->getWorldViewRectRaw();
    // In a picture of its own the window lies elsewhere.
    glViewport(world.mLeft - AeloAppearance::captureOffsetX, world.mBottom - AeloAppearance::captureOffsetY, world.getWidth(), world.getHeight());
    {
        LLGLEnable blend(GL_BLEND);
        premultiplied();
        // Its lengths are the interface's own. Only the numbers count from the bottom there.
        const F32 k = s.scene.k, H = s.scene.H;
        Lent::Slit q = o;
        q.lagX /= k; q.lagY /= -k; q.shiftX /= k; q.shiftY /= -k; q.ny = -o.ny; q.d = (o.d - o.ny * H) / k; q.torn = o.torn;
        const F32 left = o.left / k, top = (H - o.bottom - o.height) / k;
        if (o.strands > .01f) drawStrands(s.hud, q, left, top, o.width / k, o.height / k);
        drawSlit(s.hud, q, left, top, o.width / k, o.height / k);
    }
    glViewport(port[0], port[1], port[2], port[3]);
    LLVertexBuffer::unbind();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if (LLGLSLShader* ui = &gUIProgram; ui->isComplete()) ui->bind();
    return true;
}

// ---------------------------------------------------------------- you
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

// ---------------------------------------------------------------- the whole pass
bool draw(LLRenderTarget& source, LLRenderTarget& target)
{
    State& s = state();
    Scene& c = s.scene;
    const LLUIImagePtr space = s.spaceArt.get(), art = s.sheetArt.get(), film = s.filmArt.get();
    if (space.isNull() || art.isNull() || film.isNull() || !c.ready() || !prepareTargets(source.getWidth(), source.getHeight())) return false;

    const auto& scale = LLUI::getScaleFactor();
    const LLRect world = gViewerWindow->getWorldViewRectRaw();
    const F32 left = F32(world.mLeft) / scale.mV[VX], top = c.H - F32(world.mTop) / scale.mV[VY], width = llmax(1.f, F32(world.getWidth()) / scale.mV[VX]),
        height = llmax(1.f, F32(world.getHeight()) / scale.mV[VY]), pixels = F32(source.getHeight()) / height;
    const F32 time = c.calm ? 2.f : std::fmod(c.time, 7200.f);
    const auto view = [&](F32 unit, F32 W, F32 H, F32 x, F32 y)
    {
        const F32 look = c.fit / unit;
        return View{left / unit, top / unit, width / unit, height / unit, W, H, 1.f / (unit * pixels), time, x, y, c.lookX * look, c.lookY * look, unit};
    };
    s.screen = view(c.fit, c.sw, c.sh, c.sx, c.sy);
    s.hud = view(c.k, c.dw, c.dh, c.hx, c.hy);
    s.fall = c.calm ? .2f : time * .035f + c.Z * .30f + c.wind.x * .02f;
    s.fall -= std::floor(s.fall);
    Places::shares(width / height, s.shares);

    // Where you are in the picture.
    const glm::mat4 project = lens() * glm::make_mat4((const F32*)LLViewerCamera::instance().getModelview().mMatrix), back = glm::inverse(project);
    const Body body = bodyNow();
    const LLVector3 eye = LLViewerCamera::getInstance()->getOrigin(), look = LLViewerCamera::getInstance()->getAtAxis();
    s.here = false;
    if (body.size > 0.f)
    {
        const auto onto = [&](F32 up) { return project * glm::vec4(body.feet.mV[0], body.feet.mV[1], body.feet.mV[2] + up, 1.f); };
        const glm::vec4 foot = onto(0.f), crown = onto(1.95f * body.size);
        if (foot.w > .05f && crown.w > .05f)
        {
            const F32 x = s.screen.left + (foot.x / foot.w * .5f + .5f) * s.screen.width, y = s.screen.top + (.5f - foot.y / foot.w * .5f) * s.screen.height;
            s.tall = llclamp(std::abs(crown.y / crown.w - foot.y / foot.w) * .5f * s.screen.height, 10.f, 4.f * s.screen.height);
            s.hereX = x; s.hereY = y - .54f * s.tall;
            s.here = true;
        }
    }
    // Time stands still, so the picture does. Once you look elsewhere it has to go on.
    const bool moved = dist_vec(eye, s.eye) > .004f || (look * s.look) < .999998f;
    s.eye = eye; s.look = look;
    s.still = moved ? 0.f : s.still + s.looked;
    const bool held = s.have && c.holds() && (c.flight.on || s.still > .30f);

    gGL.flush();
    LLVertexBuffer::unbind();
    LLGLDepthTest noDepth(GL_FALSE, GL_FALSE);
    LLGLDisable noCull(GL_CULL_FACE), noScissor(GL_SCISSOR_TEST), noStencil(GL_STENCIL_TEST);
    gGL.setColorMask(true, true);
    Places::work();

    if (!held)
    {
        LLGLDisable noBlend(GL_BLEND);
        {
            LLGLSLShader& p = s.kinds[COPY];
            s.picture.bindTarget();
            p.bind(); common(p, s.screen);
            p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source, false, LLTexUnit::TFO_POINT);
            p.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &source, false, LLTexUnit::TFO_POINT);
            p.uniform4f(U::uHow, 0.f, 0.f, 0.f, 0.f);
            triangle();
            p.unbind();
            s.picture.flush();
        }
        LLGLSLShader& p = s.kinds[DEPTH];
        s.distance.bindTarget();
        p.bind(); common(p, s.screen);
        p.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gPipeline.mRT->deferredScreen, true, LLTexUnit::TFO_POINT);
        p.uniformMatrix4fv(U::uBack, 1, GL_FALSE, glm::value_ptr(back));
        p.uniform4f(U::uEye, eye.mV[0], eye.mV[1], eye.mV[2], body.size > 0.f ? llclamp(dist_vec(eye, body.feet + LLVector3(0.f, 0.f, body.size)), .8f, 60.f) : 4.f);
        p.uniform4f(U::uFeet, body.feet.mV[0], body.feet.mV[1], body.feet.mV[2], body.size);
        triangle();
        p.unbind();
        s.distance.flush();
        s.have = true;
    }
    // What you see now is kept.
    if (S32 where[4]; s.have && Places::wanted(where))
    {
        LLGLDisable noBlend(GL_BLEND);
        LLGLSLShader& p = s.kinds[KEEP];
        Places::sheet().bindTarget();
        glViewport(where[0], where[1], where[2], where[3]);
        p.bind(); common(p, s.screen);
        p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.picture, false, LLTexUnit::TFO_TRILINEAR);
        p.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &s.distance, false, LLTexUnit::TFO_TRILINEAR);
        triangle();
        p.unbind();
        Places::sheet().flush();
        Places::drawn();
        Places::shares(width / height, s.shares);
    }

    if (c.newGlass) { std::vector<float> all = c.corners; s.cornerCount = S32(all.size() / 8); s.mesh.rows(all); c.newGlass = false; }
    if (c.newWay) { s.way.put(c.way.data(), c.wayW, c.wayH, true); c.newWay = false; }
    const bool loose = c.loose();
    if (loose) s.table.put(c.table.data(), S32(c.shards.size()), 4);
    liveAll(pixels, space);

    // All the small things, in the order in which they are drawn.
    s.swarm.clear();
    size_t part[7] = {};
    part[0] = s.swarm.cut(); addPassing();
    part[1] = s.swarm.cut(); addHanging();
    part[2] = s.swarm.cut(); addBlow();
    part[3] = s.swarm.cut(); addDust();
    part[4] = s.swarm.cut(); addCoil();
    if (const F32 o = ramp(c.bar()); o > .01f) shade(14.f + .5f * s.plaque, 48.f, 1.25f * s.plaque, 1.9f * 62.f, .26f * o, 1.4f);
    part[5] = s.swarm.cut(); addSmall();
    part[6] = s.swarm.cut();
    if (!s.swarm.data.empty()) s.swarmTable.rows(s.swarm.data);

    target.bindTarget();
    if (c.flight.on) drawFlight(space, film);
    else
    {
        LLGLDisable noBlend(GL_BLEND);
        LLGLSLShader& p = s.kinds[COPY];
        p.bind(); common(p, s.screen);
        p.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &s.picture, false, LLTexUnit::TFO_TRILINEAR);
        p.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, &s.distance, false, LLTexUnit::TFO_TRILINEAR);
        p.uniform4f(U::uHow, hold(c.stopped.x) * (c.intro >= 1.f ? 1.f : .3f), held && !c.calm ? 1.f : 0.f, hold(c.flash), 0.f);
        triangle();
        p.unbind();
    }
    {
        LLGLEnable blend(GL_BLEND);
        premultiplied();
        if (c.flight.on)
        {
            drawPassingRibbons(art);
            drawSwarm(part[0], part[1], s.screen, space, art);
        }
        if (loose) drawPieces(space, part[1], part[2], art);
        drawSwarm(part[2], part[3], s.screen, space, art);
        drawPops(space, film);
        drawCuts(space, film);
        drawRibbons(art);
        drawTear(space, film);
        drawSwarm(part[3], part[4], s.hud, space, art);
        drawSplinters(space);
        drawSwarm(part[4], part[5], s.hud, space, art);
        if (const F32 open = c.bar(); open > 0.f)
        {
            Lent::Slit bar;
            bar.open = open; bar.torn = 15.f; bar.seed = .14f;
            drawSlit(s.hud, bar, 14.f, 11.f, s.plaque, 62.f);
        }
        drawSwarm(part[5], part[6], s.hud, space, art);
    }
    target.flush();
    LLVertexBuffer::unbind();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);

    // The living tools are shown by windows too, with soft edges.
    gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE, s.sheet.getTexture());
    gGL.getTexUnit(0)->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    Lent::living = s.sheet.getTexture();
    Lent::slit = windowSlit;
    Lent::time = time; Lent::calm = c.calm; Lent::stopped = c.stopped.to > .5f;
    Lent::drawn = LLFrameTimer::getElapsedSeconds();
    return true;
}

// ---------------------------------------------------------------- coming and going
void teleports(F64 now)
{
    State& s = state();
    Scene& c = s.scene;
    const auto way = gAgent.getTeleportState();
    const bool on = way != LLAgent::TELEPORT_NONE && way != LLAgent::TELEPORT_LOCAL;
    if (on && !s.going)
    {
        Places::leaving();
        s.going = true; s.goingAt = now;
        // Asked for by the scene itself, it has left already.
        if (!c.flight.on) c.leave();
    }
    else if (!on && s.going)
    {
        s.going = s.began = false;
        const bool there = Places::arrived();
        c.arrived(there);
        if (there) c.push();
    }
    // It asked to go, and nothing came of it.
    if (s.began && !s.going)
    {
        if (way == LLAgent::TELEPORT_LOCAL) { s.began = false; c.arrived(true); }
        else if (now - s.goingAt > 9.5) { s.began = false; c.arrived(false); }
    }
    if (c.flight.on && c.flight.leaving && !s.began && !s.going) c.arrived(false);
}
void slots()
{
    State& s = state();
    // This same place in another age, where there is nothing to go back to yet.
    static constexpr int others[SLOTS] = {2, -1, 1, -2, -3};
    for (S32 i = 0; i < SLOTS; ++i)
    {
        const Places::Moment* m = Places::slot(i);
        s.scene.slots[size_t(i)] = m ? Slot{true, 10 + m->cell} : Slot{false, others[i]};
    }
}
void hands()
{
    State& s = state();
    // Second Life's own time. It stands still when time does.
    if (s.scene.stopped.to > .5f && s.minutes != 0.f) return;
    const time_t t = time_corrected();
    if (const std::tm* now = utc_to_pacific_time(t, LLStringOps::getPacificDaylightTime()))
    {
        const F32 seconds = F32(now->tm_hour % 12) * 3600.f + F32(now->tm_min) * 60.f + F32(now->tm_sec);
        s.hours = seconds / 43200.f * TURN; s.minutes = seconds / 3600.f * TURN;
    }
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
    s.level = level; s.next = COPY; s.made = 0; s.failed = false; s.loaded = true;
    // Worn already: by the time you have logged in, they are ready.
    if (AurexaGlass::premiumStyle() == "paradox") askAside();
}

Ready ready()
{
    const State& s = state();
    return s.failed ? Ready::No : s.made == KINDS ? Ready::Yes : Ready::Waiting;
}
bool active() { return wanted() && Lent::on() && state().made == KINDS; }
bool flying() { const Scene& c = state().scene; return c.flight.on && c.flight.leaving && active(); }
bool hidesTags() { const Scene& c = state().scene; return active() && (c.broke || c.flight.on || c.stopped.x > .5f); }
bool wantsDepth()
{
    const Scene& c = state().scene;
    return wanted() && state().made == KINDS && (c.broke || c.blade || !c.cuts.empty() || (c.intro < 1.f && c.playing));
}
void plaque(F32 width, F32 purse) { state().plaque = llclamp(width, 200.f, 900.f); state().purse = llclamp(purse, 40.f, 300.f); }
Places::Going depart(S32 slot)
{
    State& s = state();
    if (s.scene.busy() || s.began || s.going) return Places::Going::Nowhere;
    const auto result = Places::go(slot);
    if (result == Places::Going::Yes)
    {
        s.began = true;
        s.goingAt = LLFrameTimer::getElapsedSeconds();
        s.scene.leave();
    }
    return result;
}
bool hand(Hand& out)
{
    const State& s = state();
    const Scene& c = s.scene;
    const F32 o = hold(c.out.x, 0.f, 1.06f);
    if (o <= .002f || c.grow < 1.f) return false;
    const OnClock from = onClock();
    const F32 e = ramp(o), up = std::sin(e * HALF), k = c.k;
    out.turn = from.turn + around(c.aim - from.turn) * e + (c.calm ? 0.f : up * 2.4f);
    out.x = blend(from.x, c.hx, e) * k;
    out.y = (blend(from.y, c.hy, e) - up * 60.f) * k;
    out.length = blend(from.length, 236.f, e) * k;
    return true;
}

void show(F32 width, F32 height, F32 scale, Input input, F32 dt)
{
    State& s = state();
    s.shown = S32(LLFrameTimer::getFrameCount());
    s.looked = dt;
    Scene& c = s.scene;
    if (width < 64.f || height < 64.f || s.made != KINDS) return;
    // Laid out anew for a new window, but not while its edge is still being pulled.
    static F32 waitW = 0.f, waitH = 0.f, waitK = 0.f;
    static F64 since = 0.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (waitW != width || waitH != height || std::abs(waitK - scale) > .004f) { waitW = width; waitH = height; waitK = scale; since = now; }
    const bool other = c.W != width || c.H != height || std::abs(c.k - scale) > .004f;
    if (!c.ready() || (other && now - since > .20 && !c.flight.on)) c.build(width, height, scale);
    slots();
    if (!c.playing) { c.calm = input.calm; c.begin(); }
    Places::tick(c.busy() || c.blade || c.broke || c.stopped.x > .01f || !c.cuts.empty() || !c.pops.empty());
    teleports(now);
    hands();
    input.here = s.here; input.hereX = s.hereX; input.hereY = s.hereY; input.tall = s.tall;
    c.step(dt, input);
}

bool render(LLRenderTarget& source, LLRenderTarget& target)
{
    State& s = state();
    if (!wanted() || !mainPass() || gPipeline.mScreenTriangleVB.isNull() || AeloPhoto::mattePass() || AeloPhoto::gradingCutout())
    {
        if (s.width && !wanted() && !gSnapshot && mainPass()) releaseTargets();
        return false;
    }
    // A picture of the world without the interface shows the world.
    if (gSnapshot)
    {
        if (LLViewerCamera::getInstance()->getZoomFactor() > 1.001f || !gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI)) return false;
    }
    else prepareShaders();
    if (s.made != KINDS) return false;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    LL_PROFILE_GPU_ZONE("Aelo Paradox");
    return draw(source, target);
}

void stop()
{
    State& s = state();
    s.shown = -100;
    if (s.scene.ready()) { s.scene.finish(); s.scene.blade = s.scene.broke = false; s.scene.cuts.clear(); s.scene.pops.clear(); s.scene.stroke.clear(); }
    s.scene.playing = false;
    s.going = s.began = false;
    s.still = 0.f;
}

void release()
{
    State& s = state();
    releaseTargets();
    s.sheet.release();
    Places::release();
    for (Numbers* n : {&s.mesh, &s.table, &s.way, &s.swarmTable}) n->drop();
    s.scene.newGlass = s.scene.newWay = s.scene.ready();
    Lent::living = 0;
    for (bool& a : Lent::alive) a = false;
}
} // namespace AeloParadox
