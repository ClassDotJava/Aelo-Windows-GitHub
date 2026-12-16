/** Life-sim Roleplay dashboard: one window for every Roleplay page. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraurexarp.h"
#include "llaelorplabels.h"
#include "llaurexarp.h"
#include "llaurexarpfood.h"
#include "llaurexarpobjects.h"
#include "llaelorpbuild.h"
#include "llaurexaprofiledraw.h"
#include "llagent.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llfilepicker.h"
#include "llfloaterreg.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llpanel.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llsdjson.h"
#include "llsdutil.h"
#include "llstring.h"
#include "lltabcontainer.h"
#include "lltooldraganddrop.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewermenufile.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "workqueue.h"
#include <boost/json.hpp>
#include <algorithm>
#include <cmath>

// One window for Roleplay, in the redesign's layout: a sidebar of pages on the
// left, the page on the right.
//  Today          - needs in words with a one-click fix for each, pause, recent gains
//  Home           - what is labelled here, label mode and suggestions
//  Rooms & zones  - draw rooms from above and set what each one gives
//  Food & drink   - your labelled food with Eat; label any food you own
//  Needs & rules  - which needs you track and what happens when they run low
//  Speeds         - how fast each kind of thing fills your needs
//  Tools          - HUD look, backup and testing open in the classic window
namespace
{
constexpr S32 needRows = AeloRPLabels::NeedCount;
constexpr S32 homeRows = 7;
constexpr S32 foodRows = 6;
constexpr S32 wornSlots = 4;
constexpr S32 foodKinds = S32(AeloRPLabels::foods.size());
constexpr S32 pageCount = 9;

const char* const pages[] = {"today", "home", "zones", "food", "needs", "speeds", "hud", "backup", "debug"};
const char* const pageTitles[] = {"Today", "Home", "Rooms & zones", "Food & drink", "Needs & rules", "Speeds", "HUD look",
    "Backup", "Test & debug"};
const char* const pageIcons[] = {"today", "home", "path:4,20 4,9 12,4 20,9 20,20 4,20|4,13 12,13 12,20", "food",
    "path:4,18 20,18|6,14 9,10 12,13 16,7 18,10", "path:c12,13,7|12,13 15,10|12,3 12,6",
    "path:4,5 20,5 20,19 4,19 4,5|4,10 20,10", "path:7,18 5,16 5,12 8,10 10,6 15,6 18,10 19,14 17,18 7,18",
    "path:14,7 17,4 20,7 17,10|4,20 14,10"};
// The classic window's tab for the tool pages.
const char* const classicTabs[] = {"rp_hud_appearance", "rp_settings", "rp_debug"};
const char* const classicNotes[] = {"Bar style, colours, icons and size of the needs HUD.",
    "Cloud backup of your recipes and room layouts.", "Set needs to any value and simulate time passing."};
const char* const difficulties[] = {"casual", "standard", "hardcore"};
const char* const difficultyTitles[] = {"Relaxed", "Normal", "Challenge"};

// Room tiles: the zone type each one sets.
struct Room { const char* title; const char* type; };
constexpr Room rooms[] = {{"Bedroom", "Bed"}, {"Bathroom", "Shower"}, {"Kitchen", "Fridge/Kitchen"}, {"Living", "TV"},
    {"Closet", "Wardrobe"}, {"Custom", "Other"}};
const char* const startLabels[] = {"Inside", "Sitting on it", "Touch to start"};
const char* const startValues[] = {"", "sit", "touch"};
const char* const coolLabels[] = {"15 s", "1 min", "5 min", "15 min"};
constexpr double coolValues[] = {15., 60., 300., 900.};
const char* const lookLabels[] = {"Soft glow", "Outline", "Hidden"};
const char* const lookValues[] = {"", "outline", "hidden"};
const char* const swatches[] = {"6C8EF5", "E8A75B", "9C7AC6", "5FB4A8", "C98F6B", "7FA36B"};

struct Speed { const char* control; AurexaRP::InteractionKind kind; const char* type; };
const Speed speeds[] = {
    {"s_0", AurexaRP::InteractionKind::Object, "Bed"},
    {"s_1", AurexaRP::InteractionKind::Object, "Shower"},
    {"s_2", AurexaRP::InteractionKind::Object, "Toilet/Bath"},
    {"s_3", AurexaRP::InteractionKind::Object, "TV"},
    {"s_4", AurexaRP::InteractionKind::Object, "Fridge/Kitchen"},
    {"s_5", AurexaRP::InteractionKind::Object, "Other"},
    {"s_6", AurexaRP::InteractionKind::Zone, "Bed"},
    {"s_7", AurexaRP::InteractionKind::Zone, "Shower"},
    {"s_8", AurexaRP::InteractionKind::Zone, "Fridge/Kitchen"},
    {"s_9", AurexaRP::InteractionKind::Zone, "TV"},
    {"s_10", AurexaRP::InteractionKind::Zone, "Other"},
    {"s_11", AurexaRP::InteractionKind::Meal, "Food"},
    {"s_12", AurexaRP::InteractionKind::Meal, "Drink"},
};

const std::vector<std::pair<const char*, const char*>> optionBoxes{{"n_energy", "energy"}, {"n_drink", "split_drink"},
    {"n_chat", "chat_warnings"}, {"n_offline", "offline"}, {"n_wash", "sanity_desaturation"}, {"n_edges", "sanity_vignette"},
    {"n_rest", "collapse_requires_rest"}};

// Which controls belong to which page, by name.
bool onPage(const std::string& page, const std::string& name)
{
    const auto starts = [&](const char* prefix) { return name.rfind(prefix, 0) == 0; };
    if (page == "today") return starts("fix_") || starts("today_");
    if (page == "home") return starts("home_");
    if (page == "zones") return starts("z_") || starts("i_");
    if (page == "food") return starts("food_eat_") || starts("food_edit_") || name == "food_label_new" ||
        name == "food_prev" || name == "food_next" || name == "food_world";
    if (page == "food_label") return starts("worn_") || starts("food_kind_") || starts("food_serv_") || name == "food_name" ||
        name == "food_cancel" || name == "food_save" || name == "food_save_eat";
    if (page == "needs") return starts("n_");
    if (page == "speeds") return starts("s_");
    if (page == "hud" || page == "backup" || page == "debug") return name == "c_open";
    return false;
}

bool pageControl(const std::string& name)
{
    for (const auto* page : {"today", "home", "zones", "food", "food_label", "needs", "speeds", "hud"})
        if (onPage(page, name)) return true;
    return false;
}

S32 pageIndex(const std::string& page)
{
    if (page == "food_label") return 3;
    for (S32 i = 0; i < pageCount; ++i) if (page == pages[i]) return i;
    return 0;
}

LLColor4 hexColor(const std::string& hex, const LLColor4& fallback)
{
    if (hex.size() != 6 || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return fallback;
    const auto rgb = std::stoul(hex, nullptr, 16);
    return LLColor4(F32(rgb >> 16) / 255.f, F32((rgb >> 8) & 255) / 255.f, F32(rgb & 255) / 255.f, 1.f);
}

bool hereZone(const LLSD& zone)
{
    return gAgent.getRegion() && zone["region"].asUUID() == gAgent.getRegion()->getRegionID() &&
        zone["parcel"].asInteger() == LLViewerParcelMgr::instance().getAgentParcelId();
}

std::string roomTitle(const std::string& type)
{
    for (const auto& room : rooms) if (type == room.type) return room.title;
    if (type == "Toilet/Bath") return "Bathroom";
    return "Custom";
}

const LLViewerInventoryItem* ownObject(const LLUUID& id)
{
    const auto* item = gInventory.getLinkedItem(id);
    if (!item || item->getType() != LLAssetType::AT_OBJECT ||
        !gInventory.isObjectDescendentOf(item->getUUID(), gInventory.getRootFolderID()))
        return nullptr;
    return item;
}

// Your labelled food: library entries tied to an item or a rezzed object.
constexpr S32 servingChoices[] = {1, 2, 3, 5};

// Your labelled food you can have right now. Food that is resting, done for
// today, used up or no longer in your inventory stays out of the list.
std::vector<S32> labelledFood(S32* waiting = nullptr)
{
    std::vector<S32> out;
    if (waiting) *waiting = 0;
    const auto& library = AurexaRP::savedData()["food"];
    for (S32 i = 0; i < library.size(); ++i)
    {
        if (LLUUID(library[i]["item"].asString()).isNull() && library[i]["world_object"].asUUID().isNull()) continue;
        std::string why;
        if (AurexaRPFood::canEat(library[i], &why)) out.push_back(i);
        else if (waiting && (why == "Resting" || why == "Done for today")) ++*waiting;
    }
    // Favourites first, then by name.
    std::stable_sort(out.begin(), out.end(), [&](S32 a, S32 b)
    {
        const bool fa = library[a]["favorite"].asBoolean(), fb = library[b]["favorite"].asBoolean();
        if (fa != fb) return fa;
        return LLStringUtil::compareInsensitive(library[a]["name"].asString(), library[b]["name"].asString()) < 0;
    });
    return out;
}

std::array<double, AeloRPLabels::NeedCount> foodGains(const LLSD& rule)
{
    using namespace AeloRPLabels;
    std::array<double, NeedCount> out{};
    const bool drink = rule["drink"].asBoolean();
    out[size_t(drink ? Drink : Food)] = rule["food"].asReal();
    out[size_t(drink ? Food : Drink)] += rule["secondary"].asReal();
    out[Health] = rule["health"].asReal();
    out[Fun] = rule["sanity"].asReal();
    out[Energy] = rule["energy"].asReal();
    out[Hygiene] = rule["hygiene"].asReal();
    return out;
}

LLButton* button(LLView* root, const std::string& name) { return root->getChild<LLButton>(name); }
}

bool LLFloaterAeloRPDashboard::postBuild()
{
    setBackgroundVisible(false);
    for (auto* child : *getChildList())
        if (auto* control = dynamic_cast<LLButton*>(child); control && child->getName() != "llfloater_close_btn" &&
            child->getName() != "llfloater_minimize_btn")
            control->setLabel(LLStringUtil::null);
    for (S32 i = 0; i < pageCount; ++i)
        button(this, "nav_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { showPage(pages[i]); });
    button(this, "rp_power")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaRP::setEnabled(!AurexaRP::enabled()); });

    // Today
    for (S32 i = 0; i < needRows; ++i)
        button(this, "fix_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            if (i >= mHelpers.size()) return;
            const auto helper = mHelpers[i];
            if (helper.isMap() && helper.has("assignment"))
            {
                if (!AurexaRPObjects::enqueue(helper["assignment"].asUUID(), helper["action"].asInteger()))
                    AurexaRP::notice("Walk a little closer to it, then try again.");
            }
            else if (helper.isMap() && helper["food"].isDefined()) showPage("food");
            else LLFloaterAeloRPLabel::beginLabelMode();
        });
    button(this, "today_pause")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        if (!AurexaRP::active()) return;
        AurexaRP::data()["options"]["paused"] = !AurexaRP::savedData()["options"]["paused"].asBoolean();
        AurexaRP::save();
    });
    button(this, "today_stop")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaRPObjects::stopActions(); });

    // Home
    button(this, "home_label_mode")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterAeloRPLabel::beginLabelMode(); });
    button(this, "home_build")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::begin(); });
    button(this, "home_suggest")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterAeloRPLabel::suggestAll(); });
    for (S32 i = 0; i < homeRows; ++i)
    {
        button(this, "home_find_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            if (i < mHome.size()) AurexaRPObjects::focus(mHome[i]["object"].asUUID());
        });
        button(this, "home_edit_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            if (i >= mHome.size()) return;
            if (auto* window = dynamic_cast<LLFloaterAeloRPLabel*>(LLFloaterReg::showInstance("aelo_rp_label")))
                window->showFor(mHome[i]["object"].asUUID());
        });
    }

    // Rooms & zones
    button(this, "z_draw")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::begin(); });
    button(this, "z_starter")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        // First press previews the starter home where you stand; the second places it.
        if (!mStarterPreview)
        {
            mStarterPreview = AurexaRPZones::studio(false);
            if (!mStarterPreview) AurexaRP::notice("Move to an open spot in your parcel with room for a starter home.");
        }
        else
        {
            mStarterPreview = false;
            if (!AurexaRPZones::studio(true)) AurexaRP::notice("The starter home could not be placed here.");
        }
    });
    button(this, "z_duplicate")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const S32 index = zoneIndex();
        if (index >= 0 && !AurexaRPZones::importZone(AurexaRPZones::portable(AurexaRP::savedData()["zones"][index])))
            AurexaRP::notice("The copy could not be placed where you stand.");
    });
    button(this, "z_export")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const S32 index = zoneIndex();
        if (index < 0) return;
        LLSD recipe;
        recipe["version"] = 1;
        recipe["zone"] = AurexaRPZones::portable(AurexaRP::savedData()["zones"][index]);
        const auto avatar = gAgent.getID();
        LLFilePickerReplyThread::startPicker([avatar, payload = boost::json::serialize(LlsdToJson(recipe))](const auto& files, auto, auto)
        {
            auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
            if (files.empty() || !main || !worker || gAgent.getID() != avatar) return;
            const auto path = files.front();
            main->postTo(worker, [path, payload]() { return AurexaRP::writeJSONText(path, payload); }, [avatar](bool ok)
            {
                if (gAgent.getID() == avatar) AurexaRP::notice(ok ? "Zone saved to a file." : "Could not write the zone file.");
            });
        }, LLFilePicker::FFSAVE_ALL, "aelo-zone.json");
    });
    button(this, "z_import")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        const auto avatar = gAgent.getID();
        LLFilePickerReplyThread::startPicker([avatar](const auto& files, auto, auto)
        {
            auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
            if (files.empty() || !main || !worker || gAgent.getID() != avatar) return;
            const auto path = files.front();
            main->postTo(worker, [path]() { return AurexaRP::readJSON(path, 32 * 1024); }, [avatar](const LLSD& recipe)
            {
                if (gAgent.getID() != avatar || !AurexaRP::active()) return;
                if (recipe["version"].asInteger() != 1 || !AurexaRPZones::importZone(recipe["zone"]))
                    AurexaRP::notice("That zone file could not be placed here.");
            });
        }, LLFilePicker::FFLOAD_ALL, false);
    });
    button(this, "i_edit_shape")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        AeloRPBuild::begin();
        AeloRPBuild::setTool(AeloRPBuild::Tool::Resize);
    });
    button(this, "i_show")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        AeloRPBuild::begin();
        AeloRPBuild::setTool(AeloRPBuild::Tool::Move);
    });
    getChild<LLLineEditor>("i_name")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        std::string name = control->getValue().asString();
        LLStringUtil::trim(name);
        if (!name.empty()) editZone([&](LLSD& zone) { zone["name"] = name.substr(0, 80); });
    });
    for (S32 i = 0; i < 6; ++i)
        button(this, "i_type_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            editZone([&](LLSD& zone) { zone["type"] = rooms[i].type; });
        });
    // Needs and time: stored as a rate per second, shown as the total gained.
    const auto writeEffects = [this]()
    {
        const double duration = std::clamp(getChild<LLUICtrl>("i_takes")->getValue().asReal(), 1., 300.);
        editZone([&](LLSD& zone)
        {
            zone["duration"] = duration;
            LLSD effects = LLSD::emptyMap();
            for (S32 i = 0; i < AurexaRPStats::Count; ++i)
                effects[AurexaRPStats::keys[i]] =
                    std::clamp(getChild<LLUICtrl>("i_need_" + std::to_string(i))->getValue().asReal() / duration, -.25, .25);
            zone["effects"] = effects;
        });
    };
    for (S32 i = 0; i < AurexaRPStats::Count; ++i)
        getChild<LLUICtrl>("i_need_" + std::to_string(i))->setCommitCallback([writeEffects](LLUICtrl*, const LLSD&) { writeEffects(); });
    getChild<LLUICtrl>("i_takes")->setCommitCallback([writeEffects](LLUICtrl*, const LLSD&) { writeEffects(); });
    for (S32 i = 0; i < 3; ++i)
        button(this, "i_start_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            editZone([&](LLSD& zone) { zone["activation"] = startValues[i]; });
        });
    for (S32 i = 0; i < 4; ++i)
        button(this, "i_cool_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            editZone([&](LLSD& zone) { zone["cooldown"] = coolValues[i]; });
        });
    for (S32 i = 0; i < 3; ++i)
        button(this, "i_look_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            editZone([&](LLSD& zone) { if (*lookValues[i]) zone["look"] = lookValues[i]; else zone.erase("look"); });
        });
    for (S32 i = 0; i < 6; ++i)
        button(this, "i_color_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            editZone([&](LLSD& zone) { zone["color"] = swatches[i]; });
        });
    button(this, "i_toggle")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        editZone([](LLSD& zone) { zone["enabled"] = !zone["enabled"].asBoolean(); });
    });
    button(this, "i_delete")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const S32 index = zoneIndex();
        if (index < 0 || !AurexaRP::active()) return;
        AurexaRP::data()["zones"].erase(index);
        AurexaRP::save();
        mZone.clear();
        showControls();
    });

    // Food
    button(this, "food_label_new")->setClickedCallback([this](LLUICtrl*, const LLSD&) { labelFood(LLUUID::null); });
    for (S32 i = 0; i < foodRows; ++i)
    {
        button(this, "food_eat_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        { eatFood(mFoodPage * foodRows + i); });
        button(this, "food_edit_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            const auto foods = labelledFood();
            const size_t at = size_t(mFoodPage * foodRows + i);
            if (at >= foods.size()) return;
            const auto rule = AurexaRP::savedData()["food"][foods[at]];
            if (rule["world_object"].asUUID().notNull())
            {
                if (auto* rp = dynamic_cast<LLFloaterAurexaRP*>(LLFloaterReg::showInstance("aurexa_roleplay")))
                    rp->inspectWorldFood(rule);
                return;
            }
            labelFood(LLUUID(rule["item"].asString()));
        });
    }
    button(this, "food_prev")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mFoodPage = llmax(0, mFoodPage - 1); });
    button(this, "food_next")->setClickedCallback([this](LLUICtrl*, const LLSD&) { ++mFoodPage; });
    button(this, "food_world")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        if (auto* rp = dynamic_cast<LLFloaterAurexaRP*>(LLFloaterReg::showInstance("aurexa_roleplay"))) rp->beginFoodPick();
    });

    // Food labeller
    for (S32 i = 0; i < wornSlots; ++i)
        button(this, "worn_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            if (i < mWorn.size()) chooseFoodItem(mWorn[i]["item"].asUUID());
        });
    for (S32 i = 0; i < foodKinds; ++i)
    {
        auto* tile = button(this, "food_kind_" + std::to_string(i));
        tile->setToolTip(std::string(AeloRPLabels::foods[size_t(i)].sentence));
        tile->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { mFoodKind = i; mFoodKindChosen = true; });
    }
    for (S32 i = 0; i < 4; ++i)
        button(this, "food_serv_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        { mFoodServings = servingChoices[i]; });
    getChild<LLLineEditor>("food_name")->setKeystrokeCallback([](LLLineEditor*, void* data)
    {
        static_cast<LLFloaterAeloRPDashboard*>(data)->mFoodNamed = true;
    }, this);
    button(this, "food_cancel")->setClickedCallback([this](LLUICtrl*, const LLSD&) { showPage("food"); });
    button(this, "food_save")->setClickedCallback([this](LLUICtrl*, const LLSD&) { saveFood(false); });
    button(this, "food_save_eat")->setClickedCallback([this](LLUICtrl*, const LLSD&) { saveFood(true); });

    // Needs & rules
    const auto option = [](const char* key, bool value)
    {
        if (!AurexaRP::active()) return;
        AurexaRP::data()["options"][key] = value;
        AurexaRP::save();
    };
    for (const auto& [control, key] : optionBoxes)
        getChild<LLCheckBoxCtrl>(control)->setCommitCallback([option, key = key](LLUICtrl* control, const LLSD&)
        { option(key, control->getValue().asBoolean()); });
    getChild<LLCheckBoxCtrl>("n_health")->setCommitCallback([](LLUICtrl* control, const LLSD&)
    { gSavedPerAccountSettings.setBOOL("AurexaRPConsequences", control->getValue().asBoolean()); });
    getChild<LLCheckBoxCtrl>("n_tags")->setCommitCallback([](LLUICtrl* control, const LLSD&)
    { gSavedSettings.setBOOL("AeloRoleplayObjectTags", control->getValue().asBoolean()); });
    getChild<LLUICtrl>("n_decay")->setCommitCallback([](LLUICtrl* control, const LLSD&)
    { gSavedPerAccountSettings.setF32("AurexaRPDecayScale", F32(llclamp(control->getValue().asReal(), 0., 10.))); });
    for (S32 i = 0; i < 3; ++i)
        button(this, "n_preset_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&)
        {
            if (!AurexaRP::active()) return;
            AurexaRP::data()["options"]["preset"] = difficulties[i];
            AurexaRP::save();
        });

    // Speeds: one slider per kind of thing, and one that sets them all.
    for (const auto& speed : speeds)
        getChild<LLUICtrl>(speed.control)->setCommitCallback([kind = speed.kind, type = speed.type](LLUICtrl* control, const LLSD&)
        { AurexaRP::setInteractionSpeed(kind, type, control->getValue().asReal()); });
    getChild<LLUICtrl>("s_all")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        const double value = control->getValue().asReal();
        for (const auto& speed : speeds)
        {
            AurexaRP::setInteractionSpeed(speed.kind, speed.type, value);
            getChild<LLUICtrl>(speed.control)->setValue(value);
        }
        AurexaRP::setInteractionSpeed(AurexaRP::InteractionKind::Zone, "Shower", value);
        AurexaRP::setInteractionSpeed(AurexaRP::InteractionKind::Zone, "Toilet/Bath", value);
    });

    // Tools open the classic window on their tab.
    button(this, "c_open")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const S32 tool = pageIndex(mPage) - 6;
        if (tool < 0 || tool > 2) return;
        if (auto* classic = LLFloaterReg::showInstance("aurexa_roleplay"))
            if (auto* tabs = classic->findChild<LLTabContainer>("pages")) tabs->selectTabByName(classicTabs[tool]);
    });
    showPage("today");
    return true;
}

void LLFloaterAeloRPDashboard::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    std::string page = key.asString();
    if (page == "settings") page = "needs";
    if (page == "advanced") page = "zones";
    for (const auto* known : pages)
        if (page == known)
        {
            showPage(page);
            return;
        }
    showPage(mPage);
}

void LLFloaterAeloRPDashboard::showControls()
{
    const bool on = AurexaRP::active();
    const bool always = mPage == "needs" || mPage == "speeds" || pageIndex(mPage) >= 6;
    const bool zone = zoneIndex() >= 0;
    for (auto* child : *getChildList())
    {
        const auto& name = child->getName();
        if (!pageControl(name)) continue;
        bool show = (on || always) && onPage(mPage, name);
        // The inspector only shows with a zone to edit.
        if (show && name.rfind("i_", 0) == 0) show = zone;
        if (show && (name == "z_export" || name == "z_duplicate")) show = zone;
        // Rows the page fills itself: it shows only the ones with something in them.
        const bool rows = name.rfind("fix_", 0) == 0 || name.rfind("home_find_", 0) == 0 || name.rfind("home_edit_", 0) == 0 ||
            name.rfind("food_eat_", 0) == 0 || name.rfind("food_edit_", 0) == 0 || name.rfind("worn_", 0) == 0 ||
            name == "food_prev" || name == "food_next";
        if (rows && show) continue;
        if (child->getVisible() != show) child->setVisible(show);
    }
}

void LLFloaterAeloRPDashboard::showPage(const std::string& page)
{
    mPage = page;
    if (page == "zones") loadZone();
    if (page == "needs")
    {
        const auto& options = AurexaRP::savedData()["options"];
        for (const auto& [control, key] : optionBoxes) getChild<LLCheckBoxCtrl>(control)->setValue(options[key].asBoolean());
        getChild<LLCheckBoxCtrl>("n_health")->setValue(gSavedPerAccountSettings.getBOOL("AurexaRPConsequences"));
        getChild<LLCheckBoxCtrl>("n_tags")->setValue(gSavedSettings.getBOOL("AeloRoleplayObjectTags"));
        getChild<LLUICtrl>("n_decay")->setValue(gSavedPerAccountSettings.getF32("AurexaRPDecayScale"));
    }
    if (page == "speeds")
    {
        for (const auto& speed : speeds) getChild<LLUICtrl>(speed.control)->setValue(AurexaRP::interactionSpeed(speed.kind, speed.type));
        getChild<LLUICtrl>("s_all")->setValue(AurexaRP::interactionSpeed(AurexaRP::InteractionKind::Object, "Bed"));
    }
    showControls();
}

S32 LLFloaterAeloRPDashboard::zoneIndex() const
{
    if (mZone.empty()) return -1;
    const auto& zones = AurexaRP::savedData()["zones"];
    for (S32 i = 0; i < zones.size(); ++i)
        if (zones[i]["id"].asString() == mZone) return i;
    return -1;
}

void LLFloaterAeloRPDashboard::editZone(const std::function<void(LLSD&)>& change)
{
    const S32 index = zoneIndex();
    if (index < 0 || !AurexaRP::active()) return;
    change(AurexaRP::data()["zones"][index]);
    AurexaRP::save();
    loadZone();
}

void LLFloaterAeloRPDashboard::loadZone()
{
    const S32 index = zoneIndex();
    if (index < 0) return;
    const auto& zone = AurexaRP::savedData()["zones"][index];
    auto* name = getChild<LLLineEditor>("i_name");
    if (!name->hasFocus()) name->setText(zone["name"].asString());
    const double duration = zone["duration"].isDefined() ? std::clamp(zone["duration"].asReal(), 1., 300.) : 12.;
    for (S32 i = 0; i < AurexaRPStats::Count; ++i)
    {
        double rate = 0.;
        if (zone["effects"].isMap()) rate = zone["effects"][AurexaRPStats::keys[i]].asReal();
        else if (i < 4) rate = AurexaRP::config()["objects"][zone["type"].asString()][i].asReal();
        auto* slider = getChild<LLUICtrl>("i_need_" + std::to_string(i));
        if (!slider->hasMouseCapture()) slider->setValue(llclamp(rate * duration, 0., 100.));
    }
    auto* takes = getChild<LLUICtrl>("i_takes");
    if (!takes->hasMouseCapture()) takes->setValue(duration);
}

bool LLFloaterAeloRPDashboard::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    if (mPage == "zones")
        for (const auto& [box, id] : mRowHits)
            if (box.pointInRect(x, y))
            {
                mZone = id;
                loadZone();
                showControls();
                return true;
            }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloRPDashboard::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (mPage == "zones" && x >= 220 && x < 640)
    {
        mScroll = llmax(0, mScroll + clicks * 58);
        return true;
    }
    return LLFloater::handleScrollWheel(x, y, clicks);
}

void LLFloaterAeloRPDashboard::labelFood(const LLUUID& item)
{
    mFoodItem.setNull();
    mFoodNamed = mFoodKindChosen = false;
    mFoodKind = 0;
    mFoodServings = 1;
    getChild<LLLineEditor>("food_name")->setText(LLStringUtil::null);
    showPage("food_label");
    if (item.notNull()) chooseFoodItem(item);
}

void LLFloaterAeloRPDashboard::chooseFoodItem(const LLUUID& id)
{
    const auto* item = ownObject(id);
    if (!item)
    {
        AurexaRP::notice("Choose food from your own inventory, or something you are wearing.");
        return;
    }
    mFoodItem = item->getUUID();
    // An item already labelled opens with its label.
    const auto& library = AurexaRP::savedData()["food"];
    for (const auto& rule : llsd::inArray(library))
    {
        const bool same = LLUUID(rule["item"].asString()) == mFoodItem ||
            (item->getAssetUUID().notNull() && rule["asset"].asUUID() == item->getAssetUUID());
        if (!same || rule["world_object"].asUUID().notNull()) continue;
        const auto& kind = AeloRPLabels::foodKindOf(rule["category"].asString(), rule["drink"].asBoolean(),
            rule["energy"].asReal());
        mFoodKind = S32(&kind - AeloRPLabels::foods.data());
        mFoodKindChosen = mFoodNamed = true;
        mFoodServings = llclamp(rule["servings"].isDefined() ? rule["servings"].asInteger() : 1, 1, 30);
        getChild<LLLineEditor>("food_name")->setText(rule["name"].asString());
        return;
    }
    const auto& guess = AeloRPLabels::guessFood(item->getName());
    if (!mFoodKindChosen) mFoodKind = S32(&guess - AeloRPLabels::foods.data());
    if (!mFoodNamed)
    {
        auto name = item->getName().substr(0, 80);
        LLStringUtil::trim(name);
        getChild<LLLineEditor>("food_name")->setText(name);
    }
}

void LLFloaterAeloRPDashboard::saveFood(bool eat)
{
    const auto* item = ownObject(mFoodItem);
    if (!AurexaRP::active() || !item)
    {
        AurexaRP::notice("Drag a food from your inventory onto the box first, or pick something you are wearing.");
        return;
    }
    const auto& kind = AeloRPLabels::foods[size_t(llclamp(mFoodKind, 0, foodKinds - 1))];
    std::string name = getChild<LLLineEditor>("food_name")->getText();
    LLStringUtil::trim(name);
    if (name.empty()) name = item->getName().substr(0, 80);
    LLSD recipe;
    recipe["item"] = item->getUUID().asString();
    recipe["asset"] = item->getAssetUUID();
    recipe["original"] = item->getName();
    recipe["name"] = name;
    recipe["keyword"] = name;
    recipe["category"] = kind.category;
    recipe["drink"] = kind.drink;
    recipe["food"] = kind.food;
    recipe["secondary"] = kind.secondary;
    recipe["health"] = kind.health;
    recipe["sanity"] = kind.fun;
    recipe["energy"] = kind.energy;
    recipe["hygiene"] = 0.;
    recipe["cooldown"] = kind.drink ? 60. : 120.;
    recipe["daily_cap"] = 8;
    recipe["servings"] = mFoodServings;
    recipe["servings_left"] = mFoodServings;
    auto& library = AurexaRP::data()["food"];
    S32 index = S32(library.size());
    for (S32 i = 0; i < index; ++i)
        if (library[i]["world_object"].asUUID().isNull() &&
            (LLUUID(library[i]["item"].asString()) == item->getUUID() ||
             (item->getAssetUUID().notNull() && library[i]["asset"].asUUID() == item->getAssetUUID())))
        {
            // Keep a resident's own extras (favourite, animation) when relabelling.
            recipe["favorite"] = library[i]["favorite"];
            recipe["animation"] = library[i]["animation"];
            index = i;
            break;
        }
    if (index >= 2000)
    {
        AurexaRP::notice("Your food list is full (2,000). Remove some food in Advanced settings first.");
        return;
    }
    const auto clean = AurexaRPFood::clean(recipe);
    if (clean.isUndefined())
    {
        AurexaRP::notice("That food could not be saved.");
        return;
    }
    library[index] = clean;
    AurexaRP::save();
    AurexaRP::notice(name + " is labelled as " + kind.title + ".");
    if (eat && AurexaRPFood::eatLabel(clean))
        AurexaRPObjects::logGain("Ate " + name + " \xC2\xB7 " + AeloRPLabels::gains(foodGains(clean)));
    showPage("food");
}

void LLFloaterAeloRPDashboard::eatFood(S32 index)
{
    const auto foods = labelledFood();
    if (index < 0 || size_t(index) >= foods.size()) return;
    const auto rule = AurexaRP::savedData()["food"][foods[size_t(index)]];
    const auto object = rule["world_object"].asUUID();
    const bool eaten = object.notNull() ? AurexaRPFood::eatWorldLabel(object) : AurexaRPFood::eatLabel(rule);
    if (!eaten)
    {
        const auto reason = AurexaRP::status();
        AurexaRP::notice(reason.empty() ? std::string("You can't eat that right now.") : reason);
        return;
    }
    if (object.isNull())
        AurexaRPObjects::logGain("Ate " + rule["name"].asString() + " \xC2\xB7 " + AeloRPLabels::gains(foodGains(rule)));
}

bool LLFloaterAeloRPDashboard::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type,
    void* cargo, EAcceptance* accept, std::string& tooltip)
{
    // Drop food from inventory on the Food page or the labeller's box.
    const bool target = (mPage == "food_label" && mDropRect.pointInRect(x, y)) || mPage == "food";
    if (!target) return LLFloater::handleDragAndDrop(x, y, mask, drop, type, cargo, accept, tooltip);
    *accept = ACCEPT_NO;
    if (!AurexaRP::active() || type != DAD_OBJECT || !cargo ||
        LLToolDragAndDrop::getInstance()->getSource() != LLToolDragAndDrop::SOURCE_AGENT)
    {
        tooltip = "Drop an object from your own inventory";
        return true;
    }
    *accept = ACCEPT_YES_SINGLE;
    mDropGlow = LLFrameTimer::getElapsedSeconds() + .15;
    tooltip = "Label this as food";
    if (drop)
    {
        const auto id = static_cast<LLInventoryItem*>(cargo)->getUUID();
        if (mPage != "food_label") labelFood(LLUUID::null);
        chooseFoodItem(id);
    }
    return true;
}

void LLFloaterAeloRPDashboard::draw()
{
    clearScrollBars();
    using namespace AeloRPLabels;
    const auto c = AeloRPDraw::colors();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const bool on = AurexaRP::active();
    const auto& raw = AurexaRP::stats();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - 44, H - 10, W - 12, H - 42);
        if (close->getRect() != box) close->setShape(box);
    }

    // Fill what each page shows before drawing its buttons.
    mHelpers = LLSD::emptyArray();
    std::vector<Need> needs;
    for (const auto need : shownOrder)
    {
        if (need == Drink && !AurexaRP::splitDrink()) continue;
        if (need == Energy && !AurexaRP::energyEnabled()) continue;
        needs.push_back(need);
    }
    const bool haveFood = mPage == "today" && !labelledFood().empty();
    if (mPage == "today")
        for (size_t i = 0; i < needs.size(); ++i)
        {
            auto helper = AurexaRPObjects::helperFor(needs[i]);
            if (!helper.isMap() && (needs[i] == Food || needs[i] == Drink) && haveFood)
            {
                helper = LLSD::emptyMap();
                helper["food"] = true;
                helper["label"] = needs[i] == Food ? "Eat something" : "Have a drink";
            }
            mHelpers.append(helper);
        }
    if (mPage == "home") mHome = AurexaRPObjects::home();
    if (mPage == "food_label")
    {
        mWorn = LLSD::emptyArray();
        // Held things first: a sandwich in your hand is the likeliest food.
        for (const bool held : {true, false})
            for (const auto& row : llsd::inArray(AurexaRPFood::learnable()))
                if (row["held"].asBoolean() == held && mWorn.size() < wornSlots && ownObject(row["item"].asUUID()))
                    mWorn.append(row);
    }
    // Zones in this parcel; keep a valid selection.
    std::vector<S32> here;
    const auto& zones = AurexaRP::savedData()["zones"];
    for (S32 i = 0; i < zones.size(); ++i) if (hereZone(zones[i])) here.push_back(i);
    if (mPage == "zones" && (zoneIndex() < 0 || !hereZone(zones[zoneIndex()])))
    {
        const std::string first = here.empty() ? std::string() : zones[here.front()]["id"].asString();
        if (first != mZone)
        {
            mZone = first;
            loadZone();
        }
    }
    // Controls follow Roleplay turning on or off and the zone selection.
    showControls();

    // The window itself: an opaque card so nothing behind shows through.
    {
        LLColor4 face = c.surface;
        face.mV[VALPHA] = 1.f;
        LLColor4 rim = c.rim;
        rim.mV[VALPHA] = 1.f;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        AurexaProfileDraw::rounded(getLocalRect(), 14.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 13.f, face, face);
    }
    LLFloater::draw();

    // Header and frame lines
    AeloRPDraw::text("Roleplay", 20, H - 26, c.text, true, 120, 0, false);
    const S32 at = pageIndex(mPage);
    AeloRPDraw::text(pageTitles[at], 20 + AeloRPDraw::textWidth("Roleplay", true, false) + 12, H - 26, c.muted, false, 200);
    if (on && AurexaRP::paused())
        AeloRPDraw::text("Needs paused", W - 60, H - 26, c.warn, false, 200, 2);
    gl_rect_2d(0, H - 52, W, H - 53, c.text % .08f);
    gl_rect_2d(220, H - 52, 221, 0, c.text % .08f);

    // Sidebar
    for (S32 i = 0; i < pageCount; ++i)
    {
        auto* nav = button(this, "nav_" + std::to_string(i));
        const bool picked = at == i;
        AeloRPDraw::wash(this, nav, picked, 8.f);
        const auto& box = nav->getRect();
        AeloRPDraw::icon(pageIcons[i], LLRect(box.mLeft + 10, box.getCenterY() + 9, box.mLeft + 28, box.getCenterY() - 9),
            picked ? c.accent : c.muted);
        AeloRPDraw::text(pageTitles[i], box.mLeft + 38, box.getCenterY(), picked ? c.text : c.muted, picked, box.getWidth() - 44, 0, false);
    }
    AeloRPDraw::text("TOOLS", 22, button(this, "nav_6")->getRect().mTop + 14, c.muted, true, 100);
    {
        auto* power = button(this, "rp_power");
        const auto box = power->getRect();
        AeloRPDraw::wash(this, power, false, 10.f);
        const LLRect track(box.mRight - 50, box.getCenterY() + 10, box.mRight - 14, box.getCenterY() - 10);
        const LLColor4 fill = on ? c.accent : c.track;
        AurexaProfileDraw::rounded(track, 10.f, fill, fill);
        const S32 knob = on ? track.mRight - 10 : track.mLeft + 10;
        AurexaProfileDraw::ellipse(LLRect(knob - 8, track.getCenterY() + 8, knob + 8, track.getCenterY() - 8), LLColor4::white);
        AeloRPDraw::text(on ? "Roleplay on" : "Roleplay off", box.mLeft + 12, box.getCenterY(), c.text, true, box.getWidth() - 70);
    }

    const LLRect area(236, H - 60, W - 20, 16);
    const bool always = mPage == "needs" || mPage == "speeds" || at >= 6;
    if (!on && !always)
    {
        AeloRPDraw::text("Roleplay is off", area.mLeft, area.mTop - 16, c.text, true, area.getWidth(), 0, false);
        AeloRPDraw::text("Turn it on at the bottom left to track needs, label your home and eat your food.",
            area.mLeft, area.mTop - 40, c.muted, false, area.getWidth());
        return;
    }

    if (mPage == "zones")
    {
        // List column
        gl_rect_2d(640, H - 52, 641, 0, c.text % .08f);
        std::string place = LLViewerParcelMgr::instance().getAgentParcelName();
        if (place.empty()) place = "This parcel";
        AeloRPDraw::text(place, 236, H - 72, c.text, true, 390, 0, false);
        S32 labelled = 0;
        if (gAgent.getRegion())
            for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
                if (entry["region"].asUUID() == gAgent.getRegion()->getRegionID()) ++labelled;
        AeloRPDraw::text(std::to_string(here.size()) + " zones \xC2\xB7 " + std::to_string(labelled) + " labelled things \xC2\xB7 this parcel",
            236, H - 92, c.muted, false, 390);
        AeloRPDraw::primary(this, getChild<LLButton>("z_draw"), "Draw zones from above");
        AeloRPDraw::outlined(this, getChild<LLButton>("z_starter"), mStarterPreview ? "Place starter home" : "Starter home");
        AeloRPDraw::text("ROOMS", 236, H - 152, c.muted, true, 100);
        const LLRect list(228, H - 164, 632, 64);
        mScroll = llclamp(mScroll, 0, llmax(0, S32(here.size()) * 58 - list.getHeight()));
        scrollBar(list, list.mRight + 6, S32(here.size()) * 58 - list.getHeight(), mScroll, c.text);
        mRowHits.clear();
        {
            LLLocalClipRect clip(list);
            S32 top = list.mTop + mScroll;
            for (const S32 index : here)
            {
                const auto& zone = zones[index];
                const LLRect row(list.mLeft, top, list.mRight, top - 56);
                top -= 58;
                if (row.mBottom > list.mTop) continue;
                if (row.mTop < list.mBottom) break;
                LLRect visible = row;
                visible.intersectWith(list);
                mRowHits.emplace_back(visible, zone["id"].asString());
                const bool on = zone["id"].asString() == mZone;
                if (on) AurexaProfileDraw::rounded(row, 10.f, c.accent % .14f, c.accent % .14f);
                const auto colour = hexColor(zone["color"].asString(), c.accent);
                AurexaProfileDraw::rounded(LLRect(row.mLeft + 12, row.getCenterY() + 15, row.mLeft + 42, row.getCenterY() - 15), 8.f, colour, colour);
                const double duration = zone["duration"].isDefined() ? zone["duration"].asReal() : 12.;
                std::string detail = roomTitle(zone["type"].asString()) + " zone \xC2\xB7 " + std::to_string(S32(duration + .5)) + " s";
                AeloRPDraw::text(zone["name"].asString(), row.mLeft + 54, row.getCenterY() + 9, c.text, true, 280);
                AeloRPDraw::text(detail, row.mLeft + 54, row.getCenterY() - 9, c.muted, false, 280);
                const bool enabled = zone["enabled"].asBoolean();
                AeloRPDraw::text(enabled ? "On" : "Off", row.mRight - 12, row.getCenterY(), enabled ? c.good : c.muted, false, 40, 2);
            }
            if (here.empty())
                AeloRPDraw::text("No zones here yet. Draw some from above.", list.getCenterX(), list.mTop - 30, c.muted, false, 360, 1);
        }
        gl_rect_2d(220, 56, 640, 55, c.text % .08f);
        AeloRPDraw::outlined(this, getChild<LLButton>("z_import"), "Import");
        AeloRPDraw::outlined(this, getChild<LLButton>("z_export"), "Export");
        AeloRPDraw::outlined(this, getChild<LLButton>("z_duplicate"), "Duplicate");

        // Inspector
        const S32 index = zoneIndex();
        if (index < 0)
        {
            AeloRPDraw::text("Choose a zone on the left, or draw one from above.", 900, H / 2, c.muted, false, 460, 1);
        }
        else
        {
            const auto& zone = zones[index];
            const auto colour = hexColor(zone["color"].asString(), c.accent);
            AurexaProfileDraw::rounded(LLRect(660, H - 64, 696, H - 100), 8.f, colour, colour);
            AeloRPDraw::outlined(this, getChild<LLButton>("i_edit_shape"), "Edit shape");
            AeloRPDraw::outlined(this, getChild<LLButton>("i_show"), "Move it");
            AeloRPDraw::text("WHAT THIS ROOM IS", 660, getChild<LLButton>("i_type_0")->getRect().mTop + 12, c.muted, true, 300);
            const std::string type = zone["type"].asString();
            for (S32 i = 0; i < 6; ++i)
            {
                auto* tile = getChild<LLButton>("i_type_" + std::to_string(i));
                const bool on = type == rooms[i].type || (i == 1 && type == "Toilet/Bath");
                AeloRPDraw::wash(this, tile, on, 10.f);
                AeloRPDraw::text(rooms[i].title, tile->getRect().getCenterX(), tile->getRect().getCenterY(), c.text, on, tile->getRect().getWidth() - 6, 1);
            }
            AeloRPDraw::text("WHILE YOU'RE INSIDE (TOTAL GAINED)", 660, getChild<LLUICtrl>("i_need_0")->getRect().mTop + 12, c.muted, true, 400);
            const auto seg = [&](const char* prefix, S32 count, const char* const* labels, S32 picked, const char* heading)
            {
                AeloRPDraw::text(heading, getChild<LLButton>(std::string(prefix) + "0")->getRect().mLeft,
                    getChild<LLButton>(std::string(prefix) + "0")->getRect().mTop + 12, c.muted, true, 200);
                for (S32 i = 0; i < count; ++i)
                {
                    auto* button = getChild<LLButton>(std::string(prefix) + std::to_string(i));
                    AeloRPDraw::wash(this, button, i == picked, 7.f);
                    AeloRPDraw::text(labels[i], button->getRect().getCenterX(), button->getRect().getCenterY(), c.text, i == picked,
                        button->getRect().getWidth() - 4, 1);
                }
            };
            const std::string activation = zone["activation"].asString();
            seg("i_start_", 3, startLabels, activation == "sit" ? 1 : activation == "touch" ? 2 : 0, "STARTS WHEN");
            const double cooldown = zone["cooldown"].isDefined() ? zone["cooldown"].asReal() : 60.;
            S32 cool = 0;
            for (S32 i = 0; i < 4; ++i) if (std::abs(cooldown - coolValues[i]) < std::abs(cooldown - coolValues[cool])) cool = i;
            seg("i_cool_", 4, coolLabels, cool, "AGAIN AFTER");
            const std::string look = zone["look"].asString();
            seg("i_look_", 3, lookLabels, look == "outline" ? 1 : look == "hidden" ? 2 : 0, "LOOK IN THE WORLD");
            AeloRPDraw::text("COLOUR", getChild<LLButton>("i_color_0")->getRect().mLeft, getChild<LLButton>("i_color_0")->getRect().mTop + 12,
                c.muted, true, 100);
            for (S32 i = 0; i < 6; ++i)
            {
                auto* swatch = getChild<LLButton>("i_color_" + std::to_string(i));
                const auto& box = swatch->getRect();
                const auto tone = hexColor(swatches[i], c.accent);
                if (zone["color"].asString() == swatches[i])
                    AurexaProfileDraw::ellipse(LLRect(box.mLeft - 2, box.mTop + 2, box.mRight + 2, box.mBottom - 2), LLColor4::white);
                AurexaProfileDraw::ellipse(box, tone);
            }
            gl_rect_2d(660, 56, W - 20, 55, c.text % .08f);
            AeloRPDraw::text("Saved automatically \xC2\xB7 zones belong to this parcel", 660, 30, c.muted, false, 280);
            AeloRPDraw::outlined(this, getChild<LLButton>("i_toggle"), zone["enabled"].asBoolean() ? "Turn off" : "Turn on");
            AeloRPDraw::outlined(this, getChild<LLButton>("i_delete"), "Delete zone");
        }
    }
    else if (mPage == "today")
    {
        LLAvatarName avatar;
        std::string name = LLAvatarNameCache::get(gAgent.getID(), &avatar) ? avatar.getDisplayName() : std::string();
        std::array<double, NeedCount> values{};
        std::array<bool, NeedCount> tracked{};
        for (S32 i = 0; i < NeedCount; ++i) values[size_t(i)] = raw[size_t(i)];
        for (const auto need : needs) tracked[size_t(need)] = true;
        std::string mood = AeloRPLabels::mood(values, tracked);
        if (AurexaRP::collapsed()) mood = "Collapsed \xC2\xB7 rest in a bed to recover";
        else if (AurexaRP::paused()) mood = "Needs paused \xC2\xB7 nothing drains while paused";
        AeloRPDraw::text(name.empty() ? std::string("Today") : name, area.mLeft, area.mTop - 14, c.text, true,
            area.getWidth(), 0, false);
        bool anyLow = false;
        for (const auto need : needs) anyLow = anyLow || low(raw[need]);
        AeloRPDraw::text(mood, area.mLeft, area.mTop - 36, anyLow ? c.warn : c.muted, false, area.getWidth());

        const auto rising = AurexaRPObjects::rising();
        for (S32 i = 0; i < needRows; ++i)
        {
            auto* fix = button(this, "fix_" + std::to_string(i));
            if (size_t(i) >= needs.size())
            {
                fix->setVisible(false);
                continue;
            }
            const auto need = needs[size_t(i)];
            const auto box = fix->getRect();
            const S32 top = box.mTop + 10, left = area.mLeft, barRight = box.mLeft - 20;
            gl_rect_2d(left, top + 1, area.mRight, top, c.text % .08f);
            const bool isLow = low(raw[need]), critical = raw[need] < 10.;
            AeloRPDraw::text(needTitles[size_t(need)], left, top - 14, critical ? c.bad : isLow ? c.warn : c.text, true, 120);
            if (rising[size_t(need)] > 0.)
                AeloRPDraw::text("\xE2\x96\xB2 going up", left + 70, top - 14, c.good, false, 100);
            AeloRPDraw::text(word(raw[need]), barRight, top - 14, isLow ? c.warn : c.muted, false, 100, 2);
            const LLRect track(left, top - 28, barRight, top - 36);
            AurexaProfileDraw::rounded(track, 4.f, c.track, c.track);
            const S32 fillRight = left + S32(F64(barRight - left) * std::clamp(raw[need], 0., 100.) / 100.);
            if (fillRight > left + 2)
            {
                const LLColor4 bar = critical ? c.bad : isLow ? c.warnFill : c.bar;
                AurexaProfileDraw::rounded(LLRect(left, top - 28, fillRight, top - 36), 4.f, bar, bar);
            }
            // The fix: the nearest labelled thing that helps, in one click.
            const auto& helper = mHelpers[i];
            const bool full = raw[need] >= 92.;
            fix->setVisible(!full);
            if (full) continue;
            std::string label = helper.isMap() ? helper["label"].asString() : std::string("Label something that helps");
            fix->setToolTip(helper.isMap() ? std::string("Do this now, or next if you are busy")
                                           : std::string("Nothing labelled here helps this yet"));
            AeloRPDraw::outlined(this, fix, label);
        }
        const bool paused = AurexaRP::savedData()["options"]["paused"].asBoolean();
        AeloRPDraw::outlined(this, button(this, "today_pause"), paused ? "Resume needs" : "Pause needs");
        auto* stop = button(this, "today_stop");
        stop->setEnabled(AurexaRPObjects::busy());
        AeloRPDraw::outlined(this, stop, "Stop what I'm doing");
        // What you gained lately.
        const auto recent = AurexaRPObjects::recent();
        S32 y = stop->getRect().mBottom - 22;
        AeloRPDraw::text(recent.size() ? "Recently" : "Use a labelled thing or eat something and your gains show here.",
            area.mLeft, y, c.muted, recent.size() > 0, area.getWidth());
        for (S32 i = 0; i < recent.size() && i < 3; ++i)
        {
            y -= 20;
            AeloRPDraw::text(recent[i].asString(), area.mLeft + 10, y, i == 0 ? c.good : c.muted, false, area.getWidth() - 10);
        }
    }
    else if (mPage == "home")
    {
        AeloRPDraw::text("Your home", area.mLeft, area.mTop - 14, c.text, true, 170, 0, false);
        AeloRPDraw::text(mHome.size() ? std::to_string(mHome.size()) + " labelled things in this region" :
            std::string("Nothing labelled here yet."), area.mLeft, area.mTop - 36, c.muted, false, 170);
        AeloRPDraw::primary(this, button(this, "home_label_mode"), "Label mode");
        AeloRPDraw::outlined(this, button(this, "home_build"), "Draw rooms from above");
        std::vector<std::string> kinds;
        for (const auto& row : llsd::inArray(mHome)) kinds.push_back(row["kind"].asString());
        for (S32 i = 0; i < homeRows; ++i)
        {
            auto* find = button(this, "home_find_" + std::to_string(i));
            auto* edit = button(this, "home_edit_" + std::to_string(i));
            const bool shown = i < mHome.size();
            find->setVisible(shown);
            edit->setVisible(shown);
            if (!shown) continue;
            const auto& row = mHome[i];
            const S32 top = find->getRect().mTop + 9;
            gl_rect_2d(area.mLeft, top + 1, area.mRight, top, c.text % .08f);
            const auto& kind = AeloRPLabels::byKey(row["kind"].asString());
            AeloRPDraw::icon(kind.key, LLRect(area.mLeft, top - 6, area.mLeft + 24, top - 30), c.text);
            AeloRPDraw::text(row["name"].asString(), area.mLeft + 36, top - 13, c.text, true, find->getRect().mLeft - area.mLeft - 44);
            const S32 metres = S32(row["distance"].asReal() + .5);
            AeloRPDraw::text(row["detail"].asString() + " \xC2\xB7 " + std::to_string(metres) + " m", area.mLeft + 36, top - 30,
                c.muted, false, find->getRect().mLeft - area.mLeft - 44);
            AeloRPDraw::outlined(this, find, "Find");
            AeloRPDraw::outlined(this, edit, "Edit");
        }
        auto* suggest = button(this, "home_suggest");
        AeloRPDraw::text(AeloRPLabels::missing(kinds), area.mLeft, suggest->getRect().mTop + 18, c.muted, false, area.getWidth());
        AeloRPDraw::outlined(this, suggest, "Suggest labels nearby");
    }
    else if (mPage == "food")
    {
        S32 waiting = 0;
        const auto foods = labelledFood(&waiting);
        const S32 pageCount = llmax(1, (S32(foods.size()) + foodRows - 1) / foodRows);
        mFoodPage = llclamp(mFoodPage, 0, pageCount - 1);
        AeloRPDraw::text("Your food", area.mLeft, area.mTop - 14, c.text, true, 300, 0, false);
        AeloRPDraw::text(foods.empty() ? std::string("Label any food you own and eat it from here.")
                                       : std::string("Eat fills your needs right away. Drop food here to label it."),
            area.mLeft, area.mTop - 36, c.muted, false, 340);
        AeloRPDraw::primary(this, button(this, "food_label_new"), "Label food");
        const auto& library = AurexaRP::savedData()["food"];
        for (S32 i = 0; i < foodRows; ++i)
        {
            auto* eat = button(this, "food_eat_" + std::to_string(i));
            auto* edit = button(this, "food_edit_" + std::to_string(i));
            const size_t at = size_t(mFoodPage * foodRows + i);
            const bool shown = at < foods.size();
            eat->setVisible(shown);
            edit->setVisible(shown);
            if (!shown) continue;
            const auto& rule = library[foods[at]];
            const auto& kind = AeloRPLabels::foodKindOf(rule["category"].asString(), rule["drink"].asBoolean(),
                rule["energy"].asReal());
            const S32 top = eat->getRect().mTop + 10;
            gl_rect_2d(area.mLeft, top + 1, area.mRight, top, c.text % .08f);
            AeloRPDraw::icon("food", LLRect(area.mLeft, top - 7, area.mLeft + 24, top - 31), c.text);
            const S32 textWidth = eat->getRect().mLeft - area.mLeft - 44;
            AeloRPDraw::text(rule["name"].asString(), area.mLeft + 36, top - 14, c.text, true, textWidth);
            const S32 left = AurexaRPFood::servingsLeft(rule);
            std::string detail = std::string(kind.title) + " \xC2\xB7 " +
                (rule["servings"].asInteger() > 1 ? std::to_string(left) + " left \xC2\xB7 " : std::string());
            AeloRPDraw::text(detail, area.mLeft + 36, top - 32, c.muted, false, textWidth);
            AeloRPDraw::text(AeloRPLabels::gains(foodGains(rule)), area.mLeft + 36 + AeloRPDraw::textWidth(detail, false),
                top - 32, c.good, false, textWidth - AeloRPDraw::textWidth(detail, false));
            const bool world = rule["world_object"].asUUID().notNull();
            eat->setToolTip(std::string(world ? "Eat it where it is" : "Eat it now"));
            AeloRPDraw::primary(this, eat, rule["drink"].asBoolean() ? "Drink" : "Eat");
            AeloRPDraw::outlined(this, edit, "Edit");
        }
        auto* prev = button(this, "food_prev");
        auto* next = button(this, "food_next");
        prev->setVisible(pageCount > 1);
        next->setVisible(pageCount > 1);
        if (pageCount > 1)
        {
            prev->setEnabled(mFoodPage > 0);
            next->setEnabled(mFoodPage + 1 < pageCount);
            AeloRPDraw::outlined(this, prev, "<");
            AeloRPDraw::outlined(this, next, ">");
            AeloRPDraw::text("Page " + std::to_string(mFoodPage + 1) + " of " + std::to_string(pageCount),
                next->getRect().mRight + 12, next->getRect().getCenterY(), c.muted, false, 120);
        }
        if (now < mDropGlow) AeloRPDraw::card(area, true, 12.f, .5f);
        AeloRPDraw::outlined(this, button(this, "food_world"), "Label food in the world");
        if (waiting > 0)
            AeloRPDraw::text(std::to_string(waiting) + (waiting == 1 ? " more food is" : " more foods are") +
                " resting or done for today and will be back.", area.mLeft, button(this, "food_prev")->getRect().mBottom - 22,
                c.muted, false, area.getWidth());
    }
    else if (mPage == "food_label")
    {
        AeloRPDraw::text("Label food", area.mLeft, area.mTop - 14, c.text, true, 300, 0, false);
        AeloRPDraw::text("Pick what it is and it will fill your needs whenever you eat it.", area.mLeft, area.mTop - 36,
            c.muted, false, area.getWidth());
        // The drop box: drag food from inventory onto it.
        mDropRect = LLRect(area.mLeft, area.mTop - 52, area.mRight, area.mTop - 124);
        const bool glow = now < mDropGlow;
        AeloRPDraw::card(mDropRect, glow || mFoodItem.notNull(), 12.f);
        const auto* item = ownObject(mFoodItem);
        if (item)
        {
            AeloRPDraw::icon("food", LLRect(mDropRect.mLeft + 16, mDropRect.getCenterY() + 12, mDropRect.mLeft + 40,
                mDropRect.getCenterY() - 12), c.accent);
            AeloRPDraw::text(item->getName(), mDropRect.mLeft + 54, mDropRect.getCenterY() + 9, c.text, true,
                mDropRect.getWidth() - 70, 0, false);
            AeloRPDraw::text("Drop another item to change it", mDropRect.mLeft + 54, mDropRect.getCenterY() - 11, c.muted,
                false, mDropRect.getWidth() - 70);
        }
        else
        {
            AeloRPDraw::text("Drag food from your inventory here", mDropRect.getCenterX(), mDropRect.getCenterY() + 9,
                c.text, true, mDropRect.getWidth() - 20, 1, false);
            AeloRPDraw::text(mWorn.size() ? "or pick something you are holding or wearing below"
                                          : "Wear or hold a food and it shows up here too",
                mDropRect.getCenterX(), mDropRect.getCenterY() - 11, c.muted, false, mDropRect.getWidth() - 20, 1);
        }
        for (S32 i = 0; i < wornSlots; ++i)
        {
            auto* worn = button(this, "worn_" + std::to_string(i));
            const bool shown = i < mWorn.size();
            worn->setVisible(shown);
            if (!shown) continue;
            const bool picked = mWorn[i]["item"].asUUID() == mFoodItem;
            AeloRPDraw::wash(this, worn, picked, 8.f);
            AeloRPDraw::text(mWorn[i]["name"].asString(), worn->getRect().getCenterX(), worn->getRect().getCenterY(), c.text,
                picked, worn->getRect().getWidth() - 12, 1);
        }
        for (S32 i = 0; i < foodKinds; ++i)
        {
            auto* tile = button(this, "food_kind_" + std::to_string(i));
            const auto& kind = AeloRPLabels::foods[size_t(i)];
            const bool picked = i == mFoodKind;
            AeloRPDraw::wash(this, tile, picked, 10.f);
            const auto box = tile->getRect();
            AeloRPDraw::text(kind.title, box.getCenterX(), box.getCenterY() + 9, c.text, picked, box.getWidth() - 8, 1);
            AeloRPDraw::text(AeloRPLabels::gains(AeloRPLabels::foodGains(kind)).substr(0, 12), box.getCenterX(),
                box.getCenterY() - 11, c.good, false, box.getWidth() - 8, 1);
        }
        AeloRPDraw::text("SERVINGS \xC2\xB7 it goes to your Trash after the last one", area.mLeft,
            button(this, "food_serv_0")->getRect().mTop + 14, c.muted, true, area.getWidth());
        for (S32 i = 0; i < 4; ++i)
        {
            auto* chip = button(this, "food_serv_" + std::to_string(i));
            const bool on = servingChoices[i] == mFoodServings;
            AeloRPDraw::wash(this, chip, on, 9.f);
            AeloRPDraw::text(std::to_string(servingChoices[i]) + (servingChoices[i] == 1 ? " serving" : " servings"),
                chip->getRect().getCenterX(), chip->getRect().getCenterY(), on ? c.text : c.muted, on, chip->getRect().getWidth() - 6, 1);
        }
        const auto& kind = AeloRPLabels::foods[size_t(llclamp(mFoodKind, 0, foodKinds - 1))];
        const auto nameBox = getChild<LLLineEditor>("food_name")->getRect();
        AeloRPDraw::text("Name", nameBox.mLeft, nameBox.mTop + 12, c.muted, false, 200);
        AeloRPDraw::text(kind.sentence, area.mLeft, nameBox.mBottom - 18, c.good, false, area.getWidth());
        auto* save = button(this, "food_save");
        auto* saveEat = button(this, "food_save_eat");
        save->setEnabled(item != nullptr);
        saveEat->setEnabled(item != nullptr);
        AeloRPDraw::outlined(this, button(this, "food_cancel"), "Cancel");
        AeloRPDraw::outlined(this, save, "Save food");
        AeloRPDraw::primary(this, saveEat, kind.drink ? "Save and drink" : "Save and eat");
    }
    else if (mPage == "needs")
    {
        AeloRPDraw::text("Needs & rules", 244, H - 76, c.text, true, 400, 0, false);
        AeloRPDraw::text("Which needs you track and what happens when they run low.", 244, H - 96, c.muted, false, 800);
        const auto preset = AurexaRP::savedData()["options"]["preset"].asString();
        AeloRPDraw::text("HOW FAST NEEDS DROP", 244, getChild<LLButton>("n_preset_0")->getRect().mTop + 14, c.muted, true, 300);
        const char* const names[] = {"Relaxed", "Normal", "Challenge"};
        const char* const values[] = {"casual", "standard", "hardcore"};
        for (S32 i = 0; i < 3; ++i)
        {
            auto* button = getChild<LLButton>("n_preset_" + std::to_string(i));
            const bool on = preset == values[i] || (preset.empty() && i == 1);
            AeloRPDraw::wash(this, button, on, 10.f);
            AeloRPDraw::text(names[i], button->getRect().getCenterX(), button->getRect().getCenterY(), c.text, on, button->getRect().getWidth() - 8, 1, false);
        }
    }
    else if (mPage == "speeds")
    {
        AeloRPDraw::text("Speeds", 244, H - 76, c.text, true, 400, 0, false);
        AeloRPDraw::text("How quickly each kind of thing fills your needs. 2 is twice as fast.", 244, H - 96, c.muted, false, 800);
        AeloRPDraw::text("LABELLED THINGS", 244, getChild<LLUICtrl>("s_0")->getRect().mTop + 14, c.muted, true, 300);
        AeloRPDraw::text("ROOMS", 700, getChild<LLUICtrl>("s_6")->getRect().mTop + 14, c.muted, true, 300);
        AeloRPDraw::text("ALL AT ONCE", 244, getChild<LLUICtrl>("s_all")->getRect().mTop + 14, c.muted, true, 300);
        AeloRPDraw::text("FOOD", 700, getChild<LLUICtrl>("s_11")->getRect().mTop + 14, c.muted, true, 300);
    }
    else if (at >= 6)
    {
        AeloRPDraw::text(pageTitles[at], 244, H - 76, c.text, true, 400, 0, false);
        AeloRPDraw::text(classicNotes[at - 6], 244, H - 96, c.muted, false, 800);
        AeloRPDraw::text("This page opens in the classic Roleplay window.", 244, H - 130, c.muted, false, 800);
        AeloRPDraw::primary(this, button(this, "c_open"), "Open");
    }
}
