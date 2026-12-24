// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "lluuid.h"

// The Aelo Shop's hosted avatar is an automated account: a bot. Linden Lab's
// Scripted Agent policy asks its owner to register it as a Scripted Agent on
// secondlife.com. Aelo also labels it wherever it appears (its name tag, its
// profile, chat and the payment dialog), so no one takes it for a person.
namespace AeloShopBot
{
// AurexaViewer, the official shop's receiving account. Labelled even while the
// shop connection is switched off.
inline const LLUUID official{"d4148ea9-a46b-4fb1-80bc-6e53444d007f"};
// The service avatar the connected shop reports, if it runs its own.
inline LLUUID reported;

inline void learn(const std::string& avatar)
{
    if (LLUUID::validate(avatar)) reported.set(avatar);
}

inline bool is(const LLUUID& avatar)
{
    return avatar.notNull() && (avatar == official || avatar == reported);
}
}
