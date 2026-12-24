/** Aelo Edit profile window from the redesign. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraeloprofileedit.h"
#include "llaeloclosekey.h"
#include "llfloateraeloprofile.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h"
#include "llaelodecorationart.h"
#include "llaurexastickers.h"
#include "llaurexaglass.h"
#include "llaelostandardtheme.h"
#include "rpsocial.h"
#include "llagent.h"
#include "llaeloavatarportrait.h"
#include "llaeloprofileportrait.h"
#include "llaeloprofileskin.h"
#include "lllineeditor.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcallbacklist.h" // doOnIdleOneTime
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llinventory.h"
#include "lllocalcliprect.h"
#include "llnotificationsutil.h"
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
#include "llui.h"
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

// Splits text into lines no wider than width, at most maxLines. When there is
// more, the last one ends with three dots.
std::vector<std::string> wrap(const std::string& text, S32 width, size_t maxLines)
{
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    while (start <= text.size() && lines.size() < maxLines)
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
    if (!line.empty() && lines.size() < maxLines)
    {
        lines.push_back(line);
        return lines;
    }
    const bool more = lines.size() > maxLines || !line.empty() || text.find_first_not_of(" \n", llmin(start, text.size())) != std::string::npos;
    if (lines.size() > maxLines) lines.resize(maxLines);
    while (more && lines.size() > 1 && lines.back().empty()) lines.pop_back();
    if (!more || lines.empty()) return lines;
    auto& last = lines.back();
    while (AeloRPDraw::textWidth(last + "\xE2\x80\xA6", false) > width && last.find(' ') != std::string::npos) last.erase(last.rfind(' '));
    while (!last.empty() && (last.back() == '.' || last.back() == ',' || last.back() == ' ')) last.pop_back();
    last += "\xE2\x80\xA6";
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
        LLFloaterReg::showInstance("profile", LLSD().with("id", gAgentID).with("tab", "picks"));
    });
    button(this, "p_discard")->setClickedCallback([this](LLUICtrl*, const LLSD&) { getChild<LLTextEditor>("p_about")->setText(mAbout); });
    button(this, "p_save")->setClickedCallback([this](LLUICtrl*, const LLSD&) { saveAbout(); });
    button(this, "p_status_set")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        std::string text = getChild<LLLineEditor>("p_status_text")->getText();
        LLStringUtil::trim(text);
        const bool ok = RPSocial::setManualStatus(text);
        say(!ok ? "Your activity is still loading. Try again in a moment." :
            text.empty() ? "Status cleared" : "Status saved \xC2\xB7 who sees it is set in Activity", 5.);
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
    {
        // The same switch as Music in the Activity window.
        auto share = RPSocial::sharing();
        share.music = !share.music;
        RPSocial::setSharing(share);
    });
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
                // What was found earlier still stands.
                self->mWardrobeStatus = self->mWardrobe.size() == 0 ? result["error"].asString() : std::string();
                if (self->mWardrobe.size() > 0) self->say(result["error"].asString(), 6.);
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
    button(this, "s_help")->setClickedCallback([](LLUICtrl*, const LLSD&)
    {
        if (AurexaStickers::ready()) LLFloaterReg::showInstance("aurexa_shop");
        else AurexaStickers::load();
    });
    showTab("profile");
    return true;
}

void LLFloaterAeloProfileEdit::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    LLAvatarPropertiesProcessor::getInstance()->addObserver(gAgentID, this);
    // An open profile already knows the answer, so nothing has to load first.
    LLSD answer;
    F64 when = 0.;
    if (!mLoaded && LLFloaterAeloProfile::answered(answer, when)) take(answer, when);
    LLFloaterAeloProfile::refreshOwn(0.f);
    mNextAsk = LLFrameTimer::getElapsedSeconds() + 4.;
    if (!mWardrobeBusy && mWardrobe.size() == 0) button(this, "l_reload")->onCommit();
    const std::string tab = key.asString();
    const bool named = tab == "profile" || tab == "look" || tab == "stickers" || tab == "privacy";
    showTab(named ? tab : mTab);
}

// Words and stickers that are not saved yet ask first. What you only tried on is put back.
void LLFloaterAeloProfileEdit::onClickCloseBtn(bool app_quitting)
{
    if (app_quitting || (!unsavedAbout() && !AurexaStickers::unsaved()))
    {
        closeFloater(app_quitting);
        return;
    }
    LLNotificationsUtil::add("ProfileUnsavedChanges", LLSD(), LLSD(),
        [handle = getDerivedHandle<LLFloaterAeloProfileEdit>()](const LLSD& notification, const LLSD& response)
        {
            auto* self = handle.get();
            const S32 option = LLNotificationsUtil::getSelectedOption(notification, response);
            if (!self || option > 1) return;
            if (option == 1) self->getChild<LLTextEditor>("p_about")->setText(self->mAbout);
            else
            {
                self->saveAbout();
                if (AurexaStickers::unsaved())
                {
                    AurexaStickers::save();
                    self->mLeaving = true; // an answer has to come first, or it would not be known that it failed
                    return;
                }
            }
            self->closeFloater();
        });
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
    // The legacy reply cuts About short; saving over it would lose the rest.
    if (type != APT_PROPERTIES || !data) return;
    const auto* avatar = static_cast<const LLAvatarData*>(data);
    if (avatar->avatar_id != gAgentID) return;
    take(LLSD().with(AeloProfileSave::About, avatar->about_text).with(AeloProfileSave::Picture, avatar->image_id),
        LLFrameTimer::getElapsedSeconds());
}

void LLFloaterAeloProfileEdit::take(const LLSD& answer, F64 when)
{
    mAnswer = answer;
    mAnsweredAt = when;
    show();
    mLoaded = true;
}

void LLFloaterAeloProfileEdit::show(bool keep)
{
    const auto now = [this](const char* part) { return AeloProfileSave::latest(gAgentID, part, mAnswer[part], mAnsweredAt); };
    if (const auto image = now(AeloProfileSave::Picture).asUUID(); image != mImage)
    {
        mImage = image;
        mTexture = image.notNull() ? LLViewerTextureManager::getFetchedTexture(image, FTT_DEFAULT, true, LLGLTexture::BOOST_UI) : nullptr;
    }
    const std::string about = now(AeloProfileSave::About).asString();
    if (mLoaded && about == mAbout) return;
    // Words you are writing stay; what was saved is there again with Discard.
    auto* editor = getChild<LLTextEditor>("p_about");
    const bool untouched = !mLoaded || editor->getText() == mAbout;
    mAbout = about;
    if (!untouched || keep) return;
    editor->setText(mAbout);
    mAbout = editor->getText(); // as the box holds it, so nothing looks typed
}

void LLFloaterAeloProfileEdit::hear()
{
    if (mHeard == AeloProfileSave::changes()) return;
    mHeard = AeloProfileSave::changes();
    using AeloProfileSave::State;
    // An About that could not be saved stays in the box, so Save can try it again.
    const std::string mine = AeloProfileSave::About;
    if (mLoaded) show(mStarted.count(mine) && mSaves[mine] != State::Failed && AeloProfileSave::state(gAgentID, mine) == State::Failed);
    for (const std::string part : {AeloProfileSave::About, AeloProfileSave::Picture})
    {
        const auto state = AeloProfileSave::state(gAgentID, part);
        auto& last = mSaves[part];
        if (state == last) continue;
        last = state;
        if (!mStarted.count(part)) continue;
        const bool about = part == AeloProfileSave::About;
        if (state == State::Saving) say(about ? "Saving\xE2\x80\xA6" : "Saving your picture\xE2\x80\xA6", 30.);
        else if (state == State::Retrying) say(about ? "Your About did not save yet. Trying again soon." : "Your picture did not save yet. Trying again soon.", 30.);
        else if (state == State::Failed) say(about ? "Your About could not be saved. Press Save to try again." : "Your picture could not be saved. Choose it again in a moment.", 10.);
        else if (state == State::Saved) say(about ? "About saved" : "Picture saved");
        if (state == State::Saved && !about) LLFloaterAeloProfile::refreshOwn(); // the other small portraits
    }
}

void LLFloaterAeloProfileEdit::say(const std::string& note, F64 seconds)
{
    mNote = note;
    mNoteUntil = LLFrameTimer::getElapsedSeconds() + seconds;
}

void LLFloaterAeloProfileEdit::setPicture(const LLUUID& image)
{
    if (image.isNull() || image == mImage) return;
    mImage = image;
    mTexture = LLViewerTextureManager::getFetchedTexture(mImage, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
    mStarted.insert(AeloProfileSave::Picture);
    AeloProfileSave::set(gAgentID, AeloProfileSave::Picture, image);
}

bool LLFloaterAeloProfileEdit::unsavedAbout() const
{
    return mLoaded && getChild<LLTextEditor>("p_about")->getText() != mAbout;
}

void LLFloaterAeloProfileEdit::saveAbout()
{
    if (!unsavedAbout()) return;
    mStarted.insert(AeloProfileSave::About);
    AeloProfileSave::set(gAgentID, AeloProfileSave::About, getChild<LLTextEditor>("p_about")->getText());
}

void LLFloaterAeloProfileEdit::showTab(const std::string& tab)
{
    if (mTab == "stickers" && tab != "stickers" && AurexaStickers::editing())
    {
        // Leaving the tab keeps the draft; it is saved only with Save stickers.
        AurexaStickers::clearEditorTarget(getChildView("preview_card"));
    }
    mTab = tab;
    if (tab == "stickers" && !AurexaStickers::ready() && !AurexaStickers::waiting()) AurexaStickers::load(); // again, when it failed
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
            name == "x_next" || name == "s_help";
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
    if (mTrying.size() == 0 || mKeeping) return;
    mKeeping = true;
    say("Saving your look\xE2\x80\xA6", 30.);
    keepPart(getDerivedHandle<LLFloaterAeloProfileEdit>(), mTrying, std::string());
}

// One part after the other: each answer holds everything you wear, so the last
// one has to know them all. It goes on when the window is closed meanwhile.
void LLFloaterAeloProfileEdit::keepPart(const LLHandle<LLFloaterAeloProfileEdit>& window, LLSD waiting, const std::string& failed)
{
    if (waiting.size() == 0)
    {
        auto* self = window.get();
        if (!self) return;
        self->mKeeping = false;
        // Saved parts come from the shop now; anything that failed stays tried on.
        AurexaShop::clearTryOn();
        for (auto left = self->mTrying.beginMap(); left != self->mTrying.endMap(); ++left)
            AurexaShop::setTryOn(left->first, left->second.asString());
        self->say(failed.empty() ? "Look saved. Others see it when your profile refreshes." : failed, 5.);
        self->showControls();
        return;
    }
    const std::string kind = waiting.beginMap()->first, item = waiting.beginMap()->second.asString();
    waiting.erase(kind);
    AurexaShop::equipItem(kind, item, [window, waiting, failed, kind, item](LLSD result)
    {
        auto* self = window.get();
        const bool saved = !result.has("error");
        // Something else tried on in the meantime stays tried on.
        if (self && saved && self->mTrying.has(kind) && self->mTrying[kind].asString() == item) self->mTrying.erase(kind);
        keepPart(window, waiting, saved || !failed.empty() ? failed : result["error"].asString());
    });
}

void LLFloaterAeloProfileEdit::placePreview()
{
    const S32 H = getRect().getHeight();
    // Stickers get a wider preview to place them on; other tabs keep the card.
    const LLRect card = mTab == "stickers" ? LLRect(20, H - 104, 620, 70) : LLRect(20, H - 84, 420, H - 662);
    const S32 width = card.getWidth(), height = card.getHeight();
    // An equipped frame leaves its inside for the profile, as it does there.
    LLRect bounds(0, height, width, 0);
    bounds.stretch(-3);
    auto rim = gSavedSettings.getBOOL("AurexaProfileDecorations") ? AurexaShop::profileFrameInsets(gAgentID, &bounds) : std::array<S32, 4>{};
    const bool framed = rim[0] > 0 || rim[1] > 0 || rim[2] > 0 || rim[3] > 0;
    for (size_t i = 0; i < 4; ++i) rim[i] = framed ? llclamp(rim[i] + 6, 0, (i % 2 ? height : width) / 3) : 0;
    mInside = LLRect(rim[0], height - rim[1], width - rim[2], rim[3]);
    mCover = framed ? llclamp(mInside.getHeight() / 4, 84, 130) : 130;
    const auto shape = [this](const char* name, const LLRect& rect)
    {
        auto* view = getChildView(name);
        if (view->getRect() != rect) view->setShape(rect);
    };
    shape("preview_card", card);
    const S32 edge = framed ? 0 : 2, base = card.mBottom + mInside.mTop - mCover, left = card.mLeft + mInside.mLeft;
    shape("preview_banner", LLRect(left + edge, base + mCover - edge, card.mLeft + mInside.mRight - edge, base - edge));
    // A decorated border is drawn large, as on the profile itself.
    const auto portrait = AeloProfilePortrait::sample(AurexaShop::profileBorderEquipped(gAgentID), mInside.getWidth() < 320);
    shape("preview_picture", LLRect(left + portrait.left, base + portrait.top, left + portrait.right, base + portrait.bottom));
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
        AeloRPDraw::rounded(box, 14.f, c.text % .14f, c.text % .14f);
        LLRect face(box);
        face.stretch(-1);
        AeloRPDraw::rounded(face, 13.f, fill, fill);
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
        bringToFront(x, y);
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
    const LLRect thumb(476, getRect().getHeight() - 126, 540, getRect().getHeight() - 190);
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
    if (!drop) return true;
    if (const auto asset = static_cast<LLInventoryItem*>(cargo)->getAssetUUID(); asset.notNull()) setPicture(asset);
    else say("That picture cannot be used here: you may not copy or pass it on.", 6.);
    return true;
}

void LLFloaterAeloProfileEdit::drawPreview()
{
    auto* card = getChildView("preview_card");
    const auto& box = card->getRect();
    const S32 W = box.getWidth(), H = box.getHeight();
    if (W <= 0 || H <= 0) return;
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
    // The sample wears the colours of its background, as the profile does.
    const auto& skin = AeloProfileSkin::of(gAgentID);
    const AeloProfileSkin::Wear wear(skin);
    const auto c = AeloRPDraw::colors();
    {
        LLLocalClipRect clip(LLRect(0, H, W, 0));
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const auto fill = AurexaProfileDraw::mix(c.surface, c.text, .04f);
        const LLRect all(0, H, W, 0);
        const F32 radius = AeloRPDraw::corners(all, 14.f);
        AurexaProfileDraw::rounded(all, radius, fill, fill);
        const bool decorated = skin.on;
        // The sample stands inside the frame and is laid out for what it leaves.
        const S32 L = mInside.mLeft, R = mInside.mRight, base = mInside.mTop - mCover;
        const bool narrow = mInside.getWidth() < 320;
        // A decorated border is drawn large, and the name starts after it.
        const bool border = art && AurexaShop::profileBorderEquipped(gAgentID);
        const auto portrait = AeloProfilePortrait::sample(border, narrow);
        const S32 nameX = L + portrait.text, room = R - 16 - nameX, pitch = narrow ? 19 : 22;
        const S32 nameWords = AeloRPDraw::textWidth(name, true, false), start = narrow ? base - 58 : base - 20;
        // An equipped name tag stands behind the name: the rows move down for it.
        AeloProfileSkin::Plate tag;
        const S32 tagY = start - (narrow ? 10 : 4);
        const bool hasTag = art && AeloProfileSkin::plate(gAgentID, nameX, tagY, room, room, tag);
        RPSocial::BadgeRow badges;
        if (named) badges = RPSocial::nameBadges(AurexaShop::accountBadges(gAgentID), RPSocial::BadgePlacement::Profile);
        badges.beside(hasTag ? tag.room : room, nameWords);
        const bool tagged = hasTag && AeloProfileSkin::plate(gAgentID, nameX, tagY, nameWords + badges.space(), room, tag);
        const S32 row = start - (tagged ? narrow ? 23 : 14 : 0);
        const LLRect words(L + 10, row - 2 * pitch - 14, R - 10, mInside.mBottom + 10);
        if (decorated)
        {
            // Calm behind the name, as on your profile, and the art around the card.
            const bool banner = !AurexaShop::equipped(gAgentID)["banner"].asString().empty();
            const S32 line = words.mTop + 4;
            AeloProfileSkin::backdrop(skin, all, radius, banner ? base : H, 1.f);
            if (!banner) AeloProfileSkin::shade(all, radius, base + 36, base, c.surface % 0.f, c.surface % .76f);
            AeloProfileSkin::shade(all, radius, base, line, c.surface % .76f, c.surface % .76f);
            AeloProfileSkin::shade(all, radius, line, line - 40, c.surface % .76f, c.surface % .26f);
            AeloProfileSkin::shade(all, radius, line - 40, 0, c.surface % .26f, c.surface % .26f);
        }
        else
        {
            AeloRPDraw::cover(card, LLRect(L, mInside.mTop, R, base), AurexaProfileDraw::mix(avatarColor(gAgentID), LLColor4::black, .45f),
                AurexaProfileDraw::mix(c.accent, LLColor4::black, .35f));
        }
        if (art) AurexaShop::drawProfile(gAgentID, card, getChildView("preview_banner"), nullptr);

        // Picture, inside an equipped border when there is one. It fades in over
        // the letter that stands there for it.
        const LLRect ring(L + portrait.left, base + portrait.top, L + portrait.right, base + portrait.bottom);
        const F32 shown = AeloRPDraw::arrived(mTexture.get());
        LLRect picture = border ? AurexaShop::profilePortraitRect(gAgentID, ring) : ring;
        if (!border)
        {
            AurexaProfileDraw::ellipse(ring, c.surface);
            picture.stretch(-4);
        }
        if (shown < 1.f)
        {
            AurexaProfileDraw::ellipse(picture, avatarColor(gAgentID));
            AeloRPDraw::text(firstLetter(name), picture.getCenterX(), picture.getCenterY(), AeloAvatarPortrait::letterInk(avatarColor(gAgentID)), true, 80, 1, false);
        }
        if (shown > 0.f && !(border && AurexaShop::drawProfilePortrait(gAgentID, ring, mTexture.get(), shown)))
            AeloRPDraw::rounded(picture, picture.getWidth() * .5f, LLColor4::white % shown, LLColor4::white % shown, mTexture.get());
        if (border) AurexaShop::drawProfile(gAgentID, card, nullptr, getChildView("preview_picture"));

        // Name with its effect and badges, then who and how you are.
        if (tagged) AeloProfileSkin::nameTag(gAgentID, tag.box, 1.f);
        const S32 nameLeft = tagged ? tag.text : nameX, nameY = tagged ? tag.middle : start;
        const S32 nameSpace = (tagged ? tag.room : room) - badges.space();
        LLColor4 ink = tagged ? tag.ink : c.text;
        {
            AurexaTextFX::NameInk labelInk(art ? AurexaShop::nameEffect(gAgentID, ink, tagged ? tag.light : AurexaGlass::lightSurface()) : AurexaTextFX::Settings{});
            AeloRPDraw::text(name, nameLeft, nameY, ink, true, nameSpace, 0, false);
        }
        RPSocial::drawBadges(badges, nameLeft + llmin(nameSpace, nameWords), nameY, 1.f);
        const bool dnd = gAgent.isDoNotDisturb(), away = gAgent.getAFK();
        const std::string presence = dnd ? "Do not disturb" : away ? "Away" : "Available";
        const LLColor4 quiet = decorated ? AurexaProfileDraw::mix(c.muted, c.text, .5f) : c.muted;
        AeloRPDraw::text(named ? avatar.getAccountName() : std::string(), nameX, row - pitch, quiet, false, room);
        const LLColor4 dot = dnd ? c.bad : away ? c.warnFill : c.good;
        AurexaProfileDraw::ellipse(LLRect(nameX, row - 2 * pitch + 4, nameX + 8, row - 2 * pitch - 4), dot);
        AeloRPDraw::text(presence, nameX + 14, row - 2 * pitch, quiet, false, room - 14);

        // About, as it reads on your profile.
        const std::string about = getChild<LLTextEditor>("p_about")->getText();
        const LLColor4 rim = decorated ? c.accent % .34f : c.text % .09f;
        AeloRPDraw::rounded(words, 10.f, rim, rim);
        LLRect face(words);
        face.stretch(-1);
        const auto plain = AurexaProfileDraw::mix(c.surface, c.text, .05f) % (decorated ? .84f : 1.f);
        AeloRPDraw::rounded(face, 9.f, plain, plain);
        AeloRPDraw::text("ABOUT", words.mLeft + 12, words.mTop - 16, c.muted, true, 100);
        S32 y = words.mTop - 38;
        const auto lines = wrap(!mLoaded ? std::string("Loading\xE2\x80\xA6") : about.empty() ? std::string("Say something about yourself.") : about,
            words.getWidth() - 24, size_t(llmax(1, (y - words.mBottom - 10) / 18 + 1)));
        for (const auto& line : lines)
        {
            AeloRPDraw::text(line, words.mLeft + 12, y, about.empty() ? c.muted : c.text, false, words.getWidth() - 20);
            y -= 18;
        }
    }
    if (art) AurexaShop::drawCardFrame(gAgentID, card);
    if (AurexaStickers::freePlacement())
        AurexaStickers::draw(gAgentID, card, {}, AurexaStickers::Layer::Foreground);
    else
    {
        auto zones = AurexaStickers::bannerZones(LLRect(mInside.mLeft, mInside.mTop, mInside.mRight, mInside.mTop - mCover));
        const auto portrait = AeloProfilePortrait::sample(art && AurexaShop::profileBorderEquipped(gAgentID), mInside.getWidth() < 320);
        if (portrait.large) AeloProfilePortrait::keepClear(zones, mInside.mLeft + portrait.right); // never on the border's artwork
        AurexaStickers::draw(gAgentID, card, zones);
    }
    LLUI::popMatrix();
}

void LLFloaterAeloProfileEdit::draw()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    AeloCloseKey::place(this, LLRect(W - 44, H - 10, W - 12, H - 42));
    // Right after a teleport the region may not be ready to answer yet.
    if (!mLoaded && now > mNextAsk)
    {
        mNextAsk = now + 5.; // sooner, the viewer still waits for the last question
        LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(gAgentID);
    }
    hear();
    if (mLeaving && !AurexaStickers::waiting())
    {
        mLeaving = false;
        if (AurexaStickers::unsaved())
        {
            showTab("stickers");
            say("Your stickers could not be saved. Press Save stickers to try again.", 8.);
        }
        else doOnIdleOneTime([handle = getDerivedHandle<LLFloaterAeloProfileEdit>()] { if (auto* self = handle.get()) self->closeFloater(); });
    }
    getChild<LLTextEditor>("p_about")->setEnabled(mLoaded); // words written before it arrives would replace it
    showControls();

    const bool stickers = mTab == "stickers";
    const std::string sub = now < mNoteUntil ? mNote : std::string("What you change shows in the preview straight away");
    const S32 after = 20 + AeloRPDraw::textWidth("Edit profile", true, false) + 14;
    AeloRPDraw::window(this, 14.f, {53, after + llmin(520, AeloRPDraw::textWidth(sub, false)), W - (stickers ? 290 : 206)});
    const S32 pane = stickers ? 640 : 476;           // where the right-hand page starts
    placePreview();
    if (!mStatusLoaded && mTab == "profile")
    {
        auto* line = getChild<LLLineEditor>("p_status_text");
        const std::string status = RPSocial::manualStatus();
        if (!line->hasFocus() && line->getText().empty() && !status.empty()) line->setText(status); // never over words you typed
        mStatusLoaded = !status.empty();
    }
    // The wider sticker page starts below the tabs, so they stand on one line.
    gl_rect_2d(stickers ? 630 : 440, H - (stickers ? 97 : 52), stickers ? 631 : 441, 0, c.text % .08f);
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
    const bool unsaved = unsavedAbout(), placing = AurexaStickers::unsaved();
    AeloRPDraw::text(sub, after, H - 26, c.muted, false, 520);
    if (unsaved || placing || mTrying.size())
    {
        const std::string chip = mTrying.size() ? "Trying things on" : unsaved && placing ? "Unsaved changes" : placing ? "Unsaved stickers" : "Unsaved About";
        const S32 w = AeloRPDraw::textWidth(chip, true) + 22;
        const S32 right = stickers ? W - 156 : W - 56;
        const LLRect box(right - w, H - 15, right, H - 37);
        AeloRPDraw::rounded(box, 11.f, c.warn % .16f, c.warn % .16f);
        AeloRPDraw::text(chip, box.getCenterX(), box.getCenterY(),
            AeloAppearance::readable(c.warn, AurexaProfileDraw::mix(c.surface, c.warn, .18f), 4.7f), true, w, 1);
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
            const LLColor4 wash = c.text % (.1f * AeloRPDraw::over(this, control));
            AeloRPDraw::rounded(b, 8.f, wash, wash);
            AeloRPDraw::icon(path, LLRect(b.getCenterX() - 9, b.getCenterY() + 9, b.getCenterX() + 9, b.getCenterY() - 9), c.text);
        };
        icon("s_undo", "path:9,14 4,9 9,4|4,9 14,9 17,10 19,13 19,16 17,19 14,20 11,20");
        icon("s_redo", "path:15,14 20,9 15,4|20,9 10,9 7,10 5,13 5,16 7,19 10,20 13,20");
    }
    for (const auto* name : {"look_undo", "look_keep"}) button(this, name)->setEnabled(!mKeeping);
    AeloRPDraw::outlined(this, button(this, "look_undo"), "Put back what I had");
    AeloRPDraw::primary(this, button(this, "look_keep"), mKeeping ? "Saving\xE2\x80\xA6" : "Keep this look");

    AeloRPDraw::tabs(this, {{button(this, "tab_profile"), "Profile"}, {button(this, "tab_look"), "Look"},
        {button(this, "tab_stickers"), "Stickers"}, {button(this, "tab_privacy"), "Privacy"}}, button(this, "tab_" + mTab));
    gl_rect_2d(441, button(this, "tab_profile")->getRect().mBottom, W, button(this, "tab_profile")->getRect().mBottom - 1, c.text % .08f);

    if (mTab == "profile")
    {
        AeloRPDraw::text("PROFILE PICTURE", 476, H - 112, c.muted, true, 300);
        const LLRect thumb(476, H - 126, 540, H - 190);
        const F32 shown = AeloRPDraw::arrived(mTexture.get());
        if (shown < 1.f)
        {
            LLAvatarName avatar;
            AurexaProfileDraw::ellipse(thumb, avatarColor(gAgentID));
            AeloRPDraw::text(firstLetter(LLAvatarNameCache::get(gAgentID, &avatar) ? avatar.getDisplayName() : std::string()), thumb.getCenterX(),
                thumb.getCenterY(), AeloAvatarPortrait::letterInk(avatarColor(gAgentID)), true, 60, 1, false);
        }
        if (shown > 0.f) AeloRPDraw::rounded(thumb, 32.f, LLColor4::white % shown, LLColor4::white % shown, mTexture.get());
        AeloRPDraw::outlined(this, button(this, "p_choose"), "Choose a picture");
        AeloRPDraw::text("Or drag a texture from your inventory onto it", 560, H - 178, c.muted, false, 400);

        auto* about = getChild<LLTextEditor>("p_about");
        const auto& a = about->getRect();
        AeloRPDraw::text("ABOUT", a.mLeft, a.mTop + 14, c.muted, true, 200);
        const std::string count = std::to_string(utf8str_to_wstring(about->getText()).size()) + " letters";
        if (mLoaded) AeloRPDraw::text(count, a.mRight, a.mTop + 14, c.muted, false, 120, 2);
        else AeloRPDraw::text("Loading your About\xE2\x80\xA6", a.mLeft + 10, a.mTop - 16, c.muted, false, a.getWidth() - 20);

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
        AeloRPDraw::outlined(this, button(this, "p_full"), "Picks, classifieds, real life");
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
        const LLColor4 tried = AeloAppearance::readable(c.accent, AurexaProfileDraw::mix(c.surface, c.text, .06f), 4.7f);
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
            // The chosen plate may be coloured, so its second line is a little stronger.
            const LLColor4 quiet = i == mSlot ? AurexaProfileDraw::mix(c.muted, c.text, .85f) : c.muted;
            AeloRPDraw::text(slots[i].title, b.mLeft + 14, b.getCenterY() + 8, c.text, i == mSlot, b.getWidth() - 20);
            AeloRPDraw::text(current, b.mLeft + 14, b.getCenterY() - 6, !mTrying.has(slots[i].kind) ? quiet : i == mSlot ? c.text : tried, false,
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
        // How many there are, or why they cannot be shown: a longer reason stands beside the first tile.
        const std::string state = mWardrobeStatus.empty() ? std::to_string(items.size() - 1) + " owned" : mWardrobeStatus;
        const S32 beside = 690 + AeloRPDraw::textWidth(slots[mSlot].title, true, false) + 12, free = find->getRect().mLeft - 12 - beside;
        if (AeloRPDraw::textWidth(state, false) <= free) AeloRPDraw::text(state, beside, H - 110, c.muted, false, free);
        else
        {
            S32 y = H - 178;
            for (const auto& line : wrap(state, W - 830, 3))
            {
                AeloRPDraw::text(line, 810, y, c.muted, false, W - 826);
                y -= 18;
            }
        }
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
            using AurexaProfileDraw::mix;
            const F32 chosen = llclamp(AeloStandard::glide(tile, AeloFluid::Part(11), tryingThis ? 1.f : 0.f, AeloFluid::quick), 0.f, 1.f);
            const LLColor4 rim = mix(c.text % (.12f + .18f * AeloRPDraw::over(this, tile)), c.accent, chosen);
            AeloRPDraw::rounded(b, 12.f, rim, rim);
            LLRect face(b);
            face.stretch(tryingThis ? -2 : -1);
            const auto fill = mix(mix(c.surface, c.text, .04f), mix(c.surface, c.accent, .12f), chosen);
            AeloRPDraw::rounded(face, 11.f, fill, fill);
            const LLRect art = (kind == "banner" || kind == "nametag" || kind == "chat")
                ? LLRect(b.mLeft + 6, b.mTop - 16, b.mRight - 6, b.mTop - 88)
                : LLRect(b.getCenterX() - 36, b.mTop - 16, b.getCenterX() + 36, b.mTop - 88);
            if (id.empty())
            {
                AeloRPDraw::rounded(art, 36.f, c.text % .25f, c.text % .25f);
                LLRect empty(art);
                empty.stretch(-1);
                AeloRPDraw::rounded(empty, 35.f, fill, fill);
                AeloRPDraw::icon("close", LLRect(art.getCenterX() - 10, art.getCenterY() + 10, art.getCenterX() + 10, art.getCenterY() - 10), c.muted);
            }
            else if (kind == "banner" && AeloDecorationArt::bannerPreview(id, art, getDrawContext().mAlpha))
            {
                // Use the equipped banner's scene renderer, with its original proportions.
            }
            else if ((kind == "frame" || kind == "border" || kind == "card" || kind == "nametag" || kind == "chat") && AeloDecorationArt::profilePreview(id, art, getDrawContext().mAlpha))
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
            // Names begin with their collection, so the part that tells them apart needs a second line.
            const std::string name = item["name"].asString();
            if (tile->getToolTip() != name) tile->setToolTip(LLStringExplicit(name));
            const auto title = wrap(name, b.getWidth() - 10, 2);
            S32 baseline = b.mBottom + (title.size() > 1 ? 26 : 18);
            for (const auto& line : title)
            {
                AeloRPDraw::text(line, b.getCenterX(), baseline, c.text, false, b.getWidth() - 4, 1);
                baseline -= 15;
            }
            if (tryingThis || wearingThis)
            {
                const std::string tag = tryingThis ? "Trying on" : "Wearing";
                const S32 w = AeloRPDraw::textWidth(tag, true) + 14;
                const LLRect chip(b.mRight - 6 - w, b.mTop - 6, b.mRight - 6, b.mTop - 24);
                const LLColor4 tone = tryingThis ? c.accent : AurexaProfileDraw::mix(c.surface, c.text, .2f);
                AeloRPDraw::rounded(chip, 9.f, tone, tone);
                AeloRPDraw::text(tag, chip.getCenterX(), chip.getCenterY(), AeloAppearance::readable(tryingThis ? c.on : c.text, tone, 4.6f), true, w, 1);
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
        const bool here = AurexaStickers::ready(), busy = AurexaStickers::waiting(), editing = here && !busy;
        AeloRPDraw::text("YOUR STICKERS", pane, H - 112, c.muted, true, 300);
        const S32 placed = S32(AurexaStickers::placements().size());
        const S32 limit = S32(AurexaStickers::freePlacement() ? AurexaStickers::freePlacementLimit : AurexaStickers::placementLimit);
        if (here) AeloRPDraw::text(std::to_string(placed) + " of " + std::to_string(limit) + " placed", W - 20, H - 112, c.muted, false, 200, 2);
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
        S32 pointerX = 0, pointerY = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &pointerX, &pointerY);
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
            const bool play = editing && (b.pointInRect(pointerX, pointerY) || tile->hasFocus());
            if (auto image = AurexaStickers::image(tray[at]["id"].asString(), play, tray[at]["variant"].asInteger()))
            {
                LLRect art(b);
                art.stretch(-10);
                image->draw(art, LLColor4::white % (editing ? 1.f : .5f));
            }
        }
        // Nothing to show: still on its way, the reason it did not come, or nothing there.
        auto* help = button(this, "s_help");
        const bool offer = tray.empty() && !(busy && !here) && (!here || mStickerCategory == 0);
        if (help->getVisible() != offer) help->setVisible(offer);
        if (tray.empty())
        {
            static const char* const nothing[] = {"No stickers here yet.", "You have no favourite stickers yet.",
                "Stickers you used lately show up here.", "You have no animated stickers yet."};
            AeloRPDraw::text(here ? std::string(nothing[mStickerCategory]) : busy ? std::string("Loading your stickers\xE2\x80\xA6") :
                AurexaStickers::status(), pane, H - 190, c.muted, false, W - pane - 20);
            AeloRPDraw::outlined(this, help, here ? "Get sticker packs" : "Try again");
        }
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
        // The shared editor greets with how its own window works; here a click adds.
        std::string says = here ? AurexaStickers::status() : std::string();
        if (says.rfind("Drag a thumbnail", 0) == 0) says = "Click a sticker to add it, then drag it where you want it. Ctrl-click picks several.";
        const auto note = wrap(says, W - pane - 20, 4);
        S32 y = button(this, "s_flip")->getRect().mBottom - 26;
        for (const auto& line : note)
        {
            AeloRPDraw::text(line, pane, y, c.muted, false, W - pane - 20);
            y -= 18;
        }
        gl_rect_2d(631, 64, W, 63, c.text % .08f);
        S32 hint = 47;
        for (const auto& line : wrap("Corners resize. Turn with the top handle, the arrows or the scroll wheel.", W - pane - 280, 2))
        {
            AeloRPDraw::text(line, pane, hint, c.muted, false, W - pane - 270);
            hint -= 17;
        }
        for (const auto* name : {"s_discard", "s_save"}) button(this, name)->setEnabled(editing && placing);
        AeloRPDraw::outlined(this, button(this, "s_discard"), "Discard");
        AeloRPDraw::primary(this, button(this, "s_save"), here && busy ? "Saving\xE2\x80\xA6" : "Save stickers");
    }

    else if (mTab == "privacy")
    {
        const auto toggle = [&](const char* name, bool on, const std::string& label, const std::string& hint)
        {
            const auto* key = button(this, name);
            const auto& b = key->getRect();
            AeloRPDraw::toggle(key, b, on);
            AeloRPDraw::text(label, b.mRight + 14, b.getCenterY() + (hint.empty() ? 0 : 8), c.text, false, 420);
            if (!hint.empty()) AeloRPDraw::text(hint, b.mRight + 14, b.getCenterY() - 9, c.muted, false, 560);
        };
        AeloRPDraw::text("ON MY PROFILE", 476, H - 112, c.muted, true, 300);
        const bool card = gSavedSettings.getControl("RPActivityCardEnabled").notNull() ? gSavedSettings.getBOOL("RPActivityCardEnabled") :
            gSavedPerAccountSettings.getBOOL("RPActivityCardEnabled");
        toggle("x_card", card, "Show activity cards on profiles", "");
        toggle("x_music", RPSocial::sharing().music, "Share what I\xE2\x80\x99m listening to",
            "With those who see my activity");
        AeloRPDraw::outlined(this, button(this, "x_activity"), "Who sees my activity");

        // Badges come from Aelo. All of them show beside your name.
        std::string badges;
        for (const auto& badge : llsd::inArray(AurexaShop::accountBadges(gAgentID)))
            badges += (badges.empty() ? "" : " \xC2\xB7 ") + badge["label"].asString();
        AeloRPDraw::text("BADGES", 476, H - 262, c.muted, true, 200);
        AeloRPDraw::text(badges.empty() ? std::string("No badges yet") : "Beside your name: " + badges,
            546, H - 262, c.text, false, W - 566);

        // Groups: each one can show on your profile or stay off it.
        const auto& groups = gAgent.mGroups;
        const S32 pages = llmax(1, (S32(groups.size()) + 7) / 8);
        mGroupPage = llclamp(mGroupPage, 0, pages - 1);
        AeloRPDraw::text("GROUPS ON MY PROFILE", 476, H - 300, c.muted, true, 300);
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
            AeloRPDraw::toggle(&group, sw, group.mListInProfile);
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
        const LLColor4 wash = c.text % (.1f * AeloRPDraw::over(this, close));
        AeloRPDraw::rounded(b, 8.f, wash, wash);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 9, b.getCenterY() + 9, b.getCenterX() + 9, b.getCenterY() - 9), c.text, 2.f);
    }
}
