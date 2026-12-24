/** Creator Mode's product pictures, the part that needs a world: one mesh at a time, alone, in even light, through a long
 * lens. What you see comes back the moment it is done. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatorcamera.h"
#include "llaelophotostudio.h"
#include "llaurexarlv.h"
#include "llaurexavisibility.h"
#include "rpphotostudio/rpphotocapture.h"
#include "fsyspath.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "lldir.h"
#include "lldrawable.h"
#include "llenvironment.h"
#include "llfetchedgltfmaterial.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llimage.h"
#include "llmemory.h"
#include "llsettingsvo.h"
#include "lltextureentry.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvovolume.h"
#include "pipeline.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <new>

namespace
{
namespace Policy = RPCreatorPhotoPolicy;
constexpr F64 kSettle = 1.4;   // after the light changed, until what shines has caught up with it
constexpr size_t kAhead = 3;   // textures held sharp: this one and the next two
constexpr F32 kAside = .61f, kAbove = .75f; // the sun: 35 degrees beside the camera and 43 above it

struct Held { LLPointer<LLViewerFetchedTexture> texture; S32 before; };
struct Light
{
    bool kept = false;
    LLEnvironment::EnvSelection_t chosen = LLEnvironment::ENV_NONE;
    LLSettingsSky::ptr_t sky;
    LLSettingsWater::ptr_t water;
    LLSettingsDay::ptr_t day;
    LLSettingsDay::Seconds length, offset;
};
struct Session
{
    std::vector<LLUUID> roots; // sorted copies are not needed, there are only a few
    size_t now = 0;
    std::vector<Held> held;
    Light light;
    F64 lit = 0.;
    U32 shown = 0;
};
bool on = false; // asked for every mesh in the world, so it stands by itself
Session& session()
{
    static Session* value = new Session; // its textures may not outlive the window
    return *value;
}

LLViewerObject* rootOf(size_t index)
{
    const auto& s = session();
    auto* root = index < s.roots.size() ? gObjectList.findObject(s.roots[index]) : nullptr;
    return root && !root->isDead() ? root : nullptr;
}

template <class Do> void pieces(LLViewerObject* root, Do&& each)
{
    if (!root) return;
    each(root);
    for (const auto& child : root->getChildren()) if (child.notNull() && !child->isDead()) each(child.get());
}

template <class Do> void textures(LLViewerObject* root, Do&& each)
{
    const auto one = [&](LLViewerTexture* image) { if (auto* texture = dynamic_cast<LLViewerFetchedTexture*>(image)) each(texture); };
    pieces(root, [&](LLViewerObject* piece)
    {
        for (U8 te = 0; te < piece->getNumTEs(); ++te)
        {
            one(piece->getTEImage(te));
            one(piece->getTENormalMap(te));
            one(piece->getTESpecularMap(te));
            const auto* entry = piece->getTE(te);
            if (auto* material = entry ? dynamic_cast<LLFetchedGLTFMaterial*>(entry->getGLTFRenderMaterial()) : nullptr)
                for (auto* map : {material->mBaseColorTexture.get(), material->mNormalTexture.get(), material->mMetallicRoughnessTexture.get(), material->mEmissiveTexture.get()})
                    one(map);
        }
    });
}

void let(Held& held)
{
    if (held.texture->getBoostLevel() == LLGLTexture::BOOST_HIGH && held.before < LLGLTexture::BOOST_HIGH) held.texture->setBoostLevel(held.before);
}

// Its textures are asked for at full size, and so are the next ones, so that each is there when its turn comes.
void hold()
{
    auto& s = session();
    std::vector<LLViewerFetchedTexture*> wanted;
    for (size_t i = s.now; i < s.now + kAhead; ++i) textures(rootOf(i), [&](LLViewerFetchedTexture* texture)
        { if (std::find(wanted.begin(), wanted.end(), texture) == wanted.end()) wanted.push_back(texture); });
    for (auto& one : s.held) if (std::find(wanted.begin(), wanted.end(), one.texture.get()) == wanted.end()) { let(one); one.texture = nullptr; }
    s.held.erase(std::remove_if(s.held.begin(), s.held.end(), [](const Held& one) { return one.texture.isNull(); }), s.held.end());
    for (auto* texture : wanted)
    {
        if (std::any_of(s.held.begin(), s.held.end(), [&](const Held& one) { return one.texture.get() == texture; })) continue;
        s.held.push_back({texture, texture->getBoostLevel()});
        if (texture->getBoostLevel() < LLGLTexture::BOOST_HIGH) texture->setBoostLevel(LLGLTexture::BOOST_HIGH);
    }
}

void finest()
{
    for (size_t i = 0; i < session().roots.size(); ++i)
        pieces(rootOf(i), [](LLViewerObject* piece) { if (auto* volume = dynamic_cast<LLVOVolume*>(piece)) volume->updateLOD(); });
}
}

std::string RPCreatorCamera::trouble()
{
    if (!gAgent.getRegion() || !gViewerWindow) return "You need to be in a region for that.";
    if (AeloPhoto::cameraMode()) return "Close Photo Studio first.";
    if (gAgentCamera.cameraMouselook()) return "Leave mouselook first.";
    if (!LLPipeline::sRenderDeferred) return "This needs the viewer's normal graphics.";
    return {};
}

S32 RPCreatorCamera::edge()
{
    // Taken at twice this size, which needs about a gigabyte on the graphics card at its largest.
    const bool roomy = gGLManager.mVRAM >= 7500 && gGLManager.mGLMaxTextureSize >= 4096 && LLMemory::getAvailableMemKB().value() > 2500u * 1024u;
    return roomy ? 2048 : 1024;
}

void RPCreatorCamera::open(const std::vector<LLUUID>& roots)
{
    if (on || roots.empty()) return;
    auto& s = session();
    s.roots = roots;
    s.now = 0;
    on = true;
    finest();
    AurexaVisibility::pose(roots.front());
    hold();
    s.lit = LLFrameTimer::getElapsedSeconds();
    s.shown = LLFrameTimer::getFrameCount();
}

void RPCreatorCamera::light(const LLVector3& towards)
{
    if (!on) return;
    auto& s = session();
    s.lit = LLFrameTimer::getElapsedSeconds();
    if (AurexaRLV::blocked("setenv")) return; // then it is taken in the light there is
    auto sky = LLSettingsVOSky::buildDefaultSky();
    if (!sky) return;
    auto& env = LLEnvironment::instance();
    auto& light = s.light;
    if (!light.kept)
    {
        light.kept = true;
        light.chosen = env.getSelectedEnvironment();
        light.sky = env.getEnvironmentFixedSky(LLEnvironment::ENV_LOCAL);
        light.water = env.getEnvironmentFixedWater(LLEnvironment::ENV_LOCAL);
        light.day = env.getEnvironmentDay(LLEnvironment::ENV_LOCAL);
        light.length = env.getEnvironmentDayLength(LLEnvironment::ENV_LOCAL);
        light.offset = env.getEnvironmentDayOffset(LLEnvironment::ENV_LOCAL);
    }
    // From behind the camera, a little beside and above it, so folds show and nothing is lost in the dark.
    const LLVector3 side = towards % LLVector3::z_axis;
    const LLVector3 sun = (towards * std::cos(kAside) + side * std::sin(kAside)) * std::cos(kAbove) + LLVector3::z_axis * std::sin(kAbove);
    LLQuaternion turn;
    turn.shortestArc(LLVector3::x_axis, sun);
    sky->setSunRotation(turn);
    sky->setCloudShadow(0.f);
    env.setEnvironment(LLEnvironment::ENV_LOCAL, sky);
    env.setSelectedEnvironment(LLEnvironment::ENV_LOCAL, LLEnvironment::TRANSITION_INSTANT);
}

void RPCreatorCamera::show(size_t index)
{
    auto& s = session();
    if (!on || index >= s.roots.size()) return;
    s.now = index;
    s.shown = LLFrameTimer::getFrameCount();
    AurexaVisibility::pose(s.roots[index]);
    hold();
}

bool RPCreatorCamera::isOpen() { return on && AurexaVisibility::posing(); }
bool RPCreatorCamera::awake() { return gViewerWindow && gViewerWindow->getActive() && gAgent.getTeleportState() == LLAgent::TELEPORT_NONE; }

bool RPCreatorCamera::ready(F64 waited)
{
    auto& s = session();
    if (!on) return false;
    for (const auto& one : s.held) one.texture->addTextureStats(2048.f * 2048.f); // sizes are chosen anew all the time
    if (LLFrameTimer::getElapsedSeconds() - s.lit < kSettle || LLFrameTimer::getFrameCount() < s.shown + 3) return false;
    auto* root = rootOf(s.now);
    bool all = true;
    pieces(root, [&](LLViewerObject* piece)
    {
        if (piece->mDrawable.isNull()) { all = false; return; }
        auto* volume = dynamic_cast<LLVOVolume*>(piece);
        const auto* shape = volume ? volume->getVolume() : nullptr;
        if (!shape || !volume->isMesh()) return;
        if (volume->getLOD() < 3) { volume->updateLOD(); all = false; }
        else if (!shape->isMeshAssetLoaded() && !shape->isMeshAssetUnavaliable()) all = false;
    });
    textures(root, [&](LLViewerFetchedTexture* texture)
    {
        if (texture->isMissingAsset() || texture->getDiscardLevel() == 0) return;
        // As sharp as this computer makes it.
        if (texture->getDiscardLevel() > 0 && waited > 4. && texture->isFullyLoaded()) return;
        all = false;
    });
    return all;
}

Policy::Image RPCreatorCamera::take(const LLVector3& middle, F32 halfDeep, const LLVector3& towards, const Policy::Aim& aim, S32 edge)
{
    if (!isOpen() || !awake() || edge < 16) return {};
    const S32 size = edge * 2;
    LLPointer<LLImageRaw> raw;
    {
        // Your own view is back after every picture, whatever happens in here.
        struct Yours
        {
            LLViewerCamera* camera = LLViewerCamera::getInstance();
            LLVector3 origin = camera->getOrigin(), ahead = camera->getAtAxis(), left = camera->getLeftAxis(), up = camera->getUpAxis();
            F32 aspect = camera->getAspect(), view = camera->getView();
            S32 lamps = gSavedSettings.getS32("RenderLocalLightCount");
            ~Yours()
            {
                if (lamps) gSavedSettings.setS32("RenderLocalLightCount", lamps);
                camera->setAspect(aspect); // before the view, which is kept within what the shape allows
                camera->setViewNoBroadcast(view);
                camera->setOrigin(origin);
                camera->setAxes(ahead, left, up);
            }
        } yours;
        if (yours.lamps) gSavedSettings.setS32("RenderLocalLightCount", 0); // a lamp close by would tint them
        const LLVector3 ahead = -towards, right = ahead % LLVector3::z_axis;
        yours.camera->setAspect(1.f);
        yours.camera->setViewNoBroadcast(Policy::kLens);
        yours.camera->setOrigin(middle + right * aim.across + LLVector3::z_axis * aim.up + towards * (llmax(0.f, halfDeep) + aim.away));
        yours.camera->lookDir(ahead, LLVector3::z_axis);
        try { raw = AeloPhoto::captureCutout(size, size); }
        catch (const std::bad_alloc&) { raw = nullptr; }
    }
    if (raw.isNull() || raw->isBufferInvalid() || raw->getComponents() != 4 || raw->getWidth() != size || raw->getHeight() != size) return {};
    try { return Policy::half(raw->getData(), size, size); }
    catch (const std::bad_alloc&) { return {}; }
}

void RPCreatorCamera::close()
{
    if (!on) return;
    auto& s = session();
    on = false;
    finest(); // back to what your distance asks for
    for (auto& one : s.held) let(one);
    s.held.clear();
    s.roots.clear();
    if (s.light.kept)
    {
        const Light light = s.light;
        s.light = Light();
        if (LLEnvironment::instanceExists())
        {
            auto& env = LLEnvironment::instance();
            env.clearEnvironment(LLEnvironment::ENV_LOCAL);
            if (light.day) env.setEnvironment(LLEnvironment::ENV_LOCAL, light.day, light.length, light.offset);
            else if (light.sky || light.water) env.setEnvironment(LLEnvironment::ENV_LOCAL, light.sky, light.water);
            env.setSelectedEnvironment(light.chosen, LLEnvironment::TRANSITION_INSTANT);
        }
    }
    AurexaVisibility::endPose();
}

bool RPCreatorCamera::posing(const LLViewerObject* object)
{
    if (!on || !object) return false;
    const auto* root = object->getRootEdit();
    const auto& roots = session().roots;
    return root && std::find(roots.begin(), roots.end(), root->getID()) != roots.end();
}

bool RPCreatorCamera::save(const Policy::Image& image, const std::string& path)
{
    if (image.empty() || path.empty()) return false;
    // A picture with something behind it has no clear parts, and then the file says so too.
    bool solid = true;
    for (size_t i = 3; i < image.rgba.size() && solid; i += 4) solid = image.rgba[i] == 255;
    const S32 parts = solid ? 3 : 4;
    LLPointer<LLImageRaw> raw = new LLImageRaw(U16(image.wide), U16(image.high), S8(parts));
    if (raw->isBufferInvalid()) return false;
    const U8* from = image.rgba.data();
    U8* to = raw->getData();
    for (size_t left = image.rgba.size() / 4; left; --left, from += 4, to += parts) std::copy(from, from + parts, to);
    return RPPhotoCapture::write(raw.get(), path);
}

bool RPCreatorCamera::there(const std::string& path)
{
    std::error_code code;
    return std::filesystem::exists(fsyspath(path), code);
}

std::string RPCreatorCamera::folder(const std::string& name) { return gDirUtilp->add(RPPhotoCapture::folder(), Policy::fileName(name)); }
void RPCreatorCamera::reveal(const std::string& folder) { RPPhotoCapture::openFolder(folder); }
