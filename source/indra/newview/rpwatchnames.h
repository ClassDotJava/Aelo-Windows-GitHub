/** Read-only Watch name-cache adapter. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llavatarnamecache.h"
#include "llsd.h"
#include <functional>
#include <vector>

class RPWatchNames
{
public:
    using Reply = std::function<void(const LLSD&)>;
    ~RPWatchNames() { cancel(); }
    void request(const std::vector<LLUUID>& ids, Reply reply, bool portraits = true);
    void cancel();
private:
    std::vector<LLAvatarNameCache::callback_connection_t> mConnections;
};
