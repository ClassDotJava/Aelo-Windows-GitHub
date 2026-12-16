/** Aelo Together: parties of friends. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Start a party, invite online friends (they get an IM with a Join link),
 * see everyone's heads, chat, follow the leader when they teleport, and join
 * the leader's Watch Together room. The party lives on the Aelo shop service
 * (Decoration-Shop/together.py); this viewer sends a heartbeat with where you
 * are while you are in a party, even with the window closed.
 * Layout: design/aelo-together-2026/mockup.html. */
#pragma once
#include "llaeloscrollfloater.h"
#include "lluuid.h"
#include <functional>
#include <string>
#include <vector>

namespace AeloTogether
{
bool inParty();
// Joins the party this invite is for (asks first when you are in another party).
void acceptInvite(const LLUUID& party);
}

class LLFloaterAeloTogether final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloTogether(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;

private:
    struct Hit
    {
        LLRect box;
        std::function<void()> click;
    };
    void drawStart(S32 W, S32 H);
    void drawParty(S32 W, S32 H);
    void drawInvite(S32 W, S32 H);
    void drawChat(const LLRect& area);
    void button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click, bool enabled = true);
    void chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click);
    void card(const LLRect& box);
    void place(const char* name, const LLRect& box, bool visible);
    void sendChat();

    std::vector<Hit> mHits;
    std::vector<LLUUID> mPicked; // friends ticked in the invite list
    LLUUID mSelected;            // the head you clicked
    S32 mIcon = 0, mChatScroll = 0, mFriendScroll = 0;
    S32 mMouseX = -1, mMouseY = -1;
    bool mInviting = false;
    LLRect mChatArea, mFriendArea;
};
