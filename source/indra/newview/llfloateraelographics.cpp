/** Graphics Studio, the first tab of the Graphics window. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraelographics.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llfeaturemanager.h"
#include "llfloaterreg.h"
#include "llrender2dutils.h"
#include "llviewercontrol.h"
#include "llviewerstats.h"

// Four looks, a "keep it smooth" switch and the few details that matter most,
// each with how much it costs. Everything else stays in All settings.
namespace
{
// Each look also sets the light: how strongly shiny materials catch the sun
// and camera, how deep contact shadows are, steadier shadow edges and Aelo's
// colour grading. These cost little next to shadows and reflections.
struct Preset { const char* title; const char* note; S32 shadows; bool ao; S32 probes; bool ssr; F32 distance; S32 avatars;
    F32 glints; F32 contact; bool grade; bool stable; };
constexpr Preset presets[] = {
    {"Fast", "Busy events", 0, false, 0, false, 96.f, 8, 0.f, 1.f, false, false},
    {"Balanced", "Everyday, richer light", 1, false, 0, false, 128.f, 12, .35f, 1.1f, true, true},
    {"Beautiful", "Sun shadows, soft light", 1, true, 1, false, 192.f, 16, .55f, 1.3f, true, true},
    {"Photo", "Everything on, for pictures", 2, true, 1, true, 256.f, 24, .7f, 1.5f, true, true},
};
constexpr S32 avatarSteps[] = {6, 12, 24, 66};
// Diamond sparkle sliders and the settings they change.
struct Spark { const char* control; const char* setting; const char* title; };
constexpr Spark sparks[] = {
    {"d_strength", "AeloDiamondSparkleStrength", "Brightness"},
    {"d_colour", "AeloDiamondSparkleColour", "Colour fire"},
    {"d_fine", "AeloDiamondSparkleStones", "Finer stones"},
    {"d_density", "AeloDiamondSparkleDensity", "How many"},
    {"d_twinkle", "AeloDiamondSparkleTwinkle", "Dance"},
    {"d_speed", "AeloDiamondDanceSpeed", "Dance speed"},
    {"d_star", "AeloDiamondStarSize", "Star size"},
    {"d_points", "AeloDiamondStarPoints", "Star points"},
};
const char* const avatarLabels[] = {"6", "12", "24", "All"};
constexpr F32 scaleSteps[] = {1.f, .85f, .75f, .67f};
const char* const scaleLabels[] = {"Full", "85%", "75%", "67%"};

void set(const char* key, const LLSD& value)
{
    // Settings this machine cannot use stay as they are.
    if (LLFeatureManager::getInstance()->isFeatureAvailable(key))
        if (auto control = gSavedSettings.getControl(key)) control->setValue(value);
}

S32 currentPreset()
{
    for (S32 i = 0; i < 4; ++i)
    {
        const auto& p = presets[i];
        if (gSavedSettings.getS32("RenderShadowDetail") == p.shadows && gSavedSettings.getBOOL("RenderDeferredSSAO") == p.ao &&
            gSavedSettings.getS32("RenderReflectionProbeDetail") == p.probes &&
            gSavedSettings.getBOOL("RenderScreenSpaceReflections") == p.ssr &&
            std::abs(gSavedSettings.getF32("RenderFarClip") - p.distance) < 1.f) return i;
    }
    return -1;
}
}

void LLFloaterAeloGraphics::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    LLFloaterReg::showInstance("aurexa_graphics", LLSD("studio"));
    closeFloater();
}

bool LLPanelAeloGraphicsStudio::postBuild()
{
    for (auto* child : *getChildList())
        if (auto* button = dynamic_cast<LLButton*>(child)) button->setLabel(LLStringUtil::null);
    for (S32 i = 0; i < 4; ++i)
        getChild<LLButton>("preset_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&)
        {
            const auto& p = presets[i];
            set("RenderShadowDetail", p.shadows);
            set("RenderDeferredSSAO", p.ao);
            set("RenderReflectionProbeDetail", p.probes);
            set("RenderScreenSpaceReflections", p.ssr);
            gSavedSettings.setF32("RenderFarClip", p.distance);
            gSavedSettings.setU32("RenderAvatarMaxNonImpostors", U32(p.avatars));
            gSavedSettings.setBOOL("AeloPrecisionAO", i == 3);
            gSavedSettings.setF32("AeloMaterialGlints", p.glints);
            gSavedSettings.setF32("AeloContactDepth", p.contact);
            gSavedSettings.setBOOL("AurexaGraphicsEnabled", p.grade);
            gSavedSettings.setBOOL("AeloStableShadowFilter", p.stable);
        });
    getChild<LLButton>("smooth")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        const bool on = !gSavedSettings.getBOOL("AeloRealismGovernor");
        gSavedSettings.setBOOL("AeloRealismGovernor", on);
        if (on && gSavedSettings.getF32("AeloRealismTargetFPS") < 30.f) gSavedSettings.setF32("AeloRealismTargetFPS", 40.f);
    });
    for (S32 i = 0; i < 3; ++i)
        getChild<LLButton>("shadow_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&) { set("RenderShadowDetail", i); });
    getChild<LLButton>("ao")->setClickedCallback([](LLUICtrl*, const LLSD&) { set("RenderDeferredSSAO", !gSavedSettings.getBOOL("RenderDeferredSSAO")); });
    for (S32 i = 0; i < 3; ++i)
        getChild<LLButton>("refl_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&)
        {
            set("RenderReflectionProbeDetail", i == 0 ? 0 : 1);
            set("RenderScreenSpaceReflections", i == 2);
        });
    getChild<LLUICtrl>("distance")->setCommitCallback([](LLUICtrl* control, const LLSD&)
    { gSavedSettings.setF32("RenderFarClip", F32(llclamp(control->getValue().asReal(), 32., 512.))); });
    for (S32 i = 0; i < 4; ++i)
        getChild<LLButton>("avatars_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&)
        { gSavedSettings.setU32("RenderAvatarMaxNonImpostors", U32(avatarSteps[i])); });
    for (S32 i = 0; i < 4; ++i)
        getChild<LLButton>("scale_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&)
        { gSavedSettings.setF32("AeloRenderScale", scaleSteps[i]); });
    getChild<LLButton>("sharp")->setClickedCallback([](LLUICtrl*, const LLSD&) { set("RenderAnisotropic", !gSavedSettings.getBOOL("RenderAnisotropic")); });
    getChild<LLButton>("mirrors")->setClickedCallback([](LLUICtrl*, const LLSD&) { set("RenderMirrors", !gSavedSettings.getBOOL("RenderMirrors")); });
    getChild<LLButton>("diamonds")->setClickedCallback([](LLUICtrl*, const LLSD&)
    { gSavedSettings.setBOOL("AeloDiamondSparkle", !gSavedSettings.getBOOL("AeloDiamondSparkle")); });
    for (const auto& spark : sparks)
        getChild<LLUICtrl>(spark.control)->setCommitCallback([setting = spark.setting](LLUICtrl* control, const LLSD&)
        { gSavedSettings.setF32(setting, F32(control->getValue().asReal())); });
    return true;
}

void LLPanelAeloGraphicsStudio::draw()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth();
    auto* distance = getChild<LLUICtrl>("distance");
    if (!distance->hasMouseCapture()) distance->setValue(gSavedSettings.getF32("RenderFarClip"));
    const bool diamonds = gSavedSettings.getBOOL("AeloDiamondSparkle");
    for (const auto& spark : sparks)
    {
        auto* slider = getChild<LLUICtrl>(spark.control);
        if (slider->getVisible() != diamonds) slider->setVisible(diamonds);
        if (diamonds && !slider->hasMouseCapture()) slider->setValue(gSavedSettings.getF32(spark.setting));
    }
    // An opaque page: the Cinematic tab's controls sit underneath.
    {
        LLColor4 face = c.surface;
        face.mV[VALPHA] = 1.f;
        AeloRPDraw::rounded(getLocalRect(), 12.f, face, face);
    }
    LLPanel::draw();

    const S32 fps = ll_round(F32(LLTrace::get_frame_recording().getPeriodMeanPerSec(LLStatViewer::FPS)));
    const std::string speed = std::to_string(fps) + " FPS \xC2\xB7 " + (fps >= 45 ? "smooth" : fps >= 25 ? "okay" : "struggling");
    AeloRPDraw::text(speed, W - 20, getChild<LLButton>("preset_0")->getRect().mTop + 14, fps >= 45 ? c.good : fps >= 25 ? c.warn : c.bad, false, 200, 2);

    // Looks
    AeloRPDraw::text("HOW IT LOOKS", 20, getChild<LLButton>("preset_0")->getRect().mTop + 14, c.muted, true, 200);
    const S32 chosen = currentPreset();
    for (S32 i = 0; i < 4; ++i)
    {
        auto* button = getChild<LLButton>("preset_" + std::to_string(i));
        const auto& box = button->getRect();
        AeloRPDraw::wash(this, button, i == chosen, 12.f);
        AeloRPDraw::text(presets[i].title, box.mLeft + 14, box.getCenterY() + 10, c.text, true, box.getWidth() - 20, 0, false);
        AeloRPDraw::text(presets[i].note, box.mLeft + 14, box.getCenterY() - 10, c.muted, false, box.getWidth() - 20);
    }
    // Keep it smooth
    {
        auto* smooth = getChild<LLButton>("smooth");
        const auto& box = smooth->getRect();
        AeloRPDraw::rounded(box, 12.f, c.accent % .12f, c.accent % .12f);
        AeloRPDraw::text("Keep it smooth", box.mLeft + 16, box.getCenterY() + 10, c.text, true, box.getWidth() - 90, 0, false);
        AeloRPDraw::text("When FPS drops, Aelo eases reflections, shadow range and soft corners, then puts them back.",
            box.mLeft + 16, box.getCenterY() - 10, c.muted, false, box.getWidth() - 90);
        const bool on = gSavedSettings.getBOOL("AeloRealismGovernor");
        AeloRPDraw::toggle(smooth, LLRect(box.mRight - 56, box.getCenterY() + 10, box.mRight - 20, box.getCenterY() - 10), on);
    }
    // Details
    const auto rowLabel = [&](const char* text, const char* note, LLView* anchor)
    {
        const auto& box = anchor->getRect();
        gl_rect_2d(20, box.mTop + 8, W - 20, box.mTop + 7, c.text % .07f);
        AeloRPDraw::text(text, 20, box.getCenterY(), c.text, false, 240, 0, false);
        if (note && *note) AeloRPDraw::text(note, 20 + AeloRPDraw::textWidth(text, false, false) + 10, box.getCenterY(), c.muted, false, 200);
    };
    const auto seg = [&](const char* prefix, S32 count, const char* const* labels, S32 picked)
    {
        for (S32 i = 0; i < count; ++i)
        {
            auto* button = getChild<LLButton>(std::string(prefix) + std::to_string(i));
            AeloRPDraw::wash(this, button, i == picked, 7.f);
            AeloRPDraw::text(labels[i], button->getRect().getCenterX(), button->getRect().getCenterY(), c.text, i == picked,
                button->getRect().getWidth() - 4, 1);
        }
    };
    const auto toggle = [&](LLButton* button, bool on)
    {
        const auto& box = button->getRect();
        AeloRPDraw::toggle(button, LLRect(box.mRight - 36, box.getCenterY() + 10, box.mRight, box.getCenterY() - 10), on);
    };
    const auto cost = [&](LLButton* anchor, const char* text, const LLColor4& tone)
    {
        const auto& box = anchor->getRect();
        const S32 w = AeloRPDraw::textWidth(text, false) + 14;
        const LLRect chip(box.mLeft - 12 - w, box.getCenterY() + 9, box.mLeft - 12, box.getCenterY() - 9);
        AeloRPDraw::rounded(chip, 9.f, tone % .16f, tone % .16f);
        AeloRPDraw::text(text, chip.getCenterX(), chip.getCenterY(), tone, false, w, 1);
    };
    AeloRPDraw::text("DETAILS", 20, getChild<LLButton>("shadow_0")->getRect().mTop + 24, c.muted, true, 200);
    rowLabel("Shadows", "sun and moon only is much cheaper", getChild<LLButton>("shadow_0"));
    const char* const shadowLabels[] = {"Off", "Sun & moon", "All lights"};
    seg("shadow_", 3, shadowLabels, llclamp(gSavedSettings.getS32("RenderShadowDetail"), 0, 2));
    rowLabel("Soft corners (ambient occlusion)", "", getChild<LLButton>("ao"));
    cost(getChild<LLButton>("ao"), "medium cost", c.warn);
    toggle(getChild<LLButton>("ao"), gSavedSettings.getBOOL("RenderDeferredSSAO"));
    rowLabel("Reflections", "", getChild<LLButton>("refl_0"));
    const char* const reflLabels[] = {"Minimal", "Land & trees", "Everything"};
    seg("refl_", 3, reflLabels, gSavedSettings.getBOOL("RenderScreenSpaceReflections") ? 2 : gSavedSettings.getS32("RenderReflectionProbeDetail") > 0 ? 1 : 0);
    rowLabel("Draw distance", (std::to_string(S32(gSavedSettings.getF32("RenderFarClip"))) + " m").c_str(), distance);
    rowLabel("Avatars at full detail", "", getChild<LLButton>("avatars_0"));
    const U32 avatars = gSavedSettings.getU32("RenderAvatarMaxNonImpostors");
    S32 avatarPick = 3;
    for (S32 i = 0; i < 4; ++i) if (avatars <= U32(avatarSteps[i])) { avatarPick = i; break; }
    seg("avatars_", 4, avatarLabels, avatarPick);
    rowLabel("Draw size", "smaller is faster, slightly softer", getChild<LLButton>("scale_0"));
    const F32 drawScale = gSavedSettings.getF32("AeloRenderScale");
    S32 scalePick = 0;
    for (S32 i = 1; i < 4; ++i) if (drawScale < (scaleSteps[i - 1] + scaleSteps[i]) * .5f) scalePick = i;
    seg("scale_", 4, scaleLabels, scalePick);
    rowLabel("Sharper textures", "", getChild<LLButton>("sharp"));
    cost(getChild<LLButton>("sharp"), "low cost", c.good);
    toggle(getChild<LLButton>("sharp"), gSavedSettings.getBOOL("RenderAnisotropic"));
    rowLabel("Mirrors", "", getChild<LLButton>("mirrors"));
    cost(getChild<LLButton>("mirrors"), "high cost", c.bad);
    toggle(getChild<LLButton>("mirrors"), gSavedSettings.getBOOL("RenderMirrors"));
    rowLabel("Diamond sparkle", "twinkling stars on polished jewellery", getChild<LLButton>("diamonds"));
    cost(getChild<LLButton>("diamonds"), "low cost", c.good);
    toggle(getChild<LLButton>("diamonds"), diamonds);
    if (diamonds)
        for (const auto& spark : sparks)
        {
            const auto& box = getChild<LLUICtrl>(spark.control)->getRect();
            AeloRPDraw::text(spark.title, box.mLeft - 112, box.getCenterY(), c.muted, false, 106);
        }
    else
        AeloRPDraw::text("Turn it on to set brightness, colour, how diamonds dance and the shape of their stars.", 40,
            getChild<LLButton>("diamonds")->getRect().mBottom - 24, c.muted, false, W - 60);
    AeloRPDraw::text("Changes apply right away \xC2\xB7 colour looks, bloom and camera are on the Cinematic tab", 20, 18, c.muted, false, W - 40);
}
