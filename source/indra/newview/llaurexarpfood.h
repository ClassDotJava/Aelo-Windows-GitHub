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
// Labelled food you own: whether you can have it now (it is in your
// inventory, not resting and under today's limit), how many servings are
// left, and the label for an inventory item, undefined when it is not food.
bool canEat(const LLSD& rule, std::string* why = nullptr);
S32 servingsLeft(const LLSD& rule);
LLSD ruleForItem(const LLUUID& item);
bool eatItem(const LLUUID& item);
LLSD worldRecipe(const LLUUID& id);
bool publishShared(const LLSD& recipe);
bool sharedFoodMessage(const LLUUID& object,const LLUUID& owner,const std::string& text);
bool worldClick(S32 x, S32 y, MASK mask);
bool eatWorldLabel(const LLUUID& object);
bool worldContext(S32 x, S32 y, MASK mask);
bool cancelWorldEat();
void tickWorldEat();
double worldProgress();
std::string worldInteraction();
void drawWorldLabels(S32 width, S32 height);
LLSD worldHistory();
bool restoreWorldMeal(const LLUUID& receipt, bool undo);
}
