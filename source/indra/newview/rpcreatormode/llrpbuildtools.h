/** Shared native build adapter; no alternate simulator write path. LGPL-2.1-only. */
#pragma once
#include "llfloaterreg.h"
#include "llaelobuildtools.h"
namespace RPBuildTools
{
inline LLAeloBuildTools* current()
{
    return LLFloaterReg::findTypedInstance<LLAeloBuildTools>("build");
}
inline void inspect(LLAeloBuildTools& build,const LLRect& bounds)
{
    build.setCreatorInspector(true);
    if(!bounds.isEmpty())build.setShape(bounds);
}
}
