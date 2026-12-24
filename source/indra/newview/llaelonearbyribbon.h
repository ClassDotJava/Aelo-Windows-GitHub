/** Halo: nearby chat on screen. SPDX-License-Identifier: LGPL-2.1-only
 *
 * The last few nearby lines float in the bottom-left corner on soft glass,
 * fading in as they arrive and out after a while, with a "Say something
 * nearby" box under them that opens the chat bar. Hidden in mouselook and in
 * Calm mode, and switched off with AeloHaloNearbyRibbon. */
#pragma once
#include "llrect.h"
#include <memory>
#include <string>

class LLChat;
class LLLineEditor;

namespace AeloNearbyRibbon
{
// A toast and a ribbon line may both draw the same incoming message.
class Notice
{
public:
    explicit Notice(std::string stockSound);
    void finish(bool presented);
private:
    std::string mStockSound;
    bool mFinished = false;
};

// From nearby chat, after its own filtering (muted people never arrive here).
void receive(const LLChat& chat, const std::shared_ptr<Notice>& notice = {});
bool showing();
// Called by the HUD every frame; `left`/`bottom` is the free corner above the dock.
void draw(S32 left, S32 bottom, S32 maxWidth);
// The same corner while the HUD has tucked itself away: a new line comes up on
// its own, stays as long as it is news and leaves again. There is no say box.
void drawNew(S32 left, S32 bottom, S32 maxWidth);
// True when the click landed on the ribbon's lines (they open nearby chat).
bool handleMouseDown(S32 x, S32 y);
// Where the say box is this frame (empty when hidden): the HUD puts its own
// text box there, so you can type nearby chat right in the corner.
LLRect sayRect();
// Leave text, caret, selection and sending to the HUD's native editor.
void fitInput(LLLineEditor& input, bool isoline);
void drawInputDetails(LLLineEditor& input);
void setCalm(bool calm);
// Says it nearby the way the chat bar does: a gesture's word plays that gesture.
void say(const std::string& text);
// The HUD draws its own text box as the say box (no second pill behind it).
void setInputShown(bool shown);
}
