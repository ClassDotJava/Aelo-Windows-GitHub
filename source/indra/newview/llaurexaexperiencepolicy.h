/** Presentation choices stay local; entitlement comes from the shop server.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <string>
#include <string_view>
namespace AurexaExperiencePolicy {
inline bool activateSlot(const std::string& slot,const std::string& requestedKind,
                         const std::string& requestedItem,const std::string& equippedItem)
{
    return (slot=="theme" || slot=="chat") && requestedKind==slot &&
        !requestedItem.empty() && requestedItem==equippedItem;
}
inline bool notifyIncoming(bool validSender,bool self,bool system,bool region)
{
    return validSender && !self && !system && !region;
}

struct ImNotification
{
    bool participantMessage;
    bool conversationReadable;
    bool muted;
    bool doNotDisturb;
    bool replay;
    bool mentionSound;
};

inline bool useImMessageCue(const ImNotification& state, std::string_view action)
{
    return state.participantMessage && !state.conversationReadable && !state.muted &&
        !state.doNotDisturb && !state.replay && !state.mentionSound &&
        (action == "toast" || action == "flash" || action == "openconversations");
}
}
