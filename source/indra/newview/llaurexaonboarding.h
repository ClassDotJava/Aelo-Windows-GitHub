#pragma once
#include "llfloater.h"
#include "llaurexaonboardingpolicy.h"
namespace AurexaOnboarding {void update();void open(bool replay=false);}
class LLFloaterAurexaOnboarding final:public LLFloater {
public:
 explicit LLFloaterAurexaOnboarding(const LLSD& key):LLFloater(key){}
 bool postBuild()override;void onOpen(const LLSD&)override;void onClose(bool)override;void draw()override;
private:
 void refresh()override;void save();void advance(bool skip);void tool();
 AurexaOnboardingPolicy::State mState;LLUUID mOwner;bool mFinished=false;bool mLinked=false;
};
