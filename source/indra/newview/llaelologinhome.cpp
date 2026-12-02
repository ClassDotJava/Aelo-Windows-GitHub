// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelologinhome.h"
#include "llaelowhatsnew.h"
#include "lllocalcliprect.h"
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
#include "llimagepng.h"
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
#include "llrand.h"
#include "workqueue.h"
#include <algorithm>
#include <array>
#include <cmath>

// The frame clock as plain seconds (the timer itself returns a unit type).
static F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

namespace
{
namespace Draw = AurexaProfileDraw;

const LLColor4 ink(.91f, .92f, .965f, 1.f);
const LLColor4 soft(.76f, .776f, .84f, 1.f);
const LLColor4 muted(.616f, .639f, .722f, 1.f);
const LLColor4 accent(.561f, .592f, 1.f, 1.f);
const LLColor4 accentInk(.059f, .071f, .125f, 1.f);
const LLColor4 cardFace(.102f, .118f, .165f, .88f);
const LLColor4 rim(1.f, 1.f, 1.f, .09f);
const LLColor4 good(.42f, .86f, .58f, 1.f);
const LLColor4 night(.055f, .067f, .098f, 1.f);

LLColor4 fade(LLColor4 color, F32 alpha)
{
    color.mV[VALPHA] *= alpha;
    return color;
}

const LLFontGL* font(const char* size, bool bold)
{
    const LLFontGL* found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    if (!found) found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, LLFontGL::NORMAL));
    return found ? found : LLFontGL::getFontSansSerif();
}
const LLFontGL* displayFont() { return font("AeloLoginDisplay", true); }
const LLFontGL* titleFont() { return font("AeloLoginTitle", true); }
const LLFontGL* headFont(bool bold = true) { return font("Huge", bold); }
const LLFontGL* bodyFont(bool bold = false) { return font("Large", bold); }
const LLFontGL* smallFont(bool bold = false) { return font("Medium", bold); }

// y is the vertical centre.
void text(const LLFontGL* f, const std::string& value, S32 x, S32 y, const LLColor4& color,
    LLFontGL::HAlign align = LLFontGL::LEFT, S32 maxWidth = S32_MAX)
{
    f->renderUTF8(value, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

S32 width(const LLFontGL* f, const std::string& value)
{
    return f->getWidth(value);
}

// An outline along a rounded rectangle, inside its edge.
void ring(const LLRect& box, F32 radius, F32 thickness, const LLColor4& color)
{
    const F32 l = F32(box.mLeft), r = F32(box.mRight), b = F32(box.mBottom), t = F32(box.mTop);
    radius = llclamp(radius, thickness, llmax(thickness, llmin(r - l, t - b) * .5f));
    constexpr S32 steps = 12;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 corner = 0; corner <= 4; ++corner)
        for (S32 i = 0; i <= (corner == 4 ? 0 : steps); ++i)
        {
            const S32 c = corner % 4;
            const F32 angle = (F32(c) * 90.f + F32(i) * 90.f / F32(steps)) * DEG_TO_RAD;
            const F32 nx = std::cos(angle), ny = std::sin(angle);
            const F32 cx = c == 0 || c == 3 ? r - radius : l + radius;
            const F32 cy = c < 2 ? t - radius : b + radius;
            gGL.vertex2f(cx + nx * radius, cy + ny * radius);
            gGL.vertex2f(cx + nx * (radius - thickness), cy + ny * (radius - thickness));
        }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// A face with an outline.
void panel(const LLRect& box, F32 radius, const LLColor4& face, const LLColor4& edge, F32 thickness = 1.f)
{
    Draw::rounded(box, radius, face, face);
    ring(box, radius, thickness, edge);
}

F32 smooth(F32 t)
{
    t = llclamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

std::string lastOn(F64 seen)
{
    if (seen <= 0.) return {};
    const F64 ago = LLDate::now().secondsSinceEpoch() - seen;
    if (ago < 90.) return "last on just now";
    if (ago < 3600.) return llformat("last on %d minutes ago", S32(ago / 60.));
    if (ago < 7200.) return "last on an hour ago";
    if (ago < 86400.) return llformat("last on %d hours ago", S32(ago / 3600.));
    if (ago < 172800.) return "last on yesterday";
    if (ago < 86400. * 30.) return llformat("last on %d days ago", S32(ago / 86400.));
    return "last on " + LLDate(seen).toHTTPDateString(std::string("%d %b %Y"));
}

std::string firstName(const std::string& name)
{
    const auto space = name.find(' ');
    return space == std::string::npos ? name : name.substr(0, space);
}

struct ThemeEntry
{
    std::string id, name, image;
    bool premium = false;
    LLColor4 top, bottom;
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
                hex(theme.darkAccent), hex(theme.dark)});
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

AeloLoginHome::AeloLoginHome(const LLPanel::Params& p) : LLPanel(p)
{
    mPreview = AurexaGlass::previewTheme;
    loadAccounts();
    mScreen = mAccounts.empty() ? Screen::SignIn : Screen::Accounts;
    mScreenAt = secondsNow();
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
    if (screen == Screen::Accounts && mAccounts.empty()) screen = Screen::SignIn;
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
    if (screen == Screen::Accounts && !mFeatured.empty()) LLPanelLogin::aeloChooseAccount(mFeatured);
    if (screen == Screen::Themes) { mThemeBefore = currentTheme(); mThemeScroll = 0; }
    if (screen == Screen::News) mNewsScroll = 0;
    LLPanelLogin::aeloCloseNews();
    LLPanelLogin::aeloShowForm(screen == Screen::SignIn);
    if (screen != Screen::SignIn) gFocusMgr.setKeyboardFocus(this);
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
    mPortraits.erase(key);
    mPendingRemove.clear();
    if (mFeatured == key) mFeatured.clear();
    loadAccounts();
    if (!mFeatured.empty()) LLPanelLogin::aeloChooseAccount(mFeatured);
    mNotice = "Removed. Its saved password and picture are gone from this computer.";
    mNoticeUntil = secondsNow() + 4.;
    if (mAccounts.empty()) show(Screen::SignIn);
}

LLViewerTexture* AeloLoginHome::portrait(const std::string& key)
{
    auto& entry = mPortraits[key];
    const auto path = AeloLoginPortrait::pictureFile(key);
    const F64 stamp = path.empty() ? 0. : llmax(1., AeloLoginPortrait::accounts()[key]["picture"].asReal());
    if (!entry.loading && entry.stamp != stamp)
    {
        entry.stamp = stamp;
        if (path.empty()) entry.texture = nullptr;
        else if (const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General"); main && worker)
        {
            entry.loading = true;
            const auto handle = getHandle();
            struct Loaded { LLPointer<LLImageRaw> raw; S32 width = 0, height = 0; };
            if (!main->postTo(worker, [path]() -> Loaded
                {
                    LLPointer<LLImagePNG> png = new LLImagePNG;
                    LLPointer<LLImageRaw> raw = new LLImageRaw;
                    if (!png->load(path) || !png->decode(raw, 0.f) || raw->getWidth() < 8 || raw->getHeight() < 8) return {};
                    Loaded loaded;
                    loaded.width = raw->getWidth();
                    loaded.height = raw->getHeight();
                    // GL textures here must be a power of two on each side; the
                    // card crops by the picture's own shape, so a stretch is fine.
                    if (!raw->scale(512, 512) || raw->isBufferInvalid()) return {};
                    loaded.raw = raw;
                    return loaded;
                },
                [handle, key](Loaded loaded)
                {
                    auto* self = static_cast<AeloLoginHome*>(handle.get());
                    if (!self) return;
                    auto& entry = self->mPortraits[key];
                    entry.loading = false;
                    entry.texture = nullptr;
                    if (loaded.raw.isNull()) return;
                    auto texture = LLViewerTextureManager::getLocalTexture(loaded.raw.get(), false);
                    if (texture.isNull() || !texture->hasGLTexture()) return;
                    texture->setAddressMode(LLTexUnit::TAM_CLAMP);
                    texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
                    entry.texture = texture;
                    entry.width = loaded.width;
                    entry.height = loaded.height;
                })) entry.loading = false;
        }
    }
    return entry.texture.get();
}

// The living frames for an account, loaded like its picture. The sheet is
// stretched to a power-of-two texture; frames are found by fraction, so the
// stretch changes nothing.
LLViewerTexture* AeloLoginHome::motion(const std::string& key)
{
    auto& entry = mPortraits[key];
    const auto path = AeloLoginPortrait::motionFile(key);
    const F64 stamp = path.empty() ? 0. : llmax(1., AeloLoginPortrait::accounts()[key]["motion"].asReal());
    if (!entry.motionLoading && entry.motionStamp != stamp)
    {
        entry.motionStamp = stamp;
        entry.motion = nullptr;
        if (!path.empty())
            if (const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General"); main && worker)
            {
                entry.motionLoading = true;
                const auto handle = getHandle();
                if (!main->postTo(worker, [path]() -> LLPointer<LLImageRaw>
                    {
                        LLPointer<LLImagePNG> png = new LLImagePNG;
                        LLPointer<LLImageRaw> raw = new LLImageRaw;
                        if (!png->load(path) || !png->decode(raw, 0.f) || raw->getWidth() != AeloLoginPortrait::Sheet::width ||
                            raw->getHeight() != AeloLoginPortrait::Sheet::height || raw->getComponents() != 4) return {};
                        if (!raw->scale(2048, 2048) || raw->isBufferInvalid()) return {};
                        return raw;
                    },
                    [handle, key](LLPointer<LLImageRaw> raw)
                    {
                        auto* self = static_cast<AeloLoginHome*>(handle.get());
                        if (!self) return;
                        auto& entry = self->mPortraits[key];
                        entry.motionLoading = false;
                        entry.motion = nullptr;
                        if (raw.isNull()) return;
                        auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
                        if (texture.isNull() || !texture->hasGLTexture()) return;
                        texture->setAddressMode(LLTexUnit::TAM_CLAMP);
                        texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
                        entry.motion = texture;
                    })) entry.motionLoading = false;
            }
    }
    return entry.motion.get();
}

// The featured card breathes, and waves when it is chosen, when you point at
// it, and now and then on its own. Neighbouring frames are blended, so a few
// frames a second still move smoothly. False when there is nothing to play.
bool AeloLoginHome::drawLive(const std::string& key, const LLRect& box, F32 radius, F32 alpha)
{
    using namespace AeloLoginPortrait;
    static LLCachedControl<bool> live(gSavedSettings, "AeloLoginLivePortraits", true);
    if (!live() || AeloAppearance::tokens.reduceMotion) return false;
    auto* sheet = motion(key);
    if (!sheet) return false;
    const F64 now = secondsNow();
    const F64 dt = llclamp(now - mLiveLast, 0., .1);
    mLiveLast = now;
    if (key != mLiveKey)
    {
        mLiveKey = key;
        mLiveExact = seamless(motionFile(key));
        mIdleFrame = 0;
        mIdleTime = 0.;
        mWaveStart = -1.;
        mWaveWanted = false;
        mNextWave = now + .9; // hello, shortly after the card comes up
    }
    const bool exact = mLiveExact;
    const auto idleAt = [exact](F64 time)
    {
        // A new sheet's idle loop ends where it begins: it plays straight round.
        // An older recording starts at rest the first time through, and later
        // turns dissolve its end into its start, so the restart never jumps.
        const bool first = time < Sheet::idleSeconds * (Sheet::idleFrames - 6) / Sheet::idleFrames;
        const auto loop = Sheet::loopAt(time, Sheet::idleSeconds, Sheet::idleFrames, exact ? 0 : 6, first);
        Frame frame;
        frame.a = loop.a; frame.b = loop.b; frame.t = loop.t;
        frame.tailA = loop.tailA; frame.tailB = loop.tailB; frame.tail = loop.tail;
        return frame;
    };
    if (mWaveStart < 0.)
    {
        mIdleTime += dt;
        // A new sheet's wave starts from the idle loop's rest frame, so it waits
        // for the loop to come round to it: nothing jumps or dissolves.
        const int idleFrame = idleAt(mIdleTime).a;
        const bool atRest = !exact || idleFrame < mIdleFrame;
        mIdleFrame = idleFrame;
        if ((now >= mNextWave || mWaveWanted) && atRest)
        {
            if (exact) mIdleTime = 0.;
            mWaveWanted = false;
            mWaveFrom = idleAt(mIdleTime);
            mWaveStart = now;
        }
    }
    const S32 w = box.getWidth(), h = box.getHeight();
    // Hold each wave frame, then dissolve into the next over the last 45% of it.
    const auto crisp = [](F32 t) { t = llclamp((t - .55f) / .45f, 0.f, 1.f); return t * t * (3.f - 2.f * t); };
    const auto layer = [&](int frame, F32 opacity)
    {
        if (opacity <= .004f) return;
        const auto uv = Draw::clippedCover(Sheet::cell(frame), Sheet::frameWidth, Sheet::frameHeight, w, h);
        const auto tint = fade(LLColor4(1.f, 1.f, 1.f, opacity), alpha);
        Draw::rounded(box, radius, tint, tint, sheet, uv);
    };
    if (mWaveStart >= 0.)
    {
        const F64 progress = (now - mWaveStart) / Sheet::waveSeconds;
        if (progress < 1. && exact)
        {
            // Straight through and on into the idle loop's first frame, which is
            // where the wave ends.
            const F32 f = F32(progress) * Sheet::waveFrames;
            const int a = llclamp(int(f), 0, Sheet::waveFrames - 1);
            layer(Sheet::idleFrames + a, 1.f);
            layer(a + 1 < Sheet::waveFrames ? Sheet::idleFrames + a + 1 : 0, crisp(f - F32(a)));
            return true;
        }
        if (progress < 1.)
        {
            const F32 f = F32(progress) * (Sheet::waveFrames - 1);
            const int a = llclamp(int(f), 0, Sheet::waveFrames - 2);
            layer(Sheet::idleFrames + a, 1.f);
            layer(Sheet::idleFrames + a + 1, crisp(f - F32(a)));
            // Out of whatever breath it was in, over a third of a second.
            const F32 settle = 1.f - llclamp(F32((now - mWaveStart) / .35), 0.f, 1.f);
            layer(mWaveFrom.a, settle);
            layer(mWaveFrom.b, settle * mWaveFrom.t);
            return true;
        }
        // The wave ends at rest, where the idle loop begins; ease into it.
        mWaveStart = -1.;
        mIdleTime = 0.;
        mIdleFrame = 0;
        mWaveEnded = exact ? 0. : now; // a new sheet needs no fade back
        mNextWave = now + 14. + 10. * ll_frand();
    }
    const auto frame = idleAt(mIdleTime);
    // The stronger of start and end goes underneath at full strength and the other
    // fades on top, so each end of the dissolve is one clean frame, never a ghost.
    const auto pair = [&](int a, int b, F32 opacity) { layer(a, opacity); layer(b, opacity * frame.t); };
    if (frame.tail >= .5f) { pair(frame.tailA, frame.tailB, 1.f); pair(frame.a, frame.b, 1.f - frame.tail); }
    else { pair(frame.a, frame.b, 1.f); pair(frame.tailA, frame.tailB, frame.tail); }
    if (const F32 out = 1.f - llclamp(F32((now - mWaveEnded) / .3), 0.f, 1.f); out > 0.f && mWaveEnded > 0.)
        layer(Sheet::idleFrames + Sheet::waveFrames - 1, out);
    return true;
}

// ---- Themes ---------------------------------------------------------------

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
    if (childrenHandleMouseDown(x, y, mask)) return true;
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
    return false;
}

bool AeloLoginHome::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (hasMouseCapture())
    {
        gFocusMgr.setMouseCapture(nullptr);
        mDrag = {};
        return true;
    }
    return LLPanel::handleMouseUp(x, y, mask);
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
    mMouseX = x;
    mMouseY = y;
    if (hasMouseCapture() && mDrag) { mDrag(x); return true; }
    for (const auto& hit : mHits)
        if (hit.rect.pointInRect(x, y))
        {
            getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
    return LLPanel::handleHover(x, y, mask);
}

bool AeloLoginHome::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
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
    if (mScreen == Screen::Accounts && mMaxAccountScroll > 0)
    {
        mAccountScroll = llclamp(mAccountScroll + clicks * 80, 0, mMaxAccountScroll);
        return true;
    }
    return false;
}

bool AeloLoginHome::handleKeyHere(KEY key, MASK mask)
{
    if (key == KEY_ESCAPE && LLPanelLogin::aeloNewsOpen()) { LLPanelLogin::aeloCloseNews(); return true; }
    if (mScreen == Screen::News && mask == MASK_NONE && (key == KEY_ESCAPE || key == KEY_BACKSPACE))
    {
        show(mAccounts.empty() ? Screen::SignIn : Screen::Accounts);
        return true;
    }
    if (mScreen == Screen::News && mask == MASK_NONE && (key == KEY_DOWN || key == KEY_UP || key == KEY_PAGE_DOWN || key == KEY_PAGE_UP))
    {
        const S32 step = key == KEY_PAGE_DOWN || key == KEY_PAGE_UP ? 300 : 60;
        mNewsScroll = llclamp(mNewsScroll + (key == KEY_DOWN || key == KEY_PAGE_DOWN ? step : -step), 0, mMaxNewsScroll);
        return true;
    }
    if (mScreen != Screen::Accounts || mask != MASK_NONE) return LLPanel::handleKeyHere(key, mask);
    if (key == KEY_RETURN) { logIn(mFeatured); return true; }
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
    gGL.color4fv(fade(night, .82f * alpha).mV); gGL.vertex2i(0, 0); gGL.vertex2i(W, 0);
    gGL.color4fv(fade(night, .62f * alpha).mV); gGL.vertex2i(0, mid); gGL.vertex2i(W, mid);
    gGL.color4fv(fade(night, .30f * alpha).mV); gGL.vertex2i(0, H); gGL.vertex2i(W, H);
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

void AeloLoginHome::drawTopBar(F32 alpha)
{
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 pad = llclamp(S32(W * .045f), 20, 64);
    const S32 y = H - llmax(30, pad * 2 / 3) - 8;
    Draw::ellipse(LLRect(pad, y + 6, pad + 12, y - 6), fade(accent, alpha));
    text(titleFont(), "AELO", pad + 20, y, fade(LLColor4(.92f, .93f, 1.f, 1.f), alpha));

    struct Tab { const char* label; S32 kind; };
    const bool system = LLGridManager::getInstance()->isSystemGrid();
    std::vector<Tab> tabs{{"Accounts", 0}, {"Themes", 1}, {"What\xE2\x80\x99s new", 2}};
    if (system) tabs.push_back({"Grid status", 3});
    // The tabs sit in one frosted capsule; the open one is a filled pill.
    const auto* f = bodyFont(true);
    S32 total = 8;
    for (const auto& tab : tabs) total += width(f, tab.label) + 36;
    const LLRect capsule(W / 2 - total / 2, y + 22, W / 2 + total / 2, y - 22);
    panel(capsule, 22.f, fade(LLColor4(.06f, .07f, .1f, .55f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .1f), alpha));
    S32 x = capsule.mLeft + 4;
    for (const auto& tab : tabs)
    {
        const S32 w = width(f, tab.label) + 36;
        const LLRect box(x, y + 18, x + w, y - 18);
        const bool active = (tab.kind == 0 && mScreen != Screen::Themes && mScreen != Screen::News) ||
            (tab.kind == 1 && mScreen == Screen::Themes) || (tab.kind == 2 && mScreen == Screen::News);
        if (active) Draw::rounded(box, 18.f, fade(ink, alpha), fade(ink, alpha));
        else if (hovered(box)) Draw::rounded(box, 18.f, fade(LLColor4(1.f, 1.f, 1.f, .08f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .08f), alpha));
        text(f, tab.label, box.getCenterX(), y, fade(active ? accentInk : hovered(box) ? ink : soft, alpha), LLFontGL::HCENTER);
        const S32 kind = tab.kind;
        hit(box, [this, kind]
        {
            if (kind == 0) show(mAccounts.empty() ? Screen::SignIn : Screen::Accounts);
            else if (kind == 1) show(Screen::Themes);
            else if (kind == 2) show(Screen::News);
            else LLWeb::loadURLExternal("https://status.secondlifegrid.net/");
        });
        x += w;
    }

    // Which grid you're logging in to; opens the sign-in options to change it.
    const std::string grid = LLGridManager::getInstance()->getGridLabel();
    const auto* pf = bodyFont();
    const S32 pw = width(pf, grid) + 44;
    const LLRect pill(W - pad - pw, y + 17, W - pad, y - 17);
    panel(pill, 17.f, fade(LLColor4(1.f, 1.f, 1.f, hovered(pill) ? .12f : .06f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .12f), alpha));
    Draw::ellipse(LLRect(pill.mLeft + 14, y + 4, pill.mLeft + 22, y - 4), fade(good, alpha));
    text(pf, grid, pill.mLeft + 30, y, fade(soft, alpha), LLFontGL::LEFT, pw - 36);
    hit(pill, [this] { show(Screen::SignIn); LLPanelLogin::aeloOpenOptions(); });
}

void AeloLoginHome::drawStart(S32 centerX, S32 y, F32 alpha)
{
    const auto where = LLPanelLogin::aeloStart();
    const bool region = where != "last" && where != "home";
    const std::string regionLabel = region ? utf8str_truncate(where, 22) : std::string("A region\xE2\x80\xA6");
    const std::array<std::pair<std::string, std::string>, 3> pills{{{"Last location", "last"}, {"Home", "home"}, {regionLabel, "region"}}};
    const auto* f = bodyFont(true);
    S32 total = 8;
    std::array<S32, 3> widths{};
    for (std::size_t i = 0; i < pills.size(); ++i) { widths[i] = width(f, pills[i].first) + 30; total += widths[i]; }
    const S32 labelW = width(bodyFont(), "Start at") + 16;
    const S32 left = centerX - (labelW + total) / 2 + labelW;
    const LLRect group(left, y + 22, left + total, y - 22);
    panel(group, 14.f, fade(LLColor4(1.f, 1.f, 1.f, .06f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .09f), alpha));
    text(bodyFont(), "Start at", group.mLeft - 14, y, fade(muted, alpha), LLFontGL::RIGHT);
    S32 x = group.mLeft + 4;
    for (std::size_t i = 0; i < pills.size(); ++i)
    {
        const LLRect box(x, y + 18, x + widths[i], y - 18);
        const bool on = pills[i].second == "region" ? region || mRegionOpen : pills[i].second == where && !mRegionOpen;
        if (on) Draw::rounded(box, 11.f, fade(ink, alpha), fade(ink, alpha));
        else if (hovered(box)) Draw::rounded(box, 11.f, fade(LLColor4(1.f, 1.f, 1.f, .08f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .08f), alpha));
        text(f, pills[i].first, box.getCenterX(), y, fade(on ? accentInk : soft, alpha), LLFontGL::HCENTER);
        const auto value = pills[i].second;
        hit(box, [this, value, where]
        {
            ensureEditors();
            if (value != "region") { mRegionOpen = false; LLPanelLogin::aeloSetStart(value); return; }
            mRegionOpen = !mRegionOpen;
            if (mRegionOpen)
            {
                mRegion->setText(where != "last" && where != "home" ? where : std::string());
                mRegion->setFocus(true);
                mRegion->selectAll();
            }
        });
        x += widths[i];
    }
    ensureEditors();
    mRegion->setVisible(mRegionOpen && mScreen == Screen::Accounts);
    if (mRegionOpen)
    {
        const LLRect box(centerX - 160, group.mBottom - 10, centerX + 160, group.mBottom - 52);
        if (mRegion->getRect() != box) mRegion->setShape(box);
    }
}

void AeloLoginHome::drawAvatar(const std::string& key, const LLRect& box, F32 radius, F32 alpha, bool live)
{
    Draw::rounded(box, radius, fade(LLColor4(.21f, .24f, .38f, 1.f), alpha), fade(LLColor4(.08f, .09f, .14f, 1.f), alpha));
    const S32 w = box.getWidth(), h = box.getHeight();
    // A soft light behind the figure.
    const S32 glow = llmin(w, h);
    Draw::ellipse(LLRect(box.getCenterX() - glow / 2, box.mTop - h / 8, box.getCenterX() + glow / 2, box.mTop - h / 8 - glow),
        fade(LLColor4(.56f, .59f, 1.f, .16f), alpha), fade(LLColor4(.56f, .59f, 1.f, 0.f), alpha));
    if (live && drawLive(key, box, radius, alpha)) return;
    if (auto* picture = portrait(key))
    {
        const auto& loaded = mPortraits[key];
        const auto uv = Draw::cover(loaded.width, loaded.height, w, h);
        Draw::rounded(box, radius, fade(LLColor4::white, alpha), fade(LLColor4::white, alpha), picture, uv);
        return;
    }
    // No picture yet: a calm figure until this account logs in once.
    const LLColor4 figure(.80f, .83f, .95f, .22f);
    const S32 head = llmax(12, w / 4);
    const S32 cx = box.getCenterX(), top = box.mTop - h / 5;
    Draw::ellipse(LLRect(cx - head / 2, top, cx + head / 2, top - head * 6 / 5), fade(figure, alpha));
    const S32 shoulders = llmin(w - 16, head * 3);
    const S32 chest = top - head * 7 / 5;
    LLLocalClipRect clip(box);
    Draw::ellipse(LLRect(cx - shoulders / 2, chest, cx + shoulders / 2, chest - shoulders * 3 / 2), fade(figure, alpha));
}

// ---- Accounts ----------------------------------------------------------------

void AeloLoginHome::drawCard(const Account& account, const LLRect& base, bool featured, F32 alpha)
{
    // The whole card is the picture; the name sits over a dark fade at its foot.
    const bool over = hovered(base);
    LLRect box = base;
    if (over && !featured) box.translate(0, 5);
    const F32 radius = 24.f;
    Draw::rounded(LLRect(box.mLeft + 8, box.mTop - 14, box.mRight - 8, box.mBottom - 14), radius + 4.f,
        fade(LLColor4(0.f, 0.f, 0.f, 0.f), alpha), fade(LLColor4(0.f, 0.f, 0.f, featured ? .42f : .3f), alpha));
    if (featured)
    {
        // Pointing at the card says hello again, once it has had a moment's rest.
        if (over && !mLiveOver && mWaveStart < 0. && secondsNow() - mWaveEnded > 2.5) mWaveWanted = true;
        mLiveOver = over;
    }
    drawAvatar(account.key, box, radius, alpha, featured);
    const S32 shade = featured ? box.getHeight() * 46 / 100 : box.getHeight() * 40 / 100;
    Draw::rounded(LLRect(box.mLeft, box.mBottom + shade, box.mRight, box.mBottom), radius,
        fade(LLColor4(.03f, .035f, .06f, 0.f), alpha), fade(LLColor4(.03f, .035f, .06f, .92f), alpha));
    if (!featured)
    {
        // Resting cards sit back a little until you point at them.
        const F32 dim = over ? 0.f : .22f;
        if (dim > 0.f) Draw::rounded(box, radius, fade(LLColor4(0.f, 0.f, 0.f, dim), alpha), fade(LLColor4(0.f, 0.f, 0.f, dim), alpha));
    }
    ring(box, radius, featured ? 2.f : 1.f, fade(featured ? accent : LLColor4(1.f, 1.f, 1.f, over ? .3f : .1f), alpha));

    const S32 x = box.mLeft + 20, maxW = box.getWidth() - 40;
    S32 y = box.mBottom + (featured ? 132 : 64);
    text(featured ? titleFont() : bodyFont(true), account.name, x, y, fade(LLColor4::white, alpha), LLFontGL::LEFT, maxW);
    y -= featured ? 26 : 21;
    std::string line = account.user;
    if (const auto when = lastOn(account.seen); !when.empty()) line += " \xC2\xB7 " + when;
    text(smallFont(), line, x, y, fade(LLColor4(1.f, 1.f, 1.f, .72f), alpha), LLFontGL::LEFT, maxW);
    if (featured && !account.region.empty())
    {
        y -= 20;
        Draw::ellipse(LLRect(x, y + 4, x + 8, y - 4), fade(good, alpha));
        text(smallFont(), account.region, x + 14, y, fade(LLColor4(1.f, 1.f, 1.f, .82f), alpha), LLFontGL::LEFT, maxW - 14);
    }

    const auto key = account.key;
    hit(base, [this, key, featured] { if (featured) logIn(key); else choose(key); }, [this, key] { logIn(key); });
    if (featured)
    {
        const std::string label = account.password ? "Log in as " + firstName(account.name) : "Enter password for " + firstName(account.name);
        const LLRect go(box.mLeft + 16, box.mBottom + 62, box.mRight - 16, box.mBottom + 16);
        const auto face = hovered(go) ? Draw::mix(accent, LLColor4::white, .14f) : accent;
        Draw::rounded(go, 23.f, fade(face, alpha), fade(face, alpha));
        text(titleFont(), label, go.getCenterX(), go.getCenterY(), fade(accentInk, alpha), LLFontGL::HCENTER, go.getWidth() - 24);
        hit(go, [this, key] { logIn(key); });
        const bool hasPicture = !AeloLoginPortrait::pictureFile(account.key).empty();
        if (!hasPicture)
        {
            const std::string caption = "Your picture appears after you log in";
            const auto* cf = smallFont();
            const S32 cw = llmin(box.getWidth() - 32, width(cf, caption) + 22);
            const LLRect chip(box.getCenterX() - cw / 2, box.mTop - 16, box.getCenterX() + cw / 2, box.mTop - 42);
            Draw::rounded(chip, 13.f, fade(LLColor4(.04f, .05f, .08f, .6f), alpha), fade(LLColor4(.04f, .05f, .08f, .6f), alpha));
            text(cf, caption, chip.getCenterX(), chip.getCenterY(), fade(soft, alpha), LLFontGL::HCENTER, cw - 16);
        }
    }
    // Forget this account: asks once before it removes anything.
    if (over || mPendingRemove == key)
    {
        const bool asking = mPendingRemove == key && secondsNow() < mRemoveUntil;
        const std::string label = asking ? "Remove saved login?" : "Remove";
        const auto* rf = smallFont(true);
        const S32 rw = width(rf, label) + 22;
        const LLRect chip(box.mRight - 12 - rw, box.mTop - 12, box.mRight - 12, box.mTop - 38);
        const auto face = asking ? LLColor4(.75f, .22f, .28f, .92f) : LLColor4(.04f, .05f, .08f, hovered(chip) ? .82f : .55f);
        Draw::rounded(chip, 13.f, fade(face, alpha), fade(face, alpha));
        text(rf, label, chip.getCenterX(), chip.getCenterY(), fade(ink, alpha), LLFontGL::HCENTER);
        hit(chip, [this, key, asking]
        {
            if (asking) { forget(key); return; }
            mPendingRemove = key;
            mRemoveUntil = secondsNow() + 4.;
        });
    }
}

void AeloLoginHome::drawFooter(const LLRect& box, F32 alpha)
{
    panel(box, box.getHeight() * .5f, fade(LLColor4(.06f, .07f, .1f, .5f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .08f), alpha));
    const auto* f = smallFont();
    const auto* link = smallFont(true);
    const S32 y = box.getCenterY();
    S32 x = box.mLeft + 18;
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
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 pad = llclamp(S32(W * .045f), 20, 64);
    const S32 barY = H - llmax(30, pad * 2 / 3) - 8;
    const LLRect footer(pad, pad + 44, W - pad, pad);
    const S32 cx = W / 2;

    // One centred column: greeting, the accounts, then where you start.
    const S32 room = (barY - 40) - (footer.mTop + 24);
    const S32 extra = mRegionOpen ? 56 : 0;
    const S32 fixed = 40 + 30 + 40 + 36 + 44 + extra;
    const S32 h = llclamp(room - fixed, 220, 500);
    const S32 block = fixed + h;
    const S32 blockTop = footer.mTop + 24 + (room + block) / 2;

    const S32 headY = blockTop - 20;
    std::string greeting = "Welcome back";
    if (mAccounts.size() == 1) greeting += ", " + firstName(mAccounts.front().name);
    text(displayFont(), greeting, cx, headY, fade(ink, alpha), LLFontGL::HCENTER, W - 2 * pad);
    text(bodyFont(), mAccounts.size() > 1 ? "Choose who\xE2\x80\x99s playing" : "Your look is saved from when you last logged off",
        cx, headY - 38, fade(muted, alpha), LLFontGL::HCENTER, W - 2 * pad);

    const S32 cardsTop = headY - 30 - 40;
    const S32 bottom = cardsTop - h;
    const S32 featuredW = llmin(S32(h * .74f), 400), otherW = llmin(S32(h * .58f), 300), gap = 24;
    const S32 smallInset = llmin(36, h / 12);

    std::vector<const Account*> order;
    for (const auto& account : mAccounts) if (account.key == mFeatured) order.push_back(&account);
    for (const auto& account : mAccounts) if (account.key != mFeatured) order.push_back(&account);
    S32 total = otherW;
    for (const auto* account : order) total += (account->key == mFeatured ? featuredW : otherW) + gap;
    const S32 span = W - 2 * pad;
    mMaxAccountScroll = llmax(0, total - span);
    mAccountScroll = llclamp(mAccountScroll, 0, mMaxAccountScroll);
    {
        LLLocalClipRect clip(LLRect(0, cardsTop + 16, W, bottom - 24));
        S32 x = (total <= span ? cx - total / 2 : pad) - mAccountScroll;
        for (const auto* account : order)
        {
            const bool featured = account->key == mFeatured;
            const S32 w = featured ? featuredW : otherW;
            if (featured)
            {
                // A soft light behind the chosen account.
                const LLRect glow(x - w / 3, cardsTop + h / 6, x + w + w / 3, bottom - h / 6);
                Draw::ellipse(glow, fade(LLColor4(.56f, .59f, 1.f, .10f), alpha), fade(LLColor4(.56f, .59f, 1.f, .02f), alpha));
            }
            const LLRect card = featured ? LLRect(x, cardsTop, x + w, bottom) : LLRect(x, cardsTop - smallInset, x + w, bottom + smallInset);
            drawCard(*account, card, featured, alpha);
            x += w + gap;
        }
        // Add an account.
        const LLRect add(x, cardsTop - smallInset, x + otherW, bottom + smallInset);
        const bool over = hovered(add);
        panel(add, 20.f, fade(LLColor4(1.f, 1.f, 1.f, over ? .07f : .025f), alpha), fade(LLColor4(.72f, .74f, 1.f, over ? .45f : .18f), alpha));
        const S32 py = add.getCenterY() + 24;
        const LLRect plus(add.getCenterX() - 28, py + 28, add.getCenterX() + 28, py - 28);
        Draw::ellipse(plus, fade(LLColor4(.56f, .59f, 1.f, over ? .26f : .16f), alpha));
        Draw::rounded(LLRect(plus.getCenterX() - 11, plus.getCenterY() + 2, plus.getCenterX() + 11, plus.getCenterY() - 1), 1.5f, fade(accent, alpha), fade(accent, alpha));
        Draw::rounded(LLRect(plus.getCenterX() - 1, plus.getCenterY() + 12, plus.getCenterX() + 2, plus.getCenterY() - 11), 1.5f, fade(accent, alpha), fade(accent, alpha));
        text(bodyFont(true), "Add an account", add.getCenterX(), py - 50, fade(ink, alpha), LLFontGL::HCENTER, otherW - 24);
        text(smallFont(), "Passwords stay in this", add.getCenterX(), py - 74, fade(muted, alpha), LLFontGL::HCENTER, otherW - 24);
        text(smallFont(), "computer\xE2\x80\x99s secure store.", add.getCenterX(), py - 92, fade(muted, alpha), LLFontGL::HCENTER, otherW - 24);
        hit(add, [this] { addAccount(); });
    }
    if (mMaxAccountScroll > 0)
        text(smallFont(), "Scroll for more accounts", W - pad, bottom - 12, fade(muted, alpha), LLFontGL::RIGHT);
    drawStart(cx, bottom - 40 - 22, alpha);
    drawFooter(footer, alpha);
}

// ---- Sign in ------------------------------------------------------------------

void AeloLoginHome::drawSignIn(F32 alpha)
{
    if (mAccounts.empty() && mNextReload < secondsNow()) loadAccounts();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 pad = llclamp(S32(W * .045f), 20, 64);
    LLRect card;
    if (auto* login = LLPanelLogin::aeloInstance())
        if (auto* view = login->findChild<LLView>("login_card"); view && view->isInVisibleChain())
            view->localRectToOtherView(view->getLocalRect(), &card, this);
    if (!mAccounts.empty())
    {
        const auto* f = bodyFont(true);
        const std::string label = "\xE2\x86\x90  Back to accounts";
        const S32 w = width(f, label) + 32;
        LLRect back(pad, H - pad + 4, pad + w, H - pad - 34);
        if (card.notEmpty() && card.overlaps(back)) back.translate(card.mRight + 24 - back.mLeft, 0);
        panel(back, 18.f, fade(LLColor4(.08f, .09f, .13f, hovered(back) ? .9f : .7f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .14f), alpha));
        text(f, label, back.mLeft + 16, back.getCenterY(), fade(ink, alpha));
        hit(back, [this] { show(Screen::Accounts); });
    }
    {
        // Themes and the background stay one click away, even before any account is saved.
        const auto* f = bodyFont(true);
        const std::string label = "Themes and background";
        const S32 w = width(f, label) + 32;
        LLRect themes(W - pad - w, H - pad + 4, W - pad, H - pad - 34);
        if (card.notEmpty() && card.overlaps(themes)) themes.translate(card.mLeft - 24 - themes.mRight, 0);
        if (themes.mLeft > 0)
        {
            panel(themes, 18.f, fade(LLColor4(.08f, .09f, .13f, hovered(themes) ? .9f : .7f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .14f), alpha));
            text(f, label, themes.getCenterX(), themes.getCenterY(), fade(ink, alpha), LLFontGL::HCENTER);
            hit(themes, [this] { show(Screen::Themes); });
        }
    }
    // Saved accounts beside the card, when there's room for them.
    const S32 left = llmax(card.notEmpty() ? card.mRight + 56 : W / 2, W / 2);
    const S32 right = W - pad;
    if (right - left < 300 || mAccounts.empty()) return;
    S32 y = H - pad - 90;
    text(smallFont(true), "ON THIS COMPUTER", left, y, fade(muted, alpha));
    y -= 24;
    const S32 rowH = 82;
    for (const auto& account : mAccounts)
    {
        if (y - rowH < pad + 110) break;
        const LLRect row(left, y, right, y - rowH + 8);
        const bool over = hovered(row);
        const bool current = account.key == LLPanelLogin::aeloSelectedAccount();
        panel(row, 16.f, fade(LLColor4(.1f, .115f, .16f, over ? .92f : .78f), alpha), fade(current ? accent : rim, alpha));
        const LLRect face(row.mLeft + 10, row.mTop - 10, row.mLeft + 10 + (row.getHeight() - 20) * 3 / 4, row.mBottom + 10);
        drawAvatar(account.key, face, 12.f, alpha);
        const S32 tx = face.mRight + 16, maxW = row.mRight - tx - 110;
        text(bodyFont(true), account.name, tx, row.getCenterY() + 11, fade(ink, alpha), LLFontGL::LEFT, maxW);
        text(smallFont(), account.password ? "Password saved" : "Name saved", tx, row.getCenterY() - 11, fade(muted, alpha), LLFontGL::LEFT, maxW);
        const auto key = account.key;
        hit(row, [this, key] { choose(key); LLPanelLogin::aeloFocusPassword(); });
        const bool asking = mPendingRemove == key && secondsNow() < mRemoveUntil;
        const std::string label = asking ? "Sure?" : "Remove";
        const LLRect remove(row.mRight - 16 - width(smallFont(true), label) - 12, row.getCenterY() + 13, row.mRight - 10, row.getCenterY() - 13);
        text(smallFont(true), label, remove.mRight - 6, remove.getCenterY(),
            fade(asking ? LLColor4(1.f, .5f, .55f, 1.f) : hovered(remove) ? ink : muted, alpha), LLFontGL::RIGHT);
        hit(remove, [this, key, asking]
        {
            if (asking) { forget(key); return; }
            mPendingRemove = key;
            mRemoveUntil = secondsNow() + 4.;
        });
        y -= rowH;
    }
    const LLRect note(left, y - 6, right, y - 92);
    if (note.mBottom > pad)
    {
        panel(note, 16.f, fade(LLColor4(.56f, .59f, 1.f, .09f), alpha), fade(LLColor4(.56f, .59f, 1.f, .24f), alpha));
        const auto* f = smallFont();
        text(f, "Saved passwords stay encrypted on this computer, the same way", note.mLeft + 16, note.mTop - 22, fade(LLColor4(.78f, .8f, 1.f, 1.f), alpha), LLFontGL::LEFT, note.getWidth() - 32);
        text(f, "the viewer already keeps them. Removing an account forgets its", note.mLeft + 16, note.mTop - 42, fade(LLColor4(.78f, .8f, 1.f, 1.f), alpha), LLFontGL::LEFT, note.getWidth() - 32);
        text(f, "password and its picture.", note.mLeft + 16, note.mTop - 62, fade(LLColor4(.78f, .8f, 1.f, 1.f), alpha), LLFontGL::LEFT, note.getWidth() - 32);
    }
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
        [this] { show(mAccounts.empty() ? Screen::SignIn : Screen::Accounts); });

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

    // Search and the All / Free / Premium filter.
    ensureEditors();
    const LLRect search(W - pad - 250, headY + 22, W - pad, headY - 20);
    if (mSearch->getRect() != search) mSearch->setShape(search);
    mSearch->setVisible(true);
    mRegion->setVisible(false);
    const std::array<std::pair<const char*, const char*>, 3> filters{{{"All", "all"}, {"Free", "free"}, {"Premium", "premium"}}};
    S32 x = search.mLeft - 14;
    const auto* ff = bodyFont(true);
    S32 total = 8;
    for (const auto& filter : filters) total += width(ff, filter.first) + 30;
    const LLRect group(x - total, headY + 21, x, headY - 21);
    panel(group, 13.f, fade(LLColor4(1.f, 1.f, 1.f, .06f), alpha), fade(LLColor4(1.f, 1.f, 1.f, .09f), alpha));
    x = group.mLeft + 4;
    for (const auto& filter : filters)
    {
        const S32 w = width(ff, filter.first) + 30;
        const LLRect box(x, headY + 17, x + w, headY - 17);
        const bool on = mThemeFilter == filter.second;
        if (on) Draw::rounded(box, 10.f, fade(ink, alpha), fade(ink, alpha));
        text(ff, filter.first, box.getCenterX(), headY, fade(on ? accentInk : soft, alpha), LLFontGL::HCENTER);
        const std::string value = filter.second;
        hit(box, [this, value] { mThemeFilter = value; mThemeScroll = 0; });
        x += w;
    }

    const S32 bodyTop = headY - 48, bodyBottom = pad;
    const S32 side = W < 1000 ? 300 : 350;
    const LLRect panelBox(W - pad - side, bodyTop, W - pad, bodyBottom);
    const S32 gridLeft = pad, gridRight = panelBox.mLeft - 28;
    const S32 columns = gridRight - gridLeft >= 720 ? 3 : 2;
    const S32 gap = 20;
    const S32 cardW = (gridRight - gridLeft - gap * (columns - 1)) / columns;
    const S32 artH = cardW * 9 / 16, cardH = artH + 62;

    const auto query = lower(mSearch->getText());
    const auto chosen = gSavedSettings.getString("AeloThemeAfterLogin");
    std::vector<const ThemeEntry*> shown;
    for (const auto& theme : themes())
    {
        if (mThemeFilter == "free" && theme.premium) continue;
        if (mThemeFilter == "premium" && !theme.premium) continue;
        if (!query.empty() && lower(theme.name).find(query) == std::string::npos) continue;
        shown.push_back(&theme);
    }
    const S32 rows = (S32(shown.size()) + columns - 1) / columns;
    mMaxThemeScroll = llmax(0, rows * (cardH + gap) - (bodyTop - bodyBottom));
    mThemeScroll = llclamp(mThemeScroll, 0, mMaxThemeScroll);
    {
        LLLocalClipRect clip(LLRect(gridLeft - 12, bodyTop + 6, gridRight + 12, bodyBottom));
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
            const S32 ty = card.mBottom + 38;
            text(bodyFont(true), theme.name, card.mLeft + 16, ty, fade(ink, alpha), LLFontGL::LEFT, cardW - 120);
            const std::string kind = theme.premium ? "Premium \xC2\xB7 if it\xE2\x80\x99s in your account" : "Free";
            text(smallFont(), kind, card.mLeft + 16, ty - 20, fade(muted, alpha), LLFontGL::LEFT, cardW - 110);
            const std::string badge = theme.id == chosen ? "After login" : previewing ? "Previewing" : inUse ? "In use" : over ? "Preview" : "";
            if (!badge.empty())
            {
                const auto* bf = smallFont(true);
                const S32 bw = width(bf, badge) + 20;
                const LLRect chip(card.mRight - 14 - bw, ty + 11, card.mRight - 14, ty - 13);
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
        note = previewing->premium ? "Premium themes apply once your account confirms you own them." :
            "Previewing now. It becomes your theme when you log in.";
        const std::string id = previewing->id;
        button("Use " + previewing->name, apply, true, alpha, [id] { gSavedSettings.setString("AeloThemeAfterLogin", id); });
    }
    if (y > apply.mTop + 30)
        text(smallFont(), note, px, apply.mTop + 18, fade(muted, alpha), LLFontGL::LEFT, pr - px);
}

// ---- Frame -------------------------------------------------------------------------

void AeloLoginHome::draw()
{
    mHits.clear();
    const F64 now = secondsNow();
    if (!mStarted)
    {
        // The stock panel fills in the last account after it is built.
        mStarted = true;
        const auto selected = LLPanelLogin::aeloSelectedAccount();
        if (std::any_of(mAccounts.begin(), mAccounts.end(), [&selected](const Account& a) { return a.key == selected; })) mFeatured = selected;
        show(mScreen);
    }
    if (now > mNextReload && mScreen != Screen::SignIn) loadAccounts();
    if (mScreen == Screen::Accounts && mAccounts.empty()) show(Screen::SignIn);
    // The stock Me / Help / Debug bar doesn't belong on this screen.
    if (gLoginMenuBarView && gLoginMenuBarView->getVisible()) gLoginMenuBarView->setVisible(false);
    const bool news = LLPanelLogin::aeloNewsOpen();
    LLPanelLogin::aeloShowForm(mScreen == Screen::SignIn && !news);
    if (mSearch) mSearch->setVisible(!news && mScreen == Screen::Themes);
    if (mRegion && (news || mScreen != Screen::Accounts)) mRegion->setVisible(false);
    if (news) { LLPanel::draw(); return; }

    // Keep the keyboard here while the stock fields are hidden.
    if (mScreen != Screen::SignIn)
    {
        auto* focus = gFocusMgr.getKeyboardFocus();
        auto* focusView = dynamic_cast<LLView*>(focus);
        if (!focus || (focusView && !focusView->isInVisibleChain())) gFocusMgr.setKeyboardFocus(this);
    }

    const F32 alpha = smooth(F32(now - mScreenAt) / .22f);
    if (mScreen != Screen::SignIn) drawScrim(1.f);
    if (mScreen != Screen::SignIn) drawTopBar(1.f);
    switch (mScreen)
    {
    case Screen::Accounts: drawAccounts(alpha); break;
    case Screen::SignIn: drawSignIn(alpha); break;
    case Screen::Themes: drawThemes(alpha); break;
    case Screen::News: drawNews(alpha); break;
    }
    if (!mNotice.empty() && now < mNoticeUntil)
    {
        const auto* f = bodyFont();
        const S32 W = getRect().getWidth();
        const S32 w = llmin(W - 40, width(f, mNotice) + 40);
        const LLRect toast(W / 2 - w / 2, 116, W / 2 + w / 2, 76);
        const F32 a = smooth(F32(mNoticeUntil - now) / .3f);
        panel(toast, 20.f, fade(LLColor4(.08f, .09f, .13f, .94f), a), fade(LLColor4(.56f, .59f, 1.f, .4f), a));
        text(f, mNotice, toast.getCenterX(), toast.getCenterY(), fade(ink, a), LLFontGL::HCENTER, w - 24);
    }
    LLPanel::draw();
}
