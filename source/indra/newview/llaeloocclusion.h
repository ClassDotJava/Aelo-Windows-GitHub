/** Local acoustic visibility estimate. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llagent.h"
#include "llagentcamera.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llframetimer.h"
#include "pipeline.h"
#include <map>
#include <cmath>
namespace AeloOcclusion {
struct Entry { F64 tested=-1.,updated=0.;F32 target=0.f,value=0.f; };
inline F32 amount(const LLUUID& id,const LLVector3& source,const LLVector3& ear){
 static std::map<LLUUID,Entry> cache;static F64 budgetAt=0.;static int budget=0;
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(now>=budgetAt){budget=8;budgetAt=now+.05;}
 if(!cache.count(id) && cache.size()>=256)cache.erase(cache.begin());
 auto& entry=cache[id];
 if(now-entry.tested>=.25 && budget>0){
  entry.tested=now;entry.target=0.f;
  LLVector3 direction=source-ear;const F32 distance=direction.normalize();
  if(distance>.4f && distance<96.f){
   LLVector3 start=ear+direction*.2f;const LLVector3 end=source-direction*.15f;
   for(int skip=0;skip<4 && budget>0;++skip){
    --budget;LLVector4a from,to,hit;from.load3(start.mV);to.load3(end.mV);S32 face=-1;
    auto* object=gPipeline.lineSegmentIntersectInWorld(from,to,false,false,true,false,&face,nullptr,nullptr,&hit);
    if(!object)break;
    if(!object->isAvatar() && !object->isAttachment() && object->getID()!=id){entry.target=1.f;break;}
    start.setVec(hit.getF32ptr());start+=direction*.2f;
    if((source-start)*direction<=.2f)break;
   }
  }
 }
 const F32 dt=llclamp(F32(now-entry.updated),0.f,.1f);entry.updated=now;
 entry.value+=(entry.target-entry.value)*(1.f-std::exp(-dt/.25f));
 return llclamp(entry.value,0.f,1.f);
}
inline F32 voiceFactor(const LLUUID& id,const LLVector3& ear){
 if(!gSavedSettings.getBOOL("AeloWallVoice") || !gAgent.getRegion())return 1.f;
 auto* avatar=gObjectList.findObject(id);if(!avatar || !avatar->isAvatar())return 1.f;
 const F32 blocked=amount(id,avatar->getPositionAgent()+LLVector3(0.f,0.f,1.f),ear);
 return 1.f-blocked*llclamp(gSavedSettings.getF32("AeloWallStrength"),0.f,1.f)*.70f;
}
}
