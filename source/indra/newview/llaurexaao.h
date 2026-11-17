/** Aelo native animation override. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_AO_H
#define LL_AUREXA_AO_H
#include "llsingleton.h"
#include "lleventtimer.h"
#include "llframetimer.h"
#include "llfloater.h"
#include "llsd.h"
#include "lluuid.h"
#include "llaurexainventoryfetch.h"
#include "llaurexaaopolicy.h"
#include <map>
#include <unordered_map>
#include <vector>
class LLViewerInventoryItem;
class LLAurexaAO final : public LLEventTimer, public LLSingleton<LLAurexaAO>
{
    LLSINGLETON(LLAurexaAO);
public:
    bool tick() override;
    void shutdown();
    static void toolbarClick(LLUICtrl*, const LLSD&);
    bool enabled() const { return mReady && mData["enabled"].asBoolean(); }
    bool ready() const { return mReady; }
    bool writable() const { return mReady && mWritable; }
    bool hasAssignments() const;
    bool suppressDefaultFidgets() const { return enabled() && mState == "Standing" && mPlaying; }
    void setEnabled(bool enabled);
    bool startTypingAnimation();
    bool stopTypingAnimation();
    void importFirestorm();
    bool importing() const { return mImportDeadline>0.; }
    void selectSet(const std::string& name);
    void createSet(std::string name);
    void setOptions(bool cycle, F32 seconds, bool sits, bool random);
    void nextStand(bool previous = false);
    void randomize(const std::string& state);
    size_t choiceCount(const std::string& state) const { return available(state).size(); }
    bool addAnimation(const std::string& state, const LLUUID& inventory_id);
    void removeAnimation(const std::string& state, const LLUUID& inventory_id);
    void selectAnimation(const std::string& state, const LLUUID& inventory_id);
    enum class LinkState { Ready, Loading, Missing, InTrash, Invalid };
    const LLViewerInventoryItem* resolve(const LLUUID& id) const;
    std::string linkLabel(const LLUUID& id) const;
    void refreshLinks(const std::string& state);
    void retryLinks(const std::string& state);
    bool usesInventoryItem(const LLUUID& id) const;
    const LLSD& sets() const { return mData["sets"]; }
    const LLSD& rows(const std::string& state) const { return currentSet()["states"][state]; }
    const LLSD& currentSet() const { return mData["sets"][setName()]; }
    std::string setName() const { return mData["active"].asString(); }
    std::string status() const { return mStatus; }
    std::string saveStatus() const { return mSaveStatus; }
    U32 revision() const { return mRevision; }
private:
    void load();
    void save();
    bool commitSave();
    struct Choice { LLUUID item, asset; };
    LinkState inspect(const LLUUID& id, const LLViewerInventoryItem*& item, LLUUID& fetch) const;
    void stop();
    void tickImport();
    void finishImport(const std::string& error={});
    std::string stateForAvatar();
    std::vector<Choice> available(const std::string& state) const;
    LLSD mData;
    LLUUID mAccount, mSession, mRegion, mTrash, mActiveAsset, mActiveItem;
    LLUUID mTypingAsset,mImportRoot,mImportDiscovery;
    bool mTypingOwned=false;
    AurexaInventory::SubtreeFetch mImportFetch;
    LLSD mImportDraft;
    std::vector<LLUUID> mImportFolders;
    std::unordered_set<LLUUID> mImportRequests;
    F64 mImportDeadline=0.,mImportDiscoveryAt=0.,mImportTargetAt=0.;
    size_t mImportAt=0,mImportMissing=0,mImportUnsupported=0;
    std::string mPath, mState, mStatus = "Log in to configure your AO.", mSaveStatus;
    struct LinkRequest { F64 next = 0.; unsigned attempts = 0; };
    std::unordered_map<LLUUID, LinkRequest> mLinkRequests;
    F64 mNextLinkRequest = 0., mStandSeenAt = -1., mSaveRetryAt = 0., mNextLoad = 0.;
    LLUUID mRememberedStand;
    AurexaAO::PlaybackRecovery mRecovery;
    bool mReady = false, mWritable = false, mOwned = false, mShutdown = false;
    bool mSavePending = false, mPrimaryValid = false, mPlaying = false;
    U32 mRevision = 0;
    std::map<std::string, size_t> mIndices;
    LLFrameTimer mStandTimer;
};

class LLFloaterAurexaAO final : public LLFloater
{
    friend class LLFloaterReg;
public:
    explicit LLFloaterAurexaAO(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type,
                          void* cargo_data, EAcceptance* accept, std::string& tooltip) override;
private:
    void refresh() override;
    void refreshLinks(bool force = false);
    void updateActions();
    std::string selectedState() const;
    U32 mRevision = ~0U;
    bool mBuilt = false;
    F64 mNextLinks = 0.;
    std::vector<std::string> mLinkLabels;
};
#endif
