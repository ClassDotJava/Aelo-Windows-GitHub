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
// Changes when a worn item would be captured differently: a part arrived,
// moved or was resized, or a HUD showed or hid one of its faces. Cheap enough
// to ask about every worn item once a second; 0 when it is not worn.
std::size_t wornState(const LLUUID& item);
}
