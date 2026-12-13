/** Shared inventory activation actions. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llkeyboard.h"
#include "lluuid.h"

#include <string>
#include <vector>

namespace RPInventory
{
bool activateItem(const LLUUID& clicked, MASK mask, const std::vector<LLUUID>& selection = {});
std::string activationHint(const LLUUID& item);
// True when a double-click on this would put it on (Wear or Add).
bool activationWears(const LLUUID& item, MASK mask);
}
