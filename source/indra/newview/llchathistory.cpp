/**
 * @file llchathistory.cpp
 * @brief LLTextEditor base class
 *
 * $LicenseInfo:firstyear=2001&license=viewerlgpl$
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
#include "llrender2dutils.h"

#include "llchathistory.h"
#include "llaelolinktext.h"
#include "llaelochatmedia.h"
#include "llaelochattext.h"
#include "lliconctrl.h"
#include "llaelohudpack.h"
#include "llaeloframepolicy.h"
#include "llchatentry.h"
#include "llaelophotostudio.h"
#include "llaurexachatfont.h"
#include "llaurexaconversation.h"
#include "llrptopbar.h"
#include "llaurexashop.h"
#include "llaeloshopbot.h"
#include "rpsocial.h"
#include "llaeloavatarportrait.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llaurexaglass.h"
#include "llaurexaoverhead.h"
#include "llaurexasocial.h"
#include "llaurexathemepalette.h"
#include "llcallingcard.h"

#include <boost/signals2.hpp>
#include <mutex>
#include <optional>
#include <list>
#include <map>
#include <set>

#include "llavatarnamecache.h"
#include "llinstantmessage.h"

#include "llimview.h"
#include "llcommandhandler.h"
#include "llpanel.h"
#include "lluictrlfactory.h"
#include "llscrollcontainer.h"
#include "llagent.h"
#include "llagentdata.h"
#include "llavataractions.h"
#include "llavatariconctrl.h"
#include "llcallingcard.h" //for LLAvatarTracker
#include "llgroupactions.h"
#include "llgroupmgr.h"
#include "llspeakers.h" //for LLIMSpeakerMgr
#include "lltrans.h"
#include "llfloaterreg.h"
#include "llfloaterimsessiontab.h"
#include "llcallbacklist.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "llmediactrl.h"
#include "lllocalcliprect.h"
#include "llpluginclassmedia.h"
#include "llfloaterreporter.h"
#include "llfloatersidepanelcontainer.h"
#include "llmutelist.h"
#include "llstylemap.h"
#include "llslurl.h"
#include "lllayoutstack.h"
#include "llnotifications.h"
#include "llnotificationsutil.h"
#include "lltoastnotifypanel.h"
#include "lltooltip.h"
#include "llviewerregion.h"
#include "llviewertexteditor.h"
#include "llworld.h"
#include "lluiconstants.h"
#include "llstring.h"
#include "llurlaction.h"
#include "lluri.h"
#include "llviewercontrol.h"
#include "llviewermenu.h"
#include "llclipboard.h"
#include "llcombobox.h"
#include "llviewerobjectlist.h"
#include "llviewertexture.h"
#include "llimagejpeg.h"
#include "workqueue.h"
#include "tinygltf/stb_image.h"

static LLDefaultChildRegistry::Register<LLChatHistory> r("chat_history");

const static std::string NEW_LINE(rawstr_to_utf8("\n"));

const static std::string SLURL_APP_AGENT = "secondlife:///app/agent/";
const static std::string SLURL_ABOUT = "/about";

// support for secondlife:///app/objectim/{UUID}/ SLapps
class LLObjectIMHandler : public LLCommandHandler
{
public:
    // requests will be throttled from a non-trusted browser
    LLObjectIMHandler() : LLCommandHandler("objectim", UNTRUSTED_THROTTLE) {}

    bool handle(const LLSD& params, const LLSD& query_map, const std::string& grid, LLMediaCtrl* web)
    {
        if (params.size() < 1)
        {
            return false;
        }

        LLUUID object_id;
        if (!object_id.set(params[0], false))
        {
            return false;
        }

        LLSD payload;
        payload["object_id"] = object_id;
        payload["owner_id"] = query_map["owner"];
        payload["name"] = query_map["name"];
        payload["slurl"] = LLWeb::escapeURL(query_map["slurl"]);
        payload["group_owned"] = query_map["groupowned"];
        LLFloaterReg::showInstance("inspect_remote_object", payload);
        return true;
    }
};
LLObjectIMHandler gObjectIMHandler;

class LLChatHistoryHeader: public LLPanel
{
public:
    LLChatHistoryHeader()
    :   LLPanel(),
        mInfoCtrl(NULL),
        mPopupMenuHandleAvatar(),
        mPopupMenuHandleObject(),
        mAvatarID(),
        mSourceType(CHAT_SOURCE_UNKNOWN),
        mFrom(),
        mSessionID(),
        mCreationTime(time_corrected()),
        mMinUserNameWidth(0),
        mUserNameFont(NULL),
        mUserNameTextBox(NULL),
        mTimeBoxTextBox(NULL),
        mNeedsTimeBox(true),
        mAvatarNameCacheConnection()
    {}

    static LLChatHistoryHeader* createInstance(const std::string& file_name)
    {
        LLChatHistoryHeader* pInstance = new LLChatHistoryHeader;
        pInstance->buildFromFile(file_name);
        return pInstance;
    }

    ~LLChatHistoryHeader()
    {
        if (mAvatarNameCacheConnection.connected())
        {
            mAvatarNameCacheConnection.disconnect();
        }
        auto menu = mPopupMenuHandleAvatar.get();
        if (menu)
        {
            menu->die();
            mPopupMenuHandleAvatar.markDead();
        }
        menu = mPopupMenuHandleObject.get();
        if (menu)
        {
            menu->die();
            mPopupMenuHandleObject.markDead();
        }
    }

    bool handleMouseUp(S32 x, S32 y, MASK mask)
    {
        return LLPanel::handleMouseUp(x,y,mask);
    }

    void onObjectIconContextMenuItemClicked(const LLSD& userdata)
    {
        std::string level = userdata.asString();

        if (level == "profile")
        {
            LLFloaterReg::showInstance("inspect_remote_object", mObjectData);
        }
        else if (level == "block")
        {
            LLMuteList::getInstance()->add(LLMute(getAvatarId(), mFrom, LLMute::OBJECT));

            LLFloaterSidePanelContainer::showPanel("people", "panel_people",
                LLSD().with("people_panel_tab_name", "blocked_panel").with("blocked_to_select", getAvatarId()));
        }
        else if (level == "report_abuse")
        {
            std::string time_string;
            if (mTime > 0) // have frame time
            {
                time_t current_time = time_corrected();
                time_t message_time = (time_t)(current_time - LLFrameTimer::getElapsedSeconds() + mTime);

                // Report abuse shouldn't use AM/PM, use 24-hour time
                time_string = "[" + LLTrans::getString("TimeMonth") + "]/["
                    + LLTrans::getString("TimeDay") + "]/["
                    + LLTrans::getString("TimeYear") + "] ["
                    + LLTrans::getString("TimeHour") + "]:["
                    + LLTrans::getString("TimeMin") + "]";

                LLSD substitution;

                substitution["datetime"] = (S32)message_time;
                LLStringUtil::format(time_string, substitution);
            }
            else
            {
                // From history. This might be empty or not full.
                // See LLChatLogParser::parse
                time_string = getChild<LLTextBox>("time_box")->getValue().asString();

                // Just add current date if not full.
                // Should be fine since both times are supposed to be SLT.
                if (!time_string.empty() && time_string.size() < 7)
                {
                    time_string = "[" + LLTrans::getString("TimeMonth") + "]/["
                        + LLTrans::getString("TimeDay") + "]/["
                        + LLTrans::getString("TimeYear") + "] " + time_string;

                    LLSD substitution;
                    // To avoid adding today's date to yesterday's timestamp,
                    // use creation time instead of current time
                    substitution["datetime"] = (S32)mCreationTime;
                    LLStringUtil::format(time_string, substitution);
                }
            }
            LLFloaterReporter::showFromChatObj(getAvatarId(), time_string, mText);
        }
        else if (level == "unblock")
        {
            LLMuteList::getInstance()->remove(LLMute(getAvatarId(), mFrom, LLMute::OBJECT));
        }
        else if (level == "map")
        {
            std::string url = "secondlife://" + mObjectData["slurl"].asString();
            LLUrlAction::showLocationOnMap(url);
        }
        else if (level == "teleport")
        {
            std::string url = "secondlife://" + mObjectData["slurl"].asString();
            LLUrlAction::teleportToLocation(url);
        }
        else if (level == "obj_zoom_in")
        {
            LLUUID obj_id = mObjectData["object_id"];
            if (obj_id.notNull())
            {
                handle_zoom_to_object(obj_id);
            }
        }
    }

    bool onObjectIconContextMenuItemVisible(const LLSD& userdata)
    {
        std::string level = userdata.asString();
        if (level == "is_blocked")
        {
            return LLMuteList::getInstance()->isMuted(getAvatarId(), mFrom, LLMute::flagTextChat);
        }
        else if (level == "not_blocked")
        {
            return !LLMuteList::getInstance()->isMuted(getAvatarId(), mFrom, LLMute::flagTextChat);
        }
        else if (level == "obj_zoom_in")
        {
            LLUUID obj_id = mObjectData["object_id"];
            if (obj_id.notNull())
            {
                LLViewerObject* object = gObjectList.findObject(obj_id);
                return object && object->isReachable();
            }
            return false;
        }
        return false;
    }

    void banGroupMember(const LLUUID& participant_uuid)
    {
        LLUUID group_uuid = mSessionID;
        LLGroupMgrGroupData* gdatap = LLGroupMgr::getInstance()->getGroupData(group_uuid);
        if (!gdatap)
        {
            // Not a group
            return;
        }

        gdatap->banMemberById(participant_uuid);
    }

    bool canBanInGroup()
    {
        LLUUID group_uuid = mSessionID;
        LLGroupMgrGroupData* gdatap = LLGroupMgr::getInstance()->getGroupData(group_uuid);
        if (!gdatap)
        {
            // Not a group
            return false;
        }

        if (gAgent.hasPowerInGroup(group_uuid, GP_ROLE_REMOVE_MEMBER)
            && gAgent.hasPowerInGroup(group_uuid, GP_GROUP_BAN_ACCESS))
        {
            return true;
        }

        return false;
    }

    bool canBanGroupMember(const LLUUID& participant_uuid)
    {
        LLUUID group_uuid = mSessionID;
        LLGroupMgrGroupData* gdatap = LLGroupMgr::getInstance()->getGroupData(group_uuid);
        if (!gdatap)
        {
            // Not a group
            return false;
        }

        if (gdatap->mPendingBanRequest)
        {
            return false;
        }

        if (gAgentID == getAvatarId())
        {
            //Don't ban self
            return false;
        }

        if (gdatap->isRoleMemberDataComplete())
        {
            if (gdatap->mMembers.size())
            {
                LLGroupMgrGroupData::member_list_t::iterator mi = gdatap->mMembers.find(participant_uuid);
                if (mi != gdatap->mMembers.end())
                {
                    LLGroupMemberData* member_data = (*mi).second;
                    // Is the member an owner?
                    if (member_data && member_data->isInRole(gdatap->mOwnerRole))
                    {
                        return false;
                    }

                    if (gAgent.hasPowerInGroup(group_uuid, GP_ROLE_REMOVE_MEMBER)
                        && gAgent.hasPowerInGroup(group_uuid, GP_GROUP_BAN_ACCESS))
                    {
                        return true;
                    }
                }
            }
        }

        LLSpeakerMgr * speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
        if (speaker_mgr)
        {
            LLSpeaker * speakerp = speaker_mgr->findSpeaker(participant_uuid).get();

            if (speakerp
                && gAgent.hasPowerInGroup(group_uuid, GP_ROLE_REMOVE_MEMBER)
                && gAgent.hasPowerInGroup(group_uuid, GP_GROUP_BAN_ACCESS))
            {
                return true;
            }
        }

        return false;
    }

    bool isGroupModerator()
    {
        LLSpeakerMgr * speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
        if (!speaker_mgr)
        {
            LL_WARNS() << "Speaker manager is missing" << LL_ENDL;
            return false;
        }

        // Is session a group call/chat?
        if(gAgent.isInGroup(mSessionID))
        {
            LLSpeaker * speakerp = speaker_mgr->findSpeaker(gAgentID).get();

            // Is agent a moderator?
            return speakerp && speakerp->mIsModerator;
        }

        return false;
    }

    bool canModerate(const std::string& userdata)
    {
        // only group moderators can perform actions related to this "enable callback"
        if (!isGroupModerator() || gAgentID == getAvatarId())
        {
            return false;
        }

        LLSpeakerMgr * speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
        if (!speaker_mgr)
        {
            return false;
        }

        LLSpeaker * speakerp = speaker_mgr->findSpeaker(getAvatarId()).get();
        if (!speakerp)
        {
            return false;
        }

        bool voice_channel = speakerp->isInVoiceChannel();

        if ("can_moderate_voice" == userdata)
        {
            return voice_channel;
        }
        else if ("can_mute" == userdata)
        {
            return voice_channel && (speakerp->mStatus != LLSpeaker::STATUS_MUTED);
        }
        else if ("can_unmute" == userdata)
        {
            return speakerp->mStatus == LLSpeaker::STATUS_MUTED;
        }
        else if ("can_allow_text_chat" == userdata)
        {
            return true;
        }

        return false;
    }

    void onAvatarIconContextMenuItemClicked(const LLSD& userdata)
    {
        std::string level = userdata.asString();

        if (level == "profile")
        {
            LLAvatarActions::showProfile(getAvatarId());
        }
        else if (level == "im")
        {
            LLAvatarActions::startIM(getAvatarId());
        }
        else if (level == "teleport")
        {
            LLAvatarActions::offerTeleport(getAvatarId());
        }
        else if (level == "request_teleport")
        {
            LLAvatarActions::teleportRequest(getAvatarId());
        }
        else if (level == "voice_call")
        {
            LLAvatarActions::startCall(getAvatarId());
        }
        else if (level == "chat_history")
        {
            LLAvatarActions::viewChatHistory(getAvatarId());
        }
        else if (level == "add")
        {
            LLAvatarActions::requestFriendshipDialog(getAvatarId(), mFrom);
        }
        else if (level == "remove")
        {
            LLAvatarActions::removeFriendDialog(getAvatarId());
        }
        else if (level == "invite_to_group")
        {
            LLAvatarActions::inviteToGroup(getAvatarId());
        }
        else if (level == "zoom_in")
        {
            handle_zoom_to_object(getAvatarId());
        }
        else if (level == "map")
        {
            LLAvatarActions::showOnMap(getAvatarId());
        }
        else if (level == "share")
        {
            LLAvatarActions::share(getAvatarId());
        }
        else if (level == "pay")
        {
            LLAvatarActions::pay(getAvatarId());
        }
        else if (level == "report_abuse")
        {
            std::string time_string;
            if (mTime > 0) // have frame time
            {
                time_t current_time = time_corrected();
                time_t message_time = (time_t)(current_time - LLFrameTimer::getElapsedSeconds() + mTime);

                // Report abuse shouldn't use AM/PM, use 24-hour time
                time_string = "[" + LLTrans::getString("TimeMonth") + "]/["
                    + LLTrans::getString("TimeDay") + "]/["
                    + LLTrans::getString("TimeYear") + "] ["
                    + LLTrans::getString("TimeHour") + "]:["
                    + LLTrans::getString("TimeMin") + "]";

                LLSD substitution;

                substitution["datetime"] = (S32)message_time;
                LLStringUtil::format(time_string, substitution);
            }
            else
            {
                // From history. This might be empty or not full.
                // See LLChatLogParser::parse
                time_string = getChild<LLTextBox>("time_box")->getValue().asString();

                // Just add current date if not full.
                // Should be fine since both times are supposed to be SLT.
                if (!time_string.empty() && time_string.size() < 7)
                {
                    time_string = "[" + LLTrans::getString("TimeMonth") + "]/["
                        + LLTrans::getString("TimeDay") + "]/["
                        + LLTrans::getString("TimeYear") + "] " + time_string;

                    LLSD substitution;
                    // To avoid adding today's date to yesterday's timestamp,
                    // use creation time instead of current time
                    substitution["datetime"] = (S32)mCreationTime;
                    LLStringUtil::format(time_string, substitution);
                }
            }
            LLFloaterReporter::showFromChatAv(mAvatarID, mFrom, time_string, mText);
        }
        else if(level == "block_unblock")
        {
            LLAvatarActions::toggleMute(getAvatarId(), LLMute::flagVoiceChat);
        }
        else if(level == "mute_unmute")
        {
            LLAvatarActions::toggleMute(getAvatarId(), LLMute::flagTextChat);
        }
        else if(level == "toggle_allow_text_chat")
        {
            LLIMSpeakerMgr* speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
            speaker_mgr->toggleAllowTextChat(getAvatarId());
        }
        else if(level == "group_mute")
        {
            LLIMSpeakerMgr* speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
            if (speaker_mgr)
            {
                speaker_mgr->moderateVoiceParticipant(getAvatarId(), false);
            }
        }
        else if(level == "group_unmute")
        {
            LLIMSpeakerMgr* speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
            if (speaker_mgr)
            {
                speaker_mgr->moderateVoiceParticipant(getAvatarId(), true);
            }
        }
        else if(level == "ban_member")
        {
            banGroupMember(getAvatarId());
        }
    }

    bool onAvatarIconContextMenuItemChecked(const LLSD& userdata)
    {
        std::string level = userdata.asString();

        if (level == "is_blocked")
        {
            return LLMuteList::getInstance()->isMuted(getAvatarId(), LLMute::flagVoiceChat);
        }
        if (level == "is_muted")
        {
            return LLMuteList::getInstance()->isMuted(getAvatarId(), LLMute::flagTextChat);
        }
        else if (level == "is_allowed_text_chat")
        {
            if (gAgent.isInGroup(mSessionID))
            {
                LLIMSpeakerMgr* speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
                if(speaker_mgr)
                {
                    const LLSpeaker * speakerp = speaker_mgr->findSpeaker(getAvatarId());
                    if (NULL != speakerp)
                    {
                        return !speakerp->mModeratorMutedText;
                    }
                }
            }
            return false;
        }
        return false;
    }

    bool onAvatarIconContextMenuItemEnabled(const LLSD& userdata)
    {
        std::string level = userdata.asString();

        if (level == "can_allow_text_chat" || level == "can_mute" || level == "can_unmute")
        {
            return canModerate(userdata);
        }
        else if (level == "report_abuse")
        {
            return gAgentID != mAvatarID;
        }
        else if (level == "can_ban_member")
        {
            return canBanGroupMember(getAvatarId());
        }
        return false;
    }

    bool onAvatarIconContextMenuItemVisible(const LLSD& userdata)
    {
        std::string level = userdata.asString();

        if (level == "show_mute")
        {
            LLSpeakerMgr * speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
            if (speaker_mgr)
            {
                LLSpeaker * speakerp = speaker_mgr->findSpeaker(getAvatarId()).get();
                if (speakerp)
                {
                    return speakerp->isInVoiceChannel() && speakerp->mStatus != LLSpeaker::STATUS_MUTED;
                }
            }
            return false;
        }
        else if (level == "show_unmute")
        {
            LLSpeakerMgr * speaker_mgr = LLIMModel::getInstance()->getSpeakerManager(mSessionID);
            if (speaker_mgr)
            {
                LLSpeaker * speakerp = speaker_mgr->findSpeaker(getAvatarId()).get();
                if (speakerp)
                {
                    return speakerp->mStatus == LLSpeaker::STATUS_MUTED;
                }
            }
            return false;
        }
        return false;
    }

    bool postBuild()
    {
        setDoubleClickCallback(boost::bind(&LLChatHistoryHeader::showInspector, this));

        setMouseEnterCallback(boost::bind(&LLChatHistoryHeader::showInfoCtrl, this));
        setMouseLeaveCallback(boost::bind(&LLChatHistoryHeader::hideInfoCtrl, this));

        mUserNameTextBox = getChild<LLTextBox>("user_name");
        mTimeBoxTextBox = getChild<LLTextBox>("time_box");

        mInfoCtrl = LLUICtrlFactory::getInstance()->createFromFile<LLUICtrl>("inspector_info_ctrl.xml", this, LLPanel::child_registry_t::instance());
        if (mInfoCtrl)
        {
            mInfoCtrl->setCommitCallback(boost::bind(&LLChatHistoryHeader::onClickInfoCtrl, mInfoCtrl));
            mInfoCtrl->setVisible(false);
        }
        else
        {
            LL_ERRS() << "Failed to create an interface element due to missing or corrupted file inspector_info_ctrl.xml" << LL_ENDL;
        }

        return LLPanel::postBuild();
    }

    bool pointInChild(const std::string& name,S32 x,S32 y)
    {
        LLUICtrl* child = findChild<LLUICtrl>(name);
        if(!child)
            return false;

        LLView* parent = child->getParent();
        if(parent!=this)
        {
            x-=parent->getRect().mLeft;
            y-=parent->getRect().mBottom;
        }

        S32 local_x = x - child->getRect().mLeft ;
        S32 local_y = y - child->getRect().mBottom ;
        return  child->pointInView(local_x, local_y);
    }

    bool handleRightMouseDown(S32 x, S32 y, MASK mask)
    {
        if(pointInChild("avatar_icon",x,y) || pointInChild("user_name",x,y))
        {
            showContextMenu(x,y);
            return true;
        }

        return LLPanel::handleRightMouseDown(x,y,mask);
    }

    void showInspector()
    {
        if (mAvatarID.isNull() && CHAT_SOURCE_SYSTEM != mSourceType && CHAT_SOURCE_REGION != mSourceType) return;

        if (mSourceType == CHAT_SOURCE_OBJECT)
        {
            LLFloaterReg::showInstance("inspect_remote_object", mObjectData);
        }
        else if (mSourceType == CHAT_SOURCE_AGENT)
        {
            LLFloaterReg::showInstance("inspect_avatar", LLSD().with("avatar_id", mAvatarID));
        }
        //if chat source is system, you may add "else" here to define behaviour.
    }

    static void onClickInfoCtrl(LLUICtrl* info_ctrl)
    {
        if (!info_ctrl) return;

        LLChatHistoryHeader* header = dynamic_cast<LLChatHistoryHeader*>(info_ctrl->getParent());
        if (!header) return;

        header->showInspector();
    }


    const LLUUID&       getAvatarId () const { return mAvatarID;}

    void setup(const LLChat& chat, const LLStyle::Params& style_params, const LLSD& args)
    {
        mAvatarID = chat.mFromID;
        mSessionID = chat.mSessionID;
        mSourceType = chat.mSourceType;

        // To be able to report a message, we need a copy of it's text
        // and it's easier to store text directly than trying to get
        // it from a lltextsegment or chat's mEditor
        mText = chat.mText;
        mTime = chat.mTime;

        //*TODO overly defensive thing, source type should be maintained out there
        if((chat.mFromID.isNull() && chat.mFromName.empty()) || (chat.mFromName == SYSTEM_FROM && chat.mFromID.isNull()))
        {
            mSourceType = CHAT_SOURCE_SYSTEM;
        }

        mUserNameFont = style_params.font();
        if (!mUserNameTextBox)
        {
            mUserNameTextBox = getChild<LLTextBox>("user_name");
            mTimeBoxTextBox = getChild<LLTextBox>("time_box");
        }
        LLTextBox* user_name = mUserNameTextBox;
        user_name->setReadOnlyColor(style_params.readonly_color());
        user_name->setColor(style_params.color());

        if (mSourceType == CHAT_SOURCE_TELEPORT
            && chat.mChatStyle == CHAT_STYLE_TELEPORT_SEP)
        {
            mFrom = chat.mFromName;
            mNeedsTimeBox = false;
            user_name->setValue(mFrom);
            updateMinUserNameWidth();
            LLUIColor sep_color = LLUIColorTable::instance().getColor("ChatTeleportSeparatorColor");
            setTransparentColor(sep_color);
            mTimeBoxTextBox->setVisible(false);
        }
        else if (chat.mFromName.empty()
                 || mSourceType == CHAT_SOURCE_SYSTEM)
        {
            mFrom = LLTrans::getString("SECOND_LIFE");
            if(!chat.mFromName.empty() && (mFrom != chat.mFromName))
            {
                mFrom += " (" + chat.mFromName + ")";
            }
            user_name->setValue(mFrom);
            updateMinUserNameWidth();
        }
        else if (mSourceType == CHAT_SOURCE_AGENT
                 && !mAvatarID.isNull()
                 && chat.mChatStyle != CHAT_STYLE_HISTORY)
        {
            // ...from a normal user, lookup the name and fill in later.
            // *NOTE: Do not do this for chat history logs, otherwise the viewer
            // will flood the People API with lookup requests on startup

            // Start with blank so sample data from XUI XML doesn't
            // flash on the screen
            user_name->setValue( LLSD() );
            fetchAvatarName();
        }
        else if (chat.mChatStyle == CHAT_STYLE_HISTORY ||
                 mSourceType == CHAT_SOURCE_AGENT)
        {
            //if it's an avatar name with a username add formatting
            auto username_start = chat.mFromName.rfind(" (");
            auto username_end = chat.mFromName.rfind(')');

            if (username_start != std::string::npos &&
                username_end == (chat.mFromName.length() - 1))
            {
                mFrom = chat.mFromName.substr(0, username_start);
                user_name->setValue(mFrom);

                if (gSavedSettings.getBOOL("NameTagShowUsernames"))
                {
                    std::string username = chat.mFromName.substr(username_start + 2);
                    username = username.substr(0, username.length() - 1);
                    LLStyle::Params style_params_name;
                    LLUIColor userNameColor = LLUIColorTable::instance().getColor("EmphasisColor");
                    style_params_name.color(userNameColor);
                    style_params_name.font.name("SansSerifSmall");
                    style_params_name.font.style("NORMAL");
                    style_params_name.readonly_color(userNameColor);
                    user_name->appendText("  - " + username, false, style_params_name);
                }
                appendBotTag(user_name);
            }
            else
            {
                mFrom = chat.mFromName;
                user_name->setValue(mFrom);
                appendBotTag(user_name);
                updateMinUserNameWidth();
            }
        }
        else
        {
            // ...from an object, just use name as given
            mFrom = chat.mFromName;
            user_name->setValue(mFrom);
            updateMinUserNameWidth();
        }


        setTimeField(chat);

        // Set up the icon.
        LLAvatarIconCtrl* icon = getChild<LLAvatarIconCtrl>("avatar_icon");

        if(mSourceType != CHAT_SOURCE_AGENT ||  mAvatarID.isNull())
            icon->setDrawTooltip(false);

        switch (mSourceType)
        {
            case CHAT_SOURCE_AGENT:
                icon->setValue(chat.mFromID);
                break;
            case CHAT_SOURCE_OBJECT:
                icon->setValue(LLSD("OBJECT_Icon"));
                break;
            case CHAT_SOURCE_SYSTEM:
            case CHAT_SOURCE_REGION:
                icon->setValue(LLSD("System_Notification"));
                break;
            case CHAT_SOURCE_TELEPORT:
                icon->setValue(LLSD("Command_Destinations_Icon"));
                break;
            case CHAT_SOURCE_UNKNOWN:
                icon->setValue(LLSD("Unknown_Icon"));
        }

        // In case the message came from an object, save the object info
        // to be able properly show its profile.
        if ( chat.mSourceType == CHAT_SOURCE_OBJECT)
        {
            std::string slurl = args["slurl"].asString();
            if (slurl.empty() && LLWorld::instanceExists())
            {
                LLViewerRegion *region = LLWorld::getInstance()->getRegionFromPosAgent(chat.mPosAgent);
                if(region)
                {
                    LLSLURL region_slurl(region->getName(), chat.mPosAgent);
                    slurl = region_slurl.getLocationString();
                }
            }

            LLSD payload;
            payload["object_id"]    = chat.mFromID;
            payload["name"]         = chat.mFromName;
            payload["owner_id"]     = chat.mOwnerID;
            payload["slurl"]        = LLWeb::escapeURL(slurl);

            mObjectData = payload;
        }
    }

    /*virtual*/ void draw()
    {
        LLTextBox* user_name = mUserNameTextBox; //getChild<LLTextBox>("user_name");
        LLTextBox* time_box = mTimeBoxTextBox; //getChild<LLTextBox>("time_box");

        LLRect user_name_rect = user_name->getRect();
        const auto badges = accountBadges(user_name_rect.getWidth() + mAccountBadgeSpace);
        if (mAccountBadgeSpace != badges.space())
        {
            user_name_rect.mRight += mAccountBadgeSpace-badges.space();
            user_name->setShape(user_name_rect);
            mAccountBadgeSpace = badges.space();
        }
        S32 user_name_width = user_name_rect.getWidth();
        S32 time_box_width = time_box->getRect().getWidth();

        const bool orbit = RPTopBar::enabled();
        if (orbit && time_box->getVisible())
        {
            time_box->setVisible(false);
            user_name_rect.mRight += time_box_width;
            user_name->setShape(user_name_rect);
        }
        else if (!orbit && mNeedsTimeBox && !time_box->getVisible() && user_name_width > mMinUserNameWidth)
        {
            user_name_rect.mRight -= time_box_width;
            user_name->reshape(user_name_rect.getWidth(), user_name_rect.getHeight());
            user_name->setRect(user_name_rect);

            time_box->setVisible(true);
        }

        if (mInfoCtrl && mInfoCtrl->getVisible()) showInfoCtrl();
        LLPanel::draw();
        if (badges)
        {
            const LLRect& name = user_name->getRect();
            RPSocial::drawBadges(badges, name.mLeft + llmin(name.getWidth(), user_name->getTextPixelWidth() + user_name->getHPad()),
                name.getCenterY(), getDrawContext().mAlpha);
        }
    }

    // The sender's badges, where the name and they have this much room together.
    RPSocial::BadgeRow accountBadges(S32 room)
    {
        RPSocial::BadgeRow badges;
        if (mSourceType == CHAT_SOURCE_AGENT) badges = RPSocial::nameBadges(mAvatarID, RPSocial::BadgePlacement::Chat);
        badges.beside(room, mUserNameTextBox->getTextPixelWidth() + mUserNameTextBox->getHPad());
        return badges;
    }

    // Gives the name and the badges this room. Says how far the badges reach.
    S32 placeName(LLRect room)
    {
        mAccountBadgeSpace = accountBadges(room.getWidth()).space();
        room.mRight -= mAccountBadgeSpace;
        mUserNameTextBox->setShape(room);
        return mAccountBadgeSpace;
    }

    void updateMinUserNameWidth()
    {
        if (mUserNameFont)
        {
            LLTextBox* user_name = getChild<LLTextBox>("user_name");
            const LLWString& text = user_name->getWText();
            mMinUserNameWidth = mUserNameFont->getWidth(text.c_str()) + PADDING;
        }
    }

    // The Aelo Shop's account is automated (a Scripted Agent). Say so next
    // to its name so no one takes it for a person.
    void appendBotTag(LLTextBox* user_name)
    {
        if (mSourceType != CHAT_SOURCE_AGENT || !AeloShopBot::is(mAvatarID)) return;
        LLStyle::Params tag;
        const LLUIColor ink = LLUIColorTable::instance().getColor("EmphasisColor");
        tag.color(ink);
        tag.readonly_color(ink);
        tag.font.name("SansSerifSmall");
        tag.font.style("BOLD");
        user_name->appendText("  \xC2\xB7 Bot", false, tag);
    }

protected:
    static const S32 PADDING = 20;

    void showContextMenu(S32 x,S32 y)
    {
        if(mSourceType == CHAT_SOURCE_SYSTEM)
            showSystemContextMenu(x,y);
        if(mAvatarID.notNull() && mSourceType == CHAT_SOURCE_AGENT)
            showAvatarContextMenu(x,y);
        if(mAvatarID.notNull() && mSourceType == CHAT_SOURCE_OBJECT)
            showObjectContextMenu(x,y);
    }

    void showSystemContextMenu(S32 x,S32 y)
    {
    }

    void showObjectContextMenu(S32 x,S32 y)
    {
        LLMenuGL* menu = (LLMenuGL*)mPopupMenuHandleObject.get();
        if (!menu)
        {
            LLUICtrl::CommitCallbackRegistry::ScopedRegistrar registrar;
            LLUICtrl::EnableCallbackRegistry::ScopedRegistrar registrar_enable;
            registrar.add("ObjectIcon.Action", boost::bind(&LLChatHistoryHeader::onObjectIconContextMenuItemClicked, this, _2));
            registrar_enable.add("ObjectIcon.Visible", boost::bind(&LLChatHistoryHeader::onObjectIconContextMenuItemVisible, this, _2));

            menu = LLUICtrlFactory::getInstance()->createFromFile<LLMenuGL>("menu_object_icon.xml", gMenuHolder, LLViewerMenuHolderGL::child_registry_t::instance());
            if (menu)
            {
                mPopupMenuHandleObject = menu->getHandle();
                menu->updateParent(LLMenuGL::sMenuContainer);
                LLMenuGL::showPopup(this, menu, x, y);
            }
            else
            {
                LL_WARNS() << " Failed to create menu_object_icon.xml" << LL_ENDL;
            }
        }
        else
        {
            LLMenuGL::showPopup(this, menu, x, y);
        }
    }

    void showAvatarContextMenu(S32 x,S32 y)
    {
        LLMenuGL* menu = (LLMenuGL*)mPopupMenuHandleAvatar.get();
        if (!menu)
        {
            LLUICtrl::CommitCallbackRegistry::ScopedRegistrar registrar;
            LLUICtrl::EnableCallbackRegistry::ScopedRegistrar registrar_enable;
            registrar.add("AvatarIcon.Action", boost::bind(&LLChatHistoryHeader::onAvatarIconContextMenuItemClicked, this, _2));
            registrar_enable.add("AvatarIcon.Check", boost::bind(&LLChatHistoryHeader::onAvatarIconContextMenuItemChecked, this, _2));
            registrar_enable.add("AvatarIcon.Enable", boost::bind(&LLChatHistoryHeader::onAvatarIconContextMenuItemEnabled, this, _2));
            registrar_enable.add("AvatarIcon.Visible", boost::bind(&LLChatHistoryHeader::onAvatarIconContextMenuItemVisible, this, _2));

            menu = LLUICtrlFactory::getInstance()->createFromFile<LLMenuGL>("menu_avatar_icon.xml", gMenuHolder, LLViewerMenuHolderGL::child_registry_t::instance());
            if (menu)
            {
                mPopupMenuHandleAvatar = menu->getHandle();
            }
            else
            {
                LL_WARNS() << " Failed to create menu_avatar_icon.xml" << LL_ENDL;
            }
        }

        if(menu)
        {
            bool is_friend = LLAvatarActions::isFriend(mAvatarID);
            bool is_group_session = gAgent.isInGroup(mSessionID);

            menu->setItemEnabled("Add Friend", !is_friend);
            menu->setItemEnabled("Remove Friend", is_friend);
            menu->setItemVisible("Moderator Options Separator", is_group_session && isGroupModerator());
            menu->setItemVisible("Moderator Options", is_group_session && isGroupModerator());
            menu->setItemVisible("Group Ban Separator", is_group_session && canBanInGroup());
            menu->setItemVisible("BanMember", is_group_session && canBanInGroup());

            if(gAgentID == mAvatarID)
            {
                menu->setItemEnabled("Add Friend", false);
                menu->setItemEnabled("Send IM", false);
                menu->setItemEnabled("Remove Friend", false);
                menu->setItemEnabled("Offer Teleport",false);
                menu->setItemEnabled("Request Teleport",false);
                menu->setItemEnabled("Voice Call", false);
                menu->setItemEnabled("Chat History", false);
                menu->setItemEnabled("Invite Group", false);
                menu->setItemEnabled("Zoom In", true);
                menu->setItemEnabled("Share", false);
                menu->setItemEnabled("Pay", false);
                menu->setItemEnabled("Block Unblock", false);
                menu->setItemEnabled("Mute Text", false);
            }
            else
            {
                LLUUID currentSessionID = LLIMMgr::computeSessionID(IM_NOTHING_SPECIAL, mAvatarID);
                if (mSessionID == currentSessionID)
            {
                menu->setItemVisible("Send IM", false);
            }
                menu->setItemEnabled("Offer Teleport", LLAvatarActions::canOfferTeleport(mAvatarID));
                menu->setItemEnabled("Request Teleport", LLAvatarActions::canOfferTeleport(mAvatarID));
                menu->setItemEnabled("Voice Call", LLAvatarActions::canCall());

                // We should only show 'Zoom in' item in a nearby chat
                bool should_show_zoom = !LLIMModel::getInstance()->findIMSession(currentSessionID);
                menu->setItemVisible("Zoom In", should_show_zoom && gObjectList.findObject(mAvatarID));
                menu->setItemEnabled("Block Unblock", LLAvatarActions::canBlock(mAvatarID));
                menu->setItemEnabled("Mute Text", LLAvatarActions::canBlock(mAvatarID));
                menu->setItemEnabled("Chat History", LLLogChat::isTranscriptExist(mAvatarID));
            }

            menu->setItemEnabled("Map", (LLAvatarTracker::instance().isBuddyOnline(mAvatarID) && is_agent_mappable(mAvatarID)) || gAgent.isGodlike() );
            menu->buildDrawLabels();
            menu->updateParent(LLMenuGL::sMenuContainer);
            LLMenuGL::showPopup(this, menu, x, y);
        }
    }

    void showInfoCtrl()
    {
        const bool isVisible = !mAvatarID.isNull() && !mFrom.empty() && CHAT_SOURCE_SYSTEM != mSourceType && CHAT_SOURCE_REGION != mSourceType;
        if (isVisible)
        {
            const LLRect sticky_rect = mUserNameTextBox->getRect();
            S32 icon_x = llmin(sticky_rect.mLeft + mUserNameTextBox->getTextBoundingRect().getWidth() + 7, sticky_rect.mRight - 3)+mAccountBadgeSpace;
            mInfoCtrl->setOrigin(icon_x, sticky_rect.getCenterY() - mInfoCtrl->getRect().getHeight() / 2 ) ;
        }
        mInfoCtrl->setVisible(isVisible);
    }

    void hideInfoCtrl()
    {
        mInfoCtrl->setVisible(false);
    }

private:
    void setTimeField(const LLChat& chat)
    {
        LLTextBox* time_box = getChild<LLTextBox>("time_box");

        LLRect rect_before = time_box->getRect();

        time_box->setValue(chat.mTimeStr);

        // set necessary textbox width to fit all text
        time_box->reshapeToFitText();
        LLRect rect_after = time_box->getRect();

        // move rect to the left to correct position...
        S32 delta_pos_x = rect_before.getWidth() - rect_after.getWidth();
        S32 delta_pos_y = rect_before.getHeight() - rect_after.getHeight();
        time_box->translate(delta_pos_x, delta_pos_y);

        //... & change width of the name control
        LLView* user_name = getChild<LLView>("user_name");
        const LLRect& user_rect = user_name->getRect();
        user_name->reshape(user_rect.getWidth() + delta_pos_x, user_rect.getHeight());
    }

    void fetchAvatarName()
    {
        if (mAvatarID.notNull())
        {
            if (mAvatarNameCacheConnection.connected())
            {
                mAvatarNameCacheConnection.disconnect();
            }
            mAvatarNameCacheConnection = LLAvatarNameCache::get(mAvatarID,
                boost::bind(&LLChatHistoryHeader::onAvatarNameCache, this, _1, _2));
        }
    }

    void onAvatarNameCache(const LLUUID& agent_id, const LLAvatarName& av_name)
    {
        mAvatarNameCacheConnection.disconnect();

        mFrom = av_name.getDisplayName();

        LLTextBox* user_name = getChild<LLTextBox>("user_name");
        user_name->setValue( LLSD(av_name.getDisplayName() ) );
        user_name->setToolTip( av_name.getUserName() );

        if (gSavedSettings.getBOOL("NameTagShowUsernames") &&
            av_name.useDisplayNames() &&
            !av_name.isDisplayNameDefault())
        {
            LLStyle::Params style_params_name;
            LLUIColor userNameColor = LLUIColorTable::instance().getColor("EmphasisColor");
            style_params_name.color(userNameColor);
            style_params_name.font.name("SansSerifSmall");
            style_params_name.font.style("NORMAL");
            style_params_name.readonly_color(userNameColor);
            user_name->appendText("  - " + av_name.getUserName(), false, style_params_name);
        }
        appendBotTag(user_name);
        setToolTip( av_name.getUserName() );
        // name might have changed, update width
        updateMinUserNameWidth();
    }

protected:
    LLHandle<LLView>    mPopupMenuHandleAvatar;
    LLHandle<LLView>    mPopupMenuHandleObject;

    LLUICtrl*           mInfoCtrl;

    LLUUID              mAvatarID;
    LLSD                mObjectData;
    EChatSourceType     mSourceType;
    std::string         mFrom;
    LLUUID              mSessionID;
    std::string         mText;
    F64                 mTime; // IM's frame time
    time_t              mCreationTime; // Views's time

    S32                 mMinUserNameWidth;
    const LLFontGL*     mUserNameFont;
    LLTextBox*          mUserNameTextBox;
    S32                 mAccountBadgeSpace = 0;
    LLTextBox*          mTimeBoxTextBox;

    bool                mNeedsTimeBox;

private:
    boost::signals2::connection mAvatarNameCacheConnection;
};

LLChatHistory::LLChatHistory(const LLChatHistory::Params& p)
:   LLUICtrl(p),
    mMessageHeaderFilename(p.message_header),
    mMessageSeparatorFilename(p.message_separator),
    mLeftTextPad(p.left_text_pad),
    mRightTextPad(p.right_text_pad),
    mLeftWidgetPad(p.left_widget_pad),
    mRightWidgetPad(p.right_widget_pad),
    mTopSeparatorPad(p.top_separator_pad),
    mBottomSeparatorPad(p.bottom_separator_pad),
    mTopHeaderPad(p.top_header_pad),
    mBottomHeaderPad(p.bottom_header_pad),
    mIsLastMessageFromLog(false),
    mNotifyAboutUnreadMsg(p.notify_unread_msg)
{
    LLTextEditor::Params editor_params(p);
    editor_params.rect = getLocalRect();
    editor_params.follows.flags = FOLLOWS_ALL;
    editor_params.enabled = false; // read only
    editor_params.show_context_menu = "true";
    editor_params.trusted_content = false;
    editor_params.text_valign = LLFontGL::VAlign::VCENTER;
    editor_params.use_color = true;
    mEditor = LLUICtrlFactory::create<LLTextEditor>(editor_params, this);
    mEditor->setIsFriendCallback(LLAvatarActions::isFriend);
    mEditor->setIsObjectBlockedCallback(boost::bind(&LLMuteList::isMuted, LLMuteList::getInstance(), _1, _2, 0));
    mEditor->setIsObjectReachableCallback([](const LLUUID& obj_id)
        {
            LLViewerObject* object = gObjectList.findObject(obj_id);
            return object && object->isReachable();
        });
}

LLSD LLChatHistory::getValue() const
{
    return LLSD(mEditor->getText());
}

LLChatHistory::~LLChatHistory()
{
    this->clear();
}

void LLChatHistory::initFromParams(const LLChatHistory::Params& p)
{
    static LLUICachedControl<S32> scrollbar_size ("UIScrollbarSize", 0);

    LLRect stack_rect = getLocalRect();
    stack_rect.mRight -= scrollbar_size;
    LLLayoutStack::Params layout_p;
    layout_p.rect = stack_rect;
    layout_p.follows.flags = FOLLOWS_ALL;
    layout_p.orientation = LLLayoutStack::VERTICAL;
    layout_p.mouse_opaque = false;

    LLLayoutStack* stackp = LLUICtrlFactory::create<LLLayoutStack>(layout_p, this);

    const S32 NEW_TEXT_NOTICE_HEIGHT = 20;

    LLLayoutPanel::Params panel_p;
    panel_p.name = "spacer";
    panel_p.background_visible = false;
    panel_p.has_border = false;
    panel_p.mouse_opaque = false;
    panel_p.min_dim = 30;
    panel_p.auto_resize = true;
    panel_p.user_resize = false;

    stackp->addPanel(LLUICtrlFactory::create<LLLayoutPanel>(panel_p), LLLayoutStack::ANIMATE);

    panel_p.name = "new_text_notice_holder";
    LLRect new_text_notice_rect = getLocalRect();
    new_text_notice_rect.mTop = new_text_notice_rect.mBottom + NEW_TEXT_NOTICE_HEIGHT;
    panel_p.rect = new_text_notice_rect;
    panel_p.background_opaque = true;
    panel_p.background_visible = true;
    panel_p.visible = false;
    panel_p.min_dim = 0;
    panel_p.auto_resize = false;
    panel_p.user_resize = false;
    mMoreChatPanel = LLUICtrlFactory::create<LLLayoutPanel>(panel_p);

    LLTextBox::Params text_p(p.more_chat_text);
    text_p.rect = mMoreChatPanel->getLocalRect();
    text_p.follows.flags = FOLLOWS_ALL;
    text_p.name = "more_chat_text";
    mMoreChatText = LLUICtrlFactory::create<LLTextBox>(text_p, mMoreChatPanel);
    mMoreChatText->setClickedCallback(boost::bind(&LLChatHistory::onClickMoreText, this));

    stackp->addPanel(mMoreChatPanel, LLLayoutStack::ANIMATE);
}


/*void LLChatHistory::updateTextRect()
{
    static LLUICachedControl<S32> texteditor_border ("UITextEditorBorder", 0);

    LLRect old_text_rect = mVisibleTextRect;
    mVisibleTextRect = mScroller->getContentWindowRect();
    mVisibleTextRect.stretch(-texteditor_border);
    mVisibleTextRect.mLeft += mLeftTextPad;
    mVisibleTextRect.mRight -= mRightTextPad;
    if (mVisibleTextRect != old_text_rect)
    {
        needsReflow();
    }
}*/

LLView* LLChatHistory::getSeparator()
{
    LLPanel* separator = LLUICtrlFactory::getInstance()->createFromFile<LLPanel>(mMessageSeparatorFilename, NULL, LLPanel::child_registry_t::instance());
    return separator;
}

LLView* LLChatHistory::getHeader(const LLChat& chat,const LLStyle::Params& style_params, const LLSD& args)
{
    LLChatHistoryHeader* header = LLChatHistoryHeader::createInstance(mMessageHeaderFilename);
    if (header)
        header->setup(chat, style_params, args);
    return header;
}

void LLChatHistory::onClickMoreText()
{
    mEditor->endOfDoc();
}

void LLChatHistory::clear()
{
    mLastFromName.clear();
    mPreviousBubble = LLHandle<LLView>();

    // Inline views die on the mortician pass. Detach this transcript's current
    // views now so a synchronous replay cannot draw old and replacement panels together.
    const LLView* document_view = mEditor->getDocumentView();
    const LLView::child_list_t document_children = *document_view->getChildList();
    for (LLView* child : document_children)
    {
        mEditor->removeDocumentChild(child);
    }

    mEditor->clear();
    mLastFromID = LLUUID::null;
}

static LLTrace::BlockTimerStatHandle FTM_APPEND_MESSAGE("Append Chat Message");

namespace {
bool chatMediaSenderAllowed(const LLUUID& sender)
{
    return sender.notNull() && !LLMuteList::getInstance()->isMuted(sender) &&
        (!gSavedSettings.getBOOL("AeloChatMediaFriendsOnly") || sender == gAgent.getID() ||
         LLAvatarTracker::instance().isBuddy(sender));
}

bool chatGifAudienceAllows(const LLUUID& sender, const LLUUID& session)
{
    static LLCachedControl<std::string> audience(gSavedSettings, "AeloChatGifsFrom", "everyone");
    if (audience() != "friends_groups") return true;
    return sender == gAgent.getID() || LLAvatarTracker::instance().isBuddy(sender) ||
        (session.notNull() && gAgent.isInGroup(session));
}

class AeloChatMediaPlayer final : public LLFloater
{
public:
    explicit AeloChatMediaPlayer(const LLSD& key) : LLFloater(key) {}

    void load(const std::string& url)
    {
        stop();
        auto* browser = getChild<LLMediaCtrl>("chat_player_browser");
        browser->setVisible(true);
        browser->setTrustedContent(false);
        browser->setFrequentUpdates(true);
        browser->navigateTo(url, "text/html");
    }

    void adopt(LLMediaCtrl* browser)
    {
        stop();
        auto* placeholder = getChild<LLMediaCtrl>("chat_player_browser");
        placeholder->setVisible(false);
        mAdopted = browser;
        addChild(mAdopted);
        mAdopted->setShape(placeholder->getRect());
        mAdopted->setFollowsAll();
    }

    void stop()
    {
        getChild<LLMediaCtrl>("chat_player_browser")->unloadMediaSource();
        if (mAdopted)
        {
            mAdopted->unloadMediaSource();
            mAdopted->die();
            mAdopted = nullptr;
        }
    }

    void onClose(bool app_quitting) override
    {
        stop();
        LLFloater::onClose(app_quitting);
    }

    bool handleKeyHere(KEY key, MASK mask) override
    {
        if (key == KEY_ESCAPE && mask == MASK_NONE)
        {
            closeFloater();
            return true;
        }
        return LLFloater::handleKeyHere(key, mask);
    }

private:
    LLMediaCtrl* mAdopted = nullptr;
};

class AeloChatGifPicker final : public LLFloater, public LLViewerMediaObserver
{
public:
    explicit AeloChatGifPicker(const LLSD& key) : LLFloater(key) {}

    bool postBuild() override
    {
        mBrowser = getChild<LLMediaCtrl>("gif_browser");
        mBrowser->setTrustedContent(false);
        mBrowser->setFrequentUpdates(true);
        mBrowser->addObserver(this);
        return LLFloater::postBuild();
    }

    ~AeloChatGifPicker() override
    {
        if (mBrowser) mBrowser->remObserver(this);
    }

    // The page is loaded once and kept. Later opens only change the part after
    // '#', which the page reads without reloading, so the picker shows at once.
    void warm(const std::string& origin)
    {
        if (!mLoaded.empty() || !AeloChatMedia::approvedOrigin(origin)) return;
        mOrigin = origin;
        mAccount = gAgent.getID();
        LLUUID token;
        token.generate();
        load(token);
    }

    void choose(LLChatEntry& editor, const std::string& origin)
    {
        mEditor = editor.getHandle();
        if (mAccount != gAgent.getID()) mLoaded.clear();
        mAccount = gAgent.getID();
        mOrigin = origin;
        mNonce.generate();
        load(mNonce);
        mBrowser->setFocus(true);
    }

    void onClose(bool quitting) override
    {
        mEditor = {};
        mNonce.setNull();
        if (quitting) mBrowser->unloadMediaSource();
        LLFloater::onClose(quitting);
    }

    void handleMediaEvent(LLPluginClassMedia* media, EMediaEvent event) override
    {
        if (event != MEDIA_EVENT_CLICK_LINK_NOFOLLOW || !media || media->getClickNavType() != "clicked" || mNonce.isNull() ||
            mAccount != gAgent.getID() || withoutFragment(media->getLocation()) != mLoaded) return;
        const auto url = media->getClickURL();
        const std::string prefix = "aelo-gif://select/" + mNonce.asString() + "/";
        if (!url.starts_with(prefix)) return;
        const auto selected = url.substr(prefix.size());
        std::string link;
        if (selected.starts_with("link/") && selected.size() <= 1505)
        {
            const auto mediaLink = AeloChatMedia::classify(LLURI::unescape(selected.substr(5)), mOrigin);
            if (!mediaLink.isGif() || (mediaLink.host != "fonts.gstatic.com" &&
                !AeloChatMedia::giphyMedia(mediaLink.host) && !AeloChatMedia::klipyMedia(mediaLink.host) &&
                !AeloChatMedia::firstPartyGif(mediaLink.source, mOrigin))) return;
            link = mediaLink.source;
        }
        else if (AeloChatMedia::isReaction(selected))
            link = mOrigin + "/static/chat-gifs/" + selected + ".gif";
        else return;

        const auto selectedNonce = mNonce;
        mNonce.setNull();
        const auto pickerHandle = getHandle();
        const auto editorHandle = mEditor;
        const auto account = mAccount;
        doOnIdleOneTime([pickerHandle, editorHandle, account, link, selectedNonce] {
            auto* picker = static_cast<AeloChatGifPicker*>(pickerHandle.get());
            auto* editor = dynamic_cast<LLChatEntry*>(editorHandle.get());
            if (!picker || !editor || !picker->getVisible() || gAgent.getID() != account ||
                !editor->getEnabled() || !editor->isInVisibleChain() ||
                !picker->mPage.ends_with(selectedNonce.asString())) return;
            const auto draft = editor->getText();
            editor->setText(link);
            editor->onCommit();
            if (auto* current = dynamic_cast<LLChatEntry*>(editorHandle.get()))
            {
                current->setText(draft);
                current->endOfDoc();
            }
            if (auto* current = pickerHandle.get()) current->closeFloater();
        });
    }

private:
    static std::string withoutFragment(const std::string& url)
    {
        return url.substr(0, url.find('#'));
    }

    static std::string hex(const LLColor4& color)
    {
        static constexpr char digits[] = "0123456789abcdef";
        std::string out;
        for (S32 i = 0; i < 3; ++i)
        {
            const S32 value = llclamp(ll_round(color.mV[i] * 255.f), 0, 255);
            out += digits[value >> 4];
            out += digits[value & 15];
        }
        return out;
    }

    // The page takes the theme's colours and the resident's saved GIFs.
    std::string base() const
    {
        const auto& palette = AurexaThemePalette::current();
        std::string url = mOrigin + "/chat-gifs?v=5&bg=" + hex(palette.surface) + "&ink=" + hex(palette.text) +
            "&muted=" + hex(palette.muted) + "&accent=" + hex(palette.accent) + "&frame=" + hex(palette.frame);
        std::vector<std::string> saved;
        if (gAgent.getID().notNull())
            for (const auto& item : llsd::inArray(gSavedPerAccountSettings.getLLSD("AeloFavoriteChatGifs")))
            {
                const auto link = AeloChatMedia::classify(item.asString(), mOrigin);
                if (link.isGif()) saved.push_back(link.source);
            }
        std::string list;
        for (size_t i = saved.size(), count = 0; i-- > 0 && count < 24; ++count)
            list += (list.empty() ? "" : "|") + saved[i];
        if (!list.empty()) url += "&saved=" + AeloChatMedia::escapeQuery(list);
        return url;
    }

    void load(const LLUUID& token)
    {
        const auto page = base();
        mPage = page + "#" + token.asString();
        if (page == mLoaded) mBrowser->navigateTo(mPage, "text/html");
        else
        {
            mLoaded = page;
            mBrowser->unloadMediaSource();
            mBrowser->navigateTo(mPage, "text/html");
        }
    }

    LLHandle<LLView> mEditor;
    LLMediaCtrl* mBrowser = nullptr;
    LLUUID mAccount, mNonce;
    std::string mOrigin, mPage, mLoaded;
};

class AeloCompactChatBadges final : public LLPanel
{
public:
    AeloCompactChatBadges(const LLUUID& avatar,LLTextEditor& editor)
        : LLPanel(LLPanel::Params()),mAvatar(avatar),mEditor(editor)
    {
        const auto badges=row();
        setRect(LLRect(0,badges.tallest(),badges.width(),0));
        setMouseOpaque(false);
    }

    void draw() override
    {
        const auto badges=row();
        if (!badges) return;
        const S32 width=badges.width(),height=badges.tallest();
        if (getRect().getWidth()!=width || getRect().getHeight()!=height)
        {
            reshape(width,height);
            mEditor.needsReflow();
        }
        RPSocial::drawBadges(badges,-RPSocial::BADGE_GAP,height/2,getDrawContext().mAlpha);
    }

private:
    // They stand on one line with the name and the words.
    RPSocial::BadgeRow row() const
    {
        auto badges=RPSocial::nameBadges(mAvatar,RPSocial::BadgePlacement::Chat);
        badges.fit(mEditor.getRect().getWidth()*2/5);
        return badges;
    }

    LLUUID mAvatar;
    LLTextEditor& mEditor;
};

struct AeloGifFrames
{
    std::vector<LLPointer<LLImageRaw>> images;
    std::vector<F64> ends;
    F32 aspect = 1.f;
    // One texture per frame, made on the main thread a few at a time as the
    // GIF first shows, and shared by every copy of it. Playback then only
    // switches textures; re-uploading each frame as it changed made GIFs hitch.
    mutable std::vector<LLPointer<LLViewerTexture>> textures;
    mutable size_t ready = 0;
    size_t frameBytes() const
    {
        return images.empty() ? 0 : size_t(images.front()->getWidth()) * images.front()->getHeight() * 4;
    }
    // Very long GIFs keep one texture and update it in place.
    bool perFrame() const { return images.size() > 1 && images.size() * frameBytes() <= 24u * 1024u * 1024u; }
};

class AeloGifCache
{
public:
    std::shared_ptr<const AeloGifFrames> get(const std::string& url)
    {
        const auto found = std::find_if(mEntries.begin(),mEntries.end(),
            [&](const Entry& item){return item.url==url;});
        if (found==mEntries.end()) return {};
        mEntries.splice(mEntries.begin(),mEntries,found);
        return mEntries.front().frames;
    }

    std::shared_ptr<const AeloGifFrames> insert(const std::string& url,AeloGifFrames frames)
    {
        if (auto existing=get(url)) return existing;
        auto added=std::make_shared<AeloGifFrames>(std::move(frames));
        size_t bytes=0;
        for (const auto& image : added->images)
            bytes+=size_t(image->getWidth())*image->getHeight()*4;
        constexpr size_t maxBytes=64u*1024u*1024u;
        if (bytes > maxBytes) return added;
        while (!mEntries.empty() && (mBytes+bytes>maxBytes || mEntries.size()>=32))
        {
            mBytes-=mEntries.back().bytes;
            mEntries.pop_back();
        }
        mEntries.push_front({url, added, bytes});
        mBytes+=bytes;
        return added;
    }
private:
    struct Entry
    {
        std::string url;
        std::shared_ptr<const AeloGifFrames> frames;
        size_t bytes;
    };
    std::list<Entry> mEntries;
    size_t mBytes=0;
};

AeloGifFrames decodeChatGif(const LLSD::Binary& bytes)
{
    // Validate frame rectangles and allocation sizes before handing remote bytes to stb.
    if (bytes.size() < 14 || (std::memcmp(bytes.data(), "GIF87a", 6) &&
        std::memcmp(bytes.data(), "GIF89a", 6))) return {};
    const auto word = [&](size_t at) { return U32(bytes[at]) + 256u * bytes[at + 1]; };
    const U32 width = word(6), height = word(8);
    if (!width || !height || width > 768 || height > 768) return {};
    const size_t stride = size_t(width) * height * 4;
    const auto table = [](U8 flags) { return flags & 128 ? size_t(3) << ((flags & 7) + 1) : 0; };
    size_t offset = 13 + table(bytes[10]), frames = 0;
    bool trailer = false;
    while (offset < bytes.size())
    {
        const U8 block = bytes[offset++];
        if (block == 0x3b) { trailer = true; break; }
        if (block == 0x2c)
        {
            if (bytes.size() - offset < 9 || ++frames > 180 || stride * frames > 160 * 1024 * 1024)
                return {};
            const U32 frameWidth = word(offset + 4), frameHeight = word(offset + 6);
            if (!frameWidth || !frameHeight || word(offset) + frameWidth > width ||
                word(offset + 2) + frameHeight > height) return {};
            offset += 10 + table(bytes[offset + 8]);
        }
        else if (block == 0x21)
        {
            if (offset >= bytes.size()) return {};
            if (bytes[offset++] == 0xf9)
            {
                // The bundled decoder cannot safely handle restore-previous disposal.
                if (bytes.size() - offset < 6 || bytes[offset] != 4 || bytes[offset + 5] != 0 ||
                    ((bytes[offset + 1] >> 2) & 7) == 3) return {};
            }
        }
        else return {};

        while (offset < bytes.size() && bytes[offset])
        {
            const size_t length = bytes[offset++];
            if (length > bytes.size() - offset) return {};
            offset += length;
        }
        if (offset >= bytes.size()) return {};
        ++offset;
    }
    if (!trailer || !frames) return {};

    int decodedWidth = 0, decodedHeight = 0, count = 0, channels = 0;
    int* delays = nullptr;
    // At most one decoder holds the full-size frame buffer at a time.
    static std::mutex decoder;
    std::lock_guard<std::mutex> lock(decoder);
    const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_gif_from_memory(bytes.data(), static_cast<int>(bytes.size()), &delays,
            &decodedWidth, &decodedHeight, &count, &channels, 4), stbi_image_free);
    const std::unique_ptr<int, decltype(&stbi_image_free)> durations(delays, stbi_image_free);
    if (!pixels || !durations || decodedWidth != S32(width) || decodedHeight != S32(height) ||
        count != S32(frames)) return {};

    AeloGifFrames result;
    result.aspect = F32(width) / height;
    result.images.reserve(frames);
    result.ends.reserve(frames);
    F64 end = 0.;
    for (size_t frame = 0; frame < frames; ++frame)
    {
        LLPointer<LLImageRaw> image = new LLImageRaw(static_cast<U16>(width), static_cast<U16>(height), 4);
        if (!image->getData()) return {};
        for (U32 y = 0; y < height; ++y)
            std::memcpy(image->getData() + size_t(y) * width * 4,
                pixels.get() + frame * stride + size_t(height - y - 1) * width * 4, size_t(width) * 4);
        image->biasedScaleToPowerOfTwo(256);
        result.images.push_back(image);
        // Browsers play frames marked faster than 20 ms at 100 ms; match them
        // so a GIF runs at the speed its sender saw.
        const F64 delay = durations.get()[frame] / 1000.;
        end += delay < .02 ? .1 : llmin(delay, 10.);
        result.ends.push_back(end);
    }
    return result;
}

LLCore::HttpOptions::ptr_t chatMediaOptions()
{
    auto options = std::make_shared<LLCore::HttpOptions>();
    options->setTimeout(6);
    options->setTransferTimeout(12);
    options->setRetries(0);
    options->setFollowRedirects(false);
    options->setSSLVerifyPeer(true);
    options->setSSLVerifyHost(true);
    return options;
}

// GIFs are downloaded once through Aelo's media service, decoded away from the
// main thread and shared by every card that shows them. A card asks as soon as
// its message arrives, so the picture is usually ready before it is seen.
class AeloGifLoader
{
public:
    static AeloGifLoader& instance()
    {
        static AeloGifLoader loader;
        return loader;
    }

    std::shared_ptr<const AeloGifFrames> find(const std::string& url) { return mCache.get(url); }
    bool pending(const std::string& url) const { return mPending.count(url) != 0; }
    bool failed(const std::string& url) const
    {
        const auto found = mFailed.find(url);
        return found != mFailed.end() && LLFrameTimer::getElapsedSeconds() < found->second;
    }

    void forget(const std::string& url) { mFailed.erase(url); }

    // False while too many downloads are running; the card asks again later.
    bool request(const std::string& url)
    {
        if (url.empty() || pending(url) || failed(url) || mCache.get(url)) return true;
        if (mPending.size() >= 6) return false;
        mPending.insert(url);
        LLCoros::instance().launch("AeloChatGif", [url] {
            auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>(
                "AeloChatGif", LLCore::HttpRequest::DEFAULT_POLICY_ID);
            const LLSD response = adapter->getRawAndSuspend(std::make_shared<LLCore::HttpRequest>(), url, chatMediaOptions());
            const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(
                response[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
            auto bytes = response[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
            auto main = LL::WorkQueue::getInstance("mainloop");
            auto worker = LL::WorkQueue::getInstance("General");
            if (status && bytes.size() >= 14 && bytes.size() <= 4 * 1024 * 1024 && main && worker &&
                main->postTo(worker, [bytes = std::move(bytes)] { return decodeChatGif(bytes); },
                    [url](AeloGifFrames frames) { instance().finish(url, std::move(frames)); })) return;
            instance().finish(url, {});
        });
        return true;
    }

private:
    void finish(const std::string& url, AeloGifFrames frames)
    {
        mPending.erase(url);
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (frames.images.empty()) mFailed[url] = now + 60.;
        else mCache.insert(url, std::move(frames));
        for (auto it = mFailed.begin(); mFailed.size() > 64 && it != mFailed.end();)
            it = it->second <= now ? mFailed.erase(it) : std::next(it);
    }

    AeloGifCache mCache;
    std::set<std::string> mPending;
    std::map<std::string, F64> mFailed;
};

// YouTube cards show a thumbnail, title and channel straight away. Both come
// through Aelo's media service; YouTube itself is only contacted on Play.
class AeloVideoPreviews
{
public:
    struct Preview
    {
        LLPointer<LLViewerTexture> thumbnail;
        LLWString title, channel;
        bool thumbnailAsked = false, infoAsked = false;
        F64 used = 0.;
    };

    static AeloVideoPreviews& instance()
    {
        static AeloVideoPreviews previews;
        return previews;
    }

    const Preview* find(const std::string& id)
    {
        const auto found = mEntries.find(id);
        if (found == mEntries.end()) return nullptr;
        found->second.used = LLFrameTimer::getElapsedSeconds();
        return &found->second;
    }

    void request(const std::string& id, const std::string& origin)
    {
        if (id.empty() || !AeloChatMedia::approvedOrigin(origin)) return;
        if (!mEntries.count(id))
            while (mEntries.size() >= 96)
                mEntries.erase(std::min_element(mEntries.begin(), mEntries.end(),
                    [](const auto& a, const auto& b) { return a.second.used < b.second.used; }));
        auto& entry = mEntries[id];
        entry.used = LLFrameTimer::getElapsedSeconds();
        if (!entry.infoAsked)
        {
            entry.infoAsked = true;
            LLCoros::instance().launch("AeloChatVideoInfo", [id, url = origin + "/v1/chat/youtube/" + id] {
                auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>(
                    "AeloChatVideoInfo", LLCore::HttpRequest::DEFAULT_POLICY_ID);
                const LLSD result = adapter->getJsonAndSuspend(std::make_shared<LLCore::HttpRequest>(), url, chatMediaOptions());
                const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(
                    result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
                auto& entries = instance().mEntries;
                const auto found = entries.find(id);
                if (!status || found == entries.end()) return;
                const auto text = [](const LLSD& value)
                {
                    LLWString line = value.isString() ? utf8str_to_wstring(value.asString()) : LLWString();
                    if (line.size() > 160) line.resize(160);
                    return line;
                };
                found->second.title = text(result["title"]);
                found->second.channel = text(result["author_name"]);
            });
        }
        if (!entry.thumbnailAsked)
        {
            entry.thumbnailAsked = true;
            LLCoros::instance().launch("AeloChatVideoThumb", [id, url = origin + "/v1/chat/youtube-thumb/" + id + ".jpg"] {
                auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>(
                    "AeloChatVideoThumb", LLCore::HttpRequest::DEFAULT_POLICY_ID);
                const LLSD result = adapter->getRawAndSuspend(std::make_shared<LLCore::HttpRequest>(), url, chatMediaOptions());
                const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(
                    result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
                const auto bytes = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
                auto& entries = instance().mEntries;
                const auto found = entries.find(id);
                if (!status || found == entries.end() || bytes.size() < 4 || bytes.size() > 262144 ||
                    bytes[0] != 0xff || bytes[1] != 0xd8) return;
                LLPointer<LLImageJPEG> jpeg = new LLImageJPEG();
                auto* buffer = jpeg->allocateData(static_cast<S32>(bytes.size()));
                if (!buffer) return;
                std::memcpy(buffer, bytes.data(), bytes.size());
                if (!jpeg->updateData() || jpeg->getWidth() < 1 || jpeg->getWidth() > 1280 ||
                    jpeg->getHeight() < 1 || jpeg->getHeight() > 720) return;
                LLPointer<LLImageRaw> raw = new LLImageRaw();
                if (!jpeg->decode(raw, 0.f)) return;
                found->second.thumbnail = LLViewerTextureManager::getLocalTexture(raw.get(), false);
            });
        }
    }

private:
    std::map<std::string, Preview> mEntries;
};

class AeloChatMediaCard final : public LLPanel
{
public:
    // The title strip under a video.
    static constexpr S32 HEIGHT = 44;
    static constexpr S32 IMAGE_HEIGHT = 168;
    static constexpr F32 RADIUS = 12.f;

    AeloChatMediaCard(AeloChatMedia::Link link, const LLUUID& sender, const LLUUID& session, LLTextEditor& editor)
    : LLPanel(LLPanel::Params()), mLink(std::move(link)), mSender(sender), mSession(session), mAccount(gAgent.getID()), mEditor(editor)
    {
        const auto origin = gSavedSettings.getString("AeloChatMediaOrigin");
        mInlineGifUrl = AeloChatMedia::inlineGifUrl(mLink.source, origin);
        mVideoId = AeloChatMedia::youtubeId(mLink);
        LLButton::Params params;
        params.name = "aelo_chat_open_media";
        params.label = isGif() ? "Try again" : "Pop out";
        mOpen = LLUICtrlFactory::create<LLButton>(params);
        addChild(mOpen);
        mOpen->setClickedCallback([this](LLUICtrl*, const LLSD&) {
            if (canPreviewGif() && !mGifTexture)
            {
                mGifFailed = false;
                AeloGifLoader::instance().forget(mInlineGifUrl);
                mManuallyRequested = true;
                if (!mGifRequested && inViewport()) startMedia(false);
            }
            else openPlayer();
        });
        mOpen->setToolTip(isGif() ? std::string("Get this GIF again") :
            "Open in a separate window. " + providerName() + " may receive your IP address.");
        if (isGif()) setToolTip(gifSource());
        if (!isImage())
        {
            params.name = "aelo_chat_play_video";
            params.label = "Stop";
            mPlay = LLUICtrlFactory::create<LLButton>(params);
            addChild(mPlay);
            mPlay->setVisible(false);
            mPlay->setClickedCallback([this](LLUICtrl*, const LLSD&) { toggleVideo(); });
        }
        // Start downloading as soon as the message arrives, so the card is
        // ready by the time it is seen.
        if (mayUseMedia())
        {
            if (canPreviewGif() && autoLoad()) AeloGifLoader::instance().request(mInlineGifUrl);
            if (!mVideoId.empty()) AeloVideoPreviews::instance().request(mVideoId, origin);
        }
    }

    ~AeloChatMediaCard() override
    {
        if (auto* menu = mActions.get()) menu->die();
        releaseSlot();
    }

    bool isImage() const { return mLink.kind == AeloChatMedia::Kind::Image; }
    bool isGif() const { return mLink.isGif(); }
    const std::string& source() const { return mLink.source; }
    S32 preferredHeight() const
    {
        if (isImage()) return IMAGE_HEIGHT;
        return mLink.kind == AeloChatMedia::Kind::Twitch ? 350 : 264;
    }

    void reshape(S32 width, S32 height, bool called_from_parent = true) override
    {
        LLPanel::reshape(width, height, called_from_parent);
        if (!isImage())
        {
            const LLRect info = infoRect();
            const S32 middle = info.getCenterY();
            const S32 openWidth = llmin(72, llmax(40, info.getWidth() / 4));
            mOpen->setShape(LLRect(info.mRight - openWidth, middle + 11, info.mRight, middle - 11));
            if (mPlay) mPlay->setShape(LLRect(info.mRight - openWidth - 60, middle + 11, info.mRight - openWidth - 6, middle - 11));
        }
        if (mBrowser) mBrowser->setShape(browserRect());
    }

    void draw() override
    {
        const bool allowed = mayUseMedia();
        const F32 alpha = getDrawContext().mAlpha;
        if (isImage())
        {
            const bool display = allowed && mayDisplay();
            // One that did not arrive is asked for again, a few times, by itself.
            if (display && mGifFailed && mGifRetries < 3 && !AeloGifLoader::instance().failed(mInlineGifUrl))
            {
                ++mGifRetries;
                mGifFailed = mGifRequested = false;
            }
            if (display && !mGifRequested && !mGifFailed) startMedia(false);
            if (mGifRequested && !mGifTexture && !mGifFailed) pollGif();
            const bool ready = display && bool(mGifTexture);
            const bool loading = display && mGifRequested && !ready && !mGifFailed;
            layoutImageButton(ready, loading);
            // The well carries the loading state; Open appears on hover once ready.
            // A GIF waiting for its turn, or still out of view, only shows its well:
            // the button is for pictures nothing will load by itself.
            const bool waiting = canPreviewGif() && !mGifFailed && (mManuallyRequested || autoLoad());
            mOpen->setVisible(allowed && !ready && !loading && !waiting);
            mOpen->setEnabled(allowed);
            const F32 shown = ready ? gifFade() : 0.f;
            if (allowed && shown < 1.f) drawGifWell(loading || waiting, 1.f - shown);
            if (ready) drawGif(shown);
            if (allowed && isGif()) drawGifChrome(alpha, ready);
        }
        else
        {
            mOpen->setEnabled(allowed);
            if (mPlay)
            {
                mPlay->setVisible(mPlaying);
                mPlay->setEnabled(allowed);
            }
            if (allowed && !mVideoId.empty() && !AeloVideoPreviews::instance().find(mVideoId))
                AeloVideoPreviews::instance().request(mVideoId, gSavedSettings.getString("AeloChatMediaOrigin"));
            drawVideoCard(alpha, allowed);
        }
        LLPanel::draw();
        if (mBrowser) drawBrowserCover();
    }

    bool handleMouseDown(S32 x, S32 y, MASK mask) override
    {
        const bool videoWell = !isImage() && !mPlaying && videoRect().pointInRect(x, y);
        const bool picture = mGifTexture && !(mOpen->getVisible() && mOpen->getRect().pointInRect(x, y));
        if ((videoWell || picture) && mayUseMedia())
        {
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        return LLPanel::handleMouseDown(x, y, mask);
    }

    bool handleMouseUp(S32 x, S32 y, MASK mask) override
    {
        if (gFocusMgr.getMouseCapture() != this) return LLPanel::handleMouseUp(x, y, mask);
        gFocusMgr.setMouseCapture(nullptr);
        if (getLocalRect().pointInRect(x, y))
        {
            if (mGifTexture) openPlayer();
            else if (!isImage() && videoRect().pointInRect(x, y)) toggleVideo();
        }
        return true;
    }

    bool handleRightMouseDown(S32 x, S32 y, MASK mask) override
    {
        if (!mayUseMedia() || !gMenuHolder || !getLocalRect().pointInRect(x,y))
            return LLPanel::handleRightMouseDown(x,y,mask);
        auto* menu = dynamic_cast<LLMenuGL*>(mActions.get());
        if (!menu)
        {
            LLMenuGL::Params params;
            params.name = "Chat media actions";
            params.visible = false;
            menu = LLUICtrlFactory::create<LLMenuGL>(params);
            gMenuHolder->addChild(menu);
            mActions = menu->getHandle();
            const auto add = [this, menu](const char* label, auto action) {
                LLMenuItemCallGL::Params item;
                item.name = label;
                item.label = label;
                auto* entry = LLUICtrlFactory::create<LLMenuItemCallGL>(item);
                entry->setClickCallback([this, action](LLUICtrl*, const LLSD&) {
                    if (mAccount==gAgent.getID()) action();
                });
                menu->addChild(entry);
            };
            add("Copy link", [this] {
                const auto link = utf8str_to_wstring(mLink.source);
                LLClipboard::instance().copyToClipboard(link,0,static_cast<S32>(link.size()));
            });
            if (isGif())
            {
                add("Save GIF to favorites", [this] {
                    auto favorites = gSavedPerAccountSettings.getLLSD("AeloFavoriteChatGifs");
                    for (const LLSD& entry : llsd::inArray(favorites))
                        if (entry.asString()==mLink.source) return;
                    if (favorites.size()>=100) favorites.erase(0);
                    favorites.append(mLink.source);
                    gSavedPerAccountSettings.setLLSD("AeloFavoriteChatGifs",favorites);
                });
            }
            if (!isImage()) add("Open in a window", [this] { openPlayer(); });
            add("Hide this media", [this] { mHidden=true;stopBrowser(); });
            add("Hide media from this sender", [this] {
                auto senders = gSavedPerAccountSettings.getLLSD("AeloHiddenMediaSenders");
                senders[mSender.asString()] = true;
                gSavedPerAccountSettings.setLLSD("AeloHiddenMediaSenders",senders);
                stopBrowser();
            });
            add("Report sender", [this] {
                LLAvatarName name;
                if (LLAvatarNameCache::get(mSender,&name))
                    LLFloaterReporter::showFromAvatar(mSender,name.getDisplayName());
                else
                    LLFloaterReporter::showFromAvatar(mSender,"Resident");
            });
        }
        LLMenuGL::showPopup(this,menu,x,y);
        return true;
    }

private:
    using Slots = std::array<AeloChatMediaCard*, 18>;
    static Slots& slots() { static Slots active{}; return active; }
    static AeloChatMediaCard*& inlineVideo() { static AeloChatMediaCard* active = nullptr; return active; }

    struct Player
    {
        LLHandle<LLFloater> floater;
        LLUUID sender;
        LLUUID account;
    };
    static Player& player() { static Player active; return active; }

    std::string providerName() const
    {
        switch (mLink.kind)
        {
        case AeloChatMedia::Kind::YouTube: return "YouTube";
        case AeloChatMedia::Kind::Twitch: return "Twitch";
        case AeloChatMedia::Kind::Vimeo: return "Vimeo";
        default: return mLink.host;
        }
    }

    std::string gifSource() const
    {
        if (mLink.host == "fonts.gstatic.com") return "Google Noto Emoji · CC BY 4.0";
        if (AeloChatMedia::giphyMedia(mLink.host)) return "Powered by GIPHY";
        if (AeloChatMedia::klipyMedia(mLink.host)) return "GIF from KLIPY";
        return "Aelo GIF";
    }

    void layoutImageButton(bool ready, bool loading)
    {
        const S32 label = ready || loading ? -1 : !canPreviewGif() ? 1 : mGifFailed ? 0 : 2;
        if (label >= 0 && mGifLabel != label)
        {
            mGifLabel = label;
            mOpen->setLabel(label == 0 ? "Try again" : label == 1 ? "Open" : "Show GIF");
            mOpen->setToolTip(label == 0 ? LLStringExplicit("Get this GIF again") : label == 2 ?
                LLStringExplicit("GIFs do not load by themselves: that is switched off in Preferences, Chat media") :
                LLStringExplicit("Open in the media player. The provider may receive your IP address."));
        }
        const LLRect picture = pictureRect();
        const S32 half = llmin(52, picture.getWidth() / 2);
        const LLRect button(picture.getCenterX() - half, picture.getCenterY() + 13,
            picture.getCenterX() + half, picture.getCenterY() - 13);
        if (mOpen->getRect() != button) mOpen->setShape(button);
    }

    bool mayUseMedia() const
    {
        static LLCachedControl<LLSD> hidden(gSavedPerAccountSettings,"AeloHiddenMediaSenders",LLSD::emptyMap());
        return !mHidden && !hidden().has(mSender.asString()) &&
            gSavedSettings.getBOOL("AeloChatMediaEnabled") && gAgent.getRegion() &&
            mAccount == gAgent.getID() && !AeloPhoto::cameraMode() && !gAgent.isDoNotDisturb() &&
            chatMediaSenderAllowed(mSender);
    }

    bool autoLoad() const
    {
        static LLCachedControl<bool> wanted(gSavedSettings, "AeloChatGifsLoad", true);
        return wanted() && chatGifAudienceAllows(mSender, mSession);
    }

    // Unrated Wikimedia files remain click-to-view outside Adult regions.
    bool unratedHere() const
    {
        return mLink.host == "upload.wikimedia.org" && (!gAgent.getRegion() ||
            gAgent.getRegion()->getSimAccess() != SIM_ACCESS_ADULT || !gAgent.canAccessAdult());
    }

    bool inViewport() const
    {
        // GIFs are drawn by the viewer and only pause without focus; web
        // players stop.
        if (!mayUseMedia() || (!isGif() && !mPlaying && !gFocusMgr.getAppHasFocus()) || !isInVisibleChain())
            return false;
        if (unratedHere()) return false;
        LLRect viewport;
        mEditor.localRectToScreen(mEditor.getVisibleTextRect(), &viewport);
        if (isGif())
        {
            viewport.mTop += 480;
            viewport.mBottom -= 480;
        }
        const LLRect box = calcScreenRect();
        return viewport.overlaps(box) && (isGif() || viewport.mTop >= box.mBottom + HEIGHT + 12);
    }

    bool canPreviewGif() const
    {
        return isGif() && !mInlineGifUrl.empty() && !unratedHere();
    }

    bool mayDisplay() const
    {
        if (!inViewport()) return false;
        if (!isImage()) return true;
        if (!canPreviewGif()) return false;
        return mManuallyRequested || autoLoad();
    }

    static void installWatch()
    {
        static const bool installed = [] { gIdleCallbacks.addFunction(updatePlayers); return true; }();
        (void)installed;
    }

    static void updatePlayers(void*)
    {
        const F64 now = LLFrameTimer::getElapsedSeconds();
        for (auto* card : slots())
        {
            if (!card) continue;
            if (!card->mayUseMedia()) { card->stopBrowser(); continue; }
            if (card->mayDisplay()) { card->mOutSince = 0.; continue; }
            // Scrolled away: wait, so scrolling past and back does not restart it.
            if (card->mOutSince <= 0.) card->mOutSince = now;
            else if (now - card->mOutSince > (card->isGif() ? 6. : card->mPlaying ? 2.5 : 1.5))
            {
                card->mOutSince = 0.;
                card->stopBrowser();
            }
        }

        auto& active = player();
        auto* window = active.floater.get();
        if (window && (active.account != gAgent.getID() || !gAgent.getRegion() ||
                       !gFocusMgr.getAppHasFocus() || AeloPhoto::cameraMode() || gAgent.isDoNotDisturb() ||
                       !gSavedSettings.getBOOL("AeloChatMediaEnabled") || !chatMediaSenderAllowed(active.sender)))
        {
            static_cast<AeloChatMediaPlayer*>(window)->stop();
            active = {};
            window->closeFloater();
        }
    }

    std::string playerURL() const
    {
        const auto origin = gSavedSettings.getString("AeloChatMediaOrigin");
        if (!AeloChatMedia::approvedOrigin(origin)) return {};
        const auto& source=mInlineGifUrl.empty() || mGifFailed ? mLink.source : mInlineGifUrl;
        return origin + "/chat-player#" + LLURI::escape(source,
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.~");
    }

    void openPlayer()
    {
        if (!mayUseMedia()) return;
        const auto url = playerURL();
        if (url.empty()) return;
        installWatch();
        const AeloAppearance::ScopedWindowOrigin origin(calcScreenRect());
        if (auto* window = LLFloaterReg::showTypedInstance<AeloChatMediaPlayer>("aelo_chat_media_player", LLSD(), true))
        {
            if (mPlaying && mBrowser)
            {
                auto* browser = mBrowser;
                removeChild(browser);
                mBrowser = nullptr;
                releaseSlot();
                mPlaying = false;
                window->adopt(browser);
            }
            else
            {
                if (inlineVideo()) inlineVideo()->stopBrowser();
                window->load(url);
            }
            player() = { window->getHandle(), mSender, gAgent.getID() };
        }
    }

    void toggleVideo()
    {
        if (!mayUseMedia()) return;
        if (mPlaying)
        {
            stopBrowser();
            return;
        }
        const S32 minimum = mLink.kind == AeloChatMedia::Kind::Twitch ? 400 : 200;
        if (getRect().getWidth() < minimum)
        {
            openPlayer();
            return;
        }
        if (auto* window = player().floater.get())
        {
            static_cast<AeloChatMediaPlayer*>(window)->stop();
            player() = {};
            window->closeFloater();
        }
        if (inlineVideo()) inlineVideo()->stopBrowser();
        stopBrowser();
        startMedia(true);
    }

    static bool automaticGif()
    {
        return gSavedSettings.getBOOL("AeloChatMediaAutoplay") && !gSavedSettings.getBOOL("AurexaReducedMotion");
    }

    void loadGif()
    {
        mGifRequested = true;
        auto& loader = AeloGifLoader::instance();
        // Usually already downloaded when the message arrived: show it at once.
        if (auto existing = loader.find(mInlineGifUrl)) useGif(std::move(existing), true);
        else loader.request(mInlineGifUrl);
    }

    void pollGif()
    {
        auto& loader = AeloGifLoader::instance();
        if (auto frames = loader.find(mInlineGifUrl)) useGif(std::move(frames));
        else if (loader.failed(mInlineGifUrl))
        {
            mGifFailed = true;
            releaseSlot();
        }
        else if (!loader.pending(mInlineGifUrl)) loader.request(mInlineGifUrl);
    }

    void useGif(std::shared_ptr<const AeloGifFrames> frames, bool instant = false)
    {
        if (frames)
        {
            if (frames->textures.size() != frames->images.size())
            {
                frames->textures.assign(frames->images.size(), LLPointer<LLViewerTexture>());
                frames->ready = 0;
            }
            if (frames->textures.front().isNull())
            {
                frames->textures.front() = LLViewerTextureManager::getLocalTexture(frames->images.front().get(), false);
                ++frames->ready;
            }
            mGifTexture = frames->textures.front();
        }
        if (!mGifTexture)
        {
            mGifFailed = true;
            releaseSlot();
            return;
        }
        mGif = std::move(frames);
        mGifFrame = 0;
        mGifStarted = LLFrameTimer::getElapsedSeconds() - (instant ? 10. : 0.);
    }

    // Where the picture is drawn now: the 4:3 well while waiting, then a short
    // glide to the GIF's own shape when it arrives, so nothing jumps.
    LLRect pictureRect() const
    {
        const LLRect well = gifRect(4.f / 3.f);
        if (!mGif) return well;
        const LLRect target = gifRect(mGif->aspect);
        const F32 t = gSavedSettings.getBOOL("AurexaReducedMotion") ? 1.f :
            llclamp(F32((LLFrameTimer::getElapsedSeconds() - mGifStarted) / .24), 0.f, 1.f);
        const F32 e = 1.f - (1.f - t) * (1.f - t) * (1.f - t);
        const auto blendSide = [e](S32 from, S32 to) { return from + ll_round(F32(to - from) * e); };
        return LLRect(blendSide(well.mLeft, target.mLeft), blendSide(well.mTop, target.mTop),
            blendSide(well.mRight, target.mRight), blendSide(well.mBottom, target.mBottom));
    }

    // Where the picture sits in the card. Until a GIF's shape is known the
    // well uses 4:3, so the card never changes size when it arrives.
    LLRect gifRect(F32 aspect) const
    {
        const S32 room = llmax(1, getRect().getHeight());
        const S32 height = llmin(room, ll_round(getRect().getWidth() / aspect));
        const S32 width = llmin(getRect().getWidth(), ll_round(height * aspect));
        // GIFs sit on the left like any other message content.
        const S32 left = isGif() ? 0 : (getRect().getWidth() - width) / 2;
        const S32 bottom = (room - height) / 2;
        return LLRect(left, bottom + height, left + width, bottom);
    }

    // The 16:9 picture area of a video card, above its title strip.
    LLRect videoRect() const
    {
        const S32 room = llmax(1, getRect().getHeight() - HEIGHT - 4);
        const S32 width = llmin(getRect().getWidth(), ll_round(room * 16.f / 9.f));
        const S32 height = llmin(room, ll_round(width * 9.f / 16.f));
        return LLRect(0, HEIGHT + 4 + height, width, HEIGHT + 4);
    }

    LLRect infoRect() const
    {
        return LLRect(0, HEIGHT, videoRect().getWidth(), 0);
    }

    bool hovered(const LLRect& area) const
    {
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        return area.pointInRect(x, y) && getVisible();
    }

    static void drawPill(const LLRect& area, const LLWString& text, F32 alpha)
    {
        const LLColor4 shade(0.f, 0.f, 0.f, .58f * alpha);
        AurexaProfileDraw::rounded(area, F32(area.getHeight()) * .5f, shade, shade);
        LLFontGL::getFontSansSerifSmallBold()->render(text, 0, F32(area.getCenterX()), F32(area.getCenterY()),
            LLColor4::white % alpha, LLFontGL::HCENTER, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW);
    }

    // A modern video card: the thumbnail with a play button, then the title
    // and channel underneath. Pressing play keeps the picture until the
    // player has drawn.
    void drawVideoCard(F32 alpha, bool allowed)
    {
        const LLRect well = videoRect();
        const auto* preview = mVideoId.empty() ? nullptr : AeloVideoPreviews::instance().find(mVideoId);
        const bool over = allowed && !mPlaying && hovered(well);
        const auto& palette = AurexaThemePalette::current();
        if (!mBrowser)
        {
            const LLColor4 fill(.07f, .08f, .10f, alpha);
            AurexaProfileDraw::rounded(well, RADIUS, fill, fill);
            drawThumbnail(preview, well, alpha * (over ? 1.f : .92f));
            const S32 cx = well.getCenterX(), cy = well.getCenterY();
            const S32 r = over ? 28 : 25;
            LLColor4 disc = over ? palette.accent : LLColor4(0.f, 0.f, 0.f, 1.f);
            disc.mV[3] = (over ? .96f : .55f) * alpha;
            AurexaProfileDraw::ellipse(LLRect(cx - r, cy + r, cx + r, cy - r), disc);
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            const bool lightAccent = over &&
                palette.accent.mV[0] * .3f + palette.accent.mV[1] * .59f + palette.accent.mV[2] * .11f > .62f;
            const LLColor4 mark = (lightAccent ? LLColor4(.06f, .07f, .1f, 1.f) : LLColor4::white) % alpha;
            gl_triangle_2d(cx - 7, cy + 11, cx - 7, cy - 11, cx + 12, cy, mark, true);
            if (well.getHeight() > 40)
            {
                if (mProviderLabel.empty()) mProviderLabel = utf8str_to_wstring(providerName());
                const auto* small = LLFontGL::getFontSansSerifSmallBold();
                const S32 width = llmin(well.getWidth() - 16, S32(small->getWidth(mProviderLabel.c_str())) + 16);
                drawPill(LLRect(well.mLeft + 8, well.mTop - 8, well.mLeft + 8 + width, well.mTop - 28), mProviderLabel, alpha);
            }
        }
        const LLRect info = infoRect();
        if (mFallbackTitle.empty())
            mFallbackTitle = utf8str_to_wstring(mLink.kind == AeloChatMedia::Kind::Video ?
                std::string("Video") : providerName() + " video");
        const LLWString& title = preview && !preview->title.empty() ? preview->title : mFallbackTitle;
        LLWString detail = utf8str_to_wstring(providerName());
        if (preview && !preview->channel.empty()) detail += utf8str_to_wstring(" · ") + preview->channel;
        const S32 right = (mPlay && mPlay->getVisible() ? mPlay->getRect().mLeft : mOpen->getRect().mLeft) - 8;
        if (right - info.mLeft > 30)
        {
            LLColor4 ink = LLUIColorTable::instance().getColor("AurexaText").get();
            LLColor4 muted = LLUIColorTable::instance().getColor("AurexaMuted").get();
            ink.mV[3] = muted.mV[3] = alpha;
            LLFontGL::getFontSansSerifBold()->render(title, 0, F32(info.mLeft + 2), F32(info.mTop - 13), ink,
                LLFontGL::LEFT, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, right - info.mLeft - 2,
                nullptr, true);
            LLFontGL::getFontSansSerifSmall()->render(detail, 0, F32(info.mLeft + 2), F32(info.mBottom + 12), muted,
                LLFontGL::LEFT, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, right - info.mLeft - 2,
                nullptr, true);
        }
    }

    void drawThumbnail(const AeloVideoPreviews::Preview* preview, const LLRect& well, F32 alpha)
    {
        if (!preview || preview->thumbnail.isNull()) return;
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (mThumbnailShown <= 0.) mThumbnailShown = now;
        const F32 shown = gSavedSettings.getBOOL("AurexaReducedMotion") ? 1.f :
            llclamp(F32((now - mThumbnailShown) / .18), 0.f, 1.f);
        const LLColor4 tint = LLColor4::white % (alpha * shown);
        AurexaProfileDraw::rounded(well, RADIUS, tint, tint, preview->thumbnail.get(), LLRectf(0.f, 1.f, 1.f, 0.f));
    }

    // A small "GIF" tag on the picture, and on hover where it came from and
    // that a click opens it larger.
    void drawGifChrome(F32 alpha, bool ready)
    {
        const LLRect picture = pictureRect();
        if (picture.getWidth() < 48 || picture.getHeight() < 36) return;
        const bool over = ready && hovered(picture);
        static const LLWString gifText = utf8str_to_wstring("GIF");
        static const LLWString openText = utf8str_to_wstring("Open");
        if (mSourceLabel.empty())
        {
            const char* source = AeloChatMedia::giphyMedia(mLink.host) ? "GIF · GIPHY" :
                AeloChatMedia::klipyMedia(mLink.host) ? "GIF · KLIPY" : mLink.host == "fonts.gstatic.com" ? "GIF · Noto" : "GIF";
            mSourceLabel = utf8str_to_wstring(source);
        }
        const LLWString& tag = over ? mSourceLabel : gifText;
        const auto* small = LLFontGL::getFontSansSerifSmallBold();
        const S32 tagWidth = llmin(picture.getWidth() - 12, S32(small->getWidth(tag.c_str())) + 14);
        drawPill(LLRect(picture.mLeft + 6, picture.mBottom + 24, picture.mLeft + 6 + tagWidth, picture.mBottom + 6), tag,
            alpha * (over ? 1.f : .85f));
        if (over && picture.getWidth() > 110)
        {
            const S32 width = S32(small->getWidth(openText.c_str())) + 16;
            drawPill(LLRect(picture.mRight - 6 - width, picture.mTop - 6, picture.mRight - 6, picture.mTop - 24), openText, alpha);
        }
    }

    F32 gifFade() const
    {
        if (gSavedSettings.getBOOL("AurexaReducedMotion")) return 1.f;
        return llclamp(F32((LLFrameTimer::getElapsedSeconds() - mGifStarted) / .14), 0.f, 1.f);
    }

    void drawGifWell(bool loading, F32 strength)
    {
        const LLRect well = pictureRect();
        const bool still = gSavedSettings.getBOOL("AurexaReducedMotion");
        const F32 breath = loading && !still ? .5f + .5f * F32(std::sin(LLFrameTimer::getElapsedSeconds() * 2.6)) : 0.f;
        LLColor4 fill = LLUIColorTable::instance().getColor("AurexaMuted").get();
        const F32 alpha = getDrawContext().mAlpha * strength;
        fill.mV[3] = (.14f + .03f * breath) * alpha;
        AurexaProfileDraw::rounded(well, RADIUS, fill, fill);
        if (loading && !still && well.getWidth() > 20)
        {
            const LLLocalClipRect clip(well);
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            const S32 band = llmax(24, well.getWidth() / 3);
            const F32 phase = F32(std::fmod(LLFrameTimer::getElapsedSeconds() * .8, 1.3));
            const S32 start = well.mLeft - band + ll_round(phase * F32(well.getWidth() + 2 * band));
            constexpr S32 strips = 10;
            for (S32 i = 0; i < strips; ++i)
            {
                const F32 middle = 1.f - std::abs((F32(i) + .5f) / F32(strips) * 2.f - 1.f);
                const S32 x0 = start + band * i / strips, x1 = start + band * (i + 1) / strips;
                gl_rect_2d(x0, well.mTop, x1, well.mBottom, LLColor4(1.f, 1.f, 1.f, .07f * middle * alpha), true);
            }
        }
    }

    void drawGif(F32 shown)
    {
        const size_t count = mGif->images.size();
        const bool perFrame = mGif->perFrame();
        if (perFrame && mGif->ready < count)
        {
            // A few frames per draw; the GIF starts moving once every frame is
            // ready, so its first loop is as smooth as the rest.
            size_t made = 0;
            for (size_t i = 0; i < count && made < 8; ++i)
                if (mGif->textures[i].isNull())
                {
                    mGif->textures[i] = LLViewerTextureManager::getLocalTexture(mGif->images[i].get(), false);
                    ++mGif->ready;
                    ++made;
                }
        }
        LLViewerTexture* texture = mGifTexture.get();
        const bool moving = automaticGif() && count > 1 && (perFrame ? mGif->ready >= count : gFocusMgr.getAppHasFocus());
        if (moving)
        {
            // One shared clock: a GIF scrolled away and back carries on where
            // it would have been, and two copies of it stay in step.
            const F64 elapsed = std::fmod(LLFrameTimer::getElapsedSeconds(), mGif->ends.back());
            const size_t frame = std::min<size_t>(
                size_t(std::upper_bound(mGif->ends.begin(), mGif->ends.end(), elapsed) - mGif->ends.begin()), count - 1);
            if (perFrame)
            {
                if (mGif->textures[frame].notNull()) texture = mGif->textures[frame].get();
            }
            else if (frame != mGifFrame)
            {
                const auto* raw = mGif->images[frame].get();
                if (mGifTexture->setSubImage(raw, 0, 0, raw->getWidth(), raw->getHeight()))
                    mGifFrame = frame;
            }
        }
        const LLRect image = pictureRect();
        const F32 alpha = getDrawContext().mAlpha * shown;
        const LLColor4 tint = LLColor4::white % alpha;
        AurexaProfileDraw::rounded(image, RADIUS, tint, tint, texture, LLRectf(0.f, 1.f, 1.f, 0.f));
        if (hovered(image))
        {
            const LLColor4 lift(1.f, 1.f, 1.f, .06f * alpha);
            AurexaProfileDraw::rounded(image, RADIUS, lift, lift);
        }
    }

    // Web players start white or half-drawn. The thumbnail (or a dark cover)
    // with a spinner stays over them until the page has loaded and had a
    // moment to paint, then fades away.
    void drawBrowserCover()
    {
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (mBrowserReadyAt <= 0.)
        {
            auto* plugin = mBrowser->getMediaPlugin();
            const auto status = plugin ? plugin->getStatus() : LLPluginClassMediaOwner::MEDIA_NONE;
            const bool loaded = status == LLPluginClassMediaOwner::MEDIA_LOADED || status == LLPluginClassMediaOwner::MEDIA_PLAYING ||
                status == LLPluginClassMediaOwner::MEDIA_PAUSED || status == LLPluginClassMediaOwner::MEDIA_DONE;
            if (loaded || now - mBrowserStarted > 8.) mBrowserReadyAt = now + .35;
        }
        const F32 cover = mBrowserReadyAt <= 0. ? 1.f : 1.f - llclamp(F32((now - mBrowserReadyAt) / .25), 0.f, 1.f);
        if (cover <= 0.f) return;
        const F32 alpha = cover * getDrawContext().mAlpha;
        const LLRect box = browserRect();
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const LLColor4 fill(.06f, .07f, .09f, .97f * alpha);
        AurexaProfileDraw::rounded(box, RADIUS, fill, fill);
        const auto* preview = mVideoId.empty() ? nullptr : AeloVideoPreviews::instance().find(mVideoId);
        if (preview && preview->thumbnail.notNull())
        {
            const LLColor4 tint(.55f, .55f, .55f, alpha);
            AurexaProfileDraw::rounded(box, RADIUS, tint, tint, preview->thumbnail.get(), LLRectf(0.f, 1.f, 1.f, 0.f));
        }
        if (box.getHeight() > 40) drawSpinner(box.getCenterX(), box.getCenterY(), alpha);
    }

    static void drawSpinner(S32 cx, S32 cy, F32 alpha)
    {
        const F32 turn = gSavedSettings.getBOOL("AurexaReducedMotion") ? 0.f : F32(std::fmod(LLFrameTimer::getElapsedSeconds() * 1.1, 1.0));
        for (S32 i = 0; i < 8; ++i)
        {
            const F32 angle = F_TWO_PI * (F32(i) / 8.f - turn);
            const S32 x = cx + ll_round(std::cos(angle) * 11.f), y = cy + ll_round(std::sin(angle) * 11.f);
            const F32 strength = .2f + .8f * F32(i) / 7.f;
            AurexaProfileDraw::ellipse(LLRect(x - 2, y + 2, x + 2, y - 2), LLColor4(1.f, 1.f, 1.f, strength * alpha));
        }
    }

    void startMedia(bool playing)
    {
        if (isImage())
        {
            // GIFs are drawn by the viewer itself; other pictures open in the player.
            if (!canPreviewGif()) return;
            if (std::count_if(slots().begin(), slots().end(), [](const AeloChatMediaCard* card)
                { return card && card->isImage(); }) >= 16) return;
            const auto free = std::find(slots().begin(), slots().end(), nullptr);
            if (free == slots().end()) return;
            *free = this;
            installWatch();
            loadGif();
            return;
        }
        // Video cards draw their own preview; a web player starts only on Play.
        if (!playing) return;
        auto free = std::find(slots().begin(), slots().end(), nullptr);
        if (free == slots().end())
        {
            free = slots().begin();
            (*free)->stopBrowser();
        }
        if (startBrowserSurface()) *free = this;
    }

    LLRect browserRect() const
    {
        return isImage() ? getLocalRect() : videoRect();
    }

    bool startBrowserSurface()
    {
        const auto url = playerURL();
        if (url.empty()) return false;
        installWatch();
        LLMediaCtrl::Params params;
        params.name = "aelo_chat_media_card_browser";
        params.rect = browserRect();
        params.border_visible = false;
        params.trusted_content = false;
        params.focus_on_click = true;
        mBrowser = LLUICtrlFactory::create<LLMediaCtrl>(params);
        mBrowserStarted = LLFrameTimer::getElapsedSeconds();
        mBrowserReadyAt = 0.;
        addChild(mBrowser);
        sendChildToFront(mOpen);
        if (mPlay) sendChildToFront(mPlay);
        mBrowser->setMouseOpaque(true);
        mBrowser->setTabStop(true);
        mBrowser->setFrequentUpdates(true);
        mPlaying = true;
        inlineVideo() = this;
        mBrowser->navigateTo(url + "&embedded", "text/html");
        return true;
    }

    void stopBrowser()
    {
        releaseSlot();
        mPlaying = false;
        mGifRequested = false;
        mGifTexture = nullptr;
        mGif = {};
        mGifFrame = 0;
        if (!mBrowser) return;
        mBrowser->unloadMediaSource();
        mBrowser->die();
        mBrowser = nullptr;
    }

    void releaseSlot()
    {
        if (inlineVideo() == this) inlineVideo() = nullptr;
        auto found = std::find(slots().begin(), slots().end(), this);
        if (found != slots().end()) *found = nullptr;
    }

    AeloChatMedia::Link mLink;
    std::string mInlineGifUrl;
    std::string mVideoId;
    LLWString mProviderLabel, mFallbackTitle, mSourceLabel;
    LLUUID mSender;
    LLUUID mSession;
    LLUUID mAccount;
    LLTextEditor& mEditor;
    LLButton* mOpen = nullptr;
    LLButton* mPlay = nullptr;
    LLMediaCtrl* mBrowser = nullptr;
    LLHandle<LLView> mActions;
    bool mHidden = false;
    bool mPlaying = false;
    bool mGifRequested = false, mGifFailed = false, mManuallyRequested = false;
    S32 mGifRetries = 0;
    S32 mGifLabel = -1;
    size_t mGifFrame = 0;
    F64 mGifStarted = 0.;
    F64 mThumbnailShown = 0.;
    F64 mOutSince = 0., mBrowserStarted = 0., mBrowserReadyAt = 0.;
    std::shared_ptr<const AeloGifFrames> mGif;
    LLPointer<LLViewerTexture> mGifTexture;
};

class AurexaHistoryBubble final: public LLPanel {
public:
 enum class Style { Legacy, Framed, Grouped, Compact, Plain };
 // Plain rows: avatar, name and time on one line, text underneath, no box.
 // Theme colours and the window's own artwork carry the look.
 static constexpr S32 PLAIN_INDENT=34;
 std::array<S32,4> insets(S32 width,bool compact) const {
  if(mStyle==Style::Plain) return {PLAIN_INDENT,mTopCap?6:1,8,mBottomCap?8:2};
  return AurexaShop::chatInsets(width,compact,mTopCap,mBottomCap);
 }
 AurexaHistoryBubble(const LLChat& chat,LLView* header,const LLStyle::Params& style,const LLStyle::Params& nameStyle,LLTextEditor& editor,
                     Style appearance, bool continuation):
     LLPanel(LLPanel::Params()),mEditor(editor),mHeader(header),mSender(chat.mSourceType==CHAT_SOURCE_AGENT?chat.mFromID:LLUUID::null),
     mStyle(appearance),mTopCap(!continuation),mMine(chat.mFromID==gAgent.getID() && chat.mSourceType==CHAT_SOURCE_AGENT),
     mBirth(chat.mChatStyle==CHAT_STYLE_HISTORY?0.:LLFrameTimer::getTotalSeconds()) {
  setFollows(FOLLOWS_LEFT|FOLLOWS_RIGHT|FOLLOWS_TOP);
  mSenderName=chat.mFromName;
  if(mSender.notNull() && chat.mSessionID.notNull() && gAgent.isInGroup(chat.mSessionID))mGroup=chat.mSessionID;
  mHeaderNameColor=nameStyle.color();mHeaderReadonlyColor=nameStyle.readonly_color();
  if(mHeader){
   if(auto* panel=dynamic_cast<LLPanel*>(mHeader))mHeaderBackground=panel->isBackgroundVisible();
   mHeaderName=mHeader->findChild<LLTextBox>("user_name");mHeaderTime=mHeader->findChild<LLTextBox>("time_box");
   mIcon=mHeader->findChild<LLIconCtrl>("avatar_icon");
   if(appearance==Style::Compact||appearance==Style::Plain)
    if(auto* panel=dynamic_cast<LLPanel*>(mHeader)){panel->setBackgroundVisible(false);if(appearance==Style::Plain)mHeaderBackground=false;}
   mHeaderBaseHeight=mHeaderHeight=mHeader->getRect().getHeight();addChild(mHeader);
  }
  LLTextBox::Params p;p.name="aurexa_pack_text_message";p.wrap=true;p.clip_partial=false;p.read_only=true;p.parse_urls=true;p.trusted_content=false;p.use_emoji=true;p.allow_scroll=false;p.max_text_length=65536;p.font=AurexaChat::font();p.text_color=style.color();p.text_readonly_color=style.readonly_color();
  mBody=LLUICtrlFactory::create<AeloChatText>(p);addChild(mBody);
  std::string text=chat.mText;if(text.substr(0,4)=="/me "||text.substr(0,4)=="/me'")text=chat.mFromName+text.substr(3);
  if (gSavedSettings.getBOOL("AeloChatMediaEnabled") &&
      AeloChatMedia::approvedOrigin(gSavedSettings.getString("AeloChatMediaOrigin")) &&
      chatMediaSenderAllowed(mSender))
  {
      auto link = AeloChatMedia::classifyMessage(text, gSavedSettings.getString("AeloChatMediaOrigin"));
      if (link.kind != AeloChatMedia::Kind::None)
      {
          if (link.isGif()) text = AeloChatMedia::withoutMediaLink(std::move(text), link);
          mMedia = new AeloChatMediaCard(std::move(link), mSender, chat.mSessionID, editor);
          addChild(mMedia);
      }
  }
  mHasBody = !text.empty();
  mBody->setText(text);
  mBody->setVisible(mHasBody);
  setToolTip(chat.mFromName + " · " + chat.mTimeStr);
 }
 // What stands in front of its words when several messages are copied.
 void copiesAs(const std::string& head) { mBody->copiesAs(head, mMedia ? mMedia->source() : std::string()); }
 // The room around the words works like the words.
 bool handleMouseDown(S32 x,S32 y,MASK mask) override {
  if(childrenHandleMouseDown(x,y,mask))return true;
  return mHasBody ? mBody->press(x-mBody->getRect().mLeft,y-mBody->getRect().mBottom,mask) : LLPanel::handleMouseDown(x,y,mask);
 }
 bool handleRightMouseDown(S32 x,S32 y,MASK mask) override {
  if(childrenHandleRightMouseDown(x,y,mask))return true;
  return mHasBody ? mBody->menu(x-mBody->getRect().mLeft,y-mBody->getRect().mBottom) : LLPanel::handleRightMouseDown(x,y,mask);
 }
 bool joinNext(Style style) {
  if(mStyle!=style || mMedia || (style!=Style::Grouped && style!=Style::Framed && style!=Style::Plain)) return false;
  mBottomCap=false;reshape(getRect().getWidth(),getRect().getHeight(),false);mEditor.needsReflow();return true;
 }
 void reshape(S32 width,S32 height,bool called_from_parent=true) override {
  (void)height;
  const bool orbit = RPTopBar::enabled();
  const bool plain=mStyle==Style::Plain;
  const S32 shift = plain ? 0 : orbit ? (width > 260 ? 18 : 8) : (width > 260 ? 32 : 12);
  const bool legacy=mStyle==Style::Legacy;
  const bool compact=mStyle==Style::Compact || (legacy && AurexaConversation::compactRows());
  const auto spacing=insets(width-shift,compact);
  mInset=spacing[0];mRightInset=spacing[2];mTopInset=spacing[1];mBottom=spacing[3];
  const S32 bodyWidth=llmax(1,width-shift-mInset-mRightInset);
  const auto* parent = gFloaterView ? gFloaterView->getParentFloater(this) : nullptr;
  const auto* font = parent ? LLFontGL::scaledWindowFont(AurexaChat::font(), parent->getAurexaViewScale()) : mBody->getFont();
  mBody->setFont(font);
  const S32 minBody=llmax(compact?16:20,font->getLineHeight()+4);
  mBody->reshape(bodyWidth, minBody);
  const S32 bodyHeight = mHasBody ? llmax(minBody, mBody->getTextPixelHeight()+2) : 0;
  const S32 mediaHeight = mMedia ? mMedia->preferredHeight() : 0;
  const S32 gap = mHeader && (mHasBody || mMedia) ? 5 : 0;
  if (mHeader)
      mHeaderHeight = llmax(!plain&&AurexaShop::chatUsesArtwork()?24:mHeaderBaseHeight,font->getLineHeight()+6);
  LLPanel::reshape(width, bodyHeight + mediaHeight + mHeaderHeight + gap + mTopInset+mBottom, called_from_parent);
  mBody->reshape(bodyWidth, bodyHeight);
  const S32 x = (mMine ? shift : 0) + mInset;
  const S32 bottom = mBottom;
  mBody->setOrigin(x, bottom + mediaHeight);
  if (mMedia)
  {
      mMedia->reshape(llmin(bodyWidth, mMedia->isImage() ? 260 : 520), mediaHeight);
      mMedia->setOrigin(x, bottom);
  }
  if (mHeader && plain)
  {
      // Avatar in the gutter, then name, then time right after the name.
      mHeader->reshape(width, mHeaderHeight);
      mHeader->setOrigin(0, bodyHeight + mediaHeight + mBottom + gap);
      constexpr S32 avatar=24;
      if (auto* icon = mIcon)
      {
          icon->setShape(LLRect(2, (mHeaderHeight + avatar) / 2, 2 + avatar, (mHeaderHeight - avatar) / 2));
          // The control stays for clicks and menus; the picture is drawn round in draw().
          icon->setColor(LLColor4(1.f, 1.f, 1.f, 0.f));
      }
      const S32 nameRight = llmax(PLAIN_INDENT + 40, width - 70);
      S32 nameEnd = PLAIN_INDENT;
      if (mHeaderName)
      {
          const LLRect room(PLAIN_INDENT, mHeaderHeight, nameRight, 0);
          S32 badges = 0;
          if (auto* header = dynamic_cast<LLChatHistoryHeader*>(mHeader)) badges = header->placeName(room);
          else mHeaderName->setShape(room);
          // Badges sit right after the name; the time comes after them.
          nameEnd = llmin(nameRight, PLAIN_INDENT + mHeaderName->getTextPixelWidth() + 8 + badges);
      }
      if (mHeaderTime)
      {
          mHeaderTime->setHAlign(LLFontGL::LEFT);
          mHeaderTime->setShape(LLRect(nameEnd, mHeaderHeight - 2, llmin(width, nameEnd + 70), 2));
      }
      mRoleX = nameEnd + (mHeaderTime && mHeaderTime->getVisible() ? mHeaderTime->getTextPixelWidth() + 10 : 0);
  }
  else if (mHeader)
  {
      mHeader->reshape(bodyWidth, mHeaderHeight);
      mHeader->setOrigin(x, bodyHeight + mediaHeight + mBottom + gap);
  }
 }
 void draw() override {
  const bool orbit = RPTopBar::enabled();
  const bool plain=mStyle==Style::Plain;
  const S32 pad = plain ? 0 : orbit ? (getRect().getWidth() > 260 ? 18 : 8) : (getRect().getWidth() > 260 ? 32 : 12);
  const bool compact=mStyle==Style::Compact || (mStyle==Style::Legacy&&AurexaConversation::compactRows());
  const auto spacing=insets(getRect().getWidth()-pad,compact);
  if(spacing!=std::array<S32,4>{mInset,mTopInset,mRightInset,mBottom}){
   reshape(getRect().getWidth(),getRect().getHeight(),false);mEditor.needsReflow();
  }
  // Badges that arrive after the message move the time along.
  if(plain&&mHeaderName&&mSender.notNull()&&LLFrameTimer::getElapsedSeconds()>=mBadgeCheck){
   mBadgeCheck=LLFrameTimer::getElapsedSeconds()+1.;
   const S32 badges=RPSocial::nameBadges(mSender,RPSocial::BadgePlacement::Chat).space();
   if(badges!=mBadgeSpace){mBadgeSpace=badges;reshape(getRect().getWidth(),getRect().getHeight(),false);mEditor.needsReflow();}
  }
  LLRect box=getLocalRect();if(mMine)box.mLeft+=pad;else box.mRight-=pad;
  const F32 age=F32(LLFrameTimer::getTotalSeconds()-mBirth);
  const bool modern = AeloAppearance::enabled();
  const bool animated=mTopCap&&mBottomCap&&mBirth>0. && age<.25f && !gSavedSettings.getBOOL("AurexaReducedMotion");
  LLViewDrawContext arrival_context(animated ? AurexaShop::chatFade(age) : 1.f);
  LLUI::pushMatrix();
  if (animated) LLUI::translate(0.f, -AurexaShop::chatArrival(age));
  const bool decorated = !plain && AurexaShop::chatStyled();
  const bool gifOnly = !mHasBody && mMedia && mMedia->isGif();
  if (!gifOnly && !plain)
  {
      if(mStyle==Style::Compact)
      {
          const auto& theme=AurexaThemePalette::current();
          gl_rect_2d(box,theme.surface % (.94f*getDrawContext().mAlpha));
          if (box.getWidth() > 2*mInset)
              gl_line_2d(box.mLeft+mInset,box.mBottom,box.mRight-mInset,box.mBottom,
                         theme.text % (.22f*getDrawContext().mAlpha));
      }
      else if(mStyle!=Style::Legacy)
      {
          const auto& theme=AurexaThemePalette::current();
          const auto fill=decorated?AurexaShop::chatSurface(mMine):
              AurexaProfileDraw::mix(theme.surface,theme.accent,mMine?.13f:.045f);
          if(!AurexaShop::chatUsesArtwork()){
          if(mTopCap && mBottomCap)
              AurexaProfileDraw::rounded(box,8.f,fill % getDrawContext().mAlpha,fill % getDrawContext().mAlpha);
          else
              gl_rect_2d(box,fill % getDrawContext().mAlpha);
          }
          if(decorated)
              AurexaShop::drawChatBubble(box,age,mMine,getDrawContext().mAlpha,mTopCap,mBottomCap);
          else
              AeloHudPack::drawChat(box,getDrawContext().mAlpha,mTopCap,mBottomCap);
      }
      else if (decorated) AurexaShop::drawChatBubble(box,age,mMine,getDrawContext().mAlpha);
      else if (modern)
      {
          const auto& token = AeloAppearance::tokens;
          const auto surface = AurexaProfileDraw::mix(token.surface, token.accent, mMine ? .13f : .045f);
          AeloAppearance::shape(box, 14.f, surface % getDrawContext().mAlpha);
      }
      else if (orbit) AurexaConversation::drawMessageSurface(box, mMine, getDrawContext().mAlpha);
      else if (AurexaGlass::standard()) AeloStandard::bubble(box, mMine, getDrawContext().mAlpha);
      else
      {
          const bool solid = AurexaGlass::solidStyle();
          auto image = solid ? AurexaGlass::themedImage("Card") : LLUI::getUIImage("AurexaConversationBubble");
          if (image) image->draw(box, (!solid && mMine ? LLColor4(.66f,.82f,1.f,1.f) : LLColor4::white) % getDrawContext().mAlpha);
          else if (!AurexaGlass::nativeSurface(AeloNativePremium::Surface::Chat, box, getDrawContext().mAlpha))
              AurexaConversation::drawMessageSurface(box, mMine, getDrawContext().mAlpha);
      }
  }
  const LLColor4 ink = mStyle==Style::Compact || plain ? (modern ? AeloAppearance::tokens.ink : AurexaThemePalette::current().text) :
      modern && !decorated ? AeloAppearance::tokens.ink
      : orbit && !decorated ? AurexaConversation::messageInk() : AurexaShop::chatText(mMine,age);
  const bool embedded=!plain&&AurexaShop::chatUsesArtwork()&&mStyle!=Style::Compact;
  if(auto* panel=dynamic_cast<LLPanel*>(mHeader))panel->setBackgroundVisible(!embedded&&mStyle!=Style::Compact&&mHeaderBackground);
  if(embedded&&(!mEmbeddedHeader||mHeaderInk!=ink)){
   if(mHeaderName){mHeaderName->setColor(ink);mHeaderName->setReadOnlyColor(ink);}
   if(mHeaderTime){mHeaderTime->setColor(ink);mHeaderTime->setReadOnlyColor(ink);}
   mHeaderInk=ink;
  }else if(!embedded&&mEmbeddedHeader){
   if(mHeaderName){mHeaderName->setColor(mHeaderNameColor);mHeaderName->setReadOnlyColor(mHeaderReadonlyColor);}
   if(mHeaderTime){const auto color=LLUIColorTable::instance().getColor("ChatTimestampColor");mHeaderTime->setColor(color);mHeaderTime->setReadOnlyColor(color);}
  }
  mEmbeddedHeader=embedded;
  if(ink!=mInk){mInk=ink;mBody->setColor(ink);mBody->setReadOnlyColor(ink);}
  const S32 x = (mMine ? pad : 0) + mInset;
  const S32 y = mBottom + (mMedia ? mMedia->preferredHeight() : 0) +
      (animated ? ll_round(AurexaShop::chatTextShift(mMine,age)) : 0);
  if (mBody->getRect().mLeft != x || mBody->getRect().mBottom != y) mBody->setOrigin(x, y);
  // Text effects choose their light or dark variant from what is actually
  // behind the text: the window itself for plain rows.
  const LLColor4 behind = plain ? (modern ? AeloAppearance::tokens.surface : AurexaThemePalette::current().surface) :
      AurexaShop::chatStyled() ? AurexaShop::chatSurface(mMine) : AurexaThemePalette::current().surface;
  AurexaTextFX::Settings nameRecipe;
  if (mHeaderName && mSender.notNull())
  {
      LLColor4 name = embedded ? ink : mHeaderNameColor.get();
      const bool light = behind.mV[0] * .299f + behind.mV[1] * .587f + behind.mV[2] * .114f > .55f;
      nameRecipe = AurexaShop::nameEffect(mSender, name, light);
      if (!mNameShown || name != mShownName)
      {
          mHeaderName->setColor(name);
          mHeaderName->setReadOnlyColor(name);
          mShownName = name;
          mNameShown = true;
      }
  }
  AurexaTextFX::NameTarget heading(static_cast<const LLTextBase*>(mHeaderName), nameRecipe);
  AurexaTextFX::Scope body_ink(AurexaShop::chatGlyphEffect(mSender, behind));
  LLPanel::draw();
  if (plain && mHeader && mHeader->getVisible())
  {
      if (auto* icon = mIcon)
      {
          LLRect circle = icon->getRect();
          circle.translate(mHeader->getRect().mLeft, mHeader->getRect().mBottom);
          if (mSender.notNull())
              // Their profile picture and equipped avatar border, as on their profile.
              AeloAvatarPortrait::draw(mSender, mSenderName, circle, getDrawContext().mAlpha);
          else if (auto picture = icon->getImage(); picture && picture->getImage())
          {
              const LLColor4 tint = LLColor4::white % getDrawContext().mAlpha;
              AurexaProfileDraw::rounded(circle, F32(circle.getWidth()) * .5f, tint, tint,
                  picture->getImage().get(), picture->getClipRegion());
          }
      }
      // Group chats: their role (group title, or Moderator) after the time.
      if (const std::string& title = role(); !title.empty() && mRoleX > 0)
      {
          const auto c = AeloRPDraw::colors();
          const S32 w = llmin(AeloRPDraw::textWidth(title, true) + 16, 160);
          const S32 left = mHeader->getRect().mLeft + mRoleX, cy = mHeader->getRect().mBottom + mHeaderHeight / 2;
          if (left + w < getRect().getWidth())
          {
              const LLRect tag(left, cy + 8, left + w, cy - 8);
              const F32 alpha = getDrawContext().mAlpha;
              AurexaProfileDraw::rounded(tag, 8.f, c.accent % (.16f * alpha), c.accent % (.16f * alpha));
              AeloRPDraw::text(title, tag.getCenterX(), cy, c.text % alpha, true, w - 8, 1);
          }
      }
  }
  LLUI::popMatrix();
 }
private:
 // The sender's group title, or "Moderator", checked now and then (never
 // asks the simulator for a member list; uses what the viewer already has).
 const std::string& role() {
  if(mGroup.isNull()||mSender.isNull())return mRole;
  const F64 now=LLFrameTimer::getElapsedSeconds();
  if(now<mRoleNext)return mRole;
  mRoleNext=now+(mRole.empty()?2.:15.);
  std::string found;
  if(auto* data=LLGroupMgr::getInstance()->getGroupData(mGroup);data&&data->isMemberDataComplete())
   if(auto member=data->mMembers.find(mSender);member!=data->mMembers.end()&&member->second)found=member->second->getTitle();
  if(found.empty())
   if(auto* speakers=LLIMModel::getInstance()->getSpeakerManager(mGroup))
    if(auto speaker=speakers->findSpeaker(mSender);speaker.notNull()&&speaker->mIsModerator)found="Moderator";
  if(found!=mRole)mRole=found;
  return mRole;
 }
 LLUUID mGroup;std::string mRole,mSenderName;F64 mRoleNext=0.,mBadgeCheck=0.;S32 mBadgeSpace=-1;S32 mRoleX=0;LLIconCtrl* mIcon=nullptr;
 LLColor4 mShownName;bool mNameShown=false;
 LLTextEditor& mEditor;LLColor4 mInk;LLView* mHeader=nullptr;AeloChatText* mBody=nullptr;AeloChatMediaCard* mMedia=nullptr;
 S32 mHeaderHeight=0,mHeaderBaseHeight=0,mInset=10,mRightInset=10,mTopInset=7,mBottom=7;LLUUID mSender;Style mStyle;
 bool mTopCap=true,mBottomCap=true,mMine=false,mHasBody=true;F64 mBirth=0.;
 LLTextBox *mHeaderName=nullptr,*mHeaderTime=nullptr;LLUIColor mHeaderNameColor,mHeaderReadonlyColor;
 LLColor4 mHeaderInk;bool mHeaderBackground=true,mEmbeddedHeader=false;
};
}

void AeloChatMedia::registerPlayer()
{
    LLFloaterReg::add("aelo_chat_media_player", "floater_aelo_chat_media_player.xml",
        &LLFloaterReg::build<AeloChatMediaPlayer>);
    LLFloaterReg::add("aelo_chat_gif_picker", "floater_aelo_chat_gif_picker.xml",
        &LLFloaterReg::build<AeloChatGifPicker>);
    for (const char* name : { "AeloChatMediaEnabled", "AeloChatMediaFriendsOnly" })
    {
        if (auto setting = gSavedSettings.getControl(name))
            setting->getCommitSignal()->connect([](LLControlVariable*, const LLSD&, const LLSD&)
            {
                LLFloaterIMSessionTab::processChatHistoryStyleUpdate();
            });
    }
}

void AeloChatMedia::chooseGif(LLChatEntry& editor)
{
    const auto origin = gSavedSettings.getString("AeloChatMediaOrigin");
    if (!approvedOrigin(origin) || gAgent.getID().isNull()) return;
    if (auto* picker = LLFloaterReg::showTypedInstance<AeloChatGifPicker>("aelo_chat_gif_picker", LLSD(), true))
        picker->choose(editor, origin);
}

void AeloChatMedia::warmGifPicker()
{
    const auto origin = gSavedSettings.getString("AeloChatMediaOrigin");
    if (!approvedOrigin(origin) || gAgent.getID().isNull() || !gSavedSettings.getBOOL("AeloChatMediaEnabled")) return;
    if (auto* picker = LLFloaterReg::getTypedInstance<AeloChatGifPicker>("aelo_chat_gif_picker", LLSD()))
        picker->warm(origin);
}

void LLChatHistory::appendMessage(const LLChat& incoming, const LLSD &args, const LLStyle::Params& input_append_params)
{
    LL_RECORD_BLOCK_TIME(FTM_APPEND_MESSAGE);
    bool use_plain_text_chat_history = args["use_plain_text_chat_history"].asBoolean();
    bool square_brackets = false; // square brackets necessary for a system messages

    llassert(mEditor);
    if (!mEditor)
        return;

    std::optional<LLChat> display;
    if (incoming.mSourceType != CHAT_SOURCE_AGENT &&
        (AeloFramePolicy::containsID(incoming.mFromName) || AeloFramePolicy::containsID(incoming.mText)))
    {
        display = incoming;
        // Plain text shows links as text: give the names they stand for.
        display->mText = use_plain_text_chat_history ? AeloFramePolicy::systemDisplay(AeloLinkText::readable(incoming.mText))
                                                     : AeloFramePolicy::systemDisplay(incoming.mText, true);
        display->mFromName = AeloFramePolicy::systemDisplay(incoming.mFromName);
    }
    const LLChat& chat = display ? *display : incoming;
    bool from_me = chat.mFromID == gAgent.getID();
    mEditor->setPlainText(use_plain_text_chat_history);

    if (mNotifyAboutUnreadMsg && !mEditor->scrolledToEnd() && !from_me && !chat.mFromName.empty())
    {
        mUnreadChatSources.insert(chat.mFromName);
        mMoreChatPanel->setVisible(true);
        std::string chatters;
        for (const std::string& source : mUnreadChatSources)
        {
            chatters += chatters.size() ? ", " + source : source;
        }
        LLStringUtil::format_map_t args;
        args["SOURCES"] = chatters;

        std::string xml_desc = mUnreadChatSources.size() == 1 ?
            "unread_chat_single" : "unread_chat_multiple";
        mMoreChatText->setValue(LLTrans::getString(xml_desc, args));
        S32 height = mMoreChatText->getTextPixelHeight() + 5;
        mMoreChatPanel->reshape(mMoreChatPanel->getRect().getWidth(), height);
    }

    F32 alpha = 1.f;
    LLUIColor txt_color = LLUIColorTable::instance().getColor("White");
    LLUIColor name_color(txt_color);
    LLColor4 personal=txt_color.get();
    if(chat.mSourceType==CHAT_SOURCE_AGENT && AurexaSocial::nameColor(chat.mFromID,LLAvatarTracker::instance().isBuddy(chat.mFromID),personal))name_color=personal;
    LLViewerChat::getChatColor(chat, txt_color, alpha);

    LLFontGL* fontp = AurexaChat::font();
    std::string font_name = LLFontGL::nameFromFont(fontp);
    std::string font_size = LLFontGL::sizeFromFont(fontp);

    LLStyle::Params body_message_params;
    body_message_params.color(txt_color);
    body_message_params.readonly_color(txt_color);
    body_message_params.alpha(alpha);
    body_message_params.font.name(font_name);
    body_message_params.font.size(font_size);
    body_message_params.font.style(input_append_params.font.style);

    LLStyle::Params name_params(body_message_params);
    name_params.color(name_color);
    name_params.readonly_color(name_color);

    std::string prefix = chat.mText.substr(0, 4);

    //IRC styled /me messages.
    bool irc_me = prefix == "/me " || prefix == "/me'";

    // Delimiter after a name in header copy/past and in plain text mode
    std::string delimiter = ": ";
    std::string shout = LLTrans::getString("shout");
    std::string whisper = LLTrans::getString("whisper");
    if (chat.mChatType == CHAT_TYPE_SHOUT ||
        chat.mChatType == CHAT_TYPE_WHISPER ||
        chat.mText.compare(0, shout.length(), shout) == 0 ||
        chat.mText.compare(0, whisper.length(), whisper) == 0)
    {
        delimiter = " ";
    }

    // Don't add any delimiter after name in irc styled messages
    if (irc_me || chat.mChatStyle == CHAT_STYLE_IRC)
    {
        delimiter = LLStringUtil::null;
        body_message_params.font.style = "ITALIC";
    }

    if (chat.mChatType == CHAT_TYPE_WHISPER)
    {
        body_message_params.font.style = "ITALIC";
    }
    else if (chat.mChatType == CHAT_TYPE_SHOUT)
    {
        body_message_params.font.style = "BOLD";
    }

    bool message_from_log = chat.mChatStyle == CHAT_STYLE_HISTORY;
    bool teleport_separator = chat.mSourceType == CHAT_SOURCE_TELEPORT;
    // We graying out chat history by graying out messages that contains full date in a time string
    if (message_from_log)
    {
        txt_color = LLColor4::grey;
        body_message_params.color(txt_color);
        body_message_params.readonly_color(txt_color);
        name_params.color(txt_color);
        name_params.readonly_color(txt_color);
    }

    bool prependNewLineState = mEditor->getText().size() != 0;

    using BubbleStyle = AurexaHistoryBubble::Style;
    // The redesign's plain rows replace whichever frame style was saved before,
    // once. After that the resident's own choice in Themes & Appearance stands.
    static const bool plainIntroduced = []
    {
        if (!gSavedSettings.getBOOL("AeloChatPlainRowsIntroduced"))
        {
            gSavedSettings.setString("AeloChatFrameStyle", "plain");
            gSavedSettings.setBOOL("AeloChatPlainRowsIntroduced", true);
        }
        return true;
    }();
    (void)plainIntroduced;
    const auto mode=gSavedSettings.getString("AeloChatFrameStyle");
    const bool system=chat.mSourceType==CHAT_SOURCE_SYSTEM || chat.mSourceType==CHAT_SOURCE_REGION || teleport_separator;
    const auto style=mode=="legacy"?BubbleStyle::Legacy:system || mode=="compact"?BubbleStyle::Compact:
        mode=="framed"?BubbleStyle::Framed:
        // A chat pack with its own bubble artwork needs a frame to draw on, so
        // plain rows use its grouped bubbles. Without one, rows stay seamless.
        mode=="plain"&&!AurexaShop::chatUsesArtwork()?BubbleStyle::Plain:BubbleStyle::Grouped;
    if(gSavedSettings.getBOOL("AurexaModernChat") && !use_plain_text_chat_history &&
        chat.mNotifId.isNull() && (!teleport_separator || style!=BubbleStyle::Legacy)) {
        const LLDate now=LLDate::now();
        const bool sameSource=!teleport_separator && mLastFromID==chat.mFromID &&
            mLastFromName==chat.mFromName && mLastMessageTime.notNull() &&
            now.secondsSinceEpoch()-mLastMessageTime.secondsSinceEpoch()<(style==BubbleStyle::Framed?20.:60.) &&
            mIsLastMessageFromLog==message_from_log;
        auto* previous=dynamic_cast<AurexaHistoryBubble*>(mPreviousBubble.get());
        const bool hasInlineMedia=gSavedSettings.getBOOL("AeloChatMediaEnabled") &&
            AeloChatMedia::classifyMessage(chat.mText,gSavedSettings.getString("AeloChatMediaOrigin")).kind!=AeloChatMedia::Kind::None;
        const bool joined=sameSource && !hasInlineMedia && previous && previous->joinNext(style);
        const bool grouped=joined || (sameSource && (style==BubbleStyle::Legacy || style==BubbleStyle::Compact));
        // Location and short system text use the same row. Keep the location
        // header itself because it owns the existing interaction.
        LLView* header=grouped || (style==BubbleStyle::Compact && system && !teleport_separator)
            ? nullptr : getHeader(chat,name_params,args);
        auto* bubble=new AurexaHistoryBubble(chat,header,body_message_params,name_params,*mEditor,style,joined);
        mPreviousBubble=teleport_separator?LLHandle<LLView>():bubble->getHandle();
        bubble->reshape(llmax(1,mEditor->getDocumentView()->getRect().getWidth()-mLeftWidgetPad-mRightWidgetPad-mEditor->getHPad()),40);
        LLInlineViewSegment::Params p;p.view=bubble;p.force_newline=true;p.left_pad=mLeftWidgetPad;p.right_pad=mRightWidgetPad;
        p.top_pad=style==BubbleStyle::Legacy?(grouped?3:9):joined||style==BubbleStyle::Compact?0:5;
        p.bottom_pad=style==BubbleStyle::Legacy?3:0;
        // "/me waves" already says who it is.
        bubble->copiesAs("["+chat.mTimeStr+"] "+(irc_me?std::string():chat.mFromName+(delimiter.empty()?" ":delimiter)));
        mEditor->appendWidget(p,"\n["+chat.mTimeStr+"] "+chat.mFromName+delimiter+chat.mText,false);
        mLastFromName=chat.mFromName;mLastFromID=chat.mFromID;mLastMessageTime=now;mIsLastMessageFromLog=message_from_log;
        mEditor->blockUndo();if(from_me)mEditor->setCursorAndScrollToEnd();return;
    }
    mPreviousBubble=LLHandle<LLView>();

    // compact mode: show a timestamp and name
    if (use_plain_text_chat_history)
    {
        square_brackets = chat.mSourceType == CHAT_SOURCE_SYSTEM;

        LLStyle::Params timestamp_style(body_message_params);

        // out of the timestamp
        if (args["show_time"].asBoolean() && !teleport_separator)
        {
            if (!message_from_log)
            {
                LLUIColor timestamp_color = LLUIColorTable::instance().getColor("ChatTimestampColor");
                timestamp_style.color(timestamp_color);
                timestamp_style.readonly_color(timestamp_color);
            }
            mEditor->appendText("[" + chat.mTimeStr + "] ", prependNewLineState, timestamp_style);
            prependNewLineState = false;
        }

        // out the opening square bracket (if need)
        if (square_brackets)
        {
            mEditor->appendText("[", prependNewLineState, body_message_params);
            prependNewLineState = false;
        }

        // names showing
        if (args["show_names_for_p2p_conv"].asBoolean() && utf8str_trim(chat.mFromName).size())
        {
            // Don't hotlink any messages from the system (e.g. "Second Life:"), so just add those in plain text.
            if (chat.mSourceType == CHAT_SOURCE_OBJECT && chat.mFromID.notNull())
            {
                // for object IMs, create a secondlife:///app/objectim SLapp
                std::string url = LLViewerChat::getSenderSLURL(chat, args);

                // set the link for the object name to be the objectim SLapp
                // (don't let object names with hyperlinks override our objectim Url)
                LLStyle::Params link_params(body_message_params);
                LLUIColor link_color = LLUIColorTable::instance().getColor("HTMLLinkColor");
                link_params.color = link_color;
                link_params.readonly_color = link_color;
                link_params.is_link = true;
                link_params.link_href = url;

                mEditor->appendText(chat.mFromName + delimiter, prependNewLineState, link_params);
                prependNewLineState = false;
            }
            else if ( chat.mFromName != SYSTEM_FROM && chat.mFromID.notNull() && !message_from_log && chat.mSourceType != CHAT_SOURCE_REGION)
            {
                LLStyle::Params link_params(body_message_params);
                link_params.overwriteFrom(LLStyleMap::instance().lookupAgent(chat.mFromID));

                if (chat.mSourceType==CHAT_SOURCE_AGENT && RPSocial::primaryBadge(chat.mFromID,RPSocial::BadgePlacement::Chat))
                {
                    mEditor->appendText(std::string(link_params.link_href), prependNewLineState, link_params);
                    LLInlineViewSegment::Params widget;
                    widget.view=new AeloCompactChatBadges(chat.mFromID,*mEditor);
                    widget.left_pad=RPSocial::BADGE_GAP;
                    mEditor->appendWidget(widget," ",false);
                    mEditor->appendText(delimiter,false,body_message_params);
                }
                else
                    mEditor->appendText(std::string(link_params.link_href)+delimiter,prependNewLineState,link_params);
                prependNewLineState = false;
            }
            else if (teleport_separator)
            {
                std::string tp_text = LLTrans::getString("teleport_preamble_compact_chat");
                mEditor->appendText(tp_text + " <nolink>" + chat.mFromName + "</nolink>",
                    prependNewLineState, body_message_params);
                                prependNewLineState = false;
            }
            else
            {
                mEditor->appendText("<nolink>" + chat.mFromName + "</nolink>" + delimiter,
                        prependNewLineState, body_message_params);
                prependNewLineState = false;
            }
        }
    }
    else // showing timestamp and name in the expanded mode
    {
        prependNewLineState = false;
        LLView* view = NULL;
        LLInlineViewSegment::Params p;
        p.force_newline = true;
        p.left_pad = mLeftWidgetPad;
        p.right_pad = mRightWidgetPad;

        LLDate new_message_time = LLDate::now();
        if (!teleport_separator
            && mLastFromName == chat.mFromName
            && mLastFromID == chat.mFromID
            && mLastMessageTime.notNull()
            && (new_message_time.secondsSinceEpoch() - mLastMessageTime.secondsSinceEpoch()) < 60.0
            && mIsLastMessageFromLog == message_from_log)  //distinguish between current and previous chat session's histories
        {
            view = getSeparator();
            if (!view)
            {
                // Might be wiser to make this LL_ERRS, getSeparator() should work in case of correct instalation.
                LL_WARNS() << "Failed to create separator from " << mMessageSeparatorFilename << ": can't append to history" << LL_ENDL;
                return;
            }

            p.top_pad = mTopSeparatorPad;
            p.bottom_pad = mBottomSeparatorPad;
        }
        else
        {
            view = getHeader(chat, name_params, args);
            if (!view)
            {
                LL_WARNS() << "Failed to create header from " << mMessageHeaderFilename << ": can't append to history" << LL_ENDL;
                return;
            }

            p.top_pad = mEditor->getLength() ? mTopHeaderPad : 0;
            p.bottom_pad = teleport_separator ? mBottomSeparatorPad : mBottomHeaderPad;
        }
        p.view = view;

        //Prepare the rect for the view
        LLRect target_rect = mEditor->getDocumentView()->getRect();
        // squeeze down the widget by subtracting padding off left and right
        target_rect.mLeft += mLeftWidgetPad + mEditor->getHPad();
        target_rect.mRight -= mRightWidgetPad;
        view->reshape(target_rect.getWidth(), view->getRect().getHeight());
        view->setOrigin(target_rect.mLeft, view->getRect().mBottom);

        std::string widget_associated_text = "\n[" + chat.mTimeStr + "] ";
        if (utf8str_trim(chat.mFromName).size() != 0 && chat.mFromName != SYSTEM_FROM)
            widget_associated_text += chat.mFromName + delimiter;

        mEditor->appendWidget(p, widget_associated_text, false);
        mLastFromName = chat.mFromName;
        mLastFromID = chat.mFromID;
        mLastMessageTime = new_message_time;
        mIsLastMessageFromLog = message_from_log;
    }

    // body of the message processing

    // notify processing
    if (chat.mNotifId.notNull())
    {
        LLNotificationPtr notification = LLNotificationsUtil::find(chat.mNotifId);
        if (notification != NULL)
        {
            bool create_toast = true;
            if (notification->getName() == "OfferFriendship")
            {
                // Keep one actionable offer per sender without hiding requests from other residents.
                const LLUUID from_id = notification->getPayload()["from_id"].asUUID();
                for (auto& panel : LLToastNotifyPanel::instance_snapshot())
                {
                    LLIMToastNotifyPanel * imtoastp = dynamic_cast<LLIMToastNotifyPanel *>(&panel);
                    const std::string& notification_name = panel.getNotificationName();
                    LLNotificationPtr panel_notification = LLNotificationsUtil::find(panel.getID());
                    // A synchronous transcript replay replaces panels already queued for deletion.
                    if (!panel.isDead()
                        && notification_name == "OfferFriendship"
                        && panel_notification
                        && panel_notification->getPayload()["from_id"].asUUID() == from_id
                        && panel.isControlPanelEnabled()
                        && imtoastp)
                    {
                        create_toast = false;
                        break;
                    }
                }
            }

            if (create_toast)
            {
                LLIMToastNotifyPanel* notify_box = new LLIMToastNotifyPanel(
                        notification, chat.mSessionID, LLRect::null, !use_plain_text_chat_history, mEditor);

                //Prepare the rect for the view
                LLRect target_rect = mEditor->getDocumentView()->getRect();
                // squeeze down the widget by subtracting padding off left and right
                target_rect.mLeft += mLeftWidgetPad + mEditor->getHPad();
                target_rect.mRight -= mRightWidgetPad;
                notify_box->reshape(target_rect.getWidth(), notify_box->getRect().getHeight());
                notify_box->setOrigin(target_rect.mLeft, notify_box->getRect().mBottom);

                LLInlineViewSegment::Params params;
                params.view = notify_box;
                params.left_pad = mLeftWidgetPad;
                params.right_pad = mRightWidgetPad;
                mEditor->appendWidget(params, "\n", false);
            }
        }
    }
    // usual messages showing
    else if (!teleport_separator)
    {
        std::string message = irc_me ? chat.mText.substr(3) : chat.mText;

        //MESSAGE TEXT PROCESSING
        //*HACK getting rid of redundant sender names in system notifications sent using sender name (see EXT-5010)
        if (use_plain_text_chat_history && !from_me && chat.mFromID.notNull())
        {
            std::string slurl_about = SLURL_APP_AGENT + chat.mFromID.asString() + SLURL_ABOUT;
            if (message.length() > slurl_about.length() &&
                message.compare(0, slurl_about.length(), slurl_about) == 0)
            {
                message = message.substr(slurl_about.length(), message.length()-1);
            }
        }

        if (irc_me && !use_plain_text_chat_history)
        {
            std::string from_name = chat.mFromName;
            LLAvatarName av_name;
            if (!chat.mFromID.isNull() &&
                        LLAvatarNameCache::get(chat.mFromID, &av_name) &&
                        !av_name.isDisplayNameDefault())
            {
                from_name = av_name.getCompleteName();
            }
            message = from_name + message;
        }

        if (square_brackets)
        {
            message += "]";
        }

        mEditor->appendText(message, prependNewLineState, body_message_params);
        prependNewLineState = false;
    }

    mEditor->blockUndo();

    // automatically scroll to end when receiving chat from myself
    if (from_me)
    {
        mEditor->setCursorAndScrollToEnd();
    }
}

void LLChatHistory::draw()
{

    if (mEditor->scrolledToEnd())
    {
        mUnreadChatSources.clear();
        mMoreChatPanel->setVisible(false);
    }

    LLUICtrl::draw();
}
