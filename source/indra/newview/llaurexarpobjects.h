#pragma once
#include <array>
#include <string>
#include "llsd.h"
#include "lluuid.h"
class LLViewerObject;
class LLVector3d;
namespace AurexaRPObjects {
std::string name(LLViewerObject*);LLUUID owner(LLViewerObject*);
void properties(const LLUUID&,const std::string&,const LLUUID&,const std::string& description=std::string());void update(double dt);bool nearType(const std::string& type);LLSD nearby();
bool assign(LLViewerObject*,const std::string&,const std::string&,const LLSD& effects=LLSD(),bool chooseAction=false,const std::string& kind=std::string());
void remove(const std::string&);void rename(const std::string&,const std::string&);void beginPick(const std::string&);
void cancelPick();
bool worldActions(S32 x, S32 y, MASK mask);
// action: index into the object's kind actions (AeloRPLabels), or -1 for its own effects.
bool activate(const LLUUID& assignment, int action = -1);
// Life-sim queue: starts the action now, or lines it up behind the current one.
bool enqueue(const LLUUID& assignment, int action = -1);
LLSD queued();            // verbs of the waiting actions, in order
void dequeue(size_t index);
bool busy();
void cancelCurrent();     // stop what is running; the next queued action starts
double remaining();       // seconds left on what is running
void stopActions();       // stop and clear the queue
// Label mode and the home list.
void setLabelMode(bool on);
bool labelModeActive();
void focus(const LLUUID& object);
LLSD home();              // labelled objects in this region, nearest first
LLSD suggestions();       // unlabelled nearby objects whose names say what they are
std::string room();       // room of the nearest labelled object, or empty
bool homeHere();
// Share my home: your labels are written into each labelled object's
// description as a short [aelo:Bed] tag, so guests using Aelo can use your
// bed, shower and the rest. Guests' labels live only while they are there.
bool sharingHome();
void setSharingHome(bool on);
int guestLabels();        // labels shared by this home's owner, in use now
bool relabel(const std::string& id, const std::string& kind, const std::string& name);
// Feedback: what was gained lately, which needs the running action raises
// (by how much in total), and the nearest labelled action that helps a need.
void logGain(const std::string& text);
LLSD recent();
std::array<double, 6> rising();
LLSD helperFor(int need); // {assignment, action, label} or undefined
std::string assignmentName(const LLUUID& assignment);
void drawTags();
void reset();double progress();std::string interaction();
}

namespace AurexaRPZones {
bool begin(const std::string& type,const std::string& label,bool polygon);
// Build mode helpers: drop the shape in progress, how many corners it has,
// draw on a level plane with its own snapping, and the zone under the pointer.
void cancelDraft();size_t draftPoints();void setDrawPlane(bool on,F32 z,F32 step);LLSD zoneAt(S32 x,S32 y);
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
