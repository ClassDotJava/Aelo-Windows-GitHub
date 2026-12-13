/** A gift that can be put on says so on its button. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llappearancemgr.h"
#include "llinventorymodel.h"
#include "llnotifications.h"
#include "llviewerinventory.h"
#include <utility>

namespace AeloGift
{
// Set on an answer when the button that was pressed said "Keep and wear", so
// what happens is always what the button promised.
inline constexpr const char* wear = "aelo_wear";
inline constexpr const char* wearLabel = "Keep and wear";

inline bool wearable(const LLUUID& id)
{
    const auto* item = gInventory.getItem(id);
    if (!item || !item->isFinished()) return false;
    const auto kind = item->getInventoryType();
    return kind == LLInventoryType::IT_WEARABLE || kind == LLInventoryType::IT_ATTACHMENT;
}

inline bool offersToWear(const LLNotificationPtr& notice, const std::string& button)
{
    return notice && button == "Show" && notice->getName() == "UserGiveItem" &&
        wearable(notice->getPayload()["object_id"].asUUID());
}

inline std::string label(const LLNotificationPtr& notice, const std::string& button, const std::string& text)
{
    return offersToWear(notice, button) ? std::string(wearLabel) : text;
}

// The two lines of a short card: what happened, then what it is about.
inline std::pair<std::string, std::string> lines(const std::string& message)
{
    const size_t end = message.find('\n');
    if (end == std::string::npos) return {message, {}};
    return {message.substr(0, end), message.substr(end + 1)};
}
}
