/** Aelo Profile window from the redesign. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraeloprofile.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h"
#include "llaurexastickers.h"
#include "llaurexaglass.h"
#include "lllocalcliprect.h"
#include "llsdutil.h"
#include "llviewercontrol.h"
#include "rpsocial.h"
#include "llaurexasocial.h"
#include "llaurexashoes.h"
#include "llvoavatar.h"
#include "llweb.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "lltexteditor.h"
#include <array>
#include "llviewerobjectlist.h"
#include "llagent.h"
#include "llagentui.h"
#include "llslurl.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcallingcard.h"
#include "llfloaterreg.h"
#include "llgroupactions.h"
#include "llrender2dutils.h"
#include "llstring.h"
#include "lltextbox.h"
#include "llui.h"
#include "llviewertexture.h"

namespace
{
const char* const tabs[] = {"about", "picks", "groups", "classifieds", "notes", "details"};
const char* const tabTitles[] = {"About", "Picks", "Groups", "Classifieds", "Notes", "My details"};
constexpr S32 tabCount = S32(std::size(tabs));
constexpr S32 coverHeight = 150;

LLColor4 avatarColor(const LLUUID& id)
{
    static const LLColor4 palette[] = {
        LLColor4(.478f, .612f, .776f, 1.f), LLColor4(.788f, .561f, .420f, 1.f), LLColor4(.561f, .702f, .541f, 1.f),
        LLColor4(.612f, .478f, .776f, 1.f), LLColor4(.776f, .627f, .478f, 1.f), LLColor4(.435f, .659f, .659f, 1.f)};
    return palette[id.mData[0] % 6];
}

// Two-tone tiles for picks until their pictures load in the full profile.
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
}

namespace
{
// Profile fields are saved through the AgentProfile capability, as the older
// profile does ("sl_about_text" for yourself, "notes" about someone else).
void putProfile(const LLUUID& avatar, const LLSD& data, std::function<void(bool)> done)
{
    const std::string cap = gAgent.getRegionCapability("AgentProfile");
    if (cap.empty())
    {
        if (done) done(false);
        return;
    }
    LLCoros::instance().launch("aeloProfilePut", [cap, avatar, data, done]()
    {
        LLCore::HttpRequest::policy_t policy(LLCore::HttpRequest::DEFAULT_POLICY_ID);
        auto adapter = std::make_shared<LLCoreHttpUtil::HttpCoroutineAdapter>("aeloProfilePut", policy);
        auto request = std::make_shared<LLCore::HttpRequest>();
        auto options = std::make_shared<LLCore::HttpOptions>();
        options->setFollowRedirects(true);
        const LLSD result = adapter->putAndSuspend(request, cap + "/" + avatar.asString(), data, options, LLCore::HttpHeaders::ptr_t());
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        if (done) done(bool(status));
    });
}
}

LLFloaterAeloProfile::LLFloaterAeloProfile(const LLSD& key) : LLFloater(key), mAvatar(key["id"].asUUID()) {}

LLFloaterAeloProfile::~LLFloaterAeloProfile()
{
    if (mAvatar.notNull() && LLAvatarPropertiesProcessor::instanceExists())
        LLAvatarPropertiesProcessor::getInstance()->removeObserver(mAvatar, this);
}

bool LLFloaterAeloProfile::postBuild()
{
    for (S32 i = 0; i < tabCount; ++i)
    {
        auto* tab = getChild<LLButton>(std::string("tab_") + tabs[i]);
        tab->setLabel(LLStringUtil::null);
        tab->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { showTab(tabs[i]); });
    }
    for (const auto* name : {"prof_message", "prof_teleport", "prof_friend", "prof_more", "prof_full", "prof_copy_id"})
        getChild<LLButton>(name)->setLabel(LLStringUtil::null);
    getChild<LLButton>("prof_message")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::startIM(mAvatar); });
    getChild<LLButton>("prof_copy_id")->setClickedCallback([this](LLUICtrl*, const LLSD&) { copyDetail("My ID (UUID)", gAgentID.asString()); });
    getChild<LLButton>("prof_teleport")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::offerTeleport(mAvatar); });
    getChild<LLButton>("prof_friend")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mAvatar == gAgentID)
        {
            // One Edit profile window: picture, About, look and stickers.
            mEditing = false;
            LLFloaterReg::showInstance("aelo_profile_edit", LLSD("profile"));
        }
        else if (!LLAvatarActions::isFriend(mAvatar)) LLAvatarActions::requestFriendshipDialog(mAvatar);
    });
    for (const auto* name : {"edit_save", "edit_cancel", "edit_more", "notes_save"})
        getChild<LLButton>(name)->setLabel(LLStringUtil::null);
    const auto handle = getHandle();
    getChild<LLButton>("edit_save")->setClickedCallback([this, handle](LLUICtrl*, const LLSD&)
    {
        const std::string text = getChild<LLTextEditor>("about_editor")->getText();
        mSaveNote = "Saving\xE2\x80\xA6";
        mSaveNoteUntil = LLFrameTimer::getElapsedSeconds() + 30.;
        putProfile(gAgentID, LLSD().with("sl_about_text", text), [handle, text](bool ok)
        {
            auto* self = dynamic_cast<LLFloaterAeloProfile*>(handle.get());
            if (!self) return;
            self->mSaveNote = ok ? "Saved" : "Could not save. Try again in a moment.";
            self->mSaveNoteUntil = LLFrameTimer::getElapsedSeconds() + 4.;
            if (!ok) return;
            self->mAbout = text;
            self->mEditing = false;
            self->getChild<LLTextBox>("about_text")->setText(text.empty() ? std::string("Nothing written here yet.") : text);
            self->showTab("about");
        });
    });
    getChild<LLButton>("edit_cancel")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        mEditing = false;
        showTab("about");
    });
    getChild<LLButton>("edit_more")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        LLFloaterReg::showInstance("profile_full", LLSD().with("id", mAvatar));
    });
    getChild<LLButton>("notes_save")->setClickedCallback([this, handle](LLUICtrl*, const LLSD&)
    {
        const std::string text = getChild<LLTextEditor>("notes_editor")->getText();
        mSaveNote = "Saving\xE2\x80\xA6";
        mSaveNoteUntil = LLFrameTimer::getElapsedSeconds() + 30.;
        putProfile(mAvatar, LLSD().with("notes", text), [handle, text](bool ok)
        {
            auto* self = dynamic_cast<LLFloaterAeloProfile*>(handle.get());
            if (!self) return;
            self->mSaveNote = ok ? "Notes saved" : "Could not save. Try again in a moment.";
            self->mSaveNoteUntil = LLFrameTimer::getElapsedSeconds() + 4.;
            if (ok) self->mNotes = text;
        });
    });
    // Everything else (pay, block, share, your own edits) is in the full profile.
    const auto full = [this](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("profile_full", LLSD().with("id", mAvatar)); };
    getChild<LLButton>("prof_more")->setClickedCallback(full);
    getChild<LLButton>("prof_decorate")->setLabel(LLStringUtil::null);
    getChild<LLButton>("prof_decorate")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aelo_profile_edit", LLSD("look")); });
    getChild<LLButton>("prof_full")->setClickedCallback(full);
    for (const auto* name : {"prof_favorite", "prof_readable", "act_join", "act_spotify", "act_edit"})
        getChild<LLButton>(name)->setLabel(LLStringUtil::null);
    getChild<LLButton>("prof_favorite")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        AurexaSocial::toggleFavorite(mAvatar);
        LLVOAvatar::invalidateNameTag(mAvatar);
    });
    getChild<LLButton>("prof_readable")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        mAppearanceOverride = appearance() == 2 ? (gSavedSettings.getS32("AeloProfileAppearance") >= 2 ? 0 : -1) : 2;
    });
    // Activity: join a watch room, open the Spotify track, or set your own.
    getChild<LLButton>("act_join")->setClickedCallback([this](LLUICtrl*, const LLSD&) { RPSocial::requestWatch(mAvatar); });
    getChild<LLButton>("act_spotify")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const auto card = RPSocial::profileActivity(mAvatar);
        if (!card.spotifyTrack.empty()) LLWeb::loadURLExternal("https://open.spotify.com/track/" + card.spotifyTrack);
    });
    getChild<LLButton>("act_edit")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mAvatar.notNull() && AurexaShop::socialAvailable()) LLFloaterReg::showInstance("rp_activity", LLSD(mAvatar));
    });
    showTab("about");
    return true;
}

void LLFloaterAeloProfile::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    const auto id = key["id"].asUUID();
    if (id.notNull() && id != mAvatar)
    {
        if (mAvatar.notNull()) LLAvatarPropertiesProcessor::getInstance()->removeObserver(mAvatar, this);
        mAvatar = id;
        mLoaded = false;
    }
    if (mAvatar.isNull()) return;
    if (mTab == "details" && mAvatar != gAgentID) showTab("about");
    LLAvatarPropertiesProcessor::getInstance()->addObserver(mAvatar, this);
    LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(mAvatar);
    const auto tab = key["tab"].asString();
    for (const auto* name : tabs)
        if (tab == name && (tab != "details" || mAvatar == gAgentID)) showTab(tab);
}

void LLFloaterAeloProfile::processProperties(void* data, EAvatarProcessorType type)
{
    if ((type != APT_PROPERTIES && type != APT_PROPERTIES_LEGACY) || !data) return;
    const auto* avatar = static_cast<const LLAvatarData*>(data);
    if (avatar->avatar_id != mAvatar) return;
    mAbout = avatar->about_text;
    mNotes = avatar->notes;
    mBorn = avatar->born_on;
    mImage = avatar->image_id;
    mTexture = mImage.notNull() ? LLViewerTextureManager::getFetchedTexture(mImage, FTT_DEFAULT, true, LLGLTexture::BOOST_UI) : nullptr;
    mGroups.clear();
    for (const auto& group : avatar->group_list) mGroups.emplace_back(group.group_id, group.group_name);
    mPicks.clear();
    for (const auto& pick : avatar->picks_list) mPicks.emplace_back(pick.first, pick.second);
    mLoaded = true;
    getChild<LLTextBox>("about_text")->setText(mAbout.empty() ? std::string("Nothing written here yet.") : mAbout);
    getChild<LLTextBox>("notes_text")->setText(mNotes.empty() ? std::string("You have no private notes about this person yet.") : mNotes);
    getChild<LLTextEditor>("notes_editor")->setText(mNotes);
}

void LLFloaterAeloProfile::showTab(const std::string& tab)
{
    mTab = tab;
    const bool self = mAvatar == gAgentID;
    if (tab != "about") mEditing = false;
    getChildView("about_text")->setVisible(tab == "about" && !mEditing);
    getChildView("about_editor")->setVisible(tab == "about" && mEditing);
    for (const auto* name : {"edit_save", "edit_cancel", "edit_more"}) getChildView(name)->setVisible(tab == "about" && mEditing);
    // Your own notes about someone are written right here.
    getChildView("notes_text")->setVisible(tab == "notes" && self);
    getChildView("notes_editor")->setVisible(tab == "notes" && !self);
    getChildView("notes_save")->setVisible(tab == "notes" && !self);
    getChildView("prof_full")->setVisible(tab == "classifieds");
}

// Places the controls that depend on the window size and on who this is.
void LLFloaterAeloProfile::layout()
{
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    const auto place = [this](const char* name, const LLRect& rect)
    {
        auto* view = getChildView(name);
        if (view->getRect() != rect) view->setShape(rect);
    };
    // An equipped frame has a decorated edge; the profile sits inside it,
    // as on the older profile, so nothing is drawn under the ornaments.
    {
        auto frameBounds = getLocalRect();
        frameBounds.stretch(-3);
        const auto insets = appearance() == 0 ? AurexaShop::profileFrameInsets(mAvatar, &frameBounds) : std::array<S32, 4>{};
        const bool framed = insets[0] > 0 || insets[1] > 0 || insets[2] > 0 || insets[3] > 0;
        const S32 pad = framed ? 6 : 0;
        mInL = llclamp(insets[0] + pad, 0, width / 4);
        mInT = llclamp(insets[1] + pad, 0, height / 4);
        mInR = llclamp(insets[2] + pad, 0, width / 4);
        mInB = llclamp(insets[3] + pad, 0, height / 4);
    }
    const S32 L = mInL, R = width - mInR, TOP = height - mInT;
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(R - 44, TOP - 12, R - 12, TOP - 44);
        if (close->getRect() != box) close->setShape(box);
    }
    const bool self = mAvatar == gAgentID;
    const S32 cy = TOP - coverHeight - 30;
    S32 right = R - 24;
    const auto button = [&](const char* name, const std::string& label, bool shown)
    {
        getChildView(name)->setVisible(shown);
        if (!shown) return;
        const S32 w = std::string(name) == "prof_more" ? 40 : AeloRPDraw::textWidth(label, false, false) + 28;
        place(name, LLRect(right - w, cy + 17, right, cy - 17));
        right -= w + 8;
    };
    const bool friendNow = !self && LLAvatarActions::isFriend(mAvatar);
    place("deco_banner", LLRect(L, TOP, R, TOP - coverHeight));
    button("prof_more", "", !self);
    button("prof_favorite", AurexaSocial::favorite(mAvatar) ? "\xE2\x98\x85 Favorite" : "\xE2\x98\x86 Favorite", !self);
    button("prof_decorate", "Decorate", self);
    button("prof_copy_id", "Copy ID", self);
    button("prof_friend", self ? "Edit profile" : friendNow ? "Friends" : "Add friend", true);
    button("prof_teleport", "Offer teleport", !self);
    button("prof_message", "Message", !self);
    {
        const bool decorations = gSavedSettings.getBOOL("AurexaProfileDecorations");
        getChildView("prof_readable")->setVisible(decorations);
        place("prof_readable", LLRect(R - 44 - 8 - 96, TOP - 12, R - 44 - 8, TOP - 44));
    }
    S32 x = L + 24;
    // Name, username line and a row of status chips sit above the tabs.
    const S32 tabTop = TOP - coverHeight - 102;
    for (S32 i = 0; i < tabCount; ++i)
    {
        const std::string name = std::string("tab_") + tabs[i];
        // Your own details are only ever offered on your own profile.
        const bool offered = self || std::string(tabs[i]) != "details";
        getChildView(name)->setVisible(offered);
        if (!offered) continue;
        const S32 w = AeloRPDraw::textWidth(tabTitles[i], mTab == tabs[i], false) + 28;
        place(name.c_str(), LLRect(x, tabTop, x + w, tabTop - 34));
        x += w + 4;
    }
    const S32 contentTop = tabTop - 34 - 20;
    // The activity card, when there is one, comes first on About.
    const auto activity = RPSocial::profileActivity(mAvatar);
    mHasActivity = bool(activity) && AurexaShop::socialAvailable();
    const bool onAbout = mTab == "about" && mLoaded;
    const S32 aboutTop = contentTop - (mHasActivity ? 108 : 0);
    {
        S32 actionRight = R - 40;
        const S32 actionY = contentTop - 46;
        const auto action = [&](const char* name, const std::string& label, bool shown)
        {
            getChildView(name)->setVisible(shown);
            if (!shown) return;
            const S32 w = AeloRPDraw::textWidth(label, false) + 26;
            place(name, LLRect(actionRight - w, actionY + 15, actionRight, actionY - 15));
            actionRight -= w + 8;
        };
        const bool social = AurexaShop::socialAvailable();
        action("act_edit", self ? (mHasActivity ? "Edit" : "Set your activity") : "Activity",
            onAbout && social && (mHasActivity || self));
        action("act_spotify", "Open in Spotify", onAbout && mHasActivity && !activity.spotifyTrack.empty());
        action("act_join", activity.watchJoin ? "Join room" : "Request to join",
            onAbout && mHasActivity && (activity.watchJoin || activity.watchRequest) && activity.spotifyTrack.empty());
        if (!mHasActivity && self && onAbout && social)
            place("act_edit", LLRect(R - 40 - 150, contentTop + 2, R - 40, contentTop - 28));
    }
    place("about_text", LLRect(L + 40, aboutTop - 34, R - 40, aboutTop - 104));
    place("about_editor", LLRect(L + 40, aboutTop - 30, R - 40, aboutTop - 82));
    place("edit_save", LLRect(R - 40 - 80, aboutTop - 88, R - 40, aboutTop - 114));
    place("edit_cancel", LLRect(R - 40 - 168, aboutTop - 88, R - 40 - 88, aboutTop - 114));
    place("edit_more", LLRect(L + 40, aboutTop - 88, L + 40 + 200, aboutTop - 114));
    place("notes_editor", LLRect(L + 40, contentTop - 34, R - 40, llmax(mInB + 110, contentTop - 240)));
    place("notes_save", LLRect(R - 40 - 110, llmax(mInB + 102, contentTop - 248), R - 40, llmax(mInB + 74, contentTop - 276)));
    place("notes_text", LLRect(L + 40, contentTop - 34, R - 40, llmax(mInB + 80, contentTop - 260)));
    place("prof_full", LLRect(L + 24, mInB + 64, L + 204, mInB + 30));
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
    S32 mouseX = 0, mouseY = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mouseX, &mouseY);

    // One button takes everything as plain text, ready to paste.
    const std::string everything = "everything";
    const std::string label = fresh && mCopied == everything ? "Copied" : "Copy everything";
    const S32 buttonWidth = AeloRPDraw::textWidth("Copy everything", true) + 28;
    const LLRect all(area.mRight - buttonWidth, area.mTop, area.mRight, area.mTop - 30);
    AeloRPDraw::text("Click a line to copy it. Your ID is safe to share: nobody can sign in with it.",
        area.mLeft, all.getCenterY(), c.muted, false, all.mLeft - area.mLeft - 12);
    const auto fill = all.pointInRect(mouseX, mouseY) ? AurexaProfileDraw::mix(c.accent, c.text, .12f) : c.accent;
    AurexaProfileDraw::rounded(all, 8.f, fill, fill);
    AeloRPDraw::text(label, all.getCenterX(), all.getCenterY(),
        AeloAppearance::readable(c.surface, fill, 4.5f), true, buttonWidth - 12, 1, false);
    std::string text;
    for (const auto& row : rows) text += row.label + ": " + row.value + "\n";
    mDetailHits.emplace_back(all, Detail{everything, text});

    // Rows share the room there is, so a short window still shows the list.
    const S32 first = all.mBottom - 10;
    const S32 pitch = llclamp((first - area.mBottom) / llmax(1, S32(rows.size())), 26, 42);
    const S32 column = llclamp(area.getWidth() / 4, 130, 190), copyWidth = 64;
    S32 y = first;
    for (const auto& row : rows)
    {
        if (y - pitch < area.mBottom) break;
        const LLRect box(area.mLeft, y, area.mRight, y - pitch + 4);
        const bool over = box.pointInRect(mouseX, mouseY), done = fresh && mCopied == row.label;
        const auto face = AurexaProfileDraw::mix(c.surface, c.text, over ? .12f : .05f);
        AurexaProfileDraw::rounded(box, 8.f, face, face);
        AeloRPDraw::text(row.label, box.mLeft + 14, box.getCenterY(), c.muted, false, column - 20);
        AeloRPDraw::text(row.value, box.mLeft + column, box.getCenterY(), c.text, row.label == rows.front().label,
            box.getWidth() - column - copyWidth - 16);
        AeloRPDraw::text(done ? "Copied" : "Copy", box.mRight - 14, box.getCenterY(),
            done ? c.good : over ? c.text : c.muted, done, copyWidth, 2, false);
        mDetailHits.emplace_back(box, row);
        y -= pitch;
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
    // Stickers could cover the rows you came here to copy.
    if (appearance() != 0 || mTab == "details") return false;
    for (const auto& entry : llsd::inArray(gSavedPerAccountSettings.getLLSD("AeloHiddenProfileStickers")))
        if (entry.asUUID() == mAvatar) return false;
    return true;
}

bool LLFloaterAeloProfile::handleHover(S32 x, S32 y, MASK mask)
{
    for (const auto& [box, detail] : mDetailHits)
        if (box.pointInRect(x, y))
        {
            getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
    return (stickersShown() && AurexaStickers::hover(this, x, y)) || LLFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloProfile::handleMouseUp(S32 x, S32 y, MASK mask)
{
    return (stickersShown() && AurexaStickers::mouseUp(this)) || LLFloater::handleMouseUp(x, y, mask);
}

bool LLFloaterAeloProfile::handleMouseDown(S32 x, S32 y, MASK mask)
{
    // The close button wins over stickers and artwork drawn on top of it.
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getRect().pointInRect(x, y))
    {
        closeFloater();
        return true;
    }
    // Stickers first: on your own profile they can be moved where you like.
    if (stickersShown() && AurexaStickers::mouseDown(mAvatar, this, x, y, mask)) return true;
    if (mSeeAllGroups.pointInRect(x, y))
    {
        showTab("groups");
        return true;
    }
    for (const auto& [box, detail] : mDetailHits)
        if (box.pointInRect(x, y))
        {
            copyDetail(detail.label, detail.value);
            return true;
        }
    for (const auto& [box, id] : mGroupHits)
        if (box.pointInRect(x, y))
        {
            LLGroupActions::show(id);
            return true;
        }
    return LLFloater::handleMouseDown(x, y, mask);
}

void LLFloaterAeloProfile::draw()
{
    layout();
    const auto c = AeloRPDraw::colors();
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    LLAvatarName avatar;
    const bool named = LLAvatarNameCache::get(mAvatar, &avatar);
    const std::string name = named ? avatar.getDisplayName() : std::string("Loading\xE2\x80\xA6");

    const S32 look = appearance();
    const bool artwork = look < 2;
    // The window paints its own rounded card: the default background would
    // cover the profile art drawn below.
    AeloRPDraw::card(getLocalRect(), false, 14.f);
    // Equipped profile card: the artwork behind everything, calmed under the
    // cover so the cards and text stay readable.
    bool decorated = false;
    if (artwork)
    {
        decorated = AurexaShop::drawEquippedCardBackground(mAvatar, this, look == 1 ? .35f : 1.f);
        if (decorated)
        {
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            // Calm the art under the cover so cards and text stay readable.
            gl_rect_2d(mInL, height - mInT - coverHeight, width - mInR, mInB, c.surface % (look == 1 ? .80f : .58f));
        }
    }
    // Cover: a calm two-tone band in this person's colour, unless a card shows.
    if (!decorated)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const LLRect cover(mInL, height - mInT, width - mInR, height - mInT - coverHeight);
        const auto left = AurexaProfileDraw::mix(avatarColor(mAvatar), LLColor4::black, .45f);
        const auto right = AurexaProfileDraw::mix(c.accent, LLColor4::black, .35f);
        gGL.begin(LLRender::TRIANGLE_STRIP);
        gGL.color4fv(left.mV);
        gGL.vertex2i(cover.mLeft, cover.mBottom);
        gGL.vertex2i(cover.mLeft, cover.mTop);
        gGL.color4fv(right.mV);
        gGL.vertex2i(cover.mRight, cover.mBottom);
        gGL.vertex2i(cover.mRight, cover.mTop);
        gGL.end();
    }
    // Equipped banner over the cover.
    if (artwork) AurexaShop::drawProfile(mAvatar, this, getChildView("deco_banner"), nullptr);

    LLFloater::draw();

    // Identity: picture, name, username, how long they have been here.
    const S32 base = height - mInT - coverHeight;
    const S32 L = mInL;
    // A decorated border gets a larger ring, as on the older profile.
    const bool borderEquipped = artwork && AurexaShop::profileBorderEquipped(mAvatar);
    const LLRect ring = borderEquipped ? LLRect(L + 16, base + 56, L + 136, base - 64) : LLRect(L + 24, base + 44, L + 128, base - 60);
    if (getChildView("deco_picture")->getRect() != ring) getChildView("deco_picture")->setShape(ring);
    // A plain ring behind a picture with no decorated border.
    const bool loadedPicture = mTexture && mTexture->getDiscardLevel() >= 0;
    // A decorated border draws the picture inside its own opening.
    const bool border = borderEquipped;
    if (!(border && loadedPicture && AurexaShop::drawProfilePortrait(mAvatar, ring, mTexture.get(), 1.f) &&
          (AurexaShop::drawProfile(mAvatar, this, nullptr, getChildView("deco_picture")), true)))
    {
        LLRect picture = border ? AurexaShop::profilePortraitRect(mAvatar, ring) : ring;
        if (!border)
        {
            AurexaProfileDraw::ellipse(ring, c.surface);
            picture.stretch(-4);
        }
        if (loadedPicture)
            AurexaProfileDraw::rounded(picture, picture.getWidth() * .5f, LLColor4::white, LLColor4::white, mTexture.get());
        else
        {
            AurexaProfileDraw::ellipse(picture, avatarColor(mAvatar));
            AeloRPDraw::text(firstLetter(name), picture.getCenterX(), picture.getCenterY(), LLColor4::white, true, 80, 1, false);
        }
        if (border) AurexaShop::drawProfile(mAvatar, this, nullptr, getChildView("deco_picture"));
    }
    const S32 nameRight = getChild<LLButton>(mAvatar == gAgentID ? "prof_copy_id" : "prof_message")->getRect().mLeft - 12;
    // Name effects and the account badge, as on the older profile.
    LLColor4 nameInk = c.text;
    if (artwork) AurexaShop::nameEffect(mAvatar, nameInk, AurexaGlass::lightSurface());
    AeloRPDraw::text(name, L + 144, base - 16, nameInk, true, nameRight - L - 144, 0, false);
    const auto badge = RPSocial::primaryBadge(AurexaShop::accountBadges(mAvatar), RPSocial::BadgePlacement::Profile);
    if (badge && named)
    {
        const S32 nameWidth = llmin(nameRight - L - 144, AeloRPDraw::textWidth(name, true, false));
        RPSocial::drawNameBadge(badge, LLRect(L + 144, base - 6, nameRight, base - 26), nameWidth, 1.f);
    }
    std::string sub = named ? avatar.getAccountName() : std::string();
    if (mLoaded && mBorn.secondsSinceEpoch() > 0.)
        sub += (sub.empty() ? "" : " \xC2\xB7 ") + std::string("Resident since ") + mBorn.asString().substr(0, 4);
    const bool online = mAvatar == gAgentID || LLAvatarTracker::instance().isBuddyOnline(mAvatar);
    AeloRPDraw::text(sub, L + 144, base - 38, c.muted, false, nameRight - L - 144);

    // Status: online, role, friend and favorite, as small chips.
    {
        S32 chipX = L + 144;
        const S32 chipY = base - 64;
        const auto chip = [&](const std::string& label, const LLColor4& dot, bool hasDot)
        {
            if (label.empty()) return;
            const S32 w = AeloRPDraw::textWidth(label, false) + (hasDot ? 30 : 20);
            const LLRect box(chipX, chipY + 11, chipX + w, chipY - 11);
            AurexaProfileDraw::rounded(box, 11.f, c.text % .14f, c.text % .14f);
            LLRect face(box);
            face.stretch(-1);
            const auto fill = AurexaProfileDraw::mix(c.surface, c.text, .06f);
            AurexaProfileDraw::rounded(face, 10.f, fill, fill);
            S32 textX = box.mLeft + 10;
            if (hasDot)
            {
                AurexaProfileDraw::ellipse(LLRect(box.mLeft + 9, chipY + 4, box.mLeft + 17, chipY - 4), dot);
                textX = box.mLeft + 22;
            }
            AeloRPDraw::text(label, textX, chipY, c.text, false, w - 20);
            chipX += w + 6;
        };
        const auto* other = mAvatar == gAgentID ? nullptr : dynamic_cast<LLVOAvatar*>(gObjectList.findObject(mAvatar));
        if (online) chip(other && other->isTyping() ? "Typing\xE2\x80\xA6" : "Online", c.bar, true);
        chip(AurexaShop::roleLabel(mAvatar), c.accent, true);
        if (mAvatar != gAgentID && LLAvatarActions::isFriend(mAvatar)) chip("Friend", c.accent, false);
        if (mAvatar != gAgentID && AurexaSocial::favorite(mAvatar)) chip("\xE2\x98\x85 Favorite", c.warnFill, false);
    }

    // Actions
    const bool self = mAvatar == gAgentID;
    const bool friendNow = !self && LLAvatarActions::isFriend(mAvatar);
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_message"), "Message");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_teleport"), "Offer teleport");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_decorate"), "Decorate");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_copy_id"),
        mCopied == "My ID (UUID)" && LLFrameTimer::getElapsedSeconds() < mCopiedUntil ? "Copied" : "Copy ID");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_favorite"),
        AurexaSocial::favorite(mAvatar) ? "\xE2\x98\x85 Favorite" : "\xE2\x98\x86 Favorite");
    if (getChildView("prof_readable")->getVisible())
        AeloRPDraw::outlined(this, getChild<LLButton>("prof_readable"), appearance() == 2 ? "Show art" : "Readable");
    if (friendNow) AeloRPDraw::outlined(this, getChild<LLButton>("prof_friend"), "Friends");
    else AeloRPDraw::primary(this, getChild<LLButton>("prof_friend"), self ? (mEditing ? "Done" : "Edit profile") : "Add friend");
    AeloRPDraw::outlined(this, getChild<LLButton>("prof_more"), "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2");

    // Tabs with an accent underline.
    const auto& firstTab = getChild<LLButton>("tab_about")->getRect();
    gl_rect_2d(0, firstTab.mBottom, width, firstTab.mBottom - 1, c.text % .08f);
    for (S32 i = 0; i < tabCount; ++i)
    {
        if (!getChildView(std::string("tab_") + tabs[i])->getVisible()) continue;
        const auto& box = getChild<LLButton>(std::string("tab_") + tabs[i])->getRect();
        const bool on = mTab == tabs[i];
        AeloRPDraw::text(tabTitles[i], box.getCenterX(), box.getCenterY(), on ? c.text : c.muted, on, box.getWidth(), 1, false);
        if (on) gl_rect_2d(box.mLeft + 8, box.mBottom + 2, box.mRight - 8, box.mBottom, c.accent);
    }

    // Content
    mGroupHits.clear();
    mSeeAllGroups = LLRect();
    mDetailHits.clear();
    const S32 top = firstTab.mBottom - 20, left = mInL + 24, right = width - mInR - 24;
    const auto card = [&](const LLRect& box, const std::string& heading)
    {
        AurexaProfileDraw::rounded(box, 12.f, c.text % .09f, c.text % .09f);
        LLRect face(box);
        face.stretch(-1);
        const auto fill = AurexaProfileDraw::mix(c.surface, c.text, .05f);
        AurexaProfileDraw::rounded(face, 11.f, fill, fill);
        AeloRPDraw::text(heading, box.mLeft + 16, box.mTop - 18, c.muted, true, box.getWidth() - 32);
    };
    const auto pickTile = [&](const LLRect& box, const std::pair<LLUUID, std::string>& pick)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        AurexaProfileDraw::rounded(box, 10.f, pickTone(pick.first, 1), pickTone(pick.first, 0));
        AeloRPDraw::text(pick.second, box.mLeft + 10, box.mBottom + 14, LLColor4::white, true, box.getWidth() - 20);
    };
    const auto groupLines = [&](S32 x, S32 y, S32 w, size_t limit)
    {
        for (size_t i = 0; i < mGroups.size() && i < limit; ++i)
        {
            const LLRect hit(x, y + 10, x + w, y - 10);
            mGroupHits.emplace_back(hit, mGroups[i].first);
            AeloRPDraw::text(mGroups[i].second, x, y, c.text, false, w, 0, false);
            y -= 24;
        }
        return y;
    };
    if (mTab == "details")
        drawDetails(LLRect(left, top, right, mInB + 20));
    else if (!mLoaded)
        AeloRPDraw::text("Loading profile\xE2\x80\xA6", left, top - 10, c.muted, false, right - left);
    else if (mTab == "about")
    {
        S32 aboutTop = top;
        if (mHasActivity)
        {
            const auto activity = RPSocial::profileActivity(mAvatar);
            const LLRect box(left, top, right, top - 92);
            card(box, activity.category.empty() ? "ACTIVITY" : "ACTIVITY \xC2\xB7 " + activity.category);
            S32 textLeft = box.mLeft + 16;
            const LLRect art(box.mLeft + 16, box.mTop - 28, box.mLeft + 72, box.mTop - 84);
            if (auto cover = RPSocial::spotifyArtwork(activity.spotifyCover))
            {
                AurexaProfileDraw::rounded(art, 6.f, LLColor4::white, LLColor4::white, cover->getImage(), cover->getClipRegion());
                textLeft = art.mRight + 12;
            }
            else if (!activity.icon.empty())
            {
                AurexaProfileDraw::rounded(art, 10.f, c.accent % .18f, c.accent % .18f);
                AeloRPDraw::text(activity.icon, art.getCenterX(), art.getCenterY(), c.text, true, 50, 1, false);
                textLeft = art.mRight + 12;
            }
            const S32 textRight = getChild<LLButton>("act_edit")->getVisible() ? box.mRight - 260 : box.mRight - 16;
            AeloRPDraw::text(activity.title, textLeft, box.mTop - 40, c.text, true, textRight - textLeft, 0, false);
            AeloRPDraw::text(activity.subtitle, textLeft, box.mTop - 60, c.muted, false, textRight - textLeft);
            AeloRPDraw::text(activity.elapsed, textLeft, box.mTop - 78, c.muted, false, textRight - textLeft);
            if (activity.spotifyProgress >= 0.f)
            {
                const S32 barRight = textRight;
                gl_rect_2d(textLeft, box.mBottom + 8, barRight, box.mBottom + 5, c.track);
                gl_rect_2d(textLeft, box.mBottom + 8, textLeft + S32(F32(barRight - textLeft) * llclamp(activity.spotifyProgress, 0.f, 1.f)),
                    box.mBottom + 5, c.good);
            }
            aboutTop = top - 108;
        }
        card(LLRect(left, aboutTop, right, aboutTop - 120), "ABOUT");
        if (mAvatar == gAgentID && !mEditing && !AurexaShoes::footwearSummary().empty())
            AeloRPDraw::text("Wearing: " + AurexaShoes::footwearSummary(), left + 16, aboutTop - 108, c.muted, false, right - left - 32);
        const S32 half = (right - left - 16) / 2;
        const S32 lowerTop = aboutTop - 136;
        const LLRect picks(left, lowerTop, left + half, lowerTop - 150);
        const LLRect groups(right - half, lowerTop, right, lowerTop - 150);
        card(picks, "PICKS");
        if (mPicks.empty()) AeloRPDraw::text("No picks yet", picks.mLeft + 16, picks.mTop - 50, c.muted, false, half - 32);
        const S32 tile = (half - 32 - 8) / 2;
        for (size_t i = 0; i < mPicks.size() && i < 2; ++i)
            pickTile(LLRect(picks.mLeft + 16 + S32(i) * (tile + 8), picks.mTop - 34, picks.mLeft + 16 + S32(i) * (tile + 8) + tile,
                picks.mTop - 34 - 96), mPicks[i]);
        card(groups, "GROUPS \xC2\xB7 " + std::to_string(mGroups.size()));
        const S32 after = groupLines(groups.mLeft + 16, groups.mTop - 46, half - 32, 3);
        if (mGroups.empty()) AeloRPDraw::text("Not in any groups", groups.mLeft + 16, groups.mTop - 46, c.muted, false, half - 32);
        else
        {
            AeloRPDraw::text("See all groups", groups.mLeft + 16, after, c.accent, false, 160, 0, false);
            mSeeAllGroups = LLRect(groups.mLeft + 16, after + 10, groups.mLeft + 176, after - 10);
        }
    }
    else if (mTab == "picks")
    {
        if (mPicks.empty()) AeloRPDraw::text("No picks yet.", left, top - 10, c.muted, false, right - left, 0, false);
        const S32 columns = 3, gap = 12, tile = (right - left - gap * (columns - 1)) / columns;
        for (size_t i = 0; i < mPicks.size() && i < 9; ++i)
        {
            const S32 col = S32(i) % columns, row = S32(i) / columns;
            const S32 x0 = left + col * (tile + gap), y0 = top - row * (110 + gap);
            pickTile(LLRect(x0, y0, x0 + tile, y0 - 110), mPicks[i]);
        }
    }
    else if (mTab == "groups")
    {
        card(LLRect(left, top, right, llmax(24, top - 40 - S32(mGroups.size()) * 24)), "GROUPS \xC2\xB7 " + std::to_string(mGroups.size()));
        if (mGroups.empty()) AeloRPDraw::text("Not in any groups.", left + 16, top - 46, c.muted, false, right - left - 32);
        groupLines(left + 16, top - 46, right - left - 32, 40);
    }
    else if (mTab == "classifieds")
    {
        AeloRPDraw::text("Classifieds are listed in the full profile.", left, top - 10, c.muted, false, right - left, 0, false);
    }
    else if (mTab == "notes")
    {
        card(LLRect(left, top, right, llmax(mInB + 64, top - 300)), mAvatar == gAgentID ? "NOTES" : "YOUR PRIVATE NOTES \xC2\xB7 only you see these");
    }
    if (mEditing)
    {
        AeloRPDraw::primary(this, getChild<LLButton>("edit_save"), "Save");
        AeloRPDraw::outlined(this, getChild<LLButton>("edit_cancel"), "Cancel");
        AeloRPDraw::outlined(this, getChild<LLButton>("edit_more"), "Picture and more settings");
    }
    if (getChildView("notes_save")->getVisible()) AeloRPDraw::primary(this, getChild<LLButton>("notes_save"), "Save notes");
    if (!mSaveNote.empty() && LLFrameTimer::getElapsedSeconds() < mSaveNoteUntil)
    {
        const auto& anchor = getChild<LLButton>(mTab == "notes" ? "notes_save" : "edit_save")->getRect();
        AeloRPDraw::text(mSaveNote, anchor.mLeft - 12, anchor.getCenterY(), c.good, false, 260, 2);
    }
    if (getChildView("act_edit")->getVisible())
    {
        const bool self2 = mAvatar == gAgentID;
        AeloRPDraw::outlined(this, getChild<LLButton>("act_edit"), self2 ? (mHasActivity ? "Edit" : "Set your activity") : "Activity");
    }
    if (getChildView("act_spotify")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("act_spotify"), "Open in Spotify");
    if (getChildView("act_join")->getVisible())
        AeloRPDraw::primary(this, getChild<LLButton>("act_join"),
            RPSocial::profileActivity(mAvatar).watchJoin ? "Join room" : "Request to join");
    if (getChildView("prof_full")->getVisible())
        AeloRPDraw::outlined(this, getChild<LLButton>("prof_full"), mTab == "notes" ? "Edit notes" : "Open full profile");

    // The equipped frame around the window, then stickers above everything.
    if (artwork && look == 0) AurexaShop::drawCardFrame(mAvatar, this);
    if (stickersShown())
    {
        if (AurexaStickers::freePlacement())
            AurexaStickers::draw(mAvatar, this, {}, AurexaStickers::Layer::Foreground);
        else
        {
            const auto zones = AurexaStickers::bannerZones(LLRect(mInL, height - mInT, width - mInR, height - mInT - coverHeight));
            AurexaStickers::draw(mAvatar, this, zones);
        }
    }
    else AurexaStickers::clearEditorTarget(this);

    // Close, last so the frame and stickers never cover it.
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& box = close->getRect();
        const bool hover = AeloRPDraw::hovered(this, close);
        const LLColor4 plate = LLColor4::black % (hover ? .6f : .45f);
        AurexaProfileDraw::rounded(box, 8.f, plate, plate);
        AeloRPDraw::icon("close", LLRect(box.getCenterX() - 9, box.getCenterY() + 9, box.getCenterX() + 9, box.getCenterY() - 9),
            LLColor4::white, 2.f);
    }
}
