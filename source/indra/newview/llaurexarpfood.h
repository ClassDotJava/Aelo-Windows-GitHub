#pragma once
#include "lluuid.h"
#include "llsd.h"
namespace AurexaRPFood {
void update();void message(const LLUUID& object,const LLUUID& owner,const std::string& text,const std::string& name="");
LLSD candidates();LLSD learnable();
LLSD clean(const LLSD&);std::string category(const LLSD&);std::string canonical(const LLSD&);
LLSD portable(LLSD recipe);
bool serveLocal(const std::string& key);bool applyShared(const std::string& receipt,const LLSD& effects);
LLSD servingEffects(const std::string& key);bool consume(const LLUUID&,bool manual=false);void reset();
bool eatLabel(const LLSD& rule);
LLSD worldRecipe(const LLUUID& id);
bool publishShared(const LLSD& recipe);
bool sharedFoodMessage(const LLUUID& object,const LLUUID& owner,const std::string& text);
bool worldClick(S32 x, S32 y, MASK mask);
bool worldContext(S32 x, S32 y, MASK mask);
bool cancelWorldEat();
void tickWorldEat();
double worldProgress();
std::string worldInteraction();
void drawWorldLabels(S32 width, S32 height);
LLSD worldHistory();
bool restoreWorldMeal(const LLUUID& receipt, bool undo);
}
