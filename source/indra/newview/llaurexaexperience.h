/** Aelo experience controls. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
class LLFloaterAurexaExperience final:public LLFloater {
public:explicit LLFloaterAurexaExperience(const LLSD& key):LLFloater(key){}
bool postBuild() override;void draw() override;void onOpen(const LLSD& key) override;
private:void status(const std::string& message);F64 mNextChats=0.;std::string mChatsSignature;void refresh() override;void backup();void preset(const std::string& name);LLSD snapshot() const;
};
