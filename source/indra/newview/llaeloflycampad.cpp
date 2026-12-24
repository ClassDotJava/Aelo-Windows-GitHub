// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloflycampad.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "llspinctrl.h"
#include "lltextbox.h"
#include "llviewercontrol.h"

namespace
{
const char* const kSetting = "AeloFlycamPad";
AeloPad::Config saved;
bool loaded = false;

LLSD write(const AeloPad::Mode& mode)
{
    LLSD out = LLSD::emptyMap();
    for (int i = 0; i < AeloPad::kAxes; ++i)
    {
        out[AeloPad::kAxisKeys[i]] = mode.scale[i];
        out[std::string("rest_") + AeloPad::kAxisKeys[i]] = mode.rest[i];
    }
    out["feather"] = mode.feather;
    return out;
}

void read(const LLSD& from, AeloPad::Mode& mode)
{
    if (!from.isMap()) return;
    for (int i = 0; i < AeloPad::kAxes; ++i)
    {
        const std::string key = AeloPad::kAxisKeys[i];
        if (from.has(key)) mode.scale[i] = AeloPad::scale(F32(from[key].asReal()));
        if (from.has("rest_" + key)) mode.rest[i] = AeloPad::rest(F32(from["rest_" + key].asReal()));
    }
    if (from.has("feather")) mode.feather = AeloPad::feather(F32(from["feather"].asReal()));
}

// What is not written down stays as it comes.
AeloPad::Config load()
{
    AeloPad::Config config = AeloPad::defaults();
    const LLSD all = gSavedSettings.getLLSD(kSetting);
    if (!all.isMap()) return config;
    const LLSD buttons = all["buttons"];
    for (int i = 0; i < AeloPad::kActions; ++i)
        if (buttons.has(AeloPad::kActionKeys[i])) config.button[i] = AeloPad::button(buttons[AeloPad::kActionKeys[i]].asInteger());
    read(all["fly"], config.fly);
    read(all["avatar"], config.avatar);
    return config;
}
}

namespace AeloFlycamPad
{
const AeloPad::Config& config()
{
    if (!loaded)
    {
        loaded = true;
        saved = load();
        // Changed from anywhere (this window, another one, Back to normal): read it again.
        if (LLControlVariablePtr control = gSavedSettings.getControl(kSetting); control.notNull())
            control->getSignal()->connect([](LLControlVariable*, const LLSD&, const LLSD&) { saved = load(); });
    }
    return saved;
}

void save(const AeloPad::Config& config)
{
    LLSD all = LLSD::emptyMap(), buttons = LLSD::emptyMap();
    for (int i = 0; i < AeloPad::kActions; ++i) buttons[AeloPad::kActionKeys[i]] = AeloPad::button(config.button[i]);
    all["buttons"] = buttons;
    all["fly"] = write(config.fly);
    all["avatar"] = write(config.avatar);
    AeloFlycamPad::config(); // listening before the first change
    gSavedSettings.setLLSD(kSetting, all);
}
}

namespace
{
const char* const kModes[2] = {"fly", "avatar"};
AeloPad::Mode& modeOf(AeloPad::Config& config, int which) { return which ? config.avatar : config.fly; }
// Tilting and zooming are on buttons, so they have a strength and no rest zone;
// and your avatar has no tilt and no lens of its own.
bool rests(int axis) { return axis != AeloPad::Roll && axis != AeloPad::Zoom; }
bool has(int which, int axis) { return !which || rests(axis); }
}

bool LLFloaterAeloFlycamPad::postBuild()
{
    for (int i = 0; i < AeloPad::kActions; ++i)
    {
        auto* combo = getChild<LLComboBox>(std::string("button_") + AeloPad::kActionKeys[i]);
        combo->removeall();
        for (int b = 0; b < AeloPad::kButtons; ++b) combo->add(AeloPad::kButtonNames[b], LLSD(b));
        combo->setCommitCallback([this, i](LLUICtrl* control, const LLSD&) {
            const int chosen = AeloPad::button(control->getValue().asInteger());
            change([i, chosen](AeloPad::Config& config) { config.button[i] = chosen; });
        });
    }
    for (int which = 0; which < 2; ++which)
    {
        for (int axis = 0; axis < AeloPad::kAxes; ++axis)
        {
            if (!has(which, axis)) continue;
            const std::string tail = std::string(kModes[which]) + "_" + AeloPad::kAxisKeys[axis];
            getChild<LLSpinCtrl>("scale_" + tail)->setCommitCallback([this, which, axis](LLUICtrl* control, const LLSD&) {
                const F32 value = AeloPad::scale(F32(control->getValue().asReal()));
                change([which, axis, value](AeloPad::Config& config) { modeOf(config, which).scale[axis] = value; });
            });
            if (rests(axis)) getChild<LLSpinCtrl>("rest_" + tail)->setCommitCallback([this, which, axis](LLUICtrl* control, const LLSD&) {
                const F32 value = AeloPad::rest(F32(control->getValue().asReal()));
                change([which, axis, value](AeloPad::Config& config) { modeOf(config, which).rest[axis] = value; });
            });
        }
        getChild<LLSpinCtrl>(std::string("feather_") + kModes[which])->setCommitCallback([this, which](LLUICtrl* control, const LLSD&) {
            const F32 value = AeloPad::feather(F32(control->getValue().asReal()));
            change([which, value](AeloPad::Config& config) { modeOf(config, which).feather = value; });
        });
    }
    getChild<LLButton>("pad_defaults")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const auto fresh = AeloPad::defaults();
        AeloFlycamPad::save(fresh);
        gSavedSettings.setBOOL("AeloPadAvatar", true);
        gSavedSettings.setBOOL("AeloPadAutoLevel", true);
        gSavedSettings.setBOOL("AeloFlycamInvertY", false);
        // The game camera, vibration and prompts too (llaelopadgame.cpp).
        for (const char* name : {"AeloPadGameCamera", "AeloPadVibration", "AeloPadVibrationStrength", "AeloPadPrompts", "AeloPadMenus", "AeloPadShoulder"})
            if (auto control = gSavedSettings.getControl(name)) control->resetToDefault(true);
        fill(fresh);
    });
    getChild<LLButton>("pad_done")->setClickedCallback([this](LLUICtrl*, const LLSD&) { closeFloater(); });
    fill(AeloFlycamPad::config());
    return true;
}

void LLFloaterAeloFlycamPad::change(const std::function<void(AeloPad::Config&)>& edit)
{
    AeloPad::Config config = AeloFlycamPad::config();
    edit(config);
    AeloFlycamPad::save(config);
}

void LLFloaterAeloFlycamPad::fill(const AeloPad::Config& config)
{
    for (int i = 0; i < AeloPad::kActions; ++i)
        getChild<LLComboBox>(std::string("button_") + AeloPad::kActionKeys[i])->setValue(LLSD(AeloPad::button(config.button[i])));
    for (int which = 0; which < 2; ++which)
    {
        const AeloPad::Mode& mode = which ? config.avatar : config.fly;
        for (int axis = 0; axis < AeloPad::kAxes; ++axis)
        {
            if (!has(which, axis)) continue;
            const std::string tail = std::string(kModes[which]) + "_" + AeloPad::kAxisKeys[axis];
            getChild<LLSpinCtrl>("scale_" + tail)->setValue(mode.scale[axis]);
            if (rests(axis)) getChild<LLSpinCtrl>("rest_" + tail)->setValue(mode.rest[axis]);
        }
        getChild<LLSpinCtrl>(std::string("feather_") + kModes[which])->setValue(mode.feather);
    }
}

void LLFloaterAeloFlycamPad::draw()
{
    // What the pad says now, so you can see a stick that does not rest at zero.
    F32 axes[6] = {};
    unsigned buttons = 0;
    const bool found = AeloFlycamPad::state(axes, buttons);
    getChild<LLTextBox>("pad_found")->setText(std::string(found ? "Game pad found and ready." : "None found. Plug one in and it just works."));
    static const char* const names[6] = {"Left X", "Left Y", "Right X", "Right Y", "Left trigger", "Right trigger"};
    for (int i = 0; i < 6; ++i)
        getChild<LLTextBox>(llformat("pad_axis_%d", i))->setText(llformat("%s  %+.2f", names[i], found ? axes[i] : 0.f));
    std::string down;
    for (int b = 1; b < AeloPad::kButtons; ++b)
        if (buttons & AeloPad::kBits[b]) down += (down.empty() ? "" : ", ") + std::string(AeloPad::kButtonNames[b]);
    getChild<LLTextBox>("pad_down")->setText(down.empty() ? std::string("Press a button to see its name here.") : down);
    LLFloater::draw();
}
