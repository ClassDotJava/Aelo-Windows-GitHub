// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelologinportrait.h"
#include "llagent.h"
#include "llavatarnamecache.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewernetwork.h"
#include "llviewerregion.h"
#include <limits>

namespace AeloLoginPortrait
{
namespace
{
constexpr S32 maxAccounts = 64;

std::string fileFor(const std::string& user_key)
{
    LLUUID id;
    id.generate("aelo-portrait:" + user_key);
    return gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, "aelo_portraits", id.asString() + ".png");
}

// Prior versions stored a still and, optionally, animation sheets.
// Keep these removable without reading or regenerating them at sign-in.
void removeFiles(const std::string& key)
{
    const auto path = fileFor(key);
    LLFile::remove(path);
    const auto base = path.substr(0, path.size() - 4);
    for (const char* suffix : {".motion2.png", ".motion3.png", ".motion4.png"})
        LLFile::remove(base + suffix);
}
}

void update()
{
    if (LLStartUp::getStartupState() != STATE_STARTED || !gAgent.getRegion()) return;
    static LLUUID session;
    static F64 nextNote = 0.;
    const F64 now = F64(LLFrameTimer::getElapsedSeconds().value());
    if (session == gAgent.getSessionID() && now < nextNote) return;
    const auto user_key = LLStartUp::getUserId();
    if (user_key.empty()) return;
    session = gAgent.getSessionID();
    nextNote = now + 60.;

    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (!all.isMap()) all = LLSD::emptyMap();
    LLSD entry = all[user_key];
    if (!entry.isMap()) entry = LLSD::emptyMap();
    LLAvatarName name;
    if (LLAvatarNameCache::get(gAgentID, &name))
    {
        entry["name"] = name.getDisplayName();
        entry["user"] = name.getUserName();
    }
    if (const auto* region = gAgent.getRegion()) entry["region"] = region->getName();
    entry["time"] = LLDate::now().secondsSinceEpoch();
    entry["grid"] = LLGridManager::getInstance()->getGrid();
    entry["agent"] = gAgentID;
    all[user_key] = entry;
    // Keep the list small: drop the account seen longest ago.
    while (all.size() > maxAccounts)
    {
        std::string oldest;
        F64 when = std::numeric_limits<F64>::max();
        for (auto it = all.beginMap(); it != all.endMap(); ++it)
            if (it->second["time"].asReal() < when) { when = it->second["time"].asReal(); oldest = it->first; }
        if (oldest.empty() || oldest == user_key) break;
        removeFiles(oldest);
        all.erase(oldest);
    }
    gSavedSettings.setLLSD("AeloLoginAccounts", all);
}

std::string pictureFile(const std::string& user_key)
{
    const auto path = fileFor(user_key);
    return LLFile::isfile(path) ? path : std::string();
}

LLSD accounts()
{
    const LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    return all.isMap() ? all : LLSD::emptyMap();
}

void clearPicture(const std::string& user_key)
{
    removeFiles(user_key);
    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (!all.isMap() || !all.has(user_key)) return;
    all[user_key].erase("picture");
    all[user_key].erase("motion");
    gSavedSettings.setLLSD("AeloLoginAccounts", all);
}

void forget(const std::string& user_key)
{
    removeFiles(user_key);
    LLSD all = gSavedSettings.getLLSD("AeloLoginAccounts");
    if (all.isMap() && all.has(user_key))
    {
        all.erase(user_key);
        gSavedSettings.setLLSD("AeloLoginAccounts", all);
    }
}
}
