/** Reviewable Vault inventory moves. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "lluuid.h"
#include <vector>

class LLViewerInventoryItem;

namespace RPInventory
{
struct Move
{
    LLUUID item, from, to;
    bool category=false;
    LLUUID keep;
    std::string name;
    bool requireBroken=false;
};

struct MovePlan
{
    LLUUID owner, root;
    std::vector<Move> moves;
    size_t skipped = 0;
    bool trash = false;
};

MovePlan planMove(const std::vector<LLUUID>& ids, const LLUUID& folder, bool trash);
bool ordinaryDestination(const LLUUID& id);
bool trashCapacity(size_t count);
bool applyMove(const MovePlan& plan, const Move& move, bool undo,bool capacityChecked=false);
bool canRename(const LLViewerInventoryItem* item);
}
