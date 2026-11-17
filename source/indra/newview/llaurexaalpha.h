/** Official-build alpha access. LGPL-2.1-only. */
#pragma once
#include "llfloater.h"
namespace AurexaAlpha {void poll();bool allowLogin();void activate(const std::string& key);std::string status();bool busy();}
class LLFloaterAurexaAlpha final:public LLFloater {
public:
 explicit LLFloaterAurexaAlpha(const LLSD& key):LLFloater(key){}
 bool postBuild() override;
 void draw() override;
};
