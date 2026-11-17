#pragma once
#include "llrect.h"
#include "llsd.h"
namespace AurexaLoginAnimation {
void update();bool enabled();F32 time();bool draw(const LLRect&);void drawMotif(const LLRect&);LLRect logo(const LLRect&);LLSD audio();
}
