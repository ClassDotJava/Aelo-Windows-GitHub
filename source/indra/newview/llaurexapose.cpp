/** Aelo local pose editing. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexapose.h"
#include "llvoavatar.h"
#include "llviewerobjectlist.h"
#include "lljoint.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llsdutil_math.h"
#include "llframetimer.h"
#include <cmath>
#include <vector>
namespace AurexaPose {
static std::vector<LLSD> past, future;
Session& session() { static Session s; return s; }
LLVOAvatar* avatar() {
 auto* object=gObjectList.findObject(session().target);
 return object && object->isAvatar() && !object->isDead() ? static_cast<LLVOAvatar*>(object) : nullptr;
}
bool isTarget(const LLVOAvatar& av) { return session().target.notNull() && av.getID()==session().target; }
bool movementLocked() { return !session().bones.empty() && avatar()!=nullptr; }
static void restore(LLVOAvatar& av) {
 for(auto& entry:session().bones) if(entry.second.applied) {
  if(auto* joint=av.getJoint(entry.first)) {
   joint->setPosition(entry.second.livePosition);joint->setRotation(entry.second.liveRotation);
  }
  entry.second.applied=false;
 }
}
void stop() {
 ++session().generation;
 if(auto* av=avatar()) { if(av->getSkeletonSerialNum()==session().serial) restore(*av);if(av->getRootJoint())av->getRootJoint()->updateWorldMatrixChildren();av->dirtyMesh(); }
 session().streaming=false;session().streamRotations.clear();
 session().target.setNull();session().bones.clear();session().selected.clear();past.clear();future.clear();
 gAgentCamera.clearGeneralKeys();
 session().message="Pose ended. Movement and normal animation restored.";
}
bool start(const LLUUID& id) {
 stop();session().target=id;auto* av=avatar();
 if(!av || av->getSkeletonJointCount()==0) {stop();session().message="Avatar not loaded. Choose a nearby rendered avatar.";return false;}
 session().serial=av->getSkeletonSerialNum();
 session().group="Body";session().move=false;
 for(size_t i=0;i<av->getSkeletonJointCount();++i) {
  auto* j=av->getSkeletonJoint(static_cast<S32>(i));if(!j)continue;
  Bone b;b.base=j->getPosition();b.livePosition=b.base;b.rotation=j->getRotation();b.originalRotation=b.rotation;b.liveRotation=b.rotation;
  session().bones.emplace(j->getName(),b);
 }
 if(session().bones.empty()){stop();session().message="Skeleton has no editable joints.";return false;}
 session().selected=session().bones.count("mPelvis")?"mPelvis":session().bones.begin()->first;
 gAgent.stopAutoPilot(true);
 gAgentCamera.clearGeneralKeys();
 gAgent.setControlFlags(AGENT_CONTROL_STOP);
 session().message="Movement locked. Pick a joint, then drag a ring. End posing unlocks movement.";return true;
}
void beforeUpdate(LLVOAvatar& av) {
 if(!isTarget(av))return;
 if(av.getSkeletonSerialNum()!=session().serial) {
  session().target.setNull();session().bones.clear();past.clear();future.clear();session().message="Skeleton changed. Pose stopped; start a new session.";return;
 }
 restore(av);
}
bool afterUpdate(LLVOAvatar& av) {
 if(!isTarget(av))return false;
 if(av.getSkeletonSerialNum()!=session().serial){session().target.setNull();session().bones.clear();past.clear();future.clear();session().message="Skeleton changed during animation. Pose stopped.";return false;}
 if(session().streaming){
  const F64 now=LLFrameTimer::getTotalSeconds();const F32 blend=1.f-expf(-F32(llclamp(now-session().streamTime,0.,.2))/.06f);session().streamTime=now;
  for(const auto& target:session().streamRotations){auto found=session().bones.find(target.first);if(found!=session().bones.end())found->second.rotation=slerp(blend,found->second.rotation,target.second);}
 }
 for(auto& e:session().bones) if(auto* j=av.getJoint(e.first)) {
  Bone& b=e.second;b.livePosition=j->getPosition();b.liveRotation=j->getRotation();b.applied=true;
  j->setPosition(b.base+b.offset);j->setRotation(b.rotation);
 }
 return true;
}
bool included(const std::string& n) {
 const auto& g=session().group;
 bool hand=n.find("Hand")!=std::string::npos;
 bool face=n.find("Face")!=std::string::npos || n.find("Eye")!=std::string::npos;
 bool wing=n.find("Wing")!=std::string::npos;
 bool tail=n.find("Tail")!=std::string::npos;
 return g=="All" || (g=="Hands" && hand) || (g=="Face" && face) || (g=="Wings" && wing) || (g=="Tail" && tail) || (g=="Body" && !hand && !face && !wing && !tail);
}
LLSD snapshot() {
 LLSD out;out["format"]="AurexaPose";out["version"]=1;
 for(const auto& e:session().bones) {out["bones"][e.first]["rotation"]=ll_sd_from_quaternion(e.second.rotation);out["bones"][e.first]["offset"]=ll_sd_from_vector3(e.second.offset);}
 return out;
}
static bool apply(const LLSD& pose) {
 if(pose["format"].asString()!="AurexaPose" || pose["version"].asInteger()!=1 || !pose["bones"].isMap() || pose["bones"].size()>512)return false;
 auto copy=session().bones;size_t applied=0;
 for(auto it=pose["bones"].beginMap();it!=pose["bones"].endMap();++it) {
  auto found=copy.find(it->first);if(found==copy.end())continue;
  const auto& q=it->second["rotation"];const auto& p=it->second["offset"];
  if(!q.isArray() || q.size()!=4 || !p.isArray() || p.size()!=3)return false;
  F64 norm=0.;for(S32 i=0;i<4;++i){F64 v=q[i].asReal();if(!std::isfinite(v) || std::abs(v)>1.01)return false;norm+=v*v;}
  if(norm<.5 || norm>1.5)return false;
  for(S32 i=0;i<3;++i)if(!std::isfinite(p[i].asReal()) || std::abs(p[i].asReal())>2.)return false;
  found->second.rotation=ll_quaternion_from_sd(q);found->second.rotation.normalize();found->second.offset=ll_vector3_from_sd(p);++applied;
 }
 if(!applied)return false;session().bones=std::move(copy);return true;
}
bool stream(const LLSD& frame) {
 if(frame["format"].asString()!="AurexaAnimation"||frame["version"].asInteger()!=1||!frame["bones"].isMap()||frame["bones"].size()>512||session().bones.empty())return false;
 std::map<std::string,LLQuaternion> targets;
 for(auto it=frame["bones"].beginMap();it!=frame["bones"].endMap();++it){
  auto found=session().bones.find(it->first);if(found==session().bones.end())continue;const auto& value=it->second;
  if(!value.isArray()||value.size()!=4)return false;F64 norm=0.;for(S32 i=0;i<4;++i){const F64 v=value[i].asReal();if(!std::isfinite(v)||std::abs(v)>1.01)return false;norm+=v*v;}if(norm<.5||norm>1.5)return false;
  LLQuaternion q=ll_quaternion_from_sd(value);q.normalize();targets[it->first]=q;
 }
 if(targets.empty())return false;
 session().streamRotations=std::move(targets);if(!session().streaming)session().streamTime=LLFrameTimer::getTotalSeconds();session().streaming=true;return true;
}
void checkpoint(const LLSD& previous) {
 if(session().bones.empty())return;
 if(past.size()>=100)past.erase(past.begin());
 past.push_back(previous);
 future.clear();
}
void checkpoint() {if(!session().bones.empty())checkpoint(snapshot());}
bool load(const LLSD& pose) {auto before=snapshot();if(!apply(pose)){session().message="Pose rejected: incompatible or invalid bone values.";return false;}if(past.size()>=100)past.erase(past.begin());past.push_back(before);future.clear();return true;}
void undo(bool redo) {
 auto& from=redo?future:past;auto& to=redo?past:future;if(from.empty())return;
 LLSD now=snapshot(),previous=from.back();from.pop_back();if(apply(previous))to.push_back(now);
}
LLVector3 values() {
 auto it=session().bones.find(session().selected);if(it==session().bones.end())return LLVector3();
 if(session().move)return it->second.offset;
 LLVector3 v;it->second.rotation.getEulerAngles(&v.mV[0],&v.mV[1],&v.mV[2]);return v*RAD_TO_DEG;
}
void edit(const LLVector3& values) {
 auto it=session().bones.find(session().selected);if(it==session().bones.end())return;
 LLVector3 v=values;for(S32 i=0;i<3;++i){if(!std::isfinite(v.mV[i]))return;v.mV[i]=llclamp(v.mV[i],session().move?-2.f:-180.f,session().move?2.f:180.f);}
 if(session().move)it->second.offset=v;else it->second.rotation.setEulerAngles(v.mV[0]*DEG_TO_RAD,v.mV[1]*DEG_TO_RAD,v.mV[2]*DEG_TO_RAD);
}
void reset(bool all) {checkpoint();for(auto& e:session().bones)if(all || e.first==session().selected){e.second.rotation=e.second.originalRotation;e.second.offset.clear();}}
void mirror() {
 auto name=session().selected;auto pos=name.find("Left");std::string from="Left",to="Right";
 if(pos==std::string::npos){pos=name.find("Right");from="Right";to="Left";}if(pos==std::string::npos)return;
 auto src=session().bones.find(name);name.replace(pos,from.size(),to);auto dst=session().bones.find(name);if(src==session().bones.end() || dst==session().bones.end())return;
 checkpoint();auto q=src->second.rotation;q.mQ[0]=-q.mQ[0];q.mQ[2]=-q.mQ[2];dst->second.rotation=q;
 dst->second.offset=src->second.offset;dst->second.offset.mV[1]=-dst->second.offset.mV[1];
 session().message="Mirrored across local Y. Check asymmetric custom skeletons.";
}
}
