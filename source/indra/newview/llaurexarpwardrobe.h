#pragma once
#include "lluuid.h"
#include "llsd.h"
#include <vector>
namespace AurexaRPWardrobe {
bool allow(const std::vector<LLUUID>& items,bool detach=false,int attachmentPoint=0,bool notify=true);
bool allowAll(bool detach=false,bool notify=true);void unlockTemporarily();void reset();
}
