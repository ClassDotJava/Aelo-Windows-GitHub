/** Local acoustic visibility estimate. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llagent.h"
#include "llagentcamera.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llframetimer.h"
#include "llaurexatools.h"
#include "pipeline.h"
#include <array>
#include <map>
#include <cmath>

// How much walls stand between a sound and your ears, 0 (open) to 1 (sealed).
// Three rays (straight, and either side of the source) so sound still comes
// through doorways; each counts the real walls it crosses, so one thin wall
// muffles a little and a whole building muffles a lot. Small props, people,
// what they wear and roofs hidden by build mode do not count as walls.
namespace AeloOcclusion {
struct Entry { F64 tested=-1.,updated=0.;F32 target=0.f,value=0.f; };

inline bool wall(LLViewerObject* object,const LLUUID& source){
 if(!object||object->isAvatar()||object->isAttachment()||object->getID()==source)return false;
 if(auto* root=object->getRootEdit();root&&root->getID()==source)return false;
 if(AurexaTools::hideObject(object))return false;
 // Walls, floors and doors are large in at least two directions; cups,
 // lamps and plants are not.
 const LLVector3 size=object->getScale();
 int large=0;for(int i=0;i<3;++i)if(size.mV[i]>=.8f)++large;
 return large>=2;
}

// Walls crossed between two points, at most three.
inline int wallsBetween(const LLUUID& source,LLVector3 start,const LLVector3& end,int& budget){
 LLVector3 direction=end-start;const F32 length=direction.normalize();
 if(length<=.2f)return 0;
 int walls=0;LLUUID last{};
 for(int step=0;step<6&&budget>0&&walls<3;++step){
  --budget;LLVector4a from,to,hit;from.load3(start.mV);to.load3(end.mV);S32 face=-1;
  auto* object=gPipeline.lineSegmentIntersectInWorld(from,to,false,false,true,false,&face,nullptr,nullptr,&hit);
  if(!object)break;
  if(wall(object,source)){
   // One wall made of several prims still counts once.
   const auto root=object->getRootEdit()?object->getRootEdit()->getID():object->getID();
   if(root!=last)++walls;
   last=root;
  }
  start.setVec(hit.getF32ptr());start+=direction*.15f;
  if((end-start)*direction<=.15f)break;
 }
 return walls;
}

inline F32 amount(const LLUUID& id,const LLVector3& source,const LLVector3& ear){
 static std::map<LLUUID,Entry> cache;static F64 budgetAt=0.;static int budget=0;
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(now>=budgetAt){budget=24;budgetAt=now+.05;}
 if(!cache.count(id) && cache.size()>=256)cache.erase(cache.begin());
 auto& entry=cache[id];
 if(now-entry.tested>=.3 && budget>0){
  entry.tested=now;entry.target=0.f;
  LLVector3 direction=source-ear;const F32 distance=direction.normalize();
  if(distance>.4f && distance<96.f){
   // Either side of the source, level with the ground, so a doorway next to
   // the straight line still lets sound through.
   LLVector3 side=direction%LLVector3::z_axis;
   if(side.normalize()<.01f)side=LLVector3::x_axis;
   const F32 spread=llclamp(distance*.08f,.3f,.9f);
   const LLVector3 from=ear+direction*.2f,to=source-direction*.15f;
   const std::array<LLVector3,3> targets{to,to+side*spread,to-side*spread};
   std::array<F32,3> blocked{};
   for(size_t i=0;i<targets.size();++i)
    blocked[i]=1.f-std::pow(.42f,F32(wallsBetween(id,from,targets[i],budget)));
   // The straight line matters most; the side rays open up doorways.
   entry.target=llclamp((blocked[0]*2.f+blocked[1]+blocked[2])*.25f,0.f,1.f);
  }
 }
 const F32 dt=llclamp(F32(now-entry.updated),0.f,.1f);entry.updated=now;
 entry.value+=(entry.target-entry.value)*(1.f-std::exp(-dt/.2f));
 return llclamp(entry.value,0.f,1.f);
}

// Voices are mixed by the voice server: the viewer can set each person's
// volume, not filter their tone, so walls make voices quieter.
inline F32 voiceFactor(const LLUUID& id,const LLVector3& ear){
 if(!gSavedSettings.getBOOL("AeloWallVoice") || !gAgent.getRegion())return 1.f;
 auto* avatar=gObjectList.findObject(id);if(!avatar || !avatar->isAvatar())return 1.f;
 const F32 blocked=amount(id,avatar->getPositionAgent()+LLVector3(0.f,0.f,.6f),ear);
 return 1.f-blocked*llclamp(gSavedSettings.getF32("AeloWallStrength"),0.f,1.f)*.8f;
}
}
