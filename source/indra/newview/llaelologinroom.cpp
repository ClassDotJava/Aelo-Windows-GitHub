// SPDX-License-Identifier: LGPL-2.1-only
// The Lobby's controls on the sign-in screen: the bar that signs you in, the
// things in the room you can click, and the panels they open. The scenes are
// drawn by llaelolobby.cpp; accounts, passwords and the start location still
// go through the stock sign-in card (see llaelologinhome.h).
#include "llviewerprecompiledheaders.h"
#include "llaelologinhome.h"
#include "llaelolobby.h"
#include "llaelologindraw.h"
#include "llaelologinportrait.h"
#include "llaelowhatsnew.h"
#include "llaeloappearance.h"
#include "llaurexaloginanimation.h"
#include "llaurexathemepalette.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "lllineeditor.h"
#include "lllogininstance.h"
#include "llpanellogin.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewernetwork.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>

using namespace AeloLoginDraw;
using namespace AeloLobby;

namespace
{
// Set as a sign-in leaves this screen, so coming back here means it failed.
// The screen itself may have been closed and made again in between.
bool sLeftToSignIn = false;

std::string greeting()
{
    const std::time_t now = std::time(nullptr);
    const std::tm* local = std::localtime(&now);
    const int hour = local ? local->tm_hour : 12;
    return hour < 5 || hour >= 17 ? "Good evening" : hour < 12 ? "Good morning" : "Good afternoon";
}

std::string capital(std::string value)
{
    if (!value.empty()) value[0] = char(std::toupper(static_cast<unsigned char>(value[0])));
    return value;
}

std::string placeName(const std::string& where)
{
    return where == "last" ? "My last location" : where == "home" ? "My home" : where;
}

// What the record player plays: the theme's own song, or Aelo's.
std::string songName()
{
    if (AurexaLoginAnimation::audio().isMap())
        for (const auto& theme : AeloAppearance::collectionThemes)
            if (AurexaThemePalette::key() == std::string(theme.id)) return std::string(theme.name);
    return "Aelo Dawn";
}

std::string firstSentence(const std::string& item)
{
    const auto end = item.find(". ");
    auto line = end == std::string::npos ? item : item.substr(0, end);
    if (!line.empty() && line.back() == '.') line.pop_back();
    return line;
}

void face(const std::string& letter, S32 index, const LLRect& box, const LLFontGL* f, F32 alpha)
{
    static const std::array<LLColor4, 4> colors{LLColor4(.725f, .396f, .235f, 1.f), LLColor4(.247f, .431f, .549f, 1.f),
        LLColor4(.427f, .498f, .271f, 1.f), LLColor4(.498f, .353f, .486f, 1.f)};
    Draw::ellipse(box, fade(colors[size_t(index) % colors.size()], alpha));
    text(f, letter, box.getCenterX(), box.getCenterY(), fade(LLColor4(1.f, .969f, .925f, 1.f), alpha), LLFontGL::HCENTER);
}

std::string initial(const std::string& name)
{
    LLWString first = utf8str_to_wstring(name).substr(0, 1);
    LLWStringUtil::toUpper(first);
    return wstring_to_utf8str(first);
}

void knob(S32 right, S32 y, bool on, F32 u, F32 alpha)
{
    const S32 w = ll_round(46 * u), h = ll_round(26 * u), gap = llmax(2, ll_round(3 * u)), size = h - 2 * gap;
    const LLRect track(right - w, y + h / 2, right, y + h / 2 - h);
    const auto back = fade(on ? amber : LLColor4(1.f, .910f, .804f, .24f), alpha);
    Draw::rounded(track, h * .5f, back, back);
    const S32 x = on ? track.mRight - gap - size : track.mLeft + gap;
    Draw::ellipse(LLRect(x, track.mTop - gap, x + size, track.mTop - gap - size), fade(on ? amberInk : LLColor4(1.f, .965f, .918f, 1.f), alpha));
}

void chevron(S32 x, S32 y, F32 size, const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    const F32 cx = F32(x), cy = F32(y), thick = size * .42f;
    gGL.vertex2f(cx - size, cy - size * .5f); gGL.vertex2f(cx - size, cy - size * .5f - thick);
    gGL.vertex2f(cx, cy + size * .5f); gGL.vertex2f(cx, cy + size * .5f - thick);
    gGL.vertex2f(cx + size, cy - size * .5f); gGL.vertex2f(cx + size, cy - size * .5f - thick);
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}
}

void AeloLoginHome::leaving()
{
    // Only a sign-in that really started leaves the waiting state.
    sLeftToSignIn = LLStartUp::getStartupState() != STATE_LOGIN_WAIT;
}

// Takes a typed region even when Enter was not pressed.
void AeloLoginHome::takeRegion()
{
    if (!mRegion || mNook != Nook::Lift) return;
    auto region = mRegion->getText();
    LLStringUtil::trim(region);
    if (!region.empty() && region != LLPanelLogin::aeloStart()) LLPanelLogin::aeloSetStart(region);
}

void AeloLoginHome::go(Nook nook)
{
    takeRegion();
    if (mRegion && mRegion->hasFocus()) gFocusMgr.setKeyboardFocus(this);
    mNook = nook;
    mNookAt = secondsNow();
    mFocusAt = -1;
    mRoomScroll = 0;
    mClearUntil = 0.;
    mPendingRemove.clear();
    if (nook == Nook::Lift)
    {
        ensureEditors();
        const auto where = LLPanelLogin::aeloStart();
        mRegion->setText(where == "last" || where == "home" ? std::string() : where);
    }
}

void AeloLoginHome::enterWorld()
{
    takeRegion();
    mNook = Nook::Home;
    logIn(mFeatured);
}

void AeloLoginHome::loginFeedback()
{
    // Back from a sign-in that did not work: say so once, with nothing lost.
    if (sLeftToSignIn && LLStartUp::getStartupState() == STATE_LOGIN_WAIT)
    {
        sLeftToSignIn = false;
        const auto reason = LLLoginInstance::getInstance()->getResponse()["reason"].asString();
        // Those two have just asked their own question; the rest are failures.
        if (reason != "mfa_challenge" && reason != "tos")
        {
            mWrongPassword = reason == "key";
            if (mScreen==Screen::Room) go(Nook::Wrong);
            else if (mWrongPassword)
            {
                show(Screen::SignIn);
                LLPanelLogin::aeloFocusPassword();
                mNotice="Check your password and try again.";
                mNoticeUntil=secondsNow()+5.;
            }
            else
            {
                mNotice="Couldn't enter the world. Try again in a moment.";
                mNoticeUntil=secondsNow()+5.;
            }
        }
    }
}

void AeloLoginHome::drawRoom(F32 alpha)
{
    const LLRect area = getLocalRect();
    const F64 now = secondsNow();
    mRoomDefault = [this] { enterWorld(); };
    mPanelHits = 0;
    if (mRegion && mNook != Nook::Lift) mRegion->setVisible(false);

    const LLColor4 dark = fade(LLColor4(.090f, .071f, .059f, 1.f), alpha);
    Draw::rounded(area, 0.f, dark, dark);
    const bool room = !quick();
    if (room) prepare();
    if (room && ready(View::Room))
    {
        View wanted = mNook == Nook::Music ? View::Record : mNook == Nook::Lift ? View::Elevator : View::Room;
        if (!ready(wanted)) wanted = View::Room;
        if (mRoomSince <= 0.) { mRoomSince = mRoomSince < 0. ? now - 1. : now; mRoomView = mRoomFrom = wanted; mRoomViewAt = 0.; }
        if (wanted != mRoomView) { mRoomFrom = mRoomView; mRoomView = wanted; mRoomViewAt = now; }
        const F32 up = alpha * (still() ? 1.f : smooth(F32(now - mRoomSince) / .5f));
        const F32 since = still() ? 1.f : F32(now - mRoomViewAt);
        const F32 shown = smooth(since / .38f);
        if (shown < 1.f) AeloLobby::draw(area, mRoomFrom, up);
        const F32 rest = 1.f - llclamp(since / .6f, 0.f, 1.f);
        AeloLobby::draw(area, mRoomView, up * shown, 1.f + .06f * rest * rest * rest);
        if (mRoomView == View::Room) drawProps(alpha);
    }
    else
    {
        mRoomSince = 0.;
        if (!room && mNook == Nook::Home)
        {
            const Type t = type(area);
            const S32 y = area.getCenterY() + t.px(80);
            text(displayFont(), greeting(), area.getCenterX(), y, fade(cream, alpha), LLFontGL::HCENTER, area.getWidth() - 40);
            text(t.body, "Quick login is on, so the room stays off.", area.getCenterX(), y - t.px(48), fade(dim, alpha), LLFontGL::HCENTER, area.getWidth() - 40);
        }
    }
    drawRoomTop(alpha);
    drawRoomPanel(alpha);
    drawRoomBar(alpha);

    // Where the keyboard is.
    if (mFocusAt >= 0)
    {
        S32 index = 0;
        for (const auto& spot : mHits)
            if (spot.click && index++ == mFocusAt)
            {
                LLRect box = spot.rect;
                box.stretch(4);
                ring(box, 18.f, 3.f, fade(amber, alpha));
                break;
            }
    }
}

// The things in the room. Each is also a button in the top bar or the bar below.
void AeloLoginHome::drawProps(F32 alpha)
{
    struct Prop { Nook nook; F32 l, t, w, h; const char* label; bool low; };
    static const std::array<Prop, 6> props{{
        {Nook::Look, 4, 430, 284, 400, "Account details", false},
        {Nook::Music, 330, 584, 345, 92, "Music", false},
        {Nook::Window, 392, 268, 800, 300, "Window", true},
        {Nook::Lift, 1342, 334, 250, 440, "Where to?", false},
        {Nook::News, 1704, 382, 214, 192, "What\xE2\x80\x99s new", false},
        {Nook::Desk, 1704, 616, 214, 224, "Settings", false}}};
    const LLRect area = getLocalRect();
    const Stage place = stage(area);
    const Type t = type(area);
    const bool covered = (mNook != Nook::Home && hovered(mPanelBox)) || hovered(mBarBox);
    for (size_t i = 0; i < props.size(); ++i)
    {
        const auto& prop = props[i];
        LLRect box = place.rect(prop.l, prop.t, prop.w, prop.h);
        box.intersectWith(area);
        const bool over = (hovered(box) && !covered) || mFocusAt == S32(i);
        auto& glowing = mPropGlow[i];
        const F32 step = still() ? 1.f : llclamp(LLFrameTimer::getFrameDeltaTimeF32(), 0.f, .1f) / .2f;
        glowing = llclamp(glowing + (over ? step : -step), 0.f, 1.f);
        if (const F32 lit = smooth(glowing) * alpha; lit > 0.f)
        {
            const F32 radius = 20.f * place.k;
            const LLColor4 wash(1.f, .769f, .486f, .09f * lit);
            Draw::rounded(box, radius, wash, wash);
            ring(box, radius, 2.f, LLColor4(1.f, .804f, .569f, .70f * lit));
            const S32 w = width(t.body, prop.label) + 28, h = t.px(38);
            const S32 x = llclamp(box.getCenterX(), area.mLeft + w / 2 + 6, area.mRight - w / 2 - 6);
            const S32 top = prop.low ? box.mBottom - 10 : box.mTop + 10 + h;
            const LLRect tag(x - w / 2, top, x - w / 2 + w, top - h);
            Draw::rounded(tag, 10.f, fade(pane, lit), fade(pane, lit));
            text(t.body, prop.label, tag.getCenterX(), tag.getCenterY(), fade(cream, lit), LLFontGL::HCENTER);
        }
        const auto nook = prop.nook;
        hit(box, [this, nook] { go(mNook == nook ? Nook::Home : nook); });
    }
}

void AeloLoginHome::drawRoomTop(F32 alpha)
{
    const LLRect area = getLocalRect();
    const Type t = type(area);
    const S32 side = llmin(t.px(48), area.getWidth() / 20), h = t.px(47), y = area.mTop - t.px(34) - h / 2;
    const auto toggle = [this](Nook nook) { return std::function<void()>([this, nook] { go(mNook == nook ? Nook::Home : nook); }); };
    const std::array<std::pair<const char*, std::function<void()>>, 5> items{{
        {"Settings", toggle(Nook::Desk)},
        {"What\xE2\x80\x99s new", toggle(Nook::News)},
        {"Themes", [this] { show(Screen::Themes); }},
        {"Switch account", toggle(Nook::Account)},
        {"Add account", [this] { addAccount(); }}}};
    S32 x = area.mRight - side;
    for (const auto& [label, click] : items)
    {
        const S32 w = width(t.body, label) + t.px(36);
        const LLRect box(x - w, y + h / 2, x, y + h / 2 - h);
        const auto back = fade(hovered(box) ? LLColor4(.235f, .180f, .141f, .85f) : LLColor4(.078f, .063f, .059f, .55f), alpha);
        Draw::rounded(box, 12.f, back, back);
        text(t.body, label, box.getCenterX(), box.getCenterY(), fade(cream, alpha), LLFontGL::HCENTER);
        hit(box, click);
        x = box.mLeft - t.px(8);
    }
    const S32 sy=x-side>=140?y:y-h-6;
    drawStyle(LLRect(side,sy+h/2,side+136,sy+h/2-h));
}

// Always there: the account, where to start, and Enter world.
void AeloLoginHome::drawRoomBar(F32 alpha)
{
    const LLRect area = getLocalRect();
    const Type t = type(area);
    const S32 pad = t.px(14), h = t.px(68);
    const std::string enter = "Enter world", quickly = "Quick login";
    const S32 goW = width(t.go, enter) + t.px(88);
    const S32 quickW = t.px(46 + 12 + 28) + width(t.body, quickly);
    const S32 pick = llclamp((area.getWidth() - 24 - goW - quickW - pad * 5) / 2, 90, t.px(300));
    const S32 total = pad * 5 + pick * 2 + goW + quickW;
    const S32 left = area.getCenterX() - total / 2, bottom = area.mBottom + t.px(40);
    mBarBox.set(left, bottom + h + 2 * pad, left + total, bottom);
    sheet(mBarBox, 26.f * t.u, alpha);
    hit(mBarBox, {});

    const auto account = std::find_if(mAccounts.begin(), mAccounts.end(), [this](const Account& a) { return a.key == mFeatured; });
    const bool known = account != mAccounts.end();
    const S32 top = bottom + pad + h;
    S32 x = left + pad;
    const auto choice = [&](const std::string& name, const std::string& note, bool withFace, std::function<void()> click)
    {
        const LLRect box(x, top, x + pick, top - h);
        const auto back = fade(hovered(box) ? raisedOver : raised, alpha);
        Draw::rounded(box, 16.f * t.u, back, back);
        S32 at = box.mLeft + t.px(18);
        const S32 size = t.px(46);
        if (withFace && pick > 150)
        {
            face(initial(name), S32(account - mAccounts.begin()), LLRect(at, box.getCenterY() + size / 2, at + size, box.getCenterY() + size / 2 - size), t.strong, alpha);
            at += size + t.px(14);
        }
        const S32 room = box.mRight - t.px(44) - at;
        text(t.body, name, at, box.getCenterY() + t.px(12), fade(cream, alpha), LLFontGL::LEFT, room);
        text(t.small, note, at, box.getCenterY() - t.px(13), fade(dim, alpha), LLFontGL::LEFT, room);
        chevron(box.mRight - t.px(27), box.getCenterY(), 5.f * t.u, fade(cream, alpha));
        hit(box, std::move(click));
        x = box.mRight + pad;
    };
    // The grid matters only when it is not the usual one.
    std::string note = known && !account->password ? "Needs its password" : "Account";
    if (!LLGridManager::getInstance()->isInProductionGrid()) note = LLGridManager::getInstance()->getGridLabel();
    choice(known ? account->name : std::string("Choose an account"), note, known, [this] { go(mNook == Nook::Account ? Nook::Home : Nook::Account); });
    choice(placeName(LLPanelLogin::aeloStart()), "Start at", false, [this] { go(mNook == Nook::Lift ? Nook::Home : Nook::Lift); });

    const LLRect world(x, top, x + goW, top - h);
    const auto back = fade(hovered(world) ? amberOver : amber, alpha);
    Draw::rounded(world, 16.f * t.u, back, back);
    text(t.go, enter, world.getCenterX(), world.getCenterY(), fade(amberInk, alpha), LLFontGL::HCENTER);
    hit(world, [this] { enterWorld(); });

    const LLRect toggle(world.mRight + pad, top, world.mRight + pad + quickW, top - h);
    knob(toggle.mLeft + t.px(14 + 46), toggle.getCenterY(), quick(), t.u, alpha);
    text(t.body, quickly, toggle.mLeft + t.px(14 + 46 + 12), toggle.getCenterY(), fade(cream, alpha));
    hit(toggle, [this]
    {
        go(Nook::Home);
        gSavedSettings.setBOOL("AeloLobbyQuick", !gSavedSettings.getBOOL("AeloLobbyQuick"));
    });
}

void AeloLoginHome::drawRoomPanel(F32 alpha)
{
    mPanelBox.set(0, 0, 0, 0);
    if (mNook == Nook::Home) return;
    const LLRect area = getLocalRect();
    const Type t = type(area);
    const Stage place = stage(area);
    const F32 shown = still() ? 1.f : smooth(F32(secondsNow() - mNookAt) / .26f);
    alpha *= shown;
    const S32 pad = t.px(30), gap = t.px(8), one = t.px(55), two = t.px(76), head = t.px(90), foot = t.px(68), bar = t.px(150);
    const S32 tallest = area.getHeight() - bar - t.px(96);
    const auto where = LLPanelLogin::aeloStart();

    // How tall this one is, and where it goes (measured on the picture).
    S32 w = t.px(520), h = 2 * pad + head;
    F32 fromLeft = -1.f, fromRight = -1.f, fromTop = -1.f; // no top: just above the bar
    std::vector<std::string> news;
    S32 rows = 0, shownRows = 0;
    switch (mNook)
    {
    case Nook::Account:
        w = t.px(470);
        fromLeft = 392.f;
        rows = S32(mAccounts.size()) + 1;
        shownRows = llclamp((tallest - h) / (two + gap), 1, rows);
        mRoomScroll = llclamp(mRoomScroll, 0, rows - shownRows);
        h += shownRows * (two + gap) - gap;
        break;
    case Nook::Music: fromRight = 90.f; fromTop = 220.f; h += two + one + 2 * gap + foot; break;
    case Nook::Window: fromLeft = 90.f; fromTop = 220.f; h += 2 * (one + gap) + foot; break;
    case Nook::Lift: fromRight = 70.f; fromTop = 170.f; h += 2 * one + two + 3 * gap + t.px(6 + 52) + gap + foot; break;
    case Nook::News:
    {
        fromRight = 250.f;
        fromTop = 200.f;
        const auto& releases = AeloWhatsNew::releases();
        if (!releases.empty())
            for (auto it = releases.front().items.rbegin(); it != releases.front().items.rend() && news.size() < 3; ++it) news.push_back(firstSentence(*it));
        for (const auto& line : news) h += (wrap(t.body, line, w - 2 * pad - t.px(32), 2).size() > 1 ? two : one) + gap;
        h += foot;
        break;
    }
    case Nook::Look:
        fromLeft = 330.f;
        fromTop = 200.f;
        h += two + gap + foot;
        break;
    case Nook::Desk: fromRight = 250.f; fromTop = 420.f; h += 2 * (one + gap) + foot; break;
    case Nook::Wrong: fromLeft = 700.f; h += foot; break;
    case Nook::Home: break;
    }
    w = llmin(w, area.getWidth() - 24);
    S32 left = fromRight >= 0.f ? ll_round(place.x(pictureWidth - fromRight)) - w : ll_round(place.x(fromLeft));
    left = llclamp(left, 12, llmax(12, area.getWidth() - 12 - w));
    const S32 low = area.mBottom + bar + t.px(20);
    S32 top = fromTop >= 0.f ? ll_round(place.y(fromTop)) : low + h;
    top = llmax(llmin(top, area.mTop - t.px(96)), low + h);
    top = llmin(top, area.mTop - 8) - ll_round((1.f - shown) * 14.f);
    const LLRect box(left, top, left + w, top - h);
    mPanelBox = box;
    sheet(box, 26.f * t.u, alpha);
    mPanelHits = S32(std::count_if(mHits.begin(), mHits.end(), [](const Hit& spot) { return bool(spot.click); }));
    hit(box, {});

    const S32 x = box.mLeft + pad, right = box.mRight - pad, room = right - x;
    S32 y = box.mTop - pad;
    const auto title = [&](const std::string& name, const std::string& line)
    {
        text(t.title, name, x, y - t.px(18), fade(cream, alpha), LLFontGL::LEFT, room);
        text(t.small, line, x, y - t.px(54), fade(dim, alpha), LLFontGL::LEFT, room);
        y -= head;
    };
    const auto row = [&](const std::string& name, const std::string& note, bool now, std::function<void()> click, S32 inset = 0, S32 keep = 0)
    {
        const S32 tall = note.empty() ? one : two;
        const LLRect line(x, y, right, y - tall);
        if (now)
        {
            Draw::rounded(line, 14.f * t.u, fade(chosen, alpha), fade(chosen, alpha));
            Draw::rounded(LLRect(line.mLeft, line.mTop - 8, line.mLeft + 4, line.mBottom + 8), 2.f, fade(amber, alpha), fade(amber, alpha));
        }
        else
        {
            const auto back = fade(click && hovered(line) ? raisedOver : raised, alpha);
            Draw::rounded(line, 14.f * t.u, back, back);
        }
        const S32 at = line.mLeft + t.px(16) + inset, span = line.mRight - t.px(16) - keep - at;
        text(t.body, name, at, line.getCenterY() + (note.empty() ? 0 : t.px(12)), fade(cream, alpha), LLFontGL::LEFT, span);
        if (!note.empty()) text(t.small, note, at, line.getCenterY() - t.px(13), fade(dim, alpha), LLFontGL::LEFT, span);
        if (click) hit(line, std::move(click));
        y = line.mBottom - gap;
        return line;
    };
    const auto setting = [&](const std::string& name, const char* control)
    {
        const bool on = gSavedSettings.getBOOL(control);
        const std::string key = control;
        const auto line = row(name, "", false, [key] { gSavedSettings.setBOOL(key, !gSavedSettings.getBOOL(key)); }, 0, t.px(60));
        knob(line.mRight - t.px(16), line.getCenterY(), on, t.u, alpha);
    };
    S32 across = x;
    const auto press = [&](const std::string& name, bool strong, std::function<void()> click)
    {
        const S32 wide = width(strong ? t.strong : t.body, name) + t.px(strong ? 60.f : 48.f);
        const LLRect key(across, y - t.px(14), across + wide, y - t.px(14 + 54));
        const bool over = hovered(key);
        const auto back = fade(strong ? (over ? amberOver : amber) : over ? LLColor4(1.f, .910f, .804f, .18f) : raised, alpha);
        Draw::rounded(key, 12.f, back, back);
        text(strong ? t.strong : t.body, name, key.getCenterX(), key.getCenterY(), fade(strong ? amberInk : cream, alpha), LLFontGL::HCENTER);
        hit(key, std::move(click));
        across = key.mRight + t.px(10);
    };
    const auto back = [&] { press("Back", false, [this] { go(Nook::Home); }); };
    mRoomDefault = [this] { go(Nook::Home); };

    switch (mNook)
    {
    case Nook::Account:
    {
        title("Who\xE2\x80\x99s signing in?", "Saved on this computer only");
        const S32 size = t.px(46), inset = size + t.px(14);
        scrollBar(LLRect(x, y, right, y - shownRows * (two + gap) + gap), right + 7,
                  rows - shownRows, mRoomScroll, fade(cream, alpha), nullptr, two + gap);
        for (S32 i = mRoomScroll; i < mRoomScroll + shownRows && i < rows; ++i)
        {
            const LLRect mark(x + t.px(16), y - (two - size) / 2, x + t.px(16) + size, y - (two - size) / 2 - size);
            if (i == S32(mAccounts.size()))
            {
                row("Add account", "Opens the normal sign-in", false, [this] { addAccount(); }, inset);
                face("+", 2, mark, t.strong, alpha);
                continue;
            }
            const auto& account = mAccounts[size_t(i)];
            const auto key = account.key;
            const auto seen = lastOn(account.seen);
            const bool asking = mPendingRemove == key && secondsNow() < mRemoveUntil;
            const std::string remove = asking ? "Sure?" : "Remove";
            const S32 rw = width(t.small, remove) + t.px(20);
            const auto line = row(account.name, seen.empty() ? account.user : capital(seen), key == mFeatured, [this, key] { choose(key); go(Nook::Home); }, inset, rw);
            face(initial(account.name), i, mark, t.strong, alpha);
            if (hovered(line) || asking)
            {
                const LLRect chip(line.mRight - t.px(10) - rw, line.getCenterY() + t.px(17), line.mRight - t.px(10), line.getCenterY() - t.px(17));
                text(t.small, remove, chip.getCenterX(), chip.getCenterY(), fade(asking ? LLColor4(1.f, .55f, .47f, 1.f) : hovered(chip) ? cream : dim, alpha), LLFontGL::HCENTER);
                hit(chip, [this, key, asking]
                {
                    if (asking) { forget(key); return; }
                    mPendingRemove = key;
                    mRemoveUntil = secondsNow() + 4.;
                });
            }
        }
        break;
    }
    case Nook::Music:
    {
        title("Music", "Plays in this room only, never in-world");
        const bool on = gSavedSettings.getBOOL("AurexaLoginMusic");
        const bool off = gSavedSettings.getBOOL("MuteAudio") || gSavedSettings.getBOOL("MuteMusic");
        const auto song = songName();
        const std::string play = on ? "Pause" : "Play";
        const S32 bw = width(t.strong, play) + t.px(52);
        const auto flip = [] { gSavedSettings.setBOOL("AurexaLoginMusic", !gSavedSettings.getBOOL("AurexaLoginMusic")); };
        const auto line = row(song, off ? "Sound is muted in Settings" : song == "Aelo Dawn" ? "Comes with Aelo" : "Comes with your theme", true, flip, 0, bw + t.px(8));
        const LLRect key(line.mRight - t.px(14) - bw, line.getCenterY() + t.px(24), line.mRight - t.px(14), line.getCenterY() - t.px(24));
        const auto shade = fade(hovered(key) ? amberOver : amber, alpha);
        Draw::rounded(key, 14.f * t.u, shade, shade);
        text(t.strong, play, key.getCenterX(), key.getCenterY(), fade(amberInk, alpha), LLFontGL::HCENTER);
        const auto volume = row("Volume", "", false, {});
        const S32 track = t.px(250), tx = volume.mRight - t.px(20) - track, ty = volume.getCenterY();
        const F32 level = llclamp(gSavedSettings.getF32("AurexaLoginMusicVolume"), 0.f, 1.f);
        const LLColor4 groove = fade(LLColor4(1.f, .910f, .804f, .28f), alpha);
        const S32 at = tx + ll_round(level * track);
        Draw::rounded(LLRect(tx, ty + 3, tx + track, ty - 3), 3.f, groove, groove);
        if (at > tx) Draw::rounded(LLRect(tx, ty + 3, at, ty - 3), 3.f, fade(amber, alpha), fade(amber, alpha));
        Draw::ellipse(LLRect(at - 9, ty + 9, at + 9, ty - 9), fade(amber, alpha));
        mHits.push_back({LLRect(tx - 12, ty + 18, tx + track + 12, ty - 18), {}, {}, [tx, track](S32 mouse)
        {
            gSavedSettings.setF32("AurexaLoginMusicVolume", llclamp(F32(mouse - tx) / F32(track), 0.f, 1.f));
        }});
        back();
        break;
    }
    case Nook::Window:
        title("Window", "Changes this room, not Second Life");
        setting("Rain", "AeloLobbyRain");
        setting("Dusk light", "AeloLobbyDusk");
        back();
        break;
    case Nook::Lift:
    {
        title("Where to?", "Second Life still decides if a place lets you in");
        const bool region = where != "last" && where != "home";
        const auto pick = [this](const std::string& value) { return [this, value] { mRegion->setText(std::string()); LLPanelLogin::aeloSetStart(value); }; };
        ensureEditors();
        row("My last location", "", where == "last", pick("last"));
        row("My home", "", where == "home", pick("home"));
        row("A region", region ? where : std::string("Type its name"), region, [this] { mRegion->setFocus(true); mRegion->selectAll(); });
        const LLRect field(x, y - t.px(6), right, y - t.px(6 + 52));
        if (mRegion->getRect() != field) mRegion->setShape(field);
        mRegion->setVisible(true);
        y = field.mBottom - gap;
        back();
        break;
    }
    case Nook::News:
        title("What\xE2\x80\x99s new", AeloWhatsNew::releases().empty() ? std::string() : AeloWhatsNew::releases().front().date);
        for (const auto& item : news)
        {
            const auto lines = wrap(t.body, item, room - t.px(32), 2);
            const S32 tall = lines.size() > 1 ? two : one;
            const LLRect line(x, y, right, y - tall);
            Draw::rounded(line, 14.f * t.u, fade(raised, alpha), fade(raised, alpha));
            for (size_t i = 0; i < lines.size(); ++i)
                text(t.body, lines[i], x + t.px(16), line.getCenterY() + (lines.size() > 1 ? (i ? -t.px(13) : t.px(13)) : 0), fade(cream, alpha), LLFontGL::LEFT, room - t.px(32));
            y = line.mBottom - gap;
        }
        press("See everything", false, [this] { show(Screen::News); });
        back();
        break;
    case Nook::Look:
    {
        const bool picture = !mFeatured.empty() && !AeloLoginPortrait::pictureFile(mFeatured).empty();
        const auto local = std::find_if(mAccounts.begin(), mAccounts.end(),
            [this](const Account& account) { return account.key == mFeatured; });
        title("Account details", "Saved on this computer");
        if (local != mAccounts.end())
            row(local->name, local->user, true, [this] { go(Nook::Account); });
        if (picture)
        {
            const bool asking = secondsNow() < mClearUntil;
            press(asking ? "Clear it for good?" : "Clear old picture", false, [this, asking]
            {
                if (asking) { AeloLoginPortrait::clearPicture(mFeatured); mClearUntil = 0.; }
                else mClearUntil = secondsNow() + 4.;
            });
        }
        back();
        break;
    }
    case Nook::Desk:
        title("Desk", "Opens the same windows as always");
        row("Settings", "", false, [] { LLFloaterReg::showInstance("preferences"); });
        row("Themes", "", false, [this] { show(Screen::Themes); });
        back();
        break;
    case Nook::Wrong:
        title(mWrongPassword ? "That password didn\xE2\x80\x99t match" : "That didn\xE2\x80\x99t work", "Nothing was lost. Your account and place are still chosen.");
        if (mWrongPassword)
        {
            // Trying the same password again would only fail the same way.
            const auto retype = [this] { mNook = Nook::Home; show(Screen::SignIn); LLPanelLogin::aeloFocusPassword(); };
            mRoomDefault = retype;
            press("Type it again", true, retype);
            back();
        }
        else
        {
            mRoomDefault = [this] { enterWorld(); };
            press("Try again", true, [this] { enterWorld(); });
            press("Use the normal sign-in", false, [this] { mNook = Nook::Home; show(Screen::SignIn); });
        }
        break;
    case Nook::Home: break;
    }
}

bool AeloLoginHome::roomKey(KEY key, MASK mask)
{
    if (key == KEY_ESCAPE && mask == MASK_NONE && mNook != Nook::Home) { go(Nook::Home); return true; }
    if (key == KEY_TAB && (mask == MASK_NONE || mask == MASK_SHIFT))
    {
        const S32 count = S32(std::count_if(mHits.begin(), mHits.end(), [](const Hit& spot) { return bool(spot.click); }));
        if (count <= 0) return true;
        if (mRegion && mRegion->hasFocus()) gFocusMgr.setKeyboardFocus(this);
        if (mFocusAt < 0) mFocusAt = mNook != Nook::Home ? llmin(mPanelHits, count - 1) : mask == MASK_SHIFT ? count - 1 : 0;
        else mFocusAt = (mFocusAt + (mask == MASK_SHIFT ? count - 1 : 1)) % count;
        return true;
    }
    if (mask != MASK_NONE) return false;
    if (key == KEY_RETURN || (key == ' ' && mFocusAt >= 0))
    {
        auto action = mRoomDefault;
        S32 index = 0;
        for (const auto& spot : mHits)
            if (spot.click && index++ == mFocusAt) { action = spot.click; break; }
        if (action) action(); // a copy: the list is rebuilt by what it does
        return true;
    }
    if (mNook == Nook::Music && (key == KEY_LEFT || key == KEY_RIGHT))
    {
        const F32 level = gSavedSettings.getF32("AurexaLoginMusicVolume") + (key == KEY_RIGHT ? .05f : -.05f);
        gSavedSettings.setF32("AurexaLoginMusicVolume", llclamp(level, 0.f, 1.f));
        return true;
    }
    return false;
}
