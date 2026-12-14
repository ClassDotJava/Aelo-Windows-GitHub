/** Friends only. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelofriendsonly.h"
#include "llnotificationsutil.h"
#include "lluictrl.h"
#include "llviewercontrol.h"

namespace AeloFriendsOnly
{
namespace
{
void say(const char* message)
{
    LLSD args;
    args["MESSAGE"] = message;
    LLNotificationsUtil::add("SystemMessageTip", args);
}
}

void start()
{
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("AeloFriendsOnly.Toggle", [](LLUICtrl*, const LLSD&) { toggle(); });
}

bool on()
{
    static LLCachedControl<bool> setting(gSavedSettings, "RenderAvatarFriendsOnly", false);
    return setting();
}

void toggle()
{
    const bool now = !gSavedSettings.getBOOL("RenderAvatarFriendsOnly");
    gSavedSettings.setBOOL("RenderAvatarFriendsOnly", now);
    say(now ? "Friends only is on. Everyone else is hidden until you switch it off." : "Friends only is off. You can see everyone again.");
}

void remind()
{
    if (gSavedSettings.getBOOL("RenderAvatarFriendsOnly"))
        say("Friends only is on, so you only see your friends here. Switch it off at the bottom of the People list.");
}
}
