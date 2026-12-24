/**
 * @file llviewerfloaterreg.cpp
 * @brief LLViewerFloaterReg class registers floaters used in the viewer
 *
 * $LicenseInfo:firstyear=2007&license=viewerlgpl$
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
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */


#include "llaeloinventorysort.h"
#include "llaelofloaterredirect.h"
#include <map>
#include "llfloateraelorenderpreview.h"
#include "llaelochatswitcher.h"
#include "llaelophone.h"
#include "llaelooutfits.h"
#include "llfloateraeloaccessorymotion.h"
#include "llaelotryon.h"
#include "llaeloshapemixer.h"
#include "llaelounpack.h"
#include "llaeloavatareditor.h"
#include "llaelosmartcamera.h"
#include "llaelodollhouse.h"
#include "llaelodollhousethings.h"
#include "llaelobodymotion.h"
#include "llaelomotionshare.h"
#include "llaelotogether.h"
#include "llaeloinventoryflow.h"
#include "llaelowearfavorites.h"
#include "llaelofriendsonly.h"
#include "llaelosearcheverything.h"
#include "llaeloupdater.h"
#include "llviewerprecompiledheaders.h"
#include "llrptopbar.h"
#include "llpanellogin.h"
#include "llaurexarlv.h"
#include "llaurexarp.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "llaelodecorator.h"
#include "rpspaces/llrpspaces.h"
#include "rpflow/llrpflow.h"
#include "llaurexaonboarding.h"
#include "llfloateraurexarp.h"
#include "llfloateraelogroup.h"
#include "llfloateraeloareasearch.h"
#include "llfloateraelosettings.h"
#include "llfloateraelovolumemixer.h"
#include "llfloateraeloprofile.h"
#include "llfloateraeloprofileedit.h"
#include "llfloateraelodecorgrid.h"
#include "llaelorpbuild.h"
#include "llfloateraelorpadvanced.h"
#include "llfloateraelographics.h"
#include "llaurexastickers.h"
#include "llaurexashopaccount.h"
#include "llaelowatchtogether.h"
#include "llaelochatmedia.h"
#include "llaeloaccountswitch.h"
#include "llaurexashopupload.h"
#include "llaurexavisibility.h"

#include "llfloaterreg.h"
#include "llviewerfloaterreg.h"

#include "llcommandhandler.h"
#include "llcompilequeue.h"
#include "llfasttimerview.h"
#include "llfloater360capture.h"
#include "llfloaterabout.h"
#include "llfloaterauction.h"
#include "llfloaterautoreplacesettings.h"
#include "llfloateravatarpicker.h"
#include "llfloateravatarwelcomepack.h"
#include "llfloateravatarrendersettings.h"
#include "llfloateravatartextures.h"
#include "llfloaterbanduration.h"
#include "llfloaterbeacons.h"
#include "llfloaterbuildoptions.h"
#include "llfloaterbulkpermission.h"
#include "llfloaterbulkupload.h"
#include "llfloaterbump.h"
#include "llfloaterbuy.h"
#include "llfloaterbuycontents.h"
#include "llfloaterbuycurrency.h"
#include "llfloaterbuycurrencyhtml.h"
#include "llfloaterbuyland.h"
#include "llfloaterbvhpreview.h"
#include "llfloatercamera.h"
#include "llfloatercamerapresets.h"
#include "llfloaterchangeitemthumbnail.h"
#include "llfloaterchatmentionpicker.h"
#include "llfloaterchatvoicevolume.h"
#include "llfloaterclassified.h"
#include "llfloaterconversationlog.h"
#include "llfloaterconversationpreview.h"
#include "llfloatercreatelandmark.h"
#include "llfloaterdeleteprefpreset.h"
#include "llfloaterdestinations.h"
#include "llfloaterdirectory.h"
#include "llaurexashapeimport.h"
#include "llfloaterdisplayname.h"
#include "llfloatereditextdaycycle.h"
#include "llfloateremojipicker.h"
#include "llfloaterenvironmentadjust.h"
#include "llfloaterexperienceprofile.h"
#include "llfloaterexperiences.h"
#include "llfloaterexperiencepicker.h"
#include "llfloaterevent.h"
#include "llfloaterfixedenvironment.h"
#include "llfloaterfonttest.h"
#include "llfloaterforgetuser.h"
#include "llfloatergesture.h"
#include "llfloatergestureautocompletepicker.h"
#include "llfloatergltfasseteditor.h"
#include "llfloatergodtools.h"
#include "llfloatergridstatus.h"
#include "llfloatergroups.h"
#include "llfloaterhelpbrowser.h"
#include "llfloaterhoverheight.h"
#include "llfloaterhud.h"
#include "llfloaterimagepreview.h"
#include "llfloaterimsession.h"
#include "llfloaterinspect.h"
#include "llfloaterinventorysettings.h"
#include "llfloateraurexa.h"
#include "llfloateraurexarpinventory.h"
#include "llaurexaao.h"
#include "llaurexatheme.h"
#include "llaurexashop.h"
#include "rpsocial.h"
#include "llaeloalign.h"
#include "llaeloflycam.h"
#include "llaeloanimsync.h"
#include "llaeloflycambar.h"
#include "llaelophotostudio.h"
#include "llaelooutfitcard.h"
#include "llaeloshoecontact.h"
#include "llaeloreplay.h"
#include "rpstorebuilder/llrpstorebuilder.h"
#include "llaeloweather.h"
#include "llaelophotosession.h"
#include "llaelosurfaceplacement.h"
#include "llaelolookat.h"
#include "llaelobulkmesh.h"
#include "llaelonowplaying.h"
#include "llaurexahelp.h"
#include "llaurexaworkspace.h"
#include "llaurexaexperience.h"
#include "llaurexatools.h"
#include "llaurexaconversation.h"
#include "llfloateraurexapose.h"
#include "llaeloposestand.h"
#include "llaurexalivepreview.h"
#include "llaurexapacker.h"
#include "llfloaterinventorythumbnailshelper.h"
#include "llfloaterjoin.h"
#include "llfloaterjoystick.h"
#include "llfloaterlagmeter.h"
#include "llfloaterland.h"
#include "llfloaterlandholdings.h"
#include "llfloaterlinkreplace.h"
#include "llfloaterloadprefpreset.h"
#include "llfloatermap.h"
#include "llfloatermarketplace.h"
#include "llfloatermarketplacelistings.h"
#include "llfloatermaturitydialog.h"
#include "llfloatermediasettings.h"
#include "llfloatermemleak.h"
#include "llfloatermodelpreview.h"
#include "llfloatermyscripts.h"
#include "llfloatermyenvironment.h"
#include "llfloaternamedesc.h"
#include "llfloaternewfeaturenotification.h"
#include "llfloaternotificationsconsole.h"
#include "llfloaternotificationstabbed.h"
#include "llfloaterobjectweights.h"
#include "llfloateropenobject.h"
#include "llfloatersimplesnapshot.h"
#include "llfloaterpathfindingcharacters.h"
#include "llfloaterpathfindingconsole.h"
#include "llfloaterpathfindinglinksets.h"
#include "llfloaterpay.h"
#include "llfloaterperformance.h"
#include "llfloaterperms.h"
#include "llfloaterpreference.h"
#include "llaelopreferencesform.h"
#include "llaelogoto.h"
#include "llaelolandestate.h"
#include "llfloaterpreferencesgraphicsadvanced.h"
#include "llfloaterpreferenceviewadvanced.h"
#include "llfloaterpreviewtrash.h"
#include "llfloaterregiondebugconsole.h"
#include "llfloaterregioninfo.h"
#include "llfloaterregionrestarting.h"
#include "llfloaterreporter.h"
#include "llfloatersavecamerapreset.h"
#include "llfloatersaveprefpreset.h"
#include "llfloatersceneloadstats.h"
#include "llfloaterscripting.h"
#include "llfloaterscriptdebug.h"
#include "llfloaterscriptedprefs.h"
#include "llfloaterscriptlimits.h"
#include "llfloatersearch.h"
#include "llfloatersellland.h"
#include "llfloatersettingscolor.h"
#include "llfloatersettingsdebug.h"
#include "llfloatersidepanelcontainer.h"
#include "llfloaterslapptest.h"
#include "llfloatersnapshot.h"
#include "llfloaterspellchecksettings.h"
#include "llfloatertelehub.h"
#include "llfloatertestinspectors.h"
#include "llfloatertestlistview.h"
#include "llfloatertools.h"
#include "llaelobuildtools.h"
#include "llfloatertopobjects.h"
#include "llfloatertos.h"
#include "llfloatertoybox.h"
#include "llfloatertranslationsettings.h"
#include "llfloateruipreview.h"
#include "llfloaterwebcontent.h"
#include "llfloaterwebmodal.h"
#include "llfloatervoicevolume.h"
#include "llfloaterwhitelistentry.h"
#include "llfloaterwindowsize.h"
#include "llfloaterworldmap.h"
#include "llfloaterimcontainer.h"
#include "llinspectavatar.h"
#include "llinspectgroup.h"
#include "llinspectobject.h"
#include "llinspectremoteobject.h"
#include "llinspecttoast.h"
#include "llmaterialeditor.h"
#include "llmoveview.h"
#include "llfloaterimnearbychat.h"
#include "llpanelblockedlist.h"
#include "llpanelprofileclassifieds.h"
#include "llpanelemojicomplete.h"
#include "llpreviewanim.h"
#include "llpreviewgesture.h"
#include "llpreviewnotecard.h"
#include "llpreviewscript.h"
#include "llpreviewsound.h"
#include "llpreviewtexture.h"
#include "llscriptfloater.h"
#include "llsyswellwindow.h"

// *NOTE: Please add files in alphabetical order to keep merges easy.

// handle secondlife:///app/openfloater/{NAME} URLs
const std::string FLOATER_PROFILE("profile");
class LLFloaterOpenHandler : public LLCommandHandler
{
public:
    // requires trusted browser to trigger or an explicit click
    LLFloaterOpenHandler() : LLCommandHandler("openfloater", UNTRUSTED_THROTTLE) { }

    bool canHandleUntrusted(
        const LLSD& params,
        const LLSD& query_map,
        LLMediaCtrl* web,
        const std::string& nav_type) override
    {
        if (params.size() != 1)
        {
            return true; // will fail silently
        }

        std::string fl_name = params[0].asString();

        // External browsers explicitly ask user about opening links
        // so treat "external" same as "clicked" in this case,
        // despite it being treated as untrusted.
        if (nav_type == NAV_TYPE_CLICKED
            || nav_type == NAV_TYPE_EXTERNAL)
        {
            const std::list<std::string> blacklist_clicked = {
                "camera_presets",
                "delete_pref_preset",
                "forget_username",
                "gltf_asset_editor",
                "god_tools",
                "group_picker",
                "hud",
                "incoming_call",
                "linkreplace",
                "message_critical", // Modal!!! Login specific.
                "message_tos", // Modal!!! Login specific.
                "save_pref_preset",
                "save_camera_preset",
                "region_restarting",
                "outfit_snapshot",
                "upload_anim_bvh",
                "upload_anim_anim",
                "upload_image",
                "upload_model",
                "upload_script",
                "upload_sound",
                "bulk_upload",
                "legacy_search"
            };
            return std::find(blacklist_clicked.begin(), blacklist_clicked.end(), fl_name) == blacklist_clicked.end();
        }
        else
        {
            const std::list<std::string> blacklist_untrusted = {
                "360capture",
                "block_timers",
                "appearance",
                "associate_listing",
                "avatar_picker",
                "camera",
                "camera_presets",
                "change_item_thumbnail",
                "classified",
                "add_landmark",
                "delete_pref_preset",
                "env_fixed_environmentent_water",
                "env_fixed_environmentent_sky",
                "env_edit_extdaycycle",
                "font_test",
                "forget_username",
                "gltf_asset_editor",
                "god_tools",
                "group_picker",
                "hud",
                "incoming_call",
                "inventory_thumbnails_helper",
                "linkreplace",
                "mem_leaking",
                "marketplace_validation",
                "message_critical", // Modal!!! Login specific. If this is in use elsewhere, better to create a non modal variant
                "message_tos", // Modal!!! Login specific.
                "mute_object_by_name",
                "new_feature_notification",
                "publish_classified",
                "save_pref_preset",
                "save_camera_preset",
                "region_restarting",
                "script_debug",
                "script_debug_output",
                "sell_land",
                "outfit_snapshot",
                "upload_anim_bvh",
                "upload_anim_anim",
                "upload_image",
                "upload_model",
                "upload_script",
                "upload_sound",
                "bulk_upload",
                "slapp_test",
                "legacy_search"
            };
            return std::find(blacklist_untrusted.begin(), blacklist_untrusted.end(), fl_name) == blacklist_untrusted.end();
        }


        return true;
    }

    bool handle(
        const LLSD& params,
        const LLSD& query_map,
        const std::string& grid,
        LLMediaCtrl* web) override
    {
        if (params.size() != 1)
        {
            return false;
        }

        const std::string floater_name = LLURI::unescape(params[0].asString());
        LLSD key;
        if (floater_name == FLOATER_PROFILE)
        {
            key["id"] = gAgentID;
        }
        LLFloaterReg::showInstance(floater_name, key);

        return true;
    }
};

LLFloaterOpenHandler gFloaterOpenHandler;

void LLViewerFloaterReg::registerFloaters()
{
    if (gNonInteractive)
    {
        return;
    }
    AeloFriendsOnly::start();
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("AurexaRP.Toggle", [](LLUICtrl*,const LLSD&){RPCreatorMode::roleplay();});
    // People menu items open the People & chat window on their tab.
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("AeloPeople.Show", [](LLUICtrl*, const LLSD& tab)
    {
        LLFloaterReg::showInstance("im_container", LLSD().with("aelo_tab", tab.asString()));
    });
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("AeloNearby.Show", [](LLUICtrl*, const LLSD&)
    {
        LLFloaterReg::showInstance("im_container", LLSD().with("aelo_tab", "nearby"));
    });
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("AeloBlocked.Show", [](LLUICtrl*, const LLSD&)
    {
        LLFloaterReg::showInstance("im_container", LLSD().with("aelo_tab", "blocked"));
    });
    RPCreatorMode::registerUI();
    AeloDecorator::registerUI();
    AeloFlycamBar::registerUI();
    AeloAnimSync::registerUI();
    RPSpaces::registerUI();
    RPFlow::registerUI();
    LLUICtrl::EnableCallbackRegistry::currentRegistrar().add("AurexaRP.Enabled", [](LLUICtrl*,const LLSD&){return AurexaRP::enabled();});
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("Aurexa.Inventory", [](LLUICtrl*, const LLSD&)
    {
        LLFloaterReg::toggleInstanceOrBringToFront(LLSD(RPTopBar::inventoryFloater()));
    });
    LLUICtrl::EnableCallbackRegistry::currentRegistrar().add("Aurexa.InventoryOpen", [](LLUICtrl*, const LLSD&)
    {
        const auto* inventory = LLFloaterReg::findInstance(RPTopBar::inventoryFloater());
        return inventory && inventory->isInVisibleChain();
    });
    LLFloaterReg::add("aurexa_onboarding", "floater_aurexa_onboarding.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaOnboarding>);
    LLFloaterReg::add("aurexa_stickers", "floater_aurexa_stickers.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaStickers>);
    LLFloaterReg::add("rp_activity", "floater_rp_activity.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterRPSocial>);
    LLFloaterReg::add("aurexa_roleplay", "floater_aurexa_roleplay.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaRP>);
    LLFloaterReg::add("aurexa_rp_hud", "floater_aurexa_rp_hud.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaRPHUD>);
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("AurexaAO.Toggle", &LLAurexaAO::toolbarClick);
    LLUICtrl::EnableCallbackRegistry::currentRegistrar().add("AurexaAO.Enabled",
        [](LLUICtrl*, const LLSD&) { return LLAurexaAO::instance().enabled(); });
    LLFloaterReg::add("aurexa_rlv", "floater_aurexa_rlv.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaRLV>);
    LLFloaterReg::add("aurexa_sounds", "floater_aurexa_sounds.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaSounds>);
    LLFloaterReg::add("aurexa_toolbar_tools", "floater_aurexa_toolbar_tools.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaToolbarTools>);
    LLFloaterReg::add("aurexa_dock", "floater_aurexa_dock.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaDock>);
    LLFloaterReg::add("aelo_bulk_mesh", "floater_aelo_bulk_mesh.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloBulkMesh>);
    LLFloaterReg::add("aelo_photo_studio", "floater_aelo_photo_studio.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloPhotoStudio>);
    LLFloaterReg::add("aelo_outfit_capture", "floater_aelo_outfit_capture.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<RPOutfitCards::Capture>);
    LLFloaterReg::add("aelo_outfit_catalog", "floater_aelo_outfit_catalog.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<RPOutfitCatalog::Catalog>);
    LLFloaterReg::add("aelo_outfit_card", "floater_aelo_outfit_card.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<AeloOutfitCard::Floater>);
    LLFloaterReg::add("aelo_shoe_contact", "floater_aelo_shoe_contact.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloShoeContact>);
    LLFloaterReg::add("aelo_render_preview", "floater_aelo_render_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloRenderPreview>);
    LLFloaterReg::add("aelo_replay", "floater_aelo_replay.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<AeloReplay::Floater>);
    LLFloaterReg::add("rp_creator_stores", "floater_rp_creator_stores.xml", &LLFloaterReg::build<RPStoreBuilder::Browser>);
    LLFloaterReg::add("rp_creator_store", "floater_rp_creator_stores.xml", &LLFloaterReg::build<RPStoreBuilder::Browser>);
    LLFloaterReg::add("rp_store_editor", "floater_rp_store_editor.xml", &LLFloaterReg::build<RPStoreBuilder::Editor>);
    LLFloaterReg::add("aelo_align", "floater_aelo_align.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloAlign>);
    LLFloaterReg::add("aelo_weather", "floater_aelo_weather.xml", &LLFloaterReg::build<AeloWeather::Floater>);
    LLFloaterReg::add("aelo_photo_session", "floater_aelo_photo_session.xml", &LLFloaterReg::build<AeloPhotoSession::Floater>);
    LLFloaterReg::add("aelo_surface_placement", "floater_aelo_surface_placement.xml", &LLFloaterReg::build<AeloSurfacePlacement::Floater>);
    LLFloaterReg::add("aelo_lookat", "floater_aelo_lookat.xml", &LLFloaterReg::build<AeloLookAt::Floater>);
    LLFloaterReg::add("aelo_rp_home_actions", "floater_aelo_rp_home_actions.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloHomeActions>);
    LLFloaterReg::add("aelo_rp_label", "floater_aelo_rp_label.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloRPLabel>);
    LLFloaterReg::add("aelo_rp_label_banner", "floater_aelo_rp_label_banner.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloRPLabelBanner>);
    LLFloaterReg::add("aelo_rp_label_home", "floater_aelo_rp_label_home.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloRPLabelHome>);
    LLFloaterReg::add("aelo_settings", "floater_aelo_settings.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloSettings>);
    LLFloaterReg::add("aelo_area_search", "floater_aelo_area_search.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloAreaSearch>);
    LLFloaterReg::add("aelo_group", "floater_aelo_group.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloGroup>);
    LLFloaterReg::add("aelo_graphics", "floater_aelo_graphics.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloGraphics>);
    LLFloaterReg::add("aelo_rp_build", "floater_aelo_rp_build.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloRPBuild>);
    LLFloaterReg::add("aelo_rp_dashboard", "floater_aelo_rp_dashboard.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloRPDashboard>);
    LLFloaterReg::add("aelo_flycam", "floater_aelo_flycam.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloFlycam>);
    LLFloaterReg::add("aelo_now_playing", "floater_aelo_now_playing.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloNowPlaying>);
    LLFloaterReg::add("aurexa_tools", "floater_aurexa_tools.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaTools>);
    LLFloaterReg::add("aurexa_avatar_tools", "floater_aurexa_avatar_tools.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaTools>);
    LLFloaterReg::add("aurexa_decorate", "floater_aurexa_decorate.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaTools>);
    LLFloaterReg::add("aurexa_experience", "floater_aurexa_experience.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaExperience>);
    LLFloaterReg::add("aurexa_shape_import","floater_aurexa_shape_import.xml",(LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaShapeImport>);
    LLFloaterReg::add("aurexa_people", "floater_aurexa_people.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaPeople>);
    LLFloaterReg::add("aurexa_nearby", "floater_aurexa_nearby.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaNearby>);
    LLFloaterReg::add("aurexa_camera_motion", "floater_aurexa_camera_motion.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaCameraMotion>);
    LLFloaterReg::add("aurexa_live_preview", "floater_aurexa_live_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaLivePreview>);
    LLFloaterReg::add("aurexa_pose", "floater_aurexa_pose.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaPose>);
    LLFloaterReg::add("aelo_pose_stand", "floater_aelo_pose_stand.xml", &LLFloaterReg::build<LLFloaterAeloPoseStand>);
    LLFloaterReg::add("aurexa_sparkles", "floater_aurexa_sparkles.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaSparkles>);
    LLFloaterReg::add("aurexa_graphics", "floater_aurexa_graphics.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaGraphics>);
    LLFloaterReg::add("aurexa_packer", "floater_aurexa_packer.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaPacker>);
    LLFloaterReg::add("aurexa_creator", "floater_aurexa_creator.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaCreator>);
    LLFloaterReg::add("aurexa_login_background", "floater_aurexa_login_background.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaLoginBackground>);
    LLFloaterReg::add("aelo_volume_mixer", "floater_aelo_volume_mixer.xml", &LLFloaterReg::build<LLFloaterAeloVolumeMixer>);
    LLFloaterReg::add("aelo_sidekick", "floater_aelo_sidekick.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloSidekick>);
    LLFloaterReg::add("aurexa_home", "floater_aurexa_home.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaHome>);
    LLFloaterReg::add("aurexa_environment", "floater_aurexa_environment.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaEnvironment>);
    LLFloaterReg::add("aurexa_overhead", "floater_aurexa_overhead.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloater>);
    LLFloaterReg::add("aurexa_help", "floater_aurexa_help.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaHelp>);
    LLFloaterReg::add("aurexa_stores", "floater_aurexa_stores.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaStores>);
    AurexaShopAccount::registerUI();AurexaShop::registerDetailUI();AurexaShopUpload::registerUI();AurexaVisibility::registerUI();
    LLFloaterReg::add("aurexa_shop", "floater_aurexa_shop.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaShop>);
    LLFloaterReg::add("aelo_watch_together", "floater_aelo_watch_together.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloWatchTogether>);
    AeloChatMedia::registerPlayer();
    AeloAccountSwitch::registerFloater();
    LLFloaterReg::add("aurexa_theme", "floater_aurexa_theme.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaTheme>);
    LLFloaterReg::add("aurexa_ao", "floater_aurexa_ao.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaAO>);
    // *NOTE: Please keep these alphabetized for easier merges

    LLFloaterAboutUtil::registerFloater();
    LLFloaterReg::add("360capture", "floater_360capture.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloater360Capture>);
    LLFloaterReg::add("block_timers", "floater_fast_timers.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFastTimerView>);
    LLFloaterReg::add("about_land", "floater_about_land.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterLand>);
    LLFloaterReg::add("appearance", "floater_my_appearance.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSidePanelContainer>);
    LLFloaterReg::add("associate_listing", "floater_associate_listing.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAssociateListing>);
    LLFloaterReg::add("auction", "floater_auction.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAuction>);
    LLFloaterReg::add("avatar_picker", "floater_avatar_picker.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAvatarPicker>);
    LLFloaterReg::add("avatar_welcome_pack", "floater_avatar_welcome_pack.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAvatarWelcomePack>);
    LLFloaterReg::add("avatar_render_settings", "floater_avatar_render_settings.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAvatarRenderSettings>);
    LLFloaterReg::add("avatar_textures", "floater_avatar_textures.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAvatarTextures>);

    LLFloaterReg::add("ban_duration", "floater_ban_duration.xml", &LLFloaterReg::build<LLFloaterBanDuration>);
    LLFloaterReg::add("beacons", "floater_beacons.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterBeacons>);
    LLFloaterReg::add("bulk_perms", "floater_bulk_perms.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterBulkPermission>);
    LLFloaterReg::add("buy_currency", "floater_buy_currency.xml", &LLFloaterBuyCurrency::buildFloater);
    LLFloaterReg::add("buy_currency_html", "floater_buy_currency_html.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterBuyCurrencyHTML>);
    LLFloaterReg::add("buy_land", "floater_buy_land.xml", &LLFloaterBuyLand::buildFloater);
    LLFloaterReg::add("buy_object", "floater_aelo_buy.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterBuy>);
    LLFloaterReg::add("buy_object_contents", "floater_aelo_buy.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterBuyContents>);
    LLFloaterReg::add("build", "floater_tools.xml", &LLFloaterReg::build<LLAeloBuildTools>);
    LLFloaterReg::add("build_options", gSavedSettings.getBOOL("AeloScrollableBuildTools") ?
        "floater_aelo_build_options.xml" : "floater_build_options.xml",
        &LLFloaterReg::build<LLFloaterBuildOptions>);
    LLFloaterReg::add("bulk_upload", "floater_bulk_upload.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterBulkUpload>);
    LLFloaterReg::add("bumps", "floater_bumps.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterBump>);

    LLFloaterReg::add("camera", "floater_camera.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterCamera>);
    LLFloaterReg::add("camera_presets", "floater_camera_presets.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterCameraPresets>);
    LLFloaterReg::add("chat_voice", "floater_voice_chat_volume.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterChatVoiceVolume>);
    LLFloaterReg::add("change_item_thumbnail", "floater_change_item_thumbnail.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterChangeItemThumbnail>);
    LLFloaterReg::add("nearby_chat", "floater_im_session.xml", (LLFloaterBuildFunc)&LLFloaterIMNearbyChat::buildFloater);
    LLFloaterReg::add("chat_mention_picker", "floater_chat_mention_picker.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterChatMentionPicker>);
    LLFloaterReg::add("classified", "floater_classified.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterClassified>);
    LLFloaterReg::add("compile_queue", "floater_script_queue.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterCompileQueue>);
    LLFloaterReg::add("conversation", "floater_conversation_log.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterConversationLog>);
    LLFloaterReg::add("add_landmark", "floater_create_landmark.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterCreateLandmark>);

    LLFloaterReg::add("delete_pref_preset", "floater_delete_pref_preset.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterDeletePrefPreset>);
    LLFloaterReg::add("destinations", "floater_destinations.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterDestinations>);

    LLFloaterReg::add("emoji_picker", "floater_emoji_picker.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterEmojiPicker>);
    LLFloaterReg::add("emoji_complete", "floater_emoji_complete.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterEmojiComplete>);

    LLFloaterReg::add("env_fixed_environmentent_water", "floater_fixedenvironment.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterFixedEnvironmentWater>);
    LLFloaterReg::add("env_fixed_environmentent_sky", "floater_fixedenvironment.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterFixedEnvironmentSky>);

    LLFloaterReg::add("aelo_acoustics", "floater_aelo_acoustics.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloater>);
    LLFloaterReg::add("env_adjust_snapshot", "floater_adjust_environment.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterEnvironmentAdjust>);

    LLFloaterReg::add("env_edit_extdaycycle", "floater_edit_ext_day_cycle.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterEditExtDayCycle>);
    LLFloaterReg::add("my_environments", "floater_my_environments.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMyEnvironment>);

    LLFloaterReg::add("event", "floater_event.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterEvent>);
    LLFloaterReg::add("experiences", "floater_experiences.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterExperiences>);
    LLFloaterReg::add("experience_profile", "floater_experienceprofile.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterExperienceProfile>);
    LLFloaterReg::add("experience_search", "floater_experience_search.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterExperiencePicker>);

    LLFloaterReg::add("font_test", "floater_font_test.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterFontTest>);
    LLFloaterReg::add("forget_username", "floater_forget_user.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterForgetUser>);

    LLFloaterReg::add("gesture_autocomplete_picker", "floater_gesture_autocomplete_picker.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterGestureAutocompletePicker>);
    LLFloaterReg::add("gestures", "floater_gesture.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterGesture>);
    LLFloaterReg::add("gltf_asset_editor", "floater_gltf_asset_editor.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterGLTFAssetEditor>);
    LLFloaterReg::add("god_tools", "floater_god_tools.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterGodTools>);
    LLFloaterReg::add("grid_status", "floater_grid_status.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterGridStatus>);
    LLFloaterReg::add("group_picker", "floater_choose_group.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterGroupPicker>);

    LLFloaterReg::add("help_browser", "floater_help_browser.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterHelpBrowser>);
    LLFloaterReg::add("edit_hover_height", "floater_edit_hover_height.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterHoverHeight>);
    LLFloaterReg::add("hud", "floater_hud.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterHUD>);

    LLFloaterReg::add("impanel", "floater_im_session.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterIMSession>);
    LLFloaterReg::add("im_container", "floater_im_container.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterIMContainer>);
    LLFloaterReg::add("im_well_window", "floater_sys_well.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLIMWellWindow>);
    LLFloaterReg::add("incoming_call", "floater_incoming_call.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLIncomingCallDialog>);
    LLFloaterReg::add("aurexa_inventory", "floater_aurexa_inventory.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexa>);
    LLFloaterReg::add("aelo_inventory_sort", "floater_aelo_inventory_sort.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloInventorySort>);
    LLFloaterReg::add("aelo_chat_switcher", "floater_aelo_chat_switcher.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloChatSwitcher>);
    LLFloaterReg::add("aelo_phone", "floater_aelo_phone.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloPhone>);
    LLFloaterReg::add("aelo_outfits", "floater_aelo_outfits.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloOutfits>);
    LLFloaterReg::add("aelo_shape_mixer", "floater_aelo_shape_mixer.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloShapeMixer>);
    LLFloaterReg::add("aelo_unpack", "floater_aelo_unpack.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloUnpack>);
    LLFloaterReg::add("aelo_avatar_editor", "floater_aelo_avatar_editor.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloAvatarEditor>);
    LLFloaterReg::add("aelo_together", "floater_aelo_together.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloTogether>);
    LLFloaterReg::add("aelo_smart_camera", "floater_aelo_smart_camera.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloSmartCamera>);
    LLFloaterReg::add("aelo_dollhouse", "floater_aelo_dollhouse.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloDollhouse>);
    LLFloaterReg::add("aelo_dollhouse_help", "floater_aelo_dollhouse_help.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloDollhouseHelp>);
    LLFloaterReg::add("aelo_dollhouse_menu", "floater_aelo_dollhouse_menu.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloDollhouseMenu>);
    LLFloaterReg::add("aelo_body_motion", "floater_aelo_body_motion.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloBodyMotion>);
    AeloMotionShare::registerMenu();
    AeloShoes::registerMenu();
    LLFloaterReg::add("aelo_accessory_motion", "floater_aelo_accessory_motion.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloAccessoryMotion>);
    LLFloaterReg::add("aelo_tryon_queue", "floater_aelo_tryon_queue.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloTryOn>);
    LLFloaterReg::add("aelo_inventory_flow", "floater_aelo_inventory_flow.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloInventoryFlow>);
    LLFloaterReg::add("aelo_wear_favorites", "floater_aelo_wear_favorites.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloWearFavorites>);
    LLFloaterReg::add("aelo_inventory_window", "floater_aelo_inventory_window.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloInventoryFlow>);
    // One window for people and chats. "people" is still built for the group
    // pages inside it; see LLFloaterSidePanelContainer::showPanel.
    const auto peopleTab = [](const LLSD& key)
    {
        std::string tab = key.isMap() ? key["people_panel_tab_name"].asString() : key.asString();
        if (tab == "groups_panel") tab = "groups";
        else if (tab == "nearby_panel") tab = "nearby";
        else if (tab == "blocked_panel") tab = "blocked";
        else if (tab == "friends_panel") tab = "friends";
        return LLSD().with("aelo_tab", tab.empty() ? std::string("all") : tab);
    };
    AeloFloaterRedirect::add("aelo_people", "im_container", peopleTab);
    AeloFloaterRedirect::add("people", "im_container", peopleTab);
    AeloFloaterRedirect::add("aelo_nearby_people", "im_container", [](const LLSD&) { return LLSD().with("aelo_tab", "nearby"); });
    AeloFloaterRedirect::add("aurexa_nearby", "im_container", [](const LLSD&) { return LLSD().with("aelo_tab", "nearby_chat"); });
    // One inventory. The classic window is still built hidden, for its rules and
    // for code that reads from it, but every way to show it opens the new one.
    AeloFloaterRedirect::add("inventory", "aelo_inventory_flow", [](const LLSD& key) { return key.isMap() ? key : LLSD(); });
    AeloFloaterRedirect::add("aurexa_inventory", "aelo_inventory_flow", [](const LLSD& key) { return key.isMap() ? key : LLSD(); });
    // One outfits window. The classic Appearance window still edits clothes,
    // hair and eyes, and is there on purpose from Classic in the new one.
    AeloFloaterRedirect::add("appearance", "aelo_outfits", [](const LLSD& key)
    {
        const std::string type = key.isMap() ? key["type"].asString() : std::string();
        if (type == "my_outfits") return LLSD().with("tab", "outfits");
        if (type == "now_wearing" || type == "edit_outfit") return LLSD().with("tab", "layers");
        if (type == "edit_physics" || type == "edit_shape") return LLSD().with("tab", "body");
        return LLSD();
    });
    LLFloaterReg::add("aelo_updater", "floater_aelo_updater.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloUpdater>);
    LLFloaterReg::add("aelo_search_everything", "floater_aelo_search_everything.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloSearchEverything>);
    LLFloaterReg::add("inventory", "floater_aurexa_inventory.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexa>);
    LLFloaterReg::add("aurexa_rp_inventory", "floater_aurexa_rp_inventory.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAurexaRPInventory>);
    LLFloaterReg::add("inspect", "floater_inspect.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterInspect>);
    LLFloaterReg::add("inventory_thumbnails_helper", "floater_inventory_thumbnails_helper.xml", (LLFloaterBuildFunc) &LLFloaterReg::build<LLFloaterInventoryThumbnailsHelper>);
    LLFloaterReg::add("item_properties", "floater_item_properties.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterItemProperties>);
    LLFloaterReg::add("task_properties", "floater_task_properties.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterItemProperties>);
    LLFloaterReg::add("inventory_settings", "floater_inventory_settings.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterInventorySettings>);
    LLFloaterReg::add("join", "floater_join.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterJoin>);
    LLInspectAvatarUtil::registerFloater();
    LLInspectGroupUtil::registerFloater();
    LLInspectObjectUtil::registerFloater();
    LLInspectRemoteObjectUtil::registerFloater();
    LLFloaterVoiceVolumeUtil::registerFloater();
    LLNotificationsUI::registerFloater();
    LLFloaterDisplayNameUtil::registerFloater();

    LLFloaterReg::add("lagmeter", "floater_lagmeter.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterLagMeter>);
    LLFloaterReg::add("land_holdings", "floater_land_holdings.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterLandHoldings>);
    LLFloaterReg::add("linkreplace", "floater_linkreplace.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterLinkReplace>);
    LLFloaterReg::add("load_pref_preset", "floater_load_pref_preset.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterLoadPrefPreset>);

    LLFloaterReg::add("mem_leaking", "floater_mem_leaking.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMemLeak>);

    LLFloaterReg::add("media_settings", "floater_media_settings.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMediaSettings>);
    LLFloaterReg::add("marketplace", "floater_marketplace.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMarketplace>);
    LLFloaterReg::add("marketplace_listings", "floater_marketplace_listings.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMarketplaceListings>);
    LLFloaterReg::add("marketplace_validation", "floater_marketplace_validation.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMarketplaceValidation>);
    LLFloaterReg::add("maturity_dialog", "floater_maturity_dialog.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMaturityDialog>);
    LLFloaterReg::add("message_critical", "floater_critical.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterTOS>);
    LLFloaterReg::add("message_tos", "floater_tos.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterTOS>);
    LLFloaterReg::add("moveview", "floater_moveview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMove>);
    LLFloaterReg::add("mute_object_by_name", "floater_mute_object.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterGetBlockedObjectName>);
    LLFloaterReg::add("mini_map", "floater_map.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMap>);
    LLFloaterReg::add("new_feature_notification", "floater_new_feature_notification.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterNewFeatureNotification>);

    LLFloaterReg::add("notifications_console", "floater_notifications_console.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterNotificationConsole>);

    LLFloaterReg::add("notification_well_window", "floater_notifications_tabbed.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterNotificationsTabbed>);

    LLFloaterReg::add("object_weights", "floater_object_weights.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterObjectWeights>);
    LLFloaterReg::add("openobject", "floater_openobject.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterOpenObject>);
    LLFloaterReg::add("outgoing_call", "floater_outgoing_call.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLOutgoingCallDialog>);
    LLFloaterPayUtil::registerFloater();

    LLFloaterReg::add("pathfinding_characters", "floater_pathfinding_characters.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPathfindingCharacters>);
    LLFloaterReg::add("pathfinding_linksets", "floater_pathfinding_linksets.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPathfindingLinksets>);
    LLFloaterReg::add("pathfinding_console", "floater_pathfinding_console.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPathfindingConsole>);
    LLFloaterReg::add("people", "floater_people.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSidePanelContainer>);
    LLFloaterReg::add("performance", "floater_performance.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPerformance>);
    LLFloaterReg::add("perms_default", "floater_perms_default.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPermsDefault>);
    LLFloaterReg::add("places", "floater_places.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSidePanelContainer>);
    static LLPanelInjector<LLAeloInventoryPreferences> aelo_inventory_preferences("panel_aelo_inventory_preferences");
    static LLPanelInjector<LLAeloRLVPreferences> aelo_rlv_preferences("panel_aelo_rlv_preferences");
    // The classic preferences window is retired. It is still built hidden for
    // graphics presets and other code that reads from it, but every time it
    // would be shown, the Aelo Settings window opens on the matching page.
    if (gSavedSettings.getBOOL("AeloResponsivePreferences"))
        LLFloaterReg::add("preferences", "floater_aelo_preferences.xml", &LLFloaterReg::build<LLAeloPreferences>);
    else
        LLFloaterReg::add("preferences", "floater_preferences.xml", &LLFloaterReg::build<LLFloaterPreference>);
    AeloFloaterRedirect::add("preferences", "aelo_settings", [](const LLSD& key)
    {
        // Classic tab names, and the page each one became.
        static const std::map<std::string, std::string, std::less<>> pages{
            {"general", "general"}, {"display", "graphics"}, {"graphics", "graphics"},
            {"audio", "sound"}, {"sound", "sound"}, {"chat", "chat"}, {"im", "privacy"},
            {"privacy", "privacy"}, {"colors", "colors"}, {"move", "move"},
            {"controls", "controls"}, {"msgs", "notifications"}, {"setup", "network"},
            {"advanced1", "advanced"}, {"advanced", "advanced"}};
        const auto page = pages.find(key.asString());
        return page == pages.end() ? LLSD() : LLSD(page->second);
    });
    LLFloaterReg::add("aelo_go_to", "floater_aelo_go_to.xml", &LLFloaterReg::build<LLAeloGoTo>);
    LLFloaterReg::add("aelo_land_estate", "floater_aelo_land_estate.xml", &LLFloaterReg::build<LLAeloLandEstate>);
    LLFloaterReg::add("prefs_graphics_advanced", "floater_preferences_graphics_advanced.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPreferenceGraphicsAdvanced>);
    LLFloaterReg::add("prefs_view_advanced", "floater_preferences_view_advanced.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPreferenceViewAdvanced>);
    LLFloaterReg::add("prefs_proxy", "floater_preferences_proxy.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPreferenceProxy>);
    LLFloaterReg::add("prefs_spellchecker_import", "floater_spellcheck_import.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSpellCheckerImport>);
    LLFloaterReg::add("prefs_translation", "floater_translation_settings.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterTranslationSettings>);
    LLFloaterReg::add("prefs_spellchecker", "floater_spellcheck.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSpellCheckerSettings>);
    LLFloaterReg::add("prefs_autoreplace", "floater_autoreplace.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAutoReplaceSettings>);
    LLFloaterReg::add("pref_joystick", "floater_joystick.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterJoystick>);
    LLFloaterReg::add("preview_anim", "floater_preview_animation.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLPreviewAnim>, "preview");
    LLFloaterReg::add("preview_conversation", "floater_conversation_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterConversationPreview>);
    LLFloaterReg::add("preview_gesture", "floater_preview_gesture.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLPreviewGesture>, "preview");
    LLFloaterReg::add("preview_notecard", "floater_preview_notecard.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLPreviewNotecard>, "preview");
    LLFloaterReg::add("preview_script", "floater_script_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLPreviewLSL>, "preview");
    LLFloaterReg::add("preview_scriptedit", "floater_live_lsleditor.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLLiveLSLEditor>, "preview");
    LLFloaterReg::add("preview_sound", "floater_preview_sound.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLPreviewSound>, "preview");
    LLFloaterReg::add("preview_texture", "floater_preview_texture.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLPreviewTexture>, "preview");
    LLFloaterReg::add("preview_trash", "floater_preview_trash.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterPreviewTrash>);
    LLFloaterReg::add("publish_classified", "floater_publish_classified.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLPublishClassifiedFloater>);
    LLFloaterReg::add("save_pref_preset", "floater_save_pref_preset.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSavePrefPreset>);
    LLFloaterReg::add("save_camera_preset", "floater_save_camera_preset.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSaveCameraPreset>);
    LLFloaterReg::add("script_colors", "floater_script_ed_prefs.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterScriptEdPrefs>);

    LLFloaterReg::add("material_editor", "floater_material_editor.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLMaterialEditor>);
    LLFloaterReg::add("live_material_editor", "floater_live_material_editor.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLMaterialEditor>);

    LLFloaterReg::add("telehubs", "floater_telehub.xml",&LLFloaterReg::build<LLFloaterTelehub>);
    LLFloaterReg::add("test_inspectors", "floater_test_inspectors.xml", &LLFloaterReg::build<LLFloaterTestInspectors>);
    //LLFloaterReg::add("test_list_view", "floater_test_list_view.xml",&LLFloaterReg::build<LLFloaterTestListView>);
    LLFloaterReg::add("test_textbox", "floater_test_textbox.xml", &LLFloaterReg::build<LLFloater>);
    LLFloaterReg::add("test_text_editor", "floater_test_text_editor.xml", &LLFloaterReg::build<LLFloater>);
    LLFloaterReg::add("test_widgets", "floater_test_widgets.xml", &LLFloaterReg::build<LLFloater>);
    LLFloaterReg::add("top_objects", "floater_top_objects.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterTopObjects>);
    LLFloaterReg::add("toybox", "floater_toybox.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterToybox>);

    LLFloaterReg::add("reporter", "floater_report_abuse.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterReporter>);
    LLFloaterReg::add("reset_queue", "floater_script_queue.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterResetQueue>);
    LLFloaterReg::add("region_debug_console", "floater_region_debug_console.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterRegionDebugConsole>);
    LLFloaterReg::add("region_info", "floater_region_info.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterRegionInfo>);
    LLFloaterReg::add("region_restarting", "floater_region_restarting.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterRegionRestarting>);

    LLFloaterReg::add("script_debug", "floater_script_debug.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterScriptDebug>);
    LLFloaterReg::add("script_debug_output", "floater_script_debug_panel.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterScriptDebugOutput>);
    LLFloaterReg::add("script_floater", "floater_script.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLScriptFloater>);
    LLFloaterReg::add("script_limits", "floater_script_limits.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterScriptLimits>);
    LLFloaterReg::add("scripting_settings", "floater_scripting_settings.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterScripting>);
    LLFloaterReg::add("my_scripts", "floater_my_scripts.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterMyScripts>);
    LLFloaterReg::add("sell_land", "floater_sell_land.xml", &LLFloaterSellLand::buildFloater);
    LLFloaterReg::add("settings_color", "floater_settings_color.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSettingsColor>);
    LLFloaterReg::add("settings_debug", "floater_settings_debug.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSettingsDebug>);
    LLFloaterReg::add("stats", "floater_stats.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloater>);
    LLFloaterReg::add("start_queue", "floater_script_queue.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterRunQueue>);
    LLFloaterReg::add("scene_load_stats", "floater_scene_load_stats.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSceneLoadStats>);
    LLFloaterReg::add("stop_queue", "floater_script_queue.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterNotRunQueue>);
    LLFloaterReg::add("snapshot", "floater_snapshot.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSnapshot>);
    LLFloaterReg::add("simple_snapshot", "floater_simple_snapshot.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSimpleSnapshot>);
    LLFloaterReg::add("search", "floater_search.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSearch>);
    LLFloaterReg::add("legacy_search", "floater_directory.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterDirectory>);
    // The one profile window; the older tabbed one is gone.
    LLFloaterReg::add("profile", "floater_aelo_profile.xml",(LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloProfile>);
    LLFloaterReg::add("aelo_profile_edit", "floater_aelo_profile_edit.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloProfileEdit>);
    LLFloaterReg::add("aelo_decor_grid", "floater_aelo_decor_grid.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloDecorGrid>);
    LLFloaterReg::add("slapp_test", "floater_test_slapp.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSLappTest>);

    LLFloaterUIPreviewUtil::registerFloater();
    LLFloaterReg::add("upload_anim_bvh", "floater_animation_bvh_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterBvhPreview>, "upload");
    LLFloaterReg::add("upload_anim_anim", "floater_animation_anim_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAnimPreview>, "upload");
    LLFloaterReg::add("upload_image", "floater_image_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterImagePreview>, "upload");
    LLFloaterReg::add("upload_model", "floater_model_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterModelPreview>, "upload");
    LLFloaterReg::add("upload_script", "floater_script_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterScriptPreview>, "upload");
    LLFloaterReg::add("upload_sound", "floater_sound_preview.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterSoundPreview>, "upload");

    LLFloaterReg::add("web_content", "floater_web_content.xml", (LLFloaterBuildFunc)&LLFloaterWebContent::create);
    LLFloaterReg::add("web_modal", "floater_web_modal.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterWebModal>);
    LLFloaterReg::add("whitelist_entry", "floater_whitelist_entry.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterWhiteListEntry>);
    LLFloaterReg::add("window_size", "floater_window_size.xml", &LLFloaterReg::build<LLFloaterWindowSize>);
    LLFloaterReg::add("world_map", "floater_world_map.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterWorldMap>);

    // *NOTE: Please keep these alphabetized for easier merges

    LLFloaterReg::registerControlVariables(); // Make sure visibility and rect controls get preserved when saving
}
