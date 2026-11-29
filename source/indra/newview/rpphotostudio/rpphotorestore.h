/** Owned temporary scene changes. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llsd.h"
#include "lluuid.h"
#include "llaurexavisibility.h"
#include <string>

namespace RPPhotoStudio
{
class Restore
{
public:
    bool begin();
    void finish();
    void resetSection(const char* section);
    bool active() const { return mActive; }
    static void recover();
private:
    LLSD mSettings;
    LLSD mPose;
    U32 mPoseGeneration=0;
    LLUUID mAccount;
    AurexaVisibility::Snapshot mVisibility;
    bool mActive = false;
};
}
