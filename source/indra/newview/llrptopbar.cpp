/** Orbit viewer HUD. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrptopbar.h"
#include "llaelolinktext.h"
#include "llfloateraelorenderpreview.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "llrptopbarpolicy.h"
#include "llrphudlayout.h"
#include "llrpcompassart.h"
#include "llrptoolcatalog.h"

#include "llaelophotostudio.h"
#include "llaeloflycam.h"
#include "llaelohudpack.h"
#include "llaelomotionrender.h"
#include "llaeloframepolicy.h"
#include "llaurexadock.h"
#include "llaurexaprofiledraw.h"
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
#include "llcommandmanager.h"
#include "llchicletbar.h"
#include "llchiclet.h"
#include "llcallingcard.h"
#include "llfavoritesbar.h"
#include "llfloaterreg.h"
#include "llfloaterimsession.h"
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
#include "llsettingssky.h"
#include "llframetimer.h"
#include "llimview.h"
#include "llinventorymodel.h"
#include "lllandmark.h"
#include "lllandmarklist.h"
#include "lllandmarkactions.h"
#include "lllineeditor.h"
#include "llmodaldialog.h"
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
#include "llaeloreferenceheader.h"
#include "llparcel.h"
#include "llpanelmaininventory.h"
#include "llrender2dutils.h"
#include "llstatusbar.h"
#include "llstartup.h"
#include "llsdutil.h"
#include "llteleporthistory.h"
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
#include "llviewerregion.h"
#include "llviewerstats.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "rpspaces/llrpspaces.h"
#include "rpflow/llrpflow.h"
#include "llworld.h"

#include <array>
#include <cmath>
#include <functional>
#include <set>
#include <sstream>
#include <string_view>
#include "llaelomotion.h"
#include "llaelonearbyribbon.h"
#include "llfloaterimnearbychat.h"
#include "llaelosearcheverything.h"
#include "llaelohaloicons.h"
#include "llaeloupdater.h"
#include "llaelochatheadspolicy.h"
#include "llscriptfloater.h"
#include "llnotifications.h"
#include "llworld.h"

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
bool illustratedDockKeys()
{
    return AeloReference::enabled() || AeloPixelBlush::active || AeloEditorial::active || AeloCrafted::enabled();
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
    if (illustrated && name == "aurexa_shop") return "Shop";
    if (illustrated && name == "aurexa_ao") return "AO";
    constexpr std::array<std::pair<std::string_view, const char*>, 16> captions{{
        {"all_tools", "All tools"}, {"snapshot", "Photo"}, {"snapshot_native", "Photo"},
        {"appearance", "Outfits"}, {"aurexa_environment", "Sky"}, {"chat", "Chats"},
        {"nearby_chat", "Nearby"}, {"aurexa_nearby", "Nearby"}, {"speak", "Speak"},
        {"voice_controls", "Voice"}, {"view", "Camera"}, {"aelo_flycam", "Flycam"},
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
constexpr std::array<std::string_view, RAIL_COUNT> railArtwork{
    "", "", "aurexa_home", "search", "people", "inventory", "map", ""};
const std::array<const char*, RAIL_COUNT> categories{
    "Me", "Avatar", "Communicate", "World", "Build", "Photo", "RP", "Settings"};
const std::array<const char*, 9> noticeNames{
    "IMs", "Groups", "Friend requests", "System", "Shop", "Watch Together", "Teleport offers",
    "Inventory offers", "Wallet receipts"};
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

F32 drawerProgress(const AeloAppearance::PopoverMotion& motion, F64 now, const AeloOriginMotion::Settings& recipe)
{
    if (!AeloOriginMotion::enabled()) return motion.sample(now);
    if (motion.duration <= 0.f) return motion.to;
    return AeloOriginMotion::progress(motion.from, motion.to, F32((now - motion.started) / motion.duration), recipe);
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
    if (has({"admin", "restriction"})) return Icon::Shield;
    if (has({"classic", "menu"})) return Icon::Menu;
    if (has({"space", "window"})) return Icon::Spaces;
    return Icon::Apps;
}

void print(const LLWString& text, S32 x, S32 y, const LLColor4& ink, S32 width = 240,
    F32 fontScale = 1.f, LLFontGL::HAlign alignment = LLFontGL::HCENTER, const LLFontGL* face = nullptr)
{
    const auto scale = LLUI::getScaleFactor();
    const F32 px = std::round(x * scale.mV[VX]) / scale.mV[VX];
    const F32 py = std::round(y * scale.mV[VY]) / scale.mV[VY];
    if((AeloEditorial::active||AeloCrafted::active==AeloCrafted::Theme::SampleRoom||(AeloReference::active&&AeloReference::active->serif))&&!face&&fontScale>1.f)
        face=LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD));
    const auto* font = LLFontGL::scaledWindowFont(face ? face : LLFontGL::getFontSansSerifSmall(), fontScale);
    const LLColor4 printInk=AeloReference::inHeader(F32(y))?AeloAppearance::readable(ink,AeloNativePremium::referenceInk(AeloReference::active->header),4.5f):AeloCrafted::enabled()&&AeloCrafted::inHeader(F32(y))?AeloAppearance::readable(ink,LLColor4(.94f,.89f,.81f,1.f),4.5f):ink;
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
struct IllustratedHeader
{
    const AeloReferenceHeader::Theme* theme = nullptr;
    S32 scalePercent = 100;
    std::array<LLRect, 3> cards;
    LLRect name, balance, location, search, compass, alerts, portrait;
    LLRect settings; // The cogwheel, seated at the end of the alerts reading well.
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

    void fit(const AeloReferenceHeader::Theme* design, S32 width, S32 top)
    {
        theme = design;
        if (!theme) return;
        const auto rect = [](AeloReferenceHeader::Rect r, S32 x, S32 y) {
            return r.width() > 0 && r.height() > 0 ? LLRect(x+r.left,y-r.top,x+r.right,y-r.bottom) : LLRect();
        };
        const auto group = AeloReferenceHeader::haloCards(*theme,width,top,F32(scalePercent)/100.f);
        for (size_t i=0; i<cards.size(); ++i)
        {
            auto& card = cards[i];
            card = rect(group[i],0,top);
            const auto wells = AeloReferenceHeader::layout(*theme, HeaderRole(i), card.getWidth(), card.getHeight());
            const auto well = [&](AeloReferenceHeader::Rect r) { return rect(r,card.mLeft,card.mTop); };
            if (i == 0) { name=well(wells.primary); balance=well(wells.secondary); portrait=well(wells.portrait); }
            else if (i == 1) { location=well(wells.primary); search=well(wells.search); compass=well(wells.compass); }
            else alerts=well(wells.primary);
        }
        // Each theme's alerts well also carries the settings cogwheel, drawn in
        // the theme's own ink like the search glyph in its search well. Pixel
        // Blush prints its own Settings key, so it keeps the whole well.
        settings=LLRect();
        if (!pixel() && alerts.getHeight()>=8)
        {
            const S32 size=llclamp(alerts.getHeight(),14,24);
            if (alerts.getWidth()>=size*3)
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
                const auto& c=AeloReferenceHeader::card(*theme,role);
                const auto& box=cards[size_t(role)];
                const auto fit=AeloReferenceHeader::axis(c,box.getWidth(),box.getHeight());
                const auto x=[&](int v){return box.mLeft+ll_round(fit.position(F32(v*2-c.source.left)*F32(c.atlas.width())/F32(c.source.width())));};
                const auto y=[&](int v){return box.mTop-ll_round(F32(v*2-c.source.top)*F32(box.getHeight())/F32(c.source.height()));};
                return LLRect(x(halfSize.left),y(halfSize.top),x(halfSize.right),y(halfSize.bottom));
            };
            constexpr std::array<AeloReferenceHeader::Rect,5> keys{{
                {609,57,641,83},{643,57,677,83},{679,57,713,83},{715,57,750,83},{752,57,787,83}}};
            for (size_t i=0;i<keys.size();++i) pixelKeys[i]=hit(map(HeaderRole::Alerts,keys[i]),cards[2]);
            compass=map(HeaderRole::Place,{355,68,537,89});
        }
    }

    void draw(const LLWString& user, const LLWString& money, const LLWString& region,
              const LLWString& notices, F32 heading,LLTexture* avatar) const
    {
        if(!theme)return;
        for (size_t i=0; i<cards.size(); ++i)
        {
            if (!AeloNativePremium::referenceHeader(cards[i],HeaderRole(i)))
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
        const LLColor4 ink=AeloNativePremium::referenceInk(theme->ink);
        const bool serif=AeloEditorial::active || AeloCrafted::active==AeloCrafted::Theme::SampleRoom ||
                         (AeloReference::active && AeloReference::active->serif);
        const auto text = [serif](const LLWString& value, const LLRect& box, const LLColor4& color, bool bold,bool hint=false) {
            if (box.getWidth()<8 || box.getHeight()<6) return;
            const auto* face=bold ? LLFontGL::getFontSansSerifBold() : LLFontGL::getFontSansSerifSmall();
            if (serif)
                face=LLFontGL::getFont(LLFontDescriptor("AurexaCafe",bold?"Medium":"Small",bold?LLFontGL::BOLD:LLFontGL::NORMAL));
            if (!face) face=LLFontGL::getFontSansSerifSmall();
            const F32 pixels=llclamp(F32(box.getHeight())*(hint?.50f:.80f),11.f,hint?21.f:29.f);
            const F32 line=F32(llmax(1,face->getLineHeight()));
            const F32 widthLimit=F32(box.getWidth())/F32(llmax(1,face->getWidth(value.c_str())));
            const F32 scale=llmax(11.f/line,llmin(widthLimit,pixels/line));
            const auto* font=LLFontGL::scaledWindowFont(face,scale);
            font->render(value,0,F32(box.mLeft),F32(box.getCenterY()),color,LLFontGL::LEFT,LLFontGL::VCENTER,
                         LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,box.getWidth(),nullptr,true);
        };
        text(user,name,ink,true);
        text(money,balance,ink,false);
        text(region,location,ink,true);
        const LLColor4 searchInk=AeloNativePremium::referenceInk(theme->searchInk);
        LLRect searchText=search;
        if (search.getWidth()>=20)
        {
            const S32 size=llclamp(search.getHeight()-2,10,17);
            AeloRPDraw::icon(AeloIcons::Icon::Search,centered(search.mLeft+size/2,search.getCenterY(),size,size),searchInk,1.5f);
            searchText.mLeft+=size+4;
        }
        static const LLWString fullHint=utf8str_to_wstring("Search places and tools");
        static const LLWString shortHint=utf8str_to_wstring("Search");
        text(searchText.getWidth()>=100?fullHint:shortHint,searchText,searchInk,false,true);
        text(notices,alerts,ink,true);
        if (!settings.isEmpty()) AeloRPDraw::icon(AeloIcons::Icon::Settings,settings,ink,1.5f);
        if (!portrait.isEmpty() && avatar && avatar->getWidth()>0 && avatar->getHeight()>0)
        {
            const auto uv=AurexaProfileDraw::cover(avatar->getWidth(),avatar->getHeight(),portrait.getWidth(),portrait.getHeight());
            const F32 radius=AeloPixelBlush::active?.5f*F32(llmin(portrait.getWidth(),portrait.getHeight())):
                AeloCrafted::active==AeloCrafted::Theme::NightService?3.f:1.f;
            const bool printFrame=AeloEditorial::active || AeloCrafted::active==AeloCrafted::Theme::SampleRoom;
            if (printFrame)
            {
                const F32 x=F32(portrait.getCenterX()),y=F32(portrait.getCenterY());
                gGL.pushMatrix();gGL.translatef(x,y,0.f);gGL.rotatef(7.5f,0.f,0.f,1.f);gGL.translatef(-x,-y,0.f);
            }
            AurexaProfileDraw::rounded(portrait,radius,LLColor4::white,LLColor4::white,avatar,uv);
            if (printFrame) gGL.popMatrix();
        }
        if (compass.getWidth()<8 || compass.getHeight()<8) return;
        if (pixel())
        {
            const LLLocalClipRect clip(compass);
            static const std::array<LLWString,8> marks{
                utf8str_to_wstring("N"),utf8str_to_wstring("NE"),utf8str_to_wstring("E"),utf8str_to_wstring("SE"),
                utf8str_to_wstring("S"),utf8str_to_wstring("SW"),utf8str_to_wstring("W"),utf8str_to_wstring("NW")};
            const F32 span=F32(compass.getWidth())*.25f;
            const F32 turns=heading/45.f;
            const S32 base=S32(std::floor(turns));
            const auto* font=LLFontGL::getFontSansSerifSmall();
            const S32 cy=compass.getCenterY();
            for (S32 step=base-2;step<=base+3;++step)
            {
                const F32 x=F32(compass.getCenterX())+(F32(step)-turns)*span;
                font->render(marks[size_t((step%8+8)%8)],0,x,F32(cy),ink,LLFontGL::HCENTER,LLFontGL::VCENTER,
                             LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,ll_round(span),nullptr,true);
            }
            gl_line_2d(compass.getCenterX(),compass.mTop,compass.getCenterX(),compass.mTop-3,ink);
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

void glyph(S32 mark, S32 x, S32 y, const LLColor4& ink, F32 zoom = 1.f)
{
    using Icon = AeloIcons::Icon;
    static constexpr std::array marks{Icon::Back, Icon::Forward, Icon::Home, Icon::Search, Icon::People, Icon::Folder, Icon::Map, Icon::Menu, Icon::Profile, Icon::Clock, Icon::Sky, Icon::Performance, Icon::Bell, Icon::Apps, Icon::Apps, Icon::Photo, Icon::Flycam, Icon::Build, Icon::Pose, Icon::Move, Icon::View, Icon::Sliders, Icon::Roleplay, Icon::Voice, Icon::Speaker, Icon::Muted};
    const auto icon = mark >= 0 && static_cast<std::size_t>(mark) < marks.size() ? marks[static_cast<std::size_t>(mark)] : Icon::Apps;
    const S32 size = llclamp(ll_round(24.f * zoom), 12, 32);
    const LLColor4 glyphInk=AeloReference::inHeader(F32(y))?AeloAppearance::readable(ink,AeloNativePremium::referenceInk(AeloReference::active->header),4.5f):AeloCrafted::enabled()&&AeloCrafted::inHeader(F32(y))?AeloAppearance::readable(ink,LLColor4(.94f,.89f,.81f,1.f),4.5f):ink;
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

class Orbit final : public LLPanel
{
public:
    explicit Orbit(const LLPanel::Params& params);
    ~Orbit() override { mNoticeChanges.disconnect(); }
    void tick(const LLCoordGL& mouse);
    void reshape(S32 width,S32 height,bool fromParent=true) override
    {
        LLPanel::reshape(width,height,fromParent);
        mLayoutDirty=true;
    }
    void suspend()
    {
        stopVoice();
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
    // A control by id, for the beginner tour's spotlight: "rail:<name>" (back,
    // forward, home, search, people, inventory, map, menu), "bar:<part>"
    // (profile, compass, favorite, search, tools, notifications) or
    // "tool:<command>" for a docked tool. Null when it is not on screen.
    LLView* anchor(const std::string& id) const
    {
        const auto shown = [](LLView* view) -> LLView* { return view && view->isInVisibleChain() ? view : nullptr; };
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
        if (id == "bar:search") return shown(mBarSearch);
        if (id == "bar:settings" || id == "bar:renderer") return shown(mSettingsKey);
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
        for(const auto* b:mRail)if(b&&b->getVisible())area.mLeft=llmax(area.mLeft,b->getRect().mRight+12);
        for(std::size_t side=0;side<2;++side)for(const auto* b:mDockButtons[side])if(b&&b->getVisible()){
            if(side==0)area.mLeft=llmax(area.mLeft,b->getRect().mRight+12);
            else area.mRight=llmin(area.mRight,b->getRect().mLeft-12);
        }
        for(const auto* b:mGauges)if(b&&b->getVisible())area.mRight=llmin(area.mRight,b->getRect().mLeft-12);
        area.mTop=llmin(area.mTop,mCompass.mBottom-12);area.mBottom=llmax(area.mBottom,mManaged.actions.top+12);
        return area;
    }
    int visibleTools(Dock dock) const
    {
        return dock == Dock::Overflow ? 0 : mDockVisible[S32(dock) - 1];
    }
    bool previewToolDrop(S32 screenX, S32 screenY);
    void clearToolDrop() { mDropDock = -1; }
    bool dropTool(const std::string& name, S32 screenX, S32 screenY);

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
    void place(LLButton* button, const LLRect& rect, bool visible);
    void layoutNoticeBubbles(F64 now, bool covered);
    void openContextNotice(S32 group);
    void openNotice(const LLUUID& id);
    void label(LLButton* button, const std::string& text);
    void show(Page next);
    void layout();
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
    std::string mDraggedTool;
    LLCoordGL mToolDragStart;
    bool mToolDragging = false;
    S32 mResizeDock = -1, mResizeStart = 0, mResizeSize = 0;
    bool mEditingTools = false;
    Caption mSizeCaption;
    unsigned mToolRevision = 0;
    LLButton* mOverflow = nullptr;
    LLButton* mBarSearch = nullptr;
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
    // Halo: the bar as three floating capsules (you, where you are, alerts),
    // the side rail as a pill, and Calm mode (Ctrl+Alt+C) that tucks it away.
    LLRect mHaloYou, mHaloWhere, mHaloAlerts, mHaloRail;
    IllustratedHeader mIllustratedHeader;
    std::string mHudTheme;
    bool mHaloCalm = false, mHaloPeek = false, mHaloSeen = true;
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
    std::array<LLUIImagePtr, RAIL_COUNT> mRailArtwork{};
    std::array<std::array<LLUIImagePtr, TOOL_SLOTS>, 3> mToolArtwork{}, mToolGlyphs{};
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
    Caption mRegionCaption, mParcelCaption, mAccessCaption, mFlagsCaption, mClockCaption,
        mBalanceCaption, mDeltaCaption, mPerfCaption, mBadgeCaption, mTitleCaption, mConfirmCaption,
        mProfileCaption;
    S32 mNoticeGroup = 0;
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
    if(AeloEditorial::active&&!stop&&(name=="snapshot"||name=="snapshot_native"))
        AeloEditorial::shutterAt=LLFrameTimer::getElapsedSeconds();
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
            button->setToolTip(command ? LLTrans::getString(command->tooltipRef()) : toolTitle(name));
            button->setEnabled(toolEnabled(name, button));
        }
    }
    mLayoutDirty = true;
}

void Orbit::refreshToolArtwork()
{
    const bool cuteCollection = AurexaGlass::cuteCollection();
    // The Pupcore and Cutecore sets draw these tools; any other tool keeps its
    // own icon (asking for a picture the theme does not have gave a blank key).
    static const std::set<std::string_view> cuteGlyphs{
        "360capture", "aboutland", "aelo_flycam", "aelo_now_playing", "appearance", "aurexa_ao", "aurexa_ao_settings",
        "aurexa_camera_motion", "aurexa_creator", "aurexa_dock", "aurexa_environment", "aurexa_graphics", "aurexa_help",
        "aurexa_home", "aurexa_login_background", "aurexa_nearby", "aurexa_overhead", "aurexa_packer", "aurexa_rlv",
        "aurexa_shop", "aurexa_sounds", "aurexa_sparkles", "aurexa_theme", "aurexa_tools", "avatar", "build", "chat",
        "compass", "destinations", "gestures", "gridstatus", "inventory", "map", "marketplace", "marketplacelistings",
        "minimap", "move", "myenvironments", "people", "performance", "picks", "places", "preferences", "profile",
        "reporter", "search", "snapshot", "speak", "view"};
    const auto image = [&](std::string_view name) -> LLUIImagePtr
    {
        if (cuteCollection && !name.empty())
            return cuteGlyphs.count(name) ? AurexaGlass::themedImage("Glyph_" + std::string(name)) : LLUIImagePtr{};
        return LLUIImagePtr{};
    };
    for (S32 i = 0; i < RAIL_COUNT; ++i) mRailArtwork[i] = image(railArtwork[i]);
    for (S32 dock = 0; dock < S32(mDockButtons.size()); ++dock)
        for (S32 i = 0; i < TOOL_SLOTS && i < S32(mDockNames[dock].size()); ++i)
        {
            const auto& name = mDockNames[dock][i];
            mToolArtwork[dock][i] = image(name);
            std::string icon;
            if (toolGlyph(name) < 0 && !mToolArtwork[dock][i])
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
    const bool launcher = mBar && query.empty() && !mToolSection;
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
        for (const auto& section : RPToolCatalog::sections)
        {
            if (section.group == RPToolCatalog::Group::Overflow && (mTools.empty() || !mTools.front().overflow)) continue;
            setRow(row++, section.title, [this, section = &section]
            {
                mToolSection = section;
                mMenuOffset = 0;
                rebuild();
                mInput->setFocus(true);
            });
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
        });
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
            headerHitControl(owner,"Friends and groups",[]{LLFloaterReg::showInstance("aelo_people");},false),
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
    mMessageNoticeConnection = LLIMModel::instance().addNewMsgCallback(
        [this](const LLSD& event){receiveMessageNotice(event);});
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
    mOverflow = control("All tools", [this]{show(mPage == Page::Tools ? Page::None : Page::Tools);});
    mBarSearch = control("Search", [this]
    {
        // Halo: one search over places, inventory, people, tools and settings.
        if (haloLayout()) { show(Page::None); LLFloaterAeloSearchEverything::show(); return; }
        show(mPage == Page::Search ? Page::None : Page::Search);
    });
    mBarSearch->setToolTip(std::string("Search commands, places and tools"));
    mBarSearch->setVisible(false);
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
                if (i >= S32(names.size()) || names[i] != "speak") return;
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
            if (!text.empty()) LLFloaterIMNearbyChat::sendChatFromViewer(text, CHAT_TYPE_NORMAL, true);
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
    show(Page::None);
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
    if (AeloOriginMotion::hasMinimizedWindow(mRail[index]))
    {
        const char* name = index == 3 ? "search" : index == 5 ? "inventory" : "world_map";
        if (auto* window = LLFloaterReg::findInstance(name); window && window->isMinimized())
        {
            show(Page::None);
            window->setMinimized(false);
            window->setVisibleAndFrontmost(true);
            return;
        }
    }
    // Halo: Inventory opens the flowing list straight away.
    if (index == 5 && haloLayout() && gSavedSettings.getBOOL("AeloInventoryFlow"))
    {
        show(Page::None);
        LLFloaterReg::toggleInstanceOrBringToFront("aelo_inventory_flow");
        return;
    }
    mRailPage=index;
    if(index==3&&haloLayout()){show(Page::None);LLFloaterAeloSearchEverything::show();return;}
    if(index==3)show(Page::Search);
    else if(index==7)show(gSavedSettings.getBOOL("RPOrbitClassicMenus")?Page::Classic:Page::Menu);
    else show(Page::Rail);
}

void Orbit::show(Page next)
{
    if (next == Page::Notifications && next != mPage) mHaloPanel.spring.snap(0.f);
    if (next != mPage && (drawerPage(mPage) || drawerPage(next)))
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
                if (next == Page::Search && !source) source = mRail[3];
                if (!source && (next == Page::Commands || next == Page::Menu || next == Page::Classic))
                    source = mMiniRail->getVisible() ? mMiniRail : mRail[7];
                if (source) mDrawerOrigin = {source->calcScreenRect(), source->getHandle(),
                    source == mPortrait ? AeloOriginMotion::Shape::Circle : AeloOriginMotion::Shape::Rectangle};
                else if (next == Page::Wheel)
                {
                    S32 x, y;
                    localPointToScreen(mWheelOrigin.mX, mWheelOrigin.mY, &x, &y);
                    mDrawerOrigin = {centered(x, y, 24, 24), {}, AeloOriginMotion::Shape::Circle};
                }
                else mDrawerOrigin = {};
            }
            if (!AeloAppearance::windowOrigin.isEmpty())
                screenRectToLocal(AeloAppearance::windowOrigin, &mDrawerAnchor);
            else if (!switching || next == Page::Search || next == Page::Commands)
            {
                if (portraitPage(next)) mDrawerAnchor = mPortrait->getRect();
                else if (next == Page::Search) mDrawerAnchor = mRail[3]->getRect();
                else if (next == Page::Commands || next == Page::Menu || next == Page::Classic)
                    mDrawerAnchor = (mMiniRail->getVisible() ? mMiniRail : mRail[7])->getRect();
                else mDrawerAnchor = LLRect();
            }
        }
        mDrawerSwitch = {};
        mDrawerSwitch.retarget(now, 1.f,
            animate && switching ? (reduced ? AeloAppearance::popoverReducedSeconds : .18f) : 0.f);
        if (!entering && next != Page::None)
            mDrawerMotion = {};
        else
        {
            const F32 seconds = origin ? (AeloOriginMotion::available() ? (entering ? recipe.open : recipe.close) : 0.f)
                : !animate ? 0.f : reduced ? AeloAppearance::popoverReducedSeconds
                : entering ? AeloAppearance::popoverOpenSeconds : AeloAppearance::popoverCloseSeconds;
            if (origin)
                mDrawerMotion = {now, drawerProgress(mDrawerMotion, now, recipe), entering ? 1.f : 0.f, seconds};
            else mDrawerMotion.retarget(now, entering ? 1.f : 0.f, seconds);
        }
    }
    if (mInput->hasFocus()) mInput->setFocus(false);
    if (next != mPage)
    {
        mSearch.clear();
        mMenuOffset = 0;
    }
    mPage = next;
    if (next != Page::Settings) mKeyCapture = false;
    if (next == Page::Wheel) mWheelAction = 0;
    mLastInput = LLFrameTimer::getElapsedSeconds();
    if (next == Page::Search || next == Page::Commands || next == Page::Classic || next == Page::Wheel)
    {
        mMenu.clear();
        for (const auto& shortcut : RPToolCatalog::tools)
            if (shortcut.menuAction && toolAvailable(shortcut.id))
                mMenu.push_back({shortcut.title, "Build / Upload", {}, &shortcut});
        if (gMenuBarView) collectMenu(gMenuBarView, {}, mMenu);
    }
    if (next == Page::Tools)
    {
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
    if (!AeloOriginMotion::available() || !drawerPage(mPage)) return true;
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
                    // Only a second entry while Inventory opens Wardrobe & Vault.
                    if (LLFloaterAurexaRPInventory::available()) floater("Classic Inventory", "aurexa_inventory");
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
            mTitle="Orbit";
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
            add("Orbit menu",[this]{show(Page::Menu);});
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
            mTitle="Search Orbit";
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
                    if(auto* inventory=LLFloaterReg::showInstance("inventory",LLSD(),true))
                        if(auto* content=inventory->findChild<LLPanelMainInventory>("panel_main_inventory"))
                            content->onFilterEdit(query);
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
            for (const auto& item : mNoticeItems[mNoticeGroup])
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
            if (mIllustratedHeader.theme || mOrbitThemeBar)
            {
                add(gSavedSettings.getBOOL("MuteAudio")?"Unmute audio":"Mute audio",
                    [this]{mAudioMute->onCommit();rebuild();});
                floater("Volume mixer","aelo_volume_mixer");
                add("Renderer settings",[this]{show(Page::None);AeloRenderer::openSettings();});
                add("Location and travel",[this]{show(Page::Location);});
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
                floater("Snapshot","snapshot");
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

void Orbit::layout()
{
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
    if (mHaloCalm && !mHaloPeek)
    {
        // Calm: everything tucks away; the small pill at the top, an edge of
        // the screen or Ctrl+Alt+C brings it back.
        for (auto* child : *getChildList()) child->setVisible(false);
        return;
    }
    const auto geometry=RPTopBarPolicy::layout(width,height,mIdle);
    const bool compact=geometry.compact, tiny=geometry.tiny;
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
    const S32 haloMenuGap = 10 + haloArtInset;
    const S32 inset = actionPixels(pack ? pack->inset : 8);
    const bool showCaptions = dockLabels() && !pack && !compact && (!haloLayout() || nativeArtwork);
    mCaptionBand = showCaptions ? actionPixels(nativeArtwork ? 15 : 13) : 0;
    const S32 gap = actionPixels(pack ? pack->gap : haloLayout() && !nativeArtwork ? 10 : RPHudLayout::actionGap);
    const S32 split = pack ? actionPixels(pack->split) : 0;
    auto actionWidths=actionSizes;
    S32 overflowWidth=overflowSize, leftEnd=0, rightEnd=0, frameHeight=0, keyLift=-1;
    RPHudLayout::ActionRow actions{};
    if (nativeArtwork)
    {
        const auto fitted=RPHudLayout::fitPremiumActions(width,actionSizes,actionCount,overflowSize,
            mCaptionBand,mActionScalePercent,dockAutoFit(),AeloDockBands::widestEnds());
        actionSizes=fitted.heights;
        actionWidths=fitted.widths;
        overflowSize=fitted.overflowHeight;
        overflowWidth=fitted.overflowWidth;
        actions=fitted.row;
        leftEnd=fitted.leftEnd;
        rightEnd=fitted.rightEnd;
        frameHeight=fitted.frameHeight;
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
    const S32 railSize = llmin(mDockSizes[0], compact ? 48 : 64);
    const S32 rightSize = llmin(mDockSizes[1], compact ? 48 : 64);
    const S32 nativeRailEnds=!pack&&AeloNativePremium::find(AurexaGlass::premiumStyle())?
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
    const auto* headerDesign = nativeArtwork && haloLayout() ? AeloReferenceHeader::find(AurexaGlass::premiumStyle()) : nullptr;
    const bool orbitInstruments=nativeArtwork && !haloLayout();
    const S32 minimumBarWidth=headerDesign || orbitInstruments?640:nativeArtwork?1200:1100;
    mBar = topBar() && !compact && !tiny && !mIdle && width >= minimumBarWidth && height >= (headerDesign || orbitInstruments ? 425 : 480);
    mOrbitThemeBar=mBar && orbitInstruments;
    mIllustratedHeader.fit(mBar ? headerDesign : nullptr,width,height);
    arrangePixelActions(mIllustratedHeader,mPixelActions);
    mDome->setAeloAppearanceRole(mIllustratedHeader.theme || mOrbitThemeBar?"hit":"compass");
    mGauges[4]->setToolTip(std::string(mIllustratedHeader.theme?"Compass · Open status, sound and renderer settings":"Status gauges"));
    // With the location in the bar, a standard compass only needs its heading.
    mSlimCompass = mBar && !nativeArtwork && !pack;
    constexpr S32 barHeight = 48, barKey = 36;
    const S32 barMargin=nativeArtwork?
        AeloPremiumLayout::headerGeometry(AurexaGlass::premiumStyle(),barHeight).margin:12;
    mBarRect = mBar ? LLRect(barMargin, height - barMargin, width - barMargin, height - barMargin - barHeight) : LLRect();
    if (mOrbitThemeBar)
    {
        mOrbitInstruments=RPTopBarPolicy::orbitHeader(width);
        const auto& h=mOrbitInstruments;
        mBarRect=LLRect(h.left,height-h.top,h.left+h.width,height-h.top-h.height);
    }
    if (mIllustratedHeader.theme)
    {
        mBarRect = mIllustratedHeader.cards.front();
        for (const auto& card : mIllustratedHeader.cards) mBarRect.unionWith(card);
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
            const S32 center = llmax(left, (widest + 1) / 2 + railPx(14));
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
        put(mAudioMute, 30, 30);
        put(mAudioMixer, 30, 30);
        put(mSettingsKey, 30, 30);
        put(mGauges[2], 56, barKey);
        const bool roleplay = AurexaRP::active() && !AurexaRP::creatorPaused();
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
        LLRect balanceHit=hdr.hit(hdr.balance,hdr.cards[0]);
        if(!balanceHit.isEmpty() && hdr.name.mLeft<balanceHit.mRight && balanceHit.mLeft<hdr.name.mRight &&
           hdr.name.getCenterY()>hdr.balance.getCenterY())
            balanceHit.mTop=llmin(balanceHit.mTop,(hdr.name.getCenterY()+hdr.balance.getCenterY())/2);
        LLRect locationHit=hdr.hit(hdr.location,hdr.cards[1]), compassHit=hdr.hit(hdr.compass,hdr.cards[1]);
        if(hdr.pixel()){
            const S32 split=(hdr.location.getCenterY()+hdr.compass.getCenterY())/2;
            locationHit.mBottom=llmax(locationHit.mBottom,split);
            compassHit.mTop=llmin(compassHit.mTop,split);
        }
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
        for (auto* control : {mGauges[1],mGauges[2],mAudioMute,mAudioMixer,
                              mRPPause,mRPLabel,mPlaceBack,mPlaceForward,mPlaceSearch,mFavoriteHere})
            place(control,LLRect(),false);
        // Pixel Blush draws its own Settings key into the artwork.
        place(mSettingsKey,settingsHit,!settingsHit.isEmpty());
        sRoleplayInBar=false;
        place(mParcelSale,centered(mCompass.getCenterX(),mHaloWhere.mBottom-16,124,24),mParcelSalePrice>=0);
        place(mRlvRelease,centered(mCompass.getCenterX(),mHaloWhere.mBottom-(mParcelSalePrice>=0?44:16),148,24),mRlvActive);
        mManaged.chiclets={mHaloAlerts.mLeft,mBarRect.mBottom-38,mHaloAlerts.mRight,mBarRect.mBottom-8};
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
        install(mAudioMute,h.mute); install(mAudioMixer,h.mixer); install(mSettingsKey,h.renderer);
        for (auto* control : {mPlaceBack,mPlaceForward,mPlaceSearch,mRPPause,mRPLabel}) place(control,LLRect(),false);
        sRoleplayInBar=false;
        mHaloYou=mHaloWhere=mHaloAlerts=LLRect();
        mManaged.chiclets={mBarRect.mRight-168,mBarRect.mBottom-36,mBarRect.mRight,mBarRect.mBottom-6};
        place(mParcelSale,centered(h.place.x+h.place.width/2,mBarRect.mBottom-16,124,24),mParcelSalePrice>=0);
        place(mRlvRelease,centered(h.place.x+h.place.width/2,mBarRect.mBottom-(mParcelSalePrice>=0?44:16),148,24),mRlvActive);
    }
    else if (mBar && haloLayout())
    {
        const S32 y = barY, h = 44, pad = 6;
        const auto row = [y](S32 x, S32 w, S32 hh) { return LLRect(x, y + hh / 2, x + w, y - hh / 2); };
        // One illustrated header wraps all three groups. Its measured reading
        // well supplies the bounds; ordinary Halo keeps its floating capsules.
        const S32 artCap=AeloPixelBlush::active?AeloPixelBlush::headerCap:AeloEditorial::active?AeloEditorial::headerCap:AeloReference::enabled()?AeloReference::headerCap:AeloCrafted::enabled()?AeloCrafted::headerCap(AeloCrafted::active):16;
        const S32 headerLeft = nativeArtwork ? mBarRect.mLeft + artCap : 16;
        const S32 headerRight = nativeArtwork ? mBarRect.mRight - artCap : width - 16;
        const bool roleplay = mRPLabel->getVisible();
        const auto header = RPTopBarPolicy::haloHeader(headerLeft, headerRight, llclamp(width / 6, 200, 300),
            mGauges[1]->getRect().getWidth(), roleplay, nativeArtwork, artCap);
        // You, on the left: portrait and balance.
        place(mPortrait, centered(header.youLeft + pad + barKey / 2, y, barKey, barKey), true);
        place(mGauges[0], row(mPortrait->getRect().mRight + 6, 108, barKey), true);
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
            x -= header.keySize + 8;
        };
        roundKey(mGauges[3], true);
        roundKey(mAudioMute, true);
        roundKey(mAudioMixer, header.mixer);
        roundKey(mSettingsKey, true);
        roundKey(mBarSearch, true);
        mHaloAlerts = row(header.alertsLeft, header.alertsWidth, h);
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
        mHaloMap = mBar && haloLayout() && minimap() && width >= 900 ? LLRect(width - 16 - 132, 18 + 132, width - 16, 18) : LLRect();
    }
    S32 gaugeLeft = width;
    for (const auto* gauge : mGauges)
        if (gauge->getVisible()) gaugeLeft = llmin(gaugeLeft, gauge->getRect().mLeft);
    mNoticeZone = RPHudLayout::notificationZone(width, height, mCompass.mRight, gaugeLeft);
    if (contextualNotices())
        mNoticeZone.top = llmax(mNoticeZone.bottom, mNoticeZone.top - 48);
    if (mBar)
    {
        // Notifications drop in under the bar on the right, clear of the rail.
        const S32 zoneRight = mOrbitThemeBar ? mBarRect.mRight : width - 12, zoneTop = mBarRect.mBottom - 8 - haloArtInset;
        mNoticeZone = {llmax(8, zoneRight - 364), llmin(zoneTop, llmax(8, height - 424)), zoneRight, zoneTop};
    }
    const auto& bar = mManaged.actions;
    const bool showTools = mPage == Page::None;
    const bool showActions = showTools && mManaged.actionSize >= 24;
    S32 actionX = bar.left;
    for (S32 i = 0; i < TOOL_SLOTS; ++i)
    {
        const S32 size = actionSizes[i];
        const bool visible = i < mDockVisible[2];
        if (visible && i == RPHudLayout::splitAfter) actionX += mActionSplit;
        const S32 y = bar.bottom + mCaptionBand + RPHudLayout::lift(i, mDockVisible[2] + 1, lift);
        const S32 hitBottom=nativeArtwork?y-mCaptionBand:y;
        place(mDockButtons[2][i], LLRect(actionX, y + size, actionX + actionWidths[i], hitBottom), showActions && visible);
        if (visible) actionX += actionWidths[i] + mManaged.actionGap;
    }
    place(mOverflow, LLRect(actionX, bar.bottom + mCaptionBand + overflowSize, actionX + overflowWidth,
        nativeArtwork?bar.bottom:bar.bottom+mCaptionBand), showActions);
    mToolTargets[2] = rect(bar);
    if(!mPremiumActionTray.isEmpty())mToolTargets[2].unionWith(mPremiumActionTray);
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
        const S32 floor = leftDock ? mManaged.walk.top + dockGap : llmax(bar.top, mManaged.chiclets.top) + 8;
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
    mResizeHandles[2] = centered((bar.left + bar.right) / 2, bar.top + actionPixels(9), actionPixels(32), 12);
    auto voiceBounds = centered(right, llclamp(height - (fold ? 266 : 464),
        llmin(80, height / 2), llmax(80, height - 24)), 32, 32);
    for (S32 dock = 0; dock < S32(mDockNames.size()); ++dock)
        for (S32 i = 0; i < mDockVisible[dock]; ++i)
            if (mDockNames[dock][i] == "speak") voiceBounds = mDockButtons[dock][i]->getRect();
    mVoiceAnchor->setShape(voiceBounds);
    const bool travel=mPage==Page::Travel||mPage==Page::Confirm||mPage==Page::EditSlot||mPage==Page::Favorites;
    const S32 slotGap=geometry.slotGap;
    for(S32 i=0;i<=SLOT_COUNT;++i)
    {
        const F32 position=(F32(i)-4.5f)/4.5f;
        const S32 x=width/2+ll_round((F32(i)-4.5f)*slotGap);
        const S32 y=77-ll_round(22.f*position*position);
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
    const S32 rowHeight=haloPop?38:llclamp((height-125-offset-(field?34:0))/llmax(1,active),17,32);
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
        if (haloLayout() && mBar && rightDrawer)
        {
            // Halo: the side panel drops from under the alerts capsule, a little wider.
            const S32 panelWidth = llmin(380, llmax(drawerWidth, width / 3));
            const S32 top = mHaloAlerts.isEmpty() ? y : mHaloAlerts.mBottom - haloMenuGap;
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
            top = llclamp(top, h + 8, height - 8);
            mDrawer = LLRect(left, top, left + w, top - h);
        }
    }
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
        const S32 launcherBottom = llmax(8, mManaged.actions.top + 20);
        const S32 launcherHeight = llmin(height - launcherBottom - 76, 400);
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
        mRegion=region->getName();
        mParcel=parcelMgr->getAgentParcelName();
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
    const bool hide=gSavedSettings.getBOOL("ObscureBalanceInStatusBar");
    if(gStatusBar)
    {
        const S32 value=gStatusBar->getBalance();
        if(mBalanceReady&&value!=mBalance)
        {
            mPriorBalance=mShownBalance;
            mBalanceDelta=hide?0:S64(value)-mBalance;
            mBalanceSince=now;
            mDeltaLabel=mBalanceDelta>0?"+L$"+std::to_string(mBalanceDelta):
                mBalanceDelta<0?"−L$"+std::to_string(-S64(mBalanceDelta)):std::string();
        }
        if(!mBalanceReady)mShownBalance=value;
        mBalance=value;
        mBalanceReady=true;
    }
    if(hide){mBalanceDelta=0;mDeltaLabel.clear();}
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
    mGauges[1]->setToolTip(mClock+" · Environment");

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
    if (mIllustratedHeader.theme || mOrbitThemeBar) alertTip+=" · Right-click for status and sound";
    mGauges[3]->setToolTip(alertTip);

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
    if (group == 8) { mNoticeGroup = group; show(Page::NoticeGroup); return; }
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
    taken[9] = extent(mRail);
    taken[10] = extent(mDockButtons[0]);
    taken[11] = extent(mDockButtons[1]);
    taken[12] = extent(std::array{mAudioMute,mAudioMixer,mSettingsKey});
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

void Orbit::tick(const LLCoordGL& mouse)
{
    LL_PROFILE_ZONE_NAMED("Orbit HUD update");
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
        mAccount=gAgentID;mBalanceReady=false;mRegionID.setNull();mImageID.setNull();mImage=nullptr;
        mPortraitLoader->setValue(gAgentID);
        mReadNotices.clear();
        mCurrentNotices.clear();
        mNoticesDirty = true;
        mContextAt.fill(0.);
        mContextHoldUntil.fill(0.);
        mContextDismissedAt.fill(0.);
        mNoticePictures = {};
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
    const bool rail = !mEditingTools && !railBounds.isEmpty() && railBounds.pointInRect(mouse.mX, mouse.mY);
    const bool dome=mCompass.pointInRect(mouse.mX,mouse.mY)||mDomeUntil>now||mPage==Page::Location;
    const bool edge=mouse.mX<64||mouse.mX>width-64||mouse.mY>height-45;
    const bool idle=gSavedSettings.getBOOL("RPOrbitIdle")&&now-mLastInput>4.&&!edge&&mPage==Page::None
        &&!gFocusMgr.childHasKeyboardFocus(this);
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
    const auto* capture = gFocusMgr.getMouseCapture();
    const auto* popup = gFocusMgr.getTopCtrl();
    S32 screenX = 0, screenY = 0;
    localPointToScreen(mouse.mX, mouse.mY, &screenX, &screenY);
    const auto coversPointer = [&](const LLView* view)
    {
        return view && view->isInVisibleChain() && view->calcScreenRect().pointInRect(screenX, screenY);
    };
    const bool covered = coversPointer(popup) || (gFloaterView &&
        std::any_of(gFloaterView->getChildList()->begin(), gFloaterView->getChildList()->end(),
            [&](const LLView* view) { return dynamic_cast<const LLFloater*>(view) && coversPointer(view); }));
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
    layout();
    layoutNoticeBubbles(now, covered);
    if (mHudDebug) mHudTickMs = (F64(LLTimer::getTotalSeconds()) - debugStart) * 1000.;
}

bool Orbit::press(KEY key, MASK mask, bool repeated)
{
    if(!getVisible()||LLModalDialog::activeCount()||gFocusMgr.getTopCtrl())return false;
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
    if (key == 'K' && mask == (MASK_CONTROL | MASK_ALT) && !AeloPhoto::cameraMode() &&
        !AeloFlycam::active() && !(gMenuBarView && gMenuBarView->hasAccelerator(key, mask)))
    {
        if (!repeated) show(mPage == Page::Tools ? Page::None : Page::Tools);
        return true;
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
    if(textFocus||AeloFlycam::active())return false;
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
    if(key!=mHeld)return false;
    mHeld=KEY_NONE;
    if(mPage==Page::Wheel)show(Page::None);
    return true;
}

bool Orbit::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if ((mIllustratedHeader.theme || mOrbitThemeBar) && mGauges[3]->getVisible() && mGauges[3]->getRect().pointInRect(x,y))
    {
        show(Page::Gauges);
        return true;
    }
    // Right-click the favourite star or the place name: copy where you are.
    for(auto* view:{static_cast<LLView*>(mFavoriteHere),static_cast<LLView*>(mDome)})
        if(view&&view->getVisible()&&view->getRect().pointInRect(x,y)){LLAeloGoTo::copyHere();return true;}
    if(mPage==Page::Travel)
        for(S32 i=0;i<llmin(SLOT_COUNT,S32(mFavorites.size()));++i)
            if(mTravel[i]->getRect().pointInRect(x,y)){mSlot=i;show(Page::EditSlot);return true;}
    return LLPanel::handleRightMouseDown(x,y,mask);
}

bool Orbit::handleMouseDown(S32 x,S32 y,MASK mask)
{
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
        LLFloaterReg::toggleInstanceOrBringToFront("mini_map");
        return true;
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
    return LLPanel::handleMouseDown(x,y,mask);
}

bool Orbit::handleMouseUp(S32 x,S32 y,MASK mask)
{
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
            if (!dropTool(name, sx, sy) && getLocalRect().pointInRect(x, y))
                RPTopBar::removeTool(name);
        }
        else runCommand(name);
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
    if (!mEditingTools || mPage != Page::None || mManaged.actionSize < 24) return -1;
    for (S32 dock = 0; dock < S32(mResizeHandles.size()); ++dock)
        if (mResizeHandles[dock].pointInRect(x, y)) return dock;
    return -1;
}

bool Orbit::previewToolDrop(S32 screenX, S32 screenY)
{
    clearToolDrop();
    if (!mEditingTools || mPage != Page::None || !isInVisibleChain() || mManaged.actionSize < 24) return false;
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
    if (!previewToolDrop(screenX, screenY)) return false;
    const S32 dock = mDropDock;
    S32 rank = mDropRank;
    clearToolDrop();
    if (rank >= 0)
        for (S32 i = 0; i < rank; ++i)
            if (mDockNames[dock][i] == name) { --rank; break; }
    return RPTopBar::placeTool(name, toolDocks[dock], rank);
}

bool Orbit::handleToolTip(S32 x, S32 y, MASK mask)
{
    const auto showTip = [&](LLButton* button) {
        if (!button->getVisible() || !button->getRect().pointInRect(x, y)) return false;
        if (gSavedSettings.getBOOL("BasicUITooltips"))
        {
            LLCoordGL at;
            localPointToScreen(llclamp(button->getRect().getCenterX() - 72, 8, llmax(8, getRect().getWidth() - 256)),
                mManaged.actions.top + 51, &at.mX, &at.mY);
            LLToolTipMgr::instance().show(LLToolTip::Params()
                .message(button->getToolTip()).pos(at).max_width(240)
                .sticky_rect(button->calcScreenRect()).delay_time(button->getTooltipTimeout()));
        }
        return true;
    };
    if (showTip(mOverflow)) return true;
    for (S32 i = 0; i < mDockVisible[2]; ++i)
        if (showTip(mDockButtons[2][i])) return true;
    return LLPanel::handleToolTip(x, y, mask);
}

bool Orbit::handleHover(S32 x, S32 y, MASK mask)
{
    if (mHaloCalm)
    {
        // Calm: touching the top or bottom edge brings the HUD back until the
        // pointer has stayed away from the edges for a moment.
        const S32 h = getRect().getHeight();
        const bool edge = y >= h - 8 || y <= 8;
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (edge && !mHaloPeek) { mHaloPeek = true; mLayoutDirty = true; }
        if (mHaloPeek)
        {
            if (edge || y >= h - 120 || y <= 140) mHaloPeekQuiet = now + 1.2;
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
            const bool valid = previewToolDrop(sx, sy);
            getWindow()->setCursor(valid ? UI_CURSOR_ARROW : UI_CURSOR_NO);
        }
        return true;
    }
    const S32 dock = mResizeDock >= 0 ? mResizeDock : resizeHandleAt(x, y);
    if (dock < 0) return LLPanel::handleHover(x, y, mask);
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
    const S32 dock = resizeHandleAt(x, y);
    if (dock < 0) return LLPanel::handleDoubleClick(x, y, mask);
    RPTopBar::resizeDock(toolDocks[dock], defaultDockSizes[dock]);
    return true;
}

void Orbit::onMouseCaptureLost()
{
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
    LLPanel::onMouseCaptureLost();
}

void Orbit::drawOrbitInstruments()
{
    using Icon=AeloIcons::Icon;
    const auto& h=mOrbitInstruments;
    const auto& p=AurexaThemePalette::current();
    const LLColor4 fill=AurexaProfileDraw::mix(p.surface,LLColor4(.047f,.082f,.133f,1.f),.76f);
    const LLColor4 ink=AeloAppearance::readable(p.text,fill,7.f);
    const LLColor4 muted=AurexaProfileDraw::mix(ink,fill,.27f);
    const LLColor4 accent=AeloAppearance::readable(p.accent,fill,3.f);
    const LLColor4 bezel=AurexaProfileDraw::mix(fill,accent,.59f);
    AurexaProfileDraw::rounded(mBarRect,13.f,bezel,bezel);
    LLRect body(mBarRect);body.stretch(-1);
    AurexaProfileDraw::rounded(body,12.f,AurexaProfileDraw::mix(fill,accent,.08f),fill);
    const S32 mid=mBarRect.getCenterY();
    const auto box=[&](RPTopBarPolicy::OrbitInstrument s,S32 tall=32){
        return LLRect(s.x,mid+tall/2,s.x+s.width,mid-tall/2);
    };
    for (auto* c : {mDome,mFavoriteHere,mBarSearch,mGauges[0],mGauges[1],mGauges[2],mAudioMute,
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
    const auto style=AurexaGlass::premiumStyle();
    const auto& loaded=AeloNativePremium::artwork;
    const auto* original=AeloNativeOriginals::find(style);
    const bool splitHeading=original && original->compassAspect>0.f &&
        F32(h.compass.width)/original->compassAspect<17.f;
    if (splitHeading) instrument.translate(0,6);
    const bool hasDial=AeloReference::active && loaded.id==style && loaded.originals[0].texture &&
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
        if (!AeloNativePremium::orbitDialArt(motif))
            arc(F32(cx),F32(mid),10.f,10.f,0.f,F_TWO_PI,bezel,32);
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
    mBarBalance.set(gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?"L$ ••••":mBalanceLabel);
    print(mBarBalance.wide,h.wallet.x+h.wallet.width/2,mid,ink,h.wallet.width-3,.94f,LLFontGL::HCENTER,LLFontGL::getFontSansSerifBold());
    if (h.clock.width) print(mClockCaption.wide,h.clock.x+h.clock.width/2,mid,muted,h.clock.width,.90f);
    if (h.performance.width) print(mPerfCaption.wide,h.performance.x+h.performance.width/2,mid,muted,h.performance.width,.90f);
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
    LL_PROFILE_ZONE_NAMED("Orbit HUD draw");
    const bool paintedHeader=mBar && !mOrbitThemeBar;
    AeloCrafted::headerBottom=paintedHeader?mBarRect.mBottom:0;AeloCrafted::headerTop=paintedHeader?mBarRect.mTop:0;
    AeloReference::headerBottom=paintedHeader?mBarRect.mBottom:0;AeloReference::headerTop=paintedHeader?mBarRect.mTop:0;
    const F64 debugStart = mHudDebug ? F64(LLTimer::getTotalSeconds()) : 0.;
    const auto& theme=AurexaThemePalette::current();
    const auto* pack = AeloHudPack::active();
    using PackArt = AeloHudPack::Art;
    const auto& ink=pack ? pack->text : theme.text;
    const auto mutedInk = pack ? AeloAppearance::readable(AurexaProfileDraw::mix(pack->text, pack->surface, .23f),
        pack->raised, 4.5f) : theme.muted;
    const auto& accent=pack ? pack->accent : theme.accent;
    const LLColor4 edge=pack ? pack->edge : AurexaProfileDraw::mix(theme.frame,accent,.64f);
    const F32 lighting = .30f * mNightSurface;
    const LLColor4 paper = pack ? pack->surface : AurexaProfileDraw::mix(theme.surface, theme.frame, lighting);
    const LLColor4 raised=pack ? pack->raised : AurexaProfileDraw::mix(paper,ink,.095f);
    const bool modern = !pack && AeloAppearance::enabled();
    const bool outlineDock = !pack && AurexaGlass::outlineDock();
    const auto premiumStyle=AurexaGlass::premiumStyle();
    const bool nativeTheme=!pack&&AeloNativePremium::find(premiumStyle)!=nullptr;
    const bool premiumKeys=nativeTheme && illustratedDockKeys();
    AeloMotion::step(mCalmPill);
    if (mHaloCalm && !mHaloPeek)
    {
        // Calm mode: only a quiet pill with where you are.
        mCalmPill.show(true);
        const F32 a = mCalmPill.alpha();
        const S32 w = getRect().getWidth(), h = getRect().getHeight();
        const LLRect pill = centered(w / 2, h - 28 + ll_round(mCalmPill.lift(6.f)), llmin(320, w - 40), 32);
        AurexaProfileDraw::rounded(pill, 16.f, paper % (.66f * a), paper % (.66f * a));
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
    const bool reduced = AeloHudPack::reduceDockMotion();
    const F64 now=LLFrameTimer::getElapsedSeconds();
    static LLCachedControl<bool> premiumMotion(gSavedSettings, "AurexaPremiumMotion", true);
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
    const auto haloPanel = [&](const LLRect& box, F32 alpha, F32 radius)
    {
        // The window frame fits inside the card, including while a pop-over is
        // captured for its opening animation. Inner rows remain quiet surfaces.
        if (nativeTheme && AurexaGlass::nativeSurface(AeloNativePremium::Surface::Chat, box, alpha, 0.f, !mLightEffects)) return;
        AurexaProfileDraw::rounded(box, radius, ink % (.10f * alpha), ink % (.10f * alpha));
        LLRect face(box);
        face.stretch(-1);
        AurexaProfileDraw::rounded(face, radius - 1.f, paper % (.97f * alpha), paper % (.97f * alpha));
    };
    const auto paintDisc = [&](LLButton* control, const LLColor4& color, F32 sweep = 1.f,
        bool gauge = false) {
        if (!control->getVisible()) return;
        const bool pressed = control->hasMouseCapture();
        const F32 feedback = llmax(hovered(control) ? 1.f : 0.f, control->aurexaReleaseGlow());
        if (pack)
        {
            packButton(control, control->getRect(), feedback, gauge);
            return;
        }
        if (haloPaint)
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
    const auto ringGlyph=[&](LLButton* control,S32 mark,const LLColor4& color){
        if(control->getVisible())glyph(mark,control->getRect().getCenterX(),control->getRect().getCenterY(),color,
            llclamp(control->getRect().getHeight()/42.f,.65f,1.55f));
    };
    if (mIllustratedHeader.theme)
    {
        mBarBalance.set(gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?"L$ ••••":mBalanceLabel);
        mIllustratedHeader.draw(mBarName.wide,mBarBalance.wide,mRegionCaption.wide,mBarAlerts.wide,mHeading,mImage.get());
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
    else if (mBar)
    {
        const S32 middle = mBarRect.getCenterY();
        const bool halo = haloLayout();
        // Premium themes have an authored header, separate from dock artwork.
        // The native painter repeats only its quiet center, preserving end caps.
        if (halo && nativeTheme)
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
        else if (halo)
        {
            // Ordinary themes keep Halo's floating capsules in their own palette.
            const LLRect searchRound = mBarSearch->getVisible() ? mBarSearch->getRect() : LLRect();
            const LLRect bellRound = mGauges[3]->getVisible() ? mGauges[3]->getRect() : LLRect();
            const LLRect muteRound = mAudioMute->getVisible() ? mAudioMute->getRect() : LLRect();
            const LLRect mixerRound = mAudioMixer->getVisible() ? mAudioMixer->getRect() : LLRect();
            const LLRect rendererRound = mSettingsKey->getVisible() ? mSettingsKey->getRect() : LLRect();
            const std::array<const LLRect*, 8> capsules{&mHaloYou, &mHaloWhere, &searchRound, &bellRound, &muteRound, &mixerRound, &rendererRound, &mHaloRail};
            for (const LLRect* shape : capsules)
            {
                const LLRect& capsule = *shape;
                if (capsule.isEmpty()) continue;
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
        else if (AurexaGlass::outlineDock() || AurexaGlass::presentation() == "glass" ||
            AurexaGlass::presentation().rfind("aelo_", 0) == 0)
        {
            // The redesign's bar: one calm rounded strip in the theme's own
            // colours. The outline themes' dock backdrop is the legacy
            // full-width bottom bar and fills everything below its top edge,
            // so it must never be used for this strip.
            const LLColor4 rim = ink % .12f, fill = paper % .92f;
            AurexaProfileDraw::rounded(mBarRect, 14.f, rim, rim);
            LLRect face(mBarRect);
            face.stretch(-1);
            AurexaProfileDraw::rounded(face, 13.f, fill, fill);
        }
        else
        {
            LLRect controls(mBarRect);
            controls.stretch(-6);
            // Clip to the bar so no theme's backdrop can spill over the world.
            AurexaGlass::dockBackdrop(controls, mBarRect, 1.f, true, 1, nullptr, !mLightEffects);
        }
        // Location on the left: heading, region, then parcel.
        {
            static const std::array<LLWString, 8> headings{utf8str_to_wstring("N"), utf8str_to_wstring("NE"),
                utf8str_to_wstring("E"), utf8str_to_wstring("SE"), utf8str_to_wstring("S"), utf8str_to_wstring("SW"),
                utf8str_to_wstring("W"), utf8str_to_wstring("NW")};
            const F32 degrees = std::fmod(std::fmod(mHeading, 360.f) + 360.f, 360.f);
            const S32 placeLeft = halo ? mCompass.mLeft - 6 : mBarRect.mLeft;
            const auto mark = centered(placeLeft + 26, middle, 28, 28);
            const LLColor4 ring = AurexaProfileDraw::mix(edge, accent, mDomeHover > 0.f ? .8f : .35f);
            AurexaProfileDraw::ellipse(mark, ring);
            AurexaProfileDraw::ellipse(centered(mark.getCenterX(), middle, 26, 26), paper);
            print(headings[size_t(ll_round(degrees / 45.f)) % 8], mark.getCenterX(), middle, accent, 26, .82f,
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
            print(roleplay ? mRPPlace.wide : mRegionCaption.wide, textLeft, middle + 8, ink, textWidth, 1.08f,
                LLFontGL::LEFT, LLFontGL::getFontSansSerifBold());
            print(roleplay ? mRPRoom.wide : halo ? mHaloParcelCaption.wide : mParcelCaption.wide, textLeft, middle - 9,
                mutedInk, textWidth, 1.f, LLFontGL::LEFT);
        }
        if (mBarSearch->getVisible() && halo)
        {
            const auto box = mBarSearch->getRect();
            if (hovered(mBarSearch)) AurexaProfileDraw::ellipse(box, ink % .08f);
            AeloRPDraw::icon(AeloHaloIcons::forTool("search"), centered(box.getCenterX(), box.getCenterY(), 20, 20), ink, 2.f);
        }
        else if (mBarSearch->getVisible())
        {
            const auto box = mBarSearch->getRect();
            const bool active = mPage == Page::Search || hovered(mBarSearch) || mBarSearch->hasFocus();
            const LLColor4 rim = AurexaProfileDraw::mix(edge, accent, active ? .8f : 0.f) % (active ? .9f : .45f);
            AurexaProfileDraw::rounded(box, 9.f, rim, rim);
            LLRect well(box);
            well.stretch(-1);
            const LLColor4 fill = AeloReference::active?AeloNativePremium::referenceInk(AeloReference::active->header):AeloCrafted::enabled()?LLColor4(.94f,.89f,.81f,1.f):AurexaProfileDraw::mix(paper, ink, .07f);
            AurexaProfileDraw::rounded(well, 8.f, fill, fill);
            glyph(3, box.mLeft + 16, box.getCenterY(), mutedInk, .62f);
            static const LLWString hint = utf8str_to_wstring("Search commands, places and tools");
            print(hint, box.mLeft + 30, box.getCenterY(), mutedInk, box.getWidth() - 40, 1.f, LLFontGL::LEFT);
        }
    }
    if (!mIllustratedHeader.theme && !mOrbitThemeBar)
    {
        const LLRect portrait=mPortrait->getRect();
        const LLColor4 status=gAgent.isDoNotDisturb()?theme.fills[0]:gAgent.getAFK()?theme.fills[1]:
            mCreating?theme.fills[3]:theme.fills[2];
        paintDisc(mPortrait,edge);
        const S32 cx=portrait.getCenterX(), cy=portrait.getCenterY(), size=portrait.getWidth();
        const F32 pr=F32(size)*.5f-2.f;
        if(mImage&&mImage->hasGLTexture())
        {
            const S32 diameter=llmax(1, ll_round(size*.81f));
            const LLRect imageBox=centered(cx,cy,diameter,diameter);
            const auto uv=AurexaProfileDraw::cover(mImage->getWidth(),mImage->getHeight(),diameter,diameter);
            AurexaProfileDraw::rounded(imageBox,F32(diameter)*.5f,LLColor4::white,LLColor4::white,mImage.get(),uv);
        }
        else glyph(8,cx,cy,ink);
        arc(F32(cx),F32(cy),pr,pr,-.65f,.68f,status,16);
        const S32 gemSize=llmax(11,ll_round(size*.265625f));
        const LLRect gem=centered(portrait.mRight-gemSize/3,portrait.mBottom+gemSize*2/5,gemSize,gemSize);
        disc(gem,paper,status,mStyle);
        static const std::array<LLWString,4> statusMarks{
            utf8str_to_wstring("•"),utf8str_to_wstring("z"),utf8str_to_wstring("✦"),utf8str_to_wstring("−")};
        print(statusMarks[gAgent.isDoNotDisturb()?3:gAgent.getAFK()?1:mCreating?2:0],
            gem.getCenterX(),gem.getCenterY(),ink,gemSize,llclamp(gemSize/17.f,.75f,1.4f));
        if(mBadge)
            if(auto art=RPSocial::badgeImage(mBadge.mark))
                art->draw(centered(portrait.mRight-gemSize/3,portrait.mTop-gemSize/3,gemSize,gemSize),LLColor4::white);
    }

    // Group backplates follow the same bounds used by the visible controls.
    {
        const auto include = [](LLRect& bounds, const LLButton* button)
        {
            if (!button->getVisible()) return;
            if (bounds.isEmpty()) bounds = button->getRect();
            else bounds.unionWith(button->getRect());
        };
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
            if (!pack)
            {
                if (haloPaint && mockDock)
                {
                    // Halo: one rounded glass tray for the dock; the rail has its own pill.
                    if (!horizontal) return;
                    LLRect tray(bounds);
                    tray.stretch(pixels(8));
                    tray.intersectWith(clip);
                    if (tray.isEmpty()) return;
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
            if (mRail[i]->getVisible())
            {
                if (nav.isEmpty()) nav = mRailFaces[i];
                else nav.unionWith(mRailFaces[i]);
            }
        if (mBar && !nav.isEmpty())
        {
            if (!haloPaint) nav.mBottom -= railPx(18);
            nav.mLeft -= railPx(6);
            nav.mRight += railPx(6);
        }
        include(nav, mMiniRail);
        LLRect navClip(viewport);
        if (mBar) navClip.mTop = mBarRect.mBottom - 2;
        backdrop(nav, navClip, false, 1);
        for (S32 dock = 0; dock < S32(mDockButtons.size()); ++dock)
        {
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
            if (dock == 1)
            {
                for (const auto* gauge : mGauges)
                    if (gauge->getVisible()) clip.mTop = llmin(clip.mTop, gauge->getRect().mBottom - 3);
            }
            backdrop(bounds, clip, dock == 2, dock == 1 ? -1 : 1);
        }
    }
    const auto drawMinimizedMarker = [&](const LLView* button, const LLRect& box)
    {
        if (!AeloOriginMotion::hasMinimizedWindow(button)) return;
        const S32 x = box.getCenterX(), y = box.mBottom + 3;
        gl_rect_2d(LLRect(x - 3, y + 2, x + 3, y), accent);
    };
    if (haloLayout() && mPage == Page::None)
    {
        // Halo groups the dock: a thin line where talk, you, create and travel meet.
        const S32 count = llmin(mDockVisible[2], S32(mDockNames[2].size()));
        for (S32 i = 1; i < count; ++i)
        {
            const LLButton* a = mDockButtons[2][size_t(i - 1)];
            const LLButton* b = mDockButtons[2][size_t(i)];
            if (!a || !b || !a->getVisible() || !b->getVisible()) continue;
            if (haloGroup(mDockNames[2][size_t(i - 1)]) == haloGroup(mDockNames[2][size_t(i)])) continue;
            const S32 x = (a->getRect().mRight + b->getRect().mLeft) / 2, cy = b->getRect().getCenterY();
            const S32 halfHeight = RPHudLayout::scaledSize(14, mActionScalePercent);
            gl_rect_2d(LLRect(x, cy + halfHeight, x + 1, cy - halfHeight), ink % .18f);
        }
    }
    if (mBar && !haloPaint)
    {
        // Labels under the mockup rail's four keys.
        static const auto captions = []
        {
            std::array<LLWString, RAIL_COUNT> result{};
            for (S32 index = 0; index < RAIL_COUNT; ++index) result[index] = utf8str_to_wstring(railNames[index]);
            return result;
        }();
        for (S32 i = 0; i < RAIL_COUNT; ++i)
            if (mRail[i]->getVisible())
            {
                const auto& box = mRailFaces[i];
                print(captions[i], box.getCenterX(), box.mBottom - railPx(9), ink % .9f,
                      railPx(64), .82f * F32(mLeftRailScalePercent) / 100.f);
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
    for(S32 i=0;i<RAIL_COUNT&&haloPaint;++i)
    {
        const auto* button=mRail[i];
        if(!button->getVisible())continue;
        const auto& box=mRailFaces[i];
        const F32 hover=llmax(mRailHover[i],button->aurexaReleaseGlow());
        const bool pressed=gFocusMgr.getMouseCapture()==button;
        const auto railIcon = AeloHaloIcons::forTool(railSizeKeys[i]+4);
        const AeloReference::KeyScope referenceKey(railIcon);
        const bool mounted = nativeTheme && AeloReference::enabled() &&
            AeloNativePremium::referenceBlankKey(box, railIcon, button->getEnabled() ? 1.f : .5f,
                pressed ? .78f : 1.f - .12f * llclamp(hover, 0.f, 1.f));
        if (!mounted && !mockDock)
        {
            LLRect well(box);
            well.stretch(-4);
            if(premiumKeys)AurexaGlass::nativeSurface(pressed?AeloNativePremium::Surface::Pressed:
                button->hasFocus()?AeloNativePremium::Surface::Selected:AeloNativePremium::Surface::Button,
                box,button->getEnabled()?1.f:.5f,hover,!mLightEffects);
            else AurexaProfileDraw::rounded(well, 12.f, paper, paper);
        }
        if (!mounted && (hover > 0.f || pressed || button->hasFocus()))
            AurexaProfileDraw::ellipse(box, ink % (.09f * (pressed ? 1.f : llmax(hover, button->hasFocus() ? 1.f : 0.f))));
        else if (mounted && button->hasFocus())
            gl_rect_2d(centered(box.getCenterX(), box.mBottom+2, 6, 2), accent);
        const S32 size = llmax(12, ll_round(F32(box.getHeight()) * 20.f / 44.f));
        if(premiumKeys){
            const auto content=contentFor(box,railIcon,false);
            AeloIconDraw::draw(railIcon,inKey(box,content.icon),AeloNativePremium::referenceInk(content.glyphInk,button->getEnabled()?1.f:.5f),
                AeloAppearance::tokens.increaseContrast,button->getEnabled()&&!pressed&&!mEditingTools);
        }
        else AeloRPDraw::icon(railIcon, centered(box.getCenterX(), box.getCenterY(), size, size),
            AurexaProfileDraw::mix(mutedInk, ink, .4f + .6f * hover), 2.f);
        drawMinimizedMarker(button, box);
    }
    for(S32 i=0;i<RAIL_COUNT&&!haloPaint;++i)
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
        const bool mounted = nativeTheme && AeloReference::enabled() && labelWidth <= 4 &&
            AeloNativePremium::referenceBlankKey(circle, railIcon, button->getEnabled() ? 1.f : .5f,
                gFocusMgr.getMouseCapture() == button ? .78f : 1.f - .12f * llclamp(hover, 0.f, 1.f));
        if (mockDock)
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
            AurexaGlass::outlineDockButton(box, 1.f, button->hasFocus() || gFocusMgr.getMouseCapture() == button, hover);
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
        else AeloRPDraw::icon(railIcon,centered(circle.getCenterX(),circle.getCenterY(),iconSize,iconSize),ink);
        drawMinimizedMarker(button, circle);
        if (labelWidth > 4)
        {
            const F32 opacity = llclamp((mRailReveal - .18f) / .74f, 0.f, 1.f);
            const S32 labelX = circle.mRight + 1 - ll_round((1.f - mRailReveal) * railPx(9));
            const LLLocalClipRect clip(LLRect(circle.mRight, box.mTop, box.mRight - railPx(5), box.mBottom));
            static const auto names = []
            {
                std::array<LLWString, RAIL_COUNT> result{};
                for (S32 index = 0; index < RAIL_COUNT; ++index) result[index] = utf8str_to_wstring(railNames[index]);
                return result;
            }();
            const S32 hop=AeloPixelBlush::active&&AeloPixelBlush::animateContent?
                AeloPixelBlush::contentHop(now,static_cast<std::uint32_t>(railIcon),button->getEnabled()&&!(gFocusMgr.getMouseCapture()==button),2):0;
            print(names[i], labelX, box.getCenterY()+hop, ink % opacity, railPx(135),
                  F32(mLeftRailScalePercent) / 100.f, LLFontGL::LEFT);
        }
    }
    if (outlineDock && mMiniRail->getVisible())
    {
        AurexaGlass::outlineDockButton(mMiniRail->getRect(), 1.f, mMiniRail->hasFocus() || mMiniRail->hasMouseCapture(),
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

    // Only these commands are pictured on the original seven action keys.
    // Other tools may share their icon but have different names and actions.
    const auto picturedCommand = [](std::string_view name) {
        return name == "snapshot" || name == "snapshot_native" || name == "appearance" ||
            name == "aurexa_environment" || name == "chat" || name == "speak" ||
            name == "aurexa_theme" || name == "all_tools";
    };
    // The source illustrations use English captions. Other locales keep the
    // same picture with the live command label.
    const bool english = englishDockCaptions();
    const auto paintAction = [&](LLButton* button, F32 hover, std::string_view name,
        const LLUIImagePtr&, const LLUIImagePtr& fallback, F32 offset, S32 dock)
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
        const LLRect iconBox=premiumKeys ? inKey(box,content.icon) : centered(box.getCenterX(),box.getCenterY(),glyphSize,glyphSize);
        const LLColor4 glyphInk=AeloNativePremium::referenceInk(content.glyphInk);
        const auto drawSuppliedIcon=[&](const LLColor4& color){
            const F32 s=llmin(F32(iconBox.getWidth())/llmax(1,fallback->getWidth()),
                              F32(iconBox.getHeight())/llmax(1,fallback->getHeight()));
            fallback->draw(centered(iconBox.getCenterX(),iconBox.getCenterY(),
                llmax(1,ll_round(s*fallback->getWidth())),llmax(1,ll_round(s*fallback->getHeight()))),color%alpha);
        };
        bool illustrated = false;
        bool mounted = false;
        if (nativeTheme && AeloReference::enabled())
        {
            LLRect mount(button->getRect());
            const F32 light = button->hasMouseCapture() ? .78f : 1.f - .12f * llclamp(hover, 0.f, 1.f);
            if (picturedCommand(name) && (!captions || english) && AeloNativePremium::hasReferenceKey(icon))
            {
                const bool printed = captions && english;
                illustrated = AeloNativePremium::referenceAuthoredKey(
                    mount, icon, alpha, printed, light);
            }
            mounted = illustrated || AeloNativePremium::referenceBlankKey(mount, icon, alpha, light);
            if (mounted && (button->hasFocus() || button->getToggleState()))
            {
                const LLRect face=inKey(box,content.face);
                const S32 x=face.getCenterX(),y=face.mBottom+llmax(2,face.getHeight()/12);
                gl_rect_2d(LLRect(x-3,y+2,x+3,y),glyphInk%alpha);
            }
        }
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
            const bool on = button->getToggleState();
            const bool pressed = button->hasMouseCapture();
            const F32 lift = 0.f; // clean: keys do not jump; hover is a soft wash
            LLRect key(box);
            key.translate(0, ll_round(lift));
            if (!mounted && !mockDock)
            {
                // A quiet, opaque key well keeps line icons readable over the
                // illustrated tray without bringing back ornate button art.
                LLRect well(key);
                well.stretch(-4);
                AurexaProfileDraw::rounded(well, 12.f, paper % alpha, paper % alpha);
            }
            if (on && !mounted) AurexaProfileDraw::rounded(key, 14.f, accent % (.18f * alpha), accent % (.18f * alpha));
            if (!mounted && (hover > 0.f || pressed || button->hasFocus()))
            {
                const LLColor4 soft = ink % (.08f * llmax(hover, pressed || button->hasFocus() ? 1.f : 0.f) * alpha);
                AurexaProfileDraw::rounded(key, 14.f, soft, soft);
            }
            const auto keyIcon=AeloHaloIcons::forTool(name);
            if (!illustrated)
            {
                if (premiumKeys && icon==AeloIcons::Icon::None && fallback && fallback->getName()!="AurexaTransparent")
                    drawSuppliedIcon(glyphInk);
                else if(premiumKeys)
                    AeloIconDraw::draw(keyIcon,iconBox,glyphInk%alpha,
                        AeloAppearance::tokens.increaseContrast,button->getEnabled()&&!pressed&&!mEditingTools);
                else AeloRPDraw::icon(keyIcon,iconBox,ink%alpha);
            }
            if (on && !mounted) AurexaProfileDraw::ellipse(centered(key.getCenterX(), key.mBottom + 4, 5, 5), accent % alpha);
            drawMinimizedMarker(button, box);
            if ((name == "chat" || name == "aurexa_nearby" || name == "nearby_chat") && gIMMgr && gIMMgr->getNumberOfUnreadIM() > 0)
                AurexaProfileDraw::ellipse(centered(key.mRight - 8, key.mTop - 8, 9, 9), accent % alpha);
            // Its name, above the key, once the pointer rests on it.
            if (hover > .6f)
            {
                const std::string label=premiumKeys ? toolTitle(std::string(name)) : dockCaption(std::string(name));
                const S32 w = AeloRPDraw::textWidth(label, true) + 20;
                const LLRect tip(key.getCenterX() - w / 2, key.mTop + 42, key.getCenterX() + w / 2, key.mTop + 14);
                const F32 a = llclamp((hover - .6f) / .4f, 0.f, 1.f) * alpha;
                AurexaProfileDraw::rounded(tip, 8.f, ink % a, ink % a);
                AeloRPDraw::text(label, tip.getCenterX(), tip.getCenterY(), paper % a, true, w - 8, 1);
            }
            return illustrated && captions && english;
        }
        // Animate the art and glyph together. The button keeps its layout,
        // hit area, tooltip anchor and drag target throughout the hover.
        const bool lift = !reduced && !mEditingTools && hover > 0.f && !mockDock && !premiumKeys;
        const F32 centerX = F32(box.getCenterX()), centerY = F32(box.getCenterY());
        if (lift)
        {
            const F32 scale = 1.f + .12f * hover;
            gGL.pushMatrix();
            gGL.translatef(centerX, centerY + 2.f * hover, 0.f);
            gGL.scalef(scale, scale, 1.f);
            gGL.translatef(-centerX, -centerY, 0.f);
        }
        if (mockDock)
        {
            // Flat key: a soft wash on hover, an accent wash when active. The
            // wash covers the caption too, so key and label read as one.
            LLRect wash(box);
            if (mCaptionBand > 0 && box.mBottom <= mManaged.actions.bottom + mCaptionBand + 2) wash.mBottom -= mCaptionBand;
            wash.stretch(2);
            const bool on = button->getToggleState() || button->hasMouseCapture();
            if (name == "all_tools" || on)
            {
                const LLColor4 tint = accent % ((on ? .30f : .20f) * alpha);
                AurexaProfileDraw::rounded(wash, 12.f, tint, tint);
            }
            if (hover > 0.f || button->hasFocus())
            {
                const LLColor4 soft = ink % (.08f * llmax(hover, button->hasFocus() ? 1.f : 0.f) * alpha);
                AurexaProfileDraw::rounded(wash, 12.f, soft, soft);
            }
        }
        else if (pack) packDockButton(button, box, hover, offset);
        else if (!mounted && outlineDock)
            AurexaGlass::outlineDockButton(button->getRect(), alpha,
                button->getToggleState() || button->hasMouseCapture() || button->hasFocus(), hover);
        else if (!mounted && (nativeTheme || AurexaGlass::buttonStylesEnabled()))
            AurexaGlass::buttonChrome(button->getRect(), alpha, button->getToggleState(),
                button->hasMouseCapture(), button->hasFocus(), hover, false, !mLightEffects, lighting, true);
        else if (!mounted)
            AurexaGlass::orbitPanel(button->getRect(), alpha, 9.f,
                button->hasFocus() || button->getToggleState() || button->hasMouseCapture(), hover);
        const auto foreground = premiumKeys ? glyphInk : modern && button->getToggleState() ? AeloAppearance::tokens.onAccent : ink;
        if (!illustrated)
        {
            if(premiumKeys&&icon!=AeloIcons::Icon::None)AeloIconDraw::draw(icon,iconBox,foreground%alpha,
                AeloAppearance::tokens.increaseContrast,button->getEnabled()&&!button->hasMouseCapture()&&!mEditingTools);
            else if (icon != AeloIcons::Icon::None) AeloRPDraw::icon(icon, iconBox, foreground % alpha);
            else if (fallback && fallback->getName() != "AurexaTransparent")
            {
                if (premiumKeys) drawSuppliedIcon(foreground);
                else fallback->draw(iconBox,foreground%alpha);
            }
            else if(premiumKeys) AeloIconDraw::draw(AeloIcons::Icon::Apps,iconBox,foreground%alpha,AeloAppearance::tokens.increaseContrast,false);
            else AeloRPDraw::icon(AeloIcons::Icon::Apps, iconBox, foreground % alpha);
        }
        if (lift) gGL.popMatrix();
        drawMinimizedMarker(button, box);
        if (name == "chat" || name == "aurexa_nearby" || name == "nearby_chat")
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
    for (S32 dock = 0; dock < S32(mDockButtons.size()); ++dock)
        for (S32 i = 0; i < mDockVisible[dock]; ++i)
        {
            const bool printed = paintAction(mDockButtons[dock][i], mDockHover[dock][i], mDockNames[dock][i],
                mToolArtwork[dock][i], mToolGlyphs[dock][i], F32(i + dock * 3) * .075f, dock);
            if (dock == 2) printedCaptions[i] = printed;
        }
    const bool printedOverflow = paintAction(mOverflow, mOverflowHover, "all_tools", {}, {},
        F32(mDockVisible[2] + 6) * .075f, 2);
    if (mCaptionBand > 0)
    {
        // Pixel Blush captions share the icon's playful hop; their wells and hit boxes stay fixed.
        const auto caption = [&](const LLButton* button, Caption& text, const std::string& name)
        {
            if (!button->getVisible()) return;
            text.set(dockCaption(name));
            const auto& box = button->getRect();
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
            const S32 y=box.mBottom-mCaptionBand/2-1;
            if (nativeTheme && !AeloEditorial::active && !AeloCrafted::enabled() && !AeloReference::enabled())
            {
                // Never print straight onto illustrated material.
                const S32 width = llmin(box.getWidth() + 4,
                    ll_round(LLFontGL::getFontSansSerifSmall()->getWidthF32(text.wide.c_str()) * fontScale) + 10);
                const LLColor4 pill = paper % .92f;
                const S32 pillHeight = RPHudLayout::scaledSize(13, mActionScalePercent);
                AurexaProfileDraw::rounded(centered(box.getCenterX(), y, width, pillHeight), F32(pillHeight) * .46f, pill, pill);
            }
            print(text.wide,box.getCenterX(),y,ink % (button->getEnabled() ? .88f : .45f),
                  box.getWidth()+4,fontScale,LLFontGL::HCENTER,typeface);
        };
        for (S32 i = 0; i < mDockVisible[2]; ++i)
            if (!printedCaptions[i]) caption(mDockButtons[2][i], mActionCaptions[i], mDockNames[2][i]);
        if (!printedOverflow) caption(mOverflow, mOverflowCaption, "all_tools");
    }
    if (mEditingTools && mDropDock >= 0)
        AurexaProfileDraw::rounded(mDropMarker, 1.5f, accent, accent);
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
    const F32 domeX=F32(mCompass.getCenterX()), domeY=F32(mCompass.mTop);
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
    const bool customCompass = nativeCompass || pack || glasshouse || premiumScene != AeloPremiumScenes::Style::None;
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
    if (nativeCompass)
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
        if (nativeCompass) {} // The fitted native crest is already in its own slot.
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

    const bool hide=gSavedSettings.getBOOL("ObscureBalanceInStatusBar");
    const F32 gainAge=F32(now-mBalanceSince);
    const LLColor4 balanceEdge=!hide&&mBalanceDelta&&gainAge<1.8f?
        AurexaProfileDraw::mix(edge,mBalanceDelta>0?theme.fills[1]:theme.fills[0],1.f-gainAge/1.8f):edge;
    const F32 pulse=llclamp(1.f-F32(now-mNoticeSince)*2.f,0.f,1.f);
    if (mBar && !mIllustratedHeader.theme && !mOrbitThemeBar)
    {
        // Flat items in the bar: text and a glyph, with a soft highlight on hover.
        const auto item = [&](LLButton* control)
        {
            if (!control->getVisible()) return false;
            const F32 feedback = llmax(llmax(hovered(control) ? 1.f : 0.f, control->aurexaReleaseGlow()),
                control->hasFocus() ? 1.f : 0.f);
            if (feedback > 0.f)
            {
                const LLColor4 wash = ink % (.10f * feedback);
                AurexaProfileDraw::rounded(control->getRect(), 8.f, wash, wash);
            }
            return true;
        };
        if (item(mGauges[0]))
        {
            const auto box = mGauges[0]->getRect();
            mBarBalance.set(hide ? std::string("L$ \xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2") : mBalanceLabel);
            const LLColor4 tone = !hide && mBalanceDelta && gainAge < 1.8f ? balanceEdge : ink;
            print(mBarBalance.wide, box.getCenterX(), box.getCenterY(), tone, box.getWidth() - 8, 1.08f,
                LLFontGL::HCENTER, LLFontGL::getFontSansSerifBold());
        }
        if (item(mGauges[1]))
        {
            const auto box = mGauges[1]->getRect();
            const bool roleplay = mRPLabel->getVisible();
            if (roleplay)
            {
                // The mockup's divider between the Roleplay buttons and the day.
                gl_rect_2d(box.mLeft - 6, box.getCenterY() + 12, box.mLeft - 5, box.getCenterY() - 12, ink % .14f);
            }
            print(roleplay ? mRPClock.wide : mClockCaption.wide, box.getCenterX(), box.getCenterY(), mutedInk,
                box.getWidth() - 6);
        }
        // Roleplay's outlined buttons, as in the life-sim mockup.
        for (auto* control : {mRPLabel, mRPPause})
        {
            if (!control->getVisible()) continue;
            const auto box = control->getRect();
            const bool hover = hovered(control) || control->hasFocus();
            const LLColor4 rim = ink % (hover ? .30f : .18f);
            AurexaProfileDraw::rounded(box, 8.f, rim, rim);
            LLRect face(box);
            face.stretch(-1);
            const LLColor4 fill = AurexaProfileDraw::mix(paper, ink, hover ? .10f : 0.f);
            AurexaProfileDraw::rounded(face, 7.f, fill, fill);
            const bool paused = AurexaRP::savedData()["options"]["paused"].asBoolean();
            static const LLWString labelText = utf8str_to_wstring("Label objects");
            static const LLWString pauseText = utf8str_to_wstring("Pause needs");
            static const LLWString resumeText = utf8str_to_wstring("Resume needs");
            print(control == mRPLabel ? labelText : paused ? resumeText : pauseText, box.getCenterX(), box.getCenterY(),
                ink, box.getWidth() - 8);
        }
        if (item(mGauges[2]))
        {
            const auto box = mGauges[2]->getRect();
            const LLColor4 tone = mPerfLabel == "Poor" ? theme.fills[0] : mPerfLabel == "Busy" ? theme.fills[1] : mutedInk;
            print(mPerfCaption.wide, box.getCenterX(), box.getCenterY(), tone, box.getWidth() - 4);
        }
        if (item(mGauges[3]))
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
            if (!mNoticeBadge.empty() && !quiet)
            {
                const F32 breath = reduced ? .5f : .5f + .5f * F32(std::sin(now * 2.2));
                const LLColor4 glow = accent % (.10f + .08f * breath);
                AurexaProfileDraw::rounded(centered(box.getCenterX(), box.getCenterY(), 30, 30), 15.f, glow, glow);
            }
            const LLColor4 bell = quiet || reduced ? ink : AurexaProfileDraw::mix(ink, accent, pulse);
            glyph(12, box.getCenterX(), box.getCenterY(), bell, .82f);
            if (!mNoticeBadge.empty())
            {
                // The count pops once as it changes.
                const F32 pop = reduced ? 0.f : F32(std::sin(F_PI * llclamp(since / .35f, 0.f, 1.f)));
                const auto badge = centered(box.mRight - 9, box.mTop - 9, 22 + ll_round(6.f * pop), 14 + ll_round(4.f * pop));
                AurexaProfileDraw::rounded(badge, 7.f, accent, accent);
                print(mBadgeCaption.wide, badge.getCenterX(), badge.getCenterY(),
                    AeloAppearance::readable(paper, accent, 4.5f), 20, .82f);
            }
        }
    }
    else if (!mBar)
    {
    paintDisc(mGauges[0],balanceEdge,1.f,true);
    paintDisc(mGauges[1],accent,(F32(mHour)+F32(mMinute)/60.f)/24.f,true);
    paintDisc(mGauges[2],mPerfLabel=="Poor"?theme.fills[0]:mPerfLabel=="Busy"?theme.fills[1]:edge,1.f,true);
    paintDisc(mGauges[3],gAgent.isDoNotDisturb()||reduced?edge:AurexaProfileDraw::mix(edge,accent,pulse),1.f,true);
    paintDisc(mGauges[4],edge,1.f,true);
    }
    if (!mOrbitThemeBar)
    {
        const bool muted = gSavedSettings.getBOOL("MuteAudio");
        for (auto* audio : {mAudioMute, mAudioMixer, mSettingsKey})
        {
            // Painted headers draw the cogwheel inside their alerts well.
            if (audio == mSettingsKey && mIllustratedHeader.theme) continue;
            if (mBar)
            {
                const F32 feedback = llmax(hovered(audio) || audio->hasFocus() || audio->hasMouseCapture() ? 1.f : 0.f,
                    muted && audio == mAudioMute ? .8f : 0.f);
                if (audio->getVisible() && feedback > 0.f)
                {
                    const LLColor4 wash = ink % (.10f * feedback);
                    // Halo keys are round; the classic bar's are soft squares.
                    if (haloLayout()) AurexaProfileDraw::ellipse(audio->getRect(), wash);
                    else AurexaProfileDraw::rounded(audio->getRect(), 8.f, wash, wash);
                }
            }
            else if (pack && audio->getVisible()) packPlate(audio->getRect(), PackArt::Button, pack->button, 1.f,
                hovered(audio) ? 1.f : 0.f, (muted && audio == mAudioMute) || audio->hasFocus() || audio->hasMouseCapture());
            else if (!pack) AurexaGlass::buttonChrome(audio->getRect(), 1.f, muted && audio == mAudioMute,
                audio->hasMouseCapture(), audio->hasFocus(), hovered(audio) ? 1.f : 0.f, false, !mLightEffects, 0.f, true);
        }
        ringGlyph(mAudioMute, muted ? 25 : 24, ink);
        ringGlyph(mAudioMixer, 21, ink);
        if (mSettingsKey->getVisible() && !mIllustratedHeader.theme)
        {
            const auto box = mSettingsKey->getRect();
            const S32 size = ll_round(AeloIcons::size(F32(box.getHeight())));
            AeloRPDraw::icon(AeloIcons::Icon::Settings, centered(box.getCenterX(), box.getCenterY(), size, size), ink);
        }
        if (!mIllustratedHeader.theme && mNoticeBadge.empty()) ringGlyph(mGauges[4],12,ink);
    }
    if(!mBar&&mGauges[0]->getVisible())
    {
        const auto box=mGauges[0]->getRect();
        const F32 scale=box.getHeight()/65.f;
        const bool floating = !hide && !mDeltaLabel.empty() && gainAge < 1.5f;
        if (floating)
            print(mDeltaCaption.wide, box.getCenterX(),
                box.getCenterY() + ll_round((9.f + (reduced ? 0.f : gainAge * 3.f)) * scale),
                ink, box.getWidth() - 12, .8f * scale);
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

    if (mNoticeMore->getVisible())
        AurexaGlass::buttonChrome(mNoticeMore->getRect(), 1.f, false, mNoticeMore->hasMouseCapture(),
            mNoticeMore->hasFocus(), hovered(mNoticeMore) ? 1.f : 0.f);
    if (mPictureNoticeMore->getVisible())
        AurexaGlass::buttonChrome(mPictureNoticeMore->getRect(),1.f,false,mPictureNoticeMore->hasMouseCapture(),
            mPictureNoticeMore->hasFocus(),hovered(mPictureNoticeMore) ? 1.f : 0.f);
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
            const bool secondLine=detail || (!message && card.kind=="PaymentReceived");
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

    for(S32 i=0;i<=SLOT_COUNT;++i)
    {
        const auto color=i<SLOT_COUNT?
            (!mTravel[i]->getEnabled()?theme.frame:mSlotColors[i]>0?theme.fills[mSlotColors[i]-1]:edge):edge;
        paintDisc(mTravel[i],color);
    }
    static LLCachedControl<bool> drawerSpring(gSavedSettings, "AeloPortraitSpring", true);
    const bool origin = AeloOriginMotion::enabled();
    const bool animateDrawer = origin ? AeloOriginMotion::available() : bool(drawerSpring);
    const bool motionPaused = origin && !animateDrawer;
    if (motionPaused) mDrawerMotion.duration = 0.f;
    const auto recipe = AeloOriginMotion::configuredSettings(AeloAppearance::tokens.reduceMotion);
    const F32 progress = animateDrawer ? llclamp(drawerProgress(mDrawerMotion, now, recipe), 0.f, 1.f) : 1.f;
    const bool drawerTravel = origin ? recipe.style != AeloOriginMotion::Style::Fade :
        !reduced && !mLightEffects && !AeloAppearance::tokens.reduceMotion;
    const bool exitingDrawer = animateDrawer && mPage == Page::None && mDrawerMotion.to == 0.f && progress > 0.f;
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
            else if (haloPaint) haloPanel(mDrawerExitRect, opacity, 16.f);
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
            S32 y = panel.mTop - 58;
            for (const auto& n : notices)
            {
                // Its buttons (Teleport, Accept, Decline...), at most three.
                std::vector<std::pair<std::string, std::string>> buttons;
                if (const auto form = n->getForm())
                    for (S32 i = 0; i < form->getNumElements() && buttons.size() < 12; ++i)
                    {
                        const LLSD element = form->getElement(i);
                        if (element["type"].asString() == "button")
                            buttons.emplace_back(element["name"].asString(), element["text"].asString());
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
                AeloRPDraw::text(AeloChatHeads::previewLine(AeloFramePolicy::systemDisplay(AeloLinkText::readable(n->getMessage())), 160), card.mLeft + 14, card.mTop - 20, ink % a, true, card.getWidth() - 50);
                AeloRPDraw::text(kind + " \xC2\xB7 " + when, card.mLeft + 14, card.mTop - 40, mutedInk % a, false, card.getWidth() - 50);
                // Dismiss: hides the card here; the notice stays in its history.
                const LLRect close(card.mRight - 30, card.mTop - 8, card.mRight - 8, card.mTop - 30);
                AeloRPDraw::icon(AeloIcons::Icon::Close, close, mutedInk % a, 2.f);
                const LLUUID id = n->id();
                mHaloNoticeHits.push_back({close, [this, id] { mHaloDismissed.insert(id); }});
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
                    mHaloNoticeHits.push_back({key, [notice, button]
                    {
                        LLSD response = notice->getResponseTemplate();
                        response[button] = true;
                        notice->respond(response);
                    }});
                }
            }
            if (notices.empty())
                AeloRPDraw::text("You're all caught up.", panel.getCenterX(), (panel.mTop + panel.mBottom) / 2, mutedInk % a, false, panel.getWidth() - 40, 1);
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
            else if (haloPaint)
            {
                // Halo pop-over: calm glass or the active theme's fitted frame.
                haloPanel(panel, opacity, 16.f);
            }
            else AurexaProfileDraw::rounded(panel,radius,raised%opacity,paper%opacity);
            gl_line_2d(mDrawer.mLeft+14,mDrawer.mTop-34,mDrawer.mRight-14,mDrawer.mTop-34,(haloPaint?ink%.07f:edge)%opacity);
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
                if(!hide&&gainAge<1.8f)print(mDeltaCaption.wide,mDrawer.getCenterX(),mDrawer.mTop-65,ink);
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
        auto pose = AeloOriginMotion::pose(screenPanel, mDrawerOrigin.bounds(), progress, recipe.style);
        const F64 elapsed = now - mDrawerMotion.started;
        const F64 refresh = mDrawerMotion.started + .12 * std::floor(elapsed / .12);
        const F64 freshSince = exitingDrawer ? mDrawerMotion.started : llmax(refresh, AeloOriginMotion::lastInteraction);
        const auto* frame = AeloMotionRender::snapshot(*this, screenPanel, freshSince, [&] { paintDrawer(1.f); });
        if (frame) AeloMotionRender::composite(*frame, pose, F32(elapsed), exitingDrawer ? 0.f : recipe.stagger);
        else
        {
            pose.pinch = pose.bend = 0.f;
            AeloMotionRender::live(pose, [&] { paintDrawer(pose.alpha); });
        }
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
        if (!arrow->getVisible()) continue;
        const auto& box = arrow->getRect();
        const bool live = arrow->getEnabled(), over = live && hovered(arrow), down = live && arrow->hasMouseCapture();
        if (over || down)
            AurexaProfileDraw::ellipse(centered(box.getCenterX(), box.getCenterY(), box.getHeight() - 2, box.getHeight() - 2),
                accent % (down ? .26f : .14f));
        const bool back = arrow == mPlaceBack;
        // A chevron that nudges toward where it goes while you hover.
        const S32 nudge = over && !reduced ? (back ? -1 : 1) : 0;
        const LLRect glyph(box.getCenterX() - 7 + nudge, box.getCenterY() + 7, box.getCenterX() + 7 + nudge, box.getCenterY() - 7);
        AeloRPDraw::icon(back ? AeloIcons::Icon::Back : AeloIcons::Icon::Forward, glyph,
            live ? (over ? accent : ink) : mutedInk % .45f, 2.f);
    }
    if (mPlaceSearch->getVisible())
    {
        const auto& box = mPlaceSearch->getRect();
        const bool active = mPage == Page::Places || hovered(mPlaceSearch);
        if (box.getWidth() > box.getHeight() + 8)
        {
            // In the bar: a field-like pill.
            const LLColor4 rim = AurexaProfileDraw::mix(edge, accent, active ? .8f : 0.f) % (active ? .9f : .45f);
            AurexaProfileDraw::rounded(box, F32(box.getHeight()) * .5f, rim, rim);
            LLRect well(box);
            well.stretch(-1);
            const LLColor4 fill = AurexaProfileDraw::mix(paper, ink, active ? .10f : .06f);
            AurexaProfileDraw::rounded(well, F32(well.getHeight()) * .5f, fill, fill);
            AeloRPDraw::icon(AeloIcons::Icon::Search, LLRect(box.mLeft + 10, box.getCenterY() + 7, box.mLeft + 24, box.getCenterY() - 7),
                active ? accent : mutedInk, 1.8f);
            static const LLWString hint = utf8str_to_wstring("Find a place");
            print(hint, box.mLeft + 32, box.getCenterY(), mutedInk, box.getWidth() - 40, 1.f, LLFontGL::LEFT);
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
    if (!mOrbitThemeBar && mFavoriteHere->getVisible())
    {
        const auto& box = mFavoriteHere->getRect();
        const bool hover = hovered(mFavoriteHere);
        const F32 t = F32(now - mFavoriteChanged);
        F32 scale = 1.f, hop = 0.f, sparkle = 0.f;
        if (!reduced && t >= 0.f && t < 1.f)
        {
            if (mFavorited)
            {
                // Hop up, land with a squash, then settle.
                const F32 decay = std::exp(-5.5f * t);
                hop = 7.f * std::abs(std::sin(t * F_PI / .32f)) * decay;
                scale = 1.f + .38f * std::sin(t * F_PI / .22f) * decay;
                sparkle = t < .7f ? t / .7f : 0.f;
            }
            else scale = .7f + .3f * llclamp(t / .22f, 0.f, 1.f);
        }
        const F32 cx = F32(box.getCenterX()), cy = F32(box.getCenterY()) + hop;
        const F32 radius = F32(box.getHeight()) * .30f * scale * (hover && !mFavorited ? 1.08f : 1.f);
        if (hover || mFavoriteHere->hasMouseCapture())
            AurexaProfileDraw::ellipse(centered(box.getCenterX(), box.getCenterY(), box.getHeight() - 2, box.getHeight() - 2),
                accent % (mFavoriteHere->hasMouseCapture() ? .22f : .12f));
        if (mFavorited)
        {
            static const LLColor4 gold(1.f, .79f, .28f, 1.f);
            const LLColor4 fill = AurexaProfileDraw::mix(gold, accent, .15f);
            if (sparkle > 0.f)
            {
                // A ring and six specks burst out and fade.
                const F32 fade = 1.f - sparkle;
                arc(cx, cy, radius + 4.f + 10.f * sparkle, radius + 4.f + 10.f * sparkle, 0.f, F_TWO_PI, fill % (.5f * fade), 40);
                for (S32 i = 0; i < 6; ++i)
                {
                    const F32 angle = F_PI_BY_TWO + F32(i) * F_TWO_PI / 6.f + .26f;
                    const F32 reach = radius + 5.f + 13.f * sparkle;
                    gGL.color4fv((fill % fade).mV);
                    gl_circle_2d(cx + std::cos(angle) * reach, cy + std::sin(angle) * reach, 1.8f * fade + .4f, 10, true);
                }
            }
            star(cx, cy - .6f, radius + 1.2f, LLColor4(0.f, 0.f, 0.f, .18f), true); // soft shadow
            star(cx, cy, radius, fill, true);
        }
        else
            star(cx, cy, radius, hover ? accent : mutedInk, false, 1.6f);
    }
    if (mPortraitHoverSince && now - mPortraitHoverSince >= .4 && mManaged.tooltip.width() > 48)
    {
        LLRect tip = rect(mManaged.tooltip);
        const S32 width = LLFontGL::getFontSansSerifSmall()->getWidth(mProfileCaption.wide.c_str()) + 24;
        tip.mRight = llmin(tip.mRight, tip.mLeft + width);
        tip.mBottom = tip.mTop - 28;
        AurexaProfileDraw::rounded(tip, 8.f, edge, raised);
        print(mProfileCaption.wide, tip.getCenterX(), tip.getCenterY(), ink, tip.getWidth() - 16);
    }
    if(now<mArrivalUntil&&gSavedSettings.getBOOL("RPOrbitArrival")&&mPage==Page::None)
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
    if (!mHaloMap.isEmpty() && mPage == Page::None && !(mHaloCalm && !mHaloPeek))
    {
        // Halo minimap: a round radar, north up, 40 m across; friends in the
        // accent colour, everyone else soft. Click it for the full mini-map.
        const S32 cx = mHaloMap.getCenterX(), cy = mHaloMap.getCenterY(), r = mHaloMap.getWidth() / 2;
        AurexaProfileDraw::ellipse(mHaloMap, edge % .55f);
        AurexaProfileDraw::ellipse(centered(cx, cy, 2 * r - 2, 2 * r - 2), paper % .9f);
        AurexaProfileDraw::ellipse(centered(cx, cy, r, r), ink % .05f);
        static const LLWString north = utf8str_to_wstring("N");
        print(north, cx, mHaloMap.mTop - 10, mutedInk, 20, .9f, LLFontGL::HCENTER, LLFontGL::getFontSansSerifBold());
        uuid_vec_t ids;
        std::vector<LLVector3d> positions;
        const LLVector3d here = gAgent.getPositionGlobal();
        LLWorld::getInstance()->getAvatars(&ids, &positions, here, 20.f);
        const F32 scale = F32(r - 8) / 20.f;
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
        gl_line_2d(cx, cy, cx + ll_round(hx * 12.f), cy + ll_round(hy * 12.f), accent);
        AurexaProfileDraw::ellipse(centered(cx, cy, 10, 10), accent);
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
                        buttons.emplace_back(element["name"].asString(), element["text"].asString());
                }
            const S32 rows = S32(buttons.size() + 2) / 3, w = 360, h = 70 + rows * 40;
            const S32 right = getRect().getWidth() - 16 + ll_round((1.f - mHaloToast.amount()) * 30.f);
            const S32 top = mHaloAlerts.mBottom - (nativeTheme ? 28 : 12);
            const LLRect card(right - w, top, right, top - h);
            haloPanel(card, a, 16.f);
            AeloRPDraw::icon(AeloHaloIcons::forTool("bell"), LLRect(card.mLeft + 14, card.mTop - 12, card.mLeft + 34, card.mTop - 32), accent % a, 2.f);
            AeloRPDraw::text(AeloChatHeads::previewLine(AeloFramePolicy::systemDisplay(AeloLinkText::readable(n->getMessage())), 160), card.mLeft + 44, card.mTop - 22, ink % a, true, w - 90);
            AeloRPDraw::text(n->getType() == "offer" ? "Offer · just now" : "Notice · just now", card.mLeft + 44, card.mTop - 42, mutedInk % a, false, w - 90);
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
                mHaloToastHits.push_back({key, [n, button]
                {
                    LLSD response = n->getResponseTemplate();
                    response[button] = true;
                    n->respond(response);
                }});
            }
            // Pointing at it keeps it on screen; clicking the card (not its buttons)
            // opens all notifications. Checked last, so Teleport/Accept act directly.
            if (card.pointInRect(mMouse.mX, mMouse.mY)) mHaloToastUntil = llmax(mHaloToastUntil, clock + 2.);
            mHaloToastHits.insert(mHaloToastHits.begin(), {card, [this] { show(Page::Notifications); }});
            dirtyRect();
        }
    }
    if (haloLayout() && mBar && !mHaloAlerts.isEmpty() && mPage == Page::None &&
        AeloUpdater::state() == AeloUpdater::State::Ready)
    {
        // An update is downloaded and checked: a quiet pill beside the alerts.
        const std::string label = "Update ready";
        const S32 w = AeloRPDraw::textWidth(label, true) + 34;
        const bool beside = mHaloAlerts.mLeft - mHaloWhere.mRight >= w + 20;
        const S32 right = beside ? mHaloAlerts.mLeft - 10 : mHaloAlerts.mRight;
        // If the header is full, use the row below the waiting script dialogs
        // instead of covering the clock or RP actions with an update notice.
        const S32 top = beside ? mHaloAlerts.getCenterY() + 16 : mHaloAlerts.mBottom - (nativeTheme ? 64 : 48);
        mHaloUpdatePill = LLRect(right - w, top, right, top - 32);
        AurexaProfileDraw::rounded(mHaloUpdatePill, 16.f, accent % .5f, accent % .5f);
        LLRect face(mHaloUpdatePill);
        face.stretch(-1);
        AurexaProfileDraw::rounded(face, 15.f, AurexaProfileDraw::mix(paper, accent, .18f), AurexaProfileDraw::mix(paper, accent, .18f));
        AeloRPDraw::text(label, face.getCenterX() + 6, face.getCenterY(), ink, true, w - 26, 1);
        AeloRPDraw::icon(AeloHaloIcons::forTool("download"), LLRect(face.mLeft + 8, face.getCenterY() + 7, face.mLeft + 22, face.getCenterY() - 7), ink, 2.f);
    }
    else mHaloUpdatePill = LLRect();
    // Halo: the last nearby lines float in the free corner left of the dock.
    AeloNearbyRibbon::setCalm(mHaloCalm && !mHaloPeek);
    AeloNearbyRibbon::setInputShown(mNearbyInput != nullptr);
    if (mPage == Page::None && mBar)
        AeloNearbyRibbon::draw(16, 20, llmax(0, mManaged.actions.left - 48));
    if (mNearbyInput)
    {
        // The text box sits inside the ribbon's say box (hidden with the ribbon).
        LLRect say = AeloNearbyRibbon::sayRect();
        const bool show = !say.isEmpty() && mPage == Page::None && mBar;
        if (show && mNearbyInput->getRect() != say) mNearbyInput->setShape(say);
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
std::array<ChatAnchor, 3> chatAnchors{{{"im_container"}, {"aurexa_nearby"}, {"nearby_chat"}}};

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

bool RPTopBar::enabled()
{
    static LLCachedControl<bool> enabled(gSavedSettings, "RPTopBarEnabled", false);
    return enabled;
}

bool RPTopBar::presented()
{
    return deck && deck->isInVisibleChain();
}

bool RPTopBar::roleplayControlsInBar() { return sRoleplayInBar; }

LLView* RPTopBar::notificationAnchor()
{
    return presented() ? deck->notificationAnchor() : nullptr;
}

LLView* RPTopBar::anchor(const std::string& id)
{
    return presented() ? deck->anchor(id) : nullptr;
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
        area.mLeft=llmax(area.mLeft,104);area.mBottom=llmax(area.mBottom,100);area.mTop-=96;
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
    return enabled() && on() && !RPCreatorMode::active();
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
    if (!managed && !wasManaged) return;
    const auto bounds = RPTopBar::toastBounds();
    const bool suppressed = managed && RPTopBar::suppressNotificationPopups();
    const S32 limit = RPTopBar::nativeToastLimit();
    const U32 pictures = managed && RPTopBar::presented() ? deck->pictureNoticeRevision() : 0;
    if (managed == wasManaged && suppressed == wasSuppressed && limit == lastLimit && bounds == lastBounds && pictures == lastPictures)
        return;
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
    return enabled() && LLFloaterAurexaRPInventory::available()
        ? "aurexa_rp_inventory" : "aurexa_inventory";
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
        if(deck&&deck->getVisible())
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
            deck->suspend();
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
    returnChiclets();
    delete deck;
    deck=nullptr;
    hidingClassic=false;
    walkHandle = LLHandle<LLFloater>();
}

