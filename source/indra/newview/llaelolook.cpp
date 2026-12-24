// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelolook.h"
#include "llaeloweather.h"
#include "llenvironment.h"
#include "llfeaturemanager.h"
#include "llframetimer.h"
#include "llglslshader.h"
#include "llviewercontrol.h"
#include "pipeline.h"
#include <cmath>

namespace AeloLook
{
namespace
{
F32 amount(const char* key, F32 top = 1.f)
{
    const F32 value = gSavedSettings.getF32(key);
    return std::isfinite(value) ? llclamp(value, 0.f, top) : 0.f;
}

// Bounce reach in metres for Near, Room and Wide.
constexpr F32 reaches[] = {0.6f, 1.5f, 4.f};

void setIfExists(const char* key, const LLSD& value)
{
    if (auto control = gSavedSettings.getControl(key)) control->setValue(value);
}

// The tone curve and eye adaptation live in stock settings; keep them in step
// when ours change, without fighting other windows that set them directly.
void sync()
{
    static S32 lastTone = -1, lastEye = -1;
    const S32 tone = llclamp(gSavedSettings.getS32("AeloToneCurve"), 0, 2);
    const S32 eyeNow = llclamp(gSavedSettings.getS32("AeloEyeAdaptation"), 0, 3);
    if (lastTone < 0)
    {
        // First look: leave the stock settings as they were saved.
        lastTone = tone;
        lastEye = eyeNow;
        return;
    }
    if (tone != lastTone)
    {
        lastTone = tone;
        if (tone < 2) setIfExists("RenderTonemapType", LLSD(tone));
        else setIfExists("RenderTonemapType", LLSD(1)); // AgX replaces ACES in the final pass
    }
    const S32 eye = llclamp(gSavedSettings.getS32("AeloEyeAdaptation"), 0, 3);
    if (eye != lastEye)
    {
        lastEye = eye;
        constexpr F32 speeds[] = {2.f, .7f, 2.f, 5.f};
        setIfExists("RenderDynamicExposureEnabled", LLSD(eye != 0));
        setIfExists("RenderDynamicExposureSpeedTarget", LLSD(speeds[eye]));
    }
}
}

const std::vector<Preset>& presets()
{
    //  id, name, detail, rays, air, bounce, lens, reach, tone, eye, clarity, ao, shadowScale, fill, sharpen, level
    static const std::vector<Preset> all{
        {"natural", "Natural", "True to life, soft sun", .35f, .3f, .4f, .1f, 1, 2, 2, .2f, 1.f, 1.5f, 0.f, 0.f, 4},
        {"cinematic", "Cinematic", "Film contrast, gentle glow", .55f, .4f, .5f, .35f, 1, 1, 1, .3f, 1.25f, 2.f, 0.f, 0.f, 5},
        {"golden", "Golden hour", "Warm light, long rays", .85f, .45f, .6f, .45f, 2, 2, 2, .25f, 1.1f, 2.f, 0.f, 0.f, 5},
        {"moody", "Moody", "Deep shadows, cool air", .3f, .6f, .35f, .15f, 1, 1, 1, .35f, 1.4f, 2.f, 0.f, 0.f, 5},
        {"performance", "Performance", "Fastest: everything at its lowest", 0.f, 0.f, 0.f, 0.f, 0, 0, 0, 0.f, 0.f, 1.f, 0.f, 0.f, 0},
        {"ultra", "Ultra (ray traced)", "Traced light, shadows and reflections", .45f, .35f, .7f, .15f, 2, 2, 2, .25f, 1.2f, 2.f, 0.f, 0.f, 6},
        {"portrait", "Portrait", "Soft studio light, crisp detail", .1f, .1f, .5f, 0.f, 1, 2, 2, .35f, .8f, 2.f, .6f, .55f, 5},
    };
    return all;
}

void setTone(S32 tone) { gSavedSettings.setS32("AeloToneCurve", llclamp(tone, 0, 2)); sync(); }
void setEyeAdaptation(S32 speed) { gSavedSettings.setS32("AeloEyeAdaptation", llclamp(speed, 0, 3)); sync(); }

void applyPreset(const std::string& id)
{
    for (const auto& preset : presets())
    {
        if (id != preset.id) continue;
        const bool ultra = std::string(preset.id) == "ultra", lowest = std::string(preset.id) == "performance";
        // 1. Every standard graphics value (draw distance, shadows, water,
        //    reflections, avatar and object detail, particles, lights, anti-
        //    aliasing, textures...) from the viewer's own quality level, the
        //    same as moving the Quality slider. Weak GPUs stay capped by it.
        gSavedSettings.setU32("RenderQualityPerformance", U32(llclamp(preset.level, 0, 6)));
        LLFeatureManager::getInstance()->setGraphicsLevel(U32(llclamp(preset.level, 0, 6)), true);

        // 2. Values the quality levels don't cover: set every time, so nothing
        //    is left over from the previous look.
        setIfExists("RenderGlow", LLSD(!lowest));
        setIfExists("RenderDepthOfField", LLSD(false));
        setIfExists("RenderShadowResolutionScale", LLSD(F64(preset.shadowScale)));
        setIfExists("AeloStableShadowFilter", LLSD(preset.shadowScale > 1.f));
        setIfExists("AeloWeatherReflections", LLSD(!lowest));
        setIfExists("AeloWeatherCloudDetail", LLSD(lowest ? 1 : 2));
        if (preset.shadowScale > 1.f) setIfExists("RenderDeferredSSAO", LLSD(true)); // contact shading for the richer looks
        if (preset.sharpen > 0.f) setIfExists("RenderCASSharpness", LLSD(F64(preset.sharpen)));

        // 3. Aelo's look: sun rays, air, bounce, lens, clarity, fill, AO.
        gSavedSettings.setF32("AeloRealismSunRays", preset.rays);
        gSavedSettings.setF32("AeloRealismAtmosphere", preset.air);
        gSavedSettings.setF32("AeloRealismBounce", preset.bounce);
        gSavedSettings.setF32("AeloRealismLens", preset.lens);
        gSavedSettings.setS32("AeloRealismBounceReach", preset.reach);
        gSavedSettings.setBOOL("AeloRealismEnabled", !lowest);
        gSavedSettings.setF32("AeloRealismClarity", preset.clarity);
        gSavedSettings.setF32("AeloAOStrength", preset.ao);
        gSavedSettings.setF32("AeloRealismFill", preset.fill);

        // 4. Ultra: ray-traced lighting and the best stock reflections,
        //    shadows and anti-aliasing. Every other look turns tracing off.
        gSavedSettings.setBOOL("AeloRayTracing", ultra);
        if (ultra)
        {
            setIfExists("RenderScreenSpaceReflections", LLSD(true));
            setIfExists("RenderReflectionProbeDetail", LLSD(2));
            setIfExists("RenderReflectionProbeLevel", LLSD(3));
            setIfExists("RenderShadowDetail", LLSD(2));
            setIfExists("RenderFSAAType", LLSD(2));
            setIfExists("RenderMirrors", LLSD(true));
        }

        // 5. Performance: below even the Low level, as light as the viewer goes.
        //    Sharp at full resolution; everything else is at its minimum.
        if (lowest)
        {
            setIfExists("RenderFarClip", LLSD(F64(32.)));
            setIfExists("RenderAvatarMaxNonImpostors", LLSD(1)); // 0 would mean "no limit"
            setIfExists("RenderAvatarMaxComplexity", LLSD(20000));
            setIfExists("RenderAvatarLODFactor", LLSD(F64(0.)));
            setIfExists("RenderAvatarPhysicsLODFactor", LLSD(F64(0.)));
            setIfExists("RenderVolumeLODFactor", LLSD(F64(.5)));
            setIfExists("RenderTreeLODFactor", LLSD(F64(0.)));
            setIfExists("RenderFlexTimeFactor", LLSD(F64(0.)));
            setIfExists("RenderMaxPartCount", LLSD(0));
            setIfExists("RenderLocalLightCount", LLSD(0));
            setIfExists("RenderTerrainDetail", LLSD(0));
            setIfExists("RenderTransparentWater", LLSD(false));
            setIfExists("RenderReflectionsEnabled", LLSD(false));
            setIfExists("RenderScreenSpaceReflections", LLSD(false));
            setIfExists("RenderMirrors", LLSD(false));
            setIfExists("RenderShadowDetail", LLSD(0));
            setIfExists("RenderDeferredSSAO", LLSD(false));
            setIfExists("RenderFSAAType", LLSD(0));
            setIfExists("RenderAnisotropicLevel", LLSD(0));
            setIfExists("RenderCASSharpness", LLSD(F64(0.)));
        }
        setTone(preset.tone);
        setEyeAdaptation(preset.eye);
        gPipeline.refreshCachedSettings();
        return;
    }
}

std::string currentPreset()
{
    const auto matches = [](F32 a, F32 b) { return std::abs(a - b) < .015f; };
    for (const auto& preset : presets())
        if (matches(amount("AeloRealismSunRays"), preset.rays) && matches(amount("AeloRealismAtmosphere"), preset.air) &&
            matches(amount("AeloRealismBounce"), preset.bounce) && matches(amount("AeloRealismLens"), preset.lens) &&
            matches(amount("AeloRealismClarity"), preset.clarity) && matches(amount("AeloRealismFill"), preset.fill) &&
            gSavedSettings.getS32("AeloRealismBounceReach") == preset.reach &&
            gSavedSettings.getS32("AeloToneCurve") == preset.tone && gSavedSettings.getS32("AeloEyeAdaptation") == preset.eye &&
            gSavedSettings.getBOOL("AeloRayTracing") == (std::string(preset.id) == "ultra") &&
            gSavedSettings.getU32("RenderQualityPerformance") == U32(preset.level) &&
            gSavedSettings.getBOOL("AeloRealismEnabled") == (std::string(preset.id) != "performance"))
            return preset.id;
    return "custom";
}

bool bind(LLGLSLShader& shader, bool permitted)
{
    sync();
    const bool enabled = permitted && gSavedSettings.getBOOL("AeloRealismEnabled");
    const F32 rays = enabled ? amount("AeloRealismSunRays") : 0.f;
    // Atmosphere goes up to 2: thick haze that swallows the far side of a region.
    const F32 air = enabled ? amount("AeloRealismAtmosphere", 2.f) : 0.f;
    const F32 bounce = enabled ? amount("AeloRealismBounce") : 0.f;
    const F32 lens = enabled ? amount("AeloRealismLens") : 0.f;
    const bool agx = enabled && gSavedSettings.getS32("AeloToneCurve") == 2;
    const bool compare = enabled && gSavedSettings.getBOOL("AeloRealismCompare");
    const F32 reach = reaches[llclamp(gSavedSettings.getS32("AeloRealismBounceReach"), 0, 2)];
    shader.uniform4f(LLStaticHashedString("aeloRealism"), rays, air, bounce, lens);
    const F32 clarity = enabled ? amount("AeloRealismClarity") : 0.f;
    const F32 fill = enabled ? amount("AeloRealismFill") : 0.f;
    shader.uniform4f(LLStaticHashedString("aeloRealismExtra"), clarity, fill, 0.f, 0.f);
    shader.uniform4f(LLStaticHashedString("aeloRealismMode"), agx ? 1.f : 0.f, reach,
        F32(std::fmod(LLFrameTimer::getElapsedSeconds().value(), 600.)), compare ? .5f : 0.f);
    // Ray-traced lighting: bounce light, occlusion and contact shadows.
    const bool traced = enabled && gSavedSettings.getBOOL("AeloRayTracing");
    constexpr F32 raysPerPixel[] = {2.f, 4.f, 6.f};
    const F32 contact = traced ? llclamp(gSavedSettings.getF32("AeloRayContactShadows"), 0.f, 1.f) : 0.f;
    shader.uniform4f(LLStaticHashedString("aeloRay"), traced ? 1.f : 0.f,
        raysPerPixel[llclamp(gSavedSettings.getS32("AeloRayQuality"), 0, 2)], contact, 0.f);
    {
        const bool sunUp = LLEnvironment::instance().getIsSunUp();
        const LLVector4& light = sunUp ? gPipeline.mTransformedSunDir : gPipeline.mTransformedMoonDir;
        shader.uniform4f(LLStaticHashedString("aeloRaySun"), light.mV[0], light.mV[1], light.mV[2], sunUp ? 1.f : .35f);
    }
    const bool active = rays + air + bounce + lens + clarity + contact + fill > 0.f || agx || compare || traced;
    if (active) AeloWeather::bindSky(shader);
    return active;
}
}
