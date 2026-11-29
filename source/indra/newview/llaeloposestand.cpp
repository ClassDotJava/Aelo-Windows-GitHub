/** Aelo Pose Stand. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"

#include "llaeloposestand.h"

#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llaurexaao.h"
#include "llaurexapose.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llframetimer.h"
#include "llmotion.h"
#include "llstartup.h"
#include "lltextbox.h"
#include "lltrans.h"
#include "llviewercontrol.h"
#include "llinventorymodel.h"
#include "llviewerinventory.h"
#include "llviewernetwork.h"
#include "llvoavatarself.h"
#include "message.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace
{
struct Preset
{
    const char* key;
    const char* label;
    const char* asset;
};

// Standard animation asset IDs from Firestorm 7.1.13's public Pose Stand catalog.
constexpr std::array presets{
    Preset{"t_pose", "AeloPoseStandTPose", "3481ccd5-cc6c-65ca-c466-dc9df1bf3944"},
    Preset{"down_together", "AeloPoseStandDownTogether", "0b4ee516-5dfd-ef4b-4ab6-300bb44cb045"},
    Preset{"down_sitting", "AeloPoseStandDownSitting", "b23c52ef-0b15-11f2-852d-8fbd33417847"},
    Preset{"downward_apart", "AeloPoseStandDownwardApart", "e14fee5f-3735-a236-2e26-94f92f366d81"},
    Preset{"downward_together", "AeloPoseStandDownwardTogether", "2029d88f-4efc-d72d-18d1-274caf9e9bc0"},
    Preset{"forward_apart", "AeloPoseStandForwardApart", "cff5559e-c915-0b5e-d587-f789b5cc299a"},
    Preset{"forward_together", "AeloPoseStandForwardTogether", "23f3163c-183b-dac0-0cdd-7811bcc3b5f1"},
    Preset{"straight_apart", "AeloPoseStandStraightApart", "b2f312aa-2c1e-27b8-50fe-a0fa4ff3df4e"},
    Preset{"straight_sitting", "AeloPoseStandStraightSitting", "c17677b8-9fb2-8d6e-bbbe-219edce64ef4"},
    Preset{"upward_apart", "AeloPoseStandUpwardApart", "2cfeed25-04f9-caff-f3d2-776cddea5771"},
    Preset{"upward_together", "AeloPoseStandUpwardTogether", "6e83f685-2f53-278f-6758-b529327cce09"},
};

struct Playback
{
    LLUUID asset;
    LLUUID session;
    F64 deadline = 0.;
    bool running = false;
};

Playback playback;
U32 playbackSerial=0;
const char* status = "AeloPoseStandReady";

auto findPreset(std::string_view key)
{
    return std::find_if(presets.begin(), presets.end(), [key](const Preset& preset) { return key == preset.key; });
}

bool connected()
{
    return !gDisconnected && gMessageSystem && gAgent.getID().notNull() && gAgent.getRegion();
}

void stopAnimation(const Playback& pose)
{
    if (pose.asset.isNull() || pose.session != gAgent.getSessionID()) return;
    if (connected()) gAgent.sendAnimationRequest(pose.asset, ANIM_REQUEST_STOP);
    if (isAgentAvatarValid()) gAgentAvatarp->stopMotion(pose.asset);
}

const char* unavailableReason()
{
    if (!connected() || !isAgentAvatarValid() || LLStartUp::getStartupState() != STATE_STARTED ||
        gAgent.getTeleportState() != LLAgent::TELEPORT_NONE)
        return "AeloPoseStandWaiting";
    if (!LLGridManager::instance().isSystemGrid()) return "AeloPoseStandGrid";
    if (AurexaPose::movementLocked()) return "AeloPoseStandBusy";
    return nullptr;
}

void applyMovementLock()
{
    if (!AeloPoseStand::movementLocked()) return;
    gAgent.stopAutoPilot(true);
    gAgentCamera.clearGeneralKeys();
    gAgent.setControlFlags(AGENT_CONTROL_STOP);
}

void play(const Preset& preset)
{
    const LLUUID asset(preset.asset);
    if (playback.asset == asset && AeloPoseStand::active()) return;

    const auto previous = playback;
    ++playbackSerial;
    playback = {asset, gAgent.getSessionID(), LLFrameTimer::getElapsedSeconds() + 12., false};
    if (LLAurexaAO::instanceExists()) LLAurexaAO::instance().tick();
    stopAnimation(previous);
    gAgent.sendAnimationRequest(asset, ANIM_REQUEST_START);
    applyMovementLock();
    status = "AeloPoseStandStarting";
}
}

bool AeloPoseStand::active()
{
    return playback.asset.notNull() && playback.session == gAgent.getSessionID();
}

bool AeloPoseStand::movementLocked()
{
    if (!active()) return false;
    static LLCachedControl<bool> lock(gSavedSettings, "AeloPoseStandLockMovement", false);
    return lock;
}

void AeloPoseStand::stop()
{
    if (playback.asset.isNull()) return;
    if (movementLocked()) gAgent.clearControlFlags(AGENT_CONTROL_STOP);
    const auto previous = playback;
    ++playbackSerial;
    playback = {};
    stopAnimation(previous);
    status = "AeloPoseStandReady";
}

U32 AeloPoseStand::playbackGeneration(){return playbackSerial;}
bool AeloPoseStand::playPreset(const std::string& key)
{
    if(unavailableReason())return false;
    const auto found=findPreset(key);if(found==presets.end())return false;
    play(*found);return true;
}
bool AeloPoseStand::playInventoryAnimation(const LLUUID& id)
{
    if(unavailableReason())return false;
    const auto* item=gInventory.getLinkedItem(id);
    if(!item||!item->isFinished()||item->getActualType()!=LLAssetType::AT_ANIMATION||item->getAssetUUID().isNull()||
       !gInventory.isObjectDescendentOf(id,gInventory.getRootFolderID()))return false;
    const auto asset=item->getAssetUUID().asString();
    play(Preset{"inventory","",asset.c_str()});return true;
}

void AeloPoseStand::update()
{
    if (playback.asset.isNull()) return;
    if (!active() || !connected() || !isAgentAvatarValid() || AurexaPose::movementLocked())
    {
        stop();
        return;
    }

    const bool reported = gAgentAvatarp->mSignaledAnimations.count(playback.asset) != 0;
    const auto* motion = reported ? gAgentAvatarp->findMotion(playback.asset) : nullptr;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (motion && !motion->isStopped())
    {
        playback.running = true;
        playback.deadline = now + 1.;
        status = "AeloPoseStandActive";
    }
    else if (now >= playback.deadline)
    {
        const bool ran = playback.running;
        stop();
        status = ran ? "AeloPoseStandEnded" : "AeloPoseStandUnavailable";
    }
}

bool LLFloaterAeloPoseStand::postBuild()
{
    auto* poses = getChild<LLComboBox>("pose");
    for (const auto& preset : presets) poses->add(LLTrans::getString(preset.label), LLSD(preset.key));
    poses->setCommitCallback([this](LLUICtrl*, const LLSD&) { playSelected(); });
    getChild<LLButton>("play")->setClickedCallback([this](LLUICtrl*, const LLSD&) { playSelected(); });
    getChild<LLButton>("stop")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloPoseStand::stop(); });
    getChild<LLCheckBoxCtrl>("lock")->setCommitCallback([](LLUICtrl*, const LLSD&) { applyMovementLock(); });
    return true;
}

void LLFloaterAeloPoseStand::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    if (AeloPoseStand::active()) return;
    const auto saved = gSavedSettings.getString("AeloPoseStandPreset");
    const auto selected = findPreset(saved);
    getChild<LLComboBox>("pose")->setValue(selected == presets.end() ? presets.front().key : selected->key);
    playSelected();
}

void LLFloaterAeloPoseStand::onClose(bool app_quitting)
{
    AeloPoseStand::stop();
    LLFloater::onClose(app_quitting);
}

void LLFloaterAeloPoseStand::draw()
{
    const auto* unavailable = unavailableReason();
    auto* label = getChild<LLTextBox>("status");
    const auto& message = LLTrans::getString(unavailable ? unavailable : status);
    if (label->getText() != message) label->setText(message);
    getChild<LLComboBox>("pose")->setEnabled(!unavailable);
    getChild<LLButton>("play")->setEnabled(!unavailable && !AeloPoseStand::active());
    getChild<LLButton>("stop")->setEnabled(AeloPoseStand::active());
    LLFloater::draw();
}

void LLFloaterAeloPoseStand::playSelected()
{
    if (unavailableReason()) return;
    const auto selected = findPreset(getChild<LLComboBox>("pose")->getValue().asString());
    if (selected == presets.end()) return;
    gSavedSettings.setString("AeloPoseStandPreset", selected->key);
    play(*selected);
}
