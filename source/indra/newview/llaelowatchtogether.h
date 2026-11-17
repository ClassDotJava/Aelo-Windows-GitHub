/** In-window Watch Together. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include "lluuid.h"
#include <memory>
class RPWatchTogether;
class LLFloaterAeloWatchTogether final : public LLFloater
{
public:
    explicit LLFloaterAeloWatchTogether(const LLSD& key);
    ~LLFloaterAeloWatchTogether() override;
    bool postBuild() override;
    void showParty();
    void joinActivity(const LLUUID& host);
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void draw() override;
    bool handleKeyHere(KEY key, MASK mask) override;
private:
    void connect();
    void status(const std::string& message);
    LLUUID mAgent;
    LLUUID mJoinHost;
    U64 mGeneration = 0;
    bool mBusy = false;
    bool mAwaitingAccount = false;
    std::unique_ptr<RPWatchTogether> mWatch;
};
