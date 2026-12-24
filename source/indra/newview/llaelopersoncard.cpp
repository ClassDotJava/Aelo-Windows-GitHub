/** One person at a glance, for places that show somebody beside a list. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaelopersoncard.h"
#include "llaeloavatarportrait.h"
#include "llaurexaglass.h"
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "rpsocial.h"
#include "llagent.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcallingcard.h"
#include "lldateutil.h"
#include "llframetimer.h"
#include "llstring.h"
#include "lltexteditor.h"
#include "llui.h"
#include "llviewerregion.h"
#include "llwindow.h"

static LLPanelInjector<LLAeloPersonCard> t_aelo_person_card("aelo_person_card");

namespace
{
constexpr S32 edge = 20, rowHeight = 25, factRows = 5;
constexpr S32 factsTop = edge + factRows * rowHeight + 6;
}

LLAeloPersonCard::~LLAeloPersonCard()
{
    if (mAvatar.notNull() && LLAvatarPropertiesProcessor::instanceExists())
        LLAvatarPropertiesProcessor::getInstance()->removeObserver(mAvatar, this);
}

std::string LLAeloPersonCard::accountName(const LLAvatarData& person)
{
    std::string kind = person.customer_type;
    LLStringUtil::toLower(kind);
    LLDate release;
    release.fromYMDHMS(2003, 6, 23, 0, 0, 0);
    if (person.caption_index == 3) return "Linden Lab employee";
    if (person.born_on.secondsSinceEpoch() > 0. && person.born_on < release) return "Original beta tester";
    if (kind == "beta_lifetime") return "Beta Lifetime member";
    if (kind == "lifetime") return "Lifetime member";
    if (kind == "secondlifetime_premium") return "Premium lifetime";
    if (kind == "secondlifetime_premium_plus") return "Premium Plus lifetime";
    return LLAvatarPropertiesProcessor::accountType(&person);
}

bool LLAeloPersonCard::postBuild()
{
    mAbout = getChild<LLTextEditor>("card_about");
    for (const auto* name : {"card_open", "card_message", "card_friend"}) getChild<LLButton>(name)->setLabel(LLStringUtil::null);
    getChild<LLButton>("card_open")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::showProfile(mAvatar); });
    getChild<LLButton>("card_message")->setClickedCallback([this](LLUICtrl*, const LLSD&) { LLAvatarActions::startIM(mAvatar); });
    getChild<LLButton>("card_friend")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (LLAvatarActions::isFriend(mAvatar)) LLAvatarActions::offerTeleport(mAvatar);
        else LLAvatarActions::requestFriendshipDialog(mAvatar);
    });
    return true;
}

void LLAeloPersonCard::show(const LLUUID& avatar)
{
    auto* processor = LLAvatarPropertiesProcessor::getInstance();
    if (avatar != mAvatar)
    {
        if (mAvatar.notNull()) processor->removeObserver(mAvatar, this);
        mAvatar = avatar;
        mLoaded = false;
        mAbout->setValue(LLStringUtil::null);
        if (mAvatar.notNull()) processor->addObserver(mAvatar, this);
    }
    if (mAvatar.isNull()) return;
    processor->sendAvatarPropertiesRequest(mAvatar);
    mNextAsk = LLFrameTimer::getElapsedSeconds() + 4.;
}

void LLAeloPersonCard::processProperties(void* data, EAvatarProcessorType type)
{
    if (!data || type != APT_PROPERTIES) return;
    const auto& person = *static_cast<const LLAvatarData*>(data);
    if (person.avatar_id != mAvatar) return;
    mPartner = person.partner_id;
    mBorn = person.born_on;
    mHideAge = person.hide_age && mAvatar != gAgentID;
    mAccount = accountName(person);
    mPayment = LLAvatarPropertiesProcessor::paymentInfo(&person);
    mAbout->setValue(person.about_text.empty() ? std::string("Nothing written here yet.") : person.about_text);
    mLoaded = true;
}

void LLAeloPersonCard::place(S32 width, S32 height, bool self, bool friendNow)
{
    const auto shape = [](LLView* view, const LLRect& rect) { if (view->getRect() != rect) view->setShape(rect); };
    const S32 top = height - 118;
    S32 x = edge;
    const auto button = [&](const char* name, const std::string& label, bool shown)
    {
        auto* view = getChildView(name);
        view->setVisible(shown);
        if (!shown) return;
        const S32 w = AeloRPDraw::textWidth(label, true) + 30;
        shape(view, LLRect(x, top, x + w, top - 34));
        x += w + 8;
    };
    button("card_open", "Open profile", true);
    button("card_message", "Message", !self);
    button("card_friend", friendNow ? "Offer teleport" : "Add friend", !self);
    mAboutBox = LLRect(edge, top - 48, width - edge, factsTop + 10);
    mAbout->setVisible(mLoaded);
    shape(mAbout, LLRect(mAboutBox.mLeft + 10, mAboutBox.mTop - 32, mAboutBox.mRight - 6, mAboutBox.mBottom + 8));
}

void LLAeloPersonCard::draw()
{
    if (mAvatar.isNull()) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    // Right after a teleport the region may not be ready to answer yet.
    if (!mLoaded && now > mNextAsk)
    {
        mNextAsk = now + 4.;
        LLAvatarPropertiesProcessor::getInstance()->sendAvatarPropertiesRequest(mAvatar);
    }
    const auto c = AeloRPDraw::colors();
    const S32 width = getRect().getWidth(), height = getRect().getHeight();
    const bool self = mAvatar == gAgentID, friendNow = !self && LLAvatarActions::isFriend(mAvatar);
    place(width, height, self, friendNow);
    mHits.clear();

    // Who this is.
    AeloRPDraw::card(getLocalRect(), false, 14.f);
    LLAvatarName names;
    const bool named = LLAvatarNameCache::get(mAvatar, &names);
    const std::string name = named ? names.getDisplayName() : std::string("Loading\xE2\x80\xA6");
    AeloAvatarPortrait::draw(mAvatar, name, LLRect(edge + 4, height - 24, edge + 76, height - 96));
    const S32 left = edge + 104, room = width - left - edge, words = AeloRPDraw::textWidth(name, true, false);
    RPSocial::BadgeRow badges;
    if (named) badges = RPSocial::nameBadges(mAvatar, RPSocial::BadgePlacement::Profile);
    badges.beside(room, words);
    const S32 nameSpace = room - badges.space();
    LLColor4 ink = c.text;
    {
        AurexaTextFX::NameInk labelInk(AurexaShop::nameEffect(mAvatar, ink, AurexaGlass::lightSurface()));
        AeloRPDraw::text(name, left, height - 40, ink, true, nameSpace, 0, false);
    }
    RPSocial::drawBadges(badges, left + llmin(nameSpace, words), height - 40, 1.f);
    if (named) AeloRPDraw::text(names.getAccountName(), left, height - 62, c.muted, false, room);
    if (self) AeloRPDraw::text("This is you", left, height - 82, c.accent, false, room);
    else if (friendNow)
    {
        const bool online = LLAvatarTracker::instance().isBuddyOnline(mAvatar);
        AeloRPDraw::text(online ? "Friend, online now" : "Friend", left, height - 82, online ? c.good : c.accent, false, room);
    }

    // What they wrote.
    AeloRPDraw::rounded(mAboutBox, 12.f, c.text % .09f, c.text % .09f);
    LLRect face(mAboutBox);
    face.stretch(-1);
    const auto fill = AurexaProfileDraw::mix(c.surface, c.text, .05f);
    AeloRPDraw::rounded(face, 11.f, fill, fill);
    AeloRPDraw::text("ABOUT", mAboutBox.mLeft + 16, mAboutBox.mTop - 18, c.muted, true, mAboutBox.getWidth() - 32);
    if (!mLoaded)
        AeloRPDraw::text(gAgent.getRegionCapability("AgentProfile").empty() ? "Profiles are not answering here yet. This keeps trying." :
            "Loading\xE2\x80\xA6", mAboutBox.mLeft + 16, mAboutBox.mTop - 46, c.muted, false, mAboutBox.getWidth() - 32);

    // The facts people look for.
    S32 mouseX = 0, mouseY = 0, y = factsTop - rowHeight / 2;
    LLUI::getInstance()->getMousePositionLocal(this, &mouseX, &mouseY);
    const auto fact = [&](const std::string& label, const std::string& value, std::function<void()> click)
    {
        if (value.empty()) return;
        const LLRect row(edge, y + 11, width - edge, y - 11);
        const bool link = bool(click);
        if (link)
        {
            if (row.pointInRect(mouseX, mouseY)) AeloRPDraw::rounded(row, 7.f, c.hover, c.hover);
            mHits.emplace_back(row, std::move(click));
        }
        AeloRPDraw::text(label, row.mLeft + 10, y, c.muted, false, 76);
        AeloRPDraw::text(value, row.mLeft + 90, y, link ? c.accent : c.text, link, row.getWidth() - 100, 0, false);
        y -= rowHeight;
    };
    if (mLoaded)
    {
        LLAvatarName partner;
        if (mPartner.isNull()) fact("Partner", "None", nullptr);
        else fact("Partner", LLAvatarNameCache::get(mPartner, &partner) ? partner.getDisplayName() : std::string("Loading\xE2\x80\xA6"),
            [id = mPartner] { LLAvatarActions::showProfile(id); });
        if (mBorn.secondsSinceEpoch() > 0.)
        {
            fact("Joined", mBorn.toHTTPDateString(mHideAge ? "%d %B" : "%d %B %Y"), nullptr);
            if (!mHideAge) fact("Age", LLDateUtil::ageFromDate(mBorn, LLDate::now()), nullptr);
        }
        fact("Account", mAccount, nullptr);
        fact("Payment", mPayment, nullptr);
    }

    LLPanel::draw();
    AeloRPDraw::primary(this, getChild<LLButton>("card_open"), "Open profile");
    AeloRPDraw::outlined(this, getChild<LLButton>("card_message"), "Message");
    AeloRPDraw::outlined(this, getChild<LLButton>("card_friend"), friendNow ? "Offer teleport" : "Add friend");
}

bool LLAeloPersonCard::handleMouseDown(S32 x, S32 y, MASK mask)
{
    for (const auto& [box, go] : mHits)
        if (box.pointInRect(x, y))
        {
            const auto run = go; // the list is rebuilt on the next draw
            run();
            return true;
        }
    return LLPanel::handleMouseDown(x, y, mask);
}

bool LLAeloPersonCard::handleHover(S32 x, S32 y, MASK mask)
{
    for (const auto& [box, go] : mHits)
        if (box.pointInRect(x, y))
        {
            getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
    return LLPanel::handleHover(x, y, mask);
}
