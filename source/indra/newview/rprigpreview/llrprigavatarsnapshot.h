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

// With includePrims, items made of ordinary prims (jewellery, hair, props) are
// listed too, for the full-outfit pictures.
std::vector<WornMesh> listSelfMeshes(bool includePrims = false);
ImportedModel captureSelfMesh(const Rig& rig, const LLUUID& item, bool includeRigid = false,
    SnapshotPolicy::Counts limits = SnapshotPolicy::perItem);
}
