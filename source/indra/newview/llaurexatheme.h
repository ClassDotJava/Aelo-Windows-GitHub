/** Aelo appearance preferences. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_THEME_H
#define LL_AUREXA_THEME_H
#include "llfloater.h"
#include "v4color.h"
namespace AurexaTheme
{
void apply();
bool trustedShop(const std::string& base);
void tickPaidTrial();
void endPaidTrial(bool quitting = false);
void initializeChatPreferences();
// The accent a free theme uses: its own, or the palette chosen in Aelo Studio.
LLColor4 accentFor(const std::string& theme);
}
class LLContextMenu;
class LLFloaterAurexaTheme final : public LLFloater
{
    friend class LLFloaterReg;
public:
    explicit LLFloaterAurexaTheme(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool appQuitting) override;
    void draw() override;
    void selectTheme(const std::string& mode);
    void openShopTheme(const std::string& id);
private:
    bool mGalleryDirty = true;
    F64 mNextGallerySync = 0.;
    U64 mGalleryState = 0;
    std::string mGalleryActive;
    std::string mPendingGalleryPack;
    std::string mTrialTheme;
    std::string mTrialName;
    bool mTrialPack = false;
    bool mTrialVisible = false;
    F64 mNextTrialUpdate = 0.;
    LLHandle<LLContextMenu> mThemeCardMenu;
    void setupUnifiedGallery();
    void openGardenSettings();
    void refreshUnifiedGallery();
    void setGalleryFilter(std::string name);
    void activateShopCard(const std::string& id);
    void startThemeTrial(const std::string& id, const std::string& name, bool pack);
    void stopThemeTrial();
    void updateThemeTrial();
    void refresh() override;
};
class LLFloaterAurexaDock final : public LLFloater
{
    friend class LLFloaterReg;
public:
    explicit LLFloaterAurexaDock(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
private:
    void refreshMode();
    void refreshOrbitSizes();
    void refreshButtonSize();
    unsigned mSizeRevision = 0;
    LLSD mSizableButtons;
    bool mOrbit = false;
    bool mHalo = false;
};
class LLFloaterAurexaToolbarTools final : public LLFloater
{
    friend class LLFloaterReg;
public:
    explicit LLFloaterAurexaToolbarTools(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleKeyHere(KEY key, MASK mask) override;
private:
    void refresh() override;
    void refreshOrbit();
    void updateOrbitActions();
    void configureMode();
    void updateActions();
    void change(int action);
    int targetLocation() const;
    std::string signature() const;
    std::string mSignature;
    bool mOrbit = false;
    unsigned mOrbitRevision = 0;
    int mOrbitVisible = -1;
};
class LLFloaterAurexaSounds final : public LLFloater
{
    friend class LLFloaterReg;
public:
    explicit LLFloaterAurexaSounds(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
private:
    void loadSounds();
    void refreshSound();
};
#endif
