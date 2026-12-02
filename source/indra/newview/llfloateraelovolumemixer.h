/** Music, media & volume: parcel music (DJ streams and radio) and parcel and
 * shared media, with their play/stop controls, auto-play choice and every
 * volume level. Opened from the sound mixer key in every HUD layout.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"

class LLFloaterAeloVolumeMixer final : public LLFloater
{
public:
    explicit LLFloaterAeloVolumeMixer(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;

    // Parcel music (a DJ's stream or a radio station): start or stop it.
    static void playMusic();
    static void stopMusic();
    static bool musicPlaying();

private:
    void refresh();
    F64 mNextRefresh = 0.;
};
