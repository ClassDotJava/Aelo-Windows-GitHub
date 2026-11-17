/** Aelo guided onboarding. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_HELP_H
#define LL_AUREXA_HELP_H
#include "llfloater.h"
#include "llframetimer.h"
class LLFloaterAurexaHelp final : public LLFloater
{
    friend class LLFloaterReg;
public:
    explicit LLFloaterAurexaHelp(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    static void updateOnboarding();
private:
    void refresh() override;
    void openTool();
    S32 mStep = 0;
    bool mWelcome = false;
    LLFrameTimer mAnimation;
};
class LLFloaterAurexaStores final : public LLFloater
{
    friend class LLFloaterReg;
public:
    explicit LLFloaterAurexaStores(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
private:
    void filter();
    void selection();
    LLSD mStores;
};
#endif
