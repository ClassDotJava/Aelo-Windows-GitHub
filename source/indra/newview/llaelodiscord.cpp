/** "Playing Aelo Viewer" on Discord profiles.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * For the whole viewer, whatever the theme, and off until someone turns it on
 * in Preferences, under Privacy. It then shows the viewer's name and how long
 * it has been open. Their avatar's name and region are two more choices there,
 * also off by default. */
#include "llviewerprecompiledheaders.h"
#include "llaelodiscord.h"
#include "llaelodiscordpipe.h"

#include "llagent.h"
#include "llavatarnamecache.h"
#include "llframetimer.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include <ctime>
#include <memory>

namespace
{
// Aelo's own application at discord.com/developers. Its name and icon are what
// Discord shows. This number is public; it is not a password.
constexpr const char* APPLICATION = "1581373106176401471";

std::unique_ptr<AeloDiscord::Presence> presence;
F64 nextLook = 0.;
bool left = false;

std::uint32_t processNumber()
{
#if LL_WINDOWS
    return static_cast<std::uint32_t>(GetCurrentProcessId());
#else
    return static_cast<std::uint32_t>(getpid());
#endif
}
}

void AeloDiscord::tick()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (left || now < nextLook) return;
    nextLook = now + 1.;
    static const std::int64_t opened = static_cast<std::int64_t>(std::time(nullptr));
    static LLCachedControl<bool> on(gSavedSettings, "EnableDiscord", false);
    static LLCachedControl<bool> showName(gSavedSettings, "ShowDiscordActivityDetails", false);
    static LLCachedControl<bool> showPlace(gSavedSettings, "ShowDiscordActivityState", false);
    static LLCachedControl<std::string> own(gSavedSettings, "AeloDiscordApplication", "");
    const std::string application = own().empty() ? std::string(APPLICATION) : own();
    if (!on() || application.empty())
    {
        if (presence) presence->hide();
        return;
    }
    if (!presence) presence = std::make_unique<Presence>(application, processNumber());

    Activity card;
    card.since = opened;
    if (LLStartUp::getStartupState() < STATE_STARTED) card.details = "Signing in";
    else
    {
        card.details = "In Second Life";
        LLAvatarName name;
        if (showName() && LLAvatarNameCache::get(gAgent.getID(), &name)) card.details = name.getDisplayName();
        if (showPlace() && gAgent.getRegion() && !gAgent.getRegion()->getName().empty())
            card.state = "At " + gAgent.getRegion()->getName();
    }
    presence->show(card);
}

void AeloDiscord::leave()
{
    left = true;
    if (presence) presence->stop();
}
