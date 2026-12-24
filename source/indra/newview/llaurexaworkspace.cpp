/** Aelo everyday workspace. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexaloginbackground.h"
#include "llaurexaloginanimation.h"
#include "lluictrlfactory.h"
#include "lliconctrl.h"
#include "llaurexaworkspace.h"
#include "llaelowallet.h"
#include "llaelomeridianclock.h"
#include "llaurexarlv.h"
#include "llaeloinventoryflow.h"
#include "llaelospacing.h"
#include "llworld.h"
#include "llavataractions.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llsliderctrl.h"
#include "llvoiceclient.h"
#include "llavatarnamecache.h"
#include "llcharacter.h"
#include "llaelobulkmesh.h"
#include "llaelohudpack.h"
#include "rprigpreview/llpanelrprigpreview.h"
#include "llaelopackaging.h"
#include "lltabcontainer.h"
#include "llaurexaconversation.h"
#include "llcheckboxctrl.h"
#include "llaurexashop.h"
#include "lluicolortable.h"
#include "llaurexalayout.h"
#include "llaurexaglass.h"
#include "llagent.h"
#include "llbutton.h"
#include "llfloateraelographics.h"
#include "llfloateraurexarp.h"
#include "llrender2dutils.h"
#include <array>
#include <tuple>
#include "llchatentry.h"
#include "llcombobox.h"
#include "llenvironment.h"
#include "llfloaterimnearbychat.h"
#include "llfloaterreg.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include "llvoavatarself.h"
#include "llstatusbar.h"
#include "lltextbox.h"
#include "lllineeditor.h"
#include "llaurexagraphics.h"
#include "llaelorealism.h"
#include "llframetimer.h"
#include "llfeaturemanager.h"
#include "llgl.h"
#include "llsettingsvo.h"
#include "llinventorymodel.h"
#include "llinventoryfunctions.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llviewerinventory.h"
#include "lldir.h"
#include "lldiriterator.h"
#include "lluri.h"
#include <algorithm>
#include "llaurexagem.h"
#include "llviewershadermgr.h"
#include "pipeline.h"
#include "llselectmgr.h"
#include "llmaterial.h"
#include "llviewerobject.h"

bool LLFloaterAurexaNearby::postBuild()
{
    getChild<LLButton>("new_group")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaConversation::pickConversation(false);});
    getChild<LLButton>("offer_tp")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaConversation::pickConversation(true);});
    auto* input = getChild<LLChatEntry>("message");
    input->setKeystrokeCallback([input](LLTextEditor*) {
        LLWString text=input->getWText(); LLWStringUtil::trimHead(text);
        if (gAgent.getRegion() && !text.empty() && text[0]!='/') gAgent.startTyping();
        else gAgent.stopTyping();
    });
    input->setFocusLostCallback([](LLFocusableElement*) { gAgent.stopTyping(); });
    input->setCommitCallback([this](LLUICtrl*, const LLSD&) { send(); });
    getChild<LLButton>("send")->setClickedCallback([input](LLUICtrl*, const LLSD&) { input->onCommit(); });
    getChild<LLButton>("history")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        LLFloaterReg::showInstance("nearby_chat");
    });
    setupConversation();
    auto* range = getChild<LLComboBox>("range");
    range->add("Say", LLSD("say"));
    range->add("Whisper", LLSD("whisper"));
    range->add("Shout", LLSD("shout"));
    range->setValue("say");
    getChild<LLButton>("options")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        mOptionsOpen = !mOptionsOpen;
        // A filter nobody can see would make messages seem to go missing.
        if (!mOptionsOpen) getChild<LLLineEditor>("search")->setText(std::string());
        layout();
    });
    mReady = true;
    layout();
    return true;
}
void LLFloaterAurexaNearby::reshape(S32 width, S32 height, bool called_from_parent)
{
    LLFloater::reshape(width, height, called_from_parent);
    if (mReady) layout();
}
// One header row, the messages, one composer row. Everything else sits
// behind More so a new resident sees only what they need to chat.
void LLFloaterAurexaNearby::layout()
{
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    const S32 inset = AeloSpacing::md, gap = AeloSpacing::sm;
    auto place = [this, height](const char* name, S32 x, S32 y, S32 w, S32 h)
    {
        LLRect rect;
        rect.setLeftTopAndSize(x, height - y, llmax(1, w), llmax(1, h));
        getChild<LLView>(name)->setShape(rect);
    };

    S32 y = AeloSpacing::headerHeight + gap;
    constexpr S32 titleWidth = 60, historyWidth = 118, moreWidth = 56;
    place("aurexa_pack_text_title", inset, y + 4, titleWidth, 22);
    place("history", inset + titleWidth + AeloSpacing::xs, y, historyWidth, 28);
    place("options", width - inset - moreWidth, y, moreWidth, 28);
    const S32 countLeft = inset + titleWidth + AeloSpacing::xs + historyWidth + gap;
    const S32 countWidth = width - inset - moreWidth - gap - countLeft;
    getChild<LLView>("aurexa_pack_text_hint")->setVisible(countWidth >= 90);
    place("aurexa_pack_text_hint", countLeft, y + 6, countWidth, 18);
    y += 28 + gap;

    for (const auto* name : {"search", "font_size", "people", "appearance", "new_group", "offer_tp", "reduced_motion"})
        getChild<LLView>(name)->setVisible(mOptionsOpen);
    getChild<LLView>("aurexa_pack_text_keys")->setVisible(mOptionsOpen && width >= 400);
    getChild<LLButton>("options")->setToggleState(mOptionsOpen);
    if (mOptionsOpen)
    {
        const S32 fontWidth = width < 420 ? 112 : 132;
        place("search", inset, y, width - 2 * inset - fontWidth - gap, 28);
        place("font_size", width - inset - fontWidth, y, fontWidth, 28);
        y += 28 + gap;
        const S32 cell = (width - 2 * inset - 3 * AeloSpacing::xs) / 4;
        S32 x = inset;
        for (const auto* name : {"people", "appearance", "new_group", "offer_tp"})
        {
            place(name, x, y, cell, 26);
            x += cell + AeloSpacing::xs;
        }
        y += 26 + gap;
        place("reduced_motion", inset, y, 140, 24);
        place("aurexa_pack_text_keys", inset + 148, y + 3, width - 2 * inset - 148, 18);
        y += 24 + gap;
    }

    constexpr S32 composerHeight = 44, sendWidth = 56, emojiSize = 32;
    const S32 composerTop = height - inset - composerHeight;
    // The typing line always has its strip, so messages never shift when
    // someone starts or stops typing.
    constexpr S32 typingHeight = 16;
    const S32 typingTop = composerTop - AeloSpacing::xs - typingHeight;
    place("timeline", gap, y, width - 2 * gap, typingTop - AeloSpacing::xs - y);
    place("aurexa_pack_text_empty", inset + 12, y + 12, width - 2 * inset - 24, 48);
    place("aurexa_pack_text_typing", inset + AeloSpacing::xs, typingTop, width - 2 * inset - 2 * AeloSpacing::xs, typingHeight);
    place("latest", (width - 120) / 2, typingTop - AeloSpacing::xs - 26, 120, 26);

    // Whisper and shout keep their keys when the picker has no room.
    const S32 rangeWidth = width < 420 ? 0 : 84;
    getChild<LLView>("range")->setVisible(rangeWidth > 0);
    S32 x = inset;
    place("emoji", x, composerTop + 6, emojiSize, emojiSize);
    x += emojiSize + AeloSpacing::xs;
    if (rangeWidth > 0)
    {
        place("range", x, composerTop + 8, rangeWidth, 28);
        x += rangeWidth + gap;
    }
    place("message", x, composerTop, width - inset - sendWidth - gap - x, composerHeight);
    place("send", width - inset - sendWidth, composerTop + 6, sendWidth, emojiSize);
}
bool LLFloaterAeloNearbyPeople::postBuild()
{
    getChild<LLScrollListCtrl>("people")->setCommitCallback([this](LLUICtrl*, const LLSD&)
    {
        auto* item = getChild<LLScrollListCtrl>("people")->getFirstSelected();
        mSelected = item ? item->getUUID() : LLUUID::null;
        refreshSelection();
    });
    getChild<LLSliderCtrl>("volume")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        if (mSelected.notNull() && LLVoiceClient::instanceExists())
            LLVoiceClient::getInstance()->setUserVolume(mSelected, F32(control->getValue().asReal()));
    });
    getChild<LLButton>("mute_voice")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mSelected.notNull()) LLAvatarActions::toggleMuteVoice(mSelected);
        refreshSelection();
    });
    getChild<LLButton>("profile")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mSelected.notNull()) LLAvatarActions::showProfile(mSelected);
    });
    getChild<LLButton>("message")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mSelected.notNull()) LLAvatarActions::startIM(mSelected);
    });
    refreshList();
    refreshSelection();
    return true;
}

void LLFloaterAeloNearbyPeople::draw()
{
    if (!mRefreshTimer.getStarted() || mRefreshTimer.hasExpired())
    {
        refreshList();
        mRefreshTimer.setTimerExpirySec(1.f);
    }
    LLFloater::draw();
}

void LLFloaterAeloNearbyPeople::refreshList()
{
    auto* list = getChild<LLScrollListCtrl>("people");
    uuid_vec_t ids;
    std::vector<LLVector3d> positions;
    LLWorld::getInstance()->getAvatars(&ids, &positions, gAgent.getPositionGlobal(), 96.f);
    std::vector<std::pair<F64, LLUUID>> people;
    for (size_t i = 0; i < ids.size() && i < positions.size(); ++i)
        if (ids[i] != gAgentID) people.emplace_back((positions[i] - gAgent.getPositionGlobal()).length(), ids[i]);
    std::sort(people.begin(), people.end());
    const S32 scroll = list->getScrollPos();
    list->deleteAllItems();
    S32 inRange = 0;
    for (const auto& [distance, id] : people)
    {
        if (distance <= 20.) ++inRange;
        LLAvatarName name;
        const std::string label = LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : std::string("Loading…");
        LLSD row;
        row["id"] = id;
        row["columns"][0]["column"] = "name";
        row["columns"][0]["value"] = label + (LLAvatarActions::isVoiceMuted(id) ? "  (muted)" : "");
        row["columns"][1]["column"] = "distance";
        row["columns"][1]["value"] = std::to_string(S32(distance + .5)) + " m";
        list->addElement(row);
    }
    list->setScrollPos(scroll);
    if (mSelected.notNull()) list->selectByID(mSelected);
    getChild<LLTextBox>("nearby_summary")->setText(people.empty() ? std::string("No one nearby") :
        std::to_string(people.size()) + (people.size() == 1 ? " person" : " people") + " around you · " +
        std::to_string(inRange) + " in chat range");
}

void LLFloaterAeloNearbyPeople::refreshSelection()
{
    const bool chosen = mSelected.notNull();
    LLAvatarName name;
    getChild<LLTextBox>("selected_name")->setText(!chosen ? std::string("Choose someone to adjust") :
        LLAvatarNameCache::get(mSelected, &name) ? name.getDisplayName() : std::string("Loading…"));
    for (const auto* control : {"volume", "mute_voice", "profile", "message"})
        getChildView(control)->setEnabled(chosen);
    if (!chosen) return;
    if (LLVoiceClient::instanceExists())
        getChild<LLSliderCtrl>("volume")->setValue(LLVoiceClient::getInstance()->getUserVolume(mSelected));
    getChild<LLButton>("mute_voice")->setLabel(std::string(LLAvatarActions::isVoiceMuted(mSelected) ? "Unmute voice" : "Mute voice"));
}

void LLFloaterAurexaNearby::onClose(bool app_quitting)
{
    gAgent.stopTyping();
    LLFloater::onClose(app_quitting);
}
void LLFloaterAurexaNearby::draw()
{
    for(const auto* name:{"aurexa_pack_text_title","aurexa_pack_text_hint","aurexa_pack_text_empty","aurexa_pack_text_keys","aurexa_pack_text_typing"})
    {
        const LLColor4 ink=AurexaShop::chatStyled()?AurexaShop::chatInk():LLUIColorTable::instance().getColor("AurexaText").get();
        auto* label=getChild<LLTextBox>(name);label->setColor(ink);label->setReadOnlyColor(ink);
    }
    refreshConversation();
    if (!mCountTimer.getStarted() || mCountTimer.hasExpired())
    {
        // Normal chat carries 20 metres, so this is who can read a message.
        uuid_vec_t nearby;
        LLWorld::getInstance()->getAvatars(&nearby, nullptr, gAgent.getPositionGlobal(), 20.f);
        const auto count = std::count_if(nearby.begin(), nearby.end(), [](const LLUUID& id) { return id != gAgentID; });
        getChild<LLTextBox>("aurexa_pack_text_hint")->setText(count == 0 ? std::string("No one in chat range") :
            count == 1 ? std::string("1 person in chat range") : std::to_string(count) + " people in chat range");
        std::vector<std::string> typing;
        for (auto* character : LLCharacter::sInstances)
        {
            auto* avatar = static_cast<LLVOAvatar*>(character);
            if (avatar->isDead() || avatar->isSelf() || !avatar->isTyping()) continue;
            LLAvatarName name;
            typing.push_back(LLAvatarNameCache::get(avatar->getID(), &name) ? name.getDisplayName() : avatar->getFullname());
        }
        getChild<LLTextBox>("aurexa_pack_text_typing")->setText(typing.empty() ? std::string() :
            typing.size() == 1 ? typing[0] + " is typing…" :
            typing.size() == 2 ? typing[0] + " and " + typing[1] + " are typing…" :
            std::to_string(typing.size()) + " people are typing…");
        mCountTimer.setTimerExpirySec(.5f);
    }
    getChild<LLButton>("send")->setEnabled(gAgent.getRegion() &&
        !getChild<LLChatEntry>("message")->getText().empty());
    LLFloater::draw();
}
bool LLFloaterAurexaNearby::handleKeyHere(KEY key, MASK mask)
{
    if (key==KEY_RETURN && getChild<LLChatEntry>("message")->hasFocus() &&
        (mask==MASK_SHIFT || mask==MASK_CONTROL))
    {
        send(mask==MASK_SHIFT ? CHAT_TYPE_WHISPER : CHAT_TYPE_SHOUT);
        return true;
    }
    return LLFloater::handleKeyHere(key,mask);
}
void LLFloaterAurexaNearby::send(S32 type)
{
    if (!gAgent.getRegion()) return;
    auto* input = getChild<LLChatEntry>("message");
    LLWString text = input->getConvertedText();
    LLWStringUtil::trim(text);
    if (text.empty()) return;
    auto* chat = LLFloaterReg::getTypedInstance<LLFloaterIMNearbyChat>("nearby_chat");
    if (!chat) return;
    const auto range = getChild<LLComboBox>("range")->getValue().asString();
    chat->sendChatText(text, type>=0 ? EChatType(type) : range == "whisper" ? CHAT_TYPE_WHISPER :
        range == "shout" ? CHAT_TYPE_SHOUT : CHAT_TYPE_NORMAL);
    input->setText(LLStringExplicit(""));
    gAgent.stopTyping();
    input->setFocus(true);
}

namespace
{
const std::array<const char*, 3> PRESET_ROWS = {"sky", "water", "daycycle"};
const std::array<const char*, 3> PRESET_FOLDERS = {"skies", "water", "days"};
class AurexaSettingsCollector : public LLInventoryCollectFunctor
{
public:
    bool operator()(LLInventoryCategory*, LLInventoryItem* item) override
    { return item && item->getActualType() == LLAssetType::AT_SETTINGS; }
};
}

LLFloaterAurexaEnvironment::~LLFloaterAurexaEnvironment()
{
    mEnvironmentConnection.disconnect();
    if (mObserved) gInventory.removeObserver(this);
}

bool LLFloaterAurexaEnvironment::postBuild()
{
    for (S32 kind = 0; kind < 3; ++kind)
    {
        const std::string row = PRESET_ROWS[kind];
        getChild<LLComboBox>(row + "_preset")->setCommitCallback([this, kind](LLUICtrl* c, const LLSD&) { selectPreset(kind, c->getValue().asString()); });
        getChild<LLButton>(row + "_previous")->setClickedCallback([this, kind](LLUICtrl*, const LLSD&) { cyclePreset(kind, -1); });
        getChild<LLButton>(row + "_next")->setClickedCallback([this, kind](LLUICtrl*, const LLSD&) { cyclePreset(kind, 1); });
    }
    for (const auto& name : {"sunrise", "day", "sunset", "night"})
        getChild<LLButton>(name)->setClickedCallback([this, name](LLUICtrl*, const LLSD&) { selectPreset(0, std::string("builtin:") + name); });
    getChild<LLButton>("region")->setClickedCallback([this](LLUICtrl*, const LLSD&) { useSharedLighting(); });
    getChild<LLButton>("refresh_presets")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        loadLocalPresets(); mPresetDirty = true;
        if (gInventory.getRootFolderID().notNull()) LLInventoryModelBackgroundFetch::instance().start(gInventory.getRootFolderID(), true);
        if (gInventory.getLibraryRootFolderID().notNull()) LLInventoryModelBackgroundFetch::instance().start(gInventory.getLibraryRootFolderID(), true);
    });
    getChild<LLButton>("graphics")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aurexa_graphics"); });
    getChild<LLButton>("advanced")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("env_adjust_snapshot"); });
    getChild<LLButton>("presets")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("my_environments"); });
    mEnvironmentConnection = LLEnvironment::instance().setEnvironmentChanged([this](LLEnvironment::EnvSelection_t env, S32) {
        if (!mApplyingPreset && (env == LLEnvironment::ENV_LOCAL || env == LLEnvironment::ENV_EDIT))
        {
            mPresetRequests.cancel(); clearPresetSelection();
            getChild<LLTextBox>("preset_status")->setText(std::string("Lighting changed in another control. Choose a preset to apply it here."));
        }
    });
    loadLocalPresets(); rebuildPresets();
    return true;
}

void LLFloaterAurexaEnvironment::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    // Fixed dimensions come from XUI. Forcing the pre-header height here used
    // to move top-anchored combos while leaving adjacent labels in place.
    if (gFloaterView) gFloaterView->adjustToFitScreen(this, false);
    if (mPresetAccount != gAgent.getID())
    {
        mPresetRequests.cancel(); clearPresetSelection();
        mPresetAccount = gAgent.getID(); mPresetDirty = true;
    }
    if (!mObserved) { gInventory.addObserver(this); mObserved = true; }
    auto& fetch = LLInventoryModelBackgroundFetch::instance();
    if (!fetch.inventoryFetchCompleted() && gInventory.getRootFolderID().notNull()) fetch.start(gInventory.getRootFolderID(), true);
    if (!fetch.libraryFetchCompleted() && gInventory.getLibraryRootFolderID().notNull()) fetch.start(gInventory.getLibraryRootFolderID(), true);
    if (mPresetDirty) rebuildPresets();
}

void LLFloaterAurexaEnvironment::onClose(bool app_quitting)
{
    mPresetRequests.cancel(); // Closing never applies an old asynchronous response later.
    for (S32 kind = 0; kind < 3; ++kind)
        getChild<LLComboBox>(std::string(PRESET_ROWS[kind]) + "_preset")->setValue(mAppliedPresets[kind]);
    getChild<LLTextBox>("preset_status")->setText(std::string("Current lighting kept. Choose a preset to change it."));
    LLFloater::onClose(app_quitting);
}

void LLFloaterAurexaEnvironment::draw()
{
    if (getVisible() && mPresetDirty && mPresetRefreshTimer.getElapsedTimeF32() > 1.f) rebuildPresets();
    LLFloater::draw();
}

void LLFloaterAurexaEnvironment::loadLocalPresets()
{
    for (auto& list : mLocalPresets) list.clear();
    mLocalPresets[0] = {
        {"builtin:sunrise", "Sunrise [Quick]", "", "", LLEnvironment::KNOWN_SKY_SUNRISE, LLUUID::null},
        {"builtin:day", "Daylight [Quick]", "", "", LLEnvironment::KNOWN_SKY_MIDDAY, LLUUID::null},
        {"builtin:sunset", "Golden hour [Quick]", "", "", LLEnvironment::KNOWN_SKY_SUNSET, LLUUID::null},
        {"builtin:night", "Midnight [Quick]", "", "", LLEnvironment::KNOWN_SKY_MIDNIGHT, LLUUID::null}};
    mLocalPresets[1].push_back({"builtin:water", "Default water [Quick]", "", "", LLSettingsWater::GetDefaultAssetId(), LLUUID::null});
    mLocalPresets[2].push_back({"builtin:daycycle", "Default day cycle [Quick]", "", "", LLSettingsDay::GetDefaultAssetId(), LLUUID::null});
    for (S32 kind = 0; kind < 3; ++kind)
    for (auto location : {LL_PATH_APP_SETTINGS, LL_PATH_USER_SETTINGS})
    {
        const auto directory = gDirUtilp->getExpandedFilename(location, "windlight", PRESET_FOLDERS[kind]);
        if (!gDirUtilp->fileExists(directory)) continue;
        LLDirIterator files(directory, "*.xml"); std::string file;
        while (files.next(file))
        {
            const auto name = file.substr(0, file.size() - 4);
            const std::string source = location == LL_PATH_APP_SETTINGS ? "Built-in" : "User file";
            mLocalPresets[kind].push_back({"file:" + directory + "/" + file, LLURI::unescape(name) + " [" + source + "]", name, directory, LLUUID::null, LLUUID::null});
        }
    }
}

void LLFloaterAurexaEnvironment::rebuildPresets()
{
    mPresets = mLocalPresets;
    if (gInventory.isInventoryUsable())
    {
        for (const auto& root : {gInventory.getRootFolderID(), gInventory.getLibraryRootFolderID()})
        {
            if (root.isNull()) continue;
            LLInventoryModel::cat_array_t folders; LLInventoryModel::item_array_t items;
            AurexaSettingsCollector collector;
            gInventory.collectDescendentsIf(root, folders, items, LLInventoryModel::EXCLUDE_TRASH, collector);
            for (const auto& item : items)
            {
                if (!item || item->getAssetUUID().isNull()) continue;
                const auto type = item->getSettingsType();
                const S32 kind = type == LLSettingsType::ST_SKY ? 0 : type == LLSettingsType::ST_WATER ? 1 : type == LLSettingsType::ST_DAYCYCLE ? 2 : -1;
                if (kind < 0) continue;
                const auto* parent = gInventory.getCategory(item->getParentUUID());
                const std::string source = root == gInventory.getRootFolderID() ? "Inventory" : "Library";
                const std::string label = item->getName() + " [" + source + (parent ? " / " + parent->getName() : "") + "]";
                mPresets[kind].push_back({"item:" + item->getUUID().asString(), label, "", "", item->getAssetUUID(), item->getUUID()});
            }
        }
    }
    for (S32 kind = 0; kind < 3; ++kind)
    {
        auto& list = mPresets[kind];
        std::sort(list.begin(), list.end(), [](const Preset& a, const Preset& b) {
            const S32 order = LLStringUtil::compareInsensitive(a.label, b.label);
            return order != 0 ? order < 0 : a.key < b.key;
        });
        const std::string row = PRESET_ROWS[kind];
        auto* combo = getChild<LLComboBox>(row + "_preset");
        const auto selected = combo->getValue();
        combo->removeall();
        combo->add("Choose " + row + " preset...", LLSD(""));
        for (const auto& preset : list) combo->add(preset.label, LLSD(preset.key));
        if (!combo->setSelectedByValue(selected, true)) combo->setValue("");
        getChild<LLButton>(row + "_previous")->setEnabled(!list.empty());
        getChild<LLButton>(row + "_next")->setEnabled(!list.empty());
    }
    getChild<LLTextBox>("preset_count")->setText(std::to_string(mPresets[0].size()) + " skies / " +
        std::to_string(mPresets[1].size()) + " waters / " + std::to_string(mPresets[2].size()) + " day cycles");
    mPresetDirty = false; mPresetRefreshTimer.reset();
}

void LLFloaterAurexaEnvironment::cyclePreset(S32 kind, S32 direction)
{
    const auto key = getChild<LLComboBox>(std::string(PRESET_ROWS[kind]) + "_preset")->getValue().asString();
    const auto& list = mPresets[kind];
    S32 current = -1;
    for (S32 i = 0; i < S32(list.size()); ++i) if (list[i].key == key) { current = i; break; }
    const auto index = AurexaViewControls::cycleIndex(current, direction, S32(list.size()));
    if (index >= 0) selectPreset(kind, list[index].key);
}

void LLFloaterAurexaEnvironment::selectPreset(S32 kind, const std::string& key)
{
    const auto& list = mPresets[kind];
    const auto found = std::find_if(list.begin(), list.end(), [&](const Preset& p) { return p.key == key; });
    if (found == list.end()) return;
    if (!gAgent.getRegion() || gAgent.getID().isNull())
    {
        getChild<LLTextBox>("preset_status")->setText(std::string("Log in before applying a personal environment.")); return;
    }
    const Preset preset = *found;
    const auto ticket = mPresetRequests.begin(kind);
    for (S32 other = 0; other < 3; ++other)
        if (other != kind && (kind == 2 || other == 2))
            getChild<LLComboBox>(std::string(PRESET_ROWS[other]) + "_preset")->setValue(mAppliedPresets[other]);
    getChild<LLComboBox>(std::string(PRESET_ROWS[kind]) + "_preset")->setValue(key);
    getChild<LLTextBox>("preset_status")->setText("Loading " + preset.label + "...");
    const auto handle = getHandle(); const LLUUID account = gAgent.getID();
    auto complete = [handle, account, ticket, kind, preset](LLUUID, LLSettingsBase::ptr_t settings, S32 status, LLExtStat) {
        auto* self = dynamic_cast<LLFloaterAurexaEnvironment*>(handle.get());
        if (!self || !gAgent.getRegion() || gAgent.getID() != account ||
            self->mPresetAccount != account || !self->mPresetRequests.current(kind, ticket)) return;
        const auto* item = preset.item.notNull() ? gInventory.getItem(preset.item) : nullptr;
        const LLUUID trash = gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
        const bool missing = preset.item.notNull() && (!item || item->getAssetUUID() != preset.asset ||
            (trash.notNull() && gInventory.isObjectDescendentOf(preset.item, trash)));
        if (status || !settings || settings->getSettingsType() != PRESET_ROWS[kind] || missing)
        {
            self->getChild<LLComboBox>(std::string(PRESET_ROWS[kind]) + "_preset")->setValue(self->mAppliedPresets[kind]);
            self->getChild<LLTextBox>("preset_status")->setText(std::string("Could not load this preset. Current lighting is unchanged; choose another or retry."));
            return;
        }
        auto& env = LLEnvironment::instance();
        self->mApplyingPreset = true;
        env.setEnvironment(LLEnvironment::ENV_LOCAL, settings);
        env.setSelectedEnvironment(LLEnvironment::ENV_LOCAL, gSavedSettings.getBOOL("AurexaInstantEnvironment")?
            LLEnvironment::TRANSITION_INSTANT:LLEnvironment::TRANSITION_FAST);
        self->mApplyingPreset = false;
        if (kind == 2) self->mAppliedPresets.fill("");
        else self->mAppliedPresets[2].clear();
        self->mAppliedPresets[kind] = preset.key;
        for (S32 other = 0; other < 3; ++other)
            if (other == kind || kind == 2 || other == 2)
                self->getChild<LLComboBox>(std::string(PRESET_ROWS[other]) + "_preset")->setValue(self->mAppliedPresets[other]);
        self->getChild<LLTextBox>("preset_status")->setText("Personal " + std::string(PRESET_ROWS[kind]) + ": " + preset.label);
    };
    if (preset.directory.empty()) LLSettingsVOBase::getSettingsAsset(preset.asset, complete);
    else
    {
        LLSD messages; LLSettingsBase::ptr_t settings;
        if (kind == 0) settings = LLSettingsVOSky::buildFromLegacyPresetFile(preset.filename, preset.directory, messages);
        else if (kind == 1) settings = LLSettingsVOWater::buildFromLegacyPresetFile(preset.filename, preset.directory, messages);
        else settings = LLSettingsVODay::buildFromLegacyPresetFile(preset.filename, preset.directory, messages);
        complete(LLUUID::null, settings, settings ? 0 : 1, LLExtStat{});
    }
}

void LLFloaterAurexaEnvironment::clearPresetSelection()
{
    mAppliedPresets.fill("");
    for (const auto& row : PRESET_ROWS) getChild<LLComboBox>(std::string(row) + "_preset")->setValue("");
}

void LLFloaterAurexaEnvironment::useSharedLighting()
{
    mPresetRequests.cancel(); clearPresetSelection();
    mApplyingPreset = true;
    LLEnvironment::instance().setSharedEnvironment();
    mApplyingPreset = false;
    getChild<LLTextBox>("preset_status")->setText(std::string("Using the region / parcel environment."));
}

namespace
{
class AeloHomeWallpaper final : public LLPanel
{
public:
    struct Params : public LLInitParam::Block<Params, LLPanel::Params> {};
    explicit AeloHomeWallpaper(const Params& params) : LLPanel(params) {}

    void draw() override
    {
        const F32 alpha = getDrawContext().mAlpha;
        const F32 scrim = AurexaGlass::drawPackSurface &&
            AeloAppearance::luminance(AurexaGlass::packInk) < AeloAppearance::luminance(AurexaGlass::packSurfaceColor)
            ? .82f : .75f;
        if (AurexaLoginBackground::draw(getRect().getWidth(), getRect().getHeight(), true))
        {
            if (const auto* pack = AeloHudPack::active(); pack && AurexaGlass::drawPackSurface)
                gl_rect_2d(getLocalRect(), pack->surface % (alpha * scrim));
            return;
        }
        if (AeloHudPack::wallpaper(getLocalRect(), alpha, scrim)) return;
        if(AeloNativePremium::find(AurexaGlass::premiumStyle()))
        {
            if(auto poster=AurexaGlass::loginImage("Backdrop"))
            {
                const LLRect box=getLocalRect();
                const LLLocalClipRect clip(box);
                AeloNativePremium::backdrop(AurexaGlass::premiumStyle(),poster->getImage(),poster->getClipRegion(),
                    F32(poster->getWidth())/F32(llmax(1,poster->getHeight())),box,alpha,AeloNativePremium::artwork.motion);
                gl_rect_2d(box,AeloAppearance::tokens.surface%(alpha*.38f));
                AurexaLoginAnimation::drawMotif(box);
                return;
            }
        }
        if (AurexaGlass::cuteCollection())
        {
            if (auto poster = AurexaGlass::loginImage("Backdrop"))
            {
                const LLRect box = getLocalRect();
                const F32 aspect = F32(poster->getWidth()) / llmax(1, poster->getHeight());
                const S32 height = ll_round(llmax(F32(box.getWidth()) / aspect, F32(box.getHeight())));
                const S32 width = ll_round(height * aspect);
                const LLLocalClipRect clip(box);
                poster->draw(box.getCenterX() - width / 2, box.getCenterY() - height / 2, width, height,
                    LLColor4::white % getDrawContext().mAlpha);
                return;
            }
        }
        if (const auto style = AurexaGlass::premiumScene(); style != AeloPremiumScenes::Style::None)
        {
            if (auto poster = AurexaGlass::loginImage("Backdrop"))
            {
                const LLRect box = getLocalRect();
                const F32 alpha = getDrawContext().mAlpha;
                const F32 aspect = F32(poster->getWidth()) / llmax(1, poster->getHeight());
                const S32 height = ll_round(llmax(F32(box.getWidth()) / aspect, F32(box.getHeight())));
                const S32 width = ll_round(height * aspect);
                const LLLocalClipRect clip(box);
                poster->draw(box.getCenterX()-width/2, box.getCenterY()-height/2, width, height,
                    LLColor4(.81f, .81f, .81f, alpha));
                AeloPremiumScenes::home(box, style, alpha, AeloPremiumScenes::motionTime());
                return;
            }
        }
        if (AurexaGlass::premiumStyle() == "glasshouse")
        {
            if (auto poster = AurexaGlass::loginImage("Backdrop"))
            {
                poster->draw(getLocalRect(), LLColor4(.66f, .66f, .66f, 1.f));
                AeloGlasshouse::homeTrim(getLocalRect(), getDrawContext().mAlpha);
                return;
            }
        }
        if (AurexaGlass::windows11() || AurexaGlass::includedStyle() != AeloIncludedThemes::Style::None)
        {
            AurexaGlass::draw(getLocalRect(), getDrawContext().mAlpha);
            return;
        }
        LLPanel::draw();
    }
};
LLDefaultChildRegistry::Register<AeloHomeWallpaper> registerHomeWallpaper("aelo_home_wallpaper");
}

// Dashboard actions open the same native tools; no duplicate inventory or chat model.
#include "llaeloisolinehome.inc"
#include "llaelomeridianhome.inc"
#include "llaelosidekickhome.inc"

void LLFloaterAurexaHome::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    if (RPTopBar::openSignatureHome() ||
        (AeloNativePremium::isTrace(AurexaGlass::premiumStyle()) && RPTopBar::openTrace()) ||
        (AeloNativePremium::isSidekick(AurexaGlass::premiumStyle()) && RPTopBar::openSidekick()))
        setVisible(false);
}

bool LLFloaterAurexaHome::postBuild()
{
    mAuthoredRect = getRect();
    for (const char* name : {"background", "brand", "workspace_caption", "open_creator", "open_collection", "open_outfits", "open_ao", "open_chat", "open_people", "open_map", "open_theme", "open_settings", "brand_footer", "collection_search", "search_go", "resident_name", "greeting", "intro", "location_card", "balance_card", "session_card", "location_label", "region_name", "balance_label", "balance_value", "world_label", "return_world", "collection_card", "collection_kicker", "collection_title", "collection_hint", "quick_collection", "quick_outfits", "world_card", "world_heading", "world_hint", "quick_sky", "quick_nearby", "social_card", "social_heading", "quick_chat", "quick_ao", "quick_graphics"})
    {
        auto* control = getChild<LLView>(name);
        mAuthoredControls[name] = {control->getRect(), control->getVisible()};
    }
    for (const auto& action : {std::make_pair("open_collection", "aelo_inventory_flow"),
         {"open_outfits", "appearance"}, {"open_ao", "aurexa_ao"},
         {"open_chat", "im_container"}, {"open_people", "people"},
         {"open_map", "world_map"}, {"open_theme", "aurexa_theme"},
         {"open_settings", "aelo_settings"}, {"open_creator", "aurexa_creator"}, {"quick_nearby", "aurexa_nearby"},
         {"quick_sky", "aurexa_environment"}, {"quick_collection", "aelo_inventory_flow"},
         {"quick_outfits", "appearance"}, {"quick_ao", "aurexa_ao"},
         {"quick_chat", "im_container"}, {"quick_graphics", "aurexa_graphics"}})
    {
        const std::string target(action.second);
        getChild<LLButton>(action.first)->setClickedCallback([target](LLUICtrl*, const LLSD&) {
            LLFloaterReg::showInstance(target);
        });
    }
    auto search = [this](LLUICtrl*, const LLSD&) {
        LLSD key;
        const std::string query = getChild<LLLineEditor>("collection_search")->getText();
        if (!query.empty()) key["search"] = query;
        LLFloaterReg::showInstance("aelo_inventory_flow", key);
    };
    getChild<LLLineEditor>("collection_search")->setCommitCallback(search);
    getChild<LLButton>("search_go")->setClickedCallback(search);
    getChild<LLButton>("return_world")->setClickedCallback([this](LLUICtrl*, const LLSD&) { closeFloater(); });
    return true;
}
void LLFloaterAurexaHome::updateWorkspaceLayout()
{
    if (isMinimized()) return;
    const std::string style=AurexaGlass::presentation();
    const bool meridian = AeloNativePremium::isMeridian(style);
    if (meridian || AeloNativePremium::isIsoline(style))
    {
        const S32 width = gFloaterView ? llclamp(gFloaterView->getRect().getWidth()-24,meridian ? 470 : 520,1060) : 1020;
        const S32 height = gFloaterView ? llclamp(gFloaterView->getRect().getHeight()-24,meridian ? 385 : 420,
            meridian ? llclamp(ll_round(.62f * width)+getHeaderHeight()+3,440,682) : 682) : 620;
        LLPanel*& panel = meridian ? mMeridianHome : mIsolineHome;
        LLPanel* other = meridian ? mIsolineHome : mMeridianHome;
        if (other && other->getVisible()) other->setVisible(false);
        if (!panel)
        {
            if (meridian) panel = new AeloMeridianHome(*this);
            else panel = new AeloIsolineHome(*this);
            addChild(panel);
        }
        if (mWorkspaceStyle != style || getRect().getWidth() != width || getRect().getHeight() != height)
        {
            mWorkspaceStyle = style;
            for (const auto& entry : mAuthoredControls) getChild<LLView>(entry.first)->setVisible(false);
            getChild<LLIconCtrl>("cute_home_emblem")->setVisible(false);
            reshape(width,height);
            setTitle(meridian ? "Aelo · Meridian" : "Aelo · Isoline");
            panel->setVisible(true);
            if (gFloaterView) gFloaterView->adjustToFitScreen(this,false);
        }
        const LLRect body(2,height-getHeaderHeight()-1,width-2,2);
        if (panel->getRect()!=body) panel->setShape(body);
        return;
    }
    if (style==mWorkspaceStyle) return;
    if (mIsolineHome) mIsolineHome->setVisible(false);
    if (mMeridianHome) mMeridianHome->setVisible(false);
    mWorkspaceStyle=style;
    reshape(880,620);
    for (const auto& entry:mAuthoredControls) getChild<LLView>(entry.first)->setVisible(false);
    auto* background=getChild<LLView>("background");
    background->setShape(LLRect(0,595,880,0)); background->setVisible(true);
    for (const auto& entry:(AurexaGlass::pupcore() ? AurexaLayout::pupcoreHome() : AurexaGlass::cutecore() ? AurexaLayout::cutecoreHome() : AurexaLayout::lofiHome()))
    {
        auto* control=getChild<LLView>(entry.name);
        control->setShape(LLRect(entry.left,620-entry.top,entry.left+entry.width,620-entry.top-entry.height));
        control->setVisible(true);
    }
    for (const char* name:{"brand","greeting","collection_title","world_heading","social_heading"})
    {
        auto* label=getChild<LLTextBox>(name);
        if (!mAuthoredFonts.count(name)) mAuthoredFonts[name]=label->getFont();
        const char* face=(AurexaGlass::lofi() || AurexaGlass::cutecore())?"AurexaCafe":"SansSerif";
        const auto* font=LLFontGL::getFont(LLFontDescriptor(face,std::string(name)=="greeting"?"Huge":"Large",LLFontGL::NORMAL));
        if (font) label->setFont(font);
    }
    auto* emblem = getChild<LLIconCtrl>("cute_home_emblem");
    emblem->setVisible(AurexaGlass::pupcore() || AurexaGlass::cutecore());
    if (emblem->getVisible()) emblem->setImage(AurexaGlass::themedImage("Emblem"));
    static std::map<std::string, std::string> original_labels;
    for (const auto& entry : std::map<std::string, std::string>{{"quick_graphics", "Graphics"}, {"quick_sky", "Environment"}, {"open_map", "World map"}, {"quick_nearby", "Nearby chat"}, {"quick_chat", "Conversations"}, {"open_people", "People"}})
    {
        auto* button = getChild<LLButton>(entry.first);
        if (!original_labels.count(entry.first)) original_labels[entry.first] = button->getLabelUnselected();
        button->setLabel((AurexaGlass::pupcore() || AurexaGlass::cutecore()) ? entry.second : original_labels[entry.first]);
    }
    setTitle(AurexaGlass::pupcore() ? "Aelo - Strawberry Puppy Club" : AurexaGlass::cutecore() ? "Aelo - Lilac Letter Desk" : "Aelo - Home");
    // These labels are visual only. Native actions and resident data remain unchanged.
    getChild<LLTextBox>("workspace_caption")->setText(std::string(AurexaGlass::pupcore() ? "STRAWBERRY PUPPY CLUB" : AurexaGlass::cutecore() ? "LILAC LETTER DESK" : "YOUR WORLD, WITH ROOM TO CREATE"));
    if (gFloaterView) gFloaterView->adjustToFitScreen(this,false);
}
void LLFloaterAurexaHome::draw()
{
    updateWorkspaceLayout();
    if ((mIsolineHome && mIsolineHome->getVisible()) || (mMeridianHome && mMeridianHome->getVisible()))
    {
        LLFloater::draw();
        return;
    }
    // Update only changed values; rebuilding text every frame is unnecessary.
    auto update = [this](const char* name, const std::string& value) {
        auto* label = getChild<LLTextBox>(name);
        if (label->getText() != value) label->setText(value);
    };
    update("resident_name", gAgentAvatarp ? gAgentAvatarp->getFullname() : std::string("Your workspace"));
    update("region_name", gAgent.getRegion() ? gAgent.getRegion()->getName() : std::string("Connecting…"));
    update("balance_value", gStatusBar ? "L$ " + std::to_string(gStatusBar->getBalance()) : std::string("—"));
    LLFloater::draw();
}

namespace
{
// Only these settings are touched/restored. Unrelated preferences are never reset.
const char* const graphicsKeys[] = {
    "RenderDisableVintageMode", "RenderEnableEmissiveBuffer", "RenderHDREnabled",
    "RenderExposure", "RenderTonemapType", "RenderGlow", "RenderGlowStrength",
    "RenderCASSharpness", "RenderShadowDetail", "RenderShadowResolutionScale", "RenderShadowBlurSize",
    "RenderDeferredSSAO", "RenderScreenSpaceReflections", "RenderReflectionsEnabled",
    "RenderReflectionProbeDetail", "RenderReflectionProbeLevel", "RenderReflectionProbeCount", "RenderFSAAType", "RenderFSAASamples",
    "RenderAnisotropicLevel", "RenderDepthOfField", "CameraFNumber",
    "AeloStableShadowFilter", "AeloShadowSharpness", "AeloContactDepth", "AeloMaterialGlints", "AeloPrecisionAO", "AurexaGraphicsEnabled", "AurexaGraphicsLockExposure", "AurexaGraphicsContrast",
    "AurexaGraphicsSaturation", "AurexaGraphicsWarmth", "AurexaGraphicsStrength", "AurexaGraphicsToneMix"};
const std::pair<const char*, const char*> graphicsControls[] = {
    {"exposure", "RenderExposure"}, {"contrast", "AurexaGraphicsContrast"},
    {"saturation", "AurexaGraphicsSaturation"}, {"warmth", "AurexaGraphicsWarmth"},
    {"strength", "AurexaGraphicsStrength"}, {"tone_mix", "AurexaGraphicsToneMix"},
    {"sharpness", "RenderCASSharpness"}, {"aperture", "CameraFNumber"},
    {"shadow_softness", "RenderShadowBlurSize"},
    {"shadow_sharpness", "AeloShadowSharpness"}, {"shadow_resolution", "RenderShadowResolutionScale"},
    {"stable_shadow_filter", "AeloStableShadowFilter"},
    {"contact_depth", "AeloContactDepth"}, {"highlight_bloom", "RenderGlowStrength"}, {"precision_ao", "AeloPrecisionAO"},
    {"material_glints", "AeloMaterialGlints"},
    {"grade_enabled", "AurexaGraphicsEnabled"}, {"lock_exposure", "AurexaGraphicsLockExposure"},
    {"depth_of_field", "RenderDepthOfField"}};
}
void LLFloaterAurexaGraphics::capture()
{
    LLSD backup = gSavedSettings.getLLSD("AurexaGraphicsBackup");
    const auto existing = backup.size();
    for (const char* name : graphicsKeys)
        if (!backup.has(name))
            if (auto control = gSavedSettings.getControl(name)) backup[name] = control->getValue();
    if (backup.size() != existing)
        gSavedSettings.setLLSD("AurexaGraphicsBackup", backup);
}
bool LLFloaterAurexaGraphics::postBuild()
{
    // Graphics Studio sits on top of this page as its own tab.
    {
        auto* studio = new LLPanelAeloGraphicsStudio();
        studio->buildFromFile("panel_aelo_graphics_studio.xml");
        addChild(studio);
        mStudio = studio;
        for (const auto* name : {"tab_studio", "tab_cinematic"})
        {
            const bool studioTab = std::string(name) == "tab_studio";
            getChild<LLButton>(name)->setClickedCallback([this, studioTab](LLUICtrl*, const LLSD&) { showTab(studioTab); });
        }
        showTab(true);
    }
    getChild<LLButton>("effects")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_experience",LLSD("graphics"));});
    auto* looks = getChild<LLComboBox>("look");
    looks->add("Cinematic · gentle contrast, cooler balance", LLSD("cinematic"));
    looks->add("Clean · natural color and neutral balance", LLSD("clean"));
    looks->add("Warm · a subtle golden tint", LLSD("warm"));
    looks->setValue("cinematic");
    auto* quality = getChild<LLComboBox>("quality");
    quality->add("Performance · lighter shadows and reflections", LLSD("everyday"));
    quality->add("Balanced · Aelo lighting and material glints", LLSD("high"));
    quality->add("Quality · deeper contact lighting and bloom", LLSD("cinematic"));
    quality->add("Ultra · precision AO and higher-resolution shadows", LLSD("photo"));
    quality->add("Custom · current graphics settings", LLSD("custom"));
    quality->setValue("cinematic");
    auto* shadowResolution = getChild<LLComboBox>("shadow_resolution");
    for (const F32 scale : {.75f, 1.f, 1.15f, 1.25f, 1.5f, 1.75f, 2.f})
        shadowResolution->add(std::to_string(ll_round(scale * 100.f)) + "%", LLSD(scale));
    auto* preview = getChild<LLComboBox>("lighting_preview");
    preview->add("Scene", LLSD(0));
    preview->add("Sun / moon shadows", LLSD(1));
    preview->add("Ambient occlusion", LLSD(2));
    preview->setValue(0);
    preview->setCommitCallback([](LLUICtrl* control, const LLSD&) {
        gSavedSettings.setS32("AeloLightingPreview", control->getValue().asInteger());
    });
    setMinimizeCallback([preview](LLUICtrl*, const LLSD& minimized) {
        if (!minimized.asBoolean()) return;
        gSavedSettings.setS32("AeloLightingPreview", 0);
        preview->setValue(0);
    });
    getChild<LLButton>("sparkles")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aurexa_sparkles"); });
    getChild<LLButton>("apply_look")->setClickedCallback([this](LLUICtrl*, const LLSD&) { applyLook(); });
    getChild<LLButton>("apply_quality")->setClickedCallback([this](LLUICtrl*, const LLSD&) { applyQuality(); });
    getChild<LLButton>("restore")->setClickedCallback([this](LLUICtrl*, const LLSD&) { restore(); });
    getChild<LLButton>("sky")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aurexa_environment"); });
    getChild<LLButton>("advanced")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("prefs_graphics_advanced"); });
    for (const auto& entry : graphicsControls)
    {
        const std::string name(entry.second);
        // Explicit callbacks capture the original BEFORE the first edit; these
        // controls intentionally have no XUI control_name automatic assignment.
        getChild<LLUICtrl>(entry.first)->setCommitCallback([this,name](LLUICtrl* control, const LLSD&) {
            capture();
            if (auto setting = gSavedSettings.getControl(name)) setting->setValue(control->getValue());
            if (name == "AeloStableShadowFilter" && control->getValue().asBoolean())
            {
                auto* features = LLFeatureManager::getInstance();
                if (!gSavedSettings.getBOOL("RenderDeferredSSAO") && features->isFeatureAvailable("RenderDeferredSSAO"))
                    gSavedSettings.setBOOL("RenderDeferredSSAO", true);
                if (gSavedSettings.getS32("RenderShadowDetail") == 0 && features->isFeatureAvailable("RenderShadowDetail"))
                    gSavedSettings.setS32("RenderShadowDetail", 1);
            }
            if (name == "RenderGlowStrength" && control->getValue().asReal() > 0.0)
                gSavedSettings.setBOOL("RenderGlow", true);
            if(name.compare(0,14,"AurexaGraphics")==0 && name!="AurexaGraphicsEnabled" && name!="AurexaGraphicsLockExposure"){
                gSavedSettings.setBOOL("AurexaGraphicsEnabled",true);gSavedSettings.setBOOL("AurexaEffectsCompare",false);if(gGLManager.mGLVersion>4.05f)gSavedSettings.setBOOL("RenderHDREnabled",true);
            }
        });
    }
    return true;
}
void LLFloaterAurexaGraphics::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    if (key.asString() == "studio") showTab(true);
    else if (key.asString() == "cinematic") showTab(false);
    refresh();
}
void LLFloaterAurexaGraphics::showTab(bool studio)
{
    mStudioTab = studio;
    if (mStudio)
    {
        mStudio->setVisible(studio);
        if (studio) sendChildToFront(mStudio);
    }
}
void LLFloaterAurexaGraphics::drawTabs()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 top = H - 25 - 8;
    S32 x = 24;
    for (const auto& [name, label, on] : std::array<std::tuple<const char*, const char*, bool>, 2>{{
             {"tab_studio", "Graphics Studio", mStudioTab}, {"tab_cinematic", "Cinematic", !mStudioTab}}})
    {
        auto* tab = getChild<LLButton>(name);
        const S32 w = AeloRPDraw::textWidth(label, true, false) + 32;
        const LLRect box(x, top, x + w, top - 32);
        if (tab->getRect() != box) tab->setShape(box);
        sendChildToFront(tab);
        AeloRPDraw::wash(this, tab, on, 9.f);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), on ? c.text : c.muted, on, w, 1, false);
        x += w + 6;
    }
    gl_rect_2d(16, top - 40, W - 16, top - 41, c.text % .08f);
    if (mStudio)
    {
        const LLRect page(8, top - 44, 8 + 704, 0);
        if (mStudio->getRect() != page) mStudio->setShape(page);
    }
}
void LLFloaterAurexaGraphics::onClose(bool appQuitting)
{
    gSavedSettings.setS32("AeloLightingPreview", 0);
    LLFloater::onClose(appQuitting);
}
void LLFloaterAurexaGraphics::refresh()
{
    auto* resolution = getChild<LLComboBox>("shadow_resolution");
    const F32 scale = gSavedSettings.getF32("RenderShadowResolutionScale");
    if (!resolution->setSelectedByValue(LLSD(scale), true))
        resolution->add(std::to_string(ll_round(scale * 100.f)) + "% (custom)", LLSD(scale));
    for (const auto& entry : graphicsControls)
        if (auto setting = gSavedSettings.getControl(entry.second)) getChild<LLUICtrl>(entry.first)->setValue(setting->getValue());
    getChild<LLComboBox>("lighting_preview")->setValue(gSavedSettings.getS32("AeloLightingPreview"));
}
void LLFloaterAurexaGraphics::applyLook()
{
    if (gGLManager.mGLVersion <= 4.05f) return;
    capture();
    const auto look = AurexaGraphics::look(getChild<LLComboBox>("look")->getValue().asString());
    gSavedSettings.setBOOL("RenderDisableVintageMode", true);
    gSavedSettings.setBOOL("RenderHDREnabled", true);
    gSavedSettings.setU32("RenderTonemapType", 1);
    gSavedSettings.setF32("RenderExposure", look.exposure);
    gSavedSettings.setF32("AurexaGraphicsContrast", look.contrast);
    gSavedSettings.setF32("AurexaGraphicsSaturation", look.saturation);
    gSavedSettings.setF32("AurexaGraphicsWarmth", look.warmth);
    gSavedSettings.setF32("AurexaGraphicsStrength", look.strength);
    gSavedSettings.setF32("AurexaGraphicsToneMix", look.toneMix);
    gSavedSettings.setBOOL("AurexaGraphicsEnabled", true);
    gSavedSettings.setBOOL("AurexaEffectsCompare", false);
    gSavedSettings.setBOOL("AurexaGraphicsLockExposure", true);
    gSavedSettings.setBOOL("RenderGlow", true);
    gSavedSettings.setF32("RenderGlowStrength", .18f);
    refresh();
}
void LLFloaterAurexaGraphics::applyQuality()
{
    const std::string name = getChild<LLComboBox>("quality")->getValue().asString();
    if (name == "custom") return;
    capture();
    const auto quality = AurexaGraphics::quality(name);
    auto* features = LLFeatureManager::getInstance();
    auto set = [features](const char* key, const LLSD& value) {
        if (features->isFeatureAvailable(key))
            if (auto setting = gSavedSettings.getControl(key)) setting->setValue(value);
    };
    set("RenderShadowDetail", LLSD(quality.shadows));
    set("RenderDeferredSSAO", LLSD(true));
    set("RenderScreenSpaceReflections", LLSD(quality.ssr));
    set("RenderReflectionsEnabled", LLSD(true));
    set("RenderReflectionProbeDetail", LLSD(name == "everyday" ? 0 : 1));
    set("RenderReflectionProbeLevel", LLSD(name == "everyday" ? 2 : 3));
    set("RenderReflectionProbeCount", LLSD(quality.probes));
    set("RenderFSAASamples", LLSD(quality.aa));
    if (name == "photo" && gSMAAEdgeDetectProgram[quality.aa].isComplete() &&
        gSMAABlendWeightsProgram[quality.aa].isComplete() &&
        gSMAANeighborhoodBlendProgram[quality.aa].isComplete())
    {
        set("RenderFSAAType", LLSD(2)); // SMAA
    }
    set("RenderAnisotropicLevel", LLSD(quality.anisotropy));
    gSavedSettings.setF32("RenderShadowResolutionScale", quality.shadowScale);
    gSavedSettings.setF32("RenderCASSharpness", quality.sharpness);
    gSavedSettings.setBOOL("AeloStableShadowFilter", name != "everyday");
    gSavedSettings.setBOOL("AeloPrecisionAO", name == "photo");
    gSavedSettings.setF32("AeloContactDepth", name == "cinematic" ? 1.30f : 1.f);
    gSavedSettings.setF32("AeloMaterialGlints", name == "cinematic" ? .70f : name == "photo" ? .65f : name == "high" ? .45f : 0.f);
    if (name == "cinematic")
    {
        gSavedSettings.setBOOL("RenderGlow", true);
        gSavedSettings.setF32("RenderGlowStrength", .24f);
    }
    // Quality does not silently enable depth of field, mirrors or realtime probes.
    refresh();
}
void LLFloaterAurexaGraphics::restore()
{
    gSavedSettings.setS32("AeloLightingPreview", 0);
    const LLSD backup = gSavedSettings.getLLSD("AurexaGraphicsBackup");
    for (const char* name : graphicsKeys)
        if (backup.has(name))
            if (auto setting = gSavedSettings.getControl(name)) setting->setValue(backup[name]);
    gSavedSettings.setLLSD("AurexaGraphicsBackup", LLSD::emptyMap());
    refresh();
}
void LLFloaterAurexaGraphics::draw()
{
    static const LLStaticHashedString stableUniform("aelo_stable_shadow_filter");
    static const LLStaticHashedString glintsUniform("aelo_material_glints");
    static const LLStaticHashedString contactUniform("aelo_contact_strength");
    static const LLStaticHashedString aoSlices("aelo_ao_slices");
    static const LLStaticHashedString previewUniform("aelo_light_channel");
    const bool shadows = LLPipeline::RenderShadowDetail > 0;
    const bool ao = LLPipeline::RenderDeferredSSAO;
    const bool deferred = LLPipeline::sRenderDeferred && LLPipeline::RenderDeferredAtmospheric;
    const bool stable = gSavedSettings.getBOOL("AeloStableShadowFilter");
    const bool loaded = deferred && gDeferredSoftenProgram.getUniformLocation(stableUniform) >= 0 &&
        (shadows || ao) && gDeferredSunProgram.getUniformLocation(stableUniform) >= 0;
    const bool inspecting = gDeferredBufferVisualProgram.getUniformLocation(previewUniform) >= 0;
    getChild<LLUICtrl>("shadow_softness")->setVisible(!stable);
    auto* sharpness = getChild<LLUICtrl>("shadow_sharpness");
    sharpness->setVisible(stable);
    sharpness->setEnabled(loaded && shadows);
    getChild<LLUICtrl>("shadow_resolution")->setEnabled(deferred && shadows);
    getChild<LLUICtrl>("material_glints")->setEnabled(deferred && gDeferredSoftenProgram.getUniformLocation(glintsUniform) >= 0);
    getChild<LLUICtrl>("contact_depth")->setEnabled(stable && loaded && gDeferredSunProgram.getUniformLocation(contactUniform) >= 0);
    getChild<LLUICtrl>("precision_ao")->setEnabled(ao && stable && loaded && gDeferredSunProgram.getUniformLocation(aoSlices) >= 0);
    getChild<LLUICtrl>("lighting_preview")->setEnabled(inspecting && (shadows || ao));
    const S32 selection = gSavedSettings.getS32("AeloLightingPreview");
    const char* lighting = stable && loaded ?
        (shadows && ao ? "Aelo lighting active · shadows and contact AO" : shadows ? "Aelo lighting active · shadows" : "Aelo lighting active · contact AO") :
        stable ? "Aelo lighting unavailable with current graphics settings." : "Standard lighting active.";
    auto* lightingStatus = getChild<LLTextBox>("lighting_status");
    std::string description = selection == 1 && !shadows ? "Enable sun / moon shadows to see this preview." :
        selection == 2 && !ao ? "Enable ambient occlusion to see this preview." : lighting;
    if (deferred && shadows)
        if (const auto* map = gPipeline.getSunShadowTarget(0); map && map->isComplete())
            description += "\nShadow map " + std::to_string(map->getWidth()) + " × " + std::to_string(map->getHeight());
    if (lightingStatus->getText() != description) lightingStatus->setText(description);
    const bool hdr = gGLManager.mGLVersion > 4.05f;
    getChild<LLButton>("apply_look")->setEnabled(hdr);
    getChild<LLButton>("restore")->setEnabled(gSavedSettings.getLLSD("AurexaGraphicsBackup").size() != 0);
    const auto sky = LLEnvironment::instance().getCurrentSky();
    const bool modern_sky = sky && sky->getReflectionProbeAmbiance(gSavedSettings.getBOOL("RenderSkyAutoAdjustLegacy")) > 0.f;
    const std::string message = !hdr ? "HDR color grading is unavailable on this graphics context. Quality controls still work." :
        !gSavedSettings.getBOOL("RenderHDREnabled") ? "Apply a look to enable HDR. Your original settings can be restored below." :
        gSavedSettings.getBOOL("AurexaEffectsCompare") ? "Before view: color effects are temporarily bypassed. Turn off Compare in Color lab or edit a slider." :
        !modern_sky ? "Legacy sky: color effects work; HDR tone mapping follows this sky. Use a modern sky for the full HDR response." :
        gSavedSettings.getBOOL("AurexaGraphicsEnabled") ? "Aelo color look is on. Higher quality uses more GPU time; choose Everyday for busy places." :
        "Color look is off. Quality settings and exposure remain as you set them.";
    auto* status = getChild<LLTextBox>("status");
    if (status->getText() != message) status->setText(message);
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now >= mTimingUpdateAt)
    {
        mTimingUpdateAt = now + .25;
        auto* reporting = getChild<LLTextBox>("realism_status");
        const auto data = AeloRealism::currentTimings();
        const bool timing = gSavedSettings.getBOOL("AeloRealismTimings");
        const bool adaptive = gSavedSettings.getBOOL("AeloRealismGovernor");
        getChild<LLUICtrl>("realism_fps")->setEnabled(adaptive);
        const auto pass = [&data](AeloRealism::Pass type) { return data.gpuMs[std::size_t(type)]; };
        std::string output;
        if (adaptive || timing)
        {
            if (data.paused) output = "Scene timing paused.";
            else if (!data.available) output = "GPU timers unavailable on this graphics context.";
            else if (pass(AeloRealism::Pass::Frame) <= 0.f) output = "Collecting scene timings…";
            else
            {
                const char* stage[] = {"Preset quality", "Reflections reduced", "Shadow range reduced", "AO samples reduced"};
                output = llformat("GPU %.1f ms · CPU %.1f ms · %s", pass(AeloRealism::Pass::Frame),
                    data.cpuMs, stage[std::clamp(data.qualityStep, 0, AeloRealism::maxStep)]);
                const auto label = [&pass](AeloRealism::Pass type) {
                    const F32 ms = pass(type);
                    return ms > 0.f ? llformat("%.2f ms", ms) : std::string("unavailable");
                };
                reporting->setToolTip("Shadow maps " + label(AeloRealism::Pass::Shadows) +
                    "\nLighting including AO " + label(AeloRealism::Pass::Lighting) +
                    "\nPost processing " + label(AeloRealism::Pass::Post) +
                    llformat("\nAllocated render targets %.1f MiB", double(LLRenderTarget::sBytesAllocated) / 1048576.));
            }
        }
        else reporting->setToolTip(std::string());
        if (reporting->getText() != output) reporting->setText(output);
    }
    LLFloater::draw();
    drawTabs();
}


namespace {
std::string captureGemMaterials(bool remove)
{
    auto ids = AurexaGem::materials();
    auto selection = LLSelectMgr::getInstance()->getSelection();
    U32 eligible = 0, skipped = 0;
    for (auto it = selection->valid_begin(); it != selection->valid_end(); ++it)
    {
        LLSelectNode* node = *it;
        LLViewerObject* object = node->getObject();
        if (!object) continue;
        for (S32 face = 0; face < object->getNumTEs(); ++face)
        {
            if (!node->isTESelected(face)) continue;
            const LLTextureEntry* te = object->getTE(face);
            if (!te || te->getGLTFRenderMaterial()) { ++skipped; continue; }
            const LLMaterialPtr mat = te->getMaterialParams();
            if (mat.isNull()) { ++skipped; continue; }
            // LLVolumeGeometryManager batches by LLMaterial::getHash(), NOT the server material ID.
            const LLUUID id = mat->getHash();
            if (remove) { eligible += static_cast<U32>(ids.erase(id)); continue; }
            if (mat->getNormalID().isNull() || mat->getSpecularID().isNull() ||
                te->getFullbright() || mat->getSpecularLightExponent() == 0) { ++skipped; continue; }
            if (ids.size() < 512 || ids.count(id)) { ids.insert(id); ++eligible; }
            else ++skipped;
        }
    }
    LLSD saved = LLSD::emptyArray();
    for (const LLUUID& id : ids) saved.append(id.asString());
    gSavedSettings.setLLSD("AurexaGemMaterials", saved);
    if (eligible == 0)
        return remove ? "Nothing removed. Select a registered material's face in Edit first." :
            "No eligible faces. Use Edit > Select Face on a legacy gem with normal + specular maps. Fullbright and PBR are excluded.";
    return llformat("%u eligible faces; %u skipped. %u materials registered. Shared uses also match.",
        eligible, skipped, static_cast<U32>(ids.size()));
}
}
bool LLFloaterAurexaSparkles::postBuild()
{
    getChild<LLButton>("gem_add")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        getChild<LLTextBox>("gem_feedback")->setText(captureGemMaterials(false));
    });
    getChild<LLButton>("gem_remove")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        getChild<LLTextBox>("gem_feedback")->setText(captureGemMaterials(true));
    });
    getChild<LLButton>("gem_clear")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        gSavedSettings.setLLSD("AurexaGemMaterials", LLSD::emptyArray());
        getChild<LLTextBox>("gem_feedback")->setText(std::string("Registered materials cleared. No gem surfaces will be affected."));
    });
    getChild<LLButton>("defaults")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        for (const char* name : {"AurexaLegacyReflections", "AurexaLegacyReflectionStrength", "AurexaLegacySpecularRecovery", "AurexaLegacyFacetGlints", "AurexaLegacyFacetStrength", "AurexaLegacyFacetWidth", "AurexaLegacyReflectionDebug", "AurexaGemEnabled", "AurexaGemStrength", "AurexaGemSpecular", "AurexaGemFire", "AurexaGemWidth", "AurexaGemDebug", "AurexaSparkleEnabled", "AurexaSparkleIntensity", "AurexaSparkleThreshold", "AurexaSparkleSize", "AurexaSparkleMaterialsOnly", "AurexaDiamondGlints", "AurexaDiamondFire", "AurexaSparkleDebug"})
            gSavedSettings.getControl(name)->resetToDefault();
    });
    getChild<LLButton>("done")->setClickedCallback([this](LLUICtrl*, const LLSD&) { closeFloater(); });
    return true;
}
void LLFloaterAurexaSparkles::onClose(bool app_quitting)
{
    gSavedSettings.setS32("AurexaLegacyReflectionDebug", 0);
    gSavedSettings.setS32("AurexaGemDebug", 0);
    gSavedSettings.setS32("AurexaSparkleDebug", 0);
    LLFloater::onClose(app_quitting);
}
void LLFloaterAurexaSparkles::draw()
{
    static const LLStaticHashedString facetUniform("aurexaLegacyFacetParameters");
    const bool loaded = gDeferredSoftenProgram.getUniformLocation(facetUniform) >= 0;
    const std::string shaderStatus = !loaded ? "Glint shader missing - rebuild and restart Aelo."
        : !AurexaGem::legacyReflections() ? "Glint shader loaded | legacy reflections OFF"
        : !gSavedSettings.getBOOL("AurexaLegacyFacetGlints") ? "Glint shader loaded | facet glints OFF"
        : "Glint shader loaded | controls ready";
    auto* shaderLabel = getChild<LLTextBox>("legacy_shader_status");
    if (shaderLabel->getText() != shaderStatus) shaderLabel->setText(shaderStatus);
    const std::string status = llformat("%u registered materials | %s | local viewer effect",
        static_cast<U32>(AurexaGem::materials().size()), AurexaGem::enabled() ? "ON" : "OFF");
    auto* label = getChild<LLTextBox>("gem_status");
    if (label->getText() != status) label->setText(status);
    LLFloater::draw();
}

// Creator workbench: reuse permission-aware viewer tools for world edits.
#include "llfloateraurexa.h"
#include "llaurexacreatorpolicy.h"
#include "llinventorypanel.h"
#include "llinventorybridge.h"
#include "llfolderviewmodelinventory.h"
#include "llfolderviewitem.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "lltexteditor.h"
#include "llselectmgr.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llmanip.h"
#include "llviewertexture.h"
#include "llfloatertools.h"
#include "llmaterialeditor.h"
#include "llagentcamera.h"
#include "llviewercamera.h"
#include "llsdutil_math.h"
#include "llviewerwindow.h"
#include <sstream>
#include <set>

namespace {
struct CreatorPage { const char* title; const char* help; std::array<const char*,4> actions; };
const CreatorPage creatorPages[] = {
 {"Creator Workspace", "Choose a workspace preset below. Save captures positions of the supported open tools; Restore previous reverses the most recent layout change.", {"Apply layout", "Save layout", "Restore previous", "Open inventory"}},
 {"Material Studio", "Select an editable object or faces in the world. Surface controls edit textures, tint, repeats and transparency. PBR editor opens the native permission-aware material editor.", {"Surface controls", "PBR editor", "Lighting presets", "Inspect selection"}},
 {"Precision Build", "Select objects in the world. Use numeric transforms or preview centre alignment / even spacing below. Batch alignment supports editable, movable whole objects in one region; attachments and individual linked parts are excluded.", {"Transform controls", "Grid options", "Preview alignment", "Apply alignment"}},
 {"Outfit Workshop", "Use Wearing to inspect attachments and clothing layers, add or remove items, and save outfits. Right-click items for Add or Wear; drag them between folders to organize.", {"Outfits & wearing", "Open inventory", "Animation override", "Capture inventory"}},
 {"Camera & Photo Studio", "Camera Mode brings framing, posing, focus, grids, lighting, effects and PNG exports into one studio. Camera scenes stay local to their original region.", {"Snapshot", "Lighting presets", "Camera controls", "Graphics & exposure"}},
 {"Camera Bookmarks", "Name a bookmark below. Save records camera position, focus and field of view. Recall works within 256 metres of its focus; motion and bone/object tracking remain in Camera motion.", {"Save camera", "Recall camera", "Delete camera", "Motion & tracking"}},
 {"Packaging Assistant", "Select a product folder or items in Aelo Inventory, then Capture inventory. Audit checks direct folder contents only. Missing instructions, landmark and image are suggestions, not mandatory requirements.", {"Capture inventory", "Audit package", "Open selected", "Open packer"}},
 {"Permission Inspector", "Capture inventory to inspect current and next-owner permissions. An object's internal contents may further restrict it. These checks never change permissions or certify a product for sale.", {"Capture inventory", "Audit permissions", "Inspect world", "Open selected"}},
 {"Batch Rename", "Capture up to 100 inventory items. Pattern supports {name} and {n}, for example Aelo Ring - {n}. Preview locks the target IDs and old names; Apply rechecks eligibility and skips anything changed meanwhile.", {"Capture inventory", "Preview names", "Apply preview", "Open inventory"}},
 {"Inventory Collections", "Local named collections keep original folders intact. Capture items, enter a collection name and Add. Select a collection to load it; select a row then Remove to remove only that reference.", {"Capture inventory", "Add to collection", "Remove selected", "Open selected"}},
 {"Performance Inspector", "Select world objects and Inspect. Counts cover selected objects only, at their currently loaded detail level. Texture dimensions cover resident base-color textures, not every PBR map or download size.", {"Inspect world", "Graphics options", "Surface controls", "Open inventory"}},
 {"Upload Preflight", "Use the upload buttons below to open native file selection and preview. Review dimensions, mesh LODs, physics, permissions and the quoted cost there before uploading. Opening this page does not upload or charge anything.", {"", "", "", ""}},
 {"Product Workbench", "Keep your product selection together: capture its inventory, audit the package, inspect the rezzed object and take a product photo. Use a named collection to retain the project between sessions.", {"Capture inventory", "Audit package", "Inspect world", "Snapshot"}},
 {"Material & Lighting Bench", "Compare a rezzed or attached product under daylight, golden hour, night or your saved studio skies using Lighting presets. Exposure and camera bookmarks help make comparisons consistent.", {"Lighting presets", "Graphics & exposure", "PBR editor", "Camera bookmarks"}}
};
const char* creatorSteps[] = {
 "1. Choose Building, Outfits or Photography from the saved-layout menu.\n2. Click Apply layout to open and arrange the tools.\n3. Move the windows where you like, name the layout, then Save layout.",
 "1. Right-click an object in the world and choose Edit; select a face if needed.\n2. Open Surface controls for textures, or PBR editor for materials.\n3. Use Lighting presets to check the result under a different sky.",
 "1. Select editable whole objects in the world (not linked parts or attachments).\n2. Choose an axis, then Preview alignment to see the proposed moves.\n3. Read the preview before Apply alignment. Numeric transforms opens Build.",
 "1. Open Outfits & wearing to see what your avatar has on.\n2. Use Inventory to find clothes and add them to your outfit.\n3. Save the outfit in the appearance window; use AO for animation settings.",
 "1. Open Camera controls to frame your product.\n2. Choose Lighting presets; adjust Graphics & exposure if needed.\n3. Open Snapshot to choose image size and save your photo.",
 "1. Position your camera and enter a bookmark name below.\n2. Save camera remembers the view, focus and field of view.\n3. Choose a saved bookmark and Recall camera while near the same location.",
 "1. Open Inventory and select your product folder or items.\n2. Return here and click Use selected items, then Audit package.\n3. Read the audit below, or Open packer to copy products into an unpacker.",
 "1. Select items or a folder in Inventory, then click Use selected items.\n2. Audit permissions shows your rights and the next owner's rights.\n3. Review the results below. This tool does not change permissions.",
 "1. Select up to 100 inventory items, then click Use selected items.\n2. Enter a pattern: {name} keeps the old name; {n} adds a number.\n3. Preview names, check the list, then Apply preview to rename eligible items.",
 "1. Select inventory items, return here and click Use selected items.\n2. Enter a collection name, then Add to collection. Original folders stay put.\n3. Choose a saved collection to browse it; Remove selected removes a reference.",
 "1. Select your product in the world, then Inspect world.\n2. Read its loaded triangle counts and base-texture sizes below.\n3. Use Surface controls or Graphics options to investigate. This is not land impact.",
 "1. Choose the file type below, then choose a file from your computer.\n2. Review the native upload window, including permissions and the quoted cost.\n3. Confirm there only when ready. Opening a file picker does not upload it.",
 "1. Select a product folder in Inventory, then click Use selected items.\n2. Audit package checks the direct contents; Inspect world checks selected objects.\n3. Open Snapshot for a product photo. Save item groups under Collections.",
 "1. Select your product in the world and open Lighting presets.\n2. Compare skies; use Graphics & exposure to adjust the view.\n3. Open PBR editor to change materials, or Camera bookmarks to save a view."
};
const std::array<const char*,4> creatorActionHelp[] = {
 {{"Open the tools in the chosen arrangement.", "Remember current supported tool positions.", "Undo the last layout change this session.", "Browse your inventory and creator folders."}},
 {{"Edit textures, tint, repeats and transparency.", "Edit PBR materials on permitted faces.", "Try another sky or your saved studio lighting.", "Read geometry and texture information."}},
 {{"Open numeric position, rotation and size.", "Set snapping and grid options.", "Calculate moves without changing objects.", "Move the eligible objects in the preview."}},
 {{"Manage worn items and save an outfit.", "Browse items to wear or add to an outfit.", "Manage animation sets and stands.", "Bring selected inventory into the list below."}},
 {{"Choose resolution and save a product image.", "Change the sky and lighting.", "Position and rotate the camera.", "Adjust the viewer look and exposure."}},
 {{"Remember the current camera view.", "Return to a saved nearby camera view.", "Remove only the named camera bookmark.", "Open smooth motion and tracking controls."}},
 {{"Read your current inventory selection.", "Check direct contents and packaging hints.", "Find the selected list row in Inventory.", "Copy products into a rezzed unpacker after reviewing the packing list."}},
 {{"Read your current inventory selection.", "Report owner and next-owner rights.", "Inspect selected world objects.", "Browse the selected inventory list row."}},
 {{"Read up to 100 selected inventory items.", "Show old and proposed names; no changes yet.", "Send the eligible, previewed rename requests.", "Select the items you want to rename."}},
 {{"Read your current inventory selection.", "Save references under the name above.", "Remove a reference, not the actual item.", "Browse the selected inventory list row."}},
 {{"Inspect selected objects at loaded detail.", "Open viewer graphics and quality options.", "Open the native texture editing controls.", "Browse your product inventory."}},
 {{"Choose an image file for native upload.", "Choose a mesh and review LODs and physics.", "Choose an audio file for native upload.", "Choose an animation for native upload."}},
 {{"Read your product inventory selection.", "Review direct contents and missing extras.", "Inspect the selected rezzed product.", "Open photo resolution and save options."}},
 {{"Compare your product under different skies.", "Adjust exposure and the graphics look.", "Edit materials on permitted object faces.", "Save and recall nearby camera views."}}
};
const char* creatorWindows[] = {"aelo_inventory_flow", "aelo_outfits", "build", "camera", "snapshot", "aurexa_environment", "aurexa_camera_motion", "aurexa_graphics", "aelo_photo_studio", "aelo_bulk_mesh"};
std::string permissionText(U32 mask) {
 return std::string(mask & PERM_COPY ? "Copy " : "No-copy ") + (mask & PERM_MODIFY ? "Modify " : "No-modify ") + (mask & PERM_TRANSFER ? "Transfer" : "No-transfer");
}
void creatorBuild(const char* panel) {
 if (auto* f=LLFloaterReg::showTypedInstance<LLFloaterTools>("build", LLSD(panel))) { f->setTool(LLSD("Edit")); }
}
LLSD creatorData() { return gSavedPerAccountSettings.getLLSD("AurexaCreatorData"); }
std::string creatorName(LLFloater* f) {
 std::string name=f->getChild<LLLineEditor>("project_name")->getText(); LLStringUtil::trim(name); return name;
}
}

bool LLFloaterAurexaCreator::postBuild()
{
 LLPanelRPRigPreview::addTab(*getChild<LLTabContainer>("creator_tabs"));
 AeloPackaging::Panel::addTab(*getChild<LLTabContainer>("creator_tabs"));
 getChild<LLTabContainer>("creator_tabs")->setCommitCallback([this](LLUICtrl*,const LLSD&){if(getChild<LLTabContainer>("creator_tabs")->getCurrentPanelIndex()==1)AeloBulkMesh::mount(getChild<LLPanel>("creator_mesh_host"));});
 getChild<LLButton>("upload_bulk_mesh")->setClickedCallback([](LLUICtrl*,const LLSD&){AeloBulkMesh::open();});

 getChild<LLButton>("all_tools")->setClickedCallback([this](LLUICtrl*,const LLSD&){gallery();});
 getChild<LLLineEditor>("tool_search")->setKeystrokeCallback([this](LLLineEditor*,void*){gallery();},nullptr);
 getChild<LLComboBox>("tool_category")->setValue(LLSD("all"));getChild<LLComboBox>("tool_category")->setCommitCallback([this](LLUICtrl*,const LLSD&){gallery();});
 getChild<LLCheckBoxCtrl>("tools_favorites")->setCommitCallback([this](LLUICtrl*,const LLSD&){gallery();});
 for(S32 i=0;i<14;++i)getChild<LLButton>("tool_star_"+std::to_string(i))->setClickedCallback([this,i](LLUICtrl*,const LLSD&){LLSD favorites=gSavedPerAccountSettings.getLLSD("AurexaCreatorFavorites");const auto key=std::to_string(i);favorites[key]=!favorites[key].asBoolean();gSavedPerAccountSettings.setLLSD("AurexaCreatorFavorites",favorites);gallery();});
 for (S32 i=0;i<14;++i) getChild<LLButton>("page_"+std::to_string(i))->setClickedCallback([this,i](LLUICtrl*,const LLSD&){page(i);});
 for (S32 i=0;i<4;++i) getChild<LLButton>("action_"+std::to_string(i))->setClickedCallback([this,i](LLUICtrl*,const LLSD&){action(i);});
 getChild<LLScrollListCtrl>("items")->setDoubleClickCallback([this](){openItem();});
 getChild<LLComboBox>("alignment")->setCommitCallback([this](LLUICtrl*,const LLSD&){mAlignment=LLSD();getChild<LLButton>("action_3")->setEnabled(false);});
 getChild<LLComboBox>("saved_names")->setCommitCallback([this](LLUICtrl* c,const LLSD&){
    getChild<LLLineEditor>("project_name")->setText(c->getValue().asString());
    if(mPage==9) collection(3);
 });
 getChild<LLLineEditor>("pattern")->setKeystrokeCallback([this](LLLineEditor*,void*) {mRename.clear();getChild<LLButton>("action_2")->setEnabled(false);},nullptr);
 page(0);gallery(); return true;
}
void LLFloaterAurexaCreator::onOpen(const LLSD& key)
{
 LLFloater::onOpen(key);
 if(mAccount!=gAgent.getID()) {mItems.clear();mRename.clear();mLayoutBefore=LLSD();mAccount=gAgent.getID();listItems(mItems);}
 if(gViewerWindow)reshape(llmin(980,llmax(600,gViewerWindow->getWindowWidthScaled()-24)),llmin(780,llmax(420,gViewerWindow->getWindowHeightScaled()-48)));
 if(gFloaterView) gFloaterView->adjustToFitScreen(this,false);
 gallery();if(key.asString()=="mesh"){getChild<LLTabContainer>("creator_tabs")->selectTab(1);AeloBulkMesh::mount(getChild<LLPanel>("creator_mesh_host"));}
 if(key.asString()=="packaging" && gSavedSettings.getBOOL("AeloPackagingAssistant")) getChild<LLTabContainer>("creator_tabs")->selectTabByName("aelo_packaging");
 if(key.asString()=="rig_preview" && gSavedSettings.getBOOL("AeloRigPreviewEnabled")) getChild<LLTabContainer>("creator_tabs")->selectTabByName("rprigpreview");
}
void LLFloaterAurexaCreator::report(const std::string& text) { getChild<LLTextEditor>("report")->setText(text); }
void LLFloaterAurexaCreator::gallery(){
 getChild<LLView>("creator_detail")->setVisible(false);getChild<LLView>("creator_gallery")->setVisible(true);
 std::string search=getChild<LLLineEditor>("tool_search")->getText();LLStringUtil::toLower(search);
 const auto category=getChild<LLComboBox>("tool_category")->getValue().asString();const bool only=getChild<LLCheckBoxCtrl>("tools_favorites")->getValue().asBoolean();
 const LLSD favorites=gSavedPerAccountSettings.getLLSD("AurexaCreatorFavorites");const char* groups[]={"build","build","build","products","preview","preview","products","products","products","products","preview","products","products","preview"};std::vector<S32> visible;
 for(S32 i=0;i<14;++i){std::string hay=std::string(creatorPages[i].title)+" "+creatorPages[i].help;LLStringUtil::toLower(hay);const bool favorite=favorites[std::to_string(i)].asBoolean();const bool show=(!only||favorite)&&(category=="all"||category==groups[i])&&(search.empty()||hay.find(search)!=std::string::npos);getChild<LLView>("tool_card_"+std::to_string(i))->setVisible(show);getChild<LLButton>("tool_star_"+std::to_string(i))->setLabel(favorite?std::string("★"):std::string("☆"));if(show)visible.push_back(i);}
 const S32 height=llmax(500,S32((visible.size()+3)/4)*152);getChild<LLView>("tool_cards")->reshape(896,height);
 for(S32 j=0;j<S32(visible.size());++j)getChild<LLView>("tool_card_"+std::to_string(visible[j]))->setOrigin((j%4)*224,height-(j/4)*152-140);
 getChild<LLTextBox>("gallery_hint")->setText(visible.empty()?std::string("No matching tools. Clear your search or turn off Favorites only."):std::string("Choose a tool. Each workspace includes a short guide and clear next steps."));
}
void LLFloaterAurexaCreator::page(S32 index)
{
 if(index==4){setVisible(false);LLFloaterReg::showInstance("aelo_photo_studio",LLSD("camera"));return;}

 getChild<LLView>("creator_gallery")->setVisible(false);getChild<LLView>("creator_detail")->setVisible(true);
 mPage=llclamp(index,0,13); const auto& p=creatorPages[mPage];
 getChild<LLTextBox>("heading")->setText(std::string(p.title));
 getChild<LLTextBox>("help")->setText(std::string(creatorSteps[mPage]));
 getChild<LLTextBox>("help")->setToolTip(std::string(p.help));
 for(S32 i=0;i<14;++i)getChild<LLButton>("page_"+std::to_string(i))->setToggleState(i==mPage);
 for(S32 i=0;i<4;++i) { auto* b=getChild<LLButton>("action_"+std::to_string(i));b->setLabel(std::string(p.actions[i])=="Capture inventory" ? "Use selected items" : p.actions[i]);b->setToolTip(std::string(creatorActionHelp[mPage][i]));b->setVisible(mPage!=11);b->setEnabled(true); }
 for(S32 i=0;i<4;++i) getChild<LLTextBox>("action_help_"+std::to_string(i))->setText(std::string(creatorActionHelp[mPage][i]));
 const bool inventoryPage=mPage==3||mPage==6||mPage==7||mPage==8||mPage==9||mPage==12;
 getChild<LLView>("items")->setVisible(inventoryPage);
 getChild<LLView>("selection_label")->setVisible(inventoryPage);
 getChild<LLView>("report_label")->setShape(LLRect(24,700-(inventoryPage?554:420),936,700-(inventoryPage?574:440)));
 getChild<LLView>("report")->setShape(LLRect(24,700-(inventoryPage?578:444),936,22));
 getChild<LLTextBox>("name_label")->setText(std::string(mPage==0?"Layout name":mPage==5?"Camera name":"Collection name"));
 getChild<LLComboBox>("saved_names")->setLabel(std::string(mPage==0?"Choose a layout...":mPage==5?"Saved cameras...":"Saved collections..."));
 getChild<LLButton>("action_2")->setEnabled(mPage!=8 || !mRename.empty());
 getChild<LLButton>("action_3")->setEnabled(mPage!=2 || mAlignment.isArray());
 getChild<LLView>("alignment")->setVisible(mPage==2);
 getChild<LLView>("photo_guides")->setVisible(mPage==4);
 for(const char* n:{"upload_image","upload_model","upload_bulk_mesh","upload_sound","upload_animation"})getChild<LLView>(n)->setVisible(mPage==11);
 const bool named=mPage==0||mPage==5||mPage==9;
 for(const char* n:{"project_name","name_label","saved_names"})getChild<LLView>(n)->setVisible(named);
 getChild<LLView>("pattern")->setVisible(mPage==8);getChild<LLView>("pattern_label")->setVisible(mPage==8);
 auto* names=getChild<LLComboBox>("saved_names");names->removeall();
 if(named) {
    const LLSD data=creatorData()[mPage==0?"layouts":mPage==5?"cameras":"collections"];
    for(auto i=data.beginMap();i!=data.endMap();++i)names->add(i->first,LLSD(i->first));
    if(mPage==0) for(const char* n:{"Building","Outfits","Photography"})if(!data.has(n))names->add(n,LLSD(n));
 }
 report(std::string("Start with step 1 above. Results and previews appear here.\n\nAbout this tool: ")+p.help);
}
void LLFloaterAurexaCreator::listItems(const std::vector<LLUUID>& ids)
{
 auto* list=getChild<LLScrollListCtrl>("items");list->deleteAllItems();
 for(const auto& id:ids) {
    auto* obj=gInventory.getObject(id);LLSD row;row["value"]=id;
    row["columns"][0]["column"]="name";row["columns"][0]["value"]=obj?obj->getName():"Unavailable inventory reference";
    row["columns"][1]["column"]="detail";row["columns"][1]["value"]=gInventory.getCategory(id)?"Folder":gInventory.getItem(id)?LLAssetType::lookupHumanReadable(gInventory.getItem(id)->getActualType()):"Missing";
    list->addElement(row);
 }
 getChild<LLTextBox>("selection_label")->setText(std::to_string(ids.size())+" selected inventory items / folders - double-click a row to browse");
}
void LLFloaterAurexaCreator::captureInventory()
{
 mItems.clear();mRename.clear();
 mItems=LLFloaterAeloInventoryFlow::chosen();
 if(mItems.size()>100) {mItems.clear();report("Select no more than 100 items or folders at a time. Nothing captured.");return;}
 listItems(mItems);getChild<LLButton>("action_2")->setEnabled(mPage!=8);
 report(mItems.empty()?"Select items or a product folder in Aelo Inventory first, then Capture inventory.":std::to_string(mItems.size())+" inventory references captured. Existing folders are unchanged.");
}
void LLFloaterAurexaCreator::openItem()
{
 auto* row=getChild<LLScrollListCtrl>("items")->getFirstSelected();if(!row){report("Select a row first.");return;}
 const LLUUID id=row->getUUID();
 if(gInventory.getCategory(id)) {LLSD key;key["folder"]=id;LLFloaterReg::showInstance("aelo_inventory_flow",key);}
 else if(auto* item=gInventory.getItem(id)) {
    LLFloaterAeloInventoryFlow::reveal(item->getUUID());
 } else report("This inventory reference is unavailable. It may have been deleted or not fetched yet.");
}
void LLFloaterAurexaCreator::inspectInventory(bool packaging)
{
 if(mItems.empty()){report("Capture inventory first.");return;}
 std::set<LLUUID> ids; std::ostringstream out; bool incomplete=false;
 for(const auto& id:mItems) {
    if(gInventory.getCategory(id)) {
        if(!gInventory.isCategoryComplete(id)){incomplete=true;LLInventoryModelBackgroundFetch::instance().start(id,false);}
        LLInventoryModel::cat_array_t* cats=nullptr;LLInventoryModel::item_array_t* items=nullptr;
        gInventory.getDirectDescendentsOf(id,cats,items);
        if(cats && !cats->empty())out<<"Subfolders excluded from this audit: "<<cats->size()<<"\n";
        if(items)for(auto& item:*items)ids.insert(item->getUUID());
    } else ids.insert(id);
 }
 if(ids.size()>500){report("This audit is limited to 500 direct items. Select a smaller product folder.");return;}
 S32 products=0,notes=0,landmarks=0,images=0,links=0;std::set<U32> masks;
 for(const auto& id:ids) {
    auto* item=gInventory.getItem(id);if(!item||!item->isFinished()){incomplete=true;continue;}
    if(item->getIsLinkType()){++links;out<<item->getName()<<": link reference; target permissions not audited\n";continue;}
    const auto type=item->getActualType();
    products+=type==LLAssetType::AT_OBJECT||type==LLAssetType::AT_CLOTHING||type==LLAssetType::AT_BODYPART;
    notes+=type==LLAssetType::AT_NOTECARD;landmarks+=type==LLAssetType::AT_LANDMARK;
    images+=type==LLAssetType::AT_TEXTURE;
    const auto& perms=item->getPermissions();masks.insert(perms.getMaskNextOwner() & (PERM_COPY|PERM_MODIFY|PERM_TRANSFER));
    out<<item->getName()<<"\n  Current: "<<permissionText(perms.getMaskOwner())<<"\n  Next owner: "<<permissionText(perms.getMaskNextOwner())<<"\n";
    if(!(perms.getMaskOwner()&PERM_TRANSFER))out<<"  Cannot transfer this item with current owner permissions.\n";
 }
 std::ostringstream summary;
 if(incomplete)summary<<"INCOMPLETE: fetching inventory. Run the audit again after it loads.\n\n";
 summary<<ids.size()<<" direct items reviewed. "<<links<<" link references.\n";
 if(masks.size()>1)summary<<"Mixed next-owner permission settings: review whether this is intentional.\n";
 if(packaging) summary<<"Product items: "<<products<<" | Notecards: "<<notes<<" | Landmarks: "<<landmarks<<" | Images: "<<images<<"\n"
    <<(!products?"No object or wearable found; check your product type.\n":"")<<(!notes?"Consider adding instructions.\n":"")<<(!landmarks?"Optional: include a store landmark.\n":"")<<(!images?"Optional: include a preview image.\n":"");
 summary<<"Object contents can impose additional restrictions. No permissions were changed.\n\n"<<out.str();report(summary.str());
}
void LLFloaterAurexaCreator::inspectWorld()
{
 auto selection=LLSelectMgr::getInstance()->getSelection();std::ostringstream out;U64 triangles=0,pixels=0;S32 count=0,unknown=0;std::set<LLUUID> textures;
 for(auto it=selection->begin();it!=selection->end();++it) {
    auto* node=*it;auto* obj=node->getObject();if(!obj)continue;
    if(++count>500){report("Select no more than 500 world objects for inspection.");return;}
    const U32 tris=obj->getTriangleCount();triangles+=tris;
    out<<(node->mValid?node->mName:std::string("Object details pending"))<<": "<<tris<<" loaded triangles, "<<S32(obj->getNumTEs())<<" faces\n";
    if(node->mValid&&node->mPermissions)out<<"  Next owner: "<<permissionText(node->mPermissions->getMaskNextOwner())<<"\n";
    for(S32 face=0;face<obj->getNumTEs();++face) if(auto* tex=obj->getTEImage(static_cast<U8>(face))) if(textures.insert(tex->getID()).second) {
        const S32 w=tex->getFullWidth(),h=tex->getFullHeight();
        if(w<=0||h<=0)++unknown;else {pixels+=static_cast<U64>(w)*static_cast<U64>(h);if(w>=2048||h>=2048)out<<"  Large base texture: "<<w<<" x "<<h<<" (check whether this resolution is needed).\n";}
    }
 }
 std::ostringstream summary;summary<<count<<" selected objects | "<<triangles<<" currently loaded triangles\n"<<textures.size()<<" unique base textures | "<<pixels<<" full-resolution pixels | "<<unknown<<" dimensions unavailable\nNot a land-impact calculation; linked children are included only if selected.\n\n"<<out.str();report(count?summary.str():"Select a rezzed or attached object in the world first.");
}
void LLFloaterAurexaCreator::previewNames()
{
 mRename.clear();std::string pattern=getChild<LLLineEditor>("pattern")->getText();LLStringUtil::trim(pattern);
 auto* panel=LLFloaterAeloInventoryFlow::rules();
 if(!panel){report("Your inventory is still loading. Try again in a moment.");return;}
 if(mItems.empty()){report("Capture items first.");return;}
 if(pattern.empty()){report("Enter a rename pattern first.");return;}
 std::ostringstream out;S32 n=0;
 for(const auto& id:mItems) {
    auto* item=gInventory.getItem(id);if(!item||item->getIsLinkType()||!gInventory.isObjectDescendentOf(id,gInventory.getRootFolderID())){out<<"Skipped folder, link or non-owned inventory reference.\n";continue;}
    LLItemBridge bridge(panel,panel->getRootFolder(),id);if(!bridge.isItemRenameable()){out<<"Skipped: "<<item->getName()<<" (not renameable).\n";continue;}
    std::string after=AurexaCreatorPolicy::rename(pattern,item->getName(),++n);
    if(!AurexaCreatorPolicy::validName(after)){out<<"Skipped: generated name exceeds 63 UTF-8 bytes or is empty.\n";continue;}
    if(after==item->getName())continue;
    mRename.push_back({id,item->getName(),after});out<<item->getName()<<"  ->  "<<after<<"\n";
 }
 report("PREVIEW ONLY - "+std::to_string(mRename.size())+" renames. Click Apply preview to request these changes.\n\n"+out.str());getChild<LLButton>("action_2")->setEnabled(!mRename.empty());
}
void LLFloaterAurexaCreator::applyNames()
{
 auto* panel=LLFloaterAeloInventoryFlow::rules();if(!panel){report("Your inventory is still loading. Try again in a moment.");return;}
 S32 sent=0,skipped=0;
 for(const auto& entry:mRename){auto* item=gInventory.getItem(entry.id);LLItemBridge bridge(panel,panel->getRootFolder(),entry.id);
    if(!item||item->getName()!=entry.before||item->getIsLinkType()||!bridge.isItemRenameable()){++skipped;continue;}
    bridge.renameItem(entry.after);++sent;
 }
 mRename.clear();getChild<LLButton>("action_2")->setEnabled(false);report(std::to_string(sent)+" rename requests sent; "+std::to_string(skipped)+" skipped because they changed or are no longer eligible. Server completion is asynchronous; check inventory before distributing.");
}
void LLFloaterAurexaCreator::collection(S32 operation)
{
 const std::string name=creatorName(this);if(name.empty()){report("Enter a collection name or select a saved collection.");return;}
 LLSD data=creatorData();LLSD& collections=data["collections"];LLSD& entries=collections[name];
 std::set<LLUUID> ids;for(auto i=entries.beginArray();i!=entries.endArray();++i)ids.insert(i->asUUID());
 if(operation==1){if(mItems.empty()){report("Capture inventory first.");return;}ids.insert(mItems.begin(),mItems.end());}
 if(operation==2){auto* row=getChild<LLScrollListCtrl>("items")->getFirstSelected();if(!row){report("Select a collection row to remove.");return;}ids.erase(row->getUUID());}
 if(ids.size()>500||collections.size()>100){report("Limit: 100 collections with up to 500 references each.");return;}
 if(operation!=3){entries=LLSD::emptyArray();for(const auto& id:ids)entries.append(id);gSavedPerAccountSettings.setLLSD("AurexaCreatorData",data);}
 mItems.assign(ids.begin(),ids.end());listItems(mItems);page(9);report(std::to_string(ids.size())+" references in "+name+". Original inventory unchanged. Names such as Work in progress or Ready to sell can be used as project tags.");
}
void LLFloaterAurexaCreator::camera(S32 operation)
{
 const std::string name=creatorName(this);if(name.empty()){report("Name the camera bookmark first.");return;}
 LLSD data=creatorData();auto& cameras=data["cameras"];
 if(operation==0){if(cameras.size()>=100&&!cameras.has(name)){report("Limit: 100 camera bookmarks.");return;}auto& c=cameras[name];c["position"]=ll_sd_from_vector3d(gAgentCamera.getCameraPositionGlobal());c["focus"]=ll_sd_from_vector3d(gAgentCamera.getFocusGlobal());c["fov"]=LLViewerCamera::getInstance()->getView();c["roll"]=gAgentCamera.getAurexaRoll();}
 if(operation==1){if(gAgentCamera.cameraMouselook() || gAgentCamera.isAurexaTracking()){report("Leave mouselook and stop camera tracking before recalling a fixed bookmark.");return;}if(!cameras.has(name)){report("No saved camera with that name.");return;}const auto& c=cameras[name];const LLVector3d focus=ll_vector3d_from_sd(c["focus"]);
    if(!AurexaCreatorPolicy::validCamera((focus-gAgent.getPositionGlobal()).length(),c["fov"].asReal()) || !ll_vector3d_from_sd(c["position"]).isFinite()){report("Return within 256 metres of this bookmark before recalling it.");return;}
    gAgentCamera.setFocusOnAvatar(false,false);
    gAgentCamera.setAurexaRoll(static_cast<F32>(c["roll"].asReal()));
    gAgentCamera.setCameraPosAndFocusGlobal(ll_vector3d_from_sd(c["position"]),focus,LLUUID::null);LLViewerCamera::getInstance()->setView(F32(c["fov"].asReal()));
 }
 if(operation==2)cameras.erase(name);
 gSavedPerAccountSettings.setLLSD("AurexaCreatorData",data);page(5);report(operation==0?"Camera bookmark saved.":operation==1?"Camera recalled. Active tracking may move the camera again; disable tracking for a fixed product shot.":"Camera bookmark deleted.");
}
void LLFloaterAurexaCreator::layout(S32 operation)
{
 auto capture=[](){LLSD result=LLSD::emptyMap();for(const char* n:creatorWindows)if(auto* f=LLFloaterReg::findInstance(n)){const auto rect=f->getRect();result[n]["left"]=rect.mLeft;result[n]["bottom"]=rect.mBottom;result[n]["visible"]=f->getVisible();}return result;};
 auto apply=[](const LLSD& positions){for(auto i=positions.beginMap();i!=positions.endMap();++i){auto* f=LLFloaterReg::findInstance(i->first);if(i->second["visible"].asBoolean())f=LLFloaterReg::showInstance(i->first);if(!f)continue;if(!i->second["visible"].asBoolean()){f->closeFloater();continue;}f->setOrigin(i->second["left"].asInteger(),i->second["bottom"].asInteger());if(gFloaterView)gFloaterView->adjustToFitScreen(f,false);}};
 if(operation==2){if(mLayoutBefore.isUndefined()){report("No previous layout captured this session.");return;}apply(mLayoutBefore);mLayoutBefore=LLSD();report("Previous supported tool positions restored.");return;}
 const std::string name=creatorName(this);if(name.empty()){report("Choose Building, Outfits or Photography, or enter a saved layout name.");return;}
 LLSD data=creatorData();auto& layouts=data["layouts"];
 if(operation==1){if(layouts.size()>=30&&!layouts.has(name)){report("Limit: 30 layouts.");return;}layouts[name]=capture();gSavedPerAccountSettings.setLLSD("AurexaCreatorData",data);page(0);report("Open-tool positions saved as "+name+".");return;}
 LLSD positions=layouts[name];
 if(positions.isUndefined()) {
    std::vector<std::string> windows;
    if(name=="Building")windows={"build","aelo_inventory_flow"};else if(name=="Outfits")windows={"aelo_outfits","aelo_inventory_flow"};else if(name=="Photography")windows={"aelo_photo_studio"};else{report("No layout saved with that name.");return;}
    const S32 width=gFloaterView?gFloaterView->getRect().getWidth():1280;
    const S32 height=gFloaterView?gFloaterView->getRect().getHeight():720;
    for(size_t i=0;i<windows.size();++i){auto* f=LLFloaterReg::getInstance(windows[i]);if(!f)continue;positions[windows[i]]["left"]=i==1?llmax(16,width-f->getRect().getWidth()-16):16;positions[windows[i]]["bottom"]=name=="Photography"&&i==0?80:llmax(80,height-f->getRect().getHeight()-32);positions[windows[i]]["visible"]=true;}
 }
 mLayoutBefore=capture();for(auto i=positions.beginMap();i!=positions.endMap();++i)if(!mLayoutBefore.has(i->first))mLayoutBefore[i->first]["visible"]=false;
 apply(positions);report("Layout applied. Existing tools remain available. Save after arranging them to your preference.");
}
void LLFloaterAurexaCreator::action(S32 n)
{
 if(mAccount!=gAgent.getID()){mItems.clear();mRename.clear();mAlignment=LLSD();mLayoutBefore=LLSD();mAccount=gAgent.getID();listItems(mItems);}
 if(!gAgent.getRegion()||gAgent.getID().isNull()){report("Log in and wait for the region to load first.");return;}
 auto show=[](const char* name){LLFloaterReg::showInstance(name);};
 auto material=[this](){if(LLMaterialEditor::canModifyObjectsMaterial())LLMaterialEditor::loadLive();else report("Select editable object faces with supported material permissions first.");};
 switch(mPage){
 case 0:if(n<3)layout(n);else show("aelo_inventory_flow");break;
 case 1:if(n==0)creatorBuild("Texture");else if(n==1)material();else if(n==2)show("aurexa_environment");else inspectWorld();break;
 case 2:if(n==0)creatorBuild("Object");else if(n==1)show("build_options");else alignObjects(n==3);break;
 case 3:if(n==0)show("appearance");else if(n==1)show("aelo_inventory_flow");else if(n==2)show("aurexa_ao");else captureInventory();break;
 case 4:LLFloaterReg::showInstance("aelo_photo_studio",LLSD(n==0?"camera":n==1?"lighting":n==2?"effects":"output"));break;
 case 5:if(n<3)camera(n);else show("aurexa_camera_motion");break;
 case 6:if(n==0)captureInventory();else if(n==1)inspectInventory(true);else if(n==2)openItem();else show("aurexa_packer");break;
 case 7:if(n==0)captureInventory();else if(n==1)inspectInventory(false);else if(n==2)inspectWorld();else openItem();break;
 case 8:if(n==0)captureInventory();else if(n==1)previewNames();else if(n==2)applyNames();else show("aelo_inventory_flow");break;
 case 9:if(n==0)captureInventory();else if(n<3)collection(n);else openItem();break;
 case 10:if(n==0)inspectWorld();else if(n==1)show("aurexa_graphics");else if(n==2)creatorBuild("Texture");else show("aelo_inventory_flow");break;
 case 12:if(n==0)captureInventory();else if(n==1)inspectInventory(true);else if(n==2)inspectWorld();else LLFloaterReg::showInstance("aelo_photo_studio",LLSD("output"));break;
 case 13:if(n==0)show("aurexa_environment");else if(n==1)show("aurexa_graphics");else if(n==2)material();else page(5);break;
 default:break;
 }
}

void LLFloaterAurexaCreator::alignObjects(bool apply)
{
 auto* mgr=LLSelectMgr::getInstance();auto selection=mgr->getSelection();
 if(gSavedSettings.getBOOL("EditLinkedParts") || mgr->getTEMode()){report("Turn off Edit linked parts and face-selection mode before aligning whole objects.");return;}
 std::vector<LLViewerObject*> objects;
 LLViewerRegion* region=nullptr;
 for(auto it=selection->root_begin();it!=selection->root_end();++it) {
    auto* node=*it;auto* object=node->getObject();
    if(!object || !node->mValid || node->mIndividualSelection || object->isAttachment() ||
       object->getRootEdit()!=object || !object->permMove() || !object->permModify() ||
       !mgr->selectGetRootsNonPermanentEnforced() || (region && region!=object->getRegion())) {
        mAlignment=LLSD();getChild<LLButton>("action_3")->setEnabled(false);report("Select complete, editable and movable objects in one region. Locked, permanent, attached or individual linked parts cannot be batch-aligned.");return;
    }
    region=object->getRegion();objects.push_back(object);
 }
 if(objects.size()<2 || objects.size()>100){report("Select between 2 and 100 whole objects.");return;}
 if(!apply) {
    const S32 mode=llclamp(getChild<LLComboBox>("alignment")->getValue().asInteger(),0,5);const S32 axis=mode%3;
    std::sort(objects.begin(),objects.end(),[axis](LLViewerObject* a,LLViewerObject* b){const F32 x=a->getPositionEdit().mV[axis],y=b->getPositionEdit().mV[axis];return x==y?a->getID()<b->getID():x<y;});
    std::vector<float> coordinates;for(auto* object:objects)coordinates.push_back(object->getPositionEdit().mV[axis]);
    const auto aligned=AurexaCreatorPolicy::aligned(coordinates,mode>=3);
    mAlignment=LLSD::emptyArray();std::ostringstream out;
    for(size_t i=0;i<objects.size();++i){auto* object=objects[i];const LLVector3 before=object->getPositionEdit();LLVector3 after=before;
        after.mV[axis]=aligned[i];
        LLSD entry;entry["id"]=object->getID();entry["region"]=object->getRegion()->getRegionID();entry["before"]=ll_sd_from_vector3(before);entry["after"]=ll_sd_from_vector3(after);mAlignment.append(entry);
        out<<object->getID()<<": "<<before.mV[axis]<<" -> "<<after.mV[axis]<<" metres\n";
    }
    getChild<LLButton>("action_3")->setEnabled(true);report("PREVIEW ONLY. Alignment uses object centres; spacing does not account for object widths. Apply sends position changes.\n\n"+out.str());return;
 }
 if(!mAlignment.isArray() || static_cast<size_t>(mAlignment.size())!=objects.size()){report("Preview the current selection first.");return;}
 for(auto entry_it=mAlignment.beginArray();entry_it!=mAlignment.endArray();++entry_it) {
    const auto& entry=*entry_it;
    auto* object=gObjectList.findObject(entry["id"].asUUID());
    if(!object || !object->getRegion() || object->getRegion()->getRegionID()!=entry["region"].asUUID() || std::find(objects.begin(),objects.end(),object)==objects.end() || (object->getPositionEdit()-ll_vector3_from_sd(entry["before"])).length()>.0001f){mAlignment=LLSD();getChild<LLButton>("action_3")->setEnabled(false);report("Selection or positions changed. Preview again before applying.");return;}
 }
 mgr->saveSelectedObjectTransform(SELECT_ACTION_TYPE_MOVE);
 for(auto entry_it=mAlignment.beginArray();entry_it!=mAlignment.endArray();++entry_it){const auto& entry=*entry_it;auto* object=gObjectList.findObject(entry["id"].asUUID());object->setPositionEdit(ll_vector3_from_sd(entry["after"]));LLManip::rebuild(object);}
 mgr->sendMultipleUpdate(UPD_POSITION);mgr->updateSelectionCenter();mAlignment=LLSD();getChild<LLButton>("action_3")->setEnabled(false);report("Alignment sent. The simulator applies its normal edit and movement rules.");
}
