// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llaelolobby.h"
#include "llpanel.h"
#include "llviewertexture.h"
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

class LLLineEditor;

// The login screen's account home: saved accounts as cards with a picture of
// how each one looked at its last log off, a sign-in screen for new accounts,
// and themes with the login background settings. It sits above the stock
// login card and drives its fields, so logging in, remembering passwords and
// the start location still take the stock path.
// With the Lobby on, the same accounts are chosen in a room instead
// (llaelologinroom.cpp has its controls, llaelolobby.cpp its pictures).
class AeloLoginHome final : public LLPanel
{
public:
    static AeloLoginHome* create(const LLRect& rect);
    // Every UI frame from the viewer window: applies a theme picked at login
    // once you are logged in.
    static void idle();

    explicit AeloLoginHome(const LLPanel::Params& p);
    // The Lobby fills the window, so nothing is drawn behind it.
    bool covers() const;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;

private:
    enum class Screen { Accounts, SignIn, Themes, News, Room };
    // What is open in the room.
    enum class Nook { Home, Account, Music, Window, Lift, News, Look, Desk, Wrong };
    struct Account
    {
        std::string key, name, user, region;
        F64 seen = 0.;
        bool password = false;
    };
    struct Hit
    {
        LLRect rect;
        std::function<void()> click, twice;
        std::function<void(S32)> drag; // x while the button is held
    };
    struct Portrait
    {
        LLPointer<LLViewerTexture> texture;
        F64 stamp = -1.;
        S32 width = 0, height = 0; // the picture's own size, before padding
        bool loading = false;
        // The living frames (AeloLoginPortrait::Sheet), loaded for the featured card.
        LLPointer<LLViewerTexture> motion;
        F64 motionStamp = -1.;
        bool motionLoading = false;
    };
    // Two neighbouring frames and the blend between them, plus the clip's end
    // dissolving over its start (see AeloLoginPortrait::Sheet::loopAt).
    struct Frame { int a = 0, b = 0; F32 t = 0.f; int tailA = 0, tailB = 0; F32 tail = 0.f; };

    void show(Screen screen);
    void loadAccounts();
    void choose(const std::string& key);
    void logIn(const std::string& key);
    void addAccount();
    void forget(const std::string& key);
    LLViewerTexture* portrait(const std::string& key);
    LLViewerTexture* motion(const std::string& key);
    bool drawLive(const std::string& key, const LLRect& box, F32 radius, F32 alpha);
    void ensureEditors();

    void drawScrim(F32 alpha);
    void drawTopBar(F32 alpha);
    void drawAccounts(F32 alpha);
    void drawSignIn(F32 alpha);
    void drawThemes(F32 alpha);
    void drawNews(F32 alpha);
    void drawFooter(const LLRect& box, F32 alpha);
    void drawStart(S32 centerX, S32 y, F32 alpha);
    void drawCard(const Account& account, const LLRect& box, bool featured, F32 alpha);
    void drawAvatar(const std::string& key, const LLRect& box, F32 radius, F32 alpha, bool live = false);
    void drawToggle(const std::string& label, const char* setting, bool inverted, const LLRect& row, F32 alpha);
    void drawSlider(const std::string& label, const char* setting, F32 low, F32 high, const LLRect& row, F32 alpha);
    void button(const std::string& label, const LLRect& box, bool primary, F32 alpha, std::function<void()> click);
    bool hovered(const LLRect& box) const;
    void hit(const LLRect& box, std::function<void()> click, std::function<void()> twice = {});

    // The Lobby
    static void leaving(); // a sign-in has just been sent off from here
    void go(Nook nook);
    void enterWorld();
    void takeRegion();
    void drawRoom(F32 alpha);
    void drawProps(F32 alpha);
    void drawRoomTop(F32 alpha);
    void drawRoomBar(F32 alpha);
    void drawRoomPanel(F32 alpha);
    bool roomKey(KEY key, MASK mask);

    // Themes
    void previewTheme(const std::string& id);
    void endPreview();
    std::string currentTheme() const;

    Screen mScreen = Screen::Accounts;
    F64 mScreenAt = 0.;
    std::vector<Account> mAccounts;
    std::string mFeatured, mPendingRemove, mNotice;
    F64 mRemoveUntil = 0., mNoticeUntil = 0., mNextReload = 0.;
    std::map<std::string, Portrait> mPortraits;
    // The featured card's living picture: an idle loop, and now and then a wave.
    std::string mLiveKey;
    F64 mLiveLast = 0., mIdleTime = 0., mWaveStart = -1., mNextWave = 0., mWaveEnded = 0.;
    Frame mWaveFrom;
    bool mWaveWanted = false, mLiveOver = false, mLiveExact = false;
    int mIdleFrame = 0;
    std::vector<Hit> mHits;
    std::function<void(S32)> mDrag;
    S32 mMouseX = -1, mMouseY = -1;
    S32 mAccountScroll = 0, mThemeScroll = 0, mMaxThemeScroll = 0, mMaxAccountScroll = 0, mNewsScroll = 0, mMaxNewsScroll = 0;
    std::string mThemeFilter = "all", mPreview, mThemeBefore;
    bool mRegionOpen = false, mStarted = false;
    LLLineEditor* mRegion = nullptr;
    LLLineEditor* mSearch = nullptr;

    Nook mNook = Nook::Home;
    F64 mNookAt = 0., mRoomSince = -1. /* the first time, the room is simply there */, mRoomViewAt = 0., mClearUntil = 0.;
    AeloLobby::View mRoomView = AeloLobby::View::Room, mRoomFrom = AeloLobby::View::Room;
    std::array<F32, 6> mPropGlow{};
    LLRect mPanelBox, mBarBox;
    S32 mFocusAt = -1, mPanelHits = 0, mRoomScroll = 0; // which click the keyboard is on
    bool mWrongPassword = false;
    std::function<void()> mRoomDefault; // what Enter does
};
