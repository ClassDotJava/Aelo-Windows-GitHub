/** Sync animations. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"

#include "llaeloanimsync.h"

#include "llcharacter.h"
#include "llmotion.h"
#include "llnotificationsutil.h"
#include "lluictrl.h"
#include "llvoavatar.h"
#include <vector>

int AeloAnimSync::everyone()
{
    int residents = 0;
    for (LLCharacter* character : LLCharacter::sInstances)
    {
        auto* avatar = dynamic_cast<LLVOAvatar*>(character);
        if (!avatar || avatar->isDead()) continue;
        // Copied first: beginning a motion again can change the list.
        std::vector<LLUUID> playing;
        playing.reserve(avatar->mPlayingAnimations.size());
        for (const auto& entry : avatar->mPlayingAnimations) playing.push_back(avatar->remapMotionID(entry.first));
        if (playing.empty()) continue;
        // The character's own stop and start, not the avatar's: the avatar's
        // would also tell the region that one of yours ended, and this is to
        // stay in this viewer.
        const bool paused = avatar->areAnimationsPaused();
        for (const auto& id : playing)
        {
            // Where the viewer will put a new one beside it, the one that was
            // playing fades out as the new one begins, so nobody snaps to a
            // rest pose in between. Anything else has to be cut, or it would
            // be left fading out with nothing begun.
            LLMotion* motion = avatar->findMotion(id);
            const bool fades = motion && !paused && motion->canDeprecate() && motion->getFadeWeight() > .01f;
            avatar->LLCharacter::stopMotion(id, !fades);
        }
        for (const auto& id : playing) avatar->LLCharacter::startMotion(id, 0.f);
        if (!avatar->isControlAvatar()) ++residents;
    }
    return residents;
}

void AeloAnimSync::registerUI()
{
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("Aelo.Animations.Sync", [](LLUICtrl*, const LLSD&) {
        const int residents = everyone();
        LLSD args;
        args["MESSAGE"] = residents == 1 ? std::string("Animations synced for 1 avatar.") :
            llformat("Animations synced for %d avatars.", residents);
        LLNotificationsUtil::add("SystemMessageTip", args);
    });
}
