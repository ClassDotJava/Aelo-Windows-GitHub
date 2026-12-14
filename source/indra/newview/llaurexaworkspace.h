/** Aelo everyday workspace. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_WORKSPACE_H
#define LL_AUREXA_WORKSPACE_H
#include "llfloater.h"
#include "llinventoryobserver.h"
#include "llframetimer.h"
#include "llaurexaviewcontrols.h"
#include <boost/signals2/connection.hpp>
#include <array>
#include <vector>
#include <map>
class LLFloaterAurexaNearby final : public LLFloater
{
public:
    explicit LLFloaterAurexaNearby(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
    void reshape(S32 width, S32 height, bool called_from_parent = true) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    void onClose(bool app_quitting) override;
    void setupConversation();
    void refreshConversation();
private:
    U64 mConversationRevision = 0;
    S32 mConversationWidth = 0;
    std::string mConversationFilter, mConversationFontSize, mConversationFontFamily;
    F32 mConversationScale = 1.f;
    bool mConversationOrbit = false;
    bool mConversationCompact = false;
    bool mConversationLatest = true;
    bool mReady = false, mOptionsOpen = false;
    LLFrameTimer mCountTimer;
    void layout();
    void send(S32 type = -1);
};
// Who is around, nearest first, with a per-person voice volume and mute.
class LLFloaterAeloNearbyPeople final : public LLFloater
{
public:
    explicit LLFloaterAeloNearbyPeople(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
private:
    void refreshList();
    void refreshSelection();
    LLUUID mSelected;
    LLFrameTimer mRefreshTimer;
};
class LLFloaterAurexaEnvironment final : public LLFloater, public LLInventoryObserver
{
public:
    explicit LLFloaterAurexaEnvironment(const LLSD& key) : LLFloater(key) {}
    ~LLFloaterAurexaEnvironment() override;
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void draw() override;
    void changed(U32 mask) override { mPresetDirty = true; }
    void cancelPendingPresets() { mPresetRequests.cancel(); mPresetDirty = true; }
private:
    struct Preset {
        std::string key, label, filename, directory;
        LLUUID asset, item;
    };
    void loadLocalPresets();
    void rebuildPresets();
    void selectPreset(S32 kind, const std::string& key);
    void cyclePreset(S32 kind, S32 direction);
    void clearPresetSelection();
    void useSharedLighting();
    std::array<std::vector<Preset>, 3> mPresets, mLocalPresets;
    std::array<std::string, 3> mAppliedPresets;
    AurexaViewControls::PresetRequests mPresetRequests;
    LLUUID mPresetAccount;
    LLFrameTimer mPresetRefreshTimer;
    bool mPresetDirty = true, mObserved = false, mApplyingPreset = false;
    boost::signals2::scoped_connection mEnvironmentConnection;
};
class LLFloaterAeloSidekick final : public LLFloater
{
public:
    explicit LLFloaterAeloSidekick(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    bool matchesKey(const LLSD&) override { return true; }
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;
private:
    class Projection;
    Projection* mProjection = nullptr;
};

class LLFloaterAurexaHome final : public LLFloater
{
public:
    explicit LLFloaterAurexaHome(const LLSD& key) : LLFloater(key) {}
    void onOpen(const LLSD& key) override;
    bool postBuild() override;
    void draw() override;
private:
    void updateWorkspaceLayout();
    std::map<std::string, std::pair<LLRect, bool>> mAuthoredControls;
    std::map<std::string, const LLFontGL*> mAuthoredFonts;
    LLRect mAuthoredRect;
    std::string mWorkspaceStyle = "uninitialized";
    class LLPanel* mIsolineHome = nullptr;
    class LLPanel* mMeridianHome = nullptr;
};
class LLFloaterAurexaGraphics final : public LLFloater
{
public:
    explicit LLFloaterAurexaGraphics(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool appQuitting) override;
    void draw() override;
private:
    void capture();
    void refresh() override;
    void applyLook();
    void applyQuality();
    void restore();
    // Two tabs: Graphics Studio (the simple page) and Cinematic (this page).
    void showTab(bool studio);
    void drawTabs();
    class LLPanel* mStudio = nullptr;
    bool mStudioTab = true;
    F64 mTimingUpdateAt = 0.;
};
class LLFloaterAurexaSparkles final : public LLFloater
{
public:
    explicit LLFloaterAurexaSparkles(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
    void onClose(bool app_quitting) override;
};
class LLFloaterAurexaCreator final : public LLFloater
{
public:
    explicit LLFloaterAurexaCreator(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
private:
    void gallery();
    void page(S32 index);
    void action(S32 index);
    void captureInventory();
    void inspectInventory(bool packaging);
    void inspectWorld();
    void previewNames();
    void alignObjects(bool apply);
    LLSD mAlignment;
    void applyNames();
    void collection(S32 action);
    void camera(S32 action);
    void layout(S32 action);
    void report(const std::string& text);
    void listItems(const std::vector<LLUUID>& ids);
    void openItem();
    std::vector<LLUUID> mItems;
    struct Rename { LLUUID id; std::string before, after; };
    std::vector<Rename> mRename;
    LLUUID mAccount;
    S32 mPage = 0;
    LLSD mLayoutBefore;
};
#endif
