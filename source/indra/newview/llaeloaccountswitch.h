#ifndef LL_LLAELOACCOUNTSWITCH_H
#define LL_LLAELOACCOUNTSWITCH_H

#include "llpointer.h"

class LLCredential;

namespace AeloAccountSwitch
{
void registerFloater();
bool savePending();
void cancel();
void relaunch();
bool takeSelection(LLPointer<LLCredential>& account);
}

#endif
