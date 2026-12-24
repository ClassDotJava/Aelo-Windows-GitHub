// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelologinhome.h"
#include "llaelolobby.h"
#include "llaelologindraw.h"
#include "llaelofluxlayout.h"
#include "llaurexaloginbackground.h"
#include "llaeloicondraw.h"
#include "llaelowhatsnew.h"
#include "llaelologinportrait.h"
#include "llaeloappearance.h"
#include "llaurexacomponents.h"
#include "llaurexaglass.h"
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h"
#include "llaurexatheme.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "lllocalcliprect.h"
#include "lllineeditor.h"
#include "llpanellogin.h"
#include "llrender2dutils.h"
#include "llsecapi.h"
#include "llstartup.h"
#include "lluictrlfactory.h"
#include "llversioninfo.h"
#include "llmenugl.h"
#include "llviewermenu.h"
#include "llviewercontrol.h"
#include "llviewernetwork.h"
#include "llweb.h"
#include "llwindow.h"
#include "llviewerwindow.h"
#include "lldate.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace Draw = AurexaProfileDraw;
using namespace AeloLoginDraw;

namespace
{

const LLColor4 ink(.91f, .92f, .965f, 1.f);
const LLColor4 soft(.76f, .776f, .84f, 1.f);
const LLColor4 muted(.616f, .639f, .722f, 1.f);
const LLColor4 accent(.561f, .592f, 1.f, 1.f);
const LLColor4 accentInk(.059f, .071f, .125f, 1.f);
const LLColor4 cardFace(.102f, .118f, .165f, .88f);
const LLColor4 rim(1.f, 1.f, 1.f, .09f);
const LLColor4 good(.42f, .86f, .58f, 1.f);
const LLColor4 night(.055f, .067f, .098f, 1.f);

struct ThemeEntry
{
    std::string id, name, image;
    bool premium = false;
    LLColor4 top, bottom;
    bool signature = false;
};

LLColor4 hex(U32 value)
{
    return LLColor4(F32((value >> 16) & 255) / 255.f, F32((value >> 8) & 255) / 255.f, F32(value & 255) / 255.f, 1.f);
}

const std::vector<ThemeEntry>& themes()
{
    static const std::vector<ThemeEntry> all = []
    {
        std::vector<ThemeEntry> result;
        for (const auto& theme : AeloAppearance::originalThemes)
            result.push_back({std::string(theme.id), std::string(theme.name), "AurexaThemeCard_" + std::string(theme.id), false,
                hex(theme.darkAccent), hex(theme.dark)});
        for (const auto& theme : AeloAppearance::collectionThemes)
            result.push_back({std::string(theme.id), std::string(theme.name), "AurexaStudio70_" + std::string(theme.id), true,
                hex(theme.darkAccent), hex(theme.dark), theme.signature});
        return result;
    }();
    return all;
}

const ThemeEntry* findTheme(const std::string& id)
{
    for (const auto& theme : themes())
        if (theme.id == id) return &theme;
    return nullptr;
}

std::string lower(std::string value)
{
    LLStringUtil::toLower(value);
    return value;
}

// The theme picked at login sets the preview; this says who set it.
bool sOwnsPreview = false;
}

// ---- Setup ---------------------------------------------------------------

AeloLoginHome* AeloLoginHome::create(const LLRect& rect)
{
    LLPanel::Params p;
    p.name("aelo_login_home");
    p.rect(rect);
    p.follows.flags(FOLLOWS_ALL);
    p.mouse_opaque(false);
    p.background_visible(false);
    return new AeloLoginHome(p);
}

AeloLoginHome::AeloLoginHome(const LLPanel::Params& p) : LLAeloScrollPanel(p)
{
    mPreview = AurexaGlass::previewTheme;
    loadAccounts();
    const bool room = !mAccounts.empty() && AeloLobby::on();
    mScreen = mAccounts.empty() ? Screen::SignIn : room ? Screen::Room : Screen::Accounts;
    mScreenAt = secondsNow();
    // The first frame is already this screen: the stock form never shows first.
    LLPanelLogin::aeloShowForm(mScreen == Screen::SignIn);
    if (room && !AeloLobby::quick()) AeloLobby::prepareRoom();
}

bool AeloLoginHome::covers() const
{
    return mScreen == Screen::Room && !mAccounts.empty() && AeloLobby::on() && !LLPanelLogin::aeloNewsOpen();
}

void AeloLoginHome::ensureEditors()
{
    if (mRegion) return;
    const auto make = [this](const char* name, const char* label)
    {
        LLLineEditor::Params p;
        p.name(name);
        p.label(std::string(label));
        p.rect(LLRect(0, 40, 240, 0));
        p.max_length.bytes(128);
        p.font(LLFontGL::getFontSansSerifBig());
        p.commit_on_focus_lost(false);
        p.select_on_focus(true);
        p.follows.flags(FOLLOWS_LEFT | FOLLOWS_BOTTOM);
        p.background_image(LLUI::getUIImage("LoginFieldClear").get());
        p.background_image_focused(LLUI::getUIImage("LoginFieldFocus").get());
        p.text_color(LLColor4(.94f, .96f, 1.f, 1.f));
        p.cursor_color(LLColor4(.94f, .96f, 1.f, 1.f));
        p.text_tentative_color(LLColor4(.66f, .72f, .82f, 1.f));
        p.text_pad_left(14);
        auto* editor = LLUICtrlFactory::create<LLLineEditor>(p);
        editor->setVisible(false);
        addChild(editor);
        return editor;
    };
    mRegion = make("aelo_start_region", "Type a region name, then press Enter");
    mRegion->setCommitCallback([this](LLUICtrl*, const LLSD&)
    {
        auto region = mRegion->getText();
        LLStringUtil::trim(region);
        if (region.empty()) { LLPanelLogin::aeloSetStart("last"); mRegionOpen = false; return; }
        LLPanelLogin::aeloSetStart(region);
        mRegionOpen = false;
        mNotice = "You'll start in " + region + ".";
        mNoticeUntil = secondsNow() + 3.;
    });
    mSearch = make("aelo_theme_search", "Search themes");
}

void AeloLoginHome::loadAccounts()
{
    mAccounts.clear();
    if (!gSecAPIHandler) return;
    const auto grid = LLGridManager::getInstance()->getGrid();
    if (!gSecAPIHandler->hasCredentialMap("login_list", grid)) return;
    LLSecAPIHandler::credential_map_t saved;
    gSecAPIHandler->loadCredentialMap("login_list", grid, saved);
    const LLSD seen = AeloLoginPortrait::accounts();
    for (auto& [key, credential] : saved)
    {
        if (credential.isNull()) continue;
        Account account;
        account.key = key;
        account.user = LLPanelLogin::getUserName(credential);
        const LLSD& info = seen[key];
        account.name = info["name"].asString().empty() ? account.user : info["name"].asString();
        if (!info["user"].asString().empty()) account.user = info["user"].asString();
        account.region = info["region"].asString();
        account.seen = info["time"].asReal();
        const LLSD authenticator = credential->getAuthenticator();
        account.password = authenticator.isMap() && authenticator.has("secret") && !authenticator["secret"].asString().empty();
        mAccounts.push_back(account);
    }
    std::stable_sort(mAccounts.begin(), mAccounts.end(), [](const Account& a, const Account& b) { return a.seen > b.seen; });
    const bool known = std::any_of(mAccounts.begin(), mAccounts.end(), [this](const Account& a) { return a.key == mFeatured; });
    if (!known) mFeatured = mAccounts.empty() ? std::string() : mAccounts.front().key;
    mNextReload = secondsNow() + 5.;
}

void AeloLoginHome::show(Screen screen)
{
    const bool secondary = screen == Screen::News || screen == Screen::Themes;
    const bool returning = mScreen == Screen::Themes || mScreen == Screen::News;
    if (secondary && !returning)
        mReturnScreen = mScreen == Screen::SignIn ? Screen::SignIn : Screen::Accounts;
    mPopup = Menu::None;
    mCursor = -1;
    mOverEnter = false;
    // The Lobby takes the account cards' place while it is on.
    if (screen == Screen::Accounts || screen == Screen::Room)
        screen = mAccounts.empty() ? Screen::SignIn : AeloLobby::on() ? Screen::Room : Screen::Accounts;
    if (mScreen == Screen::Themes && screen != Screen::Themes)
    {
        // Leaving themes: keep showing the chosen theme, or go back to yours.
        const auto chosen = gSavedSettings.getString("AeloThemeAfterLogin");
        if (chosen.empty()) endPreview();
        else if (chosen != mPreview) previewTheme(chosen);
    }
    mScreen = screen;
    mScreenAt = secondsNow();
    mRegionOpen = false;
    mPendingRemove.clear();
    if ((screen == Screen::Accounts || screen == Screen::Room) && !mFeatured.empty()) LLPanelLogin::aeloChooseAccount(mFeatured);
    if (screen == Screen::Themes) { mThemeBefore = currentTheme(); mThemeScroll = 0; }
    if (screen == Screen::News) mNewsScroll = 0;
    LLPanelLogin::aeloCloseNews();
    LLPanelLogin::aeloShowForm(screen == Screen::SignIn);
    if (screen != Screen::SignIn) gFocusMgr.setKeyboardFocus(this);
    else if (returning) LLPanelLogin::giveFocus();
}

void AeloLoginHome::choose(const std::string& key)
{
    mFeatured = key;
    mPendingRemove.clear();
    LLPanelLogin::aeloChooseAccount(key);
}

void AeloLoginHome::logIn(const std::string& key)
{
    if (key.empty()) return;
    mFeatured = key;
    if (LLPanelLogin::aeloChooseAccount(key))
    {
        LLPanelLogin::aeloConnect();
        leaving();
        return;
    }
    // No saved password: the stock card asks for it, with the name filled in.
    show(Screen::SignIn);
    LLPanelLogin::aeloFocusPassword();
    mNotice = "Enter your password to log in. Tick Remember password to skip this next time.";
    mNoticeUntil = secondsNow() + 6.;
}

void AeloLoginHome::addAccount()
{
    show(Screen::SignIn);
    LLPanelLogin::aeloNewAccount();
}

void AeloLoginHome::forget(const std::string& key)
{
    LLPanelLogin::aeloForgetAccount(key);
    AeloLoginPortrait::forget(key);
    mPendingRemove.clear();
    if (mFeatured == key) mFeatured.clear();
    loadAccounts();
    if (!mFeatured.empty()) LLPanelLogin::aeloChooseAccount(mFeatured);
    mNotice = "Account and saved password removed from this computer.";
    mNoticeUntil = secondsNow() + 4.;
    if (mAccounts.empty()) show(Screen::SignIn);
}

std::string AeloLoginHome::currentTheme() const
{
    const auto preview = AurexaGlass::previewTheme;
    AurexaGlass::previewTheme.clear();
    const auto premium = AurexaGlass::premiumStyle();
    const auto id = premium.empty() ? AurexaGlass::presentation() : premium;
    AurexaGlass::previewTheme = preview;
    return id;
}

void AeloLoginHome::previewTheme(const std::string& id)
{
    if (id.empty() || id == mPreview) return;
    mPreview = id;
    AurexaGlass::previewTheme = id;
    sOwnsPreview = true;
    AurexaTheme::apply();
}

void AeloLoginHome::endPreview()
{
    if (mPreview.empty() && AurexaGlass::previewTheme.empty()) return;
    mPreview.clear();
    AurexaGlass::previewTheme.clear();
    sOwnsPreview = false;
    AurexaTheme::apply();
}

// static
void AeloLoginHome::idle()
{
    if (LLStartUp::getStartupState() != STATE_STARTED) return;
    AeloLobby::idle();
    if (sOwnsPreview)
    {
        // The login preview ends with the login screen; the real theme follows.
        sOwnsPreview = false;
        AurexaGlass::previewTheme.clear();
        AurexaTheme::apply();
    }
    static F64 since = 0.;
    const auto id = gSavedSettings.getString("AeloThemeAfterLogin");
    if (id.empty()) { since = 0.; return; }
    const F64 now = secondsNow();
    const auto* theme = findTheme(id);
    if (!theme) { gSavedSettings.setString("AeloThemeAfterLogin", ""); return; }
    if (!theme->premium)
    {
        gSavedSettings.setString("AeloThemeAfterLogin", "");
        if (auto* floater = LLFloaterReg::getTypedInstance<LLFloaterAurexaTheme>("aurexa_theme")) floater->selectTheme(id);
        return;
    }
    // Premium themes wait for your purchases to load, then apply if you own them.
    if (since <= 0.) since = now;
    if (AurexaShop::ownsTheme(id))
    {
        gSavedSettings.setString("AeloThemeAfterLogin", "");
        AurexaShop::applyTheme(id);
    }
    else if (now - since > 120.) gSavedSettings.setString("AeloThemeAfterLogin", "");
}

// ---- Input ------------------------------------------------------------------

bool AeloLoginHome::hovered(const LLRect& box) const
{
    return box.pointInRect(mMouseX, mMouseY);
}

void AeloLoginHome::hit(const LLRect& box, std::function<void()> click, std::function<void()> twice)
{
    mHits.push_back({box, std::move(click), std::move(twice), {}});
}

bool AeloLoginHome::handleMouseDown(S32 x, S32 y, MASK mask)
{
    mCursor=-1;
    if (mPopup == Menu::None && childrenHandleMouseDown(x, y, mask)) return true;
    if (mPopup == Menu::None && grabScrollBar(x, y)) return true;
    // Later hits sit on top of earlier ones (a button on a card).
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->rect.pointInRect(x, y)) continue;
        if (it->drag)
        {
            mDrag = it->drag;
            mDrag(x);
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        if (mRegion && mRegion->hasFocus()) gFocusMgr.setKeyboardFocus(nullptr);
        if (it->click)
        {
            const auto click = it->click; // the hit list is rebuilt by what it does
            click();
        }
        return true;
    }
    if (mPopup!=Menu::None) { popup(Menu::None, LLRect()); return true; }
    return false;
}

bool AeloLoginHome::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollPanel::handleMouseUp(x, y, mask);
    if (hasMouseCapture())
    {
        gFocusMgr.setMouseCapture(nullptr);
        mDrag = {};
        return true;
    }
    return LLPanel::handleMouseUp(x, y, mask);
}

void AeloLoginHome::onMouseCaptureLost()
{
    mDrag = {};
    LLAeloScrollPanel::onMouseCaptureLost();
}

bool AeloLoginHome::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->rect.pointInRect(x, y)) continue;
        if (it->twice) { const auto twice = it->twice; twice(); }
        return true;
    }
    return LLPanel::handleDoubleClick(x, y, mask);
}

bool AeloLoginHome::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollPanel::handleHover(x, y, mask);
    mMouseX = x;
    mMouseY = y;
    if (hasMouseCapture() && mDrag) { mDrag(x); return true; }
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->rect.pointInRect(x, y))
        {
            getWindow()->setCursor(it->click || it->drag ? UI_CURSOR_HAND : UI_CURSOR_ARROW);
            return true;
        }
    return LLAeloScrollPanel::handleHover(x, y, mask);
}

bool AeloLoginHome::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (mPopup!=Menu::None)
    {
        if (mPopup==Menu::Accounts)
        {
            mFirstAccount=llclamp(mFirstAccount+clicks,0,llmax(0,S32(mAccounts.size())-mAccountCapacity));
            mCursor=-1;
        }
        return true;
    }
    if (mScreen == Screen::Room)
    {
        if (mNook == Nook::Account) mRoomScroll = llmax(0, mRoomScroll + clicks); // drawing keeps it in range
        return true;
    }
    if (mScreen == Screen::News)
    {
        mNewsScroll = llclamp(mNewsScroll + clicks * 60, 0, mMaxNewsScroll);
        return true;
    }
    if (mScreen == Screen::Themes)
    {
        mThemeScroll = llclamp(mThemeScroll + clicks * 60, 0, mMaxThemeScroll);
        return true;
    }
    return false;
}

bool AeloLoginHome::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollPanel::handleKeyHere(key, mask);
    if (key == KEY_ESCAPE && LLPanelLogin::aeloNewsOpen()) { LLPanelLogin::aeloCloseNews(); return true; }
    if ((fluxActive() || mScreen == Screen::Accounts || mPopup!=Menu::None) && fluxKey(key,mask)) return true;
    if (mask == MASK_NONE && ((mScreen == Screen::News && (key == KEY_ESCAPE || key == KEY_BACKSPACE)) ||
                              (mScreen == Screen::Themes && key == KEY_ESCAPE)))
    {
        show(mReturnScreen);
        return true;
    }
    if (mScreen == Screen::News && mask == MASK_NONE && (key == KEY_DOWN || key == KEY_UP || key == KEY_PAGE_DOWN || key == KEY_PAGE_UP))
    {
        const S32 step = key == KEY_PAGE_DOWN || key == KEY_PAGE_UP ? 300 : 60;
        mNewsScroll = llclamp(mNewsScroll + (key == KEY_DOWN || key == KEY_PAGE_DOWN ? step : -step), 0, mMaxNewsScroll);
        return true;
    }
    if (mScreen == Screen::Room && roomKey(key, mask)) return true;
    if (mScreen != Screen::Accounts || mask != MASK_NONE) return LLPanel::handleKeyHere(key, mask);
    if (key == KEY_LEFT || key == KEY_RIGHT)
    {
        auto it = std::find_if(mAccounts.begin(), mAccounts.end(), [this](const Account& a) { return a.key == mFeatured; });
        if (it == mAccounts.end()) return true;
        const auto index = std::distance(mAccounts.begin(), it) + (key == KEY_RIGHT ? 1 : -1);
        if (index >= 0 && index < (S32)mAccounts.size()) choose(mAccounts[index].key);
        return true;
    }
    return LLPanel::handleKeyHere(key, mask);
}

// ---- Shared pieces ---------------------------------------------------------

void AeloLoginHome::button(const std::string& label, const LLRect& box, bool primary, F32 alpha, std::function<void()> click)
{
    const bool over = hovered(box);
    if (primary)
    {
        const auto face = over ? Draw::mix(accent, LLColor4::white, .12f) : accent;
        Draw::rounded(box, 12.f, fade(face, alpha), fade(face, alpha));
        text(titleFont(), label, box.getCenterX(), box.getCenterY(), fade(accentInk, alpha), LLFontGL::HCENTER, box.getWidth() - 20);
    }
    else
    {
        panel(box, 12.f, fade(LLColor4(1.f, 1.f, 1.f, over ? .10f : .04f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .16f), alpha));
        text(bodyFont(true), label, box.getCenterX(), box.getCenterY(), fade(ink, alpha), LLFontGL::HCENTER, box.getWidth() - 20);
    }
    if (click) hit(box, std::move(click));
}

void AeloLoginHome::drawScrim(F32 alpha)
{
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    // Darker toward the bottom where the cards are, lighter at the top so
    // the background art still shows.
    const S32 mid = S32(H * .62f);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.color4fv(fade(night, .43f * alpha).mV); gGL.vertex2i(0, 0); gGL.vertex2i(W, 0);
    gGL.color4fv(fade(night, .22f * alpha).mV); gGL.vertex2i(0, mid); gGL.vertex2i(W, mid);
    gGL.color4fv(fade(night, .30f * alpha).mV); gGL.vertex2i(0, H); gGL.vertex2i(W, H);
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

void AeloLoginHome::drawTopBar(F32 alpha)
{
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 pad = llclamp(S32(W * .045f), 20, 64);
    const S32 y = H - llmax(30, pad * 2 / 3) - 8;
    const bool picking = mScreen == Screen::Accounts;
    const bool stacked = picking && W < 880;
    if (!picking)
    {
        Draw::ellipse(LLRect(pad, y + 6, pad + 12, y - 6), fade(accent, alpha));
        text(titleFont(), "AELO", pad + 20, y, fade(LLColor4(.92f, .93f, 1.f, 1.f), alpha));
    }

    struct Tab { const char* label; S32 kind; };
    const bool system = LLGridManager::getInstance()->isSystemGrid();
    const bool form = mScreen != Screen::Accounts && mReturnScreen == Screen::SignIn;
    std::vector<Tab> tabs{{form ? "Sign in" : AeloLobby::on() ? "Lobby" : "Accounts", 0}, {"Themes", 1}, {"What\xE2\x80\x99s new", 2}};
    if (system) tabs.push_back({"Grid status", 3});
    const auto* f = W < 620 ? smallFont(true) : bodyFont(true);
    const S32 space = W < 620 ? 16 : 32;
    if (picking && W < 450) tabs.erase(tabs.begin());
    S32 total = 8;
    for (const auto& tab : tabs) total += width(f, tab.label) + space;
    const LLRect capsule(W / 2 - total / 2, y + 22, W / 2 + total / 2, y - 22);
    const S32 sideY = stacked ? y - 47 : y;
    if (picking) drawStyle(LLRect(pad, sideY + 19, pad + 136, sideY - 19));
    panel(capsule, 22.f, fade(hex(0x111318), .96f * alpha), fade(ink, .18f * alpha));
    S32 x = capsule.mLeft + 4;
    for (const auto& tab : tabs)
    {
        const S32 w = width(f, tab.label) + space;
        const LLRect box(x, y + 18, x + w, y - 18);
        const bool active = (tab.kind == 0 && mScreen != Screen::Themes && mScreen != Screen::News) ||
            (tab.kind == 1 && mScreen == Screen::Themes) || (tab.kind == 2 && mScreen == Screen::News);
        if (active) Draw::rounded(box, 18.f, fade(ink, alpha), fade(ink, alpha));
        else if (hovered(box)) Draw::rounded(box, 18.f, fade(LLColor4(1.f, 1.f, 1.f, .08f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .08f), alpha));
        text(f, tab.label, box.getCenterX(), y, fade(active ? accentInk : hovered(box) ? ink : soft, alpha), LLFontGL::HCENTER);
        const S32 kind = tab.kind;
        hit(box, [this, kind]
        {
            if (kind == 0) show(mScreen == Screen::Accounts ? Screen::Accounts : mReturnScreen);
            else if (kind == 1) show(Screen::Themes);
            else if (kind == 2) show(Screen::News);
            else LLWeb::loadURLExternal("https://status.secondlifegrid.net/");
        });
        x += w;
    }

    // Which grid you're logging in to; opens the sign-in options to change it.
    const std::string grid = LLGridManager::getInstance()->getGridLabel();
    const auto* pf = bodyFont();
    const S32 available = stacked ? W - 2 * pad - 144 : W - pad - capsule.mRight - 12;
    if (available < 64) return;
    const S32 pw = llmin(available, width(pf, grid) + 44);
    const LLRect pill(W - pad - pw, sideY + 17, W - pad, sideY - 17);
    panel(pill, 17.f, fade(hex(0x111318), (hovered(pill) ? 1.f : .95f) * alpha), fade(ink, .18f * alpha));
    Draw::ellipse(LLRect(pill.mLeft + 14, sideY + 4, pill.mLeft + 22, sideY - 4), fade(good, alpha));
    text(pf, grid, pill.mLeft + 30, sideY, fade(ink, alpha), LLFontGL::LEFT, pw - 36);
    hit(pill, [this] { show(Screen::SignIn); LLPanelLogin::aeloOpenOptions(); });
}

void AeloLoginHome::drawFooter(const LLRect& box, F32 alpha)
{
    panel(box, box.getHeight() * .5f, fade(LLColor4(.06f, .07f, .1f, .86f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .08f), alpha));
    const auto* f = smallFont();
    const auto* link = smallFont(true);
    const S32 y = box.getCenterY();
    S32 x = box.mLeft + 18;
    if (box.getWidth() < 620)
    {
        text(link, "Change background", x, y, fade(hovered(box) ? ink : soft, alpha));
        text(f, LLVersionInfo::instance().getShortVersion(), box.mRight - 18, y, fade(soft, alpha),
             LLFontGL::RIGHT, llmax(24, box.getWidth() - 180));
        hit(box, [this] { show(Screen::Themes); });
        return;
    }
    const bool own = !gSavedSettings.getString("AurexaLoginBackgroundFile").empty();
    const S32 dim = ll_round(llclamp(gSavedSettings.getF32("AurexaLoginBackgroundDim"), 0.f, .8f) * 100.f);
    const std::string background = std::string("Background: ") + (own ? "your picture" : "theme art") + llformat(" \xC2\xB7 dimmed %d%%", dim);
    text(f, background, x, y, fade(soft, alpha));
    x += width(f, background) + 12;
    const LLRect change(x - 4, y + 12, x + width(link, "Change") + 4, y - 12);
    text(link, "Change", x, y, fade(hovered(change) ? ink : accent, alpha));
    hit(change, [this] { show(Screen::Themes); });
    x = change.mRight + 28;

    const auto chosen = gSavedSettings.getString("AeloThemeAfterLogin");
    const auto* now = findTheme(currentTheme());
    const auto* next = findTheme(chosen);
    std::string theme = "Theme: " + (now ? now->name : std::string("Aelo"));
    if (next && next != now) theme += " \xE2\x86\x92 " + next->name + " when you log in";
    if (x + width(f, theme) + 80 < box.mRight - 260)
    {
        Draw::ellipse(LLRect(x, y + 4, x + 8, y - 4), fade(accent, alpha));
        x += 16;
        text(f, theme, x, y, fade(soft, alpha));
        x += width(f, theme) + 12;
        const LLRect sw(x - 4, y + 12, x + width(link, "Switch") + 4, y - 12);
        text(link, "Switch", x, y, fade(hovered(sw) ? ink : accent, alpha));
        hit(sw, [this] { show(Screen::Themes); });
    }
    const std::string version = LLVersionInfo::instance().getChannel() + " " + LLVersionInfo::instance().getShortVersion();
    text(f, version, box.mRight - 18, y, fade(muted, alpha), LLFontGL::RIGHT, 240);
}

void AeloLoginHome::drawAccounts(F32 alpha)
{
    const S32 w = getRect().getWidth(), h = getRect().getHeight();
    const S32 pad = llclamp(S32(w * .045f), 20, 64);
    const bool footer = h >= 570;
    const S32 gap = footer ? llmin(42, pad) : 0;
    const S32 top = h - llmax(30, pad * 2 / 3) - (w < 880 ? 83 : 44);
    const S32 bottom = footer ? gap + 60 : 12;
    const S32 span = llmin(462, w - 36);
    const S32 tall = llmax(0, llmin(490, top - bottom));
    if (span < 180 || tall < 100) return;
    const S32 y = (top + bottom) / 2;
    const S32 center = AeloFlux::cardCenter(w);
    const LLRect card(center - span / 2, y + tall / 2, center + span / 2, y - tall / 2);
    const S32 inset = llclamp(span / 13, 12, 34);
    const S32 insetY = llclamp(tall / 14, 8, 32);
    panel(card, 24.f, fade(hex(0x111318), .985f * alpha), fade(ink, .22f * alpha));
    drawAccountPanel(LLRect(card.mLeft + inset, card.mTop - insetY, card.mRight - inset, card.mBottom + insetY),
                     alpha, false);
    if (footer) drawFooter(LLRect(pad, gap + 44, w - pad, gap), alpha);
}

// ---- Sign in ------------------------------------------------------------------

bool AeloLoginHome::compactSignIn() const
{
    return mScreen == Screen::SignIn && !LLPanelLogin::aeloNewsOpen();
}

void AeloLoginHome::drawSignIn(F32 alpha)
{
    if (mAccounts.empty() && mNextReload < secondsNow()) loadAccounts();
    const S32 w = getRect().getWidth(), h = getRect().getHeight();
    const auto plan = AeloFlux::layout(w, h);
    const S32 y = h - plan.bar / 2;
    const S32 margin = llclamp(w / 30, 12, 44);
    drawStyle(LLRect(margin, y + 19, margin + 136, y - 19));
    const auto link = [&](const LLRect& rect, const std::string& label, Screen screen)
    {
        const auto base = fade(hex(0x111318), (hovered(rect) ? 1.f : .95f) * alpha);
        panel(rect, 12.f, base, fade(ink, .2f * alpha));
        text(smallFont(true), label, rect.getCenterX(), rect.getCenterY(), fade(ink, alpha),
             LLFontGL::HCENTER, rect.getWidth() - 14);
        hit(rect, [this, screen] { show(screen); });
    };
    if (!mAccounts.empty())
    {
        const S32 width = llmin(164, w - margin * 2 - 144);
        link(LLRect(w - margin - width, y + 19, w - margin, y - 19), width < 138 ? "Accounts" : "Saved accounts", Screen::Accounts);
    }
    const S32 bottom = plan.bottom / 2;
    link(LLRect(w / 2 - 103, bottom + 18, w / 2 + 103, bottom - 18), "Themes and background", Screen::Themes);
}

// ---- Themes ---------------------------------------------------------------------

void AeloLoginHome::drawToggle(const std::string& label, const char* setting, bool inverted, const LLRect& row, F32 alpha)
{
    const bool on = gSavedSettings.getBOOL(setting) != inverted;
    text(bodyFont(), label, row.mLeft, row.getCenterY(), fade(ink, alpha), LLFontGL::LEFT, row.getWidth() - 60);
    const LLRect track(row.mRight - 42, row.getCenterY() + 12, row.mRight, row.getCenterY() - 12);
    const auto face = on ? accent : LLColor4(1.f, 1.f, 1.f, .18f);
    Draw::rounded(track, 12.f, fade(face, alpha), fade(face, alpha));
    const S32 knob = on ? track.mRight - 21 : track.mLeft + 3;
    Draw::ellipse(LLRect(knob, track.mTop - 3, knob + 18, track.mBottom + 3), fade(LLColor4::white, alpha));
    const std::string name = setting;
    hit(row, [name] { gSavedSettings.setBOOL(name, !gSavedSettings.getBOOL(name)); });
}

void AeloLoginHome::drawSlider(const std::string& label, const char* setting, F32 low, F32 high, const LLRect& row, F32 alpha)
{
    const F32 value = llclamp(gSavedSettings.getF32(setting), low, high);
    const F32 t = (value - low) / (high - low);
    text(bodyFont(), label, row.mLeft, row.mTop - 10, fade(soft, alpha));
    text(bodyFont(), llformat("%d%%", ll_round(value * 100.f)), row.mRight, row.mTop - 10, fade(ink, alpha), LLFontGL::RIGHT);
    const S32 ty = row.mBottom + 10;
    const LLRect track(row.mLeft, ty + 3, row.mRight, ty - 3);
    Draw::rounded(track, 3.f, fade(LLColor4(1.f, 1.f, 1.f, .14f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .14f), alpha));
    const S32 x = row.mLeft + ll_round(t * row.getWidth());
    Draw::rounded(LLRect(row.mLeft, ty + 3, x, ty - 3), 3.f, fade(accent, alpha), fade(accent, alpha));
    Draw::ellipse(LLRect(x - 9, ty + 9, x + 9, ty - 9), fade(LLColor4::white, alpha));
    const std::string name = setting;
    const LLRect area(row.mLeft - 10, ty + 14, row.mRight + 10, ty - 14);
    mHits.push_back({area, {}, {}, [name, low, high, area](S32 mouse)
    {
        const F32 at = llclamp(F32(mouse - area.mLeft - 10) / F32(llmax(1, area.getWidth() - 20)), 0.f, 1.f);
        gSavedSettings.setF32(name, low + at * (high - low));
    }});
}

// What's new: release cards drawn here from the list built into the viewer,
// so the page is never blank and Back (or Esc) always returns.
void AeloLoginHome::drawNews(F32 alpha)
{
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 pad = llclamp(S32(W * .045f), 20, 64);
    const S32 top = H - llmax(30, pad * 2 / 3) - 8;
    const S32 headY = top - llclamp(H / 11, 56, 86);
    if (mSearch) mSearch->setVisible(false);
    if (mRegion) mRegion->setVisible(false);
    text(displayFont(), "What\xE2\x80\x99s new", pad, headY, fade(ink, alpha));
    button("Back", LLRect(W - pad - 120, headY + 22, W - pad, headY - 22), false, alpha,
        [this] { show(mReturnScreen); });

    // Word wrap for the bullet lines.
    const auto wrap = [](const LLFontGL* f, const std::string& value, S32 maxWidth)
    {
        std::vector<std::string> lines;
        std::string line;
        size_t start = 0;
        while (start < value.size())
        {
            size_t end = value.find(' ', start);
            if (end == std::string::npos) end = value.size();
            const std::string word = value.substr(start, end - start);
            const std::string tryLine = line.empty() ? word : line + " " + word;
            if (!line.empty() && width(f, tryLine) > maxWidth) { lines.push_back(line); line = word; }
            else line = tryLine;
            start = end + 1;
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    };

    const S32 columnWidth = llmin(W - 2 * pad, 860);
    const S32 left = (W - columnWidth) / 2;
    const LLRect area(left - 8, headY - 40, left + columnWidth + 8, 24);
    const auto* body = bodyFont();
    const auto* small = smallFont();
    const auto* title = titleFont();
    const S32 lineHeight = S32(body->getLineHeight()) + 6;
    const S32 inner = columnWidth - 64;

    // Measure, then draw within the scrolled column.
    S32 content = 0;
    std::vector<std::vector<std::vector<std::string>>> wrapped;
    for (const auto& release : AeloWhatsNew::releases())
    {
        std::vector<std::vector<std::string>> items;
        S32 height = 92;
        for (const auto& item : release.items)
        {
            items.push_back(wrap(body, item, inner));
            height += S32(items.back().size()) * lineHeight + 8;
        }
        wrapped.push_back(items);
        content += height + 18;
    }
    mMaxNewsScroll = llmax(0, content - area.getHeight());
    mNewsScroll = llclamp(mNewsScroll, 0, mMaxNewsScroll);
    scrollBar(area, area.mRight + 4, mMaxNewsScroll, mNewsScroll, fade(ink, alpha));

    LLLocalClipRect clip(area);
    S32 y = area.mTop + mNewsScroll;
    const auto& releases = AeloWhatsNew::releases();
    for (size_t r = 0; r < releases.size(); ++r)
    {
        const auto& release = releases[r];
        S32 height = 92;
        for (const auto& lines : wrapped[r]) height += S32(lines.size()) * lineHeight + 8;
        const LLRect card(left, y, left + columnWidth, y - height);
        y -= height + 18;
        if (card.mBottom > area.mTop) continue;
        if (card.mTop < area.mBottom) break;
        panel(card, 20.f, fade(cardFace, alpha), fade(rim, alpha));
        if (r == 0)
        {
            // The newest release wears a small "Latest" pill.
            const S32 pw = width(small, "Latest") + 24;
            const LLRect pill(card.mRight - 24 - pw, card.mTop - 18, card.mRight - 24, card.mTop - 44);
            Draw::rounded(pill, 13.f, fade(accent, alpha), fade(accent, alpha));
            text(small, "Latest", pill.getCenterX(), pill.getCenterY(), fade(accentInk, alpha), LLFontGL::HCENTER);
        }
        text(small, release.date, card.mLeft + 32, card.mTop - 30, fade(muted, alpha));
        text(title, release.title, card.mLeft + 32, card.mTop - 62, fade(ink, alpha), LLFontGL::LEFT, columnWidth - 64 - 110);
        S32 ly = card.mTop - 96;
        for (const auto& lines : wrapped[r])
        {
            Draw::ellipse(LLRect(card.mLeft + 34, ly + 3, card.mLeft + 40, ly - 3), fade(accent, alpha));
            for (const auto& line : lines)
            {
                text(body, line, card.mLeft + 52, ly, fade(soft, alpha), LLFontGL::LEFT, inner);
                ly -= lineHeight;
            }
            ly -= 8;
        }
    }
}

void AeloLoginHome::drawThemes(F32 alpha)
{
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 pad = llclamp(S32(W * .045f), 20, 64);
    const S32 top = H - llmax(30, pad * 2 / 3) - 8;
    const S32 headY = top - llclamp(H / 11, 56, 86);
    text(displayFont(), "Themes", pad, headY, fade(ink, alpha));

    // Keep the filter group clear of the title and search on narrow displays.
    ensureEditors();
    constexpr std::array<std::pair<const char*, const char*>, 4> filters{{
        {"All", "all"}, {"Free", "free"}, {"Premium", "premium"}, {"Signature", "signature"}
    }};
    const auto* ff = W < 760 ? smallFont(true) : bodyFont(true);
    const S32 inset = W < 760 ? 18 : 30;
    S32 total = 8;
    for (const auto& filter : filters) total += width(ff, filter.first) + inset;
    const S32 room = W - 2 * pad - width(displayFont(), "Themes") - 24;
    const bool wrap = room < total + 14 + 156;
    const S32 searchW = llmin(250, wrap ? room : room - total - 14);
    const LLRect search(W - pad - searchW, headY + 22, W - pad, headY - 20);
    if (mSearch->getRect() != search) mSearch->setShape(search);
    mSearch->setVisible(true);
    mRegion->setVisible(false);
    const S32 filterY = wrap ? headY - 52 : headY;
    S32 x = wrap ? pad + total : search.mLeft - 14;
    const LLRect group(x - total, filterY + 21, x, filterY - 21);
    panel(group, 13.f, fade(LLColor4(1.f, 1.f, 1.f, .06f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .09f), alpha));
    x = group.mLeft + 4;
    for (const auto& filter : filters)
    {
        const S32 w = width(ff, filter.first) + inset;
        const LLRect box(x, filterY + 17, x + w, filterY - 17);
        const bool on = mThemeFilter == filter.second;
        if (on) Draw::rounded(box, 10.f, fade(ink, alpha), fade(ink, alpha));
        text(ff, filter.first, box.getCenterX(), filterY, fade(on ? accentInk : soft, alpha), LLFontGL::HCENTER);
        const std::string value = filter.second;
        hit(box, [this, value] { mThemeFilter = value; mThemeScroll = 0; });
        x += w;
    }

    const S32 bodyTop = filterY - 48, bodyBottom = pad;
    const S32 side = W < 1000 ? 300 : 350;
    const LLRect panelBox(W - pad - side, bodyTop, W - pad, bodyBottom);
    const S32 gridLeft = pad, gridRight = panelBox.mLeft - 28;
    const S32 columns = gridRight - gridLeft >= 720 ? 3 : gridRight - gridLeft >= 490 ? 2 : 1;
    const S32 gap = 20;
    const S32 cardW = (gridRight - gridLeft - gap * (columns - 1)) / columns;
    const S32 artH = cardW * 9 / 16, cardH = artH + 62;

    const auto query = lower(mSearch->getText());
    const auto chosen = gSavedSettings.getString("AeloThemeAfterLogin");
    std::vector<const ThemeEntry*> shown;
    for (const auto& theme : themes())
    {
        if (mThemeFilter == "free" && theme.premium) continue;
        if (mThemeFilter == "premium" && (!theme.premium || theme.signature)) continue;
        if (mThemeFilter == "signature" && !theme.signature) continue;
        if (!query.empty() && lower(theme.name).find(query) == std::string::npos) continue;
        shown.push_back(&theme);
    }
    const S32 rows = (S32(shown.size()) + columns - 1) / columns;
    mMaxThemeScroll = llmax(0, rows * (cardH + gap) - (bodyTop - bodyBottom));
    mThemeScroll = llclamp(mThemeScroll, 0, mMaxThemeScroll);
    scrollBar(LLRect(gridLeft, bodyTop, gridRight, bodyBottom), gridRight + 14, mMaxThemeScroll, mThemeScroll, fade(ink, alpha));
    {
        LLLocalClipRect clip(LLRect(gridLeft - 12, bodyTop + 6, gridRight + 12, bodyBottom));
        if (shown.empty())
        {
            text(bodyFont(), "No themes match your search.", gridLeft, bodyTop - 16, fade(soft, alpha), LLFontGL::LEFT, gridRight - gridLeft);
        }
        for (std::size_t i = 0; i < shown.size(); ++i)
        {
            const auto& theme = *shown[i];
            const S32 column = S32(i) % columns, row = S32(i) / columns;
            const S32 cx = gridLeft + column * (cardW + gap);
            const S32 cy = bodyTop + mThemeScroll - row * (cardH + gap);
            if (cy - cardH > bodyTop || cy < bodyBottom) continue;
            const LLRect card(cx, cy, cx + cardW, cy - cardH);
            const bool previewing = theme.id == mPreview;
            const bool inUse = theme.id == mThemeBefore;
            const bool over = hovered(card) && card.mTop <= bodyTop + 6;
            panel(card, 16.f, fade(LLColor4(.102f, .118f, .165f, .92f), alpha),
                fade(previewing ? accent : over ? LLColor4(1.f, 1.f, 1.f, .22f) : rim, alpha), previewing ? 2.f : 1.f);
            const LLRect art(card.mLeft + 2, card.mTop - 2, card.mRight - 2, card.mTop - 2 - artH);
            const auto image = LLUI::getUIImage(theme.image);
            if (image && image->getImage())
            {
                const auto uv = Draw::clippedCover(image->getClipRegion(), image->getWidth(), image->getHeight(), art.getWidth(), art.getHeight());
                Draw::rounded(art, 14.f, fade(LLColor4::white, alpha), fade(LLColor4::white, alpha), image->getImage(), uv);
            }
            else Draw::rounded(art, 14.f, fade(theme.top, alpha), fade(theme.bottom, alpha));
            LLRectf pose;
            if (const auto film = theme.signature ? AurexaShop::signatureCover(theme.id, pose) : LLUIImagePtr())
                Draw::rounded(art, 14.f, fade(LLColor4::white, alpha), fade(LLColor4::white, alpha), film->getImage(),
                    Draw::clippedCover(pose, 256, 128, art.getWidth(), art.getHeight()));
            const S32 ty = card.mBottom + 38;
            text(bodyFont(true), theme.name, card.mLeft + 16, ty, fade(ink, alpha), LLFontGL::LEFT, cardW - 32);
            const std::string kind = theme.signature ? "Signature" : theme.premium ? "Premium" : "Free";
            text(smallFont(), kind, card.mLeft + 16, ty - 20, fade(muted, alpha), LLFontGL::LEFT, cardW - 110);
            const std::string badge = theme.id == chosen ? "After login" : previewing ? "Previewing" : inUse ? "In use" : over ? "Preview" : "";
            if (!badge.empty())
            {
                const auto* bf = smallFont(true);
                const S32 bw = width(bf, badge) + 20;
                const LLRect chip(card.mRight - 14 - bw, ty - 8, card.mRight - 14, ty - 32);
                const bool strong = theme.id == chosen || previewing || inUse;
                const auto face = strong ? LLColor4(.56f, .59f, 1.f, .22f) : LLColor4(1.f, 1.f, 1.f, 0.f);
                Draw::rounded(chip, 8.f, fade(face, alpha), fade(face, alpha));
                text(bf, badge, chip.getCenterX(), chip.getCenterY(), fade(LLColor4(.78f, .8f, 1.f, 1.f), alpha), LLFontGL::HCENTER);
            }
            const std::string id = theme.id;
            LLRect clickable = card;
            clickable.mTop = llmin(clickable.mTop, bodyTop + 6);
            clickable.mBottom = llmax(clickable.mBottom, bodyBottom);
            if (clickable.mTop > clickable.mBottom) hit(clickable, [this, id] { previewTheme(id); });
        }
    }

    // Background settings and Apply.
    panel(panelBox, 18.f, fade(LLColor4(.102f, .118f, .165f, .92f), alpha), fade(rim, alpha));
    const S32 px = panelBox.mLeft + 22, pr = panelBox.mRight - 22;
    S32 y = panelBox.mTop - 30;
    text(headFont(), "Background", px, y, fade(ink, alpha));
    y -= 30;
    const bool own = !gSavedSettings.getString("AurexaLoginBackgroundFile").empty();
    const S32 half = (pr - px - 10) / 2;
    const S32 tileH = llclamp(panelBox.getHeight() / 8, 56, 84);
    const LLRect themeTile(px, y, px + half, y - tileH), ownTile(pr - half, y, pr, y - tileH);
    {
        const auto* art = findTheme(mPreview.empty() ? mThemeBefore : mPreview);
        const auto image = art ? LLUI::getUIImage(art->image) : LLUIImagePtr();
        if (image && image->getImage())
        {
            const auto uv = Draw::clippedCover(image->getClipRegion(), image->getWidth(), image->getHeight(), themeTile.getWidth(), themeTile.getHeight());
            Draw::rounded(themeTile, 12.f, fade(LLColor4::white, alpha), fade(LLColor4::white, alpha), image->getImage(), uv);
        }
        else Draw::rounded(themeTile, 12.f, fade(LLColor4(.17f, .70f, .75f, 1.f), alpha), fade(LLColor4(.04f, .23f, .29f, 1.f), alpha));
        Draw::rounded(themeTile, 12.f, fade(LLColor4(0.f, 0.f, 0.f, .25f), alpha), fade(LLColor4(0.f, 0.f, 0.f, .55f), alpha));
        if (!own) ring(themeTile, 12.f, 2.f, fade(accent, alpha));
        text(bodyFont(true), "Theme art", themeTile.getCenterX(), themeTile.getCenterY(), fade(LLColor4::white, alpha), LLFontGL::HCENTER, half - 12);
        hit(themeTile, [] { LLPanelLogin::aeloUseThemeBackground(); });

        panel(ownTile, 12.f, fade(LLColor4(1.f, 1.f, 1.f, hovered(ownTile) ? .09f : .04f), alpha), fade(own ? accent : LLColor4(1.f, 1.f, 1.f, .14f), alpha), own ? 2.f : 1.f);
        text(bodyFont(true), "Your picture", ownTile.getCenterX(), ownTile.getCenterY() + 9, fade(soft, alpha), LLFontGL::HCENTER, half - 12);
        text(smallFont(), own ? "Change\xE2\x80\xA6" : "or GIF\xE2\x80\xA6", ownTile.getCenterX(), ownTile.getCenterY() - 11, fade(muted, alpha), LLFontGL::HCENTER, half - 12);
        hit(ownTile, [] { LLFloaterReg::showInstance("aurexa_login_background"); });
    }
    y -= tileH + 22;
    drawSlider("Dim", "AurexaLoginBackgroundDim", 0.f, .8f, LLRect(px, y, pr, y - 40), alpha);
    y -= 52;
    drawToggle("Fill the screen", "AurexaLoginBackgroundFit", true, LLRect(px, y, pr, y - 30), alpha);
    y -= 38;
    drawToggle("Animate", "AurexaLoginAnimate", false, LLRect(px, y, pr, y - 30), alpha);
    y -= 38;
    drawToggle("Login music", "AurexaLoginMusic", false, LLRect(px, y, pr, y - 30), alpha);
    y -= 38;
    if (gSavedSettings.getBOOL("AurexaLoginMusic"))
    {
        drawSlider("Volume", "AurexaLoginMusicVolume", 0.f, 1.f, LLRect(px, y, pr, y - 40), alpha);
        y -= 50;
    }

    if (y - 30 > panelBox.mBottom + 110) drawStyle(LLRect(px, y + 3, pr, y - 33));
    y -= 38;

    // Apply
    const LLRect apply(px, panelBox.mBottom + 72, pr, panelBox.mBottom + 24);
    const auto* previewing = findTheme(mPreview);
    std::string note;
    if (!previewing || mPreview == mThemeBefore)
    {
        note = "Click a theme to preview it here.";
        button(chosen.empty() ? "Pick a theme" : "Keep my current theme", apply, false, alpha, [this]
        {
            gSavedSettings.setString("AeloThemeAfterLogin", "");
            endPreview();
        });
    }
    else if (mPreview == chosen)
    {
        note = "It becomes your theme as soon as you log in.";
        button("Chosen \xC2\xB7 undo", apply, false, alpha, [this]
        {
            gSavedSettings.setString("AeloThemeAfterLogin", "");
            endPreview();
        });
    }
    else
    {
        note = previewing->premium ? "Applies after login if you own this theme." :
            "Previewing now. It becomes your theme when you log in.";
        const std::string id = previewing->id;
        button("Use " + previewing->name, apply, true, alpha, [id] { gSavedSettings.setString("AeloThemeAfterLogin", id); });
    }
    if (y > apply.mTop + 30)
        text(smallFont(), note, px, apply.mTop + 18, fade(muted, alpha), LLFontGL::LEFT, pr - px);
}

#include "llaelofluxlogin.inc"

// ---- Frame -------------------------------------------------------------------------

void AeloLoginHome::draw()
{
    clearScrollBars();
    mHits.clear();
    const F64 now = secondsNow();
    if (!mStarted)
    {
        // The stock panel fills in the last account after it is built.
        mStarted = true;
        const auto selected = LLPanelLogin::aeloSelectedAccount();
        if (std::any_of(mAccounts.begin(), mAccounts.end(), [&selected](const Account& a) { return a.key == selected; })) mFeatured = selected;
        show(mScreen);
        mScreenAt = now - 1.; // nothing to fade from
    }
    if (now > mNextReload && mScreen != Screen::SignIn) loadAccounts();
    if (mScreen==Screen::Room || mScreen==Screen::Accounts) loginFeedback();
    // Also follows the Lobby being switched on or off in Preferences.
    if ((mScreen == Screen::Accounts || mScreen == Screen::Room) && (mAccounts.empty() || (mScreen == Screen::Room) != AeloLobby::on()))
        show(Screen::Accounts);
    // The stock Me / Help / Debug bar doesn't belong on this screen.
    if (gLoginMenuBarView && gLoginMenuBarView->getVisible()) gLoginMenuBarView->setVisible(false);
    const bool news = LLPanelLogin::aeloNewsOpen();
    LLPanelLogin::aeloShowForm(mScreen == Screen::SignIn && !news);
    if (mSearch) mSearch->setVisible(!news && mScreen == Screen::Themes);
    if (mRegion && (news || (mScreen != Screen::Accounts && mScreen != Screen::Room))) mRegion->setVisible(false);
    if (news) { LLPanel::draw(); return; }

    // Keep the keyboard here while the stock fields are hidden.
    if (mScreen != Screen::SignIn)
    {
        auto* focus = gFocusMgr.getKeyboardFocus();
        auto* focusView = dynamic_cast<LLView*>(focus);
        if (!focus || (focusView && !focusView->isInVisibleChain())) gFocusMgr.setKeyboardFocus(this);
    }

    const F32 alpha = AeloLobby::still() ? 1.f : smooth(F32(now - mScreenAt) / .22f);
    if (fluxActive()) drawFlux(alpha);
    else
    {
        if (mScreen != Screen::SignIn && mScreen != Screen::Room) { drawScrim(1.f); drawTopBar(1.f); }
        switch (mScreen)
        {
        case Screen::Accounts: drawAccounts(alpha); break;
        case Screen::SignIn: drawSignIn(alpha); break;
        case Screen::Themes: drawThemes(alpha); break;
        case Screen::News: drawNews(alpha); break;
        case Screen::Room: drawRoom(alpha); break;
        }
    }
    if (mPopup!=Menu::None) drawPopup();
    if ((fluxActive() || mScreen == Screen::Accounts || mPopup!=Menu::None) && mCursor>=0 && mCursor<S32(mHits.size()))
    {
        auto outline=mHits[mCursor].rect;outline.stretch(3);
        ring(outline,11.f,2.f,hex(0x94a4ff));
    }
    if (!mNotice.empty() && now < mNoticeUntil)
    {
        const auto* f = bodyFont();
        const S32 W = getRect().getWidth();
        const S32 w = llmin(W - 40, width(f, mNotice) + 40);
        LLRect toast(W / 2 - w / 2, 116, W / 2 + w / 2, 76);
        if(fluxActive())toast.translate(0,-68);
        if (mScreen == Screen::Room) toast.translate(0, mBarBox.mTop + 16 - toast.mBottom);
        const F32 a = smooth(F32(mNoticeUntil - now) / .3f);
        panel(toast, 20.f, fade(LLColor4(.08f, .09f, .13f, .94f), a), fade(LLColor4(.56f, .59f, 1.f, .4f), a));
        text(f, mNotice, toast.getCenterX(), toast.getCenterY(), fade(ink, a), LLFontGL::HCENTER, w - 24);
    }
    LLPanel::draw();
}
