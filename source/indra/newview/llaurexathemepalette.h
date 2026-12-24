/** Shared, cached theme tokens. LGPL-2.1-only. */
#pragma once
#include "v4color.h"
#include "llsd.h"
#include "llrpcompassstyle.h"
#include <array>
#include <string>
namespace AurexaThemePalette {
struct Palette {
 LLColor4 surface{.06f,.06f,.07f,1},frame{.18f,.18f,.20f,1},text{.96f,.96f,.97f,1},muted{.70f,.70f,.74f,1},accent{.82f,.84f,.88f,1};
 std::array<LLColor4,4> fills{{LLColor4(.90f,.25f,.31f,1),LLColor4(.84f,.64f,.25f,1),LLColor4(.29f,.69f,.87f,1),LLColor4(.64f,.55f,.91f,1)}};
 F32 gloss=.35f;std::string font="SansSerif",frameStyle="glossy",fillStyle="smooth";
 const RPCompassStyle::Design* compass=&RPCompassStyle::designs.front();
 bool compassAnimated=false;
};
void refresh();
void setWildCardDark(bool dark);
void setTypesetPaper(bool paper);
void setMonoFinish(S32 finish);
LLColor4 chromaColor();
void setChromaColor(const LLColor4& color);
// Sets the shared look every free theme is drawn from.
void useStandardLook(const std::string& theme);
void updateEnvironment();
const Palette& current();
LLSD login();
std::string key();
}
