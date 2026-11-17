/** Nearby conversations and private favorites. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_CONVERSATION_H
#define LL_AUREXA_CONVERSATION_H
#include "llfloater.h"
class LLChat;
namespace AurexaConversation
{
void receive(const LLChat& chat);
bool readable();
void noteSpeech(const LLUUID& id);
F32 arrivalOffset(const LLUUID& id);
F32 arrivalAlpha(const LLUUID& id);
void pickConversation(bool teleport);
void drawMessageSurface(const LLRect& box, bool mine, F32 alpha);
LLColor4 messageInk();
F32 windowOpacity();
bool compactRows();
}
class LLFloaterAurexaPeople final : public LLFloater
{
public:
    explicit LLFloaterAurexaPeople(const LLSD& key):LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
private:
    void refreshPeople();
    LLSD mSnapshot;
};
#endif
