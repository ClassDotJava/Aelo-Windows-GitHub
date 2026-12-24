#pragma once
#include "llaurexavisibilitypolicy.h"
#include "lluuid.h"
#include <set>
#include <vector>
class LLViewerObject;
namespace AurexaVisibility {
using Category=AurexaVisibilityPolicy::Category;
struct Snapshot {
 bool enabled=false,attachments=true;
 AurexaVisibilityPolicy::Mask mask{};
 std::set<LLUUID> keep,excluded,selection;
};
Snapshot snapshot();void restore(const Snapshot&);
bool active();bool category(Category);void setCategory(Category,bool);void enable(bool,bool clear=false);void toggle();void reset();void update();void registerUI();
std::set<LLUUID>& keptSubjects();std::set<LLUUID>& excludedSubjects();
void subjects(const std::set<LLUUID>& keep,const std::set<LLUUID>& excluded,bool attachments);
// The rack's product pictures: this object alone, without the badge, until endPose() puts back what was there.
// Asking again moves on to another one. Once somebody switches the hiding off, posing() is false.
void pose(const LLUUID& root);void endPose();bool posing();
// Void swallowed the world: only you are left, on this screen alone. Whatever was hidden before comes back
// when it ends, and anything else that changes what is hidden ends it first.
void solitude(bool on);bool solitary();
bool hidden(LLViewerObject*);bool empty();void decoration(const LLUUID&);void drawBadge(int width,int height);
}
// Written in llaelophotostudio.cpp: only these objects came or went, so nothing else is built again.
namespace AeloPhoto{void refreshVisibility(const std::vector<LLUUID>& roots);}
