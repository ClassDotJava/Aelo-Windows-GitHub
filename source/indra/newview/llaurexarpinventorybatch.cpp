/** Reviewable Vault inventory moves. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpinventorybatch.h"

#include "llagent.h"
#include "llappearancemgr.h"
#include "llaurexaao.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include <algorithm>
#include <unordered_set>

namespace RPInventory
{
namespace
{
bool personal(const LLUUID& id)
{
    return id.notNull() && gInventory.isObjectDescendentOf(id,gInventory.getRootFolderID());
}

bool inFolder(const LLUUID& id,LLFolderType::EType type)
{
    const auto folder=gInventory.findCategoryUUIDForType(type);
    return folder.notNull() && (id==folder || gInventory.isObjectDescendentOf(id,folder));
}

bool allowedFolder(const LLUUID& id,bool trash,bool undo)
{
    const auto* folder=gInventory.getCategory(id);
    if (!folder || folder->getOwnerID()!=gAgent.getID()) return false;
    if (trash) return folder->getPreferredType()==LLFolderType::FT_TRASH && gInventory.isCategoryComplete(id);
    if (id==gInventory.getRootFolderID()) return undo;
    if (!personal(id) || inFolder(id,LLFolderType::FT_TRASH) || inFolder(id,LLFolderType::FT_CURRENT_OUTFIT)
        || inFolder(id,LLFolderType::FT_OUTBOX) || inFolder(id,LLFolderType::FT_MARKETPLACE_LISTINGS)
        || (!undo && inFolder(id,LLFolderType::FT_INBOX))) return false;
    return undo || folder->getPreferredType()==LLFolderType::FT_NONE;
}

bool trashRoom(size_t incoming)
{
    const auto trash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
    if (trash.isNull() || !gInventory.isCategoryComplete(trash)) return false;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    gInventory.collectDescendents(trash,folders,items,LLInventoryModel::INCLUDE_TRASH);
    const auto limit=gSavedSettings.getU32("InventoryTrashMaxCapacity");
    return (!limit || folders.size()+items.size()+incoming<limit)
        && std::all_of(folders.begin(),folders.end(),[](const auto& folder)
        {
            return folder && gInventory.isCategoryComplete(folder->getUUID());
        });
}

bool allowedItem(const LLViewerInventoryItem* item,bool trash,bool undo)
{
    if (!item || !item->isFinished() || !personal(item->getUUID())) return false;
    const auto id=item->getUUID();
    if (inFolder(id,LLFolderType::FT_CURRENT_OUTFIT) || inFolder(id,LLFolderType::FT_OUTBOX)
        || inFolder(id,LLFolderType::FT_MARKETPLACE_LISTINGS)) return false;
    if (!undo && inFolder(id,LLFolderType::FT_TRASH)) return false;
    if (trash && (item->getIsLinkType() || item->getType() == LLAssetType::AT_ANIMATION) &&
        LLAurexaAO::instanceExists() && LLAurexaAO::instance().usesInventoryItem(id)) return false;
    if (trash && (get_is_item_worn(item) || LLAppearanceMgr::instance().getIsProtectedCOFItem(item))) return false;
    return item->getIsLinkType() || item->getPermissions().getOwner()==gAgent.getID();
}
}

MovePlan planMove(const std::vector<LLUUID>& ids,const LLUUID& folder,bool trash)
{
    MovePlan plan{gAgent.getID(),gInventory.getRootFolderID(),{},0,trash};
    if (plan.owner.isNull() || !gAgent.getRegion() || !gInventory.isInventoryUsable()
        || !allowedFolder(folder,trash,false) || (trash && !trashRoom(ids.size())))
    {
        plan.skipped=ids.size();
        return plan;
    }
    std::unordered_set<LLUUID> seen;
    for (const auto& id : ids)
    {
        const auto* item=gInventory.getItem(id);
        if (!seen.insert(id).second) continue;
        if (plan.moves.size()>=500 || !allowedItem(item,trash,false) || item->getParentUUID()==folder)
        {
            ++plan.skipped;
            continue;
        }
        plan.moves.push_back({id,item->getParentUUID(),folder});
    }
    return plan;
}

bool ordinaryDestination(const LLUUID& id)
{
    return allowedFolder(id,false,false);
}

bool trashCapacity(size_t count)
{
    return trashRoom(count);
}

bool canRename(const LLViewerInventoryItem* item)
{
    return allowedItem(item,false,false) && item->getInventoryType()!=LLInventoryType::IT_CALLINGCARD
        && !inFolder(item->getUUID(),LLFolderType::FT_INBOX)
        && item->getPermissions().allowModifyBy(gAgent.getID());
}

bool applyMove(const MovePlan& plan,const Move& move,bool undo,bool capacityChecked)
{
    if (plan.owner!=gAgent.getID() || plan.root!=gInventory.getRootFolderID()
        || !gAgent.getRegion() || !gInventory.isInventoryUsable()) return false;
    const auto destination=undo?move.from:move.to;
    const bool trash=plan.trash && !undo;
    if (!allowedFolder(destination,trash,undo)) return false;
    if (move.category)
    {
        if (!plan.trash) return false;
        auto* category=gInventory.getCategory(move.item);
        if (!category || category->getPreferredType()!=LLFolderType::FT_NONE
            || category->getOwnerID()!=plan.owner || category->getParentUUID()!=(undo?move.to:move.from)
            || !personal(move.item) || !gInventory.isCategoryComplete(move.item)) return false;
        if (!undo && (!ordinaryDestination(move.item) || (!capacityChecked && !trashRoom(1)))) return false;
        LLInventoryModel::cat_array_t* categories=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        gInventory.getDirectDescendentsOf(move.item,categories,items);
        if (!undo && ((categories && !categories->empty()) || (items && !items->empty()))) return false;
        gInventory.changeCategoryParent(category,destination,trash);
        category=gInventory.getCategory(move.item);
        return category && category->getParentUUID()==destination;
    }
    auto* item=gInventory.getItem(move.item);
    if (!allowedItem(item,trash,undo) || item->getParentUUID()!=(undo?move.to:move.from)) return false;
    if (!undo && !move.name.empty() && item->getName()!=move.name) return false;
    if (trash && move.requireBroken && (!item->getIsLinkType()
        || gInventory.getObject(item->getLinkedUUID()))) return false;
    if (trash && move.keep.notNull())
    {
        const auto* keep=gInventory.getItem(move.keep);
        if (!allowedItem(keep,false,false) || keep->getParentUUID()!=move.from
            || keep->getAssetUUID().isNull() || keep->getAssetUUID()!=item->getAssetUUID()
            || keep->getCreatorUUID()!=item->getCreatorUUID() || keep->getType()!=item->getType()
            || keep->getName()!=item->getName() || keep->getPermissions()!=item->getPermissions()) return false;
    }
    if (trash && !capacityChecked && !trashRoom(1)) return false;
    gInventory.changeItemParent(item,destination,trash);
    item=gInventory.getItem(move.item);
    return item && item->getParentUUID()==destination;
}
}
