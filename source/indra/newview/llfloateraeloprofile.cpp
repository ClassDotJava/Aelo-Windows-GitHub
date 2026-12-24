/** Aelo Profile window from the redesign. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraeloprofile.h"
#include "llaeloclosekey.h"
#include "llaelopersoncard.h" // account names
#include "llpanelprofile.h" // real life page, friend permissions, picture upload
#include "llpanelprofileclassifieds.h"
#include "llpanelprofilepicks.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h"
#include "llaurexastickers.h"
#include "llaurexaglass.h"
#include "llaelomotion.h"
#include "llaeloavatarportrait.h"
#include "llaeloprofileportrait.h"
#include "llaeloprofileskin.h"
#include "llaelostandardtheme.h"
#include "llcallbacklist.h" // doAfterInterval
#include "lllocalcliprect.h"
#include "llsdutil.h"
#include "llviewercontrol.h"
#include "rpsocial.h"
#include "llaurexasocial.h"
#include "llaurexashoes.h"
#include "llvoavatar.h"
#include "llweb.h"
#include "lltabcontainer.h"
#include "lltexteditor.h"
#include "lltooltip.h"
#include <algorithm>
#include <array>
#include "llviewerobjectlist.h"
#include "llagent.h"
#include "llagentui.h"
#include "llslurl.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include "llavataractions.h"
#include "llavatariconctrl.h" // LLAvatarIconIDCache
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcallingcard.h"
#include "lldateutil.h"
#include "llfloaterprofiletexture.h"
#include "llfloaterreg.h"
#include "llfloaterreporter.h"
#include "llgroupactions.h"
#include "lllogchat.h"
#include "llmenugl.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llstring.h"
#include "lltooldraganddrop.h"
#include "llui.h"
#include "lluictrlfactory.h"
#include "llurlaction.h"
#include "llviewermenu.h" // is_agent_mappable
#include "llviewertexture.h"

namespace
{
const char* const tabs[] = {"about", "real", "picks", "groups", "classifieds", "notes", "details"};
const char* const tabTitles[] = {"About", "Real life", "Picks", "Groups", "Classifieds", "Notes", "My details"};
constexpr S32 tabCount = S32(std::size(tabs));
constexpr F64 askAgain = 5.;    // sooner, the viewer still waits for the last question and drops this one
constexpr S32 coverHeight = 150, leastCover = 84;
constexpr S32 identity = 156;   // name, status and tabs, from the cover down to the page
constexpr S32 lowerCards = 172; // Details and Picks, under About
constexpr S32 factsRoom = 54;   // the same facts inside About, where those cards do not fit
constexpr S32 leastAbout = 142; // its heading, three lines and the facts
constexpr S32 activityRoom = 108, activityLine = 56; // the activity card and the gap under it: whole, or on one line
constexpr S32 nameRoom = 170;   // what a name gets before the buttons make way
constexpr S32 framedWidth = 624, framedHeight = 640; // what a frame leaves for the profile once the window made room
constexpr S32 leastInside = 462; // lower than this, the pages would not fit inside it
constexpr S32 groupPitch = 40;
// Everything on a profile that can be changed from here.
constexpr const char* parts[] = {AeloProfileSave::Notes, AeloProfileSave::RealLife, AeloProfileSave::RealPicture,
    AeloProfileSave::Picture, AeloProfileSave::InSearch, AeloProfileSave::HideAge};

// The accent, as strong as words on a card need it to be.
LLColor4 linkInk(const AeloRPDraw::Colors& c)
{
    return AeloAppearance::readable(c.accent, AurexaProfileDraw::mix(c.surface, c.text, .05f), 4.6f);
}

LLColor4 avatarColor(const LLUUID& id)
{
    static const LLColor4 palette[] = {
        LLColor4(.478f, .612f, .776f, 1.f), LLColor4(.788f, .561f, .420f, 1.f), LLColor4(.561f, .702f, .541f, 1.f),
        LLColor4(.612f, .478f, .776f, 1.f), LLColor4(.776f, .627f, .478f, 1.f), LLColor4(.435f, .659f, .659f, 1.f)};
    return palette[id.mData[0] % 6];
}

// Two-tone tiles for picks until their pictures load.
LLColor4 pickTone(const LLUUID& id, S32 shade)
{
    static const LLColor4 tones[][2] = {
        {LLColor4(.227f, .310f, .431f, 1.f), LLColor4(.424f, .353f, .478f, 1.f)},
        {LLColor4(.353f, .420f, .243f, 1.f), LLColor4(.478f, .549f, .353f, 1.f)},
        {LLColor4(.420f, .290f, .243f, 1.f), LLColor4(.596f, .447f, .353f, 1.f)},
        {LLColor4(.243f, .384f, .420f, 1.f), LLColor4(.353f, .541f, .569f, 1.f)}};
    return tones[id.mData[1] % 4][shade];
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

LLPointer<LLViewerFetchedTexture> fetched(const LLUUID& id)
{
    return id.notNull() ? LLViewerTextureManager::getFetchedTexture(id, FTT_DEFAULT, true, LLGLTexture::BOOST_UI) : nullptr;
}
}

namespace
{
// Names can only be changed once in a while; say so instead of failing later.
void changeDisplayName()
{
    LLAvatarNameCache::get(gAgentID, [](const LLUUID&, const LLAvatarName& name)
    {
        const F64 now = LLDate::now().secondsSinceEpoch();
        if (name.getDisplayName().empty()) LLNotificationsUtil::add("SetDisplayNameFailedGeneric");
        else if (now + 365. * 24. * 3600. < name.mNextUpdate) LLNotificationsUtil::add("SetDisplayNameBlocked");
        else LLFloaterReg::showInstance("display_name");
    });
}

LLFloaterAeloProfile* ownWindow()
{
    return LLFloaterReg::findTypedInstance<LLFloaterAeloProfile>("profile", LLSD().with("id", gAgentID));
}
}

LLFloaterAeloProfile::LLFloaterAeloProfile(const LLSD& key) : LLAeloScrollView<LLFloaterProfile>(key) {}

LLFloaterAeloProfile::~LLFloaterAeloProfile()
{
    if (mAvatar.notNull() && LLAvatarPropertiesProcessor::instanceExists())
        LLAvatarPropertiesProcessor::getInstance()->removeObserver(mAvatar, this);
    if (auto* menu = mMenu.get()) menu->die();
}

bool LLFloaterAeloProfile::matchesKey(const LLSD& key)
{
    return key["id"].asUUID() == mKey["id"].asUUID();
}

bool LLFloaterAeloProfile::postBuild()
{
    mAboutBox = getChild<LLTextEditor>("about_text");
    mNotesBox = getChild<LLTextEditor>("notes_editor");
    mRealLife = findChild<LLPanelProfileFirstLife>("panel_profile_firstlife");
    mPickPanel = findChild<LLPanelProfilePicks>("panel_profile_picks");
    mClassifiedPanel = findChild<LLPanelProfileClassifieds>("panel_profile_classifieds");
    for (S32 i = 0; i < tabCount; ++i)
    {
        auto* tab = getChild<LLButton>(std::string("tab_") + tabs[i]);
        tab->setLabel(LLStringUtil::null);
        tab->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { showTab(tabs[i]); });
    }
    for (const auto* name : {"prof_message", "prof_teleport", "prof_friend", "prof_more", "prof_copy_id", "prof_decorate",
            "prof_favorite", "prof_readable", "act_join", "act_spotify", "act_edit", "notes_save"})
        getChild<LLButton>(name)->setLabel(LLStringUtil::null);
    getChild<LLButton>("prof_message")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::startIM(mAvatar); });
    getChild<LLButton>("prof_copy_id")->setClickedCallback([this](LLUICtrl*, const LLSD&) { copyDetail("My ID (UUID)", gAgentID.asString()); });
    getChild<LLButton>("prof_teleport")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::offerTeleport(mAvatar); });
    getChild<LLButton>("prof_friend")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        // One Edit profile window: picture, About, look and stickers.
        if (mAvatar == gAgentID) LLFloaterReg::showInstance("aelo_profile_edit", LLSD("profile"));
        else if (LLAvatarActions::isFriend(mAvatar)) openPermissions();
        else LLAvatarActions::requestFriendshipDialog(mAvatar);
    });
    getChild<LLButton>("notes_save")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        using AeloProfileSave::State;
        const auto state = AeloProfileSave::state(mAvatar, AeloProfileSave::Notes);
        if (mNotesBox->getText() != mNotes) saveNotes();
        else if (state == State::Retrying || state == State::Failed) AeloProfileSave::set(mAvatar, AeloProfileSave::Notes, mNotes);
        else if (state != State::Saving) tell("Already saved", 2.);
    });
    getChild<LLButton>("prof_more")->setClickedCallback([this](LLUICtrl*, const LLSD&) { openMenu(); });
    getChild<LLButton>("prof_decorate")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aelo_profile_edit", LLSD("look")); });
    getChild<LLButton>("prof_favorite")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        AurexaSocial::toggleFavorite(mAvatar);
        LLVOAvatar::invalidateNameTag(mAvatar);
    });
    getChild<LLButton>("prof_readable")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        mAppearanceOverride = appearance() == 2 ? (gSavedSettings.getS32("AeloProfileAppearance") >= 2 ? 0 : -1) : 2;
    });
    // Activity: join a watch room, open or find the song, or set your own.
    getChild<LLButton>("act_join")->setClickedCallback([this](LLUICtrl*, const LLSD&) { RPSocial::requestWatch(mAvatar); });
    getChild<LLButton>("act_spotify")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        RPSocial::openMusic(mActivity);
    });
    getChild<LLButton>("act_edit")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mAvatar == gAgentID && AurexaShop::socialAvailable()) LLFloaterReg::showInstance("rp_activity", LLSD(mAvatar));
    });
    // A picture for your real life is sent from its own page.
    mRealLife->setNews([this](const std::string& note, bool busy) { tell(note, busy ? 60. : 4.); });
    showTab("about");
    return true;
}

// Starts showing one person. The pages inside listen for the answers themselves.
void LLFloaterAeloProfile::watch(const LLUUID& avatar)
{
    auto* processor = LLAvatarPropertiesProcessor::getInstance();
    if (mAvatar.notNull()) processor->removeObserver(mAvatar, this);
    mAvatar = avatar;
    mLoaded = false;
    mFresh = true;
    mGrown = false;
    mAskedAt = LLFrameTimer::getElapsedSeconds();
    mAnswer = LLSD();
    mAbout.clear();
    mNotes.clear();
    mNotesSeen.clear();
    mNotesBox->setText(LLStringUtil::null);
    mNotesBox->setEnabled(false);
    mGroups.clear();
    mPicks.clear();
    // The pages inside save your real life themselves; this window says how it went.
    mStarted.clear();
    if (mAvatar == gAgentID) mStarted = {AeloProfileSave::RealLife, AeloProfileSave::RealPicture};
    mHeard = AeloProfileSave::changes();
    for (const auto* part : parts) mSaves[part] = AeloProfileSave::state(mAvatar, part);
    processor->addObserver(mAvatar, this);
    mRealLife->onOpen(mAvatar);
    mPickPanel->onOpen(mAvatar);
    mClassifiedPanel->onOpen(mAvatar);
    mRealLife->setIsLoading();
    mPickPanel->setIsLoading();
}

void LLFloaterAeloProfile::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    const auto id = key["id"].asUUID();
    if (id.isNull()) return;
    if (id != mAvatar) watch(id);
    if (mTab == "details" && mAvatar != gAgentID) showTab("about");
    // A fresh answer fills the pages again, so it never replaces unsaved work.
    if (!unsaved())
    {
        LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(mAvatar);
        mNextAsk = LLFrameTimer::getElapsedSeconds() + askAgain;
    }
    const auto tab = key["tab"].asString();
    for (const auto* name : tabs)
        if (tab == name && (tab != "details" || mAvatar == gAgentID)) showTab(tab);
}

void LLFloaterAeloProfile::onClose(bool app_quitting)
{
    if (isScrolling()) gFocusMgr.setMouseCapture(nullptr);
    clearScrollBars();
    saveNotes(); // sent on its way; nothing waits for it, quitting neither
    Window::onClose(app_quitting);
}

void LLFloaterAeloProfile::onClickCloseBtn(bool app_quitting)
{
    if (app_quitting || !unsaved())
    {
        closeFloater(app_quitting);
        return;
    }
    const bool unpublished = mClassifiedPanel->hasNewClassifieds();
    LLNotificationsUtil::add(unpublished ? "ProfileUnpublishedClassified" : "ProfileUnsavedChanges", LLSD(), LLSD(),
        [handle = getHandle(), unpublished](const LLSD& notification, const LLSD& response)
        {
            auto* self = dynamic_cast<LLFloaterAeloProfile*>(handle.get());
            const S32 option = LLNotificationsUtil::getSelectedOption(notification, response);
            if (!self || option > 1 || (unpublished && option != 0)) return;
            if (!unpublished && option == 0)
            {
                self->mRealLife->commitUnsavedChanges();
                self->mPickPanel->commitUnsavedChanges();
                self->mClassifiedPanel->commitUnsavedChanges();
            }
            self->closeFloater();
        });
}

// Notes save themselves, so only the pages inside can hold unsaved work.
bool LLFloaterAeloProfile::unsaved() const
{
    return mRealLife->hasUnsavedChanges() || mPickPanel->hasUnsavedChanges() || mClassifiedPanel->hasUnsavedChanges();
}

void LLFloaterAeloProfile::createPick(const LLPickData& data)
{
    showTab("picks");
    mPickPanel->createPick(data);
}

void LLFloaterAeloProfile::showPick(const LLUUID& pick_id)
{
    if (pick_id.notNull()) mPickPanel->selectPick(pick_id);
    showTab("picks");
}

void LLFloaterAeloProfile::showClassified(const LLUUID& classified_id, bool edit)
{
    if (classified_id.notNull()) mClassifiedPanel->selectClassified(classified_id, edit);
    showTab("classifieds");
}

void LLFloaterAeloProfile::createClassified()
{
    mClassifiedPanel->createClassified();
    showTab("classifieds");
}

void LLFloaterAeloProfile::processProperties(void* data, EAvatarProcessorType type)
{
    if (!data) return;
    if (type == APT_PICK_INFO)
    {
        const auto* info = static_cast<const LLPickData*>(data);
        if (info->creator_id != mAvatar || info->snapshot_id.isNull()) return;
        for (auto& pick : mPicks)
            if (pick.id == info->pick_id) pick.texture = fetched(info->snapshot_id);
        return;
    }
    // Never APT_PROPERTIES_LEGACY: that older reply is a different, smaller
    // record with About cut short and no notes, age choice, groups or picks.
    if (type != APT_PROPERTIES) return;
    const auto* avatar = static_cast<const LLAvatarData*>(data);
    if (avatar->avatar_id != mAvatar) return;
    mBorn = avatar->born_on;
    mPartner = avatar->partner_id;
    mPayment = LLAvatarPropertiesProcessor::paymentInfo(avatar);
    mAccount = LLAeloPersonCard::accountName(*avatar);
    mRealEmpty = avatar->fl_about_text.empty() && avatar->fl_image_id.isNull();
    mGroups.clear();
    for (const auto& group : avatar->group_list) mGroups.push_back({group.group_id, group.group_insignia_id, group.group_name, nullptr});
    std::stable_sort(mGroups.begin(), mGroups.end(), [](const Group& a, const Group& b) { return LLStringUtil::compareDict(a.name, b.name) < 0; });
    // Keep the pictures that already arrived for the same picks.
    const auto before = mPicks;
    mPicks.clear();
    for (const auto& pick : avatar->picks_list)
    {
        const auto had = std::find_if(before.begin(), before.end(), [&pick](const Pick& old) { return old.id == pick.first; });
        mPicks.push_back({pick.first, pick.second, had == before.end() ? LLPointer<LLViewerFetchedTexture>() : had->texture});
    }
    // The Picks page asks about every pick as it builds its tabs, and those
    // answers reach this window too: that is where the pictures come from.

    mAnswer = LLSD().with(AeloProfileSave::About, avatar->about_text).with(AeloProfileSave::Notes, avatar->notes)
        .with(AeloProfileSave::Picture, avatar->image_id).with(AeloProfileSave::HideAge, avatar->hide_age)
        .with(AeloProfileSave::InSearch, (avatar->flags & AVATAR_ALLOW_PUBLISH) != 0);
    mAnsweredAt = LLFrameTimer::getElapsedSeconds();
    show();
    // Their small portraits elsewhere show the picture they have now.
    LLAvatarIconIDCache::getInstance()->add(mAvatar, mImage);
    if (!mLoaded) mPage.snap(0.f);
    mNotesBox->setEnabled(true);
    mLoaded = true;
    showTab(mTab);
}

// What you changed since the grid answered shows at once, whichever window you
// changed it in, and never steps back to an older copy.
void LLFloaterAeloProfile::show()
{
    const auto now = [this](const char* part) { return AeloProfileSave::latest(mAvatar, part, mAnswer[part], mAnsweredAt); };
    mHideAge = now(AeloProfileSave::HideAge).asBoolean();
    mInSearch = now(AeloProfileSave::InSearch).asBoolean();
    if (const auto image = now(AeloProfileSave::Picture).asUUID(); !mLoaded || image != mImage)
    {
        mImage = image;
        mTexture = fetched(image);
    }
    // Setting the same words again would scroll them back to the top.
    if (const auto about = now(AeloProfileSave::About).asString(); !mLoaded || about != mAbout)
    {
        mAbout = about;
        mAboutBox->setValue(about.empty() ? std::string("Nothing written here yet.") : about);
    }
    // Words you are writing are never replaced.
    if (const auto notes = now(AeloProfileSave::Notes).asString(); !mLoaded || (notes != mNotes && mNotesBox->getText() == mNotes))
    {
        mNotesBox->setText(notes);
        mNotes = mNotesSeen = mNotesBox->getText(); // as the box holds it, so nothing looks typed
    }
}

void LLFloaterAeloProfile::hear()
{
    if (!mLoaded || mHeard == AeloProfileSave::changes()) return;
    mHeard = AeloProfileSave::changes();
    show();
    using AeloProfileSave::State;
    for (const std::string part : parts)
    {
        const auto state = AeloProfileSave::state(mAvatar, part);
        auto& last = mSaves[part];
        if (state == last) continue;
        last = state;
        // What you wrote there is still yours to save.
        if (state == State::Failed && part == AeloProfileSave::RealLife) mRealLife->saveFailed();
        // What another window saves, that window tells.
        if (!mStarted.count(part)) continue;
        const bool notes = part == AeloProfileSave::Notes;
        if (state == State::Saving) tell("Saving\xE2\x80\xA6", 30.);
        else if (state == State::Retrying) tell(notes ? "Your notes did not save yet. Trying again soon." : "That did not save yet. Trying again soon.");
        else if (state == State::Failed) tell(notes ? "Your notes could not be saved. Press Save notes to try again." :
            "That could not be saved. Try again in a moment.", 8.);
        else if (state != State::Saved) continue;
        else if (notes) tell("Notes saved");
        else if (part == AeloProfileSave::RealLife) tell("Real life saved");
        else if (part == AeloProfileSave::InSearch) tell(mInSearch ? "You show in search" : "You are hidden from search");
        else if (part == AeloProfileSave::HideAge) tell(mHideAge ? "Your age is hidden" : "Your age shows again");
        else if (part == AeloProfileSave::Picture)
        {
            tell(mImage.isNull() ? "Picture removed" : "Picture saved");
            refreshOwn();
        }
        else tell("Picture saved");
    }
}

void LLFloaterAeloProfile::tell(const std::string& note, F64 seconds)
{
    mSaveNote = note;
    mSaveNoteUntil = LLFrameTimer::getElapsedSeconds() + seconds;
}

// Private notes save by themselves a moment after you stop typing, when you
// leave the page and when the window closes.
void LLFloaterAeloProfile::saveNotes()
{
    if (!mLoaded || mAvatar.isNull()) return;
    const std::string text = mNotesBox->getText();
    if (text == mNotes) return;
    mNotes = text;
    mStarted.insert(AeloProfileSave::Notes);
    AeloProfileSave::set(mAvatar, AeloProfileSave::Notes, text);
}

// One of your own settings. It shows at once, and goes back if it cannot be saved.
void LLFloaterAeloProfile::saveField(const std::string& field, const LLSD& value)
{
    mStarted.insert(field);
    AeloProfileSave::set(gAgentID, field, value);
}

bool LLFloaterAeloProfile::answered(LLSD& answer, F64& when)
{
    const auto* open = ownWindow();
    if (!open || !open->mLoaded) return false;
    answer = open->mAnswer;
    when = open->mAnsweredAt;
    return true;
}

void LLFloaterAeloProfile::refreshOwn(F32 seconds)
{
    const auto ask = []
    {
        const auto* open = ownWindow();
        if (!open || !open->mLoaded || !open->unsaved()) LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(gAgentID);
    };
    if (seconds <= 0.f) ask();
    else doAfterInterval(ask, seconds);
}

void LLFloaterAeloProfile::showTab(const std::string& tab)
{
    if (mTab == "notes" && tab != "notes") saveNotes();
    // Picks you changed on their page show on About as well.
    if (mTab == "picks" && tab != "picks" && mLoaded && mAvatar == gAgentID) refreshOwn();
    if (mTab != tab)
    {
        mGroupTo = 0;
        mGroupAt.snap(0.f);
        mPage.snap(0.f);
    }
    mTab = tab;
    mAboutBox->setVisible(tab == "about" && mLoaded);
    mNotesBox->setVisible(tab == "notes" && mLoaded);
    getChildView("notes_save")->setVisible(tab == "notes" && mLoaded);
    mRealLife->setVisible(tab == "real" && mLoaded && (mAvatar == gAgentID || !mRealEmpty));
    mPickPanel->setVisible(tab == "picks");
    mClassifiedPanel->setVisible(tab == "classifieds");
    // Classifieds are only asked for once somebody looks at them.
    if (tab == "classifieds") mClassifiedPanel->updateData();
}

// Places the controls that depend on the window size and on who this is.
// The viewer's own page for a pick keeps a picture of one size, which would lie
// over the lines below it in a low window. Here each part takes its share.
static void arrangePick(LLPanel* pick, bool own)
{
    const S32 w = pick->getRect().getWidth(), h = pick->getRect().getHeight();
    const auto put = [pick](const char* name, bool shown, const LLRect& box)
    {
        auto* view = pick->getChildView(name);
        if (view->getVisible() != shown) view->setVisible(shown);
        if (shown && view->getRect() != box) view->setShape(box);
    };
    // From the bottom: the row that saves, what you can do there, and where it is.
    S32 y = own ? 36 : 8, x = 10;
    const S32 count = own ? 3 : 2, share = llmax(40, (w - 18 - (count - 1) * 6) / count);
    struct Does { const char* name; S32 wide; const char* label; const char* brief; };
    for (const Does& does : {Does{"teleport_btn", 100, "Teleport", "Teleport"}, Does{"show_on_map_btn", 110, "Show on map", "Map"},
            Does{"set_to_curr_location_btn", 120, "Use where I am", "Use here"}})
    {
        auto* button = pick->getChild<LLButton>(does.name);
        const bool whole = w >= 360;
        const S32 room = whole ? does.wide : llmin(does.wide, share);
        if (const LLRect box(x, y + 24, x + room, y); button->getRect() != box)
        {
            button->setShape(box);
            button->setLabel(std::string(whole ? does.label : does.brief));
        }
        x += room + 6;
    }
    y += 32;
    const bool place = h - y - 32 >= 100;
    put("pick_location", place, LLRect(10, y + 24, w - 8, y));
    if (place) y += 32;
    // Above them the picture, and beside it the title and the words.
    const S32 top = h - 6, wide = llmin(llmin(180, top - y) * 220 / 180, w - 210);
    const bool picture = wide >= 48, labels = top - y >= 134;
    put("pick_snapshot", picture, LLRect(10, top, 10 + wide, top - wide * 180 / 220));
    const S32 left = picture ? wide + 24 : 10;
    put("title_label", labels, LLRect(left, top, w - 8, top - 15));
    S32 line = top - (labels ? 17 : 0);
    put("pick_name", true, LLRect(left, line, w - 8, line - 24));
    line -= labels ? 32 : 30;
    put("description_label", labels, LLRect(left, line, w - 8, line - 15));
    if (labels) line -= 17;
    put("pick_desc", true, LLRect(left, line, w - 8, llmin(line - 10, y)));
}

void LLFloaterAeloProfile::layout()
{
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    const auto shape = [](LLView* view, const LLRect& rect)
    {
        if (view->getRect() != rect) view->setShape(rect);
    };
    const auto place = [this, &shape](const char* name, const LLRect& rect) { shape(getChildView(name), rect); };
    const bool self = mAvatar == gAgentID;
    S32 words = 0, count = 0;
    for (S32 i = 0; i < tabCount; ++i)
    {
        // Your own details are only ever offered on your own profile.
        const bool offered = self || std::string(tabs[i]) != "details";
        getChildView(std::string("tab_") + tabs[i])->setVisible(offered);
        if (!offered) continue;
        words += AeloRPDraw::textWidth(tabTitles[i], true, false);
        ++count;
    }
    // An equipped frame has a decorated edge; the profile sits inside it,
    // so nothing is drawn under the ornaments. In a window too small for
    // both, the frame steps aside until there is room again.
    {
        auto frameBounds = getLocalRect();
        frameBounds.stretch(-3);
        auto insets = appearance() == 0 ? AurexaShop::profileFrameInsets(mAvatar, &frameBounds) : std::array<S32, 4>{};
        const bool framed = insets[0] > 0 || insets[1] > 0 || insets[2] > 0 || insets[3] > 0;
        for (size_t i = 0; i < 4; ++i) insets[i] = framed ? llclamp(insets[i] + 6, 0, (i % 2 ? height : width) / 4) : 0;
        mFrameAside = framed && (width - insets[0] - insets[2] < llmax(400, words + count * 6 + 48) || height - insets[1] - insets[3] < leastInside);
        if (mFrameAside) insets.fill(0);
        mInL = insets[0];
        mInT = insets[1];
        mInR = insets[2];
        mInB = insets[3];
        if (framed && !mFrameAside && !mGrown)
        {
            // Between frames: the window must not move while it is being drawn.
            mGrown = true;
            doOnIdleOneTime([handle = getHandle()] { if (auto* self = static_cast<LLFloaterAeloProfile*>(handle.get())) self->makeRoom(); });
        }
    }
    const S32 L = mInL, R = width - mInR, TOP = height - mInT;
    AeloCloseKey::place(this, LLRect(R - 44, TOP - 12, R - 12, TOP - 44));

    // What the page has room for, from the best down to what always fits. The
    // cover gives way first, then the two lower cards, then the activity card.
    struct Plan { S32 cover, activity; bool cards; };
    const S32 open = TOP - mInB - identity - 24;
    const S32 tallest = llclamp((R - L) * coverHeight / 780, leastCover, coverHeight); // a banner keeps its proportions
    const auto plan = [&](bool busy) -> Plan
    {
        const S32 whole = busy ? activityRoom : 0, line = busy ? activityLine : 0;
        if (const S32 spare = open - whole - lowerCards - 16 - 100; spare >= leastCover) return {llmin(spare, tallest), whole, true};
        for (const S32 room : {whole, line})
            if (open - room - leastAbout >= leastCover) return {llclamp(open - room - 190, leastCover, tallest), room, false};
        return {leastCover, 0, false};
    };
    const auto quiet = plan(false), busy = plan(true);
    // The activity card, when there is one, comes first on About.
    const bool social = AurexaShop::socialAvailable();
    auto activity = RPSocial::profileActivity(mAvatar);
    const bool active = bool(activity) && social;
    mHasActivity = active && busy.activity > 0;
    mActivityChip = active && !mHasActivity;
    if (active) mActivity = std::move(activity);
    if (busy.activity > 0) mActivityRoom = busy.activity;
    // Room opens for it, and the rest slides down, unless it was there from the start.
    const auto& fits = mHasActivity ? busy : quiet;
    mRoom.show(mHasActivity);
    if (mFresh)
    {
        mRoom.spring.snap(mHasActivity ? 1.f : 0.f);
        mCoverAt.snap(F32(fits.cover));
    }
    AeloMotion::step(mRoom);
    AeloMotion::step(mCoverAt, F32(fits.cover), AeloMotion::gentle);
    mCover = ll_round(mCoverAt.value);
    const S32 tabTop = TOP - mCover - 102, contentTop = TOP - mCover - identity, contentBottom = mInB + 24;
    // Cards that come or go fade with the rest of the page.
    const bool cards = fits.cards && contentTop - ll_round(F32(mActivityRoom) * mRoom.amount()) - contentBottom - lowerCards - 16 >= 60;
    if (cards != mCards && !mFresh) mPage.snap(0.f);
    mCards = cards;
    mFresh = false;

    place("deco_banner", LLRect(L, TOP, R, TOP - mCover));
    // The name comes first. Where the buttons would leave it too little room
    // they move up onto the cover, and what does not fit there is in the menu.
    const bool friendNow = !self && LLAvatarActions::isFriend(mAvatar);
    const std::string bond = self ? "Edit profile" : friendNow ? "Friends" : "Add friend";
    const auto wide = [](const std::string& label) { return label.size() < 4 ? 40 : AeloRPDraw::textWidth(label, false, false) + 28; }; // a sign or a word
    const S32 first = wide("") + 8 + wide(bond) + (self ? 0 : 8 + wide("Message"));
    const S32 second = 8 + (self ? wide("Copy ID") : wide("")), third = 8 + wide(self ? "Decorate" : "Teleport");
    // A decorated border makes the picture larger; the name starts after it.
    const S32 nameLeft = AeloProfilePortrait::header(appearance() < 2 && AurexaShop::profileBorderEquipped(mAvatar)).text;
    const S32 beside = R - L - 24 - nameLeft - 12 - nameRoom;
    const bool above = beside < first + second;
    const S32 spare = (above ? R - L - 24 - nameLeft : beside) - first;
    mSecond = spare >= second;
    mRoomy = spare >= second + third;
    const S32 cy = TOP - mCover + (above ? 21 : -30);
    S32 right = R - 24;
    const auto button = [&](const char* name, const std::string& label, bool shown)
    {
        getChildView(name)->setVisible(shown);
        if (!shown) return;
        const S32 w = wide(label);
        place(name, LLRect(right - w, cy + 17, right, cy - 17));
        right -= w + 8;
    };
    button("prof_more", "", true);
    button("prof_favorite", "", !self && mSecond);
    button("prof_decorate", "Decorate", self && mRoomy);
    button("prof_copy_id", "Copy ID", self && mSecond);
    button("prof_friend", bond, true);
    button("prof_teleport", "Teleport", !self && mRoomy);
    button("prof_message", "Message", !self);
    mNameRight = above ? R - 24 : right - 4;
    {
        const bool decorations = gSavedSettings.getBOOL("AurexaProfileDecorations");
        getChildView("prof_readable")->setVisible(decorations);
        place("prof_readable", LLRect(R - 44 - 8 - 96, TOP - 12, R - 44 - 8, TOP - 44));
    }
    // Name, username line and a row of status chips sit above the tabs. Every
    // tab stays in reach in a narrow window: they close up together.
    const S32 gap = llclamp((R - L - 48 - words) / llmax(1, count), 6, 30);
    S32 x = L + 24;
    for (S32 i = 0; i < tabCount; ++i)
    {
        const std::string name = std::string("tab_") + tabs[i];
        if (!getChildView(name)->getVisible()) continue;
        const S32 w = AeloRPDraw::textWidth(tabTitles[i], true, false) + gap;
        place(name.c_str(), LLRect(x, tabTop, x + w, tabTop - 34));
        x += w;
    }
    const bool onAbout = mTab == "about" && mLoaded && (!mHasActivity || mRoom.amount() > .9f);
    {
        const bool slim = mActivityRoom < activityRoom;
        S32 actionRight = R - (slim ? 34 : 40);
        const S32 actionY = contentTop - (slim ? 22 : 46);
        const auto action = [&](const char* name, const std::string& label, bool shown)
        {
            getChildView(name)->setVisible(shown);
            if (!shown) return;
            const S32 w = AeloRPDraw::textWidth(label, false) + 26;
            place(name, LLRect(actionRight - w, actionY + 15, actionRight, actionY - 15));
            actionRight -= w + 8;
        };
        // The Activity window is yours alone: there is nothing to set on someone else's.
        const bool song = !mActivity.spotifyTrack.empty() || !mActivity.musicFind.empty();
        action("act_edit", mHasActivity ? "Edit" : mActivityChip ? "Edit activity" : "Set your activity", onAbout && social && self);
        action("act_spotify", mActivity.spotifyTrack.empty() ? "Find song" : "Open in Spotify", onAbout && mHasActivity && song);
        action("act_join", mActivity.watchJoin ? "Join room" : "Request to join",
            onAbout && mHasActivity && (mActivity.watchJoin || mActivity.watchRequest) && !song);
        if (!mHasActivity && self && onAbout && social)
            place("act_edit", LLRect(R - 34 - 150, contentTop - 4, R - 34, contentTop - 30));
    }
    const auto about = aboutCard();
    shape(mAboutBox, LLRect(about.mLeft + 12, about.mTop - 34, about.mRight - 8, about.mBottom + (mCards ? 10 : factsRoom)));
    // Page cards fill what is left; the pages inside scroll on their own.
    const LLRect page(L + 24, contentTop, R - 24, contentBottom);
    shape(mNotesBox, LLRect(page.mLeft + 16, page.mTop - 34, page.mRight - 16, page.mBottom + 48));
    place("notes_save", LLRect(page.mRight - 16 - 110, page.mBottom + 40, page.mRight - 16, page.mBottom + 10));
    shape(mRealLife, LLRect(page.mLeft + 8, page.mTop - 32, page.mRight - 8, page.mBottom + 8));
    shape(mPickPanel, LLRect(page.mLeft + 8, page.mTop - 10, page.mRight - 8, page.mBottom + 8));
    shape(mClassifiedPanel, LLRect(page.mLeft + 8, page.mTop - 10, page.mRight - 8, page.mBottom + 8));
    if (mTab == "picks")
        if (auto* pages = mPickPanel->findChild<LLTabContainer>("tab_picks"))
            if (auto* pick = pages->getCurrentPanel()) arrangePick(pick, self);
}

// A frame takes its room from the profile, so the window grows by what the
// profile misses. A window you made smaller yourself stays as it is.
void LLFloaterAeloProfile::makeRoom()
{
    const LLRect before(getRect());
    LLRect box(before);
    if (isMinimized() || !getVisible() || box.getWidth() < 780 || box.getHeight() < 760) return;
    const LLRect space = gFloaterView->getSnapRect();
    const S32 wide = llmax(box.getWidth(), llmin(space.getWidth(), framedWidth + mInL + mInR));
    const S32 tall = llmax(box.getHeight(), llmin(space.getHeight(), framedHeight + mInT + mInB));
    if (wide == box.getWidth() && tall == box.getHeight()) return;
    box.setLeftTopAndSize(box.mLeft - (wide - box.getWidth()) / 2, box.mTop, wide, tall);
    setShape(box);
    gFloaterView->adjustToFitScreen(this, false);
    // Only this profile needs the room. The next one opens at the size you chose.
    if (!mRectControl.empty()) getControlGroup()->setRect(mRectControl, before);
}

// About takes whatever room the activity and the two lower cards leave.
LLRect LLFloaterAeloProfile::aboutCard() const
{
    return LLRect(mInL + 24, getRect().getHeight() - mInT - mCover - identity - ll_round(F32(mActivityRoom) * mRoom.amount()),
        getRect().getWidth() - mInR - 24, mInB + 24 + (mCards ? lowerCards + 16 : 0));
}

F32 LLFloaterAeloProfile::over(const void* who, const LLRect& box)
{
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
    return llclamp(AeloStandard::glide(who, AeloFluid::Part::Show, !isScrolling() && box.pointInRect(x, y) ? 1.f : 0.f, AeloFluid::quick), 0.f, 1.f);
}

std::vector<LLFloaterAeloProfile::Detail> LLFloaterAeloProfile::details() const
{
    std::vector<Detail> rows;
    const auto add = [&rows](const std::string& label, const std::string& value)
    {
        if (!value.empty()) rows.push_back({label, value});
    };
    add("My ID (UUID)", gAgentID.asString());
    LLAvatarName name;
    if (LLAvatarNameCache::get(gAgentID, &name))
    {
        add("Username", name.getAccountName());
        add("Display name", name.getDisplayName(true));
        add("Full name for scripts", name.getUserName());
        add("Web profile", getProfileURL(name.getAccountName()));
    }
    add("Profile link", LLSLURL("agent", gAgentID, "about").getSLURLString());
    LLSLURL here;
    LLAgentUI::buildSLURL(here);
    add("Link to where I am", here.getSLURLString());
    if (gAgent.getGroupID().notNull()) add("Active group ID", gAgent.getGroupID().asString());
    if (mLoaded && mBorn.secondsSinceEpoch() > 0.) add("Joined", mBorn.asString().substr(0, 10));
    return rows;
}

void LLFloaterAeloProfile::copyDetail(const std::string& what, const std::string& value)
{
    if (value.empty()) return;
    getWindow()->copyTextToClipboard(utf8str_to_wstring(value));
    mCopied = what;
    mCopiedUntil = LLFrameTimer::getElapsedSeconds() + 2.;
}

void LLFloaterAeloProfile::drawDetails(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const auto rows = details();
    const bool fresh = LLFrameTimer::getElapsedSeconds() < mCopiedUntil;

    // One button takes everything as plain text, ready to paste.
    const std::string everything = "everything";
    const std::string label = fresh && mCopied == everything ? "Copied" : "Copy everything";
    const S32 buttonWidth = AeloRPDraw::textWidth("Copy everything", true, false) + 28;
    const LLRect all(area.mRight - buttonWidth, area.mTop, area.mRight, area.mTop - 30);
    const S32 hintRoom = all.mLeft - area.mLeft - 12;
    std::string hint = "Click a line to copy it. Your ID is safe to share: nobody can sign in with it.";
    if (AeloRPDraw::textWidth(hint, false) > hintRoom) hint = "Click a line to copy it.";
    AeloRPDraw::text(hint, area.mLeft, all.getCenterY(), c.muted, false, hintRoom);
    const auto away = AeloAppearance::luminance(c.on) > .5f ? LLColor4::black : LLColor4::white;
    const auto fill = AurexaProfileDraw::mix(c.accent, away, .12f * over(&mCopied, all));
    AeloRPDraw::rounded(all, 8.f, fill, fill);
    AeloRPDraw::text(label, all.getCenterX(), all.getCenterY(), c.on, true, buttonWidth - 12, 1, false);
    std::string text;
    for (const auto& row : rows) text += row.label + ": " + row.value + "\n";
    mHits.emplace_back(all, [this, everything, text] { copyDetail(everything, text); });

    // Rows share the room there is, and the list scrolls where that is too little.
    const LLRect list(area.mLeft, all.mBottom - 10, area.mRight, area.mBottom);
    const bool stacked = area.getWidth() < 470; // the value under its name, so an ID is read whole
    const S32 pitch = stacked ? 46 : llclamp(list.getHeight() / llmax(1, S32(rows.size())), 28, 42);
    const S32 most = llmax(0, S32(rows.size()) * pitch - 4 - list.getHeight());
    mGroupTo = llclamp(mGroupTo, 0, most);
    AeloMotion::step(mGroupAt, F32(mGroupTo), AeloMotion::snappy);
    const S32 column = llclamp(area.getWidth() / 4, 128, 190), copyWidth = 64;
    scrollBar(list, list.mRight + 7, most, mGroupTo, c.text, &mGroupAt);
    const LLColor4 quiet = AeloAppearance::readable(c.muted, AurexaProfileDraw::mix(c.surface, c.text, .10f), 4.6f);
    const LLLocalClipRect clip(list);
    S32 y = list.mTop + ll_round(mGroupAt.value);
    for (size_t i = 0; i < rows.size() && i < std::size(mRows); ++i, y -= pitch)
    {
        const auto& row = rows[i];
        const LLRect box(area.mLeft, y, area.mRight, y - pitch + 4);
        if (box.mBottom >= list.mTop) continue;
        if (box.mTop <= list.mBottom) break;
        LLRect part(box);
        part.intersectWith(list);
        const bool done = fresh && mCopied == row.label;
        const F32 lit = over(&mRows[i], part);
        const auto face = AurexaProfileDraw::mix(c.surface, c.text, .10f + .06f * lit);
        AeloRPDraw::rounded(box, 8.f, face, face);
        const S32 valueLeft = box.mLeft + (stacked ? 14 : column);
        AeloRPDraw::text(row.label, box.mLeft + 14, box.getCenterY() + (stacked ? 9 : 0), quiet, false, stacked ? box.getWidth() - copyWidth - 30 : column - 20);
        AeloRPDraw::text(row.value, valueLeft, box.getCenterY() - (stacked ? 9 : 0), c.text, row.label == rows.front().label,
            box.mRight - copyWidth - 16 - valueLeft);
        AeloRPDraw::text(done ? "Copied" : "Copy", box.mRight - 14, box.getCenterY(),
            done ? c.good : AurexaProfileDraw::mix(quiet, c.text, lit), done, copyWidth, 2, false);
        mHits.emplace_back(part, [this, row] { copyDetail(row.label, row.value); });
    }
}

S32 LLFloaterAeloProfile::appearance() const
{
    if (!gSavedSettings.getBOOL("AurexaProfileDecorations")) return 2;
    if (mAppearanceOverride >= 0) return mAppearanceOverride;
    return llclamp(gSavedSettings.getS32("AeloProfileAppearance"), 0, 2);
}

bool LLFloaterAeloProfile::stickersShown() const
{
    // Stickers could cover the pages you came here to read, copy or write on.
    if (appearance() != 0 || (mTab != "about" && mTab != "groups")) return false;
    for (const auto& entry : llsd::inArray(gSavedPerAccountSettings.getLLSD("AeloHiddenProfileStickers")))
        if (entry.asUUID() == mAvatar) return false;
    return true;
}

bool LLFloaterAeloProfile::handleHover(S32 x, S32 y, MASK mask)
{
    if (isMinimized() || isScrolling()) return Window::handleHover(x, y, mask);
    // A sticker being moved keeps moving over everything it passes.
    if (stickersShown() && AurexaStickers::hover(this, x, y)) return true;
    for (const auto& [box, go] : mHits)
        if (box.pointInRect(x, y))
        {
            getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
    return Window::handleHover(x, y, mask);
}

bool LLFloaterAeloProfile::handleMouseUp(S32 x, S32 y, MASK mask)
{
    return (stickersShown() && AurexaStickers::mouseUp(this)) || Window::handleMouseUp(x, y, mask);
}

bool LLFloaterAeloProfile::handleToolTip(S32 x, S32 y, MASK mask)
{
    if (!isMinimized())
        for (const auto& [box, words] : mBadgeTips)
            if (box.pointInRect(x, y))
            {
                LLToolTipMgr::instance().show(words);
                return true;
            }
    return Window::handleToolTip(x, y, mask);
}

bool LLFloaterAeloProfile::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return Window::handleMouseDown(x, y, mask);
    bringToFront(x, y);
    // The close button wins over stickers and artwork drawn on top of it.
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getRect().pointInRect(x, y))
    {
        onClickCloseBtn();
        return true;
    }
    // Stickers first: on your own profile they can be moved where you like.
    if (stickersShown() && AurexaStickers::mouseDown(mAvatar, this, x, y, mask)) return true;
    if (grabScrollBar(x, y)) return true;
    for (const auto& [box, go] : mHits)
        if (box.pointInRect(x, y))
        {
            const auto run = go; // the list is rebuilt on the next draw
            run();
            return true;
        }
    return Window::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloProfile::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if ((mTab != "groups" && mTab != "details") || isMinimized()) return Window::handleScrollWheel(x, y, clicks);
    if (!isScrolling()) mGroupTo = llmax(0, mGroupTo + clicks * groupPitch); // drawing keeps it inside the list
    return true;
}

// Dropping something from your inventory onto a profile gives it to them.
bool LLFloaterAeloProfile::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo,
    EAcceptance* accept, std::string& tooltip)
{
    if (LLFloater::handleDragAndDrop(x, y, mask, drop, type, cargo, accept, tooltip) && *accept != ACCEPT_NO) return true;
    if (mAvatar.isNull() || mAvatar == gAgentID || mNotesBox->getVisible()) return true;
    LLToolDragAndDrop::handleGiveDragAndDrop(mAvatar, LLUUID::null, drop, type, cargo, accept);
    return true;
}

void LLFloaterAeloProfile::draw()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    // Right after a teleport the region may not be ready to answer yet.
    if (!mLoaded && mAvatar.notNull() && now > mNextAsk)
    {
        mNextAsk = now + askAgain;
        LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(mAvatar);
    }
    if (mLoaded && mTab == "notes")
    {
        const std::string text = mNotesBox->getText();
        if (text != mNotesSeen)
        {
            mNotesSeen = text;
            mNotesChanged = now;
        }
        if (text != mNotes && now - mNotesChanged > 2.) saveNotes();
    }
    hear();
    layout();
    AeloMotion::step(mPage, 1.f, AeloMotion::bouncy);
    const S32 look = appearance();
    const bool artwork = look < 2;
    // With a background equipped the whole profile wears its colours: words,
    // cards, buttons and boxes match the picture on every theme.
    static const AeloProfileSkin::Skin bare;
    const auto& skin = artwork ? AeloProfileSkin::of(mAvatar) : bare;
    const AeloProfileSkin::Wear wear(skin);
    const auto c = AeloRPDraw::colors();
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    LLAvatarName avatar;
    const bool named = LLAvatarNameCache::get(mAvatar, &avatar);
    const std::string name = named ? avatar.getDisplayName() : std::string("Loading\xE2\x80\xA6");
    if (named && getShortTitle() != name) setShortTitle(name); // several can be minimized side by side

    // The window paints its own rounded card: the default background would
    // cover the profile art drawn below.
    AeloRPDraw::window(this, 14.f);
    // Equipped profile card: the painting behind everything, sharp, with its
    // own paper laid over it where words stand on it without a card.
    const bool decorated = skin.on;
    if (decorated)
    {
        LLRect sheet(getLocalRect());
        const F32 radius = AeloRPDraw::corners(sheet, 14.f) - 1.f;
        sheet.stretch(-1); // inside the window's own rim
        const bool banner = !AurexaShop::equipped(mAvatar)["banner"].asString().empty();
        const S32 lower = height - mInT - mCover, line = getChildView("tab_about")->getRect().mBottom;
        const F32 calm = look == 1 ? .90f : .76f, open = look == 1 ? .62f : .26f;
        AeloProfileSkin::backdrop(skin, sheet, radius, banner ? lower : sheet.mTop, look == 1 ? .7f : 1.f);
        if (!banner) AeloProfileSkin::shade(sheet, radius, lower + 56, lower, c.surface % 0.f, c.surface % calm);
        AeloProfileSkin::shade(sheet, radius, lower, line, c.surface % calm, c.surface % calm);
        AeloProfileSkin::shade(sheet, radius, line, line - 72, c.surface % calm, c.surface % open);
        AeloProfileSkin::shade(sheet, radius, line - 72, 0, c.surface % open, c.surface % open);
    }
    // Cover: a calm two-tone band in this person's colour, unless a card shows.
    if (!decorated)
        AeloRPDraw::cover(this, LLRect(mInL, height - mInT, width - mInR, height - mInT - mCover),
            AurexaProfileDraw::mix(avatarColor(mAvatar), LLColor4::black, .45f), AurexaProfileDraw::mix(c.accent, LLColor4::black, .35f));
    // Equipped banner over the cover.
    if (artwork) AurexaShop::drawProfile(mAvatar, this, getChildView("deco_banner"), nullptr);

    // The cards go down first: the About text, the notes box and the pick
    // and classified pages are widgets that sit on top of them.
    mHits.clear();
    clearScrollBars();
    drawContent();
    LLFloater::draw();

    // Identity: picture, name, username, how long they have been here.
    const S32 base = height - mInT - mCover;
    const S32 L = mInL;
    // A decorated border is drawn large, so that its artwork can be seen, and
    // the name starts after it.
    const bool borderEquipped = artwork && AurexaShop::profileBorderEquipped(mAvatar);
    const auto portrait = AeloProfilePortrait::header(borderEquipped);
    const LLRect ring(L + portrait.left, base + portrait.top, L + portrait.right, base + portrait.bottom);
    const S32 textLeft = L + portrait.text;
    if (getChildView("deco_picture")->getRect() != ring) getChildView("deco_picture")->setShape(ring);
    // A plain ring behind a picture with no decorated border. The letter stands
    // in until the picture has arrived, and the picture fades in over it.
    LLRect picture = borderEquipped ? AurexaShop::profilePortraitRect(mAvatar, ring) : ring;
    if (!borderEquipped)
    {
        AurexaProfileDraw::ellipse(ring, c.surface);
        picture.stretch(-4);
    }
    const F32 shown = AeloRPDraw::arrived(mTexture.get());
    if (shown < 1.f)
    {
        AurexaProfileDraw::ellipse(picture, avatarColor(mAvatar));
        AeloRPDraw::text(firstLetter(name), picture.getCenterX(), picture.getCenterY(), AeloAvatarPortrait::letterInk(avatarColor(mAvatar)), true, 80, 1, false);
    }
    // A decorated border draws the picture inside its own opening.
    if (shown > 0.f && !(borderEquipped && AurexaShop::drawProfilePortrait(mAvatar, ring, mTexture.get(), shown)))
        AeloRPDraw::rounded(picture, picture.getWidth() * .5f, LLColor4::white % shown, LLColor4::white % shown, mTexture.get());
    if (borderEquipped) AurexaShop::drawProfile(mAvatar, this, nullptr, getChildView("deco_picture"));
    // Every badge they have, with what it is for when the pointer rests on it.
    // All stand beside the name while they have room there; if not, all of them
    // go to the row of chips under it.
    const LLSD held = named ? AurexaShop::accountBadges(mAvatar) : LLSD();
    mBadgeTips.clear();
    const auto showBadges = [&](const RPSocial::BadgeRow& row, S32 x, S32 y)
    {
        RPSocial::drawBadges(row, x, y, 1.f);
        for (S32 i = 0; i < row.count; ++i)
        {
            const LLSD& badge = held[row.badges[i].entry];
            const std::string label = badge["label"].asString(), about = badge["description"].asString();
            mBadgeTips.emplace_back(row.box(i, x, y), about.empty() ? label : label + "\n" + about);
        }
    };
    // The name, on their name tag when they wear one, in the colours it has
    // over their head.
    const S32 nameWords = AeloRPDraw::textWidth(name, true, false), nameMost = mNameRight - textLeft;
    AeloProfileSkin::Plate tag;
    const bool hasTag = artwork && AeloProfileSkin::plate(mAvatar, textLeft, base - 24, nameMost, nameMost, tag);
    auto badges = RPSocial::nameBadges(held, RPSocial::BadgePlacement::Profile);
    const bool badgesBelow = !badges.beside(hasTag ? tag.room : nameMost, nameWords, 18);
    if (badgesBelow) badges = {};
    const bool tagged = hasTag && AeloProfileSkin::plate(mAvatar, textLeft, base - 24, nameWords + badges.space(), nameMost, tag) &&
        AeloProfileSkin::nameTag(mAvatar, tag.box, 1.f);
    const S32 nameLeft = tagged ? tag.text : textLeft, nameY = tagged ? tag.middle : base - 16;
    const S32 nameSpace = (tagged ? tag.room : nameMost) - badges.space();
    LLColor4 nameInk = tagged ? tag.ink : c.text;
    {
        AurexaTextFX::NameInk labelInk(artwork ? AurexaShop::nameEffect(mAvatar, nameInk, tagged ? tag.light : AurexaGlass::lightSurface()) : AurexaTextFX::Settings{});
        if (!tagged) nameInk = AeloAppearance::readable(nameInk, c.surface, 4.5f);
        AeloRPDraw::text(name, nameLeft, nameY, nameInk, true, nameSpace, 0, false);
    }
    showBadges(badges, nameLeft + llmin(nameSpace, nameWords), nameY);
    // Words that lie on an equipped card's art are a little stronger.
    const LLColor4 quiet = decorated ? AurexaProfileDraw::mix(c.muted, c.text, .5f) : c.muted;
    std::string sub = named ? avatar.getAccountName() : std::string();
    if (mLoaded && mBorn.secondsSinceEpoch() > 0.)
        sub += (sub.empty() ? "" : " \xC2\xB7 ") + std::string("Resident since ") + mBorn.asString().substr(0, 4);
    const bool online = mAvatar == gAgentID || LLAvatarTracker::instance().isBuddyOnline(mAvatar);
    AeloRPDraw::text(sub, textLeft, base - (tagged ? 56 : 38), quiet, false, mNameRight - textLeft);

    // Status: online, role, friend and favorite, as small chips.
    {
        S32 chipX = textLeft;
        const S32 chipY = base - (tagged ? 77 : 64);
        const auto capsule = [&](const LLRect& box)
        {
            AeloRPDraw::rounded(box, 11.f, c.text % .14f, c.text % .14f);
            LLRect face(box);
            face.stretch(-1);
            const auto fill = AurexaProfileDraw::mix(c.surface, c.text, .06f);
            AeloRPDraw::rounded(face, 10.f, fill, fill);
        };
        const auto chip = [&](const std::string& label, const LLColor4& dot, bool hasDot, bool shorten = false, const LLColor4* ink = nullptr)
        {
            const S32 whole = AeloRPDraw::textWidth(label, false) + (hasDot ? 32 : 20), w = llmin(whole, width - mInR - 24 - chipX);
            if (label.empty() || w < (shorten ? llmin(96, whole) : whole)) return; // the window ends here
            const LLRect box(chipX, chipY + 11, chipX + w, chipY - 11);
            capsule(box);
            S32 textX = box.mLeft + 10;
            if (hasDot)
            {
                AurexaProfileDraw::ellipse(LLRect(box.mLeft + 9, chipY + 4, box.mLeft + 17, chipY - 4), dot);
                textX = box.mLeft + 22;
            }
            AeloRPDraw::text(label, textX, chipY, ink ? *ink : c.text, false, box.mRight - textX - 6);
            chipX += w + 6;
        };
        const auto* other = mAvatar == gAgentID ? nullptr : dynamic_cast<LLVOAvatar*>(gObjectList.findObject(mAvatar));
        const auto* bond = mAvatar == gAgentID ? nullptr : LLAvatarTracker::instance().getBuddyInfo(mAvatar);
        if (!online && bond && bond->isRightGrantedFrom(LLRelationship::GRANT_ONLINE_STATUS)) chip("Offline", c.muted, true);
        if (online) chip(other && other->isTyping() ? "Typing\xE2\x80\xA6" : "Online", c.bar, true);
        if (badgesBelow)
        {
            auto row = RPSocial::nameBadges(held, RPSocial::BadgePlacement::Profile);
            row.limit(16);
            const S32 side = 8, most = width - mInR - 24 - chipX - 2 * side;
            row.fit(most + RPSocial::BADGE_GAP);
            if (const S32 w = row.width(); w <= most)
            {
                capsule(LLRect(chipX, chipY + 11, chipX + w + 2 * side, chipY - 11));
                showBadges(row, chipX + side - RPSocial::BADGE_GAP, chipY);
                chipX += w + 2 * side + 6;
            }
        }
        if (mActivityChip)
        {
            // What they are doing, when its card has no room: a click does what the card's button would.
            const S32 from = chipX;
            chip(mActivity.title, c.accent, true, true);
            const LLRect box(from, chipY + 11, chipX - 6, chipY - 11);
            if (chipX > from && (!mActivity.spotifyTrack.empty() || !mActivity.musicFind.empty()))
                mHits.emplace_back(box, [card = mActivity] { RPSocial::openMusic(card); });
            else if (chipX > from && (mActivity.watchJoin || mActivity.watchRequest))
                mHits.emplace_back(box, [id = mAvatar] { RPSocial::requestWatch(id); });
        }
        // Their role, in the colour it has on their name tag.
        const auto role = AeloProfileSkin::roleInk(mAvatar, c.text, AurexaProfileDraw::mix(c.surface, c.text, .06f));
        chip(AurexaShop::roleLabel(mAvatar), role == c.text ? c.accent : role, true, false, &role);
        if (mAvatar != gAgentID && LLAvatarActions::isFriend(mAvatar)) chip("Friend", c.accent, false);
        if (mAvatar != gAgentID && AurexaSocial::favorite(mAvatar)) chip("\xE2\x98\x85 Favorite", c.warnFill, false);
    }

    // Actions
    const bool self = mAvatar == gAgentID;
    const bool friendNow = !self && LLAvatarActions::isFriend(mAvatar);
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_message"), "Message");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_teleport"), "Teleport");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_decorate"), "Decorate");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_copy_id"),
        mCopied == "My ID (UUID)" && LLFrameTimer::getElapsedSeconds() < mCopiedUntil ? "Copied" : "Copy ID");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_favorite"),
        AurexaSocial::favorite(mAvatar) ? "\xE2\x98\x85" : "\xE2\x98\x86");
    if (getChildView("prof_readable")->getVisible())
        AeloRPDraw::outlined(this, getChild<LLButton>("prof_readable"), appearance() == 2 ? "Show art" : "Readable");
    if (mImage.notNull()) mHits.emplace_back(ring, [this] { showPicture(); });
    if (friendNow) AeloRPDraw::outlined(this, getChild<LLButton>("prof_friend"), "Friends");
    else AeloRPDraw::primary(this, getChild<LLButton>("prof_friend"), self ? "Edit profile" : "Add friend");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_more"), "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2");

    const S32 tabLine = getChildView("tab_about")->getRect().mBottom;
    gl_rect_2d(0, tabLine, width, tabLine - 1, c.text % .08f);
    std::vector<AeloRPDraw::Tab> row;
    const LLButton* current = nullptr;
    for (S32 i = 0; i < tabCount; ++i)
    {
        row.push_back({getChild<LLButton>(std::string("tab_") + tabs[i]), tabTitles[i]});
        if (mTab == tabs[i]) current = row.back().button;
    }
    AeloRPDraw::tabs(this, row, current, 4);

    if (getChildView("notes_save")->getVisible()) AeloRPDraw::primary(this, getChild<LLButton>("notes_save"), "Save notes");
    if (getChildView("act_edit")->getVisible())
    {
        AeloRPDraw::outlined(this, getChild<LLButton>("act_edit"), mHasActivity ? "Edit" : mActivityChip ? "Edit activity" : "Set your activity");
    }
    if (getChildView("act_spotify")->getVisible())
        AeloRPDraw::outlined(this, getChild<LLButton>("act_spotify"), mActivity.spotifyTrack.empty() ? "Find song" : "Open in Spotify");
    if (getChildView("act_join")->getVisible())
        AeloRPDraw::primary(this, getChild<LLButton>("act_join"), mActivity.watchJoin ? "Join room" : "Request to join");

    // A page that was just turned to fades in: for a moment its cards still
    // wear their own colour over the words and boxes on them.
    if (const F32 left = 1.f - AeloMotion::clamp01(mPage.value); left > .004f)
    {
        const LLColor4 veil = AurexaProfileDraw::mix(c.surface, c.text, .05f) % left;
        for (const auto& face : mFaces) AeloRPDraw::rounded(face, 11.f, veil, veil);
    }

    // The equipped frame around the window, then stickers above everything.
    if (artwork && look == 0 && !mFrameAside) AurexaShop::drawCardFrame(mAvatar, this);
    if (stickersShown())
    {
        if (AurexaStickers::freePlacement())
            AurexaStickers::draw(mAvatar, this, {}, AurexaStickers::Layer::Foreground);
        else
        {
            auto zones = AurexaStickers::bannerZones(LLRect(mInL, height - mInT, width - mInR, height - mInT - mCover));
            if (portrait.large) AeloProfilePortrait::keepClear(zones, L + portrait.right); // never on the border's artwork
            AurexaStickers::draw(mAvatar, this, zones);
        }
    }
    else AurexaStickers::clearEditorTarget(this);

    // "Saved", "Copied" and "did not save": one small note that rises at the bottom.
    mSaveNoteShown.show(!mSaveNote.empty() && now < mSaveNoteUntil);
    AeloMotion::step(mSaveNoteShown);
    if (const F32 alpha = mSaveNoteShown.alpha(); alpha > .004f)
    {
        // It keeps inside an equipped frame, in smaller letters when it is long.
        const S32 room = width - mInL - mInR - 32;
        const bool tight = AeloRPDraw::textWidth(mSaveNote, true, false) + 32 > room;
        const S32 w = llmin(room, AeloRPDraw::textWidth(mSaveNote, true, tight) + 32), x = (mInL + width - mInR - w) / 2;
        const S32 y = mInB + 12 - ll_round(mSaveNoteShown.lift());
        const LLRect box(x, y + 30, x + w, y);
        AeloRPDraw::rounded(box, 15.f, c.accent % alpha, c.accent % alpha);
        AeloRPDraw::text(mSaveNote, box.getCenterX(), box.getCenterY(), c.on % alpha, true, w - 20, 1, tight);
    }

    // Close, last so the frame and stickers never cover it.
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& box = close->getRect();
        const bool hover = AeloRPDraw::hovered(this, close);
        const LLColor4 plate = LLColor4::black % (hover ? .6f : .45f);
        AeloRPDraw::rounded(box, 8.f, plate, plate);
        AeloRPDraw::icon("close", LLRect(box.getCenterX() - 9, box.getCenterY() + 9, box.getCenterX() + 9, box.getCenterY() - 9),
            LLColor4::white, 2.f);
    }
}

// Everything below the tabs that is drawn rather than a widget.
void LLFloaterAeloProfile::drawContent()
{
    const auto c = AeloRPDraw::colors();
    const S32 top = getChild<LLButton>("tab_about")->getRect().mBottom - 20;
    const S32 left = mInL + 24, right = getRect().getWidth() - mInR - 24, bottom = mInB + 24;
    // Over a background the cards are tinted glass with a rim in its colour.
    const bool glass = AeloProfileSkin::wearing != nullptr;
    const LLColor4 plain = AurexaProfileDraw::mix(c.surface, c.text, .05f) % (glass ? .84f : 1.f);
    const LLColor4 rim = glass ? c.accent % .34f : c.text % .09f;
    mFaces.clear();
    const auto card = [&](const LLRect& box, const std::string& heading)
    {
        AeloRPDraw::rounded(box, 12.f, rim, rim);
        LLRect face(box);
        face.stretch(-1);
        AeloRPDraw::rounded(face, 11.f, plain, plain);
        mFaces.push_back(face);
        if (!heading.empty()) AeloRPDraw::text(heading, box.mLeft + 16, box.mTop - 18, c.muted, true, box.getWidth() - 32);
    };
    const LLRect page(left, top, right, bottom);
    if (mTab == "details")
    {
        card(page, "");
        drawDetails(LLRect(left + 14, top - 12, right - 14, bottom + 8));
        return;
    }
    if (mTab == "classifieds" || mTab == "picks")
    {
        card(page, "");
        return;
    }
    // The cards are there before the answer is, so nothing jumps when it comes.
    const auto line = [&](const LLRect& box, const std::string& words)
    {
        AeloRPDraw::text(words, box.mLeft + 16, box.mTop - 48, c.muted, false, box.getWidth() - 32, 0, false);
    };
    const std::string waiting = gAgent.getRegionCapability("AgentProfile").empty() ?
        "Profiles are not answering here yet. This keeps trying." : LLFrameTimer::getElapsedSeconds() - mAskedAt > 15. ?
        "Second Life is slow to answer. This keeps trying." : "Loading profile\xE2\x80\xA6";
    if (mTab == "real")
    {
        card(page, "REAL LIFE");
        if (!mLoaded) line(page, waiting);
        else if (!mRealLife->getVisible()) line(page, "Nothing written here yet.");
        return;
    }
    if (mTab == "notes")
    {
        card(page, mAvatar == gAgentID ? "NOTES TO YOURSELF \xC2\xB7 only you see these" : "YOUR PRIVATE NOTES \xC2\xB7 only you see these");
        if (!mLoaded) line(page, waiting);
        else
        {
            const std::string whole = "Saved by itself when you stop typing.";
            const S32 room = right - left - 160;
            AeloRPDraw::text(AeloRPDraw::textWidth(whole, false) > room ? "Saves by itself." : whole, left + 16, bottom + 25, c.muted, false, room);
        }
        return;
    }
    if (mTab == "groups")
    {
        card(page, mLoaded ? "GROUPS \xC2\xB7 " + std::to_string(mGroups.size()) : std::string("GROUPS"));
        if (!mLoaded) line(page, waiting);
        else if (mGroups.empty()) line(page, "No groups to show.");
        else drawGroups(LLRect(left + 12, top - 32, right - 12, bottom + 10));
        return;
    }

    if (mLoaded && mRoom.visible())
    {
        const auto& activity = mActivity;
        const bool slim = mActivityRoom < activityRoom;
        const LLRect box(left, top, right, top - mActivityRoom + (slim ? 12 : 16));
        card(box, slim ? "" : activity.category.empty() ? "ACTIVITY" : "ACTIVITY \xC2\xB7 " + activity.category);
        S32 textLeft = box.mLeft + 16;
        const S32 side = slim ? 30 : 56;
        const LLRect art(slim ? LLRect(box.mLeft + 10, box.getCenterY() + 15, box.mLeft + 40, box.getCenterY() - 15) :
            LLRect(box.mLeft + 16, box.mTop - 28, box.mLeft + 72, box.mTop - 84));
        if (auto cover = RPSocial::spotifyArtwork(activity.spotifyCover))
        {
            AeloRPDraw::rounded(art, 6.f, LLColor4::white, LLColor4::white, cover->getImage(), cover->getClipRegion());
            textLeft = art.mRight + 12;
        }
        else if (!activity.icon.empty())
        {
            AeloRPDraw::rounded(art, slim ? 8.f : 10.f, c.accent % .18f, c.accent % .18f);
            AeloRPDraw::text(activity.icon, art.getCenterX(), art.getCenterY(), c.text, true, side - 6, 1, false);
            textLeft = art.mRight + 12;
        }
        // The words end where the first button begins.
        S32 textRight = box.mRight - 16;
        for (const auto* name : {"act_edit", "act_spotify", "act_join"})
            if (auto* action = getChildView(name); action->getVisible()) textRight = llmin(textRight, action->getRect().mLeft - 12);
        if (slim)
        {
            AeloRPDraw::text(activity.title, textLeft, box.getCenterY(), c.text, true, textRight - textLeft);
            const S32 after = textLeft + AeloRPDraw::textWidth(activity.title, true) + 10;
            if (textRight - after > 40) AeloRPDraw::text(activity.subtitle, after, box.getCenterY(), c.muted, false, textRight - after);
        }
        else
        {
            AeloRPDraw::text(activity.title, textLeft, box.mTop - 37, c.text, true, textRight - textLeft, 0, false);
            AeloRPDraw::text(activity.subtitle, textLeft, box.mTop - 55, c.muted, false, textRight - textLeft);
            AeloRPDraw::text(activity.elapsed, textLeft, box.mTop - 71, c.muted, false, textRight - textLeft);
        }
        if (activity.spotifyProgress >= 0.f)
        {
            const F32 played = llclamp(AeloStandard::glide(&mActivity, AeloFluid::Part::High, llclamp(activity.spotifyProgress, 0.f, 1.f)), 0.f, 1.f);
            const S32 track = box.mBottom + (slim ? 6 : 8);
            gl_rect_2d(textLeft, track, textRight, track - 3, c.track);
            gl_rect_2d(textLeft, track, textLeft + ll_round(F32(textRight - textLeft) * played), track - 3, c.bar);
        }
    }
    const LLRect about = aboutCard();
    const auto worn = mAvatar == gAgentID ? AurexaShoes::footwearSummary() : std::string();
    card(about, worn.empty() ? "ABOUT" : "ABOUT \xC2\xB7 wearing " + worn);
    if (!mLoaded) line(about, waiting);

    // Who they are: partner, how long they have been here, account.
    struct Fact { std::string label, value; std::function<void()> go; };
    std::vector<Fact> facts;
    if (mLoaded)
    {
        LLAvatarName partner;
        if (mPartner.isNull()) facts.push_back({"Partner", "None", nullptr});
        else facts.push_back({"Partner", LLAvatarNameCache::get(mPartner, &partner) ? partner.getDisplayName() : std::string("Loading\xE2\x80\xA6"),
            [id = mPartner] { LLAvatarActions::showProfile(id); }});
        if (mBorn.secondsSinceEpoch() > 0.)
        {
            // Choosing to hide your age hides the year from other people.
            const bool hidden = mHideAge && mAvatar != gAgentID;
            facts.push_back({"Joined", mBorn.toHTTPDateString(hidden ? "%d %B" : "%d %B %Y"), nullptr});
            if (!hidden) facts.push_back({"Age", LLDateUtil::ageFromDate(mBorn, LLDate::now()), nullptr});
        }
        if (!mAccount.empty()) facts.push_back({"Account", mAccount, nullptr});
        if (!mPayment.empty()) facts.push_back({"Payment", mPayment, nullptr});
    }
    if (!mCards)
    {
        // There is no room for a card of their own, so they close this one.
        if (facts.empty()) return;
        gl_rect_2d(about.mLeft + 1, about.mBottom + factsRoom - 4, about.mRight - 1, about.mBottom + factsRoom - 5, c.text % .08f);
        const S32 start = about.mLeft + 16;
        S32 x = start, y = about.mBottom + 34;
        for (const auto& fact : facts)
        {
            // The age, the account and the payment speak for themselves.
            const S32 lead = fact.label == "Partner" || fact.label == "Joined" ? AeloRPDraw::textWidth(fact.label, false) + 6 : 0;
            const S32 room = about.mRight - 16, words = AeloRPDraw::textWidth(fact.value, bool(fact.go));
            if (x > start && x + lead + words > room)
            {
                x = start;
                y -= 20;
            }
            if (y < about.mBottom + 10) break;
            if (fact.go)
            {
                const LLRect row(x - 6, y + 10, llmin(room, x + lead + words) + 6, y - 10);
                const LLColor4 wash = c.hover % over(&mPartner, row);
                AeloRPDraw::rounded(row, 7.f, wash, wash);
                mHits.emplace_back(row, fact.go);
            }
            if (lead) AeloRPDraw::text(fact.label, x, y, c.muted, false, lead);
            AeloRPDraw::text(fact.value, x + lead, y, fact.go ? linkInk(c) : c.text, bool(fact.go), room - x - lead);
            x += lead + words + 18;
        }
        return;
    }
    const S32 half = (right - left - 16) / 2, lowerTop = bottom + lowerCards;
    const LLRect who(left, lowerTop, left + half, bottom), picks(right - half, lowerTop, right, bottom);
    card(who, "DETAILS");
    card(picks, mLoaded ? "PICKS \xC2\xB7 " + std::to_string(mPicks.size()) : std::string("PICKS"));
    if (!mLoaded) return;
    S32 y = who.mTop - 46;
    const bool close = half < 290; // the words close up in a narrow card
    const S32 column = close ? 76 : 98;
    for (const auto& fact : facts)
    {
        if (fact.go)
        {
            const LLRect row(who.mLeft + 8, y + 12, who.mRight - 8, y - 12);
            const LLColor4 wash = c.hover % over(&mPartner, row);
            AeloRPDraw::rounded(row, 7.f, wash, wash);
            mHits.emplace_back(row, fact.go);
        }
        AeloRPDraw::text(fact.label, who.mLeft + 16, y, c.muted, false, column - 20);
        AeloRPDraw::text(fact.value, who.mLeft + column, y, fact.go ? linkInk(c) : c.text, bool(fact.go), half - column - 14, 0, close);
        y -= 25;
    }

    if (mPicks.empty())
    {
        line(picks, "No picks yet");
        return;
    }
    const S32 tile = (half - 32 - 8) / 2;
    for (size_t i = 0; i < mPicks.size() && i < 2; ++i)
    {
        const auto& pick = mPicks[i];
        const S32 x = picks.mLeft + 16 + S32(i) * (tile + 8);
        const LLRect box(x, picks.mTop - 32, x + tile, picks.mTop - 32 - 96);
        const F32 lit = over(&pick, box), shown = AeloRPDraw::arrived(pick.texture.get());
        if (shown < 1.f) AeloRPDraw::rounded(box, 10.f, pickTone(pick.id, 1), pickTone(pick.id, 0));
        if (shown > 0.f)
        {
            // It comes a little closer under the pointer, inside the same frame.
            auto part = AurexaProfileDraw::cover(pick.texture->getFullWidth(), pick.texture->getFullHeight(), box.getWidth(), box.getHeight());
            const F32 in = .03f * lit, w = part.mRight - part.mLeft, h = part.mTop - part.mBottom;
            part = LLRectf(part.mLeft + w * in, part.mTop - h * in, part.mRight - w * in, part.mBottom + h * in);
            AeloRPDraw::rounded(box, 10.f, LLColor4::white % shown, LLColor4::white % shown, pick.texture.get(), part);
        }
        {
            // Its name on a shade that keeps the corners of the tile.
            const LLLocalClipRect clip(LLRect(box.mLeft, box.mBottom + 28, box.mRight, box.mBottom));
            const LLColor4 shade = LLColor4::black % ((.62f + .14f * lit) * llmax(.45f, shown));
            AeloRPDraw::rounded(box, 10.f, shade, shade);
        }
        AeloRPDraw::text(pick.name, box.mLeft + 10, box.mBottom + 14, LLColor4::white, true, box.getWidth() - 20);
        mHits.emplace_back(box, [this, id = pick.id] { showPick(id); });
    }
    const LLRect all(picks.mLeft + 10, picks.mBottom + 32, picks.mLeft + 10 + AeloRPDraw::textWidth("See all picks", true, false) + 16, picks.mBottom + 8);
    const LLColor4 wash = c.hover % over(&mPicks, all);
    AeloRPDraw::rounded(all, 7.f, wash, wash);
    AeloRPDraw::text("See all picks", all.mLeft + 8, all.getCenterY(), linkInk(c), true, all.getWidth(), 0, false);
    mHits.emplace_back(all, [this] { showTab("picks"); });
}

// Two columns of groups with their pictures. The wheel and the bar move the
// list, and it glides there.
void LLFloaterAeloProfile::drawGroups(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const S32 column = (area.getWidth() - 8) / 2, rows = (S32(mGroups.size()) + 1) / 2;
    const S32 most = llmax(0, rows * groupPitch - area.getHeight());
    mGroupTo = llclamp(mGroupTo, 0, most);
    AeloMotion::step(mGroupAt, F32(mGroupTo), AeloMotion::snappy);
    const S32 at = ll_round(mGroupAt.value);
    {
        const LLLocalClipRect clip(area);
        for (S32 i = llmax(0, at / groupPitch) * 2; i < S32(mGroups.size()); ++i)
        {
            auto& group = mGroups[size_t(i)];
            const S32 x = area.mLeft + (i % 2) * (column + 8), y = area.mTop + at - (i / 2) * groupPitch;
            if (y <= area.mBottom) break;
            const LLRect box(x, y, x + column, y - groupPitch + 4);
            LLRect part(box);
            part.intersectWith(area);
            const LLColor4 wash = c.hover % over(&group, part);
            AeloRPDraw::rounded(box, 8.f, wash, wash);
            const LLRect art(box.mLeft + 6, box.getCenterY() + 14, box.mLeft + 34, box.getCenterY() - 14);
            if (!group.texture) group.texture = fetched(group.picture);
            const F32 shown = AeloRPDraw::arrived(group.texture.get());
            if (shown < 1.f)
            {
                AeloRPDraw::rounded(art, 7.f, avatarColor(group.id), avatarColor(group.id));
                AeloRPDraw::text(firstLetter(group.name), art.getCenterX(), art.getCenterY(), AeloAvatarPortrait::letterInk(avatarColor(group.id)), true, 24, 1);
            }
            if (shown > 0.f) AeloRPDraw::rounded(art, 7.f, LLColor4::white % shown, LLColor4::white % shown, group.texture.get());
            AeloRPDraw::text(group.name, art.mRight + 10, box.getCenterY(), c.text, false, box.mRight - art.mRight - 16, 0, false);
            mHits.emplace_back(part, [id = group.id] { LLGroupActions::show(id); });
        }
    }
    scrollBar(area, area.mRight + 6, most, mGroupTo, c.text, &mGroupAt);
}

void LLFloaterAeloProfile::showPicture()
{
    auto* view = dynamic_cast<LLFloaterProfileTexture*>(mPicture.get());
    if (!view)
    {
        view = new LLFloaterProfileTexture(this);
        mPicture = view->getHandle();
        addDependentFloater(mPicture);
    }
    view->loadAsset(mImage);
    view->openFloater();
    view->setVisibleAndFrontmost(true);
}

void LLFloaterAeloProfile::openPermissions()
{
    if (!mPermissions.get())
    {
        auto* window = createProfilePermissions(this, mAvatar);
        mPermissions = window->getHandle();
        addDependentFloater(mPermissions);
        window->openFloater();
    }
    mPermissions.get()->setMinimized(false);
    mPermissions.get()->setVisibleAndFrontmost(true);
}

// The less common things, in one short menu.
void LLFloaterAeloProfile::openMenu()
{
    if (!LLMenuGL::sMenuContainer || mAvatar.isNull()) return;
    auto* menu = dynamic_cast<LLContextMenu*>(mMenu.get());
    if (!menu)
    {
        LLContextMenu::Params params;
        params.name("aelo_profile_menu");
        menu = LLUICtrlFactory::create<LLContextMenu>(params);
        LLMenuGL::sMenuContainer->addChild(menu);
        mMenu = menu->getHandle();
    }
    menu->deleteAllChildren();
    const auto add = [this, menu](const std::string& label, std::function<void()> go)
    {
        LLMenuItemCallGL::Params params;
        params.name(label);
        params.label(label);
        auto* entry = LLUICtrlFactory::create<LLMenuItemCallGL>(params);
        entry->setCommitCallback([owner = getHandle(), run = std::move(go)](LLUICtrl*, const LLSD&) { if (owner.get()) run(); });
        menu->addChild(entry);
    };
    const auto line = [menu]
    {
        LLMenuItemSeparatorGL::Params params;
        params.name("line");
        menu->addChild(LLUICtrlFactory::create<LLMenuItemSeparatorGL>(params));
    };
    const LLUUID id = mAvatar;
    LLAvatarName known;
    const bool named = LLAvatarNameCache::get(id, &known);
    const auto web = [known] { LLWeb::loadURL(getProfileURL(known.getAccountName())); };
    const auto copy = [this](const std::string& value) { copyDetail("menu", value); tell("Copied", 2.); };
    if (id == gAgentID)
    {
        add("Change my display name\xE2\x80\xA6", [] { changeDisplayName(); });
        add("Change my partner\xE2\x80\xA6", []
        {
            LLUrlAction::openURL(LLWeb::expandURLSubstitutions("https://[GRID]/my/account/partners.php", LLSD()));
        });
        line();
        add("Upload a profile picture\xE2\x80\xA6", [this]
        {
            uploadProfilePicture(this, [this](const std::string& note, bool busy) { tell(note, busy ? 60. : 4.); });
        });
        if (mImage.notNull()) add("Remove my profile picture", [this] { saveField(AeloProfileSave::Picture, LLUUID::null); });
        if (!mRoomy) add("Decorate my profile", [] { LLFloaterReg::showInstance("aelo_profile_edit", LLSD("look")); });
        if (!mSecond) add("Copy my ID", [copy, id] { copy(id.asString()); });
        if (mLoaded)
        {
            line();
            add(mInSearch ? "Hide me from search" : "Show me in search", [this] { saveField(AeloProfileSave::InSearch, !mInSearch); });
            // The grid only allows this for accounts older than a year.
            if (LLAvatarPropertiesProcessor::getInstance()->isHideAgeSupportedByServer() &&
                LLDate::now().secondsSinceEpoch() - mBorn.secondsSinceEpoch() > 365. * 24. * 3600.)
                add(mHideAge ? "Show my age to others" : "Hide my age from others", [this] { saveField(AeloProfileSave::HideAge, !mHideAge); });
        }
        line();
        add("Add a pick for where I am", [] { LLAvatarActions::createPick(); });
        add("Add a classified", [this] { createClassified(); });
        if (named) add("My web profile", web);
    }
    else
    {
        if (LLAvatarActions::canCall()) add("Call", [id] { LLAvatarActions::startCall(id); });
        if (!mSecond) add(AurexaSocial::favorite(id) ? "Remove from favorites" : "Add to favorites", [id]
        {
            AurexaSocial::toggleFavorite(id);
            LLVOAvatar::invalidateNameTag(id);
        });
        if (!mRoomy) add("Offer a teleport", [id] { LLAvatarActions::offerTeleport(id); });
        add("Ask to join them", [id] { LLAvatarActions::teleportRequest(id); });
        if (gAgent.isGodlike() || (LLAvatarTracker::instance().isBuddyOnline(id) && is_agent_mappable(id)))
            add("Show on the map", [id] { LLAvatarActions::showOnMap(id); });
        line();
        add("Give something", [id] { LLAvatarActions::share(id); });
        add("Pay", [id] { LLAvatarActions::pay(id); });
        add("Invite to a group", [id] { LLAvatarActions::inviteToGroup(id); });
        line();
        if (LLAvatarActions::isFriend(id))
        {
            add("What this friend may do\xE2\x80\xA6", [this] { openPermissions(); });
            add("Remove friend", [id] { LLAvatarActions::removeFriendDialog(id); });
        }
        if (LLLogChat::isTranscriptExist(id)) add("Chat history", [id] { LLAvatarActions::viewChatHistory(id); });
        if (named)
        {
            add("Web profile", web);
            line();
            add("Copy display name", [copy, known] { copy(known.getDisplayName(true)); });
            add("Copy username", [copy, known] { copy(known.getUserName()); });
        }
        add("Copy their ID", [copy, id] { copy(id.asString()); });
        add("Copy a link to this profile", [copy, id] { copy(LLSLURL("agent", id, "about").getSLURLString()); });
        line();
        bool off = false;
        for (const auto& entry : llsd::inArray(gSavedPerAccountSettings.getLLSD("AeloHiddenProfileStickers"))) off |= entry.asUUID() == id;
        add(off ? "Show their stickers" : "Hide their stickers", [id, off]
        {
            LLSD list = LLSD::emptyArray();
            if (!off) list.append(id);
            for (const auto& entry : llsd::inArray(gSavedPerAccountSettings.getLLSD("AeloHiddenProfileStickers")))
                if (entry.asUUID() != id && list.size() < 512) list.append(entry);
            gSavedPerAccountSettings.setLLSD("AeloHiddenProfileStickers", list);
        });
        if (LLAvatarActions::canBlock(id)) add(LLAvatarActions::isBlocked(id) ? "Unblock" : "Block", [id] { LLAvatarActions::toggleBlock(id); });
        add("Report\xE2\x80\xA6", [id, name = named ? known.getCompleteName() : std::string()] { LLFloaterReporter::showFromAvatar(id, name); });
    }
    const auto& at = getChildView("prof_more")->getRect();
    // A context menu only becomes visible through its own show(); showPopup then puts it in place.
    menu->show(at.mLeft, at.mBottom - 4, this);
    LLMenuGL::showPopup(this, menu, at.mLeft, at.mBottom - 4);
}
