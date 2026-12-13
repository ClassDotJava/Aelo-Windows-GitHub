/**
 * @file llfloaterpay.cpp
 * @author Aaron Brashears, Kelly Washington, James Cook
 * @brief Implementation of the LLFloaterPay class.
 *
 * $LicenseInfo:firstyear=2002&license=viewerlgpl$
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

#include "llviewerprecompiledheaders.h"

#include "llfloaterpay.h"
#include "llaelopaywindow.h"

#include "message.h"
#include "llfloater.h"
#include "lllslconstants.h"     // MAX_PAY_BUTTONS
#include "lluuid.h"

#include "llagent.h"
#include "llfloaterreg.h"
#include "llfloaterreporter.h"  // OBJECT_PAY_REQUEST
#include "llmutelist.h"
#include "llnotificationsutil.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llselectmgr.h"
#include "lltransactiontypes.h"

// Aelo: the pay note (llaelopaywindow.h) is the whole window. This file keeps
// Second Life's payment rules: who is paid, what a vendor asks for, and the one
// message that moves the money.
class LLFloaterPay final : public LLFloaterAeloPayBase
{
public:
    LLFloaterPay(const LLSD& key) : LLFloaterAeloPayBase(key), mTargetUUID(key.asUUID()) {}
    ~LLFloaterPay() override;
    void onClose(bool app_quitting) override;
    void draw() override;

    static void payViaObject(money_callback callback, LLSafeHandle<LLObjectSelection> selection);
    static void payDirectly(money_callback callback, const LLUUID& target_id, bool is_group);

private:
    bool send(S32 amount) override;
    static void processPayPriceReply(LLMessageSystem* msg, void** userdata);

    money_callback mCallback = nullptr;
    LLUUID mTargetUUID;
    bool mTargetIsGroup = false;
    F64 mAskedAt = 0.;
    LLSafeHandle<LLObjectSelection> mObjectSelection;

    // The one window waiting for a vendor's price.
    static LLFloaterPay* sAsking;
};

LLFloaterPay* LLFloaterPay::sAsking = nullptr;

LLFloaterPay::~LLFloaterPay()
{
    if (sAsking == this)
    {
        sAsking = nullptr;
        if (gMessageSystem) gMessageSystem->setHandlerFuncFast(_PREHASH_PayPriceReply, nullptr, nullptr);
    }
}

void LLFloaterPay::onClose(bool app_quitting)
{
    // Deselect the objects
    mObjectSelection = nullptr;
}

void LLFloaterPay::draw()
{
    if (!mReady && mAskedAt > 0. && LLFrameTimer::getElapsedSeconds() - mAskedAt > 8.)
        mWaiting = "No answer from this object";
    LLFloaterAeloPayBase::draw();
}

// static
void LLFloaterPay::processPayPriceReply(LLMessageSystem* msg, void** userdata)
{
    auto* self = reinterpret_cast<LLFloaterPay*>(userdata);
    if (!self || self != sAsking) return;

    LLUUID target;
    msg->getUUIDFast(_PREHASH_ObjectData, _PREHASH_ObjectID, target);
    if (target != self->mTargetUUID) return; // This is a message for a different object's pay info

    S32 price = PAY_PRICE_DEFAULT;
    msg->getS32Fast(_PREHASH_ObjectData, _PREHASH_DefaultPayPrice, price);
    self->mFree = price != PAY_PRICE_HIDE;
    self->mQuick.clear();
    const S32 blocks = llmin(msg->getNumberOfBlocksFast(_PREHASH_ButtonData), MAX_PAY_BUTTONS);
    for (S32 i = 0; i < blocks; ++i)
    {
        S32 amount = 0;
        msg->getS32Fast(_PREHASH_ButtonData, _PREHASH_PayButton, amount, i);
        if (amount > 0) self->mQuick.push_back(amount);
    }
    // PAY_PRICE_HIDE and PAY_PRICE_DEFAULT are negative; anything else is the
    // amount the owner suggests. A single price needs no choosing.
    const bool suggested = price != PAY_PRICE_HIDE && price != PAY_PRICE_DEFAULT;
    self->mReady = self->mFree || !self->mQuick.empty();
    self->mWaiting = "This object isn't taking payments";
    self->setAmount(suggested ? llabs(price) : self->mFree || self->mQuick.empty() ? 0 : self->mQuick.front());

    sAsking = nullptr;
    msg->setHandlerFuncFast(_PREHASH_PayPriceReply, nullptr, nullptr);
}

// static
void LLFloaterPay::payViaObject(money_callback callback, LLSafeHandle<LLObjectSelection> selection)
{
    // Object that lead to the selection, may be child
    LLViewerObject* object = selection->getPrimaryObject();
    if (!object || !object->getRegion())
        return;

    LLSelectNode* node = selection->getFirstRootNode();
    if (!node)
    {
        // object no longer exists
        LLNotificationsUtil::add("PayObjectFailed");
        return;
    }

    LLFloaterPay* floater = LLFloaterReg::showTypedInstance<LLFloaterPay>("pay_object", LLSD(object->getID()));
    if (!floater)
        return;

    floater->mCallback = callback;
    // Hold onto the selection until we close
    floater->mObjectSelection = selection;

    LLUUID owner_id;
    bool is_group = false;
    node->mPermissions->getOwnership(owner_id, is_group);
    floater->mTargetIsGroup = is_group;

    Who who;
    who.kind = Kind::Thing;
    who.id = object->getID();
    who.name = node->mName.empty() ? std::string("Object") : node->mName;
    who.payee = is_group ? "its group" : "its owner";
    who.under = "Object";
    floater->mMemo = false;
    floater->mFree = false;
    floater->mReady = false;
    floater->mWaiting = "Asking for the price\xE2\x80\xA6";
    floater->mQuick.clear();
    floater->mAmount = 0;
    floater->begin(who);
    floater->nameFor(owner_id, is_group, true);

    floater->mAskedAt = LLFrameTimer::getElapsedSeconds();
    sAsking = floater;
    LLMessageSystem* msg = gMessageSystem;
    msg->setHandlerFuncFast(_PREHASH_PayPriceReply, processPayPriceReply, reinterpret_cast<void**>(floater));
    msg->newMessageFast(_PREHASH_RequestPayPrice);
    msg->nextBlockFast(_PREHASH_ObjectData);
    msg->addUUIDFast(_PREHASH_ObjectID, object->getID());
    msg->sendReliable(object->getRegion()->getHost());
}

// static
void LLFloaterPay::payDirectly(money_callback callback, const LLUUID& target_id, bool is_group)
{
    LLFloaterPay* floater = LLFloaterReg::showTypedInstance<LLFloaterPay>("pay_resident", LLSD(target_id));
    if (!floater)
        return;

    floater->mCallback = callback;
    floater->mObjectSelection = nullptr;
    floater->mTargetIsGroup = is_group;

    Who who;
    who.kind = is_group ? Kind::Group : Kind::Person;
    who.id = target_id;
    who.name = who.payee = is_group ? "This group" : "Loading\xE2\x80\xA6";
    floater->mMemo = true;
    floater->mFree = true;
    floater->mReady = true;
    floater->mQuick = {20, 50, 100, 250, 1000};
    floater->mAmount = 0;
    floater->begin(who);
    floater->nameFor(target_id, is_group, false);
}

bool LLFloaterPay::send(S32 amount)
{
    if (!mCallback || amount <= 0) return false;
    if (mWho.kind == Kind::Thing)
    {
        LLViewerObject* dest_object = gObjectList.findObject(mTargetUUID);
        LLViewerRegion* region = dest_object ? dest_object->getRegion() : nullptr;
        if (!region || mObjectSelection.isNull())
        {
            LLNotificationsUtil::add("PayObjectFailed");
            return false;
        }
        // Find the name of the root object
        LLSelectNode* node = mObjectSelection->getFirstRootNode();
        const std::string object_name = node ? node->mName : std::string();
        mCallback(mTargetUUID, region, amount, false, dest_object->isAvatar() ? TRANS_GIFT : TRANS_PAY_OBJECT, object_name);

        // request the object owner in order to check if the owner needs to be unmuted
        LLMessageSystem* msg = gMessageSystem;
        msg->newMessageFast(_PREHASH_RequestObjectPropertiesFamily);
        msg->nextBlockFast(_PREHASH_AgentData);
        msg->addUUIDFast(_PREHASH_AgentID, gAgent.getID());
        msg->addUUIDFast(_PREHASH_SessionID, gAgent.getSessionID());
        msg->nextBlockFast(_PREHASH_ObjectData);
        msg->addU32Fast(_PREHASH_RequestFlags, OBJECT_PAY_REQUEST);
        msg->addUUIDFast(_PREHASH_ObjectID, mTargetUUID);
        msg->sendReliable(region->getHost());
        return true;
    }
    if (!gAgent.getRegion()) return false;
    // just transfer the L$
    const std::string words = message();
    mCallback(mTargetUUID, gAgent.getRegion(), amount, mTargetIsGroup, TRANS_GIFT, words.empty() ? LLStringUtil::null : words);
    // check if the payee needs to be unmuted
    LLMuteList::getInstance()->autoRemove(mTargetUUID, LLMuteList::AR_MONEY);
    return true;
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// Namespace LLFloaterPayUtil
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void LLFloaterPayUtil::registerFloater()
{
    LLFloaterReg::add("pay_resident", "floater_aelo_pay.xml",
        &LLFloaterReg::build<LLFloaterPay>);
    LLFloaterReg::add("pay_object", "floater_aelo_pay.xml",
        &LLFloaterReg::build<LLFloaterPay>);
}

void LLFloaterPayUtil::payViaObject(money_callback callback,
                                    LLSafeHandle<LLObjectSelection> selection)
{
    LLFloaterPay::payViaObject(callback, selection);
}

void LLFloaterPayUtil::payDirectly(money_callback callback,
                                   const LLUUID& target_id,
                                   bool is_group)
{
    LLFloaterPay::payDirectly(callback, target_id, is_group);
}
