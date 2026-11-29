// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llrprigmodel.h"
#include "llrprigsnapshotpolicy.h"
#include "lluuid.h"

namespace RPRigPreview
{
struct WornMesh
{
    LLUUID item;
    std::string name;
};

std::vector<WornMesh> listSelfMeshes();
ImportedModel captureSelfMesh(const Rig& rig, const LLUUID& item, bool includeRigid = false,
    SnapshotPolicy::Counts limits = SnapshotPolicy::perItem);
}
