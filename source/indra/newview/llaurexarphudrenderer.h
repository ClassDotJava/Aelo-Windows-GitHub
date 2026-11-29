/** Independent layered HUD drawing. LGPL-2.1-only. */
#pragma once
#include "llaurexarpstats.h"
#include "v4color.h"
#include <string>
namespace AurexaRPHUDRenderer {
struct Options {
    bool horizontal=false,compact=false,reduced=false,split=false,energy=false;
    bool paused=false,collapsed=false;
    // Life-sim presentation: need levels in words, and the next queued action.
    bool words=true;
    std::string next;
    int columns=1;
    F32 scale=1,opacity=1;
    F64 progress=0;
    std::string frame="auto",fill="auto",interaction;
    std::array<std::string,4> icons{{"heart","food","drop","shield"}};
    std::array<LLColor4,4> fillOverrides;
    std::array<bool,4> custom{};
};
void draw(const AurexaRPStats::Values& shown,const AurexaRPStats::Values& raw,
          const AurexaRPStats::Values& flash,F64 now,F64 warning,F64 critical,const Options&);
}
