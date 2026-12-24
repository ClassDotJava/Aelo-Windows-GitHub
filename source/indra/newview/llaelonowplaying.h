/** What a music app on this computer is playing. It is read here; nothing is
 * sent from here. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
namespace AeloActivity { struct Song; }
namespace AeloMusic {
void update();
LLSD metadata();                   // title and artist, while a song plays
const AeloActivity::Song& song();  // nothing while reading is off
F64 songAge();                     // seconds since it was read
std::string note();                // one plain line on how reading goes
}
class LLFloaterAeloNowPlaying final : public LLFloater {
public:
 explicit LLFloaterAeloNowPlaying(const LLSD& key):LLFloater(key){}
 bool postBuild() override;
 void draw() override;
};
