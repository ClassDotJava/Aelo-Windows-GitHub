/** Aelo Edit profile window from the redesign. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraeloprofileedit.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h"
#include "llaelodecorationart.h"
#include "llaurexastickers.h"
#include "llaurexaglass.h"
#include "rpsocial.h"
#include "llagent.h"
#include "llaeloavatarportrait.h"
#include "lllineeditor.h"
#include "llavatariconctrl.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llinventory.h"
#include "lllocalcliprect.h"
#include "llpanel.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llsdutil.h"
#include "llsliderctrl.h"
#include "llstring.h"
#include "lltextbox.h"
#include "lltexteditor.h"
#include "lltexturectrl.h"
#include "lltooldraganddrop.h"
#include "llviewercontrol.h"
#include "llviewertexturelist.h"
#include <algorithm>
#include <cmath>
#include <array>
#include <tuple>
#include <memory>

namespace
{
constexpr S32 lookTiles = 12, stickerTiles = 12, slotCount = 8;
struct Slot { const char* kind; const char* title; const char* none; };
constexpr Slot slots[slotCount] = {
    {"border", "Avatar border", "No border"},
    {"banner", "Banner", "No banner"},
    {"card", "Card background", "Plain card"},
    {"frame", "Window frame", "No frame"},
    {"nametag", "Name tag", "Plain name tag"},
    {"font_effect", "Name effect", "Plain name"},
    {"text_effect", "Chat text effect", "Plain text"},
    {"chat", "Chat pack", "No chat pack"},
};
const char* const stickerCategories[] = {"owned", "favorites", "recent", "animated"};
const char* const stickerCategoryTitles[] = {"All mine", "Favourites", "Recent", "Animated"};
const char* const statusTitles[] = {"Available", "Away", "Do not disturb"};

// Profile fields are saved through the AgentProfile capability, as the older
// profile does.
void putProfile(const LLSD& data, std::function<void(bool)> done)
{
    const std::string cap = gAgent.getRegionCapability("AgentProfile");
    if (cap.empty())
    {
        if (done) done(false);
        return;
    }
    const auto avatar = gAgentID;
    LLCoros::instance().launch("aeloProfileEditPut", [cap, avatar, data, done]()
    {
        LLCore::HttpRequest::policy_t policy(LLCore::HttpRequest::DEFAULT_POLICY_ID);
        auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("aeloProfileEditPut", policy);
        auto request = std::make_shared<LLCore::HttpRequest>();
        auto options = std::make_shared<LLCore::HttpOptions>();
        options->setFollowRedirects(true);
        const LLSD result = adapter->putAndSuspend(request, cap + "/" + avatar.asString(), data, options, LLCore::HttpHeaders::ptr_t());
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        if (done) done(bool(status));
    });
}

LLColor4 avatarColor(const LLUUID& id)
{
    static const LLColor4 palette[] = {
        LLColor4(.478f, .612f, .776f, 1.f), LLColor4(.788f, .561f, .420f, 1.f), LLColor4(.561f, .702f, .541f, 1.f),
        LLColor4(.612f, .478f, .776f, 1.f), LLColor4(.776f, .627f, .478f, 1.f), LLColor4(.435f, .659f, .659f, 1.f)};
    return palette[id.mData[0] % 6];
}

std::string firstLetter(const std::string& name)
{
    if (name.empty()) return "?";
    size_t length = 1;
    if ((unsigned char)name[0] >= 0x80)
        while (length < name.size() && ((unsigned char)name[length] & 0xC0) == 0x80) ++length;
    auto out = name.substr(0, length);
    LLStringUtil::toUpper(out);
    return out;
}

// Splits text into lines no wider than width, at most maxLines.
std::vector<std::string> wrap(const std::string& text, S32 width, size_t maxLines)
{
    std::vector<std::string> lines;
    std::string line;
    for (size_t start = 0; start <= text.size() && lines.size() < maxLines;)
    {
        size_t end = text.find_first_of(" \n", start);
        if (end == std::string::npos) end = text.size();
        const std::string word = text.substr(start, end - start);
        const std::string next = line.empty() ? word : line + " " + word;
        if (!line.empty() && AeloRPDraw::textWidth(next, false) > width)
        {
            lines.push_back(line);
            line = word;
        }
        else line = next;
        if (end < text.size() && text[end] == '\n')
        {
            lines.push_back(line);
            line.clear();
        }
        start = end + 1;
    }
    if (!line.empty() && lines.size() < maxLines) lines.push_back(line);
    return lines;
}

LLButton* button(LLView* root, const std::string& name) { return root->getChild<LLButton>(name); }

// Turns the picked sticker by degrees, or straightens it.
void turnSticker(F64 degrees, bool straighten = false)
{
    const auto picked = AurexaStickers::selection();
    if (!picked.isMap()) return;
    F64 next = straighten ? 0. : picked["rotation"].asReal() + degrees;
    next = std::remainder(next, 360.);
    AurexaStickers::change(LLSD().with("rotation", llclamp(next, -180., 180.)));
}

// The preview card. Dragging a sticker captures the mouse to this view, so it
// passes the moves and the release on to the sticker editor.
class StickerStage final : public LLPanel
{
public:
    explicit StickerStage(const LLPanel::Params& p) : LLPanel(p) {}
    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (hasMouseCapture() && AurexaStickers::hover(this, x, y)) return true;
        return LLPanel::handleHover(x, y, mask);
    }
    bool handleMouseUp(S32 x, S32 y, MASK mask) override
    {
        if (!hasMouseCapture()) return LLPanel::handleMouseUp(x, y, mask);
        AurexaStickers::mouseUp(this);
        if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    void onMouseCaptureLost() override { AurexaStickers::mouseUp(this); }
    // The wheel turns the picked sticker while editing stickers.
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override
    {
        if (AurexaStickers::editing() && AurexaStickers::selection().isMap())
        {
            turnSticker(5. * clicks);
            return true;
        }
        return LLPanel::handleScrollWheel(x, y, clicks);
    }
};
}

LLFloaterAeloProfileEdit::~LLFloaterAeloProfileEdit()
{
    if (LLAvatarPropertiesProcessor::instanceExists())
        LLAvatarPropertiesProcessor::getInstance()->removeObserver(gAgentID, this);
}

bool LLFloaterAeloProfileEdit::postBuild()
{
    setBackgroundVisible(false);
    // Swap the layout's placeholder for the view that carries sticker drags.
    if (auto* placeholder = findChild<LLView>("preview_card"))
    {
        LLPanel::Params p;
        p.name("preview_card");
        p.rect(placeholder->getRect());
        p.mouse_opaque(false);
        p.background_visible(false);
        auto* stage = new StickerStage(p);
        removeChild(placeholder);
        delete placeholder;
        addChild(stage);
        sendChildToBack(stage);
    }
    for (auto* child : *getChildList())
        if (auto* control = dynamic_cast<LLButton*>(child); control && child->getName().rfind("llfloater_", 0) != 0)
            control->setLabel(LLStringUtil::null);
    for (const auto* tab : {"profile", "look", "stickers", "privacy"})
        button(this, std::string("tab_") + tab)->setClickedCallback([this, tab](LLUICtrl*, const LLSD&) { showTab(tab); });

    // Profile
    button(this, "p_choose")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (auto* open = mPicker.get())
        {
            open->setMinimized(false);
            open->setVisibleAndFrontmost(true);
            return;
        }
        auto* picker = new LLFloaterTexturePicker(this, mImage, LLUUID::null, mImage, false, false, "CHOOSE A PICTURE",
            PERM_NONE, PERM_NONE, false, nullptr, PICK_TEXTURE);
        mPicker = picker->getHandle();
        picker->setOnFloaterCommitCallback([this](LLTextureCtrl::ETexturePickOp op, LLPickerSource, const LLUUID& asset, const LLUUID&, const LLUUID&)
        {
            if (op == LLTextureCtrl::TEXTURE_SELECT) setPicture(asset);
        });
        picker->setLocalTextureEnabled(false);
        picker->setBakeTextureEnabled(false);
        picker->setCanApply(false, true, false);
        addDependentFloater(mPicker);
        picker->openFloater();
        picker->setFocus(true);
    });
    for (S32 i = 0; i < 3; ++i)
        button(this, "p_status_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&)
        {
            if (i == 0) { gAgent.clearAFK(); gAgent.setDoNotDisturb(false); }
            else if (i == 1) { gAgent.setDoNotDisturb(false); gAgent.setAFK(); }
            else { gAgent.clearAFK(); gAgent.setDoNotDisturb(true); }
        });
    button(this, "p_activity")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        if (AurexaShop::socialAvailable()) LLFloaterReg::showInstance("rp_activity", LLSD(gAgentID));
    });
    button(this, "p_full")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        LLFloaterReg::showInstance("profile_full", LLSD().with("id", gAgentID));
    });
    button(this, "p_discard")->setClickedCallback([this](LLUICtrl*, const LLSD&) { getChild<LLTextEditor>("p_about")->setText(mAbout); });
    button(this, "p_save")->setClickedCallback([this](LLUICtrl*, const LLSD&) { saveAbout(); });
    button(this, "p_status_set")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        std::string text = getChild<LLLineEditor>("p_status_text")->getText();
        LLStringUtil::trim(text);
        const bool ok = RPSocial::setManualStatus(text);
        mNote = !ok ? "Your activity is still loading. Try again in a moment." :
            text.empty() ? "Status cleared" : "Status saved \xC2\xB7 who sees it is set in Activity";
        mNoteUntil = LLFrameTimer::getElapsedSeconds() + 5.;
    });
    getChild<LLLineEditor>("p_status_text")->setCommitCallback([this](LLUICtrl*, const LLSD&) { button(this, "p_status_set")->onCommit(); });
    button(this, "pv_full")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mCompact = false; });
    button(this, "pv_compact")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mCompact = true; });

    // Privacy
    button(this, "x_card")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        auto* group = gSavedSettings.getControl("RPActivityCardEnabled").notNull() ? &gSavedSettings : &gSavedPerAccountSettings;
        group->setBOOL("RPActivityCardEnabled", !group->getBOOL("RPActivityCardEnabled"));
    });
    button(this, "x_music")->setClickedCallback([](LLUICtrl*, const LLSD&)
    { gSavedPerAccountSettings.setBOOL("AeloShareSpotify", !gSavedPerAccountSettings.getBOOL("AeloShareSpotify")); });
    button(this, "x_activity")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        if (AurexaShop::socialAvailable()) LLFloaterReg::showInstance("rp_activity", LLSD(gAgentID));
    });
    for (S32 i = 0; i < 8; ++i)
        button(this, "x_g_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            const size_t at = size_t(mGroupPage * 8 + i);
            if (at >= gAgent.mGroups.size()) return;
            const auto& group = gAgent.mGroups[at];
            gAgent.setUserGroupFlags(group.mID, group.mAcceptNotices, !group.mListInProfile);
        });
    button(this, "x_prev")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mGroupPage = llmax(0, mGroupPage - 1); });
    button(this, "x_next")->setClickedCallback([this](LLUICtrl*, const LLSD&) { ++mGroupPage; });

    // Look
    for (S32 i = 0; i < slotCount; ++i)
        button(this, "l_slot_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { chooseSlot(i); });
    for (S32 i = 0; i < lookTiles; ++i)
        button(this, "l_tile_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { tryOn(i); });
    button(this, "l_prev")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mLookPage = llmax(0, mLookPage - 1); });
    button(this, "l_next")->setClickedCallback([this](LLUICtrl*, const LLSD&) { ++mLookPage; });
    button(this, "l_shop")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aurexa_shop"); });
    button(this, "l_reload")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mWardrobeBusy) return;
        mWardrobeBusy = true;
        mWardrobeStatus = "Checking what you own\xE2\x80\xA6";
        const auto handle = getDerivedHandle<LLFloaterAeloProfileEdit>();
        AurexaShop::loadWardrobe([handle](LLSD result)
        {
            auto* self = handle.get();
            if (!self) return;
            self->mWardrobeBusy = false;
            if (result.has("error"))
            {
                self->mWardrobeStatus = result["error"].asString();
                return;
            }
            self->mWardrobe = result["items"];
            self->mWardrobeStatus.clear();
        });
    });
    button(this, "look_keep")->setClickedCallback([this](LLUICtrl*, const LLSD&) { keepLook(); });
    button(this, "look_undo")->setClickedCallback([this](LLUICtrl*, const LLSD&) { putBackLook(); });

    // Stickers
    for (S32 i = 0; i < 4; ++i)
        button(this, "s_cat_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            mStickerCategory = i;
            mStickerPage = 0;
        });
    for (S32 i = 0; i < stickerTiles; ++i)
        button(this, "s_tile_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            const auto tray = stickerTray();
            const size_t at = size_t(mStickerPage * stickerTiles + i);
            if (at < tray.size()) AurexaStickers::add(tray[at]["id"].asString(), tray[at]["variant"].asInteger());
        });
    button(this, "s_prev")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mStickerPage = llmax(0, mStickerPage - 1); });
    button(this, "s_next")->setClickedCallback([this](LLUICtrl*, const LLSD&) { ++mStickerPage; });
    getChild<LLUICtrl>("s_size")->setCommitCallback([](LLUICtrl* control, const LLSD&)
    { AurexaStickers::change(LLSD().with("size", control->getValue().asReal())); });
    getChild<LLUICtrl>("s_turn")->setCommitCallback([](LLUICtrl* control, const LLSD&)
    { AurexaStickers::change(LLSD().with("rotation", control->getValue().asReal())); });
    button(this, "s_flip")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaStickers::flip(true); });
    button(this, "s_rot_l")->setClickedCallback([](LLUICtrl*, const LLSD&) { turnSticker(-15.); });
    button(this, "s_rot_r")->setClickedCallback([](LLUICtrl*, const LLSD&) { turnSticker(15.); });
    button(this, "s_straight")->setClickedCallback([](LLUICtrl*, const LLSD&) { turnSticker(0., true); });
    button(this, "s_dup")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        AurexaStickers::copy();
        AurexaStickers::paste();
    });
    getChild<LLLineEditor>("l_find")->setKeystrokeCallback([](LLLineEditor*, void* data)
    { static_cast<LLFloaterAeloProfileEdit*>(data)->mLookPage = 0; }, this);
    button(this, "s_front")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaStickers::layer(1); });
    button(this, "s_back")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaStickers::layer(-1); });
    button(this, "s_remove")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaStickers::remove(); });
    button(this, "s_undo")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaStickers::undo(); });
    button(this, "s_redo")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaStickers::redo(); });
    button(this, "s_discard")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaStickers::discard(); });
    button(this, "s_save")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaStickers::save(); });
    showTab("profile");
    return true;
}

void LLFloaterAeloProfileEdit::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    LLAvatarPropertiesProcessor::getInstance()->addObserver(gAgentID, this);
    LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(gAgentID);
    if (!mWardrobeBusy && mWardrobe.size() == 0) button(this, "l_reload")->onCommit();
    const std::string tab = key.asString();
    showTab(tab == "look" || tab == "stickers" ? tab : mTab);
}

void LLFloaterAeloProfileEdit::onClose(bool app_quitting)
{
    // Nothing tried on stays: only Keep this look saves it.
    putBackLook();
    if (AurexaStickers::editing())
    {
        AurexaStickers::clearEditorTarget(getChildView("preview_card"));
        AurexaStickers::close();
    }
    if (auto* picker = mPicker.get()) picker->closeFloater();
    LLFloater::onClose(app_quitting);
}

void LLFloaterAeloProfileEdit::processProperties(void* data, EAvatarProcessorType type)
{
    if ((type != APT_PROPERTIES && type != APT_PROPERTIES_LEGACY) || !data) return;
    const auto* avatar = static_cast<const LLAvatarData*>(data);
    if (avatar->avatar_id != gAgentID) return;
    if (avatar->image_id != mImage)
    {
        mImage = avatar->image_id;
        mTexture = mImage.notNull() ? LLViewerTextureManager::getFetchedTexture(mImage, FTT_DEFAULT, true, LLGLTexture::BOOST_UI) : nullptr;
    }
    auto* editor = getChild<LLTextEditor>("p_about");
    const bool untouched = !mLoaded || editor->getText() == mAbout;
    mAbout = avatar->about_text;
    if (untouched && !editor->hasFocus()) editor->setText(mAbout);
    mLoaded = true;
}

void LLFloaterAeloProfileEdit::setPicture(const LLUUID& image)
{
    if (image.isNull() || image == mImage) return;
    const auto before = mImage;
    mImage = image;
    mTexture = LLViewerTextureManager::getFetchedTexture(mImage, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
    mNote = "Saving your picture\xE2\x80\xA6";
    mNoteUntil = LLFrameTimer::getElapsedSeconds() + 30.;
    const auto handle = getDerivedHandle<LLFloaterAeloProfileEdit>();
    putProfile(LLSD().with("sl_image_id", image), [handle, image, before](bool ok)
    {
        if (ok)
        {
            LLAvatarIconIDCache::getInstance()->add(gAgentID, image);
            LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(gAgentID);
        }
        auto* self = handle.get();
        if (!self) return;
        if (!ok && self->mImage == image)
        {
            self->mImage = before;
            self->mTexture = before.notNull() ? LLViewerTextureManager::getFetchedTexture(before, FTT_DEFAULT, true, LLGLTexture::BOOST_UI) : nullptr;
        }
        self->mNote = ok ? "Picture saved" : "Could not save your picture. Try again in a moment.";
        self->mNoteUntil = LLFrameTimer::getElapsedSeconds() + 4.;
    });
}

void LLFloaterAeloProfileEdit::saveAbout()
{
    const std::string text = getChild<LLTextEditor>("p_about")->getText();
    if (text == mAbout) return;
    mNote = "Saving\xE2\x80\xA6";
    mNoteUntil = LLFrameTimer::getElapsedSeconds() + 30.;
    const auto handle = getDerivedHandle<LLFloaterAeloProfileEdit>();
    putProfile(LLSD().with("sl_about_text", text), [handle, text](bool ok)
    {
        auto* self = handle.get();
        if (!self) return;
        if (ok) self->mAbout = text;
        self->mNote = ok ? "About saved" : "Could not save. Try again in a moment.";
        self->mNoteUntil = LLFrameTimer::getElapsedSeconds() + 4.;
    });
}

void LLFloaterAeloProfileEdit::showTab(const std::string& tab)
{
    if (mTab == "stickers" && tab != "stickers" && AurexaStickers::editing())
    {
        // Leaving the tab keeps the draft; it is saved only with Save stickers.
        AurexaStickers::clearEditorTarget(getChildView("preview_card"));
    }
    mTab = tab;
    if (tab == "stickers" && !AurexaStickers::editing()) AurexaStickers::load();
    placePreview();
    showControls();
}

void LLFloaterAeloProfileEdit::showControls()
{
    const bool trying = mTrying.size() > 0;
    for (auto* child : *getChildList())
    {
        const auto& name = child->getName();
        bool show = true;
        if (name.rfind("p_", 0) == 0) show = mTab == "profile";
        else if (name.rfind("l_", 0) == 0) show = mTab == "look";
        else if (name.rfind("s_", 0) == 0) show = mTab == "stickers";
        else if (name.rfind("x_", 0) == 0) show = mTab == "privacy";
        else if (name.rfind("pv_", 0) == 0) show = mTab != "stickers";
        else if (name == "look_keep" || name == "look_undo") show = trying;
        else continue;
        // Rows and tiles the page fills itself.
        const bool rows = name.rfind("l_tile_", 0) == 0 || name.rfind("s_tile_", 0) == 0 || name == "l_prev" ||
            name == "l_next" || name == "s_prev" || name == "s_next" || name.rfind("x_g_", 0) == 0 || name == "x_prev" ||
            name == "x_next";
        if (rows && show) continue;
        if (child->getVisible() != show) child->setVisible(show);
    }
}

std::vector<LLSD> LLFloaterAeloProfileEdit::slotItems() const
{
    // The "none" choice first, then what you own for this part.
    std::vector<LLSD> out;
    LLSD none;
    none["id"] = "";
    none["name"] = slots[mSlot].none;
    out.push_back(none);
    std::string query = getChild<LLLineEditor>("l_find")->getText();
    LLStringUtil::toLower(query);
    LLStringUtil::trim(query);
    for (const auto& item : llsd::inArray(mWardrobe))
    {
        if (item["kind"].asString() != slots[mSlot].kind) continue;
        std::string name = item["name"].asString();
        LLStringUtil::toLower(name);
        if (query.empty() || name.find(query) != std::string::npos) out.push_back(item);
    }
    return out;
}

std::vector<LLSD> LLFloaterAeloProfileEdit::stickerTray() const
{
    std::vector<LLSD> out;
    for (const auto& row : llsd::inArray(AurexaStickers::library("", stickerCategories[mStickerCategory])))
        if (row["owned"].asBoolean()) out.push_back(row);
    return out;
}

void LLFloaterAeloProfileEdit::chooseSlot(S32 slot)
{
    mSlot = llclamp(slot, 0, slotCount - 1);
    mLookPage = 0;
}

void LLFloaterAeloProfileEdit::tryOn(S32 tile)
{
    const auto items = slotItems();
    const size_t at = size_t(mLookPage * lookTiles + tile);
    if (at >= items.size()) return;
    const std::string kind = slots[mSlot].kind, id = items[at]["id"].asString();
    mTrying[kind] = id;
    AurexaShop::setTryOn(kind, id);
    showControls();
}

void LLFloaterAeloProfileEdit::putBackLook()
{
    mTrying = LLSD::emptyMap();
    AurexaShop::clearTryOn();
    showControls();
}

void LLFloaterAeloProfileEdit::keepLook()
{
    if (mTrying.size() == 0) return;
    auto pending = std::make_shared<S32>(S32(mTrying.size()));
    auto failed = std::make_shared<std::string>();
    mNote = "Saving your look\xE2\x80\xA6";
    mNoteUntil = LLFrameTimer::getElapsedSeconds() + 30.;
    const auto handle = getDerivedHandle<LLFloaterAeloProfileEdit>();
    const LLSD trying = mTrying;
    for (auto it = trying.beginMap(); it != trying.endMap(); ++it)
    {
        const std::string kind = it->first;
        AurexaShop::equipItem(kind, it->second.asString(), [handle, kind, pending, failed](LLSD result)
        {
            if (result.has("error") && failed->empty()) *failed = result["error"].asString();
            auto* self = handle.get();
            if (self && !result.has("error")) self->mTrying.erase(kind);
            if (--*pending > 0 || !self) return;
            // Saved parts come from the shop now; anything that failed stays tried on.
            AurexaShop::clearTryOn();
            for (auto left = self->mTrying.beginMap(); left != self->mTrying.endMap(); ++left)
                AurexaShop::setTryOn(left->first, left->second.asString());
            self->mNote = failed->empty() ? "Look saved. Others see it when your profile refreshes." : *failed;
            self->mNoteUntil = LLFrameTimer::getElapsedSeconds() + 5.;
            self->showControls();
        });
    }
}

void LLFloaterAeloProfileEdit::placePreview()
{
    const S32 H = getRect().getHeight();
    // Stickers get a wider preview to place them on; other tabs keep the card.
    const LLRect card = mTab == "stickers" ? LLRect(20, H - 104, 620, 70) : LLRect(20, H - 72, 420, H - 662);
    const auto shape = [this](const char* name, const LLRect& rect)
    {
        auto* view = getChildView(name);
        if (view->getRect() != rect) view->setShape(rect);
    };
    shape("preview_card", card);
    shape("preview_banner", LLRect(card.mLeft + 2, card.mTop - 2, card.mRight - 2, card.mTop - 132));
    shape("preview_picture", LLRect(card.mLeft + 16, card.mTop - 78, card.mLeft + 128, card.mTop - 190));
}

void LLFloaterAeloProfileEdit::drawCompact(LLView* card)
{
    // The small card used in People, chat and when someone hovers your name.
    const auto c = AeloRPDraw::colors();
    const S32 W = card->getRect().getWidth(), H = card->getRect().getHeight();
    const LLRect box(0, H, W, H - 120);
    LLAvatarName avatar;
    const std::string name = LLAvatarNameCache::get(gAgentID, &avatar) ? avatar.getDisplayName() : std::string("Loading\xE2\x80\xA6");
    {
        LLLocalClipRect clip(box);
        const auto fill = AurexaProfileDraw::mix(c.surface, c.text, .05f);
        AurexaProfileDraw::rounded(box, 14.f, c.text % .14f, fill);
        if (gSavedSettings.getBOOL("AurexaProfileDecorations") && AurexaShop::drawEquippedCardBackground(gAgentID, card, .55f))
        {
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gl_rect_2d(0, H, W, H - 120, c.surface % .45f);
        }
    }
    const LLRect picture(18, box.getCenterY() + 32, 82, box.getCenterY() - 32);
    AeloAvatarPortrait::draw(gAgentID, name, picture);
    AeloAvatarPortrait::name(gAgentID, name, 100, box.getCenterY() + 18, W - 116, c.text);
    const bool dnd = gAgent.isDoNotDisturb(), away = gAgent.getAFK();
    AurexaProfileDraw::ellipse(LLRect(100, box.getCenterY() - 4, 108, box.getCenterY() - 12), dnd ? c.bad : away ? c.warnFill : c.good);
    AeloRPDraw::text(dnd ? "Do not disturb" : away ? "Away" : "Available", 114, box.getCenterY() - 8, c.muted, false, W - 130);
    const std::string status = RPSocial::manualStatus();
    if (!status.empty()) AeloRPDraw::text(status, 100, box.getCenterY() - 30, c.text, false, W - 116);
    AeloRPDraw::text("This is the small card people see in People, in chat", 0, H - 150, c.muted, false, W);
    AeloRPDraw::text("and when they hover your name.", 0, H - 168, c.muted, false, W);
}

bool LLFloaterAeloProfileEdit::inPreview(S32 x, S32 y, S32& lx, S32& ly) const
{
    const auto& card = getChildView("preview_card")->getRect();
    if (!card.pointInRect(x, y)) return false;
    lx = x - card.mLeft;
    ly = y - card.mBottom;
    return true;
}

bool LLFloaterAeloProfileEdit::handleMouseDown(S32 x, S32 y, MASK mask)
{
    S32 lx = 0, ly = 0;
    if (mTab == "stickers" && AurexaStickers::editing() && inPreview(x, y, lx, ly) &&
        AurexaStickers::mouseDown(gAgentID, getChildView("preview_card"), lx, ly, mask))
    {
        // The editor captured the mouse to the preview; it carries the drag.
        setFocus(true);
        return true;
    }
    return LLFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloProfileEdit::handleHover(S32 x, S32 y, MASK mask)
{
    return LLFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloProfileEdit::handleMouseUp(S32 x, S32 y, MASK mask)
{
    return LLFloater::handleMouseUp(x, y, mask);
}

bool LLFloaterAeloProfileEdit::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo,
    EAcceptance* accept, std::string& tooltip)
{
    // Drop a texture from inventory on the picture (here or in the preview).
    const auto& preview = getChildView("preview_picture")->getRect();
    const LLRect thumb(476, getRect().getHeight() - 116, 540, getRect().getHeight() - 180);
    if (mTab != "profile" || !(preview.pointInRect(x, y) || thumb.pointInRect(x, y)))
        return LLFloater::handleDragAndDrop(x, y, mask, drop, type, cargo, accept, tooltip);
    *accept = ACCEPT_NO;
    if (type != DAD_TEXTURE || !cargo)
    {
        tooltip = "Drop a texture or snapshot from your inventory";
        return true;
    }
    *accept = ACCEPT_YES_SINGLE;
    tooltip = "Use as your profile picture";
    if (drop) setPicture(static_cast<LLInventoryItem*>(cargo)->getAssetUUID());
    return true;
}

void LLFloaterAeloProfileEdit::drawPreview()
{
    auto* card = getChildView("preview_card");
    const auto& box = card->getRect();
    const S32 W = box.getWidth(), H = box.getHeight();
    if (W <= 0 || H <= 0) return;
    const auto c = AeloRPDraw::colors();
    const bool art = gSavedSettings.getBOOL("AurexaProfileDecorations");
    LLAvatarName avatar;
    const bool named = LLAvatarNameCache::get(gAgentID, &avatar);
    const std::string name = named ? avatar.getDisplayName() : std::string("Loading\xE2\x80\xA6");

    LLUI::pushMatrix();
    LLUI::translate(F32(box.mLeft), F32(box.mBottom));
    if (mCompact && mTab != "stickers")
    {
        drawCompact(card);
        LLUI::popMatrix();
        return;
    }
    {
        LLLocalClipRect clip(LLRect(0, H, W, 0));
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const auto fill = AurexaProfileDraw::mix(c.surface, c.text, .04f);
        AurexaProfileDraw::rounded(LLRect(0, H, W, 0), 14.f, fill, fill);
        bool decorated = art && AurexaShop::drawEquippedCardBackground(gAgentID, card, 1.f);
        if (decorated)
        {
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gl_rect_2d(0, H - 130, W, 0, c.surface % .58f);
        }
        else
        {
            const auto left = AurexaProfileDraw::mix(avatarColor(gAgentID), LLColor4::black, .45f);
            const auto right = AurexaProfileDraw::mix(c.accent, LLColor4::black, .35f);
            gGL.begin(LLRender::TRIANGLE_STRIP);
            gGL.color4fv(left.mV);
            gGL.vertex2i(0, H - 130);
            gGL.vertex2i(0, H);
            gGL.color4fv(right.mV);
            gGL.vertex2i(W, H - 130);
            gGL.vertex2i(W, H);
            gGL.end();
        }
        // Keep the passive profile sample inside the actual frame opening.
        // Stickers keep their original full-card coordinates and are drawn last.
        LLRect frameBounds(0, H, W, 0);
        frameBounds.stretch(-3);
        const auto rim = art ? AurexaShop::profileFrameInsets(gAgentID, &frameBounds) : std::array<S32, 4>{};
        const F32 innerWidth = F32(llmax(1, W - rim[0] - rim[2]));
        const F32 innerHeight = F32(llmax(1, H - rim[1] - rim[3]));
        const F32 scale = llmin(1.f, llmin(innerWidth / F32(W), innerHeight / F32(H)));
        LLUI::pushMatrix();
        LLUI::translate(F32(rim[0]) + (innerWidth - F32(W) * scale) * .5f,
                        F32(rim[3]) + (innerHeight - F32(H) * scale) * .5f);
        // Shrink the sample inside the frame with the UI scale, which the pop
        // below puts back. A plain gGL.scalef leaked into the rest of the
        // window: with a framed card every tab and button drew at half size.
        const LLVector3 origin = gGL.getUITranslation();
        gGL.scaleUI(scale, scale, 1.f);
        gGL.translateUI(origin.mV[VX] / scale - origin.mV[VX], origin.mV[VY] / scale - origin.mV[VY], 0.f);
        if (art) AurexaShop::drawProfile(gAgentID, card, getChildView("preview_banner"), nullptr);

        // Picture, inside an equipped border when there is one.
        const LLRect ring(16, H - 78, 128, H - 190);
        const bool loaded = mTexture && mTexture->getDiscardLevel() >= 0;
        const bool border = art && AurexaShop::profileBorderEquipped(gAgentID);
        if (!(border && loaded && AurexaShop::drawProfilePortrait(gAgentID, ring, mTexture.get(), 1.f) &&
              (AurexaShop::drawProfile(gAgentID, card, nullptr, getChildView("preview_picture")), true)))
        {
            LLRect picture = border ? AurexaShop::profilePortraitRect(gAgentID, ring) : ring;
            if (!border)
            {
                AurexaProfileDraw::ellipse(ring, c.surface);
                picture.stretch(-4);
            }
            if (loaded) AurexaProfileDraw::rounded(picture, picture.getWidth() * .5f, LLColor4::white, LLColor4::white, mTexture.get());
            else
            {
                AurexaProfileDraw::ellipse(picture, avatarColor(gAgentID));
                AeloRPDraw::text(firstLetter(name), picture.getCenterX(), picture.getCenterY(), LLColor4::white, true, 80, 1, false);
            }
            if (border) AurexaShop::drawProfile(gAgentID, card, nullptr, getChildView("preview_picture"));
        }

        // Name with its effect and badge, then who and how you are.
        LLColor4 ink = c.text;
        if (art) AurexaShop::nameEffect(gAgentID, ink, AurexaGlass::lightSurface());
        const S32 nameX = 140, nameY = H - 150;
        AeloRPDraw::text(name, nameX, nameY, ink, true, W - nameX - 16, 0, false);
        const auto badge = RPSocial::primaryBadge(AurexaShop::accountBadges(gAgentID), RPSocial::BadgePlacement::Profile);
        if (badge && named)
            RPSocial::drawNameBadge(badge, LLRect(nameX, nameY + 10, W - 16, nameY - 10),
                llmin(W - nameX - 16, AeloRPDraw::textWidth(name, true, false)), 1.f);
        const bool dnd = gAgent.isDoNotDisturb(), away = gAgent.getAFK();
        const std::string presence = dnd ? "Do not disturb" : away ? "Away" : "Available";
        AeloRPDraw::text(named ? avatar.getAccountName() : std::string(), nameX, nameY - 22, c.muted, false, W - nameX - 16);
        const LLColor4 dot = dnd ? c.bad : away ? c.warnFill : c.good;
        AurexaProfileDraw::ellipse(LLRect(nameX, nameY - 40, nameX + 8, nameY - 48), dot);
        AeloRPDraw::text(presence, nameX + 14, nameY - 44, c.muted, false, 200);

        // About, as it reads on your profile.
        const std::string about = getChild<LLTextEditor>("p_about")->getText();
        S32 y = H - 222;
        AeloRPDraw::text("ABOUT", 20, y, c.muted, true, 100);
        y -= 22;
        const auto lines = wrap(about.empty() ? std::string("Say something about yourself.") : about, W - 40, 9);
        for (const auto& line : lines)
        {
            AeloRPDraw::text(line, 20, y, about.empty() ? c.muted : c.text, false, W - 40);
            y -= 18;
        }
    }
    LLUI::popMatrix();
    if (art) AurexaShop::drawCardFrame(gAgentID, card);
    if (AurexaStickers::freePlacement())
        AurexaStickers::draw(gAgentID, card, {}, AurexaStickers::Layer::Foreground);
    else
    {
        const auto zones = AurexaStickers::bannerZones(LLRect(0, H, W, H - 130));
        AurexaStickers::draw(gAgentID, card, zones);
    }
    LLUI::popMatrix();
}

void LLFloaterAeloProfileEdit::draw()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - 44, H - 10, W - 12, H - 42);
        if (close->getRect() != box) close->setShape(box);
    }
    showControls();

    // The window: an opaque card.
    {
        LLColor4 face = c.surface, rim = c.rim;
        face.mV[VALPHA] = rim.mV[VALPHA] = 1.f;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        AurexaProfileDraw::rounded(getLocalRect(), 14.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 13.f, face, face);
    }
    const bool stickers = mTab == "stickers";
    const S32 pane = stickers ? 640 : 476;           // where the right-hand page starts
    placePreview();
    if (!mStatusLoaded && mTab == "profile")
    {
        auto* line = getChild<LLLineEditor>("p_status_text");
        const std::string status = RPSocial::manualStatus();
        if (!line->hasFocus() && !status.empty()) line->setText(status);
        mStatusLoaded = !status.empty();
    }
    gl_rect_2d(stickers ? 630 : 440, H - 52, stickers ? 631 : 441, 0, c.text % .08f);
    drawPreview();

    // Keep the sticker sliders on the picked sticker.
    if (mTab == "stickers")
    {
        const auto picked = AurexaStickers::selection();
        static const std::array<std::pair<const char*, const char*>, 2> sliders{{{"s_size", "size"}, {"s_turn", "rotation"}}};
        for (const auto& [control, key] : sliders)
        {
            auto* slider = getChild<LLUICtrl>(control);
            slider->setEnabled(picked.isMap());
            if (picked.isMap() && !slider->hasMouseCapture() && !slider->hasFocus()) slider->setValue(picked[key].asReal());
        }
    }

    LLFloater::draw();

    // Header
    AeloRPDraw::text("Edit profile", 20, H - 26, c.text, true, 200, 0, false);
    const bool unsaved = mLoaded && getChild<LLTextEditor>("p_about")->getText() != mAbout;
    const std::string sub = now < mNoteUntil ? mNote : std::string("What you change shows in the preview straight away");
    AeloRPDraw::text(sub, 20 + AeloRPDraw::textWidth("Edit profile", true, false) + 14, H - 26, c.muted, false, 520);
    if (unsaved || mTrying.size())
    {
        const std::string chip = mTrying.size() ? "Trying things on" : "Unsaved About";
        const S32 w = AeloRPDraw::textWidth(chip, true) + 22;
        const S32 right = stickers ? W - 140 : W - 56;
        const LLRect box(right - w, H - 15, right, H - 37);
        AurexaProfileDraw::rounded(box, 11.f, c.warn % .16f, c.warn % .16f);
        AeloRPDraw::text(chip, box.getCenterX(), box.getCenterY(), c.warn, true, w, 1);
    }
    gl_rect_2d(0, H - 52, W, H - 53, c.text % .08f);
    AeloRPDraw::text(mTrying.size() ? "PREVIEW \xC2\xB7 TRYING ON" : stickers ? "PREVIEW \xC2\xB7 DRAG STICKERS HERE" : "PREVIEW",
        22, H - 66, c.muted, true, 210);
    for (const auto& [name, label, on] : std::array<std::tuple<const char*, const char*, bool>, 2>{{
             {"pv_full", "Full card", !mCompact}, {"pv_compact", "Small card", mCompact}}})
    {
        auto* toggle = button(this, name);
        if (!toggle->getVisible()) continue;
        AeloRPDraw::wash(this, toggle, on, 12.f);
        const auto& b = toggle->getRect();
        AeloRPDraw::text(label, b.getCenterX(), b.getCenterY(), on ? c.text : c.muted, on, b.getWidth() - 6, 1);
    }
    if (stickers)
    {
        // Undo and redo sit in the header while placing stickers.
        const auto icon = [&](const char* name, const char* path)
        {
            auto* control = button(this, name);
            const auto& b = control->getRect();
            if (AeloRPDraw::hovered(this, control)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
            AeloRPDraw::icon(path, LLRect(b.getCenterX() - 9, b.getCenterY() + 9, b.getCenterX() + 9, b.getCenterY() - 9), c.text);
        };
        icon("s_undo", "path:9,14 4,9 9,4|4,9 14,9 17,10 19,13 19,16 17,19 14,20 11,20");
        icon("s_redo", "path:15,14 20,9 15,4|20,9 10,9 7,10 5,13 5,16 7,19 10,20 13,20");
    }
    AeloRPDraw::outlined(this, button(this, "look_undo"), "Put back what I had");
    AeloRPDraw::primary(this, button(this, "look_keep"), "Keep this look");

    // Tabs
    const char* const tabs[] = {"profile", "look", "stickers", "privacy"};
    const char* const tabTitles[] = {"Profile", "Look", "Stickers", "Privacy"};
    for (S32 i = 0; i < 4; ++i)
    {
        auto* tab = button(this, std::string("tab_") + tabs[i]);
        const bool on = mTab == tabs[i];
        const auto& b = tab->getRect();
        AeloRPDraw::text(tabTitles[i], b.getCenterX(), b.getCenterY(), on ? c.text : c.muted, on, b.getWidth(), 1, false);
        if (on) gl_rect_2d(b.mLeft + 12, b.mBottom + 2, b.mRight - 12, b.mBottom, c.accent);
        else if (AeloRPDraw::hovered(this, tab)) gl_rect_2d(b.mLeft + 12, b.mBottom + 1, b.mRight - 12, b.mBottom, c.text % .25f);
    }
    gl_rect_2d(stickers ? 631 : 441, button(this, "tab_profile")->getRect().mBottom, W, button(this, "tab_profile")->getRect().mBottom - 1,
        c.text % .08f);

    if (mTab == "profile")
    {
        AeloRPDraw::text("PROFILE PICTURE", 476, H - 112, c.muted, true, 300);
        const LLRect thumb(476, H - 126, 540, H - 190);
        if (mTexture && mTexture->getDiscardLevel() >= 0)
            AurexaProfileDraw::rounded(thumb, 32.f, LLColor4::white, LLColor4::white, mTexture.get());
        else AurexaProfileDraw::ellipse(thumb, avatarColor(gAgentID));
        AeloRPDraw::outlined(this, button(this, "p_choose"), "Choose a picture");
        AeloRPDraw::text("Or drag a texture from your inventory onto it", 560, H - 178, c.muted, false, 400);

        auto* about = getChild<LLTextEditor>("p_about");
        const auto& a = about->getRect();
        AeloRPDraw::text("ABOUT", a.mLeft, a.mTop + 14, c.muted, true, 200);
        const std::string count = std::to_string(utf8str_to_wstring(about->getText()).size()) + " / 510";
        AeloRPDraw::text(count, a.mRight, a.mTop + 14, c.muted, false, 120, 2);

        const auto first = button(this, "p_status_0")->getRect();
        AeloRPDraw::text("AVAILABILITY", first.mLeft, first.mTop + 14, c.muted, true, 300);
        const S32 picked = gAgent.isDoNotDisturb() ? 2 : gAgent.getAFK() ? 1 : 0;
        for (S32 i = 0; i < 3; ++i)
        {
            auto* status = button(this, "p_status_" + std::to_string(i));
            AeloRPDraw::wash(this, status, i == picked, 9.f);
            const auto& b = status->getRect();
            const LLColor4 dot = i == 0 ? c.good : i == 1 ? c.warnFill : c.bad;
            AurexaProfileDraw::ellipse(LLRect(b.mLeft + 12, b.getCenterY() + 4, b.mLeft + 20, b.getCenterY() - 4), dot);
            AeloRPDraw::text(statusTitles[i], b.mLeft + 28, b.getCenterY(), c.text, i == picked, b.getWidth() - 32);
        }
        const auto activity = button(this, "p_activity")->getRect();
        AeloRPDraw::text("ACTIVITY", activity.mLeft, activity.mTop + 14, c.muted, true, 300);
        auto* act = button(this, "p_activity");
        act->setEnabled(AurexaShop::socialAvailable());
        AeloRPDraw::outlined(this, act, "Edit activity");
        AeloRPDraw::text("Who sees it, music and Watch Together", activity.mRight + 14, activity.getCenterY(), c.muted, false, 420);
        const auto& line = getChild<LLLineEditor>("p_status_text")->getRect();
        AeloRPDraw::text("STATUS", line.mLeft, line.mTop + 14, c.muted, true, 200);
        AeloRPDraw::text(std::to_string(utf8str_to_wstring(getChild<LLLineEditor>("p_status_text")->getText()).size()) + " / 96",
            line.mRight, line.mTop + 14, c.muted, false, 100, 2);
        AeloRPDraw::primary(this, button(this, "p_status_set"), "Set status");

        gl_rect_2d(441, 64, W, 63, c.text % .08f);
        AeloRPDraw::outlined(this, button(this, "p_full"), "Picks, classifieds and more");
        auto* discard = button(this, "p_discard");
        auto* save = button(this, "p_save");
        discard->setEnabled(unsaved);
        save->setEnabled(unsaved);
        AeloRPDraw::outlined(this, discard, "Discard");
        AeloRPDraw::primary(this, save, "Save");
    }
    else if (mTab == "look")
    {
        // Parts of the profile
        const auto worn = AurexaShop::equipped(gAgentID);
        for (S32 i = 0; i < slotCount; ++i)
        {
            auto* slot = button(this, "l_slot_" + std::to_string(i));
            const auto& b = slot->getRect();
            AeloRPDraw::wash(this, slot, i == mSlot, 10.f);
            std::string current = worn[slots[i].kind].asString();
            for (const auto& item : llsd::inArray(mWardrobe))
                if (item["id"].asString() == current) current = item["name"].asString();
            if (current.empty()) current = slots[i].none;
            if (mTrying.has(slots[i].kind)) current = "Trying on";
            AeloRPDraw::text(slots[i].title, b.mLeft + 14, b.getCenterY() + 8, c.text, i == mSlot, b.getWidth() - 20);
            AeloRPDraw::text(current, b.mLeft + 14, b.getCenterY() - 9, mTrying.has(slots[i].kind) ? c.accent : c.muted, false,
                b.getWidth() - 20);
        }
        gl_rect_2d(674, H - 100, 675, 0, c.text % .08f);

        // What you own for that part
        const auto items = slotItems();
        const S32 pages = llmax(1, (S32(items.size()) + lookTiles - 1) / lookTiles);
        mLookPage = llclamp(mLookPage, 0, pages - 1);
        const std::string kind = slots[mSlot].kind;
        const std::string wearing = worn[kind].asString();
        AeloRPDraw::text(slots[mSlot].title, 690, H - 110, c.text, true, 300, 0, false);
        auto* find = getChild<LLLineEditor>("l_find");
        find->setLabel(LLStringExplicit(std::string("Find ") + slots[mSlot].title));
        AeloRPDraw::text(mWardrobeStatus.empty() ? std::to_string(items.size() - 1) + " owned" : mWardrobeStatus,
            690 + AeloRPDraw::textWidth(slots[mSlot].title, true, false) + 12, H - 110, c.muted, false, 360);
        for (S32 i = 0; i < lookTiles; ++i)
        {
            auto* tile = button(this, "l_tile_" + std::to_string(i));
            const size_t at = size_t(mLookPage * lookTiles + i);
            const bool shown = at < items.size();
            if (tile->getVisible() != shown) tile->setVisible(shown);
            if (!shown) continue;
            const auto& item = items[at];
            const std::string id = item["id"].asString();
            const bool tryingThis = mTrying.has(kind) && mTrying[kind].asString() == id;
            const bool wearingThis = !mTrying.has(kind) && wearing == id;
            const auto& b = tile->getRect();
            const LLColor4 rim = tryingThis ? c.accent : c.text % (AeloRPDraw::hovered(this, tile) ? .3f : .12f);
            AurexaProfileDraw::rounded(b, 12.f, rim, rim);
            LLRect face(b);
            face.stretch(tryingThis ? -2 : -1);
            const auto fill = tryingThis ? AurexaProfileDraw::mix(c.surface, c.accent, .12f) : AurexaProfileDraw::mix(c.surface, c.text, .04f);
            AurexaProfileDraw::rounded(face, 11.f, fill, fill);
            const LLRect art = kind == "banner"
                ? LLRect(b.mLeft + 6, b.mTop - 16, b.mRight - 6, b.mTop - 88)
                : LLRect(b.getCenterX() - 36, b.mTop - 16, b.getCenterX() + 36, b.mTop - 88);
            if (id.empty())
            {
                AurexaProfileDraw::rounded(art, 36.f, c.text % .25f, c.surface);
                AeloRPDraw::icon("close", LLRect(art.getCenterX() - 10, art.getCenterY() + 10, art.getCenterX() + 10, art.getCenterY() - 10), c.muted);
            }
            else if (kind == "banner" && AeloDecorationArt::bannerPreview(id, art, getDrawContext().mAlpha))
            {
                // Use the equipped banner's scene renderer, with its original proportions.
            }
            else if ((kind == "frame" || kind == "border") && AeloDecorationArt::profilePreview(id, art, getDrawContext().mAlpha))
            {
                // The actual rim animation, contained to the original art aspect.
            }
            else if (auto image = AurexaShop::storeItemPreview(id))
            {
                LLRect fitted(art);
                if (kind == "banner" && image->getWidth() > 0 && image->getHeight() > 0)
                {
                    const F32 scale = llmin(F32(art.getWidth()) / F32(image->getWidth()), F32(art.getHeight()) / F32(image->getHeight()));
                    const S32 width = llmax(1, ll_round(F32(image->getWidth()) * scale));
                    const S32 height = llmax(1, ll_round(F32(image->getHeight()) * scale));
                    fitted.setOriginAndSize(art.mLeft + (art.getWidth() - width) / 2, art.mBottom + (art.getHeight() - height) / 2, width, height);
                }
                image->draw(fitted, LLColor4::white);
            }
            AeloRPDraw::text(item["name"].asString(), b.getCenterX(), b.mBottom + 18, c.text, false, b.getWidth() - 10, 1);
            if (tryingThis || wearingThis)
            {
                const std::string tag = tryingThis ? "Trying on" : "Wearing";
                const S32 w = AeloRPDraw::textWidth(tag, true) + 14;
                const LLRect chip(b.mRight - 6 - w, b.mTop - 6, b.mRight - 6, b.mTop - 24);
                const LLColor4 tone = tryingThis ? c.accent : c.text % .2f;
                AurexaProfileDraw::rounded(chip, 9.f, tone, tone);
                AeloRPDraw::text(tag, chip.getCenterX(), chip.getCenterY(), LLColor4::white, true, w, 1);
            }
        }
        auto* prev = button(this, "l_prev");
        auto* next = button(this, "l_next");
        prev->setVisible(pages > 1);
        next->setVisible(pages > 1);
        if (pages > 1)
        {
            prev->setEnabled(mLookPage > 0);
            next->setEnabled(mLookPage + 1 < pages);
            AeloRPDraw::outlined(this, prev, "<");
            AeloRPDraw::outlined(this, next, ">");
            AeloRPDraw::text("Page " + std::to_string(mLookPage + 1) + " of " + std::to_string(pages), next->getRect().mRight + 12,
                next->getRect().getCenterY(), c.muted, false, 120);
        }
        AeloRPDraw::outlined(this, button(this, "l_shop"), "Get more in the shop");
        AeloRPDraw::outlined(this, button(this, "l_reload"), mWardrobeBusy ? "Checking\xE2\x80\xA6" : "Refresh");
        AeloRPDraw::text("Trying something on only changes the preview. Keep this look saves it for everyone.", 690, 90, c.muted,
            false, W - 710);
    }
    else if (mTab == "stickers")
    {
        const bool editing = AurexaStickers::editing();
        AeloRPDraw::text("YOUR STICKERS", pane, H - 102, c.muted, true, 300);
        const S32 placed = S32(AurexaStickers::placements().size());
        const S32 limit = S32(AurexaStickers::freePlacement() ? AurexaStickers::freePlacementLimit : AurexaStickers::placementLimit);
        AeloRPDraw::text(std::to_string(placed) + " of " + std::to_string(limit) + " placed", W - 20, H - 102, c.muted, false, 200, 2);
        for (S32 i = 0; i < 4; ++i)
        {
            auto* category = button(this, "s_cat_" + std::to_string(i));
            AeloRPDraw::wash(this, category, i == mStickerCategory, 15.f);
            const auto& b = category->getRect();
            AeloRPDraw::text(stickerCategoryTitles[i], b.getCenterX(), b.getCenterY(), c.text, i == mStickerCategory, b.getWidth() - 6, 1);
        }
        const auto tray = stickerTray();
        const S32 pages = llmax(1, (S32(tray.size()) + stickerTiles - 1) / stickerTiles);
        mStickerPage = llclamp(mStickerPage, 0, pages - 1);
        for (S32 i = 0; i < stickerTiles; ++i)
        {
            auto* tile = button(this, "s_tile_" + std::to_string(i));
            const size_t at = size_t(mStickerPage * stickerTiles + i);
            const bool shown = at < tray.size();
            if (tile->getVisible() != shown) tile->setVisible(shown);
            if (!shown) continue;
            tile->setEnabled(editing);
            AeloRPDraw::wash(this, tile, false, 12.f);
            const auto& b = tile->getRect();
            if (auto image = AurexaStickers::image(tray[at]["id"].asString(), false, tray[at]["variant"].asInteger()))
            {
                LLRect art(b);
                art.stretch(-10);
                image->draw(art, LLColor4::white % (editing ? 1.f : .5f));
            }
        }
        if (tray.empty())
            AeloRPDraw::text(editing ? "No stickers here yet. Get sticker packs in the shop." : "Loading your stickers\xE2\x80\xA6",
                pane, H - 200, c.muted, false, W - pane - 20);
        auto* prev = button(this, "s_prev");
        auto* next = button(this, "s_next");
        prev->setVisible(pages > 1);
        next->setVisible(pages > 1);
        if (pages > 1)
        {
            prev->setEnabled(mStickerPage > 0);
            next->setEnabled(mStickerPage + 1 < pages);
            AeloRPDraw::outlined(this, prev, "<");
            AeloRPDraw::outlined(this, next, ">");
        }
        const auto picked = AurexaStickers::selection();
        AeloRPDraw::text("PICKED STICKER", pane, getChild<LLUICtrl>("s_size")->getRect().mTop + 16, c.muted, true, 300);
        for (const auto* name : {"s_flip", "s_dup", "s_front", "s_back", "s_remove", "s_rot_l", "s_rot_r", "s_straight"})
            button(this, name)->setEnabled(picked.isMap());
        AeloRPDraw::outlined(this, button(this, "s_rot_l"), "\xE2\x86\xBA");
        AeloRPDraw::outlined(this, button(this, "s_rot_r"), "\xE2\x86\xBB");
        AeloRPDraw::outlined(this, button(this, "s_straight"), "Straight");
        AeloRPDraw::outlined(this, button(this, "s_flip"), "Flip");
        AeloRPDraw::outlined(this, button(this, "s_dup"), "Duplicate");
        AeloRPDraw::outlined(this, button(this, "s_front"), "Forward");
        AeloRPDraw::outlined(this, button(this, "s_back"), "Back");
        AeloRPDraw::outlined(this, button(this, "s_remove"), "Remove");
        const auto note = wrap(AurexaStickers::status(), W - pane - 20, 4);
        S32 y = button(this, "s_flip")->getRect().mBottom - 26;
        for (const auto& line : note)
        {
            AeloRPDraw::text(line, pane, y, c.muted, false, W - pane - 20);
            y -= 18;
        }
        gl_rect_2d(631, 64, W, 63, c.text % .08f);
        AeloRPDraw::text("Corners resize. Turn with the top handle, the arrows or the scroll wheel.", pane, 40, c.muted, false,
            W - pane - 280);
        for (const auto* name : {"s_discard", "s_save"}) button(this, name)->setEnabled(editing);
        AeloRPDraw::outlined(this, button(this, "s_discard"), "Discard");
        AeloRPDraw::primary(this, button(this, "s_save"), "Save stickers");
    }

    else if (mTab == "privacy")
    {
        const auto toggle = [&](const char* name, bool on, const std::string& label, const std::string& hint)
        {
            const auto& b = button(this, name)->getRect();
            const LLColor4 fill = on ? c.accent : c.track;
            AurexaProfileDraw::rounded(b, 12.f, fill, fill);
            const S32 knob = on ? b.mRight - 12 : b.mLeft + 12;
            AurexaProfileDraw::ellipse(LLRect(knob - 8, b.getCenterY() + 8, knob + 8, b.getCenterY() - 8), LLColor4::white);
            AeloRPDraw::text(label, b.mRight + 14, b.getCenterY() + (hint.empty() ? 0 : 8), c.text, false, 420);
            if (!hint.empty()) AeloRPDraw::text(hint, b.mRight + 14, b.getCenterY() - 9, c.muted, false, 560);
        };
        AeloRPDraw::text("ON MY PROFILE", 476, H - 112, c.muted, true, 300);
        const bool card = gSavedSettings.getControl("RPActivityCardEnabled").notNull() ? gSavedSettings.getBOOL("RPActivityCardEnabled") :
            gSavedPerAccountSettings.getBOOL("RPActivityCardEnabled");
        toggle("x_card", card, "Show my activity card", "");
        toggle("x_music", gSavedPerAccountSettings.getBOOL("AeloShareSpotify"), "Share what I\xE2\x80\x99m listening to",
            "With other Aelo users nearby");
        AeloRPDraw::outlined(this, button(this, "x_activity"), "Who sees my activity");

        // Badges come from Aelo; the first verified one is the one that shows.
        std::string badges;
        for (const auto& badge : llsd::inArray(AurexaShop::accountBadges(gAgentID)))
            badges += (badges.empty() ? "" : " \xC2\xB7 ") + badge["label"].asString();
        AeloRPDraw::text("BADGES", 476, H - 262, c.muted, true, 200);
        AeloRPDraw::text(badges.empty() ? std::string("No badges yet") : badges + " \xC2\xB7 a verified check shows first",
            546, H - 262, c.text, false, W - 566);

        // Groups: each one can show on your profile or stay off it.
        const auto& groups = gAgent.mGroups;
        const S32 pages = llmax(1, (S32(groups.size()) + 7) / 8);
        mGroupPage = llclamp(mGroupPage, 0, pages - 1);
        AeloRPDraw::text("GROUPS ON MY PROFILE", 460, H - 300, c.muted, true, 300);
        for (S32 i = 0; i < 8; ++i)
        {
            auto* row = button(this, "x_g_" + std::to_string(i));
            const size_t at = size_t(mGroupPage * 8 + i);
            const bool shown = at < groups.size();
            if (row->getVisible() != shown) row->setVisible(shown);
            if (!shown) continue;
            const auto& group = groups[at];
            const auto& b = row->getRect();
            AeloRPDraw::wash(this, row, false, 10.f);
            AeloRPDraw::text(group.mName, b.mLeft + 14, b.getCenterY(), c.text, false, b.getWidth() - 140);
            const LLRect sw(b.mRight - 58, b.getCenterY() + 12, b.mRight - 14, b.getCenterY() - 12);
            const LLColor4 fill = group.mListInProfile ? c.accent : c.track;
            AurexaProfileDraw::rounded(sw, 12.f, fill, fill);
            const S32 knob = group.mListInProfile ? sw.mRight - 12 : sw.mLeft + 12;
            AurexaProfileDraw::ellipse(LLRect(knob - 8, sw.getCenterY() + 8, knob + 8, sw.getCenterY() - 8), LLColor4::white);
            AeloRPDraw::text(group.mListInProfile ? "Shown" : "Hidden", sw.mLeft - 10, b.getCenterY(), c.muted, false, 70, 2);
        }
        if (groups.empty()) AeloRPDraw::text("You are not in any groups.", 476, H - 340, c.muted, false, 400);
        auto* prev = button(this, "x_prev");
        auto* next = button(this, "x_next");
        prev->setVisible(pages > 1);
        next->setVisible(pages > 1);
        if (pages > 1)
        {
            prev->setEnabled(mGroupPage > 0);
            next->setEnabled(mGroupPage + 1 < pages);
            AeloRPDraw::outlined(this, prev, "<");
            AeloRPDraw::outlined(this, next, ">");
        }
        AeloRPDraw::text("Picks are always public in Second Life. Change them in Picks, classifieds and more.", 476, 40, c.muted,
            false, W - 496);
    }

    // Close, last so nothing covers it.
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 9, b.getCenterY() + 9, b.getCenterX() + 9, b.getCenterY() - 9), c.text, 2.f);
    }
}
