/** Orbit viewer HUD. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrptopbar.h"
#include "llaeloartdownloads.h"
#include "llaelolinktext.h"
#include "llfloateraelorenderpreview.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "llrptopbarpolicy.h"
#include "llrphudlayout.h"
#include "llrpcompassart.h"
#include "llrptoolabout.h"
#include "llrptoolcatalog.h"
#include "llaelotoolstrip.h"
#include "llaelotoolstrippolicy.h"

#include "llaelophotostudio.h"
#include "llaeloflycam.h"
#include "llaelohudpack.h"
#include "llaelomotionrender.h"
#include "llaeloframepolicy.h"
#include "llaurexadock.h"
#include "llaurexaprofiledraw.h"
#include <optional>
#include "llaurexaglass.h"
#include "llaurexashop.h"
#include "llaelodockbands.h"
#include "llaurexarp.h"
#include "llaurexarpobjects.h"
#include "llfloateraurexarp.h"
#include "llaurexathemepalette.h"
#include "rpsocial.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llavatariconctrl.h"
#include "llbuycurrencyhtml.h"
#include "llbutton.h"
#include "llaelokeymotion.h"
#include "llaelokeycanvas.h"
#include "llcommandmanager.h"
#include "llchicletbar.h"
#include "llchiclet.h"
#include "llcallingcard.h"
#include "llimage.h"
#include "lldir.h"
#include "llfile.h"
#include "workqueue.h"
#include "tinygltf/stb_image.h"
#include <map>
#include <memory>
#include "llfavoritesbar.h"
#include "llfloaterreg.h"
#include "llfloaterimsession.h"
#include "llconversationmodel.h"
#include "llfloaterimcontainer.h"
#include "llfloateraurexarpinventory.h"
#include "llfloaternotificationstabbed.h"
#include "llgroupmgr.h"
#include "lldockcontrol.h"
#include "llfocusmgr.h"
#include "llchannelmanager.h"
#include "llscreenchannel.h"
#include "lltooltip.h"
#include "lllocalcliprect.h"
#include "lltimer.h"
#include "llenvironment.h"
#include "llcallbacklist.h"
#include "llpanelpeoplemenus.h"
#include "llaeloavatarportrait.h"
#include "llaeloavatarphoto.h"
#include "llsettingssky.h"
#include "llsettingsvo.h"
#include "llviewerobjectlist.h"
#include "llaelopocketdrag.h"
#include "rpspaces/llrpspacesproviders.h"
#include "llaelobackgroundbudget.h"
#include "llframetimer.h"
#include "llimview.h"
#include "llinventorymodel.h"
#include "llinventoryfunctions.h"
#include "llinventoryobserver.h"
#include "llappearancemgr.h"
#include "llwearabletype.h"
#include "lldiriterator.h"
#include <deque>
#include <limits>
#include <vector>
#include "lllandmark.h"
#include "lllandmarklist.h"
#include "lllandmarkactions.h"
#include "lllineeditor.h"
#include "llmodaldialog.h"
#include "lldraghandle.h"
#include "llaelovoid.h"
#include "llaeloparadox.h"
#include "llrootview.h"
#include "llinventorybridge.h"
#include "llviewertexturelist.h"
#include "llviewerjoystick.h"
#include "llmutelist.h"
#include "llnavigationbar.h"
#include "llaelogoto.h"
#include "llaelolandestate.h"
#include "llnotificationhandler.h"
#include "llnotifications.h"
#include "llpanel.h"
#include "llaeloinkmischief.h"
#include "llaeloreferenceheader.h"
#include "llaeloheaderkeys.h"
#include "llparcel.h"
#include "llpanelmaininventory.h"
#include "llrender2dutils.h"
#include "llstatusbar.h"
#include "llstartup.h"
#include "llsdutil.h"
#include "llteleporthistory.h"
#include "llteleporthistorystorage.h"
#include "llsdutil_math.h"
#include "llaeloportal.h"
#include "lltoolbarview.h"
#include "lltrans.h"
#include "lluiimage.h"
#include "lluicolortable.h"
#include "lluictrlfactory.h"
#include "llui.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewermenu.h"
#include "llviewerparcelmgr.h"
#include "llsurface.h"
#include "llviewerregion.h"
#include "llviewerstats.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llvoiceclient.h"
#include "rpspaces/llrpspaces.h"
#include "rpflow/llrpflow.h"
#include "llworld.h"

#include "llaelomurmurview.h"
#include "llaelothorncamera.h"
#include "llaelodollhouse.h"
#include "llaelovesper.h"
#include "llaelofrequencybeat.h"
#include "llaelotriopass.h"
#include "llaelotriohum.h"
#include "llaelomonoglide.h"
#include "llaelomonolustre.h"
#include "llaeloicongeometry.h"
#include "llrendertarget.h"
#include "llaelofrequencyreveal.h"
#include "llaelofrequencyscene.h"
#include "llaelomeridiansky.h"
#include "llaudioengine.h"
#include "llvieweraudio.h"
#include "llaelopaymath.h"
#include <array>
#include <cmath>
#include <ctime>
#include <functional>
#include <algorithm>
#include <set>
#include <sstream>
#include <string_view>
#include "llaelomotion.h"
#include "llaeloisolineridge.h"
#include "llaelomeridianclock.h"
#include "llaelosidekickart.h"
#include "llaelosidekickcollection.h"
#include "llaelotraceview.h"
#include "llaelobeat.h"
#include "llaurexaaudio.h"
#include "lltoolmgr.h"
#include "llselectmgr.h" // lltoolpie.h needs it whole on the Mac
#include "lltoolpie.h"
#include "llkeyboard.h"
#include "llrand.h"
#include "llfloatersidepanelcontainer.h"
#include "llfloateraelovolumemixer.h"
#include "llaurexarlv.h"
#include "llaelonearbyribbon.h"
#include "llaelowallet.h"
#include "llaelowalletpolicy.h"
#include "llfloaterimnearbychat.h"
#include "llgesturemgr.h"
#include "llmultigesture.h"
#include "llchat.h"
#include "llaelosearcheverything.h"
#include "llaelohaloicons.h"
#include "llaeloupdater.h"
#include "llaelogift.h"
#include "llaelochatheadspolicy.h"
#include "llscriptfloater.h"
#include "llnotifications.h"
#include "llworld.h"
#include "llaelosignaturerest.inc"

// Notices that become Halo cards. Object dialogs (script menus, "load web page",
// object item gifts) keep their own dialog windows instead.
static bool haloCard(const LLNotificationPtr& n)
{
    const std::string type = n->getType();
    if (type != "notify" && type != "offer" && type != "groupnotify" && type != "notifytip") return false;
    // The object dialogs LLScriptFloaterManager handles, by name. Asking it
    // instead writes a warning to the log for every other notice, and the
    // bar checks them all a few times a second (750 lines a second with 99+).
    static const std::set<std::string> objectDialogs{
        "ScriptDialog", "ScriptDialogGroup", "LoadWebPage", "ObjectGiveItem", "OwnObjectGiveItem"};
    return !objectDialogs.count(n->getName());
}

namespace
{
constexpr S32 RAIL_COUNT = 8;
constexpr S32 GAUGE_COUNT = 5;
constexpr S32 SLOT_COUNT = 9;
constexpr S32 ROW_COUNT = 10;
constexpr S32 PIN_COUNT = 6;
constexpr S32 TOOL_SLOTS = 14;
constexpr F32 DEG = F_PI / 180.f;
// A new or reset Everyday dock shows only everyday actions beside the
// reserved left rail (inventory, people, search, map). Everything else stays
// one click away, grouped by task, under All tools. Saved layouts are kept.
constexpr std::array<const char*, 5> actionCommands{
    "snapshot", "appearance", "aurexa_environment", "chat", "speak"};
constexpr std::array<const char*, 0> contextCommands{};
// Saved Everyday layouts from before the redesign are kept under this key.
constexpr const char* redesignBackup = "Everyday before redesign";
using Dock = RPTopBar::ToolDock;
using Part = RPHudLayout::Part;
constexpr std::array<Dock, 4> toolDocks{Dock::Left, Dock::Right, Dock::Action, Dock::Overflow};
constexpr std::array<const char*, 4> profileNames{"Everyday", "Photo", "Build", "RP"};
constexpr std::array<S32, 3> defaultDockSizes{32, 36, 40};
constexpr std::array<Part, 6> scalableParts{Part::Compass, Part::Profile, Part::Balance,
    Part::Time, Part::Performance, Part::Notifications};

unsigned toolChanges = 1;
LLUUID toolAccount;
struct ToolEdit
{
    std::string profile;
    LLSD layout;
};
std::vector<ToolEdit> toolUndo, toolRedo;

LLMenuItemGL* enabledMenuItem(LLMenuItemGL* item)
{
    if (!item) return nullptr;
    item->buildDrawLabel();
    return item->getVisible() && item->getEnabled() ? item : nullptr;
}

bool toolAvailable(const std::string& name)
{
    if (name == "aelo_go_to" && !gSavedSettings.getBOOL("AeloGoToEnabled")) return false;
    if (name == "aelo_land_estate" && !gSavedSettings.getBOOL("AeloLandEstateEnabled")) return false;
    // With Wardrobe & Vault archived, "Inventory" is the classic one: no duplicate.
    if (name == "classic_inventory" && !LLFloaterAurexaRPInventory::available()) return false;
    if (name == "aurexa_rp_inventory" && !LLFloaterAurexaRPInventory::available()) return false;
    if (const auto* shortcut = RPToolCatalog::find(name))
    {
        if (shortcut->floater) return LLFloaterReg::isRegistered(shortcut->floater);
        if (shortcut->menuAction) return LLUICtrl::CommitCallbackRegistry::getValue(shortcut->menuAction) != nullptr;
    }
    const auto* command = LLCommandManager::instance().getCommand(name);
    return command && !command->executeFunctionName().empty() &&
        (command->executeFunctionName() != "Floater.ToggleOrBringToFront" ||
            LLFloaterReg::isRegistered(command->executeParameters().asString()));
}

std::string toolTitle(const std::string& name);
bool englishDockCaptions()
{
    static const bool english = [] {
        const std::string language = LLUI::getLanguage();
        return language == "en" || language.starts_with("en-") || language.starts_with("en_");
    }();
    return english;
}
using AeloNativePremium::illustratedDockKeys;

void strikePaintedDock()
{
    if (illustratedDockKeys() && AeloNativePremium::artwork.motion)
        AeloDockMotion::activate(LLFrameTimer::getElapsedSeconds());
}

// The artwork can contain a printed caption, or a live translation drawn in
// a later pass. Keep both passes on exactly the same pivot and spring sample.
struct PaintedDockKey
{
    AeloKeyMotion::Pose pose{};
    AeloKeyMotion::Travel travel{};
    S32 dock = -1;
    F32 x = 0.f, y = 0.f, dx = 0.f, dy = 0.f;
    using Placement = std::optional<AurexaProfileDraw::Placed>;

    void place(Placement& placement) const
    {
        if (travel.moving())
            placement.emplace(x+dx,y+dy,0.f,travel.scale,travel.scale,x,y);
    }

    // Modelview transforms do not move the scissor used by live labels and
    // the small animated grille in Ink & Mischief.
    LLRect clip(const LLRect& r) const
    {
        if (!travel.moving()) return r;
        return LLRect(llfloor(x+dx+(r.mLeft-x)*travel.scale), llceil(y+dy+(r.mTop-y)*travel.scale),
                      llceil(x+dx+(r.mRight-x)*travel.scale), llfloor(y+dy+(r.mBottom-y)*travel.scale));
    }

    F32 light() const { return 1.f + .09f*travel.shadow - .10f*pose.press; }
};

// Cosmetic only. The existing button handles hover, drag, voice capture and
// keyboard focus. A relocated Chat key receives mail on its screen-facing edge.
void drawInkCourier(const AeloInkMischief::Frame& frame,const LLRect& face,S32 dock,F32 alpha,const LLRect& bounds)
{
    const auto& art=AeloNativePremium::artwork;
    if (face.isEmpty() || !art.dockLayers.texture || art.dockAtlas.subject!=AeloDockMotion::Subject::InkCourier) return;
    const F32 span=F32(dock==2?face.getWidth():face.getHeight());
    // A large Chat key at the start of a row can put the tail offscreen.
    // Turn the whole drawing inward, preserving the position of the paws.
    const S32 before=dock==2 ? face.mLeft-bounds.mLeft :
        dock==0 ? bounds.mTop-face.mTop : face.mBottom-bounds.mBottom;
    const S32 after=dock==2 ? bounds.mRight-face.mRight :
        dock==0 ? face.mBottom-bounds.mBottom : bounds.mTop-face.mTop;
    const bool mirror=F32(before)<.69f*span+6.f && after>before;
    gGL.getTexUnit(0)->bind(art.dockLayers.texture.get());
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    gGL.color4f(alpha,alpha,alpha,alpha);
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex=[&](F32 x,F32 y,F32 u,F32 v){
        gGL.texCoord2f(u/F32(AeloInkMischief::width),1.f-v/F32(AeloInkMischief::height));
        if (dock==0) gGL.vertex2f(face.mRight-y*span,face.mTop-x*span);
        else if (dock==1) gGL.vertex2f(face.mLeft+y*span,face.mBottom+x*span);
        else gGL.vertex2f(face.mLeft+x*span,face.mTop-y*span);
    };
    AeloInkMischief::courier(frame,[&](F32 l,F32 t,F32 r,F32 b,F32 u0,F32 v0,F32 u1,F32 v1){
        if (mirror) { std::swap(l,r); l=1.f-l; r=1.f-r; std::swap(u0,u1); }
        vertex(l,t,u0,v0);vertex(l,b,u0,v1);vertex(r,b,u1,v1);
        vertex(l,t,u0,v0);vertex(r,b,u1,v1);vertex(r,t,u1,v0);
    });
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// A premium face has space for a short caption. The tooltip keeps the full name.
std::string dockCaption(const std::string& name)
{
    const bool illustrated = illustratedDockKeys();
    if (illustrated && !englishDockCaptions())
    {
        const auto* command = LLCommandManager::instance().getCommand(name);
        std::string label;
        if (command && LLTrans::findString(label, command->labelRef()) && !label.empty()) return label;
    }
    if (AeloAtelier::active && englishDockCaptions())
    {
        if(name=="aurexa_shop")return "Shop";
        if(name=="aurexa_ao")return "AO";
        if(name=="aurexa_theme")return "Themes";
        if(name=="speak")return "Voice";
    }
    if (illustrated && name == "aurexa_shop") return "Shop";
    if (illustrated && name == "aurexa_ao") return "AO";
    constexpr std::array<std::pair<std::string_view, const char*>, 16> captions{{
        {"all_tools", "All tools"}, {"snapshot", "Photo"}, {"snapshot_native", "Snapshot"},
        {"appearance", "Outfits"}, {"aurexa_environment", "Sky"}, {"chat", "Chats"},
        {"nearby_chat", "Nearby"}, {"aurexa_nearby", "Nearby"}, {"speak", "Speak"},
        {"voice_controls", "Voice"}, {"view", "View"}, {"aelo_flycam", "Flycam"},
        {"aurexa_pose", "Pose"}, {"aurexa_graphics", "Graphics"}, {"aurexa_roleplay", "Roleplay"},
        {"aurexa_rp_inventory", "Wardrobe"}}};
    for (const auto& [command, caption] : captions)
        if (command == name) return caption;
    auto title = toolTitle(name);
    if (const auto cut = title.find_first_of(" /&"); cut != std::string::npos && cut > 2) title.erase(cut);
    return title;
}

std::string toolTitle(const std::string& name)
{
    if (const auto* shortcut = RPToolCatalog::find(name)) return shortcut->title;
    if (const auto* command = LLCommandManager::instance().getCommand(name))
        return LLTrans::getString(command->labelRef());
    return name;
}

// The name of a tool, and under it what the tool is for.
std::string toolTip(const std::string& name)
{
    std::string tip = toolTitle(name), line;
    if (const auto* words = RPToolCatalog::about(name)) line = words;
    else if (const auto* command = LLCommandManager::instance().getCommand(name)) line = LLTrans::getString(command->tooltipRef());
    if (!line.empty() && line != tip) tip += "\n" + line;
    return tip;
}

LLSD defaultToolLayout(const std::string& profile, bool migrate)
{
    LLSD layout;
    std::vector<std::string> placed;
    const auto add = [&](Dock dock, const std::string& name)
    {
        if (!RPTopBar::reservedToolDock(name) && toolAvailable(name) &&
            std::find(placed.begin(), placed.end(), name) == placed.end())
        {
            layout[RPTopBar::dockKey(dock)].append(name);
            placed.push_back(name);
        }
    };
    if (migrate && profile == "Everyday" && gToolBarView)
        for (const auto dock : toolDocks)
        {
            const auto& list = gToolBarView->orbitToolLocations()[RPTopBar::dockKey(dock)];
            for (auto it = list.beginArray(); it != list.endArray(); ++it) add(dock, it->asString());
        }
    if (profile == "Build") add(Dock::Action, "build");
    if (profile == "Photo") add(Dock::Action, "aurexa_pose");
    if (profile == "RP") add(Dock::Action, "aurexa_roleplay");
    for (const auto* name : actionCommands) add(Dock::Action, name);
    for (const auto* name : contextCommands) add(Dock::Right, name);
    return layout;
}

void rememberToolEdit(std::vector<ToolEdit>& history, const std::string& profile, const LLSD& layout)
{
    if (history.size() >= 32) history.erase(history.begin());
    history.push_back({profile, layout});
}

void syncToolAccount()
{
    if (toolAccount == gAgentID) return;
    toolAccount = gAgentID;
    toolUndo.clear();
    toolRedo.clear();
    ++toolChanges;
}

void writeToolLayout(const std::string& profile, const LLSD& next)
{
    LLSD layouts = gSavedPerAccountSettings.getLLSD("RPOrbitToolLayouts");
    layouts[profile] = next;
    gSavedPerAccountSettings.setLLSD("RPOrbitToolLayouts", layouts);
    ++toolChanges;
}

void commitToolLayout(const LLSD& next)
{
    syncToolAccount();
    const LLSD previous = RPTopBar::toolLayout();
    if (llsd_equals(previous, next)) return;
    const auto profile = RPTopBar::toolProfile();
    rememberToolEdit(toolUndo, profile, previous);
    toolRedo.clear();
    writeToolLayout(profile, next);
}

bool eraseTool(LLSD& layout, const std::string& name)
{
    for (const auto dock : toolDocks)
    {
        auto& list = layout[RPTopBar::dockKey(dock)];
        for (S32 index = 0; index < list.size(); ++index)
            if (list[index].asString() == name)
            {
                list.erase(index);
                return true;
            }
    }
    return false;
}

const std::array<const char*, RAIL_COUNT> railNames{
    "Back", "Forward", "Home", "Search", "People", "Inventory", "Map", "Menu"};
constexpr std::array<const char*, RAIL_COUNT> railSizeKeys{
    "nav:back", "nav:forward", "nav:home", "nav:search", "nav:people", "nav:inventory", "nav:map", "nav:menu"};
const std::array<const char*, RAIL_COUNT> categories{
    "Me", "Avatar", "Communicate", "World", "Build", "Photo", "RP", "Settings"};
const std::array<const char*, 9> noticeNames{
    "IMs", "Groups", "Friend requests", "System", "Shop", "Watch Together", "Teleport offers",
    "Inventory offers", "Transactions"};
constexpr std::array<const char*, noticeNames.size()> noticeKeys{
    "im", "group", "friend", "system", "shop", "watch", "teleport", "inventory", "wallet"};

bool contextualNotices()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloContextualNotices", true);
    return on && RPTopBar::notificationCenter();
}

S32 noticeCategory(const std::string& name)
{
    if (contextualNotices())
    {
        if (name == "paymentreceived" || name == "paymentsent" || name == "buylindendollarsuccess") return 8;
        if (name == "usergiveitem" || name == "objectgiveitem" || name == "ownobjectgiveitem" ||
            name == "objectgiveitemunknownuser") return 7;
    }
    if (name.find("imtoast") != std::string::npos) return 0;
    if (name.find("group") != std::string::npos) return 1;
    if (name.find("friend") != std::string::npos) return 2;
    if (name.find("watch") != std::string::npos) return 5;
    if (name.find("teleport") != std::string::npos) return 6;
    if (name.find("shop") != std::string::npos || name.find("marketplace") != std::string::npos) return 4;
    return 3;
}

S32 noticePreference(S32 type)
{
    static LLCachedControl<LLSD> settings(gSavedSettings, "RPOrbitNoticePreferences", LLSD::emptyMap());
    return llclamp(settings()[noticeKeys[type]].asInteger(), 0, 4);
}

const char* noticeModeLabel(S32 type)
{
    constexpr std::array<const char*,5> labels{"Picture or popup", "Picture or popup and sound", "Badge only", "Off", "Sound only"};
    return labels[noticePreference(type)];
}

void cycleNoticeMode(S32 type)
{
    auto prefs = gSavedSettings.getLLSD("RPOrbitNoticePreferences");
    prefs[noticeKeys[type]] = (noticePreference(type) + 1) % 5;
    gSavedSettings.setLLSD("RPOrbitNoticePreferences", prefs);
}

S32 noticeSourceOverride(const LLUUID& source)
{
    if (source.isNull()) return 0;
    static LLCachedControl<LLSD> overrides(gSavedPerAccountSettings, "AeloPictureNoticeSources", LLSD::emptyMap());
    return llclamp(overrides()[source.asString()].asInteger(), 0, 2);
}

bool allowsPictureNotice(S32 type, const LLUUID& source)
{
    const S32 override = noticeSourceOverride(source);
    const S32 delivery = noticePreference(type);
    return delivery < 3 && override != 1 && (delivery < 2 || override == 2);
}

bool pictureNotices()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloPictureNotices", true);
    return on;
}

enum class Page
{
    None, Rail, Search, Menu, Commands, Classic, Profile, Availability, Location, Wallet, Time, Performance,
    Notifications, NoticeOptions, NoticeGroup, Gauges, Settings, Tools, Wheel, Travel, Favorites, Confirm, EditSlot, Places
};

bool drawerPage(Page page)
{
    return page != Page::None && (page != Page::Wheel || AeloOriginMotion::enabled());
}

bool portraitPage(Page page)
{
    return page == Page::Profile || page == Page::Availability;
}

LLRect centered(S32 x, S32 y, S32 w, S32 h)
{
    return LLRect(x - w / 2, y + h / 2, x + (w + 1) / 2, y - (h + 1) / 2);
}

S32 savedButtonSize(const LLSD& sizes, const std::string& id, S32 inherited, S32 maximum = 64)
{
    const auto& size = sizes[id];
    return llmin(size.isInteger() ? llclamp(size.asInteger(), 24, 64) : inherited, maximum);
}

S32 savedPartSize(const LLSD& sizes, Part part)
{
    const auto& spec = RPHudLayout::sizeSettings[size_t(part)];
    const auto& value = sizes[spec.key];
    return value.isInteger() ? llclamp(value.asInteger(), spec.minimum, spec.maximum) : spec.initial;
}

std::string lowercase(std::string value)
{
    LLStringUtil::toLower(value);
    return value;
}

// A five-point star with soft edges: filled, or as a rounded outline.
void star(F32 cx, F32 cy, F32 outer, const LLColor4& ink, bool filled, F32 stroke = 1.6f)
{
    if (outer <= 1.f) return;
    const F32 inner = outer * .48f;
    std::array<F32, 10> xs{}, ys{};
    for (S32 i = 0; i < 10; ++i)
    {
        const F32 angle = F_PI_BY_TWO + F32(i) * F_PI / 5.f;
        const F32 r = i % 2 ? inner : outer;
        xs[i] = cx + std::cos(angle) * r;
        ys[i] = cy + std::sin(angle) * r;
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const LLColor4 clear = ink % 0.f;
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex = [&](F32 x, F32 y, const LLColor4& color) { gGL.color4fv(color.mV); gGL.vertex2f(x, y); };
    const auto band = [&](F32 ax, F32 ay, F32 bx, F32 by, F32 from, F32 to, const LLColor4& a, const LLColor4& b)
    {
        // A strip along the edge a-b, offset outward (from..to) along its normal.
        F32 nx = by - ay, ny = -(bx - ax);
        const F32 length = std::hypot(nx, ny);
        if (length <= 0.f) return;
        nx /= length; ny /= length;
        vertex(ax + nx * from, ay + ny * from, a); vertex(bx + nx * from, by + ny * from, a); vertex(ax + nx * to, ay + ny * to, b);
        vertex(ax + nx * to, ay + ny * to, b); vertex(bx + nx * from, by + ny * from, a); vertex(bx + nx * to, by + ny * to, b);
    };
    for (S32 i = 0; i < 10; ++i)
    {
        const S32 j = (i + 1) % 10;
        if (filled)
        {
            vertex(cx, cy, ink); vertex(xs[i], ys[i], ink); vertex(xs[j], ys[j], ink);
            band(xs[i], ys[i], xs[j], ys[j], 0.f, .9f, ink, clear);
        }
        else
        {
            const F32 half = stroke * .5f;
            band(xs[i], ys[i], xs[j], ys[j], -half, half, ink, ink);
            band(xs[i], ys[i], xs[j], ys[j], half, half + .8f, ink, clear);
            band(xs[i], ys[i], xs[j], ys[j], -half, -half - .8f, ink, clear);
        }
    }
    gGL.end();
    gGL.color4fv(ink.mV);
    if (!filled)
        for (S32 i = 0; i < 10; ++i)
            gl_circle_2d(xs[i], ys[i], stroke * .5f, 8, true);
}

void arc(F32 x, F32 y, F32 rx, F32 ry, F32 first, F32 last, const LLColor4& ink, S32 count = 24)
{
    if (rx <= 0.f || ry <= 0.f) return;
    const auto scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    const F32 px = std::round(x * sx), py = std::round(y * sy);
    const F32 a = rx * sx, b = ry * sy;
    count = llmax(count, llceil(std::abs(last - first) * std::sqrt(llmax(a, b))));
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const LLColor4 clear = ink % 0.f;
    const std::array<F32, 4> widths{-1.15f, -.42f, .42f, 1.15f};
    std::array<F32, 4> lastX{}, lastY{};
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i <= count; ++i)
    {
        const F32 angle = first + (last - first) * F32(i) / F32(count);
        const F32 c = std::cos(angle), s = std::sin(angle);
        const F32 length = std::hypot(c / a, s / b);
        std::array<F32, 4> nextX{}, nextY{};
        for (size_t j = 0; j < widths.size(); ++j)
        {
            nextX[j] = (px + a * c + widths[j] * c / (a * length)) / sx;
            nextY[j] = (py + b * s + widths[j] * s / (b * length)) / sy;
        }
        if (i)
        {
            const auto vertex = [&](size_t j, bool next)
            {
                gGL.color4fv((j == 0 || j == 3 ? clear : ink).mV);
                gGL.vertex2f(next ? nextX[j] : lastX[j], next ? nextY[j] : lastY[j]);
            };
            for (size_t j = 0; j < 3; ++j)
            {
                vertex(j, false); vertex(j, true); vertex(j + 1, false);
                vertex(j + 1, false); vertex(j, true); vertex(j + 1, true);
            }
        }
        lastX = nextX;
        lastY = nextY;
    }
    gGL.end();
}

void disc(const LLRect& bounds, const LLColor4& paper, const LLColor4& edge, S32 style, F32 progress = 1.f)
{
    const F32 x = F32(bounds.getCenterX()), y = F32(bounds.getCenterY());
    const F32 radius = F32(llmin(bounds.getWidth(), bounds.getHeight())) * .5f - 1.f;
    const S32 diameter = llmax(1, ll_round(radius * 2.f));
    AurexaProfileDraw::ellipse(centered(S32(x), S32(y), diameter, diameter), paper);
    const F32 sweep = F_TWO_PI * llclamp(progress, .025f, 1.f);
    if (style == 1)
    {
        for (F32 start = 0.f; start < sweep; start += F_PI / 6.f)
            arc(x, y, radius, radius, start, llmin(start + .40f, sweep), edge, 4);
    }
    else
    {
        arc(x, y, radius, radius, 0.f, sweep, edge, 40);
        if (style == 0 && radius > 19.f)
            arc(x, y, radius - 3.f, radius - 3.f, 0.f, sweep, edge % .55f, 40);
    }
}

// Drawer rows in the redesign: an icon on the left that says what the row does.
AeloIcons::Icon rowIcon(std::string label)
{
    for (const auto& tool : RPToolCatalog::tools)
        if (label == tool.title) return AeloHaloIcons::forTool(tool.id);
    LLStringUtil::toLower(label);
    const auto has = [&](std::initializer_list<const char*> words)
    {
        for (const auto* word : words) if (label.find(word) != std::string::npos) return true;
        return false;
    };
    using Icon = AeloIcons::Icon;
    if (has({"more results", "next", "forward"})) return Icon::Forward;
    if (has({"previous", "go back", "back"})) return Icon::Back;
    if (has({"search", "find"})) return Icon::Search;
    if (has({"upload"})) return Icon::Upload;
    if (has({"people", "friend", "group"})) return Icon::People;
    if (has({"conversation", "chat", "message"})) return Icon::Chat;
    if (has({"outfit", "appearance"})) return Icon::Outfit;
    if (has({"inventory", "folder"})) return Icon::Folder;
    if (has({"catalog", "store", "shop"})) return Icon::Store;
    if (has({"preference", "setting"})) return Icon::Settings;
    if (has({"home"})) return Icon::Home;
    if (has({"map"})) return Icon::Map;
    if (has({"go to", "place", "landmark", "teleport", "travel", "location"})) return Icon::Pin;
    if (has({"admin", "restriction", "block list"})) return Icon::Shield;
    if (has({"classic", "menu"})) return Icon::Menu;
    if (has({"space", "window"})) return Icon::Spaces;
    return Icon::Apps;
}

void print(const LLWString& text, S32 x, S32 y, const LLColor4& ink, S32 width = 240,
    F32 fontScale = 1.f, LLFontGL::HAlign alignment = LLFontGL::HCENTER, const LLFontGL* face = nullptr,
    bool authoredInk = false)
{
    const auto scale = LLUI::getScaleFactor();
    const F32 px = std::round(x * scale.mV[VX]) / scale.mV[VX];
    const F32 py = std::round(y * scale.mV[VY]) / scale.mV[VY];
    if((AeloEditorial::active||AeloCrafted::active==AeloCrafted::Theme::SampleRoom||(AeloReference::active&&AeloReference::active->serif))&&!face&&fontScale>1.f)
        face=LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD));
    const auto* font = LLFontGL::scaledWindowFont(face ? face : LLFontGL::getFontSansSerifSmall(), fontScale);
    const LLColor4 printInk=authoredInk?ink:AeloReference::inHeader(F32(y))?AeloAppearance::readable(ink,AeloNativePremium::referenceInk(AeloReference::active->header),4.5f):AeloCrafted::enabled()&&AeloCrafted::inHeader(F32(y))?AeloAppearance::readable(ink,LLColor4(.94f,.89f,.81f,1.f),4.5f):ink;
    font->render(text, 0, px, py, printInk, alignment,
        LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, width, nullptr, true);
}

// Set by the bar's layout; the Roleplay HUD hides its own Label and Pause
// buttons while the bar shows them.
bool sRoleplayInBar = false;

struct Caption
{
    std::string value;
    LLWString wide;

    void set(std::string_view next)
    {
        if (value == next) return;
        value.assign(next);
        wide = utf8str_to_wstring(value);
    }
};

using HeaderRole = AeloReferenceHeader::Role;
// The active header texture also holds the fish, water rings and compass
// rose. Draw these on the calibrated plate before any readable UI content.
void drawGardenHeader(const AeloReferenceHeader::Theme& design,const std::array<LLRect,3>& cards,F32 heading,
                      const LLRect* orbitPond=nullptr)
{
    static LLCachedControl<bool> ripples(gSavedSettings,"AeloKoiWaterRipples",true);
    static LLCachedControl<bool> petals(gSavedSettings,"AeloKoiPetalDrift",true);
    const auto& art=AeloNativePremium::artwork;
    const auto& image=art.reference[1];
    const bool motion=art.motion && AeloReferenceHeader::animateContent;
    if (!image.texture || (orbitPond && !motion)) return;
    if (motion) AeloAppearance::premiumArtPainted=true;
    const F64 seconds=LLFrameTimer::getElapsedSeconds();
    const F32 u=image.usedU/design.atlasWidth,v=image.usedV/design.atlasHeight;
    gGL.getTexUnit(0)->bind(image.texture.get());
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    gGL.begin(LLRender::TRIANGLES);
    for (size_t i=0;i<cards.size();++i)
    {
        if (orbitPond && i!=0) break;
        const auto& box=cards[i];
        const auto& card=design.cards[i];
        const auto motif=AeloReferenceHeader::orbitMotif(design.id);
        const F32 scale=orbitPond ? F32(orbitPond->getWidth())/motif.width() : 1.f;
        const F32 x=orbitPond ? orbitPond->mLeft+(card.atlas.left-motif.left)*scale : F32(box.mLeft);
        const F32 y=orbitPond ? orbitPond->mTop-(card.atlas.top-motif.top)*scale : F32(box.mTop);
        const auto paint=[&](auto a,auto b,auto c) {
            for(const auto p:{a,b,c}) {
                gGL.color4f(p.opacity,p.opacity,p.opacity,p.opacity);
                gGL.texCoord2f(p.u*u,image.usedV-p.v*v);
                gGL.vertex2f(x+p.x*scale,y-p.y*scale);
            }
        };
        const S32 w=orbitPond ? card.atlas.width() : box.getWidth();
        const S32 h=orbitPond ? card.atlas.height() : box.getHeight();
        AeloReferenceHeader::garden(design,HeaderRole(i),w,h,seconds,
                                    heading*DEG,motion,ripples,petals,paint);
    }
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// Free Halo and Orbit share a plain 28px bearing on the place control, so the
// live heading is the only thing in it.
void drawStandardBearing(const LLRect& mark,F32 hover)
{
    using AurexaProfileDraw::mix;
    const auto& t=AeloStandard::look;
    const bool round=t.radius>=12.f;
    const F32 radius=round?F32(llmin(mark.getWidth(),mark.getHeight()))*.5f:AeloStandard::buttonRadius(mark);
    AeloStandard::even(mark,radius,mix(t.raised,t.soft,.45f+.55f*hover));
}

struct IllustratedHeader
{
    AeloReferenceHeader::Theme fitted{};
    const AeloReferenceHeader::Theme* theme = nullptr;
    AeloHeaderKeys::Layout instruments{};
    LLRect controls, mount;
    S32 scalePercent = 100;
    std::array<LLRect, 3> cards;
    LLRect name, balance, location, search, compass, alerts, portrait;
    LLRect settings; // The cogwheel, seated at the end of the alerts reading well.
    LLRect pixelWallet, pixelBearing, pixelDegrees;
    std::array<LLRect,5> pixelKeys{};
    bool pixel() const { return theme && std::string_view(theme->id)=="pixel_blush"; }

    // The artwork can be smaller than a comfortable pointer target. Keep the
    // extra height within its own card and the horizontal action lanes intact.
    static LLRect hit(const LLRect& well,const LLRect& card)
    {
        if(well.isEmpty())return LLRect();
        const S32 height=llclamp(well.getHeight(),llmin(26,card.getHeight()),card.getHeight());
        const S32 bottom=llclamp(well.getCenterY()-height/2,card.mBottom,card.mTop-height);
        return LLRect(well.mLeft,bottom+height,well.mRight,bottom);
    }

    void fit(const AeloReferenceHeader::Theme* design, S32 width, S32 top, bool roleplay)
    {
        theme = design;
        if (!design) return;
        fitted=*design;
        instruments=AeloHeaderKeys::fit(fitted,width,top,scalePercent,roleplay);
        const auto rect = [](AeloReferenceHeader::Rect r, S32 x, S32 y) {
            return r.width() > 0 && r.height() > 0 ? LLRect(x+r.left,y-r.top,x+r.right,y-r.bottom) : LLRect();
        };
        controls=rect(instruments.controls,0,top);
        mount=rect(instruments.mount,0,top);
        const auto& group=instruments.cards;
        for (size_t i=0; i<cards.size(); ++i)
        {
            auto& card = cards[i];
            card = rect(group[i],0,top);
            const auto wells = AeloReferenceHeader::layout(fitted, HeaderRole(i), card.getWidth(), card.getHeight());
            const auto well = [&](AeloReferenceHeader::Rect r) { return rect(r,card.mLeft,card.mTop); };
            if (i == 0) { name=well(wells.primary); balance=well(wells.secondary); portrait=well(wells.portrait); }
            else if (i == 1) { location=well(wells.primary); search=well(wells.search); compass=well(wells.compass); }
            else alerts=well(wells.primary);
        }
        if (instruments.inlaid)
        {
            search=rect(instruments.search,0,top);
            location=rect(instruments.location,0,top);
        }
        // Keep the cap height clear of the second line at minimum UI scale.
        const S32 separation=name.getCenterY()-balance.getCenterY();
        if (separation>0 && separation<14 && name.mLeft<balance.mRight && balance.mLeft<name.mRight)
        {
            name.translate(0,(15-separation)/2);
            balance.translate(0,-(14-separation)/2);
        }
        // Each theme's alerts well also carries the settings cogwheel, drawn in
        // the theme's own ink like the search glyph in its search well. Pixel
        // Blush prints its own Settings key, so it keeps the whole well.
        settings=LLRect();
        if (!pixel() && alerts.getHeight()>=8)
        {
            const S32 size=llclamp(llmin(alerts.getHeight()-2,alerts.getWidth()/4),13,18);
            if (alerts.getWidth()>=size+28)
            {
                settings=centered(alerts.mRight-size/2,alerts.getCenterY(),size,size);
                alerts.mRight=settings.mLeft-6;
            }
        }
        if (pixel())
        {
            // The original handheld design has a printed key strip and a
            // horizontal compass. Match the interactive areas to their ink.
            const auto map=[&](HeaderRole role,AeloReferenceHeader::Rect halfSize) {
                const auto& c=AeloReferenceHeader::card(fitted,role);
                const auto& box=cards[size_t(role)];
                const auto fit=AeloReferenceHeader::axis(c,box.getWidth(),box.getHeight());
                const auto x=[&](int v){return box.mLeft+ll_round(fit.position(F32(v*2-c.source.left)*F32(c.atlas.width())/F32(c.source.width())));};
                const auto y=[&](int v){return box.mTop-ll_round(F32(v*2-c.source.top)*F32(box.getHeight())/F32(c.source.height()));};
                return LLRect(x(halfSize.left),y(halfSize.top),x(halfSize.right),y(halfSize.bottom));
            };
            constexpr std::array<AeloReferenceHeader::Rect,5> keys{{
                {609,57,641,83},{643,57,677,83},{679,57,713,83},{715,57,750,83},{752,57,787,83}}};
            for (size_t i=0;i<keys.size();++i) pixelKeys[i]=hit(map(HeaderRole::Alerts,keys[i]),cards[2]);
            // The illustrated plus belongs to the wallet. The heading and
            // degrees occupy clear spans between the printed compass ticks.
            pixelWallet=map(HeaderRole::Account,{187,56,284,81});
            pixelBearing=map(HeaderRole::Place,{397,69,425,87});
            pixelDegrees=map(HeaderRole::Place,{469,69,498,87});
        }
    }

    void draw(const LLWString& user, const LLWString& money, const LLWString& region,
              const LLWString& notices,const LLWString& count,F32 heading,LLTexture* avatar,int landscape) const
    {
        if(!theme)return;
        for (size_t i=0; i<cards.size(); ++i)
        {
            if (!AeloNativePremium::referenceHeader(cards[i],HeaderRole(i),1.f,landscape,&fitted))
            {
                const auto& art=AeloNativePremium::artwork;
                const auto* active=AeloReference::active;
                const bool previous=active && art.id==theme->id && !art.hasHeaderCards &&
                    art.reference[0].texture && art.reference[1].texture &&
                    AeloNativePremium::referenceSurface(*active,AeloReference::Part::Header,cards[i],1.f);
                if (!previous && (active || !AurexaGlass::nativeSurface(AeloNativePremium::Surface::TopBar,cards[i],1.f)))
                {
                    const auto base=AurexaThemePalette::current().surface;
                    AurexaProfileDraw::rounded(cards[i],8.f,base,base);
                }
            }
        }
        const auto& loaded=AeloNativePremium::artwork;
        const bool garden=theme->id==AeloReferenceHeader::koiGarden && loaded.id==theme->id &&
                          loaded.hasHeaderCards && loaded.reference[1].texture;
        if (garden) drawGardenHeader(fitted,cards,heading);
        const LLColor4 ink=AeloNativePremium::referenceInk(theme->ink);
        const bool serif=AeloEditorial::active || AeloCrafted::active==AeloCrafted::Theme::SampleRoom ||
                         (AeloReference::active && AeloReference::active->serif);
        const bool postcard=theme->id==AeloInkMischief::id;
        const auto text = [serif](const LLWString& value, const LLRect& box, const LLColor4& color, bool bold,bool hint=false,bool brush=false) {
            if (box.getWidth()<8 || box.getHeight()<6) return;
            const auto* face=bold ? LLFontGL::getFontSansSerifBold() : LLFontGL::getFontSansSerifSmall();
            if (serif)
                face=LLFontGL::getFont(LLFontDescriptor("AurexaCafe",bold?"Medium":"Small",bold?LLFontGL::BOLD:LLFontGL::NORMAL));
            if (brush)
                if (const auto* title=LLFontGL::getFont(LLFontDescriptor("AeloInk","Large",LLFontGL::NORMAL))) face=title;
            if (!face) face=LLFontGL::getFontSansSerifSmall();
            const F32 limit=brush?24.f:hint?14.f:bold?19.f:15.f;
            const F32 pixels=llclamp(F32(box.getHeight())*(brush?.90f:hint?.50f:.80f),11.f,limit);
            const F32 line=F32(llmax(1,face->getLineHeight()));
            const F32 widthLimit=F32(box.getWidth())/F32(llmax(1,face->getWidth(value.c_str())));
            const F32 scale=llmax(11.f/line,llmin(widthLimit,pixels/line));
            const auto* font=LLFontGL::scaledWindowFont(face,scale);
            font->render(value,0,F32(brush?box.getCenterX():box.mLeft),F32(box.getCenterY()),color,
                         brush?LLFontGL::HCENTER:LLFontGL::LEFT,LLFontGL::VCENTER,
                         LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,box.getWidth(),nullptr,true);
        };
        text(user,name,ink,true);
        text(money,balance,ink,false);
        text(region,location,ink,true,false,postcard);
        // The postcard's painted lens is already the search key. Its live
        // click target and tooltip stay aligned with the printed circle.
        if (!postcard || !AeloNativePremium::artwork.hasHeaderCards ||
            AeloNativePremium::artwork.id!=AeloInkMischief::id)
        {
            const LLColor4 searchInk=AeloNativePremium::referenceInk(theme->searchInk);
            LLRect searchText=search;
            if (search.getWidth()>=20)
            {
                const S32 size=llclamp(search.getHeight()-2,10,17);
                const bool symbol=search.getWidth()<64;
                AeloRPDraw::icon(AeloIcons::Icon::Search,centered(symbol?search.getCenterX():search.mLeft+size/2,search.getCenterY(),size,size),searchInk,1.5f);
                searchText.mLeft=symbol?search.mRight:search.mLeft+size+4;
            }
            static const LLWString fullHint=utf8str_to_wstring("Search places and tools");
            static const LLWString shortHint=utf8str_to_wstring("Search");
            if (!postcard) text(searchText.getWidth()>=100?fullHint:shortHint,searchText,searchInk,false,true);
        }
        // Keep the count whole beside the painted bell when the full label
        // would be ellipsized. The button tooltip always has the full status.
        const bool shortAlert=alerts.getWidth()<(count.empty()?42:82);
        if (!shortAlert || !count.empty())
            text(shortAlert?count:notices,alerts,ink,true);
        if (!settings.isEmpty()) AeloRPDraw::icon(AeloIcons::Icon::Settings,settings,ink,1.5f);
        if (!portrait.isEmpty() && avatar && avatar->getWidth()>0 && avatar->getHeight()>0)
        {
            const auto uv=AurexaProfileDraw::cover(avatar->getWidth(),avatar->getHeight(),portrait.getWidth(),portrait.getHeight());
            const F32 radius=AeloPixelBlush::active?.5f*F32(llmin(portrait.getWidth(),portrait.getHeight())):
                AeloCrafted::active==AeloCrafted::Theme::NightService?3.f:1.f;
            const bool printFrame=AeloEditorial::active || AeloCrafted::active==AeloCrafted::Theme::SampleRoom;
            std::optional<AurexaProfileDraw::Placed> tilted;
            if (printFrame)
            {
                const F32 x=F32(portrait.getCenterX()),y=F32(portrait.getCenterY());
                tilted.emplace(x,y,7.5f,1.f,1.f,x,y);
            }
            AurexaProfileDraw::rounded(portrait,radius,LLColor4::white,LLColor4::white,avatar,uv);
            tilted.reset();
        }
        if (garden || compass.getWidth()<8 || compass.getHeight()<8) return;
        if (pixel())
        {
            const LLLocalClipRect clip(compass);
            static const std::array<LLWString,8> marks{
                utf8str_to_wstring("N"),utf8str_to_wstring("NE"),utf8str_to_wstring("E"),utf8str_to_wstring("SE"),
                utf8str_to_wstring("S"),utf8str_to_wstring("SW"),utf8str_to_wstring("W"),utf8str_to_wstring("NW")};
            const int degrees=(ll_round(heading)%360+360)%360;
            const auto* face=LLFontGL::getFontSansSerifSmall();
            const auto reading=[&](const LLWString& value,const LLRect& space){
                if(face->getWidth(value.c_str())<=space.getWidth())
                    face->render(value,0,F32(space.getCenterX()),F32(space.getCenterY()),ink,
                        LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,
                        S32_MAX,space.getWidth(),nullptr,false);
            };
            reading(marks[size_t((degrees+22)/45%8)],pixelBearing);
            reading(utf8str_to_wstring(std::to_string(degrees)+"°"),pixelDegrees);
            return;
        }
        const F32 radius=F32(llmin(compass.getWidth(),compass.getHeight()))*.37f;
        const F32 x=F32(compass.getCenterX()), y=F32(compass.getCenterY());
        const F32 dx=std::sin(heading*DEG), dy=std::cos(heading*DEG);
        const F32 px=dy*radius*.24f, py=-dx*radius*.24f;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4fv(ink.mV);
        gGL.vertex2f(x+dx*radius,y+dy*radius); gGL.vertex2f(x+px,y+py); gGL.vertex2f(x-px,y-py);
        gGL.color4fv((ink % .55f).mV);
        gGL.vertex2f(x-dx*radius*.76f,y-dy*radius*.76f); gGL.vertex2f(x-px,y-py); gGL.vertex2f(x+px,y+py);
        gGL.end();
    }
};

bool voiceOn() { return LLVoiceClient::getInstance()->getUserPTTState(); }

S32 toolGlyph(std::string_view name)
{
    if (name == "worldmap") name = "map";
    if (name == "classic_inventory") name = "inventory";
    if (name == "snapshot_native") name = "snapshot";
    if (name == "voice_controls") name = "speak";
    constexpr std::array<std::pair<std::string_view, S32>, 15> marks{{
        {"all_tools",14}, {"snapshot",15}, {"aelo_flycam",16},
        {"aurexa_environment",10}, {"build",17}, {"aurexa_pose",18},
        {"move",19}, {"view",20}, {"aurexa_graphics",21}, {"aurexa_roleplay",22},
        {"speak",23}, {"people",4}, {"inventory",5}, {"map",6}, {"search",3}
    }};
    for (const auto& [command, mark] : marks)
        if (command == name) return mark;
    return -1;
}

void glyph(S32 mark, S32 x, S32 y, const LLColor4& ink, F32 zoom = 1.f, bool authoredInk=false)
{
    using Icon = AeloIcons::Icon;
    static constexpr std::array marks{Icon::Back, Icon::Forward, Icon::Home, Icon::Search, Icon::People, Icon::Folder, Icon::Map, Icon::Menu, Icon::Profile, Icon::Clock, Icon::Sky, Icon::Performance, Icon::Bell, Icon::Apps, Icon::Apps, Icon::Photo, Icon::Flycam, Icon::Build, Icon::Pose, Icon::Move, Icon::View, Icon::Sliders, Icon::Roleplay, Icon::Voice, Icon::Speaker, Icon::Muted};
    const auto icon = mark >= 0 && static_cast<std::size_t>(mark) < marks.size() ? marks[static_cast<std::size_t>(mark)] : Icon::Apps;
    const S32 size = llclamp(ll_round(24.f * zoom), 12, 32);
    const LLColor4 glyphInk=authoredInk?ink:AeloReference::inHeader(F32(y))?AeloAppearance::readable(ink,AeloNativePremium::referenceInk(AeloReference::active->header),4.5f):AeloCrafted::enabled()&&AeloCrafted::inHeader(F32(y))?AeloAppearance::readable(ink,LLColor4(.94f,.89f,.81f,1.f),4.5f):ink;
    AeloRPDraw::icon(icon, centered(x, y, size, size), glyphInk);
}

struct Pin
{
    F32 heading = 0.f;
    std::string label;
    std::string tip;
};

struct MenuRow
{
    std::string label;
    std::string trail;
    LLHandle<LLView> view;
    const RPToolCatalog::Tool* shortcut = nullptr;
};

void collectMenu(LLView* menu, const std::string& trail, std::vector<MenuRow>& out)
{
    for (LLView* view : *menu->getChildList())
    {
        auto* item = dynamic_cast<LLMenuItemGL*>(view);
        if (!item) continue;
        if (RPToolCatalog::findMenuItem(item->getName())) continue;
        if (!item->getVisible()) continue;
        const std::string label = item->getLabel();
        if (auto* branch = dynamic_cast<LLMenuItemBranchGL*>(item))
        {
            if (auto* target = branch->getBranch())
                collectMenu(target, trail.empty() ? label : trail + " / " + label, out);
        }
        else if (!label.empty())
        {
            out.push_back({item->getName() == "Show Build Tools" ? "Build Tools / Edit Studio" : label,
                trail, item->getHandle()});
        }
    }
}

// Halo is the default layout: the bar becomes three floating capsules, the
// rail a slim pill and the dock is grouped. Orbit keeps the long bar.
bool haloLayout()
{
    static LLCachedControl<std::string> layout(gSavedSettings, "AeloHudLayout", "Halo");
    return layout() == "Halo";
}
// Dock tools grouped as Halo shows them: talk, you, create, travel, other.
int haloGroup(const std::string& name)
{
    const auto has = [&name](std::initializer_list<const char*> words)
    { for (const char* word : words) if (name.find(word) != std::string::npos) return true; return false; };
    if (has({"chat", "conversation", "im_", "people", "gesture", "speak", "voice", "group", "friend"})) return 0;
    if (has({"appearance", "outfit", "pose", "_ao", "avatar", "wardrobe", "profile", "shoe"})) return 1;
    if (has({"snapshot", "photo", "build", "creator", "upload", "camera", "weather", "sky", "environment", "graphics", "flycam"})) return 2;
    if (has({"map", "destination", "place", "travel", "teleport", "search", "land", "go_to"})) return 3;
    return 4;
}

namespace SidekickHUD
{
enum Key : S32 { PlacesKey, LooksKey, PeopleKey, ChatKey, CameraKey, SettingsKey, ToolsKey, KeyCount };
}

namespace TraceCity { class Hud; }
namespace Rift { class Hud; }
namespace WildCard { class Hud; }
class SignaturePanel;
class Orbit final : public LLPanel
{
public:
    TraceCity::Hud* trace() const { return mTraceActive ? mTrace : nullptr; }
    bool signatureHUD() const { return mTraceActive || mRiftActive || mWildCardActive || mWorld; }
    bool usesWorldLayout() const { return mWorld != nullptr; }
    bool frequencyActive() const { return mWorld && mWorldId=="frequency"; }
    bool meridianActive() const { return mWorld && mWorldId=="meridian"; }
    bool signatureHome();
    Rift::Hud* rift() const {return mRiftActive?mRift:nullptr;}
    void sleepRift();
    bool runSignatureCommand(const std::string& name,bool stop);
    bool updateRift(const LLCoordGL& mouse);
    void sleepWorld(bool temporary=false);
    bool updateWorld(const LLCoordGL& mouse);
    bool worldTools();
    void sleepWildCard();
    bool updateWildCard(const LLCoordGL& mouse);
    void sleepTrace();
    bool updateTrace(const LLCoordGL& mouse);
    explicit Orbit(const LLPanel::Params& params);
    ~Orbit() override { mNoticeChanges.disconnect(); }
    void tick(const LLCoordGL& mouse);
    bool pointerCoveredAt(S32 x,S32 y) const;
    void reshape(S32 width,S32 height,bool fromParent=true) override
    {
        LLPanel::reshape(width,height,fromParent);
        mLayoutDirty=true;
    }
    void suspend(bool temporary=false)
    {
        if(mTraceActive)mTraceReturning=true;
        sleepTrace();
        sleepRift();
        sleepWildCard();
        sleepWorld(temporary);
        stopVoice();
        if (mSidekick && mBotProjected) LLFloaterReg::hideInstance("aelo_sidekick");
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
        mHeld=KEY_NONE;
        mDragSlot=-1;
        if(gFocusMgr.childHasKeyboardFocus(this))gFocusMgr.setKeyboardFocus(nullptr);
        show(Page::None);
        mNoticeMore->setVisible(false);
        mPictureNoticeMore->setVisible(false);
        mMoreCount = 0;
        setVisible(false);
    }
    bool press(KEY key, MASK mask, bool repeated);
    bool release(KEY key);
    void draw() override;
    bool handleRightMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleToolTip(S32 x, S32 y, MASK mask) override;
    LLRect nativeNoticeBounds() const;
    bool snoozed() const { return LLFrameTimer::getElapsedSeconds() < mSnoozedUntil; }
    bool hasOpenDrawer() const { return mPage != Page::None; }
    bool compactNotices() const { return mIdle || mLightEffects; }
    bool mapDrawerPointer(const LLView* view, S32& x, S32& y) const;
    bool hasPictureNotice(const LLUUID& notification) const;
    bool isNoticeRead(const LLUUID& notification) const { return mReadNotices.count(notification) != 0; }
    U32 pictureNoticeRevision() const { return mPictureNoticeRevision; }
    void setNoticeOverflow(int count, int screenBottom);
    void noticeTyping(const LLUUID& session, const LLUUID& sender, bool typing);
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    void onMouseCaptureLost() override;
    LLView* notificationAnchor() const { return mGauges[mGauges[3]->getVisible() ? 3 : 4]; }
    LLView* voiceAnchor() const { return mVoiceAnchor; }
    bool openSidekick();
    void launchSidekickWindow(const std::string& name,const LLSD& key);
    LLRect sidekickAnchor() const
    {
        LLRect box;
        if (mSidekick && mBuddy && mBuddy->getVisible()) localRectToScreen(sidekickFrame(), &box);
        return box;
    }
    // A control by id, for the beginner tour's spotlight: "rail:<name>" (back,
    // forward, home, search, people, inventory, map, menu), "bar:<part>"
    // (profile, compass, favorite, search, tools, notifications) or
    // "tool:<command>" for a docked tool. Null when it is not on screen.
    LLView* anchor(const std::string& id) const
    {
        const auto shown = [](LLView* view) -> LLView* { return view && view->isInVisibleChain() ? view : nullptr; };
        if (mSidekick)
        {
            if (id == "bar:notifications") return shown(mGauges[3]);
            if (id == "rail:search") return shown(mBarSearch);
            if (id == "rail:map" || id == "tool:map") return shown(mSatellites[SidekickHUD::PlacesKey]);
            if (id == "rail:menu") return shown(mOverflow);
            if (id == "rail:inventory" || id == "tool:inventory") return shown(mSatellites[SidekickHUD::LooksKey]);
            if (id == "rail:people" || id == "tool:people") return shown(mSatellites[SidekickHUD::PeopleKey]);
            if (id == "tool:chat" || id == "tool:nearby_chat" || id == "tool:aurexa_nearby")
                return shown(mSatellites[SidekickHUD::ChatKey]);
            if (id == "tool:snapshot") return shown(mSatellites[SidekickHUD::CameraKey]);
            if (id == "bar:settings" || id == "bar:renderer") return shown(mSatellites[SidekickHUD::SettingsKey]);
            if (id == "tool:speak") return shown(mVoiceKey);
        }
        if (id.rfind("rail:", 0) == 0)
        {
            const std::string name = id.substr(5);
            for (std::size_t i = 0; i < mRail.size(); ++i)
            {
                std::string label = railNames[i];
                LLStringUtil::toLower(label);
                if (label == name) return shown(mRail[i]) ? mRail[i] : name == "menu" ? shown(mMiniRail) : nullptr;
            }
            return nullptr;
        }
        if (id == "bar:profile") return shown(mPortrait);
        if (id == "bar:compass") return shown(mDome);
        if (id == "bar:favorite") return shown(mFavoriteHere);
        if (id == "bar:search") return mRidge && mRail[3]->getVisible() ? shown(mRail[3]) : shown(mBarSearch);
        if (id == "bar:settings" || id == "bar:renderer") return shown(mSettingsKey);
        if (id == "bar:voice") return shown(mVoiceKey);
        if (id == "bar:tools") return shown(mOverflow);
        if (id == "bar:notifications") return shown(mNoticeMore);
        if (id.rfind("tool:", 0) == 0)
        {
            const std::string command = id.substr(5);
            for (std::size_t dock = 0; dock < mDockButtons.size(); ++dock)
                for (std::size_t i = 0; i < mDockButtons[dock].size() && i < mDockNames[dock].size(); ++i)
                    if (mDockNames[dock][i] == command && shown(mDockButtons[dock][i])) return mDockButtons[dock][i];
        }
        return nullptr;
    }
    const RPHudLayout::Layout& managedLayout() const { return mManaged; }
    LLRect workspaceBounds(LLRect area) const {
        if(mWorld && !mWorldWork.isEmpty())
        {
            LLRect inner(llmax(area.mLeft,mWorldWork.mLeft),llmin(area.mTop,mWorldWork.mTop),
                         llmin(area.mRight,mWorldWork.mRight),llmax(area.mBottom,mWorldWork.mBottom));
            // On tiny screens keep windows operable even if a rail has to be covered.
            if(inner.getWidth()>=320 && inner.getHeight()>=180)return inner;
        }
        if(signatureHUD())return area;
        if(!mRidge && !mFirmament && !mSidekick)for(const auto* b:mRail)if(b&&b->getVisible())area.mLeft=llmax(area.mLeft,b->getRect().mRight+12);
        for(std::size_t side=0;side<2;++side)for(const auto* b:mDockButtons[side])if(b&&b->getVisible()){
            if(side==0)area.mLeft=llmax(area.mLeft,b->getRect().mRight+12);
            else area.mRight=llmin(area.mRight,b->getRect().mLeft-12);
        }
        if(mRidge){area.mBottom=llmax(area.mBottom,llmax(mRidgePlan.hill.mTop,mRidgePlan.plateau.mTop)+26);return area;}
        if (mFirmament && (!mHaloCalm || mHaloPeek))
        {
            // The short quarter-orbits occupy the corners only. Keep the
            // whole width available below them when tiling workspaces.
            area.mTop=llmin(area.mTop,llmin(mHaloYou.mBottom,mHaloAlerts.mBottom)-8);
        }
        if(!mBar)for(const auto* b:mGauges)if(b&&b->getVisible())area.mRight=llmin(area.mRight,b->getRect().mLeft-12);
        area.mTop=llmin(area.mTop,(mKeyStrip.isEmpty()?mCompass.mBottom:mKeyStrip.mBottom)-12);area.mBottom=llmax(area.mBottom,mManaged.actions.top+12);
        return area;
    }
    int visibleTools(Dock dock) const
    {
        return dock == Dock::Overflow ? 0 : mDockVisible[S32(dock) - 1];
    }
    bool previewToolDrop(S32 screenX, S32 screenY);
    void clearToolDrop() { mDropDock = -1; mStripTarget = false; mStripRank = -1; }
    bool dropTool(const std::string& name, S32 screenX, S32 screenY);
    // A Signature HUD's own strip of tools (llaelotoolstrip.inc).
    bool stripActive() const { return signatureHUD(); }
    const std::vector<std::string>& stripTools() const { return mStripTools; }
    unsigned stripRevision() const { return mStripRevision; }
    bool stripPut(const std::string& name, int rank);
    bool stripTake(const std::string& name);
    void carryTool(const std::string& name) { mCarried = name; }

private:
    using Action = std::function<void()>;
    LLButton* control(const std::string& name, Action action);
    void refreshTools();
    void refreshToolArtwork();
    bool commandEnabled(const LLCommand& command, LLUICtrl* control);
    bool toolEnabled(const std::string& name, LLUICtrl* control);
    void runCommand(const std::string& name, bool stop = false);
    void stopVoice();
    void collectTools();
    void toolRows(S32& row);
    bool launcherChild(const LLView* view) const;
    void syncSignatureTools(const LLCoordGL& mouse);
    void layoutSignatureTools();
    void drawSignatureTools();
    void place(LLButton* button, const LLRect& rect, bool visible);
    void layoutNoticeBubbles(F64 now, bool covered);
    void openContextNotice(S32 group);
    void openNotice(const LLUUID& id);
    void label(LLButton* button, const std::string& text);
    void show(Page next);
    void layout();
    // ISOLINE in the Halo layout replaces the bar, rail and dock with its ridge.
    void planRidge();
    void layoutRidge();
    void placeRidgeDrawer(S32 contentHeight, S32 contentWidth, bool pop);
    void surveyRidge(F64 now);
    void surveyHorizon(F64 now, F32 dt, bool still);
    void surveyPeople(F64 now);
    void moveRidgePeople(F32 dt, bool still, bool calm);
    void lightRidge(F64 now, F32 dt, bool still);
    struct RidgePerson { LLUUID id; std::string name; S32 metres = -1; F32 heading = 0.f; AeloIsolineRidge::Stander stand; };
    const RidgePerson* ridgePersonAt(S32 x, S32 y) const;
    bool openRidgePerson(S32 x, S32 y);
    bool overRidge(S32 x, S32 y) const;
    void drawRidge();
    const LLView* currentIsolineTool() const;
    Rift::Hud* mRift=nullptr;
    std::map<std::string,SignaturePanel*> mWorldPanels;
    SignaturePanel* mWorld=nullptr;
    LLRect mWorldWork;
    std::string mWorldId;
    WildCard::Hud* mWildCard=nullptr;
    bool mRiftActive=false, mWildCardActive=false;
    TraceCity::Hud* mTrace=nullptr;
    bool mTraceActive=false;
    bool mTraceReturning=false;
    void createSidekick();
    void layoutSidekick();
    void drawSidekick(F64 now, bool still);
    void toggleSidekick();
    F32 sidekickReveal() const;
    LLRect sidekickFrame() const;
    bool sidekickContext(S32 x, S32 y);
    void dragSidekick(S32 x, S32 y);
    void checkSidekickHold(F64 now);
    S32 sidekickTarget(S32 x, S32 y) const;
    LLRect sidekickLens() const;
    void sidekickChat(bool nearby);
    void sidekickSay(const std::string& words, AeloIcons::Icon icon, S32 page);
    void sidekickNews(F64 now);
    std::string sidekickDetail(S32 page) const;
    void sidekickWindow(LLFloater* window);
    bool mSidekick = false, mBotOpen = true, mBotHeld = false, mBotDragged = false, mBotProjected = false;
    bool mBotSelecting = false, mBotPeek = false;
    F64 mBotPressAt = 0.;
    AeloSidekickArt::Petting mBotPet;
    LLButton* mBuddy = nullptr;
    S32 mBotPage = 0, mBotFullSize = 0, mBotKeySize = 0;
    F32 mBotRevealFrom = 1.f;
    LLRect mBotBounds;
    LLCoordGL mBotDown, mBotOrigin, mBotCenter, mBotTap;
    std::array<LLButton*, SidekickHUD::KeyCount> mSatellites{};
    std::array<F32, SidekickHUD::KeyCount> mSatelliteHover{};
    LLHandle<LLFloater> mBotWindow;
    F64 mBotLaunchAt = -10.;
    F32 mBotX = -1.f, mBotY = -1.f, mBotScale = 1.f;
    F32 mBotLookX = 0.f, mBotLookY = 0.f;
    F32 mBotRadiusX = 0.f, mBotRadiusY = 0.f;
    F64 mBotSince = 0., mBotFrame = 0., mBotCameraUntil = 0., mBotTravelUntil = 0., mBotMailUntil = 0.;
    F64 mBotVoiceUntil = 0., mBotTapUntil = 0.;
    // Each tool trails the companion on a spring and rolls over when open.
    struct DroneFlight
    {
        AeloSidekickArt::Flight::Life::Spring x, y, roll;
        LLVector2 drift() const { return LLVector2(x.at,y.at); }
        void step(F32 dt,bool still,const LLVector2& moved,S32 away,bool open)
        {
            const F32 side = open ? 1.f : 0.f;
            if (still) { x.rest(0.f); y.rest(0.f); roll.rest(side); return; }
            x.at = llclamp(x.at-moved[VX],-86.f,86.f);
            y.at = llclamp(y.at-moved[VY],-86.f,86.f);
            const S32 parts = llclamp(S32(std::ceil(dt*120.f)),1,12);
            for (S32 i=0;i<parts;++i)
            {
                x.pull(0.f,150.f-18.f*away,11.f,dt/parts);
                y.pull(0.f,150.f-18.f*away,11.f,dt/parts);
                roll.pull(side,120.f,13.f,dt/parts);
            }
        }
    };
    std::array<DroneFlight, SidekickHUD::KeyCount> mBotFlight{};
    LLCoordGL mBotLast;
    bool mBotPlaced = false, mBotPurring = false;
    F64 mBotPlayAt = -100., mBotPlayNext = 0.;
    // The note it projects when it has something to say.
    LLButton* mBotSpeech = nullptr;
    Caption mBotWords, mBotDetail;
    AeloIcons::Icon mBotSayIcon = AeloIcons::Icon::Sparkles;
    S32 mBotSayKey = -1, mBotNamed = -1;
    F64 mBotSayAt = -100., mBotSayUntil = 0., mBotNamedUntil = 0.;
    LLRect mBotSayBox;
    struct Heard { F64 landing = 0., slowSince = 0., warnAfter = 0.; S32 unread = -1; bool away = false, met = false; } mBotNews;
    void createMeridian();
    void meridianTimeRows(S32& row);
    void layoutMeridianSky(S32 percent);
    void layoutMeridianWings(const std::array<S32,TOOL_SLOTS>& sizes,S32 overflow);
    void drawMeridianWings();
    bool mFirmament = false, mWings = false;
    void drawMeridianHeader();
    void drawMeridianMap();
    void calmMeridian();
    F32 meridianShown();
    std::array<F32, 3> mLantern{}; // where its light rests: west, east and dock
    F64 mSkyOpenedAt = 0., mSkyDrawnAt = 0.;
    void dragMeridian(S32 x, S32 y);
    struct SkyMark { LLUUID id; S32 x, y; F32 distance; bool friendHere; F32 atX = 0.f, atY = 0.f, seen = 0.f; };
    const SkyMark* meridianPersonAt(S32 x, S32 y) const;
    bool openMeridianPerson(S32 x, S32 y);
    bool mMeridian = false, mDialHeld = false;
    LLButton *mMeridianHome = nullptr, *mMeridianDial = nullptr;
    std::array<LLButton*, 7> mMeridianKeys{};
    F64 mSkySurveyAt = 0.;
    std::vector<SkyMark> mSkyMarks;
    void drawOrbitInstruments();
    void rebuild();
    void setRow(S32 row, const std::string& name, Action action, const std::string& tip = {});
    void menuRows(S32& row, const std::string& category);
    void openFloater(const char* name);
    void openPortraitFloater(const char* name);
    void handleRail(S32 index);
    void pick(S32 slot);
    void teleport(const LLUUID& item);
    void favorites();
    void snapshot();
    void refreshPins();
    void refreshCaptions();
    void markNoticesRead();
    void markNoticeRead(const LLUUID& id);
    void receiveMessageNotice(const LLSD& event);
    void refreshNoticePicture(S32 category, const LLNotificationPtr& notice);
    bool respondToNotice(S32 category, bool positive);
    bool isActionableNotice(S32 category) const;
    void submit();
    void activateWedge(S32 wedge);
    void bindKey();
    void rememberSlot(const std::string& key, const LLSD& value);
    int resizeHandleAt(S32 x, S32 y) const;

    Page mPage = Page::None;
    Page mConfirmReturn = Page::Travel;
    std::array<LLButton*, RAIL_COUNT> mRail{}, mWedges{};
    std::array<LLRect, RAIL_COUNT> mRailFaces{};
    std::array<LLButton*, GAUGE_COUNT> mGauges{};
    std::array<LLButton*,4> mPixelActions{};
    LLButton* mVoiceKey = nullptr;
    LLButton* mAudioMute = nullptr;
    LLButton* mAudioMixer = nullptr;
    LLButton* mSettingsKey = nullptr;
    std::array<LLButton*, SLOT_COUNT + 1> mTravel{};
    std::array<LLButton*, PIN_COUNT> mPinButtons{};
    std::array<LLButton*, ROW_COUNT> mRows{};
    std::array<std::array<LLButton*, TOOL_SLOTS>, 3> mDockButtons{};
    std::array<std::array<F32, TOOL_SLOTS>, 3> mDockHover{};
    std::array<std::vector<std::string>, 3> mDockNames;
    std::array<S32, 3> mDockSizes = defaultDockSizes;
    std::array<S32, 6> mPartScales{100, 100, 100, 100, 100, 100};
    LLSD mIndividualSizes;
    F32 mCompassScale = 1.f;
    S32 mLeftRailScalePercent = 100;
    S32 railPx(S32 pixels) const { return RPHudLayout::scaledSize(pixels, mLeftRailScalePercent); }
    std::array<S32, 3> mDockVisible{};
    std::array<LLRect, 3> mResizeHandles{};
    std::array<LLRect, 3> mToolTargets{};
    LLRect mDropMarker;
    S32 mDropDock = -1, mDropRank = -1;
    // The strip, the tool in the hand, and what the last drops threw.
    struct Landing
    {
        AeloDropFx::Burst burst;
        S32 x = 0, y = 0;
        F64 at = 0.;
        bool leaving = false;
        std::string tool;
    };
    std::vector<std::string> mStripTools;
    std::string mStripTheme, mCarried;
    LLUUID mStripAgent;
    AeloToolStrip::Plan mStripPlan;
    std::array<F32, AeloToolStrip::kMost + 1> mSeatHeat{};
    std::map<std::string, F64> mSeatLanded;
    unsigned mStripRevision = 0, mDropSeed = 0;
    S32 mStripHot = -1, mStripPress = -1, mStripRank = -1;
    LLCoordGL mStripDown, mCarryAt;
    bool mStripDragging = false, mStripTarget = false;
    F64 mCarrySeen = 0., mTrailAt = 0.;
    std::vector<Landing> mLandings, mCrumbs;
    std::string stripTheme() const;
    AeloToolStrip::Plan stripPlan() const;
    void hudSeats(S32 places, std::vector<LLRect>& seats) const;
    void hudSeat(const LLRect& seat, const std::string& name, const AeloToolSeat::Face& face);
    bool seatsNamed() const;
    std::string dropTheme() const;
    void loadStrip();
    void saveStrip();
    void syncStrip();
    void restStrip();
    void endStripDrag(bool release);
    bool previewStripDrop(S32 x, S32 y);
    void land(S32 x, S32 y, bool leaving, const std::string& tool);
    void drawStrip();
    void drawLandings();
    bool stripMouseDown(S32 x, S32 y);
    bool stripHover(S32 x, S32 y);
    bool stripMouseUp(S32 x, S32 y);
    std::string mDraggedTool;
    LLCoordGL mToolDragStart;
    bool mToolDragging = false;
    S32 mResizeDock = -1, mResizeStart = 0, mResizeSize = 0;
    bool mEditingTools = false;
    Caption mSizeCaption;
    unsigned mToolRevision = 0;
    LLButton* mOverflow = nullptr;
    LLButton* mBarSearch = nullptr;
    LLButton* mIsolineHome = nullptr;
    LLButton* mIsolineFinish = nullptr;
    LLButton* mIsolineWhite = nullptr;
    LLButton* mIsolineDark = nullptr;
    bool mIsolineSeen = false;
    bool mRidge = false, mPointerCovered = false;
    S32 mRidgeShelf = 0; // where nearby chat stands, above the hill
    AeloIsolineRidge::Plan mRidgePlan;
    AeloIsolineRidge::Life mRidgeLife;
    AeloIsolineRidge::Content mRidgeContent;
    AeloIsolineRidge::Terrain mRidgeLand;
    std::list<RidgePerson> mRidgePeople; // a list, so a marker never moves in memory
    LLUUID mHorizonRegion;
    LLVector3d mHorizonSpot;
    F64 mHorizonAt = 0., mRidgeSkyAt = 0., mRidgeDayAt = 0.;
    std::array<F32, 3> mRidgeSun{0.f, 0.f, 1.f}, mRidgeMoon{0.f, 0.f, -1.f};
    S32 mRidgeDay = 0; // the last finish the sun chose: 1 White, -1 Dark
    AeloIsolineRidge::Palette mRidgePaper, mRidgeBefore;
    Caption mRidgeSpeed, mRidgeUnread, mRidgeSign, mRidgeSignDetail;
    std::string mRidgeStyle;
    LLUUID mRidgeRegion, mRidgePlace;
    LLVector3d mRidgeSpot;
    S32 mRidgeParcel = -1;
    F64 mRidgeSeenAt = -99., mRidgeNotice = 0., mRidgeLandAt = 0., mRidgeLandStale = 0., mRidgePeopleAt = 0.;
    // What ISOLINE and MERIDIAN remember from one frame to the next.
    struct Living
    {
        SignatureRest::Arrival place;
        const LLView* over = nullptr;
        Page page = Page::None;
        S32 tooth = -1, unread = 0;
        F64 seen = -99., hush = 0., until = 0., notice = 0.;
        bool ridge = false, calm = false, tucked = false; // tucked: calm because nobody used it
    } mLiving;
    bool nearHud(S32 x, S32 y) const;
    void liveSignature(F64 now, F32 dt);
    void nearbyLines(bool alone);
    // Roleplay in the top bar: label mode, pause, and the life-sim day and time.
    LLButton* mRPLabel = nullptr;
    LLButton* mRPPause = nullptr;
    Caption mRPPlace, mRPRoom, mRPClock;
    LLButton* mNoticeMore = nullptr;
    LLButton* mPictureNoticeMore = nullptr;
    std::array<LLButton*, noticeNames.size()> mContextNotices{};
    std::array<S32, noticeNames.size()> mContextLabels{};
    std::array<bool, noticeNames.size()> mPreviewLabelDirty{};
    std::array<F64, noticeNames.size()> mContextHoldUntil{};
    std::array<F64, noticeNames.size()> mContextDismissedAt{};
    std::array<F64, noticeNames.size()> mContextAt{};
    std::array<std::string, noticeNames.size()> mContextPreview{};
    std::array<LLUUID, noticeNames.size()> mNewestContextNotice{};
    bool mContextEnabled = false;
    LLCoordGL mLastNoticeMouse;
    U64 mNoticeLayoutInput = 0;
    U32 mPictureNoticeRevision = 0;
    std::array<LLUUID, noticeNames.size()> mPresentedNoticeIds{};
    std::array<bool, 2> mShowingMessagePicture{};
    bool mNoticeLayoutDirty = true;
    RPHudLayout::Bounds mNoticeZone{};
    std::set<LLUUID> mReadNotices, mCurrentNotices;
    LLBoundListener mNoticeChanges;
    boost::signals2::scoped_connection mMessageNoticeConnection;
    boost::signals2::scoped_connection mMessageReadConnection;
    boost::signals2::scoped_connection mInkArrivalConnection;
    AeloInkMischief::Motion mInkMotion;
    struct MessageNotice
    {
        LLUUID session, sender, avatar;
        Caption name, snippet;
        LLWString monogram;
        F64 typingUntil = 0.;
    };
    std::array<MessageNotice, 2> mMessageNotices;
    std::array<Caption, 2> mMessageNoticeCounts;
    LLAvatarIconCtrl* mMessagePortrait = nullptr;
    struct NoticePicture
    {
        LLUUID event, source;
        Caption name, detail, count;
        LLWString initial;
        std::string kind;
        bool group = false;
    };
    std::array<NoticePicture, noticeNames.size()> mNoticePictures;
    std::array<LLAvatarIconCtrl*, noticeNames.size()> mNoticePortraitLoaders{};
    S32 mPressedNotice = -1;
    bool mPositiveNotice = false;
    LLUUID mPressedNoticeId;
    bool mNoticesDirty = true, mWasNoticeCenter = false;
    unsigned mLinkNames = 0; // AeloLinkText::changed() when the notice lines were made
    S32 mUnreadIMs = -1;
    F32 mNightSurface = 0.f;
    S32 mMoreCount = 0;
    F64 mSnoozedUntil = 0.;
    bool mLightEffects = false;
    S32 mSlowSamples = 0, mFastSamples = 0;
    Caption mHudMetrics;
    F64 mDomeHoverSince = 0.;
    F32 mDomeHover = 0.f;
    F64 mHudTickMs = 0., mHudDrawMs = 0.;
    S32 mLayoutPasses = 0;
    bool mHudDebug = false;
    LLButton* mVoiceControl = nullptr;
    F32 mOverflowHover = 0.f;
    std::array<Action, ROW_COUNT> mRowActions{};
    LLButton* mPortrait = nullptr;
    LLButton* mDome = nullptr;
    LLButton* mParcelSale = nullptr;
    LLButton* mRlvRelease = nullptr;
    S32 mParcelSalePrice = -1;
    bool mRlvActive = false;
    unsigned mGoToClipboardRevision = 0;
    LLButton* mMiniRail = nullptr;
    LLButton* mClose = nullptr;
    LLView* mVoiceAnchor = nullptr;
    LLLineEditor* mInput = nullptr;
    // Halo: type nearby chat right in the bottom-left ribbon.
    LLLineEditor* mNearbyInput = nullptr;
    LLAvatarIconCtrl* mPortraitLoader = nullptr;
    std::array<F32, RAIL_COUNT> mRailHover{};
    F32 mRailReveal = 0.f;
    S32 mCaptionBand = 0;
    LLRect mPremiumActionTray;
    bool mDockLabelsSeen = true, mDockAutoFitSeen = true;
    // Top bar presentation: one slim strip holding location, balance, time,
    // performance, sound, notifications and the profile portrait.
    bool mBar = false, mBarSetting = true, mSlimCompass = false, mOrbitThemeBar = false;
    RPTopBarPolicy::OrbitHeader mOrbitInstruments;
    LLRect mBarRect;
    // Occupied area of the instruments, including any trim below the header.
    LLRect mKeyStrip;
    // Halo: the bar as three floating capsules (you, where you are, alerts),
    // the side rail as a pill, and Calm mode (Ctrl+Alt+C) that tucks it away.
    LLRect mHaloYou, mHaloWhere, mHaloAlerts, mHaloRail;
    IllustratedHeader mIllustratedHeader;
    std::string mHudTheme;
    bool mHaloCalm = false, mHaloPeek = false, mHaloSeen = true, mRoleplaySeen = false;
    F64 mHaloPeekQuiet = 0.;
    AeloMotion::Presence mCalmPill;
    // Halo quick wheel: each choice glows as the pointer moves toward it.
    std::array<AeloMotion::Spring, RAIL_COUNT> mWedgeGlow{};
    // Halo minimap: a round radar in the bottom-right corner.
    LLRect mHaloMap, mHaloUpdatePill;
    // Halo Notification Center: one card per notification, with its own buttons.
    struct HaloNoticeHit { LLRect box; std::function<void()> act; };
    std::vector<HaloNoticeHit> mHaloNoticeHits;
    std::set<LLUUID> mHaloDismissed;
    AeloMotion::Presence mHaloPanel;
    // Halo: a new notification slides in on the side by itself for a few seconds.
    AeloMotion::Presence mHaloToast;
    LLNotificationPtr mHaloToastNotice;
    std::vector<HaloNoticeHit> mHaloToastHits;
    F64 mHaloToastUntil = 0., mHaloSeenDate = -1., mHaloToastScan = 0.;
    Caption mBarBalance, mBarName, mBarAlerts;
    std::array<Caption, TOOL_SLOTS> mActionCaptions;
    Caption mOverflowCaption;
    F32 mRailFrom = 0.f;
    F64 mRailMotionStart = 0.;

    LLRect mDrawer, mCompass;
    RPCompassArt::Frame mCompassFrame;
    const RPCompassStyle::Design* mCompassDesign = nullptr;
    unsigned mHudPackRevision = 0;
    S32 mActionSplit = 0;
    S32 mActionScalePercent = 100;
    std::array<std::array<LLUIImagePtr, TOOL_SLOTS>, 3> mToolGlyphs{};
    RPHudLayout::Layout mManaged{};
    struct ToolResult
    {
        std::string name, title, searchable;
        RPToolCatalog::Group group;
        bool overflow;
    };
    std::vector<ToolResult> mTools;
    const RPToolCatalog::Section* mToolSection = nullptr;
    S32 mToolResultRows = 0;
    // All tools as the mockup's launcher: every group in its own column.
    bool mLauncher = false;
    std::vector<std::pair<LLRect, std::string>> mLauncherItems;
    LLCoordGL mMouse, mWheelOrigin;
    std::vector<MenuRow> mMenu;
    LLInventoryModel::item_array_t mFavorites;
    std::array<Pin, PIN_COUNT> mPins;
    std::array<S32, noticeNames.size()> mCounts{};
    std::array<std::string, noticeNames.size()> mNoticeLines;
    struct NoticeRow
    {
        LLUUID id;
        std::string label;
    };
    std::array<std::vector<NoticeRow>, noticeNames.size()> mNoticeItems;
    std::array<std::string, 3> mPerfLines;
    std::array<Caption, 3> mPerfCaptions;
    Caption mHaloParcelCaption;
    Caption mRegionCaption, mParcelCaption, mAccessCaption, mFlagsCaption, mClockCaption, mShortClock,
        mBalanceCaption, mDeltaCaption, mPerfCaption, mBadgeCaption, mBotUnread, mTitleCaption, mConfirmCaption,
        mProfileCaption;
    S32 mNoticeGroup = 0;
    S32 mNoticeTab = 0, mMoneyScroll = 0; // Halo: All or Transactions
    S32 mRailPage = 0;
    U32 mPadPrevious = 0;
    S32 mPinCount = 0, mWedge = 0, mWheelAction = 0, mMenuOffset = 0, mSlot = -1, mDragSlot = -1;
    std::array<S32, SLOT_COUNT> mSlotColors{};
    LLUUID mPending, mRegionID, mAccount, mImageID;
    LLPointer<LLViewerFetchedTexture> mImage;
    RPSocial::BadgeAppearance mBadge;
    std::string mTitle, mSearch, mBalanceLabel, mClock, mRegion, mParcel, mProfileTip;
    std::string mRegionAccess, mPerfLabel, mNoticeBadge, mParcelFlags;
    std::string mParcelLimits; // "no fly · no build", only what this parcel restricts
    S32 mParcelID = -1, mBalance = 0, mShownBalance = 0, mPriorBalance = 0;
    S64 mBalanceDelta = 0;
    S32 mFPS = 0, mPing = 0, mBandwidth = 0, mHour = 0, mMinute = 0, mNoticeCount = 0, mStyle = 0;
    bool mBalanceReady = false, mRailOpen = false, mDomeOpen = true, mIdle = false, mCreating = false;
    bool mLayoutDirty = true, mKeyCapture = false, mSounds = true, mVoiceHeld = false;
    KEY mHeld = KEY_NONE;
    F32 mHeading = 0.f;
    F64 mNextSnapshot = 0., mNextPins = 0., mLastInput = 0., mNextFavorites = 0.;
    // Favorite this place: a star beside the place name.
    LLButton* mFavoriteHere = nullptr;
    // Back and forward through the places you've been, and Find a place.
    LLButton* mPlaceBack = nullptr;
    LLButton* mPlaceForward = nullptr;
    LLButton* mPlaceSearch = nullptr;
    void refreshPlaceArrows();
    LLInventoryModel::item_array_t mFavoritesHere;
    bool mFavorited = false;
    F64 mNextFavoriteCheck = 0., mFavoriteChanged = -10., mFavoriteHold = 0.;
    void refreshFavoriteHere();
    void toggleFavoriteHere();
    F64 mArrivalUntil = 0., mDomeUntil = 0., mBalanceSince = 0., mNoticeSince = 0.;
    F64 mPortraitHoverSince = 0.;
    AeloAppearance::PopoverMotion mDrawerMotion;
    AeloAppearance::PopoverMotion mDrawerSwitch;
    AeloWindowMotion::Drive mDrawerDrive{0.f, 0.f, 0.f};
    unsigned mDrawerFrame = 0;
    LLRect mDrawerExitRect, mDrawerAnchor;
    AeloOriginMotion::Anchor mDrawerOrigin;
    AeloOriginMotion::Pose mDrawerPointerPose;
    LLWString mDrawerExitTitle;
    std::array<std::pair<LLRect, LLWString>, ROW_COUNT> mDrawerExitRows;
    std::string mDeltaLabel;
};

LLRect rect(const RPHudLayout::Bounds& bounds)
{
    return LLRect(bounds.left, bounds.top, bounds.right, bounds.bottom);
}

bool Orbit::commandEnabled(const LLCommand& command, LLUICtrl* control)
{
    if (command.isEnabledFunctionName().empty()) return true;
    LLUICtrl::EnableCallbackParam enabled;
    enabled.function_name = command.isEnabledFunctionName();
    enabled.parameter = command.isEnabledParameters();
    return initEnableCallback(enabled)(control, enabled.parameter);
}

bool Orbit::toolEnabled(const std::string& name, LLUICtrl* control)
{
    if (name == "aelo_land_estate") return LLAeloLandEstate::available();
    if (name == "aelo_go_to") return LLAeloGoTo::enabled();
    if (name == "aurexa_rp_hud") return AurexaRP::active() && !AurexaRP::creatorPaused();
    if (name == "aurexa_rp_inventory") return LLFloaterAurexaRPInventory::available();
    if (const auto* shortcut = RPToolCatalog::find(name); shortcut && shortcut->menuAction)
    {
        if (!toolAvailable(name)) return false;
        if (!shortcut->menuEnable) return true;
        const auto* enabled = EnableCallbackRegistry::getValue(shortcut->menuEnable);
        return enabled && (*enabled)(control, LLSD());
    }
    if (const auto* command = LLCommandManager::instance().getCommand(name))
        return commandEnabled(*command, control);
    return true;
}

void Orbit::runCommand(const std::string& name, bool stop)
{
    if (!stop && name=="aurexa_home" && openSidekick()) return;
    if(AeloEditorial::active&&!stop&&(name=="snapshot"||name=="snapshot_native"))
        AeloEditorial::shutterAt=LLFrameTimer::getElapsedSeconds();
    if (!stop && !mEditingTools) strikePaintedDock();
    const auto* shortcut = RPToolCatalog::find(name);
    if (shortcut && shortcut->menuAction)
    {
        if (stop || !toolEnabled(name, this)) return;
        const auto* action = CommitCallbackRegistry::getValue(shortcut->menuAction);
        if (!action) return;
        show(Page::None);
        (*action)(this, LLSD());
        return;
    }
    if (shortcut && shortcut->floater)
    {
        if (toolAvailable(name) && toolEnabled(name, this)) openFloater(shortcut->floater);
        return;
    }
    const auto* command = LLCommandManager::instance().getCommand(name);
    if (!command || (!stop && !commandEnabled(*command, this))) return;
    LLUICtrl::CommitCallbackParam callback;
    callback.function_name = stop ? command->executeStopFunctionName() : command->executeFunctionName();
    callback.parameter = stop ? command->executeStopParameters() : command->executeParameters();
    if (!stop && name != "speak") show(Page::None);
    if (mSidekick && !stop && name!="speak")
    {
        const AeloAppearance::ScopedWindowOrigin origin(sidekickLens());
        auto* previous=gFloaterView ? gFloaterView->getFrontmost() : nullptr;
        initCommitCallback(callback)(this, callback.parameter);
        auto* current=gFloaterView ? gFloaterView->getFrontmost() : nullptr;
        if (current && current!=previous && current->hasFocus()) sidekickWindow(current);
        return;
    }
    initCommitCallback(callback)(this, callback.parameter);
}

void Orbit::stopVoice()
{
    if (!mVoiceHeld) return;
    mVoiceHeld = false;
    mVoiceControl = nullptr;
    runCommand("speak", true);
}

void Orbit::refreshTools()
{
    const LLSD layout = RPTopBar::toolLayout();
    mIndividualSizes = layout["button_sizes"];
    for (size_t i = 0; i < scalableParts.size(); ++i)
        mPartScales[i] = savedPartSize(layout["sizes"], scalableParts[i]);
    stopVoice();
    for (S32 dock = 0; dock < S32(mDockButtons.size()); ++dock)
    {
        auto& names = mDockNames[dock];
        names.clear();
        mDockSizes[dock] = savedPartSize(layout["sizes"], Part(dock));
        const auto& list = layout[RPTopBar::dockKey(toolDocks[dock])];
        for (auto it = list.beginArray(); it != list.endArray(); ++it) names.push_back(it->asString());
        for (S32 i = 0; i < TOOL_SLOTS; ++i)
        {
            auto* button = mDockButtons[dock][i];
            if (i >= S32(names.size()))
            {
                AeloOriginMotion::setLauncher(*button, {});
                continue;
            }
            const auto& name = names[i];
            const auto* command = LLCommandManager::instance().getCommand(name);
            const std::string floater = command && command->executeParameters().isString() &&
                command->executeFunctionName().starts_with("Floater.") ? command->executeParameters().asString() : name;
            AeloOriginMotion::setLauncher(*button, floater);
            button->setToolTip(toolTip(name));
            button->setEnabled(toolEnabled(name, button));
        }
    }
    mLayoutDirty = true;
}

void Orbit::refreshToolArtwork()
{
    // Every theme starts from the shared line icons, in its own ink. A tool that
    // has none keeps its own picture.
    for (S32 dock = 0; dock < S32(mDockButtons.size()); ++dock)
        for (S32 i = 0; i < TOOL_SLOTS && i < S32(mDockNames[dock].size()); ++i)
        {
            const auto& name = mDockNames[dock][i];
            std::string icon;
            if (toolGlyph(name) < 0)
            {
                const auto* command = LLCommandManager::instance().getCommand(name);
                if (command) icon = command->icon();
                else if (const auto* shortcut = RPToolCatalog::find(name)) icon = shortcut->icon;
            }
            mToolGlyphs[dock][i] = !icon.empty() ? LLUI::getUIImage(icon) : LLUIImagePtr{};
        }
}

void Orbit::collectTools()
{
    mTools.clear();
    std::set<std::string> added;
    const auto add = [this, &added](const std::string& name, bool inOverflow = false)
    {
        if (!added.insert(name).second || !toolAvailable(name)) return;
        const auto* shortcut = RPToolCatalog::find(name);
        const auto title = toolTitle(name);
        mTools.push_back({name, title, lowercase(title + " " + name + " " + (shortcut ? shortcut->keywords : "")),
            shortcut ? shortcut->group : RPToolCatalog::Group::All, inOverflow});
    };
    auto& manager = LLCommandManager::instance();
    const LLSD layout = RPTopBar::toolLayout();
    const auto& overflow = layout["overflow"];
    for (auto it = overflow.beginArray(); it != overflow.endArray(); ++it) add(it->asString(), true);
    for (S32 dock = 0; dock < S32(mDockNames.size()); ++dock)
        for (S32 i = mDockVisible[dock]; i < S32(mDockNames[dock].size()); ++i)
            add(mDockNames[dock][i], true);
    for (const auto& shortcut : RPToolCatalog::tools) add(shortcut.id);
    if (gToolBarView)
        for (const auto& name : gToolBarView->orbitCommands())
            add(name);
    for (U32 index = 0; index < manager.commandCount(); ++index)
        if (const auto* command = manager.getCommand(index))
            add(command->name());
}

void Orbit::toolRows(S32& row)
{
    constexpr S32 pageSize = ROW_COUNT - 3;
    std::string query = lowercase(mInput->getText());
    LLStringUtil::trim(query);
    mToolResultRows = 0;
    // Full-scene HUDs use the category view. It includes Browse all commands
    // and fits even when the scene has no action bar or is on a narrow screen.
    const bool launcher = !signatureHUD() && mBar && query.empty() && !mToolSection;
    if (launcher != mLauncher)
    {
        mLauncher = launcher;
        mLayoutDirty = true;
    }
    if (launcher)
    {
        mTitle = "All tools";
        return;
    }
    if (query.empty() && !mToolSection)
    {
        // The four world HUDs replace Overflow with two shortcuts, Block list and Customize.
        static_assert(RPToolCatalog::sections.size() + 3 <= ROW_COUNT, "All tools needs more rows");
        if(mWorld)
        {
            // These HUDs have their own controls. Put the current instrument
            // and the theme picker before the command catalog.
            const char* name=mWorldId=="mono"?"MONO settings":mWorldId=="meridian"?"Meridian settings":
                mWorldId=="murmur"?"Murmur settings":mWorldId=="thorn"?"Thorn settings":mWorldId=="vesper"?"Vesper settings":mWorldId=="seam"?"Seam settings":mWorldId=="void"?"Void settings":mWorldId=="paradox"?"Paradox settings":
                mWorldId=="frequency"?"Frequency settings":mWorldId=="chroma"?"Chroma settings":mWorldId=="drift"?"Drift studio":mWorldId=="typeset"?"TYPESET settings":mWorldId=="switchboard"?"Switchboard settings":
                mWorldId=="papercraft"?"Papercraft settings":mWorldId=="ghostlight"?"Ghostlight settings":"Graffiti setup";
            setRow(row++,name,[this]{show(Page::None);signatureHome();});
            if(toolAvailable("aurexa_theme"))
            {
                const S32 themeRow=row++;
                setRow(themeRow,"Themes & Appearance",[this]{openFloater("aurexa_theme");});
                mRows[themeRow]->setEnabled(toolEnabled("aurexa_theme",mRows[themeRow]));
            }
        }
        for (const auto& section : RPToolCatalog::sections)
        {
            if(mWorld && section.group==RPToolCatalog::Group::Overflow)continue;
            if (section.group == RPToolCatalog::Group::Overflow && (mTools.empty() || !mTools.front().overflow)) continue;
            setRow(row++, section.title, [this, section = &section]
            {
                mToolSection = section;
                mMenuOffset = 0;
                rebuild();
                mInput->setFocus(true);
            });
        }
        if(mWorld && toolAvailable("aelo_block_list"))
        {
            const S32 blockRow=row++;
            setRow(blockRow,"Block list",[this]{runCommand("aelo_block_list");});
            mRows[blockRow]->setEnabled(toolEnabled("aelo_block_list",mRows[blockRow]));
        }
        setRow(row++, "Customize HUD…", [this] { openFloater("aurexa_toolbar_tools"); });
        return;
    }
    if (query.empty()) mTitle = mToolSection->title;
    std::istringstream words(query);
    std::vector<std::string> terms;
    for (std::string word; words >> word;) terms.push_back(word);
    S32 matches = 0;
    for (const auto& tool : mTools)
    {
        if (std::any_of(terms.begin(), terms.end(), [&](const std::string& term)
            { return tool.searchable.find(term) == std::string::npos; })) continue;
        if (query.empty() && mToolSection->group != RPToolCatalog::Group::All)
        {
            const bool inSection = mToolSection->group == RPToolCatalog::Group::Overflow ? tool.overflow :
                tool.group == mToolSection->group;
            if (!inSection) continue;
        }
        if (matches++ < mMenuOffset || row >= pageSize) continue;
        const S32 index = row++;
        ++mToolResultRows;
        setRow(index, tool.title, [this, name = tool.name]
        {
            if (name == "speak")
            {
                runCommand(name);
                runCommand(name, true);
            }
            else runCommand(name);
        }, toolTip(tool.name));
        mRows[index]->setEnabled(toolEnabled(tool.name, mRows[index]));
    }
    if (!matches)
    {
        setRow(row, "No matching tools", [] {});
        mRows[row++]->setEnabled(false);
    }
    if (mMenuOffset > 0)
        setRow(row++, "Previous tools", [this] { mMenuOffset -= pageSize; rebuild(); mInput->setFocus(true); });
    if (matches > mMenuOffset + pageSize)
        setRow(row++, "More tools", [this] { mMenuOffset += pageSize; rebuild(); mInput->setFocus(true); });
    setRow(row++, "Back to tool categories", [this]
    {
        mToolSection = nullptr;
        mSearch.clear();
        mInput->setText(std::string());
        mMenuOffset = 0;
        rebuild();
        mInput->setFocus(true);
    });
}

LLButton* headerHitControl(LLPanel& owner,const std::string& name,std::function<void()> action,bool sounds)
{
    LLButton::Params p;
    p.name(name);
    p.appearance_role("hit");
    p.tool_tip(name);
    p.font(LLFontGL::getFontSansSerifSmall());
    const auto transparent=LLUI::getUIImage("AurexaTransparent");
    p.image_unselected(transparent.get());
    p.image_selected(transparent.get());
    p.image_hover_unselected(transparent.get());
    p.image_hover_selected(transparent.get());
    p.image_pressed(transparent.get());
    p.image_disabled(transparent.get());
    p.draw_focus_border(false); // Orbit paints focus on the same silhouette as the control.
    p.draw_hover_border(false);
    p.hover_hand_cursor(true);
    p.label_shadow(false);
    p.mouse_opaque(true);
    auto* button = LLUICtrlFactory::create<LLButton>(p);
    button->setSoundFlags(sounds?LLView::MOUSE_DOWN:0);
    button->setClickedCallback([fn = std::move(action)](LLUICtrl* source, const LLSD&)
    {
        const AeloAppearance::ScopedWindowOrigin origin(source->calcScreenRect());
        fn();
    });
    owner.addChild(button);
    return button;
}

LLButton* Orbit::control(const std::string& name,Action action)
{
    return headerHitControl(*this,name,std::move(action),mSounds);
}

std::array<LLButton*,4> pixelHeaderActions(LLPanel& owner)
{
    return {headerHitControl(owner,"Conversations",[]{LLFloaterReg::showInstance("im_container");},false),
            headerHitControl(owner,"Friends and groups",[]{LLFloaterReg::showInstance("im_container",LLSD().with("aelo_tab","friends"));},false),
            headerHitControl(owner,"Settings",[]{LLFloaterReg::showInstance("aelo_settings",LLSD(),true);},false),
            headerHitControl(owner,"Quit viewer…",[]{LLAppViewer::instance()->userQuit();},false)};
}

void arrangePixelActions(const IllustratedHeader& hdr,const std::array<LLButton*,4>& buttons)
{
    for (size_t i=0;i<buttons.size();++i)
    {
        auto* b=buttons[i];
        if (hdr.pixel() && b->getRect()!=hdr.pixelKeys[i+1]) b->setShape(hdr.pixelKeys[i+1]);
        b->setVisible(hdr.pixel());
    }
}

void indicatePixelAction(const IllustratedHeader& hdr,const std::array<LLButton*,4>& buttons,S32 x,S32 y)
{
    if (!hdr.pixel()) return;
    const LLColor4 ink=AeloNativePremium::referenceInk(hdr.theme->ink,.8f);
    for (const auto* b:buttons)
    {
        const auto& key=b->getRect();
        if (b->hasFocus() || key.pointInRect(x,y)) gl_line_2d(key.mLeft+3,key.mBottom,key.mRight-3,key.mBottom,ink);
    }
}

Orbit::Orbit(const LLPanel::Params& params) : LLPanel(params)
{
    AeloOriginMotion::externalParent = getHandle();
    AeloOriginMotion::externalPointer = [](LLView* view, S32& x, S32& y)
    {
        return static_cast<Orbit*>(view->getParent())->mapDrawerPointer(view, x, y);
    };
    mSounds=gSavedSettings.getBOOL("RPOrbitSounds");
    if (auto channel = LLNotifications::instance().getChannel("Unique"))
        mNoticeChanges = channel->connectChanged([this](const LLSD&) {
            mNoticesDirty = true;
            mNextSnapshot = 0.;
            return false;
        });
    setBackgroundVisible(false);
    setMouseOpaque(false);
    setFollowsAll();
    setFocusRoot(true);
    mMessageNoticeConnection = LLIMModel::instance().addNewMsgCallback([this](const LLSD& event){
        if (AeloNativePremium::artwork.id==AeloInkMischief::id) mNextSnapshot=0.;
        receiveMessageNotice(event);
    });
    mInkArrivalConnection = LLViewerParcelMgr::getInstance()->setTeleportFinishedCallback(
        [this](const LLVector3d&, const bool&) {
            if (mSidekick) mBotTravelUntil = F64(LLFrameTimer::getElapsedSeconds()) + 3.;
            if (mIllustratedHeader.theme && mIllustratedHeader.theme->id==AeloInkMischief::id &&
                AeloReferenceHeader::animateContent)
            {
                mInkMotion.landscape=LLFrameTimer::getElapsedSeconds();
                dirtyRect();
            }
        });
    mMessageReadConnection = LLIMModel::instance().addNoUnreadMsgsCallback([this](const LLSD& event) {
        const LLUUID session=event["session_id"].asUUID();
        for (auto& message : mMessageNotices)
            if (message.session==session) message={};
        mNoticesDirty=true;
        mNextSnapshot=0.;
        mNoticeLayoutDirty=true;
    });
    mPortrait = control("Profile and availability", [this]{show(portraitPage(mPage) ? Page::None : Page::Profile);});
    mPixelActions=pixelHeaderActions(*this);
    arrangePixelActions(mIllustratedHeader,mPixelActions);
    mDome = control("Compass and location", [this]{
        if (!LLAeloGoTo::open()) show(Page::Location);
    });
    mDome->setAeloAppearanceRole("compass");
    mFavoriteHere = control("Favorite this place (right-click to copy its link)", [this]{ toggleFavoriteHere(); });
    mFavoriteHere->setVisible(false);
    mPlaceBack = control("Back", [this]{
        auto* history = LLTeleportHistory::getInstance();
        if (history->getCurrentItemIndex() > 0) { show(Page::None); history->goBack(); }
    });
    mPlaceForward = control("Forward", [this]{
        auto* history = LLTeleportHistory::getInstance();
        if (history->getCurrentItemIndex() + 1 < S32(history->getItems().size())) { show(Page::None); history->goForward(); }
    });
    mPlaceSearch = control("Find a place", [this]{ show(mPage == Page::Places ? Page::None : Page::Places); });
    mPlaceSearch->setToolTip(std::string("Find a place, landmark or region"));
    for (auto* button : {mPlaceBack, mPlaceForward, mPlaceSearch}) button->setVisible(false);
    LLButton::Params sale;
    sale.name("parcel_sale");
    sale.tool_tip("Review the current parcel’s sale details");
    sale.hover_hand_cursor(true);
    sale.visible(false);
    mParcelSale = LLUICtrlFactory::create<LLButton>(sale);
    mParcelSale->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (LLAeloLandEstate::available()) openFloater("aelo_land_estate");
    });
    addChild(mParcelSale);
    LLButton::Params release;
    release.name("rlv_release");
    release.label("RLV active · Release");
    release.tool_tip("Clear RLV restrictions and turn off RLV (Ctrl+Shift+F12)");
    release.hover_hand_cursor(true);
    release.visible(false);
    mRlvRelease = LLUICtrlFactory::create<LLButton>(release);
    mRlvRelease->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaRLV::release(); });
    addChild(mRlvRelease);
    mMiniRail = control("Orbit menu", [this]{handleRail(7);});
    mClose = control("Close drawer", [this]{show(Page::None);});
    mClose->setAeloAppearanceRole("icon");
    mClose->setAeloAppearanceGlyph(S32(AeloAppearance::Glyph::Close));
    for (S32 i = 0; i < RAIL_COUNT; ++i)
    {
        mRail[i] = control(railNames[i], [this,i]{handleRail(i);});
        mWedges[i] = control(categories[i], [this,i]{activateWedge(i);});
        label(mWedges[i], categories[i]);
    }
    AeloOriginMotion::setLauncher(*mRail[3], "search");
    AeloOriginMotion::setLauncher(*mRail[5], "inventory");
    AeloOriginMotion::setLauncher(*mRail[6], "world_map");
    const std::array<Page, GAUGE_COUNT> pages{Page::Wallet,Page::Time,Page::Performance,Page::Notifications,Page::Gauges};
    const std::array<const char*, GAUGE_COUNT> names{"Wallet","World time and environment","Performance","Notifications","Status gauges"};
    for (S32 i = 0; i < GAUGE_COUNT; ++i)
        mGauges[i] = control(names[i], [this,page=pages[i]]{show(page);});
    // Talk: held or clicked, as the voice settings say, like the dock's voice tool.
    mVoiceKey = control("Voice", []
    {
        if (!LLVoiceClient::getInstance()->voiceEnabled()) LLFloaterReg::showInstance("chat_voice");
    });
    mVoiceKey->setVisible(false);
    mVoiceKey->setMouseDownCallback([this](LLUICtrl* sender, const LLSD&)
    {
        const auto* command = LLCommandManager::instance().getCommand("speak");
        if (!command || !commandEnabled(*command, sender)) return;
        mVoiceControl = mVoiceKey;
        mVoiceHeld = true;
        runCommand("speak");
    });
    mVoiceKey->setMouseUpCallback([this](LLUICtrl*, const LLSD&) { if (mVoiceControl == mVoiceKey) stopVoice(); });
    mAudioMute = control("Mute or unmute all viewer audio", []
        { gSavedSettings.setBOOL("MuteAudio", !gSavedSettings.getBOOL("MuteAudio")); });
    mAudioMixer = control("Music, media & volume: DJ streams, radio, media and every volume level", []{ LLFloaterReg::toggleInstance("aelo_volume_mixer"); });
    // The settings cogwheel: every layout and theme shows it beside the alerts.
    mSettingsKey = control("Settings (Ctrl+P)", [this]
    {
        show(Page::None);
        LLFloaterReg::toggleInstance("aelo_settings");
    });
    mNoticeMore = control("Open Notification Center", [this]{show(Page::Notifications);});
    mNoticeMore->setVisible(false);
    mPictureNoticeMore = control("More notifications", [this]{show(Page::Notifications);});
    mPictureNoticeMore->setVisible(false);
    for (S32 group=0; group<S32(mContextNotices.size()); ++group)
    {
        mContextNotices[group] = control(noticeNames[group], [this, group]{openContextNotice(group);});
        mContextNotices[group]->setVisible(false);
    }
    mOverflow = control("All tools", [this]{
        if (!mEditingTools && mPage != Page::Tools && worldTools()) return;
        if (!mEditingTools) strikePaintedDock();
        show(mPage == Page::Tools ? Page::None : Page::Tools);
    });
    mBarSearch = control("Search", [this]
    {
        // One search over places, groups, people, inventory, tools and settings,
        // and the box to paste a link in, in every layout.
        if (mSidekick) { openFloater("aelo_search_everything"); return; }
        show(Page::None);
        LLFloaterAeloSearchEverything::show();
    });
    mBarSearch->setToolTip(std::string("Search anything, or paste a link to go there"));
    mBarSearch->setVisible(false);
    mIsolineHome = control("ISOLINE overview", []{ LLFloaterReg::showInstance("aurexa_home"); });
    mIsolineHome->setToolTip(std::string("Open the ISOLINE overview"));
    const auto selectFinish=[](bool dark){
        const auto style=AurexaGlass::premiumStyle();
        if (!AeloNativePremium::isIsoline(style)) return;
        if (!AurexaShop::ownsTheme(style)) LLFloaterReg::showInstance("aurexa_theme");
        else if ((style=="isoline_dark")!=dark) AurexaShop::applyTheme(dark?"isoline_dark":"isoline");
    };
    mIsolineWhite = control("ISOLINE White", [selectFinish]{ selectFinish(false); });
    mIsolineDark = control("ISOLINE Dark", [selectFinish]{ selectFinish(true); });
    mIsolineWhite->setToolTip(std::string("Use ISOLINE White"));
    mIsolineDark->setToolTip(std::string("Use ISOLINE Dark"));
    mIsolineFinish = control("Switch ISOLINE finish", [selectFinish]{
        selectFinish(AurexaGlass::premiumStyle()=="isoline");
    });
    mIsolineFinish->setToolTip(std::string("Switch between ISOLINE White and Dark"));
    mIsolineHome->setVisible(false);
    mIsolineFinish->setVisible(false);
    mIsolineWhite->setVisible(false);
    mIsolineDark->setVisible(false);
    createMeridian();
    createSidekick();
    mRPLabel = control("Label objects", []{ LLFloaterAeloRPLabel::beginLabelMode(); });
    mRPLabel->setToolTip(std::string("Label mode: click anything in your home and say what it is"));
    mRPLabel->setVisible(false);
    mRPPause = control("Pause needs", []
    {
        if (!AurexaRP::active()) return;
        AurexaRP::data()["options"]["paused"] = !AurexaRP::savedData()["options"]["paused"].asBoolean();
        AurexaRP::save();
    });
    mRPPause->setToolTip(std::string("Pause or resume your needs"));
    mRPPause->setVisible(false);
    mOverflow->setToolTip(std::string("Search all tools · Ctrl+Alt+K"));
    for (S32 dock = 0; dock < S32(mDockButtons.size()); ++dock)
        for (S32 i = 0; i < TOOL_SLOTS; ++i)
        {
            auto* button = control("Orbit " + std::string(RPTopBar::dockLabel(toolDocks[dock])) +
                " " + std::to_string(i + 1), [this, dock, i]
                {
                    const auto& names = mDockNames[dock];
                    if (i < S32(names.size()) && names[i] != "speak") runCommand(names[i]);
                });
            mDockButtons[dock][i] = button;
            button->setMouseDownCallback([this, dock, i](LLUICtrl* sender, const LLSD&)
            {
                const auto& names = mDockNames[dock];
                if (i >= S32(names.size())) return;
                if (!mEditingTools && AeloReference::animateContent &&
                    AeloNativePremium::artwork.id==AeloInkMischief::id)
                {
                    const auto icon=AeloIcons::forTool(names[i]);
                    if (icon==AeloIcons::Icon::Photo) mInkMotion.shutter=LLFrameTimer::getElapsedSeconds();
                    if (icon==AeloIcons::Icon::Voice) mInkMotion.voice=LLFrameTimer::getElapsedSeconds();
                }
                if (names[i] != "speak") return;
                const auto* command = LLCommandManager::instance().getCommand(names[i]);
                if (command && commandEnabled(*command, sender))
                {
                    mVoiceControl = mDockButtons[dock][i];
                    mVoiceHeld = true;
                    runCommand(names[i]);
                }
            });
            button->setMouseUpCallback([this, button](LLUICtrl*, const LLSD&)
            {
                if (mVoiceControl == button) stopVoice();
            });
        }
    LLView::Params voiceAnchor;
    voiceAnchor.name("Orbit voice call anchor");
    voiceAnchor.mouse_opaque(false);
    mVoiceAnchor = LLUICtrlFactory::create<LLView>(voiceAnchor);
    addChildInBack(mVoiceAnchor);
    for (S32 i = 0; i <= SLOT_COUNT; ++i)
    {
        mTravel[i] = control(i == SLOT_COUNT ? "More Favorites" : "Fast Travel " + std::to_string(i+1),
            [this,i]{if(i==SLOT_COUNT)show(Page::Favorites);else pick(i);});
        label(mTravel[i], i == SLOT_COUNT ? "…" : std::to_string(i+1));
    }
    for (S32 i = 0; i < PIN_COUNT; ++i)
        mPinButtons[i] = control("Compass pin " + std::to_string(i+1), [this]{show(Page::Location);});
    for (S32 i = 0; i < ROW_COUNT; ++i)
        mRows[i] = control("Orbit action " + std::to_string(i+1), [this,i]{
            if (mRowActions[i]) { const auto invoke = mRowActions[i]; invoke(); }
        });
    LLLineEditor::Params p;
    p.name("Orbit text entry");
    p.font(LLFontGL::getFontSansSerifSmall());
    p.max_length.bytes(254);
    p.commit_on_focus_lost(false);
    p.text_color(LLUIColorTable::instance().getColor("AurexaText"));
    p.cursor_color(LLUIColorTable::instance().getColor("AurexaText"));
    mInput = LLUICtrlFactory::create<LLLineEditor>(p);
    mInput->setCommitCallback([this](LLUICtrl*,const LLSD&){submit();});
    addChild(mInput);
    {
        LLLineEditor::Params say;
        say.name("Halo nearby chat");
        say.font(LLFontGL::getFontSansSerif());
        say.max_length.bytes(1023);
        say.commit_on_focus_lost(false);
        say.text_color(LLUIColorTable::instance().getColor("AurexaText"));
        say.cursor_color(LLUIColorTable::instance().getColor("AurexaText"));
        say.visible(false);
        // No box of its own: the text sits right on the ribbon's pill.
        say.background_image(LLUI::getUIImage("AurexaTransparent"));
        say.background_image_focused(LLUI::getUIImage("AurexaTransparent"));
        say.background_image_disabled(LLUI::getUIImage("AurexaTransparent"));
        say.draw_focus_border(false);
        say.border.border_thickness(0);
        say.text_tentative_color(LLUIColorTable::instance().getColor("AurexaMuted"));
        say.text_pad_left(8);
        mNearbyInput = LLUICtrlFactory::create<LLLineEditor>(say);
        mNearbyInput->setLabel(LLStringExplicit("Say something nearby"));
        mNearbyInput->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            // Enter sends to nearby chat, like the chat bar (gestures and /me included).
            const std::string text = mNearbyInput->getText();
            if (!text.empty()) AeloNearbyRibbon::say(text);
            mNearbyInput->clear();
        });
        addChild(mNearbyInput);
    }
    LLAvatarIconCtrl::Params portrait;
    portrait.name("Orbit avatar profile cache");
    portrait.visible(false);
    portrait.mouse_opaque(false);
    mPortraitLoader=LLUICtrlFactory::create<LLAvatarIconCtrl>(portrait);
    addChild(mPortraitLoader);
    mMessagePortrait=LLUICtrlFactory::create<LLAvatarIconCtrl>(portrait);
    addChild(mMessagePortrait);
    for (S32 category : {2,6,8})
    {
        mNoticePortraitLoaders[category]=LLUICtrlFactory::create<LLAvatarIconCtrl>(portrait);
        addChild(mNoticePortraitLoaders[category]);
    }
}

void Orbit::label(LLButton* button, const std::string& text)
{
    button->setLabel(text);
    const auto* pack = AeloHudPack::active();
    const LLUIColor ink = pack ? LLUIColor(pack->text) : LLUIColorTable::instance().getColor("AurexaText");
    button->setUnselectedLabelColor(ink);
    button->setSelectedLabelColor(ink);
}

void Orbit::place(LLButton* button, const LLRect& rect, bool visible)
{
    if (visible && button->getRect() != rect) button->setShape(rect);
    if (button->getVisible() != visible)
    {
        button->setHighlight(false);
        button->setVisible(visible);
    }
}

void Orbit::openFloater(const char* name)
{
    if (name && std::string_view(name)=="aurexa_home" && openSidekick()) return;
    show(Page::None);
    if (mSidekick && name) return launchSidekickWindow(name,LLSD());
    LLFloaterReg::showInstance(name, LLSD(), true);
}

void Orbit::openPortraitFloater(const char* name)
{
    static LLCachedControl<bool> animate(gSavedSettings, "AeloPortraitSpring", true);
    LLRect anchor;
    if (animate) anchor = mPortrait->calcScreenRect();
    const AeloAppearance::ScopedWindowOrigin origin(anchor);
    if (name) openFloater(name);
    else
    {
        show(Page::None);
        LLAvatarActions::showProfile(gAgentID);
    }
}

void Orbit::handleRail(S32 index)
{
    if (!mEditingTools) strikePaintedDock();
    if (AeloOriginMotion::hasMinimizedWindow(mRail[index]))
    {
        const char* name = index == 3 ? "search" : index == 5 ? "aelo_inventory_flow" : "world_map";
        if (auto* window = LLFloaterReg::findInstance(name); window && window->isMinimized())
        {
            show(Page::None);
            window->setMinimized(false);
            window->setVisibleAndFrontmost(true);
            return;
        }
    }
    // Halo: Inventory opens the flowing list straight away.
    if (index == 5 && (haloLayout() || mSidekick))
    {
        show(Page::None);
        LLFloaterReg::toggleInstanceOrBringToFront("aelo_inventory_flow");
        return;
    }
    mRailPage=index;
    if(index==3){show(Page::None);LLFloaterAeloSearchEverything::show();return;}
    if(index==7)show(gSavedSettings.getBOOL("RPOrbitClassicMenus")?Page::Classic:Page::Menu);
    else show(Page::Rail);
}

void Orbit::show(Page next)
{
    if (mSidekick && next!=mPage && next!=Page::None)
    {
        mBotLaunchAt = LLFrameTimer::getElapsedSeconds();
        mBotWindow = {};
    }
    if (mSidekick && next!=Page::None && mBotProjected) LLFloaterReg::hideInstance("aelo_sidekick");
    if (next == Page::Notifications && next != mPage)
    {
        mHaloPanel.spring.snap(0.f);
        mNoticeTab = mMoneyScroll = 0;
    }
    if (next != Page::None && mHaloCalm && !mHaloPeek)
    {
        // A menu opened from the keyboard brings the calm HUD along.
        mHaloPeek = true;
        mHaloPeekQuiet = LLFrameTimer::getElapsedSeconds() + 1.2;
    }
    if (!signatureHUD() && next != mPage && (drawerPage(mPage) || drawerPage(next)))
    {
        static LLCachedControl<bool> animate(gSavedSettings, "AeloPortraitSpring", true);
        const F64 now = LLFrameTimer::getElapsedSeconds();
        const bool entering = drawerPage(next);
        const bool switching = entering && drawerPage(mPage);
        const bool origin = AeloOriginMotion::enabled();
        const auto recipe = AeloOriginMotion::configuredSettings(AeloAppearance::tokens.reduceMotion);
        const bool reduced = origin ? recipe.style == AeloOriginMotion::Style::Fade :
            AeloAppearance::tokens.reduceMotion || AeloHudPack::reduceDockMotion() || mLightEffects;
        if (drawerPage(mPage))
        {
            mDrawerExitRect = mDrawer;
            mDrawerExitTitle = mTitleCaption.wide;
            if (origin)
                for (S32 i = 0; i < ROW_COUNT; ++i)
                    mDrawerExitRows[i] = mRows[i]->getVisible()
                        ? std::make_pair(mRows[i]->getRect(), mRows[i]->getCurrentLabel().getWString())
                        : std::pair<LLRect, LLWString>{};
        }
        if (entering)
        {
            if (origin && (!switching || !(portraitPage(mPage) && portraitPage(next))))
            {
                LLView* source = AeloOriginMotion::currentWidget.view.get();
                if (portraitPage(next) && (!source || mClose == source)) source = mPortrait;
                if (next == Page::Search && !source) source = mSidekick ? mBarSearch : mRail[3];
                if (!source && (next == Page::Commands || next == Page::Menu || next == Page::Classic))
                    source = mSidekick ? mGauges[4] : mMiniRail->getVisible() ? mMiniRail : mRail[7];
                if (mSidekick && next!=Page::Wheel)
                    mDrawerOrigin = {sidekickLens(), {}, AeloOriginMotion::Shape::Circle};
                else if (source) mDrawerOrigin = {source->calcScreenRect(), source->getHandle(),
                    source == mPortrait ? AeloOriginMotion::Shape::Circle : AeloOriginMotion::Shape::Rectangle};
                else if (next == Page::Wheel)
                {
                    S32 x, y;
                    localPointToScreen(mWheelOrigin.mX, mWheelOrigin.mY, &x, &y);
                    mDrawerOrigin = {centered(x, y, 24, 24), {}, AeloOriginMotion::Shape::Circle};
                }
                else mDrawerOrigin = {};
            }
            if (mSidekick && next!=Page::Wheel)
                screenRectToLocal(sidekickLens(), &mDrawerAnchor);
            else if (!AeloAppearance::windowOrigin.isEmpty())
                screenRectToLocal(AeloAppearance::windowOrigin, &mDrawerAnchor);
            else if (!switching || next == Page::Search || next == Page::Commands)
            {
                if (portraitPage(next)) mDrawerAnchor = mPortrait->getRect();
                else if (next == Page::Search) mDrawerAnchor = (mSidekick ? mBarSearch : mRail[3])->getRect();
                else if (next == Page::Commands || next == Page::Menu || next == Page::Classic)
                    mDrawerAnchor = (mSidekick ? mGauges[4] : mMiniRail->getVisible() ? mMiniRail : mRail[7])->getRect();
                else mDrawerAnchor = LLRect();
            }
        }
        mDrawerSwitch = {};
        mDrawerSwitch.retarget(now, 1.f,
            animate && switching ? (reduced ? AeloAppearance::popoverReducedSeconds : .18f) : 0.f);
        if (!entering && next != Page::None)
        {
            mDrawerMotion = {};
            mDrawerDrive.snap(0.f);
        }
        else if (origin)
        {
            const F32 to = entering ? 1.f : 0.f;
            const auto feel = AeloOriginMotion::configuredFeel(AeloAppearance::tokens.reduceMotion);
            if (!AeloOriginMotion::available()) mDrawerDrive.snap(to);
            else if (mDrawerDrive.target != to)
            {
                if (std::abs(mDrawerDrive.value - mDrawerDrive.target) < .01f)
                {
                    mDrawerDrive.begin(1.f - to, to, entering ? feel.open : feel.close);
                    mDrawerFrame = 0;
                }
                else mDrawerDrive.turn(to);
            }
        }
        else
        {
            const F32 seconds = !animate ? 0.f : reduced ? AeloAppearance::popoverReducedSeconds
                : entering ? AeloAppearance::popoverOpenSeconds : AeloAppearance::popoverCloseSeconds;
            mDrawerMotion.retarget(now, entering ? 1.f : 0.f, seconds);
        }
    }
    if (mInput->hasFocus()) mInput->setFocus(false);
    if (signatureHUD() && (next==Page::Tools || mPage==Page::Tools))
        mInput->setLabel(LLStringExplicit(next==Page::Tools?"Search all tools":""));
    if (next != mPage)
    {
        mSearch.clear();
        mMenuOffset = 0;
    }
    if (mSidekick && next==Page::None && mPage!=Page::None) mBotLaunchAt = -10.;
    mPage = next;
    if (next != Page::Settings) mKeyCapture = false;
    if (next == Page::Wheel) mWheelAction = 0;
    mLastInput = LLFrameTimer::getElapsedSeconds();
    if (next == Page::Search || next == Page::Commands || next == Page::Classic || next == Page::Wheel)
    {
        mMenu.clear();
        for (const auto& shortcut : RPToolCatalog::tools)
            if (shortcut.menuAction && toolAvailable(shortcut.id))
            {
                if (shortcut.group == RPToolCatalog::Group::Social)
                    mMenu.push_back({shortcut.title, "Communicate", {}, &shortcut});
                else
                    mMenu.push_back({shortcut.title, "Build / Upload", {}, &shortcut});
            }
        if (gMenuBarView) collectMenu(gMenuBarView, {}, mMenu);
    }
    if (next == Page::Tools)
    {
        if (signatureHUD())
        {
            syncToolAccount();
            refreshTools();
            mDockVisible = {};
        }
        mToolSection = nullptr;
        collectTools();
    }
    if (next == Page::NoticeGroup)
    {
        mNoticesDirty = true;
        mNextSnapshot = 0.;
    }
    if (next == Page::Travel || next == Page::Favorites) favorites();
    if (next == Page::Location) mInput->setText(mRegion);
    else if (next == Page::EditSlot && mSlot >= 0 && mSlot < S32(mFavorites.size()))
    {
        const auto id=mFavorites[mSlot]->getUUID().asString();
        const LLSD names=gSavedPerAccountSettings.getLLSD("RPOrbitTravelNames");
        mInput->setText(names.has(id)?names[id].asString():mFavorites[mSlot]->getName());
    }
    else mInput->setText(std::string());
    rebuild();
    mLayoutDirty = true;
    layout();
    if (next == Page::Search || next == Page::Tools || next == Page::Location || next == Page::EditSlot || next == Page::Places)
        mInput->setFocus(true);
}

bool Orbit::mapDrawerPointer(const LLView* view, S32& x, S32& y) const
{
    if (signatureHUD() || !AeloOriginMotion::available() || !drawerPage(mPage)) return true;
    if (view != mInput && view != mClose && std::find(mRows.begin(), mRows.end(), view) == mRows.end() &&
        std::find(mWedges.begin(), mWedges.end(), view) == mWedges.end()) return true;
    const auto& pose = mDrawerPointerPose;
    if (pose.alpha <= 0.f) return false;
    LLRect bounds;
    localRectToScreen(mDrawer, &bounds);
    const F32 logicalY = (F32(y) - pose.y) / pose.scaleY;
    const F32 v = llclamp((logicalY - F32(bounds.mBottom)) / F32(llmax(1, bounds.getHeight())), 0.f, 1.f);
    x = llfloor(pose.xFrom(F32(x), F32(bounds.mLeft) + F32(bounds.getWidth()) * .5f, v));
    y = llfloor(logicalY);
    return true;
}

void Orbit::setRow(S32 row, const std::string& name, Action action, const std::string& tip)
{
    if (row < 0 || row >= ROW_COUNT) return;
    mRowActions[row] = std::move(action);
    label(mRows[row], name);
    mRows[row]->setToolTip(tip.empty() ? name : tip);
}

void Orbit::menuRows(S32& row, const std::string& category)
{
    const S32 firstRow=row;
    const S32 pageSize=llmax(1,ROW_COUNT-2-firstRow);
    const S32 limit=mPage==Page::Wheel?3:pageSize;
    const std::string query=lowercase(mInput->getText());
    S32 matches=0;
    for (const MenuRow& item : mMenu)
    {
        if (!category.empty() && !std::string_view(item.trail).starts_with(category)) continue;
        if (item.shortcut)
        {
            if (query.empty() && mPage == Page::Search) continue;
            const auto searchable = lowercase(item.label + " " + item.trail + " " + item.shortcut->keywords);
            std::istringstream words(query);
            bool match = true;
            for (std::string word; match && words >> word;) match = searchable.find(word) != std::string::npos;
            if (!match) continue;
        }
        else if (!query.empty() && lowercase(item.label + " " + item.trail).find(query) == std::string::npos) continue;
        if (matches++ < mMenuOffset || row-firstRow >= limit || row >= ROW_COUNT-1) continue;
        if (item.shortcut)
        {
            setRow(row, item.label, [this, shortcut = item.shortcut] { runCommand(shortcut->id); }, item.trail);
            mRows[row++]->setEnabled(toolEnabled(item.shortcut->id, this));
            continue;
        }
        setRow(row++,item.label,[this,ref=item.view]{
            auto* current = enabledMenuItem(dynamic_cast<LLMenuItemGL*>(ref.get()));
            if (!current) return;
            show(Page::None);
            current->onCommit();
        },item.trail.empty()?item.label:item.trail+" / "+item.label);
    }
    const S32 shown=row-firstRow;
    if (mPage!=Page::Wheel && mMenuOffset > 0)
        setRow(row++,"Previous results",[this,pageSize]{mMenuOffset=llmax(0,mMenuOffset-pageSize);rebuild();});
    if (mPage!=Page::Wheel && matches > mMenuOffset+shown)
        setRow(row++,"More results",[this,pageSize]{mMenuOffset+=pageSize;rebuild();});
}

void Orbit::rebuild()
{
    for (auto& action : mRowActions) action = {};
    for (auto* button : mRows) button->setEnabled(true);
    mTitle.clear();
    S32 row = 0;
    auto add = [&](const std::string& name,Action action){setRow(row++,name,std::move(action));};
    auto floater = [&](const std::string& label,const char* name){add(label,[this,name]{openFloater(name);});};
    switch (mPage)
    {
        case Page::Rail:
            mTitle=railNames[mRailPage];
            switch(mRailPage)
            {
                case 0:
                    add("Go back",[this]{show(Page::None);LLTeleportHistory::getInstance()->goBack();});
                    floater("Places and history","places");
                    break;
                case 1:
                    add("Go forward",[this]{show(Page::None);LLTeleportHistory::getInstance()->goForward();});
                    floater("Places and history","places");
                    break;
                case 2:
                    add("Teleport home",[this]{show(Page::None);gAgent.teleportHome();});
                    add("Fast Travel",[this]{show(Page::Travel);});
                    break;
                case 4:
                    floater("Friends and groups","aelo_people");
                    floater("Conversations","im_container");
                    break;
                case 5:
                    floater("Inventory", RPTopBar::inventoryFloater());
                    floater("Outfits", "appearance");
                    floater("Outfit Catalog", "aelo_outfit_catalog");
                    break;
                case 6:
                    if (LLAeloGoTo::enabled()) floater("Go to", "aelo_go_to");
                    if (LLAeloLandEstate::available()) floater("Land & Estate", "aelo_land_estate");
                    floater("World map","world_map");
                    floater("Places and landmarks","places");
                    break;
            }
            break;
        case Page::Menu:
            mTitle=mSidekick ? "Viewer menu" : "Orbit";
            add("Spaces / window overview",[this]{show(Page::None);RPSpaces::toggle();});
            floater("Flow / smoothness","aelo_flow");
            floater("Shoe Contact","aelo_shoe_contact");
            add("Command wheel",[this]{mWheelOrigin=mMouse;show(Page::Wheel);});
            add("Search commands",[this]{show(Page::Search);});
            add("Fast Travel",[this]{show(Page::Travel);});
            add("All tools",[this]{show(Page::Tools);});
            add("Classic menus",[this]{show(Page::Classic);});
            add("Orbit settings",[this]{show(Page::Settings);});
            break;
        case Page::Classic:
            mTitle="Classic menus";
            add(mSidekick ? "Viewer menu" : "Orbit menu",[this]{show(Page::Menu);});
            add("Orbit settings",[this]{show(Page::Settings);});
            if(gMenuBarView)
                for(LLView* view:*gMenuBarView->getChildList())
                    if(auto* branch=dynamic_cast<LLMenuItemBranchGL*>(view);
                        branch&&branch->getVisible()&&branch->getBranch()&&row<ROW_COUNT)
                    {
                        const auto ref=branch->getBranch()->getHandle();
                        add(branch->getLabel(),[this,ref]{
                            if(auto* native=dynamic_cast<LLMenuGL*>(ref.get()))
                                LLMenuGL::showPopup(this,native,mDrawer.mRight,mDrawer.mTop);
                        });
                    }
            break;
        case Page::Commands:
            mTitle=categories[mWedge];
            menuRows(row,mTitle);
            break;
        case Page::Search:
            mTitle=mSidekick ? "Search Aelo" : "Search Orbit";
            if(mInput->getText().empty())
            {
                if (LLAeloGoTo::enabled()) floater("Go to", "aelo_go_to");
                add("Find viewer tools",[this]{show(Page::Tools);});
                add("Upload files…", [this] {
                    mInput->setText(LLStringExplicit("upload"));
                    mSearch = "upload";
                    mMenuOffset = 0;
                    mInput->setFocus(true);
                    rebuild();
                });
                floater("People","aelo_people");
                floater("Places","places");
                floater("Inventory", RPTopBar::inventoryFloater());
                floater("Settings","aelo_settings");
            }
            else
            {
                const std::string query=mInput->getText();
                std::string keyword = lowercase(query);
                LLStringUtil::trim(keyword);
                if (keyword == "upload")
                {
                    mTitle = "Upload files";
                    menuRows(row, "Build / Upload");
                    break;
                }
                if (LLAeloGoTo::enabled())
                    add("Preview as a destination",[this,query]{show(Page::None);LLAeloGoTo::open(query);});
                add("Search people and places",[this,query]{
                    show(Page::None);
                    LLFloaterReg::showInstance("search",LLSD().with("query",query),true);
                });
                add("Search my inventory",[this,query]{
                    show(Page::None);
                    LLFloaterReg::showInstance("inventory",LLSD().with("search",query),true);
                });
            }
            menuRows(row,{});
            break;
        case Page::Profile:
            mTitle="Profile and availability";
            add("View profile",[this]{openPortraitFloater(nullptr);});
            add("Availability",[this]{show(Page::Availability);});
            add("Edit Activity",[this]{openPortraitFloater("rp_activity");});
            add("Switch accounts",[this]{openPortraitFloater("aelo_switch_accounts");});
            if (mSidekick)
            {
                add("Open Sidekick",[this]{openSidekick();});
                add("All tools",[this]{show(Page::Tools);});
                break;
            }
            add(gSavedSettings.getBOOL("RPOrbitShowRail")?"Hide left rail":"Show left rail",[this]{
                gSavedSettings.setBOOL("RPOrbitShowRail",!gSavedSettings.getBOOL("RPOrbitShowRail"));
                show(Page::None);
            });
            if(!gSavedSettings.getBOOL("RPOrbitShowRail"))add("Orbit menu",[this]{show(gSavedSettings.getBOOL("RPOrbitClassicMenus")?Page::Classic:Page::Menu);});
            break;
        case Page::Availability:
            mTitle="Availability";
            add("Available",[this]{gAgent.clearAFK();gAgent.setDoNotDisturb(false);mCreating=false;show(Page::None);});
            add("Away",[this]{gAgent.setDoNotDisturb(false);gAgent.setAFK();mCreating=false;show(Page::None);});
            add("Creating",[this]{gAgent.clearAFK();gAgent.setDoNotDisturb(false);mCreating=true;show(Page::None);});
            add("Do Not Disturb",[this]{gAgent.clearAFK();gAgent.setDoNotDisturb(true);mCreating=false;show(Page::None);});
            add("Back to profile",[this]{show(Page::Profile);});
            break;
        case Page::Places:
        {
            mTitle="Find a place";
            std::string query=mInput->getText();
            LLStringUtil::trim(query);
            const std::string needle=lowercase(query);
            auto* history=LLTeleportHistory::getInstance();
            const auto& items=history->getItems();
            const S32 current=history->getCurrentItemIndex();
            if(!query.empty())
            {
                add("Go to \xE2\x80\x9C"+query+"\xE2\x80\x9D",[this,query]{
                    show(Page::None);
                    if(!LLAeloGoTo::open(query))LLNavigationBar::getInstance()->submitOrbitLocation(query);
                });
            }
            // Your landmarks and favourites whose names match.
            {
                LLInventoryModel::cat_array_t folders;LLInventoryModel::item_array_t found;
                const auto root=gInventory.findCategoryUUIDForType(LLFolderType::FT_LANDMARK);
                const auto favorites=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
                for(const auto& folder:{favorites,root})
                    if(folder.notNull())gInventory.collectDescendents(folder,folders,found,LLInventoryModel::EXCLUDE_TRASH);
                S32 shown=0;std::set<LLUUID> seen;
                for(const auto& item:found)
                {
                    if(!item||item->getType()!=LLAssetType::AT_LANDMARK||!seen.insert(item->getUUID()).second)continue;
                    if(!needle.empty()&&lowercase(item->getName()).find(needle)==std::string::npos)continue;
                    const LLUUID asset=item->getAssetUUID();
                    add(item->getName(),[this,asset]{show(Page::None);gAgent.teleportViaLandmark(asset);});
                    if(++shown>=(query.empty()?3:5))break;
                }
            }
            // Places you've been, newest first.
            {
                S32 shown=0;
                for(S32 i=S32(items.size())-1;i>=0&&shown<(query.empty()?4:3);--i)
                {
                    if(i==current)continue;
                    const std::string title=items[size_t(i)].getTitle();
                    if(title.empty()||(!needle.empty()&&lowercase(title).find(needle)==std::string::npos))continue;
                    add("Recent: "+title,[this,i]{show(Page::None);LLTeleportHistory::getInstance()->goToItem(i);});
                    ++shown;
                }
            }
            if(!query.empty())
                add("Search all places for \xE2\x80\x9C"+query+"\xE2\x80\x9D",[this,query]{
                    show(Page::None);
                    LLFloaterReg::showInstance("search",LLSD().with("category","places").with("query",query),true);
                });
            if(!query.empty())
                add("Find objects named \xE2\x80\x9C"+query+"\xE2\x80\x9D around you",[this,query]{
                    show(Page::None);
                    LLFloaterReg::showInstance("aelo_area_search",LLSD(query),true);
                });
            floater("World map","world_map");
            floater("Places and landmarks","places");
            floater("Area search","aelo_area_search");
            break;
        }
        case Page::Location:
            mTitle="Location";
            add("Go",[this]{submit();});
            add("Copy location link",[this]{show(Page::None);LLAeloGoTo::copyHere();});
            floater("Region info","region_info");
            floater("World map","world_map");
            break;
        case Page::Wallet:
            mTitle="Wallet";
            add("Buy L$",[this]{show(Page::None);LLBuyCurrencyHTML::openCurrencyFloater();});
            add(gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?"Show balance":"Hide my balance",[this]{
                gSavedSettings.setBOOL("ObscureBalanceInStatusBar",!gSavedSettings.getBOOL("ObscureBalanceInStatusBar"));
                mBalanceDelta=0;mDeltaLabel.clear();rebuild();
            });
            break;
        case Page::Time:
            mTitle="World time";
            floater("Environment","aurexa_environment");
            if (mMeridian) meridianTimeRows(row);
            break;
        case Page::Performance:
            mTitle="Performance";
            floater("Statistics","stats");
            add(gSavedSettings.getBOOL("RPOrbitAdaptToSky") ? "Adapt HUD to night lighting · On" : "Adapt HUD to night lighting · Off",
                [this] {
                    gSavedSettings.setBOOL("RPOrbitAdaptToSky", !gSavedSettings.getBOOL("RPOrbitAdaptToSky"));
                    rebuild();
                });
            add(gSavedSettings.getBOOL("RPOrbitAdaptiveEffects") ? "Adaptive HUD effects · On" : "Adaptive HUD effects · Off",
                [this] {
                    gSavedSettings.setBOOL("RPOrbitAdaptiveEffects", !gSavedSettings.getBOOL("RPOrbitAdaptiveEffects"));
                    rebuild();
                });
            break;
        case Page::Notifications:
            if (haloLayout() && mBar) { mTitle = std::string(); break; } // Halo draws cards
            mTitle="Notifications";
            mGoToClipboardRevision = LLAeloGoTo::clipboardRevision();
            if (const auto suggestion = LLAeloGoTo::clipboardLabel(); !suggestion.empty())
            {
                add(suggestion, [this]{show(Page::None); LLAeloGoTo::useClipboard(true);});
                add("Dismiss copied location", [this]{LLAeloGoTo::useClipboard(false); rebuild();});
            }
            if (RPTopBar::notificationCenter())
            {
                for (S32 i = 0; i < S32(noticeNames.size()); ++i)
                    add(mNoticeLines[i].empty() ? noticeNames[i] : mNoticeLines[i], [this,i]{mNoticeGroup=i;show(Page::NoticeGroup);});
                add("Notification options", [this]{show(Page::NoticeOptions);});
                floater("Open notification history","notification_well_window");
            }
            else
            {
                for(S32 i=0;i<S32(noticeNames.size())-1;++i)
                    add(mNoticeLines[i],[this,i]{mNoticeGroup=i;show(Page::NoticeGroup);});
                add(gAgent.isDoNotDisturb()?"Turn off Do Not Disturb":"Turn on Do Not Disturb",[this]{
                    gAgent.setDoNotDisturb(!gAgent.isDoNotDisturb());rebuild();
                });
                floater("Open notification history","notification_well_window");
            }
            break;
        case Page::NoticeOptions:
            mTitle = "Notification options";
            {
                constexpr std::array<const char*,3> choices{"Quiet","Normal","Lively"};
                const U32 attention=llmin(2U,gSavedSettings.getU32("AeloNoticeAttention"));
                add(std::string("Attention · ")+choices[attention], [this,attention] {
                    gSavedSettings.setU32("AeloNoticeAttention",(attention+1)%3);
                    rebuild();
                });
                const U32 seconds=gSavedSettings.getU32("AeloNoticePulseSeconds");
                add("Pulse for "+std::to_string(seconds)+" seconds",[this,seconds] {
                    gSavedSettings.setU32("AeloNoticePulseSeconds",seconds>=20 ? 5U : seconds+5U);
                    rebuild();
                });
            }
            add(gSavedSettings.getBOOL("AeloPictureNotices") ? "Picture notifications · On" : "Picture notifications · Off", [this]{
                gSavedSettings.setBOOL("AeloPictureNotices", !gSavedSettings.getBOOL("AeloPictureNotices"));
                mNoticesDirty=true;mNoticeLayoutDirty=true;rebuild();
            });
            add("Mark notifications as read", [this]{markNoticesRead();show(Page::Notifications);});
            add(snoozed() ? "Resume popups" : "Snooze popups for 5 minutes", [this] {
                mSnoozedUntil = snoozed() ? 0. : F64(LLFrameTimer::getElapsedSeconds()) + 300.;
                rebuild();
            });
            add(gAgent.isDoNotDisturb() ? "Do Not Disturb · On" : "Do Not Disturb · Off", [this]{
                gAgent.setDoNotDisturb(!gAgent.isDoNotDisturb());rebuild();
            });
            add("Visible popups · " + std::to_string(gSavedSettings.getU32("RPOrbitToastLimit")), [this]{
                const U32 current = gSavedSettings.getU32("RPOrbitToastLimit");
                gSavedSettings.setU32("RPOrbitToastLimit", current >= 6 ? 1U : current + 1U);
                rebuild();
            });
            add("Expanded pictures · " + std::to_string(gSavedSettings.getS32("AeloPictureNoticeLimit")), [this]{
                const S32 current = gSavedSettings.getS32("AeloPictureNoticeLimit");
                gSavedSettings.setS32("AeloPictureNoticeLimit", current >= 6 ? 1 : current + 1);
                mNoticeLayoutDirty = true;
                rebuild();
            });
            {
                constexpr const char* labels[]{"Subtle", "Normal", "Playful"};
                const U32 intensity = llmin(gSavedSettings.getU32("RPOrbitClickIntensity"), 2U);
                add(std::string("Click feedback · ") + labels[intensity], [this, intensity] {
                    gSavedSettings.setU32("RPOrbitClickIntensity", (intensity + 1U) % 3U);
                    rebuild();
                });
            }
            add("Back to notifications", [this]{show(Page::Notifications);});
            break;
        case Page::NoticeGroup:
            mTitle=noticeNames[mNoticeGroup];
            if (RPTopBar::notificationCenter())
                add(std::string("Delivery · ") + noticeModeLabel(mNoticeGroup), [this]{
                    cycleNoticeMode(mNoticeGroup);
                    mNoticesDirty = true;
                    mNextSnapshot = 0.;
                    rebuild();
                });
            if (pictureNotices() && mNoticeGroup < 2)
            {
                const auto& message = mMessageNotices[mNoticeGroup];
                const LLUUID source = mNoticeGroup == 0 ? message.sender : message.session;
                if (message.avatar == gAgentID && source.notNull() && !LLMuteList::getInstance()->isMuted(source))
                {
                    constexpr std::array<const char*,3> choices{"Use category setting", "Mute pictures", "Always show pictures"};
                    const S32 mode = noticeSourceOverride(source);
                    add(message.name.value + " · " + choices[mode], [this,source,mode] {
                        auto options = gSavedPerAccountSettings.getLLSD("AeloPictureNoticeSources");
                        if (mode == 2) options.erase(source.asString());
                        else options[source.asString()] = mode + 1;
                        gSavedPerAccountSettings.setLLSD("AeloPictureNoticeSources", options);
                        mNoticeLayoutDirty = true;
                        rebuild();
                    });
                }
            }
            if (mNoticeGroup == 8)
            {
                const auto& money = AeloWallet::entries();
                for (size_t i = 0; i < llmin(money.size(), size_t(5)); ++i)
                    add((money[i].failed ? std::string("Not sent") : AeloWallet::amount(money[i].amount)) + " \xC2\xB7 " + AeloWallet::title(money[i]),
                        [this, entry = money[i]] { show(Page::None); AeloWallet::open(entry); });
            }
            else for (const auto& item : mNoticeItems[mNoticeGroup])
                add(item.label, [this, id = item.id] { openNotice(id); });
            if(mNoticeGroup==0)floater("Open IMs","im_container");
            floater("Open conversations","conversation");
            floater("Open notification history","notification_well_window");
            add("Back to notifications",[this]{show(Page::Notifications);});
            break;
        case Page::Gauges:
            mTitle="Status";
            add("Wallet",[this]{show(Page::Wallet);});
            add("World time",[this]{show(Page::Time);});
            add("Performance",[this]{show(Page::Performance);});
            add("Notifications",[this]{show(Page::Notifications);});
            if (mIllustratedHeader.theme || mOrbitThemeBar || mSidekick)
            {
                add(gSavedSettings.getBOOL("MuteAudio")?"Unmute audio":"Mute audio",
                    [this]{mAudioMute->onCommit();rebuild();});
                floater("Volume mixer","aelo_volume_mixer");
                add("Renderer settings",[this]{show(Page::None);AeloRenderer::openSettings();});
                add("Location and travel",[this]{show(Page::Location);});
            }
            if (mSidekick)
            {
                if (!AurexaRLV::blocked("showminimap") && !AurexaRLV::blocked("showloc"))
                    floater("Mini-map","mini_map");
                add("Viewer menu",[this]{show(Page::Menu);});
            }
            break;
        case Page::Settings:
        {
            mTitle="Orbit settings";
            add("Classic layout",[this]{show(Page::None);gSavedSettings.setBOOL("RPTopBarEnabled",false);});
            add("Wheel hold key · "+gSavedSettings.getString("RPOrbitWheelKey"),[this]{mKeyCapture=true;rebuild();});
            if(mKeyCapture)mTitle="Press a function key (F2–F12)";
            add("Style · "+gSavedSettings.getString("RPOrbitStyle"),[this]{
                const auto style=gSavedSettings.getString("RPOrbitStyle");
                gSavedSettings.setString("RPOrbitStyle",style=="Auto"?"Arcane":style=="Arcane"?"Holo":style=="Holo"?"Soft Orb":"Auto");
                rebuild();
            });
            const auto toggle = [&](const char* name,const char* setting) {
                add(std::string(name)+(gSavedSettings.getBOOL(setting)?" · On":" · Off"),[this,setting]{
                    gSavedSettings.setBOOL(setting,!gSavedSettings.getBOOL(setting));rebuild();
                });
            };
            toggle("Arrival title","RPOrbitArrival");
            toggle("Nearby friend pins","RPOrbitFriends");
            toggle("Confirm Fast Travel","RPOrbitConfirmTravel");
            toggle("Focus when idle","RPOrbitIdle");
            toggle("Reduced motion","AurexaReducedMotion");
            toggle("Classic menus","RPOrbitClassicMenus");
            toggle("Orbit sounds","RPOrbitSounds");
            toggle("Left rail","RPOrbitShowRail");
            break;
        }
        case Page::Tools:
            mTitle = "All tools";
            toolRows(row);
            break;
        case Page::Favorites:
            mTitle="Fast Travel";
            for(S32 i=0;i<llmin(S32(mFavorites.size()),SLOT_COUNT);++i)
                add(mFavorites[i]->getName(),[this,i]{pick(i);});
            floater("All bookmarks","places");
            break;
        case Page::Confirm:
            mTitle="Confirm teleport";
            add("Teleport",[this]{teleport(mPending);});
            add("Cancel",[this]{show(mConfirmReturn);});
            break;
        case Page::EditSlot:
            mTitle="Edit Fast Travel slot";
            add("Save display name",[this]{submit();});
            add("Cycle marker",[this]{
                if(mSlot>=0 && mSlot<S32(mFavorites.size()))
                {
                    LLSD colors=gSavedPerAccountSettings.getLLSD("RPOrbitTravelColors");
                    const auto id=mFavorites[mSlot]->getUUID().asString();
                    colors[id]=(colors[id].asInteger()+1)%4;
                    gSavedPerAccountSettings.setLLSD("RPOrbitTravelColors",colors);
                    mSlotColors[mSlot]=colors[id].asInteger();
                }
            });
            add("Back to travel",[this]{show(Page::Travel);});
            break;
        case Page::Wheel:
            mTitle=categories[mWedge];
            if (!mInput->getText().empty()) menuRows(row,{});
            else if(mWedge==3 && (LLAeloGoTo::enabled() || LLAeloLandEstate::available()))
            {
                if (LLAeloGoTo::enabled()) floater("Go to", "aelo_go_to");
                if (LLAeloLandEstate::available()) floater("Land & Estate", "aelo_land_estate");
                menuRows(row, categories[mWedge]);
            }
            else if(mWedge==5)
            {
                floater("Snapshot Studio","aelo_photo_studio");
                floater("Instant Replay","aelo_replay");
                floater("Pose Studio","aurexa_pose");
            }
            else if(mWedge==6)
            {
                add("Creator Mode",[this]{show(Page::None);RPCreatorMode::toggle();});
                floater("Roleplay HUD","aurexa_rp_hud");
                if (LLFloaterAurexaRPInventory::available()) floater("Wardrobe & Vault","aurexa_rp_inventory");
                floater("Activity","rp_activity");
            }
            else if(mWedge==7)
            {
                add("Orbit settings",[this]{show(Page::Settings);});
                floater("Settings","aelo_settings");
                floater("Themes","aurexa_theme");
            }
            else
            {
                menuRows(row,categories[mWedge]);
                add("More "+std::string(categories[mWedge]),[this]{show(Page::Commands);});
            }
            break;
        default:
            break;
    }
    mLayoutDirty = true;
}

void Orbit::submit()
{
    if (mPage == Page::Tools)
    {
        if (mInput->getText() != mSearch)
        {
            mSearch = mInput->getText();
            mMenuOffset = 0;
            rebuild();
        }
        for (S32 i = 0; i < mToolResultRows; ++i)
            if (mRows[i]->getEnabled())
            {
                const auto action = mRowActions[i];
                action();
                break;
            }
    }
    else if (mPage == Page::Places)
    {
        for (S32 i = 0; i < ROW_COUNT; ++i)
            if (mRowActions[i] && mRows[i]->getEnabled()) { const auto action = mRowActions[i]; action(); break; }
    }
    else if (mPage == Page::Location)
    {
        std::string location=mInput->getText();
        LLStringUtil::trim(location);
        if(location.empty())return;
        show(Page::None);
        if (!LLAeloGoTo::open(location)) LLNavigationBar::getInstance()->submitOrbitLocation(location);
    }
    else if(mPage==Page::EditSlot && mSlot>=0 && mSlot<S32(mFavorites.size()))
    {
        rememberSlot(mFavorites[mSlot]->getUUID().asString(),mInput->getText());
        show(Page::Travel);
    }
}

void Orbit::rememberSlot(const std::string& id, const LLSD& value)
{
    LLSD names=gSavedPerAccountSettings.getLLSD("RPOrbitTravelNames");
    if (value.asString().empty()) names.erase(id);
    else names[id]=value;
    gSavedPerAccountSettings.setLLSD("RPOrbitTravelNames",names);
}

void Orbit::favorites()
{
    mFavorites.clear();
    const auto folder=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
    if (folder.isNull()) return;
    LLInventoryModel::cat_array_t categories;
    gInventory.collectDescendents(folder,categories,mFavorites,LLInventoryModel::EXCLUDE_TRASH);
    mFavorites.erase(std::remove_if(mFavorites.begin(),mFavorites.end(),[](const auto& item){
        return item->getType()!=LLAssetType::AT_LANDMARK;
    }),mFavorites.end());
    auto& order=LLFavoritesOrderStorage::instance();
    const LLSD orbitOrder=gSavedPerAccountSettings.getLLSD("RPOrbitTravelOrder");
    auto localIndex=[&](const LLUUID& id){
        for(S32 i=0;i<llmin(orbitOrder.size(),SLOT_COUNT);++i)
            if(orbitOrder[i].asUUID()==id)return i;
        return SLOT_COUNT;
    };
    auto index=[&](const auto& item){
        const S32 value=order.getSortIndex(item->getUUID());
        return value<0?S32_MAX:value;
    };
    std::stable_sort(mFavorites.begin(),mFavorites.end(),[&](const auto& a,const auto& b){
        const S32 ia=localIndex(a->getUUID()),ib=localIndex(b->getUUID());
        return ia!=ib?ia<ib:index(a)<index(b);
    });
    const LLSD names=gSavedPerAccountSettings.getLLSD("RPOrbitTravelNames");
    const LLSD colors=gSavedPerAccountSettings.getLLSD("RPOrbitTravelColors");
    for(S32 i=0;i<SLOT_COUNT;++i)
    {
        mSlotColors[i]=0;
        if(i>=S32(mFavorites.size())) {mTravel[i]->setToolTip(std::string("Empty travel slot"));continue;}
        const auto id=mFavorites[i]->getUUID().asString();
        mSlotColors[i]=llclamp(colors[id].asInteger(),0,3);
        const auto& asset=mFavorites[i]->getAssetUUID();
        std::string tip=names.has(id)?names[id].asString():mFavorites[i]->getName();
        LLVector3d global;
        if(auto* landmark=gLandmarkList.getAsset(asset);landmark&&landmark->getGlobalPos(global))
            if(const auto* region=LLWorld::getInstance()->getRegionFromPosGlobal(global))
                tip+=" · "+region->getName()+" · "+LLViewerRegion::accessToString(region->getSimAccess());
        mTravel[i]->setToolTip(tip);
    }
}

// Back and forward are live only when there's somewhere to go; their
// tooltips name the place.
void Orbit::refreshPlaceArrows()
{
    if (!mPlaceBack) return;
    auto* history = LLTeleportHistory::getInstance();
    const auto& items = history->getItems();
    const S32 current = history->getCurrentItemIndex();
    const bool back = current > 0 && current - 1 < S32(items.size());
    const bool forward = current >= 0 && current + 1 < S32(items.size());
    mPlaceBack->setEnabled(back);
    mPlaceForward->setEnabled(forward);
    const std::string backTip = back ? "Back to " + items[size_t(current - 1)].getTitle() : std::string("Back · no earlier place yet");
    const std::string forwardTip = forward ? "Forward to " + items[size_t(current + 1)].getTitle() : std::string("Forward · no later place");
    if (mPlaceBack->getToolTip() != backTip) mPlaceBack->setToolTip(backTip);
    if (mPlaceForward->getToolTip() != forwardTip) mPlaceForward->setToolTip(forwardTip);
}

// Is there a favorite landmark in the parcel you're standing in?
void Orbit::refreshFavoriteHere()
{
    if (!mFavoriteHere) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    mFavoritesHere.clear();
    const auto folder = gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
    if (folder.notNull() && gAgent.getRegion())
    {
        LLInventoryModel::cat_array_t categories;
        LLInventoryModel::item_array_t items;
        gInventory.collectDescendents(folder, categories, items, LLInventoryModel::EXCLUDE_TRASH);
        auto* parcels = LLViewerParcelMgr::getInstance();
        for (const auto& item : items)
        {
            if (!item || item->getType() != LLAssetType::AT_LANDMARK) continue;
            LLVector3d global;
            if (auto* landmark = gLandmarkList.getAsset(item->getAssetUUID()); landmark && landmark->getGlobalPos(global) &&
                LLWorld::getInstance()->getRegionFromPosGlobal(global) == gAgent.getRegion() && parcels->inAgentParcel(global))
                mFavoritesHere.push_back(item);
        }
    }
    // Right after a click, trust the click until the inventory catches up.
    if (now >= mFavoriteHold) mFavorited = !mFavoritesHere.empty();
    else if (mFavorited == !mFavoritesHere.empty()) mFavoriteHold = 0.;
    const std::string tip = mFavorited ? "Favorited \xC2\xB7 click to remove from your favorites" : "Favorite this place";
    if (mFavoriteHere->getToolTip() != tip) mFavoriteHere->setToolTip(tip);
}

void Orbit::toggleFavoriteHere()
{
    if (mMeridian && AurexaRLV::blocked("showloc")) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < mFavoriteHold) return; // still saving the last click
    if (mFavorited)
    {
        // Into the trash, so it can be brought back from there.
        for (const auto& item : mFavoritesHere) gInventory.removeItem(item->getUUID());
        mFavorited = false;
    }
    else
    {
        const auto folder = gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
        if (folder.isNull() || !gAgent.getRegion()) return;
        const std::string name = mParcel.empty() ? mRegion : mParcel;
        LLLandmarkActions::createLandmarkHere(name, mRegion, folder);
        mFavorited = true;
    }
    mFavoriteChanged = now;
    mFavoriteHold = now + 8.;
    mNextFavorites = 0.;
    mNextFavoriteCheck = now + .5;
    dirtyRect();
}

void Orbit::pick(S32 slot)
{
    if (slot < 0 || slot >= S32(mFavorites.size()) || slot >= SLOT_COUNT) return;
    mPending=mFavorites[slot]->getUUID();
    if (!gSavedSettings.getBOOL("RPOrbitConfirmTravel")) { teleport(mPending);return; }
    mConfirmReturn=mPage==Page::Favorites?Page::Favorites:Page::Travel;
    show(Page::Confirm);
}

void Orbit::teleport(const LLUUID& id)
{
    show(Page::None);
    if (const auto* item=gInventory.getItem(id);item && item->getType()==LLAssetType::AT_LANDMARK)
        LLInvFVBridgeAction::doAction(id,&gInventory);
}

void Orbit::activateWedge(S32 wedge)
{
    mWedge=llclamp(wedge,0,RAIL_COUNT-1);
    mWheelAction=0;
    rebuild();
    layout();
}

void Orbit::bindKey()
{
    mKeyCapture=false;
    rebuild();
}

#include "llaeloisolinehud.inc"
#include "llaelomeridianscene.inc"
#include "llaeloplacesigns.inc"
#include "llaelomeridianhud.inc"
#include "llaelomeridianwatch.inc"
#include "llaelomeridianwings.inc"
#include "llaeloorbitliving.inc"
#include "llaelosidekickhud.inc"
#include "llaelotracehud.inc"
bool Orbit::runSignatureCommand(const std::string& name,bool stop)
{
    if(!stop && (!toolAvailable(name) || !toolEnabled(name,this)))return false;
    runCommand(name,stop);
    return true;
}

#include "llaelorifthud.inc"
#include "llaeloworldhud.inc"
#include "llaelotoolseats.inc"
#include "llaelotoolstrip.inc"

// The scene gets to choose the socket and paint its surroundings. Orbit owns
// one launcher button and one set of searchable, permission-checked tool rows.
bool Orbit::launcherChild(const LLView* view) const
{
    return view==mOverflow || (mPage==Page::Tools && (view==mInput || view==mClose ||
        std::find(mRows.begin(),mRows.end(),view)!=mRows.end()));
}

void Orbit::syncSignatureTools(const LLCoordGL& mouse)
{
    mMouse=mouse;
    const auto box=mTraceActive?mTrace->allToolsBox():mRiftActive?mRift->allToolsBox():
        mWildCardActive?mWildCard->allToolsBox():mWorld->allToolsBox();
    const bool available=!box.isEmpty();
    place(mOverflow,box,available && mPage==Page::None);
    if(mPage!=Page::Tools)return;
    // A photo session or a scene-specific sheet takes precedence.
    if(!available){show(Page::None);return;}
    if(mInput->getText()!=mSearch)
    {
        mSearch=mInput->getText();
        mMenuOffset=0;
        rebuild();
    }
    if(mLayoutDirty)layoutSignatureTools();
}

void Orbit::layoutSignatureTools()
{
    mLayoutDirty=false;
    if(mPage!=Page::Tools)
    {
        mInput->setVisible(false);
        mClose->setVisible(false);
        for(auto* row:mRows)row->setVisible(false);
        return;
    }
    mOverflow->setVisible(false);
    const S32 width=getRect().getWidth(),height=getRect().getHeight();
    const S32 pitch=llclamp((height-114)/ROW_COUNT,18,38);
    const S32 span=llclamp(width-32,160,410);
    S32 count=0;
    while(count<ROW_COUNT && mRowActions[count])++count;
    // Keep the query fixed while filtering, even for an empty result.
    S32 top=(height+98+ROW_COUNT*pitch)/2;
    S32 left=(width-span)/2;
    if(mWorld)
    {
        // A directory opens at the instrument. Keep its search line in one
        // place through filtering, pagination and back navigation.
        const auto key=mWorld->allToolsBox();
        const S32 room=height-98-ROW_COUNT*pitch;
        if(!key.isEmpty() && room>=16 && width>=span+24)
        {
            left=key.getCenterX()<width/2?12:width-span-12;
            if(mWorldId=="typeset")
            {
                if(key.mLeft>=span+20)left=key.mLeft-span-8;
                top=llclamp(key.getCenterY()+190,height-room+8,height-8);
            }
            else if(key.mBottom>=height-room+14)
                top=key.mBottom-6;
            else top=height-8;
        }
        // A theme with a frame of its own says where it hangs.
        const LLRect own=mWorld->directoryPlace(span,98+ROW_COUNT*pitch);
        if(!own.isEmpty()){left=own.mLeft;top=own.mTop;}
    }
    const S32 right=left+span;
    mDrawer=LLRect(left,top,right,top-98-count*pitch);
    place(mClose,centered(right-24,top-23,32,32),true);
    mInput->setShape(LLRect(left+14,top-44,right-14,top-78));
    mInput->setTextPadding(12,0);
    const auto text=LLUIColorTable::instance().getColor("AurexaText");
    mInput->setFgColor(text);
    mInput->setCursorColor(text);
    mInput->setVisible(true);
    for(S32 i=0;i<ROW_COUNT;++i)
    {
        const S32 y=top-86-i*pitch;
        auto* row=mRows[i];
        row->setHAlign(LLFontGL::LEFT);
        row->setLeftHPad(42);
        place(row,LLRect(left+10,y,right-10,y-pitch+1),i<count);
    }
}

void Orbit::drawSignatureTools()
{
    using Icon=AeloIcons::Icon;
    const auto hot=[&](LLButton* button){
        return button->hasFocus() || (button->getRect().pointInRect(mMouse.mX,mMouse.mY) &&
            !pointerCoveredAt(mMouse.mX,mMouse.mY));
    };
    if(mPage!=Page::Tools)
    {
        LLPanel::draw();
        if(!mOverflow->getVisible())return;
        const auto& box=mOverflow->getRect();
        const bool over=hot(mOverflow),down=mOverflow->hasMouseCapture();
        const S32 x=box.getCenterX(),y=box.getCenterY(),d=down?16:19;
        if(mTraceActive)
        {
            const bool full=box.getWidth()>60;
            gl_rect_2d(box,over?TraceCity::rule:TraceCity::tab);
            AeloRPDraw::icon(Icon::Apps,centered(full?box.mLeft+17:x,y,d,d),TraceCity::fieldInk);
            if(full)TraceCity::mono("All tools",box.mLeft+32,y,box.getWidth()-34,TraceCity::ink);
        }
        else if(mRiftActive)
        {
            const auto ice=AeloAppearance::rgb(0x94e9ff);
            Rift::haze(F32(x),F32(y),31.f,26.f,AeloAppearance::rgb(0x0a081e));
            Rift::haze(F32(x),F32(y),19.f,19.f,ice%(over?.48f:.16f));
            AeloRPDraw::icon(Icon::Apps,centered(x,y,d,d),over?ice:LLColor4::white);
        }
        else if(mWildCardActive)
        {
            const S32 size=box.getWidth()-2;
            AurexaProfileDraw::ellipse(centered(x,y,size,size),over?WildCard::cream:WildCard::gold);
            AurexaProfileDraw::ellipse(centered(x,y,size-2,size-2),over?WildCard::garnet:WildCard::shadow);
            AeloRPDraw::icon(Icon::Apps,centered(x,y,d,d),over?WildCard::cream:WildCard::gold);
        }
        else if(mWorld)mWorld->drawAllTools(box,over,down);
        return;
    }

    // Paint the live scene once below the sheet. It normally fills the
    // screen, so the native field and row controls must be drawn last.
    for(auto i=getChildList()->rbegin();i!=getChildList()->rend();++i)
        if(!launcherChild(*i))drawChild(*i);
    if(mWorld)
    {
        const LLRect anchor=mWorld->allToolsBox();
        if(!anchor.isEmpty())mWorld->drawAllTools(anchor,false,true);
    }
    const auto& palette=AurexaThemePalette::current();
    const auto ink=AeloAppearance::readable(palette.text,palette.surface,7.f);
    const auto accent=AeloAppearance::readable(palette.accent,palette.surface,4.5f);
    gl_rect_2d(getLocalRect(),LLColor4(0.f,0.f,0.f,.32f));
    AurexaProfileDraw::rounded(mDrawer,16.f,palette.frame,palette.frame);
    LLRect inner=mDrawer;inner.stretch(-1);
    AurexaProfileDraw::rounded(inner,15.f,palette.surface,palette.surface);
    const S32 y=mDrawer.mTop-23;
    if(mWorld)mWorld->drawDirectory(mDrawer,mTitle);
    else
    {
        AeloRPDraw::icon(Icon::Apps,centered(mDrawer.mLeft+25,y,18,18),accent);
        print(utf8str_to_wstring(mTitle),mDrawer.mLeft+44,y,ink,mDrawer.getWidth()-90,1.f,
              LLFontGL::LEFT,LLFontGL::getFontSansSerifBold());
    }
    if(hot(mClose))AurexaProfileDraw::ellipse(mClose->getRect(),ink%.12f);
    drawChild(mClose);
    drawChild(mInput);
    for(auto* row:mRows)
    {
        if(!row->getVisible())continue;
        const auto& r=row->getRect();
        const bool active=row->getEnabled() && hot(row);
        if(active)AurexaProfileDraw::rounded(r,8.f,ink%.10f,ink%.10f);
        AeloRPDraw::icon(rowIcon(row->getLabelSelected()),centered(r.mLeft+21,r.getCenterY(),16,16),
            row->getEnabled()?(active?accent:ink):ink%.45f);
        drawChild(row);
    }
}

bool Orbit::signatureHome()
{
    if (mRiftActive) mRift->shift();
    else if (mWildCardActive) mWildCard->settings();
    else if (mWorld) mWorld->settings();
    else return false;
    return true;
}

void Orbit::layout()
{
    if (signatureHUD())
    {
        layoutSignatureTools();
        return;
    }
    // Turning the top bar on or off in Dock & Layout takes effect at once.
    static LLCachedControl<bool> barSetting(gSavedSettings, "AeloTopBar", true);
    if (barSetting() != mBarSetting)
    {
        mBarSetting = barSetting();
        mLayoutDirty = true;
    }
    // Switching between Halo and Orbit re-lays the HUD at once too.
    if (haloLayout() != mHaloSeen)
    {
        mHaloSeen = haloLayout();
        mLayoutDirty = true;
    }
    const bool isoline=!AeloHudPack::active() && AeloNativePremium::isIsoline(AurexaGlass::premiumStyle());
    const bool meridian=!AeloHudPack::active() && AeloNativePremium::isMeridian(AurexaGlass::premiumStyle());
    const bool sidekick = !AeloHudPack::active() && AeloNativePremium::isSidekick(AurexaGlass::premiumStyle());
    if (sidekick != mSidekick)
    {
        if (mBotProjected && !sidekick) LLFloaterReg::hideInstance("aelo_sidekick");
        mSidekick = sidekick;
        mBotProjected = false;
        if (mBotHeld && gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        place(mBuddy, LLRect(), false);
        for (auto* satellite : mSatellites) place(satellite, LLRect(), false);
        place(mBotSpeech, LLRect(), false);
        mBotSayUntil = 0.;
        mBotFlight = {};
        mBotPlaced = false;
        mBotNews = {};
        mBotSince = LLFrameTimer::getElapsedSeconds();
        mBotRevealFrom = mBotOpen ? 1.f : 0.f;
        mBotFrame = 0.;
        mBotTapUntil = 0.;
        mBotPet = {};
        mBotWindow = {};
        mBotLaunchAt = -10.;
        mSatelliteHover.fill(0.f);
        AeloSidekickArt::Flight::companion().settle("idle",false);
        mNextSnapshot = 0.;
        mBarSearch->setToolTip(std::string(mSidekick ?
            "Search · Right-click for all tools" : "Search commands, places and tools"));
        mGauges[4]->setToolTip(std::string(mSidekick ? "Wallet, status, audio and renderer" : "Status gauges"));
        if (mPage == Page::Gauges || mPage == Page::Profile || mPage == Page::Menu ||
            mPage == Page::Classic || mPage == Page::Search) rebuild();
        mLayoutDirty = true;
    }
    if (mSidekick)
    {
        auto* home = LLFloaterReg::findInstance("aelo_sidekick");
        const bool projected = home && home->isShown();
        if (projected != mBotProjected)
        {
            mBotProjected = projected;
            if (projected)
            {
                mBotWindow = {};
                mBotLaunchAt = LLFrameTimer::getElapsedSeconds();
            }
            if (projected && !mBotOpen) toggleSidekick();
            mLayoutDirty = true;
        }
        if (projected && home->getKey().isString())
        {
            const auto section = home->getKey().asString();
            for (S32 i = 0; i<S32(SidekickHUD::sections.size()); ++i)
                if (section==SidekickHUD::sections[i].id) mBotPage=i;
        }
        static LLCachedControl<F32> zoom(gSavedSettings, "AeloSidekickSize", 1.f);
        static LLCachedControl<F32> x(gSavedSettings, "AeloSidekickX", -1.f);
        static LLCachedControl<F32> y(gSavedSettings, "AeloSidekickY", -1.f);
        if (mBotScale != zoom() || (!mBotHeld && (mBotX != x() || mBotY != y())))
        {
            mBotScale = zoom();
            if (!mBotHeld) { mBotX = x(); mBotY = y(); }
            mLayoutDirty = true;
        }
        sidekickNews(LLFrameTimer::getElapsedSeconds());
    }
    if (meridian != mMeridian)
    {
        mMeridian = meridian;
        if (mPage==Page::Time) rebuild();
        mLayoutDirty = true;
    }
    if (isoline!=mIsolineSeen)
    {
        mIsolineSeen=isoline;
        mLayoutDirty=true;
    }
    const bool roleplayNow=AurexaRP::active() && !AurexaRP::creatorPaused();
    if (roleplayNow!=mRoleplaySeen)
    {
        mRoleplaySeen=roleplayNow;
        mLayoutDirty=true;
    }
    static LLCachedControl<S32> headerScale(gSavedSettings, "AeloHaloHeaderScale", 100);
    static LLCachedControl<S32> leftRailScale(gSavedSettings, "AeloLeftRailScale", 100);
    const S32 railPercent = llclamp(leftRailScale(), 65, 130);
    if (railPercent != mLeftRailScalePercent)
    {
        mLeftRailScalePercent = railPercent;
        mLayoutDirty = true;
    }
    const S32 percent = llclamp(headerScale(), 65, 130);
    if (percent != mIllustratedHeader.scalePercent)
    {
        mIllustratedHeader.scalePercent = percent;
        if (mHaloSeen) mLayoutDirty = true;
    }
    static LLCachedControl<S32> actionScale(gSavedSettings, "AeloActionBarScale", 100);
    const S32 actionPercent = llclamp(actionScale(), 65, 130);
    if (actionPercent != mActionScalePercent)
    {
        mActionScalePercent = actionPercent;
        mLayoutDirty = true;
    }
    static LLCachedControl<bool> dockLabels(gSavedSettings, "AeloDockLabels", true);
    static LLCachedControl<bool> dockAutoFit(gSavedSettings, "AeloDockAutoFit", true);
    if(dockLabels()!=mDockLabelsSeen || dockAutoFit()!=mDockAutoFitSeen)
    {
        mDockLabelsSeen=dockLabels();
        mDockAutoFitSeen=dockAutoFit();
        mLayoutDirty=true;
    }
    if(!mLayoutDirty) return;
    LL_PROFILE_ZONE_NAMED("Orbit HUD layout");
    if (mHudDebug) ++mLayoutPasses;
    mLayoutDirty=false;
    mNoticeLayoutDirty=true;
    const S32 width=getRect().getWidth(), height=getRect().getHeight();
    if(width<1 || height<1)return;
    mIsolineHome->setVisible(false);
    mIsolineFinish->setVisible(false);
    mIsolineWhite->setVisible(false);
    mIsolineDark->setVisible(false);
    mMeridianHome->setVisible(false);
    for (auto* key : mMeridianKeys) key->setVisible(false);
    const auto hideDial=[&] {
        if (mDialHeld && gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        if (mMeridianDial->hasFocus()) mMeridianDial->setFocus(false);
        mMeridianDial->setVisible(false);
    };
    // The sky chart and the action arcs are independent. Disabling the
    // chart leaves the watch usable, including on a compact screen.
    mWings = meridian && haloLayout();
    mFirmament = mWings && barSetting() && width>=840 && height>=460;
    mRidge = isoline && haloLayout() && barSetting() && width >= 880 && height >= 480;
    if (!isoline) mRidgeStyle.clear(); // the next visit draws its line from the start
    if (mHaloCalm && !mHaloPeek)
    {
        hideDial();
        if (mBotProjected) LLFloaterReg::hideInstance("aelo_sidekick");
        if (mBotHeld && gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        if (mRidge) planRidge();
        if (mRidge || mWings) AeloNearbyRibbon::setCalm(!mLiving.tucked);
        if (mWings || mSidekick)
        {
            mHaloToastHits.clear();
            mHaloMap = mHaloUpdatePill = LLRect();
            mSkyMarks.clear();
            mSkySurveyAt = 0.;
            if (!mWings) AeloNearbyRibbon::setCalm(true);
        }
        // Calm: everything tucks away; the small pill at the top, an edge of
        // the screen or Ctrl+Alt+C brings it back.
        for (auto* child : *getChildList()) child->setVisible(false);
        return;
    }
    const auto geometry=RPTopBarPolicy::layout(width,height,mIdle);
    const bool compact=geometry.compact, tiny=geometry.tiny;
    S32 gaugeLeft = width;
    S32 haloMenuGap = 10;
    if (mSidekick)
    {
        hideDial();
        layoutSidekick();
    }
    else
    {
    const auto* pack = AeloHudPack::active();
    std::array<S32, TOOL_SLOTS> actionSizes{};
    const S32 actionCount = llmin(S32(mDockNames[2].size()), TOOL_SLOTS);
    const auto actionPixels = [&](S32 pixels) { return RPHudLayout::scaledSize(pixels, mActionScalePercent); };
    const auto actionKeySize = [&](const std::string& name) {
        return llmax(24, actionPixels(savedButtonSize(mIndividualSizes, name, mDockSizes[2])));
    };
    for (S32 i = 0; i < actionCount; ++i)
        actionSizes[i] = actionKeySize(mDockNames[2][i]);
    S32 overflowSize = actionKeySize("all_tools");
    const bool nativeArtwork=!pack&&AeloNativePremium::find(AurexaGlass::premiumStyle());
    const S32 haloArtInset = nativeArtwork && haloLayout() ? 16 : 0;
    haloMenuGap += haloArtInset;
    S32 inset = actionPixels(pack ? pack->inset : 8);
    // Free themes print each tool's name under its icon in Halo too.
    const bool showCaptions = dockLabels() && !pack && !compact && (!haloLayout() || nativeArtwork || AurexaGlass::standard());
    mCaptionBand = showCaptions ? actionPixels(nativeArtwork ? 15 : 13) : 0;
    const S32 gap = actionPixels(pack ? pack->gap : haloLayout() && !nativeArtwork ? 10 : RPHudLayout::actionGap);
    const S32 split = pack ? actionPixels(pack->split) : 0;
    auto actionWidths=actionSizes;
    S32 overflowWidth=overflowSize, leftEnd=0, rightEnd=0, frameHeight=0, keyLift=-1;
    RPHudLayout::ActionRow actions{};
    if (nativeArtwork)
    {
        const auto fitted=RPHudLayout::fitPremiumActions(width,actionSizes,actionCount,overflowSize,
            mCaptionBand,mActionScalePercent,dockAutoFit(),AeloDockBands::widestEnds(),isoline);
        actionSizes=fitted.heights;
        actionWidths=fitted.widths;
        overflowSize=fitted.overflowHeight;
        overflowWidth=fitted.overflowWidth;
        actions=fitted.row;
        leftEnd=fitted.leftEnd;
        rightEnd=fitted.rightEnd;
        frameHeight=fitted.frameHeight;
        if(AeloAtelier::find(AurexaGlass::premiumStyle()) && actions.span)
        {
            const S32 space=llmax(0,(width-actions.span-2*inset)/2);
            leftEnd=rightEnd=llmin(space,ll_round(frameHeight*1.15f));
        }
        // Each painting has its own tray thickness and end subjects. Size the
        // picture so its tray holds the keys, and seat the keys in that tray.
        if(const auto* band=AeloDockBands::find(AurexaGlass::premiumStyle()); band && actions.span)
        {
            const auto tray=AeloDockBands::fit(*band,actions.height,actions.span,width-2*actionPixels(8));
            leftEnd=tray.leftEnd;
            rightEnd=tray.rightEnd;
            frameHeight=tray.height;
            keyLift=tray.keyLift;
        }
    }
    else
    {
        actions=RPHudLayout::fitActions(width,actionSizes,actionCount,overflowSize,gap,split,inset);
        if(dockAutoFit() && actions.visible<actionCount)
        {
            S32 total=overflowSize;
            for(S32 i=0;i<actionCount;++i)total+=actionSizes[i]+gap;
            const F32 scale=RPHudLayout::shrinkToFit(width-2*inset-split,total,actionCount+1,gap,.75f);
            const S32 minKey=llmax(24,actionPixels(30));
            for(S32 i=0;i<actionCount;++i)
                actionSizes[i]=llmax(llmin(minKey,actionSizes[i]),S32(F32(actionSizes[i])*scale));
            actionWidths=actionSizes;
            actions=RPHudLayout::fitActions(width,actionSizes,actionCount,overflowSize,gap,split,inset);
        }
        if(actions.span)actions.height+=mCaptionBand;
    }
    // Meridian spends the art allowance on a central clock. Split at the
    // nearest key boundary, accounting for custom widths and All tools.
    S32 dialGap=0, dialDiameter=0, dialSplit=0;
    if (meridian && !mWings && actions.span)
    {
        S32 difference=actions.span, used=0;
        for (S32 i=0;i<actions.visible;++i)
        {
            used+=actionWidths[i]+gap;
            const S32 imbalance=actions.span+gap-2*used;
            if (std::abs(imbalance)<std::abs(difference)) { difference=imbalance; dialSplit=i+1; }
        }
        const S32 allowance=width-2*inset-actions.span;
        leftEnd=rightEnd=llmin(actionPixels(18),allowance/2);
        const S32 room=allowance-leftEnd-rightEnd;
        if (room>=60)
        {
            dialDiameter=llmin(actionPixels(106),room*10/14);
            dialGap=dialDiameter*14/10;
            actions.span+=dialGap;
            // With an odd tool count, share the spare space between the
            // shorter wing's targets. Icon and caption sizes stay fixed.
            const S32 first=difference>0?0:dialSplit;
            const S32 count=difference>0?dialSplit:actions.visible+1-dialSplit;
            S32 extra=llmin(std::abs(difference),llmin(room-dialGap,count*actionPixels(26)));
            actions.span+=extra;
            for (S32 i=0;i<count && extra>0;++i)
            {
                const S32 add=extra/(count-i);
                if (first+i==actions.visible) overflowWidth+=add;
                else actionWidths[first+i]+=add;
                extra-=add;
            }
            // The silhouette extends both above and below the pill.
            inset=llmax(inset,(dialDiameter-frameHeight+1)/2+actionPixels(7));
        }
    }
    if (!actions.span) mCaptionBand=0;
    mActionSplit = actions.visible > RPHudLayout::splitAfter ? split : 0;
    const S32 lift = pack && actions.visible >= 2 ? actionPixels(pack->arc) : 0;
    mDockVisible[2] = actions.visible;
    mManaged = RPHudLayout::arrangeRow(width, height, actions,
        railPx(compact ? 60 : 76 + ll_round(62.f * mRailReveal)), pack ? pack->align : 0, inset, lift, gap, leftEnd,frameHeight,rightEnd,keyLift);
    mPremiumActionTray=LLRect();
    if(nativeArtwork && frameHeight>0 && mManaged.actions.height()>0)
    {
        const S32 bottom=keyLift>=0?mManaged.actions.bottom-keyLift:
            (mManaged.actions.bottom+mManaged.actions.top-frameHeight)/2;
        mPremiumActionTray=LLRect(mManaged.actions.left-leftEnd,bottom+frameHeight,
            mManaged.actions.right+rightEnd,bottom);
    }
    if (mWings)
    {
        layoutMeridianWings(actionSizes,overflowSize);
        if (!mMeridianDial->getVisible()) hideDial();
    }
    const S32 railSize = llmin(mDockSizes[0], compact ? 48 : 64);
    const S32 rightSize = llmin(mDockSizes[1], compact ? 48 : 64);
    const S32 nativeRailEnds=AeloAtelier::find(AurexaGlass::premiumStyle())?20:meridian?20:!pack&&AeloNativePremium::find(AurexaGlass::premiumStyle())?
        (AurexaGlass::premiumStyle()=="pixel_blush"||AurexaGlass::premiumStyle()=="contact_sheet"||AeloCrafted::enabled()||AeloReference::enabled()?26:
        AeloNativePremium::dockEndGutter(llmax(railSize,rightSize)+16,AurexaGlass::premiumStyle())):0;
    const S32 maxRailButton = compact ? 48 : 64;
    const S32 railGap = railPx(8);
    const S32 leftArtEnd = railPx(nativeRailEnds);
    const S32 railClearance = leftArtEnd + (nativeArtwork ? railPx(8) : 0);
    const auto leftKeySize = [&](const std::string& id, S32 base) {
        return llmax(24, railPx(savedButtonSize(mIndividualSizes, id, base, maxRailButton)));
    };
    const S32 left = llmax(railPx(compact ? 28 : 44), railPx(railSize) / 2 + railGap);
    const S32 right = width - llmax(compact ? 28 : 44, rightSize / 2 + 8);
    const S32 portraitSize = RPHudLayout::scaledSize(mIdle ? 36 : compact ? 46 : 64, mPartScales[1]);
    const S32 portraitX = llmax(compact ? 28 : 44, (portraitSize + 1) / 2 + 8);
    const S32 portraitY = height - (compact ? 7 : 11) - portraitSize / 2;
    static LLCachedControl<bool> topBar(gSavedSettings, "AeloTopBar", true);
    const bool atelierHeader=nativeArtwork && haloLayout() && AeloAtelier::find(AurexaGlass::premiumStyle());
    const auto* headerDesign = nativeArtwork && haloLayout() ? AeloReferenceHeader::find(AurexaGlass::premiumStyle()) : nullptr;
    const bool orbitInstruments=nativeArtwork && !haloLayout();
    const S32 minimumBarWidth=headerDesign || orbitInstruments?640:atelierHeader?820:
        (isoline || meridian)?(mRoleplaySeen?1080:880):nativeArtwork?1200:1100;
    mBar = topBar() && !compact && !tiny && !mIdle && width >= minimumBarWidth && height >= (headerDesign || orbitInstruments ? 425 : 480);
    mBar = mBar || mRidge || mFirmament;
    mOrbitThemeBar=mBar && orbitInstruments;
    mIllustratedHeader.fit(mBar ? headerDesign : nullptr,width,height,mRoleplaySeen);
    arrangePixelActions(mIllustratedHeader,mPixelActions);
    mDome->setAeloAppearanceRole(mIllustratedHeader.theme || mOrbitThemeBar || ((meridian || atelierHeader) && mBar)?"hit":"compass");
    mGauges[4]->setToolTip(std::string(mIllustratedHeader.theme?"Compass · Open status, sound and renderer settings":"Status gauges"));
    // With the location in the bar, a standard compass only needs its heading.
    mSlimCompass = mBar && !nativeArtwork && !pack;
    const S32 barHeight = atelierHeader ? llclamp((55*percent+50)/100,40,llmax(46,width*55/940)) :
        (isoline || meridian) && haloLayout() ? llmax(46,((meridian?54:60)*percent+50)/100) : 48, barKey = 36;
    const S32 barMargin=atelierHeader?llclamp(barHeight/3,14,22):meridian?12:isoline?6:nativeArtwork?
        AeloPremiumLayout::headerGeometry(AurexaGlass::premiumStyle(),barHeight).margin:12;
    mBarRect = mBar ? LLRect(barMargin, height - barMargin, width - barMargin, height - barMargin - barHeight) : LLRect();
    if(mBar && atelierHeader)
    {
        const auto fit=AeloReferenceHeader::haloFootprint(width,height,F32(percent)*.01f);
        // Respect the common width slider and retain a two-line minimum on
        // small displays. Do not enlarge the mockup's type to fill the screen.
        const S32 span=llmin(width-2*barMargin,llmax(720,fit.width()));
        mBarRect=centered(width/2,height-barMargin-(barHeight+1)/2,span,barHeight);
    }
    if (mOrbitThemeBar)
    {
        mOrbitInstruments=RPTopBarPolicy::orbitHeader(width);
        const auto& h=mOrbitInstruments;
        mBarRect=LLRect(h.left,height-h.top,h.left+h.width,height-h.top-h.height);
    }
    mKeyStrip=LLRect();
    if (mIllustratedHeader.theme)
    {
        const auto& cards=mIllustratedHeader.cards;
        mBarRect = cards.front();
        for (const auto& card : cards) mBarRect.unionWith(card);
        mKeyStrip=mIllustratedHeader.mount;
        mKeyStrip.unionWith(cards[1]);
    }
    const S32 barY = mBarRect.getCenterY();
    // The standard bar keeps its portrait on the right. Illustrated groups
    // position their individual hit targets below.
    const auto portrait = mBar ? centered(mBarRect.mRight - 8 - barKey / 2, barY, barKey, barKey)
        : centered(portraitX, portraitY, portraitSize, portraitSize);
    place(mPortrait, portrait, true);
    const S32 railTop = llmin(height - (compact ? 72 : 92), portrait.mBottom - 12) - leftArtEnd;
    S32 railBottom = railTop;
    std::array<S32, RAIL_COUNT> navSizes{};
    for (S32 i = 0; i < RAIL_COUNT; ++i)
    {
        navSizes[i] = leftKeySize(railSizeKeys[i], railSize);
        railBottom -= navSizes[i] + (i == RAIL_COUNT - 1 ? 0 : railGap);
    }
    const bool shortRail = tiny || mIdle || railBottom < mManaged.walk.top + railClearance + railGap;
    const S32 miniSize = leftKeySize("nav:menu", railSize);
    const S32 miniX = llmax(left, (miniSize + 1) / 2 + railGap);
    place(mMiniRail, centered(miniX, railTop - miniSize / 2, miniSize, miniSize), shortRail);
    S32 navTop = railTop;
    for(S32 i=0;i<RAIL_COUNT;++i)
    {
        const S32 size = navSizes[i];
        const S32 y = navTop - size / 2;
        const S32 x = llmax(left, (size + 1) / 2 + railGap);
        LLRect box = centered(x, y, size, size);
        if (!compact) box.mRight += ll_round(mRailReveal * (railPx(94) - size * .5f));
        mRailFaces[i] = box;
        place(mRail[i],box,!shortRail&&y>52);
        navTop -= size + railGap;
    }
    S32 navLowerEdge = shortRail ? railTop - miniSize : railBottom;
    LLRect resizeAnchor = (shortRail ? mMiniRail : mRail[0])->getRect();
    if (mBar)
    {
        constexpr std::array<S32, 4> order{5, 4, 3, 6};
        const bool halo = haloLayout();
        const bool captions = !halo || pack;
        const S32 caption = captions ? railPx(18) : 0, gap = railPx(captions ? 22 : 4);
        const S32 roof = mBarRect.mBottom - railPx(14) - leftArtEnd;
        const S32 floor = mManaged.walk.top + railGap + railClearance;
        const S32 base = llclamp(44 + railSize - defaultDockSizes[0], 24, maxRailButton);
        std::array<S32, 4> keys{};
        for (size_t i = 0; i < order.size(); ++i) keys[i] = leftKeySize(railSizeKeys[order[i]], base);
        const auto row = RPHudLayout::fitNavigationRail(keys, gap, roof, floor + caption,
            height / 2, halo, dockAutoFit());
        for (S32 i = 0; i < RAIL_COUNT; ++i) place(mRail[i], LLRect(), false);
        mHaloRail = LLRect();
        if (row.span)
        {
            place(mMiniRail, LLRect(), false);
            const S32 widest = *std::max_element(row.keys.begin(), row.keys.end());
            const S32 trackWidth=(isoline || meridian) && captions?llmax(widest,railPx(64)):widest;
            const S32 center = llmax(left, (trackWidth + 1) / 2 + ((isoline || meridian)?llmax(14,railPx(18)):railPx(14)));
            S32 top = row.top;
            for (size_t i = 0; i < order.size(); ++i)
            {
                const S32 key = row.keys[i];
                const LLRect face(center - key / 2, top, center + (key + 1) / 2, top - key);
                mRailFaces[order[i]] = face;
                LLRect target(face);
                if (captions)
                {
                    const S32 labelWidth = llmax(key, railPx(64));
                    target.mLeft = llmax(0, center - labelWidth / 2);
                    target.mRight = center + (labelWidth + 1) / 2;
                    target.mBottom -= caption;
                }
                place(mRail[order[i]], target, true);
                top -= key + gap;
            }
            navLowerEdge = row.top - row.span - caption;
            resizeAnchor = mRail[order[0]]->getRect();
            if (halo)
                mHaloRail = LLRect(center - widest / 2 - railGap, row.top + railGap,
                    center + (widest + 1) / 2 + railGap, navLowerEdge - railPx(6));
        }
        else
        {
            resizeAnchor = centered(miniX, roof - miniSize / 2, miniSize, miniSize);
            place(mMiniRail, resizeAnchor, true);
            navLowerEdge = resizeAnchor.mBottom;
        }
    }
    else mHaloRail = LLRect();
    // Hidden on request: the rail's buttons and their art go away together;
    // the same places stay in the profile menu, the Me menu and command search.
    if (!gSavedSettings.getBOOL("RPOrbitShowRail"))
    {
        mHaloRail = LLRect();
        resizeAnchor = LLRect();
        navLowerEdge = mBar ? mBarRect.mBottom : railTop;
        for (S32 i = 0; i < RAIL_COUNT; ++i) place(mRail[i], LLRect(), false);
        place(mMiniRail, LLRect(), false);
    }
    const auto& compassDesign = pack ? pack->compass : *AurexaThemePalette::current().compass;
    S32 nominalDome = mIdle ? geometry.domeWidth :
        llmax(132, geometry.domeWidth * compassDesign.widthPercent / 100);
    if(!mIdle&&!pack)
        if(const auto* original=AeloNativeOriginals::find(AurexaGlass::premiumStyle());original&&original->compassAspect>0.f)
            nominalDome=llmax(nominalDome,llmin(640,ll_round(original->compassAspect*76.f)));
    const S32 walletWidth = RPHudLayout::scaledSize(compact ? 42 : 65, mPartScales[compact ? 5 : 2]);
    const S32 statusInset = llmax(compact ? 28 : 44, (walletWidth + 1) / 2 + 8) + walletWidth / 2;
    const S32 domeWidth = llmin(RPHudLayout::scaledSize(nominalDome, mPartScales[0]),
        llmax(90, width - 2 * ((mBar ? 60 : llmax(portrait.mRight, statusInset)) + 12)));
    const S32 depth = RPHudLayout::scaledSize(mIdle ? 32 : mDomeOpen ? 120 : mSlimCompass ? 46 : 88, mPartScales[0]);
    mCompassScale = F32(mPartScales[0]) / 100.f;
    S32 compassLeft = (width - domeWidth) / 2;
    // Leave the notification corridor on the right and the profile/navigation
    // reserve on the left. Narrow windows return to centered placement.
    if (pack && !compact)
    {
        if (pack->compassAlign < 0) compassLeft = llmin(compassLeft, portrait.mRight + 28);
        if (pack->compassAlign > 0)
            compassLeft = llmax(compassLeft, width - statusInset - domeWidth - 164);
    }
    // The compass hangs just under the bar instead of sitting inside it.
    const S32 compassTop=height-(nativeArtwork?6:0);
    // With the bar, the location on its left is the compass: a heading mark,
    // region and parcel, and the same click target for places and travel.
    mCompass=mBar?LLRect(mBarRect.mLeft+6,mBarRect.mTop-4,mBarRect.mLeft+6+llmin(340,width/4),mBarRect.mBottom+4):
        LLRect(compassLeft,compassTop,compassLeft+domeWidth,compassTop-depth);
    place(mDome,mCompass,true);
    // The favorite star: at the right end of the bar's place name, or just
    // beside the compass.
    if (mBar)
    {
        place(mFavoriteHere, centered(mCompass.mRight - 16, mBarRect.getCenterY(), 28, 28), mCompass.getWidth() >= 140);
        // Back, forward and Find a place follow the place name.
        const S32 y = mBarRect.getCenterY(), x = mCompass.mRight + 8;
        const bool room = width >= 900;
        place(mPlaceBack, centered(x + 15, y, 30, 30), room);
        place(mPlaceForward, centered(x + 47, y, 30, 30), room);
        place(mPlaceSearch, LLRect(x + 70, y + 16, x + 70 + llclamp(width / 7, 150, 220), y - 16), room);
    }
    else
    {
        place(mFavoriteHere, centered(mCompass.mRight + 20, mCompass.mTop - 22, 30, 30), !mIdle);
        // Back on the left of the compass, forward beside the star, Find a place outside them.
        const S32 y = mCompass.mTop - 22;
        place(mPlaceBack, centered(mCompass.mLeft - 20, y, 30, 30), !mIdle);
        place(mPlaceForward, centered(mCompass.mRight + 54, y, 30, 30), !mIdle);
        place(mPlaceSearch, centered(mCompass.mLeft - 54, y, 30, 30), !mIdle);
    }
    place(mParcelSale, centered(mCompass.getCenterX(), mCompass.mBottom - 16, 124, 24),
          !mIdle && mParcelSalePrice >= 0);
    place(mRlvRelease, centered(mCompass.getCenterX(),
          mCompass.mBottom - (!mIdle && mParcelSalePrice >= 0 ? 44 : 16), 148, 24), mRlvActive);
    for(S32 i=0;i<PIN_COUNT;++i)
    {
        const S32 pinWidth=llmax(20,(domeWidth-20)/llmax(1,mPinCount));
        const S32 bandWidth=domeWidth*2/3;
        const S32 widthEach=llmax(16,llmin(pinWidth,bandWidth/llmax(1,mPinCount)));
        const S32 pinX=mCompass.getCenterX()-mPinCount*widthEach/2+widthEach/2+i*widthEach;
        place(mPinButtons[i],centered(pinX,mCompass.mBottom+ll_round(25.f*mCompassScale),widthEach-2,ll_round(18.f*mCompassScale)),
            !mIdle&&mDomeOpen&&i<mPinCount);
    }

    constexpr std::array<S32, 4> nominalGauges{65, 53, 53, 43};
    std::array<S32, 4> gaugeSizes{};
    S32 gaugeHeight = 14;
    for (S32 i = 0; i < S32(nominalGauges.size()); ++i)
    {
        gaugeSizes[i] = RPHudLayout::scaledSize(nominalGauges[i], mPartScales[i + 2]);
        gaugeHeight += gaugeSizes[i] + 9;
    }
    const bool fold=compact||mIdle||gaugeHeight+96>height;
    S32 gaugeTop = height - 14;
    for (S32 i = 0; i < S32(nominalGauges.size()); ++i)
    {
        const S32 size = gaugeSizes[i];
        const S32 x = width - llmax(44, (size + 1) / 2 + 8);
        place(mGauges[i],centered(x,gaugeTop-size/2,size,size),!fold);
        gaugeTop -= size + 9;
    }
    const S32 summarySize = RPHudLayout::scaledSize(42, mPartScales[5]);
    const S32 summaryX = width - llmax(28, (summarySize + 1) / 2 + 8);
    place(mGauges[4],centered(summaryX,height-9-summarySize/2,summarySize,summarySize),fold);
    S32 audioTop = fold ? height - 17 - summarySize : gaugeTop;
    const S32 audioSize = compact ? 25 : 31;
    const S32 audioX = width - audioSize / 2 - 8;
    place(mVoiceKey, LLRect(), false);
    place(mAudioMute, centered(audioX, audioTop - audioSize / 2, audioSize, audioSize), true);
    place(mAudioMixer, centered(audioX - audioSize - 4, audioTop - audioSize / 2, audioSize, audioSize), true);
    place(mSettingsKey, centered(audioX - 2 * (audioSize + 4), audioTop - audioSize / 2, audioSize, audioSize), true);
    if (mBar)
    {
        // Right to left from the portrait: bell, sound, performance, time, balance.
        S32 x = portrait.mLeft - 8;
        const auto put = [&](LLButton* control, S32 w, S32 h)
        {
            x -= w;
            place(control, LLRect(x, barY + h / 2, x + w, barY - h / 2), true);
            x -= 4;
        };
        put(mGauges[3], barKey, barKey);
        put(mVoiceKey, 30, 30);
        put(mAudioMute, 30, 30);
        put(mAudioMixer, 30, 30);
        put(mSettingsKey, 30, 30);
        put(mGauges[2], 56, barKey);
        const bool roleplay = mRoleplaySeen;
        put(mGauges[1], roleplay ? 150 : 124, barKey);
        if (roleplay)
        {
            x -= 8; // room for the divider before the day and time
            put(mRPPause, 104, 30);
            put(mRPLabel, 112, 30);
        }
        else
        {
            place(mRPPause, LLRect(), false);
            place(mRPLabel, LLRect(), false);
        }
        sRoleplayInBar = roleplay;
        put(mGauges[0], 108, barKey);
        place(mGauges[4], LLRect(), false);
        // The right rail's tools start under the bar.
        audioTop = mBarRect.mBottom + audioSize;
        // Waiting script menus and other chiclets sit in the bar, left of the balance.
        const S32 chicletRight = x - 8, chicletLeft = chicletRight - 168;
        mManaged.chiclets = {chicletLeft, barY - 15, chicletRight, barY + 15};
        x = chicletLeft;
        // Search sits in the middle, clear of the items on the right.
        const S32 searchWidth = llclamp(width / 4, 220, 420);
        const S32 searchLeft = llmin((width - searchWidth) / 2, x - 16 - searchWidth);
        place(mBarSearch, LLRect(searchLeft, barY + 16, searchLeft + searchWidth, barY - 16),
              searchLeft > llmax(mBarRect.mLeft + 200, mPlaceSearch->getVisible() ? mPlaceSearch->getRect().mRight + 16 : 0));
    }
    else
    {
        place(mBarSearch, LLRect(), false);
        place(mRPPause, LLRect(), false);
        place(mRPLabel, LLRect(), false);
        sRoleplayInBar = false;
    }
    if (mIllustratedHeader.theme)
    {
        const auto& hdr=mIllustratedHeader;
        mHaloYou=hdr.cards[0]; mHaloWhere=hdr.cards[1]; mHaloAlerts=hdr.cards[2];
        mCompass=hdr.location;
        place(mPortrait,hdr.cards[0],true);
        LLRect balanceHit=hdr.hit(hdr.pixel()?hdr.pixelWallet:hdr.balance,hdr.cards[0]);
        if(!balanceHit.isEmpty() && hdr.name.mLeft<balanceHit.mRight && balanceHit.mLeft<hdr.name.mRight &&
           hdr.name.getCenterY()>hdr.balance.getCenterY())
            balanceHit.mTop=llmin(balanceHit.mTop,(hdr.name.getCenterY()+hdr.balance.getCenterY())/2);
        LLRect locationHit=hdr.hit(hdr.location,hdr.cards[1]), compassHit=hdr.hit(hdr.compass,hdr.cards[1]);
        if(hdr.pixel()){
            const S32 split=(hdr.location.getCenterY()+hdr.compass.getCenterY())/2;
            locationHit.mBottom=llmax(locationHit.mBottom,split);
            compassHit.mTop=llmin(compassHit.mTop,split);
            if (hdr.instruments.inlaid) compassHit.mTop=llmin(compassHit.mTop,hdr.controls.mBottom);
        }
        if (hdr.instruments.inlaid && hdr.theme->id==AeloInkMischief::id)
            locationHit.mBottom=llmax(locationHit.mBottom,hdr.controls.mTop);
        place(mGauges[0],balanceHit,!balanceHit.isEmpty());
        place(mDome,locationHit,!locationHit.isEmpty());
        place(mBarSearch,hdr.hit(hdr.search,hdr.cards[1]),!hdr.search.isEmpty());
        // The cogwheel's click area grows to a comfortable height inside the
        // alerts card; the bell keeps the rest of the card.
        LLRect settingsHit=hdr.hit(hdr.settings,hdr.cards[2]);
        if(!settingsHit.isEmpty()){settingsHit.mLeft-=4;settingsHit.mRight=llmin(hdr.cards[2].mRight,settingsHit.mRight+4);}
        LLRect bellHit=hdr.pixel()?hdr.pixelKeys[0]:hdr.cards[2];
        if(!settingsHit.isEmpty())bellHit.mRight=settingsHit.mLeft;
        place(mGauges[3],bellHit,true);
        place(mGauges[4],compassHit,!compassHit.isEmpty());
        const auto seat=[&](LLButton* control,RPTopBarPolicy::OrbitInstrument s) {
            place(control,s.width?LLRect(s.x,hdr.controls.mTop,s.x+s.width,hdr.controls.mBottom):LLRect(),s.width>0);
        };
        const auto& keys=hdr.instruments.keys;
        seat(mVoiceKey,keys.voice); seat(mAudioMute,keys.mute); seat(mAudioMixer,keys.mixer);
        seat(mPlaceBack,keys.back); seat(mPlaceForward,keys.forward); seat(mFavoriteHere,keys.favorite);
        seat(mRPLabel,keys.label); seat(mRPPause,keys.pause);
        seat(mGauges[1],keys.clock); seat(mGauges[2],keys.performance);
        place(mPlaceSearch,LLRect(),false); // the Place card has its own search
        // Pixel Blush draws its own Settings key into the artwork.
        place(mSettingsKey,settingsHit,!settingsHit.isEmpty());
        sRoleplayInBar=keys.label.width>0;
        place(mParcelSale,centered(mKeyStrip.getCenterX(),mKeyStrip.mBottom-16,124,24),mParcelSalePrice>=0);
        place(mRlvRelease,centered(mKeyStrip.getCenterX(),mKeyStrip.mBottom-(mParcelSalePrice>=0?44:16),148,24),mRlvActive);
        const S32 trayTop=(mKeyStrip.mRight>mHaloAlerts.mLeft?llmin(mBarRect.mBottom,mKeyStrip.mBottom):mBarRect.mBottom)-8;
        mManaged.chiclets={mHaloAlerts.mLeft,trayTop-30,mHaloAlerts.mRight,trayTop};
    }
    else if (mOrbitThemeBar)
    {
        const auto& h=mOrbitInstruments;
        const auto box=[&](RPTopBarPolicy::OrbitInstrument s,S32 tall=32){
            return LLRect(s.x,barY+tall/2,s.x+s.width,barY-tall/2);
        };
        const auto install=[&](LLButton* control,RPTopBarPolicy::OrbitInstrument s) {
            place(control,s.width?box(s):LLRect(),s.width>0);
        };
        mCompass=box(h.compass,38);mCompass.mRight=h.place.x+h.place.width;
        place(mDome,mCompass,true);
        install(mFavoriteHere,h.favorite); install(mBarSearch,h.search); install(mPortrait,h.avatar);
        install(mGauges[0],h.wallet); install(mGauges[1],h.clock); install(mGauges[2],h.performance);
        install(mGauges[3],h.alerts); install(mGauges[4],h.settings);
        install(mVoiceKey,h.voice); install(mPlaceBack,h.back); install(mPlaceForward,h.forward);
        install(mAudioMute,h.mute); install(mAudioMixer,h.mixer); install(mSettingsKey,h.renderer);
        for (auto* control : {mPlaceSearch,mRPPause,mRPLabel}) place(control,LLRect(),false);
        sRoleplayInBar=false;
        mHaloYou=mHaloWhere=mHaloAlerts=LLRect();
        mManaged.chiclets={mBarRect.mRight-168,mBarRect.mBottom-36,mBarRect.mRight,mBarRect.mBottom-6};
        place(mParcelSale,centered(h.place.x+h.place.width/2,mBarRect.mBottom-16,124,24),mParcelSalePrice>=0);
        place(mRlvRelease,centered(h.place.x+h.place.width/2,mBarRect.mBottom-(mParcelSalePrice>=0?44:16),148,24),mRlvActive);
    }
    else if (mFirmament)
    {
        layoutMeridianSky(percent);
        resizeAnchor=mHaloRail.isEmpty()?LLRect():mRail[5]->getRect();
        navLowerEdge=mHaloYou.mBottom;
        audioTop=mManaged.chiclets.bottom+audioSize;
    }
    else if (mBar && atelierHeader)
    {
        // Three independently hit-tested groups. Fit the search track first
        // when space is tight and keep voice, alerts and settings reachable.
        const S32 h=llmin(barHeight,llmax(40,mBarRect.getWidth()*55/890));
        const auto px=[h](S32 size){return (size*h+27)/55;};
        const auto track=[&](S32 x,S32 w){return LLRect(x,mBarRect.mTop,x+w,mBarRect.mBottom);};
        const S32 key=llmax(28,px(31)),pad=px(10);
        const S32 leftW=llmax(154,px(176));
        const S32 timeW=llmax(87,px(90));
        const S32 rightW=2*pad+timeW+5*key;
        const S32 leftEdge=mBarRect.mLeft+leftW+pad;
        const S32 rightEdge=mBarRect.mRight-rightW-pad;
        const S32 midW=llmin(rightEdge-leftEdge,llmax(300,px(width>=1320?496:400)));
        const S32 start=llclamp((width-midW)/2,leftEdge,rightEdge-midW);
        mHaloYou=track(mBarRect.mLeft,leftW);
        mHaloWhere=track(start,midW);
        mHaloAlerts=track(mBarRect.mRight-rightW,rightW);
        const S32 badge=ll_round(mBarRect.getHeight()*48.f/55.f),nameStart=mHaloYou.mLeft+badge+pad;
        place(mPortrait,LLRect(mHaloYou.mLeft,mHaloYou.mTop,nameStart,mHaloYou.mBottom),true);
        place(mGauges[0],LLRect(nameStart,barY,mHaloYou.mRight-pad,mHaloYou.mBottom+2),true);
        const auto seat=[&](LLButton* b,S32 x,S32 w,S32 tall){place(b,centered(x+w/2,barY,w,tall),true);};
        S32 x=mHaloAlerts.mLeft+pad;
        seat(mGauges[1],x,timeW,h-10);x+=timeW;
        for(auto* control:{mVoiceKey,mAudioMute,mGauges[3],mAudioMixer,mSettingsKey})
        {
            seat(control,x,key,llmin(h-6,key+4));
            x+=key;
        }
        place(mGauges[4],LLRect(),false);
        const S32 searchW=llclamp(midW/2-10,40,llmax(40,midW-212-(midW>=474?52:0)));
        const S32 searchX=mHaloWhere.mRight-pad-searchW;
        seat(mBarSearch,searchX,searchW,llmax(26,px(31)));
        const bool arrows=midW>=474;
        S32 location=start+pad;
        place(mPlaceBack,centered(location+13,barY,26,28),arrows);
        place(mPlaceForward,centered(location+39,barY,26,28),arrows);
        if(arrows)location+=52;
        mCompass=LLRect(location,mBarRect.mTop-3,searchX-4,mBarRect.mBottom+3);
        place(mDome,mCompass,true);
        place(mFavoriteHere,centered(mCompass.mRight-14,barY,28,28),true);
        place(mPlaceSearch,LLRect(),false);
        // SLT, RP playback and performance keep their live menu callbacks.
        place(mGauges[2],centered(width-63,36,88,33),true);
        place(mRPLabel,centered(width/2-54,mBarRect.mBottom-22,108,30),mRoleplaySeen);
        place(mRPPause,centered(width/2+54,mBarRect.mBottom-22,108,30),mRoleplaySeen);
        sRoleplayInBar=mRoleplaySeen;
        const S32 foot=mBarRect.mBottom-(mRoleplaySeen?58:20);
        place(mParcelSale,centered(mCompass.getCenterX(),foot,124,24),mParcelSalePrice>=0);
        place(mRlvRelease,centered(mCompass.getCenterX(),foot-(mParcelSalePrice>=0?28:0),148,24),mRlvActive);
        mManaged.chiclets={mHaloAlerts.mLeft,mHaloAlerts.mBottom-38,mHaloAlerts.mRight,mHaloAlerts.mBottom-8};
    }
    else if (mBar && haloLayout())
    {
        const S32 y = barY, h = 44, pad = 6;
        const auto row = [y](S32 x, S32 w, S32 hh) { return LLRect(x, y + hh / 2, x + w, y - hh / 2); };
        // One illustrated header wraps all three groups. Its measured reading
        // well supplies the bounds; ordinary Halo keeps its floating capsules.
        const S32 artCap=AeloPixelBlush::active?AeloPixelBlush::headerCap:AeloEditorial::active?AeloEditorial::headerCap:AeloReference::enabled()?AeloReference::headerCap:AeloCrafted::enabled()?AeloCrafted::headerCap(AeloCrafted::active):16;
        const S32 brand = isoline ? (width >= (mRoleplaySeen ? 1280 : 1080) ? 150 : 44) : 0;
        if (isoline) place(mIsolineHome,row(mBarRect.mLeft+8,brand,36),true);
        const S32 headerLeft = nativeArtwork ? mBarRect.mLeft + artCap + brand : 16;
        const S32 headerRight = nativeArtwork ? mBarRect.mRight - artCap : width - 16;
        const bool roleplay = mRPLabel->getVisible();
        auto header = RPTopBarPolicy::haloHeader(headerLeft, headerRight, llclamp(width / 6, 200, isoline ? 264 : 300),
            mGauges[1]->getRect().getWidth(), roleplay, nativeArtwork, artCap);
        constexpr S32 instrumentGap=8;
        // You, on the left: portrait and balance.
        place(mPortrait, centered(header.youLeft + pad + barKey / 2, y, barKey, barKey), true);
        place(mGauges[0], row(mPortrait->getRect().mRight + 6, header.youWidth-54, barKey), true);
        mHaloYou = row(header.youLeft, header.youWidth, h);
        // Alerts, on the right: search, sound and the bell.
        // Alerts: round buttons, right to left: the bell, sound on/off, the
        // volume mixer (on wider windows) and search. Everything the classic
        // bar offers stays one click away in Halo.
        S32 x = headerRight;
        const auto roundKey = [&](LLButton* control, bool shown)
        {
            if (!shown) { place(control, LLRect(), false); return; }
            place(control, row(x - header.keySize, header.keySize, header.keySize), true);
            x -= header.keySize + instrumentGap;
        };
        roundKey(mGauges[3], true);
        roundKey(mVoiceKey, header.voice);
        roundKey(mAudioMute, true);
        roundKey(mAudioMixer, header.mixer);
        roundKey(mSettingsKey, true);
        roundKey(mBarSearch, true);
        mHaloAlerts = row(header.alertsLeft, header.alertsWidth, h);
        if (isoline)
        {
            // Search and the finish selector share the flexible track between
            // the place group and the fixed settings, sound and alert keys.
            const S32 startOfGap=header.whereLeft+header.whereWidth+10;
            const S32 switchEnd=mSettingsKey->getRect().mLeft-10;
            const S32 room=switchEnd-startOfGap;
            const bool twoFinishes=room>=298;
            const S32 selector=twoFinishes?162:36;
            const S32 switchX=switchEnd-selector;
            if (twoFinishes)
            {
                place(mIsolineWhite,row(switchX,82,34),true);
                place(mIsolineDark,row(switchX+82,80,34),true);
            }
            else place(mIsolineFinish,row(switchX,selector,34),true);
            const S32 available=switchX-startOfGap-10;
            const S32 field=available>=126?llmin(420,available):36;
            place(mBarSearch,row(switchX-field-10,field,34),true);
            mHaloAlerts.mLeft=mBarSearch->getRect().mLeft;
        }
        // Where you are, in the middle: place, then time and frame rate.
        const S32 placeW = header.placeWidth, timeW = header.timeWidth;
        // Back and forward through places you've been, before the place name.
        const bool arrows = header.arrows;
        const S32 arrowW = arrows ? 2 * 32 + 6 : 0;
        const S32 start = header.whereLeft;
        mHaloWhere = row(start, header.whereWidth, h);
        place(mPlaceBack, centered(start + pad + 16, y, 30, 30), arrows);
        place(mPlaceForward, centered(start + pad + 50, y, 30, 30), arrows);
        mCompass = LLRect(start + pad + arrowW, y + h / 2 - 2, start + pad + arrowW + placeW, y - h / 2 + 2);
        place(mDome, mCompass, true);
        place(mFavoriteHere, centered(mCompass.mRight - 16, y, 28, 28), true);
        S32 cx = mCompass.mRight + 6;
        place(mGauges[1], row(cx, timeW, barKey), true);
        cx += timeW;
        place(mGauges[2], row(cx + 4, 56, barKey), header.performance);
        if (header.performance) cx += 60;
        if (roleplay)
        {
            place(mRPLabel, row(cx + 4, 112, 30), true);
            place(mRPPause, row(cx + 120, 104, 30), true);
        }
        // Find a place lives in Search everything and the place menu.
        place(mPlaceSearch, LLRect(), false);
        // Land for sale and RLV release hang just under the place capsule.
        place(mParcelSale, centered(mCompass.getCenterX(), mHaloWhere.mBottom - 16 - haloArtInset, 124, 24),
              !mIdle && mParcelSalePrice >= 0);
        place(mRlvRelease, centered(mCompass.getCenterX(),
              mHaloWhere.mBottom - haloArtInset - (!mIdle && mParcelSalePrice >= 0 ? 44 : 16), 148, 24), mRlvActive);
        // Waiting script menus sit under the alerts.
        mManaged.chiclets = {mHaloAlerts.mLeft, mHaloAlerts.mBottom - 38 - haloArtInset,
            mHaloAlerts.mRight, mHaloAlerts.mBottom - 8 - haloArtInset};
    }
    else mHaloYou = mHaloWhere = mHaloAlerts = LLRect();
    {
        // Halo: a round radar bottom-right (people near you, your heading).
        static LLCachedControl<bool> minimap(gSavedSettings, "AeloHaloMinimap", true);
        const auto previousMap=mHaloMap;
        mHaloMap = mBar && haloLayout() && minimap() && width >= 900 ? LLRect(width - 16 - 132, 18 + 132, width - 16, 18) : LLRect();
        if ((isoline || meridian || atelierHeader) && !mHaloMap.isEmpty())
        {
            const S32 size=width>=1280?116:104;
            const bool overTray=!mPremiumActionTray.isEmpty() && mPremiumActionTray.mRight+12>width-16-size;
            const S32 bottom=llmax(atelierHeader?70:20,overTray?mPremiumActionTray.mTop+12:20);
            // Keep the survey clear of the eastern controls on short windows.
            const S32 available=mFirmament ? llmin(size,mManaged.chiclets.bottom-bottom-8) : size;
            mHaloMap=available>=80 ? LLRect(width-16-available,bottom+available,width-16,bottom) : LLRect();
        }
        if(atelierHeader && mBar && !mPremiumActionTray.isEmpty() && mPremiumActionTray.mRight+12>width-110)
        {
            const S32 bottom=mPremiumActionTray.mTop+10;
            place(mGauges[2],centered(width-63,bottom+17,88,33),true);
            if(!mHaloMap.isEmpty() && mHaloMap.mBottom<bottom+42)
                mHaloMap.translate(0,bottom+42-mHaloMap.mBottom);
        }
        if (previousMap!=mHaloMap || !meridian)
        {
            mSkySurveyAt=0.;
            mSkyMarks.clear();
        }
    }
    for (const auto* gauge : mGauges)
        if (gauge->getVisible()) gaugeLeft = llmin(gaugeLeft, gauge->getRect().mLeft);
    mNoticeZone = RPHudLayout::notificationZone(width, height, mCompass.mRight, gaugeLeft);
    if (contextualNotices())
        mNoticeZone.top = llmax(mNoticeZone.bottom, mNoticeZone.top - 48);
    if (mBar)
    {
        // Notifications drop in under the bar on the right, clear of the rail.
        const S32 zoneRight = mOrbitThemeBar ? mBarRect.mRight : width - 12, zoneTop = mBarRect.mBottom - 8 - haloArtInset;
        const S32 clear = !mKeyStrip.isEmpty() && mKeyStrip.mRight > zoneRight - 364 ? llmin(zoneTop, mKeyStrip.mBottom - 8) : zoneTop;
        mNoticeZone = {llmax(8, zoneRight - 364), llmin(clear, llmax(8, height - 424)), zoneRight, clear};
    }
    const auto& bar = mManaged.actions;
    const bool showTools = mPage == Page::None;
    const bool showActions = showTools && mManaged.actionSize >= 24;
    if (!mWings)
    {
        // Do not hide and reshow a focused watch on every rail or HUD reflow.
        if (!showActions || !dialGap) hideDial();
        S32 actionX = bar.left;
        const auto insertDial = [&] {
            const S32 cx=actionX+(dialGap-(dialSplit?gap:0))/2;
            place(mMeridianDial,centered(cx,mPremiumActionTray.getCenterY(),dialDiameter,dialDiameter),showActions);
            actionX+=dialGap;
        };
        for (S32 i = 0; i < TOOL_SLOTS; ++i)
        {
            if (dialGap && i==dialSplit) insertDial();
            const S32 size = actionSizes[i];
            const bool visible = i < mDockVisible[2];
            if (visible && i == RPHudLayout::splitAfter) actionX += mActionSplit;
            const S32 y = bar.bottom + mCaptionBand + RPHudLayout::lift(i, mDockVisible[2] + 1, lift);
            const S32 hitBottom=nativeArtwork?y-mCaptionBand:y;
            place(mDockButtons[2][i], LLRect(actionX, y + size, actionX + actionWidths[i], hitBottom), showActions && visible);
            if (visible) actionX += actionWidths[i] + mManaged.actionGap;
        }
        if (dialGap && dialSplit==TOOL_SLOTS) insertDial();
        place(mOverflow, LLRect(actionX, bar.bottom + mCaptionBand + overflowSize, actionX + overflowWidth,
            nativeArtwork?bar.bottom:bar.bottom+mCaptionBand), showActions);
    }
    if (mRidge)
    {
        layoutRidge();
        // Extra tools on either side hang from the top of the screen.
        navLowerEdge = height - 36;
        audioTop = height - 36 + audioSize;
        resizeAnchor = LLRect();
    }
    mToolTargets[2] = rect(bar);
    if(!mPremiumActionTray.isEmpty())mToolTargets[2].unionWith(mPremiumActionTray);
    if (mMeridianDial->getVisible()) mToolTargets[2].unionWith(mMeridianDial->getRect());
    mToolTargets[2].stretch(16);
    if (showActions && !mToolTargets[2].isEmpty())
    {
        LLRect dockBounds;
        localRectToScreen(mToolTargets[2], &dockBounds);
        AeloOriginMotion::bottomDock = {dockBounds, getHandle()};
    }
    else AeloOriginMotion::bottomDock = {};

    for (S32 dock = 0; dock < 2; ++dock)
    {
        mDockVisible[dock] = 0;
        const bool leftDock = dock == 0;
        const S32 dockGap = leftDock ? railGap : 8;
        const S32 end = leftDock ? railClearance : nativeRailEnds;
        // Custom shortcuts stack below the navigation rail and its painted end.
        const S32 origin = leftDock ? navLowerEdge - dockGap - (resizeAnchor.isEmpty() ? end : 2 * end)
            : audioTop - audioSize - 8 - nativeRailEnds - (nativeRailEnds ? 8 : 0);
        const S32 floor = mRidge ? (leftDock ? mRidgeShelf + 190 : mRidgePlan.summit.mTop + 40) :
            mFirmament ? (leftDock ? llmax(mManaged.walk.top,bar.top)+dockGap :
                llmax(bar.top,mHaloMap.mTop)+8) :
            leftDock ? mManaged.walk.top + dockGap : llmax(bar.top, mManaged.chiclets.top) + 8;
        const auto requestedSize = [&](const std::string& name) {
            return leftDock ? leftKeySize(name, railSize) : savedButtonSize(mIndividualSizes, name, mDockSizes[dock], maxRailButton);
        };
        // A full rail shrinks its buttons a little so more fit.
        F32 railScale = 1.f;
        {
            const S32 count = llmin(S32(mDockNames[dock].size()), TOOL_SLOTS);
            S32 total = 0;
            for (S32 i = 0; i < count; ++i) total += requestedSize(mDockNames[dock][i]) + dockGap;
            if (dockAutoFit()) railScale = RPHudLayout::shrinkToFit(origin - floor - end, total, count, dockGap, .75f);
        }
        const S32 centerX = dock == 0 ? left : right;
        const S32 reach = leftDock ? railPx(maxRailButton / 2 + 12) : maxRailButton / 2 + 12;
        mToolTargets[dock] = LLRect(llmax(0,centerX - reach), origin + dockGap, llmin(width,centerX + reach), floor);
        S32 toolTop = origin;
        for (S32 i = 0; i < TOOL_SLOTS; ++i)
        {
            const auto& names = mDockNames[dock];
            const bool placed = i < S32(names.size());
            const S32 size = placed ? llmax(24, S32(F32(requestedSize(names[i])) * railScale)) : 0;
            const S32 inset = llmax((size + 1) / 2 + dockGap, leftDock ? left : width - right);
            const auto bounds = centered(dock == 0 ? inset : width - inset, toolTop - size / 2, size, size);
            const bool fits = placed && bounds.mBottom >= floor + end;
            if (fits) ++mDockVisible[dock];
            place(mDockButtons[dock][i], bounds, showTools && fits);
            if (leftDock && fits && showTools && resizeAnchor.isEmpty()) resizeAnchor = bounds;
            toolTop -= size + dockGap;
        }
    }
    mResizeHandles[0] = resizeAnchor.isEmpty() ? LLRect() :
        centered(resizeAnchor.mRight + railGap, resizeAnchor.getCenterY(), railPx(12), railPx(24));
    mResizeHandles[1] = centered(right - rightSize / 2 - 8, (fold ? height-21-summarySize : gaugeTop) - rightSize / 2, 12, 24);
    if (mRidge && !mDockVisible[1]) mResizeHandles[1] = LLRect();
    if (mFirmament)
        mResizeHandles[1] = mDockVisible[1] ? centered(mDockButtons[1][0]->getRect().mLeft-8,
            mDockButtons[1][0]->getRect().getCenterY(),12,24) : LLRect();
    mResizeHandles[2] = centered((bar.left + bar.right) / 2, bar.top + actionPixels(9), actionPixels(32), 12);
    auto voiceBounds = centered(right, llclamp(height - (fold ? 266 : 464),
        llmin(80, height / 2), llmax(80, height - 24)), 32, 32);
    if (mRidge || mFirmament) voiceBounds = mVoiceKey->getRect();
    for (S32 dock = 0; dock < S32(mDockNames.size()); ++dock)
        for (S32 i = 0; i < mDockVisible[dock]; ++i)
            if (mDockNames[dock][i] == "speak") voiceBounds = mDockButtons[dock][i]->getRect();
    if(!voiceBounds.isEmpty())mVoiceAnchor->setShape(voiceBounds);
    mVoiceAnchor->setVisible(!voiceBounds.isEmpty());
    }
    const bool travel=mPage==Page::Travel||mPage==Page::Confirm||mPage==Page::EditSlot||mPage==Page::Favorites;
    const S32 slotGap=geometry.slotGap;
    S32 slotRise=0;
    if(mRidge&&travel)
    {
        // The ten places stand on the ridge instead of replacing its tools.
        F32 land=0.f;
        for(S32 i=0;i<=SLOT_COUNT;++i)land=llmax(land,mRidgePlan.at(F32(width/2+ll_round((F32(i)-4.5f)*slotGap))));
        slotRise=llmax(0,ll_round(land)+24+ll_round(AeloIsolineRidge::Skyline::reach*mRidgePlan.side)+geometry.slotSize/2-55);
    }
    for(S32 i=0;i<=SLOT_COUNT;++i)
    {
        const F32 position=(F32(i)-4.5f)/4.5f;
        const S32 x=width/2+ll_round((F32(i)-4.5f)*slotGap);
        const S32 y=77-ll_round(22.f*position*position)+slotRise;
        const S32 size=geometry.slotSize;
        place(mTravel[i],centered(x,y,size,size),travel);
        mTravel[i]->setEnabled(i==SLOT_COUNT||i<S32(mFavorites.size()));
    }

    const bool wheel=mPage==Page::Wheel;
    const S32 wheelRadius=geometry.wheelRadius;
    const S32 originX=width>2*wheelRadius?llclamp(mWheelOrigin.mX,wheelRadius,width-wheelRadius):width/2;
    const S32 originY=height>2*wheelRadius?llclamp(mWheelOrigin.mY,wheelRadius,height-wheelRadius):height/2;
    if(wheel) mDrawer=centered(originX,originY,2*wheelRadius,2*wheelRadius);
    for(S32 i=0;i<RAIL_COUNT;++i)
    {
        const F32 angle=F_PI/2.f-F32(i)*F_PI/4.f;
        const bool haloWheel=haloLayout()&&wheelRadius>=130;
        const F32 radius=wheelRadius*(haloWheel?.68f:.61f);
        place(mWedges[i],centered(originX+ll_round(radius*std::cos(angle)),originY+ll_round(radius*std::sin(angle)),
            haloWheel?96:wheelRadius<130?68:90,haloWheel?40:26),wheel);
    }
    const bool drawer=!wheel&&mPage!=Page::None;
    const bool rightDrawer=mPage==Page::Wallet||mPage==Page::Time||mPage==Page::Performance||
        mPage==Page::Notifications||mPage==Page::NoticeOptions||mPage==Page::NoticeGroup||mPage==Page::Gauges||
        (mBar&&portraitPage(mPage));
    const bool central=mPage==Page::Location||mPage==Page::Confirm||mPage==Page::EditSlot||mPage==Page::Favorites||mPage==Page::Tools||mPage==Page::Places;
    const bool field=mPage==Page::Search||mPage==Page::Tools||mPage==Page::Location||mPage==Page::EditSlot||mPage==Page::Places||wheel;
    S32 offset=0;
    if(mPage==Page::Performance)offset=68;
    if(mPage==Page::Wallet||mPage==Page::Time||mPage==Page::Confirm)offset=38;
    if(mPage==Page::Location)offset=18;
    S32 active=0;
    for(S32 i=0;i<ROW_COUNT;++i)if(mRowActions[i])active=i+1;
    // Halo: menus are pop-overs beside what opened them, with roomy rows.
    const bool haloPop=haloLayout()&&mBar&&!wheel&&mPage!=Page::Notifications&&!(mLauncher&&mPage==Page::Tools)&&!central;
    const S32 clearance=mFirmament ? height-llmin(mKeyStrip.mBottom,mHaloAlerts.mBottom)+82 :
        mRidge?mRidgePlan.tallest+100:125;
    const S32 rowRoom=height-clearance-offset-(field?34:0);
    const S32 rowHeight=haloPop&&!mRidge&&!mFirmament&&!mSidekick&&!(meridian && mPage==Page::Time)?38:
        llclamp(rowRoom/llmax(1,active),17,haloPop?38:32);
    const S32 drawerWidth=llmin(320,llmax(155,width-(compact?84:170)));
    const S32 drawerHeight=llmin(height-8,48+offset+(field?34:0)+active*rowHeight);
    if(drawer)
    {
        const S32 x=central?(width-drawerWidth)/2:
            rightDrawer ? (mBar ? llmax(8, width - 12 - drawerWidth) :
                RPTopBar::notificationCenter() ? llmax(8,gaugeLeft-drawerWidth-14) :
                width-drawerWidth-(compact?54:87)) : (compact?54:86);
        const S32 y=height-(central?llmin(mBar?72:124,llmax(8,height-drawerHeight-5)):llmin(66,llmax(8,height-drawerHeight-5)));
        mDrawer=LLRect(x,y,x+drawerWidth,y-drawerHeight);
        if (mOrbitThemeBar && (rightDrawer || mPage==Page::Search))
        {
            const S32 anchorRight=mPage==Page::Search?mOrbitInstruments.search.x+drawerWidth:mBarRect.mRight;
            const S32 leftEdge=llclamp(anchorRight-drawerWidth,8,width-drawerWidth-8);
            const S32 top=mBarRect.mBottom-7;
            mDrawer=LLRect(leftEdge,top,leftEdge+drawerWidth,llmax(7,top-drawerHeight));
        }
        // Menus open below the row of keys wherever they would cover it.
        const auto under = [&](S32 left, S32 right, S32 top)
        {
            return mKeyStrip.isEmpty() || right <= mKeyStrip.mLeft || left >= mKeyStrip.mRight ? top : llmin(top, mKeyStrip.mBottom - 8);
        };
        if (haloLayout() && mBar && rightDrawer)
        {
            // Halo: the side panel drops from under the alerts capsule, a little wider.
            const S32 panelWidth = llmin(380, llmax(drawerWidth, width / 3));
            const S32 top = under(width - 16 - panelWidth, width - 16, mHaloAlerts.isEmpty() ? y : mHaloAlerts.mBottom - haloMenuGap);
            mDrawer = LLRect(width - 16 - panelWidth, top, width - 16, llmax(8, top - drawerHeight - 12));
            if (mPage == Page::Notifications) mDrawer.mBottom = llmax(8, top - llmin(height - 170, 560));
        }
        if (haloPop)
        {
            // Profile pages drop from the profile chip, rail menus open beside
            // their key, and the rest drop under the middle capsule.
            const S32 w = 280, h = drawerHeight + 6;
            S32 left = mHaloWhere.isEmpty() ? (width - w) / 2 : mHaloWhere.getCenterX() - w / 2, top = mHaloWhere.mBottom - haloMenuGap;
            if (portraitPage(mPage) && !mHaloYou.isEmpty()) { left = mHaloYou.mLeft; top = mHaloYou.mBottom - haloMenuGap; }
            else if (mPage == Page::Rail && !mHaloRail.isEmpty() && mRailPage >= 0 && mRailPage < RAIL_COUNT)
            {
                left = mHaloRail.mRight + haloMenuGap;
                top = llmin(height - 70, mRail[mRailPage]->getRect().mTop + 10);
            }
            else if (rightDrawer && !mHaloAlerts.isEmpty()) { left = mHaloAlerts.mRight - w; top = mHaloAlerts.mBottom - haloMenuGap; }
            left = llclamp(left, 8, width - w - 8);
            if (mPage != Page::Rail) top = under(left, left + w, top);
            top = llclamp(top, h + 8, height - 8);
            mDrawer = LLRect(left, top, left + w, top - h);
        }
    }
    if (mFirmament && drawer && mPage!=Page::Notifications)
    {
        const S32 w=mDrawer.getWidth(), h=mDrawer.getHeight();
        const bool fromLeft=portraitPage(mPage) || mPage==Page::Rail || mPage==Page::Wallet;
        const bool fromRight=rightDrawer && mPage!=Page::Time;
        const S32 x=fromLeft?16:fromRight?width-16-w:(width-w)/2;
        const S32 edge=fromLeft?mHaloYou.mBottom:fromRight?mHaloAlerts.mBottom:mKeyStrip.mBottom;
        const S32 top=llclamp(edge-10,llmin(h+8,height-8),height-8);
        mDrawer=LLRect(x,top,x+w,top-h);
    }
    if(mRidge&&drawer)placeRidgeDrawer(drawerHeight,drawerWidth,haloPop);
    place(mClose,LLRect(mDrawer.mRight-35,mDrawer.mTop-6,mDrawer.mRight-7,mDrawer.mTop-31),drawer);
    if(field)
    {
        const LLRect box=wheel?centered(originX,originY,llmin(124,wheelRadius-12),24):
            LLRect(mDrawer.mLeft+12,mDrawer.mTop-42,mDrawer.mRight-12,mDrawer.mTop-68);
        mInput->setShape(box);
    }
    if (mLauncher && mPage == Page::Tools && !wheel)
    {
        const S32 launcherWidth = llmin(920, width - 160);
        const S32 launcherBottom = llmax(8, mManaged.actions.top + (mRidge ? 32 : 20));
        const S32 launcherHeight = llmin(height - launcherBottom - (mFirmament ?
            llmin(height-mKeyStrip.mBottom+8, llmax(76,height-launcherBottom-210)):76), 400);
        const S32 x = (width - launcherWidth) / 2;
        mDrawer = LLRect(x, launcherBottom + launcherHeight, x + launcherWidth, launcherBottom);
        place(mClose, LLRect(mDrawer.mRight - 38, mDrawer.mTop - 14, mDrawer.mRight - 10, mDrawer.mTop - 42), true);
        mInput->setShape(LLRect(mDrawer.mLeft + 16, mDrawer.mTop - 12, mDrawer.mRight - 48, mDrawer.mTop - 44));
    }
    mInput->setVisible(field);
    for(auto* row:mRows)
    {
        row->setHAlign(wheel?LLFontGL::HCENTER:LLFontGL::LEFT);
        row->setLeftHPad(wheel?0:40);
    }
    mInput->setTextPadding(field&&!wheel?28:0,0);
    for(S32 i=0;i<ROW_COUNT;++i)
    {
        LLRect rect;
        if(wheel)
        {
            const F32 a=F_PI/2.f-(F32(mWedge)+(F32(i)-F32(active-1)*.5f)*.47f)*F_PI/4.f;
            const S32 actionX=llclamp(originX+ll_round(wheelRadius*.92f*std::cos(a)),51,width-51);
            rect=centered(actionX,originY+ll_round(wheelRadius*.92f*std::sin(a)),100,22);
        }
        else if(drawer)
        {
            const S32 y=mDrawer.mTop-42-offset-(field?34:0)-i*rowHeight;
            rect=LLRect(mDrawer.mLeft+10,y,mDrawer.mRight-10,y-rowHeight+2);
        }
        place(mRows[i],rect,(wheel||drawer)&&bool(mRowActions[i]));
    }
}

void Orbit::refreshPins()
{
    std::array<Pin,PIN_COUNT> next;
    S32 count=0;
    const LLVector3d origin=gAgent.getPositionGlobal();
    auto add=[&](const std::string& name,const LLVector3d& point){
        if(name.empty()||count>=PIN_COUNT)return;
        const LLVector3d offset=point-origin;
        const F32 distance=F32(offset.length());
        if(!std::isfinite(distance)||distance>512.f||distance<.5f)return;
        const F32 heading=std::atan2(F32(offset.mdV[0]),F32(offset.mdV[1]))/DEG;
        next[count++]={heading,name,name+" · "+std::to_string(ll_round(distance))+" m"};
    };
    LLVector3d home;
    if(gAgent.getHomePosGlobal(&home)&&LLWorld::getInstance()->getRegionFromPosGlobal(home)==gAgent.getRegion())add("Home",home);
    if(gSavedSettings.getBOOL("RPOrbitFriends"))
    {
        uuid_vec_t ids;
        std::vector<LLVector3d> positions;
        LLWorld::getInstance()->getAvatars(&ids,&positions,origin,96.f);
        auto& tracker=LLAvatarTracker::instance();
        for(size_t i=0;i<ids.size()&&i<positions.size()&&count<3;++i)
        {
            const auto& id=ids[i];
            const auto* buddy=tracker.getBuddyInfo(id);
            if(!buddy||!buddy->isOnline()||!buddy->isRightGrantedFrom(LLRelationship::GRANT_MAP_LOCATION)
                ||LLMuteList::getInstance()->isMuted(id)
                ||LLWorld::getInstance()->getRegionFromPosGlobal(positions[i])!=gAgent.getRegion())continue;
            LLAvatarName name;
            if(LLAvatarNameCache::get(id,&name))add(name.getDisplayName(),positions[i]);
        }
    }
    const LLSD zone=AurexaRPZones::current();
    const LLSD points=zone["points"];
    if(points.isArray()&&points.size()>0&&gAgent.getRegion()&&AurexaRPZones::contains(zone["type"].asString()))
    {
        const LLSD point=points[0];
        if(point.isArray()&&point.size()>=3)
        {
            LLVector3 local(F32(point[0].asReal()),F32(point[1].asReal()),F32(point[2].asReal()));
            add(zone["name"].asString(),gAgent.getRegion()->getPosGlobalFromRegion(local));
        }
    }
    for(S32 i=0;i<llmin(SLOT_COUNT,S32(mFavorites.size()))&&count<PIN_COUNT;++i)
    {
        const auto& item=mFavorites[i];
        auto* landmark=gLandmarkList.getAsset(item->getAssetUUID());
        LLVector3d point;
        if(landmark&&landmark->getGlobalPos(point)&&LLWorld::getInstance()->getRegionFromPosGlobal(point)==gAgent.getRegion())
            add(item->getName(),point);
    }
    for(S32 i=0;i<count;++i)
    {
        label(mPinButtons[i],next[i].label);
        mPinButtons[i]->setToolTip(next[i].tip);
    }
    mPins=std::move(next);
    if(mPinCount!=count){mPinCount=count;mLayoutDirty=true;}
}

void Orbit::snapshot()
{
    LL_PROFILE_ZONE_NAMED("Orbit HUD data refresh");
    if (mHudDebug)
    {
        mHudMetrics.set(llformat("Update %.2f ms   Draw %.2f ms   Layouts %d", mHudTickMs, mHudDrawMs, mLayoutPasses));
        mLayoutPasses = 0;
    }
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const auto* region=gAgent.getRegion();
    const auto* parcelMgr=LLViewerParcelMgr::getInstance();
    const auto* parcel=parcelMgr->getAgentParcel();
    if (mPage == Page::Notifications && mGoToClipboardRevision != LLAeloGoTo::clipboardRevision())
        rebuild();
    const bool rlvActive = AurexaRLV::active();
    if (rlvActive != mRlvActive)
    {
        mRlvActive = rlvActive;
        mLayoutDirty = true;
    }
    const S32 salePrice = LLAeloLandEstate::available() && parcel && parcel->getLocalID() > 0 &&
        parcel->getForSale() ? parcel->getSalePrice() : -1;
    if (salePrice != mParcelSalePrice)
    {
        mParcelSalePrice = salePrice;
        if (salePrice >= 0) label(mParcelSale, "For sale · L$" + std::to_string(salePrice));
        mLayoutDirty = true;
    }
    if(region)
    {
        const S32 parcelID=parcelMgr->getAgentParcelId();
        if(region->getRegionID()!=mRegionID||parcelID!=mParcelID)
        {
            if(mRegionID.notNull()&&gSavedSettings.getBOOL("RPOrbitArrival"))mArrivalUntil=now+3.;
            mDomeUntil=now+3.;
            mRegionID=region->getRegionID();
            mParcelID=parcelID;
        }
        const bool hiddenLocation=(mMeridian || mSidekick || AeloNativePremium::isSidekick(AurexaGlass::premiumStyle())) &&
            AurexaRLV::blocked("showloc");
        mRegion=hiddenLocation ? "Location hidden" : region->getName();
        mParcel=hiddenLocation ? "" : parcelMgr->getAgentParcelName();
        mRegionAccess=LLViewerRegion::accessToShortString(region->getSimAccess());
        if(mRegionAccess=="PG")mRegionAccess="G";
        else if(mRegionAccess=="U")mRegionAccess="?";
        if(parcel)
        {
            const bool scripts=(parcel->getAllowOtherScripts()||
                (parcel->getAllowGroupScripts()&&parcel->getGroupID().notNull()&&parcel->getGroupID()==gAgent.getGroupID()))&&
                !region->getRegionFlag(REGION_FLAGS_SKIP_SCRIPTS)&&!region->getRegionFlag(REGION_FLAGS_ESTATE_SKIP_SCRIPTS);
            const bool push=parcel->getRestrictPushObject()||region->getRegionFlag(REGION_FLAGS_RESTRICT_PUSHOBJECT);
            mParcelFlags=std::string("Fly ")+(parcelMgr->allowAgentFly(region,parcel)?"✓":"×")+
                "   Scripts "+(scripts?"✓":"×")+"   Voice "+(parcelMgr->allowAgentVoice(region,parcel)?"✓":"×")+
                "   Build "+(parcelMgr->allowAgentBuild()?"✓":"×")+"   Push "+(!push?"✓":"×");
            // Halo shows the parcel's limits at a glance, beside its name.
            mParcelLimits.clear();
            const auto limit = [this](bool restricted, const char* text)
            { if (restricted) mParcelLimits += (mParcelLimits.empty() ? "" : " · ") + std::string(text); };
            limit(!parcelMgr->allowAgentFly(region, parcel), "no fly");
            limit(!parcelMgr->allowAgentBuild(), "no build");
            limit(!scripts, "no scripts");
            limit(!parcelMgr->allowAgentVoice(region, parcel), "no voice");
            limit(push, "no push");
        }
        mDome->setToolTip(mRegion+" · "+mParcel+" · "+mRegionAccess+"\n"+mParcelFlags);
    }

    if (gSavedSettings.getBOOL("RPOrbitAdaptToSky"))
    {
        const auto& sky = LLEnvironment::instance().getCurrentSky();
        mNightSurface = sky ? llclamp(-sky->getSunDirection().mV[VZ] * 5.f + .35f, 0.f, 1.f) : 0.f;
    }
    else
    {
        mNightSurface = 0.f;
    }
    AeloWallet::tick();
    const bool hide=gSavedSettings.getBOOL("ObscureBalanceInStatusBar");
    if(gStatusBar)
    {
        const S32 value=gStatusBar->getBalance();
        if(mBalanceReady&&value!=mBalance)
        {
            mPriorBalance=mShownBalance;
            mBalanceSince=now;
        }
        if(!mBalanceReady)mShownBalance=value;
        mBalance=value;
        mBalanceReady=true;
    }
    mBalanceDelta=AeloWallet::change();
    mDeltaLabel=mBalanceDelta?AeloWallet::amount(mBalanceDelta):std::string();
    mGauges[0]->setToolTip(std::string(hide?"Balance hidden · Buy L$":"Grid balance · Buy L$"));

    LLSD substitutions;
    substitutions["datetime"]=S32(time_corrected());
    mClock=gSavedSettings.getBOOL("Use24HourClock")?
        "[hour, datetime, slt]:[min, datetime, slt] SLT":"[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
    std::string hour="[hour, datetime, slt]", minute="[min, datetime, slt]";
    LLStringUtil::format(mClock,substitutions);
    LLStringUtil::format(hour,substitutions);
    LLStringUtil::format(minute,substitutions);
    LLStringUtil::convertToS32(hour,mHour);
    LLStringUtil::convertToS32(minute,mMinute);
    mGauges[1]->setToolTip(mClock+(mMeridian?" · Meridian time and environment":" · Environment"));

    auto& frames=LLTrace::get_frame_recording();
    mFPS=ll_round(F32(frames.getPeriodMeanPerSec(LLStatViewer::FPS)));
    if (!gSavedSettings.getBOOL("RPOrbitAdaptiveEffects"))
    {
        mLightEffects = false;
        mSlowSamples = mFastSamples = 0;
    }
    else if (mFPS > 0 && mFPS < 22)
    {
        mFastSamples = 0;
        mSlowSamples = llmin(3, mSlowSamples + 1);
        if (mSlowSamples == 3) mLightEffects = true;
    }
    else if (mFPS >= 28)
    {
        mSlowSamples = 0;
        mFastSamples = llmin(6, mFastSamples + 1);
        if (mFastSamples == 6) mLightEffects = false;
    }
    mPing=ll_round(F32(frames.getPeriodMean(LLStatViewer::SIM_PING).value()));
    mBandwidth=ll_round(F32(frames.getPeriodMeanPerSec(LLStatViewer::ACTIVE_MESSAGE_DATA_RECEIVED).value())*8.f/1000.f);
    mPerfLabel=mFPS<=0?"Sampling":mFPS<20||mPing>350?"Poor":mFPS<30||mPing>200?"Busy":"Stable";
    mGauges[2]->setToolTip(mPerfLabel+" · "+std::to_string(mFPS)+" FPS · "+std::to_string(mPing)+" ms");

    const auto previous = mCounts;
    const bool center = RPTopBar::notificationCenter();
    const S32 im = gIMMgr && (!center || noticePreference(0) < 3) ? gIMMgr->getNumberOfUnreadIM() : 0;
    const bool contextEnabled = contextualNotices();
    // A name behind a link in a notice arrived: its lines are redone with it.
    const unsigned links = AeloLinkText::changed();
    if (mSidekick && mUnreadIMs>=0 && im>mUnreadIMs && !gAgent.isDoNotDisturb())
        mBotMailUntil = now+4.;
    if (im!=mUnreadIMs) mBotUnread.set(RPTopBarPolicy::unreadBadge(im));
    if (im != mUnreadIMs || mWasNoticeCenter != center || mContextEnabled != contextEnabled || links != mLinkNames) mNoticesDirty = true;
    mLinkNames = links;
    mContextEnabled = contextEnabled;
    mWasNoticeCenter = center;
    mUnreadIMs = im;
    if (mNoticesDirty || !mNoticeChanges.connected())
    {
        mNoticesDirty = false;
        mNoticeLayoutDirty = true;
        mCounts.fill(0);
        mNewestContextNotice.fill(LLUUID::null);
        for (auto& entries : mNoticeItems) entries.clear();
        mCurrentNotices.clear();
        mCounts[0] = im;
        std::array<LLNotificationPtr, noticeNames.size()> newest{};
        if (auto channel = LLNotifications::instance().getChannel("Unique"))
        {
            channel->forEachNotification([&](const LLNotificationPtr& notice) {
                if (!notice || !notice->isActive() || LLNotificationsUI::LLHandlerUtil::isCompletedTeleportOffer(notice)) return;
                const auto name = lowercase(notice->getName());
                S32 group = noticeCategory(name);
                if (group == 0 || (center && noticePreference(group) >= 3)) return;
                if (!center && group == 6) group = 3;
                if (center) mCurrentNotices.insert(notice->getID());
                if (center && isNoticeRead(notice->getID())) return;
                ++mCounts[group];
                if (contextEnabled && (!newest[group] || newest[group]->getDate() <= notice->getDate()))
                    newest[group] = notice;
                const bool preview = contextEnabled && mContextNotices[group];
                if (!preview && (mPage != Page::NoticeGroup || mNoticeGroup != group)) return;
                auto& entries = mNoticeItems[group];
                if (entries.size() < 5)
                {
                    std::string message = AeloChatHeads::withoutNoLink(AeloFramePolicy::systemDisplay(AeloLinkText::readable(notice->getMessage())));
                    LLStringUtil::replaceChar(message, '\n', ' ');
                    if (!message.empty()) entries.push_back({notice->getID(), std::move(message)});
                }
            });
        }
        for (auto it = mReadNotices.begin(); it != mReadNotices.end();)
            if (!mCurrentNotices.count(*it)) it = mReadNotices.erase(it);
            else ++it;
        for (S32 i = 0; i < S32(mCounts.size()); ++i)
        {
            if (newest[i]) mNewestContextNotice[i] = newest[i]->getID();
            mNoticeLines[i] = std::string(noticeNames[i]) + " · " + std::to_string(mCounts[i]);
            if (mCounts[i] > previous[i]) mContextAt[i] = now;
            if (auto* button = mContextNotices[i])
            {
                if (newest[i]) mContextPreview[i] = AeloChatHeads::withoutNoLink(AeloFramePolicy::systemDisplay(AeloLinkText::readable(newest[i]->getMessage())));
                else mContextPreview[i] = mNoticeItems[i].empty() ? mNoticeLines[i] : mNoticeItems[i].back().label;
                LLStringUtil::replaceChar(mContextPreview[i], '\n', ' ');
                button->setToolTip(mContextPreview[i]);
                mPreviewLabelDirty[i] = true;
            }
            if (i > 0)
                refreshNoticePicture(i, newest[i]);
        }
        if (mPage == Page::NoticeGroup) rebuild();
    }
    S32 count = 0;
    for (S32 groupCount : mCounts) count += groupCount;
    mPerfLines={std::to_string(mFPS)+" FPS",std::to_string(mPing)+" ms region ping",
        mLightEffects ? "Reduced HUD effects" : std::to_string(mBandwidth)+" kb/s received"};
    if(count>mNoticeCount&&!gAgent.isDoNotDisturb()) mNoticeSince=now;
    if(previous!=mCounts&&mPage==Page::Notifications)rebuild();
    mNoticeCount=count;
    mNoticeBadge=RPTopBarPolicy::unreadBadge(count);
    std::string alertTip=mNoticeBadge.empty()?"Notifications":mNoticeBadge+" unread or active notifications";
    if (mIllustratedHeader.theme || mOrbitThemeBar || mSidekick) alertTip+=" · Right-click for status and sound";
    mGauges[3]->setToolTip(alertTip);
    mVoiceKey->setToolTip(std::string(!LLVoiceClient::getInstance()->voiceEnabled() ? "Voice is off \xC2\xB7 Click for voice controls" :
        voiceOn() ? "You can be heard \xC2\xB7 Right-click for voice controls" : "Talk \xC2\xB7 Right-click for voice controls"));

    LLAvatarName name;
    const auto status=gAgent.isDoNotDisturb()?"Do Not Disturb":gAgent.getAFK()?"Away":mCreating?"Creating":"Available";
    const bool haveName=LLAvatarNameCache::get(gAgentID,&name);
    mBarName.set(haveName?name.getDisplayName():"Profile");
    mBarAlerts.set(mNoticeBadge.empty()?"Alerts":"Alerts ("+mNoticeBadge+")");
    mProfileTip=haveName?name.getDisplayName()+" · "+status:std::string(status);
    const auto activity=RPSocial::profileActivity(gAgentID);
    if(activity)mProfileTip+=" · "+activity.title;
    mProfileCaption.set(mProfileTip);
    for (S32 dock = 0; dock < S32(mDockNames.size()); ++dock)
        for (S32 i = 0; i < TOOL_SLOTS && i < S32(mDockNames[dock].size()); ++i)
            mDockButtons[dock][i]->setEnabled(toolEnabled(mDockNames[dock][i], mDockButtons[dock][i]));
    mBadge=RPSocial::primaryBadge(gAgentID,RPSocial::BadgePlacement::Profile);
    const auto* iconID=LLAvatarIconIDCache::getInstance()->get(gAgentID);
    if(iconID&&*iconID!=mImageID)
    {
        mImageID=*iconID;
        mImage=mImageID.notNull()?LLViewerTextureManager::getFetchedTexture(mImageID,FTT_DEFAULT,true,LLGLTexture::BOOST_UI):nullptr;
    }
    if(mImage)mImage->addTextureStats(4096.f);
    const auto style=gSavedSettings.getString("RPOrbitStyle");
    const auto& palette=AurexaThemePalette::current();
    mStyle=style=="Holo"?1:style=="Soft Orb"?2:style=="Arcane"?0:
        palette.frameStyle=="block"?1:palette.frameStyle=="organic"?2:0;
}

void Orbit::markNoticesRead()
{
    mReadNotices = mCurrentNotices;
    ++mPictureNoticeRevision;
    mNoticesDirty = true;
    mNextSnapshot = 0.;
}

void Orbit::markNoticeRead(const LLUUID& id)
{
    if (id.isNull() || !mReadNotices.insert(id).second) return;
    ++mPictureNoticeRevision;
    mNoticesDirty = true;
    mNextSnapshot = 0.;
}

void Orbit::refreshNoticePicture(S32 category, const LLNotificationPtr& notice)
{
    auto& picture = mNoticePictures[category];
    if (!notice || !pictureNotices())
    {
        picture = {};
        return;
    }
    const bool changed = picture.event != notice->getID();
    picture.event = notice->getID();
    if (changed) picture.kind = notice->getName();
    const auto& payload = notice->getPayload();
    const auto& parts = notice->getSubstitutions();
    picture.group = category == 1 || (category == 8 && payload["payer_is_group"].asBoolean());
    picture.source = category == 1 ? payload["group_id"].asUUID() :
        (category == 2 || category == 6 || category == 8) ? payload["from_id"].asUUID() : LLUUID::null;
    const auto* money = category == 8 ? AeloWallet::find(payload["transaction"].asUUID()) : nullptr;
    if (money) { picture.source = money->who; picture.group = money->group; }
    if (picture.source.notNull() && LLMuteList::getInstance()->isMuted(picture.source))
    {
        picture = {};
        return;
    }
    std::string title = noticeNames[category];
    if (picture.source.notNull() && !picture.group)
    {
        LLAvatarName name;
        if (LLAvatarNameCache::get(picture.source, &name)) title = name.getDisplayName();
        if (changed && mNoticePortraitLoaders[category])
            mNoticePortraitLoaders[category]->setValue(picture.source);
    }
    else if (picture.source.notNull() && picture.group)
    {
        auto* manager = LLGroupMgr::getInstance();
        const auto* info = manager->getGroupData(picture.source);
        if (info && !info->mName.empty()) title = info->mName;
        else if (changed) manager->sendGroupPropertiesRequest(picture.source);
    }
    picture.name.set(AeloFramePolicy::systemDisplay(title));
    picture.initial = picture.name.wide.substr(0,1);
    std::string detail = parts["MESSAGE"].asString();
    if (category == 1 && detail.empty()) detail = payload["message"].asString();
    if (category == 8 && notice->getName() == "PaymentReceived" && payload["received_amount"].asInteger() > 0)
        detail = "+L$" + std::to_string(payload["received_amount"].asInteger());
    if (money && !money->failed) detail = AeloWallet::amount(money->amount);
    if (detail.empty()) detail = notice->getMessage();
    detail = AeloChatHeads::withoutNoLink(AeloLinkText::readable(detail));
    LLStringUtil::replaceChar(detail, '\n', ' ');
    LLStringUtil::replaceChar(detail, '\r', ' ');
    picture.detail.set(AeloFramePolicy::systemDisplay(utf8str_truncate(detail,240)));
}

bool Orbit::isActionableNotice(S32 category) const
{
    const auto& kind = mNoticePictures[category].kind;
    return kind=="OfferFriendship" || kind=="OfferFriendshipNoMessage" ||
        kind=="TeleportOffered" || kind=="JoinGroup";
}

bool Orbit::respondToNotice(S32 category, bool positive)
{
    if (category <= 0 || category >= S32(mNoticePictures.size())) return false;
    const auto id = mNoticePictures[category].event;
    if (id.isNull() || RPTopBar::suppressNotificationPopups()) return false;
    const auto notice = LLNotifications::instance().find(id);
    const auto& source = mNoticePictures[category].source;
    if (!notice || !notice->isActive() || isNoticeRead(id) ||
        (source.notNull() && LLMuteList::getInstance()->isMuted(source))) return false;
    const auto& name = notice->getName();
    std::string option;
    if (name == "OfferFriendship" || name == "OfferFriendshipNoMessage") option = positive ? "Accept" : "Decline";
    else if (name == "TeleportOffered") option = positive ? "Teleport" : "Cancel";
    else if (name == "JoinGroup") option = positive ? "Join" : "Decline";
    else return false;
    const auto form = notice->getForm();
    if (!form || !form->getElement(option).isMap() || !form->getElementEnabled(option)) return false;
    auto answer = notice->getResponseTemplate();
    answer[option] = true;
    notice->respond(answer);
    if (!notice->isActive() || LLNotificationsUI::LLHandlerUtil::isCompletedTeleportOffer(notice))
        markNoticeRead(id);
    return true;
}

void Orbit::receiveMessageNotice(const LLSD& event)
{
    if (AeloVesper::hold(event)) return;
    if (!pictureNotices() || !contextualNotices() || !mMessagePortrait ||
        RPTopBar::suppressNotificationPopups() || event["is_region_msg"].asBoolean() ||
        event["participant_unread"].asInteger() <= 0) return;
    const LLUUID sender=event["from_id"].asUUID();
    if (sender.isNull() || sender==gAgentID || LLMuteList::getInstance()->isMuted(sender)) return;
    const LLUUID session=event["session_id"].asUUID();
    const auto* im=LLIMModel::instance().findIMSession(session);
    if (!im || (!im->isP2PSessionType() && !im->isGroupSessionType())) return;
    const S32 group = im->isGroupSessionType() ? 1 : 0;
    if (noticePreference(group) >= 3 ||
        (group == 1 && LLMuteList::getInstance()->isMuted(session))) return;
    auto& message=mMessageNotices[group];
    const bool changed=message.session!=session || message.avatar!=gAgentID;
    message.session=session;
    message.sender=sender;
    message.avatar=gAgentID;
    message.typingUntil=0.;
    LLAvatarName name;
    std::string display=group == 1 ? im->mName :
        LLAvatarNameCache::get(sender,&name) ? name.getDisplayName() : event["from"].asString();
    display=AeloFramePolicy::systemDisplay(display);
    if (display.empty()) display=group == 1 ? "Group chat" : "Message";
    message.name.set(display);
    message.monogram=message.name.wide.substr(0,1);
    std::string snippet=AeloFramePolicy::systemDisplay(AeloChatHeads::withoutNoLink(AeloLinkText::readable(event["message"].asString())));
    LLStringUtil::replaceChar(snippet,'\n',' ');
    LLStringUtil::replaceChar(snippet,'\r',' ');
    message.snippet.set(utf8str_truncate(snippet,256));
    if (changed)
    {
        if (group==0) mMessagePortrait->setValue(sender);
        else if (!LLGroupMgr::getInstance()->getGroupData(session)) LLGroupMgr::getInstance()->sendGroupPropertiesRequest(session);
    }
    mContextAt[group]=LLFrameTimer::getElapsedSeconds();
    mNoticesDirty=true;
    mNoticeLayoutDirty=true;
}

void Orbit::noticeTyping(const LLUUID& session, const LLUUID& sender, bool typing)
{
    auto& message=mMessageNotices[0];
    if (message.avatar != gAgentID || message.session != session || message.sender != sender ||
        LLMuteList::getInstance()->isMuted(sender,LLMute::flagTextChat)) return;
    message.typingUntil=typing ? F64(LLFrameTimer::getElapsedSeconds())+6. : 0.;
    mNoticeLayoutDirty=true;
}

void Orbit::openContextNotice(S32 group)
{
    if (pictureNotices() && group < 2)
    {
        const auto& message=mMessageNotices[group];
        const auto* session=LLIMModel::instance().findIMSession(message.session);
        if (message.avatar==gAgentID && message.session.notNull() &&
            session && session->mParticipantUnreadMessageCount>0 &&
            !LLMuteList::getInstance()->isMuted(message.sender) &&
            (group==0 || !LLMuteList::getInstance()->isMuted(message.session)) &&
            allowsPictureNotice(group, group == 0 ? message.sender : message.session))
        {
            show(Page::None);
            if (auto* floater = LLFloaterIMSession::show(message.session))
            {
                floater->setFocus(true);
                return;
            }
        }
    }
    if (group == 0) { openFloater("im_container"); return; }
    if (group == 8)
    {
        if (haloLayout() && mBar) { show(Page::Notifications); mNoticeTab = 1; return; }
        mNoticeGroup = group;
        show(Page::NoticeGroup);
        return;
    }
    openNotice(mNewestContextNotice[group]);
}

void Orbit::openNotice(const LLUUID& id)
{
    using namespace LLNotificationsUI;
    show(Page::None);
    const auto notice = id.notNull() ? LLNotifications::instance().find(id) : LLNotificationPtr{};
    if (notice && notice->isActive() && !LLHandlerUtil::isCompletedTeleportOffer(notice))
    {
        auto* channel = dynamic_cast<LLScreenChannel*>(
            LLChannelManager::getInstance()->findChannelByID(NOTIFICATION_CHANNEL_UUID));
        const LLUUID sender = notice->getPayload()["from_id"].asUUID();
        if (channel && channel->getToastByNotificationID(id) &&
            LLFloaterReg::showInstance("inspect_toast", LLSD(id), true))
        {
            markNoticeRead(id);
            return;
        }
        if (sender.notNull() && notice->canLogToIM() && notice->hasFormElements() &&
            notice->getType() == "offer")
        {
            if (auto* floater = LLFloaterIMSession::show(LLIMMgr::computeSessionID(IM_NOTHING_SPECIAL, sender)))
            {
                floater->setFocus(true);
                markNoticeRead(id);
                return;
            }
        }
    }
    if (LLFloaterReg::showInstance("notification_well_window", LLSD(), true) && notice && !notice->hasFormElements())
        markNoticeRead(id);
}

void Orbit::layoutNoticeBubbles(F64 now, bool covered)
{
    using RPHudLayout::Bounds;
    const bool hasGroupChat = pictureNotices() && mMessageNotices[1].avatar==gAgentID && mMessageNotices[1].session.notNull();
    if ((haloLayout() && mBar) || !contextualNotices() || mEditingTools || mIdle || !gFocusMgr.getAppHasFocus() ||
        (mNoticeCount == 0 && !hasGroupChat) || RPTopBar::suppressNotificationPopups())
    {
        for (auto* bubble : mContextNotices) if (bubble && bubble->getVisible()) bubble->setVisible(false);
        mPictureNoticeMore->setVisible(false);
        if (std::any_of(mPresentedNoticeIds.begin(), mPresentedNoticeIds.end(), [](const LLUUID& id) { return id.notNull(); }))
        {
            mPresentedNoticeIds.fill(LLUUID::null);
            ++mPictureNoticeRevision;
        }
        mNoticeLayoutDirty = true;
        return;
    }
    U64 input = covered ? 1 : 0;
    for (S32 i = 0; i < S32(mContextNotices.size()); ++i)
        if (auto* bubble = mContextNotices[i])
            input = (input << 3) | (now - mContextAt[i] < 3. || now < mContextHoldUntil[i] ? 1 : 0) |
                (bubble->hasFocus() ? 2 : 0) | (noticePreference(i) < 2 ? 4 : 0);
    if (!mNoticeLayoutDirty && mNoticeLayoutInput == input &&
        mLastNoticeMouse.mX == mMouse.mX && mLastNoticeMouse.mY == mMouse.mY) return;
    mNoticeLayoutDirty = false;
    mNoticeLayoutInput = input;
    mLastNoticeMouse = mMouse;
    const auto bounds = [](const LLRect& area) {
        return Bounds{area.mLeft, area.mBottom, area.mRight, area.mTop};
    };
    const int w = getRect().getWidth(), h = getRect().getHeight();
    const Bounds safe{8, 8, w - 8, h - 8};
    std::array<Bounds, 13 + noticeNames.size()+1> taken{};
    taken[0] = bounds(mCompass);
    taken[1] = mManaged.actions;
    // The reserved zone is wide on large displays. Only its leading cards
    // occupy the top at rest; reserve their full configured stack.
    taken[2] = mNoticeZone;
    taken[3] = {w / 3, h / 3, 2 * w / 3, 2 * h / 3};
    for (size_t i = 0; i < 5; ++i)
        if (mGauges[i]->getVisible()) taken[4 + i] = bounds(mGauges[i]->getRect());
    const auto extent = [&](const auto& buttons) {
        LLRect area;
        for (const auto* button : buttons)
        {
            if (!button->getVisible()) continue;
            if (area.isEmpty()) area = button->getRect();
            else area.unionWith(button->getRect());
        }
        return bounds(area);
    };
    taken[9] = mSidekick ? bounds(mBotBounds) : extent(mRail);
    taken[10] = extent(mDockButtons[0]);
    taken[11] = extent(mDockButtons[1]);
    taken[12] = extent(std::array{mVoiceKey,mAudioMute,mAudioMixer,mSettingsKey});
    if (mNoticeMore->getVisible()) taken[13] = bounds(mNoticeMore->getRect());
    const auto tool = [&](std::string_view name) -> LLButton* {
        for (size_t dock = 0; dock < mDockNames.size(); ++dock)
            for (int i = 0; i < mDockVisible[dock] && i < S32(mDockNames[dock].size()); ++i)
                if (mDockNames[dock][i] == name && mDockButtons[dock][i]->getVisible())
                    return mDockButtons[dock][i];
        return nullptr;
    };
    const auto targetFor = [&](int group) -> LLButton* {
        switch (group)
        {
        case 0: if (auto* chat = tool("chat")) return chat; return tool("communicate");
        case 1: if (auto* groups = tool("groups")) return groups; return tool("people");
        case 2: if (auto* people = tool("people")) return people; return mRail[4];
        case 3: return mGauges[3]->getVisible() ? mGauges[3] : mGauges[4];
        case 4: if (auto* shop = tool("aurexa_shop")) return shop; return mGauges[3];
        case 5: if (auto* watch = tool("aelo_watch_together")) return watch; return mGauges[3];
        case 6: if (auto* map = tool("map")) return map; return mRail[6];
        case 7: if (auto* inventory = tool("inventory")) return inventory; return mRail[5];
        case 8: return mGauges[0];
        default: return nullptr;
        }
    };
    size_t used = 14;
    std::array<LLUUID, noticeNames.size()> represented{};
    mShowingMessagePicture.fill(false);
    S32 expandedCount=0, overflow=0;
    const S32 cap=llclamp(gSavedSettings.getS32("AeloPictureNoticeLimit"),1,6);
    for (int group = 0; group < S32(mContextNotices.size()); ++group)
    {
        auto* bubble = mContextNotices[group];
        if (!bubble) continue;
        if (mBar)
        {
            bubble->setVisible(false);
            continue;
        }
        const auto* session = pictureNotices() && group < 2 && mMessageNotices[group].session.notNull()
            ? LLIMModel::instance().findIMSession(mMessageNotices[group].session) : nullptr;
        const bool hasMessage = session && session->mParticipantUnreadMessageCount>0 &&
            mMessageNotices[group].avatar == gAgentID &&
            !LLMuteList::getInstance()->isMuted(mMessageNotices[group].sender) &&
            (group==0 || !LLMuteList::getInstance()->isMuted(mMessageNotices[group].session)) &&
            allowsPictureNotice(group, group == 0 ? mMessageNotices[group].sender : mMessageNotices[group].session);
        auto* anchor = ((mCounts[group] > 0 && noticePreference(group) < 3) || hasMessage) ? targetFor(group) : nullptr;
        if (!anchor || !anchor->getVisible())
        {
            bubble->setVisible(false);
            continue;
        }
        const bool hover = !covered && (anchor->getRect().pointInRect(mMouse.mX, mMouse.mY) ||
            (bubble->getVisible() && bubble->getRect().pointInRect(mMouse.mX, mMouse.mY)));
        if (group>=3 && group<=5 && !pictureNotices())
        {
            bubble->setVisible(false);
            continue;
        }
        if (hover || bubble->hasFocus()) mContextHoldUntil[group] = now+1.5;
        const bool wantsWide = (now - mContextAt[group] < 3. || now < mContextHoldUntil[group] ||
            hover || bubble->hasFocus() || mPressedNotice == group) && (noticePreference(group)<2 || hasMessage);
        const bool hasPicture = hasMessage || (pictureNotices() && mNoticePictures[group].event.notNull());
        const bool canExpand = !hasPicture || expandedCount<cap || hover || bubble->hasFocus() || mPressedNotice == group;
        const bool expanded = wantsWide && canExpand && mContextDismissedAt[group]<=mContextAt[group];
        if (wantsWide && !canExpand) ++overflow;
        const auto target = bounds(anchor->getRect());
        const bool showActions = expanded && hasPicture && !hasMessage && isActionableNotice(group) &&
            (hover || bubble->hasFocus() || mPressedNotice == group);
        auto where = RPHudLayout::noticeBubble(safe, target, expanded ? (hasPicture ? 205 : 186) : 30,
            showActions ? 64 : expanded && hasPicture ? 38 : 25, taken);
        if (expanded && where.width() == 0)
            where = RPHudLayout::noticeBubble(safe, target, 30, 25, taken);
        const bool wide = where.width() > 30;
        if (hasPicture && wide) ++expandedCount;
        const bool picture = hasPicture && wide;
        const S32 unread = hasMessage ? session->mParticipantUnreadMessageCount : mCounts[group];
        const S32 signature = picture ? -1000 - llmin(unread,100) : wide ? -llmin(unread,100) : llmin(unread,100);
        if (mContextLabels[group] != signature || mPreviewLabelDirty[group])
        {
            mContextLabels[group] = signature;
            mPreviewLabelDirty[group] = false;
            const auto count = RPTopBarPolicy::unreadBadge(unread);
            if (picture) label(bubble, "");
            else label(bubble, wide ? count + " · " + mContextPreview[group] : count);
        }
        if (picture && hasMessage)
        {
            mShowingMessagePicture[group] = true;
            mMessageNoticeCounts[group].set(RPTopBarPolicy::unreadBadge(unread));
            bubble->setToolTip(mMessageNotices[group].name.value + " · " + noticeNames[group]);
        }
        else if (picture)
        {
            auto& card = mNoticePictures[group];
            card.count.set(RPTopBarPolicy::unreadBadge(unread));
            bubble->setToolTip(card.name.value + " · " + noticeNames[group] +
                (isActionableNotice(group) ? " · Enter to open · Shift+Enter to accept · Delete to decline" : ""));
        }
        const bool visible = where.width() > 0;
        if (visible) taken[used++] = where;
        if (visible && hasPicture && !hasMessage) represented[group] = mNoticePictures[group].event;
        place(bubble, rect(where), visible);
    }
    if (mBar) mPictureNoticeMore->setVisible(false);
    if (overflow>0 && pictureNotices() && !mBar)
    {
        const auto* bell=mGauges[3]->getVisible() ? mGauges[3] : mGauges[4];
        const auto where=RPHudLayout::noticeBubble(safe,bounds(bell->getRect()),74,25,taken);
        label(mPictureNoticeMore,"+"+std::to_string(overflow)+" more");
        place(mPictureNoticeMore,rect(where),where.width()>0);
    }
    else mPictureNoticeMore->setVisible(false);
    if (represented != mPresentedNoticeIds)
    {
        mPresentedNoticeIds = represented;
        ++mPictureNoticeRevision;
    }
}

bool Orbit::hasPictureNotice(const LLUUID& notification) const
{
    return notification.notNull() && pictureNotices() &&
        std::find(mPresentedNoticeIds.begin(), mPresentedNoticeIds.end(), notification) != mPresentedNoticeIds.end();
}

LLRect Orbit::nativeNoticeBounds() const
{
    LLRect bounds = rect(mNoticeZone);
    LLRect screen;
    localRectToScreen(bounds, &screen);
    return screen;
}

void Orbit::setNoticeOverflow(int count, int screenBottom)
{
    if (mMoreCount != count)
    {
        mMoreCount = count;
        if (count > 0) label(mNoticeMore, "+" + std::to_string(count) + " more");
    }
    if (count == 0 || mNoticeZone.width() < 112 || mNoticeZone.height() < 26)
    {
        mNoticeMore->setVisible(false);
        return;
    }
    S32 x, y;
    screenPointToLocal(0, screenBottom, &x, &y);
    const S32 top = llclamp(y, mNoticeZone.bottom + 26, mNoticeZone.top);
    place(mNoticeMore, LLRect(mNoticeZone.right - 112, top, mNoticeZone.right, top - 26), true);
}

void Orbit::refreshCaptions()
{
    mRegionCaption.set(mRegion);
    mParcelCaption.set(mParcel);
    mAccessCaption.set(mRegionAccess);
    mFlagsCaption.set(mParcelFlags);
    mHaloParcelCaption.set(mParcelLimits.empty() ? mParcel : mParcel + " · " + mParcelLimits);
    mClockCaption.set(mClock);
    mShortClock.set(std::string_view(mClock).substr(0,mClock.find(" SLT")));
    if (AurexaRP::active())
    {
        // Life-sim captions: where you are, the room you are in, and the day.
        mRPPlace.set(mParcel.empty() ? mRegion : mParcel);
        const auto room = AurexaRPObjects::room();
        mRPRoom.set(AurexaRPObjects::homeHere() ? (room.empty() ? std::string("Home") : "Home · " + room)
                                                 : std::string("Roleplay"));
        const F64 seconds = F64(time_corrected());
        if (!AurexaRP::savedData().has("life_started"))
        {
            AurexaRP::data()["life_started"] = seconds;
            AurexaRP::save();
        }
        const S32 day = 1 + S32(llmax(0., seconds - AurexaRP::savedData()["life_started"].asReal()) / 86400.);
        const std::string time = gSavedSettings.getBOOL("Use24HourClock") ? llformat("%d:%02d", mHour, mMinute) :
            llformat("%d:%02d %s", (mHour + 11) % 12 + 1, mMinute, mHour < 12 ? "AM" : "PM");
        mRPClock.set("Day " + std::to_string(day) + " · " + time);
    }
    mBalanceCaption.set(mBalanceLabel);
    mDeltaCaption.set(mDeltaLabel);
    mPerfCaption.set(mPerfLabel);
    mBadgeCaption.set(mNoticeBadge);
    mTitleCaption.set(mTitle);
    for (S32 i = 0; i < S32(mPerfLines.size()); ++i)
        mPerfCaptions[i].set(mPerfLines[i]);
    if (mPage == Page::Confirm)
    {
        const auto* item = gInventory.getItem(mPending);
        mConfirmCaption.set(item ? std::string_view(item->getName()) : std::string_view());
    }
}

bool Orbit::pointerCoveredAt(S32 x,S32 y) const
{
    S32 screenX = 0, screenY = 0;
    localPointToScreen(x,y,&screenX,&screenY);
    const auto coversPointer = [&](const LLView* view)
    {
        return view && view->isInVisibleChain() && view->calcScreenRect().pointInRect(screenX, screenY);
    };
    return coversPointer(gFocusMgr.getTopCtrl()) || (gFloaterView &&
        std::any_of(gFloaterView->getChildList()->begin(), gFloaterView->getChildList()->end(),
            [&](const LLView* view) { return dynamic_cast<const LLFloater*>(view) && coversPointer(view); }));
}

void Orbit::tick(const LLCoordGL& mouse)
{
    LL_PROFILE_ZONE_NAMED("Orbit HUD update");
    // Release the previous scene before the next one claims focus or the
    // nearby chat ribbon. Custom HUD packs continue to take precedence.
    if (mRiftActive && !AeloNativePremium::isRift(AurexaGlass::premiumStyle())) sleepRift();
    if (mWildCardActive && !AeloNativePremium::isWildCard(AurexaGlass::premiumStyle())) sleepWildCard();
    if(mWorld && (AeloHudPack::active() || mWorldId!=AurexaGlass::premiumStyle()))sleepWorld();
    // A Signature HUD takes over once all its paintings are here; until then
    // this is the ordinary dock in the theme's colours.
    const std::string signature=AurexaGlass::premiumStyle();
    const bool painted=AeloHudPack::active() || !AeloNativePremium::isSignature(signature) || AeloArtDownloads::signatureHere(signature);
    if(!painted && !AeloNativePremium::isTrace(signature)){sleepTrace();mTraceReturning=false;}
    if(painted && (updateTrace(mouse) || updateRift(mouse) || updateWildCard(mouse) || updateWorld(mouse)))
    {
        syncSignatureTools(mouse);
        syncStrip();
        return;
    }
    restStrip();
    const F64 debugStart = mHudDebug ? F64(LLTimer::getTotalSeconds()) : 0.;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    syncToolAccount();
    const bool toolsChanged = mToolRevision != RPTopBar::toolRevision();
    if (toolsChanged)
    {
        mToolRevision = RPTopBar::toolRevision();
        refreshTools();
        if (mPage == Page::Tools) { collectTools(); rebuild(); }
    }
    const auto revision = AeloHudPack::revision();
    const auto* pack = AeloHudPack::active();
    const std::string hudTheme = AurexaGlass::presentation();
    const bool themeChanged = hudTheme != mHudTheme;
    const auto* design = pack ? &pack->compass : AurexaThemePalette::current().compass;
    const bool compassChanged = design != mCompassDesign;
    if (themeChanged || compassChanged || revision != mHudPackRevision)
    {
        const bool packChanged = themeChanged || revision != mHudPackRevision;
        mHudTheme = hudTheme;
        mHudPackRevision = revision;
        mCompassDesign = design;
        mCompassFrame = {};
        mLayoutDirty = true;
        if (packChanged)
        {
            const LLUIColor ink = pack ? LLUIColor(pack->text) : LLUIColorTable::instance().getColor("AurexaText");
            const auto updateInk = [&](LLButton* button)
            {
                button->setUnselectedLabelColor(ink);
                button->setSelectedLabelColor(ink);
            };
            for (auto* button : mRows) updateInk(button);
            for (auto* button : mWedges) updateInk(button);
            for (auto* button : mTravel) updateInk(button);
            for (auto* button : mPinButtons) updateInk(button);
            updateInk(mClose);
            mInput->setFgColor(ink);
            mInput->setCursorColor(ink);
        }
    }
    if (toolsChanged || themeChanged || compassChanged) refreshToolArtwork();
    const auto* editor = LLFloaterReg::findInstance("aurexa_toolbar_tools");
    mEditingTools = editor && editor->isInVisibleChain();
    if (!mEditingTools) clearToolDrop();
    if (!mEditingTools && mResizeDock >= 0 && gFocusMgr.getMouseCapture() == this)
        gFocusMgr.setMouseCapture(nullptr);
    if (!mEditingTools && !mDraggedTool.empty() && gFocusMgr.getMouseCapture() == this)
        gFocusMgr.setMouseCapture(nullptr);
    const bool sounds=gSavedSettings.getBOOL("RPOrbitSounds");
    if(sounds!=mSounds)
    {
        mSounds=sounds;
        for(LLView* child:*getChildList())
            if(auto* button=dynamic_cast<LLButton*>(child))
                button->setSoundFlags(sounds?LLView::MOUSE_DOWN:0);
    }
    if(mAccount!=gAgentID)
    {
        if (mBotHeld && gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        mBotPet = {};
        mBotWindow = {};
        mBotLaunchAt = -10.;
        mAccount=gAgentID;mBalanceReady=false;mRegionID.setNull();mImageID.setNull();mImage=nullptr;
        mPortraitLoader->setValue(gAgentID);
        mReadNotices.clear();
        mCurrentNotices.clear();
        mNoticesDirty = true;
        mContextAt.fill(0.);
        mContextHoldUntil.fill(0.);
        mContextDismissedAt.fill(0.);
        mNoticePictures = {};
        mInkMotion = {};
        for (auto& message : mMessageNotices)
            if (message.avatar!=gAgentID) message={};
        mSnoozedUntil = 0.;
        mFavorites.clear();mNextFavorites=0.;mNextSnapshot=0.;mNextPins=0.;
        mBalanceDelta=0;mDeltaLabel.clear();mCreating=false;
        show(Page::None);
    }
    if(mMouse.mX!=mouse.mX||mMouse.mY!=mouse.mY){mMouse=mouse;mLastInput=now;}
    if (mPage == Page::None && mPortrait->getRect().pointInRect(mouse.mX, mouse.mY))
    {
        if (!mPortraitHoverSince) mPortraitHoverSince = now;
    }
    else mPortraitHoverSince = 0.;
    bool onCompass = false;
    if (AeloAppearance::enabled() && AeloAppearance::compassHit)
        onCompass = AeloAppearance::compassHit(mCompass, mouse.mX, mouse.mY);
    else if (mCompass.pointInRect(mouse.mX, mouse.mY) && mCompass.getHeight() > 0 && mCompass.getWidth() > 0)
    {
        const F32 x = 100.f * (mouse.mX - mCompass.mLeft) / mCompass.getWidth();
        const F32 depth = 100.f * (mCompass.mTop - mouse.mY) / mCompass.getHeight();
        onCompass = depth >= RPCompassStyle::depthAt(*design, design->roof, x) &&
            depth <= RPCompassStyle::depthAt(*design, design->floor, x);
    }
    if (onCompass && mDome->isHighlighted())
    {
        if (!mDomeHoverSince) mDomeHoverSince = now;
    }
    else
    {
        mDomeHoverSince = 0.;
    }
    if (mVoiceHeld && gFocusMgr.getMouseCapture() != mVoiceControl) stopVoice();
    const S32 width=getRect().getWidth(), height=getRect().getHeight();
    LLRect railBounds;
    for (const auto* button : mRail)
    {
        if (!button->getVisible()) continue;
        if (railBounds.isEmpty()) railBounds = button->getRect();
        else railBounds.unionWith(button->getRect());
    }
    if (!railBounds.isEmpty()) railBounds.stretch(railPx(7));
    const bool rail = !mRidge && !mFirmament && !mSidekick && !mEditingTools && !railBounds.isEmpty() && railBounds.pointInRect(mouse.mX, mouse.mY);
    const bool dome=mCompass.pointInRect(mouse.mX,mouse.mY)||mDomeUntil>now||mPage==Page::Location;
    const bool edge=mouse.mX<64||mouse.mX>width-64||mouse.mY>height-45;
    const bool idle=gSavedSettings.getBOOL("RPOrbitIdle")&&now-mLastInput>4.&&!edge&&mPage==Page::None
        &&!gFocusMgr.childHasKeyboardFocus(this)&&!mRidge&&!mFirmament&&!mSidekick;
    if (rail != mRailOpen)
    {
        mRailFrom = mRailReveal;
        mRailMotionStart = now;
        mRailOpen = rail;
    }
    if(dome!=mDomeOpen||idle!=mIdle){mDomeOpen=dome;mIdle=idle;mLayoutDirty=true;}
    {
        // Showing or hiding the left rail from any menu re-lays the bar at once.
        static LLCachedControl<bool> railShown(gSavedSettings,"RPOrbitShowRail",true);
        static bool lastRail=true;
        if(railShown()!=lastRail){lastRail=railShown();mLayoutDirty=true;}
    }
    if(now>=mNextSnapshot){mNextSnapshot=now+.5;snapshot();}
    if(now>=mNextFavorites&&(dome||mPage==Page::Travel||mPage==Page::Favorites))
    {
        mNextFavorites=now+3.;
        if(mPage!=Page::Travel&&mPage!=Page::Confirm&&mPage!=Page::Favorites&&mPage!=Page::EditSlot)favorites();
    }
    if(mDomeOpen&&now>=mNextPins){mNextPins=now+1.;refreshPins();}
    if(now>=mNextFavoriteCheck){mNextFavoriteCheck=now+1.;refreshFavoriteHere();refreshPlaceArrows();}
    if(now-mFavoriteChanged<1.)dirtyRect();
    if((mPage==Page::Search||mPage==Page::Tools||mPage==Page::Wheel||mPage==Page::Places)&&mInput->getText()!=mSearch)
    {
        mSearch=mInput->getText();
        mMenuOffset=0;
        rebuild();
    }

    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    const F32 goal=std::atan2(forward.mV[0],forward.mV[1])/DEG;
    const bool reduced = AeloHudPack::reduceDockMotion();
    const F32 dt=llclamp(LLFrameTimer::getFrameDeltaTimeF32(),0.f,.1f);
    const F32 revealTarget = mRailOpen ? 1.f : 0.f;
    const F32 progress = reduced ? 1.f : llclamp(F32((now - mRailMotionStart) / (mRailOpen ? .29 : .23)), 0.f, 1.f);
    const F32 easing = progress * progress * (3.f - 2.f * progress);
    const F32 reveal = progress == 1.f ? revealTarget : lerp(mRailFrom, revealTarget, easing);
    if (mRailReveal != reveal)
    {
        mRailReveal = reveal;
        mLayoutDirty = true;
    }
    mHeading=RPTopBarPolicy::easedHeading(mHeading,goal,reduced?1.f:1.f-std::exp(-dt*14.f));
    const auto easeHover = [&](F32 value, F32 target)
    {
        return reduced ? target : AurexaDock::approach(value, target, dt, target > value ? .20f : .24f);
    };
    const bool covered = pointerCoveredAt(mouse.mX,mouse.mY);
    mPointerCovered = covered;
    if (mBotHeld) checkSidekickHold(now);
    const auto* capture = gFocusMgr.getMouseCapture();
    const auto hoverTarget = [&](const LLButton* button)
    {
        // View highlight can be reset by a layout pass while the pointer is
        // stationary. Use the stable input bounds for continuous dock motion.
        return !covered && (!capture || capture == button) && button->getVisible() && button->getEnabled() &&
            button->getRect().pointInRect(mouse.mX, mouse.mY) ? 1.f : 0.f;
    };
    const auto animate = [&](const auto& buttons, auto& values)
    {
        for (size_t i = 0; i < buttons.size(); ++i)
        {
            values[i] = easeHover(values[i], hoverTarget(buttons[i]));
        }
    };
    animate(mRail, mRailHover);
    const bool magnify = gSavedSettings.getBOOL("AurexaDockMagnify") &&
        !reduced && !mEditingTools && !gFocusMgr.getMouseCapture();
    for (S32 dock = 0; dock < S32(mDockButtons.size()); ++dock)
    {
        const auto& buttons = mDockButtons[dock];
        const bool nearby = magnify && std::any_of(buttons.begin(), buttons.end(),
            [&](const LLButton* button) { return hoverTarget(button) > 0.f; });
        for (S32 index = 0; index < S32(buttons.size()); ++index)
        {
            const auto* button = buttons[index];
            F32 target = hoverTarget(button);
            if (nearby && button->getVisible() && button->getEnabled())
            {
                const auto& box = button->getRect();
                const F32 distance = F32(dock == 2 ? std::abs(mouse.mX - box.getCenterX()) :
                    std::abs(mouse.mY - box.getCenterY()));
                const F32 neighbor = llclamp(1.f - distance / (box.getHeight() * 1.65f), 0.f, 1.f);
                target = llmax(target, neighbor * neighbor);
            }
            auto& value = mDockHover[dock][index];
            value = easeHover(value, target);
        }
    }
    mOverflowHover = easeHover(mOverflowHover, hoverTarget(mOverflow));
    mDomeHover = easeHover(mDomeHover, onCompass ? hoverTarget(mDome) : 0.f);
    const F32 transition=reduced?1.f:llclamp(F32(now-mBalanceSince)*2.8f,0.f,1.f);
    const S32 shown = transition >= 1.f ? mBalance :
        S32(std::llround(F64(mPriorBalance) + (F64(mBalance) - F64(mPriorBalance)) * transition));
    const bool hide=gSavedSettings.getBOOL("ObscureBalanceInStatusBar");
    if(shown!=mShownBalance||mBalanceLabel.empty()||hide!=(mBalanceLabel=="Hidden"))
    {
        mShownBalance=shown;
        mBalanceLabel=hide?"Hidden":"L$"+std::to_string(shown);
    }
    if(mPage==Page::Wheel&&LLViewerJoystick::getInstance()->isJoystickInitialized())
    {
        const auto* joystick=LLViewerJoystick::getInstance();
        const F32 x=joystick->getJoystickAxis(0),y=joystick->getJoystickAxis(1);
        if(x*x+y*y>.50f)
        {
            const S32 wedge=(ll_round(std::atan2(x,-y)*4.f/F_PI)+RAIL_COUNT)%RAIL_COUNT;
            if(wedge!=mWedge)activateWedge(wedge);
        }
        const U32 buttons=(joystick->getJoystickButton(0)?1U:0U)|(joystick->getJoystickButton(1)?2U:0U);
        const U32 pressed=buttons&~mPadPrevious;
        mPadPrevious=buttons;
        if(pressed&2U)show(Page::None);
        else if((pressed&1U)&&mRowActions[mWheelAction]){const auto action=mRowActions[mWheelAction];action();}
    }
    else mPadPrevious=0;
    refreshCaptions();
    if (const auto& style = AurexaGlass::premiumStyle(); !pack && (AeloNativePremium::isIsoline(style) || AeloNativePremium::isMeridian(style)))
        liveSignature(now, dt);
    layout();
    layoutNoticeBubbles(now, covered);
    if (mHudDebug) mHudTickMs = (F64(LLTimer::getTotalSeconds()) - debugStart) * 1000.;
}

// A key you gave a gesture belongs to that gesture. The HUD's own shortcut on it steps back.
static bool keyIsGestures(KEY key, MASK mask)
{
    for (const auto& active : LLGestureMgr::instance().getActiveGestures())
        if (active.second && active.second->mKey == key && active.second->mMask == mask) return true;
    return false;
}

bool Orbit::press(KEY key, MASK mask, bool repeated)
{
    if(!getVisible()||LLModalDialog::activeCount()||gFocusMgr.getTopCtrl())return false;
    if (key == 'K' && mask == (MASK_CONTROL | MASK_ALT) && !AeloPhoto::cameraMode() &&
        !AeloFlycam::active() && !(gMenuBarView && gMenuBarView->hasAccelerator(key, mask)) &&
        (!signatureHUD() || mPage==Page::Tools || (mOverflow->getVisible() && !gFocusMgr.getMouseCapture())))
    {
        if (!repeated) show(mPage == Page::Tools ? Page::None : Page::Tools);
        return true;
    }
    if (signatureHUD() && mPage==Page::Tools)
    {
        if (key!=KEY_ESCAPE) return false; // let the search field and buttons handle typing
        if (!repeated) show(Page::None);
        return true;
    }
    if(mTraceActive)return mTrace->key(key,mask,repeated);
    if(mRiftActive)return mRift->key(key,mask,repeated);
    if(mWorld)return mWorld->key(key,mask,repeated);
    if(mWildCardActive)return mWildCard->key(key,mask,repeated);
    if (mBotHeld && key == KEY_ESCAPE)
    {
        if (gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    if (mMeridianDial->hasFocus() && key==KEY_ESCAPE && mask==MASK_NONE)
    {
        if (mDialHeld && gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        mMeridianDial->setFocus(false);
        return true;
    }
    if (mMeridianDial->getVisible() && mMeridianDial->hasFocus() && mask==MASK_NONE &&
        (key==KEY_LEFT || key==KEY_DOWN || key==KEY_RIGHT || key==KEY_UP))
    {
        AeloMeridianClock::setHour(AeloNativePremium::Meridian::palette().hour+
            ((key==KEY_RIGHT || key==KEY_UP)?.25f:-.25f),false);
        return true;
    }
    if (key == KEY_F10 && mask == (MASK_CONTROL | MASK_ALT | MASK_SHIFT))
    {
        if (!repeated)
        {
            mHudDebug = !mHudDebug;
            mNextSnapshot = 0.;
            mLayoutPasses = 0;
        }
        return true;
    }
    for (S32 group=0; group<S32(mContextNotices.size()); ++group)
    {
        auto* bubble = mContextNotices[group];
        if (!bubble || !bubble->getVisible() || !bubble->hasFocus()) continue;
        if (!repeated && key==KEY_ESCAPE && mask==MASK_NONE && mContextLabels[group]<-1000)
        {
            mContextDismissedAt[group]=LLFrameTimer::getElapsedSeconds();
            mContextHoldUntil[group]=0.;
            mNoticeLayoutDirty=true;
            bubble->setFocus(false);
            return true;
        }
        if (!repeated && isActionableNotice(group) &&
            ((key==KEY_RETURN && mask==MASK_SHIFT) || (key==KEY_DELETE && mask==MASK_NONE)))
            return respondToNotice(group,key==KEY_RETURN);
    }
    if(mKeyCapture&&mPage==Page::Settings)
    {
        if(key==KEY_ESCAPE){bindKey();return true;}
        if(key>=KEY_F2&&key<=KEY_F12&&!repeated)
        {
            if(gMenuBarView&&gMenuBarView->hasAccelerator(key,MASK_NONE))
            {
                mTitle="That key is already assigned";
                return true;
            }
            gSavedSettings.setString("RPOrbitWheelKey","F"+std::to_string(S32(key-KEY_F1+1)));
            bindKey();
            return true;
        }
    }
    if(key==KEY_ESCAPE&&mPage!=Page::None)
    {
        show(Page::None);return true;
    }
    if (key == 'C' && mask == (MASK_CONTROL | MASK_ALT) && !(gMenuBarView && gMenuBarView->hasAccelerator(key, mask)))
    {
        // Calm mode: tuck the HUD away (an edge of the screen peeks it back).
        if (!repeated)
        {
            mHaloCalm = !mHaloCalm;
            mHaloPeek = false;
            if (mHaloCalm) show(Page::None);
            mLayoutDirty = true;
        }
        return true;
    }
    const auto* focus=dynamic_cast<LLUICtrl*>(gFocusMgr.getKeyboardFocus());
    const bool textFocus=focus&&focus->isInVisibleChain()&&focus->acceptsTextInput();
    const S32 slot=RPTopBarPolicy::travelSlot(mPage==Page::Travel||mPage==Page::Favorites,mask==MASK_CONTROL,textFocus,key);
    if(slot>=0)
    {
        if(!repeated)pick(slot);
        return true;
    }
    if(mPage==Page::Wheel&&!textFocus&&mask==MASK_NONE)
    {
        if(key==KEY_LEFT||key==KEY_RIGHT)
        {
            if(!repeated)activateWedge((mWedge+(key==KEY_LEFT?7:1))%RAIL_COUNT);
            return true;
        }
        if(key==KEY_UP||key==KEY_DOWN)
        {
            S32 count=0;
            while(count<ROW_COUNT&&mRowActions[count])++count;
            if(count>0)
            {
                mWheelAction=(mWheelAction+count+(key==KEY_UP?-1:1))%count;
                mRows[mWheelAction]->setFocus(true);
            }
            return true;
        }
        if(key==KEY_RETURN&&mRowActions[mWheelAction])
        {
            if(!repeated){const auto action=mRowActions[mWheelAction];action();}
            return true;
        }
    }
    if(textFocus||AeloFlycam::active()||keyIsGestures(key,mask))return false;
    if(key==KEY_F9&&mask==MASK_SHIFT)
    {
        if(!repeated)show(mPage==Page::Travel?Page::None:Page::Travel);
        return true;
    }
    KEY trigger=KEY_F8;
    LLKeyboard::keyFromString(gSavedSettings.getString("RPOrbitWheelKey"),&trigger);
    if(key!=trigger||mask!=MASK_NONE)return false;
    if(!repeated&&mHeld==KEY_NONE)
    {
        mHeld=key;mWheelOrigin=mMouse;show(Page::Wheel);
    }
    return true;
}

bool Orbit::release(KEY key)
{
    if(mRiftActive && mRift->release(key))return true;
    if(key!=mHeld)return false;
    mHeld=KEY_NONE;
    if(mPage==Page::Wheel)show(Page::None);
    return true;
}

bool Orbit::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(signatureHUD() && mPage==Page::Tools)return true;
    if(mWorld && mWorldId=="chroma" && mOverflow->getVisible() && mOverflow->getRect().pointInRect(x,y))
        return mWorld->handleRightMouseDown(x,y,mask);
    if(signatureHUD() && (AeloToolStrip::keyAt(mStripPlan,x,y)>=0 ||
        (mOverflow->getVisible() && mOverflow->getRect().pointInRect(x,y))))
    {
        // Right click a tool of your own, or All tools: choose what this HUD holds.
        openFloater("aurexa_toolbar_tools");
        return true;
    }
    if(signatureHUD())return LLPanel::handleRightMouseDown(x,y,mask);
    if (mSidekick && sidekickContext(x,y)) return true;
    if (openMeridianPerson(x,y)) return true;
    if (mMeridianDial->getVisible() && mMeridianDial->getRect().pointInRect(x,y))
    {
        show(Page::Time);
        return true;
    }
    if ((mIllustratedHeader.theme || mOrbitThemeBar || mSidekick) && mGauges[3]->getVisible() && mGauges[3]->getRect().pointInRect(x,y))
    {
        show(Page::Gauges);
        return true;
    }
    if (mVoiceKey->getVisible() && mVoiceKey->getRect().pointInRect(x,y))
    {
        LLFloaterReg::toggleInstanceOrBringToFront("chat_voice");
        return true;
    }
    // Right-click the favourite star or the place name: copy where you are.
    for(auto* view:{static_cast<LLView*>(mFavoriteHere),static_cast<LLView*>(mDome)})
        if(view&&view->getVisible()&&view->getRect().pointInRect(x,y))
        {
            if (!mSidekick || !AurexaRLV::blocked("showloc")) LLAeloGoTo::copyHere();
            return true;
        }
    if(mPage==Page::Travel)
        for(S32 i=0;i<llmin(SLOT_COUNT,S32(mFavorites.size()));++i)
            if(mTravel[i]->getRect().pointInRect(x,y)){mSlot=i;show(Page::EditSlot);return true;}
    if (LLPanel::handleRightMouseDown(x,y,mask)) return true;
    return openRidgePerson(x,y) || overRidge(x,y);
}

bool Orbit::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if (signatureHUD() && mPage==Page::Tools)
    {
        if (!mDrawer.pointInRect(x,y)) show(Page::None);
        else for (LLView* child : *getChildList())
        {
            if (child==mOverflow || !child->getVisible() || !launcherChild(child)) continue;
            const auto& box=child->getRect();
            if (!box.pointInRect(x,y)) continue;
            if (child->getEnabled()) child->handleMouseDown(x-box.mLeft,y-box.mBottom,mask);
            break;
        }
        return true;
    }
    if(signatureHUD() && mOverflow->getVisible() && mOverflow->getRect().pointInRect(x,y))
    {
        // The Tools bubble can be dragged out of the liquid launcher too.
        if(mWorld && mWorldId=="chroma")return mWorld->handleMouseDown(x,y,mask);
        // Orbit owns this final piece of hardware. Give its press the same
        // sound as the other clasps without replaying it on drawer redraws.
        if(mWorld && (mWorldId=="vesper" || mWorldId=="seam") && mOverflow->getEnabled())
        {
            AurexaAudio::reserveSignatureClick();
            AurexaAudio::playSignature("select",mWorldId=="vesper"?4:6);
        }
        // Void throws the tool at the screen and plays what belongs to that. Paradox has its own click too.
        if(mWorld && (mWorldId=="void" || mWorldId=="paradox"))AurexaAudio::reserveSignatureClick();
        const auto& r=mOverflow->getRect();
        return mOverflow->handleMouseDown(x-r.mLeft,y-r.mBottom,mask);
    }
    if(signatureHUD())return stripMouseDown(x,y) || LLPanel::handleMouseDown(x,y,mask);
    if (mPage == Page::Notifications && haloLayout())
        for (const auto& hit : mHaloNoticeHits)
            if (hit.box.pointInRect(x, y))
            {
                const auto act = hit.act; // the list is rebuilt by what it does
                act();
                return true;
            }
    if (mPage == Page::None)
        for (auto it = mHaloToastHits.rbegin(); it != mHaloToastHits.rend(); ++it)
            if (it->box.pointInRect(x, y))
            {
                const auto act = it->act;
                act();
                return true;
            }
    if (mPage == Page::None && !mHaloUpdatePill.isEmpty() && mHaloUpdatePill.pointInRect(x, y))
    {
        LLFloaterReg::showInstance("aelo_updater");
        return true;
    }
    if (mPage == Page::None && !mHaloMap.isEmpty() && mHaloMap.pointInRect(x, y))
    {
        if (mMeridian && (AurexaRLV::blocked("showminimap") || AurexaRLV::blocked("showloc"))) return true;
        if (openMeridianPerson(x,y)) return true;
        LLFloaterReg::toggleInstanceOrBringToFront("mini_map");
        return true;
    }
    if (mSidekick && mBuddy->getVisible() && mBuddy->getRect().pointInRect(x,y))
    {
        mBotHeld = true;
        mBotDragged = false;
        mBotPressAt = LLFrameTimer::getElapsedSeconds();
        mBotTapUntil = 0.;
        mBotPet = {};
        mBotDown = LLCoordGL(x,y);
        mBotOrigin = mBotCenter;
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    if (mMeridianDial->getVisible() && mMeridianDial->getRect().pointInRect(x,y) && !mEditingTools)
    {
        const auto& clock=mMeridianDial->getRect();
        const F32 distance=std::hypot(F32(x-clock.getCenterX()),F32(y-clock.getCenterY()));
        if (distance>clock.getWidth()*.5f) return false;
        mMeridianDial->setFocus(true);
        if (distance>clock.getWidth()*.275f)
        {
            mDialHeld=true;
            gFocusMgr.setMouseCapture(this);
            dragMeridian(x,y);
            return true;
        }
    }
    // Halo: the nearby chat ribbon's say box opens nearby chat.
    if (mPage == Page::None && AeloNearbyRibbon::handleMouseDown(x, y)) return true;
    if (mLauncher && mPage == Page::Tools && mask == MASK_NONE && mDrawer.pointInRect(x, y) &&
        !mInput->getRect().pointInRect(x, y) && !mClose->getRect().pointInRect(x, y))
    {
        for (const auto& [box, name] : mLauncherItems)
        {
            if (!box.pointInRect(x, y)) continue;
            if (name == "#customize") openFloater("aurexa_toolbar_tools");
            else if (name.rfind("#section:", 0) == 0)
            {
                constexpr std::array<RPToolCatalog::Group, 5> columns{RPToolCatalog::Group::Everyday,
                    RPToolCatalog::Group::Camera, RPToolCatalog::Group::Create, RPToolCatalog::Group::Roleplay,
                    RPToolCatalog::Group::Social};
                const auto group = columns[size_t(std::stoi(name.substr(9)))];
                for (const auto& section : RPToolCatalog::sections)
                    if (section.group == group) mToolSection = &section;
                mMenuOffset = 0;
                rebuild();
                mLayoutDirty = true;
            }
            else if (name == "speak")
            {
                runCommand(name);
                runCommand(name, true);
            }
            else runCommand(name);
            return true;
        }
        return true; // Clicks inside the panel never fall through to the world.
    }
    if (mask==MASK_NONE)
    {
        for (S32 group=1; group<S32(mContextNotices.size()); ++group)
        {
            auto* bubble = mContextNotices[group];
            const auto& box = bubble->getRect();
            if (!bubble->getVisible() || box.getHeight()<60 || y>=box.mBottom+28 ||
                !box.pointInRect(x,y) || !isActionableNotice(group) || mContextLabels[group]>=-1000) continue;
            mPressedNotice = group;
            mPositiveNotice = x>=box.getCenterX();
            mPressedNoticeId = mNoticePictures[group].event;
            gFocusMgr.setMouseCapture(this);
            return true;
        }
    }
    if (portraitPage(mPage) && !mDrawer.pointInRect(x, y) && !mPortrait->getRect().pointInRect(x, y))
        show(Page::None);
    if (const S32 dock = resizeHandleAt(x, y); dock >= 0)
    {
        mResizeDock = dock;
        mResizeStart = dock == 2 ? y : x;
        mResizeSize = mDockSizes[dock];
        mSizeCaption.set(std::to_string(mResizeSize) + " px");
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    if (mEditingTools && mPage == Page::None && mask == MASK_NONE)
        for (S32 dock = 0; dock < S32(mDockButtons.size()); ++dock)
            for (S32 i = 0; i < mDockVisible[dock]; ++i)
            {
                auto* button = mDockButtons[dock][i];
                const auto& name = mDockNames[dock][i];
                if (!button->getVisible() || !button->getRect().pointInRect(x, y) || name == "speak") continue;
                mDraggedTool = name;
                mToolDragStart.set(x, y);
                gFocusMgr.setMouseCapture(this);
                return true;
            }
    if(mPage==Page::Travel)
        for(S32 i=0;i<llmin(SLOT_COUNT,S32(mFavorites.size()));++i)
            if(mTravel[i]->getRect().pointInRect(x,y))
            {
                mDragSlot=i;gFocusMgr.setMouseCapture(this);return true;
            }
    if (mSidekick && gSavedSettings.getBOOL("AeloSidekickSounds"))
        for (const auto* key : mSatellites)
            if (key->getVisible() && key->getRect().pointInRect(x,y)) AurexaAudio::reserveSignatureClick();
    if (LLPanel::handleMouseDown(x,y,mask)) return true;
    return openRidgePerson(x,y) || overRidge(x,y); // the paper between two keys is not the world
}

bool Orbit::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if (signatureHUD() && mPage==Page::Tools) return true;
    if(signatureHUD())return stripMouseUp(x,y) || LLPanel::handleMouseUp(x,y,mask);
    if (mBotHeld)
    {
        checkSidekickHold(LLFrameTimer::getElapsedSeconds());
        if (!mBotHeld) return true;
        if (mBotSelecting)
        {
            mPointerCovered = pointerCoveredAt(x,y);
            const S32 index = sidekickTarget(x,y);
            if (index>=0) mBotPeek = false;
            // Release before opening the tool so its projection can take focus.
            gFocusMgr.setMouseCapture(nullptr);
            if (index>=0) mSatellites[index]->onCommit();
            return true;
        }
        dragSidekick(x,y);
        if (mBotDragged)
        {
            gSavedSettings.setF32("AeloSidekickX", mBotX);
            gSavedSettings.setF32("AeloSidekickY", mBotY);
        }
        else
        {
            // A first tap can fold the companion out from under the pointer
            // before the OS delivers the second press of a double-click.
            mBotTap = LLCoordGL(x,y);
            mBotTapUntil = F64(LLFrameTimer::getElapsedSeconds())+.65;
            mBuddy->onCommit();
        }
        if (gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    if (mDialHeld)
    {
        dragMeridian(x,y);
        mDialHeld=false;
        if (gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    if (mPressedNotice>=0)
    {
        const S32 group=mPressedNotice;
        const bool positive=mPositiveNotice;
        const auto id=mPressedNoticeId;
        mPressedNotice=-1;
        mPressedNoticeId.setNull();
        if (gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        const auto* bubble=mContextNotices[group];
        const auto& box=bubble->getRect();
        if (bubble->getVisible() && box.getHeight()>=60 && box.pointInRect(x,y) && y<box.mBottom+28 &&
            positive==(x>=box.getCenterX()) && id==mNoticePictures[group].event)
            respondToNotice(group,positive);
        return true;
    }
    if (mResizeDock >= 0)
    {
        const S32 dock = mResizeDock;
        handleHover(x, y, mask);
        mResizeDock = -1;
        RPTopBar::resizeDock(toolDocks[dock], mDockSizes[dock]);
        if (gFocusMgr.getMouseCapture() == this) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    if (!mDraggedTool.empty())
    {
        handleHover(x, y, mask);
        const auto name = mDraggedTool;
        if (mToolDragging)
        {
            S32 sx, sy;
            localPointToScreen(x, y, &sx, &sy);
            if (!dropTool(name, sx, sy) && getLocalRect().pointInRect(x, y) && RPTopBar::removeTool(name))
                land(x, y, true, name);
        }
        else runCommand(name);
        mCarried.clear();
        if (gFocusMgr.getMouseCapture() == this) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    if(mDragSlot<0)return LLPanel::handleMouseUp(x,y,mask);
    const S32 from=mDragSlot;
    mDragSlot=-1;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    if(mPage!=Page::Travel||from>=S32(mFavorites.size()))return true;
    for(S32 i=0;i<llmin(SLOT_COUNT,S32(mFavorites.size()));++i)
        if(mTravel[i]->getRect().pointInRect(x,y))
        {
            if(i==from){pick(from);return true;}
            const auto item=mFavorites[from];
            mFavorites.erase(mFavorites.begin()+from);
            mFavorites.insert(mFavorites.begin()+i,item);
            LLSD local=LLSD::emptyArray();
            for(S32 index=0;index<llmin(SLOT_COUNT,S32(mFavorites.size()));++index)
                local.append(mFavorites[index]->getUUID());
            gSavedPerAccountSettings.setLLSD("RPOrbitTravelOrder",local);
            favorites();
            break;
        }
    return true;
}

int Orbit::resizeHandleAt(S32 x, S32 y) const
{
    if (mSidekick || !mEditingTools || mPage != Page::None || mManaged.actionSize < 24) return -1;
    for (S32 dock = 0; dock < S32(mResizeHandles.size()); ++dock)
        if (mResizeHandles[dock].pointInRect(x, y)) return dock;
    return -1;
}

bool Orbit::previewToolDrop(S32 screenX, S32 screenY)
{
    {
        // Every HUD takes a tool: a Signature HUD in its artwork, the others on their docks.
        S32 lx, ly;
        screenPointToLocal(screenX, screenY, &lx, &ly);
        if (signatureHUD()) return previewStripDrop(lx, ly);
        mCarryAt = LLCoordGL(lx, ly);
        mCarrySeen = LLFrameTimer::getElapsedSeconds();
    }
    clearToolDrop();
    // Sidekick's orbit has assigned shortcuts. Its All Tools key is not a
    // drop zone for the separate dock layout, even when the editor is open.
    if (mSidekick || !mEditingTools || mPage != Page::None || !isInVisibleChain() || mManaged.actionSize < 24) return false;
    S32 x, y;
    screenPointToLocal(screenX, screenY, &x, &y);
    if (mOverflow->getRect().pointInRect(x, y))
    {
        mDropDock = 3;
        mDropRank = -1;
        const auto& bounds = mOverflow->getRect();
        mDropMarker = LLRect(bounds.mLeft, bounds.mTop + 4, bounds.mRight, bounds.mTop + 2);
        return true;
    }
    for (S32 dock = 0; dock < S32(mToolTargets.size()); ++dock)
    {
        const auto& target = mToolTargets[dock];
        if (target.getHeight() <= 0 || !target.pointInRect(x, y)) continue;
        S32 rank = 0;
        for (; rank < mDockVisible[dock]; ++rank)
        {
            const auto& bounds = mDockButtons[dock][rank]->getRect();
            if (dock == 2 ? x < bounds.getCenterX() : y > bounds.getCenterY()) break;
        }
        mDropDock = dock;
        mDropRank = rank;
        if (dock == 2)
        {
            const auto& before = rank < mDockVisible[dock] ? mDockButtons[dock][rank]->getRect() : mOverflow->getRect();
            mDropMarker = LLRect(before.mLeft - 4, before.mTop, before.mLeft - 1, before.mBottom);
        }
        else
        {
            const S32 markerY = !mDockVisible[dock] ? target.mTop - 8 :
                rank < mDockVisible[dock] ? mDockButtons[dock][rank]->getRect().mTop + 4 :
                mDockButtons[dock][rank - 1]->getRect().mBottom - 4;
            mDropMarker = centered(target.getCenterX(), markerY, mDockSizes[dock], 3);
        }
        return true;
    }
    return false;
}

bool Orbit::dropTool(const std::string& name, S32 screenX, S32 screenY)
{
    if (signatureHUD())
    {
        // In the artwork. A tool let go where it already sat has still landed there.
        mCarried = name;
        S32 x, y;
        screenPointToLocal(screenX, screenY, &x, &y);
        const bool on = previewStripDrop(x, y);
        const S32 at = mStripRank;
        clearToolDrop();
        mCarried.clear();
        mCarrySeen = 0.;
        if (on) stripPut(name, at);
        return on;
    }
    if (!previewToolDrop(screenX, screenY)) return false;
    const S32 dock = mDropDock;
    S32 rank = mDropRank;
    const LLRect marker = mDropMarker;
    clearToolDrop();
    mCarried.clear();
    mCarrySeen = 0.;
    if (rank >= 0)
        for (S32 i = 0; i < rank; ++i)
            if (mDockNames[dock][i] == name) { --rank; break; }
    if (!RPTopBar::placeTool(name, toolDocks[dock], rank)) return false;
    land(marker.getCenterX(), marker.getCenterY(), false, name);
    return true;
}

bool Orbit::handleToolTip(S32 x, S32 y, MASK mask)
{
    if(signatureHUD())return LLPanel::handleToolTip(x,y,mask);
    if (mSidekick) return mBotHeld || LLPanel::handleToolTip(x,y,mask);
    const auto showTip = [&](LLButton* button) {
        if (!button->getVisible() || !button->getRect().pointInRect(x, y)) return false;
        if (gSavedSettings.getBOOL("BasicUITooltips"))
        {
            // Centred over its button, with its foot above the dock and above
            // the name that ISOLINE and MERIDIAN write there themselves.
            constexpr S32 most = 320, pad = 10;
            const auto* font = LLFontGL::getFontSansSerifSmall();
            S32 wide = 0, rows = 0;
            std::istringstream words(button->getToolTip());
            for (std::string line; std::getline(words, line);)
            {
                const S32 width = font->getWidth(line);
                wide = llmax(wide, llmin(width, most));
                rows += 1 + width / most;
            }
            const S32 half = wide / 2 + pad, foot = mWings ? mPremiumActionTray.mTop + 38 :
                mManaged.actions.top + (mRidge && !mRidgePlan.captions ? 50 : 16);
            LLCoordGL at;
            localPointToScreen(llclamp(button->getRect().getCenterX() - half, 8, llmax(8, getRect().getWidth() - 2 * half - 8)),
                foot + rows * font->getLineHeight() + 2 * pad, &at.mX, &at.mY);
            LLToolTipMgr::instance().show(LLToolTip::Params()
                .message(button->getToolTip()).pos(at).max_width(most)
                .sticky_rect(button->calcScreenRect()).delay_time(button->getTooltipTimeout()));
        }
        return true;
    };
    if (showTip(mOverflow) || showTip(mMeridianDial)) return true;
    for (S32 i = 0; i < mDockVisible[2]; ++i)
        if (showTip(mDockButtons[2][i])) return true;
    return LLPanel::handleToolTip(x, y, mask);
}

bool Orbit::handleHover(S32 x, S32 y, MASK mask)
{
    if(signatureHUD())return stripHover(x,y) || LLPanel::handleHover(x,y,mask);
    if (mBotHeld)
    {
        checkSidekickHold(LLFrameTimer::getElapsedSeconds());
        if (mBotHeld) dragSidekick(x,y);
        return true;
    }
    if (mDialHeld) { dragMeridian(x,y); return true; }
    if (mHaloCalm)
    {
        // Calm: touching the top or bottom edge brings the HUD back until the
        // pointer has stayed away from the edges for a moment.
        const S32 h = getRect().getHeight();
        const bool edge = (y >= h - 8 && !mRidge) || y <= 8;
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (edge && !mHaloPeek) { mHaloPeek = true; mLayoutDirty = true; }
        if (mHaloPeek)
        {
            if (edge || mPage != Page::None || nearHud(x, y)) mHaloPeekQuiet = now + 1.2;
            else if (now > mHaloPeekQuiet) { mHaloPeek = false; mLayoutDirty = true; }
        }
    }
    if (!mDraggedTool.empty())
    {
        if (mToolDragging || llmax(std::abs(x - mToolDragStart.mX), std::abs(y - mToolDragStart.mY)) >= 5)
        {
            mToolDragging = true;
            S32 sx, sy;
            localPointToScreen(x, y, &sx, &sy);
            mCarried = mDraggedTool;
            const bool valid = previewToolDrop(sx, sy);
            getWindow()->setCursor(valid ? UI_CURSOR_ARROW : UI_CURSOR_NO);
        }
        return true;
    }
    const S32 dock = mResizeDock >= 0 ? mResizeDock : resizeHandleAt(x, y);
    if (dock < 0)
    {
        if (LLPanel::handleHover(x, y, mask)) return true;
        if (mPage != Page::None || (!ridgePersonAt(x, y) && !meridianPersonAt(x,y))) return false;
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    getWindow()->setCursor(dock == 2 ? UI_CURSOR_SIZENS : UI_CURSOR_SIZEWE);
    if (mResizeDock >= 0)
    {
        const S32 delta = dock == 2 ? y - mResizeStart : dock == 0 ? x - mResizeStart : mResizeStart - x;
        const S32 percent = dock == 0 ? mLeftRailScalePercent : dock == 2 ? mActionScalePercent : 100;
        const S32 size = llclamp(mResizeSize + 4 * ll_round(delta * 25.f / percent), 24, 64);
        if (size != mDockSizes[dock])
        {
            mDockSizes[dock] = size;
            mSizeCaption.set(std::to_string(size) + " px");
            mLayoutDirty = true;
        }
    }
    return true;
}

bool Orbit::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    if(signatureHUD() && mPage==Page::Tools)return true;
    if(signatureHUD())return LLPanel::handleDoubleClick(x,y,mask);
    if (mSidekick && mBuddy->getVisible())
    {
        const bool secondTap = LLFrameTimer::getElapsedSeconds() < mBotTapUntil &&
            llmax(std::abs(x-mBotTap.mX),std::abs(y-mBotTap.mY))<=6;
        if (secondTap || mBuddy->getRect().pointInRect(x,y)) return openSidekick();
    }
    const S32 dock = resizeHandleAt(x, y);
    if (dock < 0) return LLPanel::handleDoubleClick(x, y, mask) || ridgePersonAt(x, y) || overRidge(x, y);
    RPTopBar::resizeDock(toolDocks[dock], defaultDockSizes[dock]);
    return true;
}

void Orbit::onMouseCaptureLost()
{
    mBotHeld = mBotDragged = mBotSelecting = false;
    if (mBotPeek)
    {
        mBotPeek = false;
        if (mSidekick && mBotOpen && !mBotProjected) toggleSidekick();
        else if (!mSidekick) mBotOpen = false;
    }
    mDialHeld=false;
    mPressedNotice=-1;
    mPressedNoticeId.setNull();
    if (mResizeDock >= 0)
    {
        mDockSizes[mResizeDock] = RPTopBar::dockSize(toolDocks[mResizeDock]);
        mLayoutDirty = true;
        mResizeDock = -1;
    }
    mDragSlot = -1;
    mDraggedTool.clear();
    mToolDragging = false;
    clearToolDrop();
    endStripDrag(false);
    mCarried.clear();
    LLPanel::onMouseCaptureLost();
}

void Orbit::drawOrbitInstruments()
{
    using Icon=AeloIcons::Icon;
    const auto& h=mOrbitInstruments;
    const auto& p=AurexaThemePalette::current();
    const auto style=AurexaGlass::premiumStyle();
    const auto* material=AeloAtelier::find(style);
    const bool garden=style==AeloReferenceHeader::koiGarden;
    const bool isoline=AeloNativePremium::isIsoline(style);
    const AeloNativePremium::Isoline::Paper page(style=="isoline_dark");
    const auto* sky=mMeridian ? &AeloNativePremium::Meridian::palette() : nullptr;
    const LLColor4 fill=material ? AeloAppearance::rgb(material->material) : sky ? sky->face : isoline ? page.face : garden ? AeloNativePremium::referenceInk(0x062921u) :
        AurexaProfileDraw::mix(p.surface,LLColor4(.047f,.082f,.133f,1.f),.76f);
    const LLColor4 ink=sky?sky->ink:isoline?page.ink:AeloAppearance::readable(p.text,fill,7.f);
    const LLColor4 muted=sky?sky->muted:isoline?page.muted:AurexaProfileDraw::mix(ink,fill,.27f);
    const LLColor4 accent=sky?sky->accent:garden ? AeloNativePremium::referenceInk(0xF4C881u) : AeloAppearance::readable(p.accent,fill,3.f);
    const LLColor4 bezel=AurexaProfileDraw::mix(fill,accent,.59f);
    if (sky)
    {
        const F32 t=MeridianHUD::phase();
        MeridianHUD::casework(mBarRect,false,t);
        const S32 span=llmin(198,mBarRect.getWidth()/5);
        MeridianHUD::scale(mBarRect.getCenterX()-span,mBarRect.getCenterX()+span,mBarRect.mBottom,t);
    }
    else if (material)
    {
        AeloNativePremium::Atelier::trim(*material,AeloAtelier::Bar,mBarRect,1.f);
        AeloNativePremium::Atelier::crest(*material,mBarRect,1.f);
    }
    else if (isoline) AeloNativePremium::Isoline::plate(mBarRect,11.f,page.rule,fill);
    else
    {
        AurexaProfileDraw::rounded(mBarRect,13.f,bezel,bezel);
        LLRect body(mBarRect);body.stretch(-1);
        AurexaProfileDraw::rounded(body,12.f,AurexaProfileDraw::mix(fill,accent,.08f),fill);
    }
    const S32 mid=mBarRect.getCenterY();
    const auto box=[&](RPTopBarPolicy::OrbitInstrument s,S32 tall=32){
        return LLRect(s.x,mid+tall/2,s.x+s.width,mid-tall/2);
    };
    for (auto* c : {mDome,mPlaceBack,mPlaceForward,mFavoriteHere,mBarSearch,mGauges[0],mGauges[1],mGauges[2],mVoiceKey,mAudioMute,
                    mAudioMixer,mSettingsKey,mGauges[3],mGauges[4],mPortrait})
    {
        if (!c->getVisible()) continue;
        if (c->hasFocus() || c->hasMouseCapture() || (mPage==Page::None && c->getRect().pointInRect(mMouse.mX,mMouse.mY)))
            AurexaProfileDraw::rounded(c->getRect(),7.f,accent%.21f,accent%.15f);
    }
    for (const S32 divider : {h.place.x-5,h.wallet.x-4,h.avatar.x-3})
        gl_line_2d(divider,mid-12,divider,mid+12,accent%.42f);
    const auto icon=[&](Icon id,RPTopBarPolicy::OrbitInstrument s,const LLColor4& color,S32 size=17) {
        if (s.width) AeloRPDraw::icon(id,centered(s.x+s.width/2,mid,size,size),color,1.75f);
    };
    LLRect instrument=box(h.compass,36);
    const auto& loaded=AeloNativePremium::artwork;
    const auto* original=AeloNativeOriginals::find(style);
    const bool splitHeading=original && original->compassAspect>0.f &&
        F32(h.compass.width)/original->compassAspect<17.f;
    if (splitHeading) instrument.translate(0,6);
    // Koi Garden's round medallion sits beside the live bearing in compact Orbit.
    const bool hasDial=!garden && AeloReference::active &&
        loaded.id==style && loaded.originals[0].texture &&
        AeloNativePremium::draw(style,AeloNativePremium::Surface::Compass,instrument,1.f,p.surface,p.accent,
                                mDomeHover,!mLightEffects);
    const S32 axisX=instrument.getCenterX();
    const S32 heading=ll_round(std::fmod(mHeading+360.f,360.f))%360;
    static const std::array<LLWString,8> directions{utf8str_to_wstring("N"),utf8str_to_wstring("NE"),
        utf8str_to_wstring("E"),utf8str_to_wstring("SE"),utf8str_to_wstring("S"),utf8str_to_wstring("SW"),
        utf8str_to_wstring("W"),utf8str_to_wstring("NW")};
    if (hasDial)
    {
        const S32 y=splitHeading?mid-8:mid;
        if (!splitHeading)
            AurexaProfileDraw::rounded(centered(axisX,y,26,14),5.f,fill%.88f,fill%.88f);
        print(directions[size_t((heading+22)/45)%8],axisX,y,ink,26,.85f);
    }
    else
    {
        const S32 cx=axisX-14;
        const auto motif=centered(cx,mid,30,30);
        if (sky)
            MeridianHUD::orrery(cx,mid,MeridianHUD::phase());
        else if (isoline)
            AeloNativePremium::Isoline::globe(F32(cx),F32(mid),10.f,ink,AeloNativePremium::Isoline::phase(true),1.f);
        else if (!AeloNativePremium::orbitDialArt(motif))
            arc(F32(cx),F32(mid),10.f,10.f,0.f,F_TWO_PI,bezel,32);
        else if (garden && AeloReferenceHeader::active && loaded.id==style)
            drawGardenHeader(*AeloReferenceHeader::active,{},0.f,&motif);
        const F32 radians=F32(heading)*DEG;
        const S32 markX=cx+19;
        gl_line_2d(markX,mid,markX+ll_round(5.f*std::sin(radians)),mid+ll_round(5.f*std::cos(radians)),accent);
        print(directions[size_t((heading+22)/45)%8],cx+37,mid,ink,26,.94f);
    }
    print(mRegionCaption.wide,h.place.x,mid+7,ink,h.place.width,1.f,LLFontGL::LEFT,LLFontGL::getFontSansSerifBold());
    print(mParcelCaption.wide,h.place.x,mid-8,muted,h.place.width,.90f,LLFontGL::LEFT);
    star(F32(h.favorite.x+h.favorite.width/2),F32(mid),7.f,mFavorited?accent:muted,mFavorited);
    const LLRect search=box(h.search,28);
    AurexaProfileDraw::rounded(search,8.f,AurexaProfileDraw::mix(fill,ink,.13f),AurexaProfileDraw::mix(fill,ink,.10f));
    AeloRPDraw::icon(Icon::Search,centered(search.mLeft+13,mid,14,14),muted,1.6f);
    static const LLWString shortSearch=utf8str_to_wstring("Search");
    static const LLWString fullSearch=utf8str_to_wstring("Search places and tools");
    print(h.search.width>165?fullSearch:shortSearch,search.mLeft+26,mid,ink,h.search.width-30,.94f,LLFontGL::LEFT);
    mBarBalance.set(gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?"L$ ••••":
        AeloWallet::shown(mBalanceLabel,LLFontGL::getFontSansSerifBold(),F32(h.wallet.width-3)/.94f));
    print(mBarBalance.wide,h.wallet.x+h.wallet.width/2,mid,AeloWallet::change()?AeloWallet::tone(AeloWallet::change(),ink):ink,h.wallet.width-3,.94f,LLFontGL::HCENTER,LLFontGL::getFontSansSerifBold());
    if (h.clock.width) print(mClockCaption.wide,h.clock.x+h.clock.width/2,mid,muted,h.clock.width,.90f);
    if (h.performance.width) print(mPerfCaption.wide,h.performance.x+h.performance.width/2,mid,muted,h.performance.width,.90f);
    icon(Icon::Back,h.back,mPlaceBack->getEnabled()?ink:muted%.5f,13);
    icon(Icon::Forward,h.forward,mPlaceForward->getEnabled()?ink:muted%.5f,13);
    icon(Icon::Voice,h.voice,voiceOn()?accent:LLVoiceClient::getInstance()->voiceEnabled()?ink:muted%.5f);
    icon(gSavedSettings.getBOOL("MuteAudio")?Icon::Muted:Icon::Speaker,h.mute,ink);
    icon(Icon::Sliders,h.mixer,ink);icon(Icon::Settings,h.renderer,ink);icon(Icon::Bell,h.alerts,ink);
    if (mNoticeCount>0) AurexaProfileDraw::ellipse(centered(h.alerts.x+h.alerts.width-5,mid+8,6,6),accent);
    icon(Icon::Menu,h.settings,ink);
    LLRect portrait=box(h.avatar);AurexaProfileDraw::ellipse(portrait,bezel);portrait.stretch(-2);
    if (mImage && mImage->hasGLTexture())
        AurexaProfileDraw::rounded(portrait,F32(portrait.getHeight())*.5f,LLColor4::white,LLColor4::white,mImage.get(),
            AurexaProfileDraw::cover(mImage->getWidth(),mImage->getHeight(),portrait.getWidth(),portrait.getHeight()));
    else icon(Icon::Profile,h.avatar,ink);
}

void Orbit::draw()
{
    if(signatureHUD()){mInkMotion={};drawSignatureTools();drawStrip();drawLandings();return;}
    LL_PROFILE_ZONE_NAMED("Orbit HUD draw");
    const bool paintedHeader=mBar && !mOrbitThemeBar && !mSidekick;
    AeloCrafted::headerBottom=paintedHeader?mBarRect.mBottom:0;AeloCrafted::headerTop=paintedHeader?mBarRect.mTop:0;
    AeloReference::headerBottom=paintedHeader?mBarRect.mBottom:0;AeloReference::headerTop=paintedHeader?mBarRect.mTop:0;
    const F64 debugStart = mHudDebug ? F64(LLTimer::getTotalSeconds()) : 0.;
    const auto& theme=AurexaThemePalette::current();
    const auto* pack = AeloHudPack::active();
    using PackArt = AeloHudPack::Art;
    const auto premiumStyle=AurexaGlass::premiumStyle();
    const bool nativeTheme=!pack&&AeloNativePremium::find(premiumStyle)!=nullptr;
    const bool isoline=nativeTheme && AeloNativePremium::isIsoline(premiumStyle);
    const bool meridian=nativeTheme && AeloNativePremium::isMeridian(premiumStyle);
    const auto* celestial=meridian ? &AeloNativePremium::Meridian::palette() : nullptr;
    const bool signatureKeys=nativeTheme && AeloNativePremium::isSignature(premiumStyle);
    const bool outlineDock = !pack && AurexaGlass::standard();
    const bool studio = outlineDock && AeloStandard::studio();
    const bool desktop = outlineDock && AeloStandard::desktop();
    const bool mac = desktop && AeloStandard::mac();
    // The other layouts have one Mac menu strip. Halo keeps its three floating
    // pieces, in the Dock's pale glass and with its dark ink.
    const bool macMenu = mac && mBar && !haloLayout();
    const bool glassMenu = macMenu && AeloStandard::macGlass();
    const bool win = desktop && AeloStandard::win();
    const bool grouped = studio || desktop;
    const auto isoPalette=AeloNativePremium::Isoline::paper(premiumStyle);
    const auto& ink=grouped ? AeloStandard::look.ink : signatureKeys ? isoPalette.ink : pack ? pack->text : theme.text;
    const auto mutedInk = grouped ? AeloStandard::look.muted : signatureKeys ? isoPalette.muted : pack ? AeloAppearance::readable(AurexaProfileDraw::mix(pack->text, pack->surface, .23f),
        pack->raised, 4.5f) : theme.muted;
    const auto& accent=grouped ? AeloStandard::look.accent : celestial ? celestial->accent : pack ? pack->accent : theme.accent;
    // Only the menu strip is over a dark scrim. Keep ink on the pale search
    // fields, profile badge, Dock, popovers and floating instruments dark.
    const auto* atelierSkin=nativeTheme ? AeloAtelier::find(premiumStyle) : nullptr;
    const bool atelierHalo=atelierSkin && mBar && haloLayout();
    const LLColor4 menuInk = atelierHalo ? AeloAppearance::rgb(atelierSkin->barInk) : glassMenu ? LLColor4::white : ink;
    const LLColor4 menuDetail = atelierHalo ? menuInk%.85f : glassMenu ? LLColor4::white % .96f : mutedInk;
    const LLColor4 edge=celestial ? celestial->rim : pack ? pack->edge : AurexaProfileDraw::mix(theme.frame,accent,.64f);
    const F32 lighting = .30f * mNightSurface;
    const LLColor4 paper = signatureKeys ? isoPalette.face : pack ? pack->surface : AurexaProfileDraw::mix(theme.surface, theme.frame, lighting);
    const LLColor4 raised=signatureKeys ? isoPalette.raised : pack ? pack->raised : AurexaProfileDraw::mix(paper,ink,.095f);
    const bool modern = !pack && AeloAppearance::enabled();
    const bool premiumKeys=nativeTheme && illustratedDockKeys();
    const bool reduced = AeloHudPack::reduceDockMotion();
    const F64 now=LLFrameTimer::getElapsedSeconds();
    static LLCachedControl<bool> premiumMotion(gSavedSettings, "AurexaPremiumMotion", true);
    static LLCachedControl<bool> buttonFeedback(gSavedSettings, "RPOrbitButtonFeedback", true);
    const bool animatePaint = premiumKeys && !signatureKeys && !atelierSkin && !reduced && !mEditingTools &&
        !(mHaloCalm && !mHaloPeek) && premiumMotion() && buttonFeedback() &&
        AeloNativePremium::artwork.motion && gFocusMgr.getAppHasFocus();
    const auto* keyCapture = gFocusMgr.getMouseCapture();
    const auto pointerOn = [&](const LLButton* key)
    {
        return !mPointerCovered && (!keyCapture || keyCapture == key) && key->getVisible() &&
            key->getEnabled() && key->getRect().pointInRect(mMouse.mX,mMouse.mY);
    };
    // Feed the illustrated end caps before drawing any tray. Crossing directly
    // from one key to another keeps the same reel, foliage or light in motion.
    bool overPaint = animatePaint && (pointerOn(mOverflow) || std::any_of(mRail.begin(),mRail.end(),pointerOn));
    S32 frontDock = -1, frontSlot = -1;
    if (animatePaint && !overPaint)
    {
        for (S32 dock=0; dock<S32(mDockButtons.size()) && !overPaint; ++dock)
            for (S32 i=0; i<mDockVisible[dock]; ++i)
                if (pointerOn(mDockButtons[dock][i]))
                {
                    overPaint = true;
                    frontDock = dock;
                    frontSlot = i;
                    break;
                }
    }
    AeloDockMotion::setHover(premiumStyle,now,overPaint,animatePaint);
    const bool inkTheme=premiumKeys && premiumStyle==AeloInkMischief::id &&
        AeloNativePremium::artwork.id==AeloInkMischief::id;
    if (!inkTheme || (mHaloCalm && !mHaloPeek)) mInkMotion={};
    AeloMotion::step(mCalmPill);
    if (mRidge && mHaloCalm && !mHaloPeek)
    {
        drawRidge(); // Calm: the land sinks until only its line is left
        if (mLiving.tucked) nearbyLines(true);
        return;
    }
    if (mHaloCalm && !mHaloPeek)
    {
        if (mWings)
        {
            // A sliver of sky, with the sun on it, shows where the HUD went.
            // The same edge hover, click and shortcut still restore the HUD.
            calmMeridian();
            if (mLiving.tucked) nearbyLines(true);
            return;
        }
        // Calm mode: only a quiet pill with where you are.
        mCalmPill.show(true);
        const F32 a = mCalmPill.alpha();
        const S32 w = getRect().getWidth(), h = getRect().getHeight();
        const LLRect pill = centered(w / 2, h - 28 + ll_round(mCalmPill.lift(6.f)), llmin(320, w - 40), 32);
        if (grouped) AeloStandard::dock(pill, a);
        else AurexaProfileDraw::rounded(pill, 16.f, paper % (.66f * a), paper % (.66f * a));
        print(mRegionCaption.wide, pill.getCenterX(), pill.getCenterY(), ink % a, pill.getWidth() - 24);
        if (!mCalmPill.resting()) dirtyRect();
        return;
    }
    mCalmPill.show(false);
    const auto premiumScene = pack||nativeTheme ? AeloPremiumScenes::Style::None : AurexaGlass::premiumScene();
    // Standard themes use the redesign's dock: one calm tray in the theme's
    // own colours and flat labelled keys. Premium, scene, HUD-pack and
    // character themes keep their authored dock art.
    const bool mockDock = !pack && !nativeTheme && premiumScene == AeloPremiumScenes::Style::None;
    // Halo owns its clean keys and icons. The theme still owns the surrounding
    // header, dock and rail artwork.
    const bool haloPaint = haloLayout() && mBar && !pack;
    AeloInkMischief::Frame inkFrame;
    if (inkTheme)
    {
        inkFrame=mInkMotion.advance(now,mUnreadIMs,!reduced && AeloReference::animateContent);
        if (inkFrame.moving()) dirtyRect();
    }
    const F32 packPhase = pack ? AeloHudPack::motionPhase() : -1.f;
    const auto packPlate = [&](LLRect box, PackArt art, AurexaProfileDraw::Shape shape,
        F32 alpha, F32 hover, bool selected, bool vertical = false)
    {
        if (box.getWidth() < 4 || box.getHeight() < 4) return;
        const bool button = art == PackArt::Button || art == PackArt::Status;
        const auto stateArtwork = button && selected ? PackArt::Selected : button && hover > .20f ? PackArt::Hover : art;
        if (AeloHudPack::drawChrome(stateArtwork, box, alpha, vertical)) return;
        const F32 radius = F32(pack->radius);
        const auto rim = AurexaProfileDraw::mix(edge, accent, selected ? 1.f : hover * .72f);
        const auto face = AurexaProfileDraw::mix(raised, accent, selected ? .20f : hover * .11f);
        AurexaProfileDraw::silhouette(box, shape, rim % alpha, rim % alpha, radius);
        box.stretch(-1);
        AurexaProfileDraw::silhouette(box, shape, face % alpha, paper % alpha, radius);
        AeloHudPack::draw(art, box, alpha, vertical);
        if (art == PackArt::Button || art == PackArt::Status)
        {
            if (selected) AeloHudPack::draw(PackArt::Selected, box, alpha);
            else if (hover > 0.f) AeloHudPack::draw(PackArt::Hover, box, alpha * hover);
        }
        AeloHudPack::drawMotion(art, box, packPhase, alpha, vertical, mLightEffects);
    };
    const auto packButton = [&](const LLButton* control, const LLRect& box, F32 hover, bool status = false)
    {
        const bool selected = control->getToggleState() || gFocusMgr.getMouseCapture() == control || control->hasFocus();
        packPlate(box, status ? PackArt::Status : PackArt::Button, pack->button,
            control->getEnabled() ? 1.f : .52f, hover, selected);
    };
    const auto packDockButton = [&](const LLButton* control, const LLRect& box, F32 hover, F32 offset)
    {
        const F32 alpha = control->getEnabled() ? 1.f : .52f;
        if (AurexaGlass::drawPackDockKey && AurexaGlass::drawPackDockKey(box, alpha, hover,
            control->getToggleState() || control->hasFocus(), gFocusMgr.getMouseCapture() == control, offset)) return;
        packButton(control, box, hover);
    };
    const auto hovered = [&](const LLButton* button) {
        return button->getEnabled() && button->isHighlighted() && button->getRect().pointInRect(mMouse.mX, mMouse.mY);
    };
    const auto studioKey = [&](const LLButton* button, bool active = false)
    {
        if (!button->getVisible()) return;
        const F32 hover = llmax(hovered(button) ? 1.f : 0.f, button->aurexaReleaseGlow());
        AeloStandard::key(button->getRect(), button->getEnabled() ? 1.f : .5f,
            active || button->getToggleState() || gFocusMgr.getMouseCapture() == button || button->hasFocus(),
            llclamp(hover, 0.f, 1.f), AeloStandard::look, button);
    };
    const auto studioIcon = [&](AeloIcons::Icon icon, const LLRect& bounds, F32 alpha, bool active = false)
    {
        AeloIconDraw::draw(icon, bounds, (active ? accent : ink) % alpha, AeloAppearance::tokens.increaseContrast, false);
    };
    const auto menuKey = [&](const LLButton* button, bool active = false)
    {
        if (!glassMenu) return studioKey(button, active);
        if (!button->getVisible() || !button->getEnabled()) return;
        const bool pressed = gFocusMgr.getMouseCapture() == button;
        const bool focused = button->hasFocus();
        const F32 amount = pressed || active || focused || button->getToggleState() || hovered(button)
            ? 1.f : llclamp(button->aurexaReleaseGlow(), 0.f, 1.f);
        if (amount <= .01f) return;
        LLRect well(button->getRect());
        well.stretch(-1);
        if (focused)
        {
            AeloStandard::even(well, 9.f, menuInk % .76f);
            well.stretch(-1);
        }
        // Darken the scene beneath a selected menu command. A white wash
        // would reduce contrast over sky, snow and white interior walls.
        AeloStandard::even(well, 8.f, LLColor4::black % (focused ? .75f : pressed ? .46f : active ? .34f : .24f * amount));
    };
    const auto include = [](LLRect& bounds, const LLButton* button)
    {
        if (!button->getVisible()) return;
        if (bounds.isEmpty()) bounds = button->getRect();
        else bounds.unionWith(button->getRect());
    };
    const auto studioTray = [&](const auto& controls, S32 padding)
    {
        LLRect tray;
        for (const auto* control : controls) include(tray, control);
        if (tray.isEmpty()) return;
        tray.stretch(padding);
        tray.intersectWith(getLocalRect());
        AeloStandard::dock(tray, 1.f);
    };
    const auto isolinePage = nativeTheme ? AurexaGlass::isoline(nullptr) : std::nullopt;
    const auto haloPanel = [&](const LLRect& box, F32 alpha, F32 radius)
    {
        if (grouped) return AeloStandard::dock(box, alpha);
        if (isolinePage)
        {
            // A pop-over is a piece of the same land as the HUD below it.
            AeloNativePremium::Isoline::crest(this, box, radius, 9.f, *isolinePage, alpha);
            return;
        }
        // The window frame fits inside the card, including while a pop-over is
        // captured for its opening animation. Inner rows remain quiet surfaces.
        if (nativeTheme && AurexaGlass::nativeSurface(AeloNativePremium::Surface::Chat, box, alpha, 0.f, !mLightEffects)) return;
        AurexaProfileDraw::rounded(box, radius, ink % (.10f * alpha), ink % (.10f * alpha));
        LLRect face(box);
        face.stretch(-1);
        AurexaProfileDraw::rounded(face, radius - 1.f, paper % (.97f * alpha), paper % (.97f * alpha));
    };
    // One payment: which way it went, who with and what for, and how much.
    const auto moneyRow = [&](const LLRect& row, const AeloWallet::Entry& entry, F32 alpha, S32 margin)
    {
        const S32 y = row.getCenterY(), left = row.mLeft + 56, right = row.mRight - margin;
        const LLColor4 tone = entry.failed ? LLColor4(mutedInk) : AeloWallet::tone(entry.amount, ink);
        LLRect disc(row.mLeft + 12, y + 16, row.mLeft + 44, y - 16);
        AurexaProfileDraw::rounded(disc, 16.f, tone % (.16f * alpha), tone % (.16f * alpha));
        disc.stretch(-8);
        AeloRPDraw::icon(entry.amount > 0 ? AeloIcons::Icon::Download : AeloIcons::Icon::Upload, disc, tone % alpha, 2.f);
        const std::string amount = entry.failed ? std::string("Not sent") : AeloWallet::amount(entry.amount);
        const S32 room = AeloRPDraw::textWidth(amount, true);
        AeloRPDraw::text(AeloWallet::title(entry), left, y + 10, ink % alpha, true, right - room - 10 - left);
        AeloRPDraw::text(amount, right, y + 10, tone % alpha, true, room + 4, 2);
        AeloRPDraw::text(AeloWallet::detail(entry) + " \xC2\xB7 " + AeloWallet::ago(entry.when), left, y - 10, mutedInk % alpha, false, right - left);
    };
    const auto paintDisc = [&](LLButton* control, const LLColor4& color, F32 sweep = 1.f,
        bool gauge = false) {
        if (!control->getVisible()) return;
        const bool pressed = control->hasMouseCapture();
        const F32 feedback = llmax(hovered(control) ? 1.f : 0.f, control->aurexaReleaseGlow());
        if (grouped && gauge)
        {
            const LLRect& box = control->getRect();
            studioKey(control);
            if (control == mGauges[2] && (mPerfLabel == "Poor" || mPerfLabel == "Busy"))
                gl_rect_2d(centered(box.getCenterX(), box.mTop - 4, 10, 2), color);
            return;
        }
        if (pack)
        {
            packButton(control, control->getRect(), feedback, gauge);
            return;
        }
        if (haloPaint || (grouped && control == mPortrait))
        {
            const LLRect& box = control->getRect();
            const LLColor4 rim = AurexaProfileDraw::mix(edge, accent, feedback * .6f);
            AurexaProfileDraw::ellipse(box, rim);
            LLRect face(box);
            face.stretch(-1);
            AurexaProfileDraw::ellipse(face, paper);
            return;
        }
        if(nativeTheme)
        {
            AurexaGlass::buttonChrome(control->getRect(),control->getEnabled()?1.f:.5f,
                control->getToggleState(),pressed,control->hasFocus(),feedback,false,!mLightEffects,0.f,true);
            return;
        }
        if (premiumScene != AeloPremiumScenes::Style::None)
        {
            AeloPremiumScenes::button(control->getRect(), premiumScene, control->getEnabled() ? 1.f : .5f,
                control->getToggleState(), pressed, control->hasFocus() ? 1.f : feedback, true, !mLightEffects);
            return;
        }
        if (gauge && modern)
        {
            const auto bounds = control->getRect();
            const F32 radius = AeloAppearance::controlRadius(bounds);
            const auto profile = AeloAppearance::tokens.shape;
            const auto edge = AurexaProfileDraw::mix(paper, color, .45f + feedback * .25f);
            AeloAppearance::plate(bounds, radius, edge, edge, profile);
            LLRect inner(bounds);
            inner.stretch(-2);
            const auto face = pressed ? raised : paper;
            AeloAppearance::plate(inner, radius - 2.f, AurexaProfileDraw::mix(face, color, .09f), face, profile);
            return;
        }
        if (gauge && (AurexaGlass::cuteCollection() ||
            (AurexaGlass::buttonStylesEnabled() && AurexaGlass::hudButtonFeedback())))
        {
            AurexaGlass::buttonChrome(control->getRect(), 1.f, false, pressed, control->hasFocus(),
                feedback, false, !mLightEffects, lighting, true);
            return;
        }
        const F32 blend = pressed ? .7f : control->hasFocus() ? .55f : feedback * .3f;
        disc(control->getRect(), AurexaProfileDraw::mix(paper, raised, blend),
            AurexaProfileDraw::mix(color, accent, blend), mStyle, sweep);
    };
    const auto paintChip = [&](LLButton* button, F32 radius, bool resting = false)
    {
        if (!button->getVisible()) return;
        if (grouped && mPage != Page::Wheel) return studioKey(button, resting);
        const bool focus = button->hasFocus() || button->hasMouseCapture();
        const bool hover = hovered(button);
        if (!focus && !hover && !resting) return;
        if (haloPaint && mPage != Page::Wheel)
        {
            // Halo rows: a soft wash, nothing more.
            const LLColor4 wash = ink % (focus ? .10f : .07f);
            AurexaProfileDraw::rounded(button->getRect(), 10.f, wash, wash);
            return;
        }
        if (pack) packButton(button, button->getRect(), hover ? 1.f : 0.f);
        else if (premiumScene != AeloPremiumScenes::Style::None)
            AeloPremiumScenes::button(button->getRect(), premiumScene, button->getEnabled() ? 1.f : .5f,
                button->getToggleState(), button->hasMouseCapture(), focus || hover ? 1.f : 0.f, true, !mLightEffects);
        else
            AurexaGlass::orbitPanel(button->getRect(), button->getEnabled() ? 1.f : .5f,
                radius, focus, hover ? 1.f : 0.f);
    };
    const auto& hdr=mIllustratedHeader;
    // The field can be pale on a dark theme (and vice versa). Use the ink
    // authored for that particular material instead of the window palette.
    const auto keyInk=!hdr.theme?menuInk:hdr.instruments.inlaid?
        AeloNativePremium::referenceInk(hdr.theme->searchInk):
        AeloReference::active?AeloNativePremium::referenceKeyInk():AeloNativePremium::referenceInk(hdr.theme->ink);
    const auto keyMuted=hdr.theme?keyInk:menuDetail;
    const bool keyMotion=!reduced && (!hdr.theme ||
        (AeloReferenceHeader::animateContent && AeloNativePremium::artwork.motion));
    const bool keysInSearch=hdr.theme && hdr.instruments.inlaid && !hdr.search.isEmpty() &&
        hdr.theme->id!=AeloInkMischief::id;
    const auto headerFeedbackRect=[&](const LLRect& box) {
        if (!hdr.theme) return box;
        const S32 room=keysInSearch?hdr.search.getHeight()-2:hdr.pixel()&&hdr.instruments.inlaid?hdr.location.getHeight():28;
        const S32 h=llmin(box.getHeight(),llclamp(room,16,28));
        return centered(box.getCenterX(),box.getCenterY(),llmin(box.getWidth(),h),h);
    };
    const auto ringGlyph=[&](LLButton* control,S32 mark,const LLColor4& color){
        if (!control->getVisible()) return;
        const auto& box=control->getRect();
        const bool painted=hdr.theme && control!=mMiniRail;
        const F32 zoom=painted?llclamp((headerFeedbackRect(box).getHeight()-2)/24.f,.55f,.75f):
            llclamp(box.getHeight()/42.f,.65f,1.55f);
        glyph(mark,box.getCenterX(),box.getCenterY(),color,zoom,painted);
    };
    const bool hide=gSavedSettings.getBOOL("ObscureBalanceInStatusBar");
    const F32 gainAge=F32(now-mBalanceSince);
    // Shared instruments and Atelier keep their own stationary geometry.
    const auto premiumGesture = [&](const LLButton* button, const LLRect& face, S32 atlasSlot = -1)
    {
        if (!nativeTheme || signatureKeys || mEditingTools || !button->getVisible()) return;
        const bool over = pointerOn(button);
        const auto pose = button->premiumGesturePose(face,premiumStyle,over,over && keyCapture == button,1.f,true);
        button->drawPremiumGesture(face,pose,1.f,atlasSlot);
    };
    if (mSidekick)
        drawSidekick(now, reduced || AeloAppearance::tokens.reduceMotion || !premiumMotion() || !gFocusMgr.getAppHasFocus());
    else
    {
    if (mIllustratedHeader.theme)
    {
        mBarBalance.set(hide?"L$ ••••":AeloWallet::shown(mBalanceLabel));
        if (!hdr.instruments.inlaid)
        {
            // Underlap the illustrated frame; its own edge is the upper trim.
            AurexaGlass::nativeSurface(AeloNativePremium::Surface::Utility,hdr.mount,1.f,0.f,!mLightEffects);
        }
        mIllustratedHeader.draw(mBarName.wide,mBarBalance.wide,mRegionCaption.wide,mBarAlerts.wide,mBadgeCaption.wide,
                                mHeading,mImage.get(),inkFrame.landscape);
        const auto& keys=hdr.instruments.keys;
        const S32 cy=hdr.controls.getCenterY(), rule=llmin(9,keys.key/4);
        for (const auto first:{keys.back.width?keys.back:keys.favorite,keys.label,keys.clock})
            if (first.width) gl_line_2d(first.x-5,cy+rule,first.x-5,cy-rule,keyInk%.25f);
        if (hdr.instruments.inlaid && hdr.theme->id!=AeloInkMischief::id)
            gl_line_2d(hdr.controls.mLeft,cy+rule,hdr.controls.mLeft,cy-rule,keyInk%.32f);
        indicatePixelAction(mIllustratedHeader,mPixelActions,mMouse.mX,mMouse.mY);
        const auto focusInk=AeloNativePremium::referenceInk(mIllustratedHeader.theme->ink,.75f);
        for (auto* control : {mPortrait,mGauges[0],mDome,mBarSearch,mGauges[3],mGauges[4],mSettingsKey})
        {
            if (!control->getVisible() || (!hovered(control) && !control->hasFocus())) continue;
            const auto& well=control==mGauges[3]&&!mIllustratedHeader.pixel()?mIllustratedHeader.alerts:
                control==mSettingsKey?mIllustratedHeader.settings:
                control==mPortrait?mIllustratedHeader.name:control->getRect();
            gl_line_2d(well.mLeft,well.mBottom,well.mRight,well.mBottom,focusInk);
        }
    }
    else if (mOrbitThemeBar)
    {
        drawOrbitInstruments();
    }
    else if (mRidge) drawRidge();
    else if (mFirmament) drawMeridianHeader();
    else if (mBar)
    {
        const S32 middle = mBarRect.getCenterY();
        const bool halo = haloLayout();
        // Premium themes have an authored header, separate from dock artwork.
        // The native painter repeats only its quiet center, preserving end caps.
        if (halo && isoline)
        {
            namespace Mesh = AeloNativePremium::Isoline;
            const bool dark=premiumStyle=="isoline_dark";
            const auto& page=isoPalette;
            Mesh::plate(mBarRect,12.f,page.rule,page.face);
            const auto home=mIsolineHome->getRect();
            const F32 contourTime=Mesh::phase(true);
            if (hovered(mIsolineHome) || mIsolineHome->hasFocus())
                Mesh::plate(home,9.f,page.rule,page.raised);
            Mesh::mark(centered(home.mLeft+19,middle,32,32),page.ink,contourTime);
            if (home.getWidth()>100)
            {
                static const LLWString brand=utf8str_to_wstring("aelo");
                static const LLWString name=utf8str_to_wstring("ISOLINE");
                print(brand,home.mLeft+39,middle,ink,41,1.22f,LLFontGL::LEFT,LLFontGL::getFontSansSerifBold());
                print(name,home.mLeft+85,middle,mutedInk,63,1.f,LLFontGL::LEFT,LLFontGL::getFontSansSerifBold());
            }
            for (const S32 x : {home.mRight+6,mHaloYou.mRight+12})
                gl_rect_2d(x,middle+14,x+1,middle-14,page.rule);

            // Continue the region contour only across unused horizontal space.
            const LLRect gutter(mHaloWhere.mRight+16,middle+14,mBarSearch->getRect().mLeft-16,middle-14);
            if (gutter.getWidth()>=72) Mesh::contour(gutter,contourTime,page.muted,.72f);
            if (mIsolineWhite->getVisible() && mIsolineDark->getVisible())
            {
                LLRect track=mIsolineWhite->getRect();
                track.unionWith(mIsolineDark->getRect());
                Mesh::plate(track,17.f,page.raised,page.raised);
                for (auto* choice : {mIsolineWhite,mIsolineDark})
                {
                    const bool night=choice==mIsolineDark;
                    const bool chosen=night==dark;
                    LLRect tab=choice->getRect();
                    tab.stretch(-2);
                    if (chosen || hovered(choice) || choice->hasFocus())
                    {
                        const LLColor4 color=chosen?ink:page.rule;
                        Mesh::plate(tab,15.f,choice->hasFocus()?page.muted:color,color);
                    }
                    const LLColor4 tone=chosen?page.face:ink;
                    AeloRPDraw::icon(night?AeloIcons::Icon::Moon:AeloIcons::Icon::Sky,
                        centered(tab.mLeft+16,middle,16,16),tone);
                    AeloRPDraw::text(night?"Dark":"White",tab.mLeft+29,middle,tone,true,tab.getWidth()-30);
                }
            }
            else if (mIsolineFinish->getVisible())
            {
                const auto box=mIsolineFinish->getRect();
                Mesh::plate(box,17.f,hovered(mIsolineFinish)||mIsolineFinish->hasFocus()?page.ink:page.rule,page.raised);
                AeloRPDraw::icon(dark?AeloIcons::Icon::Moon:AeloIcons::Icon::Sky,centered(box.getCenterX(),middle,17,17),ink);
            }
            for (LLButton* tool : {mSettingsKey,mAudioMixer,mAudioMute,mVoiceKey,mGauges[3]})
            {
                if (!tool->getVisible()) continue;
                const auto box=tool->getRect();
                const LLColor4 well=hovered(tool)?page.rule:page.raised;
                Mesh::plate(centered(box.getCenterX(),middle,32,32),16.f,tool->hasFocus()?ink:well,well);
            }
        }
        else if (atelierHalo)
        {
            namespace Art=AeloNativePremium::Atelier;
            const auto& skin=*atelierSkin;
            for(const auto* panel:{&mHaloYou,&mHaloWhere,&mHaloAlerts})
                Art::trim(skin,AeloAtelier::Bar,*panel,1.f);
            Art::crest(skin,mHaloWhere,1.f);
            const S32 badge=ll_round(mBarRect.getHeight()*48.f/55.f);
            const S32 bx=mGauges[0]->getRect().mLeft-badge/2-2;
            if(Art::ready(skin))
                Art::sprite(AeloAtelier::Badge,centered(bx,middle,badge,badge),1.f);
            else AeloRPDraw::icon(AeloIcons::Icon::Profile,centered(bx,middle,21,21),menuInk);
            const auto wallet=mGauges[0]->getRect();
            print(mBarName.wide,wallet.mLeft,middle+8,menuInk,wallet.getWidth()-2,1.f,
                LLFontGL::LEFT,LLFontGL::getFontSansSerifBold());
            Art::trim(skin,AeloAtelier::Bar,mGauges[2]->getRect(),1.f);
            if(mRPLabel->getVisible())
            {
                auto playback=mRPLabel->getRect();
                playback.unionWith(mRPPause->getRect());
                Art::trim(skin,AeloAtelier::Bar,playback,1.f);
            }
        }
        else if (halo && nativeTheme)
        {
            // Each Halo bar (you, where you are, the alerts) wears its own
            // complete header, so the art never stretches across the gaps.
            // The caps sit in 16px beside each bar, keeping its calm well
            // exactly under the bar's controls; round keys share one frame.
            const S32 artCap=AeloPixelBlush::active?AeloPixelBlush::headerCap:AeloEditorial::active?AeloEditorial::headerCap:AeloReference::enabled()?AeloReference::headerCap:AeloCrafted::enabled()?AeloCrafted::headerCap(AeloCrafted::active):16;
            for (const LLRect* bar : {&mHaloYou, &mHaloWhere, &mHaloAlerts})
                if (!bar->isEmpty())
                    AurexaGlass::nativeSurface(AeloNativePremium::Surface::TopBar,
                        LLRect(bar->mLeft - artCap, mBarRect.mTop, bar->mRight + artCap, mBarRect.mBottom), 1.f, 0.f, !mLightEffects);
            if(AeloEditorial::active&&!mHaloWhere.isEmpty())
                AeloNativePremium::editorialCompassRose(centered(mHaloWhere.mRight+artCap/2,mBarRect.getCenterY(),54,54),mHeading);
        }
        else if (macMenu)
        {
            // The menu strip stops at the same lower edge as its controls.
            // Use the main view, which excludes the OS frame and viewer menus.
            LLRect menu = getLocalRect();
            menu.mBottom = mBarRect.mBottom;
            AeloStandard::header(menu, 1.f);
            // Only separate adjacent controls, never empty space in a
            // collapsed group. The menu is one continuous sheet.
            const auto divider = [&](const LLButton* a, const LLButton* b)
            {
                if (!a->getVisible() || !b->getVisible()) return;
                const S32 gap = b->getRect().mLeft - a->getRect().mRight;
                if (gap < 4 || gap > 12) return;
                const S32 x = a->getRect().mRight + gap / 2;
                gl_rect_2d(x, middle + 9, x + 1, middle - 9, menuInk % (glassMenu ? .30f : .20f));
            };
            divider(mDome, mPlaceBack);
            divider(mGauges[2], mSettingsKey);
        }
        else if (halo && grouped)
        {
            // One surface per group, with the same edges as the tool trays.
            // The rail is painted below from the bounds of its visible keys.
            for (const LLRect* group : {&mHaloYou, &mHaloWhere, &mHaloAlerts})
            {
                if (group->isEmpty()) continue;
                if (win) AeloStandard::header(*group, 1.f);
                else AeloStandard::dock(*group, 1.f);
            }
        }
        else if (halo)
        {
            // Ordinary themes keep Halo's floating capsules in their own palette.
            const LLRect searchRound = mBarSearch->getVisible() ? mBarSearch->getRect() : LLRect();
            const LLRect bellRound = mGauges[3]->getVisible() ? mGauges[3]->getRect() : LLRect();
            const LLRect muteRound = mAudioMute->getVisible() ? mAudioMute->getRect() : LLRect();
            const LLRect mixerRound = mAudioMixer->getVisible() ? mAudioMixer->getRect() : LLRect();
            const LLRect rendererRound = mSettingsKey->getVisible() ? mSettingsKey->getRect() : LLRect();
            const LLRect voiceRound = mVoiceKey->getVisible() ? mVoiceKey->getRect() : LLRect();
            const std::array<const LLRect*, 9> capsules{&mHaloYou, &mHaloWhere, &searchRound, &bellRound, &voiceRound, &muteRound, &mixerRound, &rendererRound, &mHaloRail};
            for (const LLRect* shape : capsules)
            {
                const LLRect& capsule = *shape;
                if (capsule.isEmpty()) continue;
                if (!pack && AurexaGlass::standard()) { AeloStandard::dock(capsule, 1.f); continue; }
                const F32 radius = F32(llmin(capsule.getWidth(), capsule.getHeight())) * .5f;
                const LLColor4 rim = pack ? edge % .92f : ink % .09f, fill = pack ? raised : paper % .86f;
                AurexaProfileDraw::rounded(capsule, radius, rim, rim);
                LLRect face(capsule);
                face.stretch(-1);
                AurexaProfileDraw::rounded(face, radius - 1.f, fill, pack ? paper : fill);
            }
        }
        else if (nativeTheme)
            AurexaGlass::nativeSurface(AeloNativePremium::Surface::TopBar,mBarRect,1.f,0.f,!mLightEffects);
        else if (pack)
        {
            AurexaProfileDraw::rounded(mBarRect, 12.f, edge % .92f, edge % .92f);
            LLRect face(mBarRect);
            face.stretch(-1);
            AurexaProfileDraw::rounded(face, 11.f, raised, paper);
        }
        else if (win) AeloStandard::header(mBarRect, 1.f);
        else if (AurexaGlass::standard())
        {
            // The redesign's bar: one calm rounded strip in the theme's own
            // colours. The outline themes' dock backdrop is the legacy
            // full-width bottom bar and fills everything below its top edge,
            // so it must never be used for this strip.
            AeloStandard::dock(mBarRect, 1.f);
        }
        else
        {
            LLRect controls(mBarRect);
            controls.stretch(-6);
            // Clip to the bar so no theme's backdrop can spill over the world.
            AurexaGlass::dockBackdrop(controls, mBarRect, 1.f, true, 1, nullptr, !mLightEffects);
        }
        if (studio || win || (mac && halo))
        {
            const auto rule = [&](S32 x) { gl_rect_2d(x, middle + 10, x + 1, middle - 10, ink % .16f); };
            if (halo)
            {
                rule(mGauges[0]->getRect().mLeft - 3);
                if (!mRPLabel->getVisible()) rule(mGauges[1]->getRect().mLeft - 3);
                if (mBarSearch->getVisible()) rule(mBarSearch->getRect().mRight + 4);
            }
            else
            {
                rule(mGauges[0]->getRect().mLeft - 6);
                rule(mSettingsKey->getRect().mLeft - 2);
                rule(mPortrait->getRect().mLeft - 4);
            }
        }
        // Location on the left: heading, region, then parcel.
        {
            static const std::array<LLWString, 8> headings{utf8str_to_wstring("N"), utf8str_to_wstring("NE"),
                utf8str_to_wstring("E"), utf8str_to_wstring("SE"), utf8str_to_wstring("S"), utf8str_to_wstring("SW"),
                utf8str_to_wstring("W"), utf8str_to_wstring("NW")};
            const F32 degrees = std::fmod(std::fmod(mHeading, 360.f) + 360.f, 360.f);
            const S32 placeLeft = halo ? mCompass.mLeft - 6 : mBarRect.mLeft;
            const auto mark = centered(placeLeft + 26, middle, 28, 28);
            if (mac)
            {
                // A live bearing around the initials. North travels around
                // the dial as the camera turns; the reading remains level.
                const F32 north = F_PI_BY_TWO + degrees * DEG_TO_RAD;
                const F32 x = F32(mark.getCenterX()), y = F32(middle);
                const F32 emphasis = mDome->hasFocus() ? 1.f : llclamp(mDomeHover, 0.f, 1.f);
                if (emphasis > .01f)
                    AurexaProfileDraw::ellipse(mark, (glassMenu ? LLColor4::black : ink) % (emphasis * .25f));
                arc(x, y, 13.f, 13.f, north + .28f, north + F_TWO_PI - .28f,
                    menuInk % (AeloAppearance::tokens.increaseContrast ? 1.f : .48f + emphasis * .42f), 48);
                arc(x, y, 13.f, 13.f, north - .14f, north + .14f, menuInk, 6);
                arc(x, y, 12.f, 12.f, north - .13f, north + .13f, menuInk, 6);
            }
            else if (win) AeloStandard::even(mark, 5.f, accent);
            else if (outlineDock) drawStandardBearing(mark,llclamp(mDomeHover,0.f,1.f));
            else
            {
                const LLColor4 ring = AurexaProfileDraw::mix(edge, accent, mDomeHover > 0.f ? .8f : .35f);
                AurexaProfileDraw::ellipse(mark, ring);
                AurexaProfileDraw::ellipse(centered(mark.getCenterX(), middle, 26, 26), paper);
            }
            const LLColor4 direction = win ? AeloStandard::look.onAccent : grouped ? menuInk : accent;
            print(headings[size_t(ll_round(degrees / 45.f)) % 8], mark.getCenterX(), middle, direction, 26, .82f,
                LLFontGL::HCENTER, LLFontGL::getFontSansSerifBold());
        }
        const S32 textLeft = (halo ? mCompass.mLeft - 6 : mBarRect.mLeft) + 48;
        const S32 textRight = mBarSearch->getVisible() ? mBarSearch->getRect().mLeft - 16
            : mGauges[0]->getVisible() ? mGauges[0]->getRect().mLeft - 16 : mBarRect.mRight - 16;
        const S32 textWidth = llmin(llmin(360, textRight - textLeft),
            mFavoriteHere->getVisible() ? mFavoriteHere->getRect().mLeft - 4 - textLeft : S32_MAX);
        if (textWidth >= 80)
        {
            const bool roleplay = mRPLabel->getVisible();
            print(roleplay ? mRPPlace.wide : mRegionCaption.wide, textLeft, middle + 8, menuInk, textWidth, 1.08f,
                LLFontGL::LEFT, LLFontGL::getFontSansSerifBold());
            print(roleplay ? mRPRoom.wide : halo ? mHaloParcelCaption.wide : mParcelCaption.wide, textLeft, middle - 9,
                menuDetail, textWidth, 1.f, LLFontGL::LEFT);
        }
        if (mBarSearch->getVisible() && halo)
        {
            const auto box = mBarSearch->getRect();
            if (atelierHalo)
            {
                const auto tint=AeloAppearance::rgb(atelierSkin->material);
                const auto outline=AurexaProfileDraw::mix(tint,menuInk,hovered(mBarSearch)?.44f:.20f);
                AeloNativePremium::Atelier::plate(box,F32(atelierSkin->radius),outline,
                    AurexaProfileDraw::mix(tint,menuInk,.045f),1.f);
                const bool hint=box.getWidth()>=116;
                AeloRPDraw::icon(AeloIcons::Icon::Search,centered(hint?box.mLeft+17:box.getCenterX(),middle,15,15),menuInk);
                static const auto words=utf8str_to_wstring("Search Aelo");
                if(hint)print(words,box.mLeft+34,middle,menuDetail,box.getWidth()-41,.97f,LLFontGL::LEFT);
            }
            else if (isoline && box.getWidth()>90)
            {
                const auto& page=isoPalette;
                AeloNativePremium::Isoline::plate(box,16.f,hovered(mBarSearch)||mBarSearch->hasFocus()?ink:page.rule,page.raised);
                AeloRPDraw::icon(AeloHaloIcons::forTool("search"),centered(box.mLeft+17,middle,16,16),ink,2.f);
                static const LLWString hint=utf8str_to_wstring("Search places and tools");
                static const LLWString compactHint=utf8str_to_wstring("Search Aelo");
                print(box.getWidth()>196?hint:compactHint,box.mLeft+34,middle,mutedInk,box.getWidth()-44,1.f,LLFontGL::LEFT);
            }
            else if (grouped)
            {
                menuKey(mBarSearch, mPage == Page::Search);
                AeloIconDraw::draw(AeloHaloIcons::forTool("search"), centered(box.getCenterX(), box.getCenterY(), 20, 20),
                    menuInk, AeloAppearance::tokens.increaseContrast, false);
            }
            else
            {
                if (hovered(mBarSearch)) AurexaProfileDraw::ellipse(box, ink % .08f);
                AeloRPDraw::icon(AeloHaloIcons::forTool("search"), centered(box.getCenterX(), box.getCenterY(), 20, 20), ink, 2.f);
            }
        }
        else if (mBarSearch->getVisible())
        {
            const auto box = mBarSearch->getRect();
            const bool active = mPage == Page::Search || hovered(mBarSearch) || mBarSearch->hasFocus();
            if (grouped) AeloStandard::field(box, 1.f, AeloStandard::look, active ? 1.f : 0.f);
            else if (outlineDock)
            {
                LLRect well(box);
                if (active)
                {
                    const F32 radius=llmin(AeloStandard::innerRadius(),9.f);
                    AeloStandard::even(box,radius,accent);
                    well.stretch(-1);
                }
                AeloStandard::field(well,1.f);
            }
            else
            {
                const LLColor4 rim = AurexaProfileDraw::mix(edge, accent, active ? .8f : 0.f) % (active ? .9f : .45f);
                AurexaProfileDraw::rounded(box, 9.f, rim, rim);
                LLRect well(box);
                well.stretch(-1);
                const LLColor4 fill = AeloReference::active?AeloNativePremium::referenceInk(AeloReference::active->header):AeloCrafted::enabled()?LLColor4(.94f,.89f,.81f,1.f):AurexaProfileDraw::mix(paper, ink, .07f);
                AurexaProfileDraw::rounded(well, 8.f, fill, fill);
            }
            const auto& hintInk = mac ? ink : mutedInk;
            glyph(3, box.mLeft + 16, box.getCenterY(), hintInk, .62f);
            static const LLWString hint = utf8str_to_wstring("Search commands, places and tools");
            print(hint, box.mLeft + 30, box.getCenterY(), hintInk, box.getWidth() - 40, 1.f, LLFontGL::LEFT);
        }
    }
    if (!mIllustratedHeader.theme && !mOrbitThemeBar && !mRidge && !atelierHalo)
    {
        const LLRect portrait=mPortrait->getRect();
        const LLColor4 status=gAgent.isDoNotDisturb()?theme.fills[0]:gAgent.getAFK()?theme.fills[1]:
            mCreating?theme.fills[3]:theme.fills[2];
        const S32 cx=portrait.getCenterX(), cy=portrait.getCenterY(), size=portrait.getWidth();
        const F32 pr=F32(size)*.5f-2.f;
        if (macMenu)
        {
            const bool lit = hovered(mPortrait) || mPortrait->hasFocus() || mPortrait->hasMouseCapture();
            if (lit) AurexaProfileDraw::ellipse(portrait, (glassMenu ? LLColor4::black : ink) % .16f);
            arc(F32(cx), F32(cy), pr, pr, 0.f, F_TWO_PI,
                menuInk % (lit || AeloAppearance::tokens.increaseContrast ? 1.f : .56f), 48);
        }
        else if (!mFirmament) paintDisc(mPortrait,edge); // Meridian sets it in a sunburst
        if(mImage&&mImage->hasGLTexture())
        {
            const S32 diameter=llmax(1, ll_round(size*(mFirmament?1.f:.81f)));
            const LLRect imageBox=centered(cx,cy,diameter,diameter);
            const auto uv=AurexaProfileDraw::cover(mImage->getWidth(),mImage->getHeight(),diameter,diameter);
            AurexaProfileDraw::rounded(imageBox,F32(diameter)*.5f,LLColor4::white,LLColor4::white,mImage.get(),uv);
        }
        else glyph(8,cx,cy,menuInk);
        if (mFirmament) MeridianScene::bezel(F32(cx),F32(cy),size*.5f,MeridianHUD::phase());
        else if (!macMenu) arc(F32(cx),F32(cy),pr,pr,-.65f,.68f,status,16);
        const S32 gemSize=llmax(11,ll_round(size*.265625f));
        const LLRect gem=centered(portrait.mRight-gemSize/3,portrait.mBottom+gemSize*2/5,gemSize,gemSize);
        if (macMenu)
        {
            AurexaProfileDraw::ellipse(gem, menuInk);
            LLRect signal(gem);
            signal.stretch(-1);
            AurexaProfileDraw::ellipse(signal, status);
        }
        else disc(gem,paper,status,mStyle);
        static const std::array<LLWString,4> statusMarks{
            utf8str_to_wstring("•"),utf8str_to_wstring("z"),utf8str_to_wstring("✦"),utf8str_to_wstring("−")};
        print(statusMarks[gAgent.isDoNotDisturb()?3:gAgent.getAFK()?1:mCreating?2:0],
            gem.getCenterX(),gem.getCenterY(),macMenu ? AeloAppearance::readable(ink, status, 4.5f) : ink,
            gemSize,llclamp(gemSize/17.f,.75f,1.4f));
        if(mBadge)
            if(auto art=RPSocial::badgeImage(mBadge.mark))
                art->draw(centered(portrait.mRight-gemSize/3,portrait.mTop-gemSize/3,gemSize,gemSize),LLColor4::white);
    }

    // Group backplates follow the same bounds used by the visible controls.
    {
        const auto viewport = getLocalRect();
        const auto pointer = [&](const LLRect& bounds) -> const LLCoordGL*
        {
            return premiumScene != AeloPremiumScenes::Style::None &&
                bounds.pointInRect(mMouse.mX, mMouse.mY) ? &mMouse : nullptr;
        };
        const auto backdrop = [&](LLRect bounds, const LLRect& clip, bool horizontal, S32 side)
        {
            if (bounds.isEmpty() || clip.isEmpty()) return;
            const S32 percent = horizontal ? mActionScalePercent : side == 1 ? mLeftRailScalePercent : 100;
            const auto pixels = [percent](S32 size) { return RPHudLayout::scaledSize(size, percent); };
            if (atelierSkin)
            {
                if(horizontal && !mPremiumActionTray.isEmpty())
                {
                    const S32 room=llmax(0,llmin(bounds.mLeft-mPremiumActionTray.mLeft,mPremiumActionTray.mRight-bounds.mRight));
                    AeloNativePremium::Atelier::tray(*atelierSkin,mPremiumActionTray,1.f,false,room);
                }
                else
                {
                    const S32 end=pixels(14);
                    LLRect face(bounds.mLeft-pixels(6),bounds.mTop+end,bounds.mRight+pixels(6),bounds.mBottom-end);
                    face.intersectWith(clip);
                    if(!face.isEmpty())AeloNativePremium::Atelier::tray(*atelierSkin,face,1.f,true,0);
                }
                return;
            }
            if (meridian)
            {
                if (horizontal && !mPremiumActionTray.isEmpty())
                {
                    const F32 t=MeridianHUD::phase();
                    if (!mMeridianDial->getVisible())
                        MeridianHUD::casework(mPremiumActionTray,false,t);
                    else
                    {
                        const auto& clock=mMeridianDial->getRect();
                        MeridianHUD::clasp(mPremiumActionTray,clock,
                            mDialHeld || hovered(mMeridianDial) || mMeridianDial->hasFocus()?1.f:0.f,mDialHeld?1.f:0.f,t);
                    }
                }
                else
                {
                    bounds.stretch(pixels(5));
                    bounds.mTop+=pixels(15);
                    bounds.mBottom-=pixels(15);
                    bounds.intersectWith(clip);
                    if (!bounds.isEmpty()) MeridianHUD::casework(bounds,true,MeridianHUD::phase());
                }
                return;
            }
            if (isoline)
            {
                namespace Mesh=AeloNativePremium::Isoline;
                LLRect tray=bounds;
                if (horizontal && !mPremiumActionTray.isEmpty()) tray=mPremiumActionTray;
                else tray.stretch(pixels(5));
                tray.intersectWith(clip);
                if (tray.isEmpty()) return;
                Mesh::plate(tray,F32(pixels(horizontal?18:16)),isoPalette.rule,paper);
                if (horizontal)
                {
                    const S32 cap=mManaged.actions.left-tray.mLeft;
                    const S32 cy=tray.getCenterY();
                    if (cap>=24)
                    {
                        Mesh::globe(F32(tray.mLeft)+cap*.5f,F32(cy),
                            llmin(F32(cap),F32(tray.getHeight()))*.28f,ink,Mesh::phase(true),1.f);
                        const S32 x=mManaged.actions.left-1;
                        gl_rect_2d(x,cy+pixels(15),x+1,cy-pixels(15),isoPalette.rule);
                    }
                    if (mOverflow->getVisible() && mDockVisible[2]>0)
                    {
                        const S32 x=mOverflow->getRect().mLeft-mManaged.actionGap/2;
                        gl_rect_2d(x,cy+pixels(15),x+1,cy-pixels(15),isoPalette.rule);
                    }
                }
                return;
            }
            if (!pack)
            {
                if (haloPaint && mockDock && !grouped)
                {
                    // Halo: one rounded glass tray for the dock; the rail has its own pill.
                    if (!horizontal) return;
                    LLRect tray(bounds);
                    tray.stretch(pixels(8));
                    tray.intersectWith(clip);
                    if (tray.isEmpty()) return;
                    if (AurexaGlass::standard()) { AeloStandard::dock(tray, 1.f); return; }
                    const LLColor4 rim = ink % .09f, fill = paper % .86f;
                    AurexaProfileDraw::rounded(tray, F32(pixels(20)), rim, rim);
                    tray.stretch(-1);
                    AurexaProfileDraw::rounded(tray, F32(pixels(20)-1), fill, fill);
                    return;
                }
                if (mockDock)
                {
                    LLRect tray(bounds);
                    tray.stretch(pixels(6));
                    tray.intersectWith(clip);
                    if (tray.isEmpty()) return;
                    if (AurexaGlass::standard()) { AeloStandard::dock(tray, 1.f); return; }
                    const LLColor4 rim = ink % .12f, fill = paper % .88f;
                    AurexaProfileDraw::rounded(tray, F32(pixels(16)), rim, rim);
                    tray.stretch(-1);
                    AurexaProfileDraw::rounded(tray, F32(pixels(16)-1), fill, fill);
                    return;
                }
                const LLRect* tray=horizontal && nativeTheme ? &mPremiumActionTray : nullptr;
                AurexaGlass::dockBackdrop(bounds,clip,1.f,horizontal,side,pointer(bounds),!mLightEffects,percent,tray);
                return;
            }
            if (bounds.isEmpty()) return;
            bounds.stretch(pixels(3));
            LLRect artwork = bounds;
            artwork.mLeft -= pixels(horizontal ? 9 : 2);
            artwork.mRight += pixels(horizontal ? 9 : 2);
            artwork.mBottom -= pixels(horizontal ? 2 : 7);
            artwork.mTop += pixels(horizontal ? 2 : 7);
            artwork.intersectWith(clip);
            if (AeloHudPack::drawChrome(PackArt::Dock, artwork, 1.f, !horizontal)) return;
            bounds.intersectWith(clip);
            packPlate(bounds, PackArt::Dock, !horizontal && pack->dock == AurexaProfileDraw::Shape::Capsule
                ? AurexaProfileDraw::Shape::Round : pack->dock, 1.f, 0.f, false, !horizontal);
        };
        LLRect nav;
        for (size_t i = 0; i < mRail.size(); ++i)
            if (mRail[i]->getVisible() && !mRidge)
            {
                const LLRect& target=(signatureKeys || grouped)?mRail[i]->getRect():mRailFaces[i];
                if (nav.isEmpty()) nav = target;
                else nav.unionWith(target);
            }
        if (mBar && !nav.isEmpty() && !signatureKeys && !grouped && !atelierSkin)
        {
            if (!haloPaint) nav.mBottom -= railPx(18);
            nav.mLeft -= railPx(6);
            nav.mRight += railPx(6);
        }
        if (atelierSkin && mBar && !haloPaint && !nav.isEmpty())nav.mBottom-=railPx(18);
        include(nav, mMiniRail);
        const LLRect shortcuts = mac && !nav.isEmpty() && mDockVisible[0] > 0 && mDockButtons[0][0]->getVisible()
            ? mDockButtons[0][0]->getRect() : LLRect();
        const S32 navBase = nav.mBottom;
        // The custom shortcuts sit immediately below navigation. Share the
        // backing so their padded edges never overlap when the rail scales.
        if (grouped)
            for (S32 i = 0; i < mDockVisible[0]; ++i) include(nav, mDockButtons[0][i]);
        LLRect navClip(viewport);
        if (mBar) navClip.mTop = mBarRect.mBottom - 2;
        if (!mFirmament) backdrop(nav, navClip, false, 1);
        if (!shortcuts.isEmpty() && navBase - shortcuts.mTop >= 5)
        {
            const S32 y = (navBase + shortcuts.mTop) / 2;
            const S32 inset = llmax(5, nav.getWidth() / 6);
            gl_rect_2d(nav.mLeft + inset, y + 1, nav.mRight - inset, y, ink % .22f);
        }
        for (S32 dock = 0; dock < (mRidge || mWings ? 2 : S32(mDockButtons.size())); ++dock)
        {
            if (grouped && dock == 0) continue;
            LLRect bounds;
            for (S32 i = 0; i < mDockVisible[dock]; ++i)
            {
                if (pack && dock == 2 && mActionSplit && i == RPHudLayout::splitAfter)
                {
                    backdrop(bounds, viewport, true, 1);
                    bounds = LLRect{};
                }
                include(bounds, mDockButtons[dock][i]);
            }
            if (dock == 2) include(bounds, mOverflow);
            if (dock == 2 && !bounds.isEmpty() && !nativeTheme) bounds.mBottom -= mCaptionBand;
            LLRect clip(viewport);
            if (dock == 0 && !nav.isEmpty()) clip.mTop = nav.mBottom - railPx(3);
            if (dock == 1 && !mRidge)
            {
                for (const auto* gauge : mGauges)
                    if (gauge->getVisible() && !(atelierHalo && gauge==mGauges[2])) clip.mTop = llmin(clip.mTop, gauge->getRect().mBottom - 3);
            }
            backdrop(bounds, clip, dock == 2, dock == 1 ? -1 : 1);
        }
    }
    const LLView* currentTool=(signatureKeys || grouped) ? currentIsolineTool() : nullptr;
    const auto toolActive=[&](const LLButton* button){
        return button==currentTool || button->getToggleState() || (button==mOverflow && mPage==Page::Tools);
    };
    const auto railActive = [&](S32 i) {
        return toolActive(mRail[i]) || (mPage == Page::Rail && mRailPage == i) || (i == 3 && mPage == Page::Search);
    };
    // The task highlight follows the real hit area plus the optional label.
    // Only the app icon moves, never the label or running indicator.
    const auto desktopKey = [&](const LLButton* button, bool active, F32 hover, S32 captionHeight = 0)
    {
        LLRect tile = button->getRect();
        if (captionHeight) tile.mBottom -= captionHeight + 3;
        if (win)
        {
            AeloStandard::key(tile, button->getEnabled() ? 1.f : .5f,
                active || button->hasFocus() || gFocusMgr.getMouseCapture() == button,
                llclamp(hover, 0.f, 1.f), AeloStandard::look, button);
        }
        else if (mac && button->hasFocus() && !hovered(button))
            AeloStandard::even(tile, 8.f, accent % .14f);
    };
    const auto drawToolIndicator = [&](const LLButton* button, const LLRect& box, bool active = false,
        S32 captionHeight = 0, S32 dock = 0)
    {
        const bool minimized = AeloOriginMotion::hasMinimizedWindow(button);
        if (desktop)
        {
            if (!minimized && !active) return;
            const S32 bottom = button->getRect().mBottom - captionHeight;
            const S32 y = bottom + (captionHeight ? 0 : 2);
            if (mac)
            {
                // Side Docks mark the outward edge. On the bottom Dock, the
                // dot belongs below the caption, outside the moving tile.
                const S32 diameter = llclamp(ll_round(box.getHeight() * .095f), 3, 4);
                const S32 x = dock == 2 ? box.getCenterX() : dock == 1 ? box.mRight : box.mLeft;
                const S32 cy = dock == 2 ? bottom - (captionHeight ? 1 : 0) : box.getCenterY();
                AurexaProfileDraw::ellipse(centered(x, cy, diameter, diameter),
                    ink % (active ? .85f : .55f));
            }
            else if (!active && !button->hasFocus() && gFocusMgr.getMouseCapture() != button)
                AeloStandard::even(centered(box.getCenterX(), y, 6, 2), 1.f, mutedInk);
            return;
        }
        if (!minimized) return;
        const S32 x = box.getCenterX(), y = box.mBottom + 3;
        gl_rect_2d(LLRect(x - 3, y + 2, x + 3, y), accent);
    };
    if (mac && mOverflow->getVisible() && mDockVisible[2] > 0)
    {
        const auto* last = mDockButtons[2][mDockVisible[2] - 1];
        const LLRect& end = mOverflow->getRect();
        const S32 gap = end.mLeft - last->getRect().mRight;
        if (last->getVisible() && gap >= 2)
        {
            const S32 x = end.mLeft - gap / 2;
            const S32 inset = llclamp(end.getHeight() / 9, 3, 8);
            gl_rect_2d(x, end.mTop - inset, x + 1, end.mBottom - mCaptionBand + inset, ink % .22f);
        }
    }
    if (!signatureKeys && !desktop && (studio || (haloLayout() && mPage == Page::None)))
    {
        // Separate talk, you, create and travel without boxing in every tool.
        const S32 count = llmin(mDockVisible[2], S32(mDockNames[2].size()));
        for (S32 i = 1; i < count; ++i)
        {
            const LLButton* a = mDockButtons[2][size_t(i - 1)];
            const LLButton* b = mDockButtons[2][size_t(i)];
            if (!a || !b || !a->getVisible() || !b->getVisible()) continue;
            if (haloGroup(mDockNames[2][size_t(i - 1)]) == haloGroup(mDockNames[2][size_t(i)])) continue;
            const S32 x = (a->getRect().mRight + b->getRect().mLeft) / 2, cy = b->getRect().getCenterY();
            if (studio && b->getRect().mLeft - a->getRect().mRight < 3) continue;
            const S32 halfHeight = RPHudLayout::scaledSize(studio ? 11 : 14, mActionScalePercent);
            gl_rect_2d(LLRect(x, cy + halfHeight, x + 1, cy - halfHeight), ink % .18f);
        }
    }
    const auto contentFor=[&](const LLRect& box,AeloIcons::Icon icon,bool labeled){
        return AeloReference::actionContent(AeloReference::active,premiumStyle,
            std::max(0,AeloReference::authoredIndex(icon)),box.getWidth(),box.getHeight(),labeled);
    };
    const auto inKey=[](const LLRect& box,AeloReference::Crop content){
        return LLRect(box.mLeft+content.left,box.mTop-content.top,
                      box.mLeft+content.right,box.mTop-content.bottom);
    };
    const auto mountPaint = [&](const LLButton* button, const LLRect& face, S32 dock, bool navigation,
                                PaintedDockKey::Placement& placement)
    {
        PaintedDockKey key;
        if (!animatePaint || !button->isInEnabledChain() || face.isEmpty()) return key;
        const bool over = pointerOn(button);
        key.pose = button->premiumGesturePose(face,premiumStyle,over,over && keyCapture==button,1.f,true);
        key.pose.hud = true; // A neighbor can move without its own active gesture.
        key.dock = dock;
        // The rail can be reordered. Use physical neighbors, including the
        // overflow key, and never carry the motion across a split in the tray.
        const auto& box = button->getRect();
        F32 follow = 0.f;
        const auto consider = [&](const LLButton* other, F32 heat)
        {
            if (other==button || heat<=.001f || !other->getVisible()) return;
            const auto& r = other->getRect();
            const S32 gap = dock==2 ? llmax(r.mLeft-box.mRight,box.mLeft-r.mRight) :
                                     llmax(r.mBottom-box.mTop,box.mBottom-r.mTop);
            if (gap < llmax(8,llmin(face.getWidth(),face.getHeight())*2/3))
                follow = llmax(follow,heat);
        };
        if (navigation)
        {
            for (S32 i=0; i<RAIL_COUNT; ++i) consider(mRail[i],mRailHover[i]);
        }
        else
        {
            for (S32 i=0; i<mDockVisible[dock]; ++i) consider(mDockButtons[dock][i],mDockHover[dock][i]);
            if (dock==2) consider(mOverflow,mOverflowHover);
        }
        key.travel = AeloKeyMotion::travel(key.pose,F32(face.getWidth()),F32(face.getHeight()),follow);
        if (!key.travel.moving()) return key;
        key.x = F32(face.getCenterX());
        key.y = F32(face.getCenterY());
        key.dx = dock==0 ? key.travel.offset : dock==1 ? -key.travel.offset : 0.f;
        key.dy = dock==2 ? key.travel.offset : 0.f;
        if (key.travel.shadow>.01f)
        {
            // A small contact shadow stays in the empty seat as the key rises.
            const S32 width=face.getWidth(), height=face.getHeight();
            const auto shade = LLColor4(.032f,.012f,.067f,1.f);
            for (S32 i=0; i<3; ++i)
            {
                const auto seat = centered(face.getCenterX(),face.getCenterY()-1,
                    ll_round(width*(.97f-.09f*i)),ll_round(height*(.96f-.09f*i)));
                AurexaProfileDraw::ellipse(seat,shade%((.14f+.09f*i)*key.travel.shadow));
            }
        }
        key.place(placement);
        return key;
    };
    const auto paintAccents = [&](const LLButton* button, const LLRect& face, const PaintedDockKey& key)
    {
        if (key.dock>=0) button->drawPremiumGesture(face,key.pose,1.f,-1,key.dock);
        else if (!premiumKeys || atelierSkin) premiumGesture(button,face);
    };
    const auto macTip = [&](const LLButton* button, S32 dock, F32 hover, std::string_view name, bool navigation)
    {
        // Only the tile under the pointer gets a label, even while its
        // neighbours are magnified. Never draw a second one during a drag.
        if (hover <= .60f || mPointerCovered || mEditingTools || mPage != Page::None || !button->getEnabled() ||
            gFocusMgr.getMouseCapture() || !button->getRect().pointInRect(mMouse.mX, mMouse.mY)) return;
        const auto& key = button->getRect();
        const auto label = navigation ? std::string(name) : name == "all_tools" ? dockCaption("all_tools") : toolTitle(std::string(name));
        const auto view = getLocalRect();
        if (label.empty() || view.getWidth() < 80 || view.getHeight() < 50) return;
        const S32 width = llmin(AeloRPDraw::textWidth(label, false) + 24, view.getWidth() - 12);
        const S32 x = dock == 2 ? key.getCenterX() :
            dock == 0 ? key.mRight + width / 2 + 14 : key.mLeft - width / 2 - 14;
        const S32 y = dock == 2 ? key.mTop + 28 : key.getCenterY();
        const LLRect tip = centered(llclamp(x, view.mLeft + width / 2 + 6, view.mRight - (width + 1) / 2 - 6),
            llclamp(y, view.mBottom + 20, view.mTop - 20), width, 28);
        const F32 a = llclamp((hover - .6f) / .4f, 0.f, 1.f);
        AeloStandard::shadow(tip, 12.f, a, AeloStandard::look, 6);
        AeloStandard::panel(tip, a, 12.f, false, 0.f);
        AeloRPDraw::text(label, tip.getCenterX(), tip.getCenterY(), ink % a, false, width - 12, 1);
    };
    if (signatureKeys && !mRidge && !mFirmament)
    {
        namespace Mesh=AeloNativePremium::Isoline;
        const F32 scale=F32(mLeftRailScalePercent)/100.f;
        static const auto labels=[]{
            std::array<LLWString, RAIL_COUNT> names{};
            for (S32 i=0;i<RAIL_COUNT;++i) names[i]=utf8str_to_wstring(railNames[i]);
            return names;
        }();
        for (S32 i=0;i<RAIL_COUNT;++i)
        {
            const auto* button=mRail[i];
            if (!button->getVisible()) continue;
            const auto& box=button->getRect();
            const auto& face=mRailFaces[i];
            const F32 hover=llmax(mRailHover[i],button->aurexaReleaseGlow());
            const bool active=railActive(i);
            const bool captioned=!haloPaint && mBar;
            const Mesh::Stack stack(box,scale,captioned);
            const S32 x=captioned?box.getCenterX():face.mLeft+face.getHeight()/2;
            const auto lens=centered(x,stack.iconY,stack.size,stack.size);
            const auto tone=meridian ? MeridianHUD::key(box,lens,active,button,hover,button->getEnabled()?1.f:.5f) :
                Mesh::key(box,isoPalette,active,gFocusMgr.getMouseCapture()==button,
                button->hasFocus(),hover,button->getEnabled()?1.f:.5f);
            AeloRPDraw::icon(AeloHaloIcons::forTool(railSizeKeys[i]+4),lens,tone,1.75f);
            const auto words=meridian?(active?accent:ink)%(button->getEnabled()?1.f:.5f):tone;
            if (captioned)
                print(labels[i],x,stack.labelY,words,box.getWidth()-6,scale*.94f,LLFontGL::HCENTER,LLFontGL::getFontSansSerifSmall());
            else if (!mBar && face.getWidth()>face.getHeight()+8)
            {
                const S32 start=face.mLeft+face.getHeight();
                const LLLocalClipRect clip(LLRect(start,box.mTop,box.mRight-4,box.mBottom));
                print(labels[i],start,box.getCenterY(),words%llclamp(mRailReveal,0.f,1.f),railPx(135),scale,LLFontGL::LEFT);
            }
            drawToolIndicator(button,box);
        }
    }
    for(S32 i=0;i<RAIL_COUNT&&haloPaint&&!signatureKeys;++i)
    {
        const auto* button=mRail[i];
        if(!button->getVisible())continue;
        const auto& box=mRailFaces[i];
        const F32 hover=llmax(mRailHover[i],button->aurexaReleaseGlow());
        const bool pressed=gFocusMgr.getMouseCapture()==button;
        const auto railIcon = AeloHaloIcons::forTool(railSizeKeys[i]+4);
        const AeloReference::KeyScope referenceKey(railIcon);
        if(atelierSkin && AeloNativePremium::Atelier::ready(*atelierSkin))
        {
            const S32 col=i==5?0:i==4?1:i==3?2:i==6?3:-1;
            const bool lit=railActive(i);
            const auto keyWell=AeloNativePremium::Atelier::key(box,col,true,lit,pressed,hover,button->getEnabled()?1.f:.5f);
            if(col<0)AeloRPDraw::icon(railIcon,centered(box.getCenterX(),box.getCenterY(),20,20),
                AeloNativePremium::Atelier::customInk(*atelierSkin,true,lit,pressed,hover));
            premiumGesture(button,keyWell,col<0?-1:32+col);
            drawToolIndicator(button,box,lit);
            continue;
        }
        const auto railFace = inKey(box,contentFor(box,railIcon,false).face);
        PaintedDockKey::Placement placement;
        const auto painted = mountPaint(button,railFace,0,true,placement);
        const bool mounted = nativeTheme && AeloReference::enabled() &&
            AeloNativePremium::referenceBlankKey(box, railIcon, button->getEnabled() ? 1.f : .5f,
                animatePaint ? painted.light() : pressed ? .78f : 1.f - .12f * llclamp(hover, 0.f, 1.f));
        const bool tinted = outlineDock && !studio;
        const bool active = desktop ? railActive(i) : button->getToggleState();
        const auto face = tinted ? AeloStandard::badgeFor(railIcon, active) : AeloStandard::Badge{};
        LLRect tintedIcon;
        std::optional<AurexaProfileDraw::Placed> sway;
        if (!mounted && !mockDock && !tinted)
        {
            LLRect well(box);
            well.stretch(-4);
            if(premiumKeys)AurexaGlass::nativeSurface(pressed?AeloNativePremium::Surface::Pressed:
                button->hasFocus()?AeloNativePremium::Surface::Selected:AeloNativePremium::Surface::Button,
                box,button->getEnabled()?1.f:.5f,hover,!mLightEffects);
            else AurexaProfileDraw::rounded(well, 12.f, paper, paper);
        }
        if (tinted)
        {
            if (desktop) desktopKey(button, active, hover);
            tintedIcon = AeloStandard::badge(box, face, button->getEnabled() ? 1.f : .5f,
                active || button->hasFocus(), pressed, llclamp(hover, 0.f, 1.f), button, desktop && mEditingTools ? nullptr : &sway);
        }
        else if (outlineDock)
        {
            AeloStandard::key(button->getRect(), button->getEnabled() ? 1.f : .5f,
                pressed || railActive(i) || button->hasFocus(), llclamp(hover, 0.f, 1.f), AeloStandard::look, button);
            if (!mEditingTools) AeloStandard::stir(&sway,button,F32(box.getCenterX()),F32(box.getCenterY()),pressed,llclamp(hover,0.f,1.f));
        }
        else if (!mounted && (hover > 0.f || pressed || button->hasFocus()))
            AurexaProfileDraw::ellipse(box, ink % (.09f * (pressed ? 1.f : llmax(hover, button->hasFocus() ? 1.f : 0.f))));
        else if (mounted && button->hasFocus())
            gl_rect_2d(centered(box.getCenterX(), box.mBottom+2, 6, 2), accent);
        const S32 size = llmax(12, ll_round(F32(box.getHeight()) * 20.f / 44.f));
        if(premiumKeys){
            const auto content=contentFor(box,railIcon,false);
            AeloIconDraw::draw(railIcon,inKey(box,content.icon),AeloNativePremium::referenceInk(content.glyphInk,button->getEnabled()?1.f:.5f),
                AeloAppearance::tokens.increaseContrast,button->getEnabled()&&!pressed&&!mEditingTools);
        }
        else if (tinted) AeloStandard::badgeIcon(railIcon, tintedIcon, face, button->getEnabled() ? 1.f : .5f, pressed, llclamp(hover, 0.f, 1.f));
        else if (studio) studioIcon(railIcon, centered(box.getCenterX(), box.getCenterY(), size, size), button->getEnabled() ? 1.f : .5f, railActive(i));
        else AeloRPDraw::icon(railIcon, centered(box.getCenterX(), box.getCenterY(), size, size),
            AurexaProfileDraw::mix(mutedInk, ink, .4f + .6f * hover), 2.f);
        sway.reset();
        if (nativeTheme) paintAccents(button,railFace,painted);
        placement.reset();
        drawToolIndicator(button, box, active);
        if (mac) macTip(button, 0, hover, railNames[i], true);
    }
    for(S32 i=0;i<RAIL_COUNT&&!haloPaint&&!signatureKeys;++i)
    {
        const auto* button=mRail[i];
        if(!button->getVisible())continue;
        const auto& box=mRailFaces[i];
        const S32 diameter=box.getHeight();
        const LLRect circle=LLRect(box.mLeft,box.mTop,box.mLeft+diameter,box.mBottom);
        const F32 hover=llmax(mRailHover[i],button->aurexaReleaseGlow());
        const S32 labelWidth = box.mRight - circle.mRight - 8;
        const auto railIcon = AeloHaloIcons::forTool(railSizeKeys[i]+4);
        const AeloReference::KeyScope referenceKey(railIcon);
        if(atelierSkin && AeloNativePremium::Atelier::ready(*atelierSkin) && labelWidth<=4)
        {
            const S32 col=i==5?0:i==4?1:i==3?2:i==6?3:-1;
            const bool lit=railActive(i);
            const bool pressed=gFocusMgr.getMouseCapture()==button;
            const auto keyWell=AeloNativePremium::Atelier::key(circle,col,true,lit,pressed,hover,button->getEnabled()?1.f:.5f);
            if(col<0)
            {
                const S32 size=llmax(14,ll_round(diameter*.46f));
                AeloRPDraw::icon(railIcon,centered(circle.getCenterX(),circle.getCenterY(),size,size),
                    AeloNativePremium::Atelier::customInk(*atelierSkin,true,lit,pressed,hover));
            }
            if(mBar)print(utf8str_to_wstring(railNames[i]),box.getCenterX(),box.mBottom-railPx(9),
                AeloAppearance::rgb(atelierSkin->barInk),railPx(60),.82f*F32(mLeftRailScalePercent)/100.f);
            premiumGesture(button,keyWell,col<0?-1:32+col);
            drawToolIndicator(button,circle,lit);
            continue;
        }
        const auto railFace = inKey(circle,contentFor(circle,railIcon,false).face);
        PaintedDockKey::Placement placement;
        const auto painted = mountPaint(button,railFace,0,true,placement);
        const bool mounted = nativeTheme && AeloReference::enabled() && labelWidth <= 4 &&
            AeloNativePremium::referenceBlankKey(circle, railIcon, button->getEnabled() ? 1.f : .5f,
                animatePaint ? painted.light() : gFocusMgr.getMouseCapture() == button ? .78f : 1.f - .12f * llclamp(hover, 0.f, 1.f));
        const bool tinted = outlineDock && !studio;
        const bool active = desktop ? railActive(i) : button->getToggleState();
        const auto face = tinted ? AeloStandard::badgeFor(railIcon, active) : AeloStandard::Badge{};
        LLRect tintedIcon;
        std::optional<AurexaProfileDraw::Placed> sway;
        if (tinted)
        {
            // With its name shown beside it, a soft key still holds the two together.
            if (desktop) desktopKey(button, active, hover);
            else if (labelWidth > 4) AurexaGlass::outlineDockButton(box, 1.f, false, llmax(.25f, llclamp(hover, 0.f, 1.f)));
            tintedIcon = AeloStandard::badge(circle, face, button->getEnabled() ? 1.f : .5f,
                (desktop && active) || button->hasFocus(), gFocusMgr.getMouseCapture() == button, llclamp(hover, 0.f, 1.f),
                button, desktop && mEditingTools ? nullptr : &sway);
        }
        else if (mockDock && AurexaGlass::standard())
        {
            AeloStandard::key(button->getRect(), button->getEnabled() ? 1.f : .5f,
                railActive(i) || button->hasFocus() || gFocusMgr.getMouseCapture() == button,
                llclamp(hover, 0.f, 1.f), AeloStandard::look, button);
            if (!mEditingTools) AeloStandard::stir(&sway, button, F32(circle.getCenterX()), F32(circle.getCenterY()),
                gFocusMgr.getMouseCapture() == button, llclamp(hover, 0.f, 1.f));
        }
        else if (mockDock)
        {
            if (hover > 0.f || button->hasFocus() || gFocusMgr.getMouseCapture() == button)
            {
                LLRect wash(box);
                if (mBar) wash.mBottom -= railPx(16);
                wash.stretch(2);
                const F32 amount = gFocusMgr.getMouseCapture() == button ? 1.f : llmax(hover, button->hasFocus() ? 1.f : 0.f);
                const LLColor4 soft = ink % (.08f * amount);
                AurexaProfileDraw::rounded(wash, 12.f, soft, soft);
            }
        }
        else if (pack) packDockButton(button, box, hover, F32(i) * .075f);
        else if (mounted)
        {
            if (button->hasFocus()) gl_rect_2d(centered(circle.getCenterX(), circle.mBottom+2, 6, 2), accent);
        }
        else if (outlineDock)
        {
            AurexaGlass::outlineDockButton(box, 1.f, button->hasFocus() || gFocusMgr.getMouseCapture() == button, hover, button);
            if (!mEditingTools) AeloStandard::stir(&sway, button, F32(circle.getCenterX()), F32(circle.getCenterY()),
                gFocusMgr.getMouseCapture() == button, llclamp(hover, 0.f, 1.f));
        }
        else if (nativeTheme || AurexaGlass::buttonStylesEnabled())
            AurexaGlass::buttonChrome(box, 1.f, false, gFocusMgr.getMouseCapture() == button, button->hasFocus(), hover, false, !mLightEffects, lighting, true);
        else
        {
            if(box.getWidth()>diameter)
                AurexaGlass::orbitPanel(box, 1.f, F32(diameter)*.5f, button->hasFocus(), hover);
            disc(circle,AurexaProfileDraw::mix(paper,raised,hover),
                button->hasFocus()?accent:AurexaProfileDraw::mix(edge,accent,hover),mStyle);
        }
        const S32 iconSize = ll_round(AeloIcons::size(static_cast<float>(diameter)));
        if(premiumKeys){
            const auto content=contentFor(circle,railIcon,false);
            AeloIconDraw::draw(railIcon,inKey(circle,content.icon),AeloNativePremium::referenceInk(content.glyphInk,button->getEnabled()?1.f:.5f),
                AeloAppearance::tokens.increaseContrast,button->getEnabled()&&(gFocusMgr.getMouseCapture()!=button)&&!mEditingTools);
        }
        else if (tinted) AeloStandard::badgeIcon(railIcon, tintedIcon, face, button->getEnabled() ? 1.f : .5f,
            gFocusMgr.getMouseCapture() == button, llclamp(hover, 0.f, 1.f));
        else if (studio) studioIcon(railIcon, centered(circle.getCenterX(),circle.getCenterY(),iconSize,iconSize), button->getEnabled() ? 1.f : .5f, railActive(i));
        else AeloRPDraw::icon(railIcon,centered(circle.getCenterX(),circle.getCenterY(),iconSize,iconSize),ink);
        sway.reset();
        if (nativeTheme) paintAccents(button,railFace,painted);
        placement.reset();
        drawToolIndicator(button, circle, active);
        if (mac && !mBar && labelWidth <= 4) macTip(button, 0, hover, railNames[i], true);
        // Some free themes paint an opaque tile under both icon and name.
        // Place the caption after its tile, using the same scale as the rail.
        if (mBar || labelWidth > 4)
        {
            painted.place(placement);
            static const auto names = []
            {
                std::array<LLWString, RAIL_COUNT> result{};
                for (S32 index = 0; index < RAIL_COUNT; ++index) result[index] = utf8str_to_wstring(railNames[index]);
                return result;
            }();
            if (mBar)
                print(names[i], box.getCenterX(), box.mBottom - railPx(grouped ? 7 : 9), ink % .9f,
                    railPx(64), .82f * F32(mLeftRailScalePercent) / 100.f);
            if (labelWidth<=4) continue;
            const F32 opacity = llclamp((mRailReveal - .18f) / .74f, 0.f, 1.f);
            const S32 labelX = circle.mRight + 1 - ll_round((1.f - mRailReveal) * railPx(9));
            const LLLocalClipRect clip(painted.clip(LLRect(circle.mRight, box.mTop, box.mRight - railPx(5), box.mBottom)));
            const S32 hop=AeloPixelBlush::active&&AeloPixelBlush::animateContent?
                AeloPixelBlush::contentHop(now,static_cast<std::uint32_t>(railIcon),button->getEnabled()&&!(gFocusMgr.getMouseCapture()==button),2):0;
            print(names[i], labelX, box.getCenterY()+hop, ink % opacity, railPx(135),
                  F32(mLeftRailScalePercent) / 100.f, LLFontGL::LEFT);
        }
    }
    if (outlineDock && mMiniRail->getVisible())
    {
        if (grouped) studioKey(mMiniRail, mPage == Page::Rail);
        else AurexaGlass::outlineDockButton(mMiniRail->getRect(), 1.f, mMiniRail->hasFocus() || mMiniRail->hasMouseCapture(),
                hovered(mMiniRail) ? 1.f : 0.f);
        ringGlyph(mMiniRail,7,ink);
    }
    else if (modern && mMiniRail->getVisible())
    {
        const auto bounds = mMiniRail->getRect();
        AeloAppearance::button(bounds, AeloAppearance::Role::Toolbar, 1.f, false,
            mMiniRail->hasMouseCapture(), mMiniRail->hasFocus(), hovered(mMiniRail) ? 1.f : 0.f);
        AeloAppearance::glyph(AeloAppearance::Glyph::More, bounds, ink);
    }
    else
    {
        if (pack && mMiniRail->getVisible()) packDockButton(mMiniRail, mMiniRail->getRect(),
            hovered(mMiniRail) ? 1.f : 0.f, 0.f);
        else paintDisc(mMiniRail,edge);
        ringGlyph(mMiniRail,7,ink);
    }

    // Only these commands are pictured on the illustrated action keys.
    // Other tools may share their icon but have different names and actions.
    const auto picturedCommand = [](std::string_view name) {
        if(name=="camera" && AeloReference::active && AeloReference::active->kind==21)return true;
        return name == "snapshot" || name == "snapshot_native" || name == "appearance" ||
            name == "aurexa_environment" || name == "chat" || name == "speak" ||
            name == "aurexa_theme" || name == "all_tools";
    };
    // The source illustrations use English captions. Other locales keep the
    // same picture with the live command label.
    const bool english = englishDockCaptions();
    const LLButton* courierKey=nullptr;
    if (inkTheme && AeloNativePremium::artwork.dockLayers.texture &&
        AeloNativePremium::artwork.dockAtlas.subject==AeloDockMotion::Subject::InkCourier)
    {
        // Follow Chat if it moves to a side rail. When it is unpinned or
        // overflows, perch on More without changing any tool's hit area.
        for (S32 side:{2,0,1})
            for (S32 i=0;i<mDockVisible[side] && i<S32(mDockNames[side].size());++i)
            {
                const auto* button=mDockButtons[side][i];
                const auto& name=mDockNames[side][i];
                if (!button->getVisible()) continue;
                if (name=="chat" || (!courierKey && (AeloIcons::forTool(name)==AeloIcons::Icon::Chat ||
                    name=="communicate" || name=="im_container"))) courierKey=button;
            }
        if (!courierKey && mOverflow->getVisible()) courierKey=mOverflow;
    }
    const bool courierHasMail=courierKey && inkFrame.unread;
    std::array<PaintedDockKey,TOOL_SLOTS+1> captionKeys{};
    const auto paintAction = [&](LLButton* button, F32 hover, std::string_view name,
        const LLUIImagePtr&, const LLUIImagePtr& fallback, F32 offset, S32 dock, S32 slot)
    {
        if (!button->getVisible()) return false;
        const AeloReference::KeyScope referenceKey(AeloIcons::forTool(name));
        const F32 alpha = button->getEnabled() ? 1.f : .5f;
        hover = llmax(hover, button->aurexaReleaseGlow());
        const auto icon = AeloIcons::forTool(name);
        const bool bottomDock = dock == 2;
        const bool captions = bottomDock && mCaptionBand > 0;
        const F32 factor = F32(bottomDock ? mActionScalePercent : dock == 0 ? mLeftRailScalePercent : 100) / 100.f;
        const LLRect& box=button->getRect();
        const auto content=contentFor(box,icon,captions);
        const S32 glyphSize=ll_round(factor*AeloIcons::size(F32(box.getHeight())/factor));
        LLRect iconBox=premiumKeys ? inKey(box,content.icon) : centered(box.getCenterX(),box.getCenterY(),glyphSize,glyphSize);
        const LLRect keyFace=inKey(box,content.face);
        S32 bounce=0;
        if (icon==AeloIcons::Icon::Voice && inkFrame.voice>=0)
        {
            constexpr F32 lift[]={-.035f,.069f,.04f,-.025f,.018f};
            bounce=ll_round(F32(keyFace.getHeight())*lift[inkFrame.voice]);
        }
        bool illustrated = false;
        const auto drawInkDetail=[&](){
            if (button==courierKey) drawInkCourier(inkFrame,keyFace,dock,alpha,getLocalRect());
            if (icon==AeloIcons::Icon::Photo && inkFrame.shutter>=0)
            {
                // Close and reopen just the lens, keeping the camera and
                // caption registered with the rest of the painted button.
                constexpr F32 aperture[]={.26f,.09f,.21f,.32f};
                const S32 size=llmax(2,ll_round(iconBox.getWidth()*aperture[inkFrame.shutter]));
                const S32 x=illustrated ? keyFace.mLeft+ll_round(keyFace.getWidth()*.475f) : iconBox.getCenterX();
                const S32 y=illustrated ? keyFace.mTop-ll_round(keyFace.getHeight()*(captions?.425f:.565f)) :
                    iconBox.getCenterY()-ll_round(iconBox.getHeight()*.08f);
                AurexaProfileDraw::ellipse(centered(x,y,size,size),LLColor4(1.f,.94f,.81f,alpha));
            }
        };
        const LLColor4 glyphInk=AeloNativePremium::referenceInk(content.glyphInk);
        const auto drawSuppliedIcon=[&](const LLColor4& color){
            const F32 s=llmin(F32(iconBox.getWidth())/llmax(1,fallback->getWidth()),
                              F32(iconBox.getHeight())/llmax(1,fallback->getHeight()));
            fallback->draw(centered(iconBox.getCenterX(),iconBox.getCenterY(),
                llmax(1,ll_round(s*fallback->getWidth())),llmax(1,ll_round(s*fallback->getHeight()))),color%alpha);
        };
        if(atelierSkin && AeloNativePremium::Atelier::ready(*atelierSkin))
        {
            using Mark=AeloIcons::Icon;
            const bool chosen=toolActive(button) || (icon==Mark::Voice && voiceOn());
            const bool pressed=button->hasMouseCapture();
            const S32 col=icon==Mark::Photo?0:icon==Mark::Outfit?1:icon==Mark::Sky?2:
                icon==Mark::Chat?3:icon==Mark::Voice?4:icon==Mark::Palette?5:icon==Mark::Shop?6:name=="all_tools"?7:-1;
            LLRect seat(box);
            if(captions)seat.mBottom+=mCaptionBand;
            const auto keyWell=AeloNativePremium::Atelier::key(seat,col,false,chosen,pressed,hover,alpha);
            if(col<0)
            {
                const S32 size=llmax(12,ll_round(.42f*llmin(seat.getWidth(),seat.getHeight())));
                iconBox=centered(seat.getCenterX(),seat.getCenterY(),size,size);
                const auto tone=AeloNativePremium::Atelier::customInk(*atelierSkin,false,chosen,pressed,hover);
                if(icon==Mark::None && fallback && fallback->getName()!="AurexaTransparent")drawSuppliedIcon(tone);
                else AeloRPDraw::icon(AeloHaloIcons::forTool(name),iconBox,tone%alpha,1.75f);
            }
            premiumGesture(button,keyWell,col);
            if(icon==Mark::Chat && (mMessageNotices[0].typingUntil>now || (gIMMgr && gIMMgr->getNumberOfUnreadIM()>0)))
                AurexaProfileDraw::ellipse(centered(seat.mRight-6,seat.mTop-6,7,7),accent);
            drawToolIndicator(button,box,chosen,captions?mCaptionBand:0,dock);
            return false; // Keep the translated caption, including for remapped keys.
        }
        if (signatureKeys)
        {
            namespace Mesh=AeloNativePremium::Isoline;
            const Mesh::Stack stack(box,factor,captions);
            iconBox=centered(box.getCenterX(),stack.iconY,stack.size,stack.size);
            const bool active=toolActive(button);
            const auto tone=meridian ? MeridianHUD::key(box,iconBox,active,button,hover,alpha) :
                Mesh::key(box,isoPalette,active,button->hasMouseCapture(),button->hasFocus(),hover,alpha);
            if (icon==AeloIcons::Icon::None && fallback && fallback->getName()!="AurexaTransparent")
                drawSuppliedIcon(active?paper:meridian?accent:ink);
            else AeloRPDraw::icon(AeloHaloIcons::forTool(name),iconBox,tone,1.75f);
            drawToolIndicator(button,box);
            if ((name=="chat" || name=="aurexa_nearby" || name=="nearby_chat") &&
                (mMessageNotices[0].typingUntil>now || (gIMMgr && gIMMgr->getNumberOfUnreadIM()>0)))
            {
                Mesh::dot(F32(iconBox.mRight),F32(iconBox.mTop),10,(active?ink:paper)%alpha);
                Mesh::dot(F32(iconBox.mRight),F32(iconBox.mTop),7,LLColor4(.94f,.29f,.15f,alpha));
            }
            if (bottomDock && !captions && hover>.6f)
            {
                const auto label=toolTitle(std::string(name));
                const S32 width=AeloRPDraw::textWidth(label,true)+20;
                const LLRect tip=centered(box.getCenterX(),box.mTop+28,width,28);
                Mesh::plate(tip,9.f,meridian?edge:isoPalette.rule,ink);
                AeloRPDraw::text(label,tip.getCenterX(),tip.getCenterY(),paper,true,width-8,1);
            }
            return false; // Captions use the cached text below.
        }
        // Illustrated free themes have individual tiles. Line tools share a tray.
        const bool tinted = outlineDock && !studio;
        const bool active = grouped ? toolActive(button) : button->getToggleState();
        const auto face = tinted ? AeloStandard::badgeFor(icon == AeloIcons::Icon::None ? AeloHaloIcons::forTool(name) : icon, active) : AeloStandard::Badge{};
        // The tile and its icon move as one; the marks on top stay still.
        std::optional<AurexaProfileDraw::Placed> sway;
        const auto paintBadge = [&]
        {
            if (desktop) desktopKey(button, active, hover, captions ? mCaptionBand : 0);
            iconBox = AeloStandard::badge(box, face, alpha, active || button->hasFocus(),
                button->hasMouseCapture(), llclamp(hover, 0.f, 1.f), button, mEditingTools ? nullptr : &sway);
        };
        // In the other free themes the key stays still and only its icon moves.
        const auto stirIcon = [&]
        {
            if (!mEditingTools) AeloStandard::stir(&sway, button, F32(iconBox.getCenterX()), F32(iconBox.getCenterY()),
                button->hasMouseCapture(), llclamp(hover, 0.f, 1.f));
        };
        PaintedDockKey::Placement placement;
        const auto painted = mountPaint(button,keyFace,dock,false,placement);
        if (captions) captionKeys[slot] = painted;
        bool mounted = false;
        if (nativeTheme && AeloReference::enabled())
        {
            LLRect mount(button->getRect());
            const F32 light = animatePaint ? painted.light() :
                button->hasMouseCapture() ? .78f : 1.f - .12f * llclamp(hover, 0.f, 1.f);
            if (picturedCommand(name) && (!captions || english) && AeloNativePremium::hasReferenceKey(icon))
            {
                const bool printed = captions && english;
                illustrated = AeloNativePremium::referenceAuthoredKey(
                    mount, icon, alpha, printed, light);
                if (illustrated && bounce)
                {
                    // Repaint only the grille's well. The brass pins, paper
                    // edges and English caption stay exactly where they are.
                    const LLRect grille(keyFace.mLeft+ll_round(keyFace.getWidth()*.29f),
                        keyFace.mTop-ll_round(keyFace.getHeight()*(printed?.06f:.14f)),
                        keyFace.mRight-ll_round(keyFace.getWidth()*.19f),
                        keyFace.mTop-ll_round(keyFace.getHeight()*(printed?.65f:.86f)));
                    const LLLocalClipRect clip(painted.clip(grille));
                    LLRect lifted=mount;
                    lifted.translate(0,bounce);
                    AeloNativePremium::referenceAuthoredKey(lifted,icon,alpha,printed,light);
                }
            }
            mounted = illustrated || AeloNativePremium::referenceBlankKey(mount, icon, alpha, light);
            if (mounted && (button->hasFocus() || button->getToggleState()))
            {
                const LLRect face=inKey(box,content.face);
                const S32 x=face.getCenterX(),y=face.mBottom+llmax(2,face.getHeight()/12);
                gl_rect_2d(LLRect(x-3,y+2,x+3,y),glyphInk%alpha);
            }
        }
        if (!illustrated && bounce) iconBox.translate(0,bounce);
        if (premiumKeys && !mounted)
        {
            using Surface=AeloNativePremium::Surface;
            const auto role=button->hasMouseCapture()?Surface::Pressed :
                button->getToggleState() || button->hasFocus()?Surface::Selected : hover>.01f?Surface::Hover:Surface::Button;
            mounted=AurexaGlass::nativeSurface(role,box,alpha,hover,!mLightEffects);
        }
        if (haloPaint)
        {
            // Halo key: a soft wash on hover, an accent wash when open, a dot under it.
            const bool on = active;
            const bool pressed = button->hasMouseCapture();
            const F32 lift = 0.f; // clean: keys do not jump; hover is a soft wash
            LLRect key(box);
            key.translate(0, ll_round(lift));
            if (!mounted && !mockDock && !tinted)
            {
                // A quiet, opaque key well keeps line icons readable over the
                // illustrated tray without bringing back ornate button art.
                LLRect well(key);
                well.stretch(-4);
                AurexaProfileDraw::rounded(well, 12.f, paper % alpha, paper % alpha);
            }
            if (tinted) paintBadge();
            else if (outlineDock)
            {
                if (captions) key.mBottom -= mCaptionBand + 2;
                AeloStandard::key(key,alpha,on || pressed || button->hasFocus(),llclamp(hover,0.f,1.f),AeloStandard::look,button);
                stirIcon();
            }
            else if (on && !mounted) AurexaProfileDraw::rounded(key, 14.f, accent % (.18f * alpha), accent % (.18f * alpha));
            if (!outlineDock && !mounted && (hover > 0.f || pressed || button->hasFocus()))
            {
                const LLColor4 soft = ink % (.08f * llmax(hover, pressed || button->hasFocus() ? 1.f : 0.f) * alpha);
                AurexaProfileDraw::rounded(key, 14.f, soft, soft);
            }
            const auto keyIcon=AeloHaloIcons::forTool(name);
            if (!illustrated)
            {
                if ((premiumKeys || grouped) && icon==AeloIcons::Icon::None && fallback && fallback->getName()!="AurexaTransparent")
                    drawSuppliedIcon(desktop ? face.ink : studio ? ink : glyphInk);
                else if (studio) studioIcon(keyIcon, iconBox, alpha, on);
                else if(premiumKeys)
                    AeloIconDraw::draw(keyIcon,iconBox,glyphInk%alpha,
                        AeloAppearance::tokens.increaseContrast,button->getEnabled()&&!pressed&&!mEditingTools);
                else if (tinted) AeloStandard::badgeIcon(keyIcon,iconBox,face,alpha,pressed,llclamp(hover,0.f,1.f));
                else AeloRPDraw::icon(keyIcon,iconBox,(outlineDock && on ? accent : ink)%alpha);
            }
            sway.reset();
            if (on && !mounted && !outlineDock) AurexaProfileDraw::ellipse(centered(key.getCenterX(), key.mBottom + 4, 5, 5), accent % alpha);
            paintAccents(button,keyFace,painted);
            if (inkTheme) drawInkDetail();
            placement.reset();
            drawToolIndicator(button, box, active, captions ? mCaptionBand : 0, dock);
            if (!courierHasMail && (name == "chat" || name == "aurexa_nearby" || name == "nearby_chat") && gIMMgr && gIMMgr->getNumberOfUnreadIM() > 0)
                AurexaProfileDraw::ellipse(centered(key.mRight - 8, key.mTop - 8, 9, 9), accent % alpha);
            // A free theme's Dock already shows the name under each key, so
            // only the side Docks keep a hover label.
            const bool named = captions && outlineDock;
            if (mac) { if (!named) macTip(button, dock, hover, name, false); }
            else if (win && !named && hover > .6f && !mEditingTools)
            {
                // The label sits outside the hovered edge, including custom
                // tools pinned to either side rather than the lower Dock.
                const auto label = dockCaption(std::string(name));
                const LLRect view = getLocalRect();
                const S32 width = llmin(AeloRPDraw::textWidth(label, false) + 20, view.getWidth() - 12);
                const S32 x = bottomDock ? key.getCenterX() :
                    dock == 0 ? key.mRight + width / 2 + 12 : key.mLeft - width / 2 - 12;
                const S32 y = bottomDock ? key.mTop + 27 : key.getCenterY();
                const LLRect tip = centered(llclamp(x, view.mLeft + width / 2 + 6, view.mRight - (width + 1) / 2 - 6),
                    llclamp(y, view.mBottom + 19, view.mTop - 19), width, 26);
                const F32 a = llclamp((hover - .6f) / .4f, 0.f, 1.f) * alpha;
                const F32 radius = 5.f;
                AeloStandard::shadow(tip, radius, a, AeloStandard::look, 6);
                AeloStandard::panel(tip, a, radius, false, 0.f);
                AeloRPDraw::text(label, tip.getCenterX(), tip.getCenterY(), ink % a, false, width - 8, 1);
            }
            else if (!desktop && !named && hover > .6f)
            {
                const std::string label=premiumKeys ? toolTitle(std::string(name)) : dockCaption(std::string(name));
                const S32 w = AeloRPDraw::textWidth(label, true) + 20;
                const S32 perch=button==courierKey && bottomDock ? ll_round(.74f*keyFace.getWidth()) :
                    animatePaint && bottomDock ? ll_round(.40f*keyFace.getHeight()) : 0;
                const LLRect tip(key.getCenterX() - w / 2, key.mTop + 42 + perch, key.getCenterX() + w / 2, key.mTop + 14 + perch);
                const F32 a = llclamp((hover - .6f) / .4f, 0.f, 1.f) * alpha;
                AurexaProfileDraw::rounded(tip, 8.f, ink % a, ink % a);
                AeloRPDraw::text(label, tip.getCenterX(), tip.getCenterY(), paper % a, true, w - 8, 1);
            }
            return illustrated && captions && english;
        }
        // Animate the art and glyph together. The button keeps its layout,
        // hit area, tooltip anchor and drag target throughout the hover.
        const bool lift = !reduced && !mEditingTools && hover > 0.f && !mockDock && !premiumKeys && !tinted;
        const F32 centerX = F32(box.getCenterX()), centerY = F32(box.getCenterY());
        std::optional<AurexaProfileDraw::Placed> raised;
        if (lift)
        {
            const F32 scale = 1.f + .12f * hover;
            raised.emplace(centerX, centerY + 2.f * hover, 0.f, scale, scale, centerX, centerY);
        }
        if (tinted) paintBadge();
        else if (mockDock)
        {
            // Flat key: a soft wash on hover, an accent wash when active. The
            // wash covers the caption too, so key and label read as one.
            LLRect wash(box);
            if (studio && captions) wash.mBottom -= mCaptionBand + 1;
            else if (!studio && mCaptionBand > 0 && box.mBottom <= mManaged.actions.bottom + mCaptionBand + 2) wash.mBottom -= mCaptionBand;
            wash.stretch(2);
            const bool on = active || button->hasMouseCapture();
            if (AurexaGlass::standard())
            {
                wash.stretch(-1);
                AurexaGlass::outlineDockButton(wash, alpha, on || button->hasFocus(), llclamp(hover, 0.f, 1.f), button);
                stirIcon();
            }
            else if (name == "all_tools" || on)
            {
                const LLColor4 tint = accent % ((on ? .30f : .20f) * alpha);
                AurexaProfileDraw::rounded(wash, 12.f, tint, tint);
            }
            if (!AurexaGlass::standard() && (hover > 0.f || button->hasFocus()))
            {
                const LLColor4 soft = ink % (.08f * llmax(hover, button->hasFocus() ? 1.f : 0.f) * alpha);
                AurexaProfileDraw::rounded(wash, 12.f, soft, soft);
            }
        }
        else if (pack) packDockButton(button, box, hover, offset);
        else if (!mounted && outlineDock)
            AurexaGlass::outlineDockButton(button->getRect(), alpha,
                button->getToggleState() || button->hasMouseCapture() || button->hasFocus(), hover, button);
        else if (!mounted && (nativeTheme || AurexaGlass::buttonStylesEnabled()))
            AurexaGlass::buttonChrome(button->getRect(), alpha, button->getToggleState(),
                button->hasMouseCapture(), button->hasFocus(), hover, false, !mLightEffects, lighting, true);
        else if (!mounted)
            AurexaGlass::orbitPanel(button->getRect(), alpha, 9.f,
                button->hasFocus() || button->getToggleState() || button->hasMouseCapture(), hover);
        const auto foreground = tinted ? face.ink : premiumKeys ? glyphInk : outlineDock && button->getToggleState() ? accent :
            modern && button->getToggleState() ? AeloAppearance::tokens.onAccent : ink;
        if (!illustrated)
        {
            if (studio)
            {
                if (icon==AeloIcons::Icon::None && fallback && fallback->getName()!="AurexaTransparent")
                    drawSuppliedIcon(ink);
                else studioIcon(AeloHaloIcons::forTool(name), iconBox, alpha, toolActive(button));
            }
            else if(premiumKeys&&icon!=AeloIcons::Icon::None)AeloIconDraw::draw(icon,iconBox,foreground%alpha,
                AeloAppearance::tokens.increaseContrast,button->getEnabled()&&!button->hasMouseCapture()&&!mEditingTools);
            else if (tinted && (icon != AeloIcons::Icon::None || !fallback || fallback->getName() == "AurexaTransparent"))
                AeloStandard::badgeIcon(icon == AeloIcons::Icon::None ? AeloIcons::Icon::Apps : icon, iconBox, face, alpha,
                    button->hasMouseCapture(), llclamp(hover, 0.f, 1.f));
            else if (icon != AeloIcons::Icon::None) AeloRPDraw::icon(icon, iconBox, foreground % alpha);
            else if (fallback && fallback->getName() != "AurexaTransparent")
            {
                if (premiumKeys || desktop) drawSuppliedIcon(foreground);
                else fallback->draw(iconBox,foreground%alpha);
            }
            else if(premiumKeys) AeloIconDraw::draw(AeloIcons::Icon::Apps,iconBox,foreground%alpha,AeloAppearance::tokens.increaseContrast,false);
            else AeloRPDraw::icon(AeloIcons::Icon::Apps, iconBox, foreground % alpha);
        }
        raised.reset();
        sway.reset();
        paintAccents(button,keyFace,painted);
        if (inkTheme) drawInkDetail();
        placement.reset();
        drawToolIndicator(button, box, active, captions ? mCaptionBand : 0, dock);
        if (mac) macTip(button, dock, hover, name, false);
        if (!courierHasMail && (name == "chat" || name == "aurexa_nearby" || name == "nearby_chat"))
        {
            const bool typing = mMessageNotices[0].typingUntil > now;
            if (typing || (gIMMgr && gIMMgr->getNumberOfUnreadIM() > 0))
            {
                const F32 beat = typing && !reduced ? .65f + .35f * F32(std::sin(now * 6.0)) : 1.f;
                const LLColor4 dot = accent % (beat * alpha);
                const LLColor4 ring = paper % alpha;
                AurexaProfileDraw::rounded(centered(box.mRight - 7, box.mTop - 7, 11, 11), 5.5f, ring, ring);
                AurexaProfileDraw::rounded(centered(box.mRight - 7, box.mTop - 7, 8, 8), 4.f, dot, dot);
            }
        }
        return illustrated && captions && english;
    };
    std::array<bool, TOOL_SLOTS> printedCaptions{};
    const auto drawSlot = [&](S32 dock, S32 i)
    {
        const bool printed = paintAction(mDockButtons[dock][i], mDockHover[dock][i], mDockNames[dock][i],
            {}, mToolGlyphs[dock][i], F32(i + dock * 3) * .075f, dock, i);
        if (dock == 2) printedCaptions[i] = printed;
    };
    for (S32 dock = 0; dock < (mRidge || mWings ? 2 : S32(mDockButtons.size())); ++dock)
        for (S32 i = 0; i < mDockVisible[dock]; ++i)
            if (dock!=frontDock || i!=frontSlot) drawSlot(dock,i);
    const bool printedOverflow = !mRidge && !mWings && paintAction(mOverflow, mOverflowHover, "all_tools", {}, {},
        F32(mDockVisible[2] + 6) * .075f, 2, TOOL_SLOTS);
    // Overlapping painted rims belong in front of the neighboring key.
    if (frontDock>=0) drawSlot(frontDock,frontSlot);
    if (mWings && mPage==Page::None)
    {
        drawMeridianWings();
        if (mMeridianDial->getVisible())
            MeridianWatch::paint(mMeridianDial->getRect(),hovered(mMeridianDial) || mMeridianDial->hasFocus(),mDialHeld);
    }
    if (!mWings && mCaptionBand > 0)
    {
        // Live captions use the same sample as the key, including on release.
        const auto caption = [&](const LLButton* button, Caption& text, const std::string& name, S32 slot)
        {
            if (!button->getVisible()) return;
            text.set(dockCaption(name));
            const auto& box = button->getRect();
            if (atelierSkin)
            {
                const auto* font=LLFontGL::getFontSansSerifSmall();
                const S32 width=llmax(1,box.getWidth()-3);
                const F32 scale=llmin(.87f*mActionScalePercent/100.f,F32(width)/llmax(1.f,font->getWidthF32(text.wide.c_str())));
                const auto tone=AeloAppearance::rgb(atelierSkin->barInk);
                const F32 lift=gFocusMgr.getMouseCapture()==button?-1.f:button->aurexaReleaseGlow()*2.f;
                const S32 hop=AeloNativePremium::artwork.motion?ll_round(lift):0;
                print(text.wide,box.getCenterX(),box.mBottom+mCaptionBand/2+hop,tone%(button->getEnabled()?1.f:.50f),
                    width,scale,LLFontGL::HCENTER,font);
                return;
            }
            if (signatureKeys)
            {
                const F32 scale=F32(mActionScalePercent)/100.f;
                const AeloNativePremium::Isoline::Stack stack(box,scale,true);
                const auto* font=LLFontGL::getFontSansSerifSmall();
                const S32 width=llmax(1,box.getWidth()-8);
                const F32 fit=llmin(F32(stack.labelHeight)/F32(llmax(1,font->getLineHeight())),
                                    F32(width)/llmax(1.f,font->getWidthF32(text.wide.c_str())));
                const auto& tone=toolActive(button)?(meridian?accent:paper):ink;
                print(text.wide,box.getCenterX(),stack.labelY,tone%(button->getEnabled()?1.f:.5f),
                    width,llmin(fit,scale),LLFontGL::HCENTER,font);
                return;
            }
            const F32 fontScale = .85f * F32(mActionScalePercent) / 100.f;
            const auto* typeface = AeloEditorial::active || AeloCrafted::active==AeloCrafted::Theme::SampleRoom ||
                (AeloReference::active && AeloReference::active->serif) ?
                LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Small",LLFontGL::BOLD)) : LLFontGL::getFontSansSerifSmall();
            if(!typeface)typeface=LLFontGL::getFontSansSerifSmall();
            if (premiumKeys)
            {
                const auto icon=AeloIcons::forTool(name);
                const auto content=contentFor(box,icon,true);
                const auto label=inKey(box,content.label);
                if(label.isEmpty())return;
                PaintedDockKey::Placement placement;
                captionKeys[slot].place(placement);
                const F32 maxWidth=F32(label.getWidth())/llmax(1.f,typeface->getWidthF32(text.wide.c_str()));
                const F32 maxHeight=F32(label.getHeight())/F32(llmax(1,typeface->getLineHeight()));
                const F32 scale=llmin(fontScale,llmin(maxHeight,maxWidth));
                const S32 hop=AeloPixelBlush::active && AeloPixelBlush::animateContent ?
                    AeloPixelBlush::contentHop(now,static_cast<std::uint32_t>(icon),
                        button->getEnabled() && gFocusMgr.getMouseCapture()!=button && !mEditingTools,1) : 0;
                print(text.wide,label.getCenterX(),label.getCenterY()+hop,
                    AeloNativePremium::referenceInk(content.labelInk,button->getEnabled()?1.f:.5f),
                    label.getWidth(),scale,LLFontGL::HCENTER,typeface);
                return;
            }
            const S32 y=box.mBottom-mCaptionBand/2+(grouped ? 2 : -1);
            if (nativeTheme && !AeloEditorial::active && !AeloCrafted::enabled() && !AeloReference::enabled())
            {
                // Never print straight onto illustrated material.
                const S32 width = llmin(box.getWidth() + 4,
                    ll_round(LLFontGL::getFontSansSerifSmall()->getWidthF32(text.wide.c_str()) * fontScale) + 10);
                const LLColor4 pill = paper % .92f;
                const S32 pillHeight = RPHudLayout::scaledSize(13, mActionScalePercent);
                AurexaProfileDraw::rounded(centered(box.getCenterX(), y, width, pillHeight), F32(pillHeight) * .46f, pill, pill);
            }
            // Halo's wider gaps give a longer name such as Inventory room to print in full.
            print(text.wide,box.getCenterX(),y,ink % (button->getEnabled() ? .88f : .45f),
                  box.getWidth()+llmax(4,mManaged.actionGap-2),fontScale,LLFontGL::HCENTER,typeface);
        };
        for (S32 i = 0; i < mDockVisible[2]; ++i)
            if (!printedCaptions[i]) caption(mDockButtons[2][i], mActionCaptions[i], mDockNames[2][i], i);
        if (!printedOverflow) caption(mOverflow, mOverflowCaption, "all_tools", TOOL_SLOTS);
    }
    if (mEditingTools && mDropDock >= 0)
        AurexaProfileDraw::rounded(mDropMarker, 1.5f, accent, accent);
    drawLandings();
    if (mEditingTools && mPage == Page::None && mManaged.actionSize >= 24)
    {
        const S32 hovered = resizeHandleAt(mMouse.mX, mMouse.mY);
        for (S32 dock = 0; dock < S32(mResizeHandles.size()); ++dock)
        {
            const auto& handle = mResizeHandles[dock];
            const bool selected = dock == mResizeDock || dock == hovered;
            AurexaProfileDraw::rounded(centered(handle.getCenterX(), handle.getCenterY(),
                dock == 2 ? 26 : 4, dock == 2 ? 4 : 20), 2.f, accent % (selected ? 1.f : .62f), edge);
        }
        if (mResizeDock >= 0)
        {
            const auto& handle = mResizeHandles[mResizeDock];
            const auto caption = centered(llclamp(handle.getCenterX(), 40, getRect().getWidth() - 40),
                handle.mTop + 16, 66, 24);
            AurexaProfileDraw::rounded(caption, 5.f, raised, paper);
            print(mSizeCaption.wide, caption.getCenterX(), caption.mBottom + 5, ink, 64);
        }
    }

    if (!mBar)
    {
    const F32 half=F32(mCompass.getWidth())*.5f;
    const F32 domeX=F32(mCompass.getCenterX());
    const F32 depth=F32(mCompass.getHeight());
    using RPCompassStyle::Ornament;
    using RPCompassStyle::Track;
    const auto& compass = pack ? pack->compass : *theme.compass;
    const bool glasshouse = compass.theme == "glasshouse";
    const auto charm = !pack && AurexaGlass::cuteCollection() ? AurexaGlass::themedImage("CompassCharm") : LLUIImagePtr{};
    const bool nativeCompass=!pack&&nativeTheme;
    const auto* nativeOriginal=AeloNativeOriginals::find(AurexaGlass::premiumStyle());
    const bool authoredCompass=nativeCompass&&nativeOriginal&&nativeOriginal->compassAspect>0.f;
    const auto nativeLayout=AeloNativePremium::compassLayout(AurexaGlass::premiumStyle(),mCompass);
    const LLRect compassText=nativeCompass?nativeLayout.text:mCompass;
    const bool customCompass = grouped || nativeCompass || pack || glasshouse || premiumScene != AeloPremiumScenes::Style::None;
    const S32 xCenter = mCompass.getCenterX();
    const S32 yTop = mCompass.mTop;
    const S32 compassWidth = mCompass.getWidth();
    const F32 compassTextScale=nativeCompass?mCompassScale*llclamp(F32(nativeLayout.body.getHeight())/(76.f*mCompassScale),.65f,1.f):mCompassScale;
    const auto cp = [&](S32 pixels) { return ll_round(F32(pixels) * compassTextScale); };
    const F32 tapeHalf = nativeCompass?F32(compassText.getWidth())*.46f:
        half * (compassWidth >= 250 ? .66f : .72f);
    const LLColor4 compassTop = AurexaProfileDraw::mix(paper, accent, compass.track == Track::Arc ? .18f : .10f);
    const LLColor4 compassInk=AeloCrafted::active==AeloCrafted::Theme::SampleRoom?LLColor4(.97f,.92f,.83f,1.f):ink;
    const LLColor4 compassMuted=AeloCrafted::active==AeloCrafted::Theme::SampleRoom?LLColor4(.82f,.75f,.65f,1.f):mutedInk;
    const bool compassFocused = mDome->hasFocus() || mDome->hasMouseCapture();
    const F32 accentAmount = modern ? .17f + .10f * AeloAppearance::artworkPulse() : 0.f;
    if (grouped)
    {
        AeloStandard::dock(mCompass, 1.f);
        if (compassFocused || mDomeHover > .01f)
        {
            LLRect face(mCompass);
            face.stretch(-1);
            AeloStandard::even(face, llmax(0.f, AeloStandard::look.radius - 1.f),
                ink % (compassFocused ? .10f : .06f * mDomeHover));
        }
    }
    else if (nativeCompass)
    {
        AurexaGlass::nativeSurface(AeloNativePremium::Surface::Compass,mCompass,1.f,mDomeHover,!mLightEffects);
    }
    else if (pack)
    {
        if (!AeloHudPack::drawChrome(PackArt::Compass, mCompass))
        {
            mCompassFrame.draw(compass, mCompass, raised, paper,
                AurexaProfileDraw::mix(edge, accent, compassFocused ? 1.f : mDomeHover * .65f));
            AeloHudPack::draw(PackArt::Compass, mCompass);
            AeloHudPack::drawMotion(PackArt::Compass, mCompass, packPhase, 1.f, false, mLightEffects);
        }
    }
    else if (premiumScene != AeloPremiumScenes::Style::None)
    {
        const F32 time = mLightEffects ? 0.f : AeloPremiumScenes::motionTime();
        const auto face = AeloPremiumScenes::materialArt(premiumScene, time);
        const auto metal = AeloPremiumScenes::materials(premiumScene);
        const auto rim = AurexaProfileDraw::mix(metal.metal, metal.ink, compassFocused ? 1.f : mDomeHover * .65f);
        mCompassFrame.draw(compass, mCompass, face.texture ? LLColor4::white : metal.raised,
            face.texture ? LLColor4(.85f,.86f,.92f,1.f) : metal.surface, rim, face.texture.get(), face.uv, 2.6f);
        AeloPremiumScenes::compass(mCompass, premiumScene, mCompassScale, mIdle, mHeading, time);
    }
    else
    {
        mCompassFrame.draw(compass, mCompass, AurexaProfileDraw::mix(compassTop, accent, accentAmount + mDomeHover * .12f),
            modern ? AurexaProfileDraw::mix(paper, theme.frame, .07f) : paper,
            AurexaProfileDraw::mix(edge, accent, compassFocused ? 1.f : mDomeHover * .65f));
        if (glasshouse) AeloGlasshouse::compassTrim(mCompass, 1.f, mIdle);
    }
    if(mIdle)
    {
        if (grouped) studioIcon(AeloHaloIcons::forTool("map"), centered(xCenter, yTop - cp(15), cp(16), cp(16)), 1.f);
        else if (nativeCompass) {} // The fitted native crest is already in its own slot.
        else if (pack) RPCompassArt::diamond(xCenter, yTop - cp(15), cp(7), cp(4), accent);
        else if (modern) AeloAppearance::emblem(centered(xCenter, yTop - cp(15), cp(17), cp(17)),
            AeloAppearance::tokens.motif, accent);
        else if (charm) charm->draw(centered(xCenter, yTop - cp(15), cp(22), cp(22)));
        else if (!customCompass) RPCompassArt::ornament(compass.ornament, xCenter, yTop - cp(15), accent, paper, mCompassScale);
    }
    else
    {
        if (!customCompass && compassWidth >= cp(250))
        {
            const S32 left = mCompass.mLeft + compassWidth * 15 / 100;
            const S32 right = mCompass.mRight - compassWidth * 15 / 100;
            const S32 y = yTop - cp(49);
            if (modern)
            {
                const auto art = accent % (.79f + .21f * AeloAppearance::artworkPulse());
                const S32 size = cp(23);
                AeloAppearance::emblem(centered(left, y, size, size), AeloAppearance::tokens.motif, art);
                AeloAppearance::emblem(centered(right, y, size, size), AeloAppearance::tokens.motif, art);
            }
            else if (charm)
            {
                charm->draw(centered(left, y, cp(21), cp(21)));
                charm->draw(centered(right, y, cp(21), cp(21)));
            }
            else
            {
                RPCompassArt::ornament(compass.ornament, left, y, accent, paper, mCompassScale);
                RPCompassArt::ornament(compass.ornament, right, y, edge, paper, mCompassScale);
            }
        }
        static const std::array<LLWString,8> directions{
            utf8str_to_wstring("N"),utf8str_to_wstring("NE"),utf8str_to_wstring("E"),utf8str_to_wstring("SE"),
            utf8str_to_wstring("S"),utf8str_to_wstring("SW"),utf8str_to_wstring("W"),utf8str_to_wstring("NW")};
        const F32 halfRange = tapeHalf >= cp(85) ? 104.f : 75.f;
        const F32 base=std::floor(mHeading/15.f)*15.f;
        for(S32 step=-7;step<=7;++step)
        {
            const F32 bearing=base+step*15.f;
            const F32 delta=bearing-mHeading;
            if(std::abs(delta)>halfRange)continue;
            const F32 relative=delta/halfRange;
            const S32 x=ll_round(domeX+relative*tapeHalf);
            const S32 trackDepth=compass.track==Track::Arc ? 14+ll_round(7.f*(1.f-relative*relative)) :
                compass.track==Track::Steps ? 17+(std::abs(delta)>45.f?3:0) : 16;
            const F32 xPercent=100.f*(x-mCompass.mLeft)/compassWidth;
            const S32 roof=llceil(depth*.01f*RPCompassStyle::depthAt(compass,compass.roof,xPercent));
            const S32 y=nativeCompass?compassText.mTop-cp(2):yTop-llmax(cp(trackDepth),roof+cp(3));
            const S32 degrees=(ll_round(bearing)+720)%360;
            const bool major=degrees%45==0;
            if (compass.track == Track::Dots) RPCompassArt::dot(x, y - 2, major ? 2 : 1, major ? accent : edge);
            else if (compass.track == Track::Film)
                gl_rect_2d(x - 2, y + 2, x + 2, y - (major ? 2 : 1), major ? accent : edge);
            else
            {
                const S32 length = cp(major ? 6 : 3);
                gl_line_2d(x, y, x, y - length, edge);
                if (compass.track == Track::Split && major)
                    gl_line_2d(x + 2, y, x + 2, y - length / 2, accent);
            }
            const bool narrowNative=nativeCompass&&compassText.getWidth()<cp(80);
            const S32 nearestDirection=((ll_round(mHeading/45.f)+16)%8)*45;
            if(major&&(!narrowNative||degrees==nearestDirection))
                print(directions[degrees/45],x,y-cp(nativeCompass&&!authoredCompass?15:12),compassInk,cp(30),compassTextScale);
        }
        if(authoredCompass) {} // Its original crest already owns the center marker.
        else if (premiumScene != AeloPremiumScenes::Style::None)
        {
            const auto marker = premiumScene == AeloPremiumScenes::Style::DeepCurrent
                ? AeloAppearance::rgb(0x9CF2FF) : AeloAppearance::rgb(0xFFE1A5);
            RPCompassArt::diamond(xCenter, yTop - cp(11), cp(4), cp(4), marker);
        }
        else if (compass.track == Track::Dots) RPCompassArt::diamond(xCenter, yTop - 10, 4, 3, accent);
        else if (compass.track == Track::Film) gl_rect_2d(xCenter-5, yTop-9, xCenter+5, yTop-12, accent);
        else gl_triangle_2d(xCenter-4, yTop-8, xCenter, yTop-13, xCenter+4, yTop-8, accent, true);
        if(!mSlimCompass)
        {
        const S32 regionY=nativeCompass?compassText.mTop-cp(authoredCompass?28:32):yTop-cp(47);
        print(mRegionCaption.wide,S32(domeX)+cp(9),regionY,compassInk,
            nativeCompass?llmax(12,compassText.getWidth()-cp(30)):mCompass.getWidth()*46/100,compassTextScale);
        const S32 shieldX=nativeCompass?compassText.mLeft+cp(8):S32(domeX)-mCompass.getWidth()*24/100;
        const S32 sy=regionY;
        const bool adult=mRegionAccess=="A", moderate=mRegionAccess=="M";
        if(adult)
        {
            gl_line_2d(shieldX-8,sy-7,shieldX,sy+8,edge);
            gl_line_2d(shieldX,sy+8,shieldX+8,sy-7,edge);
            gl_line_2d(shieldX+8,sy-7,shieldX-8,sy-7,edge);
        }
        else if(moderate)
        {
            gl_line_2d(shieldX-7,sy+7,shieldX+7,sy+7,edge);
            gl_line_2d(shieldX-7,sy+7,shieldX-7,sy-3,edge);
            gl_line_2d(shieldX+7,sy+7,shieldX+7,sy-3,edge);
            gl_line_2d(shieldX-7,sy-3,shieldX,sy-8,edge);
            gl_line_2d(shieldX+7,sy-3,shieldX,sy-8,edge);
        }
        else arc(F32(shieldX),F32(sy),8.f,8.f,0.f,F_TWO_PI,edge,20);
        print(mAccessCaption.wide,shieldX,sy,compassInk,cp(14),compassTextScale);
        const S32 parcelY = nativeCompass?compassText.mTop-cp(authoredCompass?42:47):yTop-cp(62);
        const S32 parcelWidth = nativeCompass?llmax(12,compassText.getWidth()-cp(6)):compassWidth*62/100;
        const F64 dwell = mDomeHoverSince ? now - mDomeHoverSince : 0.;
        if (!reduced && !mLightEffects && dwell > .7)
        {
            const auto* face = LLFontGL::scaledWindowFont(LLFontGL::getFontSansSerifSmall(), compassTextScale);
            const F32 overflow = face->getWidthF32(mParcelCaption.wide.c_str()) - parcelWidth;
            if (overflow > 2.f)
            {
                const F32 travel = overflow / 24.f;
                const F32 phase = F32(std::fmod(dwell - .7, 2.f * travel + 2.2f));
                const F32 progress = llclamp((phase - .55f) / travel, 0.f, 1.f) -
                    llclamp((phase - travel - 1.65f) / travel, 0.f, 1.f);
                const S32 left = xCenter - parcelWidth / 2;
                const LLLocalClipRect clip(LLRect(left, parcelY + cp(10), left + parcelWidth, parcelY - cp(10)));
                print(mParcelCaption.wide, left - ll_round(overflow * progress), parcelY,
                    compassMuted, S32_MAX, compassTextScale, LLFontGL::LEFT);
            }
            else
            {
                print(mParcelCaption.wide, xCenter, parcelY, compassMuted, parcelWidth, compassTextScale);
            }
        }
        else
        {
            print(mParcelCaption.wide, xCenter, parcelY, compassMuted, parcelWidth, compassTextScale);
        }
        }
        if(mDomeOpen)
        {
            for(S32 i=0;i<mPinCount;++i)
            {
                const F32 offset=std::remainder(mPins[i].heading-mHeading,360.f);
                if(std::abs(offset)>75.f)continue;
                const S32 x=xCenter+ll_round(offset/75.f*tapeHalf);
                gl_line_2d(x,yTop-cp(14),x,yTop-cp(20),accent);
            }
            print(mFlagsCaption.wide,xCenter,nativeCompass?compassText.mTop-cp(64):yTop-cp(74),compassMuted,
                nativeCompass?compassText.getWidth():compassWidth*72/100,compassTextScale);
        }
        const S32 trimY = yTop - ll_round(depth * .865f);
        if (!nativeCompass && compass.ornament == Ornament::Sprocket && compassWidth >= 250)
            for (S32 x = xCenter - compassWidth / 5; x <= xCenter + compassWidth / 5; x += 9)
                gl_rect_2d(x - 2, trimY + 2, x + 3, trimY - 1, edge);
        if (!pack && !nativeCompass && theme.compassAnimated && premiumMotion && !reduced && !mLightEffects &&
            gFocusMgr.getAppHasFocus() && compassWidth >= 250)
        {
            const F32 phase = F32(std::fmod(now, 4.0) / 4.0);
            const S32 x = xCenter + ll_round((phase - .5f) * compassWidth * .35f);
            const F32 xPercent=100.f*(x-mCompass.mLeft)/compassWidth;
            const S32 floor=ll_round(depth*.01f*RPCompassStyle::depthAt(compass,compass.floor,xPercent));
            const S32 y=llmax(trimY,yTop-floor+3);
            RPCompassArt::diamond(x, y, 5, 1, accent % (.80f * std::sin(phase * F_PI)));
        }
    }
    }

    const LLColor4 balanceEdge=!hide&&mBalanceDelta&&gainAge<1.8f?
        AurexaProfileDraw::mix(edge,mBalanceDelta>0?theme.fills[1]:theme.fills[0],1.f-gainAge/1.8f):edge;
    const F32 pulse=llclamp(1.f-F32(now-mNoticeSince)*2.f,0.f,1.f);
    if (mBar && !mOrbitThemeBar && !mRidge)
    {
        // Flat items in the bar: text and a glyph, with a soft highlight on hover.
        // Painted headers carry the instruments in their own material.
        const bool painted = mIllustratedHeader.theme != nullptr;
        const auto item = [&](LLButton* control)
        {
            if (!control->getVisible()) return false;
            if (grouped)
            {
                menuKey(control);
                return true;
            }
            const F32 feedback = llmax(llmax(hovered(control) ? 1.f : 0.f, control->aurexaReleaseGlow()),
                control->hasFocus() ? 1.f : 0.f);
            if (feedback > 0.f && !(mFirmament && control == mGauges[3])) // its bell has a light of its own
            {
                const LLColor4 wash = keyInk % (.10f * feedback);
                LLRect highlight(control->getRect());
                if (keysInSearch)
                {
                    highlight.mTop=llmin(highlight.mTop,hdr.search.mTop);
                    highlight.mBottom=llmax(highlight.mBottom,hdr.search.mBottom);
                }
                AurexaProfileDraw::rounded(highlight, 8.f, wash, wash);
            }
            return true;
        };
        if (!painted && item(mGauges[0]))
        {
            const auto box = mGauges[0]->getRect();
            mBarBalance.set(hide ? std::string("L$ \xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2") :
                AeloWallet::shown(mBalanceLabel, LLFontGL::getFontSansSerifBold(), F32(box.getWidth() - 8) / 1.08f));
            // What came in or went out takes the balance's place for a moment. It rises into it.
            const S64 change = AeloWallet::change();
            const F32 arrive = change && !reduced ? llclamp(AeloWallet::changeAge() / .22f, 0.f, 1.f) : 1.f;
            const S32 lift = ll_round((1.f - arrive) * (1.f - arrive) * -9.f);
            const LLColor4 tone = change ? AeloWallet::tone(change, menuInk) % arrive : menuInk;
            if(atelierHalo)print(mBarBalance.wide,box.mLeft,box.getCenterY()+lift,change?tone:menuDetail,box.getWidth()-4,.94f,LLFontGL::LEFT);
            else print(mBarBalance.wide, mFirmament ? box.mLeft + 4 : box.getCenterX(), box.getCenterY() + lift, tone, box.getWidth() - 8, 1.08f,
                mFirmament ? LLFontGL::LEFT : LLFontGL::HCENTER, LLFontGL::getFontSansSerifBold());
        }
        if (item(mGauges[1]))
        {
            const auto box = mGauges[1]->getRect();
            const bool roleplay = mRPLabel->getVisible();
            if (roleplay && !painted && !mFirmament && !(mac && haloLayout()))
            {
                // The mockup's divider between the Roleplay buttons and the day.
                gl_rect_2d(box.mLeft - 6, box.getCenterY() + 12, box.mLeft - 5, box.getCenterY() - 12, menuInk % .14f);
            }
            const bool compactClock=(painted && box.getWidth()<70) || (atelierHalo && box.getWidth()<96);
            print(roleplay ? mRPClock.wide : compactClock ? mShortClock.wide : mClockCaption.wide,
                mFirmament ? box.mRight - 4 : box.getCenterX(), box.getCenterY(), mFirmament ? ink : keyMuted,
                box.getWidth() - 4,roleplay && mFirmament?.9f:1.f,mFirmament ? LLFontGL::RIGHT : LLFontGL::HCENTER,
                mFirmament ? LLFontGL::getFontSansSerifBold() : nullptr,painted);
        }
        // Roleplay's outlined buttons, as in the life-sim mockup.
        for (auto* control : {mRPLabel, mRPPause})
        {
            if (!control->getVisible()) continue;
            const auto box = control->getRect();
            const bool hover = hovered(control) || control->hasFocus();
            if (painted)
            {
                const auto wash=keyInk%(hover?.20f:.08f);
                LLRect face(box);
                face.stretch(-2);
                AurexaProfileDraw::rounded(face,5.f,wash,wash);
            }
            else if (grouped) menuKey(control);
            else if (outlineDock)
                AeloStandard::button(box,1.f,false,control->hasMouseCapture(),control->hasFocus(),hover?1.f:0.f,false,AeloStandard::look,control);
            else
            {
                const LLColor4 rim = ink % (hover ? .30f : .18f);
                AurexaProfileDraw::rounded(box, 8.f, rim, rim);
                LLRect face(box);
                face.stretch(-1);
                const LLColor4 fill = AurexaProfileDraw::mix(paper, ink, hover ? .10f : 0.f);
                AurexaProfileDraw::rounded(face, 7.f, fill, fill);
            }
            const bool paused = AurexaRP::savedData()["options"]["paused"].asBoolean();
            static const LLWString labelText = utf8str_to_wstring("Label objects");
            static const LLWString pauseText = utf8str_to_wstring("Pause needs");
            static const LLWString resumeText = utf8str_to_wstring("Resume needs");
            print(control == mRPLabel ? labelText : paused ? resumeText : pauseText, box.getCenterX(), box.getCenterY(),
                keyInk, box.getWidth() - 8,1.f,LLFontGL::HCENTER,nullptr,painted);
        }
        if (item(mGauges[2]))
        {
            const auto box = mGauges[2]->getRect();
            if (atelierHalo)
            {
                const S32 mid=box.getCenterY();
                const auto signal=AeloAppearance::readable(accent,AeloAppearance::rgb(atelierSkin->material),3.f);
                const S32 count=mFPS<=0?0:mFPS<20?1:mFPS<30?2:mFPS<60?3:4;
                for(S32 i=0;i<4;++i)
                {
                    const S32 x=box.mLeft+12+4*i;
                    gl_rect_2d(x,mid-2+i*3,x+2,mid-6,signal%(i<count?1.f:.29f));
                }
                print(utf8str_to_wstring(std::to_string(mFPS)+" FPS"),box.mLeft+32,mid,menuInk,
                    box.getWidth()-38,.90f,LLFontGL::LEFT,LLFontGL::getFontSansSerifSmall());
            }
            else if (signatureKeys)
            {
                const auto signal=AeloAppearance::rgb(mPerfLabel=="Poor"?0xED4D26:
                    mPerfLabel=="Busy"?0xD49325:mPerfLabel=="Stable"?0x2DA67D:0x8D919A);
                const auto* small_=LLFontGL::getFontSansSerifSmall();
                // Meridian hangs this line from the right, under the time.
                const S32 from=mFirmament?llmax(box.mLeft,box.mRight-18-llceil(.96f*small_->getWidthF32(mPerfCaption.wide.c_str()))):box.mLeft;
                AeloNativePremium::Isoline::dot(F32(from+5),F32(box.getCenterY()),7,signal);
                print(mPerfCaption.wide,from+14,box.getCenterY(),ink,box.getWidth()-12,
                    .96f,LLFontGL::LEFT,small_);
            }
            else if (macMenu)
            {
                // Keep the state legible without relying on red/green. The
                // mark follows the measured viewer status, not network bars.
                const bool busy = mPerfLabel == "Busy", poor = mPerfLabel == "Poor";
                if (busy || poor)
                {
                    const auto signal = glassMenu ? AeloAppearance::rgb(poor ? 0xFF867F : 0xFFD560) :
                        theme.fills[poor ? 0 : 1];
                    AeloStandard::even(centered(box.getCenterX(), box.mBottom + 5, 14, 3), 1.5f, signal);
                }
                print(mPerfCaption.wide, box.getCenterX(), box.getCenterY(), menuInk, box.getWidth() - 4);
            }
            else if (painted && box.getWidth()<40)
            {
                // The number of lit steps shows quality even without colour.
                // The original tooltip still gives the label, FPS and latency.
                const int lit=mPerfLabel=="Stable"?3:mPerfLabel=="Busy"?2:mPerfLabel=="Poor"?1:0;
                const S32 baseline=box.getCenterY()-6;
                for (int step=0;step<3;++step)
                {
                    const S32 x=box.getCenterX()-6+step*5;
                    gl_rect_2d(x,baseline+4+4*step,x+3,baseline,keyInk%(step<lit?1.f:.27f));
                }
            }
            else
            {
                const LLColor4 tone = painted?keyInk:mPerfLabel == "Poor" ? theme.fills[0] : mPerfLabel == "Busy" ? theme.fills[1] : mutedInk;
                print(mPerfCaption.wide, box.getCenterX(), box.getCenterY(), tone, box.getWidth() - 4,1.f,LLFontGL::HCENTER,nullptr,painted);
            }
        }
        if (!painted && item(mGauges[3]))
        {
            const auto box = mGauges[3]->getRect();
            const F32 cx = F32(box.getCenterX()), cy = F32(box.getCenterY());
            const F32 since = F32(now - mNoticeSince);
            const bool quiet = gAgent.isDoNotDisturb();
            // A new notice: two soft rings spread from the bell, then settle.
            if (!quiet && !reduced && mNoticeSince > 0. && since < 1.6f)
                for (S32 ring = 0; ring < 2; ++ring)
                {
                    const F32 t = (since - F32(ring) * .35f) / 1.1f;
                    if (t <= 0.f || t >= 1.f) continue;
                    const F32 eased = 1.f - (1.f - t) * (1.f - t);
                    const F32 radius = 11.f + 15.f * eased;
                    arc(cx, cy, radius, radius, 0.f, F_TWO_PI, accent % (.55f * (1.f - t)), 48);
                }
            // While unread: a quiet glow behind the bell, breathing slowly.
            if (!signatureKeys && !mNoticeBadge.empty() && !quiet)
            {
                const F32 breath = reduced ? .5f : .5f + .5f * F32(std::sin(now * 2.2));
                const LLColor4 glow = (glassMenu ? LLColor4::black : accent) % (.10f + .08f * breath);
                AurexaProfileDraw::rounded(centered(box.getCenterX(), box.getCenterY(), 30, 30), 15.f, glow, glow);
            }
            const LLColor4 bell = quiet || reduced || glassMenu ? menuInk : AurexaProfileDraw::mix(ink, accent, pulse);
            glyph(12, box.getCenterX(), box.getCenterY(), bell, .82f);
            if (signatureKeys && !mNoticeBadge.empty())
            {
                // Reserve the count for its tooltip. The bell remains legible even at 99+.
                AeloNativePremium::Isoline::dot(cx+10.f,cy+10.f,12,raised);
                AeloNativePremium::Isoline::dot(cx+10.f,cy+10.f,8,quiet?mutedInk:
                    meridian?AeloAppearance::rgb(0xFB9942):AeloAppearance::rgb(0xED4D26));
            }
            else if (!mNoticeBadge.empty())
            {
                // The count pops once as it changes.
                const F32 pop = reduced ? 0.f : F32(std::sin(F_PI * llclamp(since / .35f, 0.f, 1.f)));
                const auto badge = centered(box.mRight - 9, box.mTop - 9, 22 + ll_round(6.f * pop), 14 + ll_round(4.f * pop));
                const auto fill = mac ? AeloAppearance::rgb(0xC72334) : accent;
                AurexaProfileDraw::rounded(badge, 7.f, fill, fill);
                print(mBadgeCaption.wide, badge.getCenterX(), badge.getCenterY(),
                    mac ? LLColor4::white : AeloAppearance::readable(paper, accent, 4.5f), 20, .82f);
            }
        }
    }
    else if (!mBar)
    {
        if (grouped) studioTray(mGauges, 3);
        paintDisc(mGauges[0],balanceEdge,1.f,true);
        paintDisc(mGauges[1],accent,(F32(mHour)+F32(mMinute)/60.f)/24.f,true);
        paintDisc(mGauges[2],mPerfLabel=="Poor"?theme.fills[0]:mPerfLabel=="Busy"?theme.fills[1]:edge,1.f,true);
        paintDisc(mGauges[3],gAgent.isDoNotDisturb()||reduced?edge:AurexaProfileDraw::mix(edge,accent,pulse),1.f,true);
        paintDisc(mGauges[4],edge,1.f,true);
    }
    if (!mOrbitThemeBar && !mRidge && !mFirmament)
    {
        const bool muted = gSavedSettings.getBOOL("MuteAudio"), talking = voiceOn();
        if (grouped && !mBar) studioTray(std::array{mSettingsKey, mAudioMixer, mAudioMute}, 3);
        for (auto* audio : {mVoiceKey, mAudioMute, mAudioMixer, mSettingsKey})
        {
            // Painted headers draw the cogwheel inside their alerts well.
            if (audio == mSettingsKey && mIllustratedHeader.theme) continue;
            if (grouped)
                menuKey(audio, (muted && audio == mAudioMute) || (talking && audio == mVoiceKey));
            else if (mBar)
            {
                const F32 feedback = llmax(hovered(audio) || audio->hasFocus() || audio->hasMouseCapture() ? 1.f : 0.f,
                    muted && audio == mAudioMute ? .8f : 0.f);
                if (audio == mVoiceKey && audio->getVisible() && talking)
                    AurexaProfileDraw::ellipse(headerFeedbackRect(audio->getRect()), accent % .26f);
                if (audio->getVisible() && feedback > 0.f)
                {
                    const LLColor4 wash = keyInk % (.10f * feedback);
                    // Halo keys are round; the classic bar's are soft squares.
                    if (haloLayout()) AurexaProfileDraw::ellipse(headerFeedbackRect(audio->getRect()), wash);
                    else AurexaProfileDraw::rounded(audio->getRect(), 8.f, wash, wash);
                }
            }
            else if (pack && audio->getVisible()) packPlate(audio->getRect(), PackArt::Button, pack->button, 1.f,
                hovered(audio) ? 1.f : 0.f, (muted && audio == mAudioMute) || audio->hasFocus() || audio->hasMouseCapture());
            else if (!pack) AurexaGlass::buttonChrome(audio->getRect(), 1.f, muted && audio == mAudioMute,
                audio->hasMouseCapture(), audio->hasFocus(), hovered(audio) ? 1.f : 0.f, false, !mLightEffects, 0.f, true);
        }
        const auto voiceInk = glassMenu ? AeloAppearance::rgb(0x96FFD2) : accent;
        ringGlyph(mVoiceKey, 23, talking && !hdr.theme ? voiceInk : LLVoiceClient::getInstance()->voiceEnabled() ? keyInk : keyMuted % .55f);
        ringGlyph(mAudioMute, muted ? 25 : 24, keyInk);
        ringGlyph(mAudioMixer, 21, keyInk);
        if (mSettingsKey->getVisible() && !mIllustratedHeader.theme)
        {
            const auto box = mSettingsKey->getRect();
            const S32 size = ll_round(AeloIcons::size(F32(box.getHeight())));
            AeloRPDraw::icon(AeloIcons::Icon::Settings, centered(box.getCenterX(), box.getCenterY(), size, size), menuInk);
        }
        if (!mIllustratedHeader.theme && mNoticeBadge.empty()) ringGlyph(mGauges[4],12,menuInk);
    }
    if(!mBar&&mGauges[0]->getVisible())
    {
        const auto box=mGauges[0]->getRect();
        const F32 scale=box.getHeight()/65.f;
        const bool floating = !hide && !mDeltaLabel.empty() && gainAge < F32(AeloWalletPolicy::hold);
        if (floating)
            print(mDeltaCaption.wide, box.getCenterX(),
                box.getCenterY() + ll_round((9.f + (reduced ? 0.f : llmin(gainAge, 1.5f) * 3.f)) * scale),
                AeloWallet::tone(mBalanceDelta, ink), box.getWidth() - 12, .8f * scale);
        else
            glyph(9,box.getCenterX(),box.getCenterY()+ll_round(10.f*scale),ink,scale);
        static const LLWString hidden=utf8str_to_wstring("Hidden");
        const auto& balance = hide ? hidden : mBalanceCaption.wide;
        const auto* mono = LLFontGL::getFontMonospace();
        const S32 textWidth = llmax(12, box.getWidth() - ll_round(18.f * scale));
        const F32 measured = mono->getWidthF32(balance.c_str());
        const F32 fit = llmin(scale, textWidth / llmax(1.f, measured));
        const F32 fontScale = llmax(.50f, std::floor(fit * 16.f) / 16.f);
        print(balance, box.getCenterX(), box.getCenterY() - ll_round(8.f * scale),
            ink, textWidth, fontScale, LLFontGL::HCENTER, mono);
    }
    if(!mBar&&mGauges[1]->getVisible())
    {
        if(mHour>=6&&mHour<18)ringGlyph(mGauges[1],10,ink);
        else
        {
            const auto box=mGauges[1]->getRect();
            const S32 size = ll_round(AeloIcons::size(static_cast<float>(box.getHeight())));
            AeloRPDraw::icon(AeloIcons::Icon::Moon, centered(box.getCenterX(), box.getCenterY(), size, size), ink);
        }
    }
    if(!mBar&&mGauges[2]->getVisible())
    {
        const auto box=mGauges[2]->getRect();
        const F32 scale=box.getHeight()/53.f;
        glyph(11,box.getCenterX(),box.getCenterY()+ll_round(6.f*scale),ink,scale);
        print(mPerfCaption.wide,box.getCenterX(),box.getCenterY()-ll_round(10.f*scale),ink,box.getWidth()-6,scale);
    }
    if (mBar) {}
    else if (mNoticeBadge.empty()) ringGlyph(mGauges[3],12,ink);
    else
    {
        const auto ring = notificationAnchor()->getRect();
        const F32 scale = ring.getHeight() / 43.f;
        glyph(12, ring.getCenterX(), ring.getCenterY() + ll_round(9.f * scale), ink, .72f * scale);
        const S32 badgeWidth = ll_round(27.f * scale);
        const auto badge = centered(ring.getCenterX(), ring.getCenterY() - ll_round(9.f * scale),
            badgeWidth, ll_round(15.f * scale));
        AurexaProfileDraw::rounded(badge, 7.f, raised, paper);
        print(mBadgeCaption.wide, badge.getCenterX(), badge.getCenterY(), ink, badgeWidth - 2, .87f * scale);
    }
    }

    if (mNoticeMore->getVisible())
        AurexaGlass::buttonChrome(mNoticeMore->getRect(), 1.f, false, mNoticeMore->hasMouseCapture(),
            mNoticeMore->hasFocus(), hovered(mNoticeMore) ? 1.f : 0.f);
    if (mPictureNoticeMore->getVisible())
        AurexaGlass::buttonChrome(mPictureNoticeMore->getRect(),1.f,false,mPictureNoticeMore->hasMouseCapture(),
            mPictureNoticeMore->hasFocus(),hovered(mPictureNoticeMore) ? 1.f : 0.f);
    if (nativeTheme && !signatureKeys)
    {
        const auto detail = [&](const LLButton* key)
        {
            if (key && key->getVisible()) premiumGesture(key,key->getRect());
        };
        for (auto* key : mGauges) detail(key);
        for (auto* key : mPixelActions) detail(key);
        for (auto* key : {mVoiceKey,mAudioMute,mAudioMixer,mSettingsKey,mPlaceBack,mPlaceForward,
                          mPortrait,mBarSearch,mMiniRail,mRPLabel,mRPPause,mNoticeMore,mPictureNoticeMore})
            detail(key);
    }
    for (S32 i = 0; i < S32(mContextNotices.size()); ++i)
    {
        auto* bubble = mContextNotices[i];
        if (!bubble || !bubble->getVisible()) continue;
        const F32 t = llclamp(F32(now - mContextAt[i]) * 5.f, 0.f, 1.f);
        auto box = bubble->getRect();
        if (!reduced && t < 1.f)
        {
            const F32 phase = 1.f - t;
            const F32 elasticity = phase * phase * std::cos(t * 6.5f);
            box.stretch(-ll_round(4.f * elasticity));
        }
        if (pack) packButton(bubble, box, hovered(bubble) ? 1.f : 0.f);
        else AurexaGlass::buttonChrome(box, 1.f, false, bubble->hasMouseCapture(), bubble->hasFocus(),
            hovered(bubble) ? 1.f : 0.f);
        if (pictureNotices() && box.getWidth() > 40 && mContextLabels[i] < -1000)
        {
            const auto& card = mNoticePictures[i];
            const auto* message = i < 2 && mShowingMessagePicture[i] && mMessageNotices[i].avatar == gAgentID &&
                mMessageNotices[i].session.notNull() ? &mMessageNotices[i] : nullptr;
            const auto* session = message ? LLIMModel::instance().findIMSession(message->session) : nullptr;
            if (!session || session->mParticipantUnreadMessageCount <= 0) message = nullptr;
            if (!message && card.event.isNull()) continue;
            const LLUUID& source = message ? (i==1 ? message->session : message->sender) : card.source;
            const bool groupPortrait = message ? i==1 : card.group;
            if ((source.notNull() && LLMuteList::getInstance()->isMuted(source)) ||
                (message && LLMuteList::getInstance()->isMuted(message->sender))) continue;
            const bool buttons = !message && box.getHeight()>=60 && isActionableNotice(i);
            const S32 x=box.mLeft+18, y=buttons ? box.mTop-18 : box.getCenterY();
            const auto ring=centered(x,y,26,26);
            static LLCachedControl<U32> attention(gSavedSettings,"AeloNoticeAttention",1);
            static LLCachedControl<U32> seconds(gSavedSettings,"AeloNoticePulseSeconds",10);
            const F32 age=F32(now-mContextAt[i]);
            F32 glow=0.f;
            if (!reduced && !mLightEffects && attention() && age>=0.f && age<F32(seconds()))
                glow=.18f*(1.f-std::cos(F_TWO_PI*age*(attention()==2 ? 1.5f : 1.f)));
            AurexaProfileDraw::rounded(ring,13.f,AurexaProfileDraw::mix(edge,accent,.62f+glow),paper);
            LLUUID imageID;
            if (source.notNull() && !groupPortrait)
            {
                if (const auto* cached=LLAvatarIconIDCache::getInstance()->get(source)) imageID=*cached;
            }
            else if (source.notNull())
            {
                if (const auto* group=LLGroupMgr::getInstance()->getGroupData(source)) imageID=group->mInsigniaID;
            }
            LLPointer<LLViewerFetchedTexture> image;
            if (imageID.notNull()) image=LLViewerTextureManager::getFetchedTexture(imageID,FTT_DEFAULT,true,LLGLTexture::BOOST_UI);
            if (image) image->addTextureStats(1024.f);
            if (image && image->hasGLTexture())
            {
                const auto frame=centered(x,y,22,22);
                const auto uv=AurexaProfileDraw::cover(image->getWidth(),image->getHeight(),22,22);
                AurexaProfileDraw::rounded(frame,11.f,LLColor4::white,LLColor4::white,image.get(),uv);
            }
            else if (source.notNull()) print(message ? message->monogram : card.initial,x,y,ink,22);
            else
            {
                constexpr std::array<S32,9> marks{0,2,2,12,9,16,6,5,9};
                glyph(marks[i],x,y,ink,.7f);
            }
            if (i==8 && source.notNull())
                glyph(9,x+9,y-7,accent,.52f);
            const bool detail=hovered(bubble) || bubble->hasFocus();
            const bool secondLine=detail || (!message && (card.kind=="PaymentReceived" || card.kind=="PaymentSent"));
            print(message ? message->name.wide : card.name.wide,box.mLeft+36,y+(secondLine?6:0),
                ink,box.getWidth()-76,.92f,LLFontGL::LEFT);
            if (secondLine)
            {
                static const std::array<LLWString,3> typing{
                    utf8str_to_wstring("Typing."),utf8str_to_wstring("Typing.."),utf8str_to_wstring("Typing…")};
                const auto& description=message && message->typingUntil>now
                    ? typing[reduced ? 2U : size_t(now*3.)%3U] : message ? message->snippet.wide : card.detail.wide;
                print(description,box.mLeft+36,y-8,mutedInk,box.getWidth()-46,.82f,LLFontGL::LEFT);
            }
            print(message ? mMessageNoticeCounts[i].wide : card.count.wide,
                box.mRight-17,y+(secondLine?6:0),ink,31,.84f);
            if (buttons)
            {
                static const LLWString decline=utf8str_to_wstring("Decline");
                static const LLWString accept=utf8str_to_wstring("Accept");
                static const LLWString join=utf8str_to_wstring("Join");
                static const LLWString teleport=utf8str_to_wstring("Teleport");
                const S32 mid=box.getCenterX();
                const LLRect left(box.mLeft+4,box.mBottom+27,mid-2,box.mBottom+3);
                const LLRect right(mid+2,box.mBottom+27,box.mRight-4,box.mBottom+3);
                AurexaProfileDraw::rounded(left,6.f,raised,paper);
                AurexaProfileDraw::rounded(right,6.f,edge,raised);
                print(decline,left.getCenterX(),left.getCenterY(),ink,left.getWidth()-8);
                print(card.kind=="JoinGroup" ? join : card.kind=="TeleportOffered" ? teleport : accept,
                    right.getCenterX(),right.getCenterY(),ink,right.getWidth()-8);
            }
        }
    }

    // Travel follows a shallow arc. Keep the slot colours as landmarks.
    if (grouped && mTravel[0]->getVisible()) studioTray(mTravel, 4);
    for(S32 i=0;i<=SLOT_COUNT;++i)
    {
        const auto color=i<SLOT_COUNT?
            (!mTravel[i]->getEnabled()?theme.frame:mSlotColors[i]>0?theme.fills[mSlotColors[i]-1]:edge):edge;
        if (grouped)
        {
            auto* slot = mTravel[i];
            if (!slot->getVisible()) continue;
            studioKey(slot);
            const auto& box = slot->getRect();
            if (i < SLOT_COUNT && slot->getEnabled() && mSlotColors[i] > 0)
                AurexaProfileDraw::ellipse(centered(box.getCenterX(), box.mTop - 5, 5, 5), color);
        }
        else paintDisc(mTravel[i],color);
    }
    static LLCachedControl<bool> drawerSpring(gSavedSettings, "AeloPortraitSpring", true);
    const bool origin = AeloOriginMotion::enabled();
    const bool animateDrawer = origin ? AeloOriginMotion::available() : bool(drawerSpring);
    const bool motionPaused = origin && !animateDrawer;
    if (motionPaused) mDrawerDrive.snap(mDrawerDrive.target);
    const auto drawerFeel = AeloOriginMotion::configuredFeel(AeloAppearance::tokens.reduceMotion);
    if (origin && animateDrawer)
    {
        const auto& clock = AeloWindowMotion::clock;
        // The first frame shows where it starts, so filling the page cannot skip any motion.
        if (mDrawerFrame != 0 && mDrawerFrame != clock.frame)
            mDrawerDrive.step(clock.seconds, mDrawerDrive.closing() ? drawerFeel.close : drawerFeel.open * 1.2f);
        mDrawerFrame = clock.frame;
        if (!mDrawerDrive.closing() && mDrawerDrive.value > .997f) mDrawerDrive.snap(1.f);
    }
    const auto recipe = AeloOriginMotion::configuredSettings(AeloAppearance::tokens.reduceMotion);
    const F32 progress = animateDrawer ? llclamp(origin ? mDrawerDrive.value : mDrawerMotion.sample(now), 0.f, 1.f) : 1.f;
    const bool drawerTravel = origin ? recipe.style != AeloOriginMotion::Style::Fade :
        !reduced && !mLightEffects && !AeloAppearance::tokens.reduceMotion;
    const bool exitingDrawer = animateDrawer && mPage == Page::None &&
        (origin ? mDrawerDrive.closing() && !AeloWindowMotion::gone(mDrawerDrive) : mDrawerMotion.to == 0.f && progress > 0.f);
    const bool moving = animateDrawer && (drawerPage(mPage) || exitingDrawer) && (progress < 1.f || exitingDrawer);
    const bool spring = moving && (origin || drawerTravel);
    const auto priorTransform = AeloAppearance::windowTransform;
    AeloAppearance::WindowTransform drawerTransform;
    if (spring && !origin)
    {
        const auto& panel = exitingDrawer ? mDrawerExitRect : mDrawer;
        const auto& anchor = mDrawerAnchor.isEmpty() ? panel : mDrawerAnchor;
        const F32 rest = 1.f - progress;
        const auto offset = gGL.getUITranslation();
        const auto uiScale = LLUI::getScaleFactor();
        drawerTransform = {1.f - .08f * rest,
            rest * (.08f * (offset.mV[VX] + panel.getCenterX()) + .12f * (anchor.getCenterX() - panel.getCenterX())),
            rest * (.08f * (offset.mV[VY] + panel.getCenterY()) + .12f * (anchor.getCenterY() - panel.getCenterY()))};
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.pushMatrix();
        gGL.translatef(drawerTransform.offsetX * uiScale.mV[VX], drawerTransform.offsetY * uiScale.mV[VY], 0.f);
        gGL.scalef(drawerTransform.scale, drawerTransform.yScale(), 1.f);
        AeloAppearance::windowTransform = drawerTransform;
    }
    const F32 switchFraction = animateDrawer ? mDrawerSwitch.sample(now) : 1.f;
    const auto isDrawerChild = [&](const LLView* child)
    {
        return child == mInput || child == mClose || std::find(mRows.begin(), mRows.end(), child) != mRows.end() ||
            (mPage == Page::Wheel && std::find(mWedges.begin(), mWedges.end(), child) != mWedges.end());
    };
    const auto paintDrawer = [&](F32 opacity)
    {
        if (exitingDrawer)
        {
            if (pack) packPlate(mDrawerExitRect, PackArt::Drawer, pack->dock, opacity, 0.f, false);
            else if (haloPaint || grouped) haloPanel(mDrawerExitRect, opacity, 16.f);
            else AurexaProfileDraw::rounded(mDrawerExitRect, 12.f, raised % opacity, paper % opacity);
            print(mDrawerExitTitle, mDrawerExitRect.getCenterX(), mDrawerExitRect.mTop-20,
                ink % opacity, mDrawerExitRect.getWidth()-60);
            if (origin)
                for (const auto& [row, caption] : mDrawerExitRows)
                    if (!row.isEmpty()) print(caption, row.getCenterX(), row.getCenterY(), ink % opacity, row.getWidth()-12);
        }
        else if(mPage==Page::Wheel&&haloLayout()&&!pack&&mDrawer.getWidth()>=260)
        {
            // Halo quick wheel: one calm disc, roomy tiles that glow toward the pointer.
            AurexaProfileDraw::ellipse(mDrawer, edge % (.55f * opacity));
            LLRect face(mDrawer);
            face.stretch(-1);
            AurexaProfileDraw::ellipse(face, paper % (.95f * opacity));
            const S32 cx = mDrawer.getCenterX(), cy = mDrawer.getCenterY();
            const S32 core = mDrawer.getWidth() * 30 / 100;
            AurexaProfileDraw::ellipse(centered(cx, cy, core, core), raised % opacity);
            static const auto titles = []
            {
                std::array<LLWString, RAIL_COUNT> result{};
                for (S32 i = 0; i < RAIL_COUNT; ++i) result[size_t(i)] = utf8str_to_wstring(categories[size_t(i)]);
                return result;
            }();
            print(titles[size_t(mWedge)], cx, cy + 30, ink % opacity, core - 16, 1.15f, LLFontGL::HCENTER, LLFontGL::getFontSansSerifBold());
            for (S32 i = 0; i < RAIL_COUNT; ++i)
            {
                auto& glow = mWedgeGlow[size_t(i)];
                AeloMotion::step(glow, i == mWedge ? 1.f : 0.f, AeloMotion::bouncy);
                const auto* wedge = mWedges[size_t(i)];
                if (!wedge->getVisible()) continue;
                LLRect tile = wedge->getRect();
                tile.stretch(ll_round(6.f + 2.f * glow.value));
                const LLColor4 fill = AurexaProfileDraw::mix(raised, accent, llclamp(glow.value, 0.f, 1.f) * .55f);
                AurexaProfileDraw::rounded(tile, 16.f, fill % opacity, fill % opacity);
                if (!glow.settled(i == mWedge ? 1.f : 0.f)) dirtyRect();
            }
            for (auto* wedge : mWedges) paintChip(wedge, 12.f);
        }
        else if(mPage==Page::Wheel)
        {
            if (pack) packPlate(mDrawer, PackArt::Drawer, AurexaProfileDraw::Shape::Oval, opacity, 0.f, false);
            else disc(mDrawer,paper % opacity,edge % opacity,mStyle);
            const F32 x=F32(mDrawer.getCenterX()),y=F32(mDrawer.getCenterY()),r=F32(mDrawer.getWidth())*.5f;
            arc(x,y,r*.74f,r*.74f,0.f,F_TWO_PI,edge%.8f,40);
            arc(x,y,r*.34f,r*.34f,0.f,F_TWO_PI,edge%.8f,32);
            for(S32 i=0;i<RAIL_COUNT;++i)
            {
                const F32 angle=(F32(i)+.5f)*F_PI/4.f;
                const F32 c=std::cos(angle),s=std::sin(angle);
                gl_line_2d(ll_round(x+r*.34f*c),ll_round(y+r*.34f*s),ll_round(x+r*c),ll_round(y+r*s),edge);
            }
            const F32 center=F_PI/2.f-F32(mWedge)*F_PI/4.f;
            arc(x,y,r*.72f,r*.72f,center-F_PI/8.f,center+F_PI/8.f,accent,12);
            for (auto* wedge : mWedges) paintChip(wedge, 7.f);
        }
        else if (mPage == Page::Notifications && haloLayout() && mBar)
        {
            // Halo Notification Center: a panel that slides in from the right
            // with one card per notification and its own buttons.
            mHaloPanel.show(true);
            AeloMotion::step(mHaloPanel, AeloMotion::gentle);
            const F32 a = mHaloPanel.alpha() * opacity;
            LLRect panel(mDrawer);
            panel.translate(ll_round((1.f - mHaloPanel.amount()) * 28.f), 0);
            haloPanel(panel, a, 18.f);
            mHaloNoticeHits.clear();
            AeloRPDraw::text("Notifications", panel.mLeft + 18, panel.mTop - 28, ink % a, true, 200, 0, false);
            {
                const std::string dnd = gAgent.isDoNotDisturb() ? "Do not disturb \xC2\xB7 on" : "Do not disturb";
                const S32 w = AeloRPDraw::textWidth(dnd, false) + 20;
                const LLRect chip(panel.mRight - 48 - w, panel.mTop - 14, panel.mRight - 48, panel.mTop - 42);
                const LLColor4 fill = gAgent.isDoNotDisturb() ? accent % (.22f * a) : ink % (.06f * a);
                AurexaProfileDraw::rounded(chip, 14.f, fill, fill);
                AeloRPDraw::text(dnd, chip.getCenterX(), chip.getCenterY(), mutedInk % a, false, w - 8, 1);
                mHaloNoticeHits.push_back({chip, [] { gAgent.setDoNotDisturb(!gAgent.isDoNotDisturb()); }});
            }
            // Everything, or only the money.
            constexpr std::array<const char*, 2> tabs{"All", "Transactions"};
            const S32 listTop = panel.mTop - 92, listBottom = panel.mBottom + 44;
            for (S32 t = 0, left = panel.mLeft + 12; t < S32(tabs.size()); ++t)
            {
                const LLRect tab(left, panel.mTop - 50, left + AeloRPDraw::textWidth(tabs[t], true) + 28, panel.mTop - 78);
                const bool on = mNoticeTab == t;
                const LLColor4 fill = on ? accent % (.24f * a) : ink % ((tab.pointInRect(mMouse.mX, mMouse.mY) ? .10f : .05f) * a);
                AurexaProfileDraw::rounded(tab, 14.f, fill, fill);
                AeloRPDraw::text(tabs[t], tab.getCenterX(), tab.getCenterY(), (on ? ink : mutedInk) % a, on, tab.getWidth() - 8, 1);
                mHaloNoticeHits.push_back({tab, [this, t] { mNoticeTab = t; mMoneyScroll = 0; }});
                left = tab.mRight + 6;
            }
            if (mNoticeTab == 1)
            {
                const auto& money = AeloWallet::entries();
                constexpr S32 rowHeight = 56, gap = 6;
                // What the last day came to, over the list.
                S64 in = 0, out = 0;
                const F64 since = LLDate::now().secondsSinceEpoch() - 86400.;
                for (const auto& entry : money)
                {
                    if (entry.when < since) break;
                    if (!entry.failed) (entry.amount > 0 ? in : out) += entry.amount;
                }
                S32 y = listTop;
                if (!money.empty())
                {
                    const std::string gained = in ? AeloWallet::amount(in) : "", spent = out ? AeloWallet::amount(out) : "";
                    AeloRPDraw::text(in || out ? "Last 24 hours" : "Nothing in the last 24 hours", panel.mLeft + 18, y - 10, mutedInk % a, false, 190);
                    S32 right = panel.mRight - 20;
                    AeloRPDraw::text(spent, right, y - 10, AeloWallet::tone(-1, ink) % a, true, 110, 2);
                    if (out) right -= AeloRPDraw::textWidth(spent, true) + 14;
                    AeloRPDraw::text(gained, right, y - 10, AeloWallet::tone(1, ink) % a, true, 110, 2);
                    y -= 28;
                }
                const S32 fits = llmax(1, (y - listBottom + gap) / (rowHeight + gap));
                const S32 last = llmax(0, S32(money.size()) - fits);
                mMoneyScroll = llclamp(mMoneyScroll, 0, last);
                const S32 top = y;
                for (S32 i = mMoneyScroll; i < llmin(S32(money.size()), mMoneyScroll + fits); ++i, y -= rowHeight + gap)
                {
                    const auto& entry = money[size_t(i)];
                    const LLRect row(panel.mLeft + 12, y, panel.mRight - 12, y - rowHeight);
                    const LLColor4 fill = ink % ((row.pointInRect(mMouse.mX, mMouse.mY) ? .07f : .045f) * a);
                    AurexaProfileDraw::rounded(row, 14.f, fill, fill);
                    moneyRow(row, entry, a, 14);
                    mHaloNoticeHits.push_back({row, [this, entry] { show(Page::None); AeloWallet::open(entry); }});
                }
                if (last)
                {
                    // How far down the list you are.
                    const S32 length = top - y - gap, thumb = llmax(24, length * fits / S32(money.size()));
                    const S32 at = top - (length - thumb) * mMoneyScroll / last;
                    const LLColor4 fill = ink % (.28f * a);
                    AurexaProfileDraw::rounded(LLRect(panel.mRight - 8, at, panel.mRight - 5, at - thumb), 1.5f, fill, fill);
                }
                if (money.empty())
                {
                    const S32 middle = (panel.mTop + panel.mBottom) / 2;
                    AeloRPDraw::text("No transactions yet", panel.getCenterX(), middle + 10, ink % a, true, panel.getWidth() - 40, 1);
                    AeloRPDraw::text("L$ you send or get shows up here.", panel.getCenterX(), middle - 12, mutedInk % a, false, panel.getWidth() - 40, 1);
                }
            }
            else
            {
                std::vector<LLNotificationPtr> notices;
                // Everything shown in the viewer, from its "Visible" channel.
                if (auto channel = LLNotifications::instance().getChannel("Visible"))
                channel->forEachNotification([&](LLNotificationPtr n)
                {
                    if (!n || n->isRespondedTo() || n->isCancelled() || mHaloDismissed.count(n->id())) return;
                    if (!haloCard(n)) return;
                    notices.push_back(n);
                });
                std::sort(notices.begin(), notices.end(), [](const LLNotificationPtr& x, const LLNotificationPtr& y)
                    { return x->getDate() > y->getDate(); });
                const F64 nowSeconds = LLDate::now().secondsSinceEpoch();
                S32 y = listTop;
                for (const auto& n : notices)
                {
                    // Its buttons (Teleport, Accept, Decline...), at most three.
                    std::vector<std::pair<std::string, std::string>> buttons;
                    if (const auto form = n->getForm())
                        for (S32 i = 0; i < form->getNumElements() && buttons.size() < 12; ++i)
                        {
                            const LLSD element = form->getElement(i);
                            if (element["type"].asString() == "button")
                                buttons.emplace_back(element["name"].asString(), AeloGift::label(n, element["name"].asString(), element["text"].asString()));
                        }
                    const S32 rows = S32(buttons.size() + 2) / 3, h = 64 + rows * 40;
                    if (y - h < panel.mBottom + 44) break;
                    const LLRect card(panel.mLeft + 12, y, panel.mRight - 12, y - h);
                    y -= h + 8;
                    const bool over = card.pointInRect(mMouse.mX, mMouse.mY);
                    const LLColor4 fill = ink % ((over ? .07f : .045f) * a);
                    AurexaProfileDraw::rounded(card, 14.f, fill, fill);
                    const F64 age = llmax(0., nowSeconds - n->getDate().secondsSinceEpoch());
                    const std::string when = age < 60. ? std::string("Just now") : age < 3600. ? llformat("%d min ago", S32(age / 60.)) :
                        age < 86400. ? llformat("%d h ago", S32(age / 3600.)) : llformat("%d days ago", S32(age / 86400.));
                    const std::string kind = n->getType() == "offer" ? "Offer" : "Notice";
                    const bool present = n->getName() == "UserGiveItem";
                    const auto [happened, about] = present ? AeloGift::lines(n->getMessage()) : std::pair<std::string, std::string>(n->getMessage(), "");
                    const auto shown = [](const std::string& words) { return AeloChatHeads::previewLine(AeloFramePolicy::systemDisplay(AeloLinkText::readable(words)), 160); };
                    if (const auto* money = AeloWallet::find(n->getPayload()["transaction"].asUUID()))
                    {
                        moneyRow(LLRect(card.mLeft, card.mTop, card.mRight, card.mTop - 62), *money, a, 38);
                        mHaloNoticeHits.push_back({card, [this] { mNoticeTab = 1; mMoneyScroll = 0; }});
                    }
                    else
                    {
                        AeloRPDraw::text(shown(happened), card.mLeft + 14, card.mTop - 20, ink % a, true, card.getWidth() - 50);
                        AeloRPDraw::text((about.empty() ? kind : shown(about)) + " \xC2\xB7 " + when, card.mLeft + 14, card.mTop - 40, mutedInk % a, false, card.getWidth() - 50);
                    }
                    // Dismiss: hides the card here; the notice stays in its history.
                    const LLRect close(card.mRight - 30, card.mTop - 8, card.mRight - 8, card.mTop - 30);
                    AeloRPDraw::icon(AeloIcons::Icon::Close, close, mutedInk % a, 2.f);
                    const LLUUID id = n->id();
                    mHaloNoticeHits.insert(mHaloNoticeHits.begin(), {close, [this, id] { mHaloDismissed.insert(id); }});
                    S32 bx = card.mRight - 12;
                    for (size_t b = buttons.size(); b-- > 0;)
                    {
                        const auto& [name, text] = buttons[b];
                        const bool primary = b == 0;
                        const S32 cols = llmin(3, S32(buttons.size())), row = S32(b) / 3, col = S32(b) % 3;
                        const S32 w = (card.getWidth() - 24 - 8 * (cols - 1)) / cols;
                        const S32 keyLeft = card.mLeft + 12 + col * (w + 8), keyBottom = card.mBottom + 12 + (rows - 1 - row) * 40;
                        const LLRect key(keyLeft, keyBottom + 32, keyLeft + w, keyBottom);
                        (void)bx;
                        const bool hot = key.pointInRect(mMouse.mX, mMouse.mY);
                        if (primary)
                        {
                            const LLColor4 face = (hot ? AurexaProfileDraw::mix(accent, LLColor4::white, .1f) : accent) % a;
                            AurexaProfileDraw::rounded(key, 10.f, face, face);
                            AeloRPDraw::text(text, key.getCenterX(), key.getCenterY(), paper % a, true, w - 8, 1);
                        }
                        else
                        {
                            AurexaProfileDraw::rounded(key, 10.f, ink % ((hot ? .22f : .14f) * a), ink % ((hot ? .22f : .14f) * a));
                            LLRect hole(key);
                            hole.stretch(-1);
                            AurexaProfileDraw::rounded(hole, 9.f, paper % a, paper % a);
                            AeloRPDraw::text(text, key.getCenterX(), key.getCenterY(), ink % a, false, w - 8, 1);
                        }
                        const std::string button = name;
                        LLNotificationPtr notice = n;
                        const bool gift = text == AeloGift::wearLabel;
                        mHaloNoticeHits.push_back({key, [notice, button, gift]
                        {
                            LLSD response = notice->getResponseTemplate();
                            response[button] = true;
                            if (gift) response[AeloGift::wear] = true;
                            notice->respond(response);
                        }});
                    }
                }
                if (notices.empty())
                    AeloRPDraw::text("You're all caught up.", panel.getCenterX(), (panel.mTop + panel.mBottom) / 2, mutedInk % a, false, panel.getWidth() - 40, 1);
            }
            const LLRect history(panel.mLeft + 18, panel.mBottom + 34, panel.mLeft + 140, panel.mBottom + 12);
            AeloRPDraw::text("History", history.mLeft, history.getCenterY(), accent % a, false, 120);
            mHaloNoticeHits.push_back({history, [] { LLFloaterReg::showInstance("notification_well_window"); }});
            if (!mHaloPanel.resting()) dirtyRect();
        }
        else if(mPage!=Page::None)
        {
            const F32 radius=mStyle==2?23.f:mStyle==1?5.f:15.f;
            const F32 phase=switchFraction;
            LLRect panel=mDrawer;
            // Morph in place only when both pages open from the same edge.
            // Draw the full new surface when moving to a different area of the HUD.
            if (phase<1.f && drawerTravel &&
                mDrawerExitRect.mLeft == mDrawer.mLeft && mDrawerExitRect.mTop == mDrawer.mTop)
                panel.mBottom=ll_round(lerp(F32(mDrawerExitRect.mBottom),F32(mDrawer.mBottom),phase));
            if (pack) packPlate(panel, PackArt::Drawer, pack->dock, opacity, 0.f, false);
            else if (haloPaint || grouped)
            {
                // Halo pop-over: calm glass or the active theme's fitted frame.
                haloPanel(panel, opacity, 16.f);
            }
            else AurexaProfileDraw::rounded(panel,radius,raised%opacity,paper%opacity);
            if (isolinePage)
                AeloNativePremium::Isoline::ground(&mDrawer, LLRect(mDrawer.mLeft + 6, mDrawer.mTop, mDrawer.mRight - 6, mDrawer.mBottom),
                    F32(mDrawer.mTop - 34), 7.f, *isolinePage, opacity, false);
            else gl_line_2d(mDrawer.mLeft+14,mDrawer.mTop-34,mDrawer.mRight-14,mDrawer.mTop-34,(grouped?AeloStandard::look.line:haloPaint?ink%.07f:edge)%opacity);
            if (phase<1.f)
            {
                print(mDrawerExitTitle,mDrawer.getCenterX(),mDrawer.mTop-20,ink%(1.f-phase),mDrawer.getWidth()-60);
                if (origin)
                    for (const auto& [row, caption] : mDrawerExitRows)
                        if (!row.isEmpty()) print(caption, row.getCenterX() - (drawerTravel ? ll_round(8.f * phase) : 0), row.getCenterY(),
                            ink % (1.f - phase), row.getWidth() - 12);
            }
            if(!(mLauncher&&mPage==Page::Tools))
                print(mTitleCaption.wide,mDrawer.mLeft+18,mDrawer.mTop-20,ink%(opacity*phase),mDrawer.getWidth()-60,1.f,
                    LLFontGL::LEFT);
            if(mLauncher&&mPage==Page::Tools)
            {
                mLauncherItems.clear();
                constexpr std::array<RPToolCatalog::Group, 5> columns{RPToolCatalog::Group::Everyday,
                    RPToolCatalog::Group::Camera, RPToolCatalog::Group::Create, RPToolCatalog::Group::Roleplay,
                    RPToolCatalog::Group::Social};
                constexpr std::array<const char*, 5> headings{"EVERYDAY", "CAMERA & GRAPHICS", "CREATE",
                    "ROLEPLAY", "SOCIAL & SHOP"};
                static std::array<LLWString, 5> wideHeadings{};
                const S32 top = mDrawer.mTop - 62, footer = mDrawer.mBottom + 46;
                const S32 columnWidth = (mDrawer.getWidth() - 32) / S32(columns.size());
                constexpr S32 itemHeight = 26;
                const S32 rows = llmax(1, (top - 22 - footer) / itemHeight);
                for (size_t c = 0; c < columns.size(); ++c)
                {
                    if (wideHeadings[c].empty()) wideHeadings[c] = utf8str_to_wstring(headings[c]);
                    const S32 x = mDrawer.mLeft + 16 + S32(c) * columnWidth;
                    print(wideHeadings[c], x + 10, top, mutedInk % opacity, columnWidth - 16, .78f, LLFontGL::LEFT,
                        LLFontGL::getFontSansSerifBold());
                    S32 shown = 0, y = top - 22;
                    for (const auto& tool : mTools)
                    {
                        if (tool.group != columns[c] || tool.name == "all_tools") continue;
                        if (shown == rows - 1)
                        {
                            const LLRect more(x, y + itemHeight / 2, x + columnWidth - 8, y - itemHeight / 2);
                            static const LLWString moreLabel = utf8str_to_wstring("More…");
                            print(moreLabel, x + 10, y, accent % opacity, columnWidth - 20, 1.f, LLFontGL::LEFT);
                            mLauncherItems.emplace_back(more, std::string("#section:") + std::to_string(c));
                            break;
                        }
                        const LLRect item(x, y + itemHeight / 2, x + columnWidth - 8, y - itemHeight / 2);
                        const bool over = item.pointInRect(mMouse.mX, mMouse.mY);
                        if (over)
                        {
                            const LLColor4 wash = ink % (.09f * opacity);
                            AurexaProfileDraw::rounded(item, 7.f, wash, wash);
                        }
                        print(utf8str_to_wstring(tool.title), x + 10, y, ink % opacity, columnWidth - 20, 1.f,
                            LLFontGL::LEFT);
                        mLauncherItems.emplace_back(item, tool.name);
                        y -= itemHeight;
                        ++shown;
                    }
                }
                gl_line_2d(mDrawer.mLeft + 16, footer, mDrawer.mRight - 16, footer, edge % opacity);
                static const LLWString hint = utf8str_to_wstring("Drag any tool onto the dock to keep it there.");
                static const LLWString customize = utf8str_to_wstring("Customize HUD…");
                print(hint, mDrawer.mLeft + 20, footer - 20, mutedInk % opacity, mDrawer.getWidth() / 2, 1.f, LLFontGL::LEFT);
                const LLRect custom(mDrawer.mRight - 150, footer - 8, mDrawer.mRight - 16, footer - 32);
                const LLColor4 rim = AurexaProfileDraw::mix(edge, accent, custom.pointInRect(mMouse.mX, mMouse.mY) ? .8f : 0.f);
                AurexaProfileDraw::rounded(custom, 7.f, rim % opacity, rim % opacity);
                LLRect face(custom);
                face.stretch(-1);
                AurexaProfileDraw::rounded(face, 6.f, paper % opacity, paper % opacity);
                print(customize, custom.getCenterX(), custom.getCenterY(), ink % opacity, custom.getWidth() - 8);
                mLauncherItems.emplace_back(custom, std::string("#customize"));
            }
            if(mPage==Page::Performance)
                for(S32 i=0;i<3;++i)
                    print(mPerfCaptions[i].wide,mDrawer.getCenterX(),mDrawer.mTop-48-i*17,ink,mDrawer.getWidth()-24);
            if(mPage==Page::Wallet)
            {
                static const LLWString hidden=utf8str_to_wstring("Balance hidden");
                print(hide?hidden:mBalanceCaption.wide,mDrawer.getCenterX(),mDrawer.mTop-48,ink);
                if(!hide&&!mDeltaLabel.empty()&&gainAge<F32(AeloWalletPolicy::hold))print(mDeltaCaption.wide,mDrawer.getCenterX(),mDrawer.mTop-65,AeloWallet::tone(mBalanceDelta,ink));
            }
            if(mPage==Page::Time)print(mClockCaption.wide,mDrawer.getCenterX(),mDrawer.mTop-50,ink);
            if(mPage==Page::Location)print(mFlagsCaption.wide,mDrawer.getCenterX(),mDrawer.mTop-78,mutedInk,mDrawer.getWidth()-20);
            if(mPage==Page::Confirm)print(mConfirmCaption.wide,mDrawer.getCenterX(),mDrawer.mTop-50,ink,mDrawer.getWidth()-24);
        }
        for (auto* row : mRows) paintChip(row, mPage == Page::Wheel ? 10.f : 7.f, mPage == Page::Wheel);
        if (mPage != Page::Wheel && mPage != Page::None && !exitingDrawer && !(mLauncher && mPage == Page::Tools))
        {
            for (auto* row : mRows)
            {
                if (!row->getVisible()) continue;
                const auto& box = row->getRect();
                const S32 cx = box.mLeft + 20, cy = box.getCenterY();
                const LLColor4 tone = (row->getEnabled() ? ink : mutedInk) % (opacity * switchFraction);
                AeloRPDraw::icon(rowIcon(row->getLabelSelected()), LLRect(cx - 8, cy + 8, cx + 8, cy - 8), tone);
            }
            if (mInput->getVisible())
            {
                const auto& field = mInput->getRect();
                const S32 cy = field.getCenterY();
                AeloRPDraw::icon(AeloIcons::Icon::Search, LLRect(field.mLeft + 8, cy + 7, field.mLeft + 22, cy - 7), mutedInk % opacity);
                if (mInput->getText().empty() && !mInput->hasFocus())
                    print(utf8str_to_wstring(mPage == Page::Search ? "Search commands, places and tools" :
                        mPage == Page::Places ? "Find a place, landmark or region" : "Type to search"),
                        field.mLeft + 30, cy, mutedInk % opacity, field.getWidth() - 36, 1.f, LLFontGL::LEFT);
            }
        }
        if ((moving || switchFraction < 1.f) && !exitingDrawer)
        {
            LLViewDrawContext fade((AeloUIBlend::capturing || AeloOriginMotion::drawing ? 1.f : opacity) * switchFraction);
            for (auto i = getChildList()->rbegin(); i != getChildList()->rend(); ++i)
            {
                LLView* child = *i;
                if (isDrawerChild(child)) drawChild(child);
            }
        }
    };
    mDrawerPointerPose = {};
    if (spring && origin)
    {
        LLRect screenPanel;
        localRectToScreen(exitingDrawer ? mDrawerExitRect : mDrawer, &screenPanel);
        const auto pose = AeloWindowMotion::pose(AeloOriginMotion::box(screenPanel), AeloOriginMotion::box(mDrawerOrigin.bounds()),
            progress, drawerFeel.bend > 0.f ? AeloWindowMotion::Kind::Launch : AeloWindowMotion::Kind::Popup, drawerFeel);
        LLRect picture = screenPanel;
        picture.stretch(isolinePage ? 22 : 14); // a ridge rises a little above its card
        AeloMotionRender::layer(*this, picture, pose, [&] { paintDrawer(1.f); });
        mDrawerPointerPose = pose;
    }
    else paintDrawer(exitingDrawer ? progress : moving ? .4f + .6f * progress : 1.f);
    if (spring && !origin)
    {
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popMatrix();
        AeloAppearance::windowTransform = priorTransform;
    }
    for (auto* pin : mPinButtons) paintChip(pin, 6.f);
    for (auto* arrow : {mPlaceBack, mPlaceForward})
    {
        if (!arrow->getVisible() || mOrbitThemeBar || mRidge) continue; // the Orbit instrument draws its own
        const auto box = headerFeedbackRect(arrow->getRect());
        const bool live = arrow->getEnabled(), over = live && hovered(arrow), down = live && arrow->hasMouseCapture();
        if (grouped) menuKey(arrow);
        else if (over || down)
            AurexaProfileDraw::ellipse(centered(box.getCenterX(), box.getCenterY(), box.getHeight() - 2, box.getHeight() - 2),
                accent % (down ? .26f : .14f));
        const bool back = arrow == mPlaceBack;
        // A chevron that nudges toward where it goes while you hover.
        const S32 nudge = over && keyMotion ? (back ? -1 : 1) : 0;
        const LLRect glyph(box.getCenterX() - 7 + nudge, box.getCenterY() + 7, box.getCenterX() + 7 + nudge, box.getCenterY() - 7);
        if (grouped) AeloIconDraw::draw(back ? AeloIcons::Icon::Back : AeloIcons::Icon::Forward, glyph,
            menuInk % (live ? 1.f : .45f), AeloAppearance::tokens.increaseContrast, false);
        else AeloRPDraw::icon(back ? AeloIcons::Icon::Back : AeloIcons::Icon::Forward, glyph,
            live ? (over && !hdr.theme ? accent : keyInk) : keyMuted % .45f, 2.f);
    }
    if (mPlaceSearch->getVisible())
    {
        const auto& box = mPlaceSearch->getRect();
        const bool active = mPage == Page::Places || hovered(mPlaceSearch);
        if (box.getWidth() > box.getHeight() + 8)
        {
            // In the bar: a field-like pill.
            const LLRect iconBox(box.mLeft + 10, box.getCenterY() + 7, box.mLeft + 24, box.getCenterY() - 7);
            if (grouped)
            {
                AeloStandard::field(box, 1.f, AeloStandard::look, active || mPlaceSearch->hasFocus() ? 1.f : 0.f);
                studioIcon(AeloIcons::Icon::Search, iconBox, 1.f);
            }
            else
            {
                const LLColor4 rim = AurexaProfileDraw::mix(edge, accent, active ? .8f : 0.f) % (active ? .9f : .45f);
                AurexaProfileDraw::rounded(box, F32(box.getHeight()) * .5f, rim, rim);
                LLRect well(box);
                well.stretch(-1);
                const LLColor4 fill = AurexaProfileDraw::mix(paper, ink, active ? .10f : .06f);
                AurexaProfileDraw::rounded(well, F32(well.getHeight()) * .5f, fill, fill);
                AeloRPDraw::icon(AeloIcons::Icon::Search, iconBox, active ? accent : mutedInk, 1.8f);
            }
            static const LLWString hint = utf8str_to_wstring("Find a place");
            print(hint, box.mLeft + 32, box.getCenterY(), mac ? ink : mutedInk, box.getWidth() - 40, 1.f, LLFontGL::LEFT);
        }
        else if (grouped)
        {
            studioKey(mPlaceSearch, mPage == Page::Places);
            studioIcon(AeloIcons::Icon::Search, centered(box.getCenterX(), box.getCenterY(), 16, 16), 1.f);
        }
        else
        {
            // Around the compass: a round button.
            if (active)
                AurexaProfileDraw::ellipse(centered(box.getCenterX(), box.getCenterY(), box.getHeight() - 2, box.getHeight() - 2),
                    accent % (mPage == Page::Places ? .24f : .14f));
            AeloRPDraw::icon(AeloIcons::Icon::Search, LLRect(box.getCenterX() - 8, box.getCenterY() + 8,
                box.getCenterX() + 8, box.getCenterY() - 8), active ? accent : ink, 1.9f);
        }
    }
    if (!mOrbitThemeBar && mFavoriteHere->getVisible() &&
        (!mRidge || mRidgeLife.shown(F32(mFavoriteHere->getRect().getCenterX())) > .95f))
    {
        const auto box = headerFeedbackRect(mFavoriteHere->getRect());
        const bool hover = hovered(mFavoriteHere);
        const F32 t = F32(now - mFavoriteChanged);
        F32 scale = 1.f, hop = 0.f, sparkle = 0.f;
        const F32 room=F32(llmin(box.getHeight(),box.getWidth()))*.5f;
        if (keyMotion && t >= 0.f && t < 1.f)
        {
            if (mFavorited)
            {
                // Hop up, land with a squash, then settle.
                const F32 decay = std::exp(-5.5f * t);
                hop = (hdr.theme?.16f*room:7.f) * std::abs(std::sin(t * F_PI / .32f)) * decay;
                scale = 1.f + (hdr.theme?.15f:.38f) * std::sin(t * F_PI / .22f) * decay;
                sparkle = t < .7f ? t / .7f : 0.f;
            }
            else scale = .7f + .3f * llclamp(t / .22f, 0.f, 1.f);
        }
        const F32 cx = F32(box.getCenterX()), cy = F32(box.getCenterY()) + hop;
        const F32 baseRadius=hdr.theme?llmin(7.8f,room*.60f):llmax(6.f,F32(box.getHeight())*.30f);
        const F32 radius=baseRadius * scale * (hover && !mFavorited ? 1.08f : 1.f);
        if (glassMenu) menuKey(mFavoriteHere);
        else if ((hover || mFavoriteHere->hasMouseCapture()) && !mFirmament)
            AurexaProfileDraw::ellipse(centered(box.getCenterX(), box.getCenterY(), box.getHeight() - 2, box.getHeight() - 2),
                accent % (mFavoriteHere->hasMouseCapture() ? .22f : .12f));
        if (mFavorited)
        {
            static const LLColor4 gold(1.f, .79f, .28f, 1.f);
            const LLColor4 fill=isoline?ink:hdr.theme?AurexaProfileDraw::mix(gold,keyInk,.24f):
                AurexaProfileDraw::mix(gold,accent,.15f);
            if (sparkle > 0.f)
            {
                // A ring and six specks burst out and fade.
                const F32 fade = 1.f - sparkle;
                const F32 outer=room-hop-1.f;
                const F32 ring=hdr.theme?radius+(outer-radius)*sparkle:radius+4.f+10.f*sparkle;
                arc(cx,cy,ring,ring,0.f,F_TWO_PI,fill % (.5f * fade),40);
                for (S32 i = 0; i < 6; ++i)
                {
                    const F32 angle = F_PI_BY_TWO + F32(i) * F_TWO_PI / 6.f + .26f;
                    const F32 reach=hdr.theme?ring:radius+5.f+13.f*sparkle;
                    gGL.color4fv((fill % fade).mV);
                    gl_circle_2d(cx + std::cos(angle) * reach, cy + std::sin(angle) * reach,
                        hdr.theme?.70f*fade+.30f:1.8f*fade+.4f,10,true);
                }
            }
            if (hdr.theme) star(cx,cy,radius+.75f,keyInk%.60f,true);
            else star(cx,cy-.6f,radius+1.2f,LLColor4(0.f,0.f,0.f,.18f),true);
            star(cx, cy, radius, fill, true);
        }
        else
            star(cx, cy, radius, hover && !hdr.theme && !glassMenu ? accent : keyMuted, false, 1.6f);
    }
    if (mPortraitHoverSince && now - mPortraitHoverSince >= .4 && mManaged.tooltip.width() > 48)
    {
        LLRect tip = rect(mManaged.tooltip);
        if (mFirmament)
        {
            const S32 x=mDockVisible[0] ? mToolTargets[0].mRight+8 : 16;
            tip=LLRect(x,mHaloYou.mBottom-8,x+tip.getWidth(),mHaloYou.mBottom-36);
        }
        const S32 width = LLFontGL::getFontSansSerifSmall()->getWidth(mProfileCaption.wide.c_str()) + 24;
        if (mSidekick) tip.mLeft = llmax(tip.mLeft, tip.mRight - width);
        else tip.mRight = llmin(tip.mRight, tip.mLeft + width);
        tip.mBottom = tip.mTop - 28;
        AurexaProfileDraw::rounded(tip, 8.f, edge, raised);
        print(mProfileCaption.wide, tip.getCenterX(), tip.getCenterY(), ink, tip.getWidth() - 16);
    }
    // ISOLINE and MERIDIAN put up a sign of their own.
    if(now<mArrivalUntil&&gSavedSettings.getBOOL("RPOrbitArrival")&&mPage==Page::None&&!mRidge&&!mFirmament)
    {
        const S32 x=getRect().getWidth()/2,y=getRect().getHeight()/2;
        const auto box=centered(x,y,llmin(360,getRect().getWidth()-26),76);
        const F32 alpha=reduced?1.f:llclamp(F32(mArrivalUntil-now)*1.8f,0.f,1.f);
        AurexaProfileDraw::rounded(box,22.f,raised%alpha,paper%alpha);
        static const LLWString arriving=utf8str_to_wstring("Now entering");
        print(arriving,x,y+20,theme.muted%alpha);
        print(mRegionCaption.wide,x,y,ink%alpha,box.getWidth()-32);
        print(mParcelCaption.wide,x,y-19,ink%alpha,box.getWidth()-32);
    }
    if (meridian && !mHaloMap.isEmpty() && mPage == Page::None && !(mHaloCalm && !mHaloPeek))
        drawMeridianMap();
    else if (!mRidge && !mHaloMap.isEmpty() && mPage == Page::None && !(mHaloCalm && !mHaloPeek))
    {
        // Halo minimap: a round radar, north up, 40 m across; friends in the
        // accent colour, everyone else soft. Click it for the full mini-map.
        const S32 cx = mHaloMap.getCenterX(), cy = mHaloMap.getCenterY(), r = mHaloMap.getWidth() / 2;
        if (isoline)
        {
            // Same north-up instrument as Overview, with a live heading.
            const bool hot=mHaloMap.pointInRect(mMouse.mX,mMouse.mY);
            AurexaProfileDraw::ellipse(mHaloMap,hot?mutedInk:isoPalette.rule);
            AurexaProfileDraw::ellipse(centered(cx,cy,2*r-2,2*r-2),paper);
            arc(F32(cx),F32(cy),r*.41f,r*.41f,0.f,F_TWO_PI,isoPalette.rule,48);
            for (S32 tick=0;tick<48;++tick)
            {
                if (tick<2 || tick>46) continue;
                const F32 angle=F_TWO_PI*F32(tick)/48.f;
                const F32 dx=std::sin(angle),dy=std::cos(angle);
                const S32 stop=tick%4==0?r-11:r-7;
                gl_line_2d(cx+ll_round(dx*(r-5)),cy+ll_round(dy*(r-5)),
                           cx+ll_round(dx*stop),cy+ll_round(dy*stop),tick%4==0?mutedInk:isoPalette.rule);
            }
        }
        else
        {
            AurexaProfileDraw::ellipse(mHaloMap, edge % .55f);
            AurexaProfileDraw::ellipse(centered(cx, cy, 2 * r - 2, 2 * r - 2), paper % .9f);
            AurexaProfileDraw::ellipse(centered(cx, cy, r, r), ink % .05f);
        }
        static const LLWString north = utf8str_to_wstring("N");
        print(north, cx, mHaloMap.mTop - 10, mutedInk, 20, .9f, LLFontGL::HCENTER, LLFontGL::getFontSansSerifBold());
        uuid_vec_t ids;
        std::vector<LLVector3d> positions;
        const LLVector3d here = gAgent.getPositionGlobal();
        LLWorld::getInstance()->getAvatars(&ids, &positions, here, 20.f);
        const F32 scale = F32(r - (isoline?18:8)) / 20.f;
        for (size_t i = 0; i < ids.size() && i < positions.size(); ++i)
        {
            if (ids[i] == gAgentID) continue;
            const LLVector3d offset = positions[i] - here;
            const S32 x = cx + ll_round(F32(offset.mdV[VX]) * scale), y = cy + ll_round(F32(offset.mdV[VY]) * scale);
            const bool friendly = LLAvatarTracker::instance().isBuddy(ids[i]);
            AurexaProfileDraw::ellipse(centered(x, y, friendly ? 9 : 7, friendly ? 9 : 7), friendly ? accent : ink % .55f);
        }
        // You: a small arrow pointing where you face.
        const F32 heading = (90.f - mHeading) * DEG_TO_RAD;
        const F32 hx = std::cos(heading), hy = std::sin(heading);
        const S32 reach=isoline?18:12;
        gl_line_2d(cx,cy,cx+ll_round(hx*reach),cy+ll_round(hy*reach),isoline?ink:accent);
        if (isoline) AurexaProfileDraw::ellipse(centered(cx,cy,14,14),paper);
        AurexaProfileDraw::ellipse(centered(cx,cy,10,10),isoline?AeloAppearance::rgb(0xED4D26):accent);
    }
    // Halo: new notifications pop in on the side (newest first, one at a time).
    mHaloToastHits.clear();
    if (haloLayout() && mBar && !mHaloAlerts.isEmpty())
    {
        const F64 clock = LLFrameTimer::getElapsedSeconds();
        const F64 nowDate = LLDate::now().secondsSinceEpoch();
        if (mHaloSeenDate < 0.) mHaloSeenDate = nowDate; // nothing old pops up after login
        if (clock >= mHaloToastScan)
        {
            mHaloToastScan = clock + .4;
            LLNotificationPtr newest;
            if (auto channel = LLNotifications::instance().getChannel("Visible"))
                channel->forEachNotification([&](LLNotificationPtr n)
                {
                    if (!n || n->isRespondedTo() || n->isCancelled() || mHaloDismissed.count(n->id())) return;
                    if (!haloCard(n)) return;
                    if (n->getDate().secondsSinceEpoch() <= mHaloSeenDate) return;
                    if (!newest || n->getDate() > newest->getDate()) newest = n;
                });
            if (newest)
            {
                mHaloSeenDate = newest->getDate().secondsSinceEpoch();
                mHaloToastNotice = newest;
                mHaloToastUntil = clock + 8.;
                mHaloToast.spring.snap(0.f);
            }
        }
        const bool live = mHaloToastNotice && !mHaloToastNotice->isRespondedTo() && !mHaloToastNotice->isCancelled() &&
            !mHaloDismissed.count(mHaloToastNotice->id());
        mHaloToast.show(live && clock < mHaloToastUntil && mPage == Page::None && !(mHaloCalm && !mHaloPeek));
        AeloMotion::step(mHaloToast, AeloMotion::gentle);
        if (mHaloToast.visible() && mHaloToastNotice)
        {
            const F32 a = mHaloToast.alpha();
            const LLNotificationPtr n = mHaloToastNotice;
            std::vector<std::pair<std::string, std::string>> buttons;
            if (const auto form = n->getForm())
                for (S32 i = 0; i < form->getNumElements() && buttons.size() < 12; ++i)
                {
                    const LLSD element = form->getElement(i);
                    if (element["type"].asString() == "button")
                        buttons.emplace_back(element["name"].asString(), AeloGift::label(n, element["name"].asString(), element["text"].asString()));
                }
            const S32 rows = S32(buttons.size() + 2) / 3, w = 360, h = 70 + rows * 40;
            S32 right = (mFirmament && mDockVisible[1] ? mToolTargets[1].mLeft-10 : getRect().getWidth()-16)
                + ll_round((1.f - mHaloToast.amount()) * 30.f);
            S32 top = mRidge ? getRect().getHeight() - 16 : mHaloAlerts.mBottom - (nativeTheme ? 28 : 12);
            if (mFirmament) top=mManaged.chiclets.bottom-8;
            if (!mKeyStrip.isEmpty() && right-w<mKeyStrip.mRight) top=llmin(top,mKeyStrip.mBottom-8);
            if (mSidekick) right=SidekickHUD::noticeEdge(mBotBounds,right,top,w,h);
            const LLRect card(right - w, top, right, top - h);
            haloPanel(card, a, 16.f);
            const auto* money = AeloWallet::find(n->getPayload()["transaction"].asUUID());
            if (money) moneyRow(LLRect(card.mLeft, card.mTop, card.mRight, card.mTop - 70), *money, a, 40);
            else AeloRPDraw::icon(AeloHaloIcons::forTool("bell"), LLRect(card.mLeft + 14, card.mTop - 12, card.mLeft + 34, card.mTop - 32), accent % a, 2.f);
            const bool present = n->getName() == "UserGiveItem";
            const auto [happened, about] = present ? AeloGift::lines(n->getMessage()) : std::pair<std::string, std::string>(n->getMessage(), "");
            const auto shown = [](const std::string& words) { return AeloChatHeads::previewLine(AeloFramePolicy::systemDisplay(AeloLinkText::readable(words)), 160); };
            if (!money) AeloRPDraw::text(shown(happened), card.mLeft + 44, card.mTop - 22, ink % a, true, w - 90);
            if (!money) AeloRPDraw::text((about.empty() ? std::string(n->getType() == "offer" ? "Offer" : "Notice") : shown(about)) + " \xC2\xB7 just now", card.mLeft + 44, card.mTop - 42, mutedInk % a, false, w - 90);
            const LLRect close(card.mRight - 30, card.mTop - 10, card.mRight - 10, card.mTop - 30);
            AeloRPDraw::icon(AeloIcons::Icon::Close, close, mutedInk % a, 2.f);
            const LLUUID id = n->id();
            mHaloToastHits.push_back({close, [this, id] { mHaloDismissed.insert(id); }});
            S32 bx = card.mRight - 12;
            for (size_t b = buttons.size(); b-- > 0;)
            {
                const auto& [name, text] = buttons[b];
                const bool primary = b == 0;
                const S32 cols = llmin(3, S32(buttons.size())), row = S32(b) / 3, col = S32(b) % 3;
                const S32 bw = (card.getWidth() - 24 - 8 * (cols - 1)) / cols;
                const S32 keyLeft = card.mLeft + 12 + col * (bw + 8), keyBottom = card.mBottom + 12 + (rows - 1 - row) * 40;
                const LLRect key(keyLeft, keyBottom + 32, keyLeft + bw, keyBottom);
                (void)bx;
                if (primary) AurexaProfileDraw::rounded(key, 10.f, accent % a, accent % a);
                else
                {
                    AurexaProfileDraw::rounded(key, 10.f, ink % (.16f * a), ink % (.16f * a));
                    LLRect hole(key);
                    hole.stretch(-1);
                    AurexaProfileDraw::rounded(hole, 9.f, paper % a, paper % a);
                }
                AeloRPDraw::text(text, key.getCenterX(), key.getCenterY(), (primary ? paper : ink) % a, primary, bw - 8, 1);
                const std::string button = name;
                const bool gift = text == AeloGift::wearLabel;
                mHaloToastHits.push_back({key, [n, button, gift]
                {
                    LLSD response = n->getResponseTemplate();
                    response[button] = true;
                    if (gift) response[AeloGift::wear] = true;
                    n->respond(response);
                }});
            }
            // Pointing at it keeps it on screen; clicking the card (not its buttons)
            // opens all notifications. Checked last, so Teleport/Accept act directly.
            if (card.pointInRect(mMouse.mX, mMouse.mY)) mHaloToastUntil = llmax(mHaloToastUntil, clock + 2.);
            mHaloToastHits.insert(mHaloToastHits.begin(), {card, [this, tab = money ? 1 : 0] { show(Page::Notifications); mNoticeTab = tab; }});
            dirtyRect();
        }
    }
    if (haloLayout() && mBar && !mHaloAlerts.isEmpty() && mPage == Page::None &&
        ((!mFirmament && !mSidekick) || mHaloToastHits.empty()) && AeloUpdater::state() == AeloUpdater::State::Ready)
    {
        // An update is downloaded and checked: a quiet pill beside the alerts.
        const std::string label = "Update ready";
        const S32 w = AeloRPDraw::textWidth(label, true) + 34;
        const bool beside = !signatureKeys && mHaloAlerts.mLeft - mHaloWhere.mRight >= w + 20;
        S32 right = mFirmament && mDockVisible[1] ? mToolTargets[1].mLeft-10 :
            beside ? mHaloAlerts.mLeft - 10 : mRidge ? mHaloAlerts.mRight - 16 : mHaloAlerts.mRight;
        // If the header is full, use the row below the waiting script dialogs
        // instead of covering the clock or RP actions with an update notice.
        S32 top = beside ? mHaloAlerts.getCenterY() + 16 : mHaloAlerts.mBottom - (nativeTheme ? 64 : 48);
        if (!beside && !mKeyStrip.isEmpty() && right-w<mKeyStrip.mRight)
            top=llmin(top,mManaged.chiclets.bottom-8);
        if (mRidge) top = mHaloAlerts.mTop + 62; // standing over the summit
        if (mSidekick) right=SidekickHUD::noticeEdge(mBotBounds,right,top,w,32);
        mHaloUpdatePill = LLRect(right - w, top, right, top - 32);
        AurexaProfileDraw::rounded(mHaloUpdatePill, 16.f, accent % .5f, accent % .5f);
        LLRect face(mHaloUpdatePill);
        face.stretch(-1);
        AurexaProfileDraw::rounded(face, 15.f, AurexaProfileDraw::mix(paper, accent, .18f), AurexaProfileDraw::mix(paper, accent, .18f));
        AeloRPDraw::text(label, face.getCenterX() + 6, face.getCenterY(), ink, true, w - 26, 1);
        AeloRPDraw::icon(AeloHaloIcons::forTool("download"), LLRect(face.mLeft + 8, face.getCenterY() + 7, face.mLeft + 22, face.getCenterY() - 7), ink, 2.f);
    }
    else mHaloUpdatePill = LLRect();
    AeloNearbyRibbon::setCalm(mHaloCalm && !mHaloPeek);
    AeloNearbyRibbon::setInputShown(mNearbyInput != nullptr);
    nearbyLines(false);
    if (mNearbyInput)
    {
        // The text box sits inside the ribbon's say box (hidden with the ribbon).
        LLRect say = AeloNearbyRibbon::sayRect();
        const bool show = !say.isEmpty() && mPage == Page::None && mBar;
        if (show && mNearbyInput->getRect() != say) mNearbyInput->setShape(say);
        if (show) AeloNearbyRibbon::fitInput(*mNearbyInput, signatureKeys);
        if (mNearbyInput->getVisible() != show)
        {
            if (!show && mNearbyInput->hasFocus()) mNearbyInput->setFocus(false);
            mNearbyInput->setVisible(show);
        }
    }
    if ((moving || switchFraction < 1.f) && !exitingDrawer)
    {
        // These drawer children were drawn with the same transform as the
        // chrome. Keep the native hit targets in their final positions.
        for (auto i = getChildList()->rbegin(); i != getChildList()->rend(); ++i)
        {
            LLView* child = *i;
            if (!isDrawerChild(child)) drawChild(child);
        }
    }
    else LLPanel::draw();
    if (signatureKeys && mNearbyInput && mNearbyInput->getVisible()) AeloNearbyRibbon::drawInputDetails(*mNearbyInput);
    AeloNativePremium::pixelViewport(getLocalRect());
    if (moving || (animateDrawer && drawerPage(mPage) && mDrawerSwitch.sample(now) < 1.f)) dirtyRect();
    if (mHudDebug)
    {
        const S32 width = llmin(348, getRect().getWidth() - 24);
        const S32 bottom = mManaged.actions.top + 16;
        const LLRect panel(12, bottom + 52, 12 + width, bottom);
        AurexaProfileDraw::rounded(panel, 9.f, edge, paper);
        static const LLWString title = utf8str_to_wstring("Orbit HUD CPU timings");
        print(title, 24, bottom + 34, ink, width - 24, 1.f, LLFontGL::LEFT);
        print(mHudMetrics.wide, 24, bottom + 15, theme.muted, width - 24, .95f, LLFontGL::LEFT);
        mHudDrawMs = (F64(LLTimer::getTotalSeconds()) - debugStart) * 1000.;
    }
}

Orbit* deck=nullptr;
bool hidingClassic=false;
bool originalMini=true, originalChiclets=true;
LLHandle<LLFloater> walkHandle;
LLRect classicWalk;
LLHandle<LLView> chicletParent;
LLHandle<LLView> currentNoticeAnchor;

struct ChatAnchor
{
    const char* name;
    LLHandle<LLFloater> window{};
    RPHudLayout::Bounds bounds{};
    bool placed = false;
};
// Only nearby chat in its own window sits in the HUD's chat corner. The People
// & chat window is far bigger than that corner and keeps its own place.
std::array<ChatAnchor, 1> chatAnchors{{{"nearby_chat"}}};

void updateChatAnchors(Orbit& orbit)
{
    static LLCachedControl<bool> dock(gSavedSettings, "AurexaChatDock", true);
    const auto zone = orbit.managedLayout().chat;
    LLRect screen;
    orbit.localRectToScreen(rect(zone), &screen);
    S32 nextBottom = screen.mBottom;
    for (auto& anchor : chatAnchors)
    {
        auto* chat = LLFloaterReg::findInstance(anchor.name);
        if (!dock || !chat || !chat->isInVisibleChain() || chat->getParent() != gFloaterView || chat->isMinimized())
        {
            anchor.placed = false;
            continue;
        }
        if (gFocusMgr.childHasMouseCapture(chat)) continue;
        // Once the person drags the chat somewhere, it stays there.
        if (chat->aeloUserPlaced())
        {
            anchor.window = chat->getHandle();
            anchor.bounds = zone;
            anchor.placed = true;
            continue;
        }
        if (!anchor.placed || anchor.window.get() != chat || !(anchor.bounds == zone))
        {
            const S32 width = llmin(screen.getWidth(), chat->getRect().getWidth());
            const S32 height = llmin(screen.mTop - nextBottom, chat->getRect().getHeight());
            if (width >= chat->getMinWidth() && height >= chat->getMinHeight())
            {
                LLRect local;
                chat->getParent()->screenRectToLocal(screen, &local);
                if (width != chat->getRect().getWidth() || height != chat->getRect().getHeight())
                    chat->reshape(width, height);
                chat->setOrigin(local.mLeft, local.mBottom + nextBottom - screen.mBottom);
            }
            anchor.window = chat->getHandle();
            anchor.bounds = zone;
            anchor.placed = true;
        }
        LLRect occupied;
        chat->localRectToScreen(chat->getLocalRect(), &occupied);
        nextBottom = llmax(nextBottom, occupied.mTop + 8);
    }
}

void returnChiclets()
{
    if (auto* parent = chicletParent.get(); parent && LLChicletBar::instanceExists())
    {
        auto* bar = LLChicletBar::getInstance();
        parent->addChild(bar);
        bar->setFollowsAll();
        bar->setShape(parent->getLocalRect());
    }
    chicletParent = LLHandle<LLView>();
    currentNoticeAnchor = LLHandle<LLView>();
}

void dockNotificationWindow(LLView* anchor)
{
    if (auto* floater = LLFloaterReg::findTypedInstance<LLFloaterNotificationsTabbed>("notification_well_window"))
        if (auto* dock = floater->getDockControl(); dock && dock->getDock() != anchor)
            dock->setDock(anchor);
}
}

const char* RPTopBar::dockKey(ToolDock dock)
{
    switch (dock)
    {
        case ToolDock::Left: return "left";
        case ToolDock::Right: return "right";
        case ToolDock::Action: return "action";
        case ToolDock::Overflow: return "overflow";
    }
    return "overflow";
}

const char* RPTopBar::dockLabel(ToolDock dock)
{
    switch (dock)
    {
        case ToolDock::Left: return "Left rail";
        case ToolDock::Right: return "Right rail";
        case ToolDock::Action: return "Action bar";
        case ToolDock::Overflow: return "Overflow";
    }
    return "Overflow";
}

const char* RPTopBar::reservedToolDock(std::string_view name)
{
    return name == "inventory" || name == "people" || name == "search" || name == "map" ? "Left rail" : nullptr;
}

std::string RPTopBar::toolProfile()
{
    const auto profile = gSavedPerAccountSettings.getString("RPOrbitToolProfile");
    return std::find(profileNames.begin(), profileNames.end(), profile) != profileNames.end() ? profile : "Everyday";
}

LLSD RPTopBar::toolLayout()
{
    const auto profile = toolProfile();
    const LLSD layouts = gSavedPerAccountSettings.getLLSD("RPOrbitToolLayouts");
    return layouts.has(profile) ? layouts[profile] : defaultToolLayout(profile, true);
}

void RPTopBar::selectToolProfile(const std::string& profile)
{
    if (profile != toolProfile() && std::find(profileNames.begin(), profileNames.end(), profile) != profileNames.end())
    {
        gSavedPerAccountSettings.setString("RPOrbitToolProfile", profile);
        ++toolChanges;
    }
}

void RPTopBar::loadTools()
{
    syncToolAccount();
    if (gAgentID.notNull())
    {
        // The redesign starts every account on the mockup's dock once. The
        // previous arrangement stays in the saved layouts for reference.
        LLSD layouts = gSavedPerAccountSettings.getLLSD("RPOrbitToolLayouts");
        if (!layouts.isMap()) layouts = LLSD::emptyMap();
        if (!layouts.has(redesignBackup))
        {
            const LLSD previous = layouts.has("Everyday") ? layouts["Everyday"] : LLSD::emptyMap();
            layouts[redesignBackup] = previous;
            LLSD next = defaultToolLayout("Everyday", false);
            if (previous.has("sizes")) next["sizes"] = previous["sizes"];
            if (previous.has("button_sizes")) next["button_sizes"] = previous["button_sizes"];
            layouts["Everyday"] = next;
            gSavedPerAccountSettings.setLLSD("RPOrbitToolLayouts", layouts);
            gSavedPerAccountSettings.setString("RPOrbitToolProfile", "Everyday");
            ++toolChanges;
            return;
        }
    }
    if (gAgentID.notNull() && gToolBarView && gToolBarView->orbitToolLocations().size() &&
        !gSavedPerAccountSettings.getLLSD("RPOrbitToolLayouts").has("Everyday"))
        writeToolLayout("Everyday", defaultToolLayout("Everyday", true));
    else
        ++toolChanges;
}

unsigned RPTopBar::toolRevision()
{
    return toolChanges;
}

bool RPTopBar::placeTool(const std::string& name, ToolDock dock, int rank)
{
    if (reservedToolDock(name) || !toolAvailable(name)) return false;
    LLSD next = toolLayout();
    eraseTool(next, name);
    auto& list = next[dockKey(dock)];
    if (rank < 0 || rank >= list.size()) list.append(name);
    else list.insert(rank, name);
    commitToolLayout(next);
    return true;
}

bool RPTopBar::removeTool(const std::string& name)
{
    if (deck && deck->stripActive()) return deck->stripTake(name);
    LLSD next = toolLayout();
    if (!eraseTool(next, name)) return false;
    commitToolLayout(next);
    return true;
}

void RPTopBar::resetTools(ToolDock dock, bool all)
{
    LLSD defaults = defaultToolLayout(toolProfile(), false);
    if (all)
    {
        commitToolLayout(defaults);
        return;
    }
    LLSD next = toolLayout();
    const auto* key = dockKey(dock);
    const LLSD commands = defaults[key];
    for (auto it = commands.beginArray(); it != commands.endArray(); ++it) eraseTool(next, it->asString());
    next[key] = commands;
    next["sizes"].erase(key);
    commitToolLayout(next);
}

bool RPTopBar::undoTools(bool redo)
{
    syncToolAccount();
    auto& from = redo ? toolRedo : toolUndo;
    auto& to = redo ? toolUndo : toolRedo;
    if (from.empty()) return false;
    const auto edit = from.back();
    from.pop_back();
    selectToolProfile(edit.profile);
    rememberToolEdit(to, edit.profile, toolLayout());
    writeToolLayout(edit.profile, edit.layout);
    return true;
}

int RPTopBar::dockSize(ToolDock dock)
{
    return dock == ToolDock::Overflow ? 40 : partSize(Part(S32(dock) - 1));
}

void RPTopBar::resizeDock(ToolDock dock, int size)
{
    if (dock != ToolDock::Overflow) resizePart(Part(S32(dock) - 1), size);
}

int RPTopBar::partSize(Part part)
{
    return savedPartSize(toolLayout()["sizes"], part);
}

void RPTopBar::resizePart(Part part, int size)
{
    const auto& spec = RPHudLayout::sizeSettings[size_t(part)];
    LLSD next = toolLayout();
    next["sizes"][spec.key] = llclamp(size, spec.minimum, spec.maximum);
    commitToolLayout(next);
}

void RPTopBar::resetDockSizes()
{
    LLSD next = toolLayout();
    next.erase("sizes");
    next.erase("button_sizes");
    commitToolLayout(next);
}

LLSD RPTopBar::sizableButtons()
{
    const LLSD layout = toolLayout();
    LLSD buttons = LLSD::emptyArray();
    const auto add = [&](const std::string& id, const std::string& label, Dock dock)
    {
        LLSD entry;
        entry["id"] = id;
        entry["label"] = std::string(dockLabel(dock)) + " · " + label;
        entry["size"] = savedButtonSize(layout["button_sizes"], id,
            savedPartSize(layout["sizes"], Part(S32(dock) - 1)));
        entry["custom"] = layout["button_sizes"][id].isInteger();
        buttons.append(entry);
    };
    for (S32 i = 0; i < RAIL_COUNT; ++i) add(railSizeKeys[i], railNames[i], Dock::Left);
    for (const auto dock : {Dock::Left, Dock::Right, Dock::Action})
    {
        const auto& commands = layout[dockKey(dock)];
        for (auto it = commands.beginArray(); it != commands.endArray(); ++it)
        {
            const auto id = it->asString();
            add(id, toolTitle(id), dock);
        }
    }
    add("all_tools", "All tools", Dock::Action);
    return buttons;
}

void RPTopBar::resizeButton(const std::string& id, int size)
{
    if (id.empty()) return;
    LLSD next = toolLayout();
    if (size) next["button_sizes"][id] = llclamp(size, 24, 64);
    else if (next["button_sizes"].has(id)) next["button_sizes"].erase(id);
    commitToolLayout(next);
}

int RPTopBar::visibleTools(ToolDock dock)
{
    return deck ? deck->visibleTools(dock) : 0;
}

bool RPTopBar::previewToolDrop(int screenX, int screenY)
{
    return deck && deck->previewToolDrop(screenX, screenY);
}

void RPTopBar::clearToolDrop()
{
    if (deck) deck->clearToolDrop();
}

bool RPTopBar::dropTool(const std::string& name, int screenX, int screenY)
{
    return deck && deck->dropTool(name, screenX, screenY);
}

bool AeloToolStrip::active() { return deck && deck->stripActive(); }
unsigned AeloToolStrip::revision() { return deck ? deck->stripRevision() : 0; }
bool AeloToolStrip::place(const std::string& name, int rank) { return deck && deck->stripActive() && deck->stripPut(name, rank); }
bool AeloToolStrip::remove(const std::string& name) { return deck && deck->stripActive() && deck->stripTake(name); }
void AeloToolStrip::carry(const std::string& name) { if (deck) deck->carryTool(name); }
LLSD AeloToolStrip::tools()
{
    LLSD out = LLSD::emptyArray();
    if (deck && deck->stripActive())
        for (const auto& name : deck->stripTools()) out.append(name);
    return out;
}

bool RPTopBar::enabled()
{
    static LLCachedControl<bool> enabled(gSavedSettings, "RPTopBarEnabled", false);
    return enabled;
}

bool RPTopBar::presented()
{
    return deck && deck->isInVisibleChain();
}

bool RPTopBar::riftActive()
{
    return deck && deck->rift() && AeloNativePremium::isRift(AurexaGlass::premiumStyle());
}

void RPTopBar::riftDeparture()
{
    if(riftActive())deck->rift()->depart();
}

bool RPTopBar::openSignatureHome()
{
    return presented() && deck->signatureHome();
}

bool RPTopBar::openTrace()
{
    if(!presented()||!deck->trace())return false;
    deck->trace()->city();
    return true;
}

bool RPTopBar::armTrace(const LLCoordGL& pos)
{
    return presented() && deck->trace() && deck->trace()->arm(pos);
}

bool RPTopBar::releaseTraceTap(const LLCoordGL& pos,bool worldRelease)
{
    return presented() && deck->trace() && deck->trace()->releaseTap(pos,worldRelease);
}

LLRect RPTopBar::sidekickAnchor()
{
    return presented() ? deck->sidekickAnchor() : LLRect();
}

bool RPTopBar::sidekickVisible() { return !sidekickAnchor().isEmpty(); }

bool RPTopBar::openSidekick() { return presented() && deck->openSidekick(); }

void RPTopBar::launchSidekickWindow(const std::string& name,const LLSD& key)
{
    if (sidekickVisible()) deck->launchSidekickWindow(name,key);
    else LLFloaterReg::showInstance(name,key,true);
}

bool RPTopBar::roleplayControlsInBar() { return sRoleplayInBar; }

LLView* RPTopBar::notificationAnchor()
{
    return presented() && !deck->signatureHUD() ? deck->notificationAnchor() : nullptr;
}

LLView* RPTopBar::anchor(const std::string& id)
{
    return presented() && (!deck->signatureHUD() || id=="bar:tools") ? deck->anchor(id) : nullptr;
}

LLView* RPTopBar::voiceAnchor()
{
    auto* anchor = presented() ? deck->voiceAnchor() : nullptr;
    return anchor && anchor->getVisible() ? anchor : nullptr;
}

int RPTopBar::actionHeight()
{
    return presented() ? deck->managedLayout().actions.top + 8 : 0;
}

bool RPTopBar::haloShowsNotice(const LLNotificationPtr& notification)
{
    return notification && notificationCenter() && presented() && haloLayout() && haloCard(notification);
}

int RPTopBar::noticeColumn()
{
    // Cards are 360 wide, 16 from the edge, plus a little breathing room.
    return presented() && haloLayout() ? 360 + 16 + 12 : 0;
}

LLRect RPTopBar::workspaceBounds(LLRect area)
{
    if(presented())area=deck->workspaceBounds(area);
    if(RPCreatorMode::active()){
        const auto inspector=RPCreatorMode::inspectorBounds();
        if(!inspector.isEmpty())area.mRight=llmin(area.mRight,inspector.mLeft-12);
        area.mLeft=llmax(area.mLeft,18);area.mBottom=llmax(area.mBottom,llmin(236,area.getHeight()/4));area.mTop-=72;
    }
    static LLCachedControl<bool> flowStatus(gSavedSettings,"RPFlowStatus",true);
    if(RPFlow::enabled()&&flowStatus()&&!gAgent.isDoNotDisturb()&&!AeloPhoto::cameraMode()&&!gAgentCamera.cameraMouselook())
        area.mBottom=llmax(area.mBottom,actionHeight()+94);
    return area;
}

LLRect RPTopBar::bottomLeftBounds()
{
    LLRect bounds;
    if (presented())
        deck->localRectToScreen(rect(deck->managedLayout().walk), &bounds);
    return bounds;
}

bool RPTopBar::notificationCenter()
{
    static LLCachedControl<bool> on(gSavedSettings, "RPOrbitNotificationCenter", true);
    return enabled() && on() && !RPCreatorMode::active() && !(deck && deck->signatureHUD());
}

bool RPTopBar::suppressNotificationPopups()
{
    if(RPCreatorMode::active())return gAgent.isDoNotDisturb()||gAgentCamera.cameraMouselook();
    return !presented() || gAgent.isDoNotDisturb() || AeloPhoto::cameraMode() ||
        gAgentCamera.cameraMouselook() || deck->snoozed() || deck->hasOpenDrawer();
}

void RPTopBar::noticeTyping(const LLUUID& session, const LLUUID& sender, bool typing)
{
    if (presented()) deck->noticeTyping(session,sender,typing);
}

LLRect RPTopBar::toastBounds()
{
    return presented() ? deck->nativeNoticeBounds() : LLRect();
}

LLRect RPTopBar::worldToastBounds()
{
    return presented() && deck->usesWorldLayout() ? deck->nativeNoticeBounds() : LLRect();
}

void RPTopBar::drawSpiritDoubles()
{
    if(auto* hud=dynamic_cast<Ghostlight::Hud*>(Ghostlight::sSpiritOwner.get()))hud->renderDoubles();
}

void RPTopBar::sampleChroma()
{
    // This is the finished world pass, before HUD attachments or UI.
    if (auto* hud = dynamic_cast<Mono::Hud*>(Mono::sampler.get())) hud->sample();
    if (auto* hud = dynamic_cast<Thorn::Hud*>(Thorn::sampler.get())) hud->sample();
    if(Chroma::requested)
    {
        Chroma::requested=false;
        if(auto* hud=dynamic_cast<Chroma::Hud*>(Chroma::picker.get()))hud->sampleWorld();
    }
    // A photo of what the lantern shows.
    if(auto* hud=dynamic_cast<Ghostlight::Hud*>(Ghostlight::shutter.get()))hud->expose();
}

F32 RPTopBar::spiritSight()
{
    const auto* hud=dynamic_cast<Ghostlight::Hud*>(Ghostlight::sSpiritOwner.get());
    return hud?hud->sightStrength():0.f;
}

int RPTopBar::nativeToastPreference(const std::string& name)
{
    return notificationCenter() ? noticePreference(noticeCategory(lowercase(name))) : 0;
}

bool RPTopBar::hasPictureNotice(const LLUUID& notification)
{
    return notificationCenter() && presented() && deck->hasPictureNotice(notification);
}

bool RPTopBar::isNoticeRead(const LLUUID& notification)
{
    return notificationCenter() && deck && deck->isNoticeRead(notification);
}

int RPTopBar::nativeToastLimit()
{
    static LLCachedControl<U32> max(gSavedSettings, "RPOrbitToastLimit", 3U);
    if (!presented() || deck->compactNotices()) return 0;
    return S32(llclamp(max(), 1U, 6U));
}

void RPTopBar::setToastOverflow(int count, int screenBottom)
{
    if (presented()) deck->setNoticeOverflow(count, screenBottom);
}

void RPTopBar::playPopupSound()
{
    static LLCachedControl<bool> sounds(gSavedSettings, "RPOrbitSounds", true);
    static F64 last = -2.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (!sounds || suppressNotificationPopups() || now - last < 1.25) return;
    last = now;
    // Notification pop-ups use the theme's premium message cue; with message
    // cues switched off they keep the soft pop-up click.
    if (!gSavedSettings.getBOOL("AurexaChatPackSounds") || !AurexaShop::playMessageCue())
        make_ui_sound("AurexaSoundPopup");
}

namespace
{
void syncNativeToasts()
{
    static bool wasManaged = false, wasSuppressed = false;
    static S32 lastLimit = -1;
    static U32 lastPictures = 0;
    static LLRect lastBounds;
    const bool managed = RPTopBar::notificationCenter();
    static bool wasWorld = false;
    const bool world = RPTopBar::presented() && deck->usesWorldLayout();
    if (!managed && !wasManaged && !world && !wasWorld) return;
    const auto bounds = RPTopBar::toastBounds();
    const bool suppressed = managed && RPTopBar::suppressNotificationPopups();
    const S32 limit = RPTopBar::nativeToastLimit();
    const U32 pictures = managed && RPTopBar::presented() ? deck->pictureNoticeRevision() : 0;
    if (world == wasWorld && managed == wasManaged && suppressed == wasSuppressed && limit == lastLimit && bounds == lastBounds && pictures == lastPictures)
        return;
    wasWorld = world;
    wasManaged = managed;
    wasSuppressed = suppressed;
    lastLimit = limit;
    lastPictures = pictures;
    lastBounds = bounds;
    using namespace LLNotificationsUI;
    if (auto* channel = LLChannelManager::getInstance()->findChannelByID(NOTIFICATION_CHANNEL_UUID))
        channel->redrawToasts();
    if (!managed) RPTopBar::setToastOverflow(0, 0);
}
}

const char* RPTopBar::inventoryFloater()
{
    return "aelo_inventory_flow";
}

void RPTopBar::update(LLView* root,LLView* status,LLView* mini,LLView* chiclets,bool ui_visible)
{
    if(!root||!status||!mini||!chiclets||!gStatusBar||!gMenuBarView)return;
    const bool orbit = enabled();
    const bool visible=ui_visible && LLStartUp::getStartupState()==STATE_STARTED && gAgent.getRegion()
        && !gAgentCamera.cameraMouselook() && !AeloPhoto::cameraMode() && !RPCreatorMode::active();
    if (gToolBarView) gToolBarView->setOrbitLayout(orbit);
    if (LLChicletBar::instanceExists()) LLChicletBar::getInstance()->setOrbitLayout(orbit);
    if(!orbit)
    {
        if(deck && (deck->getVisible() || deck->signatureHUD()))
        {
            deck->suspend();
        }
        if(hidingClassic)
        {
            hidingClassic=false;
            returnChiclets();
            status->setVisible(ui_visible);
            mini->setVisible(originalMini&&ui_visible);
            chiclets->setVisible(originalChiclets&&ui_visible);
            if (LLChicletBar::instanceExists())
                dockNotificationWindow(LLChicletBar::getInstance()->findChildView("notification_well_panel"));
            if (auto* walk = walkHandle.get()) walk->setOrigin(classicWalk.mLeft, classicWalk.mBottom);
            walkHandle = LLHandle<LLFloater>();
            for (auto& anchor : chatAnchors) anchor.placed = false;
        }
        syncNativeToasts();
        return;
    }
    if(!hidingClassic)
    {
        originalMini=mini->getVisible();
        originalChiclets=chiclets->getVisible();
        hidingClassic=true;
    }
    status->setVisible(false);
    mini->setVisible(false);
    chiclets->setVisible(false);
    if(!visible)
    {
        if(deck&&deck->getVisible())
        {
            deck->suspend(LLStartUp::getStartupState()==STATE_STARTED);
        }
        if(auto* hud=dynamic_cast<Ghostlight::Hud*>(Ghostlight::sSpiritOwner.get()))
            hud->guardHiddenSession();
        // A photo can keep its lighting with the HUD hidden. Check ownership
        // even in mouselook so a teleport or theme change still ends the mix.
        if (deck && deck->frequencyActive())
        {
            if(AeloHudPack::active() || AurexaGlass::premiumStyle()!="frequency" ||
               LLStartUp::getStartupState()!=STATE_STARTED)deck->sleepWorld();
            else
            {
                AeloFrequencyScene::update();
                AeloFrequencyBeat::update();
            }
        }
        // The hour you turned the watch to stays in the sky for a photo, too.
        if (deck && deck->meridianActive())
        {
            if(AeloHudPack::active() || AurexaGlass::premiumStyle()!="meridian" ||
               LLStartUp::getStartupState()!=STATE_STARTED)deck->sleepWorld();
            else AeloMeridianSky::update();
        }
        syncNativeToasts();
        return;
    }
    if(!deck)
    {
        LLPanel::Params p;
        p.name("Orbit");
        auto* main=root->findChildView("main_view");
        if(!main)main=root;
        p.rect(main->getLocalRect());
        p.mouse_opaque(false);
        deck=new Orbit(p);
        main->addChildInBack(deck);
        LLFloater::desktopWorkspace = RPTopBar::workspaceBounds;
    }
    deck->setVisible(true);
    const LLCoordGL screen=gViewerWindow->getCurrentMouse();
    LLCoordGL local;
    deck->screenPointToLocal(screen.mX,screen.mY,&local.mX,&local.mY);
    deck->tick(local);
    syncNativeToasts();
    updateChatAnchors(*deck);
    if (LLChicletBar::instanceExists())
    {
        auto* bar = LLChicletBar::getInstance();
        if (bar->getParent() != deck)
        {
            chicletParent = chiclets->getHandle();
            deck->addChild(bar);
            bar->setFollowsNone();
        }
        const LLRect bounds = rect(deck->managedLayout().chiclets);
        if (bar->getRect() != bounds) bar->setShape(bounds);
        auto* anchor = notificationAnchor();
        if (currentNoticeAnchor.get() != anchor)
        {
            dockNotificationWindow(anchor);
            currentNoticeAnchor = anchor ? anchor->getHandle() : LLHandle<LLView>();
        }
    }
    if (auto* walk = LLFloaterReg::findInstance("moveview");
        walk && walk->isInVisibleChain() && walk->getParent() && !gFocusMgr.childHasMouseCapture(walk))
    {
        if (walkHandle.get() != walk)
        {
            walkHandle = walk->getHandle();
            classicWalk = walk->getRect();
        }
        LLRect bounds;
        walk->getParent()->screenRectToLocal(bottomLeftBounds(), &bounds);
        if (walk->getRect().mLeft != bounds.mLeft || walk->getRect().mBottom != bounds.mBottom)
            walk->setOrigin(bounds.mLeft, bounds.mBottom);
    }
#ifndef NDEBUG
    llassert(!status->isInVisibleChain() && !mini->isInVisibleChain() && !chiclets->isInVisibleChain());
    if (gToolBarView)
    {
        for (S32 slot = LLToolBarEnums::TOOLBAR_FIRST; slot <= LLToolBarEnums::TOOLBAR_LAST; ++slot)
        {
            const auto* toolbar = gToolBarView->getToolbar(LLToolBarEnums::EToolBarLocation(slot));
            llassert(!toolbar || (!toolbar->hasButtons() && !toolbar->isInVisibleChain()));
        }
    }
    if (LLChicletBar::instanceExists())
        llassert(!LLChicletBar::getInstance()->findChildView("notification_well"));
#endif
}

bool RPTopBar::keyDown(KEY key,MASK mask,bool repeated)
{
    if (RPCreatorMode::keyDown(key,mask,repeated)) return true;
    return deck&&deck->press(key,mask,repeated);
}
bool RPTopBar::keyUp(KEY key,MASK)
{
    return deck&&deck->release(key);
}
void RPTopBar::shutdown()
{
    LLFloater::desktopWorkspace = nullptr;
    if(deck){deck->sleepTrace();deck->sleepRift();deck->sleepWildCard();deck->sleepWorld();}
    AeloMono::releaseLustre();
    returnChiclets();
    delete deck;
    deck=nullptr;
    hidingClassic=false;
    walkHandle = LLHandle<LLFloater>();
}

