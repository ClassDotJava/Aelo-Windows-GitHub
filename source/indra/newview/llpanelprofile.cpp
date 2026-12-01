/**
* @file llpanelprofile.cpp
* @brief Profile panel implementation
*
* $LicenseInfo:firstyear=2022&license=viewerlgpl$
* Second Life Viewer Source Code
* Copyright (C) 2022, Linden Research, Inc.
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
#include "llaeloappearance.h"
#include "llaurexastickers.h"
#include "llpanelprofile.h"
#include "llaurexashop.h"
#include "llaurexashoes.h"
#include "rpsocial.h"
#include "llaurexasocial.h"
#include "llvoavatar.h"
#include "llaurexaprofiledraw.h"
#include "llaurexaglass.h"
#include "llrender2dutils.h"
#include "lluicolortable.h"

// Common
#include "llavatarnamecache.h"
#include "llsdutil.h"
#include "llslurl.h"
#include "lldateutil.h" //ageFromDate

// UI
#include "llavatariconctrl.h"
#include "llclipboard.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "lllineeditor.h"
#include "llloadingindicator.h"
#include "llmenubutton.h"
#include "lllayoutstack.h"
#include "lllocalcliprect.h"
#include "llscrollcontainer.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "lltexteditor.h"
#include "lltexturectrl.h"
#include "lltoggleablemenu.h"
#include "lltooldraganddrop.h"
#include "llgrouplist.h"
#include "llgroupiconctrl.h"
#include "lluictrlfactory.h"
#include "llurlaction.h"

// Image
#include "llimagej2c.h"

// Newview
#include "llagent.h" //gAgent
#include "llagentpicksinfo.h"
#include "llavataractions.h"
#include "llavatarpropertiesprocessor.h"
#include "llcallingcard.h"
#include "llcommandhandler.h"
#include "llfloaterprofiletexture.h"
#include "llfloaterreg.h"
#include "llfloaterreporter.h"
#include "llfilepicker.h"
#include "llfirstuse.h"
#include "llgroupactions.h"
#include "lllogchat.h"
#include "llmutelist.h"
#include "llnotificationsutil.h"
#include "llpanelblockedlist.h"
#include "llpanelprofileclassifieds.h"
#include "llpanelprofilepicks.h"
#include "lltrans.h"
#include "llviewercontrol.h"
#include "llviewermenu.h" //is_agent_mappable
#include "llviewermenufile.h"
#include "llviewertexturelist.h"
#include "llvoiceclient.h"
#include "llweb.h"
#include "llaelospacing.h"
#include <algorithm>


// Native profile surfaces: a complete cover exists even without shop data.
namespace {
LLColor4 profileColor(const char* name) { return LLUIColorTable::instance().getColor(name).get(); }
LLRect profileRelative(LLView* view,LLView* parent)
{
    S32 x=0,y=0;view->localPointToOtherView(0,0,&x,&y,parent);
    return LLRect(x,y+view->getRect().getHeight(),x+view->getRect().getWidth(),y);
}
LLColor4 profileSurface()
{
    return AurexaGlass::kitty() ? AurexaProfileDraw::mix(LLColor4::white,profileColor("AurexaSelected"),.08f) : profileColor("AurexaControl");
}
void profileCard(const LLRect& rect, bool solid = false)
{
    auto base=profileSurface();
    if (solid) base.mV[3] = 1.f;
    const auto edge=AurexaProfileDraw::mix(base,profileColor("AurexaText"),.12f);
    AurexaProfileDraw::rounded(rect,12.f,edge,edge);
    LLRect inner=rect;inner.stretch(-1);
    AurexaProfileDraw::rounded(inner,11.f,base,base);
}
}
class LLAurexaProfileBanner final : public LLPanel
{
public:
    void setDecoratedBackdrop(bool value) { mDecoratedBackdrop = value; }
    void setShowArtwork(bool value) { mShowArtwork = value; }

    void draw() override
    {
        if (mDecoratedBackdrop)
        {
            drawEquippedBanner();
            LLPanel::draw();
            return;
        }
        const auto base=profileSurface();
        const auto accent=profileColor("AurexaSelected");
        AurexaProfileDraw::rounded(getLocalRect(),14.f,
            AurexaProfileDraw::mix(base,accent,.40f),AurexaProfileDraw::mix(base,accent,.12f));
        // Quiet abstract lines, contained inside the cover. No extra assets or
        // animation required when the account has no equipped decoration.
        LLColor4 line=profileColor("AurexaText");line.mV[3]=.08f;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.color4fv(line.mV);
        for(S32 row=0;row<3;++row)
        {
            gGL.begin(LLRender::LINE_STRIP);
            for(S32 i=0;i<=48;++i)
            {
                const F32 t=F32(i)/48.f;
                gGL.vertex2f(20.f+t*F32(getRect().getWidth()-40),
                    28.f+F32(row)*20.f+std::sin(t*3.14159265f)*38.f);
            }
            gGL.end();
        }
        gGL.color4f(1.f,1.f,1.f,1.f);
        if (mShowArtwork) drawEquippedBanner();
        LLPanel::draw();
    }

private:
    void drawEquippedBanner()
    {
        if (const auto* profile = getParentByType<LLPanelProfileSecondLife>())
            AurexaShop::drawProfile(profile->getAvatarId(), this, this, nullptr);
    }

    bool mDecoratedBackdrop = false;
    bool mShowArtwork = true;
};
class LLAurexaProfilePortrait final : public LLPanel
{
public:
    void setDecoratedBackdrop(bool value) { mDecoratedBackdrop = value; }
    void setBorderEquipped(bool value) { mBorderEquipped = value; }

    void draw() override
    {
        if (!mDecoratedBackdrop && !mBorderEquipped)
        {
            LLRect shadow=getLocalRect();shadow.stretch(3);shadow.translate(0,-2);
            AurexaProfileDraw::rounded(shadow,19.f,LLColor4(0.f,0.f,0.f,.18f),LLColor4(0.f,0.f,0.f,.18f));
            profileCard(getLocalRect());
        }
        LLPanel::draw();
    }

private:
    bool mDecoratedBackdrop = false;
    bool mBorderEquipped = false;
};
class LLAurexaProfileImage final : public LLProfileImageCtrl
{
public:
    // Every XUI-registered widget needs its own parameter-block type.
    // Reusing LLProfileImageCtrl::Params makes registerWidget deliberately crash
    // during static initialization, before normal viewer logging starts.
    struct Params : public LLInitParam::Block<Params, LLProfileImageCtrl::Params> {};
    explicit LLAurexaProfileImage(const Params& p):LLProfileImageCtrl(p) {}
    void setBorderEquipped(bool value) { mBorderEquipped=value; }
    void draw() override
    {
        const auto masked=[this](LLTexture* texture) {
            const auto* profile=getParentByType<LLPanelProfileSecondLife>();
            return mBorderEquipped&&profile&&AurexaShop::drawProfilePortrait(profile->getAvatarId(),getLocalRect(),texture,getDrawContext().mAlpha);
        };
        auto image=getImage();
        if(image.notNull())
        {
            image->addTextureStats(F32(getRect().getWidth()*getRect().getHeight()));
            image->setKnownDrawSize(getRect().getWidth(),getRect().getHeight());
            if(masked(image.get()))return;
            AurexaProfileDraw::rounded(getLocalRect(),10.f,LLColor4::white,LLColor4::white,image,
                AurexaProfileDraw::cover(image->getFullWidth(),image->getFullHeight(),getRect().getWidth(),getRect().getHeight()));
        }
        else if(auto fallback=LLUI::getUIImage("Generic_Person_Large"))
        {
            if(masked(fallback->getImage().get()))return;
            AurexaProfileDraw::rounded(getLocalRect(),10.f,profileColor("AurexaMuted"),profileColor("AurexaMuted"),fallback->getImage());
        }
    }
private:
    bool mBorderEquipped=false;
};
static LLDefaultChildRegistry::Register<LLAurexaProfileImage> t_aurexa_profile_image("aurexa_profile_image");
static LLPanelInjector<LLAurexaProfileBanner> t_aurexa_profile_banner("aurexa_profile_banner");
static LLPanelInjector<LLAurexaProfilePortrait> t_aurexa_profile_portrait("aurexa_profile_portrait");

static LLPanelInjector<LLPanelProfileSecondLife> t_panel_profile_secondlife("panel_profile_secondlife");
static LLPanelInjector<LLPanelProfileWeb> t_panel_web("panel_profile_web");
static LLPanelInjector<LLPanelProfilePicks> t_panel_picks("panel_profile_picks");
static LLPanelInjector<LLPanelProfileFirstLife> t_panel_firstlife("panel_profile_firstlife");
static LLPanelInjector<LLPanelProfileNotes> t_panel_notes("panel_profile_notes");
static LLPanelInjector<LLPanelProfile>          t_panel_profile("panel_profile");

static const std::string PANEL_SECONDLIFE   = "panel_profile_secondlife";
static const std::string PANEL_WEB          = "panel_profile_web";
static const std::string PANEL_PICKS        = "panel_profile_picks";
static const std::string PANEL_CLASSIFIEDS  = "panel_profile_classifieds";
static const std::string PANEL_FIRSTLIFE    = "panel_profile_firstlife";
static const std::string PANEL_NOTES        = "panel_profile_notes";
static const std::string PANEL_PROFILE_VIEW = "panel_profile_view";

static const std::string PROFILE_PROPERTIES_CAP = "AgentProfile";
static const std::string PROFILE_IMAGE_UPLOAD_CAP = "UploadAgentProfileImage";


//////////////////////////////////////////////////////////////////////////

LLUUID post_profile_image(std::string cap_url, const LLSD &first_data, std::string path_to_image, LLHandle<LLPanel> *handle)
{
    LLCore::HttpRequest::policy_t httpPolicy(LLCore::HttpRequest::DEFAULT_POLICY_ID);
    LLCoreHttpUtil::HttpCoroutineAdapter::ptr_t
        httpAdapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("post_profile_image_coro", httpPolicy);
    LLCore::HttpRequest::ptr_t httpRequest = std::make_shared<LLCore::HttpRequest>();
    LLCore::HttpHeaders::ptr_t httpHeaders;

    LLCore::HttpOptions::ptr_t httpOpts = std::make_shared<LLCore::HttpOptions>();
    httpOpts->setFollowRedirects(true);

    // Retry stage-2 upload by re-requesting a fresh one-time uploader capability (up to 3 attempts total)
    const S32 MAX_UPLOAD_RETRIES = 2;
    S32 upload_retry_count = 0;
    LLUUID result_uuid;

    while (upload_retry_count <= MAX_UPLOAD_RETRIES)
    {
        // Stage 1: Request uploader URL
        LLSD result = httpAdapter->postAndSuspend(httpRequest, cap_url, first_data, httpOpts, httpHeaders);

        LLSD httpResults = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS];
        LLCore::HttpStatus status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(httpResults);

        if (!status)
        {
            // todo: notification?
            LL_WARNS("AvatarProperties") << "Failed to get uploader cap " << status.toString() << LL_ENDL;
            return LLUUID::null;
        }

        if (!result.has("uploader"))
        {
            // todo: notification?
            LL_WARNS("AvatarProperties") << "Failed to get uploader cap, response contains no data." << LL_ENDL;
            return LLUUID::null;
        }

        std::string uploader_cap = result["uploader"].asString();
        if (uploader_cap.empty())
        {
            LL_WARNS("AvatarProperties") << "Failed to get uploader cap, cap invalid." << LL_ENDL;
            return LLUUID::null;
        }

        // Stage 2: Upload the image
        LLCore::HttpRequest::ptr_t uploaderhttpRequest = std::make_shared<LLCore::HttpRequest>();
        LLCore::HttpHeaders::ptr_t uploaderhttpHeaders = std::make_shared<LLCore::HttpHeaders>();
        LLCore::HttpOptions::ptr_t uploaderhttpOpts = std::make_shared<LLCore::HttpOptions>();
        S64 length;

        {
            llifstream instream(path_to_image.c_str(), std::iostream::binary | std::iostream::ate);
            if (!instream.is_open())
            {
                LL_WARNS("AvatarProperties") << "Failed to open file " << path_to_image << LL_ENDL;
                return LLUUID::null;
            }
            length = instream.tellg();
        }

        uploaderhttpHeaders->append(HTTP_OUT_HEADER_CONTENT_TYPE, "application/jp2");
        uploaderhttpHeaders->append(HTTP_OUT_HEADER_CONTENT_LENGTH, std::to_string(length));
        uploaderhttpOpts->setFollowRedirects(true);

        result = httpAdapter->postFileAndSuspend(uploaderhttpRequest, uploader_cap, path_to_image, uploaderhttpOpts, uploaderhttpHeaders);

        httpResults = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS];
        status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(httpResults);

        LL_DEBUGS("AvatarProperties") << result << LL_ENDL;

        if (!status)
        {
            if (upload_retry_count < MAX_UPLOAD_RETRIES)
            {
                upload_retry_count++;
                LL_WARNS("AvatarProperties") << "Failed to upload image (attempt " << upload_retry_count
                                             << " of " << (MAX_UPLOAD_RETRIES + 1) << "): " << status.toString()
                                             << ", re-requesting uploader..." << LL_ENDL;
                llcoro::suspendUntilTimeout(1.0f);
                continue;
            }
            else
            {
                LL_WARNS("AvatarProperties") << "Failed to upload image after " << (MAX_UPLOAD_RETRIES + 1)
                                            << " attempts: " << status.toString() << LL_ENDL;
                return LLUUID::null;
            }
        }

        // Todo: should we really repeat if 'complete' not set?
        if (result["state"].asString() != "complete")
        {
            if (upload_retry_count < MAX_UPLOAD_RETRIES)
            {
                upload_retry_count++;
                if (result.has("message"))
                {
                    LL_WARNS("AvatarProperties") << "Failed to upload image, state " << result["state"]
                                                 << " message: " << result["message"] << " (attempt "
                                                 << upload_retry_count << " of " << (MAX_UPLOAD_RETRIES + 1)
                                                 << "), re-requesting uploader..." << LL_ENDL;
                }
                else
                {
                    LL_WARNS("AvatarProperties") << "Failed to upload image (attempt " << upload_retry_count
                                                 << " of " << (MAX_UPLOAD_RETRIES + 1)
                                                 << "), re-requesting uploader..." << LL_ENDL;
                }
                llcoro::suspendUntilTimeout(1.0f);
                continue;
            }
            else
            {
                if (result.has("message"))
                {
                    LL_WARNS("AvatarProperties") << "Failed to upload image after " << (MAX_UPLOAD_RETRIES + 1)
                                                 << " attempts, state " << result["state"]
                                                 << " message: " << result["message"] << LL_ENDL;
                }
                else
                {
                    LL_WARNS("AvatarProperties") << "Failed to upload image after " << (MAX_UPLOAD_RETRIES + 1)
                                                << " attempts" << LL_ENDL;
                }
                return LLUUID::null;
            }
        }

        // Success!
        result_uuid = result["new_asset"].asUUID();
        break;
    }

    return result_uuid;
}

enum EProfileImageType
{
    PROFILE_IMAGE_SL,
    PROFILE_IMAGE_FL,
};

void post_profile_image_coro(std::string cap_url, EProfileImageType type, std::string path_to_image, LLHandle<LLPanel> *handle)
{
    LLSD data;
    switch (type)
    {
    case PROFILE_IMAGE_SL:
        data["profile-image-asset"] = "sl_image_id";
        break;
    case PROFILE_IMAGE_FL:
        data["profile-image-asset"] = "fl_image_id";
        break;
    }

    LLUUID result = post_profile_image(cap_url, data, path_to_image, handle);

    // reset loading indicator
    if (!handle->isDead())
    {
        switch (type)
        {
        case PROFILE_IMAGE_SL:
            {
                LLPanelProfileSecondLife* panel = static_cast<LLPanelProfileSecondLife*>(handle->get());
                if (result.notNull())
                {
                    panel->setProfileImageUploaded(result);
                }
                else
                {
                    // failure, just stop progress indicator
                    panel->setProfileImageUploading(false);
                }
                break;
            }
        case PROFILE_IMAGE_FL:
            {
                LLPanelProfileFirstLife* panel = static_cast<LLPanelProfileFirstLife*>(handle->get());
                if (result.notNull())
                {
                    panel->setProfileImageUploaded(result);
                }
                else
                {
                    // failure, just stop progress indicator
                    panel->setProfileImageUploading(false);
                }
                break;
            }
        }
    }

    if (type == PROFILE_IMAGE_SL && result.notNull())
    {
        LLAvatarIconIDCache::getInstance()->add(gAgentID, result);
        // Should trigger callbacks in icon controls
        LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(gAgentID);
    }

    // Cleanup
    LLFile::remove(path_to_image);
    delete handle;
}

//////////////////////////////////////////////////////////////////////////
// LLProfileHandler

class LLProfileHandler : public LLCommandHandler
{
public:
    // requires trusted browser to trigger
    LLProfileHandler() : LLCommandHandler("profile", UNTRUSTED_THROTTLE) { }

    bool handle(const LLSD& params,
                const LLSD& query_map,
                const std::string& grid,
                LLMediaCtrl* web)
    {
        if (params.size() < 1) return false;
        std::string agent_name = params[0];
        LL_INFOS() << "Profile, agent_name " << agent_name << LL_ENDL;
        std::string url = getProfileURL(agent_name);
        LLWeb::loadURLInternal(url);

        return true;
    }
};
LLProfileHandler gProfileHandler;


//////////////////////////////////////////////////////////////////////////
// LLAgentHandler

class LLAgentHandler : public LLCommandHandler
{
public:
    // requires trusted browser to trigger
    LLAgentHandler() : LLCommandHandler("agent", UNTRUSTED_THROTTLE) { }

    virtual bool canHandleUntrusted(
        const LLSD& params,
        const LLSD& query_map,
        LLMediaCtrl* web,
        const std::string& nav_type)
    {
        if (params.size() < 2)
        {
            return true; // don't block, will fail later
        }

        if (nav_type == NAV_TYPE_CLICKED
            || nav_type == NAV_TYPE_EXTERNAL)
        {
            return true;
        }

        const std::string verb = params[1].asString();
        if (verb == "about" || verb == "inspect" || verb == "reportAbuse")
        {
            return true;
        }
        return false;
    }

    bool handle(const LLSD& params,
                const LLSD& query_map,
                const std::string& grid,
                LLMediaCtrl* web)
    {
        if (params.size() < 2) return false;
        LLUUID avatar_id;
        if (!avatar_id.set(params[0], false))
        {
            return false;
        }

        const std::string verb = params[1].asString();
        if (verb == "about" || verb == "mention")
        {
            LLAvatarActions::showProfile(avatar_id);
            return true;
        }

        if (verb == "inspect")
        {
            LLFloaterReg::showInstance("inspect_avatar", LLSD().with("avatar_id", avatar_id));
            return true;
        }

        if (verb == "im")
        {
            LLAvatarActions::startIM(avatar_id);
            return true;
        }

        if (verb == "pay")
        {
            if (!LLUI::getInstance()->mSettingGroups["config"]->getBOOL("EnableAvatarPay"))
            {
                LLNotificationsUtil::add("NoAvatarPay", LLSD(), LLSD(), std::string("SwitchToStandardSkinAndQuit"));
                return true;
            }

            LLAvatarActions::pay(avatar_id);
            return true;
        }

        if (verb == "offerteleport")
        {
            LLAvatarActions::offerTeleport(avatar_id);
            return true;
        }

        if (verb == "requestfriend")
        {
            LLAvatarActions::requestFriendshipDialog(avatar_id);
            return true;
        }

        if (verb == "removefriend")
        {
            LLAvatarActions::removeFriendDialog(avatar_id);
            return true;
        }

        if (verb == "mute")
        {
            if (! LLAvatarActions::isBlocked(avatar_id))
            {
                LLAvatarActions::toggleBlock(avatar_id);
            }
            return true;
        }

        if (verb == "unmute")
        {
            if (LLAvatarActions::isBlocked(avatar_id))
            {
                LLAvatarActions::toggleBlock(avatar_id);
            }
            return true;
        }

        if (verb == "block")
        {
            if (params.size() > 2)
            {
                const std::string object_name = LLURI::unescape(params[2].asString());
                LLMute mute(avatar_id, object_name, LLMute::OBJECT);
                LLMuteList::getInstance()->add(mute);
                LLPanelBlockedList::showPanelAndSelect(mute.mID);
            }
            return true;
        }

        if (verb == "unblock")
        {
            if (params.size() > 2)
            {
                const std::string object_name = params[2].asString();
                LLMute mute(avatar_id, object_name, LLMute::OBJECT);
                LLMuteList::getInstance()->remove(mute);
            }
            return true;
        }

        // reportAbuse is here due to convoluted avatar handling
        // in LLScrollListCtrl and LLTextBase
        if (verb == "reportAbuse" && web == NULL)
        {
            LLAvatarName av_name;
            if (LLAvatarNameCache::get(avatar_id, &av_name))
            {
                LLFloaterReporter::showFromAvatar(avatar_id, av_name.getCompleteName());
            }
            else
            {
                LLFloaterReporter::showFromAvatar(avatar_id, "not avaliable");
            }
            return true;
        }
        return false;
    }
};
LLAgentHandler gAgentHandler;


///----------------------------------------------------------------------------
/// LLFloaterProfilePermissions
///----------------------------------------------------------------------------

class LLFloaterProfilePermissions
    : public LLFloater
    , public LLFriendObserver
{
public:
    LLFloaterProfilePermissions(LLView * owner, const LLUUID &avatar_id);
    ~LLFloaterProfilePermissions();
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    void changed(U32 mask) override; // LLFriendObserver

    void onAvatarNameCache(const LLUUID& agent_id, const LLAvatarName& av_name);
    bool hasUnsavedChanges() { return mHasUnsavedPermChanges; }

    void onApplyRights();

private:
    void fillRightsData();
    void rightsConfirmationCallback(const LLSD& notification, const LLSD& response);
    void confirmModifyRights(bool grant);
    void onCommitSeeOnlineRights();
    void onCommitEditRights();
    void onCancel();

    LLTextBase*         mDescription;
    LLCheckBoxCtrl*     mOnlineStatus;
    LLCheckBoxCtrl*     mMapRights;
    LLCheckBoxCtrl*     mEditObjectRights;
    LLButton*           mOkBtn;
    LLButton*           mCancelBtn;

    LLUUID              mAvatarID;
    F32                 mContextConeOpacity;
    bool                mHasUnsavedPermChanges;
    LLHandle<LLView>    mOwnerHandle;

    boost::signals2::connection mAvatarNameCacheConnection;
};

LLFloaterProfilePermissions::LLFloaterProfilePermissions(LLView * owner, const LLUUID &avatar_id)
    : LLFloater(LLSD())
    , mAvatarID(avatar_id)
    , mContextConeOpacity(0.0f)
    , mHasUnsavedPermChanges(false)
    , mOwnerHandle(owner->getHandle())
{
    buildFromFile("floater_profile_permissions.xml");
}

LLFloaterProfilePermissions::~LLFloaterProfilePermissions()
{
    mAvatarNameCacheConnection.disconnect();
    if (mAvatarID.notNull())
    {
        LLAvatarTracker::instance().removeParticularFriendObserver(mAvatarID, this);
    }
}

bool LLFloaterProfilePermissions::postBuild()
{
    mDescription = getChild<LLTextBase>("perm_description");
    mOnlineStatus = getChild<LLCheckBoxCtrl>("online_check");
    mMapRights = getChild<LLCheckBoxCtrl>("map_check");
    mEditObjectRights = getChild<LLCheckBoxCtrl>("objects_check");
    mOkBtn = getChild<LLButton>("perms_btn_ok");
    mCancelBtn = getChild<LLButton>("perms_btn_cancel");

    mOnlineStatus->setCommitCallback([this](LLUICtrl*, void*) { onCommitSeeOnlineRights(); }, nullptr);
    mMapRights->setCommitCallback([this](LLUICtrl*, void*) { mHasUnsavedPermChanges = true; }, nullptr);
    mEditObjectRights->setCommitCallback([this](LLUICtrl*, void*) { onCommitEditRights(); }, nullptr);
    mOkBtn->setCommitCallback([this](LLUICtrl*, void*) { onApplyRights(); }, nullptr);
    mCancelBtn->setCommitCallback([this](LLUICtrl*, void*) { onCancel(); }, nullptr);

    return true;
}

void LLFloaterProfilePermissions::onOpen(const LLSD& key)
{
    if (LLAvatarActions::isFriend(mAvatarID))
    {
        LLAvatarTracker::instance().addParticularFriendObserver(mAvatarID, this);
        fillRightsData();
    }

    mCancelBtn->setFocus(true);

    mAvatarNameCacheConnection = LLAvatarNameCache::get(mAvatarID, boost::bind(&LLFloaterProfilePermissions::onAvatarNameCache, this, _1, _2));
}

void LLFloaterProfilePermissions::draw()
{
    // drawFrustum
    LLView *owner = mOwnerHandle.get();
    static LLCachedControl<F32> max_opacity(gSavedSettings, "PickerContextOpacity", 0.4f);
    drawConeToOwner(mContextConeOpacity, max_opacity, owner);
    LLFloater::draw();
}

void LLFloaterProfilePermissions::changed(U32 mask)
{
    if (mask != LLFriendObserver::ONLINE)
    {
        fillRightsData();
    }
}

void LLFloaterProfilePermissions::onAvatarNameCache(const LLUUID& agent_id, const LLAvatarName& av_name)
{
    mAvatarNameCacheConnection.disconnect();

    LLStringUtil::format_map_t args;
    args["[AGENT_NAME]"] = av_name.getDisplayName();
    std::string descritpion = getString("description_string", args);
    mDescription->setValue(descritpion);
}

void LLFloaterProfilePermissions::fillRightsData()
{
    const LLRelationship* relation = LLAvatarTracker::instance().getBuddyInfo(mAvatarID);
    // If true - we are viewing friend's profile, enable check boxes and set values.
    if (relation)
    {
        S32 rights = relation->getRightsGrantedTo();

        bool see_online = LLRelationship::GRANT_ONLINE_STATUS & rights;
        mOnlineStatus->setValue(see_online);
        mMapRights->setEnabled(see_online);
        mMapRights->setValue(LLRelationship::GRANT_MAP_LOCATION & rights);
        mEditObjectRights->setValue(LLRelationship::GRANT_MODIFY_OBJECTS & rights);
    }
    else
    {
        closeFloater();
        LL_INFOS("ProfilePermissions") << "Floater closing since agent is no longer a friend" << LL_ENDL;
    }
}

void LLFloaterProfilePermissions::rightsConfirmationCallback(const LLSD& notification,
    const LLSD& response)
{
    S32 option = LLNotificationsUtil::getSelectedOption(notification, response);
    if (option != 0) // canceled
    {
        mEditObjectRights->setValue(!mEditObjectRights->getValue().asBoolean());
    }
    else
    {
        mHasUnsavedPermChanges = true;
    }
}

void LLFloaterProfilePermissions::confirmModifyRights(bool grant)
{
    LLSD args;
    args["NAME"] = LLSLURL("agent", mAvatarID, "completename").getSLURLString();
    LLNotificationsUtil::add(grant ? "GrantModifyRights" : "RevokeModifyRights", args, LLSD(),
        boost::bind(&LLFloaterProfilePermissions::rightsConfirmationCallback, this, _1, _2));
}

void LLFloaterProfilePermissions::onCommitSeeOnlineRights()
{
    bool see_online = mOnlineStatus->getValue().asBoolean();
    mMapRights->setEnabled(see_online);
    if (see_online)
    {
        const LLRelationship* relation = LLAvatarTracker::instance().getBuddyInfo(mAvatarID);
        if (relation)
        {
            S32 rights = relation->getRightsGrantedTo();
            mMapRights->setValue(LLRelationship::GRANT_MAP_LOCATION & rights);
        }
        else
        {
            closeFloater();
            LL_INFOS("ProfilePermissions") << "Floater closing since agent is no longer a friend" << LL_ENDL;
        }
    }
    else
    {
        mMapRights->setValue(false);
    }
    mHasUnsavedPermChanges = true;
}

void LLFloaterProfilePermissions::onCommitEditRights()
{
    const LLRelationship* buddy_relationship = LLAvatarTracker::instance().getBuddyInfo(mAvatarID);

    if (!buddy_relationship)
    {
        LL_WARNS("ProfilePermissions") << "Trying to modify rights for non-friend avatar. Closing floater." << LL_ENDL;
        closeFloater();
        return;
    }

    bool allow_modify_objects = mEditObjectRights->getValue().asBoolean();

    // if modify objects checkbox clicked
    if (buddy_relationship->isRightGrantedTo(
        LLRelationship::GRANT_MODIFY_OBJECTS) != allow_modify_objects)
    {
        confirmModifyRights(allow_modify_objects);
    }
}

void LLFloaterProfilePermissions::onApplyRights()
{
    const LLRelationship* buddy_relationship = LLAvatarTracker::instance().getBuddyInfo(mAvatarID);

    if (!buddy_relationship)
    {
        LL_WARNS("ProfilePermissions") << "Trying to modify rights for non-friend avatar. Skipped." << LL_ENDL;
        return;
    }

    S32 rights = 0;

    if (mOnlineStatus->getValue().asBoolean())
    {
        rights |= LLRelationship::GRANT_ONLINE_STATUS;
    }
    if (mMapRights->getValue().asBoolean())
    {
        rights |= LLRelationship::GRANT_MAP_LOCATION;
    }
    if (mEditObjectRights->getValue().asBoolean())
    {
        rights |= LLRelationship::GRANT_MODIFY_OBJECTS;
    }

    LLAvatarPropertiesProcessor::getInstance()->sendFriendRights(mAvatarID, rights);

    closeFloater();
}

void LLFloaterProfilePermissions::onCancel()
{
    closeFloater();
}

//////////////////////////////////////////////////////////////////////////
// LLPanelProfileSecondLife

LLPanelProfileSecondLife::LLPanelProfileSecondLife()
    : LLPanelProfilePropertiesProcessorTab()
    , mAvatarNameCacheConnection()
    , mHasUnsavedDescriptionChanges(false)
    , mWaitingForImageUpload(false)
    , mAllowPublish(false)
    , mHideAge(false)
    , mAllowEdit(true)
{
}

LLPanelProfileSecondLife::~LLPanelProfileSecondLife()
{
    if (getAvatarId().notNull())
    {
        LLAvatarTracker::instance().removeParticularFriendObserver(getAvatarId(), this);
    }

    LLVoiceClient::removeObserver((LLVoiceClientStatusObserver*)this);

    if (mAvatarNameCacheConnection.connected())
    {
        mAvatarNameCacheConnection.disconnect();
    }
    if (mMenuNameCacheConnection.connected())
    {
        mMenuNameCacheConnection.disconnect();
    }
}

bool LLPanelProfileSecondLife::postBuild()
{
    mLayeredProfile = gSavedSettings.getBOOL("AeloRedesignedProfile");
    if (mLayeredProfile)
    {
        auto* body = getChild<LLPanel>("profile_body");
        for (const char* section : {"activity_above", "about_panel", "about_buttons_panel", "activity_below",
                                    "groups_panel", "activity_bottom", "aurexa_details", "settings_panel",
                                    "aurexa_toggle_details"})
        {
            auto* child = getChild<LLView>(section);
            body->addChild(child);
            child->setFollowsNone();
        }
        getChild<LLView>("main_stack")->setVisible(false);
        getChild<LLScrollContainer>("profile_body_scroll")->setVisible(true);
        getChild<LLLineEditor>("display_name")->setFont(LLFontGL::getFontSansSerifHuge());
        getChild<LLTextBox>("profile_about_reading")->setParseHTML(true);
        getChild<LLTextBox>("profile_activity_category")->setFont(LLFontGL::getFontSansSerifBold());
        auto* primary = getChild<LLButton>("aurexa_primary");
        primary->setImageColor(LLUIColorTable::instance().getColor("AurexaSelected"));
        primary->setColor(LLUIColorTable::instance().getColor("AurexaSelectedInk"));
        auto* details = getChild<LLButton>("aurexa_toggle_details");
        details->setHAlign(LLFontGL::LEFT);
        details->setLeftHPad(14);
    }
    mGroupList              = getChild<LLGroupList>("group_list");
    mShowInSearchCombo      = getChild<LLComboBox>("show_in_search");
    mHideAgeCombo           = getChild<LLComboBox>("hide_age");
    mSecondLifePic          = getChild<LLProfileImageCtrl>("2nd_life_pic");
    mSecondLifePicLayout    = getChild<LLPanel>("image_panel");
    mDescriptionEdit        = getChild<LLTextEditor>("sl_description_edit");
    mAgentActionMenuButton  = getChild<LLMenuButton>("agent_actions_menu");
    mSaveDescriptionChanges = getChild<LLButton>("save_description_changes");
    mDiscardDescriptionChanges = getChild<LLButton>("discard_description_changes");
    mCanSeeOnlineIcon       = getChild<LLIconCtrl>("can_see_online");
    mCantSeeOnlineIcon      = getChild<LLIconCtrl>("cant_see_online");
    mCanSeeOnMapIcon        = getChild<LLIconCtrl>("can_see_on_map");
    mCantSeeOnMapIcon       = getChild<LLIconCtrl>("cant_see_on_map");
    mCanEditObjectsIcon     = getChild<LLIconCtrl>("can_edit_objects");
    mCantEditObjectsIcon    = getChild<LLIconCtrl>("cant_edit_objects");

    mShowInSearchCombo->setCommitCallback([this](LLUICtrl*, void*) { onShowInSearchCallback(); }, nullptr);
    mHideAgeCombo->setCommitCallback([this](LLUICtrl*, void*) { onHideAgeCallback(); }, nullptr);
    mGroupList->setDoubleClickCallback([this](LLUICtrl*, S32 x, S32 y, MASK mask) { LLPanelProfileSecondLife::openGroupProfile(); });
    mGroupList->setReturnCallback([this](LLUICtrl*, const LLSD&) { LLPanelProfileSecondLife::openGroupProfile(); });
    mSaveDescriptionChanges->setCommitCallback([this](LLUICtrl*, void*) { onSaveDescriptionChanges(); }, nullptr);
    mDiscardDescriptionChanges->setCommitCallback([this](LLUICtrl*, void*) { onDiscardDescriptionChanges(); }, nullptr);
    mDescriptionEdit->setKeystrokeCallback([this](LLTextEditor* caller) { onSetDescriptionDirty(); });

    mCanSeeOnlineIcon->setMouseUpCallback([this](LLUICtrl*, S32 x, S32 y, MASK mask) { onShowAgentPermissionsDialog(); });
    mCantSeeOnlineIcon->setMouseUpCallback([this](LLUICtrl*, S32 x, S32 y, MASK mask) { onShowAgentPermissionsDialog(); });
    mCanSeeOnMapIcon->setMouseUpCallback([this](LLUICtrl*, S32 x, S32 y, MASK mask) { onShowAgentPermissionsDialog(); });
    mCantSeeOnMapIcon->setMouseUpCallback([this](LLUICtrl*, S32 x, S32 y, MASK mask) { onShowAgentPermissionsDialog(); });
    mCanEditObjectsIcon->setMouseUpCallback([this](LLUICtrl*, S32 x, S32 y, MASK mask) { onShowAgentPermissionsDialog(); });
    mCantEditObjectsIcon->setMouseUpCallback([this](LLUICtrl*, S32 x, S32 y, MASK mask) { onShowAgentPermissionsDialog(); });
    mSecondLifePic->setMouseUpCallback([this](LLUICtrl*, S32 x, S32 y, MASK mask) { onShowAgentProfileTexture(); });
    getChild<LLButton>("aurexa_primary")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (getSelfProfile())
        {
            if (mAllowEdit)
            {
                if (mLayeredProfile)
                {
                    setShowcaseAboutEditing(true);
                    LLRect editorRect;
                    mDescriptionEdit->localRectToOtherView(mDescriptionEdit->getLocalRect(), &editorRect, getChild<LLPanel>("profile_body"));
                    getChild<LLScrollContainer>("profile_body_scroll")->scrollToShowRect(editorRect);
                    mDescriptionEdit->setFocus(true);
                    return;
                }
                getChild<LLPanel>("aurexa_details")->setVisible(false);
                childSetVisible("about_panel",true);childSetVisible("groups_panel",true);
                childSetVisible("about_buttons_panel",true);
                getChild<LLButton>("aurexa_toggle_details")->setToggleState(false);
                mDescriptionEdit->setFocus(true);
            }
        }
        else LLAvatarActions::startIM(getAvatarId());
    });
    getChild<LLButton>("aurexa_decorate")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (!getSelfProfile())
        {
            AurexaSocial::toggleFavorite(getAvatarId());
            getChild<LLButton>("aurexa_decorate")->setLabel(AurexaSocial::favorite(getAvatarId()) ? "Unfavorite" : "Favorite");
            LLVOAvatar::invalidateNameTag(getAvatarId());
            return;
        }
        AurexaStickers::open();
    });
    getChild<LLButton>("aelo_activity")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (getAvatarId().notNull() && AurexaShop::socialAvailable())
            LLFloaterReg::showInstance("rp_activity", LLSD(getAvatarId()));
    });
    getChild<LLButton>("profile_readable_mode")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const bool plainByDefault = gSavedSettings.getS32("AeloProfileAppearance") >= 2;
        mProfileAppearance = profileAppearance() == 2 ? (plainByDefault ? 0 : -1) : 2;
    });
    getChild<LLButton>("profile_offer_teleport")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (onEnableMenu("offer_teleport")) onCommitMenu("offer_teleport");
    });
    getChild<LLButton>("profile_activity_options")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (getAvatarId().notNull() && AurexaShop::socialAvailable())
            LLFloaterReg::showInstance("rp_activity", LLSD(getAvatarId()));
    });
    getChild<LLButton>("profile_activity_join")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        RPSocial::requestWatch(getAvatarId());
    });
    getChild<LLButton>("profile_activity_spotify")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const auto card = RPSocial::profileActivity(getAvatarId());
        if (!card.spotifyTrack.empty()) LLWeb::loadURLExternal("https://open.spotify.com/track/" + card.spotifyTrack);
    });
    getChild<LLButton>("aurexa_toggle_details")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (mLayeredProfile)
        {
            mExpandProfileDetails = !mExpandProfileDetails;
            layoutShowcase();
            return;
        }
        auto* details = getChild<LLPanel>("aurexa_details");
        const bool visible = !details->getVisible();
        details->setVisible(visible);
        childSetVisible("about_panel",!visible);childSetVisible("groups_panel",!visible);
        childSetVisible("about_buttons_panel",!visible && mHasUnsavedDescriptionChanges);
        getChild<LLButton>("aurexa_toggle_details")->setToggleState(visible);
    });
    getChild<LLButton>("profile_about_more")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        mExpandProfileAbout = !mExpandProfileAbout;
        layoutShowcase();
    });
    getChild<LLButton>("profile_groups_more")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        mShowAllProfileGroups = !mShowAllProfileGroups;
        if (!mShowAllProfileGroups) getChild<LLLineEditor>("profile_groups_search")->clear();
        refreshShowcaseGroups();
    });
    getChild<LLLineEditor>("profile_groups_search")->setKeystrokeCallback([this](LLLineEditor*, void*) {
        refreshShowcaseGroups();
    }, nullptr);


    return true;
}

void LLPanelProfileSecondLife::onOpen(const LLSD& key)
{
    LLPanelProfileTab::onOpen(key);

    resetData();
    mProfileAppearance = -1;
    mHideProfileStickers = false;
    if (!getSelfProfile())
        for (const auto& entry : llsd::inArray(gSavedPerAccountSettings.getLLSD("AeloHiddenProfileStickers")))
            if (entry.asUUID() == getAvatarId()) { mHideProfileStickers = true; break; }
    if (mLayeredProfile)
    {
        if (auto* floater = getParentByType<LLFloater>())
        {
            floater->setResizeLimits(600, 560);
            if (gFloaterView) gFloaterView->adjustToFitScreen(floater, false, true);
        }
    }

    LLUUID avatar_id = getAvatarId();

    bool own_profile = getSelfProfile();
    bool allow_edit = own_profile && mAllowEdit;

    mGroupList->setShowNone(false);

    childSetVisible("settings_panel", allow_edit);
    childSetVisible("about_buttons_panel", false);
    childSetVisible("about_panel", true);
    childSetVisible("groups_panel", true);
    childSetVisible("aurexa_decorate", true);
    getChild<LLButton>("aurexa_decorate")->setLabel(own_profile ? "Decorate" : AurexaSocial::favorite(getAvatarId()) ? "Unfavorite" : "Favorite");
    getChild<LLButton>("aurexa_decorate")->setToolTip(LLStringExplicit(own_profile ? "Decorate your profile" : "Private favorite on this account; no notification is sent"));
    childSetVisible("aurexa_details", false);
    getChild<LLButton>("aurexa_toggle_details")->setToggleState(false);
    getChild<LLButton>("aurexa_primary")->setLabel(own_profile ? "Edit Profile" : "Message");
    getChild<LLButton>("aurexa_primary")->setEnabled(!own_profile || allow_edit);
    updateAurexaLayout();


    if (allow_edit)
    {
        // Group list control cannot toggle ForAgent loading
        // Less than ideal, but viewing own profile via search is edge case
        mGroupList->enableForAgent(false);
    }

    // Init menu, menu needs to be created in scope of a registar to work correctly.
    LLUICtrl::CommitCallbackRegistry::ScopedRegistrar commit;
    commit.add("Profile.Commit", [this](LLUICtrl*, const LLSD& userdata) { onCommitMenu(userdata); });

    LLUICtrl::EnableCallbackRegistry::ScopedRegistrar enable;
    enable.add("Profile.EnableItem", [this](LLUICtrl*, const LLSD& userdata) { return onEnableMenu(userdata); });
    enable.add("Profile.CheckItem", [this](LLUICtrl*, const LLSD& userdata) { return onCheckMenu(userdata); });

    if (own_profile)
    {
        mAgentActionMenuButton->setMenu("menu_profile_self.xml", LLMenuButton::MP_BOTTOM_RIGHT);
    }
    else
    {
        // Todo: use PeopleContextMenu instead?
        mAgentActionMenuButton->setMenu("menu_profile_other.xml", LLMenuButton::MP_BOTTOM_RIGHT);
    }

    mDescriptionEdit->setParseHTML(!allow_edit);

    if (!own_profile)
    {
        mVoiceStatus = LLAvatarActions::canCall() && (LLAvatarActions::isFriend(avatar_id) ? LLAvatarTracker::instance().isBuddyOnline(avatar_id) : true);
        updateOnlineStatus();
        fillRightsData();
    }

    mAvatarNameCacheConnection = LLAvatarNameCache::get(getAvatarId(), boost::bind(&LLPanelProfileSecondLife::onAvatarNameCache, this, _1, _2));
}


bool LLPanelProfileSecondLife::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop,
                                          EDragAndDropType cargo_type,
                                          void* cargo_data,
                                          EAcceptance* accept,
                                          std::string& tooltip_msg)
{
    // Try children first
    if (LLPanelProfileTab::handleDragAndDrop(x, y, mask, drop, cargo_type, cargo_data, accept, tooltip_msg)
        && *accept != ACCEPT_NO)
    {
        return true;
    }

    // No point sharing with own profile
    if (getSelfProfile())
    {
        return false;
    }

    // Exclude fields that look like they are editable.
    S32 child_x = 0;
    S32 child_y = 0;
    if (localPointToOtherView(x, y, &child_x, &child_y, mDescriptionEdit)
        && mDescriptionEdit->pointInView(child_x, child_y))
    {
        return false;
    }

    if (localPointToOtherView(x, y, &child_x, &child_y, mGroupList)
        && mGroupList->pointInView(child_x, child_y))
    {
        return false;
    }

    // Share
    LLToolDragAndDrop::handleGiveDragAndDrop(getAvatarId(),
                                             LLUUID::null,
                                             drop,
                                             cargo_type,
                                             cargo_data,
                                             accept);
    return true;
}

void LLPanelProfileSecondLife::refreshName()
{
    if (!mAvatarNameCacheConnection.connected())
    {
        mAvatarNameCacheConnection = LLAvatarNameCache::get(getAvatarId(), boost::bind(&LLPanelProfileSecondLife::onAvatarNameCache, this, _1, _2));
    }
}

void LLPanelProfileSecondLife::resetData()
{
    resetLoading();

    // Set default image and 1:1 dimensions for it
    mSecondLifePic->setValue(LLUUID());

    LLRect imageRect = mSecondLifePicLayout->getRect();
    mSecondLifePicLayout->reshape(imageRect.getWidth(), imageRect.getWidth());

    setDescriptionText(LLStringUtil::null);
    mGroups.clear();
    mGroupList->setGroups(mGroups);
    if (mLayeredProfile)
    {
        mShowcaseGroups.clear();
        mShowAllProfileGroups = mExpandProfileAbout = mEditProfileAbout = mExpandProfileDetails = false;
        getChild<LLLineEditor>("profile_groups_search")->clear();
        refreshShowcaseGroups();
    }

    bool own_profile = getSelfProfile();
    mCanSeeOnlineIcon->setVisible(false);
    mCantSeeOnlineIcon->setVisible(!own_profile);
    mCanSeeOnMapIcon->setVisible(false);
    mCantSeeOnMapIcon->setVisible(!own_profile);
    mCanEditObjectsIcon->setVisible(false);
    mCantEditObjectsIcon->setVisible(!own_profile);

    mCanSeeOnlineIcon->setEnabled(false);
    mCantSeeOnlineIcon->setEnabled(false);
    mCanSeeOnMapIcon->setEnabled(false);
    mCantSeeOnMapIcon->setEnabled(false);
    mCanEditObjectsIcon->setEnabled(false);
    mCantEditObjectsIcon->setEnabled(false);

    childSetVisible("partner_layout", false);
    childSetVisible("badge_layout", false);
    childSetVisible("partner_spacer_layout", true);
}

void LLPanelProfileSecondLife::processProperties(void* data, EAvatarProcessorType type)
{
    if (APT_PROPERTIES == type)
    {
        LLAvatarData* avatar_data = static_cast<LLAvatarData*>(data);
        if (avatar_data && getAvatarId() == avatar_data->avatar_id)
        {
            processProfileProperties(avatar_data);
        }
    }
}

void LLPanelProfileSecondLife::processProfileProperties(const LLAvatarData* avatar_data)
{
    const LLRelationship* relationship = LLAvatarTracker::instance().getBuddyInfo(getAvatarId());
    if ((relationship != NULL || gAgent.isGodlike()) && !getSelfProfile())
    {
        // Relies onto friend observer to get information about online status updates.
        // Once SL-17506 gets implemented, condition might need to become:
        // (gAgent.isGodlike() || isRightGrantedFrom || flags & AVATAR_ONLINE)
        processOnlineStatus(relationship != NULL,
                            gAgent.isGodlike() || relationship->isRightGrantedFrom(LLRelationship::GRANT_ONLINE_STATUS),
                            (avatar_data->flags & AVATAR_ONLINE));
    }

    fillCommonData(avatar_data);

    fillPartnerData(avatar_data);

    fillAccountStatus(avatar_data);

    LLAvatarData::group_list_t::const_iterator it = avatar_data->group_list.begin();
    const LLAvatarData::group_list_t::const_iterator it_end = avatar_data->group_list.end();

    for (; it_end != it; ++it)
    {
        LLAvatarData::LLGroupData group_data = *it;
        mGroups[group_data.group_name] = group_data.group_id;
    }

    mGroupList->setGroups(mGroups);
    if (mLayeredProfile)
    {
        mShowcaseGroups.assign(avatar_data->group_list.begin(), avatar_data->group_list.end());
        std::stable_sort(mShowcaseGroups.begin(), mShowcaseGroups.end(), [](const auto& a, const auto& b) {
            return LLStringUtil::compareInsensitive(a.group_name, b.group_name) < 0;
        });
        refreshShowcaseGroups();
    }

    setLoaded();
}

void LLPanelProfileSecondLife::openGroupProfile()
{
    LLUUID group_id = mGroupList->getSelectedUUID();
    LLGroupActions::show(group_id);
}

void LLPanelProfileSecondLife::onAvatarNameCache(const LLUUID& agent_id, const LLAvatarName& av_name)
{
    mAvatarNameCacheConnection.disconnect();
    getChild<LLUICtrl>("display_name")->setValue(av_name.getDisplayName());
    getChild<LLUICtrl>("user_name")->setValue(av_name.getAccountName());
}

void LLPanelProfileSecondLife::setProfileImageUploading(bool loading)
{
    LLLoadingIndicator* indicator = getChild<LLLoadingIndicator>("image_upload_indicator");
    indicator->setVisible(loading);
    if (loading)
    {
        indicator->start();
    }
    else
    {
        indicator->stop();
    }
    mWaitingForImageUpload = loading;
}

void LLPanelProfileSecondLife::setProfileImageUploaded(const LLUUID &image_asset_id)
{
    mSecondLifePic->setValue(image_asset_id);

    LLFloater *floater = mFloaterProfileTextureHandle.get();
    if (floater)
    {
        LLFloaterProfileTexture * texture_view = dynamic_cast<LLFloaterProfileTexture*>(floater);
        texture_view->loadAsset(mSecondLifePic->getImageAssetId());
    }

    setProfileImageUploading(false);
}

bool LLPanelProfileSecondLife::hasUnsavedChanges()
{
    LLFloater *floater = mFloaterPermissionsHandle.get();
    if (floater)
    {
        LLFloaterProfilePermissions* perm = dynamic_cast<LLFloaterProfilePermissions*>(floater);
        if (perm && perm->hasUnsavedChanges())
        {
            return true;
        }
    }
    // if floater
    return mHasUnsavedDescriptionChanges;
}

void LLPanelProfileSecondLife::commitUnsavedChanges()
{
    LLFloater *floater = mFloaterPermissionsHandle.get();
    if (floater)
    {
        LLFloaterProfilePermissions* perm = dynamic_cast<LLFloaterProfilePermissions*>(floater);
        if (perm && perm->hasUnsavedChanges())
        {
            perm->onApplyRights();
        }
    }
    if (mHasUnsavedDescriptionChanges)
    {
        onSaveDescriptionChanges();
    }
}

void LLPanelProfileSecondLife::fillCommonData(const LLAvatarData* avatar_data)
{
    // Refresh avatar id in cache with new info to prevent re-requests
    // and to make sure icons in text will be up to date
    LLAvatarIconIDCache::getInstance()->add(avatar_data->avatar_id, avatar_data->image_id);

    fillAgeData(avatar_data);

    setDescriptionText(avatar_data->about_text);

    mSecondLifePic->setValue(avatar_data->image_id);

    if (getSelfProfile())
    {
        mAllowPublish = avatar_data->flags & AVATAR_ALLOW_PUBLISH;
        mShowInSearchCombo->setValue(mAllowPublish ? LLSD::Integer(1) : LLSD::Integer(0));
    }
}

void LLPanelProfileSecondLife::fillPartnerData(const LLAvatarData* avatar_data)
{
    LLTextBox* partner_text_ctrl = getChild<LLTextBox>("partner_link");
    if (avatar_data->partner_id.notNull())
    {
        childSetVisible("partner_layout", true);
        LLStringUtil::format_map_t args;
        args["[LINK]"] = LLSLURL("agent", avatar_data->partner_id, "inspect").getSLURLString();
        std::string partner_text = getString("partner_text", args);
        partner_text_ctrl->setText(partner_text);
    }
    else
    {
        childSetVisible("partner_layout", false);
    }
}

void LLPanelProfileSecondLife::fillAccountStatus(const LLAvatarData* avatar_data)
{
    LLStringUtil::format_map_t args;
    args["[ACCTTYPE]"] = LLAvatarPropertiesProcessor::accountType(avatar_data);
    args["[PAYMENTINFO]"] = LLAvatarPropertiesProcessor::paymentInfo(avatar_data);

    std::string caption_text = getString("CaptionTextAcctInfo", args);
    getChild<LLUICtrl>("account_info")->setValue(caption_text);

    constexpr S32 LINDEN_EMPLOYEE_INDEX = 3;
    LLDate sl_release;
    sl_release.fromYMDHMS(2003, 6, 23, 0, 0, 0);
    std::string customer_lower = avatar_data->customer_type;
    LLStringUtil::toLower(customer_lower);
    if (avatar_data->caption_index == LINDEN_EMPLOYEE_INDEX)
    {
        getChild<LLUICtrl>("badge_icon")->setValue("Profile_Badge_Linden");
        getChild<LLUICtrl>("badge_text")->setValue(getString("BadgeLinden"));
        childSetVisible("badge_layout", true);
        childSetVisible("partner_spacer_layout", false);
    }
    else if (avatar_data->born_on < sl_release)
    {
        getChild<LLUICtrl>("badge_icon")->setValue("Profile_Badge_Beta");
        getChild<LLUICtrl>("badge_text")->setValue(getString("BadgeBeta"));
        childSetVisible("badge_layout", true);
        childSetVisible("partner_spacer_layout", false);
    }
    else if (customer_lower == "beta_lifetime")
    {
        getChild<LLUICtrl>("badge_icon")->setValue("Profile_Badge_Beta_Lifetime");
        getChild<LLUICtrl>("badge_text")->setValue(getString("BadgeBetaLifetime"));
        childSetVisible("badge_layout", true);
        childSetVisible("partner_spacer_layout", false);
    }
    else if (customer_lower == "lifetime")
    {
        getChild<LLUICtrl>("badge_icon")->setValue("Profile_Badge_Lifetime");
        getChild<LLUICtrl>("badge_text")->setValue(getString("BadgeLifetime"));
        childSetVisible("badge_layout", true);
        childSetVisible("partner_spacer_layout", false);
    }
    else if (customer_lower == "secondlifetime_premium")
    {
        getChild<LLUICtrl>("badge_icon")->setValue("Profile_Badge_Premium_Lifetime");
        getChild<LLUICtrl>("badge_text")->setValue(getString("BadgePremiumLifetime"));
        childSetVisible("badge_layout", true);
        childSetVisible("partner_spacer_layout", false);
    }
    else if (customer_lower == "secondlifetime_premium_plus")
    {
        getChild<LLUICtrl>("badge_icon")->setValue("Profile_Badge_Pplus_Lifetime");
        getChild<LLUICtrl>("badge_text")->setValue(getString("BadgePremiumPlusLifetime"));
        childSetVisible("badge_layout", true);
        childSetVisible("partner_spacer_layout", false);
    }
    else
    {
        childSetVisible("badge_layout", false);
        childSetVisible("partner_spacer_layout", true);
    }
}

void LLPanelProfileSecondLife::fillRightsData()
{
    if (getSelfProfile())
    {
        return;
    }

    const LLRelationship* relation = LLAvatarTracker::instance().getBuddyInfo(getAvatarId());
    // If true - we are viewing friend's profile, enable check boxes and set values.
    if (relation)
    {
        const S32 rights = relation->getRightsGrantedTo();
        bool can_see_online = LLRelationship::GRANT_ONLINE_STATUS & rights;
        bool can_see_on_map = LLRelationship::GRANT_MAP_LOCATION & rights;
        bool can_edit_objects = LLRelationship::GRANT_MODIFY_OBJECTS & rights;

        mCanSeeOnlineIcon->setVisible(can_see_online);
        mCantSeeOnlineIcon->setVisible(!can_see_online);
        mCanSeeOnMapIcon->setVisible(can_see_on_map);
        mCantSeeOnMapIcon->setVisible(!can_see_on_map);
        mCanEditObjectsIcon->setVisible(can_edit_objects);
        mCantEditObjectsIcon->setVisible(!can_edit_objects);

        mCanSeeOnlineIcon->setEnabled(true);
        mCantSeeOnlineIcon->setEnabled(true);
        mCanSeeOnMapIcon->setEnabled(true);
        mCantSeeOnMapIcon->setEnabled(true);
        mCanEditObjectsIcon->setEnabled(true);
        mCantEditObjectsIcon->setEnabled(true);
    }
    else
    {
        mCanSeeOnlineIcon->setVisible(false);
        mCantSeeOnlineIcon->setVisible(false);
        mCanSeeOnMapIcon->setVisible(false);
        mCantSeeOnMapIcon->setVisible(false);
        mCanEditObjectsIcon->setVisible(false);
        mCantEditObjectsIcon->setVisible(false);
    }
}

void LLPanelProfileSecondLife::fillAgeData(const LLAvatarData* avatar_data)
{
    // Date from server comes already converted to stl timezone,
    // so display it as an UTC + 0
    bool hide_age = avatar_data->hide_age && !getSelfProfile();
    std::string name_and_date = getString(hide_age ? "date_format_short" : "date_format_full");
    LLSD args_name;
    args_name["datetime"] = (S32)avatar_data->born_on.secondsSinceEpoch();
    LLStringUtil::format(name_and_date, args_name);
    getChild<LLUICtrl>("sl_birth_date")->setValue(name_and_date);

    LLUICtrl* userAgeCtrl = getChild<LLUICtrl>("user_age");
    if (hide_age)
    {
        userAgeCtrl->setVisible(false);
    }
    else
    {
        std::string register_date = getString("age_format");
        LLSD args_age;
        args_age["[AGE]"] = LLDateUtil::ageFromDate(avatar_data->born_on, LLDate::now());
        LLStringUtil::format(register_date, args_age);
        userAgeCtrl->setValue(register_date);
    }

    bool showHideAgeCombo = false;
    if (getSelfProfile())
    {
        if (LLAvatarPropertiesProcessor::getInstance()->isHideAgeSupportedByServer())
        {
            F64 birth = avatar_data->born_on.secondsSinceEpoch();
            F64 now = LLDate::now().secondsSinceEpoch();
            if (now - birth > 365 * 24 * 60 * 60)
            {
                mHideAge = avatar_data->hide_age;
                mHideAgeCombo->setValue(mHideAge);
                showHideAgeCombo = true;
            }
        }
    }
    mHideAgeCombo->setVisible(showHideAgeCombo);
    childSetVisible("aurexa_age_label", showHideAgeCombo);
    updateAurexaLayout();
}

void LLPanelProfileSecondLife::onImageLoaded(bool success, LLViewerFetchedTexture *imagep)
{
    // Keep the card geometry stable. The profile-only image control crops to
    // fill without stretching; clicking still opens the original full image.
    (void)success; (void)imagep;

}

// virtual, called by LLAvatarTracker
void LLPanelProfileSecondLife::changed(U32 mask)
{
    updateOnlineStatus();
    if (mask != LLFriendObserver::ONLINE)
    {
        fillRightsData();
    }
}

// virtual, called by LLVoiceClient
void LLPanelProfileSecondLife::onChange(EStatusType status, const LLSD& channelInfo, bool proximal)
{
    if(status == STATUS_JOINING || status == STATUS_LEFT_CHANNEL)
    {
        return;
    }

    mVoiceStatus = LLAvatarActions::canCall() && (LLAvatarActions::isFriend(getAvatarId()) ? LLAvatarTracker::instance().isBuddyOnline(getAvatarId()) : true);
}

void LLPanelProfileSecondLife::setAvatarId(const LLUUID& avatar_id)
{
    if (avatar_id.notNull())
    {
        if (getAvatarId().notNull())
        {
            LLAvatarTracker::instance().removeParticularFriendObserver(getAvatarId(), this);
        }

        LLPanelProfilePropertiesProcessorTab::setAvatarId(avatar_id);

        if (LLAvatarActions::isFriend(getAvatarId()))
        {
            LLAvatarTracker::instance().addParticularFriendObserver(getAvatarId(), this);
        }
    }
}

// method was disabled according to EXT-2022. Re-enabled & improved according to EXT-3880
void LLPanelProfileSecondLife::updateOnlineStatus()
{
    const LLRelationship* relationship = LLAvatarTracker::instance().getBuddyInfo(getAvatarId());
    if (relationship)
    {
        // For friend let check if he allowed me to see his status
        bool online = relationship->isOnline();
        bool perm_granted = relationship->isRightGrantedFrom(LLRelationship::GRANT_ONLINE_STATUS);
        processOnlineStatus(true, perm_granted, online);
    }
    else
    {
        childSetVisible("friend_layout", false);
        childSetVisible("online_layout", false);
        childSetVisible("offline_layout", false);
    }
}

void LLPanelProfileSecondLife::processOnlineStatus(bool is_friend, bool show_online, bool online)
{
    childSetVisible("friend_layout", is_friend);
    childSetVisible("online_layout", online && show_online);
    childSetVisible("offline_layout", !online && show_online);
}

void LLPanelProfileSecondLife::setLoaded()
{
    LLPanelProfileTab::setLoaded();

    if (getSelfProfile())
    {
        mShowInSearchCombo->setEnabled(true);
        if (mHideAgeCombo->getVisible())
        {
            mHideAgeCombo->setEnabled(true);
        }
        mDescriptionEdit->setEnabled(mAllowEdit);
    }
}


class LLProfileImagePicker : public LLFilePickerThread
{
public:
    LLProfileImagePicker(EProfileImageType type, LLHandle<LLPanel> *handle);
    ~LLProfileImagePicker();
    void notify(const std::vector<std::string>& filenames) override;

private:
    LLHandle<LLPanel> *mHandle;
    EProfileImageType mType;
};

LLProfileImagePicker::LLProfileImagePicker(EProfileImageType type, LLHandle<LLPanel> *handle)
    : LLFilePickerThread(LLFilePicker::FFLOAD_IMAGE),
    mHandle(handle),
    mType(type)
{
}

LLProfileImagePicker::~LLProfileImagePicker()
{
    delete mHandle;
}

void LLProfileImagePicker::notify(const std::vector<std::string>& filenames)
{
    if (mHandle->isDead())
    {
        return;
    }
    if (filenames.empty())
    {
        return;
    }
    std::string file_path = filenames[0];
    if (file_path.empty())
    {
        return;
    }

    // generate a temp texture file for coroutine
    std::string temp_file = gDirUtilp->getTempFilename();
    U32 codec = LLImageBase::getCodecFromExtension(gDirUtilp->getExtension(file_path));
    constexpr S32 MAX_DIM = 256;
    if (!LLViewerTextureList::createUploadFile(file_path, temp_file, codec, MAX_DIM))
    {
        LLSD notif_args;
        notif_args["REASON"] = LLImage::getLastThreadError().c_str();
        LLNotificationsUtil::add("CannotUploadTexture", notif_args);
        LL_WARNS("AvatarProperties") << "Failed to upload profile image of type " << (S32)mType << ", " << notif_args["REASON"].asString() << LL_ENDL;
        return;
    }

    std::string cap_url = gAgent.getRegionCapability(PROFILE_IMAGE_UPLOAD_CAP);
    if (cap_url.empty())
    {
        LLSD args;
        args["CAPABILITY"] = PROFILE_IMAGE_UPLOAD_CAP;
        LLNotificationsUtil::add("RegionCapabilityRequestError", args);
        LL_WARNS("AvatarProperties") << "Failed to upload profile image of type " << (S32)mType << ", no cap found" << LL_ENDL;
        return;
    }

    switch (mType)
    {
    case PROFILE_IMAGE_SL:
        {
            LLPanelProfileSecondLife* panel = static_cast<LLPanelProfileSecondLife*>(mHandle->get());
            panel->setProfileImageUploading(true);
        }
        break;
    case PROFILE_IMAGE_FL:
        {
            LLPanelProfileFirstLife* panel = static_cast<LLPanelProfileFirstLife*>(mHandle->get());
            panel->setProfileImageUploading(true);
        }
        break;
    }

    LLCoros::instance().launch("postAgentUserImageCoro",
        boost::bind(post_profile_image_coro, cap_url, mType, temp_file, mHandle));

    mHandle = nullptr; // transferred to post_profile_image_coro
}

void LLPanelProfileSecondLife::onCommitMenu(const LLSD& userdata)
{
    const std::string item_name = userdata.asString();
    const LLUUID agent_id = getAvatarId();
    // todo: consider moving this into LLAvatarActions::onCommit(name, id)
    // and making all other flaoters, like people menu do the same
    if (item_name == "hide_profile_stickers")
    {
        if (agent_id.isNull() || getSelfProfile()) return;
        LLSD hidden = LLSD::emptyArray();
        mHideProfileStickers = !mHideProfileStickers;
        if (mHideProfileStickers) hidden.append(agent_id);
        for (const auto& entry : llsd::inArray(gSavedPerAccountSettings.getLLSD("AeloHiddenProfileStickers")))
        {
            if (hidden.size() == 512) break;
            if (entry.asUUID() != agent_id) hidden.append(entry);
        }
        gSavedPerAccountSettings.setLLSD("AeloHiddenProfileStickers", hidden);
    }
    else if (item_name == "im")
    {
        LLAvatarActions::startIM(agent_id);
    }
    else if (item_name == "offer_teleport")
    {
        LLAvatarActions::offerTeleport(agent_id);
    }
    else if (item_name == "request_teleport")
    {
        LLAvatarActions::teleportRequest(agent_id);
    }
    else if (item_name == "voice_call")
    {
        LLAvatarActions::startCall(agent_id);
    }
    else if (item_name == "chat_history")
    {
        LLAvatarActions::viewChatHistory(agent_id);
    }
    else if (item_name == "add_friend")
    {
        LLAvatarActions::requestFriendshipDialog(agent_id);
    }
    else if (item_name == "remove_friend")
    {
        LLAvatarActions::removeFriendDialog(agent_id);
    }
    else if (item_name == "invite_to_group")
    {
        LLAvatarActions::inviteToGroup(agent_id);
    }
    else if (item_name == "can_show_on_map")
    {
        LLAvatarActions::showOnMap(agent_id);
    }
    else if (item_name == "share")
    {
        LLAvatarActions::share(agent_id);
    }
    else if (item_name == "pay")
    {
        LLAvatarActions::pay(agent_id);
    }
    else if (item_name == "toggle_block_agent")
    {
        LLAvatarActions::toggleBlock(agent_id);
    }
    else if (item_name == "copy_user_id")
    {
        LLWString wstr = utf8str_to_wstring(getAvatarId().asString());
        LLClipboard::instance().copyToClipboard(wstr, 0, static_cast<S32>(wstr.size()));
    }
    else if (item_name == "agent_permissions")
    {
        onShowAgentPermissionsDialog();
    }
    else if (item_name == "copy_display_name"
        || item_name == "copy_username")
    {
        LLAvatarName av_name;
        if (!LLAvatarNameCache::get(getAvatarId(), &av_name))
        {
            // shouldn't happen, option is supposed to be invisible while name is fetching
            LL_WARNS() << "Failed to get agent data" << LL_ENDL;
            return;
        }
        LLWString wstr;
        if (item_name == "copy_display_name")
        {
            wstr = utf8str_to_wstring(av_name.getDisplayName(true));
        }
        else if (item_name == "copy_username")
        {
            wstr = utf8str_to_wstring(av_name.getUserName());
        }
        LLClipboard::instance().copyToClipboard(wstr, 0, static_cast<S32>(wstr.size()));
    }
    else if (item_name == "edit_display_name")
    {
        mMenuNameCacheConnection = LLAvatarNameCache::get(getAvatarId(), boost::bind(&LLPanelProfileSecondLife::onAvatarNameCacheSetName, this, _1, _2));
        LLFirstUse::setDisplayName(false);
    }
    else if (item_name == "edit_partner")
    {
        std::string url = "https://[GRID]/my/account/partners.php";
        LLSD subs;
        url = LLWeb::expandURLSubstitutions(url, subs);
        LLUrlAction::openURL(url);
    }
    else if (item_name == "upload_photo")
    {
        (new LLProfileImagePicker(PROFILE_IMAGE_SL, new LLHandle<LLPanel>(LLPanel::getHandle())))->getFile();

        LLFloater* floaterp = mFloaterTexturePickerHandle.get();
        if (floaterp)
        {
            floaterp->closeFloater();
        }
    }
    else if (item_name == "change_photo")
    {
        onShowTexturePicker();
    }
    else if (item_name == "remove_photo")
    {
        onCommitProfileImage(LLUUID::null);

        LLFloater* floaterp = mFloaterTexturePickerHandle.get();
        if (floaterp)
        {
            floaterp->closeFloater();
        }
    }
}

bool LLPanelProfileSecondLife::onEnableMenu(const LLSD& userdata)
{
    const std::string item_name = userdata.asString();
    const LLUUID agent_id = getAvatarId();
    if (item_name == "hide_profile_stickers")
        return AurexaStickers::freePlacement() && agent_id.notNull() && !getSelfProfile();
    if (item_name == "offer_teleport" || item_name == "request_teleport")
    {
        return LLAvatarActions::canOfferTeleport(agent_id);
    }
    else if (item_name == "voice_call")
    {
        return mVoiceStatus;
    }
    else if (item_name == "chat_history")
    {
        return LLLogChat::isTranscriptExist(agent_id);
    }
    else if (item_name == "add_friend")
    {
        return !LLAvatarActions::isFriend(agent_id);
    }
    else if (item_name == "remove_friend")
    {
        return LLAvatarActions::isFriend(agent_id);
    }
    else if (item_name == "can_show_on_map")
    {
        return (LLAvatarTracker::instance().isBuddyOnline(agent_id) && is_agent_mappable(agent_id))
        || gAgent.isGodlike();
    }
    else if (item_name == "toggle_block_agent")
    {
        return LLAvatarActions::canBlock(agent_id);
    }
    else if (item_name == "agent_permissions")
    {
        return LLAvatarActions::isFriend(agent_id);
    }
    else if (item_name == "copy_display_name"
        || item_name == "copy_username")
    {
        return !mAvatarNameCacheConnection.connected();
    }
    else if (item_name == "upload_photo"
        || item_name == "change_photo")
    {
        std::string cap_url = gAgent.getRegionCapability(PROFILE_IMAGE_UPLOAD_CAP);
        return !cap_url.empty() && !mWaitingForImageUpload && getIsLoaded();
    }
    else if (item_name == "remove_photo")
    {
        std::string cap_url = gAgent.getRegionCapability(PROFILE_PROPERTIES_CAP);
        return mSecondLifePic->getImageAssetId().notNull() && !cap_url.empty() && !mWaitingForImageUpload && getIsLoaded();
    }

    return false;
}

bool LLPanelProfileSecondLife::onCheckMenu(const LLSD& userdata)
{
    const std::string item_name = userdata.asString();
    const LLUUID agent_id = getAvatarId();
    if (item_name == "hide_profile_stickers") return mHideProfileStickers;
    if (item_name == "toggle_block_agent")
    {
        return LLAvatarActions::isBlocked(agent_id);
    }
    return false;
}

void LLPanelProfileSecondLife::onAvatarNameCacheSetName(const LLUUID& agent_id, const LLAvatarName& av_name)
{
    if (av_name.getDisplayName().empty())
    {
        // something is wrong, tell user to try again later
        LLNotificationsUtil::add("SetDisplayNameFailedGeneric");
        return;
    }

    LL_INFOS("LegacyProfile") << "name-change now " << LLDate::now() << " next_update "
        << LLDate(av_name.mNextUpdate) << LL_ENDL;
    F64 now_secs = LLDate::now().secondsSinceEpoch();

    if (now_secs < av_name.mNextUpdate)
    {
        // if the update time is more than a year in the future, it means updates have been blocked
        // show a more general message
        static const S32 YEAR = 60*60*24*365;
        if (now_secs + YEAR < av_name.mNextUpdate)
        {
            LLNotificationsUtil::add("SetDisplayNameBlocked");
            return;
        }
    }

    LLFloaterReg::showInstance("display_name");
}

void LLPanelProfileSecondLife::setDescriptionText(const std::string &text)
{
    mSaveDescriptionChanges->setEnabled(false);
    mDiscardDescriptionChanges->setEnabled(false);
    mHasUnsavedDescriptionChanges = false;

    mDescriptionText = text;
    mDescriptionEdit->setValue(mDescriptionText);
    mDescriptionEdit->setLabel(std::string(getSelfProfile() ? "Tell people a little about yourself." : "No bio added yet."));
    childSetVisible("about_buttons_panel",false);
    if (mLayeredProfile)
    {
        getChild<LLTextBox>("profile_about_reading")->setText(mDescriptionText.empty() ? "No bio added yet." : mDescriptionText);
        layoutShowcase();
    }
}

void LLPanelProfileSecondLife::onSetDescriptionDirty()
{
    mSaveDescriptionChanges->setEnabled(true);
    mDiscardDescriptionChanges->setEnabled(true);
    mHasUnsavedDescriptionChanges = true;
    childSetVisible("about_buttons_panel",true);
}

void LLPanelProfileSecondLife::onShowInSearchCallback()
{
    bool value = mShowInSearchCombo->getValue().asInteger();
    if (value == mAllowPublish)
        return;

    mAllowPublish = value;
    saveAgentUserInfoCoro("allow_publish", value);
}

void LLPanelProfileSecondLife::onHideAgeCallback()
{
    bool value = mHideAgeCombo->getValue().asInteger();
    if (value == mHideAge)
        return;

    mHideAge = value;
    saveAgentUserInfoCoro("hide_age", value);
}

void LLPanelProfileSecondLife::onSaveDescriptionChanges()
{
    mDescriptionText = mDescriptionEdit->getValue().asString();
    saveAgentUserInfoCoro("sl_about_text", mDescriptionText);

    mSaveDescriptionChanges->setEnabled(false);
    mDiscardDescriptionChanges->setEnabled(false);
    mHasUnsavedDescriptionChanges = false;
    childSetVisible("about_buttons_panel",false);
    if (mLayeredProfile)
    {
        getChild<LLTextBox>("profile_about_reading")->setText(mDescriptionText.empty() ? "No bio added yet." : mDescriptionText);
        setShowcaseAboutEditing(false);
    }
}

void LLPanelProfileSecondLife::onDiscardDescriptionChanges()
{
    setDescriptionText(mDescriptionText);
    if (mLayeredProfile) setShowcaseAboutEditing(false);
}

void LLPanelProfileSecondLife::onShowAgentPermissionsDialog()
{
    LLFloater* floater = mFloaterPermissionsHandle.get();
    if (!floater)
    {
        LLFloater* parent_floater = gFloaterView->getParentFloater(this);
        if (parent_floater)
        {
            LLFloaterProfilePermissions * perms = new LLFloaterProfilePermissions(parent_floater, getAvatarId());
            mFloaterPermissionsHandle = perms->getHandle();
            perms->openFloater();
            perms->setVisibleAndFrontmost(true);

            parent_floater->addDependentFloater(mFloaterPermissionsHandle);
        }
    }
    else // already open
    {
        floater->setMinimized(false);
        floater->setVisibleAndFrontmost(true);
    }
}

void LLPanelProfileSecondLife::onShowAgentProfileTexture()
{
    if (!getIsLoaded())
    {
        return;
    }

    LLFloater* floater = mFloaterProfileTextureHandle.get();
    if (!floater)
    {
        LLFloater* parent_floater = gFloaterView->getParentFloater(this);
        if (parent_floater)
        {
            LLFloaterProfileTexture * texture_view = new LLFloaterProfileTexture(parent_floater);
            mFloaterProfileTextureHandle = texture_view->getHandle();
            if (mSecondLifePic->getImageAssetId().notNull())
            {
                texture_view->loadAsset(mSecondLifePic->getImageAssetId());
            }
            else
            {
                texture_view->resetAsset();
            }
            texture_view->openFloater();
            texture_view->setVisibleAndFrontmost(true);

            parent_floater->addDependentFloater(mFloaterProfileTextureHandle);
        }
    }
    else // already open
    {
        LLFloaterProfileTexture * texture_view = dynamic_cast<LLFloaterProfileTexture*>(floater);
        texture_view->setMinimized(false);
        texture_view->setVisibleAndFrontmost(true);
        if (mSecondLifePic->getImageAssetId().notNull())
        {
            texture_view->loadAsset(mSecondLifePic->getImageAssetId());
        }
        else
        {
            texture_view->resetAsset();
        }
    }
}

void LLPanelProfileSecondLife::onShowTexturePicker()
{
    LLFloater* floaterp = mFloaterTexturePickerHandle.get();

    // Show the dialog
    if (!floaterp)
    {
        LLFloater* parent_floater = gFloaterView->getParentFloater(this);
        if (parent_floater)
        {
            // because inventory construction is somewhat slow
            getWindow()->setCursor(UI_CURSOR_WAIT);
            LLFloaterTexturePicker* texture_floaterp = new LLFloaterTexturePicker(
                this,
                mSecondLifePic->getImageAssetId(),
                LLUUID::null,
                mSecondLifePic->getImageAssetId(),
                false,
                false,
                "SELECT PHOTO",
                PERM_NONE,
                PERM_NONE,
                false,
                NULL,
                PICK_TEXTURE);

            mFloaterTexturePickerHandle = texture_floaterp->getHandle();

            texture_floaterp->setOnFloaterCommitCallback([this](LLTextureCtrl::ETexturePickOp op, LLPickerSource source, const LLUUID& asset_id, const LLUUID&, const LLUUID&)
            {
                if (op == LLTextureCtrl::TEXTURE_SELECT)
                {
                    onCommitProfileImage(asset_id);
                }
            });
            texture_floaterp->setLocalTextureEnabled(false);
            texture_floaterp->setBakeTextureEnabled(false);
            texture_floaterp->setCanApply(false, true, false);

            parent_floater->addDependentFloater(mFloaterTexturePickerHandle);

            texture_floaterp->openFloater();
            texture_floaterp->setFocus(true);
        }
    }
    else
    {
        floaterp->setMinimized(false);
        floaterp->setVisibleAndFrontmost(true);
    }
}

void LLPanelProfileSecondLife::onCommitProfileImage(const LLUUID& id)
{
    if (mSecondLifePic->getImageAssetId() == id)
        return;

    std::function<void(bool)> callback = [id](bool result)
    {
        if (result)
        {
            LLAvatarIconIDCache::getInstance()->add(gAgentID, id);
            // Should trigger callbacks in icon controls (or request Legacy)
            LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(gAgentID);
        }
    };

    if (!saveAgentUserInfoCoro("sl_image_id", id, callback))
        return;

    mSecondLifePic->setValue(id);

    LLFloater* floater = mFloaterProfileTextureHandle.get();
    if (floater)
    {
        LLFloaterProfileTexture* texture_view = dynamic_cast<LLFloaterProfileTexture*>(floater);
        if (texture_view)
        {
            if (id.isNull())
            {
                texture_view->resetAsset();
            }
            else
            {
                texture_view->loadAsset(id);
            }
        }
    }
}

//////////////////////////////////////////////////////////////////////////
// LLPanelProfileWeb

LLPanelProfileWeb::LLPanelProfileWeb()
 : LLPanelProfileTab()
 , mWebBrowser(nullptr)
 , mAvatarNameCacheConnection()
 , mFirstNavigate(false)
{
}

LLPanelProfileWeb::~LLPanelProfileWeb()
{
    if (mAvatarNameCacheConnection.connected())
    {
        mAvatarNameCacheConnection.disconnect();
    }
}

void LLPanelProfileWeb::onOpen(const LLSD& key)
{
    LLPanelProfileTab::onOpen(key);

    resetData();

    mAvatarNameCacheConnection = LLAvatarNameCache::get(getAvatarId(), boost::bind(&LLPanelProfileWeb::onAvatarNameCache, this, _1, _2));
}

bool LLPanelProfileWeb::postBuild()
{
    mWebBrowser = getChild<LLMediaCtrl>("profile_html");
    mWebBrowser->addObserver(this);
    mWebBrowser->setHomePageUrl("about:blank");

    return true;
}

void LLPanelProfileWeb::resetData()
{
    mWebBrowser->navigateHome();
}

void LLPanelProfileWeb::updateData()
{
    LLUUID avatar_id = getAvatarId();
    if (!getStarted() && avatar_id.notNull() && !mURLWebProfile.empty())
    {
        setIsLoading();

        mWebBrowser->setVisible(true);
        mPerformanceTimer.start();
        mWebBrowser->navigateTo(mURLWebProfile, HTTP_CONTENT_TEXT_HTML);
    }
}

void LLPanelProfileWeb::onAvatarNameCache(const LLUUID& agent_id, const LLAvatarName& av_name)
{
    mAvatarNameCacheConnection.disconnect();

    std::string username = av_name.getAccountName();
    if (username.empty())
    {
        username = LLCacheName::buildUsername(av_name.getDisplayName());
    }
    else
    {
        LLStringUtil::replaceChar(username, ' ', '.');
    }

    mURLWebProfile = getProfileURL(username, true);
    if (mURLWebProfile.empty())
    {
        return;
    }

    //if the tab was opened before name was resolved, load the panel now
    updateData();
}

void LLPanelProfileWeb::onCommitLoad(LLUICtrl* ctrl)
{
    if (!mURLHome.empty())
    {
        LLSD::String valstr = ctrl->getValue().asString();
        if (valstr.empty())
        {
            mWebBrowser->setVisible(true);
            mPerformanceTimer.start();
            mWebBrowser->navigateTo( mURLHome, HTTP_CONTENT_TEXT_HTML );
        }
        else if (valstr == "popout")
        {
            // open in viewer's browser, new window
            LLWeb::loadURLInternal(mURLHome);
        }
        else if (valstr == "external")
        {
            // open in external browser
            LLWeb::loadURLExternal(mURLHome);
        }
    }
}

void LLPanelProfileWeb::handleMediaEvent(LLPluginClassMedia* self, EMediaEvent event)
{
    switch(event)
    {
        case MEDIA_EVENT_STATUS_TEXT_CHANGED:
            childSetValue("status_text", LLSD( self->getStatusText() ) );
        break;

        case MEDIA_EVENT_NAVIGATE_BEGIN:
        {
            if (mFirstNavigate)
            {
                mFirstNavigate = false;
            }
            else
            {
                mPerformanceTimer.start();
            }
        }
        break;

        case MEDIA_EVENT_NAVIGATE_COMPLETE:
        {
            LLStringUtil::format_map_t args;
            args["[TIME]"] = llformat("%.2f", mPerformanceTimer.getElapsedTimeF32());
            childSetValue("status_text", LLSD( getString("LoadTime", args)) );

            setLoaded();
        }
        break;

        default:
            // Having a default case makes the compiler happy.
        break;
    }
}


//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////

LLPanelProfileFirstLife::LLPanelProfileFirstLife()
 : LLPanelProfilePropertiesProcessorTab()
 , mHasUnsavedChanges(false)
{
}

LLPanelProfileFirstLife::~LLPanelProfileFirstLife()
{
}

bool LLPanelProfileFirstLife::postBuild()
{
    mDescriptionEdit = getChild<LLTextEditor>("fl_description_edit");
    mPicture = getChild<LLProfileImageCtrl>("real_world_pic");

    mUploadPhoto = getChild<LLButton>("fl_upload_image");
    mChangePhoto = getChild<LLButton>("fl_change_image");
    mRemovePhoto = getChild<LLButton>("fl_remove_image");
    mSaveChanges = getChild<LLButton>("fl_save_changes");
    mDiscardChanges = getChild<LLButton>("fl_discard_changes");

    mUploadPhoto->setCommitCallback([this](LLUICtrl*, void*) { onUploadPhoto(); }, nullptr);
    mChangePhoto->setCommitCallback([this](LLUICtrl*, void*) { onChangePhoto(); }, nullptr);
    mRemovePhoto->setCommitCallback([this](LLUICtrl*, void*) { onRemovePhoto(); }, nullptr);
    mSaveChanges->setCommitCallback([this](LLUICtrl*, void*) { onSaveDescriptionChanges(); }, nullptr);
    mDiscardChanges->setCommitCallback([this](LLUICtrl*, void*) { onDiscardDescriptionChanges(); }, nullptr);
    mDescriptionEdit->setKeystrokeCallback([this](LLTextEditor* caller) { onSetDescriptionDirty(); });

    return true;
}

void LLPanelProfileFirstLife::onOpen(const LLSD& key)
{
    LLPanelProfileTab::onOpen(key);

    if (!getSelfProfile())
    {
        // Otherwise as the only focusable element it will be selected
        mDescriptionEdit->setTabStop(false);
    }

    resetData();
}

void LLPanelProfileFirstLife::setProfileImageUploading(bool loading)
{
    mUploadPhoto->setEnabled(!loading);
    mChangePhoto->setEnabled(!loading);
    mRemovePhoto->setEnabled(!loading && mPicture->getImageAssetId().notNull());

    LLLoadingIndicator* indicator = getChild<LLLoadingIndicator>("image_upload_indicator");
    indicator->setVisible(loading);
    if (loading)
    {
        indicator->start();
    }
    else
    {
        indicator->stop();
    }
}

void LLPanelProfileFirstLife::setProfileImageUploaded(const LLUUID &image_asset_id)
{
    mPicture->setValue(image_asset_id);
    setProfileImageUploading(false);
}

void LLPanelProfileFirstLife::commitUnsavedChanges()
{
    if (mHasUnsavedChanges)
    {
        onSaveDescriptionChanges();
    }
}

void LLPanelProfileFirstLife::onUploadPhoto()
{
    (new LLProfileImagePicker(PROFILE_IMAGE_FL, new LLHandle<LLPanel>(LLPanel::getHandle())))->getFile();

    LLFloater* floaterp = mFloaterTexturePickerHandle.get();
    if (floaterp)
    {
        floaterp->closeFloater();
    }
}

void LLPanelProfileFirstLife::onChangePhoto()
{
    LLFloater* floaterp = mFloaterTexturePickerHandle.get();

    // Show the dialog
    if (!floaterp)
    {
        LLFloater* parent_floater = gFloaterView->getParentFloater(this);
        if (parent_floater)
        {
            // because inventory construction is somewhat slow
            getWindow()->setCursor(UI_CURSOR_WAIT);
            LLFloaterTexturePicker* texture_floaterp = new LLFloaterTexturePicker(
                this,
                mPicture->getImageAssetId(),
                LLUUID::null,
                mPicture->getImageAssetId(),
                false,
                false,
                "SELECT PHOTO",
                PERM_NONE,
                PERM_NONE,
                false,
                NULL,
                PICK_TEXTURE);

            mFloaterTexturePickerHandle = texture_floaterp->getHandle();

            texture_floaterp->setOnFloaterCommitCallback([this](LLTextureCtrl::ETexturePickOp op, LLPickerSource source, const LLUUID& asset_id, const LLUUID&, const LLUUID&)
            {
                if (op == LLTextureCtrl::TEXTURE_SELECT)
                {
                    onCommitPhoto(asset_id);
                }
            });
            texture_floaterp->setLocalTextureEnabled(false);
            texture_floaterp->setBakeTextureEnabled(false);
            texture_floaterp->setCanApply(false, true, false);

            parent_floater->addDependentFloater(mFloaterTexturePickerHandle);

            texture_floaterp->openFloater();
            texture_floaterp->setFocus(true);
        }
    }
    else
    {
        floaterp->setMinimized(false);
        floaterp->setVisibleAndFrontmost(true);
    }
}

void LLPanelProfileFirstLife::onRemovePhoto()
{
    onCommitPhoto(LLUUID::null);

    LLFloater* floaterp = mFloaterTexturePickerHandle.get();
    if (floaterp)
    {
        floaterp->closeFloater();
    }
}

void LLPanelProfileFirstLife::onCommitPhoto(const LLUUID& id)
{
    if (mPicture->getImageAssetId()  == id)
        return;

    if (!saveAgentUserInfoCoro("fl_image_id", id))
        return;

    mPicture->setValue(id);

    mRemovePhoto->setEnabled(id.notNull());
}

void LLPanelProfileFirstLife::setDescriptionText(const std::string &text)
{
    mSaveChanges->setEnabled(false);
    mDiscardChanges->setEnabled(false);
    mHasUnsavedChanges = false;

    mCurrentDescription = text;
    mDescriptionEdit->setValue(mCurrentDescription);
}

void LLPanelProfileFirstLife::onSetDescriptionDirty()
{
    mSaveChanges->setEnabled(true);
    mDiscardChanges->setEnabled(true);
    mHasUnsavedChanges = true;
}

void LLPanelProfileFirstLife::onSaveDescriptionChanges()
{
    mCurrentDescription = mDescriptionEdit->getValue().asString();
    saveAgentUserInfoCoro("fl_about_text", mCurrentDescription);

    mSaveChanges->setEnabled(false);
    mDiscardChanges->setEnabled(false);
    mHasUnsavedChanges = false;
}

void LLPanelProfileFirstLife::onDiscardDescriptionChanges()
{
    setDescriptionText(mCurrentDescription);
}

void LLPanelProfileFirstLife::processProperties(void* data, EAvatarProcessorType type)
{
    if (APT_PROPERTIES == type)
    {
        LLAvatarData* avatar_data = static_cast<LLAvatarData*>(data);
        if (avatar_data && getAvatarId() == avatar_data->avatar_id)
        {
            processProperties(avatar_data);
        }
    }
}

void LLPanelProfileFirstLife::processProperties(const LLAvatarData* avatar_data)
{
    setDescriptionText(avatar_data->fl_about_text);

    mPicture->setValue(avatar_data->fl_image_id);

    setLoaded();
}

void LLPanelProfileFirstLife::resetData()
{
    setDescriptionText(std::string());
    mPicture->setValue(LLUUID::null);

    mUploadPhoto->setVisible(getSelfProfile());
    mChangePhoto->setVisible(getSelfProfile());
    mRemovePhoto->setVisible(getSelfProfile());
    mSaveChanges->setVisible(getSelfProfile());
    mDiscardChanges->setVisible(getSelfProfile());
}

void LLPanelProfileFirstLife::setLoaded()
{
    LLPanelProfileTab::setLoaded();

    if (getSelfProfile())
    {
        mDescriptionEdit->setEnabled(true);
        mPicture->setEnabled(true);
        mRemovePhoto->setEnabled(mPicture->getImageAssetId().notNull());
    }
}

//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////

LLPanelProfileNotes::LLPanelProfileNotes()
: LLPanelProfilePropertiesProcessorTab()
 , mHasUnsavedChanges(false)
{

}

LLPanelProfileNotes::~LLPanelProfileNotes()
{
}

void LLPanelProfileNotes::commitUnsavedChanges()
{
    if (mHasUnsavedChanges)
    {
        onSaveNotesChanges();
    }
}

bool LLPanelProfileNotes::postBuild()
{
    mNotesEditor = getChild<LLTextEditor>("notes_edit");
    mSaveChanges = getChild<LLButton>("notes_save_changes");
    mDiscardChanges = getChild<LLButton>("notes_discard_changes");

    mSaveChanges->setCommitCallback([this](LLUICtrl*, void*) { onSaveNotesChanges(); }, nullptr);
    mDiscardChanges->setCommitCallback([this](LLUICtrl*, void*) { onDiscardNotesChanges(); }, nullptr);
    mNotesEditor->setKeystrokeCallback([this](LLTextEditor* caller) { onSetNotesDirty(); });

    return true;
}

void LLPanelProfileNotes::onOpen(const LLSD& key)
{
    LLPanelProfileTab::onOpen(key);

    resetData();
}

void LLPanelProfileNotes::setNotesText(const std::string &text)
{
    mSaveChanges->setEnabled(false);
    mDiscardChanges->setEnabled(false);
    mHasUnsavedChanges = false;

    mCurrentNotes = text;
    mNotesEditor->setValue(mCurrentNotes);
}

void LLPanelProfileNotes::onSetNotesDirty()
{
    mSaveChanges->setEnabled(true);
    mDiscardChanges->setEnabled(true);
    mHasUnsavedChanges = true;
}

void LLPanelProfileNotes::onSaveNotesChanges()
{
    mCurrentNotes = mNotesEditor->getValue().asString();
    saveAgentUserInfoCoro("notes", mCurrentNotes);

    mSaveChanges->setEnabled(false);
    mDiscardChanges->setEnabled(false);
    mHasUnsavedChanges = false;
}

void LLPanelProfileNotes::onDiscardNotesChanges()
{
    setNotesText(mCurrentNotes);
}

void LLPanelProfileNotes::processProperties(void* data, EAvatarProcessorType type)
{
    if (APT_PROPERTIES == type)
    {
        LLAvatarData* avatar_data = static_cast<LLAvatarData*>(data);
        if (avatar_data && getAvatarId() == avatar_data->avatar_id)
        {
            processProperties(avatar_data);
        }
    }
}

void LLPanelProfileNotes::processProperties(const LLAvatarData* avatar_data)
{
    setNotesText(avatar_data->notes);
    mNotesEditor->setEnabled(true);
    setLoaded();
}

void LLPanelProfileNotes::resetData()
{
    resetLoading();
    setNotesText(std::string());
}


//////////////////////////////////////////////////////////////////////////
// LLPanelProfile

LLPanelProfile::LLPanelProfile()
 : LLPanelProfileTab()
{
}

LLPanelProfile::~LLPanelProfile()
{
}

bool LLPanelProfile::postBuild()
{
    return true;
}

void LLPanelProfile::onTabChange()
{
    LLPanelProfileTab* active_panel = dynamic_cast<LLPanelProfileTab*>(mTabContainer->getCurrentPanel());
    if (active_panel)
    {
        active_panel->updateData();
    }
}

void LLPanelProfile::onOpen(const LLSD& key)
{
    LLUUID avatar_id = key["id"].asUUID();

    // Don't reload the same profile
    if (getAvatarId() == avatar_id)
    {
        return;
    }

    LLPanelProfileTab::onOpen(avatar_id);

    mTabContainer       = getChild<LLTabContainer>("panel_profile_tabs");
    mPanelSecondlife    = findChild<LLPanelProfileSecondLife>(PANEL_SECONDLIFE);
    mPanelWeb           = findChild<LLPanelProfileWeb>(PANEL_WEB);
    mPanelPicks         = findChild<LLPanelProfilePicks>(PANEL_PICKS);
    mPanelClassifieds   = findChild<LLPanelProfileClassifieds>(PANEL_CLASSIFIEDS);
    mPanelFirstlife     = findChild<LLPanelProfileFirstLife>(PANEL_FIRSTLIFE);
    mPanelNotes         = findChild<LLPanelProfileNotes>(PANEL_NOTES);

    mPanelSecondlife->onOpen(avatar_id);
    mPanelWeb->onOpen(avatar_id);
    mPanelPicks->onOpen(avatar_id);
    mPanelClassifieds->onOpen(avatar_id);
    mPanelFirstlife->onOpen(avatar_id);
    mPanelNotes->onOpen(avatar_id);

    // Always request the base profile info
    resetLoading();
    updateData();

    // Some tabs only request data when opened
    mTabContainer->setCommitCallback(boost::bind(&LLPanelProfile::onTabChange, this));
}

void LLPanelProfile::updateData()
{
    LLUUID avatar_id = getAvatarId();
    // Todo: getIsloading functionality needs to be expanded to
    // include 'inited' or 'data_provided' state to not rerequest
    if (!getStarted() && avatar_id.notNull())
    {
        setIsLoading();

        mPanelSecondlife->setIsLoading();
        mPanelPicks->setIsLoading();
        mPanelFirstlife->setIsLoading();
        mPanelNotes->setIsLoading();

        LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(getAvatarId());
    }
}

void LLPanelProfile::refreshName()
{
    mPanelSecondlife->refreshName();
}

void LLPanelProfile::createPick(const LLPickData &data)
{
    mTabContainer->selectTabPanel(mPanelPicks);
    mPanelPicks->createPick(data);
}

void LLPanelProfile::showPick(const LLUUID& pick_id)
{
    if (pick_id.notNull())
    {
        mPanelPicks->selectPick(pick_id);
    }
    mTabContainer->selectTabPanel(mPanelPicks);
}

bool LLPanelProfile::isPickTabSelected()
{
    return (mTabContainer->getCurrentPanel() == mPanelPicks);
}

bool LLPanelProfile::isNotesTabSelected()
{
    return (mTabContainer->getCurrentPanel() == mPanelNotes);
}

bool LLPanelProfile::hasUnsavedChanges()
{
    return mPanelSecondlife->hasUnsavedChanges()
        || mPanelPicks->hasUnsavedChanges()
        || mPanelClassifieds->hasUnsavedChanges()
        || mPanelFirstlife->hasUnsavedChanges()
        || mPanelNotes->hasUnsavedChanges();
}

bool LLPanelProfile::hasUnpublishedClassifieds()
{
    return mPanelClassifieds->hasNewClassifieds();
}

void LLPanelProfile::commitUnsavedChanges()
{
    mPanelSecondlife->commitUnsavedChanges();
    mPanelPicks->commitUnsavedChanges();
    mPanelClassifieds->commitUnsavedChanges();
    mPanelFirstlife->commitUnsavedChanges();
    mPanelNotes->commitUnsavedChanges();
}

void LLPanelProfile::showClassified(const LLUUID& classified_id, bool edit)
{
    if (classified_id.notNull())
    {
        mPanelClassifieds->selectClassified(classified_id, edit);
    }
    mTabContainer->selectTabPanel(mPanelClassifieds);
}

void LLPanelProfile::createClassified()
{
    mPanelClassifieds->createClassified();
    mTabContainer->selectTabPanel(mPanelClassifieds);
}

void LLPanelProfileSecondLife::reshape(S32 width,S32 height,bool called_from_parent)
{
    LLPanel::reshape(width,height,called_from_parent);updateAurexaLayout();
}
S32 LLPanelProfileSecondLife::profileAppearance() const
{
    return mProfileAppearance < 0 ? llclamp(gSavedSettings.getS32("AeloProfileAppearance"), 0, 2) : mProfileAppearance;
}

LLRect LLPanelProfileSecondLife::profileBodyViewport()
{
    auto* viewport = getChild<LLScrollContainer>("profile_body_scroll");
    LLRect rect;
    viewport->localRectToOtherView(viewport->getContentWindowRect(), &rect, this);
    return rect;
}

void LLPanelProfileSecondLife::updateAurexaLayout()
{
    auto* primary=findChild<LLButton>("aurexa_primary");
    auto* stack=findChild<LLView>("main_stack");
    if(!primary || !stack) return; // XML construction can reshape before postBuild.
    if (mLayeredProfile)
    {
        if (mDescriptionEdit) layoutShowcase();
        return;
    }
    mFrameLayoutInsets=profileAppearance()==0 ? AurexaShop::profileFrameInsets(getAvatarId()) : std::array<S32,4>{};
    const S32 left=llmax(32,mFrameLayoutInsets[0]),right=llmax(32,mFrameLayoutInsets[2]);
    const S32 footer=llmax(0,mFrameLayoutInsets[3]-8);
    const S32 width=getRect().getWidth()-left-right;
    const bool own=getSelfProfile();
    const S32 details=own ? 126 : 154;
    const S32 main=width-details-(own ? 170 : 12);
    primary->setRect(LLRect(left,46+footer,left+main,12+footer));
    getChild<LLButton>("aurexa_toggle_details")->setRect(LLRect(getRect().getWidth()-right-details,46+footer,getRect().getWidth()-right,12+footer));
    getChild<LLButton>("aurexa_decorate")->setRect(LLRect(left+12+main,46+footer,left+158+main,12+footer));
    const S32 privacy_height=getChild<LLComboBox>("hide_age")->getVisible() ? 76 : 40;
    auto* settings=getChild<LLView>("settings_panel");
    settings->reshape(width,privacy_height);settings->setOrigin(left,60+footer);
    LLRect rect=stack->getRect();rect.mLeft=left;rect.mRight=getRect().getWidth()-right;
    rect.mBottom=(own && mAllowEdit ? 72+privacy_height : 60)+footer;
    stack->reshape(rect.getWidth(),rect.getHeight());stack->setOrigin(rect.mLeft,rect.mBottom);
    const S32 field_left=settings->getRect().getWidth()-254;
    getChild<LLComboBox>("show_in_search")->setRect(LLRect(field_left,privacy_height-8,field_left+240,privacy_height-36));
    getChild<LLComboBox>("hide_age")->setRect(LLRect(field_left,privacy_height-40,field_left+240,privacy_height-68));
}

void LLPanelProfileSecondLife::setShowcaseAboutEditing(bool editing)
{
    mEditProfileAbout = editing;
    layoutShowcase();
}

void LLPanelProfileSecondLife::refreshShowcaseGroups()
{
    if (!mLayeredProfile) return;
    auto* grid = getChild<LLPanel>("profile_group_tiles");
    grid->deleteAllChildren();
    mShowcaseGroupTiles.clear();
    auto query = getChild<LLLineEditor>("profile_groups_search")->getText();
    LLStringUtil::trim(query);
    LLStringUtil::toLower(query);
    for (const auto& group : mShowcaseGroups)
    {
        auto name = group.group_name;
        LLStringUtil::toLower(name);
        if (!query.empty() && name.find(query) == std::string::npos) continue;
        if (!mShowAllProfileGroups && query.empty() && mShowcaseGroupTiles.size() == 3) break;

        LLButton::Params tileParams;
        tileParams.name = "profile_group_tile";
        tileParams.tool_tip = group.group_name;
        tileParams.draw_focus_border = true;
        auto* tile = LLUICtrlFactory::create<LLButton>(tileParams);
        grid->addChild(tile);
        tile->setClickedCallback([id = group.group_id](LLUICtrl*, const LLSD&) { LLGroupActions::show(id); });

        LLGroupIconCtrl::Params iconParams;
        iconParams.name = "insignia";
        iconParams.rect = LLRect(0, 32, 32, 0);
        iconParams.default_icon_name = "Generic_Group";
        iconParams.draw_tooltip = false;
        iconParams.mouse_opaque = false;
        auto* icon = LLUICtrlFactory::create<LLGroupIconCtrl>(iconParams);
        icon->setIconId(group.group_insignia_id);
        tile->addChild(icon);

        LLTextBox::Params nameParams;
        nameParams.name = "group_name";
        nameParams.rect = LLRect(0, 32, 86, 0);
        nameParams.font = LLFontGL::getFontSansSerifSmall();
        nameParams.font_halign = LLFontGL::HCENTER;
        nameParams.wrap = true;
        nameParams.use_ellipses = true;
        nameParams.mouse_opaque = false;
        nameParams.text_color = LLUIColorTable::instance().getColor("AurexaText");
        auto* label = LLUICtrlFactory::create<LLTextBox>(nameParams);
        label->setText(group.group_name);
        if (mHasProfileBodyInk) label->setColor(mProfileBodyInk);
        tile->addChild(label);
        mShowcaseGroupTiles.push_back(tile);
    }
    auto* empty = getChild<LLTextBox>("profile_groups_empty");
    empty->setText(std::string(query.empty() ? "No public groups to show." : "No matching groups."));
    layoutShowcase();
}

void LLPanelProfileSecondLife::layoutShowcase()
{
    mFrameLayoutInsets = profileAppearance()==0 ? AurexaShop::profileFrameInsets(getAvatarId()) : std::array<S32,4>{};
    const S32 leftOutset=llmax(0,mFrameLayoutInsets[0]-16), rightOutset=llmax(0,mFrameLayoutInsets[2]-16);
    const S32 topOutset=llmax(0,mFrameLayoutInsets[1]-12), bottomOutset=llmax(0,mFrameLayoutInsets[3]-10);
    const S32 width = llmax(1,getRect().getWidth()-leftOutset-rightOutset);
    const S32 height = getRect().getHeight()-topOutset;
    const bool wide = width >= 700;
    const bool own = getSelfProfile();
    const bool sideActions = width >= (own ? 740 : 870);
    const S32 headerBase = sideActions ? 234 : 270;
    const S32 headerBottom = headerBase + (getChild<LLView>("aelo_footwear")->getVisible() ? 22 : 0);
    const S32 right = width - 28;
    const S32 actionTop = sideActions ? 175 : 228;
    const S32 primaryLeft = right - (own ? 328 : 436);
    const auto place = [](LLView* view, S32 topEdge, S32 x, S32 y, S32 w, S32 h) {
        view->setShape(LLRect(x, topEdge-y, x+llmax(1,w), topEdge-y-h));
    };
    const auto header = [this, height, leftOutset, &place](const char* name, S32 x, S32 y, S32 w, S32 h) {
        place(getChild<LLView>(name), height, x+leftOutset, y, w, h);
    };
    const S32 nameRight = sideActions ? primaryLeft - 12 : right;
    header("aurexa_profile_banner", 16, 12, width-32, 142);
    const bool portraitBorder=profileAppearance()<2&&AurexaShop::profileBorderEquipped(getAvatarId());
    const S32 identityLeft=portraitBorder?176:124;
    // Reserve the complete illustrated silhouette around a normal-sized photo.
    header("image_panel", portraitBorder?16:32, portraitBorder?90:129, portraitBorder?144:76, portraitBorder?144:76);
    header("display_name_panel", identityLeft, 157, nameRight-identityLeft, 32);
    header("user_name", identityLeft, 188, nameRight-identityLeft, 18);
    header("aelo_role", identityLeft+2, 208, 96, 19);
    header("online_layout", identityLeft+104, 208, 78, 19);
    header("friend_layout", identityLeft+190, 208, nameRight-identityLeft-190, 19);
    header("aurexa_primary", primaryLeft, actionTop, 94, 30);
    header("aurexa_decorate", primaryLeft+102, actionTop, 90, 30);
    header("profile_offer_teleport", primaryLeft+200, actionTop, 100, 30);
    header("profile_readable_mode", right-128, actionTop, 88, 30);
    header("agent_actions_menu", right-32, actionTop, 32, 30);
    header("aelo_activity", sideActions ? right-136 : 20, sideActions ? 208 : 230, 90, 22);
    header("aelo_footwear", 20, headerBase, right - 20, 18);

    if (auto* tabs = getParentByType<LLTabContainer>(); tabs && tabs->getTabCount()>0)
    {
        const S32 tabWidth = (tabs->getRect().getWidth()-28)/tabs->getTabCount();
        if (tabWidth >= 72 && tabWidth != tabs->getMinTabWidth())
        {
            tabs->setMinTabWidth(tabWidth);
            tabs->setMaxTabWidth(tabWidth);
            for (S32 i=0; i<tabs->getTabCount(); ++i) tabs->setPanelTitle(i,tabs->getPanelTitle(i));
        }
    }

    auto* viewport = getChild<LLScrollContainer>("profile_body_scroll");
    viewport->setShape(LLRect(leftOutset+16,height-headerBottom-12,leftOutset+width-16,llmax(10,bottomOutset)));
    auto* body = getChild<LLPanel>("profile_body");
    const S32 bodyWidth = llmax(1,viewport->getRect().getWidth()-viewport->getSize()-2);
    // Profile cards share the window gutter instead of an off-grid 14px.
    static constexpr S32 gap = AeloSpacing::md, inset = AeloSpacing::md, tileHeight = 112; // static: lambdas use them without capturing (clang -Werror)
    const S32 leftWidth = wide ? (bodyWidth-gap)*55/100 : bodyWidth;
    const S32 rightX = wide ? leftWidth+gap : 0;
    const S32 rightWidth = bodyWidth-rightX;

    auto* bio = getChild<LLTextBox>("profile_about_reading");
    bio->reshape(llmax(1,leftWidth-2*inset), bio->getRect().getHeight());
    const S32 fullBioHeight = llmax(22,bio->getTextPixelHeight()+4);
    const bool showMore = fullBioHeight > 62 && !mEditProfileAbout;
    const S32 bioHeight = mExpandProfileAbout ? fullBioHeight : llmin(62,fullBioHeight);
    const S32 aboutHeight = mEditProfileAbout ? 148 : 34+bioHeight+(showMore ? 40 : 14);
    bio->setVisible(!mEditProfileAbout);
    mDescriptionEdit->setVisible(mEditProfileAbout);
    auto* more = getChild<LLButton>("profile_about_more");
    more->setVisible(showMore);
    more->setLabel(mExpandProfileAbout ? "Show less" : "Show more");
    childSetVisible("about_buttons_panel",mEditProfileAbout);

    const bool searchVisible = mShowAllProfileGroups || mShowcaseGroups.size()>8;
    const S32 tileTop = searchVisible ? 76 : 42;
    const S32 tileCount = static_cast<S32>(mShowcaseGroupTiles.size());
    const S32 gridWidth = rightWidth-2*inset;
    // Horizontal cards leave room for an icon and two lines inside the bezel.
    const S32 tileColumns=llclamp((gridWidth+8)/228,1,3);
    const S32 tileRows = (tileCount+tileColumns-1)/tileColumns;
    const S32 gridHeight = tileRows ? tileRows*(tileHeight+8)-8 : 24;
    const S32 groupsHeight = tileTop+gridHeight+14;
    const S32 detailSpace = mExpandProfileDetails ? 198 : 0;
    const bool showSettings = mExpandProfileDetails && own && mAllowEdit;
    const S32 settingsHeight = showSettings ? (mHideAgeCombo->getVisible() ? 76 : 40) : 0;
    static constexpr S32 activityHeight = 104;
    const auto activitySpace = [this](const char* name) {
        return getChild<LLView>(name)->getVisible() ? activityHeight+gap : 0;
    };
    const S32 leftHeight = activitySpace("activity_above")+aboutHeight+gap+(mEditProfileAbout ? 32+gap : 0)
        +activitySpace("activity_below");
    const S32 rightHeight = groupsHeight+gap+38+gap+detailSpace+(detailSpace ? gap : 0)
        +settingsHeight+(settingsHeight ? gap : 0);
    const S32 bodyHeight = llmax(viewport->getRect().getHeight(),
        (wide ? llmax(leftHeight+activitySpace("activity_bottom"),rightHeight)
              : leftHeight+rightHeight+activitySpace("activity_bottom")));
    body->reshape(bodyWidth,bodyHeight);
    auto* about = getChild<LLView>("about_panel");
    const auto bodyPlace = [this, bodyHeight, &place](const char* name, S32 x, S32 y, S32 w, S32 h) {
        place(getChild<LLView>(name),bodyHeight,x,y,w,h);
    };
    const auto activity = [this, &bodyPlace, leftWidth](const char* name, S32& top) {
        auto* card = getChild<LLView>(name);
        if (!card->getVisible()) return;
        bodyPlace(name,0,top,leftWidth,activityHeight);
        top += activityHeight+gap;
    };
    S32 leftTop = 0;
    activity("activity_above",leftTop);
    bodyPlace("about_panel",0,leftTop,leftWidth,aboutHeight);
    place(bio,aboutHeight,inset,34,leftWidth-2*inset,bioHeight);
    place(more,aboutHeight,inset,38+bioHeight,96,24);
    place(mDescriptionEdit,aboutHeight,inset,32,leftWidth-2*inset,aboutHeight-42);
    if (mEditProfileAbout)
        bodyPlace("about_buttons_panel",0,leftTop+aboutHeight+2,leftWidth,32);
    leftTop += about->getRect().getHeight()+gap+(mEditProfileAbout ? 32+gap : 0);
    activity("activity_below",leftTop);

    S32 rightTop = wide ? 0 : leftTop;
    bodyPlace("groups_panel",rightX,rightTop,rightWidth,groupsHeight);
    auto* groupLabel = getChild<LLTextBox>("group_label");
    const auto groupTitle = "Groups  " + std::to_string(mShowcaseGroups.size());
    if (groupLabel->getText()!=groupTitle) groupLabel->setText(groupTitle);
    place(groupLabel,groupsHeight,inset,12,rightWidth-2*inset-90,20);
    auto* groupMore = getChild<LLButton>("profile_groups_more");
    groupMore->setVisible(mShowcaseGroups.size()>3);
    groupMore->setLabel(mShowAllProfileGroups ? "Show less" : "Show all");
    place(groupMore,groupsHeight,rightWidth-inset-84,8,84,24);
    auto* search = getChild<LLLineEditor>("profile_groups_search");
    search->setVisible(searchVisible);
    place(search,groupsHeight,inset,40,rightWidth-2*inset,26);
    mGroupList->setVisible(false);
    auto* empty = getChild<LLTextBox>("profile_groups_empty");
    empty->setVisible(!tileCount);
    place(empty,groupsHeight,inset,tileTop,rightWidth-2*inset,24);
    auto* grid = getChild<LLPanel>("profile_group_tiles");
    grid->setVisible(tileCount>0);
    place(grid,groupsHeight,inset,tileTop,gridWidth,gridHeight);
    const S32 tileWidth = (gridWidth-(tileColumns-1)*8)/tileColumns;
    for (S32 i=0; i<tileCount; ++i)
    {
        auto* tile = mShowcaseGroupTiles[i];
        place(tile,gridHeight,(i%tileColumns)*(tileWidth+8),(i/tileColumns)*(tileHeight+8),tileWidth,tileHeight);
        const auto well=AeloNativePremium::controlContentRect(tile->getLocalRect());
        const S32 iconSize=llmin(32,well.getHeight());
        const S32 iconTop=tileHeight-well.getCenterY()-iconSize/2;
        place(tile->getChild<LLView>("insignia"),tileHeight,well.mLeft,iconTop,iconSize,iconSize);
        place(tile->getChild<LLView>("group_name"),tileHeight,well.mLeft+iconSize+8,
            tileHeight-well.getCenterY()-16,well.getWidth()-iconSize-8,32);
    }

    rightTop += groupsHeight+gap;
    auto* details = getChild<LLButton>("aurexa_toggle_details");
    details->setLabel(mExpandProfileDetails ? "Hide details" : "Details");
    details->setToggleState(mExpandProfileDetails);
    bodyPlace("aurexa_toggle_details",rightX,rightTop,rightWidth,38);
    rightTop += 38+gap;
    childSetVisible("aurexa_details",mExpandProfileDetails);
    if (mExpandProfileDetails)
    {
        bodyPlace("aurexa_details",rightX,rightTop,rightWidth,detailSpace);
        rightTop += detailSpace+gap;
    }
    childSetVisible("settings_panel",showSettings);
    if (showSettings)
    {
        bodyPlace("settings_panel",rightX,rightTop,rightWidth,settingsHeight);
        const S32 settingLeft = rightWidth*45/100;
        const S32 settingWidth = rightWidth-settingLeft-inset;
        place(mShowInSearchCombo,settingsHeight,settingLeft,6,settingWidth,28);
        place(mHideAgeCombo,settingsHeight,settingLeft,42,settingWidth,28);
        place(getChild<LLView>("aurexa_search_label"),settingsHeight,inset,11,settingLeft-inset-4,22);
        place(getChild<LLView>("aurexa_age_label"),settingsHeight,inset,47,settingLeft-inset-4,22);
        rightTop += settingsHeight+gap;
    }
    if (!wide) leftTop = rightTop;
    activity("activity_bottom",leftTop);
}

void LLPanelProfileSecondLife::draw()
{
    auto* footwear = getChild<LLTextBox>("aelo_footwear");
    const auto& footwearText = AurexaShoes::footwearSummary();
    const bool showFootwear = mLayeredProfile && getSelfProfile() && !footwearText.empty();
    if (showFootwear && footwear->getText() != footwearText) footwear->setText(footwearText);
    if (footwear->getVisible() != showFootwear)
    {
        footwear->setVisible(showFootwear);
        if (mLayeredProfile) layoutShowcase();
    }
    const auto role=AurexaShop::roleLabel(getAvatarId());
    const auto appearance = profileAppearance();
    const bool decorationsEnabled = gSavedSettings.getBOOL("AurexaProfileDecorations");
    const bool showArtwork = decorationsEnabled && appearance < 2;
    const bool portraitBorder=showArtwork&&AurexaShop::profileBorderEquipped(getAvatarId());
    if(mLayeredProfile&&mSecondLifePicLayout->getRect().getWidth()!=(portraitBorder?144:76))layoutShowcase();
    const auto bounds = getLocalRect();
    childSetVisible("aelo_activity", AurexaShop::socialAvailable());
    getChild<LLButton>("aelo_activity")->setLabel(getSelfProfile() ? "Edit Activity" : "Activity");
    const auto activity = RPSocial::profileActivity(getAvatarId());
    auto* stack = getChild<LLLayoutStack>("main_stack");
    auto* cardPanel = getChild<LLPanel>("profile_activity_card");
    const bool editingAbout = getChild<LLView>("about_buttons_panel")->getVisible();
    auto* activeSlot = activity && !editingAbout && !getChild<LLView>("aurexa_details")->getVisible()
        ? getChild<LLLayoutPanel>("activity_" + activity.position) : nullptr;
    const auto frameInsets=appearance==0 ? AurexaShop::profileFrameInsets(getAvatarId()) : std::array<S32,4>{};
    if(frameInsets!=mFrameLayoutInsets)updateAurexaLayout();
    if (mLayeredProfile)
    {
        auto* activityButton = getChild<LLButton>("aelo_activity");
        activityButton->setVisible(!activeSlot && AurexaShop::socialAvailable());
        auto* teleport = getChild<LLButton>("profile_offer_teleport");
        teleport->setVisible(!getSelfProfile());
        teleport->setEnabled(!getSelfProfile() && onEnableMenu("offer_teleport"));
        auto* readable = getChild<LLButton>("profile_readable_mode");
        readable->setVisible(true);
        readable->setEnabled(decorationsEnabled);
        readable->setLabel(appearance == 2 ? "Show art" : "Readable");
    }
    if (activeSlot && cardPanel->getParent() != activeSlot)
    {
        cardPanel->getParent()->removeChild(cardPanel);
        activeSlot->addChild(cardPanel);
    }
    bool activityLayoutChanged = false;
    for (const char* name : {"activity_above", "activity_below", "activity_bottom"})
    {
        auto* slot = getChild<LLLayoutPanel>(name);
        const bool visible = slot == activeSlot;
        if (slot->getVisible() != visible)
        {
            slot->setVisible(visible);
            activityLayoutChanged = true;
        }
    }
    if (activityLayoutChanged)
    {
        if (mLayeredProfile) layoutShowcase();
        else
        {
            getChild<LLLayoutPanel>("about_panel")->setMinDim(activeSlot ? 54 : 86);
            getChild<LLLayoutPanel>("groups_panel")->setMinDim(activeSlot ? 60 : 112);
            stack->updateLayout();
        }
    }
    LLView* art = nullptr;
    LLView* spotify = nullptr;
    LLUIImagePtr cover;
    LLRect coverRect;
    if (activeSlot)
    {
        if (cardPanel->getRect() != activeSlot->getLocalRect())
            cardPanel->setShape(activeSlot->getLocalRect());
        auto setText = [cardPanel](const char* name, const std::string& text) {
            auto* label = cardPanel->getChild<LLTextBox>(name);
            if (label->getText() != text) label->setText(text);
            label->setVisible(!text.empty());
        };
        cover = RPSocial::spotifyArtwork(activity.spotifyCover);
        setText("profile_activity_icon", cover ? "" : activity.icon);
        const std::string activityHeading = activity.category.empty() ? "Activity" : "Activity · " + activity.category;
        setText("profile_activity_category", mLayeredProfile ? activityHeading : activity.category);
        setText("profile_activity_title", activity.title);
        setText("profile_activity_subtitle", activity.subtitle);
        setText("profile_activity_elapsed", activity.elapsed);
        auto* progress = cardPanel->getChild<LLUICtrl>("profile_activity_progress");
        progress->setVisible(activity.spotifyProgress >= 0.f);
        if (progress->getVisible()) progress->setValue(activity.spotifyProgress);
        setText("profile_activity_source", !activity.spotifyTrack.empty() ? "" : activity.source.empty() ? "A" : activity.source);
        art = cardPanel->getChild<LLPanel>("profile_activity_art");
        art->setVisible(!activity.icon.empty());
        auto* options = cardPanel->getChild<LLButton>("profile_activity_options");
        auto* join = cardPanel->getChild<LLButton>("profile_activity_join");
        spotify = cardPanel->getChild<LLButton>("profile_activity_spotify");
        spotify->setVisible(!activity.spotifyTrack.empty());
        join->setVisible((activity.watchRequest || activity.watchJoin) && !spotify->getVisible());
        const std::string joinLabel = activity.watchJoin ? "Join room" : "Request to join";
        if (join->getLabelUnselected() != joinLabel) join->setLabel(joinLabel);
        auto* category = cardPanel->getChild<LLTextBox>("profile_activity_category");
        LLRect categoryRect = category->getRect();
        const S32 right = cardPanel->getRect().getWidth() - ((join->getVisible() || spotify->getVisible()) ? 178 : 115);
        if (categoryRect.mRight != right)
        {
            categoryRect.mRight = right;
            category->setShape(categoryRect);
        }
        const std::string label = activity.setup ? "Set up" : mLayeredProfile ? (getSelfProfile() ? "Edit" : "Activity") : "...";
        if (options->getLabelUnselected() != label) options->setLabel(label);
        LLRect optionsRect = options->getRect();
        const S32 buttonWidth = activity.setup ? 90 : mLayeredProfile ? 64 : 32;
        if (optionsRect.getWidth() != buttonWidth)
        {
            optionsRect.mLeft = optionsRect.mRight - buttonWidth;
            options->setShape(optionsRect);
        }
        for (const char* name : {"profile_activity_title", "profile_activity_subtitle", "profile_activity_elapsed"})
        {
            auto* text = cardPanel->getChild<LLTextBox>(name);
            LLRect textRect = text->getRect();
            const S32 left = activity.icon.empty() ? 14 : 86;
            if (textRect.mLeft != left)
            {
                textRect.mLeft = left;
                text->setShape(textRect);
            }
        }
    }
    getChild<LLTextBox>("aelo_role")->setText(role);
    getChild<LLTextBox>("aelo_role")->setVisible(!role.empty());
    const auto badge = RPSocial::primaryBadge(AurexaShop::accountBadges(getAvatarId()),RPSocial::BadgePlacement::Profile);
    auto* displayName = getChild<LLLineEditor>("display_name");
    const auto nameRect = displayName->getRect();
    S32 nameLimit = mCanSeeOnlineIcon->getRect().mLeft;
    if (mLayeredProfile && getSelfProfile()) nameLimit = displayName->getParent()->getRect().getWidth();
    const S32 nameWidth = llmax(0, nameLimit - nameRect.mLeft - 11
        - badge.space());
    if (nameRect.getWidth() != nameWidth) displayName->reshape(nameWidth, nameRect.getHeight());
    LLColor4 nameInk=LLUIColorTable::instance().getColor("AurexaText").get();
    if (showArtwork) AurexaShop::nameEffect(getAvatarId(),nameInk,AurexaGlass::lightSurface()||AurexaGlass::kitty());
    const bool decoratedBackdrop = showArtwork && AurexaShop::drawEquippedCardBackground(getAvatarId(), this, appearance == 1 ? .35f : 1.f);
    const bool showStickers = showArtwork && appearance == 0 && !mHideProfileStickers;
    const bool freeStickers = showStickers && AurexaStickers::freePlacement();
    if (mLayeredProfile)
    {
        if (showArtwork && appearance == 0)
        {
            const auto portraitTop = profileRelative(mSecondLifePicLayout, this).mTop;
            const LLLocalClipRect belowBanner(LLRect(bounds.mLeft, portraitTop, bounds.mRight, bounds.mBottom));
            AurexaShop::drawCardFrame(getAvatarId(), this);
        }
    }
    if (mLayeredProfile)
    {
        const S32 headerBottom = getChild<LLView>("profile_body_scroll")->getRect().mTop+12;
        profileCard(LLRect(llmax(16,mFrameLayoutInsets[0]),bounds.mTop-llmax(0,mFrameLayoutInsets[1]-12)-153,
                           bounds.mRight-llmax(16,mFrameLayoutInsets[2]),headerBottom), true);
        const auto chipSurface = AurexaProfileDraw::mix(profileSurface(), profileColor("AurexaText"), .10f);
        for (const char* name : {"aelo_role", "online_layout", "friend_layout"})
        {
            auto* chip = getChild<LLView>(name);
            if (chip->getVisible() && chip->getRect().getWidth() > 14)
            {
                auto box = profileRelative(chip,this);
                box.stretch(2);
                AurexaProfileDraw::rounded(box,9.f,chipSurface,chipSurface);
            }
        }
        const auto surface = profileSurface();
        const auto readableInk = [&surface](LLColor4 ink) {
            ink = AeloAppearance::readable(ink, surface, 4.5f);
            ink.mV[3] = 1.f;
            return ink;
        };
        const auto bodyInk = readableInk(profileColor("AurexaText"));
        nameInk = readableInk(nameInk);
        getChild<LLLineEditor>("user_name")->setReadOnlyFgColor(readableInk(profileColor("AurexaMuted")));
        if (!mHasProfileBodyInk || mProfileBodyInk != bodyInk)
        {
            mProfileBodyInk = bodyInk;
            mHasProfileBodyInk = true;
            for (const char* name : {"aelo_role", "online_text", "offline_text", "friend_text", "aurexa_about_label",
                                     "profile_about_reading", "group_label", "profile_groups_empty", "aurexa_details_label",
                                     "aurexa_search_label", "aurexa_age_label", "profile_activity_title"})
                getChild<LLTextBox>(name)->setColor(bodyInk);
            for (auto* tile : mShowcaseGroupTiles) tile->getChild<LLTextBox>("group_name")->setColor(bodyInk);
            mDescriptionEdit->setColor(bodyInk);
            mDescriptionEdit->setReadOnlyColor(bodyInk);
        }
    }
    displayName->setReadOnlyFgColor(nameInk);
    if (auto* banner = findChild<LLAurexaProfileBanner>("aurexa_profile_banner"))
    {
        banner->setDecoratedBackdrop(decoratedBackdrop && !mLayeredProfile);
        banner->setShowArtwork(showArtwork);
    }
    if (auto* portrait = dynamic_cast<LLAurexaProfilePortrait*>(mSecondLifePicLayout))
    {
        portrait->setDecoratedBackdrop(decoratedBackdrop && !mLayeredProfile);
        portrait->setBorderEquipped(portraitBorder);
    }
    // Fit after layout, including asynchronous decoration and frame updates.
    // Follows="all" must not size the photograph independently of its ring.
    LLRect photo=mSecondLifePicLayout->getLocalRect();
    if(portraitBorder)photo=AurexaShop::profilePortraitRect(getAvatarId(),photo);
    else photo.stretch(-5);
    if(mSecondLifePic->getRect()!=photo)mSecondLifePic->setShape(photo);
    if(auto* picture=dynamic_cast<LLAurexaProfileImage*>(mSecondLifePic))picture->setBorderEquipped(portraitBorder);
    auto* photoProgress=getChild<LLView>("image_upload_indicator");
    const LLRect progress(photo.getCenterX()-12,photo.getCenterY()+12,photo.getCenterX()+12,photo.getCenterY()-12);
    if(photoProgress->getRect()!=progress)photoProgress->setShape(progress);
    {
    const LLLocalClipRect bodyClip(mLayeredProfile ? profileBodyViewport() : getLocalRect(), mLayeredProfile);
    if (activeSlot)
    {
        const LLRect cardRect = profileRelative(activeSlot,this);
        if (!decoratedBackdrop || mLayeredProfile) profileCard(cardRect, mLayeredProfile);
        LLRect decorationRect = cardRect;
        decorationRect.stretch(-1);
        if (showArtwork && appearance == 0 && (mLayeredProfile || !decoratedBackdrop || activity.background != "profile"))
            AurexaShop::drawActivityBackground(getAvatarId(), decorationRect, activity.background);
        if (art && art->getVisible())
        {
            const auto accent = profileColor("AurexaAccent");
            const auto surface = profileSurface();
            const LLRect artRect = profileRelative(art,this);
            if (cover && cover->getWidth() > 0 && cover->getHeight() > 0)
            {
                const F32 scale = llmin(F32(artRect.getWidth()) / cover->getWidth(),
                                        F32(artRect.getHeight()) / cover->getHeight());
                const S32 width = llmax(1, ll_round(cover->getWidth() * scale));
                const S32 height = llmax(1, ll_round(cover->getHeight() * scale));
                const S32 left = artRect.getCenterX() - width / 2;
                const S32 bottom = artRect.getCenterY() - height / 2;
                coverRect = LLRect(left,bottom+height,left+width,bottom);
            }
            else
            {
                AurexaProfileDraw::rounded(artRect, 11.f,
                    AurexaProfileDraw::mix(surface, accent, .46f),
                    AurexaProfileDraw::mix(surface, accent, .18f));
                auto* source = art->getChild<LLTextBox>("profile_activity_source");
                if (source->getVisible())
                    AurexaProfileDraw::rounded(profileRelative(source,this), 9.f, surface, surface);
            }
        }
    }
    if (!decoratedBackdrop || mLayeredProfile)
    {
        for (const char* name : {"about_panel", "groups_panel", "aurexa_details", "settings_panel"})
        {
            auto* card = getChild<LLView>(name);
            if (card->getVisible()) profileCard(profileRelative(card, this), mLayeredProfile);
        }
    }
    }
    LLPanel::draw();
    if (badge && !displayName->getText().empty())
    {
        S32 leftPad=0, rightPad=0;
        displayName->getTextPadding(&leftPad,&rightPad);
        RPSocial::drawNameBadge(badge,profileRelative(displayName,this),
            displayName->getFont()->getWidth(displayName->getText())+leftPad,getDrawContext().mAlpha);
    }
    if (showArtwork) AurexaShop::drawProfile(getAvatarId(),this,nullptr,mSecondLifePicLayout);
    if (showArtwork && appearance == 0)
    {
        if (mLayeredProfile)
        {
            const auto portraitTop = profileRelative(mSecondLifePicLayout, this).mTop;
            {
                const LLLocalClipRect abovePortrait(LLRect(bounds.mLeft,bounds.mTop,bounds.mRight,portraitTop));
                AurexaShop::drawCardFrame(getAvatarId(), this);
            }
        }
        else
        {
            AurexaShop::drawCardFrame(getAvatarId(),this);
        }
    }
    {
        const LLLocalClipRect bodyClip(mLayeredProfile ? profileBodyViewport() : getLocalRect(), mLayeredProfile);
        if (cover && coverRect.isValid())
            AurexaProfileDraw::rounded(coverRect,4.f,LLColor4::white,LLColor4::white,
                cover->getImage(),cover->getClipRegion());
        if (spotify && spotify->getVisible())
        {
            const LLRect box = profileRelative(spotify,this);
            const LLColor4 background(.08f,.08f,.08f,1.f);
            AurexaProfileDraw::rounded(box, 5.f, background, background);
            if (auto logo = LLUI::getUIImage("AeloSpotifyWordmark"); logo && logo->getWidth() > 0)
            {
                const S32 height = ll_round(76.f * logo->getHeight() / logo->getWidth());
                logo->draw(box.getCenterX()-38, box.getCenterY()-height/2, 76, height);
            }
        }
    }
    // Stickers are the final profile pass, above frames, cards and media art.
    // Do not inherit the body viewport clip or cut holes over profile controls.
    if (showStickers)
    {
        if (freeStickers)
            AurexaStickers::draw(getAvatarId(), this, {}, AurexaStickers::Layer::Foreground);
        else if (mLayeredProfile)
        {
            const auto banner = profileRelative(getChild<LLView>("aurexa_profile_banner"), this);
            const auto zones = AurexaStickers::bannerZones(banner);
            AurexaStickers::draw(getAvatarId(), this, zones);
        }
        else AurexaStickers::draw(getAvatarId(), this);
    }
    else AurexaStickers::clearEditorTarget(this);
}

bool LLPanelProfileSecondLife::handleMouseDown(S32 x,S32 y,MASK mask){return (profileAppearance()==0&&AurexaStickers::mouseDown(getAvatarId(),this,x,y,mask))||LLPanel::handleMouseDown(x,y,mask);}
bool LLPanelProfileSecondLife::handleHover(S32 x,S32 y,MASK mask){return AurexaStickers::hover(this,x,y)||LLPanel::handleHover(x,y,mask);}
bool LLPanelProfileSecondLife::handleMouseUp(S32 x,S32 y,MASK mask){return AurexaStickers::mouseUp(this)||LLPanel::handleMouseUp(x,y,mask);}
