#pragma once
#include "llsd.h"
#include "lluuid.h"
class LLViewerObject;
class LLVector3d;
namespace AurexaRPObjects {
std::string name(LLViewerObject*);LLUUID owner(LLViewerObject*);
void properties(const LLUUID&,const std::string&,const LLUUID&);void update(double dt);bool nearType(const std::string& type);LLSD nearby();
bool assign(LLViewerObject*,const std::string&,const std::string&,const LLSD& effects=LLSD());
void remove(const std::string&);void rename(const std::string&,const std::string&);void beginPick(const std::string&);
void cancelPick();
void reset();double progress();std::string interaction();
}

namespace AurexaRPZones {
bool begin(const std::string& type,const std::string& label,bool polygon);
bool drawing();bool setupActive();void cancel();bool pointer(S32 x,S32 y,bool down);void hover(S32 x,S32 y);
bool finish();bool undo(bool redo);bool overhead();bool beginEdit(const LLSD& zone,const std::string& mode);
void update(double dt);void draw();void reset();
bool hasClosets();bool contains(const std::string& type);
LLSD portable(const LLSD& zone);bool importZone(const LLSD& zone);bool starter(const std::string& type);bool studio(bool apply);
bool transform(LLSD& zone,double dx,double dy,double dz,double degrees,double scale);
bool assign(LLSD& zone,const LLUUID& object,bool anchor);
void touch(S32 x,S32 y);
LLSD current();LLSD servingSpots(bool nearby);bool setServingSpot(const std::string& label,const std::string& recipe,const LLUUID& remove,const LLVector3d* point=nullptr);std::string interaction();double progress();
}
