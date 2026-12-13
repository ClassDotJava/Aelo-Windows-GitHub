/**
 * @file llfloaterbuy.cpp
 * @author James Cook
 * @brief LLFloaterBuy class implementation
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
 * Floater that appears when buying an object, giving a preview
 * of its contents and their permissions.
 */

#include "llviewerprecompiledheaders.h"

#include "llfloaterbuy.h"

#include "llagent.h"            // for agent id
#include "llinventorymodel.h"   // for gInventory
#include "llfloaterreg.h"
#include "llinventoryicon.h"
#include "llinventorydefines.h"
#include "llinventoryfunctions.h"
#include "llnotificationsutil.h"
#include "llselectmgr.h"
#include "llviewerobject.h"

LLFloaterBuy::LLFloaterBuy(const LLSD& key)
:   LLFloaterAeloPayBase(key),
    mSelectionUpdateSlot()
{
}

bool LLFloaterBuy::postBuild()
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

// static
std::string LLFloaterBuy::nextOwnerRights(U32 mask)
{
    std::string text;
    const auto add = [&text](bool on, const char* word) { if (on) text += (text.empty() ? "" : " \xC2\xB7 ") + std::string(word); };
    add((mask & PERM_COPY) != 0, "copy");
    add((mask & PERM_MODIFY) != 0, "change");
    add((mask & PERM_TRANSFER) != 0, "give away");
    return text.empty() ? std::string("view only") : text;
}

LLFloaterBuy::~LLFloaterBuy()
{
    removeVOInventoryListener();
    mObjectSelection = nullptr;
}

// static
void LLFloaterBuy::show(const LLSaleInfo& sale_info)
{
    LLObjectSelectionHandle selection = LLSelectMgr::getInstance()->getSelection();

    if (selection->getRootObjectCount() != 1)
    {
        LLNotificationsUtil::add("BuyOneObjectOnly");
        return;
    }

    LLSelectNode* node = selection->getFirstRootNode();
    if (!node)
        return;

    LLUUID owner_id;
    std::string owner_name;
    if (!LLSelectMgr::getInstance()->selectGetOwner(owner_id, owner_name))
    {
        LLNotificationsUtil::add("BuyObjectOneOwner");
        return;
    }

    LLFloaterBuy* floater = LLFloaterReg::showTypedInstance<LLFloaterBuy>("buy_object");
    if (!floater)
        return;

    floater->mThings.clear();
    floater->mListEmpty = "Looking inside\xE2\x80\xA6";
    floater->mSaleInfo = sale_info;
    floater->mObjectSelection = LLSelectMgr::getInstance()->getEditSelection();

    LLViewerObject* obj = selection->getFirstRootObject();
    Who who;
    who.kind = Kind::Thing;
    who.id = obj ? obj->getID() : node->mItemID;
    who.name = node->mName.empty() ? std::string("Object") : node->mName;
    who.payee = "its owner";
    who.under = (sale_info.getSaleType() == LLSaleInfo::FS_ORIGINAL ? "The original. You can: " : "A copy for you. You can: ")
        + nextOwnerRights(node->mPermissions->getMaskNextOwner());
    floater->mReady = true;
    floater->mAmount = sale_info.getSalePrice();
    floater->begin(who);
    floater->nameFor(owner_id, node->mPermissions->isGroupOwned(), true);

    // Must do this after the floater is created, because
    // sometimes the inventory is already there and
    // the callback is called immediately.
    floater->registerVOInventoryListener(obj,NULL);
    floater->requestVOInventory();

    if (!floater->mSelectionUpdateSlot.connected())
    {
        floater->mSelectionUpdateSlot = LLSelectMgr::getInstance()->mUpdateSignal.connect(boost::bind(&LLFloaterBuy::onSelectionChanged, floater));
    }
}

void LLFloaterBuy::inventoryChanged(LLViewerObject* obj,
                                 LLInventoryObject::object_list_t* inv,
                                 S32 serial_num,
                                 void* data)
{
    if (!obj)
    {
        LL_WARNS() << "No object in LLFloaterBuy::inventoryChanged" << LL_ENDL;
        return;
    }

    if (!inv)
    {
        LL_WARNS() << "No inventory in LLFloaterBuy::inventoryChanged"
            << LL_ENDL;
        removeVOInventoryListener();
        return;
    }

    mThings.clear();
    LLInventoryObject::object_list_t::const_iterator it = inv->begin();
    LLInventoryObject::object_list_t::const_iterator end = inv->end();
    for ( ; it != end; ++it )
    {
        LLInventoryObject* obj = (LLInventoryObject*)(*it);

        // Skip folders, so we know we have inventory items only
        if (obj->getType() == LLAssetType::AT_CATEGORY)
            continue;

        // Skip the mysterious blank InventoryObject
        if (obj->getType() == LLAssetType::AT_NONE)
            continue;


        LLInventoryItem* inv_item = (LLInventoryItem*)(obj);

        // Skip items we can't transfer
        if (!inv_item->getPermissions().allowTransferTo(gAgent.getID()))
            continue;

        // Compute icon for this item
        bool item_is_multi = false;
        if (( inv_item->getFlags() & LLInventoryItemFlags::II_FLAGS_LANDMARK_VISITED
            || inv_item->getFlags() & LLInventoryItemFlags::II_FLAGS_OBJECT_HAS_MULTIPLE_ITEMS)
            && !(inv_item->getFlags() & LLInventoryItemFlags::II_FLAGS_SUBTYPE_MASK))
        {
            item_is_multi = true;
        }

        std::string icon_name = LLInventoryIcon::getIconName(inv_item->getType(),
                             inv_item->getInventoryType(),
                             inv_item->getFlags(),
                             item_is_multi);
        mThings.push_back({icon_name, obj->getName(), nextOwnerRights(inv_item->getPermissions().getMaskNextOwner())});
    }
    mListEmpty = "Nothing else inside";
    removeVOInventoryListener();
}

void LLFloaterBuy::onSelectionChanged()
{

    if (LLSelectMgr::getInstance()->getEditSelection()->getRootObjectCount() == 0)
    {
        removeVOInventoryListener();
        closeFloater();
    }
    else if (LLSelectMgr::getInstance()->getEditSelection()->getRootObjectCount() > 1)
    {
        removeVOInventoryListener();
        mThings.clear();
        mReady = false;
        mWaiting = "Select one object to buy";
    }
}

bool LLFloaterBuy::send(S32)
{
    // What happens to the selection now no longer matters to this window.
    mSelectionUpdateSlot.disconnect();

    // Put the items where we put new folders.
    LLUUID category_id;
    category_id = gInventory.findCategoryUUIDForType(LLFolderType::FT_OBJECT);

    // *NOTE: doesn't work for multiple object buy, which UI does not
    // currently support sale info is used for verification only, if
    // it doesn't match region info then sale is canceled.
    LLSelectMgr::getInstance()->sendBuy(gAgent.getID(), category_id, mSaleInfo );
    return true;
}

// virtual
void LLFloaterBuy::onClose(bool app_quitting)
{
    if (mSelectionUpdateSlot.connected())
    {
        mSelectionUpdateSlot.disconnect();
    }

    mObjectSelection.clear();
}
