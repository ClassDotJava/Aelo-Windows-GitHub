/** The Aelo Phone: a phone you hold up in the viewer. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include <memory>

// A phone on the screen, drawn from one art atlas (aurexa/phone/phone.png).
// Its lock screen shows the time and unread messages. Its home screen holds
// the apps: Messages, Contacts, Music, Maps, Wallet and Settings open inside
// the phone, the others open the viewer's own windows. Messages go the way
// every instant message goes. A Face Call is a Second Life voice call; its
// video (llaelofacecam.h) passes through the Aelo service, which keeps none.
class LLFloaterAeloPhone final : public LLFloater
{
public:
    explicit LLFloaterAeloPhone(const LLSD& key);
    ~LLFloaterAeloPhone() override;
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;

private:
    struct Impl;
    std::unique_ptr<Impl> mImpl;
};
