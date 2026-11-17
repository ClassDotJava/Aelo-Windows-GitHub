/** Aelo local pose editing. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_POSE_H
#define LL_AUREXA_POSE_H
#include "lluuid.h"
#include "llsd.h"
#include "v3math.h"
#include "llquaternion.h"
#include <map>
#include <string>
class LLVOAvatar;
namespace AurexaPose {
struct Bone {
 LLVector3 base, offset, livePosition;
 LLQuaternion rotation, originalRotation, liveRotation;
 bool applied = false;
};
struct Session {
 LLUUID target;
 U32 serial = 0, generation = 0;
 std::map<std::string,Bone> bones;
 std::string selected, group = "Body", message = "Local only. Choose an avatar and start posing.";
 bool streaming = false;
 F64 streamTime = 0.;
 std::map<std::string,LLQuaternion> streamRotations;
 bool move = false, handles = true, fine = false;
};
Session& session();
LLVOAvatar* avatar();
bool isTarget(const LLVOAvatar& av);
bool movementLocked();
bool start(const LLUUID& id);
void stop();
void beforeUpdate(LLVOAvatar& av);
bool afterUpdate(LLVOAvatar& av);
bool included(const std::string& name);
void checkpoint();
void checkpoint(const LLSD& previous);
void undo(bool redo = false);
void edit(const LLVector3& values);
LLVector3 values();
void reset(bool all);
void mirror();
LLSD snapshot();
bool load(const LLSD& pose);
bool stream(const LLSD& frame);
}
#endif
