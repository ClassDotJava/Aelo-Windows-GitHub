// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

class LLVOAvatar;

namespace RPRigPreview
{
// Whose avatar the captures (Rig::captureSelf, Rig::captureLivePose,
// listSelfMeshes, captureSelfMesh) and a renderer's skin read: yours, or
// someone near you while a Subject names them. Main thread only; keep the
// avatar alive for as long as the Subject lives.
class Subject
{
public:
    explicit Subject(LLVOAvatar* avatar);
    ~Subject();
    Subject(const Subject&) = delete;
    Subject& operator=(const Subject&) = delete;
    // The avatar to read now, or null when there is none.
    static LLVOAvatar* avatar();

private:
    LLVOAvatar* mBefore;
};
}
