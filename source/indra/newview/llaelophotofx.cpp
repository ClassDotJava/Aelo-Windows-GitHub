// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelophotofx.h"

#include "llaelomonoglide.h"
#include "llaelophotostudio.h"
#include "llagent.h"
#include "llfontgl.h"
#include "llfontregistry.h"
#include "llframetimer.h"
#include "llglslshader.h"
#include "llglstates.h"
#include "llimage.h"
#include "llfilepicker.h"
#include "lldir.h"
#include "llfile.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "lljoint.h"
#include "llui.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerjointattachment.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "pipeline.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <memory>

extern bool gSnapshot;
extern bool gSnapshotNoPost;
extern bool gCubeSnapshot;

namespace AeloPhotoFX
{
namespace Looks = AeloPhotoLooks;
namespace
{
constexpr int kBones = 80, kPeople = 4, kEach = kBones / kPeople;
constexpr U32 cellW = 192, cellH = 108, cellsAcross = 8, cellsUp = 15;
static_assert(cellsAcross * cellsUp >= U32(kCells), "every small picture needs its own cell");

LLGLSLShader maskShader, blurShader, finalShader, monoShader;
bool running = false;
double frameAspect = 0.;

struct Targets
{
    LLRenderTarget mask, smooth, spread, spreadTemp, soft, wide, wideTemp, sparks, sparksMid, sparksSmall, sparksSmallTemp, glow, nothing, all, atlas, trail[2];
    int trailAt = 0;
    U32 width = 0, height = 0;
};
// Never destroyed: its GL objects must not be released after the window closes.
Targets& targets() { static auto* value = new Targets; return *value; }

struct Wanted { F64 at = -100., done = -100.; };
std::array<Wanted, kCells>& wanted() { static std::array<Wanted, kCells> all; return all; }

struct Words { LLPointer<LLViewerTexture> texture; std::string text; int ink = 0; float aspect = 1.f; };
Words& words() { static auto* value = new Words; return *value; }

// Your own files. The colour file is kept as 32 slices of 32 by 32; pictures keep their shape.
struct Files { std::array<std::string, 3> path; std::array<LLPointer<LLViewerTexture>, 3> texture; std::array<float, 3> shape{{0.f, 0.f, 0.f}}; };
Files& files() { static auto* value = new Files; return *value; }
constexpr S32 kGrid = 32;

LLPointer<LLImageRaw> readPicture(const std::string& path)
{
    LLPointer<LLImageFormatted> file = LLImageFormatted::createFromExtension(path);
    if (file.isNull() || !file->load(path)) return nullptr;
    LLPointer<LLImageRaw> raw = new LLImageRaw;
    if (!file->decode(raw, 0.f) || raw->isBufferInvalid() || raw->getWidth() < 2 || raw->getHeight() < 2 || raw->getComponents() < 3) return nullptr;
    return raw;
}
// A colour file as numbers: size, then red fastest, then green, then blue.
bool readColours(const std::string& path, S32& size, std::vector<F32>& grid)
{
    std::string lower = path;
    LLStringUtil::toLower(lower);
    if (lower.size() > 5 && lower.substr(lower.size() - 5) == ".cube")
    {
        llifstream in(path.c_str());
        if (!in.is_open()) return false;
        std::string line;
        size = 0;
        F32 low = 0.f, high = 1.f;
        while (std::getline(in, line) && grid.size() < size_t(128 * 128 * 128 * 3 + 3))
        {
            LLStringUtil::trim(line);
            if (line.empty() || line[0] == '#' || line.compare(0, 5, "TITLE") == 0) continue;
            if (line.compare(0, 11, "LUT_1D_SIZE") == 0) return false;
            if (line.compare(0, 11, "LUT_3D_SIZE") == 0) { size = std::atoi(line.c_str() + 11); continue; }
            if (line.compare(0, 10, "DOMAIN_MIN") == 0) { low = F32(std::atof(line.c_str() + 10)); continue; }
            if (line.compare(0, 10, "DOMAIN_MAX") == 0) { high = F32(std::atof(line.c_str() + 10)); continue; }
            F32 r = 0.f, g = 0.f, b = 0.f;
            if (std::sscanf(line.c_str(), "%f %f %f", &r, &g, &b) != 3) continue;
            const F32 span = llmax(high - low, .0001f);
            for (F32 v : {r, g, b}) grid.push_back(llclamp((v - low) / span, 0.f, 1.f));
        }
        return size >= 2 && size <= 128 && grid.size() == size_t(size) * size_t(size) * size_t(size) * 3;
    }
    // A strip picture: slices side by side, as wide as tall times tall. Its top row is green 0.
    LLPointer<LLImageRaw> raw = readPicture(path);
    if (raw.isNull()) return false;
    size = raw->getHeight();
    if (size < 2 || size > 128 || raw->getWidth() != size * size) return false;
    const S32 comps = raw->getComponents();
    const U8* data = raw->getData();
    grid.resize(size_t(size) * size_t(size) * size_t(size) * 3);
    for (S32 b = 0; b < size; ++b) for (S32 g = 0; g < size; ++g) for (S32 r = 0; r < size; ++r)
    {
        const U8* px = data + (size_t(size - 1 - g) * size_t(raw->getWidth()) + size_t(b * size + r)) * size_t(comps);
        F32* to = &grid[(size_t(b) * size_t(size) * size_t(size) + size_t(g) * size_t(size) + size_t(r)) * 3];
        for (S32 k = 0; k < 3; ++k) to[k] = px[k] / 255.f;
    }
    return true;
}
// Any colour file, redrawn as 32 slices side by side; its first row is the brightest green, as pictures load.
LLPointer<LLImageRaw> colourStrip(S32 size, const std::vector<F32>& grid)
{
    LLPointer<LLImageRaw> raw = new LLImageRaw(kGrid * kGrid, kGrid, 3);
    if (raw->isBufferInvalid()) return nullptr;
    const auto at = [&](S32 r, S32 g, S32 b, S32 k) { return grid[(size_t(b) * size_t(size) * size_t(size) + size_t(g) * size_t(size) + size_t(r)) * 3 + size_t(k)]; };
    U8* out = raw->getData();
    for (S32 b = 0; b < kGrid; ++b) for (S32 g = 0; g < kGrid; ++g) for (S32 r = 0; r < kGrid; ++r)
    {
        const F32 fr = F32(r) / (kGrid - 1) * (size - 1), fg = F32(g) / (kGrid - 1) * (size - 1), fb = F32(b) / (kGrid - 1) * (size - 1);
        const S32 r0 = llmin(S32(fr), size - 2), g0 = llmin(S32(fg), size - 2), b0 = llmin(S32(fb), size - 2);
        const F32 tr = fr - r0, tg = fg - g0, tb = fb - b0;
        U8* px = out + (size_t(kGrid - 1 - g) * size_t(kGrid * kGrid) + size_t(b * kGrid + r)) * 3;
        for (S32 k = 0; k < 3; ++k)
        {
            const auto line = [&](S32 gg, S32 bb) { return at(r0, gg, bb, k) * (1.f - tr) + at(r0 + 1, gg, bb, k) * tr; };
            const auto face = [&](S32 bb) { return line(g0, bb) * (1.f - tg) + line(g0 + 1, bb) * tg; };
            px[k] = U8(llclamp(S32(std::lround((face(b0) * (1.f - tb) + face(b0 + 1) * tb) * 255.f)), 0, 255));
        }
    }
    return raw;
}
bool loadFile(int which, const std::string& path)
{
    auto& f = files();
    LLPointer<LLImageRaw> raw;
    float shape = 1.f;
    if (which == int(File::Colour))
    {
        S32 size = 0;
        std::vector<F32> grid;
        if (readColours(path, size, grid)) raw = colourStrip(size, grid);
    }
    else if ((raw = readPicture(path)).notNull())
    {
        shape = F32(raw->getWidth()) / F32(raw->getHeight());
        raw->biasedScaleToPowerOfTwo(2048);
        if (raw->isBufferInvalid()) raw = nullptr;
    }
    if (raw.isNull()) return false;
    LLPointer<LLViewerTexture> texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
    if (texture.isNull()) return false;
    texture->setAddressMode(LLTexUnit::TAM_CLAMP);
    texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
    f.path[size_t(which)] = path;
    f.texture[size_t(which)] = texture;
    f.shape[size_t(which)] = shape;
    return true;
}
bool fileReady(int which) { const auto& t = files().texture[size_t(which)]; return t.notNull() && t->hasGLTexture(); }

struct Bone { LLVector4 a, b; };
struct People
{
    U32 frame = 0; bool valid = false;
    std::vector<Bone> bones; std::array<F32, kPeople> floors{}; std::vector<int> owner;
    LLVector3 chest; float floor = 0.f; bool someone = false;
};
People& people() { static People all; return all; }
LLVector3 toward(1.f, 0.f, 0.f);                 // from the person to the camera, level
LLVector3 anchor; bool anchored = false;         // the lamps' own, smoother, middle

std::vector<Looks::Look> mine;

LLSD numbers(const float* v, size_t n) { LLSD out = LLSD::emptyArray(); for (size_t i = 0; i < n; ++i) out.append(LLSD::Real(v[i])); return out; }
void numbers(const LLSD& in, float* v, size_t n) { if (in.isArray() && size_t(in.size()) == n) for (size_t i = 0; i < n; ++i) v[i] = float(in[LLSD::Integer(i)].asReal()); }

bool create(LLGLSLShader& shader, const char* name, const char* fragment, int level)
{
    shader.unload();
    shader.mName = name;
    shader.mShaderFiles = {{"deferred/postDeferredNoTCV.glsl", GL_VERTEX_SHADER}, {fragment, GL_FRAGMENT_SHADER}};
    shader.clearPermutations();
    shader.mShaderLevel = level;
    if (shader.createShader()) return true;
    shader.unload();
    return false;
}

void wash(LLRenderTarget& target, float value)
{
    target.bindTarget(); glClearColor(value, value, value, value); target.clear(GL_COLOR_BUFFER_BIT); target.flush(); glClearColor(0.f, 0.f, 0.f, 0.f);
}
bool fit(LLRenderTarget& target, U32 width, U32 height, U32 format = GL_RGBA, bool clear = false)
{
    if (target.isComplete() && target.getWidth() == width && target.getHeight() == height) return true;
    target.release();
    if (!target.allocate(width, height, format)) return false;
    if (clear) wash(target, 0.f);
    return true;
}
bool flat(LLRenderTarget& target, float value)
{
    if (target.isComplete()) return true;
    if (!target.allocate(4, 4, GL_RGBA)) return false;
    wash(target, value);
    return true;
}
void releaseTargets()
{
    auto& t = targets();
    for (auto* target : {&t.mask, &t.smooth, &t.spread, &t.spreadTemp, &t.soft, &t.wide, &t.wideTemp, &t.sparks, &t.sparksMid, &t.sparksSmall,
        &t.sparksSmallTemp, &t.glow, &t.nothing, &t.all, &t.atlas, &t.trail[0], &t.trail[1]}) target->release();
    for (auto& cell : wanted()) cell = Wanted();
}
void triangle() { gPipeline.mScreenTriangleVB->setBuffer(); gPipeline.mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3); }

// Who is in the picture: the heads in focus, else you.
void gather()
{
    auto& p = people();
    const U32 now = LLFrameTimer::getFrameCount();
    if (p.valid && p.frame == now) return;
    p = People(); p.frame = now; p.valid = true;
    std::vector<LLVOAvatar*> chosen;
    AeloPhoto::peopleInFocus(chosen);
    if (chosen.empty() && isAgentAvatarValid()) chosen.push_back(gAgentAvatarp);
    if (chosen.size() > size_t(kPeople)) chosen.resize(size_t(kPeople));
    const float margin = .7f + .6f * llclamp(state().room, 0.f, 1.f);
    const auto at = [](LLVOAvatar* avatar, const std::string& name, LLVector3& out)
    {
        auto* joint = avatar->getJoint(name);
        if (!joint) return false;
        out = joint->getWorldPosition();
        return out.isFinite();
    };
    LLVector3 chests; S32 counted = 0;
    for (size_t who = 0; who < chosen.size(); ++who)
    {
        auto* avatar = chosen[who];
        LLVector3 pelvis, chest, neck, head;
        if (!at(avatar, "mPelvis", pelvis) || !at(avatar, "mChest", chest) || !at(avatar, "mNeck", neck) || !at(avatar, "mHead", head)) continue;
        const float size = llclamp(avatar->mBodySize.mV[VZ] / 1.9f, .25f, 4.f), r = size * margin;
        std::vector<Bone> own;
        const auto bone = [&](const LLVector3& a, const LLVector3& b, float ra, float rb)
        { own.push_back({LLVector4(a, ra * r), LLVector4(b, rb * r)}); };
        bone(pelvis, chest, .27f, .28f);
        bone(chest, neck, .28f, .24f);
        LLVector3 up = head - neck; if (up.normalize() < .001f) up.set(0.f, 0.f, 1.f);
        bone(head - up * .02f * size, head + up * .16f * size, .22f, .23f); // room for hair
        float lowest = pelvis.mV[VZ] - .4f * size;
        std::array<LLVector3, 2> shoulders, knees; bool arms = true, legs = true;
        for (int side = 0; side < 2; ++side)
        {
            const std::string end = side ? "Right" : "Left";
            LLVector3 a, b, c, d;
            if (at(avatar, "mShoulder" + end, a) && at(avatar, "mElbow" + end, b) && at(avatar, "mWrist" + end, c))
            {
                shoulders[size_t(side)] = a;
                bone(a, b, .16f, .13f); bone(b, c, .13f, .11f);
                if (at(avatar, "mHandMiddle3" + end, d)) bone(c, d, .11f, .09f);
            }
            else arms = false;
            if (at(avatar, "mHip" + end, a) && at(avatar, "mKnee" + end, b) && at(avatar, "mAnkle" + end, c))
            {
                knees[size_t(side)] = b;
                bone(a, b, .20f, .16f); bone(b, c, .16f, .13f);
                lowest = llmin(lowest, c.mV[VZ] - .06f * size);
                if (at(avatar, "mToe" + end, d)) { bone(c, d, .13f, .11f); lowest = llmin(lowest, d.mV[VZ] - .03f * size); }
            }
            else legs = false;
        }
        if (arms) bone(shoulders[0], shoulders[1], .17f, .17f);
        if (legs) bone(pelvis, (knees[0] + knees[1]) * .5f, .28f, .27f); // skirts and long coats
        // Hats, bags and wings that are not part of the body's own mesh.
        std::vector<std::pair<float, LLVector3>> worn;
        for (const auto& [id, point] : avatar->mAttachmentPoints)
        {
            if (!point || point->getIsHUDAttachment()) continue;
            for (const auto& object : point->mAttachedObjects)
            {
                if (object.isNull() || object->isDead() || object->isRiggedMesh()) continue;
                const float reach = object->getScale().length() * .5f;
                const LLVector3 centre = object->getRenderPosition();
                if (reach > .12f * size && reach < 2.f * size && centre.isFinite()) worn.emplace_back(reach, centre);
            }
        }
        std::sort(worn.begin(), worn.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        for (const auto& [reach, centre] : worn)
        {
            if (own.size() >= size_t(kEach)) break;
            own.push_back({LLVector4(centre, reach), LLVector4(centre, reach)});
        }
        if (own.size() > size_t(kEach)) own.erase(own.begin() + kEach, own.end());
        for (const auto& b : own) { p.bones.push_back(b); p.owner.push_back(int(who)); }
        p.floors[who] = lowest;
        if (!p.someone) p.floor = lowest;
        p.someone = true;
        chests += chest; ++counted;
    }
    if (counted) p.chest = chests / F32(counted);
    else
    {
        // Nobody here: whatever the camera is focused on stays sharp.
        LLVector3d focus;
        const auto* camera = LLViewerCamera::getInstance();
        p.chest = AeloPhoto::focusTarget(focus) ? gAgent.getPosAgentFromGlobal(focus) : camera->getOrigin() + camera->getAtAxis() * 3.f;
        p.floor = p.chest.mV[VZ] - 1.2f;
        p.floors[0] = p.chest.mV[VZ] - 1000.f;
        p.bones.push_back({LLVector4(p.chest, .9f), LLVector4(p.chest, .9f)}); p.owner.push_back(0);
    }
    // The lamps follow the person, without copying every small sway.
    if (!anchored || (anchor - p.chest).length() > 4.f) { anchor = p.chest; anchored = true; }
    else if (!gSnapshot) anchor = lerp(anchor, p.chest, llclamp(gFrameIntervalSeconds.value() * 5.f, 0.f, 1.f));
}

// The lens the picture was really drawn through. The camera's own copy stops at the
// draw distance, which is not where the picture's depth stops: read with it, everyone
// stands a little too close and slips out of their own outline. A big photo's pieces
// each have their own lens too.
glm::mat4 lens()
{
    const glm::mat4 drawn = get_current_projection();
    if (std::abs(drawn[2][3] + 1.f) < .001f && drawn[1][1] > 0.f && std::isfinite(drawn[2][2])) return drawn;
    return glm::make_mat4((const F32*)LLViewerCamera::instance().getProjection().mMatrix);
}
glm::mat4 projection()
{
    return lens() * glm::make_mat4((const F32*)LLViewerCamera::instance().getModelview().mMatrix);
}

struct Need { bool people = false, spread = false, soft = false, wide = false, glow = false, trail = false; };
void need(Need& n, const Looks::Look& look)
{
    const auto on = [&look](int i) { return look.fx[size_t(i)] > 0.f; };
    n.soft |= on(Looks::Blur) || on(Looks::Miniature);
    n.glow |= on(Looks::Streaks) || on(Looks::Stars) || on(Looks::Glow) || on(Looks::HeartLights);
    n.wide |= n.glow || on(Looks::Miniature) || on(Looks::Mist) || on(Looks::Glass);
    n.spread |= on(Looks::Neon) || on(Looks::Aura) || on(Looks::Hologram) || on(Looks::Sticker) || on(Looks::Flames) || on(Looks::Crackle) || on(Looks::Ghost);
    n.wide |= on(Looks::Double) || on(Looks::Underwater) || on(Looks::Sketch) || on(Looks::Dream) || on(Looks::Watercolour) || on(Looks::Clarity) || on(Looks::Dehaze);
    n.glow |= on(Looks::HexLights) || on(Looks::StarLights);
    n.wide |= n.glow;
    n.people |= on(Looks::Behind);
    for (const int i : {Looks::Gold, Looks::Glitter, Looks::Double, Looks::Dissolve, Looks::Rain, Looks::Bolt, Looks::Rays, Looks::Fireworks, Looks::Confetti,
        Looks::Hearts, Looks::Leaves, Looks::Bubbles, Looks::Aurora, Looks::Galaxy, Looks::Triptych, Looks::Anime, Looks::Thermal, Looks::Blueprint}) n.people |= on(i);
    n.people |= n.soft || n.glow || n.spread || on(Looks::OnlyYou) || on(Looks::Echo) || on(Looks::Sky) || on(Looks::Glass) || on(Looks::Petals) ||
        on(Looks::Fog) || on(Looks::Comic) || on(Looks::Zoom) || on(Looks::Spotlight) || on(Looks::Snow) || on(Looks::Fireflies) || on(Looks::Sketch);
}
// What is on the picture right now.
Looks::Look shown()
{
    const auto& s = state();
    if (s.only)
    {
        Looks::Look look = s.now;
        look.fx.fill(0.f);
        look.fx[size_t(*s.only)] = Looks::effects()[size_t(*s.only)].start;
        return look;
    }
    if (s.peek) return *s.peek;
    Looks::Look look = s.now;
    for (size_t i = 0; i < look.fx.size(); ++i) if (s.hidden[i]) look.fx[i] = 0.f;
    return look;
}
bool wordsOn() { return state().ink > 0 && words().texture.notNull() && words().texture->hasGLTexture(); }

void job(int kind, LLRenderTarget& out, LLRenderTarget* a, LLRenderTarget* b, LLRenderTarget* c, LLRenderTarget* m, float x, float y, float z)
{
    auto& t = targets();
    out.bindTarget();
    blurShader.bind();
    blurShader.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, a ? a : &t.nothing);
    blurShader.bindTexture(LLShaderMgr::DEFERRED_BLOOM, b ? b : &t.nothing);
    blurShader.bindTexture(LLShaderMgr::DEFERRED_EMISSIVE, c ? c : &t.nothing);
    blurShader.bindTexture(LLShaderMgr::DEFERRED_LIGHT, m ? m : &t.nothing);
    static const LLStaticHashedString which("aeloPhotoJob"), step("aeloPhotoStep");
    blurShader.uniform1i(which, kind);
    blurShader.uniform4f(step, x, y, z, F32(t.width) / F32(llmax(1u, t.height)));
    triangle();
    blurShader.unbind();
    out.flush();
}

bool helpers(LLRenderTarget& source, const Need& n)
{
    auto& t = targets();
    const U32 w = t.width = source.getWidth(), h = t.height = source.getHeight();
    if (!w || !h || !flat(t.nothing, 0.f)) return false;
    const float ratio = F32(w) / F32(h);
    const auto sized = [w, h](LLRenderTarget& target, U32 share, U32 most, U32 format = GL_RGBA)
    {
        const U32 tw = llclamp(w / share, 16u, most), th = llmax(16u, U32(U64(tw) * h / w));
        return fit(target, tw, th, format);
    };
    if (n.people)
    {
        gather();
        const auto& p = people();
        if (!fit(t.mask, w, h) || !fit(t.smooth, w, h)) return false;
        const glm::mat4 glass = lens(), project = projection(), back = glm::inverse(project);
        const glm::vec2 widen(std::abs(glass[0][0]) * .5f, std::abs(glass[1][1]) * .5f);
        std::array<F32, kBones * 4> a{}, b{}, f{};
        const int count = llmin(int(p.bones.size()), kBones);
        glm::vec2 low(1.f), high(0.f);
        bool everywhere = false;
        for (int i = 0; i < count; ++i)
        {
            const auto& bone = p.bones[size_t(i)];
            for (int k = 0; k < 4; ++k) { a[size_t(i * 4 + k)] = bone.a.mV[k]; b[size_t(i * 4 + k)] = bone.b.mV[k]; }
            f[size_t(i * 4)] = p.floors[size_t(p.owner[size_t(i)])];
            for (const auto& end : {bone.a, bone.b})
            {
                const glm::vec4 clip = project * glm::vec4(end.mV[0], end.mV[1], end.mV[2], 1.f);
                if (clip.w < end.mV[3] * 1.5f + .05f) { everywhere = true; continue; }
                const glm::vec2 centre(clip.x / clip.w * .5f + .5f, clip.y / clip.w * .5f + .5f);
                const glm::vec2 reach = widen * (end.mV[3] * 1.3f / (clip.w - end.mV[3]));
                low = glm::min(low, centre - reach); high = glm::max(high, centre + reach);
            }
        }
        if (everywhere) { low = glm::vec2(0.f); high = glm::vec2(1.f); }
        t.mask.bindTarget();
        maskShader.bind();
        maskShader.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gPipeline.mRT->deferredScreen, true, LLTexUnit::TFO_POINT);
        static const LLStaticHashedString unproject("aeloPhotoUnproject"), bones("aeloPhotoBones"), boneA("aeloPhotoBoneA"), boneB("aeloPhotoBoneB"), floors("aeloPhotoFloor"), bounds("aeloPhotoBounds");
        maskShader.uniformMatrix4fv(unproject, 1, GL_FALSE, glm::value_ptr(back));
        maskShader.uniform1i(bones, count);
        maskShader.uniform4fv(boneA, kBones, a.data());
        maskShader.uniform4fv(boneB, kBones, b.data());
        maskShader.uniform4fv(floors, kBones, f.data());
        maskShader.uniform4f(bounds, low.x, low.y, high.x, high.y);
        triangle();
        maskShader.unbind();
        t.mask.flush();
        job(3, t.smooth, &t.mask, nullptr, nullptr, nullptr, 1.f / F32(w), 1.f / F32(h), 0.f);
    }
    LLRenderTarget* mask = n.people ? &t.smooth : &t.nothing;
    const auto blur = [ratio](LLRenderTarget& from, LLRenderTarget& between, LLRenderTarget& to, float reach)
    {
        job(2, between, &from, nullptr, nullptr, nullptr, reach / ratio, 0.f, 0.f);
        job(2, to, &between, nullptr, nullptr, nullptr, 0.f, reach, 0.f);
    };
    if (n.spread)
    {
        if (!sized(t.spread, 4, 640) || !sized(t.spreadTemp, 4, 640)) return false;
        blur(*mask, t.spreadTemp, t.spread, 1.2f / 180.f);
    }
    if (n.wide)
    {
        if (!sized(t.wide, 4, 640, GL_RGBA16F) || !sized(t.wideTemp, 4, 640, GL_RGBA16F)) return false;
        blur(source, t.wideTemp, t.wide, 1.3f / 180.f);
    }
    if (n.soft)
    {
        if (!sized(t.soft, 2, 1280, GL_RGBA16F)) return false;
        const auto look = shown();
        const float amount = llmax(look.fx[Looks::Blur], look.fx[Looks::Miniature] * .7f);
        job(0, t.soft, &source, nullptr, nullptr, mask, 0.f, 0.f, amount > 0.f ? .006f + .030f * amount : .028f);
    }
    if (n.glow)
    {
        if (!sized(t.sparks, 2, 1280) || !sized(t.sparksMid, 4, 640, GL_RGBA16F) || !sized(t.sparksSmall, 8, 320, GL_RGBA16F) ||
            !sized(t.sparksSmallTemp, 8, 320, GL_RGBA16F) || !sized(t.glow, 2, 1280)) return false;
        job(1, t.sparks, &source, nullptr, &t.wide, mask, 1.f / F32(t.sparks.getWidth()), 1.f / F32(t.sparks.getHeight()), 0.f);
        blur(t.sparks, t.wideTemp, t.sparksMid, 1.f / 180.f);
        blur(t.sparksMid, t.sparksSmallTemp, t.sparksSmall, 1.2f / 90.f);
        job(5, t.glow, &t.sparks, &t.sparksMid, &t.sparksSmall, nullptr, 0.f, 0.f, 0.f);
    }
    // A photo keeps the trail as it was on screen.
    if (n.trail && !gSnapshot)
    {
        auto& from = t.trail[t.trailAt];
        auto& to = t.trail[1 - t.trailAt];
        const U32 tw = llclamp(w / 2, 16u, 1280u), th = llmax(16u, U32(U64(tw) * h / w));
        if (!fit(from, tw, th, GL_RGBA16F, true) || !fit(to, tw, th, GL_RGBA16F, true)) return false;
        job(4, to, &source, &from, nullptr, mask, 0.f, 0.f, llclamp(gFrameIntervalSeconds.value(), 0.f, .1f) / 1.15f);
        t.trailAt = 1 - t.trailAt;
    }
    return true;
}

struct Compose { bool cut = false, words = true, trail = false, small = false; int pattern = 0; float split = 0.f; LLVector2 origin, size; };
void compose(LLRenderTarget& source, const Looks::Look& look, const Need& n, const Compose& c)
{
    auto& t = targets();
    const float ratio = F32(source.getWidth()) / F32(llmax(1u, source.getHeight()));
    finalShader.bind();
    finalShader.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source);
    finalShader.bindTexture(LLShaderMgr::DEFERRED_SPECULAR, n.soft ? &t.soft : &source);
    finalShader.bindTexture(LLShaderMgr::DEFERRED_EMISSIVE, n.wide ? &t.wide : &source);
    finalShader.bindTexture(LLShaderMgr::DEFERRED_BLOOM, n.glow ? &t.glow : &t.nothing);
    finalShader.bindTexture(LLShaderMgr::DEFERRED_NOISE, n.glow ? &t.sparks : &t.nothing);
    finalShader.bindTexture(LLShaderMgr::DEFERRED_LIGHT, c.cut ? &t.all : n.people ? &t.smooth : &t.nothing);
    finalShader.bindTexture(LLShaderMgr::DEFERRED_PROJECTION, n.spread ? &t.spread : &t.nothing);
    auto& trail = t.trail[t.trailAt];
    const bool trailing = c.trail && trail.isComplete();
    finalShader.bindTexture(LLShaderMgr::BUMP_MAP, trailing ? &trail : &t.nothing);
    const bool written = c.words && wordsOn();
    if (written) finalShader.bindTexture(LLShaderMgr::DIFFUSE_MAP, words().texture.get());
    else finalShader.bindTexture(LLShaderMgr::DIFFUSE_MAP, &t.nothing);
    if (!c.cut) finalShader.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gPipeline.mRT->deferredScreen, true, LLTexUnit::TFO_POINT);
    else finalShader.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &t.nothing);
    // Your own files, or nothing.
    for (const auto& [unit, which] : {std::pair{S32(LLShaderMgr::ALTERNATE_DIFFUSE_MAP), 0}, std::pair{S32(LLShaderMgr::SPECULAR_MAP), 1}, std::pair{S32(LLShaderMgr::EMISSIVE_MAP), 2}})
    {
        if (fileReady(which)) finalShader.bindTexture(unit, files().texture[size_t(which)].get());
        else finalShader.bindTexture(unit, &t.nothing);
    }
    static const LLStaticHashedString yours("aeloPhotoFiles");
    finalShader.uniform4f(yours, fileReady(0) ? F32(kGrid) : 0.f, fileReady(1) ? files().shape[1] : 0.f, fileReady(2) ? files().shape[2] : 0.f, 0.f);

    static const LLStaticHashedString fx("aeloPhotoFx"), time("aeloPhotoTime"), size("aeloPhotoSize"), frame("aeloPhotoFrame"), grade("aeloPhotoGrade"),
        lo("aeloPhotoLo"), hi("aeloPhotoHi"), pattern("aeloPhotoPattern"), centre("aeloPhotoCentre"), across("aeloPhotoAcross"), upward("aeloPhotoUp"),
        unproject("aeloPhotoUnproject"), wordsAt("aeloPhotoWords");
    std::array<F32, Looks::kEffects> amounts = look.fx;
    // The size of the circles carries the amount; only the first touch fades in.
    amounts[Looks::Blur] = llclamp(amounts[Looks::Blur] * 5.f, 0.f, 1.f);
    if (c.cut) for (const int i : {Looks::Blur, Looks::Miniature, Looks::Fringe, Looks::Streaks, Looks::Prism, Looks::Stars, Looks::Glow, Looks::Mist, Looks::Leak, Looks::Dust,
        Looks::Corners, Looks::OnlyYou, Looks::Neon, Looks::Echo, Looks::Sky, Looks::Glass, Looks::Petals, Looks::Fog, Looks::Glitch,
        Looks::Fisheye, Looks::Kaleido, Looks::Zoom, Looks::Aura, Looks::Sticker, Looks::Spotlight, Looks::Snow, Looks::Fireflies, Looks::Underwater,
        Looks::Panes, Looks::Flames, Looks::Crackle, Looks::Double, Looks::Dissolve, Looks::Rain, Looks::Bolt, Looks::Rays, Looks::Fireworks, Looks::Confetti,
        Looks::Hearts, Looks::Leaves, Looks::Bubbles, Looks::Aurora, Looks::Galaxy, Looks::Mirror, Looks::Dream, Looks::Heat, Looks::HeartLights, Looks::Triptych,
        Looks::Watercolour, Looks::Bricks, Looks::Typed, Looks::Shading, Looks::HexLights, Looks::StarLights, Looks::Behind, Looks::OnTop}) amounts[size_t(i)] = 0.f;
    finalShader.uniform1fv(fx, Looks::kEffects, amounts.data());
    {
        // Each effect's own sliders, and the colour picked for it (as light, like the picture).
        static const LLStaticHashedString tuned("aeloPhotoTune"), toned("aeloPhotoTone");
        std::array<F32, Looks::kEffects * 4> knobs, tones;
        for (size_t i = 0; i < size_t(Looks::kEffects); ++i)
        {
            const auto& one = state().tune[i];
            const bool own = one.tone < 0;
            for (size_t k = 0; k < 4; ++k) knobs[i * 4 + k] = one.knob[k];
            for (size_t k = 0; k < 3; ++k)
            {
                const F32 v = own ? 1.f : F32((one.tone >> (16 - 8 * int(k))) & 255) / 255.f;
                tones[i * 4 + k] = v * v;
            }
            tones[i * 4 + 3] = own ? 0.f : 1.f;
        }
        finalShader.uniform4fv(tuned, Looks::kEffects, knobs.data());
        finalShader.uniform4fv(toned, Looks::kEffects, tones.data());
    }
    finalShader.uniform4f(time, F32(std::fmod(LLFrameTimer::getElapsedSeconds().value(), 600.)), ratio, trailing ? 1.f : 0.f, c.cut ? 1.f : 0.f);
    finalShader.uniform4f(size, c.size.mV[0], c.size.mV[1], c.origin.mV[0], c.origin.mV[1]);
    LLVector4 kept(0.f, 0.f, 1.f, 1.f);
    if (frameAspect > 0. && !c.small)
    {
        const float part = F32(frameAspect) / ratio;
        if (part < .995f) kept.set(.5f - part * .5f, 0.f, part, 1.f);
        else if (part > 1.005f) kept.set(0.f, .5f - .5f / part, 1.f, 1.f / part);
    }
    finalShader.uniform4fv(frame, 1, kept.mV);
    finalShader.uniform4f(grade, look.grade[0], look.grade[1], look.grade[2], look.grade[3]);
    finalShader.uniform4f(lo, look.lo[0], look.lo[1], look.lo[2], look.grade[4]);
    finalShader.uniform4f(hi, look.hi[0], look.hi[1], look.hi[2], look.graded() ? 1.f : 0.f);
    finalShader.uniform4f(pattern, c.cut ? 0.f : F32(c.pattern), state().patternPower, c.split, written ? 1.f : 0.f);
    if (written)
    {
        // As big as fits its share of the picture, in the words' own shape.
        const float shape = ratio * kept.mV[2] / kept.mV[3], scale = .35f + .65f * llclamp(state().wordsSize, 0.f, 1.f);
        float ww = .96f * scale, wh = ww * shape / llmax(words().aspect, .05f);
        if (wh > .9f * scale) { wh = .9f * scale; ww = wh * words().aspect / shape; }
        const float y = llclamp(state().wordsHeight, 0.f, 1.f);
        finalShader.uniform4f(wordsAt, .5f - ww * .5f, y - wh * .5f, ww, wh);
        // Their colour: picked on the wheel, or cream when solid and white as an outline.
        static const LLStaticHashedString wordsTone("aeloPhotoInk");
        const int rgb = state().wordsRGB >= 0 ? state().wordsRGB : state().ink == 2 ? 0xFFFFFF : 0xFFE9D8;
        const auto part = [rgb](int shift) { const F32 v = F32((rgb >> shift) & 255) / 255.f; return v * v; };
        finalShader.uniform3f(wordsTone, part(16), part(8), part(0));
    }
    const auto& p = people();
    const LLVector3 right = (-toward) % LLVector3::z_axis;
    LLVector3 light = toward - right * .9f + LLVector3::z_axis * .9f;
    light.normalize();
    LLVector3 a = light % LLVector3::z_axis;
    a.normalize();
    LLVector3 u = a % light;
    u.normalize();
    finalShader.uniform4f(centre, p.chest.mV[0], p.chest.mV[1], p.chest.mV[2], p.floor);
    finalShader.uniform3fv(across, 1, a.mV);
    finalShader.uniform3fv(upward, 1, u.mV);
    const glm::mat4 through = projection(), back = glm::inverse(through);
    finalShader.uniformMatrix4fv(unproject, 1, GL_FALSE, glm::value_ptr(back));
    // Where the person is in the picture, for what gathers round them.
    static const LLStaticHashedString here("aeloPhotoAt");
    const glm::vec4 clip = through * glm::vec4(p.chest.mV[0], p.chest.mV[1], p.chest.mV[2], 1.f);
    const bool inView = n.people && clip.w > .05f && std::isfinite(clip.x) && std::isfinite(clip.y);
    finalShader.uniform4f(here, inView ? llclamp(clip.x / clip.w * .5f + .5f, -.5f, 1.5f) : .5f,
        inView ? llclamp(clip.y / clip.w * .5f + .5f, -.5f, 1.5f) : .5f, inView ? 1.f : 0.f, 0.f);
    triangle();
    finalShader.unbind();
}

struct DrawState
{
    LLGLDepthTest depth{GL_FALSE, GL_FALSE};
    LLGLDisable blend{GL_BLEND}, cull{GL_CULL_FACE}, scissor{GL_SCISSOR_TEST};
    DrawState() { gGL.flush(); gGL.setColorMask(true, true); }
};
int nextThumb(F64 now)
{
    int best = -1; F64 oldest = now - .35;
    auto& all = wanted();
    for (int i = 0; i < kCells; ++i) if (now - all[size_t(i)].at < .25 && all[size_t(i)].done < oldest) { oldest = all[size_t(i)].done; best = i; }
    return best;
}
bool usable()
{
    return running && ready() && gPipeline.mScreenTriangleVB.notNull() && !gCubeSnapshot && !gSnapshotNoPost && AeloPhoto::cameraMode() && !AeloPhoto::mattePass();
}

// A world-only lens, using the existing post-process buffers. Photo Studio,
// avatar cutouts, reflection probes and offscreen previews own their looks.
bool monoLens(AeloMono::Glide::Grade& grade)
{
    return AeloMono::Glide::grade(grade) && monoShader.isComplete() &&
           gPipeline.mScreenTriangleVB.notNull() && gPipeline.mRT == &gPipeline.mMainRT &&
           !gCubeSnapshot && !gSnapshotNoPost && !LLPipeline::sReflectionRender &&
           !LLPipeline::sShadowRender && !LLPipeline::sImpostorRender && !LLPipeline::sRenderingHUDs &&
           LLViewerCamera::sCurCameraID == LLViewerCamera::CAMERA_WORLD &&
           !gPipeline.mHeroProbeManager.isMirrorPass() &&
           !AeloPhoto::cameraMode() && !AeloPhoto::mattePass() &&
           !AeloPhoto::isolatingSubjects() && !AeloPhoto::gradingCutout();
}

bool renderMono(LLRenderTarget& source, LLRenderTarget& target)
{
    AeloMono::Glide::Grade grade;
    if (!monoLens(grade)) return false;
    const auto projection = lens();
    const auto& camera = LLViewerCamera::instance();
    const F32 zoom = llmax(1.f,camera.getZoomFactor());
    const S32 tile = zoom > 1.f ? camera.getZoomSubRegion() : 0;
    const S32 across = llceil(zoom);
    // Vignette is in full-image coordinates. A tile has no neighbouring
    // pixels outside its edges, so never blur across a snapshot seam.
    if (zoom > 1.f || !std::isfinite(projection[3][2]) ||
        !std::isfinite(projection[2][2]) || std::abs(projection[3][2]) < .00001f) grade.blur = 0.f;

    LL_PROFILE_GPU_ZONE("MONO lens");
    DrawState draw;
    target.bindTarget();
    monoShader.bind();
    monoShader.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &source);
    monoShader.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gPipeline.mRT->deferredScreen, true, LLTexUnit::TFO_POINT);
    static const LLStaticHashedString colour("monoGrade"), optics("monoLens"), frame("monoTile");
    monoShader.uniform4f(colour,grade.exposure,grade.saturation,grade.warmth,grade.vignette);
    monoShader.uniform4f(optics,grade.blur,grade.focus,projection[2][2],projection[3][2]);
    monoShader.uniform3f(frame,F32(tile%across),F32(tile/across),1.f/zoom);
    triangle();
    monoShader.unbind();
    target.flush();
    return true;
}
LLVector3 lampRight() { return (-toward) % LLVector3::z_axis; }
void saveMine()
{
    LLSD out = LLSD::emptyArray();
    for (const auto& look : mine) out.append(Looks::encode(look));
    gSavedPerAccountSettings.setLLSD("AeloPhotoLooks", out);
}
}

State& state() { static State value; return value; }
bool open() { return running; }
bool ready() { return maskShader.isComplete() && blurShader.isComplete() && finalShader.isComplete(); }

void loadShaders(int level)
{
    releaseTargets();
    words() = Words();
    if (!create(monoShader, "MONO lens", "deferred/aeloMonoLensF.glsl", level))
    {
        LL_WARNS("AeloPhoto") << "MONO colour and depth effects are unavailable." << LL_ENDL;
    }
    if (!create(maskShader, "Aelo photo people", "deferred/aeloPhotoMaskF.glsl", level) || !create(blurShader, "Aelo photo helpers", "deferred/aeloPhotoBlurF.glsl", level) ||
        !create(finalShader, "Aelo photo effects", "deferred/aeloPhotoFXF.glsl", level))
    {
        LL_WARNS("AeloPhoto") << "Photo effects could not start on this graphics card. Photo mode works without them." << LL_ENDL;
        for (auto* shader : {&maskShader, &blurShader, &finalShader}) shader->unload();
    }
}

void begin()
{
    auto& s = state();
    s = State();
    mine.clear();
    const LLSD saved = gSavedPerAccountSettings.getLLSD("AeloPhotoFXState"), own = gSavedPerAccountSettings.getLLSD("AeloPhotoLooks");
    if (own.isArray()) for (auto it = own.beginArray(); it != own.endArray() && mine.size() < Looks::kMine; ++it)
    {
        Looks::Look look;
        if (Looks::decode(it->asString(), look)) mine.push_back(look);
    }
    if (saved.isMap())
    {
        Looks::Look look;
        if (Looks::decode(saved["look"].asString(), look)) s.now = look;
        s.chosen = llclamp(int(saved["chosen"].asInteger()), 0, int(looks().size()) - 1);
        if (const LLSD list = saved["lamps"]; list.isArray()) for (size_t i = 0; i < llmin(size_t(list.size()), s.lamps.size()); ++i)
        {
            const LLSD one = list[LLSD::Integer(i)];
            auto& lamp = s.lamps[i];
            lamp.on = one["on"].asBoolean();
            numbers(one["at"], lamp.at.data(), 3);
            numbers(one["tone"], lamp.tone.data(), 3);
            lamp.power = float(one["power"].asReal());
            lamp = Looks::bounded(lamp);
        }
        s.pattern = llclamp(int(saved["pattern"].asInteger()), 0, int(Looks::patterns().size()) - 1);
        const auto share = [&saved](const char* key, float& out) { if (saved.has(key)) out = Looks::bounded(float(saved[key].asReal()), 0.f, 1.f, out); };
        share("pattern_power", s.patternPower);
        share("words_size", s.wordsSize);
        share("words_height", s.wordsHeight);
        share("room", s.room);
        s.words = saved["words"].asString().substr(0, 64);
        s.ink = llclamp(int(saved["ink"].asInteger()), 0, 2);
        s.frame = llclamp(int(saved["frame"].asInteger()), 0, int(RPPhotoCard::kFrames) - 1);
        s.caption = saved["caption"].asString().substr(0, 64);
        s.frameInk = llclamp(int(saved["frame_ink"].asInteger()), 0, int(RPPhotoCard::inks.size()) - 1);
        s.framePaper = llclamp(int(saved["frame_paper"].asInteger()), 0, int(RPPhotoCard::papers.size()) - 1);
        // Colours picked on the wheel, and each effect's own sliders.
        const auto wheel = [&saved](const char* key) { const int v = saved.has(key) ? int(saved[key].asInteger()) : -1; return v < 0 || v > 0xFFFFFF ? -1 : v; };
        s.frameInkRGB = wheel("frame_ink_rgb");
        s.framePaperRGB = wheel("frame_paper_rgb");
        s.wordsRGB = wheel("words_rgb");
        if (const LLSD tuned = saved["tune"]; tuned.isMap()) for (size_t i = 0; i < s.tune.size(); ++i)
        {
            const char* id = Looks::effects()[i].id;
            if (!tuned.has(id)) continue;
            Looks::Tune one;
            numbers(tuned[id]["knobs"], one.knob.data(), one.knob.size());
            one.tone = tuned[id].has("tone") ? int(tuned[id]["tone"].asInteger()) : -1;
            s.tune[i] = Looks::bounded(one);
        }
        if (const LLSD list = saved["files"]; list.isArray())
            for (int i = 0; i < 3 && i < int(list.size()); ++i)
            {
                const std::string path = list[i].asString();
                if (!path.empty() && files().path[size_t(i)] != path && LLFile::isfile(path)) loadFile(i, path);
            }
    }
    running = true;
    lampsHere();
}
void save()
{
    const auto& s = state();
    LLSD out = LLSD::emptyMap();
    out["look"] = Looks::encode(s.now);
    out["chosen"] = s.chosen;
    for (const auto& lamp : s.lamps)
    {
        LLSD one = LLSD::emptyMap();
        one["on"] = lamp.on;
        one["at"] = numbers(lamp.at.data(), 3);
        one["tone"] = numbers(lamp.tone.data(), 3);
        one["power"] = LLSD::Real(lamp.power);
        out["lamps"].append(one);
    }
    out["pattern"] = s.pattern;
    out["pattern_power"] = LLSD::Real(s.patternPower);
    out["words"] = s.words;
    out["ink"] = s.ink;
    out["words_size"] = LLSD::Real(s.wordsSize);
    out["words_height"] = LLSD::Real(s.wordsHeight);
    out["frame"] = s.frame;
    out["caption"] = s.caption;
    out["frame_ink"] = s.frameInk;
    out["frame_paper"] = s.framePaper;
    out["frame_ink_rgb"] = s.frameInkRGB;
    out["frame_paper_rgb"] = s.framePaperRGB;
    out["words_rgb"] = s.wordsRGB;
    for (size_t i = 0; i < s.tune.size(); ++i) if (!s.tune[i].plain())
    {
        LLSD one = LLSD::emptyMap();
        one["knobs"] = numbers(s.tune[i].knob.data(), s.tune[i].knob.size());
        one["tone"] = s.tune[i].tone;
        out["tune"][Looks::effects()[i].id] = one;
    }
    out["room"] = LLSD::Real(s.room);
    for (const auto& path : files().path) out["files"].append(path);
    gSavedPerAccountSettings.setLLSD("AeloPhotoFXState", out);
}
void finish()
{
    if (!running) return;
    save();
    running = false;
    releaseTargets();
    words() = Words();
    files() = Files(); // kept by name; loaded again next time
    state() = State();
}

std::vector<Looks::Look> looks()
{
    auto all = Looks::builtIn();
    all.insert(all.end(), mine.begin(), mine.end());
    return all;
}
size_t builtIns() { return Looks::builtIn().size(); }
void choose(int look)
{
    const auto all = looks();
    if (look < 0 || look >= int(all.size())) return;
    auto& s = state();
    s.now = all[size_t(look)];
    s.chosen = look;
    s.hidden.fill(false);
    s.peek.reset();
}
bool keep(const std::string& name)
{
    if (mine.size() >= Looks::kMine) return false;
    auto look = state().now;
    for (size_t i = 0; i < look.fx.size(); ++i) if (state().hidden[i]) look.fx[i] = 0.f;
    look.name = name;
    mine.push_back(Looks::bounded(look));
    saveMine();
    choose(int(looks().size()) - 1);
    return true;
}
void forget(int look)
{
    const int at = look - int(builtIns());
    if (at < 0 || at >= int(mine.size())) return;
    mine.erase(mine.begin() + at);
    saveMine();
    auto& s = state();
    s.peek.reset();
    if (s.chosen == look) s.chosen = 0; else if (s.chosen > look) --s.chosen;
    for (auto& cell : wanted()) cell.done = -100.;
}

int fileFor(int effect)
{
    return effect == Looks::Lut ? int(File::Colour) : effect == Looks::Behind ? int(File::Behind) : effect == Looks::OnTop ? int(File::OnTop) : -1;
}
bool hasFile(int effect) { const int which = fileFor(effect); return which < 0 || fileReady(which); }
std::string fileName(int effect)
{
    const int which = fileFor(effect);
    return which < 0 ? std::string() : gDirUtilp->getBaseFileName(files().path[size_t(which)]);
}
bool chooseFile(int effect)
{
    const int which = fileFor(effect);
    if (which < 0) return true;
    auto& picker = LLFilePicker::instance();
    if (!picker.getOpenFile(which == int(File::Colour) ? LLFilePicker::FFLOAD_ALL : LLFilePicker::FFLOAD_IMAGE)) return false;
    const std::string path = picker.getFirstFile();
    if (path.empty() || !loadFile(which, path)) return false;
    save();
    return true;
}

bool wantsDepth()
{
    if (!running)
    {
        AeloMono::Glide::Grade grade;
        return monoLens(grade) && grade.blur > 0.f && LLViewerCamera::instance().getZoomFactor() <= 1.f;
    }
    if (!usable()) return false;
    Need n;
    need(n, shown());
    return n.people || state().trails || state().pattern > 0 || wordsOn() || nextThumb(LLFrameTimer::getElapsedSeconds()) >= 0;
}
void setFrame(double aspect) { frameAspect = std::isfinite(aspect) && aspect > .05 && aspect < 20. ? aspect : 0.; }

bool render(LLRenderTarget& source, LLRenderTarget& target)
{
    if (!running) return renderMono(source, target);
    if (!usable()) return false;
    const auto& s = state();
    const auto look = shown();
    const bool isolated = AeloPhoto::isolatingSubjects();
    const int thumb = gSnapshot || isolated ? -1 : nextThumb(LLFrameTimer::getElapsedSeconds());
    const bool active = !look.plain() || s.pattern > 0 || s.trails || wordsOn();
    if (!active && thumb < 0) return false;

    LL_PROFILE_GPU_ZONE("aelo photo effects");
    DrawState draw;
    if (isolated) return renderCutout(source, target);
    Need n;
    need(n, look);
    n.trail = s.trails;
    n.people |= s.trails || wordsOn() || s.pattern > 0;
    Looks::Look small0;
    Compose tc;
    if (thumb >= 0)
    {
        const auto all = looks();
        small0.grade[0] = .12f;
        if (thumb < EffectCell)
        {
            if (thumb < int(all.size())) small0 = all[size_t(thumb)];
            tc.pattern = s.pattern;
        }
        else if (thumb < PatternCell) small0.fx[size_t(thumb - EffectCell)] = Looks::effects()[size_t(thumb - EffectCell)].start;
        else tc.pattern = thumb - PatternCell;
        need(n, small0);
        n.people |= tc.pattern > 0;
    }
    if (!helpers(source, n)) return false;
    if (thumb >= 0 && fit(targets().atlas, cellW * cellsAcross, cellH * cellsUp, GL_RGBA, true))
    {
        auto& atlas = targets().atlas;
        const S32 x = S32(U32(thumb) % cellsAcross * cellW), y = S32(U32(thumb) / cellsAcross * cellH);
        atlas.bindTarget();
        glViewport(x, y, cellW, cellH);
        {
            LLGLEnable clip(GL_SCISSOR_TEST);
            glScissor(x, y, cellW, cellH);
            tc.words = false; tc.small = true; tc.origin.set(F32(x), F32(y)); tc.size.set(F32(cellW), F32(cellH));
            compose(source, small0, n, tc);
        }
        atlas.flush();
        wanted()[size_t(thumb)].done = LLFrameTimer::getElapsedSeconds();
    }
    if (!active) return false;
    target.bindTarget();
    Compose c;
    c.trail = s.trails; c.pattern = s.pattern; c.size.set(F32(target.getWidth()), F32(target.getHeight()));
    c.split = gSnapshot || AeloPhoto::cleanView() ? 0.f : s.split;
    compose(source, look, n, c);
    target.flush();
    return true;
}
bool renderCutout(LLRenderTarget& source, LLRenderTarget& target)
{
    if (!running || !ready() || gPipeline.mScreenTriangleVB.isNull()) return false;
    const auto look = shown();
    if (look.plain()) return false;
    DrawState draw;
    if (!flat(targets().all, 1.f) || !flat(targets().nothing, 0.f)) return false;
    target.bindTarget();
    Compose c; c.cut = true; c.words = false; c.size.set(F32(target.getWidth()), F32(target.getHeight()));
    compose(source, look, Need(), c);
    target.flush();
    return true;
}

void lampsHere()
{
    people().valid = false;
    anchored = false;
    gather();
    LLVector3 to = LLViewerCamera::getInstance()->getOrigin() - people().chest;
    to.mV[VZ] = 0.f;
    if (to.normalize() > .01f && to.isFinite()) toward = to;
}
bool lampPoint(int lamp, LLVector3& at)
{
    if (!running || lamp < 0 || lamp > 2) return false;
    gather();
    const auto& l = state().lamps[size_t(lamp)].at;
    at = anchor + lampRight() * l[0] + LLVector3::z_axis * l[1] + toward * l[2];
    return at.isFinite();
}
void setLampPoint(int lamp, const LLVector3& at)
{
    if (!running || lamp < 0 || lamp > 2 || !at.isFinite()) return;
    gather();
    const LLVector3 d = at - anchor;
    auto& l = state().lamps[size_t(lamp)];
    l.at = {d * lampRight(), d.mV[VZ], d * toward};
    l = Looks::bounded(l);
}
int lampLights(std::array<LampLight, 3>& out)
{
    if (!running || gCubeSnapshot || LLPipeline::sReflectionRender || LLPipeline::sRenderingHUDs || !AeloPhoto::cameraMode()) return 0;
    int count = 0;
    for (int i = 0; i < 3; ++i)
    {
        const auto& lamp = state().lamps[size_t(i)];
        LLVector3 at;
        if (!lamp.on || lamp.power <= .01f || !lampPoint(i, at)) continue;
        auto& light = out[size_t(count++)];
        light.at = at;
        light.colour.set(lamp.tone[0], lamp.tone[1], lamp.tone[2]);
        light.colour *= lamp.power * 2.4f;
        light.reach = 3.2f; light.falloff = .75f;
    }
    return count;
}

void drawThumb(int cell, const LLRect& box, float radius, float alpha)
{
    if (cell < 0 || cell >= kCells || box.getWidth() < 4 || box.getHeight() < 4) return;
    auto& want = wanted()[size_t(cell)];
    want.at = LLFrameTimer::getElapsedSeconds();
    auto& atlas = targets().atlas;
    const bool have = atlas.isComplete() && want.done > 0.;
    const F32 l = F32(box.mLeft), r = F32(box.mRight), b = F32(box.mBottom), t = F32(box.mTop), w = r - l, h = t - b;
    // Fill the box with the middle of the small picture.
    F32 uw = 1.f, uh = 1.f;
    if (w * F32(cellH) > h * F32(cellW)) uh = h * F32(cellW) / (w * F32(cellH)); else uw = w * F32(cellH) / (h * F32(cellW));
    const F32 x0 = F32(U32(cell) % cellsAcross), y0 = F32(U32(cell) / cellsAcross);
    gGL.flush();
    if (have)
    {
        gGL.getTexUnit(0)->bind(&atlas);
        gGL.getTexUnit(0)->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
        gGL.color4f(1.f, 1.f, 1.f, alpha);
    }
    else
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.color4f(.16f, .17f, .22f, alpha);
    }
    const auto point = [&](F32 x, F32 y)
    {
        const F32 u = .5f + ((x - l) / w - .5f) * uw * .985f, v = .5f + ((y - b) / h - .5f) * uh * .985f;
        gGL.texCoord2f((x0 + u) / F32(cellsAcross), (y0 + v) / F32(cellsUp));
        gGL.vertex2f(x, y);
    };
    radius = llclamp(radius, 0.f, llmin(w, h) * .5f);
    std::array<std::pair<F32, F32>, 28> ring;
    for (S32 corner = 0; corner < 4; ++corner) for (S32 i = 0; i <= 6; ++i)
    {
        const F32 angle = (F32(corner) * 90.f + F32(i) * 15.f) * DEG_TO_RAD;
        ring[size_t(corner * 7 + i)] = {(corner == 0 || corner == 3 ? r - radius : l + radius) + std::cos(angle) * radius,
            (corner < 2 ? t - radius : b + radius) + std::sin(angle) * radius};
    }
    gGL.begin(LLRender::TRIANGLES);
    for (size_t i = 0; i < ring.size(); ++i)
    {
        const auto& q = ring[(i + 1) % ring.size()];
        point((l + r) * .5f, (b + t) * .5f);
        point(ring[i].first, ring[i].second);
        point(q.first, q.second);
    }
    gGL.end();
    gGL.flush();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

RPPhotoCard::Art art(const std::string& text, Face face, int pixels, bool line)
{
    RPPhotoCard::Art out;
    if (text.empty() || !gUIProgram.isComplete()) return out;
    pixels = llclamp(pixels, 12, 320);
    const bool latin = std::all_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0xC9; });
    std::unique_ptr<LLFontGL> own;
    const LLFontGL* font = nullptr;
    if (latin)
    {
        const char* file = face == Face::Hand ? "KaushanScript-Regular.ttf" : face == Face::Serif ? "DejaVuSerif.ttf" : face == Face::Mono ? "DejaVuSansMono.ttf" : "InterVariableFont.ttf";
        own = std::make_unique<LLFontGL>();
        if (own->loadFace(LLFontGL::getFontPathLocal() + file, F32(pixels) * .75f, 96.f, 96.f, face == Face::Heavy ? 900 : 700, false, 0, EFontHinting::NO_HINTING, 0)) font = own.get();
    }
    // Other alphabets use the interface's own letters, which know them all.
    if (!font) font = LLFontGL::getFontSansSerifHuge();
    if (!font) return out;
    const F32 sx = llmax(.1f, LLFontGL::sScaleX), sy = llmax(.1f, LLFontGL::sScaleY);
    const S32 pad = 8, w = llclamp(llceil(font->getWidthF32(text) * sx) + pad * 2, 1, 4096), h = llclamp(llceil(F32(font->getLineHeight()) * sy) + pad * 2, 1, 1024);
    LLRenderTarget canvas;
    if (!canvas.allocate(U32(w), U32(h), GL_RGBA)) return out;
    gGL.flush();
    auto* before = LLGLSLShader::sCurBoundShaderPtr;
    std::vector<U8> rgba(size_t(w) * size_t(h) * 4);
    {
        LLGLSUIDefault ui;
        LLGLDisable scissor(GL_SCISSOR_TEST);
        const LLCoordGL origin = LLFontGL::sCurOrigin;
        LLFontGL::sCurOrigin.set(0, 0);
        canvas.bindTarget();
        glClearColor(0.f, 0.f, 0.f, 0.f);
        canvas.clear(GL_COLOR_BUFFER_BIT);
        gUIProgram.bind();
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        gGL.matrixMode(LLRender::MM_PROJECTION);
        gGL.pushMatrix();
        gGL.loadIdentity();
        gGL.ortho(0.f, F32(w), 0.f, F32(h), -1.f, 1.f);
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.pushMatrix();
        gGL.loadIdentity();
        gGL.pushUIMatrix();
        gGL.loadUIIdentity();
        // Drawn twice. Drawing makes its own copy of each letter, and a letter
        // made in the middle of a draw lends its picture to the ones before it
        // (TEST came out as SEST). The first pass only makes them.
        for (int pass = 0; pass < 2; ++pass)
        {
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            canvas.clear(GL_COLOR_BUFFER_BIT);
            font->renderUTF8(text, 0, F32(pad) / sx, F32(pad) / sy, LLColor4::white, LLFontGL::LEFT, LLFontGL::BOTTOM, LLFontGL::NORMAL, LLFontGL::NO_SHADOW);
            gGL.flush();
        }
        GLint pack = 0;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(pack));
        gGL.popUIMatrix();
        gGL.matrixMode(LLRender::MM_PROJECTION);
        gGL.popMatrix();
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popMatrix();
        canvas.flush();
        LLFontGL::sCurOrigin = origin;
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if (before) before->bind(); else gUIProgram.bind();
    // Keep only the inked part, so every caller can place it exactly.
    S32 left = w, right = -1, low = h, high = -1;
    for (S32 y = 0; y < h; ++y) for (S32 x = 0; x < w; ++x) if (rgba[(size_t(y) * size_t(w) + size_t(x)) * 4] > 8)
    {
        left = llmin(left, x); right = llmax(right, x); low = llmin(low, y); high = llmax(high, y);
    }
    if (right < left) return out;
    // A frame's words keep the font's whole line, from the lowest tail to the tallest letter.
    if (line)
    {
        low = llclamp(pad, 0, h - 1);
        high = llclamp(pad + llceil(F32(font->getLineHeight()) * sy) - 1, low, h - 1);
    }
    out.w = right - left + 1; out.h = high - low + 1;
    out.ink.resize(size_t(out.w) * size_t(out.h));
    for (S32 y = 0; y < out.h; ++y) for (S32 x = 0; x < out.w; ++x)
        out.ink[size_t(y) * size_t(out.w) + size_t(x)] = rgba[(size_t(y + low) * size_t(w) + size_t(x + left)) * 4];
    return out;
}

void prepareWords()
{
    const auto& s = state();
    auto& kept = words();
    std::string text = s.words;
    LLStringUtil::trim(text);
    if (!running || s.ink == 0 || text.empty())
    {
        if (!kept.text.empty()) kept = Words();
        return;
    }
    if (kept.text == text && kept.ink == s.ink) return;
    kept = Words(); kept.text = text; kept.ink = s.ink;
    LLWString tall = utf8str_to_wstring(text);
    LLWStringUtil::toUpper(tall);
    // Each word on its own line; up to three lines.
    std::vector<std::string> rows(1);
    for (const char c : wstring_to_utf8str(tall))
    {
        if (c != ' ') rows.back() += c;
        else if (!rows.back().empty()) { if (rows.size() < 3) rows.emplace_back(); else rows.back() += c; }
    }
    std::vector<RPPhotoCard::Art> inks;
    S32 w = 0, h = 0;
    constexpr S32 gap = 26, border = 14;
    for (const auto& row : rows)
    {
        auto ink = art(row, Face::Heavy, 300);
        if (ink.empty()) continue;
        w = llmax(w, S32(ink.w));
        h += ink.h + (inks.empty() ? 0 : gap);
        inks.push_back(std::move(ink));
    }
    if (inks.empty()) return;
    w += border * 2; h += border * 2;
    LLPointer<LLImageRaw> raw = new LLImageRaw(U16(w), U16(h), 4);
    if (raw->isBufferInvalid()) return;
    std::vector<U8> ink(size_t(w) * size_t(h));
    S32 top = h - border;
    for (const auto& row : inks)
    {
        top -= row.h;
        const S32 left = (w - row.w) / 2;
        for (S32 y = 0; y < row.h; ++y) std::copy_n(row.ink.begin() + std::ptrdiff_t(y) * row.w, row.w, ink.begin() + std::ptrdiff_t(top + y) * w + left);
        top -= gap;
    }
    std::vector<U8> cover = ink;
    if (s.ink == 2)
    {
        // An even line around each letter: grow it, then take the letter back out.
        constexpr S32 line = 7;
        std::vector<U8> grown = ink;
        for (S32 pass = 0; pass < 2; ++pass)
        {
            std::vector<U8> to(ink.size());
            for (S32 y = 0; y < h; ++y) for (S32 x = 0; x < w; ++x)
            {
                U8 most = 0;
                for (S32 d = -line; d <= line; ++d)
                {
                    const S32 px = pass ? x : x + d, py = pass ? y + d : y;
                    if (px >= 0 && py >= 0 && px < w && py < h) most = llmax(most, grown[size_t(py) * size_t(w) + size_t(px)]);
                }
                to[size_t(y) * size_t(w) + size_t(x)] = most;
            }
            grown = std::move(to);
        }
        for (size_t i = 0; i < cover.size(); ++i) cover[i] = U8(llmax(0, S32(grown[i]) - S32(ink[i])));
    }
    const std::array<U8, 3> tone = s.ink == 2 ? std::array<U8, 3>{{255, 255, 255}} : std::array<U8, 3>{{255, 233, 216}};
    U8* out = raw->getData();
    for (size_t i = 0; i < cover.size(); ++i, out += 4) { out[0] = tone[0]; out[1] = tone[1]; out[2] = tone[2]; out[3] = cover[i]; }
    kept.aspect = F32(w) / F32(h);
    if (!raw->scale(w > 1024 ? 2048 : 1024, h > 512 ? 1024 : 512) || raw->isBufferInvalid()) return;
    kept.texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
    if (kept.texture.notNull())
    {
        kept.texture->setAddressMode(LLTexUnit::TAM_CLAMP);
        kept.texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
    }
}
}

namespace AeloPhotoBoost
{
namespace
{
struct Kept
{
    const char* key;
    LLSD value;
};
std::vector<Kept> kept;
F64 beganAt = 0.;

// Not saved: it sits above the saved value and never replaces it.
void raise(const char* key, const LLSD& value)
{
    if (auto control = gSavedSettings.getControl(key))
    {
        kept.push_back({key, control->getValue()});
        control->setValue(value, false);
    }
}
F64 now(const char* key)
{
    auto control = gSavedSettings.getControl(key);
    return control.notNull() ? control->getValue().asReal() : 0.;
}
}

bool wanted() { return gSavedSettings.getBOOL("AeloPhotoBestQuality"); }
double settle() { return wanted() ? .9 : 0.; }

void begin()
{
    if (!kept.empty() || !wanted()) return;
    beganAt = LLFrameTimer::getElapsedSeconds();
    if (now("RenderVolumeLODFactor") < 4.) raise("RenderVolumeLODFactor", LLSD(4.));
    if (now("RenderAvatarLODFactor") < 1.) raise("RenderAvatarLODFactor", LLSD(1.));
    if (now("RenderAvatarPhysicsLODFactor") < 1.) raise("RenderAvatarPhysicsLODFactor", LLSD(1.));
    if (now("RenderTreeLODFactor") < 1.) raise("RenderTreeLODFactor", LLSD(1.));
    // 0 means no limit for both of these: everyone in the picture is drawn in full.
    if (now("RenderAvatarMaxNonImpostors") != 0.) raise("RenderAvatarMaxNonImpostors", LLSD(0));
    if (now("RenderAvatarMaxComplexity") != 0.) raise("RenderAvatarMaxComplexity", LLSD(0));
    if (now("RenderShadowDetail") > 0. && now("RenderShadowResolutionScale") < 2.) raise("RenderShadowResolutionScale", LLSD(2.));
}

void end()
{
    for (auto it = kept.rbegin(); it != kept.rend(); ++it)
        if (auto control = gSavedSettings.getControl(it->key)) control->setValue(it->value, false);
    kept.clear();
}

void tick()
{
    if (!kept.empty() && LLFrameTimer::getElapsedSeconds() - beganAt > 30.) end();
}
}
