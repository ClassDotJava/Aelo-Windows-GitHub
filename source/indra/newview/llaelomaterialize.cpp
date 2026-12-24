/** Local avatar and object loading effects. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"

#include "llaelomaterialize.h"
#include "llaeloloadingring.h"
#include "llaeloappearance.h"
#include "llaeloglitchskin.h"
#include "llaelophotostudio.h"
#include "llaurexathemepalette.h"
#include "llaurexashoecontact.h"
#include "llaurexatools.h"
#include "indra_constants.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llavatarappearancedefines.h"
#include "llavatarjointmesh.h"
#include "lldrawable.h"
#include "llface.h"
#include "llfetchedgltfmaterial.h"
#include "llmaterial.h"
#include "llfloateraelorenderpreview.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llimage.h"
#include "llimagegl.h"
#include "llglslshader.h"
#include "llgltfmaterial.h"
#include "lljoint.h"
#include "llmatrix4a.h"
#include "llmodel.h"
#include "llpolymesh.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "llskinningutil.h"
#include "llspatialpartition.h"
#include "lltextureentry.h"
#include "llthread.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerjointattachment.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "llviewertextureanim.h"
#include "llviewertexturelist.h"
#include "llviewerwindow.h"
#include "llvoavatar.h"
#include "llvoavatarself.h"
#include "llvolume.h"
#include "llvovolume.h"
#include "pipeline.h"
#include "v4coloru.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <vector>
#include <glm/gtc/type_ptr.hpp>

extern bool gSnapshot;
extern bool gCubeSnapshot;

namespace AeloMaterialize
{
namespace
{
constexpr int MAX_INSTANCES = 48; // matches materializeV.glsl
constexpr int MAX_SHELLS = 6;
constexpr float PAD_DISTANCE = 36.f;
constexpr float SHELL_DISTANCE = 20.f;
constexpr double REVEAL_TIME = 1.; // the upward dissolve and the pad's ring of light
constexpr double SEEN_WINDOW = .18;

LLGLSLShader program;
LLGLSLShader dissolve;
LLRenderTarget history;

// Limit both the number of draws and the amount of the view they can cover.
// Slot zero is reserved for the wearer, even during a busy region arrival.
constexpr int MAX_ARRIVALS = 24;
constexpr double WORLD_SECONDS = .72;
constexpr double WEAR_SECONDS = .84;
struct Arrival
{
    LLVector3 centre, halfSize;
    LLQuaternion rotation;
    double start = -1.;
    float priority = 0.f;
    bool firstTexture = false;
};
std::array<Arrival, MAX_ARRIVALS> arrivals;

// Watch only the first usable colour image. IDs let the renderer reclaim an
// object or texture at any time, even if the download stalls or fails.
struct PendingSurface
{
    LLUUID object, texture;
    S32 face = 0;
    double expires = -1.;
};
constexpr int MAX_WATCHES = 6; // Worn items only. World links track their own colours.
std::array<PendingSurface, MAX_WATCHES> surfaces;
struct HistoryState
{
    LLRect view;
    glm::mat4 viewProjection{1.f};
    LLVector3 origin;
    LLUUID region;
    double time = -1.;
    double retry = 0.;
    bool rust = false;
    bool waitingForRust = false;
};
HistoryState last;

bool worldEnabled()
{
    static LLCachedControl<bool> value(gSavedSettings, "AeloDissolveWorld");
    return value();
}
bool wearEnabled()
{
    static LLCachedControl<bool> value(gSavedSettings, "AeloDissolveAppearance");
    return value();
}

// Compare in the picker's 8-bit sRGB space. Picking the original green or
// resetting it restores the hand-shaded palette. W is a flag, never opacity.
LLColor4 materializeTint()
{
    static LLCachedControl<LLColor4> value(gSavedSettings, "AeloMaterializeColor");
    static const LLColor4U original = LLColor4(gSavedSettings.getControl("AeloMaterializeColor")->getDefault());
    LLColor4 color = value();
    color.mV[VALPHA] = 1.f;
    color.clamp();
    const LLColor4U selected = color;
    color.mV[VALPHA] = selected == original ? 0.f : 1.f;
    return color;
}

void bindMaterializeTint()
{
    const auto tint = linearColor4(materializeTint());
    program.uniform4fv(LLStaticHashedString("materialize_tint"), 1, tint.mV);
}

struct Seen
{
    LLUUID id;
    double at = 0.;
};

// Quantize a surface in its own frame. Camera motion only changes projection
// and draw order. No mesh or joint pointers survive the sampling pass.
constexpr int CELLS_PER_DRAW = 112; // materialize_cells in materializeV.glsl
constexpr int MAX_CELLS = 36 * CELLS_PER_DRAW;
struct Shell
{
    LLUUID id;
    std::vector<LLVector4> cells; // centre in local metres and a stable seed
    F32 pitch = 0.f;
    double sampled = -1.;
    double seen = -1.;
    bool active = false;
};

std::array<Shell, MAX_SHELLS> shells;

struct Instance
{
    LLVector4 originHeight;
    LLVector4 controls;
    float distanceSquared = 0.f;
    LLVOAvatar* subject = nullptr; // only used inside draw()
    Shell* shell = nullptr;
    F32 cosine = 1.f, sine = 0.f;
};

// One scratch mask shared by the sequential main-thread sampling passes.
std::bitset<128 * 128 * 128> voxelMask;

struct VoxelGrid
{
    Shell& shell;
    const LLVector3 anchor;
    const F32 cosine, sine;
    const std::size_t limit;
    int visits = 0;

    // [-64,64) cells on each axis. One scratch mask for all subjects.
    std::bitset<128 * 128 * 128>& occupied;
    bool full() const { return visits >= 90000 || shell.cells.size() >= limit; }

    LLVector3 local(const LLVector3& position) const
    {
        const LLVector3 d = position - anchor;
        return LLVector3(cosine * d.mV[VX] + sine * d.mV[VY],
                        -sine * d.mV[VX] + cosine * d.mV[VY], d.mV[VZ]) * (1.f / shell.pitch);
    }

    void insert(const LLVector3& cell)
    {
        if (full()) return;
        ++visits;
        // Check every coordinate before conversion, including non-finite data.
        int coord[3];
        for (int axis = 0; axis < 3; ++axis)
        {
            const F32 q = cell.mV[axis] + 64.5f;
            if (!(q >= 0.f && q < 128.f)) return;
            coord[axis] = static_cast<int>(q);
        }
        const U32 key = U32(coord[0] | (coord[1] << 7) | (coord[2] << 14));
        if (occupied[key]) return;
        occupied.set(key);
        const U32 seed = (key * 2654435761u) >> 16;
        shell.cells.emplace_back(F32(coord[0] - 64) * shell.pitch,
                                 F32(coord[1] - 64) * shell.pitch,
                                 F32(coord[2] - 64) * shell.pitch, F32(seed) / 65535.f);
    }

    void point(const LLVector3& position) { insert(local(position)); }

    void triangle(const LLVector3& a, const LLVector3& b, const LLVector3& c)
    {
        const LLVector3 start = local(a);
        const LLVector3 end = local(b);
        const LLVector3 tip = local(c);
        const LLVector3 ab = end - start;
        const LLVector3 ac = tip - start;
        const F32 span = llmax(ab.lengthSquared(), llmax(ac.lengthSquared(), (end - tip).lengthSquared()));
        if (!std::isfinite(span)) return;

        // Dense, rigged meshes usually fit in one cell. Cover the interiors
        // of larger triangles as well, e.g. skirts and planar accessories.
        if (span <= 1.f)
        {
            insert(start);
            insert(end);
            insert(tip);
            return;
        }
        const int steps = int(llmin(36.f, std::ceil(std::sqrt(span) * 1.25f)));
        const F32 step = 1.f / F32(steps);
        for (int i = 0; i <= steps && !full(); ++i)
        {
            const LLVector3 row = start + ab * (step * F32(i));
            for (int j = 0; j <= steps - i && !full(); ++j)
                insert(row + ac * (step * F32(j)));
        }
    }
};

#include "llaelomaterializebody.inc"
#include "llaelomaterializeattachments.inc"

void sampleShell(Instance& instance, double now)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_AVATAR;
    LLVOAvatar& avatar = *instance.subject;
    auto& shell = *instance.shell;
    const auto& origin = instance.originHeight;
    const bool nearView = instance.distanceSquared < 100.f;
    const std::size_t limit = nearView ? MAX_CELLS : MAX_CELLS / 2;
    shell.cells.clear();
    shell.cells.reserve(limit);
    shell.pitch = origin.mV[VW] / (nearView ? 44.f : 30.f);
    shell.sampled = now;

    voxelMask.reset();
    VoxelGrid grid{shell, LLVector3(origin.mV), instance.cosine, instance.sine, limit, 0, voxelMask};
    const bool hidden = sampleBody(avatar, grid);
    const std::size_t bodyCells = shell.cells.size();
    sampleAttachments(avatar, grid);
    // Before the first skin or mesh, trace the actual posed collision
    // volumes. Never fill deliberately invisible body sections back in.
    if (!hidden && bodyCells < 32 && !spansBody(shell, origin.mV[VW]))
        sampleCollisionVolumes(avatar, grid);
    if (!avatar.isFullyLoaded() && !spansBody(shell, origin.mV[VW]))
        shell.cells.clear();
}

// Keep the expensive work bounded on arrival in a crowd. Reuse the local
// shell between pose samples, following position and rotation every frame.
void prepareShells(Instance* subjects, int count, double now)
{
    for (auto& slot : shells) slot.active = false;
    for (int i = 0; i < count; ++i)
    {
        auto& item = subjects[i];
        if (!item.subject) continue;
        for (auto& shell : shells)
        {
            if (shell.id != item.subject->getID()) continue;
            item.shell = &shell;
            shell.seen = now;
            shell.active = true;
            break;
        }
    }
    Instance* next = nullptr;
    double priority = 0.;
    for (int i = count - 1; i >= 0; --i)
    {
        auto& item = subjects[i];
        if (!item.subject) continue;
        if (!item.shell)
        {
            auto oldest = std::min_element(shells.begin(), shells.end(),
                [](const Shell& a, const Shell& b) { return a.active != b.active ? !a.active : a.seen < b.seen; });
            item.shell = &*oldest;
            oldest->cells.clear();
            oldest->id = item.subject->getID();
            oldest->sampled = -1.;
            oldest->seen = now;
            oldest->active = true;
        }
        const double age = now - item.shell->sampled;
        if (age > .50 || age < 0.) item.shell->cells.clear();
        const bool self = item.subject->isSelf();
        const double interval = self ? .060 : (item.distanceSquared < 100.f ? .095 : .16);
        const double score = item.shell->sampled < 0. ? (self ? 200. : 100.) : age / interval;
        if (score >= 1. && score > priority)
        {
            next = &item;
            priority = score;
        }
    }
    static U32 sampledFrame = ~U32(0);
    if (next && sampledFrame != gFrameCount)
    {
        sampleShell(*next, now);
        sampledFrame = gFrameCount;
    }
}

void drawShell(const Instance& item, const LLVector3& view, const LLQuaternion* rotation = nullptr)
{
    const auto& shell = *item.shell;
    // Sort translucent cubes back to front in bins one cell deep. Never
    // write loading geometry into the world's depth buffer. Sort along
    // the same local-to-camera axis used by the vertex shader.
    const LLVector3 axis = rotation ? view * ~(*rotation) :
        LLVector3(item.cosine * view.mV[VX] + item.sine * view.mV[VY],
                 -item.sine * view.mV[VX] + item.cosine * view.mV[VY], view.mV[VZ]);
    std::array<int, 256> heads;
    heads.fill(-1);
    std::array<int, MAX_CELLS> links;
    for (int i = 0; i < int(shell.cells.size()); ++i)
    {
        const F32 depth = LLVector3(shell.cells[i].mV) * axis / shell.pitch;
        const int bin = llclamp(128 + int(depth), 0, 255);
        links[i] = heads[bin];
        heads[bin] = i;
    }
    program.uniform4fv(LLStaticHashedString("materialize_origin"), 1, item.originHeight.mV);
    program.uniform4fv(LLStaticHashedString("materialize_state"), 1, item.controls.mV);
    program.uniform4f(LLStaticHashedString("materialize_grid"), shell.pitch, item.cosine, item.sine, rotation ? 1.f : 0.f);
    if (rotation) program.uniform4fv(LLStaticHashedString("materialize_rotation"), 1, rotation->mQ);

    std::array<LLVector4, CELLS_PER_DRAW> batch;
    int used = 0;
    const auto flush = [&]()
    {
        static const LLStaticHashedString cellsUniform("materialize_cells");
        program.uniform4fv(cellsUniform, used, batch[0].mV);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 36, used);
        used = 0;
    };
    for (auto it = heads.rbegin(); it != heads.rend(); ++it)
    {
        for (int i = *it; i >= 0; i = links[i])
        {
            batch[used++] = shell.cells[i];
            if (used == CELLS_PER_DRAW) flush();
        }
    }
    if (used) flush();
}

std::array<Seen, MAX_SHELLS> shown;
std::array<Seen, MAX_SHELLS> reveals;

Mode mode()
{
    static LLCachedControl<S32> value(gSavedSettings, "AeloAvatarLoadingEffect");
    const auto selected = value();
    // 4 is the loading ring (llaeloloadingring.cpp), which draws avatars itself.
    // These blocks stand in for it on a computer where it can't be drawn.
    if (selected == 4) return AeloLoadingRing::active() ? Mode::Off : Mode::Materialize;
    return selected >= 0 && selected <= 3 ? static_cast<Mode>(selected) : Mode::Classic;
}

bool canDraw()
{
    if (!program.isComplete() || gUseWireframe || gCubeSnapshot || LLPipeline::sRenderingHUDs ||
        LLPipeline::sReflectionRender || LLPipeline::sImpostorRender || AeloPhoto::hideLoadingEffects())
        return false;
    static LLCachedControl<bool> capture(gSavedSettings, "AeloAvatarLoadingInSnapshots");
    const auto selected = mode();
    return (selected == Mode::Materialize || selected == Mode::Minimal) && (!gSnapshot || capture());
}

bool motion()
{
    static LLCachedControl<bool> reduced(gSavedSettings, "AurexaReducedMotion");
    return !reduced() && !AeloAppearance::tokens.reduceMotion && gFocusMgr.getAppHasFocus();
}

float animationTime()
{
    const double time = std::fmod(double(LLFrameTimer::getElapsedSeconds()), 60.);
    return float(std::floor(time * 30.) / 30.);
}

bool visible(const LLVOAvatar& avatar)
{
    auto* drawable = avatar.mDrawable.get();
    return !avatar.isDead() && !avatar.mIsDummy && !avatar.isUIAvatar() && !avatar.isControlAvatar() &&
        drawable && !drawable->isDead() && drawable->getEntry() && !drawable->isState(LLDrawable::FORCE_INVISIBLE) &&
        avatar.isVisible() && !(avatar.isSelf() && gAgentCamera.cameraMouselook());
}

float revealProgress(const LLUUID& id, double now)
{
    for (const auto& entry : reveals)
        if (entry.id == id && now >= entry.at && now - entry.at < REVEAL_TIME)
            return float((now - entry.at) / REVEAL_TIME);
    return -1.f;
}

LLVector3 feet(const LLVOAvatar& avatar)
{
    LLVector3 base = avatar.getRenderPosition();
    const float offset = avatar.getPelvisToFoot();
    base.mV[VZ] += .035f - (std::isfinite(offset) && offset > .2f ? llmin(offset, 3.f) : .9f);
    return base;
}
}

void loadShader(int level)
{
#if !LL_DARWIN
    if (!glDrawArraysInstanced) return;
#endif
    program.mName = "Aelo avatar loading overlay";
    program.mShaderFiles = {{ "interface/materializeV.glsl", GL_VERTEX_SHADER },
                            { "interface/materializeF.glsl", GL_FRAGMENT_SHADER }};
    program.mShaderLevel = level;
    if (!program.createShader()) program.unload();

    dissolve.mName = "Aelo local loading dissolve";
    dissolve.mShaderFiles = {{ "interface/dissolveV.glsl", GL_VERTEX_SHADER },
                             { "interface/dissolveF.glsl", GL_FRAGMENT_SHADER }};
    dissolve.mShaderLevel = level;
    if (!dissolve.createShader()) dissolve.unload();
    AeloLoadingRing::loadShader(level);
}

namespace
{
void beginWear(double now, bool firstTexture = false)
{
    if (!wearEnabled() || !isAgentAvatarValid() || !visible(*gAgentAvatarp) ||
        !gAgentAvatarp->isFullyLoaded() || !motion()) return;
    // Head, upper and lower bakes often finish on successive frames.
    if (now - arrivals[0].start >= WEAR_SECONDS + .12)
    {
        arrivals[0].start = now;
        arrivals[0].firstTexture = firstTexture;
    }
}

// Project the box, not the whole screen. Depth in the fragment shader clips
// these bounds to the surfaces that actually reached the camera.
bool project(const Arrival& a, const glm::mat4& matrix, LLVector4& rect)
{
    glm::vec2 lo(1.f), hi(-1.f);
    for (int i = 0; i < 8; ++i)
    {
        const LLVector3 corner((i & 1) ? a.halfSize.mV[0] : -a.halfSize.mV[0],
                               (i & 2) ? a.halfSize.mV[1] : -a.halfSize.mV[1],
                               (i & 4) ? a.halfSize.mV[2] : -a.halfSize.mV[2]);
        const LLVector3 point = a.centre + corner * a.rotation;
        const glm::vec4 clip = matrix * glm::vec4(glm::make_vec3(point.mV), 1.f);
        if (clip.w < .01f)
        {
            // Tight portrait or camera inside the bounds.
            rect = LLVector4(-1.f, -1.f, 1.f, 1.f);
            return true;
        }
        const glm::vec2 xy = glm::vec2(clip) / clip.w;
        lo = glm::min(lo, xy);
        hi = glm::max(hi, xy);
    }
    rect = LLVector4(lo.x, lo.y, hi.x, hi.y);
    return hi.x > lo.x && hi.y > lo.y;
}
}

namespace
{
// Missing diffuse pixels only need a quiet base under the 3D shell. A
// constant texel cannot stretch across a rain sheet or replicate its UVs.
LLPointer<LLViewerTexture> loadingBase, pendingBake;

bool loadingPass()
{
    return !gSnapshot && !gCubeSnapshot && !gUseWireframe && !LLPipeline::sRenderingHUDs &&
        !LLPipeline::sReflectionRender && !LLPipeline::sImpostorRender &&
        !AeloPhoto::hideLoadingEffects() && !AeloPhoto::isolatingSubjects() && !AeloPhoto::mattePass() &&
        !AeloPhoto::gradingCutout();
}

// Falling code: what baked skin shows while its picture is on the way.
// Columns of glyphs run down it and now and then it tears or breaks into
// static, in the colour chosen in Preferences (llaeloglitchskin.h). It is
// painted once, as a short loop of tiles that repeat without a seam, so
// nothing is sent to the card while a frame is being drawn. The tiles are
// let go again when nobody has needed them for a while.
constexpr S32 SPELL_FRAMES = AeloGlitchSkin::kFrames;
std::array<LLPointer<LLViewerTexture>, SPELL_FRAMES> spell;
S32 spellReady = 0;
double spellAsked = -10.;
LLColor3 spellHue;

LLColor3 glitchHue()
{
    static LLCachedControl<LLColor4> chosen(gSavedSettings, "AeloSkinGlitchColor");
    LLColor3 hue(chosen());
    AeloGlitchSkin::visible(hue.mV);
    return hue;
}

// A tile a turn, between frames, and only while somebody shows them.
void prepareSpell()
{
    const double now = LLFrameTimer::getElapsedSeconds().value();
    const LLColor3 hue = glitchHue();
    if (spellReady && (now - spellAsked > 30. || hue != spellHue || !(spell[0] && spell[0]->getTexName())))
    {
        for (auto& tile : spell) tile = nullptr;
        spellReady = 0;
    }
    spellHue = hue;
    if (spellReady >= SPELL_FRAMES || now - spellAsked > 2.) return;
    LLPointer<LLImageRaw> pixels = new LLImageRaw(AeloGlitchSkin::kSide, AeloGlitchSkin::kSide, 3);
    AeloGlitchSkin::paint(spellReady, hue.mV, pixels->getData());
    // With smaller copies of itself, so it stays calm on somebody far away.
    spell[spellReady] = LLViewerTextureManager::getLocalTexture(pixels.get(), true);
    ++spellReady;
}

// The tile for now; the quiet colour until the first one is painted.
LLViewerTexture* conjured()
{
    const double now = LLFrameTimer::getElapsedSeconds().value();
    spellAsked = now;
    if (!spellReady) return loadingBase.get();
    S32 frame = 0;
    if (motion())
    {
        frame = S32(std::fmod(now, AeloGlitchSkin::kLoop) / AeloGlitchSkin::kLoop * SPELL_FRAMES) % SPELL_FRAMES;
        if (frame >= spellReady) frame %= spellReady; // still being painted: what there is so far
    }
    auto* tile = spell[frame].get();
    return tile && tile->getTexName() ? tile : loadingBase.get();
}
}

int bakeLoadingMode()
{
    if (!wearEnabled() || !loadingPass()) return 0;
    return motion() ? 2 : 1;
}

bool waitingForBakeId(const LLViewerObject& object, const LLUUID& slot)
{
    using Dictionary = LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary;
    if (!object.isAttachment() || object.isHUDAttachment() || !Dictionary::isBakedImageId(slot)) return false;
    auto* avatar = object.getAvatar();
    if (!avatar || avatar->isDead() || avatar->isFullyLoaded() || avatar->isEditingAppearance()) return false;
    // A permanently missing asset already has an ID. Don't mask it.
    return !avatar->getBakedTexture(Dictionary::assetIdToBakedTextureIndex(slot));
}

LLViewerTexture* pendingBakeDrawTexture()
{
    return pendingBake.get();
}

#include "llaelomaterializesheets.inc"

void updateLoadingSurface()
{
    if (gGLManager.mIsDisabled || gCubeSnapshot || gSnapshot) return;
    updateLoadingSheets();
    prepareSpell();
    // Keep a single dim texel under objects and pending bakes. Only a color
    // change or lost texture needs a new upload.
    static LLColor4 lastTint;
    const auto tint = materializeTint();
    if (tint != lastTint) loadingBase = nullptr;
    if (loadingBase && loadingBase->getTexName()) return;
    lastTint = tint;
    if (!pendingBake) pendingBake = LLViewerTextureManager::getLocalTexture(false, true);
    LLPointer<LLImageRaw> pixels = new LLImageRaw(1, 1, 3);
    if (tint.mV[VALPHA] == 0.f) pixels->clear(38, 60, 55);
    else
    {
        const auto dim = [](F32 channel) { return U8(38 + ll_round(22.f * channel)); };
        pixels->clear(dim(tint.mV[VRED]), dim(tint.mV[VGREEN]), dim(tint.mV[VBLUE]));
    }
    loadingBase = LLViewerTextureManager::getLocalTexture(pixels.get(), false);
}

bool bindLoadingSurface(LLViewerTexture& image, int stage)
{
    // Called by the missing-image bind only. Preserve all real pixels,
    // including tiny cached previews, and never tint material data maps.
    if (!on_main_thread() || !loadingBase || !loadingBase->getTexName()) return false;
    // The loading ring covers skin that is on its way with glass of its own: the quiet colour lies under it.
    const bool ring = AeloLoadingRing::active();
    if (&image == pendingBake.get())
        return bakeLoadingMode() && gGL.getTexUnit(stage)->bind(ring ? loadingBase.get() : conjured());
    auto* fetched = LLViewerTextureManager::staticCastToFetchedTexture(&image);
    if (!fetched || image.getTextureListType() != TEX_LIST_STANDARD) return false;
    const auto kind = fetched->getFTType();
    if (kind != FTT_DEFAULT && kind != FTT_SERVER_BAKE && kind != FTT_HOST_BAKE) return false;
    const S32 boost = image.getBoostLevel();
    if (boost >= LLGLTexture::BOOST_HUD || boost == LLGLTexture::BOOST_SCULPTED ||
        boost == LLGLTexture::BOOST_BUMP) return false;
    const bool baked = kind != FTT_DEFAULT || boost == LLGLTexture::BOOST_AVATAR_BAKED ||
                       boost == LLGLTexture::BOOST_AVATAR_BAKED_SELF;
    const U32 channel = image.getNumFaces(LLRender::BASECOLOR_MAP) > 0 ?
                        LLRender::BASECOLOR_MAP : LLRender::DIFFUSE_MAP;
    const S32 faces = image.getNumFaces(channel);
    if (!baked && !faces) return false;
    if (image.getNumFaces(LLRender::NORMAL_MAP) || image.getNumFaces(LLRender::SPECULAR_MAP) ||
        image.getNumFaces(LLRender::GLTF_NORMAL_MAP) || image.getNumFaces(LLRender::METALLIC_ROUGHNESS_MAP) ||
        image.getNumFaces(LLRender::EMISSIVE_MAP)) return false;

    const auto* face = faces ? image.getFaceList(channel)->front() : nullptr;
    const auto* object = face ? face->getViewerObject() : nullptr;
    const bool worn = baked || (object && object->isAttachment());
    const bool primary = loadingPass() && !image.isMissingAsset();
    if (primary)
    {
        // This bind is direct evidence that a colour is needed. The regular
        // face survey can miss a newly visible object until its next pass.
        const F32 area = llmax(4096.f, image.getMaxVirtualSize());
        const auto* owner = object && object->isAttachment() ? object->getAvatar() : nullptr;
        gTextureList.noteVisibleTexture(&image, area, boost == LLGLTexture::BOOST_AVATAR_BAKED_SELF ||
                                       (owner && owner->isSelf()));
    }
    if (!primary || !(worn ? wearEnabled() : worldEnabled())) return false;
    // Baked skin gets the falling code; everything else keeps the quiet colour.
    if (baked && !ring) return gGL.getTexUnit(stage)->bind(conjured());
    return gGL.getTexUnit(stage)->bind(loadingBase.get());
}

void appearanceChanged()
{
    if (!wearEnabled() || !motion()) return;
    if (AeloRenderer::MainView::replacesWorld()) last.waitingForRust = true;
    else beginWear(LLFrameTimer::getElapsedSeconds());
}

void rustSceneReady()
{
    if (last.waitingForRust) beginWear(LLFrameTimer::getElapsedSeconds());
    last.waitingForRust = false;
}

namespace
{
LLViewerFetchedTexture* surfaceImage(const LLVOVolume& object, const LLFace& face)
{
    if (face.getTEOffset() < 0 || face.getTEOffset() >= object.getNumTEs()) return nullptr;
    const auto* entry = face.getTextureEntry();
    if (!entry || entry->hasMedia()) return nullptr;
    const bool pbr = entry->getGLTFRenderMaterial() != nullptr;
    if (!pbr && entry->getColor().mV[3] < .001f) return nullptr;
    auto* image = face.getTexture(pbr ? LLRender::BASECOLOR_MAP : LLRender::DIFFUSE_MAP);
    return LLViewerTextureManager::staticCastToFetchedTexture(image);
}

bool drawableImage(const LLViewerFetchedTexture& image)
{
    return image.hasGLTexture() && image.getDiscardLevel() >= 0 && image.getTexName() != 0;
}

LLViewerFetchedTexture* representativeColour(LLVOVolume& object, S32& index)
{
    // A single representative face per volume. Do not wait for normal maps,
    // every material on a linkset, or a specific full-resolution mip level.
    LLViewerFetchedTexture* colour = nullptr;
    float best = -1.f;
    const S32 count = llmin(8, object.mDrawable->getNumFaces());
    for (S32 i = 0; i < count && i < object.getNumTEs(); ++i)
    {
        const auto* face = object.mDrawable->getFace(i);
        if (!face || (!object.isAttachment() && skipWorldFace(object, face->getTEOffset()))) continue;
        auto* image = surfaceImage(object, *face);
        if (!image || image->isMissingAsset() || image->getID().isNull()) continue;
        const float area = face->getPixelArea();
        if (area <= best) continue;
        colour = image;
        index = i;
        best = area;
    }
    return colour;
}

#include "llaelomaterializeworld.inc"

bool waitForWearColour(LLVOVolume& object, double now)
{
    if (!object.mDrawable) return false;
    auto slot = std::find_if(surfaces.begin(), surfaces.end(),
        [now](const PendingSurface& entry) { return entry.expires <= now; });
    if (slot == surfaces.end()) return false;

    S32 index = 0;
    auto* colour = representativeColour(object, index);
    if (!colour || drawableImage(*colour)) return false;
    *slot = {object.getID(), colour->getID(), index, now + 8.};
    return true;
}

void showVolume(LLVOVolume& object, double now, bool firstTexture)
{
    const auto* root = object.getRootEdit();
    if (!root || root->isHUDAttachment()) return;
    if (root->isAttachment())
    {
        if (!wearEnabled() || !isAgentAvatarValid() || root->getAvatar() != gAgentAvatarp.get()) return;
        if (!firstTexture && waitForWearColour(object, now)) return;
        beginWear(now, firstTexture);
        return;
    }
    // First-colour notifications are exclusively for attachments. A detached
    // item must never start another effect as an ordinary world object.
    if (firstTexture || !worldEnabled() || object.isSelected() || root->isSelected() || object.isReflectionProbe()) return;
    const auto centre = object.getRenderPosition();
    const auto& scale = object.getScale();
    if (!centre.isFinite() || !scale.isFinite()) return;
    const auto& camera = LLViewerCamera::instance();
    const float distance2 = (centre - camera.getOrigin()).lengthSquared();
    const float radius2 = .25f * scale.lengthSquared();
    if (distance2 > 48.f * 48.f || distance2 < .01f ||
        (!arriving() && !camera.sphereInFrustum(centre, std::sqrt(radius2)))) return;
    // A busy frame can omit an effect, never substitute a projected rectangle.
    const float coverage = radius2 / distance2;
    if (traceCoverage(coverage)) queueWorld(object, coverage, now);
}

void checkSurfaces(double now, bool continuous)
{
    for (int i = 0; i < MAX_WATCHES; ++i)
    {
        auto& item = surfaces[i];
        if (item.expires <= now) continue;
        const double expires = item.expires;
        item.expires = -1.;
        if (!wearEnabled()) continue;
        auto* object = dynamic_cast<LLVOVolume*>(gObjectList.findObject(item.object));
        if (!object || object->isDead() || !object->mDrawable || object->mDrawable->isDead() ||
            item.face >= object->mDrawable->getNumFaces() || item.face >= object->getNumTEs()) continue;
        const auto* face = object->mDrawable->getFace(item.face);
        auto* image = face ? surfaceImage(*object, *face) : nullptr;
        if (!image || image->isMissingAsset() || image->getID() != item.texture) continue;
        if (!drawableImage(*image)) { item.expires = expires; continue; }
        // Retire the watch even when off screen. Zoom, LOD changes and
        // streaming finer mips must never replay this first-colour transition.
        if (continuous && object->mDrawable->getEntry() && object->mDrawable->isVisible() &&
            !object->mDrawable->isState(LLDrawable::FORCE_INVISIBLE))
            showVolume(*object, now, true);
    }
}
}

void releaseLoadingSurface()
{
    releaseLoadingSheets();
    loadingBase = nullptr;
    pendingBake = nullptr;
    for (auto& tile : spell) tile = nullptr;
    spellReady = 0;
    for (auto& entry : worldArrivals) entry = WorldArrival{};
}

void drawWorld()
{
    if (!worldEnabled() || !motion() || gDisconnected || !gAgent.getRegion() ||
        (gAgent.getTeleportState() != LLAgent::TELEPORT_NONE && !arriving()))
    {
        for (auto& entry : worldArrivals) entry.queued = -1.;
        return;
    }
    if (arriving() || !program.isComplete() || !loadingPass() || !gPipeline.mScreenTriangleVB ||
        gPipeline.mRT != &gPipeline.mMainRT || LLPipeline::sShadowRender ||
        gPipeline.mHeroProbeManager.isMirrorPass() || LLViewerCamera::sCurCameraID != LLViewerCamera::CAMERA_WORLD)
        return;
    const auto& camera = LLViewerCamera::instance();
    std::array<WorldDraw, WORLD_DRAWS> draws;
    const int count = prepareWorld(draws, camera, LLFrameTimer::getElapsedSeconds());
    if (!count) return;
    std::sort(draws.begin(), draws.begin() + count, [](const WorldDraw& a, const WorldDraw& b)
    {
        return a.item.distanceSquared > b.item.distanceSquared;
    });

    LL_PROFILE_GPU_ZONE("Aelo object loading shells");
    gGL.flush();
    gGL.setColorMask(true, false); // Keep the scene's glow mask intact.
    LLGLDepthTest depth(GL_TRUE, GL_FALSE, GL_LEQUAL);
    LLGLEnable blend(GL_BLEND);
    LLGLEnable cull(GL_CULL_FACE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    program.bind();
    bindMaterializeTint();
    program.uniform4f(LLStaticHashedString("materialize_motion"), animationTime(), 1.f, .125f, 0.f);
    gPipeline.mScreenTriangleVB->setBuffer();
    gGL.syncMatrices();
    for (int i = 0; i < count; ++i)
        drawShell(draws[i].item, camera.getAtAxis(), &draws[i].rotation);
    LLVertexBuffer::unbind();
    program.unbind();
}

void volumeReady(LLVOVolume& object)
{
    if (!object.awaitingFirstDisplay()) return;
    // A sculpt may still be the placeholder sphere until its map arrives.
    if (!object.isMesh() && object.isSculpted() &&
        (!object.getVolume() || object.getVolume()->getSculptLevel() < 0)) return;
    object.markDisplayed();
    if (!motion() || gSnapshot || gCubeSnapshot || AeloPhoto::hideLoadingEffects()) return;
    showVolume(object, LLFrameTimer::getElapsedSeconds(), false);
}

void releaseDissolve()
{
    history.release();
    last = {};
    arrivals.fill(Arrival{});
    surfaces.fill(PendingSurface{});
}

void dissolveFrame(bool rust, LLViewerTexture* packed, int width, int height,
                   float nearPlane, float farPlane, float unitsPerMetre)
{
    const double now = LLFrameTimer::getElapsedSeconds();
    if (!rust)
    {
        // The native pass already rendered the real geometry. Replaying an
        // image of the last frame here would put a flat grid back on top.
        if (last.rust || history.isComplete()) releaseDissolve();
        last.waitingForRust = false;
        if (!gDisconnected && gAgent.getRegion() && gAgent.getTeleportState() == LLAgent::TELEPORT_NONE)
            checkSurfaces(now, loadingPass() && motion());
        else
            surfaces.fill(PendingSurface{});
        return;
    }
    if (!dissolve.isComplete() || !gPipeline.mScreenTriangleVB || (!worldEnabled() && !wearEnabled()) ||
        !motion() || gUseWireframe || gSnapshot || gCubeSnapshot || gDisconnected || !gAgent.getRegion() ||
        AeloPhoto::hideLoadingEffects() || AeloPhoto::isolatingSubjects() || AeloPhoto::mattePass() ||
        AeloPhoto::gradingCutout() || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE ||
        LLRenderTarget::getCurrentBoundTarget() || !gViewerWindow)
    {
        if (history.isComplete() || last.time >= 0.) releaseDissolve();
        return;
    }
    const LLRect view = gViewerWindow->getWorldViewRectRaw();
    if (view.isEmpty() || now < last.retry) return;
    const auto& camera = LLViewerCamera::instance();
    // The projection used by the pipeline can have a different far clip
    // from camera.getProjection(). Depth must use the picture's exact matrix.
    const auto projection = get_current_projection();
    // Work relative to the eye so thin mesh at high altitudes retains precision.
    auto viewMatrix = get_current_modelview();
    viewMatrix[3] = glm::vec4(0.f, 0.f, 0.f, 1.f);
    const auto vp = projection * viewMatrix;
    const auto& region = gAgent.getRegion()->getRegionID();
    const LLVector3 origin = camera.getOrigin();
    const bool continuous = last.time >= 0. && last.rust == rust && region == last.region &&
        now >= last.time && now - last.time < .25 && view == last.view &&
        (origin - last.origin).lengthSquared() < .25f;
    if (!continuous || (rust && !packed &&
        ((origin - last.origin).lengthSquared() > .000004f ||
         glm::length(glm::vec3(vp[0] - last.viewProjection[0])) > .002f ||
         glm::length(glm::vec3(vp[1] - last.viewProjection[1])) > .002f ||
         glm::length(glm::vec3(vp[2] - last.viewProjection[2])) > .002f)))
        arrivals.fill(Arrival{});
    if (!last.rust) surfaces.fill(PendingSurface{});

    // One GPU-only copy of the previous world, capped at about 10 MiB.
    // It contains no UI, HUDs, name tags or credentials.
    const float scale = llmin(1.f, std::sqrt(2560000.f / (float(view.getWidth()) * view.getHeight())));
    const U32 w = U32(llmax(1, ll_round(view.getWidth() * scale)));
    const U32 h = U32(llmax(1, ll_round(view.getHeight() * scale)));
    if (!history.isComplete() || history.getWidth() != w || history.getHeight() != h)
    {
        history.release();
        if (!history.allocate(w, h, GL_RGBA8))
        {
            releaseDissolve();
            last.retry = now + 5.;
            return;
        }
    }

    std::array<LLVector4, MAX_ARRIVALS> centres, extents, rotations, rects;
    int count = 0;
    float area = 0.f;
    for (int i = 0; i < MAX_ARRIVALS; ++i)
    {
        auto& a = arrivals[i];
        if (a.start < 0.) continue;
        const double duration = i == 0 ? WEAR_SECONDS : WORLD_SECONDS;
        if (now - a.start >= duration || (i == 0 ? !wearEnabled() : !worldEnabled()))
        {
            a.start = -1.;
            continue;
        }
        if (!i)
        {
            if (!isAgentAvatarValid() || !visible(*gAgentAvatarp)) { a.start = -1.; continue; }
            const auto& avatar = *gAgentAvatarp;
            float size = avatar.mBodySize.mV[VZ];
            if (!std::isfinite(size) || size < .5f) size = 1.85f;
            size = llmin(size, 4.f);
            a.centre = feet(avatar) + LLVector3(0.f, 0.f, .51f * size);
            a.halfSize = LLVector3(.5f * size, .36f * size, .61f * size);
            a.rotation = avatar.getRenderRotation();
        }
        auto& rect = rects[count];
        auto relative = a;
        relative.centre -= origin;
        if (!project(relative, vp, rect)) continue;
        const float cost = .25f * (rect.mV[2] - rect.mV[0]) * (rect.mV[3] - rect.mV[1]);
        // A near-plane crossing or a room-sized bounding box must never
        // freeze the whole view. Keep the portrait slot for the wearer.
        if ((i && cost > .42f) || area + cost > 1.f || (rust && !packed && cost > .30f))
        {
            a.start = -1.;
            continue;
        }
        area += cost;
        centres[count] = LLVector4(relative.centre, float((now - a.start) / duration));
        const float kind = a.firstTexture ? 2.f : 1.f;
        extents[count] = LLVector4(a.halfSize, i == 0 ? -kind : kind);
        rotations[count] = LLVector4(a.rotation.mQ);
        ++count;
    }

    gGL.flush();
    LLGLDisable scissor(GL_SCISSOR_TEST);
    if (count && continuous)
    {
        LL_PROFILE_GPU_ZONE("Aelo loading dissolve");
        LLGLDepthTest depth(GL_FALSE, GL_FALSE);
        LLGLDisable cull(GL_CULL_FACE);
        LLGLEnable blend(GL_BLEND);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        dissolve.bind();
        const auto inverse = glm::inverse(vp);
        auto previous = last.viewProjection;
        const LLVector3 drift = origin - last.origin;
        previous[3] = last.viewProjection * glm::vec4(glm::make_vec3(drift.mV), 1.f);
        dissolve.uniformMatrix4fv(LLStaticHashedString("dissolve_inverse"), 1, GL_FALSE, glm::value_ptr(inverse));
        dissolve.uniformMatrix4fv(LLStaticHashedString("dissolve_previous"), 1, GL_FALSE, glm::value_ptr(previous));
        dissolve.uniform4fv(LLStaticHashedString("dissolve_centre"), count, centres[0].mV);
        dissolve.uniform4fv(LLStaticHashedString("dissolve_extent"), count, extents[0].mV);
        dissolve.uniform4fv(LLStaticHashedString("dissolve_rotation"), count, rotations[0].mV);
        dissolve.uniform4fv(LLStaticHashedString("dissolve_rect"), count, rects[0].mV);
        dissolve.uniform4f(LLStaticHashedString("dissolve_frame"), float(w), float(h),
                           float((now - last.time) / WORLD_SECONDS), float((now - last.time) / WEAR_SECONDS));
        dissolve.uniform4f(LLStaticHashedString("dissolve_rust"), nearPlane, farPlane, unitsPerMetre,
                           !rust ? 0.f : packed ? 1.f : -1.f);
        dissolve.uniform4f(LLStaticHashedString("dissolve_projection"), projection[2][2], projection[3][2],
                           float(width), float(height));
        const S32 colorUnit = dissolve.bindTexture(LLShaderMgr::DIFFUSE_MAP, &history);
        const S32 depthUnit = packed ? dissolve.bindTexture(LLShaderMgr::DEFERRED_DEPTH, packed) :
            dissolve.bindTexture(LLShaderMgr::DEFERRED_DEPTH, rust ? &history : &gPipeline.mRT->deferredScreen,
                                 !rust, LLTexUnit::TFO_POINT);
        if (colorUnit >= 0 && depthUnit >= 0)
        {
            // Rust blits in window space. Restore its viewport in history.flush().
            glViewport(view.mLeft, view.mBottom, view.getWidth(), view.getHeight());
            gPipeline.mScreenTriangleVB->setBuffer();
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, count);
            LLVertexBuffer::unbind();
        }
        if (depthUnit >= 0) gGL.getTexUnit(depthUnit)->unbind(LLTexUnit::TT_TEXTURE);
        if (colorUnit >= 0) gGL.getTexUnit(colorUnit)->unbind(LLTexUnit::TT_TEXTURE);
        dissolve.unbind();
    }
    // Feedback uses the composited result, so later arrivals never reset earlier ones.
    history.bindTarget();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glReadBuffer(GL_BACK);
    glBlitFramebuffer(view.mLeft, view.mBottom, view.mRight, view.mTop, 0, 0, w, h,
                      GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, LLRenderTarget::sCurFBO);
    history.flush();
    last.view = view;
    last.viewProjection = vp;
    last.origin = origin;
    last.time = now;
    last.region = region;
    last.rust = rust;
}

bool classicCloud()
{
    return usesClassic(mode(), program.isComplete());
}

void ready(const LLVOAvatar& avatar)
{
    if (mode() != Mode::Materialize || !motion()) return;
    const double now = LLFrameTimer::getElapsedSeconds();
    const auto seen = std::find_if(shown.begin(), shown.end(), [&](const Seen& entry)
    {
        return entry.id == avatar.getID() && now - entry.at < SEEN_WINDOW;
    });
    if (seen == shown.end()) return;
    auto oldest = std::min_element(reveals.begin(), reveals.end(), [](const Seen& a, const Seen& b)
    {
        return a.at < b.at;
    });
    *oldest = {avatar.getID(), now};
}

TagProgress tagProgress(const LLVOAvatar& avatar)
{
    if (!canDraw() || avatar.isFullyLoaded() || !visible(avatar) || avatar.isInMuteList()) return {};
    const auto* camera = LLViewerCamera::getInstance();
    const float range = mode() == Mode::Materialize ? camera->getFar() : PAD_DISTANCE;
    if ((avatar.getRenderPosition() - camera->getOrigin()).lengthSquared() > range * range)
        return {};
    const float fill = progressForStage(avatar.mLastRezzedStatus);
    const float pulse = fill == 0.f && motion() ? .5f + .5f * std::sin(animationTime() * F_PI) : .5f;
    return {fill, pulse};
}

void draw()
{
    if (!canDraw() || !gPipeline.mScreenTriangleVB || gPipeline.mRT != &gPipeline.mMainRT ||
        LLPipeline::sShadowRender || gPipeline.mHeroProbeManager.isMirrorPass() ||
        LLViewerCamera::sCurCameraID != LLViewerCamera::CAMERA_WORLD || AeloPhoto::isolatingSubjects() ||
        AeloPhoto::mattePass() || AeloPhoto::gradingCutout()) return;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_AVATAR;
    LL_PROFILE_GPU_ZONE("Aelo avatar loading overlay");

    const auto* camera = LLViewerCamera::getInstance();
    const auto origin = camera->getOrigin();
    const double now = LLFrameTimer::getElapsedSeconds();
    const bool fullMode = mode() == Mode::Materialize;
    const float range = fullMode ? camera->getFar() : PAD_DISTANCE;
    const bool animate = motion();
    const float seconds = animate ? animationTime() : 0.f;
    const bool revealing = fullMode && animate && std::any_of(reveals.begin(), reveals.end(), [&](const Seen& entry)
    {
        return entry.id.notNull() && now - entry.at < REVEAL_TIME;
    });
    std::array<Instance, MAX_INSTANCES> instances;
    int count = 0;
    const double wearAge = now - arrivals[0].start;
    const bool wearing = fullMode && animate && wearEnabled() && !gSnapshot &&
        arrivals[0].start >= 0. && wearAge >= 0. && wearAge < WEAR_SECONDS;
    shown.fill({});

    // Native avatar culling ranks the most visible avatars first.
    for (LLCharacter* character : LLCharacter::sInstances)
    {
        auto& avatar = *static_cast<LLVOAvatar*>(character);
        const bool loaded = avatar.isFullyLoaded();
        float reveal = loaded && revealing ? revealProgress(avatar.getID(), now) : -1.f;
        if (loaded && wearing && avatar.isSelf() && reveal < 0.f)
            reveal = float(wearAge / WEAR_SECONDS);
        if ((loaded && reveal < 0.f) || !visible(avatar) || avatar.isInMuteList()) continue;

        const auto base = feet(avatar);
        const auto distanceSquared = (base - origin).lengthSquared();
        if (!std::isfinite(distanceSquared) || distanceSquared > range * range) continue;
        const float bodyHeight = avatar.mBodySize.mV[VZ];
        const float height = std::isfinite(bodyHeight) && bodyHeight > .5f ? llclamp(bodyHeight, .6f, 4.f) : 1.85f;
        if (!camera->sphereInFrustum(base + LLVector3(0.f, 0.f, height * .5f), height * .62f)) continue;

        const auto appearance = avatar.getOverallAppearance();
        if (appearance == LLVOAvatar::AOA_INVISIBLE ||
            (fullMode && avatar.isSelf() && !gAgent.needsRenderAvatar())) continue;
        const bool trace = fullMode && avatar.isBuilt() && !avatar.isImpostor() &&
            appearance == LLVOAvatar::AOA_NORMAL && distanceSquared <= SHELL_DISTANCE * SHELL_DISTANCE;
        if (loaded && !trace) continue;

        const float fill = loaded ? 1.f : progressForStage(avatar.mLastRezzedStatus);
        const float opacity = 1.f - .72f * llclamp((std::sqrt(distanceSquared) - 18.f) / 18.f, 0.f, 1.f);
        auto& item = instances[count++];
        item = { LLVector4(base.mV[VX], base.mV[VY], base.mV[VZ], height),
                 LLVector4(fill, opacity, fullMode ? 1.f : 0.f, reveal), distanceSquared,
                 trace ? &avatar : nullptr };
        if (fullMode)
        {
            // Keep the anonymous figure aligned with the pose when the mesh arrives.
            const LLVector3 forward = LLVector3::x_axis * avatar.getRenderRotation();
            const F32 norm = std::hypot(forward.mV[VX], forward.mV[VY]);
            if (std::isfinite(norm) && norm > .001f)
            {
                item.cosine = forward.mV[VX] / norm;
                item.sine = forward.mV[VY] / norm;
            }
        }
        if (count == MAX_INSTANCES) break;
    }
    if (!count) return;
    std::sort(instances.begin(), instances.begin() + count, [](const Instance& a, const Instance& b)
    {
        return a.distanceSquared > b.distanceSquared;
    });
    // Reserve detailed mesh sampling for the wearer and the closest eligible
    // subjects. The rest can use the single-batch figure without a mesh slot.
    int selected = 0;
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = count - 1; i >= 0; --i)
        {
            auto& item = instances[i];
            if (!item.subject || item.subject->isSelf() != (pass == 0)) continue;
            if (selected == MAX_SHELLS)
            {
                item.subject = nullptr;
                continue;
            }
            if (!item.subject->isFullyLoaded()) shown[selected] = {item.subject->getID(), now};
            ++selected;
        }
    }
    if (selected) prepareShells(instances.data(), count, now);

    const auto& palette = AurexaThemePalette::current();
    const auto accent = linearColor4(palette.accent);
    const auto highlight = linearColor4(palette.text);
    static LLCachedControl<bool> premiumMotion(gSavedSettings, "AurexaPremiumMotion");
    const float sheen = palette.compassAnimated && premiumMotion() ? .18f : .075f;
    const float finish = palette.frameStyle == "organic" ? 2.f : palette.frameStyle == "block" ? 1.f : 0.f;

    gGL.flush();
    LLGLDepthTest depth(GL_TRUE, GL_FALSE, GL_LEQUAL);
    LLGLEnable blend(GL_BLEND);
    LLGLDisable cull(GL_CULL_FACE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    program.bind();
    bindMaterializeTint();
    static const LLStaticHashedString originsUniform("materialize_origin"), controlsUniform("materialize_state"),
        gridUniform("materialize_grid"), accentUniform("materialize_accent"), highlightUniform("materialize_highlight"),
        motionUniform("materialize_motion");
    program.uniform3f(accentUniform, accent.mV[VX], accent.mV[VY], accent.mV[VZ]);
    program.uniform3f(highlightUniform, highlight.mV[VX], highlight.mV[VY], highlight.mV[VZ]);
    program.uniform4f(motionUniform, seconds, animate ? 1.f : 0.f, sheen, finish);
    gPipeline.mScreenTriangleVB->setBuffer();
    gGL.syncMatrices();
    if (!fullMode)
    {
        std::array<LLVector4, MAX_INSTANCES> origins, controls;
        for (int i = 0; i < count; ++i)
        {
            origins[i] = instances[i].originHeight;
            controls[i] = instances[i].controls;
        }
        program.uniform4fv(originsUniform, count, origins[0].mV);
        program.uniform4fv(controlsUniform, count, controls[0].mV);
        program.uniform4f(gridUniform, 0.f, 1.f, 0.f, 0.f);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, count);
    }
    else
    {
        LLGLEnable cullBackFaces(GL_CULL_FACE);
        static Shell figure;
        for (int i = 0; i < count; ++i)
        {
            auto& item = instances[i];
            if (!item.shell || item.shell->cells.empty())
            {
                // Never add a generic body to a loaded avatar's outfit reveal.
                if (item.controls.mV[VW] >= 0.f) continue;
                loadingFigure(figure, item.originHeight.mV[VW]);
                item.shell = &figure;
            }
            drawShell(item, camera->getAtAxis());
        }
    }
    LLVertexBuffer::unbind();
    program.unbind();
}
}
