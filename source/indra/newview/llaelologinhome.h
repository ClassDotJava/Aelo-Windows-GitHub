// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llaelolobby.h"
#include "llaelofluxart.h"
#include "llpanel.h"
#include "llaeloscrollfloater.h"
#include "llviewertexture.h"
#include <array>
#include <functional>
#include <string>
#include <vector>

class LLLineEditor;

// Account selection and sign-in share the stock viewer's credential fields,
// password storage and start locations across login layouts.
// With the Lobby on, the same accounts are chosen in a room instead
// (llaelologinroom.cpp has its controls, llaelolobby.cpp its pictures).
class AeloLoginHome final : public LLAeloScrollPanel
{
public:
    static AeloLoginHome* create(const LLRect& rect);
    // Every UI frame from the viewer window: applies a theme picked at login
    // once you are logged in.
    static void idle();

    explicit AeloLoginHome(const LLPanel::Params& p);
    // The Lobby fills the window, so nothing is drawn behind it.
    bool covers() const;
    bool fluxActive() const;
    bool fluxForm() const;
    bool compactSignIn() const;
    void drawFluxBase();
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    void onMouseCaptureLost() override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;

private:
    enum class Screen { Accounts, SignIn, Themes, News, Room };
    enum class Menu { None, Layout, Accounts, Start, Settings, Background };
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
    void show(Screen screen);
    void loadAccounts();
    void choose(const std::string& key);
    void logIn(const std::string& key);
    void addAccount();
    void forget(const std::string& key);
    void ensureEditors();

    void drawScrim(F32 alpha);
    void drawTopBar(F32 alpha);
    void drawAccounts(F32 alpha);
    void drawSignIn(F32 alpha);
    void drawFlux(F32 alpha);
    void drawAccountPanel(const LLRect& area, F32 alpha, bool flux);
    void toggleFluxMotion();
    void chooseFluxBackground();
    void removeFluxBackground();
    U32 mFluxPickerGeneration = 0;
    bool mFluxPicture = false, mFluxAnimated = false;
    void drawStyle(const LLRect& box);
    void pickLayout(S32 which);
    void popup(Menu menu, const LLRect& anchor);
    void drawPopup();
    bool fluxKey(KEY key, MASK mask);
    void loginFeedback();
    void fluxEnter();
    AeloFlux::Motion mFlux;
    Menu mPopup = Menu::None;
    LLRect mAnchor;
    F64 mPopupAt = 0.;
    S32 mCursor = -1, mFirstAccount = 0, mAccountCapacity = 1;
    bool mOverEnter = false;
    void drawThemes(F32 alpha);
    void drawNews(F32 alpha);
    void drawFooter(const LLRect& box, F32 alpha);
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
    Screen mReturnScreen = Screen::Accounts;
    F64 mScreenAt = 0.;
    std::vector<Account> mAccounts;
    std::string mFeatured, mPendingRemove, mNotice;
    F64 mRemoveUntil = 0., mNoticeUntil = 0., mNextReload = 0.;
    std::vector<Hit> mHits;
    std::function<void(S32)> mDrag;
    S32 mMouseX = -1, mMouseY = -1;
    S32 mThemeScroll = 0, mMaxThemeScroll = 0, mNewsScroll = 0, mMaxNewsScroll = 0;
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
