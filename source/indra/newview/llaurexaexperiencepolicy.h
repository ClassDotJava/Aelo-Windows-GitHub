/** Presentation choices stay local; entitlement comes from the shop server.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <string>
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
}
