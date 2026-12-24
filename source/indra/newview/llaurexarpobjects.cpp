/** Local home-object registry and bounded interactions. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpobjects.h"
#include "llaelodollhousethings.h"
#include "llaurexarpobjectpicker.h"
#include "llaurexarp.h"
#include "llfloateraurexarp.h"
#include "llfloaterreg.h"
#include "llaeloflycam.h"
#include "lltoolmgr.h"
#include "llaurexathemepalette.h"
#include "llviewerparcelmgr.h"
#include "llviewercamera.h"
#include "llrender2dutils.h"
#include "llfontgl.h"
#include <ctime>
#include "llviewercontrol.h"
#include "llsdutil.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llviewerregion.h"
#include "llviewerobjectlist.h"
#include "llviewerobject.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llselectmgr.h"
#include "llframetimer.h"
#include "llsdutil_math.h"
#include "message.h"
#include <set>
#include <string_view>
#include <deque>
#include <array>
#include <algorithm>
#include "lluicolortable.h"
#include "llaurexaprofiledraw.h"
#include "llaeloappearance.h"
#include "llaelophotostudio.h"
#include "llaelorplabels.h"
#include "llbbox.h"
#include "llrender.h"
#include "llaelorpbuild.h"
#include "llaurexatools.h"
namespace {
std::string activeID,activeLabel;double elapsed=0,amount=0,nextFallback=0;LLUUID region;
std::map<LLUUID,std::string> names;std::set<LLUUID> requested;std::vector<LLUUID> queue;
std::map<LLUUID,LLUUID> owners;
// Share my home: descriptions as last seen, objects to untag, and timers.
std::map<LLUUID,std::string> descriptions;std::set<LLUUID> untag;double nextShare=0.,nextGuestScan=0.;
constexpr std::string_view homeTagStart="[aelo:";
std::string stripHomeTag(std::string description)
{
    const auto start=description.find(homeTagStart);
    if(start==std::string::npos)return description;
    const auto end=description.find(']',start);
    description.erase(start,end==std::string::npos?std::string::npos:end-start+1);
    LLStringUtil::trim(description);
    return description;
}
std::string homeTag(const LLSD& entry)
{
    std::string tag=std::string(homeTagStart)+entry["type"].asString();
    if(!entry["kind"].asString().empty())tag+="|"+entry["kind"].asString();
    return tag+"]";
}
void sendDescription(LLViewerObject* object,const std::string& description)
{
    if(!object||!object->getRegion()||!gMessageSystem)return;
    LLMessageSystem* msg=gMessageSystem;
    msg->newMessageFast(_PREHASH_ObjectDescription);
    msg->nextBlockFast(_PREHASH_AgentData);
    msg->addUUIDFast(_PREHASH_AgentID,gAgent.getID());
    msg->addUUIDFast(_PREHASH_SessionID,gAgent.getSessionID());
    msg->nextBlockFast(_PREHASH_ObjectData);
    msg->addU32Fast(_PREHASH_LocalID,object->getLocalID());
    msg->addStringFast(_PREHASH_Description,description);
    msg->sendReliable(object->getRegion()->getHost());
}
// Guests' labels are never kept: they go when you leave the region.
void removeGuestLabels()
{
    auto& entries=AurexaRP::data()["objects"];
    for(S32 i=S32(entries.size())-1;i>=0;--i)if(entries[i]["guest"].asBoolean())entries.erase(i);
}
// A label the owner shared, read from a [aelo:Type|kind] tag.
void readGuestLabel(const LLUUID& id,const std::string& name,const LLUUID& owner,const std::string& description)
{
    if(!AurexaRP::active()||owner.isNull()||owner==gAgent.getID()||!gAgent.getRegion())return;
    const auto start=description.find(homeTagStart);
    if(start==std::string::npos)return;
    const auto end=description.find(']',start);
    if(end==std::string::npos)return;
    std::string body=description.substr(start+homeTagStart.size(),end-start-homeTagStart.size());
    std::string type=body,kind;
    if(const auto bar=body.find('|');bar!=std::string::npos){type=body.substr(0,bar);kind=body.substr(bar+1);}
    if(type.empty()||type.size()>40||kind.size()>40||!AurexaRP::config()["objects"].has(type))return;
    auto* object=gObjectList.findObject(id);
    if(!object||object->isDead()||object->getRootEdit()!=object||object->getRegion()!=gAgent.getRegion())return;
    auto& entries=AurexaRP::data()["objects"];
    int guests=0;
    for(const auto& entry:llsd::inArray(entries))
    {
        if(entry["object"].asUUID()==id)return; // already labelled, by you or the owner
        if(entry["guest"].asBoolean())++guests;
    }
    if(guests>=32)return;
    LLSD entry;
    entry["id"]=LLUUID::generateNewID();entry["object"]=id;entry["region"]=gAgent.getRegion()->getRegionID();
    entry["position"]=ll_sd_from_vector3d(object->getPositionGlobal());entry["original_name"]=name.substr(0,255);
    entry["name"]=type;entry["type"]=type;if(!kind.empty())entry["kind"]=kind;
    entry["radius"]=AurexaRP::config()["interaction_radius"];entry["duration"]=AurexaRP::config()["interaction_seconds"];
    entry["mode"]="either";entry["effects"]=AurexaRP::config()["objects"][type];
    entry["guest"]=true;entry["shared_by"]=owner;
    entries.append(entry);
}
LLUUID manualAction;
// Actions chosen while another one is running: they start in order, each as
// soon as the resident is within reach of its object.
struct Job { LLUUID assignment; int action = -1; };
std::vector<Job> pending;
// Which of the running object's actions this is; -1 uses the entry's own effects.
int manualIndex = -1;
double activeDuration = 0., activeSpeed = 1.;
// Label mode, and a tag picked from the home list that glows for a moment.
bool labelMode = false;
LLUUID focusObject;
double focusUntil = 0.;
LLSD cachedSuggestions = LLSD::emptyArray();
double suggestionsAt = 0.;
// What the resident gained lately, newest first, for the Roleplay dashboard.
std::deque<std::string> recentGains;
// Things you sat on that already said what they do, so the note shows once per sit.
std::set<LLUUID> sittingStarted;
// The needs the running action is raising, for the HUD's rising arrows.
std::array<double, AeloRPLabels::NeedCount> risingNeeds{};
const AeloRPLabels::Kind& kindOf(const LLSD& entry)
{
    return AeloRPLabels::kindOf(entry["kind"].asString(), entry["type"].asString());
}
// An action that runs on the HUD: not the entry's own effects and not a window.
const AeloRPLabels::Action* timedAction(const LLSD& entry, int index)
{
    const auto& kind = kindOf(entry);
    if (index < 0 || size_t(index) >= kind.actionCount) return nullptr;
    const auto& action = kind.actions[size_t(index)];
    return action.seconds > 0 ? &action : nullptr;
}
std::string objectName(LLViewerObject* object){
 if(auto* node=LLSelectMgr::instance().getSelection()->findNode(object);node&&!node->mName.empty())return node->mName;
 auto it=names.find(object->getID());return it==names.end()?std::string():it->second;
}
void ask(LLViewerObject* object){if(object&&requested.size()<512&&requested.insert(object->getID()).second)queue.push_back(object->getID());}
LLViewerObject* resolve(LLSD& entry){
 if(!gAgent.getRegion()||entry["region"].asUUID()!=gAgent.getRegion()->getRegionID())return nullptr;
 auto* object=gObjectList.findObject(entry["object"].asUUID());
 if(!object){
  const auto origin=ll_vector3d_from_sd(entry["position"]);double best=std::clamp(AurexaRP::config()["fallback_radius"].asReal(),1.,32.);const auto original=entry["original_name"].asString();
  if(original.empty())return nullptr;
  for(const auto& pair:names)if(pair.second==original)if(auto* candidate=gObjectList.findObject(pair.first)){
   if(candidate->getRegion()!=gAgent.getRegion()||candidate->isAvatar()||candidate->isAttachment())continue;
   const double distance=(candidate->getPositionGlobal()-origin).length();if(distance<best){best=distance;object=candidate;}
  }
  if(object)entry["object"]=object->getID();
 }
 if(!object||object->isDead()||object->getRegion()!=gAgent.getRegion()||object->isAvatar()||object->isAttachment())return nullptr;
 entry["position"]=ll_sd_from_vector3d(object->getPositionGlobal());return object;
}
bool sittingOn(LLViewerObject* object){auto* parent=isAgentAvatarValid()?dynamic_cast<LLViewerObject*>(gAgentAvatarp->getParent()):nullptr;return parent&&parent->getRootEdit()==object->getRootEdit();}
}
namespace AurexaRPObjects {
std::string name(LLViewerObject* object){if(!object)return "";ask(object);return objectName(object);}
LLUUID owner(LLViewerObject* object)
{
    if (!object) return LLUUID::null;
    ask(object);
    const auto found=owners.find(object->getID());
    return found==owners.end()?LLUUID::null:found->second;
}
void properties(const LLUUID& object,const std::string& name,const LLUUID& owner,const std::string& description){
 if(!requested.count(object))return;
 if(descriptions.size()<512||descriptions.count(object))descriptions[object]=description;
 readGuestLabel(object,name,owner,description);
 if(names.size()<512||names.count(object))names[object]=name.substr(0,255);
 if(owners.size()<512||owners.count(object))owners[object]=owner;
 auto& entries=AurexaRP::data()["objects"];for(S32 i=0;i<entries.size();++i)if(entries[i]["object"].asUUID()==object)entries[i]["original_name"]=name.substr(0,255);
}
LLSD nearby(){
 LLSD out=LLSD::emptyArray();if(!gAgent.getRegion())return out;std::vector<std::pair<double,LLViewerObject*>> found;
 for(S32 i=0;i<gObjectList.getNumObjects();++i)if(auto* o=gObjectList.getObject(i)){
  if(o->isDead()||o->isAvatar()||o->isAttachment()||o->getRootEdit()!=o||o->getRegion()!=gAgent.getRegion())continue;
  const double distance=(o->getPositionGlobal()-gAgent.getPositionGlobal()).length();if(distance<=32.)found.emplace_back(distance,o);
 }
 std::sort(found.begin(),found.end(),[](const auto& a,const auto& b){return a.first<b.first;});
 for(size_t i=0;i<std::min(size_t(128),found.size());++i){auto* o=found[i].second;ask(o);LLSD row;row["id"]=o->getID();row["name"]=objectName(o);row["distance"]=found[i].first;out.append(row);}return out;
}
bool assign(LLViewerObject* object,const std::string& type,const std::string& label,const LLSD& effects,bool chooseAction,const std::string& kind){
 if(!AurexaRP::active()||!object||object->isDead()||object->isAvatar()||object->isAttachment()||object->getRegion()!=gAgent.getRegion()||!AurexaRP::config()["objects"].has(type))return false;
 object=object->getRootEdit();if(!object)return false;auto& entries=AurexaRP::data()["objects"];if(entries.size()>=64){AurexaRP::setStatus("Remove an assignment before adding more (64 maximum).");return false;}
 for(S32 i=0;i<entries.size();++i)if(entries[i]["object"].asUUID()==object->getID()&&entries[i]["type"].asString()==type){AurexaRP::setStatus("That object already has this role.");return false;}
 ask(object);LLSD entry;entry["id"]=LLUUID::generateNewID();entry["object"]=object->getID();entry["region"]=gAgent.getRegion()->getRegionID();entry["position"]=ll_sd_from_vector3d(object->getPositionGlobal());entry["original_name"]=objectName(object);entry["name"]=label.empty()?type:label.substr(0,80);entry["type"]=type;
 entry["radius"]=AurexaRP::config()["interaction_radius"];entry["duration"]=AurexaRP::config()["interaction_seconds"];entry["mode"]=chooseAction?"manual":"either";entry["effects"]=effects.isArray()&&effects.size()==4?effects:AurexaRP::config()["objects"][type];if(!kind.empty())entry["kind"]=kind;entries.append(entry);AurexaRP::save();AurexaRP::setStatus(chooseAction ? type+" assigned. Click it or use Ctrl+click with scripted objects." : type+" assigned. Move near it to interact.");return true;
}
void remove(const std::string& id){auto& entries=AurexaRP::data()["objects"];for(S32 i=0;i<entries.size();++i)if(entries[i]["id"].asString()==id){if(!entries[i]["guest"].asBoolean())untag.insert(entries[i]["object"].asUUID());entries.erase(i);break;}AurexaRP::save();}
void rename(const std::string& id,const std::string& name){auto& entries=AurexaRP::data()["objects"];for(S32 i=0;i<entries.size();++i)if(entries[i]["id"].asString()==id)entries[i]["name"]=name.substr(0,80);AurexaRP::save();}
void beginPick(const std::string& type)
{
    if (!AurexaRP::config()["objects"].has(type)) return;
    AurexaRPObjectPicker::begin({"Assign " + type, {}, false}, [type](const AurexaRPObjectPicker::Hit* hit)
    {
        if (hit) assign(gObjectList.findObject(hit->object), type, type);
    });
}
void reset(){cancelPick();pending.clear();manualIndex=-1;labelMode=false;focusObject.setNull();cachedSuggestions=LLSD::emptyArray();region.setNull();names.clear();owners.clear();requested.clear();queue.clear();nextFallback=0;}
void cancelPick(){AurexaRPObjectPicker::cancel();manualAction.setNull();manualIndex=-1;activeID.clear();activeLabel.clear();elapsed=amount=0;}
bool worldActions(S32 x, S32 y, MASK mask)
{
    // A click in the world closes an open action menu.
    if (auto* menu = LLFloaterReg::findInstance("aelo_rp_home_actions"); menu && menu->getVisible()) menu->closeFloater();
    if (AeloDollhouseThings::markersShown()) return false; // Dollhouse opens its own menu
    if (!gSavedSettings.getBOOL("AeloRoleplayHomeTool") || !AurexaRP::active() || AurexaRP::paused() ||
        (mask != MASK_NONE && mask != MASK_CONTROL) || AeloFlycam::active() || gAgentCamera.cameraMouselook() ||
        LLToolMgr::instance().inEdit() || AurexaRP::savedData()["objects"].size() == 0) return false;
    const auto picked = AurexaRPObjectPicker::raycastWorld(x, y, mask).getObject();
    auto* root = picked && !picked->isAvatar() && !picked->isAttachment() ? picked->getRootEdit() : nullptr;
    if (!root || root->getRegion() != gAgent.getRegion()) return false;
    const bool scripted = picked->flagHandleTouch() || picked->getClickAction() || root->flagHandleTouch() || root->getClickAction();
    if (mask == MASK_NONE && scripted) return false;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
    {
        if (entry["region"].asUUID() != region || entry["object"].asUUID() != root->getID()) continue;
        // Like a life-sim: click from across the room and the action waits in
        // the queue until you are close enough to start it.
        const auto distance = (root->getPositionGlobal() - gAgent.getPositionGlobal()).length();
        if (!sittingOn(root) && !AurexaRPStats::withinRange(distance, 24., true))
            return false;
        if (auto* popup = dynamic_cast<LLFloaterAeloHomeActions*>(LLFloaterReg::showInstance("aelo_rp_home_actions")))
        {
            popup->showFor(entry, x, y);
            return true;
        }
        break;
    }
    return false;
}

bool activate(const LLUUID& assignment, int action)
{
    if (!AurexaRP::active() || AurexaRP::paused() || assignment.isNull()) return false;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
    {
        if (entry["id"].asUUID() != assignment || entry["region"].asUUID() != region) continue;
        auto* object = gObjectList.findObject(entry["object"].asUUID());
        if (!object || object->isDead() || object->getRegion() != gAgent.getRegion()) return false;
        const auto distance = (object->getPositionGlobal() - gAgent.getPositionGlobal()).length();
        if (!sittingOn(object) && !AurexaRPStats::withinRange(distance, std::clamp(entry["radius"].asReal(), .5, 20.), true)) return false;
        manualAction = assignment;
        manualIndex = action;
        activeID.clear();
        elapsed = amount = 0.;
        return true;
    }
    return false;
}
std::string assignmentName(const LLUUID& assignment)
{
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
        if (entry["id"].asUUID() == assignment) return entry["name"].asString();
    return {};
}

namespace
{
std::string jobLabel(const Job& job)
{
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
        if (entry["id"].asUUID() == job.assignment)
        {
            const auto& kind = kindOf(entry);
            if (job.action >= 0 && size_t(job.action) < kind.actionCount && kind.key != std::string("other"))
                return kind.actions[size_t(job.action)].verb;
            return entry["name"].asString();
        }
    return {};
}
}

bool enqueue(const LLUUID& assignment, int action)
{
    if (!AurexaRP::active() || AurexaRP::paused() || assignment.isNull()) return false;
    if (manualAction.isNull() && pending.empty() && activate(assignment, action)) return true;
    const auto same = [&](const Job& job) { return job.assignment == assignment && job.action == action; };
    if ((assignment == manualAction && action == manualIndex) || std::any_of(pending.begin(), pending.end(), same)) return true;
    if (assignmentName(assignment).empty()) return false;
    if (pending.size() >= 3)
    {
        AurexaRP::setStatus("Your queue is full. Finish or stop an action first.");
        return false;
    }
    pending.push_back({assignment, action});
    AurexaRP::setStatus("Queued: " + jobLabel(pending.back()) + ".");
    return true;
}

LLSD queued()
{
    LLSD out = LLSD::emptyArray();
    for (const auto& job : pending) out.append(jobLabel(job));
    return out;
}

void dequeue(size_t index)
{
    if (index < pending.size()) pending.erase(pending.begin() + std::ptrdiff_t(index));
}

bool busy() { return manualAction.notNull() || !pending.empty(); }

void cancelCurrent()
{
    // The next queued action starts on the next update.
    manualAction.setNull();
    manualIndex = -1;
    activeID.clear();
    activeLabel.clear();
    elapsed = amount = 0.;
}

double remaining()
{
    if (manualAction.isNull()) return 0.;
    return std::max(0., (activeDuration - elapsed) / std::max(.01, activeSpeed));
}

void stopActions()
{
    const bool had = busy();
    pending.clear();
    cancelCurrent();
    if (had) AurexaRP::setStatus("Stopped.");
}

void logGain(const std::string& text)
{
    if (text.empty()) return;
    recentGains.push_front(text);
    while (recentGains.size() > 6) recentGains.pop_back();
}

LLSD recent()
{
    LLSD out = LLSD::emptyArray();
    for (const auto& line : recentGains) out.append(line);
    return out;
}

std::array<double, 6> rising()
{
    std::array<double, 6> out{};
    if (manualAction.notNull())
        for (size_t i = 0; i < out.size(); ++i) out[i] = risingNeeds[i];
    return out;
}

// The nearest labelled action that helps a need, for the dashboard's
// "Have a snack" buttons. Empty when nothing labelled here helps it.
LLSD helperFor(int need)
{
    LLSD best;
    if (!gAgent.getRegion() || need < 0 || need >= AeloRPLabels::NeedCount) return best;
    double bestDistance = 1.e9;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
    {
        if (entry["region"].asUUID() != gAgent.getRegion()->getRegionID()) continue;
        const auto& kind = kindOf(entry);
        for (size_t i = 0; i < kind.actionCount; ++i)
        {
            const auto& action = kind.actions[i];
            if (action.seconds <= 0 || action.restores[size_t(need)] < 5.) continue;
            const double distance = (ll_vector3d_from_sd(entry["position"]) - gAgent.getPositionGlobal()).length();
            // Prefer what is close; among near equals, what gives most.
            const double score = distance - action.restores[size_t(need)] * .05;
            if (score >= bestDistance) continue;
            bestDistance = score;
            best = LLSD::emptyMap();
            best["assignment"] = entry["id"];
            best["action"] = S32(i);
            best["label"] = std::string(action.verb) + " \xC2\xB7 " + entry["name"].asString();
        }
    }
    return best;
}

void setLabelMode(bool on)
{
    labelMode = on;
    suggestionsAt = 0.;
}

bool labelModeActive() { return labelMode; }

void focus(const LLUUID& object)
{
    focusObject = object;
    focusUntil = LLFrameTimer::getElapsedSeconds() + 4.;
}

bool sharingHome() { return AurexaRP::savedData()["options"]["share_home"].asBoolean(); }
void setSharingHome(bool on)
{
    AurexaRP::data()["options"]["share_home"] = on;
    AurexaRP::save();
    nextShare = 0.;
    AurexaRP::setStatus(on ? "Sharing your home: guests using Aelo can use your labelled things." :
        "Your home is no longer shared. Labels are being removed from your objects.");
}
int guestLabels()
{
    int count = 0;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"])) if (entry["guest"].asBoolean()) ++count;
    return count;
}

LLSD home()
{
    LLSD out = LLSD::emptyArray();
    if (!gAgent.getRegion()) return out;
    std::vector<std::pair<double, LLSD>> rows;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
    {
        if (entry["guest"].asBoolean() || entry["region"].asUUID() != gAgent.getRegion()->getRegionID()) continue;
        const auto& kind = kindOf(entry);
        LLSD row;
        row["id"] = entry["id"];
        row["object"] = entry["object"];
        row["name"] = entry["name"];
        row["kind"] = kind.key;
        row["detail"] = std::string(kind.title) + " \xC2\xB7 " + kind.helps;
        const double distance = (ll_vector3d_from_sd(entry["position"]) - gAgent.getPositionGlobal()).length();
        row["distance"] = distance;
        rows.emplace_back(distance, row);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& row : rows) out.append(row.second);
    return out;
}

LLSD suggestions()
{
    const double now = LLFrameTimer::getElapsedSeconds();
    if (now < suggestionsAt) return cachedSuggestions;
    suggestionsAt = now + 1.;
    cachedSuggestions = LLSD::emptyArray();
    if (!AurexaRP::active() || !gAgent.getRegion()) return cachedSuggestions;
    std::set<LLUUID> labelled;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"])) labelled.insert(entry["object"].asUUID());
    // Nearby things whose name says what they are and that are not labelled yet.
    for (const auto& row : llsd::inArray(nearby()))
    {
        if (cachedSuggestions.size() >= 6 || row["distance"].asReal() > 12.) break;
        const auto id = row["id"].asUUID();
        if (labelled.count(id)) continue;
        const auto& kind = AeloRPLabels::guess(row["name"].asString());
        if (&kind == &AeloRPLabels::kinds[AeloRPLabels::otherKind]) continue;
        auto* object = gObjectList.findObject(id);
        if (!object) continue;
        const auto size = object->getScale();
        if (std::max({size.mV[VX], size.mV[VY], size.mV[VZ]}) > 8.f) continue; // floors, walls, whole houses
        LLSD out = row;
        out["kind"] = kind.key;
        out["title"] = kind.title;
        cachedSuggestions.append(out);
    }
    return cachedSuggestions;
}

std::string room()
{
    if (!gAgent.getRegion()) return {};
    double best = 8.;
    std::string found;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
    {
        if (entry["region"].asUUID() != gAgent.getRegion()->getRegionID()) continue;
        const double distance = (ll_vector3d_from_sd(entry["position"]) - gAgent.getPositionGlobal()).length();
        const auto* name = kindOf(entry).room;
        if (distance < best && name && *name) { best = distance; found = name; }
    }
    return found;
}

bool homeHere()
{
    if (!gAgent.getRegion()) return false;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
        if (entry["region"].asUUID() == gAgent.getRegion()->getRegionID()) return true;
    return false;
}

bool relabel(const std::string& id, const std::string& kindKey, const std::string& name)
{
    const auto& kind = AeloRPLabels::byKey(kindKey);
    if (!AurexaRP::active() || !AurexaRP::config()["objects"].has(kind.role)) return false;
    auto& entries = AurexaRP::data()["objects"];
    for (S32 i = 0; i < entries.size(); ++i)
    {
        if (entries[i]["id"].asString() != id) continue;
        entries[i]["kind"] = kind.key;
        if (entries[i]["type"].asString() != kind.role)
        {
            entries[i]["type"] = kind.role;
            entries[i]["effects"] = AurexaRP::config()["objects"][kind.role];
        }
        entries[i]["name"] = (name.empty() ? std::string(kind.title) : name).substr(0, 80);
        AurexaRP::save();
        return true;
    }
    return false;
}

// Name tags over labelled objects, so a home reads at a glance. In label mode
// unlabelled things that look like something get a dashed "What is this?".
namespace
{
bool screenPoint(const LLVector3& agent, S32& x, S32& y)
{
    LLCoordGL point;
    if (!LLViewerCamera::getInstance()->projectPosAgentToScreen(agent, point, false)) return false;
    const auto scale = gViewerWindow->getDisplayScale();
    x = ll_round(F32(point.mX) / llmax(.01f, scale.mV[VX]));
    y = ll_round(F32(point.mY) / llmax(.01f, scale.mV[VY]));
    return true;
}

// The object's outline on screen, from the corners of its bounding box.
bool screenBounds(LLViewerObject* object, LLRect& out)
{
    const LLBBox box = object->getBoundingBoxAgent();
    const auto lo = box.getMinLocal(), hi = box.getMaxLocal();
    bool any = false;
    for (int corner = 0; corner < 8; ++corner)
    {
        const LLVector3 local(corner & 1 ? hi.mV[VX] : lo.mV[VX], corner & 2 ? hi.mV[VY] : lo.mV[VY],
            corner & 4 ? hi.mV[VZ] : lo.mV[VZ]);
        S32 x, y;
        if (!screenPoint(box.localToAgent(local), x, y)) return false;
        if (!any) out.set(x, y, x, y);
        else
        {
            out.mLeft = llmin(out.mLeft, x); out.mRight = llmax(out.mRight, x);
            out.mBottom = llmin(out.mBottom, y); out.mTop = llmax(out.mTop, y);
        }
        any = true;
    }
    return any && out.getWidth() < 4000 && out.getHeight() < 4000;
}

void outline(const LLRect& box, F32 thickness, const LLColor4& color)
{
    LLRect outer(box);
    outer.stretch(6);
    for (F32 t = 0.f; t < thickness; t += 1.f)
    {
        LLRect ring(outer);
        ring.stretch(-S32(t));
        gl_rect_2d(ring, color, false);
    }
}

void dashed(const LLRect& pill, const LLColor4& color)
{
    for (S32 x = pill.mLeft + 10; x < pill.mRight - 10; x += 8)
    {
        gl_rect_2d(x, pill.mTop, llmin(x + 4, pill.mRight - 10), pill.mTop - 1, color);
        gl_rect_2d(x, pill.mBottom + 1, llmin(x + 4, pill.mRight - 10), pill.mBottom, color);
    }
}
}

void drawTags()
{
    static LLCachedControl<bool> show(gSavedSettings, "AeloRoleplayObjectTags", true);
    if (!labelMode && AeloDollhouseThings::markersShown()) return; // Dollhouse shows its own
    if ((!show() && !labelMode) || !AurexaRP::active() || !gAgent.getRegion() || !gViewerWindow ||
        gAgentCamera.cameraMouselook() || AeloPhoto::cameraMode()) return;
    const auto* font = LLFontGL::getFontSansSerifSmall();
    const auto* bold = LLFontGL::getFontSansSerifSmallBold();
    if (!font) return;
    if (!bold) bold = font;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto regionID = gAgent.getRegion()->getRegionID();
    auto& colors = LLUIColorTable::instance();
    const LLColor4 surface = colors.getColor("AurexaOrbitSurface").get();
    const LLColor4 ink = colors.getColor("AurexaText").get();
    const LLColor4 accent = colors.getColor("AurexaOrbitAccent").get();
    const LLColor4 green(.435f, .812f, .592f, 1.f);
    const double now = LLFrameTimer::getElapsedSeconds();
    const auto pill = [&](S32 x, S32 y, const std::string& text, F32 alpha, bool filled, const LLColor4& dot,
        bool ask)
    {
        const S32 width = llmin(200, bold->getWidth(text) + (ask ? 22 : 34)), height = 24;
        const LLRect box(x - width / 2, y + height, x + width / 2, y);
        const LLColor4 rim = (filled ? accent : AurexaProfileDraw::mix(surface, ink, .22f)) % (.95f * alpha);
        AeloRPDraw::rounded(box, 12.f, rim, rim);
        LLRect face(box);
        face.stretch(-1);
        const LLColor4 fill = (filled ? accent : surface) % ((filled ? 1.f : .86f) * alpha);
        AeloRPDraw::rounded(face, 11.f, fill, fill);
        if (ask) dashed(box, ink % (.75f * alpha));
        S32 textLeft = box.mLeft + 11;
        if (!filled && !ask)
        {
            const LLColor4 mark = dot % alpha;
            AurexaProfileDraw::ellipse(LLRect(box.mLeft + 10, y + 16, box.mLeft + 18, y + 8), mark);
            textLeft = box.mLeft + 23;
        }
        const LLColor4 tone = (filled ? AeloAppearance::readable(LLColor4::white, accent, 4.5f) : ink) % alpha;
        bold->renderUTF8(text, 0, F32(textLeft), F32(y + height / 2), tone, LLFontGL::LEFT, LLFontGL::VCENTER,
            LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, box.getWidth() - (textLeft - box.mLeft) - 8, nullptr, true);
    };
    S32 drawn = 0;
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
    {
        if (drawn >= 14) break;
        if (entry["region"].asUUID() != regionID) continue;
        auto* object = gObjectList.findObject(entry["object"].asUUID());
        if (!object || object->isDead()) continue;
        const F32 distance = F32((object->getPositionGlobal() - gAgent.getPositionGlobal()).length());
        constexpr F32 reach = 24.f;
        if (distance > reach) continue;
        const std::string name = entry["name"].asString();
        if (name.empty()) continue;
        LLVector3 top = object->getPositionAgent();
        top.mV[VZ] += object->getScale().mV[VZ] * .5f + .25f;
        S32 x, y;
        if (!screenPoint(top, x, y)) continue;
        const bool current = manualAction.notNull() && entry["id"].asUUID() == manualAction;
        const bool focused = object->getID() == focusObject && now < focusUntil;
        // Fade over the last few metres instead of popping at the limit.
        const F32 alpha = llclamp((reach - distance) / 6.f, 0.f, 1.f);
        if (focused)
        {
            LLRect bounds;
            const F32 glow = .55f + .45f * F32(std::sin(now * 5.));
            if (screenBounds(object, bounds)) outline(bounds, 3.f, accent % (glow * alpha));
        }
        pill(x, y, name, alpha, current || focused, labelMode ? green : accent, false);
        if (current && amount > 0.)
        {
            const S32 width = llmin(200, bold->getWidth(name) + 34);
            const S32 left = x - width / 2 + 10, right = x + width / 2 - 10;
            gl_rect_2d(left, y - 3, right, y - 6, surface % (.8f * alpha));
            gl_rect_2d(left, y - 3, left + S32(F64(right - left) * amount), y - 6, accent % alpha);
        }
        ++drawn;
    }
    if (!labelMode) return;
    for (const auto& row : llsd::inArray(suggestions()))
    {
        auto* object = gObjectList.findObject(row["id"].asUUID());
        if (!object || object->isDead()) continue;
        LLRect bounds;
        if (!screenBounds(object, bounds)) continue;
        LLRect box(bounds);
        box.stretch(6);
        const LLColor4 dash = ink % .7f;
        for (S32 x = box.mLeft; x < box.mRight; x += 10)
        {
            gl_rect_2d(x, box.mTop, llmin(x + 6, box.mRight), box.mTop - 2, dash);
            gl_rect_2d(x, box.mBottom + 2, llmin(x + 6, box.mRight), box.mBottom, dash);
        }
        for (S32 y = box.mBottom; y < box.mTop; y += 10)
        {
            gl_rect_2d(box.mLeft, llmin(y + 6, box.mTop), box.mLeft + 2, y, dash);
            gl_rect_2d(box.mRight - 2, llmin(y + 6, box.mTop), box.mRight, y, dash);
        }
        pill(box.getCenterX(), box.mTop + 6, "What is this?", 1.f, false, ink, true);
    }
}

bool nearType(const std::string& type){if(!AurexaRP::active())return false;auto& entries=AurexaRP::data()["objects"];for(S32 i=0;i<entries.size();++i)if(entries[i]["type"].asString()==type)if(auto* object=resolve(entries[i])){
 const double radius=type=="Wardrobe"?gSavedPerAccountSettings.getF32("AurexaRPWardrobeRadius"):std::clamp(entries[i]["radius"].asReal(),.5,20.);
 if(AurexaRPStats::withinRange((object->getPositionGlobal()-gAgent.getPositionGlobal()).length(),radius,true))return true;
 }
 return false;}
void update(double dt){
 if(!gAgent.getRegion())return;
 if(region!=gAgent.getRegion()->getRegionID()){region=gAgent.getRegion()->getRegionID();manualAction.setNull();manualIndex=-1;pending.clear();names.clear();owners.clear();requested.clear();queue.clear();descriptions.clear();removeGuestLabels();nearby();nextGuestScan=0.;}
 const double now=LLFrameTimer::getElapsedSeconds();
 // Guests: things that come into view are checked for a shared label.
 if(AurexaRP::active()&&now>=nextGuestScan){nextGuestScan=now+20.;nearby();}
 // Owner: keep each labelled object's [aelo:...] tag in step with Share my home.
 if(now>=nextShare)
 {
  nextShare=now+2.;
  const bool share=AurexaRP::savedData()["options"]["share_home"].asBoolean();
  int sent=0;
  std::set<LLUUID> tagged;
  for(const auto& entry:llsd::inArray(AurexaRP::savedData()["objects"]))
  {
   if(sent>=4)break;
   if(entry["guest"].asBoolean()||entry["region"].asUUID()!=region||!tagged.insert(entry["object"].asUUID()).second)continue;
   auto* object=gObjectList.findObject(entry["object"].asUUID());
   if(!object||object->isDead()||!object->permYouOwner()||!object->permModify())continue;
   const auto known=descriptions.find(object->getID());
   if(known==descriptions.end()){ask(object);continue;}
   std::string want=stripHomeTag(known->second);
   if(share)
   {
    const auto tag=homeTag(entry);
    want=utf8str_truncate(want,S32(126-tag.size()));
    want=want.empty()?tag:want+" "+tag;
   }
   if(want!=known->second){sendDescription(object,want);known->second=want;++sent;}
  }
  for(auto it=untag.begin();it!=untag.end()&&sent<4;)
  {
   auto* object=gObjectList.findObject(*it);
   const auto known=descriptions.find(*it);
   bool stillLabelled=false;
   for(const auto& entry:llsd::inArray(AurexaRP::savedData()["objects"]))if(!entry["guest"].asBoolean()&&entry["object"].asUUID()==*it)stillLabelled=true;
   if(!stillLabelled&&object&&!object->isDead()&&known!=descriptions.end()&&object->permModify()&&known->second.find(homeTagStart)!=std::string::npos)
   {const auto plain=stripHomeTag(known->second);sendDescription(object,plain);known->second=plain;++sent;}
   it=untag.erase(it);
  }
 }
 if(now>=nextFallback){nextFallback=now+15.;bool missing=false;for(const auto& e:llsd::inArray(AurexaRP::data()["objects"]))if(e["region"].asUUID()==region&&!gObjectList.findObject(e["object"].asUUID()))missing=true;if(missing){requested.clear();queue.clear();nearby();}}
 for(int n=0;n<4&&!queue.empty();++n){const auto id=queue.back();queue.pop_back();if(auto* object=gObjectList.findObject(id)){LLMessageSystem* msg=gMessageSystem;msg->newMessageFast(_PREHASH_RequestObjectPropertiesFamily);msg->nextBlockFast(_PREHASH_AgentData);msg->addUUIDFast(_PREHASH_AgentID,gAgent.getID());msg->addUUIDFast(_PREHASH_SessionID,gAgent.getSessionID());msg->nextBlockFast(_PREHASH_ObjectData);msg->addU32Fast(_PREHASH_RequestFlags,0);msg->addUUIDFast(_PREHASH_ObjectID,id);msg->sendReliable(object->getRegion()->getHost());}}
 // Sitting or lying on a labelled thing (a bath, bed, sofa...) starts its
 // main action by itself, and keeps it going while a need it helps is not full.
 if(manualAction.isNull()&&pending.empty()&&isAgentAvatarValid()&&gAgentAvatarp->isSitting()&&!AurexaRP::paused()){
  for(const auto& e:llsd::inArray(AurexaRP::savedData()["objects"])){
   if(e["region"].asUUID()!=region)continue;
   auto* object=gObjectList.findObject(e["object"].asUUID());
   if(!object||object->isDead()||!sittingOn(object))continue;
   const auto* action=timedAction(e,0);
   if(!action)break;
   bool helps=false;
   for(size_t n=0;n<action->restores.size();++n)if(action->restores[n]>0.&&AurexaRP::stats()[n]<98.)helps=true;
   if(helps&&activate(e["id"].asUUID(),0)&&!sittingStarted.count(e["id"].asUUID())){
    sittingStarted.insert(e["id"].asUUID());
    AurexaRP::notice(std::string(action->doing)+" Â· "+AeloRPLabels::gains(action->restores)+" while you stay");
   }
   break;
  }
 }
 if(!isAgentAvatarValid()||!gAgentAvatarp->isSitting())sittingStarted.clear();
 // Start the next queued action once nothing is running and its object is in reach.
 if(manualAction.isNull()&&!pending.empty()){
  if(assignmentName(pending.front().assignment).empty())pending.erase(pending.begin());
  else if(activate(pending.front().assignment,pending.front().action))pending.erase(pending.begin());
 }
 auto& entries=AurexaRP::data()["objects"];S32 chosen=-1;double best=1.e9;
 const bool chooseAction = gSavedSettings.getBOOL("AeloRoleplayHomeTool");
 for(S32 i=0;i<entries.size()&&i<64;++i){auto& e=entries[i];// Kitchens and wardrobes only run an action the resident chose.
 if((e["type"].asString()=="Wardrobe"||e["type"].asString()=="Fridge/Kitchen")&&(manualAction.isNull()||e["id"].asUUID()!=manualAction))continue;
 if (manualAction.notNull() && e["id"].asUUID() != manualAction) continue;
 if (chooseAction && e["mode"].asString()=="manual" && manualAction.isNull()) continue;
 if(auto* object=resolve(e)){const double distance=(object->getPositionGlobal()-gAgent.getPositionGlobal()).length();const bool seated=sittingOn(object);const auto mode=e["mode"].asString();if((mode=="sit"&&!seated)||(mode=="near"&&!AurexaRPStats::withinRange(distance,std::clamp(e["radius"].asReal(),.5,20.),true)))continue;
 if((seated||AurexaRPStats::withinRange(distance,std::clamp(e["radius"].asReal(),.5,20.),true))&&distance<best){chosen=i;best=distance;}}
 }
 if(chosen<0){risingNeeds.fill(0.);if(manualAction.notNull())AurexaRP::setStatus("Action canceled. Move near the object to try again.");manualAction.setNull();manualIndex=-1;activeID.clear();activeLabel.clear();elapsed=amount=0;return;}
 auto& entry=entries[chosen];if(activeID!=entry["id"].asString()){activeID=entry["id"].asString();elapsed=0;}
 const auto* job=manualAction.notNull()?timedAction(entry,manualIndex):nullptr;
 activeLabel=job?std::string(job->doing):entry["name"].asString();
 const auto type=entry["type"].asString();
 const double speed=AurexaRP::interactionSpeed(AurexaRP::InteractionKind::Object,type);
 const double duration=job?std::clamp(job->seconds,1.,300.):std::clamp(entry["duration"].asReal(),1.,300.);
 const double before=std::clamp(elapsed/duration,0.,1.);
 elapsed+=std::clamp(dt,0.,2.)*speed;
 activeDuration=duration;activeSpeed=speed;
 amount=std::min(1.,elapsed/duration);
 const double bonus=type=="TV"&&isAgentAvatarValid()&&gAgentAvatarp->isSitting()?std::clamp(AurexaRP::config()["tv_seated_bonus"].asReal(),1.,3.):1.;
 risingNeeds.fill(0.);
 if(job)
 {
  // Life-sim actions raise needs while they run, so the bars climb as you
  // use the object; the full amount is in once it finishes.
  for(size_t i=0;i<risingNeeds.size();++i)risingNeeds[i]=job->restores[i]*bonus;
  if(amount>before)
  {
   LLSD gains=LLSD::emptyMap();
   for(int i=0;i<AurexaRPStats::Count;++i)if(job->restores[size_t(i)]!=0.)gains[AurexaRPStats::keys[size_t(i)]]=job->restores[size_t(i)];
   AurexaRP::restore(gains,(amount-before)*bonus);
  }
 }
 if(amount>=1.){
  if (manualAction.notNull() && job)
  {
   std::array<double,AeloRPLabels::NeedCount> total{};
   for(size_t i=0;i<total.size();++i)total[i]=job->restores[i]*bonus;
   const auto summary=AeloRPLabels::gains(total);
   logGain(std::string(job->verb)+(summary.empty()?std::string():" \xC2\xB7 "+summary));
   AurexaRP::save();AurexaRP::notice(std::string("Done: ")+job->verb+(summary.empty()?std::string("."):" \xC2\xB7 "+summary));
   manualAction.setNull();manualIndex=-1;risingNeeds.fill(0.);
  }
  else if (manualAction.notNull()) { AurexaRP::restore(entry["effects"],duration*bonus);AurexaRP::save();AurexaRP::notice(activeLabel+" complete.");manualAction.setNull();manualIndex=-1; }
  else AurexaRP::restore(entry["effects"],dt*bonus*speed); // the speed slider sets how fast it fills
 }
}
double progress(){return manualAction.notNull()||AurexaRPZones::interaction().empty()?amount:AurexaRPZones::progress();}
std::string interaction(){if(manualAction.notNull())return activeLabel;const auto zone=AurexaRPZones::interaction();return zone.empty()?activeLabel:zone;}
}

namespace
{
using Ring=std::vector<LLVector3>;
constexpr int zoneLimit=128, cornerLimit=64;
constexpr F32 grid=.5f;
struct Draft
{
    LLUUID region;
    int parcel=0;
    std::string type,label;
    bool polygon=false,dragging=false;
    Ring points,redo,original;
    LLVector3 cursor,dragStart;
    std::string editMode;
    LLSD zone;
    int handle=-1;
};
struct Outline
{
    LLSD zone;
    Ring points;
};
Draft draft;
// Build mode draws on a level plane (one per floor) with its own snapping.
bool planeOverride = false;
F32 planeZ = 0.f, snapStep = .5f;
struct CameraReturn
{
    LLUUID region;
    LLAgentCamera::PhotoView view;
};
CameraReturn setupView;
struct ZoneEdit
{
    LLSD before,after;
};
std::vector<ZoneEdit> undoEdits,redoEdits;
std::vector<Outline> outlines,studioPreview;
LLSD selectedZone;
LLUUID zoneRegion,touched;
int zoneParcel=0;
double zoneElapsed=0.,zoneProgress=0.,lastTouch=0.;
std::string zoneLabel;

double zoneDuration(const LLSD& zone)
{
    const auto& duration=zone["duration"];
    return duration.isDefined()?std::clamp(duration.asReal(),1.,300.):12.;
}

int parcelID(){return LLViewerParcelMgr::instance().getAgentParcelId();}

bool currentParcel(const LLSD& zone)
{
    return gAgent.getRegion()&&parcelID()>0&&zone["region"].asUUID()==gAgent.getRegion()->getRegionID()
        &&zone["parcel"].asInteger()==parcelID();
}

Ring rectangle(const LLVector3& a,const LLVector3& b)
{
    return {{a.mV[VX],a.mV[VY],a.mV[VZ]},{b.mV[VX],a.mV[VY],a.mV[VZ]},
            {b.mV[VX],b.mV[VY],a.mV[VZ]},{a.mV[VX],b.mV[VY],a.mV[VZ]}};
}

F32 cross(const LLVector3& a,const LLVector3& b,const LLVector3& c)
{
    return (b.mV[VX]-a.mV[VX])*(c.mV[VY]-a.mV[VY])-(b.mV[VY]-a.mV[VY])*(c.mV[VX]-a.mV[VX]);
}

bool onEdge(const LLVector3& a,const LLVector3& b,const LLVector3& c)
{
    return std::abs(cross(a,b,c))<.0001f
        &&c.mV[VX]>=std::min(a.mV[VX],b.mV[VX])&&c.mV[VX]<=std::max(a.mV[VX],b.mV[VX])
        &&c.mV[VY]>=std::min(a.mV[VY],b.mV[VY])&&c.mV[VY]<=std::max(a.mV[VY],b.mV[VY]);
}

F32 area(const Ring& points)
{
    if(points.size()<3) return 0;
    F32 sum=0;
    for(size_t i=0,j=points.size()-1;i<points.size();j=i++)
        sum+=points[j].mV[VX]*points[i].mV[VY]-points[i].mV[VX]*points[j].mV[VY];
    return std::abs(sum)*.5f;
}

bool validRing(const Ring& points,F32 width)
{
    if(points.size()<3||points.size()>cornerLimit||area(points)<.25f) return false;
    for(size_t i=0;i<points.size();++i)
    {
        const auto& a=points[i];
        const auto& b=points[(i+1)%points.size()];
        if(!a.isFinite()||a.mV[VX]<0||a.mV[VY]<0||a.mV[VX]>=width||a.mV[VY]>=width
           ||a.mV[VZ]<-64||a.mV[VZ]>4096||(b-a).lengthSquared()<.0625f) return false;
        for(size_t j=i+2;j<points.size();++j)
        {
            if(i==0&&j+1==points.size()) continue;
            const auto& c=points[j];
            const auto& d=points[(j+1)%points.size()];
            if(onEdge(a,b,c)||onEdge(a,b,d)||onEdge(c,d,a)||onEdge(c,d,b)) return false;
            if(cross(a,b,c)*cross(a,b,d)<0&&cross(c,d,a)*cross(c,d,b)<0) return false;
        }
    }
    return true;
}

Ring pointsFor(const LLSD& zone)
{
    Ring points;
    const auto list=zone["points"];
    if(!list.isArray()||list.size()<3||list.size()>cornerLimit) return points;
    for(const auto& item:llsd::inArray(list))
    {
        if(!item.isArray()||item.size()!=3) return {};
        for(int i=0;i<3;++i)
            if((!item[i].isInteger()&&!item[i].isReal())||!std::isfinite(item[i].asReal())) return {};
        points.push_back(ll_vector3_from_sd(item));
    }
    return points;
}

LLSD encodeRing(const Ring& points)
{
    LLSD list=LLSD::emptyArray();
    for(const auto& point:points) list.append(ll_sd_from_vector3(point));
    return list;
}

bool isLocalFurniture(const LLViewerObject* object)
{
    return object&&!object->isDead()&&!object->isAvatar()&&!object->isAttachment()
        &&object->getRegion()==gAgent.getRegion();
}

LLViewerObject* localRoot(const LLUUID& id)
{
    auto* object=gObjectList.findObject(id);
    return isLocalFurniture(object)?object->getRootEdit():nullptr;
}

LLViewerObject* currentSeat()
{
    if(!isAgentAvatarValid()||!gAgentAvatarp->isSitting()) return nullptr;
    auto* seat=dynamic_cast<LLViewerObject*>(gAgentAvatarp->getParent());
    return isLocalFurniture(seat)?seat:nullptr;
}

Ring worldPoints(const LLSD& zone)
{
    auto points=pointsFor(zone);
    if(auto* anchor=localRoot(zone["anchor"].asUUID());anchor&&zone["anchor_origin"].isArray())
    {
        const auto shift=anchor->getPositionRegion()-ll_vector3_from_sd(zone["anchor_origin"]);
        for(auto& point:points) point+=shift;
    }
    return points;
}

F32 zoneHeight(const LLSD& zone)
{
    return zone["height"].isDefined()?llclamp(F32(zone["height"].asReal()),.5f,30.f):3.f;
}

bool inside(const Ring& points,const LLVector3& pos,F32 height,bool bedSeat=false)
{
    if(points.size()<3||!AurexaRPStats::withinZoneHeight(pos.mV[VZ],points.front().mV[VZ],height,bedSeat))
        return false;
    bool hit=false;
    for(size_t i=0,j=points.size()-1;i<points.size();j=i++)
    {
        const auto& a=points[j];
        const auto& b=points[i];
        if(onEdge(a,b,pos)) return true;
        if((a.mV[VY]>pos.mV[VY])!=(b.mV[VY]>pos.mV[VY])
           &&pos.mV[VX]<(b.mV[VX]-a.mV[VX])*(pos.mV[VY]-a.mV[VY])/(b.mV[VY]-a.mV[VY])+a.mV[VX])
            hit=!hit;
    }
    return hit;
}

bool bedPartInside(const Ring& points,F32 height,const LLViewerObject* part)
{
    return part&&LLViewerParcelMgr::instance().inAgentParcel(part->getPositionGlobal())
        &&inside(points,part->getPositionRegion(),height,true);
}

bool insideParcel(const Ring& points)
{
    auto* region=gAgent.getRegion();
    if(!region) return false;
    for(const auto& point:points)
        if(!LLViewerParcelMgr::instance().inAgentParcel(region->getPosGlobalFromRegion(point))) return false;
    return true;
}

bool addZone(LLSD zone,const Ring& points)
{
    auto* region=gAgent.getRegion();
    if(!AurexaRP::active()||!region||parcelID()<=0||!validRing(points,region->getWidth())
        ||!AurexaRP::config()["objects"].has(zone["type"].asString())
        ||AurexaRP::savedData()["zones"].size()>=zoneLimit||!insideParcel(points)) return false;
    zone["id"]=LLUUID::generateNewID();
    zone["region"]=region->getRegionID();
    zone["parcel"]=parcelID();
    zone["points"]=encodeRing(points);
    zone["enabled"]=true;
    AurexaRP::data()["zones"].append(zone);
    AurexaRP::save();
    AurexaRP::setStatus("Zone saved for this parcel.");
    return true;
}

LLVector3 centerOf(const Ring& ring)
{
    LLVector3 center;
    for(const auto& point:ring) center+=point;
    if(!ring.empty()) center*=1.f/F32(ring.size());
    return center;
}

bool saveEdit(const LLSD& row)
{
    const auto& zones=AurexaRP::savedData()["zones"];
    for(int i=0;i<zones.size();++i)
        if(zones[i]["id"].asUUID()==row["id"].asUUID())
        {
            AurexaRP::data()["zones"][i]=row;
            AurexaRP::save();
            return true;
        }
    return false;
}

void restoreSetupView()
{
    const auto saved=setupView;
    setupView=CameraReturn();
    if(saved.region.isNull()||!gAgent.getRegion()||saved.region!=gAgent.getRegion()->getRegionID()
       ||gAgentCamera.cameraMouselook()||gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE) return;
    gAgentCamera.restorePhotoView(saved.view);
}

bool sample(S32 x,S32 y,LLVector3& point)
{
    auto* region=gAgent.getRegion();
    if(!gViewerWindow||!region||draft.region!=region->getRegionID()||draft.parcel!=parcelID()) return false;
    LLVector3d position;
    if(planeOverride)
    {
        // A new room starts on the surface you can see under the pointer, so
        // it is never drawn up on a roof that is hidden from view.
        if(draft.points.empty()&&draft.editMode.empty())
        {
            LLVector3d seen;
            if(AurexaTools::visiblePointUnderMouse(x,y,seen))
                planeZ=region->getPosRegionFromGlobal(seen).mV[VZ];
        }
        if(!gViewerWindow->mousePointOnPlaneGlobal(position,x,y,region->getPosGlobalFromRegion(LLVector3(0.f,0.f,planeZ)),
                                                   LLVector3(0,0,1))) return false;
        point=region->getPosRegionFromGlobal(position);
        point.mV[VZ]=planeZ;
        for(int i=0;i<2;++i) point.mV[i]=std::round(point.mV[i]/snapStep)*snapStep;
        return point.isFinite()&&point.mV[VX]>=0&&point.mV[VY]>=0
            &&point.mV[VX]<region->getWidth()&&point.mV[VY]<region->getWidth();
    }
    if(draft.points.empty())
    {
        const auto pick=gViewerWindow->pickImmediate(x,y,false,true);
        const auto object=pick.getObject();
        if(pick.mPickType!=LLPickInfo::PICK_LAND&&(!object||object->isAvatar()||object->isAttachment()
           ||object->getRegion()!=region)) return false;
        position=pick.mPosGlobal;
    }
    else if(!gViewerWindow->mousePointOnPlaneGlobal(position,x,y,region->getPosGlobalFromRegion(draft.points.front()),
                                                    LLVector3(0,0,1))) return false;
    point=region->getPosRegionFromGlobal(position);
    for(int i=0;i<2;++i) point.mV[i]=std::round(point.mV[i]/grid)*grid;
    return point.isFinite()&&point.mV[VX]>=0&&point.mV[VY]>=0
        &&point.mV[VX]<region->getWidth()&&point.mV[VY]<region->getWidth();
}

LLColor4 zoneColor(const LLSD& zone)
{
    const auto& p=AurexaThemePalette::current();
    const auto color=zone["color"].asString();
    if(color.size()==6&&color.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos)
    {
        const auto rgb=std::stoul(color,nullptr,16);
        return LLColor4(F32(rgb>>16)/255.f,F32((rgb>>8)&255)/255.f,F32(rgb&255)/255.f,1);
    }
    const auto type=zone["type"].asString();
    if(type=="Bed") return p.fills[0];
    if(type=="Fridge/Kitchen") return p.fills[1];
    if(type=="Shower"||type=="Toilet/Bath") return p.fills[2];
    if(type=="TV") return p.fills[3];
    return p.accent;
}

bool project(const LLVector3& p,LLCoordGL& screen)
{
    // Points off the edge of the window still project; only points behind the
    // camera do not. Rejecting off-screen corners hid a whole room as soon as
    // one corner left the view, such as when zooming in from above.
    const auto* camera=LLViewerCamera::getInstance();
    const LLVector3 agent=gAgent.getRegion()->getPosAgentFromRegion(p);
    camera->projectPosAgentToScreen(agent,screen,false);
    LLVector3 toPoint=agent-camera->getOrigin();
    return toPoint*camera->getAtAxis()>camera->getNear();
}

void edge(const LLVector3& a,const LLVector3& b,const LLColor4& color)
{
    LLCoordGL x,y;
    if(project(a,x)&&project(b,y)) gl_line_2d(x.mX,x.mY,y.mX,y.mY,color);
}

// What a zone gives, for its label: "+70 Hygiene".
std::string zoneGain(const LLSD& zone)
{
    const double duration=zoneDuration(zone);
    std::array<double,AeloRPLabels::NeedCount> gains{};
    if(zone["effects"].isMap())
        for(int i=0;i<AurexaRPStats::Count;++i) gains[size_t(i)]=zone["effects"][AurexaRPStats::keys[i]].asReal()*duration;
    else
    {
        const auto& base=AurexaRP::config()["objects"][zone["type"].asString()];
        for(int i=0;i<4&&i<base.size();++i) gains[size_t(i)]=base[i].asReal()*duration;
    }
    return AeloRPLabels::gains(gains);
}

// The redesign's zone: a soft glow on the floor, a slow light running along
// the edge and one plain label. Drawn on screen from projected corners, so it
// costs a few triangles per zone and nothing in the 3D passes.
void drawVolume(const Ring& points,const LLSD& zone,F32 opacity)
{
    if(points.empty()) return;
    const bool building=AeloRPBuild::active();
    const auto look=zone["look"].asString();
    if(look=="hidden"&&!building&&!AurexaRPZones::drawing()) return;
    const auto color=zoneColor(zone);
    const auto center=centerOf(points);
    // Fade with distance instead of popping at the limit.
    if(!building)
    {
        const auto at=gAgent.getRegion()->getPosRegionFromGlobal(gAgent.getPositionGlobal());
        const F32 distance=(center-at).length();
        opacity*=llclamp((24.f-distance)/6.f,0.f,1.f);
        if(opacity<=.01f) return;
    }
    std::vector<LLCoordGL> screen;
    screen.reserve(points.size());
    for(const auto& point:points)
    {
        LLCoordGL at;
        if(!project(point+LLVector3(0,0,.03f),at)) return;
        screen.push_back(at);
    }
    LLCoordGL middle;
    if(!project(center+LLVector3(0,0,.03f),middle)) return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if(look!="outline")
    {
        // Brighter in the middle, softer at the edges.
        gGL.begin(LLRender::TRIANGLES);
        for(size_t i=0,j=screen.size()-1;i<screen.size();j=i++)
        {
            gGL.color4fv((color%(.30f*opacity)).mV);
            gGL.vertex2i(middle.mX,middle.mY);
            gGL.color4fv((color%(.14f*opacity)).mV);
            gGL.vertex2i(screen[j].mX,screen[j].mY);
            gGL.vertex2i(screen[i].mX,screen[i].mY);
        }
        gGL.end();
    }
    // Edge: a 2 px line and a short light that travels around it.
    F32 perimeter=0.f;
    std::vector<F32> lengths;
    for(size_t i=0,j=screen.size()-1;i<screen.size();j=i++)
    {
        const F32 dx=F32(screen[i].mX-screen[j].mX),dy=F32(screen[i].mY-screen[j].mY);
        lengths.push_back(std::sqrt(dx*dx+dy*dy));
        perimeter+=lengths.back();
        gl_line_2d(screen[j].mX,screen[j].mY,screen[i].mX,screen[i].mY,color%(.85f*opacity));
        gl_line_2d(screen[j].mX,screen[j].mY+1,screen[i].mX,screen[i].mY+1,color%(.45f*opacity));
    }
    static LLCachedControl<bool> reduced(gSavedSettings,"AurexaReducedMotion",false);
    if(!reduced()&&perimeter>40.f)
    {
        F32 travel=F32(std::fmod(LLFrameTimer::getElapsedSeconds()*.18,1.))*perimeter;
        for(size_t i=0,j=screen.size()-1;i<screen.size();j=i++)
        {
            const F32 length=lengths[i];
            if(travel>length){travel-=length;continue;}
            const F32 a=travel/llmax(1.f,length),b=llmin(1.f,(travel+perimeter*.06f)/llmax(1.f,length));
            const S32 x1=screen[j].mX+S32((screen[i].mX-screen[j].mX)*a),y1=screen[j].mY+S32((screen[i].mY-screen[j].mY)*a);
            const S32 x2=screen[j].mX+S32((screen[i].mX-screen[j].mX)*b),y2=screen[j].mY+S32((screen[i].mY-screen[j].mY)*b);
            gl_line_2d(x1,y1,x2,y2,LLColor4::white%(.9f*opacity));
            gl_line_2d(x1,y1+1,x2,y2+1,LLColor4::white%(.5f*opacity));
            break;
        }
    }
    // Label: colour dot, room name and what it gives; a ring fills while it runs.
    const auto* bold=LLFontGL::getFontSansSerifSmallBold();
    const auto* small=LLFontGL::getFontSansSerifSmall();
    if(bold&&small)
    {
        const std::string name=zone["name"].asString();
        const std::string gain=zoneGain(zone);
        const S32 w=24+bold->getWidth(name)+(gain.empty()?8:small->getWidth(gain)+16);
        const LLRect pill(middle.mX-w/2,middle.mY+40,middle.mX+w/2,middle.mY+14);
        const auto& theme=AurexaThemePalette::current();
        AeloRPDraw::rounded(pill,13.f,theme.text%(.16f*opacity),theme.text%(.16f*opacity));
        LLRect face(pill);
        face.stretch(-1);
        AeloRPDraw::rounded(face,12.f,theme.surface%(.86f*opacity),theme.surface%(.86f*opacity));
        const LLRect dot(pill.mLeft+9,pill.getCenterY()+5,pill.mLeft+19,pill.getCenterY()-5);
        AurexaProfileDraw::ellipse(dot,color%opacity);
        const bool running=zone["id"].asString()==selectedZone["id"].asString()&&zoneProgress>0.;
        if(running)
        {
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.color4fv((color%opacity).mV);
            const F32 cx=F32(dot.getCenterX()),cy=F32(dot.getCenterY());
            const S32 steps=24;
            gGL.begin(LLRender::LINES);
            for(S32 k=0;k<S32(steps*zoneProgress);++k)
            {
                const F32 a1=F_PI_BY_TWO-F_TWO_PI*k/steps,a2=F_PI_BY_TWO-F_TWO_PI*(k+1)/steps;
                gGL.vertex2f(cx+8.f*std::cos(a1),cy+8.f*std::sin(a1));
                gGL.vertex2f(cx+8.f*std::cos(a2),cy+8.f*std::sin(a2));
            }
            gGL.end();
        }
        F32 right=0.f;
        bold->renderUTF8(name,0,F32(pill.mLeft+25),F32(pill.getCenterY()),theme.text%opacity,LLFontGL::LEFT,LLFontGL::VCENTER,
            LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,w-30,&right);
        if(!gain.empty())
            small->renderUTF8(gain,0,right+8.f,F32(pill.getCenterY()),LLColor4(.56f,.88f,.69f,1.f)%opacity,LLFontGL::LEFT,
                LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
    }
    if(AurexaRPZones::setupActive())
        for(const auto& spot:llsd::inArray(zone["serving"]))
        {
            LLCoordGL marker;
            if(!project(points.front()+ll_vector3_from_sd(spot["offset"]),marker)) continue;
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            const auto ink=color%opacity;
            gGL.color4fv(ink.mV);
            gl_circle_2d(F32(marker.mX),F32(marker.mY),5,16,false);
            LLFontGL::getFontSansSerifSmall()->renderUTF8(spot["name"].asString(),0,F32(marker.mX+9),F32(marker.mY),
                AurexaThemePalette::current().text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::DROP_SHADOW);
        }
}

// The floor grid for build mode: 0.5 m squares around the view, brighter
// every metre, on the drawing plane.
void drawBuildGrid()
{
    auto* region=gAgent.getRegion();
    if(!region) return;
    const auto at=region->getPosRegionFromGlobal(gAgent.getPositionGlobal());
    const F32 step=snapStep>=.5f?snapStep:1.f,reach=20.f;
    const F32 ox=std::round(at.mV[VX]/step)*step,oy=std::round(at.mV[VY]/step)*step;
    const auto ink=AurexaThemePalette::current().text;
    const S32 lines=S32(reach/step);
    for(S32 i=-lines;i<=lines;++i)
    {
        const F32 offset=F32(i)*step;
        const bool metre=std::fmod(std::fabs(offset),1.f)<.01f;
        const auto color=ink%(metre?.22f:.10f);
        edge(LLVector3(ox+offset,oy-reach,planeZ+.02f),LLVector3(ox+offset,oy+reach,planeZ+.02f),color);
        edge(LLVector3(ox-reach,oy+offset,planeZ+.02f),LLVector3(ox+reach,oy+offset,planeZ+.02f),color);
    }
}
}

namespace AurexaRPZones
{
bool begin(const std::string& type,const std::string& label,bool polygon)
{
    if(!AurexaRP::active()||!gAgent.getRegion()||parcelID()<=0||!AurexaRP::config()["objects"].has(type)) return false;
    studioPreview.clear();
    draft=Draft();
    draft.region=gAgent.getRegion()->getRegionID();
    draft.parcel=parcelID();
    draft.type=type;
    draft.label=label.empty()?type:label.substr(0,80);
    draft.polygon=polygon;
    AurexaRP::setStatus(polygon?"Click corners. Use Finish polygon to save or Esc to cancel.":
        "Drag across the floor to draw the zone. Press Esc to cancel.");
    return true;
}

bool drawing(){return !draft.type.empty();}
void cancelDraft(){draft=Draft();}
size_t draftPoints(){return draft.points.size();}
void setDrawPlane(bool on,F32 z,F32 step){planeOverride=on;planeZ=z;snapStep=llclamp(step,.05f,4.f);}
// The zone under the pointer on the drawing plane, smallest first.
LLSD zoneAt(S32 x,S32 y)
{
    auto* region=gAgent.getRegion();
    if(!region||!gViewerWindow) return LLSD();
    LLVector3d hit;
    const F32 z=planeOverride?planeZ:region->getPosRegionFromGlobal(gAgent.getPositionGlobal()).mV[VZ]-.9f;
    if(!gViewerWindow->mousePointOnPlaneGlobal(hit,x,y,region->getPosGlobalFromRegion(LLVector3(0.f,0.f,z)),LLVector3(0,0,1)))
        return LLSD();
    const auto p=region->getPosRegionFromGlobal(hit);
    LLSD best;
    F32 bestArea=F32_MAX;
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
    {
        if(!currentParcel(zone)) continue;
        const auto ring=worldPoints(zone);
        if(ring.size()<3) continue;
        bool in=false;
        for(size_t i=0,j=ring.size()-1;i<ring.size();j=i++)
            if(((ring[i].mV[VY]>p.mV[VY])!=(ring[j].mV[VY]>p.mV[VY]))&&
               (p.mV[VX]<(ring[j].mV[VX]-ring[i].mV[VX])*(p.mV[VY]-ring[i].mV[VY])/(ring[j].mV[VY]-ring[i].mV[VY])+ring[i].mV[VX]))
                in=!in;
        const F32 size=area(ring);
        if(in&&size<bestArea){bestArea=size;best=zone;}
    }
    return best;
}
bool setupActive(){return drawing()||setupView.region.notNull()||!studioPreview.empty();}
void cancel(){draft=Draft();studioPreview.clear();restoreSetupView();}

bool overhead()
{
    if(!AurexaRP::active()||!gAgent.getRegion()||gAgentCamera.cameraMouselook()) return false;
    if(setupView.region.notNull()){restoreSetupView();return true;}
    setupView.region=gAgent.getRegion()->getRegionID();
    setupView.view=gAgentCamera.capturePhotoView();
    const auto focus=gAgent.getPositionGlobal();
    gAgentCamera.setFocusOnAvatar(false,false,false);
    // Slight offset keeps the world-up orientation stable directly above the avatar.
    gAgentCamera.setCameraPosAndFocusGlobal(focus+LLVector3d(0.,-1.,16.),focus,LLUUID::null);
    return true;
}

bool beginEdit(const LLSD& zone,const std::string& mode)
{
    if(!currentParcel(zone)||(mode!="move"&&mode!="resize"&&mode!="rotate")) return false;
    const auto points=worldPoints(zone);
    if(points.size()<3||!begin(zone["type"].asString(),zone["name"].asString(),false)) return false;
    draft.points=points;
    draft.original=points;
    draft.zone=zone;
    draft.editMode=mode;
    draft.cursor=points.front();
    AurexaRP::setStatus(mode=="resize"?"Drag a corner handle on the floor. Press Esc to finish editing.":
        mode=="rotate"?"Drag around the center handle to rotate. Press Esc to finish editing.":
        "Drag on the zone’s floor plane to move it. Press Esc to finish editing.");
    return true;
}
bool finish()
{
    if(!draft.editMode.empty()){cancel();return true;}
    const auto ring=draft.polygon?draft.points:draft.points.empty()?Ring():rectangle(draft.points.front(),draft.cursor);
    LLSD row;
    row["type"]=draft.type;
    row["name"]=draft.label;
    row["height"]=3.;
    if(!drawing()||!gAgent.getRegion()||draft.region!=gAgent.getRegion()->getRegionID()||draft.parcel!=parcelID()
        ||!addZone(row,ring))
    {
        AurexaRP::setStatus("Draw a valid zone with at least three non-crossing corners on this parcel.");
        return false;
    }
    cancel();
    return true;
}

bool pointer(S32 x,S32 y,bool down)
{
    if(down&&AurexaRP::active()&&AeloRPBuild::active()&&
       (AeloRPBuild::tool()==AeloRPBuild::Tool::Move||AeloRPBuild::tool()==AeloRPBuild::Tool::Resize))
    {
        const auto hit=zoneAt(x,y);
        if(hit.isMap()&&(!drawing()||draft.zone["id"].asUUID()!=hit["id"].asUUID()))
        {
            draft=Draft();
            beginEdit(hit,AeloRPBuild::tool()==AeloRPBuild::Tool::Move?"move":"resize");
        }
    }
    if(!drawing()||!AurexaRP::active()) return false;
    LLVector3 point;
    if(!draft.editMode.empty())
    {
        if(down)
        {
            if(!sample(x,y,point)) return true;
            draft.dragStart=point;
            draft.handle=-1;
            if(draft.editMode=="resize")
            {
                F32 best=19.f*19.f;
                for(int i=0;i<int(draft.points.size());++i)
                {
                    LLCoordGL screen;
                    if(!project(draft.points[i],screen)) continue;
                    const F32 dx=F32(x-screen.mX),dy=F32(y-screen.mY);
                    if(dx*dx+dy*dy<best){best=dx*dx+dy*dy;draft.handle=i;}
                }
                if(draft.handle<0) return true;
            }
            draft.original=draft.points;
            draft.dragging=true;
        }
        else if(draft.dragging)
        {
            hover(x,y);
            draft.dragging=false;
            if(!validRing(draft.points,gAgent.getRegion()->getWidth())||!insideParcel(draft.points))
            {
                draft.points=draft.original;
                AurexaRP::setStatus("Keep the zone inside the current parcel with a valid shape.");
                return true;
            }
            auto updated=draft.zone;
            updated["points"]=encodeRing(draft.points);
            if(auto* anchor=localRoot(updated["anchor"].asUUID()))
                updated["anchor_origin"]=ll_sd_from_vector3(anchor->getPositionRegion());
            if(saveEdit(updated))
            {
                if(undoEdits.size()>=32) undoEdits.erase(undoEdits.begin());
                undoEdits.push_back({draft.zone,updated});
                redoEdits.clear();
                draft.zone=updated;
                AurexaRP::setStatus("Zone adjusted. Ctrl+Z undoes the change.");
            }
        }
        return true;
    }
    if(!down)
    {
        if(draft.dragging)
        {
            draft.dragging=false;
            if(sample(x,y,point))
            {
                draft.cursor=point;
                if(finish()) return true;
            }
            draft.points.clear();
        }
        return true;
    }
    if(!sample(x,y,point)) return true;
    if(!draft.polygon)
    {
        draft.points={point};
        draft.dragging=true;
    }
    else if(draft.points.size()<cornerLimit&&(draft.points.empty()||(point-draft.points.back()).lengthSquared()>=.25f))
    {
        draft.points.push_back(point);
        draft.redo.clear();
    }
    draft.cursor=point;
    return true;
}

void hover(S32 x,S32 y)
{
    if(!drawing()||draft.points.empty()||!sample(x,y,draft.cursor)) return;
    if(!draft.dragging||draft.editMode.empty()) return;
    draft.points=draft.original;
    if(draft.editMode=="resize")
    {
        const auto index=size_t(draft.handle);
        if(index>=draft.points.size()) return;
        const bool box=draft.points.size()==4&&
            (draft.points[0].mV[VX]==draft.points[3].mV[VX]&&draft.points[0].mV[VY]==draft.points[1].mV[VY]);
        if(box)
        {
            const auto opposite=draft.points[(index+2)%4];
            draft.points=rectangle(draft.cursor,opposite);
        }
        else draft.points[index]=draft.cursor;
    }
    else if(draft.editMode=="move")
    {
        const auto shift=draft.cursor-draft.dragStart;
        for(auto& point:draft.points) point+=shift;
    }
    else
    {
        const auto center=centerOf(draft.original);
        const auto start=draft.dragStart-center,target=draft.cursor-center;
        if(start.lengthSquared()<.1f||target.lengthSquared()<.1f) return;
        const F32 angle=std::round((std::atan2(target.mV[VY],target.mV[VX])-std::atan2(start.mV[VY],start.mV[VX]))
                                   /(5.f*DEG_TO_RAD))*5.f*DEG_TO_RAD;
        for(auto& point:draft.points)
        {
            const auto delta=point-center;
            point.mV[VX]=center.mV[VX]+std::cos(angle)*delta.mV[VX]-std::sin(angle)*delta.mV[VY];
            point.mV[VY]=center.mV[VY]+std::sin(angle)*delta.mV[VX]+std::cos(angle)*delta.mV[VY];
        }
    }
}

bool undo(bool redo)
{
    if(!drawing()||draft.dragging) return false;
    if(draft.polygon)
    {
        auto& from=redo?draft.redo:draft.points;
        auto& to=redo?draft.points:draft.redo;
        if(!from.empty()){to.push_back(from.back());from.pop_back();}
        return true;
    }
    if(draft.editMode.empty()) return false;
    auto& from=redo?redoEdits:undoEdits;
    auto& to=redo?undoEdits:redoEdits;
    if(from.empty()) return true;
    const auto operation=from.back();
    const auto& row=redo?operation.after:operation.before;
    if(!currentParcel(row)||!saveEdit(row)) return true;
    from.pop_back();
    to.push_back(operation);
    if(draft.zone["id"].asUUID()==row["id"].asUUID())
    {
        draft.zone=row;
        draft.points=worldPoints(row);
    }
    return true;
}

void reset()
{
    cancel();
    outlines.clear();
    undoEdits.clear();
    redoEdits.clear();
    selectedZone=LLSD();
    zoneElapsed=zoneProgress=lastTouch=0.;
    zoneLabel.clear();
    zoneRegion.setNull();
    touched.setNull();
    zoneParcel=0;
}

bool hasClosets()
{
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
        if(zone["type"].asString()=="Wardrobe"&&zone["enabled"].asBoolean()) return true;
    return false;
}

bool contains(const std::string& type)
{
    auto* region=gAgent.getRegion();
    if(!region) return false;
    const auto pos=region->getPosRegionFromGlobal(gAgent.getPositionGlobal());
    const auto* seat=type=="Bed"?currentSeat():nullptr;
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
    {
        if(zone["type"].asString()!=type||!zone["enabled"].asBoolean()||!currentParcel(zone)) continue;
        const auto points=worldPoints(zone);
        const auto height=zoneHeight(zone);
        const bool requiresBed=type=="Bed"&&zone["activation"].asString()=="sit";
        auto* assigned=requiresBed?localRoot(zone["object"].asUUID()):nullptr;
        if(requiresBed&&(!assigned||!sittingOn(assigned))) continue;
        if(inside(points,pos,height)||bedPartInside(points,height,seat)||bedPartInside(points,height,assigned))
            return true;
    }
    return false;
}

LLSD current(){return selectedZone;}
LLSD servingSpots(bool nearby)
{
    LLSD result=LLSD::emptyArray();
    if(!gAgent.getRegion()||!currentParcel(selectedZone)||selectedZone["type"].asString()!="Fridge/Kitchen") return result;
    const auto points=worldPoints(selectedZone);
    if(points.empty()) return result;
    const auto position=gAgent.getRegion()->getPosRegionFromGlobal(gAgent.getPositionGlobal());
    for(const auto& spot:llsd::inArray(selectedZone["serving"]))
    {
        const auto point=points.front()+ll_vector3_from_sd(spot["offset"]);
        if(!nearby||(position-point).lengthSquared()<=6.25f) result.append(spot);
    }
    return result;
}

bool setServingSpot(const std::string& label,const std::string& recipe,const LLUUID& remove,const LLVector3d* point)
{
    if(!AurexaRP::active()||selectedZone["type"].asString()!="Fridge/Kitchen"||!currentParcel(selectedZone)) return false;
    const auto& zones=AurexaRP::savedData()["zones"];
    for(int i=0;i<zones.size();++i)
    {
        if(zones[i]["id"].asUUID()!=selectedZone["id"].asUUID()) continue;
        LLSD zone=zones[i];
        auto& spots=zone["serving"];
        if(remove.notNull())
        {
            for(int j=0;j<spots.size();++j) if(spots[j]["id"].asUUID()==remove){spots.erase(j);break;}
        }
        else
        {
            if(recipe.empty()||spots.size()>=32) return false;
            size_t total=0;
            for(const auto& other:llsd::inArray(zones)) total+=other["serving"].size();
            if(total>=256) return false;
            const auto points=worldPoints(zone);
            if(points.empty()) return false;
            LLSD spot;
            spot["id"]=LLUUID::generateNewID();
            spot["name"]=label.empty()?"Serving spot":label.substr(0,80);
            spot["recipe"]=recipe;
            const auto position=gAgent.getRegion()->getPosRegionFromGlobal(point?*point:gAgent.getPositionGlobal());
            if(point&&!inside(points,position,zoneHeight(zone))) return false;
            spot["offset"]=ll_sd_from_vector3(position-points.front());
            spots.append(spot);
        }
        AurexaRP::data()["zones"][i]=zone;
        selectedZone=zone;
        AurexaRP::save();
        return true;
    }
    return false;
}

std::string interaction(){return zoneLabel;}
double progress(){return zoneProgress;}

void touch(S32 x,S32 y)
{
    if(!AurexaRP::active()||!gViewerWindow) return;
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
    {
        if(!currentParcel(zone)||!zone["enabled"].asBoolean()||zone["activation"].asString()!="touch") continue;
        const auto pick=gViewerWindow->pickImmediate(x,y,true,true).getObject();
        if(pick&&pick->getRootEdit())
        {
            touched=pick->getRootEdit()->getID();
            lastTouch=LLFrameTimer::getElapsedSeconds();
        }
        return;
    }
}

void update(double dt)
{
    auto* region=gAgent.getRegion();
    if(!region){reset();return;}
    if(zoneRegion!=region->getRegionID()||zoneParcel!=parcelID())
    {
        reset();
        zoneRegion=region->getRegionID();
        zoneParcel=parcelID();
    }
    outlines.clear();
    LLSD chosen;
    std::string bedHint;
    F32 bestArea=0;
    bool bestResting=false;
    const auto* seat=currentSeat();
    const auto pos=region->getPosRegionFromGlobal(gAgent.getPositionGlobal());
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
    {
        if(!currentParcel(zone)||!zone["enabled"].asBoolean()) continue;
        const auto points=worldPoints(zone);
        if(setupActive()||AeloRPBuild::active()||AurexaRP::savedData()["options"]["show_zones"].asBoolean())
            if(!points.empty()&&(centerOf(points)-pos).lengthSquared()<2304.f) outlines.push_back({zone,points});
        const auto height=zoneHeight(zone);
        const bool bed=zone["type"].asString()=="Bed";
        const bool inZone=inside(points,pos,height)||(bed&&bedPartInside(points,height,seat));
        const auto mode=zone["activation"].asString();
        if(mode=="sit")
        {
            auto* object=localRoot(zone["object"].asUUID());
            if(!object||!sittingOn(object))
            {
                if(bed&&inZone) bedHint=object?"Sit on the assigned bed":"Assign a bed in Zones";
                continue;
            }
            if(!inZone&&!(bed&&bedPartInside(points,height,object))) continue;
        }
        else if(!inZone) continue;
        if(mode=="touch")
        {
            if(touched.isNull()||touched!=zone["object"].asUUID()||!localRoot(touched)) continue;
            const bool inProgress=zoneElapsed>0.&&zone["id"].asString()==selectedZone["id"].asString();
            const double touchWindow=std::max(14.,zoneDuration(zone)+2.);
            if(!inProgress&&LLFrameTimer::getElapsedSeconds()-lastTouch>touchWindow) continue;
        }
        const F32 size=area(points);
        const bool resting=bed&&seat;
        const auto priority=zone["priority"].asInteger();
        const auto chosenPriority=chosen.isUndefined()?0:static_cast<const LLSD&>(chosen)["priority"].asInteger();
        if(chosen.isUndefined()||priority>chosenPriority
           ||(priority==chosenPriority&&((resting&&!bestResting)||(resting==bestResting&&size<bestArea))))
        {
            chosen=zone;
            bestArea=size;
            bestResting=resting;
        }
    }
    if(chosen["id"].asString()!=selectedZone["id"].asString()) zoneElapsed=zoneProgress=0.;
    selectedZone=chosen;
    zoneLabel.clear();
    if(AurexaRP::paused()) return;
    if(chosen["id"].asUUID().isNull())
    {
        zoneLabel=std::move(bedHint);
        return;
    }
    const auto type=chosen["type"].asString();
    if(type=="Wardrobe") return;
    const auto id=chosen["id"].asString();
    const auto now=double(std::time(nullptr));
    const double prior=AurexaRP::savedData()["zone_cooldowns"][id].asReal();
    const double cooldown=chosen["cooldown"].isDefined()?std::clamp(chosen["cooldown"].asReal(),15.,3600.):60.;
    const bool bed=type=="Bed";
    if(prior>0.&&now>=prior&&now-prior<cooldown)
    {
        if(bed)
        {
            zoneLabel=llformat("Rested · next rest in %.0fs",std::ceil(cooldown-(now-prior)));
            zoneProgress=1.;
        }
        return;
    }
    const double duration=zoneDuration(chosen);
    const double speed=AurexaRP::interactionSpeed(AurexaRP::InteractionKind::Zone,type);
    zoneLabel=(bed?"Resting · ":"")+chosen["name"].asString();
    zoneElapsed+=dt*speed;
    zoneProgress=std::clamp(zoneElapsed/duration,0.,1.);
    if(zoneProgress>=1.)
    {
        const bool custom=chosen["effects"].isMap();
        const double strength=chosen["strength"].isDefined()?std::clamp(chosen["strength"].asReal(),0.,2.):1.;
        const double recoveryScale=strength*(prior>0&&now-prior<cooldown*2.?.65:1.);
        if(!bed||custom)
        {
            const auto effects=custom?chosen["effects"]:AurexaRP::config()["objects"][type];
            AurexaRP::restore(effects,duration*recoveryScale);
        }
        if(bed)
        {
            const auto amount=AurexaRP::config()["bed_zone_recovery"];
            const double recovery=amount.isDefined()?AurexaRPStats::clampNeed(amount.asReal(),3.):3.;
            LLSD rest;
            if(!custom)
            {
                rest["health"]=recovery;
                rest["sanity"]=recovery;
            }
            if(AurexaRP::energyEnabled()&&(!custom||!chosen["effects"].has("energy"))) rest["energy"]=recovery;
            if(rest.isMap()) AurexaRP::restore(rest,recoveryScale);
            zoneLabel=llformat("Rested · next rest in %.0fs",std::ceil(cooldown));
            AurexaRP::setStatus("Bed rest complete. Check your needs and the HUD cooldown.");
        }
        auto& cooldowns=AurexaRP::data()["zone_cooldowns"];
        if(cooldowns.size()>=zoneLimit&&!cooldowns.has(id)) cooldowns.erase(cooldowns.beginMap()->first);
        cooldowns[id]=now;
        if(chosen["activation"].asString()=="touch") touched.setNull();
        zoneElapsed=0.;
        zoneProgress=bed?1.:0.;
        AurexaRP::save();
    }
}

void draw()
{
    if(!AurexaRP::active()||!gAgent.getRegion()||zoneRegion!=gAgent.getRegion()->getRegionID()||zoneParcel!=parcelID()) return;
    if(!setupActive()&&!AeloRPBuild::active()&&!AurexaRP::savedData()["options"]["show_zones"].asBoolean()) return;
    if(AeloRPBuild::active()) drawBuildGrid();
    for(const auto& outline:outlines) drawVolume(outline.points,outline.zone,setupActive()||AeloRPBuild::active()?.9f:.6f);
    for(const auto& preview:studioPreview) drawVolume(preview.points,preview.zone,.9f);
    if(!drawing()||draft.points.empty()) return;
    const auto tint=AurexaThemePalette::current().accent;
    const auto origin=draft.points.front();
    for(int i=-8;i<=8&&!AeloRPBuild::active();++i)
    {
        const F32 offset=i*grid;
        const auto color=tint%(i==0?.55f:.23f);
        edge(origin+LLVector3(offset,-4,0),origin+LLVector3(offset,4,0),color);
        edge(origin+LLVector3(-4,offset,0),origin+LLVector3(4,offset,0),color);
    }
    if(!draft.editMode.empty())
    {
        drawVolume(draft.points,draft.zone,1.f);
        const auto handles=draft.editMode=="resize"?draft.points:Ring{centerOf(draft.points)};
        for(const auto& handle:handles)
        {
            LLCoordGL screen;
            if(project(handle,screen))
            {
                gl_rect_2d(screen.mX-6,screen.mY+6,screen.mX+6,screen.mY-6,tint);
                gl_rect_2d(screen.mX-3,screen.mY+3,screen.mX+3,screen.mY-3,
                           AurexaThemePalette::current().surface);
            }
        }
        return;
    }
    auto ring=draft.polygon?draft.points:rectangle(origin,draft.cursor);
    if(draft.polygon&&ring.size()<cornerLimit) ring.push_back(draft.cursor);
    LLSD row;
    row["type"]=draft.type;
    row["name"]=draft.label;
    drawVolume(ring,row,1.f);
}

LLSD portable(const LLSD& zone)
{
    auto points=pointsFor(zone);
    if(points.empty()) return LLSD();
    const auto base=points.front();
    for(auto& point:points) point-=base;
    LLSD output;
    for(const auto* field:{"type","name","height","priority","effects","duration","cooldown","strength","color"})
        if(zone.has(field)) output[field]=zone[field];
    output["points"]=encodeRing(points);
    return output;
}

bool importZone(const LLSD& source)
{
    if(!source.isMap()||!gAgent.getRegion()) return false;
    const auto name=source["name"].asString();
    if(name.empty()||name.size()>80||!AurexaRP::config()["objects"].has(source["type"].asString())) return false;
    auto points=pointsFor(source);
    if(points.empty()) return false;
    const auto origin=gAgent.getRegion()->getPosRegionFromGlobal(gAgent.getPositionGlobal())+LLVector3(0,0,-.9f);
    for(auto& point:points) point+=origin;
    LLSD row;
    row["type"]=source["type"];
    row["name"]=name;
    row["height"]=zoneHeight(source);
    row["priority"]=llclamp(source["priority"].asInteger(),-20,20);
    row["duration"]=source["duration"].isDefined()?std::clamp(source["duration"].asReal(),1.,300.):12.;
    row["cooldown"]=source["cooldown"].isDefined()?std::clamp(source["cooldown"].asReal(),15.,3600.):60.;
    row["strength"]=source["strength"].isDefined()?std::clamp(source["strength"].asReal(),0.,2.):1.;
    if(source["color"].asString().size()==6) row["color"]=source["color"];
    if(source["effects"].isMap())
        for(int i=0;i<AurexaRPStats::Count;++i)
            row["effects"][AurexaRPStats::keys[i]]=std::clamp(source["effects"][AurexaRPStats::keys[i]].asReal(),-.25,.25);
    return addZone(row,points);
}

bool starter(const std::string& type)
{
    LLSD zone;
    zone["type"]=type;
    zone["name"]=type;
    zone["points"]=encodeRing(rectangle(LLVector3(-1,-1,0),LLVector3(1,1,0)));
    return importZone(zone);
}

bool studio(bool apply)
{
    auto* region=gAgent.getRegion();
    if(!AurexaRP::active()||!region||parcelID()<=0||AurexaRP::savedData()["zones"].size()>zoneLimit-5) return false;
    if(apply)
    {
        if(studioPreview.size()!=5||zoneRegion!=region->getRegionID()||zoneParcel!=parcelID()) return false;
        for(const auto& entry:studioPreview)
            if(!insideParcel(entry.points)) return false;
        auto& zones=AurexaRP::data()["zones"];
        for(auto entry:studioPreview)
        {
            entry.zone["id"]=LLUUID::generateNewID();
            entry.zone["region"]=region->getRegionID();
            entry.zone["parcel"]=parcelID();
            entry.zone["points"]=encodeRing(entry.points);
            entry.zone["enabled"]=true;
            zones.append(entry.zone);
        }
        cancel();
        AurexaRP::save();
        AurexaRP::setStatus("Studio Apartment zones saved. Adjust any room from Manage Zones.");
        return true;
    }
    draft=Draft();
    studioPreview.clear();
    const auto origin=region->getPosRegionFromGlobal(gAgent.getPositionGlobal())+LLVector3(0,0,-.9f);
    struct Room{const char* name;const char* type;F32 x,y,w,h;};
    const std::array<Room,5> rooms{{
        {"Closet","Wardrobe",-3,-2,2,2},{"Kitchen","Fridge/Kitchen",0,-2,3,2},
        {"Shower","Shower",3.5f,-2,1.5f,2},{"Bedroom","Bed",-3,1,3,2.5f},
        {"Entertainment","TV",.5f,1,4.5f,2.5f}}};
    for(const auto& room:rooms)
    {
        auto points=rectangle(origin+LLVector3(room.x,room.y,0),origin+LLVector3(room.x+room.w,room.y+room.h,0));
        if(!validRing(points,region->getWidth())||!insideParcel(points)){studioPreview.clear();return false;}
        LLSD zone;
        zone["name"]=room.name;
        zone["type"]=room.type;
        zone["height"]=3.;
        studioPreview.push_back({zone,points});
    }
    AurexaRP::setStatus("Studio Apartment preview. Apply the preset to save it or press Esc to dismiss.");
    return true;
}

bool transform(LLSD& zone,double dx,double dy,double dz,double degrees,double scale)
{
    if(!currentParcel(zone)) return false;
    auto points=worldPoints(zone);
    if(points.empty()) return false;
    LLVector3 center;
    for(const auto& point:points) center+=point;
    center*=1.f/F32(points.size());
    const F32 radians=F32(degrees)*DEG_TO_RAD;
    const F32 cosine=std::cos(radians),sine=std::sin(radians);
    for(auto& point:points)
    {
        const auto delta=(point-center)*F32(scale);
        point=LLVector3(center.mV[VX]+F32(dx)+delta.mV[VX]*cosine-delta.mV[VY]*sine,
                        center.mV[VY]+F32(dy)+delta.mV[VX]*sine+delta.mV[VY]*cosine,point.mV[VZ]+F32(dz));
    }
    if(!validRing(points,gAgent.getRegion()->getWidth())||!insideParcel(points)) return false;
    if(auto* anchor=localRoot(zone["anchor"].asUUID())) zone["anchor_origin"]=ll_sd_from_vector3(anchor->getPositionRegion());
    zone["points"]=encodeRing(points);
    return true;
}

bool assign(LLSD& zone,const LLUUID& id,bool anchor)
{
    auto* object=localRoot(id);
    if(!currentParcel(zone)||!object) return false;
    const auto points=worldPoints(zone);
    const auto height=zoneHeight(zone);
    const bool bed=zone["type"].asString()=="Bed";
    const auto* selected=gObjectList.findObject(id);
    const auto* seat=bed&&sittingOn(object)?currentSeat():nullptr;
    if(!inside(points,object->getPositionRegion(),height,bed)
       &&!(bed&&(bedPartInside(points,height,selected)||bedPartInside(points,height,seat)))) return false;
    if(anchor)
    {
        zone["points"]=encodeRing(worldPoints(zone));
        zone["anchor"]=object->getID();
        zone["anchor_origin"]=ll_sd_from_vector3(object->getPositionRegion());
    }
    else zone["object"]=object->getID();
    return true;
}
}
