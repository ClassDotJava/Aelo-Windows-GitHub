/** Wardrobe & Vault folder navigation. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpinventorynav.h"

namespace RPInventory
{
void Navigation::reset(const LLUUID& folder)
{
    mHistory.assign(1, folder);
    mAt = 0;
}

bool Navigation::open(const LLUUID& folder)
{
    if (folder.isNull() || folder == current()) return false;
    if (!mHistory.empty()) mHistory.resize(mAt + 1);
    mHistory.push_back(folder);
    if (mHistory.size() > 100) mHistory.erase(mHistory.begin());
    mAt = mHistory.size() - 1;
    return true;
}

bool Navigation::back()
{
    if (!canBack()) return false;
    --mAt;
    return true;
}

bool Navigation::forward()
{
    if (!canForward()) return false;
    ++mAt;
    return true;
}

const LLUUID& Navigation::current() const
{
    return mHistory.empty() ? LLUUID::null : mHistory[mAt];
}
}
