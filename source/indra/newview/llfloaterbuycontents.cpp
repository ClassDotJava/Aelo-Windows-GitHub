/**
 * @file llfloaterbuycontents.cpp
 * @author James Cook
 * @brief LLFloaterBuyContents class implementation
 *
 * $LicenseInfo:firstyear=2004&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

/**
 * Shows the contents of an object and their permissions when you
 * click "Buy..." on an object with "Sell Contents" checked.
 */

#include "llviewerprecompiledheaders.h"

#include "llfloaterbuycontents.h"
#include "llfloaterbuy.h" // nextOwnerRights


#include "llagent.h"            // for agent id
#include "llinventorydefines.h"
#include "llinventoryfunctions.h"
#include "llinventoryicon.h"
#include "llinventorymodel.h"   // for gInventory
#include "llfirstuse.h"
#include "llfloaterreg.h"
#include "llnotificationsutil.h"
#include "llselectmgr.h"
#include "llviewerobject.h"

LLFloaterBuyContents::LLFloaterBuyContents(const LLSD& key)
:   LLFloaterAeloPayBase(key)
{
}

bool LLFloaterBuyContents::postBuild()
{
    mVerb = "Buy";
    mFree = mMemo = false;
    mListed = true;
    mEnterPays = false; // to avoid accidental buy (SL-43130)
    if (!LLFloaterAeloPayBase::postBuild()) return false;

    // Always center the dialog: purchases are important and should be center
    // screen, even when the application window changed size since last time.
    center();
    return true;
}

LLFloaterBuyContents::~LLFloaterBuyContents()
{
    removeVOInventoryListener();
}


// static
void LLFloaterBuyContents::show(const LLSaleInfo& sale_info)
{
    LLObjectSelectionHandle selection = LLSelectMgr::getInstance()->getSelection();

    if (selection->getRootObjectCount() != 1)
    {
        LLNotificationsUtil::add("BuyContentsOneOnly");
        return;
    }

    LLUUID owner_id;
    std::string owner_name;
    if (!LLSelectMgr::getInstance()->selectGetOwner(owner_id, owner_name))
    {
        LLNotificationsUtil::add("BuyContentsOneOwner");
        return;
    }

    LLSelectNode* node = selection->getFirstRootNode();
    if (!node) return;

    LLFloaterBuyContents* floater = LLFloaterReg::showTypedInstance<LLFloaterBuyContents>("buy_object_contents");
    if (!floater)
        return;

    floater->mObjectSelection = LLSelectMgr::getInstance()->getEditSelection();
    floater->mSaleInfo = sale_info;
    floater->mThings.clear();
    floater->mListEmpty = "Looking inside\xE2\x80\xA6";
    floater->mTick.clear();
    floater->mTicked = false;
    // Nothing to buy until something inside turns out to be for you.
    floater->mReady = false;
    floater->mWaiting = "Looking inside\xE2\x80\xA6";
    floater->mAmount = sale_info.getSalePrice();

    LLViewerObject* obj = selection->getFirstRootObject();
    Who who;
    who.kind = Kind::Thing;
    who.id = obj ? obj->getID() : node->mItemID;
    who.name = node->mName.empty() ? std::string("Object") : node->mName;
    who.payee = "its owner";
    who.under = "You get what is inside";
    floater->begin(who);
    floater->nameFor(owner_id, node->mPermissions->isGroupOwned(), true);

    // Must do this after the floater is created, because
    // sometimes the inventory is already there and
    // the callback is called immediately.
    floater->registerVOInventoryListener(obj,NULL);
    floater->requestVOInventory();
}


void LLFloaterBuyContents::inventoryChanged(LLViewerObject* obj,
                                            LLInventoryObject::object_list_t* inv,
                                 S32 serial_num,
                                 void* data)
{
    if (!obj)
    {
        LL_WARNS() << "No object in LLFloaterBuyContents::inventoryChanged" << LL_ENDL;
        return;
    }

    mThings.clear();
    mReady = false;
    mWaiting = "Nothing here to buy";
    mListEmpty = "Nothing inside is for sale";

    if (!inv)
    {
        LL_WARNS() << "No inventory in LLFloaterBuyContents::inventoryChanged"
            << LL_ENDL;

        return;
    }

    LLUUID owner_id;
    bool is_group_owned;
    LLAssetType::EType asset_type;
    LLInventoryType::EType inv_type;
    S32 wearable_count = 0;

    LLInventoryObject::object_list_t::const_iterator it = inv->begin();
    LLInventoryObject::object_list_t::const_iterator end = inv->end();

    for ( ; it != end; ++it )
    {
        asset_type = (*it)->getType();

        // Skip folders, so we know we have inventory items only
        if (asset_type == LLAssetType::AT_CATEGORY)
            continue;

        LLInventoryItem* inv_item = (LLInventoryItem*)((LLInventoryObject*)(*it));
        inv_type = inv_item->getInventoryType();

        // Count clothing items for later
        if (LLInventoryType::IT_WEARABLE == inv_type)
        {
            wearable_count++;
        }

        // Skip items the object's owner can't copy (and hence can't sell)
        if (!inv_item->getPermissions().getOwnership(owner_id, is_group_owned))
            continue;

        if (!inv_item->getPermissions().allowCopyBy(owner_id, owner_id))
            continue;

        // Skip items we can't transfer
        if (!inv_item->getPermissions().allowTransferTo(gAgent.getID()))
            continue;

        // There will be at least one item shown in the display, so go
        // ahead and enable the buy button.
        mReady = true;

        bool item_is_multi = false;
        if ((inv_item->getFlags() & LLInventoryItemFlags::II_FLAGS_LANDMARK_VISITED
            || inv_item->getFlags() & LLInventoryItemFlags::II_FLAGS_OBJECT_HAS_MULTIPLE_ITEMS)
            && !(inv_item->getFlags() & LLInventoryItemFlags::II_FLAGS_SUBTYPE_MASK))
        {
            item_is_multi = true;
        }

        std::string icon_name = LLInventoryIcon::getIconName(inv_item->getType(),
                                 inv_item->getInventoryType(),
                                 inv_item->getFlags(),
                                 item_is_multi);
        mThings.push_back({icon_name, (*it)->getName(), LLFloaterBuy::nextOwnerRights(inv_item->getPermissions().getMaskNextOwner())});
    }

    mTick = wearable_count > 0 ? "Wear the clothing now" : "";
}

bool LLFloaterBuyContents::send(S32)
{
    removeVOInventoryListener();

    // We may want to wear this item
    if (mTicked && !mTick.empty())
    {
        LLInventoryState::sWearNewClothing = true;
    }

    // Put the items where we put new folders.
    LLUUID category_id;
    category_id = gInventory.findCategoryUUIDForType(LLFolderType::FT_ROOT_INVENTORY);

    // *NOTE: doesn't work for multiple object buy, which UI does not
    // currently support sale info is used for verification only, if
    // it doesn't match region info then sale is canceled.
    LLSelectMgr::getInstance()->sendBuy(gAgent.getID(), category_id, mSaleInfo);

    // NOTE: do this here instead of on receipt of object, since contents are transfered
    // via a generic BulkUpdateInventory message with no way of distinguishing it from
    // other inventory operations
    LLFirstUse::newInventory();
    return true;
}
