/** Wardrobe & Vault folder navigation. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "lluuid.h"
#include <unordered_set>
#include <vector>

namespace RPInventory
{
class Navigation
{
public:
    void reset(const LLUUID& folder);
    bool open(const LLUUID& folder);
    bool back();
    bool forward();
    bool canBack() const { return mAt > 0; }
    bool canForward() const { return mAt + 1 < mHistory.size(); }
    const LLUUID& current() const;
    std::unordered_set<LLUUID> expanded;
private:
    std::vector<LLUUID> mHistory;
    size_t mAt = 0;
};
}
