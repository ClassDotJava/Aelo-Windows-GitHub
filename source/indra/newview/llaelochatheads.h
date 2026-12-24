/** Chat bubbles: people who message you float at the side of the screen. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Every private or group conversation with unread messages gets a round
 * bubble with the sender's profile picture (and equipped border), an unread
 * count and, for a few seconds, a preview of what they said. Click a bubble to
 * open that conversation; drag the stack to move it to either side; right-click
 * for Dismiss and Turn off. Setting: AeloChatHeads. */
#pragma once

class LLUUID;

namespace AeloChatHeads
{
// Used by IM sounds and replacement bubbles when the arriving message can be read in place.
bool conversationReadable(const LLUUID& session);
// Every frame after login (from LLViewerWindow::draw, after the UI).
void update();
// True when the bubbles show new messages themselves, so the stock pop-up in
// the upper right is not needed (AeloChatHeadsHideToasts; right-click a bubble
// to change it).
bool replacesToasts();
// How much of that side of the screen the bubbles take now; 0 without any.
int width(bool left);
}
