/** Puts something from your inventory down at a chosen spot. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaelorez.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llinventorymodel.h"
#include "lltooldraganddrop.h"
#include "llviewerinventory.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "llvoavatarself.h"
#include "message.h"
#include "pipeline.h"

std::string AeloRez::refusal()
{
    if (!gAgent.getRegion() || !isAgentAvatarValid()) return "You are still arriving.";
    if (AurexaRLV::blocked("rez") || AurexaRLV::blocked("edit")) return "Putting things down is restricted by RLV.";
    if (!LLViewerParcelMgr::getInstance()->allowAgentBuild()) return "This land doesn't let you put things down. Try your own land or a sandbox.";
    return {};
}

F32 AeloRez::floorUnder(const LLVector3& spot)
{
    const F32 feet = isAgentAvatarValid() && gAgent.getRegion()
        ? gAgent.getRegion()->getPosRegionFromAgent(gAgentAvatarp->getPositionAgent()).mV[VZ] - gAgentAvatarp->getPelvisToFoot() : spot.mV[VZ];
    auto* region = gAgent.getRegion();
    if (!region) return feet;
    LLVector4a start, end, hit;
    LLVector3 from(spot), to(spot);
    from.mV[VZ] = feet + 1.4f;
    to.mV[VZ] = feet - 1.6f;
    start.load3(region->getPosAgentFromRegion(from).mV);
    end.load3(region->getPosAgentFromRegion(to).mV);
    S32 face = -1;
    auto* under = gPipeline.lineSegmentIntersectInWorld(start, end, false, false, true, false, &face, nullptr, nullptr, &hit);
    // Standing on something you wear or on a person would be wrong.
    if (!under || under->isAvatar() || under->isAttachment()) return feet;
    return region->getPosRegionFromAgent(LLVector3(hit.getF32ptr())).mV[VZ];
}

bool AeloRez::rez(const LLViewerInventoryItem& item, const LLVector3& spot)
{
    auto* region = gAgent.getRegion();
    if (!refusal().empty() || !item.isFinished() || item.getType() != LLAssetType::AT_OBJECT) return false;
    // Something you can't copy leaves your inventory when it stands in the world, as it does when you drag it out.
    const bool gone = !item.getPermissions().allowCopyBy(gAgent.getID());
    LLVector3 from = region->getPosRegionFromAgent(gAgent.getPositionAgent());
    from.mV[VZ] += 1.f;

    LLMessageSystem* msg = gMessageSystem;
    msg->newMessageFast(_PREHASH_RezObject);
    msg->nextBlockFast(_PREHASH_AgentData);
    msg->addUUIDFast(_PREHASH_AgentID, gAgent.getID());
    msg->addUUIDFast(_PREHASH_SessionID, gAgent.getSessionID());
    msg->addUUIDFast(_PREHASH_GroupID, gAgent.getGroupID());
    msg->nextBlock("RezData");
    msg->addUUIDFast(_PREHASH_FromTaskID, LLUUID::null);
    msg->addU8Fast(_PREHASH_BypassRaycast, U8(true)); // exactly here, not where a line of sight ends
    msg->addVector3Fast(_PREHASH_RayStart, from);
    msg->addVector3Fast(_PREHASH_RayEnd, spot);
    msg->addUUIDFast(_PREHASH_RayTargetID, LLUUID::null);
    msg->addBOOLFast(_PREHASH_RayEndIsIntersection, false);
    msg->addBOOLFast(_PREHASH_RezSelected, false);
    msg->addBOOLFast(_PREHASH_RemoveItem, gone);
    pack_permissions_slam(msg, item.getFlags(), item.getPermissions());
    msg->nextBlockFast(_PREHASH_InventoryData);
    item.packMessage(msg);
    msg->sendReliable(region->getHost());
    if (gone)
    {
        gInventory.deleteObject(item.getUUID());
        gInventory.notifyObservers();
    }
    return true;
}
