/** Aelo local pose editing. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexapose.h"
#include "llaeloface.h"
#include "llaelotrack.h"
#include "llvoavatar.h"
#include "llviewerobjectlist.h"
#include "lljoint.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llsdutil_math.h"
#include "llframetimer.h"
#include "llviewercamera.h"
#include "llworld.h"
#include <array>
#include <cmath>
#include <limits>
#include <vector>
namespace AurexaPose {
static std::vector<LLSD> past, future;
// Other people's poses from a photo session, shown on their avatars here. Like
// the local pose, they are put on after animation and taken off before the next.
struct Shared {
 std::map<std::string,std::pair<LLQuaternion,LLVector3>> bones;
 std::map<std::string,std::pair<LLVector3,LLQuaternion>> live;
 bool applied = false;
};
static std::map<LLUUID,Shared> shared;
static LLQuaternion mirrored(LLQuaternion q) { q.mQ[VX]=-q.mQ[VX]; q.mQ[VZ]=-q.mQ[VZ]; return q; }
static std::string otherSide(const std::string& name) {
 std::string other=name;
 if(auto pos=other.find("Left");pos!=std::string::npos)other.replace(pos,4,"Right");
 else if(auto pos2=other.find("Right");pos2!=std::string::npos)other.replace(pos2,5,"Left");
 return other;
}
static void restoreShared(LLVOAvatar& av) {
 auto it=shared.find(av.getID());if(it==shared.end())return;
 if(it->second.applied){
  for(const auto& [name,live]:it->second.live)if(auto* joint=av.getJoint(name)){joint->setPosition(live.first);joint->setRotation(live.second);}
  it->second.applied=false;
 }
 if(it->second.bones.empty())shared.erase(it);
}
static bool applyShared(LLVOAvatar& av) {
 auto it=shared.find(av.getID());if(it==shared.end()||it->second.bones.empty())return false;
 for(const auto& [name,bone]:it->second.bones)if(auto* joint=av.getJoint(name)){
  auto& live=it->second.live[name];live={joint->getPosition(),joint->getRotation()};
  joint->setRotation(bone.first);
  if(!bone.second.isExactlyZero())joint->setPosition(live.first+bone.second);
 }
 it->second.applied=true;return true;
}
// Height of the floor under a point, ignoring the avatar itself.
static bool floorBelow(LLVOAvatar& av, const LLVector3& point, F32 above, F32& floor) {
 const LLVector3d at=gAgent.getPosGlobalFromAgent(point);
 const LLVector3d start=at+LLVector3d(0.,0.,above),end=at-LLVector3d(0.,0.,2.5);
 LLVector3d ground;LLVector3 normal;
 const F32 hit=LLWorld::instance().resolveStepHeightGlobal(&av,start,end,ground,normal,nullptr);
 if(!std::isfinite(hit)||hit<=0.f||hit>=1.f||!ground.isFinite())return false;
 floor=gAgent.getPosAgentFromGlobal(ground).mV[VZ];return true;
}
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
 if(auto* av=avatar()) { AeloFace::beforeUpdate(*av); AeloTrack::beforeUpdate(*av); if(av->getSkeletonSerialNum()==session().serial) restore(*av);if(av->getRootJoint())av->getRootJoint()->updateWorldMatrixChildren();av->dirtyMesh(); }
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
 session().footClearance=.06f;
 if(auto* left=av->getJoint("mFootLeft"),*right=av->getJoint("mFootRight");left&&right){
  const LLVector3 foot=left->getWorldPosition().mV[VZ]<right->getWorldPosition().mV[VZ]?left->getWorldPosition():right->getWorldPosition();
  F32 floor=0.f;if(!av->isSitting()&&floorBelow(*av,foot,.4f,floor))session().footClearance=llclamp(foot.mV[VZ]-floor,0.f,.15f);
 }
 gAgent.stopAutoPilot(true);
 gAgentCamera.clearGeneralKeys();
 gAgent.setControlFlags(AGENT_CONTROL_STOP);
 session().message="Movement locked. Pick a joint, then drag a ring. End posing unlocks movement.";return true;
}
void beforeUpdate(LLVOAvatar& av) {
 // The face tool sits on top of everything, so it comes off first. Tracking is under it.
 AeloFace::beforeUpdate(av);
 AeloTrack::beforeUpdate(av);
 restoreShared(av);
 if(!isTarget(av))return;
 if(av.getSkeletonSerialNum()!=session().serial) {
  session().target.setNull();session().bones.clear();past.clear();future.clear();session().message="Skeleton changed. Pose stopped; start a new session.";return;
 }
 restore(av);
}
static bool afterUpdatePose(LLVOAvatar& av);
bool afterUpdate(LLVOAvatar& av) {
 // The pose first, then tracking turns the head and arms, then the face tool's expression over it.
 const bool posed=afterUpdatePose(av),tracked=AeloTrack::afterUpdate(av),faced=AeloFace::afterUpdate(av);
 return posed||tracked||faced;
}
static bool afterUpdatePose(LLVOAvatar& av) {
 if(!isTarget(av))return applyShared(av);
 if(av.getSkeletonSerialNum()!=session().serial){session().target.setNull();session().bones.clear();past.clear();future.clear();session().message="Skeleton changed during animation. Pose stopped.";return false;}
 if(session().streaming){
  const F64 now=LLFrameTimer::getTotalSeconds();const F32 blend=1.f-expf(-F32(llclamp(now-session().streamTime,0.,.2))/.06f);session().streamTime=now;
  for(const auto& target:session().streamRotations){auto found=session().bones.find(target.first);if(found!=session().bones.end())found->second.rotation=slerp(blend,found->second.rotation,target.second);}
 }
 if(session().symmetric){
  const auto& name=session().selected;const auto other=otherSide(name);
  auto from=session().bones.find(name),to=session().bones.find(other);
  if(other!=name&&from!=session().bones.end()&&to!=session().bones.end()){
   to->second.rotation=mirrored(from->second.rotation);
   to->second.offset=from->second.offset;to->second.offset.mV[VY]=-to->second.offset.mV[VY];
  }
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
void mirrorPose() {
 if(session().bones.empty())return;
 checkpoint();const auto before=session().bones;
 for(auto& [name,bone]:session().bones){
  const auto source=before.find(otherSide(name));if(source==before.end())continue;
  bone.rotation=mirrored(source->second.rotation);
  bone.offset=source->second.offset;bone.offset.mV[VY]=-bone.offset.mV[VY];
 }
 session().message="Whole pose mirrored, left to right.";
}
bool handPreset(const std::string& preset, int side) {
 // How far each finger curls, thumb to little finger.
 static const std::map<std::string,std::array<F32,5>> curls{
  {"open",{0.f,0.f,0.f,0.f,0.f}},{"relaxed",{.25f,.2f,.25f,.3f,.35f}},{"grip",{.45f,.55f,.6f,.65f,.7f}},
  {"fist",{.75f,1.f,1.f,1.f,1.f}},{"point",{.7f,0.f,1.f,1.f,1.f}},{"peace",{.7f,0.f,0.f,1.f,1.f}}};
 const auto found=curls.find(preset);if(found==curls.end()||session().bones.empty())return false;
 static const std::array<const char*,5> digits{"Thumb","Index","Middle","Ring","Pinky"};
 checkpoint();bool any=false;
 for(int hand=0;hand<2;++hand){
  if(side>=0&&side!=hand)continue;
  const char* suffix=hand==0?"Left":"Right";const F32 mirror=hand==0?1.f:-1.f;
  for(size_t digit=0;digit<digits.size();++digit)for(int segment=1;segment<=3;++segment){
   auto bone=session().bones.find(std::string("mHand")+digits[digit]+std::to_string(segment)+suffix);
   if(bone==session().bones.end())continue;
   const F32 curl=found->second[digit];
   const F32 angle=curl*(segment==1?38.f:58.f)*DEG_TO_RAD;
   LLQuaternion rotation(-mirror*angle,LLVector3::x_axis);
   if(segment==1)rotation=LLQuaternion(mirror*(2.f-F32(digit))*7.f*(1.f-curl)*DEG_TO_RAD,LLVector3::z_axis)*rotation;
   bone->second.rotation=rotation;any=true;
  }
 }
 session().message=any?"Hand pose applied.":"This skeleton has no finger joints.";
 return any;
}
bool lookAtCamera() {
 auto* av=avatar();auto head=session().bones.find("mHead");if(!av||head==session().bones.end())return false;
 auto* headJoint=av->getJoint("mHead");auto* neck=av->getJoint("mNeck");if(!headJoint||!neck)return false;
 LLVector3 direction=LLViewerCamera::getInstance()->getOrigin()-headJoint->getWorldPosition();
 if(direction.normalize()<.05f)return false;
 LLQuaternion world;world.shortestArc(LLVector3::x_axis,direction);
 LLQuaternion local=world*~neck->getWorldRotation();local.normalize();
 // A head turns about 75 degrees at most.
 F32 angle=0.f;LLVector3 axis;local.getAngleAxis(&angle,axis);
 if(angle>F_PI)angle=F_TWO_PI-angle;
 const F32 limit=75.f*DEG_TO_RAD;
 if(angle>limit)local=slerp(limit/angle,LLQuaternion::DEFAULT,local);
 checkpoint();head->second.rotation=local;session().message="Looking at the camera.";return true;
}
bool groundPose() {
 auto* av=avatar();auto pelvis=session().bones.find("mPelvis");if(!av||pelvis==session().bones.end()||av->isSitting())return false;
 // Each part's distance from the floor when it rests on it.
 struct Part{const char* name;F32 clearance;};
 static const std::array<Part,13> parts{{{"mToeLeft",-1.f},{"mToeRight",-1.f},{"mFootLeft",-1.f},{"mFootRight",-1.f},
  {"mKneeLeft",.06f},{"mKneeRight",.06f},{"mHandLeft",.03f},{"mHandRight",.03f},{"mElbowLeft",.05f},{"mElbowRight",.05f},
  {"mPelvis",.1f},{"mChest",.12f},{"mHead",.1f}}};
 F32 lowest=std::numeric_limits<F32>::max();LLVector3 at;
 for(const auto& part:parts)if(auto* joint=av->getJoint(part.name)){
  const LLVector3 position=joint->getWorldPosition();if(!position.isFinite())continue;
  const F32 bottom=position.mV[VZ]-(part.clearance<0.f?session().footClearance:part.clearance);
  if(bottom<lowest){lowest=bottom;at=position;}
 }
 if(lowest==std::numeric_limits<F32>::max())return false;
 F32 floor=0.f;
 if(!floorBelow(*av,at,llmax(.6f,av->getRenderPosition().mV[VZ]-at.mV[VZ]+.3f),floor))return false;
 const F32 change=floor-lowest;
 if(std::abs(change)<.004f)return true;
 pelvis->second.offset.mV[VZ]=llclamp(pelvis->second.offset.mV[VZ]+change,-2.f,2.f);
 return true;
}
LLSD shareable() {
 if(session().bones.empty()||session().target!=gAgent.getID())return LLSD();
 LLSD out;out["format"]="AeloSharedPose";out["version"]=1;LLSD bones=LLSD::emptyMap();
 for(const auto& [name,bone]:session().bones){
  LLQuaternion q=bone.rotation;q.normalize();if(q.mQ[VW]<0.f)for(F32& v:q.mQ)v=-v;
  const bool turned=q.mQ[VW]<.99999f,moved=!bone.offset.isExactlyZero();
  if(!turned&&!moved)continue;
  LLSD value=LLSD::emptyArray();
  for(int i=0;i<3;++i)value.append(S32(std::lround(q.mQ[i]*10000.f)));
  if(moved)for(int i=0;i<3;++i)value.append(S32(std::lround(llclamp(bone.offset.mV[i],-2.f,2.f)*10000.f)));
  bones[name]=value;
  if(bones.size()>=200)break;
 }
 out["bones"]=bones;return out;
}
void setShared(const LLUUID& avatar, const LLSD& pose) {
 if(avatar.isNull()||avatar==gAgent.getID())return;
 auto& entry=shared[avatar];
 entry.bones.clear(); // with no bones, the avatar is put back and dropped at its next update
 if(pose["format"].asString()!="AeloSharedPose"||pose["version"].asInteger()!=1||!pose["bones"].isMap()||pose["bones"].size()>200)return;
 for(auto it=pose["bones"].beginMap();it!=pose["bones"].endMap();++it){
  const auto& value=it->second;if(it->first.size()>48||!value.isArray()||(value.size()!=3&&value.size()!=6))continue;
  LLQuaternion q;F32 sum=0.f;
  for(int i=0;i<3;++i){q.mQ[i]=F32(value[i].asInteger())/10000.f;sum+=q.mQ[i]*q.mQ[i];}
  if(!std::isfinite(sum)||sum>1.0001f)continue;
  q.mQ[VW]=std::sqrt(llmax(0.f,1.f-sum));q.normalize();
  LLVector3 offset;
  if(value.size()==6)for(int i=0;i<3;++i)offset.mV[i]=llclamp(F32(value[3+i].asInteger())/10000.f,-2.f,2.f);
  entry.bones[it->first]={q,offset};
 }
}
void clearShared() {for(auto& [id,entry]:shared)entry.bones.clear();}
bool hasShared(const LLUUID& avatar) {auto it=shared.find(avatar);return it!=shared.end()&&!it->second.bones.empty();}
void mirror() {
 auto name=session().selected;auto pos=name.find("Left");std::string from="Left",to="Right";
 if(pos==std::string::npos){pos=name.find("Right");from="Right";to="Left";}if(pos==std::string::npos)return;
 auto src=session().bones.find(name);name.replace(pos,from.size(),to);auto dst=session().bones.find(name);if(src==session().bones.end() || dst==session().bones.end())return;
 checkpoint();auto q=src->second.rotation;q.mQ[0]=-q.mQ[0];q.mQ[2]=-q.mQ[2];dst->second.rotation=q;
 dst->second.offset=src->second.offset;dst->second.offset.mV[1]=-dst->second.offset.mV[1];
 session().message="Mirrored across local Y. Check asymmetric custom skeletons.";
}
}
