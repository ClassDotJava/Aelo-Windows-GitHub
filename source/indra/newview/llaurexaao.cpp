/** Aelo native animation override. SPDX-License-Identifier: LGPL-2.1-only
 * Original implementation using the standard viewer inventory and animation APIs.
 */
#include "llviewerprecompiledheaders.h"
#include "llaurexaao.h"
#include "llaurexaaopolicy.h"
#include "llmotion.h"
#include "llaurexapose.h"
#include "llaeloposestand.h"
#include "llagent.h"
#include "llaisapi.h"
#include "llanimationstates.h"
#include "llappviewer.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "lldir.h"
#include "llfile.h"
#include "llfloaterreg.h"
#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llkeyboard.h"
#include "lllineeditor.h"
#include "llscrolllistctrl.h"
#include "llsdserialize.h"
#include "llspinctrl.h"
#include "llstartup.h"
#include "lltextbox.h"
#include "llviewerinventory.h"
#include "llviewerregion.h"
#include "llvoavatarself.h"
#include "llrand.h"
#include <limits>
#include <cmath>

namespace
{
bool hasObjectSource(const LLUUID& asset)
{
    if (!isAgentAvatarValid()) return false;
    const auto& sources = gAgentAvatarp->mAnimationSources;
    return std::any_of(sources.begin(), sources.end(), [&](const auto& source)
        { return source.second == asset && source.first.notNull() && source.first != gAgent.getID(); });
}
}

LLAurexaAO::LLAurexaAO() : LLEventTimer(0.2f) {}

LLAurexaAO::LinkState LLAurexaAO::inspect(const LLUUID& id, const LLViewerInventoryItem*& item, LLUUID& fetch) const
{
    item = nullptr;
    fetch.setNull();
    if (id.isNull()) return LinkState::Invalid;
    LLUUID target = id;
    for (unsigned hop = 0; hop != 8; ++hop)
    {
        const auto* entry = gInventory.getItem(target);
        if (!entry || !entry->isFinished())
        {
            fetch = target;
            const auto request = mLinkRequests.find(target);
            return request != mLinkRequests.end() && request->second.attempts >= 3 &&
                LLFrameTimer::getTotalSeconds() >= request->second.next ? LinkState::Missing : LinkState::Loading;
        }
        if (entry->getIsLinkType())
        {
            const auto next = entry->getLinkedUUID();
            if (next.isNull() || next == target) return LinkState::Invalid;
            target = next;
            continue;
        }
        if (entry->getType() != LLAssetType::AT_ANIMATION || entry->getAssetUUID().isNull() ||
            entry->getPermissions().getOwner() != mAccount) return LinkState::Invalid;
        const auto trash = mTrash;
        if (trash.notNull() && gInventory.isObjectDescendentOf(target, trash))
        {
            item = entry;
            return LinkState::InTrash;
        }
        if (!gInventory.isObjectDescendentOf(target, gInventory.getRootFolderID()))
        {
            // A move or inventory fetch may deliver the item before its parent.
            fetch = target;
            return LinkState::Loading;
        }
        item = entry;
        return LinkState::Ready;
    }
    return LinkState::Invalid;
}

const LLViewerInventoryItem* LLAurexaAO::resolve(const LLUUID& id) const
{
    const LLViewerInventoryItem* item = nullptr;
    LLUUID fetch;
    return inspect(id, item, fetch) == LinkState::Ready ? item : nullptr;
}

std::string LLAurexaAO::linkLabel(const LLUUID& id) const
{
    const LLViewerInventoryItem* item = nullptr;
    LLUUID fetch;
    switch (inspect(id, item, fetch))
    {
        case LinkState::Ready: return item->getName() + (item->getUUID() == mActiveItem && mPlaying ? " · Playing" : "");
        case LinkState::Loading: return "Checking inventory for this animation…";
        case LinkState::Missing: return "Animation not found · check Inventory or retry links";
        case LinkState::InTrash: return item->getName() + " · restore from Trash to use";
        case LinkState::Invalid: return "Unavailable animation link";
    }
    return {};
}

void LLAurexaAO::refreshLinks(const std::string& state)
{
    if (!mReady || !gInventory.isInventoryUsable() || !gAgent.getRegion() ||
        gAgent.getTeleportState() != LLAgent::TELEPORT_NONE) return;
    const auto now = LLFrameTimer::getTotalSeconds();
    if (now < mNextLinkRequest) return;
    const auto& list = rows(state);
    if (!list.isArray()) return;
    unsigned budget = 4;
    for (const auto& row : llsd::inArray(list))
    {
        const LLViewerInventoryItem* item = nullptr;
        LLUUID fetch;
        inspect(row.asUUID(), item, fetch);
        if (fetch.isNull()) continue;
        const auto* cached = gInventory.getItem(fetch);
        if (!cached && !AISAPI::isAvailable())
        {
            // Non-AIS grids use the viewer's ordinary inventory fetch.
            auto& background = LLInventoryModelBackgroundFetch::instance();
            if (!background.inventoryFetchStarted()) background.start();
            if (!background.inventoryFetchCompleted()) continue;
        }
        auto& request = mLinkRequests[fetch];
        if (now < request.next || request.attempts >= 3) continue;
        request.next = now + 8.;
        ++request.attempts;
        if (cached && cached->isFinished())
        {
            const auto& parent = cached->getParentUUID();
            auto& background = LLInventoryModelBackgroundFetch::instance();
            if (parent.notNull()) background.scheduleFolderFetch(parent, true);
            if (!background.inventoryFetchStarted()) background.start();
        }
        else if (cached) LLInventoryModelBackgroundFetch::instance().scheduleItemFetch(fetch, true);
        else if (AISAPI::isAvailable()) AISAPI::FetchItem(fetch, AISAPI::ITEM_TYPE::INVENTORY);
        if (--budget == 0) break;
    }
    if (budget < 4) mNextLinkRequest = now + .75;
}

void LLAurexaAO::retryLinks(const std::string& state)
{
    const auto& list = rows(state);
    if (list.isArray()) for (const auto& row : llsd::inArray(list))
    {
        const LLViewerInventoryItem* item = nullptr;
        LLUUID fetch;
        inspect(row.asUUID(), item, fetch);
        if (fetch.notNull()) mLinkRequests.erase(fetch);
    }
    mNextLinkRequest = 0.;
    refreshLinks(state);
    ++mRevision;
}

std::vector<LLAurexaAO::Choice> LLAurexaAO::available(const std::string& state) const
{
    std::vector<Choice> result;
    const LLSD& list = rows(state);
    if (list.isArray()) for (const auto& value : llsd::inArray(list))
        if (const auto* item = resolve(value.asUUID()))
        {
            const auto& asset = item->getAssetUUID();
            if (std::none_of(result.begin(), result.end(), [&](const Choice& choice){ return choice.asset == asset; }))
                result.push_back({item->getUUID(), asset});
        }
    const auto* preferred = resolve(currentSet()["preferred"][state].asUUID());
    if (preferred)
    {
        const auto found = std::find_if(result.begin(), result.end(), [&](const Choice& choice)
            { return choice.asset == preferred->getAssetUUID(); });
        if (found != result.end()) std::rotate(result.begin(), found, found + 1);
    }
    return result;
}

bool LLAurexaAO::hasAssignments() const
{
    if (!mReady) return false;
    for (const auto* state : AurexaAO::states) if (!available(state).empty()) return true;
    return false;
}

namespace
{
bool readAO(const std::string& path, LLSD& loaded)
{
    llifstream file(path.c_str(), std::ios::binary | std::ios::ate);
    if (!file.is_open() || file.tellg() <= 0 || file.tellg() > 8 * 1024 * 1024) return false;
    file.seekg(0);
    if (LLSDSerialize::fromXML(loaded, file) <= 0 || !loaded.isMap() ||
        loaded["version"].asInteger() != 1 || !loaded["sets"].isMap() || loaded["sets"].size() > 32 ||
        !loaded["sets"].has(loaded["active"].asString())) return false;
    for (const auto& entry : llsd::inMap(loaded["sets"]))
    {
        if (!entry.second.isMap() || !entry.second["states"].isMap()) return false;
        for (const auto* state : AurexaAO::states)
        {
            const auto& rows = entry.second["states"][state];
            if (!rows.isUndefined() && (!rows.isArray() || rows.size() > 200)) return false;
        }
    }
    return true;
}
}

void LLAurexaAO::load()
{
    mReady = false;
    const auto userDir = gDirUtilp->getLindenUserDir();
    mPath = gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aurexa_ao.xml");
    if (userDir.empty() || mPath.empty()) return;
    if (!LLFile::isdir(userDir) && LLFile::mkdir(userDir) != 0)
    {
        mSaveStatus = "Waiting for the local account folder. No AO settings were overwritten.";
        return;
    }
    mData = LLSD::emptyMap();
    mData["version"] = 1;
    mData["enabled"] = false;
    mData["active"] = "Everyday";
    mData["sets"]["Everyday"]["states"] = LLSD::emptyMap();
    mData["sets"]["Everyday"]["cycle"] = true;
    mData["sets"]["Everyday"]["seconds"] = 30.0;
    mData["sets"]["Everyday"]["sits"] = false;
    mReady = mWritable = true;
    mSavePending = false;
    const bool exists = LLFile::isfile(mPath);
    const bool backup = LLFile::isfile(mPath + ".bak");
    const bool legacyTemp = LLFile::isfile(mPath + ".tmp");
    LLSD loaded;
    mPrimaryValid = exists && readAO(mPath, loaded);
    if (mPrimaryValid)
    {
        mData = loaded;
        mSaveStatus = "Loaded the AO saved for this account on this computer.";
    }
    else if ((backup && readAO(mPath + ".bak", loaded)) ||
             (legacyTemp && readAO(mPath + ".tmp", loaded)))
    {
        mData = loaded;
        mSaveStatus = "Restored your saved AO from a local recovery file.";
        mSavePending = true;
        mSaveRetryAt = LLFrameTimer::getTotalSeconds() + 1.;
    }
    else if (exists || backup || legacyTemp)
    {
        mWritable = false;
        mSaveStatus = "Saved AO could not be read. The files were preserved.";
    }
    else mSaveStatus = "Sets are saved for this account on this computer.";
    if (mPrimaryValid && !backup) { mSavePending = true; mSaveRetryAt = LLFrameTimer::getTotalSeconds() + 2.; }
    mStatus = enabled() ? "AO on · checking saved animations" : "AO is off.";
    ++mRevision;
}

bool LLAurexaAO::commitSave()
{
    if (!writable() || mPath.empty()) return false;
    const auto temporary = mPath + "." + LLUUID::generateNewID().asString() + ".tmp";
    llofstream file(temporary.c_str(), std::ios::binary);
    bool ok = file.is_open();
    if (ok)
    {
        const auto written = LLSDSerialize::toPrettyXML(mData, file);
        file.flush();
        ok = written > 0 && file.good();
        file.close();
        ok = ok && !file.fail();
    }
    const auto backup = mPath + ".bak";
    if (ok && (mPrimaryValid || !LLFile::isfile(backup)))
    {
        const auto staged = temporary + ".bak";
        const auto& source = mPrimaryValid && LLFile::isfile(mPath) ? mPath : temporary;
        ok = LLFile::copy(source, staged) && LLFile::rename(staged, backup) == 0;
        if (!ok) LLFile::remove(staged);
    }
    ok = ok && LLFile::rename(temporary, mPath) == 0;
    if (!ok) LLFile::remove(temporary);
    else mPrimaryValid = true;
    mSavePending = !ok;
    mSaveRetryAt = LLFrameTimer::getTotalSeconds() + 5.;
    mSaveStatus = ok ? "Saved on this computer." : "AO settings could not be saved yet. Aelo will retry.";
    if (!ok) LL_WARNS("AeloAO") << "Could not persist AO settings; retry scheduled." << LL_ENDL;
    return ok;
}

void LLAurexaAO::save()
{
    ++mRevision;
    commitSave();
}

void LLAurexaAO::stop()
{
    // Only stop an animation this engine started. Never reset all animations,
    // revoke permissions or stop arbitrary furniture/HUD/gesture animations.
    if (mOwned && mActiveAsset.notNull() && mAccount == gAgent.getID() && mSession == gAgent.getSessionID() &&
        !hasObjectSource(mActiveAsset))
    {
        if (mActiveAsset==mTypingAsset) mTypingOwned=true;
        else
        {
            if (gAgent.getRegion() && !gDisconnected) gAgent.sendAnimationRequest(mActiveAsset, ANIM_REQUEST_STOP);
            if (isAgentAvatarValid()) gAgentAvatarp->stopMotion(mActiveAsset);
        }
    }
    mActiveAsset.setNull(); mActiveItem.setNull(); mOwned = mPlaying = false; mRecovery = {};
}

void LLAurexaAO::shutdown()
{
    if (mSavePending) commitSave();
    stopTypingAnimation(); stop(); mShutdown = true; mReady = false;
}

bool LLAurexaAO::startTypingAnimation()
{
    if (!enabled() || mShutdown || mAccount!=gAgent.getID() || !isAgentAvatarValid()
        || !gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE
        || AurexaPose::movementLocked() || AeloPoseStand::active()) return false;
    refreshLinks("Typing");
    const auto choices=available("Typing");
    if (choices.empty()) return false;
    mTypingAsset=choices[mIndices["Typing"]%choices.size()].asset;
    mTypingOwned=mTypingAsset!=mActiveAsset && !gAgentAvatarp->mSignaledAnimations.count(mTypingAsset);
    if (mTypingOwned) gAgent.sendAnimationRequest(mTypingAsset,ANIM_REQUEST_START);
    return true;
}

bool LLAurexaAO::stopTypingAnimation()
{
    if (mTypingAsset.isNull()) return false;
    const auto asset=mTypingAsset;
    mTypingAsset.setNull();
    if (mTypingOwned && mAccount==gAgent.getID() && mSession==gAgent.getSessionID() && !hasObjectSource(asset))
    {
        if (asset==mActiveAsset) mOwned=true;
        else
        {
            if (gAgent.getRegion() && !gDisconnected) gAgent.sendAnimationRequest(asset,ANIM_REQUEST_STOP);
            if (isAgentAvatarValid()) gAgentAvatarp->stopMotion(asset);
        }
    }
    mTypingOwned=false;
    return true;
}

std::string LLAurexaAO::stateForAvatar()
{
    const auto& animations = gAgentAvatarp->mSignaledAnimations;
    auto has = [&](const LLUUID& id) { return animations.count(id) != 0; };
    std::set<std::string> states;
    auto add = [&](const char* state, bool yes) { if (yes) states.insert(state); };
    add("Standing", has(ANIM_AGENT_STAND) || has(ANIM_AGENT_STAND_1) || has(ANIM_AGENT_STAND_2) || has(ANIM_AGENT_STAND_3) || has(ANIM_AGENT_STAND_4));
    add("Walking", has(ANIM_AGENT_WALK) || has(ANIM_AGENT_WALK_NEW) || has(ANIM_AGENT_FEMALE_WALK) || has(ANIM_AGENT_FEMALE_WALK_NEW));
    add("Running", has(ANIM_AGENT_RUN) || has(ANIM_AGENT_RUN_NEW) || has(ANIM_AGENT_FEMALE_RUN_NEW));
    add("Sitting", has(ANIM_AGENT_SIT) || has(ANIM_AGENT_SIT_FEMALE) || has(ANIM_AGENT_SIT_GENERIC));
    add("Ground sitting", has(ANIM_AGENT_SIT_GROUND) || has(ANIM_AGENT_SIT_GROUND_CONSTRAINED));
    add("Crouching", has(ANIM_AGENT_CROUCH)); add("Crouch walking", has(ANIM_AGENT_CROUCHWALK));
    add("Flying", has(ANIM_AGENT_FLY) || has(ANIM_AGENT_FLYSLOW)); add("Hovering", has(ANIM_AGENT_HOVER));
    add("Flying up", has(ANIM_AGENT_HOVER_UP)); add("Flying down", has(ANIM_AGENT_HOVER_DOWN));
    add("Jumping", has(ANIM_AGENT_JUMP)); add("Falling", has(ANIM_AGENT_FALLDOWN));
    add("Landing", has(ANIM_AGENT_LAND) || has(ANIM_AGENT_STANDUP)); add("Pre-jump", has(ANIM_AGENT_PRE_JUMP));
    add("Turning left", has(ANIM_AGENT_TURNLEFT)); add("Turning right", has(ANIM_AGENT_TURNRIGHT));
    const bool seated = gAgentAvatarp->isSitting();
    const bool suspended = gAgent.getAFK() || has(ANIM_AGENT_AWAY) || has(ANIM_AGENT_CUSTOMIZE) || has(ANIM_AGENT_CUSTOMIZE_DONE);
    const F64 now = LLFrameTimer::getTotalSeconds();
    const auto state = AurexaAO::chooseState(states, seated, currentSet()["sits"].asBoolean(), suspended);
    if (!state.empty() || seated || suspended) mStandSeenAt = state == "Standing" ? now : -1.;
    const bool canStand = !seated && !suspended && !gAgent.getFlying() && !gAgentAvatarp->mInAir;
    if (state.empty() && mStandSeenAt >= 0. &&
        AurexaAO::holdStanding(mState == "Standing", !states.empty(), canStand, now - mStandSeenAt)) return "Standing";
    return state;
}

bool LLAurexaAO::tick()
{
    if (mShutdown) return false;
    if (gDisconnected || LLStartUp::getStartupState() != STATE_STARTED || gAgent.getID().isNull())
    { stopTypingAnimation(); stop(); mState.clear(); mStandSeenAt = -1.; return false; }
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (mAccount != gAgent.getID() || mSession != gAgent.getSessionID())
    {
        if (mSavePending) commitSave();
        stopTypingAnimation(); stop(); mImportDeadline=0.;
        mAccount = gAgent.getID(); mSession = gAgent.getSessionID();
        mReady = mWritable = mSavePending = false;
        mRegion.setNull(); mTrash.setNull(); mIndices.clear(); mState.clear(); mRememberedStand.setNull();
        mStandSeenAt = -1.; mNextLoad = mNextLinkRequest = 0.; mLinkRequests.clear();
    }
    if (!mReady && now >= mNextLoad)
    {
        mNextLoad = now + 2.;
        load();
    }
    if (!mReady) return false;
    if (mSavePending && now >= mSaveRetryAt) commitSave();
    if (!gInventory.isInventoryUsable() || !isAgentAvatarValid() || !gAgent.getRegion() ||
        gAgent.getTeleportState() != LLAgent::TELEPORT_NONE)
    {
        stopTypingAnimation(); stop(); mState.clear(); mStandSeenAt = -1.;
        mStatus = "AO paused while connecting to the region.";
        return false;
    }
    if (mTrash.isNull()) mTrash = gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
    if (mRegion != gAgent.getRegion()->getRegionID())
    {
        stopTypingAnimation(); stop(); mRegion = gAgent.getRegion()->getRegionID();
        mState.clear(); mStandSeenAt = -1.; mLinkRequests.clear(); mNextLinkRequest = 0.;
    }
    if (importing()) tickImport();
    if (!enabled()) { stop(); mStatus = "AO is off."; return false; }
    if (AurexaPose::movementLocked() || AeloPoseStand::active())
    { stopTypingAnimation(); stop(); mState.clear(); mStandSeenAt = -1.; mStatus = "Paused while posing."; return false; }
    const std::string state = stateForAvatar();
    const bool changed = state != mState;
    if (changed)
    {
        mState = state;
        mStandTimer.reset();
        // Keep ownership if adjacent states deliberately share the same asset.
        if (!AurexaAO::repeatable(state)) stop();
    }
    if (state.empty()) { stop(); mStatus = "AO on / paused for this avatar state."; return false; }
    refreshLinks(state);
    const auto choices = available(state);
    if (choices.empty())
    {
        stop();
        const auto& assignments = rows(state);
        bool loading = false;
        if (assignments.isArray()) for (const auto& row : llsd::inArray(assignments))
        {
            const LLViewerInventoryItem* item = nullptr;
            LLUUID fetch;
            if (inspect(row.asUUID(), item, fetch) == LinkState::Loading) { loading = true; break; }
        }
        mStatus = !assignments.size() ? "AO on / " + state + " uses the standard animation."
            : loading ? "AO on / " + state + " · checking saved inventory animations."
                      : "AO on / " + state + " · see animation list for items to restore or retry.";
        return false;
    }
    auto& index = mIndices[state];
    index %= choices.size();
    const auto& keep = changed && state == "Standing" ? mRememberedStand : mActiveAsset;
    const auto current = std::find_if(choices.begin(), choices.end(), [&](const Choice& choice){ return choice.asset == keep; });
    if (current != choices.end()) index = static_cast<size_t>(current - choices.begin());
    const bool cycling = state == "Standing" && choices.size() > 1 && currentSet()["cycle"].asBoolean();
    const auto next = [&]
    {
        index = currentSet()["random"].asBoolean()
            ? AurexaAO::randomIndex(index, choices.size(), ll_rand(S32(choices.size() - 1)))
            : AurexaAO::cycleIndex(index, choices.size(), false);
        mStandTimer.reset();
    };
    if (cycling && mActiveAsset.notNull() && !changed && mStandTimer.getElapsedTimeF32() >= llclamp(F32(currentSet()["seconds"].asReal()), 5.f, 300.f))
        next();
    const auto begin = [&](const Choice& choice)
    {
        stop();
        mActiveItem = choice.item;
        mActiveAsset = choice.asset;
        mRecovery.start(now);
        if (state == "Standing") mStandTimer.reset();
        mOwned = choice.asset != mTypingAsset && !gAgentAvatarp->mSignaledAnimations.count(choice.asset);
        if (mOwned) gAgent.sendAnimationRequest(choice.asset, ANIM_REQUEST_START);
    };
    if (choices[index].asset != mActiveAsset) begin(choices[index]);
    else mActiveItem = choices[index].item;
    auto* motion = gAgentAvatarp->findMotion(mActiveAsset);
    const bool running = mPlaying = motion && gAgentAvatarp->isMotionActive(mActiveAsset) && !motion->isStopped();
    const bool oneShot = motion && !motion->getLoop();
    const bool signaled = gAgentAvatarp->mSignaledAnimations.count(mActiveAsset) != 0;
    if (!mOwned && !running && !signaled && mActiveAsset != mTypingAsset && AurexaAO::repeatable(state) &&
        !hasObjectSource(mActiveAsset))
    {
        // Another source used this asset first and has now stopped it.
        mOwned = true;
        mRecovery.start(now);
        gAgent.sendAnimationRequest(mActiveAsset, ANIM_REQUEST_START);
    }
    mStatus = "AO on / " + state;
    if (running && state == "Standing") mRememberedStand = mActiveAsset;
    if (mRecovery.observe(now, running, mOwned && !hasObjectSource(mActiveAsset) && AurexaAO::repeatable(state), oneShot))
    {
        if (cycling && ((mRecovery.played && oneShot) || mRecovery.failures >= 3))
        {
            next();
            begin(choices[index]);
        }
        else
        {
            gAgent.sendAnimationRequest(mActiveAsset, ANIM_REQUEST_START);
            // An ended local motion can still be on the last server signal.
            // Restart it only while the simulator still acknowledges our START.
            if (motion && signaled)
                gAgentAvatarp->startMotion(mActiveAsset);
        }
        mStatus += " / recovering animation";
    }
    else if (!running && AurexaAO::repeatable(state))
        mStatus += mOwned ? " / waiting for animation" : " / animation is controlled externally";
    return false;
}

void LLAurexaAO::setEnabled(bool value)
{
    if (!writable()) return;
    if (value && std::none_of(AurexaAO::states.begin(), AurexaAO::states.end(),
        [&](const char* state){ return rows(state).size() > 0; }))
    { mStatus = "Add an inventory animation to a movement first."; return; }
    stopTypingAnimation(); stop(); mState.clear(); mStandSeenAt = -1.; mData["enabled"] = value; save(); tick();
}

void LLAurexaAO::toolbarClick(LLUICtrl*, const LLSD&)
{
    auto& ao = instance(); ao.tick();
    // Normal click toggles the window; closing it does not stop animations.
    // Keep quick on/off as an explicit modifier action.
    if (gKeyboard && (gKeyboard->currentMask(true) & MASK_SHIFT) && ao.writable() && (ao.enabled() || ao.hasAssignments()))
        ao.setEnabled(!ao.enabled());
    else LLFloaterReg::toggleInstance("aurexa_ao");
}

void LLAurexaAO::selectSet(const std::string& name)
{
    if (!writable() || !sets().has(name)) return;
    stopTypingAnimation(); stop(); mState.clear(); mRememberedStand.setNull(); mIndices.clear(); mData["active"] = name; save(); tick();
}

void LLAurexaAO::createSet(std::string name)
{
    LLStringUtil::trim(name);
    if (!writable() || name.empty()) return;
    if (name.size() > 48 || sets().size() >= 32 || sets().has(name))
    { mSaveStatus = "Use a unique name (48 characters max, 32 sets max)."; return; }
    mData["sets"][name]["states"] = LLSD::emptyMap();
    mData["sets"][name]["cycle"] = true; mData["sets"][name]["seconds"] = 30.0; mData["sets"][name]["sits"] = false;
    selectSet(name);
}

void LLAurexaAO::setOptions(bool cycle, F32 seconds, bool sits, bool random)
{
    if (!writable()) return;
    auto& set = mData["sets"][setName()];
    set["cycle"] = cycle; set["seconds"] = llclamp(seconds, 5.f, 300.f); set["sits"] = sits;
    set["random"] = random;
    mStandTimer.reset(); save(); tick();
}

void LLAurexaAO::nextStand(bool previous)
{
    const auto count = available("Standing").size();
    if (count < 2) return;
    mIndices["Standing"] = AurexaAO::cycleIndex(mIndices["Standing"], count, previous);
    mStandTimer.reset();
    mRememberedStand.setNull();
    if (mState == "Standing") stop();
}

void LLAurexaAO::randomize(const std::string& state)
{
    if (!writable() || !AurexaAO::validState(state)) return;
    const auto count = available(state).size();
    if (count < 2) return;
    mIndices[state] = AurexaAO::randomIndex(mIndices[state], count, ll_rand(S32(count - 1)));
    if (state == "Standing") { mStandTimer.reset(); mRememberedStand.setNull(); }
    // Never force the avatar into a different movement, or enable a disabled AO.
    if (mState == state) stop();
    ++mRevision;
}

bool LLAurexaAO::addAnimation(const std::string& state, const LLUUID& id)
{
    if (!writable() || !AurexaAO::validState(state)) return false;
    const auto* item = resolve(id); if (!item) return false;
    auto& list = mData["sets"][setName()]["states"][state];
    if (!list.isArray()) list = LLSD::emptyArray();
    if (list.size() >= 200) return false;
    for (const auto& row : llsd::inArray(list)) if (row.asUUID() == item->getUUID()) return false;
    list.append(item->getUUID()); save(); return true;
}

void LLAurexaAO::removeAnimation(const std::string& state, const LLUUID& id)
{
    if (!writable() || !AurexaAO::validState(state)) return;
    LLSD keep = LLSD::emptyArray();
    const auto list = rows(state);
    if (list.isArray()) for (const auto& row : llsd::inArray(list)) if (row.asUUID() != id) keep.append(row);
    auto& set = mData["sets"][setName()];
    const LLSD& preferred = static_cast<const LLSD&>(set)["preferred"];
    if (preferred[state].asUUID() == id) set["preferred"].erase(state);
    set["states"][state] = keep;
    if (state == mState) stop();
    if (state == "Standing") mRememberedStand.setNull();
    mIndices[state] = 0; save(); tick();
}

void LLAurexaAO::selectAnimation(const std::string& state, const LLUUID& id)
{
    const auto* item = resolve(id); if (!writable() || !item || !AurexaAO::validState(state)) return;
    const auto choices = available(state);
    for (size_t n = 0; n < choices.size(); ++n) if (choices[n].asset == item->getAssetUUID())
    {
        mData["sets"][setName()]["preferred"][state] = item->getUUID();
        if (state == "Standing") mRememberedStand.setNull();
        mIndices[state] = 0; mStandTimer.reset(); if (state == mState) stop(); save(); tick(); break;
    }
}

namespace
{
std::vector<std::string> firestormFolderParts(const std::string& name)
{
    std::vector<std::string> parts;
    for (size_t start=0;start<=name.size();)
    {
        const auto next=name.find(':',start);
        parts.push_back(name.substr(start,next==std::string::npos?next:next-start));
        if (next==std::string::npos) break;
        start=next+1;
    }
    return parts;
}

LLUUID namedChild(const LLUUID& parent,const std::string& name,bool& duplicate)
{
    LLInventoryModel::cat_array_t* folders=nullptr;
    LLInventoryModel::item_array_t* items=nullptr;
    gInventory.getDirectDescendentsOf(parent,folders,items);
    LLUUID found;
    if (folders)
        for (const auto& folder : *folders)
            if (folder && LLStringUtil::compareInsensitive(folder->getName(),name)==0)
            {
                if (found.notNull()) duplicate=true;
                found=folder->getUUID();
            }
    return found;
}
}

bool LLAurexaAO::usesInventoryItem(const LLUUID& id) const
{
    if (!mReady || mAccount != gAgent.getID() || mSession != gAgent.getSessionID() || id.isNull() || !sets().isMap())
        return false;
    for (const auto& set : llsd::inMap(sets()))
        for (const char* state : AurexaAO::states)
        {
            const auto& assignments = set.second["states"][state];
            if (!assignments.isArray()) continue;
            for (const auto& row : llsd::inArray(assignments))
            {
                const auto saved = row.asUUID();
                if (saved == id) return true;
                if (const auto* item = gInventory.getItem(saved); item && item->getIsLinkType() && item->getLinkedUUID() == id)
                    return true;
            }
        }
    return false;
}

void LLAurexaAO::importFirestorm()
{
    if (!writable() || importing()) return;
    if (sets().size()>=32)
    {
        mSaveStatus="The AO has reached its 32-set limit.";
        return;
    }
    mImportRoot.setNull();
    mImportDiscovery.setNull();
    mImportFetch={};
    mImportFolders.clear();
    mImportRequests.clear();
    mImportDraft=LLSD::emptyArray();
    mImportAt=mImportMissing=mImportUnsupported=0;
    mImportDiscoveryAt=mImportTargetAt=0.;
    mImportDeadline=LLFrameTimer::getTotalSeconds()+120.;
    mSaveStatus="Finding Firestorm's saved AO sets…";
    ++mRevision;
}

void LLAurexaAO::tickImport()
{
    const auto now=LLFrameTimer::getTotalSeconds();
    if (now>=mImportDeadline)
    {
        finishImport("Some Firestorm folders were still loading. Open Import Firestorm again to pick up the remaining sets.");
        return;
    }
    if (mImportRoot.isNull())
    {
        bool duplicate=false;
        const auto personal=gInventory.getRootFolderID();
        if (personal.isNull()) return;
        const auto firestorm=namedChild(personal,"#Firestorm",duplicate);
        const auto ao=firestorm.notNull()?namedChild(firestorm,"#AO",duplicate):LLUUID::null;
        if (duplicate) { finishImport("More than one Firestorm AO folder was found. Keep one #Firestorm / #AO folder and try again."); return; }
        if (ao.isNull())
        {
            const auto parent=firestorm.isNull()?personal:firestorm;
            if (parent!=mImportDiscovery)
            {
                mImportDiscovery=parent;
                mImportDiscoveryAt=now+12.;
                LLInventoryModelBackgroundFetch::instance().scheduleFolderFetch(parent,true);
            }
            else if (now>=mImportDiscoveryAt && gInventory.isCategoryComplete(parent))
                finishImport("No saved Firestorm AO sets were found under #Firestorm / #AO.");
            return;
        }
        mImportRoot=ao;
        mImportFetch.open(ao,now,true);
        mImportDiscoveryAt=now+3.;
        mSaveStatus="Loading Firestorm AO folders and animation links…";
    }

    mImportFetch.tick(now);
    if (mImportFetch.pending()) return;
    if (mImportFolders.empty())
    {
        LLInventoryModel::cat_array_t* folders=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        gInventory.getDirectDescendentsOf(mImportRoot,folders,items);
        if (folders)
            for (const auto& folder : *folders) if (folder) mImportFolders.push_back(folder->getUUID());
        if (mImportFolders.empty())
        {
            if (now>=mImportDiscoveryAt) finishImport("The Firestorm AO folder has no saved sets.");
            return;
        }
    }
    if (mImportAt>=mImportFolders.size() || sets().size()+mImportDraft.size()>=32)
    {
        finishImport(mImportAt<mImportFolders.size()?"The AO reached its 32-set limit.":std::string());
        return;
    }

    const auto source=mImportFolders[mImportAt];
    const auto* folder=gInventory.getCategory(source);
    const auto advance=[this] { ++mImportAt; mImportTargetAt=0.; mImportRequests.clear(); };
    if (!folder || folder->getParentUUID()!=mImportRoot) { advance(); return; }
    for (const auto& entry : llsd::inMap(sets()))
        if (entry.second["firestorm_source"].asUUID()==source) { advance(); return; }

    const auto options=firestormFolderParts(folder->getName());
    LLSD draft;
    draft["name"]=options.front();
    draft["firestorm_source"]=source;
    draft["states"]=LLSD::emptyMap();
    draft["sits"]=std::find(options.begin()+1,options.end(),"SO")!=options.end();
    draft["cycle"]=false;
    draft["random"]=false;
    draft["seconds"]=30.;

    LLInventoryModel::cat_array_t* states=nullptr;
    LLInventoryModel::item_array_t* items=nullptr;
    gInventory.getDirectDescendentsOf(source,states,items);
    size_t missing=0, unsupported=0, requested=0;
    bool waiting=false;
    if (mImportTargetAt==0.) mImportTargetAt=now+12.;
    if (states)
        for (const auto& state : *states)
        {
            if (!state) continue;
            const auto movement=AurexaAO::firestormState(state->getName());
            LLInventoryModel::cat_array_t* layers=nullptr;
            LLInventoryModel::item_array_t* animations=nullptr;
            gInventory.getDirectDescendentsOf(state->getUUID(),layers,animations);
            if (movement.empty())
            {
                if ((layers && !layers->empty()) || (animations && !animations->empty())) ++unsupported;
                continue;
            }
            if (layers) unsupported+=layers->size();
            if (movement=="Standing")
            {
                const auto parts=firestormFolderParts(state->getName());
                for (auto option=parts.begin()+1;option!=parts.end();++option)
                {
                    if (*option=="CY") draft["cycle"]=true;
                    else if (*option=="RN") draft["random"]=true;
                    else if (option->starts_with("CT"))
                    {
                        F32 seconds=0.f;
                        if (LLStringUtil::convertToF32(option->substr(2),seconds) && std::isfinite(seconds))
                            draft["seconds"]=llclamp(seconds,5.f,300.f);
                    }
                }
            }
            if (!animations) continue;
            std::vector<std::pair<S32,LLUUID>> sorted;
            for (const auto& animation : *animations)
            {
                if (!animation || (animation->getActualType()!=LLAssetType::AT_LINK
                    && animation->getActualType()!=LLAssetType::AT_ANIMATION)) continue;
                if (const auto* item=resolve(animation->getUUID()))
                {
                    S32 order=std::numeric_limits<S32>::max();
                    S32 position=0;
                    if (LLStringUtil::convertToS32(animation->getActualDescription(),position) && position>=0) order=position;
                    sorted.emplace_back(order,item->getUUID());
                    continue;
                }
                const auto id=animation->getLinkedUUID();
                const auto* target=gInventory.getItem(id);
                if (id.notNull() && (!target || !target->isFinished()) && now<mImportTargetAt)
                {
                    if (target || AISAPI::isAvailable())
                    {
                        waiting=true;
                        if (requested<8 && mImportRequests.insert(id).second)
                        {
                            if (target) LLInventoryModelBackgroundFetch::instance().scheduleItemFetch(id,true);
                            else AISAPI::FetchItem(id,AISAPI::ITEM_TYPE::INVENTORY);
                            ++requested;
                        }
                    }
                }
                ++missing;
            }
            std::stable_sort(sorted.begin(),sorted.end(),[](const auto& a,const auto& b){return a.first<b.first;});
            auto& out=draft["states"][movement];
            if (!out.isArray()) out=LLSD::emptyArray();
            std::unordered_set<LLUUID> seen;
            for (const auto& id : llsd::inArray(out)) seen.insert(id.asUUID());
            for (const auto& [position,id] : sorted)
            {
                if (!seen.insert(id).second) continue;
                if (out.size()>=200) {++missing;continue;}
                out.append(id);
            }
        }
    if (waiting) return;
    mImportMissing+=missing;
    mImportUnsupported+=unsupported;
    bool assigned=false;
    for (const auto& row : llsd::inMap(draft["states"])) assigned=assigned || row.second.size()>0;
    if (assigned) mImportDraft.append(draft);
    advance();
    mSaveStatus=llformat("Reading Firestorm sets · %u of %u",U32(mImportAt),U32(mImportFolders.size()));
}

void LLAurexaAO::finishImport(const std::string& error)
{
    mImportDeadline=0.;
    size_t imported=0;
    for (auto set : llsd::inArray(mImportDraft))
    {
        if (sets().size()>=32) break;
        auto base=set["name"].asString();
        set.erase("name");
        LLStringUtil::trim(base);
        if (base.empty()) base="Firestorm AO";
        auto name=utf8str_truncate(base,48);
        for (size_t attempt=1;sets().has(name);++attempt)
        {
            const auto suffix=attempt==1?std::string(" (Firestorm)"):" (Firestorm "+std::to_string(attempt)+")";
            name=utf8str_truncate(base,48-S32(suffix.size()))+suffix;
        }
        mData["sets"][name]=set;
        ++imported;
    }
    mImportDraft.clear();
    mImportFetch={};
    if (imported) save();
    else ++mRevision;
    const bool saved = !mSavePending;
    mSaveStatus=imported?llformat("Imported %u Firestorm sets.",U32(imported)):
        error.empty()?"No new Firestorm sets with supported animations to import.":error;
    if (mImportMissing) mSaveStatus+=llformat(" %u animation entries unavailable.",U32(mImportMissing));
    if (mImportUnsupported) mSaveStatus+=llformat(" %u unsupported states or layers skipped.",U32(mImportUnsupported));
    if (imported && !error.empty()) mSaveStatus+=" "+error;
    if (imported && !saved) mSaveStatus+=" Saving failed for now; Aelo will retry.";
}

bool LLFloaterAurexaAO::postBuild()
{
    auto refresh_after = [this](LLUICtrl*, const LLSD&) { refresh(); };
    getChild<LLComboBox>("movement")->setCommitCallback(refresh_after);
    getChild<LLComboBox>("ao_set")->setCommitCallback([this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().selectSet(getChild<LLComboBox>("ao_set")->getValue().asString()); refresh();
    });
    getChild<LLCheckBoxCtrl>("ao_enabled")->setCommitCallback([this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().setEnabled(getChild<LLCheckBoxCtrl>("ao_enabled")->get()); refresh();
    });
    auto options = [this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().setOptions(getChild<LLCheckBoxCtrl>("cycle_stands")->get(),
            F32(getChild<LLSpinCtrl>("stand_seconds")->getValue().asReal()), getChild<LLCheckBoxCtrl>("override_sits")->get(),
            getChild<LLCheckBoxCtrl>("random_stands")->get());
        refresh();
    };
    getChild<LLCheckBoxCtrl>("cycle_stands")->setCommitCallback(options);
    getChild<LLCheckBoxCtrl>("random_stands")->setCommitCallback(options);
    getChild<LLButton>("randomize")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().randomize(selectedState()); refresh();
    });
    getChild<LLSpinCtrl>("stand_seconds")->setCommitCallback(options);
    getChild<LLCheckBoxCtrl>("override_sits")->setCommitCallback(options);
    getChild<LLButton>("previous_stand")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLAurexaAO::instance().nextStand(true); });
    getChild<LLButton>("next_stand")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLAurexaAO::instance().nextStand(); });
    getChild<LLButton>("new_set")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().createSet(getChild<LLLineEditor>("set_name")->getText()); refresh();
    });
    getChild<LLButton>("open_inventory")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("inventory"); });
    getChild<LLButton>("import_firestorm")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().importFirestorm(); refresh();
    });
    getChild<LLButton>("remove")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().removeAnimation(selectedState(), getChild<LLScrollListCtrl>("animations")->getValue().asUUID()); refresh();
    });
    getChild<LLButton>("use_selected")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().selectAnimation(selectedState(), getChild<LLScrollListCtrl>("animations")->getValue().asUUID());
    });
    getChild<LLButton>("retry_links")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        LLAurexaAO::instance().retryLinks(selectedState()); refreshLinks(true);
    });
    auto* list = getChild<LLScrollListCtrl>("animations");
    list->setCommitOnSelectionChange(true);
    list->setCommitCallback([this](LLUICtrl*, const LLSD&) { updateActions(); });
    mBuilt = true; refresh(); return true;
}

std::string LLFloaterAurexaAO::selectedState() const
{
    return getChild<LLComboBox>("movement")->getValue().asString();
}

void LLFloaterAurexaAO::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key); LLAurexaAO::instance().tick(); refresh();
    // Keep saved positions visible after a screen/resolution change.
    if (gFloaterView) gFloaterView->adjustToFitScreen(this, false);
}

void LLFloaterAurexaAO::draw()
{
    if (mBuilt)
    {
        auto& ao = LLAurexaAO::instance();
        if (ao.revision() != mRevision) refresh();
        else if (LLFrameTimer::getTotalSeconds() >= mNextLinks) refreshLinks();
        getChild<LLTextBox>("ao_status")->setText(std::string(ao.status()));
        getChild<LLTextBox>("ao_status")->setToolTip(ao.status());
        getChild<LLTextBox>("save_status")->setText(std::string(ao.saveStatus()));
        getChild<LLTextBox>("save_status")->setToolTip(ao.saveStatus());
    }
    LLFloater::draw();
}

void LLFloaterAurexaAO::refresh()
{
    if (!mBuilt) return;
    auto& ao = LLAurexaAO::instance(); mRevision = ao.revision();
    auto* sets = getChild<LLComboBox>("ao_set"); sets->removeall();
    if (ao.sets().isMap()) for (const auto& entry : llsd::inMap(ao.sets())) sets->add(entry.first, entry.first);
    sets->setValue(ao.setName());
    getChild<LLCheckBoxCtrl>("ao_enabled")->set(ao.enabled());
    getChild<LLCheckBoxCtrl>("ao_enabled")->setEnabled(ao.writable());
    getChild<LLButton>("import_firestorm")->setEnabled(ao.writable() && !ao.importing());
    getChild<LLCheckBoxCtrl>("cycle_stands")->set(ao.currentSet()["cycle"].asBoolean());
    getChild<LLCheckBoxCtrl>("random_stands")->set(ao.currentSet()["random"].asBoolean());
    getChild<LLCheckBoxCtrl>("random_stands")->setEnabled(ao.writable());
    getChild<LLCheckBoxCtrl>("override_sits")->set(ao.currentSet()["sits"].asBoolean());
    getChild<LLSpinCtrl>("stand_seconds")->set(llclamp(F32(ao.currentSet()["seconds"].asReal()), 5.f, 300.f));
    for (const auto* name : {"ao_set", "movement", "cycle_stands", "stand_seconds", "override_sits", "new_set", "set_name"})
        getChild<LLUICtrl>(name)->setEnabled(ao.writable());
    refreshLinks(true);
}

void LLFloaterAurexaAO::refreshLinks(bool force)
{
    auto& ao = LLAurexaAO::instance();
    const auto state = selectedState();
    ao.refreshLinks(state);
    mNextLinks = LLFrameTimer::getTotalSeconds() + .5;
    std::vector<std::string> labels;
    const auto& rows = ao.rows(state);
    if (rows.isArray()) for (const auto& row : llsd::inArray(rows)) labels.push_back(ao.linkLabel(row.asUUID()));
    if (!force && labels == mLinkLabels) return;
    mLinkLabels = std::move(labels);
    auto* list = getChild<LLScrollListCtrl>("animations");
    const LLUUID selection = list->getValue().asUUID();
    const S32 scroll = list->getScrollPos();
    list->deleteAllItems();
    size_t index = 0;
    if (rows.isArray()) for (const auto& row : llsd::inArray(rows))
        list->addSimpleElement(mLinkLabels[index++], ADD_BOTTOM, LLSD(row.asUUID()));
    if (selection.notNull()) list->selectByID(selection);
    list->setScrollPos(scroll);
    updateActions();
}

void LLFloaterAurexaAO::updateActions()
{
    auto& ao = LLAurexaAO::instance();
    auto* list = getChild<LLScrollListCtrl>("animations");
    getChild<LLButton>("remove")->setEnabled(ao.writable() && list->getFirstSelected());
    getChild<LLButton>("use_selected")->setEnabled(ao.writable() && ao.resolve(list->getValue().asUUID()));
    getChild<LLButton>("randomize")->setEnabled(ao.writable() && ao.choiceCount(selectedState()) > 1);
    getChild<LLButton>("retry_links")->setEnabled(ao.ready() && ao.rows(selectedState()).size() > 0);
    const bool multiple = ao.writable() && ao.choiceCount("Standing") > 1;
    getChild<LLButton>("next_stand")->setEnabled(multiple);
    getChild<LLButton>("previous_stand")->setEnabled(multiple);
}

bool LLFloaterAurexaAO::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type,
                                        void* cargo_data, EAcceptance* accept, std::string& tooltip)
{
    const LLView* zone = getChild<LLView>("drop_zone");
    if (!zone->getRect().pointInRect(x, y))
        return LLFloater::handleDragAndDrop(x, y, mask, drop, cargo_type, cargo_data, accept, tooltip);
    *accept = ACCEPT_NO;
    auto& ao = LLAurexaAO::instance();
    if (cargo_type != DAD_ANIMATION || !cargo_data || !ao.writable())
    { tooltip = "Drop animation items from your own inventory here."; return true; }
    const auto* item = static_cast<LLInventoryItem*>(cargo_data);
    if (const auto* own = gInventory.getItem(item->getUUID()); own && !own->isFinished())
    { tooltip = "Loading this animation, hold on a moment."; return true; }
    if (!ao.resolve(item->getUUID())) { tooltip = "Use an animation from your inventory, outside Trash."; return true; }
    *accept = ACCEPT_YES_COPY_MULTI;
    tooltip = "Add to " + selectedState() + "; original inventory item stays in place.";
    if (drop) { ao.addAnimation(selectedState(), item->getUUID()); refresh(); }
    return true;
}
