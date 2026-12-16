/** Jump to a chat (Ctrl+J). SPDX-License-Identifier: LGPL-2.1-only
 *
 * Type a few letters to reach any open conversation, friend, person nearby or
 * group; Enter opens it, Up and Down choose, Escape closes. */
#pragma once
#include "llaeloscrollfloater.h"
#include "lluuid.h"
#include <functional>
#include <string>
#include <vector>

class LLFloaterAeloChatSwitcher final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloChatSwitcher(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleKeyHere(KEY key, MASK mask) override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    void onFocusLost() override;

private:
    struct Result
    {
        enum Kind { Chat, Friend, Nearby, Group } kind = Chat;
        LLUUID id, avatar;
        std::string name, detail;
        S32 unread = 0;
    };
    void rebuild();
    void choose(size_t index);
    std::vector<Result> mResults;
    std::vector<std::pair<LLRect, size_t>> mHits;
    std::string mQuery = "\x01"; // forces the first rebuild
    size_t mSelected = 0;
    bool mRevealSelection = false;
    S32 mScroll = 0, mLastMouseX = -1, mLastMouseY = -1;
    F64 mNextRebuild = 0.;
};
