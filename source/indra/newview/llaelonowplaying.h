/** Local Spotify metadata only. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
namespace AeloMusic { void update(); LLSD metadata(); }
class LLFloaterAeloNowPlaying final : public LLFloater {
public:
 explicit LLFloaterAeloNowPlaying(const LLSD& key):LLFloater(key){}
 void draw() override;
};
