/** Private social presentation. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_SOCIAL_H
#define LL_AUREXA_SOCIAL_H
#include "llviewercontrol.h"
#include "lluuid.h"
#include "v4color.h"
namespace AurexaSocial
{
inline LLSD people() { return gSavedPerAccountSettings.getLLSD("AurexaFavoritePeople"); }
inline bool favorite(const LLUUID& id) { return id.notNull() && people().has(id.asString()); }
inline void toggleFavorite(const LLUUID& id)
{
    if (id.isNull()) return;
    LLSD data=people();
    if(data.has(id.asString())) data.erase(id.asString());
    else data[id.asString()]=true;
    gSavedPerAccountSettings.setLLSD("AurexaFavoritePeople",data);
}
inline bool nameColor(const LLUUID& id, bool is_friend, LLColor4& color)
{
    if(id.isNull() || !gSavedPerAccountSettings.getBOOL("AurexaHighlightPeople")) return false;
    const LLSD overrides=gSavedPerAccountSettings.getLLSD("AurexaPersonColors");
    if(overrides.has(id.asString()) && (is_friend || favorite(id))) color=LLColor4(overrides[id.asString()]);
    else if(favorite(id)) color=gSavedPerAccountSettings.getColor4("AurexaFavoriteColor");
    else if(is_friend) color=gSavedPerAccountSettings.getColor4("AurexaFriendColor");
    else return false;
    color.mV[3]=1.f;
    return true;
}
}
#endif
