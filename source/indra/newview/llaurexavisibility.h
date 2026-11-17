#pragma once
#include "llaurexavisibilitypolicy.h"
#include "lluuid.h"
#include <set>
class LLViewerObject;
namespace AurexaVisibility {
using Category=AurexaVisibilityPolicy::Category;
bool active();bool category(Category);void setCategory(Category,bool);void enable(bool,bool clear=false);void toggle();void reset();void update();void registerUI();
std::set<LLUUID>& keptSubjects();std::set<LLUUID>& excludedSubjects();
void subjects(const std::set<LLUUID>& keep,const std::set<LLUUID>& excluded,bool attachments);
bool hidden(LLViewerObject*);bool empty();void decoration(const LLUUID&);void drawBadge(int width,int height);
}
