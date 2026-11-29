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
 // Symmetric editing: the selected joint's change is mirrored to its other side.
 bool symmetric = false;
 // Keep the posed body on the ground (the lowest point rests on the floor).
 bool grounded = false;
 // Height of the feet above the floor when posing started, for grounding.
 F32 footClearance = .06f;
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
// Whole-pose tools.
void mirrorPose();                                  // swap and mirror every left/right joint
bool handPreset(const std::string& preset, int side); // relaxed, fist, point, peace, open, grip; side -1 both, 0 left, 1 right
bool lookAtCamera();                                // turn the head toward the camera
bool groundPose();                                  // rest the lowest point of the pose on the floor
// Shared poses (photo sessions): the compact form of my pose to send, and
// other people's poses shown on their avatars here. Empty when not posing.
LLSD shareable();
void setShared(const LLUUID& avatar, const LLSD& pose); // undefined clears
void clearShared();
bool hasShared(const LLUUID& avatar);
}
#endif
